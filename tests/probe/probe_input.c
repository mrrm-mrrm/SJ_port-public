// [DR-1.0.1 #35] [DR-1.0.1 #37] [DR-1.0.1 #38] [DR-1.0.1 #40] sjport_probe input: host's events and
// engine/input's ring (TA-1.0.1.1 §4.11; coding plans CP_35 D-13, D-14, S8, CP_37 D-13: the host is
// up before the mode runs; CP_38 D-12, D-18; CP_40 D-10). Both forms draw the pattern through
// engine/draw: a 320 x 200 draw buffer holding it, the palette set with video_set_palette, the
// buffer presented in full. Interactive: the software cursor (the default arrow) at g_mouse_x,
// g_mouse_y, started by mouse_init and mouse_set_position(160, 100) and redrawn (erase, draw,
// present) when the mouse moves; every host event as engine/input takes it (a focus gain as its
// lock flags), every ring record, the BIOS flags and the mouse position when they change, each
// window, focus and pointer change and stall as a row; Space sets the position to the picture's
// centre (mouse_set_position); a check of the picture after each window change. --auto: a scripted
// sequence of pushed SDL events and SDL window calls, then the ring's checks on pushed host events,
// then the drawn cursor's check on pushed moves, each check a row "check <name> pass|fail|skip
// <detail>", ending with a pushed close.
#include "probe.h"

#include "engine/draw/draw.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "host/host.h"
#include "host/host_test.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PROBE_TITLE "Spelljammer: Pirates of Realmspace"
#define MS 1000000ULL

// [DR-1.0.1 #40] The cross's colour and screen went with the drawn cursor (CP_40 D-10).
enum { PROBE_MAX_PICTURES = 50, PROBE_MAX_EVENTS = 512 };

static uint8_t probe_pattern_screen[64000];
static uint8_t probe_pal[768];
static uint8_t probe_ramp[PROBE_RAMP * 3];
static bool probe_input_closed;
static int probe_quit_calls;
static bool probe_write_failed;

static void probe_input_on_close(void)
{
    probe_input_closed = true;
    probe_quit_calls++;
}

// A row of this mode; a failed write is remembered for the exit code.
static void probe_input_row(const char *key, const char *fmt, ...)
{
    char value[400];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(value, sizeof value, fmt, ap);
    va_end(ap);
    if (n < 0) {
        value[0] = '\0';
    }
    if (!probe_row("input", key, "%s", value)) {
        probe_write_failed = true;
    }
}

static void describe(const HostInput *in, char *text, size_t size)
{
    switch (in->kind) {
    case HOST_KEY:
        snprintf(text, size, "%s %s%02X", in->down ? "make" : "break", in->extended ? "E0 " : "",
                 in->scan);
        break;
    case HOST_MOUSE_MOVE:
        snprintf(text, size, "%d %d", in->x, in->y);
        break;
    case HOST_MOUSE_BUTTON:
        snprintf(text, size, "%s %s %d %d", in->button == 0 ? "left" : "right",
                 in->down ? "down" : "up", in->x, in->y);
        break;
    // [DR-1.0.1 #38] CP_38 D-18: a focus gain's lock flags.
    case HOST_FOCUS_GAINED:
        snprintf(text, size, "%02X", in->locks);
        break;
    default:
        snprintf(text, size, "kind %d", (int)in->kind);
        break;
    }
}

// [DR-1.0.1 #38] CP_38 D-18: a focus gain is the row focus_locks.
static const char *kind_name(HostInputKind kind)
{
    return kind == HOST_KEY            ? "key"
           : kind == HOST_MOUSE_MOVE   ? "move"
           : kind == HOST_FOCUS_GAINED ? "focus_locks"
                                       : "button";
}

// [DR-1.0.1 #37] [DR-1.0.1 #40] The pattern through engine/draw (CP_40 D-10): engine/draw's image,
// a 320 x 200 draw buffer holding the pattern, the palette set (one retrace), the buffer presented
// in full, then the window shown; app_start brought the host up before the mode ran (CP_37 D-13).
// False when the buffer cannot be had.
static bool probe_input_start(void)
{
    host_set_quit_handler(probe_input_on_close);
    probe_pattern(probe_pattern_screen);
    probe_palette(probe_pal, probe_ramp);
    draw_reset();
    static const POINT zero = {0, 0};
    DRAWBUF *db = drawbuf_create(PROBE_W, PROBE_H, 0, 50, 0, 0, &zero, &zero);
    if (db == NULL) {
        probe_input_row("buffer", "drawbuf_create failed");
        return false;
    }
    memcpy(db->bits, probe_pattern_screen, sizeof probe_pattern_screen);
    video_set_palette(probe_pal);
    drawbuf_present_full();
    host_show_window();
    return true;
}

// [DR-1.0.1 #40] A frame of the game's pattern (SJ_decomp docs/platform/input.md "Software
// cursor"): the cursor erased, drawn at the mouse position, the buffer presented.
static void probe_cursor_frame(void)
{
    mouse_cursor_erase();
    mouse_cursor_draw();
    drawbuf_present();
}

// ------------------------------------------------------------------------------------- checks

// CP_34 D-5: the client k*320 x k*240 window units, k = max(1, min((U.w - L - R) / 320,
// (U.h - T - B) / 240)); the frame inside the usable bounds U and centred in them; the title.
static bool probe_geometry(char *detail, size_t size)
{
    HostTestWindow w;
    if (!host_test_window(&w)) {
        snprintf(detail, size, "no window");
        return false;
    }
    int kw = (w.usable.w - w.border_left - w.border_right) / 320;
    int kh = (w.usable.h - w.border_top - w.border_bottom) / 240;
    int k = kw < kh ? kw : kh;
    if (k < 1) {
        k = 1;
    }
    int left = w.x - w.border_left;
    int top = w.y - w.border_top;
    int right = w.x + w.w + w.border_right;
    int bottom = w.y + w.h + w.border_bottom;
    int cx = w.usable.x + (w.usable.w - (w.w + w.border_left + w.border_right)) / 2 + w.border_left;
    int cy = w.usable.y + (w.usable.h - (w.h + w.border_top + w.border_bottom)) / 2 + w.border_top;
    bool sized = w.w == k * 320 && w.h == k * 240;
    bool inside = left >= w.usable.x && top >= w.usable.y && right <= w.usable.x + w.usable.w &&
                  bottom <= w.usable.y + w.usable.h;
    bool centred = w.x - cx <= 1 && cx - w.x <= 1 && w.y - cy <= 1 && cy - w.y <= 1;
    bool titled = strcmp(w.title, PROBE_TITLE) == 0;
    snprintf(detail, size,
             "client %dx%d (%dx%d pixels) at %d,%d; k %d; usable %d,%d %dx%d; borders %d %d %d %d;"
             " %s%s%s%s%s",
             w.w, w.h, w.pixel_w, w.pixel_h, w.x, w.y, k, w.usable.x, w.usable.y, w.usable.w,
             w.usable.h, w.border_top, w.border_left, w.border_bottom, w.border_right,
             sized ? "" : "size wrong; ", inside ? "" : "outside the usable bounds; ",
             centred ? "centred" : "not centred", titled ? "" : "; title wrong",
             w.shown ? "" : "; hidden");
    return sized && inside && centred && titled && w.shown;
}

// [DR-1.0.1 #40] probe_picture_check and probe_picture moved to probe.c (coding plan CP_40 D-9).

// --------------------------------------------------------------------------------- interactive

// [DR-1.0.1 #38] CP_38 D-12: each host event as input_pump takes it (pulled delivery hides them
// otherwise); Space's make asks for the warp, made after the pump. No engine/input call here.
static bool probe_space_pressed;

static void probe_input_observe(const HostInput *in, void *ctx)
{
    (void)ctx;
    char text[48];
    describe(in, text, sizeof text);
    probe_input_row(kind_name(in->kind), "%s", text);
    if (in->kind == HOST_KEY && in->down && !in->extended && in->scan == 0x39) {
        probe_space_pressed = true;
    }
}

// [DR-1.0.1 #38] A ring record: type (decimal), code, scan, shift (hex), x, y.
static void probe_record_row(const INPUT_EVENT *ev)
{
    probe_input_row("record", "%d %04X %02X %04X %d %d", ev->type, (unsigned)(uint16_t)ev->code,
                    (unsigned)(uint16_t)ev->scan, (unsigned)(uint16_t)ev->shift, ev->x, ev->y);
}

static const char *probe_state(const HostTestWindow *w)
{
    return w->fullscreen  ? "fullscreen"
           : w->maximized ? "maximized"
           : w->minimized ? "minimized"
                          : "windowed";
}

static int probe_input_interactive(const ProbeOptions *options)
{
    if (options->frames > 0) {
        probe_input_row("start", "%ld steps", options->frames);
    } else {
        probe_input_row("start", "until closed");
    }
    // [DR-1.0.1 #37] The host is already up.
    // [DR-1.0.1 #40] The pattern through engine/draw (CP_40 D-10).
    if (!probe_input_start()) {
        probe_input_row("end", "no buffer");
        probe_tsv_flush(true);
        return 1;
    }
    // Let the window open, then the opening checks.
    host_sleep_until_ns(host_time_ns() + 200 * MS);
    char detail[400];
    // [DR-1.0.1 #43] A verdict for the exit rule, its row's format unchanged (CP_43 D-2, D-3).
    bool geometry = probe_verdict("geometry", probe_geometry(detail, sizeof detail));
    probe_input_row("geometry", "%s %s%s", geometry ? "pass" : "fail", detail,
                    probe_injected("geometry"));
    HostTestWindow w;
    probe_input_row("title", "%s", host_test_window(&w) ? w.title : "(no window)");
    probe_input_row("locks", "%02X", host_lock_flags());
    probe_input_row("mouse", "%s", host_mouse_present() ? "present" : "absent");
    // [DR-1.0.1 #38] engine/input from here (CP_38 D-12): the observer, the ring flushed, the event
    // clock, the BIOS flags (created now from host_lock_flags unless the flush made them).
    input_test_observe(probe_input_observe, NULL);
    input_init();
    input_clock_reset();
    uint8_t flags = input_test_bios_flags();
    probe_input_row("flags", "%02X", flags);
    // [DR-1.0.1 #40] The drawn cursor as the game's mains start it (CP_40 D-10, R-9): the mouse,
    // the position and Windows' pointer at the picture's centre (while the window has focus), the
    // arrow shown and presented.
    mouse_init();
    mouse_set_position(160, 100);
    mouse_show();
    drawbuf_present();

    HostTestWindow last;
    memset(&last, 0, sizeof last);
    bool first = true;
    bool picture_due = false;
    uint64_t changed_at = 0;
    int pictures = 0;
    int16_t mouse_x = g_mouse_x;
    int16_t mouse_y = g_mouse_y;
    long steps = 0;
    uint64_t start = host_time_ns();
    uint64_t port_before = start;
    long long raw_before = probe_now_ns();
    for (;;) {
        // [DR-1.0.1 #38] One key per step, as the game's tick takes them, then every record.
        kbd_poll();
        INPUT_EVENT ev;
        while (input_get(&ev) != 0) {
            probe_record_row(&ev);
        }
        if (probe_space_pressed) {
            // [DR-1.0.1 #40] Space: the mouse position and Windows' pointer to the picture's centre
            // through mouse_set_position (CP_40 D-10).
            probe_space_pressed = false;
            mouse_set_position(160, 100);
            probe_input_row("warp", "160 100");
        }
        if (input_test_bios_flags() != flags) {
            flags = input_test_bios_flags();
            probe_input_row("flags", "%02X", flags);
        }
        // [DR-1.0.1 #40] A move redraws the cursor: erase, draw, present (CP_40 D-10).
        if (g_mouse_x != mouse_x || g_mouse_y != mouse_y) {
            mouse_x = g_mouse_x;
            mouse_y = g_mouse_y;
            probe_input_row("mouse_xy", "%d %d", mouse_x, mouse_y);
            probe_cursor_frame();
        }
        if (host_test_window(&w)) {
            uint64_t now = host_time_ns();
            if (first || w.out_w != last.out_w || w.out_h != last.out_h ||
                strcmp(probe_state(&w), probe_state(&last)) != 0) {
                probe_input_row("window", "%dx%d %s", w.out_w, w.out_h, probe_state(&w));
                picture_due = true;
                changed_at = now;
            }
            if (first || w.input_focus != last.input_focus) {
                probe_input_row("focus", "%s", w.input_focus ? "gained" : "lost");
            }
            if (first || w.cursor_visible != last.cursor_visible) {
                probe_input_row("cursor", "%s", w.cursor_visible ? "shown" : "hidden");
            }
            // A window change held for half a second: its picture.
            if (picture_due && now - changed_at >= 500 * MS && !w.minimized &&
                pictures < PROBE_MAX_PICTURES) {
                pictures++;
                char name[32];
                snprintf(name, sizeof name, "picture_%02d.png", pictures);
                // [DR-1.0.1 #43] A verdict for the exit rule (CP_43 D-2, D-3).
                bool ok = probe_verdict("picture", probe_picture(name, detail, sizeof detail));
                probe_input_row("picture", "%02d %s %s %s%s", pictures, ok ? "pass" : "fail",
                                probe_state(&w), detail, probe_injected("picture"));
                picture_due = false;
            }
            last = w;
            first = false;
        }
        if (probe_input_closed || (options->frames > 0 && steps >= options->frames)) {
            break;
        }
        // 70 steps a second of port time.
        host_sleep_until_ns(start + (uint64_t)(steps + 1) * 1000000000ULL / 70);
        steps++;
        // A step whose raw time is a stall (Windows held the pump, or the machine slept).
        long long raw_now = probe_now_ns();
        uint64_t port_now = host_time_ns();
        if (raw_now - raw_before >= 250000000LL) {
            probe_input_row("stall", "%lld %llu", (raw_now - raw_before) / 1000000LL,
                            (unsigned long long)((port_now - port_before) / MS));
        }
        raw_before = raw_now;
        port_before = port_now;
        if (!probe_tsv_flush(false)) {
            probe_write_failed = true;
        }
    }
    // [DR-1.0.1 #37] app_stop shuts the host down after the dispatch.
    // [DR-1.0.1 #38] The observer ends with the mode.
    input_test_observe(NULL, NULL);
    probe_input_row("end", "%s", probe_input_closed ? "closed" : "frames");
    if (!probe_tsv_flush(true)) {
        probe_write_failed = true;
    }
    return probe_write_failed ? 1 : 0;
}

// --------------------------------------------------------------------------------------- auto

static HostInput probe_events[PROBE_MAX_EVENTS];
static int probe_event_count;
// [DR-1.0.1 #43] probe_fails went into probe.c's verdict path (CP_43 D-2).
static int probe_auto_pictures;
static bool probe_dummy;

// Every queued event, one pump per call.
static void probe_collect(void)
{
    probe_event_count = 0;
    HostInput in;
    while (host_next_input(&in)) {
        if (probe_event_count < PROBE_MAX_EVENTS) {
            probe_events[probe_event_count++] = in;
        }
    }
}

// Processes SDL's events for ms milliseconds; the queue keeps what they add.
static void probe_pump_for(uint64_t ms) { host_sleep_until_ns(host_time_ns() + ms * MS); }

// As probe_pump_for, then empties the queue, so a check starts from nothing.
static void probe_settle(uint64_t ms)
{
    probe_pump_for(ms);
    probe_collect();
}

// [DR-1.0.1 #43] ProbeVerdict and probe_check moved to probe.h and probe.c (CP_43 D-2).

// A read-back saved as auto_NN_<name>.png and checked.
static bool probe_auto_picture(const char *name, char *detail, size_t size)
{
    char file[64];
    snprintf(file, sizeof file, "auto_%02d_%s.png", ++probe_auto_pictures, name);
    return probe_picture(file, detail, size);
}

// [DR-1.0.1 #38] PROBE_FOCUS (CP_38 D-18): focus gains have their own bit, so the key and button
// checks leave out the gains the real driver queues at show and after window changes.
enum { PROBE_KEYS = 1, PROBE_MOVES = 2, PROBE_BUTTONS = 4, PROBE_FOCUS = 8 };

// [DR-1.0.1 #38] A focus gain compares its locks.
static bool probe_same(const HostInput *a, const HostInput *b)
{
    if (a->kind != b->kind) {
        return false;
    }
    if (a->kind == HOST_KEY) {
        return a->scan == b->scan && a->extended == b->extended && a->down == b->down;
    }
    if (a->kind == HOST_FOCUS_GAINED) {
        return a->locks == b->locks;
    }
    if (a->kind == HOST_MOUSE_BUTTON && (a->button != b->button || a->down != b->down)) {
        return false;
    }
    return a->x == b->x && a->y == b->y;
}

// [DR-1.0.1 #38] Collects the queue: its events of the kinds in filter equal the wanted ones, in
// order. Key and button checks leave mouse motion and focus gains out, since Windows sends the
// real pointer's motion and the window's focus when the window changes under them. The detail
// lists what came.
static bool probe_expect(int filter, const HostInput *want, int count, char *detail, size_t size)
{
    probe_collect();
    int kept = 0;
    bool same = true;
    size_t len = 0;
    detail[0] = '\0';
    for (int i = 0; i < probe_event_count; i++) {
        const HostInput *in = &probe_events[i];
        int bit = in->kind == HOST_KEY            ? PROBE_KEYS
                  : in->kind == HOST_MOUSE_MOVE   ? PROBE_MOVES
                  : in->kind == HOST_FOCUS_GAINED ? PROBE_FOCUS
                                                  : PROBE_BUTTONS;
        if ((filter & bit) == 0) {
            continue;
        }
        same = same && kept < count && probe_same(in, &want[kept]);
        kept++;
        char text[48];
        describe(in, text, sizeof text);
        int n = snprintf(detail + len, size - len, "%s%s %s", len > 0 ? ", " : "",
                         kind_name(in->kind), text);
        if (n > 0 && (size_t)n < size - len) {
            len += (size_t)n;
        }
    }
    if (kept == 0) {
        snprintf(detail, size, "nothing");
    }
    return same && kept == count;
}

#define PROBE_EXPECT(ok, filter, detail, ...)                                                      \
    do {                                                                                           \
        const HostInput want_[] = {__VA_ARGS__};                                                   \
        (ok) = probe_expect((filter), want_, (int)(sizeof want_ / sizeof want_[0]), (detail),      \
                            sizeof(detail));                                                       \
    } while (0)

// [DR-1.0.1 #38] The events as host queues them (locks 0 unless a focus gain).
static HostInput key(int scan, bool e0, bool down)
{
    HostInput in = {HOST_KEY, (uint8_t)scan, e0, down, 0, 0, 0, 0};
    return in;
}

// [DR-1.0.1 #38] locks 0.
static HostInput move(int x, int y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, (int16_t)x, (int16_t)y, 0};
    return in;
}

// [DR-1.0.1 #38] locks 0.
static HostInput button(int which, bool down, int x, int y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, (uint8_t)which, (int16_t)x, (int16_t)y, 0};
    return in;
}

// [DR-1.0.1 #38] A focus gain with these lock flags.
static HostInput gained(uint8_t locks)
{
    HostInput in = {HOST_FOCUS_GAINED, 0, false, false, 0, 0, 0, locks};
    return in;
}

// Waits up to 2 s, processing events, until the window satisfies cond; w holds the last state.
static bool probe_wait(bool (*cond)(const HostTestWindow *w, const void *arg), const void *arg,
                       HostTestWindow *w)
{
    uint64_t deadline = host_time_ns() + 2000 * MS;
    for (;;) {
        memset(w, 0, sizeof *w);
        if (host_test_window(w) && cond(w, arg)) {
            return true;
        }
        if (host_time_ns() >= deadline) {
            return false;
        }
        probe_pump_for(10);
    }
}

typedef struct ProbeSize {
    int w, h;
} ProbeSize;

// The renderer's output follows the window's pixels.
static bool probe_output_ready(const HostTestWindow *w)
{
    return w->out_w == w->pixel_w && w->out_h == w->pixel_h && w->out_w > 0 && w->out_h > 0;
}

static bool has_size(const HostTestWindow *w, const void *arg)
{
    const ProbeSize *s = arg;
    return w->w == s->w && w->h == s->h && !w->maximized && !w->fullscreen && probe_output_ready(w);
}

static bool is_maximized(const HostTestWindow *w, const void *arg)
{
    (void)arg;
    return w->maximized && probe_output_ready(w);
}

static bool is_restored(const HostTestWindow *w, const void *arg)
{
    (void)arg;
    return !w->maximized && !w->fullscreen && probe_output_ready(w);
}

static bool is_fullscreen(const HostTestWindow *w, const void *arg)
{
    (void)arg;
    return w->fullscreen && w->w == w->display.w && w->h == w->display.h && probe_output_ready(w);
}

static bool is_windowed(const HostTestWindow *w, const void *arg)
{
    (void)arg;
    return !w->fullscreen && probe_output_ready(w);
}

static double centre_x(const HostTestWindow *w, int x)
{
    return w->picture.x + (x + 0.5) * w->picture.w / PROBE_W;
}

static double centre_y(const HostTestWindow *w, int y)
{
    return w->picture.y + (y + 0.5) * w->picture.h / PROBE_H;
}

// A pushed motion at an output point: the moves it queues (want, or none when NULL) and Windows'
// pointer after it. Appends "<what> ok" or what went wrong to log.
static bool probe_motion(double px, double py, const HostInput *want, bool hidden, const char *what,
                         char *log, size_t size)
{
    char detail[160];
    bool pushed = host_test_mouse_move(px, py);
    bool moves = probe_expect(PROBE_MOVES, want, want != NULL ? 1 : 0, detail, sizeof detail);
    HostTestWindow w;
    bool visible = host_test_window(&w) && w.cursor_visible;
    bool ok = pushed && moves && visible == !hidden;
    size_t len = strlen(log);
    if (ok) {
        snprintf(log + len, size - len, "%s%s ok", len > 0 ? ", " : "", what);
    } else {
        snprintf(log + len, size - len, "%s%s: moves %s, pointer %s", len > 0 ? ", " : "", what,
                 detail, visible ? "shown" : "hidden");
    }
    return ok;
}

static void probe_auto_geometry(void)
{
    char geometry[400];
    char picture[160];
    bool ok = probe_geometry(geometry, sizeof geometry);
    bool pic = probe_auto_picture("geometry", picture, sizeof picture);
    probe_check("geometry", ok && pic ? PROBE_PASS : PROBE_FAIL, "%s; picture %s", geometry,
                picture);
}

// resize_wide and resize_tall: the size reached, the picture, the bar's clamp, the pointer.
static void probe_auto_resize(const char *name, int width, int height, bool wide)
{
    probe_settle(20);
    if (!host_test_resize(width, height)) {
        probe_check(name, PROBE_FAIL, "SDL_SetWindowSize refused");
        return;
    }
    ProbeSize size = {width, height};
    HostTestWindow w;
    if (!probe_wait(has_size, &size, &w)) {
        probe_check(name, PROBE_FAIL, "size not reached: %dx%d, output %dx%d", w.w, w.h, w.out_w,
                    w.out_h);
        return;
    }
    probe_settle(100);
    host_test_window(&w);
    char picture[160];
    bool pic = probe_auto_picture(name, picture, sizeof picture);

    // A first motion sets a known move point.
    host_test_mouse_move(centre_x(&w, 80), centre_y(&w, 60));
    probe_collect();
    char log[300] = "";
    HostInput m = move(160, 100);
    bool ok =
        probe_motion(centre_x(&w, 160), centre_y(&w, 100), &m, true, "centre", log, sizeof log);
    // The middle of the bar: clamped to the picture's edge, and Windows' pointer shows.
    double bx = wide ? w.picture.x / 2.0 : w.picture.x + w.picture.w / 2.0;
    double by = wide ? w.picture.y + w.picture.h / 2.0
                     : w.picture.y + w.picture.h + (w.out_h - w.picture.y - w.picture.h) / 2.0;
    m = wide ? move(0, 100) : move(160, 199);
    ok = probe_motion(bx, by, &m, false, "bar", log, sizeof log) && ok;
    static const int points[3][2] = {{0, 0}, {319, 199}, {160, 100}};
    for (int i = 0; i < 3; i++) {
        char what[16];
        snprintf(what, sizeof what, "%d,%d", points[i][0], points[i][1]);
        m = move(points[i][0], points[i][1]);
        ok = probe_motion(centre_x(&w, points[i][0]), centre_y(&w, points[i][1]), &m, true, what,
                          log, sizeof log) &&
             ok;
    }
    // A quarter pixel off the centre, inside the same picture pixel: no event.
    ok = probe_motion(centre_x(&w, 160) + w.picture.w / (4.0 * PROBE_W),
                      centre_y(&w, 100) - w.picture.h / (4.0 * PROBE_H), NULL, true, "same pixel",
                      log, sizeof log) &&
         ok;
    probe_check(name, pic && ok ? PROBE_PASS : PROBE_FAIL, "%dx%d; picture %s; mouse %s", w.w, w.h,
                picture, log);
}

// maximize and restore: the state reached and the picture; only the dummy driver may refuse.
static void probe_auto_window_call(const char *name, bool (*call)(void),
                                   bool (*cond)(const HostTestWindow *w, const void *arg))
{
    probe_settle(20);
    if (!call()) {
        probe_check(name, probe_dummy ? PROBE_SKIP : PROBE_FAIL, "the %s driver refuses",
                    probe_dummy ? "dummy" : "video");
        return;
    }
    HostTestWindow w;
    if (!probe_wait(cond, NULL, &w)) {
        probe_check(name, PROBE_FAIL, "state not reached: %dx%d %s", w.w, w.h, probe_state(&w));
        return;
    }
    probe_settle(100);
    host_test_window(&w);
    char picture[160];
    bool pic = probe_auto_picture(name, picture, sizeof picture);
    probe_check(name, pic ? PROBE_PASS : PROBE_FAIL, "%dx%d %s; picture %s", w.w, w.h,
                probe_state(&w), picture);
}

// Alt+Enter: either Alt with either Enter toggles fullscreen; that Enter's make, repeats and break
// never reach the queue, Alt does; Enter alone is an ordinary key.
static void probe_auto_alt_enter(void)
{
    probe_settle(20);
    HostTestWindow w;
    host_test_key(HOST_TEST_SC_LALT, true, false, HOST_TEST_KMOD_LALT);
    host_test_key(HOST_TEST_SC_RETURN, true, false, HOST_TEST_KMOD_LALT);
    bool full = probe_wait(is_fullscreen, NULL, &w);
    int full_w = w.w;
    int full_h = w.h;
    char picture[160] = "not taken";
    bool pic = false;
    if (full) {
        probe_pump_for(100);
        pic = probe_auto_picture("alt_enter", picture, sizeof picture);
    }
    host_test_key(HOST_TEST_SC_RETURN, true, true, HOST_TEST_KMOD_LALT);
    host_test_key(HOST_TEST_SC_RETURN, true, true, HOST_TEST_KMOD_LALT);
    host_test_key(HOST_TEST_SC_RETURN, false, false, HOST_TEST_KMOD_LALT);
    host_test_key(HOST_TEST_SC_LALT, false, false, HOST_TEST_KMOD_NONE);
    char left_keys[160];
    bool left = false;
    PROBE_EXPECT(left, PROBE_KEYS, left_keys, key(0x38, false, true), key(0x38, false, false));

    host_test_key(HOST_TEST_SC_RALT, true, false, HOST_TEST_KMOD_RALT);
    host_test_key(HOST_TEST_SC_KP_ENTER, true, false, HOST_TEST_KMOD_RALT);
    bool windowed = probe_wait(is_windowed, NULL, &w);
    host_test_key(HOST_TEST_SC_KP_ENTER, true, true, HOST_TEST_KMOD_RALT);
    host_test_key(HOST_TEST_SC_KP_ENTER, true, true, HOST_TEST_KMOD_RALT);
    host_test_key(HOST_TEST_SC_KP_ENTER, false, false, HOST_TEST_KMOD_RALT);
    host_test_key(HOST_TEST_SC_RALT, false, false, HOST_TEST_KMOD_NONE);
    char right_keys[160];
    bool right = false;
    PROBE_EXPECT(right, PROBE_KEYS, right_keys, key(0x38, true, true), key(0x38, true, false));

    host_test_key(HOST_TEST_SC_RETURN, true, false, HOST_TEST_KMOD_NONE);
    host_test_key(HOST_TEST_SC_RETURN, false, false, HOST_TEST_KMOD_NONE);
    char enter_keys[160];
    bool enter = false;
    PROBE_EXPECT(enter, PROBE_KEYS, enter_keys, key(0x1C, false, true), key(0x1C, false, false));
    probe_check("alt_enter",
                full && pic && left && windowed && right && enter ? PROBE_PASS : PROBE_FAIL,
                "fullscreen %s %dx%d (display %dx%d), picture %s; keys %s; windowed %s, keys %s; "
                "Enter alone %s",
                full ? "yes" : "no", full_w, full_h, w.display.w, w.display.h, picture, left_keys,
                windowed ? "yes" : "no", right_keys, enter_keys);
}

typedef struct ProbePress {
    int scancode;
    uint16_t mod;
} ProbePress;

static void probe_auto_keys(void)
{
    probe_settle(20);
    static const ProbePress presses[] = {
        {HOST_TEST_SC_A, HOST_TEST_KMOD_NONE},     {HOST_TEST_SC_UP, HOST_TEST_KMOD_NONE},
        {HOST_TEST_SC_KP_8, HOST_TEST_KMOD_NUM},   {HOST_TEST_SC_LGUI, HOST_TEST_KMOD_NONE},
        {HOST_TEST_SC_PAUSE, HOST_TEST_KMOD_NONE}, {HOST_TEST_SC_PRINTSCREEN, HOST_TEST_KMOD_NONE},
        {HOST_TEST_SC_F13, HOST_TEST_KMOD_NONE},
    };
    for (size_t i = 0; i < sizeof presses / sizeof presses[0]; i++) {
        host_test_key(presses[i].scancode, true, false, presses[i].mod);
        host_test_key(presses[i].scancode, false, false, presses[i].mod);
    }
    // A repeat is a make.
    host_test_key(HOST_TEST_SC_A, true, false, HOST_TEST_KMOD_NONE);
    host_test_key(HOST_TEST_SC_A, true, true, HOST_TEST_KMOD_NONE);
    host_test_key(HOST_TEST_SC_A, false, false, HOST_TEST_KMOD_NONE);
    char detail[400];
    bool ok = false;
    PROBE_EXPECT(ok, PROBE_KEYS, detail, key(0x1E, false, true), key(0x1E, false, false),
                 key(0x48, true, true), key(0x48, true, false), key(0x48, false, true),
                 key(0x48, false, false), key(0x5B, true, true), key(0x5B, true, false),
                 key(0x1E, false, true), key(0x1E, false, true), key(0x1E, false, false));
    probe_check("keys", ok ? PROBE_PASS : PROBE_FAIL,
                "A, Up, keypad 8, left Windows, Pause, Print Screen, F13, A with a repeat: %s",
                detail);
}

static void probe_auto_buttons(void)
{
    probe_settle(20);
    HostTestWindow w;
    if (!host_test_window(&w)) {
        probe_check("buttons", PROBE_FAIL, "no window");
        return;
    }
    host_test_mouse_button(HOST_TEST_BUTTON_LEFT, true, centre_x(&w, 10), centre_y(&w, 20));
    host_test_mouse_button(HOST_TEST_BUTTON_LEFT, false, centre_x(&w, 10), centre_y(&w, 20));
    host_test_mouse_button(HOST_TEST_BUTTON_RIGHT, true, centre_x(&w, 300), centre_y(&w, 180));
    host_test_mouse_button(HOST_TEST_BUTTON_RIGHT, false, centre_x(&w, 300), centre_y(&w, 180));
    host_test_mouse_button(HOST_TEST_BUTTON_MIDDLE, true, centre_x(&w, 50), centre_y(&w, 50));
    host_test_mouse_button(HOST_TEST_BUTTON_MIDDLE, false, centre_x(&w, 50), centre_y(&w, 50));
    char detail[300];
    bool ok = false;
    PROBE_EXPECT(ok, PROBE_BUTTONS, detail, button(0, true, 10, 20), button(0, false, 10, 20),
                 button(1, true, 300, 180), button(1, false, 300, 180));
    probe_check("buttons", ok ? PROBE_PASS : PROBE_FAIL, "left, right, middle: %s", detail);
}

static void probe_auto_focus_loss(void)
{
    probe_settle(20);
    HostTestWindow w;
    if (!host_test_window(&w)) {
        probe_check("focus_loss", PROBE_FAIL, "no window");
        return;
    }
    host_test_key(HOST_TEST_SC_LSHIFT, true, false, HOST_TEST_KMOD_LSHIFT);
    host_test_key(HOST_TEST_SC_A, true, false, HOST_TEST_KMOD_LSHIFT);
    host_test_key(HOST_TEST_SC_UP, true, false, HOST_TEST_KMOD_LSHIFT);
    host_test_mouse_button(HOST_TEST_BUTTON_LEFT, true, centre_x(&w, 30), centre_y(&w, 40));
    char held[160];
    bool ok_held = false;
    PROBE_EXPECT(ok_held, PROBE_KEYS | PROBE_BUTTONS, held, key(0x2A, false, true),
                 key(0x1E, false, true), key(0x48, true, true), button(0, true, 30, 40));
    host_test_window_event(HOST_TEST_FOCUS_LOST);
    char lost[160];
    bool ok_lost = false;
    PROBE_EXPECT(ok_lost, PROBE_KEYS | PROBE_BUTTONS, lost, key(0x1E, false, false),
                 key(0x2A, false, false), key(0x48, true, false), button(0, false, 30, 40));
    host_test_window_event(HOST_TEST_FOCUS_LOST);
    char again[160];
    bool ok_again = probe_expect(PROBE_KEYS | PROBE_BUTTONS, NULL, 0, again, sizeof again);
    probe_check("focus_loss", ok_held && ok_lost && ok_again ? PROBE_PASS : PROBE_FAIL,
                "held %s; focus lost: %s; again: %s", held, lost, again);
}

static void probe_auto_locks(void)
{
    uint16_t old = host_test_set_mods(HOST_TEST_KMOD_NUM);
    uint8_t num = host_lock_flags();
    host_test_set_mods(HOST_TEST_KMOD_CAPS);
    uint8_t caps = host_lock_flags();
    host_test_set_mods(HOST_TEST_KMOD_SCROLL);
    uint8_t scroll = host_lock_flags();
    host_test_set_mods(HOST_TEST_KMOD_NUM | HOST_TEST_KMOD_CAPS | HOST_TEST_KMOD_SCROLL);
    uint8_t all = host_lock_flags();
    host_test_set_mods(HOST_TEST_KMOD_LSHIFT | HOST_TEST_KMOD_LCTRL);
    uint8_t none = host_lock_flags();
    host_test_set_mods(old);
    bool ok = num == 0x20 && caps == 0x40 && scroll == 0x10 && all == 0x70 && none == 0;
    probe_check("locks", ok ? PROBE_PASS : PROBE_FAIL,
                "Num %02X, Caps %02X, Scroll %02X, all three %02X, Shift+Ctrl %02X; mods %04X "
                "restored",
                num, caps, scroll, all, none, old);
}

// [DR-1.0.1 #38] CP_38 D-14, D-18: a focus gain queues one event with the lock flags SDL holds when
// host processes it.
static void probe_auto_focus_gain(void)
{
    probe_settle(20);
    uint16_t old = host_test_set_mods(HOST_TEST_KMOD_NUM | HOST_TEST_KMOD_CAPS);
    host_test_window_event(HOST_TEST_FOCUS_GAINED);
    char num_caps[120];
    bool ok_num_caps = false;
    PROBE_EXPECT(ok_num_caps, PROBE_FOCUS, num_caps, gained(0x60));
    host_test_set_mods(HOST_TEST_KMOD_SCROLL);
    host_test_window_event(HOST_TEST_FOCUS_GAINED);
    char scroll[120];
    bool ok_scroll = false;
    PROBE_EXPECT(ok_scroll, PROBE_FOCUS, scroll, gained(0x10));
    host_test_set_mods(old);
    probe_check("focus_gain", ok_num_caps && ok_scroll ? PROBE_PASS : PROBE_FAIL,
                "Num and Caps Lock: %s; Scroll Lock: %s; mods %04X restored", num_caps, scroll,
                old);
}

static void probe_auto_stall(void)
{
    // 300 ms with no host call: port time counts 10 ms.
    uint64_t before = host_time_ns();
    long long raw_start = probe_now_ns();
    while (probe_now_ns() - raw_start < 300000000LL) {
    }
    long long raw = probe_now_ns() - raw_start;
    uint64_t after = host_time_ns();
    probe_check("stall", after - before == 10 * MS ? PROBE_PASS : PROBE_FAIL,
                "raw %lld ms, port %llu ns", raw / 1000000LL, (unsigned long long)(after - before));

    // The sleep reaches its target and ends within 100 ms raw of it.
    // [DR-1.0.1 #43] After 250 ms asleep, so the spin's CPU, spent against a hard cap's quota,
    // cannot fall inside the measurement (CP_43 D-6).
    probe_settle(250);
    uint64_t target = host_time_ns() + 100 * MS;
    raw_start = probe_now_ns();
    host_sleep_until_ns(target);
    raw = probe_now_ns() - raw_start;
    uint64_t end = host_time_ns();
    probe_check("sleep", end >= target && raw < 200000000LL ? PROBE_PASS : PROBE_FAIL,
                "100 ms of port time: reached %s, raw %lld.%03lld ms", end >= target ? "yes" : "no",
                raw / 1000000LL, (raw / 1000LL) % 1000LL);
}

// Two close requests in one batch call the quit handler once.
static void probe_auto_close(void)
{
    probe_settle(20);
    probe_quit_calls = 0;
    probe_input_closed = false;
    host_test_window_event(HOST_TEST_CLOSE);
    host_test_window_event(HOST_TEST_CLOSE);
    probe_collect();
    probe_check("close", probe_quit_calls == 1 && probe_input_closed ? PROBE_PASS : PROBE_FAIL,
                "two close requests: the handler called %d times", probe_quit_calls);
}

// ------------------------------------------------------------------------- the ring (#38)

// [DR-1.0.1 #38] CP_38 D-12: engine/input's checks, driven by host events pushed into host's
// queue and read back through kbd_poll and input_get, as the game reads them. The BIOS state is
// set to Num Lock alone first, so the results do not depend on the desk's keyboard.

// [DR-1.0.1 #38] Pushed host keys: one event, a make, a break, both.
static void ring_key(int scan, bool e0, bool down)
{
    HostInput in = key(scan, e0, down);
    host_push_input(&in);
}

static void ring_make(int scan) { ring_key(scan, false, true); }
static void ring_break(int scan) { ring_key(scan, false, false); }

static void ring_tap(int scan)
{
    ring_make(scan);
    ring_break(scan);
}

// [DR-1.0.1 #38] A modifier (0: none) and a key held, one kbd_poll, both released.
static void ring_press(int modifier, int scan, bool e0)
{
    if (modifier != 0) {
        ring_make(modifier);
    }
    ring_key(scan, e0, true);
    kbd_poll();
    ring_key(scan, e0, false);
    if (modifier != 0) {
        ring_break(modifier);
    }
}

// [DR-1.0.1 #38] A wanted ring record.
typedef struct ProbeWant {
    int type;
    int scan;
    int shift; // -1: any (an arrow's key event keeps its slot's shift)
    int x, y;
    uint16_t code;
    bool xy; // x and y compared too
} ProbeWant;

// [DR-1.0.1 #38] A wanted record: type, code, scan, shift; REC_XY also compares x and y.
#define REC(type, code, scan, shift) {(type), (scan), (shift), 0, 0, (code), false}
#define REC_XY(type, code, scan, shift, x, y) {(type), (scan), (shift), (x), (y), (code), true}

// [DR-1.0.1 #38] The records read for the check in progress.
enum { PROBE_MAX_RECORDS = 64 };
static INPUT_EVENT probe_records[PROBE_MAX_RECORDS];
static int probe_record_count;

// [DR-1.0.1 #38] Reads every queued record (input_get until it gives 0) into probe_records.
static void probe_ring_take(void)
{
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
        if (probe_record_count < PROBE_MAX_RECORDS) {
            probe_records[probe_record_count] = ev;
        }
        probe_record_count++;
    }
}

// [DR-1.0.1 #38] The records read since the last call, the queued ones included, equal want, in
// order; the detail lists them as {type code scan shift x y}.
static bool probe_ring_expect(const ProbeWant *want, int count, char *detail, size_t size)
{
    probe_ring_take();
    int n = probe_record_count;
    probe_record_count = 0;
    bool same = n == count;
    size_t len = 0;
    detail[0] = '\0';
    for (int i = 0; i < n && i < PROBE_MAX_RECORDS; i++) {
        const INPUT_EVENT *r = &probe_records[i];
        if (i < count) {
            const ProbeWant *w = &want[i];
            same = same && r->type == w->type && (uint16_t)r->code == w->code &&
                   r->scan == w->scan && (w->shift < 0 || (uint16_t)r->shift == w->shift) &&
                   (!w->xy || (r->x == w->x && r->y == w->y));
        }
        int k = snprintf(detail + len, size - len, "%s{%d %04X %02X %04X %d %d}",
                         len > 0 ? " " : "", r->type, (unsigned)(uint16_t)r->code,
                         (unsigned)(uint16_t)r->scan, (unsigned)(uint16_t)r->shift, r->x, r->y);
        if (k > 0 && (size_t)k < size - len) {
            len += (size_t)k;
        }
    }
    if (n == 0) {
        snprintf(detail, size, "nothing");
    }
    return same;
}

// [DR-1.0.1 #38] ok stays true only while every expectation holds.
#define PROBE_RING(ok, detail, ...)                                                                \
    do {                                                                                           \
        const ProbeWant want_[] = {__VA_ARGS__};                                                   \
        bool same_ = probe_ring_expect(want_, (int)(sizeof want_ / sizeof want_[0]), (detail),     \
                                       sizeof(detail));                                            \
        (ok) = (ok) && same_;                                                                      \
    } while (0)

// [DR-1.0.1 #38] SJ_decomp traces/p206/keys/decoded.txt: key right, key z, key left at SJ's title,
// each key's events read before the next, the mouse at (15, 180): x, y, shift, scan, code and type
// of the seven records.
static void probe_ring_observed(void)
{
    g_mouse_x = 15;
    g_mouse_y = 180;
    ring_make(0x4D);
    kbd_poll();
    probe_ring_take();
    ring_break(0x4D);
    ring_make(0x2C);
    kbd_poll();
    probe_ring_take();
    ring_break(0x2C);
    ring_make(0x4B);
    ring_break(0x4B);
    kbd_poll();
    bool ok = true;
    char detail[400];
    PROBE_RING(ok, detail, REC_XY(6, 0xFFB3, 0x4D, 0x0000, 15, 180), REC_XY(9, 0, 0, 0, 15, 180),
               REC_XY(12, 0, 0, 0, 15, 180), REC_XY(6, 0x007A, 0x2C, 0x0220, 15, 180),
               REC_XY(6, 0xFFB5, 0x4B, 0x0000, 15, 180), REC_XY(8, 0, 0, 0, 15, 180),
               REC_XY(12, 0, 0, 0, 15, 180));
    probe_check("ring_observed", ok ? PROBE_PASS : PROBE_FAIL, "right, z, left: %s", detail);
}

// [DR-1.0.1 #38] TA-1.0.1.1 §4.3's table on a few keys, their modifiers held at the poll.
static void probe_ring_keys(void)
{
    enum { LSHIFT = 0x2A, CTRL = 0x1D, ALT = 0x38 };
    ring_press(0, 0x3B, false);
    ring_press(LSHIFT, 0x3B, false);
    ring_press(CTRL, 0x3B, false);
    ring_press(ALT, 0x3B, false);
    ring_press(0, 0x44, false);
    ring_press(0, 0x57, false);
    ring_press(0, 0x58, false);
    ring_press(CTRL, 0x1E, false);
    ring_press(LSHIFT, 0x2C, false);
    ring_press(ALT, 0x0D, false);
    ring_press(0, 0x47, false);
    ring_press(LSHIFT, 0x47, false);
    ring_press(0, 0x47, true);
    ring_make(CTRL);
    ring_make(LSHIFT);
    ring_make(0x01);
    kbd_poll();
    ring_break(0x01);
    ring_break(LSHIFT);
    ring_break(CTRL);
    bool ok = true;
    char detail[400];
    PROBE_RING(ok, detail, REC(6, 0xFFC5, 0x3B, 0x0220), REC(6, 0xFFAC, 0x3B, 0x0222),
               REC(6, 0xFFA2, 0x3B, 0x0224), REC(6, 0xFF98, 0x3B, 0x0228),
               REC(6, 0xFFBC, 0x44, 0x0220), REC(6, 0x0001, 0x1E, 0x0224),
               REC(6, 0x005A, 0x2C, 0x0222), REC(6, 0x007D, 0x0D, 0x0228),
               REC(6, 0x0037, 0x47, 0x0220), REC(6, 0xFFB9, 0x47, 0x0222),
               REC(6, 0x0037, 0x47, 0x0220), REC(6, 0x001B, 0x01, 0x0226));
    probe_check("ring_keys", ok ? PROBE_PASS : PROBE_FAIL,
                "F1, Shift/Ctrl/Alt+F1, F10, F11, F12, Ctrl+A, Shift+Z, Alt+=, keypad 7, "
                "Shift+keypad 7, grey Home, Ctrl+Shift+Esc: %s",
                detail);
}

// [DR-1.0.1 #38] kbd_isr's arrows: repeats dropped, g_gui_state's repeats to the BIOS, passthrough.
static void probe_ring_arrows(void)
{
    bool ok = true;
    char plain[160];
    ring_key(0x4D, true, true);
    ring_key(0x4D, true, true);
    ring_key(0x4D, true, true);
    ring_key(0x4D, true, false);
    kbd_poll();
    PROBE_RING(ok, plain, REC(6, 0xFFB3, 0x4D, -1), REC(9, 0, 0, 0), REC(12, 0, 0, 0));
    char gui[200];
    g_gui_state = 1;
    ring_key(0x48, true, true);
    ring_key(0x48, true, true);
    kbd_poll();
    ring_key(0x48, true, false);
    PROBE_RING(ok, gui, REC(6, 0xFFB8, 0x48, -1), REC(10, 0, 0, 0), REC(6, 0x0038, 0x48, 0x0220),
               REC(13, 0, 0, 0));
    g_gui_state = 0;
    char pass[160];
    kbd_set_passthrough(7);
    ring_press(0, 0x48, true);
    ring_press(0, 0x48, false);
    PROBE_RING(ok, pass, REC(6, 0xFFB8, 0x48, 0x0220), REC(6, 0x0038, 0x48, 0x0220));
    kbd_set_passthrough(0);
    bool restored = kbd_set_passthrough(-1) == 0 && g_gui_state == 0;
    probe_check("ring_arrows", ok && restored ? PROBE_PASS : PROBE_FAIL,
                "grey Right x3 and its break: %s; g_gui_state 1, grey Up x2 and its break: %s; "
                "passthrough, grey Up and keypad 8: %s; restored %s",
                plain, gui, pass, restored ? "yes" : "no");
}

// [DR-1.0.1 #38] The lock keys toggle the flags and change the keys they govern; Alt with keypad
// digits.
static void probe_ring_locks(void)
{
    enum { LSHIFT = 0x2A, ALT = 0x38, CAPS = 0x3A, NUM = 0x45 };
    uint8_t flags[4];
    ring_tap(CAPS);
    input_pump();
    flags[0] = input_test_bios_flags();
    ring_press(0, 0x1E, false);
    ring_press(LSHIFT, 0x1E, false);
    ring_tap(CAPS);
    input_pump();
    flags[1] = input_test_bios_flags();
    ring_tap(NUM);
    input_pump();
    flags[2] = input_test_bios_flags();
    ring_press(0, 0x47, false);
    ring_tap(NUM);
    input_pump();
    flags[3] = input_test_bios_flags();
    ring_make(ALT);
    ring_tap(0x49);
    ring_tap(0x47);
    ring_break(ALT);
    kbd_poll();
    bool ok = flags[0] == 0x60 && flags[1] == 0x20 && flags[2] == 0x00 && flags[3] == 0x20;
    char detail[300];
    PROBE_RING(ok, detail, REC(6, 0x0041, 0x1E, 0x0260), REC(6, 0x0061, 0x1E, 0x0262),
               REC(6, 0xFFB9, 0x47, 0x0200), REC(6, 0x0061, 0xB8, 0x0220));
    probe_check("ring_locks", ok ? PROBE_PASS : PROBE_FAIL,
                "flags after Caps %02X, Caps %02X, Num %02X, Num %02X; a, Shift+a with Caps, "
                "keypad 7 without Num, Alt 9 7: %s",
                flags[0], flags[1], flags[2], flags[3], detail);
}

// [DR-1.0.1 #38] mouse_event_handler's state and events; the middle button is ignored (AD-18).
static void probe_ring_mouse(void)
{
    HostInput in = move(100, 50);
    host_push_input(&in);
    input_pump();
    bool ok = g_mouse_x == 100 && g_mouse_y == 50 && g_mouse_activity == 1;
    char moved[80];
    snprintf(moved, sizeof moved, "x %d, y %d, activity %d", g_mouse_x, g_mouse_y,
             g_mouse_activity);
    static const int clicks[3][3] = {{0, 10, 20}, {1, 300, 180}, {2, 50, 50}};
    for (int i = 0; i < 3; i++) {
        in = button(clicks[i][0], true, clicks[i][1], clicks[i][2]);
        host_push_input(&in);
        in = button(clicks[i][0], false, clicks[i][1], clicks[i][2]);
        host_push_input(&in);
    }
    input_pump();
    bool position = g_mouse_x == 300 && g_mouse_y == 180;
    char detail[300];
    PROBE_RING(ok, detail, REC_XY(3, 0x0001, 0, 0, 10, 20), REC_XY(2, 0x0001, 0, 0, 10, 20),
               REC_XY(5, 0x0001, 0, 0, 300, 180), REC_XY(4, 0x0001, 0, 0, 300, 180));
    probe_check("ring_mouse", ok && position ? PROBE_PASS : PROBE_FAIL,
                "move to 100,50: %s; left at 10,20, right at 300,180, middle at 50,50: %s; "
                "position %d,%d",
                moved, detail, g_mouse_x, g_mouse_y);
}

// [DR-1.0.1 #38] CP_38 D-15, D-18: a focus gain sets Scroll, Num and Caps Lock to its locks and
// keeps the held Shift and Insert (off here); a key after it reads the new state.
static void probe_ring_focus(void)
{
    enum { LSHIFT = 0x2A };
    uint8_t flags[6];
    flags[0] = input_test_bios_flags();
    HostInput in = gained(0x60);
    host_push_input(&in);
    input_pump();
    flags[1] = input_test_bios_flags();
    ring_make(LSHIFT);
    input_pump();
    flags[2] = input_test_bios_flags();
    in = gained(0x10);
    host_push_input(&in);
    input_pump();
    flags[3] = input_test_bios_flags();
    ring_break(LSHIFT);
    in = gained(0xFF);
    host_push_input(&in);
    input_pump();
    flags[4] = input_test_bios_flags();
    ring_press(0, 0x1E, false);
    bool ok = true;
    char detail[160];
    PROBE_RING(ok, detail, REC(6, 0x0041, 0x1E, 0x0270));
    in = gained(0x20);
    host_push_input(&in);
    input_pump();
    flags[5] = input_test_bios_flags();
    ok = ok && flags[0] == 0x20 && flags[1] == 0x60 && flags[2] == 0x62 && flags[3] == 0x12 &&
         flags[4] == 0x70 && flags[5] == 0x20;
    probe_check("ring_focus", ok ? PROBE_PASS : PROBE_FAIL,
                "flags %02X; gained 60: %02X; left Shift: %02X; gained 10: %02X; Shift up, "
                "gained FF: %02X; a: %s; gained 20: %02X",
                flags[0], flags[1], flags[2], flags[3], flags[4], detail, flags[5]);
}

// [DR-1.0.1 #38] The ring's checks from a known state: the program image, the ring flushed, then
// Num Lock alone (after the flush's pump, so a focus gain still queued cannot set the desk's
// locks: CP_38 D-18).
static void probe_auto_ring(void)
{
    probe_settle(20);
    input_reset();
    input_init();
    input_test_bios_init(0x20);
    input_clock_reset();
    probe_ring_observed();
    probe_ring_keys();
    probe_ring_arrows();
    probe_ring_locks();
    probe_ring_mouse();
    probe_ring_focus();
}

// ----------------------------------------------------------------------- the drawn cursor (#40)

// [DR-1.0.1 #40] CP_40 D-10: a 14 x 14 test shape as an MSH image as loaded (width and height at
// +4 and +6, pixels from +9): an X of colour 0Fh on both diagonals, FFh elsewhere.
enum { PROBE_SHAPE = 14, PROBE_SHAPE_COLOUR = 0x0F };
static uint8_t probe_shape[9 + PROBE_SHAPE * PROBE_SHAPE];

static bool probe_shape_opaque(int i, int j) { return i == j || i == PROBE_SHAPE - 1 - j; }

// [DR-1.0.1 #40] host's screen against the pattern with the shape drawn at (cx, cy), clipped at the
// right and bottom edges (cx < 0: no cursor). *drawn counts the shape's pixels that differ from the
// pattern under them (the check's own input).
static long probe_cursor_wrong(int cx, int cy, int *drawn)
{
    const uint8_t *screen = host_screen();
    long wrong = 0;
    *drawn = 0;
    for (int y = 0; y < PROBE_H; y++) {
        for (int x = 0; x < PROBE_W; x++) {
            uint8_t want = probe_pattern_screen[y * PROBE_W + x];
            int i = x - cx;
            int j = y - cy;
            if (cx >= 0 && i >= 0 && i < PROBE_SHAPE && j >= 0 && j < PROBE_SHAPE &&
                probe_shape_opaque(i, j)) {
                *drawn += want != PROBE_SHAPE_COLOUR;
                want = PROBE_SHAPE_COLOUR;
            }
            wrong += screen[y * PROBE_W + x] != want;
        }
    }
    return wrong;
}

// [DR-1.0.1 #40] A pushed move taken by engine/input, then a frame.
static void probe_cursor_move(int16_t x, int16_t y)
{
    HostInput in = move(x, y);
    host_push_input(&in);
    input_pump();
    probe_cursor_frame();
}

// [DR-1.0.1 #40] CP_40 D-10: the mouse as mouse_init leaves it (no warp), the test shape shown,
// pushed moves to (100, 50) and (315, 195), each with a frame: the shape's opaque pixels at the
// point and the pattern elsewhere (the old point restored), the 5 x 5 corner at the edge; then the
// cursor idle (activity 255, mouse_idle_tick) and a frame: the pattern alone. A read-back after the
// first move is checked as the window's pictures.
static void probe_auto_cursor(void)
{
    probe_settle(20);
    memset(probe_shape, 0, 9);
    probe_shape[4] = PROBE_SHAPE;
    probe_shape[6] = PROBE_SHAPE;
    for (int j = 0; j < PROBE_SHAPE; j++) {
        for (int i = 0; i < PROBE_SHAPE; i++) {
            probe_shape[9 + j * PROBE_SHAPE + i] =
                probe_shape_opaque(i, j) ? PROBE_SHAPE_COLOUR : 0xFF;
        }
    }
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 1;
    mouse_set_cursor(probe_shape);
    mouse_show();
    drawbuf_present();
    probe_cursor_move(100, 50);
    int drawn_point = 0;
    long point = probe_cursor_wrong(100, 50, &drawn_point);
    bool active = g_mouse_activity == 1 && g_mouse_x == 100 && g_mouse_y == 50;
    char picture[160];
    bool pic = probe_auto_picture("cursor", picture, sizeof picture);
    probe_cursor_move(315, 195);
    int drawn_edge = 0;
    long edge = probe_cursor_wrong(315, 195, &drawn_edge);
    g_mouse_activity = 255;
    mouse_idle_tick();
    probe_cursor_frame();
    int drawn_idle = 0;
    long idle = probe_cursor_wrong(-1, 0, &drawn_idle);
    bool ok = point == 0 && drawn_point == 28 && active && pic && edge == 0 && drawn_edge == 5 &&
              idle == 0 && g_mouse_activity == 0;
    probe_check("cursor", ok ? PROBE_PASS : PROBE_FAIL,
                "at 100,50: %ld wrong, %d shape pixels, activity %d; picture %s; at 315,195: %ld "
                "wrong, %d shape pixels; idle: %ld wrong",
                point, drawn_point, active ? 1 : 0, picture, edge, drawn_edge, idle);
}

static bool probe_maximize(void) { return host_test_maximize(); }

static bool probe_restore(void) { return host_test_restore(); }

static int probe_input_auto(void)
{
    probe_input_row("start", "auto");
    // [DR-1.0.1 #37] The host is already up.
    // [DR-1.0.1 #40] The pattern through engine/draw (CP_40 D-10).
    if (!probe_input_start()) {
        probe_input_row("end", "no buffer");
        probe_tsv_flush(true);
        return 1;
    }
    probe_settle(300);
    HostTestWindow w;
    memset(&w, 0, sizeof w);
    host_test_window(&w);
    probe_dummy = strcmp(w.driver, "dummy") == 0;
    probe_input_row("driver", "%s", w.driver);

    probe_auto_geometry();
    probe_auto_resize("resize_wide", 900, 450, true);
    probe_auto_resize("resize_tall", 500, 700, false);
    probe_auto_window_call("maximize", probe_maximize, is_maximized);
    probe_auto_window_call("restore", probe_restore, is_restored);
    probe_auto_alt_enter();
    probe_auto_keys();
    probe_auto_buttons();
    probe_auto_focus_loss();
    probe_auto_locks();
    // [DR-1.0.1 #38] CP_38 D-18.
    probe_auto_focus_gain();
    probe_auto_stall();
    // [DR-1.0.1 #38] engine/input's ring on pushed host events (CP_38 D-12).
    probe_auto_ring();
    // [DR-1.0.1 #40] The drawn cursor on pushed moves (CP_40 D-10).
    probe_auto_cursor();
    probe_auto_close();
    // [DR-1.0.1 #37] app_stop shuts the host down after the dispatch.

    probe_input_row("end", "%s", probe_input_closed ? "closed" : "checks");
    if (!probe_tsv_flush(true)) {
        probe_write_failed = true;
    }
    // [DR-1.0.1 #43] The mode's own code; a failed check reaches the exit through the exit rule
    // (CP_43 D-2).
    return probe_input_closed && !probe_write_failed ? 0 : 1;
}

// ------------------------------------------------------------------------------------ the mode

// [DR-1.0.1 #43] probe_entry opened probe.tsv (CP_43 D-2).
int probe_input(const ProbeOptions *options)
{
    return options->automatic ? probe_input_auto() : probe_input_interactive(options);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
