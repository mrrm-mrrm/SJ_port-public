// [DR-1.0.1 #370] [DR-1.0.1 #371] [DR-1.0.1 #372] [DR-1.0.1 #373] [DR-1.0.1 #374] Private to audio
// (not in its HEADERS): C12's constants and its components' types and calls for audio's own files
// and tests (TA-1.0.1.12 §4.1, §4.4-§4.7, §4.10; coding plans CP_370 S4, D-4, CP_371 S1, CP_372 S1,
// CP_373 S1, CP_374 S2). The tests reach it through their own include directory, src/audio; no
// other module sees it.
#ifndef SJ_AUDIO_AUDIO_INTERNAL_H
#define SJ_AUDIO_AUDIO_INTERNAL_H

// [DR-1.0.1 #374] AudioCall, for the call hook's storage.
#include "audio/audio_test.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// TA-1.0.1.12 §4.1's constants. [DR-1.0.1 #379] The two gains were kept by ear against the GOG
// game (TA Q-1, answered 2026-12-13).
enum {
    AUDIO_RATE = 49716,       // frames a second (AD-5)
    AUDIO_TICK_HZ = 120,      // sequencer services a second
    AUDIO_SAMPLE_MAX = 24000, // bytes: Mel's sample buffer
    SEQ_NOTES = 32,           // the sequencer's note slots
    OPL_VOICES = 18,          // the synth's two-operator voices
    OPL_SLOTS = 20,           // the synth's note slots
    XMI_PEAK_MAX = 18,        // the most notes a song may queue at once (AD-11)
    AUDIO_MUSIC_GAIN = 256,   // the music's gain in the mix, of 256 (AD-9)
    AUDIO_EFFECT_GAIN = 121,  // the effect's gain in the mix, of 256 (AD-9)
};

// ------------------------------------------------------------------------------------ the readers
// Each takes a whole file's bytes and returns views into them, allocating nothing; false refuses
// the file (AD-10) and leaves *out all zero. Success fills every field.

// A song (SJ:formats/XMI.md#Layout): the first FORM XMID inside the top level's first CAT XMID, in
// it the first TIMB before the first EVNT, which ends the walk. EVNT is walked once to its first
// end of track (FF 2F), accepting interval bytes 01h-7Fh; 9n key velocity and a duration of 1 or
// more as a variable-length number of at most 4 bytes; Bn 01 value; Cn program; FF metas (any type
// and data bytes). It refuses a missing or cut chunk, a TIMB below 2 bytes or whose count passes
// it, an event cut by the chunk's end, an interval byte 00, a data byte of 80h or more, a duration
// 0, a stream without an end of track, any other status or controller, an end tick above INT32_MAX,
// and a song whose peak_notes exceeds XMI_PEAK_MAX (CP_370 D-5 to D-7).
typedef struct XmiSong {
    const uint8_t *evnt; // EVNT's payload
    size_t evnt_size;
    const uint8_t *timb; // TIMB's entries, {patch, bank} each; NULL and 0 without the chunk
    int timb_count;
    int end_tick;   // the tick of the end of track
    int peak_notes; // the most notes queued at once: at each note, the notes whose start tick plus
                    // duration is later than its tick, with it (TA-1.0.1.12 §4.5)
} XmiSong;
bool xmi_parse(const void *data, size_t size, XmiSong *out);

// The timbre library (SJ:formats/ADLIB.md#.AD: the Global Timbre Library): data and size are the
// file, count the 6-byte header entries before the first whose bank byte is FFh. It refuses a
// header that reaches the file's end without that entry, an entry whose offset leaves fewer than 14
// bytes, and a timbre whose length word is not 0Eh (CP_370 D-8).
typedef struct GtlLibrary {
    const uint8_t *data;
    size_t size;
    int count;
} GtlLibrary;
bool gtl_parse(const void *data, size_t size, GtlLibrary *out);
// The first entry with that bank and patch: its timbre's 14 bytes (the length word first), or NULL.
const uint8_t *gtl_find(const GtlLibrary *lib, uint8_t bank, uint8_t patch);

// A sample (SJ:formats/VOC.md#Layout): the 20-byte signature, a header size of 1Ah or more inside
// the file, the check word for the version, then at the header size exactly one type-1 block of
// codec 0 with at least one sample, inside the file, and the end byte 00 as the file's last byte.
// pcm: the samples (8-bit unsigned); rate = 1,000,000 / (256 - the time constant) (CP_370 D-9).
typedef struct VocSample {
    const uint8_t *pcm;
    int count;
    int rate;
} VocSample;
bool voc_parse(const void *data, size_t size, VocSample *out);

// [DR-1.0.1 #371] -------------------------------------------------------------- the music synth
// TA-1.0.1 §4.12's seam (REQ:NFR-5): the sequencer and Mel reach a synth only through it.
typedef struct MidiEvent {
    uint8_t status;
    uint8_t data1;
    uint8_t data2;
} MidiEvent;
typedef struct MusicSynth {
    const char *arrangement; // XMI suffix: "GR1" for AdLib
    bool (*open)(struct MusicSynth *s, int sample_rate);
    void (*reset)(struct MusicSynth *s); // all notes off: song start and stop
    void (*event)(struct MusicSynth *s, const MidiEvent *ev);
    void (*render)(struct MusicSynth *s, int16_t *stereo, int frames);
    void (*close)(struct MusicSynth *s);
} MusicSynth;

// [DR-1.0.1 #371] ---------------------------------------------------------------- the sequencer
// TA-1.0.1.12 §4.5 (coding plan CP_371 D-1 to D-6): a state machine over one song's EVNT bytes with
// no clock of its own; its caller's seq_service calls give it its rate. Only seq.c touches a Seq's
// fields; a Seq of zeros is a stopped one. It runs where its caller runs (the fill, under the
// device's lock: §4.1) and allocates nothing, reads no file and logs nothing.
typedef enum SeqStatus { SEQ_STOPPED, SEQ_PLAYING, SEQ_DONE } SeqStatus; // AIL's 0, 1, 2
typedef struct SeqObserver {
    void (*event)(void *ctx, int tick, const MidiEvent *ev); // each event sent to the synth
    void (*end)(void *ctx, int tick);                        // the end of track
    void *ctx;
} SeqObserver;

// A note slot: free, or holding the Note On's channel (its status's low four bits), key and count.
typedef struct SeqSlot {
    bool used;
    uint8_t channel;
    uint8_t key;
    int count;
} SeqSlot;

typedef struct Seq {
    const uint8_t *evnt; // the playing song's EVNT bytes (a view)
    size_t pos;          // the read position in them
    int interval;        // the interval counter
    SeqSlot slot[SEQ_NOTES];
    SeqStatus status;
    int64_t services; // services since the start: at most the end tick while playing
    MusicSynth *synth;
    SeqObserver observer; // a copy; zeros without one
} Seq;

// Sets every field of *q, whatever it held (a playing song's queued notes get no Note Off), the
// status playing; sends nothing. It keeps song->evnt and reads nothing else of *song; synth is not
// NULL; observer may be NULL, and either of its functions alone. Precondition (D-2): the bytes are
// as xmi_parse accepts them (any peak): every event whole, every interval 1-127, every duration 1
// or more, an end of track reached; no bound is checked. They must outlive the play (until
// seq_stop, the done status or the next seq_start); *song and *observer need not.
void seq_start(Seq *q, const XmiSong *song, MusicSynth *synth, const SeqObserver *observer);
// One of the 120 services a second; nothing unless the status is playing. In order: the slots'
// Note Offs, the events due, the service count up by one (also at the done service: D-3). An event
// sent in the k-th service since the start carries tick k - 1; each goes to synth->event, then to
// the observer's event. At the end of track the status becomes done, then the observer's end gets
// the tick; queued notes then get no Note Off from the sequencer (D-6).
void seq_service(Seq *q);
// Nothing unless the status is playing: -1. Otherwise the Note Off of every used slot, lowest slot
// first, at the stop's tick (the service count), the status stopped; returns that tick.
int seq_stop(Seq *q);
SeqStatus seq_status(const Seq *q);

// [DR-1.0.1 #372] --------------------------------------------------------------- the OPL synth
// TA-1.0.1.12 §4.6 (coding plan CP_372 D-1 to D-13): AIL's FM voice logic over Nuked-OPL3. Its
// state is opl.c's statics, of fixed size; event, reset and render may run in the fill.
// D-1: the one instance, arrangement "GR1"; its five functions ignore their MusicSynth argument.
// open always returns true and makes AUDIO_RATE frames a second whatever rate it is given (D-2);
// after close, event and reset do nothing and render gives zeros until the next open (D-10).
MusicSynth *opl_synth(void);
// D-11: a copy of *lib, whose bytes must outlive the open synth; NULL is an empty library.
void opl_set_library(const GtlLibrary *lib);
// D-3: write sees each register write, in order, after the emulator has it, with ctx; NULL clears
// it. The setting holds across open and close.
void opl_test_set_sink(void (*write)(void *ctx, uint16_t reg, uint8_t value), void *ctx);

// [DR-1.0.1 #373] ------------------------------------------------------------------- the mixer
// TA-1.0.1.12 §4.7 (coding plan CP_373 D-1 to D-10): one effect at a time, the mix and the 120-Hz
// service. Its state is mixer.c's statics, zero at the process's start; it takes no lock and calls
// no host function. D-2: while a device runs, the caller makes mixer_set_music, mixer_effect_start
// and mixer_effect_cut between host_audio_lock and host_audio_unlock; mixer_service runs in virtual
// time, where no fill runs.
// D-3: stores both, each read on its own (no synth: music 0; no seq: no service, the counter runs
// on); calls neither and leaves the counter and the effect as they are. NULL, NULL: no music.
void mixer_set_music(Seq *seq, MusicSynth *synth);
// D-4: a copy of *sample from its first frame, replacing a playing effect at once. *sample need
// not outlive the call; its bytes must, until a cut, the next start or the end. Precondition
// (AD-11, as voc_parse accepts): count 1 or more and rate above 0; nothing is checked.
void mixer_effect_start(const VocSample *sample);
// No effect from the next frame; with none playing, nothing.
void mixer_effect_cut(void);
// Real time: host's fill (HostAudioFill). Writes every frame of stereo, L then R: the synth's frame
// (one render call a frame) and the effect mixed by the gains, held to int16_t; after each frame
// the counter gains AUDIO_TICK_HZ, and at AUDIO_RATE or more it loses AUDIO_RATE and seq_service
// runs with a seq set (D-7, D-8). frames <= 0 writes nothing; ctx is not read.
void mixer_render(void *ctx, int16_t *stereo, int frames);
// Virtual time (D-9): count calls of seq_service with a seq set; nothing for count <= 0. Nothing is
// rendered; the effect and the counter are left as they are.
void mixer_service(int count);
// D-10, for audio's tests alone: every static as at the process's start (no music, no effect, the
// counter 0). Mel never calls it: the counter outlives its starts (AD-6).
void mixer_test_reset(void);

// [DR-1.0.1 #374] ------------------------------------------------------------- the call hook
// TA-1.0.1.12 §4.10 (coding plan CP_374 D-12): the hook's storage, defined in mel.c and set by
// audio_test.c's audio_test_set_call_hook, so sjport links no test code. NULL fn: no hook.
typedef struct MelCallHook {
    void (*fn)(const AudioCall *call, void *ctx);
    void *ctx;
} MelCallHook;
extern MelCallHook mel_call_hook;

#endif
