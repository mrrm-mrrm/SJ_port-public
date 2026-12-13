// [DR-1.0.1 #42] sjport_probe modules: two fake modules switching through proc_exec (TA-1.0.1.1
// §4.11, §8 row T-2.6; GD §5's state model, GD:RL-8, GD:RL-9, GD:RL-12, GD:FL-8; coding plan CP_42
// D-6). Module A is the probe's SJ entry (this mode), module B its SF3 entry (probe_modules_b). At
// each entry: the row "modules enter <n> A|B"; check image before lib_init (the program image the
// resets restore: the fields off it are named); check kept (host's screen and DAC as the previous
// module's handler captured them); lib_init(3) and check mode_set; check slots (lib_init's slots
// counted with a marker: 8 held with a mouse, 7 without). The module then registers its handler
// (it writes "modules handler A|B <n>", captures host's screen and DAC and flushes probe.tsv) and
// adds its reset once (it clears the module's state and writes "modules reset A|B"); draws the
// pattern, B's upside down, in a draw buffer; shows the window at the first entry and the cursor
// at the picture's centre; sets the stand-in pause box and a counting tick handler; and runs a
// game's frame loop: game_poll until a tick, the records read, the cursor redrawn on a move,
// drawbuf_present. Keys: Space switches (A->B with start mode 3, B->A), F10 pauses until a key
// (the stand-in polls as gui_pause_box does), E calls error_exit(103), Ctrl+Shift+Esc and a window
// close end the run with 2 (game_poll's proc_exit(2), app_start's proc_quit). --frames N switches
// after 35 frames and, after the N-th entry, writes "modules end <N> entries" and exits 1 when a
// row could not be written, else 0. [DR-1.0.1 #43] After the dispatch probe.c applies the exit
// rule (a failed check makes the 0 a 1) and writes "modules exit <code>" and the final probe.tsv
// (coding plan CP_43 D-2). [DR-1.0.1 #77] lib_init loads the fonts now: at the mode's first call
// the synthetic fonts go into modules_fonts under --out, which becomes the installation
// (TA-1.0.1.3 AD-13; coding plan CP_77 D-11).
#include "probe.h"

// [DR-1.0.1 #77]
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/input/input.h"
#include "engine/proc/proc.h"
// [DR-1.0.1 #77]
#include "engine/text/text_test.h"
#include "engine/tick/tick.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "host/host.h"
#include "host/host_test.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

enum {
    MODULES_FRAMES = 35,       // frames per entry with --frames
    MODULES_SLOTS = 10,        // the registry's slots
    MODULES_HELD_MOUSE = 8,    // lib_init(3)'s slots with a mouse (TA-1.0.1.1 §4.8)
    MODULES_HELD_NO_MOUSE = 7, // and without
    MODULES_KEY = 6,           // a key record's type
    MODULES_SPACE = 0x20,      // Space's code
    MODULES_E_LOWER = 0x65,    // E's codes
    MODULES_E_UPPER = 0x45,
    MODULES_ERROR = 103, // the error code E raises
    MODULES_ARROW_W = 9, // the default arrow
    MODULES_ARROW_H = 11,
    MODULES_ERASE_ENABLED = 7, // g_drawbuf_erase_enabled's image
    MODULES_MODE = 3,          // lib_init(3)'s mode and the DAC parameter
};

typedef enum ModulesId { MODULES_A, MODULES_B } ModulesId;

static const char modules_names[2] = {'A', 'B'};

// The probe's own state: it lives for the process, no reset touches it.
// [DR-1.0.1 #43] modules_started replaces modules_opened (probe_entry opens probe.tsv), and
// modules_fails went into probe.c's verdict path (CP_43 D-2).
static bool modules_started;
static long modules_limit; // --frames N: the entries; 0 interactive
static long modules_entry; // the running entry, from 1
static ModulesId modules_running;
static bool modules_write_failed;
static long modules_marker_calls;
static uint8_t modules_kept_screen[64000];
static uint8_t modules_kept_dac[768];
static uint8_t modules_pattern[64000];
static uint8_t modules_pal[768];
static uint8_t modules_ramp[PROBE_RAMP * 3];

// Each module's own state while it runs: its frames and ticks. Its reset clears it.
typedef struct ModulesState {
    long frames;
    long ticks;
} ModulesState;

static ModulesState modules_state[2];

// A row of this mode; a failed write is remembered for the exit code.
static void modules_row(const char *key, const char *fmt, ...)
{
    char value[400];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(value, sizeof value, fmt, ap);
    va_end(ap);
    if (n < 0) {
        value[0] = '\0';
    }
    if (!probe_row("modules", key, "%s", value)) {
        modules_write_failed = true;
    }
}

// [DR-1.0.1 #43] modules_check became probe.h's probe_check (CP_43 D-2).

static bool modules_all_zero(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != 0) {
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------- handlers, resets, the hooks

static void modules_handler(ModulesId id)
{
    modules_row("handler", "%c %ld", modules_names[id], modules_entry);
    memcpy(modules_kept_screen, host_screen(), sizeof modules_kept_screen);
    memcpy(modules_kept_dac, host_dac(), sizeof modules_kept_dac);
    if (!probe_tsv_flush(false)) {
        modules_write_failed = true;
    }
}

static void modules_handler_a(void) { modules_handler(MODULES_A); }

static void modules_handler_b(void) { modules_handler(MODULES_B); }

static void modules_reset(ModulesId id)
{
    modules_state[id] = (ModulesState){0, 0};
    modules_row("reset", "%c", modules_names[id]);
}

static void modules_reset_a(void) { modules_reset(MODULES_A); }

static void modules_reset_b(void) { modules_reset(MODULES_B); }

static void modules_marker(void) { modules_marker_calls++; }

static void modules_tick(void) { modules_state[modules_running].ticks++; }

// F10's stand-in for gui_pause_box (TA-1.0.1.1 AD-2): it polls the keyboard itself, as the
// original's does, until a key record, sleeping a tick between polls (§4.4's waiting rule; a close
// meanwhile ends the run).
static void modules_pause_box(char *text, int16_t color, int16_t dx, int16_t dy)
{
    (void)color;
    (void)dx;
    (void)dy;
    modules_row("pause", "%s", text);
    INPUT_EVENT ev = {0, 0, 0, 0, 0, 0, 0, 0};
    for (;;) {
        kbd_poll();
        bool key = false;
        while (!key && input_get(&ev) != 0) {
            key = ev.type == MODULES_KEY;
        }
        if (key) {
            break;
        }
        tick_sleep_next_tick();
    }
    modules_row("resume", "key %04X", (unsigned)(uint16_t)ev.code);
}

// ------------------------------------------------------------------------------------- checks

// Appends a name to a space-separated list.
static void modules_name(char *list, size_t size, bool off, const char *name)
{
    if (off) {
        size_t len = strlen(list);
        snprintf(list + len, size - len, "%s%s", len > 0 ? " " : "", name);
    }
}

// The program image the resets restore (TA-1.0.1.1 §4.3-§4.6), before lib_init.
static void modules_check_image(ModulesId id)
{
    char off[600] = "";
    modules_name(off, sizeof off, g_rand.seed != 1u, "g_rand");
    modules_name(off, sizeof off, g_timer_ticks != 0, "g_timer_ticks");
    modules_name(off, sizeof off, g_hotkeys_hit != 0, "g_hotkeys_hit");
    modules_name(off, sizeof off, g_timer_ticked != 0, "g_timer_ticked");
    modules_name(off, sizeof off, g_timer_suspended != 0, "g_timer_suspended");
    modules_name(off, sizeof off, g_hotkey_count != 0, "g_hotkey_count");
    bool hotkeys = false;
    for (int i = 0; i < 16; i++) {
        hotkeys = hotkeys || g_hotkeys[i] != 0;
    }
    modules_name(off, sizeof off, hotkeys, "g_hotkeys");
    modules_name(off, sizeof off, g_input_tail != 0, "g_input_tail");
    modules_name(off, sizeof off, g_input_head != 0, "g_input_head");
    modules_name(off, sizeof off, g_input_count != 0, "g_input_count");
    modules_name(off, sizeof off, kbd_set_passthrough(-1) != 0, "passthrough");
    modules_name(off, sizeof off, g_mouse_present != 0, "g_mouse_present");
    modules_name(off, sizeof off, g_mouse_x != 0, "g_mouse_x");
    modules_name(off, sizeof off, g_mouse_y != 0, "g_mouse_y");
    modules_name(off, sizeof off, g_mouse_hide_count != 0, "g_mouse_hide_count");
    modules_name(off, sizeof off, g_mouse_activity != 0, "g_mouse_activity");
    modules_name(off, sizeof off, g_gui_state != 0, "g_gui_state");
    modules_name(off, sizeof off, !modules_all_zero(g_palette, sizeof g_palette), "g_palette");
    modules_name(off, sizeof off, g_video_mode != 0, "g_video_mode");
    modules_name(off, sizeof off, g_video_dac_param != 0, "g_video_dac_param");
    modules_name(off, sizeof off, g_drawbuf_current != &g_screen_drawbuf, "g_drawbuf_current");
    modules_name(off, sizeof off, g_screen_drawbuf.next != NULL, "g_screen_drawbuf.next");
    modules_name(off, sizeof off, g_drawbuf_erase_enabled != MODULES_ERASE_ENABLED,
                 "g_drawbuf_erase_enabled");
    modules_name(off, sizeof off, draw_test_live_blocks() != 0, "live blocks");
    DrawTestCursor cursor;
    draw_test_cursor(&cursor);
    modules_name(off, sizeof off,
                 cursor.width != MODULES_ARROW_W || cursor.height != MODULES_ARROW_H, "cursor");
    modules_name(off, sizeof off, cursor.save_valid != 0, "cursor save");
    modules_name(off, sizeof off, modules_state[id].frames != 0 || modules_state[id].ticks != 0,
                 "module state");
    bool ok = off[0] == '\0';
    // [DR-1.0.1 #43] probe_check (CP_43 D-2).
    probe_check("image", ok ? PROBE_PASS : PROBE_FAIL, "%s%s",
                ok ? "every field at the program image" : "off the image: ", off);
}

// The screen and the DAC kept from the previous module (all 0 before the first).
static void modules_check_kept(void)
{
    bool screen = memcmp(host_screen(), modules_kept_screen, sizeof modules_kept_screen) == 0;
    bool dac = memcmp(host_dac(), modules_kept_dac, sizeof modules_kept_dac) == 0;
    // [DR-1.0.1 #43] probe_check (CP_43 D-2).
    probe_check("kept", screen && dac ? PROBE_PASS : PROBE_FAIL, "screen %s, DAC %s",
                screen ? "kept" : "changed", dac ? "kept" : "changed");
}

// lib_init(3)'s mode set (GD:RL-9) and its DAC parameter.
static void modules_check_mode_set(void)
{
    bool screen = modules_all_zero(host_screen(), 64000) && modules_all_zero(g_screen, 64000);
    bool dac = memcmp(host_dac(), draw_test_default_dac(), 768) == 0;
    bool vars = g_video_mode == MODULES_MODE && g_video_dac_param == MODULES_MODE;
    // [DR-1.0.1 #43] probe_check (CP_43 D-2).
    probe_check("mode_set", screen && dac && vars ? PROBE_PASS : PROBE_FAIL,
                "screen %s, DAC %s, g_video_mode %d, g_video_dac_param %d",
                screen ? "black" : "not black",
                dac ? "the default VGA palette" : "not the default palette", g_video_mode,
                g_video_dac_param);
}

// lib_init's slots: a marker registered ten times takes the free ones, a pass counts them, ten
// unregisters free them again.
static void modules_check_slots(void)
{
    modules_marker_calls = 0;
    for (int i = 0; i < MODULES_SLOTS; i++) {
        shutdown_register(modules_marker, "marker");
    }
    shutdown_run_all();
    long held = MODULES_SLOTS - modules_marker_calls;
    for (int i = 0; i < MODULES_SLOTS; i++) {
        shutdown_unregister(modules_marker);
    }
    int mouse = g_mouse_present != 0 ? 1 : 0;
    // [DR-1.0.1 #43] probe_check (CP_43 D-2).
    probe_check("slots",
                held == (mouse ? MODULES_HELD_MOUSE : MODULES_HELD_NO_MOUSE) ? PROBE_PASS
                                                                             : PROBE_FAIL,
                "%ld held, mouse %d", held, mouse);
}

// ---------------------------------------------------------------------------------- a module

// The pattern in a 320 x 200 draw buffer (B's upside down), its palette, the buffer in full.
static void modules_draw(ModulesId id)
{
    static const POINT zero = {0, 0};
    DRAWBUF *db = drawbuf_create(PROBE_W, PROBE_H, 0, 50, 0, 0, &zero, &zero);
    if (db == NULL) {
        // [DR-1.0.1 #43] probe_check (CP_43 D-2).
        probe_check("buffer", PROBE_FAIL, "drawbuf_create failed");
        return;
    }
    for (int y = 0; y < PROBE_H; y++) {
        int from = id == MODULES_B ? PROBE_H - 1 - y : y;
        memcpy(db->bits + y * PROBE_W, modules_pattern + from * PROBE_W, PROBE_W);
    }
    video_set_palette(modules_pal);
    drawbuf_present_full();
}

// The exec site: A to B with start mode 3 (as SJ's), B to A.
static _Noreturn void modules_switch(ModulesId id)
{
    modules_row("switch", "%ld %s", modules_entry, id == MODULES_A ? "A->B" : "B->A");
    if (id == MODULES_A) {
        const ModuleRequest sf3 = {.module = MODULE_SF3, .sf3_start_mode = 3};
        proc_exec(&sf3);
    }
    const ModuleRequest sj = {.module = MODULE_SJ};
    proc_exec(&sj);
}

static _Noreturn void modules_run(ModulesId id)
{
    modules_running = id;
    modules_entry++;
    modules_row("enter", "%ld %c", modules_entry, modules_names[id]);
    modules_check_image(id);
    modules_check_kept();
    lib_init(3);
    modules_check_mode_set();
    modules_check_slots();
    if (id == MODULES_A) {
        shutdown_register(modules_handler_a, "A");
        proc_add_reset(modules_reset_a);
    } else {
        shutdown_register(modules_handler_b, "B");
        proc_add_reset(modules_reset_b);
    }
    modules_draw(id);
    if (modules_entry == 1) {
        host_show_window();
    }
    // The cursor as a game's main starts it (CP_40 D-10): Windows' pointer to the centre while the
    // window has focus.
    mouse_set_position(160, 100);
    mouse_show();
    tick_set_pause_box(modules_pause_box);
    timer_set_tick_handler(modules_tick);
    int16_t mouse_x = g_mouse_x;
    int16_t mouse_y = g_mouse_y;
    for (;;) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        INPUT_EVENT ev;
        while (input_get(&ev) != 0) {
            if (ev.type != MODULES_KEY) {
                continue;
            }
            if (ev.code == MODULES_SPACE) {
                modules_switch(id);
            }
            if (ev.code == MODULES_E_LOWER || ev.code == MODULES_E_UPPER) {
                modules_row("error_exit", "%d", MODULES_ERROR);
                if (!probe_tsv_flush(false)) {
                    modules_write_failed = true;
                }
                error_exit(MODULES_ERROR);
            }
        }
        if (g_mouse_x != mouse_x || g_mouse_y != mouse_y) {
            mouse_x = g_mouse_x;
            mouse_y = g_mouse_y;
            mouse_cursor_erase();
            mouse_cursor_draw();
        }
        drawbuf_present();
        modules_state[id].frames++;
        if (modules_limit > 0 && modules_state[id].frames >= MODULES_FRAMES) {
            if (modules_entry >= modules_limit) {
                modules_row("end", "%ld entries", modules_limit);
                if (!probe_tsv_flush(false)) {
                    modules_write_failed = true;
                }
                // [DR-1.0.1 #43] The mode's own code; a failed check: the exit rule (CP_43 D-2).
                proc_exit(modules_write_failed ? 1 : 0);
            }
            modules_switch(id);
        }
        if (!probe_tsv_flush(false)) {
            modules_write_failed = true;
        }
    }
}

// --------------------------------------------------------------------------------- the entries

// [DR-1.0.1 #77] The synthetic fonts lib_init reads, under --out; only a failure writes a row, so
// a pass adds no row and no check count (CP_77 D-11).
static bool modules_fonts(void)
{
    char path[1024];
    if (!probe_out_path(path, sizeof path, "modules_fonts")) {
        probe_check("fonts", PROBE_FAIL, "--out path too long");
        return false;
    }
    if (!text_test_write_fonts(path) || !content_set_installation(path)) {
        probe_check("fonts", PROBE_FAIL, "cannot prepare the synthetic fonts");
        return false;
    }
    return true;
}

// [DR-1.0.1 #43] probe_entry opened probe.tsv at its first call (CP_43 D-2). [DR-1.0.1 #77] The
// fonts first; a failure ends the mode with its own 1 (CP_77 D-11).
int probe_modules(const ProbeOptions *options)
{
    if (!modules_started) {
        // [DR-1.0.1 #77] CP_77 D-11.
        if (!modules_fonts()) {
            return 1;
        }
        modules_started = true;
        modules_limit = options->frames;
        probe_pattern(modules_pattern);
        probe_palette(modules_pal, modules_ramp);
        if (modules_limit > 0) {
            modules_row("start", "%ld entries", modules_limit);
        } else {
            modules_row("start", "interactive");
        }
        HostTestWindow w;
        memset(&w, 0, sizeof w);
        modules_row("driver", "%s", host_test_window(&w) ? w.driver : "(no window)");
    }
    modules_run(MODULES_A);
}

void probe_modules_b(int16_t start_mode)
{
    (void)start_mode;
    modules_run(MODULES_B);
}

// [DR-1.0.1 #43] probe_modules_finish went into probe_main's exit row (CP_43 D-2).

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
