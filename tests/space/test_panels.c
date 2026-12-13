// [DR-1.0.1 #235] [DR-1.0.1 #243] space.panels (TA-1.0.1.8 §4.1, §4.4, §4.6, §8, §12 seam 3, AD-4,
// AD-17, AD-18; GD-1.0.1 RL-1, RL-8, Q-15, §13 "The ram aim"; coding plan CP_235 §4): game/space's
// combat_button_press, nspace_button_press and rumor_pick_index (SJ_decomp src/sf3/OVL37.c and
// SF3's disassembly, linear 79500-7958D and 799C0-79EF8; docs/game/sf3-crew.md "The button panels",
// "RAM and SHEAR", "The rumour pick", "Quirks"; CP_235 F-1 to F-10's readings written in as
// literals).
//
// Every case starts from the program image of every module the three touch (begin), in virtual
// time on a fixed clock, with the identity font (advance 4) for every font and a 320 x 200 target
// current. The log holds, in call order ([maintenance #389] no hook), "line: <text>" for each
// EV_TEXT_LINE with the colour it was drawn in and "box: <text>" for each EV_MESSAGE_BOX. The
// presses run on the globals (TA-1.0.1.8 §12 seam 3) from the press base (pb, CP_235 §4 PB); each
// row snapshots g_world with its own fields set (want_w) and checks it byte for byte after the
// press (world_is), the log in order, the stream after exactly its draws (seed_after) and the
// dispatcher's reset (reset_is: state 0, no active control, default -1, the crafted control's
// bounds). rumor_pick_index runs on a local World and stream (TA-1.0.1.8 AD-4). Every expected
// value is a literal or a draw of the test's own Borland generator at its index (roll_at); the
// seeds come from seed_for over that generator (a row whose seed is not found fails). Nothing
// expected is computed by src/.
//
// Built a second time with SPACE_PANELS_EXITS as test_space_panels_exits, whose panels_exit case
// ends the process; CTest runs it through tests/app/expect_exit.cmake. It writes its marker "<ID>
// ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to run
// without SDL's dummy video driver, which keeps every fatal's box on stderr. TRC-1 exists only
// under SJPORT_TRACE and writes its session into SCRATCH/trc1.
//
// [DR-1.0.1 #236] T-4.2 ports weapons_select_dialog (coding plan CP_236 §4 PN-1): CB-1 leaves 1Ah
// out, and PN-1 presses it with test_menus.c's sandbox start (SJPORT_GAME_DIR the installation,
// lib_init(3), save_op_buffer a static block; skipped without it) and ESC pushed at the dialog's
// open, which the observer sees as passthrough 7.
//
// [DR-1.0.1 #243] T-5.1 ports parley_run (coding plan CP_243 D-7 PN-2): CB-1 leaves 1Ch out, and
// PN-2 presses it twice: on the press base beyond 2000 (the line in 07h), and with PN-1's sandbox
// start (g_save_buffer a static block too) at 2000, ESC pushed at the negotiation's open, which
// the observer sees as parley_buttons set.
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

#if !defined(SPACE_PANELS_EXITS) && defined(SJPORT_TRACE)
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

// An entry with its colour (NO_COLOR for a name or a box).
static void log_add(const char *text, int color)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
        log_colors[log_n] = color;
    }
    log_n++;
}

#ifndef SPACE_PANELS_EXITS
// AM-5's reading at RAM's accepted line: ram_order and the stream's seed there (the plain build's).
static bool am5_seen;
static uint8_t am5_order;
static uint32_t am5_seed;

static const char T_ATTEMPT_RAM[] = "ATTEMPTING TO RAM CAP'N!";
#endif

// The subscriber: each printed line with its colour, each box's text; AM-5's reading.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_TEXT_LINE && ev->text != NULL) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_add(line, g_gfx_color & 0xFF);
#ifndef SPACE_PANELS_EXITS
        if (strcmp(ev->text, T_ATTEMPT_RAM) == 0) {
            am5_seen = true;
            am5_order = g_world.game.ram_order;
            am5_seed = g_rand.seed;
        }
#endif
    } else if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line, NO_COLOR);
    }
}

// ------------------------------------------------------------------------------ the start

static FONT *f_one;
static DRAWBUF *tgt;
static GADGET ctl;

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

// The press base (CP_235 §4 PB): our ship in-cell (0, 0), cells (3, 4), squares (5, 6), heading
// 100h, speed 2, not spelljamming; the enemy in our cell at (1000, 0), present; no planet and no
// debris (spelljam_start's collision test finds the enemy alone); ram_type 1, our tonnage 100, our
// ship's speed 5, maneuver 0, helm 0; the enemy's tonnage 60 and gunnery 3; position_thac0[2] 12
// (n 5); the helmsman's position 2; the captain "CAPT", gender 0; frame_count 12345h, speed_frame
// and helm_frame 0, reverse_speed_max 2; enemy_tactic_time 777, enemy_tactic 6 (no fight start),
// gui_event_pending 1, ram_order 0, ram_aim_offset 77, rigging_hits_dealt 0, no weapon, the small
// arms not ready, no spare crew, the autopilot on, the clock 7FFFh/7FFFh; g_screen_buttons one
// crafted control at (40, 50), 20 x 10, with the dispatcher's state 4, it active and default 7; the
// scene's turn_rate 5; g_rand's seed SEED.
static void pb(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    SPACE_POS ours = {0, 0, 3, 4, 5, 6};
    SPACE_POS theirs = {1000, 0, 3, 4, 5, 6};
    d->ship_obj.pos = ours;
    d->ship_obj.heading = 0x100;
    d->ship_obj.speed = 2;
    d->ship_obj.spelljamming = 0;
    d->enemy_obj.pos = theirs;
    d->enemy_present = 1;
    d->planet_count = 0;
    d->debris_max = 0;
    g->ship.ram_type = 1;
    g->ship.tonnage = 100;
    g->ship.speed = 5;
    g->ship.maneuver = 0;
    g->ship.helm = 0;
    g->enemy.tonnage = 60;
    g->enemy.gunnery = 3;
    g_party.position_thac0[2] = 12;
    g_party.crew_positions[2] = 2;
    memset(g_party.crew[0].name, 0, sizeof g_party.crew[0].name);
    memcpy(g_party.crew[0].name, "CAPT", 5);
    g_party.crew[0].gender = 0;
    g_party.spare_crew = 0;
    d->frame_count = 0x12345;
    g->speed_frame = 0;
    g->helm_frame = 0;
    d->reverse_speed_max = 2;
    g->enemy_tactic_time = 777;
    g->enemy_tactic = 6;
    d->gui_event_pending = 1;
    g->ram_order = 0;
    g->ram_aim_offset = 77;
    g->rigging_hits_dealt = 0;
    g->small_arms_ready = 0;
    d->autopilot = 1;
    d->clock_steps = 0x7FFF;
    d->clock_seconds = 0x7FFF;
    memset(&ctl, 0, sizeof ctl);
    ctl.id = 0x50;
    ctl.type = 1;
    ctl.x = 40;
    ctl.y = 50;
    ctl.w = 20;
    ctl.h = 10;
    g_screen_buttons = &ctl;
    g_gui_state = 4;
    g_gui_active = &ctl;
    g_gui_default_id = 7;
    g_sf3.turn_rate = 5;
    g_rand.seed = SEED;
}

// Every module the three touch at its program image, in virtual time at 0 on the fixed clock, the
// identity font, the target current, the log empty, the press base. [maintenance #389]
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
    tgt = drawbuf_create(W, H, 0, 50, 1024, 10, &pos, &margin);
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
#ifndef SPACE_PANELS_EXITS
    am5_seen = false;
#endif
    pb();
}

// ------------------------------------------------------------------------------ the generator

#ifndef SPACE_PANELS_EXITS

// Borland's generator, the test's own.
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

// A roll a seed must give: draw i by k within lo to hi.
typedef struct Roll {
    int i;
    int32_t k, lo, hi;
} Roll;

// The first seed from 1 whose draws give every roll (want in rising i), each candidate's draws
// walked once; 0 when none below the bound.
static uint32_t seed_for(const Roll *want, size_t n)
{
    for (uint32_t s = 1; s < 100000000u; s++) {
        uint32_t x = s;
        int at = 0;
        bool ok = true;
        for (size_t j = 0; ok && j < n; j++) {
            while (at < want[j].i) {
                x = lcg(x);
                at++;
            }
            int32_t r = (int32_t)((x >> 16) & 0x7FFF) * want[j].k / 0x8000;
            ok = r >= want[j].lo && r <= want[j].hi;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

// The seed after n draws; the i-th draw (1-based) and its roll of k (r x k / 8000h, C's truncating
// division).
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

static int32_t roll_at(uint32_t seed, int i, int32_t k) { return draw_at(seed, i) * k / 0x8000; }

#define SEED_OF(w) seed_for((w), COUNT(w))

// ------------------------------------------------------------------------------ the checks

static World want_w;

// The World now, as the row's expectation to edit.
static void want_now(void) { memcpy(&want_w, &g_world, sizeof want_w); }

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

// The log exactly want's n entries in order, each line in 14h (the whole log on stderr if not).
static bool log_is(const char *row, const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0 &&
             (strncmp(want[i], "line: ", 6) != 0 || log_colors[i] == 0x14);
    }
    if (!ok) {
        fprintf(stderr, "%s: log (%zu):\n", row, log_n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %s [%d]\n", log_names[i], log_colors[i]);
        }
    }
    return ok;
}

// CB-3: the dispatcher's reset: state 0, no active control, default -1, the bounds the crafted
// control's (40, 50)-(60, 60).
static bool reset_is(const char *row)
{
    bool ok = g_gui_state == 0 && g_gui_active == NULL && g_gui_default_id == -1 &&
              g_gui_bounds_x1 == 40 && g_gui_bounds_y1 == 50 && g_gui_bounds_x2 == 60 &&
              g_gui_bounds_y2 == 60;
    if (!ok) {
        fprintf(stderr, "%s: no reset (state %u, default %d, bounds %d %d %d %d)\n", row,
                (unsigned)g_gui_state, g_gui_default_id, g_gui_bounds_x1, g_gui_bounds_y1,
                g_gui_bounds_x2, g_gui_bounds_y2);
    }
    return ok;
}

// The row's whole check after a press from seed: the World, the log (want's n entries), the
// stream after exactly draws, the reset.
static bool after_is(const char *row, const char *const *want, size_t n, uint32_t seed, int draws)
{
    bool ok = world_is(row);
    ok = log_is(row, want, n) && ok;
    if (seed_after(seed, draws) != g_rand.seed) {
        fprintf(stderr, "%s: the stream is not %d draws on\n", row, draws);
        ok = false;
    }
    return reset_is(row) && ok;
}

// The row's check with one line (NULL: none).
static bool after_line(const char *row, const char *line, uint32_t seed, int draws)
{
    const char *one[1] = {line};
    return after_is(row, one, line != NULL ? 1 : 0, seed, draws);
}

// A press on seed, the log emptied first.
static void press(int16_t id, uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    combat_button_press(id);
}

static void ns_press(int16_t id, uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    nspace_button_press(id);
}

// The lines (F-10's strings; the callees' from CP_230 and CP_160).
static const char L_SORRY[] = "line: SORRY, CAP'N, NO WEAPONS READY.";
static const char L_NO_CREW[] = "line: NO CREW AVAILABLE TO GRAPPLE.";
static const char L_JAM_CLOSE[] = "line: SORRY CAPT, TOO CLOSE TO A SHIP TO SPELLJAM.";
static const char L_RAM[] = "line: ATTEMPTING TO RAM CAP'N!";
static const char L_SHEAR[] = "line: ATTEMPTING A SHEAR ATTACK CAP'N!";
static const char L_SMALL[] = "line: ENEMY SHIP TOO SMALL TO RAM.";
static const char L_RAM_FAR[] = "line: THE ENEMY SHIP IS TOO FAR AWAY TO RAM.";
static const char L_RAM_CLOSE[] = "line: THE ENEMY SHIP IS TOO CLOSE TO RAM.";
static const char L_NO_RAM_SIR[] = "line: BUT, SIR. THIS SHIP DOESN'T HAVE A RAM.";
static const char L_NO_RAM_MAAM[] = "line: BUT, M'AAM. THIS SHIP DOESN'T HAVE A RAM.";
static const char L_NO_RIGGING[] = "line: THEY HAVEN'T ANY RIGGING LEFT TO SHEAR!";
static const char L_SHEAR_FAR[] = "line: THE ENEMY SHIP IS TOO FAR AWAY TO SHEAR.";
static const char L_SHEAR_CLOSE[] = "line: THE ENEMY SHIP IS TOO CLOSE TO SHEAR.";

// A RAM or SHEAR press's start in want_w: enemy_tactic_time the frame count, the pending flag 0.
static void want_pressed(void)
{
    want_w.game.enemy_tactic_time = 0x12345;
    want_w.dgroup.gui_event_pending = 0;
}

// The seed of RAM's d20 at most 5 (n 5: no offset roll), the base's accepted RAM.
static uint32_t seed_no_aim(void)
{
    static const Roll want[1] = {{1, 20, 0, 5}};
    return SEED_OF(want);
}

// ======================================================================= combat_button_press

// CB-1, CB-3 (CP_235 F-1): each of 14h-1Fh on the base, 15h with a d20 at most 5: its callee's or
// its own effect; enemy_tactic_time 12345h for 14h, 15h, 16h, 1Bh, 1Ch, else 777; the pending flag
// 0 for 14h-17h, 1Ah-1Ch, else 1; no draw but 15h's one; the reset after each.
UTEST(panels, CB_1_each_button)
{
    uint32_t seed = seed_no_aim();
    ASSERT_NE(N(0), N(seed));
    for (int16_t id = 0x14; id <= 0x1F; id++) {
        // [DR-1.0.1 #236] 1Ah opens the ported dialog: PN-1. [DR-1.0.1 #243] 1Ch the ported
        // parley: PN-2.
        if (id == 0x1A || id == 0x1C) {
            continue;
        }
        begin();
        want_now();
        bool tactic = id == 0x14 || id == 0x15 || id == 0x16 || id == 0x1B || id == 0x1C;
        bool cleared = (id >= 0x14 && id <= 0x17) || (id >= 0x1A && id <= 0x1C);
        if (tactic) {
            want_w.game.enemy_tactic_time = 0x12345;
        }
        if (cleared) {
            want_w.dgroup.gui_event_pending = 0;
        }
        const char *entry = NULL;
        int draws = 0;
        int turn_rate = 5;
        switch (id) {
        case 0x14:
            entry = L_SORRY;
            break;
        case 0x15:
            want_w.game.ram_order = 1;
            want_w.game.ram_aim_offset = 0;
            entry = L_RAM;
            draws = 1;
            break;
        case 0x16:
            want_w.game.ram_order = 2;
            entry = L_SHEAR;
            break;
        case 0x17:
            entry = L_JAM_CLOSE;
            break;
        case 0x18:
            want_w.dgroup.ship_obj.speed = 3;
            want_w.game.speed_frame = 0x12345;
            break;
        case 0x19:
            want_w.dgroup.autopilot = 0;
            want_w.dgroup.clock_steps = 19;
            want_w.dgroup.clock_seconds = 1;
            break;
        case 0x1B:
            entry = L_NO_CREW;
            break;
        case 0x1C:
            entry = "parley_run";
            break;
        case 0x1D:
            want_w.dgroup.ship_obj.heading = 0xF3;
            turn_rate = 1;
            break;
        case 0x1E:
            want_w.dgroup.ship_obj.speed = 1;
            want_w.game.speed_frame = 0x12345;
            break;
        default:
            want_w.dgroup.ship_obj.heading = 0x10D;
            turn_rate = 1;
            break;
        }
        press(id, seed);
        char row[32];
        snprintf(row, sizeof row, "CB-1 %02Xh", (unsigned)id);
        EXPECT_TRUE(after_line(row, entry, seed, draws));
        EXPECT_EQ(N(turn_rate), N(g_sf3.turn_rate));
    }
}

// [DR-1.0.1 #236] PN-1's observer: ESC pushed once at the dialog's open (passthrough 7 seen).
static bool pn_seen7;
static bool pn_pushed;
static uint8_t pn_op[22000];

static void pn_time(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    if (pn_pushed || kbd_set_passthrough(-1) != 7) {
        return;
    }
    pn_seen7 = true;
    HostInput make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
    pn_pushed = host_push_input(&make) && host_push_input(&brk);
}

// [DR-1.0.1 #236] PN-1 (CP_236 §4; TA-1.0.1.8 §4.6): 1Ah on the base with the sandbox and ESC at
// the open: the dialog ran (passthrough 7 seen, 0 after), no stub's name, the pending flag 0,
// enemy_tactic_time 777 and the World otherwise as it was, no draw, CB-3's reset.
UTEST(panels, PN_1_weapons_dialog)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    if (dir == NULL || dir[0] == '\0') {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's OPSF.MSH");
    }
    begin();
    host_use_virtual_time(&clock_1993, pn_time, NULL);
    ASSERT_TRUE(content_set_installation(dir));
    lib_init(3);
    shutdown_init();
    // lib_init's start-up set its own screen: the target, the fonts and the colours again.
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, 1024, 10, &pos, &margin);
    ASSERT_TRUE(tgt != NULL);
    drawbuf_select(tgt);
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    pb();
    memset(pn_op, 0xEE, sizeof pn_op);
    g_sf3.save_op_buffer = pn_op;
    pn_seen7 = false;
    pn_pushed = false;
    want_now();
    want_w.dgroup.gui_event_pending = 0;
    press(0x1A, SEED);
    EXPECT_TRUE(pn_seen7);
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
    EXPECT_EQ(N(777), N(g_world.game.enemy_tactic_time));
    EXPECT_TRUE(after_line("PN-1", NULL, SEED, 0));
}

// [DR-1.0.1 #243] PN-2's observer: ESC pushed once at the negotiation's open (parley_buttons set).
static bool pn2_seen;
static bool pn2_pushed;
static uint8_t pn2_sf[24000];

static void pn2_time(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    if (pn2_pushed || g_sf3.parley_buttons == NULL) {
        return;
    }
    pn2_seen = true;
    HostInput make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
    pn2_pushed = host_push_input(&make) && host_push_input(&brk);
}

// [DR-1.0.1 #243] PN-2 (CP_243 D-7; TA-1.0.1.8 §4.7): 1Ch on the base (a) at enemy_dist 2001: the
// line "TOO FAR AWAY TO HAIL." in 07h, enemy_tactic_time 12345h, the pending flag 0, no stub's
// name, no draw, the timer resumed, CB-3's reset; (b) with PN-1's sandbox start at 2000 and ESC at
// the open: the parley ran (parley_buttons seen, NULL after), no stub's name, the pending flag 0,
// enemy_tactic_time 12345h and the World otherwise as it was, no draw, CB-3's reset.
UTEST(panels, PN_2_hail)
{
    begin();
    g_world.dgroup.enemy_dist = 2001;
    want_now();
    want_w.game.enemy_tactic_time = 0x12345;
    want_w.dgroup.gui_event_pending = 0;
    press(0x1C, SEED);
    EXPECT_TRUE(world_is("PN-2 a"));
    EXPECT_EQ(N(1), N(log_n));
    EXPECT_STREQ("line: TOO FAR AWAY TO HAIL.", log_names[0]);
    EXPECT_EQ(N(0x07), N(log_colors[0]));
    EXPECT_EQ(SEED, g_rand.seed);
    EXPECT_EQ(N(0), N(g_timer_suspended));
    EXPECT_TRUE(reset_is("PN-2 a"));

    const char *dir = getenv("SJPORT_GAME_DIR");
    if (dir == NULL || dir[0] == '\0') {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: PN-2 (b) needs the sandbox's SFNEG.BTN");
    }
    begin();
    host_use_virtual_time(&clock_1993, pn2_time, NULL);
    ASSERT_TRUE(content_set_installation(dir));
    lib_init(3);
    shutdown_init();
    // lib_init's start-up set its own screen: the target, the fonts and the colours again.
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, 1024, 10, &pos, &margin);
    ASSERT_TRUE(tgt != NULL);
    drawbuf_select(tgt);
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    pb();
    g_world.dgroup.enemy_dist = 2000;
    memset(pn_op, 0xEE, sizeof pn_op);
    memset(pn2_sf, 0xEE, sizeof pn2_sf);
    g_sf3.save_op_buffer = pn_op;
    g_save_buffer = pn2_sf;
    pn2_seen = false;
    pn2_pushed = false;
    want_now();
    want_w.game.enemy_tactic_time = 0x12345;
    want_w.dgroup.gui_event_pending = 0;
    press(0x1C, SEED);
    EXPECT_TRUE(pn2_seen);
    EXPECT_TRUE(g_sf3.parley_buttons == NULL);
    EXPECT_EQ(N(0), N(g_timer_suspended));
    EXPECT_TRUE(after_line("PN-2 b", NULL, SEED, 0));
}

// CB-2, CB-3: ids 13h, 20h, -1 and 7FFFh: nothing but the reset.
UTEST(panels, CB_2_outside)
{
    static const int16_t ids[4] = {0x13, 0x20, -1, 0x7FFF};
    for (size_t i = 0; i < COUNT(ids); i++) {
        begin();
        want_now();
        press(ids[i], SEED);
        EXPECT_TRUE(after_line("CB-2", NULL, SEED, 0));
        EXPECT_EQ(N(5), N(g_sf3.turn_rate));
    }
}

// ======================================================================= nspace_button_press

// NB-1, CB-3 (CP_235 F-7): 14h-19h on the base: CB-1's 17h, 18h, 19h, 1Dh, 1Eh and 1Fh in that
// order; the pending flag 1 and enemy_tactic_time 777 in every row; the reset.
UTEST(panels, NB_1_each_button)
{
    for (int16_t id = 0x14; id <= 0x19; id++) {
        begin();
        want_now();
        const char *entry = NULL;
        int turn_rate = 5;
        switch (id) {
        case 0x14:
            entry = L_JAM_CLOSE;
            break;
        case 0x15:
            want_w.dgroup.ship_obj.speed = 3;
            want_w.game.speed_frame = 0x12345;
            break;
        case 0x16:
            want_w.dgroup.autopilot = 0;
            want_w.dgroup.clock_steps = 19;
            want_w.dgroup.clock_seconds = 1;
            break;
        case 0x17:
            want_w.dgroup.ship_obj.heading = 0xF3;
            turn_rate = 1;
            break;
        case 0x18:
            want_w.dgroup.ship_obj.speed = 1;
            want_w.game.speed_frame = 0x12345;
            break;
        default:
            want_w.dgroup.ship_obj.heading = 0x10D;
            turn_rate = 1;
            break;
        }
        ns_press(id, SEED);
        char row[32];
        snprintf(row, sizeof row, "NB-1 %02Xh", (unsigned)id);
        EXPECT_TRUE(after_line(row, entry, SEED, 0));
        EXPECT_EQ(N(turn_rate), N(g_sf3.turn_rate));
    }
}

// NB-2: ids 13h, 1Ah and -1: the reset only.
UTEST(panels, NB_2_outside)
{
    static const int16_t ids[3] = {0x13, 0x1A, -1};
    for (size_t i = 0; i < COUNT(ids); i++) {
        begin();
        want_now();
        ns_press(ids[i], SEED);
        EXPECT_TRUE(after_line("NB-2", NULL, SEED, 0));
    }
}

// ======================================================================= RAM

// RM-1 (CP_235 F-2): ram_type 0, the enemy in another system square: the no-ram line with SIR for
// gender 0, M'AAM for 1 and FFh; ram_order kept; the tactic time set, the pending flag 0.
UTEST(panels, RM_1_no_ram)
{
    static const struct {
        uint8_t gender;
        const char *line;
    } rows[3] = {{0, L_NO_RAM_SIR}, {1, L_NO_RAM_MAAM}, {0xFF, L_NO_RAM_MAAM}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.game.ship.ram_type = 0;
        g_world.dgroup.enemy_obj.pos.sys_x = 6;
        g_party.crew[0].gender = rows[i].gender;
        want_now();
        want_pressed();
        press(0x15, SEED);
        EXPECT_TRUE(after_line("RM-1", rows[i].line, SEED, 0));
    }
}

// RM-2 (CP_235 F-2): the size test, the enemy 1000 away: (enemy x 10, low 16 bits, signed) / ours
// 0 too small, else accepted (a d20 at most 5: offset 0, one draw). Enemy 9 / 10 of 100; 6554
// (65540 cut to 4); 3277 (32770 cut to -32766); -10; ours -100 with 10; ours 7 / 11 with 1;
// ram_type 2 and 4 with 9; ram_type 3 with enemy 1 and ours 0 (no size test, no fatal).
UTEST(panels, RM_2_size)
{
    static const struct {
        int16_t enemy, ours;
        uint8_t ram_type;
        bool accepted;
    } rows[11] = {{9, 100, 1, false},   {10, 100, 1, true},  {6554, 100, 1, false},
                  {3277, 100, 1, true}, {-10, 100, 1, true}, {10, -100, 1, true},
                  {1, 7, 1, true},      {1, 11, 1, false},   {9, 100, 2, false},
                  {9, 100, 4, false},   {1, 0, 3, true}};
    uint32_t seed = seed_no_aim();
    ASSERT_NE(N(0), N(seed));
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        SF3_GAME *g = &g_world.game;
        g->enemy.tonnage = rows[i].enemy;
        g->ship.tonnage = rows[i].ours;
        g->ship.ram_type = rows[i].ram_type;
        want_now();
        want_pressed();
        if (rows[i].accepted) {
            want_w.game.ram_order = 1;
            want_w.game.ram_aim_offset = 0;
        }
        press(0x15, seed);
        char row[32];
        snprintf(row, sizeof row, "RM-2 row %zu", i);
        EXPECT_TRUE(
            after_line(row, rows[i].accepted ? L_RAM : L_SMALL, seed, rows[i].accepted ? 1 : 0));
    }
}

// RM-3: the size refusal comes before the reach gate: 9 tons in another system square.
UTEST(panels, RM_3_small_before_gate)
{
    begin();
    g_world.game.enemy.tonnage = 9;
    g_world.dgroup.enemy_obj.pos.sys_x = 6;
    want_now();
    want_pressed();
    press(0x15, SEED);
    EXPECT_TRUE(after_line("RM-3", L_SMALL, SEED, 0));
}

// RM-4 (CP_235 F-3): the reach gate. Silent (no line, no draw, ram_order 0): the enemy's sys_x + 1,
// + 10000h; sys_y + 1; cell_x - 2, + 2, + 10001h; cell_y + 2. Accepted, each 1000 from us by
// space_pos_common_frame's rule (the 50000 quirk: a lower cell + 15536, a higher -15536 - v):
// cell_x + 1 at x -16536, cell_x - 1 at x -14536, cell_y + 1 at y -16536; our cell_x 0 with the
// enemy's -2^31 at x -14536 (Borland's labs(-2^31) passes).
UTEST(panels, RM_4_gate)
{
    static const struct {
        int32_t dsys_x, dsys_y, dcell_x, dcell_y, x, y;
        bool accepted;
    } rows[10] = {
        {1, 0, 0, 0, 1000, 0, false},   {0x10000, 0, 0, 0, 1000, 0, false},
        {0, 1, 0, 0, 1000, 0, false},   {0, 0, -2, 0, 1000, 0, false},
        {0, 0, 2, 0, 1000, 0, false},   {0, 0, 0x10001, 0, 1000, 0, false},
        {0, 0, 0, 2, 1000, 0, false},   {0, 0, 1, 0, -16536, 0, true},
        {0, 0, -1, 0, -14536, 0, true}, {0, 0, 0, 1, 0, -16536, true},
    };
    uint32_t seed = seed_no_aim();
    ASSERT_NE(N(0), N(seed));
    for (size_t i = 0; i < COUNT(rows) + 1; i++) {
        begin();
        SPACE_POS *e = &g_world.dgroup.enemy_obj.pos;
        bool accepted = true;
        if (i < COUNT(rows)) {
            e->sys_x += rows[i].dsys_x;
            e->sys_y += rows[i].dsys_y;
            e->cell_x += rows[i].dcell_x;
            e->cell_y += rows[i].dcell_y;
            e->x = rows[i].x;
            e->y = rows[i].y;
            accepted = rows[i].accepted;
        } else {
            g_world.dgroup.ship_obj.pos.cell_x = 0;
            e->cell_x = INT32_MIN;
            e->x = -14536;
        }
        want_now();
        want_pressed();
        if (accepted) {
            want_w.game.ram_order = 1;
            want_w.game.ram_aim_offset = 0;
        }
        press(0x15, seed);
        char row[32];
        snprintf(row, sizeof row, "RM-4 row %zu", i);
        EXPECT_TRUE(after_line(row, accepted ? L_RAM : NULL, seed, accepted ? 1 : 0));
    }
}

// RM-5 (CP_235 F-4): the distance: the enemy at (625, 0) close, (626, 0) and (2999, 0) accepted,
// (3000, 0) far, (0, 0) close; ours at (-23170, -23170) with the enemy at (23171, 23171): the
// squares' sum wraps to 9266, d 96, close.
UTEST(panels, RM_5_distance)
{
    static const struct {
        int32_t ox, oy, ex, ey;
        const char *line;
    } rows[6] = {{0, 0, 625, 0, L_RAM_CLOSE}, {0, 0, 626, 0, L_RAM},
                 {0, 0, 2999, 0, L_RAM},      {0, 0, 3000, 0, L_RAM_FAR},
                 {0, 0, 0, 0, L_RAM_CLOSE},   {-23170, -23170, 23171, 23171, L_RAM_CLOSE}};
    uint32_t seed = seed_no_aim();
    ASSERT_NE(N(0), N(seed));
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->ship_obj.pos.x = rows[i].ox;
        d->ship_obj.pos.y = rows[i].oy;
        d->enemy_obj.pos.x = rows[i].ex;
        d->enemy_obj.pos.y = rows[i].ey;
        want_now();
        want_pressed();
        bool accepted = rows[i].line == L_RAM;
        if (accepted) {
            want_w.game.ram_order = 1;
            want_w.game.ram_aim_offset = 0;
        }
        press(0x15, seed);
        char row[32];
        snprintf(row, sizeof row, "RM-5 row %zu", i);
        EXPECT_TRUE(after_line(row, rows[i].line, seed, accepted ? 1 : 0));
    }
}

// RM-6: ram_order 2 and offset 77 before: accepted with the offset roll (ram_order 1, the new
// offset, two draws); refused too far (ram_order 2 and offset 77 kept).
UTEST(panels, RM_6_order_replaced)
{
    static const Roll aim[1] = {{1, 20, 6, 19}};
    uint32_t seed = SEED_OF(aim);
    ASSERT_NE(N(0), N(seed));
    begin();
    g_world.game.ram_order = 2;
    want_now();
    want_pressed();
    want_w.game.ram_order = 1;
    want_w.game.ram_aim_offset = (uint8_t)(roll_at(seed, 2, 1024) & 0xFF);
    press(0x15, seed);
    EXPECT_TRUE(after_line("RM-6 accepted", L_RAM, seed, 2));
    begin();
    g_world.game.ram_order = 2;
    g_world.dgroup.enemy_obj.pos.x = 3000;
    want_now();
    want_pressed();
    press(0x15, seed);
    EXPECT_TRUE(after_line("RM-6 refused", L_RAM_FAR, seed, 0));
}

// ======================================================================= the ram aim

// One accepted RAM with thac0 and the enemy's gunnery on seed: rolled, the offset the second
// draw's byte and two draws; else offset 0 and one draw.
static bool aim_row(const char *row, uint8_t thac0, uint8_t gunnery, uint32_t seed, bool rolled)
{
    begin();
    g_party.position_thac0[2] = thac0;
    g_world.game.enemy.gunnery = gunnery;
    want_now();
    want_pressed();
    want_w.game.ram_order = 1;
    want_w.game.ram_aim_offset = rolled ? (uint8_t)(roll_at(seed, 2, 1024) & 0xFF) : 0;
    press(0x15, seed);
    return after_line(row, L_RAM, seed, rolled ? 2 : 1);
}

// AM-1 (CP_235 F-5; GD §13 "The ram aim"): n 5: a d20 of 5 no roll (offset 0, one draw); 6 the
// roll (offset the low byte of draw 2 x 1024 / 8000h, two draws).
UTEST(panels, AM_1_n)
{
    static const Roll five[1] = {{1, 20, 5, 5}};
    static const Roll six[1] = {{1, 20, 6, 6}};
    uint32_t s5 = SEED_OF(five);
    uint32_t s6 = SEED_OF(six);
    ASSERT_NE(N(0), N(s5));
    ASSERT_NE(N(0), N(s6));
    EXPECT_TRUE(aim_row("AM-1 5", 12, 3, s5, false));
    EXPECT_TRUE(aim_row("AM-1 6", 12, 3, s6, true));
}

// AM-2: thac0 6 (n -1) with a d20 of 0: the roll; 26 (n 19) with 19: none; 25 (n 18) with 19: the
// roll.
UTEST(panels, AM_2_bounds)
{
    static const Roll zero[1] = {{1, 20, 0, 0}};
    static const Roll top[1] = {{1, 20, 19, 19}};
    uint32_t s0 = SEED_OF(zero);
    uint32_t s19 = SEED_OF(top);
    ASSERT_NE(N(0), N(s0));
    ASSERT_NE(N(0), N(s19));
    EXPECT_TRUE(aim_row("AM-2 n -1", 6, 3, s0, true));
    EXPECT_TRUE(aim_row("AM-2 n 19", 26, 3, s19, false));
    EXPECT_TRUE(aim_row("AM-2 n 18", 25, 3, s19, true));
}

// AM-3: the bytes unsigned: thac0 200 (n 193) and gunnery F0h (n 242), each with a d20 of 19: no
// roll (a signed read would make n negative and roll).
UTEST(panels, AM_3_unsigned)
{
    static const Roll top[1] = {{1, 20, 19, 19}};
    uint32_t s19 = SEED_OF(top);
    ASSERT_NE(N(0), N(s19));
    EXPECT_TRUE(aim_row("AM-3 thac0", 200, 3, s19, false));
    EXPECT_TRUE(aim_row("AM-3 gunnery", 12, 0xF0, s19, false));
}

// AM-4: the offset's byte: draw 2's r / 32 of 255, 256 and 700 gives 255, 0 and 188.
UTEST(panels, AM_4_byte)
{
    static const struct {
        int32_t roll;
        uint8_t offset;
    } rows[3] = {{255, 255}, {256, 0}, {700, 188}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        Roll want[2] = {{1, 20, 6, 19}, {2, 1024, rows[i].roll, rows[i].roll}};
        uint32_t seed = seed_for(want, 2);
        ASSERT_NE(N(0), N(seed));
        begin();
        want_now();
        want_pressed();
        want_w.game.ram_order = 1;
        want_w.game.ram_aim_offset = rows[i].offset;
        press(0x15, seed);
        EXPECT_TRUE(after_line("AM-4", L_RAM, seed, 2));
    }
}

// AM-5: the order: at "ATTEMPTING TO RAM CAP'N!" ram_order is already 1 and the stream is still at
// the seed (the aim's draws after the line).
UTEST(panels, AM_5_order)
{
    static const Roll aim[1] = {{1, 20, 6, 19}};
    uint32_t seed = SEED_OF(aim);
    ASSERT_NE(N(0), N(seed));
    begin();
    press(0x15, seed);
    EXPECT_TRUE(am5_seen);
    EXPECT_EQ(N(1), N(am5_order));
    EXPECT_EQ(N(seed), N(am5_seed));
    EXPECT_EQ(N(seed_after(seed, 2)), N(g_rand.seed));
}

// ======================================================================= SHEAR

// SH-1 (CP_235 F-6): rigging_hits_dealt 1 accepted (ram_order 2, offset 77 kept, no draw); 2 and
// FFh the rigging refusal, ram_order kept.
UTEST(panels, SH_1_rigging)
{
    static const uint8_t hits[3] = {1, 2, 0xFF};
    for (size_t i = 0; i < COUNT(hits); i++) {
        begin();
        g_world.game.rigging_hits_dealt = hits[i];
        want_now();
        want_pressed();
        if (hits[i] == 1) {
            want_w.game.ram_order = 2;
        }
        press(0x16, SEED);
        EXPECT_TRUE(after_line("SH-1", hits[i] == 1 ? L_SHEAR : L_NO_RIGGING, SEED, 0));
    }
}

// SH-2 (F-4): the enemy at 625 too close, 626 and 2999 accepted, 3000 too far.
UTEST(panels, SH_2_distance)
{
    static const struct {
        int32_t x;
        const char *line;
    } rows[4] = {{625, L_SHEAR_CLOSE}, {626, L_SHEAR}, {2999, L_SHEAR}, {3000, L_SHEAR_FAR}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.enemy_obj.pos.x = rows[i].x;
        want_now();
        want_pressed();
        if (rows[i].line == L_SHEAR) {
            want_w.game.ram_order = 2;
        }
        press(0x16, SEED);
        EXPECT_TRUE(after_line("SH-2", rows[i].line, SEED, 0));
    }
}

// SH-3: no ram, an enemy of 1 ton and ours 0: accepted (no ram or size test, no fatal).
UTEST(panels, SH_3_no_size_test)
{
    begin();
    g_world.game.ship.ram_type = 0;
    g_world.game.enemy.tonnage = 1;
    g_world.game.ship.tonnage = 0;
    want_now();
    want_pressed();
    want_w.game.ram_order = 2;
    press(0x16, SEED);
    EXPECT_TRUE(after_line("SH-3", L_SHEAR, SEED, 0));
}

// SH-4 (F-3): the enemy's sys_x + 1: silent; the tactic time 12345h, the pending flag 0.
UTEST(panels, SH_4_gate)
{
    begin();
    g_world.dgroup.enemy_obj.pos.sys_x = 6;
    want_now();
    want_pressed();
    press(0x16, SEED);
    EXPECT_TRUE(after_line("SH-4", NULL, SEED, 0));
}

// ======================================================================= rumor_pick_index

static World tw;
static BorlandRand trng;

// rumor_pick_index on the local World (rumor_next next) and stream (seed); g_world and g_rand
// must stay as they were (RP-5).
static int16_t pick(uint8_t next, uint32_t seed)
{
    memset(&tw, 0, sizeof tw);
    tw.game.rumor_next = next;
    trng.seed = seed;
    return rumor_pick_index(&tw, &trng);
}

// The local World with rumor_next next and nothing else.
static bool tw_is(uint8_t next)
{
    static World zero;
    memset(&zero, 0, sizeof zero);
    zero.game.rumor_next = next;
    return memcmp(&zero, &tw, sizeof tw) == 0;
}

// RP-1 (CP_235 F-8): rumor_next 0: a d100 of 9 gives 0, rumor_next 1, one draw; 10 gives 10 +
// roll(2, 70), rumor_next 0, two draws.
UTEST(panels, RP_1_bands)
{
    static const Roll nine[1] = {{1, 100, 9, 9}};
    static const Roll ten[1] = {{1, 100, 10, 10}};
    uint32_t s9 = SEED_OF(nine);
    uint32_t s10 = SEED_OF(ten);
    ASSERT_NE(N(0), N(s9));
    ASSERT_NE(N(0), N(s10));
    EXPECT_EQ(N(0), N(pick(0, s9)));
    EXPECT_TRUE(tw_is(1));
    EXPECT_EQ(N(seed_after(s9, 1)), N(trng.seed));
    EXPECT_EQ(N(10 + roll_at(s10, 2, 70)), N(pick(0, s10)));
    EXPECT_TRUE(tw_is(0));
    EXPECT_EQ(N(seed_after(s10, 2)), N(trng.seed));
}

// RP-2: sequential from 8 (8, rumor_next 9), 9 (9, 0: the wrap at 10), 10 (10, 11), FFh (255, 0).
UTEST(panels, RP_2_sequential)
{
    static const Roll seq[1] = {{1, 100, 0, 9}};
    uint32_t seed = SEED_OF(seq);
    ASSERT_NE(N(0), N(seed));
    static const struct {
        uint8_t from, next;
    } rows[4] = {{8, 9}, {9, 0}, {10, 11}, {0xFF, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        EXPECT_EQ(N(rows[i].from), N(pick(rows[i].from, seed)));
        EXPECT_TRUE(tw_is(rows[i].next));
        EXPECT_EQ(N(seed_after(seed, 1)), N(trng.seed));
    }
}

// RP-3: random: draw 2's roll of 70 at 0 gives 10, at 69 gives 79.
UTEST(panels, RP_3_random)
{
    static const Roll lo[2] = {{1, 100, 10, 99}, {2, 70, 0, 0}};
    static const Roll hi[2] = {{1, 100, 10, 99}, {2, 70, 69, 69}};
    uint32_t s_lo = SEED_OF(lo);
    uint32_t s_hi = SEED_OF(hi);
    ASSERT_NE(N(0), N(s_lo));
    ASSERT_NE(N(0), N(s_hi));
    EXPECT_EQ(N(10), N(pick(3, s_lo)));
    EXPECT_TRUE(tw_is(3));
    EXPECT_EQ(N(79), N(pick(3, s_hi)));
    EXPECT_TRUE(tw_is(3));
    EXPECT_EQ(N(seed_after(s_hi, 2)), N(trng.seed));
}

// RP-4: three sequential calls from 8: 8, 9, then 0 with rumor_next 1 (the last call's own value).
UTEST(panels, RP_4_carried)
{
    static const Roll seq[3] = {{1, 100, 0, 9}, {2, 100, 0, 9}, {3, 100, 0, 9}};
    uint32_t seed = SEED_OF(seq);
    ASSERT_NE(N(0), N(seed));
    EXPECT_EQ(N(8), N(pick(8, seed)));
    EXPECT_EQ(N(9), N(rumor_pick_index(&tw, &trng)));
    EXPECT_EQ(N(0), N(rumor_pick_index(&tw, &trng)));
    EXPECT_TRUE(tw_is(1));
    EXPECT_EQ(N(seed_after(seed, 3)), N(trng.seed));
}

// RP-5 (TA-1.0.1.8 AD-4): on a local World and stream, g_world and g_rand untouched (the globals'
// rumor_next 4 kept).
UTEST(panels, RP_5_locals_only)
{
    begin();
    g_world.game.rumor_next = 4;
    want_now();
    const uint32_t seed = g_rand.seed;
    (void)pick(7, SEED);
    (void)pick(7, 1);
    EXPECT_TRUE(world_is("RP-5"));
    EXPECT_EQ(N(seed), N(g_rand.seed));
    EXPECT_EQ(N(0), N(log_n));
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

// TRC-1 (REQ-1.0.1 NFR-2; GD:Q-15, RL-8): a session of RAM accepted with the offset roll,
// nspace_button_press(15h) and rumor_pick_index's random branch on the globals: functions.tsv each
// of the three one call, combat_button_press ranked before space_pos_common_frame and
// nspace_button_press before helm_faster (SJ_TRACE_FN first); rand.tsv exactly four draws, named
// combat_button_press twice, then rumor_pick_index twice, with their values.
UTEST(panels, TRC_1_trace)
{
    static const Roll want[2] = {{1, 20, 6, 19}, {3, 100, 10, 99}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    char wanted[512];
    size_t len = (size_t)snprintf(wanted, sizeof wanted, "run\tkind\tfunction\tvalue\n");
    static const char *const names[4] = {"combat_button_press", "combat_button_press",
                                         "rumor_pick_index", "rumor_pick_index"};
    for (int i = 1; i <= 4; i++) {
        len += (size_t)snprintf(wanted + len, sizeof wanted - len, "0\tdraw\t%s\t%ld\n",
                                names[i - 1], (long)draw_at(seed, i));
    }
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/trc1", SCRATCH);
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_remove_tree(root) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    g_rand.seed = seed;
    combat_button_press(0x15);
    nspace_button_press(0x15);
    int16_t v = rumor_pick_index(&g_world, &g_rand);
    ASSERT_TRUE(trace_finish());
    EXPECT_EQ(N(10 + roll_at(seed, 4, 70)), N(v));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    long calls = 0;
    long r_press = 0;
    long r_frame = 0;
    long r_ns = 0;
    long r_faster = 0;
    long r_pick = 0;
    EXPECT_TRUE(trace_row(text, "combat_button_press", &calls, &r_press));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "space_pos_common_frame", &calls, &r_frame));
    EXPECT_TRUE(trace_row(text, "nspace_button_press", &calls, &r_ns));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "helm_faster", &calls, &r_faster));
    EXPECT_TRUE(trace_row(text, "rumor_pick_index", &calls, &r_pick));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_LT(N(r_press), N(r_frame));
    EXPECT_LT(N(r_ns), N(r_faster));
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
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

// ------------------------------------------------- suite panels_exit: one process for each case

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

// X-1 (TA-1.0.1.8 AD-17 (b); CP_235 F-2): RAM with ram_type 1 and our tonnage 0: FATAL_PORT
// "combat_button_press" before the size test's division.
UTEST(panels_exit, X_1_tonnage_0)
{
    (void)utest_result;
    begin();
    shutdown_init();
    g_world.game.ship.tonnage = 0;
    mark("X-1");
    combat_button_press(0x15);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_panels: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
