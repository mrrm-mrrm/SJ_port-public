// [DR-1.0.1 #313] deck.items (TA-1.0.1.10 §4.1, §4.7, §4.11, §8, AD-4, AD-12; GD-1.0.1 RL-1, RL-5,
// §13 lines 512, 515, 518, 538; coding plan CP_313 §4): game/deck's weapon, ammunition, natural
// attacks, defence, conditions and map effects, combat_item_read, figure_target_member,
// ammo_fits_weapon, combat_weapon_get, natural_attack_item, combat_defend, char_condition_tick,
// char_condition_duration, char_condition_add, combat_effect_add, combat_effect_remove and
// combat_effect_at (SJ_decomp src/otc/OVL15.c; docs/game/otc-attacks.md "The weapon",
// "Conditions and map effects", "Quirks (P5.64)").
//
// The fixture is test_round.c's scene: the program images ([maintenance #389] no hook), a
// scratch folder of the test's own with BOARD.CRW (record 0 "HERO", the others "M<k>") and
// OPCREW.CRW ("E<k>") opened 'c', virtual time on the fixed clock with combat_tick_handler and a
// time observer putting the boxes' answers as ring records, a 320 x 200 buffer, a 13 x 13 level of
// visible floor and the main buttons; the boxes are seen by their EV_MESSAGE_BOX events. A scratch
// ITEMS.ITM of 64 records (record j with id j) and a 44h-byte tail sits in the installation. The
// rule rows run on a local OtcState, g_otc's bytes and g_rand compared before and after. The
// expected values come from the test's own models: the coding plan's rules (CP_313 C-2) and
// Borland's generator (s * 015A4E35h + 1, the draw (s >> 16) & 7FFFh); nothing expected is
// computed by src/game/deck.
//
// Built a second time with DECK_ITEMS_EXITS as test_deck_items_exits, whose items_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each
// writes "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture).
// main refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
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
#include "game/deck/deck.h"
#include "game/shared/shared.h"
#include "game/world/world.h"
#include "host/host.h"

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

// The screen, the level, a tile, the time unit, the crew files, figures_max with no crew counts,
// the icon library, the view's place of cell (x, y), a deck map's slot table, header and cell.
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
    VIEW_Y = 2,
    DNG_TABLE = 256 * 4,
    DNG_HEADER = 22,
    DNG_CELL = 3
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

static Action acts[24];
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

// each_fn runs at every observer call.
static void (*each_fn)(void);

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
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
static CHARACTER hero;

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

#ifndef DECK_ITEMS_EXITS
// The message boxes the cases see (gui_message_box's events), the last one's text.
static int box_n;
static char box_text[260];

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX) {
        box_n++;
        snprintf(box_text, sizeof box_text, "%s", ev->text != NULL ? ev->text : "");
    }
}
#endif

// The scene: start(leaf); the target (no erase buffer) current and cleared; the font; the level of
// visible floor (tile 0, flags 4, area 1); the tile, icon and BWOOD images; the view; the crew
// files opened; OPOH.MSH; the three chains, the panel the main one; the figures' block zeroed and
// nfig figures (figure 0 at (5, 5), figure i > 0 at (1 + (i - 1) % 10, 10 + (i - 1) / 10)), the
// order entry i figure i, order_pos 0, the active figure 0's position with no active record; phase
// 1; the walker on (5, 5); g_party's records zeroed; combat_delay 0, no sound, music, bars or
// button animations; virtual time from 0 with the observer and combat_tick_handler.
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
    static const int16_t main_ids[7] = {0x14, 0x17, 0x1A, 0x1B, 0x1E, 0x1F, 0x20};
    static const int16_t walk_ids[1] = {0x28};
    static const int16_t parley_ids[6] = {0x14, 0x15, 0x16, 0x17, 0x18, 0x19};
    g_otc.main_buttons = chain_make(main_ids, 7, 100, "XKABCDE");
    g_otc.walk_buttons = chain_make(walk_ids, 1, 0x67, "W");
    g_otc.parley_buttons = chain_make(parley_ids, 6, 0x65, "PQRSTU");
    g_otc.panel = g_otc.main_buttons;
    figs = mem_alloc("test figures", FMAX * sizeof(FIGURE));
    order = mem_alloc("test order", FMAX * sizeof(COMBAT_ORDER));
    if (figs == NULL || order == NULL) {
        return false;
    }
    memset(figs, 0, FMAX * sizeof(FIGURE));
    memset(order, 0, FMAX * sizeof(COMBAT_ORDER));
    for (int i = 0; i < nfig; i++) {
        fig_put(i, i == 0 ? 5 : 1 + (i - 1) % 10, i == 0 ? 5 : 10 + (i - 1) / 10);
        order[i].figure = (uint8_t)i;
    }
    g_otc.figures = figs;
    g_otc.init_order = order;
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
    memset(g_party.crew, 0, sizeof g_party.crew);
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
    g_prefs.button_anims = 0;
    acts_n = 0;
    each_fn = NULL;
#ifndef DECK_ITEMS_EXITS
    box_n = 0;
    box_text[0] = '\0';
    static bool subscribed;
    if (!subscribed) {
        events_subscribe(on_event, NULL);
        subscribed = true;
    }
#endif
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
    timer_set_tick_handler(combat_tick_handler);
    return true;
}

// A local state for the rule rows.
static OtcState ls;

#ifdef DECK_ITEMS_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// ls on the scene with a block of max effects from the store, each used (kind 39h), count n.
static void exit_effects(int max, int n)
{
    ls = g_otc;
    ls.effects = mem_alloc("test effects", (uint32_t)((size_t)max * sizeof(COMBAT_EFFECT)));
    if (ls.effects == NULL) {
        exit(98);
    }
    for (int i = 0; i < max; i++) {
        ls.effects[i] = (COMBAT_EFFECT){1, 1, 0x39, 1, 0};
    }
    ls.effect_max = (int16_t)max;
    ls.effect_count = (int16_t)n;
}

// ITX-1: the growth's allocation fails: error_exit(432h).
UTEST(items_exit, ITX_1_grow_fails)
{
    (void)utest_result;
    if (!scene("itx1", 1)) {
        exit(98);
    }
    exit_effects(100, 99);
    mem_test_fail_alloc(1);
    marker("ITX-1");
    combat_effect_add(&ls, 2, 3, 0x39, 4);
    returned();
}

// ITX-2: the count at the table's max.
UTEST(items_exit, ITX_2_add_full)
{
    (void)utest_result;
    if (!scene("itx2", 1)) {
        exit(98);
    }
    exit_effects(100, 100);
    marker("ITX-2");
    combat_effect_add(&ls, 2, 3, 0x39, 4);
    returned();
}

// ITX-3: AD-12 (f): max 9313, so (max + 50) x 7 passes FFFFh.
UTEST(items_exit, ITX_3_add_size)
{
    (void)utest_result;
    if (!scene("itx3", 1)) {
        exit(98);
    }
    exit_effects(9313, 9312);
    marker("ITX-3");
    combat_effect_add(&ls, 2, 3, 0x39, 4);
    returned();
}

// ITX-4: the count past the max.
UTEST(items_exit, ITX_4_at_count)
{
    (void)utest_result;
    if (!scene("itx4", 1)) {
        exit(98);
    }
    exit_effects(100, 100);
    ls.effect_count = 101;
    marker("ITX-4");
    (void)combat_effect_at(&ls, 2, 3, 0, 0x39);
    returned();
}

// ITX-5: no table with a count of 1.
UTEST(items_exit, ITX_5_remove_null)
{
    (void)utest_result;
    if (!scene("itx5", 1)) {
        exit(98);
    }
    ls = g_otc;
    ls.effects = NULL;
    ls.effect_count = 1;
    ls.effect_max = 100;
    marker("ITX-5");
    combat_effect_remove(&ls, 2, 3, 0, 0x39);
    returned();
}

// ITX-6: a figure of no members.
UTEST(items_exit, ITX_6_no_members)
{
    (void)utest_result;
    if (!scene("itx6", 1)) {
        exit(98);
    }
    CHARACTER c = rec_of(0, 1);
    if (!rec_put(0, 1, &c)) {
        exit(98);
    }
    figs[0].members = 0;
    int16_t m = 0;
    BorlandRand rng;
    brand_srand(&rng, 1);
    marker("ITX-6");
    (void)figure_target_member(&g_otc, &figs[0], &m, &rng);
    returned();
}

// The weapon's exits: the hero the computer's active one, one record per side, both blocks empty.
static COMBAT_ITEM exit_block[16];
static COMBAT_ITEM *exit_lists[1] = {exit_block};

static void exit_weapon_scene(const char *leaf)
{
    if (!scene(leaf, 1)) {
        exit(98);
    }
    g_otc.active = &hero;
    g_otc.crew_count = 1;
    g_otc.enemy_count = 1;
    g_otc.crew_items = exit_lists;
    g_otc.enemy_items = exit_lists;
}

// ITX-7: the item lists NULL.
UTEST(items_exit, ITX_7_lists_null)
{
    (void)utest_result;
    exit_weapon_scene("itx7");
    g_otc.crew_items = NULL;
    ITEM w;
    COMBAT_ITEM *slot = NULL;
    marker("ITX-7");
    (void)combat_weapon_get(&figs[0], &hero, &w, &slot, 0);
    returned();
}

// ITX-8: first at the side's count.
UTEST(items_exit, ITX_8_first_count)
{
    (void)utest_result;
    exit_weapon_scene("itx8");
    figs[0].first = 1;
    ITEM w;
    COMBAT_ITEM *slot = NULL;
    marker("ITX-8");
    (void)combat_weapon_get(&figs[0], &hero, &w, &slot, 0);
    returned();
}

// ITX-9: attack_count 4.
UTEST(items_exit, ITX_9_attack_count)
{
    (void)utest_result;
    exit_weapon_scene("itx9");
    hero.attack_count = 4;
    ITEM w;
    COMBAT_ITEM *slot = NULL;
    marker("ITX-9");
    (void)combat_weapon_get(&figs[0], &hero, &w, &slot, 0);
    returned();
}

// ITX-10: the natural attack's slot 3.
UTEST(items_exit, ITX_10_claw_slot)
{
    (void)utest_result;
    if (!scene("itx10", 1)) {
        exit(98);
    }
    ITEM w;
    marker("ITX-10");
    natural_attack_item(&w, &hero, 3);
    returned();
}

// ITX-11: DEFEND with order_pos at figures_max (20).
UTEST(items_exit, ITX_11_defend_pos)
{
    (void)utest_result;
    if (!scene("itx11", 1)) {
        exit(98);
    }
    ls = g_otc;
    ls.order_pos = FMAX;
    marker("ITX-11");
    combat_defend(&ls);
    returned();
}

// ITX-12: DEFEND with the order's figure byte at figures_max.
UTEST(items_exit, ITX_12_defend_figure)
{
    (void)utest_result;
    if (!scene("itx12", 1)) {
        exit(98);
    }
    ls = g_otc;
    order[0].figure = FMAX;
    marker("ITX-12");
    combat_defend(&ls);
    returned();
}

#else

// ------------------------------------------------------------------------------ the items

// ITEMS.ITM (CP_313 §4): 64 records, record j with id j, weight 7j + 3 and name "I<j>", type 0;
// then a 44h-byte tail (C0h + i). The weapons and the others as the plan names them.
enum {
    ITEMS_N = 64,
    TAIL = 0x44,
    ID_SWORD = 5,
    ID_AXE = 6,
    ID_BOW = 7,
    ID_XBOW = 8,
    ID_SLING = 9,
    ID_DART = 11,
    ID_PLATE = 12,
    ID_SHIELD = 13,
    ID_RING = 14,
    ID_POTION = 15,
    ID_ARROWS = 60,
    ID_BOLTS = 61,
    ID_STONES = 62
};

static uint8_t items_bytes[ITEMS_N * ITEM_SIZE + TAIL];

static void item_model(int j, ITEM *it)
{
    memset(it, 0, sizeof *it);
    it->id = (int16_t)j;
    it->weight = (uint16_t)(7 * j + 3);
    snprintf(it->name, sizeof it->name, "I%d", j);
    const DICE d8 = {8, 1, 0};
    const DICE d6 = {6, 1, 0};
    switch (j) {
    case ID_SWORD:
        it->type = 0x0A;
        it->damage_l = d8;
        it->damage_sm = d6;
        it->attacks = 1;
        it->range[0] = 1;
        snprintf(it->name, sizeof it->name, "SWORD +1");
        snprintf(it->generic_name, sizeof it->generic_name, "SWORD");
        break;
    case ID_AXE:
        it->type = 0x0A;
        it->damage_l = d8;
        it->damage_sm = d8;
        it->attacks = 1;
        snprintf(it->generic_name, sizeof it->generic_name, "AXE");
        break;
    case ID_BOW:
    case ID_XBOW:
    case ID_SLING:
    case ID_DART:
        it->type = 0x0A;
        it->use = (uint8_t)(j == ID_BOW ? 0x41 : j == ID_XBOW ? 0x81 : j == ID_SLING ? 0x21 : 0x01);
        it->attacks = (uint8_t)(j == ID_BOW ? 2 : 1);
        snprintf(it->generic_name, sizeof it->generic_name, "%s",
                 j == ID_BOW     ? "BOW"
                 : j == ID_XBOW  ? "XBOW"
                 : j == ID_SLING ? "SLING"
                                 : "DART");
        break;
    case ID_PLATE:
        it->type = 9;
        break;
    case ID_SHIELD:
        it->type = 0x0F;
        break;
    case ID_RING:
        it->type = 2;
        break;
    case ID_POTION:
        it->type = 0x0E;
        break;
    case ID_ARROWS:
    case ID_BOLTS:
    case ID_STONES:
        it->type = 0x0B;
        break;
    default:
        break;
    }
}

// The file in the installation, opened 'c'.
static FILEOBJ *items_open(void)
{
    for (int j = 0; j < ITEMS_N; j++) {
        ITEM it;
        item_model(j, &it);
        world_item_write(&it, items_bytes + (size_t)j * ITEM_SIZE);
    }
    for (int i = 0; i < TAIL; i++) {
        items_bytes[ITEMS_N * ITEM_SIZE + i] = (uint8_t)(0xC0 + i);
    }
    if (!inst_put("ITEMS.ITM", items_bytes, sizeof items_bytes) ||
        !content_set_installation(game)) {
        return NULL;
    }
    return file_open("items.itm", "c");
}

// ------------------------------------------------------------------------------ the rule state

static uint8_t g_before[sizeof(OtcState)];
static uint32_t rand_before;

// g_otc's bytes and g_rand kept for rule_kept; the log emptied.
static void rule_begin(void)
{
    memcpy(g_before, &g_otc, sizeof g_otc);
    rand_before = g_rand.seed;
}

static bool rule_kept(void)
{
    return memcmp(g_before, &g_otc, sizeof g_otc) == 0 && g_rand.seed == rand_before;
}

// ------------------------------------------------------------------------------ the helpers

static Action *act_at_ns(uint64_t at, ActionKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Action *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = at;
    a->kind = kind;
    return a;
}

// A key ms milliseconds after now.
static void key_in(int ms, int16_t code)
{
    Action *a = act_at_ns(host_time_ns() + (uint64_t)ms * MS, A_REC);
    a->type = 6;
    a->code = code;
}

static int16_t m_draw(uint32_t *s)
{
    *s = *s * 0x015A4E35u + 1u;
    return (int16_t)((*s >> 16) & 0x7FFF);
}

static uint32_t m_after(uint32_t seed, int n)
{
    for (int i = 0; i < n; i++) {
        (void)m_draw(&seed);
    }
    return seed;
}

// Condition slot k of c: code, duration.
static void cond_put(CHARACTER *c, int k, uint8_t code, uint8_t duration)
{
    c->conditions[k].code = code;
    c->conditions[k].duration = duration;
}

// Record k of side's file through the open handle.
static CHARACTER rec_get(int side, int k)
{
    uint8_t rec[REC];
    memset(rec, 0, sizeof rec);
    FILEOBJ *f = side == 0 ? g_otc.board_file : g_otc.opcrew_file;
    int32_t at_byte = (int32_t)k * REC + (side == 0 ? 0 : 2);
    if (file_seek(f, at_byte, 0) != 0 || file_read(f, rec, REC) != REC) {
        exit(98);
    }
    CHARACTER c;
    world_character_read(rec, &c);
    return c;
}

// ------------------------------------------------------------------------------ IT-1: the read

// IT-1: ids 7, 63 (the last whole record), 64 (the tail), 65 (past the end), and no file, each over
// an item filled with a marker: 0 and the record's bytes; 1 with the tail's 44h bytes then the
// marker's; 1 and the marker's (twice). g_otc and g_rand untouched.
UTEST(items, IT_1_read)
{
    ASSERT_TRUE(scene("it1", 1));
    memset(&ls, 0, sizeof ls);
    ls.items_file = items_open();
    ASSERT_TRUE(ls.items_file != NULL);
    uint8_t mark[ITEM_SIZE];
    for (int i = 0; i < ITEM_SIZE; i++) {
        mark[i] = (uint8_t)(0x5A ^ (i * 3));
    }
    const int16_t ids[5] = {7, 63, 64, 65, 7};
    for (int k = 0; k < 5; k++) {
        ITEM it;
        world_item_read(mark, &it);
        uint8_t pre[ITEM_SIZE];
        world_item_write(&it, pre);
        FILEOBJ *f = ls.items_file;
        if (k == 4) {
            ls.items_file = NULL;
        }
        rule_begin();
        int16_t r = combat_item_read(&ls, ids[k], &it);
        EXPECT_TRUE(rule_kept());
        ls.items_file = f;
        EXPECT_EQ(N(k < 2 ? 0 : 1), N(r));
        uint8_t out[ITEM_SIZE];
        world_item_write(&it, out);
        int bad = 0;
        for (int i = 0; i < ITEM_SIZE; i++) {
            uint8_t want = pre[i];
            if (k < 2) {
                want = items_bytes[(size_t)ids[k] * ITEM_SIZE + (size_t)i];
            } else if (k == 2 && i < TAIL) {
                want = items_bytes[ITEMS_N * ITEM_SIZE + i];
            }
            bad += out[i] != want ? 1 : 0;
        }
        EXPECT_EQ(N(0), N(bad));
        if (k == 0) {
            EXPECT_EQ(N(7), N(it.id));
            EXPECT_EQ(N(0x0A), N(it.type));
            EXPECT_EQ(N(0x41), N(it.use));
            EXPECT_EQ(N(2), N(it.attacks));
            EXPECT_EQ(N(52), N(it.weight));
            EXPECT_STREQ("BOW", it.generic_name);
        }
    }
    file_close(ls.items_file);
}

// ------------------------------------------------------------------------------ IT-2: the member

// The members' hp as records first + k of BOARD.CRW.
static bool members_put(int first, const int16_t *hp, int n)
{
    for (int k = 0; k < n; k++) {
        CHARACTER c = rec_of(0, first + k);
        c.hp = hp[k];
        if (!rec_put(0, first + k, &c)) {
            return false;
        }
    }
    return true;
}

// A seed whose first n picks (rand x members / 8000h) each lie in allowed[i] (a bit per member).
static uint16_t picks_seed(int members, const unsigned *allowed, int n)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        uint32_t m = s;
        bool ok = true;
        for (int i = 0; ok && i < n; i++) {
            int p = (int32_t)m_draw(&m) * members / 0x8000;
            ok = ((allowed[i] >> p) & 1u) != 0;
        }
        if (ok) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

// IT-2: figure 0 (first 1) of 3 members hp 5/0/7: a first pick of 0 gives member 0 after one draw;
// picks 1 then 2 give 2 after two; hp 0/1/0 with picks 0, 0, 1: 1 (hp 1 taken) after three; hp
// 0/0/4 with 9 picks of 0 or 1: the walk's 2 after 9; hp 0/0/0: NULL, 0, 9; one member hp 0:
// NULL after 3; two members hp 0/5 with 6 picks of 0: the walk's 1 after exactly 6. Every other
// record freed.
UTEST(items, IT_2_target_member)
{
    typedef struct Row {
        int members;
        int16_t hp[3];
        unsigned allowed[9];
        int n, want, draws;
    } Row;
    const Row rows[7] = {
        {3, {5, 0, 7}, {1}, 1, 0, 1},
        {3, {5, 0, 7}, {2, 4}, 2, 2, 2},
        {3, {0, 1, 0}, {1, 1, 2}, 3, 1, 3},
        {3, {0, 0, 4}, {3, 3, 3, 3, 3, 3, 3, 3, 3}, 9, 2, 9},
        {3, {0, 0, 0}, {7}, 1, -1, 9},
        {1, {0}, {1}, 1, -1, 3},
        {2, {0, 5}, {1, 1, 1, 1, 1, 1}, 6, 1, 6},
    };
    for (int k = 0; k < 7; k++) {
        const Row *w = &rows[k];
        ASSERT_TRUE(scene("it2", 1));
        ASSERT_TRUE(members_put(1, w->hp, w->members));
        ls = g_otc;
        figs[0].first = 1;
        figs[0].members = (uint8_t)w->members;
        uint16_t seed = picks_seed(w->members, w->allowed, w->n);
        BorlandRand rng;
        brand_srand(&rng, seed);
        int16_t m = 77;
        size_t live = mem_test_live();
        rule_begin();
        CHARACTER *c = figure_target_member(&ls, &figs[0], &m, &rng);
        EXPECT_TRUE(rule_kept());
        EXPECT_EQ(N(m_after(seed, w->draws)), N(rng.seed));
        EXPECT_EQ(N(w->want < 0 ? 0 : w->want), N(m));
        EXPECT_EQ(N(live + (w->want < 0 ? 0 : 1)), N(mem_test_live()));
        if (w->want < 0) {
            EXPECT_TRUE(c == NULL);
        } else {
            ASSERT_TRUE(c != NULL);
            char name[8];
            snprintf(name, sizeof name, "M%d", 1 + w->want);
            EXPECT_STREQ(name, c->name);
            EXPECT_EQ(N(w->hp[w->want]), N(c->hp));
            mem_free(c, NULL);
        }
    }
}

// ------------------------------------------------------------------------------ IT-3: ammunition

// IT-3: a DART takes darts only; use 20h stones, 40h arrows, 80h bolts; 20h | 40h the stones'
// rule; a DART with 40h the dart's; use 0 none.
UTEST(items, IT_3_ammo_fits)
{
    typedef struct Row {
        int16_t weapon_id;
        uint8_t use;
        int16_t ammo_id;
        int16_t want;
    } Row;
    const Row rows[15] = {
        {ID_DART, 1, 0x0B, 1}, {ID_DART, 1, 0x3C, 0},    {9, 0x20, 0x3E, 1}, {9, 0x20, 0x3C, 0},
        {7, 0x40, 0x3C, 1},    {7, 0x40, 0x3D, 0},       {8, 0x80, 0x3D, 1}, {8, 0x80, 0x3C, 0},
        {9, 0x60, 0x3C, 0},    {ID_DART, 0x40, 0x3C, 0}, {5, 0, 0x3C, 0},    {5, 0, 0x3D, 0},
        {5, 0, 0x3E, 0},       {9, 0x60, 0x3E, 1},       {8, 0xC0, 0x3C, 1},
    };
    for (int k = 0; k < 15; k++) {
        ITEM w;
        ITEM a;
        memset(&w, 0, sizeof w);
        memset(&a, 0, sizeof a);
        w.id = rows[k].weapon_id;
        w.use = rows[k].use;
        a.id = rows[k].ammo_id;
        EXPECT_EQ(N(rows[k].want), N(ammo_fits_weapon(&w, &a)));
    }
}

// ------------------------------------------------------------------------------ the weapon

static COMBAT_ITEM blk[3][16];
static COMBAT_ITEM *crew_l[1] = {blk[0]};
static COMBAT_ITEM *enemy_l[3] = {blk[1], blk[1], blk[2]};

// The weapon's scene: 2 figures, figure 1 the enemy's at (1, 10), the hero the active one of ai;
// one crew record, three enemy records, the blocks emptied, ITEMS.ITM g_otc's.
static bool weapon_scene(const char *leaf, uint8_t ai)
{
    if (!scene(leaf, 2)) {
        return false;
    }
    figs[1].side = 1;
    hero.ai = ai;
    g_otc.active = &hero;
    g_otc.crew_count = 1;
    g_otc.enemy_count = 3;
    g_otc.crew_items = crew_l;
    g_otc.enemy_items = enemy_l;
    memset(blk, 0, sizeof blk);
    g_otc.items_file = items_open();
    return g_otc.items_file != NULL;
}

static void weapon_close(void)
{
    file_close(g_otc.items_file);
    g_otc.items_file = NULL;
}

// Entry k of block b.
static void entry_put(int b, int k, int16_t id, uint16_t flags, int8_t quantity)
{
    blk[b][k].id = id;
    blk[b][k].flags = flags;
    blk[b][k].quantity = quantity;
}

// c's item_ids: n nonzero, at [0], [5], [15] for n 3, else [0 .. n - 1].
static void ids_put(CHARACTER *c, int n)
{
    memset(c->item_ids, 0, sizeof c->item_ids);
    if (n == 3) {
        c->item_ids[0] = 1;
        c->item_ids[5] = 1;
        c->item_ids[15] = 1;
        return;
    }
    for (int i = 0; i < n; i++) {
        c->item_ids[i] = 1;
    }
}

// HAND as C-2 makes it.
static void hand_model(ITEM *w)
{
    memset(w, 0, sizeof *w);
    snprintf(w->generic_name, sizeof w->generic_name, "HAND");
    snprintf(w->name, sizeof w->name, "HAND");
    w->type = 0x0A;
    w->range[0] = 1;
    w->attacks = 1;
    w->damage_sm = (DICE){2, 1, 0};
    w->damage_l = w->damage_sm;
}

static bool is_hand(const ITEM *w)
{
    ITEM h;
    hand_model(&h);
    return memcmp(&h, w, sizeof h) == 0;
}

static COMBAT_ITEM slot_mark;
static int16_t weapon_ret;

// combat_weapon_get on f and the hero over a marker, its result in weapon_ret; *slot starts at the
// marker.
static ITEM weapon_of(FIGURE *f, int16_t shoot, COMBAT_ITEM **slot)
{
    ITEM w;
    memset(&w, 0x77, sizeof w);
    *slot = &slot_mark;
    weapon_ret = combat_weapon_get(f, &hero, &w, slot, shoot);
    return w;
}

// IT-4: PSI BLAST: a slot below attack_count with flags_b bit 0, for either ai: zero but the names,
// range 6, one attack, *slot kept; attack_count 2 with slot 2's bit, flags_b 2, attack_count 0:
// HAND.
UTEST(items, IT_4_psi)
{
    for (int ai = 0; ai < 2; ai++) {
        for (int k = 0; k < 4; k++) {
            ASSERT_TRUE(weapon_scene("it4", (uint8_t)ai));
            hero.attack_count = (uint8_t)(k == 1 ? 2 : k == 3 ? 0 : 3);
            hero.attacks[2].flags_b = (uint16_t)(k == 2 ? 2 : 1);
            COMBAT_ITEM *slot = NULL;
            ITEM w = weapon_of(&figs[0], 0, &slot);
            EXPECT_EQ(N(1), N(weapon_ret));
            EXPECT_EQ(N(1), N(weapon_ret));
            if (k == 0) {
                ITEM p;
                memset(&p, 0, sizeof p);
                snprintf(p.generic_name, sizeof p.generic_name, "PSI BLAST");
                snprintf(p.name, sizeof p.name, "PSI BLAST");
                p.range[0] = 6;
                p.attacks = 1;
                EXPECT_EQ(N(0), N(memcmp(&p, &w, sizeof p)));
                EXPECT_TRUE(slot == &slot_mark);
            } else {
                EXPECT_TRUE(is_hand(&w));
                EXPECT_TRUE(slot == NULL);
            }
            weapon_close();
        }
    }
}

// IT-5: the player's walk (shoot 0), count 3 from item_ids [0], [5], [15]: [0] SWORD unreadied,
// [1] AXE readied (41h, quantity 3, charges 7, its effects), [2] SWORD readied: the AXE with the
// entry's fields; [1] unreadied: [2]'s SWORD; [1] a readied PLATE: [2]'s SWORD (type 9 skipped);
// none readied: HAND; the readied SWORD in entry 3 only: HAND (entry 3 not walked).
UTEST(items, IT_5_player_walk)
{
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(weapon_scene("it5", 0));
        ids_put(&hero, 3);
        entry_put(0, 0, ID_SWORD, 0, 0);
        entry_put(0, 1, k == 2 ? ID_PLATE : ID_AXE, (uint16_t)(k == 0 || k == 2 ? 0x41 : 0x01), 3);
        blk[0][1].charges = 7;
        for (int e = 0; e < 5; e++) {
            blk[0][1].effects[e] = (ITEM_EFFECT){{(uint8_t)e, 9}, (uint8_t)(e + 0x20), 0x40};
        }
        entry_put(0, 2, ID_SWORD, (uint16_t)(k < 3 ? 0x40 : 0), 0);
        if (k == 4) {
            entry_put(0, 3, ID_SWORD, 0x40, 0);
        }
        COMBAT_ITEM *slot = NULL;
        ITEM w = weapon_of(&figs[0], 0, &slot);
        EXPECT_EQ(N(1), N(weapon_ret));
        if (k == 0) {
            EXPECT_EQ(N(ID_AXE), N(w.id));
            EXPECT_STREQ("AXE", w.generic_name);
            EXPECT_EQ(N(45), N(w.weight));
            EXPECT_EQ(N(0x41), N(w.flags));
            EXPECT_EQ(N(3), N(w.quantity));
            EXPECT_EQ(N(7), N(w.charges));
            EXPECT_EQ(N(0), N(memcmp(w.effects, blk[0][1].effects, sizeof w.effects)));
            EXPECT_TRUE(slot == &blk[0][1]);
        } else if (k < 3) {
            EXPECT_EQ(N(ID_SWORD), N(w.id));
            EXPECT_STREQ("SWORD +1", w.name);
            EXPECT_EQ(N(0x40), N(w.flags));
            EXPECT_TRUE(slot == &blk[0][2]);
        } else {
            EXPECT_TRUE(is_hand(&w));
            EXPECT_TRUE(slot == NULL);
        }
        weapon_close();
    }
}

// IT-6: the player's ammunition (shoot 1), the BOW (2 attacks) readied in [0]: [1] BOLTS 10, [2]
// ARROWS 5: 3, no box; ARROWS 3: 1; ARROWS 2: 0 and "THIS IS THE LAST OF YOUR AMMUNITION!"; ARROWS
// 1: "YOU HAVE NO AMMUNITION!" and HAND; [1] ARROWS 1, [2] ARROWS 4: [1] kept, [2] 2; ARROWS -1:
// no fit (signed), the no-ammunition box; no ammunition: the same; a SWORD with shoot 1, and the
// BOW with shoot 0: no walk, no box.
UTEST(items, IT_6_player_ammo)
{
    typedef struct Row {
        int16_t weapon, id1, id2;
        int8_t q1, q2;
        int16_t shoot;
        int8_t want1, want2;
        int box; // 0 none, 1 the last, 2 none left
    } Row;
    const Row rows[9] = {
        {ID_BOW, ID_BOLTS, ID_ARROWS, 10, 5, 1, 10, 3, 0},
        {ID_BOW, ID_BOLTS, ID_ARROWS, 10, 3, 1, 10, 1, 0},
        {ID_BOW, ID_BOLTS, ID_ARROWS, 10, 2, 1, 10, 0, 1},
        {ID_BOW, ID_BOLTS, ID_ARROWS, 10, 1, 1, 10, 1, 2},
        {ID_BOW, ID_ARROWS, ID_ARROWS, 1, 4, 1, 1, 2, 0},
        {ID_BOW, ID_BOLTS, ID_ARROWS, 10, -1, 1, 10, -1, 2},
        {ID_BOW, ID_BOLTS, ID_BOLTS, 10, 5, 1, 10, 5, 2},
        {ID_SWORD, ID_BOLTS, ID_ARROWS, 10, 5, 1, 10, 5, 0},
        {ID_BOW, ID_BOLTS, ID_ARROWS, 10, 5, 0, 10, 5, 0},
    };
    for (int k = 0; k < 9; k++) {
        const Row *r = &rows[k];
        ASSERT_TRUE(weapon_scene("it6", 0));
        ids_put(&hero, 3);
        entry_put(0, 0, r->weapon, 0x40, 0);
        entry_put(0, 1, r->id1, 0, r->q1);
        entry_put(0, 2, r->id2, 0, r->q2);
        if (r->box != 0) {
            key_in(150, 0x0D);
        }
        COMBAT_ITEM *slot = NULL;
        ITEM w = weapon_of(&figs[0], r->shoot, &slot);
        EXPECT_EQ(N(1), N(weapon_ret));
        EXPECT_EQ(N(r->want1), N(blk[0][1].quantity));
        EXPECT_EQ(N(r->want2), N(blk[0][2].quantity));
        EXPECT_EQ(N(r->box == 0 ? 0 : 1), N(box_n));
        if (r->box == 1) {
            EXPECT_STREQ("THIS IS THE LAST OF YOUR AMMUNITION!", box_text);
        } else if (r->box == 2) {
            EXPECT_STREQ("YOU HAVE NO AMMUNITION!", box_text);
        }
        if (r->box == 2) {
            EXPECT_TRUE(is_hand(&w));
            EXPECT_TRUE(slot == NULL);
        } else {
            EXPECT_EQ(N(r->weapon), N(w.id));
            EXPECT_TRUE(slot == &blk[0][0]);
        }
        weapon_close();
    }
}

// IT-7: the computer's (ai 1). Shoot 1: [0] SWORD, [1] BOW unreadied, [2] ARROWS 5, no enemy
// adjacent: BOW, ARROWS 3; with the enemy figure adjacent: SWORD, ARROWS 3 (line 538); ARROWS 2:
// taken, 0; ARROWS 1: not taken, SWORD; [0] SLING without stones, [1] BOW, [2] ARROWS 5, [3] SWORD:
// SWORD (the walk ends at the first missile weapon), ARROWS 5; BOW and ARROWS but no melee weapon,
// enemy adjacent: HAND, ARROWS 3. Shoot 0: [0] BOW, [1] ARROWS, [2] AXE: the AXE; [0] BOW, [1] AXE,
// [2] SWORD: the AXE (the first melee); count 0: HAND.
UTEST(items, IT_7_computer)
{
    typedef struct Row {
        int16_t ids[4];
        int count;
        int16_t shoot;
        bool adjacent;
        int ammo_at;
        int8_t q, want_q;
        int16_t want; // the weapon's id, 0 HAND
        int want_slot;
    } Row;
    const Row rows[9] = {
        {{ID_SWORD, ID_BOW, ID_ARROWS, 0}, 3, 1, false, 2, 5, 3, ID_BOW, 1},
        {{ID_SWORD, ID_BOW, ID_ARROWS, 0}, 3, 1, true, 2, 5, 3, ID_SWORD, 0},
        {{ID_SWORD, ID_BOW, ID_ARROWS, 0}, 3, 1, false, 2, 2, 0, ID_BOW, 1},
        {{ID_SWORD, ID_BOW, ID_ARROWS, 0}, 3, 1, false, 2, 1, 1, ID_SWORD, 0},
        {{ID_SLING, ID_BOW, ID_ARROWS, ID_SWORD}, 4, 1, false, 2, 5, 5, ID_SWORD, 3},
        {{ID_BOW, ID_ARROWS, 0, 0}, 2, 1, true, 1, 5, 3, 0, -1},
        {{ID_BOW, ID_ARROWS, ID_AXE, 0}, 3, 0, false, 1, 5, 5, ID_AXE, 2},
        {{ID_BOW, ID_AXE, ID_SWORD, 0}, 3, 0, false, -1, 0, 0, ID_AXE, 1},
        {{0, 0, 0, 0}, 0, 1, false, -1, 0, 0, 0, -1},
    };
    for (int k = 0; k < 9; k++) {
        const Row *r = &rows[k];
        ASSERT_TRUE(weapon_scene("it7", 1));
        ids_put(&hero, r->count == 3 ? 2 : r->count);
        if (r->count == 3) {
            hero.item_ids[15] = 9;
        }
        for (int e = 0; e < r->count; e++) {
            entry_put(0, e, r->ids[e], 0, e == r->ammo_at ? r->q : 0);
        }
        if (r->adjacent) {
            figs[1].pos.x = 6;
            figs[1].pos.y = 5;
        }
        COMBAT_ITEM *slot = NULL;
        ITEM w = weapon_of(&figs[0], r->shoot, &slot);
        EXPECT_EQ(N(1), N(weapon_ret));
        if (r->ammo_at >= 0) {
            EXPECT_EQ(N(r->want_q), N(blk[0][r->ammo_at].quantity));
        }
        EXPECT_EQ(N(0), N(box_n));
        if (r->want == 0) {
            EXPECT_TRUE(is_hand(&w));
            EXPECT_TRUE(slot == NULL);
        } else {
            EXPECT_EQ(N(r->want), N(w.id));
            EXPECT_TRUE(slot == &blk[0][r->want_slot]);
        }
        weapon_close();
    }
}

// IT-8: line 512: a side-1 figure whose first is the last enemy record (2), c another member with
// item_ids at [0] and [15], the first member's block [1] a readied SWORD: the SWORD from
// enemy_items[2]; side 0 with first 0: crew_items[0]'s.
UTEST(items, IT_8_first_block)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(weapon_scene("it8", 0));
        CHARACTER c = hero;
        memset(c.item_ids, 0, sizeof c.item_ids);
        c.item_ids[0] = 4;
        c.item_ids[15] = 4;
        int b = k == 0 ? 2 : 0;
        entry_put(b, 0, ID_AXE, 0, 0);
        entry_put(b, 1, ID_SWORD, 0x40, 0);
        entry_put(1, 1, ID_AXE, 0x40, 0);
        figs[1].first = 2;
        FIGURE *f = k == 0 ? &figs[1] : &figs[0];
        ITEM w;
        COMBAT_ITEM *slot = NULL;
        EXPECT_EQ(N(1), N(combat_weapon_get(f, &c, &w, &slot, 0)));
        EXPECT_EQ(N(ID_SWORD), N(w.id));
        EXPECT_TRUE(slot == &blk[b][1]);
        weapon_close();
    }
}

// IT-9: the natural attack of slot 2 ({6, 2, 3}) and slot 0 ({4, 1, 0}) over a marker: "CLAW",
// name empty, range 1, one attack, type 0Ah, both dice the slot's, every other byte 0.
UTEST(items, IT_9_claw)
{
    CHARACTER c;
    memset(&c, 0, sizeof c);
    c.attacks[2].damage = (DICE){6, 2, 3};
    c.attacks[0].damage = (DICE){4, 1, 0};
    for (int k = 0; k < 2; k++) {
        ITEM w;
        memset(&w, 0x77, sizeof w);
        int16_t slot = (int16_t)(k == 0 ? 2 : 0);
        natural_attack_item(&w, &c, slot);
        ITEM p;
        memset(&p, 0, sizeof p);
        snprintf(p.generic_name, sizeof p.generic_name, "CLAW");
        p.range[0] = 1;
        p.attacks = 1;
        p.type = 0x0A;
        p.damage_sm = c.attacks[slot].damage;
        p.damage_l = c.attacks[slot].damage;
        EXPECT_EQ(N(0), N(memcmp(&p, &w, sizeof p)));
    }
}

// ------------------------------------------------------------------------------ IT-10: DEFEND

// IT-10: the order's entry 1 names figure 2 (first 3, members 3, ac_bonus 1, 124, -128): 5, -128
// (the 8-bit wrap), -124 in the crew file; a 1-member figure at 0 twice: 4, then 8 (line 515);
// figure 0 beside it unchanged; every record freed.
UTEST(items, IT_10_defend)
{
    ASSERT_TRUE(scene("it10", 3));
    const int8_t ac[3] = {1, 124, -128};
    for (int m = 0; m < 3; m++) {
        CHARACTER c = rec_of(0, 3 + m);
        c.ac_bonus = ac[m];
        ASSERT_TRUE(rec_put(0, 3 + m, &c));
    }
    figs[2].first = 3;
    figs[2].members = 3;
    order[1].figure = 2;
    ls = g_otc;
    ls.order_pos = 1;
    size_t live = mem_test_live();
    rule_begin();
    combat_defend(&ls);
    EXPECT_TRUE(rule_kept());
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(5), N(rec_get(0, 3).ac_bonus));
    EXPECT_EQ(N(-128), N(rec_get(0, 4).ac_bonus));
    EXPECT_EQ(N(-124), N(rec_get(0, 5).ac_bonus));
    EXPECT_EQ(N(0), N(rec_get(0, 0).ac_bonus));
    figs[2].members = 1;
    CHARACTER c = rec_of(0, 3);
    ASSERT_TRUE(rec_put(0, 3, &c));
    combat_defend(&ls);
    EXPECT_EQ(N(4), N(rec_get(0, 3).ac_bonus));
    combat_defend(&ls);
    EXPECT_EQ(N(8), N(rec_get(0, 3).ac_bonus));
    EXPECT_EQ(N(-128), N(rec_get(0, 4).ac_bonus));
    EXPECT_EQ(N(0), N(rec_get(0, 0).ac_bonus));
    EXPECT_EQ(N(0), N(rec_get(0, 1).ac_bonus));
    EXPECT_EQ(N(live), N(mem_test_live()));
}

// ------------------------------------------------------------------------------ IT-11-IT-13: the
// conditions

// The ticks' record: [0] {7, 3}, [1] {9, 2}, [4] {9, 6}, [9] {22h, 1}.
static CHARACTER ticks_record(void)
{
    CHARACTER c;
    memset(&c, 0, sizeof c);
    cond_put(&c, 0, 7, 3);
    cond_put(&c, 1, 9, 2);
    cond_put(&c, 4, 9, 6);
    cond_put(&c, 9, 0x22, 1);
    return c;
}

// IT-11: code 9 twice: [1] {9, 1}, then {0, 0}, [4] untouched; 22h: [9] {0, 0}; 7 with [0] at
// duration 0, 109h (zero-extended) and 3 (absent): unchanged.
UTEST(items, IT_11_tick)
{
    CHARACTER c = ticks_record();
    char_condition_tick(&c, 9);
    EXPECT_EQ(N(9), N(c.conditions[1].code));
    EXPECT_EQ(N(1), N(c.conditions[1].duration));
    char_condition_tick(&c, 9);
    EXPECT_EQ(N(0), N(c.conditions[1].code));
    EXPECT_EQ(N(0), N(c.conditions[1].duration));
    EXPECT_EQ(N(9), N(c.conditions[4].code));
    EXPECT_EQ(N(6), N(c.conditions[4].duration));
    char_condition_tick(&c, 0x22);
    EXPECT_EQ(N(0), N(c.conditions[9].code));
    EXPECT_EQ(N(0), N(c.conditions[9].duration));
    c = ticks_record();
    c.conditions[0].duration = 0;
    const CHARACTER keep = c;
    const int16_t codes[3] = {7, 0x109, 3};
    for (int k = 0; k < 3; k++) {
        char_condition_tick(&c, codes[k]);
        EXPECT_EQ(N(0), N(memcmp(&keep, &c, sizeof c)));
    }
}

// IT-12: [9] {3Bh, 5}: 5; [2] {4, 7} and [6] {4, 9}: 7 (the first); duration 255; absent: 0.
UTEST(items, IT_12_duration)
{
    CHARACTER c;
    memset(&c, 0, sizeof c);
    cond_put(&c, 9, 0x3B, 5);
    cond_put(&c, 2, 4, 7);
    cond_put(&c, 6, 4, 9);
    cond_put(&c, 5, 0x30, 255);
    EXPECT_EQ(N(5), N(char_condition_duration(&c, 0x3B)));
    EXPECT_EQ(N(7), N(char_condition_duration(&c, 4)));
    EXPECT_EQ(N(255), N(char_condition_duration(&c, 0x30)));
    EXPECT_EQ(N(0), N(char_condition_duration(&c, 0x31)));
    EXPECT_EQ(N(0), N(char_condition_duration(&c, 0x13B)));
}

// IT-13: 1Dh at [3] for 2, 1Dh added for 10: unchanged (line 518); [0]-[2] taken: [3] {code,
// rounds}; all 10 taken: unchanged; only [9] free: [9]; 1E3h: the first free {E3h, rounds}.
UTEST(items, IT_13_add)
{
    CHARACTER c;
    memset(&c, 0, sizeof c);
    cond_put(&c, 3, 0x1D, 2);
    CHARACTER keep = c;
    char_condition_add(&c, 0x1D, 10);
    EXPECT_EQ(N(0), N(memcmp(&keep, &c, sizeof c)));
    memset(&c, 0, sizeof c);
    for (int i = 0; i < 3; i++) {
        cond_put(&c, i, (uint8_t)(0x10 + i), 4);
    }
    char_condition_add(&c, 0x1D, 10);
    EXPECT_EQ(N(0x1D), N(c.conditions[3].code));
    EXPECT_EQ(N(10), N(c.conditions[3].duration));
    for (int i = 0; i < 10; i++) {
        cond_put(&c, i, (uint8_t)(0x10 + i), 4);
    }
    keep = c;
    char_condition_add(&c, 0x2D, 10);
    EXPECT_EQ(N(0), N(memcmp(&keep, &c, sizeof c)));
    cond_put(&c, 9, 0, 0);
    char_condition_add(&c, 0x2D, 6);
    EXPECT_EQ(N(0x2D), N(c.conditions[9].code));
    EXPECT_EQ(N(6), N(c.conditions[9].duration));
    cond_put(&c, 9, 0, 0);
    char_condition_add(&c, 0x1E3, 3);
    EXPECT_EQ(N(0xE3), N(c.conditions[9].code));
    EXPECT_EQ(N(3), N(c.conditions[9].duration));
}

// ------------------------------------------------------------------------------ IT-14-IT-16: the
// map effects

static COMBAT_EFFECT eff[8];

static void eff_put(int i, int16_t x, int16_t y, int8_t level, uint8_t kind)
{
    eff[i] = (COMBAT_EFFECT){x, y, kind, 3, level};
}

// IT-14: count 4: [0] (3, 4, L0, 39h), [1] (3, 4, L1, 39h), [2] (3, 4, L0, 3Ah), [3] (5, 6, L-1,
// 39h): each found, (5, 6, 255) not (sign-extended), and no other x, y, level or kind; count 3:
// entry 3 past it; count 0 with no table: 0.
UTEST(items, IT_14_effect_at)
{
    memset(&ls, 0, sizeof ls);
    memset(eff, 0, sizeof eff);
    eff_put(0, 3, 4, 0, 0x39);
    eff_put(1, 3, 4, 1, 0x39);
    eff_put(2, 3, 4, 0, 0x3A);
    eff_put(3, 5, 6, -1, 0x39);
    ls.effects = eff;
    ls.effect_count = 4;
    ls.effect_max = 8;
    typedef struct Q {
        int16_t x, y, level;
        uint8_t kind;
        int16_t want;
    } Q;
    const Q q[9] = {
        {3, 4, 0, 0x39, 1},  {3, 4, 1, 0x39, 1},   {3, 4, 0, 0x3A, 1},
        {5, 6, -1, 0x39, 1}, {5, 6, 255, 0x39, 0}, {4, 4, 0, 0x39, 0},
        {3, 5, 0, 0x39, 0},  {3, 4, 2, 0x39, 0},   {3, 4, 0, 0x2F, 0},
    };
    for (int k = 0; k < 9; k++) {
        EXPECT_EQ(N(q[k].want), N(combat_effect_at(&ls, q[k].x, q[k].y, q[k].level, q[k].kind)));
    }
    ls.effect_count = 3;
    EXPECT_EQ(N(0), N(combat_effect_at(&ls, 5, 6, -1, 0x39)));
    ls.effect_count = 0;
    ls.effects = NULL;
    EXPECT_EQ(N(0), N(combat_effect_at(&ls, 3, 4, 0, 0x39)));
}

// IT-15: two (3, 4, L0, 39h) at [0] and [2]: [0] freed, [2] kept; no match: unchanged; a match only
// at [3] (count - 1): freed; only at [4] with count 4: unchanged.
UTEST(items, IT_15_effect_remove)
{
    memset(&ls, 0, sizeof ls);
    memset(eff, 0, sizeof eff);
    eff_put(0, 3, 4, 0, 0x39);
    eff_put(1, 3, 4, 1, 0x39);
    eff_put(2, 3, 4, 0, 0x39);
    eff_put(3, 7, 7, 2, 0x3A);
    eff_put(4, 8, 8, 0, 0x39);
    ls.effects = eff;
    ls.effect_count = 4;
    ls.effect_max = 8;
    combat_effect_remove(&ls, 3, 4, 0, 0x39);
    EXPECT_EQ(N(0), N(eff[0].kind));
    EXPECT_EQ(N(0x39), N(eff[1].kind));
    EXPECT_EQ(N(0x39), N(eff[2].kind));
    COMBAT_EFFECT keep[8];
    memcpy(keep, eff, sizeof eff);
    combat_effect_remove(&ls, 3, 4, 0, 0x3A);
    combat_effect_remove(&ls, 8, 8, 0, 0x39);
    EXPECT_EQ(N(0), N(memcmp(keep, eff, sizeof eff)));
    combat_effect_remove(&ls, 7, 7, 2, 0x3A);
    EXPECT_EQ(N(0), N(eff[3].kind));
    EXPECT_EQ(N(7), N(eff[3].x));
}

// ls's table a block of max from the store, the first n used (kind 39h at (1, 1)), count n.
static bool add_table(int max, int n)
{
    ls.effects = mem_alloc("test effects", (uint32_t)((size_t)max * sizeof(COMBAT_EFFECT)));
    if (ls.effects == NULL) {
        return false;
    }
    memset(ls.effects, 0, (size_t)max * sizeof(COMBAT_EFFECT));
    for (int i = 0; i < n; i++) {
        ls.effects[i] = (COMBAT_EFFECT){1, 1, 0x39, 1, 0};
    }
    ls.effect_max = (int16_t)max;
    ls.effect_count = (int16_t)n;
    return true;
}

static bool eff_is(const COMBAT_EFFECT *e, int16_t x, int16_t y, uint8_t kind, uint8_t rounds,
                   int8_t level)
{
    return e->x == x && e->y == y && e->kind == kind && e->rounds == rounds && e->level == level;
}

// IT-16: level 2, max 100: count 0: [0], count 1; count 3 with [1] free: [1], count 3; all used:
// [3] appended, count 4; only [2] free: [2]; level 255: the level byte -1; count 99: [99] written,
// a new block of 150 entries with the 100 copied, the old freed, max 150, count 100; count 98: max
// 100, count 99; max 9312 (a 65,534-byte growth), count 9311: max 9362. [DR-1.0.1 #313] The block
// holds 150 of the port's entries (sizeof), not 150 x 7 bytes.
UTEST(items, IT_16_effect_add)
{
    ASSERT_TRUE(scene("it16", 1));
    memset(&ls, 0, sizeof ls);
    ls.level = 2;
    ASSERT_TRUE(add_table(100, 0));
    combat_effect_add(&ls, 5, 6, 0x3A, 4);
    EXPECT_TRUE(eff_is(&ls.effects[0], 5, 6, 0x3A, 4, 2));
    EXPECT_EQ(N(1), N(ls.effect_count));
    ls.effect_count = 3;
    ls.effects[0].kind = 0x39;
    ls.effects[1].kind = 0;
    ls.effects[2].kind = 0x39;
    combat_effect_add(&ls, 7, 8, 0x39, 2);
    EXPECT_TRUE(eff_is(&ls.effects[1], 7, 8, 0x39, 2, 2));
    EXPECT_EQ(N(3), N(ls.effect_count));
    combat_effect_add(&ls, 9, 1, 0x39, 5);
    EXPECT_TRUE(eff_is(&ls.effects[3], 9, 1, 0x39, 5, 2));
    EXPECT_EQ(N(4), N(ls.effect_count));
    ls.effect_count = 3;
    ls.effects[2].kind = 0;
    combat_effect_add(&ls, 2, 2, 0x3A, 6);
    EXPECT_TRUE(eff_is(&ls.effects[2], 2, 2, 0x3A, 6, 2));
    EXPECT_EQ(N(3), N(ls.effect_count));
    ls.level = 255;
    ls.effects[0].kind = 0;
    combat_effect_add(&ls, 3, 3, 0x39, 1);
    EXPECT_TRUE(eff_is(&ls.effects[0], 3, 3, 0x39, 1, -1));
    mem_free(ls.effects, NULL);

    ls.level = 2;
    ASSERT_TRUE(add_table(100, 99));
    for (int i = 0; i < 99; i++) {
        ls.effects[i].x = (int16_t)i;
    }
    COMBAT_EFFECT *old = ls.effects;
    size_t live = mem_test_live();
    combat_effect_add(&ls, 4, 4, 0x3A, 9);
    EXPECT_TRUE(ls.effects != old);
    EXPECT_EQ(N(150), N(ls.effect_max));
    EXPECT_EQ(N(100), N(ls.effect_count));
    EXPECT_EQ(N(live), N(mem_test_live()));
    int bad = 0;
    for (int i = 0; i < 99; i++) {
        bad += eff_is(&ls.effects[i], (int16_t)i, 1, 0x39, 1, 0) ? 0 : 1;
    }
    EXPECT_EQ(N(0), N(bad));
    EXPECT_TRUE(eff_is(&ls.effects[99], 4, 4, 0x3A, 9, 2));
    ls.effects[149] = (COMBAT_EFFECT){1, 2, 3, 4, 5}; // the new block's last entry is writable
    mem_free(ls.effects, NULL);

    ASSERT_TRUE(add_table(100, 98));
    combat_effect_add(&ls, 4, 4, 0x3A, 9);
    EXPECT_EQ(N(100), N(ls.effect_max));
    EXPECT_EQ(N(99), N(ls.effect_count));
    mem_free(ls.effects, NULL);

    ASSERT_TRUE(add_table(9312, 9311));
    combat_effect_add(&ls, 4, 4, 0x3A, 9);
    EXPECT_EQ(N(9362), N(ls.effect_max));
    EXPECT_EQ(N(9312), N(ls.effect_count));
    EXPECT_TRUE(eff_is(&ls.effects[9311], 4, 4, 0x3A, 9, 2));
    EXPECT_TRUE(eff_is(&ls.effects[9310], 1, 1, 0x39, 1, 0));
    mem_free(ls.effects, NULL);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_items: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
