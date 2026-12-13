// [DR-1.0.1 #228] space.helm (TA-1.0.1.8 §4.1, §4.2, §4.4, §8, §12 seam 3, AD-4, AD-17; GD-1.0.1
// RL-1, RL-8, Q-15, §13 "Ship combat"; coding plan CP_228 §4): game/space's helm, helm_turn_right,
// helm_slower, helm_turn_left, helm_faster, helm_turn_to_course, enemy_helm_idle,
// enemy_helm_turn_right, enemy_helm_slower, enemy_helm_turn_left, enemy_helm_faster,
// course_align_to_waypoint and jam_mode_auto_select (SJ_decomp src/sf3/CODE_0BC5.c, CODE_0FC6.c
// and SF3's disassembly; docs/game/sf3-combat.md "The helm", "The course autopilot", "Quirks";
// docs/formats/SHI.md; docs/platform/util.md's dist_approx; CP_228 F-1 to F-9's readings written
// in as literals).
//
// Every case starts from the program image of every module the twelve touch (begin), in virtual
// time on a fixed clock, with the identity font (advance 4) for every font and a 320 x 200 target
// current. One log holds, in call order, "line: <text>" for each EV_TEXT_LINE with the colour it
// was drawn in ([maintenance #389] no hook). The base state (CP_228 §4): a
// helmsman and the captain "KARA"; our ship of 100 tons, speed byte 9, maneuver 0, helm 0,
// gunnery 2; the enemy of 60 tons, speed byte 5, maneuver 0, helm 0, gunnery 3; frame_count 1000
// and every helm and speed frame 999 (elapsed 1: a turn ramps, no speed change is due); our ship
// at speed 3 heading 200h, the enemy at speed 2 heading 100h; reverse_speed_max 2; crew_attack 12
// against the enemy's gunnery 3 (a d20 of 5 cuts), enemy_crew_attack 11 against ours 2 (3 cuts);
// both turn rates 1.
//
// A row sets the globals, then row_start copies them as the start and as the state it expects;
// call runs one function: the rule functions (helm_faster, helm_turn_to_course, the enemy's five,
// course_align_to_waypoint) on a local World, PARTY, scene state and stream copied from the
// globals, which must stay unchanged (TA-1.0.1.8 AD-4); the other four on the globals (§12 seam
// 3). The row writes what it expects into want and compares the whole World, PARTY and scene
// state, so the fields it does not name are asserted unchanged, and the draws taken (GD:RL-8: the
// stream after exactly that many draws, 0 outside the lines' rows). Seeds come from the test's own
// Borland generator by the d20s a row names (a row whose seed is not found fails). Nothing
// expected is computed by src/.
//
// Built a second time with SPACE_HELM_EXITS as test_space_helm_exits, whose helm_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr. TRC-1 and TRC-2
// exist only under SJPORT_TRACE and write their session into SCRATCH/trace.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook function goes; the log stays with its other writers. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/events/events.h"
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

#if !defined(SPACE_HELM_EXITS) && defined(SJPORT_TRACE)
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH
#define PATH_LEN 1024
#endif

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum { W = 320, H = 200, SEED = 0x2468ACE1 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 16, LOG_NAME = 160, NO_COLOR = -1 };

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

// The subscriber: each printed line with its colour.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind != EV_TEXT_LINE || ev->text == NULL) {
        return;
    }
    char line[LOG_NAME];
    snprintf(line, sizeof line, "line: %s", ev->text);
    log_add(line, g_gfx_color & 0xFF);
}

// ------------------------------------------------------------------------------ the start

static FONT *f_one;
static DRAWBUF *tgt;

// The identity font (gui.controls) for every font: a glyph's rows are its character's code. An
// advance of 4 keeps the longest line (a 26-letter captain) within textwin_print's 300 px.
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

// The base state (CP_228 §4).
static void base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    g_party.crew_positions[2] = 1;
    memcpy(g_party.crew[0].name, "KARA", 5);
    game->ship.tonnage = 100;
    game->ship.speed = 9;
    game->ship.gunnery = 2;
    game->enemy.tonnage = 60;
    game->enemy.speed = 5;
    game->enemy.gunnery = 3;
    d->frame_count = 1000;
    game->helm_frame = 999;
    game->speed_frame = 999;
    game->enemy_helm_frame = 999;
    game->enemy_speed_frame = 999;
    d->ship_obj.speed = 3;
    d->ship_obj.heading = 0x200;
    d->enemy_obj.speed = 2;
    d->enemy_obj.heading = 0x100;
    d->reverse_speed_max = 2;
    game->crew_attack = 12;
    game->enemy_crew_attack = 11;
    g_sf3.turn_rate = 1;
    g_sf3.enemy_turn_rate = 1;
    g_rand.seed = SEED;
}

// Every module the twelve touch at its program image, in virtual time at 0 on the fixed clock,
// the identity font, a 320 x 200 target current, the log empty, the base state. [maintenance #389]
static void begin(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    draw_reset();
    draw_test_fail_alloc(0);
    mem_reset();
    mem_test_fail_alloc(0);
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    if (f_one == NULL) {
        f_one = font_make(6, 4);
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    drawbuf_select(tgt);
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    events_subscribe(on_event, NULL);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    base();
}

#ifndef SPACE_HELM_EXITS

// ------------------------------------------------------------------------------ the generator

// Borland's generator, the test's own: the seed after n draws, the i-th draw (1-based), its d20.
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

static uint32_t seed_after(uint32_t s, int n)
{
    for (int i = 0; i < n; i++) {
        s = lcg(s);
    }
    return s;
}

static int32_t draw_at(uint32_t seed, int i)
{
    return (int32_t)((seed_after(seed, i) >> 16) & 0x7FFF);
}

static int32_t d20_at(uint32_t seed, int i) { return draw_at(seed, i) * 20 / 0x8000; }

// The first seed from 1 whose first n d20s are want's; 0 when none below the bound.
static uint32_t seed_for(const int *want, int n)
{
    for (uint32_t s = 1; s < 50000000u; s++) {
        bool ok = true;
        for (int j = 0; ok && j < n; j++) {
            ok = d20_at(s, j + 1) == want[j];
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

// ------------------------------------------------------------------------------ the calls

// The twelve, by the order of their originals (CP_228 D-8), and whether each is a rule function.
enum Fn {
    FN_RIGHT,
    FN_SLOWER,
    FN_LEFT,
    FN_FASTER,
    FN_E_IDLE,
    FN_E_RIGHT,
    FN_E_SLOWER,
    FN_E_LEFT,
    FN_E_FASTER,
    FN_ALIGN,
    FN_JAM,
    FN_COURSE
};

static bool fn_rule(int fn)
{
    return fn == FN_FASTER || fn == FN_COURSE || fn == FN_ALIGN ||
           (fn >= FN_E_IDLE && fn <= FN_E_FASTER);
}

static bool fn_enemy(int fn) { return fn >= FN_E_IDLE && fn <= FN_E_FASTER; }

// The row's start (the globals as the row left them) and what it expects.
static World start_w, want_w, tw;
static PARTY start_p, want_p, tp;
static Sf3SceneState start_s, want_s, ts;
static uint32_t start_seed;
static BorlandRand trng;

// What the call ran on, and whether the globals stayed as they were.
static World *rw;
static PARTY *rp;
static Sf3SceneState *rs;
static BorlandRand *rr;
static bool globals_ok;

// The start and want from the globals as they are now; the log emptied.
static void row_start(void)
{
    memcpy(&start_w, &g_world, sizeof start_w);
    memcpy(&start_p, &g_party, sizeof start_p);
    memcpy(&start_s, &g_sf3, sizeof start_s);
    start_seed = g_rand.seed;
    memcpy(&want_w, &g_world, sizeof want_w);
    memcpy(&want_p, &g_party, sizeof want_p);
    memcpy(&want_s, &g_sf3, sizeof want_s);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
}

static bool bytes_same(const void *got, const void *exp, size_t n, const char *id, const char *what)
{
    const unsigned char *a = (const unsigned char *)got;
    const unsigned char *b = (const unsigned char *)exp;
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "%s: %s differs at +%04zX: %02X, want %02X\n", id, what, i, a[i], b[i]);
            return false;
        }
    }
    return true;
}

// fn once: a rule function on locals copied from the globals, the others on the globals.
static void call(int fn)
{
    if (fn_rule(fn)) {
        memcpy(&tw, &g_world, sizeof tw);
        memcpy(&tp, &g_party, sizeof tp);
        memcpy(&ts, &g_sf3, sizeof ts);
        trng = g_rand;
        rw = &tw;
        rp = &tp;
        rs = &ts;
        rr = &trng;
    } else {
        rw = &g_world;
        rp = &g_party;
        rs = &g_sf3;
        rr = &g_rand;
    }
    switch (fn) {
    case FN_RIGHT:
        helm_turn_right();
        break;
    case FN_SLOWER:
        helm_slower();
        break;
    case FN_LEFT:
        helm_turn_left();
        break;
    case FN_FASTER:
        helm_faster(rw, rp, rr);
        break;
    case FN_E_IDLE:
        enemy_helm_idle(rw, rs);
        break;
    case FN_E_RIGHT:
        enemy_helm_turn_right(rw, rs);
        break;
    case FN_E_SLOWER:
        enemy_helm_slower(rw, rr);
        break;
    case FN_E_LEFT:
        enemy_helm_turn_left(rw, rs);
        break;
    case FN_E_FASTER:
        enemy_helm_faster(rw, rr);
        break;
    case FN_ALIGN:
        course_align_to_waypoint(rw);
        break;
    case FN_JAM:
        jam_mode_auto_select();
        break;
    default:
        helm_turn_to_course(rw, rp, rs);
        break;
    }
    globals_ok = true;
    if (fn_rule(fn)) {
        globals_ok = bytes_same(&g_world, &start_w, sizeof start_w, "rule", "g_world") &&
                     bytes_same(&g_party, &start_p, sizeof start_p, "rule", "g_party") &&
                     bytes_same(&g_sf3, &start_s, sizeof start_s, "rule", "g_sf3") &&
                     g_rand.seed == start_seed;
    }
}

// The state the call ran on equals want, the globals kept for a rule function, and the stream
// after exactly draws draws.
static bool result_is(const char *id, int draws)
{
    bool ok = globals_ok;
    ok = bytes_same(rw, &want_w, sizeof want_w, id, "World") && ok;
    ok = bytes_same(rp, &want_p, sizeof want_p, id, "PARTY") && ok;
    ok = bytes_same(rs, &want_s, sizeof want_s, id, "scene state") && ok;
    uint32_t seed = seed_after(start_seed, draws);
    if (rr->seed != seed) {
        fprintf(stderr, "%s: the stream at %08lX, want %d draws (%08lX)\n", id,
                (unsigned long)rr->seed, draws, (unsigned long)seed);
        ok = false;
    }
    return ok;
}

static void log_dump(void)
{
    fprintf(stderr, "the log (%zu entries):\n", log_n);
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "  %zu %s (%d)\n", i, log_names[i], log_colors[i]);
    }
}

// The log is the one line text in colour 14h, or empty (text NULL).
static bool log_is(const char *text)
{
    bool ok = text == NULL ? log_n == 0
                           : log_n == 1 && strcmp(log_names[0], text) == 0 && log_colors[0] == 0x14;
    if (!ok) {
        fprintf(stderr, "want %s\n", text == NULL ? "an empty log" : text);
        log_dump();
    }
    return ok;
}

#define RESULT_IS(id, draws) EXPECT_TRUE(result_is((id), (draws)))
#define LOG_EMPTY() EXPECT_TRUE(log_is(NULL))
#define BREAK_LINE "line: BREAKING OFF RAM ATTEMPT, KARA."

// The side's fields in w and s: our ship's, or the enemy's for the enemy's five.
static SPACE_OBJECT *obj_of(World *w, int fn)
{
    return fn_enemy(fn) ? &w->dgroup.enemy_obj : &w->dgroup.ship_obj;
}

static SHIP *ship_of(World *w, int fn) { return fn_enemy(fn) ? &w->game.enemy : &w->game.ship; }

static uint32_t *helm_frame_of(World *w, int fn)
{
    return fn_enemy(fn) ? &w->game.enemy_helm_frame : &w->game.helm_frame;
}

static uint32_t *speed_frame_of(World *w, int fn)
{
    return fn_enemy(fn) ? &w->game.enemy_speed_frame : &w->game.speed_frame;
}

static uint8_t *rate_of(Sf3SceneState *s, int fn)
{
    return fn_enemy(fn) ? &s->enemy_turn_rate : &s->turn_rate;
}

// A turn's or a speed change's sense: + for starboard and faster.
static int sense_of(int fn)
{
    return fn == FN_RIGHT || fn == FN_E_RIGHT || fn == FN_FASTER || fn == FN_E_FASTER ? 1 : -1;
}

// want's heading of fn's side moved by delta, & 3FFh.
static void want_heading(int fn, int delta)
{
    SPACE_OBJECT *o = obj_of(&want_w, fn);
    o->heading = (int16_t)(((uint16_t)o->heading + (uint16_t)delta) & 0x3FF);
}

// The turn rates per maneuver class and the speed changes' waits (sf3-combat.md "The helm";
// CP_228 F-1, F-3), as literals.
static const uint8_t rates[6] = {13, 11, 9, 7, 5, 3};
static const uint32_t waits[6] = {4, 8, 12, 16, 20, 24};

static const int turns[4] = {FN_RIGHT, FN_LEFT, FN_E_RIGHT, FN_E_LEFT};
static const int speeds[4] = {FN_FASTER, FN_SLOWER, FN_E_FASTER, FN_E_SLOWER};

// The clock's rates and the speeds by flight mode (sf3-combat.md "Flight modes and the clock";
// CP_150, CP_160 C-1), as literals.
static const int16_t clock_steps_of[5] = {19, 23, 19, 1, 1};
static const int32_t clock_seconds_of[5] = {1, 1, 13, 270, 3240};
static const int16_t speed_of[5] = {0, 15, 250, 2, 24};

// want after spelljam_set_mode(0) from spelljamming: game.ship.speed's byte (9), the clock 19/1,
// spelljamming 0, the 20 streaks' active 0.
static void want_normal(void)
{
    WorldDgroup *d = &want_w.dgroup;
    d->ship_obj.speed = 9;
    d->ship_obj.spelljamming = 0;
    d->clock_steps = 19;
    d->clock_seconds = 1;
    for (int i = 0; i < 20; i++) {
        d->jam_streaks[i].active = 0;
    }
}

// The streaks active, so that mode 0's clearing shows.
static void streaks_on(void)
{
    for (int i = 0; i < 20; i++) {
        g_world.dgroup.jam_streaks[i].active = (int16_t)(100 + i);
    }
}

// ---------------------------------------------------------------------------- TR: the turns

// TR-1: each of the four turns, classes 0-5, turn_rate 2: at elapsed = the class's rate the ramp
// (heading +/- 2, rate 3), one later the full rate (+/- 13, 11, 9, 7, 5, 3; rate 1).
UTEST(helm, TR_1_ramp_and_full)
{
    for (size_t t = 0; t < COUNT(turns); t++) {
        int fn = turns[t];
        for (uint8_t m = 0; m < 6; m++) {
            for (uint32_t extra = 0; extra <= 1; extra++) {
                begin();
                ship_of(&g_world, fn)->maneuver = m;
                *rate_of(&g_sf3, fn) = 2;
                *helm_frame_of(&g_world, fn) = 1000u - rates[m] - extra;
                row_start();
                call(fn);
                want_heading(fn, sense_of(fn) * (extra != 0 ? rates[m] : 2));
                *rate_of(&want_s, fn) = extra != 0 ? 1 : 3;
                RESULT_IS("TR-1", 0);
                LOG_EMPTY();
            }
        }
    }
}

// TR-2: class 0's ramp (elapsed 5) on both sides of the increment and with the signed add:
// turn_rate 12 turns 12 and becomes 13; 13 turns 13 and stays; F0h turns -16 (a right turn to
// 1F0h) and stays F0h.
UTEST(helm, TR_2_increment)
{
    static const struct {
        uint8_t rate;
        int16_t heading;
        uint8_t after;
    } rows[3] = {{12, 0x20C, 13}, {13, 0x20D, 13}, {0xF0, 0x1F0, 0xF0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_sf3.turn_rate = rows[i].rate;
        g_world.game.helm_frame = 995;
        row_start();
        call(FN_RIGHT);
        want_w.dgroup.ship_obj.heading = rows[i].heading;
        want_s.turn_rate = rows[i].after;
        RESULT_IS("TR-2", 0);
        LOG_EMPTY();
    }
}

// TR-3: the elapsed frames 32-bit unsigned (the enemy's right turn, class 0, rate 2): elapsed 0
// ramps (102h, rate 3); helm frame 1001 wraps to FFFFFFFFh: full (10Dh, rate 1); elapsed 10000h
// full.
UTEST(helm, TR_3_elapsed_unsigned)
{
    static const struct {
        uint32_t frame;
        int16_t heading;
        uint8_t rate;
    } rows[3] = {{1000, 0x102, 3}, {1001, 0x10D, 1}, {1000u - 0x10000u, 0x10D, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_sf3.enemy_turn_rate = 2;
        g_world.game.enemy_helm_frame = rows[i].frame;
        row_start();
        call(FN_E_RIGHT);
        want_w.dgroup.enemy_obj.heading = rows[i].heading;
        want_s.enemy_turn_rate = rows[i].rate;
        RESULT_IS("TR-3", 0);
        LOG_EMPTY();
    }
}

// TR-4: class 5 (rate 3): helm_idle at frame 1000, then a right turn at each of 1001-1005: the
// headings 201h, 203h, 206h, 209h, 20Ch and the rates 2, 3, 3, 1, 1 (the ramp only at first).
UTEST(helm, TR_4_ramp_across_calls)
{
    static const int16_t headings[5] = {0x201, 0x203, 0x206, 0x209, 0x20C};
    static const uint8_t after[5] = {2, 3, 3, 1, 1};
    begin();
    g_world.game.ship.maneuver = 5;
    g_sf3.turn_rate = 7;
    helm_idle(&g_world, &g_sf3);
    EXPECT_EQ(N(1000), N(g_world.game.helm_frame));
    EXPECT_EQ(N(1), N(g_sf3.turn_rate));
    for (int i = 0; i < 5; i++) {
        g_world.dgroup.frame_count = (uint32_t)(1001 + i);
        row_start();
        call(FN_RIGHT);
        want_w.dgroup.ship_obj.heading = headings[i];
        want_s.turn_rate = after[i];
        RESULT_IS("TR-4", 0);
        LOG_EMPTY();
    }
}

// TR-5: the heading 16-bit, & 3FFh: 3FEh right by 5 (class 4, full) is 3; 1 left by 5 is 3FCh;
// 7FFFh right by 1 (the ramp at rate 1) is 0.
UTEST(helm, TR_5_heading_wrap)
{
    static const struct {
        int fn;
        int16_t from;
        uint8_t maneuver;
        uint32_t frame;
        int16_t to;
        uint8_t rate;
    } rows[3] = {{FN_RIGHT, 0x3FE, 4, 994, 3, 1},
                 {FN_LEFT, 1, 4, 994, 0x3FC, 1},
                 {FN_RIGHT, 0x7FFF, 0, 1000, 0, 2}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.ship_obj.heading = rows[i].from;
        g_world.game.ship.maneuver = rows[i].maneuver;
        g_world.game.helm_frame = rows[i].frame;
        row_start();
        call(rows[i].fn);
        want_w.dgroup.ship_obj.heading = rows[i].to;
        want_s.turn_rate = rows[i].rate;
        RESULT_IS("TR-5", 0);
        LOG_EMPTY();
    }
}

// TR-6: our turns' refusals, in order: no helmsman (also spelljamming 3, also maneuver 6: no
// fatal) is nav_message 4 alone; spelljamming 3 with the autopilot on is mode 0 (speed 9, the
// clock 19/1, the streaks cleared) and the autopilot off, heading and nav_message kept.
UTEST(helm, TR_6_refusals)
{
    for (int k = 0; k < 2; k++) {
        int fn = k == 0 ? FN_RIGHT : FN_LEFT;
        for (int v = 0; v < 3; v++) {
            begin();
            g_party.crew_positions[2] = 0;
            if (v == 1) {
                g_world.dgroup.ship_obj.spelljamming = 3;
            } else if (v == 2) {
                g_world.game.ship.maneuver = 6;
            }
            row_start();
            call(fn);
            want_w.dgroup.nav_message = 4;
            RESULT_IS("TR-6 helmsman", 0);
            LOG_EMPTY();
        }
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->ship_obj.spelljamming = 3;
        d->ship_obj.speed = 2;
        d->autopilot = 1;
        d->nav_message = 7;
        d->clock_steps = 1;
        d->clock_seconds = 270;
        streaks_on();
        row_start();
        call(fn);
        want_normal();
        want_w.dgroup.autopilot = 0;
        RESULT_IS("TR-6 jam", 0);
        LOG_EMPTY();
    }
}

// TR-7: a ram order (1 or 2) is broken off after our ramp (elapsed 1) and after a full turn
// (elapsed 14): ram_order 0, the line in 14h; ram_order 0 no line; a 26-letter captain without a
// NUL printed whole.
UTEST(helm, TR_7_ram_break)
{
    for (int k = 0; k < 2; k++) {
        int fn = k == 0 ? FN_RIGHT : FN_LEFT;
        for (uint8_t order = 0; order <= 2; order++) {
            for (int full = 0; full <= 1; full++) {
                begin();
                g_world.game.ram_order = order;
                g_world.game.helm_frame = full != 0 ? 986u : 999u;
                row_start();
                call(fn);
                want_heading(fn, sense_of(fn) * (full != 0 ? 13 : 1));
                want_s.turn_rate = full != 0 ? 1 : 2;
                want_w.game.ram_order = 0;
                RESULT_IS("TR-7", 0);
                EXPECT_TRUE(log_is(order != 0 ? BREAK_LINE : NULL));
            }
        }
        begin();
        g_world.game.ram_order = 1;
        memcpy(g_party.crew[0].name, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 26);
        row_start();
        call(fn);
        want_heading(fn, sense_of(fn));
        want_s.turn_rate = 2;
        want_w.game.ram_order = 0;
        RESULT_IS("TR-7 name", 0);
        EXPECT_TRUE(log_is("line: BREAKING OFF RAM ATTEMPT, ABCDEFGHIJKLMNOPQRSTUVWXYZ."));
    }
}

// TR-8: the enemy's turns have no refusal and no break: no helmsman, our spelljamming 3 and
// ram_order 1, they turn (the ramp: +/- 1, rate 2), ram_order kept, no line.
UTEST(helm, TR_8_enemy_no_refusal)
{
    for (int k = 0; k < 2; k++) {
        int fn = k == 0 ? FN_E_RIGHT : FN_E_LEFT;
        begin();
        g_party.crew_positions[2] = 0;
        g_world.dgroup.ship_obj.spelljamming = 3;
        g_world.game.ram_order = 1;
        row_start();
        call(fn);
        want_heading(fn, sense_of(fn));
        want_s.enemy_turn_rate = 2;
        RESULT_IS("TR-8", 0);
        LOG_EMPTY();
    }
}

// ------------------------------------------------------------------- SP: the speed changes

// want after a speed change of fn's side: speed + sense (then the row's bound), the frame 1000.
static void want_speed(int fn, int16_t speed)
{
    obj_of(&want_w, fn)->speed = speed;
    *speed_frame_of(&want_w, fn) = want_w.dgroup.frame_count;
}

// SP-1: each of the four, helm 0, classes 0-5: at elapsed = the wait (4, 8, ... 24) nothing; one
// later speed +/- 1 (ours 3, the enemy's 2) and the frame 1000.
UTEST(helm, SP_1_waits)
{
    for (size_t k = 0; k < COUNT(speeds); k++) {
        int fn = speeds[k];
        for (uint8_t m = 0; m < 6; m++) {
            for (uint32_t extra = 0; extra <= 1; extra++) {
                begin();
                ship_of(&g_world, fn)->maneuver = m;
                *speed_frame_of(&g_world, fn) = 1000u - waits[m] - extra;
                row_start();
                call(fn);
                if (extra != 0) {
                    want_speed(fn, (int16_t)(obj_of(&start_w, fn)->speed + sense_of(fn)));
                }
                RESULT_IS("SP-1", 0);
                LOG_EMPTY();
            }
        }
    }
}

// SP-2: helm 4 waits 4 whatever the class (class 5: 4 kept, 5 changed; maneuver 6 at 5 changed,
// no fatal: no table read); helm 3 at class 5 waits the table's 24 (24 kept, 25 changed).
UTEST(helm, SP_2_major_helm)
{
    static const struct {
        uint8_t helm, maneuver;
        uint32_t elapsed;
        bool change;
    } rows[5] = {
        {4, 5, 4, false}, {4, 5, 5, true}, {3, 5, 24, false}, {3, 5, 25, true}, {4, 6, 5, true}};
    for (size_t k = 0; k < COUNT(speeds); k++) {
        int fn = speeds[k];
        for (size_t i = 0; i < COUNT(rows); i++) {
            begin();
            ship_of(&g_world, fn)->helm = rows[i].helm;
            ship_of(&g_world, fn)->maneuver = rows[i].maneuver;
            *speed_frame_of(&g_world, fn) = 1000u - rows[i].elapsed;
            row_start();
            call(fn);
            if (rows[i].change) {
                want_speed(fn, (int16_t)(obj_of(&start_w, fn)->speed + sense_of(fn)));
            }
            RESULT_IS("SP-2", 0);
            LOG_EMPTY();
        }
    }
}

// SP-3: the elapsed frames 32-bit unsigned: speed frame 1001 wraps (changed); speed frame 0 at
// frame_count 10000h (changed, the frame 10000h).
UTEST(helm, SP_3_elapsed_unsigned)
{
    for (size_t k = 0; k < COUNT(speeds); k++) {
        int fn = speeds[k];
        for (int v = 0; v < 2; v++) {
            begin();
            if (v == 0) {
                *speed_frame_of(&g_world, fn) = 1001;
            } else {
                *speed_frame_of(&g_world, fn) = 0;
                g_world.dgroup.frame_count = 0x10000;
            }
            row_start();
            call(fn);
            want_speed(fn, (int16_t)(obj_of(&start_w, fn)->speed + sense_of(fn)));
            RESULT_IS("SP-3", 0);
            LOG_EMPTY();
        }
    }
}

// SP-4: our cap, game.ship.speed's byte sign-extended (elapsed 5): at 9 from 8 to 9 and from 9
// kept at 9 (the frame set); at FEh (-2) from 0 to -2; 7FFFh + 1 wraps to 8000h, not above 9:
// kept.
UTEST(helm, SP_4_our_cap)
{
    static const struct {
        uint8_t cap;
        int16_t from, to;
    } rows[4] = {{9, 8, 9}, {9, 9, 9}, {0xFE, 0, -2}, {9, 0x7FFF, -0x8000}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.game.ship.speed = rows[i].cap;
        g_world.dgroup.ship_obj.speed = rows[i].from;
        g_world.game.speed_frame = 995;
        row_start();
        call(FN_FASTER);
        want_speed(FN_FASTER, rows[i].to);
        RESULT_IS("SP-4", 0);
        LOG_EMPTY();
    }
}

// SP-5: the floors (elapsed 5): ours -reverse_speed_max (2: -1 and -2 to -2; 0: 0 to 0); the
// enemy's cap its speed byte (5: 4 and 5 to 5) and floor -2 (-1 and -2 to -2).
UTEST(helm, SP_5_bounds)
{
    static const struct {
        int fn;
        int16_t rsm, from, to;
    } rows[7] = {{FN_SLOWER, 2, -1, -2},  {FN_SLOWER, 2, -2, -2}, {FN_SLOWER, 0, 0, 0},
                 {FN_E_FASTER, 0, 4, 5},  {FN_E_FASTER, 0, 5, 5}, {FN_E_SLOWER, 0, -1, -2},
                 {FN_E_SLOWER, 0, -2, -2}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        int fn = rows[i].fn;
        begin();
        g_world.dgroup.reverse_speed_max = rows[i].rsm;
        obj_of(&g_world, fn)->speed = rows[i].from;
        *speed_frame_of(&g_world, fn) = 995;
        row_start();
        call(fn);
        want_speed(fn, rows[i].to);
        RESULT_IS("SP-5", 0);
        LOG_EMPTY();
    }
}

// SP-6: our speed's refusals (elapsed 5, ram_order 1): no helmsman is nav_message 4 alone for
// both; spelljamming 3: faster changes nothing at all, slower is mode 0 (speed 9, 19/1, the
// streaks cleared), the autopilot off and nav_message 6, no change and no break.
UTEST(helm, SP_6_refusals)
{
    for (int k = 0; k < 2; k++) {
        int fn = k == 0 ? FN_FASTER : FN_SLOWER;
        begin();
        g_party.crew_positions[2] = 0;
        g_world.game.speed_frame = 995;
        g_world.game.ram_order = 1;
        row_start();
        call(fn);
        want_w.dgroup.nav_message = 4;
        RESULT_IS("SP-6 helmsman", 0);
        LOG_EMPTY();

        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->ship_obj.spelljamming = 3;
        d->ship_obj.speed = 2;
        d->autopilot = 1;
        d->clock_steps = 1;
        d->clock_seconds = 270;
        g_world.game.speed_frame = 995;
        g_world.game.ram_order = 1;
        streaks_on();
        row_start();
        call(fn);
        if (fn == FN_SLOWER) {
            want_normal();
            want_w.dgroup.autopilot = 0;
            want_w.dgroup.nav_message = 6;
        }
        RESULT_IS("SP-6 jam", 0);
        LOG_EMPTY();
    }
}

// SP-7: slower breaks a ram order off after its change only (the line, ram_order 0); slower with
// no change due keeps it; faster's change keeps it.
UTEST(helm, SP_7_ram_break)
{
    static const struct {
        int fn;
        uint32_t frame;
        bool change, line;
    } rows[3] = {{FN_SLOWER, 995, true, true},
                 {FN_SLOWER, 999, false, false},
                 {FN_FASTER, 995, true, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.game.ram_order = 1;
        g_world.game.speed_frame = rows[i].frame;
        row_start();
        call(rows[i].fn);
        if (rows[i].change) {
            want_speed(rows[i].fn, (int16_t)(3 + sense_of(rows[i].fn)));
        }
        if (rows[i].line) {
            want_w.game.ram_order = 0;
        }
        RESULT_IS("SP-7", 0);
        EXPECT_TRUE(log_is(rows[i].line ? BREAK_LINE : NULL));
    }
}

// --------------------------------------------------------------------------- GL: the lines

// A lines row on our side (fn faster or slower): enemy_grapple_lines lines, grapple_lines other,
// spare crew spare, a change due (elapsed 5), the stream at the first seed with those d20s.
static void gl_ours(uint8_t lines, uint8_t other, int16_t spare, const int *d20s, int n,
                    int *utest_result)
{
    begin();
    g_world.game.enemy_grapple_lines = lines;
    g_world.game.grapple_lines = other;
    g_party.spare_crew = spare;
    g_world.game.speed_frame = 995;
    if (n > 0) {
        uint32_t seed = seed_for(d20s, n);
        ASSERT_NE(0u, seed);
        g_rand.seed = seed;
    }
}

// want after our lines held (nav_message 5, no change), the line byte as given.
static void want_held(uint8_t lines)
{
    want_w.game.enemy_grapple_lines = lines;
    want_w.dgroup.nav_message = 5;
}

// GL-1: our lines' entry and need (need 6 from the enemy's 60 tons): entry 0 with grapple_lines
// held: no draw, the change; lines 5 below 6: no draw (spare 3), the change, the bytes kept; 6:
// the loop (one member, d20 0: no cut, held); our 59 tons need 5: 5 loops; our 61 against 60 need
// 6: 5 does not; our 9 tons need 0 and our -15 need -1 (signed, truncating): 1 loops.
UTEST(helm, GL_1_entry_and_need)
{
    static const int none[1] = {0};
    static const struct {
        int16_t tonnage;
        uint8_t lines, other;
        int16_t spare;
        bool loop;
    } rows[7] = {{100, 0, 7, 3, false}, {100, 5, 7, 3, false}, {100, 6, 7, 1, true},
                 {59, 5, 7, 1, true},   {61, 5, 7, 3, false},  {9, 1, 7, 1, true},
                 {-15, 1, 7, 1, true}};
    for (int k = 0; k < 2; k++) {
        int fn = k == 0 ? FN_FASTER : FN_SLOWER;
        for (size_t i = 0; i < COUNT(rows); i++) {
            gl_ours(rows[i].lines, rows[i].other, rows[i].spare, none, rows[i].loop ? 1 : 0,
                    utest_result);
            g_world.game.ship.tonnage = rows[i].tonnage;
            row_start();
            call(fn);
            if (rows[i].loop) {
                want_held(rows[i].lines);
            } else {
                want_speed(fn, (int16_t)(3 + sense_of(fn)));
            }
            RESULT_IS("GL-1", rows[i].loop ? 1 : 0);
            LOG_EMPTY();
        }
    }
}

// GL-2: the loop's members (spare 3, the number 5, lines 9 held after): d20s (5, 4, 5) cut 2,
// (4, 4, 5) 1 (the last member's), (5, 5, 4) 2; spare 1 one draw, 0 and -1 none.
UTEST(helm, GL_2_members)
{
    static const struct {
        int16_t spare;
        int d20[3];
        int n;
        uint8_t after;
    } rows[6] = {{3, {5, 4, 5}, 3, 7}, {3, {4, 4, 5}, 3, 8}, {3, {5, 5, 4}, 3, 7},
                 {1, {5, 0, 0}, 1, 8}, {0, {0, 0, 0}, 0, 9}, {-1, {0, 0, 0}, 0, 9}};
    for (int k = 0; k < 2; k++) {
        int fn = k == 0 ? FN_FASTER : FN_SLOWER;
        for (size_t i = 0; i < COUNT(rows); i++) {
            gl_ours(9, 7, rows[i].spare, rows[i].d20, rows[i].n, utest_result);
            row_start();
            call(fn);
            want_held(rows[i].after);
            RESULT_IS("GL-2", rows[i].n);
            LOG_EMPTY();
        }
    }
}

// GL-3: the number attack - (10 - gunnery) at its sides (one member, lines 9): d20 4 below 5 no
// cut, 5 cuts; attack F6h (-10) with the enemy's gunnery 0 is -20: d20 0 cuts; gunnery FFh is
// 257: d20 19 does not.
UTEST(helm, GL_3_number)
{
    static const struct {
        int8_t attack;
        uint8_t gunnery;
        int d20;
        uint8_t after;
    } rows[4] = {{12, 3, 4, 9}, {12, 3, 5, 8}, {-10, 0, 0, 8}, {12, 0xFF, 19, 9}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        gl_ours(9, 7, 1, &rows[i].d20, 1, utest_result);
        g_world.game.crew_attack = rows[i].attack;
        g_world.game.enemy.gunnery = rows[i].gunnery;
        row_start();
        call(FN_FASTER);
        want_held(rows[i].after);
        RESULT_IS("GL-3", 1);
        LOG_EMPTY();
    }
}

// GL-4: still held after the loop: nav_message 5, no change; released by it (6 cut to 5, below
// 6): both line bytes 0 and the change in the same call.
UTEST(helm, GL_4_released)
{
    static const int cut[1] = {5};
    for (int k = 0; k < 2; k++) {
        int fn = k == 0 ? FN_FASTER : FN_SLOWER;
        gl_ours(6, 4, 1, cut, 1, utest_result);
        row_start();
        call(fn);
        want_w.game.enemy_grapple_lines = 0;
        want_w.game.grapple_lines = 0;
        want_speed(fn, (int16_t)(3 + sense_of(fn)));
        RESULT_IS("GL-4 released", 1);
        LOG_EMPTY();
    }
}

// GL-5: a fire aboard (fire 1, and 80h: the byte signed) skips the loop: no draw (spare 3), held.
UTEST(helm, GL_5_fire)
{
    static const int8_t fires[2] = {1, -128};
    for (int k = 0; k < 2; k++) {
        int fn = k == 0 ? FN_FASTER : FN_SLOWER;
        for (size_t i = 0; i < COUNT(fires); i++) {
            gl_ours(6, 4, 3, NULL, 0, utest_result);
            g_world.game.fire = fires[i];
            row_start();
            call(fn);
            want_held(6);
            RESULT_IS("GL-5", 0);
            LOG_EMPTY();
        }
    }
}

// GL-6: the byte wraps (lines 1, our 9 tons: need 0, spare 3, every d20 cuts): 1, 0, FFh, FEh,
// still held.
UTEST(helm, GL_6_byte_wrap)
{
    static const int all[3] = {19, 19, 19};
    gl_ours(1, 4, 3, all, 3, utest_result);
    g_world.game.ship.tonnage = 9;
    row_start();
    call(FN_FASTER);
    want_held(0xFE);
    RESULT_IS("GL-6", 3);
    LOG_EMPTY();
}

// GL-7: the enemy's lines. enemy_helm_slower on grapple_lines (8; enemy_grapple_lines 7 kept)
// with its spare 2, enemy_crew_attack 11 against our gunnery 2 (the number 3) and its own fire:
// d20s (2, 3), the last member's cut, 7 held (no message, no change); enemy_fire 1 no draw; our
// fire 1 does not stop it. enemy_helm_faster: entry on enemy_grapple_lines (0: no loop, the
// change, though grapple_lines 8 is held: GD-1.0.1 §13), then the measure and the cut on
// grapple_lines (1 and 8: d20s (2, 3) cut to 7, held, enemy_grapple_lines kept); released (6 cut
// to 5): both bytes 0 and the change. [DR-1.0.1 #252] enemy_helm_slower too: grapple_lines 6, the
// lines needed, with enemy_fire 1 held (the audit's CMP-5c42abeb: 6 above 6 is not, and the
// change); released from 6 cut to 5 with enemy_grapple_lines 7: both bytes 0 and the change (the
// audit's CONST-deb9c491, CONST-eb9309a4, DEL-e671dccb).
UTEST(helm, GL_7_enemy_lines)
{
    static const int last[2] = {2, 3};
    static const int one[1] = {3};
    static const struct {
        int fn;
        uint8_t entry, lines;
        int16_t spare;
        int8_t enemy_fire, fire;
        const int *d20;
        int n;
        uint8_t after_entry, after;
        bool change;
    } rows[8] = {
        {FN_E_SLOWER, 7, 8, 2, 0, 0, last, 2, 7, 7, false},
        {FN_E_SLOWER, 7, 8, 2, 1, 0, NULL, 0, 7, 8, false},
        {FN_E_SLOWER, 7, 8, 2, 0, 1, last, 2, 7, 7, false},
        {FN_E_SLOWER, 7, 6, 2, 1, 0, NULL, 0, 7, 6, false},
        {FN_E_SLOWER, 7, 6, 1, 0, 0, one, 1, 0, 0, true},
        {FN_E_FASTER, 0, 8, 2, 0, 0, NULL, 0, 0, 8, true},
        {FN_E_FASTER, 1, 8, 2, 0, 0, last, 2, 1, 7, false},
        {FN_E_FASTER, 1, 6, 1, 0, 0, one, 1, 0, 0, true},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.game.enemy_grapple_lines = rows[i].entry;
        g_world.game.grapple_lines = rows[i].lines;
        g_world.enemy_crew.enemy_spare_crew = rows[i].spare;
        g_world.game.enemy_fire = rows[i].enemy_fire;
        g_world.game.fire = rows[i].fire;
        g_party.spare_crew = 9;
        g_world.game.enemy_speed_frame = 995;
        if (rows[i].n > 0) {
            uint32_t seed = seed_for(rows[i].d20, rows[i].n);
            ASSERT_NE(0u, seed);
            g_rand.seed = seed;
        }
        row_start();
        call(rows[i].fn);
        want_w.game.enemy_grapple_lines = rows[i].after_entry;
        want_w.game.grapple_lines = rows[i].after;
        if (rows[i].change) {
            want_speed(rows[i].fn, (int16_t)(2 + sense_of(rows[i].fn)));
        }
        RESULT_IS("GL-7", rows[i].n);
        LOG_EMPTY();
    }
}

// GL-8 is every lines row's draw count (one per member walked) and every other row's untouched
// stream: result_is checks both in each row.

// ------------------------------------------------------------- TC: helm_turn_to_course

// TC-1: d = heading - course (heading 0, turn_rate 4): course 0 and 3F3h (d 13) idle (helm_frame
// 1000, rate 1); 3F2h (14) and 200h port (3FCh, rate 5); 1FFh (201h), 1 (3FFh) and 0Dh (3F3h)
// starboard (4): the dead band only to port.
UTEST(helm, TC_1_bands)
{
    static const struct {
        uint16_t course;
        int turn;
    } rows[7] = {{0, 0}, {0x3F3, 0}, {0x3F2, -1}, {0x200, -1}, {0x1FF, 1}, {1, 1}, {0x0D, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.ship_obj.heading = 0;
        g_world.dgroup.course_heading = rows[i].course;
        g_sf3.turn_rate = 4;
        row_start();
        call(FN_COURSE);
        if (rows[i].turn == 0) {
            want_w.game.helm_frame = 1000;
            want_s.turn_rate = 1;
        } else {
            want_w.dgroup.ship_obj.heading = rows[i].turn > 0 ? 4 : 0x3FC;
            want_s.turn_rate = 5;
        }
        RESULT_IS("TC-1", 0);
        LOG_EMPTY();
    }
}

// TC-2: the turns' ramp and full rate (class 0, turn_rate 2, heading 0): course 100h starboard,
// 300h port; at elapsed 13 the ramp (2, 3FEh; rate 3), at 14 the full 13 (0Dh, 3F3h; rate 1).
UTEST(helm, TC_2_ramp_and_full)
{
    static const struct {
        uint16_t course;
        uint32_t frame;
        int16_t heading;
        uint8_t rate;
    } rows[4] = {
        {0x100, 987, 2, 3}, {0x300, 987, 0x3FE, 3}, {0x100, 986, 0x0D, 1}, {0x300, 986, 0x3F3, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.ship_obj.heading = 0;
        g_world.dgroup.course_heading = rows[i].course;
        g_world.game.helm_frame = rows[i].frame;
        g_sf3.turn_rate = 2;
        row_start();
        call(FN_COURSE);
        want_w.dgroup.ship_obj.heading = rows[i].heading;
        want_s.turn_rate = rows[i].rate;
        RESULT_IS("TC-2", 0);
        LOG_EMPTY();
    }
}

// TC-3: no helmsman: a turn either way is nav_message 4 alone; the idle band is helm_idle
// (helm_frame 1000, rate 1), no message.
UTEST(helm, TC_3_no_helmsman)
{
    static const uint16_t courses[3] = {0x100, 0x300, 0};
    for (size_t i = 0; i < COUNT(courses); i++) {
        begin();
        g_party.crew_positions[2] = 0;
        g_world.dgroup.ship_obj.heading = 0;
        g_world.dgroup.course_heading = courses[i];
        g_sf3.turn_rate = 4;
        row_start();
        call(FN_COURSE);
        if (courses[i] != 0) {
            want_w.dgroup.nav_message = 4;
        } else {
            want_w.game.helm_frame = 1000;
            want_s.turn_rate = 1;
        }
        RESULT_IS("TC-3", 0);
        LOG_EMPTY();
    }
}

// TC-4: no break and no spelljamming test: ram_order 1 turns (starboard ramp: 1, rate 2) and is
// kept, no line; spelljamming 3 turns, the mode kept.
UTEST(helm, TC_4_no_break_no_jam)
{
    for (int v = 0; v < 2; v++) {
        begin();
        g_world.dgroup.ship_obj.heading = 0;
        g_world.dgroup.course_heading = 0x100;
        if (v == 0) {
            g_world.game.ram_order = 1;
        } else {
            g_world.dgroup.ship_obj.spelljamming = 3;
        }
        row_start();
        call(FN_COURSE);
        want_w.dgroup.ship_obj.heading = 1;
        want_s.turn_rate = 2;
        RESULT_IS("TC-4", 0);
        LOG_EMPTY();
    }
}

// TC-5: d stays negative after + 400h (heading 0, course 8000h): idle; heading 3FFh, course 0 is
// d 3FFh: starboard, 3FFh + 4 wraps to 3.
UTEST(helm, TC_5_wraps)
{
    begin();
    g_world.dgroup.ship_obj.heading = 0;
    g_world.dgroup.course_heading = 0x8000;
    g_sf3.turn_rate = 4;
    row_start();
    call(FN_COURSE);
    want_w.game.helm_frame = 1000;
    want_s.turn_rate = 1;
    RESULT_IS("TC-5 idle", 0);
    LOG_EMPTY();

    begin();
    g_world.dgroup.ship_obj.heading = 0x3FF;
    g_world.dgroup.course_heading = 0;
    g_sf3.turn_rate = 4;
    row_start();
    call(FN_COURSE);
    want_w.dgroup.ship_obj.heading = 3;
    want_s.turn_rate = 5;
    RESULT_IS("TC-5 right", 0);
    LOG_EMPTY();
}

// ------------------------------------------------------------------- EI: enemy_helm_idle

// EI-1: enemy_helm_frame the frame count (12345678h), enemy_turn_rate 9 to 1; our helm frame and
// rate kept.
UTEST(helm, EI_1_idle)
{
    begin();
    g_world.dgroup.frame_count = 0x12345678u;
    g_sf3.enemy_turn_rate = 9;
    g_world.game.helm_frame = 77;
    g_sf3.turn_rate = 6;
    row_start();
    call(FN_E_IDLE);
    want_w.game.enemy_helm_frame = 0x12345678u;
    want_s.enemy_turn_rate = 1;
    RESULT_IS("EI-1", 0);
    LOG_EMPTY();
}

// ------------------------------------------------------------------ JM: jam_mode_auto_select

// want after the auto select's mode m: jam_mode, spelljamming, the speed and the clock.
static void want_jam(uint8_t m)
{
    want_w.dgroup.jam_mode = m;
    want_w.dgroup.ship_obj.spelljamming = m;
    want_w.dgroup.ship_obj.speed = speed_of[m];
    want_w.dgroup.clock_steps = clock_steps_of[m];
    want_w.dgroup.clock_seconds = clock_seconds_of[m];
}

// Planet i at system offset (sx, sy) and cell offset (cx, 0) from our ship (at the origin).
static void planet_at(int i, int32_t sx, int32_t sy, int32_t cx)
{
    SPACE_POS *p = &g_world.dgroup.planets[i].pos;
    p->sys_x = sx;
    p->sys_y = sy;
    p->cell_x = cx;
}

// JM-1: the sun's warning: mode 3 (speed 2, the clock 1/270) with planet_count 9: no walk, no
// fatal.
UTEST(helm, JM_1_sun)
{
    begin();
    g_world.dgroup.sun_warning = 1;
    g_world.dgroup.planet_count = 9;
    row_start();
    call(FN_JAM);
    want_jam(3);
    RESULT_IS("JM-1", 0);
    LOG_EMPTY();
}

// JM-2: the nearest planet's dist_approx (max + min / 4): (10, 0) 3, (49, 0) 3, (50, 0) 4, (9, 0)
// near (its cells 0: mode 1), (9, 4) 10: 3; no planet 4.
UTEST(helm, JM_2_far)
{
    static const struct {
        uint8_t count;
        int32_t sx, sy;
        uint8_t mode;
    } rows[6] = {{1, 10, 0, 3}, {1, 49, 0, 3}, {1, 50, 0, 4},
                 {1, 9, 0, 1},  {1, 9, 4, 3},  {0, 0, 0, 4}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.planet_count = rows[i].count;
        planet_at(0, rows[i].sx, rows[i].sy, 0);
        row_start();
        call(FN_JAM);
        want_jam(rows[i].mode);
        RESULT_IS("JM-2", 0);
        LOG_EMPTY();
    }
}

// JM-3: near, the cells decide: 6999 mode 1, 7000 and 29000 mode 2, 29001 mode 3.
UTEST(helm, JM_3_cells)
{
    static const struct {
        int32_t cx;
        uint8_t mode;
    } rows[4] = {{6999, 1}, {7000, 2}, {29000, 2}, {29001, 3}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.planet_count = 1;
        planet_at(0, 0, 0, rows[i].cx);
        row_start();
        call(FN_JAM);
        want_jam(rows[i].mode);
        RESULT_IS("JM-3", 0);
        LOG_EMPTY();
    }
}

// JM-4: the walk: planet 1 nearer (3 against 5) is taken (its cells 29001: 3); at a tie the first
// stays (its cells 100: 1); planet 2, nearest but past planet_count 2, is not read (3).
UTEST(helm, JM_4_walk)
{
    static const struct {
        int32_t s0, c0, s1, c1;
        uint8_t mode;
    } rows[2] = {{5, 100, 3, 29001, 3}, {5, 100, 5, 29001, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.planet_count = 2;
        planet_at(0, rows[i].s0, 0, rows[i].c0);
        planet_at(1, rows[i].s1, 0, rows[i].c1);
        row_start();
        call(FN_JAM);
        want_jam(rows[i].mode);
        RESULT_IS("JM-4", 0);
        LOG_EMPTY();
    }
    begin();
    g_world.dgroup.planet_count = 2;
    planet_at(0, 20, 0, 0);
    planet_at(1, 30, 0, 0);
    planet_at(2, 0, 0, 0);
    row_start();
    call(FN_JAM);
    want_jam(3);
    RESULT_IS("JM-4 count", 0);
    LOG_EMPTY();
}

// JM-5: the shipped game's planet_count 8, the count-8 side of X-11's boundary
// (review cycle 1, finding 1): planets 0-6 far and each nearer than the last (sys offsets 66 down
// to 60, alone mode 4); planet 7, the last one walked, is nearest and decides: (10, 0) mode 3; at
// offset 0 with cells 100 mode 1. No fatal.
UTEST(helm, JM_5_count_8)
{
    static const struct {
        int32_t s7, c7;
        uint8_t mode;
    } rows[2] = {{10, 0, 3}, {0, 100, 1}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        g_world.dgroup.planet_count = 8;
        for (int i = 0; i < 7; i++) {
            planet_at(i, 66 - i, 0, 0);
        }
        planet_at(7, rows[r].s7, 0, rows[r].c7);
        row_start();
        call(FN_JAM);
        want_jam(rows[r].mode);
        RESULT_IS("JM-5", 0);
        LOG_EMPTY();
    }
}

// -------------------------------------------------------------- AL: course_align_to_waypoint

// The ship and route[0] with distinct fields; aligned 3, last 77, message 4.
static void al_begin(uint16_t course)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->ship_obj.pos = (SPACE_POS){21, 22, 23, 24, 25, 26};
    d->route[0] = (SPACE_POS){11, 12, 13, 14, 1500, 2500};
    d->route[1] = (SPACE_POS){31, 32, 33, 34, 3500, 4500};
    d->course_heading = course;
    d->course_aligned = 3;
    d->course_last_dist = 77;
    d->course_message = 4;
}

// want after the align: aligned + 1, last 25000, x and y 0, the cells, the sys along the travel
// (north and south sys_x, east and west sys_y) from the waypoint, the quadrant the course, the
// message + bump.
static void want_aligned(uint16_t quadrant, int32_t cx, int32_t cy, const SPACE_POS *wp, int bump)
{
    WorldDgroup *d = &want_w.dgroup;
    SPACE_POS *pos = &d->ship_obj.pos;
    d->course_aligned = (uint8_t)(d->course_aligned + 1u);
    d->course_last_dist = 25000;
    pos->x = 0;
    pos->y = 0;
    pos->cell_x = cx;
    pos->cell_y = cy;
    if (quadrant == 0 || quadrant == 0x200) {
        pos->sys_x = wp->sys_x;
    } else {
        pos->sys_y = wp->sys_y;
    }
    d->course_heading = quadrant;
    d->course_message = (uint8_t)(d->course_message + bump);
}

// AL-1: each quadrant on both sides of its bounds: 0 and 80h north (cells (0, -25000), sys_x),
// 81h and 180h east ((-25000, 0), sys_y), 181h and 280h south ((0, 25000), sys_x), 281h and 380h
// west ((25000, 0), sys_y), 381h and FFFFh north; the other sys kept; the message + 1 but at 0
// (the degrees differ).
UTEST(helm, AL_1_quadrants)
{
    static const struct {
        uint16_t course, quadrant;
        int32_t cx, cy;
        int bump;
    } rows[10] = {{0, 0, 0, -25000, 0},        {0x80, 0, 0, -25000, 1},
                  {0x81, 0x100, -25000, 0, 1}, {0x180, 0x100, -25000, 0, 1},
                  {0x181, 0x200, 0, 25000, 1}, {0x280, 0x200, 0, 25000, 1},
                  {0x281, 0x300, 25000, 0, 1}, {0x380, 0x300, 25000, 0, 1},
                  {0x381, 0, 0, -25000, 1},    {0xFFFF, 0, 0, -25000, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        al_begin(rows[i].course);
        row_start();
        call(FN_ALIGN);
        want_aligned(rows[i].quadrant, rows[i].cx, rows[i].cy, &start_w.dgroup.route[0],
                     rows[i].bump);
        RESULT_IS("AL-1", 0);
        LOG_EMPTY();
    }
}

// AL-2: the message by the degrees (heading << 12 / 11651): north from 2 (0 degrees) none, from 3
// (1) + 1; east (100h is 89 degrees) from FDh (88) + 1, FEh (89) none, 100h none, 101h (90) + 1;
// message FFh bumped wraps to 0; aligned FFh wraps to 0.
UTEST(helm, AL_2_message)
{
    static const struct {
        uint16_t course, quadrant;
        int32_t cx, cy;
        int bump;
    } rows[6] = {{2, 0, 0, -25000, 0},         {3, 0, 0, -25000, 1},
                 {0xFD, 0x100, -25000, 0, 1},  {0xFE, 0x100, -25000, 0, 0},
                 {0x100, 0x100, -25000, 0, 0}, {0x101, 0x100, -25000, 0, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        al_begin(rows[i].course);
        row_start();
        call(FN_ALIGN);
        want_aligned(rows[i].quadrant, rows[i].cx, rows[i].cy, &start_w.dgroup.route[0],
                     rows[i].bump);
        RESULT_IS("AL-2", 0);
        LOG_EMPTY();
    }
    al_begin(3);
    g_world.dgroup.course_message = 0xFF;
    g_world.dgroup.course_aligned = 0xFF;
    row_start();
    call(FN_ALIGN);
    want_aligned(0, 0, -25000, &start_w.dgroup.route[0], 1);
    EXPECT_EQ(N(0), N(want_w.dgroup.course_message));
    EXPECT_EQ(N(0), N(want_w.dgroup.course_aligned));
    RESULT_IS("AL-2 wrap", 0);
    LOG_EMPTY();
}

// AL-3: route_leg 1 takes route[1]'s sys (north: sys_x 3500; east: sys_y 4500).
UTEST(helm, AL_3_leg_1)
{
    static const uint16_t courses[2] = {0, 0x100};
    for (size_t i = 0; i < COUNT(courses); i++) {
        al_begin(courses[i]);
        g_world.dgroup.route_leg = 1;
        row_start();
        call(FN_ALIGN);
        want_aligned(courses[i], i == 0 ? 0 : -25000, i == 0 ? -25000 : 0, &start_w.dgroup.route[1],
                     0);
        RESULT_IS("AL-3", 0);
        LOG_EMPTY();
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

// A fresh SCRATCH/<leaf>/trace session, its folder into dir.
static void trace_open(const char *leaf, char *dir, size_t size)
{
    char root[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(dir, size, "%s/trace", root);
    if (!host_remove_tree(root) || !host_make_dirs(dir)) {
        exit(98);
    }
    trace_enable(dir);
    trace_begin_run("SF3");
}

// TRC-1: each of the twelve once, in the originals' order: functions.tsv one call each, the
// ranks rising (SJ_TRACE_FN first in each).
UTEST(helm, TRC_1_functions)
{
    begin();
    char dir[PATH_LEN];
    trace_open("trc1", dir, sizeof dir);
    World *w = &g_world;
    helm_turn_right();
    helm_slower();
    helm_turn_left();
    helm_faster(w, &g_party, &g_rand);
    enemy_helm_idle(w, &g_sf3);
    enemy_helm_turn_right(w, &g_sf3);
    enemy_helm_slower(w, &g_rand);
    enemy_helm_turn_left(w, &g_sf3);
    enemy_helm_faster(w, &g_rand);
    course_align_to_waypoint(w);
    jam_mode_auto_select();
    w->dgroup.course_heading = 0x100;
    helm_turn_to_course(w, &g_party, &g_sf3);
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[12] = {"helm_turn_right",      "helm_slower",
                                          "helm_turn_left",       "helm_faster",
                                          "enemy_helm_idle",      "enemy_helm_turn_right",
                                          "enemy_helm_slower",    "enemy_helm_turn_left",
                                          "enemy_helm_faster",    "course_align_to_waypoint",
                                          "jam_mode_auto_select", "helm_turn_to_course"};
    long prev = 0;
    for (int i = 0; i < 12; i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_EQ(N(1), N(calls));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    host_free(text);
}

// TRC-2: a session of helm_faster with spare 2, helm_slower with spare 1, enemy_helm_slower and
// enemy_helm_faster with the enemy's spare 1, all on g_rand and all held: rand.tsv exactly the
// five draws, each named by its function.
UTEST(helm, TRC_2_draws)
{
    begin();
    SF3_GAME *game = &g_world.game;
    game->enemy_grapple_lines = 20;
    game->grapple_lines = 20;
    g_world.enemy_crew.enemy_spare_crew = 1;
    char wanted[512];
    size_t len = (size_t)snprintf(wanted, sizeof wanted, "run\tkind\tfunction\tvalue\n");
    static const char *const names[5] = {"helm_faster", "helm_faster", "helm_slower",
                                         "enemy_helm_slower", "enemy_helm_faster"};
    for (int i = 1; i <= 5; i++) {
        len += (size_t)snprintf(wanted + len, sizeof wanted - len, "0\tdraw\t%s\t%ld\n",
                                names[i - 1], (long)draw_at(SEED, i));
    }
    char dir[PATH_LEN];
    trace_open("trc2", dir, sizeof dir);
    g_party.spare_crew = 2;
    helm_faster(&g_world, &g_party, &g_rand);
    g_party.spare_crew = 1;
    helm_slower();
    enemy_helm_slower(&g_world, &g_rand);
    enemy_helm_faster(&g_world, &g_rand);
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    bool same = size == len && memcmp(text, wanted, len) == 0;
    if (!same) {
        fprintf(stderr, "--- got\n%.*s--- expected\n%s---\n", (int)size, text, wanted);
    }
    EXPECT_TRUE(same);
    host_free(text);
}

#endif

#else

// --------------------------------------------------- suite helm_exit: one process for each case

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

// The fatal rows' start: begin, empty shutdown slots. [maintenance #389]
static void exit_begin(void)
{
    begin();
    shutdown_init();
}

// X-1 to X-4: maneuver 6 at each of our four's table read (helm 0; elapsed 5 for the speeds).
UTEST(helm_exit, X_1_faster_maneuver_6)
{
    (void)utest_result;
    exit_begin();
    g_world.game.ship.maneuver = 6;
    g_world.game.speed_frame = 995;
    mark("X-1");
    helm_faster(&g_world, &g_party, &g_rand);
    fatal_returned();
}

UTEST(helm_exit, X_2_slower_maneuver_6)
{
    (void)utest_result;
    exit_begin();
    g_world.game.ship.maneuver = 6;
    g_world.game.speed_frame = 995;
    mark("X-2");
    helm_slower();
    fatal_returned();
}

UTEST(helm_exit, X_3_left_maneuver_6)
{
    (void)utest_result;
    exit_begin();
    g_world.game.ship.maneuver = 6;
    mark("X-3");
    helm_turn_left();
    fatal_returned();
}

UTEST(helm_exit, X_4_right_maneuver_6)
{
    (void)utest_result;
    exit_begin();
    g_world.game.ship.maneuver = 6;
    mark("X-4");
    helm_turn_right();
    fatal_returned();
}

// X-5: maneuver FFh (the original's signed index -1) in helm_turn_right.
UTEST(helm_exit, X_5_right_maneuver_ff)
{
    (void)utest_result;
    exit_begin();
    g_world.game.ship.maneuver = 0xFF;
    mark("X-5");
    helm_turn_right();
    fatal_returned();
}

// X-6: maneuver 6 in helm_turn_to_course's turn (heading 0, course 100h: starboard).
UTEST(helm_exit, X_6_course_maneuver_6)
{
    (void)utest_result;
    exit_begin();
    g_world.game.ship.maneuver = 6;
    g_world.dgroup.ship_obj.heading = 0;
    g_world.dgroup.course_heading = 0x100;
    mark("X-6");
    helm_turn_to_course(&g_world, &g_party, &g_sf3);
    fatal_returned();
}

// X-7 to X-10: the enemy's maneuver 6 at each of its four's table read.
UTEST(helm_exit, X_7_enemy_faster_maneuver_6)
{
    (void)utest_result;
    exit_begin();
    g_world.game.enemy.maneuver = 6;
    g_world.game.enemy_speed_frame = 995;
    mark("X-7");
    enemy_helm_faster(&g_world, &g_rand);
    fatal_returned();
}

UTEST(helm_exit, X_8_enemy_slower_maneuver_6)
{
    (void)utest_result;
    exit_begin();
    g_world.game.enemy.maneuver = 6;
    g_world.game.enemy_speed_frame = 995;
    mark("X-8");
    enemy_helm_slower(&g_world, &g_rand);
    fatal_returned();
}

UTEST(helm_exit, X_9_enemy_left_maneuver_6)
{
    (void)utest_result;
    exit_begin();
    g_world.game.enemy.maneuver = 6;
    mark("X-9");
    enemy_helm_turn_left(&g_world, &g_sf3);
    fatal_returned();
}

UTEST(helm_exit, X_10_enemy_right_maneuver_6)
{
    (void)utest_result;
    exit_begin();
    g_world.game.enemy.maneuver = 6;
    mark("X-10");
    enemy_helm_turn_right(&g_world, &g_sf3);
    fatal_returned();
}

// X-11: jam_mode_auto_select with planet_count 9 (no sun warning): the walk reaches planet 8.
UTEST(helm_exit, X_11_planets_9)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.planet_count = 9;
    for (int i = 0; i < 8; i++) {
        g_world.dgroup.planets[i].pos.sys_x = 1000 + i;
    }
    mark("X-11");
    jam_mode_auto_select();
    fatal_returned();
}

// X-12, X-13: course_align_to_waypoint at leg 2 and at leg FFh (signed -1).
UTEST(helm_exit, X_12_align_leg_2)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.route_leg = 2;
    mark("X-12");
    course_align_to_waypoint(&g_world);
    fatal_returned();
}

UTEST(helm_exit, X_13_align_leg_ff)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.route_leg = 0xFF;
    mark("X-13");
    course_align_to_waypoint(&g_world);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_helm: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
