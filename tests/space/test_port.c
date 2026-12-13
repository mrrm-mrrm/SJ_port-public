// [DR-1.0.1 #267] space.port (TA-1.0.1.9 §4.1, §4.3, §4.11, §8, AD-4, AD-5, AD-10, AD-12; GD-1.0.1
// RL-1, RL-4, RL-8, RL-22, §13; coding plan CP_267 §4): game/space's port, port_screen,
// building_screen, building_action, the rule functions port_ledger_update and week_mission_pick,
// mission_port_check, pal_cycle_load and pal_cycle_step (SJ_decomp src/sf3/OVL06.c, CODE_196B.c and
// SF3's disassembly; docs/game/sf3-ports.md; CP_267 F-1 to F-15's readings written in as literals;
// the sandbox's PRT, BTN, MPL and CYL bytes read by the test through the engine's readers).
//
// The plain cases (LU, WM, PCS, MC, BA) need no file: every module's image, a 320 x 200 target
// current ([maintenance #389] no hook), g_rand seeded,
// the wages result 0; a reference stream is a second BorlandRand from the same seed. LU and WM run
// on a World, a scene state and a stream of their own, the globals filled with 5Ah. The sandbox
// cases (PC, MC-11, BS, PS) make SJPORT_GAME_DIR the installation and skip without it; they run
// lib_init(3)'s engine in virtual time with the identity font, a 320 x 200 target with SF3's draw
// buffer (10 records) current, sysmenu_load's panel, the two save buffers, a pattern palette in the
// DAC, docking 1, story stage 1, and a fresh current game SCRATCH/<case> holding PORT10.ROL and
// PORT30.ROL written by rol_file_write (no debt, the World's dates: no update; base 11, 22, 33, 44,
// 55, counters 1-5, bonus 0). Input is timed from the call's first observation (at_key, at_call,
// clicks at a control's centre read from its BTN by btn_load); the log holds the stub names,
// "box: <text>" for each EV_MESSAGE_BOX and "line: <text>" for each EV_TEXT_LINE.
//
// Built a second time with SPACE_PORT_EXITS as test_space_port_exits, whose port_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it; a sandbox case
// without SJPORT_GAME_DIR prints "SKIPPED: SJPORT_GAME_DIR is not set" and exits 0. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #268] taxes_pay, taxes_assess and crew_wages_pay are ported (TA-1.0.1.9 §4.1, §4.3,
// §8, AD-5, AD-9, AD-14; GD-1.0.1 RL-1, RL-5, PD-68, PD-84, AC-30, AC-32; coding plan CP_268 §4,
// F-1 to F-13 written in as literals): the sandbox's current game also holds DEFAULT.CRG of one
// record, the captain has 1000 gold and no sailors (the wages pay nothing and leave), and the
// wages' stub result is gone. TP (taxes_pay), TA (taxes_assess: its TAXES box against a reference
// drawn by the same engine calls) and CW (crew_wages_pay; space_sailor_room through GD:PD-68's
// cap) are sandbox cases; boxes are answered by timed keys (digits, Enter to end the edit, Enter
// for OK), and a subscriber can act at a box's event ([maintenance #389] no hook record). The PS
// rows answer the real boxes; X-9 times its keys; X-11 is the TAXES box's bare MANIFEST.
//
// [DR-1.0.1 #270] bank_action, temple_action and hall_action are ported (TA-1.0.1.9 §4.4, §10;
// coding plan CP_270 §4): BA-1 and BA-2 become sandbox cases that answer the town's real boxes and
// crew picker, and BS-3, BS-4 and PS-10 answer them too; each value of TA:§4.1's esc_result is
// proved by its effect.
//
// [DR-1.0.1 #273] store_action, shop_buy and shop_buy_items are ported (TA-1.0.1.9 §4.5, §10;
// coding plan CP_273 §4): BA-1's store is SELL (action 2), its picker answered by Enter, so
// shop_sell's stub is logged; BS-10 goes on through the picker into BUY on the current game's copy
// of the installation's STR1.INV and leaves it by EXIT.
// [DR-1.0.1 #275] shop_sell is ported (TA-1.0.1.9 §4.5, §10; coding plan CP_275 §4): BA-1's SELL
// opens its panel on the current game's copy of STR1.INV and leaves it by ESC.
// [DR-1.0.1 #276] drydock_action is ported (TA-1.0.1.9 §4.6, §10; coding plan CP_276 §4): BA-1's
// (3, 1) at hull = hull_max shows "SHIP IS NOT DAMAGED." where the stub was, answered by an Enter
// at step 1, the later keys one step later.
// [DR-1.0.1 #281] tavern_action and crew_sailors_change are ported (TA-1.0.1.9 §4.9, §10; coding
// plan CP_281 §4 "space.port"): the hook logs the stubs' names alone, the getters
// space_test_unported_esc_result and space_test_unported_sailors_count gone; BA-1's and BS-2's
// tavern (action 1, the ledger's rumors 0) show "YOU HEAR NOTHING OF INTEREST." after one draw; the
// CW cases' DEFAULT.CRW holds the case's living sailors, and a short pay's call rewrites it: the
// leaves box alone, the file's word and sailor_count the new count, the stream ref_sailors's for a
// join. X-12 is CW-11's call without DEFAULT.CRW.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook function goes with its action and its stub's name; the
// log stays with its other writers. The paragraphs above that name the hook or a stub describe the
// file before #389.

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

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

enum { W = 320, H = 200, SEED = 0x2468ACE1, NO_COLOR = -1, SAVE_SF = 24000, SAVE_OP = 22000 };

// The World's date in every case, and the fixture ledgers' base and counters.
enum { YEAR = 5, DAY = 100 };
static const uint8_t base5[5] = {11, 22, 33, 44, 55};

// Set-1 make codes of the keys the cases press. [DR-1.0.1 #268] A, C, X and the minus (CP_268 §4).
enum {
    SC_ESC = 0x01,
    SC_ENTER = 0x1C,
    SC_Z = 0x2C,
    SC_F1 = 0x3B,
    SC_A = 0x1E,
    SC_C = 0x2E,
    SC_X = 0x2D,
    SC_MINUS = 0x0C
};

// 100 ms between timed actions: several frames, so each event is read in a frame of its own
// ([DR-1.0.1 #268] the exits build times X-9's keys only).
static const uint64_t STEP = 100000000u;

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 128, LOG_NAME = 160 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

static void log_push(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

// [DR-1.0.1 #268] [DR-1.0.1 #281] log_esc and log_sc, each stub's esc_result and sailors' count
// at its call, go with the getters (CP_281 §4).

// [DR-1.0.1 #268] What the subscriber does at a box's event: the case's function, called after
// the entry is logged (CP_268 §4).
static const char *box_at;
static void (*box_fn)(void);

// [DR-1.0.1 #288] The boxes not centred: every box the port shows is moved by (0, 0), which puts
// its OK button at (144, 100), the bounds its open's reset leaves at the event (gui_box_open);
// sandbox_end expects none (the audit's CONST-6a50d766, CONST-409fb931).
#ifndef SPACE_PORT_EXITS
enum { BOX_OK_X = 144, BOX_OK_Y = 100 };
static int box_off;
#endif

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->text == NULL) {
        return;
    }
    char line[LOG_NAME];
    if (ev->kind == EV_MESSAGE_BOX) {
#ifndef SPACE_PORT_EXITS
        if (g_gui_bounds_x1 != BOX_OK_X || g_gui_bounds_y1 != BOX_OK_Y) {
            box_off++;
        }
#endif
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_push(line);
        if (box_fn != NULL && box_at != NULL && is(line, box_at)) { // [DR-1.0.1 #268]
            box_fn();
        }
    } else if (ev->kind == EV_TEXT_LINE) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_push(line);
    }
}

#ifndef SPACE_PORT_EXITS
static void log_dump(void)
{
    fprintf(stderr, "the log (%zu entries):\n", log_n);
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "  %zu %s\n", i, log_names[i]); // [DR-1.0.1 #281]
    }
}

// The log equal to want's n entries; the log on stderr if not.
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = is(log_names[i], want[i]);
    }
    if (!ok) {
        fprintf(stderr, "want %zu entries:\n", n);
        for (size_t i = 0; i < n; i++) {
            fprintf(stderr, "  %zu %s\n", i, want[i]);
        }
        log_dump();
    }
    return ok;
}

#define LOG_IS(want) log_is((want), COUNT(want))

// [DR-1.0.1 #268] log_count goes: no case counts a stub's calls (CP_268 §4).

// [DR-1.0.1 #270] esc_at goes: the town's esc_result values are proved by their effects (CP_270
// §4).
#endif

// ------------------------------------------------------------------------------ timed input

typedef struct Act {
    uint64_t at;
    void (*fn)(void);
    HostInput in;
    bool push;
    bool done;
} Act;

static Act acts[64];
static int acts_n;
static bool opened;
static uint64_t open_at;
#ifndef SPACE_PORT_EXITS
static uint64_t now_ns; // the last observation's time (the exits build reads none)
#endif
static DRAWBUF *tgt;

// PS-12's briefing: an Enter at every step while pressing; once the story's stage has moved, the
// pressing stops and an ESC is pushed (the port's leave).
static bool pressing;
static uint64_t next_press;

static void push_key(uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    (void)host_push_input(&make);
    (void)host_push_input(&brk);
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
#ifndef SPACE_PORT_EXITS
    now_ns = now;
#endif
    if (!opened) {
        opened = true;
        open_at = now;
    }
    if (pressing) {
        if (g_world.dgroup.story_stage != 0) {
            pressing = false;
            push_key(SC_ESC);
        } else if (now >= next_press) {
            push_key(SC_ENTER);
            next_press = now + 100000000u;
        }
    }
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || now < open_at + a->at) {
            continue;
        }
        if (a->push) {
            a->done = host_push_input(&a->in);
        } else {
            a->fn();
            a->done = true;
        }
    }
}

// [DR-1.0.1 #268] Both builds: X-9 times its keys (CP_268 §4).
static Act *act_new(uint64_t at)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Act *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = at;
    return a;
}

static void at_input(uint64_t at, HostInput in)
{
    Act *a = act_new(at);
    a->push = true;
    a->in = in;
}

// A key's make and break at the step.
static void at_key(int step, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    at_input((uint64_t)step * STEP, make);
    at_input((uint64_t)step * STEP, brk);
}

#ifndef SPACE_PORT_EXITS
// [DR-1.0.1 #268] Set-1 make codes of the digits and the minus (test_shipmenu.c's).
static uint8_t digit_scan(char c)
{
    if (c == '-') {
        return SC_MINUS;
    }
    return c == '0' ? 0x0B : (uint8_t)(0x02 + (c - '1'));
}

// [DR-1.0.1 #268] s typed from step, one character a step, then Enter (the edit's end) and Enter
// (OK): the step after them (test_shipmenu.c's).
static int typed(int step, const char *s)
{
    for (const char *p = s; *p != '\0'; p++) {
        at_key(step++, digit_scan(*p));
    }
    at_key(step++, SC_ENTER);
    at_key(step++, SC_ENTER);
    return step;
}

// A call at the time (ns after the open).
static void at_call_ns(uint64_t at, void (*fn)(void))
{
    Act *a = act_new(at);
    a->fn = fn;
}

static void at_call(int step, void (*fn)(void)) { at_call_ns((uint64_t)step * STEP, fn); }

static void at_mouse(uint64_t at, uint8_t button, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, button, x, y, 0};
    at_input(at, in);
}

// The centre of control id in name.BTN (read by btn_load, freed).
static bool btn_centre(const char *name, int16_t id, int16_t *x, int16_t *y)
{
    GADGET *chain = btn_load(name);
    bool found = false;
    for (GADGET *g = chain; g != NULL; g = g->next) {
        if (g->id == id) {
            *x = (int16_t)(g->x + g->w / 2);
            *y = (int16_t)(g->y + g->h / 2);
            found = true;
        }
    }
    gui_controls_free(chain);
    return found;
}

// A left press and release at the step over control id of name.BTN.
static bool at_click(int step, const char *name, int16_t id)
{
    int16_t x = -1;
    int16_t y = -1;
    if (!btn_centre(name, id, &x, &y)) {
        return false;
    }
    at_mouse((uint64_t)step * STEP, 0, true, x, y);
    at_mouse((uint64_t)step * STEP + STEP / 2, 0, false, x, y);
    return true;
}
#endif

// ------------------------------------------------------------------------------ the starts

static FONT *f_one;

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

// Every module at its program image, in virtual time at 0 on the fixed clock with the observer,
// the log empty, the schedule empty, g_rand seeded ([DR-1.0.1 #268] no wages
// result: CP_268 D-5; no subscriber action). [maintenance #389]
static bool start(void)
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
    tick_set_pause_box(gui_pause_box);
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
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    acts_n = 0;
    opened = false;
    pressing = false;
    next_press = 0;
    box_at = NULL; // [DR-1.0.1 #268]
    box_fn = NULL;
    events_subscribe(on_event, NULL);
    g_rand.seed = SEED;
    g_world.dgroup.year = YEAR;
    g_world.dgroup.day = DAY;
    return true;
}

// The plain start: a 320 x 200 target current without an erase buffer, the identity font.
static void plain_begin(void)
{
    if (!start()) {
        exit(98);
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    fonts_identity();
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// The sandbox's pattern.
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

static uint8_t save_sf[SAVE_SF], save_op[SAVE_OP];
static uint8_t pal_pattern[768];
static char cur_dir[1024];
#ifndef SPACE_PORT_EXITS
static size_t live_before; // the blocks before the run (the exits build reads none)
#endif

// The fixture ledger: no debt, the World's dates, base 11-55, counters 1-5, bonus 0.
static ROL fixture_rol(void)
{
    ROL rol;
    memset(&rol, 0, sizeof rol);
    memcpy(rol.base, base5, sizeof rol.base);
    rol.cargo_jobs = 1;
    rol.rumors = 2;
    rol.sailors = 3;
    rol.officers = 4;
    rol.jobs = 5;
    rol.week_year = rol.month_year = YEAR;
    rol.week_day = rol.month_day = DAY;
    return rol;
}

// [DR-1.0.1 #268] The sandbox hold's one record (CP_268 §4): 4000 of id 1 at price 100, a value of
// 100 (ship_assets_value then gives its floor, 1000).
static CARGO hold_record(void)
{
    CARGO c;
    memset(&c, 0, sizeof c);
    c.id = 1;
    c.amount = 4000;
    c.price = 100;
    return c;
}

// The sandbox start (CP_267 §4): lib_init(3)'s engine, the identity font, the target, the panel,
// the two buffers, the pattern palette in the DAC, docking 1, stage 1, and SCRATCH/<leaf> fresh as
// the current game with PORT10.ROL and PORT30.ROL. panel false leaves the panel out (the exits).
// [DR-1.0.1 #268] Also DEFAULT.CRG of hold_record, the captain's gold 1000 and no sailors (CP_268
// §4).
static bool sandbox_begin_panel(const char *leaf, bool panel)
{
    if (!start() || !content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    fonts_identity();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    fill_spat(tgt);
    if (panel) {
        sysmenu_load();
        if (g_panel_last_button == NULL) {
            return false;
        }
    }
    memset(save_sf, 0xEE, sizeof save_sf);
    memset(save_op, 0xEE, sizeof save_op);
    g_save_buffer = save_sf;
    g_sf3.save_op_buffer = save_op;
    for (int i = 0; i < 768; i++) {
        pal_pattern[i] = (uint8_t)((i * 37 + 11) & 0x3F);
    }
    memcpy(g_palette, pal_pattern, sizeof g_palette);
    video_set_palette(g_palette);
    g_world.dgroup.docking = 1;
    g_world.dgroup.story_stage = 1;
    snprintf(cur_dir, sizeof cur_dir, "%s/%s", SJPORT_TEST_SCRATCH, leaf);
    if (!host_remove_tree(cur_dir) || !host_make_dirs(cur_dir)) {
        return false;
    }
    FilesPlaces places = {NULL, cur_dir};
    files_set_places(&places);
    ROL rol = fixture_rol();
    rol_file_write(&rol, "port10.rol");
    rol_file_write(&rol, "port30.rol");
    CARGO hold = hold_record(); // [DR-1.0.1 #268]
    cargo_file_save(&hold, "default.crg", 1);
    g_party.crew[0].gold = 1000;
    g_party.sailor_count = 0;
    g_rand.seed = SEED;
    log_n = 0;
    opened = false; // the schedule starts at the call's first observation
#ifndef SPACE_PORT_EXITS
    live_before = mem_test_live();
#endif
    return true;
}

#ifndef SPACE_PORT_EXITS
static bool sandbox_begin(const char *leaf) { return sandbox_begin_panel(leaf, true); }
#endif

#ifndef SPACE_PORT_EXITS

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// ------------------------------------------------------------------------------ the checks

static int chain_len(const GADGET *g)
{
    int n = 0;
    for (; g != NULL; g = g->next) {
        n++;
    }
    return n;
}

// The number of controls in name.BTN.
static int btn_count(const char *name)
{
    GADGET *chain = btn_load(name);
    int n = chain_len(chain);
    gui_controls_free(chain);
    return n;
}

// The dispatcher left reset on the screen's chain as it now is: a second reset changes none of its
// state.
static bool reset_kept(void)
{
    int16_t b[4] = {g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2, g_gui_bounds_y2};
    GADGET *active = g_gui_active;
    uint16_t state = g_gui_state;
    int16_t def = g_gui_default_id;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    bool ok = b[0] == g_gui_bounds_x1 && b[1] == g_gui_bounds_y1 && b[2] == g_gui_bounds_x2 &&
              b[3] == g_gui_bounds_y2 && active == NULL && state == 0 && def == -1;
    if (!ok) {
        fprintf(stderr, "dispatcher: bounds (%d, %d, %d, %d) active %p state %u default %d\n", b[0],
                b[1], b[2], b[3], (void *)active, (unsigned)state, def);
    }
    return ok;
}

// The palette name.MPL gives over the pattern palette (mpl_load on a copy; g_palette kept).
static void mpl_expect(const char *name, uint8_t *out)
{
    uint8_t keep[768];
    memcpy(keep, g_palette, sizeof keep);
    memcpy(g_palette, pal_pattern, sizeof keep);
    mpl_load(name);
    memcpy(out, g_palette, 768);
    memcpy(g_palette, keep, sizeof keep);
}

// Entries [lo..hi] of got equal want's rotated up by some n in 1..len-1 (got[lo + (i + n) % len] ==
// want[lo + i]); the n, or 0 when none.
static int rotated_by(const uint8_t *got, const uint8_t *want, int lo, int hi)
{
    int len = hi - lo + 1;
    for (int n = 1; n < len; n++) {
        bool ok = true;
        for (int i = 0; ok && i < len; i++) {
            ok = memcmp(got + (lo + (i + n) % len) * 3, want + (lo + i) * 3, 3) == 0;
        }
        if (ok) {
            return n;
        }
    }
    return 0;
}

// Entries outside [lo..hi] equal.
static bool outside_equal(const uint8_t *got, const uint8_t *want, int lo, int hi)
{
    for (int e = 0; e < 256; e++) {
        if ((e < lo || e > hi) && memcmp(got + e * 3, want + e * 3, 3) != 0) {
            fprintf(stderr, "entry %d differs\n", e);
            return false;
        }
    }
    return true;
}

// Entries [lo..hi] not all one colour (the rotation is visible).
static bool range_varied(const uint8_t *pal, int lo, int hi)
{
    for (int e = lo + 1; e <= hi; e++) {
        if (memcmp(pal + e * 3, pal + lo * 3, 3) != 0) {
            return true;
        }
    }
    return false;
}

// What a timed call saw: the chain after the panel, its first id and length, the palette and the
// DAC, the target's erase records, the picture, the dispatcher reset; [DR-1.0.1 #288] and the
// dispatcher's bounds those of the screen's chain as it stands (gui_list_bounds).
typedef struct Snap {
    bool taken;
    GADGET *next;
    int16_t id;
    int len;
    uint8_t pal[768], dac[768];
    int16_t n_erase;
    bool reset;
    bool bounds;
    uint8_t pic[W * H];
} Snap;
static Snap snaps[3];
static int snap_n;

static void snap(void)
{
    if (snap_n >= (int)COUNT(snaps)) {
        return;
    }
    Snap *s = &snaps[snap_n++];
    s->taken = true;
    s->next = g_panel_last_button != NULL ? g_panel_last_button->next : NULL;
    s->id = s->next != NULL ? s->next->id : -1;
    s->len = chain_len(s->next);
    memcpy(s->pal, g_palette, sizeof s->pal);
    memcpy(s->dac, host_dac(), sizeof s->dac);
    s->n_erase = tgt->n_erase;
    s->reset = g_gui_default_id == -1 && g_gui_active == NULL && g_gui_state == 0;
    // [DR-1.0.1 #288] The bounds against the chain's, then put back.
    int16_t b[4] = {g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2, g_gui_bounds_y2};
    gui_list_bounds(g_screen_buttons);
    s->bounds = b[0] == g_gui_bounds_x1 && b[1] == g_gui_bounds_y1 && b[2] == g_gui_bounds_x2 &&
                b[3] == g_gui_bounds_y2;
    g_gui_bounds_x1 = b[0];
    g_gui_bounds_y1 = b[1];
    g_gui_bounds_x2 = b[2];
    g_gui_bounds_y2 = b[3];
    memcpy(s->pic, tgt->bits, sizeof s->pic);
}

// What every sandbox case ends with: draws drawn from the stream as the case says.
static void sandbox_end(int *utest_result, int draws)
{
    BorlandRand r = {SEED};
    for (int i = 0; i < draws; i++) {
        (void)brand_rand(&r);
    }
    EXPECT_EQ(N(r.seed), N(g_rand.seed));
    EXPECT_EQ(N(0), N(box_off)); // [DR-1.0.1 #288]
    box_off = 0;
}

#define SANDBOX_END(draws) sandbox_end(utest_result, (draws))

// The current game's file name (in cur_dir) equal to the ledger's codec of want.
static bool rol_file_is(const char *name, const ROL *want)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", cur_dir, name);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    if (got == NULL) {
        fprintf(stderr, "%s: no file\n", path);
        return false;
    }
    uint8_t rec[ROL_SIZE];
    world_rol_write(want, rec);
    bool ok = n == ROL_SIZE && memcmp(got, rec, ROL_SIZE) == 0;
    if (!ok) {
        fprintf(stderr, "%s: %zu bytes", path, n);
        for (size_t i = 0; i < n && i < ROL_SIZE; i++) {
            fprintf(stderr, "%s%02X/%02X", i % 8 == 0 ? "\n  " : " ", got[i], rec[i]);
        }
        fprintf(stderr, "\n");
    }
    host_free(got);
    return ok;
}

static bool file_absent(const char *name)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", cur_dir, name);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    host_free(got);
    return got == NULL;
}

// The reference stream's first index for SEED (WM's formula).
static int16_t ref_index(uint32_t seed)
{
    BorlandRand r = {seed};
    return (int16_t)((int32_t)brand_rand(&r) * 36 / 0x8000);
}

// ------------------------------------------------------------------- LU: port_ledger_update

static World lw;
static Sf3SceneState ls;
static BorlandRand lr;
static World g_world_before;
static Sf3SceneState g_sf3_before;

// LU's and WM's start: the plain start, the globals 5Ah (and kept as copies), a local World of
// year 5 and day 100 with no mission marked, a local ledger of the fixture's values and week
// updated 1, a local stream at SEED.
static void lu_begin(void)
{
    plain_begin();
    memset(&g_world, 0x5A, sizeof g_world);
    memset(&g_sf3, 0x5A, sizeof g_sf3);
    g_rand.seed = 0x5A5A5A5Au;
    memcpy(&g_world_before, &g_world, sizeof g_world_before);
    memcpy(&g_sf3_before, &g_sf3, sizeof g_sf3_before);
    memset(&lw, 0, sizeof lw);
    memset(&ls, 0, sizeof ls);
    lw.dgroup.year = YEAR;
    lw.dgroup.day = DAY;
    lw.dgroup.week_updated = 1;
    ls.port_ledger = fixture_rol();
    lr.seed = SEED;
}

// The globals as lu_begin left them (LU-13), and the start's image back for the next case.
static void lu_end(int *utest_result)
{
    EXPECT_EQ(0, memcmp(&g_world_before, &g_world, sizeof g_world));
    EXPECT_EQ(0, memcmp(&g_sf3_before, &g_sf3, sizeof g_sf3));
    EXPECT_EQ(N(0x5A5A5A5Au), N(g_rand.seed));
    EXPECT_EQ(N(0), N(log_n));
    world_reset();
    space_reset();
}

#define LU_END() lu_end(utest_result)

// The draws taken from lr since SEED (up to 64), -1 when none matches.
static int draws_taken(void)
{
    BorlandRand r = {SEED};
    for (int i = 0; i <= 64; i++) {
        if (r.seed == lr.seed) {
            return i;
        }
        (void)brand_rand(&r);
    }
    return -1;
}

// The weekly update as the fixture gives it: dates today, the counters base, bonus the first index.
static bool week_updated(void)
{
    const ROL *l = &ls.port_ledger;
    return l->week_year == YEAR && l->week_day == DAY && l->cargo_jobs == 11 && l->rumors == 22 &&
           l->sailors == 33 && l->officers == 44 && l->jobs == 55 && lw.dgroup.week_updated == 1 &&
           l->sailor_dice.bonus == (uint8_t)ref_index(SEED) && draws_taken() == 1;
}

// The ledger's week kept: the dates, the counters, the bonus; week_updated 0; no draw.
static bool week_kept(int16_t wy, int16_t wd)
{
    const ROL *l = &ls.port_ledger;
    return l->week_year == wy && l->week_day == wd && l->cargo_jobs == 1 && l->rumors == 2 &&
           l->sailors == 3 && l->officers == 4 && l->jobs == 5 && lw.dgroup.week_updated == 0 &&
           l->sailor_dice.bonus == 0 && draws_taken() == 0;
}

// One run with the week's date (wy, wd), the month's the World's.
static void lu_week(int16_t wy, int16_t wd)
{
    ls.port_ledger.week_year = wy;
    ls.port_ledger.week_day = wd;
    port_ledger_update(&lw, &ls, 30, &lr);
}

// LU-1, LU-2: week difference 6 and 7 in the same year.
UTEST(port, LU_1_2_week_6_7)
{
    lu_begin();
    lu_week(YEAR, DAY - 6);
    EXPECT_TRUE(week_kept(YEAR, DAY - 6));
    EXPECT_EQ(N(0), N(ls.port_ledger.loan));
    LU_END();
    lu_begin();
    lu_week(YEAR, DAY - 7);
    EXPECT_TRUE(week_updated());
    EXPECT_EQ(N(0), N(ls.port_ledger.loan));
    LU_END();
}

// LU-3, LU-4: difference 0 (none) and -1 (a date ahead: the update).
UTEST(port, LU_3_4_week_0_minus_1)
{
    lu_begin();
    lu_week(YEAR, DAY);
    EXPECT_TRUE(week_kept(YEAR, DAY));
    LU_END();
    lu_begin();
    lu_week(YEAR, DAY + 1);
    EXPECT_TRUE(week_updated());
    LU_END();
}

// LU-5: the year's 365: (Y-1, D+361) is 4 days, none; (Y-1, D+358) is 7, the update.
UTEST(port, LU_5_year)
{
    lu_begin();
    lu_week(YEAR - 1, DAY + 361);
    EXPECT_TRUE(week_kept(YEAR - 1, DAY + 361));
    LU_END();
    lu_begin();
    lu_week(YEAR - 1, DAY + 358);
    EXPECT_TRUE(week_updated());
    LU_END();
}

// LU-6: (Y-179, D-204) for both dates: 179 x 365 + 204 = 65,539 wraps to 3 in 16 bits, so neither
// updates (a 32-bit sum would update both).
UTEST(port, LU_6_wrap)
{
    lu_begin();
    ls.port_ledger.month_year = YEAR - 179;
    ls.port_ledger.month_day = DAY - 204;
    ls.port_ledger.loan = 500;
    ls.port_ledger.loan_months = 4;
    lu_week(YEAR - 179, DAY - 204);
    EXPECT_TRUE(week_kept(YEAR - 179, DAY - 204));
    EXPECT_EQ(N(YEAR - 179), N(ls.port_ledger.month_year));
    EXPECT_EQ(N(DAY - 204), N(ls.port_ledger.month_day));
    EXPECT_EQ(N(500), N(ls.port_ledger.loan));
    EXPECT_EQ(N(4), N(ls.port_ledger.loan_months));
    LU_END();
}

// One run with the month's date DAY - diff, the loan and loan_months given, the week today.
static void lu_month(int16_t diff, int32_t loan, uint8_t months)
{
    ls.port_ledger.month_day = (int16_t)(DAY - diff);
    ls.port_ledger.loan = loan;
    ls.port_ledger.loan_months = months;
    port_ledger_update(&lw, &ls, 30, &lr);
}

// LU-7-LU-9 (boundaries 29/30 and -1/0): month difference 29 and 0 (none), 30 and -1 (the dates,
// loan_months 4 -> 5, the loan + 10% of 1000). Each row's month date is (year, DAY - back), its
// difference (YEAR - year) x 365 + back: -1 both as (Y, D+1) and as (Y+1, D-364), -365 + 364,
// whose update writes the year back.
UTEST(port, LU_7_9_month)
{
    static const struct {
        int16_t year, back, diff;
        bool update;
    } rows[] = {{YEAR, 29, 29, false},
                {YEAR, 0, 0, false},
                {YEAR, 30, 30, true},
                {YEAR, -1, -1, true},
                {YEAR + 1, 364, -1, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        lu_begin();
        ls.port_ledger.month_year = rows[i].year;
        ASSERT_EQ(N(rows[i].diff), N((YEAR - rows[i].year) * 365 + rows[i].back));
        lu_month(rows[i].back, 1000, 4);
        if (rows[i].update) {
            EXPECT_EQ(N(YEAR), N(ls.port_ledger.month_year));
            EXPECT_EQ(N(DAY), N(ls.port_ledger.month_day));
            EXPECT_EQ(N(1100), N(ls.port_ledger.loan));
            EXPECT_EQ(N(5), N(ls.port_ledger.loan_months));
        } else {
            EXPECT_EQ(N(rows[i].year), N(ls.port_ledger.month_year));
            EXPECT_EQ(N(DAY - rows[i].back), N(ls.port_ledger.month_day));
            EXPECT_EQ(N(1000), N(ls.port_ledger.loan));
            EXPECT_EQ(N(4), N(ls.port_ledger.loan_months));
        }
        EXPECT_EQ(N(0), N(draws_taken())); // the month draws nothing; the week is today's
        LU_END();
    }
}

// LU-10: the interest on month 30: at least 10 (the ten-gold loan, GD §13), 32-bit and signed.
UTEST(port, LU_10_interest)
{
    static const struct {
        int32_t loan, want;
    } rows[] = {{0, 10},
                {99, 109},
                {100, 110},
                {101, 111},
                {12345, 13579},
                {-500, -490},
                {429496729, 429496739},
                {0x7FFFFFFF, -2147483639}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        lu_begin();
        lu_month(30, rows[i].loan, 0);
        EXPECT_EQ(N(rows[i].want), N(ls.port_ledger.loan));
        EXPECT_EQ(N(1), N(ls.port_ledger.loan_months));
        LU_END();
    }
}

// LU-11: loan_months FFh wraps to 0. LU-12: both updates from equal states, port 10 and port 70:
// equal results (port is not read).
UTEST(port, LU_11_12_months_port)
{
    lu_begin();
    lu_month(30, 0, 0xFF);
    EXPECT_EQ(N(0), N(ls.port_ledger.loan_months));
    LU_END();

    lu_begin();
    ls.port_ledger.week_day = DAY - 7;
    ls.port_ledger.month_day = DAY - 30;
    ls.port_ledger.loan = 777;
    World w2 = lw;
    Sf3SceneState *s2 = malloc(sizeof *s2);
    ASSERT_TRUE(s2 != NULL);
    memcpy(s2, &ls, sizeof *s2);
    BorlandRand r2 = lr;
    port_ledger_update(&lw, &ls, 10, &lr);
    port_ledger_update(&w2, s2, 70, &r2);
    EXPECT_TRUE(week_updated());
    EXPECT_EQ(N(854), N(ls.port_ledger.loan));
    EXPECT_EQ(0, memcmp(&lw, &w2, sizeof lw));
    EXPECT_EQ(0, memcmp(&ls, s2, sizeof ls));
    EXPECT_EQ(N(lr.seed), N(r2.seed));
    free(s2);
    LU_END();
}

// LU-13: both updates: only week_updated, the ledger's fields of the two updates and the bonus
// change in the locals; the globals keep their 5Ah (lu_end).
UTEST(port, LU_13_only_fields)
{
    lu_begin();
    ls.port_ledger.week_day = DAY - 7;
    ls.port_ledger.month_day = DAY - 30;
    World w_want = lw;
    w_want.dgroup.week_updated = 1;
    ROL want = ls.port_ledger;
    want.week_day = DAY;
    want.month_day = DAY;
    want.cargo_jobs = 11;
    want.rumors = 22;
    want.sailors = 33;
    want.officers = 44;
    want.jobs = 55;
    want.loan_months = 1;
    want.loan = 10;
    want.sailor_dice.bonus = (uint8_t)ref_index(SEED);
    lw.dgroup.week_updated = 0;
    port_ledger_update(&lw, &ls, 30, &lr);
    EXPECT_EQ(0, memcmp(&w_want, &lw, sizeof lw));
    uint8_t got[ROL_SIZE], exp[ROL_SIZE];
    world_rol_write(&ls.port_ledger, got);
    world_rol_write(&want, exp);
    EXPECT_EQ(0, memcmp(exp, got, sizeof got));
    Sf3SceneState *s_want = calloc(1, sizeof *s_want);
    ASSERT_TRUE(s_want != NULL);
    s_want->port_ledger = ls.port_ledger;
    EXPECT_EQ(0, memcmp(s_want, &ls, sizeof ls));
    free(s_want);
    LU_END();
}

// ------------------------------------------------------------------- WM: week_mission_pick

// The stream's index sequence from seed: idx[i] for the first n draws.
static void ref_indices(uint32_t seed, int16_t *idx, int n)
{
    BorlandRand r = {seed};
    for (int i = 0; i < n; i++) {
        idx[i] = (int16_t)((int32_t)brand_rand(&r) * 36 / 0x8000);
    }
}

// WM-1: nothing marked: the first index, one draw.
UTEST(port, WM_1_first)
{
    lu_begin();
    week_mission_pick(&lw, &ls, &lr);
    EXPECT_EQ(N(ref_index(SEED)), N(ls.port_ledger.sailor_dice.bonus));
    EXPECT_EQ(N(1), N(draws_taken()));
    LU_END();
}

// WM-2: a seed whose first three indices differ, the first two marked: the third's, three draws,
// the marks kept.
UTEST(port, WM_2_redraw)
{
    lu_begin();
    int16_t idx[3] = {0, 0, 0};
    ref_indices(SEED, idx, 3);
    ASSERT_TRUE(idx[0] != idx[1] && idx[1] != idx[2] && idx[0] != idx[2]);
    lw.game.mission.done[idx[0]] = 1;
    lw.game.mission.done[idx[1]] = 1;
    week_mission_pick(&lw, &ls, &lr);
    EXPECT_EQ(N(idx[2]), N(ls.port_ledger.sailor_dice.bonus));
    EXPECT_EQ(N(3), N(draws_taken()));
    EXPECT_EQ(N(1), N(lw.game.mission.done[idx[0]]));
    EXPECT_EQ(N(1), N(lw.game.mission.done[idx[1]]));
    LU_END();
}

// WM-3: 35 marked, done[35] 0: no clear; the draws until index 35, counted on the reference.
UTEST(port, WM_3_last)
{
    lu_begin();
    memset(lw.game.mission.done, 1, 35);
    week_mission_pick(&lw, &ls, &lr);
    BorlandRand r = {SEED};
    int want = 0;
    int16_t i;
    do {
        i = (int16_t)((int32_t)brand_rand(&r) * 36 / 0x8000);
        want++;
    } while (i != 35 && want < 10000);
    ASSERT_EQ(N(35), N(i));
    EXPECT_EQ(N(35), N(ls.port_ledger.sailor_dice.bonus));
    EXPECT_EQ(N(r.seed), N(lr.seed));
    for (int k = 0; k < 35; k++) {
        EXPECT_EQ(N(1), N(lw.game.mission.done[k]));
    }
    EXPECT_EQ(N(0), N(lw.game.mission.done[35]));
    LU_END();
}

// WM-4: all 36 marked (values 1-36): every byte 0, [0] and [35] included; the first draw's index.
// WM-6: only done[] and ledger +28h change.
UTEST(port, WM_4_6_clear)
{
    lu_begin();
    for (int k = 0; k < 36; k++) {
        lw.game.mission.done[k] = (uint8_t)(k + 1);
    }
    World w_want = lw;
    memset(w_want.game.mission.done, 0, sizeof w_want.game.mission.done);
    Sf3SceneState *s_want = malloc(sizeof *s_want);
    ASSERT_TRUE(s_want != NULL);
    memcpy(s_want, &ls, sizeof *s_want);
    s_want->port_ledger.sailor_dice.bonus = (uint8_t)ref_index(SEED);
    week_mission_pick(&lw, &ls, &lr);
    EXPECT_EQ(N(0), N(lw.game.mission.done[0]));
    EXPECT_EQ(N(0), N(lw.game.mission.done[35]));
    EXPECT_EQ(N(ref_index(SEED)), N(ls.port_ledger.sailor_dice.bonus));
    EXPECT_EQ(N(1), N(draws_taken()));
    EXPECT_EQ(0, memcmp(&w_want, &lw, sizeof lw));
    EXPECT_EQ(0, memcmp(s_want, &ls, sizeof ls));
    free(s_want);
    LU_END();
}

// Borland's multiplier's inverse modulo 2^32 (Newton).
static uint32_t mult_inverse(void)
{
    const uint32_t m = 0x015A4E35u;
    uint32_t x = m;
    for (int i = 0; i < 5; i++) {
        x *= 2u - m * x;
    }
    return x;
}

// WM-5: the stream set to draw 31857, 31858, 0 and 32767 (the seed the draw's pre-image): indices
// 34, 35, 0, 35 (the 32-bit product and the signed division by 8000h).
UTEST(port, WM_5_draws)
{
    static const struct {
        int16_t draw, index;
    } rows[4] = {{31857, 34}, {31858, 35}, {0, 0}, {32767, 35}};
    const uint32_t inv = mult_inverse();
    ASSERT_EQ(N(1), N((uint32_t)(inv * 0x015A4E35u)));
    for (size_t i = 0; i < COUNT(rows); i++) {
        lu_begin();
        uint32_t next = (uint32_t)rows[i].draw << 16;
        lr.seed = (next - 1u) * inv;
        BorlandRand check = lr;
        ASSERT_EQ(N(rows[i].draw), N(brand_rand(&check)));
        week_mission_pick(&lw, &ls, &lr);
        EXPECT_EQ(N(rows[i].index), N(ls.port_ledger.sailor_dice.bonus));
        EXPECT_EQ(N(check.seed), N(lr.seed));
        LU_END();
    }
}

// ------------------------------------------------------------------- PCS: pal_cycle_step

static uint8_t pcs_old[768];

// PCS's start: the plain start, the DAC zeroed, then a pattern palette (entry e = (e & 3Fh, e >> 6,
// (5e + 1) & 3Fh), distinct for every entry, each byte a DAC value).
static void pcs_begin(void)
{
    plain_begin();
    uint8_t zero[768];
    memset(zero, 0, sizeof zero);
    video_set_palette(zero); // the DAC zeroed (it copies into g_palette first)
    for (int e = 0; e < 256; e++) {
        g_palette[e * 3] = (uint8_t)(e & 0x3F);
        g_palette[e * 3 + 1] = (uint8_t)(e >> 6);
        g_palette[e * 3 + 2] = (uint8_t)((e * 5 + 1) & 0x3F);
    }
    memcpy(pcs_old, g_palette, sizeof pcs_old);
}

static bool dac_zero(void)
{
    const uint8_t *dac = host_dac();
    for (int i = 0; i < 768; i++) {
        if (dac[i] != 0) {
            return false;
        }
    }
    return true;
}

static bool entry_is(int e, int old)
{
    return memcmp(g_palette + e * 3, pcs_old + old * 3, 3) == 0;
}

// Up by one over [first..last]: [first+1..last] = old [first..last-1], [first] = old [last].
static bool rotated_up(int first, int last)
{
    for (int e = first + 1; e <= last; e++) {
        if (!entry_is(e, e - 1)) {
            return false;
        }
    }
    return entry_is(first, last);
}

static bool rotated_down(int first, int last)
{
    for (int e = first; e < last; e++) {
        if (!entry_is(e, e + 1)) {
            return false;
        }
    }
    return entry_is(last, first);
}

static bool others_kept(int first, int last)
{
    for (int e = 0; e < 256; e++) {
        if ((e < first || e > last) && !entry_is(e, e)) {
            return false;
        }
    }
    return true;
}

// PCS-1: mode 0, next 0, ticks 9: nothing (palette, DAC, next); also first 10, last 5: no fatal.
UTEST(port, PCS_1_mode_0)
{
    pcs_begin();
    g_timer_ticks = 9;
    PAL_CYCLE c = {0, 80, 95, 5, 0};
    pal_cycle_step(&c);
    EXPECT_EQ(N(0), N(c.next));
    PAL_CYCLE bad = {0, 10, 5, 5, 0};
    pal_cycle_step(&bad);
    EXPECT_EQ(N(0), N(bad.next));
    EXPECT_EQ(0, memcmp(pcs_old, g_palette, sizeof pcs_old));
    EXPECT_TRUE(dac_zero());
}

// PCS-2, PCS-3: mode 1 (80-95, delay 5): next = ticks, nothing; next = ticks - 1, the step up, [79]
// and [96] kept, next = ticks + 5, the DAC g_palette.
UTEST(port, PCS_2_3_up)
{
    pcs_begin();
    g_timer_ticks = 200;
    PAL_CYCLE c = {1, 80, 95, 5, 200};
    pal_cycle_step(&c);
    EXPECT_EQ(N(200), N(c.next));
    EXPECT_EQ(0, memcmp(pcs_old, g_palette, sizeof pcs_old));
    EXPECT_TRUE(dac_zero());
    c.next = 199;
    pal_cycle_step(&c);
    EXPECT_TRUE(rotated_up(80, 95));
    EXPECT_TRUE(others_kept(80, 95));
    EXPECT_TRUE(entry_is(79, 79));
    EXPECT_TRUE(entry_is(96, 96));
    EXPECT_EQ(N(205), N(c.next));
    EXPECT_EQ(0, memcmp(host_dac(), g_palette, 768));
}

// PCS-4, PCS-5: modes 2 and FFh rotate down.
UTEST(port, PCS_4_5_down)
{
    static const uint8_t modes[2] = {2, 0xFF};
    for (size_t i = 0; i < COUNT(modes); i++) {
        pcs_begin();
        g_timer_ticks = 50;
        PAL_CYCLE c = {modes[i], 80, 95, 5, 0};
        pal_cycle_step(&c);
        EXPECT_TRUE(rotated_down(80, 95));
        EXPECT_TRUE(others_kept(80, 95));
        EXPECT_EQ(N(55), N(c.next));
        EXPECT_EQ(0, memcmp(host_dac(), g_palette, 768));
    }
}

// PCS-6: ticks FFFEh, delay 5: next 3 (16-bit). PCS-7: first = last: the palette kept, next set,
// the DAC written.
UTEST(port, PCS_6_7_wrap_one)
{
    pcs_begin();
    g_timer_ticks = 0xFFFE;
    PAL_CYCLE c = {1, 80, 95, 5, 0};
    pal_cycle_step(&c);
    EXPECT_EQ(N(3), N(c.next));
    pcs_begin();
    g_timer_ticks = 10;
    PAL_CYCLE one = {1, 40, 40, 2, 0};
    pal_cycle_step(&one);
    EXPECT_EQ(0, memcmp(pcs_old, g_palette, sizeof pcs_old));
    EXPECT_EQ(N(12), N(one.next));
    EXPECT_FALSE(dac_zero());
    EXPECT_EQ(0, memcmp(host_dac(), g_palette, 768));
}

// PCS-8, PCS-9: the ends: 250-255 and 0-3, modes 1 and 2, each rotated, nothing past 768 (the
// ASan preset).
UTEST(port, PCS_8_9_ends)
{
    static const struct {
        uint8_t first, last;
    } ranges[2] = {{250, 255}, {0, 3}};
    for (size_t r = 0; r < COUNT(ranges); r++) {
        for (uint8_t mode = 1; mode <= 2; mode++) {
            pcs_begin();
            g_timer_ticks = 1;
            PAL_CYCLE c = {mode, ranges[r].first, ranges[r].last, 0, 0};
            pal_cycle_step(&c);
            if (mode == 1) {
                EXPECT_TRUE(rotated_up(ranges[r].first, ranges[r].last));
            } else {
                EXPECT_TRUE(rotated_down(ranges[r].first, ranges[r].last));
            }
            EXPECT_TRUE(others_kept(ranges[r].first, ranges[r].last));
        }
    }
}

// PCS-10: two steps (the ticks past next twice): rotated by two.
UTEST(port, PCS_10_two_steps)
{
    pcs_begin();
    g_timer_ticks = 10;
    PAL_CYCLE c = {1, 80, 95, 3, 0};
    pal_cycle_step(&c);
    EXPECT_EQ(N(13), N(c.next));
    g_timer_ticks = 13;
    pal_cycle_step(&c); // not yet: next is not below the ticks
    g_timer_ticks = 14;
    pal_cycle_step(&c);
    EXPECT_EQ(N(17), N(c.next));
    for (int e = 82; e <= 95; e++) {
        EXPECT_TRUE(entry_is(e, e - 2));
    }
    EXPECT_TRUE(entry_is(80, 94));
    EXPECT_TRUE(entry_is(81, 95));
    EXPECT_TRUE(others_kept(80, 95));
}

// ------------------------------------------------------------------- PC: pal_cycle_load

static bool cycle_is(const PAL_CYCLE *c, uint8_t mode, uint8_t first, uint8_t last, uint8_t delay,
                     uint16_t next)
{
    return c->mode == mode && c->first == first && c->last == last && c->delay == delay &&
           c->next == next;
}

// PC-1-PC-3 (sandbox): port30.cyl gives 0 and its first record (1, 128, 141, 20, 0), not its second
// (1, 48, 62, 5, 0); port10.cyl, absent, 1 and a 5Ah record zeroed; dry4.cyl 0 and (1, 144, 159,
// 10, 0). No stub, no block left.
UTEST(port, PC_1_3_load)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("pc"));
    PAL_CYCLE c;
    memset(&c, 0x5A, sizeof c);
    EXPECT_EQ(N(0), N(pal_cycle_load("port30.cyl", &c)));
    EXPECT_TRUE(cycle_is(&c, 1, 128, 141, 20, 0));
    EXPECT_FALSE(cycle_is(&c, 1, 48, 62, 5, 0));
    memset(&c, 0x5A, sizeof c);
    EXPECT_EQ(N(1), N(pal_cycle_load("port10.cyl", &c)));
    EXPECT_TRUE(cycle_is(&c, 0, 0, 0, 0, 0));
    memset(&c, 0x5A, sizeof c);
    EXPECT_EQ(N(0), N(pal_cycle_load("dry4.cyl", &c)));
    EXPECT_TRUE(cycle_is(&c, 1, 144, 159, 10, 0));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(0);
}

// ------------------------------------------------------------------- MC: mission_port_check

// MC's start: the plain start, docked at planet 2's port button 1, a mission there.
static MISSION *mc_begin(uint8_t active, uint8_t flags, uint8_t state)
{
    plain_begin();
    g_world.dgroup.dock_planet = 2;
    g_world.dgroup.dock_port_button = 1;
    MISSION *m = &g_world.game.mission;
    m->active = active;
    m->flags = flags;
    m->state = state;
    m->planet = 2;
    m->port = 1;
    m->planet2 = 5;
    m->port2 = 0;
    return m;
}

// MC-1-MC-3: flags 1 and a match, but active 0; state bit 3 set; flags 4 (bit 0 clear): kept.
// MC-4-MC-6: flags 1, state 41h: planet and port match: 49h; port + 1, planet + 1: kept.
// MC-7-MC-9: flags 5, state 2: planet2 and port2 match: bit 3; planet and port match: kept; port2 +
// 1: kept. MC-10: mission.planet -1 against dock_planet FFh, flags 1: bit 3 (a byte compare).
// MC-12: flags 5, state 0, port + 1: no box, kept. Nothing else of the World changes; no draw.
UTEST(port, MC_1_10_12_rules)
{
    static const struct {
        uint8_t active, flags, state;
        uint8_t what; // 0 match, 1 port + 1, 2 planet + 1, 3 the second's dock, 4 port2 + 1, 5 FFh
        uint8_t want;
    } rows[] = {{0, 1, 0, 0, 0},       {1, 1, 8, 0, 8},       {1, 4, 0, 0, 0},
                {1, 1, 0x41, 0, 0x49}, {1, 1, 0x41, 1, 0x41}, {1, 1, 0x41, 2, 0x41},
                {1, 5, 2, 3, 0x0A},    {1, 5, 2, 0, 2},       {1, 5, 2, 4, 2},
                {1, 1, 0, 5, 8},       {1, 5, 0, 1, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        MISSION *m = mc_begin(rows[i].active, rows[i].flags, rows[i].state);
        WorldDgroup *d = &g_world.dgroup;
        switch (rows[i].what) {
        case 1:
            m->port = 2;
            break;
        case 2:
            m->planet = 3;
            break;
        case 3:
            d->dock_planet = 5;
            d->dock_port_button = 0;
            break;
        case 4:
            d->dock_planet = 5;
            d->dock_port_button = 0;
            m->port2 = 1;
            break;
        case 5:
            m->planet = -1;
            d->dock_planet = 0xFF;
            break;
        default:
            break;
        }
        static World want;
        memcpy(&want, &g_world, sizeof want);
        want.game.mission.state = rows[i].want;
        mission_port_check();
        EXPECT_EQ(N(rows[i].want), N(m->state));
        EXPECT_EQ(0, memcmp(&want, &g_world, sizeof want));
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_EQ(N(SEED), N(g_rand.seed));
    }
}

// MC-11 (sandbox): flags 5, state 0, planet and port match: the box once (Enter closes it), state
// 2, no save-under record left; [DR-1.0.1 #288] the box centred (sandbox_end), and the cursor's
// hide count kept across it.
UTEST(port, MC_11_package)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("mc11"));
    g_world.dgroup.dock_planet = 2;
    g_world.dgroup.dock_port_button = 1;
    MISSION *m = &g_world.game.mission;
    m->active = 1;
    m->flags = 5;
    m->state = 0;
    m->planet = 2;
    m->port = 1;
    at_key(1, SC_ENTER);
    mission_port_check();
    static const char *const want[1] = {"box: YOU ARE GIVEN A PACKAGE TO DELIVER."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(2), N(m->state));
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(0);

    // [DR-1.0.1 #288] The box between mouse_show and mouse_hide: with a mouse and the cursor hidden
    // twice (as port_screen's open leaves it under a caller's hide), the count comes back 2 (the
    // audit's DEL-532bbb5a leaves 1).
    ASSERT_TRUE(sandbox_begin("mc11b"));
    g_world.dgroup.dock_planet = 2;
    g_world.dgroup.dock_port_button = 1;
    m->active = 1;
    m->flags = 5;
    m->state = 0;
    m->planet = 2;
    m->port = 1;
    g_mouse_present = 1;
    g_mouse_hide_count = 2;
    at_key(1, SC_ENTER);
    mission_port_check();
    int16_t hidden = g_mouse_hide_count;
    g_mouse_present = 0;
    g_mouse_hide_count = 0;
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(2), N(hidden));
    SANDBOX_END(0);
}

// ------------------------------------------------------------------- BA: building_action

// [DR-1.0.1 #270] Defined with the boxes' checks below (CP_270 §4).
static void safety_keys(void);
// [DR-1.0.1 #275] Defined with BS-10 below (CP_275 §4).
static bool str1_copy(uint8_t **out, size_t *n);
static bool file_bytes_are(const char *name, const uint8_t *want, size_t n);

// [DR-1.0.1 #270] DEFAULT.PTY in the current game equal to the party's codec bytes (CP_270 §4).
static bool pty_is_party(void)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/DEFAULT.PTY", cur_dir);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    if (got == NULL) {
        fprintf(stderr, "%s: no file\n", path);
        return false;
    }
    static uint8_t rec[PARTY_SIZE];
    world_party_write(&g_party, rec);
    bool ok = n == PARTY_SIZE && memcmp(got, rec, PARTY_SIZE) == 0;
    host_free(got);
    return ok;
}

// BA-1: types 1-7: temple_action, hall_action, drydock_action, bank_action, tavern_action,
// warehouse_action, store_action, one each. [DR-1.0.1 #270] A sandbox case (CP_270 §4): (1, 9) the
// temple's end alone (crew_hp[0..9] the officers' hp, crew_hp[10] kept, DEFAULT.PTY the party's),
// (2, 3) mission_offer's stub, (3, 1) drydock_action's, (4, 3) the bank's "YOU HAVE NO MONEY IN
// THE BANK." (Enter), then the three stubs, in that order. [DR-1.0.1 #273] (7, 2): the store's
// SELL, the picker's Enter at step 2 (the captain), shop_sell's stub where store_action's was
// (CP_273 §4). [DR-1.0.1 #275] Past shop_sell's stub (CP_275 §4): SELL's panel on the current
// game's copies of ART\STR1.INV and DEFAULT.PIM, left by ESC at step 3: no "shop_sell" in the
// log, STR1.INV and DEFAULT.PIM (the captain's items) as they were. [DR-1.0.1 #276] Past
// drydock_action's stub (CP_276 §4): (3, 1) at hull = hull_max 40 "SHIP IS NOT DAMAGED." (Enter at
// step 1), the bank's box at step 2, the picker at 3, SELL's ESC at 4. [DR-1.0.1 #278] Past
// warehouse_action's stub (CP_278 §4): (6, 3) without a job "NO CURRENT DELIVERY." (Enter at step
// 3) where "warehouse_action" was, the picker at 4, SELL's ESC at 5. [DR-1.0.1 #281] Past
// tavern_action's stub (CP_281 §4 PT-1): (5, 1) with the ledger's rumors 0 "YOU HEAR NOTHING OF
// INTEREST." (Enter at step 3) where "tavern_action" was, the later keys one step on; one draw.
// [DR-1.0.1 #283] Past mission_offer's stub (CP_283 §4 BA-1): (2, 3) with no mission and the
// ledger's jobs 0 "NO JOBS AVAILABLE." (Enter at step 1) where "mission_offer" was, the later keys
// one step on.
UTEST(port, BA_1_types)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ba1"));
    uint8_t *str1 = NULL; // [DR-1.0.1 #275]
    size_t str1_n = 0;
    ASSERT_TRUE(str1_copy(&str1, &str1_n));
    char pim_path[1100];
    snprintf(pim_path, sizeof pim_path, "%s/DEFAULT.PIM", game_dir());
    size_t pim_n = 0;
    uint8_t *pim = host_load_file(pim_path, &pim_n);
    ASSERT_TRUE(pim != NULL);
    snprintf(pim_path, sizeof pim_path, "%s/DEFAULT.PIM", cur_dir);
    ASSERT_TRUE(host_save_file(pim_path, pim, pim_n));
    static MDA_ANIM anim;
    static const int16_t actions[7] = {9, 3, 1, 3, 1, 3, 2}; // [DR-1.0.1 #273] [DR-1.0.1 #278]
    for (int i = 0; i < 10; i++) {
        g_party.crew[i].hp = (int16_t)(10 + i);
    }
    g_world.game.crew_hp[10] = 0x5A5A;
    g_world.game.ship.hull = 40;       // [DR-1.0.1 #276]
    g_world.game.ship.hull_max = 40;   // [DR-1.0.1 #276]
    g_world.game.cargo_job.active = 0; // [DR-1.0.1 #278]
    at_key(1, SC_ENTER);               // [DR-1.0.1 #283] the hall's mission box
    at_key(2, SC_ENTER);               // [DR-1.0.1 #276] [DR-1.0.1 #283] the shipyard's box
    at_key(3, SC_ENTER);               // [DR-1.0.1 #276] [DR-1.0.1 #283] the bank's box
    at_key(4, SC_ENTER);               // [DR-1.0.1 #281] [DR-1.0.1 #283] the tavern's box
    at_key(5, SC_ENTER);               // [DR-1.0.1 #278] [DR-1.0.1 #283] the warehouse's box
    at_key(6, SC_ENTER);               // [DR-1.0.1 #273] [DR-1.0.1 #283] the store's picker
    at_key(7, SC_ESC);                 // [DR-1.0.1 #275] [DR-1.0.1 #283] SELL's panel
    g_sf3.port_ledger.rumors = 0;      // [DR-1.0.1 #281]
    g_sf3.port_ledger.jobs = 0;        // [DR-1.0.1 #283]
    g_world.game.mission.active = 0;   // [DR-1.0.1 #283]
    safety_keys();
    for (int16_t type = 1; type <= 7; type++) {
        building_action(type, actions[type - 1], 1, &anim);
    }
    // [DR-1.0.1 #273] [DR-1.0.1 #275] [DR-1.0.1 #276] [DR-1.0.1 #278] [DR-1.0.1 #281]
    // [DR-1.0.1 #283]
    static const char *const want[5] = {"box: NO JOBS AVAILABLE.", "box: SHIP IS NOT DAMAGED.",
                                        "box: YOU HAVE NO MONEY IN THE BANK.",
                                        "box: YOU HEAR NOTHING OF INTEREST.",
                                        "box: NO CURRENT DELIVERY."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_TRUE(file_bytes_are("STR1.INV", str1, str1_n)); // [DR-1.0.1 #275]
    host_free(str1);
    EXPECT_TRUE(file_bytes_are("DEFAULT.PIM", pim, pim_n));
    host_free(pim);
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(10 + i), N(g_world.game.crew_hp[i]));
    }
    EXPECT_EQ(N(0x5A5A), N(g_world.game.crew_hp[10]));
    EXPECT_TRUE(pty_is_party());
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.rumors)); // [DR-1.0.1 #281]
    SANDBOX_END(1);                               // [DR-1.0.1 #281] the tavern's d100
}

// BA-2: (1, 2, 3), (2, 1, 6) and (4, 1, 0): each building's number its esc_result (TA:§4.1,
// AD-5). [DR-1.0.1 #270] By the effects of the real boxes (CP_270 §4): HEAL picks the captain
// (Enter) and the box's ESC (esc 3) heals the prefilled 3 (hp 5 to 8, 30 gold); PAY TAXES' ESC
// (esc 6) pays the prefilled debt of 100 (the thanks, Enter); the loan box's ESC (esc 0) is CANCEL:
// no loan, the prefill "66" left in g_sprintf_buf.
UTEST(port, BA_2_numbers)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ba2"));
    static MDA_ANIM anim;
    g_party.crew[0].hp = 5;
    g_party.crew[0].hp_max = 8;
    g_sf3.port_ledger.taxes_owed = 100;
    at_key(1, SC_ENTER);
    at_key(2, SC_ESC);
    at_key(3, SC_ESC);
    at_key(4, SC_ENTER);
    at_key(5, SC_ESC);
    safety_keys();
    building_action(1, 2, 3, &anim);
    building_action(2, 1, 6, &anim);
    building_action(4, 1, 0, &anim);
    static const char *const want[1] = {"box: THANK YOU FOR PAYING YOUR TAXES."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(8), N(g_party.crew[0].hp));
    EXPECT_EQ(N(870), N(g_party.crew[0].gold));
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.taxes_owed));
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.loan));
    EXPECT_STREQ("66", g_sprintf_buf);
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(0);
}
// ------------------------------------------------------------------- BS: building_screen

static bool returned_before(int step) { return now_ns < open_at + (uint64_t)step * STEP; }

// BS-1 (sandbox): tav1 (5, 1), ESC at step 3: at step 1 TAV1's chain (first id 20)
// after the panel, TAV1.MPL's palette in g_palette and the DAC, the view TAV1.MDA's key frame over
// the cleared picture, no erase record; after: the chain cut (NULL), the dispatcher reset, the
// blocks freed, no stub, no cycling (the palette TAV1.MPL's still).
UTEST(port, BS_1_open_leave)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("bs1"));
    uint8_t mpl[768];
    mpl_expect("tav1", mpl);
    int len = btn_count("tav1");
    ASSERT_GT(len, 1);
    live_before = mem_test_live();
    snap_n = 0;
    at_call(1, snap); // TAV1.MDA's delay is 4 BIOS ticks: only the key frame by then
    at_key(3, SC_ESC);
    building_screen(1, 5);
    EXPECT_FALSE(returned_before(3));
    EXPECT_EQ(N(0), N(log_n));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(20), N(snaps[0].id));
    EXPECT_EQ(N(len), N(snaps[0].len));
    EXPECT_EQ(0, memcmp(mpl, snaps[0].pal, 768));
    EXPECT_EQ(0, memcmp(snaps[0].pal, snaps[0].dac, 768));
    EXPECT_EQ(N(0), N(snaps[0].n_erase));
    // The view: the key frame over the cleared picture (drawn on a second buffer).
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    ASSERT_TRUE(ref != NULL);
    fill_spat(ref);
    drawbuf_select(ref);
    briefing_clear_picture();
    MDA_ANIM *a = mda_load("tav1", 8, 7);
    ASSERT_TRUE(a != NULL);
    mda_start(a);
    mda_free(a);
    drawbuf_select(tgt);
    int wrong = 0;
    for (int y = 7; y <= 0x8E; y++) {
        for (int x = 8; x <= 0xA7; x++) {
            wrong += snaps[0].pic[y * W + x] != ref->bits[y * W + x];
        }
    }
    EXPECT_EQ(0, wrong);
    EXPECT_TRUE(g_panel_last_button->next == NULL);
    EXPECT_TRUE(reset_kept());
    EXPECT_EQ(0, memcmp(mpl, g_palette, 768));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(0);
}

// BS-2: tav1, click 23 (slot 3: action 1) at step 1: tavern_action once with the building's
// number; at step 3 still open with the dispatcher reset; ESC at step 4. [DR-1.0.1 #281] Past the
// stub (CP_281 §4 PT-2): the ledger's rumors 0, "YOU HEAR NOTHING OF INTEREST." (Enter at step 2),
// one draw.
UTEST(port, BS_2_action)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("bs2"));
    ASSERT_TRUE(at_click(1, "tav1", 23));
    at_key(2, SC_ENTER); // [DR-1.0.1 #281]
    snap_n = 0;
    at_call(3, snap);
    at_key(4, SC_ESC);
    building_screen(1, 5);
    static const char *const want[1] = {"box: YOU HEAR NOTHING OF INTEREST."}; // [DR-1.0.1 #281]
    EXPECT_TRUE(LOG_IS(want));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(snaps[0].reset);
    EXPECT_FALSE(returned_before(4));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(1); // [DR-1.0.1 #281]
}

// BS-3: tpl1 (1, 1): click 27 (slot 7: action 8) at step 1, temple_action with esc 1; click 28
// (slot 8: the leave) at step 3 leaves, no name; the ESC at step 6 never read. [DR-1.0.1 #270]
// RAISE DEAD's picker closed by ESC at step 2: the temple's end, DEFAULT.PTY written (CP_270 §4).
UTEST(port, BS_3_leave_slot)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("bs3"));
    ASSERT_TRUE(file_absent("DEFAULT.PTY"));
    ASSERT_TRUE(at_click(1, "tpl1", 27));
    at_key(2, SC_ESC);
    ASSERT_TRUE(at_click(3, "tpl1", 28));
    at_key(6, SC_ESC);
    building_screen(1, 1);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(pty_is_party());
    EXPECT_TRUE(returned_before(6));
    EXPECT_TRUE(g_panel_last_button->next == NULL);
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(0);
}

// BS-4: bnk0 (4, 0) click 20: bank_action with esc 0 (after taxes_pay(77)); hal4 (2, 4) click 20:
// hall_action with esc 4. [DR-1.0.1 #268] After tavern_recruit(77), taxes_pay being ported (CP_268
// §4). [DR-1.0.1 #270] By the boxes' effects (CP_270 §4): bnk0's click 20 (APPLY FOR LOAN), the
// loan box's ESC at step 2 is CANCEL (esc 0): no loan, no box; hal4's click 21 (PAY TAXES) with a
// debt of 100, the box's ESC (esc 4) pays it: the thanks (Enter), gold 900.
UTEST(port, BS_4_numbers)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("bs4a"));
    ASSERT_TRUE(at_click(1, "bnk0", 20));
    at_key(2, SC_ESC);
    at_key(3, SC_ESC);
    safety_keys();
    building_screen(0, 4);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.loan));
    EXPECT_EQ(N(1000), N(g_party.crew[0].gold));
    SANDBOX_END(0);

    ASSERT_TRUE(sandbox_begin("bs4b"));
    g_sf3.port_ledger.taxes_owed = 100;
    ASSERT_TRUE(at_click(1, "hal4", 21));
    at_key(2, SC_ESC);
    at_key(3, SC_ENTER);
    at_key(4, SC_ESC);
    safety_keys();
    building_screen(4, 2);
    static const char *const want_hall[1] = {"box: THANK YOU FOR PAYING YOUR TAXES."};
    EXPECT_TRUE(LOG_IS(want_hall));
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.taxes_owed));
    EXPECT_EQ(N(900), N(g_party.crew[0].gold));
    SANDBOX_END(0);
}

// A group-100 control of id 30 (hotkey Z) appended at the chain's end.
static void append_30(void)
{
    GADGET *last = g_panel_last_button->next;
    while (last->next != NULL) {
        last = last->next;
    }
    GADGET *g = gui_control_alloc(1);
    if (g == NULL) {
        exit(98);
    }
    GUI_BUTTON *rec = g->data;
    g->id = 30;
    g->type = 1;
    g->x = 20;
    g->y = 20;
    g->w = 6;
    g->h = 5;
    g->flags = 0x80;
    g->state = 1;
    rec->group = 100;
    rec->hotkey = 'Z';
    last->next = g;
}

// BS-5: F1 at step 1: the docked box (Enter at step 2), still open; BS-6: a right release at step
// 1 leaves before the ESC; BS-7: an appended group-100 id 30 pressed: no slot, nothing, still open.
UTEST(port, BS_5_7_other_input)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("bs5"));
    at_key(1, SC_F1);
    at_key(2, SC_ENTER);
    at_key(4, SC_ESC);
    building_screen(1, 5);
    static const char *const want_box[1] = {"box: MAY NOT SAVE/LOAD WHEN DOCKED."};
    EXPECT_TRUE(LOG_IS(want_box));
    EXPECT_FALSE(returned_before(4));
    SANDBOX_END(0);

    ASSERT_TRUE(sandbox_begin("bs6"));
    at_mouse(STEP, 1, false, 10, 10);
    at_key(4, SC_ESC);
    building_screen(1, 5);
    EXPECT_TRUE(returned_before(4));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(0);

    ASSERT_TRUE(sandbox_begin("bs7"));
    at_call(1, append_30);
    at_key(2, SC_Z);
    at_key(4, SC_ESC);
    building_screen(1, 5);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_FALSE(returned_before(4));
    SANDBOX_END(0);
}

// BS-8: dry4 (3, 4), ESC at step 4: at step 3 entries 144-159 DRY4.MPL's rotated up by n >= 1,
// 143 and 160 (and every other) DRY4.MPL's, the DAC g_palette.
UTEST(port, BS_8_cycling)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("bs8"));
    uint8_t mpl[768];
    mpl_expect("dry4", mpl);
    ASSERT_TRUE(range_varied(mpl, 144, 159));
    snap_n = 0;
    at_call(3, snap);
    at_key(4, SC_ESC);
    building_screen(4, 3);
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_GT(rotated_by(snaps[0].pal, mpl, 144, 159), 0);
    EXPECT_TRUE(outside_equal(snaps[0].pal, mpl, 144, 159));
    EXPECT_EQ(0, memcmp(snaps[0].pal, snaps[0].dac, 768));
    SANDBOX_END(0);
}

// BS-9: (3, 0) (the name "3": no PRT) and tav7 (7, 5): return at once: no stub, no block, the
// chain, the palette and the DAC kept.
UTEST(port, BS_9_no_prt)
{
    SANDBOX_CASE();
    static const int16_t calls[2][2] = {{3, 0}, {7, 5}};
    for (size_t i = 0; i < COUNT(calls); i++) {
        ASSERT_TRUE(sandbox_begin("bs9"));
        GADGET *next = g_panel_last_button->next;
        building_screen(calls[i][0], calls[i][1]);
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_TRUE(g_panel_last_button->next == next);
        EXPECT_EQ(0, memcmp(pal_pattern, g_palette, 768));
        EXPECT_EQ(0, memcmp(pal_pattern, host_dac(), 768));
        EXPECT_EQ(N(live_before), N(mem_test_live()));
        EXPECT_FALSE(opened);
        SANDBOX_END(0);
    }
}

// [DR-1.0.1 #273] The installation's ART\STR1.INV copied into the current game, its bytes kept in
// *out (n bytes) for the comparison after the run; false without it.
static bool str1_copy(uint8_t **out, size_t *n)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/ART/STR1.INV", game_dir());
    *out = host_load_file(path, n);
    if (*out == NULL) {
        return false;
    }
    snprintf(path, sizeof path, "%s/STR1.INV", cur_dir);
    return host_save_file(path, *out, *n);
}

// [DR-1.0.1 #273] The current game's name equal to want's n bytes.
static bool file_bytes_are(const char *name, const uint8_t *want, size_t n)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", cur_dir, name);
    size_t got_n = 0;
    uint8_t *got = host_load_file(path, &got_n);
    bool ok = got != NULL && got_n == n && memcmp(got, want, n) == 0;
    if (!ok) {
        fprintf(stderr, "%s: %zu bytes, not the %zu expected\n", name, got_n, n);
    }
    host_free(got);
    return ok;
}

// BS-10: str1 (7, 1) click 20: store_action (type 7, the table's last). [DR-1.0.1 #273] The
// picker's Enter at step 3 (the captain), BUY on the current game's copy of ART\STR1.INV (no
// weekly update), its EXIT (X) at step 5, the building's ESC at step 7: the log empty, STR1.INV as
// copied, the party unchanged, the blocks freed (CP_273 §4).
UTEST(port, BS_10_store)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("bs10"));
    uint8_t *str1 = NULL; // [DR-1.0.1 #273]
    size_t str1_n = 0;
    ASSERT_TRUE(str1_copy(&str1, &str1_n));
    ASSERT_TRUE(str1_n > 6);
    g_world.dgroup.week_updated = 0;
    static PARTY party_before;
    memcpy(&party_before, &g_party, sizeof party_before);
    ASSERT_TRUE(at_click(1, "str1", 20));
    at_key(3, SC_ENTER);
    at_key(5, SC_X);
    at_key(7, SC_ESC);
    building_screen(1, 7);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(file_bytes_are("STR1.INV", str1, str1_n));
    EXPECT_EQ(0, memcmp(&party_before, &g_party, sizeof party_before));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    host_free(str1);
    SANDBOX_END(0);
}

// [DR-1.0.1 #268] ------------------------------------------------- the boxes' texts and checks

#define BOX_NONE "box: YOU OWE NO TAXES."
#define BOX_THANKS "box: THANK YOU FOR PAYING YOUR TAXES."
#define BOX_CONFISCATED "box: YOUR GOLD AND CARGO ARE CONFISCATED FOR TAXES OWING!"
#define BOX_PAID "box: THE CREW HAPPILY BOARDS SHIP, READY FOR ACTION."

// ESC at steps 40-43: a function still waiting there ends (a hang becomes a failed check).
static void safety_keys(void)
{
    for (int i = 40; i < 44; i++) {
        at_key(i, SC_ESC);
    }
}

// DEFAULT.CRG's count word in the current game, -1 without the file.
static int crg_count(void)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/DEFAULT.CRG", cur_dir);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    int count = got != NULL && n >= 2 ? (int16_t)(got[0] | got[1] << 8) : -1;
    host_free(got);
    return count;
}

// [DR-1.0.1 #281] sc_at, the stub's count, goes with the getter (CP_281 §4).

// [DR-1.0.1 #281] The stream a case expects at its end when a join drew (leaves_logged sets it),
// else SEED's with no draw (CP_281 §4 PT-3).
static bool end_seed_set;
static uint32_t end_seed;

// What every box case ends with: no save-under record left, the blocks freed, no draw
// ([DR-1.0.1 #281] or a join's).
static void box_end(int *utest_result)
{
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    if (end_seed_set) { // [DR-1.0.1 #281]
        EXPECT_EQ(N(end_seed), N(g_rand.seed));
        end_seed_set = false;
        return;
    }
    sandbox_end(utest_result, 0);
}

#define BOX_END() box_end(utest_result)

// [DR-1.0.1 #268] ------------------------------------------------------------------- TP: taxes_pay

// The TP start: the sandbox, the debt and the gold.
static bool tp_begin(const char *leaf, int32_t owed, int32_t gold)
{
    if (!sandbox_begin(leaf)) {
        return false;
    }
    g_sf3.port_ledger.taxes_owed = owed;
    g_party.crew[0].gold = gold;
    return true;
}

// The outcome of one taxes_pay: the log (one box or none), the debt, the gold, DEFAULT.CRG's count.
static bool tp_is(const char *box, int32_t owed, int32_t gold, int crg)
{
    bool ok = box != NULL ? log_n == 1 && is(log_names[0], box) : log_n == 0;
    if (!ok) {
        fprintf(stderr, "want the box %s\n", box != NULL ? box : "(none)");
        log_dump();
    }
    ok = ok && g_sf3.port_ledger.taxes_owed == owed && g_party.crew[0].gold == gold &&
         crg_count() == crg;
    if (!ok) {
        fprintf(stderr, "owed %ld gold %ld crg %d; want %ld, %ld, %d\n",
                (long)g_sf3.port_ledger.taxes_owed, (long)g_party.crew[0].gold, crg_count(),
                (long)owed, (long)gold, crg);
    }
    return ok;
}

// TP-1 (F-7): owed 0 (both words), gold 100000, ESC (esc 30): "YOU OWE NO TAXES." alone, nothing
// changed; owed 1: the prefilled 1 paid, the thanks; owed 10000h (the high word only): 65536 paid,
// gold 34464.
UTEST(port, TP_1_no_debt_words)
{
    SANDBOX_CASE();
    static const struct {
        int32_t owed;
        const char *box;
        int32_t gold;
    } rows[3] = {{0, BOX_NONE, 100000}, {1, BOX_THANKS, 99999}, {0x10000, BOX_THANKS, 34464}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tp_begin("tp1", rows[i].owed, 100000));
        at_key(1, SC_ESC);
        at_key(2, SC_ENTER);
        safety_keys();
        taxes_pay(30);
        EXPECT_TRUE(tp_is(rows[i].box, 0, rows[i].gold, 1));
        BOX_END();
    }
}

// TP-2, TP-8 (F-7; TA:§4.1, AD-5): owed 100, gold 1000, the untouched box's ESC with esc 30, 1 and
// -1 pays the prefilled 100: the thanks, gold 900, owed 0, DEFAULT.CRG kept; with esc 0 the
// confiscation: its box, gold 0, DEFAULT.CRG emptied, owed 100. Only the gold, the debt and
// DEFAULT.CRG change: the World, the party but the gold and the scene state but the debt kept.
static World tp_world;
static PARTY tp_party;
static Sf3SceneState tp_sf3;

UTEST(port, TP_2_esc_values)
{
    SANDBOX_CASE();
    static const struct {
        const char *box;
        int32_t owed, gold;
        int crg;
        int16_t esc;
    } rows[4] = {{BOX_THANKS, 0, 900, 1, 30},
                 {BOX_THANKS, 0, 900, 1, 1},
                 {BOX_THANKS, 0, 900, 1, -1},
                 {BOX_CONFISCATED, 100, 0, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tp_begin("tp2", 100, 1000));
        memcpy(&tp_world, &g_world, sizeof tp_world);
        memcpy(&tp_party, &g_party, sizeof tp_party);
        memcpy(&tp_sf3, &g_sf3, sizeof tp_sf3);
        at_key(1, SC_ESC);
        at_key(2, SC_ENTER);
        safety_keys();
        taxes_pay(rows[i].esc);
        EXPECT_TRUE(tp_is(rows[i].box, rows[i].owed, rows[i].gold, rows[i].crg));
        tp_party.crew[0].gold = rows[i].gold;
        tp_sf3.port_ledger.taxes_owed = rows[i].owed;
        EXPECT_EQ(0, memcmp(&tp_world, &g_world, sizeof tp_world));
        EXPECT_EQ(0, memcmp(&tp_party, &g_party, sizeof tp_party));
        EXPECT_EQ(0, memcmp(&tp_sf3, &g_sf3, sizeof tp_sf3));
        BOX_END();
    }
}

// TP-3 (F-7): CANCEL ('C') with owed 100: confiscated, the debt kept.
UTEST(port, TP_3_cancel)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tp_begin("tp3", 100, 1000));
    at_key(1, SC_C);
    at_key(2, SC_ENTER);
    safety_keys();
    taxes_pay(30);
    EXPECT_TRUE(tp_is(BOX_CONFISCATED, 100, 0, 0));
    BOX_END();
}

// TP-4 (F-7; GD:RL-1, §13): owed 100, gold 1000, typed: 0, -5 and 1 (1 %) and 39 confiscate; 40
// pays 40 ("YOU NOW OWE 60 GP TAXES.", gold 960); 100 pays; 150 is capped at the debt and pays.
UTEST(port, TP_4_typed)
{
    SANDBOX_CASE();
    static const struct {
        const char *text, *box;
        int32_t owed, gold;
        int crg;
    } rows[7] = {{"0", BOX_CONFISCATED, 100, 0, 0},
                 {"-5", BOX_CONFISCATED, 100, 0, 0},
                 {"1", BOX_CONFISCATED, 100, 0, 0},
                 {"39", BOX_CONFISCATED, 100, 0, 0},
                 {"40", "box: YOU NOW OWE 60 GP TAXES.", 60, 960, 1},
                 {"100", BOX_THANKS, 0, 900, 1},
                 {"150", BOX_THANKS, 0, 900, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tp_begin("tp4", 100, 1000));
        int step = typed(1, rows[i].text);
        at_key(step, SC_ENTER);
        safety_keys();
        taxes_pay(30);
        if (!tp_is(rows[i].box, rows[i].owed, rows[i].gold, rows[i].crg)) {
            fprintf(stderr, "TP-4: \"%s\"\n", rows[i].text);
            EXPECT_TRUE(false);
        }
        BOX_END();
    }
}

// TP-5 (F-7): owed 100: typed 100 with gold 39 is capped at 39 (39 %): confiscated, gold 0; with
// gold 40: 40 paid, owed 60, gold 0. The untouched box's ESC (esc 30) with gold 0 (prefill "0")
// and -5: confiscated.
UTEST(port, TP_5_gold_caps)
{
    SANDBOX_CASE();
    static const struct {
        const char *text, *box;
        int32_t gold, owed, gold_after;
        int crg;
    } rows[4] = {{"100", BOX_CONFISCATED, 39, 100, 0, 0},
                 {"100", "box: YOU NOW OWE 60 GP TAXES.", 40, 60, 0, 1},
                 {NULL, BOX_CONFISCATED, 0, 100, 0, 0},
                 {NULL, BOX_CONFISCATED, -5, 100, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tp_begin("tp5", 100, rows[i].gold));
        int step = 1;
        if (rows[i].text != NULL) {
            step = typed(1, rows[i].text);
        } else {
            at_key(step++, SC_ESC);
        }
        at_key(step, SC_ENTER);
        safety_keys();
        taxes_pay(30);
        EXPECT_TRUE(tp_is(rows[i].box, rows[i].owed, rows[i].gold_after, rows[i].crg));
        BOX_END();
    }
}

// TP-6 (F-7): the untouched box's ESC (esc 30): owed 70000 with gold 100000 pays 70000 (the prompt
// "YOU OWE 70000 GP TAXES, PAY?" left in g_sprintf_buf), with gold 50000 pays 50000 ("YOU NOW OWE
// 20000 GP TAXES." left there), with gold 70000 pays all; owed 30000 with gold 40000 (a low word
// above 7FFFh: the compare is signed 32) pays 30000, gold 10000.
UTEST(port, TP_6_long_values)
{
    SANDBOX_CASE();
    static const struct {
        int32_t owed, gold;
        const char *box;
        int32_t owed_after, gold_after;
        const char *buf;
    } rows[4] = {
        {70000, 100000, BOX_THANKS, 0, 30000, "YOU OWE 70000 GP TAXES, PAY?"},
        {70000, 50000, "box: YOU NOW OWE 20000 GP TAXES.", 20000, 0, "YOU NOW OWE 20000 GP TAXES."},
        {70000, 70000, BOX_THANKS, 0, 0, "YOU OWE 70000 GP TAXES, PAY?"},
        {30000, 40000, BOX_THANKS, 0, 10000, "YOU OWE 30000 GP TAXES, PAY?"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tp_begin("tp6", rows[i].owed, rows[i].gold));
        at_key(1, SC_ESC);
        at_key(2, SC_ENTER);
        safety_keys();
        taxes_pay(30);
        EXPECT_TRUE(tp_is(rows[i].box, rows[i].owed_after, rows[i].gold_after, 1));
        EXPECT_STREQ(rows[i].buf, g_sprintf_buf);
        BOX_END();
    }
}

// TP-7 (F-7, C-5): owed and gold 30,000,000, ESC (esc 30): 30,000,000 x 100 wraps negative in 32
// bits, under 40 %: confiscated (a 64-bit product would pay).
UTEST(port, TP_7_percent_wraps)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tp_begin("tp7", 30000000, 30000000));
    at_key(1, SC_ESC);
    at_key(2, SC_ENTER);
    safety_keys();
    taxes_pay(30);
    EXPECT_TRUE(tp_is(BOX_CONFISCATED, 30000000, 0, 0));
    BOX_END();
}

// [DR-1.0.1 #268] ---------------------------------------------------------------- TA: taxes_assess

// The TAXES box's values as the test expects them.
typedef struct TaWant {
    int32_t moorage, air, cargo, interest, fresh, owed;
} TaWant;

static DRAWBUF *ref;

// One of the box's rows on ref: the label at B5h in 20h, "%ld GP" at x in 0Fh.
static void ref_row(int16_t y, const char *label, int16_t x, int32_t value)
{
    char text[32];
    text_draw_shadowed(0xB5, y, 0x20, label);
    snprintf(text, sizeof text, "%ld GP", (long)value);
    text_draw_shadowed(x, y, 0x0F, text);
}

// The TAXES box drawn on ref (fresh, the pattern) by the engine's calls with F-9's places, colours
// and texts: the panel redrawn, the raised panel, MANIFEST's controls coloured 20h and moved by
// (B0h, 17h), the title, the nonzero rows, the totals, the two closing lines.
static bool ref_taxes(const TaWant *w)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    if (ref == NULL) {
        return false;
    }
    fill_spat(ref);
    drawbuf_select(ref);
    button_panel_redraw();
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = 0xB2;
    panel.y = 0x19;
    panel.w = 0x87;
    panel.h = 0x74;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
    GADGET *list = btn_load("manifest");
    for (GADGET *g = list; g != NULL; g = g->next) {
        ((GUI_BUTTON *)g->data)->color = 0x20;
        g->x = (int16_t)(g->x + 0xB0);
        g->y = (int16_t)(g->y + 0x17);
    }
    gui_draw_controls(list);
    gui_controls_free(list);
    gui_draw_title(0x82, 0xB1, 0x1B, "TAXES");
    int16_t y = 0x1B;
    if (w->moorage != 0) {
        y = (int16_t)(y + 8);
        ref_row(y, "MOORAGE TAX:", 0xF1, w->moorage);
    }
    if (w->air != 0) {
        y = (int16_t)(y + 8);
        ref_row(y, "AIR TAX:", 0xDC, w->air);
    }
    if (w->cargo != 0) {
        y = (int16_t)(y + 8);
        ref_row(y, "CARGO TAX:", 0xE6, w->cargo);
    }
    if (w->interest != 0) {
        y = (int16_t)(y + 8);
        ref_row(y, "INTEREST:", 0xE6, w->interest);
    }
    y = (int16_t)(y + 8);
    ref_row(y, "TOTAL NEW TAX:", 0xF8, w->fresh);
    y = (int16_t)(y + 8);
    ref_row(y, "TOTAL TAX:", 0xE4, w->owed);
    y = (int16_t)(y + 16);
    text_draw_shadowed(0xB5, y, 0x20, "PLEASE PAY AT THE");
    y = (int16_t)(y + 8);
    text_draw_shadowed(0xB5, y, 0x20, "GOVERNMENT BUILDING.");
    drawbuf_select(tgt);
    return true;
}

// got's rectangle equal to ref's, the first difference on stderr.
static bool region_equal(const uint8_t *got, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (got[y * W + x] != ref->bits[y * W + x]) {
                fprintf(stderr, "(%d, %d) is %02Xh, want %02Xh\n", x, y, got[y * W + x],
                        ref->bits[y * W + x]);
                return false;
            }
        }
    }
    return true;
}

// The box's area, (B0h, 17h)-(13Ch, 8Dh), at the step-1 snapshot equal to the reference of w.
static bool ta_box_is(const TaWant *w)
{
    bool ok = snaps[0].taken && ref_taxes(w) && region_equal(snaps[0].pic, 0xB0, 0x17, 0x13C, 0x8D);
    if (ref != NULL) {
        drawbuf_free(ref);
        ref = NULL;
    }
    return ok;
}

// One assessment with its box: a snapshot at step 1, ESC at step 2; the debt after it, no erase
// record, the blocks freed, the box's area w's.
static void ta_run(int *utest_result, const TaWant *w)
{
    snap_n = 0;
    memset(snaps, 0, sizeof snaps);
    at_call(1, snap);
    at_key(2, SC_ESC);
    safety_keys();
    taxes_assess();
    EXPECT_EQ(N(w->owed), N(g_sf3.port_ledger.taxes_owed));
    EXPECT_FALSE(returned_before(2));
    EXPECT_TRUE(returned_before(4));
    EXPECT_EQ(N(0), N(snaps[0].n_erase));
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_TRUE(ta_box_is(w));
    sandbox_end(utest_result, 0);
}

#define TA_RUN(w) ta_run(utest_result, (w))

// The TA start: the sandbox with the ledger's three taxes and debt and our ship's tonnage.
static bool ta_begin(const char *leaf, int16_t moorage, int16_t air, int16_t cargo, int32_t owed,
                     int16_t tonnage)
{
    if (!sandbox_begin(leaf)) {
        return false;
    }
    ROL *l = &g_sf3.port_ledger;
    l->moorage_tax = moorage;
    l->air_tax = air;
    l->cargo_tax = cargo;
    l->taxes_owed = owed;
    g_world.game.ship.tonnage = tonnage;
    return true;
}

// A hold whose value is above 51000 (4000 of id 2 at 60000), DEFAULT.CRG rewritten; its value by
// the test's own ship_assets_value.
static int32_t hold_rich(void)
{
    CARGO c = hold_record();
    c.id = 2;
    c.price = 60000;
    cargo_file_save(&c, "default.crg", 1);
    return ship_assets_value(&g_world);
}

// TA-1 (F-8): owed 0 and no tax: no box, nothing drawn, no observation, owed 0.
UTEST(port, TA_1_nothing)
{
    SANDBOX_CASE();
    ASSERT_TRUE(ta_begin("ta1", 0, 0, 0, 0, 40));
    static uint8_t before[W * H];
    memcpy(before, tgt->bits, sizeof before);
    taxes_assess();
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.taxes_owed));
    EXPECT_EQ(0, memcmp(before, tgt->bits, sizeof before));
    EXPECT_FALSE(opened);
    EXPECT_EQ(N(0), N(log_n));
    BOX_END();
}

// TA-2 (F-8, F-9; P4.11's Waterdeep): moorage 200, air 6 x tonnage 40, cargo 0, owed 3660: owed
// 4466; the box: MOORAGE 200, AIR 240, INTEREST 366, TOTAL NEW 806, TOTAL 4466, EXIT at (227,
// 127) coloured 20h; a click on EXIT leaves, the chain freed.
UTEST(port, TA_2_waterdeep)
{
    SANDBOX_CASE();
    ASSERT_TRUE(ta_begin("ta2", 200, 6, 0, 3660, 40));
    snap_n = 0;
    memset(snaps, 0, sizeof snaps);
    at_call(1, snap);
    at_mouse(2 * STEP, 0, true, 227 + 20, 127 + 6);
    at_mouse(2 * STEP + STEP / 2, 0, false, 227 + 20, 127 + 6);
    safety_keys();
    taxes_assess();
    EXPECT_EQ(N(4466), N(g_sf3.port_ledger.taxes_owed));
    EXPECT_FALSE(returned_before(2));
    EXPECT_TRUE(returned_before(4));
    EXPECT_EQ(N(0), N(snaps[0].n_erase));
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    TaWant w = {200, 240, 0, 366, 806, 4466};
    EXPECT_TRUE(ta_box_is(&w));
    // EXIT's place in MANIFEST.BTN, (51, 104) 40 x 12, moved by (B0h, 17h).
    int16_t x = 0;
    int16_t y = 0;
    ASSERT_TRUE(btn_centre("manifest", 0x14, &x, &y));
    EXPECT_EQ(N(51 + 20), N(x));
    EXPECT_EQ(N(104 + 6), N(y));
    SANDBOX_END(0);
}

// TA-3 (F-8): owed 9, no tax: TOTAL NEW 0, TOTAL 9, no INTEREST row (9 / 10 is 0); owed 10:
// INTEREST 1 in row 1, TOTAL NEW 1, TOTAL 11.
UTEST(port, TA_3_interest)
{
    SANDBOX_CASE();
    ASSERT_TRUE(ta_begin("ta3", 0, 0, 0, 9, 40));
    TaWant nine = {0, 0, 0, 0, 0, 9};
    TA_RUN(&nine);
    ASSERT_TRUE(ta_begin("ta3", 0, 0, 0, 10, 40));
    TaWant ten = {0, 0, 0, 1, 1, 11};
    TA_RUN(&ten);
}

// TA-4 (F-8): cargo_tax 3, moorage 1: the sandbox hold (assets 1000, below 50000: 0): owed 1, no
// CARGO row; a hold of value V >= 51000: owed 1 + 3 x ((V - 50000) / 1000), its CARGO row.
UTEST(port, TA_4_cargo)
{
    SANDBOX_CASE();
    ASSERT_TRUE(ta_begin("ta4", 1, 0, 3, 0, 40));
    EXPECT_EQ(N(1000), N(ship_assets_value(&g_world)));
    TaWant poor = {1, 0, 0, 0, 1, 1};
    TA_RUN(&poor);
    ASSERT_TRUE(ta_begin("ta4", 1, 0, 3, 0, 40));
    int32_t v = hold_rich();
    ASSERT_GE(N(v), N(51000));
    int32_t c = 3 * ((v - 50000) / 1000);
    TaWant rich = {1, 0, c, 0, 1 + c, 1 + c};
    TA_RUN(&rich);
}

// TA-5 (F-8): the 16-bit air: tonnage 1 x 32767 is 32767; tonnage 2 x 16384 is -32768.
UTEST(port, TA_5_air_word)
{
    SANDBOX_CASE();
    ASSERT_TRUE(ta_begin("ta5", 0, 32767, 0, 0, 1));
    TaWant top = {0, 32767, 0, 0, 32767, 32767};
    TA_RUN(&top);
    ASSERT_TRUE(ta_begin("ta5", 0, 16384, 0, 0, 2));
    TaWant wrap = {0, -32768, 0, 0, -32768, -32768};
    TA_RUN(&wrap);
}

static bool ta6_open;
static void ta6_mark(void) { ta6_open = true; }

// TA-6 (F-9, F-10): in the box (moorage 1), 'A' at step 1 dispatches nothing that leaves (still
// open at step 3); then ESC, a right release or 'X' (EXIT's hotkey) at step 4 leaves; a click
// outside at step 4 stays (open at step 6) and EXIT clicked at step 7 leaves.
UTEST(port, TA_6_leaving)
{
    SANDBOX_CASE();
    for (int row = 0; row < 4; row++) {
        ASSERT_TRUE(ta_begin("ta6", 1, 0, 0, 0, 40));
        ta6_open = false;
        at_key(1, SC_A);
        at_call(3, ta6_mark);
        int leave = 4;
        if (row == 0) {
            at_key(4, SC_ESC);
        } else if (row == 1) {
            at_mouse(4 * STEP, 1, false, 10, 10);
        } else if (row == 2) {
            at_key(4, SC_X);
        } else {
            at_mouse(4 * STEP, 0, true, 10, 150);
            at_mouse(4 * STEP + STEP / 2, 0, false, 10, 150);
            at_call(6, ta6_mark);
            at_mouse(7 * STEP, 0, true, 227 + 20, 127 + 6);
            at_mouse(7 * STEP + STEP / 2, 0, false, 227 + 20, 127 + 6);
            leave = 7;
        }
        safety_keys();
        taxes_assess();
        EXPECT_TRUE(ta6_open);
        EXPECT_FALSE(returned_before(leave));
        EXPECT_TRUE(returned_before(leave + 2));
        EXPECT_EQ(N(1), N(g_sf3.port_ledger.taxes_owed));
        BOX_END();
    }
}

// TA-7 (F-9): each tax alone in row 1 at its value column: moorage 1 (F1h), air 1 (DCh), cargo
// (E6h) from the rich hold.
UTEST(port, TA_7_alone)
{
    SANDBOX_CASE();
    ASSERT_TRUE(ta_begin("ta7", 1, 0, 0, 0, 40));
    TaWant moorage = {1, 0, 0, 0, 1, 1};
    TA_RUN(&moorage);
    ASSERT_TRUE(ta_begin("ta7", 0, 1, 0, 0, 1));
    TaWant air = {0, 1, 0, 0, 1, 1};
    TA_RUN(&air);
    ASSERT_TRUE(ta_begin("ta7", 0, 0, 1, 0, 40));
    int32_t c = (hold_rich() - 50000) / 1000;
    TaWant cargo = {0, 0, c, 0, c, c};
    TA_RUN(&cargo);
}

// TA-8 (F-9's walk): a scratch installation whose MANIFEST.BTN is the shipped one's control (ART/)
// twice, the
// second's id 21 and place (+50, +50), and OPSF.MSH: both controls coloured 20h and moved by (B0h,
// 17h), the second at (277, 177) (the walk's last element), against the reference drawn from the
// same file.
static bool ta8_files(const char *root)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/ART/MANIFEST.BTN", game_dir());
    size_t n = 0;
    uint8_t *btn = host_load_file(path, &n);
    snprintf(path, sizeof path, "%s/ART/OPSF.MSH", game_dir());
    size_t m = 0;
    uint8_t *opsf = host_load_file(path, &m);
    bool ok = btn != NULL && opsf != NULL && n == 69 && n <= 128;
    uint8_t two[256];
    if (ok) {
        memcpy(two, btn, n);
        memcpy(two + n, btn, n);
        two[n] = 21;
        two[n + 1] = 0;
        int16_t x = (int16_t)(btn[4] | btn[5] << 8);
        int16_t y = (int16_t)(btn[6] | btn[7] << 8);
        two[n + 4] = (uint8_t)(x + 50);
        two[n + 5] = (uint8_t)((x + 50) >> 8);
        two[n + 6] = (uint8_t)(y + 50);
        two[n + 7] = (uint8_t)((y + 50) >> 8);
        snprintf(path, sizeof path, "%s/MANIFEST.BTN", root);
        ok = host_save_file(path, two, 2 * n);
        snprintf(path, sizeof path, "%s/OPSF.MSH", root);
        ok = ok && host_save_file(path, opsf, m);
    }
    host_free(btn);
    host_free(opsf);
    return ok;
}

UTEST(port, TA_8_two_controls)
{
    SANDBOX_CASE();
    ASSERT_TRUE(ta_begin("ta8", 1, 0, 0, 0, 40));
    char root[1024];
    snprintf(root, sizeof root, "%s/ta8_install", SJPORT_TEST_SCRATCH);
    ASSERT_TRUE(host_remove_tree(root) && host_make_dirs(root));
    ASSERT_TRUE(ta8_files(root));
    ASSERT_TRUE(content_set_installation(root));
    int16_t x = 0;
    int16_t y = 0;
    ASSERT_TRUE(btn_centre("manifest", 21, &x, &y));
    EXPECT_EQ(N(101 + 20), N(x));
    EXPECT_EQ(N(154 + 6), N(y));
    ASSERT_EQ(2, btn_count("manifest"));
    live_before = mem_test_live();
    snap_n = 0;
    memset(snaps, 0, sizeof snaps);
    at_call(1, snap);
    at_key(2, SC_ESC);
    safety_keys();
    taxes_assess();
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    TaWant w = {1, 0, 0, 0, 1, 1};
    bool ok = snaps[0].taken && ref_taxes(&w) &&
              region_equal(snaps[0].pic, 0xB0, 0x17, 0x13C, 0x8D) &&
              region_equal(snaps[0].pic, 277, 177, 277 + 39, 177 + 11);
    // The second control is drawn: its area differs from the panel's.
    bool drawn = false;
    if (ref != NULL) {
        for (int yy = 177; yy < 177 + 12; yy++) {
            for (int xx = 277; xx < 277 + 40; xx++) {
                drawn = drawn || ref->bits[yy * W + xx] != spat(xx, yy);
            }
        }
        drawbuf_free(ref);
        ref = NULL;
    }
    EXPECT_TRUE(ok);
    EXPECT_TRUE(drawn);
    ASSERT_TRUE(content_set_installation(game_dir()));
    SANDBOX_END(0);
}

// [DR-1.0.1 #288] TA-9 (F-9; CP_268 D-1): the box (moorage 1) hides the cursor first and shows it
// after its present: with a mouse and the cursor hidden once, the count is 1 after the box (the
// audit's DEL-672e6408, no hide, leaves 0).
UTEST(port, TA_9_cursor_hidden)
{
    SANDBOX_CASE();
    ASSERT_TRUE(ta_begin("ta9", 1, 0, 0, 0, 40));
    at_key(2, SC_ESC);
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    safety_keys();
    taxes_assess();
    int16_t hidden = g_mouse_hide_count;
    g_mouse_present = 0;
    g_mouse_hide_count = 0;
    EXPECT_EQ(N(1), N(g_sf3.port_ledger.taxes_owed));
    EXPECT_EQ(N(1), N(hidden));
    BOX_END();
}

// [DR-1.0.1 #268] -------------------------------------------------------------- CW: crew_wages_pay

// DEFAULT.CRW in the current game: the count word, n zeroed 20Ch records with hit points hps[i]
// at +8, then extra bytes of a cut record.
static bool crw_put(uint16_t count, const int16_t *hps, int n, int extra)
{
    enum { REC = 0x20C, MAX = 112 };
    static uint8_t bytes[2 + REC * MAX];
    if (n > MAX - 1) {
        return false;
    }
    memset(bytes, 0, sizeof bytes);
    bytes[0] = (uint8_t)count;
    bytes[1] = (uint8_t)(count >> 8);
    for (int i = 0; i < n; i++) {
        bytes[2 + i * REC + 8] = (uint8_t)hps[i];
        bytes[2 + i * REC + 9] = (uint8_t)((uint16_t)hps[i] >> 8);
    }
    char path[1100];
    snprintf(path, sizeof path, "%s/DEFAULT.CRW", cur_dir);
    return host_save_file(path, bytes, (size_t)2 + (size_t)REC * (size_t)n + (size_t)extra);
}

// n records at hit points 1, the count word n.
static bool crw_living(int n)
{
    static int16_t hps[111];
    for (int i = 0; i < n; i++) {
        hps[i] = 1;
    }
    return crw_put((uint16_t)n, hps, n, 0);
}

// The CW start: the sandbox, sc sailors, the wages date days before today, the gold, prestige 10,
// NORMAL; our ship with its party, helm 2 and the helmsman's level 16 (speed 8), maneuver base 3.
// [DR-1.0.1 #281] DEFAULT.CRW of sc living records for 1 <= sc <= 111, none otherwise (CP_281 §4
// PT-3).
static bool cw_begin(const char *leaf, int16_t sc, int16_t days, int32_t gold)
{
    if (!sandbox_begin(leaf)) {
        return false;
    }
    end_seed_set = false;                          // [DR-1.0.1 #281]
    if (sc >= 1 && sc <= 111 && !crw_living(sc)) { // [DR-1.0.1 #281]
        return false;
    }
    g_party.sailor_count = sc;
    g_world.game.wages_year = YEAR;
    g_world.game.wages_day = (int16_t)(DAY - days);
    g_party.crew[0].gold = gold;
    g_party.crew[0].prestige = 10;
    g_prefs.difficulty = 1;
    SHIP *ship = &g_world.game.ship;
    ship->party = 1;
    ship->helm = 2;
    ship->maneuver_base = 3;
    g_party.position_level[2] = 16;
    return true;
}

// The wages call's outcome.
typedef struct CwWant {
    int16_t result;
    int32_t gold;
    int8_t prestige;
    bool dated; // the wages date today, else kept
} CwWant;

static int16_t cw_result;
static int16_t cw_year, cw_day; // the wages date before the call

static void cw_call(void)
{
    cw_year = g_world.game.wages_year;
    cw_day = g_world.game.wages_day;
    cw_result = crew_wages_pay();
}

static bool cw_is(const CwWant *w)
{
    bool dated = g_world.game.wages_year == YEAR && g_world.game.wages_day == DAY;
    bool kept = g_world.game.wages_year == cw_year && g_world.game.wages_day == cw_day;
    bool ok = cw_result == w->result && g_party.crew[0].gold == w->gold &&
              g_party.crew[0].prestige == w->prestige && (w->dated ? dated : kept);
    if (!ok) {
        fprintf(stderr, "result %d gold %ld prestige %d date (%d, %d); want %d, %ld, %d, %s\n",
                cw_result, (long)g_party.crew[0].gold, g_party.crew[0].prestige,
                g_world.game.wages_year, g_world.game.wages_day, w->result, (long)w->gold,
                w->prestige, w->dated ? "today" : "kept");
        log_dump();
    }
    return ok;
}

// The leaves' box of n.
static const char *leaves_box(int n, char *buf, size_t size)
{
    snprintf(buf, size, "box: %d OF YOUR CREW LEAVES FOR LACK OF PAY.", n);
    return buf;
}

// [DR-1.0.1 #281] DEFAULT.CRW's count word in the current game, -32768 without two bytes.
static int crw_word(void)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/DEFAULT.CRW", cur_dir);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    int word = got != NULL && n >= 2 ? (int16_t)(got[0] | got[1] << 8) : -32768;
    host_free(got);
    return word;
}

// [DR-1.0.1 #281] The stream after crew_sailors_change joins count sailors from SEED (CP_281 F-3):
// MONSTERS.CHR's record 1 at level 1, then for each a d100 for the gender, the captain's level / 3
// (at least 1) and char_roll on the previous one's bytes.
static uint32_t ref_sailors(int16_t count)
{
    BorlandRand r = {SEED};
    CHARACTER ch;
    memset(&ch, 0, sizeof ch);
    monster_read(0, &ch);
    ch.level = 1;
    ch.icon = 13;
    for (int16_t i = 0; i < count; i++) {
        ch.gender = (int32_t)brand_rand(&r) * 100 / 0x8000 >= 90 ? 1 : 0;
        ch.level = (uint8_t)(g_party.crew[0].level / 3);
        if (ch.level == 0) {
            ch.level = 1;
        }
        char_roll(&ch, &r);
    }
    return r.seed;
}

// The log a short pay with n leaving gives: its box alone ([DR-1.0.1 #281] the call is ported);
// DEFAULT.CRW's word and sailor_count both sailors; the stream, which box_end checks, the joined
// sailors' (CP_281 §4 PT-3).
static bool leaves_logged(int n, int16_t sailors, int16_t joined)
{
    char box[LOG_NAME];
    const char *want[1] = {leaves_box(n, box, sizeof box)};
    bool ok = log_is(want, 1);
    int word = crw_word();
    if (word != sailors || g_party.sailor_count != sailors) {
        fprintf(stderr, "want %d sailors: the word %d, sailor_count %d\n", sailors, word,
                g_party.sailor_count);
        ok = false;
    }
    end_seed = ref_sailors(joined);
    end_seed_set = true;
    return ok;
}

// CW-1 (F-1): no sailors, prestige -120: 1 at once, no box, the prestige, the gold and the date
// kept.
UTEST(port, CW_1_no_sailors)
{
    SANDBOX_CASE();
    ASSERT_TRUE(cw_begin("cw1", 0, 30, 1000));
    g_party.crew[0].prestige = -120;
    cw_call();
    CwWant w = {1, 1000, -120, false};
    EXPECT_TRUE(cw_is(&w));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_FALSE(opened);
    BOX_END();
}

// CW-2 (F-2, F-3): 10 sailors, gold 1000, days 7, 8 and 9: wages 10 (9 floored at 10), 10 and 12
// in the prompt left in g_sprintf_buf; Enter pays them: the full pay's box, the date today, 1.
UTEST(port, CW_2_wages)
{
    SANDBOX_CASE();
    static const struct {
        int16_t days;
        int32_t wages;
    } rows[3] = {{7, 10}, {8, 10}, {9, 12}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(cw_begin("cw2", 10, rows[i].days, 1000));
        at_key(1, SC_ENTER);
        at_key(2, SC_ENTER);
        safety_keys();
        cw_call();
        char prompt[64];
        snprintf(prompt, sizeof prompt, "CREW WAGES ARE %ld GP, HOW MUCH DO YOU PAY?",
                 (long)rows[i].wages);
        EXPECT_STREQ(prompt, g_sprintf_buf);
        static const char *const want[1] = {BOX_PAID};
        EXPECT_TRUE(LOG_IS(want));
        CwWant w = {1, 1000 - rows[i].wages, 10, true};
        EXPECT_TRUE(cw_is(&w));
        BOX_END();
    }
}

// CW-3 (F-4; GD:RL-5, TA:§4.1): 10 sailors, days 30: the untouched box's ESC (its 0) and CANCEL
// ('C') return 0, the gold and the date kept, no box; the prestige clamped from -111 to -110, -110
// kept.
UTEST(port, CW_3_refused)
{
    SANDBOX_CASE();
    static const struct {
        uint8_t key;
        int8_t prestige, after;
    } rows[3] = {{SC_ESC, -111, -110}, {SC_C, -110, -110}, {SC_ESC, -110, -110}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(cw_begin("cw3", 10, 30, 1000));
        g_party.crew[0].prestige = rows[i].prestige;
        at_key(1, rows[i].key);
        safety_keys();
        cw_call();
        CwWant w = {0, 1000, rows[i].after, false};
        EXPECT_TRUE(cw_is(&w));
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_FALSE(returned_before(1));
        EXPECT_TRUE(returned_before(3));
        BOX_END();
    }
}

// CW-4 (F-4): 10 sailors, days 30 (wages 40), gold 1000, typed: 20 (5 leave), 0 and -1 (10), 36
// (1), 37 and 39 (0: no box, no call), 40 (full); each short pay prestige 9, the gold less the
// amount, the date today, 1. [DR-1.0.1 #281] The sailors left 5, 0, 0 and 9 (CP_281 §4 PT-3).
UTEST(port, CW_4_typed)
{
    SANDBOX_CASE();
    static const struct {
        const char *text;
        int32_t paid;
        int n;
        bool full;
    } rows[7] = {{"20", 20, 5, false}, {"0", 0, 10, false},  {"-1", 0, 10, false},
                 {"36", 36, 1, false}, {"37", 37, 0, false}, {"39", 39, 0, false},
                 {"40", 40, 0, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(cw_begin("cw4", 10, 30, 1000));
        int step = typed(1, rows[i].text);
        at_key(step, SC_ENTER);
        safety_keys();
        cw_call();
        bool ok = true;
        if (rows[i].full) {
            static const char *const want[1] = {BOX_PAID};
            ok = LOG_IS(want);
        } else if (rows[i].n != 0) {
            ok = leaves_logged(rows[i].n, (int16_t)(10 - rows[i].n), 0); // [DR-1.0.1 #281]
        } else {
            ok = log_n == 0;
        }
        CwWant w = {1, 1000 - rows[i].paid, rows[i].full ? 10 : 9, true};
        ok = cw_is(&w) && ok;
        if (!ok) {
            fprintf(stderr, "CW-4: \"%s\"\n", rows[i].text);
        }
        EXPECT_TRUE(ok);
        BOX_END();
    }
}

// CW-5 (F-3): the prefill: wages 12 (days 9) with gold 12: Enter pays 12 in full; with gold 11:
// 11, short ((10 x 9) / 100 is 0: no box).
UTEST(port, CW_5_prefill)
{
    SANDBOX_CASE();
    ASSERT_TRUE(cw_begin("cw5", 10, 9, 12));
    at_key(1, SC_ENTER);
    at_key(2, SC_ENTER);
    safety_keys();
    cw_call();
    static const char *const want[1] = {BOX_PAID};
    EXPECT_TRUE(LOG_IS(want));
    CwWant full = {1, 0, 10, true};
    EXPECT_TRUE(cw_is(&full));
    BOX_END();

    ASSERT_TRUE(cw_begin("cw5", 10, 9, 11));
    at_key(1, SC_ENTER);
    safety_keys();
    cw_call();
    EXPECT_EQ(N(0), N(log_n));
    CwWant shorted = {1, 0, 9, true};
    EXPECT_TRUE(cw_is(&shorted));
    BOX_END();
}

// CW-6 (F-4): a short pay with 5 leaving (typed 20 of 40), EASY (0) and NORMAL (1), the helmsman's
// level giving speed 7, 8, 3, 2 and 1: the speed and the maneuver the reference's
// (ship_speed_update and ship_crew_update on copies, penalty 0), EASY's speed at least 8 and its
// maneuver 0; reverse_speed_max the speed up to 2. [DR-1.0.1 #281] The reference on copies taken
// after the call, their speed and maneuver reset, since crew_sailors_change's split now moves the
// sailing crew (CP_281 §4 PT-3).
static World cw6_world;
static PARTY cw6_party;

UTEST(port, CW_6_ship)
{
    SANDBOX_CASE();
    static const uint8_t speeds[5] = {7, 8, 3, 2, 1};
    for (int16_t diff = 0; diff < 2; diff++) {
        for (size_t i = 0; i < COUNT(speeds); i++) {
            ASSERT_TRUE(cw_begin("cw6", 10, 30, 1000));
            g_prefs.difficulty = diff;
            g_party.position_level[2] = (uint8_t)(2 * speeds[i]);
            g_world.game.ship.speed = 99;
            g_world.game.ship.maneuver = 99;
            int step = typed(1, "20");
            at_key(step, SC_ENTER);
            safety_keys();
            cw_call();
            EXPECT_TRUE(leaves_logged(5, 5, 0)); // [DR-1.0.1 #281]
            // [DR-1.0.1 #281] The reference after the call (CP_281 §4 PT-3).
            memcpy(&cw6_world, &g_world, sizeof cw6_world);
            memcpy(&cw6_party, &g_party, sizeof cw6_party);
            BorlandRand r = g_rand;
            SHIP *ref_ship = &cw6_world.game.ship;
            ref_ship->speed = 99;
            ref_ship->maneuver = 99;
            ship_speed_update(&cw6_party, ref_ship, 0, &r);
            EXPECT_EQ(N(speeds[i]), N(ref_ship->speed));
            ship_crew_update(&cw6_world, &cw6_party, ref_ship, 0);
            uint8_t want_speed = diff == 0 && ref_ship->speed < 8 ? 8 : ref_ship->speed;
            uint8_t want_maneuver = diff == 0 ? 0 : ref_ship->maneuver;
            int16_t want_reverse = want_speed > 2 ? 2 : want_speed;
            EXPECT_EQ(N(want_speed), N(g_world.game.ship.speed));
            EXPECT_EQ(N(want_maneuver), N(g_world.game.ship.maneuver));
            EXPECT_EQ(N(want_reverse), N(g_world.dgroup.reverse_speed_max));
            EXPECT_EQ(N(r.seed), N(g_rand.seed));
            BOX_END();
        }
    }
    // The literals: EASY 7 -> 8; NORMAL 3 and 2 -> reverse 2, 1 -> 1, maneuver 3.
    ASSERT_TRUE(cw_begin("cw6", 10, 30, 1000));
    g_prefs.difficulty = 0;
    g_party.position_level[2] = 14;
    int step = typed(1, "20");
    at_key(step, SC_ENTER);
    safety_keys();
    cw_call();
    EXPECT_EQ(N(8), N(g_world.game.ship.speed));
    EXPECT_EQ(N(0), N(g_world.game.ship.maneuver));
    EXPECT_EQ(N(2), N(g_world.dgroup.reverse_speed_max));
    BOX_END();
    ASSERT_TRUE(cw_begin("cw6", 10, 30, 1000));
    g_party.position_level[2] = 2;
    step = typed(1, "20");
    at_key(step, SC_ENTER);
    safety_keys();
    cw_call();
    EXPECT_EQ(N(1), N(g_world.game.ship.speed));
    EXPECT_EQ(N(3), N(g_world.game.ship.maneuver));
    EXPECT_EQ(N(1), N(g_world.dgroup.reverse_speed_max));
    BOX_END();
}

// CW-7 (F-4, F-13): a short pay (typed 20) with prestige -128: the byte wraps to 127, which the
// clamp keeps; with -109: -110.
UTEST(port, CW_7_prestige)
{
    SANDBOX_CASE();
    static const int8_t rows[2][2] = {{-128, 127}, {-109, -110}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(cw_begin("cw7", 10, 30, 1000));
        g_party.crew[0].prestige = rows[i][0];
        int step = typed(1, "20");
        at_key(step, SC_ENTER);
        safety_keys();
        cw_call();
        CwWant w = {1, 980, rows[i][1], true};
        EXPECT_TRUE(cw_is(&w));
        BOX_END();
    }
}

// CW-8 (F-2): the days in 16 bits: a wages date 179 years and 204 days back is 3 days (wages 40,
// floored at 100 sailors); 30000 sailors over 30000 days: the 32-bit product wraps, the wages the
// floor, 30000.
UTEST(port, CW_8_wraps)
{
    SANDBOX_CASE();
    static const struct {
        int16_t sc, years, days;
        int32_t gold, wages;
    } rows[2] = {{100, 179, 204, 1000, 100}, {30000, 82, 70, 100000, 30000}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(cw_begin("cw8", rows[i].sc, 0, rows[i].gold));
        g_world.game.wages_year = (int16_t)(YEAR - rows[i].years);
        g_world.game.wages_day = (int16_t)(DAY - rows[i].days);
        at_key(1, SC_ENTER);
        at_key(2, SC_ENTER);
        safety_keys();
        cw_call();
        char prompt[64];
        snprintf(prompt, sizeof prompt, "CREW WAGES ARE %ld GP, HOW MUCH DO YOU PAY?",
                 (long)rows[i].wages);
        EXPECT_STREQ(prompt, g_sprintf_buf);
        CwWant w = {1, rows[i].gold - rows[i].wages, 10, true};
        EXPECT_TRUE(cw_is(&w));
        BOX_END();
    }
}

// CW-9 (F-2, F-13): -15 sailors, days 10, gold 1000: wages -20 floored at -15; Enter: the amount
// (0, then -15) equals the wages: full, gold 1015.
UTEST(port, CW_9_negative_sailors)
{
    SANDBOX_CASE();
    ASSERT_TRUE(cw_begin("cw9", -15, 10, 1000));
    at_key(1, SC_ENTER);
    at_key(2, SC_ENTER);
    safety_keys();
    cw_call();
    EXPECT_STREQ("CREW WAGES ARE -15 GP, HOW MUCH DO YOU PAY?", g_sprintf_buf);
    static const char *const want[1] = {BOX_PAID};
    EXPECT_TRUE(LOG_IS(want));
    CwWant w = {1, 1015, 10, true};
    EXPECT_TRUE(cw_is(&w));
    BOX_END();
}

// CW-10 (GD:PD-84, GD:AC-30; F-5, D-11 (a)): wages 0 with an amount not 0 (days 0): -15 sailors
// and gold -1, -1 and -1, -15 and -100 with 50 typed: the prompt "CREW WAGES ARE 0 GP, ..." left,
// no box, no call, gold 0, a short pay (prestige 9, the date, 1), no fatal. Against: -15 sailors
// with gold 0 pays the wages of 0 in full; 1 sailor (wages 1) with gold -1 divides: 2 leave.
// [DR-1.0.1 #281] Of 1 living sailor, -1 left: the word FFFFh (GD §13; CP_281 §4 PT-3).
UTEST(port, CW_10_pd84)
{
    SANDBOX_CASE();
    static const struct {
        int16_t sc;
        int32_t gold;
        const char *text;
    } rows[3] = {{-15, -1, NULL}, {-1, -1, NULL}, {-15, -100, "50"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(cw_begin("cw10", rows[i].sc, 0, rows[i].gold));
        if (rows[i].text != NULL) {
            (void)typed(1, rows[i].text);
        } else {
            at_key(1, SC_ENTER);
        }
        safety_keys();
        cw_call();
        EXPECT_STREQ("CREW WAGES ARE 0 GP, HOW MUCH DO YOU PAY?", g_sprintf_buf);
        EXPECT_EQ(N(0), N(log_n));
        CwWant w = {1, 0, 9, true};
        EXPECT_TRUE(cw_is(&w));
        BOX_END();
    }
    ASSERT_TRUE(cw_begin("cw10", -15, 0, 0));
    at_key(1, SC_ENTER);
    at_key(2, SC_ENTER);
    safety_keys();
    cw_call();
    static const char *const want[1] = {BOX_PAID};
    EXPECT_TRUE(LOG_IS(want));
    CwWant full = {1, 0, 10, true};
    EXPECT_TRUE(cw_is(&full));
    BOX_END();

    ASSERT_TRUE(cw_begin("cw10", 1, 0, -1));
    at_key(1, SC_ENTER);
    at_key(2, SC_ENTER);
    safety_keys();
    cw_call();
    EXPECT_TRUE(leaves_logged(2, -1, 0)); // [DR-1.0.1 #281]
    CwWant two = {1, 0, 9, true};
    EXPECT_TRUE(cw_is(&two));
    BOX_END();
}

// CW-11 (GD:PD-68 at the wages, GD:AC-32; F-6, D-11 (b), D-12): 50 sailors, days 10 (wages 66),
// gold -700, Enter: n is -75 (the 16-bit product); the box shows the original's -75, then the
// call's count is 75 capped at the room: 34 living (76) 75; 35 (75) 75; 36 (74) 74; 109 (1) 1; 110
// (0) 0; 111 (-1) 0, the call made. Each short: gold 0, prestige 9, the date; the ship updated
// after (speed 8, reverse 2). [DR-1.0.1 #281] The sailors 109, 110, 110, 110, 110 and 111 (the
// 111th kept), the stream the joined ones'; no DEFAULT.CRW is X-12 (CP_281 §4 PT-3).
UTEST(port, CW_11_pd68_cap)
{
    SANDBOX_CASE();
    static const struct {
        int records;
        int16_t count, sailors;
    } rows[6] = {{34, 75, 109}, {35, 75, 110}, {36, 74, 110},
                 {109, 1, 110}, {110, 0, 110}, {111, 0, 111}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(cw_begin("cw11", 50, 10, -700));
        ASSERT_TRUE(crw_living(rows[i].records));
        g_world.game.ship.speed = 99;
        at_key(1, SC_ENTER);
        at_key(2, SC_ENTER);
        safety_keys();
        cw_call();
        if (!leaves_logged(-75, rows[i].sailors, rows[i].count)) {
            fprintf(stderr, "CW-11: %d records\n", rows[i].records);
            EXPECT_TRUE(false);
        }
        CwWant w = {1, 0, 9, true};
        EXPECT_TRUE(cw_is(&w));
        EXPECT_EQ(N(8), N(g_world.game.ship.speed));
        EXPECT_EQ(N(2), N(g_world.dgroup.reverse_speed_max));
        BOX_END();
    }
}

// CW-12 (GD:PD-68 at the wages; D-11 (b)): with no room (110 living): 1 sailor, days 0, gold
// -2619: n -1, the count 0; 10 sailors, wages 40, gold 1000, typed 36: n 1, the count -1 (no cap,
// no room read). [DR-1.0.1 #281] The sailors 110 and 109 (CP_281 §4 PT-3).
UTEST(port, CW_12_sides)
{
    SANDBOX_CASE();
    ASSERT_TRUE(cw_begin("cw12", 1, 0, -2619));
    ASSERT_TRUE(crw_living(110));
    at_key(1, SC_ENTER);
    at_key(2, SC_ENTER);
    safety_keys();
    cw_call();
    EXPECT_TRUE(leaves_logged(-1, 110, 0)); // [DR-1.0.1 #281]
    BOX_END();

    ASSERT_TRUE(cw_begin("cw12", 10, 30, 1000));
    ASSERT_TRUE(crw_living(110));
    int step = typed(1, "36");
    at_key(step, SC_ENTER);
    safety_keys();
    cw_call();
    EXPECT_TRUE(leaves_logged(1, 109, 0)); // [DR-1.0.1 #281]
    BOX_END();
}

static void cw13_fill(void)
{
    if (!crw_living(110)) {
        exit(98);
    }
}

// CW-13 (D-11 (b)): the room is read after the box: CW-11's values without DEFAULT.CRW; at the
// "-75 OF ..." box's event 110 living are written: the count 0. [DR-1.0.1 #281] With cw_begin's 50
// living before the box (a room of 60 read early would join 60): the sailors 110, no draw (CP_281
// §4 PT-3).
UTEST(port, CW_13_room_after_box)
{
    SANDBOX_CASE();
    ASSERT_TRUE(cw_begin("cw13", 50, 10, -700));
    box_at = "box: -75 OF YOUR CREW LEAVES FOR LACK OF PAY.";
    box_fn = cw13_fill;
    at_key(1, SC_ENTER);
    at_key(2, SC_ENTER);
    safety_keys();
    cw_call();
    EXPECT_TRUE(leaves_logged(-75, 110, 0)); // [DR-1.0.1 #281]
    BOX_END();
}

// CW-14 (D-12; C-7): space_sailor_room through 1 sailor, days 0, gold -2500 (n -120): count 1
// over hp -9: 109; over -10: 110; count 4 over -9, -10, 1, -9: 107 (the last counted); count 2
// over those four: 109; count 5 over them and 100 bytes of a fifth: 107 (the short read ends the
// walk); count 0: 110; count FFFFh over the four (signed: none): 110. [DR-1.0.1 #281] The sailors
// 110 each, the room plus the survivors (the 100 bytes neither counted nor kept: the short-read
// rule both functions share); no DEFAULT.CRW is X-12 (CP_281 §4 PT-3).
UTEST(port, CW_14_room)
{
    SANDBOX_CASE();
    static const int16_t four[4] = {-9, -10, 1, -9};
    static const int16_t nine[1] = {-9};
    static const int16_t ten[1] = {-10};
    static const struct {
        const int16_t *hps;
        int n, extra;
        uint16_t count;
        int16_t want;
    } rows[7] = {{nine, 1, 0, 1, 109},     {ten, 1, 0, 1, 110},    {four, 4, 0, 4, 107},
                 {four, 4, 0, 2, 109},     {four, 4, 100, 5, 107}, {four, 0, 0, 0, 110},
                 {four, 4, 0, 0xFFFF, 110}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(cw_begin("cw14", 1, 0, -2500));
        ASSERT_TRUE(crw_put(rows[i].count, rows[i].hps, rows[i].n, rows[i].extra));
        at_key(1, SC_ENTER);
        at_key(2, SC_ENTER);
        safety_keys();
        cw_call();
        if (!leaves_logged(-120, 110, rows[i].want)) { // [DR-1.0.1 #281]
            fprintf(stderr, "CW-14: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        BOX_END();
    }
}

// ------------------------------------------------------------------- PS: port_screen

// Port 30's ledger rewritten with the fixture's values changed by fn.
static void port30_rol(int32_t debt)
{
    ROL rol = fixture_rol();
    rol.taxes_owed = debt;
    rol_file_write(&rol, "port30.rol");
}

// PS-1: port 30, debt 5, esc 30; [DR-1.0.1 #268] ESC at step 1 (the arrival's box: its 30 pays
// the prefilled 5), Enter at 2 (the thanks), ESC at 3 (no sailors: the wages leave): the thanks
// alone, no TAXES box (nothing assessed); returned; PORT30.ROL in the current game the fixture's
// values (debt 0), written back; gold 995; the chain cut, the dispatcher reset, every block freed.
UTEST(port, PS_1_arrive_leave)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps1"));
    port30_rol(5);
    at_key(1, SC_ESC);
    at_key(2, SC_ENTER);
    at_key(3, SC_ESC);
    safety_keys();
    port_screen(30, 30);
    static const char *const want[1] = {BOX_THANKS};
    EXPECT_TRUE(LOG_IS(want));
    ROL rol = fixture_rol();
    EXPECT_TRUE(rol_file_is("PORT30.ROL", &rol));
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.taxes_owed));
    EXPECT_EQ(N(995), N(g_party.crew[0].gold));
    EXPECT_TRUE(g_panel_last_button->next == NULL);
    EXPECT_TRUE(reset_kept());
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_FALSE(returned_before(3));
    EXPECT_TRUE(returned_before(5));
    SANDBOX_END(0);
}

// PS-2: debt 0: no box; debt 10000h (the high word) with gold 100000: paid. PS-3 (GD:RL-5,
// TA:§4.1): debt 1 with esc -1089 and 2: paid; with 0: confiscated, then the TAXES box of the debt
// kept (1), closed by ESC. [DR-1.0.1 #268] Each value by its effect (CP_268 §4): the keys each path
// needs, the box, the debt and the gold.
UTEST(port, PS_2_3_debt_esc)
{
    SANDBOX_CASE();
    static const struct {
        const char *box;
        int32_t debt, gold;
        int keys;
        int32_t owed, gold_after;
        int16_t esc;
    } rows[5] = {{NULL, 0, 1000, 1, 0, 1000, 30},
                 {BOX_THANKS, 0x10000, 100000, 3, 0, 34464, 30},
                 {BOX_THANKS, 1, 1000, 3, 0, 999, -1089},
                 {BOX_THANKS, 1, 1000, 3, 0, 999, 2},
                 {BOX_CONFISCATED, 1, 1000, 4, 1, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin("ps2"));
        port30_rol(rows[i].debt);
        g_party.crew[0].gold = rows[i].gold;
        at_key(1, SC_ESC);
        if (rows[i].keys > 1) {
            at_key(2, SC_ENTER);
            at_key(3, SC_ESC);
        }
        if (rows[i].keys > 3) {
            at_key(4, SC_ESC);
        }
        safety_keys();
        port_screen(30, rows[i].esc);
        if (rows[i].box != NULL) {
            const char *want[1] = {rows[i].box};
            EXPECT_TRUE(log_is(want, 1));
        } else {
            EXPECT_EQ(N(0), N(log_n));
        }
        EXPECT_EQ(N(rows[i].owed), N(g_sf3.port_ledger.taxes_owed));
        EXPECT_EQ(N(rows[i].gold_after), N(g_party.crew[0].gold));
        EXPECT_FALSE(returned_before(rows[i].keys));
        EXPECT_TRUE(returned_before(rows[i].keys + 2));
        SANDBOX_END(0);
    }
}

// PS-4's observation inside the TAXES box: the ledger's counters before the update.
static uint8_t ps4_counters[5];
static void ps4_record(void)
{
    const ROL *l = &g_sf3.port_ledger;
    ps4_counters[0] = l->cargo_jobs;
    ps4_counters[1] = l->rumors;
    ps4_counters[2] = l->sailors;
    ps4_counters[3] = l->officers;
    ps4_counters[4] = l->jobs;
}

// PS-4: the week's date 7 days back; [DR-1.0.1 #268] moorage 1, so the TAXES box opens (CP_268
// §4): at a timed call inside it the counters old (1-5), ESC closes it, ESC leaves; after,
// PORT30.ROL holds base's counters, today's week date, the reference's index, the debt 1;
// week_updated 1; one draw.
UTEST(port, PS_4_week)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps4"));
    ROL rol = fixture_rol();
    rol.week_day = DAY - 7;
    rol.moorage_tax = 1;
    rol_file_write(&rol, "port30.rol");
    memset(ps4_counters, 0, sizeof ps4_counters);
    at_call(1, ps4_record);
    at_key(2, SC_ESC);
    at_key(3, SC_ESC);
    safety_keys();
    port_screen(30, 30);
    static const uint8_t old[5] = {1, 2, 3, 4, 5};
    EXPECT_EQ(0, memcmp(old, ps4_counters, 5));
    ROL want = fixture_rol();
    want.cargo_jobs = 11;
    want.rumors = 22;
    want.sailors = 33;
    want.officers = 44;
    want.jobs = 55;
    want.moorage_tax = 1;
    want.taxes_owed = 1;
    want.sailor_dice.bonus = (uint8_t)ref_index(SEED);
    EXPECT_TRUE(rol_file_is("PORT30.ROL", &want));
    EXPECT_EQ(N(1), N(g_world.dgroup.week_updated));
    EXPECT_FALSE(returned_before(3));
    EXPECT_TRUE(returned_before(5));
    SANDBOX_END(1);
}

// PS-5: a mission at port 30's dock (flags 1; planet 2, button 0): at step 1 PORT30's chain (first
// id 20) after the panel, PORT30.MPL's palette outside 128-141, no erase record; after, state bit
// 3.
// PS-6: port 30 at step 3: 128-141 PORT30.MPL's rotated by n >= 1, 48-62 (record 1's) and every
// other entry the MPL's; port 10 (no CYL) at step 3: the MPL's palette whole.
// [DR-1.0.1 #268] No sailors: the ESC leaves (CP_268 §4).
UTEST(port, PS_5_6_mission_cycling)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps5"));
    uint8_t mpl[768];
    mpl_expect("port30", mpl);
    ASSERT_TRUE(range_varied(mpl, 128, 141));
    int len = btn_count("port30");
    live_before = mem_test_live();
    g_world.dgroup.dock_planet = 2;
    g_world.dgroup.dock_port_button = 0;
    MISSION *m = &g_world.game.mission;
    m->active = 1;
    m->flags = 1;
    m->planet = 2;
    m->port = 0;
    snap_n = 0;
    at_call(1, snap);
    at_call(3, snap);
    at_key(4, SC_ESC);
    port_screen(30, 30);
    ASSERT_TRUE(snaps[1].taken);
    EXPECT_EQ(N(20), N(snaps[0].id));
    EXPECT_EQ(N(len), N(snaps[0].len));
    EXPECT_TRUE(outside_equal(snaps[0].pal, mpl, 128, 141));
    EXPECT_EQ(N(0), N(snaps[0].n_erase));
    EXPECT_EQ(N(8), N(m->state & 8));
    EXPECT_GT(rotated_by(snaps[1].pal, mpl, 128, 141), 0);
    EXPECT_TRUE(outside_equal(snaps[1].pal, mpl, 128, 141));
    EXPECT_EQ(0, memcmp(snaps[1].pal, snaps[1].dac, 768));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(0);

    ASSERT_TRUE(sandbox_begin("ps6"));
    mpl_expect("port10", mpl);
    snap_n = 0;
    at_call(3, snap);
    at_key(4, SC_ESC);
    port_screen(10, 30);
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, memcmp(mpl, snaps[0].pal, 768));
    SANDBOX_END(0);
}

// [DR-1.0.1 #268] Ten sailors whose wages are 10, today (CP_268 §4).
static void sailors_ten(void)
{
    g_party.sailor_count = 10;
    g_world.game.wages_year = YEAR;
    g_world.game.wages_day = DAY;
}

static void sailors_none(void) { g_party.sailor_count = 0; }

// PS-7 ([DR-1.0.1 #268] GD:RL-5, TA:§4.1; CP_268 §4): ten sailors: ESC at step 1 (the port's), ESC
// at 2 (the wages box's 0): the port stays (still open at step 4, [DR-1.0.1 #288] the dispatcher's
// bounds there the screen's chain's); ESC at 5, Enter at 6 (OK: the prefilled 10), Enter
// at 7 (the box): the full pay, returned.
UTEST(port, PS_7_wages_refused)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps7"));
    sailors_ten();
    // [DR-1.0.1 #288]
    snap_n = 0;
    memset(snaps, 0, sizeof snaps);
    at_key(1, SC_ESC);
    at_key(2, SC_ESC);
    at_call(4, snap); // [DR-1.0.1 #288]
    at_key(5, SC_ESC);
    at_key(6, SC_ENTER);
    at_key(7, SC_ENTER);
    safety_keys();
    port_screen(30, 30);
    static const char *const want[1] = {BOX_PAID};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(990), N(g_party.crew[0].gold));
    EXPECT_FALSE(returned_before(7));
    EXPECT_TRUE(returned_before(9));
    // [DR-1.0.1 #288] After the refused wages the dispatcher is reset with the screen's chain: at
    // step 4 its bounds are the chain's, not the wages box's (the audit's DEL-b3741d53).
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(snaps[0].bounds);
    SANDBOX_END(0);
}

// PS-8: a right release with no sailors: returned. PS-9: click 28 (slot 8, the leave) with no
// sailors at step 1: returned; with ten, ESC at the wages box (step 2) keeps the port (still open
// at step 5); no sailors from step 4, ESC at 5: returned. [DR-1.0.1 #268] CP_268 §4.
UTEST(port, PS_8_9_release_leave_slot)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps8"));
    at_mouse(STEP, 1, false, 10, 10);
    at_key(4, SC_ESC);
    port_screen(30, 30);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(returned_before(4));
    SANDBOX_END(0);

    ASSERT_TRUE(sandbox_begin("ps9a"));
    ASSERT_TRUE(at_click(1, "port30", 28));
    at_key(4, SC_ESC);
    port_screen(30, 30);
    EXPECT_TRUE(returned_before(4));
    SANDBOX_END(0);

    ASSERT_TRUE(sandbox_begin("ps9b"));
    sailors_ten();
    ASSERT_TRUE(at_click(1, "port30", 28));
    at_key(2, SC_ESC);
    at_call(4, sailors_none);
    at_key(5, SC_ESC);
    safety_keys();
    port_screen(30, 30);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(1000), N(g_party.crew[0].gold));
    EXPECT_FALSE(returned_before(5));
    EXPECT_TRUE(returned_before(7));
    SANDBOX_END(0);
}

// PS-10: click 27 (slot 7: the bank, (27, 4, 0)) at step 1; at step 3 BNK0's chain after the
// panel; click 20 inside at step 4: bank_action with esc 0; ESC at step 6 back to the port; at step
// 8 PORT30's chain, the dispatcher reset, every entry outside 128-141 PORT30.MPL's again (BNK0's
// differ), BNK0's blocks freed; ESC at step 9 leaves ([DR-1.0.1 #268] no sailors). [DR-1.0.1 #270]
// The loan box's ESC at step 5 is CANCEL (esc 0): no box, and PORT30.ROL after the leave the
// fixture's, no loan (CP_270 §4). [DR-1.0.1 #288] At step 8 the dispatcher's bounds those of the
// screen's chain with PORT30's buttons (the building's reset left the panel's alone).
UTEST(port, PS_10_building)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps10"));
    uint8_t mpl[768], bnk[768];
    mpl_expect("port30", mpl);
    mpl_expect("bnk0", bnk);
    EXPECT_FALSE(outside_equal(bnk, mpl, 128, 141));
    int port_len = btn_count("port30");
    int bank_len = btn_count("bnk0");
    live_before = mem_test_live();
    snap_n = 0;
    ASSERT_TRUE(at_click(1, "port30", 27));
    at_call(3, snap);
    ASSERT_TRUE(at_click(4, "bnk0", 20));
    at_key(5, SC_ESC);
    at_key(6, SC_ESC);
    at_call(8, snap);
    at_key(9, SC_ESC);
    safety_keys();
    port_screen(30, 30);
    EXPECT_EQ(N(0), N(log_n));
    ROL rol = fixture_rol();
    EXPECT_TRUE(rol_file_is("PORT30.ROL", &rol));
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.loan));
    ASSERT_TRUE(snaps[1].taken);
    EXPECT_EQ(N(20), N(snaps[0].id));
    EXPECT_EQ(N(bank_len), N(snaps[0].len));
    EXPECT_EQ(N(20), N(snaps[1].id));
    EXPECT_EQ(N(port_len), N(snaps[1].len));
    EXPECT_TRUE(snaps[1].reset);
    EXPECT_TRUE(snaps[1].bounds); // [DR-1.0.1 #288] the port's buttons in them (DEL-8825e720)
    EXPECT_TRUE(outside_equal(snaps[1].pal, mpl, 128, 141));
    EXPECT_FALSE(returned_before(9));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(0);
}

// PS-11: F1 at step 1: the docked box (Enter at step 2), still open; ESC at step 4 ([DR-1.0.1
// #268] no sailors).
UTEST(port, PS_11_panel)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps11"));
    at_key(1, SC_F1);
    at_key(2, SC_ENTER);
    at_key(4, SC_ESC);
    port_screen(30, 30);
    static const char *const want[1] = {"box: MAY NOT SAVE/LOAD WHEN DOCKED."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_FALSE(returned_before(4));
    SANDBOX_END(0);
}

// PS-12: stage 0 with prestige 23: the first briefing (Enter at every step until the stage moves,
// then ESC), stage 1, story_arg the day, trigger 7 -> 0; prestige 22 at stage 0, and 23 at stage 1:
// none (ESC at step 2). [DR-1.0.1 #268] No stub is left around it: the briefing's lines alone
// (CP_268 §4).
UTEST(port, PS_12_story)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps12"));
    g_world.dgroup.story_stage = 0;
    g_world.dgroup.story_arg = 3;
    g_world.dgroup.story_trigger = 7;
    g_party.crew[0].prestige = 23;
    pressing = true;
    port_screen(30, 30);
    pressing = false;
    EXPECT_EQ(N(1), N(g_world.dgroup.story_stage));
    EXPECT_EQ(N(DAY), N(g_world.dgroup.story_arg));
    EXPECT_EQ(N(0), N(g_world.dgroup.story_trigger));
    // The briefing's MISS0 text, its first line first.
    ASSERT_GT(N(log_n), N(1));
    EXPECT_EQ(0, strncmp(log_names[0], "line: ", 6));
    EXPECT_TRUE(strstr(log_names[0], "Count Eldacar") != NULL);
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        EXPECT_EQ(0, strncmp(log_names[i], "line: ", 6));
    }
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(0);

    static const struct {
        int16_t stage;
        int8_t prestige;
    } rows[2] = {{0, 22}, {1, 23}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin("ps12b"));
        g_world.dgroup.story_stage = rows[i].stage;
        g_world.dgroup.story_arg = 3;
        g_world.dgroup.story_trigger = 7;
        g_party.crew[0].prestige = rows[i].prestige;
        at_key(2, SC_ESC);
        port_screen(30, 30);
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_EQ(N(rows[i].stage), N(g_world.dgroup.story_stage));
        EXPECT_EQ(N(3), N(g_world.dgroup.story_arg));
        EXPECT_EQ(N(7), N(g_world.dgroup.story_trigger));
        SANDBOX_END(0);
    }
}

// PS-13: port 24 (no PRT): returned at once: no stub, no PORT24.ROL, the chain, the palette and the
// ledger kept, no block.
UTEST(port, PS_13_no_prt)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps13"));
    GADGET *next = g_panel_last_button->next;
    port_screen(24, 30);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(file_absent("PORT24.ROL"));
    EXPECT_TRUE(g_panel_last_button->next == next);
    EXPECT_EQ(0, memcmp(pal_pattern, g_palette, 768));
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.base[0]));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_FALSE(opened);
    SANDBOX_END(0);
}

static void quit_now(void)
{
    g_sf3.quit_to_dos = 1;
    g_sf3.port_ledger.marque = 0x77;
}

// PS-14: [DR-1.0.1 #268] debt 1: the subscriber sets quit_to_dos (and marks the ledger) at the
// thanks' event (CP_268 §4): no TAXES box, no frame, no wages box; the end's steps: the chain cut,
// the blocks freed, the ledger written (debt 0, marque 77h).
UTEST(port, PS_14_quit)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps14"));
    port30_rol(1);
    sailors_ten();
    box_at = BOX_THANKS;
    box_fn = quit_now;
    at_key(1, SC_ESC);
    at_key(2, SC_ENTER);
    safety_keys();
    port_screen(30, 30);
    static const char *const want[1] = {BOX_THANKS};
    EXPECT_TRUE(LOG_IS(want));
    ROL rol = fixture_rol();
    rol.marque = 0x77;
    EXPECT_TRUE(rol_file_is("PORT30.ROL", &rol));
    EXPECT_TRUE(g_panel_last_button->next == NULL);
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_TRUE(returned_before(4));
    g_sf3.quit_to_dos = 0;
    SANDBOX_END(0);
}

// [DR-1.0.1 #288] PS-15 (CP_267 F-6): the slot walk starts at slot 0: click 20 (slot 0: the temple
// TPL4, (20, 1, 4)) at step 1: at step 3 TPL4's chain and palette (the audit's CONST-9243446d,
// from slot 1, finds no slot and stays in the port); ESC at 4 back to the port, ESC at 6 leaves.
UTEST(port, PS_15_slot_0)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("ps15"));
    // TPL4's buttons as many as PORT30's: its palette tells them apart (entries 0..127, below
    // either's cycle).
    int len = btn_count("tpl4");
    ASSERT_GT(len, 1);
    uint8_t tpl[768], port[768];
    mpl_expect("tpl4", tpl);
    mpl_expect("port30", port);
    ASSERT_FALSE(outside_equal(tpl, port, 128, 255));
    live_before = mem_test_live();
    snap_n = 0;
    memset(snaps, 0, sizeof snaps);
    ASSERT_TRUE(at_click(1, "port30", 20));
    at_call(3, snap);
    at_key(4, SC_ESC);
    at_key(6, SC_ESC);
    safety_keys();
    port_screen(30, 30);
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(len), N(snaps[0].len));
    EXPECT_TRUE(outside_equal(snaps[0].pal, tpl, 128, 255));
    EXPECT_FALSE(returned_before(6));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END(0);
}

// [DR-1.0.1 #288] PS-16 (CP_267 D-3): the button animations each frame with g_prefs.button_anims on
// (test_menus.c's OM-13): a hidden MDA-labelled button put first in the screen's chain, its
// 250-frame animation empty with delay 0: two steps after the open its frame is past 1 on, still 1
// off (the audit's NEG-5af8e78d swaps them).
static uint8_t ps16_data[0x401];
static MDA_ANIM ps16_anim;
static GADGET ps16_ctl;
static GUI_BUTTON ps16_rec;
static int16_t ps16_frame;

static void ps16_record(void) { ps16_frame = ps16_anim.frame; }

UTEST(port, PS_16_anims)
{
    SANDBOX_CASE();
    for (int on = 1; on >= 0; on--) {
        ASSERT_TRUE(sandbox_begin("ps16"));
        memset(ps16_data, 0, sizeof ps16_data);
        ps16_data[8] = 250;
        for (int f = 0; f < 250; f++) {
            ps16_data[0x0C + 4 * f + 1] = 0x04; // 400h: the end-frame byte
        }
        ps16_data[0x400] = 0xFF;
        memset(&ps16_anim, 0, sizeof ps16_anim);
        ps16_anim.data = ps16_data;
        ps16_anim.frame = 1;
        memset(&ps16_ctl, 0, sizeof ps16_ctl);
        memset(&ps16_rec, 0, sizeof ps16_rec);
        ps16_ctl.id = 0x7E;
        ps16_ctl.type = 1;
        ps16_ctl.flags = 0xC0;
        ps16_ctl.data = &ps16_rec;
        ps16_rec.label = &ps16_anim;
        ps16_rec.group = 0x63;
        ps16_ctl.next = g_screen_buttons;
        g_screen_buttons = &ps16_ctl;
        uint8_t anims = g_prefs.button_anims;
        g_prefs.button_anims = (uint8_t)on;
        ps16_frame = -1;
        at_call(2, ps16_record);
        at_key(3, SC_ESC);
        port_screen(30, 30);
        g_screen_buttons = ps16_ctl.next;
        g_prefs.button_anims = anims;
        ASSERT_GE(N(ps16_frame), N(1));
        if (on != 0) {
            EXPECT_GT(N(ps16_frame), N(1));
        } else {
            EXPECT_EQ(N(1), N(ps16_frame));
        }
        SANDBOX_END(0);
    }
}
#else

// ------------------------------------------------- suite port_exit: one process for each case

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

// A sandbox case without the sandbox: the CTest's skip expression takes the line.
static void sandbox_or_skip(const char *leaf, bool panel)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!sandbox_begin_panel(leaf, panel)) {
        exit(98);
    }
    shutdown_init();
}

static void plain_exit_begin(void)
{
    plain_begin();
    shutdown_init();
}

// X-1, X-2: building_action of type 0 and 8: error_exit(209h).
UTEST(port_exit, X_1_action_type_0)
{
    (void)utest_result;
    plain_exit_begin();
    mark("X-1");
    building_action(0, 1, 1, NULL);
    fatal_returned();
}

UTEST(port_exit, X_2_action_type_8)
{
    (void)utest_result;
    plain_exit_begin();
    mark("X-2");
    building_action(8, 1, 1, NULL);
    fatal_returned();
}

// X-10: building_action of type -1 (§4 Boundaries' -1 for both functions): error_exit(209h).
UTEST(port_exit, X_10_action_type_minus_1)
{
    (void)utest_result;
    plain_exit_begin();
    mark("X-10");
    building_action(-1, 1, 1, NULL);
    fatal_returned();
}

// X-3, X-4: building_screen of type 8 and -1, before the table's read.
UTEST(port_exit, X_3_screen_type_8)
{
    (void)utest_result;
    plain_exit_begin();
    mark("X-3");
    building_screen(1, 8);
    fatal_returned();
}

UTEST(port_exit, X_4_screen_type_minus_1)
{
    (void)utest_result;
    plain_exit_begin();
    mark("X-4");
    building_screen(1, -1);
    fatal_returned();
}

// X-5: pal_cycle_step mode 1 over 6-5 with a step due.
UTEST(port_exit, X_5_cycle_backwards)
{
    (void)utest_result;
    plain_exit_begin();
    g_timer_ticks = 1;
    PAL_CYCLE c = {1, 6, 5, 0, 0};
    mark("X-5");
    pal_cycle_step(&c);
    fatal_returned();
}

// X-6 (sandbox): port_screen(30, 30) without a panel.
UTEST(port_exit, X_6_port_no_panel)
{
    (void)utest_result;
    sandbox_or_skip("x6", false);
    mark("X-6");
    port_screen(30, 30);
    fatal_returned();
}

// X-7 (sandbox): building_screen(1, 5) without a panel.
UTEST(port_exit, X_7_building_no_panel)
{
    (void)utest_result;
    sandbox_or_skip("x7", false);
    mark("X-7");
    building_screen(1, 5);
    fatal_returned();
}

// X-8 (sandbox): building_screen(1, 5) with its animation's player block refused (TAV1.MDA's block
// the first allocation, the player's the second).
UTEST(port_exit, X_8_building_anim)
{
    (void)utest_result;
    sandbox_or_skip("x8", true);
    mem_test_fail_alloc(2);
    mark("X-8");
    building_screen(1, 5);
    fatal_returned();
}

// X-9 (sandbox): port_screen(30, 30) with its animation refused: [DR-1.0.1 #268] a debt of 5 and
// DEFAULT.CRG removed (no block in the assessment); ESC (the arrival's box pays) and Enter (the
// thanks) timed; at the thanks' event the countdown is set past PORT30.BTN's allocations (counted
// by a load of it first) to the animation's (CP_268 §4).
static int x9_btn_allocs;
static void x9_fail(void) { mem_test_fail_alloc(x9_btn_allocs + 2); }

UTEST(port_exit, X_9_port_anim)
{
    (void)utest_result;
    sandbox_or_skip("x9", true);
    size_t live = mem_test_live();
    GADGET *chain = btn_load("port30");
    x9_btn_allocs = (int)(mem_test_live() - live);
    gui_controls_free(chain);
    if (files_unlink("default.crg") != 0) {
        exit(98);
    }
    ROL rol = fixture_rol();
    rol.taxes_owed = 5;
    rol_file_write(&rol, "port30.rol");
    box_at = "box: THANK YOU FOR PAYING YOUR TAXES.";
    box_fn = x9_fail;
    at_key(1, SC_ESC);
    at_key(2, SC_ENTER);
    mark("X-9");
    port_screen(30, 30);
    fatal_returned();
}

// [DR-1.0.1 #268] X-11 (CP_268 F-11, R-6; TA-1.0.1.8 AD-17 (a)): taxes_assess with a debt of 1 on
// a scratch installation of OPSF.MSH (a plain panel) and an empty MANIFEST.BTN, whose one bare
// control has no record; our ship's assets read no CARGO.CRG record (no helm, no weapon, no
// current game): FATAL_PORT "taxes_assess" before the walk's write.
UTEST(port_exit, X_11_manifest_bare)
{
    (void)utest_result;
    plain_exit_begin();
    char root[1024];
    char path[1100];
    snprintf(root, sizeof root, "%s/x11", SJPORT_TEST_SCRATCH);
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
    snprintf(path, sizeof path, "%s/MANIFEST.BTN", root);
    if (!host_save_file(path, opsf, 0) || !content_set_installation(root)) {
        exit(98);
    }
    g_sf3.port_ledger.taxes_owed = 1;
    mark("X-11");
    taxes_assess();
    fatal_returned();
}

// [DR-1.0.1 #281] X-12 (CP_281 §4 PT-3, D-12): CW-11's values (50 sailors, days 10, gold -700,
// prestige 10, NORMAL) without DEFAULT.CRW: Enter pays, Enter closes the "-75 OF ..." box, the
// join's crew_sailors_change ends at its own error_exit(5Fh), as the original's.
UTEST(port_exit, X_12_join_no_crw)
{
    (void)utest_result;
    sandbox_or_skip("x12", true);
    g_party.sailor_count = 50;
    g_world.game.wages_year = YEAR;
    g_world.game.wages_day = (int16_t)(DAY - 10);
    g_party.crew[0].gold = -700;
    g_party.crew[0].prestige = 10;
    g_prefs.difficulty = 1;
    g_world.game.ship.party = 1;
    g_world.game.ship.helm = 2;
    g_party.position_level[2] = 16;
    at_key(1, SC_ENTER);
    at_key(2, SC_ENTER);
    mark("X-12");
    (void)crew_wages_pay();
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_port: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
