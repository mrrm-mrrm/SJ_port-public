// [DR-1.0.1 #308] [DR-1.0.1 #313] deck.move (TA-1.0.1.10 §4.1, §4.2, §4.6, §4.11, §8, AD-4, AD-9,
// AD-12; GD-1.0.1 RL-1, RL-4, PD-59, AC-32; coding plan CP_308 §4): game/deck's movement and the
// members' records, combat_enemy_adjacent, the eight figure_step_check_* and figure_move_*,
// figure_cell_enter, figure_member_read, figure_member_write, deck_member_write_merged,
// combat_active_read and combat_turn_begin (SJ_decomp src/otc/CODE_04E2.c; docs/game/otc-fight.md
// "A turn, part 1: the active figure", "Movement", "Doors", "Quirks (part 1)"; docs/formats/CHR.md,
// OML.md).
//
// Every case starts from the program images ([maintenance #389] no hook), in a scratch folder
// of the test's own: BOARD.CRW (202 records "M<k>") and OPCREW.CRW (its count word 300, then 300
// records "E<k>") in the hand-off store, opened 'c' as combat_init opens them; DNG0.OML (level 0:
// 20 x 30, area 1, stairs 08h at (10, 8); level -1: 24 x 26, area 3, stairs 28h at (10, 8)) and
// DNG1.OML (level 0: 22 x 28, area 5) in the installation, opened as enemy_map_file and map_file,
// level 0 of DNG0 read into a map from mem_alloc. The active figure is figure 0 of 4, ours, at
// (8, 8); the view cell 105 (column and row 5), view_row and view_col 3, margin 2, phase 1, 5
// moves. The expected values come from the test's own models: CHR.md's field table, the coding
// plan's arithmetic (CP_308 C-2), the test's own records through world_character_write and its own
// level files; nothing expected is computed by src/. The rule functions run on a local OtcState
// (DM-24), g_otc's bytes compared before and after. [DR-1.0.1 #310] DM-25 checks GD-1.0.1 PD-88's
// block in combat_active_read (coding plan CP_310 §4, D-9). [DR-1.0.1 #313] combat_weapon_get is
// ported (coding plan CP_313 §4): the scene gains ITEMS.ITM in the installation (records 0-15:
// id k; 5 SWORD, 7 BOW, 9 a weapon whose names fill their 31 bytes), opened as items_file, and an
// item block per crew record (16 entries, zero but where a case sets them); DM-21 sees "NOT
// READIED" for a player's combatant and "HAND" for the computer's, DM-26 the weapon's names, DMX-8
// and DMX-9 combat_turn_begin's name guard.
//
// Built a second time with DECK_MOVE_EXITS as test_deck_move_exits, whose move_exit cases end the
// process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each writes
// "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture). main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #376] MV-1, MV-2 (TA-1.0.1.12 §4.10, §10 T-3.4; GD-1.0.1 RL-14; coding plan CP_376
// §4): the call hook's record, set by start, holds every call Mel reports. Each of the eight moves
// plays its step's sound 10 with the sound on and none off; figure_cell_enter's closed door, in a
// fight or a walk, sound 37 after it; an open door or floor none.
//
// [maintenance #389] deck_unported and its test hook are gone with the last stub (TA-1.0.1.10
// §4.12; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// [DR-1.0.1 #376]
#include "audio/audio.h"
#include "audio/audio_test.h"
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

// The level's size, the crew files' records, OML.md's sizes, the screen, CHR.md's record.
enum {
    W = 20,
    H = 30,
    BOARD_N = 202,
    OPCREW_N = 300,
    SLOTS = 256,
    TABLE = SLOTS * 4,
    HEADER = 22,
    CELL = 3,
    SW = 320,
    SH = 200,
    PIX = 24,
    TILE = 0x249,
    MS = 1000000,
    REC = CHARACTER_SIZE
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static char root[PATH_LEN];
static char game[PATH_LEN];
static char save_dir[PATH_LEN];
static char current[PATH_LEN];

// ------------------------------------------------------------------------------ the fixture

// [DR-1.0.1 #376] The call hook's record (TA-1.0.1.12 §4.10; coding plan CP_376 D-1, CP_375 D-1):
// every call Mel reports, the first REC_MAX kept and all counted in g_rec_n. The fixture's start
// clears it and sets the hook; rec_slice gives the kept calls [from, to) as "init", "shutdown",
// "play <n>", "stop" and "sound <n>" joined by spaces ("" for none), rec_text the whole record.
enum { REC_MAX = 4096 };
static AudioCall g_rec[REC_MAX];
static int g_rec_n;

static void rec_hook(const AudioCall *call, void *ctx)
{
    (void)ctx;
    if (g_rec_n < REC_MAX) {
        g_rec[g_rec_n] = *call;
    }
    g_rec_n++;
}

static void rec_start(void)
{
    g_rec_n = 0;
    audio_test_set_call_hook(rec_hook, NULL);
}

#ifndef DECK_MOVE_EXITS
static const char *rec_slice(int from, int to)
{
    static char text[REC_MAX * 14 + 1];
    static const char *const names[] = {"init", "shutdown", "play", "stop", "sound"};
    size_t n = 0;
    text[0] = '\0';
    for (int i = from < 0 ? 0 : from; i < to && i < REC_MAX; i++) {
        const AudioCall *c = &g_rec[i];
        const char *sep = n == 0 ? "" : " ";
        int k = c->kind == AUDIO_CALL_MUSIC_PLAY || c->kind == AUDIO_CALL_SOUND_PLAY
                    ? snprintf(text + n, sizeof text - n, "%s%s %d", sep, names[c->kind], c->number)
                    : snprintf(text + n, sizeof text - n, "%s%s", sep, names[c->kind]);
        if (k < 0 || (size_t)k >= sizeof text - n) {
            break;
        }
        n += (size_t)k;
    }
    return text;
}

static const char *rec_text(void) { return rec_slice(0, g_rec_n); }
#endif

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
    rec_start(); // [DR-1.0.1 #376]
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

// The crew record k of a file ('M' BOARD.CRW, 'E' OPCREW.CRW): name "<p><k>", hp 10 + k % 50,
// hp_max 60 + k % 30, ac_bonus k % 7 - 3, item_ids k x 16 + j (+ 5000 for 'E'), conditions
// {1 + k % 40, 1 + k % 9} and {40h + k % 40, 7}, move 12.
static void record_make(char p, int k, CHARACTER *c)
{
    memset(c, 0, sizeof *c);
    snprintf(c->name, sizeof c->name, "%c%d", p, k);
    c->hp = (int16_t)(10 + k % 50);
    c->hp_max = (int16_t)(60 + k % 30);
    c->ac_bonus = (int8_t)(k % 7 - 3);
    for (int j = 0; j < 16; j++) {
        c->item_ids[j] = (int16_t)(k * 16 + j + (p == 'E' ? 5000 : 0));
    }
    c->conditions[0].code = (uint8_t)(1 + k % 40);
    c->conditions[0].duration = (uint8_t)(1 + k % 9);
    c->conditions[1].code = (uint8_t)(0x40 + k % 40);
    c->conditions[1].duration = 7;
    c->move = 12;
}

// The crew files in the hand-off store: BOARD.CRW's 202 records, OPCREW.CRW's count word and 300.
static bool crew_files_make(void)
{
    uint8_t rec[REC];
    FILEOBJ *f = file_open("BOARD.CRW", "w");
    if (f == NULL) {
        return false;
    }
    for (int k = 0; k < BOARD_N; k++) {
        CHARACTER c;
        record_make('M', k, &c);
        world_character_write(&c, rec);
        if (file_write(f, rec, REC) != REC) {
            file_close(f);
            return false;
        }
    }
    file_close(f);
    f = file_open("OPCREW.CRW", "w");
    if (f == NULL) {
        return false;
    }
    const uint8_t count[2] = {OPCREW_N & 0xFF, OPCREW_N >> 8};
    if (file_write(f, count, 2) != 2) {
        file_close(f);
        return false;
    }
    for (int k = 0; k < OPCREW_N; k++) {
        CHARACTER c;
        record_make('E', k, &c);
        world_character_write(&c, rec);
        if (file_write(f, rec, REC) != REC) {
            file_close(f);
            return false;
        }
    }
    file_close(f);
    return true;
}

// A level of a test DNG file: its number, size and area, its tiles' base, a special cell's flags.
typedef struct Level {
    int16_t level;
    uint8_t w, h, area, tile;
    int sx, sy;
    uint8_t sflags;
} Level;

static const Level dng0_l0 = {0, W, H, 1, 0x00, 10, 8, 0x08};
static const Level dng0_lm1 = {-1, 24, 26, 3, 0x40, 10, 8, 0x28};
static const Level dng1_l0 = {0, 22, 28, 5, 0x80, -1, -1, 0};

// The test's model of a level's cell: tile base + x + y, the special cell's flags, the area.
static OML_CELL cell_want(const Level *l, int x, int y)
{
    OML_CELL c;
    c.tile = (uint8_t)(l->tile + x + y);
    c.flags = x == l->sx && y == l->sy ? l->sflags : 0;
    c.area = l->area;
    return c;
}

static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

// The DNG file name of n levels in the installation (OML.md): the slot table, FFFFFFFFh unused,
// level l at slot l or 80h - l; each header then its cells, no animated dressing, no dressing.
static bool dng_put(const char *name, const Level *const *levels, int n)
{
    size_t total = TABLE;
    for (int i = 0; i < n; i++) {
        total += HEADER + (size_t)levels[i]->w * levels[i]->h * CELL;
    }
    uint8_t *b = malloc(total);
    if (b == NULL) {
        return false;
    }
    memset(b, 0xFF, TABLE);
    size_t at = TABLE;
    for (int i = 0; i < n; i++) {
        const Level *l = levels[i];
        int slot = l->level < 0 ? 0x80 - l->level : l->level;
        put_le32(b + (size_t)slot * 4, (uint32_t)at);
        uint8_t *p = b + at;
        memset(p, 0, HEADER);
        p[5] = l->w;
        p[6] = l->h;
        for (int y = 0; y < l->h; y++) {
            for (int x = 0; x < l->w; x++) {
                OML_CELL c = cell_want(l, x, y);
                uint8_t *q = p + HEADER + ((size_t)y * l->w + (size_t)x) * CELL;
                q[0] = c.tile;
                q[1] = c.flags;
                q[2] = c.area;
            }
        }
        at += HEADER + (size_t)l->w * l->h * CELL;
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game, name);
    bool ok = host_save_file(path, b, total);
    free(b);
    return ok;
}

static FIGURE figs[4];
static COMBAT_ORDER order[2];
static CHARACTER hero;

// [DR-1.0.1 #313] The items (CP_313 §4): ITEMS.ITM's 16 records, id k; 5 SWORD (a weapon, generic
// "SWORD", name "SWORD +1"), 7 BOW (a weapon, use 1 | 40h, generic "BOW", name "LONG BOW +1"), 9 a
// weapon whose name and generic name fill their 31 bytes with no NUL; the others type 0. One item
// block of 16 entries every crew record of both sides shares (lists of 8).
enum { ITEMS_N = 16, ID_SWORD = 5, ID_BOW = 7, ID_FULL = 9, LISTS_N = 8 };
static COMBAT_ITEM items_block[16];
static COMBAT_ITEM *lists[LISTS_N];

static void item_make(int k, ITEM *it)
{
    memset(it, 0, sizeof *it);
    it->id = (int16_t)k;
    if (k == ID_SWORD) {
        it->type = 0x0A;
        snprintf(it->generic_name, sizeof it->generic_name, "SWORD");
        snprintf(it->name, sizeof it->name, "SWORD +1");
    } else if (k == ID_BOW) {
        it->type = 0x0A;
        it->use = 0x41;
        snprintf(it->generic_name, sizeof it->generic_name, "BOW");
        snprintf(it->name, sizeof it->name, "LONG BOW +1");
    } else if (k == ID_FULL) {
        it->type = 0x0A;
        memset(it->generic_name, 'G', sizeof it->generic_name);
        memset(it->name, 'N', sizeof it->name);
    }
}

static bool items_put(void)
{
    uint8_t b[ITEMS_N * ITEM_SIZE];
    for (int k = 0; k < ITEMS_N; k++) {
        ITEM it;
        item_make(k, &it);
        world_item_write(&it, b + (size_t)k * ITEM_SIZE);
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ITEMS.ITM", game);
    return host_save_file(path, b, sizeof b);
}

static FIGURE_POS *me(void) { return &figs[0].pos; }

// g_otc's cell (x, y) of the shown level.
static OML_CELL *at(int x, int y) { return &g_otc.map->cells[y * g_otc.map->h.width + x]; }

// The turn's state again (each case's start): level 0 of DNG0 read again, the shown level and deck
// 0, phase 1, 5 moves, margin 2, the view, the targets and the adjacent cell 77, the four figures
// (figure 0 ours, alive, 1 x 1 at (8, 8) on level 0 and deck 0, the others dead at (0, 0)), the
// order's figure 0. [maintenance #389]
static void fresh(void)
{
    g_otc.level = 0;
    g_otc.deck = 0;
    (void)oml_level_read(&g_otc, 0, 0, g_otc.map);
    g_otc.phase = 1;
    g_otc.moves = 5;
    g_otc.margin = 2;
    g_otc.view_cell = 105;
    g_otc.view_row = 3;
    g_otc.view_col = 3;
    g_otc.target_x = 77;
    g_otc.target_y = 77;
    g_otc.adjacent_x = 77;
    g_otc.adjacent_y = 77;
    memset(figs, 0, sizeof figs);
    figs[0].alive = 1;
    figs[0].members = 1;
    figs[0].pos.x = 8;
    figs[0].pos.y = 8;
    figs[0].pos.width = 1;
    figs[0].pos.height = 1;
    g_otc.figures = figs;
    g_otc.figure_count = 4;
    memset(order, 0, sizeof order);
    g_otc.init_order = order;
    g_otc.order_pos = 0;
    g_otc.active_pos = me();
    memset(items_block, 0, sizeof items_block);
    for (int i = 0; i < LISTS_N; i++) {
        lists[i] = items_block;
    }
    g_otc.crew_items = lists;
    g_otc.enemy_items = lists;
    g_otc.crew_count = LISTS_N;
    g_otc.enemy_count = LISTS_N;
}

// start(leaf), the crew files, the deck maps, level 0 of DNG0 into a map from mem_alloc, the
// active combatant HERO (computer-controlled), then fresh().
static bool setup(const char *leaf)
{
    if (!start(leaf) || !crew_files_make()) {
        return false;
    }
    const Level *const d0[2] = {&dng0_l0, &dng0_lm1};
    const Level *const d1[1] = {&dng1_l0};
    if (!dng_put("DNG0.OML", d0, 2) || !dng_put("DNG1.OML", d1, 1) || !items_put() ||
        !content_set_installation(game)) {
        return false;
    }
    g_otc.items_file = file_open("items.itm", "c");
    if (g_otc.items_file == NULL) {
        return false;
    }
    g_otc.board_file = file_open("board.crw", "c");
    g_otc.opcrew_file = file_open("opcrew.crw", "c");
    g_otc.enemy_map_file = file_open("DNG0.OML", "r");
    g_otc.map_file = file_open("DNG1.OML", "r");
    if (g_otc.board_file == NULL || g_otc.opcrew_file == NULL || g_otc.enemy_map_file == NULL ||
        g_otc.map_file == NULL) {
        return false;
    }
    g_otc.map = mem_alloc("test map", sizeof(OML_LEVEL));
    if (g_otc.map == NULL) {
        return false;
    }
    g_otc.map->cells = NULL;
    g_otc.map->danims = NULL;
    g_otc.map->dressings = NULL;
    memset(&hero, 0, sizeof hero);
    snprintf(hero.name, sizeof hero.name, "HERO");
    hero.ai = 1;
    g_otc.active = &hero;
    g_prefs.sound = 0;
    fresh();
    return true;
}

// A local state for the record functions (DM-24): g_otc's crew files moved into it, g_otc's left
// NULL, so a read of g_otc's would find no file.
static OtcState cs;

static void crew_state(void)
{
    memset(&cs, 0, sizeof cs);
    cs.board_file = g_otc.board_file;
    cs.opcrew_file = g_otc.opcrew_file;
    g_otc.board_file = NULL;
    g_otc.opcrew_file = NULL;
}

// A local state for combat_enemy_adjacent on a 20 x 20 level of area 1 of its own: figure 0 ours
// at (8, 8) facing 0, the shown level and deck 0, four figures, adjacent_x/_y 77.
static OtcState ls;
static OML_LEVEL lmap;
static OML_CELL lcells[W * W];
static FIGURE lfigs[4];
static COMBAT_ORDER lorder[1];

static void adjacent_state(void)
{
    memset(&ls, 0, sizeof ls);
    memset(&lmap, 0, sizeof lmap);
    lmap.h.width = W;
    lmap.h.height = W;
    for (int i = 0; i < W * W; i++) {
        lcells[i].tile = 0;
        lcells[i].flags = 0;
        lcells[i].area = 1;
    }
    lmap.cells = lcells;
    ls.map = &lmap;
    memset(lfigs, 0, sizeof lfigs);
    lfigs[0].alive = 1;
    lfigs[0].pos.x = 8;
    lfigs[0].pos.y = 8;
    ls.figures = lfigs;
    ls.figure_count = 4;
    memset(lorder, 0, sizeof lorder);
    ls.init_order = lorder;
    ls.active_pos = &lfigs[0].pos;
    ls.adjacent_x = 77;
    ls.adjacent_y = 77;
}

#ifdef DECK_MOVE_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

// Each case ends the process in its call: CTest checks the exit code 1 and the stderr
// (tests/CMakeLists.txt). 99 means the exit did not come; 98 a broken fixture.

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// DMX-1: AD-12 (a): "get char" fails.
UTEST(move_exit, DMX_1_get_char)
{
    (void)utest_result;
    if (!setup("dmx1")) {
        exit(98);
    }
    crew_state();
    FIGURE fig = {0};
    fig.first = 3;
    mem_test_fail_alloc(1);
    marker("DMX-1");
    (void)figure_member_read(&cs, &fig, 0);
    returned();
}

// DMX-2: AD-12 (a): "curr char" fails.
UTEST(move_exit, DMX_2_curr_char)
{
    (void)utest_result;
    if (!setup("dmx2")) {
        exit(98);
    }
    crew_state();
    FIGURE fig = {0};
    fig.first = 3;
    mem_test_fail_alloc(1);
    marker("DMX-2");
    (void)combat_active_read(&cs, &fig);
    returned();
}

// DMX-3: our side without BOARD.CRW: error_exit(65Fh).
UTEST(move_exit, DMX_3_no_board)
{
    (void)utest_result;
    if (!setup("dmx3")) {
        exit(98);
    }
    crew_state();
    cs.board_file = NULL;
    FIGURE fig = {0};
    fig.first = 3;
    marker("DMX-3");
    (void)combat_active_read(&cs, &fig);
    returned();
}

// DMX-4: AD-12 (c): a 30 x 16 level passes the step down's guard at y 15 (the width's): the target
// row 16 lies past the cells.
UTEST(move_exit, DMX_4_step_s)
{
    (void)utest_result;
    if (!setup("dmx4")) {
        exit(98);
    }
    static OML_CELL wide[30 * 16];
    static OML_LEVEL wmap;
    memset(wide, 0, sizeof wide);
    memset(&wmap, 0, sizeof wmap);
    wmap.h.width = 30;
    wmap.h.height = 16;
    wmap.cells = wide;
    g_otc.map = &wmap;
    me()->y = 15;
    marker("DMX-4");
    (void)figure_step_check_s(me());
    returned();
}

// DMX-5: AD-12 (c): the active figure on row 0 facing up: the faced cell's index is negative.
UTEST(move_exit, DMX_5_adjacent)
{
    (void)utest_result;
    if (!setup("dmx5")) {
        exit(98);
    }
    adjacent_state();
    lfigs[0].pos.x = 5;
    lfigs[0].pos.y = 0;
    marker("DMX-5");
    (void)combat_enemy_adjacent(&ls);
    returned();
}

// DMX-6: AD-12 (c): a move down from the last row enters a cell past the level.
UTEST(move_exit, DMX_6_cell_enter)
{
    (void)utest_result;
    if (!setup("dmx6")) {
        exit(98);
    }
    me()->y = H - 1;
    marker("DMX-6");
    figure_move_s(me());
    returned();
}

// DMX-7: AD-12 (c): stairs 28h on level 0 lead to level 1, which DNG0.OML lacks.
UTEST(move_exit, DMX_7_stairs)
{
    (void)utest_result;
    if (!setup("dmx7")) {
        exit(98);
    }
    at(8, 7)->flags = 0x28;
    marker("DMX-7");
    figure_move_n(me());
    returned();
}

// [DR-1.0.1 #313] DMX-8, DMX-9 (CP_313 §4): the order's figure 2, record 4 a player's combatant,
// its block's entry 0 item 9 readied: flags 41h reads the name, 40h the generic name, each filling
// its 31 bytes with no NUL.
static void full_name_turn(uint16_t flags)
{
    g_otc.order_pos = 1;
    order[1].figure = 2;
    figs[2].alive = 1;
    figs[2].first = 4;
    figs[2].members = 1;
    figs[2].pos.x = 6;
    figs[2].pos.y = 7;
    items_block[0].id = ID_FULL;
    items_block[0].flags = flags;
    combat_turn_begin();
}

// DMX-8: the readied weapon's name (flags 41h) with no NUL.
UTEST(move_exit, DMX_8_weapon_name)
{
    (void)utest_result;
    if (!setup("dmx8")) {
        exit(98);
    }
    marker("DMX-8");
    full_name_turn(0x41);
    returned();
}

// DMX-9: its generic name (flags 40h) with no NUL.
UTEST(move_exit, DMX_9_weapon_generic_name)
{
    (void)utest_result;
    if (!setup("dmx9")) {
        exit(98);
    }
    marker("DMX-9");
    full_name_turn(0x40);
    returned();
}

#else

// ---------------------------------------------------------------------- the screen (DM-5, DM-10)

typedef struct Action {
    uint64_t at;
    int16_t code;
    bool done;
} Action;

static Action acts[8];
static int acts_n;

// A key record as the writers make it (test_dialogs.c's).
static void ring_key(int16_t code)
{
    INPUT_EVENT *ev = &g_input_queue[g_input_head];
    memset(ev, 0, sizeof *ev);
    ev->type = 6;
    ev->code = code;
    if (g_input_count < 49) {
        g_input_count++;
    }
    g_input_head = (int16_t)((g_input_head + 1) % 50);
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    for (int i = 0; i < acts_n; i++) {
        if (!acts[i].done && acts[i].at <= now) {
            ring_key(acts[i].code);
            acts[i].done = true;
        }
    }
}

// A key (type 6, its code) at ms milliseconds of virtual time.
static void key_at(int ms, int16_t code)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    acts[acts_n++] = (Action){(uint64_t)ms * MS, code, false};
}

static DRAWBUF *tgt;
static FONT *font;
// 64 tiles of TILE bytes: level 0's tiles (x + y, at most 48), an open door's + 1 and the joins.
static uint8_t tiles[64 * TILE];
static uint8_t bwood[9 + 16];

// test_panel.c's identity font: rows the code, the lower half shifted left by 4; height 6.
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

// A type-0 MSH of w x h at p.
static void msh_put(uint8_t *p, int w, int h, uint8_t base)
{
    memset(p, 0, 9);
    p[4] = (uint8_t)w;
    p[6] = (uint8_t)h;
    for (int i = 0; i < w * h; i++) {
        p[9 + i] = (uint8_t)(base + i % 61);
    }
}

// test_panel.c's scene over the fixture: OTC's target (no erase buffer) current and cleared, the
// fonts, the tiles, bwood, the view's rectangle, combat_delay 0, virtual time from 0 with the key
// observer and combat_tick_handler.
static bool screen(void)
{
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
    for (int t = 0; t < 64; t++) {
        msh_put(tiles + (size_t)t * TILE, PIX, PIX, (uint8_t)(1 + t));
    }
    msh_put(bwood, 4, 4, 0x60);
    g_otc.tile_lib = tiles;
    g_otc.bwood = bwood;
    g_otc.view_rect = (RECT){8, 7, 175, 150};
    g_prefs.combat_delay = 0;
    acts_n = 0;
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
    timer_set_tick_handler(combat_tick_handler);
    return true;
}

// A seed whose first draw x sides / 8000h is target (a search on a copy).
static uint16_t seed_for(int target, int sides)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        BorlandRand r;
        brand_srand(&r, (uint16_t)s);
        if ((int32_t)brand_rand(&r) * sides / 0x8000 == target) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

// test_panel.c's main buttons: ATTACK, SPELLS, TURN UNDEAD, UNDO, DELAY, GUARD, each on or off.
static GADGET *main_make(bool on)
{
    const int16_t ids[6] = {0x14, 0x1A, 0x1B, 0x1E, 0x1F, 0x20};
    GADGET *head = NULL;
    GADGET **tail = &head;
    for (int k = 0; k < 6; k++) {
        GADGET *g = gui_button_create(ids[k], 1, (int16_t)(200 + 2 * k), 10, 20, 10, 'X', "^X");
        g->state = (uint16_t)(on ? g->state | 1 : g->state & ~1u);
        *tail = g;
        tail = &g->next;
    }
    return head;
}

static int enabled(int16_t id)
{
    for (GADGET *g = g_otc.main_buttons; g != NULL; g = g->next) {
        if (g->id == id) {
            return (int)(g->state & 1);
        }
    }
    return -1;
}

// --------------------------------------------------------------------- the directions (DM-1..11)

typedef struct Dir {
    const char *name;
    int16_t (*check)(FIGURE_POS *pos);
    void (*move)(FIGURE_POS *pos);
    int dx, dy;
    uint8_t facing;
} Dir;

// In the original's order: ne, nw, se, sw, n, s, w, e.
static const Dir dirs[8] = {
    {"ne", figure_step_check_ne, figure_move_ne, 1, -1, 0},
    {"nw", figure_step_check_nw, figure_move_nw, -1, -1, 0},
    {"se", figure_step_check_se, figure_move_se, 1, 1, 1},
    {"sw", figure_step_check_sw, figure_move_sw, -1, 1, 1},
    {"n", figure_step_check_n, figure_move_n, 0, -1, 0},
    {"s", figure_step_check_s, figure_move_s, 0, 1, 1},
    {"w", figure_step_check_w, figure_move_w, -1, 0, 2},
    {"e", figure_step_check_e, figure_move_e, 1, 0, 3},
};
enum { D_NE, D_NW, D_SE, D_SW, D_N, D_S, D_W, D_E };

// Figure i on the target of d from (8, 8): alive, on level 0 and deck 0, of side.
static void stand(int i, const Dir *d, uint8_t side)
{
    figs[i].side = side;
    figs[i].alive = 1;
    figs[i].pos.x = (int16_t)(8 + d->dx);
    figs[i].pos.y = (int16_t)(8 + d->dy);
    figs[i].pos.level = 0;
    figs[i].pos.deck = 0;
}

// DM-1: each check sets its facing (preset 9) on floor (0) and when its guard refuses (margin 100:
// 1).
UTEST(move, DM_1_facing)
{
    ASSERT_TRUE(setup("dm1"));
    for (int k = 0; k < 8; k++) {
        for (int refuse = 0; refuse < 2; refuse++) {
            fresh();
            me()->facing = 9;
            if (refuse != 0) {
                g_otc.margin = 100;
            }
            EXPECT_EQ(N(refuse), N(dirs[k].check(me())));
            EXPECT_EQ(N(dirs[k].facing), N(me()->facing));
            EXPECT_EQ(N(refuse != 0 ? 5 : 4), N(g_otc.moves));
        }
    }
}

// DM-2: the guards on both sides: y <= margin (n, ne, nw), x <= margin (w, nw, sw), width - margin
// <= x + 1 (e, ne), <= y + 1 (s), <= y + height (se, sw), <= x + width (se); the width (20), not
// the height (30), refuses s at 17; margin 3.
UTEST(move, DM_2_guards)
{
    typedef struct G {
        int dir, x, y, w, h, margin, want;
    } G;
    const G gs[] = {
        {D_N, 8, 3, 1, 1, 2, 0},   {D_N, 8, 2, 1, 1, 2, 1},   {D_NE, 8, 3, 1, 1, 2, 0},
        {D_NE, 8, 2, 1, 1, 2, 1},  {D_NW, 8, 3, 1, 1, 2, 0},  {D_NW, 8, 2, 1, 1, 2, 1},
        {D_W, 3, 8, 1, 1, 2, 0},   {D_W, 2, 8, 1, 1, 2, 1},   {D_NW, 3, 8, 1, 1, 2, 0},
        {D_NW, 2, 8, 1, 1, 2, 1},  {D_SW, 3, 8, 1, 1, 2, 0},  {D_SW, 2, 8, 1, 1, 2, 1},
        {D_E, 16, 8, 1, 1, 2, 0},  {D_E, 17, 8, 1, 1, 2, 1},  {D_NE, 16, 8, 1, 1, 2, 0},
        {D_NE, 17, 8, 1, 1, 2, 1}, {D_S, 8, 16, 1, 1, 2, 0},  {D_S, 8, 17, 1, 1, 2, 1},
        {D_SE, 8, 16, 1, 1, 2, 0}, {D_SE, 8, 17, 1, 1, 2, 1}, {D_SE, 8, 15, 1, 2, 2, 0},
        {D_SE, 8, 16, 1, 2, 2, 1}, {D_SW, 8, 16, 1, 1, 2, 0}, {D_SW, 8, 17, 1, 1, 2, 1},
        {D_SW, 8, 15, 1, 2, 2, 0}, {D_SW, 8, 16, 1, 2, 2, 1}, {D_SE, 16, 8, 1, 1, 2, 0},
        {D_SE, 17, 8, 1, 1, 2, 1}, {D_SE, 15, 8, 2, 1, 2, 0}, {D_SE, 16, 8, 2, 1, 2, 1},
        {D_N, 8, 3, 1, 1, 3, 1},   {D_N, 8, 4, 1, 1, 3, 0},
    };
    ASSERT_TRUE(setup("dm2"));
    for (size_t k = 0; k < COUNT(gs); k++) {
        fresh();
        me()->x = (int16_t)gs[k].x;
        me()->y = (int16_t)gs[k].y;
        me()->width = (int16_t)gs[k].w;
        me()->height = (int16_t)gs[k].h;
        g_otc.margin = (int16_t)gs[k].margin;
        int16_t r = dirs[gs[k].dir].check(me());
        if (r != gs[k].want) {
            fprintf(stderr, "DM-2 row %d (%s at %d, %d)\n", (int)k, dirs[gs[k].dir].name, gs[k].x,
                    gs[k].y);
        }
        EXPECT_EQ(N(gs[k].want), N(r));
        EXPECT_EQ(N(gs[k].want != 0 ? 5 : 4), N(g_otc.moves));
        EXPECT_EQ(N(gs[k].x), N(me()->x));
        EXPECT_EQ(N(gs[k].y), N(me()->y));
    }
}

// DM-3: flag 1 on the target refuses (moves kept); on the other seven neighbours only, the step is
// free.
UTEST(move, DM_3_blocks)
{
    ASSERT_TRUE(setup("dm3"));
    for (int k = 0; k < 8; k++) {
        fresh();
        at(8 + dirs[k].dx, 8 + dirs[k].dy)->flags = 1;
        EXPECT_EQ(N(1), N(dirs[k].check(me())));
        EXPECT_EQ(N(5), N(g_otc.moves));
        fresh();
        for (int j = 0; j < 8; j++) {
            if (j != k) {
                at(8 + dirs[j].dx, 8 + dirs[j].dy)->flags = 1;
            }
        }
        EXPECT_EQ(N(0), N(dirs[k].check(me())));
        EXPECT_EQ(N(4), N(g_otc.moves));
    }
}

// DM-4: a computer-controlled combatant: a locked closed door (12h) refuses with no box (the hook
// silent, nothing drawn); a closed one (02h), an open locked one (32h) and a locked bit alone (10h)
// pass; 13h blocks.
UTEST(move, DM_4_doors_ai)
{
    const uint8_t flags[5] = {0x12, 0x02, 0x32, 0x10, 0x13};
    const int want[5] = {1, 0, 0, 0, 1};
    ASSERT_TRUE(setup("dm4"));
    for (int k = 0; k < 8; k++) {
        for (int f = 0; f < 5; f++) {
            fresh();
            at(8 + dirs[k].dx, 8 + dirs[k].dy)->flags = flags[f];
            EXPECT_EQ(N(want[f]), N(dirs[k].check(me())));
            EXPECT_EQ(N(flags[f]), N(at(8 + dirs[k].dx, 8 + dirs[k].dy)->flags));
            EXPECT_EQ(N(want[f] != 0 ? 5 : 4), N(g_otc.moves));
        }
    }
}

// DM-5: a player's thief (DEX 16) north onto a locked door: UNLOCK with roll 19 picks it (phase 5,
// read after the box: no move spent; 0, the flag 02h); LEAVE refuses (1, phase 1, moves 5). The
// message's redraw marks the door's cell seen (04h, 80h: combat_vis_update), so they are masked.
UTEST(move, DM_5_door_box)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(setup("dm5"));
        ASSERT_TRUE(screen());
        hero.ai = 0;
        hero.class_bits = 0x40;
        hero.abilities[5] = 16;
        // No figure: the message's redraw (combat_message_line) draws none, so no icon library.
        g_otc.figure_count = 0;
        at(8, 7)->flags = 0x12;
        if (k == 0) {
            brand_srand(&g_rand, seed_for(19, 100));
            key_at(100, 'U');
        } else {
            key_at(100, 'L');
        }
        int16_t r = figure_step_check_n(me());
        EXPECT_EQ(N(k == 0 ? 0 : 1), N(r));
        EXPECT_EQ(N(k == 0 ? 5 : 1), N(g_otc.phase));
        EXPECT_EQ(N(5), N(g_otc.moves));
        EXPECT_EQ(N(k == 0 ? 0x02 : 0x12), N(at(8, 7)->flags & 0x7B));
    }
}

// DM-6: an enemy on the target (figure 3 of 4): 2, target_y alone for n and s, target_x alone for w
// and e, both for a diagonal (the others 77); a friend: 1, the targets kept. pos is back at (8, 8)
// and no move is spent. A diagonal moves pos for its scan (D-2): pos as figure 2's own, an enemy
// not the order's, meets itself on a diagonal (2), not on a straight step (0).
UTEST(move, DM_6_figures)
{
    ASSERT_TRUE(setup("dm6"));
    for (int k = 0; k < 8; k++) {
        const Dir *d = &dirs[k];
        for (int friend = 0; friend < 2; friend++) {
            fresh();
            stand(3, d, friend != 0 ? 0 : 1);
            int16_t r = d->check(me());
            EXPECT_EQ(N(friend != 0 ? 1 : 2), N(r));
            EXPECT_EQ(N(friend == 0 && d->dx != 0 ? 8 + d->dx : 77), N(g_otc.target_x));
            EXPECT_EQ(N(friend == 0 && d->dy != 0 ? 8 + d->dy : 77), N(g_otc.target_y));
            EXPECT_EQ(N(8), N(me()->x));
            EXPECT_EQ(N(8), N(me()->y));
            EXPECT_EQ(N(5), N(g_otc.moves));
        }
        fresh();
        figs[2] = figs[0];
        figs[2].side = 1;
        bool diagonal = d->dx != 0 && d->dy != 0;
        EXPECT_EQ(N(diagonal ? 2 : 0), N(d->check(&figs[2].pos)));
        EXPECT_EQ(N(8), N(figs[2].pos.x));
        EXPECT_EQ(N(8), N(figs[2].pos.y));
    }
}

// DM-7: the scan's limits: the enemy past figure_count (3: 0, a move spent); dead; on another
// level; on another deck (not compared: 2); the order's figure 3 standing there (0 on a straight
// step; on a diagonal pos, figure 0's own, moved for the scan, meets figure 0, no longer the
// order's, of the other side: 2, D-2); a friend at 1 before an enemy at 2 (1); phase 31h (2);
// phase 32h (0, no move spent).
UTEST(move, DM_7_scan)
{
    ASSERT_TRUE(setup("dm7"));
    for (int k = 0; k < 8; k++) {
        const Dir *d = &dirs[k];
        fresh();
        stand(3, d, 1);
        g_otc.figure_count = 3;
        EXPECT_EQ(N(0), N(d->check(me())));
        EXPECT_EQ(N(4), N(g_otc.moves));
        fresh();
        stand(3, d, 1);
        figs[3].alive = 0;
        EXPECT_EQ(N(0), N(d->check(me())));
        fresh();
        stand(3, d, 1);
        figs[3].pos.level = 1;
        EXPECT_EQ(N(0), N(d->check(me())));
        fresh();
        stand(3, d, 1);
        figs[3].pos.deck = 1;
        EXPECT_EQ(N(2), N(d->check(me())));
        fresh();
        stand(3, d, 1);
        order[0].figure = 3;
        EXPECT_EQ(N(d->dx != 0 && d->dy != 0 ? 2 : 0), N(d->check(me())));
        fresh();
        stand(1, d, 0);
        stand(2, d, 1);
        EXPECT_EQ(N(1), N(d->check(me())));
        fresh();
        stand(3, d, 1);
        g_otc.phase = 0x31;
        EXPECT_EQ(N(2), N(d->check(me())));
        fresh();
        stand(3, d, 1);
        g_otc.phase = 0x32;
        EXPECT_EQ(N(0), N(d->check(me())));
        EXPECT_EQ(N(5), N(g_otc.moves));
    }
}

// DM-8: the cost: phase 1 with 1 move (0, none left), with 0 (1, 0 kept); phase 2 (0, 5 kept).
UTEST(move, DM_8_cost)
{
    ASSERT_TRUE(setup("dm8"));
    for (int k = 0; k < 8; k++) {
        fresh();
        g_otc.moves = 1;
        EXPECT_EQ(N(0), N(dirs[k].check(me())));
        EXPECT_EQ(N(0), N(g_otc.moves));
        fresh();
        g_otc.moves = 0;
        EXPECT_EQ(N(1), N(dirs[k].check(me())));
        EXPECT_EQ(N(0), N(g_otc.moves));
        fresh();
        g_otc.phase = 2;
        EXPECT_EQ(N(0), N(dirs[k].check(me())));
        EXPECT_EQ(N(5), N(g_otc.moves));
    }
}

// DM-9: the moves' view at view_cell 105, width 20, margin 2: the row steps above 2 and below 3,
// the column above 2 and below 4, else the view cell scrolls a row (20) or a column (1); a
// diagonal does both; no clamp (n at view cell 0: -20). x and y by the direction. [DR-1.0.1 #376]
// MV-1: each move's sound 10 with the sound on (rows 0, 2, ..., 16), none off (the odd rows), so
// each direction both.
UTEST(move, DM_9_view)
{
    typedef struct V {
        int dir, row, col, cell, row2, col2, cell2;
    } V;
    const V vs[] = {
        {D_N, 3, 3, 105, 2, 3, 105},  {D_N, 2, 3, 105, 2, 3, 85},   {D_S, 2, 3, 105, 3, 3, 105},
        {D_S, 3, 3, 105, 3, 3, 125},  {D_W, 3, 3, 105, 3, 2, 105},  {D_W, 3, 2, 105, 3, 2, 104},
        {D_E, 3, 3, 105, 3, 4, 105},  {D_E, 3, 4, 105, 3, 4, 106},  {D_NE, 3, 3, 105, 2, 4, 105},
        {D_NE, 2, 4, 105, 2, 4, 86},  {D_NW, 3, 3, 105, 2, 2, 105}, {D_NW, 2, 2, 105, 2, 2, 84},
        {D_SE, 2, 3, 105, 3, 4, 105}, {D_SE, 3, 4, 105, 3, 4, 126}, {D_SW, 2, 3, 105, 3, 2, 105},
        {D_SW, 3, 2, 105, 3, 2, 124}, {D_N, 2, 3, 0, 2, 3, -20},
    };
    ASSERT_TRUE(setup("dm9"));
    for (size_t k = 0; k < COUNT(vs); k++) {
        const Dir *d = &dirs[vs[k].dir];
        fresh();
        g_prefs.sound = (uint8_t)(k % 2 == 0 ? 1 : 0); // [DR-1.0.1 #376] MV-1
        g_otc.view_row = (int16_t)vs[k].row;
        g_otc.view_col = (int16_t)vs[k].col;
        g_otc.view_cell = (int16_t)vs[k].cell;
        g_rec_n = 0; // [DR-1.0.1 #376]
        d->move(me());
        EXPECT_STREQ(k % 2 == 0 ? "sound 10" : "", rec_text()); // [DR-1.0.1 #376] MV-1
        EXPECT_EQ(N(vs[k].row2), N(g_otc.view_row));
        EXPECT_EQ(N(vs[k].col2), N(g_otc.view_col));
        EXPECT_EQ(N(vs[k].cell2), N(g_otc.view_cell));
        EXPECT_EQ(N(8 + d->dx), N(me()->x));
        EXPECT_EQ(N(8 + d->dy), N(me()->y));
        EXPECT_EQ(N(0), N(me()->level));
    }
}

// DM-10: a closed door entered: in a fight UNDO disabled and the undo point the active figure's
// cell (undo_moves the moves, undo_deck kept), opened (22h), the hide count paired; in a walk
// (32h) UNDO kept, the undo point kept, opened, an unpaired mouse_show (1 -> 0); an open door and
// floor change nothing. [DR-1.0.1 #376] MV-2: with the sound on, the step's sound 10, then the
// closed door's 37 in a fight and in a walk, none at an open door or floor; a fifth row, the closed
// door in a fight with the sound off, no sound.
UTEST(move, DM_10_doors)
{
    const uint8_t flags[5] = {0x02, 0x02, 0x22, 0x00, 0x02};
    const uint8_t phase[5] = {1, 0x32, 1, 1, 1};
    static const char *const sounds[5] = {"sound 10 sound 37", "sound 10 sound 37", "sound 10",
                                          "sound 10", ""}; // [DR-1.0.1 #376]
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(setup("dm10"));
        ASSERT_TRUE(screen());
        g_mouse_present = 0xFFFF;
        g_mouse_hide_count = 1;
        g_otc.main_buttons = main_make(true);
        g_otc.phase = phase[k];
        g_otc.moves = 4;
        g_otc.undo_x = 1;
        g_otc.undo_y = 1;
        g_otc.undo_level = 7;
        g_otc.undo_deck = 9;
        g_otc.undo_moves = 99;
        at(8, 7)->flags = flags[k];
        g_prefs.sound = (uint8_t)(k < 4 ? 1 : 0); // [DR-1.0.1 #376] MV-2
        g_rec_n = 0;
        figure_move_n(me());
        EXPECT_STREQ(sounds[k], rec_text()); // [DR-1.0.1 #376] MV-2
        bool fight = k == 0 || k == 4;
        EXPECT_EQ(N(flags[k] == 0 ? 0 : 0x22), N(at(8, 7)->flags));
        EXPECT_EQ(N(fight ? 0 : 1), N(enabled(0x1E)));
        EXPECT_EQ(N(1), N(enabled(0x14)));
        EXPECT_EQ(N(fight ? 8 : 1), N(g_otc.undo_x));
        EXPECT_EQ(N(fight ? 7 : 1), N(g_otc.undo_y));
        EXPECT_EQ(N(fight ? 0 : 7), N(g_otc.undo_level));
        EXPECT_EQ(N(fight ? 4 : 99), N(g_otc.undo_moves));
        EXPECT_EQ(N(9), N(g_otc.undo_deck));
        EXPECT_EQ(N(k == 1 ? 0 : 1), N(g_mouse_hide_count));
        gui_controls_free(g_otc.main_buttons);
        g_otc.main_buttons = NULL;
    }
}

// The shown map is level l of the test's file, cell for cell.
static bool map_is(const Level *l)
{
    if (g_otc.map->h.width != l->w || g_otc.map->h.height != l->h) {
        fprintf(stderr, "map %d x %d\n", g_otc.map->h.width, g_otc.map->h.height);
        return false;
    }
    for (int y = 0; y < l->h; y++) {
        for (int x = 0; x < l->w; x++) {
            OML_CELL want = cell_want(l, x, y);
            const OML_CELL *got = &g_otc.map->cells[y * l->w + x];
            if (got->tile != want.tile || got->flags != want.flags || got->area != want.area) {
                fprintf(stderr, "cell (%d, %d) differs\n", x, y);
                return false;
            }
        }
    }
    return true;
}

// DM-11: stairs (08h) east from (9, 8): level -1 shown and the figure's, its 24 x 26 cells read,
// the view re-centred on (10, 8) (row and column 3, cell 7 + 5 x 24); west, then east onto 28h:
// level 0 again (cell 7 + 5 x 20).
UTEST(move, DM_11_stairs)
{
    ASSERT_TRUE(setup("dm11"));
    me()->x = 9;
    g_otc.view_cell = 0;
    figure_move_e(me());
    EXPECT_EQ(N(-1), N(g_otc.level));
    EXPECT_EQ(N(-1), N(me()->level));
    EXPECT_TRUE(map_is(&dng0_lm1));
    EXPECT_EQ(N(3), N(g_otc.view_row));
    EXPECT_EQ(N(3), N(g_otc.view_col));
    EXPECT_EQ(N(7 + 5 * 24), N(g_otc.view_cell));
    figure_move_w(me());
    EXPECT_EQ(N(-1), N(g_otc.level));
    figure_move_e(me());
    EXPECT_EQ(N(0), N(g_otc.level));
    EXPECT_EQ(N(0), N(me()->level));
    EXPECT_TRUE(map_is(&dng0_l0));
    EXPECT_EQ(N(7 + 5 * W), N(g_otc.view_cell));
}

// --------------------------------------------------------------------- the adjacency (DM-12, 24)

static OtcState g_before;

// Figure i of the local state an enemy at (x, y).
static void enemy(int i, int x, int y)
{
    lfigs[i].side = 1;
    lfigs[i].alive = 1;
    lfigs[i].pos.x = (int16_t)x;
    lfigs[i].pos.y = (int16_t)y;
}

static int adjacent(uint8_t facing)
{
    lfigs[0].pos.facing = facing;
    return combat_enemy_adjacent(&ls);
}

// DM-12, DM-24: the faced cell first (facing 0-3), the 3 x 3 skipped when it holds an enemy; above
// 3 the own cell is faced; a faced cell of another area leaves it to the 3 x 3, which scans only
// cells of the own area, row by row, the last match kept; the scan's limits; g_otc untouched.
UTEST(move, DM_12_adjacent)
{
    ASSERT_TRUE(setup("dm12"));
    memcpy(&g_before, &g_otc, sizeof g_before);
    const int fx[4] = {8, 8, 7, 9};
    const int fy[4] = {7, 9, 8, 8};
    for (int f = 0; f < 4; f++) {
        adjacent_state();
        enemy(3, fx[f], fy[f]);
        EXPECT_EQ(N(1), N(adjacent((uint8_t)f)));
        EXPECT_EQ(N(fx[f]), N(ls.adjacent_x));
        EXPECT_EQ(N(fy[f]), N(ls.adjacent_y));
        adjacent_state();
        enemy(3, fx[f], fy[f]);
        enemy(2, fx[f] == 9 && fy[f] == 8 ? 7 : 9, 9);
        EXPECT_EQ(N(1), N(adjacent((uint8_t)f)));
        EXPECT_EQ(N(fx[f]), N(ls.adjacent_x));
        EXPECT_EQ(N(fy[f]), N(ls.adjacent_y));
        // The match at the last counted figure, and one past figure_count.
        adjacent_state();
        enemy(3, fx[f], fy[f]);
        ls.figure_count = 3;
        EXPECT_EQ(N(0), N(adjacent((uint8_t)f)));
        EXPECT_EQ(N(77), N(ls.adjacent_x));
    }
    // Facing 4 and FFh: the 3 x 3; an enemy on the own cell is the faced one.
    for (int k = 0; k < 2; k++) {
        uint8_t facing = k == 0 ? 4 : 0xFF;
        adjacent_state();
        enemy(2, 8, 7);
        EXPECT_EQ(N(1), N(adjacent(facing)));
        EXPECT_EQ(N(8), N(ls.adjacent_x));
        EXPECT_EQ(N(7), N(ls.adjacent_y));
        adjacent_state();
        enemy(1, 8, 8);
        enemy(2, 9, 9);
        EXPECT_EQ(N(1), N(adjacent(facing)));
        EXPECT_EQ(N(8), N(ls.adjacent_x));
        EXPECT_EQ(N(8), N(ls.adjacent_y));
    }
    // The faced cell of area 2: not scanned there, nor in the 3 x 3; another enemy in the 3 x 3.
    adjacent_state();
    lcells[7 * W + 8].area = 2;
    enemy(3, 8, 7);
    EXPECT_EQ(N(0), N(adjacent(0)));
    EXPECT_EQ(N(77), N(ls.adjacent_x));
    EXPECT_EQ(N(77), N(ls.adjacent_y));
    enemy(2, 9, 9);
    EXPECT_EQ(N(1), N(adjacent(0)));
    EXPECT_EQ(N(9), N(ls.adjacent_x));
    EXPECT_EQ(N(9), N(ls.adjacent_y));
    // Two in the 3 x 3: the last in row order, whatever their indexes.
    for (int k = 0; k < 2; k++) {
        adjacent_state();
        enemy(k == 0 ? 1 : 2, 9, 7);
        enemy(k == 0 ? 2 : 1, 7, 9);
        EXPECT_EQ(N(1), N(adjacent(2)));
        EXPECT_EQ(N(7), N(ls.adjacent_x));
        EXPECT_EQ(N(9), N(ls.adjacent_y));
    }
    // Not an enemy: in area 2, dead, ours, on another level (the figure's and the shown), the
    // shown level or deck another.
    for (int k = 0; k < 6; k++) {
        adjacent_state();
        enemy(3, 9, 9);
        if (k == 0) {
            lcells[9 * W + 9].area = 2;
        } else if (k == 1) {
            lfigs[3].alive = 0;
        } else if (k == 2) {
            lfigs[3].side = 0;
        } else if (k == 3) {
            lfigs[3].pos.level = 1;
        } else if (k == 4) {
            ls.level = 1;
        } else {
            ls.deck = 1;
        }
        EXPECT_EQ(N(0), N(adjacent(0)));
        EXPECT_EQ(N(77), N(ls.adjacent_x));
        EXPECT_EQ(N(77), N(ls.adjacent_y));
    }
    // The enemy and the active figure on level 1 while the shown level is 0: not adjacent; with the
    // shown level 1, adjacent.
    adjacent_state();
    enemy(3, 9, 9);
    lfigs[3].pos.level = 1;
    lfigs[0].pos.level = 1;
    EXPECT_EQ(N(0), N(adjacent(0)));
    ls.level = 1;
    EXPECT_EQ(N(1), N(adjacent(0)));
    EXPECT_EQ(0, memcmp(&g_before, &g_otc, sizeof g_before));
}

// --------------------------------------------------------------------- the records (DM-13..24)

// The model record's encoding.
static void model_rec(char p, int k, uint8_t *rec)
{
    CHARACTER c;
    record_make(p, k, &c);
    world_character_write(&c, rec);
}

// The file's raw bytes at pos.
static bool raw_at(FILEOBJ *f, int32_t pos, uint8_t *out, uint32_t n)
{
    return file_seek(f, pos, 0) == 0 && file_read(f, out, n) == n;
}

static bool raw_put(FILEOBJ *f, int32_t pos, const uint8_t *bytes, uint32_t n)
{
    return file_seek(f, pos, 0) == 0 && file_write(f, bytes, n) == n;
}

// c's encoding is the model record's.
static bool is_model(const CHARACTER *c, char p, int k)
{
    uint8_t got[REC];
    uint8_t want[REC];
    world_character_write(c, got);
    model_rec(p, k, want);
    return memcmp(got, want, REC) == 0;
}

static bool same(const CHARACTER *a, const CHARACTER *b)
{
    uint8_t ra[REC];
    uint8_t rb[REC];
    world_character_write(a, ra);
    world_character_write(b, rb);
    return memcmp(ra, rb, REC) == 0;
}

static FIGURE crew_fig(uint8_t side, uint8_t first)
{
    FIGURE f;
    memset(&f, 0, sizeof f);
    f.side = side;
    f.first = first;
    f.members = 1;
    return f;
}

// DM-13, DM-24: record first + member (sign-extended sum) of BOARD.CRW at 0 or OPCREW.CRW after its
// count word, one block more each; record 201 past 64 KB; past the end (the position left at the
// end by the read before: the 'c' seek keeps it) a zero record; g_otc untouched.
UTEST(move, DM_13_member_read)
{
    ASSERT_TRUE(setup("dm13"));
    crew_state();
    memcpy(&g_before, &g_otc, sizeof g_before);
    typedef struct R {
        uint8_t side, first;
        int16_t member;
        char p;
        int k;
    } R;
    const R rs[] = {{0, 5, 2, 'M', 7},
                    {1, 3, 1, 'E', 4},
                    {0, 200, 1, 'M', 201},
                    {0, 0, 0, 'M', 0},
                    {1, 255, 44, 'E', 299}};
    for (size_t k = 0; k < COUNT(rs); k++) {
        FIGURE fig = crew_fig(rs[k].side, rs[k].first);
        size_t live = mem_test_live();
        CHARACTER *c = figure_member_read(&cs, &fig, rs[k].member);
        ASSERT_TRUE(c != NULL);
        EXPECT_EQ(N(live + 1), N(mem_test_live()));
        EXPECT_TRUE(is_model(c, rs[k].p, rs[k].k));
        mem_free(c, NULL);
    }
    FIGURE fig = crew_fig(0, 200);
    CHARACTER *c = figure_member_read(&cs, &fig, 1);
    ASSERT_TRUE(c != NULL);
    mem_free(c, NULL);
    fig.first = 201;
    c = figure_member_read(&cs, &fig, 1);
    ASSERT_TRUE(c != NULL);
    CHARACTER zero;
    memset(&zero, 0, sizeof zero);
    EXPECT_TRUE(same(&zero, c));
    mem_free(c, NULL);
    EXPECT_EQ(0, memcmp(&g_before, &g_otc, sizeof g_before));
}

// DM-14, DM-24: the record goes through the codec to record first + member, its neighbours and
// OPCREW.CRW's count word kept.
UTEST(move, DM_14_member_write)
{
    ASSERT_TRUE(setup("dm14"));
    crew_state();
    memcpy(&g_before, &g_otc, sizeof g_before);
    for (int side = 0; side < 2; side++) {
        CHARACTER w;
        record_make('W', 7 + side, &w);
        w.hp = -3;
        w.conditions[9].code = 0x33;
        FIGURE fig = crew_fig((uint8_t)side, (uint8_t)(side == 0 ? 5 : 3));
        figure_member_write(&cs, &w, &fig, side == 0 ? 2 : 1);
        FILEOBJ *f = side == 0 ? cs.board_file : cs.opcrew_file;
        int32_t base = side == 0 ? 0 : 2;
        int k = side == 0 ? 7 : 4;
        char p = side == 0 ? 'M' : 'E';
        uint8_t got[REC];
        uint8_t want[REC];
        ASSERT_TRUE(raw_at(f, base + k * REC, got, REC));
        world_character_write(&w, want);
        EXPECT_EQ(0, memcmp(want, got, REC));
        for (int n = -1; n <= 1; n += 2) {
            ASSERT_TRUE(raw_at(f, base + (k + n) * REC, got, REC));
            model_rec(p, k + n, want);
            EXPECT_EQ(0, memcmp(want, got, REC));
        }
    }
    uint8_t count[2];
    ASSERT_TRUE(raw_at(cs.opcrew_file, 0, count, 2));
    EXPECT_EQ(N(OPCREW_N), N(count[0] | count[1] << 8));
    EXPECT_EQ(0, memcmp(&g_before, &g_otc, sizeof g_before));
}

// DM-15, DM-24: the block made once ("curr char"), record first read into it, 0, active_base its
// copy; past the end the 'c' seek keeps the position: the record after the last read, or, at the
// file's end, a short read that keeps the earlier member's bytes; side 1 after the count word.
UTEST(move, DM_15_active_read)
{
    ASSERT_TRUE(setup("dm15"));
    crew_state();
    memcpy(&g_before, &g_otc, sizeof g_before);
    FIGURE fig = crew_fig(0, 4);
    size_t live = mem_test_live();
    EXPECT_EQ(N(0), N(combat_active_read(&cs, &fig)));
    ASSERT_TRUE(cs.active != NULL);
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_TRUE(is_model(cs.active, 'M', 4));
    EXPECT_TRUE(same(cs.active, &cs.active_base));
    CHARACTER *block = cs.active;
    fig.first = 9;
    EXPECT_EQ(N(0), N(combat_active_read(&cs, &fig)));
    EXPECT_TRUE(cs.active == block);
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_TRUE(is_model(cs.active, 'M', 9));
    EXPECT_TRUE(same(cs.active, &cs.active_base));
    fig.first = 250;
    EXPECT_EQ(N(0), N(combat_active_read(&cs, &fig)));
    EXPECT_TRUE(is_model(cs.active, 'M', 10));
    EXPECT_TRUE(same(cs.active, &cs.active_base));
    FIGURE last = crew_fig(0, 201);
    CHARACTER *c = figure_member_read(&cs, &last, 0);
    ASSERT_TRUE(c != NULL);
    mem_free(c, NULL);
    EXPECT_EQ(N(0), N(combat_active_read(&cs, &fig)));
    EXPECT_TRUE(is_model(cs.active, 'M', 10));
    EXPECT_TRUE(same(cs.active, &cs.active_base));
    fig = crew_fig(1, 4);
    EXPECT_EQ(N(0), N(combat_active_read(&cs, &fig)));
    EXPECT_TRUE(is_model(cs.active, 'E', 4));
    EXPECT_TRUE(same(cs.active, &cs.active_base));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_EQ(0, memcmp(&g_before, &g_otc, sizeof g_before));
}

// [DR-1.0.1 #310] DM-25: GD-1.0.1 PD-88's block (CP_310 D-9): active NULL: a new block; that block:
// read into again; &g_party.crew[0], then &g_party.crew[9] (the test's last): a new block each,
// the party's records unchanged byte for byte, the earlier block left to its owner; active_base
// the record each time.
UTEST(move, DM_25_party_record)
{
    ASSERT_TRUE(setup("dm25"));
    crew_state();
    for (int i = 0; i < 10; i++) {
        record_make('P', i, &g_party.crew[i]);
    }
    static PARTY party_before;
    memcpy(&party_before, &g_party, sizeof party_before);
    FIGURE fig = crew_fig(0, 4);
    size_t live = mem_test_live();
    cs.active = NULL;
    EXPECT_EQ(N(0), N(combat_active_read(&cs, &fig)));
    ASSERT_TRUE(cs.active != NULL);
    CHARACTER *first = cs.active;
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_TRUE(is_model(cs.active, 'M', 4));
    fig.first = 5;
    EXPECT_EQ(N(0), N(combat_active_read(&cs, &fig)));
    EXPECT_TRUE(cs.active == first);
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_TRUE(is_model(cs.active, 'M', 5));
    EXPECT_TRUE(same(cs.active, &cs.active_base));
    const int party[2] = {0, 9};
    for (int k = 0; k < 2; k++) {
        cs.active = &g_party.crew[party[k]];
        fig.first = (uint8_t)(6 + k);
        EXPECT_EQ(N(0), N(combat_active_read(&cs, &fig)));
        ASSERT_TRUE(cs.active != NULL);
        EXPECT_TRUE(cs.active != &g_party.crew[party[k]]);
        EXPECT_TRUE(cs.active != first);
        EXPECT_EQ(N(live + 2 + k), N(mem_test_live()));
        EXPECT_TRUE(is_model(cs.active, 'M', 6 + k));
        EXPECT_TRUE(same(cs.active, &cs.active_base));
        EXPECT_EQ(0, memcmp(&party_before, &g_party, sizeof party_before));
    }
}

// The record at side's record k, decoded.
static CHARACTER record_at(int side, int k)
{
    uint8_t rec[REC];
    memset(rec, 0, sizeof rec);
    FILEOBJ *f = side == 0 ? cs.board_file : cs.opcrew_file;
    (void)raw_at(f, (side == 0 ? 0 : 2) + k * REC, rec, REC);
    CHARACTER c;
    world_character_read(rec, &c);
    return c;
}

// The record at side's record k is the model record "<p><m>".
static bool record_is(int side, int k, char p, int m)
{
    CHARACTER c = record_at(side, k);
    return is_model(&c, p, m);
}

static bool record_put(int side, int k, const CHARACTER *c)
{
    uint8_t rec[REC];
    world_character_write(c, rec);
    FILEOBJ *f = side == 0 ? cs.board_file : cs.opcrew_file;
    return raw_put(f, (side == 0 ? 0 : 2) + k * REC, rec, REC);
}

// DM-16: theirs equal to base: the record becomes mine byte for byte (the original's write);
// with base active_base, active_base takes mine; with the caller's copy, active_base is kept.
UTEST(move, DM_16_merge_unchanged)
{
    ASSERT_TRUE(setup("dm16"));
    crew_state();
    FIGURE fig = crew_fig(0, 3);
    ASSERT_EQ(N(0), N(combat_active_read(&cs, &fig)));
    ASSERT_TRUE(cs.active != NULL);
    CHARACTER *mine = cs.active;
    mine->hp = 99;
    mine->ac_bonus = 50;
    mine->item_ids[15] = 777;
    snprintf(mine->name, sizeof mine->name, "MINE");
    mine->conditions[0].code = 0;
    mine->conditions[9].code = 0x77;
    mine->conditions[9].duration = 4;
    deck_member_write_merged(&cs, mine, &cs.active_base, &fig, 0);
    CHARACTER got = record_at(0, 3);
    EXPECT_TRUE(same(mine, &got));
    EXPECT_TRUE(same(mine, &cs.active_base));
    EXPECT_TRUE(record_is(0, 2, 'M', 2));
    EXPECT_TRUE(record_is(0, 4, 'M', 4));
    CHARACTER m3;
    record_make('M', 3, &m3);
    ASSERT_TRUE(record_put(0, 3, &m3));
    CHARACTER kept = cs.active_base;
    cs.active_base.hp = 1234;
    kept.hp = 1234;
    CHARACTER copy = m3;
    deck_member_write_merged(&cs, mine, &copy, &fig, 0);
    got = record_at(0, 3);
    EXPECT_TRUE(same(mine, &got));
    EXPECT_TRUE(same(&kept, &cs.active_base));
}

// DM-17: theirs and mine each changed: a field is mine's where mine changed it, else theirs';
// both changed, mine's; conditions changed by theirs alone stay theirs'; by mine alone, mine's
// exactly, the fields merged.
UTEST(move, DM_17_merge_fields)
{
    ASSERT_TRUE(setup("dm17"));
    crew_state();
    FIGURE fig = crew_fig(0, 3);
    for (int k = 0; k < 4; k++) {
        CHARACTER base;
        record_make('M', 3, &base);
        base.hp = 20;
        CHARACTER theirs = base;
        theirs.hp = 17;
        CHARACTER mine = base;
        if (k == 0) {
            mine.ac_bonus = 50;
        } else if (k == 1) {
            mine.ac_bonus = 50;
            mine.hp = 25;
        } else if (k == 2) {
            theirs.conditions[5].code = 0x44;
            theirs.conditions[5].duration = 2;
        } else {
            mine.conditions[6].code = 0x55;
            mine.conditions[6].duration = 3;
            mine.conditions[0].duration = 9;
        }
        ASSERT_TRUE(record_put(0, 3, &theirs));
        deck_member_write_merged(&cs, &mine, &base, &fig, 0);
        CHARACTER got = record_at(0, 3);
        EXPECT_EQ(N(k == 1 ? 25 : 17), N(got.hp));
        EXPECT_EQ(N(k <= 1 ? 50 : base.ac_bonus), N(got.ac_bonus));
        const CHARACTER *conds = k == 3 ? &mine : &theirs;
        EXPECT_EQ(0, memcmp(conds->conditions, got.conditions, sizeof got.conditions));
        CHARACTER want = theirs;
        want.hp = got.hp;
        want.ac_bonus = got.ac_bonus;
        memcpy(want.conditions, conds->conditions, sizeof want.conditions);
        EXPECT_TRUE(same(&want, &got));
    }
}

static void cond(CHARACTER *c, int slot, uint8_t code, uint8_t duration)
{
    c->conditions[slot].code = code;
    c->conditions[slot].duration = duration;
}

static int code_count(const CHARACTER *c, uint8_t code)
{
    int n = 0;
    for (int i = 0; i < 10; i++) {
        n += c->conditions[i].code == code ? 1 : 0;
    }
    return n;
}

// DM-18: the merge by code: (i) a code mine dropped is cleared (its code only) in theirs' first
// slot with it; (ii) a duration mine changed goes to theirs' slot, nothing when theirs dropped the
// code; (iii) a code mine added goes into theirs' first free slot, theirs' own kept when it has
// it, dropped when no slot is free.
UTEST(move, DM_18_merge_conditions)
{
    enum { A = 0x0A, B = 0x0B, C = 0x0C, D = 0x0D, J = 0x1A };
    ASSERT_TRUE(setup("dm18"));
    crew_state();
    FIGURE fig = crew_fig(0, 3);
    CHARACTER base;
    record_make('M', 3, &base);
    memset(base.conditions, 0, sizeof base.conditions);
    cond(&base, 0, A, 5);
    cond(&base, 1, B, 3);
    cond(&base, 9, J, 8);
    // Mine drops A and J, B -> 2, adds C4; theirs adds D6.
    CHARACTER mine = base;
    cond(&mine, 0, 0, 0);
    cond(&mine, 9, 0, 0);
    mine.conditions[1].duration = 2;
    cond(&mine, 3, C, 4);
    CHARACTER theirs = base;
    cond(&theirs, 2, D, 6);
    ASSERT_TRUE(record_put(0, 3, &theirs));
    deck_member_write_merged(&cs, &mine, &base, &fig, 0);
    CHARACTER got = record_at(0, 3);
    CONDITION want[10];
    memset(want, 0, sizeof want);
    want[0] = (CONDITION){C, 4};
    want[1] = (CONDITION){B, 2};
    want[2] = (CONDITION){D, 6};
    want[9] = (CONDITION){0, 8};
    EXPECT_EQ(0, memcmp(want, got.conditions, sizeof want));
    // Theirs dropped B, mine changed it: B stays dropped.
    theirs = base;
    cond(&theirs, 1, 0, 0);
    mine = base;
    mine.conditions[1].duration = 2;
    ASSERT_TRUE(record_put(0, 3, &theirs));
    deck_member_write_merged(&cs, &mine, &base, &fig, 0);
    got = record_at(0, 3);
    EXPECT_EQ(0, memcmp(theirs.conditions, got.conditions, sizeof got.conditions));
    // Both add D: one D, theirs' duration.
    theirs = base;
    cond(&theirs, 2, D, 6);
    mine = base;
    cond(&mine, 4, D, 9);
    ASSERT_TRUE(record_put(0, 3, &theirs));
    deck_member_write_merged(&cs, &mine, &base, &fig, 0);
    got = record_at(0, 3);
    EXPECT_EQ(N(1), N(code_count(&got, D)));
    EXPECT_EQ(0, memcmp(theirs.conditions, got.conditions, sizeof got.conditions));
    // Theirs full: mine's new code is dropped.
    theirs = base;
    for (int i = 2; i < 9; i++) {
        cond(&theirs, i, (uint8_t)(0x30 + i), 1);
    }
    mine = base;
    cond(&mine, 4, C, 4);
    ASSERT_TRUE(record_put(0, 3, &theirs));
    deck_member_write_merged(&cs, &mine, &base, &fig, 0);
    got = record_at(0, 3);
    EXPECT_EQ(N(0), N(code_count(&got, C)));
    EXPECT_EQ(0, memcmp(theirs.conditions, got.conditions, sizeof got.conditions));
}

// DM-27: [DR-1.0.1 #326] the merge's loops at their ends (DM-18's rules, CP_308 D-5): mine adds C
// in its first slot and E in its last, theirs adds D in its first slot and mine D in slot 5; base
// has B in slot 1, thac0 0Dh (the bytes before the slots) and hit dice of 8 sides (the bytes after
// them). Theirs' D kept once with its duration; C and E into theirs' first free slots, in mine's
// order; no other code.
UTEST(move, DM_27_merge_ends)
{
    enum { B = 0x0B, C = 0x0C, D = 0x0D, E = 0x0E };
    ASSERT_TRUE(setup("dm27"));
    crew_state();
    FIGURE fig = crew_fig(0, 3);
    CHARACTER base;
    record_make('M', 3, &base);
    memset(base.conditions, 0, sizeof base.conditions);
    cond(&base, 1, B, 3);
    base.thac0 = D;
    base.hit_dice.sides = 8;
    base.hit_dice.count = 2;
    CHARACTER mine = base;
    cond(&mine, 0, C, 4);
    cond(&mine, 5, D, 9);
    cond(&mine, 9, E, 2);
    CHARACTER theirs = base;
    cond(&theirs, 0, D, 6);
    ASSERT_TRUE(record_put(0, 3, &theirs));
    deck_member_write_merged(&cs, &mine, &base, &fig, 0);
    CHARACTER got = record_at(0, 3);
    CONDITION want[10];
    memset(want, 0, sizeof want);
    want[0] = (CONDITION){D, 6};
    want[1] = (CONDITION){B, 3};
    want[2] = (CONDITION){C, 4};
    want[3] = (CONDITION){E, 2};
    EXPECT_EQ(0, memcmp(want, got.conditions, sizeof want));
    EXPECT_EQ(N(1), N(code_count(&got, D)));
    EXPECT_EQ(N(0), N(code_count(&got, 8)));
}

// CHR.md's fields as the test reads them: the byte i's field, its start and size. The scalars of
// 2 and 4 bytes, item_ids' and the attacks' words, next and name whole; every other byte its own.
static void field_of(int i, int *start, int *size)
{
    static const int multi[][2] = {
        {0x00, 2}, {0x02, 2}, {0x04, 2}, {0x06, 2},  {0x08, 2},   {0x0A, 2},
        {0x0C, 2}, {0x10, 2}, {0x1E, 4}, {0x3A, 4},  {0x56, 4},   {0x5A, 4},
        {0x5E, 2}, {0x60, 2}, {0x82, 2}, {0x128, 4}, {0x12C, 26},
    };
    for (size_t k = 0; k < COUNT(multi); k++) {
        if (i >= multi[k][0] && i < multi[k][0] + multi[k][1]) {
            *start = multi[k][0];
            *size = multi[k][1];
            return;
        }
    }
    if (i >= 0x62 && i < 0x82) {
        *start = 0x62 + (i - 0x62) / 2 * 2;
        *size = 2;
        return;
    }
    if (i >= 0x9C && i < 0xC6) {
        int a = 0x9C + (i - 0x9C) / 14 * 14;
        int o = i - a;
        if (o >= 4 && o < 10) {
            *start = a + 4 + (o - 4) / 2 * 2;
            *size = 2;
            return;
        }
    }
    *start = i;
    *size = 1;
}

// DM-19: every byte outside the conditions (+84 to +97): mine is base with that byte + 1, theirs
// base with every byte + 2: the byte's field is mine's, every other byte theirs'.
UTEST(move, DM_19_merge_every_field)
{
    ASSERT_TRUE(setup("dm19"));
    crew_state();
    FIGURE fig = crew_fig(0, 3);
    uint8_t base_rec[REC];
    uint8_t theirs_rec[REC];
    for (int j = 0; j < REC; j++) {
        base_rec[j] = (uint8_t)(j * 7 + 3);
        theirs_rec[j] = (uint8_t)(base_rec[j] + 2);
    }
    CHARACTER base;
    world_character_read(base_rec, &base);
    int fields = 0;
    for (int i = 0; i < REC; i++) {
        if (i >= 0x84 && i < 0x98) {
            continue;
        }
        uint8_t mine_rec[REC];
        memcpy(mine_rec, base_rec, REC);
        mine_rec[i] = (uint8_t)(mine_rec[i] + 1);
        CHARACTER mine;
        world_character_read(mine_rec, &mine);
        ASSERT_TRUE(raw_put(cs.board_file, 3 * REC, theirs_rec, REC));
        deck_member_write_merged(&cs, &mine, &base, &fig, 0);
        uint8_t got[REC];
        ASSERT_TRUE(raw_at(cs.board_file, 3 * REC, got, REC));
        int start = 0;
        int size = 0;
        field_of(i, &start, &size);
        for (int j = 0; j < REC; j++) {
            uint8_t want = j >= start && j < start + size ? mine_rec[j] : theirs_rec[j];
            if (got[j] != want) {
                fprintf(stderr, "DM-19 byte %d: byte %d is %d, not %d\n", i, j, got[j], want);
                fields++;
                break;
            }
        }
    }
    EXPECT_EQ(N(0), N(fields));
}

// DM-20: side 1 member 2 at first + 2 after the count word, its neighbours kept; without
// OPCREW.CRW nothing is written and active_base takes mine.
UTEST(move, DM_20_merge_side_1)
{
    ASSERT_TRUE(setup("dm20"));
    crew_state();
    FIGURE fig = crew_fig(1, 3);
    CHARACTER base;
    record_make('E', 5, &base);
    CHARACTER mine = base;
    mine.hp = 1234;
    deck_member_write_merged(&cs, &mine, &base, &fig, 2);
    CHARACTER got = record_at(1, 5);
    EXPECT_TRUE(same(&mine, &got));
    EXPECT_TRUE(record_is(1, 4, 'E', 4));
    EXPECT_TRUE(record_is(1, 6, 'E', 6));
    uint8_t count[2];
    ASSERT_TRUE(raw_at(cs.opcrew_file, 0, count, 2));
    EXPECT_EQ(N(OPCREW_N), N(count[0] | count[1] << 8));
    FILEOBJ *opcrew = cs.opcrew_file;
    cs.opcrew_file = NULL;
    record_make('E', 3, &cs.active_base);
    mine = cs.active_base;
    mine.hp = 4321;
    deck_member_write_merged(&cs, &mine, &cs.active_base, &fig, 0);
    cs.opcrew_file = opcrew;
    EXPECT_TRUE(record_is(1, 3, 'E', 3));
    EXPECT_TRUE(record_is(0, 3, 'M', 3));
    EXPECT_TRUE(same(&mine, &cs.active_base));
}

// --------------------------------------------------------------------- the turn's start
// (DM-21..23)

// g_otc's BOARD.CRW record k rewritten.
static bool board_set(int k, const CHARACTER *c)
{
    uint8_t rec[REC];
    world_character_write(c, rec);
    return raw_put(g_otc.board_file, k * REC, rec, REC);
}

// The order's second entry (order_pos 1) is figure 2: ours, alive, first 4, at (6, 7) on level 0
// and deck 0; record 4 "M4" with move m and conditions c1, c2 (0: none) and ai.
static bool turn_scene(uint8_t move, uint8_t c1, uint8_t c2, uint8_t ai)
{
    g_otc.order_pos = 1;
    order[1].figure = 2;
    figs[2].alive = 1;
    figs[2].first = 4;
    figs[2].members = 1;
    figs[2].pos.x = 6;
    figs[2].pos.y = 7;
    CHARACTER c;
    record_make('M', 4, &c);
    c.move = move;
    memset(c.conditions, 0, sizeof c.conditions);
    cond(&c, 2, c1, 5);
    cond(&c, 6, c2, 5);
    c.ai = ai;
    return board_set(4, &c);
}

// DM-21: the undo point the figure's (undo_deck too), active_pos its pos, its first member read
// (active_base equal), moves and undo_moves its move; [DR-1.0.1 #313] combat_weapon_get ported
// over an empty block (CP_313 §4): "NOT READIED" and missile 0 for a player's combatant, "HAND"
// and missile 0 for the computer's, nothing logged; the view followed (re-centred on (6, 7): 3 + 4
// x 20).
UTEST(move, DM_21_turn_begin)
{
    ASSERT_TRUE(setup("dm21"));
    for (int ai = 0; ai < 2; ai++) {
        fresh();
        ASSERT_TRUE(turn_scene(6, 0, 0, (uint8_t)ai));
        g_otc.active = NULL;
        g_otc.weapon_missile = 1;
        g_otc.undo_deck = 9;
        snprintf(g_otc.weapon_name, sizeof g_otc.weapon_name, "OLD NAME");
        OML_LEVEL *map = g_otc.map;
        combat_turn_begin();
        EXPECT_EQ(N(6), N(g_otc.undo_x));
        EXPECT_EQ(N(7), N(g_otc.undo_y));
        EXPECT_EQ(N(0), N(g_otc.undo_level));
        EXPECT_EQ(N(0), N(g_otc.undo_deck));
        EXPECT_TRUE(g_otc.active_pos == &figs[2].pos);
        ASSERT_TRUE(g_otc.active != NULL);
        EXPECT_STREQ("M4", g_otc.active->name);
        EXPECT_EQ(N(ai), N(g_otc.active->ai));
        EXPECT_TRUE(same(g_otc.active, &g_otc.active_base));
        EXPECT_EQ(N(6), N(g_otc.moves));
        EXPECT_EQ(N(6), N(g_otc.undo_moves));
        EXPECT_STREQ(ai == 0 ? "NOT READIED" : "HAND", g_otc.weapon_name);
        EXPECT_EQ(N(0), N(g_otc.weapon_missile));
        EXPECT_TRUE(g_otc.map == map);
        EXPECT_EQ(N(0), N(g_otc.level));
        EXPECT_EQ(N(3 + 4 * W), N(g_otc.view_cell));
    }
}

// DM-26: [DR-1.0.1 #313] the weapon's name and missile bit (CP_313 §4; CP_308 R-2): a player's
// combatant with entry 0 the BOW readied (40h): "BOW", missile 1; readied and identified (41h):
// "LONG BOW +1"; the SWORD unreadied: "NOT READIED". The computer's with the SWORD unreadied:
// "SWORD", missile 0; with only the BOW readied: "HAND" (shoot 0 skips missile weapons).
UTEST(move, DM_26_weapon_names)
{
    typedef struct T {
        uint8_t ai;
        int16_t id;
        uint16_t flags;
        const char *name;
        int missile;
    } T;
    const T ts[] = {{0, ID_BOW, 0x40, "BOW", 1},
                    {0, ID_BOW, 0x41, "LONG BOW +1", 1},
                    {0, ID_SWORD, 0x00, "NOT READIED", 0},
                    {1, ID_SWORD, 0x00, "SWORD", 0},
                    {1, ID_BOW, 0x40, "HAND", 0}};
    ASSERT_TRUE(setup("dm26"));
    for (size_t k = 0; k < COUNT(ts); k++) {
        fresh();
        ASSERT_TRUE(turn_scene(6, 0, 0, ts[k].ai));
        items_block[0].id = ts[k].id;
        items_block[0].flags = ts[k].flags;
        g_otc.weapon_missile = (uint8_t)(1 - ts[k].missile);
        combat_turn_begin();
        EXPECT_STREQ(ts[k].name, g_otc.weapon_name);
        EXPECT_EQ(N(ts[k].missile), N(g_otc.weapon_missile));
    }
}

// DM-22: hasted (1Dh) doubles, also with slow (30h) as well; slowed halves, at least 1.
UTEST(move, DM_22_haste_slow)
{
    typedef struct T {
        uint8_t move, c1, c2;
        int want;
    } T;
    const T ts[] = {{6, 0x1D, 0, 12},    {6, 0x30, 0, 3}, {2, 0x30, 0, 1},
                    {1, 0x30, 0, 1},     {0, 0x30, 0, 1}, {6, 0x30, 0x1D, 12},
                    {255, 0x1D, 0, 510}, {7, 0x30, 0, 3}, {0, 0, 0, 0}};
    ASSERT_TRUE(setup("dm22"));
    for (size_t k = 0; k < COUNT(ts); k++) {
        fresh();
        ASSERT_TRUE(turn_scene(ts[k].move, ts[k].c1, ts[k].c2, 0));
        combat_turn_begin();
        EXPECT_EQ(N(ts[k].want), N(g_otc.moves));
        EXPECT_EQ(N(ts[k].want), N(g_otc.undo_moves));
    }
}

// DM-23: the figure on another level or deck: that level read (level -1 of DNG0: 24 x 26; deck 1:
// DNG1.OML's level 0, 22 x 28), the shown level and deck the figure's, the view followed on it;
// both the shown ones: no read (a marker in the shown map kept).
UTEST(move, DM_23_turn_level)
{
    ASSERT_TRUE(setup("dm23"));
    fresh();
    ASSERT_TRUE(turn_scene(6, 0, 0, 0));
    figs[2].pos.level = -1;
    combat_turn_begin();
    EXPECT_EQ(N(-1), N(g_otc.level));
    EXPECT_EQ(N(0), N(g_otc.deck));
    EXPECT_TRUE(map_is(&dng0_lm1));
    EXPECT_EQ(N(3 + 4 * 24), N(g_otc.view_cell));
    fresh();
    ASSERT_TRUE(turn_scene(6, 0, 0, 0));
    figs[2].pos.deck = 1;
    combat_turn_begin();
    EXPECT_EQ(N(0), N(g_otc.level));
    EXPECT_EQ(N(1), N(g_otc.deck));
    EXPECT_TRUE(map_is(&dng1_l0));
    fresh();
    ASSERT_TRUE(turn_scene(6, 0, 0, 0));
    at(0, 0)->tile = 0xEE;
    combat_turn_begin();
    EXPECT_EQ(N(0xEE), N(at(0, 0)->tile));
    EXPECT_EQ(N(W), N(g_otc.map->h.width));
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_move: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
