// [DR-1.0.1 #34] [DR-1.0.1 #35] [DR-1.0.1 #37] [DR-1.0.1 #38] [DR-1.0.1 #39] [DR-1.0.1 #40]
// [DR-1.0.1 #42] [DR-1.0.1 #43] [DR-1.0.1 #84] [DR-1.0.1 #379] sjport_probe: a test program, never
// shipped, that drives C1's modules for runtime checks and prints its measurements to stdout and
// probe.tsv (TA-1.0.1.1 §4.11, AD-17; coding plans CP_34 S7, CP_35 S8, CP_37 D-13, CP_39 D-9, CP_40
// D-9, CP_42 D-6, CP_43 D-2). T-2.x add modes to the table below. The selected mode runs as the
// probe's SJ entry, between app_start and app_stop, through app_dispatch, and ends with
// proc_exit(<its exit code>); the modules mode also execs to the probe's SF3 entry and back. The
// entry's first call opens probe.tsv and writes the env rows (driver, renderer, display, refresh,
// cores); every verdict goes through probe_check or probe_verdict; after the dispatch the exit rule
// (probe_exit_code) applies once and the last row is "<mode> exit <code>".
//
//   sjport_probe <mode> [--frames N] [--auto] [--out DIR]
//     window    a 256-colour test pattern with palette cycling (host only); interactive: ends when
//               the window is closed, or after N palette steps with --frames
//     input     every host event, engine/input's ring records, BIOS flags and mouse position,
//               window, focus and pointer change, stall, and a check of the picture after each
//               window change, over the pattern drawn through engine/draw with the software
//               cursor at the mouse position; interactive as window, 70 steps a second; --auto
//               runs the scripted checks instead and ends by itself
//     clock     g_timer_ticks and bios_ticks() against the raw clock over 60 s as a game's frame
//               loop, with a 2-s busy block that must count as a stall; a row per raw second and
//               per stall, then its checks; ends by itself (or when closed); --frames has no effect
//     fade      engine/draw's mode set, then timed fades of the pattern (in, then per cycle out,
//               in, out, in_timed), each with its content and a picture; --frames N runs N cycles
//               (default 1); its checks, then it ends by itself (or when closed)
//     modules   two fake modules, A (the SJ entry) and B (the SF3 entry), switching through
//               proc_exec: at each entry the checks of the program image, the kept screen and
//               DAC, lib_init's mode set and slots, then the pattern (B's upside down) with the
//               cursor in a game's frame loop; Space switches, F10 pauses until a key, E calls
//               error_exit(103), Ctrl+Shift+Esc or a close ends the run; --frames N switches
//               after 35 frames and ends after N entries
//     gui       (#84, TA-1.0.1.3 §4.12) on the installation SJPORT_GAME_DIR names: the title
//               picture, PLAY.BTN's buttons, a list with its slider, a text input and the SPHERE
//               animation under the dispatcher; M, G, Y, I, S open the message, paged, confirm,
//               input and status boxes, F10 the pause box; a row per result; interactive: ends
//               when the window is closed; --frames has no effect
//     sound     (#379, TA-1.0.1.12 §4.10) on the installation SJPORT_GAME_DIR names, its four
//               files checked first: Mel started, song 5 timed by the raw clock from the play to
//               the first mel_music_is_playing of 0 (at most 60 s) in a game's frame loop, with a
//               2-s busy block and the window minimized from raw 20 s to 30 s inside it, a bar
//               reaching the right edge at 48 s; then effect 6 cut after 1 s by effect 4; a row
//               per second and per step, then its checks; ends by itself (or when closed);
//               --frames has no effect
//     --auto    input only
//     --out     where probe.tsv and saved pictures go (created with its parents); default the
//               working directory
//
// Exit codes: 0 when closed (modules: 2), after --frames, when every --auto check passed, or when
// clock, fade or sound ran to its end, each with no verdict failed; 1 when host cannot start,
// probe.tsv cannot be written, any verdict failed (an interactive input's geometry or picture
// included: the exit rule), clock, fade or sound was closed, or after modules' error box; 2 for a
// missing or unknown mode or a bad option, and after modules' Ctrl+Shift+Esc or close;
// [DR-1.0.1 #84] [DR-1.0.1 #379] 2 also for gui or sound without SJPORT_GAME_DIR (unset or empty):
// "<mode> needs SJPORT_GAME_DIR", before anything starts.
//
// [DR-1.0.1 #43] SJPORT_PROBE_FAIL=<name> (tests only, CP_43 D-3) fails every verdict named <name>.

// [DR-1.0.1 #43] main's getenv is the C library's; MSVC's CRT asks for _dupenv_s instead, which is
// not portable C.
#define _CRT_SECURE_NO_WARNINGS
#include "probe.h"

#include "app/app.h"
#include "engine/proc/proc.h"
#include "host/host.h"
#include "host/host_test.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #379] needs_game: the mode reads the installation SJPORT_GAME_DIR names (CP_379 D-1).
typedef struct ProbeMode {
    const char *name;
    int (*run)(const ProbeOptions *options);
    bool needs_game;
} ProbeMode;

// ------------------------------------------------------------------------------------ probe.tsv

// [DR-1.0.1 #35] CP_35 D-13: 1 MiB of text, with room kept for the final "truncated" row.
enum { PROBE_TSV_TEXT = 1024 * 1024, PROBE_TSV_RESERVE = 64 };
#define PROBE_FLUSH_NS 500000000LL

// [DR-1.0.1 #35] The text grows to 1 MiB; --out's folder for probe_out_path; the write state for
// probe_tsv_flush (CP_35 D-13).
typedef struct ProbeTsv {
    char dir[1024];
    char path[1024];
    char text[PROBE_TSV_TEXT];
    size_t len;
    long dropped;         // rows kept from the file once the text was full
    bool dirty;           // rows not yet written
    bool written;         // written at least once
    long long last_write; // probe_now_ns of the last write
} ProbeTsv;

static ProbeTsv probe_tsv;

// [DR-1.0.1 #35] New: paths for the pictures a mode saves next to probe.tsv (probe.h).
bool probe_out_path(char *path, size_t size, const char *name)
{
    int n = snprintf(path, size, "%s%s", probe_tsv.dir, name);
    return n >= 0 && (size_t)n < size;
}

// [DR-1.0.1 #35] [DR-1.0.1 #43] Keeps --out's folder and starts the write state (CP_35 D-13);
// static from #43: only probe_entry opens it (CP_43 D-2).
static bool probe_tsv_open(const ProbeOptions *options)
{
    int n;
    if (options->out != NULL) {
        if (!host_make_dirs(options->out)) {
            fprintf(stderr, "sjport_probe: cannot create '%s'\n", options->out);
            return false;
        }
        n = snprintf(probe_tsv.dir, sizeof probe_tsv.dir, "%s/", options->out);
    } else {
        n = snprintf(probe_tsv.dir, sizeof probe_tsv.dir, "%s", "");
    }
    if (n < 0 || (size_t)n >= sizeof probe_tsv.dir ||
        !probe_out_path(probe_tsv.path, sizeof probe_tsv.path, "probe.tsv")) {
        fprintf(stderr, "sjport_probe: --out path too long\n");
        return false;
    }
    printf("mode\tkey\tvalue\n");
    fflush(stdout);
    n = snprintf(probe_tsv.text, sizeof probe_tsv.text, "mode\tkey\tvalue\n");
    probe_tsv.len = (size_t)n;
    probe_tsv.dropped = 0;
    probe_tsv.dirty = true;
    probe_tsv.written = false;
    return true;
}

// [DR-1.0.1 #35] New: at most two writes a second, and the "truncated" row at the end (CP_35
// D-13).
bool probe_tsv_flush(bool final)
{
    long long now = probe_now_ns();
    if (!final &&
        (!probe_tsv.dirty || (probe_tsv.written && now - probe_tsv.last_write < PROBE_FLUSH_NS))) {
        return true;
    }
    if (final && probe_tsv.dropped > 0) {
        size_t room = sizeof probe_tsv.text - probe_tsv.len;
        int n = snprintf(probe_tsv.text + probe_tsv.len, room, "probe\ttruncated\t%ld rows\n",
                         probe_tsv.dropped);
        if (n > 0 && (size_t)n < room) {
            probe_tsv.len += (size_t)n;
            probe_tsv.dirty = true;
        }
        printf("probe\ttruncated\t%ld rows\n", probe_tsv.dropped);
        fflush(stdout);
        probe_tsv.dropped = 0;
    }
    if (!probe_tsv.dirty && probe_tsv.written) {
        return true;
    }
    probe_tsv.last_write = now;
    probe_tsv.written = true;
    probe_tsv.dirty = false;
    if (!host_save_file(probe_tsv.path, probe_tsv.text, probe_tsv.len)) {
        fprintf(stderr, "sjport_probe: cannot write '%s'\n", probe_tsv.path);
        return false;
    }
    return true;
}

// [DR-1.0.1 #35] Replaces probe_tsv_row: the value from a printf format; rows beyond 1 MiB go to
// stdout only (CP_35 D-13).
bool probe_row(const char *mode, const char *key, const char *fmt, ...)
{
    char value[512];
    va_list ap;
    va_start(ap, fmt);
    int v = vsnprintf(value, sizeof value, fmt, ap);
    va_end(ap);
    if (v < 0) {
        value[0] = '\0';
    }
    printf("%s\t%s\t%s\n", mode, key, value);
    fflush(stdout);
    if (probe_tsv.dropped == 0) {
        size_t room = sizeof probe_tsv.text - PROBE_TSV_RESERVE - probe_tsv.len;
        int n = snprintf(probe_tsv.text + probe_tsv.len, room, "%s\t%s\t%s\n", mode, key, value);
        if (n >= 0 && (size_t)n < room) {
            probe_tsv.len += (size_t)n;
            probe_tsv.dirty = true;
            return probe_tsv_flush(false);
        }
        // The cut row is not kept.
        probe_tsv.text[probe_tsv.len] = '\0';
    }
    probe_tsv.dropped++;
    return true;
}

// ------------------------------------------------------------------------ verdicts (CP_43 D-2)

// [DR-1.0.1 #43] SJPORT_PROBE_FAIL (NULL: none), the failed verdicts, and whether a check row could
// not be written.
static const char *probe_fail_name;
static int probe_failures;
static bool probe_check_unwritten;

// [DR-1.0.1 #43] Extern (probe.h): exact names only (CP_43 D-3).
const char *probe_injected(const char *name)
{
    return probe_fail_name != NULL && strcmp(name, probe_fail_name) == 0 ? " (injected)" : "";
}

// [DR-1.0.1 #43] Extern (probe.h); replaces the modes' own clock_check, fade_check, modules_check
// and input's probe_check.
void probe_check(const char *name, ProbeVerdict verdict, const char *fmt, ...)
{
    char detail[480];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(detail, sizeof detail, fmt, ap);
    va_end(ap);
    if (n < 0) {
        detail[0] = '\0';
    }
    const char *note = probe_injected(name);
    if (note[0] != '\0') {
        verdict = PROBE_FAIL;
    }
    static const char *const words[] = {"fail", "pass", "skip"};
    if (!probe_row("check", name, "%s %s%s", words[verdict], detail, note)) {
        probe_check_unwritten = true;
    }
    probe_failures += verdict == PROBE_FAIL;
}

// [DR-1.0.1 #43] Extern (probe.h).
bool probe_verdict(const char *name, bool pass)
{
    if (probe_injected(name)[0] != '\0') {
        pass = false;
    }
    probe_failures += !pass;
    return pass;
}

// [DR-1.0.1 #43] Extern (probe.h).
int probe_check_failures(void) { return probe_failures; }

// [DR-1.0.1 #43] CP_43 D-4: the env rows after the header; false when one cannot be written.
static bool probe_env_rows(void)
{
    HostTestEnv env;
    host_test_env(&env); // zeroed while host is down: empty names, refresh unknown, cores 0
    bool written = probe_row("env", "driver", "%s", env.driver);
    written = probe_row("env", "renderer", "%s", env.renderer) && written;
    written = probe_row("env", "display", "%dx%d %s", env.display_w, env.display_h, env.display) &&
              written;
    if (env.refresh > 0.0) {
        written = probe_row("env", "refresh", "%.2f", env.refresh) && written;
    } else {
        written = probe_row("env", "refresh", "unknown") && written;
    }
    written = probe_row("env", "cores", "%d", env.cores) && written;
    return written;
}

// ------------------------------------------------------------------------------------- window

static bool probe_closed;

static void probe_on_close(void) { probe_closed = true; }

// [DR-1.0.1 #35] Extern for probe_input.c; described in probe.h.
void probe_pattern(uint8_t screen[64000])
{
    for (int y = 0; y < PROBE_H; y++) {
        for (int x = 0; x < PROBE_W; x++) {
            uint8_t c;
            if (y < 160) {
                c = (uint8_t)((y / 10) * 16 + x / 20);
            } else if (x < PROBE_W / 2) {
                c = (uint8_t)(((x + y) & 1) != 0 ? 15 : 0);
            } else {
                c = (uint8_t)((x % 8 == 0 || y % 8 == 0) ? 15 : 1);
            }
            if (x == 0 || x == PROBE_W - 1 || y == 0 || y == PROBE_H - 1) {
                c = 12;
            }
            screen[y * PROBE_W + x] = c;
        }
    }
}

// [DR-1.0.1 #35] Extern for probe_input.c; described in probe.h.
void probe_palette(uint8_t pal[768], uint8_t ramp[PROBE_RAMP * 3])
{
    static const uint8_t ega[16][3] = {{0, 0, 0},    {0, 0, 42},   {0, 42, 0},   {0, 42, 42},
                                       {42, 0, 0},   {42, 0, 42},  {42, 21, 0},  {42, 42, 42},
                                       {21, 21, 21}, {21, 21, 63}, {21, 63, 21}, {21, 63, 63},
                                       {63, 21, 21}, {63, 21, 63}, {63, 63, 21}, {63, 63, 63}};
    memcpy(pal, ega, sizeof ega);
    // Six segments of 40 entries around the colour wheel; per segment and component: F full, Z
    // zero, U rising, D falling.
    static const char segments[6][4] = {"FUZ", "DFZ", "ZFU", "ZDF", "UZF", "FZD"};
    for (int i = 0; i < PROBE_RAMP; i++) {
        uint8_t up = (uint8_t)((i % 40) * 63 / 40);
        for (int k = 0; k < 3; k++) {
            char code = segments[i / 40][k];
            uint8_t v = 0;
            if (code == 'F') {
                v = 63;
            } else if (code == 'U') {
                v = up;
            } else if (code == 'D') {
                v = (uint8_t)(63 - up);
            }
            ramp[i * 3 + k] = v;
        }
    }
    memcpy(pal + 16 * 3, ramp, (size_t)PROBE_RAMP * 3);
}

// [DR-1.0.1 #35] Extern for probe_input.c; described in probe.h.
long long probe_now_ns(void)
{
    struct timespec ts;
    if (timespec_get(&ts, TIME_UTC) == 0) {
        return 0;
    }
    return (long long)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

// ------------------------------------------------------------------------------- the picture

// [DR-1.0.1 #40] Moved from probe_input.c with probe_picture_check and probe_picture (coding plan
// CP_40 D-9), so the fade mode checks its read-backs as input does.
static uint8_t probe_colours[1 << 21]; // one bit per 24-bit colour: 2 MiB

static uint32_t probe_entry_rgb(const uint8_t *dac, uint8_t index)
{
    const uint8_t *c = &dac[index * 3];
    return ((uint32_t)host_dac_rgb8(c[0]) << 16) | ((uint32_t)host_dac_rgb8(c[1]) << 8) |
           host_dac_rgb8(c[2]);
}

// [DR-1.0.1 #40] Moved from probe_input.c, unchanged but extern; described in probe.h.
bool probe_picture_check(const uint8_t *rgb, int w, int h, char *detail, size_t size)
{
    HostRect r = host_picture_rect(w, h);
    const uint8_t *screen = host_screen();
    const uint8_t *dac = host_dac();
    bool used[256] = {false};
    for (int i = 0; i < 64000; i++) {
        used[screen[i]] = true;
    }
    memset(probe_colours, 0, sizeof probe_colours);
    for (int e = 0; e < 256; e++) {
        if (used[e]) {
            uint32_t c = probe_entry_rgb(dac, (uint8_t)e);
            probe_colours[c >> 3] |= (uint8_t)(1u << (c & 7));
        }
    }
    long outside = 0;
    long blended = 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const uint8_t *p = &rgb[((size_t)y * (size_t)w + (size_t)x) * 3];
            bool in = x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
            if (!in) {
                outside += (p[0] | p[1] | p[2]) != 0;
            } else {
                uint32_t c = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
                blended += (probe_colours[c >> 3] & (1u << (c & 7))) == 0;
            }
        }
    }
    long centres = -1; // not checked
    if (r.w >= PROBE_W && r.h >= PROBE_H) {
        centres = 0;
        for (int y = 0; y < PROBE_H; y++) {
            int oy = (int)(r.y + (y + 0.5) * r.h / PROBE_H);
            for (int x = 0; x < PROBE_W; x++) {
                int ox = (int)(r.x + (x + 0.5) * r.w / PROBE_W);
                const uint8_t *p = &rgb[((size_t)oy * (size_t)w + (size_t)ox) * 3];
                uint32_t want = probe_entry_rgb(dac, screen[y * PROBE_W + x]);
                uint32_t have = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
                centres += have != want;
            }
        }
    }
    bool ok = r.w > 0 && r.h > 0 && outside == 0 && blended == 0 && centres <= 0;
    if (centres < 0) {
        snprintf(detail, size,
                 "%dx%d rect %d,%d %dx%d; outside %ld, blended %ld, centres not checked", w, h, r.x,
                 r.y, r.w, r.h, outside, blended);
    } else {
        snprintf(detail, size,
                 "%dx%d rect %d,%d %dx%d; outside %ld, blended %ld, centres %ld wrong", w, h, r.x,
                 r.y, r.w, r.h, outside, blended, centres);
    }
    return ok;
}

// [DR-1.0.1 #40] Moved from probe_input.c, unchanged but extern; described in probe.h.
bool probe_picture(const char *png_name, char *detail, size_t size)
{
    char path[1100];
    if (!probe_out_path(path, sizeof path, png_name)) {
        snprintf(detail, size, "path too long");
        return false;
    }
    int w = 0;
    int h = 0;
    uint8_t *rgb = host_test_read_output(&w, &h, path);
    if (rgb == NULL) {
        snprintf(detail, size, "no read-back");
        return false;
    }
    bool ok = probe_picture_check(rgb, w, h, detail, size);
    host_free(rgb);
    return ok;
}

static int probe_window(const ProbeOptions *options)
{
    // [DR-1.0.1 #43] probe_entry opened probe.tsv (CP_43 D-2).
    // [DR-1.0.1 #35] probe_row formats the value.
    bool written = options->frames > 0 ? probe_row("window", "start", "%ld steps", options->frames)
                                       : probe_row("window", "start", "until closed");
    if (!written) {
        return 1;
    }
    // [DR-1.0.1 #37] The host is up: app_start ran before the entry (CP_37 D-13).
    host_set_quit_handler(probe_on_close);

    static uint8_t screen[64000];
    static uint8_t pal[768];
    static uint8_t ramp[PROBE_RAMP * 3];
    probe_pattern(screen);
    probe_palette(pal, ramp);
    host_set_dac(0, 256, pal);
    host_present(screen);
    host_show_window();

    // [DR-1.0.1 #35] One palette step per 1/70 s of port time; host_sleep_until_ns sleeps and
    // processes the window's events meanwhile (CP_34 R-3, CP_35 S8).
    uint64_t start = host_time_ns();
    long steps = 0;
    HostInput input;
    for (;;) {
        while (host_next_input(&input)) {
        }
        if (probe_closed || (options->frames > 0 && steps >= options->frames)) {
            break;
        }
        host_sleep_until_ns(start + (uint64_t)(steps + 1) * 1000000000ULL / 70);
        if (probe_closed) {
            break;
        }
        steps++;
        for (int i = 0; i < PROBE_RAMP; i++) {
            const uint8_t *c = &ramp[((i + steps) % PROBE_RAMP) * 3];
            memcpy(&pal[(16 + i) * 3], c, 3);
        }
        host_set_dac(16, PROBE_RAMP, &pal[16 * 3]);
        // [DR-1.0.1 #37] app_stop shuts the host down after the dispatch, on this path too.
        if (!probe_tsv_flush(false)) {
            return 1;
        }
    }

    // [DR-1.0.1 #35] probe_row, then probe.tsv's final write.
    written = probe_row("window", "steps", "%ld", steps);
    written = probe_row("window", "end", "%s", probe_closed ? "closed" : "frames") && written;
    written = probe_tsv_flush(true) && written;
    return written ? 0 : 1;
}

// ----------------------------------------------------------------------------------- the modes

// [DR-1.0.1 #379] Each entry's needs_game flag (CP_379 D-1).
static const ProbeMode probe_modes[] = {
    {"window", probe_window, false},
    // [DR-1.0.1 #35] probe_input.c.
    {"input", probe_input, false},
    // [DR-1.0.1 #39] probe_clock.c.
    {"clock", probe_clock, false},
    // [DR-1.0.1 #40] probe_fade.c.
    {"fade", probe_fade, false},
    // [DR-1.0.1 #42] probe_modules.c.
    {"modules", probe_modules, false},
    // [DR-1.0.1 #84] probe_gui.c (CP_84 D-21).
    {"gui", probe_gui, true},
    // [DR-1.0.1 #379] probe_sound.c (CP_379 S2).
    {"sound", probe_sound, true},
};

static int probe_usage(const char *problem)
{
    if (problem != NULL) {
        fprintf(stderr, "sjport_probe: %s\n", problem);
    }
    // [DR-1.0.1 #35] --auto.
    fprintf(stderr, "usage: sjport_probe <mode> [--frames N] [--auto] [--out DIR]\nmodes:");
    for (size_t i = 0; i < sizeof probe_modes / sizeof probe_modes[0]; i++) {
        fprintf(stderr, " %s", probe_modes[i].name);
    }
    fprintf(stderr, "\n");
    return 2;
}

// [DR-1.0.1 #37] The mode probe_main selected and its options, for probe_entry (CP_37 D-13).
static const ProbeMode *probe_selected;
static ProbeOptions probe_options;

// [DR-1.0.1 #43] probe.tsv opened by the entry's first call (modules re-enters it at each A entry).
static bool probe_opened;

// [DR-1.0.1 #37] [DR-1.0.1 #43] The probe's SJ entry: the selected mode, ended as a module ends, so
// its exit code comes back from app_dispatch (TA-1.0.1.1 §4.11). At its first call, probe.tsv and
// the env rows before the mode (CP_43 D-2, D-4); a failure there is proc_exit(1).
static void probe_entry(void)
{
    if (!probe_opened) {
        if (!probe_tsv_open(&probe_options)) {
            proc_exit(1);
        }
        probe_opened = true;
        if (!probe_env_rows()) {
            proc_exit(1);
        }
    }
    proc_exit(probe_selected->run(&probe_options));
}

static int probe_main(int argc, char **argv)
{
    if (argc < 2) {
        return probe_usage("no mode");
    }
    // [DR-1.0.1 #35] ProbeOptions (probe.h) gains automatic.
    ProbeOptions options = {argv[1], 0, false, NULL};
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            char *end = NULL;
            long n = strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || n < 1) {
                return probe_usage("--frames needs a positive number");
            }
            options.frames = n;
        } else if (strcmp(argv[i], "--auto") == 0) {
            // [DR-1.0.1 #35] --auto (input only, checked below).
            options.automatic = true;
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            options.out = argv[++i];
        } else {
            return probe_usage("bad option");
        }
    }
    // [DR-1.0.1 #35] --auto belongs to input alone.
    if (options.automatic && strcmp(options.mode, "input") != 0) {
        return probe_usage("--auto needs mode input");
    }
    // [DR-1.0.1 #37] Usage errors exit 2 before anything starts; the mode then runs inside the
    // dispatcher, the host up around it (CP_37 D-13).
    for (size_t i = 0; i < sizeof probe_modes / sizeof probe_modes[0]; i++) {
        if (strcmp(options.mode, probe_modes[i].name) == 0) {
            probe_selected = &probe_modes[i];
        }
    }
    if (probe_selected == NULL) {
        return probe_usage("unknown mode");
    }
    // [DR-1.0.1 #84] [DR-1.0.1 #379] TA-1.0.1.3 §4.12 (CP_84 D-21), CP_379 D-1: a mode that reads
    // the installation SJPORT_GAME_DIR names (gui, sound) is, without it, a usage error before
    // app_start, with no probe.tsv.
    if (probe_selected->needs_game) {
        const char *game = getenv("SJPORT_GAME_DIR");
        if (game == NULL || game[0] == '\0') {
            char problem[64];
            snprintf(problem, sizeof problem, "%s needs SJPORT_GAME_DIR", probe_selected->name);
            return probe_usage(problem);
        }
    }
    probe_options = options;
    // [DR-1.0.1 #43] CP_43 D-3: read once; an empty value names nothing.
    probe_fail_name = getenv("SJPORT_PROBE_FAIL");
    if (probe_fail_name != NULL && probe_fail_name[0] == '\0') {
        probe_fail_name = NULL;
    }
    if (!app_start(false)) {
        fprintf(stderr, "sjport_probe: host_init failed\n");
        return 1;
    }
    // [DR-1.0.1 #42] The SF3 entry is modules' B, the only mode that execs (CP_42 D-6).
    static const ModuleEntries entries = {probe_entry, probe_modules_b, NULL};
    const ModuleRequest first = {.module = MODULE_SJ};
    int code = app_dispatch(&first, &entries);
    // [DR-1.0.1 #43] The exit rule, once, then every mode's exit row and probe.tsv's final write
    // when it was opened (CP_43 D-2; replaces #42's probe_modules_finish). A check row or the file
    // not written also makes a 0 a 1.
    int folded = probe_exit_code(code, probe_check_failures());
    if (folded == 0 && probe_check_unwritten) {
        folded = 1;
    }
    if (probe_opened) {
        bool written = probe_row(options.mode, "exit", "%d", folded);
        written = probe_tsv_flush(true) && written;
        if (!written && folded == 0) {
            folded = 1;
        }
    }
    app_stop();
    return folded;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

int main(int argc, char **argv) { return host_run_main(argc, argv, probe_main); }
