// [DR-1.0.1 #40] sjport_probe fade: engine/draw's mode set and its fades on real presents
// (TA-1.0.1.1 §4.11, §8 row T-2.4; GD:AC-7, GD:RL-9, GD:RL-11; coding plan CP_40 D-9). After
// draw_reset and tick_reset (app_start registers both: #42), the window shown and 200 ms,
// video_init(3) must leave the screen black and the DAC the default VGA palette, and the window's
// read-back black (check mode_set). Then a 320 x 200 draw buffer holds the pattern, g_palette the
// probe's palette, and the fades run, each timed by the raw clock (probe_now_ns) and by port time:
// a fade-in, then per cycle a fade-out, g_palette restored, a fade-in, a fade-out, g_palette
// restored, a timed fade-in (video_fade_in_timed(1)). Each gives a row "fade <kind> <n> raw R ms
// port P ms" with its content (after an out the DAC and g_palette black; after an in both the
// palette and the screen the pattern) and a read-back fade_NN_<kind>.png (at most 50) checked as
// input's pictures. At the end the checks: fade_out, fade_in, fade_in_timed (every fade of the
// kind with raw and port time in its band and its content right: 63 retraces, 65, 2 + 127 retraces
// and ticks, each band one frame wide), pictures (every read-back passed). A close ends the mode
// after the running fade (fade end closed, exit 1). Exit 0 when not closed and no check failed.
// --frames N runs N cycles (default 1). [DR-1.0.1 #43] Each timed fade starts after 250 ms asleep,
// so the read-back before it cannot spend a hard CPU cap's quota inside it (coding plan CP_43 D-6);
// the checks go through probe_check and a failed one reaches the exit through the exit rule.
#include "probe.h"

#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/tick/tick.h"
#include "host/host.h"
#include "host/host_test.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define FADE_MS 1000000LL
// [DR-1.0.1 #43] CP_43 D-6: the sleep before each timed fade.
#define FADE_SETTLE_MS 250

enum { FADE_MAX_PICTURES = 50 };

typedef enum FadeKind { FADE_OUT, FADE_IN, FADE_IN_TIMED, FADE_KINDS } FadeKind;

// Per kind: its name, its band in milliseconds (the original's waits, one frame wide), and what the
// fades of the kind gave.
typedef struct FadeBand {
    const char *name;
    long long low_ms, high_ms;
    int count; // fades of the kind
    int good;  // with both times in the band and the content right
    long long raw_min, raw_max, port_min, port_max; // nanoseconds
} FadeBand;

static FadeBand fade_bands[FADE_KINDS] = {
    {"out", 885, 915, 0, 0, 0, 0, 0, 0},
    {"in", 914, 943, 0, 0, 0, 0, 0, 0},
    {"in_timed", 1816, 1867, 0, 0, 0, 0, 0, 0},
};

// [DR-1.0.1 #43] fade_fails went into probe.c's verdict path (CP_43 D-2).
static bool fade_closed;
static bool fade_write_failed;
static int fade_pictures;
static int fade_pictures_failed;
static uint8_t fade_pal[768];
static uint8_t fade_ramp[PROBE_RAMP * 3];
static uint8_t fade_pattern[64000];

static void fade_on_close(void) { fade_closed = true; }

// A row of this mode; a failed write is remembered for the exit code.
static void fade_row(const char *key, const char *fmt, ...)
{
    char value[400];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(value, sizeof value, fmt, ap);
    va_end(ap);
    if (n < 0) {
        value[0] = '\0';
    }
    if (!probe_row("fade", key, "%s", value)) {
        fade_write_failed = true;
    }
}

// [DR-1.0.1 #43] FadeVerdict and fade_check became probe.h's ProbeVerdict and probe_check (CP_43
// D-2).

static bool all_zero(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != 0) {
            return false;
        }
    }
    return true;
}

// The window read back into fade_NN_<name>.png and checked as input's pictures (at most 50).
static bool fade_picture(const char *name, char *detail, size_t size)
{
    if (fade_pictures >= FADE_MAX_PICTURES) {
        snprintf(detail, size, "not taken (%d pictures)", FADE_MAX_PICTURES);
        return true;
    }
    char file[64];
    snprintf(file, sizeof file, "fade_%02d_%s.png", ++fade_pictures, name);
    bool ok = probe_picture(file, detail, size);
    fade_pictures_failed += !ok;
    return ok;
}

// The mode set (GD:RL-9): the screen black and presented, the DAC the default VGA palette, the
// window's read-back black.
static void fade_mode_set(void)
{
    video_init(3);
    bool screen = all_zero(host_screen(), 64000) && all_zero(g_screen, 64000);
    bool dac = memcmp(host_dac(), draw_test_default_dac(), 768) == 0;
    char path[1100];
    char file[64];
    snprintf(file, sizeof file, "fade_%02d_mode_set.png", ++fade_pictures);
    bool black = false;
    int w = 0;
    int h = 0;
    if (probe_out_path(path, sizeof path, file)) {
        uint8_t *rgb = host_test_read_output(&w, &h, path);
        if (rgb != NULL) {
            black = all_zero(rgb, (size_t)w * (size_t)h * 3);
            host_free(rgb);
        }
    }
    fade_pictures_failed += !black;
    // [DR-1.0.1 #43] probe_check (CP_43 D-2).
    probe_check("mode_set", screen && dac && black ? PROBE_PASS : PROBE_FAIL,
                "screen %s, DAC %s, read-back %dx%d %s", screen ? "black" : "not black",
                dac ? "the default VGA palette" : "not the default palette", w, h,
                black ? "black" : "not black");
}

// One fade, timed by the raw clock and by port time; its row, its content and its picture.
// [DR-1.0.1 #43] It starts after FADE_SETTLE_MS of port time asleep: the read-back before it (the
// mode set's or the previous fade's) stays outside the measurement (CP_43 D-6).
static void fade_timed(FadeKind kind)
{
    FadeBand *band = &fade_bands[kind];
    host_sleep_until_ns(host_time_ns() + FADE_SETTLE_MS * (uint64_t)FADE_MS);
    long long raw0 = probe_now_ns();
    uint64_t port0 = host_time_ns();
    switch (kind) {
    case FADE_OUT:
        video_fade_out(0, 256);
        break;
    case FADE_IN:
        video_fade_in(0, 256);
        break;
    default:
        video_fade_in_timed(1);
        break;
    }
    long long raw = probe_now_ns() - raw0;
    long long port = (long long)(host_time_ns() - port0);
    bool content;
    if (kind == FADE_OUT) {
        content = all_zero(host_dac(), 768) && all_zero(g_palette, 768);
    } else {
        content = memcmp(host_dac(), fade_pal, 768) == 0 && memcmp(g_palette, fade_pal, 768) == 0 &&
                  memcmp(host_screen(), fade_pattern, 64000) == 0;
    }
    char detail[200];
    bool picture = fade_picture(band->name, detail, sizeof detail);
    band->count++;
    bool in_band = raw >= band->low_ms * FADE_MS && raw <= band->high_ms * FADE_MS &&
                   port >= band->low_ms * FADE_MS && port <= band->high_ms * FADE_MS;
    band->good += in_band && content;
    if (band->count == 1 || raw < band->raw_min) {
        band->raw_min = raw;
    }
    if (band->count == 1 || raw > band->raw_max) {
        band->raw_max = raw;
    }
    if (band->count == 1 || port < band->port_min) {
        band->port_min = port;
    }
    if (band->count == 1 || port > band->port_max) {
        band->port_max = port;
    }
    fade_row(band->name, "%d raw %lld ms port %lld ms content %s picture %s %s", band->count,
             raw / FADE_MS, port / FADE_MS, content ? "pass" : "fail", picture ? "pass" : "fail",
             detail);
}

static void fade_band_check(FadeKind kind)
{
    const FadeBand *b = &fade_bands[kind];
    char name[32];
    snprintf(name, sizeof name, "fade_%s", b->name);
    bool ok = b->count > 0 && b->good == b->count;
    // [DR-1.0.1 #43] probe_check (CP_43 D-2).
    probe_check(name, ok ? PROBE_PASS : PROBE_FAIL,
                "%d of %d fades in %lld-%lld ms with their content; raw %lld-%lld ms, port "
                "%lld-%lld ms",
                b->good, b->count, b->low_ms, b->high_ms, b->raw_min / FADE_MS,
                b->raw_max / FADE_MS, b->port_min / FADE_MS, b->port_max / FADE_MS);
}

// [DR-1.0.1 #43] probe_entry opened probe.tsv (CP_43 D-2).
int probe_fade(const ProbeOptions *options)
{
    long cycles = options->frames > 0 ? options->frames : 1;
    fade_row("start", "%ld cycles", cycles);
    host_set_quit_handler(fade_on_close);
    draw_reset();
    tick_reset();
    HostTestWindow w;
    memset(&w, 0, sizeof w);
    host_test_window(&w);
    fade_row("driver", "%s", w.driver);
    host_show_window();
    host_sleep_until_ns(host_time_ns() + 200 * (uint64_t)FADE_MS);

    fade_mode_set();
    static const POINT zero = {0, 0};
    DRAWBUF *db = drawbuf_create(320, 200, 0, 50, 0, 0, &zero, &zero);
    if (db == NULL) {
        // [DR-1.0.1 #43] probe_check (CP_43 D-2).
        probe_check("buffer", PROBE_FAIL, "drawbuf_create failed");
    } else {
        probe_pattern(fade_pattern);
        memcpy(db->bits, fade_pattern, sizeof fade_pattern);
        probe_palette(fade_pal, fade_ramp);
        memcpy(g_palette, fade_pal, sizeof fade_pal);
        fade_timed(FADE_IN);
        for (long c = 0; c < cycles && !fade_closed; c++) {
            fade_timed(FADE_OUT);
            memcpy(g_palette, fade_pal, sizeof fade_pal);
            if (!fade_closed) {
                fade_timed(FADE_IN);
            }
            if (!fade_closed) {
                fade_timed(FADE_OUT);
                memcpy(g_palette, fade_pal, sizeof fade_pal);
            }
            if (!fade_closed) {
                fade_timed(FADE_IN_TIMED);
            }
            if (!probe_tsv_flush(false)) {
                fade_write_failed = true;
            }
        }
        if (!fade_closed) {
            fade_band_check(FADE_OUT);
            fade_band_check(FADE_IN);
            fade_band_check(FADE_IN_TIMED);
            // [DR-1.0.1 #43] probe_check (CP_43 D-2).
            probe_check("pictures", fade_pictures_failed == 0 ? PROBE_PASS : PROBE_FAIL,
                        "%d of %d read-backs passed", fade_pictures - fade_pictures_failed,
                        fade_pictures);
        }
    }
    // app_stop shuts the host down after the dispatch; T-2.6's resets free the buffer.
    fade_row("end", "%s", fade_closed ? "closed" : "done");
    if (!probe_tsv_flush(true)) {
        fade_write_failed = true;
    }
    // [DR-1.0.1 #43] The mode's own code; a failed check: the exit rule (CP_43 D-2).
    return !fade_closed && !fade_write_failed ? 0 : 1;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
