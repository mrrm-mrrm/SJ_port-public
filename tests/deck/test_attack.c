// [DR-1.0.1 #313] deck.attack (TA-1.0.1.10 §4.1, §4.7, §4.11, §8, AD-4, AD-12; GD-1.0.1 RL-1, RL-5,
// PD-30, PD-31, §13 lines 520-526; coding plan CP_313 §4): game/deck's strength bonuses, level
// drain and hit and damage roll, str_damage_bonus, str_hit_bonus, char_level_drain and
// attack_resolve (SJ_decomp src/otc/OVL21.c; docs/game/otc-attacks.md "The hit and damage roll:
// attack_resolve (P5.67)", "Globals, quirks and evidence of the hit roll (P5.67)").
//
// The fixture is test_round.c's scene: the program images ([maintenance #389] no hook), a
// scratch folder of the test's own with BOARD.CRW
// and OPCREW.CRW, virtual time on the fixed clock with combat_tick_handler and a time observer, a
// 320 x 200 buffer whose message lines the cases read through the identity font, and the order's
// figure 0. The attacks run on g_otc and g_rand from fixed seeds, on copies of the case's records.
// The expected values come from the test's own models: the coding plan's rules (CP_313 C-2), the
// original's tables (OTC DGROUP 1ED6, 1EF0, 1F0A; C-3), Borland's generator (s * 015A4E35h + 1,
// the draw (s >> 16) & 7FFFh, a die sides * draw / 8000h + 1) and C4's level_for_experience
// (game/shared) for the drain's sums; nothing expected is computed by src/game/deck.
//
// [DR-1.0.1 #314] char_save_number is T-5.3's real one (coding plan CP_314 §4), its number the
// test's model of CP_314 C-2's table (save_model): AT-11's paralysis leg draws the target's number
// (no paralysis), AR-1 and AR-2 roll n - 1 and n against the real saves, and AT-14's stream takes
// the paralysis from its draw.
//
// Built a second time with DECK_ATTACK_EXITS as test_deck_attack_exits, whose attack_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each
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

#ifdef DECK_ATTACK_EXITS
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
#endif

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

#ifndef DECK_ATTACK_EXITS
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
#ifndef DECK_ATTACK_EXITS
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

// ------------------------------------------------------------------------------ the base

// CP_313 §4's base: the attacker HERO (class 4, race 0, THAC0 15, STR, CON, DEX 10, level 5, hp
// 30 of 30), the target ORC (ac_bonus 3, hp 20 of 20, level 2, nothing else), a melee weapon of
// one attack, no hit_bonus and damage_sm's count 0 (no damage; damage_l 1d8), both facing 0.
static CHARACTER A;
static CHARACTER T;
static ITEM W;
static FIGURE_POS apos;
static FIGURE_POS tpos;

static void base(void)
{
    memset(&A, 0, sizeof A);
    snprintf(A.name, sizeof A.name, "HERO");
    A.class_bits = 4;
    A.thac0 = 15;
    A.abilities[0] = 10;
    A.abilities[3] = 10;
    A.abilities[5] = 10;
    A.level = 5;
    A.hp = 30;
    A.hp_max = 30;
    memset(&T, 0, sizeof T);
    snprintf(T.name, sizeof T.name, "ORC");
    T.ac_bonus = 3;
    T.hp = 20;
    T.hp_max = 20;
    T.level = 2;
    memset(&W, 0, sizeof W);
    W.attacks = 1;
    W.range[0] = 1;
    W.damage_l = (DICE){8, 1, 0};
    memset(&apos, 0, sizeof apos);
    memset(&tpos, 0, sizeof tpos);
}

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

#ifdef DECK_ATTACK_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// A record name of 26 bytes without a NUL.
static void name_unended(CHARACTER *c) { memset(c->name, 'A', sizeof c->name); }

static void exit_scene(const char *leaf)
{
    if (!scene(leaf, 1)) {
        exit(98);
    }
    base();
    g_otc.active = &hero; // the map's redraw reads the active record
}

// ATX-1: STR 26, past the table's 26 entries.
UTEST(attack_exit, ATX_1_hit_str_26)
{
    (void)utest_result;
    exit_scene("atx1");
    A.abilities[0] = 26;
    marker("ATX-1");
    (void)str_hit_bonus(&A);
    returned();
}

// ATX-2: the same for the damage.
UTEST(attack_exit, ATX_2_damage_str_26)
{
    (void)utest_result;
    exit_scene("atx2");
    A.abilities[0] = 26;
    marker("ATX-2");
    (void)str_damage_bonus(&A);
    returned();
}

// ATX-3: a fighter's drain at CON 21, past the table's 21 entries.
UTEST(attack_exit, ATX_3_drain_con_21)
{
    (void)utest_result;
    exit_scene("atx3");
    A.abilities[3] = 21;
    marker("ATX-3");
    char_level_drain(&A, 1);
    returned();
}

// ATX-4: AD-12 (e): level 13 drained 1, a new level of 12 whose second sum never ends.
UTEST(attack_exit, ATX_4_drain_level_13)
{
    (void)utest_result;
    exit_scene("atx4");
    A.level = 13;
    marker("ATX-4");
    char_level_drain(&A, 1);
    returned();
}

// ATX-5: the drained record's name without a NUL.
UTEST(attack_exit, ATX_5_drain_name)
{
    (void)utest_result;
    exit_scene("atx5");
    name_unended(&A);
    marker("ATX-5");
    char_level_drain(&A, 1);
    returned();
}

// ATX-6: a hit with damage through slot 3.
UTEST(attack_exit, ATX_6_slot_3)
{
    (void)utest_result;
    exit_scene("atx6");
    W.damage_sm = (DICE){6, 1, 0};
    brand_srand(&g_rand, seed_for(19, 20));
    marker("ATX-6");
    (void)attack_resolve(&A, &T, &W, &apos, &tpos, NULL, 1, 3);
    returned();
}

// ATX-7: STR drained from a target whose name has no NUL.
UTEST(attack_exit, ATX_7_weaker_name)
{
    (void)utest_result;
    exit_scene("atx7");
    W.damage_sm = (DICE){6, 1, 0};
    A.attacks[0].flags_c = 0x20;
    T.abilities[0] = 5;
    name_unended(&T);
    brand_srand(&g_rand, seed_for(19, 20));
    marker("ATX-7");
    (void)attack_resolve(&A, &T, &W, &apos, &tpos, NULL, 1, 0);
    returned();
}

// ATX-8: the fire shield's bounce on an attacker whose name has no NUL.
UTEST(attack_exit, ATX_8_bounce_name)
{
    (void)utest_result;
    exit_scene("atx8");
    W.damage_sm = (DICE){6, 1, 0};
    T.conditions[0].code = 0x19;
    name_unended(&A);
    brand_srand(&g_rand, seed_for(19, 20));
    marker("ATX-8");
    (void)attack_resolve(&A, &T, &W, &apos, &tpos, NULL, 1, 0);
    returned();
}

// ATX-9: order_pos at figures_max (20).
UTEST(attack_exit, ATX_9_order_pos)
{
    (void)utest_result;
    exit_scene("atx9");
    CHARACTER c = rec_of(0, 0);
    if (!rec_put(0, 0, &c)) {
        exit(98);
    }
    g_otc.order_pos = FMAX;
    marker("ATX-9");
    (void)attack_resolve(&A, &T, &W, &apos, &tpos, NULL, 1, 0);
    returned();
}

#else

// ------------------------------------------------------------------------------ the helpers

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
                if (tgt->bits[(y + r) * SW + x + c] != color) {
                    return false;
                }
            }
        }
        x += b == ' ' ? 2 : 6;
    }
    return pixels > 0;
}

// The draws' values from seed: draw k x sides[k] / 8000h + 1, k < n.
static void draw_vals(uint32_t seed, const int *sides, int n, int *out)
{
    for (int k = 0; k < n; k++) {
        out[k] = (int32_t)m_draw(&seed) * sides[k] / 0x8000 + 1;
    }
}

// A seed whose draws k < n give want[k] as draw_vals does (0: any).
static uint16_t vals_seed(const int *sides, const int *want, int n)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        int v[32];
        draw_vals(s, sides, n, v);
        bool ok = true;
        for (int k = 0; ok && k < n; k++) {
            ok = want[k] == 0 || v[k] == want[k];
        }
        if (ok) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

// The attack's scene: scene(leaf, 1), the base, the hero the active record, both sides' level
// sums 10.
static bool att_scene(const char *leaf)
{
    if (!scene(leaf, 1)) {
        return false;
    }
    base();
    g_otc.active = &hero; // the map's redraw reads the active record
    g_otc.enemy_levels = 10;
    g_otc.crew_levels = 10;
    return true;
}

static CHARACTER a_out;
static CHARACTER t_out;
static ATTACK_RESULT res;

// attack_resolve on copies of A and T (a_out, t_out) from seed, against side through slot, with r
// (res, zeroed) or NULL; the log emptied.
static int16_t run(uint16_t seed, int16_t side, int16_t slot, bool with_r)
{
    a_out = A;
    t_out = T;
    memset(&res, 0, sizeof res);
    brand_srand(&g_rand, seed);
    return attack_resolve(&a_out, &t_out, &W, &apos, &tpos, with_r ? &res : NULL, side, slot);
}

// n is the number a blow needs: a roll of n - 1 misses and n hits (n 1: 0 misses), each one draw;
// above 20, the roll 19 misses.
static bool need_is(int n)
{
    bool ok;
    if (n > 20) {
        uint16_t s = seed_for(19, 20);
        ok = run(s, 1, 0, true) == 0 && res.hits == 0 && g_rand.seed == m_after(s, 1);
    } else {
        uint16_t lo = seed_for(n - 1, 20);
        uint16_t hi = seed_for(n, 20);
        ok = run(lo, 1, 0, true) == 0 && res.hits == 0 && g_rand.seed == m_after(lo, 1);
        ok = ok && run(hi, 1, 0, true) == 1 && res.hits == 1 && g_rand.seed == m_after(hi, 1);
    }
    if (!ok) {
        fprintf(stderr, "the need is not %d\n", n);
    }
    return ok;
}

// ------------------------------------------------------------------------------ the models

// OTC DGROUP 1ED6 and 1EF0 (CP_313 C-3): the STR damage and hit adjustments, STR 0-25.
static const int8_t dmg_tab[26] = {-1, -1, -1, -1, -1, -1, 0, 0, 0, 0, 0, 0, 0,
                                   0,  0,  0,  1,  1,  2,  7, 8, 9, 9, 9, 9, 10};
static const int8_t hit_tab[26] = {-3, -3, -3, -3, -2, -2, -1, -1, 0, 0, 0, 0, 0,
                                   0,  0,  0,  0,  1,  1,  4,  5,  6, 7, 8, 9, 10};
// DGROUP 1F0A: the CON hit-point adjustment, CON 0-20.
static const int8_t con_tab[21] = {0, -3, -2, -2, -1, -1, -1, 0, 0, 0, 0,
                                   0, 0,  0,  0,  1,  2,  2,  2, 2, 2};

// The drain's dice in order, each with the CON adjustment (rerolls included).
static int m_dies[16];
static int m_dies_n;

// A random sum of the model: steps of draw x 500 / 8000h + 500 while level_for_experience (C4's,
// game/shared) of class stays below level.
static int32_t m_sum(uint32_t *m, int16_t cls, int level)
{
    int32_t sum = 0;
    while (level_for_experience(cls, sum) < level) {
        sum += (int32_t)m_draw(m) * 500 / 0x8000 + 500;
    }
    return sum;
}

// c drained by levels on the model's stream *m (CP_313 C-2), the spells aside.
static void drain_model(CHARACTER *c, int levels, uint32_t *m)
{
    m_dies_n = 0;
    if (c->level < levels) {
        c->level = 0;
        c->hp = -11;
        c->hp_copy = -11;
        return;
    }
    int lv = c->level - levels;
    c->level = (uint8_t)lv;
    int32_t s1 = m_sum(m, c->class_bits, lv);
    int32_t s2 = m_sum(m, c->class_bits, lv + 1);
    c->xp = (s1 + s2) / 2;
    int sides = 0;
    int floor = 0;
    bool warrior = false;
    switch (c->class_bits) {
    case 0:
    case 4:
    case 8:
    case 0x10:
        sides = 10;
        floor = 4;
        warrior = true;
        break;
    case 1:
        sides = 8;
        floor = 3;
        break;
    case 0x20:
        sides = 4;
        break;
    case 0x40:
        sides = 6;
        floor = 2;
        break;
    default:
        break;
    }
    int con = c->abilities[3];
    for (int i = 0; sides != 0 && i < levels; i++) {
        int v;
        do {
            v = (int32_t)m_draw(m) * sides / 0x8000 + 1 + con_tab[con];
            if (m_dies_n < 16) {
                m_dies[m_dies_n++] = v;
            }
        } while (floor > 0 && v < floor); // the mage (floor 0) never rerolls
        c->hp_max = (int16_t)(c->hp_max - v);
        if (warrior && con > 16) {
            c->hp_max = (int16_t)(c->hp_max - (con - 16));
        }
    }
    if (c->hp_max < 2) {
        c->hp_max = 2;
    }
    c->hp = c->hp_max;
}

static CHARACTER drained;

// c drained by levels from seed against the model from the same seed: level, xp, hp_max, hp,
// hp_copy and the stream equal; the result in drained.
static bool drain_is(CHARACTER c, int levels, uint16_t seed)
{
    CHARACTER want = c;
    uint32_t m = seed;
    drain_model(&want, levels, &m);
    brand_srand(&g_rand, seed);
    char_level_drain(&c, (int16_t)levels);
    drained = c;
    bool ok = c.level == want.level && c.xp == want.xp && c.hp_max == want.hp_max &&
              c.hp == want.hp && c.hp_copy == want.hp_copy && g_rand.seed == m;
    if (!ok) {
        fprintf(stderr, "drain: level %d/%d xp %ld/%ld hp_max %d/%d hp %d/%d\n", c.level,
                want.level, (long)c.xp, (long)want.xp, c.hp_max, want.hp_max, c.hp, want.hp);
    }
    return ok;
}

// A seed whose model drain of c by levels gives the first die v0 and (v1 nonzero) the second v1.
static uint16_t die_seed(const CHARACTER *c, int levels, int v0, int v1)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        CHARACTER w = *c;
        uint32_t m = s;
        drain_model(&w, levels, &m);
        if (m_dies_n >= 1 && m_dies[0] == v0 && (v1 == 0 || (m_dies_n >= 2 && m_dies[1] == v1))) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

// A drain's record: class, level, CON, hp_max 40, hp 25, xp 99999, every spell memorized.
static CHARACTER drain_rec(uint8_t cls, uint8_t level, uint8_t con)
{
    CHARACTER c;
    memset(&c, 0, sizeof c);
    snprintf(c.name, sizeof c.name, "HERO");
    c.class_bits = cls;
    c.level = level;
    c.abilities[3] = con;
    c.hp_max = 40;
    c.hp = 25;
    c.xp = 99999;
    memset(c.mage_memorized, 1, sizeof c.mage_memorized);
    memset(c.cleric_memorized, 1, sizeof c.cleric_memorized);
    return c;
}

// ------------------------------------------------------------------------------ AT-1: STR

// AT-1: class 20h at STR 0-25: both tables' entries; class 4 at STR 3 and 18 with exc_str 0, 1, 50,
// 51, 75, 76, 90, 91, 99, 100, 255: hit + 0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2, damage + 0, 1, 1, 1,
// 1, 2, 2, 3, 3, 4, 4 (line 526); classes 8 and 10h at 100: + 2 / + 4; 1, 20h, 40h, 0Ch: + 0.
UTEST(attack, AT_1_str)
{
    CHARACTER c;
    memset(&c, 0, sizeof c);
    c.class_bits = 0x20;
    c.exc_str[0] = 100;
    for (int s = 0; s < 26; s++) {
        c.abilities[0] = (uint8_t)s;
        EXPECT_EQ(N(dmg_tab[s]), N(str_damage_bonus(&c)));
        EXPECT_EQ(N(hit_tab[s]), N(str_hit_bonus(&c)));
    }
    const uint8_t exc[11] = {0, 1, 50, 51, 75, 76, 90, 91, 99, 100, 255};
    const int hit_add[11] = {0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2};
    const int dmg_add[11] = {0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 4};
    const uint8_t strs[2] = {3, 18};
    c.class_bits = 4;
    for (int j = 0; j < 2; j++) {
        c.abilities[0] = strs[j];
        for (int k = 0; k < 11; k++) {
            c.exc_str[0] = exc[k];
            EXPECT_EQ(N(hit_tab[strs[j]] + hit_add[k]), N(str_hit_bonus(&c)));
            EXPECT_EQ(N(dmg_tab[strs[j]] + dmg_add[k]), N(str_damage_bonus(&c)));
        }
    }
    const uint8_t classes[6] = {8, 0x10, 1, 0x20, 0x40, 0x0C};
    c.abilities[0] = 18;
    c.exc_str[0] = 100;
    for (int k = 0; k < 6; k++) {
        c.class_bits = classes[k];
        EXPECT_EQ(N(hit_tab[18] + (k < 2 ? 2 : 0)), N(str_hit_bonus(&c)));
        EXPECT_EQ(N(dmg_tab[18] + (k < 2 ? 4 : 0)), N(str_damage_bonus(&c)));
    }
}

// ------------------------------------------------------------------------------ AT-2-AT-5: the
// drain

// AT-2: level 1 drained 2: level 0, hp and hp_copy -11, no message, no draw, hp_max and xp kept;
// level 2 drained 2: "HERO LOSES 2 LEVELS!" (0Eh), level 0, the model's draws.
UTEST(attack, AT_2_drain_all)
{
    ASSERT_TRUE(att_scene("at2"));
    CHARACTER c = drain_rec(4, 1, 10);
    brand_srand(&g_rand, 77);
    char_level_drain(&c, 2);
    EXPECT_EQ(N(0), N(c.level));
    EXPECT_EQ(N(-11), N(c.hp));
    EXPECT_EQ(N(-11), N(c.hp_copy));
    EXPECT_EQ(N(40), N(c.hp_max));
    EXPECT_EQ(N(99999), N(c.xp));
    EXPECT_EQ(N(77), N(g_rand.seed));
    EXPECT_EQ(N(0), N(g_otc.msg_line));
    EXPECT_TRUE(drain_is(drain_rec(4, 2, 10), 2, 77));
    EXPECT_EQ(N(0), N(drained.level));
    EXPECT_TRUE(m_dies_n >= 2);
    EXPECT_TRUE(line_is(0, "HERO LOSES 2 LEVELS!", 0x0E));
}

// AT-3: a fighter level 5, CON 10, drained 1, then (afresh) 2: the message, level 4 / 3, xp the
// model's (sum1 + sum2) / 2, the stream the model's (the sums, then the dice).
UTEST(attack, AT_3_drain_fighter)
{
    for (int k = 1; k <= 2; k++) {
        ASSERT_TRUE(att_scene("at3"));
        EXPECT_TRUE(drain_is(drain_rec(4, 5, 10), k, 1234));
        EXPECT_EQ(N(5 - k), N(drained.level));
        EXPECT_TRUE(drained.xp > 0);
        EXPECT_TRUE(line_is(0, k == 1 ? "HERO LOSES 1 LEVELS!" : "HERO LOSES 2 LEVELS!", 0x0E));
    }
}

// AT-4: the hit points (level 1 drained 1, so no sum draws): a fighter at CON 16, 17, 20: - the
// die (d10 + adj), and 1 or 4 more at 17 and 20; a first die of 3 rerolled, of 4 kept; drained 2
// (level 2): two dice; PD-30: the ranger at the fighter's seed and CON 17, equal to the fighter's,
// twice alike (GD:AC-31); the paladin as the fighter; the cleric's first d8 + adj of 2 rerolled, 3
// kept; the mage at CON 3 (adj -2) with a d4 of 1: hp_max + 1, no reroll; the thief's first d6 +
// adj of 1 rerolled, 2 kept; hp_max results of 1 and 2: 2; hp 60 or 1 before: hp = hp_max.
UTEST(attack, AT_4_drain_hp)
{
    ASSERT_TRUE(att_scene("at4"));
    const uint8_t cons[3] = {16, 17, 20};
    const int more[3] = {0, 1, 4};
    for (int k = 0; k < 3; k++) {
        CHARACTER c = drain_rec(4, 1, cons[k]);
        EXPECT_TRUE(drain_is(c, 1, 555));
        EXPECT_EQ(N(1), N(m_dies_n));
        EXPECT_EQ(N(40 - m_dies[0] - more[k]), N(drained.hp_max));
    }
    CHARACTER f = drain_rec(4, 1, 10);
    uint16_t s3 = die_seed(&f, 1, 3, 7);
    EXPECT_TRUE(drain_is(f, 1, s3));
    EXPECT_EQ(N(2), N(m_dies_n));
    EXPECT_EQ(N(33), N(drained.hp_max));
    uint16_t s4 = die_seed(&f, 1, 4, 0);
    EXPECT_TRUE(drain_is(f, 1, s4));
    EXPECT_EQ(N(36), N(drained.hp_max));
    EXPECT_TRUE(drain_is(drain_rec(4, 2, 10), 2, 901));
    EXPECT_TRUE(m_dies_n >= 2);

    // PD-30: the ranger's sides are a d10.
    CHARACTER fighter = drain_rec(4, 1, 17);
    CHARACTER ranger = drain_rec(0x10, 1, 17);
    for (int s = 0; s < 3; s++) {
        uint16_t seed = (uint16_t)(100 + 37 * s);
        brand_srand(&g_rand, seed);
        CHARACTER a = fighter;
        char_level_drain(&a, 1);
        uint32_t after = g_rand.seed;
        for (int twice = 0; twice < 2; twice++) {
            EXPECT_TRUE(drain_is(ranger, 1, seed));
            EXPECT_EQ(N(a.hp_max), N(drained.hp_max));
            EXPECT_EQ(N(after), N(g_rand.seed));
        }
    }
    EXPECT_TRUE(drain_is(drain_rec(8, 1, 17), 1, 4321));

    CHARACTER cl = drain_rec(1, 1, 10);
    EXPECT_TRUE(drain_is(cl, 1, die_seed(&cl, 1, 2, 5)));
    EXPECT_EQ(N(2), N(m_dies_n));
    EXPECT_TRUE(drain_is(cl, 1, die_seed(&cl, 1, 3, 0)));
    EXPECT_EQ(N(37), N(drained.hp_max));
    CHARACTER mg = drain_rec(0x20, 1, 3);
    EXPECT_TRUE(drain_is(mg, 1, die_seed(&mg, 1, -1, 0)));
    EXPECT_EQ(N(1), N(m_dies_n));
    EXPECT_EQ(N(41), N(drained.hp_max));
    CHARACTER th = drain_rec(0x40, 1, 10);
    EXPECT_TRUE(drain_is(th, 1, die_seed(&th, 1, 1, 4)));
    EXPECT_EQ(N(2), N(m_dies_n));
    EXPECT_TRUE(drain_is(th, 1, die_seed(&th, 1, 2, 0)));
    EXPECT_EQ(N(38), N(drained.hp_max));

    CHARACTER lo = drain_rec(0x20, 1, 10);
    lo.hp_max = 3;
    EXPECT_TRUE(drain_is(lo, 1, die_seed(&lo, 1, 2, 0)));
    EXPECT_EQ(N(2), N(drained.hp_max));
    EXPECT_TRUE(drain_is(lo, 1, die_seed(&lo, 1, 1, 0)));
    EXPECT_EQ(N(2), N(drained.hp_max));
    for (int k = 0; k < 2; k++) {
        CHARACTER h = drain_rec(4, 1, 10);
        h.hp = (int16_t)(k == 0 ? 60 : 1);
        EXPECT_TRUE(drain_is(h, 1, 999));
        EXPECT_EQ(N(drained.hp_max), N(drained.hp));
    }
}

// AT-5: the spells forgotten (every one memorized before): mage 6 -> 5 from 35 (line 524); 2 -> 1
// from 19; 1 -> 0 all (the RL-5 value 0); cleric 5 -> 4 from 7; 1 -> 0 all; paladin 5 -> 4 from 7
// ([level - 4] = [0]); 4 -> 3 all; a fighter neither.
UTEST(attack, AT_5_drain_spells)
{
    typedef struct Row {
        uint8_t cls, level;
        int mage_from, cleric_from; // -1: kept whole
    } Row;
    const Row rows[8] = {
        {0x20, 6, 35, -1}, {0x20, 2, 19, -1}, {0x20, 1, 0, -1}, {1, 5, -1, 7},
        {1, 1, -1, 0},     {8, 5, -1, 7},     {8, 4, -1, 0},    {4, 5, -1, -1},
    };
    for (int k = 0; k < 8; k++) {
        ASSERT_TRUE(att_scene("at5"));
        EXPECT_TRUE(drain_is(drain_rec(rows[k].cls, rows[k].level, 10), 1, 321));
        int bad = 0;
        for (int i = 0; i < 69; i++) {
            int want = rows[k].mage_from >= 0 && i >= rows[k].mage_from ? 0 : 1;
            bad += drained.mage_memorized[i] != want ? 1 : 0;
        }
        for (int i = 0; i < 37; i++) {
            int want = rows[k].cleric_from >= 0 && i >= rows[k].cleric_from ? 0 : 1;
            bad += drained.cleric_memorized[i] != want ? 1 : 0;
        }
        EXPECT_EQ(N(0), N(bad));
    }
}

// ------------------------------------------------------------------------------ AT-6-AT-9: the
// number needed

// AT-6: the base needs 8 (rolls 7 and 8); 2 attacks with a miss then a hit: 1, one hit, two
// draws; attacks 0 and 80h: 0, no draw, the attacker's 6 cleared and the order's figure's flags 3
// -> 2 even so; with 1 attack the same clears.
UTEST(attack, AT_6_blows)
{
    ASSERT_TRUE(att_scene("at6"));
    EXPECT_TRUE(need_is(8));
    W.attacks = 2;
    const int sides[2] = {20, 20};
    uint16_t s = 0;
    for (uint32_t t = 0; t < 0x10000u; t++) {
        int v[2];
        draw_vals(t, sides, 2, v);
        if (v[0] - 1 < 8 && v[1] - 1 >= 8) {
            s = (uint16_t)t;
            break;
        }
    }
    EXPECT_EQ(N(1), N(run(s, 1, 0, true)));
    EXPECT_EQ(N(1), N(res.hits));
    EXPECT_EQ(N(m_after(s, 2)), N(g_rand.seed));
    const uint8_t attacks[3] = {0, 0x80, 1};
    cond_put(&A, 4, 6, 9);
    for (int k = 0; k < 3; k++) {
        W.attacks = attacks[k];
        figs[0].flags = 3;
        int16_t r = run(77, 1, 0, true);
        EXPECT_EQ(N(k == 2 ? m_after(77, 1) : 77), N(g_rand.seed));
        if (k < 2) {
            EXPECT_EQ(N(0), N(r));
        }
        EXPECT_EQ(N(0), N(char_has_condition(&a_out, 6)));
        EXPECT_EQ(N(2), N(figs[0].flags));
    }
}

// AT-7: PD-31: a missile (use 1) at DEX 17, 18, 19, 255, each run twice: 6, 5, 5, 5 (GD:AC-31);
// DEX 1: 14; melee at DEX 18: 8; melee STR 18 exc_str 100 (class 4): 5; ac_bonus -3: 2; hit_bonus
// 2: 4 (counted twice: line 520); the backstab (class 40h, range 1, equal facings): 4; range 2,
// facings 0 and 1, class 4: 8.
UTEST(attack, AT_7_need)
{
    ASSERT_TRUE(att_scene("at7"));
    const uint8_t dex[4] = {17, 18, 19, 255};
    const int want[4] = {6, 5, 5, 5};
    W.use = 1;
    for (int k = 0; k < 4; k++) {
        A.abilities[5] = dex[k];
        EXPECT_TRUE(need_is(want[k]));
        EXPECT_TRUE(need_is(want[k]));
    }
    A.abilities[5] = 1;
    EXPECT_TRUE(need_is(14));
    W.use = 0;
    A.abilities[5] = 18;
    EXPECT_TRUE(need_is(8));
    A.abilities[0] = 18;
    A.exc_str[0] = 100;
    EXPECT_TRUE(need_is(5));
    base();
    T.ac_bonus = -3;
    EXPECT_TRUE(need_is(2));
    base();
    W.hit_bonus = 2;
    EXPECT_TRUE(need_is(4));
    base();
    A.class_bits = 0x40;
    EXPECT_TRUE(need_is(4));
    W.range[0] = 2;
    EXPECT_TRUE(need_is(8));
    W.range[0] = 1;
    tpos.facing = 1;
    EXPECT_TRUE(need_is(8));
    tpos.facing = 0;
    A.class_bits = 4;
    EXPECT_TRUE(need_is(8));
}

// AT-8: race 1 with ids C2h, C1h: 7, 8; race 4 with 13h, 19h, 1Fh, 20h, 63h, 67h: 7, with 62h,
// 68h: 8; race 2 with 13h: 8; class 10h against foe_bits 10h, 8: 7, 8; class 4 against 10h: 8;
// race 5 against 100h: 7; race 3 against 400h: 7. The target with each disabling code in melee: 1;
// 39h with a missile: 4; 3Ah (not one): 8.
UTEST(attack, AT_8_races_disabled)
{
    ASSERT_TRUE(att_scene("at8"));
    typedef struct Row {
        uint8_t race, cls;
        int16_t id;
        uint16_t foe;
        int want;
    } Row;
    const Row rows[16] = {
        {1, 4, 0xC2, 0, 7}, {1, 4, 0xC1, 0, 8}, {4, 4, 0x13, 0, 7},  {4, 4, 0x19, 0, 7},
        {4, 4, 0x1F, 0, 7}, {4, 4, 0x20, 0, 7}, {4, 4, 0x63, 0, 7},  {4, 4, 0x67, 0, 7},
        {4, 4, 0x62, 0, 8}, {4, 4, 0x68, 0, 8}, {2, 4, 0x13, 0, 8},  {0, 0x10, 0, 0x10, 7},
        {0, 0x10, 0, 8, 8}, {0, 4, 0, 0x10, 8}, {5, 4, 0, 0x100, 7}, {3, 4, 0, 0x400, 7},
    };
    for (int k = 0; k < 16; k++) {
        base();
        A.race = rows[k].race;
        A.class_bits = rows[k].cls;
        W.id = rows[k].id;
        T.foe_bits = rows[k].foe;
        EXPECT_TRUE(need_is(rows[k].want));
    }
    const uint8_t codes[10] = {3, 8, 0x0A, 0x0D, 0x1C, 0x1E, 0x1F, 0x22, 0x32, 0x39};
    for (int k = 0; k < 10; k++) {
        base();
        cond_put(&T, 2, codes[k], 5);
        EXPECT_TRUE(need_is(1));
    }
    base();
    cond_put(&T, 2, 0x39, 5);
    W.use = 1;
    EXPECT_TRUE(need_is(4));
    base();
    cond_put(&T, 2, 0x3A, 5);
    EXPECT_TRUE(need_is(8));
}

// AT-9: the attacker's 0Bh, 29h, 24h, 1, 0Eh, 0Fh: 7, 7, 9, 12, 9, 10; the target's 26h against
// alignment 40h, 0: 6, 8; a paladin against 40h, 0: 6, 8; 28h against 10h, 0: 6, 8; 0Ch: 11; 6:
// 12. A missile against 25h with hit_bonus 0: 21, with 1: 6; melee: 8. Slayer 3, mask 0Ch, bits
// 0Dh: 2, 04h: 8; mask 0: 2; slayer_bonus 0: 8. resistance 2, 4: 99 and unaffected 1; 2 with
// hit_bonus 1: 6; hit_plus_needed 2 with hit_bonus 1: 99, unaffected 1, with 2: 4; r NULL with
// resistance 2: no write. immunity 2: 12. THAC0 5 against ac_bonus -3: 1; THAC0 11, ac_bonus 0: 1.
UTEST(attack, AT_9_conditions)
{
    ASSERT_TRUE(att_scene("at9"));
    const uint8_t own[6] = {0x0B, 0x29, 0x24, 1, 0x0E, 0x0F};
    const int own_n[6] = {7, 7, 9, 12, 9, 10};
    for (int k = 0; k < 6; k++) {
        base();
        cond_put(&A, 3, own[k], 5);
        EXPECT_TRUE(need_is(own_n[k]));
    }
    for (int k = 0; k < 2; k++) {
        base();
        cond_put(&T, 1, 0x26, 5);
        A.alignment = (uint8_t)(k == 0 ? 0x40 : 0);
        EXPECT_TRUE(need_is(k == 0 ? 6 : 8));
        base();
        A.class_bits = 8;
        A.alignment = (uint8_t)(k == 0 ? 0x40 : 0);
        EXPECT_TRUE(need_is(k == 0 ? 6 : 8));
        base();
        cond_put(&T, 1, 0x28, 5);
        A.alignment = (uint8_t)(k == 0 ? 0x10 : 0);
        EXPECT_TRUE(need_is(k == 0 ? 6 : 8));
    }
    base();
    cond_put(&T, 1, 0x0C, 5);
    EXPECT_TRUE(need_is(11));
    base();
    cond_put(&T, 1, 6, 5);
    EXPECT_TRUE(need_is(12));
    base();
    cond_put(&T, 1, 0x25, 5);
    W.use = 1;
    EXPECT_TRUE(need_is(21));
    W.hit_bonus = 1;
    EXPECT_TRUE(need_is(6));
    W.use = 0;
    W.hit_bonus = 0;
    EXPECT_TRUE(need_is(8));
    base();
    W.slayer_bonus = 3;
    W.slayer_mask = 0x0C;
    T.creature_bits = 0x0D;
    EXPECT_TRUE(need_is(2));
    T.creature_bits = 0x04;
    EXPECT_TRUE(need_is(8));
    W.slayer_mask = 0;
    EXPECT_TRUE(need_is(2));
    W.slayer_bonus = 0;
    EXPECT_TRUE(need_is(8));
    const uint16_t resist[2] = {2, 4};
    for (int k = 0; k < 2; k++) {
        base();
        T.resistance = resist[k];
        EXPECT_TRUE(need_is(99));
        EXPECT_EQ(N(1), N(res.unaffected));
    }
    T.resistance = 2;
    W.hit_bonus = 1;
    EXPECT_TRUE(need_is(6));
    base();
    T.hit_plus_needed = 2;
    W.hit_bonus = 1;
    EXPECT_TRUE(need_is(99));
    EXPECT_EQ(N(1), N(res.unaffected));
    W.hit_bonus = 2;
    EXPECT_TRUE(need_is(4));
    base();
    T.resistance = 2;
    uint16_t s = seed_for(19, 20);
    EXPECT_EQ(N(0), N(run(s, 1, 0, false)));
    EXPECT_EQ(N(0), N(res.unaffected));
    EXPECT_EQ(N(m_after(s, 1)), N(g_rand.seed));
    base();
    T.immunity = 2;
    EXPECT_TRUE(need_is(12));
    base();
    A.thac0 = 5;
    T.ac_bonus = -3;
    EXPECT_TRUE(need_is(1));
    base();
    A.thac0 = 11;
    T.ac_bonus = 0;
    EXPECT_TRUE(need_is(1));
}

// ------------------------------------------------------------------------------ AT-10-AT-14: the
// damage

static const int hit_d8[2] = {20, 8};

// A hit (the roll 19) whose d8 is v (0: any); the damage dice d8 (large) and d6 (small).
static uint16_t hit_seed(int v)
{
    const int want[2] = {20, v};
    return vals_seed(hit_d8, want, 2);
}

// The value of draw k from seed as draw x sides / 8000h + 1.
static int val_at(uint16_t seed, int k, int sides)
{
    uint32_t m = seed;
    for (int i = 0; i < k; i++) {
        (void)m_draw(&m);
    }
    return (int32_t)m_draw(&m) * sides / 0x8000 + 1;
}

// One hit with damage on the base made to deal (damage_sm 1d6), target hp 100: d is 100 - hp.
static int16_t dealt(uint16_t seed)
{
    T.hp = 100;
    (void)run(seed, 1, 0, true);
    return (int16_t)(100 - t_out.hp);
}

// AT-10: small 0, 1: the d8, the d6; damage_sm's count 0 with damage_l set: a hit, hp kept, no
// damage draw; the attacker's 16h, 2Ah at d 7: 10, 4; 3Eh over two blows: each "THE SHOCKING
// GRASP GOES OFF." and + 1d8 + 5 (3Eh kept: line 523); a backstab at levels 3, 4, 8: x 1, 2, 3;
// hit_bonus 2 with a fitting slayer 3 and STR 18 exc_str 100: + 2 + 3 + 6 (line 520); the target's
// resistance 20h with traits 0, 10h: /2, whole; immunity 1000h: 0, whole; 2000h with 10h, 0: 0,
// whole; resistance 80h: /2; 40h with 0, 10h: x 2, whole; 20h | 80h at d 7: 1; damage_l of count
// 0 at STR 3 (-1): d -1 (hp + 1, damage -1, unaffected 1), with resistance 20h 0 (-1 / 2); STONE
// SKIN (35h) at 2: d 0, 35h at 1, "STONE SKIN REPELLS THE ATTACK", unaffected 1.
UTEST(attack, AT_10_damage)
{
    ASSERT_TRUE(att_scene("at10"));
    base();
    W.damage_sm = (DICE){6, 1, 0};
    uint16_t s = hit_seed(0);
    EXPECT_EQ(N(val_at(s, 1, 8)), N(dealt(s)));
    EXPECT_EQ(N(100 - t_out.hp), N(res.damage));
    EXPECT_EQ(N(m_after(s, 2)), N(g_rand.seed));
    T.small = 1;
    EXPECT_EQ(N(val_at(s, 1, 6)), N(dealt(s)));
    base();
    EXPECT_EQ(N(0), N(dealt(s)));
    EXPECT_EQ(N(1), N(res.hits));
    EXPECT_EQ(N(0), N(res.damage));
    EXPECT_EQ(N(m_after(s, 1)), N(g_rand.seed));

    base();
    W.damage_sm = (DICE){6, 1, 0};
    uint16_t s7 = hit_seed(7);
    cond_put(&A, 0, 0x16, 3);
    EXPECT_EQ(N(10), N(dealt(s7)));
    cond_put(&A, 0, 0x2A, 3);
    EXPECT_EQ(N(4), N(dealt(s7)));

    ASSERT_TRUE(att_scene("at10b"));
    W.damage_sm = (DICE){6, 1, 0};
    W.attacks = 2;
    cond_put(&A, 0, 0x3E, 3);
    const int sides6[6] = {20, 8, 8, 20, 8, 8};
    const int want6[6] = {20, 0, 0, 20, 0, 0};
    uint16_t sg = vals_seed(sides6, want6, 6);
    int v[6];
    draw_vals(sg, sides6, 6, v);
    EXPECT_EQ(N(v[1] + v[2] + 5 + v[4] + v[5] + 5), N(dealt(sg)));
    EXPECT_EQ(N(2), N(res.hits));
    EXPECT_EQ(N(1), N(char_has_condition(&a_out, 0x3E)));
    EXPECT_TRUE(line_is(0, "THE SHOCKING GRASP GOES OFF.", 0x0F));
    EXPECT_TRUE(line_is(1, "THE SHOCKING GRASP GOES OFF.", 0x0F));
    EXPECT_EQ(N(m_after(sg, 6)), N(g_rand.seed));

    const uint8_t levels[3] = {3, 4, 8};
    for (int k = 0; k < 3; k++) {
        base();
        W.damage_sm = (DICE){6, 1, 0};
        A.class_bits = 0x40;
        A.level = levels[k];
        EXPECT_EQ(N(7 * (k + 1)), N(dealt(s7)));
    }
    base();
    W.damage_sm = (DICE){6, 1, 0};
    W.hit_bonus = 2;
    W.slayer_bonus = 3;
    W.slayer_mask = 4;
    T.creature_bits = 4;
    A.abilities[0] = 18;
    A.exc_str[0] = 100;
    EXPECT_EQ(N(7 + 2 + 3 + 6), N(dealt(s7)));

    typedef struct Row {
        uint16_t resistance, immunity;
        uint8_t traits;
        int want;
    } Row;
    const Row rows[11] = {
        {0x20, 0, 0, 3},      {0x20, 0, 0x10, 7}, {0, 0x1000, 0, 0}, {0, 0x1000, 0x10, 7},
        {0, 0x2000, 0x10, 0}, {0, 0x2000, 0, 7},  {0x80, 0, 0, 3},   {0x40, 0, 0, 14},
        {0x40, 0, 0x10, 7},   {0xA0, 0, 0, 1},    {0, 0, 0, 7},
    };
    for (int k = 0; k < 11; k++) {
        base();
        W.damage_sm = (DICE){6, 1, 0};
        W.traits = rows[k].traits;
        T.resistance = rows[k].resistance;
        T.immunity = rows[k].immunity;
        EXPECT_EQ(N(rows[k].want), N(dealt(s7)));
        EXPECT_EQ(N(rows[k].want == 0 ? 1 : 0), N(res.unaffected));
    }
    for (int k = 0; k < 2; k++) {
        base();
        W.damage_sm = (DICE){6, 1, 0};
        W.damage_l = (DICE){8, 0, 0};
        A.abilities[0] = 3;
        T.resistance = (uint16_t)(k == 0 ? 0 : 0x20);
        EXPECT_EQ(N(k == 0 ? -1 : 0), N(dealt(s)));
        EXPECT_EQ(N(k == 0 ? -1 : 0), N(res.damage));
        EXPECT_EQ(N(1), N(res.unaffected));
        EXPECT_EQ(N(m_after(s, 1)), N(g_rand.seed));
    }
    ASSERT_TRUE(att_scene("at10c"));
    W.damage_sm = (DICE){6, 1, 0};
    cond_put(&T, 4, 0x35, 2);
    EXPECT_EQ(N(0), N(dealt(s7)));
    EXPECT_EQ(N(1), N(char_condition_duration(&t_out, 0x35)));
    EXPECT_EQ(N(1), N(res.unaffected));
    EXPECT_TRUE(line_is(0, "STONE SKIN REPELLS THE ATTACK", 0x0F));
}

// [DR-1.0.1 #314] The save number of a class-group-0 record (class 0 or 4) with save_bonus 0 and
// no condition or immunity that changes it: base - floor(level x k / 4096), CP_314 C-2's group 0.
static int save_model(int category, int level)
{
    static const int bases[5][2] = {
        {14, 0xA5B}, {16, 0xA5B}, {15, 0xA5B}, {17, 0xC3D}, {17, 0xA5B}};
    return bases[category][0] - level * bases[category][1] / 4096;
}

// AT-11: the slot (2 used; slot 0 holds every flag): flags_a 40h: one draw more, no 22h
// ([DR-1.0.1 #314] the draw at the target's number n (11, save_model), AR-1's other leg); flags_c
// 20h at the target's STR 5, 1, 0: 4 "ORC FEELS WEAKER.", 0 "ORC FADES AWAY." and hp -11 - d,
// nothing; flags_a 100h, 200h, 300h on a fighter of level 6: "ORC LOSES 1 LEVELS!", "... 2
// LEVELS!", both in order, the hp healed to hp_max before d; flags_b 200h: 30h for 0, "ORC IS
// SLOWED" (4); all on one blow: the messages in C-2's order; slot 0's flags with slot 2 clear:
// none.
UTEST(attack, AT_11_slot)
{
    typedef struct Row {
        uint16_t a, b, c;
        uint8_t str;
    } Row;
    const Row rows[9] = {
        {0x40, 0, 0, 5},  {0, 0, 0x20, 5},  {0, 0, 0x20, 1},
        {0, 0, 0x20, 0},  {0x100, 0, 0, 5}, {0x200, 0, 0, 5},
        {0x300, 0, 0, 5}, {0, 0x200, 0, 5}, {0x340, 0x200, 0x20, 5},
    };
    for (int k = 0; k < 10; k++) {
        ASSERT_TRUE(att_scene("at11"));
        W.damage_sm = (DICE){6, 1, 0};
        A.attacks[0].flags_a = 0x340;
        A.attacks[0].flags_b = 0x200;
        A.attacks[0].flags_c = 0x20;
        T.class_bits = 4;
        T.level = 6;
        T.abilities[3] = 10;
        T.hp_max = 40;
        T.hp = 30;
        const Row none = {0, 0, 0, 5};
        const Row *r = k < 9 ? &rows[k] : &none;
        A.attacks[2].flags_a = r->a;
        A.attacks[2].flags_b = r->b;
        A.attacks[2].flags_c = r->c;
        T.abilities[0] = r->str;
        static const int sides3[3] = {20, 8, 20};
        const int want3[3] = {20, 0, save_model(0, 6) + 1}; // [DR-1.0.1 #314] the roll n
        uint16_t s = vals_seed(sides3, want3, 3);
        int d = val_at(s, 1, 8);
        (void)run(s, 1, 2, true);
        uint32_t m = m_after(s, 2);
        CHARACTER want = T;
        if ((r->a & 0x40) != 0) {
            (void)m_draw(&m);
        }
        if ((r->a & 0x100) != 0) {
            drain_model(&want, 1, &m);
        }
        if ((r->a & 0x200) != 0) {
            drain_model(&want, 2, &m);
        }
        EXPECT_EQ(N(m), N(g_rand.seed));
        EXPECT_EQ(N(0), N(char_has_condition(&t_out, 0x22)));
        EXPECT_EQ(N(want.level), N(t_out.level));
        int line = 0;
        if (r->c != 0 && r->str > 1) {
            EXPECT_EQ(N(r->str - 1), N(t_out.abilities[0]));
            EXPECT_TRUE(line_is(line++, "ORC FEELS WEAKER.", 0x0F));
        } else if (r->c != 0 && r->str == 1) {
            EXPECT_EQ(N(0), N(t_out.abilities[0]));
            EXPECT_TRUE(line_is(line++, "ORC FADES AWAY.", 0x0F));
            EXPECT_EQ(N(-11 - d), N(t_out.hp));
        } else {
            EXPECT_EQ(N(r->str), N(t_out.abilities[0]));
        }
        if ((r->a & 0x100) != 0) {
            EXPECT_TRUE(line_is(line++, "ORC LOSES 1 LEVELS!", 0x0E));
        }
        if ((r->a & 0x200) != 0) {
            EXPECT_TRUE(line_is(line++, "ORC LOSES 2 LEVELS!", 0x0E));
        }
        if ((r->a & 0x300) != 0) {
            EXPECT_EQ(N(want.hp_max - d), N(t_out.hp));
        }
        if (r->b != 0) {
            EXPECT_EQ(N(1), N(char_has_condition(&t_out, 0x30)));
            EXPECT_EQ(N(0), N(char_condition_duration(&t_out, 0x30)));
            EXPECT_TRUE(line_is(line++, "ORC IS SLOWED", 0x04));
        } else {
            EXPECT_EQ(N(0), N(char_has_condition(&t_out, 0x30)));
        }
        EXPECT_EQ(N(line), N(g_otc.msg_line));
    }
}

// AT-12: VAMPIRIC TOUCH (the attacker's 27h) on a living target at levels 12 and 13: 12d6 both,
// d + r, the attacker's hp + r past hp_max (line 525), "VAMPIRIC TOUCH IS USED.", 27h cleared; on
// an undead (200h): no dice, 27h cleared. MIRROR IMAGE (the target's 3Bh) at 3 with draws giving 2
// and 1: d 0, 3Bh at 2, "A MIRROR IMMAGE IS HIT." / the damage stands, 3Bh at 3; at 1: always hit,
// 3Bh cleared. CHILL TOUCH (the attacker's 38h): a living target + 1d4 + 1 ([DR-1.0.1 #314] the
// undead's save is AR-2's). The target's 19h, 1Ah: the attacker's hp - d, foe_bits
// 800h, "HERO, 7 DAMAGE BOUNCES INTO YOU!", the target's hp - d too. ARMOUR (the target's 9) at 5
// with d 3, 4, 5, 6: 9 at 2, 1, cleared, cleared, the target's hp - d each time (line 525).
UTEST(attack, AT_12_conditions)
{
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(att_scene("at12"));
        W.damage_sm = (DICE){6, 1, 0};
        cond_put(&A, 1, 0x27, 3);
        A.level = (uint8_t)(k == 0 ? 12 : 13);
        T.creature_bits = (uint16_t)(k == 2 ? 0x200 : 0);
        uint16_t s = hit_seed(0);
        int r = 0;
        for (int i = 0; k < 2 && i < 12; i++) {
            r += val_at(s, 2 + i, 6);
        }
        EXPECT_EQ(N(val_at(s, 1, 8) + r), N(dealt(s)));
        EXPECT_EQ(N(30 + r), N(a_out.hp));
        EXPECT_EQ(N(0), N(char_has_condition(&a_out, 0x27)));
        EXPECT_EQ(N(m_after(s, k < 2 ? 14 : 2)), N(g_rand.seed));
        EXPECT_EQ(N(k < 2 ? 1 : 0), N(g_otc.msg_line));
        if (k < 2) {
            EXPECT_TRUE(line_is(0, "VAMPIRIC TOUCH IS USED.", 0x0F));
        }
    }
    const int sides3[3] = {20, 8, 3};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(att_scene("at12m"));
        W.damage_sm = (DICE){6, 1, 0};
        uint8_t dur = (uint8_t)(k < 2 ? 3 : 1);
        cond_put(&T, 2, 0x3B, dur);
        const int want3[3] = {20, 0, k == 0 ? 3 : k == 1 ? 2 : 0};
        uint16_t s = vals_seed(sides3, want3, 3);
        bool image = k != 1;
        EXPECT_EQ(N(image ? 0 : val_at(s, 1, 8)), N(dealt(s)));
        EXPECT_EQ(N(k == 0 ? 2 : k == 1 ? 3 : 0), N(char_condition_duration(&t_out, 0x3B)));
        EXPECT_EQ(N(k == 2 ? 0 : 1), N(char_has_condition(&t_out, 0x3B)));
        EXPECT_EQ(N(image ? 1 : 0), N(g_otc.msg_line));
        if (image) {
            EXPECT_TRUE(line_is(0, "A MIRROR IMMAGE IS HIT.", 0x0F));
        }
        EXPECT_EQ(N(m_after(s, 3)), N(g_rand.seed));
    }
    {
        ASSERT_TRUE(att_scene("at12c"));
        W.damage_sm = (DICE){6, 1, 0};
        cond_put(&A, 1, 0x38, 3);
        uint16_t s = hit_seed(0);
        EXPECT_EQ(N(val_at(s, 1, 8) + val_at(s, 2, 4) + 1), N(dealt(s)));
        EXPECT_EQ(N(0), N(char_has_condition(&t_out, 8)));
        EXPECT_EQ(N(m_after(s, 3)), N(g_rand.seed));
    }
    const uint8_t shields[2] = {0x19, 0x1A};
    uint16_t s7 = hit_seed(7);
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(att_scene("at12f"));
        W.damage_sm = (DICE){6, 1, 0};
        cond_put(&T, 3, shields[k], 4);
        EXPECT_EQ(N(7), N(dealt(s7)));
        EXPECT_EQ(N(23), N(a_out.hp));
        EXPECT_EQ(N(0x800), N(a_out.foe_bits & 0x800));
        EXPECT_TRUE(line_is(0, "HERO, 7 DAMAGE BOUNCES INTO YOU!", 0x0F));
    }
    for (int d = 3; d <= 6; d++) {
        ASSERT_TRUE(att_scene("at12a"));
        W.damage_sm = (DICE){6, 1, 0};
        W.damage_l = (DICE){1, 1, (uint8_t)(d - 1)};
        cond_put(&T, 5, 9, 5);
        EXPECT_EQ(N(d), N(dealt(seed_for(19, 20))));
        EXPECT_EQ(N(d < 5 ? 1 : 0), N(char_has_condition(&t_out, 9)));
        EXPECT_EQ(N(d < 5 ? 5 - d : 0), N(char_condition_duration(&t_out, 9)));
    }
}

// One hit of d (damage_l 1d1 + d - 1) on the target at hp0 against side; the order's side sums 10.
static void outcome(int hp0, int d, int16_t side)
{
    W.damage_sm = (DICE){6, 1, 0};
    W.damage_l = (DICE){1, 1, (uint8_t)(d - 1)};
    T.hp = (int16_t)hp0;
    g_otc.enemy_levels = 10;
    g_otc.crew_levels = 10;
    (void)run(seed_for(19, 20), side, 0, true);
}

// AT-13: the outcomes, the target's level 2: hp0 5 with d 5: hp 0, injured; d 6: hp -1, killed,
// the side's sum 8 (side 1 enemy_levels, side 0 crew_levels); hp0 0 with d 3: injured, no level;
// d 0 (stoneskin): unaffected; a backstab's hit: "BACKSTABBED"; disabled (22h) in melee, hp0 5:
// hp -10, killed, the side's sum 8; hp0 0, side 1: hp -10, not killed, crew_levels 8 (line 522);
// disabled with a missile: the normal path; crew_levels 1: -1; 33h cleared with d 1 or more, kept
// with d 0. The damage and foe_bits 800h each time.
UTEST(attack, AT_13_outcomes)
{
    ASSERT_TRUE(att_scene("at13"));
    for (int side = 1; side >= 0; side--) {
        base();
        outcome(5, 5, (int16_t)side);
        EXPECT_EQ(N(0), N(t_out.hp));
        EXPECT_EQ(N(1), N(res.injured));
        EXPECT_EQ(N(0), N(res.killed));
        EXPECT_EQ(N(5), N(res.damage));
        EXPECT_EQ(N(0x800), N(t_out.foe_bits));
        outcome(5, 6, (int16_t)side);
        EXPECT_EQ(N(-1), N(t_out.hp));
        EXPECT_EQ(N(1), N(res.killed));
        EXPECT_EQ(N(0), N(res.injured));
        EXPECT_EQ(N(side == 1 ? 8 : 10), N(g_otc.enemy_levels));
        EXPECT_EQ(N(side == 0 ? 8 : 10), N(g_otc.crew_levels));
    }
    base();
    outcome(0, 3, 1);
    EXPECT_EQ(N(-3), N(t_out.hp));
    EXPECT_EQ(N(1), N(res.injured));
    EXPECT_EQ(N(10), N(g_otc.enemy_levels));
    base();
    cond_put(&T, 0, 0x35, 3);
    outcome(5, 4, 1);
    EXPECT_EQ(N(1), N(res.unaffected));
    EXPECT_EQ(N(5), N(t_out.hp));
    base();
    A.class_bits = 0x40;
    outcome(9, 1, 1);
    EXPECT_STREQ("BACKSTABBED", res.verb);
    for (int side = 1; side >= 0; side--) {
        base();
        cond_put(&T, 0, 0x22, 99);
        outcome(5, 2, (int16_t)side);
        EXPECT_EQ(N(-10), N(t_out.hp));
        EXPECT_EQ(N(1), N(res.killed));
        EXPECT_EQ(N(side == 1 ? 8 : 10), N(g_otc.enemy_levels));
        EXPECT_EQ(N(side == 0 ? 8 : 10), N(g_otc.crew_levels));
    }
    base();
    cond_put(&T, 0, 0x22, 99);
    outcome(0, 2, 1);
    EXPECT_EQ(N(-10), N(t_out.hp));
    EXPECT_EQ(N(0), N(res.killed));
    EXPECT_EQ(N(10), N(g_otc.enemy_levels));
    EXPECT_EQ(N(8), N(g_otc.crew_levels));
    base();
    cond_put(&T, 0, 0x22, 99);
    W.use = 1;
    outcome(5, 2, 1);
    EXPECT_EQ(N(3), N(t_out.hp));
    EXPECT_EQ(N(1), N(res.injured));
    base();
    W.damage_sm = (DICE){6, 1, 0};
    W.damage_l = (DICE){1, 1, 5};
    T.hp = 5;
    g_otc.crew_levels = 1;
    (void)run(seed_for(19, 20), 0, 0, true);
    EXPECT_EQ(N(-1), N(g_otc.crew_levels));
    for (int k = 0; k < 2; k++) {
        base();
        cond_put(&T, 6, 0x33, 4);
        if (k == 1) {
            cond_put(&T, 7, 0x35, 3);
        }
        outcome(9, 2, 1);
        EXPECT_EQ(N(k), N(char_has_condition(&t_out, 0x33)));
    }
}

// AT-14: one blow, the attacker with 3Eh, 27h and 38h (level 5), the target with 3Bh at 3 and
// slot 0's 40h, damage_l 2d6: the stream in D-10's order: the roll, the 2d6, 3Eh's d8, the
// paralysis draw, VAMPIRIC TOUCH's 5d6, the mirror draw (not the image), CHILL TOUCH's d4: d and
// the attacker's hp from those draws; the same with r NULL, nothing written through it.
// [DR-1.0.1 #314] The paralysis draw is the roll 12, below the target's real number 13
// (save_model): 22h for 99, one draw, the stream unchanged (CP_314 §4).
UTEST(attack, AT_14_stream)
{
    const int sides[12] = {20, 6, 6, 8, 20, 6, 6, 6, 6, 6, 3, 4};
    const int want[12] = {20, 0, 0, 0, save_model(0, 2), 0, 0, 0, 0, 0, 1, 0};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(att_scene("at14"));
        W.damage_sm = (DICE){6, 1, 0};
        W.damage_l = (DICE){6, 2, 0};
        cond_put(&A, 0, 0x3E, 3);
        cond_put(&A, 1, 0x27, 3);
        cond_put(&A, 2, 0x38, 3);
        cond_put(&T, 0, 0x3B, 3);
        A.attacks[0].flags_a = 0x40;
        T.hp = 200;
        uint16_t s = vals_seed(sides, want, 12);
        int v[12];
        draw_vals(s, sides, 12, v);
        int vamp = v[5] + v[6] + v[7] + v[8] + v[9];
        (void)run(s, 1, 0, k == 0);
        EXPECT_EQ(N(v[1] + v[2] + v[3] + 5 + vamp + v[11] + 1), N(200 - t_out.hp));
        EXPECT_EQ(N(30 + vamp), N(a_out.hp));
        EXPECT_EQ(N(m_after(s, 12)), N(g_rand.seed));
        EXPECT_EQ(N(99), N(char_condition_duration(&t_out, 0x22)));
        EXPECT_EQ(N(k == 0 ? 200 - t_out.hp : 0), N(res.damage));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(res.hits));
        EXPECT_EQ(N(0), N(box_n));
    }
}

// [DR-1.0.1 #314] AR-1 (CP_314 §4, CP_313 Appendix A): slot 0's flags_a 40h on a class-4 target of
// level 6, whose number n is save_model's 11 (category 0): the roll n - 1 paralyses (22h for 99,
// "ORC IS PARALYZED." 0Fh), the roll n does not; three draws each.
UTEST(attack, AR_1_paralysis)
{
    const int n = save_model(0, 6);
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(att_scene("ar1"));
        W.damage_sm = (DICE){6, 1, 0};
        A.attacks[0].flags_a = 0x40;
        T.class_bits = 4;
        T.level = 6;
        T.hp = 30;
        T.hp_max = 30;
        static const int sides3[3] = {20, 8, 20};
        const int want3[3] = {20, 0, n - 1 + k + 1};
        uint16_t s = vals_seed(sides3, want3, 3);
        (void)run(s, 1, 0, true);
        EXPECT_EQ(N(m_after(s, 3)), N(g_rand.seed));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(char_has_condition(&t_out, 0x22)));
        EXPECT_EQ(N(k == 0 ? 99 : 0), N(char_condition_duration(&t_out, 0x22)));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(g_otc.msg_line));
        if (k == 0) {
            EXPECT_TRUE(line_is(0, "ORC IS PARALYZED.", 0x0F));
        }
    }
}

// [DR-1.0.1 #314] AR-2 (CP_314 §4, CP_313 Appendix A): the attacker's 38h (CHILL TOUCH) on an
// undead (creature_bits 200h, class 0, level 2), whose number n (category 4) is save_model's 16:
// the roll n - 1 drops a 1d4 draw and gives 8 for round + 1 (round 0: 1; round 255: 0), the roll n
// nothing; the damage the d8 alone.
UTEST(attack, AR_2_chill_save)
{
    const int n = save_model(4, 2);
    const int16_t rounds[3] = {0, 0, 255};
    const int rolls[3] = {n - 1, n, n - 1};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(att_scene("ar2"));
        W.damage_sm = (DICE){6, 1, 0};
        cond_put(&A, 1, 0x38, 3);
        T.creature_bits = 0x200;
        g_otc.round = rounds[k];
        static const int sides3[3] = {20, 8, 20};
        const int want3[3] = {20, 0, rolls[k] + 1};
        uint16_t s = vals_seed(sides3, want3, 3);
        bool saved_not = rolls[k] < n;
        EXPECT_EQ(N(val_at(s, 1, 8)), N(dealt(s)));
        EXPECT_EQ(N(m_after(s, saved_not ? 4 : 3)), N(g_rand.seed));
        EXPECT_EQ(N(saved_not ? 1 : 0), N(char_has_condition(&t_out, 8)));
        EXPECT_EQ(N(saved_not ? (uint8_t)(rounds[k] + 1) : 0),
                  N(char_condition_duration(&t_out, 8)));
    }
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_attack: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
