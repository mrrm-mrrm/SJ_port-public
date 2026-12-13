// [DR-1.0.1 #35] [DR-1.0.1 #39] [DR-1.0.1 #40] [DR-1.0.1 #42] [DR-1.0.1 #43] [DR-1.0.1 #84]
// [DR-1.0.1 #379] sjport_probe's shared parts (TA-1.0.1.1 §4.11, AD-17; coding plan CP_35 S8): the
// options, probe.tsv, the verdicts and the exit rule (CP_43 D-2), the test pattern and palette, the
// picture check, and the modes, each in its own source (probe.c: main and window; probe_input.c:
// input; probe_clock.c: clock; probe_fade.c: fade; probe_modules.c: modules; #84 probe_gui.c: gui;
// #379 probe_sound.c: sound). Later modes add their files.
#ifndef SJ_TESTS_PROBE_PROBE_H
#define SJ_TESTS_PROBE_PROBE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { PROBE_W = 320, PROBE_H = 200, PROBE_RAMP = 240 };

typedef struct ProbeOptions {
    const char *mode;
    long frames;     // 0: until closed
    bool automatic;  // --auto: the mode's scripted checks
    const char *out; // NULL: the working directory
} ProbeOptions;

// [DR-1.0.1 #43] probe_tsv_open is probe.c's own now: the SJ entry opens probe.tsv once, before the
// mode runs, and writes the env rows (CP_43 D-2, D-4).

// A row "mode key value" (value from a printf format) to stdout and to probe.tsv's text, which
// keeps 1 MiB (rows beyond go to stdout only, and a final "truncated" row records it). The file
// is rewritten at most twice a second; false when a write fails.
bool probe_row(const char *mode, const char *key, const char *fmt, ...);

// Rewrites probe.tsv when it is due (half a second since the last write), or now when final
// (adding the "truncated" row if rows were dropped). False when the write fails.
bool probe_tsv_flush(bool final);

// A path under --out (or the working directory) for a file the mode saves; false when too long.
bool probe_out_path(char *path, size_t size, const char *name);

// ----------------------------------------------------------------------- verdicts (CP_43 D-2)

// [DR-1.0.1 #43] Moved here from probe_input.c: one verdict type for every mode.
typedef enum ProbeVerdict { PROBE_FAIL, PROBE_PASS, PROBE_SKIP } ProbeVerdict;

// [DR-1.0.1 #43] The one verdict path: a row "check <name> pass|fail|skip <detail>" (detail from a
// printf format). SJPORT_PROBE_FAIL=<name> turns the verdict of exactly that name into a fail with
// " (injected)" after its detail (CP_43 D-3); a fail is counted; a row that cannot be written
// makes the exit rule's 0 a 1.
void probe_check(const char *name, ProbeVerdict verdict, const char *fmt, ...);

// [DR-1.0.1 #43] A verdict whose row the mode writes in its own format (interactive input's
// geometry and picture): pass after SJPORT_PROBE_FAIL, a fail counted.
bool probe_verdict(const char *name, bool pass);

// [DR-1.0.1 #43] " (injected)" when SJPORT_PROBE_FAIL names the verdict, else "": the note a row in
// the mode's own format appends to its detail.
const char *probe_injected(const char *name);

// [DR-1.0.1 #43] The failed verdicts so far.
int probe_check_failures(void);

// [DR-1.0.1 #43] The exit rule (CP_43 D-2), applied once after the dispatch: a run whose code would
// be 0 exits 1 when a verdict failed; every other code stays.
static inline int probe_exit_code(int code, int failures)
{
    return code == 0 && failures > 0 ? 1 : code;
}

// [DR-1.0.1 #43] clock's unfocused and minimized checks need this much raw time for a figure (TA
// §4.11: 3 s); probe.rules checks the rate verdict with it.
#define PROBE_MIN_STATE_NS (3LL * 1000000000LL)

// [DR-1.0.1 #43] A rate's verdict (CP_43 D-5): count per second over raw_ns. Under min_raw_ns it is
// a fail when required (a real driver), else a skip; otherwise a pass inside [low, high], both
// edges included, and never a pass without raw time.
static inline ProbeVerdict probe_rate_verdict(unsigned long long count, long long raw_ns,
                                              double low, double high, long long min_raw_ns,
                                              bool required)
{
    if (raw_ns < min_raw_ns) {
        return required ? PROBE_FAIL : PROBE_SKIP;
    }
    if (raw_ns <= 0) {
        return PROBE_FAIL;
    }
    double rate = (double)count * 1e9 / (double)raw_ns;
    return rate >= low && rate <= high ? PROBE_PASS : PROBE_FAIL;
}

// [DR-1.0.1 #379] sound's song (TA-1.0.1.12 §4.10, §8 row T-4.3; coding plan CP_379 D-7): song 5's
// end tick 5,759 is 5,760 services at 120 Hz, 48.000 s, judged with C1 T-2.3's tolerance of 1 %.
#define PROBE_SONG_NS (48LL * 1000000000LL)
#define PROBE_SONG_TOLERANCE_NS (PROBE_SONG_NS / 100)

// [DR-1.0.1 #379] The song's verdict: a skip when not judged (Mel silent, or a driver paced by
// sleeping), a fail when the song did not end, else a pass inside [47.52 s, 48.48 s], both edges
// included.
static inline ProbeVerdict probe_song_verdict(long long ns, bool ended, bool judged)
{
    if (!judged) {
        return PROBE_SKIP;
    }
    if (!ended) {
        return PROBE_FAIL;
    }
    return ns >= PROBE_SONG_NS - PROBE_SONG_TOLERANCE_NS &&
                   ns <= PROBE_SONG_NS + PROBE_SONG_TOLERANCE_NS
               ? PROBE_PASS
               : PROBE_FAIL;
}

// [DR-1.0.1 #379] SDL_AUDIO_DRIVER's value names a driver paced by sleeping whole milliseconds
// rather than by a sample clock: its text up to the first comma (SDL tries the list in order) is
// "dummy" or "disk", letter case ignored. NULL and "" name none (CP_379 D-7, D-8).
static inline bool probe_audio_paced_by_sleep(const char *value)
{
    if (value == NULL) {
        return false;
    }
    static const char *const paced[] = {"dummy", "disk"};
    for (size_t k = 0; k < sizeof paced / sizeof paced[0]; k++) {
        size_t i = 0;
        for (; paced[k][i] != '\0'; i++) {
            char c = value[i];
            if (c >= 'A' && c <= 'Z') {
                c = (char)(c - 'A' + 'a');
            }
            if (c != paced[k][i]) {
                break;
            }
        }
        if (paced[k][i] == '\0' && (value[i] == '\0' || value[i] == ',')) {
            return true;
        }
    }
    return false;
}

// [DR-1.0.1 #379] The phases' verdict (CP_379 D-5, D-7): a skip without a real video driver (the
// dummy driver refuses the minimize), else a pass when the song played through PROBE_MIN_STATE_NS
// unfocused and as long minimized, with the busy block inside it.
static inline ProbeVerdict probe_phases_verdict(long long unfocused_ns, long long minimized_ns,
                                                bool busy_done, bool real_video)
{
    if (!real_video) {
        return PROBE_SKIP;
    }
    return unfocused_ns >= PROBE_MIN_STATE_NS && minimized_ns >= PROBE_MIN_STATE_NS && busy_done
               ? PROBE_PASS
               : PROBE_FAIL;
}

// ------------------------------------------------------------------------- pattern and picture

// The window pattern: 16 x 16 swatches of all 256 indices, 1-pixel checkers, a grid, a 1-pixel
// frame in colour 12 on the picture's four edges.
void probe_pattern(uint8_t screen[64000]);

// Entries 0-15 EGA-style colours, 16-255 the hue ramp (6-bit components).
void probe_palette(uint8_t pal[768], uint8_t ramp[PROBE_RAMP * 3]);

// Nanoseconds of the C library's real-time clock (timespec_get), which host does not read; the
// probe measures raw intervals with it.
long long probe_now_ns(void);

// [DR-1.0.1 #40] Moved from probe_input.c (coding plan CP_40 D-9): CP_35 D-14's check of a
// read-back of w x h RGB24 pixels: black outside the picture rectangle; when the rectangle is at
// least 320 x 200, every picture pixel's colour at its centre; inside, only colours of the screen's
// entries in use (unfiltered: no blend at any scale). The detail describes what was found.
bool probe_picture_check(const uint8_t *rgb, int w, int h, char *detail, size_t size);

// [DR-1.0.1 #40] Moved from probe_input.c: reads the output back into png_name under --out and
// checks it (probe_picture_check); false with "no read-back" when nothing is drawn.
bool probe_picture(const char *png_name, char *detail, size_t size);

// ---------------------------------------------------------------------------------- the modes

// [DR-1.0.1 #43] Each returns its own code only (closed, a row not written, modules' box and
// close); the verdicts reach the exit code through the exit rule.
int probe_input(const ProbeOptions *options);

// [DR-1.0.1 #39] probe_clock.c: engine/tick's clocks against the raw clock for 60 s.
int probe_clock(const ProbeOptions *options);

// [DR-1.0.1 #40] probe_fade.c: engine/draw's mode set and timed fades of the pattern.
int probe_fade(const ProbeOptions *options);

// [DR-1.0.1 #42] probe_modules.c (coding plan CP_42 D-6): two fake modules switching through
// proc_exec. Module A runs as the probe's SJ entry (the mode), module B as its SF3 entry; each
// entry checks the program image, the kept screen and DAC, the mode set and lib_init's slots.
int probe_modules(const ProbeOptions *options);
void probe_modules_b(int16_t start_mode);

// [DR-1.0.1 #43] probe_modules_finish went into probe_main's exit row (CP_43 D-2).

// [DR-1.0.1 #84] probe_gui.c (TA-1.0.1.3 §4.12; coding plan CP_84 D-21): the GUI by hand on the
// installation SJPORT_GAME_DIR names; 0 when closed.
int probe_gui(const ProbeOptions *options);

// [DR-1.0.1 #379] probe_sound.c (TA-1.0.1.12 §4.10; coding plan CP_379 D-1 to D-6): Mel's song 5
// timed by the raw clock and two effects, on the installation SJPORT_GAME_DIR names.
int probe_sound(const ProbeOptions *options);

#endif
