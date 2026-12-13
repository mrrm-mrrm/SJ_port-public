// [DR-1.0.1 #342] space.loot (TA-1.0.1.11 §4.5, §8, AD-9, AD-12, AD-13; GD-1.0.1 PD-5, PD-47,
// PD-54, PD-86, RL-1, RL-4, RL-8, RL-22, AC-21, AC-32, §13; coding plan CP_342 §4): game/space's
// loot_enemy_ship, loot_take_ship and loot_helm_offer (SJ_decomp src/sf3/OVL32.c 257-312 and
// 1054-1420; SF3's disassembly, linear 726EB-727E2, 73A52-73DFA, 73DFB-74221; docs/game/
// sf3-outcomes.md "Loot", "Quirks"; CP_342 F-1 to F-15's readings and SF3.bin's strings written in
// as literals).
//
// The harness (space.parley's): every module the three touch at its program image, in virtual time
// on a fixed clock; the identity font (height 6, advance 4) for every font; GUI colours
// 11h/22h/33h; a 320 x 200 target with update records and an erase buffer, filled with a pattern;
// g_rand's seed fixed and difficulty 1; save_op_buffer a static 22,000-byte block of EEh
// ([maintenance #389] no hook). One ordered log: the time observer logs "ask: <g_sprintf_buf>" at
// each confirm box's first sight (its buttons' bounds 7Fh, 64h) and answers it a step later from
// the case's script (y Enter, n ESC; ESC once the script is spent), and presses Enter at every
// other step for the message boxes and the briefing; the subscriber logs "box: <text>", "line:
// <text>" (with its colour) and "log: <text>". Every case asserts the erase stack's depth
// unchanged.
//
// Fixture L: ours (A) and the enemy's (B) ships from two byte patterns that differ in every byte,
// then A: picture 0, party 12345678h, weapons 11110000h, type 5, crew 33, tonnage 30, helm 3, cargo
// capacity 1, every slot empty; B: picture 11, party 0, weapons 22220000h, helm 2, air 10 of
// quality 0, crew_min 3, tonnage 50, maneuver_base 2, unknown_196 0, only slot 0 filled (item 5,
// crew 2); neither weapons_items set. The two weapon arrays distinct ITEM patterns, the counts 3
// and 7; the officers' hp 10 + i, the captain "KARA", a helmsman of level 14, crew_alive 20;
// crew_hp[0..9] 0 and crew_hp[10..119] 200 + i; the date day 100 of 1371, the air's 1111h; the
// sprite size 7777h. SCRATCH/<leaf>/current holds DEFAULT.CRW (count 1, one sailor of hp 5) and
// DEFAULT.PIM (10 x 16 zero items). Base E adds: story stage 0, kind 5, enemy type 10 with helm 0,
// combat_state 2, not docking, no mission encounter; nine mem_alloc'd blocks as the images; no
// DEFAULT.CRG (A's free space 1); flags 80h, intent 3, ram_order 1, both speeds 7, the enemy table
// all 7777h.
//
// The (S) rows need the sandbox (SJPORT_GAME_DIR, read at run time: OPSF, MISS6, ITEMS.ITM,
// SHP0S0-8, CITADEL; skipped without it): its installation, lib_init(3) and shutdown_init first.
// Expected values are the fixture's bytes, the row's literals and the sandbox's own ITEMS.ITM
// record; nothing expected is computed by src/.
//
// Built a second time with SPACE_LOOT_EXITS as test_space_loot_exits with its own scratch folder,
// whose loot_exit cases end the process (CTest runs each through tests/app/expect_exit.cmake): each
// writes "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it; a sandbox
// case without SJPORT_GAME_DIR prints "SKIPPED: SJPORT_GAME_DIR is not set" and exits 0. main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #343] T-2.2's three (coding plan CP_343 §4, D-8; TA-1.0.1.11 §4.5, AD-10, AD-12,
// AD-13; GD-1.0.1 PD-42, PD-56, PD-57, PD-82, PD-94, PD-96, AC-30, AC-31, AC-32; SJ_decomp
// src/sf3/OVL32.c 302-1052): loot_weapons_pick, loot_cargo_pick and loot_gold_and_items are ported,
// so the hook sees no stub. Install I: every case that is not (S) runs on SCRATCH/<leaf>/inst,
// whose ART holds SWGET.BTN (EXIT 14h 'X' and TAKE 15h 'T' at the shipped file's places, BTN.md),
// ITEMS.ITM of 123 records (record k patterned, id field k, name "N<k>", generic "G<k>") and a
// 2 x 2 OPSF.MSH for button_panel_redraw. Every case that loots has a panel button whose next is a
// sentinel button at (10, 150) 30 x 12. The observer also sees a list screen (passthrough 7 with
// the dispatcher's bounds at (B6h, 25h)): at first sight it logs "list: <g_sprintf_buf>" for GET
// CARGO, else "list: weapons", then plays the case's script for that screen a key a step (x EXIT,
// t TAKE, e ESC, r a right click, d Down, n End, s Space, k a snapshot of the target), ESC once
// the script is spent; while passthrough is 7 it presses Enter only for a message box (bounds 90h,
// 64h), and ESC after 30 idle steps so that no case hangs. The references are space.shipmenu's
// WEAPON STATUS list and slider (both loot lists have its box), GET CARGO's markable with its marks
// and, for an empty hold, colour 1 (GD:PD-96). tail(seed, difficulty) is the gold and the items'
// expected log, from the test's own generator and the installation's ITEMS.ITM as the test reads
// it. Base E adds Install I and the panel; its GET CARGO is an empty hold's.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook function goes with its action pointer; the log stays with
// its other writers. The paragraphs above that name the hook or a stub describe the file before
// #389.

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
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/world/world.h"
#include "host/host.h"
#include "persist/persist_test.h"

#include <setjmp.h>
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

// CP_342 F-11's op area and its buffer; the fixture's numbers (the header's).
enum {
    OP_X1 = 0xAB,
    OP_Y1 = 4,
    OP_W = 149,
    OP_H = 143,
    SAVE_OP = 22000,
    OFFICERS = 10,
    PIM_BYTES = OFFICERS * 16 * ITEM_SIZE,
    CRW_MAX = 110,
    YEAR = 1371,
    DAY = 100,
    AIR_DATE = 0x1111,
    SIZE_BEFORE = 0x7777,
    TABLE_BEFORE = 0x7777,
    SPACE_BEFORE = 4000
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 32, LOG_NAME = 200, NO_COLOR = -1 };

static char log_names[LOG_MAX][LOG_NAME];
static int log_colors[LOG_MAX];
static size_t log_n;

static void log_add(const char *text, int color)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
        log_colors[log_n] = color;
    }
    log_n++;
}

// LX-5, LX-6: the allocation to fail, armed at the first EV_LOG_APPEND (0: none).
static int fail_at_log;

// The subscriber: each printed line with its colour, each box's text, each log append's text.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->text == NULL) {
        return;
    }
    if (ev->kind == EV_TEXT_LINE) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_add(line, g_gfx_color & 0xFF);
    } else if (ev->kind == EV_MESSAGE_BOX) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line, NO_COLOR);
    } else if (ev->kind == EV_LOG_APPEND) {
        snprintf(line, sizeof line, "log: %s", ev->text);
        log_add(line, NO_COLOR);
        if (fail_at_log > 0) {
            mem_test_fail_alloc(fail_at_log);
            fail_at_log = 0;
        }
    }
}

// ------------------------------------------------------------------------- the time observer

static DRAWBUF *tgt;

#define MS 1000000ULL
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

// Set-1 make codes of the keys the observer presses (Down and End extended).
// [DR-1.0.1 #343] X, T, Space, Down and End for the list screens (CP_343 §4).
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_X = 0x2D,
    K_T = 0x14,
    K_SPACE = 0x39,
    K_DOWN = 0x50,
    K_END = 0x4F
};

// The case's answers, in order ('y' yes, else no), and the observer's state.
static char script[16];
static size_t script_i;
static bool ask_up;
static uint64_t ask_at, next_press;

static void say(const char *answers)
{
    snprintf(script, sizeof script, "%s", answers);
    script_i = 0;
}

// A confirm box's buttons reset the dispatcher's bounds to (7Fh, 64h); a message box's are
// (90h, 64h). The bounds outlive the box, so the observer clears them at its answer.
static bool confirm_up(void) { return g_gui_bounds_x1 == 0x7F && g_gui_bounds_y1 == 0x64; }

static void key_ext(uint8_t scan, bool extended)
{
    HostInput make = {HOST_KEY, scan, extended, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, extended, false, 0, 0, 0, 0};
    (void)host_push_input(&make);
    (void)host_push_input(&brk);
}

static void key_push(uint8_t scan) { key_ext(scan, false); }

// [DR-1.0.1 #343] The list screens (CP_343 §4): each screen's script, in the order the screens
// come; the screen up, its key index and next step; the snapshots its k keys took; the last step
// anything happened while passthrough was 7.
enum { LIST_SCREENS = 2, LIST_SCRIPT = 40, SNAPS = 4 };
static char list_script[LIST_SCREENS][LIST_SCRIPT];
static int list_screen;
static bool list_up;
static size_t list_i;
static uint64_t list_next, idle_from;
static uint8_t snaps[SNAPS][W * H];
static uint8_t shown[SNAPS][W * H]; // [DR-1.0.1 #351] the presented screen at each k
static int snap_n;
// [DR-1.0.1 #351] The F key: an ESC every 10 ms until esc_until.
static uint64_t esc_until, esc_next;

static void lists_say(const char *first, const char *second)
{
    snprintf(list_script[0], LIST_SCRIPT, "%s", first);
    snprintf(list_script[1], LIST_SCRIPT, "%s", second);
}

static bool list_seen(void)
{
    return kbd_set_passthrough(-1) == 7 && g_gui_bounds_x1 == 0xB6 && g_gui_bounds_y1 == 0x25;
}

static bool msg_up(void) { return g_gui_bounds_x1 == 0x90 && g_gui_bounds_y1 == 0x64; }

static void right_click(void)
{
    HostInput down = {HOST_MOUSE_BUTTON, 0, false, true, 1, 0x60, 0xA0, 0};
    HostInput up = {HOST_MOUSE_BUTTON, 0, false, false, 1, 0x60, 0xA0, 0};
    (void)host_push_input(&down);
    (void)host_push_input(&up);
}

// [DR-1.0.1 #351] The left button, down or up, at (12Dh, y): the slider's middle column.
static void slider_button(bool down, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, 0, 0x12D, y, 0};
    (void)host_push_input(&in);
}

// One key of the list screen's script (ESC once it is spent); true when it ends the screen.
// [DR-1.0.1 #351] The slider: P a press on the knob at the track's start, B one 41 rows down the
// track, M the mouse moved 72 rows down it, U a release where the mouse is, F an ESC every 10 ms
// for five steps, '.' nothing.
static bool list_key(void)
{
    const char *s = list_screen < LIST_SCREENS ? list_script[list_screen] : "";
    char c = list_i < strlen(s) ? s[list_i] : 'e';
    list_i++;
    switch (c) {
    case 'x':
        key_push(K_X);
        return true;
    case 't':
        key_push(K_T);
        return true;
    case 'r':
        right_click();
        return true;
    case 'd':
        key_ext(K_DOWN, true);
        return false;
    case 'n':
        key_ext(K_END, true);
        return false;
    case 's':
        key_push(K_SPACE);
        return false;
    case 'k':
        if (snap_n < SNAPS) {
            memcpy(snaps[snap_n], tgt->bits, sizeof snaps[snap_n]);
            memcpy(shown[snap_n], g_screen, sizeof shown[snap_n]); // [DR-1.0.1 #351]
        }
        snap_n++;
        return false;
    // [DR-1.0.1 #351] The slider's keys.
    case 'P':
        slider_button(true, 0x27);
        return false;
    case 'B':
        slider_button(true, 0x4E);
        return false;
    case 'M': {
        HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, 0x12D, 0x6D, 0};
        (void)host_push_input(&in);
        return false;
    }
    case 'U':
        slider_button(false, g_mouse_y);
        return false;
    case 'F':
        esc_until = list_next + STEP(4);
        return false;
    case '.':
        return false;
    default:
        key_push(K_ESC);
        return true;
    }
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!ask_up && confirm_up()) {
        char line[LOG_NAME];
        snprintf(line, sizeof line, "ask: %s", g_sprintf_buf);
        log_add(line, NO_COLOR);
        ask_up = true;
        ask_at = now;
    }
    if (ask_up) {
        if (now >= ask_at + STEP(1)) {
            bool yes = script_i < strlen(script) && script[script_i] == 'y';
            script_i++;
            key_push(yes ? K_ENTER : K_ESC);
            ask_up = false;
            g_gui_bounds_x1 = 0;
            next_press = now + STEP(1);
        }
        return;
    }
    // [DR-1.0.1 #343] A list screen (CP_343 §4): logged at first sight, then its script.
    if (!list_up && list_seen()) {
        char line[LOG_NAME];
        snprintf(line, sizeof line, "list: %s",
                 strncmp(g_sprintf_buf, "GET CARGO", 9) == 0 ? g_sprintf_buf : "weapons");
        log_add(line, NO_COLOR);
        list_up = true;
        list_i = 0;
        list_next = now + STEP(1);
    }
    if (list_up) {
        idle_from = now;
        if (now < esc_until && now >= esc_next) { // [DR-1.0.1 #351]
            key_push(K_ESC);
            esc_next = now + 10 * MS;
        }
        if (now >= list_next) {
            list_next = now + STEP(1);
            if (list_key()) {
                list_up = false;
                list_screen++;
                g_gui_bounds_x1 = 0;
                next_press = now + STEP(1);
            }
        }
        return;
    }
    // [DR-1.0.1 #343] Inside a list screen but off its list: Enter for a message box alone, ESC
    // after 30 idle steps.
    if (kbd_set_passthrough(-1) == 7) {
        if (msg_up() && now >= next_press) {
            key_push(K_ENTER);
            g_gui_bounds_x1 = 0;
            next_press = now + STEP(1);
            idle_from = now;
        } else if (now >= idle_from + STEP(30)) {
            key_push(K_ESC);
            idle_from = now;
        }
        return;
    }
    idle_from = now;
    if (now >= next_press) {
        key_push(K_ENTER);
        next_press = now + STEP(1);
    }
}

// ------------------------------------------------------------------------------ the start

static FONT *f_four;
static uint8_t save_op[SAVE_OP];

// The identity font (gui.controls): a glyph's rows are its character's code, the space blank.
static FONT *font_make(uint8_t height, uint8_t advance)
{
    size_t size = 98 + (size_t)96 * height;
    uint8_t *b = calloc(size, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = height;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = (uint8_t)(advance - 1);
        for (int r = 0; r < height && i > 0; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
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

// The modules the three touch at their program image, virtual time at 0 on the fixed clock with
// the observer, the log empty, no places. [maintenance #389]
static bool engine_start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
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
    persist_test_fail_at(0, 0);
    events_subscribe(on_event, NULL);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    fail_at_log = 0;
    say("");
    ask_up = false;
    ask_at = 0;
    next_press = 0;
    lists_say("", ""); // [DR-1.0.1 #343]
    list_screen = 0;
    list_up = false;
    list_i = 0;
    list_next = 0;
    idle_from = 0;
    snap_n = 0;
    esc_until = 0; // [DR-1.0.1 #351]
    esc_next = 0;
    return true;
}

// The target current with its erase stack and the pattern, the identity font, the colours.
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
    if (f_four == NULL) {
        f_four = font_make(6, 4);
    }
    g_font = f_four;
    g_font_tiny = f_four;
    g_font_normal = f_four;
    g_font_large = f_four;
    g_gui_color_light = LIGHT;
    g_gui_color_face = FACE;
    g_gui_color_dark = DARK;
    return true;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static char cur[PATH_LEN], sav[PATH_LEN];
static char root_dir[PATH_LEN]; // [DR-1.0.1 #343] SCRATCH/<leaf>

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

// SCRATCH/<leaf>/current (and save) fresh as the current game.
static bool place(const char *leaf)
{
    char root[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(root_dir, sizeof root_dir, "%s", root); // [DR-1.0.1 #343]
    snprintf(cur, sizeof cur, "%s/current", root);
    snprintf(sav, sizeof sav, "%s/save", root);
    if (!host_remove_tree(root) || !host_make_dirs(cur) || !host_make_dirs(sav)) {
        return false;
    }
    FilesPlaces p = {.save_folder = sav, .current_folder = cur};
    files_set_places(&p);
    return true;
}

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

// DEFAULT.CRW: count n, record r zero but its hp (+08) hp[r].
static bool crw_put(const int16_t *hp, int n)
{
    static uint8_t b[2 + CRW_MAX * CHARACTER_SIZE];
    size_t len = 2 + (size_t)n * CHARACTER_SIZE;
    memset(b, 0, len);
    put16(b, n);
    for (int r = 0; r < n; r++) {
        put16(b + 2 + (size_t)r * CHARACTER_SIZE + 8, hp[r]);
    }
    return put(cur, "DEFAULT.CRW", b, len);
}

// ------------------------------------------------- [DR-1.0.1 #343] Install I and the panel

enum { ITEMS_N = 123 };
static char art[PATH_LEN];
#ifndef SPACE_LOOT_EXITS
// The case's installation the sandbox's (begin's); the in-process checks read it.
static bool sandboxed;
#endif
static uint8_t items_itm[ITEMS_N * ITEM_SIZE];

static bool inst_put(const char *name, const void *bytes, size_t n)
{
    return put(art, name, bytes, n);
}

// test_actions.c's .BTN writer: a button record (BTN.md) after another.
static uint8_t fb[1024];
static size_t fb_n;

static void b16(uint16_t v)
{
    fb[fb_n++] = (uint8_t)(v & 0xFF);
    fb[fb_n++] = (uint8_t)(v >> 8);
}

static void b32(uint32_t v)
{
    b16((uint16_t)(v & 0xFFFF));
    b16((uint16_t)(v >> 16));
}

typedef struct BtnRow {
    uint16_t id, x, y, w, h, state, nav[4], hotkey, group, hot;
    const char *label;
} BtnRow;

static void b_button(const BtnRow *b)
{
    b16(b->id);
    b16(1);
    b16(b->x);
    b16(b->y);
    b16(b->w);
    b16(b->h);
    b16(23);
    b16(0x0B);
    b16(b->state);
    b32(0x2A8B0004u);
    b32(0x2A900006u);
    for (int i = 0; i < 4; i++) {
        b16(b->nav[i]);
    }
    b16(b->hotkey);
    b16(b->group);
    b32(0x2A8F0004u);
    b16(1);
    b16(0);
    b16(b->hot);
    b16(0);
    b16(1);
    b16(0);
    b16(0);
    b16(0);
    b32(0);
    size_t n = strlen(b->label);
    b16((uint16_t)n);
    memcpy(fb + fb_n, b->label, n);
    fb_n += n;
}

// The shipped SWGET.BTN's two buttons (138 bytes): EXIT and TAKE, group 64h, hot colour 0Fh.
static const BtnRow SWGET[2] = {
    {0x14, 0x1A, 0x66, 0x28, 0x0E, 7, {0x14, 0x14, 0x15, 0x15}, 'X', 0x64, 0x0F, "E^XIT"},
    {0x15, 0x48, 0x66, 0x28, 0x0E, 5, {0x15, 0x15, 0x14, 0x14}, 'T', 0x64, 0x0F, "^TAKE"}};

// ITEMS.ITM's record k: patterned, its id field (+28h) k, name "N<k>", generic "G<k>".
static void item_record(int k, uint8_t *b)
{
    for (size_t i = 0; i < ITEM_SIZE; i++) {
        b[i] = (uint8_t)(k * 3 + (int)i * 7 + 1);
    }
    put16(b + 0x28, k);
    memset(b + 0x4A, 0, 31);
    snprintf((char *)b + 0x4A, 31, "N%d", k);
    memset(b + 0x69, 0, 31);
    snprintf((char *)b + 0x69, 31, "G%d", k);
}

static bool items_put(void) { return inst_put("ITEMS.ITM", items_itm, sizeof items_itm); }

// Install I in root_dir/inst (the header's).
static bool install_i(void)
{
    char inst[PATH_LEN];
    snprintf(inst, sizeof inst, "%s/inst", root_dir);
    snprintf(art, sizeof art, "%s/ART", inst);
    if (!host_make_dirs(art)) {
        return false;
    }
    fb_n = 0;
    for (size_t i = 0; i < COUNT(SWGET); i++) {
        b_button(&SWGET[i]);
    }
    for (int k = 0; k < ITEMS_N; k++) {
        item_record(k, items_itm + (size_t)k * ITEM_SIZE);
    }
    uint8_t msh[9 + 4] = {0, 0, 0, 0, 2, 0, 2, 0, 0, 0x44, 0x44, 0x44, 0x44};
    return inst_put("SWGET.BTN", fb, fb_n) && items_put() &&
           inst_put("OPSF.MSH", msh, sizeof msh) && content_set_installation(inst);
}

// The panel: a button whose next is the sentinel button at (10, 150) 30 x 12.
enum { SENT_X = 10, SENT_Y = 150, SENT_W = 30, SENT_H = 12 };

static void panel_make(void)
{
    GADGET *last = gui_button_create(0x30, 0x63, 0xAC, 0x10, 0x10, 0x0A, 'P', "^P");
    GADGET *sentinel = gui_button_create(0x31, 0x63, SENT_X, SENT_Y, SENT_W, SENT_H, 'S', "^S");
    if (last == NULL || sentinel == NULL) {
        exit(98);
    }
    last->next = sentinel;
    g_panel_last_button = last;
}

#ifndef SPACE_LOOT_EXITS
// Fixture L's ships, as set (the header's); the in-process checks read them.
static SHIP ship_a, ship_b;
#endif

// Ten ITEMs of the pattern from base.
static void items_make(ITEM *out, int base)
{
    uint8_t b[ITEM_SIZE];
    for (int k = 0; k < 10; k++) {
        for (size_t i = 0; i < ITEM_SIZE; i++) {
            b[i] = (uint8_t)(base + k * 11 + (int)i * 5);
        }
        world_item_read(b, &out[k]);
    }
}

// Fixture L (the header's).
static bool fixture_l(void)
{
    SF3_GAME *g = &g_world.game;
    WorldDgroup *d = &g_world.dgroup;
    uint8_t b[SHIP_SIZE];
    for (size_t i = 0; i < SHIP_SIZE; i++) {
        b[i] = (uint8_t)(i * 7 + 3);
    }
    world_ship_read(b, &g->ship);
    for (size_t i = 0; i < SHIP_SIZE; i++) {
        b[i] = (uint8_t)~b[i];
    }
    world_ship_read(b, &g->enemy);
    SHIP *a = &g->ship;
    a->picture = 0;
    a->party = 0x12345678u;
    a->weapons = 0x11110000u;
    a->type = 5;
    a->crew = 33;
    a->tonnage = 30;
    a->helm = 3;
    a->cargo_capacity = 1;
    a->weapons_items = NULL;
    SHIP *e = &g->enemy;
    e->picture = 11;
    e->party = 0;
    e->weapons = 0x22220000u;
    e->helm = 2;
    e->air = 10;
    e->air_quality = 0;
    e->crew_min = 3;
    e->tonnage = 50;
    e->maneuver_base = 2;
    e->unknown_196 = 0;
    e->weapons_items = NULL;
    for (int k = 0; k < 10; k++) {
        a->slots[k].item = 0;
        e->slots[k].item = 0;
    }
    e->slots[0].item = 5;
    e->slots[0].crew = 2;
    items_make(g->weapons, 0x10);
    items_make(g->enemy_weapons, 0x90);
    g->weapon_count = 3;
    g->enemy_weapon_count = 7;
    for (int k = 0; k < 120; k++) {
        g->crew_hp[k] = (int16_t)(k < OFFICERS ? 0 : 200 + (k - OFFICERS));
    }
    for (int i = 0; i < OFFICERS; i++) {
        g_party.crew[i].hp = (int16_t)(10 + i);
    }
    memcpy(g_party.crew[0].name, "KARA", 5);
    g_party.position_level[2] = 14;
    g_party.crew_alive = 20;
    d->year = YEAR;
    d->day = DAY;
    g->air_year = AIR_DATE;
    g->air_day = AIR_DATE;
    d->enemy_obj.size = SIZE_BEFORE;
#ifndef SPACE_LOOT_EXITS
    ship_a = *a;
    ship_b = *e;
#endif
    static const int16_t sailor[1] = {5};
    static const uint8_t pim[PIM_BYTES] = {0};
    return crw_put(sailor, 1) && put(cur, "DEFAULT.PIM", pim, sizeof pim);
}

// A block for an image slot, of sentinel bytes.
static uint8_t *block(void)
{
    uint8_t *b = mem_alloc("image", 16);
    if (b == NULL) {
        exit(98);
    }
    memset(b, 0xA5, 16);
    return b;
}

// Base E (the header's), on fixture L.
static void base_e(void)
{
    SF3_GAME *g = &g_world.game;
    WorldDgroup *d = &g_world.dgroup;
    d->story_stage = 0;
    d->enemy_obj.kind = 5;
    g->enemy.type = 10;
    g->enemy.helm = 0;
    d->combat_state = 2;
    d->docking = 0;
    g->mission_encounter = 0;
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = block();
    }
    g->flags = 0x80;
    g->enemy_intent = 3;
    g->ram_order = 1;
    d->ship_obj.speed = 7;
    d->enemy_obj.speed = 7;
    for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        g_world.enemy_crew_hp[k] = TABLE_BEFORE;
    }
    // [DR-1.0.1 #343] The panel, no enemy gold, the enemy's weapons named "EW<k>" (CP_343 §4).
    panel_make();
    g_world.enemy_crew.enemy_gold = 0;
    for (int k = 0; k < 10; k++) {
        memset(g->enemy_weapons[k].name, 0, sizeof g->enemy_weapons[k].name);
        snprintf(g->enemy_weapons[k].name, sizeof g->enemy_weapons[k].name, "EW%d", k);
    }
}

// ------------------------------------------------------- [DR-1.0.1 #343] fixtures W, C and G

enum { SPACE_W = 4001, SPACE_C = 20000 };

// Fixture W (CP_343 §4): the enemy's weapons named "EW<k>" with ids 0, its slots item 50 + k,
// crew k + 1, x 300 + k, y 400 + k; ours [0] and [1] ids 1 and 2, the rest 0; gunners 7, spare 9,
// count 2; the panel.
static void fixture_w(void)
{
    SF3_GAME *g = &g_world.game;
    for (int k = 0; k < 10; k++) {
        ITEM *e = &g->enemy_weapons[k];
        e->id = 0;
        memset(e->name, 0, sizeof e->name);
        snprintf(e->name, sizeof e->name, "EW%d", k);
        g->enemy.slots[k].item = (int16_t)(50 + k);
        g->enemy.slots[k].crew = (int16_t)(k + 1);
        g->enemy.slots[k].x = (int16_t)(300 + k);
        g->enemy.slots[k].y = (int16_t)(400 + k);
        g->weapons[k].id = (int16_t)(k < 2 ? k + 1 : 0);
    }
    g_party.gunners = 7;
    g_party.spare_crew = 9;
    g->weapon_count = 2;
    panel_make();
}

// A cargo record: patterned from k, then id, amount and name.
static void cargo_make(CARGO *c, int k, int16_t id, uint16_t amount, const char *name)
{
    uint8_t b[CARGO_SIZE];
    for (size_t i = 0; i < CARGO_SIZE; i++) {
        b[i] = (uint8_t)(k * 17 + (int)i * 3 + 5);
    }
    world_cargo_read(b, c);
    c->id = id;
    c->amount = amount;
    memset(c->name, 0, sizeof c->name);
    snprintf(c->name, sizeof c->name, "%s", name);
}

// A cargo file in the current game: the count word, then the records.
static bool crg_put(const char *file, const CARGO *recs, int n)
{
    size_t len = 2 + (size_t)n * CARGO_SIZE;
    uint8_t *b = malloc(len);
    if (b == NULL) {
        return false;
    }
    put16(b, n);
    for (int i = 0; i < n; i++) {
        world_cargo_write(&recs[i], b + 2 + (size_t)i * CARGO_SIZE);
    }
    bool ok = put(cur, file, b, len);
    free(b);
    return ok;
}

// Fixture C's records R0-R2 and DEFAULT.CRG's D0.
static CARGO c_recs[3], c_d0;

// Fixture C (CP_343 §4): OP.CRG R0 (id 1, 3000), R1 (2, 5000), R2 (3, 2000); DEFAULT.CRG D0; the
// panel.
static bool fixture_c(void)
{
    cargo_make(&c_recs[0], 1, 1, 3000, "R0");
    cargo_make(&c_recs[1], 2, 2, 5000, "R1");
    cargo_make(&c_recs[2], 3, 3, 2000, "R2");
    cargo_make(&c_d0, 9, 9, 777, "D0");
    panel_make();
    return crg_put("OP.CRG", c_recs, 3) && crg_put("DEFAULT.CRG", &c_d0, 1);
}

// Fixture G (CP_343 §4): no enemy gold, the captain's items all 0.
static void fixture_g(void)
{
    g_world.enemy_crew.enemy_gold = 0;
    memset(g_party.crew[0].item_ids, 0, sizeof g_party.crew[0].item_ids);
}

// A case from nothing: the modules, the sandbox when asked, the screen, the places, the store's
// CAPLOG.TMP gone, save_op_buffer, difficulty 1, the seed, fixture L.
static bool begin(const char *leaf, bool sandbox)
{
    if (!engine_start()) {
        return false;
    }
    if (sandbox) {
        if (!content_set_installation(game_dir())) {
            return false;
        }
        lib_init(3);
        shutdown_init();
    }
    if (!screen_ready() || !place(leaf)) {
        return false;
    }
    if (!sandbox && !install_i()) { // [DR-1.0.1 #343]
        return false;
    }
#ifndef SPACE_LOOT_EXITS
    sandboxed = sandbox;
#endif
    (void)files_unlink("caplog.tmp");
    memset(save_op, 0xEE, sizeof save_op);
    g_sf3.save_op_buffer = save_op;
    g_prefs.difficulty = 1;
    g_rand.seed = SEED;
    return fixture_l();
}

#ifdef SPACE_LOOT_EXITS

// ------------------------------------------------------------- suite loot_exit: one process each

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

static void skip_without_sandbox(void)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
}

// LX-1 (CP_342 F-4; GD-1.0.1 RL-4): our helm 14 with an offered helm: FATAL_PORT.
UTEST(loot_exit, LX_1_our_helm_14)
{
    (void)utest_result;
    if (!begin("lx1", false)) {
        exit(97);
    }
    g_world.game.ship.helm = 14;
    g_world.game.enemy.helm = 3;
    uint32_t space = SPACE_BEFORE;
    mark("LX-1");
    loot_helm_offer(&space);
    fatal_returned();
}

// LX-2 (CP_342 F-5; GD-1.0.1 RL-4): the enemy's picture 12: FATAL_PORT before the format.
UTEST(loot_exit, LX_2_enemy_picture_12)
{
    (void)utest_result;
    if (!begin("lx2", false)) {
        exit(97);
    }
    g_world.game.enemy.picture = 12;
    mark("LX-2");
    loot_take_ship();
    fatal_returned();
}

// LX-3 (CP_342 F-5; GD-1.0.1 RL-4): our picture 12: FATAL_PORT before the format.
UTEST(loot_exit, LX_3_our_picture_12)
{
    (void)utest_result;
    if (!begin("lx3", false)) {
        exit(97);
    }
    g_world.game.ship.picture = 12;
    mark("LX-3");
    loot_take_ship();
    fatal_returned();
}

// LX-4 (CP_342 F-11; GD-1.0.1 RL-4): a NULL save_op_buffer: FATAL_PORT before the save.
UTEST(loot_exit, LX_4_no_op_buffer)
{
    (void)utest_result;
    if (!begin("lx4", false)) {
        exit(97);
    }
    base_e();
    g_sf3.save_op_buffer = NULL;
    mark("LX-4");
    loot_enemy_ship();
    fatal_returned();
}

// LX-5 (GD-1.0.1 RL-22): TAKE yes, the "ts weapon" block refused: error_exit(390h).
UTEST(loot_exit, LX_5_ts_weapon)
{
    (void)utest_result;
    if (!begin("lx5", false)) {
        exit(97);
    }
    say("y");
    fail_at_log = 1;
    mark("LX-5");
    loot_take_ship();
    fatal_returned();
}

// LX-6 (GD-1.0.1 RL-22): TAKE yes, the "t weapon" block refused: error_exit(395h).
UTEST(loot_exit, LX_6_t_weapon)
{
    (void)utest_result;
    if (!begin("lx6", false)) {
        exit(97);
    }
    say("y");
    fail_at_log = 2;
    mark("LX-6");
    loot_take_ship();
    fatal_returned();
}

// LX-7 (S) (CP_342 F-10; GD-1.0.1 RL-22): the citadel's kind with picture 200 in combat, not
// docking: no shp200s0: error_exit(473h).
UTEST(loot_exit, LX_7_no_shp)
{
    (void)utest_result;
    skip_without_sandbox();
    if (!begin("lx7", true)) {
        exit(97);
    }
    base_e();
    g_world.dgroup.enemy_obj.kind = 6;
    g_world.dgroup.combat_state = 1;
    g_world.game.enemy.picture = 200;
    mark("LX-7");
    loot_enemy_ship();
    fatal_returned();
}

// LX-8 (S) (CP_342 F-14; GD-1.0.1 RL-4): the sceptre with a captain's name of 26 bytes and no NUL:
// FATAL_PORT before the format.
UTEST(loot_exit, LX_8_name_without_nul)
{
    (void)utest_result;
    skip_without_sandbox();
    if (!begin("lx8", true)) {
        exit(97);
    }
    base_e();
    g_world.dgroup.story_stage = 3;
    g_world.dgroup.enemy_obj.kind = 6;
    memset(g_party.crew[0].name, 'K', sizeof g_party.crew[0].name);
    mark("LX-8");
    loot_enemy_ship();
    fatal_returned();
}

// ------------------------------------------- [DR-1.0.1 #343] LX-9-LX-22: the three new loots

// The allocations from the call: the panel's OPSF.MSH first (button_panel_redraw), then, for
// cargo, OP.CRG's records (cargo_file_load), then the blocks in F-2's and F-6's order.

// W with the enemy's weapon 3 given an id unless none.
static void lx_w(const char *leaf, bool weapon)
{
    if (!begin(leaf, false)) {
        exit(97);
    }
    fixture_w();
    if (weapon) {
        g_world.game.enemy_weapons[3].id = 103;
    }
    lists_say("x", "");
}

static uint32_t lx_space;

// LX-9 (GD-1.0.1 RL-22; CP_343 F-2): W, the first row block refused: error_exit(FEh).
UTEST(loot_exit, LX_9_weapon_row)
{
    (void)utest_result;
    lx_w("lx9", true);
    lx_space = SPACE_W;
    mark("LX-9");
    mem_test_fail_alloc(2);
    loot_weapons_pick(&lx_space, g_world.game.enemy_weapons);
    fatal_returned();
}

// LX-10 (GD-1.0.1 RL-22; CP_343 F-2): W without ids, the NONE block refused: error_exit(10Ah).
UTEST(loot_exit, LX_10_none_row)
{
    (void)utest_result;
    lx_w("lx10", false);
    lx_space = SPACE_W;
    mark("LX-10");
    mem_test_fail_alloc(2);
    loot_weapons_pick(&lx_space, g_world.game.enemy_weapons);
    fatal_returned();
}

// LX-11 (CP_343 F-4; C8:AD-17 (a)): W with g_panel_last_button NULL: the list runs, then
// FATAL_PORT before the panel's read.
UTEST(loot_exit, LX_11_no_last_button)
{
    (void)utest_result;
    lx_w("lx11", true);
    g_panel_last_button = NULL;
    lx_space = SPACE_W;
    mark("LX-11");
    loot_weapons_pick(&lx_space, g_world.game.enemy_weapons);
    fatal_returned();
}

// C without OP.CRG, or with fixture C's.
static void lx_c(const char *leaf, bool op_crg)
{
    if (!begin(leaf, false) || !fixture_c()) {
        exit(97);
    }
    if (!op_crg) {
        (void)files_unlink("op.crg");
    }
    lists_say("x", "");
    lx_space = SPACE_C;
}

// LX-12 (GD-1.0.1 RL-22; CP_343 F-6): C without OP.CRG, the 2nd block ("crg") refused:
// error_exit(209h).
UTEST(loot_exit, LX_12_none_crg)
{
    (void)utest_result;
    lx_c("lx12", false);
    mark("LX-12");
    mem_test_fail_alloc(3);
    loot_cargo_pick(&lx_space);
    fatal_returned();
}

// LX-13 (CP_343 F-6; C8:AD-17 (a)): C without OP.CRG, the 1st ("nm") refused: FATAL_PORT.
UTEST(loot_exit, LX_13_none_nm)
{
    (void)utest_result;
    lx_c("lx13", false);
    mark("LX-13");
    mem_test_fail_alloc(2);
    loot_cargo_pick(&lx_space);
    fatal_returned();
}

// LX-14 (GD-1.0.1 RL-4; TA-1.0.1.11 AD-12; CP_343 F-7): C, R1's name without a NUL: FATAL_PORT
// before the copy.
UTEST(loot_exit, LX_14_name_without_nul)
{
    (void)utest_result;
    lx_c("lx14", true);
    CARGO recs[3] = {c_recs[0], c_recs[1], c_recs[2]};
    memset(recs[1].name, 'K', sizeof recs[1].name);
    if (!crg_put("OP.CRG", recs, 3)) {
        exit(97);
    }
    mark("LX-14");
    loot_cargo_pick(&lx_space);
    fatal_returned();
}

// LX-15 (CP_343 F-6, R-1): OP.CRG's count FFFFh: FATAL_PORT before the blocks.
UTEST(loot_exit, LX_15_count_ffff)
{
    (void)utest_result;
    lx_c("lx15", true);
    uint8_t word[2] = {0xFF, 0xFF};
    if (!put(cur, "OP.CRG", word, sizeof word)) {
        exit(97);
    }
    mark("LX-15");
    loot_cargo_pick(&lx_space);
    fatal_returned();
}

// LX-16 (CP_343 F-10; C8:AD-17 (a)): C with g_panel_last_button NULL: the list runs, then
// FATAL_PORT before the panel's read.
UTEST(loot_exit, LX_16_no_last_button)
{
    (void)utest_result;
    lx_c("lx16", true);
    g_panel_last_button = NULL;
    mark("LX-16");
    loot_cargo_pick(&lx_space);
    fatal_returned();
}

// LX-17 (GD-1.0.1 RL-22; CP_343 F-12): G without DEFAULT.PIM: error_exit(332h).
UTEST(loot_exit, LX_17_no_pim)
{
    (void)utest_result;
    if (!begin("lx17", false)) {
        exit(97);
    }
    fixture_g();
    (void)files_unlink("default.pim");
    mark("LX-17");
    loot_gold_and_items();
    fatal_returned();
}

// LX-18 (GD-1.0.1 RL-4; CP_343 F-12.4): G, every record's generic_name without a NUL: FATAL_PORT
// before the ask.
UTEST(loot_exit, LX_18_generic_without_nul)
{
    (void)utest_result;
    if (!begin("lx18", false)) {
        exit(97);
    }
    fixture_g();
    for (int k = 0; k < ITEMS_N; k++) {
        memset(items_itm + (size_t)k * ITEM_SIZE + 0x69, 'K', ITEM_SIZE - 0x69);
    }
    if (!items_put()) {
        exit(97);
    }
    mark("LX-18");
    loot_gold_and_items();
    fatal_returned();
}

// LX-19 (CP_343 F-3; C8:AD-17 (a)): an empty SWGET.BTN: btn_load's one control is no button:
// FATAL_PORT before its write.
UTEST(loot_exit, LX_19_empty_swget)
{
    (void)utest_result;
    lx_w("lx19", true);
    if (!inst_put("SWGET.BTN", "", 0)) {
        exit(97);
    }
    lx_space = SPACE_W;
    mark("LX-19");
    loot_weapons_pick(&lx_space, g_world.game.enemy_weapons);
    fatal_returned();
}

// LX-20 (CP_343 F-6; C8:AD-17 (a)): C, the first "crg" row block refused: FATAL_PORT.
UTEST(loot_exit, LX_20_crg_row)
{
    (void)utest_result;
    lx_c("lx20", true);
    mark("LX-20");
    mem_test_fail_alloc(5);
    loot_cargo_pick(&lx_space);
    fatal_returned();
}

// LX-21 (CP_343 F-6; C8:AD-17 (a)): C, "selct" refused: FATAL_PORT.
UTEST(loot_exit, LX_21_selct)
{
    (void)utest_result;
    lx_c("lx21", true);
    mark("LX-21");
    mem_test_fail_alloc(3);
    loot_cargo_pick(&lx_space);
    fatal_returned();
}

// LX-22 (CP_343 F-6; C8:AD-17 (a)): C, "nm" refused: FATAL_PORT.
UTEST(loot_exit, LX_22_nm)
{
    (void)utest_result;
    lx_c("lx22", true);
    mark("LX-22");
    mem_test_fail_alloc(4);
    loot_cargo_pick(&lx_space);
    fatal_returned();
}

// [DR-1.0.1 #351] LX-23 (CP_343 F-6; C8:AD-17 (a)): C without OP.CRG, the 3rd block ("slct")
// refused: FATAL_PORT.
UTEST(loot_exit, LX_23_none_slct)
{
    (void)utest_result;
    lx_c("lx23", false);
    mark("LX-23");
    mem_test_fail_alloc(4);
    loot_cargo_pick(&lx_space);
    fatal_returned();
}

#else

// ------------------------------------------------------------------------------ the checks

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// The log exactly want's n entries in order (a "line:" entry in colour 0Eh); on stderr if not.
static bool log_is(const char *row, const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0 &&
             (strncmp(want[i], "line: ", 6) != 0 || log_colors[i] == 0x0E);
    }
    if (!ok) {
        fprintf(stderr, "%s: the log (%zu), want %zu:\n", row, log_n, n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %s (%d)\n", log_names[i], log_colors[i]);
        }
    }
    return ok;
}

#define LOG_IS(row, want) log_is((row), (want), COUNT(want))

static bool log_empty(const char *row) { return log_is(row, NULL, 0); }

// fn in a landing (test_service.c's run_landed): true when it ended there.
static bool run_landed(void (*fn)(void))
{
    jmp_buf landing;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        proc_begin_dispatch(NULL);
        (void)proc_next();
        return true;
    }
    fn();
    proc_begin_dispatch(NULL);
    return false;
}

// The landing's fatal kind and what.
static bool fatal_is(FatalKind kind, const char *what)
{
    const ProcFatal *f = proc_last_fatal();
    bool ok = f != NULL && f->kind == kind && strcmp(f->what, what) == 0;
    if (!ok) {
        fprintf(stderr, "the fatal is not {%d, %s}\n", (int)kind, what);
    }
    return ok;
}

// Borland's generator, the test's own.
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

// [DR-1.0.1 #343] tail(seed, difficulty) (CP_343 §4): the gold and the items' log with no enemy
// gold and every ask answered: "box: YOU FIND NO GOLD.", then each "ask: YOU FIND A <generic>!
// KEEP IT?", the count and the ids drawn by the test's own generator from seed, the generic names
// read from the installation's ITEMS.ITM. Returns the seed after the draws; the ids in tail_ids.
enum { TAIL_MAX = 12 };
static char tail_log[TAIL_MAX][LOG_NAME];
static size_t tail_n;
static int tail_ids[TAIL_MAX];
static int tail_items;
static uint32_t t_seed;

static int t_roll(int k)
{
    t_seed = lcg(t_seed);
    int32_t r = (int32_t)((t_seed >> 16) & 0x7FFF);
    return (int)(r * k / 0x8000);
}

// The installation's ITEMS.ITM as the test reads it (NULL: none); host_free it.
static uint8_t *items_load(size_t *n)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/ITEMS.ITM", art);
    if (sandboxed) {
        snprintf(path, sizeof path, "%s/ART/ITEMS.ITM", game_dir());
    }
    return host_load_file(path, n);
}

static uint32_t tail(uint32_t seed, int difficulty)
{
    size_t n_items = 0;
    uint8_t *items = items_load(&n_items);
    t_seed = seed;
    tail_n = 0;
    snprintf(tail_log[tail_n++], LOG_NAME, "box: YOU FIND NO GOLD.");
    int n = 1 + t_roll(5);
    if (difficulty == 0) {
        n += t_roll(3);
    } else if (difficulty == 2) {
        n -= t_roll(3);
    }
    if (n < 0) {
        n = 1;
    }
    tail_items = n;
    for (int k = 0; k < n && tail_n < TAIL_MAX; k++) {
        int id = t_roll(100) < 20 ? 63 + t_roll(60) : 1 + t_roll(46);
        tail_ids[k] = id;
        char generic[32] = "?";
        if (items != NULL && (size_t)(id + 1) * ITEM_SIZE <= n_items) {
            memcpy(generic, items + (size_t)id * ITEM_SIZE + 0x69, 31);
            generic[31] = '\0';
        }
        snprintf(tail_log[tail_n++], LOG_NAME, "ask: YOU FIND A %s! KEEP IT?", generic);
    }
    host_free(items);
    return t_seed;
}

// The log exactly head's nh entries, then tail's.
static bool log_tail(const char *row, const char *const *head, size_t nh)
{
    const char *want[LOG_MAX];
    size_t n = 0;
    for (size_t i = 0; i < nh && n < LOG_MAX; i++) {
        want[n++] = head[i];
    }
    for (size_t i = 0; i < tail_n && n < LOG_MAX; i++) {
        want[n++] = tail_log[i];
    }
    return log_is(row, want, n);
}

#define LOG_TAIL(row, head) log_tail((row), (head), COUNT(head))

// got's record bytes against want's (the first difference on stderr).
static bool ship_is(const char *what, const SHIP *got, const SHIP *want)
{
    uint8_t a[SHIP_SIZE];
    uint8_t b[SHIP_SIZE];
    world_ship_write(got, a);
    world_ship_write(want, b);
    for (size_t i = 0; i < SHIP_SIZE; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "%s: byte %zX is %02X, want %02X\n", what, i, a[i], b[i]);
            return false;
        }
    }
    return true;
}

static World want_w;
static PARTY want_p;

static void want_now(void)
{
    memcpy(&want_w, &g_world, sizeof want_w);
    memcpy(&want_p, &g_party, sizeof want_p);
}

// The World and the party as want_now had them, byte for byte (the first difference on stderr).
static bool unchanged(const char *row)
{
    const uint8_t *a = (const uint8_t *)&want_w;
    const uint8_t *b = (const uint8_t *)&g_world;
    for (size_t i = 0; i < sizeof want_w; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "%s: the World differs at byte %zu\n", row, i);
            return false;
        }
    }
    if (memcmp(&want_p, &g_party, sizeof want_p) != 0) {
        fprintf(stderr, "%s: the party differs\n", row);
        return false;
    }
    return true;
}

// The images' slots all NULL.
static bool images_null(void)
{
    for (int i = 0; i < 9; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            return false;
        }
    }
    return true;
}

// The op area of the target the pattern.
static bool area_is_pattern(void)
{
    for (int y = 0; y < OP_H; y++) {
        for (int x = 0; x < OP_W; x++) {
            if (tgt->bits[(OP_Y1 + y) * W + OP_X1 + x] != spat(OP_X1 + x, OP_Y1 + y)) {
                return false;
            }
        }
    }
    return true;
}

static const char *const ask_take_l =
    "ask: You have a GALLEON, they have a SHO LUNG TRADER, TAKE THEIRS?";
static const char *const log_flag = "log:  TRANSFERED FLAG TO CAPTURED SHIP.";
static const char *const box_flag = "box: FLAG TRANSFERED!";
static const char *const line_air = "line: OUR CREW WILL USE THIS AIR VERY QUICKLY.";

// ------------------------------------------------------- [DR-1.0.1 #343] the references

static DRAWBUF *ref; // the expected pictures are drawn here

static bool ref_make(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    drawbuf_select(tgt);
    return ref != NULL;
}

// The rectangle of got equal to ref's, the first difference on stderr (space.shipmenu's).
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

// ref filled with the pattern and current; tgt current again.
static void ref_on(void)
{
    fill_spat(ref);
    drawbuf_select(ref);
}

static void ref_off(void) { drawbuf_select(tgt); }

// space.shipmenu's WEAPON STATUS controls on ref (CP_238 F-6's literals), which both loot lists
// have (CP_343 F-3): the list at (B6h, 25h) 6Ch x 53h in 27h, colours 1Eh, 1, 14h, 4, bar 1Eh,
// rows of 8 px, font 1, not markable; the slider at (126h, 25h) 0Fh x 53h, face + 2, flags 5,
// 0-52h, its knob ks-ke.
static int16_t ref_mark;

static void ref_ws_gadgets(GADGET *list, GUI_LIST *lr, GADGET *slider, GUI_SLIDER *sr, char **rows,
                           int32_t count, int32_t current, int32_t top, int16_t ks, int16_t ke)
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

// The list alone and the slider alone on ref.
static void ref_ws_list(char **rows, int32_t count, int32_t current, int32_t top)
{
    ref_on();
    font_set(g_font_normal);
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_ws_gadgets(&list, &lr, &slider, &sr, rows, count, current, top, 0, 10);
    gui_list_draw(&list);
    ref_off();
}

static void ref_ws_slider(int16_t ks, int16_t ke)
{
    ref_on();
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_ws_gadgets(&list, &lr, &slider, &sr, NULL, 0, 0, 0, ks, ke);
    gui_slider_draw(&slider);
    ref_off();
}

// GET CARGO's list on ref: WEAPON STATUS's, markable (state bit 0) with the given marks; for a
// count of 0 its colour 1 (GD:PD-96).
static void ref_gc_list(char **rows, int32_t count, int32_t current, int32_t top, int16_t *marks)
{
    ref_on();
    font_set(g_font_normal);
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_ws_gadgets(&list, &lr, &slider, &sr, rows, count, current, top, 0, 10);
    list.state = 1;
    lr.marks = marks;
    if (count == 0) {
        lr.color = 1;
    }
    gui_list_draw(&list);
    ref_off();
}

static bool ws_list_equal(const uint8_t *got)
{
    return region_equal("list", got, 0xB5, 0x24, 0x122, 0x78);
}

static bool ws_slider_equal(const uint8_t *got)
{
    return region_equal("slider", got, 0x125, 0x24, 0x135, 0x78);
}

// Colour c somewhere in the list's region (B5h, 24h)-(122h, 78h). The harness's colours are 11h,
// 22h and 33h, so 1 and 1Eh come only from the list's own colours.
static bool list_has(const uint8_t *pic, int c)
{
    for (int y = 0x24; y <= 0x78; y++) {
        for (int x = 0xB5; x <= 0x122; x++) {
            if (pic[y * W + x] == c) {
                return true;
            }
        }
    }
    return false;
}

// The sentinel's rect on the target the pattern.
static bool sentinel_is_pattern(void)
{
    for (int y = SENT_Y; y < SENT_Y + SENT_H; y++) {
        for (int x = SENT_X; x < SENT_X + SENT_W; x++) {
            if (tgt->bits[y * W + x] != spat(x, y)) {
                return false;
            }
        }
    }
    return true;
}

// The whole target the pattern.
static bool target_is_pattern(void)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            if (tgt->bits[y * W + x] != spat(x, y)) {
                return false;
            }
        }
    }
    return true;
}

// ------------------------------------------------------------------------- LH: loot_helm_offer

static uint32_t lh_space;

static void lh_call(void) { loot_helm_offer(&lh_space); }

// The helms' names (2492: 2502-259C).
static const char *const helm_names[14] = {
    "NONE",          "CREATED MINOR",      "CREATED MAJOR", "MINOR HELM", "MAJOR HELM",
    "GNOMISH HELM",  "SERIES HELM",        "LIFE JAMMER",   "FORGE",      "POOL HELM",
    "FURNANCE HELM", "CROWN OF THE STARS", "ARTIFURNACE ",  "ORBUS"};

// LH-1 (CP_342 F-4; TA-1.0.1.11 §4.5): enemy helms 2, 5, 9, 11 and 13 are not offered: no box, the
// helms and *space unchanged.
UTEST(loot, LH_1_not_offered)
{
    static const uint8_t helms[5] = {2, 5, 9, 11, 13};
    for (size_t i = 0; i < COUNT(helms); i++) {
        ASSERT_TRUE(begin("lh1", false));
        g_world.game.enemy.helm = helms[i];
        int16_t n_erase = tgt->n_erase;
        lh_space = SPACE_BEFORE;
        lh_call();
        EXPECT_TRUE(log_empty("LH-1"));
        EXPECT_EQ(N(3), N(g_world.game.ship.helm));
        EXPECT_EQ(N(helms[i]), N(g_world.game.enemy.helm));
        EXPECT_EQ(N(SPACE_BEFORE), N(lh_space));
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
        EXPECT_EQ(N(SEED), N(g_rand.seed));
    }
}

// LH-2 (CP_342 F-4; GD-1.0.1 §13): enemy helms 3, 4, 10 and 12 (12 last), answered no: one ask
// with the table's names; the helms unchanged.
UTEST(loot, LH_2_offer_no)
{
    static const uint8_t helms[4] = {3, 4, 10, 12};
    for (size_t i = 0; i < COUNT(helms); i++) {
        ASSERT_TRUE(begin("lh2", false));
        g_world.game.enemy.helm = helms[i];
        int16_t n_erase = tgt->n_erase;
        lh_space = SPACE_BEFORE;
        lh_call();
        char ask[LOG_NAME];
        snprintf(ask, sizeof ask, "ask: YOU HAVE A MINOR HELM, THEY HAVE A %s, TAKE?",
                 helm_names[helms[i]]);
        const char *const want[1] = {ask};
        EXPECT_TRUE(LOG_IS("LH-2", want));
        EXPECT_EQ(N(3), N(g_world.game.ship.helm));
        EXPECT_EQ(N(helms[i]), N(g_world.game.enemy.helm));
        EXPECT_EQ(N(SPACE_BEFORE), N(lh_space));
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    }
    EXPECT_STREQ("ask: YOU HAVE A MINOR HELM, THEY HAVE A ARTIFURNACE , TAKE?", log_names[0]);
}

// LH-3 (CP_342 D-2): as LH-2, yes then no: the second ask is REPLACE's; the helms unchanged.
UTEST(loot, LH_3_replace_no)
{
    static const uint8_t helms[4] = {3, 4, 10, 12};
    for (size_t i = 0; i < COUNT(helms); i++) {
        ASSERT_TRUE(begin("lh3", false));
        g_world.game.enemy.helm = helms[i];
        say("yn");
        lh_space = SPACE_BEFORE;
        lh_call();
        char take[LOG_NAME];
        char replace[LOG_NAME];
        snprintf(take, sizeof take, "ask: YOU HAVE A MINOR HELM, THEY HAVE A %s, TAKE?",
                 helm_names[helms[i]]);
        snprintf(replace, sizeof replace, "ask: REPLACE YOUR MINOR HELM WITH THE %s?",
                 helm_names[helms[i]]);
        const char *const want[2] = {take, replace};
        EXPECT_TRUE(LOG_IS("LH-3", want));
        EXPECT_EQ(N(3), N(g_world.game.ship.helm));
        EXPECT_EQ(N(helms[i]), N(g_world.game.enemy.helm));
    }
}

// LH-4 (CP_342 D-2): as LH-2, yes and yes: our helm the enemy's, the enemy's 0; *space unchanged.
UTEST(loot, LH_4_installed)
{
    static const uint8_t helms[4] = {3, 4, 10, 12};
    for (size_t i = 0; i < COUNT(helms); i++) {
        ASSERT_TRUE(begin("lh4", false));
        g_world.game.enemy.helm = helms[i];
        say("yy");
        int16_t n_erase = tgt->n_erase;
        lh_space = SPACE_BEFORE;
        lh_call();
        EXPECT_EQ(N(2), N(log_n));
        EXPECT_EQ(N(helms[i]), N(g_world.game.ship.helm));
        EXPECT_EQ(N(0), N(g_world.game.enemy.helm));
        EXPECT_EQ(N(SPACE_BEFORE), N(lh_space));
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
        EXPECT_EQ(N(SEED), N(g_rand.seed));
    }
}

// LH-5 (CP_342 F-4): our helm 13, then 0, the enemy's 3, yes and yes: ORBUS and NONE in the asks;
// the swap holds.
UTEST(loot, LH_5_our_edges)
{
    static const uint8_t ours[2] = {13, 0};
    for (size_t i = 0; i < COUNT(ours); i++) {
        ASSERT_TRUE(begin("lh5", false));
        g_world.game.ship.helm = ours[i];
        g_world.game.enemy.helm = 3;
        say("yy");
        lh_space = SPACE_BEFORE;
        lh_call();
        char take[LOG_NAME];
        char replace[LOG_NAME];
        snprintf(take, sizeof take, "ask: YOU HAVE A %s, THEY HAVE A MINOR HELM, TAKE?",
                 helm_names[ours[i]]);
        snprintf(replace, sizeof replace, "ask: REPLACE YOUR %s WITH THE MINOR HELM?",
                 helm_names[ours[i]]);
        const char *const want[2] = {take, replace};
        EXPECT_TRUE(LOG_IS("LH-5", want));
        EXPECT_EQ(N(3), N(g_world.game.ship.helm));
        EXPECT_EQ(N(0), N(g_world.game.enemy.helm));
    }
}

// LH-6 (CP_342 F-4; GD-1.0.1 RL-4): our helm 14, the enemy's 3: FATAL_PORT "loot_helm_offer" in
// the landing; no box.
UTEST(loot, LH_6_our_helm_14)
{
    ASSERT_TRUE(begin("lh6", false));
    g_world.game.ship.helm = 14;
    g_world.game.enemy.helm = 3;
    lh_space = SPACE_BEFORE;
    EXPECT_TRUE(run_landed(lh_call));
    EXPECT_TRUE(fatal_is(FATAL_PORT, "loot_helm_offer"));
    EXPECT_TRUE(log_empty("LH-6"));
}

// -------------------------------------------------------------------------- LT: loot_take_ship

// LT-1 (TA-1.0.1.11 §4.5, §6's C9 line; GD-1.0.1 PD-47, PD-86; CP_342 F-5, F-6, F-8): L, yes.
UTEST(loot, LT_1_swap)
{
    static ITEM w_before[10];
    static ITEM e_before[10];
    ASSERT_TRUE(begin("lt1", false));
    memcpy(w_before, g_world.game.weapons, sizeof w_before);
    memcpy(e_before, g_world.game.enemy_weapons, sizeof e_before);
    say("y");
    int16_t n_erase = tgt->n_erase;
    loot_take_ship();
    const char *const want_log[3] = {ask_take_l, log_flag, box_flag};
    EXPECT_TRUE(LOG_IS("LT-1", want_log));
    SF3_GAME *g = &g_world.game;
    SHIP want = ship_b;
    want.weapons = ship_a.weapons;
    want.party = ship_a.party;
    want.crew = 11;
    want.maneuver = 2;
    want.speed = 7;
    EXPECT_TRUE(ship_is("LT-1 ship", &g->ship, &want));
    want = ship_a;
    want.weapons = ship_b.weapons;
    EXPECT_TRUE(ship_is("LT-1 enemy", &g->enemy, &want));
    EXPECT_EQ(0, memcmp(g->weapons, e_before, sizeof e_before));
    EXPECT_EQ(0, memcmp(g->enemy_weapons, w_before, sizeof w_before));
    EXPECT_EQ(0, memcmp(&g->weapons[9], &e_before[9], sizeof e_before[9]));
    EXPECT_EQ(N(ship_b.hull_material), N(g->ship.hull_material));
    EXPECT_EQ(N(7), N(g->weapon_count));
    EXPECT_EQ(N(3), N(g->enemy_weapon_count));
    EXPECT_TRUE(g->ship.weapons_items == g->weapons);
    EXPECT_TRUE(g->enemy.weapons_items == g->enemy_weapons);
    EXPECT_EQ(N(5), N(g_world.dgroup.enemy_ship_type));
    EXPECT_EQ(N(1170), N(g_world.dgroup.enemy_obj.size));
    EXPECT_EQ(N(2), N(g_world.dgroup.reverse_speed_max));
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
}

// LT-2 (CP_342 D-3): L, no: the World and the party unchanged; the ask alone.
UTEST(loot, LT_2_no)
{
    ASSERT_TRUE(begin("lt2", false));
    want_now();
    int16_t n_erase = tgt->n_erase;
    loot_take_ship();
    const char *const want_log[1] = {ask_take_l};
    EXPECT_TRUE(LOG_IS("LT-2", want_log));
    EXPECT_TRUE(unchanged("LT-2"));
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
}

// LT-3 (CP_342 F-5): both pictures 11, yes: SHO LUNG TRADER twice; the swap holds.
UTEST(loot, LT_3_pictures_11)
{
    ASSERT_TRUE(begin("lt3", false));
    g_world.game.ship.picture = 11;
    say("y");
    loot_take_ship();
    EXPECT_STREQ("ask: You have a SHO LUNG TRADER, they have a SHO LUNG TRADER, TAKE THEIRS?",
                 log_names[0]);
    EXPECT_EQ(N(50), N(g_world.game.ship.tonnage));
    EXPECT_EQ(N(30), N(g_world.game.enemy.tonnage));
}

// LT-4 (GD-1.0.1 PD-54, AC-32; CP_342 F-7): B's air and quality, both sides of the condition.
UTEST(loot, LT_4_air)
{
    static const int16_t air[6] = {3, 3, 3, 4, 4, -1};
    static const uint8_t quality[6] = {0, 1, 2, 0, 1, 1};
    static const int16_t want_air[6] = {265, 4, 4, 4, 4, 4};
    static const uint8_t want_q[6] = {1, 1, 2, 0, 1, 1};
    static const bool line[6] = {true, true, true, false, false, true};
    for (size_t i = 0; i < COUNT(air); i++) {
        ASSERT_TRUE(begin("lt4", false));
        g_world.game.enemy.air = air[i];
        g_world.game.enemy.air_quality = quality[i];
        say("y");
        int16_t n_erase = tgt->n_erase;
        loot_take_ship();
        EXPECT_EQ(N(want_air[i]), N(g_world.game.ship.air));
        EXPECT_EQ(N(want_q[i]), N(g_world.game.ship.air_quality));
        EXPECT_EQ(N(i == 0 ? YEAR : AIR_DATE), N(g_world.game.air_year));
        EXPECT_EQ(N(i == 0 ? DAY : AIR_DATE), N(g_world.game.air_day));
        if (line[i]) {
            const char *const want_log[4] = {ask_take_l, log_flag, line_air, box_flag};
            EXPECT_TRUE(LOG_IS("LT-4", want_log));
        } else {
            const char *const want_log[3] = {ask_take_l, log_flag, box_flag};
            EXPECT_TRUE(LOG_IS("LT-4", want_log));
        }
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    }
}

// LT-5 (CP_342 F-8): A's tonnage on both sides of 28, 40 and 101, and 988's wrap.
UTEST(loot, LT_5_sprite_size)
{
    static const int16_t tons[8] = {27, 28, 39, 40, 41, 100, 101, 988};
    static const int16_t size[8] = {1100, 1104, 1467, 1500, 1533, 3480, 3500, -32752};
    for (size_t i = 0; i < COUNT(tons); i++) {
        ASSERT_TRUE(begin("lt5", false));
        g_world.game.ship.tonnage = tons[i];
        say("y");
        loot_take_ship();
        EXPECT_EQ(N(size[i]), N(g_world.dgroup.enemy_obj.size));
    }
}

// LT-6 (TA-1.0.1.11 AD-9; GD-1.0.1 PD-5; CP_342 F-9): the census with crew_hp[10..119] put back.
// (a) r0 downed, r1 alive (hp 7), crew_hp[10] 0 and [11] 7. (b) 110 living sailors, hp 1-110.
UTEST(loot, LT_6_census)
{
    ASSERT_TRUE(begin("lt6a", false));
    static const int16_t two[2] = {0, 7};
    ASSERT_TRUE(crw_put(two, 2));
    g_world.game.crew_hp[10] = 0;
    g_world.game.crew_hp[11] = 7;
    static int16_t before[120];
    memcpy(before, g_world.game.crew_hp, sizeof before);
    say("y");
    loot_take_ship();
    SF3_GAME *g = &g_world.game;
    for (int k = 0; k < OFFICERS; k++) {
        EXPECT_EQ(N(10 + k), N(g->crew_hp[k]));
    }
    EXPECT_EQ(0, memcmp(g->crew_hp + 10, before + 10, 110 * sizeof before[0]));
    EXPECT_EQ(N(0), N(g->crew_hp[10]));
    EXPECT_EQ(N(11), N(g_party.crew_alive));
    EXPECT_EQ(N(2), N(g_party.gunners));
    EXPECT_EQ(N(3), N(g_party.sailing_crew));
    EXPECT_EQ(N(6), N(g_party.spare_crew));
    EXPECT_EQ(N(g_party.gunners + g_party.sailing_crew + g_party.spare_crew), N(g->ship.crew));
    EXPECT_EQ(N(11), N(g->ship.crew));

    ASSERT_TRUE(begin("lt6b", false));
    static int16_t many[CRW_MAX];
    for (int r = 0; r < CRW_MAX; r++) {
        many[r] = (int16_t)(r + 1);
    }
    ASSERT_TRUE(crw_put(many, CRW_MAX));
    say("y");
    loot_take_ship();
    for (int k = 10; k < 120; k++) {
        EXPECT_EQ(N(200 + k - 10), N(g->crew_hp[k]));
    }
    EXPECT_EQ(N(309), N(g->crew_hp[119]));
    EXPECT_EQ(N(120), N(g_party.crew_alive));
}

// LT-7 (CP_342 D-3 step 9): B's helm 2; EASY with level 14 and 18, then difficulty 1 with level
// 14, 2 and 6: EASY's speed at least 8 and maneuver 0; reverse the speed up to 2; no draw.
UTEST(loot, LT_7_speed)
{
    static const int16_t diff[5] = {0, 0, 1, 1, 1};
    static const uint8_t level[5] = {14, 18, 14, 2, 6};
    static const int16_t speed[5] = {8, 9, 7, 1, 3};
    static const int16_t maneuver[5] = {0, 0, 2, 2, 2};
    static const int16_t reverse[5] = {2, 2, 2, 1, 2};
    for (size_t i = 0; i < COUNT(diff); i++) {
        ASSERT_TRUE(begin("lt7", false));
        g_prefs.difficulty = diff[i];
        g_party.position_level[2] = level[i];
        say("y");
        loot_take_ship();
        EXPECT_EQ(N(speed[i]), N(g_world.game.ship.speed));
        EXPECT_EQ(N(maneuver[i]), N(g_world.game.ship.maneuver));
        EXPECT_EQ(N(reverse[i]), N(g_world.dgroup.reverse_speed_max));
        EXPECT_EQ(N(SEED), N(g_rand.seed));
    }
}

// LT-8 (GD-1.0.1 RL-8): B's helm 6, difficulty 1: speed 3 + r x 4 / 8000h, the seed one step on.
UTEST(loot, LT_8_drawn_speed)
{
    ASSERT_TRUE(begin("lt8", false));
    g_world.game.enemy.helm = 6;
    say("y");
    loot_take_ship();
    uint32_t next = lcg(SEED);
    int32_t r = (int32_t)((next >> 16) & 0x7FFF);
    EXPECT_EQ(N(3 + r * 4 / 0x8000), N(g_world.game.ship.speed));
    EXPECT_EQ(N(next), N(g_rand.seed));
    EXPECT_EQ(N(2), N(g_world.dgroup.reverse_speed_max));
}

// ------------------------------------------------------------------------ LE: loot_enemy_ship

// [DR-1.0.1 #343] The loot's other three are ported: no stub; the lists and tail in their place
// (CP_343 D-8, R-3).
static const char *const list_w = "list: weapons";
static const char *const list_c1 = "list: GET CARGO - MAX 1 TONS";

// LE-1 (S) (GD-1.0.1 AC-21; CP_342 F-1, F-2, F-13, F-15): story stage 6 with no last button.
UTEST(loot, LE_1_neogi)
{
    SANDBOX_CASE();
    ASSERT_TRUE(begin("le1", true));
    base_e();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    g_panel_last_button = NULL;
    d->story_stage = 6;
    d->story_arg = 5;
    d->story_trigger = 0;
    d->story_count = 3;
    g->enemy_tactic = 0;
    g->mission_encounter = 1;
    g->mission.state = 1;
    for (int i = 0; i < 15; i++) {
        g->pois[i].pos.sys_x = 100 + i;
        g->pois[i].pos.sys_y = i == 3 ? 0 : 200 + i;
        g->pois[i].pos.x = 9;
        g->pois[i].pos.y = 9;
        g->pois[i].pos.cell_x = 9;
        g->pois[i].pos.cell_y = 9;
    }
    MAP_POI poi4 = g->pois[4];
    int16_t n_erase = tgt->n_erase;
    loot_enemy_ship();
    // The box, then only the briefing's pager lines (the sandbox's MISS6.TXT, not committed): no
    // ask, no stub.
    ASSERT_TRUE(log_n >= 2 && log_n <= LOG_MAX);
    EXPECT_STREQ("box: WHILE SEARCHING THE NEOGI VESSEL YOU DISCOVER ITS CAPTAIN HIDING!",
                 log_names[0]);
    for (size_t k = 1; k < log_n; k++) {
        EXPECT_EQ(0, strncmp(log_names[k], "line: ", 6));
    }
    EXPECT_STREQ("miss6", g_sprintf_buf);
    EXPECT_EQ(N(7), N(d->story_stage));
    EXPECT_EQ(N(4), N(g->enemy_tactic));
    EXPECT_EQ(N(0), N(g->enemy_intent));
    EXPECT_EQ(N(0), N(d->story_arg));
    EXPECT_EQ(N(1), N(d->story_trigger));
    EXPECT_EQ(N(0), N(d->story_count));
    MAP_POI *p = &g->pois[3];
    EXPECT_EQ(N(-4834), N(p->pos.sys_x));
    EXPECT_EQ(N(-7925), N(p->pos.sys_y));
    EXPECT_EQ(N(0), N(p->pos.x));
    EXPECT_EQ(N(0), N(p->pos.y));
    EXPECT_EQ(N(0), N(p->pos.cell_x));
    EXPECT_EQ(N(0), N(p->pos.cell_y));
    EXPECT_STREQ("MOTHER SHIP", p->name);
    EXPECT_EQ(0, memcmp(&poi4, &g->pois[4], sizeof poi4));
    EXPECT_EQ(N(1), N(g->mission.state));
    EXPECT_EQ(N(1), N(g->mission_encounter));
    EXPECT_EQ(N(TABLE_BEFORE), N(g_world.enemy_crew_hp[143]));
    EXPECT_EQ(N(0x81), N(g->flags));
    EXPECT_EQ(N(0), N(d->ship_obj.speed));
    EXPECT_EQ(N(0), N(d->enemy_obj.speed));
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
}

// [DR-1.0.1 #343] LE-2's paint is GET CARGO's own box, seen by its snapshot (CP_343 D-8).
static bool snap_area_is_pattern(const uint8_t *pic)
{
    for (int y = 0; y < OP_H; y++) {
        for (int x = 0; x < OP_W; x++) {
            if (pic[(OP_Y1 + y) * W + OP_X1 + x] != spat(OP_X1 + x, OP_Y1 + y)) {
                return false;
            }
        }
    }
    return true;
}

// LE-2 (CP_342 F-11; TA-1.0.1.11 AD-13): the layer holds the area's 21,307 bytes, the tail its
// sentinel; the area restored after the boxes and the stubs. [DR-1.0.1 #343] After GET CARGO's
// box, which its snapshot shows over the area, and the items' asks (CP_343 D-8).
UTEST(loot, LE_2_layer)
{
    ASSERT_TRUE(begin("le2", false));
    base_e();
    lists_say("k", ""); // [DR-1.0.1 #343] GET CARGO's box drawn over the area
    int16_t n_erase = tgt->n_erase;
    loot_enemy_ship();
    ASSERT_EQ(N(1), N(snap_n));
    EXPECT_FALSE(snap_area_is_pattern(snaps[0]));
    bool held = true;
    for (int y = 0; y < OP_H; y++) {
        for (int x = 0; x < OP_W; x++) {
            held = held && save_op[y * OP_W + x] == spat(OP_X1 + x, OP_Y1 + y);
        }
    }
    EXPECT_TRUE(held);
    bool tail_kept = true; // [DR-1.0.1 #343] renamed: tail() is CP_343's
    for (size_t i = (size_t)OP_W * OP_H; i < SAVE_OP; i++) {
        tail_kept = tail_kept && save_op[i] == 0xEE;
    }
    EXPECT_TRUE(tail_kept);
    EXPECT_TRUE(area_is_pattern());
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    EXPECT_EQ(N(tail(SEED, 1)), N(g_rand.seed)); // [DR-1.0.1 #343] the items' draws
}

// LE-3 (CP_342 D-4): kind 6, then kind 5. Kind 6: no reward, no clear, no ask, no stub, the end
// applied. Kind 5: E's path.
UTEST(loot, LE_3_citadel_kind)
{
    ASSERT_TRUE(begin("le3", false));
    base_e();
    g_world.dgroup.enemy_obj.kind = 6;
    g_world.game.mission_encounter = 1;
    g_world.game.mission.state = 1;
    loot_enemy_ship();
    EXPECT_TRUE(log_empty("LE-3 kind 6"));
    EXPECT_EQ(N(1), N(g_world.game.mission.state));
    EXPECT_EQ(N(1), N(g_world.game.mission_encounter));
    EXPECT_EQ(N(TABLE_BEFORE), N(g_world.enemy_crew_hp[0]));
    EXPECT_EQ(N(TABLE_BEFORE), N(g_world.enemy_crew_hp[143]));
    EXPECT_EQ(N(0x81), N(g_world.game.flags));

    ASSERT_TRUE(begin("le3", false));
    base_e();
    loot_enemy_ship();
    // [DR-1.0.1 #343] The lists and tail in place of the stubs (CP_343 D-8).
    const char *const want_log[2] = {ask_take_l, list_c1};
    (void)tail(SEED, 1);
    EXPECT_TRUE(LOG_TAIL("LE-3 kind 5", want_log));
    EXPECT_EQ(N(0x81), N(g_world.game.flags));
}

// LE-4 (CP_342 F-12): a mission encounter's reward with the 8-bit prestige and the 32-bit xp, then
// none without one.
UTEST(loot, LE_4_reward)
{
    for (int enc = 1; enc >= 0; enc--) {
        ASSERT_TRUE(begin("le4", false));
        base_e();
        g_world.game.mission_encounter = (uint8_t)enc;
        g_world.game.mission.state = 0x01;
        g_party.crew[0].prestige = 127;
        g_party.crew[0].xp = 0xFC18;
        loot_enemy_ship();
        EXPECT_EQ(N(enc != 0 ? 0x09 : 0x01), N(g_world.game.mission.state));
        EXPECT_EQ(N(enc != 0 ? -128 : 127), N(g_party.crew[0].prestige));
        EXPECT_EQ(N(enc != 0 ? 0x10000 : 0xFC18), N(g_party.crew[0].xp));
        EXPECT_EQ(N(0), N(g_world.game.mission_encounter));
    }
}

// LE-5 (CP_342 F-12): all 144 enemy entries 0.
UTEST(loot, LE_5_table_cleared)
{
    ASSERT_TRUE(begin("le5", false));
    base_e();
    loot_enemy_ship();
    bool zero = true;
    for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        zero = zero && g_world.enemy_crew_hp[k] == 0;
    }
    EXPECT_TRUE(zero);
    EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[143]));
}

// LE-6 (CP_342 F-3): capacity, type and enemy helm: (a) 1, 10, 3; (b) 0, 10, 3; (c) FFFFh, 10, 3;
// (d) 1, 11, 3; (e) 1, 12, 0; every ask answered no. [DR-1.0.1 #343] (CP_343 §4, D-8; GD-1.0.1
// PD-96, AC-31): the lists and tail in place of the stubs: (a) GET CARGO's MAX 1 TONS; (c) the
// wrapped space's GET SHIP WEAPONS and MAX 25164 TONS; every GET CARGO an empty hold's, its "NONE"
// in colour 1 (snapshot), and tail's draws after it.
UTEST(loot, LE_6_space_and_type)
{
    static const char *const ask_helm = "ask: YOU HAVE A MINOR HELM, THEY HAVE A MINOR HELM, TAKE?";
    static const char *const list_cmax = "list: GET CARGO - MAX 25164 TONS";
    static const int16_t capacity[5] = {1, 0, -1, 1, 1};
    static const uint8_t type[5] = {10, 10, 10, 11, 12};
    static const uint8_t helm[5] = {3, 3, 3, 3, 0};
    const char *const want_a[3] = {ask_take_l, ask_helm, list_c1};
    const char *const want_b[1] = {ask_take_l};
    const char *const want_c[4] = {ask_take_l, ask_helm, list_w, list_cmax};
    const char *const want_d[1] = {list_c1};
    const char *const want_e[2] = {ask_take_l, list_c1};
    for (size_t i = 0; i < COUNT(capacity); i++) {
        ASSERT_TRUE(begin("le6", false));
        base_e();
        g_world.game.ship.cargo_capacity = capacity[i];
        g_world.game.enemy.type = type[i];
        g_world.game.enemy.helm = helm[i];
        lists_say(i == 2 ? "" : "k", "k");
        int16_t n_erase = tgt->n_erase;
        loot_enemy_ship();
        (void)tail(SEED, 1);
        if (i == 0) {
            EXPECT_TRUE(LOG_TAIL("LE-6 (a)", want_a));
        } else if (i == 1) {
            EXPECT_TRUE(LOG_TAIL("LE-6 (b)", want_b));
        } else if (i == 2) {
            EXPECT_TRUE(LOG_TAIL("LE-6 (c)", want_c));
        } else if (i == 3) {
            EXPECT_TRUE(LOG_TAIL("LE-6 (d)", want_d));
        } else {
            EXPECT_TRUE(LOG_TAIL("LE-6 (e)", want_e));
        }
        if (i != 1) {
            ASSERT_EQ(N(1), N(snap_n));
            EXPECT_TRUE(list_has(snaps[0], 1));
            EXPECT_FALSE(list_has(snaps[0], 0x1E));
        }
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    }
}

// LE-7 (GD-1.0.1 §13; CP_342 F-3): TAKE yes, A's helm 3, B's 4, B's capacity 0: the old ship's
// helm offered on the old ship's space.
UTEST(loot, LE_7_old_ship_helm)
{
    ASSERT_TRUE(begin("le7", false));
    base_e();
    g_world.game.ship.helm = 3;
    g_world.game.enemy.helm = 4;
    g_world.game.enemy.cargo_capacity = 0;
    say("y");
    loot_enemy_ship();
    // [DR-1.0.1 #343] The list and tail in place of the stubs (CP_343 D-8); the swap's
    // ship_speed_update draws nothing for helm 4.
    const char *const want_log[5] = {ask_take_l, log_flag, box_flag,
                                     "ask: YOU HAVE A MAJOR HELM, THEY HAVE A MINOR HELM, TAKE?",
                                     list_c1};
    (void)tail(SEED, 1);
    EXPECT_TRUE(LOG_TAIL("LE-7", want_log));
}

// LE-8 (GD-1.0.1 AC-21; CP_342 F-14): stage 7 with count 5 and 6; stages 2 and 8 with trigger 0.
UTEST(loot, LE_8_stage_7)
{
    static const int16_t stage[4] = {7, 7, 2, 8};
    static const int16_t count[4] = {5, 6, 5, 6};
    static const int16_t want_stage[4] = {7, 9, 2, 8};
    static const int16_t want_arg[4] = {3, 0, 3, 3};
    static const int16_t want_trigger[4] = {1, 1, 0, 0};
    static const int16_t want_count[4] = {5, 0, 5, 6};
    for (size_t i = 0; i < COUNT(stage); i++) {
        ASSERT_TRUE(begin("le8", false));
        base_e();
        WorldDgroup *d = &g_world.dgroup;
        d->story_stage = stage[i];
        d->story_arg = 3;
        d->story_trigger = 0;
        d->story_count = count[i];
        loot_enemy_ship();
        EXPECT_EQ(N(want_stage[i]), N(d->story_stage));
        EXPECT_EQ(N(want_arg[i]), N(d->story_arg));
        EXPECT_EQ(N(want_trigger[i]), N(d->story_trigger));
        EXPECT_EQ(N(want_count[i]), N(d->story_count));
    }
}

// The current game's DEFAULT.PIM against the zero file with item at its start (NULL: none).
static bool pim_is(const uint8_t *item)
{
    static uint8_t want[PIM_BYTES];
    memset(want, 0, sizeof want);
    if (item != NULL) {
        memcpy(want, item, ITEM_SIZE);
    }
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", cur);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    bool ok = got != NULL && n == sizeof want && memcmp(got, want, sizeof want) == 0;
    host_free(got);
    if (!ok) {
        fprintf(stderr, "DEFAULT.PIM is not the expected file (%zu bytes)\n", n);
    }
    return ok;
}

// LE-9 (S) (GD-1.0.1 AC-21; CP_342 D-4 step 7): stage 3 with kind 6: ITEMS.ITM's 7Dh (the fired
// counters F6h) the captain's first item, the box, stage 4, argument 0, trigger 1. Stage 3 with
// kind 5 and stage 2 with kind 6: no sceptre, the stage kept.
UTEST(loot, LE_9_sceptre)
{
    SANDBOX_CASE();
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/ART/ITEMS.ITM", game_dir());
    size_t n = 0;
    uint8_t *items = host_load_file(path, &n);
    ASSERT_TRUE(items != NULL && n >= (size_t)(0x7D + 1) * ITEM_SIZE);
    uint8_t sceptre[ITEM_SIZE];
    memcpy(sceptre, items + (size_t)0x7D * ITEM_SIZE, ITEM_SIZE);
    host_free(items);
    sceptre[0x3B] = 0xF6;
    sceptre[0x3C] = 0xF6;
    static const int16_t stage[3] = {3, 3, 2};
    static const uint8_t kind[3] = {6, 5, 6};
    for (size_t i = 0; i < COUNT(stage); i++) {
        ASSERT_TRUE(begin("le9", true));
        base_e();
        WorldDgroup *d = &g_world.dgroup;
        d->story_stage = stage[i];
        d->story_arg = 3;
        d->story_trigger = 0;
        d->enemy_obj.kind = kind[i];
        int16_t n_erase = tgt->n_erase;
        loot_enemy_ship();
        if (i == 0) {
            EXPECT_TRUE(pim_is(sceptre));
            static const char *const want_log[1] = {"box: KARA, YOU FIND A SCEPTRE."};
            EXPECT_TRUE(LOG_IS("LE-9", want_log));
            EXPECT_EQ(N(4), N(d->story_stage));
            EXPECT_EQ(N(0), N(d->story_arg));
            EXPECT_EQ(N(1), N(d->story_trigger));
        } else {
            EXPECT_TRUE(pim_is(NULL));
            EXPECT_EQ(N(stage[i]), N(d->story_stage));
            EXPECT_EQ(N(3), N(d->story_arg));
            EXPECT_EQ(N(0), N(d->story_trigger));
            // [DR-1.0.1 #343] No sceptre's box; kind 5 loots, with its "YOU FIND NO GOLD." box.
            for (size_t k = 0; k < log_n && k < LOG_MAX; k++) {
                EXPECT_TRUE(strstr(log_names[k], "SCEPTRE") == NULL);
            }
        }
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    }
}

// LE-10 (CP_342 F-10): (a) not docking out of combat: the nine freed, none loaded. (b) docking in
// combat: the nine kept. (c) (S) not docking in combat, picture 0: shp0s0-8 loaded. (d) (S) as
// (c), the citadel's picture 'b' with kind 6: [0] alone. (e) combat_state 0: none loaded.
UTEST(loot, LE_10_images)
{
    ASSERT_TRUE(begin("le10", false));
    base_e();
    loot_enemy_ship();
    EXPECT_TRUE(images_null());
    EXPECT_TRUE(g_sf3.enemy_ship_images[8] == NULL);

    ASSERT_TRUE(begin("le10", false));
    base_e();
    g_world.dgroup.docking = 1;
    g_world.dgroup.combat_state = 1;
    uint8_t *kept[9];
    memcpy(kept, g_sf3.enemy_ship_images, sizeof kept);
    loot_enemy_ship();
    EXPECT_EQ(0, memcmp(kept, g_sf3.enemy_ship_images, sizeof kept));

    ASSERT_TRUE(begin("le10", false));
    base_e();
    g_world.dgroup.combat_state = 0;
    loot_enemy_ship();
    EXPECT_TRUE(images_null());

    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: (c) and (d) need the sandbox's SHP0S0-8, CITADEL");
    }
    ASSERT_TRUE(begin("le10", true));
    base_e();
    g_world.dgroup.combat_state = 1;
    g_world.game.enemy.picture = 0;
    loot_enemy_ship();
    bool loaded = true;
    for (int i = 0; i < 9; i++) {
        loaded = loaded && g_sf3.enemy_ship_images[i] != NULL;
    }
    EXPECT_TRUE(loaded);
    EXPECT_TRUE(g_sf3.enemy_ship_images[8] != NULL);

    ASSERT_TRUE(begin("le10", true));
    base_e();
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.enemy_obj.kind = 6;
    g_world.game.enemy.picture = 'b';
    loot_enemy_ship();
    EXPECT_TRUE(g_sf3.enemy_ship_images[0] != NULL);
    bool rest_null = true;
    for (int i = 1; i < 9; i++) {
        rest_null = rest_null && g_sf3.enemy_ship_images[i] == NULL;
    }
    EXPECT_TRUE(rest_null);
}

// LE-11 (CP_342 D-4 step 5): flags 81h; intent, ram_order and both speeds 0.
UTEST(loot, LE_11_end)
{
    ASSERT_TRUE(begin("le11", false));
    base_e();
    loot_enemy_ship();
    EXPECT_EQ(N(0x81), N(g_world.game.flags));
    EXPECT_EQ(N(0), N(g_world.game.enemy_intent));
    EXPECT_EQ(N(0), N(g_world.game.ram_order));
    EXPECT_EQ(N(0), N(g_world.dgroup.ship_obj.speed));
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.speed));
}

// ------------------------------------------------- [DR-1.0.1 #343] LW: loot_weapons_pick

static uint32_t lw_space;

static void lw_call(void) { loot_weapons_pick(&lw_space, g_world.game.enemy_weapons); }

// A weapon row as "%-30.30s" pads it.
static void pad30(char out[64], const char *name) { snprintf(out, 64, "%-30.30s", name); }

// W with the enemy's weapon k given an id (100 + k) for each k in ids.
static bool lw_begin(const char *leaf, const int *ids, size_t n)
{
    if (!begin(leaf, false) || !ref_make()) {
        return false;
    }
    fixture_w();
    for (size_t i = 0; i < n; i++) {
        g_world.game.enemy_weapons[ids[i]].id = (int16_t)(100 + ids[i]);
    }
    lw_space = SPACE_W;
    return true;
}

// LW-1 (CP_343 F-1; TA-1.0.1.11 §4.5): space 4000: no list, the target the pattern, passthrough 0,
// space kept; 4001 and FFFFF060h (an overfull hold's wrap): GET SHIP WEAPONS.
UTEST(loot, LW_1_space)
{
    static const uint32_t spaces[3] = {4000, 4001, 0xFFFFF060u};
    for (size_t i = 0; i < COUNT(spaces); i++) {
        ASSERT_TRUE(lw_begin("lw1", NULL, 0));
        lw_space = spaces[i];
        int16_t n_erase = tgt->n_erase;
        lw_call();
        if (i == 0) {
            EXPECT_TRUE(log_empty("LW-1 4000"));
            EXPECT_TRUE(target_is_pattern());
        } else {
            const char *const want[1] = {list_w};
            EXPECT_TRUE(LOG_IS("LW-1", want));
        }
        EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
        EXPECT_EQ(N(spaces[i]), N(lw_space));
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    }
}

// LW-2 (GD-1.0.1 PD-56, AC-32; CP_343 F-2, F-5): ids at 0 and 2 (1 empty); d, k, t: rows "EW0"
// and "EW2" padded to 30, the second current; our slot 2 takes ew[2] and the enemy's slots[2], not
// [1]; space 1, gunners 10, spare 6, count 3; the rest of the World and the party unchanged.
UTEST(loot, LW_2_row_after_empty_slot)
{
    static const int ids[2] = {0, 2};
    ASSERT_TRUE(lw_begin("lw2", ids, COUNT(ids)));
    lists_say("dkt", "");
    want_now();
    int16_t n_erase = tgt->n_erase;
    lw_call();
    const char *const want_log[1] = {list_w};
    EXPECT_TRUE(LOG_IS("LW-2", want_log));
    ASSERT_EQ(N(1), N(snap_n));
    char r0[64];
    char r1[64];
    pad30(r0, "EW0");
    pad30(r1, "EW2");
    char *rows[2] = {r0, r1};
    ref_ws_list(rows, 2, 1, 0);
    EXPECT_TRUE(ws_list_equal(snaps[0]));
    memcpy(&want_w.game.weapons[2], &want_w.game.enemy_weapons[2], sizeof(ITEM));
    memcpy(&want_w.game.ship.slots[2], &want_w.game.enemy.slots[2], sizeof(SHIP_SLOT));
    want_w.game.weapon_count = 3;
    want_p.gunners = 10;
    want_p.spare_crew = 6;
    EXPECT_TRUE(unchanged("LW-2"));
    EXPECT_EQ(N(102), N(g_world.game.weapons[2].id));
    EXPECT_EQ(N(52), N(g_world.game.ship.slots[2].item));
    EXPECT_EQ(N(1), N(lw_space));
    EXPECT_EQ(N(10), N(g_party.gunners));
    EXPECT_EQ(N(6), N(g_party.spare_crew));
    EXPECT_EQ(N(3), N(g_world.game.weapon_count));
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
}

// LW-3 (CP_343 F-5): ours [0..8] filled, [9] free; ids at 3 and 5; t: slot 9 takes row 0's weapon
// and slot (ew[3], the enemy's slots[3]).
UTEST(loot, LW_3_last_slot_free)
{
    static const int ids[2] = {3, 5};
    ASSERT_TRUE(lw_begin("lw3", ids, COUNT(ids)));
    for (int s = 0; s < 9; s++) {
        g_world.game.weapons[s].id = (int16_t)(1 + s);
    }
    lists_say("t", "");
    lw_call();
    EXPECT_EQ(0, memcmp(&g_world.game.weapons[9], &g_world.game.enemy_weapons[3], sizeof(ITEM)));
    EXPECT_EQ(0,
              memcmp(&g_world.game.ship.slots[9], &g_world.game.enemy.slots[3], sizeof(SHIP_SLOT)));
    EXPECT_EQ(N(303), N(g_world.game.ship.slots[9].x));
    EXPECT_EQ(N(3), N(g_world.game.weapon_count));
}

// LW-4 (CP_343 F-5.3): all ten of ours filled; t: "SHIP CANNOT HOLD MORE WEAPONS"; the World, the
// party and space unchanged.
UTEST(loot, LW_4_no_slot)
{
    static const int ids[1] = {4};
    ASSERT_TRUE(lw_begin("lw4", ids, COUNT(ids)));
    for (int s = 0; s < 10; s++) {
        g_world.game.weapons[s].id = (int16_t)(1 + s);
    }
    lists_say("t", "");
    want_now();
    int16_t n_erase = tgt->n_erase;
    lw_call();
    const char *const want_log[2] = {list_w, "box: SHIP CANNOT HOLD MORE WEAPONS"};
    EXPECT_TRUE(LOG_IS("LW-4", want_log));
    EXPECT_TRUE(unchanged("LW-4"));
    EXPECT_EQ(N(SPACE_W), N(lw_space));
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
}

// LW-5 (CP_343 F-5): the new slot's crew 3 with spare 4, 3 and 2, crew 0 with spare -1: spare 1, 0,
// 0, 0; gunners 32767 with crew 1: -32768; count 255: 0.
UTEST(loot, LW_5_crew)
{
    static const int16_t crew[6] = {3, 3, 3, 0, 1, 1};
    static const int16_t spare[6] = {4, 3, 2, -1, 9, 9};
    static const int16_t gunners[6] = {7, 7, 7, 7, 32767, 7};
    static const uint8_t count[6] = {2, 2, 2, 2, 2, 255};
    static const int16_t want_spare[6] = {1, 0, 0, 0, 8, 8};
    static const int16_t want_gunners[6] = {10, 10, 10, 7, -32768, 8};
    static const uint8_t want_count[6] = {3, 3, 3, 3, 3, 0};
    static const int ids[1] = {0};
    for (size_t i = 0; i < COUNT(crew); i++) {
        ASSERT_TRUE(lw_begin("lw5", ids, COUNT(ids)));
        g_world.game.enemy.slots[0].crew = crew[i];
        g_party.spare_crew = spare[i];
        g_party.gunners = gunners[i];
        g_world.game.weapon_count = count[i];
        lists_say("t", "");
        lw_call();
        EXPECT_EQ(N(want_spare[i]), N(g_party.spare_crew));
        EXPECT_EQ(N(want_gunners[i]), N(g_party.gunners));
        EXPECT_EQ(N(want_count[i]), N(g_world.game.weapon_count));
        EXPECT_EQ(N(1), N(lw_space));
    }
}

// LW-6 (CP_343 F-4): x, then ESC, then a right click: the World, the party and space unchanged.
UTEST(loot, LW_6_no_take)
{
    static const char *const scripts[3] = {"x", "e", "r"};
    static const int ids[1] = {1};
    for (size_t i = 0; i < COUNT(scripts); i++) {
        ASSERT_TRUE(lw_begin("lw6", ids, COUNT(ids)));
        lists_say(scripts[i], "");
        want_now();
        lw_call();
        const char *const want_log[1] = {list_w};
        EXPECT_TRUE(LOG_IS("LW-6", want_log));
        EXPECT_TRUE(unchanged("LW-6"));
        EXPECT_EQ(N(SPACE_W), N(lw_space));
        EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
    }
}

// LW-7 (TA-1.0.1.11 AD-13; C3:Q-3; CP_343 F-11): no id; k, t: the list "NONE" at count 0 in 1Eh,
// the code's colour (1Eh present, 1 absent); TAKE takes nothing and shows no box.
UTEST(loot, LW_7_none)
{
    ASSERT_TRUE(lw_begin("lw7", NULL, 0));
    lists_say("kt", "");
    want_now();
    int16_t n_erase = tgt->n_erase;
    lw_call();
    const char *const want_log[1] = {list_w};
    EXPECT_TRUE(LOG_IS("LW-7", want_log));
    ASSERT_EQ(N(1), N(snap_n));
    char none[8] = "NONE";
    char *rows[1] = {none};
    ref_ws_list(rows, 0, 0, 0);
    EXPECT_TRUE(ws_list_equal(snaps[0]));
    EXPECT_TRUE(list_has(snaps[0], 0x1E));
    EXPECT_FALSE(list_has(snaps[0], 1));
    EXPECT_TRUE(unchanged("LW-7"));
    EXPECT_EQ(N(SPACE_W), N(lw_space));
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
}

// LW-8 (GD-1.0.1 PD-56; CP_343 F-2): ten ids, ew[9]'s name 31 bytes without a NUL; n, k, t: the ten
// rows with ew[9] cut to 30, the last current; our slot 2 takes ew[9] and the enemy's slots[9].
UTEST(loot, LW_8_last_row)
{
    static const int ids[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    ASSERT_TRUE(lw_begin("lw8", ids, COUNT(ids)));
    memset(g_world.game.enemy_weapons[9].name, 'Z', sizeof g_world.game.enemy_weapons[9].name);
    lists_say("nkt", "");
    lw_call();
    ASSERT_EQ(N(1), N(snap_n));
    static char text[10][64];
    char *rows[10];
    for (int k = 0; k < 10; k++) {
        char name[16];
        snprintf(name, sizeof name, "EW%d", k);
        pad30(text[k], k == 9 ? "ZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZ" : name);
        rows[k] = text[k];
    }
    EXPECT_EQ(N(30), N(strlen(text[9])));
    ref_ws_list(rows, 10, 9, 0);
    EXPECT_TRUE(ws_list_equal(snaps[0]));
    EXPECT_EQ(0, memcmp(&g_world.game.weapons[2], &g_world.game.enemy_weapons[9], sizeof(ITEM)));
    EXPECT_EQ(0,
              memcmp(&g_world.game.ship.slots[2], &g_world.game.enemy.slots[9], sizeof(SHIP_SLOT)));
}

// LW-9 (CP_343 F-5.4): after x the panel's next (the sentinel) drawn over the pattern, passthrough
// 0; with next NULL nothing drawn there and no fault.
UTEST(loot, LW_9_panel_next)
{
    static const int ids[1] = {1};
    ASSERT_TRUE(lw_begin("lw9", ids, COUNT(ids)));
    lists_say("x", "");
    EXPECT_TRUE(sentinel_is_pattern());
    lw_call();
    EXPECT_FALSE(sentinel_is_pattern());
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));

    ASSERT_TRUE(lw_begin("lw9", ids, COUNT(ids)));
    g_panel_last_button->next = NULL;
    lists_say("x", "");
    lw_call();
    EXPECT_TRUE(sentinel_is_pattern());
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
}

// [DR-1.0.1 #351] The picture got equal to want's in (x1, y1)-(x2, y2).
static bool pictures_equal(const char *what, const uint8_t *got, const uint8_t *want, int x1,
                           int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (got[y * W + x] != want[y * W + x]) {
                fprintf(stderr, "%s: (%d, %d) is %02Xh, want %02Xh\n", what, x, y, got[y * W + x],
                        want[y * W + x]);
                return false;
            }
        }
    }
    return true;
}

// [DR-1.0.1 #351] LW-10 (CP_343 F-3): the box round the list, the slider and the buttons: the
// raised panel at (B2h, 19h) 87h x 74h and the title "GET SHIP WEAPONS" 84h wide at (B0h, 1Bh) on
// the pattern, the pattern outside the panel's frame; the marked area (B0h, 17h)-(13Ch, the
// target's bottom) on the presented screen.
UTEST(loot, LW_10_box)
{
    static const int ids[1] = {0};
    ASSERT_TRUE(lw_begin("lw10", ids, COUNT(ids)));
    lists_say("kx", "");
    lw_call();
    ASSERT_EQ(N(1), N(snap_n));
    ref_on();
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = 0xB2;
    panel.y = 0x19;
    panel.w = 0x87;
    panel.h = 0x74;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
    gui_draw_title(0x84, 0xB0, 0x1B, "GET SHIP WEAPONS");
    ref_off();
    EXPECT_TRUE(region_equal("box's top", snaps[0], 0xB0, 0x17, 0x13C, 0x23));
    EXPECT_TRUE(region_equal("box's left", snaps[0], 0xB0, 0x17, 0xB4, 0x90));
    EXPECT_TRUE(region_equal("box's right", snaps[0], 0x137, 0x17, 0x13C, 0x90));
    EXPECT_TRUE(region_equal("box's bottom", snaps[0], 0xB0, 0x8C, 0x13C, 0x90));
    EXPECT_TRUE(pictures_equal("presented", shown[0], snaps[0], 0xB0, 0x17, 0x13C, H - 1));
}

// [DR-1.0.1 #351] LW-11 (CP_343 F-3): the rows in font 1, the normal one: with the tiny font a
// wider one, the list is drawn as with it the same.
UTEST(loot, LW_11_list_font)
{
    static FONT *wide;
    if (wide == NULL) {
        wide = font_make(6, 5);
    }
    static const int ids[2] = {0, 2};
    ASSERT_TRUE(lw_begin("lw11", ids, COUNT(ids)));
    g_font_tiny = wide;
    lists_say("kx", "");
    lw_call();
    ASSERT_EQ(N(1), N(snap_n));
    char r0[64];
    char r1[64];
    pad30(r0, "EW0");
    pad30(r1, "EW2");
    char *rows[2] = {r0, r1};
    ref_ws_list(rows, 2, 0, 0);
    EXPECT_TRUE(ws_list_equal(snaps[0]));
}

// [DR-1.0.1 #351] Ten weapons named "EW<k>": their padded rows.
static char ten_text[10][64];
static char *ten_rows[10];

static bool lw_ten(const char *leaf)
{
    static const int ids[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    for (int k = 0; k < 10; k++) {
        char name[16];
        snprintf(name, sizeof name, "EW%d", k);
        pad30(ten_text[k], name);
        ten_rows[k] = ten_text[k];
    }
    return lw_begin(leaf, ids, COUNT(ids));
}

// [DR-1.0.1 #351] LW-12 (CP_343 F-4; WEAPON STATUS's slider): ten weapons (the knob 0-10, 8 to a
// row): a click on the track below the knob takes it to 10-20 and, not dragged, the list follows to
// row 1, which TAKE takes.
UTEST(loot, LW_12_slider_click)
{
    ASSERT_TRUE(lw_ten("lw12"));
    lists_say("BU......kt", "");
    lw_call();
    ASSERT_EQ(N(1), N(snap_n));
    ref_ws_slider(10, 20);
    EXPECT_TRUE(ws_slider_equal(snaps[0]));
    ref_ws_list(ten_rows, 10, 1, 0);
    EXPECT_TRUE(ws_list_equal(snaps[0]));
    EXPECT_EQ(0, memcmp(&g_world.game.weapons[2], &g_world.game.enemy_weapons[1], sizeof(ITEM)));
}

// [DR-1.0.1 #351] LW-13 (CP_343 F-4): ten weapons: the knob pressed, held and moved to row 72 of
// the track (72 - 1 - 5: 66-76); the list follows to row 76 / 8 = 9. The drag's own loop reads
// every event until the release and leaves its result unread: ESCs pressed while the knob is held
// do not close the list. After the release TAKE takes the last weapon.
UTEST(loot, LW_13_slider_drag)
{
    ASSERT_TRUE(lw_ten("lw13"));
    lists_say("P...MF...............U...kt", "");
    lw_call();
    ASSERT_EQ(N(1), N(snap_n));
    ref_ws_slider(66, 76);
    EXPECT_TRUE(ws_slider_equal(snaps[0]));
    ref_ws_list(ten_rows, 10, 9, 0);
    EXPECT_TRUE(ws_list_equal(snaps[0]));
    EXPECT_EQ(0, memcmp(&g_world.game.weapons[2], &g_world.game.enemy_weapons[9], sizeof(ITEM)));
}

// [DR-1.0.1 #351] LW-14 (CP_343 F-1, F-2, F-5): ten weapons and x: every block freed; a present
// mouse hidden once before is hidden once after (the hide before the box, the show after it).
UTEST(loot, LW_14_blocks_and_mouse)
{
    ASSERT_TRUE(lw_ten("lw14"));
    lists_say("x", "");
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    size_t live = mem_test_live();
    lw_call();
    int16_t hidden = g_mouse_hide_count;
    g_mouse_present = 0;
    g_mouse_hide_count = 0;
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(1), N(hidden));
}

// [DR-1.0.1 #351] LW-15 (CP_343 F-2): the walk stops at slot 9: of eleven items with ids at 0 and
// 10, the list has the first alone.
UTEST(loot, LW_15_ten_slots)
{
    ASSERT_TRUE(lw_begin("lw15", NULL, 0));
    static ITEM items[11];
    memset(items, 0, sizeof items);
    items[0].id = 1;
    snprintf(items[0].name, sizeof items[0].name, "FIRST");
    items[10].id = 2;
    snprintf(items[10].name, sizeof items[10].name, "PAST");
    lists_say("kx", "");
    loot_weapons_pick(&lw_space, items);
    ASSERT_EQ(N(1), N(snap_n));
    char r0[64];
    pad30(r0, "FIRST");
    char *rows[1] = {r0};
    ref_ws_list(rows, 1, 0, 0);
    EXPECT_TRUE(ws_list_equal(snaps[0]));
}

// --------------------------------------------------- [DR-1.0.1 #343] LC: loot_cargo_pick

static uint32_t lc_space;

static void lc_call(void) { loot_cargo_pick(&lc_space); }

// The current game's file byte for byte want's n bytes (want NULL: the file missing).
static bool cur_is(const char *row, const char *file, const uint8_t *want, size_t n)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", cur, file);
    size_t len = 0;
    uint8_t *got = host_load_file(path, &len);
    bool ok = want == NULL ? got == NULL : got != NULL && len == n && memcmp(got, want, n) == 0;
    host_free(got);
    if (!ok) {
        fprintf(stderr, "%s: %s is not the expected file (%zu bytes, want %zu)\n", row, file, len,
                n);
    }
    return ok;
}

// A cargo file's bytes: the count word, then the records.
static uint8_t want_buf[2 + 8 * CARGO_SIZE];

static size_t crg_bytes(const CARGO *recs, int n)
{
    put16(want_buf, n);
    for (int i = 0; i < n; i++) {
        world_cargo_write(&recs[i], want_buf + 2 + (size_t)i * CARGO_SIZE);
    }
    return 2 + (size_t)n * CARGO_SIZE;
}

#define CRG_IS(row, file, ...)                                                                     \
    do {                                                                                           \
        const CARGO recs_[] = {__VA_ARGS__};                                                       \
        size_t n_ = crg_bytes(recs_, (int)COUNT(recs_));                                           \
        EXPECT_TRUE(cur_is((row), (file), want_buf, n_));                                          \
    } while (0)

// A record with another amount.
static CARGO with_amount(const CARGO *c, uint16_t amount)
{
    CARGO out = *c;
    out.amount = amount;
    return out;
}

static bool lc_begin(const char *leaf)
{
    if (!begin(leaf, false) || !ref_make() || !fixture_c()) {
        return false;
    }
    lc_space = SPACE_C;
    return true;
}

static const char *const list_c5 = "list: GET CARGO - MAX 5 TONS";

// Fixture C's rows.
static char c_row0[] = "R0~66~0.7 TONS";
static char c_row1[] = "R1~66~1.2 TONS";
static char c_row2[] = "R2~66~0.5 TONS";

// LC-1 (GD-1.0.1 PD-42, PD-57, PD-81, AC-31; CP_343 F-10): Space on row 1, then TAKE: every record
// whole to DEFAULT.CRG in the file's order (the mark unread), OP.CRG the bare count 0; space less
// 10,000.
UTEST(loot, LC_1_take_all)
{
    ASSERT_TRUE(lc_begin("lc1"));
    lists_say("dst", "");
    int16_t n_erase = tgt->n_erase;
    lc_call();
    const char *const want_log[1] = {list_c5};
    EXPECT_TRUE(LOG_IS("LC-1", want_log));
    CRG_IS("LC-1", "DEFAULT.CRG", c_d0, c_recs[0], c_recs[1], c_recs[2]);
    static const uint8_t empty[2] = {0, 0};
    EXPECT_TRUE(cur_is("LC-1", "OP.CRG", empty, sizeof empty));
    EXPECT_EQ(N(10000), N(lc_space));
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
}

// LC-2 (GD-1.0.1 PD-42, PD-57; CP_343 F-10): space 6000: R0 whole, R1 cut to 3000; OP.CRG R1's
// rest (2000) and R2, their other bytes kept; space 0.
UTEST(loot, LC_2_cut)
{
    ASSERT_TRUE(lc_begin("lc2"));
    lc_space = 6000;
    lists_say("t", "");
    lc_call();
    CRG_IS("LC-2", "DEFAULT.CRG", c_d0, c_recs[0], with_amount(&c_recs[1], 3000));
    CRG_IS("LC-2", "OP.CRG", with_amount(&c_recs[1], 2000), c_recs[2]);
    EXPECT_EQ(N(0), N(lc_space));
}

// LC-3 (CP_343 F-10): space 8000 (R0 and R1 whole, OP.CRG R2 alone), 7999 (R1 cut to 4999, rest
// 1), 8001 (R2 cut to 1, OP.CRG R2 1999).
UTEST(loot, LC_3_space_edges)
{
    ASSERT_TRUE(lc_begin("lc3"));
    lc_space = 8000;
    lists_say("t", "");
    lc_call();
    CRG_IS("LC-3 8000", "DEFAULT.CRG", c_d0, c_recs[0], c_recs[1]);
    CRG_IS("LC-3 8000", "OP.CRG", c_recs[2]);
    EXPECT_EQ(N(0), N(lc_space));

    ASSERT_TRUE(lc_begin("lc3"));
    lc_space = 7999;
    lists_say("t", "");
    lc_call();
    CRG_IS("LC-3 7999", "DEFAULT.CRG", c_d0, c_recs[0], with_amount(&c_recs[1], 4999));
    CRG_IS("LC-3 7999", "OP.CRG", with_amount(&c_recs[1], 1), c_recs[2]);
    EXPECT_EQ(N(0), N(lc_space));

    ASSERT_TRUE(lc_begin("lc3"));
    lc_space = 8001;
    lists_say("t", "");
    lc_call();
    CRG_IS("LC-3 8001", "DEFAULT.CRG", c_d0, c_recs[0], c_recs[1], with_amount(&c_recs[2], 1));
    CRG_IS("LC-3 8001", "OP.CRG", with_amount(&c_recs[2], 1999));
    EXPECT_EQ(N(0), N(lc_space));
}

// LC-4 (GD-1.0.1 PD-57; CP_343 F-10): space 0: nothing appended; OP.CRG's three rewritten byte for
// byte.
UTEST(loot, LC_4_space_0)
{
    ASSERT_TRUE(lc_begin("lc4"));
    lc_space = 0;
    lists_say("t", "");
    lc_call();
    CRG_IS("LC-4", "DEFAULT.CRG", c_d0);
    CRG_IS("LC-4", "OP.CRG", c_recs[0], c_recs[1], c_recs[2]);
    EXPECT_EQ(N(0), N(lc_space));
}

// LC-5 (GD-1.0.1 PD-82; CP_343 F-10): DEFAULT.CRG the word 7FFFh alone, space 6000: DEFAULT.CRG
// unchanged; OP.CRG and space as LC-2's (the refused lines still leave the hold and cost space).
UTEST(loot, LC_5_full_hold)
{
    ASSERT_TRUE(lc_begin("lc5"));
    static const uint8_t full[2] = {0xFF, 0x7F};
    ASSERT_TRUE(put(cur, "DEFAULT.CRG", full, sizeof full));
    lc_space = 6000;
    lists_say("t", "");
    lc_call();
    EXPECT_TRUE(cur_is("LC-5", "DEFAULT.CRG", full, sizeof full));
    CRG_IS("LC-5", "OP.CRG", with_amount(&c_recs[1], 2000), c_recs[2]);
    EXPECT_EQ(N(0), N(lc_space));
}

// LC-6 (TA-1.0.1.11 §4.5; CP_343 F-4): x, then ESC, then a right click: both files and space
// unchanged.
UTEST(loot, LC_6_no_take)
{
    static const char *const scripts[3] = {"x", "e", "r"};
    for (size_t i = 0; i < COUNT(scripts); i++) {
        ASSERT_TRUE(lc_begin("lc6"));
        lists_say(scripts[i], "");
        lc_call();
        CRG_IS("LC-6", "DEFAULT.CRG", c_d0);
        CRG_IS("LC-6", "OP.CRG", c_recs[0], c_recs[1], c_recs[2]);
        EXPECT_EQ(N(SPACE_C), N(lc_space));
    }
}

// LC-7 (GD-1.0.1 PD-96, AC-31; TA-1.0.1.11 AD-13; CP_343 F-11): no OP.CRG, then OP.CRG 00 00; k,
// t: "NONE" at count 0 in colour 1 (1 present, 1Eh absent), the same in both; nothing written.
UTEST(loot, LC_7_empty_hold)
{
    static const uint8_t empty[2] = {0, 0};
    for (int i = 0; i < 2; i++) {
        ASSERT_TRUE(lc_begin("lc7"));
        (void)files_unlink("op.crg");
        if (i == 1) {
            ASSERT_TRUE(put(cur, "OP.CRG", empty, sizeof empty));
        }
        lists_say("kt", "");
        int16_t n_erase = tgt->n_erase;
        lc_call();
        ASSERT_EQ(N(1), N(snap_n));
        char none[8] = "NONE";
        char *rows[1] = {none};
        static int16_t marks[1];
        ref_gc_list(rows, 0, 0, 0, marks);
        EXPECT_TRUE(ws_list_equal(snaps[0]));
        EXPECT_TRUE(list_has(snaps[0], 1));
        EXPECT_FALSE(list_has(snaps[0], 0x1E));
        EXPECT_TRUE(cur_is("LC-7", "OP.CRG", i == 0 ? NULL : empty, sizeof empty));
        CRG_IS("LC-7", "DEFAULT.CRG", c_d0);
        EXPECT_EQ(N(SPACE_C), N(lc_space));
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    }
}

// LC-8 (CP_343 F-8): space 3999, 4000 and FFFFF060h: the titles MAX 0, 1 and 25164 TONS.
UTEST(loot, LC_8_title)
{
    static const uint32_t spaces[3] = {3999, 4000, 0xFFFFF060u};
    static const char *const titles[3] = {"list: GET CARGO - MAX 0 TONS",
                                          "list: GET CARGO - MAX 1 TONS",
                                          "list: GET CARGO - MAX 25164 TONS"};
    for (size_t i = 0; i < COUNT(spaces); i++) {
        ASSERT_TRUE(lc_begin("lc8"));
        lc_space = spaces[i];
        lists_say("t", "");
        lc_call();
        const char *const want_log[1] = {titles[i]};
        EXPECT_TRUE(LOG_IS("LC-8", want_log));
    }
}

// LC-9 (GD-1.0.1 RL-4; TA-1.0.1.11 §4.5, AD-12; CP_343 F-7): amounts 399, 400, 3999, 4000 and
// 65535, a 30-character name (its NUL at [30]) and "AB  ": the rows' weights, the 30 characters
// whole, "AB" trimmed.
UTEST(loot, LC_9_rows)
{
    ASSERT_TRUE(lc_begin("lc9"));
    static const uint16_t amounts[7] = {399, 400, 3999, 4000, 65535, 1, 2};
    static const char *const names[7] = {
        "A", "B", "C", "D", "E", "123456789012345678901234567890", "AB  "};
    CARGO recs[7];
    for (int i = 0; i < 7; i++) {
        cargo_make(&recs[i], 20 + i, (int16_t)(20 + i), amounts[i], names[i]);
    }
    EXPECT_EQ(0, recs[5].name[30]);
    ASSERT_TRUE(crg_put("OP.CRG", recs, 7));
    lists_say("kx", "");
    lc_call();
    ASSERT_EQ(N(1), N(snap_n));
    static char text[7][64] = {"A~66~399 LBS",   "B~66~0.1 TONS",
                               "C~66~0.9 TONS",  "D~66~1.0 TONS",
                               "E~66~16.3 TONS", "123456789012345678901234567890~66~1 LBS",
                               "AB~66~2 LBS"};
    char *rows[7];
    for (int i = 0; i < 7; i++) {
        rows[i] = text[i];
    }
    EXPECT_EQ(N(39), N(strlen(text[5])));
    static int16_t marks[7];
    ref_gc_list(rows, 7, 0, 0, marks);
    EXPECT_TRUE(ws_list_equal(snaps[0]));
}

// A stamped hold of n lines in OP.CRG: record k "R<k>", id k, amount k % 400; and its rows.
enum { STAMP_MAX = 16384 };
static char stamp_text[STAMP_MAX][24];
static char *stamp_rows[STAMP_MAX];
static int16_t stamp_marks[STAMP_MAX];

static bool stamp_put(int n)
{
    size_t len = 2 + (size_t)n * CARGO_SIZE;
    uint8_t *b = malloc(len);
    if (b == NULL) {
        return false;
    }
    put16(b, n);
    for (int k = 0; k < n; k++) {
        char name[16];
        snprintf(name, sizeof name, "R%d", k);
        CARGO c;
        cargo_make(&c, k, (int16_t)k, (uint16_t)(k % 400), name);
        world_cargo_write(&c, b + 2 + (size_t)k * CARGO_SIZE);
        snprintf(stamp_text[k], sizeof stamp_text[k], "R%d~66~%d LBS", k, k % 400);
        stamp_rows[k] = stamp_text[k];
        stamp_marks[k] = 0;
    }
    bool ok = put(cur, "OP.CRG", b, len);
    free(b);
    return ok;
}

// LC-10 (GD-1.0.1 PD-94, AC-30; TA-1.0.1.11 AD-10; CP_343 F-9): holds of 901, 902 and 1,640 lines;
// 20 Downs: the knob at 2 (fine), 20 and 10 (coarse, dividing: 1,640 would give 40 if the scale
// multiplied); after End the last page with the last line current, the knob at 72-82.
UTEST(loot, LC_10_coarse)
{
    static const int lines[3] = {901, 902, 1640};
    static const int16_t knob[3] = {2, 20, 10};
    for (size_t i = 0; i < COUNT(lines); i++) {
        ASSERT_TRUE(lc_begin("lc10"));
        ASSERT_TRUE(stamp_put(lines[i]));
        lists_say("ddddddddddddddddddddknkx", "");
        lc_call();
        ASSERT_EQ(N(2), N(snap_n));
        ref_ws_slider(knob[i], (int16_t)(knob[i] + 10));
        EXPECT_TRUE(ws_slider_equal(snaps[0]));
        ref_gc_list(stamp_rows, lines[i], 20, 11, stamp_marks);
        EXPECT_TRUE(ws_list_equal(snaps[0]));
        ref_gc_list(stamp_rows, lines[i], lines[i] - 1, lines[i] - 10, stamp_marks);
        EXPECT_TRUE(ws_list_equal(snaps[1]));
        ref_ws_slider(72, 82);
        EXPECT_TRUE(ws_slider_equal(snaps[1]));
    }
}

// LC-11 (GD-1.0.1 PD-94, AC-30; CP_343 F-6, F-9): 16,384 lines: the first page from R0, the last
// ending with R16383 in the file's order, the knob 0-10 then 72-82; nothing written.
UTEST(loot, LC_11_16384)
{
    ASSERT_TRUE(lc_begin("lc11"));
    ASSERT_TRUE(stamp_put(STAMP_MAX));
    lists_say("knkx", "");
    lc_call();
    ASSERT_EQ(N(2), N(snap_n));
    ref_gc_list(stamp_rows, STAMP_MAX, 0, 0, stamp_marks);
    EXPECT_TRUE(ws_list_equal(snaps[0]));
    ref_ws_slider(0, 10);
    EXPECT_TRUE(ws_slider_equal(snaps[0]));
    ref_gc_list(stamp_rows, STAMP_MAX, STAMP_MAX - 1, STAMP_MAX - 10, stamp_marks);
    EXPECT_TRUE(ws_list_equal(snaps[1]));
    ref_ws_slider(72, 82);
    EXPECT_TRUE(ws_slider_equal(snaps[1]));
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/OP.CRG", cur);
    size_t len = 0;
    uint8_t *got = host_load_file(path, &len);
    EXPECT_EQ(N(2 + (size_t)STAMP_MAX * CARGO_SIZE), N(len));
    EXPECT_TRUE(got != NULL && got[0] == 0x00 && got[1] == 0x40);
    host_free(got);
    CRG_IS("LC-11", "DEFAULT.CRG", c_d0);
    EXPECT_EQ(N(SPACE_C), N(lc_space));
}

// LC-12 (CP_343 F-10.4): after x the panel's next (the sentinel) drawn; passthrough 0.
UTEST(loot, LC_12_panel_next)
{
    ASSERT_TRUE(lc_begin("lc12"));
    lists_say("x", "");
    EXPECT_TRUE(sentinel_is_pattern());
    lc_call();
    EXPECT_FALSE(sentinel_is_pattern());
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
}

// LC-13 (GD-1.0.1 PD-96, AC-31; CP_343 F-11): a hold with records: k, d, s, d, k, x: first the
// rows with row 0 current and no mark, no colour 1 (R1 and R2 in 1Eh, as the record's colour stays
// 1Eh); then row 2 current with R1 marked in colour 1; nothing written.
UTEST(loot, LC_13_hold_colours)
{
    ASSERT_TRUE(lc_begin("lc13"));
    lists_say("kdsdkx", "");
    lc_call();
    ASSERT_EQ(N(2), N(snap_n));
    char *rows[3] = {c_row0, c_row1, c_row2};
    int16_t marks0[3] = {0, 0, 0};
    ref_gc_list(rows, 3, 0, 0, marks0);
    EXPECT_TRUE(ws_list_equal(snaps[0]));
    EXPECT_FALSE(list_has(snaps[0], 1));
    EXPECT_TRUE(list_has(snaps[0], 0x1E));
    int16_t marks1[3] = {0, 1, 0};
    ref_gc_list(rows, 3, 2, 0, marks1);
    EXPECT_TRUE(ws_list_equal(snaps[1]));
    EXPECT_TRUE(list_has(snaps[1], 1));
    CRG_IS("LC-13", "DEFAULT.CRG", c_d0);
    CRG_IS("LC-13", "OP.CRG", c_recs[0], c_recs[1], c_recs[2]);
}

// [DR-1.0.1 #351] LC-14 (CP_343 F-6, F-10): a hold of three records, then none, and x: every row
// and block freed.
UTEST(loot, LC_14_blocks_freed)
{
    for (int i = 0; i < 2; i++) {
        ASSERT_TRUE(lc_begin("lc14"));
        if (i == 1) {
            (void)files_unlink("op.crg");
        }
        lists_say("x", "");
        size_t live = mem_test_live();
        lc_call();
        const char *const want_log[1] = {list_c5};
        EXPECT_TRUE(LOG_IS("LC-14", want_log));
        EXPECT_EQ(N(live), N(mem_test_live()));
    }
}

// ----------------------------------------------- [DR-1.0.1 #343] LG: loot_gold_and_items

static bool lg_begin(const char *leaf)
{
    if (!begin(leaf, false)) {
        return false;
    }
    fixture_g();
    return true;
}

// DEFAULT.PIM the zero file with ITEMS.ITM's record ids[i] at record slots[i] (an id below 0: a
// zero record).
static bool pim_records(const char *row, const int *slots, const int *ids, size_t n)
{
    static uint8_t want[PIM_BYTES];
    memset(want, 0, sizeof want);
    for (size_t i = 0; i < n; i++) {
        if (ids[i] >= 0) {
            memcpy(want + (size_t)slots[i] * ITEM_SIZE, items_itm + (size_t)ids[i] * ITEM_SIZE,
                   ITEM_SIZE);
        }
    }
    return cur_is(row, "DEFAULT.PIM", want, sizeof want);
}

// The first seed from 1 whose HARD count before the floor is n.
static uint32_t seed_hard(int n)
{
    for (uint32_t s = 1; s < 0x100000u; s++) {
        t_seed = s;
        int c = 1 + t_roll(5);
        c -= t_roll(3);
        if (c == n) {
            return s;
        }
    }
    return 0;
}

// The first seed from 1 whose first item's d100 at difficulty 1 is d.
static uint32_t seed_d100(int d)
{
    for (uint32_t s = 1; s < 0x100000u; s++) {
        t_seed = s;
        (void)t_roll(5);
        if (t_roll(100) == d) {
            return s;
        }
    }
    return 0;
}

// The first seed from 1 with at least two items at difficulty 1.
static uint32_t seed_two(void)
{
    for (uint32_t s = 1; s < 0x100000u; s++) {
        t_seed = s;
        if (1 + t_roll(5) >= 2) {
            return s;
        }
    }
    return 0;
}

// LG-1 (CP_343 F-12.1): enemy gold 0, 2000 (the captain's FFFFh), -1 and 1 (the captain's
// 7FFFFFFFh): the boxes; the captain's 107CFh, 4 and 80000000h with the carry; the enemy's 0.
UTEST(loot, LG_1_gold)
{
    static const int32_t gold[4] = {0, 2000, -1, 1};
    static const int32_t cap[4] = {5, 0xFFFF, 5, 0x7FFFFFFF};
    static const int32_t want_cap[4] = {5, 0x107CF, 4, INT32_MIN};
    static const char *const box[4] = {"box: YOU FIND NO GOLD.", "box: YOU FIND 2000 GOLD!",
                                       "box: YOU FIND -1 GOLD!", "box: YOU FIND 1 GOLD!"};
    for (size_t i = 0; i < COUNT(gold); i++) {
        ASSERT_TRUE(lg_begin("lg1"));
        g_world.enemy_crew.enemy_gold = gold[i];
        g_party.crew[0].gold = cap[i];
        int16_t n_erase = tgt->n_erase;
        loot_gold_and_items();
        (void)tail(SEED, 1);
        ASSERT_TRUE(log_n == tail_n && log_n >= 1);
        EXPECT_STREQ(box[i], log_names[0]);
        for (size_t k = 1; k < tail_n; k++) {
            EXPECT_STREQ(tail_log[k], log_names[k]);
        }
        EXPECT_EQ(N(want_cap[i]), N(g_party.crew[0].gold));
        EXPECT_EQ(N(0), N(g_world.enemy_crew.enemy_gold));
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    }
}

// LG-2 (GD-1.0.1 RL-8, §13; CP_343 F-12.3): difficulty 0, 1 and 2 at the fixed seed, and HARD seeds
// whose count is -1 (made 1) and 0 (no item): the asks are tail's, the seed moved by the draws.
UTEST(loot, LG_2_count)
{
    uint32_t hard_m1 = seed_hard(-1);
    uint32_t hard_0 = seed_hard(0);
    ASSERT_TRUE(hard_m1 != 0 && hard_0 != 0);
    const uint32_t seeds[5] = {SEED, SEED, SEED, hard_m1, hard_0};
    static const int16_t diff[5] = {0, 1, 2, 2, 2};
    static const int items[5] = {-1, -1, -1, 1, 0};
    for (size_t i = 0; i < COUNT(diff); i++) {
        ASSERT_TRUE(lg_begin("lg2"));
        g_prefs.difficulty = diff[i];
        g_rand.seed = seeds[i];
        loot_gold_and_items();
        uint32_t after = tail(seeds[i], diff[i]);
        ASSERT_TRUE(tail_n >= 1);
        if (items[i] >= 0) {
            EXPECT_EQ(N(items[i]), N(tail_items));
        }
        EXPECT_TRUE(log_tail("LG-2", NULL, 0));
        EXPECT_EQ(N(after), N(g_rand.seed));
        EXPECT_TRUE(g_rand.seed != seeds[i]);
    }
}

// LG-3 (CP_343 F-12.4): seeds whose first d100 is 19 (an id of 63-122) and 20 (1-46).
UTEST(loot, LG_3_d100)
{
    static const int d[2] = {19, 20};
    for (size_t i = 0; i < COUNT(d); i++) {
        uint32_t seed = seed_d100(d[i]);
        ASSERT_TRUE(seed != 0);
        ASSERT_TRUE(lg_begin("lg3"));
        g_rand.seed = seed;
        loot_gold_and_items();
        (void)tail(seed, 1);
        EXPECT_TRUE(log_tail("LG-3", NULL, 0));
        if (i == 0) {
            EXPECT_TRUE(tail_ids[0] >= 63 && tail_ids[0] <= 122);
        } else {
            EXPECT_TRUE(tail_ids[0] >= 1 && tail_ids[0] <= 46);
        }
        char want[LOG_NAME];
        snprintf(want, sizeof want, "ask: YOU FIND A G%d! KEEP IT?", tail_ids[0]);
        EXPECT_STREQ(want, log_names[1]);
    }
}

// LG-4 (CP_343 F-12.4): the captain's [0..2] filled, yes and yes: item_ids[3] and [4] the two ids;
// DEFAULT.PIM's records 3 and 4 ITEMS.ITM's raw bytes (the file's fired counters), the others
// unchanged.
UTEST(loot, LG_4_kept)
{
    uint32_t seed = seed_two();
    ASSERT_TRUE(seed != 0);
    ASSERT_TRUE(lg_begin("lg4"));
    for (int s = 0; s < 3; s++) {
        g_party.crew[0].item_ids[s] = (int16_t)(900 + s);
    }
    g_rand.seed = seed;
    say("yy");
    loot_gold_and_items();
    (void)tail(seed, 1);
    ASSERT_TRUE(tail_items >= 2);
    EXPECT_TRUE(log_tail("LG-4", NULL, 0));
    EXPECT_EQ(N(902), N(g_party.crew[0].item_ids[2]));
    EXPECT_EQ(N(tail_ids[0]), N(g_party.crew[0].item_ids[3]));
    EXPECT_EQ(N(tail_ids[1]), N(g_party.crew[0].item_ids[4]));
    EXPECT_EQ(N(0), N(g_party.crew[0].item_ids[5]));
    const int slots[2] = {3, 4};
    const int ids[2] = {tail_ids[0], tail_ids[1]};
    EXPECT_TRUE(pim_records("LG-4", slots, ids, 2));
}

// LG-5 (GD-1.0.1 §13; CP_343 F-12.4): [0..14] filled, yes: [15] set, record 15 written. All 16
// filled, yes: no box, no write, the asks alone; officer 1, with room, untouched.
UTEST(loot, LG_5_last_slot)
{
    ASSERT_TRUE(lg_begin("lg5"));
    for (int s = 0; s < 15; s++) {
        g_party.crew[0].item_ids[s] = (int16_t)(900 + s);
    }
    say("y");
    loot_gold_and_items();
    (void)tail(SEED, 1);
    EXPECT_TRUE(log_tail("LG-5", NULL, 0));
    EXPECT_EQ(N(tail_ids[0]), N(g_party.crew[0].item_ids[15]));
    const int slots[1] = {15};
    const int ids[1] = {tail_ids[0]};
    EXPECT_TRUE(pim_records("LG-5", slots, ids, 1));

    ASSERT_TRUE(lg_begin("lg5"));
    for (int s = 0; s < 16; s++) {
        g_party.crew[0].item_ids[s] = (int16_t)(900 + s);
    }
    say("y");
    loot_gold_and_items();
    EXPECT_TRUE(log_tail("LG-5 full", NULL, 0));
    EXPECT_EQ(N(915), N(g_party.crew[0].item_ids[15]));
    EXPECT_TRUE(pim_records("LG-5 full", NULL, NULL, 0));
    bool officer = true;
    for (int s = 0; s < 16; s++) {
        officer = officer && g_party.crew[1].item_ids[s] == 0;
    }
    EXPECT_TRUE(officer);
}

// LG-6 (CP_343 F-12.4): no: nothing kept, nothing written.
UTEST(loot, LG_6_no)
{
    ASSERT_TRUE(lg_begin("lg6"));
    loot_gold_and_items();
    (void)tail(SEED, 1);
    EXPECT_TRUE(log_tail("LG-6", NULL, 0));
    EXPECT_EQ(N(0), N(g_party.crew[0].item_ids[0]));
    EXPECT_TRUE(pim_records("LG-6", NULL, NULL, 0));
}

// LG-7 (GD-1.0.1 RL-1; CP_343 F-12.4): the rolled record's id field names record 9: item_ids[0] 9,
// DEFAULT.PIM's record 0 record 9's bytes.
UTEST(loot, LG_7_id_field)
{
    ASSERT_TRUE(lg_begin("lg7"));
    (void)tail(SEED, 1);
    int id = tail_ids[0];
    ASSERT_TRUE(id != 9);
    put16(items_itm + (size_t)id * ITEM_SIZE + 0x28, 9);
    ASSERT_TRUE(items_put());
    say("y");
    loot_gold_and_items();
    EXPECT_TRUE(log_tail("LG-7", NULL, 0));
    EXPECT_EQ(N(9), N(g_party.crew[0].item_ids[0]));
    const int slots[1] = {0};
    const int ids[1] = {9};
    EXPECT_TRUE(pim_records("LG-7", slots, ids, 1));
}

// LG-8 (CP_343 F-12.4): the rolled record's id field 200, past the 123 records: item_ids[0] 200,
// DEFAULT.PIM's record 0 zero.
UTEST(loot, LG_8_short_read)
{
    ASSERT_TRUE(lg_begin("lg8"));
    (void)tail(SEED, 1);
    put16(items_itm + (size_t)tail_ids[0] * ITEM_SIZE + 0x28, 200);
    ASSERT_TRUE(items_put());
    say("y");
    loot_gold_and_items();
    EXPECT_EQ(N(200), N(g_party.crew[0].item_ids[0]));
    const int slots[1] = {0};
    const int ids[1] = {-1};
    EXPECT_TRUE(pim_records("LG-8", slots, ids, 1));
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_loot: run with SDL_VIDEO_DRIVER=dummy, so that no real message "
                        "box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
