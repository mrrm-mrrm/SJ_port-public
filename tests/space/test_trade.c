// [DR-1.0.1 #279] space.trade (TA-1.0.1.9 §4.1, §4.2, §4.8, §8, AD-6, AD-10, AD-12; GD-1.0.1
// RL-1, RL-8, PD-37, PD-76, PD-81, PD-82, AC-31, AC-32, §13; coding plan CP_279 §4): game/space's
// trade, trade_screen, trade_say, trade_sell and trade_buy (SJ_decomp src/sf3/OVL07.c and SF3's
// disassembly, linear 554B0-56948; docs/game/sf3-ports.md "Trading with an enemy ship"; CP_279
// F-1 to F-8's readings, SF3.bin's strings and tmp/plan279/model.txt's values written in as
// literals).
//
// Every case builds SCRATCH/<case>/ with a save folder and a current game whose DEFAULT.CRG and
// OP.CRG the row writes with the test's own 93-byte encoder (CRG.md; record k: id and item k,
// quantity 1, amount 4000, price 1000, kind 1, port_percent 0, name "T<k>"; a row overrides
// fields; holds of 32,766, 32,767 and 800 lines from one image built once). No installation: the
// engine without lib_init (test_jobs.c's plain cases) in virtual time with the identity font
// (advance 4: 28 characters a say line) on a 320 x 200 target with a pattern; a crafted SFNEG-like
// chain (ids 14h-17h, hotkeys A-D at (B9h, 2Ch + 0Eh i), EXIT 18h hotkey X, all enabled, distinct
// preset flags) as the argument and as g_sf3.parley_buttons; enemy_gold 100,000, enemy_market 0,
// the captain's gold 100,000, the ship's cargo_load 77. Inputs are acts at 100-ms steps from the
// call's first observation of time; boxes are answered by Enter; a call still waiting at step 90
// gets X and then ESC, and the row fails. Draws: g_rand at the first state whose scaled draws are
// the row's (seed_for, asserted found), a reply's draws installed by an act at its key's step
// (each segment's count checked when the next is installed). Every row asserts the draws made,
// the log ("box: <text>"), both files byte for byte, both golds, no block left and no erase
// record; the say box at a step is compared with a reference drawn from the literal on a reference
// target (test_parley.c's say_is and wrap), a formatted text also by g_sprintf_buf. A "defaced"
// box is overwritten by an act before the key, so that a redraw shows.
//
// Built a second time with SPACE_TRADE_EXITS as test_space_trade_exits, whose trade_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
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

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

// The target; the cargo record (CRG.md); the most lines a count word states; the save buffers;
// CP_279 F-1-F-3's places: the say box and its text, the choices' box, column and rows, the crafted
// chain's buttons and EXIT.
enum {
    W = 320,
    H = 200,
    CRG_REC = 0x5D,
    HOLD_MOST = 0x7FFF,
    SAVE_SF = 24000,
    SAVE_OP = 22000,
    SAY_X1 = 0xB9,
    SAY_Y1 = 0x72,
    SAY_X2 = 0x133,
    SAY_Y2 = 0x86,
    SAY_X = 0xBA,
    SAY_Y = 0x73,
    CH_X1 = 0xB7,
    CH_Y1 = 0x29,
    CH_X2 = 0x137,
    CH_Y2 = 0x61,
    CH_X = 0xD3,
    CH_Y = 0x2F,
    CH_DY = 0x0E,
    BTN_X = 0xB9,
    BTN_Y = 0x2C,
    EXIT_X = 0xE7,
    EXIT_Y = 0x64
};
// g_rand's state in every case.
static const uint32_t SEED = 0x2468ACE1u;

// ------------------------------------------------------------------------------ the fixture

static char root[PATH_LEN], cur[PATH_LEN], sav[PATH_LEN];

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

// The log: "box: <text>" for each EV_MESSAGE_BOX, and stub names.
enum { LOG_MAX = 32, LOG_NAME = 160 };
static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

static void log_push(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

// [DR-1.0.1 #288] The boxes not where their offsets put them, by the OK button, the bounds the
// box's open leaves at the event (gui_box_open): (144, 100) for a box moved by (0, 0); "MORE",
// 65 px wide moved by (5Ah, -1Eh), (234, 70). END_CHECK expects none (the audit's CONST-394e7be3,
// CONST-264c8262).
#ifndef SPACE_TRADE_EXITS
static int box_off;
#endif

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
#ifndef SPACE_TRADE_EXITS
        bool more = strcmp(ev->text, "MORE") == 0;
        if (g_gui_bounds_x1 != (more ? 234 : 144) || g_gui_bounds_y1 != (more ? 70 : 100)) {
            box_off++;
        }
#endif
        char line[LOG_NAME];
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_push(line);
    }
}

// ------------------------------------------------------------------------------ the records

static void le16(uint8_t *b, uint16_t v)
{
    b[0] = (uint8_t)(v & 0xFFu);
    b[1] = (uint8_t)(v >> 8);
}

// The test's own encoder (CRG.md): +00 id, +02 item, +04 quantity, +06 amount, +08 price (32),
// +0C six market percents, +18 six bytes, +1E name (31), +3D container (31), +5C kind.
static void crg_enc(const CARGO *c, uint8_t *b)
{
    memset(b, 0, CRG_REC);
    le16(b, (uint16_t)c->id);
    le16(b + 2, (uint16_t)c->item);
    le16(b + 4, c->quantity);
    le16(b + 6, c->amount);
    uint32_t p = (uint32_t)c->price;
    le16(b + 8, (uint16_t)(p & 0xFFFFu));
    le16(b + 10, (uint16_t)(p >> 16));
    for (int i = 0; i < 6; i++) {
        le16(b + 0x0C + 2 * i, (uint16_t)c->port_percent[i]);
    }
    memcpy(b + 0x18, c->unknown_18, 6);
    memcpy(b + 0x1E, c->name, 31);
    memcpy(b + 0x3D, c->container, 31);
    b[0x5C] = c->kind;
}

// Record k: id and item k, quantity 1, amount 4000, price 1000, kind 1, name "T<k>".
static CARGO trec(int k)
{
    CARGO c;
    memset(&c, 0, sizeof c);
    c.id = (int16_t)k;
    c.item = (int16_t)k;
    c.quantity = 1;
    c.amount = 4000;
    c.price = 1000;
    c.kind = 1;
    snprintf(c.name, sizeof c.name, "T%d", k);
    return c;
}

// file in the current game: word, then n records.
static bool crg_put(const char *file, uint16_t word, const CARGO *recs, int n)
{
    size_t size = 2 + (size_t)n * CRG_REC;
    uint8_t *b = malloc(size);
    if (b == NULL) {
        return false;
    }
    le16(b, word);
    for (int k = 0; k < n; k++) {
        crg_enc(&recs[k], b + 2 + (size_t)k * CRG_REC);
    }
    bool ok = put(cur, file, b, size);
    free(b);
    return ok;
}

// ------------------------------------------------------------------------------ the chain

static GADGET *chain;

// The crafted SFNEG-like chain's presets (button 0-3, EXIT): all enabled, springing, distinct.
static const uint16_t pre_state[5] = {0x0105, 0x0205, 0x0405, 0x0805, 0x2005};
static const uint16_t pre_flags[5] = {0x0182, 0x0202, 0x0482, 0x0802, 0x4002};

// A chain of the given ids: 14h-17h at (B9h, 2Ch + 0Eh i) 15 x 10 with hotkeys A-D, 18h the EXIT
// at (E7h, 64h) 30 x 10, hotkey X; each with its slot's presets.
static GADGET *chain_ids(const int16_t *ids, int n)
{
    static const char *const labels[4] = {"^A", "^B", "^C", "^D"};
    GADGET *first = NULL;
    GADGET *last = NULL;
    for (int i = 0; i < n; i++) {
        GADGET *g;
        int slot = ids[i] == 0x18 ? 4 : ids[i] - 0x14;
        if (slot < 4) {
            g = gui_button_create(ids[i], 100, BTN_X, (int16_t)(BTN_Y + CH_DY * slot), 0x0F, 0x0A,
                                  (int16_t)('A' + slot), labels[slot]);
        } else {
            g = gui_button_create(0x18, 100, EXIT_X, EXIT_Y, 0x1E, 0x0A, 'X', "E^XIT");
        }
        g->state = pre_state[slot];
        g->flags = pre_flags[slot];
        if (first == NULL) {
            first = g;
        } else {
            last->next = g;
        }
        last = g;
    }
    return first;
}

static const int16_t ids5[5] = {0x14, 0x15, 0x16, 0x17, 0x18};

// ------------------------------------------------------------------------------ timed input

// Inputs are timed acts at 100-ms steps from the call's first observation of time: keys, mouse
// buttons, snapshots of the picture and calls.
#define STEP(k) ((uint64_t)(k) * 100000000ULL)

// Set-1 make codes of the keys the cases press.
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_A = 0x1E,
    K_B = 0x30,
    K_C = 0x2E,
    K_D = 0x20,
    K_Q = 0x10,
    K_X = 0x2D
};

typedef enum { ACT_PUSH, ACT_SNAP, ACT_CALL } ActKind;

typedef struct Act {
    uint64_t at;
    ActKind kind;
    HostInput in;
    int slot;
    void (*fn)(void);
    bool done;
} Act;

// A snapshot: the picture and the chain's states and flags.
typedef struct Snap {
    bool taken;
    uint8_t pic[W * H];
    uint16_t state[5], flags[5];
} Snap;

enum { ACTS = 128, SNAPS = 4 };
static Act acts[ACTS];
static int acts_n;
static bool opened;
static uint64_t open_at;
#ifndef SPACE_TRADE_EXITS
// The last time the observer saw: after a call, about when it returned.
static uint64_t now_ns;
#endif
static DRAWBUF *tgt;
static Snap snaps[SNAPS];

static void snap_take(Snap *s)
{
    memcpy(s->pic, tgt->bits, sizeof s->pic);
    int i = 0;
    for (GADGET *g = chain; g != NULL && i < 5; g = g->next, i++) {
        s->state[i] = g->state;
        s->flags[i] = g->flags;
    }
    s->taken = true;
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
#ifndef SPACE_TRADE_EXITS
    now_ns = now;
#endif
    if (!opened) {
        opened = true;
        open_at = now;
    }
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || now < open_at + a->at) {
            continue;
        }
        switch (a->kind) {
        case ACT_PUSH:
            a->done = host_push_input(&a->in);
            break;
        case ACT_SNAP:
            snap_take(&snaps[a->slot]);
            a->done = true;
            break;
        case ACT_CALL:
            a->fn();
            a->done = true;
            break;
        }
    }
}

static Act *act_new(int step, ActKind kind)
{
    if (acts_n >= ACTS) {
        exit(98);
    }
    Act *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = STEP(step);
    a->kind = kind;
    return a;
}

static void at_key(int step, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    act_new(step, ACT_PUSH)->in = make;
    act_new(step, ACT_PUSH)->in = brk;
}

// ------------------------------------------------------------------------------ the starts

static FONT *fonts[6];

// The identity font (gui.controls) of the given advance: a glyph's rows are its character's code.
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

// Every font the identity font of advance 1, 4 or 5.
static void fonts_set(uint8_t advance)
{
    if (fonts[advance] == NULL) {
        fonts[advance] = font_make(6, advance);
    }
    g_font = fonts[advance];
    g_font_tiny = fonts[advance];
    g_font_normal = fonts[advance];
    g_font_large = fonts[advance];
}

// The pattern under everything.
static void fill_pattern(DRAWBUF *b)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = (uint8_t)((x * 7 + y * 13) & 0xFF);
        }
    }
    for (int i = 0; i < b->n_update; i++) {
        b->update[i].flag = 0;
    }
}

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};
static uint8_t save_sf[SAVE_SF], save_op[SAVE_OP];
static DRAWBUF *ref;
#ifndef SPACE_TRADE_EXITS
static size_t live_before;
#endif

// Every module at its image in virtual time on the fixed clock, the subscriber set
// with an empty log. [maintenance #389]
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
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    acts_n = 0;
    opened = false;
    events_subscribe(on_event, NULL);
    return true;
}

// The case's folders from nothing; the target and the reference with the pattern, the identity
// font of advance 4, the colours 11h/22h/33h, the save buffers; the chain of ids (the argument and
// parley_buttons); the golds, the market, the ship's load; g_rand at SEED.
static bool trade_begin_ids(const char *leaf, const int16_t *ids, int n)
{
    if (!engine_start()) {
        return false;
    }
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(cur, sizeof cur, "%s/current", root);
    snprintf(sav, sizeof sav, "%s/save", root);
    if (!host_remove_tree(root) || !host_make_dirs(cur) || !host_make_dirs(sav)) {
        return false;
    }
    FilesPlaces places = {sav, cur};
    files_set_places(&places);
    fonts_set(4);
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    if (tgt == NULL || ref == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    fill_pattern(tgt);
    g_gui_color_light = 0x11;
    g_gui_color_face = 0x22;
    g_gui_color_dark = 0x33;
    memset(save_sf, 0xEE, sizeof save_sf);
    memset(save_op, 0xEE, sizeof save_op);
    g_save_buffer = save_sf;
    g_sf3.save_op_buffer = save_op;
    chain = chain_ids(ids, n);
    g_sf3.parley_buttons = chain;
    g_world.enemy_crew.enemy_gold = 100000;
    g_world.enemy_crew.enemy_market = 0;
    g_party.crew[0].gold = 100000;
    g_world.game.ship.cargo_capacity = 100;
    g_world.game.ship.cargo_load = 77;
    g_rand.seed = SEED;
    log_n = 0;
    acts_n = 0;
    opened = false;
    memset(snaps, 0, sizeof snaps);
#ifndef SPACE_TRADE_EXITS
    live_before = mem_test_live();
#endif
    return true;
}

static bool trade_begin(const char *leaf) { return trade_begin_ids(leaf, ids5, 5); }

// ------------------------------------------------------------------------------ the draws

// The stream's step and value as brand_rand's (Borland's rand: the state x 015A4E35h + 1, the
// value the high word's low 15 bits), inline so that the scan below records no trace.
static int lcg_scaled(uint32_t *state, int span)
{
    *state = *state * 0x015A4E35u + 1u;
    return (int)((int32_t)((*state >> 16) & 0x7FFFu) * span / 0x8000);
}

// A draw scaled by span (r x span / 8000h, truncating) that equals value, or with upto not 0 lies
// in value..upto.
typedef struct Want {
    int span;
    int value;
    int upto;
} Want;

// The first 32-bit state from 1 whose scaled draws are want's; 0 when none is.
static uint32_t seed_for(const Want *want, size_t n)
{
    for (uint32_t s = 1; s != 0; s++) {
        uint32_t r = s;
        bool ok = true;
        for (size_t i = 0; ok && i < n; i++) {
            int v = lcg_scaled(&r, want[i].span);
            ok = want[i].upto == 0 ? v == want[i].value : v >= want[i].value && v <= want[i].upto;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

#ifndef SPACE_TRADE_EXITS

// The opening's three draws: the record of count, then the haggle's two (sale: L - 90 of 20, o -
// 30 of 50; purchase: a - 100 of 50, 110 - F of 30); -1 any.
static void opening(Want *w, int count, int index, int span2, int v2, int span3, int v3)
{
    w[0] = (Want){count, index, 0};
    w[1] = v2 < 0 ? (Want){span2, 0, span2 - 1} : (Want){span2, v2, 0};
    w[2] = v3 < 0 ? (Want){span3, 0, span3 - 1} : (Want){span3, v3, 0};
}

// The stream at state after k draws.
static uint32_t advanced(uint32_t state, int k)
{
    BorlandRand r = {state};
    for (int i = 0; i < k; i++) {
        (void)brand_rand(&r);
    }
    return r.seed;
}

// The stream in segments: segment 0 set at the call's start, each later one installed by an act at
// its step (before that step's key), which first checks the previous segment's draws.
enum { SEGS = 24 };
static uint32_t seg_seed[SEGS];
static int seg_draws[SEGS];
static int seg_n, seg_next;
static bool seg_ok;

static void seg_install(void)
{
    int k = seg_next++;
    if (k <= 0 || k >= seg_n) {
        seg_ok = false;
        return;
    }
    if (g_rand.seed != advanced(seg_seed[k - 1], seg_draws[k - 1])) {
        fprintf(stderr, "segment %d: not %d draws on\n", k - 1, seg_draws[k - 1]);
        seg_ok = false;
    }
    g_rand.seed = seg_seed[k];
}

// Segment 0 of want's draws, draws in all; false when no state gives them.
static bool seg_start(const Want *want, size_t n, int draws)
{
    seg_n = 0;
    seg_next = 1;
    seg_ok = true;
    uint32_t s = seed_for(want, n);
    seg_seed[seg_n] = s;
    seg_draws[seg_n++] = draws;
    g_rand.seed = s;
    return s != 0;
}

// A later segment installed at step.
static bool seg_at(int step, const Want *want, size_t n, int draws)
{
    if (seg_n >= SEGS) {
        return false;
    }
    uint32_t s = seed_for(want, n);
    seg_seed[seg_n] = s;
    seg_draws[seg_n++] = draws;
    act_new(step, ACT_CALL)->fn = seg_install;
    return s != 0;
}

#define SEG_AT(step, want, draws) ASSERT_TRUE(seg_at((step), (want), COUNT(want), (draws)))

// Every segment installed and the last one's draws made.
static bool segs_done(void)
{
    bool ok = seg_ok && seg_next == seg_n &&
              g_rand.seed == advanced(seg_seed[seg_n - 1], seg_draws[seg_n - 1]);
    if (!ok) {
        fprintf(stderr, "segments: %d of %d installed, ok %d, the last's draws %s\n", seg_next,
                seg_n, seg_ok,
                g_rand.seed == advanced(seg_seed[seg_n - 1], seg_draws[seg_n - 1]) ? "made"
                                                                                   : "not made");
    }
    return ok;
}

// ------------------------------------------------------------------------------ more acts

static void at_click(int step, uint8_t which)
{
    HostInput down = {HOST_MOUSE_BUTTON, 0, false, true, which, 0x10, 0xA0, 0};
    HostInput up = {HOST_MOUSE_BUTTON, 0, false, false, which, 0x10, 0xA0, 0};
    act_new(step, ACT_PUSH)->in = down;
    act_new(step, ACT_PUSH)->in = up;
}

static void at_right(int step) { at_click(step, 1); }

static void at_snap(int step, int slot)
{
    snaps[slot].taken = false;
    act_new(step, ACT_SNAP)->slot = slot;
}

static void at_call(int step, void (*fn)(void)) { act_new(step, ACT_CALL)->fn = fn; }

// g_sprintf_buf as an act saw it.
enum { NOTES = 24 };
static char notes[NOTES][160];
static int notes_n;

static void note(void)
{
    if (notes_n < NOTES) {
        snprintf(notes[notes_n], sizeof notes[0], "%s", g_sprintf_buf);
    }
    notes_n++;
}

static void at_note(int step) { at_call(step, note); }

// The choices' box and the say box overwritten (55h), so that a redraw shows.
static void deface(void)
{
    for (int y = CH_Y1; y <= SAY_Y2; y++) {
        for (int x = SAY_X1 - 2; x <= CH_X2; x++) {
            tgt->bits[y * W + x] = 0x55;
        }
    }
}

// ------------------------------------------------------------------------------ the checks

static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0;
    }
    if (!ok) {
        for (size_t i = 0; i < n; i++) {
            fprintf(stderr, "want %zu: %s\n", i, want[i]);
        }
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "log %zu: %s\n", i, log_names[i]);
        }
    }
    return ok;
}

#define LOG_IS(want) log_is((want), COUNT(want))

static bool log_one(const char *entry) { return log_is(&entry, 1); }

static bool notes_are(const char *const *want, int n)
{
    bool ok = notes_n == n;
    for (int i = 0; ok && i < n; i++) {
        ok = strcmp(notes[i], want[i]) == 0;
    }
    if (!ok) {
        for (int i = 0; i < n; i++) {
            fprintf(stderr, "want note %d: %s\n", i, want[i]);
        }
        for (int i = 0; i < notes_n && i < NOTES; i++) {
            fprintf(stderr, "note %d: %s\n", i, notes[i]);
        }
    }
    return ok;
}

#define NOTES_ARE(want) notes_are((want), (int)COUNT(want))

static uint8_t *crg_load(const char *file, size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", cur, file);
    return host_load_file(path, n);
}

static bool crg_absent(const char *file)
{
    size_t n = 0;
    uint8_t *b = crg_load(file, &n);
    host_free(b);
    if (b != NULL) {
        fprintf(stderr, "%s: %zu bytes, expected none\n", file, n);
    }
    return b == NULL;
}

// file equal to the bytes want of n; the first difference on stderr.
static bool bytes_are(const char *file, const uint8_t *want, size_t want_n)
{
    size_t got_n = 0;
    uint8_t *got = crg_load(file, &got_n);
    bool ok = got != NULL && got_n == want_n && memcmp(got, want, want_n) == 0;
    if (!ok) {
        size_t at = 0;
        while (got != NULL && at < got_n && at < want_n && got[at] == want[at]) {
            at++;
        }
        fprintf(stderr, "%s: %zu bytes (want %zu), first difference at byte %zu\n", file,
                got != NULL ? got_n : 0, want_n, at);
    }
    host_free(got);
    return ok;
}

// file holding word and the n records, byte for byte.
static bool crg_is(const char *file, uint16_t word, const CARGO *recs, int n)
{
    size_t size = 2 + (size_t)n * CRG_REC;
    uint8_t *b = malloc(size);
    if (b == NULL) {
        return false;
    }
    le16(b, word);
    for (int k = 0; k < n; k++) {
        crg_enc(&recs[k], b + 2 + (size_t)k * CRG_REC);
    }
    bool ok = bytes_are(file, b, size);
    free(b);
    return ok;
}

// The image of 32,767 records trec(k), built once.
static uint8_t *big_img;

static bool big_build(void)
{
    if (big_img == NULL) {
        big_img = malloc((size_t)HOLD_MOST * CRG_REC);
        if (big_img == NULL) {
            return false;
        }
        for (int k = 0; k < HOLD_MOST; k++) {
            CARGO c = trec(k);
            crg_enc(&c, big_img + (size_t)k * CRG_REC);
        }
    }
    return true;
}

// file: the count word n and the image's first n records.
static bool big_put(const char *file, int n)
{
    if (!big_build()) {
        return false;
    }
    uint8_t *b = malloc(2 + (size_t)n * CRG_REC);
    if (b == NULL) {
        return false;
    }
    le16(b, (uint16_t)n);
    memcpy(b + 2, big_img, (size_t)n * CRG_REC);
    bool ok = put(cur, file, b, 2 + (size_t)n * CRG_REC);
    free(b);
    return ok;
}

// file: word, the image's first n records but skip (-1 none), then extra's k.
static bool big_is(const char *file, uint16_t word, int n, int skip, const CARGO *extra, int k)
{
    int recs = n - (skip >= 0 ? 1 : 0) + k;
    uint8_t *b = malloc(2 + (size_t)recs * CRG_REC);
    if (b == NULL || !big_build()) {
        free(b);
        return false;
    }
    le16(b, word);
    uint8_t *p = b + 2;
    for (int i = 0; i < n; i++) {
        if (i != skip) {
            memcpy(p, big_img + (size_t)i * CRG_REC, CRG_REC);
            p += CRG_REC;
        }
    }
    for (int i = 0; i < k; i++) {
        crg_enc(&extra[i], p);
        p += CRG_REC;
    }
    bool ok = bytes_are(file, b, 2 + (size_t)recs * CRG_REC);
    free(b);
    return ok;
}

static bool golds_are(int32_t enemy, int32_t captain)
{
    bool ok = g_world.enemy_crew.enemy_gold == enemy && g_party.crew[0].gold == captain;
    if (!ok) {
        fprintf(stderr, "golds: enemy %ld (want %ld), captain %ld (want %ld)\n",
                (long)g_world.enemy_crew.enemy_gold, (long)enemy, (long)g_party.crew[0].gold,
                (long)captain);
    }
    return ok;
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

// ref filled with the pattern and current, saving off; tgt current again, saving back.
static uint16_t saving_kept;

static void ref_on(void)
{
    saving_kept = g_drawbuf_erase_enabled;
    g_drawbuf_erase_enabled = 0;
    fill_pattern(ref);
    drawbuf_select(ref);
}

static void ref_off(void)
{
    drawbuf_select(tgt);
    g_drawbuf_erase_enabled = saving_kept;
}

// text cut as F-1 cuts it at w characters a line (an identity font's advance into 110 px).
enum { WRAP_MAX = 12, WRAP_W = 110 };

static int wrap(const char *text, int w, char lines[WRAP_MAX][WRAP_W + 1])
{
    int n = 0;
    while (*text != '\0' && n < WRAP_MAX) {
        char line[WRAP_W + 2];
        int j = 0;
        line[0] = '\0';
        while (j < w && *text != '\0') {
            line[j] = *text;
            line[j + 1] = '\0';
            j++;
            text++;
        }
        if (*text != '\0') {
            while (line[j] != ' ' && j != 0) {
                j--;
                text--;
            }
            text++;
            line[j + 1] = '\0';
        }
        snprintf(lines[n], WRAP_W + 1, "%s", line);
        n++;
    }
    return n;
}

// The say box of got holding text's last page (three lines a page) at w characters a line.
static bool say_w(const char *row, const uint8_t *got, const char *text, int w)
{
    char lines[WRAP_MAX][WRAP_W + 1];
    int n = wrap(text, w, lines);
    int first = n > 0 ? (n - 1) / 3 * 3 : 0;
    ref_on();
    RECT r = {SAY_X1, SAY_Y1, SAY_X2, SAY_Y2};
    gfx_set_color(0x27);
    gfx_fill_rect(&r);
    gfx_set_color(0x10);
    for (int i = first; i < n; i++) {
        text_move_to(SAY_X, (int16_t)(SAY_Y + 7 * (i - first)));
        text_draw(lines[i]);
    }
    ref_off();
    return region_equal(row, got, SAY_X1, SAY_Y1, SAY_X2, SAY_Y2);
}

static bool said(const char *row, const uint8_t *got, const char *text)
{
    return say_w(row, got, text, 28);
}

// The choices' box of s: filled in 27h, the texts in 20h at (D3h, 2Fh + 0Eh i), the first enabled
// buttons drawn with the states and flags s saw (the walk's draw bit 1 set again: the draw clears
// it).
static bool choices_are(const char *row, const Snap *s, const char *const *texts, int n,
                        int enabled)
{
    ref_on();
    RECT r = {CH_X1, CH_Y1, CH_X2, CH_Y2};
    gfx_set_color(0x27);
    gfx_fill_rect(&r);
    for (int i = 0; i < n; i++) {
        text_draw_shadowed(CH_X, (int16_t)(CH_Y + CH_DY * i), 0x20, texts[i]);
    }
    GADGET *c = chain_ids(ids5, 5);
    GADGET *g = c;
    for (int i = 0; i < enabled; i++) {
        g->state = s->state[i];
        g->flags = (uint16_t)(s->flags[i] | 1u);
        gui_button_draw(g);
        g = g->next;
    }
    gui_controls_free(c);
    ref_off();
    return s->taken && region_equal(row, s->pic, CH_X1, CH_Y1, CH_X2, CH_Y2);
}

static const char *const T_MENU[2] = {"I WANT TO BUY.", "I WANT TO SELL."};
static const char *const T_SELL[4] = {"OK.", "I WANT A BIT MORE.", "I WANT A LOT MORE.",
                                      "FORGET IT."};
static const char *const T_BUY[4] = {"OK.", "I'LL GIVE A BIT LESS.", "I'LL GIVE A LOT LESS.",
                                     "FORGET IT."};

// The menu in s: the two texts, the first two buttons, "OK, LETS TRADE.".
static bool menu_in(const char *row, const Snap *s)
{
    return choices_are(row, s, T_MENU, 2, 2) && said(row, s->pic, "OK, LETS TRADE.");
}

// A haggle's screen in s: its four texts, the first four buttons, the words.
static bool haggle_in(const char *row, const Snap *s, const char *const *texts, const char *words)
{
    return choices_are(row, s, texts, 4, 4) && said(row, s->pic, words);
}

// What every call ends with: no erase record, the blocks freed, the input drained.
static void end_check(int *utest_result)
{
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_EQ(N(0), N(box_off)); // [DR-1.0.1 #288]
    box_off = 0;
    HostInput in;
    while (host_next_input(&in)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
}

#define END_CHECK() end_check(utest_result)

// Before a timed call: the input drained, the schedule restarting at its first observation, the
// log and the notes empty, the blocks counted; X at steps 90-94 and ESC at 95-97 end a call
// still waiting there.
static void prepare(void)
{
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
    acts_n = 0;
    for (int i = 90; i < 95; i++) {
        at_key(i, K_X);
    }
    for (int i = 95; i < 98; i++) {
        at_key(i, K_ESC);
    }
    opened = false;
    log_n = 0;
    notes_n = 0;
    live_before = mem_test_live();
}

// After a call: returned before step 90; the acts dropped.
static void finish(int *utest_result)
{
    EXPECT_LT(N(now_ns), N(open_at + STEP(90)));
    acts_n = 0;
}

#define FINISH() finish(utest_result)

// Returned at step k (after it, before k + 1).
static bool returned_at(int k)
{
    return now_ns >= open_at + STEP(k) && now_ns < open_at + STEP(k + 1);
}

#define CASE(leaf) ASSERT_TRUE(trade_begin(leaf))

// The opening segment of a haggle (3 draws, more when given), asserted found.
#define OPEN_SEG(want, draws) ASSERT_TRUE(seg_start((want), COUNT(want), (draws)))

// ============================================================================== SY: trade_say

// One trade_say of text with Enter at steps 1-3 for its MORE boxes.
static void say_run(const char *text, int boxes)
{
    prepare();
    for (int i = 1; i <= boxes; i++) {
        at_key(i, K_ENTER);
    }
    char buf[256];
    snprintf(buf, sizeof buf, "%s", text);
    trade_say(buf);
}

static void parley_run_say(const char *text, int boxes)
{
    prepare();
    for (int i = 1; i <= boxes; i++) {
        at_key(i, K_ENTER);
    }
    char buf[256];
    snprintf(buf, sizeof buf, "%s", text);
    parley_say(buf);
}

// SY-1 (F-1; R-2): texts of 1, 3, 4 and 5 lines (the last a word of 30 characters, cut a character
// a line until the rest fits): the box filled 27h, the last page's lines at (BAh, 73h + 7k) in 10h;
// 3 lines no box; 4 and 5 lines "box: MORE" after the third, the rest from the first row; no draw;
// the picture equal to parley_say's of the same text.
UTEST(trade, SY_1_lines)
{
    static const struct {
        const char *text;
        int lines;
    } rows[4] = {
        {"OK, LETS TRADE.", 1},
        {"HMM... I AM A BIT SHORT OF CASH. WILL YOU TAKE 370 GOLD FOR YOUR T2?", 3},
        {"ONE TWO THREE FOUR FIVE SIX SEVEN EIGHT NINE TEN ELEVEN TWELVE THIRTEEN FOURTEEN "
         "FIFTEEN SIXTEEN",
         4},
        {"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123 END", 5}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CASE("sy1");
        char lines[WRAP_MAX][WRAP_W + 1];
        ASSERT_EQ(N(rows[i].lines), N(wrap(rows[i].text, 28, lines)));
        int boxes = rows[i].lines > 3 ? 1 : 0;
        say_run(rows[i].text, boxes);
        FINISH();
        char row[16];
        snprintf(row, sizeof row, "SY-1 %zu", i);
        EXPECT_TRUE(said(row, tgt->bits, rows[i].text));
        if (boxes > 0) {
            EXPECT_TRUE(log_one("box: MORE"));
        } else {
            EXPECT_EQ(N(0), N(log_n));
        }
        EXPECT_EQ(N(SEED), N(g_rand.seed));
        END_CHECK();
        static uint8_t mine[W * H];
        memcpy(mine, tgt->bits, sizeof mine);
        fill_pattern(tgt);
        parley_run_say(rows[i].text, boxes);
        FINISH();
        EXPECT_EQ(0, memcmp(mine, tgt->bits, sizeof mine));
        END_CHECK();
    }
}

// SY-2 (F-1, F-7 (c)): at advance 5 a line holds 22 characters (110 px): a word of 22, a space, a
// word: the first line the word's first character alone, then its other 21 and the space, then
// the last word; at advance 1 a word of 109 characters on one line (X-1: 110 is fatal).
UTEST(trade, SY_2_width)
{
    CASE("sy2");
    fonts_set(5);
    static const char text5[] = "ABCDEFGHIJKLMNOPQRSTUV WXYZ";
    char lines[WRAP_MAX][WRAP_W + 1];
    ASSERT_EQ(N(3), N(wrap(text5, 22, lines)));
    EXPECT_STREQ("A", lines[0]);
    EXPECT_STREQ("BCDEFGHIJKLMNOPQRSTUV ", lines[1]);
    say_run(text5, 0);
    FINISH();
    EXPECT_TRUE(say_w("SY-2 5", tgt->bits, text5, 22));
    EXPECT_EQ(N(0), N(log_n));
    fonts_set(1);
    char word[110];
    memset(word, 'M', 109);
    word[109] = '\0';
    say_run(word, 0);
    FINISH();
    EXPECT_TRUE(say_w("SY-2 1", tgt->bits, word, 110));
    EXPECT_EQ(N(0), N(log_n));
    fonts_set(4);
    END_CHECK();
}

// ============================================================================== TS: the screen

// TS-1 (F-2): X at step 2: the menu at step 1 (the two texts, "OK, LETS TRADE.", buttons 1-2
// enabled and drawn: state | 1, flags & ~80h | 1, which bit the draw clears; 3-4 disabled: state &
// ~1, flags | 80h, not drawn; 5 untouched); returned at step 2; no draw, no box, no file made.
UTEST(trade, TS_1_menu)
{
    CASE("ts1");
    prepare();
    at_snap(1, 0);
    at_key(2, K_X);
    trade_screen(chain);
    FINISH();
    EXPECT_TRUE(returned_at(2));
    EXPECT_TRUE(menu_in("TS-1", &snaps[0]));
    for (int i = 0; i < 2; i++) {
        EXPECT_EQ(N(pre_state[i] | 1), N(snaps[0].state[i]));
        EXPECT_EQ(N(pre_flags[i] & ~0x81), N(snaps[0].flags[i])); // | 1, cleared by the draw
    }
    for (int i = 2; i < 4; i++) {
        EXPECT_EQ(N(pre_state[i] & ~1), N(snaps[0].state[i]));
        EXPECT_EQ(N(pre_flags[i] | 0x80), N(snaps[0].flags[i]));
    }
    EXPECT_EQ(N(pre_state[4]), N(snaps[0].state[4]));
    EXPECT_EQ(N(pre_flags[4]), N(snaps[0].flags[4]));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(crg_absent("DEFAULT.CRG"));
    EXPECT_TRUE(crg_absent("OP.CRG"));
    END_CHECK();
}

// TS-2 (GD:PD-37, GD:AC-31): ESC before any choice (the boxes defaced at step 1), the menu again
// at step 3, X at 4; again with a right release; each run twice: no trade (no draw, no box, the
// files as written), the menu drawn again; both runs' pictures, files and streams alike.
UTEST(trade, TS_2_esc_first)
{
    static uint8_t first[W * H];
    for (int leave = 0; leave < 2; leave++) {
        for (int run = 0; run < 2; run++) {
            CASE("ts2");
            CARGO h[1] = {trec(1)};
            CARGO o[1] = {trec(2)};
            ASSERT_TRUE(crg_put("DEFAULT.CRG", 1, h, 1) && crg_put("OP.CRG", 1, o, 1));
            prepare();
            at_call(1, deface);
            if (leave == 0) {
                at_key(2, K_ESC);
            } else {
                at_right(2);
            }
            at_snap(3, 0);
            at_key(4, K_X);
            trade_screen(chain);
            FINISH();
            const char *row = leave == 0 ? "TS-2 ESC" : "TS-2 right";
            EXPECT_TRUE(returned_at(4));
            EXPECT_TRUE(menu_in(row, &snaps[0]));
            EXPECT_EQ(N(SEED), N(g_rand.seed));
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_TRUE(crg_is("DEFAULT.CRG", 1, h, 1));
            EXPECT_TRUE(crg_is("OP.CRG", 1, o, 1));
            if (run == 0) {
                memcpy(first, snaps[0].pic, sizeof first);
            } else {
                EXPECT_EQ(0, memcmp(first, snaps[0].pic, sizeof first));
            }
            END_CHECK();
        }
    }
}

// TS-3 (F-2; GD:PD-37): A on an empty OP.CRG (the box answered), ESC; B on an empty DEFAULT.CRG,
// ESC, a right release; X: the last choice repeated once per key, 0 and 1: "to sell" x 2, "Capt'n"
// x 3; no draw; the files as written.
UTEST(trade, TS_3_esc_repeats)
{
    CASE("ts3");
    ASSERT_TRUE(crg_put("DEFAULT.CRG", 0, NULL, 0) && crg_put("OP.CRG", 0, NULL, 0));
    prepare();
    at_key(1, K_A);
    at_key(2, K_ENTER);
    at_key(3, K_ESC);
    at_key(4, K_ENTER);
    at_key(5, K_B);
    at_key(6, K_ENTER);
    at_key(7, K_ESC);
    at_key(8, K_ENTER);
    at_right(9);
    at_key(10, K_ENTER);
    at_key(11, K_X);
    trade_screen(chain);
    FINISH();
    EXPECT_TRUE(returned_at(11));
    static const char *const want[5] = {
        "box: We have no cargo to sell to you.", "box: We have no cargo to sell to you.",
        "box: We have no cargo, Capt'n", "box: We have no cargo, Capt'n",
        "box: We have no cargo, Capt'n"};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 0, NULL, 0));
    EXPECT_TRUE(crg_is("OP.CRG", 0, NULL, 0));
    END_CHECK();
}

// TS-4 (F-2): C and D (disabled), Q (no button), then X: nothing until X at step 4.
UTEST(trade, TS_4_nothing)
{
    CASE("ts4");
    prepare();
    at_key(1, K_C);
    at_key(2, K_D);
    at_key(3, K_Q);
    at_key(4, K_X);
    trade_screen(chain);
    FINISH();
    EXPECT_TRUE(returned_at(4));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    END_CHECK();
}

// TS-5 (F-2, F-7): the chain [14h, 15h, 18h]: nothing disabled (the third is the last), X leaves.
UTEST(trade, TS_5_chain_3)
{
    static const int16_t ids[3] = {0x14, 0x15, 0x18};
    ASSERT_TRUE(trade_begin_ids("ts5", ids, 3));
    prepare();
    at_snap(1, 0);
    at_key(2, K_X);
    trade_screen(chain);
    FINISH();
    EXPECT_TRUE(returned_at(2));
    EXPECT_EQ(N(pre_state[4]), N(snaps[0].state[2]));
    EXPECT_EQ(N(pre_flags[4]), N(snaps[0].flags[2]));
    EXPECT_TRUE(said("TS-5", snaps[0].pic, "OK, LETS TRADE."));
    gui_controls_free(chain);
    live_before = mem_test_live();
    END_CHECK();
}

// [DR-1.0.1 #288] A left button's press or release, or a move, at (x, y).
static void at_mouse(int step, HostInputKind kind, bool down, int16_t x, int16_t y)
{
    HostInput in = {kind, 0, false, down, 0, x, y, 0};
    act_new(step, ACT_PUSH)->in = in;
}

// EXIT's centre and a point outside every button.
enum { EXIT_CX = EXIT_X + 15, EXIT_CY = EXIT_Y + 5, OFF_X = 0x10, OFF_Y = 0xA0 };

// [DR-1.0.1 #288] TS-6 (F-2, F-4): a left click on EXIT (a press at step 1, the release at 2)
// returns at step 2: a mouse event (code 1) dispatches with the dispatcher idle (the audit's
// CONST-41c350b2, which dispatches it only while g_gui_state is set, waits for X at step 90).
UTEST(trade, TS_6_mouse_exit)
{
    CASE("ts6");
    prepare();
    at_mouse(1, HOST_MOUSE_BUTTON, true, EXIT_CX, EXIT_CY);
    at_mouse(2, HOST_MOUSE_BUTTON, false, EXIT_CX, EXIT_CY);
    trade_screen(chain);
    FINISH();
    EXPECT_TRUE(returned_at(2));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    END_CHECK();
}

// [DR-1.0.1 #288] TS-7 (F-2, F-4): EXIT pressed at step 1, the mouse moved off it at 2 and back at
// 3, released over it at 4: the pass at step 2 dispatches with g_gui_state set and no event, which
// sees the mouse off EXIT and cancels the press, so the release fires nothing and X at 6 leaves
// (the audit's DROP-392034e8 and EQ-48b33ecc skip that pass: EXIT fires at 4).
UTEST(trade, TS_7_press_cancelled)
{
    CASE("ts7");
    prepare();
    at_mouse(1, HOST_MOUSE_BUTTON, true, EXIT_CX, EXIT_CY);
    at_mouse(2, HOST_MOUSE_MOVE, false, OFF_X, OFF_Y);
    at_mouse(3, HOST_MOUSE_MOVE, false, EXIT_CX, EXIT_CY);
    at_mouse(4, HOST_MOUSE_BUTTON, false, EXIT_CX, EXIT_CY);
    at_key(6, K_X);
    trade_screen(chain);
    FINISH();
    EXPECT_TRUE(returned_at(6));
    EXPECT_EQ(N(0), N(log_n));
    END_CHECK();
}

// [DR-1.0.1 #288] TS-8 (F-2): the round's start resets the dispatcher with the chain: the
// dispatcher left by the caller with default 77, EXIT active and bounds (1, 1)-(2, 2); at the
// first observation the default is -1, nothing is active and the bounds are the chain's (the
// audit's DEL-f9265176 keeps the caller's).
static int16_t ts8_bounds[4], ts8_default;
static const GADGET *ts8_active;

static void ts8_record(void)
{
    ts8_default = g_gui_default_id;
    ts8_active = g_gui_active;
    ts8_bounds[0] = g_gui_bounds_x1;
    ts8_bounds[1] = g_gui_bounds_y1;
    ts8_bounds[2] = g_gui_bounds_x2;
    ts8_bounds[3] = g_gui_bounds_y2;
}

UTEST(trade, TS_8_round_start)
{
    CASE("ts8");
    prepare();
    GADGET *exit_button = chain;
    while (exit_button->next != NULL) {
        exit_button = exit_button->next;
    }
    g_gui_default_id = 77;
    g_gui_active = exit_button;
    g_gui_state = 0;
    g_gui_bounds_x1 = g_gui_bounds_y1 = 1;
    g_gui_bounds_x2 = g_gui_bounds_y2 = 2;
    ts8_default = 0;
    ts8_active = exit_button;
    at_call(0, ts8_record);
    at_key(2, K_X);
    trade_screen(chain);
    FINISH();
    EXPECT_TRUE(returned_at(2));
    EXPECT_EQ(N(-1), N(ts8_default));
    EXPECT_TRUE(ts8_active == NULL);
    gui_list_bounds(chain);
    EXPECT_EQ(N(g_gui_bounds_x1), N(ts8_bounds[0]));
    EXPECT_EQ(N(g_gui_bounds_y1), N(ts8_bounds[1]));
    EXPECT_EQ(N(g_gui_bounds_x2), N(ts8_bounds[2]));
    EXPECT_EQ(N(g_gui_bounds_y2), N(ts8_bounds[3]));
    END_CHECK();
}

// ============================================================================== SL: the sale

// SL-1 (F-3): DEFAULT.CRG of count 0 (2 bytes); missing: "box: We have no cargo, Capt'n" (Enter at
// 1), no draw, returned at step 1; the file as it was / absent.
UTEST(trade, SL_1_no_cargo)
{
    for (int k = 0; k < 2; k++) {
        CASE("sl1");
        if (k == 0) {
            ASSERT_TRUE(crg_put("DEFAULT.CRG", 0, NULL, 0));
        }
        prepare();
        at_key(1, K_ENTER);
        trade_sell(chain);
        FINISH();
        EXPECT_TRUE(returned_at(1));
        EXPECT_TRUE(log_one("box: We have no cargo, Capt'n"));
        EXPECT_EQ(N(SEED), N(g_rand.seed));
        EXPECT_TRUE(k == 0 ? crg_is("DEFAULT.CRG", 0, NULL, 0) : crg_absent("DEFAULT.CRG"));
        EXPECT_TRUE(crg_absent("OP.CRG"));
        EXPECT_TRUE(golds_are(100000, 100000));
        END_CHECK();
    }
}

// SL-2 (F-3): hold [T0, T1, T2], index 2, L 100, o 50; D at 2: the four texts, buttons 1-4 enabled
// and drawn, 5 untouched; "I'LL GIVE YOU 500 GOLD FOR YOUR T2."; 3 draws; DEFAULT.CRG byte for
// byte. The record's draw at r 0 is index 0, at r 32767 index 2.
UTEST(trade, SL_2_opening)
{
    CASE("sl2");
    CARGO h[3] = {trec(0), trec(1), trec(2)};
    ASSERT_TRUE(crg_put("DEFAULT.CRG", 3, h, 3));
    Want w[3];
    opening(w, 3, 2, 20, 10, 50, 20);
    OPEN_SEG(w, 3);
    prepare();
    at_snap(1, 0);
    at_key(2, K_D);
    trade_sell(chain);
    FINISH();
    EXPECT_TRUE(returned_at(2));
    EXPECT_TRUE(haggle_in("SL-2", &snaps[0], T_SELL, "I'LL GIVE YOU 500 GOLD FOR YOUR T2."));
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(N(pre_state[i] | 1), N(snaps[0].state[i]));
        EXPECT_EQ(N(pre_flags[i] & ~0x81), N(snaps[0].flags[i])); // | 1, cleared by the draw
    }
    EXPECT_EQ(N(pre_state[4]), N(snaps[0].state[4]));
    EXPECT_EQ(N(pre_flags[4]), N(snaps[0].flags[4]));
    EXPECT_TRUE(segs_done());
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 3, h, 3));
    EXPECT_TRUE(crg_absent("OP.CRG"));
    EXPECT_TRUE(golds_are(100000, 100000));
    END_CHECK();
    // The record's draw at r 0 and r 32767 (a span of 8000h is r itself).
    static const struct {
        int r;
        const char *words;
    } ends[2] = {{0, "I'LL GIVE YOU 500 GOLD FOR YOUR T0."},
                 {32767, "I'LL GIVE YOU 500 GOLD FOR YOUR T2."}};
    for (int k = 0; k < 2; k++) {
        CASE("sl2b");
        ASSERT_TRUE(crg_put("DEFAULT.CRG", 3, h, 3));
        Want e[3] = {{0x8000, ends[k].r, 0}, {20, 0, 19}, {50, 20, 0}};
        OPEN_SEG(e, 3);
        prepare();
        at_snap(1, 0);
        at_key(2, K_D);
        trade_sell(chain);
        FINISH();
        EXPECT_TRUE(said("SL-2 r", snaps[0].pic, ends[k].words));
        EXPECT_TRUE(segs_done());
        END_CHECK();
    }
}

// SL-3 (F-3, C-5; GD §13): the offer at o 50 of one record (market k = 0-5, one per row): percent
// 0, 100, 20, -50, 3, -3: 500, 1000, 3000, -500, 17166, -16166; at market 0: 1 @ 4000: 0; 65535 @
// 1000: 8191; 3999 @ 1000: 499; 4000 @ 1,000,000: -24288 (not the shops' 1,000,000 path); 4000 @
// 524,288: -262144; 4000 @ -4000: -2000.
UTEST(trade, SL_3_values)
{
    static const struct {
        uint8_t market;
        int16_t pct;
        uint16_t amount;
        int32_t price;
        long offer;
    } rows[12] = {{0, 0, 4000, 1000, 500},
                  {1, 100, 4000, 1000, 1000},
                  {2, 20, 4000, 1000, 3000},
                  {3, -50, 4000, 1000, -500},
                  {4, 3, 4000, 1000, 17166},
                  {5, -3, 4000, 1000, -16166},
                  {0, 0, 1, 4000, 0},
                  {0, 0, 65535, 1000, 8191},
                  {0, 0, 3999, 1000, 499},
                  {0, 0, 4000, 1000000, -24288},
                  {0, 0, 4000, 524288, -262144},
                  {0, 0, 4000, -4000, -2000}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CASE("sl3");
        CARGO h[1] = {trec(0)};
        h[0].amount = rows[i].amount;
        h[0].price = rows[i].price;
        h[0].port_percent[rows[i].market] = rows[i].pct;
        ASSERT_TRUE(crg_put("DEFAULT.CRG", 1, h, 1));
        g_world.enemy_crew.enemy_market = rows[i].market;
        Want w[3];
        opening(w, 1, 0, 20, -1, 50, 20);
        OPEN_SEG(w, 3);
        prepare();
        at_key(1, K_D);
        trade_sell(chain);
        FINISH();
        char want[64];
        snprintf(want, sizeof want, "I'LL GIVE YOU %ld GOLD FOR YOUR T0.", rows[i].offer);
        EXPECT_STREQ(want, g_sprintf_buf);
        char row[16];
        snprintf(row, sizeof row, "SL-3 %zu", i);
        EXPECT_TRUE(said(row, tgt->bits, want));
        EXPECT_TRUE(segs_done());
        EXPECT_TRUE(crg_is("DEFAULT.CRG", 1, h, 1));
        END_CHECK();
    }
}

// SL-4 (F-4): OK at the offer 500 (index 2, o 50) with enemy_gold 500: sold at step 2: the enemy 0,
// the captain + 500, OP.CRG [T2], DEFAULT.CRG [T0, T1], no further draw. With 499: the shown offer
// 499; OK: o 50 - (3 + 10) = 37, "HMM... TAKE 370 GOLD FOR YOUR T2?" (uncapped), 1 draw, nothing
// moved; D ends.
UTEST(trade, SL_4_ok)
{
    CARGO h[3] = {trec(0), trec(1), trec(2)};
    CASE("sl4");
    ASSERT_TRUE(crg_put("DEFAULT.CRG", 3, h, 3));
    g_world.enemy_crew.enemy_gold = 500;
    Want w[3];
    opening(w, 3, 2, 20, -1, 50, 20);
    OPEN_SEG(w, 3);
    prepare();
    at_key(1, K_A);
    trade_sell(chain);
    FINISH();
    EXPECT_TRUE(returned_at(1));
    EXPECT_TRUE(segs_done());
    EXPECT_TRUE(golds_are(0, 100500));
    CARGO sold[1] = {trec(2)};
    EXPECT_TRUE(crg_is("OP.CRG", 1, sold, 1));
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 2, h, 2));
    EXPECT_EQ(N(0), N(log_n));
    END_CHECK();

    CASE("sl4b");
    ASSERT_TRUE(crg_put("DEFAULT.CRG", 3, h, 3));
    g_world.enemy_crew.enemy_gold = 499;
    OPEN_SEG(w, 3);
    prepare();
    at_snap(1, 0);
    static const Want d3[1] = {{10, 3, 0}};
    SEG_AT(2, d3, 1);
    at_key(2, K_A);
    at_snap(3, 1);
    at_key(4, K_D);
    trade_sell(chain);
    FINISH();
    EXPECT_TRUE(said("SL-4 shown", snaps[0].pic, "I'LL GIVE YOU 499 GOLD FOR YOUR T2."));
    static const char short_370[] =
        "HMM... I AM A BIT SHORT OF CASH. WILL YOU TAKE 370 GOLD FOR YOUR T2?";
    EXPECT_TRUE(said("SL-4 short", snaps[1].pic, short_370));
    EXPECT_STREQ(short_370, g_sprintf_buf);
    EXPECT_TRUE(segs_done());
    EXPECT_TRUE(golds_are(499, 100000));
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 3, h, 3));
    EXPECT_TRUE(crg_absent("OP.CRG"));
    END_CHECK();
}

// SL-5 (F-4): short of cash at enemy_gold 0 (one record, o 35): o 35 d 0: 25; 25 d 0: 15; 15 d 0:
// 10 (5 floored); BIT MORE up (d100 40, d10 5) 20; 20 d 0: 10; up (40, 4) 19; 19 d 0: 10 (9
// floored); up (40, 4) 19; BIT MORE down (d100 0, d10 7) 11; 11 d 9: 10 (-8 floored); 10 d 0: 10.
// Each short offer shown uncapped; the BIT MORE offers capped at 0.
UTEST(trade, SL_5_short)
{
    CASE("sl5");
    CARGO h[1] = {trec(0)};
    ASSERT_TRUE(crg_put("DEFAULT.CRG", 1, h, 1));
    g_world.enemy_crew.enemy_gold = 0;
    Want w[3];
    opening(w, 1, 0, 20, -1, 50, 5);
    OPEN_SEG(w, 3);
    prepare();
    static const Want d0[1] = {{10, 0, 0}};
    static const Want d9[1] = {{10, 9, 0}};
    static const Want up5[2] = {{100, 40, 99}, {10, 5, 0}};
    static const Want up4[2] = {{100, 40, 99}, {10, 4, 0}};
    static const Want down7[2] = {{100, 0, 39}, {10, 7, 0}};
    static const struct {
        const Want *want;
        int n;
        uint8_t key;
    } presses[11] = {{d0, 1, K_A},    {d0, 1, K_A},  {d0, 1, K_A}, {up5, 2, K_B},
                     {d0, 1, K_A},    {up4, 2, K_B}, {d0, 1, K_A}, {up4, 2, K_B},
                     {down7, 2, K_B}, {d9, 1, K_A},  {d0, 1, K_A}};
    for (int i = 0; i < 11; i++) {
        ASSERT_TRUE(seg_at(2 + 2 * i, presses[i].want, (size_t)presses[i].n, presses[i].n));
        at_key(2 + 2 * i, presses[i].key);
        at_note(3 + 2 * i);
    }
    at_snap(23, 0);
    at_key(24, K_D);
    trade_sell(chain);
    FINISH();
    EXPECT_TRUE(returned_at(24));
#define SHORT(n) "HMM... I AM A BIT SHORT OF CASH. WILL YOU TAKE " n " GOLD FOR YOUR T0?"
    static const char *const want[11] = {SHORT("250"),
                                         SHORT("150"),
                                         SHORT("100"),
                                         "I'LL GIVE YOU 0 GOLD FOR YOUR T0.",
                                         SHORT("100"),
                                         "I'LL GIVE YOU 0 GOLD FOR YOUR T0.",
                                         SHORT("100"),
                                         "I'LL GIVE YOU 0 GOLD FOR YOUR T0.",
                                         "I DON'T WANT IT THAT BAD, I'LL GIVE YOU 0 GOLD.",
                                         SHORT("100"),
                                         SHORT("100")};
#undef SHORT
    EXPECT_TRUE(NOTES_ARE(want));
    EXPECT_TRUE(said("SL-5", snaps[0].pic, want[10]));
    EXPECT_TRUE(segs_done());
    EXPECT_TRUE(golds_are(0, 100000));
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 1, h, 1));
    EXPECT_EQ(N(0), N(log_n));
    END_CHECK();
}

// SL-6 (F-4; GD:PD-76): sold from holds of 4 at index 0, 2 and 3 and of 1: DEFAULT.CRG [T1, T2,
// T3] / [T0, T1, T3] / [T0, T1, T2] (no move at count - 1) / count 0 (2 bytes); OP.CRG the record.
UTEST(trade, SL_6_removal)
{
    CARGO h[4] = {trec(0), trec(1), trec(2), trec(3)};
    static const int index[3] = {0, 2, 3};
    for (int k = 0; k < 4; k++) {
        CASE("sl6");
        int n = k < 3 ? 4 : 1;
        int at = k < 3 ? index[k] : 0;
        ASSERT_TRUE(crg_put("DEFAULT.CRG", (uint16_t)n, h, n));
        Want w[3];
        opening(w, n, at, 20, -1, 50, 20);
        OPEN_SEG(w, 3);
        prepare();
        at_key(1, K_A);
        trade_sell(chain);
        FINISH();
        CARGO left[3];
        int m = 0;
        for (int i = 0; i < n; i++) {
            if (i != at) {
                left[m++] = h[i];
            }
        }
        EXPECT_TRUE(crg_is("DEFAULT.CRG", (uint16_t)m, left, m));
        CARGO sold[1] = {h[at]};
        EXPECT_TRUE(crg_is("OP.CRG", 1, sold, 1));
        EXPECT_TRUE(golds_are(99500, 100500));
        EXPECT_TRUE(segs_done());
        END_CHECK();
    }
}

// SL-7 (F-4): L 90, o 79. BIT MORE up (d100 40, d10 5): o 89 = L - 1. Then d100 39 (d10 2): o 86,
// "I DON'T WANT IT THAT BAD, I'LL GIVE YOU 860 GOLD."; or d100 40 (d10 0): o 94 capped to L 90, the
// offer 900; then at o = L "BE FAIR! ... HIGHER PRICE!", no draw. And o 30 down (0, 9) 20, (0, 8)
// 11, (39, 9) 1 floored to 10.
UTEST(trade, SL_7_bit_more)
{
    CARGO h[1] = {trec(0)};
    static const Want up5[2] = {{100, 40, 99}, {10, 5, 0}};
    static const Want down39[2] = {{100, 39, 0}, {10, 2, 0}};
    static const Want up40[2] = {{100, 40, 0}, {10, 0, 0}};
    for (int k = 0; k < 2; k++) {
        CASE("sl7");
        ASSERT_TRUE(crg_put("DEFAULT.CRG", 1, h, 1));
        Want w[3];
        opening(w, 1, 0, 20, 0, 50, 49);
        OPEN_SEG(w, 3);
        prepare();
        SEG_AT(1, up5, 2);
        at_key(1, K_B);
        at_note(2);
        if (k == 0) {
            SEG_AT(3, down39, 2);
        } else {
            SEG_AT(3, up40, 2);
        }
        at_key(3, K_B);
        at_note(4);
        if (k == 1) {
            at_key(5, K_B);
            at_snap(6, 0);
        }
        at_key(7, K_D);
        trade_sell(chain);
        FINISH();
        static const char *const want0[2] = {"I'LL GIVE YOU 890 GOLD FOR YOUR T0.",
                                             "I DON'T WANT IT THAT BAD, I'LL GIVE YOU 860 GOLD."};
        static const char *const want1[2] = {"I'LL GIVE YOU 890 GOLD FOR YOUR T0.",
                                             "I'LL GIVE YOU 900 GOLD FOR YOUR T0."};
        if (k == 0) {
            EXPECT_TRUE(NOTES_ARE(want0));
        } else {
            EXPECT_TRUE(NOTES_ARE(want1));
            EXPECT_TRUE(
                said("SL-7 fair", snaps[0].pic, "BE FAIR! THERE IS NO PROFIT IN A HIGHER PRICE!"));
        }
        EXPECT_TRUE(segs_done());
        END_CHECK();
    }
    CASE("sl7b");
    ASSERT_TRUE(crg_put("DEFAULT.CRG", 1, h, 1));
    Want w[3];
    opening(w, 1, 0, 20, -1, 50, 0);
    OPEN_SEG(w, 3);
    prepare();
    static const Want a[2] = {{100, 0, 0}, {10, 9, 0}};
    static const Want b[2] = {{100, 0, 0}, {10, 8, 0}};
    static const Want c[2] = {{100, 39, 0}, {10, 9, 0}};
    SEG_AT(1, a, 2);
    at_key(1, K_B);
    at_note(2);
    SEG_AT(3, b, 2);
    at_key(3, K_B);
    at_note(4);
    SEG_AT(5, c, 2);
    at_key(5, K_B);
    at_note(6);
    at_key(7, K_D);
    trade_sell(chain);
    FINISH();
    static const char *const want[3] = {"I DON'T WANT IT THAT BAD, I'LL GIVE YOU 200 GOLD.",
                                        "I DON'T WANT IT THAT BAD, I'LL GIVE YOU 110 GOLD.",
                                        "I DON'T WANT IT THAT BAD, I'LL GIVE YOU 100 GOLD."};
    EXPECT_TRUE(NOTES_ARE(want));
    EXPECT_TRUE(segs_done());
    END_CHECK();
}

// SL-8 (F-4): LOT MORE at L 109, o 50: d100 74 (d20 19): o 30, "I DON'T WANT ... 300 GOLD."; d100
// 75 (d35 34): o 69, the offer 690; again: 108, 1080; (75, 0): 113 capped to L 109, 1090.
UTEST(trade, SL_8_lot_more)
{
    CASE("sl8");
    CARGO h[1] = {trec(0)};
    ASSERT_TRUE(crg_put("DEFAULT.CRG", 1, h, 1));
    Want w[3];
    opening(w, 1, 0, 20, 19, 50, 20);
    OPEN_SEG(w, 3);
    prepare();
    static const Want a[2] = {{100, 74, 0}, {20, 19, 0}};
    static const Want b[2] = {{100, 75, 0}, {35, 34, 0}};
    static const Want c[2] = {{100, 75, 99}, {35, 0, 0}};
    SEG_AT(1, a, 2);
    at_key(1, K_C);
    at_note(2);
    SEG_AT(3, b, 2);
    at_key(3, K_C);
    at_note(4);
    SEG_AT(5, b, 2);
    at_key(5, K_C);
    at_note(6);
    SEG_AT(7, c, 2);
    at_key(7, K_C);
    at_note(8);
    at_key(9, K_D);
    trade_sell(chain);
    FINISH();
    static const char *const want[4] = {
        "I DON'T WANT IT THAT BAD, I'LL GIVE YOU 300 GOLD.", "I'LL GIVE YOU 690 GOLD FOR YOUR T0.",
        "I'LL GIVE YOU 1080 GOLD FOR YOUR T0.", "I'LL GIVE YOU 1090 GOLD FOR YOUR T0."};
    EXPECT_TRUE(NOTES_ARE(want));
    EXPECT_TRUE(segs_done());
    END_CHECK();
}

// The bad-faith rows' start: one record, L 90, o 79; LOT MORE up (75, d35 6): o 90 = L; three BIT
// MOREs at L (BE FAIR, no draw) from step 3.
static bool bad_faith_start(const char *leaf, int *utest_result)
{
    (void)utest_result;
    if (!trade_begin(leaf)) {
        return false;
    }
    CARGO h[1] = {trec(0)};
    if (!crg_put("DEFAULT.CRG", 1, h, 1)) {
        return false;
    }
    Want w[3];
    opening(w, 1, 0, 20, 0, 50, 49);
    if (!seg_start(w, 3, 3)) {
        return false;
    }
    prepare();
    static const Want up[2] = {{100, 75, 99}, {35, 6, 0}};
    if (!seg_at(1, up, 2, 2)) {
        return false;
    }
    at_key(1, K_C);
    at_key(3, K_B);
    at_key(4, K_B);
    at_snap(5, 0);
    at_key(6, K_B);
    at_snap(7, 1);
    return true;
}

static const char BAD_FAITH[] = "YOU ARE BARGINING IN BAD FAITH, GOODBYE!";

// SL-9 (F-4, F-6): after two BE FAIRs nothing more; after the third the words and the choices'
// box filled (texts and buttons gone); Q nothing; A ends (reported in the wait): no sale.
UTEST(trade, SL_9_bad_faith)
{
    ASSERT_TRUE(bad_faith_start("sl9", utest_result));
    at_key(8, K_Q);
    at_key(9, K_A);
    trade_sell(chain);
    FINISH();
    EXPECT_TRUE(returned_at(9));
    EXPECT_TRUE(
        haggle_in("SL-9 two", &snaps[0], T_SELL, "BE FAIR! THERE IS NO PROFIT IN A HIGHER PRICE!"));
    EXPECT_TRUE(choices_are("SL-9 three", &snaps[1], NULL, 0, 0));
    EXPECT_TRUE(said("SL-9 three", snaps[1].pic, BAD_FAITH));
    EXPECT_TRUE(segs_done());
    CARGO h[1] = {trec(0)};
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 1, h, 1));
    EXPECT_TRUE(crg_absent("OP.CRG"));
    EXPECT_TRUE(golds_are(100000, 100000));
    END_CHECK();
}

// SL-10 (F-6; GD:RL-1): in the wait ESC with A queued behind it (one event a tick): one more main
// pass, A sells (the golds, the files), the words again, the end. A right release with Q queued,
// then D: Q nothing in that main pass, the wait again, D ends: no sale.
UTEST(trade, SL_10_wait_esc)
{
    ASSERT_TRUE(bad_faith_start("sl10", utest_result));
    at_key(8, K_ESC);
    at_key(8, K_A);
    at_snap(9, 2);
    trade_sell(chain);
    FINISH();
    EXPECT_TRUE(returned_at(8));
    EXPECT_FALSE(snaps[2].taken);
    EXPECT_TRUE(said("SL-10 again", tgt->bits, BAD_FAITH));
    CARGO sold[1] = {trec(0)};
    EXPECT_TRUE(crg_is("OP.CRG", 1, sold, 1));
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 0, NULL, 0));
    EXPECT_TRUE(golds_are(100000 - 900, 100000 + 900));
    EXPECT_TRUE(segs_done());
    END_CHECK();

    ASSERT_TRUE(bad_faith_start("sl10b", utest_result));
    at_right(8);
    at_key(8, K_Q);
    at_snap(9, 2);
    at_key(10, K_D);
    trade_sell(chain);
    FINISH();
    EXPECT_TRUE(returned_at(10));
    EXPECT_TRUE(said("SL-10 wait", snaps[2].pic, BAD_FAITH));
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 1, sold, 1));
    EXPECT_TRUE(crg_absent("OP.CRG"));
    EXPECT_TRUE(golds_are(100000, 100000));
    EXPECT_TRUE(segs_done());
    END_CHECK();
}

// SL-11 (F-4): ESC; a right release; D; X: each ends at once; DEFAULT.CRG as loaded; 3 draws.
UTEST(trade, SL_11_ends)
{
    for (int k = 0; k < 4; k++) {
        CASE("sl11");
        CARGO h[2] = {trec(0), trec(1)};
        ASSERT_TRUE(crg_put("DEFAULT.CRG", 2, h, 2));
        Want w[3];
        opening(w, 2, 1, 20, -1, 50, -1);
        OPEN_SEG(w, 3);
        prepare();
        if (k == 1) {
            at_right(1);
        } else {
            at_key(1, k == 0 ? K_ESC : k == 2 ? K_D : K_X);
        }
        trade_sell(chain);
        FINISH();
        EXPECT_TRUE(returned_at(1));
        EXPECT_TRUE(crg_is("DEFAULT.CRG", 2, h, 2));
        EXPECT_TRUE(crg_absent("OP.CRG"));
        EXPECT_TRUE(segs_done());
        EXPECT_EQ(N(0), N(log_n));
        END_CHECK();
    }
}

// SL-12 (GD:PD-82's plain stop, TA:§4.8): OP.CRG of 32,766 / 32,767 lines, OK sells [T0]: OP.CRG
// 32,767 lines / byte for byte unchanged; both: the golds moved, DEFAULT.CRG count 0, no box.
UTEST(trade, SL_12_full_op)
{
    for (int k = 0; k < 2; k++) {
        CASE("sl12");
        CARGO h[1] = {trec(0)};
        ASSERT_TRUE(crg_put("DEFAULT.CRG", 1, h, 1));
        int n = HOLD_MOST - 1 + k;
        ASSERT_TRUE(big_put("OP.CRG", n));
        Want w[3];
        opening(w, 1, 0, 20, -1, 50, 20);
        OPEN_SEG(w, 3);
        prepare();
        at_key(1, K_A);
        trade_sell(chain);
        FINISH();
        EXPECT_TRUE(big_is("OP.CRG", HOLD_MOST, n, -1, h, 1 - k));
        EXPECT_TRUE(golds_are(99500, 100500));
        EXPECT_TRUE(crg_is("DEFAULT.CRG", 0, NULL, 0));
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_TRUE(segs_done());
        END_CHECK();
    }
}

// SL-13 (GD:PD-76): a hold of 800, index 750: "...FOR YOUR T750."; OK: OP.CRG [T750], DEFAULT.CRG
// the 799 others in order.
UTEST(trade, SL_13_wide_hold)
{
    CASE("sl13");
    ASSERT_TRUE(big_put("DEFAULT.CRG", 800));
    Want w[3];
    opening(w, 800, 750, 20, -1, 50, 20);
    OPEN_SEG(w, 3);
    prepare();
    at_snap(1, 0);
    at_key(2, K_A);
    trade_sell(chain);
    FINISH();
    EXPECT_TRUE(said("SL-13", snaps[0].pic, "I'LL GIVE YOU 500 GOLD FOR YOUR T750."));
    CARGO sold[1] = {trec(750)};
    EXPECT_TRUE(crg_is("OP.CRG", 1, sold, 1));
    EXPECT_TRUE(big_is("DEFAULT.CRG", 799, 800, 750, NULL, 0));
    EXPECT_TRUE(segs_done());
    END_CHECK();
}

// SL-14 (F-7 kept): the count word FFFFh alone: index 0, the block's zeroed record: "I'LL GIVE YOU
// 0 GOLD FOR YOUR ."; D: the word FFFFh again; OK: OP.CRG a zeroed record, DEFAULT.CRG the word
// FFFEh; the golds unchanged.
UTEST(trade, SL_14_negative_count)
{
    for (int k = 0; k < 2; k++) {
        CASE("sl14");
        ASSERT_TRUE(crg_put("DEFAULT.CRG", 0xFFFF, NULL, 0));
        Want w[3];
        opening(w, -1, 0, 20, -1, 50, -1);
        OPEN_SEG(w, 3);
        prepare();
        at_snap(1, 0);
        at_key(2, k == 0 ? K_D : K_A);
        trade_sell(chain);
        FINISH();
        EXPECT_TRUE(said("SL-14", snaps[0].pic, "I'LL GIVE YOU 0 GOLD FOR YOUR ."));
        if (k == 0) {
            EXPECT_TRUE(crg_is("DEFAULT.CRG", 0xFFFF, NULL, 0));
            EXPECT_TRUE(crg_absent("OP.CRG"));
        } else {
            CARGO zero[1];
            memset(zero, 0, sizeof zero);
            EXPECT_TRUE(crg_is("OP.CRG", 1, zero, 1));
            EXPECT_TRUE(crg_is("DEFAULT.CRG", 0xFFFE, NULL, 0));
        }
        EXPECT_TRUE(golds_are(100000, 100000));
        EXPECT_TRUE(segs_done());
        END_CHECK();
    }
}

// ============================================================================== BY: the purchase

// BY-1 (GD:PD-81): OP.CRG of 2 bytes; missing; emptied by cargo_transfer(100, "default.crg",
// "op.crg"): "box: We have no cargo to sell to you."; no draw; OP.CRG 2 bytes / absent.
UTEST(trade, BY_1_no_cargo)
{
    for (int k = 0; k < 3; k++) {
        CASE("by1");
        if (k == 0) {
            ASSERT_TRUE(crg_put("OP.CRG", 0, NULL, 0));
        } else if (k == 2) {
            CARGO o[1] = {trec(3)};
            ASSERT_TRUE(crg_put("OP.CRG", 1, o, 1));
            cargo_transfer(100, "default.crg", "op.crg");
            ASSERT_TRUE(crg_is("DEFAULT.CRG", 1, o, 1) && crg_is("OP.CRG", 0, NULL, 0));
            ASSERT_EQ(N(SEED), N(g_rand.seed));
        }
        prepare();
        at_key(1, K_ENTER);
        trade_buy(chain);
        FINISH();
        EXPECT_TRUE(returned_at(1));
        EXPECT_TRUE(log_one("box: We have no cargo to sell to you."));
        EXPECT_EQ(N(SEED), N(g_rand.seed));
        EXPECT_TRUE(k == 1 ? crg_absent("OP.CRG") : crg_is("OP.CRG", 0, NULL, 0));
        END_CHECK();
    }
}

// BY-2 (F-5): OP.CRG [T0, T1, T2], index 1, a 120, F 100, the captain's gold 1000; D: the four
// texts; "I WANT 1200 GOLD FOR MY T1." (never capped); OP.CRG byte for byte.
UTEST(trade, BY_2_opening)
{
    CASE("by2");
    CARGO o[3] = {trec(0), trec(1), trec(2)};
    ASSERT_TRUE(crg_put("OP.CRG", 3, o, 3));
    g_party.crew[0].gold = 1000;
    Want w[3];
    opening(w, 3, 1, 50, 20, 30, 10);
    OPEN_SEG(w, 3);
    prepare();
    at_snap(1, 0);
    at_key(2, K_D);
    trade_buy(chain);
    FINISH();
    EXPECT_TRUE(returned_at(2));
    EXPECT_TRUE(haggle_in("BY-2", &snaps[0], T_BUY, "I WANT 1200 GOLD FOR MY T1."));
    EXPECT_TRUE(crg_is("OP.CRG", 3, o, 3));
    EXPECT_TRUE(crg_absent("DEFAULT.CRG"));
    EXPECT_TRUE(golds_are(100000, 1000));
    EXPECT_TRUE(segs_done());
    EXPECT_EQ(N(0), N(log_n));
    END_CHECK();
}

// BY-3 (F-5; GD §13): OK at 1200 with the gold 1200 (ship capacity 0): bought: the gold 0, the
// enemy + 1200, DEFAULT.CRG [T1], OP.CRG [T0, T2], cargo_load 77. With 1199: "I SEE YOU ARE SHORT
// OF CASH! (MAX 1199)", nothing moved; with -5: "(MAX -5)"; D ends.
UTEST(trade, BY_3_ok)
{
    static const int32_t golds[3] = {1200, 1199, -5};
    CARGO o[3] = {trec(0), trec(1), trec(2)};
    for (int k = 0; k < 3; k++) {
        CASE("by3");
        ASSERT_TRUE(crg_put("OP.CRG", 3, o, 3));
        g_party.crew[0].gold = golds[k];
        g_world.game.ship.cargo_capacity = 0;
        Want w[3];
        opening(w, 3, 1, 50, 20, 30, -1);
        OPEN_SEG(w, 3);
        prepare();
        at_key(1, K_A);
        at_snap(2, 0);
        at_key(3, K_D);
        trade_buy(chain);
        FINISH();
        EXPECT_TRUE(segs_done());
        EXPECT_EQ(N(77), N(g_world.game.ship.cargo_load));
        if (k == 0) {
            EXPECT_TRUE(returned_at(1));
            EXPECT_TRUE(golds_are(101200, 0));
            CARGO bought[1] = {trec(1)};
            EXPECT_TRUE(crg_is("DEFAULT.CRG", 1, bought, 1));
            CARGO left[2] = {trec(0), trec(2)};
            EXPECT_TRUE(crg_is("OP.CRG", 2, left, 2));
        } else {
            char want[64];
            snprintf(want, sizeof want, "I SEE YOU ARE SHORT OF CASH! (MAX %ld)", (long)golds[k]);
            EXPECT_TRUE(said("BY-3", snaps[0].pic, want));
            EXPECT_STREQ(want, g_sprintf_buf);
            EXPECT_TRUE(golds_are(100000, golds[k]));
            EXPECT_TRUE(crg_is("OP.CRG", 3, o, 3));
            EXPECT_TRUE(crg_absent("DEFAULT.CRG"));
        }
        EXPECT_EQ(N(0), N(log_n));
        END_CHECK();
    }
}

// BY-4 (F-5): BIT LESS at a 101 = F + 1 (F 100): d100 39 (d10 3): a 105, "ITS WORTH MORE, I WANT
// 1050 GOLD."; d100 40 (d10 0): a 96 floored to F, "I WANT 1000 GOLD FOR MY T0.", then at a = F
// "BE FAIR! ... LOWER PRICE!", no draw.
UTEST(trade, BY_4_bit_less)
{
    CARGO o[1] = {trec(0)};
    for (int k = 0; k < 2; k++) {
        CASE("by4");
        ASSERT_TRUE(crg_put("OP.CRG", 1, o, 1));
        Want w[3];
        opening(w, 1, 0, 50, 1, 30, 10);
        OPEN_SEG(w, 3);
        prepare();
        static const Want up[2] = {{100, 39, 0}, {10, 3, 0}};
        static const Want down[2] = {{100, 40, 0}, {10, 0, 0}};
        if (k == 0) {
            SEG_AT(1, up, 2);
        } else {
            SEG_AT(1, down, 2);
        }
        at_key(1, K_B);
        at_note(2);
        if (k == 1) {
            at_key(3, K_B);
            at_snap(4, 0);
        }
        at_key(5, K_D);
        trade_buy(chain);
        FINISH();
        if (k == 0) {
            static const char *const want[1] = {"ITS WORTH MORE, I WANT 1050 GOLD."};
            EXPECT_TRUE(NOTES_ARE(want));
        } else {
            static const char *const want[1] = {"I WANT 1000 GOLD FOR MY T0."};
            EXPECT_TRUE(NOTES_ARE(want));
            EXPECT_TRUE(
                said("BY-4 fair", snaps[0].pic, "BE FAIR! THERE IS NO PROFIT IN A LOWER PRICE!"));
        }
        EXPECT_TRUE(segs_done());
        EXPECT_TRUE(crg_is("OP.CRG", 1, o, 1));
        END_CHECK();
    }
}

// BY-5 (F-5): LOT LESS at a 120, F 100: d100 74 (d20 4): a 125, "ITS WORTH MORE, I WANT 1250
// GOLD."; d100 75 (d30 29): a 95 floored to F, "I WANT 1000 GOLD FOR MY T0.".
UTEST(trade, BY_5_lot_less)
{
    CASE("by5");
    CARGO o[1] = {trec(0)};
    ASSERT_TRUE(crg_put("OP.CRG", 1, o, 1));
    Want w[3];
    opening(w, 1, 0, 50, 20, 30, 10);
    OPEN_SEG(w, 3);
    prepare();
    static const Want a[2] = {{100, 74, 0}, {20, 4, 0}};
    static const Want b[2] = {{100, 75, 0}, {30, 29, 0}};
    SEG_AT(1, a, 2);
    at_key(1, K_C);
    at_note(2);
    SEG_AT(3, b, 2);
    at_key(3, K_C);
    at_note(4);
    at_key(5, K_D);
    trade_buy(chain);
    FINISH();
    static const char *const want[2] = {"ITS WORTH MORE, I WANT 1250 GOLD.",
                                        "I WANT 1000 GOLD FOR MY T0."};
    EXPECT_TRUE(NOTES_ARE(want));
    EXPECT_TRUE(segs_done());
    END_CHECK();
}

// BY-6 (F-6; GD:RL-1): a 100 at F 110: three BE FAIRs, the words; ESC in the wait with A queued
// behind it (the gold covers): one main pass buys; the words again; the end.
UTEST(trade, BY_6_wait_esc)
{
    CASE("by6");
    CARGO o[1] = {trec(0)};
    ASSERT_TRUE(crg_put("OP.CRG", 1, o, 1));
    Want w[3];
    opening(w, 1, 0, 50, 0, 30, 0);
    OPEN_SEG(w, 3);
    prepare();
    at_key(1, K_B);
    at_key(2, K_B);
    at_key(3, K_B);
    at_snap(4, 0);
    at_key(5, K_ESC);
    at_key(5, K_A);
    trade_buy(chain);
    FINISH();
    EXPECT_TRUE(returned_at(5));
    EXPECT_TRUE(said("BY-6 words", snaps[0].pic, BAD_FAITH));
    EXPECT_TRUE(said("BY-6 again", tgt->bits, BAD_FAITH));
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 1, o, 1));
    EXPECT_TRUE(crg_is("OP.CRG", 0, NULL, 0));
    EXPECT_TRUE(golds_are(101000, 99000));
    EXPECT_TRUE(segs_done());
    END_CHECK();
}

// BY-7 (GD:PD-82, AD-6, GD:AC-32): OP.CRG [T0] at a 100 (1000); DEFAULT.CRG of 32,766 lines:
// bought, 32,767 lines, no box; of 32,767: "box: OUT OF CARGO SPACE." (Enter at 2), the golds
// unchanged, both files byte for byte, returned at step 2 (Q at 3 unread); of 32,767 with the gold
// 999: "I SEE YOU ARE SHORT OF CASH! (MAX 999)", no box, then D.
UTEST(trade, BY_7_refusal)
{
    CARGO o[1] = {trec(0)};
    for (int k = 0; k < 3; k++) {
        CASE("by7");
        ASSERT_TRUE(crg_put("OP.CRG", 1, o, 1));
        int n = k == 0 ? HOLD_MOST - 1 : HOLD_MOST;
        ASSERT_TRUE(big_put("DEFAULT.CRG", n));
        if (k == 2) {
            g_party.crew[0].gold = 999;
        }
        Want w[3];
        opening(w, 1, 0, 50, 0, 30, -1);
        OPEN_SEG(w, 3);
        prepare();
        at_key(1, K_A);
        if (k == 1) {
            at_key(2, K_ENTER);
            at_key(3, K_Q);
        } else if (k == 2) {
            at_snap(2, 0);
            at_key(3, K_D);
        }
        trade_buy(chain);
        FINISH();
        EXPECT_TRUE(segs_done());
        if (k == 0) {
            EXPECT_TRUE(returned_at(1));
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_TRUE(big_is("DEFAULT.CRG", HOLD_MOST, n, -1, o, 1));
            EXPECT_TRUE(crg_is("OP.CRG", 0, NULL, 0));
            EXPECT_TRUE(golds_are(101000, 99000));
        } else if (k == 1) {
            EXPECT_TRUE(returned_at(2));
            EXPECT_TRUE(log_one("box: OUT OF CARGO SPACE."));
            EXPECT_TRUE(big_is("DEFAULT.CRG", HOLD_MOST, n, -1, NULL, 0));
            EXPECT_TRUE(crg_is("OP.CRG", 1, o, 1));
            EXPECT_TRUE(golds_are(100000, 100000));
        } else {
            EXPECT_TRUE(returned_at(3));
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_TRUE(said("BY-7 short", snaps[0].pic, "I SEE YOU ARE SHORT OF CASH! (MAX 999)"));
            EXPECT_TRUE(big_is("DEFAULT.CRG", HOLD_MOST, n, -1, NULL, 0));
            EXPECT_TRUE(crg_is("OP.CRG", 1, o, 1));
            EXPECT_TRUE(golds_are(100000, 999));
        }
        END_CHECK();
    }
}

// BY-8 (GD:PD-76): OP.CRG of 800, index 750: OK: DEFAULT.CRG [T750]; OP.CRG the 799 others.
UTEST(trade, BY_8_wide_op)
{
    CASE("by8");
    ASSERT_TRUE(big_put("OP.CRG", 800));
    Want w[3];
    opening(w, 800, 750, 50, 0, 30, -1);
    OPEN_SEG(w, 3);
    prepare();
    at_key(1, K_A);
    trade_buy(chain);
    FINISH();
    CARGO bought[1] = {trec(750)};
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 1, bought, 1));
    EXPECT_TRUE(big_is("OP.CRG", 799, 800, 750, NULL, 0));
    EXPECT_TRUE(golds_are(101000, 99000));
    EXPECT_TRUE(segs_done());
    END_CHECK();
}

// BY-9 (F-5): ESC; a right release; D; X: each ends at once; OP.CRG as loaded.
UTEST(trade, BY_9_ends)
{
    CARGO o[2] = {trec(0), trec(1)};
    for (int k = 0; k < 4; k++) {
        CASE("by9");
        ASSERT_TRUE(crg_put("OP.CRG", 2, o, 2));
        Want w[3];
        opening(w, 2, 0, 50, -1, 30, -1);
        OPEN_SEG(w, 3);
        prepare();
        if (k == 1) {
            at_right(1);
        } else {
            at_key(1, k == 0 ? K_ESC : k == 2 ? K_D : K_X);
        }
        trade_buy(chain);
        FINISH();
        EXPECT_TRUE(returned_at(1));
        EXPECT_TRUE(crg_is("OP.CRG", 2, o, 2));
        EXPECT_TRUE(crg_absent("DEFAULT.CRG"));
        EXPECT_TRUE(segs_done());
        END_CHECK();
    }
}

// ============================================================================== TR: the round

// TR-1 (F-2-F-5): the screen with OP.CRG [T5], DEFAULT.CRG [T0]: A (BUY), A (OK: bought at 1000;
// the boxes defaced before it), the menu again at 3; B (SELL), A (OK: T0 sold at 500; defaced
// before it), the menu again at 7; X: 6 draws; the files and the golds after both.
UTEST(trade, TR_1_round)
{
    CASE("tr1");
    CARGO o[1] = {trec(5)};
    CARGO h[1] = {trec(0)};
    ASSERT_TRUE(crg_put("OP.CRG", 1, o, 1) && crg_put("DEFAULT.CRG", 1, h, 1));
    static const Want buy[3] = {{1, 0, 0}, {50, 0, 0}, {30, 0, 29}};
    static const Want sell[3] = {{2, 0, 0}, {20, 0, 19}, {50, 20, 0}};
    Want none[1] = {{1, 0, 0}};
    OPEN_SEG(none, 0);
    prepare();
    SEG_AT(1, buy, 3);
    at_key(1, K_A);
    at_call(2, deface);
    at_key(2, K_A);
    at_snap(3, 0);
    SEG_AT(5, sell, 3);
    at_key(5, K_B);
    at_call(6, deface);
    at_key(6, K_A);
    at_snap(7, 1);
    at_key(9, K_X);
    trade_screen(chain);
    FINISH();
    EXPECT_TRUE(returned_at(9));
    EXPECT_TRUE(menu_in("TR-1 bought", &snaps[0]));
    EXPECT_TRUE(menu_in("TR-1 sold", &snaps[1]));
    EXPECT_TRUE(segs_done());
    CARGO def[1] = {trec(5)};
    CARGO op[1] = {trec(0)};
    EXPECT_TRUE(crg_is("DEFAULT.CRG", 1, def, 1));
    EXPECT_TRUE(crg_is("OP.CRG", 1, op, 1));
    EXPECT_TRUE(golds_are(100500, 99500));
    EXPECT_EQ(N(0), N(log_n));
    END_CHECK();
}

// TR-2 (GD:PD-82, AD-6, GD:AC-32): the screen, DEFAULT.CRG of 32,767: A, OK, Enter: the box, the
// menu back at 4, nothing paid, OP.CRG unchanged; X.
UTEST(trade, TR_2_refused)
{
    CASE("tr2");
    CARGO o[1] = {trec(5)};
    ASSERT_TRUE(crg_put("OP.CRG", 1, o, 1) && big_put("DEFAULT.CRG", HOLD_MOST));
    static const Want buy[3] = {{1, 0, 0}, {50, 0, 0}, {30, 0, 29}};
    OPEN_SEG(buy, 3);
    prepare();
    at_key(1, K_A);
    at_key(2, K_A);
    at_key(3, K_ENTER);
    at_snap(4, 0);
    at_key(5, K_X);
    trade_screen(chain);
    FINISH();
    EXPECT_TRUE(returned_at(5));
    EXPECT_TRUE(log_one("box: OUT OF CARGO SPACE."));
    EXPECT_TRUE(menu_in("TR-2", &snaps[0]));
    EXPECT_TRUE(crg_is("OP.CRG", 1, o, 1));
    EXPECT_TRUE(big_is("DEFAULT.CRG", HOLD_MOST, HOLD_MOST, -1, NULL, 0));
    EXPECT_TRUE(golds_are(100000, 100000));
    EXPECT_TRUE(segs_done());
    END_CHECK();
}

#endif // SPACE_TRADE_EXITS

// ============================================================================== exit paths

#ifdef SPACE_TRADE_EXITS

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

static void exit_begin_ids(const char *leaf, const int16_t *ids, int n)
{
    if (!trade_begin_ids(leaf, ids, n)) {
        exit(98);
    }
    shutdown_init();
}

static void exit_begin(const char *leaf)
{
    if (!trade_begin(leaf)) {
        exit(98);
    }
    shutdown_init();
}

// X-1 (F-7 (c)): at advance 1 a word of 110 characters: the write at index 110.
UTEST(trade_exit, X_1_say_110)
{
    (void)utest_result;
    exit_begin("x1");
    fonts_set(1);
    static char word[111];
    memset(word, 'M', 110);
    word[110] = '\0';
    mark("X-1");
    trade_say(word);
    fatal_returned();
}

// X-2, X-3 (F-7 (c)): the screen's chains of 2 and 1 buttons.
UTEST(trade_exit, X_2_screen_chain_2)
{
    (void)utest_result;
    static const int16_t ids[2] = {0x14, 0x15};
    exit_begin_ids("x2", ids, 2);
    mark("X-2");
    trade_screen(chain);
    fatal_returned();
}

UTEST(trade_exit, X_3_screen_chain_1)
{
    (void)utest_result;
    static const int16_t ids[1] = {0x14};
    exit_begin_ids("x3", ids, 1);
    mark("X-3");
    trade_screen(chain);
    fatal_returned();
}

// A haggle's file of one record, or of the given word alone.
static void one_record(const char *file, CARGO c)
{
    if (!crg_put(file, 1, &c, 1)) {
        exit(98);
    }
}

static void word_alone(const char *file, uint16_t word)
{
    if (!crg_put(file, word, NULL, 0)) {
        exit(98);
    }
}

// g_rand at the first state whose first draw scales to want.
static void first_draw(int span, int value)
{
    Want w[1] = {{span, value, 0}};
    g_rand.seed = seed_for(w, 1);
    if (g_rand.seed == 0) {
        exit(98);
    }
}

// X-4-X-8 (F-7 (c)): the sale with a chain of 3; market 6; a name without a NUL in its 31 bytes;
// the count word FFFEh with r of 16384 or more (index -1); the count word 8000h at r 0 with OK at
// step 1 (before the move).
UTEST(trade_exit, X_4_sell_chain_3)
{
    (void)utest_result;
    static const int16_t ids[3] = {0x14, 0x15, 0x16};
    exit_begin_ids("x4", ids, 3);
    one_record("DEFAULT.CRG", trec(0));
    mark("X-4");
    trade_sell(chain);
    fatal_returned();
}

UTEST(trade_exit, X_5_sell_market_6)
{
    (void)utest_result;
    exit_begin("x5");
    one_record("DEFAULT.CRG", trec(0));
    g_world.enemy_crew.enemy_market = 6;
    mark("X-5");
    trade_sell(chain);
    fatal_returned();
}

UTEST(trade_exit, X_6_sell_name_no_nul)
{
    (void)utest_result;
    exit_begin("x6");
    CARGO c = trec(0);
    memset(c.name, 'N', sizeof c.name);
    one_record("DEFAULT.CRG", c);
    mark("X-6");
    trade_sell(chain);
    fatal_returned();
}

UTEST(trade_exit, X_7_sell_index_minus_1)
{
    (void)utest_result;
    exit_begin("x7");
    word_alone("DEFAULT.CRG", 0xFFFE);
    first_draw(-2, -1);
    mark("X-7");
    trade_sell(chain);
    fatal_returned();
}

UTEST(trade_exit, X_8_sell_count_8000)
{
    (void)utest_result;
    exit_begin("x8");
    word_alone("DEFAULT.CRG", 0x8000);
    first_draw(0x8000, 0);
    at_key(1, K_A);
    mark("X-8");
    trade_sell(chain);
    fatal_returned();
}

// X-9-X-13 (F-7 (c)): the purchase's same five on OP.CRG.
UTEST(trade_exit, X_9_buy_chain_3)
{
    (void)utest_result;
    static const int16_t ids[3] = {0x14, 0x15, 0x16};
    exit_begin_ids("x9", ids, 3);
    one_record("OP.CRG", trec(0));
    mark("X-9");
    trade_buy(chain);
    fatal_returned();
}

UTEST(trade_exit, X_10_buy_market_6)
{
    (void)utest_result;
    exit_begin("x10");
    one_record("OP.CRG", trec(0));
    g_world.enemy_crew.enemy_market = 6;
    mark("X-10");
    trade_buy(chain);
    fatal_returned();
}

UTEST(trade_exit, X_11_buy_name_no_nul)
{
    (void)utest_result;
    exit_begin("x11");
    CARGO c = trec(0);
    memset(c.name, 'N', sizeof c.name);
    one_record("OP.CRG", c);
    mark("X-11");
    trade_buy(chain);
    fatal_returned();
}

UTEST(trade_exit, X_12_buy_index_minus_1)
{
    (void)utest_result;
    exit_begin("x12");
    word_alone("OP.CRG", 0xFFFE);
    first_draw(-2, -1);
    mark("X-12");
    trade_buy(chain);
    fatal_returned();
}

UTEST(trade_exit, X_13_buy_count_8000)
{
    (void)utest_result;
    exit_begin("x13");
    word_alone("OP.CRG", 0x8000);
    first_draw(0x8000, 0);
    at_key(1, K_A);
    mark("X-13");
    trade_buy(chain);
    fatal_returned();
}

#endif // SPACE_TRADE_EXITS

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_trade: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
