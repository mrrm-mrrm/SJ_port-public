// [DR-1.0.1 #35] [DR-1.0.1 #38] host's events: the pump, the 256-event input queue, the set-1 key
// table, the mouse's picture mapping and Windows' pointer, focus loss and gain, Alt+Enter and the
// close request (TA-1.0.1.1 §4.1 Input events, Window keys, AD-4, AD-5; GD:RL-12, GD:RL-13; coding
// plans CP_35 D-6 to D-11, CP_38 D-14). #34's pump, fullscreen toggle and quit handler moved here
// from host.c. Port-only code: engine/input runs the original's keyboard path over these codes
// (T-2.2).
#include "host/host.h"
#include "host/host_test.h"
#include "host_internal.h"

enum { HOST_QUEUE_SIZE = 256, HOST_PICTURE_W = 320, HOST_PICTURE_H = 200 };

// The queue: a ring of 256 events, oldest at host_queue_head.
static HostInput host_queue[HOST_QUEUE_SIZE];
static int host_queue_head;
static int host_queue_count;

// D-7's tracking, kept by the one append path: keys reported down (made and not broken; bit
// scan | E0 * 80h), buttons down (0 left, 1 right), the move point (the last queued move or warp
// target) and the pointer point (the pointer's last known picture point).
static uint8_t host_keys_down[256 / 8];
static bool host_buttons_down[2];
static bool host_move_known;
static int16_t host_move_x, host_move_y;
static int16_t host_pointer_x, host_pointer_y;

// D-8: the Enter (0 RETURN, 1 KP_ENTER) whose make toggled fullscreen; its repeats and break are
// dropped.
static bool host_enter_swallowed[2];

static void (*host_quit_handler)(void);

// ------------------------------------------------------------------------------- the key table

typedef struct HostSet1 {
    uint8_t scan;     /* 0: not queued */
    uint8_t extended; /* the key sends E0 first */
} HostSet1;

// D-6: the inverse of SDL 3.4.18's windows_scancode_table (src/events/scancodes_windows.h) over
// the IBM enhanced keyboard's 103 keys: set-1 codes 01h-53h, 56h-58h, and with E0 the grey keys,
// keypad Enter and /, the right Ctrl and Alt, the Windows and application keys. Where SDL maps two
// codes to one scancode (NUMLOCKCLEAR, RSHIFT), the code without E0. Pause and Print Screen (TA),
// SysReq, F13-F24, the international, language, media and application-control keys, keypad = and
// comma, and NONUSHASH (Windows reports that key as 2Bh) are not queued.
static const HostSet1 host_set1[SDL_SCANCODE_RGUI + 1] = {
    [SDL_SCANCODE_ESCAPE] = {0x01, 0},
    [SDL_SCANCODE_1] = {0x02, 0},
    [SDL_SCANCODE_2] = {0x03, 0},
    [SDL_SCANCODE_3] = {0x04, 0},
    [SDL_SCANCODE_4] = {0x05, 0},
    [SDL_SCANCODE_5] = {0x06, 0},
    [SDL_SCANCODE_6] = {0x07, 0},
    [SDL_SCANCODE_7] = {0x08, 0},
    [SDL_SCANCODE_8] = {0x09, 0},
    [SDL_SCANCODE_9] = {0x0A, 0},
    [SDL_SCANCODE_0] = {0x0B, 0},
    [SDL_SCANCODE_MINUS] = {0x0C, 0},
    [SDL_SCANCODE_EQUALS] = {0x0D, 0},
    [SDL_SCANCODE_BACKSPACE] = {0x0E, 0},
    [SDL_SCANCODE_TAB] = {0x0F, 0},
    [SDL_SCANCODE_Q] = {0x10, 0},
    [SDL_SCANCODE_W] = {0x11, 0},
    [SDL_SCANCODE_E] = {0x12, 0},
    [SDL_SCANCODE_R] = {0x13, 0},
    [SDL_SCANCODE_T] = {0x14, 0},
    [SDL_SCANCODE_Y] = {0x15, 0},
    [SDL_SCANCODE_U] = {0x16, 0},
    [SDL_SCANCODE_I] = {0x17, 0},
    [SDL_SCANCODE_O] = {0x18, 0},
    [SDL_SCANCODE_P] = {0x19, 0},
    [SDL_SCANCODE_LEFTBRACKET] = {0x1A, 0},
    [SDL_SCANCODE_RIGHTBRACKET] = {0x1B, 0},
    [SDL_SCANCODE_RETURN] = {0x1C, 0},
    [SDL_SCANCODE_LCTRL] = {0x1D, 0},
    [SDL_SCANCODE_A] = {0x1E, 0},
    [SDL_SCANCODE_S] = {0x1F, 0},
    [SDL_SCANCODE_D] = {0x20, 0},
    [SDL_SCANCODE_F] = {0x21, 0},
    [SDL_SCANCODE_G] = {0x22, 0},
    [SDL_SCANCODE_H] = {0x23, 0},
    [SDL_SCANCODE_J] = {0x24, 0},
    [SDL_SCANCODE_K] = {0x25, 0},
    [SDL_SCANCODE_L] = {0x26, 0},
    [SDL_SCANCODE_SEMICOLON] = {0x27, 0},
    [SDL_SCANCODE_APOSTROPHE] = {0x28, 0},
    [SDL_SCANCODE_GRAVE] = {0x29, 0},
    [SDL_SCANCODE_LSHIFT] = {0x2A, 0},
    [SDL_SCANCODE_BACKSLASH] = {0x2B, 0},
    [SDL_SCANCODE_Z] = {0x2C, 0},
    [SDL_SCANCODE_X] = {0x2D, 0},
    [SDL_SCANCODE_C] = {0x2E, 0},
    [SDL_SCANCODE_V] = {0x2F, 0},
    [SDL_SCANCODE_B] = {0x30, 0},
    [SDL_SCANCODE_N] = {0x31, 0},
    [SDL_SCANCODE_M] = {0x32, 0},
    [SDL_SCANCODE_COMMA] = {0x33, 0},
    [SDL_SCANCODE_PERIOD] = {0x34, 0},
    [SDL_SCANCODE_SLASH] = {0x35, 0},
    [SDL_SCANCODE_RSHIFT] = {0x36, 0},
    [SDL_SCANCODE_KP_MULTIPLY] = {0x37, 0},
    [SDL_SCANCODE_LALT] = {0x38, 0},
    [SDL_SCANCODE_SPACE] = {0x39, 0},
    [SDL_SCANCODE_CAPSLOCK] = {0x3A, 0},
    [SDL_SCANCODE_F1] = {0x3B, 0},
    [SDL_SCANCODE_F2] = {0x3C, 0},
    [SDL_SCANCODE_F3] = {0x3D, 0},
    [SDL_SCANCODE_F4] = {0x3E, 0},
    [SDL_SCANCODE_F5] = {0x3F, 0},
    [SDL_SCANCODE_F6] = {0x40, 0},
    [SDL_SCANCODE_F7] = {0x41, 0},
    [SDL_SCANCODE_F8] = {0x42, 0},
    [SDL_SCANCODE_F9] = {0x43, 0},
    [SDL_SCANCODE_F10] = {0x44, 0},
    [SDL_SCANCODE_NUMLOCKCLEAR] = {0x45, 0},
    [SDL_SCANCODE_SCROLLLOCK] = {0x46, 0},
    [SDL_SCANCODE_KP_7] = {0x47, 0},
    [SDL_SCANCODE_KP_8] = {0x48, 0},
    [SDL_SCANCODE_KP_9] = {0x49, 0},
    [SDL_SCANCODE_KP_MINUS] = {0x4A, 0},
    [SDL_SCANCODE_KP_4] = {0x4B, 0},
    [SDL_SCANCODE_KP_5] = {0x4C, 0},
    [SDL_SCANCODE_KP_6] = {0x4D, 0},
    [SDL_SCANCODE_KP_PLUS] = {0x4E, 0},
    [SDL_SCANCODE_KP_1] = {0x4F, 0},
    [SDL_SCANCODE_KP_2] = {0x50, 0},
    [SDL_SCANCODE_KP_3] = {0x51, 0},
    [SDL_SCANCODE_KP_0] = {0x52, 0},
    [SDL_SCANCODE_KP_PERIOD] = {0x53, 0},
    [SDL_SCANCODE_NONUSBACKSLASH] = {0x56, 0},
    [SDL_SCANCODE_F11] = {0x57, 0},
    [SDL_SCANCODE_F12] = {0x58, 0},
    [SDL_SCANCODE_KP_ENTER] = {0x1C, 1},
    [SDL_SCANCODE_RCTRL] = {0x1D, 1},
    [SDL_SCANCODE_KP_DIVIDE] = {0x35, 1},
    [SDL_SCANCODE_RALT] = {0x38, 1},
    [SDL_SCANCODE_HOME] = {0x47, 1},
    [SDL_SCANCODE_UP] = {0x48, 1},
    [SDL_SCANCODE_PAGEUP] = {0x49, 1},
    [SDL_SCANCODE_LEFT] = {0x4B, 1},
    [SDL_SCANCODE_RIGHT] = {0x4D, 1},
    [SDL_SCANCODE_END] = {0x4F, 1},
    [SDL_SCANCODE_DOWN] = {0x50, 1},
    [SDL_SCANCODE_PAGEDOWN] = {0x51, 1},
    [SDL_SCANCODE_INSERT] = {0x52, 1},
    [SDL_SCANCODE_DELETE] = {0x53, 1},
    [SDL_SCANCODE_LGUI] = {0x5B, 1},
    [SDL_SCANCODE_RGUI] = {0x5C, 1},
    [SDL_SCANCODE_APPLICATION] = {0x5D, 1},
};

bool host_scancode_set1(int sdl_scancode, uint8_t *scan, bool *extended)
{
    if (sdl_scancode < 0 || sdl_scancode > SDL_SCANCODE_RGUI || host_set1[sdl_scancode].scan == 0) {
        return false;
    }
    if (scan != NULL) {
        *scan = host_set1[sdl_scancode].scan;
    }
    if (extended != NULL) {
        *extended = host_set1[sdl_scancode].extended != 0;
    }
    return true;
}

// ----------------------------------------------------------------------------------- the queue

void host_events_reset(void)
{
    host_queue_head = 0;
    host_queue_count = 0;
    SDL_zeroa(host_keys_down);
    host_buttons_down[0] = host_buttons_down[1] = false;
    host_move_known = false;
    host_move_x = host_move_y = 0;
    host_pointer_x = host_pointer_y = 0;
    host_enter_swallowed[0] = host_enter_swallowed[1] = false;
}

// D-7: the one append path, shared with host_push_input. A 257th event is refused and changes no
// tracking.
static bool host_append(const HostInput *in)
{
    if (host_queue_count >= HOST_QUEUE_SIZE) {
        return false;
    }
    host_queue[(host_queue_head + host_queue_count) % HOST_QUEUE_SIZE] = *in;
    host_queue_count++;
    switch (in->kind) {
    case HOST_KEY:
        if (in->scan < 0x80) {
            unsigned index = in->scan | (in->extended ? 0x80u : 0u);
            uint8_t bit = (uint8_t)(1u << (index % 8));
            if (in->down) {
                host_keys_down[index / 8] |= bit;
            } else {
                host_keys_down[index / 8] &= (uint8_t)~bit;
            }
        }
        break;
    case HOST_MOUSE_MOVE:
        host_move_known = true;
        host_move_x = host_pointer_x = in->x;
        host_move_y = host_pointer_y = in->y;
        break;
    case HOST_MOUSE_BUTTON:
        if (in->button < 2) {
            host_buttons_down[in->button] = in->down;
        }
        host_pointer_x = in->x;
        host_pointer_y = in->y;
        break;
    default:
        break;
    }
    return true;
}

bool host_push_input(const HostInput *in) { return in != NULL && host_append(in); }

bool host_next_input(HostInput *out)
{
    // D-7: a pump on every call while host is up, in virtual time too.
    if (host_is_up()) {
        host_pump();
    }
    if (out == NULL || host_queue_count == 0) {
        return false;
    }
    *out = host_queue[host_queue_head];
    host_queue_head = (host_queue_head + 1) % HOST_QUEUE_SIZE;
    host_queue_count--;
    return true;
}

// --------------------------------------------------------------------------------------- keys

// Window keys (GD:RL-12, GD:FL-6): full screen at the desktop's resolution (no fullscreen mode is
// set) and back.
void host_toggle_fullscreen(void)
{
    if (host_sdl_window == NULL) {
        return;
    }
    bool full = (SDL_GetWindowFlags(host_sdl_window) & SDL_WINDOW_FULLSCREEN) != 0;
    if (!SDL_SetWindowFullscreen(host_sdl_window, !full)) {
        host_log("host: SDL_SetWindowFullscreen failed: %s", SDL_GetError());
    }
}

static void host_on_key(const SDL_KeyboardEvent *key)
{
    // D-8: Alt+Enter, either Alt and either Enter. Alt itself is queued; an Enter already down
    // when Alt is pressed stays an ordinary key.
    int enter = key->scancode == SDL_SCANCODE_RETURN     ? 0
                : key->scancode == SDL_SCANCODE_KP_ENTER ? 1
                                                         : -1;
    if (enter >= 0) {
        if (key->down && !key->repeat && (key->mod & SDL_KMOD_ALT) != 0) {
            host_toggle_fullscreen();
            host_enter_swallowed[enter] = true;
            return;
        }
        if (host_enter_swallowed[enter]) {
            if (!key->down) {
                host_enter_swallowed[enter] = false;
            }
            return;
        }
    }
    uint8_t scan = 0;
    bool extended = false;
    if (!host_scancode_set1((int)key->scancode, &scan, &extended)) {
        return;
    }
    // [DR-1.0.1 #38] locks 0: not a focus gain.
    // Repeats are makes.
    HostInput in = {HOST_KEY, scan, extended, key->down, 0, 0, 0, 0};
    host_append(&in);
}

// D-9: a break for each key still reported down, in ascending index (keys without E0 first),
// then a release of left, then right, at the pointer point. SDL's own key-ups came first.
static void host_release_all(void)
{
    for (unsigned index = 0; index < 256; index++) {
        if ((host_keys_down[index / 8] & (1u << (index % 8))) != 0) {
            // [DR-1.0.1 #38] locks 0: not a focus gain.
            HostInput in = {
                HOST_KEY, (uint8_t)(index & 0x7Fu), (index & 0x80u) != 0, false, 0, 0, 0, 0};
            host_append(&in);
        }
    }
    for (uint8_t button = 0; button < 2; button++) {
        if (host_buttons_down[button]) {
            // [DR-1.0.1 #38] locks 0: not a focus gain.
            HostInput in = {HOST_MOUSE_BUTTON, 0, false, false, button, host_pointer_x,
                            host_pointer_y,    0};
            host_append(&in);
        }
    }
    host_enter_swallowed[0] = host_enter_swallowed[1] = false;
}

// [DR-1.0.1 #38] CP_38 D-14: a focus gain with host_lock_flags() as it is now (outside virtual
// time: Scroll, Num and Caps Lock as SDL holds them). No tracking changes.
static void host_append_focus_gained(void)
{
    HostInput in = {HOST_FOCUS_GAINED, 0, false, false, 0, 0, 0, host_lock_flags()};
    host_append(&in);
}

// -------------------------------------------------------------------------------------- mouse

void host_picture_point(int out_w, int out_h, double px, double py, int16_t *x, int16_t *y)
{
    HostRect rect = host_picture_rect(out_w, out_h);
    double fx = 0.0;
    double fy = 0.0;
    if (rect.w > 0 && rect.h > 0) {
        fx = (px - rect.x) * HOST_PICTURE_W / rect.w;
        fy = (py - rect.y) * HOST_PICTURE_H / rect.h;
    }
    // Clamped before the cast; !(v >= 0) also catches NaN. For v >= 0 the cast is the floor.
    if (!(fx >= 0.0)) {
        fx = 0.0;
    } else if (fx > HOST_PICTURE_W - 1) {
        fx = HOST_PICTURE_W - 1;
    }
    if (!(fy >= 0.0)) {
        fy = 0.0;
    } else if (fy > HOST_PICTURE_H - 1) {
        fy = HOST_PICTURE_H - 1;
    }
    if (x != NULL) {
        *x = (int16_t)fx;
    }
    if (y != NULL) {
        *y = (int16_t)fy;
    }
}

// A point in window coordinates as output pixels (host sets no logical presentation, viewport or
// scale) and as a picture point; also the picture rectangle. False without a renderer.
static bool host_window_point(float wx, float wy, double *px, double *py, int16_t *x, int16_t *y,
                              HostRect *rect)
{
    if (host_sdl_renderer == NULL) {
        return false;
    }
    float rx = 0.0f;
    float ry = 0.0f;
    int out_w = 0;
    int out_h = 0;
    if (!SDL_RenderCoordinatesFromWindow(host_sdl_renderer, wx, wy, &rx, &ry) ||
        !SDL_GetCurrentRenderOutputSize(host_sdl_renderer, &out_w, &out_h)) {
        return false;
    }
    *px = rx;
    *py = ry;
    *rect = host_picture_rect(out_w, out_h);
    host_picture_point(out_w, out_h, rx, ry, x, y);
    return true;
}

// D-10: Windows' pointer hidden over the picture rectangle, shown elsewhere; SDL is called only
// on a change.
static void host_set_cursor_visible(bool visible)
{
    if (SDL_CursorVisible() == visible) {
        return;
    }
    if (visible) {
        SDL_ShowCursor();
    } else {
        SDL_HideCursor();
    }
}

static void host_cursor_at(double px, double py, const HostRect *rect)
{
    bool inside =
        px >= rect->x && px < rect->x + rect->w && py >= rect->y && py < rect->y + rect->h;
    host_set_cursor_visible(!inside);
}

// After a size or fullscreen change: the pointer's own position, while the window has the mouse.
static void host_cursor_from_state(void)
{
    if (host_sdl_window == NULL || SDL_GetMouseFocus() != host_sdl_window) {
        return;
    }
    float wx = 0.0f;
    float wy = 0.0f;
    SDL_GetMouseState(&wx, &wy);
    double px;
    double py;
    int16_t x;
    int16_t y;
    HostRect rect;
    if (host_window_point(wx, wy, &px, &py, &x, &y, &rect)) {
        host_cursor_at(px, py, &rect);
    }
}

// D-10: a motion is queued only when its picture point differs from the move point, so a warp's
// own motion, which maps back to its target, adds nothing.
static void host_on_motion(float wx, float wy)
{
    double px;
    double py;
    int16_t x;
    int16_t y;
    HostRect rect;
    if (!host_window_point(wx, wy, &px, &py, &x, &y, &rect)) {
        return;
    }
    host_cursor_at(px, py, &rect);
    host_pointer_x = x;
    host_pointer_y = y;
    if (host_move_known && x == host_move_x && y == host_move_y) {
        return;
    }
    // [DR-1.0.1 #38] locks 0: not a focus gain.
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    host_append(&in);
}

// Left and right (SDL buttons 1 and 3) with their point; middle and X buttons are not queued
// (TA-1.0.1.1 AD-18).
static void host_on_button(const SDL_MouseButtonEvent *button)
{
    uint8_t which;
    if (button->button == SDL_BUTTON_LEFT) {
        which = 0;
    } else if (button->button == SDL_BUTTON_RIGHT) {
        which = 1;
    } else {
        return;
    }
    double px;
    double py;
    int16_t x;
    int16_t y;
    HostRect rect;
    if (!host_window_point(button->x, button->y, &px, &py, &x, &y, &rect)) {
        return;
    }
    // [DR-1.0.1 #38] locks 0: not a focus gain.
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, button->down, which, x, y, 0};
    host_append(&in);
}

void host_warp_mouse(int16_t x, int16_t y)
{
    if (host_time_is_virtual()) {
        return;
    }
    x = x < 0 ? 0 : x > HOST_PICTURE_W - 1 ? (int16_t)(HOST_PICTURE_W - 1) : x;
    y = y < 0 ? 0 : y > HOST_PICTURE_H - 1 ? (int16_t)(HOST_PICTURE_H - 1) : y;
    host_move_known = true;
    host_move_x = host_pointer_x = x;
    host_move_y = host_pointer_y = y;
    if (host_sdl_window == NULL || host_sdl_renderer == NULL ||
        (SDL_GetWindowFlags(host_sdl_window) & SDL_WINDOW_INPUT_FOCUS) == 0) {
        return;
    }
    int out_w = 0;
    int out_h = 0;
    if (!SDL_GetCurrentRenderOutputSize(host_sdl_renderer, &out_w, &out_h)) {
        return;
    }
    HostRect rect = host_picture_rect(out_w, out_h);
    if (rect.w <= 0 || rect.h <= 0) {
        return;
    }
    // The pixel's centre in output pixels, then in window coordinates.
    double px = rect.x + (x + 0.5) * rect.w / HOST_PICTURE_W;
    double py = rect.y + (y + 0.5) * rect.h / HOST_PICTURE_H;
    float wx = 0.0f;
    float wy = 0.0f;
    if (SDL_RenderCoordinatesToWindow(host_sdl_renderer, (float)px, (float)py, &wx, &wy)) {
        SDL_WarpMouseInWindow(host_sdl_window, wx, wy);
    }
}

// ------------------------------------------------------------------------- locks and presence

uint8_t host_lock_flags(void)
{
    // D-11: Num Lock alone in virtual time, as the original's runs show.
    if (host_time_is_virtual()) {
        return 0x20;
    }
    SDL_Keymod mod = SDL_GetModState();
    uint8_t flags = 0;
    if ((mod & SDL_KMOD_SCROLL) != 0) {
        flags |= 0x10;
    }
    if ((mod & SDL_KMOD_NUM) != 0) {
        flags |= 0x20;
    }
    if ((mod & SDL_KMOD_CAPS) != 0) {
        flags |= 0x40;
    }
    return flags;
}

// The original's mouse driver is always there (SJ_decomp docs/platform/input.md, SDL replacement
// idea); a replay has none.
bool host_mouse_present(void) { return !host_time_is_virtual(); }

// ------------------------------------------------------------------------------------ the pump

void host_set_quit_handler(void (*handler)(void)) { host_quit_handler = handler; }

void host_pump(void)
{
    // D-11: in virtual time the queue holds only pushed events; window events and the close
    // request are still handled.
    bool real = !host_time_is_virtual();
    bool represent = false;
    bool resized = false;
    bool close = false;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        // A size or state change presents again (SDL_EVENT_WINDOW_EXPOSED already did, in host.c's
        // event watch) and may move the picture under the pointer.
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_MAXIMIZED:
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
            represent = true;
            resized = true;
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (real) {
                host_on_key(&event.key);
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (real) {
                host_on_motion(event.motion.x, event.motion.y);
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (real) {
                host_on_button(&event.button);
            }
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (real) {
                host_release_all();
            }
            break;
        // [DR-1.0.1 #38] CP_38 D-14: one event per gain, in its place among the keys, with the
        // lock flags read now: SDL's Windows driver re-read Caps, Num and Scroll Lock from
        // GetKeyState in the message that sent the gain, so they are the lights' state at the
        // gain. Not in virtual time (a replay reads no live lock). The 256-event limit applies.
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            if (real) {
                host_append_focus_gained();
            }
            break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
            if (real) {
                host_set_cursor_visible(true);
            }
            break;
        // The close button and Alt+F4 (SDL_EVENT_WINDOW_CLOSE_REQUESTED), SDL_EVENT_QUIT.
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        case SDL_EVENT_QUIT:
            close = true;
            break;
        default:
            break;
        }
    }
    if (represent) {
        host_picture_refresh();
    }
    if (resized && real) {
        host_cursor_from_state();
    }
    // Once per batch, after host's own processing: host's state is consistent here, since the
    // handler may not return (T-2.6's proc_quit).
    if (close && host_quit_handler != NULL) {
        host_quit_handler();
    }
}
