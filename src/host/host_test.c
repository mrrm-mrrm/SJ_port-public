// [DR-1.0.1 #35] host's test support (host/host_test.h; TA-1.0.1.1 §4.1 Test support; coding plan
// CP_35 D-12): hooks that push SDL's events and call SDL's window functions as Windows would, and
// read-backs of the window. Its own object file: sjport calls none of it, so it links none of it.
// Port-only code.
#include "host/host.h"
#include "host/host_test.h"
#include "host_internal.h"

#include <string.h>

// The header's names for SDL's values, which tests cannot include.
_Static_assert(HOST_TEST_KMOD_NONE == SDL_KMOD_NONE, "SDL_KMOD_NONE");
_Static_assert(HOST_TEST_KMOD_LSHIFT == SDL_KMOD_LSHIFT, "SDL_KMOD_LSHIFT");
_Static_assert(HOST_TEST_KMOD_RSHIFT == SDL_KMOD_RSHIFT, "SDL_KMOD_RSHIFT");
_Static_assert(HOST_TEST_KMOD_LCTRL == SDL_KMOD_LCTRL, "SDL_KMOD_LCTRL");
_Static_assert(HOST_TEST_KMOD_RCTRL == SDL_KMOD_RCTRL, "SDL_KMOD_RCTRL");
_Static_assert(HOST_TEST_KMOD_LALT == SDL_KMOD_LALT, "SDL_KMOD_LALT");
_Static_assert(HOST_TEST_KMOD_RALT == SDL_KMOD_RALT, "SDL_KMOD_RALT");
_Static_assert(HOST_TEST_KMOD_NUM == SDL_KMOD_NUM, "SDL_KMOD_NUM");
_Static_assert(HOST_TEST_KMOD_CAPS == SDL_KMOD_CAPS, "SDL_KMOD_CAPS");
_Static_assert(HOST_TEST_KMOD_SCROLL == SDL_KMOD_SCROLL, "SDL_KMOD_SCROLL");
_Static_assert(HOST_TEST_BUTTON_LEFT == SDL_BUTTON_LEFT, "SDL_BUTTON_LEFT");
_Static_assert(HOST_TEST_BUTTON_MIDDLE == SDL_BUTTON_MIDDLE, "SDL_BUTTON_MIDDLE");
_Static_assert(HOST_TEST_BUTTON_RIGHT == SDL_BUTTON_RIGHT, "SDL_BUTTON_RIGHT");
_Static_assert(HOST_TEST_BUTTON_X1 == SDL_BUTTON_X1, "SDL_BUTTON_X1");
_Static_assert(HOST_TEST_SC_A == SDL_SCANCODE_A, "SDL_SCANCODE_A");
_Static_assert(HOST_TEST_SC_RETURN == SDL_SCANCODE_RETURN, "SDL_SCANCODE_RETURN");
_Static_assert(HOST_TEST_SC_SPACE == SDL_SCANCODE_SPACE, "SDL_SCANCODE_SPACE");
_Static_assert(HOST_TEST_SC_F13 == SDL_SCANCODE_F13, "SDL_SCANCODE_F13");
_Static_assert(HOST_TEST_SC_PRINTSCREEN == SDL_SCANCODE_PRINTSCREEN, "SDL_SCANCODE_PRINTSCREEN");
_Static_assert(HOST_TEST_SC_PAUSE == SDL_SCANCODE_PAUSE, "SDL_SCANCODE_PAUSE");
_Static_assert(HOST_TEST_SC_UP == SDL_SCANCODE_UP, "SDL_SCANCODE_UP");
_Static_assert(HOST_TEST_SC_KP_ENTER == SDL_SCANCODE_KP_ENTER, "SDL_SCANCODE_KP_ENTER");
_Static_assert(HOST_TEST_SC_KP_8 == SDL_SCANCODE_KP_8, "SDL_SCANCODE_KP_8");
_Static_assert(HOST_TEST_SC_LCTRL == SDL_SCANCODE_LCTRL, "SDL_SCANCODE_LCTRL");
_Static_assert(HOST_TEST_SC_LSHIFT == SDL_SCANCODE_LSHIFT, "SDL_SCANCODE_LSHIFT");
_Static_assert(HOST_TEST_SC_LALT == SDL_SCANCODE_LALT, "SDL_SCANCODE_LALT");
_Static_assert(HOST_TEST_SC_LGUI == SDL_SCANCODE_LGUI, "SDL_SCANCODE_LGUI");
_Static_assert(HOST_TEST_SC_RCTRL == SDL_SCANCODE_RCTRL, "SDL_SCANCODE_RCTRL");
_Static_assert(HOST_TEST_SC_RALT == SDL_SCANCODE_RALT, "SDL_SCANCODE_RALT");

// ------------------------------------------------------------------------------------- hooks

static SDL_WindowID host_test_window_id(void)
{
    return host_sdl_window != NULL ? SDL_GetWindowID(host_sdl_window) : 0;
}

static bool host_test_push(SDL_Event *event)
{
    if (!host_is_up()) {
        return false;
    }
    if (!SDL_PushEvent(event)) {
        host_log("host_test: SDL_PushEvent failed: %s", SDL_GetError());
        return false;
    }
    return true;
}

bool host_test_key(int sdl_scancode, bool down, bool repeat, uint16_t mod)
{
    SDL_Event event;
    SDL_zero(event);
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.windowID = host_test_window_id();
    event.key.scancode = (SDL_Scancode)sdl_scancode;
    event.key.key = SDL_GetKeyFromScancode((SDL_Scancode)sdl_scancode, (SDL_Keymod)mod, false);
    event.key.mod = (SDL_Keymod)mod;
    event.key.down = down;
    event.key.repeat = repeat;
    return host_test_push(&event);
}

// Output pixels as window coordinates, as the video driver reports them.
static bool host_test_to_window(double px, double py, float *wx, float *wy)
{
    return host_sdl_renderer != NULL &&
           SDL_RenderCoordinatesToWindow(host_sdl_renderer, (float)px, (float)py, wx, wy);
}

bool host_test_mouse_move(double px, double py)
{
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.windowID = host_test_window_id();
    if (!host_test_to_window(px, py, &event.motion.x, &event.motion.y)) {
        return false;
    }
    return host_test_push(&event);
}

bool host_test_mouse_button(int button, bool down, double px, double py)
{
    SDL_Event event;
    SDL_zero(event);
    event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.windowID = host_test_window_id();
    event.button.button = (Uint8)button;
    event.button.down = down;
    event.button.clicks = 1;
    if (!host_test_to_window(px, py, &event.button.x, &event.button.y)) {
        return false;
    }
    return host_test_push(&event);
}

bool host_test_window_event(HostTestWindowEvent which)
{
    SDL_Event event;
    SDL_zero(event);
    switch (which) {
    case HOST_TEST_FOCUS_LOST:
        event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
        break;
    case HOST_TEST_CLOSE:
        event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
        break;
    case HOST_TEST_QUIT:
        event.type = SDL_EVENT_QUIT;
        break;
    // [DR-1.0.1 #38] CP_38 D-14.
    case HOST_TEST_FOCUS_GAINED:
        event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        break;
    default:
        return false;
    }
    if (which != HOST_TEST_QUIT) {
        event.window.windowID = host_test_window_id();
    }
    return host_test_push(&event);
}

uint16_t host_test_set_mods(uint16_t mod)
{
    uint16_t old = (uint16_t)SDL_GetModState();
    SDL_SetModState((SDL_Keymod)mod);
    return old;
}

static bool host_test_result(bool ok, const char *what)
{
    if (!ok) {
        host_log("host_test: %s failed: %s", what, SDL_GetError());
    }
    return ok;
}

bool host_test_resize(int w, int h)
{
    return host_sdl_window != NULL &&
           host_test_result(SDL_SetWindowSize(host_sdl_window, w, h), "SDL_SetWindowSize");
}

bool host_test_maximize(void)
{
    return host_sdl_window != NULL &&
           host_test_result(SDL_MaximizeWindow(host_sdl_window), "SDL_MaximizeWindow");
}

bool host_test_restore(void)
{
    return host_sdl_window != NULL &&
           host_test_result(SDL_RestoreWindow(host_sdl_window), "SDL_RestoreWindow");
}

// [DR-1.0.1 #43] CP_43 D-5.
bool host_test_minimize(void)
{
    return host_sdl_window != NULL &&
           host_test_result(SDL_MinimizeWindow(host_sdl_window), "SDL_MinimizeWindow");
}

// [DR-1.0.1 #369] CP_369 D-2: the switch lives in host_audio.c, so sjport links none of this file.
void host_test_allow_audio(bool allow) { host_audio_allow_headless(allow); }

// -------------------------------------------------------------------------------- read-backs

static HostRect host_test_rect(const SDL_Rect *r)
{
    HostRect rect = {r->x, r->y, r->w, r->h};
    return rect;
}

static void host_test_copy(char *to, size_t size, const char *from)
{
    if (from == NULL) {
        from = "";
    }
    SDL_strlcpy(to, from, size);
}

bool host_test_window(HostTestWindow *out)
{
    if (out == NULL || !host_is_up() || host_sdl_window == NULL) {
        return false;
    }
    SDL_zerop(out);
    host_test_copy(out->driver, sizeof out->driver, SDL_GetCurrentVideoDriver());
    host_test_copy(out->title, sizeof out->title, SDL_GetWindowTitle(host_sdl_window));
    SDL_GetWindowSize(host_sdl_window, &out->w, &out->h);
    SDL_GetWindowSizeInPixels(host_sdl_window, &out->pixel_w, &out->pixel_h);
    SDL_GetWindowPosition(host_sdl_window, &out->x, &out->y);
    if (!SDL_GetWindowBordersSize(host_sdl_window, &out->border_top, &out->border_left,
                                  &out->border_bottom, &out->border_right)) {
        out->border_top = out->border_left = out->border_bottom = out->border_right = 0;
    }
    SDL_Rect r;
    SDL_DisplayID primary = SDL_GetPrimaryDisplay();
    if (primary != 0 && SDL_GetDisplayUsableBounds(primary, &r)) {
        out->usable = host_test_rect(&r);
    }
    SDL_DisplayID display = SDL_GetDisplayForWindow(host_sdl_window);
    if (display != 0 && SDL_GetDisplayBounds(display, &r)) {
        out->display = host_test_rect(&r);
    }
    if (host_sdl_renderer != NULL) {
        SDL_GetCurrentRenderOutputSize(host_sdl_renderer, &out->out_w, &out->out_h);
    }
    out->picture = host_picture_rect(out->out_w, out->out_h);
    SDL_WindowFlags flags = SDL_GetWindowFlags(host_sdl_window);
    out->shown = (flags & SDL_WINDOW_HIDDEN) == 0;
    out->fullscreen = (flags & SDL_WINDOW_FULLSCREEN) != 0;
    out->maximized = (flags & SDL_WINDOW_MAXIMIZED) != 0;
    out->minimized = (flags & SDL_WINDOW_MINIMIZED) != 0;
    out->input_focus = (flags & SDL_WINDOW_INPUT_FOCUS) != 0;
    out->mouse_focus = (flags & SDL_WINDOW_MOUSE_FOCUS) != 0;
    out->cursor_visible = SDL_CursorVisible();
    return true;
}

void *host_test_read_output(int *w, int *h, const char *png_path)
{
    if (!host_is_up()) {
        return NULL;
    }
    SDL_Surface *rgb = host_picture_read_back();
    if (rgb == NULL) {
        return NULL;
    }
    size_t row = (size_t)rgb->w * 3;
    uint8_t *pixels = SDL_malloc(row * (size_t)rgb->h);
    if (pixels != NULL) {
        // Rows without the surface's pitch padding. (The analyzer asks for Annex K's memcpy_s,
        // which is not portable C: TA-1.0.1 AD-24.)
        for (int y = 0; y < rgb->h; y++) {
            // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
            memcpy(pixels + row * (size_t)y, (const uint8_t *)rgb->pixels + (size_t)rgb->pitch * y,
                   row);
        }
        if (w != NULL) {
            *w = rgb->w;
        }
        if (h != NULL) {
            *h = rgb->h;
        }
        if (png_path != NULL && !SDL_SavePNG(rgb, png_path)) {
            host_log("host_test_read_output: SDL_SavePNG(%s) failed: %s", png_path, SDL_GetError());
        }
    }
    SDL_DestroySurface(rgb);
    return pixels;
}

// [DR-1.0.1 #43] CP_43 D-4: the refresh rate from the mode's exact ratio when SDL has one.
bool host_test_env(HostTestEnv *out)
{
    if (out == NULL) {
        return false;
    }
    SDL_zerop(out);
    if (!host_is_up() || host_sdl_window == NULL) {
        return false;
    }
    host_test_copy(out->driver, sizeof out->driver, SDL_GetCurrentVideoDriver());
    if (host_sdl_renderer != NULL) {
        host_test_copy(out->renderer, sizeof out->renderer, SDL_GetRendererName(host_sdl_renderer));
    }
    SDL_DisplayID display = SDL_GetDisplayForWindow(host_sdl_window);
    if (display != 0) {
        host_test_copy(out->display, sizeof out->display, SDL_GetDisplayName(display));
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(display);
        if (mode != NULL) {
            out->display_w = mode->w;
            out->display_h = mode->h;
            out->refresh =
                mode->refresh_rate_denominator > 0
                    ? (double)mode->refresh_rate_numerator / (double)mode->refresh_rate_denominator
                    : (double)mode->refresh_rate;
        }
    }
    out->cores = SDL_GetNumLogicalCPUCores();
    return true;
}
