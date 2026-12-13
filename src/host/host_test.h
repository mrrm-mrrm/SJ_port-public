// [DR-1.0.1 #35] Test support of module host (TA-1.0.1.1 §4.1 Test support; coding plan CP_35
// D-12): a public header of host for the unit tests and the probe only; game code never includes
// it. It names the pure rules host applies itself, hooks that drive host as Windows would (through
// SDL_PushEvent, the pump's own path, and SDL's window calls) and read-backs of the window. Tests
// include no SDL header (TA-1.0.1 §3), so SDL's values they need are named here and checked
// against SDL in host_test.c. sjport calls none of the hooks, so it links none of host_test.c.
#ifndef SJ_HOST_HOST_TEST_H
#define SJ_HOST_HOST_TEST_H

#include "host/host.h"

// SDL's modifier bits (SDL_Keymod), mouse buttons and the scan codes (SDL_Scancode) the tests and
// the probe use.
enum {
    HOST_TEST_KMOD_NONE = 0x0000,
    HOST_TEST_KMOD_LSHIFT = 0x0001,
    HOST_TEST_KMOD_RSHIFT = 0x0002,
    HOST_TEST_KMOD_LCTRL = 0x0040,
    HOST_TEST_KMOD_RCTRL = 0x0080,
    HOST_TEST_KMOD_LALT = 0x0100,
    HOST_TEST_KMOD_RALT = 0x0200,
    HOST_TEST_KMOD_NUM = 0x1000,
    HOST_TEST_KMOD_CAPS = 0x2000,
    HOST_TEST_KMOD_SCROLL = 0x8000,
};

enum {
    HOST_TEST_BUTTON_LEFT = 1,
    HOST_TEST_BUTTON_MIDDLE = 2,
    HOST_TEST_BUTTON_RIGHT = 3,
    HOST_TEST_BUTTON_X1 = 4,
};

enum {
    HOST_TEST_SC_A = 4,
    HOST_TEST_SC_RETURN = 40,
    HOST_TEST_SC_SPACE = 44,
    HOST_TEST_SC_F13 = 104,
    HOST_TEST_SC_PRINTSCREEN = 70,
    HOST_TEST_SC_PAUSE = 72,
    HOST_TEST_SC_UP = 82,
    HOST_TEST_SC_KP_ENTER = 88,
    HOST_TEST_SC_KP_8 = 96,
    HOST_TEST_SC_LCTRL = 224,
    HOST_TEST_SC_LSHIFT = 225,
    HOST_TEST_SC_LALT = 226,
    HOST_TEST_SC_LGUI = 227,
    HOST_TEST_SC_RCTRL = 228,
    HOST_TEST_SC_RALT = 230,
};

// ---------------------------------------------------------------------------------- pure rules

// Port time's step for a raw delta: the delta, or 10,000,000 ns when it exceeds 250,000,000 ns.
uint64_t host_time_step_ns(uint64_t raw_delta);

// The set-1 make code and E0 flag of an SDL_Scancode; false for a key host does not queue.
bool host_scancode_set1(int sdl_scancode, uint8_t *scan, bool *extended);

// An output pixel position mapped into the picture of an out_w x out_h output and clamped:
// x = floor((px - rect.x) * 320 / rect.w) in 0-319, y likewise in 0-199 (NaN and an empty
// rectangle give 0).
void host_picture_point(int out_w, int out_h, double px, double py, int16_t *x, int16_t *y);

// ------------------------------------------------------------------------------------- hooks

// Each pushes one SDL event as the video driver would (false when SDL refuses it); host_next_input
// or host_sleep_until_ns then processes it. SDL's own keyboard and mouse state stay untouched, so
// a key event carries its modifiers. Positions are output pixels.
bool host_test_key(int sdl_scancode, bool down, bool repeat, uint16_t mod);
bool host_test_mouse_move(double px, double py);
bool host_test_mouse_button(int button, bool down, double px, double py);

// [DR-1.0.1 #38] HOST_TEST_FOCUS_GAINED (coding plan CP_38 D-14): SDL_EVENT_WINDOW_FOCUS_GAINED
// alone; SDL's lock state stays as host_test_set_mods left it.
typedef enum HostTestWindowEvent {
    HOST_TEST_FOCUS_LOST,
    HOST_TEST_CLOSE,        /* SDL_EVENT_WINDOW_CLOSE_REQUESTED: the close button, Alt+F4 */
    HOST_TEST_QUIT,         /* SDL_EVENT_QUIT */
    HOST_TEST_FOCUS_GAINED, /* SDL_EVENT_WINDOW_FOCUS_GAINED */
} HostTestWindowEvent;
bool host_test_window_event(HostTestWindowEvent event);

// Sets SDL's modifier state (SDL_SetModState) and returns the previous one.
uint16_t host_test_set_mods(uint16_t mod);

// SDL's window calls; false when the driver refuses (the dummy driver cannot maximize).
bool host_test_resize(int w, int h);
bool host_test_maximize(void);
bool host_test_restore(void);
// [DR-1.0.1 #43] SDL_MinimizeWindow (coding plan CP_43 D-5); the dummy driver refuses it too.
bool host_test_minimize(void);

// [DR-1.0.1 #369] With allow true, host_audio_open's rule 3 (a headless host gives false) no
// longer applies, for the tests of the device itself (TA-1.0.1.12 §4.3; coding plan CP_369 D-2).
// It holds for the process until the next call: host_init and host_shutdown leave it as it is. It
// starts false.
void host_test_allow_audio(bool allow);

// --------------------------------------------------------------------------------- read-backs

typedef struct HostTestWindow {
    char driver[32]; /* the video driver */
    char title[64];
    int w, h; /* the client area in window units */
    int pixel_w, pixel_h;
    int x, y; /* the client area's position */
    int border_top, border_left, border_bottom, border_right;
    HostRect usable;  /* the primary display's usable bounds */
    HostRect display; /* the bounds of the window's display */
    int out_w, out_h; /* the renderer's output in pixels */
    HostRect picture; /* host_picture_rect(out_w, out_h) */
    bool shown, fullscreen, maximized, minimized, input_focus, mouse_focus, cursor_visible;
} HostTestWindow;

// The window's state; false while host is not up.
bool host_test_window(HostTestWindow *out);

// Draws the picture, reads the output back before presenting, then presents: out_w x out_h RGB24
// pixels, rows top down (free with host_free), also saved as a PNG when png_path is not NULL.
// NULL when nothing is drawn (host down, minimized) or SDL fails.
void *host_test_read_output(int *w, int *h, const char *png_path);

// [DR-1.0.1 #43] The host a run measures on (coding plan CP_43 D-4).
typedef struct HostTestEnv {
    char driver[32];          /* the video driver */
    char renderer[32];        /* SDL_GetRendererName */
    char display[64];         /* the name of the window's display */
    int display_w, display_h; /* the current mode of the window's display */
    double refresh;           /* its refresh rate in Hz; 0 when SDL gives none (the dummy driver) */
    int cores;                /* SDL_GetNumLogicalCPUCores */
} HostTestEnv;

// [DR-1.0.1 #43] The environment; out is zeroed first, and false while host is not up.
bool host_test_env(HostTestEnv *out);

#endif
