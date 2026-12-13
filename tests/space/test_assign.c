// [DR-1.0.1 #236] space.assign (TA-1.0.1.8 §4.1, §4.6, §8, §10 T-4.2, §12 seam 3, AD-17, AD-18;
// GD-1.0.1 RL-1, PD-21, PD-51, AC-30, AC-32, Q-15, Q-41; coding plan CP_236 §4): game/space's
// weapons_select_dialog (SJ_decomp src/sf3/OVL34.c and SF3's disassembly, linear 75F97-76DA3;
// docs/game/sf3-crew.md "SELECT WEAPONS", "Quirks"; docs/platform/gui.md "Lists: the handler";
// CP_236 F-1 to F-10's readings written in as literals).
//
// The cases make SJPORT_GAME_DIR the installation (OPSF.MSH, GUIUP.MSH, GUIDOWN.MSH) and skip
// without it. They run lib_init(3)'s engine headless in virtual time with the identity font
// (height 6, advance 4: rows of 8 px, 9 visible) for every font, the GUI colours 11h/22h/33h, a
// 320 x 200 target filled with a pattern, with an erase buffer of 1,024 bytes and 10 records, and
// save_op_buffer a static 22,000-byte block of EEh. Inputs are timed acts at 100-ms steps after the
// open (the observer's first sight of passthrough 7): keys, mouse presses and releases in picture
// coordinates, snapshots (the picture, the buffer, the erase stack, the slots' modes) and calls.
// The ship SW (sw_base, CP_236 §4) is TA-1.0.1.8 §10 T-4.2's: each weapon has an empty slot before
// it and each row's own slot holds another mode than the slot at the row's number, so a row's
// letter tells which slot a format read; a comment names the original's letter in brackets where
// it differs. Expected pictures are drawn by the test on ref with C3's drawers from literal rows
// and marks; expected World values are literals in want_w, checked byte for byte (world_is). Every
// run also checks: the dialog opened, no draw (g_rand unchanged), the blocks freed (mem_test_live),
// g_party unchanged, the dispatcher reset (state 0, no active control, default -1, bounds (0, 0)-
// (500, 500)), passthrough 0, the log empty (no stub, no line, no box). TRC_1 exists only under
// SJPORT_TRACE and writes its session into SCRATCH/trc1.
//
// Built a second time with SPACE_ASSIGN_EXITS as test_space_assign_exits, whose assign_exit cases
// end the process before button_panel_redraw (no installation); CTest runs each through
// tests/app/expect_exit.cmake. Each writes its marker "<ID> ok" to stderr before its fatal call,
// and "returned" and exit 99 after it. main refuses to run without SDL's dummy video driver, which
// keeps every fatal's box on stderr.
//
// [DR-1.0.1 #237] ASSIGN CREW (TA-1.0.1.8 §4.1, §4.6, §8, AD-13, AD-17, AD-18; GD-1.0.1 RL-1,
// RL-5, Q-15, §13; coding plan CP_237 §4): crew_assign_draw_counts and crew_assign_dialog
// (SJ_decomp SF3's disassembly, linear 751B0-75F8E; docs/game/sf3-crew.md "ASSIGN CREW", "Quirks";
// CP_237 F-1 to F-10's readings and p704_crew.expect's recorded result written in as literals). The
// crew cases run on the same harness: crew_start() is start() with the right-hand panel's last
// button (a zeroed control whose next is a test text button at (10, 150)), the AC base crew (6
// gunners, 15 rigging, 9 spare, 10 needed, crew_min 20), the ship's weapons 53/50/50 manned 1/2/2
// in slots 0-2, its maneuver 7 on base 4, every weapon timer 77h, the maneuver penalty -1 and
// difficulty 1; the dialog counts as open at the dispatcher's reset with the gunners' chain (bounds
// from (B4h, 29h)). A keep is ship_crew_update's timers and maneuver, written as literals
// (want_keep). The expected pictures are drawn on ref with C3's drawers from F-2's literals. X-6
// and X-7 are exits: X-6 on a scratch installation (synthetic OPSF.MSH, an empty SETCREW.BTN), X-7
// on SJPORT_GAME_DIR
// ("SKIPPED:" and exit 0 without it).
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

// [DR-1.0.1 #237] The exits build's X-6 writes its installation there too (CP_237 §3).
#if defined(SPACE_ASSIGN_EXITS) || defined(SJPORT_TRACE)
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH
#define PATH_LEN 1024
#endif

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum { W = 320, H = 200, SEED = 0x2468ACE1, LIGHT = 0x11, FACE = 0x22, DARK = 0x33 };

// The op area the dialog saves (CP_236 F-1) and its buffer's bytes.
enum { OX1 = 0xAB, OY1 = 4, OW = 149, OH = 143, SAVE_OP = 22000 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 16, LOG_NAME = 160 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

static void log_add(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

// The subscriber: each printed line and each box.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_TEXT_LINE && ev->text != NULL) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_add(line);
    } else if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line);
    }
}

// ------------------------------------------------------------------------------ the fixtures

static FONT *f_one;
static DRAWBUF *tgt;
static uint8_t save_op[SAVE_OP];

// The identity font (gui.controls) for every font: a glyph's rows are its character's code.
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
        for (int r = 0; r < height; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

static void fonts_identity(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 4);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
}

// The pattern under the box.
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

// Weapon slot's item: id, charges, flags and a NUL-padded name.
static void item_set(int slot, int16_t id, uint8_t charges, uint16_t flags, const char *name)
{
    ITEM *it = &g_world.game.weapons[slot];
    memset(it, 0, sizeof *it);
    it->id = id;
    it->charges = charges;
    it->flags = flags;
    snprintf(it->name, sizeof it->name, "%s", name);
}

// SW (CP_236 §4): slot 0 empty mode 3; 1 LIGHT BALLISTA (51, charges 1, flags 40h, mode 1); 2 empty
// mode 0; 3 HEAVY CATAPULT (55, charges 0, flags 80h, mode 2); 4-8 empty mode 0; 9 MEDIUM JETTISON
// (58, charges 1, flags C0h, mode 3); small_arms_on 1, spare_crew 7; the enemy's unknown_0c[1Ah,
// 1Bh] (World +948h-949h, the original's weapons[10].flags) 00 00.
static void sw_base(void)
{
    SF3_GAME *g = &g_world.game;
    memset(g->weapons, 0, sizeof g->weapons);
    for (int i = 0; i < 10; i++) {
        g->ship.slots[i].mode = 0;
    }
    g->ship.slots[0].mode = 3;
    item_set(1, 51, 1, 0x40, "LIGHT BALLISTA");
    g->ship.slots[1].mode = 1;
    item_set(3, 55, 0, 0x80, "HEAVY CATAPULT");
    g->ship.slots[3].mode = 2;
    item_set(9, 58, 1, 0xC0, "MEDIUM JETTISON");
    g->ship.slots[9].mode = 3;
    g->small_arms_on = 1;
    g_party.spare_crew = 7;
    g->enemy.unknown_0c[0x1A] = 0;
    g->enemy.unknown_0c[0x1B] = 0;
}

// [DR-1.0.1 #237] CP_237 §4's crew: g gunners, r rigging, s spare, need gunners needed, the ship's
// crew_min cmin, its party set (unknown_196 0), maneuver 7 on base 4, slots 0-2 holding items
// 53/50/50 manned 1/2/2 (the rest empty), every weapon timer 77h, penalty -1, difficulty 1.
static void crew_world(int16_t g, int16_t r, int16_t s, int16_t need, uint8_t cmin)
{
    g_party.gunners = g;
    g_party.sailing_crew = r;
    g_party.spare_crew = s;
    g_party.gunners_needed = need;
    SHIP *ship = &g_world.game.ship;
    ship->crew_min = cmin;
    ship->unknown_196 = 0;
    ship->party = 1;
    ship->maneuver_base = 4;
    ship->maneuver = 7;
    static const int16_t items[3] = {53, 50, 50};
    static const int16_t crew[3] = {1, 2, 2};
    for (int i = 0; i < 10; i++) {
        ship->slots[i].item = i < 3 ? items[i] : 0;
        ship->slots[i].crew = i < 3 ? crew[i] : 0;
    }
    memset(g_world.game.weapon_timers, 0x77, sizeof g_world.game.weapon_timers);
    g_world.game.maneuver_penalty = -1;
    g_prefs.difficulty = 1;
}

// The modules the dialog touches at their program image, virtual time at 0 on the fixed clock with
// observer, the log empty. [maintenance #389]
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

// The target current with its erase stack, the identity font, the colours, the buffer of EEh, SW.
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
    fonts_identity();
    g_gui_color_light = LIGHT;
    g_gui_color_face = FACE;
    g_gui_color_dark = DARK;
    memset(save_op, 0xEE, sizeof save_op);
    g_sf3.save_op_buffer = save_op;
    sw_base();
    g_rand.seed = SEED;
    return true;
}

#ifndef SPACE_ASSIGN_EXITS

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define MS 1000000ULL
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

static DRAWBUF *ref; // the expected pictures are drawn here

// Set-1 make codes of the keys the cases press (arrows extended).
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_SPACE = 0x39,
    K_A = 0x1E,
    K_C = 0x2E,
    K_D = 0x20,
    K_O = 0x18,
    K_T = 0x14,
    K_U = 0x16,
    K_UP = 0x48,
    K_DOWN = 0x50,
    // [DR-1.0.1 #237] SETCREW.BTN's hotkeys B (+W), E (CANCEL) and X (EXIT).
    K_B = 0x30,
    K_E = 0x12,
    K_X = 0x2D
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
    uint8_t save[SAVE_OP];
    int16_t n_erase;
    uint16_t erase_enabled;
    uint8_t modes[10];
} Snap;

static Snap snaps[6];

// [DR-1.0.1 #237] What tells the observer the dialog is open: SELECT WEAPONS' passthrough 7,
// ASSIGN CREW's dispatcher reset with the gunners' chain (bounds from (B4h, 29h)), or the first
// observation (the no-crew box).
typedef enum { OPEN_SELECT, OPEN_CREW, OPEN_FIRST } OpenTest;
static OpenTest open_test;

static bool open_seen(void)
{
    switch (open_test) {
    case OPEN_CREW:
        return g_gui_bounds_x1 == 0xB4 && g_gui_bounds_y1 == 0x29;
    case OPEN_FIRST:
        return true;
    default:
        return kbd_set_passthrough(-1) == 7;
    }
}

static void snap_take(Snap *s)
{
    s->taken = true;
    memcpy(s->pic, tgt->bits, sizeof s->pic);
    memcpy(s->save, save_op, sizeof s->save);
    s->n_erase = tgt->n_erase;
    s->erase_enabled = g_drawbuf_erase_enabled;
    for (int i = 0; i < 10; i++) {
        s->modes[i] = g_world.game.ship.slots[i].mode;
    }
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!opened && open_seen()) { // [DR-1.0.1 #237]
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

static void button(int step, uint8_t which, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, which, x, y, 0};
    push(step, in);
}

static void move(int step, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    push(step, in);
}

// A double click on the list's row r: its four events in one step.
static void dclick_row(int step, int r)
{
    int16_t x = 0xB9 + 20;
    int16_t y = (int16_t)(0x2A + r * 8 + 3);
    for (int i = 0; i < 2; i++) {
        button(step, 0, true, x, y);
        button(step, 0, false, x, y);
    }
}

// A right click (press and release) inside the box.
static void right_click(int step)
{
    button(step, 1, true, 0xD0, 0x50);
    button(step, 1, false, 0xD0, 0x50);
}

static void snap(int step, int slot)
{
    snaps[slot].taken = false;
    act_new(step, A_SNAP)->slot = slot;
}

static void call_at(int step, void (*fn)(void)) { act_new(step, A_CALL)->fn = fn; }

// ------------------------------------------------------------------------------ the start

// The sandbox start: the engine, the installation, lib_init(3), the screen, ref, SW.
static bool start(void)
{
    if (!engine_start(time_seen) || !content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    if (ref == NULL || !screen_ready()) {
        return false;
    }
    acts_n = 0;
    opened = false;
    open_test = OPEN_SELECT; // [DR-1.0.1 #237]
    memset(snaps, 0, sizeof snaps);
    return true;
}

#define CASE_START()                                                                               \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's OPSF.MSH");       \
        }                                                                                          \
        ASSERT_TRUE(start());                                                                      \
    } while (0)

// ------------------------------------------------------------------------------ the run

static World want_w;
static PARTY want_p;

// The World now, as the row's expectation to edit (g_party's too).
static void want_now(void)
{
    memcpy(&want_w, &g_world, sizeof want_w);
    memcpy(&want_p, &g_party, sizeof want_p);
}

// The World as want_w has it, byte for byte (the first difference on stderr).
static bool world_is(const char *row)
{
    const uint8_t *a = (const uint8_t *)&want_w;
    const uint8_t *b = (const uint8_t *)&g_world;
    for (size_t i = 0; i < sizeof want_w; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "%s: the World differs at byte %zu (want %02X, got %02X)\n", row, i,
                    a[i], b[i]);
            return false;
        }
    }
    return true;
}

typedef struct RunOut {
    bool opened, live, no_draw, party, reset, passthrough, log_empty;
} RunOut;

static RunOut R;

// The dialog fn with the acts scheduled before it; the acts are dropped after it. [DR-1.0.1 #237]
// fn is weapons_select_dialog (run) or crew_assign_dialog (run_crew).
static void run_fn(void (*fn)(void))
{
    memset(&R, 0, sizeof R);
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    opened = false;
    log_n = 0;
    size_t live = mem_test_live();
    uint32_t seed = g_rand.seed;
    fn();
    R.opened = opened;
    R.live = mem_test_live() == live;
    R.no_draw = g_rand.seed == seed;
    R.party = memcmp(&want_p, &g_party, sizeof want_p) == 0;
    R.reset = g_gui_state == 0 && g_gui_active == NULL && g_gui_default_id == -1 &&
              g_gui_bounds_x1 == 0 && g_gui_bounds_y1 == 0 && g_gui_bounds_x2 == 500 &&
              g_gui_bounds_y2 == 500;
    R.passthrough = kbd_set_passthrough(-1) == 0;
    R.log_empty = log_n == 0;
    if (!R.live) {
        fprintf(stderr, "blocks: %zu before, %zu after\n", live, mem_test_live());
    }
    // [DR-1.0.1 #237] Which of the run's checks failed.
    if (!(R.opened && R.no_draw && R.party && R.reset && R.passthrough)) {
        fprintf(stderr, "run: opened %d, no draw %d, party %d, reset %d, passthrough %d\n",
                R.opened, R.no_draw, R.party, R.reset, R.passthrough);
    }
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "log: %s\n", log_names[i]);
    }
    acts_n = 0;
}

static void run(void) { run_fn(weapons_select_dialog); }

// [DR-1.0.1 #237]
static void run_crew(void) { run_fn(crew_assign_dialog); }

// Every run's checks, then the World against want_w.
#define EXPECT_RUN(row)                                                                            \
    do {                                                                                           \
        EXPECT_TRUE(R.opened);                                                                     \
        EXPECT_TRUE(R.live);                                                                       \
        EXPECT_TRUE(R.no_draw);                                                                    \
        EXPECT_TRUE(R.party);                                                                      \
        EXPECT_TRUE(R.reset);                                                                      \
        EXPECT_TRUE(R.passthrough);                                                                \
        EXPECT_TRUE(R.log_empty);                                                                  \
        EXPECT_TRUE(world_is(row));                                                                \
    } while (0)

// ------------------------------------------------------------------------------ the pictures

// SW's rows at the open, with their marks.
static const char *const SW_ROWS[] = {"* C LIGHT BALLISTA", " R DAMAGED", "* W MEDIUM JETTISON",
                                      "* Small Arms 7"};
static const int16_t SW_MARKS[] = {1, 0, 1, 1};

// The dialog's list at (B9h, 2Ah), 64h x 48h, 27h, markable, with its record: colours 1Eh, 1, 14h,
// 4, bar 1Eh, rows of 8 px, font 1 (CP_236 F-2).
static void ref_list_gadget(GADGET *g, GUI_LIST *lr, char **items, int16_t *marks, int16_t count,
                            int16_t current, int16_t top)
{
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
    lr->marks = marks;
    lr->items = items;
    memset(g, 0, sizeof *g);
    g->id = 0x3E9;
    g->type = 4;
    g->x = 0xB9;
    g->y = 0x2A;
    g->w = 0x64;
    g->h = 0x48;
    g->color = 0x27;
    g->state = 1;
    g->data = lr;
}

// The dialog's slider at (124h, 2Ah), 0Fh x 48h, face + 2, flags 5, 0-47h, its knob ks-ke.
static void ref_slider_gadget(GADGET *g, GUI_SLIDER *sr, int16_t ks, int16_t ke)
{
    memset(sr, 0, sizeof *sr);
    sr->min = 0;
    sr->max = 0x47;
    sr->knob_start = ks;
    sr->knob_end = ke;
    memset(g, 0, sizeof *g);
    g->id = 0x3EA;
    g->type = 2;
    g->x = 0x124;
    g->y = 0x2A;
    g->w = 0x0F;
    g->h = 0x48;
    g->color = FACE + 2;
    g->flags = 5;
    g->data = sr;
}

// The rows and marks as the list's items (at most 12).
static char *ref_items[12];
static int16_t ref_marks[12];

static void ref_rows(const char *const *rows, const int16_t *marks, int16_t count)
{
    for (int i = 0; i < count && i < 12; i++) {
        ref_items[i] = (char *)rows[i];
        ref_marks[i] = marks[i];
    }
}

// The list alone on ref (the pattern elsewhere).
static void ref_list(const char *const *rows, const int16_t *marks, int16_t count, int16_t current,
                     int16_t top)
{
    ref_rows(rows, marks, count);
    fill_spat(ref);
    drawbuf_select(ref);
    font_set(g_font_normal);
    GUI_LIST lr;
    GADGET g;
    ref_list_gadget(&g, &lr, ref_items, ref_marks, count, current, top);
    gui_list_draw(&g);
    drawbuf_select(tgt);
}

// The slider alone on ref.
static void ref_slider(int16_t ks, int16_t ke)
{
    fill_spat(ref);
    drawbuf_select(ref);
    GUI_SLIDER sr;
    GADGET g;
    ref_slider_gadget(&g, &sr, ks, ke);
    gui_slider_draw(&g);
    drawbuf_select(tgt);
}

// One of the six buttons, its redraw-on-select bit cleared, chained after prev.
static GADGET *ref_button(GADGET *prev, int16_t id, int16_t x, int16_t y, int16_t w, int16_t h,
                          int16_t hotkey, const char *label)
{
    GADGET *g = gui_button_create(id, 0x3EB, x, y, w, h, hotkey, label);
    if (g == NULL) {
        exit(98);
    }
    g->flags &= 0xFFF7u;
    if (prev != NULL) {
        prev->next = g;
    }
    return g;
}

// The whole box as CP_236 F-1 and F-2 give it, on ref over the pattern: the fill (B5h, 20h)-(138h,
// 8Ah) in 27h, the frame of (B5h, 20h) 84h x 6Bh in 3Eh/24h, the title "Select Weapons" in 82h px
// at (B4h, 23h), then the list (current 0, top 0), the slider (knob ks-ke) and the buttons CANCEL
// (B9h, 77h) 1Eh x 0Fh, OK (10Eh, 77h) 0Fh x 0Fh drawn as the default, the arrows (124h, 76h) and
// (124h, 81h) 0Fh x 7, ALL (DBh, 77h) 0Fh x 0Fh and TARGET (EEh, 77h) 1Dh x 0Fh.
static void ref_box(const char *const *rows, const int16_t *marks, int16_t count, int16_t ks,
                    int16_t ke)
{
    ref_rows(rows, marks, count);
    fill_spat(ref);
    drawbuf_select(ref);
    RECT r = {0xB5, 0x20, 0x138, 0x8A};
    gfx_set_color(0x27);
    gfx_fill_rect(&r);
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = 0xB5;
    frame.y = 0x20;
    frame.w = 0x84;
    frame.h = 0x6B;
    gui_draw_frame(&frame, 0x3E, 0x24, 1);
    gui_draw_title(0x82, 0xB4, 0x23, "Select Weapons");
    font_set(g_font_normal);
    GUI_SLIDER sr;
    GADGET slider;
    ref_slider_gadget(&slider, &sr, ks, ke);
    GADGET *cancel = ref_button(NULL, 0x14, 0xB9, 0x77, 0x1E, 0x0F, 'C', "^CANCEL");
    GADGET *ok = ref_button(cancel, 0x15, 0x10E, 0x77, 0x0F, 0x0F, 'O', "^OK");
    ok->state |= 2;
    GADGET *up = ref_button(ok, 0x16, 0x124, 0x76, 0x0F, 7, 'U', "~guiup.msh");
    GADGET *down = ref_button(up, 0x17, 0x124, 0x81, 0x0F, 7, 'D', "~guidown.msh");
    GADGET *all = ref_button(down, 0x18, 0xDB, 0x77, 0x0F, 0x0F, 'A', "^ALL");
    (void)ref_button(all, 0x19, 0xEE, 0x77, 0x1D, 0x0F, 'T', "^TARGET");
    GUI_LIST lr;
    GADGET list;
    ref_list_gadget(&list, &lr, ref_items, ref_marks, count, 0, 0);
    list.next = &slider;
    slider.next = cancel;
    gui_draw_controls(&list);
    gui_controls_free(cancel);
    drawbuf_select(tgt);
}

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

// The list's pixels with its frame, the slider's, the box's.
static bool list_equal(const uint8_t *got)
{
    return region_equal("list", got, 0xB8, 0x29, 0x11D, 0x72);
}

static bool slider_equal(const uint8_t *got)
{
    return region_equal("slider", got, 0x123, 0x29, 0x133, 0x72);
}

static bool box_equal(const uint8_t *got)
{
    return region_equal("box", got, 0xB4, 0x1F, 0x139, 0x8B);
}

// The snapshot's list equal to the reference of rows and marks (asserted taken and non-empty).
#define EXPECT_LIST_IS(slot, rows, marks, count, current, top)                                     \
    do {                                                                                           \
        ASSERT_TRUE(snaps[(slot)].taken);                                                          \
        ASSERT_NE(N(0), N(strlen((rows)[0])));                                                     \
        ref_list((rows), (marks), (int16_t)(count), (int16_t)(current), (int16_t)(top));           \
        EXPECT_TRUE(list_equal(snaps[(slot)].pic));                                                \
    } while (0)

#define EXPECT_SLIDER_IS(slot, ks, ke)                                                             \
    do {                                                                                           \
        ASSERT_TRUE(snaps[(slot)].taken);                                                          \
        ref_slider((int16_t)(ks), (int16_t)(ke));                                                  \
        EXPECT_TRUE(slider_equal(snaps[(slot)].pic));                                              \
    } while (0)

// ------------------------------------------------------------------------- OP: the opening

// OP-1 (CP_236 F-1, F-2): SW's box at the open: the fill, the frame, the title, the list in 27h
// with SW's rows and marks (current 0), the slider for 4 rows (71 / 4: knob 0-17), the six
// buttons; ESC writes nothing.
UTEST(assign, OP_1_box)
{
    CASE_START();
    want_now();
    snap(1, 0);
    key(2, K_ESC);
    run();
    EXPECT_RUN("OP-1");
    ASSERT_TRUE(snaps[0].taken);
    ref_box(SW_ROWS, SW_MARKS, 4, 0, 17);
    EXPECT_TRUE(box_equal(snaps[0].pic));
}

// [DR-1.0.1 #252] OP-4 (CP_236 F-1, F-2): with a tiny font other than the normal one, OP-1's list
// is drawn in the normal font (the record's font 1: the audit's DEL-305b0aad leaves font 0, the
// tiny one); the ring one pixel outside the frame (rows 1Eh and 8Ch, columns B3h and 13Ah) holds
// the panel's picture (opsf at (AAh, 4)), the frame being one line wide (CONST-326a7aa5 draws a
// second line there); after the open's update the presented row 8Bh, the frame's bottom line,
// is the target's: the box marked 2 px wider (DEL-dff0bf2d leaves the bottom unmarked).
static FONT *f_tiny;
static bool op4_presented;
static void op4_record(void)
{
    op4_presented = memcmp(g_screen + 0x8B * W + 0xB4, tgt->bits + 0x8B * W + 0xB4,
                           (size_t)(0x139 - 0xB4 + 1)) == 0;
}

UTEST(assign, OP_4_font_ring_mark)
{
    CASE_START();
    if (f_tiny == NULL) {
        f_tiny = font_make(5, 3);
    }
    g_font_tiny = f_tiny;
    want_now();
    op4_presented = false;
    snap(1, 0);
    call_at(1, op4_record);
    key(2, K_ESC);
    run();
    EXPECT_RUN("OP-4");
    ASSERT_TRUE(snaps[0].taken);
    ref_box(SW_ROWS, SW_MARKS, 4, 0, 17);
    EXPECT_TRUE(list_equal(snaps[0].pic));
    EXPECT_TRUE(op4_presented);
    fill_spat(ref);
    drawbuf_select(ref);
    uint8_t *img = msh_load("opsf");
    ASSERT_TRUE(img != NULL);
    g_drawbuf_erase_enabled = 0;
    msh_draw(img, 0xAA, 4);
    mem_free(img, NULL);
    drawbuf_select(tgt);
    EXPECT_TRUE(region_equal("ring top", snaps[0].pic, 0xB3, 0x1E, 0x13A, 0x1E));
    EXPECT_TRUE(region_equal("ring bottom", snaps[0].pic, 0xB3, 0x8C, 0x13A, 0x8C));
    EXPECT_TRUE(region_equal("ring left", snaps[0].pic, 0xB3, 0x1E, 0xB3, 0x8C));
    EXPECT_TRUE(region_equal("ring right", snaps[0].pic, 0x13A, 0x1E, 0x13A, 0x8C));
    g_font_tiny = f_one;
}

// [DR-1.0.1 #252] OP-5 (CP_236 F-1, D-1): the cursor hidden at the open and shown once drawn: a
// present mouse hidden once before (count 1) is hidden once after ESC (the audit's DEL-01e52506
// shows it to 0).
UTEST(assign, OP_5_hide_count)
{
    CASE_START();
    want_now();
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    key(1, K_ESC);
    run();
    EXPECT_EQ(N(1), N(g_mouse_hide_count));
    g_mouse_hide_count = 0;
    g_mouse_present = 0;
}

// OP-2 (C3:Q-3; count 1): no weapon, small_arms_on 0, no spare crew: one row " Small Arms 0";
// Space marks it ("* Small Arms 0"); OK writes small_arms_on 1 and nothing else.
UTEST(assign, OP_2_small_arms_only)
{
    CASE_START();
    memset(g_world.game.weapons, 0, sizeof g_world.game.weapons);
    g_world.game.small_arms_on = 0;
    g_party.spare_crew = 0;
    want_now();
    want_w.game.small_arms_on = 1;
    static const char *const before[] = {" Small Arms 0"};
    static const char *const after[] = {"* Small Arms 0"};
    static const int16_t unmarked[] = {0};
    static const int16_t marked[] = {1};
    snap(1, 0);
    key(2, K_SPACE);
    snap(3, 1);
    key(4, K_O);
    run();
    EXPECT_RUN("OP-2");
    EXPECT_LIST_IS(0, before, unmarked, 1, 0, 0);
    EXPECT_LIST_IS(1, after, marked, 1, 0, 0);
}

static char op3_names[10][16];
static char op3_rows[11][24];
static const char *op3_row_ptrs[11];
static int16_t op3_marks[11];

// OP-3's ten weapons in slots 0-9, mode 0, flags 0 and 80h alternating, small_arms_on 0, spare 7.
static void op3_fixture(void)
{
    for (int i = 0; i < 10; i++) {
        snprintf(op3_names[i], sizeof op3_names[i], "WEAPON %c", 'A' + i);
        item_set(i, (int16_t)(60 + i), 1, (uint16_t)(i % 2 == 0 ? 0 : 0x80), op3_names[i]);
        g_world.game.ship.slots[i].mode = 0;
        snprintf(op3_rows[i], sizeof op3_rows[i], " H %s", op3_names[i]);
        op3_row_ptrs[i] = op3_rows[i];
        op3_marks[i] = 0;
    }
    snprintf(op3_rows[10], sizeof op3_rows[10], " Small Arms 7");
    op3_row_ptrs[10] = op3_rows[10];
    op3_marks[10] = 0;
    g_world.game.small_arms_on = 0;
}

// OP-3 (CP_236 F-4, GD:PD-21, AC-30): ten weapons in slots 0-9: 11 rows, 9 visible, the knob
// 0-10 (71 / 11 = 6 per row; the knob 10 long); ALL sets every weapon's bit 6 (80h kept) and
// small_arms_on 1, and nothing past the ten (+948h-949h 00 00).
UTEST(assign, OP_3_ten_weapons)
{
    CASE_START();
    op3_fixture();
    want_now();
    for (int i = 0; i < 10; i++) {
        want_w.game.weapons[i].flags = (uint16_t)(i % 2 == 0 ? 0x40 : 0xC0);
    }
    want_w.game.small_arms_on = 1;
    snap(1, 0);
    key(2, K_A);
    run();
    EXPECT_RUN("OP-3");
    EXPECT_EQ(N(0), N(g_world.game.enemy.unknown_0c[0x1A]));
    EXPECT_EQ(N(0), N(g_world.game.enemy.unknown_0c[0x1B]));
    EXPECT_LIST_IS(0, op3_row_ptrs, op3_marks, 11, 0, 0);
    EXPECT_SLIDER_IS(0, 0, 10);
}

// ------------------------------------------------------------------------ AC: the accept

// AC-1 (GD:PD-21, AC-30): Space on row 0 (unmarked), Space on row 1 (marked), OK: weapons[1] 00h,
// [3] C0h, [9] C0h, small_arms_on 1, +948h 00 00. Variant: +948h FF FF and the small arms unmarked
// by a double click on row 3, OK: FF FF kept, small_arms_on 0, the weapons as they were.
UTEST(assign, AC_1_accept)
{
    CASE_START();
    want_now();
    want_w.game.weapons[1].flags = 0x00;
    want_w.game.weapons[3].flags = 0xC0;
    key(1, K_SPACE);
    key(2, K_SPACE);
    key(3, K_O);
    run();
    EXPECT_RUN("AC-1");
    EXPECT_EQ(N(0), N(g_world.game.enemy.unknown_0c[0x1A]));

    ASSERT_TRUE(start());
    g_world.game.enemy.unknown_0c[0x1A] = 0xFF;
    g_world.game.enemy.unknown_0c[0x1B] = 0xFF;
    want_now();
    want_w.game.small_arms_on = 0;
    dclick_row(1, 3);
    key(6, K_O);
    run();
    EXPECT_RUN("AC-1 variant");
    EXPECT_EQ(N(0xFF), N(g_world.game.enemy.unknown_0c[0x1A]));
    EXPECT_EQ(N(0xFF), N(g_world.game.enemy.unknown_0c[0x1B]));
}

// AC-2 (GD:RL-1): AC-1's two toggles, then CANCEL ('C'): nothing written; then ESC: nothing; then
// a right click: AC-1's writes (a right release accepts).
UTEST(assign, AC_2_leave)
{
    for (int k = 0; k < 3; k++) {
        CASE_START();
        want_now();
        if (k == 2) {
            want_w.game.weapons[1].flags = 0x00;
            want_w.game.weapons[3].flags = 0xC0;
        }
        key(1, K_SPACE);
        key(2, K_SPACE);
        if (k == 0) {
            key(3, K_C);
        } else if (k == 1) {
            key(3, K_ESC);
        } else {
            right_click(3);
        }
        run();
        static const char *const rows[3] = {"AC-2 CANCEL", "AC-2 ESC", "AC-2 right click"};
        EXPECT_RUN(rows[k]);
    }
}

// EN-1 (gui.md "Quirks"): row 0 unmarked by Space, then Enter: accepted with row 0 marked (C3's
// -1 in marks[0]): weapons[1] 40h, [3] 80h, [9] C0h, small_arms_on 1.
UTEST(assign, EN_1_enter)
{
    CASE_START();
    want_now();
    key(1, K_SPACE);
    key(2, K_ENTER);
    run();
    EXPECT_RUN("EN-1");
    EXPECT_EQ(N(0x40), N(g_world.game.weapons[1].flags));
}

// AL-1: SW all unmarked (weapons[1] 00h, [3] 80h, [9] 80h, small_arms_on 0); ALL: bit 6 of each
// set, the other bits kept, small_arms_on 1.
UTEST(assign, AL_1_all)
{
    CASE_START();
    g_world.game.weapons[1].flags = 0x00;
    g_world.game.weapons[9].flags = 0x80;
    g_world.game.small_arms_on = 0;
    want_now();
    want_w.game.weapons[1].flags = 0x40;
    want_w.game.weapons[3].flags = 0xC0;
    want_w.game.weapons[9].flags = 0xC0;
    want_w.game.small_arms_on = 1;
    key(1, K_A);
    run();
    EXPECT_RUN("AL-1");
}

// ------------------------------------------------------------------------ TG: TARGET

// TG-1 (GD:PD-51, AC-32; CP_236 F-5): Down, TARGET: row 1's weapon's slot 3 goes 2 -> 3 and slot 1
// keeps 1; row 1 drawn " W DAMAGED" (the original: slots[1] 1 -> 2, " R DAMAGED"); ESC keeps the
// mode (written at once).
UTEST(assign, TG_1_target)
{
    CASE_START();
    want_now();
    want_w.game.ship.slots[3].mode = 3;
    static const char *const rows[] = {"* C LIGHT BALLISTA", " W DAMAGED", "* W MEDIUM JETTISON",
                                       "* Small Arms 7"};
    arrow(1, K_DOWN);
    key(2, K_T);
    snap(4, 0);
    key(5, K_ESC);
    run();
    EXPECT_RUN("TG-1");
    EXPECT_EQ(N(3), N(snaps[0].modes[3]));
    EXPECT_EQ(N(1), N(snaps[0].modes[1]));
    EXPECT_LIST_IS(0, rows, SW_MARKS, 4, 1, 0);
}

static void set_mode_4(void) { g_world.game.ship.slots[3].mode = 4; }
static void set_mode_80(void) { g_world.game.ship.slots[3].mode = 0x80; }

// TG-2 (unsigned below 3): on row 1, 2 -> 3 -> 0 (each row's letter W, H); a mode of 4 set after
// the open -> 0; 80h -> 0 (a signed compare would give 81h, then X-4's fatal); slot 1 kept.
UTEST(assign, TG_2_cycle)
{
    CASE_START();
    want_now();
    want_w.game.ship.slots[3].mode = 0;
    static const char *const rows_w[] = {"* C LIGHT BALLISTA", " W DAMAGED", "* W MEDIUM JETTISON",
                                         "* Small Arms 7"};
    static const char *const rows_h[] = {"* C LIGHT BALLISTA", " H DAMAGED", "* W MEDIUM JETTISON",
                                         "* Small Arms 7"};
    arrow(1, K_DOWN);
    key(2, K_T);
    snap(4, 0);
    key(5, K_T);
    snap(7, 1);
    call_at(8, set_mode_4);
    key(9, K_T);
    snap(11, 2);
    call_at(12, set_mode_80);
    key(13, K_T);
    snap(15, 3);
    key(16, K_ESC);
    run();
    EXPECT_RUN("TG-2");
    EXPECT_EQ(N(3), N(snaps[0].modes[3]));
    EXPECT_EQ(N(0), N(snaps[1].modes[3]));
    EXPECT_EQ(N(0), N(snaps[2].modes[3]));
    EXPECT_EQ(N(0), N(snaps[3].modes[3]));
    EXPECT_EQ(N(1), N(snaps[3].modes[1]));
    EXPECT_LIST_IS(0, rows_w, SW_MARKS, 4, 1, 0);
    EXPECT_LIST_IS(1, rows_h, SW_MARKS, 4, 1, 0);
    EXPECT_LIST_IS(2, rows_h, SW_MARKS, 4, 1, 0);
    EXPECT_LIST_IS(3, rows_h, SW_MARKS, 4, 1, 0);
}

// TG-3: TARGET on row 2 (the last weapon row, count - 2): slot 9 goes 3 -> 0, row 2 "* H MEDIUM
// JETTISON" (the original: slots[2] 0 -> 1, "* C MEDIUM JETTISON"); on row 3 (the small arms,
// count - 1): nothing changed, the list as before.
UTEST(assign, TG_3_rows)
{
    CASE_START();
    want_now();
    want_w.game.ship.slots[9].mode = 0;
    static const char *const rows[] = {"* C LIGHT BALLISTA", " R DAMAGED", "* H MEDIUM JETTISON",
                                       "* Small Arms 7"};
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    key(3, K_T);
    snap(5, 0);
    key(6, K_ESC);
    run();
    EXPECT_RUN("TG-3 row 2");
    EXPECT_LIST_IS(0, rows, SW_MARKS, 4, 2, 0);

    ASSERT_TRUE(start());
    want_now();
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    arrow(3, K_DOWN);
    snap(4, 0);
    key(5, K_T);
    snap(7, 1);
    key(8, K_ESC);
    run();
    EXPECT_RUN("TG-3 row 3");
    EXPECT_LIST_IS(0, SW_ROWS, SW_MARKS, 4, 3, 0);
    EXPECT_LIST_IS(1, SW_ROWS, SW_MARKS, 4, 3, 0);
}

// ------------------------------------------------------------------- SP, DC: the list's formats

// SP-1 (CP_236 F-6, D-4): Space on row 0: row 0 " C LIGHT BALLISTA" (toggled), row 1 " R DAMAGED"
// (moved to; the original: W, C); Space on row 1: row 1 "* R DAMAGED", row 2 "* W MEDIUM JETTISON"
// (the original: C, H); row 3 untouched.
UTEST(assign, SP_1_space)
{
    CASE_START();
    want_now();
    static const char *const first[] = {" C LIGHT BALLISTA", " R DAMAGED", "* W MEDIUM JETTISON",
                                        "* Small Arms 7"};
    static const int16_t first_marks[] = {0, 0, 1, 1};
    static const char *const second[] = {" C LIGHT BALLISTA", "* R DAMAGED", "* W MEDIUM JETTISON",
                                         "* Small Arms 7"};
    static const int16_t second_marks[] = {0, 1, 1, 1};
    key(1, K_SPACE);
    snap(2, 0);
    key(3, K_SPACE);
    snap(4, 1);
    key(5, K_ESC);
    run();
    EXPECT_RUN("SP-1");
    EXPECT_LIST_IS(0, first, first_marks, 4, 1, 0);
    EXPECT_LIST_IS(1, second, second_marks, 4, 2, 0);
}

// SP-2 (GD:RL-1, the kept reading): Down, Down, Space on row 2 (the last weapon row): it is
// unmarked and Space moves to the small-arms row, which toggles too; row 2 keeps "* W MEDIUM
// JETTISON" (stale), row 3 " Small Arms 7"; OK: weapons[9] 80h, small_arms_on 0.
UTEST(assign, SP_2_last_weapon_row)
{
    CASE_START();
    want_now();
    want_w.game.weapons[9].flags = 0x80;
    want_w.game.small_arms_on = 0;
    static const char *const rows[] = {"* C LIGHT BALLISTA", " R DAMAGED", "* W MEDIUM JETTISON",
                                       " Small Arms 7"};
    static const int16_t marks[] = {1, 0, 0, 0};
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    key(3, K_SPACE);
    snap(4, 0);
    key(5, K_O);
    run();
    EXPECT_RUN("SP-2");
    EXPECT_LIST_IS(0, rows, marks, 4, 3, 0);
}

// SP-3: Space on row 3 toggles the small arms (" Small Arms 7"); a double click on row 3 toggles
// them back ("* Small Arms 7"); OK: the weapons as they were, small_arms_on 1.
UTEST(assign, SP_3_small_arms_row)
{
    CASE_START();
    want_now();
    static const char *const off[] = {"* C LIGHT BALLISTA", " R DAMAGED", "* W MEDIUM JETTISON",
                                      " Small Arms 7"};
    static const int16_t off_marks[] = {1, 0, 1, 0};
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    arrow(3, K_DOWN);
    key(4, K_SPACE);
    snap(5, 0);
    dclick_row(6, 3);
    snap(11, 1);
    key(12, K_O);
    run();
    EXPECT_RUN("SP-3");
    EXPECT_LIST_IS(0, off, off_marks, 4, 3, 0);
    EXPECT_LIST_IS(1, SW_ROWS, SW_MARKS, 4, 3, 0);
}

// SP-4: SP-2's stale row 2, then Up, Up and Space on row 1: row 1 "* R DAMAGED", row 2 " W MEDIUM
// JETTISON": the row Space moves to is formatted and its stale '*' is gone (the original: C, H).
UTEST(assign, SP_4_stale_row_formatted)
{
    CASE_START();
    want_now();
    static const char *const rows[] = {"* C LIGHT BALLISTA", "* R DAMAGED", " W MEDIUM JETTISON",
                                       " Small Arms 7"};
    static const int16_t marks[] = {1, 1, 0, 0};
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    key(3, K_SPACE);
    arrow(4, K_UP);
    arrow(5, K_UP);
    key(6, K_SPACE);
    snap(7, 0);
    key(8, K_ESC);
    run();
    EXPECT_RUN("SP-4");
    EXPECT_LIST_IS(0, rows, marks, 4, 2, 0);
}

// DC-1 (CP_236 F-6, D-4): a double click on row 1 marks it and makes it current: row 1 "* R
// DAMAGED", row 0 "* C LIGHT BALLISTA" (the original: C, W); then on row 0: row 0 " C LIGHT
// BALLISTA" only (the original: W; no row -1).
UTEST(assign, DC_1_double_click)
{
    CASE_START();
    want_now();
    static const char *const first[] = {"* C LIGHT BALLISTA", "* R DAMAGED", "* W MEDIUM JETTISON",
                                        "* Small Arms 7"};
    static const int16_t first_marks[] = {1, 1, 1, 1};
    static const char *const second[] = {" C LIGHT BALLISTA", "* R DAMAGED", "* W MEDIUM JETTISON",
                                         "* Small Arms 7"};
    static const int16_t second_marks[] = {0, 1, 1, 1};
    dclick_row(1, 1);
    snap(6, 0);
    dclick_row(7, 0);
    snap(12, 1);
    key(13, K_ESC);
    run();
    EXPECT_RUN("DC-1");
    EXPECT_LIST_IS(0, first, first_marks, 4, 1, 0);
    EXPECT_LIST_IS(1, second, second_marks, 4, 0, 0);
}

// LT-1 (GD:Q-41's case): Down, TARGET: " W DAMAGED"; a double click on row 1: "* W DAMAGED" (the
// original: "* C DAMAGED") and row 0 "* C LIGHT BALLISTA"; Space: row 1 " W DAMAGED", row 2 "* W
// MEDIUM JETTISON"; OK: slots[3] 3, slots[1] 1, weapons[1] 40h, [3] 80h, [9] C0h.
UTEST(assign, LT_1_letters)
{
    CASE_START();
    want_now();
    want_w.game.ship.slots[3].mode = 3;
    static const char *const a[] = {"* C LIGHT BALLISTA", " W DAMAGED", "* W MEDIUM JETTISON",
                                    "* Small Arms 7"};
    static const int16_t a_marks[] = {1, 0, 1, 1};
    static const char *const b[] = {"* C LIGHT BALLISTA", "* W DAMAGED", "* W MEDIUM JETTISON",
                                    "* Small Arms 7"};
    static const int16_t b_marks[] = {1, 1, 1, 1};
    arrow(1, K_DOWN);
    key(2, K_T);
    snap(4, 0);
    dclick_row(5, 1);
    snap(10, 1);
    key(11, K_SPACE);
    snap(12, 2);
    key(13, K_O);
    run();
    EXPECT_RUN("LT-1");
    EXPECT_LIST_IS(0, a, a_marks, 4, 1, 0);
    EXPECT_LIST_IS(1, b, b_marks, 4, 1, 0);
    EXPECT_LIST_IS(2, a, a_marks, 4, 2, 0);
}

// ------------------------------------------------------------------- KB, SL: moves and the slider

// KB-1 (CP_236 F-3): 'D' twice, 'U' (the arrows' buttons: the event made a key and dispatched
// again), arrow Down: current 1, 2, 1, 2, the knob synced 17 per row; Up twice to row 0; Up at row
// 0: nothing moves, no sync (the list and the slider as before).
UTEST(assign, KB_1_moves)
{
    CASE_START();
    want_now();
    key(1, K_D);
    snap(3, 0);
    key(4, K_D);
    snap(6, 1);
    key(7, K_U);
    snap(9, 2);
    arrow(10, K_DOWN);
    snap(11, 3);
    arrow(12, K_UP);
    arrow(13, K_UP);
    snap(14, 4);
    arrow(15, K_UP);
    snap(16, 5);
    key(17, K_ESC);
    run();
    EXPECT_RUN("KB-1");
    static const int16_t current[6] = {1, 2, 1, 2, 0, 0};
    for (int i = 0; i < 6; i++) {
        EXPECT_LIST_IS(i, SW_ROWS, SW_MARKS, 4, current[i], 0);
        EXPECT_SLIDER_IS(i, current[i] * 17, current[i] * 17 + 17);
    }
}

// SL-1 (CP_236 F-3): OP-3's 11 rows, the knob dragged to the track's end: End (current 10, top
// 2); the knob where the drag left it (61-71: no sync on the slider's pass, where a sync would
// put it at 60-70).
UTEST(assign, SL_1_drag)
{
    CASE_START();
    op3_fixture();
    want_now();
    button(1, 0, true, 0x12B, 0x2E);
    move(4, 0x12B, 0xA0);
    button(7, 0, false, 0x12B, 0xA0);
    snap(10, 0);
    key(11, K_ESC);
    run();
    EXPECT_RUN("SL-1");
    EXPECT_LIST_IS(0, op3_row_ptrs, op3_marks, 11, 10, 2);
    EXPECT_SLIDER_IS(0, 61, 71);
}

// [DR-1.0.1 #252] SL-3 (CP_236 F-3; WS-4's pattern): SW's 4 rows, a click on the track below the
// knob (0-17) moves it by its length (17-34) with no drag, and the list follows: row 1 (the
// audit's CONST-c8c27c4c takes the drag's path, no follow: row 0).
UTEST(assign, SL_3_track_click)
{
    CASE_START();
    want_now();
    button(1, 0, true, 0x12B, 0x50);
    button(1, 0, false, 0x12B, 0x50);
    snap(4, 0);
    key(5, K_ESC);
    run();
    EXPECT_RUN("SL-3");
    EXPECT_LIST_IS(0, SW_ROWS, SW_MARKS, 4, 1, 0);
    EXPECT_SLIDER_IS(0, 17, 34);
}

// ------------------------------------------------------------------- LY, MD, NM: the rules

// LY-1 (TA-1.0.1.8 §4.1, AD-18; C3:Q-1): a save-under record pushed before the call over a sprite
// in the op area: at the open the stack is empty (the sprite erased), saving 0, the buffer's
// first 149 x 143 bytes the op area row by row (the pattern), the rest EEh; after ESC the op area
// is back, saving 1, the stack empty.
UTEST(assign, LY_1_layer)
{
    CASE_START();
    RECT r = {0xC0, 0x40, 0xC7, 0x47};
    g_drawbuf_erase_enabled = 1;
    drawbuf_erase_save(&r);
    for (int y = r.y1; y <= r.y2; y++) {
        memset(tgt->bits + y * W + r.x1, 0x5A, (size_t)(r.x2 - r.x1 + 1));
    }
    ASSERT_EQ(N(1), N(tgt->n_erase));
    want_now();
    snap(1, 0);
    key(2, K_ESC);
    run();
    EXPECT_RUN("LY-1");
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0), N(snaps[0].n_erase));
    EXPECT_EQ(N(0), N(snaps[0].erase_enabled));
    bool held = true;
    for (int y = 0; y < OH && held; y++) {
        for (int x = 0; x < OW && held; x++) {
            held = snaps[0].save[y * OW + x] == spat(OX1 + x, OY1 + y);
        }
    }
    EXPECT_TRUE(held);
    bool tail = true;
    for (int i = OW * OH; i < SAVE_OP; i++) {
        tail = tail && snaps[0].save[i] == 0xEE;
    }
    EXPECT_TRUE(tail);
    EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
    EXPECT_EQ(N(0), N(tgt->n_erase));
    bool back = true;
    for (int y = OY1; y < OY1 + OH && back; y++) {
        for (int x = OX1; x < OX1 + OW && back; x++) {
            back = tgt->bits[y * W + x] == spat(x, y);
        }
    }
    EXPECT_TRUE(back);
}

// MD-1 (CP_236 F-7): row 0's slot (1) in mode 4: the letter is the copy's NUL, so row 0 is "* ".
UTEST(assign, MD_1_mode_4)
{
    CASE_START();
    g_world.game.ship.slots[1].mode = 4;
    want_now();
    static const char *const rows[] = {"* ", " R DAMAGED", "* W MEDIUM JETTISON", "* Small Arms 7"};
    snap(1, 0);
    key(2, K_ESC);
    run();
    EXPECT_RUN("MD-1");
    EXPECT_LIST_IS(0, rows, SW_MARKS, 4, 0, 0);
}

// NM-1 (CP_236 F-7): row 0's name of 30 characters, NUL-ended: "* C " and the 30 (34 characters,
// within the 35-byte block), no fatal.
UTEST(assign, NM_1_long_name)
{
    CASE_START();
    snprintf(g_world.game.weapons[1].name, sizeof g_world.game.weapons[1].name, "%s",
             "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123");
    want_now();
    static const char *const rows[] = {"* C ABCDEFGHIJKLMNOPQRSTUVWXYZ0123", " R DAMAGED",
                                       "* W MEDIUM JETTISON", "* Small Arms 7"};
    ASSERT_EQ(N(34), N(strlen(rows[0])));
    snap(1, 0);
    key(2, K_ESC);
    run();
    EXPECT_RUN("NM-1");
    EXPECT_LIST_IS(0, rows, SW_MARKS, 4, 0, 0);
}

// =============================================================== [DR-1.0.1 #237] ASSIGN CREW

// The right-hand panel's last button for the close: a zeroed control whose next is a test text
// button at (10, 150), 1Eh x 0Fh.
static GADGET panel_last;

static GADGET *test_button_make(void)
{
    GADGET *g = gui_button_create(0x63, 0x64, 10, 150, 0x1E, 0x0F, 'Q', "^QUIT");
    if (g == NULL) {
        exit(98);
    }
    return g;
}

// start() with the panel's last button, the AC base crew (6, 15, 9; need 10, crew_min 20) and the
// crew dialog's open test.
static bool crew_start(void)
{
    if (!start()) {
        return false;
    }
    memset(&panel_last, 0, sizeof panel_last);
    panel_last.next = test_button_make();
    g_panel_last_button = &panel_last;
    g_screen_buttons = NULL;
    open_test = OPEN_CREW;
    crew_world(6, 15, 9, 10, 20);
    return true;
}

#define CREW_START()                                                                               \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's SETCREW.BTN");    \
        }                                                                                          \
        ASSERT_TRUE(crew_start());                                                                 \
    } while (0)

// A keep (CP_237 F-7): want_p's three counts, want_w's ten weapon timers (t0-t2, the rest 0) and
// the ship's maneuver, as ship_crew_update leaves them (tmp/plan237's model).
static void want_keep(int16_t g, int16_t r, int16_t s, uint8_t t0, uint8_t t1, uint8_t t2,
                      uint8_t maneuver)
{
    want_p.gunners = g;
    want_p.sailing_crew = r;
    want_p.spare_crew = s;
    memset(want_w.game.weapon_timers, 0, sizeof want_w.game.weapon_timers);
    want_w.game.weapon_timers[0] = t0;
    want_w.game.weapon_timers[1] = t1;
    want_w.game.weapon_timers[2] = t2;
    want_w.game.ship.maneuver = maneuver;
}

// The sliders' rows (the knobs' middle) and a knob's centre: knob k at B4h + k + 6
// (gui_slider_knob_to and gui_slider_hit).
enum { ROW_G = 0x2D, ROW_R = 0x4D };

static int16_t knob_x(int k) { return (int16_t)(0xB4 + k + 6); }

// A left click (press and release in one step).
static void click(int step, int16_t x, int16_t y)
{
    button(step, 0, true, x, y);
    button(step, 0, false, x, y);
}

// A right click below the six buttons, on no control.
static void right_click_crew(int step)
{
    button(step, 1, true, 0xF0, 0x88);
    button(step, 1, false, 0xF0, 0x88);
}

// One number as CP_237 F-1 draws it, with C3's drawers: its box (x + 4Dh, y)-(x + 5Fh, y + 8) in
// the face colour, the text at (x + 4Eh, y) in 20h.
static void ref_number(int16_t v, int16_t x, int16_t y)
{
    char buf[16];
    snprintf(buf, sizeof buf, "%d", (int)v);
    RECT r = {(int16_t)(x + 0x4D), y, (int16_t)(x + 0x5F), (int16_t)(y + 8)};
    gfx_set_color(FACE);
    gfx_fill_rect(&r);
    text_move_to((int16_t)(x + 0x4E), y);
    gfx_set_color(0x20);
    text_draw(buf);
}

// SETCREW.BTN as F-2 leaves it: each control coloured 20h and moved by (B0h, 17h); *ok when the
// file gives six buttons, the first at (B5h, 35h), the last EXIT (19h) at (118h, 76h).
static GADGET *ref_setcrew(bool *ok)
{
    GADGET *list = btn_load("setcrew");
    int n = 0;
    GADGET *last = NULL;
    for (GADGET *g = list; g != NULL; g = g->next) {
        if (g->type != 1 || g->data == NULL) {
            exit(98);
        }
        ((GUI_BUTTON *)g->data)->color = 0x20;
        g->x = (int16_t)(g->x + 0xB0);
        g->y = (int16_t)(g->y + 0x17);
        last = g;
        n++;
    }
    *ok = n == 6 && list->x == 0xB5 && list->y == 0x35 && last->id == 0x19 && last->x == 0x118 &&
          last->y == 0x76;
    return list;
}

// The box as CP_237 F-2 draws it, on ref over the pattern: the panel (B2h, 19h) 87h x 74h, flags
// 40h, raised; the bar at (B4h, 6Ch) 82h wide in colour 2 filled to fill; the rigging slider at
// (B4h, 49h) (knob k2), the gunners' at (B4h, 29h) (knob k1), each 82h x 8, 0-81h, its track drawn,
// and the six buttons; the title "ASSIGN CREW  TOTAL <total>" in 82h px at (B1h, 1Ch); the labels
// WEAPON:, RIGGING:, SPARE: shadowed at (D8h, 3Ch / 5Ch / 7Dh) in 20h; the three numbers at rows
// 3Bh, 5Bh, 7Ch. *ok as ref_setcrew's.
static void ref_crew(int16_t g, int16_t r, int16_t s, int16_t k1, int16_t k2, int16_t fill,
                     int16_t total, bool *ok)
{
    fill_spat(ref);
    drawbuf_select(ref);
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = 0xB2;
    panel.y = 0x19;
    panel.w = 0x87;
    panel.h = 0x74;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
    GADGET *buttons = ref_setcrew(ok);
    GUI_SLIDER r1 = {0, 0x81, k1, (int16_t)(k1 + 10), {0}};
    GUI_SLIDER r2 = {0, 0x81, k2, (int16_t)(k2 + 10), {0}};
    GADGET s1;
    GADGET s2;
    memset(&s1, 0, sizeof s1);
    memset(&s2, 0, sizeof s2);
    s1.id = 0x3EA;
    s1.type = 2;
    s1.x = 0xB4;
    s1.y = 0x29;
    s1.w = 0x82;
    s1.h = 8;
    s1.flags = 4;
    s1.data = &r1;
    s1.next = buttons;
    s2 = s1;
    s2.id = 0x3EB;
    s2.y = 0x49;
    s2.data = &r2;
    s2.next = &s1;
    gui_draw_bar(0xB4, 0x6C, 2, 0x82, fill);
    gui_draw_controls(&s2);
    char title[32];
    snprintf(title, sizeof title, "ASSIGN CREW  TOTAL %d", (int)total);
    gui_draw_title(0x82, 0xB1, 0x1C, title);
    text_draw_shadowed(0xD8, 0x3C, 0x20, "WEAPON:");
    text_draw_shadowed(0xD8, 0x5C, 0x20, "RIGGING:");
    text_draw_shadowed(0xD8, 0x7D, 0x20, "SPARE:");
    ref_number(g, 0xB0, 0x3B);
    ref_number(r, 0xB0, 0x5B);
    ref_number(s, 0xB0, 0x7C);
    gui_controls_free(buttons);
    drawbuf_select(tgt);
}

// The numbers' boxes and the bar; with the sliders, without their right frame (B3h-135h: a knob at
// the stand-in 80h overdraws the frame at 136h, and its erase leaves the track colour there); the
// whole panel.
static bool crew_numbers_equal(const uint8_t *got)
{
    return region_equal("gunners", got, 0xFD, 0x3B, 0x10F, 0x43) &&
           region_equal("rigging", got, 0xFD, 0x5B, 0x10F, 0x63) &&
           region_equal("spare", got, 0xFD, 0x7C, 0x10F, 0x84) &&
           region_equal("bar", got, 0xB4, 0x6B, 0x136, 0x70);
}

static bool crew_parts_equal(const uint8_t *got)
{
    return crew_numbers_equal(got) &&
           region_equal("gunners slider", got, 0xB3, 0x28, 0x135, 0x31) &&
           region_equal("rigging slider", got, 0xB3, 0x48, 0x135, 0x51);
}

static bool crew_panel_equal(const uint8_t *got)
{
    return region_equal("panel", got, 0xB2, 0x19, 0x138, 0x8C);
}

// Two snapshots' numbers, bar and sliders the same (a refused button draws nothing there).
static bool crew_parts_same(const uint8_t *a, const uint8_t *b)
{
    static const int boxes[6][4] = {{0xFD, 0x3B, 0x10F, 0x43}, {0xFD, 0x5B, 0x10F, 0x63},
                                    {0xFD, 0x7C, 0x10F, 0x84}, {0xB4, 0x6B, 0x136, 0x70},
                                    {0xB3, 0x28, 0x135, 0x31}, {0xB3, 0x48, 0x135, 0x51}};
    for (int i = 0; i < 6; i++) {
        for (int y = boxes[i][1]; y <= boxes[i][3]; y++) {
            for (int x = boxes[i][0]; x <= boxes[i][2]; x++) {
                if (a[y * W + x] != b[y * W + x]) {
                    fprintf(stderr, "parts differ at (%d, %d)\n", x, y);
                    return false;
                }
            }
        }
    }
    return true;
}

// The snapshot's numbers, bar and sliders as ref_crew draws them (taken, the reference's first
// number box asserted drawn: the face colour at its corner).
#define EXPECT_CREW_IS(slot, g, r, s, k1, k2, fill, total)                                         \
    do {                                                                                           \
        ASSERT_TRUE(snaps[(slot)].taken);                                                          \
        bool ok_ = false;                                                                          \
        ref_crew((int16_t)(g), (int16_t)(r), (int16_t)(s), (int16_t)(k1), (int16_t)(k2),           \
                 (int16_t)(fill), (int16_t)(total), &ok_);                                         \
        ASSERT_TRUE(ok_);                                                                          \
        ASSERT_EQ(N(FACE), N(ref->bits[0x3B * W + 0xFD]));                                         \
        EXPECT_TRUE(crew_parts_equal(snaps[(slot)].pic));                                          \
    } while (0)

// The snapshot's numbers and bar alone (the knob after a drag is where the mouse left it).
#define EXPECT_CREW_NUMBERS(slot, g, r, s, fill)                                                   \
    do {                                                                                           \
        ASSERT_TRUE(snaps[(slot)].taken);                                                          \
        bool ok_ = false;                                                                          \
        ref_crew((int16_t)(g), (int16_t)(r), (int16_t)(s), 0, 0, (int16_t)(fill), 0, &ok_);        \
        ASSERT_TRUE(ok_);                                                                          \
        ASSERT_EQ(N(FACE), N(ref->bits[0x3B * W + 0xFD]));                                         \
        EXPECT_TRUE(crew_numbers_equal(snaps[(slot)].pic));                                        \
    } while (0)

// Whether a pending update rectangle of tgt holds (x1, y1)-(x2, y2).
static bool marked(int x1, int y1, int x2, int y2)
{
    for (int i = 0; i < tgt->n_update; i++) {
        const DRAWBUF_UPDATE *u = &tgt->update[i];
        if (u->flag != 0 && u->r.x1 <= x1 && u->r.y1 <= y1 && u->r.x2 >= x2 && u->r.y2 >= y2) {
            return true;
        }
    }
    return false;
}

// ------------------------------------------------------------------ CD, EM, CO: the numbers, open

// CD-1 (CP_237 F-1): crew_assign_draw_counts(7, 345, -12, 10, 20) on a cleared grid: "7" at row
// 38h, "-12" at 58h, "345" at 79h, each box (57h)-(69h) 8 px high in the face colour with its text
// at 58h in 20h, the pattern around; each box marked; g_sprintf_buf "345".
UTEST(assign, CD_1_draw_counts)
{
    CREW_START();
    fill_spat(tgt);
    ASSERT_FALSE(marked(0x57, 0x38, 0x69, 0x40));
    crew_assign_draw_counts(7, 345, -12, 10, 20);
    fill_spat(ref);
    drawbuf_select(ref);
    ref_number(7, 10, 0x38);
    ref_number(-12, 10, 0x58);
    ref_number(345, 10, 0x79);
    drawbuf_select(tgt);
    ASSERT_EQ(N(FACE), N(ref->bits[0x38 * W + 0x57]));
    EXPECT_TRUE(region_equal("CD-1", tgt->bits, 0x50, 0x30, 0x70, 0x88));
    EXPECT_TRUE(marked(0x57, 0x38, 0x69, 0x40));
    EXPECT_TRUE(marked(0x57, 0x58, 0x69, 0x60));
    EXPECT_TRUE(marked(0x57, 0x79, 0x69, 0x81));
    EXPECT_STREQ("345", g_sprintf_buf);
}

// EM-1 (CP_237 F-2): no crew: the box "YOU HAVE NO CREW TO ASSIGN." alone, closed by Enter; the
// panel's top (B0h, 17h)-(13Ch, 30h), above the box's place, still the pattern; the World (timers
// 77h, maneuver 7) and the party as they were.
UTEST(assign, EM_1_no_crew)
{
    CREW_START();
    crew_world(0, 0, 0, 10, 20);
    open_test = OPEN_FIRST;
    want_now();
    key(1, K_ENTER);
    run_crew();
    EXPECT_TRUE(R.opened);
    EXPECT_TRUE(R.live);
    EXPECT_TRUE(R.no_draw);
    EXPECT_TRUE(R.party);
    EXPECT_TRUE(R.passthrough);
    EXPECT_TRUE(world_is("EM-1"));
    ASSERT_EQ(N(1), N(log_n));
    EXPECT_STREQ("box: YOU HAVE NO CREW TO ASSIGN.", log_names[0]);
    bool untouched = true;
    for (int y = 0x17; y <= 0x30 && untouched; y++) {
        for (int x = 0xB0; x <= 0x13C && untouched; x++) {
            untouched = tgt->bits[y * W + x] == spat(x, y);
        }
    }
    EXPECT_TRUE(untouched);
}

// EM-2: each count alone opens the box: (0, 0, 1) has the fill 130 at the open, so ESC keeps
// (timers 60, 60, 60, maneuver 5); (0, 1, 0) and (1, 0, 0) have the fill 0: ESC discards.
UTEST(assign, EM_2_each_count)
{
    static const int16_t crews[3][3] = {{0, 0, 1}, {0, 1, 0}, {1, 0, 0}};
    static const char *const rows[3] = {"EM-2 (0, 0, 1)", "EM-2 (0, 1, 0)", "EM-2 (1, 0, 0)"};
    for (int k = 0; k < 3; k++) {
        CREW_START();
        crew_world(crews[k][0], crews[k][1], crews[k][2], 10, 20);
        want_now();
        if (k == 0) {
            want_keep(0, 0, 1, 60, 60, 60, 5);
        }
        key(1, K_ESC);
        run_crew();
        EXPECT_RUN(rows[k]);
    }
}

// CO-1 (CP_237 F-2, F-10; AD-18): the AC base's box: the panel, the title "ASSIGN CREW  TOTAL 30",
// the labels, "6", "15", "9", the knobs 66-76 and 86-96, the bar 39, SETCREW's six buttons moved to
// (B5h, 35h) ... (118h, 76h) in 20h; at the snapshot saving 0 and the erase stack empty; ESC keeps
// (the fill 39): timers 0, maneuver 4.
UTEST(assign, CO_1_box)
{
    CREW_START();
    want_now();
    want_keep(6, 15, 9, 0, 0, 0, 4);
    snap(1, 0);
    key(2, K_ESC);
    run_crew();
    EXPECT_RUN("CO-1");
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0), N(snaps[0].n_erase));
    EXPECT_EQ(N(0), N(snaps[0].erase_enabled));
    bool ok = false;
    ref_crew(6, 15, 9, 66, 86, 39, 30, &ok);
    ASSERT_TRUE(ok);
    EXPECT_TRUE(crew_panel_equal(snaps[0].pic));
}

// CO-2 (F-2's clamp and stand-in): need = crew_min = 128: (137, 9, 1), (138, 10, 1), (139, 11, 1)
// give the knobs 127/0, 128/0, 128/1 and the fill 0 (ESC discards); need = crew_min = 0: (3, 4,
// 5) gives 128/128 (no - 10) and the fill 54: ESC keeps.
UTEST(assign, CO_2_knobs)
{
    static const int16_t rows[4][8] = {{137, 9, 1, 128, 127, 0, 0, 147},
                                       {138, 10, 1, 128, 128, 0, 0, 149},
                                       {139, 11, 1, 128, 128, 1, 0, 151},
                                       {3, 4, 5, 0, 128, 128, 54, 12}};
    for (int k = 0; k < 4; k++) {
        const int16_t *c = rows[k];
        CREW_START();
        crew_world(c[0], c[1], c[2], c[3], (uint8_t)c[3]);
        want_now();
        if (k == 3) {
            want_keep(3, 4, 5, 60, 2, 0, 3);
        }
        snap(1, 0);
        key(2, K_ESC);
        run_crew();
        EXPECT_RUN("CO-2");
        EXPECT_CREW_IS(0, c[0], c[1], c[2], c[4], c[5], c[6], c[7]);
    }
}

// CO-3 (the register at the open): (100, 29, 1), total 130: the fill 1, ESC keeps (timers 0,
// maneuver 3); (100, 30, 1), total 131: the fill 0, ESC discards.
UTEST(assign, CO_3_fill)
{
    for (int k = 0; k < 2; k++) {
        CREW_START();
        crew_world(100, (int16_t)(29 + k), 1, 10, 20);
        want_now();
        if (k == 0) {
            want_keep(100, 29, 1, 0, 0, 0, 3);
        }
        key(1, K_ESC);
        run_crew();
        EXPECT_RUN(k == 0 ? "CO-3 keep" : "CO-3 discard");
    }
}

// [DR-1.0.1 #252] CO-4 (CP_237 F-2, D-2: the fill's LXRSH): (28000, 227, -28235), total -8:
// (-28235 x 82h << 12, wrapping to 2,145,296,384) / -8 = -268,162,048, SAR 12 -65,470 (FFFF0042h),
// its low word 66; the audit's CONST-d639b4cc sets the shift's bit 0 on a negative: 67.
UTEST(assign, CO_4_fill_negative_shift)
{
    CREW_START();
    crew_world(28000, 227, -28235, 10, 20);
    want_now();
    snap(1, 0);
    key(2, K_ESC);
    run_crew();
    EXPECT_CREW_NUMBERS(0, 28000, 227, -28235, 66);
}

// ------------------------------------------------------------------ BT, BG, KZ: the buttons

// BT-1 (CP_237 F-4): the AC base, then -W, +W, -R, +R, +R (a snapshot after each), EXIT: (5, 15,
// 10) fill 43 knob 1 54; (6, 15, 9) fill 39 knob 1 66; (6, 14, 10) fill 43 knob 2 79; (6, 15, 9)
// knob 2 86; (6, 16, 8) fill 34 knob 2 92; EXIT stores (6, 16, 8).
UTEST(assign, BT_1_buttons)
{
    CREW_START();
    want_now();
    want_keep(6, 16, 8, 0, 0, 0, 4);
    key(1, K_A);
    snap(2, 0);
    key(3, K_B);
    snap(4, 1);
    key(5, K_C);
    snap(6, 2);
    key(7, K_D);
    snap(8, 3);
    key(9, K_D);
    snap(10, 4);
    key(11, K_X);
    run_crew();
    EXPECT_RUN("BT-1");
    EXPECT_CREW_IS(0, 5, 15, 10, 54, 86, 43, 30);
    EXPECT_CREW_IS(1, 6, 15, 9, 66, 86, 39, 30);
    EXPECT_CREW_IS(2, 6, 14, 10, 66, 79, 43, 30);
    EXPECT_CREW_IS(3, 6, 15, 9, 66, 86, 39, 30);
    EXPECT_CREW_IS(4, 6, 16, 8, 66, 92, 34, 30);
}

// One button guard's two sides: the refused crew (nothing drawn: the snapshots before and after
// the same) and the accepted one, each stored by EXIT.
typedef struct GuardRow {
    const char *name;
    uint8_t scan;
    int16_t need, cmin;
    int16_t c[3];      // the crew
    int16_t w[3];      // stored by EXIT
    uint8_t t[3], man; // ship_crew_update's
    bool refused;
} GuardRow;

static const GuardRow guard_rows[] = {
    {"BG-1 -W on 0", K_A, 10, 20, {0, 15, 9}, {0, 15, 9}, {60, 60, 60}, 4, true},
    {"BG-1 -W on 1", K_A, 10, 20, {1, 15, 9}, {0, 15, 10}, {60, 60, 60}, 4, false},
    {"BG-2 +W at need", K_B, 10, 20, {10, 15, 5}, {10, 15, 5}, {0, 0, 0}, 4, true},
    {"BG-2 +W below need", K_B, 10, 20, {9, 15, 6}, {10, 15, 5}, {0, 0, 0}, 4, false},
    {"BG-3 +W no spare", K_B, 10, 20, {6, 15, 0}, {6, 15, 0}, {0, 0, 0}, 4, true},
    {"BG-3 +W one spare", K_B, 10, 20, {6, 15, 1}, {7, 15, 0}, {0, 0, 0}, 4, false},
    {"BG-4 -R on 0", K_C, 10, 20, {6, 0, 9}, {6, 0, 9}, {0, 0, 0}, 5, true},
    {"BG-4 -R on 1", K_C, 10, 20, {6, 1, 9}, {6, 0, 10}, {0, 0, 0}, 5, false},
    {"BG-5 +R at crew_min", K_D, 10, 20, {6, 20, 4}, {6, 20, 4}, {0, 0, 0}, 3, true},
    {"BG-5 +R below crew_min", K_D, 10, 20, {6, 19, 5}, {6, 20, 4}, {0, 0, 0}, 3, false},
    {"BG-6 +R no spare", K_D, 10, 20, {6, 15, 0}, {6, 15, 0}, {0, 0, 0}, 4, true},
    {"BG-6 +R one spare", K_D, 10, 20, {6, 15, 1}, {6, 16, 0}, {0, 0, 0}, 4, false},
};

// BG-1-BG-6 (CP_237 F-4's guards, both sides): -W while gunners are not 0, +W below need with a
// spare man, -R while rigging is not 0, +R below crew_min with a spare man.
UTEST(assign, BG_guards)
{
    for (size_t k = 0; k < COUNT(guard_rows); k++) {
        const GuardRow *row = &guard_rows[k];
        CREW_START();
        crew_world(row->c[0], row->c[1], row->c[2], row->need, (uint8_t)row->cmin);
        want_now();
        want_keep(row->w[0], row->w[1], row->w[2], row->t[0], row->t[1], row->t[2], row->man);
        snap(1, 0);
        key(2, row->scan);
        snap(3, 1);
        key(4, K_X);
        run_crew();
        EXPECT_RUN(row->name);
        ASSERT_TRUE(snaps[0].taken);
        ASSERT_TRUE(snaps[1].taken);
        EXPECT_EQ(row->refused, crew_parts_same(snaps[0].pic, snaps[1].pic));
    }
}

// KZ-1 (F-4's stand-in after a button): (3, 4, 5), need = crew_min = 0: -W gives (2, 4, 6), the
// knobs 118/118 (80h - 10) and the fill 65; the register is the rigging knob, 118: ESC keeps.
UTEST(assign, KZ_1_zero_after_button)
{
    CREW_START();
    crew_world(3, 4, 5, 0, 0);
    want_now();
    want_keep(2, 4, 6, 60, 2, 2, 3);
    key(1, K_A);
    snap(2, 0);
    key(3, K_ESC);
    run_crew();
    EXPECT_RUN("KZ-1");
    EXPECT_CREW_IS(0, 2, 4, 6, 118, 118, 65, 12);
}

// ------------------------------------------------------------------ RG, EZ: the register, leaving

// RG-1 (p704_crew; GD §13, TA-1.0.1.8 AD-13): S3's crew (4, 18, 18), need 5, crew_min 20,
// difficulty 0, penalty 0: -W, then ESC keeps (3, 18, 19) (the register the rigging knob, 105):
// weapon_timers 60, 2 (p704_crew.expect's weapon_timers[1]), the rest 0; the maneuver 0 at EASY;
// nothing else.
UTEST(assign, RG_1_p704_crew)
{
    CREW_START();
    crew_world(4, 18, 18, 5, 20);
    g_world.game.maneuver_penalty = 0;
    g_prefs.difficulty = 0;
    want_now();
    want_keep(3, 18, 19, 60, 2, 0, 0);
    key(1, K_A);
    key(2, K_ESC);
    run_crew();
    EXPECT_RUN("RG-1");
    EXPECT_EQ(N(3), N(g_party.gunners));
    EXPECT_EQ(N(19), N(g_party.spare_crew));
}

// RG-2 (the knob clamp as the register): (2, r, 5), need 10, crew_min 128, r 9 / 10 / 11: +W gives
// the rigging knob 0 / 0 / 1: ESC discards, discards, keeps (3, 11, 4) (timers 60, 2, maneuver 5).
UTEST(assign, RG_2_register_knob)
{
    for (int k = 0; k < 3; k++) {
        int16_t r = (int16_t)(9 + k);
        CREW_START();
        crew_world(2, r, 5, 10, 128);
        want_now();
        if (k == 2) {
            want_keep(3, 11, 4, 60, 2, 0, 5);
        }
        key(1, K_B);
        key(2, K_ESC);
        run_crew();
        static const char *const rows[3] = {"RG-2 r 9", "RG-2 r 10", "RG-2 r 11"};
        EXPECT_RUN(rows[k]);
    }
}

// RG-3 (F-3): the AC base, +W, then CANCEL ('E'): nothing stored; (6, 15, 0) (the fill 0): ESC
// discards; EXIT keeps (timers 0, maneuver 4).
UTEST(assign, RG_3_cancel_esc_exit)
{
    CREW_START();
    want_now();
    key(1, K_B);
    key(2, K_E);
    run_crew();
    EXPECT_RUN("RG-3 CANCEL");

    for (int k = 0; k < 2; k++) {
        CREW_START();
        crew_world(6, 15, 0, 10, 20);
        want_now();
        if (k == 1) {
            want_keep(6, 15, 0, 0, 0, 0, 4);
        }
        key(1, k == 0 ? K_ESC : K_X);
        run_crew();
        EXPECT_RUN(k == 0 ? "RG-3 ESC" : "RG-3 EXIT");
    }
}

// RG-4 (a right release leaves through the register): the right press comes first, and the
// dispatcher gives it, as no hotkey, to the default id's control, the rigging slider (C3's
// gui_find_target), whose click path sets the rigging from its knob (86: 14) before the release
// leaves. After -W on the AC base it keeps (5, 14, 11) (the register the rigging knob, 86); after
// +W on RG-2's r 10 (the rigging knob 0) it discards.
UTEST(assign, RG_4_right_click)
{
    CREW_START();
    want_now();
    want_keep(5, 14, 11, 0, 0, 0, 4);
    key(1, K_A);
    right_click_crew(2);
    run_crew();
    EXPECT_RUN("RG-4 keep");

    CREW_START();
    crew_world(2, 10, 5, 10, 128);
    want_now();
    key(1, K_B);
    right_click_crew(2);
    run_crew();
    EXPECT_RUN("RG-4 discard");
}

// EZ-1 (F-7): EXIT on the AC base at difficulty 1 / 0: the maneuver 4 (penalty -1 passed) / 0.
UTEST(assign, EZ_1_easy)
{
    for (int k = 0; k < 2; k++) {
        CREW_START();
        g_prefs.difficulty = (int16_t)(1 - k);
        want_now();
        want_keep(6, 15, 9, 0, 0, 0, (uint8_t)(k == 0 ? 4 : 0));
        key(1, K_X);
        run_crew();
        EXPECT_RUN(k == 0 ? "EZ-1 difficulty 1" : "EZ-1 difficulty 0");
    }
}

// ------------------------------------------------------------------ SC, DR, TZ: the sliders

// SC-1 (F-5's click): need = crew_min = 119 (the count is the knob): (20, 30, 50), a click right
// of knob 1 (11-21) moves it to 21: (21, 30, 49) drawn, the bar still 65; EXIT stores them.
UTEST(assign, SC_1_click)
{
    CREW_START();
    crew_world(20, 30, 50, 119, 119);
    want_now();
    want_keep(21, 30, 49, 0, 0, 0, 5);
    click(1, (int16_t)(0xB4 + 60), ROW_G);
    snap(6, 0);
    key(7, K_X);
    run_crew();
    EXPECT_RUN("SC-1");
    EXPECT_CREW_IS(0, 21, 30, 49, 21, 22, 65, 100);
}

// SC-2 (a click leaves the register): (20, 30, 0), the fill 0: a click left of knob 1 gives "1",
// "30", "19"; ESC discards.
UTEST(assign, SC_2_click_keeps_register)
{
    CREW_START();
    crew_world(20, 30, 0, 119, 119);
    want_now();
    click(1, 0xB5, ROW_G);
    snap(6, 0);
    key(7, K_ESC);
    run_crew();
    EXPECT_RUN("SC-2");
    EXPECT_CREW_NUMBERS(0, 1, 30, 19, 0);
}

// SC-3 (the clamp below 0): a click right of knob 1 on (20, 30, 0) / (20, 30, 1), then EXIT:
// (20, 30, 0) / (21, 30, 0).
UTEST(assign, SC_3_clamp)
{
    for (int k = 0; k < 2; k++) {
        CREW_START();
        crew_world(20, 30, (int16_t)k, 119, 119);
        want_now();
        want_keep((int16_t)(20 + k), 30, 0, 0, 0, 0, 5);
        click(1, (int16_t)(0xB4 + 60), ROW_G);
        key(6, K_X);
        run_crew();
        EXPECT_RUN(k == 0 ? "SC-3 (20, 30, 0)" : "SC-3 (20, 30, 1)");
    }
}

// SC-4 (the click's stand-in): (5, 5, 200), need 0: a click left of knob 1 (at 128) gives the
// gunners 80h: EXIT stores (128, 5, 77).
UTEST(assign, SC_4_need_0)
{
    CREW_START();
    crew_world(5, 5, 200, 0, 20);
    want_now();
    want_keep(128, 5, 77, 0, 0, 0, 5);
    click(1, 0xB5, ROW_G);
    key(6, K_X);
    run_crew();
    EXPECT_RUN("SC-4");
}

// SC-5 (F-6's click): (30, 20, 50), crew_min 119: a click right of knob 2 gives (30, 21, 49);
// crew_min 0, (5, 5, 200): a click left of knob 2 gives (5, 128, 77); EXIT stores each.
UTEST(assign, SC_5_rigging_click)
{
    CREW_START();
    crew_world(30, 20, 50, 10, 119);
    want_now();
    want_keep(30, 21, 49, 0, 0, 0, 5);
    click(1, (int16_t)(0xB4 + 60), ROW_R);
    key(6, K_X);
    run_crew();
    EXPECT_RUN("SC-5 right");

    CREW_START();
    crew_world(5, 5, 200, 10, 0);
    want_now();
    want_keep(5, 128, 77, 0, 0, 0, 3);
    click(1, 0xB5, ROW_R);
    key(6, K_X);
    run_crew();
    EXPECT_RUN("SC-5 left");
}

// DR-1 (F-5's drag): (20, 30, 50), need 119: knob 1 dragged to 40, then 60 (a snapshot after
// each), released: "40", "30", "30" with the fill 39, then "60", "30", "10" with 13; ESC keeps
// (60, 30, 10) (the register the last fill).
UTEST(assign, DR_1_drag)
{
    CREW_START();
    crew_world(20, 30, 50, 119, 20);
    want_now();
    want_keep(60, 30, 10, 0, 0, 0, 3);
    button(1, 0, true, knob_x(11), ROW_G);
    move(4, knob_x(40), ROW_G);
    snap(7, 0);
    move(8, knob_x(60), ROW_G);
    snap(11, 1);
    button(12, 0, false, knob_x(60), ROW_G);
    key(14, K_ESC);
    run_crew();
    EXPECT_RUN("DR-1");
    EXPECT_CREW_NUMBERS(0, 40, 30, 30, 39);
    EXPECT_CREW_NUMBERS(1, 60, 30, 10, 13);
}

// DR-2 (the clamp in the drag): the same, knob 1 to the track's end (119): "70", "30", "0", the
// fill 0; ESC discards.
UTEST(assign, DR_2_drag_clamp)
{
    CREW_START();
    crew_world(20, 30, 50, 119, 20);
    want_now();
    button(1, 0, true, knob_x(11), ROW_G);
    move(4, knob_x(119), ROW_G);
    snap(7, 0);
    button(8, 0, false, knob_x(119), ROW_G);
    key(10, K_ESC);
    run_crew();
    EXPECT_RUN("DR-2");
    EXPECT_CREW_NUMBERS(0, 70, 30, 0, 0);
}

// DR-3 (the gunners' drag stand-in 0): (5, 5, 10), need 0, crew_min 20: -W (knob 1 at 118), then
// knob 1 dragged: the gunners 0, (0, 5, 15), the fill 97; ESC keeps.
UTEST(assign, DR_3_drag_need_0)
{
    CREW_START();
    crew_world(5, 5, 10, 0, 20);
    want_now();
    want_keep(0, 5, 15, 60, 60, 60, 5);
    key(1, K_A);
    button(3, 0, true, knob_x(118), ROW_G);
    move(6, knob_x(60), ROW_G);
    snap(9, 0);
    button(10, 0, false, knob_x(60), ROW_G);
    key(12, K_ESC);
    run_crew();
    EXPECT_RUN("DR-3");
    EXPECT_CREW_NUMBERS(0, 0, 5, 15, 97);
}

// DR-4 (the gunners' drag needs a spare count not 0): (4, 5, 1), need = crew_min = 10: +W (the
// register 54), then knob 1 pressed and moved to the track's end in one step: no drag loop (spare
// 0), the bar not drawn, (5, 5, 0) kept. (5, 5, -1), need 119: spare -1 drags; knob 1 to 2 gives
// (2, 5, 2) and the fill 28, kept.
UTEST(assign, DR_4_drag_spare)
{
    CREW_START();
    crew_world(4, 5, 1, 10, 10);
    want_now();
    want_keep(5, 5, 0, 0, 0, 0, 4);
    key(1, K_B);
    snap(2, 0);
    button(3, 0, true, knob_x(54), ROW_G);
    move(3, knob_x(119), ROW_G);
    button(6, 0, false, knob_x(119), ROW_G);
    snap(8, 1);
    key(9, K_ESC);
    run_crew();
    EXPECT_RUN("DR-4 spare 0");
    ASSERT_TRUE(snaps[0].taken);
    ASSERT_TRUE(snaps[1].taken);
    bool ok = false;
    ref_crew(5, 5, 0, 54, 54, 0, 10, &ok);
    ASSERT_TRUE(ok);
    EXPECT_TRUE(region_equal("bar after +W", snaps[0].pic, 0xB4, 0x6B, 0x136, 0x70));
    EXPECT_TRUE(region_equal("bar after the press", snaps[1].pic, 0xB4, 0x6B, 0x136, 0x70));
    EXPECT_CREW_NUMBERS(1, 5, 5, 0, 0);

    CREW_START();
    crew_world(5, 5, -1, 119, 20);
    want_now();
    want_keep(2, 5, 2, 60, 2, 2, 5);
    button(1, 0, true, knob_x(0), ROW_G);
    move(4, knob_x(2), ROW_G);
    snap(7, 0);
    button(8, 0, false, knob_x(2), ROW_G);
    key(10, K_ESC);
    run_crew();
    EXPECT_RUN("DR-4 spare -1");
    EXPECT_CREW_NUMBERS(0, 2, 5, 2, 28);
}

// DR-5 (F-6's drag): (30, 20, 50), crew_min 119: knob 2 dragged to 40, then 60: "30", "40", "30"
// with the fill 39, then "30", "60", "10" with 13; ESC keeps.
UTEST(assign, DR_5_rigging_drag)
{
    CREW_START();
    crew_world(30, 20, 50, 10, 119);
    want_now();
    want_keep(30, 60, 10, 0, 0, 0, 4);
    button(1, 0, true, knob_x(11), ROW_R);
    move(4, knob_x(40), ROW_R);
    snap(7, 0);
    move(8, knob_x(60), ROW_R);
    snap(11, 1);
    button(12, 0, false, knob_x(60), ROW_R);
    key(14, K_ESC);
    run_crew();
    EXPECT_RUN("DR-5");
    EXPECT_CREW_NUMBERS(0, 30, 40, 30, 39);
    EXPECT_CREW_NUMBERS(1, 30, 60, 10, 13);
}

// DR-6 (the rigging's drag stand-in 80h): (5, 5, 200), crew_min 0: -R (knob 2 at 118), then knob 2
// dragged: the rigging 80h, (5, 128, 77), the fill 47; ESC keeps.
UTEST(assign, DR_6_rigging_drag_cmin_0)
{
    CREW_START();
    crew_world(5, 5, 200, 10, 0);
    want_now();
    want_keep(5, 128, 77, 0, 0, 0, 3);
    key(1, K_C);
    button(3, 0, true, knob_x(118), ROW_R);
    move(6, knob_x(60), ROW_R);
    snap(9, 0);
    button(10, 0, false, knob_x(60), ROW_R);
    key(12, K_ESC);
    run_crew();
    EXPECT_RUN("DR-6");
    EXPECT_CREW_NUMBERS(0, 5, 128, 77, 47);
}

// DR-7 (the rigging's drag needs a spare count above 0): (5, 4, 1), need = crew_min = 10: +R (the
// register 54), knob 2 pressed and moved to the end in one step: spare 0, no drag loop, (5, 5, 0)
// kept. (5, 3, 1), crew_min 119: knob 2 dragged to the track's start: spare 1 drags, (5, 0, 4) with
// the fill 57 (the open's 14), kept. (5, 5, -1), crew_min 119: knob 2 to the end in the press's
// step: spare -1, no drag loop, the register the open's fill -15: (5, 4, 0) kept.
UTEST(assign, DR_7_rigging_drag_spare)
{
    CREW_START();
    crew_world(5, 4, 1, 10, 10);
    want_now();
    want_keep(5, 5, 0, 0, 0, 0, 4);
    key(1, K_D);
    snap(2, 0);
    button(3, 0, true, knob_x(54), ROW_R);
    move(3, knob_x(119), ROW_R);
    button(6, 0, false, knob_x(119), ROW_R);
    snap(8, 1);
    key(9, K_ESC);
    run_crew();
    EXPECT_RUN("DR-7 spare 0");
    ASSERT_TRUE(snaps[0].taken);
    ASSERT_TRUE(snaps[1].taken);
    bool ok = false;
    ref_crew(5, 5, 0, 54, 54, 0, 10, &ok);
    ASSERT_TRUE(ok);
    EXPECT_TRUE(region_equal("bar after +R", snaps[0].pic, 0xB4, 0x6B, 0x136, 0x70));
    EXPECT_TRUE(region_equal("bar after the press", snaps[1].pic, 0xB4, 0x6B, 0x136, 0x70));
    EXPECT_CREW_NUMBERS(1, 5, 5, 0, 0);

    CREW_START();
    crew_world(5, 3, 1, 10, 119);
    want_now();
    want_keep(5, 0, 4, 0, 0, 0, 5);
    snap(1, 0);
    button(2, 0, true, knob_x(0), ROW_R);
    move(5, 0xB4, ROW_R);
    snap(8, 1);
    button(9, 0, false, 0xB4, ROW_R);
    key(11, K_ESC);
    run_crew();
    EXPECT_RUN("DR-7 spare 1");
    EXPECT_CREW_NUMBERS(0, 5, 3, 1, 14);
    EXPECT_CREW_NUMBERS(1, 5, 0, 4, 57);

    CREW_START();
    crew_world(5, 5, -1, 10, 119);
    want_now();
    want_keep(5, 4, 0, 0, 0, 0, 5);
    button(1, 0, true, knob_x(0), ROW_R);
    move(1, knob_x(119), ROW_R);
    button(4, 0, false, knob_x(119), ROW_R);
    snap(6, 0);
    key(7, K_ESC);
    run_crew();
    EXPECT_RUN("DR-7 spare -1");
    EXPECT_CREW_NUMBERS(0, 5, 4, 0, -15);
}

// TZ-1 (a total of 0): (1, 0, -1), need = crew_min = 10: the open's fill 0; -W gives (0, 0, 0) and
// the fill 80h drawn, the rigging knob 0 the register: ESC discards.
UTEST(assign, TZ_1_total_0_button)
{
    CREW_START();
    crew_world(1, 0, -1, 10, 10);
    want_now();
    snap(1, 0);
    key(2, K_A);
    snap(3, 1);
    key(4, K_ESC);
    run_crew();
    EXPECT_RUN("TZ-1");
    EXPECT_CREW_IS(0, 1, 0, -1, 2, 0, 0, 0);
    EXPECT_CREW_IS(1, 0, 0, 0, 0, 0, 128, 0);
}

// TZ-2 (the gunners' drag at a total of 0): (1, 0, -1), knob 1 dragged right: (0, 0, 0), the fill
// 0; ESC discards.
UTEST(assign, TZ_2_total_0_gunners_drag)
{
    CREW_START();
    crew_world(1, 0, -1, 10, 10);
    want_now();
    button(1, 0, true, knob_x(2), ROW_G);
    move(4, knob_x(60), ROW_G);
    snap(7, 0);
    button(8, 0, false, knob_x(60), ROW_G);
    key(10, K_ESC);
    run_crew();
    EXPECT_RUN("TZ-2");
    EXPECT_CREW_NUMBERS(0, 0, 0, 0, 0);
}

// TZ-3 (the rigging's drag at a total of 0): (-1, 0, 1), crew_min 119, knob 2 dragged right:
// (-1, 1, 0), the fill 80h, the register 80h: ESC keeps (timers 60, 60, 60, maneuver 5).
UTEST(assign, TZ_3_total_0_rigging_drag)
{
    CREW_START();
    crew_world(-1, 0, 1, 10, 119);
    want_now();
    want_keep(-1, 1, 0, 60, 60, 60, 5);
    button(1, 0, true, knob_x(0), ROW_R);
    move(4, knob_x(60), ROW_R);
    snap(7, 0);
    button(8, 0, false, knob_x(60), ROW_R);
    key(10, K_ESC);
    run_crew();
    EXPECT_RUN("TZ-3");
    EXPECT_CREW_NUMBERS(0, -1, 1, 0, 128);
}

// ------------------------------------------------------------------ CL, LY: the close, the layer

// CL-1 (F-7): EXIT on the AC base: after it the op area (AAh, 4) 150 x 143 is ref's
// button_panel_redraw, the test button at (10, 150) is drawn (ref's gui_redraw_buttons of a twin),
// saving 0 and the erase stack empty.
UTEST(assign, CL_1_close)
{
    CREW_START();
    want_now();
    want_keep(6, 15, 9, 0, 0, 0, 4);
    key(1, K_X);
    run_crew();
    EXPECT_RUN("CL-1");
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
    EXPECT_EQ(N(0), N(tgt->n_erase));
    fill_spat(ref);
    drawbuf_select(ref);
    button_panel_redraw();
    GADGET *twin = test_button_make();
    gui_redraw_buttons(twin);
    gui_controls_free(twin);
    drawbuf_select(tgt);
    bool drawn = false;
    for (int y = 150; y < 150 + 0x0F && !drawn; y++) {
        for (int x = 10; x < 10 + 0x1E && !drawn; x++) {
            drawn = ref->bits[y * W + x] != spat(x, y);
        }
    }
    ASSERT_TRUE(drawn);
    EXPECT_TRUE(region_equal("op area", tgt->bits, 0xAA, 4, 0xAA + 149, 4 + 142));
    EXPECT_TRUE(region_equal("test button", tgt->bits, 8, 148, 10 + 0x1E + 2, 150 + 0x0F + 2));
}

// LY-2 (AD-18; C3:Q-1): a save-under record pushed first: at the snapshot the stack is empty and
// saving 0; after ESC the same (no layer).
UTEST(assign, LY_2_no_layer)
{
    CREW_START();
    RECT r = {0xC0, 0x40, 0xC7, 0x47};
    g_drawbuf_erase_enabled = 1;
    drawbuf_erase_save(&r);
    ASSERT_EQ(N(1), N(tgt->n_erase));
    want_now();
    want_keep(6, 15, 9, 0, 0, 0, 4);
    snap(1, 0);
    key(2, K_ESC);
    run_crew();
    EXPECT_RUN("LY-2");
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0), N(snaps[0].n_erase));
    EXPECT_EQ(N(0), N(snaps[0].erase_enabled));
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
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

// TRC-1 (REQ-1.0.1 NFR-2; GD:Q-15): SW, ESC: functions.tsv weapons_select_dialog one call, ranked
// before button_panel_redraw (SJ_TRACE_FN first); rand.tsv no draw row.
UTEST(assign, TRC_1_trace)
{
    CASE_START();
    want_now();
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/trc1", SCRATCH);
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_remove_tree(root) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    key(1, K_ESC);
    run();
    ASSERT_TRUE(trace_finish());
    EXPECT_RUN("TRC-1");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    long calls = 0;
    long r_dialog = 0;
    long r_panel = 0;
    EXPECT_TRUE(trace_row(text, "weapons_select_dialog", &calls, &r_dialog));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "button_panel_redraw", &calls, &r_panel));
    EXPECT_LT(N(r_dialog), N(r_panel));
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(strstr(text, "\tdraw\t") == NULL);
    host_free(text);
}

// [DR-1.0.1 #237] One crew session (-W at step 1 when press_a, ESC at step 2) traced into
// SCRATCH/<leaf>: its functions.tsv, or NULL when the session failed or rand.tsv holds a draw.
static char *trc2_session(const char *leaf, bool press_a)
{
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(dir, sizeof dir, "%s/trace", root);
    if (!host_remove_tree(root) || !host_make_dirs(dir)) {
        return NULL;
    }
    trace_enable(dir);
    trace_begin_run("SF3");
    if (press_a) {
        key(1, K_A);
    }
    key(2, K_ESC);
    run_crew();
    if (!trace_finish()) {
        return NULL;
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    size_t size = 0;
    char *rand_text = host_load_file(path, &size);
    if (rand_text == NULL || strstr(rand_text, "\tdraw\t") != NULL) {
        host_free(rand_text);
        return NULL;
    }
    host_free(rand_text);
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    return host_load_file(path, &size);
}

// TRC-2 (REQ-1.0.1 NFR-2; GD:Q-15; CP_237 D-1): the AC base, -W, ESC: crew_assign_dialog one
// call ranked before button_panel_redraw (SJ_TRACE_FN first), crew_assign_draw_counts one call
// ranked after it and ship_crew_update after that; ESC alone: no crew_assign_draw_counts row (the
// open draws its numbers in place); rand.tsv no draw row.
UTEST(assign, TRC_2_trace)
{
    CREW_START();
    want_now();
    want_keep(5, 15, 10, 0, 0, 0, 4);
    char *text = trc2_session("trc2a", true);
    ASSERT_TRUE(text != NULL);
    EXPECT_RUN("TRC-2 -W");
    long calls = 0;
    long r_dialog = 0;
    long r_panel = 0;
    long r_counts = 0;
    long r_update = 0;
    EXPECT_TRUE(trace_row(text, "crew_assign_dialog", &calls, &r_dialog));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "button_panel_redraw", &calls, &r_panel));
    EXPECT_TRUE(trace_row(text, "crew_assign_draw_counts", &calls, &r_counts));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "ship_crew_update", &calls, &r_update));
    EXPECT_LT(N(r_dialog), N(r_panel));
    EXPECT_LT(N(r_panel), N(r_counts));
    EXPECT_LT(N(r_counts), N(r_update));
    host_free(text);

    CREW_START();
    want_now();
    want_keep(6, 15, 9, 0, 0, 0, 4);
    text = trc2_session("trc2b", false);
    ASSERT_TRUE(text != NULL);
    EXPECT_RUN("TRC-2 ESC");
    EXPECT_TRUE(trace_row(text, "crew_assign_dialog", &calls, &r_dialog));
    EXPECT_FALSE(trace_row(text, "crew_assign_draw_counts", &calls, &r_counts));
    host_free(text);
}

#endif

#else

// ------------------------------------------------- suite assign_exit: one process for each case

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

// No installation: the engine, the screen, SW; each fatal comes before button_panel_redraw.
static void x_begin(void)
{
    if (!engine_start(NULL) || !screen_ready()) {
        exit(98);
    }
}

// X-1 (AD-17 (a); CP_236 F-7): save_op_buffer NULL: FATAL_PORT before the layer's save.
UTEST(assign_exit, X_1_no_op_buffer)
{
    (void)utest_result;
    x_begin();
    g_sf3.save_op_buffer = NULL;
    mark("X-1");
    weapons_select_dialog();
    fatal_returned();
}

// X-2 (AD-17 (a)): the first row's block not allocated: FATAL_PORT before its sprintf.
UTEST(assign_exit, X_2_first_block)
{
    (void)utest_result;
    x_begin();
    mem_test_fail_alloc(1);
    mark("X-2");
    weapons_select_dialog();
    fatal_returned();
}

// X-3 (AD-17 (a)): SW's fourth block, the small-arms row's, not allocated.
UTEST(assign_exit, X_3_small_arms_block)
{
    (void)utest_result;
    x_begin();
    mem_test_fail_alloc(4);
    mark("X-3");
    weapons_select_dialog();
    fatal_returned();
}

// X-4 (AD-17 (c)): row 0's slot (1) in mode 5, past the 5-byte copy of "HCRW".
UTEST(assign_exit, X_4_mode_5)
{
    (void)utest_result;
    x_begin();
    g_world.game.ship.slots[1].mode = 5;
    mark("X-4");
    weapons_select_dialog();
    fatal_returned();
}

// X-5 (AD-17 (c)): row 0's name of 31 characters without a NUL: a row of 35 characters.
UTEST(assign_exit, X_5_name_31)
{
    (void)utest_result;
    x_begin();
    memset(g_world.game.weapons[1].name, 'N', sizeof g_world.game.weapons[1].name);
    mark("X-5");
    weapons_select_dialog();
    fatal_returned();
}

// [DR-1.0.1 #237] X-6 (AD-17 (a); CP_237 F-9): a scratch installation of a synthetic OPSF.MSH
// (150 x 143, unpacked) and an empty SETCREW.BTN, which btn_load gives as one bare control: the
// AC base crew; FATAL_PORT before its colour's write.
UTEST(assign_exit, X_6_setcrew_bare)
{
    (void)utest_result;
    x_begin();
    char root[PATH_LEN];
    char path[PATH_LEN];
    snprintf(root, sizeof root, "%s/x6", SCRATCH);
    if (!host_remove_tree(root) || !host_make_dirs(root)) {
        exit(98);
    }
    static uint8_t opsf[9 + 150 * 143];
    memset(opsf, 0, sizeof opsf);
    opsf[4] = 150;
    opsf[6] = 143;
    for (int i = 0; i < 150 * 143; i++) {
        opsf[9 + i] = (uint8_t)(0x40 + i % 64);
    }
    snprintf(path, sizeof path, "%s/OPSF.MSH", root);
    if (!host_save_file(path, opsf, sizeof opsf)) {
        exit(98);
    }
    snprintf(path, sizeof path, "%s/SETCREW.BTN", root);
    if (!host_save_file(path, opsf, 0) || !content_set_installation(root)) {
        exit(98);
    }
    crew_world(6, 15, 9, 10, 20);
    mark("X-6");
    crew_assign_dialog();
    fatal_returned();
}

// [DR-1.0.1 #237] X-7 (AD-17 (a); CP_237 F-9): on SJPORT_GAME_DIR ("SKIPPED:" and 0 without it):
// the AC base crew, no panel button, ESC pushed before the call: the open's fill 39 keeps, then
// FATAL_PORT at the close before the panel button's read.
UTEST(assign_exit, X_7_no_panel_at_close)
{
    (void)utest_result;
    const char *dir = getenv("SJPORT_GAME_DIR");
    if (dir == NULL || dir[0] == '\0') {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!engine_start(NULL) || !content_set_installation(dir)) {
        exit(98);
    }
    lib_init(3);
    shutdown_init();
    if (!screen_ready()) {
        exit(98);
    }
    crew_world(6, 15, 9, 10, 20);
    g_panel_last_button = NULL;
    HostInput make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
    if (!host_push_input(&make) || !host_push_input(&brk)) {
        exit(98);
    }
    mark("X-7");
    crew_assign_dialog();
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_assign: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
