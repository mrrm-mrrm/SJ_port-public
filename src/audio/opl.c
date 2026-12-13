// [DR-1.0.1 #372] The OPL synth (TA-1.0.1.12 §4.6, AD-1, AD-4, AD-12; coding plan CP_372 S2, D-1 to
// D-13): the one MusicSynth of v1.0, arrangement "GR1", AIL's FM voice logic over Nuked-OPL3. All
// its state is this file's statics, of fixed size: it takes no heap memory, reads no file and
// writes no log, so event, reset and render may run in the fill (§4.1). Only this file includes
// Nuked-OPL3's header (§3). Port-only: TA-1.0.1.12 §4.6 and SJ:formats/ADLIB.md, XMI.md; AIL 2.14's
// YAMAHA.INC is the behaviour the TA's words describe, and nothing of it is copied (AD-1). The
// shipped SBP2FM.ADV was never disassembled beyond AD-1's bytes, so no function here names an
// original.
#include "audio_internal.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "opl3.h"

// D-4: each used slot holds a busy voice, so while a voice is free a slot is free too, and step 3's
// slot search never fails; its failure return stays as §4.6 states it.
_Static_assert(OPL_VOICES <= OPL_SLOTS, "a free voice must leave a free slot");

enum {
    OPL_CHANNELS = 16,    // MIDI channels, by the status's low four bits
    OPL_ARRAY_VOICES = 9, // voices in one register array
    OPL_SECOND_ARRAY = 0x100,
    OPL_FIRST_CHANNEL = 1,  // channel 2: the lowest that plays
    OPL_RHYTHM_CHANNEL = 9, // channel 10: its keys select timbres
    OPL_RHYTHM_BANK = 127,
    OPL_KEY_ON = 0x20,       // B0h's key-on bit
    OPL_VIBRATO = 0x40,      // 20h's vibrato bit
    OPL_VIBRATO_FROM = 64,   // the modulation that sets it
    OPL_BOTH_OUTPUTS = 0x30, // C0h's left and right
    OPL_LEVEL_MAX = 63,      // 40h's total level: 63 is the quietest
    OPL_VOLUME_MAX = 127,
};

// A timbre's bytes as §4.6 counts them, from its length word: the transpose (the note byte on
// channel 10), each operator's five register bytes, and C0h's.
enum {
    TIMBRE_TRANSPOSE = 2,
    TIMBRE_MODULATOR = 3, // 20h, 40h, 60h, 80h, E0h at +3 to +7
    TIMBRE_CONNECTION = 8,
    TIMBRE_CARRIER = 9, // the same at +9 to +13
};

// The operator registers in a timbre's byte order, and each voice's modulator offset; its carrier's
// is that plus 3.
static const uint16_t OPL_OPERATOR_REG[5] = {0x20, 0x40, 0x60, 0x80, 0xE0};
static const uint8_t OPL_MODULATOR_OFFSET[OPL_ARRAY_VOICES] = {0, 1, 2, 8, 9, 10, 16, 17, 18};
enum { OPL_CARRIER_OFFSET = 3 };

// F of h = 0-11 (§4.6's frequency table).
static const uint16_t OPL_F[12] = {690, 731, 774, 820, 869, 921, 975, 517, 547, 580, 615, 651};

typedef struct OplChannel {
    const uint8_t *timbre; // the library's 14 bytes, or NULL
    uint8_t modulation;
} OplChannel;

typedef struct OplSlot {
    const uint8_t *timbre;
    int voice;
    bool used;
    uint8_t channel; // the status's low four bits
    uint8_t key;
    uint8_t b0; // the voice's last B0h value
} OplSlot;

// D-1: the one instance's state.
static opl3_chip opl_chip;
static OplChannel opl_channel[OPL_CHANNELS];
static OplSlot opl_slot[OPL_SLOTS];
static bool opl_busy[OPL_VOICES];
static int opl_last_voice;
static bool opl_is_open;
static GtlLibrary opl_library;                                   // D-11
static void (*opl_sink)(void *ctx, uint16_t reg, uint8_t value); // D-3
static void *opl_sink_ctx;

// D-3: the chip gets every write; the sink, when set, sees it after.
static void opl_write(uint16_t reg, uint8_t value)
{
    OPL3_WriteReg(&opl_chip, reg, value);
    if (opl_sink != NULL) {
        opl_sink(opl_sink_ctx, reg, value);
    }
}

static uint16_t opl_array(int voice) { return voice >= OPL_ARRAY_VOICES ? OPL_SECOND_ARRAY : 0; }

// Register reg (20h-E0h) of the voice's modulator (carrier false) or carrier.
static uint16_t opl_operator_reg(int voice, uint16_t reg, bool carrier)
{
    int offset =
        OPL_MODULATOR_OFFSET[voice % OPL_ARRAY_VOICES] + (carrier ? OPL_CARRIER_OFFSET : 0);
    return (uint16_t)(opl_array(voice) + reg + offset);
}

// Register reg (A0h, B0h, C0h) of the voice.
static uint16_t opl_voice_reg(int voice, uint16_t reg)
{
    return (uint16_t)(opl_array(voice) + reg + voice % OPL_ARRAY_VOICES);
}

// D-5: the operator's 20h value: the timbre's byte, with bit 6 added from modulation 64 on.
static uint8_t opl_vibrato(const uint8_t *timbre, int at, int channel)
{
    uint8_t byte = timbre[at];
    return opl_channel[channel].modulation >= OPL_VIBRATO_FROM ? (uint8_t)(byte | OPL_VIBRATO)
                                                               : byte;
}

// D-8: both 20h registers of a sounding note, modulator first.
static void opl_write_vibrato(const OplSlot *slot)
{
    opl_write(opl_operator_reg(slot->voice, 0x20, false),
              opl_vibrato(slot->timbre, TIMBRE_MODULATOR, slot->channel));
    opl_write(opl_operator_reg(slot->voice, 0x20, true),
              opl_vibrato(slot->timbre, TIMBRE_CARRIER, slot->channel));
}

// 40h scaled by vol: the byte's top two bits with 63 - (63 - TL) x vol / 127.
static uint8_t opl_level(uint8_t byte, int vol)
{
    int tl = byte & 0x3F;
    return (uint8_t)((byte & 0xC0) | (OPL_LEVEL_MAX - (OPL_LEVEL_MAX - tl) * vol / OPL_VOLUME_MAX));
}

// D-6: the note number's F and block as A0h and B0h (key on).
static void opl_frequency(int note, uint8_t *a0, uint8_t *b0)
{
    int n = note - 12;
    while (n < 0) {
        n += 12;
    }
    while (n > 95) {
        n -= 12;
    }
    int h = n % 12;
    int f = OPL_F[h];
    int block = h < 7 ? n / 12 - 1 : n / 12;
    if (block < 0) {
        block = 0;
        f /= 2;
    }
    *a0 = (uint8_t)(f & 0xFF);
    *b0 = (uint8_t)(OPL_KEY_ON | block << 2 | f >> 8);
}

// §4.6's step 5: the first free voice after the last assigned, wrapping from 17 to 0; -1 if none.
static int opl_free_voice(void)
{
    for (int k = 1; k <= OPL_VOICES; k++) {
        int v = (opl_last_voice + k) % OPL_VOICES;
        if (!opl_busy[v]) {
            return v;
        }
    }
    return -1;
}

// §4.6's Note On (D-4, D-6, D-9): nothing is claimed or written until slot and voice are found.
static void opl_note_on(int channel, uint8_t key, uint8_t velocity)
{
    if (channel < OPL_FIRST_CHANNEL || channel > OPL_RHYTHM_CHANNEL) {
        return;
    }
    const uint8_t *t = channel == OPL_RHYTHM_CHANNEL ? gtl_find(&opl_library, OPL_RHYTHM_BANK, key)
                                                     : opl_channel[channel].timbre;
    if (t == NULL) {
        return;
    }
    int s = 0;
    while (s < OPL_SLOTS && opl_slot[s].used) {
        s++;
    }
    if (s == OPL_SLOTS) {
        return;
    }
    uint8_t transpose = t[TIMBRE_TRANSPOSE];
    int note = channel == OPL_RHYTHM_CHANNEL
                   ? transpose
                   : key + (transpose >= 0x80 ? transpose - 0x100 : transpose);
    int v = opl_free_voice();
    if (v < 0) {
        return;
    }
    opl_last_voice = v;
    opl_busy[v] = true;
    uint8_t a0;
    uint8_t b0;
    opl_frequency(note, &a0, &b0);
    OplSlot *slot = &opl_slot[s];
    *slot = (OplSlot){t, v, true, (uint8_t)channel, key, b0};

    int vol = 82 + 3 * (velocity >> 3);
    bool additive = (t[TIMBRE_CONNECTION] & 1) != 0;
    for (int op = 0; op < 2; op++) {
        bool carrier = op == 1;
        int at = carrier ? TIMBRE_CARRIER : TIMBRE_MODULATOR;
        for (int r = 0; r < 5; r++) {
            uint8_t value = t[at + r];
            if (r == 0) {
                value = opl_vibrato(t, at, channel);
            } else if (r == 1 && (carrier || additive)) {
                value = opl_level(value, vol);
            }
            opl_write(opl_operator_reg(v, OPL_OPERATOR_REG[r], carrier), value);
        }
    }
    opl_write(opl_voice_reg(v, 0xC0), (uint8_t)((t[TIMBRE_CONNECTION] & 0x0F) | OPL_BOTH_OUTPUTS));
    opl_write(opl_voice_reg(v, 0xA0), a0);
    opl_write(opl_voice_reg(v, 0xB0), b0);
}

// The slot's key-off: its B0h without the key-on bit; the voice and the slot freed.
static void opl_key_off(OplSlot *slot)
{
    opl_write(opl_voice_reg(slot->voice, 0xB0), (uint8_t)(slot->b0 & ~OPL_KEY_ON));
    opl_busy[slot->voice] = false;
    slot->used = false;
}

// D-7: every used slot of that channel and key, lowest first.
static void opl_note_off(int channel, uint8_t key)
{
    for (int s = 0; s < OPL_SLOTS; s++) {
        OplSlot *slot = &opl_slot[s];
        if (slot->used && slot->channel == channel && slot->key == key) {
            opl_key_off(slot);
        }
    }
}

// D-10: every sounding note ended, lowest slot first.
static void opl_all_off(void)
{
    for (int s = 0; s < OPL_SLOTS; s++) {
        if (opl_slot[s].used) {
            opl_key_off(&opl_slot[s]);
        }
    }
}

// D-2: the emulator reset and §4.6's chip state, then every channel, slot and voice as new.
static bool opl_open(MusicSynth *s, int sample_rate)
{
    (void)s;
    (void)sample_rate; // the frames are the emulator's own, AUDIO_RATE a second (AD-5)
    OPL3_Reset(&opl_chip, (uint32_t)AUDIO_RATE);
    opl_write(0x105, 0x01);
    opl_write(0x104, 0x00);
    opl_write(0x001, 0x20);
    opl_write(0x004, 0x60);
    opl_write(0x0BD, 0xC0);
    static const uint8_t operator_init[5] = {0x01, 0x3F, 0xFF, 0x0F, 0x00};
    // Per array, the operator offsets ascending: 00h-05h, 08h-0Dh, 10h-15h.
    for (int array = 0; array < 2; array++) {
        for (int offset = 0; offset < 0x16; offset++) {
            if (offset % 8 > 5) {
                continue;
            }
            for (int r = 0; r < 5; r++) {
                opl_write((uint16_t)(array * OPL_SECOND_ARRAY + OPL_OPERATOR_REG[r] + offset),
                          operator_init[r]);
            }
        }
    }
    for (int v = 0; v < OPL_VOICES; v++) {
        opl_write(opl_voice_reg(v, 0xA0), 0x00);
        opl_write(opl_voice_reg(v, 0xB0), 0x00);
        opl_write(opl_voice_reg(v, 0xC0), 0x00);
    }
    for (int c = 0; c < OPL_CHANNELS; c++) {
        opl_channel[c] = (OplChannel){NULL, 0};
    }
    for (int i = 0; i < OPL_SLOTS; i++) {
        opl_slot[i].used = false;
    }
    for (int v = 0; v < OPL_VOICES; v++) {
        opl_busy[v] = false;
    }
    opl_last_voice = OPL_VOICES - 1;
    opl_is_open = true;
    return true;
}

// §4.6's event, by the status's high four bits (D-4 to D-9, D-13).
static void opl_event(MusicSynth *s, const MidiEvent *ev)
{
    (void)s;
    if (!opl_is_open) {
        return;
    }
    int channel = ev->status & 0x0F;
    int kind = ev->status & 0xF0;
    if (kind == 0x90 && ev->data2 > 0) {
        opl_note_on(channel, ev->data1, ev->data2);
    } else if (kind == 0x80 || kind == 0x90) {
        opl_note_off(channel, ev->data1);
    } else if (kind == 0xB0 && ev->data1 == 1) {
        opl_channel[channel].modulation = ev->data2;
        for (int i = 0; i < OPL_SLOTS; i++) {
            if (opl_slot[i].used && opl_slot[i].channel == channel) {
                opl_write_vibrato(&opl_slot[i]);
            }
        }
    } else if (kind == 0xC0) {
        opl_channel[channel].timbre = gtl_find(&opl_library, 0, ev->data1);
    }
}

// D-10: the notes ended; the channels and the last voice stay (AD-4).
static void opl_reset(MusicSynth *s)
{
    (void)s;
    if (opl_is_open) {
        opl_all_off();
    }
}

// D-12: one emulator frame per frame; zeros when closed.
static void opl_render(MusicSynth *s, int16_t *stereo, int frames)
{
    (void)s;
    for (int i = 0; i < frames; i++) {
        if (opl_is_open) {
            OPL3_Generate(&opl_chip, stereo + 2 * i);
        } else {
            stereo[2 * i] = 0;
            stereo[2 * i + 1] = 0;
        }
    }
}

// D-10: the notes ended, then closed until the next open.
static void opl_close(MusicSynth *s)
{
    (void)s;
    if (opl_is_open) {
        opl_all_off();
        opl_is_open = false;
    }
}

MusicSynth *opl_synth(void)
{
    static MusicSynth synth = {
        .arrangement = "GR1",
        .open = opl_open,
        .reset = opl_reset,
        .event = opl_event,
        .render = opl_render,
        .close = opl_close,
    };
    return &synth;
}

void opl_set_library(const GtlLibrary *lib)
{
    opl_library = lib != NULL ? *lib : (GtlLibrary){NULL, 0, 0};
}

void opl_test_set_sink(void (*write)(void *ctx, uint16_t reg, uint8_t value), void *ctx)
{
    opl_sink = write;
    opl_sink_ctx = ctx;
}
