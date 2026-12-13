// [DR-1.0.1 #368] audio.nuked: nukedopl3.dll's three exported functions, OPL3_Reset,
// OPL3_WriteReg and OPL3_Generate, play one note (TA-1.0.1.12 AD-15, §10 T-1.1; coding plan
// CP_368 S6, §4). The test links the DLL itself: in src/ only audio's opl.c includes opl3.h.
#include <stdint.h>
#include <string.h>

#include "opl3.h"

#include "utest.h"

// The emulator's rate, 49,716 Hz: audio's AUDIO_RATE from TA-1.0.1.12 T-3.1 on.
#define NUKED_RATE 49716u

enum {
    // One window: 0.1 s of frames, each an L, R pair from one OPL3_Generate.
    NUKED_WINDOW_FRAMES = 4972,
    // A sounding note's least peak: a quarter of the measured 4,085, far above the +-1 a released
    // note leaves.
    NUKED_NOTE_PEAK_MIN = 1000,
    // Silence's largest peak: once B0h sets the frequency, the keyed-off carrier at full
    // attenuation still gives +-1 (measured on L and on R), never a note's level.
    NUKED_IDLE_PEAK_MAX = 15,
};

// The chip is 20,960 bytes, the windows 19,888 each: static, off the stack.
static opl3_chip nuked_chip;
static int16_t nuked_window_a[NUKED_WINDOW_FRAMES * 2];
static int16_t nuked_window_b[NUKED_WINDOW_FRAMES * 2];
static int16_t nuked_window_idle[NUKED_WINDOW_FRAMES * 2];

// TA-1.0.1.12 §4.6's open subset, then one note on voice 0 with its key off: OPL3 mode, waveform
// select; a sustaining carrier at x1, the modulator silent; both outputs; F 580, block 4, which
// note 69 (440 Hz) keys on with B0h = 32h.
static const struct {
    uint16_t reg;
    uint8_t value;
} nuked_set_up_writes[] = {
    {0x105, 0x01}, {0x104, 0x00}, {0x001, 0x20}, {0x020, 0x21}, {0x023, 0x21}, {0x040, 0x3F},
    {0x043, 0x00}, {0x060, 0xF0}, {0x063, 0xF0}, {0x080, 0x0F}, {0x083, 0x0F}, {0x0E0, 0x00},
    {0x0E3, 0x00}, {0x0C0, 0x30}, {0x0A0, 0x44}, {0x0B0, 0x12},
};

static void nuked_set_up(opl3_chip *chip)
{
    for (size_t i = 0; i < sizeof nuked_set_up_writes / sizeof nuked_set_up_writes[0]; i++) {
        OPL3_WriteReg(chip, nuked_set_up_writes[i].reg, nuked_set_up_writes[i].value);
    }
}

static void nuked_key_on(opl3_chip *chip) { OPL3_WriteReg(chip, 0x0B0, 0x32); }

static void nuked_render_window(opl3_chip *chip, int16_t *frames)
{
    for (int i = 0; i < NUKED_WINDOW_FRAMES; i++) {
        OPL3_Generate(chip, &frames[2 * i]);
    }
}

// The largest |sample| of one channel (0 left, 1 right) over every frame of a window.
static int nuked_window_peak(const int16_t *frames, int channel)
{
    int peak = 0;
    for (int i = 0; i < NUKED_WINDOW_FRAMES; i++) {
        int sample = frames[2 * i + channel];
        int magnitude = sample < 0 ? -sample : sample;
        if (magnitude > peak) {
            peak = magnitude;
        }
    }
    return peak;
}

UTEST(nuked, silent_before_the_key_on)
{
    OPL3_Reset(&nuked_chip, NUKED_RATE);
    nuked_set_up(&nuked_chip);
    nuked_render_window(&nuked_chip, nuked_window_idle);

    ASSERT_LE(nuked_window_peak(nuked_window_idle, 0), NUKED_IDLE_PEAK_MAX);
    ASSERT_LE(nuked_window_peak(nuked_window_idle, 1), NUKED_IDLE_PEAK_MAX);
}

UTEST(nuked, a_note_sounds)
{
    OPL3_Reset(&nuked_chip, NUKED_RATE);
    nuked_set_up(&nuked_chip);
    nuked_render_window(&nuked_chip, nuked_window_idle);
    nuked_key_on(&nuked_chip);
    nuked_render_window(&nuked_chip, nuked_window_a);

    // The first frame after the key-on is still silent (measured 0 and -1), so only a peak over
    // the later frames passes.
    EXPECT_LE(nuked_window_a[0], NUKED_IDLE_PEAK_MAX);
    EXPECT_GE(nuked_window_a[0], -NUKED_IDLE_PEAK_MAX);
    EXPECT_LE(nuked_window_a[1], NUKED_IDLE_PEAK_MAX);
    EXPECT_GE(nuked_window_a[1], -NUKED_IDLE_PEAK_MAX);
    ASSERT_GE(nuked_window_peak(nuked_window_a, 0), NUKED_NOTE_PEAK_MIN);
    ASSERT_GE(nuked_window_peak(nuked_window_a, 1), NUKED_NOTE_PEAK_MIN);
}

UTEST(nuked, reset_starts_again)
{
    OPL3_Reset(&nuked_chip, NUKED_RATE);
    nuked_set_up(&nuked_chip);
    nuked_render_window(&nuked_chip, nuked_window_idle);
    nuked_key_on(&nuked_chip);
    nuked_render_window(&nuked_chip, nuked_window_a);
    ASSERT_GE(nuked_window_peak(nuked_window_a, 0), NUKED_NOTE_PEAK_MIN);
    ASSERT_GE(nuked_window_peak(nuked_window_a, 1), NUKED_NOTE_PEAK_MIN);

    // The same chip, still sounding, is reset and plays the note again.
    OPL3_Reset(&nuked_chip, NUKED_RATE);
    nuked_set_up(&nuked_chip);
    nuked_render_window(&nuked_chip, nuked_window_idle);
    ASSERT_LE(nuked_window_peak(nuked_window_idle, 0), NUKED_IDLE_PEAK_MAX);
    ASSERT_LE(nuked_window_peak(nuked_window_idle, 1), NUKED_IDLE_PEAK_MAX);
    nuked_key_on(&nuked_chip);
    nuked_render_window(&nuked_chip, nuked_window_b);

    ASSERT_EQ(memcmp(nuked_window_a, nuked_window_b, sizeof nuked_window_a), 0);
}

UTEST_MAIN()
