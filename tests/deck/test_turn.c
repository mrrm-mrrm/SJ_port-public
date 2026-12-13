// [DR-1.0.1 #309] [DR-1.0.1 #313] [DR-1.0.1 #320] deck.turn (TA-1.0.1.10 §4.1, §4.6, §4.11, §8,
// AD-4, AD-12, AD-13; GD-1.0.1 RL-1, RL-5, RL-6, RL-8, PD-32, AC-31; coding plan CP_309 §4):
// game/deck's turn and loop, init_order_cmp, init_order_sort, combat_initiative_roll,
// combat_cell_effects, char_disabling_condition, combat_confused_move, combat_turn_next,
// combat_guards_react and combat_loop (SJ_decomp src/otc/CODE_04E2.c; docs/game/otc-fight.md "The
// loop and the phases (P5.62)", "A turn, part 2", "Quirks (part 2)").
//
// Every case starts from the program images ([maintenance #389] no hook), in a scratch folder of
// the test's own: BOARD.CRW (40 records, record 0 "HERO", the others "M<k>", the player's) and
// OPCREW.CRW (its count word 40, then 40 records "E<k>", the computer's) in the hand-off store,
// opened 'c' as combat_init opens them; OPOH.MSH in the installation; in virtual time on the fixed
// clock with combat_tick_handler and a time observer, which puts ring records or calls a case's
// function at set times; on a 320 x 200 buffer with no erase buffer, a 13 x 13 level of visible
// floor (level 1, deck 1, view cell 28, margin 2), the identity font of test_panel.c, a tile, the
// walker's and the figures' icon library, BWOOD, the main buttons (14h, 1Ah, 1Bh, 1Eh, 1Fh, 20h,
// group 100), the walk's ('W', group 67h) and a target chain ('T', group 66h). The figures and the
// order are blocks from mem_alloc of figures_max entries (20 with no crew counts). Figure 0 is ours
// at (5, 5), its member record 0, HERO. The expected values come from the test's own models: the
// coding plan's arithmetic (CP_309 C-2), Borland's generator (s * 015A4E35h + 1, the draw (s >> 16)
// & 7FFFh), the confused move's table under GD-1.0.1 PD-32, and C1's brand_qsort, whose order
// util.brand checks against Borland's qsort (qsort_q1); nothing expected is computed by
// src/game/deck. The rule functions run on a local OtcState and stream, g_otc's bytes and g_rand
// compared before and after.
//
// Built a second time with DECK_TURN_EXITS as test_deck_turn_exits, whose turn_exit cases end the
// process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each writes
// "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture). main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #310] T-4.3 ported the round's end and the panels' buttons (coding plan CP_310 §4):
// DT-17-DT-21, DT-26-DT-28 and DT-30 see the real combat_round_end by its line "--- NEW ROUND ---"
// or by a probe (a poisoned record whose stub char_condition_duration is called once per round's
// end), keep an able figure of ours, and the main panel's 'X' reaches the stub combat_attack.
//
// [DR-1.0.1 #313] T-5.2 ported the items, conditions and cell effects (coding plan CP_313 §4): the
// scene gains an empty item block every crew record of both sides shares (crew_count and
// enemy_count 3, so figures_max stays 20), and a cloud table of 100 entries, count 0;
// combat_effect_at and combat_weapon_get are no longer logged, a computer's combatant shows "HAND".
// The round's end is seen by the time observer's first call after round changes (the "--- NEW
// ROUND ---" line's wait), the turn's start by its first ai_turn; DT-25 and DT-26 count
// char_save_number with a 39h cloud on the cells. DG-1-DG-7 run the poison gas (CP_309 Appendix A):
// the stub char_save_number gives 0, so a member of level 4 or more needs 4.
//
// [DR-1.0.1 #314] T-5.3 ported ATTACK and the saves (coding plan CP_314 §4): the scene gains the
// target panel's chain (TARGET.BTN's 14h-1Eh as deck.target builds them, g_otc.target_buttons);
// DT-23, DT-27 and DT-28c see ATTACK by the target panel's wait, the colours and main_overs at the
// observer there, then ESC. The real char_save_number is the test's model (CP_314 C-2's table:
// group 0, category 4, 17 - floor(L x A5Bh / 4096)): DT-25, DT-26 and DG-1-DG-7 give each saving
// record (the active, the gas's members) save_bonus[4] at that base, so its number is the old
// stub's 0 and the rows stand; DT-25/26 count the clouds' draws, and DG-8 drops the bonus.
//
// [DR-1.0.1 #320] T-7.2 ported the computer's choice, action and turn (coding plan CP_320 D-13,
// §4): no stub is left to mark a turn, so the real ai_turn runs and the actions at its stub's call
// are gone. The computers of DT-14, DT-17-DT-20, DT-22 and DT-28 stand on 39h clouds, so each turn
// is the cloud's: "THE <name> IS INCAPACITATED." (0Fh), no draw, then states 1, 2 and 6 to phase 5;
// its start is seen by the time observer in that line's wait (turn_watch), where the old marks and
// actions now run, and the counts of ai_turn calls are the turns seen. DT-13 runs the real state 0
// for the confused or afraid player. DT-18's pause and DT-33's follow an asleep player's turn, the
// computer's no longer passing through phase 3; DT-33 pins the clock in pass_tick's after_fn at the
// store's pass and the listed passes in phase 4 (GD-1.0.1 PD-15, TA-1.0.1.10 AD-22). DT-31 and
// DT-32 run a computer's whole turn with a natural attack on a dead target.
//
// [maintenance #389] deck_unported and its test hook are gone with the last stub (TA-1.0.1.10
// §4.12; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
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
#include "game/deck/deck.h"
#include "game/shared/shared.h"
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

// The screen, the level, a tile, the time unit, the crew files, figures_max with no crew counts,
// the icon library, the view's place of cell (x, y).
enum {
    SW = 320,
    SH = 200,
    LW = 13,
    TILE = 0x249,
    TILES = 4,
    PIX = 24,
    MS = 1000000,
    REC = CHARACTER_SIZE,
    CREW_N = 40,
    FMAX = 20,
    ICON_SLOTS = 6,
    ICON_ENTRY = 4 + 4 * TILE,
    WALKER_ICON = 5,
    VIEW_X = 2,
    VIEW_Y = 2
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static char root[PATH_LEN];
static char game[PATH_LEN];
static char save_dir[PATH_LEN];
static char current[PATH_LEN];

// ---------------------------------------------------------------------- the time observer

typedef enum { A_REC, A_CALL } ActionKind;

typedef struct Action {
    uint64_t at;
    void (*fn)(void);
    ActionKind kind;
    int16_t type, code, x, y;
    bool done;
} Action;

static Action acts[16];
static int acts_n;

// A ring record as the writers make it, g_mouse set for a mouse type (test_dialogs.c's).
static void ring_put(int16_t type, int16_t code, int16_t x, int16_t y)
{
    INPUT_EVENT *ev = &g_input_queue[g_input_head];
    memset(ev, 0, sizeof *ev);
    ev->type = type;
    ev->code = code;
    ev->x = x;
    ev->y = y;
    if (type >= 2 && type <= 5) {
        g_mouse_x = x;
        g_mouse_y = y;
    }
    if (g_input_count < 49) {
        g_input_count++;
    }
    g_input_head = (int16_t)((g_input_head + 1) % 50);
}

// [DR-1.0.1 #313] The round's end's watch (CP_313 §4): round_fn at the observer's first call after
// round changes, each time it changes (the "--- NEW ROUND ---" line's wait), counted in round_seen.
// each_fn runs at every observer call.
static void (*round_fn)(void);
static void (*each_fn)(void);
static int16_t round_from;

#ifndef DECK_TURN_EXITS
static int round_seen;

static void round_watch(void (*fn)(void))
{
    round_fn = fn;
    round_from = g_otc.round;
    round_seen = 0;
}
#endif

// [DR-1.0.1 #320] A computer's turn's watch (CP_320 D-13): no stub is left to mark a turn, so the
// real ai_turn runs. A computer on a 39h cloud starts its turn draw-free: state 0 sets tactic 1 and
// says "THE <name> IS INCAPACITATED." (0Fh), then states 1, 2 and 6 end it in phase 5. The observer
// sees the turn's start during that line's wait (ai_state 0, tactic 1, a computer active), counts
// it in turns_seen and runs turn_fn; it then sets tactic 9, which no later state of that turn
// reads, so each turn is seen once.
static void (*turn_fn)(void);
#ifndef DECK_TURN_EXITS
static int turns_seen;
#endif

static void turn_watch(void)
{
    if (g_otc.ai_state != 0 || g_otc.ai_tactic != 1 || g_otc.phase != 1 || g_otc.active == NULL ||
        g_otc.active->ai == 0) {
        return;
    }
    g_otc.ai_tactic = 9;
#ifndef DECK_TURN_EXITS
    turns_seen++;
#endif
    if (turn_fn != NULL) {
        turn_fn();
    }
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (round_fn != NULL && g_otc.round != round_from) {
        round_from = g_otc.round;
#ifndef DECK_TURN_EXITS
        round_seen++;
#endif
        round_fn();
    }
    turn_watch(); // [DR-1.0.1 #320]
    if (each_fn != NULL) {
        each_fn();
    }
    for (int i = 0; i < acts_n; i++) {
        Action *a = &acts[i];
        if (a->done || a->at > now) {
            continue;
        }
        a->done = true;
        if (a->kind == A_REC) {
            ring_put(a->type, a->code, a->x, a->y);
        } else {
            a->fn();
        }
    }
}

static Action *act_new(int ms, ActionKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Action *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = (uint64_t)ms * MS;
    a->kind = kind;
    return a;
}

// A key (type 6, its code) at ms milliseconds of virtual time.
static void key_at(int ms, int16_t code)
{
    Action *a = act_new(ms, A_REC);
    a->type = 6;
    a->code = code;
}

// fn at ms milliseconds of virtual time.
static void call_at(int ms, void (*fn)(void)) { act_new(ms, A_CALL)->fn = fn; }

static void quit_now(void) { g_otc.quit = 1; }

// The loop's passes: combat_tick_handler runs once per game_poll that ends the loop's wait, so the
// test's handler counts the passes. [DR-1.0.1 #313] A wait inside a pass (a line's) calls it too;
// the ticks are no longer kept here. after_fn runs after combat_tick_handler (whose waits may move
// the clock), with the ticks the pass then compares.
#ifndef DECK_TURN_EXITS
static int passes;
static void (*after_fn)(void);

static void pass_tick(void)
{
    passes++;
    combat_tick_handler();
    if (after_fn != NULL) {
        after_fn();
    }
}
#endif

// ------------------------------------------------------------------------------ the fixture

static DRAWBUF *tgt;
static FONT *font;
static OML_LEVEL lvl;
static OML_CELL cells[LW * LW];
static uint8_t tiles[TILES * TILE];
static uint8_t bwood[9 + 16];
static uint8_t mask_shape[TILE];
static uint8_t icons[ICON_SLOTS * 4 + ICON_SLOTS * ICON_ENTRY];
static uint8_t opoh[9 + 60];
static FIGURE *figs;
static COMBAT_ORDER *order;
#ifndef DECK_TURN_EXITS
static GADGET *target_chain;
#endif
static CHARACTER hero;

// [DR-1.0.1 #313] The scene's items and clouds (CP_313 §4): one empty block of 16 entries every
// crew record of both sides shares, a cloud table of EFFECTS_N entries, and SPELLANM entry 10's
// block of 4 frames of 4 x 4 (a cloud's image) for the map's redraw.
enum { LISTS_N = 8, EFFECTS_N = 100, CLOUD_FRAME = 2 + 9 + 16 };
static COMBAT_ITEM scene_block[16];
static COMBAT_ITEM *scene_lists[LISTS_N];
static COMBAT_EFFECT scene_effects[EFFECTS_N];
static uint8_t scene_anim10[4 * CLOUD_FRAME];

// [DR-1.0.1 #313] A cloud of kind at (x, y) on level, the table's next entry, 9 rounds.
static void cloud_put(int16_t x, int16_t y, int8_t level, uint8_t kind)
{
    COMBAT_EFFECT *e = &scene_effects[g_otc.effect_count];
    e->x = x;
    e->y = y;
    e->level = level;
    e->kind = kind;
    e->rounds = 9;
    g_otc.effect_count++;
}

// The identity font: rows the code, the lower half shifted left by 4; height 6, advance 6, the
// space's 2 (test_panel.c's).
static FONT *font_make(void)
{
    enum { HEIGHT = 6 };
    uint8_t *b = calloc(98 + (size_t)96 * HEIGHT, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = HEIGHT;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = i == 0 ? 1 : 5;
        for (int r = 0; r < HEIGHT; r++) {
            b[98 + (size_t)i * HEIGHT + (size_t)r] =
                (uint8_t)(r < HEIGHT / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

// A type-0 MSH of w x h at p, pixel i base + i % 61.
static void msh_put(uint8_t *p, int w, int h, uint8_t base)
{
    memset(p, 0, 9);
    put_le16(p + 4, (uint16_t)w);
    put_le16(p + 6, (uint16_t)h);
    for (int i = 0; i < w * h; i++) {
        p[9 + i] = (uint8_t)(base + i % 61);
    }
}

// The icon library (LIB.md): slot k's u32 offset, its 4 bytes, then frames 0-3 of 24 x 24, type
// 0, base 40 * k + 10 * f + 1, so every pixel is nonzero and slot k's first pixel is that base.
static void icons_make(void)
{
    for (int k = 0; k < ICON_SLOTS; k++) {
        uint32_t off = ICON_SLOTS * 4 + (uint32_t)k * ICON_ENTRY;
        icons[k * 4] = (uint8_t)off;
        icons[k * 4 + 1] = (uint8_t)(off >> 8);
        icons[k * 4 + 2] = 0;
        icons[k * 4 + 3] = 0;
        memset(icons + off, 0, 4);
        for (int f = 0; f < 4; f++) {
            msh_put(icons + off + 4 + (size_t)f * TILE, PIX, PIX, (uint8_t)(40 * k + 10 * f + 1));
        }
    }
}

// [maintenance #389]
// Every module the functions touch at its program image; leaf's scratch folder
// with an empty installation, the save folder and the current game, the places set.
static bool start(const char *leaf)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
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
    util_reset();
    deck_reset();
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(game, sizeof game, "%s/game", root);
    snprintf(save_dir, sizeof save_dir, "%s/save", root);
    snprintf(current, sizeof current, "%s/current", root);
    if (!host_remove_tree(root) || !host_make_dirs(game) || !host_make_dirs(save_dir) ||
        !host_make_dirs(current)) {
        return false;
    }
    FilesPlaces places = {save_dir, current};
    files_set_places(&places);
    return content_set_installation(game);
}

// Crew record k of a file ('M' BOARD.CRW, 'E' OPCREW.CRW): name HERO for 'M' 0, else "<p><k>";
// hp 10, hp_max 60, move 5, level 1, class 4, race 0; ai 1 for 'E'; no condition.
static void record_make(char p, int k, CHARACTER *c)
{
    memset(c, 0, sizeof *c);
    if (p == 'M' && k == 0) {
        snprintf(c->name, sizeof c->name, "HERO");
    } else {
        snprintf(c->name, sizeof c->name, "%c%d", p, k);
    }
    c->hp = 10;
    c->hp_max = 60;
    c->move = 5;
    c->level = 1;
    c->class_bits = 4;
    c->ai = (uint8_t)(p == 'E' ? 1 : 0);
}

// A crew file in the hand-off store: an optional count word, then CREW_N records.
static bool crew_file_make(const char *name, char p, bool count)
{
    FILEOBJ *f = file_open(name, "w");
    if (f == NULL) {
        return false;
    }
    bool ok = true;
    if (count) {
        const uint8_t word[2] = {CREW_N & 0xFF, CREW_N >> 8};
        ok = file_write(f, word, 2) == 2;
    }
    uint8_t rec[REC];
    for (int k = 0; ok && k < CREW_N; k++) {
        CHARACTER c;
        record_make(p, k, &c);
        world_character_write(&c, rec);
        ok = file_write(f, rec, REC) == REC;
    }
    file_close(f);
    return ok;
}

// Record k of side's crew file rewritten in place.
static bool rec_put(int side, int k, const CHARACTER *c)
{
    uint8_t rec[REC];
    world_character_write(c, rec);
    FILEOBJ *f = side == 0 ? g_otc.board_file : g_otc.opcrew_file;
    int32_t at = (int32_t)k * REC + (side == 0 ? 0 : 2);
    return f != NULL && file_seek(f, at, 0) == 0 && file_write(f, rec, REC) == REC;
}

// Record k of side's file as record_make made it, changed by the caller, then rec_put.
static CHARACTER rec_of(int side, int k)
{
    CHARACTER c;
    record_make(side == 0 ? 'M' : 'E', k, &c);
    return c;
}

// name in the scratch installation (content_set_installation again to see it).
static bool inst_put(const char *name, const void *bytes, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game, name);
    return host_save_file(path, bytes, n);
}

// A chain of buttons: ids, group, hotkeys.
static GADGET *chain_make(const int16_t *ids, int n, int16_t group, const char *keys)
{
    GADGET *head = NULL;
    GADGET **tail = &head;
    for (int k = 0; k < n; k++) {
        char label[3] = {'^', keys[k], '\0'};
        GADGET *g = gui_button_create(ids[k], group, (int16_t)(190 + 20 * (k % 6)),
                                      (int16_t)(20 + 12 * (k / 6)), 18, 10, keys[k], label);
        *tail = g;
        tail = &g->next;
    }
    return head;
}

// Figure i: ours, its member record i, alive and able, 1 x 1 at (x, y) on level 1, deck 1, icon
// i % 5.
static void fig_put(int i, int x, int y)
{
    FIGURE *f = &figs[i];
    memset(f, 0, sizeof *f);
    f->first = (uint8_t)i;
    f->members = 1;
    f->alive = 1;
    f->able = 1;
    f->pos.deck = 1;
    f->pos.level = 1;
    f->pos.x = (int16_t)x;
    f->pos.y = (int16_t)y;
    f->pos.width = 1;
    f->pos.height = 1;
    f->pos.icon = (uint8_t)(i % 5);
}

// The scene: start(leaf); the target (no erase buffer) current and cleared; the font; the level of
// visible floor (tile 0, flags 4, area 1); the tile, icon and BWOOD images; the view; the crew
// files opened; OPOH.MSH; the three chains, the panel the main one; nfig figures (figure 0 at (5,
// 5), figure i > 0 at (1 + (i - 1) % 10, 10 + (i - 1) / 10)), the order entry i figure i,
// order_pos 0, the active figure 0's position with no active record; phase 1; the walker on (5, 5);
// combat_delay 0, no sound or bars; virtual time from 0 with the observer and the tick handler
// (pass_tick's). The loop's start presents the view several times, each after a retrace's wait, so
// the cases' keys and actions come at 150 ms or later, past it.
static bool scene(const char *leaf, int nfig)
{
    if (!start(leaf)) {
        return false;
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(SW, SH, 0, 0x4B, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    memset(tgt->bits, 0, (size_t)SW * SH);
    g_otc.drawbuf = tgt;
    if (font == NULL) {
        font = font_make();
    }
    g_font = font;
    g_font_tiny = font;
    g_font_normal = font;
    g_font_large = font;
    memset(&lvl, 0, sizeof lvl);
    lvl.h.width = LW;
    lvl.h.height = LW;
    for (int i = 0; i < LW * LW; i++) {
        cells[i].tile = 0;
        cells[i].flags = 0x04;
        cells[i].area = 1;
    }
    lvl.cells = cells;
    for (int t = 0; t < TILES; t++) {
        msh_put(tiles + (size_t)t * TILE, PIX, PIX, (uint8_t)(200 + t));
    }
    msh_put(bwood, 4, 4, 0x60);
    icons_make();
    g_otc.map = &lvl;
    g_otc.tile_lib = tiles;
    g_otc.dress_lib = tiles;
    g_otc.tnm_lib = tiles;
    g_otc.icon_lib = icons;
    g_otc.mask_shape = mask_shape;
    g_otc.bwood = bwood;
    g_otc.view_rect = (RECT){8, 7, 175, 150};
    g_otc.view_cell = VIEW_Y * LW + VIEW_X;
    g_otc.view_row = 3;
    g_otc.view_col = 3;
    g_otc.margin = 2;
    g_otc.level = 1;
    g_otc.deck = 1;
    if (!crew_file_make("BOARD.CRW", 'M', false) || !crew_file_make("OPCREW.CRW", 'E', true)) {
        return false;
    }
    g_otc.board_file = file_open("board.crw", "c");
    g_otc.opcrew_file = file_open("opcrew.crw", "c");
    msh_put(opoh, 10, 6, 0x80);
    if (g_otc.board_file == NULL || g_otc.opcrew_file == NULL ||
        !inst_put("OPOH.MSH", opoh, sizeof opoh) || !content_set_installation(game)) {
        return false;
    }
    static const int16_t main_ids[6] = {0x14, 0x1A, 0x1B, 0x1E, 0x1F, 0x20};
    static const int16_t walk_ids[1] = {0x28};
    static const int16_t target_ids[1] = {0x30};
    g_otc.main_buttons = chain_make(main_ids, 6, 100, "XABCDE");
    g_otc.walk_buttons = chain_make(walk_ids, 1, 0x67, "W");
    // [DR-1.0.1 #314] TARGET.BTN's chain as deck.target builds it (CP_314 §4).
    static const int16_t target_btn_ids[12] = {0x14, 0x15, 0x16, 0x17, 0x18, 0x19,
                                               0x1A, 0x1B, 0x1C, 0x1D, 0x13, 0x1E};
    g_otc.target_buttons = chain_make(target_btn_ids, 12, 100, "789456123XQZ");
#ifndef DECK_TURN_EXITS
    target_chain = chain_make(target_ids, 1, 0x66, "T");
#else
    (void)target_ids;
#endif
    g_otc.panel = g_otc.main_buttons;
    figs = mem_alloc("test figures", FMAX * sizeof(FIGURE));
    order = mem_alloc("test order", FMAX * sizeof(COMBAT_ORDER));
    if (figs == NULL || order == NULL) {
        return false;
    }
    for (int i = 0; i < nfig; i++) {
        fig_put(i, i == 0 ? 5 : 1 + (i - 1) % 10, i == 0 ? 5 : 10 + (i - 1) / 10);
        order[i].figure = (uint8_t)i;
    }
    g_otc.figures = figs;
    g_otc.init_order = order;
    // [DR-1.0.1 #313] The items and the clouds.
    memset(scene_block, 0, sizeof scene_block);
    for (int i = 0; i < LISTS_N; i++) {
        scene_lists[i] = scene_block;
    }
    g_otc.crew_items = scene_lists;
    g_otc.enemy_items = scene_lists;
    g_otc.crew_count = 3;
    g_otc.enemy_count = 3;
    memset(scene_effects, 0, sizeof scene_effects);
    g_otc.effects = scene_effects;
    g_otc.effect_count = 0;
    g_otc.effect_max = EFFECTS_N;
    for (int k = 0; k < 4; k++) {
        put_le16(scene_anim10 + k * CLOUD_FRAME, CLOUD_FRAME - 2);
        msh_put(scene_anim10 + k * CLOUD_FRAME + 2, 4, 4, 0x30);
    }
    g_otc.spellanm10 = scene_anim10;
    g_otc.anim10.frame = 0;
    g_otc.anim10.frame_count = 4;
    g_otc.anim10.mode = 0;
    g_otc.figure_count = (int16_t)nfig;
    g_otc.order_pos = 0;
    g_otc.active_pos = &figs[0].pos;
    g_otc.active = NULL;
    g_otc.phase = 1;
    g_otc.walker.deck = 1;
    g_otc.walker.level = 1;
    g_otc.walker.x = 5;
    g_otc.walker.y = 5;
    g_otc.walker.width = 1;
    g_otc.walker.height = 1;
    g_otc.walker.icon = WALKER_ICON;
    memset(&hero, 0, sizeof hero);
    snprintf(hero.name, sizeof hero.name, "HERO");
    hero.hp = 10;
    hero.hp_max = 60;
    hero.move = 5;
    hero.ac_bonus = 3;
    g_prefs.combat_delay = 0;
    g_prefs.sound = 0;
    g_prefs.music = 0;
    g_prefs.hp_bars = 0;
    acts_n = 0;
    round_fn = NULL; // [DR-1.0.1 #313]
    each_fn = NULL;
    turn_fn = NULL; // [DR-1.0.1 #320]
#ifndef DECK_TURN_EXITS
    round_seen = 0;
    turns_seen = 0;
#endif
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
#ifndef DECK_TURN_EXITS
    passes = 0;
    after_fn = NULL; // [DR-1.0.1 #313]
    timer_set_tick_handler(pass_tick);
#else
    timer_set_tick_handler(combat_tick_handler);
#endif
    return true;
}

// ------------------------------------------------------------------------------ the models

static int16_t m_draw(uint32_t *s)
{
    *s = *s * 0x015A4E35u + 1u;
    return (int16_t)((*s >> 16) & 0x7FFF);
}

// A seed whose first draw x sides / 8000h is target.
static uint16_t seed_for(int target, int sides)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        uint32_t m = s;
        if ((int32_t)m_draw(&m) * sides / 0x8000 == target) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

// Condition slot k of c, 5 rounds.
static void cond_set(CHARACTER *c, int k, uint8_t code)
{
    c->conditions[k].code = code;
    c->conditions[k].duration = 5;
}

#ifndef DECK_TURN_EXITS
// The helpers of the cases that return (DECK_TURN_EXITS's cases use none of them).

static uint32_t m_after(uint32_t seed, int n)
{
    for (int i = 0; i < n; i++) {
        (void)m_draw(&seed);
    }
    return seed;
}

// GD-1.0.1 PD-32's stumble (CP_309 C-2, C-3): the directions by slot value 1-8 (S, SE, E, NE, N,
// NW, W, SW), slot 0 = 8 and slots 1-8 = 1-8; each pick draws rand(8) until a nonzero slot, at most
// 48 tries, at 48 the first nonzero slot from 0 below 8 and the picks' end; the slot zeroed; a pick
// whose value is open ends it.
static const int dir_dx[9] = {0, 0, 1, 1, 1, 0, -1, -1, -1};
static const int dir_dy[9] = {0, 1, 1, 0, -1, -1, -1, 0, 1};

typedef struct Stumble {
    int draws, picks, value, last_tries;
} Stumble;

static Stumble m_stumble(uint32_t seed, const bool open[9])
{
    uint8_t t[9] = {8, 1, 2, 3, 4, 5, 6, 7, 8};
    Stumble r = {0, 0, 0, 0};
    int picks = 0;
    while (r.value == 0 && picks < 8) {
        int tries = 0;
        int idx = 0;
        do {
            idx = ((int32_t)m_draw(&seed) << 3) / 0x8000;
            tries++;
            r.draws++;
        } while (t[idx] == 0 && tries < 48);
        if (tries == 48) {
            for (idx = 0; t[idx] == 0 && idx < 8; idx++) {
            }
            picks = 99;
        }
        int v = t[idx];
        t[idx] = 0;
        picks++;
        r.picks++;
        r.last_tries = tries;
        if (open[v]) {
            r.value = v;
        }
    }
    return r;
}

// The cell (x, y) of the level.
static OML_CELL *at(int x, int y) { return &cells[y * LW + x]; }

// The eight neighbours of (x, y): open[v] sets direction v's cell to flags 4, else 0.
static void neighbours(int x, int y, const bool open[9])
{
    for (int v = 1; v <= 8; v++) {
        at(x + dir_dx[v], y + dir_dy[v])->flags = open[v] ? 0x04 : 0x00;
    }
}

// Button id of the main chain enabled (1), disabled (0), missing (-1).
static int enabled(int16_t id)
{
    for (GADGET *g = g_otc.main_buttons; g != NULL; g = g->next) {
        if (g->id == id) {
            return (int)(g->state & 1);
        }
    }
    return -1;
}

static void enable_set(int16_t id, bool on)
{
    for (GADGET *g = g_otc.main_buttons; g != NULL; g = g->next) {
        if (g->id == id) {
            g->state = (uint16_t)(on ? g->state | 1 : g->state & ~1u);
        }
    }
}

// The message box's line k holds text in color: each pixel of the identity font's text at (11,
// 159 + 7k) is color (test_panel.c's font model), and the text has pixels.
static bool line_is(int k, const char *text, uint8_t color)
{
    int x = 11;
    int y = 159 + 7 * k;
    long pixels = 0;
    for (const char *s = text; *s != '\0'; s++) {
        uint8_t b = (uint8_t)*s;
        for (int r = 0; r < 6; r++) {
            uint8_t bits = r < 3 ? b : (uint8_t)(b << 4);
            for (int c = 0; c < 8; c++) {
                if ((bits & (0x80 >> c)) == 0 || x + c >= SW) {
                    continue;
                }
                pixels++;
                uint8_t got = tgt->bits[(y + r) * SW + x + c];
                if (got != color) {
                    fprintf(stderr, "line %d \"%s\": pixel (%d, %d) is %02X, want %02X\n", k, text,
                            x + c, y + r, got, color);
                    return false;
                }
            }
        }
        x += b == ' ' ? 2 : 6;
    }
    return pixels > 0;
}

// The view's top-left pixel of cell (x, y).
static uint8_t cell_pixel(int x, int y)
{
    return tgt->bits[((y - VIEW_Y) * 24 + 7) * SW + (x - VIEW_X) * 24 + 8];
}

static bool has_cond(const CHARACTER *c, uint8_t code)
{
    for (int k = 0; k < 10; k++) {
        if (c->conditions[k].code == code) {
            return true;
        }
    }
    return false;
}
#endif

// [DR-1.0.1 #313] The poison gas's scene (CP_309 Appendix A, CP_313 §4): scene() with 4 figures,
// the order's entry 1 figure 2 (at (2, 10), level 1, ours), its members records 4-6 (alive and able
// 3), the active HERO at level 5, a cloud of kind on its cell, 8 item lists a side and both sides'
// level sums 50.
static bool gas_scene(const char *leaf, uint8_t kind)
{
    if (!scene(leaf, 4)) {
        return false;
    }
    order[1].figure = 2;
    g_otc.order_pos = 1;
    g_otc.active = &hero;
    hero.level = 5;
    figs[2].first = 4;
    figs[2].members = 3;
    figs[2].alive = 3;
    figs[2].able = 3;
    g_otc.crew_count = LISTS_N;
    g_otc.enemy_count = LISTS_N;
    g_otc.crew_levels = 50;
    g_otc.enemy_levels = 50;
    cloud_put(figs[2].pos.x, figs[2].pos.y, (int8_t)figs[2].pos.level, kind);
    return true;
}

// [DR-1.0.1 #314] The model's save number base of a class-4 record at level L, category 4 (CP_314
// C-2: group 0, {17, A5Bh}): 17 - floor(L x A5Bh / 4096).
static uint8_t save_base_c4(uint8_t level) { return (uint8_t)(17 - (level * 0xA5B) / 4096); }

// [DR-1.0.1 #314] member_put's records hold save_bonus[4] at the base unless this is cleared
// (DG-8).
static bool member_bonus = true;

// Member k of figure 2 (record 4 + k of side's file) with hp and level; an unended name if asked.
// [DR-1.0.1 #314] save_bonus[4] at the model's base, so the real save number is 0 (CP_314 §4).
static bool member_put(int side, int k, int16_t hp, uint8_t level, bool unended)
{
    CHARACTER c = rec_of(side, 4 + k);
    c.hp = hp;
    c.level = level;
    c.save_bonus[4] = member_bonus ? save_base_c4(level) : 0;
    if (unended) {
        memset(c.name, 'A', sizeof c.name);
    }
    return rec_put(side, 4 + k, &c);
}

#ifdef DECK_TURN_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// DTX-1: AD-12 (c): the roll's count 21 past figures_max 20, before its loop.
UTEST(turn_exit, DTX_1_roll_count)
{
    (void)utest_result;
    if (!scene("dtx1", 20)) {
        exit(98);
    }
    g_otc.figure_count = 21;
    marker("DTX-1");
    combat_initiative_roll(&g_otc, &g_rand);
    returned();
}

// DTX-2: the order's entry 20 (figure_count 21): past the block.
UTEST(turn_exit, DTX_2_cell_pos_20)
{
    (void)utest_result;
    if (!scene("dtx2", 20)) {
        exit(98);
    }
    g_otc.figure_count = 21;
    g_otc.order_pos = 20;
    marker("DTX-2");
    (void)combat_cell_effects(&figs[0].pos);
    returned();
}

// DTX-3: the order's entry -1.
UTEST(turn_exit, DTX_3_cell_pos_minus_1)
{
    (void)utest_result;
    if (!scene("dtx3", 4)) {
        exit(98);
    }
    g_otc.order_pos = -1;
    marker("DTX-3");
    (void)combat_cell_effects(&figs[0].pos);
    returned();
}

// DTX-4: entry 0's figure byte 20, past the figures.
UTEST(turn_exit, DTX_4_figure_20)
{
    (void)utest_result;
    if (!scene("dtx4", 20)) {
        exit(98);
    }
    g_otc.figure_count = 21;
    order[0].figure = 20;
    marker("DTX-4");
    combat_turn_next();
    returned();
}

// DTX-5: the active at (0, 0), the first draw slot 5 (north): the index -13.
UTEST(turn_exit, DTX_5_stumble_north)
{
    (void)utest_result;
    if (!scene("dtx5", 1)) {
        exit(98);
    }
    figs[0].pos.x = 0;
    figs[0].pos.y = 0;
    g_otc.active = &hero;
    brand_srand(&g_rand, seed_for(5, 8));
    marker("DTX-5");
    combat_confused_move();
    returned();
}

// A record name of 26 bytes without a NUL.
static void name_unended(CHARACTER *c) { memset(c->name, 'A', sizeof c->name); }

// DTX-6: a player's combatant asleep (0Ah) whose name has no NUL: the "unable" line's format.
UTEST(turn_exit, DTX_6_turn_name)
{
    (void)utest_result;
    if (!scene("dtx6", 1)) {
        exit(98);
    }
    CHARACTER c = rec_of(0, 0);
    cond_set(&c, 0, 0x0A);
    name_unended(&c);
    if (!rec_put(0, 0, &c)) {
        exit(98);
    }
    marker("DTX-6");
    combat_turn_next();
    returned();
}

// DT-14's scene (shared by DTX-7).
static void guards_scene(void);

// DTX-7: DT-14's attack, the attacker's name without a NUL.
UTEST(turn_exit, DTX_7_guard_name)
{
    (void)utest_result;
    if (!scene("dtx7", 5)) {
        exit(98);
    }
    guards_scene();
    CHARACTER c = rec_of(1, 1);
    name_unended(&c);
    if (!rec_put(1, 1, &c)) {
        exit(98);
    }
    marker("DTX-7");
    combat_guards_react();
    returned();
}

// DTX-8: DT-25's first case, the active's name without a NUL from the key's time on.
static void dtx8_prepare(void)
{
    cond_set(g_otc.active, 0, 0x0A);
    name_unended(g_otc.active);
    marker("DTX-8");
}

UTEST(turn_exit, DTX_8_loop_name)
{
    (void)utest_result;
    if (!scene("dtx8", 1)) {
        exit(98);
    }
    call_at(150, dtx8_prepare);
    key_at(150, -0x48);
    call_at(500, quit_now);
    combat_loop();
    returned();
}

// DG-6: [DR-1.0.1 #313] the last member's name with no NUL in its 26 bytes, every member slain
// (level 2): the line's format (CP_309 Appendix A).
UTEST(turn_exit, DG_6_gas_name)
{
    (void)utest_result;
    if (!gas_scene("dg6", 0x3A) || !member_put(0, 0, 8, 2, false) ||
        !member_put(0, 1, 8, 2, false) || !member_put(0, 2, 8, 2, true)) {
        exit(98);
    }
    marker("DG-6");
    (void)combat_cell_effects(&figs[2].pos);
    returned();
}

static void guards_scene(void)
{
    static const uint8_t ord[5] = {3, 2, 4, 0, 1};
    for (int i = 0; i < 5; i++) {
        order[i].figure = ord[i];
    }
    g_otc.crew_count = 4; // [DR-1.0.1 #313] figure 3's record 3 has its item block
    g_otc.order_pos = 2;
    g_otc.ai_state = 9;
    fig_put(0, 5, 5);
    figs[0].flags = 0x04;
    fig_put(1, 6, 5);
    figs[1].side = 1;
    fig_put(2, 2, 9);
    figs[2].flags = 0x0C;
    fig_put(3, 9, 9);
    figs[3].flags = 0x04;
    figs[3].able = 0;
    fig_put(4, 3, 3);
    figs[4].flags = 0x04;
}

#else

// ------------------------------------------------------------------ DT-1-DT-4: the rule functions

// DT-1: a's initiative less b's, the figure and flags bytes ignored, as a 16-bit value.
UTEST(turn, DT_1_cmp)
{
    const COMBAT_ORDER pairs[5][2] = {{{1, 5, 0}, {9, 3, 0xFF}},
                                      {{1, 3, 0}, {9, 5, 0xFF}},
                                      {{1, 7, 0xFF}, {9, 7, 0}},
                                      {{0, 200, 0}, {0, 10, 0}},
                                      {{0, 0, 0}, {0, 255, 0}}};
    const int want[5] = {2, -2, 0, 190, -255};
    for (int k = 0; k < 5; k++) {
        EXPECT_EQ(N(want[k]), N(init_order_cmp(&pairs[k][0], &pairs[k][1])));
    }
}

static OtcState ls;
static uint8_t g_before[sizeof(OtcState)];

// DT-2: util.brand's qsort_q1 keys as initiatives (figure i, flags i): Borland's order of equal
// keys, each entry's three bytes moved together; counts 1 and 0 leave the entries; g_otc's bytes
// untouched.
UTEST(turn, DT_2_sort)
{
    static const uint8_t keys[10] = {0, 2, 2, 3, 1, 3, 3, 1, 0, 1};
    static const uint8_t want[10] = {0, 8, 4, 7, 9, 2, 1, 5, 6, 3};
    memset(&g_otc, 0x5A, sizeof g_otc);
    memcpy(g_before, &g_otc, sizeof g_before);
    COMBAT_ORDER o[10];
    memset(&ls, 0, sizeof ls);
    ls.init_order = o;
    for (int i = 0; i < 10; i++) {
        o[i] = (COMBAT_ORDER){(uint8_t)i, keys[i], (uint8_t)i};
    }
    ls.figure_count = 10;
    init_order_sort(&ls);
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(want[i]), N(o[i].figure));
        EXPECT_EQ(N(keys[want[i]]), N(o[i].initiative));
        EXPECT_EQ(N(want[i]), N(o[i].flags));
    }
    const int counts[3] = {1, 2, 0};
    for (int k = 0; k < 3; k++) {
        o[0] = (COMBAT_ORDER){9, 9, 9};
        o[1] = (COMBAT_ORDER){1, 1, 1};
        ls.figure_count = (int16_t)counts[k];
        init_order_sort(&ls);
        EXPECT_EQ(N(k == 1 ? 1 : 9), N(o[0].figure));
        EXPECT_EQ(N(k == 1 ? 9 : 1), N(o[1].figure));
    }
    EXPECT_EQ(0, memcmp(g_before, &g_otc, sizeof g_before));
    deck_reset();
}

// The test's comparator for brand_qsort: the initiatives' difference.
static int16_t m_cmp(const void *a, const void *b)
{
    return (int16_t)(((const COMBAT_ORDER *)a)->initiative - ((const COMBAT_ORDER *)b)->initiative);
}

// DT-3: crew 36 (figures_max 29), 29 figures, a 32-entry block preset FFh, order_pos 7: entries
// 0-28 the model's {i, rand(100), 0} in brand_qsort's order, 29-31 untouched, order_pos 0, rng 29
// draws on; count 0: no draw, nothing written; count 1: one entry, one draw; g_otc and g_rand
// untouched.
UTEST(turn, DT_3_roll)
{
    deck_reset();
    brand_srand(&g_rand, 0x4321);
    memcpy(g_before, &g_otc, sizeof g_before);
    uint32_t grand = g_rand.seed;
    COMBAT_ORDER o[32];
    memset(o, 0xFF, sizeof o);
    memset(&ls, 0, sizeof ls);
    ls.crew_count = 36;
    ls.figure_count = 29;
    ls.order_pos = 7;
    ls.init_order = o;
    const uint16_t seed = 0x1357;
    COMBAT_ORDER want[29];
    uint32_t m = seed;
    bool ties = false;
    for (int i = 0; i < 29; i++) {
        want[i] = (COMBAT_ORDER){(uint8_t)i, (uint8_t)((int32_t)m_draw(&m) * 100 / 0x8000), 0};
        for (int j = 0; j < i; j++) {
            ties = ties || want[j].initiative == want[i].initiative;
        }
    }
    ASSERT_TRUE(ties);
    brand_qsort(want, 29, 3, m_cmp);
    BorlandRand rng;
    brand_srand(&rng, seed);
    combat_initiative_roll(&ls, &rng);
    for (int i = 0; i < 29; i++) {
        EXPECT_EQ(N(want[i].figure), N(o[i].figure));
        EXPECT_EQ(N(want[i].initiative), N(o[i].initiative));
        EXPECT_EQ(N(0), N(o[i].flags));
    }
    for (int i = 29; i < 32; i++) {
        EXPECT_EQ(N(0xFF), N(o[i].figure));
        EXPECT_EQ(N(0xFF), N(o[i].initiative));
    }
    EXPECT_EQ(N(0), N(ls.order_pos));
    EXPECT_EQ(N(m), N(rng.seed));
    COMBAT_ORDER keep[32];
    memcpy(keep, o, sizeof keep);
    ls.figure_count = 0;
    ls.order_pos = 5;
    uint32_t before = rng.seed;
    combat_initiative_roll(&ls, &rng);
    EXPECT_EQ(0, memcmp(keep, o, sizeof keep));
    EXPECT_EQ(N(0), N(ls.order_pos));
    EXPECT_EQ(N(before), N(rng.seed));
    ls.figure_count = 1;
    uint32_t m1 = before;
    uint8_t first = (uint8_t)((int32_t)m_draw(&m1) * 100 / 0x8000);
    combat_initiative_roll(&ls, &rng);
    EXPECT_EQ(N(0), N(o[0].figure));
    EXPECT_EQ(N(first), N(o[0].initiative));
    EXPECT_EQ(N(m1), N(rng.seed));
    EXPECT_EQ(0, memcmp(g_before, &g_otc, sizeof g_before));
    EXPECT_EQ(N(grand), N(g_rand.seed));
}

// DT-4: each of the ten codes alone in slot 5; none; 34h; 0Ah in slot 9 with 08h in slot 0; 0Dh in
// slot 0 with 3 in slot 9 (the table's order); 39h, the table's last; g_otc untouched.
UTEST(turn, DT_4_disabling)
{
    deck_reset();
    memcpy(g_before, &g_otc, sizeof g_before);
    static const uint8_t codes[10] = {3, 8, 0x0A, 0x0D, 0x1C, 0x1E, 0x1F, 0x22, 0x32, 0x39};
    CHARACTER c;
    for (int k = 0; k < 10; k++) {
        memset(&c, 0, sizeof c);
        cond_set(&c, 5, codes[k]);
        EXPECT_EQ(N(codes[k]), N(char_disabling_condition(&c)));
    }
    memset(&c, 0, sizeof c);
    EXPECT_EQ(N(0), N(char_disabling_condition(&c)));
    cond_set(&c, 0, 0x34);
    EXPECT_EQ(N(0), N(char_disabling_condition(&c)));
    memset(&c, 0, sizeof c);
    cond_set(&c, 9, 0x0A);
    cond_set(&c, 0, 0x08);
    EXPECT_EQ(N(8), N(char_disabling_condition(&c)));
    memset(&c, 0, sizeof c);
    cond_set(&c, 0, 0x0D);
    cond_set(&c, 9, 0x03);
    EXPECT_EQ(N(3), N(char_disabling_condition(&c)));
    EXPECT_EQ(0, memcmp(g_before, &g_otc, sizeof g_before));
}

// ------------------------------------------------------------------- DT-5: the turn-start clouds

// DT-5: the order's entry 1 (figure 2), alive: both cloud kinds asked, 39h then 3Ah, [DR-1.0.1
// #313] over an empty table (no hook, no draw, no member read); the result the first disabling
// condition, 0 for a dead figure. Then the accessor's last entry, 19 of 20, figure 19.
UTEST(turn, DT_5_cells)
{
    ASSERT_TRUE(scene("dt5", 4));
    order[1].figure = 2;
    g_otc.order_pos = 1;
    g_otc.active = &hero;
    const uint8_t c0[5] = {0, 0x08, 0x0A, 0x39, 0x08};
    const uint8_t c1[5] = {0, 0, 0x08, 0, 0};
    const int want[5] = {0, 8, 8, 0x39, 0};
    for (int k = 0; k < 5; k++) {
        memset(hero.conditions, 0, sizeof hero.conditions);
        cond_set(&hero, 0, c0[k]);
        cond_set(&hero, 1, c1[k]);
        figs[2].alive = (uint8_t)(k == 4 ? 0 : 1);
        size_t live = mem_test_live();
        uint32_t seed = g_rand.seed;
        EXPECT_EQ(N(want[k]), N(combat_cell_effects(&figs[2].pos)));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(seed), N(g_rand.seed));
    }
    ASSERT_TRUE(scene("dt5b", 20));
    g_otc.order_pos = 19;
    g_otc.active = &hero;
    memset(hero.conditions, 0, sizeof hero.conditions);
    cond_set(&hero, 3, 0x0D);
    EXPECT_EQ(N(0x0D), N(combat_cell_effects(&figs[19].pos)));
}

// ------------------------------------------------------------------- DG-1-DG-7: the poison gas

// [DR-1.0.1 #313] CP_309 Appendix A's rows, now that combat_effect_at is ported (CP_313 §4): a
// cloud on figure 2's cell; char_save_number is T-5.3's stub (0), so the target is 22 below level
// 4, else 4. [DR-1.0.1 #314] The real number is 0 through member_put's save_bonus[4] (CP_314 §4). A
// seed whose draws give: skip draws of any value, then the gas's rand(20) in [lo, hi), then (d10 >
// 0) a d10 of d10.
static uint16_t gas_seed(int skip, int lo, int hi, int d10)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        uint32_t m = s;
        for (int i = 0; i < skip; i++) {
            (void)m_draw(&m);
        }
        int r = (int32_t)m_draw(&m) * 20 / 0x8000;
        if (r < lo || r >= hi) {
            continue;
        }
        if (d10 > 0 && (int32_t)m_draw(&m) * 10 / 0x8000 + 1 != d10) {
            continue;
        }
        return (uint16_t)s;
    }
    exit(98);
}

// Member k of figure 2 as its file now holds it.
static CHARACTER member_of(int k)
{
    CHARACTER *c = figure_member_read(&g_otc, &figs[2], (int16_t)k);
    CHARACTER r = *c;
    mem_free(c, NULL);
    return r;
}

// DG-1: 3Ah, the active at level 5: member 0 (hp 8, level 2: target 22) slain at -10; member 1 (hp
// 0) neither drawn nor written; member 2 (hp 5, level 4: target 4) slain by the draw (-10), by a
// d10 of 6 (-1, unconscious) or left at 2 by a d10 of 3. The level sum, alive and able less each
// slain one; the line names member 2, the last read, also when it lives (GD-1.0.1 RL-5).
UTEST(turn, DG_1_gas)
{
    const int lo[3] = {0, 4, 4};
    const int hi[3] = {4, 20, 20};
    const int d10[3] = {0, 6, 3};
    const int16_t hp2[3] = {-10, -1, 2};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(gas_scene("dg1", 0x3A));
        ASSERT_TRUE(member_put(0, 0, 8, 2, false));
        ASSERT_TRUE(member_put(0, 1, 0, 3, false));
        ASSERT_TRUE(member_put(0, 2, 5, 4, false));
        uint16_t seed = gas_seed(1, lo[k], hi[k], d10[k]);
        brand_srand(&g_rand, seed);
        size_t live = mem_test_live();
        EXPECT_EQ(N(0), N(combat_cell_effects(&figs[2].pos)));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(m_after(seed, k == 0 ? 2 : 3)), N(g_rand.seed));
        EXPECT_EQ(N(-10), N(member_of(0).hp));
        EXPECT_EQ(N(0), N(member_of(1).hp));
        EXPECT_EQ(N(3), N(member_of(1).level));
        EXPECT_EQ(N(hp2[k]), N(member_of(2).hp));
        int slain = k < 2 ? 2 : 1;
        EXPECT_EQ(N(50 - 2 - (k < 2 ? 4 : 0)), N(g_otc.crew_levels));
        EXPECT_EQ(N(50), N(g_otc.enemy_levels));
        EXPECT_EQ(N(3 - slain), N(figs[2].alive));
        EXPECT_EQ(N(3 - slain), N(figs[2].able));
        EXPECT_EQ(N(k == 1 ? 1 : 0), N(figs[2].unconscious));
        EXPECT_EQ(N(1), N(g_otc.msg_line));
        EXPECT_TRUE(line_is(
            0, k < 2 ? "2 M6 ARE SLAIN BY POISON GAS." : "1 M6 IS SLAIN BY POISON GAS.", 0x04));
    }
}

// DG-2: member 2 alone (hp 5, 4, 1; level 4) past the draw, a d10 of 5, 5, 10: hp 0 not slain; -1
// slain and unconscious; -9 likewise (a d10 cannot reach -10 from hp 1 or more: -10 is the draw's,
// slain and not unconscious, DG-1).
UTEST(turn, DG_2_gas_edges)
{
    const int16_t hp[3] = {5, 4, 1};
    const int d10[3] = {5, 5, 10};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(gas_scene("dg2", 0x3A));
        ASSERT_TRUE(member_put(0, 0, 0, 2, false));
        ASSERT_TRUE(member_put(0, 1, 0, 2, false));
        ASSERT_TRUE(member_put(0, 2, hp[k], 4, false));
        brand_srand(&g_rand, gas_seed(0, 4, 20, d10[k]));
        (void)combat_cell_effects(&figs[2].pos);
        EXPECT_EQ(N(hp[k] - d10[k]), N(member_of(2).hp));
        EXPECT_EQ(N(k == 0 ? 3 : 2), N(figs[2].alive));
        EXPECT_EQ(N(k == 0 ? 0 : 1), N(figs[2].unconscious));
        EXPECT_EQ(N(k == 0 ? 50 : 46), N(g_otc.crew_levels));
        EXPECT_EQ(N(k == 0 ? 0 : 1), N(g_otc.msg_line));
    }
}

// DG-3: none slain: no line, the sums kept; side 1: DG-1's first case on OPCREW.CRW, the enemy's
// sum less 6, ours kept, the line "2 E6 ARE SLAIN BY POISON GAS.".
UTEST(turn, DG_3_gas_sides)
{
    ASSERT_TRUE(gas_scene("dg3a", 0x3A));
    ASSERT_TRUE(member_put(0, 0, 0, 2, false));
    ASSERT_TRUE(member_put(0, 1, 0, 2, false));
    ASSERT_TRUE(member_put(0, 2, 5, 4, false));
    brand_srand(&g_rand, gas_seed(0, 4, 20, 3));
    (void)combat_cell_effects(&figs[2].pos);
    EXPECT_EQ(N(2), N(member_of(2).hp));
    EXPECT_EQ(N(0), N(g_otc.msg_line));
    EXPECT_EQ(N(50), N(g_otc.crew_levels));
    EXPECT_EQ(N(3), N(figs[2].alive));
    ASSERT_TRUE(gas_scene("dg3b", 0x3A));
    figs[2].side = 1;
    ASSERT_TRUE(member_put(1, 0, 8, 2, false));
    ASSERT_TRUE(member_put(1, 1, 0, 3, false));
    ASSERT_TRUE(member_put(1, 2, 5, 4, false));
    brand_srand(&g_rand, gas_seed(1, 0, 4, 0));
    (void)combat_cell_effects(&figs[2].pos);
    EXPECT_EQ(N(-10), N(member_of(0).hp));
    EXPECT_EQ(N(-10), N(member_of(2).hp));
    EXPECT_EQ(N(44), N(g_otc.enemy_levels));
    EXPECT_EQ(N(50), N(g_otc.crew_levels));
    EXPECT_TRUE(line_is(0, "2 E6 ARE SLAIN BY POISON GAS.", 0x04));
}

// DG-4: the active at level 6, or undead (creature_bits 200h): no member read (no draw, no save,
// member 0 kept at hp 8); at level 5 the members are read.
UTEST(turn, DG_4_gas_immune)
{
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(gas_scene("dg4", 0x3A));
        ASSERT_TRUE(member_put(0, 0, 8, 2, false));
        hero.level = (uint8_t)(k == 0 ? 6 : 5);
        hero.creature_bits = (uint16_t)(k == 1 ? 0x200 : 0);
        brand_srand(&g_rand, 77);
        (void)combat_cell_effects(&figs[2].pos);
        bool read = k == 2;
        EXPECT_EQ(N(read ? -10 : 8), N(member_of(0).hp));
        EXPECT_EQ(N(read ? m_after(77, 3) : 77), N(g_rand.seed));
    }
    hero.creature_bits = 0;
}

// DG-5: 39h with creature_bits 400h: no save asked, no draw; without it the save asked once and
// one draw, below the stub's 0 never, so no condition and the result 0 (T-5.3 extends this).
// [DR-1.0.1 #314] HERO's save_bonus[4] at the model's base makes the real number 0 (CP_314 §4).
UTEST(turn, DG_5_cloud_save)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(gas_scene("dg5", 0x39));
        memset(hero.conditions, 0, sizeof hero.conditions);
        hero.creature_bits = (uint16_t)(k == 0 ? 0x400 : 0);
        hero.save_bonus[4] = save_base_c4(hero.level);
        brand_srand(&g_rand, 77);
        EXPECT_EQ(N(0), N(combat_cell_effects(&figs[2].pos)));
        EXPECT_EQ(N(k == 0 ? 77 : m_after(77, 1)), N(g_rand.seed));
        EXPECT_EQ(N(0), N(hero.conditions[0].code));
    }
    hero.creature_bits = 0;
}

// DG-7: through combat_turn_next: the player's figure 2 (members at levels 2, 2, 1) begins its
// turn on a 3Ah cloud that slays every member: alive 0, phase 3.
UTEST(turn, DG_7_gas_turn)
{
    ASSERT_TRUE(gas_scene("dg7", 0x3A));
    ASSERT_TRUE(member_put(0, 0, 8, 2, false));
    ASSERT_TRUE(member_put(0, 1, 8, 2, false));
    ASSERT_TRUE(member_put(0, 2, 5, 1, false));
    g_otc.active = NULL;
    combat_turn_next();
    EXPECT_EQ(N(1), N(g_otc.order_pos));
    EXPECT_EQ(N(0), N(figs[2].alive));
    EXPECT_EQ(N(0), N(figs[2].able));
    EXPECT_EQ(N(3), N(g_otc.phase));
    EXPECT_TRUE(line_is(0, "3 M6 ARE SLAIN BY POISON GAS.", 0x04));
}

// [DR-1.0.1 #314] DG-8 (CP_314 §4): the real number moves the gas target. Member 2 (hp 5, level
// 4, class 4, save_bonus 0) has the model's 15, so its target is 19: a draw of 18 slays it (-10),
// one of 19 takes a d10 of 3 (hp 2), each with one save and the draws counted.
UTEST(turn, DG_8_gas_save)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(gas_scene("dg8", 0x3A));
        member_bonus = false;
        ASSERT_TRUE(member_put(0, 0, 0, 2, false));
        ASSERT_TRUE(member_put(0, 1, 0, 2, false));
        ASSERT_TRUE(member_put(0, 2, 5, 4, false));
        member_bonus = true;
        uint16_t seed = gas_seed(0, 18 + k, 19 + k, k == 0 ? 0 : 3);
        brand_srand(&g_rand, seed);
        (void)combat_cell_effects(&figs[2].pos);
        EXPECT_EQ(N(m_after(seed, k == 0 ? 1 : 2)), N(g_rand.seed));
        EXPECT_EQ(N(k == 0 ? -10 : 2), N(member_of(2).hp));
        EXPECT_EQ(N(k == 0 ? 2 : 3), N(figs[2].alive));
        EXPECT_EQ(N(k == 0 ? 46 : 50), N(g_otc.crew_levels));
    }
}

// ------------------------------------------------------------------- DT-6-DT-9: the stumble

static const bool all_open[9] = {false, true, true, true, true, true, true, true, true};

// The stumble from (x, y) with the active HERO (ac_bonus 3), g_rand from seed, under the model:
// the place, the draws, ac_bonus 50.
static void stumble_check(int *utest_result, int x, int y, uint16_t seed, const bool open[9])
{
    figs[0].pos.x = (int16_t)x;
    figs[0].pos.y = (int16_t)y;
    g_otc.active = &hero;
    hero.ac_bonus = 3;
    Stumble s = m_stumble(seed, open);
    brand_srand(&g_rand, seed);
    combat_confused_move();
    EXPECT_EQ(N(x + dir_dx[s.value]), N(figs[0].pos.x));
    EXPECT_EQ(N(y + dir_dy[s.value]), N(figs[0].pos.y));
    EXPECT_EQ(N(m_after(seed, s.draws)), N(g_rand.seed));
    EXPECT_EQ(N(50), N(hero.ac_bonus));
}

// DT-6: GD-1.0.1 PD-32 (AC-31), all eight neighbours open: the first draw slot 0 moves south-west
// (slot 0's 8), slot 1 south; one draw each, the same in two runs; the view combat_view_follow's
// (13 x 13: cell 28).
UTEST(turn, DT_6_slot_0)
{
    for (int run = 0; run < 2; run++) {
        for (int k = 0; k < 2; k++) {
            ASSERT_TRUE(scene("dt6", 1));
            uint16_t seed = seed_for(k, 8);
            Stumble s = m_stumble(seed, all_open);
            EXPECT_EQ(N(1), N(s.draws));
            EXPECT_EQ(N(k == 0 ? 8 : 1), N(s.value));
            stumble_check(utest_result, 5, 5, seed, all_open);
            EXPECT_EQ(N(k == 0 ? 4 : 5), N(figs[0].pos.x));
            EXPECT_EQ(N(6), N(figs[0].pos.y));
            EXPECT_EQ(N(28), N(g_otc.view_cell));
        }
    }
}

// A seed under which open's run ends at pick 8 with a find (want_find) or ends without one.
static uint16_t stumble_seed(const bool open[9], int picks, bool want_find, int last_tries)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        Stumble r = m_stumble(s, open);
        if (r.picks == picks && (r.value != 0) == want_find &&
            (last_tries == 0 || r.last_tries == last_tries)) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

// DT-7: one neighbour open, each direction, found at the 8th pick; all closed: no move after 8
// picks, the model's draws.
UTEST(turn, DT_7_last_pick)
{
    for (int v = 1; v <= 8; v++) {
        ASSERT_TRUE(scene("dt7", 1));
        bool open[9] = {false};
        open[v] = true;
        neighbours(5, 5, open);
        stumble_check(utest_result, 5, 5, stumble_seed(open, 8, true, 0), open);
        EXPECT_EQ(N(5 + dir_dx[v]), N(figs[0].pos.x));
        EXPECT_EQ(N(5 + dir_dy[v]), N(figs[0].pos.y));
    }
    ASSERT_TRUE(scene("dt7b", 1));
    const bool none[9] = {false};
    neighbours(5, 5, none);
    uint16_t seed = stumble_seed(none, 8, false, 0);
    EXPECT_EQ(N(8), N(m_stumble(seed, none).picks));
    stumble_check(utest_result, 5, 5, seed, none);
}

// DT-8: all closed, the 8th pick's slot hit on the 47th draw, and missed 48 times (the fallback);
// one neighbour open, its slot the last, drawn on the 48th try: the fallback picks it, the figure
// moves there.
UTEST(turn, DT_8_tries)
{
    const bool none[9] = {false};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("dt8", 1));
        neighbours(5, 5, none);
        uint16_t seed = stumble_seed(none, 8, false, k == 0 ? 47 : 48);
        stumble_check(utest_result, 5, 5, seed, none);
        EXPECT_EQ(N(5), N(figs[0].pos.x));
        EXPECT_EQ(N(5), N(figs[0].pos.y));
    }
    ASSERT_TRUE(scene("dt8b", 1));
    bool open[9] = {false};
    open[3] = true;
    neighbours(5, 5, open);
    uint16_t seed = stumble_seed(open, 8, true, 48);
    stumble_check(utest_result, 5, 5, seed, open);
    EXPECT_EQ(N(6), N(figs[0].pos.x));
    EXPECT_EQ(N(5), N(figs[0].pos.y));
}

// DT-9: the one open neighbour south: (a) figure 3 (figure_count - 1) alive there on the level: no
// move; dead, on another level: moves; on another deck: no move. (b) order_pos 3, its figure 0:
// figure 3 there is skipped, the active moves onto it. (c) the cell's flags: 04h, 15h, 26h open;
// 00h, 05h, 06h, 0Ch closed. (d) from (1, 1), north-west open: (0, 0).
UTEST(turn, DT_9_cells_and_figures)
{
    bool open[9] = {false};
    open[1] = true;
    const int fig_alive[4] = {1, 0, 1, 1};
    const int fig_level[4] = {1, 1, 2, 1};
    const int fig_deck[4] = {1, 1, 1, 0};
    const bool moves[4] = {false, true, true, false};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("dt9a", 4));
        neighbours(5, 5, open);
        figs[3].pos.x = 5;
        figs[3].pos.y = 6;
        figs[3].alive = (uint8_t)fig_alive[k];
        figs[3].pos.level = (int16_t)fig_level[k];
        figs[3].pos.deck = (int16_t)fig_deck[k];
        bool eff[9] = {false};
        eff[1] = moves[k];
        uint16_t seed = 0x2222;
        stumble_check(utest_result, 5, 5, seed, eff);
        EXPECT_EQ(N(moves[k] ? 6 : 5), N(figs[0].pos.y));
    }
    ASSERT_TRUE(scene("dt9b", 4));
    neighbours(5, 5, open);
    g_otc.order_pos = 3;
    order[3].figure = 0;
    figs[3].pos.x = 5;
    figs[3].pos.y = 6;
    stumble_check(utest_result, 5, 5, 0x2222, open);
    EXPECT_EQ(N(6), N(figs[0].pos.y));
    const uint8_t flags[7] = {0x04, 0x00, 0x05, 0x15, 0x06, 0x26, 0x0C};
    const bool is_open[7] = {true, false, false, true, false, true, false};
    for (int k = 0; k < 7; k++) {
        ASSERT_TRUE(scene("dt9c", 1));
        neighbours(5, 5, open);
        at(5, 6)->flags = flags[k];
        bool eff[9] = {false};
        eff[1] = is_open[k];
        stumble_check(utest_result, 5, 5, 0x3333, eff);
        EXPECT_EQ(N(is_open[k] ? 6 : 5), N(figs[0].pos.y));
    }
    ASSERT_TRUE(scene("dt9d", 1));
    bool nw[9] = {false};
    nw[6] = true;
    neighbours(1, 1, nw);
    stumble_check(utest_result, 1, 1, 0x4444, nw);
    EXPECT_EQ(N(0), N(figs[0].pos.x));
    EXPECT_EQ(N(0), N(figs[0].pos.y));
}

// ------------------------------------------------------------------ DT-10-DT-13: the next turn

// DT-10: order [2, 0, 1, 3]: figure 2 unable, figure 0 guarding skipped; figure 1 (flags 8, able,
// the computer's) begins: order_pos 2, its member, phase 1, no cloud asked, [DR-1.0.1 #313] no
// hook, its weapon "HAND".
UTEST(turn, DT_10_skip)
{
    ASSERT_TRUE(scene("dt10", 4));
    static const uint8_t ord[4] = {2, 0, 1, 3};
    for (int i = 0; i < 4; i++) {
        order[i].figure = ord[i];
    }
    figs[2].able = 0;
    figs[0].flags = 0x04;
    figs[1].flags = 0x08;
    CHARACTER c = rec_of(0, 1);
    c.ai = 1;
    ASSERT_TRUE(rec_put(0, 1, &c));
    g_otc.phase = 0;
    combat_turn_next();
    EXPECT_EQ(N(2), N(g_otc.order_pos));
    EXPECT_STREQ("HAND", g_otc.weapon_name);
    ASSERT_TRUE(g_otc.active != NULL);
    EXPECT_STREQ("M1", g_otc.active->name);
    EXPECT_TRUE(g_otc.active_pos == &figs[1].pos);
    EXPECT_EQ(N(1), N(g_otc.phase));
}

// DT-11: every entry skipped (figure 1 unable, figure 3 guarding): order_pos 4, phase 6, nothing
// begun; figure_count 0: phase 6, order_pos 0.
UTEST(turn, DT_11_round_end)
{
    ASSERT_TRUE(scene("dt11", 4));
    static const uint8_t ord[4] = {2, 0, 1, 3};
    for (int i = 0; i < 4; i++) {
        order[i].figure = ord[i];
    }
    figs[2].able = 0;
    figs[0].flags = 0x04;
    figs[1].able = 0;
    figs[3].flags = 0x04;
    combat_turn_next();
    EXPECT_EQ(N(4), N(g_otc.order_pos));
    EXPECT_EQ(N(6), N(g_otc.phase));
    EXPECT_TRUE(g_otc.active == NULL);
    ASSERT_TRUE(scene("dt11b", 0));
    combat_turn_next();
    EXPECT_EQ(N(6), N(g_otc.phase));
    EXPECT_EQ(N(0), N(g_otc.order_pos));
}

// HERO (record 0) with the conditions c0, c1 and figure 0's alive.
static void hero_record(int *utest_result, uint8_t c0, uint8_t c1)
{
    CHARACTER c = rec_of(0, 0);
    cond_set(&c, 0, c0);
    cond_set(&c, 1, c1);
    ASSERT_TRUE(rec_put(0, 0, &c));
}

// DT-12: the player's, no cloud: (a) dead with 34h: phase 3, no stumble; (b) 34h with the slot-0
// seed: south-west, ac_bonus 50, phase 1; (c) 3Dh: the box, OK strikes (phase 3, 3Dh kept), NO
// clears 3Dh (phase 1, no strike); (d) 34h and 3Dh, NO: moved, then the box; (e) none: phase 1, no
// draw. [DR-1.0.1 #317] spiritual_hammer_strike is real (CP_317 §4): a scratch CLERICSP.ITM whose
// record 37 is the strike (93h, range 10, use 8); OK opens the target panel (target_mode 1 seen
// during its wait) and ESC leaves it (phase 3, 3Dh kept); NO opens none.
static int16_t dt12_mode = -1;
static void dt12_mode_seen(void) { dt12_mode = g_otc.target_mode; }

static bool clericsp_put(void)
{
    static uint8_t file[38 * 0x88];
    memset(file, 0, sizeof file);
    ITEM strike;
    memset(&strike, 0, sizeof strike);
    strike.effects[0].effect = 0x93;
    strike.range[0] = 10;
    strike.use = 8;
    snprintf(strike.name, sizeof strike.name, "SPIRITUAL HAMMER,NEXT");
    world_item_write(&strike, &file[37 * 0x88]);
    return inst_put("CLERICSP.ITM", file, sizeof file) && content_set_installation(game);
}

UTEST(turn, DT_12_no_condition)
{
    ASSERT_TRUE(scene("dt12a", 1));
    hero_record(utest_result, 0x34, 0);
    figs[0].alive = 0;
    uint32_t seed = g_rand.seed;
    combat_turn_next();
    EXPECT_EQ(N(3), N(g_otc.phase));
    EXPECT_EQ(N(5), N(figs[0].pos.x));
    EXPECT_EQ(N(seed), N(g_rand.seed));

    ASSERT_TRUE(scene("dt12b", 1));
    hero_record(utest_result, 0x34, 0);
    brand_srand(&g_rand, seed_for(0, 8));
    combat_turn_next();
    EXPECT_EQ(N(4), N(figs[0].pos.x));
    EXPECT_EQ(N(6), N(figs[0].pos.y));
    EXPECT_EQ(N(50), N(g_otc.active->ac_bonus));
    EXPECT_EQ(N(1), N(g_otc.phase));

    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(scene("dt12c", 1));
        hero_record(utest_result, k == 2 ? 0x34 : 0x3D, k == 2 ? 0x3D : 0);
        ASSERT_TRUE(clericsp_put());
        brand_srand(&g_rand, seed_for(0, 8));
        key_at(100, k == 0 ? 'O' : 'N');
        dt12_mode = -1;
        call_at(300, dt12_mode_seen);
        key_at(400, 0x1B);
        combat_turn_next();
        EXPECT_STREQ("HERO, USE SPIRITUAL HAMMER?", g_sprintf_buf);
        EXPECT_EQ(k == 0, dt12_mode == 1);
        EXPECT_EQ(N(k == 0 ? 3 : 1), N(g_otc.phase));
        EXPECT_EQ(k == 0, has_cond(g_otc.active, 0x3D));
        EXPECT_EQ(N(k == 2 ? 4 : 5), N(figs[0].pos.x));
    }

    ASSERT_TRUE(scene("dt12e", 1));
    seed = g_rand.seed;
    combat_turn_next();
    EXPECT_EQ(N(1), N(g_otc.phase));
    EXPECT_EQ(N(seed), N(g_rand.seed));
}

// DT-13: the player's, disabled: (a) dead with 08h: phase 3, no line, no draw; (b) confused (0Dh)
// at rand(100) 49 and 50: its line in 0Fh and the computer's turn (phase 5 kept), or the line and
// "unable" (phase 3); (c) afraid (08h) at 24 and 25 alike; (d) asleep (0Ah): "unable" alone, no
// draw. [DR-1.0.1 #320] The computer's turn is the real ai_turn's state 0 (CP_320 D-13, §4): (b)
// the second draw 95 (90 or more) gives "HERO IS INCAPACITATED." (0Fh), tactic 1, ai_state 1; (c)
// "HERO FLEES." (0Fh), action 8, tactic 2 and ai_state 3, then ai_move_plan(8)'s 4 draws: no enemy
// or door, so its none-found stores, tactic 3 and ai_state 4 (CP_319 D-6), and the random goal.
static uint16_t seed_for2(int first, int second)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        uint32_t m = s;
        if ((int32_t)m_draw(&m) * 100 / 0x8000 == first &&
            (int32_t)m_draw(&m) * 100 / 0x8000 == second) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

UTEST(turn, DT_13_disabled)
{
    ASSERT_TRUE(scene("dt13a", 1));
    hero_record(utest_result, 0x08, 0);
    figs[0].alive = 0;
    uint32_t seed = g_rand.seed;
    combat_turn_next();
    EXPECT_EQ(N(3), N(g_otc.phase));
    EXPECT_EQ(N(0), N(g_otc.msg_line));
    EXPECT_EQ(N(seed), N(g_rand.seed));

    const uint8_t code[4] = {0x0D, 0x0D, 0x08, 0x08};
    const int roll[4] = {49, 50, 24, 25};
    const char *const said[4] = {"HERO, YOU ARE CONFUSED.", "HERO, YOU ARE CONFUSED.",
                                 "HERO, YOU ARE AFRAID.", "HERO, YOU ARE AFRAID."};
    // [DR-1.0.1 #320] The computer's line and the draws to it.
    const char *const ai_said[4] = {"HERO IS INCAPACITATED.", NULL, "HERO FLEES.", NULL};
    const int draws[4] = {2, 1, 1 + 4, 1};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("dt13b", 1));
        hero_record(utest_result, code[k], 0);
        uint16_t s = k == 0 ? seed_for2(49, 95) : seed_for(roll[k], 100);
        brand_srand(&g_rand, s);
        g_otc.phase = 5;
        combat_turn_next();
        bool own_turn = k % 2 == 0;
        EXPECT_TRUE(line_is(0, said[k], 0x0F));
        EXPECT_EQ(N(2), N(g_otc.msg_line));
        EXPECT_EQ(N(own_turn ? 5 : 3), N(g_otc.phase));
        if (!own_turn) {
            EXPECT_TRUE(line_is(1, "HERO, YOU ARE UNABLE TO ATTACK.", 0x0F));
        } else {
            EXPECT_TRUE(line_is(1, ai_said[k], 0x0F));
            EXPECT_EQ(N(k == 0 ? 1 : 3), N(g_otc.ai_tactic));
            EXPECT_EQ(N(k == 0 ? 1 : 4), N(g_otc.ai_state));
            if (k == 2) {
                EXPECT_EQ(N(8), N(g_otc.ai_action));
            }
        }
        EXPECT_EQ(N(m_after(s, draws[k])), N(g_rand.seed));
    }

    ASSERT_TRUE(scene("dt13d", 1));
    hero_record(utest_result, 0x0A, 0);
    seed = g_rand.seed;
    combat_turn_next();
    EXPECT_TRUE(line_is(0, "HERO, YOU ARE UNABLE TO ATTACK.", 0x0F));
    EXPECT_EQ(N(1), N(g_otc.msg_line));
    EXPECT_EQ(N(3), N(g_otc.phase));
    EXPECT_EQ(N(seed), N(g_rand.seed));
}

// ------------------------------------------------------------------ DT-14: the guards

static void guards_scene(void)
{
    static const uint8_t ord[5] = {3, 2, 4, 0, 1};
    for (int i = 0; i < 5; i++) {
        order[i].figure = ord[i];
    }
    g_otc.crew_count = 4; // [DR-1.0.1 #313] figure 3's record 3 has its item block
    g_otc.order_pos = 2;
    g_otc.ai_state = 9;
    fig_put(0, 5, 5);
    figs[0].flags = 0x04;
    fig_put(1, 6, 5);
    figs[1].side = 1;
    fig_put(2, 2, 9);
    figs[2].flags = 0x0C;
    fig_put(3, 9, 9);
    figs[3].flags = 0x04;
    figs[3].able = 0;
    fig_put(4, 3, 3);
    figs[4].flags = 0x04;
}

// [DR-1.0.1 #320] The view marked EEh at the computer's turn's start (CP_320 D-13).
static void view_mark(void) { tgt->bits[7 * SW + 8] = 0xEE; }

// DT-14: the guards in figure order, each an order position (GD-1.0.1 RL-1's wrong guard): i 0
// begins entry 0's figure 3, no enemy next to it; figure 2 has attacked, figure 3 is unable; i 4
// begins entry 4's figure 1, the enemy, next to figure 0: its line (B0h), figure 4's flag 8,
// ai_state 0, the computer's turn with the redraw after each call; order_pos restored. [DR-1.0.1
// #320] The real ai_turn (CP_320 D-13, §4): E1 on a 39h cloud says "THE E1 IS INCAPACITATED."
// (0Fh), then states 1, 2 and 6, the clock moved by each redraw's retrace; the loop ends at phase
// 5, ai_state 0, and the redraw after the last call clears the mark the observer set at the turn's
// start; no stub is called.
UTEST(turn, DT_14_guards)
{
    ASSERT_TRUE(scene("dt14", 5));
    guards_scene();
    cloud_put(6, 5, 1, 0x39);
    turn_fn = view_mark;
    combat_guards_react();
    EXPECT_EQ(N(1), N(turns_seen));
    EXPECT_EQ(N(2), N(g_otc.msg_line));
    EXPECT_TRUE(line_is(0, "E1, WHO WAS GUARDING, ATTACKS.", 0xB0));
    EXPECT_TRUE(line_is(1, "THE E1 IS INCAPACITATED.", 0x0F));
    EXPECT_EQ(N(0x04), N(figs[0].flags));
    EXPECT_EQ(N(0x00), N(figs[1].flags));
    EXPECT_EQ(N(0x0C), N(figs[4].flags));
    EXPECT_EQ(N(0), N(g_otc.ai_state));
    EXPECT_EQ(N(5), N(g_otc.phase));
    EXPECT_NE(N(0xEE), N(cell_pixel(VIEW_X, VIEW_Y)));
    EXPECT_EQ(N(2), N(g_otc.order_pos));
    EXPECT_TRUE(g_otc.active_pos == &figs[1].pos);
}

// ------------------------------------------------------------------ DT-15-DT-30: the loop

// DT-15: a fight's start: the panel drawn (OPOH at (182, 0)), over 0, the first turn (the
// computer's) and the buttons (1Fh, 20h on, can_delay 1); quit at the first tick returns after
// the poll, before the computer's turn.
UTEST(turn, DT_15_start)
{
    ASSERT_TRUE(scene("dt15", 1));
    CHARACTER c = rec_of(0, 0);
    c.ai = 1;
    ASSERT_TRUE(rec_put(0, 0, &c));
    g_otc.over = 1;
    enable_set(0x1F, false);
    enable_set(0x20, false);
    call_at(1, quit_now);
    combat_loop();
    EXPECT_EQ(N(0x80), N(tgt->bits[182]));
    EXPECT_EQ(N(0), N(g_otc.over));
    EXPECT_STREQ("HAND", g_otc.weapon_name);
    EXPECT_EQ(N(1), N(enabled(0x1F)));
    EXPECT_EQ(N(1), N(enabled(0x20)));
    EXPECT_EQ(N(1), N(g_otc.can_delay));
    EXPECT_EQ(N(1), N(g_otc.phase));
}

// The walk's scene: phase 32h, the walk's panel, the captain the active one on the walker.
static void walk_scene(uint8_t move)
{
    g_otc.phase = 0x32;
    g_otc.panel = g_otc.walk_buttons;
    g_party.crew[0] = hero;
    g_party.crew[0].move = move;
    g_otc.active = &g_party.crew[0];
    g_otc.active_pos = &g_otc.walker;
}

// DT-16: a walk's start: moves the captain's move, doubled hasted, halved slowed (at least 1),
// hasted before slowed; undo_moves the same; no stub.
UTEST(turn, DT_16_walk_start)
{
    const uint8_t move[6] = {6, 6, 6, 2, 1, 6};
    const uint8_t c0[6] = {0, 0x1D, 0x30, 0x30, 0x30, 0x30};
    const uint8_t c1[6] = {0, 0, 0, 0, 0, 0x1D};
    const int want[6] = {6, 12, 3, 1, 1, 12};
    for (int k = 0; k < 6; k++) {
        ASSERT_TRUE(scene("dt16", 0));
        walk_scene(move[k]);
        cond_set(&g_party.crew[0], 0, c0[k]);
        cond_set(&g_party.crew[0], 1, c1[k]);
        call_at(1, quit_now);
        combat_loop();
        EXPECT_EQ(N(want[k]), N(g_otc.moves));
        EXPECT_EQ(N(want[k]), N(g_otc.undo_moves));
    }
}

// The three figures of DT-17-DT-21, the computer's (OPCREW records 0-2), ai_turn's action ending
// each turn. [DR-1.0.1 #320] The real ai_turn ends each turn itself: each computer stands on a 39h
// cloud (clouds_on), so its turn is the cloud's (CP_320 D-13).
static uint16_t ticks_at[8];
static uint32_t seed_at[8];
static int phase_seen[8];
static int pass_at[8];

static void three_computers(void)
{
    for (int i = 0; i < 3; i++) {
        figs[i].side = 1;
    }
}

// [DR-1.0.1 #320] A 39h cloud on each of figures 0 to n - 1's cells.
static void clouds_on(int n)
{
    for (int i = 0; i < n; i++) {
        cloud_put(figs[i].pos.x, figs[i].pos.y, (int8_t)figs[i].pos.level, 0x39);
    }
}

// [DR-1.0.1 #310] The round's end is T-4.3's combat_round_end (CP_310 §4): its recount needs an
// able figure of ours, so figure 2 is ours with its record M2 the computer's (ai 1).
static bool ours_computer(void)
{
    figs[2].side = 0;
    CHARACTER c = rec_of(0, 2);
    c.ai = 1;
    return rec_put(0, 2, &c);
}

// DT-17, DT-19: the round's last turn ends: order_pos 3 of 3, phase 6, round 4 to 5, the round's
// end, then phase 0 with no redraw in that pass (the view's mark kept); the next pass rolls (3
// draws, the order sorted by the model), begins the first turn and runs the computer's turn in
// the same pass. [DR-1.0.1 #310] The round's end is the real one, its line "--- NEW ROUND ---"
// (0Eh) shown, both sides able (CP_310 §4). [DR-1.0.1 #313] T-5.2's functions were the markers;
// now the round's end is seen by round_watch in its line's wait, whose own handler call is one
// pass, so the next turn's pass is two on. The view's mark is set at the loop's wait after the
// round's end's pass (no marker is left between the line's redraw and that pass's end), so it
// shows no redraw from there to the turn's start (CP_313 §4, R-6). [DR-1.0.1 #320] The turns are
// the clouds' (CP_320 D-13): the three before the round's end say their lines 0-2, the round's end
// line 3, and the next turn's start, seen by turn_watch in its line's wait (line 4, the first
// figure of the sorted order), quits; 4 turns in all. That wait's own handler call is one pass
// more (three on), and the wait redraws the view before its first observer call, so the mark is
// read at the observer's first call in phase 1 after it is set, in the roll's pass before the line.
static bool dt17_marked;

static void round_end_seen(void)
{
    ticks_at[0] = g_timer_ticks;
    pass_at[0] = passes;
    seed_at[0] = g_rand.seed;
    phase_seen[0] = g_otc.phase;
    phase_seen[1] = g_otc.order_pos;
    phase_seen[2] = g_otc.round;
}

static void dt17_mark(void)
{
    if (!dt17_marked && pass_at[0] != 0 && passes == pass_at[0] + 1) {
        dt17_marked = true;
        tgt->bits[7 * SW + 8] = 0xEE;
    } else if (dt17_marked && g_otc.phase == 1 && phase_seen[3] == 0) {
        phase_seen[3] = tgt->bits[7 * SW + 8]; // [DR-1.0.1 #320]
    }
}

static void ai_after_end(void)
{
    if (ticks_at[0] != 0 && ticks_at[1] == 0) {
        ticks_at[1] = g_timer_ticks;
        pass_at[1] = passes;
        seed_at[1] = g_rand.seed;
        g_otc.quit = 1;
    }
}

UTEST(turn, DT_17_19_round)
{
    ASSERT_TRUE(scene("dt17", 3));
    three_computers();
    ASSERT_TRUE(ours_computer()); // [DR-1.0.1 #310]
    clouds_on(3);                 // [DR-1.0.1 #320]
    g_otc.round = 4;
    memset(ticks_at, 0, sizeof ticks_at);
    memset(pass_at, 0, sizeof pass_at);
    round_watch(round_end_seen); // [DR-1.0.1 #313]
    dt17_marked = false;
    each_fn = dt17_mark;
    turn_fn = ai_after_end;
    call_at(2000, quit_now);
    combat_loop();
    EXPECT_EQ(N(4), N(turns_seen));
    EXPECT_EQ(N(1), N(round_seen));
    EXPECT_TRUE(line_is(0, "THE E0 IS INCAPACITATED.", 0x0F));
    EXPECT_TRUE(line_is(1, "THE E1 IS INCAPACITATED.", 0x0F));
    EXPECT_TRUE(line_is(2, "THE M2 IS INCAPACITATED.", 0x0F));
    EXPECT_TRUE(line_is(3, "--- NEW ROUND ---", 0x0E));
    EXPECT_EQ(N(6), N(phase_seen[0]));
    EXPECT_EQ(N(3), N(phase_seen[1]));
    EXPECT_EQ(N(5), N(phase_seen[2]));
    ASSERT_NE(N(0), N(ticks_at[1]));
    EXPECT_TRUE(dt17_marked);
    EXPECT_EQ(N(pass_at[0] + 3), N(pass_at[1])); // [DR-1.0.1 #320]
    EXPECT_EQ(N(0xEE), N(phase_seen[3]));
    EXPECT_EQ(N(m_after(seed_at[0], 3)), N(seed_at[1]));
    uint32_t m = seed_at[0];
    uint8_t ini[3];
    for (int i = 0; i < 3; i++) {
        ini[i] = (uint8_t)((int32_t)m_draw(&m) * 100 / 0x8000);
    }
    for (int j = 0; j < 3; j++) {
        EXPECT_EQ(N(ini[order[j].figure]), N(order[j].initiative));
        if (j > 0) {
            EXPECT_TRUE(order[j - 1].initiative <= order[j].initiative);
        }
    }
    EXPECT_EQ(N(0), N(g_otc.order_pos));
    static const char *const first_said[3] = {
        "THE E0 IS INCAPACITATED.", "THE E1 IS INCAPACITATED.", "THE M2 IS INCAPACITATED."};
    EXPECT_TRUE(line_is(4, first_said[order[0].figure], 0x0F));
}

// DT-18: GD-1.0.1 RL-6: the computer's turn ends at T; the next turn begins at the first pass past
// pause_until = T + combat_delay sar 2: delay 40 (T + 10: the pass before it at or below, its own
// above), 0 (T, likewise); -8 (T - 2: the same pass); T near the wrap (65530) with 40: 4, the same
// pass. [DR-1.0.1 #313] T-5.2's functions were the markers; now each pass that starts in the pause
// (phase 4) keeps the ticks it compares (pass_tick's after_fn): the last one is the turn's start,
// the one before it (or the computer's turn's own pass, T) at or below; the same pass: none in the
// pause (CP_313 §4, R-6). [DR-1.0.1 #320] A computer's turn no longer passes through phase 3, so
// the pause follows an asleep player's turn (CP_320 D-13): figure 0, HERO asleep (0Ah), says "HERO,
// YOU ARE UNABLE TO ATTACK." and ends in phase 3; T is the ticks of the pass that starts in phase
// 3, the store's (after_fn), where the wrap case sets 65530. The wrap case's end, 4, is a wrapped
// end, which keeps the original's test alone (GD-1.0.1 PD-15 and RL-6, TA-1.0.1.10 AD-22): the same
// pass. The next turn, figure 1's (the computer's, on a 39h cloud), is seen by turn_watch.
static int dt18_delay;
static int dt18_paused;
static uint16_t dt18_pause_ticks, dt18_start_ticks;

static void dt18_watch(void)
{
    if (g_otc.phase == 3 && ticks_at[0] == 0) {
        if (dt18_delay == 1000) {
            g_timer_ticks = 65530;
        }
        ticks_at[0] = g_timer_ticks;
    } else if (g_otc.phase == 4) {
        dt18_paused++;
        dt18_pause_ticks = dt18_start_ticks;
        dt18_start_ticks = g_timer_ticks;
    }
}

static void dt18_turn(void)
{
    if (ticks_at[1] == 0) {
        ticks_at[1] = 1;
        seed_at[0] = g_otc.pause_until;
        g_otc.quit = 1;
    }
}

// [DR-1.0.1 #320] The asleep player's scene of DT-18 and DT-33: figure 0 HERO asleep (0Ah), figure
// 1 the computer's (E1) on a 39h cloud.
static bool asleep_scene(const char *leaf)
{
    if (!scene(leaf, 2)) {
        return false;
    }
    figs[1].side = 1;
    clouds_on(2);
    CHARACTER c = rec_of(0, 0);
    cond_set(&c, 0, 0x0A);
    return rec_put(0, 0, &c);
}

UTEST(turn, DT_18_pause)
{
    const int delay[4] = {40, 0, -8, 1000};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(asleep_scene("dt18"));
        dt18_delay = delay[k];
        g_prefs.combat_delay = (int16_t)(k == 3 ? 40 : delay[k]);
        memset(ticks_at, 0, sizeof ticks_at);
        dt18_paused = 0;
        dt18_pause_ticks = 0;
        dt18_start_ticks = 0;
        after_fn = dt18_watch;
        turn_fn = dt18_turn;
        call_at(3000, quit_now);
        combat_loop();
        EXPECT_TRUE(line_is(0, "HERO, YOU ARE UNABLE TO ATTACK.", 0x0F));
        uint16_t t = ticks_at[0];
        ASSERT_NE(N(0), N(t));
        ASSERT_NE(N(0), N(ticks_at[1]));
        uint16_t until = (uint16_t)(t + (int16_t)((k == 3 ? 40 : delay[k]) >> 2));
        EXPECT_EQ(N(until), N(seed_at[0]));
        EXPECT_EQ(N(t), N(g_otc.pause_start));
        if (k == 0 || k == 1) {
            ASSERT_TRUE(dt18_paused > 0);
            EXPECT_TRUE((dt18_paused > 1 ? dt18_pause_ticks : t) <= until);
            EXPECT_TRUE(dt18_start_ticks > until);
        } else {
            EXPECT_EQ(N(0), N(dt18_paused));
        }
    }
}

// DT-19: phase 5 at order_pos 1 of 3: order_pos 2, the next turn order[2]'s figure, the buttons;
// [DR-1.0.1 #313] its ai_turn the second. [DR-1.0.1 #320] Figure 0's turn (on its cloud) sets
// order_pos 1 at its start and ends itself in phase 5; the next turn, E1's on its cloud, is the
// second seen (CP_320 D-13).
static void dt19_turn(void)
{
    if (turns_seen == 1) {
        g_otc.order_pos = 1;
        enable_set(0x1F, false);
    } else {
        g_otc.quit = 1;
    }
}

UTEST(turn, DT_19_next)
{
    ASSERT_TRUE(scene("dt19", 3));
    three_computers();
    clouds_on(3);
    order[2].figure = 1;
    order[1].figure = 2;
    turn_fn = dt19_turn;
    call_at(2000, quit_now);
    combat_loop();
    EXPECT_EQ(N(2), N(g_otc.order_pos));
    EXPECT_TRUE(g_otc.active_pos == &figs[1].pos);
    EXPECT_STREQ("E1", g_otc.active->name);
    EXPECT_EQ(N(1), N(enabled(0x1F)));
    EXPECT_EQ(N(2), N(turns_seen));
    EXPECT_TRUE(line_is(1, "THE E1 IS INCAPACITATED.", 0x0F));
}

// DT-20: phase 6 and the round's end [DR-1.0.1 #310] (T-4.3's, CP_310 §4): with the enemy able
// phase 0, no redraw after the round's end (the probe's mark kept), the roll next; with the
// enemy's records at hp 0 (written at the first computer's turn) the won fight's switch: phase
// 32h, the walk's panel, the active record g_party.crew[2] (figure 2, the first able), the walker
// on figure 0's cell with figure 2's icon and no figure drawn (figure 1's cell (3, 3) shows its
// tile). The real round's end never sets 33h: that case is gone. [DR-1.0.1 #313] The round's end
// seen by round_watch, the next turn by its ai_turn, the second; the view's mark is DT-17's alone,
// since here the next turn's start redraws before its ai_turn (CP_313 §4, R-6). [DR-1.0.1 #320]
// The first turn (figure 0's, on its cloud) sets order_pos 2, the last of 3, at its start and ends
// itself in phase 5, so phase 6 follows; its line is line 0, the round's end's line 1; with the
// enemy able every figure stands on a cloud and the next turn's start is the second seen; else
// figure 0's alone, so that (3, 3) shows its tile (CP_320 D-13).
static int dt20_set;

static void dt20_turn(void)
{
    if (turns_seen == 1) {
        g_otc.order_pos = 2;
        if (dt20_set == 1) {
            for (int k = 0; k < 2; k++) {
                CHARACTER c = rec_of(1, k);
                c.hp = 0;
                if (!rec_put(1, k, &c)) {
                    exit(98);
                }
            }
        }
    } else {
        phase_seen[1] = 1;
        g_otc.quit = 1;
    }
}

static void dt20_end(void) { phase_seen[0] = g_otc.phase; }

UTEST(turn, DT_20_round_end_phase)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("dt20", 3));
        three_computers();
        ASSERT_TRUE(ours_computer()); // [DR-1.0.1 #310]
        figs[1].pos.x = 3;
        figs[1].pos.y = 3;
        clouds_on(k == 0 ? 3 : 1); // [DR-1.0.1 #320]
        g_party.crew[2] = hero;
        g_party.crew[2].move = 7;
        g_otc.round = 10;
        dt20_set = k;
        memset(phase_seen, 0, sizeof phase_seen);
        turn_fn = dt20_turn;
        round_watch(dt20_end);
        call_at(2000, quit_now);
        combat_loop();
        EXPECT_EQ(N(6), N(phase_seen[0]));
        EXPECT_EQ(N(1), N(round_seen));
        EXPECT_EQ(N(11), N(g_otc.round));
        EXPECT_TRUE(line_is(0, "THE E0 IS INCAPACITATED.", 0x0F));
        EXPECT_TRUE(line_is(1, "--- NEW ROUND ---", 0x0E));
        if (k == 0) {
            EXPECT_EQ(N(1), N(phase_seen[1]));
            EXPECT_EQ(N(2), N(turns_seen));
        } else {
            EXPECT_EQ(N(1), N(turns_seen));
            EXPECT_EQ(N(0x32), N(g_otc.phase));
            EXPECT_TRUE(g_otc.panel == g_otc.walk_buttons);
            EXPECT_TRUE(g_otc.active == &g_party.crew[2]);
            EXPECT_TRUE(g_otc.active_pos == &g_otc.walker);
            EXPECT_EQ(N(5), N(g_otc.walker.x));
            EXPECT_EQ(N(5), N(g_otc.walker.y));
            EXPECT_EQ(N(40 * 2 + 1), N(cell_pixel(5, 5)));
            EXPECT_EQ(N(200), N(cell_pixel(3, 3)));
        }
    }
}

// DT-21: a hasted walk (the captain's move 7: moves 14) whose button sets 33h: round + 1, moves the
// captain's 7 (not hasted), the round's end, phase 32h. [DR-1.0.1 #310] The walk's button (28h)
// and the round's end are T-4.3's: the round's end seen by its line (CP_310 §4).
UTEST(turn, DT_21_walk_round)
{
    ASSERT_TRUE(scene("dt21", 0));
    walk_scene(7);
    cond_set(&g_party.crew[0], 0, 0x1D);
    g_otc.round = 3;
    key_at(150, 'W');
    call_at(500, quit_now);
    combat_loop();
    EXPECT_EQ(N(4), N(g_otc.round));
    EXPECT_EQ(N(7), N(g_otc.moves));
    EXPECT_EQ(N(1), N(g_otc.msg_line));
    EXPECT_TRUE(line_is(0, "--- NEW ROUND ---", 0x0E));
    EXPECT_EQ(N(0x32), N(g_otc.phase));
}

// The player's fight (figure 0, HERO, moves 5): a key at 150 ms after the case's preparation at the
// same time, quit at 500 ms.
static void (*fight_prep)(void);

static void fight_run(int16_t code)
{
    if (fight_prep != NULL) {
        call_at(150, fight_prep);
    }
    key_at(150, code);
    call_at(500, quit_now);
    combat_loop();
}

// DT-22: each of the 12 direction codes moves HERO by its direction, clears can_delay, disables
// 1Fh and enables 1Eh (the first move spent); with undo_moves - moves 2 after the step, 1Eh stays
// off; with can_delay 0, 1Fh stays on; the other codes, the target panel, the computer's
// combatant and phase 2 move nothing.
// [DR-1.0.1 #320] The computer's combatant's turn is the real one, seen by turn_watch, in its pause
// (ai_state 2) when the key comes (CP_320 D-13).
static void prep_undo_2(void) { g_otc.undo_moves = (int16_t)(g_otc.moves + 1); }
static void prep_no_delay(void) { g_otc.can_delay = 0; }
static void prep_target(void) { g_otc.panel = target_chain; }
static void prep_phase_2(void) { g_otc.phase = 2; }

UTEST(turn, DT_22_fight_keys)
{
    const int16_t codes[12] = {-0x48, -0x51, -0x50, -0x4F, -0x4D, -0x4B,
                               -0x49, -0x47, 0x33,  0x31,  0x37,  0x39};
    const int dx[12] = {0, 1, 0, -1, 1, -1, 1, -1, 1, -1, -1, 1};
    const int dy[12] = {-1, 1, 1, 1, 0, 0, -1, -1, 1, 1, -1, -1};
    for (int k = 0; k < 12; k++) {
        ASSERT_TRUE(scene("dt22", 1));
        fight_prep = NULL;
        g_mouse_present = 1; // [DR-1.0.1 #326] a present mouse hidden once is hidden once after
        g_mouse_hide_count = 1;
        fight_run(codes[k]);
        int16_t hidden = g_mouse_hide_count;
        g_mouse_present = 0;
        g_mouse_hide_count = 0;
        EXPECT_EQ(N(1), N(hidden));
        EXPECT_EQ(N(5 + dx[k]), N(figs[0].pos.x));
        EXPECT_EQ(N(5 + dy[k]), N(figs[0].pos.y));
        EXPECT_EQ(N(0), N(g_otc.can_delay));
        EXPECT_EQ(N(0), N(enabled(0x1F)));
        EXPECT_EQ(N(1), N(enabled(0x1E)));
        EXPECT_EQ(N(4), N(g_otc.moves));
    }
    ASSERT_TRUE(scene("dt22b", 1));
    fight_prep = prep_undo_2;
    fight_run(-0x48);
    EXPECT_EQ(N(4), N(figs[0].pos.y));
    EXPECT_EQ(N(0), N(enabled(0x1E)));
    ASSERT_TRUE(scene("dt22c", 1));
    fight_prep = prep_no_delay;
    fight_run(-0x48);
    EXPECT_EQ(N(4), N(figs[0].pos.y));
    EXPECT_EQ(N(1), N(enabled(0x1F)));
    const int16_t others[7] = {-0x4E, -0x4C, -0x4A, 0x32, 0x34, 0x36, 0x38};
    for (int k = 0; k < 10; k++) {
        ASSERT_TRUE(scene("dt22d", 1));
        fight_prep = k == 7 ? prep_target : k == 9 ? prep_phase_2 : NULL;
        if (k == 8) {
            CHARACTER c = rec_of(0, 0);
            c.ai = 1;
            ASSERT_TRUE(rec_put(0, 0, &c));
            // [DR-1.0.1 #320] The real turn, the cloud's, held in its pause past the quit
            // ((150 + 10000) / 19 ticks) so that the key comes during it (CP_320 D-13).
            clouds_on(1);
            g_prefs.combat_delay = -10000;
        }
        fight_run(k < 7 ? others[k] : -0x48);
        EXPECT_EQ(N(5), N(figs[0].pos.x));
        EXPECT_EQ(N(5), N(figs[0].pos.y));
        EXPECT_EQ(N(1), N(g_otc.can_delay));
        EXPECT_EQ(N(1), N(enabled(0x1F)));
        EXPECT_EQ(N(0), N(enabled(0x1E)));
        EXPECT_EQ(N(5), N(g_otc.moves));
        EXPECT_EQ(N(k == 8 ? 1 : 0), N(turns_seen)); // [DR-1.0.1 #320]
        EXPECT_EQ(N(k == 8 ? 2 : 0), N(g_otc.ai_state));
    }
    fight_prep = NULL;
}

// DT-23: an enemy north and the key north: without a missile weapon the attack in the box colours
// (B0h, B7h, BFh at the call; 30h, 34h, 3Dh after), the stub's 0 keeping phase 1; with one, "TOO
// CLOSE TO ATTACK WITH MISSLE WEAPON." (0Fh), no attack. No move. [DR-1.0.1 #314] The real
// combat_attack opens the target panel: the colours at the observer during its wait (300 ms), then
// ESC (350 ms) gives 0 (CP_314 §4).
static int16_t colors_at_attack[3];

static void attack_seen(void)
{
    colors_at_attack[0] = g_gui_color_light;
    colors_at_attack[1] = g_gui_color_face;
    colors_at_attack[2] = g_gui_color_dark;
}

static void prep_missile(void) { g_otc.weapon_missile = 1; }

// [DR-1.0.1 #326] The turn after the attack's 0: HERO's still, in phase 1.
static int16_t dt23_order_pos;
static int16_t dt23_phase;

static void dt23_after(void)
{
    dt23_order_pos = g_otc.order_pos;
    dt23_phase = g_otc.phase;
}

UTEST(turn, DT_23_attack)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("dt23", 2));
        figs[1].side = 1;
        figs[1].pos.x = 5;
        figs[1].pos.y = 4;
        memset(colors_at_attack, 0, sizeof colors_at_attack);
        dt23_order_pos = -1;
        dt23_phase = -1;
        if (k == 0) {
            call_at(300, attack_seen);
            key_at(350, 0x1B);
            call_at(450, dt23_after);
        }
        fight_prep = k == 0 ? NULL : prep_missile;
        fight_run(-0x48);
        EXPECT_EQ(N(5), N(figs[0].pos.y));
        if (k == 0) {
            EXPECT_EQ(N(0xB0), N(colors_at_attack[0]));
            EXPECT_EQ(N(0xB7), N(colors_at_attack[1]));
            EXPECT_EQ(N(0xBF), N(colors_at_attack[2]));
            EXPECT_EQ(N(0x30), N(g_gui_color_light));
            EXPECT_EQ(N(0x34), N(g_gui_color_face));
            EXPECT_EQ(N(0x3D), N(g_gui_color_dark));
            EXPECT_EQ(N(1), N(g_otc.phase));
            EXPECT_EQ(N(0), N(dt23_order_pos));
            EXPECT_EQ(N(1), N(dt23_phase));
        } else {
            EXPECT_EQ(N(0), N(colors_at_attack[0]));
            EXPECT_EQ(N(1), N(g_otc.msg_line));
            EXPECT_TRUE(line_is(0, "TOO CLOSE TO ATTACK WITH MISSLE WEAPON.", 0x0F));
        }
    }
    fight_prep = NULL;
}

// DT-24: a missile weapon and a refused step (north blocked): an adjacent enemy with can_attack 1
// disables attack (14h) and clears it; none with 0 enables and sets it; adjacent with 0 and none
// with 1 change nothing; no missile weapon: nothing either.
static int dt24_k;

static void prep_dt24(void)
{
    static const uint8_t missile[5] = {1, 1, 1, 1, 0};
    static const uint8_t can[5] = {1, 0, 0, 1, 1};
    g_otc.weapon_missile = missile[dt24_k];
    g_otc.can_attack = can[dt24_k];
    enable_set(0x14, can[dt24_k] != 0);
}

UTEST(turn, DT_24_adjacent)
{
    const bool enemy[5] = {true, false, true, false, true};
    const int want[5] = {0, 1, 0, 1, 1};
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(scene("dt24", 2));
        at(5, 4)->flags = 0x05;
        if (enemy[k]) {
            figs[1].side = 1;
            figs[1].pos.x = 6;
            figs[1].pos.y = 5;
        }
        dt24_k = k;
        fight_prep = prep_dt24;
        g_otc.adjacent_x = 77;
        g_mouse_present = 1; // [DR-1.0.1 #326] a present mouse hidden once is hidden once after
        g_mouse_hide_count = 1;
        fight_run(-0x48);
        int16_t hidden = g_mouse_hide_count;
        g_mouse_present = 0;
        g_mouse_hide_count = 0;
        EXPECT_EQ(N(1), N(hidden));
        EXPECT_EQ(N(5), N(figs[0].pos.y));
        EXPECT_EQ(N(want[k]), N(g_otc.can_attack));
        EXPECT_EQ(N(want[k]), N(enabled(0x14)));
    }
    fight_prep = NULL;
}

// DT-25: a step in the player's turn onto a disabling condition (0Ah, added at the key's time):
// "HERO, ENTERS A GAS CLOUD AND IS INCAPACITATED." (0Fh), phase 3 then 4; at hp 0 no line, phase
// 4; without it phase 1; a refused step asks no cloud. combat_delay 4000 keeps phase 4 to the quit
// (the message's own wait may outlast the quit's time, so the phase is read after the loop).
// [DR-1.0.1 #313] A 39h cloud on HERO's cell and the one north: each cell's test asks the stub
// char_save_number once (CP_313 §4). [DR-1.0.1 #314] HERO's record holds save_bonus[4] at the
// model's base (the number 0), and each cell's test is counted by its one draw (CP_314 §4).
static int dt25_k;

static void prep_dt25(void)
{
    if (dt25_k < 2) {
        cond_set(g_otc.active, 0, 0x0A);
    }
    if (dt25_k == 1) {
        g_otc.active->hp = 0;
    }
    if (dt25_k == 3) {
        at(5, 4)->flags = 0x05;
    }
}

UTEST(turn, DT_25_gas_step)
{
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("dt25", 1));
        cloud_put(5, 5, 1, 0x39);
        cloud_put(5, 4, 1, 0x39);
        CHARACTER c = rec_of(0, 0);
        c.save_bonus[4] = save_base_c4(c.level);
        ASSERT_TRUE(rec_put(0, 0, &c));
        dt25_k = k;
        g_prefs.combat_delay = 4000;
        fight_prep = prep_dt25;
        brand_srand(&g_rand, 77);
        fight_run(-0x48);
        EXPECT_EQ(N(k < 2 ? 4 : 1), N(g_otc.phase));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(g_otc.msg_line));
        if (k == 0) {
            EXPECT_TRUE(line_is(0, "HERO, ENTERS A GAS CLOUD AND IS INCAPACITATED.", 0x0F));
        }
        EXPECT_EQ(N(m_after(77, k == 3 ? 1 : 2)), N(g_rand.seed));
    }
    fight_prep = NULL;
}

// DT-26: the walk: a step at moves 3 leaves 2; at 1, 0: phase 33h, then in the same pass round + 1,
// moves the captain's, phase 32h; a refused step changes nothing; can_delay, 1Fh and the clouds
// untouched. [DR-1.0.1 #310] The round's end seen by its line (CP_310 §4). [DR-1.0.1 #313] A 39h
// cloud north of the walker: no cell is tested (CP_313 §4). [DR-1.0.1 #314] Seen by no draw
// (CP_314 §4).
UTEST(turn, DT_26_walk_keys)
{
    const uint8_t move[3] = {3, 1, 3};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(scene("dt26", 0));
        walk_scene(move[k]);
        cloud_put(5, 4, 1, 0x39);
        g_otc.round = 2;
        g_otc.can_delay = 9;
        if (k == 2) {
            at(5, 4)->flags = 0x05;
        }
        key_at(150, -0x48);
        call_at(500, quit_now);
        brand_srand(&g_rand, 77);
        combat_loop();
        EXPECT_EQ(N(k == 2 ? 5 : 4), N(g_otc.walker.y));
        EXPECT_EQ(N(k == 0 ? 2 : k == 1 ? 1 : 3), N(g_otc.moves));
        EXPECT_EQ(N(k == 1 ? 3 : 2), N(g_otc.round));
        EXPECT_EQ(N(k == 1 ? 1 : 0), N(g_otc.msg_line)); // [DR-1.0.1 #310]
        if (k == 1) {
            EXPECT_TRUE(line_is(0, "--- NEW ROUND ---", 0x0E));
        }
        EXPECT_EQ(N(0x32), N(g_otc.phase));
        EXPECT_EQ(N(9), N(g_otc.can_delay));
        EXPECT_EQ(N(77), N(g_rand.seed));
        EXPECT_EQ(N(0x39), N(scene_effects[0].kind));
    }
}

// DT-27: the main panel's hotkey 'X' reaches the main button, the walk's 'W' the walk's, the target
// chain's 'T' neither; a left press on the cell north of HERO, off the buttons, moves it north.
// [DR-1.0.1 #310] The buttons are T-4.3's (CP_310 §4): 'X' (14h, ATTACK) calls the stub
// combat_attack; 'W' (28h) ends the walk's turn (33h): round + 1 and the round's end, phase 32h.
// [DR-1.0.1 #314] combat_attack is real: seen by the target panel's colours at the observer, then
// ESC (CP_314 §4).
UTEST(turn, DT_27_panels)
{
    ASSERT_TRUE(scene("dt27a", 1));
    fight_prep = NULL;
    memset(colors_at_attack, 0, sizeof colors_at_attack);
    call_at(300, attack_seen);
    key_at(350, 0x1B);
    fight_run('X');
    EXPECT_EQ(N(0xB0), N(colors_at_attack[0]));
    ASSERT_TRUE(scene("dt27b", 0));
    walk_scene(3);
    g_otc.round = 0;
    key_at(150, 'W');
    call_at(500, quit_now);
    combat_loop();
    EXPECT_EQ(N(1), N(g_otc.round));
    EXPECT_TRUE(line_is(0, "--- NEW ROUND ---", 0x0E));
    EXPECT_EQ(N(0x32), N(g_otc.phase));
    ASSERT_TRUE(scene("dt27c", 1));
    fight_prep = prep_target;
    g_otc.round = 0;
    memset(colors_at_attack, 0, sizeof colors_at_attack);
    call_at(300, attack_seen);
    fight_run('T');
    EXPECT_NE(N(0xB0), N(colors_at_attack[0]));
    EXPECT_EQ(N(0), N(g_otc.round));
    ASSERT_TRUE(scene("dt27d", 1));
    Action *a = act_new(150, A_REC);
    a->type = 3;
    a->code = 1;
    a->x = (int16_t)(8 + (5 - VIEW_X) * 24 + 12);
    a->y = (int16_t)(7 + (4 - VIEW_Y) * 24 + 12);
    call_at(500, quit_now);
    fight_prep = NULL;
    combat_loop();
    EXPECT_EQ(N(5), N(figs[0].pos.x));
    EXPECT_EQ(N(4), N(figs[0].pos.y));
}

// DT-28: quit by the observer: the loop returns after the poll with over 0; quit set by the
// computer's turn: that pass's redraw, over 1, no further pass; over set by the main button on a
// key: no key handling, back at the top.
// [DR-1.0.1 #320] The computer's turn is the real one, on a 39h cloud: quit and the view's mark are
// set at its start, in its line's wait, inside the pass (CP_320 D-13).
static void ai_quits(void)
{
    g_otc.quit = 1;
    tgt->bits[7 * SW + 8] = 0xEE;
}

static void main_overs(void) { g_otc.over = 1; }

// [DR-1.0.1 #314] The target panel's wait: its colours seen and over set (CP_314 §4).
static void attack_overs(void)
{
    attack_seen();
    main_overs();
}

UTEST(turn, DT_28_quit_over)
{
    ASSERT_TRUE(scene("dt28a", 1));
    call_at(30, quit_now);
    combat_loop();
    EXPECT_EQ(N(0), N(g_otc.over));
    ASSERT_TRUE(scene("dt28b", 1));
    CHARACTER c = rec_of(0, 0);
    c.ai = 1;
    ASSERT_TRUE(rec_put(0, 0, &c));
    clouds_on(1); // [DR-1.0.1 #320]
    turn_fn = ai_quits;
    combat_loop();
    EXPECT_EQ(N(1), N(g_otc.over));
    EXPECT_EQ(N(1), N(turns_seen));
    EXPECT_NE(N(0xEE), N(cell_pixel(VIEW_X, VIEW_Y)));
    ASSERT_TRUE(scene("dt28c", 1));
    // [DR-1.0.1 #314] ATTACK's target panel (CP_314 §4).
    memset(colors_at_attack, 0, sizeof colors_at_attack);
    call_at(300, attack_overs);
    key_at(350, 0x1B);
    key_at(150, 'X');
    combat_loop();
    EXPECT_EQ(N(1), N(g_otc.over));
    EXPECT_EQ(N(0xB0), N(colors_at_attack[0]));
    EXPECT_EQ(N(5), N(figs[0].pos.y));
}

// DT-29: the redraw: a player's fight draws the figures (figure 1 at (3, 3), its icon's first
// pixel) and frames the active cell in F0h; a walk draws the walker's icon and no figure.
UTEST(turn, DT_29_redraw)
{
    ASSERT_TRUE(scene("dt29a", 2));
    figs[1].pos.x = 3;
    figs[1].pos.y = 3;
    call_at(300, quit_now);
    combat_loop();
    EXPECT_EQ(N(40 * 1 + 1), N(cell_pixel(3, 3)));
    int x1 = (5 - VIEW_X) * 24 + 8;
    int y1 = (5 - VIEW_Y) * 24 + 7;
    EXPECT_EQ(N(0xF0), N(tgt->bits[y1 * SW + x1 + 10]));
    EXPECT_EQ(N(0xF0), N(tgt->bits[(y1 + 24) * SW + x1 + 10]));
    ASSERT_TRUE(scene("dt29b", 1));
    walk_scene(3);
    figs[0].pos.x = 4;
    figs[0].pos.y = 4;
    call_at(300, quit_now);
    combat_loop();
    EXPECT_EQ(N(40 * WALKER_ICON + 1), N(cell_pixel(5, 5)));
    EXPECT_EQ(N(200), N(cell_pixel(4, 4)));
}

// DT-30: a walk from the start (no figure) whose phase is set to 3 (as the locked door's box sets
// it) [DR-1.0.1 #310] three times by the observer: each time 3, 4, 5, order_pos 1, phase 6, round
// + 1, the round's end and its recount's switch, the walk's own round (GD-1.0.1 PD-88; CP_310 §4):
// phase 32h, order_pos figure_count (0), the walk's panel, the walker and the captain kept, never
// phase 0; no draw.
static void dt30_walk(void) { g_otc.phase = 3; }

static bool dt30_phase_0;

static void dt30_tick(void)
{
    dt30_phase_0 = dt30_phase_0 || g_otc.phase == 0;
    pass_tick();
}

UTEST(turn, DT_30_walk_rounds)
{
    ASSERT_TRUE(scene("dt30", 0));
    walk_scene(3);
    g_otc.round = 0;
    dt30_phase_0 = false;
    timer_set_tick_handler(dt30_tick);
    call_at(150, dt30_walk);
    call_at(300, dt30_walk);
    call_at(450, dt30_walk);
    call_at(600, quit_now);
    uint32_t seed = g_rand.seed;
    combat_loop();
    EXPECT_EQ(N(3), N(g_otc.round));
    EXPECT_EQ(N(3), N(g_otc.msg_line));
    for (int k = 0; k < 3; k++) {
        EXPECT_TRUE(line_is(k, "--- NEW ROUND ---", 0x0E));
    }
    EXPECT_EQ(N(0), N(g_otc.order_pos));
    EXPECT_EQ(N(0x32), N(g_otc.phase));
    EXPECT_FALSE(dt30_phase_0);
    EXPECT_TRUE(g_otc.panel == g_otc.walk_buttons);
    EXPECT_TRUE(g_otc.active == &g_party.crew[0]);
    EXPECT_TRUE(g_otc.active_pos == &g_otc.walker);
    EXPECT_EQ(N(5), N(g_otc.walker.x));
    EXPECT_EQ(N(seed), N(g_rand.seed));
}

// ------------------------------------------------------- DT-31-DT-33: the computer's whole turn

// [DR-1.0.1 #320] The computer's record k of side 1 with one natural attack (CP_314 C-2: slot 0,
// chance 100, flags_a 2: one blow, "ATTACKS", no range test), so that ai_weapon_choose, with the
// scene's empty block, gives natural_attack_item's CLAW, a melee weapon (type 0Ah, range 1), and
// the decision action 5, tactic 0 (CP_320 C-3); and ours, record k of side 0, at hp 0, the target
// the blow finds dead (figure_target_member's three picks, no more: CP_314 §4's AC-6).
static bool clawed(int k_enemy, int k_ours)
{
    CHARACTER e = rec_of(1, k_enemy);
    e.attack_count = 1;
    e.attacks[0].chance = 100;
    e.attacks[0].flags_a = 2;
    CHARACTER o = rec_of(0, k_ours);
    o.hp = 0;
    return rec_put(1, k_enemy, &e) && rec_put(0, k_ours, &o);
}

// DT-31: combat_loop with a computer (figure 0, E0) next to ours (figure 1, M1, north of it, at hp
// 0), the natural CLAW, a fixed stream: its whole turn, the real ai_turn's states 0, 3, 1, 2, 5, 1,
// 2, 6 (no step: the enemy adjacent), the attack's line "THE E0 ATTACKS AND MISSES." (0Fh) and its
// 4 draws (the chance, the three picks: ai_move_plan's goal is the adjacent enemy, no draw), phase
// 5, then the next turn begun: the report's recount leaves figure 1 unable, so it is figure 2's
// (M2, ours, at (1, 10)): order_pos 2, the player's, phase 1, ai_state 0 (CP_320 §4).
UTEST(turn, DT_31_whole_turn)
{
    ASSERT_TRUE(scene("dt31", 3));
    figs[0].side = 1;
    figs[1].pos.x = 5;
    figs[1].pos.y = 4;
    ASSERT_TRUE(clawed(0, 1));
    brand_srand(&g_rand, 77);
    call_at(1500, quit_now);
    combat_loop();
    EXPECT_EQ(N(1), N(g_otc.msg_line));
    EXPECT_TRUE(line_is(0, "THE E0 ATTACKS AND MISSES.", 0x0F));
    EXPECT_EQ(N(m_after(77, 4)), N(g_rand.seed));
    EXPECT_EQ(N(5), N(g_otc.ai_action));
    EXPECT_EQ(N(0), N(g_otc.ai_tactic));
    EXPECT_EQ(N(0), N(g_otc.ai_state));
    EXPECT_EQ(N(0), N(figs[1].able));
    EXPECT_EQ(N(2), N(g_otc.order_pos));
    EXPECT_EQ(N(1), N(g_otc.phase));
    EXPECT_STREQ("M2", g_otc.active->name);
    EXPECT_EQ(N(5), N(figs[0].pos.x));
    EXPECT_EQ(N(5), N(figs[0].pos.y));
}

// DT-32: combat_guards_react with DT-14's guards, E1 next to ours with no cloud: its whole turn
// inside the guards' loop, the clock moved by each redraw's retrace (no poll): the guard's line
// (B0h), the attack's "THE E1 ATTACKS AND MISSES." (0Fh) on HERO at hp 0 and its 4 draws, the loop
// ended at phase 5, ai_state 0, order_pos restored (CP_320 §4).
UTEST(turn, DT_32_guard_turn)
{
    ASSERT_TRUE(scene("dt32", 5));
    guards_scene();
    ASSERT_TRUE(clawed(1, 0));
    brand_srand(&g_rand, 77);
    combat_guards_react();
    EXPECT_EQ(N(2), N(g_otc.msg_line));
    EXPECT_TRUE(line_is(0, "E1, WHO WAS GUARDING, ATTACKS.", 0xB0));
    EXPECT_TRUE(line_is(1, "THE E1 ATTACKS AND MISSES.", 0x0F));
    EXPECT_EQ(N(m_after(77, 4)), N(g_rand.seed));
    EXPECT_EQ(N(5), N(g_otc.phase));
    EXPECT_EQ(N(0), N(g_otc.ai_state));
    EXPECT_EQ(N(2), N(g_otc.order_pos));
}

// DT-33: GD-1.0.1 PD-15 (TA-1.0.1.10 AD-22) at phase 4, TA-1.0.1.10 §10's cases, after DT-18's
// asleep player's turn (CP_320 D-13, §4). after_fn pins g_timer_ticks: at the pass that starts in
// phase 3 (the store's) to the row's T; at each later pass that starts in phase 4 to the row's next
// listed value, past the list the clock runs free; each pass that starts in phase 4 keeps its
// ticks. The next turn (figure 1's, on its cloud) is seen by turn_watch: phase 5 was reached, and
// the loop quits. (a) T 65500, d 35 (end 65535), passes 65535 and 0: phase 4 after 65535, 5 at 0;
// (b) T 65535, d 0 (end = start), a pass at 0: phase 4 after T's own pass, 5 at 0; (c) T 65498, d
// 35 (end 65533, skipped), passes 65533 and 1: 4 after 65533, 5 at 1; (d) T 65530, d 35 (end 29)
// and (e) T 65501, d 35 (end 0), wrapped ends: phase 5 in T's own pass, no pass in phase 4 (the
// original's); (f) T 1000, d 35, passes 1035 and 1036: 4 after 1035, 5 at 1036.
static uint16_t dt33_t;
static uint16_t dt33_pins[2];
static int dt33_pin_n, dt33_pin_i;
static bool dt33_stored;
static uint16_t dt33_seen[8];
static int dt33_seen_n;
static int16_t dt33_order_pos;

static void dt33_pin(void)
{
    if (g_otc.phase == 3 && !dt33_stored) {
        dt33_stored = true;
        g_timer_ticks = dt33_t;
    } else if (g_otc.phase == 4) {
        if (dt33_pin_i < dt33_pin_n) {
            g_timer_ticks = dt33_pins[dt33_pin_i++];
        }
        if (dt33_seen_n < (int)COUNT(dt33_seen)) {
            dt33_seen[dt33_seen_n] = g_timer_ticks;
        }
        dt33_seen_n++;
    }
}

static void dt33_turn(void)
{
    dt33_order_pos = g_otc.order_pos;
    g_otc.quit = 1;
}

UTEST(turn, DT_33_pause_wrap)
{
    const uint16_t t[6] = {65500, 65535, 65498, 65530, 65501, 1000};
    const int16_t delay[6] = {140, 0, 140, 140, 140, 140};
    const uint16_t pins[6][2] = {{65535, 0}, {0, 0}, {65533, 1}, {0, 0}, {0, 0}, {1035, 1036}};
    const int pin_n[6] = {2, 1, 2, 0, 0, 2};
    for (int k = 0; k < 6; k++) {
        ASSERT_TRUE(asleep_scene("dt33"));
        g_prefs.combat_delay = delay[k];
        dt33_t = t[k];
        dt33_pins[0] = pins[k][0];
        dt33_pins[1] = pins[k][1];
        dt33_pin_n = pin_n[k];
        dt33_pin_i = 0;
        dt33_stored = false;
        dt33_seen_n = 0;
        dt33_order_pos = -1;
        after_fn = dt33_pin;
        turn_fn = dt33_turn;
        call_at(3000, quit_now);
        combat_loop();
        uint16_t d = (uint16_t)(delay[k] >> 2);
        EXPECT_EQ(N(t[k]), N(g_otc.pause_start));
        EXPECT_EQ(N((uint16_t)(t[k] + d)), N(g_otc.pause_until));
        EXPECT_EQ(N(1), N(dt33_order_pos));
        EXPECT_EQ(N(1), N(turns_seen));
        EXPECT_TRUE(line_is(1, "THE E1 IS INCAPACITATED.", 0x0F));
        EXPECT_EQ(N(pin_n[k]), N(dt33_seen_n));
        for (int i = 0; i < pin_n[k] && i < dt33_seen_n; i++) {
            EXPECT_EQ(N(pins[k][i]), N(dt33_seen[i]));
        }
    }
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_turn: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
