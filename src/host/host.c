// [DR-1.0.1 #27] [DR-1.0.1 #34] [DR-1.0.1 #35] [DR-1.0.1 #60] [DR-1.0.1 #369] host's process,
// window, box and log (TA-1.0.1 §3, AD-3, AD-7; TA-1.0.1.1 §4.1 Process, Box and log, AD-8, AD-10;
// coding plans CP_34 S1, S3, CP_35 S4). The event pump lives in host_events.c, time in
// host_time.c. Video is the subsystem host_init starts; host_audio.c starts audio at the first
// host_audio_open that reaches the device (RL-14: a missing device must not stop the game;
// TA-1.0.1.12 §4.3, coding plan CP_369 S4). #60 adds the folder dialog beside the box (TA-1.0.1.2
// §4.3, §7; coding plan CP_60 D-1). Port-only code: no original function (SDL3's folder dialog).

// SDL's main rewriting stays out of app: the entry point is app's own main(), which runs
// host_run_main.
#define SDL_MAIN_HANDLED
#include "host/host.h"
#include "host_internal.h"

#include <stdarg.h>
#include <stdio.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

SDL_Window *host_sdl_window;
SDL_Renderer *host_sdl_renderer;

static bool host_up;
static bool host_watch_added;
static int (*host_main_fn)(int argc, char **argv);
// [DR-1.0.1 #369] host_init's argument when it last started SDL (CP_369 D-1).
static bool host_headless;

// [DR-1.0.1 #35] For host's other sources: the pump and the sleep (host_internal.h).
bool host_is_up(void) { return host_up; }

// [DR-1.0.1 #369] For host_audio.c's rule 3 (host_internal.h; CP_369 D-1).
bool host_is_headless(void) { return host_headless; }

// The window's frame: top, left, bottom and right border sizes in pixels.
typedef struct HostBorders {
    int top, left, bottom, right;
} HostBorders;

// ------------------------------------------------------------------------------------- process

static int SDLCALL host_main_trampoline(int argc, char *argv[]) { return host_main_fn(argc, argv); }

int host_run_main(int argc, char **argv, int (*main_fn)(int argc, char **argv))
{
    // A NULL argv makes SDL build UTF-8 arguments from GetCommandLineW (TA-1.0.1 AD-24); the C
    // runtime's argv is in the ANSI code page.
    (void)argc;
    (void)argv;
    host_main_fn = main_fn;
    return SDL_RunApp(0, NULL, host_main_trampoline, NULL);
}

// The primary display's usable bounds and the window's borders (0 where SDL cannot tell, as with
// the dummy driver). False when the usable bounds are unknown.
static bool host_window_frame(SDL_Rect *usable, HostBorders *borders)
{
    if (!SDL_GetWindowBordersSize(host_sdl_window, &borders->top, &borders->left, &borders->bottom,
                                  &borders->right)) {
        borders->top = borders->left = borders->bottom = borders->right = 0;
    }
    SDL_DisplayID display = SDL_GetPrimaryDisplay();
    if (display == 0 || !SDL_GetDisplayUsableBounds(display, usable)) {
        host_log("host: no usable display bounds: %s", SDL_GetError());
        return false;
    }
    return true;
}

// GD §7: the client area at k * 320 x k * 240 pixels, k the largest integer >= 1 for which the
// window with its borders fits the usable bounds (SDL3 is per-monitor-v2 DPI aware on Windows, so
// window units are pixels).
static void host_size_window(void)
{
    SDL_Rect usable = {0, 0, 0, 0};
    HostBorders b;
    int k = 1;
    if (host_window_frame(&usable, &b)) {
        int kw = (usable.w - b.left - b.right) / 320;
        int kh = (usable.h - b.top - b.bottom) / 240;
        k = SDL_min(kw, kh);
        if (k < 1) {
            k = 1;
        }
    }
    if (!SDL_SetWindowSize(host_sdl_window, k * 320, k * 240)) {
        host_log("host_init: SDL_SetWindowSize failed: %s", SDL_GetError());
    }
    SDL_SyncWindow(host_sdl_window);
    int pw = 0;
    int ph = 0;
    SDL_GetWindowSizeInPixels(host_sdl_window, &pw, &ph);
    host_log("host_init: usable bounds %d,%d %dx%d; borders top %d left %d bottom %d right %d; "
             "k %d; client %dx%d pixels",
             usable.x, usable.y, usable.w, usable.h, b.top, b.left, b.bottom, b.right, k, pw, ph);
}

// D-7: Windows' modal size loop sends SDL_EVENT_WINDOW_EXPOSED from inside it, redrawable from a
// watch, so the picture follows a drag instead of waiting for its end. It changes no state.
static bool SDLCALL host_event_watch(void *userdata, SDL_Event *event)
{
    (void)userdata;
    if (event->type == SDL_EVENT_WINDOW_EXPOSED) {
        host_picture_refresh();
    }
    return true;
}

// The video driver name is "dummy", in any letter case, as SDL matches driver names.
// (SDL_strcasecmp becomes POSIX strcasecmp under clang's analyzer, which Windows lacks.)
static bool host_is_dummy(const char *name)
{
    static const char dummy[] = "dummy";
    if (name == NULL) {
        return false;
    }
    for (size_t i = 0; i < sizeof dummy; i++) {
        char c = name[i];
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        if (c != dummy[i]) {
            return false;
        }
    }
    return true;
}

// Undoes whatever host_init made, in reverse order, and stops SDL.
static void host_teardown(void)
{
    if (host_watch_added) {
        SDL_RemoveEventWatch(host_event_watch, NULL);
        host_watch_added = false;
    }
    host_picture_destroy();
    if (host_sdl_renderer != NULL) {
        SDL_DestroyRenderer(host_sdl_renderer);
        host_sdl_renderer = NULL;
    }
    if (host_sdl_window != NULL) {
        SDL_DestroyWindow(host_sdl_window);
        host_sdl_window = NULL;
    }
    // [DR-1.0.1 #369] The stream is destroyed, closing the device, before SDL quits (TA-1.0.1.12
    // §4.3); nothing without one.
    host_audio_close();
    SDL_Quit();
    host_up = false;
}

bool host_init(bool headless)
{
    if (host_up) {
        return true;
    }
    // Tests call host_init without SDL_RunApp.
    SDL_SetMainReady();
    // Headless overrides the environment; otherwise the environment decides, so one process can
    // init both ways.
    if (headless) {
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
        SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    } else {
        SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
        SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
    }
    // [DR-1.0.1 #35] host_warp_mouse warps the hidden pointer; SDL must never turn repeated warps
    // into relative mouse mode (TA-1.0.1.1 AD-5).
    SDL_SetHint(SDL_HINT_MOUSE_EMULATE_WARP_WITH_RELATIVE, "0");
    host_headless = headless; // [DR-1.0.1 #369] CP_369 D-1
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        host_log("host_init: SDL_Init failed: %s", SDL_GetError());
        SDL_Quit();
        return false;
    }
    host_sdl_window =
        SDL_CreateWindow(HOST_TITLE, 320, 240,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    if (host_sdl_window == NULL) {
        host_log("host_init: SDL_CreateWindow failed: %s", SDL_GetError());
        host_teardown();
        return false;
    }
    host_size_window();

    // The dummy driver has no window a GPU renderer can use: SDL's software renderer draws into
    // its framebuffer.
    const char *driver = SDL_GetCurrentVideoDriver();
    host_sdl_renderer =
        SDL_CreateRenderer(host_sdl_window, host_is_dummy(driver) ? SDL_SOFTWARE_RENDERER : NULL);
    if (host_sdl_renderer == NULL) {
        host_log("host_init: SDL_CreateRenderer failed: %s", SDL_GetError());
        host_teardown();
        return false;
    }
    // AD-3: no vsync, so a present never blocks on the display's refresh.
    if (!SDL_SetRenderVSync(host_sdl_renderer, 0)) {
        host_log("host_init: SDL_SetRenderVSync failed: %s", SDL_GetError());
    }
    if (!host_picture_create(host_sdl_renderer)) {
        host_teardown();
        return false;
    }
    if (!SDL_AddEventWatch(host_event_watch, NULL)) {
        host_log("host_init: SDL_AddEventWatch failed: %s", SDL_GetError());
        host_teardown();
        return false;
    }
    host_watch_added = true;
    // [DR-1.0.1 #35] An empty queue and tracking; port time 0 as the last action (CP_35 D-2,
    // D-7).
    host_events_reset();
    host_up = true;
    host_log("host_init: video driver %s, renderer %s", driver != NULL ? driver : "?",
             SDL_GetRendererName(host_sdl_renderer));
    host_time_start();
    return true;
}

void host_shutdown(void)
{
    if (host_up) {
        host_teardown();
    }
}

// ---------------------------------------------------------------------------------- the window

void host_show_window(void)
{
    if (host_sdl_window == NULL) {
        return;
    }
    // D-5: SDL_WINDOWPOS_CENTERED centres the client area alone and can push the title bar above
    // the work area, so the whole window, borders included, is centred here.
    int w = 0;
    int h = 0;
    SDL_GetWindowSize(host_sdl_window, &w, &h);
    SDL_Rect usable;
    HostBorders b;
    int x = SDL_WINDOWPOS_CENTERED;
    int y = SDL_WINDOWPOS_CENTERED;
    if (host_window_frame(&usable, &b)) {
        x = usable.x + (usable.w - (w + b.left + b.right)) / 2 + b.left;
        y = usable.y + (usable.h - (h + b.top + b.bottom)) / 2 + b.top;
    }
    if (!SDL_SetWindowPosition(host_sdl_window, x, y)) {
        host_log("host_show_window: SDL_SetWindowPosition failed: %s", SDL_GetError());
    }
    if (!SDL_ShowWindow(host_sdl_window)) {
        host_log("host_show_window: SDL_ShowWindow failed: %s", SDL_GetError());
    }
    host_log("host_show_window: client at %d,%d", x, y);
    host_picture_refresh();
}

// --------------------------------------------------------------------------------- box and log

// The dummy video driver is in use, or, before video starts, the hint or environment names it.
static bool host_video_is_dummy(void)
{
    const char *driver = SDL_GetCurrentVideoDriver();
    if (driver == NULL) {
        driver = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    }
    return host_is_dummy(driver);
}

void host_message_box(const char *text)
{
    // AD-8: with the dummy driver, replays and headless tests end instead of waiting for OK; a box
    // that cannot show falls back to stderr, so a fatal text is never lost.
    if (text == NULL) {
        text = "";
    }
    if (!host_video_is_dummy() &&
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, HOST_TITLE, text, host_sdl_window)) {
        return;
    }
    // The analyzer asks for Annex K's fprintf_s, which is not portable C (TA-1.0.1 AD-24).
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    fprintf(stderr, "%s\n", text);
    fflush(stderr);
}

// [DR-1.0.1 #60] D-1: the folder dialog's answer, on host_choose_folder's stack (TA-1.0.1.2 §7).
// The callback, on any thread, stores path or error first and state last; the main thread reads
// them only after it has seen a state other than HOST_FOLDER_WAITING. SDL's atomics are full
// barriers.
enum { HOST_FOLDER_WAITING, HOST_FOLDER_CHOSEN, HOST_FOLDER_CANCELLED, HOST_FOLDER_FAILED };
#define HOST_FOLDER_POLL_NS 10000000ULL

typedef struct HostFolderWait {
    SDL_AtomicInt state;
    char *path;  /* SDL_strdup of the chosen folder; NULL otherwise */
    char *error; /* a failure's SDL_GetError, read on the callback's thread (SDL's error is
                    per thread); NULL otherwise */
} HostFolderWait;

// [DR-1.0.1 #60] D-1: SDL's callback: filelist NULL is an error, an empty list a cancel. Setting
// the state is its last access to the wait, so host_choose_folder may return once it sees it.
static void SDLCALL host_folder_answer(void *userdata, const char *const *filelist, int filter)
{
    HostFolderWait *wait = userdata;
    (void)filter;
    int state = HOST_FOLDER_FAILED;
    if (filelist != NULL && filelist[0] == NULL) {
        state = HOST_FOLDER_CANCELLED;
    } else if (filelist != NULL) {
        wait->path = SDL_strdup(filelist[0]);
        state = wait->path != NULL ? HOST_FOLDER_CHOSEN : HOST_FOLDER_FAILED;
    }
    if (state == HOST_FOLDER_FAILED) {
        wait->error = SDL_strdup(SDL_GetError());
    }
    SDL_SetAtomicInt(&wait->state, state);
}

// [DR-1.0.1 #60] D-1, TA-1.0.1.2 §4.3: the properties are copied by SDL before the dialog's thread
// starts, so they are destroyed at once; the wait outlives every write of the callback, since the
// loop ends only after its last one.
bool host_choose_folder(const char *title, char *out, size_t size)
{
    if (out == NULL || size == 0) {
        return false;
    }
    out[0] = '\0';
    if (host_video_is_dummy()) {
        host_log("host_choose_folder: no dialog under the dummy driver");
        return false;
    }
    if (!host_up) {
        host_log("host_choose_folder: host is not up");
        return false;
    }
    SDL_PropertiesID props = SDL_CreateProperties();
    if (props == 0) {
        host_log("host_choose_folder: failed: %s", SDL_GetError());
        return false;
    }
    if (title != NULL) {
        SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, title);
    }
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, host_sdl_window);
    HostFolderWait wait;
    wait.path = NULL;
    wait.error = NULL;
    SDL_SetAtomicInt(&wait.state, HOST_FOLDER_WAITING);
    host_log("host_choose_folder: shown \"%s\"", title != NULL ? title : "");
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFOLDER, host_folder_answer, &wait, props);
    SDL_DestroyProperties(props);
    int state = SDL_GetAtomicInt(&wait.state);
    while (state == HOST_FOLDER_WAITING) {
        host_sleep_until_ns(host_time_ns() + HOST_FOLDER_POLL_NS);
        state = SDL_GetAtomicInt(&wait.state);
    }
    bool chosen = false;
    if (state == HOST_FOLDER_CHOSEN) {
        size_t n = SDL_strlen(wait.path);
        if (n < size) {
            SDL_memcpy(out, wait.path, n + 1);
            chosen = true;
            host_log("host_choose_folder: chose %s", out);
        } else {
            host_log("host_choose_folder: failed: the folder's path has %zu bytes, past %zu", n + 1,
                     size);
        }
    } else if (state == HOST_FOLDER_CANCELLED) {
        host_log("host_choose_folder: cancelled");
    } else {
        host_log("host_choose_folder: failed: %s", wait.error != NULL ? wait.error : "?");
    }
    SDL_free(wait.path);
    SDL_free(wait.error);
    return chosen;
}

void host_log(const char *fmt, ...)
{
#ifndef NDEBUG
    va_list ap;
    va_start(ap, fmt);
    SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO, fmt, ap);
    va_end(ap);
#else
    (void)fmt;
#endif
}
