// [DR-1.0.1 #35] [DR-1.0.1 #38] host.input (coding plans CP_35 §4, CP_38 §4): §4.1 Input events
// and Window keys through a headless host: the queue, the key table on SDL's events, Alt+Enter's
// Enter, focus loss, focus gain with its lock flags, the mouse's picture mapping and Windows'
// pointer, the warp, lock flags, the quit handler, and what virtual time drops. SDL's events are
// pushed as the video driver would (host/host_test.h).
//
// Each case starts host (an empty queue and tracking) and stops it. utest runs the cases in file
// and line order, and virtual time is one-way for the process, so the virtual case comes last.
#include "host/host.h"
#include "host/host_test.h"

#include <stdio.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

enum { MAX_EVENTS = 300 };

static HostInput got[MAX_EVENTS];

// Every queued event, after one pump per call; the count may exceed MAX_EVENTS.
static int drain(void)
{
    int n = 0;
    HostInput in;
    while (host_next_input(&in)) {
        if (n < MAX_EVENTS) {
            got[n] = in;
        }
        n++;
    }
    return n;
}

// [DR-1.0.1 #38] Host up with its window shown (the dummy driver gives it input and mouse
// focus), the queue empty: the drain takes the focus gain of the show too.
static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_show_window();
    drain();
    return true;
}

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

// [DR-1.0.1 #38] A focus gain compares its locks.
static bool same(const HostInput *a, const HostInput *b)
{
    if (a->kind != b->kind) {
        return false;
    }
    switch (a->kind) {
    case HOST_KEY:
        return a->scan == b->scan && a->extended == b->extended && a->down == b->down;
    case HOST_MOUSE_MOVE:
        return a->x == b->x && a->y == b->y;
    case HOST_MOUSE_BUTTON:
        return a->button == b->button && a->down == b->down && a->x == b->x && a->y == b->y;
    case HOST_FOCUS_GAINED:
        return a->locks == b->locks;
    default:
        return false;
    }
}

static void describe(const HostInput *in, char *text, size_t size)
{
    switch (in->kind) {
    case HOST_KEY:
        snprintf(text, size, "key %s %s%02X", in->down ? "make" : "break",
                 in->extended ? "E0 " : "", in->scan);
        break;
    case HOST_MOUSE_MOVE:
        snprintf(text, size, "move %d %d", in->x, in->y);
        break;
    case HOST_MOUSE_BUTTON:
        snprintf(text, size, "button %d %s %d %d", in->button, in->down ? "down" : "up", in->x,
                 in->y);
        break;
    // [DR-1.0.1 #38]
    case HOST_FOCUS_GAINED:
        snprintf(text, size, "focus gained %02X", in->locks);
        break;
    default:
        snprintf(text, size, "kind %d", (int)in->kind);
        break;
    }
}

// The queue holds exactly the wanted events, in order.
static void expect_queue(int *utest_result, const char *what, const HostInput *want, int count)
{
    int n = drain();
    char msg[128];
    snprintf(msg, sizeof msg, "%s: %d events, %d wanted", what, n, count);
    EXPECT_EQ_MSG(n, count, msg);
    for (int i = 0; i < n && i < count && i < MAX_EVENTS; i++) {
        char a[48];
        char b[48];
        describe(&got[i], a, sizeof a);
        describe(&want[i], b, sizeof b);
        snprintf(msg, sizeof msg, "%s: event %d is %s, wanted %s", what, i, a, b);
        EXPECT_TRUE_MSG(same(&got[i], &want[i]), msg);
    }
}

#define EXPECT_QUEUE(what, ...)                                                                    \
    do {                                                                                           \
        const HostInput want_[] = {__VA_ARGS__};                                                   \
        expect_queue(utest_result, (what), want_, (int)(sizeof want_ / sizeof want_[0]));          \
    } while (0)
#define EXPECT_EMPTY(what) expect_queue(utest_result, (what), NULL, 0)

static HostTestWindow window(void)
{
    HostTestWindow w;
    if (!host_test_window(&w)) {
        HostTestWindow none = {0};
        return none;
    }
    return w;
}

// A picture pixel's centre in output pixels.
static double centre_x(const HostTestWindow *w, int x)
{
    return w->picture.x + (x + 0.5) * w->picture.w / 320.0;
}

static double centre_y(const HostTestWindow *w, int y)
{
    return w->picture.y + (y + 0.5) * w->picture.h / 200.0;
}

// ------------------------------------------------------------------------------------ the queue

UTEST(input, push_order)
{
    ASSERT_TRUE(start());
    HostInput a = key(0x1E, false, true);
    HostInput b = move(12, 34);
    HostInput c = button(1, true, 300, 199);
    ASSERT_TRUE(host_push_input(&a));
    ASSERT_TRUE(host_push_input(&b));
    ASSERT_TRUE(host_push_input(&c));
    HostInput in;
    ASSERT_TRUE(host_next_input(&in));
    EXPECT_TRUE(in.kind == HOST_KEY && in.scan == 0x1E && !in.extended && in.down);
    ASSERT_TRUE(host_next_input(&in));
    EXPECT_TRUE(in.kind == HOST_MOUSE_MOVE && in.x == 12 && in.y == 34);
    ASSERT_TRUE(host_next_input(&in));
    EXPECT_TRUE(in.kind == HOST_MOUSE_BUTTON && in.button == 1 && in.down && in.x == 300 &&
                in.y == 199);
    EXPECT_FALSE(host_next_input(&in));
    EXPECT_FALSE(host_push_input(NULL));
    EXPECT_FALSE(host_next_input(&in));
    host_shutdown();
}

UTEST(input, queue_full)
{
    ASSERT_TRUE(start());
    int pushed = 0;
    for (int i = 0; i < 256; i++) {
        HostInput in = move(i, i % 200);
        pushed += host_push_input(&in) ? 1 : 0;
    }
    ASSERT_EQ(pushed, 256);
    HostInput extra = move(1, 1);
    EXPECT_FALSE(host_push_input(&extra));
    // SDL's events take the same path: refused while full.
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_A, true, false, 0));
    int n = drain();
    ASSERT_EQ(n, 256);
    for (int i = 0; i < 256; i++) {
        HostInput want = move(i, i % 200);
        char msg[32];
        snprintf(msg, sizeof msg, "event %d", i);
        EXPECT_TRUE_MSG(same(&got[i], &want), msg);
    }
    HostInput in;
    EXPECT_FALSE(host_next_input(&in));
    host_shutdown();
}

// --------------------------------------------------------------------------------------- keys

UTEST(input, sdl_keys)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_A, true, false, 0));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_A, true, true, 0));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_A, false, false, 0));
    // A repeat is a make.
    EXPECT_QUEUE("A", key(0x1E, false, true), key(0x1E, false, true), key(0x1E, false, false));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_UP, true, false, 0));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_UP, false, false, 0));
    EXPECT_QUEUE("Up", key(0x48, true, true), key(0x48, true, false));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_KP_8, true, false, HOST_TEST_KMOD_NUM));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_KP_8, false, false, HOST_TEST_KMOD_NUM));
    EXPECT_QUEUE("keypad 8", key(0x48, false, true), key(0x48, false, false));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RCTRL, true, false, HOST_TEST_KMOD_RCTRL));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RCTRL, false, false, 0));
    EXPECT_QUEUE("right Ctrl", key(0x1D, true, true), key(0x1D, true, false));
    // Pause, Print Screen and keys without a set-1 code are not queued.
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_PAUSE, true, false, 0));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_PAUSE, false, false, 0));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_PRINTSCREEN, true, false, 0));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_PRINTSCREEN, false, false, 0));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_F13, true, false, 0));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_F13, false, false, 0));
    EXPECT_EMPTY("Pause, Print Screen, F13");
    host_shutdown();
}

UTEST(input, alt_enter)
{
    ASSERT_TRUE(start());
    HostTestWindow w = window();
    ASSERT_TRUE(w.shown);
    ASSERT_FALSE(w.fullscreen);
    ASSERT_GT(w.display.w, 0);

    // Left Alt + Enter: fullscreen at the display's size; that Enter's make, repeats and break
    // never reach the queue, Alt does.
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_LALT, true, false, HOST_TEST_KMOD_LALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RETURN, true, false, HOST_TEST_KMOD_LALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RETURN, true, true, HOST_TEST_KMOD_LALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RETURN, true, true, HOST_TEST_KMOD_LALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RETURN, false, false, HOST_TEST_KMOD_LALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_LALT, false, false, 0));
    EXPECT_QUEUE("left Alt + Enter", key(0x38, false, true), key(0x38, false, false));
    w = window();
    EXPECT_TRUE(w.fullscreen);
    EXPECT_EQ(w.w, w.display.w);
    EXPECT_EQ(w.h, w.display.h);

    // Right Alt + keypad Enter: back to the window.
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RALT, true, false, HOST_TEST_KMOD_RALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_KP_ENTER, true, false, HOST_TEST_KMOD_RALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_KP_ENTER, true, true, HOST_TEST_KMOD_RALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_KP_ENTER, true, true, HOST_TEST_KMOD_RALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_KP_ENTER, false, false, HOST_TEST_KMOD_RALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RALT, false, false, 0));
    EXPECT_QUEUE("right Alt + keypad Enter", key(0x38, true, true), key(0x38, true, false));
    EXPECT_FALSE(window().fullscreen);

    // Enter alone is an ordinary key.
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RETURN, true, false, 0));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RETURN, false, false, 0));
    EXPECT_QUEUE("Enter", key(0x1C, false, true), key(0x1C, false, false));

    // An Enter already down when Alt is pressed stays an ordinary key, repeats included.
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RETURN, true, false, 0));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_LALT, true, false, HOST_TEST_KMOD_LALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RETURN, true, true, HOST_TEST_KMOD_LALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RETURN, false, false, HOST_TEST_KMOD_LALT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_LALT, false, false, 0));
    EXPECT_QUEUE("Enter, then Alt", key(0x1C, false, true), key(0x38, false, true),
                 key(0x1C, false, true), key(0x1C, false, false), key(0x38, false, false));
    EXPECT_FALSE(window().fullscreen);
    host_shutdown();
}

UTEST(input, focus_loss)
{
    ASSERT_TRUE(start());
    HostTestWindow w = window();
    ASSERT_GT(w.picture.w, 0);
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_LSHIFT, true, false, HOST_TEST_KMOD_LSHIFT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_A, true, false, HOST_TEST_KMOD_LSHIFT));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_UP, true, false, HOST_TEST_KMOD_LSHIFT));
    // A key broken before the focus loss gets no second break.
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RCTRL, true, false, HOST_TEST_KMOD_RCTRL));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_RCTRL, false, false, HOST_TEST_KMOD_LSHIFT));
    ASSERT_TRUE(
        host_test_mouse_button(HOST_TEST_BUTTON_LEFT, true, centre_x(&w, 30), centre_y(&w, 40)));
    EXPECT_QUEUE("held", key(0x2A, false, true), key(0x1E, false, true), key(0x48, true, true),
                 key(0x1D, true, true), key(0x1D, true, false), button(0, true, 30, 40));

    // Breaks in ascending index (keys without E0 first), then left released at the pointer.
    ASSERT_TRUE(host_test_window_event(HOST_TEST_FOCUS_LOST));
    EXPECT_QUEUE("focus lost", key(0x1E, false, false), key(0x2A, false, false),
                 key(0x48, true, false), button(0, false, 30, 40));
    ASSERT_TRUE(host_test_window_event(HOST_TEST_FOCUS_LOST));
    EXPECT_EMPTY("focus lost again");
    host_shutdown();
}

// -------------------------------------------------------------------------------------- mouse

UTEST(input, mouse)
{
    ASSERT_TRUE(start());
    // The dummy display (1024 x 768) opens the window at 3 x 320 x 3 x 240: no bars.
    HostTestWindow w = window();
    ASSERT_EQ(w.out_w, 960);
    ASSERT_EQ(w.out_h, 720);
    ASSERT_TRUE(w.picture.x == 0 && w.picture.y == 0 && w.picture.w == 960 && w.picture.h == 720);

    ASSERT_TRUE(host_test_mouse_move(centre_x(&w, 160), centre_y(&w, 100)));
    EXPECT_QUEUE("centre of 160, 100", move(160, 100));
    EXPECT_FALSE(window().cursor_visible);
    ASSERT_TRUE(host_test_mouse_move(centre_x(&w, 0), centre_y(&w, 0)));
    EXPECT_QUEUE("centre of 0, 0", move(0, 0));
    // Clamped to the edges; a point already queued adds nothing.
    ASSERT_TRUE(host_test_mouse_move(-5, -5));
    EXPECT_EMPTY("-5, -5");
    ASSERT_TRUE(host_test_mouse_move(2000, 2000));
    EXPECT_QUEUE("2000, 2000", move(319, 199));
    ASSERT_TRUE(host_test_mouse_move(centre_x(&w, 319), centre_y(&w, 199)));
    EXPECT_EMPTY("centre of 319, 199");
    EXPECT_FALSE(window().cursor_visible);

    // Bars left and right: the rectangle 100, 0, 800, 600.
    ASSERT_TRUE(host_test_resize(1000, 600));
    EXPECT_EMPTY("resize");
    w = window();
    ASSERT_EQ(w.out_w, 1000);
    ASSERT_EQ(w.out_h, 600);
    EXPECT_TRUE(w.picture.x == 100 && w.picture.y == 0 && w.picture.w == 800 && w.picture.h == 600);
    ASSERT_TRUE(host_test_mouse_move(centre_x(&w, 10), centre_y(&w, 10)));
    EXPECT_QUEUE("centre of 10, 10", move(10, 10));
    EXPECT_FALSE(window().cursor_visible);
    // Over a bar: clamped, and Windows' pointer shows.
    ASSERT_TRUE(host_test_mouse_move(50, 300));
    EXPECT_QUEUE("bar at 50, 300", move(0, 100));
    EXPECT_TRUE(window().cursor_visible);
    ASSERT_TRUE(host_test_mouse_move(centre_x(&w, 200), centre_y(&w, 50)));
    EXPECT_QUEUE("centre of 200, 50", move(200, 50));
    EXPECT_FALSE(window().cursor_visible);
    // Within the same picture pixel (2.5 x 3 output pixels): nothing.
    ASSERT_TRUE(host_test_mouse_move(centre_x(&w, 200) + 0.4, centre_y(&w, 50) - 0.4));
    EXPECT_EMPTY("same pixel");

    // Left and right with their points; middle and X buttons are not queued.
    ASSERT_TRUE(
        host_test_mouse_button(HOST_TEST_BUTTON_LEFT, true, centre_x(&w, 5), centre_y(&w, 6)));
    ASSERT_TRUE(
        host_test_mouse_button(HOST_TEST_BUTTON_LEFT, false, centre_x(&w, 7), centre_y(&w, 8)));
    ASSERT_TRUE(
        host_test_mouse_button(HOST_TEST_BUTTON_RIGHT, true, centre_x(&w, 300), centre_y(&w, 190)));
    ASSERT_TRUE(host_test_mouse_button(HOST_TEST_BUTTON_RIGHT, false, 999, 599));
    ASSERT_TRUE(host_test_mouse_button(HOST_TEST_BUTTON_MIDDLE, true, 500, 300));
    ASSERT_TRUE(host_test_mouse_button(HOST_TEST_BUTTON_MIDDLE, false, 500, 300));
    ASSERT_TRUE(host_test_mouse_button(HOST_TEST_BUTTON_X1, true, 500, 300));
    ASSERT_TRUE(host_test_mouse_button(HOST_TEST_BUTTON_X1, false, 500, 300));
    EXPECT_QUEUE("buttons", button(0, true, 5, 6), button(0, false, 7, 8),
                 button(1, true, 300, 190), button(1, false, 319, 199));
    host_shutdown();

    // 1366 x 768: the rectangle 171, 0, 1024, 768.
    static const int xs[] = {0, 1, 318, 319};
    for (int i = 0; i < 4; i++) {
        int16_t x = -1;
        int16_t y = -1;
        host_picture_point(1366, 768, 171 + (xs[i] + 0.5) * 1024 / 320.0, (100 + 0.5) * 768 / 200.0,
                           &x, &y);
        char msg[32];
        snprintf(msg, sizeof msg, "x %d", xs[i]);
        EXPECT_EQ_MSG((int)x, xs[i], msg);
        EXPECT_EQ_MSG((int)y, 100, msg);
    }
    // NaN and an empty rectangle give 0 (a quiet NaN from its bits: no division by zero).
    const uint64_t nan_bits = 0x7FF8000000000000ULL;
    double nan;
    memcpy(&nan, &nan_bits, sizeof nan);
    ASSERT_TRUE(nan != nan);
    int16_t x = -1;
    int16_t y = -1;
    host_picture_point(1366, 768, nan, 5000.0, &x, &y);
    EXPECT_EQ((int)x, 0);
    EXPECT_EQ((int)y, 199);
    host_picture_point(0, 0, 50.0, 50.0, &x, &y);
    EXPECT_EQ((int)x, 0);
    EXPECT_EQ((int)y, 0);
}

UTEST(input, warp)
{
    ASSERT_TRUE(start());
    HostTestWindow w = window();
    ASSERT_TRUE(w.input_focus);
    ASSERT_GT(w.picture.w, 0);
    // The warp queues nothing, nor does its own motion (the dummy driver sends one).
    host_warp_mouse(100, 50);
    EXPECT_EMPTY("warp to 100, 50");
    ASSERT_TRUE(host_test_mouse_move(centre_x(&w, 100), centre_y(&w, 50)));
    EXPECT_EMPTY("motion at 100, 50");
    ASSERT_TRUE(host_test_mouse_move(centre_x(&w, 101), centre_y(&w, 50)));
    EXPECT_QUEUE("motion at 101, 50", move(101, 50));
    // Clamped.
    host_warp_mouse(-5, 500);
    EXPECT_EMPTY("warp to -5, 500");
    ASSERT_TRUE(host_test_mouse_move(centre_x(&w, 0), centre_y(&w, 199)));
    EXPECT_EMPTY("motion at 0, 199");
    host_shutdown();
}

// -------------------------------------------------------------------------------- locks, close

UTEST(input, locks_real)
{
    ASSERT_TRUE(start());
    uint16_t old = host_test_set_mods(HOST_TEST_KMOD_NUM);
    EXPECT_EQ((int)host_lock_flags(), 0x20);
    host_test_set_mods(HOST_TEST_KMOD_CAPS);
    EXPECT_EQ((int)host_lock_flags(), 0x40);
    host_test_set_mods(HOST_TEST_KMOD_SCROLL);
    EXPECT_EQ((int)host_lock_flags(), 0x10);
    host_test_set_mods(HOST_TEST_KMOD_NUM | HOST_TEST_KMOD_CAPS | HOST_TEST_KMOD_SCROLL);
    EXPECT_EQ((int)host_lock_flags(), 0x70);
    host_test_set_mods(HOST_TEST_KMOD_LSHIFT | HOST_TEST_KMOD_LCTRL);
    EXPECT_EQ((int)host_lock_flags(), 0);
    host_test_set_mods(old);
    EXPECT_TRUE(host_mouse_present());
    host_shutdown();
}

static int quit_calls;

// Pushes a marker, so its place in the queue shows when the handler ran.
static void on_quit(void)
{
    quit_calls++;
    HostInput marker = move(319, 0);
    host_push_input(&marker);
}

UTEST(input, close)
{
    ASSERT_TRUE(start());
    quit_calls = 0;
    host_set_quit_handler(on_quit);
    // One batch: a key, two close requests and a quit: the handler once, after the key.
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_A, true, false, 0));
    ASSERT_TRUE(host_test_window_event(HOST_TEST_CLOSE));
    ASSERT_TRUE(host_test_window_event(HOST_TEST_CLOSE));
    ASSERT_TRUE(host_test_window_event(HOST_TEST_QUIT));
    EXPECT_QUEUE("close batch", key(0x1E, false, true), move(319, 0));
    EXPECT_EQ(quit_calls, 1);

    // The sleep pumps too.
    ASSERT_TRUE(host_test_window_event(HOST_TEST_CLOSE));
    host_sleep_until_ns(host_time_ns() + 1000000ULL);
    EXPECT_EQ(quit_calls, 2);
    EXPECT_QUEUE("after the sleep", move(319, 0));

    // No handler, nothing called.
    host_set_quit_handler(NULL);
    ASSERT_TRUE(host_test_window_event(HOST_TEST_CLOSE));
    EXPECT_EMPTY("no handler");
    EXPECT_EQ(quit_calls, 2);
    host_shutdown();
}

// [DR-1.0.1 #38] CP_38 D-14: each focus gain queues one event with host_lock_flags() as SDL holds
// the locks when host processes the gain, in its place among the keys. Real time: before the
// virtual case.
UTEST(input, focus_gain)
{
    // The dummy driver gives a new window keyboard focus when it is shown: SDL's own gain.
    ASSERT_TRUE(host_init(true));
    host_show_window();
    int n = drain();
    int gains = 0;
    for (int i = 0; i < n && i < MAX_EVENTS; i++) {
        if (got[i].kind == HOST_FOCUS_GAINED) {
            gains++;
            EXPECT_EQ((int)got[i].locks, (int)host_lock_flags());
        }
    }
    EXPECT_EQ(gains, 1);

    uint16_t old = host_test_set_mods(HOST_TEST_KMOD_NUM | HOST_TEST_KMOD_CAPS);
    ASSERT_TRUE(host_test_window_event(HOST_TEST_FOCUS_GAINED));
    EXPECT_QUEUE("Num and Caps Lock", gained(0x60));
    host_test_set_mods(HOST_TEST_KMOD_SCROLL);
    ASSERT_TRUE(host_test_window_event(HOST_TEST_FOCUS_GAINED));
    EXPECT_QUEUE("Scroll Lock", gained(0x10));
    host_test_set_mods(HOST_TEST_KMOD_LSHIFT | HOST_TEST_KMOD_LCTRL);
    ASSERT_TRUE(host_test_window_event(HOST_TEST_FOCUS_GAINED));
    EXPECT_QUEUE("Shift and Ctrl, no lock", gained(0x00));

    // An SDL key before the gain and one after keep their places around it.
    host_test_set_mods(HOST_TEST_KMOD_CAPS);
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_A, true, false, 0));
    ASSERT_TRUE(host_test_window_event(HOST_TEST_FOCUS_GAINED));
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_A, false, false, 0));
    EXPECT_QUEUE("A, gain, A", key(0x1E, false, true), gained(0x40), key(0x1E, false, false));

    // Two gains before one drain: two events.
    ASSERT_TRUE(host_test_window_event(HOST_TEST_FOCUS_GAINED));
    ASSERT_TRUE(host_test_window_event(HOST_TEST_FOCUS_GAINED));
    EXPECT_QUEUE("two gains", gained(0x40), gained(0x40));
    host_test_set_mods(old);
    EXPECT_EQ((int)host_test_set_mods(old), (int)old);
    host_shutdown();
}

// ------------------------------------------------------------------------- virtual time, last

UTEST(input, virtual)
{
    ASSERT_TRUE(start());
    static const HostDateTime clock = {1993, 6, 1, 8, 0, 0, 0};
    host_use_virtual_time(&clock, NULL, NULL);
    EXPECT_EQ((int)host_lock_flags(), 0x20);
    EXPECT_FALSE(host_mouse_present());

    // SDL's key, mouse and focus events are dropped (a replay reads no live lock: CP_38 D-16);
    // pushed events are queued, a focus gain with its locks as given.
    HostTestWindow w = window();
    ASSERT_GT(w.picture.w, 0);
    ASSERT_TRUE(host_test_key(HOST_TEST_SC_A, true, false, 0));
    ASSERT_TRUE(host_test_mouse_move(centre_x(&w, 10), centre_y(&w, 10)));
    ASSERT_TRUE(host_test_mouse_button(HOST_TEST_BUTTON_LEFT, true, 10, 10));
    ASSERT_TRUE(host_test_window_event(HOST_TEST_FOCUS_GAINED));
    EXPECT_EMPTY("SDL's events");
    HostInput a = key(0x1E, false, true);
    ASSERT_TRUE(host_push_input(&a));
    ASSERT_TRUE(host_test_window_event(HOST_TEST_FOCUS_LOST));
    HostInput g = gained(0x40);
    ASSERT_TRUE(host_push_input(&g));
    EXPECT_QUEUE("pushed key, focus lost, pushed gain", key(0x1E, false, true), gained(0x40));

    // The window's close request is still handled.
    quit_calls = 0;
    host_set_quit_handler(on_quit);
    ASSERT_TRUE(host_test_window_event(HOST_TEST_CLOSE));
    EXPECT_QUEUE("close", move(319, 0));
    EXPECT_EQ(quit_calls, 1);
    host_set_quit_handler(NULL);
    host_shutdown();
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
