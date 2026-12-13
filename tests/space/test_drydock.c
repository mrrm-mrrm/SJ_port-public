// [DR-1.0.1 #276] space.drydock (TA-1.0.1.9 §4.1, §4.6, §8, AD-5, AD-10, AD-12, AD-16; GD-1.0.1
// RL-1, RL-5, PD-38, PD-86, AC-31, §13; coding plan CP_276 §4): game/space's shipyard,
// drydock_action, drydock_repair_weapons, drydock_modify_hull and drydock_hull_material_select
// (SJ_decomp src/sf3/OVL30.c and SF3's disassembly; docs/game/sf3-ports.md "The shipyard"; CP_276
// F-1 to F-13's readings written in as literals).
//
// Every case is a sandbox case: it makes SJPORT_GAME_DIR the installation and skips without it,
// and runs lib_init(3)'s engine in virtual time with the identity font, a 320 x 200 target with
// SF3's draw buffer (10 records) current, sysmenu_load's panel, the two save buffers, a pattern
// palette in the DAC, docking 1, week_updated 0, difficulty 0 (EASY), and a fresh current game
// SCRATCH/<case> holding DEFAULT.CRG of 20 one-ton goods records (the hold's load, so 5 tons free
// of the ship's 25). The officers 0-9 are MEMBER<i>, the captain's gold 1000. The World's ship:
// "Star wolf" with 5Ah after its NUL, tonnage 40, capacity 25, load 20, hull = hull_max = 40,
// options 0, gunnery 4, maneuver_base 3, crew_min 20, material 1, weapons_items the World's
// weapons, every slot empty. A damaged weapon is ITEMS.ITM's record of its slot's item, renamed
// "W<slot>" with the row's price and charges 0. Input is timed from the call's first observation
// (keys, typed text, mouse buttons, snapshots of the picture, calls); the log holds "box: <text>"
// for each EV_MESSAGE_BOX, and a subscriber can act at a box's event. Each case compares the
// World, the party and the scene state with copies changed by what the row expects, and ends with
// no erase record, the blocks freed (but SHIPMOD's and SHIPMAT's, which the original never frees:
// CP_276 F-13), the dispatcher reset, the keyboard back and no draw from g_rand. The weapons'
// panel is compared with a reference drawn by the same engine calls (test_shop.c's ref_*).
//
// Built a second time with SPACE_DRYDOCK_EXITS as test_space_drydock_exits, whose drydock_exit
// cases end the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its
// marker "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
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

enum { W = 320, H = 200, SEED = 0x2468ACE1, SAVE_SF = 24000, SAVE_OP = 22000 };

// Set-1 make codes of the keys the cases press; the arrows are extended.
enum {
    SC_ESC = 0x01,
    SC_ENTER = 0x1C,
    SC_SPACE = 0x39,
    SC_MINUS = 0x0C,
    SC_DOWN = 0x50,
    SC_A = 0x1E,
    SC_C = 0x2E,
    SC_D = 0x20,
    SC_I = 0x17,
    SC_M = 0x32,
    SC_N = 0x31,
    SC_O = 0x18,
    SC_P = 0x19,
    SC_R = 0x13,
    SC_S = 0x1F,
    SC_U = 0x16,
    SC_W = 0x11,
    SC_X = 0x2D,
    SC_Y = 0x15
};

// 100 ms between timed actions: several frames, so each event is read in a frame of its own.
static const uint64_t STEP = 100000000u;

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 64, LOG_NAME = 160 };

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

// What the subscriber does at a box's event: the case's function, called after the entry is
// logged.
static const char *box_at;
static void (*box_fn)(void);

// [DR-1.0.1 #288] The boxes not centred: every box of the shipyard is moved by (0, 0), which puts
// its OK button at (144, 100), the bounds its open's reset leaves at the event (gui_box_open);
// dry_end expects none (the audit's box offsets of mod_outcome, mod_plate, dry_hull_repair and
// drydock_hull_material_select).
#ifndef SPACE_DRYDOCK_EXITS
enum { BOX_OK_X = 144, BOX_OK_Y = 100 };
static int box_off;
#endif

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->text == NULL || ev->kind != EV_MESSAGE_BOX) {
        return;
    }
#ifndef SPACE_DRYDOCK_EXITS
    if (g_gui_bounds_x1 != BOX_OK_X || g_gui_bounds_y1 != BOX_OK_Y) {
        box_off++;
    }
#endif
    char line[LOG_NAME];
    snprintf(line, sizeof line, "box: %s", ev->text);
    log_push(line);
    if (box_fn != NULL && box_at != NULL && is(line, box_at)) {
        box_fn();
    }
}

// ------------------------------------------------------------------------------ timed input

static DRAWBUF *tgt;

enum { SNAPS = 6 };
static uint8_t snaps[SNAPS][W * H];
static bool snap_taken[SNAPS];

typedef struct Act {
    uint64_t at;
    void (*fn)(void);
    int snap; // 0 none, else the slot + 1
    HostInput in;
    bool push;
    bool done;
} Act;

static Act acts[160];
static int acts_n;
static bool opened;
static uint64_t open_at;

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!opened) {
        opened = true;
        open_at = now;
    }
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || now < open_at + a->at) {
            continue;
        }
        if (a->push) {
            a->done = host_push_input(&a->in);
        } else if (a->snap != 0) {
            memcpy(snaps[a->snap - 1], tgt->bits, sizeof snaps[0]);
            snap_taken[a->snap - 1] = true;
            a->done = true;
        } else {
            a->fn();
            a->done = true;
        }
    }
}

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

static void at_input(int step, HostInput in)
{
    Act *a = act_new((uint64_t)step * STEP);
    a->push = true;
    a->in = in;
}

// A key's make and break at the step; extended for the arrows.
static void at_key_ext(int step, uint8_t scan, bool extended)
{
    HostInput make = {HOST_KEY, scan, extended, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, extended, false, 0, 0, 0, 0};
    at_input(step, make);
    at_input(step, brk);
}

static void at_key(int step, uint8_t scan) { at_key_ext(step, scan, false); }

#ifndef SPACE_DRYDOCK_EXITS
static void at_down(int step) { at_key_ext(step, SC_DOWN, true); }

// A mouse button (0 left, 1 right) pressed or released at (x, y).
static void at_button(int step, uint8_t which, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, which, x, y, 0};
    at_input(step, in);
}

// A snapshot of the picture into slot.
static void at_snap(int step, int slot)
{
    snap_taken[slot] = false;
    act_new((uint64_t)step * STEP)->snap = slot + 1;
}

// A call at the step.
static void at_call(int step, void (*fn)(void)) { act_new((uint64_t)step * STEP)->fn = fn; }

// Set-1 make codes of the characters the cases type: digits, the minus, the space and a-z.
static uint8_t char_scan(char c)
{
    static const uint8_t letters[26] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17,
                                        0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13,
                                        0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
    if (c == '-') {
        return SC_MINUS;
    }
    if (c == ' ') {
        return SC_SPACE;
    }
    if (c >= 'a' && c <= 'z') {
        return letters[c - 'a'];
    }
    return c == '0' ? 0x0B : (uint8_t)(0x02 + (c - '1'));
}

// s typed from step, one character a step, then Enter (the edit's end) and Enter (OK): the step
// after them (test_town.c's, with letters).
static int typed(int step, const char *s)
{
    for (const char *p = s; *p != '\0'; p++) {
        at_key(step++, char_scan(*p));
    }
    at_key(step++, SC_ENTER);
    at_key(step++, SC_ENTER);
    return step;
}

// ESC at steps 70-73: a function still waiting there ends (a hang becomes a failed check).
static void safety_keys(void)
{
    for (int i = 70; i < 74; i++) {
        at_key(i, SC_ESC);
    }
}

// g_sprintf_buf as a timed call saw it (a box's prompt or question while it is open).
enum { SEEN_MAX = 6 };
static char seen[SEEN_MAX][256];
static int seen_n;
static void see_buf(void)
{
    if (seen_n < SEEN_MAX) {
        snprintf(seen[seen_n++], sizeof seen[0], "%s", g_sprintf_buf);
    }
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
// the log empty, the schedule empty, g_rand seeded. [maintenance #389]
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
    box_at = NULL;
    box_fn = NULL;
    events_subscribe(on_event, NULL);
    g_rand.seed = SEED;
    return true;
}

// The World's ship and weapons as every row starts (CP_276 §4).
static void ship_default(void)
{
    SHIP *s = &g_world.game.ship;
    memset(s->name, 0x5A, sizeof s->name);
    memcpy(s->name, "Star wolf", sizeof "Star wolf");
    s->tonnage = 40;
    s->cargo_capacity = 25;
    s->cargo_load = 20;
    s->hull = 40;
    s->hull_max = 40;
    s->options = 0;
    s->gunnery = 4;
    s->maneuver_base = 3;
    s->crew_min = 20;
    s->hull_material = 1;
    s->type = 4;
    s->weapons_items = g_world.game.weapons;
    memset(s->slots, 0, sizeof s->slots);
    memset(g_world.game.weapons, 0, sizeof g_world.game.weapons);
}

#ifdef SPACE_DRYDOCK_EXITS
// The plain start (the exits): a 320 x 200 target current without an erase buffer, the identity
// font, the ship.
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
    g_party.crew[0].gold = 1000;
    ship_default();
}
#endif

#ifndef SPACE_DRYDOCK_EXITS
static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static uint8_t save_sf[SAVE_SF], save_op[SAVE_OP];
static char cur_dir[1024];
static size_t live_before;
static DRAWBUF *ref;

// DEFAULT.CRG of n one-ton goods records (id 1, amount 4000), the ship's load n.
static void hold_tons(int n)
{
    static CARGO recs[40];
    for (int i = 0; i < n && i < (int)COUNT(recs); i++) {
        memset(&recs[i], 0, sizeof recs[i]);
        recs[i].id = 1;
        recs[i].amount = 4000;
        recs[i].price = 100;
        snprintf(recs[i].name, sizeof recs[i].name, "GOODS");
    }
    cargo_file_save(recs, "default.crg", (int16_t)n);
    g_world.game.ship.cargo_load = (int16_t)n;
}

// The sandbox start (test_town.c's): lib_init(3)'s engine, the identity font, the target with its
// pattern, the panel, the two buffers, a pattern palette in the DAC, docking 1, and SCRATCH/<leaf>
// fresh as the current game with its hold; the officers, the captain's gold 1000, the ship; the
// reference buffer; the schedule restarting at the call's first observation.
static bool dry_begin(const char *leaf)
{
    if (!start() || !content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    fonts_identity();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL || ref == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            tgt->bits[y * W + x] = (uint8_t)((x * 7 + y * 13) & 0xFF);
        }
    }
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
    sysmenu_load();
    if (g_panel_last_button == NULL) {
        return false;
    }
    memset(save_sf, 0xEE, sizeof save_sf);
    memset(save_op, 0xEE, sizeof save_op);
    g_save_buffer = save_sf;
    g_sf3.save_op_buffer = save_op;
    for (int i = 0; i < 768; i++) {
        g_palette[i] = (uint8_t)((i * 37 + 11) & 0x3F);
    }
    video_set_palette(g_palette);
    g_world.dgroup.docking = 1;
    g_world.dgroup.week_updated = 0;
    g_prefs.difficulty = 0;
    snprintf(cur_dir, sizeof cur_dir, "%s/%s", SJPORT_TEST_SCRATCH, leaf);
    if (!host_remove_tree(cur_dir) || !host_make_dirs(cur_dir)) {
        return false;
    }
    FilesPlaces places = {NULL, cur_dir};
    files_set_places(&places);
    for (int i = 0; i < 10; i++) {
        CHARACTER *c = &g_party.crew[i];
        memset(c->name, 0, sizeof c->name);
        snprintf(c->name, sizeof c->name, "MEMBER%d", i);
        c->gold = i == 0 ? 1000 : 2000 + i;
    }
    ship_default();
    hold_tons(20);
    g_rand.seed = SEED;
    log_n = 0;
    acts_n = 0;
    opened = false;
    seen_n = 0;
    box_at = NULL;
    box_fn = NULL;
    memset(snap_taken, 0, sizeof snap_taken);
    live_before = mem_test_live();
    return true;
}

#define DRY_CASE(leaf)                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(dry_begin(leaf));                                                              \
    } while (0)

// A damaged weapon in slot: ITEMS.ITM's record id (a slot item of item), named "W<slot>", price
// and charges as given.
static void weapon_set(int slot, int16_t item, int16_t id, uint8_t charges, int32_t price)
{
    g_world.game.ship.slots[slot].item = item;
    ITEM *w = &g_world.game.weapons[slot];
    memset(w, 0, sizeof *w);
    if (id != 0) {
        item_read(id, w);
    }
    w->id = id;
    w->charges = charges;
    w->price = price;
    memset(w->name, 0, sizeof w->name);
    snprintf(w->name, sizeof w->name, "W%d", slot);
}

// STAR OF GLYTH's slot 3 as C11's capture leaves it (TA:AD-16): item 540, the weapon's id and
// charges 0, its other bytes 5Ah.
static void glyth_slot(void)
{
    g_world.game.ship.slots[3].item = 540;
    ITEM *w = &g_world.game.weapons[3];
    memset(w, 0x5A, sizeof *w);
    w->id = 0;
    w->charges = 0;
}

// ------------------------------------------------------------------------------ the checks

// The state a row expects: copies taken before the call (want_take) and changed by the row.
static World w_world;
static PARTY w_party;
static Sf3SceneState w_sf3;

static void want_take(void)
{
    memcpy(&w_world, &g_world, sizeof w_world);
    memcpy(&w_party, &g_party, sizeof w_party);
    memcpy(&w_sf3, &g_sf3, sizeof w_sf3);
}

// The World, the party and the scene state equal the copies; the differing parts on stderr.
static bool want_is(void)
{
    bool world = memcmp(&w_world, &g_world, sizeof w_world) == 0;
    bool party = memcmp(&w_party, &g_party, sizeof w_party) == 0;
    bool sf3 = memcmp(&w_sf3, &g_sf3, sizeof w_sf3) == 0;
    if (!world) {
        const SHIP *a = &w_world.game.ship;
        const SHIP *b = &g_world.game.ship;
        fprintf(stderr,
                "the World differs: hull %d/%d capacity %d/%d load %d/%d options %02X/%02X "
                "gunnery %d/%d maneuver_base %d/%d maneuver %d/%d crew_min %d/%d material %d/%d "
                "name %d/%d\n",
                a->hull, b->hull, a->cargo_capacity, b->cargo_capacity, a->cargo_load,
                b->cargo_load, a->options, b->options, a->gunnery, b->gunnery, a->maneuver_base,
                b->maneuver_base, a->maneuver, b->maneuver, a->crew_min, b->crew_min,
                a->hull_material, b->hull_material, memcmp(a->name, b->name, sizeof a->name), 0);
        for (int i = 0; i < 10; i++) {
            if (w_world.game.weapons[i].charges != g_world.game.weapons[i].charges) {
                fprintf(stderr, "weapons[%d].charges %d/%d\n", i, w_world.game.weapons[i].charges,
                        g_world.game.weapons[i].charges);
            }
        }
    }
    if (!party) {
        fprintf(stderr, "the party differs: gold %ld/%ld\n", (long)w_party.crew[0].gold,
                (long)g_party.crew[0].gold);
    }
    if (!sf3) {
        fprintf(stderr, "the scene state differs\n");
    }
    return world && party && sf3;
}

static void log_dump(void)
{
    fprintf(stderr, "the log (%zu entries):\n", log_n);
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "  %zu %s\n", i, log_names[i]);
    }
}

// The log equal to want's n entries (each a box's text without "box: "); the log on stderr if not.
static bool boxes_are(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        char line[LOG_NAME];
        snprintf(line, sizeof line, "box: %s", want[i]);
        ok = is(log_names[i], line);
    }
    if (!ok) {
        fprintf(stderr, "want %zu boxes:\n", n);
        for (size_t i = 0; i < n; i++) {
            fprintf(stderr, "  %zu %s\n", i, want[i]);
        }
        log_dump();
    }
    return ok;
}

#define BOXES_ARE(want) boxes_are((want), COUNT(want))

// The log one box or, for NULL, empty.
static bool log_box(const char *text)
{
    if (text == NULL) {
        return boxes_are(NULL, 0);
    }
    return boxes_are(&text, 1);
}

// The blocks a btn_load of name holds (SHIPMOD's and SHIPMAT's, never freed: CP_276 F-13).
static size_t btn_blocks(const char *name)
{
    size_t before = mem_test_live();
    GADGET *g = btn_load(name);
    size_t n = mem_test_live() - before;
    gui_controls_free(g);
    return n;
}

// What every case ends with: no erase record, the blocks freed but leaked (SHIPMOD's, SHIPMAT's),
// the dispatcher reset, the keyboard back, no draw from the stream, the leftover input drained.
static void dry_end(int *utest_result, size_t leaked)
{
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before + leaked), N(mem_test_live()));
    EXPECT_EQ(N(-1), N(g_gui_default_id));
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_EQ(N(0), N(box_off)); // [DR-1.0.1 #288]
    box_off = 0;
    HostInput in;
    while (host_next_input(&in)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
}

#define DRY_END(leaked) dry_end(utest_result, (leaked))

// One shipyard call with the safety keys.
static void dry(int16_t action, int16_t number)
{
    safety_keys();
    drydock_action(action, number);
}

// ------------------------------------------------------------------------------ the pictures

// The weapons' list (CP_276 F-5): (B9h, 2Ah) 64h x 3Eh in 27h, markable, colours 1Eh, 1, 14h, 4,
// bar 1Eh, rows of 8 px, font 1.
static void ref_list_gadget(GADGET *g, GUI_LIST *lr, char **names, int16_t *marks, int count,
                            int current, int top)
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
    lr->items = names;
    memset(g, 0, sizeof *g);
    g->id = 0x3E9;
    g->type = 4;
    g->x = 0xB9;
    g->y = 0x2A;
    g->w = 0x64;
    g->h = 0x3E;
    g->color = 0x27;
    g->state = 1;
    g->data = lr;
}

// The slider (124h, 2Ah) 0Fh x 3Eh, face + 2, flags 5, 0-3Dh.
static void ref_slider_gadget(GADGET *g, GUI_SLIDER *sr)
{
    memset(sr, 0, sizeof *sr);
    sr->max = 0x3D;
    memset(g, 0, sizeof *g);
    g->id = 0x3EA;
    g->type = 2;
    g->x = 0x124;
    g->y = 0x2A;
    g->w = 0x0F;
    g->h = 0x3E;
    g->color = (int16_t)(g_gui_color_face + 2);
    g->flags = 5;
    g->data = sr;
}

// COST's box (D3h, 6Dh)-(12Dh, 74h) in 27h and "%ld" of value at (D7h, 70h) in 0Bh.
static void ref_cost_draw(long value)
{
    RECT r = {0xD3, 0x6D, 0x12D, 0x74};
    gfx_set_color(0x27);
    gfx_fill_rect(&r);
    char text[16];
    snprintf(text, sizeof text, "%ld", value);
    text_draw_shadowed(0xD7, 0x70, 0x0B, text);
}

static char *ref_names[10];
static int16_t ref_marks[10];

static void ref_rows(const char *const *rows, const int16_t *marks, int count)
{
    memset(ref_names, 0, sizeof ref_names);
    memset(ref_marks, 0, sizeof ref_marks);
    for (int i = 0; i < count; i++) {
        ref_names[i] = (char *)rows[i];
        ref_marks[i] = marks != NULL ? marks[i] : 0;
    }
}

// A button of the group 3EBh, its redraw-on-select bit cleared, after prev.
static GADGET *ref_button(GADGET *prev, int16_t id, int16_t x, int16_t y, int16_t w, int16_t h,
                          int16_t hotkey, const char *label)
{
    GADGET *g = gui_button_create(id, 0x3EB, x, y, w, h, hotkey, label);
    if (prev != NULL) {
        prev->next = g;
    }
    g->flags &= 0xFFF7u;
    return g;
}

// The whole box as CP_276 F-5 and F-6 give it: (B5h, 20h)-(138h, 8Ah) filled in 27h, framed in
// 3Eh/24h, "Select Weapons", the slider scaled to count, CANCEL, OK (the default), the arrows and
// ALL, the list (current 0, top 0), "COST:" and the cost.
static void ref_box(const char *const *rows, int count, long cost)
{
    ref_rows(rows, NULL, count);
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
    GUI_SLIDER sr;
    GADGET slider;
    ref_slider_gadget(&slider, &sr);
    GUI_SCALE scale;
    memset(&scale, 0, sizeof scale);
    scale.page = 5;
    gui_slider_scale_init(&scale, count, &sr);
    GADGET *cancel = ref_button(NULL, 0x14, 0xB9, 0x77, 0x1E, 0x0F, 'C', "^CANCEL");
    GADGET *ok = ref_button(cancel, 0x15, 0xFF, 0x77, 0x1E, 0x0F, 'O', "^OK");
    ok->state |= 2;
    GADGET *up = ref_button(ok, 0x16, 0x124, 0x76, 0x0F, 7, 'U', "~guiup.msh");
    GADGET *down = ref_button(up, 0x17, 0x124, 0x81, 0x0F, 7, 'D', "~guidown.msh");
    (void)ref_button(down, 0x18, 0xDC, 0x77, 0x1E, 0x0F, 'A', "^ALL");
    font_set(g_font_normal);
    GUI_LIST lr;
    GADGET list;
    ref_list_gadget(&list, &lr, ref_names, ref_marks, count, 0, 0);
    list.next = &slider;
    slider.next = cancel;
    gui_draw_controls(&list);
    text_draw_shadowed(0xB9, 0x70, 0x0F, "COST:");
    ref_cost_draw(cost);
    gui_controls_free(cancel);
    drawbuf_select(tgt);
}

// The list alone with marks, current and top.
static void ref_list(const char *const *rows, const int16_t *marks, int count, int current, int top)
{
    ref_rows(rows, marks, count);
    drawbuf_select(ref);
    font_set(g_font_normal);
    GUI_LIST lr;
    GADGET g;
    ref_list_gadget(&g, &lr, ref_names, ref_marks, count, current, top);
    gui_list_draw(&g);
    drawbuf_select(tgt);
}

static void ref_cost(long value)
{
    drawbuf_select(ref);
    ref_cost_draw(value);
    drawbuf_select(tgt);
}

// The slider for count rows synced to current (gui_slider_sync on the reference scale).
static void ref_slider_synced(int count, int current)
{
    drawbuf_select(ref);
    GUI_SLIDER sr;
    GADGET slider;
    ref_slider_gadget(&slider, &sr);
    GUI_SCALE scale;
    memset(&scale, 0, sizeof scale);
    scale.page = 5;
    gui_slider_scale_init(&scale, count, &sr);
    GUI_LIST lr;
    GADGET list;
    ref_list_gadget(&list, &lr, ref_names, ref_marks, count, current, 0);
    gui_slider_sync(&scale, &slider, &list);
    drawbuf_select(tgt);
}

// The rectangle of got equal to ref's, the first difference on stderr.
static bool region_eq(const char *what, const uint8_t *got, int x1, int y1, int x2, int y2)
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

static bool list_eq(const uint8_t *got) { return region_eq("list", got, 0xB8, 0x29, 0x11D, 0x68); }
static bool cost_eq(const uint8_t *got) { return region_eq("cost", got, 0xD3, 0x6D, 0x12D, 0x74); }
static bool box_eq(const uint8_t *got) { return region_eq("box", got, 0xB4, 0x1F, 0x139, 0x8B); }
static bool slider_eq(const uint8_t *got)
{
    return region_eq("slider", got, 0x123, 0x29, 0x133, 0x68);
}

#define EXPECT_BOX(slot, rows, count, cost)                                                        \
    do {                                                                                           \
        ASSERT_TRUE(snap_taken[(slot)]);                                                           \
        ref_box((rows), (count), (cost));                                                          \
        EXPECT_TRUE(box_eq(snaps[(slot)]));                                                        \
    } while (0)

#define EXPECT_LIST(slot, rows, marks, count, current, top)                                        \
    do {                                                                                           \
        ASSERT_TRUE(snap_taken[(slot)]);                                                           \
        ref_list((rows), (marks), (count), (current), (top));                                      \
        EXPECT_TRUE(list_eq(snaps[(slot)]));                                                       \
    } while (0)

#define EXPECT_COST(slot, value)                                                                   \
    do {                                                                                           \
        ASSERT_TRUE(snap_taken[(slot)]);                                                           \
        ref_cost(value);                                                                           \
        EXPECT_TRUE(cost_eq(snaps[(slot)]));                                                       \
    } while (0)

// ================================================================= HR: REPAIR HULL (F-2)

// HR-1: no damage: "SHIP IS NOT DAMAGED." (Enter), nothing changed.
UTEST(dry, HR_1_not_damaged)
{
    DRY_CASE("hr1");
    want_take();
    at_key(1, SC_ENTER);
    dry(1, 1);
    EXPECT_TRUE(log_box("SHIP IS NOT DAMAGED."));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// HR-2: the rate by half of hull_max (sar) against the damage, at both sides for an even and an
// odd hull_max, and a damage of 1; gold 100,000; OK on the prefill (the damage) repairs it all.
UTEST(dry, HR_2_rates)
{
    static const struct {
        const char *prompt;
        int32_t paid;
        int16_t max, hull;
    } rows[5] = {{"MEMBER0, ENTER HULL POINTS TO REPAIR. (MAX 20)", 20000, 40, 20},
                 {"MEMBER0, ENTER HULL POINTS TO REPAIR. (MAX 21)", 42000, 40, 19},
                 {"MEMBER0, ENTER HULL POINTS TO REPAIR. (MAX 20)", 20000, 41, 21},
                 {"MEMBER0, ENTER HULL POINTS TO REPAIR. (MAX 21)", 42000, 41, 20},
                 {"MEMBER0, ENTER HULL POINTS TO REPAIR. (MAX 1)", 1000, 40, 39}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        DRY_CASE("hr2");
        g_world.game.ship.hull_max = rows[i].max;
        g_world.game.ship.hull = rows[i].hull;
        g_party.crew[0].gold = 100000;
        want_take();
        w_world.game.ship.hull = rows[i].max;
        w_party.crew[0].gold = 100000 - rows[i].paid;
        at_call(1, see_buf);
        at_key(2, SC_ENTER);
        dry(1, 1);
        EXPECT_STREQ(rows[i].prompt, seen[0]);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// HR-3: hull 41 of 40 (damage -1), gold 5000: "(MAX -1)"; typed "1" capped at -1: gold + 1000,
// hull 40; OK on the prefill "-1" (amount -1) nothing.
UTEST(dry, HR_3_negative_damage)
{
    for (int k = 0; k < 2; k++) {
        DRY_CASE("hr3");
        g_world.game.ship.hull = 41;
        g_party.crew[0].gold = 5000;
        want_take();
        if (k == 0) {
            w_world.game.ship.hull = 40;
            w_party.crew[0].gold = 6000;
        }
        at_call(1, see_buf);
        if (k == 0) {
            (void)typed(2, "1");
        } else {
            at_key(2, SC_ENTER);
        }
        dry(1, 1);
        EXPECT_STREQ("MEMBER0, ENTER HULL POINTS TO REPAIR. (MAX -1)", seen[0]);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// HR-4: damage 10 (rate 1000): gold 999 the refusal; 1000 "(MAX 1)" and OK pays 1000; -1 (0
// points, truncating) the refusal; -1000 (-1 point) "(MAX -1)" and OK nothing.
UTEST(dry, HR_4_afford)
{
    static const struct {
        const char *box;
        const char *prompt;
        int32_t gold;
        int32_t paid;
    } rows[4] = {
        {"MEMBER0, YOU CANNOT AFFORD TO REPAIR YOUR SHIP.", NULL, 999, 0},
        {NULL, "MEMBER0, ENTER HULL POINTS TO REPAIR. (MAX 1)", 1000, 1000},
        {"MEMBER0, YOU CANNOT AFFORD TO REPAIR YOUR SHIP.", NULL, -1, 0},
        {NULL, "MEMBER0, ENTER HULL POINTS TO REPAIR. (MAX -1)", -1000, 0},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        DRY_CASE("hr4");
        g_world.game.ship.hull = 30;
        g_party.crew[0].gold = rows[i].gold;
        want_take();
        w_party.crew[0].gold = rows[i].gold - rows[i].paid;
        if (rows[i].paid != 0) {
            w_world.game.ship.hull = 31;
        }
        at_call(1, see_buf);
        at_key(2, SC_ENTER);
        dry(1, 1);
        EXPECT_TRUE(log_box(rows[i].box));
        if (rows[i].prompt != NULL) {
            EXPECT_STREQ(rows[i].prompt, seen[0]);
        }
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// HR-5: the prompt's %d the prefill long's low word: gold -65,531,000 (-65531 points): "(MAX 5)",
// OK on the prefill "-65531" whose low word is 5, above the points: "YOU CAN'T AFFORD THAT.";
// -70,000,000: "(MAX -4464)", ESC with number 2 takes the prefill "-70000", low word -4464:
// nothing.
UTEST(dry, HR_5_low_words)
{
    for (int k = 0; k < 2; k++) {
        DRY_CASE("hr5");
        g_world.game.ship.hull = 35;
        g_party.crew[0].gold = k == 0 ? -65531000 : -70000000;
        want_take();
        at_call(1, see_buf);
        at_key(2, k == 0 ? SC_ENTER : SC_ESC);
        at_key(3, SC_ENTER);
        dry(1, 2);
        if (k == 0) {
            EXPECT_STREQ("MEMBER0, ENTER HULL POINTS TO REPAIR. (MAX 5)", seen[0]);
            EXPECT_TRUE(log_box("YOU CAN'T AFFORD THAT."));
        } else {
            EXPECT_STREQ("MEMBER0, ENTER HULL POINTS TO REPAIR. (MAX -4464)", seen[0]);
            EXPECT_TRUE(log_box(NULL));
        }
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// HR-6: damage 20, gold 30,000 (30 points): typed 0 and -5 nothing; 1 pays 1000; 20, 21 and 30
// repair the 20 (capped after the afford test); 31 "YOU CAN'T AFFORD THAT." (refused before the
// cap).
UTEST(dry, HR_6_amounts)
{
    static const struct {
        const char *text;
        int32_t paid;
        int16_t hull;
        const char *box;
    } rows[7] = {{"0", 0, 20, NULL},
                 {"-5", 0, 20, NULL},
                 {"1", 1000, 21, NULL},
                 {"20", 20000, 40, NULL},
                 {"21", 20000, 40, NULL},
                 {"30", 20000, 40, NULL},
                 {"31", 0, 20, "YOU CAN'T AFFORD THAT."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        DRY_CASE("hr6");
        g_world.game.ship.hull = 20;
        g_party.crew[0].gold = 30000;
        want_take();
        w_party.crew[0].gold = 30000 - rows[i].paid;
        w_world.game.ship.hull = rows[i].hull;
        int next = typed(1, rows[i].text);
        at_key(next, SC_ENTER);
        dry(1, 1);
        EXPECT_TRUE(log_box(rows[i].box));
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// HR-7: hull 10 of 40 (damage 30, rate 2000), gold 100,000, OK: 60,000 paid at the rate chosen
// from the damage before the repair (GD §13), hull 40.
UTEST(dry, HR_7_rate_once)
{
    DRY_CASE("hr7");
    g_world.game.ship.hull = 10;
    g_party.crew[0].gold = 100000;
    want_take();
    w_world.game.ship.hull = 40;
    w_party.crew[0].gold = 40000;
    at_key(1, SC_ENTER);
    dry(1, 1);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// HR-8 (TA:§4.1, AD-5; GD:RL-5): damage 5, gold 10,000: ESC on the untouched box returns number:
// 0 nothing, 1 and 4 the prefilled 5 repaired; CANCEL nothing.
UTEST(dry, HR_8_esc_values)
{
    static const struct {
        int16_t number;
        uint8_t key;
        bool repaired;
    } rows[4] = {{0, SC_ESC, false}, {1, SC_ESC, true}, {4, SC_ESC, true}, {1, SC_C, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        DRY_CASE("hr8");
        g_world.game.ship.hull = 35;
        g_party.crew[0].gold = 10000;
        want_take();
        if (rows[i].repaired) {
            w_world.game.ship.hull = 40;
            w_party.crew[0].gold = 5000;
        }
        at_key(1, rows[i].key);
        dry(1, rows[i].number);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// ============================================================== NM: CHANGE SHIPS NAME (F-3)

// NM-1: gold 99 and -1 the refusal; 100 and NO nothing; OK and "dawn 7": "DAWN 7" over the name's
// first 7 bytes (the old bytes after them kept), gold 0.
UTEST(dry, NM_1_name)
{
    for (int k = 0; k < 4; k++) {
        DRY_CASE("nm1");
        g_party.crew[0].gold = k == 0 ? 99 : k == 1 ? -1 : 100;
        want_take();
        if (k == 3) {
            memcpy(w_world.game.ship.name, "DAWN 7", sizeof "DAWN 7");
            w_party.crew[0].gold = 0;
        }
        if (k < 2) {
            at_key(1, SC_ENTER);
        } else if (k == 2) {
            at_key(1, SC_ESC);
        } else {
            at_key(1, SC_ENTER);
            (void)typed(2, "dawn 7");
        }
        dry(11, 1);
        EXPECT_TRUE(log_box(k < 2 ? "MEMBER0, YOU CANNOT AFFORD TO CHANGE YOUR SHIP NAME" : NULL));
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// NM-2 (TA:§4.1, AD-5; GD:RL-5): number 3, OK, ESC on the untouched name box: 100 paid and the old
// name upper-cased "STAR WOLF"; number 0, ESC: nothing; CANCEL: nothing.
UTEST(dry, NM_2_esc_values)
{
    static const struct {
        int16_t number;
        uint8_t key;
        bool paid;
    } rows[3] = {{3, SC_ESC, true}, {0, SC_ESC, false}, {3, SC_C, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        DRY_CASE("nm2");
        want_take();
        if (rows[i].paid) {
            memcpy(w_world.game.ship.name, "STAR WOLF", sizeof "STAR WOLF");
            w_party.crew[0].gold = 900;
        }
        at_key(1, SC_ENTER);
        at_key(2, rows[i].key);
        dry(11, rows[i].number);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// NM-3: 31 letters typed into the box of length 30: 30 kept with their NUL in name[30].
UTEST(dry, NM_3_thirty)
{
    DRY_CASE("nm3");
    want_take();
    memset(w_world.game.ship.name, 'A', 30);
    w_world.game.ship.name[30] = '\0';
    w_party.crew[0].gold = 900;
    at_key(1, SC_ENTER);
    (void)typed(2, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    dry(11, 1);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// ================================================================== AC: the actions (F-1)

// A raw file in the current game.
static bool cur_put(const char *name, const void *bytes, size_t n)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", cur_dir, name);
    return host_save_file(path, bytes, n);
}

static bool cur_is(const char *name, const void *bytes, size_t n)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", cur_dir, name);
    size_t got_n = 0;
    uint8_t *got = host_load_file(path, &got_n);
    bool ok = got != NULL && got_n == n && memcmp(got, bytes, n) == 0;
    host_free(got);
    return ok;
}

// DRY2.INV: sells 91h (the shipyards'), a cargo shop, one line of CARGO.CRG record 1, 5 in stock;
// DRY3.INV its header alone. DEFAULT.PIM the sandbox's.
static const uint8_t dry2_inv[12] = {0, 0, 0, 0, 0x91, 0, 1, 0, 5, 0, 0, 0};
static const uint8_t dry3_inv[6] = {0, 0, 0, 0, 0x91, 0};

static bool shop_files(void)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", game_dir());
    size_t n = 0;
    uint8_t *pim = host_load_file(path, &n);
    bool ok = pim != NULL && cur_put("DEFAULT.PIM", pim, n);
    host_free(pim);
    return ok && cur_put("DRY2.INV", dry2_inv, sizeof dry2_inv) &&
           cur_put("DRY3.INV", dry3_inv, sizeof dry3_inv);
}

// AC-1 (F-1, C-3): actions 0, 6, 10, 12 and -1 the reset alone; 2 with no weapon "NO SHIP WEAPONS
// DAMAGED"; 3 then EXIT modify_hull's end; 4 at 2 SELL for the captain at DRY2.INV, our hull sold
// (type FFh), no weapon, the hold goods only: "YOU HAVE NOTHING I WISH TO BUY." (the pass-through
// left on: GD:PD-24); 5 at 3 BUY at the header-only DRY3.INV "STORE OUT OF STOCK", at 2 BUY's panel
// titled with the captain's gold, ESC, DRY2.INV unchanged; 11 CHANGE SHIPS NAME's first box.
UTEST(dry, AC_1_actions)
{
    static const int16_t none[5] = {0, 6, 10, 12, -1};
    for (size_t i = 0; i < COUNT(none); i++) {
        DRY_CASE("ac1");
        g_world.game.ship.hull = 30;
        want_take();
        dry(none[i], 1);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }

    DRY_CASE("ac1");
    want_take();
    at_key(1, SC_ENTER);
    dry(2, 1);
    EXPECT_TRUE(log_box("NO SHIP WEAPONS DAMAGED"));
    EXPECT_TRUE(want_is());
    DRY_END(0);

    DRY_CASE("ac1");
    size_t mod = btn_blocks("shipmod");
    live_before = mem_test_live();
    want_take();
    ship_crew_update(&w_world, &w_party, &w_world.game.ship, 0);
    w_world.game.ship.maneuver = 0;
    at_key(1, SC_X);
    dry(3, 1);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(mod);

    DRY_CASE("ac1");
    ASSERT_TRUE(shop_files());
    g_world.game.ship.type = 0xFF;
    want_take();
    at_key(1, SC_ENTER);
    dry(4, 2);
    EXPECT_TRUE(log_box("YOU HAVE NOTHING I WISH TO BUY."));
    EXPECT_EQ(N(7), N(kbd_set_passthrough(-1)));
    (void)kbd_set_passthrough(0);
    EXPECT_TRUE(want_is());
    DRY_END(0);

    DRY_CASE("ac1");
    ASSERT_TRUE(shop_files());
    want_take();
    at_key(1, SC_ENTER);
    dry(5, 3);
    EXPECT_TRUE(log_box("STORE OUT OF STOCK"));
    EXPECT_TRUE(want_is());
    DRY_END(0);

    DRY_CASE("ac1");
    ASSERT_TRUE(shop_files());
    want_take();
    at_snap(2, 0);
    at_key(3, SC_ESC);
    dry(5, 2);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(cur_is("DRY2.INV", dry2_inv, sizeof dry2_inv));
    EXPECT_TRUE(want_is());
    ASSERT_TRUE(snap_taken[0]);
    drawbuf_select(ref);
    RECT fill = {0xB5, 0x20, 0x138, 0x8A};
    gfx_set_color(0x27);
    gfx_fill_rect(&fill);
    gui_draw_title(0x82, 0xB4, 0x23, "BUY - GOLD 1000");
    drawbuf_select(tgt);
    EXPECT_TRUE(region_eq("title", snaps[0], 0xB5, 0x21, 0x137, 0x28));
    DRY_END(0);

    DRY_CASE("ac1");
    g_party.crew[0].gold = 99;
    want_take();
    at_key(1, SC_ENTER);
    dry(11, 1);
    EXPECT_TRUE(log_box("MEMBER0, YOU CANNOT AFFORD TO CHANGE YOUR SHIP NAME"));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// ======================================================= RW: REPAIR SHIP'S ARMAMENT (F-4-F-7)

// What a box's event records: the hide count, the live blocks, the keyboard's pass-through and the
// picture.
static int16_t at_box_hide;
static size_t at_box_live;
static int16_t at_box_pass;
static uint8_t at_box_pic[W * H];
static void record_box(void)
{
    at_box_hide = g_mouse_hide_count;
    at_box_live = mem_test_live();
    at_box_pass = kbd_set_passthrough(-1);
    memcpy(at_box_pic, tgt->bits, sizeof at_box_pic);
}

// RW-1 (F-4, C-8): (a) slots 0 and 1 holding weapons with charges 1: "NO SHIP WEAPONS DAMAGED",
// the pass-through 7 at the box, 0 after; (b) slot 9 alone damaged: one row W9 (the count's last
// slot); (c) slot 5 of item 0 with weapon 55 at charges 0 alone: the count 0 shows the box beside
// a listable slot (GD:PD-86's original side); (d) (c) with slot 1 damaged too: rows W1, W5.
UTEST(dry, RW_1_count)
{
    DRY_CASE("rw1a");
    weapon_set(0, 50, 50, 1, 600);
    weapon_set(1, 51, 51, 1, 400);
    want_take();
    box_at = "box: NO SHIP WEAPONS DAMAGED";
    box_fn = record_box;
    at_box_pass = -1;
    at_key(1, SC_ENTER);
    dry(2, 1);
    EXPECT_TRUE(log_box("NO SHIP WEAPONS DAMAGED"));
    EXPECT_EQ(N(7), N(at_box_pass));
    EXPECT_TRUE(want_is());
    DRY_END(0);

    static const char *const w9[1] = {"W9"};
    DRY_CASE("rw1b");
    weapon_set(9, 59, 59, 0, 800);
    want_take();
    at_snap(1, 0);
    at_key(2, SC_ESC);
    dry(2, 1);
    EXPECT_LIST(0, w9, NULL, 1, 0, 0);
    EXPECT_COST(0, 200);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(0);

    DRY_CASE("rw1c");
    weapon_set(5, 0, 55, 0, 1000);
    want_take();
    at_key(1, SC_ENTER);
    dry(2, 1);
    EXPECT_TRUE(log_box("NO SHIP WEAPONS DAMAGED"));
    EXPECT_TRUE(want_is());
    DRY_END(0);

    static const char *const w15[2] = {"W1", "W5"};
    DRY_CASE("rw1d");
    weapon_set(5, 0, 55, 0, 1000);
    weapon_set(1, 51, 51, 0, 400);
    want_take();
    at_snap(1, 0);
    at_key(2, SC_ESC);
    dry(2, 1);
    EXPECT_LIST(0, w15, NULL, 2, 0, 0);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// EM-1's box against RW-1 (a)'s: the hide count, the live blocks, the pass-through, the picture.
static int16_t rw1a_hide;
static size_t rw1a_live;
static uint8_t rw1a_pic[W * H];

// One run of EM-1 from the fixture: the box, its records, the log and the state as expected.
static void em1_run(int *utest_result, const char *leaf)
{
    ASSERT_TRUE(dry_begin(leaf));
    glyth_slot();
    want_take();
    box_at = "box: NO SHIP WEAPONS DAMAGED";
    box_fn = record_box;
    at_key(1, SC_ENTER);
    dry(2, 1);
    EXPECT_TRUE(log_box("NO SHIP WEAPONS DAMAGED"));
    EXPECT_EQ(N(7), N(at_box_pass));
    EXPECT_TRUE(want_is());
    EXPECT_EQ(N(0), N(g_world.game.weapons[3].charges));
    DRY_END(0);
}

// EM-1 (GD:PD-86, AC-31; TA:AD-16): STAR OF GLYTH's slot 3 alone (item 540, weapon id 0, charges
// 0), counted and not listable: the box for a count of 0 (Enter), with the hide count, the live
// blocks and the picture at the box RW-1 (a)'s; no panel, nothing paid or repaired; twice from one
// state alike.
UTEST(dry, EM_1_unlistable)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");
    }
    ASSERT_TRUE(dry_begin("em1a"));
    weapon_set(0, 50, 50, 1, 600);
    weapon_set(1, 51, 51, 1, 400);
    box_at = "box: NO SHIP WEAPONS DAMAGED";
    box_fn = record_box;
    at_key(1, SC_ENTER);
    dry(2, 1);
    rw1a_hide = at_box_hide;
    rw1a_live = at_box_live - live_before;
    memcpy(rw1a_pic, at_box_pic, sizeof rw1a_pic);
    DRY_END(0);

    static World first_world;
    static PARTY first_party;
    for (int run = 0; run < 2; run++) {
        em1_run(utest_result, "em1");
        EXPECT_EQ(N(rw1a_hide), N(at_box_hide));
        EXPECT_EQ(N(rw1a_live), N(at_box_live - live_before));
        EXPECT_EQ(0, memcmp(rw1a_pic, at_box_pic, sizeof rw1a_pic));
        if (run == 0) {
            memcpy(&first_world, &g_world, sizeof first_world);
            memcpy(&first_party, &g_party, sizeof first_party);
        } else {
            EXPECT_EQ(0, memcmp(&first_world, &g_world, sizeof first_world));
            EXPECT_EQ(0, memcmp(&first_party, &g_party, sizeof first_party));
        }
    }
}

// EM-2 (GD:PD-86): EM-1 with slot 0 damaged and listed: the panel the reference's with one row W0
// and its COST; Space (W0 marked), OK, yes: W0's price / 4 paid, slot 0 charges 1, slot 3 still
// 0.
UTEST(dry, EM_2_listable_first)
{
    DRY_CASE("em2");
    glyth_slot();
    weapon_set(0, 50, 50, 0, 600);
    want_take();
    w_world.game.weapons[0].charges = 1;
    w_party.crew[0].gold = 1000 - 150;
    static const char *const w0[1] = {"W0"};
    at_snap(1, 0);
    at_key(2, SC_SPACE);
    at_key(3, SC_O);
    at_call(4, see_buf);
    at_key(5, SC_ENTER);
    dry(2, 1);
    EXPECT_BOX(0, w0, 1, 150);
    EXPECT_STREQ("REPAIR WEAPONS? (150GP)", seen[0]);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// EM-3: EM-1 with slot 9 damaged and listed: one row W9 (the listable test's and the rows' last
// slot).
UTEST(dry, EM_3_listable_last)
{
    DRY_CASE("em3");
    glyth_slot();
    weapon_set(9, 59, 59, 0, 800);
    want_take();
    static const char *const w9[1] = {"W9"};
    at_snap(1, 0);
    at_key(2, SC_ESC);
    dry(2, 1);
    EXPECT_LIST(0, w9, NULL, 1, 0, 0);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// EM-4: EM-1 with slot 1 holding weapon 51 at charges 1 (a set id with charges is no row): EM-1's
// box and state.
UTEST(dry, EM_4_charged_id)
{
    DRY_CASE("em4");
    glyth_slot();
    weapon_set(1, 51, 51, 1, 400);
    want_take();
    at_key(1, SC_ENTER);
    dry(2, 1);
    EXPECT_TRUE(log_box("NO SHIP WEAPONS DAMAGED"));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// The three damaged weapons of RW-2 to RW-8: slots 1, 4 and 9 at 1003, 2000 and 400 (a quarter:
// 250, 500, 100); slot 2 holding a weapon with charges 1.
static void three_damaged(void)
{
    weapon_set(1, 51, 51, 0, 1003);
    weapon_set(2, 52, 52, 1, 800);
    weapon_set(4, 54, 54, 0, 2000);
    weapon_set(9, 59, 59, 0, 400);
}

static const char *const rows3[3] = {"W1", "W4", "W9"};

// RW-2 (F-5): the panel the reference's: rows W1, W4, W9, COST "250"; ESC.
UTEST(dry, RW_2_panel)
{
    DRY_CASE("rw2");
    three_damaged();
    want_take();
    at_snap(1, 0);
    at_key(2, SC_ESC);
    dry(2, 1);
    EXPECT_BOX(0, rows3, 3, 250);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// RW-3 (F-6): COST follows the current row: Down, Down "500", "100"; prices -7 and 2^31-1: "-1"
// (LDIV@ truncating) and "536870911".
UTEST(dry, RW_3_cost)
{
    DRY_CASE("rw3");
    three_damaged();
    want_take();
    at_down(1);
    at_snap(2, 0);
    at_down(3);
    at_snap(4, 1);
    at_key(5, SC_ESC);
    dry(2, 1);
    EXPECT_COST(0, 500);
    EXPECT_COST(1, 100);
    EXPECT_TRUE(want_is());
    DRY_END(0);

    DRY_CASE("rw3b");
    weapon_set(1, 51, 51, 0, -7);
    weapon_set(4, 54, 54, 0, 0x7FFFFFFF);
    want_take();
    at_snap(1, 0);
    at_down(2);
    at_snap(3, 1);
    at_key(4, SC_ESC);
    dry(2, 1);
    EXPECT_COST(0, -1);
    EXPECT_COST(1, 536870911);
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// Rows 0 and 2 marked from step: Space (row 0, down to row 1), Down, Space (row 2): the step after.
static int mark_0_2(int step)
{
    at_key(step, SC_SPACE);
    at_down(step + 1);
    at_key(step + 2, SC_SPACE);
    return step + 3;
}

// RW-4 (F-6, F-7): rows 0 and 2 marked, OK: "REPAIR WEAPONS? (350GP)"; yes: 350 paid, slots 1 and
// 9 charges 1, slot 4 still 0; NO: nothing.
UTEST(dry, RW_4_ok)
{
    for (int k = 0; k < 2; k++) {
        DRY_CASE("rw4");
        three_damaged();
        want_take();
        if (k == 0) {
            w_party.crew[0].gold = 650;
            w_world.game.weapons[1].charges = 1;
            w_world.game.weapons[9].charges = 1;
        }
        int s = mark_0_2(1);
        at_key(s, SC_O);
        at_call(s + 1, see_buf);
        at_key(s + 2, k == 0 ? SC_ENTER : SC_ESC);
        dry(2, 1);
        EXPECT_STREQ("REPAIR WEAPONS? (350GP)", seen[0]);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// RW-5 (F-6): rows 0 and 2, OK at gold 350: paid, gold 0; at 349: "MEMBER0, YOU CANNOT AFFORD
// THESE REPAIRS.", the dialog stays, CANCEL: nothing.
UTEST(dry, RW_5_afford)
{
    for (int k = 0; k < 2; k++) {
        DRY_CASE("rw5");
        three_damaged();
        g_party.crew[0].gold = k == 0 ? 350 : 349;
        want_take();
        if (k == 0) {
            w_party.crew[0].gold = 0;
            w_world.game.weapons[1].charges = 1;
            w_world.game.weapons[9].charges = 1;
        }
        int s = mark_0_2(1);
        at_key(s, SC_O);
        at_key(s + 1, SC_ENTER);
        at_key(s + 2, SC_C);
        dry(2, 1);
        EXPECT_TRUE(log_box(k == 0 ? NULL : "MEMBER0, YOU CANNOT AFFORD THESE REPAIRS."));
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// RW-6 (F-6): ALL at gold 850: "(850GP)", the three repaired; at 849 the refusal, every row marked
// (the list as two Downs redraw it, current 2), ESC: nothing paid.
UTEST(dry, RW_6_all)
{
    static const int16_t all3[3] = {1, 1, 1};
    for (int k = 0; k < 2; k++) {
        DRY_CASE("rw6");
        three_damaged();
        g_party.crew[0].gold = k == 0 ? 850 : 849;
        want_take();
        if (k == 0) {
            w_party.crew[0].gold = 0;
            w_world.game.weapons[1].charges = 1;
            w_world.game.weapons[4].charges = 1;
            w_world.game.weapons[9].charges = 1;
        }
        at_key(1, SC_A);
        at_call(2, see_buf);
        at_key(3, SC_ENTER);
        at_down(4);
        at_down(5);
        at_snap(6, 0);
        at_key(7, SC_ESC);
        dry(2, 1);
        if (k == 0) {
            EXPECT_STREQ("REPAIR WEAPONS? (850GP)", seen[0]);
            EXPECT_TRUE(log_box(NULL));
        } else {
            EXPECT_TRUE(log_box("MEMBER0, YOU CANNOT AFFORD THESE REPAIRS."));
            EXPECT_LIST(0, rows3, all3, 3, 2, 0);
        }
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// RW-7 (GD:PD-38, AC-31): Enter's list result priced at the rows marked then, row 0 among them
// (C3's Enter marks it), with no gold check: (a) no other mark, yes: "(250GP)", slot 1 repaired,
// twice from one state alike (d); (b) rows 1 and 2 marked: "(850GP)"; (c) rows 0 and 2, OK refused
// at gold 10, row 2 unmarked, Enter: "(250GP)", not the refused 350, gold -240; (e) a double click
// on row 1 toggles its mark and makes it current, the dialog stays; ESC.
UTEST(dry, RW_7_list_result)
{
    static World first_world;
    static PARTY first_party;
    for (int run = 0; run < 2; run++) {
        DRY_CASE("rw7a");
        three_damaged();
        want_take();
        w_party.crew[0].gold = 750;
        w_world.game.weapons[1].charges = 1;
        at_key(1, SC_ENTER);
        at_call(2, see_buf);
        at_key(3, SC_ENTER);
        dry(2, 1);
        EXPECT_STREQ("REPAIR WEAPONS? (250GP)", seen[0]);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(want_is());
        if (run == 0) {
            memcpy(&first_world, &g_world, sizeof first_world);
            memcpy(&first_party, &g_party, sizeof first_party);
        } else {
            EXPECT_EQ(0, memcmp(&first_world, &g_world, sizeof first_world));
            EXPECT_EQ(0, memcmp(&first_party, &g_party, sizeof first_party));
        }
        DRY_END(0);
    }

    DRY_CASE("rw7b");
    three_damaged();
    want_take();
    w_party.crew[0].gold = 150;
    w_world.game.weapons[1].charges = 1;
    w_world.game.weapons[4].charges = 1;
    w_world.game.weapons[9].charges = 1;
    at_down(1);
    at_key(2, SC_SPACE);
    at_key(3, SC_SPACE);
    at_key(4, SC_ENTER);
    at_call(5, see_buf);
    at_key(6, SC_ENTER);
    dry(2, 1);
    EXPECT_STREQ("REPAIR WEAPONS? (850GP)", seen[0]);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(0);

    DRY_CASE("rw7c");
    three_damaged();
    g_party.crew[0].gold = 10;
    want_take();
    w_party.crew[0].gold = -240;
    w_world.game.weapons[1].charges = 1;
    int s = mark_0_2(1);
    at_key(s, SC_O);
    at_key(s + 1, SC_ENTER);
    at_key(s + 2, SC_SPACE);
    at_key(s + 3, SC_ENTER);
    at_call(s + 4, see_buf);
    at_key(s + 5, SC_ENTER);
    dry(2, 1);
    EXPECT_STREQ("REPAIR WEAPONS? (250GP)", seen[0]);
    EXPECT_TRUE(log_box("MEMBER0, YOU CANNOT AFFORD THESE REPAIRS."));
    EXPECT_TRUE(want_is());
    DRY_END(0);

    static const int16_t row1[3] = {0, 1, 0};
    DRY_CASE("rw7e");
    three_damaged();
    want_take();
    for (int i = 0; i < 2; i++) {
        at_button(1, 0, true, 0xB9 + 20, 0x2A + 8 + 3);
        at_button(1, 0, false, 0xB9 + 20, 0x2A + 8 + 3);
    }
    at_snap(3, 0);
    at_key(4, SC_ESC);
    dry(2, 1);
    EXPECT_LIST(0, rows3, row1, 3, 1, 0);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// RW-8 (F-6, F-7): rows marked, then CANCEL, ESC or a right release: nothing paid or repaired, the
// blocks freed, the keyboard back.
UTEST(dry, RW_8_leaves)
{
    for (int k = 0; k < 3; k++) {
        DRY_CASE("rw8");
        three_damaged();
        want_take();
        int s = mark_0_2(1);
        if (k == 0) {
            at_key(s, SC_C);
        } else if (k == 1) {
            at_key(s, SC_ESC);
        } else {
            at_button(s, 1, true, 0xD0, 0x50);
            at_button(s, 1, false, 0xD0, 0x50);
        }
        dry(2, 1);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(want_is());
        DRY_END(0);
    }
}

// RW-9 (F-6, R-3): the arrows' hotkeys move the list (D: current 1, COST "500"; U: current 0,
// "250"); a left press and release on the down arrow (124h, 81h) only sets the event's code, so
// the list stays at 0 ("250").
UTEST(dry, RW_9_arrows)
{
    DRY_CASE("rw9");
    three_damaged();
    want_take();
    at_key(1, SC_D);
    at_snap(2, 0);
    at_key(3, SC_U);
    at_snap(4, 1);
    at_button(5, 0, true, 0x124 + 7, 0x81 + 3);
    at_button(5, 0, false, 0x124 + 7, 0x81 + 3);
    at_snap(7, 2);
    at_key(8, SC_ESC);
    dry(2, 1);
    EXPECT_COST(0, 500);
    EXPECT_LIST(0, rows3, NULL, 3, 1, 0);
    EXPECT_COST(1, 250);
    EXPECT_LIST(1, rows3, NULL, 3, 0, 0);
    EXPECT_COST(2, 250);
    EXPECT_LIST(2, rows3, NULL, 3, 0, 0);
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// RW-10 (F-6, F-12): ten damaged weapons of distinct prices (40 x (slot + 1)); Down 9 times: the
// knob where gui_slider_sync on the reference's scale puts it at row 9, COST row 9's (100).
UTEST(dry, RW_10_ten)
{
    DRY_CASE("rw10");
    for (int i = 0; i < 10; i++) {
        weapon_set(i, (int16_t)(50 + i), (int16_t)(50 + i), 0, 40 * (i + 1));
    }
    want_take();
    for (int i = 0; i < 9; i++) {
        at_down(1 + i);
    }
    at_snap(11, 0);
    at_key(12, SC_ESC);
    dry(2, 1);
    ASSERT_TRUE(snap_taken[0]);
    ref_slider_synced(10, 9);
    EXPECT_TRUE(slider_eq(snaps[0]));
    EXPECT_COST(0, 100);
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// [DR-1.0.1 #288] A move of the mouse to (x, y).
static void at_move(int step, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    at_input(step, in);
}

// [DR-1.0.1 #288] The list's area (B8h, 29h)-(11Dh, 68h) of two snapshots alike.
static bool lists_alike(int a, int b)
{
    for (int y = 0x29; y <= 0x68; y++) {
        if (memcmp(snaps[a] + y * W + 0xB8, snaps[b] + y * W + 0xB8, 0x11D - 0xB8 + 1) != 0) {
            return false;
        }
    }
    return true;
}

// [DR-1.0.1 #288] RW-11 (F-6; test_shipmenu.c's WS-7): RW-10's ten weapons: the knob pressed at
// the track's top (step 1), moved to its end in one move (4) and released (7): the list follows in
// the drag's own loop to the end, the list End shows (step 10 against 12; the audit's MASK-ab4eb75c
// and EQ-d51f1958 never enter the loop: the list stays at row 0 until End).
UTEST(dry, RW_11_drag)
{
    DRY_CASE("rw11");
    for (int i = 0; i < 10; i++) {
        weapon_set(i, (int16_t)(50 + i), (int16_t)(50 + i), 0, 40 * (i + 1));
    }
    want_take();
    at_button(1, 0, true, 0x124 + 7, 0x2A + 3);
    at_move(4, 0x124 + 7, 0x2A + 0x3D);
    at_button(7, 0, false, 0x124 + 7, 0x2A + 0x3D);
    at_snap(10, 1);
    at_key_ext(11, 0x4F, true); // End
    at_snap(12, 2);
    at_key(13, SC_ESC);
    dry(2, 1);
    ASSERT_TRUE(snap_taken[1] && snap_taken[2]);
    EXPECT_TRUE(lists_alike(1, 2));
    EXPECT_TRUE(want_is());
    DRY_END(0);
}

// =================================================== MH: MODIFY SHIP'S HULL (F-8, F-9)

static size_t mod_blocks;
static size_t mat_blocks;

// A MODIFY case: the fixture, SHIPMOD's and SHIPMAT's blocks counted.
static bool mh_begin(const char *leaf)
{
    if (!dry_begin(leaf)) {
        return false;
    }
    mod_blocks = btn_blocks("shipmod");
    mat_blocks = btn_blocks("shipmat");
    live_before = mem_test_live();
    return true;
}

#define MH_CASE(leaf)                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(mh_begin(leaf));                                                               \
    } while (0)

// The expected end of MODIFY on the copies: ship_crew_update with penalty 0, EASY maneuver 0.
static void want_mod_end(void)
{
    ship_crew_update(&w_world, &w_party, &w_world.game.ship, 0);
    if (g_prefs.difficulty == 0) {
        w_world.game.ship.maneuver = 0;
    }
}

// One option from step: its hotkey, the question seen, the answer, the boxes answered by Enter
// (boxes of them), then EXIT: the step after.
static int option(int step, uint8_t hotkey, uint8_t answer, int boxes)
{
    at_key(step, hotkey);
    at_call(step + 1, see_buf);
    at_key(step + 2, answer);
    for (int i = 0; i < boxes; i++) {
        at_key(step + 3 + i, SC_ENTER);
    }
    return step + 3 + boxes;
}

// MH-1 (F-9): THICKEN at tonnage 40, gold 10,000, capacity 25, 5 tons free; EXIT: "THICKEN HULL?
// (4000GP)", gold 6000, capacity 20, gunnery 3, options 04h, "SHIP MODIFICATION DONE.".
UTEST(dry, MH_1_thicken)
{
    MH_CASE("mh1");
    g_party.crew[0].gold = 10000;
    want_take();
    w_party.crew[0].gold = 6000;
    w_world.game.ship.cargo_capacity = 20;
    w_world.game.ship.gunnery = 3;
    w_world.game.ship.options = 4;
    want_mod_end();
    int s = option(1, SC_I, SC_ENTER, 1);
    at_key(s, SC_X);
    dry(3, 1);
    EXPECT_STREQ("THICKEN HULL? (4000GP)", seen[0]);
    EXPECT_TRUE(log_box("SHIP MODIFICATION DONE."));
    EXPECT_TRUE(want_is());
    DRY_END(mod_blocks);
}

// MH-2 (F-9; GD §13): THICKEN refused: 6 tons free (capacity / 5 below it, unsigned) and -1 free:
// "CARGO WOULD NOT FIT IF HULL THICKENED.", the bit and gunnery 3 kept, capacity 25, unpaid;
// capacity 4: "SHIP TOO SMALL TO INCREASE THICKNESS.", nothing set; capacity 5 with 1 free:
// capacity 4, paid; the bit set: "SHIPS HULL ALREADY THICKENED." alone.
UTEST(dry, MH_2_thicken_refused)
{
    static const struct {
        const char *box;
        int tons;
        int16_t capacity, capacity_after;
        uint8_t options;
        bool asks, applied, paid;
    } rows[5] = {
        {"CARGO WOULD NOT FIT IF HULL THICKENED.", 19, 25, 25, 0, true, true, false},
        {"CARGO WOULD NOT FIT IF HULL THICKENED.", 26, 25, 25, 0, true, true, false},
        {"SHIP TOO SMALL TO INCREASE THICKNESS.", 0, 4, 4, 0, true, false, false},
        {"SHIP MODIFICATION DONE.", 4, 5, 4, 0, true, true, true},
        {"SHIPS HULL ALREADY THICKENED.", 20, 25, 25, 4, false, false, false},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        MH_CASE("mh2");
        g_world.game.ship.cargo_capacity = rows[i].capacity;
        g_world.game.ship.options = rows[i].options;
        hold_tons(rows[i].tons);
        g_party.crew[0].gold = 10000;
        want_take();
        if (rows[i].applied) {
            w_world.game.ship.options = 4;
            w_world.game.ship.gunnery = 3;
        }
        w_world.game.ship.cargo_capacity = rows[i].capacity_after;
        if (rows[i].paid) {
            w_party.crew[0].gold = 6000;
        }
        want_mod_end();
        int s = 1;
        if (rows[i].asks) {
            s = option(1, SC_I, SC_ENTER, 1);
        } else {
            at_key(1, SC_I);
            at_key(2, SC_ENTER);
            s = 3;
        }
        at_key(s, SC_X);
        dry(3, 1);
        EXPECT_TRUE(log_box(rows[i].box));
        EXPECT_TRUE(want_is());
        DRY_END(mod_blocks);
    }
}

// MH-3 (F-9): PLATE at gold 20,000 (12,000 paid): maneuver_base 3, 4, 5 and 255 become 4, 5, 5
// and 0; gunnery 4 to 3, and 0 to 255; options 02h; the bit set: "SHIPS HULL ALREADY PLATED.".
UTEST(dry, MH_3_plate)
{
    static const struct {
        uint8_t base, base_after, gunnery, gunnery_after;
    } rows[5] = {{3, 4, 4, 3}, {4, 5, 4, 3}, {5, 5, 4, 3}, {255, 0, 4, 3}, {3, 4, 0, 255}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        MH_CASE("mh3");
        g_world.game.ship.maneuver_base = rows[i].base;
        g_world.game.ship.gunnery = rows[i].gunnery;
        g_party.crew[0].gold = 20000;
        want_take();
        w_world.game.ship.maneuver_base = rows[i].base_after;
        w_world.game.ship.gunnery = rows[i].gunnery_after;
        w_world.game.ship.options = 2;
        w_party.crew[0].gold = 8000;
        want_mod_end();
        int s = option(1, SC_P, SC_ENTER, 1);
        at_key(s, SC_X);
        dry(3, 1);
        EXPECT_STREQ("PLATE HULL? (12000GP)", seen[0]);
        EXPECT_TRUE(log_box("SHIP MODIFICATION DONE."));
        EXPECT_TRUE(want_is());
        DRY_END(mod_blocks);
    }

    MH_CASE("mh3b");
    g_world.game.ship.options = 2;
    want_take();
    want_mod_end();
    at_key(1, SC_P);
    at_key(2, SC_ENTER);
    at_key(3, SC_X);
    dry(3, 1);
    EXPECT_TRUE(log_box("SHIPS HULL ALREADY PLATED."));
    EXPECT_TRUE(want_is());
    DRY_END(mod_blocks);
}

// MH-4 (F-9, F-10; GD §13): REBUILD at gold 200,000: STONE: 200,000 paid, material 3, "YOUR SHIP
// IS REBUILT WITH STONE.", no DONE box, options 20h; again with 20h set: asked again, EXIT at the
// material: the material kept, paid.
UTEST(dry, MH_4_rebuild)
{
    for (int k = 0; k < 2; k++) {
        MH_CASE("mh4");
        g_world.game.ship.options = (uint8_t)(k == 0 ? 0 : 0x20);
        g_party.crew[0].gold = 200000;
        want_take();
        w_party.crew[0].gold = 0;
        w_world.game.ship.options = 0x20;
        if (k == 0) {
            w_world.game.ship.hull_material = 3;
        }
        want_mod_end();
        at_key(1, SC_M);
        at_call(2, see_buf);
        at_key(3, SC_ENTER);
        at_key(4, k == 0 ? SC_S : SC_X);
        int s = 5;
        if (k == 0) {
            at_key(s++, SC_ENTER);
        }
        at_key(s, SC_X);
        dry(3, 1);
        EXPECT_STREQ("REBUILD HULL? (200000GP)", seen[0]);
        EXPECT_TRUE(log_box(k == 0 ? "YOUR SHIP IS REBUILT WITH STONE." : NULL));
        EXPECT_TRUE(want_is());
        DRY_END(mod_blocks + mat_blocks);
    }
}

// MH-5 (F-9): NETTING: 120 paid, options 08h; the bit set: "NETTING ALREADY INSTALLED.".
UTEST(dry, MH_5_netting)
{
    for (int k = 0; k < 2; k++) {
        MH_CASE("mh5");
        g_world.game.ship.options = (uint8_t)(k == 0 ? 0 : 8);
        want_take();
        w_world.game.ship.options = 8;
        if (k == 0) {
            w_party.crew[0].gold = 880;
        }
        want_mod_end();
        int s = 1;
        if (k == 0) {
            s = option(1, SC_N, SC_ENTER, 1);
        } else {
            at_key(1, SC_N);
            at_key(2, SC_ENTER);
            s = 3;
        }
        at_key(s, SC_X);
        dry(3, 1);
        if (k == 0) {
            EXPECT_STREQ("ADD NETTING? (120GP)", seen[0]);
        }
        EXPECT_TRUE(log_box(k == 0 ? "SHIP MODIFICATION DONE." : "NETTING ALREADY INSTALLED."));
        EXPECT_TRUE(want_is());
        DRY_END(mod_blocks);
    }
}

// MH-6 (F-9): RIGGING at gold 5000 (4000 paid): crew_min 20, 170 and 171 become 30, 255 and 0
// (bytes); maneuver_base 3 to 2, 0 kept; options 01h; the bit set: "EXTRA RIGGING ALREADY
// INSTALLED.".
UTEST(dry, MH_6_rigging)
{
    static const struct {
        uint8_t crew, crew_after, base, base_after;
    } rows[4] = {{20, 30, 3, 2}, {170, 255, 3, 2}, {171, 0, 3, 2}, {20, 30, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        MH_CASE("mh6");
        g_world.game.ship.crew_min = rows[i].crew;
        g_world.game.ship.maneuver_base = rows[i].base;
        g_party.crew[0].gold = 5000;
        want_take();
        w_world.game.ship.crew_min = rows[i].crew_after;
        w_world.game.ship.maneuver_base = rows[i].base_after;
        w_world.game.ship.options = 1;
        w_party.crew[0].gold = 1000;
        want_mod_end();
        int s = option(1, SC_R, SC_ENTER, 1);
        at_key(s, SC_X);
        dry(3, 1);
        EXPECT_STREQ("ADD EXTRA RIGGING? (4000GP)", seen[0]);
        EXPECT_TRUE(log_box("SHIP MODIFICATION DONE."));
        EXPECT_TRUE(want_is());
        DRY_END(mod_blocks);
    }

    MH_CASE("mh6b");
    g_world.game.ship.options = 1;
    want_take();
    want_mod_end();
    at_key(1, SC_R);
    at_key(2, SC_ENTER);
    at_key(3, SC_X);
    dry(3, 1);
    EXPECT_TRUE(log_box("EXTRA RIGGING ALREADY INSTALLED."));
    EXPECT_TRUE(want_is());
    DRY_END(mod_blocks);
}

// MH-7 (F-9): STRIP at gold 5000 (4000 paid): gunnery 4 to 6, 254 to 0; maneuver_base 1 to 0, 0
// kept; options 10h; the bit set: "SHIPS HULL ALREADY STRIPPED.".
UTEST(dry, MH_7_strip)
{
    static const struct {
        uint8_t gunnery, gunnery_after, base, base_after;
    } rows[3] = {{4, 6, 1, 0}, {254, 0, 1, 0}, {4, 6, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        MH_CASE("mh7");
        g_world.game.ship.gunnery = rows[i].gunnery;
        g_world.game.ship.maneuver_base = rows[i].base;
        g_party.crew[0].gold = 5000;
        want_take();
        w_world.game.ship.gunnery = rows[i].gunnery_after;
        w_world.game.ship.maneuver_base = rows[i].base_after;
        w_world.game.ship.options = 0x10;
        w_party.crew[0].gold = 1000;
        want_mod_end();
        int s = option(1, SC_S, SC_ENTER, 1);
        at_key(s, SC_X);
        dry(3, 1);
        EXPECT_STREQ("STRIP HULL? (4000GP)", seen[0]);
        EXPECT_TRUE(log_box("SHIP MODIFICATION DONE."));
        EXPECT_TRUE(want_is());
        DRY_END(mod_blocks);
    }

    MH_CASE("mh7b");
    g_world.game.ship.options = 0x10;
    want_take();
    want_mod_end();
    at_key(1, SC_S);
    at_key(2, SC_ENTER);
    at_key(3, SC_X);
    dry(3, 1);
    EXPECT_TRUE(log_box("SHIPS HULL ALREADY STRIPPED."));
    EXPECT_TRUE(want_is());
    DRY_END(mod_blocks);
}

// MH-8 (F-8, F-9): each of the six at tonnage 40: NO nothing; the price equal to the gold paid,
// gold 0; one more than the gold "YOU CAN'T AFFORD THAT.", nothing set.
UTEST(dry, MH_8_prices)
{
    static const struct {
        uint8_t hotkey;
        int32_t price;
        uint8_t bit;
    } opts[6] = {{SC_I, 4000, 4}, {SC_P, 12000, 2}, {SC_M, 200000, 0x20},
                 {SC_N, 120, 8},  {SC_R, 4000, 1},  {SC_S, 4000, 0x10}};
    for (size_t o = 0; o < COUNT(opts); o++) {
        for (int k = 0; k < 3; k++) {
            MH_CASE("mh8");
            g_party.crew[0].gold = k == 2 ? opts[o].price - 1 : opts[o].price;
            want_take();
            const char *box = NULL;
            int boxes = 0;
            if (k == 1) {
                w_party.crew[0].gold = 0;
                SHIP *s = &w_world.game.ship;
                s->options = opts[o].bit;
                if (opts[o].bit == 4) {
                    s->gunnery = 3;
                    s->cargo_capacity = 20;
                } else if (opts[o].bit == 2) {
                    s->gunnery = 3;
                    s->maneuver_base = 4;
                } else if (opts[o].bit == 1) {
                    s->crew_min = 30;
                    s->maneuver_base = 2;
                } else if (opts[o].bit == 0x10) {
                    s->gunnery = 6;
                    s->maneuver_base = 2;
                }
                if (opts[o].bit != 0x20) {
                    box = "SHIP MODIFICATION DONE.";
                    boxes = 1;
                }
            } else if (k == 2) {
                box = "YOU CAN'T AFFORD THAT.";
                boxes = 1;
            }
            want_mod_end();
            int s = option(1, opts[o].hotkey, k == 0 ? SC_ESC : SC_ENTER, boxes);
            if (k == 1 && opts[o].bit == 0x20) {
                at_key(s++, SC_X); // the material kept
            }
            at_key(s, SC_X);
            dry(3, 1);
            EXPECT_TRUE(log_box(box));
            EXPECT_TRUE(want_is());
            DRY_END(mod_blocks + (k == 1 && opts[o].bit == 0x20 ? mat_blocks : 0));
        }
    }
}

// MH-9 (F-8): THICKEN at tonnage 0: price 0, applied, no DONE box, gold kept; at -1: price -100,
// gold + 100 and the DONE box.
UTEST(dry, MH_9_tonnage)
{
    for (int k = 0; k < 2; k++) {
        MH_CASE("mh9");
        g_world.game.ship.tonnage = (int16_t)(k == 0 ? 0 : -1);
        want_take();
        w_world.game.ship.options = 4;
        w_world.game.ship.gunnery = 3;
        w_world.game.ship.cargo_capacity = 20;
        if (k == 1) {
            w_party.crew[0].gold = 1100;
        }
        want_mod_end();
        int s = option(1, SC_I, SC_ENTER, k);
        at_key(s, SC_X);
        dry(3, 1);
        EXPECT_STREQ(k == 0 ? "THICKEN HULL? (0GP)" : "THICKEN HULL? (-100GP)", seen[0]);
        EXPECT_TRUE(log_box(k == 0 ? NULL : "SHIP MODIFICATION DONE."));
        EXPECT_TRUE(want_is());
        DRY_END(mod_blocks);
    }
}

// MH-10: THICKEN, then NETTING, then EXIT in one visit: both applied, gold less both.
UTEST(dry, MH_10_two)
{
    MH_CASE("mh10");
    g_party.crew[0].gold = 10000;
    want_take();
    w_party.crew[0].gold = 10000 - 4000 - 120;
    w_world.game.ship.options = 4 | 8;
    w_world.game.ship.gunnery = 3;
    w_world.game.ship.cargo_capacity = 20;
    want_mod_end();
    int s = option(1, SC_I, SC_ENTER, 1);
    s = option(s, SC_N, SC_ENTER, 1);
    at_key(s, SC_X);
    dry(3, 1);
    static const char *const want[2] = {"SHIP MODIFICATION DONE.", "SHIP MODIFICATION DONE."};
    EXPECT_TRUE(BOXES_ARE(want));
    EXPECT_TRUE(want_is());
    DRY_END(mod_blocks);
}

// MH-11 (F-8): EXIT, ESC and a right release at EASY and at difficulty 1: ship_crew_update with
// penalty 0 as the reference's, EASY maneuver 0; quit_to_dos set: the end at once.
UTEST(dry, MH_11_ends)
{
    for (int d = 0; d < 2; d++) {
        for (int k = 0; k < 4; k++) {
            MH_CASE("mh11");
            g_prefs.difficulty = (uint8_t)d;
            g_world.game.ship.maneuver = 3;
            g_world.game.ship.maneuver_base = 2;
            if (k == 3) {
                g_sf3.quit_to_dos = 7;
            }
            want_take();
            want_mod_end();
            if (k == 0) {
                at_key(1, SC_X);
            } else if (k == 1) {
                at_key(1, SC_ESC);
            } else if (k == 2) {
                at_button(1, 1, true, 0x40, 0x40);
                at_button(1, 1, false, 0x40, 0x40);
            }
            dry(3, 1);
            EXPECT_TRUE(log_box(NULL));
            EXPECT_TRUE(want_is());
            DRY_END(mod_blocks);
        }
    }
}

// [DR-1.0.1 #288] MH-12 (F-8): MH-1's THICKEN: after "SHIP MODIFICATION DONE." the dispatcher is
// reset with SHIPMOD: the step after the box its bounds are SHIPMOD's (the audit's DEL-49059233
// leaves the box's OK button's).
static int16_t mh12_bounds[4];
static void mh12_record(void)
{
    mh12_bounds[0] = g_gui_bounds_x1;
    mh12_bounds[1] = g_gui_bounds_y1;
    mh12_bounds[2] = g_gui_bounds_x2;
    mh12_bounds[3] = g_gui_bounds_y2;
}

UTEST(dry, MH_12_reset_after_box)
{
    MH_CASE("mh12");
    GADGET *mod = btn_load("shipmod");
    ASSERT_TRUE(mod != NULL);
    gui_list_bounds(mod);
    const int16_t want[4] = {g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2, g_gui_bounds_y2};
    gui_controls_free(mod);
    ASSERT_NE(N(BOX_OK_X), N(want[0]));
    live_before = mem_test_live();
    g_party.crew[0].gold = 10000;
    memset(mh12_bounds, 0, sizeof mh12_bounds);
    int s = option(1, SC_I, SC_ENTER, 1);
    at_call(s, mh12_record);
    at_key(s + 1, SC_X);
    dry(3, 1);
    EXPECT_TRUE(log_box("SHIP MODIFICATION DONE."));
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(N(want[i]), N(mh12_bounds[i]));
    }
    DRY_END(mod_blocks);
}

// ============================================ MS: drydock_hull_material_select (F-10)

// MS-1 (F-10): W, M, S, C, Y: material 1-5, "YOUR SHIP IS REBUILT WITH THICK WOOD." to
// "... CRYSTAL."; EXIT, ESC, a right release: kept; quit_to_dos set: nothing.
UTEST(dry, MS_1_materials)
{
    static const struct {
        uint8_t key;
        uint8_t material;
        const char *box;
    } rows[8] = {{SC_W, 1, "YOUR SHIP IS REBUILT WITH THICK WOOD."},
                 {SC_M, 2, "YOUR SHIP IS REBUILT WITH METAL."},
                 {SC_S, 3, "YOUR SHIP IS REBUILT WITH STONE."},
                 {SC_C, 4, "YOUR SHIP IS REBUILT WITH CERAMICS."},
                 {SC_Y, 5, "YOUR SHIP IS REBUILT WITH CRYSTAL."},
                 {SC_X, 0, NULL},
                 {SC_ESC, 0, NULL},
                 {0, 0, NULL}};
    for (size_t i = 0; i < COUNT(rows) + 1; i++) {
        MH_CASE("ms1");
        g_world.game.ship.hull_material = 0;
        if (i == COUNT(rows)) {
            g_sf3.quit_to_dos = 7;
        }
        want_take();
        if (i < COUNT(rows)) {
            w_world.game.ship.hull_material = rows[i].material;
        }
        if (i < 7) {
            at_key(1, rows[i].key);
        } else if (i == 7) {
            at_button(1, 1, true, 0x40, 0x40);
            at_button(1, 1, false, 0x40, 0x40);
        }
        at_key(2, SC_ENTER);
        safety_keys();
        drydock_hull_material_select();
        EXPECT_TRUE(log_box(i < COUNT(rows) ? rows[i].box : NULL));
        EXPECT_TRUE(want_is());
        DRY_END(mat_blocks);
    }
}

// [DR-1.0.1 #288] MS-2 (F-10): a right release at step 1 leaves at once: W at step 2 chooses
// nothing, the material kept (the audit's DROP-14b7721d stays: W rebuilds with THICK WOOD).
UTEST(dry, MS_2_right_leaves)
{
    MH_CASE("ms2");
    g_world.game.ship.hull_material = 0;
    want_take();
    at_button(1, 1, true, 0x40, 0x40);
    at_button(1, 1, false, 0x40, 0x40);
    at_key(2, SC_W);
    safety_keys();
    drydock_hull_material_select();
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(mat_blocks);
}

// [DR-1.0.1 #288] MS-3 (F-10): the cursor hidden for the draws and shown after: with a mouse and
// the cursor hidden once, X at step 1: the count is 1 after (the audit's DEL-9dad3cf2 leaves 2).
UTEST(dry, MS_3_cursor)
{
    MH_CASE("ms3");
    want_take();
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    at_key(1, SC_X);
    safety_keys();
    drydock_hull_material_select();
    int16_t hidden = g_mouse_hide_count;
    g_mouse_present = 0;
    g_mouse_hide_count = 0;
    EXPECT_EQ(N(1), N(hidden));
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(mat_blocks);
}

// [DR-1.0.1 #288] MS-4 (F-10): THICK WOOD (14h) pressed at step 1, the mouse moved off it at 2 and
// back at 3, released over it at 4: the pass at step 2 dispatches with g_gui_state set and no
// event, which sees the mouse off the button and cancels the press, so the release chooses
// nothing and X at 6 leaves, the material kept (the audit's EQ-81899e90 skips that pass: THICK
// WOOD is chosen at 4).
UTEST(dry, MS_4_press_cancelled)
{
    MH_CASE("ms4");
    GADGET *mat = btn_load("shipmat");
    ASSERT_TRUE(mat != NULL);
    int16_t x = -1;
    int16_t y = -1;
    for (GADGET *g = mat; g != NULL; g = g->next) {
        if (g->id == 0x14) {
            x = (int16_t)(g->x + g->w / 2);
            y = (int16_t)(g->y + g->h / 2);
        }
    }
    gui_controls_free(mat);
    ASSERT_GE(N(x), N(0));
    live_before = mem_test_live();
    g_world.game.ship.hull_material = 0;
    want_take();
    at_button(1, 0, true, x, y);
    at_move(2, 0x10, 0x10);
    at_move(3, x, y);
    at_button(4, 0, false, x, y);
    at_key(6, SC_X);
    safety_keys();
    drydock_hull_material_select();
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(mat_blocks);
}

// [DR-1.0.1 #288] MS-5 (F-10): the close redraws the panel and the screen's chain: DOCK1's buttons
// after the panel; EXIT (X) at step 1: the screen after the close is the same as after the chain
// drawn again (the audit's DEL-e9abf0f1 leaves the panel's redraw over DOCK1's buttons), which
// differs from the bare panel's.
UTEST(dry, MS_5_close_redraw)
{
    MH_CASE("ms5");
    GADGET *chain = btn_load("dock1");
    ASSERT_TRUE(chain != NULL);
    live_before = mem_test_live();
    g_panel_last_button->next = chain;
    want_take();
    at_key(1, SC_X);
    safety_keys();
    drydock_hull_material_select();
    static uint8_t after[W * H], again[W * H];
    memcpy(after, tgt->bits, sizeof after);
    gui_redraw_buttons(g_screen_buttons);
    memcpy(again, tgt->bits, sizeof again);
    button_panel_redraw();
    EXPECT_EQ(0, memcmp(after, again, sizeof after));
    EXPECT_NE(0, memcmp(again, tgt->bits, sizeof again));
    memcpy(tgt->bits, after, sizeof after);
    g_panel_last_button->next = NULL;
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    DRY_END(mat_blocks);
    gui_controls_free(chain);
}

#else

// ----------------------------------------------- suite drydock_exit: one process for each case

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

// A damaged weapon in slot 2 (item 52, charges 0), named "W2".
static void exit_weapon(void)
{
    g_world.game.ship.slots[2].item = 52;
    ITEM *w = &g_world.game.weapons[2];
    memset(w, 0, sizeof *w);
    w->id = 52;
    snprintf(w->name, sizeof w->name, "W2");
}

// X-1 (F-11 (a)): the row block refused: FATAL_PORT "drydock_repair_weapons" after the call.
UTEST(drydock_exit, X_1_row_block)
{
    (void)utest_result;
    plain_begin();
    exit_weapon();
    mem_test_fail_alloc(1);
    mark("X-1");
    drydock_repair_weapons();
    fatal_returned();
}

// X-2 (F-11 (c)): a weapon name without a NUL in its 31 bytes: FATAL_PORT before the write.
UTEST(drydock_exit, X_2_name_no_nul)
{
    (void)utest_result;
    plain_begin();
    exit_weapon();
    memset(g_world.game.weapons[2].name, 'N', sizeof g_world.game.weapons[2].name);
    mark("X-2");
    drydock_repair_weapons();
    fatal_returned();
}

// X-3 (F-11 (c)): CHANGE SHIPS NAME (OK by Enter) on a ship name without a NUL in its 31 bytes:
// FATAL_PORT "drydock_action" before the copy.
UTEST(drydock_exit, X_3_ship_name_no_nul)
{
    (void)utest_result;
    plain_begin();
    memset(g_world.game.ship.name, 'S', sizeof g_world.game.ship.name);
    at_key(1, SC_ENTER);
    mark("X-3");
    drydock_action(11, 1);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_drydock: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
