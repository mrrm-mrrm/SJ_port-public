// [DR-1.0.1 #240] space.log (TA-1.0.1.8 §4.1, §4.6, §8, §10 T-4.7, §11 Q-4, AD-12, AD-17, AD-18;
// GD-1.0.1 RL-1, RL-4, RL-16, PD-20, AC-27, AC-30, Q-15; coding plan CP_240 §4): game/space's
// captain's log screen, log_screen, log_entry_show and log_print (SJ_decomp src/sf3/OVL18.c and
// SF3's disassembly, linear 5DF60-5E95B; docs/game/sf3-crew.md "The captain's log", "Quirks";
// CP_240 F-1 to F-11's readings, SF3.bin's strings, btn.py's LOG.BTN and
// tmp/plan240/pd20_model.py's rows written in as literals).
//
// The screen cases (LS, LY) make SJPORT_GAME_DIR the installation and skip without it; they run
// lib_init(3)'s engine headless in virtual time with the log font (the identity font, height 6,
// advance 4, a blank space, but '.' advancing 2 and '#' 5) for every font, the GUI colours
// 11h/22h/33h, a 320 x 200 target with an erase buffer and 10 records, and sysmenu_load's panel
// with its next NULL and saving 0 (as sysmenu_run leaves both). CAPLOG.LOG is written per case into
// the current game SCRATCH/<leaf>/current (with SCRATCH/<leaf>/save) through files_set_places; its
// lines are "D<i> OF X: T<i> TEXT" (the date "D<i> OF X") unless the case says. Inputs are timed
// acts at 100-ms steps after the screen opens (the observer's first sight of passthrough 7 with the
// list's reset bounds (B6h, 25h)): keys, mouse moves, presses and releases, snapshots and calls.
// The subscriber logs each box ("box: <text>") and each text window line ("line: <text>"); a
// confirm box, which emits nothing, is logged "confirm" by the observer at its first sight of the
// box's reset bounds (7Fh, 64h: its ^NO; a message box's ^OK is at (90h, 64h)), and answered by a
// timed key. Every run checks no draw (g_rand), the live blocks against the baseline and, where the
// screen ends, the dispatcher's reset. The LE and LP cases need no installation: the engine, the
// target, the log font and a current game. Expected pictures are drawn on ref with C3's drawers
// from F-3's literals and compared by region.
//
// Built a second time with SPACE_LOG_EXITS as test_space_log_exits, whose log_exit cases end the
// process (CTest runs each through tests/app/expect_exit.cmake): each writes "<ID> ok" to stderr
// before its fatal call, and "returned" and exit 99 after it; a sandbox case without
// SJPORT_GAME_DIR prints "SKIPPED: SJPORT_GAME_DIR is not set" and exits 0. main refuses to run
// without SDL's dummy video driver, which keeps every fatal's box on stderr. TRC_1 exists only
// under SJPORT_TRACE and writes its session into SCRATCH/trc1.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook function goes; the log stays with its other writers. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/events/events.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/world/world.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH
#define PATH_LEN 1024

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum { W = 320, H = 200, SEED = 0x2468ACE1, LIGHT = 0x11, FACE = 0x22, DARK = 0x33 };

// The box's corner and colour (CP_240 F-3).
enum { BX = 0xB0, BY = 0x17, COLOR = 0x20 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 64, LOG_NAME = 200 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

static void log_add(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

// The subscriber: each box and each text window line.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line);
    } else if (ev->kind == EV_TEXT_LINE && ev->text != NULL) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_add(line);
    }
}

// ------------------------------------------------------------------------------ the fixtures

static FONT *f_log;
static DRAWBUF *tgt;

// The log font: the identity font (gui.controls; a glyph's rows are its character's code, the space
// blank), each advance 4, but '.' 2 and '#' 5, so that a piece's width is 4 px a character with
// those two as the cases need them.
static FONT *font_make(void)
{
    enum { FH = 6, ADVANCE = 4 };
    size_t size = 98 + (size_t)96 * FH;
    uint8_t *b = calloc(size, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = FH;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = (uint8_t)(ADVANCE - 1);
        for (int r = 0; r < FH && i > 0; r++) {
            b[98 + (size_t)i * FH + (size_t)r] = (uint8_t)(r < FH / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    b[2 + ('.' - 0x20)] = 1;
    b[2 + ('#' - 0x20)] = 4;
    return (FONT *)b;
}

static void fonts_log(void)
{
    if (f_log == NULL) {
        f_log = font_make();
    }
    g_font = f_log;
    g_font_tiny = f_log;
    g_font_normal = f_log;
    g_font_large = f_log;
}

// The pattern.
static uint8_t spat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

static void fill_spat(DRAWBUF *b)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = spat(x, y);
        }
    }
    for (int i = 0; i < b->n_update; i++) {
        b->update[i].flag = 0;
    }
}

// The modules the screen touches at their program image, virtual time at 0 on the fixed clock with
// observer, the log empty, no places. [maintenance #389]
static bool engine_start(void (*observer)(uint64_t now, void *ctx))
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, observer, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    tick_set_pause_box(NULL);
    draw_reset();
    draw_test_fail_alloc(0);
    files_reset();
    files_set_places(NULL);
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    events_subscribe(on_event, NULL);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    return true;
}

// The target current with its erase stack, the log font, the colours.
static bool screen_ready(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    fill_spat(tgt);
    fonts_log();
    g_gui_color_light = LIGHT;
    g_gui_color_face = FACE;
    g_gui_color_dark = DARK;
    g_rand.seed = SEED;
    return true;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// The sandbox (the header's): the engine with observer, the installation, lib_init(3), the screen,
// sysmenu_load's panel with its next NULL and saving 0.
static bool sandbox_setup(void (*observer)(uint64_t now, void *ctx))
{
    if (!engine_start(observer) || !content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    if (!screen_ready()) {
        return false;
    }
    sysmenu_load();
    if (g_panel_last_button == NULL) {
        return false;
    }
    g_panel_last_button->next = NULL;
    g_drawbuf_erase_enabled = 0;
    g_rand.seed = SEED;
    return true;
}

// ------------------------------------------------------------------------------ the log's file

static char cur_dir[PATH_LEN], sav_dir[PATH_LEN];

// SCRATCH/<leaf>/current (and save) fresh as the current game.
static bool place(const char *leaf)
{
    char root[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(cur_dir, sizeof cur_dir, "%s/current", root);
    snprintf(sav_dir, sizeof sav_dir, "%s/save", root);
    if (!host_remove_tree(cur_dir) || !host_remove_tree(sav_dir) || !host_make_dirs(cur_dir) ||
        !host_make_dirs(sav_dir)) {
        return false;
    }
    FilesPlaces p = {.save_folder = sav_dir, .current_folder = cur_dir};
    files_set_places(&p);
    return true;
}

// The bytes a case writes as CAPLOG.LOG.
static char *lb;
static size_t lb_n, lb_cap;

static void lb_reset(void) { lb_n = 0; }

static void lb_add(const char *s, size_t n)
{
    if (lb_n + n + 1 > lb_cap) {
        size_t cap = (lb_n + n + 1) * 2;
        char *grown = realloc(lb, cap);
        if (grown == NULL) {
            exit(98);
        }
        lb = grown;
        lb_cap = cap;
    }
    memcpy(lb + lb_n, s, n);
    lb_n += n;
    lb[lb_n] = '\0';
}

static void lb_str(const char *s) { lb_add(s, strlen(s)); }

static void lb_rep(char c, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        lb_add(&c, 1);
    }
}

// Line i's text and date.
static void line_text(int i, char *out, size_t size)
{
    snprintf(out, size, "D%03d OF X: T%03d TEXT", i, i);
}

static void lb_line(int i)
{
    char t[64];
    line_text(i, t, sizeof t);
    lb_str(t);
    lb_str("\n");
}

// Lines 0 to n - 1.
static void lb_lines(int n)
{
    for (int i = 0; i < n; i++) {
        lb_line(i);
    }
}

static void log_path(char *out, size_t size) { snprintf(out, size, "%s/CAPLOG.LOG", cur_dir); }

// lb as CAPLOG.LOG of the current game.
static bool log_save(void)
{
    char path[PATH_LEN];
    log_path(path, sizeof path);
    return host_save_file(path, lb, lb_n);
}

#ifndef SPACE_LOG_EXITS

// Line i's date.
static void date_text(int i, char *out, size_t size) { snprintf(out, size, "D%03d OF X", i); }

// CAPLOG.LOG's bytes equal to lb's.
static bool log_kept(void)
{
    char path[PATH_LEN];
    log_path(path, sizeof path);
    size_t size = 0;
    char *b = host_load_file(path, &size);
    bool ok = b != NULL && size == lb_n && memcmp(b, lb, size) == 0;
    host_free(b);
    return ok;
}

static bool log_exists(void)
{
    char path[PATH_LEN];
    log_path(path, sizeof path);
    return host_path_kind(path, NULL) == HOST_PATH_FILE;
}

#define MS 1000000ULL
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

static DRAWBUF *ref; // the expected pictures are drawn here

// Set-1 make codes of the keys the cases press (arrows, Home and End extended).
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_P = 0x19,
    K_D = 0x20,
    K_X = 0x2D,
    K_O = 0x18,
    K_N = 0x31,
    K_UP = 0x48,
    K_DOWN = 0x50,
    K_HOME = 0x47,
    K_END = 0x4F
};

// ------------------------------------------------------------------------------ timed acts

typedef enum { A_PUSH, A_SNAP, A_CALL } ActKind;

typedef struct Act {
    uint64_t at;
    ActKind kind;
    HostInput in;
    int slot;
    void (*fn)(void);
    bool done;
} Act;

static Act acts[128];
static int acts_n;
static bool opened;
static uint64_t open_at;

// What a snapshot saw.
typedef struct Snap {
    bool taken;
    uint8_t pic[W * H];
    int16_t n_erase;
    uint16_t erase_enabled;
} Snap;

static Snap snaps[6];

// What tells the observer the screen is open: passthrough 7 with the list's reset bounds (B6h,
// 25h), the open's last step; or the first observation (a box, log_print).
typedef enum { OPEN_LOG, OPEN_FIRST } OpenTest;
static OpenTest open_test;

static bool open_seen(void)
{
    if (open_test == OPEN_LOG) {
        return kbd_set_passthrough(-1) == 7 && g_gui_bounds_x1 == 0xB6 && g_gui_bounds_y1 == 0x25;
    }
    return true;
}

// The confirm box's reset bounds: its ^NO at (7Fh, 64h) whatever its text.
static bool confirm_in;

static void confirm_watch(void)
{
    bool in = g_gui_bounds_x1 == 0x7F && g_gui_bounds_y1 == 0x64;
    if (in && !confirm_in) {
        log_add("confirm");
    }
    confirm_in = in;
}

static void snap_take(Snap *s)
{
    s->taken = true;
    memcpy(s->pic, tgt->bits, sizeof s->pic);
    s->n_erase = tgt->n_erase;
    s->erase_enabled = g_drawbuf_erase_enabled;
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    confirm_watch();
    if (!opened && open_seen()) {
        opened = true;
        open_at = now;
    }
    if (!opened) {
        return;
    }
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || now < open_at + a->at) {
            continue;
        }
        switch (a->kind) {
        case A_PUSH:
            a->done = host_push_input(&a->in);
            break;
        case A_SNAP:
            snap_take(&snaps[a->slot]);
            a->done = true;
            break;
        case A_CALL:
            a->fn();
            a->done = true;
            break;
        }
    }
}

static Act *act_new(int step, ActKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Act *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = STEP(step);
    a->kind = kind;
    return a;
}

static void push(int step, HostInput in) { act_new(step, A_PUSH)->in = in; }

static void key_ext(int step, uint8_t scan, bool extended)
{
    HostInput make = {HOST_KEY, scan, extended, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, extended, false, 0, 0, 0, 0};
    push(step, make);
    push(step, brk);
}

static void key(int step, uint8_t scan) { key_ext(step, scan, false); }
static void arrow(int step, uint8_t scan) { key_ext(step, scan, true); }

static void move_to(int step, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    push(step, in);
}

static void button(int step, uint8_t which, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, which, x, y, 0};
    push(step, in);
}

// A left click (press and release in one step), a double click, a right click.
static void click(int step, int16_t x, int16_t y)
{
    button(step, 0, true, x, y);
    button(step, 0, false, x, y);
}

static void dclick(int step, int16_t x, int16_t y)
{
    click(step, x, y);
    click(step, x, y);
}

static void right_click(int step)
{
    button(step, 1, true, 0x60, 0xA0);
    button(step, 1, false, 0x60, 0xA0);
}

static void snap(int step, int slot)
{
    snaps[slot].taken = false;
    act_new(step, A_SNAP)->slot = slot;
}

static void call_at(int step, void (*fn)(void)) { act_new(step, A_CALL)->fn = fn; }

// ------------------------------------------------------------------------------ the starts

static bool ref_make(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    if (ref == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    return true;
}

static void acts_clear(OpenTest t)
{
    acts_n = 0;
    opened = false;
    confirm_in = false;
    open_test = t;
    memset(snaps, 0, sizeof snaps);
}

// The sandbox start with the current game SCRATCH/<leaf> (lb not yet written); no acts.
static bool start(const char *leaf)
{
    if (!sandbox_setup(time_seen) || !ref_make() || !place(leaf)) {
        return false;
    }
    acts_clear(OPEN_LOG);
    return true;
}

#define CASE_START(leaf)                                                                           \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(start(leaf));                                                                  \
    } while (0)

// The plain start: the engine in virtual time with the observer, the screen, no installation, the
// current game SCRATCH/<leaf>; acts from the first observation.
static bool plain_start(const char *leaf)
{
    if (!engine_start(time_seen) || !screen_ready() || !place(leaf)) {
        return false;
    }
    acts_clear(OPEN_FIRST);
    return true;
}

// ------------------------------------------------------------------------------ the run

typedef struct RunOut {
    bool opened, no_draw, reset;
    long long live; // the blocks after less before
} RunOut;

static RunOut R;

static void go_log(void) { log_screen(); }

// fn with the acts scheduled before it; the acts are dropped after it.
static void run(void (*fn)(void))
{
    memset(&R, 0, sizeof R);
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    opened = false;
    confirm_in = false;
    log_n = 0;
    size_t live = mem_test_live();
    uint32_t seed = g_rand.seed;
    fn();
    R.opened = opened;
    R.live = (long long)mem_test_live() - (long long)live;
    R.no_draw = g_rand.seed == seed;
    R.reset = g_gui_state == 0 && g_gui_active == NULL && g_gui_default_id == -1;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "log: %s\n", log_names[i]);
    }
    acts_n = 0;
}

// The log equal to want's n entries.
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0;
        if (!ok) {
            fprintf(stderr, "log entry %zu: want \"%s\"\n", i, want[i]);
        }
    }
    if (log_n != n) {
        fprintf(stderr, "want %zu log entries, got %zu\n", n, log_n);
    }
    return ok;
}

#define LOG_IS(want) log_is((want), COUNT(want))

// "line: " and line i's text.
static char want_text[16][64];

static const char *wl(int slot, int i)
{
    char t[48];
    line_text(i, t, sizeof t);
    snprintf(want_text[slot], sizeof want_text[slot], "line: %s", t);
    return want_text[slot];
}

// Every run: opened, no draw, the blocks' count.
#define EXPECT_RUN(live_delta)                                                                     \
    do {                                                                                           \
        EXPECT_TRUE(R.opened);                                                                     \
        EXPECT_TRUE(R.no_draw);                                                                    \
        EXPECT_EQ(N(live_delta), N(R.live));                                                       \
    } while (0)

// Every left screen: the dispatcher reset, the keyboard back, the window cleared (line 0, last 6).
#define EXPECT_LEFT()                                                                              \
    do {                                                                                           \
        EXPECT_TRUE(R.reset);                                                                      \
        EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));                                               \
        EXPECT_EQ(N(0), N(g_textwin_line));                                                        \
        EXPECT_EQ(N(6), N(g_textwin_last_line));                                                   \
    } while (0)

// ------------------------------------------------------------------------------ the pictures

// The rectangle of got equal to ref's, the first difference on stderr.
static bool region_equal(const char *what, const uint8_t *got, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (got[y * W + x] != ref->bits[y * W + x]) {
                fprintf(stderr, "%s: (%d, %d) is %02Xh, want %02Xh\n", what, x, y, got[y * W + x],
                        ref->bits[y * W + x]);
                return false;
            }
        }
    }
    return true;
}

// The box (CP_240 F-3's marked rectangle's top part), the list, the slider, the op area.
static bool box_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, BX, BY, BX + 0x8C, BY + 0x76);
}

static bool list_equal(const uint8_t *got)
{
    return region_equal("list", got, 0xB5, 0x24, 0x122, 0x78);
}

static bool slider_equal(const uint8_t *got)
{
    return region_equal("slider", got, 0x125, 0x24, 0x135, 0x78);
}

static bool op_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, 0xAA, 4, 0x13F, 0x92);
}

// ref filled with the pattern and current; tgt current again.
static void ref_on(void)
{
    fill_spat(ref);
    drawbuf_select(ref);
}

static void ref_off(void) { drawbuf_select(tgt); }

// The panel as button_panel_redraw draws it with the panel's next severed.
static void ref_panel(void)
{
    GADGET *keep = g_panel_last_button->next;
    g_panel_last_button->next = NULL;
    button_panel_redraw();
    g_panel_last_button->next = keep;
}

// A fresh SHIP.BTN drawn by gui_redraw_buttons.
static void ref_ship_chain(void)
{
    GADGET *c = btn_load("ship");
    gui_redraw_buttons(c);
    gui_controls_free(c);
}

// LOG.BTN coloured 20h and moved by (B0h, 17h); *ok when it holds ^PRINT 14h at (B6h, 7Dh), ^DEL
// ALL 15h at (E2h, 7Dh) and E^XIT 16h at (10Eh, 7Dh), buttons with records.
static GADGET *ref_buttons(bool *ok)
{
    GADGET *list = btn_load("log");
    static const int16_t ids[3] = {0x14, 0x15, 0x16};
    static const int16_t xs[3] = {0xB6, 0xE2, 0x10E};
    int n = 0;
    *ok = true;
    for (GADGET *g = list; g != NULL; g = g->next) {
        if (g->type != 1 || g->data == NULL) {
            exit(98);
        }
        ((GUI_BUTTON *)g->data)->color = COLOR;
        g->x = (int16_t)(g->x + BX);
        g->y = (int16_t)(g->y + BY);
        *ok = *ok && n < 3 && g->id == ids[n] && g->x == xs[n] && g->y == 0x7D;
        n++;
    }
    *ok = *ok && n == 3;
    return list;
}

static int16_t ref_mark;

// The list and the slider as F-3 builds them, over rows.
static void ref_gadgets(GADGET *list, GUI_LIST *lr, GADGET *slider, GUI_SLIDER *sr, char **rows,
                        int16_t count, int16_t current, int16_t top, int16_t ks, int16_t ke)
{
    memset(sr, 0, sizeof *sr);
    sr->max = 0x52;
    sr->knob_start = ks;
    sr->knob_end = ke;
    memset(slider, 0, sizeof *slider);
    slider->id = 0x3EA;
    slider->type = 2;
    slider->x = 0x126;
    slider->y = 0x25;
    slider->w = 0x0F;
    slider->h = 0x53;
    slider->color = FACE + 2;
    slider->flags = 5;
    slider->data = sr;
    memset(lr, 0, sizeof *lr);
    lr->color = 0x1E;
    lr->color_marked = 1;
    lr->color_current = 0x14;
    lr->color_current_marked = 4;
    lr->bar_color = 0x1E;
    lr->row_height = 8;
    lr->count = count;
    lr->top = top;
    lr->current = current;
    lr->font = 1;
    lr->marks = &ref_mark;
    lr->items = rows;
    memset(list, 0, sizeof *list);
    list->id = 0x3E9;
    list->type = 4;
    list->x = 0xB6;
    list->y = 0x25;
    list->w = 0x6C;
    list->h = 0x53;
    list->color = 0x27;
    list->data = lr;
    list->next = slider;
}

// The LOG screen's box on ref: the panel redrawn, the zeroed panel (B2h, 19h) 87h x 74h flags 40h,
// LOG placed, the title "CAPTAIN'S LOG" 84h wide at (B0h, 1Bh), then the list, the slider and LOG
// drawn.
static void ref_box(char **rows, int16_t count, int16_t ks, int16_t ke, bool *ok)
{
    ref_on();
    ref_panel();
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = 0xB2;
    panel.y = 0x19;
    panel.w = 0x87;
    panel.h = 0x74;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
    GADGET *b = ref_buttons(ok);
    gui_draw_title(0x84, BX, 0x1B, "CAPTAIN'S LOG");
    font_set(g_font_normal);
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_gadgets(&list, &lr, &slider, &sr, rows, count, 0, 0, ks, ke);
    slider.next = b;
    gui_draw_controls(&list);
    gui_controls_free(b);
    ref_off();
}

// The list alone on ref.
static void ref_list(char **rows, int16_t count, int16_t current, int16_t top)
{
    ref_on();
    font_set(g_font_normal);
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_gadgets(&list, &lr, &slider, &sr, rows, count, current, top, 0, 10);
    gui_list_draw(&list);
    ref_off();
}

// The rows' texts: the dates of lines (a row's line by index).
static char row_text[300][40];
static char *row_ptr[300];

static void rows_of_lines(const int *lines, int n)
{
    for (int j = 0; j < n; j++) {
        date_text(lines[j], row_text[j], sizeof row_text[j]);
        row_ptr[j] = row_text[j];
    }
}

// The entries of the folder.
static bool count_entry(const char *name, HostPathKind kind, void *ctx)
{
    (void)name;
    (void)kind;
    (*(int *)ctx)++;
    return true;
}

static int entries(const char *dir)
{
    int n = 0;
    if (!host_list_folder(dir, count_entry, &n)) {
        return -1;
    }
    return n;
}

// ------------------------------------------------------------------------------ LS: the screen

static int16_t pass_seen;

static void pass_note(void) { pass_seen = kbd_set_passthrough(-1); }

// [DR-1.0.1 #252] The dispatcher's bounds while a box is open: its OK button.
static int16_t box_bounds[2];
static void box_note(void)
{
    box_bounds[0] = g_gui_bounds_x1;
    box_bounds[1] = g_gui_bounds_y1;
}

// LS-1, LS-2 (CP_240 F-1): no current game, no CAPLOG.LOG; a 0-byte CAPLOG.LOG: the box "NO LOG
// ENTRIES." (Enter) with passthrough 7 during it, 0 after; nothing allocated, the picture and the
// text window as before, the dispatcher's state untouched; the 0-byte file kept. [DR-1.0.1 #252]
// The box centred unmoved: while open its OK button at (144, 100), C3 gui_box_open's (159 - half
// + dx) + half - 0Fh and (99 - 16h + dy) + 17h for dx = dy = 0 (the audit's CONST-eb7a01e2).
UTEST(log, LS_1_2_no_entries)
{
    for (int k = 0; k < 3; k++) {
        if (game_dir() == NULL) {
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");
        }
        ASSERT_TRUE(sandbox_setup(time_seen));
        ASSERT_TRUE(ref_make());
        acts_clear(OPEN_FIRST);
        if (k == 1) {
            ASSERT_TRUE(place("ls1"));
        } else if (k == 2) {
            ASSERT_TRUE(place("ls2"));
            lb_reset();
            ASSERT_TRUE(log_save());
        }
        g_textwin_line = 2;
        g_textwin_last_line = 4;
        static uint8_t before[W * H];
        memcpy(before, tgt->bits, sizeof before);
        pass_seen = -1;
        box_bounds[0] = box_bounds[1] = -1;
        call_at(0, pass_note);
        call_at(1, box_note);
        key(1, K_ENTER);
        run(go_log);
        EXPECT_RUN(0);
        EXPECT_EQ(N(144), N(box_bounds[0]));
        EXPECT_EQ(N(100), N(box_bounds[1]));
        static const char *const want[1] = {"box: NO LOG ENTRIES."};
        EXPECT_TRUE(LOG_IS(want));
        EXPECT_EQ(N(7), N(pass_seen));
        EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
        EXPECT_EQ(N(2), N(g_textwin_line));
        EXPECT_EQ(N(4), N(g_textwin_last_line));
        EXPECT_EQ(0, memcmp(before, tgt->bits, sizeof before));
        if (k == 2) {
            EXPECT_TRUE(log_kept());
        }
    }
}

// What a call saw on the screen: g_screen's byte at (200, 195), below the text window, in the
// marked area only by the original's bottom from x (CP_240 F-3).
enum { MARK_X = 200, MARK_Y = 195 };
static uint8_t mark_seen;

static void mark_note(void) { mark_seen = g_screen[MARK_Y * W + MARK_X]; }

// LS-3, LS-13 (CP_240 F-1, F-3-F-5): 3 lines; a SHIP chain after the panel: the box (panel, title,
// LOG at (B6h, 7Dh), (E2h, 7Dh), (10Eh, 7Dh) in 20h, the 3 dates with row 0 current, the slider
// 0-27), g_screen's byte below the text window presented with it (the open's mark); lines 0 (at
// once), 1, 2, none (Down at the last), 1; after X the buffer and the 3 date blocks freed, LOG
// freed, the panel and SHIP redrawn and the panel's next kept, the window cleared, the file
// unchanged.
UTEST(log, LS_3_open_leave)
{
    CASE_START("ls3");
    lb_reset();
    lb_lines(3);
    ASSERT_TRUE(log_save());
    GADGET *ship = btn_load("ship");
    g_panel_last_button->next = ship;
    drawbuf_present();
    g_screen[MARK_Y * W + MARK_X] = 0xA5;
    ASSERT_NE(N(0xA5), N(tgt->bits[MARK_Y * W + MARK_X]));
    snap(1, 0);
    call_at(1, mark_note);
    arrow(2, K_DOWN);
    arrow(3, K_DOWN);
    arrow(4, K_DOWN);
    arrow(5, K_UP);
    key(6, K_X);
    run(go_log);
    EXPECT_RUN(0);
    EXPECT_LEFT();
    const char *want[4] = {wl(0, 0), wl(1, 1), wl(2, 2), wl(3, 1)};
    EXPECT_TRUE(log_is(want, 4));
    EXPECT_TRUE(g_panel_last_button->next == ship);
    EXPECT_TRUE(log_kept());
    EXPECT_EQ(N(tgt->bits[MARK_Y * W + MARK_X]), N(mark_seen));
    ASSERT_TRUE(snaps[0].taken);
    static const int lines[3] = {0, 1, 2};
    rows_of_lines(lines, 3);
    bool ok = false;
    ref_box(row_ptr, 3, 0, 27, &ok);
    ASSERT_TRUE(ok);
    EXPECT_TRUE(box_equal("box", snaps[0].pic));
    ref_on();
    ref_panel();
    ref_ship_chain();
    ref_off();
    EXPECT_TRUE(op_equal("op area after", tgt->bits));
    g_panel_last_button->next = NULL;
    gui_controls_free(ship);
}

// LS-4 (CP_240 F-1): ':' at 0, 16, 24 and 25, none in a 40-character line: rows "", 16, 24, 25
// characters, and the line's first 25.
UTEST(log, LS_4_dates)
{
    CASE_START("ls4");
    lb_reset();
    lb_str(":T0 TEXT\n");
    lb_str("ABCDEFGHIJKLMNOP: T1\n");
    lb_str("ABCDEFGHIJKLMNOPQRSTUVWX: T2\n");
    lb_str("ABCDEFGHIJKLMNOPQRSTUVWXY: T3\n");
    lb_str("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcd\n");
    ASSERT_TRUE(log_save());
    snap(1, 0);
    key(2, K_X);
    run(go_log);
    EXPECT_RUN(0);
    static const char *const dates[5] = {"", "ABCDEFGHIJKLMNOP", "ABCDEFGHIJKLMNOPQRSTUVWX",
                                         "ABCDEFGHIJKLMNOPQRSTUVWXY", "ABCDEFGHIJKLMNOPQRSTUVWXY"};
    for (int j = 0; j < 5; j++) {
        row_ptr[j] = (char *)dates[j];
    }
    ASSERT_TRUE(snaps[0].taken);
    ref_list(row_ptr, 5, 0, 0);
    EXPECT_TRUE(list_equal(snaps[0].pic));
}

// GD:PD-20 (pd20_model.py): the line row j of an n-line log shows, n >= 300: rows 0 to n - 299
// line 0, row j above them line j - (n - 299).
static int row_line(int n, int j)
{
    int k = n - 299;
    if (k <= 0) {
        return j;
    }
    return j <= k ? 0 : j - k;
}

// LS-5 (CP_240 F-2; GD:PD-20, AC-30): 299, 300, 301, 400 lines: Down x3, then End; the lines (299:
// 0-3, 298; 300: 0, 0, 1, 2, 297; 301: 0, 0, 0, 1, 296; 400: 0 x4, 197), the first and the last
// page's dates, the live blocks after X +0, +2, +4, +202 (the dropped lines' date blocks).
UTEST(log, LS_5_moves)
{
    static const struct {
        int n;
        int lines[5];
        long long live;
    } rows[4] = {{299, {0, 1, 2, 3, 298}, 0},
                 {300, {0, 0, 1, 2, 297}, 2},
                 {301, {0, 0, 0, 1, 296}, 4},
                 {400, {0, 0, 0, 0, 197}, 202}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        CASE_START("ls5");
        lb_reset();
        lb_lines(rows[r].n);
        ASSERT_TRUE(log_save());
        arrow(1, K_DOWN);
        arrow(2, K_DOWN);
        arrow(3, K_DOWN);
        snap(4, 0);
        arrow(5, K_END);
        snap(6, 1);
        key(7, K_X);
        run(go_log);
        EXPECT_RUN(rows[r].live);
        EXPECT_LEFT();
        const char *want[5];
        for (int i = 0; i < 5; i++) {
            want[i] = wl(i, rows[r].lines[i]);
        }
        EXPECT_TRUE(log_is(want, 5));
        int lines[299];
        for (int j = 0; j < 299; j++) {
            lines[j] = row_line(rows[r].n, j);
        }
        rows_of_lines(lines, 299);
        ASSERT_TRUE(snaps[0].taken);
        ref_list(row_ptr, 299, 3, 0);
        EXPECT_TRUE(list_equal(snaps[0].pic));
        ASSERT_TRUE(snaps[1].taken);
        ref_list(row_ptr, 299, 298, 289);
        EXPECT_TRUE(list_equal(snaps[1].pic));
    }
}

// The lines of a line shown in pieces, joined.
static void pieces_joined(size_t from, char *out, size_t size)
{
    size_t n = 0;
    out[0] = '\0';
    for (size_t i = from; i < log_n && i < LOG_MAX; i++) {
        if (strncmp(log_names[i], "line: ", 6) != 0) {
            continue;
        }
        size_t k = strlen(log_names[i] + 6);
        if (n + k + 1 > size) {
            break;
        }
        memcpy(out + n, log_names[i] + 6, k);
        n += k;
        out[n] = '\0';
    }
}

static char joined[2100];

// LS-6 (CP_240 F-1; file_gets' 1999): a 1997-character line then another: 2 rows, row 0's 1997
// characters shown in 17 pieces; a 1998-character line then another: 1 row (the newline read alone
// ends the list), row 0 showing its first 1997; a second line empty: 1 row.
UTEST(log, LS_6_long_and_empty)
{
    for (int k = 0; k < 3; k++) {
        CASE_START("ls6");
        lb_reset();
        if (k < 2) {
            lb_str("D000 OF X:");
            lb_rep('.', 1987);
            if (k == 1) {
                lb_str("Z");
            }
            lb_str("\n");
            lb_line(1);
        } else {
            lb_line(0);
            lb_str("\n");
            lb_line(2);
        }
        ASSERT_TRUE(log_save());
        arrow(1, K_DOWN);
        arrow(2, K_DOWN);
        key(3, K_X);
        run(go_log);
        EXPECT_RUN(0);
        EXPECT_LEFT();
        if (k == 0) {
            EXPECT_EQ(N(18), N(log_n));
            pieces_joined(0, joined, sizeof joined);
            ASSERT_EQ(N(1997 + 20), N(strlen(joined)));
            EXPECT_EQ(0, memcmp(joined, lb, 1997));
            EXPECT_STREQ(wl(0, 1), log_names[17]);
        } else if (k == 1) {
            EXPECT_EQ(N(17), N(log_n));
            pieces_joined(0, joined, sizeof joined);
            ASSERT_EQ(N(1997), N(strlen(joined)));
            EXPECT_EQ(0, memcmp(joined, lb, 1997));
        } else {
            const char *want[1] = {wl(0, 0)};
            EXPECT_TRUE(log_is(want, 1));
        }
    }
}

// LS-7 (CP_240 F-4, F-7; GD:AC-27): P, Enter, the confirm box answered OK; again with NO; then
// Down, X: "box: READY PRINTER." each followed by the confirm box; the screen stays (Down shows
// line 1); CAPLOG.LOG's bytes and both stores' listings unchanged.
UTEST(log, LS_7_print)
{
    CASE_START("ls7");
    lb_reset();
    lb_lines(3);
    ASSERT_TRUE(log_save());
    key(1, K_P);
    key(2, K_ENTER);
    key(3, K_O);
    key(5, K_P);
    key(6, K_ENTER);
    key(7, K_N);
    arrow(9, K_DOWN);
    key(10, K_X);
    run(go_log);
    EXPECT_RUN(0);
    EXPECT_LEFT();
    const char *want[6] = {
        wl(0, 0), "box: READY PRINTER.", "confirm", "box: READY PRINTER.", "confirm", wl(1, 1)};
    EXPECT_TRUE(log_is(want, 6));
    EXPECT_TRUE(log_kept());
    EXPECT_EQ(N(1), N(entries(cur_dir)));
    EXPECT_EQ(N(0), N(entries(sav_dir)));
}

// LS-8 (CP_240 F-4, F-5): DEL ALL at log_depth 0 with OK: CAPLOG.LOG removed and the screen left
// without X, closed as LS-3 (the file closed once: ASan); with NO: kept, the screen stays, X
// leaves; at log_depth 1: "box: MAY NOT DELETE LOG IN MIDDLE OF ENTRY", no confirm box, kept,
// stays.
UTEST(log, LS_8_delete_all)
{
    for (int k = 0; k < 3; k++) {
        CASE_START("ls8");
        lb_reset();
        lb_lines(3);
        ASSERT_TRUE(log_save());
        g_world.game.log_depth = (int16_t)(k == 2 ? 1 : 0);
        key(1, K_D);
        key(2, k == 0 ? K_O : k == 1 ? K_N : K_ENTER);
        arrow(4, K_DOWN);
        key(5, K_X);
        run(go_log);
        EXPECT_RUN(0);
        EXPECT_LEFT();
        if (k == 0) {
            const char *want[2] = {wl(0, 0), "confirm"};
            EXPECT_TRUE(log_is(want, 2));
            EXPECT_FALSE(log_exists());
            EXPECT_EQ(N(0), N(entries(cur_dir)));
        } else {
            const char *want[3] = {
                wl(0, 0), k == 1 ? "confirm" : "box: MAY NOT DELETE LOG IN MIDDLE OF ENTRY",
                wl(2, 1)};
            EXPECT_TRUE(log_is(want, 3));
            EXPECT_TRUE(log_kept());
        }
        g_world.game.log_depth = 0;
    }
}

// LS-9 (CP_240 F-4): 30 lines (factor 2, the knob 0-10): a click on the track below the knob moves
// it by its length, the list follows to row 5 (10 / 2) and its line once (the knob synced to 5 x
// 2); Home: row 0's line; a drag of the knob down 20 px and its release: the list follows to row 9
// (C3's knob_to and scroll), one line at the end (after the release, not per step), the knob synced
// to 9 x 2, the dispatcher reset.
UTEST(log, LS_9_slider)
{
    CASE_START("ls9");
    lb_reset();
    lb_lines(30);
    ASSERT_TRUE(log_save());
    click(1, 0x12D, 0x4E);
    snap(8, 0);
    arrow(9, K_HOME);
    move_to(11, 0x12D, 0x2A);
    button(12, 0, true, 0x12D, 0x2A);
    move_to(17, 0x12D, 0x3E);
    button(21, 0, false, 0x12D, 0x3E);
    snap(24, 1);
    key(25, K_X);
    run(go_log);
    EXPECT_RUN(0);
    EXPECT_LEFT();
    const char *want[4] = {wl(0, 0), wl(1, 5), wl(2, 0), wl(3, 9)};
    EXPECT_TRUE(log_is(want, 4));
    int lines[30];
    for (int j = 0; j < 30; j++) {
        lines[j] = j;
    }
    rows_of_lines(lines, 30);
    static const int16_t current[2] = {5, 9};
    static const int16_t knob[2] = {10, 18};
    for (int i = 0; i < 2; i++) {
        ASSERT_TRUE(snaps[i].taken);
        ref_list(row_ptr, 30, current[i], 0);
        EXPECT_TRUE(list_equal(snaps[i].pic));
        ref_on();
        GADGET list;
        GADGET slider;
        GUI_LIST lr;
        GUI_SLIDER sr;
        ref_gadgets(&list, &lr, &slider, &sr, row_ptr, 30, current[i], 0, knob[i],
                    (int16_t)(knob[i] + 10));
        gui_slider_draw(&slider);
        ref_off();
        EXPECT_TRUE(slider_equal(snaps[i].pic));
    }
}

// LS-10 (CP_240 F-4): Down, then 10 idle passes: Down's line once (no dispatch on idle passes);
// Enter on the list (its result, 3E9h): no line, the screen stays; a double click on row 2: row 2's
// line once.
UTEST(log, LS_10_passes)
{
    CASE_START("ls10");
    lb_reset();
    lb_lines(5);
    ASSERT_TRUE(log_save());
    arrow(1, K_DOWN);
    key(12, K_ENTER);
    dclick(13, 0xB6 + 20, (int16_t)(0x25 + 2 * 8 + 3));
    key(18, K_X);
    run(go_log);
    EXPECT_RUN(0);
    EXPECT_LEFT();
    const char *want[3] = {wl(0, 0), wl(1, 1), wl(2, 2)};
    EXPECT_TRUE(log_is(want, 3));
}

// [DR-1.0.1 #252] LS-17 (CP_240 F-2; GD:PD-20): 300 lines, line 0 longer than the others ("D000
// OF X: T000 TEXT AND MORE"): after the move rows 0 and 1 are both line 0, each shown whole with
// its own length (the lengths moved with the offsets: the audit's CONST-f5583bb2 and DEL-3492496f
// keep line 1's length at row 1, cutting line 0 short).
UTEST(log, LS_17_moved_lengths)
{
    CASE_START("ls17");
    lb_reset();
    lb_str("D000 OF X: T000 TEXT AND MORE\n");
    for (int i = 1; i < 300; i++) {
        lb_line(i);
    }
    ASSERT_TRUE(log_save());
    arrow(1, K_DOWN);
    key(2, K_X);
    run(go_log);
    EXPECT_RUN(2);
    EXPECT_LEFT();
    const char *want[2] = {"line: D000 OF X: T000 TEXT AND MORE",
                           "line: D000 OF X: T000 TEXT AND MORE"};
    EXPECT_TRUE(log_is(want, 2));
}

// [DR-1.0.1 #252] LS-18 (CP_240 F-3): with a tiny font other than the normal one (each advance 5),
// the list of 3 dates is drawn in the normal font, the record's font 1 (the audit's DEL-c3ffcccd
// leaves font 0, the tiny one).
static FONT *f_tiny;

UTEST(log, LS_18_list_font)
{
    CASE_START("ls18");
    if (f_tiny == NULL) {
        size_t size = 98 + (size_t)96 * 6;
        uint8_t *b = calloc(size, 1);
        ASSERT_TRUE(b != NULL);
        memcpy(b, f_log, size);
        for (int i = 0; i < 96; i++) {
            b[2 + i] = 4;
        }
        f_tiny = (FONT *)b;
    }
    lb_reset();
    lb_lines(3);
    ASSERT_TRUE(log_save());
    g_font_tiny = f_tiny;
    snap(1, 0);
    key(2, K_X);
    run(go_log);
    EXPECT_RUN(0);
    static const int lines[3] = {0, 1, 2};
    rows_of_lines(lines, 3);
    ASSERT_TRUE(snaps[0].taken);
    ref_list(row_ptr, 3, 0, 0);
    EXPECT_TRUE(list_equal(snaps[0].pic));
    g_font_tiny = f_log;
}

// [DR-1.0.1 #252] LS-19 (CP_240 F-3; C3's knob_to): 30 lines (LS-9's, the knob 0-10 at row 0): the
// knob pressed and dragged above the track's top, then released: the knob held at the slider's
// minimum 0 (0-10), the list at row 0, which does not change, so no sync follows (the audit's
// CONST-75505b4b holds it at 1: 1-11; a click above the knob is synced back to row 0 either way).
UTEST(log, LS_19_slider_minimum)
{
    CASE_START("ls19");
    lb_reset();
    lb_lines(30);
    ASSERT_TRUE(log_save());
    move_to(1, 0x12D, 0x2A);
    button(2, 0, true, 0x12D, 0x2A);
    move_to(5, 0x12D, 0x20);
    button(8, 0, false, 0x12D, 0x20);
    snap(10, 0);
    key(11, K_X);
    run(go_log);
    EXPECT_RUN(0);
    EXPECT_LEFT();
    int lines[30];
    for (int j = 0; j < 30; j++) {
        lines[j] = j;
    }
    rows_of_lines(lines, 30);
    ASSERT_TRUE(snaps[0].taken);
    ref_list(row_ptr, 30, 0, 0);
    EXPECT_TRUE(list_equal(snaps[0].pic));
    ref_on();
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_gadgets(&list, &lr, &slider, &sr, row_ptr, 30, 0, 0, 0, 10);
    gui_slider_draw(&slider);
    ref_off();
    EXPECT_TRUE(slider_equal(snaps[0].pic));
}

// [DR-1.0.1 #252] LS-20 (CP_240 F-1): the cursor shown once drawn: a present mouse hidden once
// before (count 1) is hidden once after X (the audit's DEL-169a2974 leaves it 2).
UTEST(log, LS_20_hide_count)
{
    CASE_START("ls20");
    lb_reset();
    lb_lines(3);
    ASSERT_TRUE(log_save());
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    key(1, K_X);
    run(go_log);
    EXPECT_RUN(0);
    EXPECT_EQ(N(1), N(g_mouse_hide_count));
    g_mouse_hide_count = 0;
    g_mouse_present = 0;
}

// [DR-1.0.1 #252] LP-2 (CP_240 F-7): "READY PRINTER." is centred unmoved: while it is open the
// dispatcher's bounds are its OK button at (144, 100), C3 gui_box_open's (159 - half + dx) + half
// - 0Fh and (99 - 16h + dy) + 17h for dx = dy = 0 (the audit's CONST-752ab394, CONST-84deeece,
// CONST-db2b0d8a).
static int16_t lp2_bounds[2];
static void lp2_record(void)
{
    lp2_bounds[0] = g_gui_bounds_x1;
    lp2_bounds[1] = g_gui_bounds_y1;
}

UTEST(log, LP_2_print_box_centred)
{
    CASE_START("lp2");
    lb_reset();
    lb_lines(3);
    ASSERT_TRUE(log_save());
    lp2_bounds[0] = lp2_bounds[1] = -1;
    key(1, K_P);
    call_at(2, lp2_record);
    key(2, K_ENTER);
    key(3, K_N);
    key(5, K_X);
    run(go_log);
    EXPECT_RUN(0);
    EXPECT_EQ(N(144), N(lp2_bounds[0]));
    EXPECT_EQ(N(100), N(lp2_bounds[1]));
}

// LS-11 (CP_240 F-4): ESC; a right release; a click on E^XIT: each left as X.
UTEST(log, LS_11_leave)
{
    for (int k = 0; k < 3; k++) {
        CASE_START("ls11");
        lb_reset();
        lb_lines(3);
        ASSERT_TRUE(log_save());
        if (k == 0) {
            key(1, K_ESC);
        } else if (k == 1) {
            right_click(1);
        } else {
            click(1, 0x10E + 20, 0x7D + 7);
        }
        run(go_log);
        EXPECT_RUN(0);
        EXPECT_LEFT();
        const char *want[1] = {wl(0, 0)};
        EXPECT_TRUE(log_is(want, 1));
        EXPECT_TRUE(log_kept());
    }
}

// LS-12 (TA-1.0.1.3 Q-4 as TA-1.0.1.8 §11 answers it): 299 rows (factor 3, the fine path): a click
// on the track below the knob moves it to 10-20 and the list to row 30 (3 x 10, three pages), its
// line, the knob synced to 30 / 3.
UTEST(log, LS_12_fine_path)
{
    CASE_START("ls12");
    lb_reset();
    lb_lines(299);
    ASSERT_TRUE(log_save());
    click(1, 0x12D, 0x60);
    snap(4, 0);
    key(5, K_X);
    run(go_log);
    EXPECT_RUN(0);
    EXPECT_LEFT();
    const char *want[2] = {wl(0, 0), wl(1, 30)};
    EXPECT_TRUE(log_is(want, 2));
    ASSERT_TRUE(snaps[0].taken);
    ref_on();
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_gadgets(&list, &lr, &slider, &sr, NULL, 0, 0, 0, 10, 20);
    gui_slider_draw(&slider);
    ref_off();
    EXPECT_TRUE(slider_equal(snaps[0].pic));
}

// LY-1 (TA-1.0.1.8 AD-18; CP_240 F-10): a save-under record and saving 1 before LS-3's run: while
// open the stack is empty and saving 0.
UTEST(log, LY_1_no_layer)
{
    CASE_START("ly1");
    lb_reset();
    lb_lines(3);
    ASSERT_TRUE(log_save());
    RECT r = {0x10, 0x98, 0x17, 0x9F};
    g_drawbuf_erase_enabled = 1;
    drawbuf_erase_save(&r);
    ASSERT_EQ(N(1), N(tgt->n_erase));
    snap(1, 0);
    key(2, K_ESC);
    run(go_log);
    EXPECT_TRUE(R.opened);
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0), N(snaps[0].n_erase));
    EXPECT_EQ(N(0), N(snaps[0].erase_enabled));
}

// ------------------------------------------------------------------- LE: log_entry_show

static FILEOBJ *le_f;
static char le_buf[0x7D0];

// The plain engine with lb as CAPLOG.LOG, opened "r"; the window's line 2 and last line 4.
static bool le_start(const char *leaf)
{
    if (!plain_start(leaf) || !log_save()) {
        return false;
    }
    le_f = file_open("caplog.log", "r");
    memset(le_buf, 0xEE, sizeof le_buf);
    g_textwin_line = 2;
    g_textwin_last_line = 4;
    log_n = 0;
    return le_f != NULL;
}

static void le_show(int16_t len, int32_t pos)
{
    size_t live = mem_test_live();
    log_entry_show(le_f, len, pos, le_buf);
    R.live = (long long)mem_test_live() - (long long)live;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "log: %s\n", log_names[i]);
    }
}

static void le_end(void)
{
    file_close(le_f);
    le_f = NULL;
}

// The window's state after a shown line of k pieces: cleared to line 0 with the last 6, k lines.
#define EXPECT_WINDOW(k)                                                                           \
    do {                                                                                           \
        EXPECT_EQ(N(k), N(g_textwin_line));                                                        \
        EXPECT_EQ(N(6), N(g_textwin_last_line));                                                   \
    } while (0)

// Whether the picture holds colour c in the rectangle.
static bool holds(const uint8_t *pic, int x1, int y1, int x2, int y2, uint8_t c)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (pic[y * W + x] == c) {
                return true;
            }
        }
    }
    return false;
}

// LE-1 (CP_240 F-6): the second of two lines at its position: the window cleared (last 6), one
// line, its text without the newline, in 0Fh at (11, 150); buf[len - 1] NUL.
UTEST(log, LE_1_line)
{
    lb_reset();
    lb_lines(2);
    ASSERT_TRUE(le_start("le1"));
    le_show(21, 21);
    const char *want[1] = {wl(0, 1)};
    EXPECT_TRUE(log_is(want, 1));
    EXPECT_WINDOW(1);
    EXPECT_EQ(N(0), N(le_buf[20]));
    EXPECT_EQ(0, memcmp(le_buf, lb + 21, 20));
    EXPECT_TRUE(holds(tgt->bits, 11, 150, 11 + 4 * 20, 155, 0x0F));
    EXPECT_FALSE(holds(tgt->bits, 11, 156, 311, 192, 0x0F));
    le_end();
}

// LE-2 (CP_240 F-6): 119, 120, 121 '.' (2 px): one line of 119; of 120; 120 then 1.
UTEST(log, LE_2_piece_length)
{
    static const int ns[3] = {119, 120, 121};
    for (int k = 0; k < 3; k++) {
        lb_reset();
        lb_rep('.', (size_t)ns[k]);
        lb_str("\n");
        ASSERT_TRUE(le_start("le2"));
        le_show((int16_t)(ns[k] + 1), 0);
        int pieces = ns[k] > 120 ? 2 : 1;
        EXPECT_EQ(N(pieces), N(log_n));
        EXPECT_WINDOW(pieces);
        ASSERT_GE(N(log_n), N(1));
        EXPECT_EQ(N(6 + (ns[k] > 120 ? 120 : ns[k])), N(strlen(log_names[0])));
        if (pieces == 2) {
            EXPECT_STREQ("line: .", log_names[1]);
        }
        le_end();
    }
}

// LE-3 (CP_240 F-6): a 75-character piece of 300 px with spaces is printed whole; with one 'A' a
// '#' (301 px) it is cut at its last space, the rest next.
UTEST(log, LE_3_width)
{
    for (int k = 0; k < 2; k++) {
        lb_reset();
        for (int i = 0; i < 7; i++) {
            lb_str("AAAAAAAAA ");
        }
        lb_str(k == 0 ? "AAAAA" : "AA#AA");
        lb_str("\n");
        ASSERT_TRUE(le_start("le3"));
        le_show(76, 0);
        if (k == 0) {
            ASSERT_EQ(N(1), N(log_n));
            EXPECT_EQ(N(6 + 75), N(strlen(log_names[0])));
            EXPECT_EQ(0, memcmp(log_names[0] + 6, lb, 75));
        } else {
            ASSERT_EQ(N(2), N(log_n));
            EXPECT_EQ(N(6 + 69), N(strlen(log_names[0])));
            EXPECT_EQ(0, memcmp(log_names[0] + 6, lb, 69));
            EXPECT_STREQ("line: AA#AA", log_names[1]);
        }
        le_end();
    }
}

// LE-4 (CP_240 F-6): 75 'A' (300 px), then one space and BBBB: the cut walks back over BBBB, the
// next piece is "BBBB" after the skipped space; with two spaces the first cut ends on the second
// space, the second cut on the first, and the next piece starts with the second space.
UTEST(log, LE_4_spaces)
{
    for (int k = 0; k < 2; k++) {
        lb_reset();
        lb_rep('A', 75);
        lb_str(k == 0 ? " BBBB\n" : "  BBBB\n");
        ASSERT_TRUE(le_start("le4"));
        le_show((int16_t)(k == 0 ? 81 : 82), 0);
        ASSERT_EQ(N(2), N(log_n));
        EXPECT_EQ(N(6 + 75), N(strlen(log_names[0])));
        EXPECT_STREQ(k == 0 ? "line: BBBB" : "line:  BBBB", log_names[1]);
        le_end();
    }
}

// LE-5 (CP_240 F-6): a 250-character line of 4-letter words (each a letter of its own): four
// pieces of 74, 74, 74 and 25 characters, which, rejoined with the three skipped spaces, are the
// line.
UTEST(log, LE_5_words)
{
    lb_reset();
    for (int i = 0; i < 50; i++) {
        char w[6];
        memset(w, 'A' + i % 26, 4);
        w[4] = ' ';
        w[5] = '\0';
        lb_str(w);
    }
    lb_str("\n");
    ASSERT_TRUE(le_start("le5"));
    le_show(251, 0);
    ASSERT_EQ(N(4), N(log_n));
    static const size_t lens[4] = {74, 74, 74, 25};
    char back[260];
    size_t n = 0;
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(N(6 + lens[i]), N(strlen(log_names[i])));
        if (i > 0) {
            back[n++] = ' ';
        }
        memcpy(back + n, log_names[i] + 6, strlen(log_names[i] + 6));
        n += strlen(log_names[i] + 6);
    }
    ASSERT_EQ(N(250), N(n));
    EXPECT_EQ(0, memcmp(back, lb, 250));
    le_end();
}

// LE-6 (CP_240 F-6): " " and 75 'A' (304 px): the walk stops at the first character, a space:
// "" first, then the 75 'A'.
UTEST(log, LE_6_leading_space)
{
    lb_reset();
    lb_str(" ");
    lb_rep('A', 75);
    lb_str("\n");
    ASSERT_TRUE(le_start("le6"));
    le_show(77, 0);
    ASSERT_EQ(N(2), N(log_n));
    EXPECT_STREQ("line: ", log_names[0]);
    EXPECT_EQ(N(6 + 75), N(strlen(log_names[1])));
    le_end();
}

// LE-7 (CP_240 F-6): len 1: the window cleared and presented, no line.
UTEST(log, LE_7_len_1)
{
    lb_reset();
    lb_line(0);
    lb_str("\n");
    ASSERT_TRUE(le_start("le7"));
    le_show(1, 21);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_WINDOW(0);
    EXPECT_EQ(N(0), N(le_buf[0]));
    le_end();
}

// LE-8 (CP_240 F-6, F-11): a 70,000-byte file, the line at 69,990: that line (the 32-bit position).
UTEST(log, LE_8_far)
{
    lb_reset();
    for (int i = 0; i < 699; i++) {
        lb_rep((char)('a' + i % 26), 99);
        lb_str("\n");
    }
    lb_rep('.', 90);
    lb_str("TAIL LINE\n");
    ASSERT_EQ(N(70000), N(lb_n));
    ASSERT_TRUE(le_start("le8"));
    le_show(10, 69990);
    const char *want[1] = {"line: TAIL LINE"};
    EXPECT_TRUE(log_is(want, 1));
    le_end();
}

// LE-9 (CP_240 F-6, F-8 (c)): len 2000, a 2,000-byte line of words ending in 'Z': its first 1999
// characters in 17 pieces.
UTEST(log, LE_9_len_2000)
{
    lb_reset();
    for (int i = 0; i < 200; i++) {
        lb_str(".........");
        lb_str(i == 199 ? "Z" : " ");
    }
    ASSERT_EQ(N(2000), N(lb_n));
    ASSERT_TRUE(le_start("le9"));
    le_show(2000, 0);
    EXPECT_EQ(N(17), N(log_n));
    pieces_joined(0, joined, sizeof joined);
    ASSERT_EQ(N(1999), N(strlen(joined)));
    EXPECT_EQ(0, memcmp(joined, lb, 1999));
    le_end();
}

// ------------------------------------------------------------------------ LP: log_print

static void go_print(void) { log_print(le_f); }

// LP-1 (CP_240 F-7; TA-1.0.1.8 AD-12; GD:RL-16, AC-27): log_print(f), f at position 5, answered OK
// and NO: "box: READY PRINTER.", then the confirm box; nothing else; f still at 5, CAPLOG.LOG and
// both stores' listings unchanged.
UTEST(log, LP_1_print)
{
    for (int k = 0; k < 2; k++) {
        lb_reset();
        lb_lines(3);
        ASSERT_TRUE(le_start("lp1"));
        ASSERT_EQ(N(0), N(file_seek(le_f, 5, 0)));
        key(1, K_ENTER);
        key(2, k == 0 ? K_O : K_N);
        run(go_print);
        EXPECT_RUN(0);
        static const char *const want[2] = {"box: READY PRINTER.", "confirm"};
        EXPECT_TRUE(LOG_IS(want));
        EXPECT_EQ(N(5), N(file_tell(le_f)));
        le_end();
        EXPECT_TRUE(log_kept());
        EXPECT_EQ(N(1), N(entries(cur_dir)));
        EXPECT_EQ(N(0), N(entries(sav_dir)));
    }
}

// ------------------------------------------------------------------------------- the trace

#ifdef SJPORT_TRACE

// Run 0's row of the function: its calls and rank (false when absent).
static bool trace_row(const char *text, const char *name, long *calls, long *rank)
{
    char head[96];
    snprintf(head, sizeof head, "0\tSF3\t%s\t", name);
    for (const char *at = strstr(text, head); at != NULL; at = strstr(at + 1, head)) {
        if (at == text || at[-1] == '\n') {
            return sscanf(at + strlen(head), "%ld\t%ld", calls, rank) == 2;
        }
    }
    return false;
}

// TRC-1 (REQ-1.0.1 NFR-2; GD:Q-15): 3 lines, Down, P, Enter, Enter, X: functions.tsv log_screen,
// log_entry_show (2 calls), log_print in first-call order (SJ_TRACE_FN first in each),
// gui_message_box and gui_confirm_box after log_print; rand.tsv no draw row.
UTEST(log, TRC_1_trace)
{
    CASE_START("trc1");
    lb_reset();
    lb_lines(3);
    ASSERT_TRUE(log_save());
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trc1/trace", SCRATCH);
    ASSERT_TRUE(host_remove_tree(dir) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    arrow(1, K_DOWN);
    key(2, K_P);
    key(3, K_ENTER);
    key(4, K_ENTER);
    key(5, K_X);
    run(go_log);
    ASSERT_TRUE(trace_finish());
    EXPECT_RUN(0);
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[5] = {"log_screen", "log_entry_show", "log_print",
                                         "gui_message_box", "gui_confirm_box"};
    long calls = 0;
    long rank[5] = {0};
    for (int i = 0; i < 5; i++) {
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank[i]));
        EXPECT_EQ(N(i == 1 ? 2 : 1), N(calls));
        if (i > 0) {
            EXPECT_LT(N(rank[i - 1]), N(rank[i]));
        }
    }
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(strstr(text, "\tdraw\t") == NULL);
    host_free(text);
}

#endif

#else

// --------------------------------------------------- suite log_exit: one process for each case

// The marker proves the case ran to this point, whatever the exit code says.
static void mark(const char *id)
{
    fprintf(stderr, "%s ok\n", id);
    fflush(stderr);
}

// After a call that must have been fatal.
static void fatal_returned(void)
{
    fprintf(stderr, "returned\n");
    fflush(stderr);
    exit(99);
}

// No installation: the engine and the screen, the current game SCRATCH/<leaf> holding lb.
static void plain_begin(const char *leaf)
{
    if (!engine_start(NULL) || !screen_ready() || !place(leaf) || !log_save()) {
        exit(98);
    }
}

// ESC pushed before the call.
static void esc_pushed(void)
{
    HostInput make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
    if (!host_push_input(&make) || !host_push_input(&brk)) {
        exit(98);
    }
}

// X-1 (AD-17 (a)): a scratch installation SCRATCH/x1/inst whose LOG.BTN is empty (one bare
// control, no button), with a synthetic OPSF.MSH (150 x 143, unpacked) for the panel; 3 lines.
UTEST(log_exit, X_1_log_bare)
{
    (void)utest_result;
    lb_reset();
    lb_lines(3);
    plain_begin("x1");
    char root[PATH_LEN];
    char path[PATH_LEN];
    snprintf(root, sizeof root, "%s/x1/inst", SCRATCH);
    if (!host_remove_tree(root) || !host_make_dirs(root)) {
        exit(98);
    }
    static uint8_t opsf[9 + 150 * 143];
    memset(opsf, 0, sizeof opsf);
    opsf[4] = 150;
    opsf[6] = 143;
    snprintf(path, sizeof path, "%s/OPSF.MSH", root);
    if (!host_save_file(path, opsf, sizeof opsf)) {
        exit(98);
    }
    snprintf(path, sizeof path, "%s/LOG.BTN", root);
    if (!host_save_file(path, opsf, 0) || !content_set_installation(root)) {
        exit(98);
    }
    mark("X-1");
    log_screen();
    fatal_returned();
}

// X-2 (AD-17 (a)): no panel button at the close (ESC); the sandbox, 3 lines.
UTEST(log_exit, X_2_no_panel)
{
    (void)utest_result;
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    lb_reset();
    lb_lines(3);
    if (!sandbox_setup(NULL) || !place("x2") || !log_save()) {
        exit(98);
    }
    g_panel_last_button = NULL;
    esc_pushed();
    mark("X-2");
    log_screen();
    fatal_returned();
}

// X-3 (AD-17 (d)): CAPLOG.LOG "\n" and a line: no row from a non-empty file, before any draw.
UTEST(log_exit, X_3_first_line_empty)
{
    (void)utest_result;
    lb_reset();
    lb_str("\nD001 OF X: T001 TEXT\n");
    plain_begin("x3");
    mark("X-3");
    log_screen();
    fatal_returned();
}

// X-4, X-5 (AD-17 (c)): len 0 and 2001, before the seek.
UTEST(log_exit, X_4_len_0)
{
    (void)utest_result;
    static char buf[0x7D0];
    lb_reset();
    lb_lines(3);
    plain_begin("x4");
    mark("X-4");
    log_entry_show(NULL, 0, 0, buf);
    fatal_returned();
}

UTEST(log_exit, X_5_len_2001)
{
    (void)utest_result;
    static char buf[0x7D0 + 16];
    lb_reset();
    lb_lines(3);
    plain_begin("x5");
    mark("X-5");
    log_entry_show(NULL, 2001, 0, buf);
    fatal_returned();
}

// X-6 (AD-17 (e)): a first piece of 76 'A' (304 px) without a space.
UTEST(log_exit, X_6_first_piece)
{
    (void)utest_result;
    static char buf[0x7D0];
    lb_reset();
    lb_rep('A', 76);
    lb_str("\n");
    plain_begin("x6");
    FILEOBJ *f = file_open("caplog.log", "r");
    if (f == NULL) {
        exit(98);
    }
    mark("X-6");
    log_entry_show(f, 77, 0, buf);
    fatal_returned();
}

// X-7 (AD-17 (e)): "A ", then 120 'A': the second piece, 120 'A', has no space past 300 px.
UTEST(log_exit, X_7_later_piece)
{
    (void)utest_result;
    static char buf[0x7D0];
    lb_reset();
    lb_str("A ");
    lb_rep('A', 120);
    lb_str("\n");
    plain_begin("x7");
    FILEOBJ *f = file_open("caplog.log", "r");
    if (f == NULL) {
        exit(98);
    }
    mark("X-7");
    log_entry_show(f, 123, 0, buf);
    fatal_returned();
}

// X-8, X-9 (CP_240 F-1): the buffer's allocation (log_screen's first) failing: error_exit(0BFh);
// the first date block's (its second): error_exit(0C8h).
UTEST(log_exit, X_8_buffer)
{
    (void)utest_result;
    lb_reset();
    lb_lines(3);
    plain_begin("x8");
    mem_test_fail_alloc(1);
    mark("X-8");
    log_screen();
    fatal_returned();
}

UTEST(log_exit, X_9_date_block)
{
    (void)utest_result;
    lb_reset();
    lb_lines(3);
    plain_begin("x9");
    mem_test_fail_alloc(2);
    mark("X-9");
    log_screen();
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_log: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
