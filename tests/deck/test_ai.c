// [DR-1.0.1 #320] deck.ai (TA-1.0.1.10 §4.1, §4.2, §4.9, §4.11, §8, AD-5, AD-10, AD-12, AD-21,
// AD-22; GD-1.0.1 RL-5, RL-6, PD-15, PD-18, PD-92, §13; coding plan CP_320 §4, D-12): game/deck's
// OVL24, the computer's choice, action and turn (ai_spell_count, ai_is_attack_spell,
// ai_weapon_choose, ai_spell_choose, ai_action_choose_decide, ai_action_choose, ai_action_run,
// ai_turn; SJ_decomp src/otc/OVL24.c; docs/game/otc-fight.md "The turn: ai_turn", "Choosing",
// "Acting", "Quirks (P5.65)"), on fixed maps, fixed streams and pinned clocks.
//
// The fixture is deck.ai_move's 40 x 40 scene (the program images ([maintenance #389] no hook), a
// scratch folder with BOARD.CRW and OPCREW.CRW of 40 unhurt records each, virtual time with
// combat_tick_handler, a 320 x 200 buffer read through the identity font, the icon library and
// tiles, deck.target's synthetic SPELLANM.LIB and a 4 x 4 PRAYSTRM.MSH; the level one block of
// exactly its cells, so that AddressSanitizer sees any read outside it), the active figure the
// enemy's E0 (OPCREW.CRW record 0) at (20, 20), with: a scratch ITEMS.ITM of 64 records (record j
// id j), of which 1 is a melee weapon, 2 a bow (use 41h, 2 attacks), 3 a crossbow (use 81h), 4 a
// usable wand (charges 9, PRAYER with flags 1), 5 a type-3 item no one can use, 3Ch arrows and 3Dh
// bolts; scratch MUSPELL.ITM (69 records) and CLERICSP.ITM (38), record i named "MU<i>" / "CL<i>",
// ship_hit 5Ah and range 6; one block of 16 COMBAT_ITEM entries per record in crew_items and
// enemy_items. The expected values come from the test's own models (Borland's generator: s x
// 015A4E35h + 1, the draw (s >> 16) & 7FFFh; the table of attack spells; the pause's arithmetic);
// nothing expected is computed by src/game/deck. Where a dependency's own result is the input of a
// row (AR-6's damage), the row measures it first on the same stream and says so.
//
// The rule rows (WC, SP; TA-1.0.1.10 §4.11) run on a local OtcState copied from the scene while
// g_otc holds a decoy world (rule_run), and check g_otc byte-equal and g_rand's seed unchanged
// after the call; the rows that run ai_action_run, ai_action_choose or ai_turn's allocating states
// check that no block is left live (run_live; mem_test_live). SN, IA and DC take no state. AT-1 and
// AT-6 to AT-9 run states that allocate nothing; their draws, like the action rows' attacks, are
// asserted where the row's model fixes them (CP_320 §4's preamble, narrowed so in the #320 cycle-2
// completion comment).
//
// Built a second time with DECK_AI_EXITS as test_deck_ai_exits, whose ai_exit cases end the
// process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each writes
// "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture). main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #376] AI-1, AI-2 (TA-1.0.1.12 §4.10, §10 T-3.4; GD-1.0.1 RL-14; coding plan CP_376
// §4): the call hook's record, set by start, holds every call Mel reports. ai_action_run's item
// sound 26 at action 0 with the sound on, then the item's own effect sound; none off or at actions
// 4, 7 and 8 (AR-7, AR-8).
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

// The screen, the level and the active figure's cell on it, a tile, the crew files, the figures
// block, the icon library, the map effects' list, the item blocks and files.
enum {
    SW = 320,
    SH = 200,
    BIG = 40,
    AX = 20,
    AY = 20,
    TILE = 0x249,
    TILES = 4,
    PIX = 24,
    REC = CHARACTER_SIZE,
    CREW_N = 40,
    FMAX = 24,
    ICON_SLOTS = 6,
    ICON_ENTRY = 4 + 4 * TILE,
    EFFECTS_MAX = 2000,
    LISTS = 10,
    SLOTS = 16,
    ITEMS_N = 64,
    ID_MELEE = 1,
    ID_BOW = 2,
    ID_XBOW = 3,
    ID_WAND = 4,
    ID_JUNK = 5,
    ID_BOWLIKE = 0x30, // [DR-1.0.1 #326]
    ID_ARROWS = 0x3C,
    ID_BOLTS = 0x3D,
    MU_N = 69,
    CL_N = 38
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static char root[PATH_LEN];
static char game[PATH_LEN];
static char save_dir[PATH_LEN];
static char current[PATH_LEN];

// ------------------------------------------------------------------------------ the fixture

static DRAWBUF *tgt;
static FONT *font;
static OML_LEVEL lvl;
static uint8_t tiles[TILES * TILE];
static uint8_t bwood[9 + 16];
static uint8_t mask_shape[TILE];
static uint8_t icons[ICON_SLOTS * 4 + ICON_SLOTS * ICON_ENTRY];
static FIGURE *figs;
static COMBAT_ORDER *order;
static COMBAT_EFFECT effects_block[EFFECTS_MAX];
static COMBAT_ITEM blk[2][LISTS][SLOTS];
static COMBAT_ITEM *crew_l[LISTS];
static COMBAT_ITEM *enemy_l[LISTS];
// The clouds' four frames (spellanm10, deck.turn's): a size word and a 4 x 4 MSH each.
enum { CLOUD_FRAME = 2 + 9 + 16 };
static uint8_t anim10[4 * CLOUD_FRAME];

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

// The icon library: slot k's u32 offset, its 4 bytes, then frames 0-3 of 24 x 24.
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

#ifndef DECK_AI_EXITS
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

// Every module the functions touch at its program image; leaf's scratch folder
// with an empty installation, the save folder and the current game. [maintenance #389]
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

// Crew record k of a file ('M' BOARD.CRW, 'E' OPCREW.CRW): name "<p><k>"; hp 60 of 60 (unhurt),
// move 5, level 1, class 4, STR 10, race 0; ai 1 for 'E'; no condition; one attack slot (chance
// 100, a weapon's).
static void record_make(char p, int k, CHARACTER *c)
{
    memset(c, 0, sizeof *c);
    snprintf(c->name, sizeof c->name, "%c%d", p, k);
    c->hp = 60;
    c->hp_max = 60;
    c->move = 5;
    c->level = 1;
    c->class_bits = 4;
    c->abilities[0] = 10;
    c->ai = (uint8_t)(p == 'E' ? 1 : 0);
    c->attack_count = 1;
    c->attacks[0].chance = 100;
    c->attacks[0].flags_a = 1;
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

#ifndef DECK_AI_EXITS
// Record k of side's crew file rewritten in place.
static bool rec_put(int side, int k, const CHARACTER *c)
{
    uint8_t rec[REC];
    world_character_write(c, rec);
    FILEOBJ *f = side == 0 ? g_otc.board_file : g_otc.opcrew_file;
    int32_t at = (int32_t)k * REC + (side == 0 ? 0 : 2);
    return f != NULL && file_seek(f, at, 0) == 0 && file_write(f, rec, REC) == REC;
}
#endif

// name in the scratch installation (content_set_installation again to see it).
static bool inst_put(const char *name, const void *bytes, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game, name);
    return host_save_file(path, bytes, n);
}

// Figure i: side, its first record first, members (alive and able), 1 x 1 at (x, y) on level 1,
// deck 1.
static FIGURE *fig_set(int i, uint8_t side, uint8_t first, uint8_t members, int x, int y)
{
    FIGURE *f = &figs[i];
    memset(f, 0, sizeof *f);
    f->side = side;
    f->first = first;
    f->members = members;
    f->alive = members;
    f->able = members;
    f->pos.deck = 1;
    f->pos.level = 1;
    f->pos.x = (int16_t)x;
    f->pos.y = (int16_t)y;
    f->pos.width = 1;
    f->pos.height = 1;
    f->pos.icon = (uint8_t)(i % 5);
    if (g_otc.figure_count <= i) {
        g_otc.figure_count = (int16_t)(i + 1);
    }
    return f;
}

// deck.target's synthetic SPELLANM.LIB (CP_316 C-6): 12 offsets, then entry e: its frame count
// n, then n frames of a size word s and a type-0 MSH of w x h (s = 9 + w h), every pixel of frame f
// 0A0h + 8e + f.
enum { ANM_ENTRIES = 12 };
static const uint8_t anm_shape[ANM_ENTRIES][3] = {
    {5, 20, 16}, {5, 8, 8},   {5, 16, 12}, {5, 8, 8}, {6, 24, 24}, {6, 24, 24},
    {6, 24, 24}, {6, 24, 24}, {5, 20, 16}, {8, 8, 7}, {5, 8, 8},   {5, 8, 8}};
static uint8_t anm_lib[ANM_ENTRIES * 4 + 12 * 2 + 8 * (2 + 9 + 24 * 24) * ANM_ENTRIES];

static size_t anm_make(void)
{
    size_t at = ANM_ENTRIES * 4;
    for (int e = 0; e < ANM_ENTRIES; e++) {
        int n = anm_shape[e][0];
        int w = anm_shape[e][1];
        int h = anm_shape[e][2];
        anm_lib[e * 4] = (uint8_t)at;
        anm_lib[e * 4 + 1] = (uint8_t)(at >> 8);
        anm_lib[e * 4 + 2] = (uint8_t)(at >> 16);
        anm_lib[e * 4 + 3] = 0;
        put_le16(anm_lib + at, (uint16_t)n);
        at += 2;
        for (int f = 0; f < n; f++) {
            put_le16(anm_lib + at, (uint16_t)(9 + w * h));
            at += 2;
            memset(anm_lib + at, 0, 9);
            put_le16(anm_lib + at + 4, (uint16_t)w);
            put_le16(anm_lib + at + 6, (uint16_t)h);
            memset(anm_lib + at + 9, 0xA0 + 8 * e + f, (size_t)w * (size_t)h);
            at += 9 + (size_t)w * (size_t)h;
        }
    }
    return at;
}

// A 4 x 4 MSH (an explosion's step needs 3 pixels or more).
static bool msh_file(const char *name, uint8_t first)
{
    uint8_t b[9 + 16];
    memset(b, 0, sizeof b);
    b[4] = 4;
    b[6] = 4;
    for (int i = 0; i < 16; i++) {
        b[9 + i] = (uint8_t)(first + i);
    }
    return inst_put(name, b, sizeof b);
}

// The level of w x h visible floor (flags 4, area 1) in one block of exactly its cells, the last
// call's block freed.
static void level_make(int w, int h)
{
    free(lvl.cells);
    memset(&lvl, 0, sizeof lvl);
    lvl.h.width = (uint8_t)w;
    lvl.h.height = (uint8_t)h;
    lvl.cells = malloc((size_t)w * (size_t)h * sizeof(OML_CELL));
    if (lvl.cells == NULL) {
        exit(98);
    }
    for (int i = 0; i < w * h; i++) {
        lvl.cells[i].tile = 0;
        lvl.cells[i].flags = 0x04;
        lvl.cells[i].area = 1;
    }
}

// ITEMS.ITM's record j (id j, name "I<j>"): MELEE (1: 0Ah, range 1, 1 attack, 1d1 + 2), BOW (2:
// 0Ah, use 41h, 2 attacks, range 6), XBOW (3: 0Ah, use 81h, 1 attack, range 6), WAND (4: type 3,
// traits 1, flags 1, quantity 1, charges 9, range 6, effect PRAYER (58h) with flags 1, so that a
// use spends charges), JUNK (5: type 3, no trait), ARROWS (3Ch, 0Bh), BOLTS (3Dh, 0Bh); the rest
// type 0.
static void item_model(int j, ITEM *it)
{
    memset(it, 0, sizeof *it);
    it->id = (int16_t)j;
    snprintf(it->name, sizeof it->name, "I%d", j);
    switch (j) {
    case ID_MELEE:
        it->type = 0x0A;
        it->attacks = 1;
        it->range[0] = 1;
        it->damage_sm = (DICE){1, 1, 2};
        it->damage_l = it->damage_sm;
        snprintf(it->generic_name, sizeof it->generic_name, "MELEE");
        break;
    case ID_BOW:
    case ID_XBOW:
        it->type = 0x0A;
        it->use = (uint8_t)(j == ID_BOW ? 0x41 : 0x81);
        it->attacks = (uint8_t)(j == ID_BOW ? 2 : 1);
        it->range[0] = 6;
        snprintf(it->generic_name, sizeof it->generic_name, "%s", j == ID_BOW ? "BOW" : "XBOW");
        break;
    case ID_WAND:
        it->type = 3;
        it->traits = 1;
        it->flags = 1;
        it->quantity = 1;
        it->charges = 9;
        it->range[0] = 6;
        it->effects[0].effect = 0x58;
        it->effects[0].flags = 1;
        snprintf(it->generic_name, sizeof it->generic_name, "WAND");
        break;
    case ID_JUNK:
        it->type = 3;
        snprintf(it->generic_name, sizeof it->generic_name, "JUNK");
        break;
    case ID_BOWLIKE: // [DR-1.0.1 #326] a weapon with the bow's use bit but not the missile's
        it->type = 0x0A;
        it->use = 0x40;
        it->attacks = 1;
        it->range[0] = 1;
        snprintf(it->generic_name, sizeof it->generic_name, "BOWLIKE");
        break;
    case ID_ARROWS:
    case ID_BOLTS:
        it->type = 0x0B;
        snprintf(it->generic_name, sizeof it->generic_name, "%s",
                 j == ID_ARROWS ? "ARROWS" : "BOLTS");
        break;
    default:
        break;
    }
}

// ITEMS.ITM, MUSPELL.ITM and CLERICSP.ITM in the installation (seen again), ITEMS.ITM opened 'c'.
static bool item_files(void)
{
    static uint8_t bytes[MU_N * ITEM_SIZE];
    for (int j = 0; j < ITEMS_N; j++) {
        ITEM it;
        item_model(j, &it);
        world_item_write(&it, bytes + (size_t)j * ITEM_SIZE);
    }
    if (!inst_put("ITEMS.ITM", bytes, (size_t)ITEMS_N * ITEM_SIZE)) {
        return false;
    }
    for (int k = 0; k < 2; k++) {
        int n = k == 0 ? MU_N : CL_N;
        for (int i = 0; i < n; i++) {
            ITEM it;
            memset(&it, 0, sizeof it);
            it.id = (int16_t)i;
            it.ship_hit = 0x5A;
            it.range[0] = 6;
            snprintf(it.name, sizeof it.name, "%s%d", k == 0 ? "MU" : "CL", i);
            world_item_write(&it, bytes + (size_t)i * ITEM_SIZE);
        }
        if (!inst_put(k == 0 ? "MUSPELL.ITM" : "CLERICSP.ITM", bytes, (size_t)n * ITEM_SIZE)) {
            return false;
        }
    }
    if (!content_set_installation(game)) {
        return false;
    }
    g_otc.items_file = file_open("items.itm", "c");
    return g_otc.items_file != NULL;
}

// [DR-1.0.1 #316] The tick observer: combat_tick_handler.
static void obs_tick(void) { combat_tick_handler(); }

// The scene: start(leaf); the buffer, the font, the images; the 40 x 40 level; the view's corner
// three cells up and left of (20, 20), margin 2, shown level 1, deck 1; the crew files opened;
// SPELLANM.LIB opened 'c' as spellanm_file; PRAYSTRM.MSH; the item files; the item blocks zeroed;
// the map effects' list empty, the clouds' frames (deck.turn's); crew_count, enemy_count and
// officer_count 10, both level sums 10; the figures' block zeroed, figure 0 the enemy's (OPCREW.CRW
// record 0, "E0") at (20, 20), the order entry 0 figure 0, order_pos 0, active_pos figure 0's, the
// active read from it; phase 2, undo_moves 6, no sound, music, bars or button animations,
// combat_delay 0; ai_item zeroed; virtual time from 0 with the tick observer.
static bool scene(const char *leaf)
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
    level_make(BIG, BIG);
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
    g_otc.view_cell = (int16_t)((AY - 3) * BIG + AX - 3);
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
    if (g_otc.board_file == NULL || g_otc.opcrew_file == NULL ||
        !inst_put("SPELLANM.LIB", anm_lib, anm_make()) || !msh_file("PRAYSTRM.MSH", 0x91) ||
        !item_files()) {
        return false;
    }
    g_otc.spellanm_file = file_open("spellanm.lib", "c");
    if (g_otc.spellanm_file == NULL) {
        return false;
    }
    memset(blk, 0, sizeof blk);
    for (int i = 0; i < LISTS; i++) {
        crew_l[i] = blk[0][i];
        enemy_l[i] = blk[1][i];
    }
    g_otc.crew_items = crew_l;
    g_otc.enemy_items = enemy_l;
    memset(effects_block, 0, sizeof effects_block);
    g_otc.effects = effects_block;
    g_otc.effect_count = 0;
    g_otc.effect_max = EFFECTS_MAX;
    for (int k = 0; k < 4; k++) {
        put_le16(anim10 + k * CLOUD_FRAME, CLOUD_FRAME - 2);
        msh_put(anim10 + k * CLOUD_FRAME + 2, 4, 4, 0x30);
    }
    g_otc.spellanm10 = anim10;
    g_otc.anim10.frame = 0;
    g_otc.anim10.frame_count = 4;
    g_otc.anim10.mode = 0;
    g_otc.crew_count = LISTS;
    g_otc.enemy_count = LISTS;
    g_otc.officer_count = LISTS;
    g_otc.crew_levels = 10;
    g_otc.enemy_levels = 10;
    figs = mem_alloc("test figures", FMAX * sizeof(FIGURE));
    order = mem_alloc("test order", FMAX * sizeof(COMBAT_ORDER));
    if (figs == NULL || order == NULL) {
        return false;
    }
    memset(figs, 0, FMAX * sizeof(FIGURE));
    memset(order, 0, FMAX * sizeof(COMBAT_ORDER));
    g_otc.figures = figs;
    g_otc.init_order = order;
    g_otc.figure_count = 0;
    (void)fig_set(0, 1, 0, 1, AX, AY);
    g_otc.order_pos = 0;
    g_otc.active_pos = &figs[0].pos;
    g_otc.active = NULL;
    (void)combat_active_read(&g_otc, &figs[0]);
    g_otc.phase = 2;
    g_otc.round = 0;
    g_otc.undo_moves = 6;
    g_otc.moves = 6;
    memset(&g_otc.ai_item, 0, sizeof g_otc.ai_item);
    g_prefs.combat_delay = 0;
    g_prefs.sound = 0;
    g_prefs.music = 0;
    g_prefs.hp_bars = 0;
    g_prefs.button_anims = 0;
    host_use_virtual_time(&clock_1993, NULL, NULL);
    tick_reset();
    timer_set_tick_handler(obs_tick);
    return true;
}

// The active's item_ids: n nonzero (the count ai_weapon_choose takes), the rest 0.
static void ids_count(int n)
{
    for (int i = 0; i < 16; i++) {
        g_otc.active->item_ids[i] = (int16_t)(i < n ? 100 + i : 0);
    }
}

// Entry k of the block of side's record r.
static COMBAT_ITEM *ent(int side, int r, int k) { return &blk[side][r][k]; }

#ifndef DECK_AI_EXITS
// The block of side's record r: entries 0..n-1 the ids (quantity 0), the rest untouched.
static void block_set(int side, int r, const int16_t *ids, int n)
{
    for (int k = 0; k < n; k++) {
        ent(side, r, k)->id = ids[k];
    }
}
#endif

// A cloud of kind at (x, y) on level (combat_effect_add on that shown level).
static void cloud(int x, int y, uint8_t kind, int level)
{
    int16_t keep = g_otc.level;
    g_otc.level = (int16_t)level;
    combat_effect_add(&g_otc, (int16_t)x, (int16_t)y, kind, 5);
    g_otc.level = keep;
}

#ifdef DECK_AI_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

static void aix_scene(const char *leaf)
{
    if (!scene(leaf)) {
        exit(98);
    }
    ids_count(1);
    ent(1, 0, 0)->id = ID_MELEE;
}

// AIX-1 to AIX-3: ai_weapon_choose with attack_count 4, enemy_items NULL, and the figure's first
// at enemy_count: proc_fatal(FATAL_PORT, 0, "ai_weapon_choose") before the slots and the block
// (TA-1.0.1.10 AD-12 (c); CP_320 C-5).
UTEST(ai_exit, AIX_1_attack_count_4)
{
    (void)utest_result;
    aix_scene("aix1");
    g_otc.active->attack_count = 4;
    marker("AIX-1");
    ai_weapon_choose(&g_otc);
    returned();
}

UTEST(ai_exit, AIX_2_enemy_items_null)
{
    (void)utest_result;
    aix_scene("aix2");
    g_otc.enemy_items = NULL;
    marker("AIX-2");
    ai_weapon_choose(&g_otc);
    returned();
}

UTEST(ai_exit, AIX_3_first_at_count)
{
    (void)utest_result;
    aix_scene("aix3");
    figs[0].first = LISTS;
    marker("AIX-3");
    ai_weapon_choose(&g_otc);
    returned();
}

// AIX-4, AIX-5: the active's name (26 bytes) with no NUL, in state 0 on a 39h cloud and afraid
// (8): proc_fatal(FATAL_PORT, 0, "ai_turn") before the format (AD-12 (c); CP_320 C-5).
UTEST(ai_exit, AIX_4_cloud_name)
{
    (void)utest_result;
    aix_scene("aix4");
    cloud(AX, AY, 0x39, 1);
    memset(g_otc.active->name, 'A', sizeof g_otc.active->name);
    g_otc.ai_state = 0;
    marker("AIX-4");
    ai_turn();
    returned();
}

UTEST(ai_exit, AIX_5_flee_name)
{
    (void)utest_result;
    aix_scene("aix5");
    char_condition_add(g_otc.active, 8, 3);
    memset(g_otc.active->name, 'A', sizeof g_otc.active->name);
    g_otc.ai_state = 0;
    marker("AIX-5");
    ai_turn();
    returned();
}

// AIX-6: ai_state 7, past state 6: error_exit(333h), kept (CP_320 C-5).
UTEST(ai_exit, AIX_6_state_7)
{
    (void)utest_result;
    aix_scene("aix6");
    g_otc.ai_state = 7;
    marker("AIX-6");
    ai_turn();
    returned();
}

// AIX-7: ai_action_run with order_pos at figures_max (24): proc_fatal(FATAL_PORT, 0,
// "ai_action_run") (deck_order_figure; AD-12 (c)).
UTEST(ai_exit, AIX_7_order_pos)
{
    (void)utest_result;
    aix_scene("aix7");
    g_otc.order_pos = FMAX;
    marker("AIX-7");
    ai_action_run();
    returned();
}

// AIX-8: DC-7's other side: a mage (20h) with one spell counted and the map effects' table NULL
// with a count of 1: combat_effect_at's bounds, proc_fatal(FATAL_PORT, 0, "combat_effect_at").
UTEST(ai_exit, AIX_8_effects_null)
{
    (void)utest_result;
    aix_scene("aix8");
    g_otc.active->class_bits = 0x20;
    g_otc.active->mage_memorized[0] = 1;
    g_otc.effects = NULL;
    g_otc.effect_count = 1;
    ITEM it;
    memset(&it, 0, sizeof it);
    AiActionChooseView view = {&g_otc, g_otc.active, g_otc.active_pos, &it};
    AiActionChooseDecision d = {0, 0, false};
    BorlandRand r;
    brand_srand(&r, 1);
    marker("AIX-8");
    ai_action_choose_decide(&view, &r, &d);
    returned();
}

#else

// ------------------------------------------------------------------------------ the helpers

static int16_t m_draw(uint32_t *s)
{
    *s = *s * 0x015A4E35u + 1u;
    return (int16_t)((*s >> 16) & 0x7FFF);
}

// The draws made since from (g_rand at from), or -1 past 5000.
static int draws_since(uint32_t from)
{
    uint32_t m = from;
    for (int n = 0; n <= 5000; n++) {
        if (m == g_rand.seed) {
            return n;
        }
        (void)m_draw(&m);
    }
    return -1;
}

// One draw's constraint: its quotient draw x sides / 8000h within [lo, hi].
typedef struct Q {
    int sides, lo, hi;
} Q;

// A seed whose draws k < n meet q[k].
static uint16_t seed_q(const Q *q, int n)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        uint32_t m = s;
        bool ok = true;
        for (int k = 0; ok && k < n; k++) {
            int v = (int32_t)m_draw(&m) * q[k].sides / 0x8000;
            ok = v >= q[k].lo && v <= q[k].hi;
        }
        if (ok) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

// The identity font's text at (x, y) all in one colour (not 0); color returned through *c.
static bool text_at(int x, int y, const char *text, uint8_t *c)
{
    long pixels = 0;
    uint8_t want = 0;
    for (const char *s = text; *s != '\0'; s++) {
        uint8_t b = (uint8_t)*s;
        for (int r = 0; r < 6; r++) {
            uint8_t bits = r < 3 ? b : (uint8_t)(b << 4);
            for (int k = 0; k < 8; k++) {
                if ((bits & (0x80 >> k)) == 0) {
                    continue;
                }
                if (x + k >= SW || y + r >= SH) {
                    return false;
                }
                uint8_t p = tgt->bits[(y + r) * SW + x + k];
                if (pixels == 0) {
                    want = p;
                }
                if (p == 0 || p != want) {
                    return false;
                }
                pixels++;
            }
        }
        x += b == ' ' ? 2 : 6;
    }
    if (c != NULL) {
        *c = want;
    }
    return pixels > 0;
}

// One of the message box's five lines starts with text in color (test_round.c's line_is); color
// 0 matches any colour.
static bool line_any(const char *text, uint8_t color)
{
    for (int k = 0; k < 5; k++) {
        uint8_t c = 0;
        if (text_at(11, 159 + 7 * k, text, &c) && (color == 0 || c == color)) {
            return true;
        }
    }
    return false;
}

// The message box's area (rows 158 to 195, columns 8 to 175) all 0: nothing was shown.
static bool box_empty(void)
{
    for (int y = 158; y < 196; y++) {
        for (int x = 8; x < 176; x++) {
            if (tgt->bits[y * SW + x] != 0) {
                return false;
            }
        }
    }
    return true;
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

// Condition code's duration in c, or -1 when c lacks it.
static int dur_of(const CHARACTER *c, uint8_t code)
{
    for (size_t i = 0; i < COUNT(c->conditions); i++) {
        if (c->conditions[i].code == code) {
            return c->conditions[i].duration;
        }
    }
    return -1;
}

// Every record of both crew files, byte for byte.
typedef struct Snap {
    uint8_t b[2][CREW_N][REC];
} Snap;
static Snap snap_a;
static Snap snap_b;

static void recs_snap(Snap *s)
{
    for (int side = 0; side < 2; side++) {
        FILEOBJ *f = side == 0 ? g_otc.board_file : g_otc.opcrew_file;
        for (int k = 0; k < CREW_N; k++) {
            int32_t at_byte = (int32_t)k * REC + (side == 0 ? 0 : 2);
            if (file_seek(f, at_byte, 0) != 0 || file_read(f, s->b[side][k], REC) != REC) {
                exit(98);
            }
        }
    }
}

// A record of side k with its fields changed by the caller: read, changed through fn, written.
static void rec_hp(int side, int k, int16_t hp)
{
    CHARACTER c = rec_get(side, k);
    c.hp = hp;
    if (!rec_put(side, k, &c)) {
        exit(98);
    }
}

// Record k of side with one natural attack (chance 100, flags_a 2) of damage dice d.
static void rec_claw(int side, int k, DICE d)
{
    CHARACTER c = rec_get(side, k);
    c.attack_count = 1;
    c.attacks[0].chance = 100;
    c.attacks[0].flags_a = 2;
    c.attacks[0].damage = d;
    if (!rec_put(side, k, &c)) {
        exit(98);
    }
}

// ai_item read from ITEMS.ITM record id.
static void item_take(int16_t id) { (void)combat_item_read(&g_otc, id, &g_otc.ai_item); }

// fn (ai_action_run, ai_turn or ai_action_choose) with the live blocks counted around it (CP_320
// §4's preamble): true when the call left none behind and freed none it did not take.
static bool run_live(void (*fn)(void))
{
    size_t live = mem_test_live();
    fn();
    bool ok = mem_test_live() == live;
    if (!ok) {
        fprintf(stderr, "live blocks %zu after the call, %zu before\n", mem_test_live(), live);
    }
    return ok;
}

// The attack spells (index + 1) of OTC DGROUP 202C (CP_320 C-2), the test's own copy.
static const int attack_spells[24] = {1,    7,    0x0C, 0x0D, 0x0F, 0x10, 0x13, 0x18,
                                      0x19, 0x1B, 0x21, 0x23, 0x26, 0x28, 0x2A, 0x32,
                                      0x34, 0x36, 0x38, 0x39, 0x3A, 0x40, 0x41, 0x45};

// ---------------------------------------------------------------- SN, IA: the counting rules

// SN-1: ai_spell_count: class 1 with cleric_memorized[8] alone (1); [9] alone (0: only the first 9
// count); [0], [4], [8] (3); class 20h the same on mage_memorized; class 1 with only the mage list
// set and class 20h with only the cleric list (0); class 4 and class 21h with both lists full (0,
// 0).
UTEST(ai, SN_1_spell_count)
{
    static const int sets[3][4] = {{1, 8}, {1, 9}, {3, 0, 4, 8}};
    static const int want[3] = {1, 0, 3};
    for (int cls = 0; cls < 2; cls++) {
        for (int k = 0; k < 3; k++) {
            for (int other = 0; other < 2; other++) {
                CHARACTER c;
                memset(&c, 0, sizeof c);
                c.class_bits = (uint8_t)(cls == 0 ? 1 : 0x20);
                bool mage = (cls == 1) != (other == 1);
                for (int i = 0; i < sets[k][0]; i++) {
                    if (mage) {
                        c.mage_memorized[sets[k][1 + i]] = 1;
                    } else {
                        c.cleric_memorized[sets[k][1 + i]] = 1;
                    }
                }
                EXPECT_EQ(N(other == 0 ? want[k] : 0), N(ai_spell_count(&c)));
            }
        }
    }
    static const uint8_t full[2] = {4, 0x21};
    for (int k = 0; k < 2; k++) {
        CHARACTER c;
        memset(&c, 0, sizeof c);
        c.class_bits = full[k];
        memset(c.cleric_memorized, 1, sizeof c.cleric_memorized);
        memset(c.mage_memorized, 1, sizeof c.mage_memorized);
        EXPECT_EQ(N(0), N(ai_spell_count(&c)));
    }
}

// IA-1: ai_is_attack_spell over -1 to 70: 1 exactly for the 24 entries - 1 (0 and 68, 45h - 1,
// among them); 0 for 1, 5, 69, 70 and for -1 (the terminator 0 is not matched).
UTEST(ai, IA_1_table)
{
    for (int i = -1; i <= 70; i++) {
        int want = 0;
        for (size_t k = 0; k < COUNT(attack_spells); k++) {
            want = want != 0 || attack_spells[k] - 1 == i ? 1 : 0;
        }
        EXPECT_EQ(N(want), N(ai_is_attack_spell((int16_t)i)));
    }
    EXPECT_EQ(N(1), N(ai_is_attack_spell(0)));
    EXPECT_EQ(N(1), N(ai_is_attack_spell(68)));
    EXPECT_EQ(N(0), N(ai_is_attack_spell(-1)));
    EXPECT_EQ(N(0), N(ai_is_attack_spell(69)));
}

// ------------------------------------------------- the rule rows' local state (TA §4.11)

// The rule rows (WC, SP; CP_320 §4's preamble, D6): the function runs on loc, a local OtcState
// copied from the scene, while g_otc holds a decoy world, so that a read through g_otc in place of
// s gives another result: no figures counted (combat_enemy_adjacent and ai_goal_find find none),
// the active a zeroed record (no class, attacks or items), both item lists blocks of zero entries,
// and the item file MUSPELL.ITM's handle (other records). rule_run is true when g_otc is byte-equal
// after the call, g_rand's seed unchanged (no draw) and no block left live; the row asserts its
// results on loc.
static OtcState loc;
static OtcState g_seen;
static CHARACTER decoy_active;
static COMBAT_ITEM decoy_blk[SLOTS];
static COMBAT_ITEM *decoy_l[LISTS];

static bool rule_run(void (*fn)(OtcState *))
{
    memcpy(&loc, &g_otc, sizeof loc);
    memset(&decoy_active, 0, sizeof decoy_active);
    memset(decoy_blk, 0, sizeof decoy_blk);
    for (int i = 0; i < LISTS; i++) {
        decoy_l[i] = decoy_blk;
    }
    g_otc.figure_count = 0;
    g_otc.active = &decoy_active;
    g_otc.crew_items = decoy_l;
    g_otc.enemy_items = decoy_l;
    g_otc.items_file = file_open("muspell.itm", "c");
    if (g_otc.items_file == NULL) {
        exit(98);
    }
    memcpy(&g_seen, &g_otc, sizeof g_seen);
    brand_srand(&g_rand, 4321);
    size_t live = mem_test_live();
    fn(&loc);
    bool same = memcmp(&g_seen, &g_otc, sizeof g_seen) == 0;
    bool ok = same && g_rand.seed == 4321u && mem_test_live() == live;
    if (!ok) {
        fprintf(stderr, "rule row: g_otc %s, seed %u, live %zu of %zu\n", same ? "kept" : "changed",
                (unsigned)g_rand.seed, mem_test_live(), live);
    }
    file_close(g_otc.items_file);
    g_otc.items_file = NULL;
    return ok;
}

// ------------------------------------------------------------------ WC: ai_weapon_choose

// The scene for the weapon rows: the active E0 with n items counted and its block the ids.
static bool wc_scene(const char *leaf, const int16_t *ids, int n)
{
    if (!scene(leaf)) {
        return false;
    }
    ids_count(n);
    block_set(1, 0, ids, n);
    return true;
}

// WC-1: attack_count 3 with flags_b 1 in slot 2 (the count's last): "PSI BLAST" in both names,
// range[0] 6, type 0Dh, 1 attack, every other byte 0; the slot left at another figure's entry, the
// source NULL. With attack_count 2 (slot 2 past the count): the item search, the melee weapon. On
// loc (rule_run), as every WC row.
UTEST(ai, WC_1_psi)
{
    static const int16_t ids[1] = {ID_MELEE};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(wc_scene("wc1", ids, 1));
        g_otc.active->attack_count = (uint8_t)(k == 0 ? 3 : 2);
        g_otc.active->attacks[2].flags_b = 1;
        COMBAT_ITEM *other = ent(1, 5, 3);
        g_otc.ai_item_slot = other;
        g_otc.ai_item_source = other;
        memset(&g_otc.ai_item, 0x55, sizeof g_otc.ai_item);
        EXPECT_TRUE(rule_run(ai_weapon_choose));
        if (k == 0) {
            ITEM want;
            memset(&want, 0, sizeof want);
            snprintf(want.name, sizeof want.name, "PSI BLAST");
            snprintf(want.generic_name, sizeof want.generic_name, "PSI BLAST");
            want.range[0] = 6;
            want.type = 0x0D;
            want.attacks = 1;
            EXPECT_EQ(0, memcmp(&want, &loc.ai_item, sizeof want));
            EXPECT_TRUE(loc.ai_item_slot == other);
            EXPECT_TRUE(loc.ai_item_source == NULL);
        } else {
            EXPECT_EQ(N(ID_MELEE), N(loc.ai_item.id));
            EXPECT_TRUE(loc.ai_item_slot == ent(1, 0, 0));
            EXPECT_TRUE(loc.ai_item_source == ent(1, 0, 0));
        }
    }
}

// WC-2: no nonzero item_ids; three counted with every entry 0: natural_attack_item's item ("CLAW",
// range 1, 1 attack, type 0Ah, the slot's dice 6d2 + 1 in both), the slot and the source NULL.
UTEST(ai, WC_2_natural)
{
    static const int16_t ids[3] = {0, 0, 0};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(wc_scene("wc2", ids, k == 0 ? 0 : 3));
        g_otc.active->attacks[0].damage = (DICE){6, 2, 1};
        g_otc.ai_item_slot = ent(1, 5, 0);
        g_otc.ai_item_source = ent(1, 5, 0);
        EXPECT_TRUE(rule_run(ai_weapon_choose));
        EXPECT_STREQ("CLAW", loc.ai_item.generic_name);
        EXPECT_EQ(N(1), N(loc.ai_item.range[0]));
        EXPECT_EQ(N(1), N(loc.ai_item.attacks));
        EXPECT_EQ(N(0x0A), N(loc.ai_item.type));
        EXPECT_EQ(N(6), N(loc.ai_item.damage_sm.sides));
        EXPECT_EQ(N(2), N(loc.ai_item.damage_l.count));
        EXPECT_TRUE(loc.ai_item_slot == NULL);
        EXPECT_TRUE(loc.ai_item_source == NULL);
    }
}

// One weapon row: the block ids (n counted, m entries set), the expected id and entry (slot and
// source), after ai_weapon_choose on loc.
static void wc_row(int *fails, const int16_t *ids, int n, int m, int16_t want_id, int want_k)
{
    if (!wc_scene("wcx", ids, m)) {
        exit(98);
    }
    ids_count(n);
    bool ok = rule_run(ai_weapon_choose) && loc.ai_item.id == want_id &&
              loc.ai_item_slot == ent(1, 0, want_k) && loc.ai_item_source == ent(1, 0, want_k);
    if (!ok) {
        fprintf(stderr, "wc row: id %d, want %d\n", loc.ai_item.id, want_id);
        (*fails)++;
    }
}

// WC-3: [melee, wand, bow], count 3: the wand (loop 1), entry 1; [melee, junk, wand]: entry 2, the
// count's last; [melee, junk, junk, wand] with count 3: the wand not seen, loop 3's melee.
UTEST(ai, WC_3_usable)
{
    int fails = 0;
    const int16_t a[3] = {ID_MELEE, ID_WAND, ID_BOW};
    const int16_t b[3] = {ID_MELEE, ID_JUNK, ID_WAND};
    const int16_t c[4] = {ID_MELEE, ID_JUNK, ID_JUNK, ID_WAND};
    wc_row(&fails, a, 3, 3, ID_WAND, 1);
    wc_row(&fails, b, 3, 3, ID_WAND, 2);
    wc_row(&fails, c, 3, 4, ID_MELEE, 0);
    EXPECT_EQ(0, fails);
}

// WC-4: [melee, bow, arrows] with the arrows' quantity 2 (the bow's attacks) and 1, no enemy
// adjacent: the bow (entry 1), nothing spent; the melee (loop 3's first 0Ah).
UTEST(ai, WC_4_ammunition)
{
    const int16_t ids[3] = {ID_MELEE, ID_BOW, ID_ARROWS};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(wc_scene("wc4", ids, 3));
        ent(1, 0, 2)->quantity = (int8_t)(k == 0 ? 2 : 1);
        EXPECT_TRUE(rule_run(ai_weapon_choose));
        EXPECT_EQ(N(k == 0 ? ID_BOW : ID_MELEE), N(loc.ai_item.id));
        EXPECT_TRUE(loc.ai_item_slot == ent(1, 0, k == 0 ? 1 : 0));
        EXPECT_TRUE(loc.ai_item_source == loc.ai_item_slot);
        EXPECT_EQ(N(k == 0 ? 2 : 1), N(ent(1, 0, 2)->quantity));
    }
}

// WC-5: [melee, bow, arrows (2)] with our figure adjacent at (21, 20): the melee; [bow, melee,
// arrows] adjacent: the bow (loop 3's first 0Ah); adjacent_x/_y the enemy's cell.
UTEST(ai, WC_5_adjacent)
{
    const int16_t a[3] = {ID_MELEE, ID_BOW, ID_ARROWS};
    const int16_t b[3] = {ID_BOW, ID_MELEE, ID_ARROWS};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(wc_scene("wc5", k == 0 ? a : b, 3));
        ent(1, 0, 2)->quantity = 2;
        (void)fig_set(1, 0, 1, 1, AX + 1, AY);
        g_otc.adjacent_x = 0;
        g_otc.adjacent_y = 0;
        EXPECT_TRUE(rule_run(ai_weapon_choose));
        EXPECT_EQ(N(k == 0 ? ID_MELEE : ID_BOW), N(loc.ai_item.id));
        EXPECT_TRUE(loc.ai_item_slot == ent(1, 0, 0));
        EXPECT_EQ(N(AX + 1), N(loc.adjacent_x));
        EXPECT_EQ(N(AY), N(loc.adjacent_y));
    }
}

// WC-6: [bow, crossbow, bolts (5)]: the bow's walk fails (the bolts do not fit it) and the
// crossbow is never tried: loop 3's bow, entry 0.
UTEST(ai, WC_6_first_missile)
{
    const int16_t ids[3] = {ID_BOW, ID_XBOW, ID_BOLTS};
    ASSERT_TRUE(wc_scene("wc6", ids, 3));
    ent(1, 0, 2)->quantity = 5;
    EXPECT_TRUE(rule_run(ai_weapon_choose));
    EXPECT_EQ(N(ID_BOW), N(loc.ai_item.id));
    EXPECT_TRUE(loc.ai_item_slot == ent(1, 0, 0));
}

// WC-7: [melee, bow, an id-0 entry, arrows (2)], count 4: the id-0 entry skipped by the loops, the
// walk reading record 0 and going on to the arrows: the bow, entry 1 (not loop 3's melee).
UTEST(ai, WC_7_id_0)
{
    const int16_t ids[4] = {ID_MELEE, ID_BOW, 0, ID_ARROWS};
    ASSERT_TRUE(wc_scene("wc7", ids, 4));
    ent(1, 0, 3)->quantity = 2;
    EXPECT_TRUE(rule_run(ai_weapon_choose));
    EXPECT_EQ(N(ID_BOW), N(loc.ai_item.id));
    EXPECT_TRUE(loc.ai_item_slot == ent(1, 0, 1));
}

// WC-8: the figure on side 0 and on side 1, crew_items' block [wand] and enemy_items' [melee]:
// each side's block.
UTEST(ai, WC_8_sides)
{
    for (int side = 0; side < 2; side++) {
        const int16_t ids[1] = {ID_MELEE};
        ASSERT_TRUE(wc_scene("wc8", ids, 1));
        ent(0, 0, 0)->id = ID_WAND;
        figs[0].side = (uint8_t)side;
        EXPECT_TRUE(rule_run(ai_weapon_choose));
        EXPECT_EQ(N(side == 0 ? ID_WAND : ID_MELEE), N(loc.ai_item.id));
        EXPECT_TRUE(loc.ai_item_slot == ent(side, 0, 0));
    }
}

// WC-9: [DR-1.0.1 #326] the loops' ends. (a) attack_count 1 without PSI, conditions[8] 33h (the
// bytes before attacks[0]): no PSI blast, the melee. (b) item_ids[15] alone (resistance, the word
// before them, 0): one counted, the melee. (c) figure 0 of record 1, the wand at the end of
// record 0's block (the entry before record 1's): record 1's [melee] alone, the melee. (d) [BOWLIKE
// (use 40h, no missile bit), bow, arrows (2)]: the bow, entry 1. (e) [melee, bow, junk (2)]: no
// ammunition fits the bow, the melee, entry 0.
UTEST(ai, WC_9_ends)
{
    static const int16_t melee[1] = {ID_MELEE};
    ASSERT_TRUE(wc_scene("wc9a", melee, 1));
    g_otc.active->attack_count = 1;
    g_otc.active->conditions[8].code = 0x33;
    EXPECT_TRUE(rule_run(ai_weapon_choose));
    EXPECT_EQ(N(ID_MELEE), N(loc.ai_item.id));

    ASSERT_TRUE(wc_scene("wc9b", melee, 1));
    ids_count(0);
    g_otc.active->item_ids[15] = 115;
    g_otc.active->resistance = 0;
    EXPECT_TRUE(rule_run(ai_weapon_choose));
    EXPECT_EQ(N(ID_MELEE), N(loc.ai_item.id));
    EXPECT_TRUE(loc.ai_item_slot == ent(1, 0, 0));

    ASSERT_TRUE(wc_scene("wc9c", melee, 0));
    block_set(1, 1, melee, 1);
    ent(1, 0, SLOTS - 1)->id = ID_WAND;
    figs[0].first = 1;
    ids_count(1);
    EXPECT_TRUE(rule_run(ai_weapon_choose));
    EXPECT_EQ(N(ID_MELEE), N(loc.ai_item.id));
    EXPECT_TRUE(loc.ai_item_slot == ent(1, 1, 0));

    int fails = 0;
    const int16_t d[3] = {ID_BOWLIKE, ID_BOW, ID_ARROWS};
    if (!wc_scene("wc9d", d, 3)) {
        exit(98);
    }
    ent(1, 0, 2)->quantity = 2;
    bool ok =
        rule_run(ai_weapon_choose) && loc.ai_item.id == ID_BOW && loc.ai_item_slot == ent(1, 0, 1);
    fails += ok ? 0 : 1;
    const int16_t e[3] = {ID_MELEE, ID_BOW, ID_JUNK};
    if (!wc_scene("wc9e", e, 3)) {
        exit(98);
    }
    ent(1, 0, 2)->quantity = 2;
    ok = rule_run(ai_weapon_choose) && loc.ai_item.id == ID_MELEE &&
         loc.ai_item_slot == ent(1, 0, 0);
    fails += ok ? 0 : 1;
    EXPECT_EQ(0, fails);
}

// ------------------------------------------------------------------ SP: ai_spell_choose

// The spell rows' scene: the active E0 of class cls, ai_item named "KEEP" (ship_hit 11h), action 7,
// tactic 3, the source set. Every SP row runs on loc (rule_run).
static bool sp_scene(const char *leaf, uint8_t cls)
{
    if (!scene(leaf)) {
        return false;
    }
    g_otc.active->class_bits = cls;
    snprintf(g_otc.ai_item.name, sizeof g_otc.ai_item.name, "KEEP");
    g_otc.ai_item.ship_hit = 0x11;
    g_otc.ai_action = 7;
    g_otc.ai_tactic = 3;
    g_otc.ai_item_source = ent(1, 0, 0);
    return true;
}

// The chosen spell in st (loc for the SP rows, g_otc for AC's): name, ship_hit, action, tactic 0
// and the source NULL.
static bool sp_is(const OtcState *st, const char *name, int ship_hit, int action)
{
    bool ok = strcmp(st->ai_item.name, name) == 0 && st->ai_item.ship_hit == ship_hit &&
              st->ai_action == action && st->ai_tactic == 0 && st->ai_item_source == NULL;
    if (!ok) {
        fprintf(stderr, "spell %s ship_hit %d action %d tactic %d; want %s %d %d\n",
                st->ai_item.name, st->ai_item.ship_hit, st->ai_action, st->ai_tactic, name,
                ship_hit, action);
    }
    return ok;
}

// SP-1: GD-1.0.1 PD-92 (RL-5), a cleric with no hurt figure of its side: mage_spellbook[0] (37)
// set; [37] clear and [36] set; only [0] set: ship_hit 37, 36, 0 after the read (not the record's
// 5Ah), the record's name, action 1, tactic 0, the source NULL.
UTEST(ai, SP_1_cleric_top)
{
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(sp_scene("sp1", 1));
        if (k == 0) {
            g_otc.active->mage_spellbook[0] = 1;
            g_otc.active->cleric_memorized[36] = 1;
        } else {
            g_otc.active->cleric_memorized[k == 1 ? 36 : 0] = 1;
        }
        EXPECT_TRUE(rule_run(ai_spell_choose));
        static const char *names[3] = {"CL37", "CL36", "CL0"};
        static const int idx[3] = {37, 36, 0};
        EXPECT_TRUE(sp_is(&loc, names[k], idx[k], 1));
    }
}

// SP-2: GD-1.0.1 PD-92, a cleric with a hurt ally (E1 at (24, 20), hp 10 of 60: mode 3 finds it):
// [2] set: CURE 2, action 3; [31] alone: 1Fh, action 3; neither, [20] set: action 1, 20; [2] and
// [31]: 2.
UTEST(ai, SP_2_cures)
{
    static const int sets[4][2] = {{2, -1}, {31, -1}, {20, -1}, {2, 31}};
    static const int want[4][2] = {{2, 3}, {31, 3}, {20, 1}, {2, 3}};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(sp_scene("sp2", 1));
        (void)fig_set(1, 1, 1, 1, 24, 20);
        rec_hp(1, 1, 10);
        for (int i = 0; i < 2; i++) {
            if (sets[k][i] >= 0) {
                g_otc.active->cleric_memorized[sets[k][i]] = 1;
            }
        }
        EXPECT_TRUE(rule_run(ai_spell_choose));
        char name[8];
        snprintf(name, sizeof name, "CL%d", want[k][0]);
        EXPECT_TRUE(sp_is(&loc, name, want[k][0], want[k][1]));
    }
}

// SP-3: a cleric hurt itself (E0's record hp 10), alone, with [2]: the found branch, CURE 2,
// action 3.
UTEST(ai, SP_3_self)
{
    ASSERT_TRUE(sp_scene("sp3", 1));
    rec_hp(1, 0, 10);
    g_otc.active->cleric_memorized[2] = 1;
    g_otc.active->cleric_memorized[20] = 1;
    EXPECT_TRUE(rule_run(ai_spell_choose));
    EXPECT_TRUE(sp_is(&loc, "CL2", 2, 3));
}

// SP-4: a cleric with nothing in 0-37 (mage_memorized full): ai_item, action and tactic unchanged
// (no read), the source as it was.
UTEST(ai, SP_4_none)
{
    ASSERT_TRUE(sp_scene("sp4", 1));
    memset(g_otc.active->mage_memorized, 1, sizeof g_otc.active->mage_memorized);
    EXPECT_TRUE(rule_run(ai_spell_choose));
    EXPECT_STREQ("KEEP", loc.ai_item.name);
    EXPECT_EQ(N(0x11), N(loc.ai_item.ship_hit));
    EXPECT_EQ(N(7), N(loc.ai_action));
    EXPECT_EQ(N(3), N(loc.ai_tactic));
    EXPECT_TRUE(loc.ai_item_source == ent(1, 0, 0));
}

// SP-5: GD-1.0.1 PD-92, a mage with no enemy adjacent: [68] (45h - 1, an attack spell): 68, action
// 1; [5] alone (6 is not in the table): 5, action 2; [64] (41h - 1) and [68]: 68, action 1 (the
// scan from the top); [69] (cleric_memorized[0]) and [5]: 69, action 2 (no attack spell, and the
// second scan meets 69 first: SP-6's short read, the name kept).
UTEST(ai, SP_5_mage)
{
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(sp_scene("sp5", 0x20));
        switch (k) {
        case 0:
            g_otc.active->mage_memorized[68] = 1;
            break;
        case 1:
            g_otc.active->mage_memorized[5] = 1;
            break;
        case 2:
            g_otc.active->mage_memorized[64] = 1;
            g_otc.active->mage_memorized[68] = 1;
            break;
        default:
            g_otc.active->cleric_memorized[0] = 1;
            g_otc.active->mage_memorized[5] = 1;
            break;
        }
        EXPECT_TRUE(rule_run(ai_spell_choose));
        static const char *names[4] = {"MU68", "MU5", "MU68", "KEEP"};
        static const int want[4][2] = {{68, 1}, {5, 2}, {68, 1}, {69, 2}};
        EXPECT_TRUE(sp_is(&loc, names[k], want[k][0], want[k][1]));
    }
}

// SP-6: GD-1.0.1 RL-5, a mage with only cleric_memorized[0]: spell_read(1, 69), a short read past
// MUSPELL.ITM's 69 records: the buffer's previous item kept ("KEEP", its range 9), ship_hit 69,
// action 2.
UTEST(ai, SP_6_short_read)
{
    ASSERT_TRUE(sp_scene("sp6", 0x20));
    g_otc.ai_item.range[0] = 9;
    g_otc.active->cleric_memorized[0] = 1;
    EXPECT_TRUE(rule_run(ai_spell_choose));
    EXPECT_TRUE(sp_is(&loc, "KEEP", 69, 2));
    EXPECT_EQ(N(9), N(loc.ai_item.range[0]));
}

// SP-7: a mage with [68] and our figure adjacent at (21, 20): nothing changed but adjacent_x/_y.
UTEST(ai, SP_7_adjacent)
{
    ASSERT_TRUE(sp_scene("sp7", 0x20));
    g_otc.active->mage_memorized[68] = 1;
    (void)fig_set(1, 0, 1, 1, AX + 1, AY);
    EXPECT_TRUE(rule_run(ai_spell_choose));
    EXPECT_STREQ("KEEP", loc.ai_item.name);
    EXPECT_EQ(N(7), N(loc.ai_action));
    EXPECT_EQ(N(3), N(loc.ai_tactic));
    EXPECT_TRUE(loc.ai_item_source == ent(1, 0, 0));
    EXPECT_EQ(N(AX + 1), N(loc.adjacent_x));
    EXPECT_EQ(N(AY), N(loc.adjacent_y));
}

// SP-8: [DR-1.0.1 #326] a mage with nothing memorized (spell_lock 0, level 3: the bytes before the
// slots), no figure adjacent: the walks reach -1, nothing changed.
UTEST(ai, SP_8_none)
{
    ASSERT_TRUE(sp_scene("sp8", 0x20));
    memset(g_otc.active->mage_memorized, 0, sizeof g_otc.active->mage_memorized);
    memset(g_otc.active->cleric_memorized, 0, sizeof g_otc.active->cleric_memorized);
    g_otc.active->spell_lock = 0;
    g_otc.active->level = 3;
    EXPECT_TRUE(rule_run(ai_spell_choose));
    EXPECT_STREQ("KEEP", loc.ai_item.name);
    EXPECT_EQ(N(7), N(loc.ai_action));
    EXPECT_EQ(N(3), N(loc.ai_tactic));
    EXPECT_TRUE(loc.ai_item_source == ent(1, 0, 0));
}

// ------------------------------------------------------------- DC: ai_action_choose_decide

static OtcState otc_before;

// The decision over {&g_otc, a, active_pos, it} with out preset to (99, 99, cast); DC-6: the
// view's four objects byte-equal before and after and the stream unchanged, through *same.
static AiActionChooseDecision decide(const CHARACTER *a, const ITEM *it, bool *same)
{
    CHARACTER a0 = *a;
    ITEM it0 = *it;
    FIGURE_POS p0 = *g_otc.active_pos;
    memcpy(&otc_before, &g_otc, sizeof g_otc);
    BorlandRand r;
    brand_srand(&r, 4321);
    uint32_t g0 = g_rand.seed;
    AiActionChooseView view = {&g_otc, a, g_otc.active_pos, it};
    AiActionChooseDecision d = {99, 99, true};
    ai_action_choose_decide(&view, &r, &d);
    *same = memcmp(&a0, a, sizeof a0) == 0 && memcmp(&it0, it, sizeof it0) == 0 &&
            memcmp(&p0, g_otc.active_pos, sizeof p0) == 0 &&
            memcmp(&otc_before, &g_otc, sizeof g_otc) == 0 && r.seed == 4321u && g_rand.seed == g0;
    return d;
}

// The test's items for the decision: k 0 a missile weapon (0Ah, use 1), 1 a melee one (0Ah, use
// 0), 2 type 0, 3 a usable item (type 3, traits 1), 4 type 3 with no trait.
static ITEM dc_item(int k)
{
    ITEM it;
    memset(&it, 0, sizeof it);
    static const uint8_t type[5] = {0x0A, 0x0A, 0, 3, 3};
    it.type = type[k];
    it.use = (uint8_t)(k == 0 ? 1 : 0);
    it.traits = (uint8_t)(k == 3 ? 1 : 0);
    return it;
}

static bool dc_is(AiActionChooseDecision d, int tactic, int action, bool cast)
{
    bool ok = d.tactic == tactic && d.action == action && d.cast == cast;
    if (!ok) {
        fprintf(stderr, "decision (%d, %d, %d), want (%d, %d, %d)\n", d.tactic, d.action, d.cast,
                tactic, action, cast);
    }
    return ok;
}

// DC-1: ai bit 1 (2) with a missile weapon, a melee one, type 0 and a usable item: (0, 6), (0, 5),
// (0, 5), (0, 5), no cast; ai 6 with the missile weapon: (0, 6) (bit 1 before bit 2). A mage with
// a spell ready changes nothing (bit 1 first). DC-6 on each.
UTEST(ai, DC_1_weapon_bit)
{
    ASSERT_TRUE(scene("dc1"));
    CHARACTER a = *g_otc.active;
    a.class_bits = 0x20;
    a.mage_memorized[0] = 1;
    static const int want[4] = {6, 5, 5, 5};
    bool same = false;
    for (int k = 0; k < 4; k++) {
        a.ai = 2;
        ITEM it = dc_item(k);
        EXPECT_TRUE(dc_is(decide(&a, &it, &same), 0, want[k], false));
        EXPECT_TRUE(same);
    }
    a.ai = 6;
    ITEM it = dc_item(0);
    EXPECT_TRUE(dc_is(decide(&a, &it, &same), 0, 6, false));
    EXPECT_TRUE(same);
}

// DC-2: ai 4: (3, 7), no cast, whatever the item and class.
UTEST(ai, DC_2_holds)
{
    ASSERT_TRUE(scene("dc2"));
    CHARACTER a = *g_otc.active;
    a.ai = 4;
    a.class_bits = 0x20;
    a.mage_memorized[0] = 1;
    bool same = false;
    for (int k = 0; k < 5; k++) {
        ITEM it = dc_item(k);
        EXPECT_TRUE(dc_is(decide(&a, &it, &same), 3, 7, false));
        EXPECT_TRUE(same);
    }
}

// DC-3: class 20h: no spell with a usable item (0, 0) and with a melee weapon (2, 8); one spell, no
// cloud, foe_bits 0: (0, 8, cast); a silence (2Fh) on the active's cell: (2, 8); the cloud on
// level 2: cast; on the next cell (21, 20): cast; foe_bits 800h: (2, 8); 400h: cast.
UTEST(ai, DC_3_mage)
{
    ASSERT_TRUE(scene("dc3"));
    CHARACTER a = *g_otc.active;
    a.ai = 0;
    a.class_bits = 0x20;
    bool same = false;
    ITEM wand = dc_item(3);
    ITEM melee = dc_item(1);
    EXPECT_TRUE(dc_is(decide(&a, &wand, &same), 0, 0, false));
    EXPECT_TRUE(same);
    EXPECT_TRUE(dc_is(decide(&a, &melee, &same), 2, 8, false));
    a.mage_memorized[8] = 1;
    EXPECT_TRUE(dc_is(decide(&a, &melee, &same), 0, 8, true));
    EXPECT_TRUE(same);
    static const int at[3][3] = {{AX, AY, 1}, {AX, AY, 2}, {AX + 1, AY, 1}};
    for (int k = 0; k < 3; k++) {
        g_otc.effect_count = 0;
        cloud(at[k][0], at[k][1], 0x2F, at[k][2]);
        EXPECT_TRUE(dc_is(decide(&a, &melee, &same), k == 0 ? 2 : 0, 8, k != 0));
        EXPECT_TRUE(same);
    }
    g_otc.effect_count = 0;
    a.foe_bits = 0x800;
    EXPECT_TRUE(dc_is(decide(&a, &melee, &same), 2, 8, false));
    a.foe_bits = 0x400;
    EXPECT_TRUE(dc_is(decide(&a, &melee, &same), 0, 8, true));
    EXPECT_TRUE(same);
}

// DC-4: class 1 with one spell: clear (0, 5, cast) with a missile weapon; a silence on the cell:
// the others' rule by item, (0, 6) no cast; foe_bits 800h with a usable item: (0, 0).
UTEST(ai, DC_4_cleric)
{
    ASSERT_TRUE(scene("dc4"));
    CHARACTER a = *g_otc.active;
    a.ai = 0;
    a.class_bits = 1;
    a.cleric_memorized[3] = 1;
    bool same = false;
    ITEM bow = dc_item(0);
    ITEM wand = dc_item(3);
    EXPECT_TRUE(dc_is(decide(&a, &bow, &same), 0, 5, true));
    cloud(AX, AY, 0x2F, 1);
    EXPECT_TRUE(dc_is(decide(&a, &bow, &same), 0, 6, false));
    EXPECT_TRUE(same);
    g_otc.effect_count = 0;
    a.foe_bits = 0x800;
    EXPECT_TRUE(dc_is(decide(&a, &wand, &same), 0, 0, false));
    EXPECT_TRUE(same);
}

// DC-5: the others (class 4): a missile weapon, a melee one, type 0, a usable item, type 3
// unusable: (0, 6), (0, 5), (0, 5), (0, 0), (0, 5), no cast (spells in both lists do not count).
UTEST(ai, DC_5_others)
{
    ASSERT_TRUE(scene("dc5"));
    CHARACTER a = *g_otc.active;
    a.ai = 0;
    a.class_bits = 4;
    a.cleric_memorized[0] = 1;
    a.mage_memorized[0] = 1;
    static const int want[5] = {6, 5, 5, 0, 5};
    bool same = false;
    for (int k = 0; k < 5; k++) {
        ITEM it = dc_item(k);
        EXPECT_TRUE(dc_is(decide(&a, &it, &same), 0, want[k], false));
        EXPECT_TRUE(same);
    }
}

// DC-7: the laziness: class 20h with no spell and the effects table NULL with a count of 1: no
// FATAL (the cloud is never asked), (2, 8). AIX-8 is the other side.
UTEST(ai, DC_7_lazy)
{
    ASSERT_TRUE(scene("dc7"));
    CHARACTER a = *g_otc.active;
    a.ai = 0;
    a.class_bits = 0x20;
    g_otc.effects = NULL;
    g_otc.effect_count = 1;
    bool same = false;
    ITEM melee = dc_item(1);
    EXPECT_TRUE(dc_is(decide(&a, &melee, &same), 2, 8, false));
    g_otc.effects = effects_block;
    g_otc.effect_count = 0;
}

// ------------------------------------------------------------------ AC: ai_action_choose

// AC-1: a mage with [0] (counted) and [68], a melee weapon counted, no enemy adjacent:
// ai_weapon_choose first (the slot its entry), then tactic 0, action 1, ship_hit 68 (the scan from
// the top) and the spell's name, the source NULL.
UTEST(ai, AC_1_mage_spell)
{
    const int16_t ids[1] = {ID_MELEE};
    ASSERT_TRUE(wc_scene("ac1", ids, 1));
    g_otc.active->ai = 0;
    g_otc.active->class_bits = 0x20;
    g_otc.active->mage_memorized[0] = 1;
    g_otc.active->mage_memorized[68] = 1;
    brand_srand(&g_rand, 4321);
    EXPECT_TRUE(run_live(ai_action_choose));
    EXPECT_EQ(N(4321), N(g_rand.seed));
    EXPECT_TRUE(g_otc.ai_item_slot == ent(1, 0, 0));
    EXPECT_TRUE(sp_is(&g_otc, "MU68", 68, 1));
}

// AC-2: the same mage with our figure adjacent at (21, 20): (0, 8), ai_item the weapon, its slot
// and source the entry (TA-1.0.1.10 AD-10; CP_320 C-6).
UTEST(ai, AC_2_mage_adjacent)
{
    const int16_t ids[1] = {ID_MELEE};
    ASSERT_TRUE(wc_scene("ac2", ids, 1));
    g_otc.active->ai = 0;
    g_otc.active->class_bits = 0x20;
    g_otc.active->mage_memorized[0] = 1;
    g_otc.active->mage_memorized[68] = 1;
    (void)fig_set(1, 0, 1, 1, AX + 1, AY);
    brand_srand(&g_rand, 4321);
    EXPECT_TRUE(run_live(ai_action_choose));
    EXPECT_EQ(N(4321), N(g_rand.seed));
    EXPECT_EQ(N(0), N(g_otc.ai_tactic));
    EXPECT_EQ(N(8), N(g_otc.ai_action));
    EXPECT_EQ(N(ID_MELEE), N(g_otc.ai_item.id));
    EXPECT_TRUE(g_otc.ai_item_slot == ent(1, 0, 0));
    EXPECT_TRUE(g_otc.ai_item_source == ent(1, 0, 0));
}

// AC-3: a cleric with [5]: (0, 1) with its spell ("CL5", ship_hit 5); a class-4 figure with a bow
// and arrows (2): (0, 6), the bow's entry.
UTEST(ai, AC_3_cleric_and_bow)
{
    const int16_t a[1] = {ID_MELEE};
    ASSERT_TRUE(wc_scene("ac3", a, 1));
    g_otc.active->ai = 0;
    g_otc.active->class_bits = 1;
    g_otc.active->cleric_memorized[5] = 1;
    brand_srand(&g_rand, 4321);
    EXPECT_TRUE(run_live(ai_action_choose));
    EXPECT_EQ(N(4321), N(g_rand.seed));
    EXPECT_TRUE(sp_is(&g_otc, "CL5", 5, 1));
    const int16_t b[2] = {ID_BOW, ID_ARROWS};
    ASSERT_TRUE(wc_scene("ac3", b, 2));
    ent(1, 0, 1)->quantity = 2;
    g_otc.active->ai = 0;
    brand_srand(&g_rand, 4321);
    EXPECT_TRUE(run_live(ai_action_choose));
    EXPECT_EQ(N(4321), N(g_rand.seed));
    EXPECT_EQ(N(0), N(g_otc.ai_tactic));
    EXPECT_EQ(N(6), N(g_otc.ai_action));
    EXPECT_TRUE(g_otc.ai_item_slot == ent(1, 0, 0));
}

// ------------------------------------------------------------------ AR, GR: ai_action_run

// The action rows' scene: the active E0 with a melee weapon counted (entry 0 of its block) in
// ai_item, the slot and source NULL; our figure 1 (BOARD.CRW record 1) at (x, y) unless x is
// negative; adjacent_x/_y (gx, gy); tactic 0 and action; facing 0.
static bool ar_scene(const char *leaf, int x, int y, int gx, int gy, uint8_t action)
{
    const int16_t ids[1] = {ID_MELEE};
    if (!wc_scene(leaf, ids, 1)) {
        return false;
    }
    item_take(ID_MELEE);
    g_otc.ai_item_slot = NULL;
    g_otc.ai_item_source = NULL;
    if (x >= 0) {
        (void)fig_set(1, 0, 1, 1, x, y);
    }
    g_otc.adjacent_x = (int16_t)gx;
    g_otc.adjacent_y = (int16_t)gy;
    g_otc.ai_tactic = 0;
    g_otc.ai_action = action;
    g_otc.active_pos->facing = 0;
    return true;
}

// AR-1: tactic 3 with our figure at (23, 20), not adjacent: nothing (no draw, no record changed,
// no line, the blocks freed); with it at (21, 20): the attack (draws, a line).
UTEST(ai, AR_1_hold)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(ar_scene("ar1", k == 0 ? 23 : 21, AY, 23, AY, 5));
        g_otc.ai_tactic = 3;
        recs_snap(&snap_a);
        brand_srand(&g_rand, 4321);
        size_t live = mem_test_live();
        ai_action_run();
        recs_snap(&snap_b);
        EXPECT_EQ(N(live), N(mem_test_live()));
        if (k == 0) {
            EXPECT_EQ(N(4321), N(g_rand.seed));
            EXPECT_EQ(0, memcmp(&snap_a, &snap_b, sizeof snap_a));
            EXPECT_TRUE(box_empty());
        } else {
            EXPECT_NE(N(4321), N(g_rand.seed));
            EXPECT_FALSE(box_empty());
            EXPECT_EQ(N(3), N(g_otc.active_pos->facing));
        }
    }
}

// AR-2: the range, ai_item range[0] 2: the goal 2 away on each axis and each sign: acts (the face
// toward it: E 3, S 1, W 2, N 0 from a facing of (want + 1) % 4; draws); 3 away: nothing (no face,
// no draw, no line).
UTEST(ai, AR_2_range)
{
    static const int rows[4][3] = {{1, 0, 3}, {0, 1, 1}, {-1, 0, 2}, {0, -1, 0}};
    for (int k = 0; k < 4; k++) {
        for (int far = 0; far < 2; far++) {
            int gx = AX + rows[k][0] * (2 + far);
            int gy = AY + rows[k][1] * (2 + far);
            ASSERT_TRUE(ar_scene("ar2", gx, gy, gx, gy, 5));
            g_otc.ai_item.range[0] = 2;
            uint8_t before = (uint8_t)((rows[k][2] + 1) % 4);
            g_otc.active_pos->facing = before;
            brand_srand(&g_rand, 4321);
            EXPECT_TRUE(run_live(ai_action_run));
            if (far == 0) {
                EXPECT_EQ(N(rows[k][2]), N(g_otc.active_pos->facing));
                EXPECT_NE(N(4321), N(g_rand.seed));
            } else {
                EXPECT_EQ(N(before), N(g_otc.active_pos->facing));
                EXPECT_EQ(N(4321), N(g_rand.seed));
                EXPECT_TRUE(box_empty());
            }
        }
    }
}

// AR-3: no figure at the goal (21, 20): no face, no line, no draw, and no write-back to the slot
// (the source the slot, the entry's charges 9 against ai_item's 0).
UTEST(ai, AR_3_no_target)
{
    ASSERT_TRUE(ar_scene("ar3", -1, 0, AX + 1, AY, 5));
    ent(1, 0, 0)->charges = 9;
    g_otc.ai_item_slot = ent(1, 0, 0);
    g_otc.ai_item_source = ent(1, 0, 0);
    brand_srand(&g_rand, 4321);
    EXPECT_TRUE(run_live(ai_action_run));
    EXPECT_EQ(N(0), N(g_otc.active_pos->facing));
    EXPECT_TRUE(box_empty());
    EXPECT_EQ(N(4321), N(g_rand.seed));
    EXPECT_EQ(N(9), N(ent(1, 0, 0)->charges));
}

// AR-4: action 5 by a 3-member figure (E0-E2, each a natural attack, flags_a 2) whose member 1 has
// hp 0, against our figure at (21, 20) whose only member is down (hp 0): members 0 and 2 attack,
// each a chance draw and three picks (DT-31's 4), member 1 skipped: 8 draws in all (12 with the
// third member's blow but no skip, 4 without the third); the report shown.
UTEST(ai, AR_4_members)
{
    ASSERT_TRUE(ar_scene("ar4", AX + 1, AY, AX + 1, AY, 5));
    figs[0].members = 3;
    figs[0].alive = 3;
    figs[0].able = 3;
    for (int m = 0; m < 3; m++) {
        rec_claw(1, m, (DICE){4, 1, 0});
    }
    rec_hp(1, 1, 0);
    rec_hp(0, 1, 0);
    brand_srand(&g_rand, 77);
    size_t live = mem_test_live();
    ai_action_run();
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(8), N(draws_since(77)));
    EXPECT_FALSE(box_empty());
}

// AR-5: action 5 against a figure whose members is 0 (alive 1, so that it is found): no member
// acts (no draw, no record changed), the face toward it.
UTEST(ai, AR_5_no_members)
{
    ASSERT_TRUE(ar_scene("ar5", AX + 1, AY, AX + 1, AY, 5));
    figs[1].members = 0;
    recs_snap(&snap_a);
    brand_srand(&g_rand, 4321);
    EXPECT_TRUE(run_live(ai_action_run));
    recs_snap(&snap_b);
    EXPECT_EQ(N(4321), N(g_rand.seed));
    EXPECT_EQ(0, memcmp(&snap_a, &snap_b, sizeof snap_a));
    EXPECT_EQ(N(3), N(g_otc.active_pos->facing));
}

// AR-6's figure: the active figure 0 of side (record 0 of its file, a natural attack of 1d1 + 20,
// hp), against figure 1 of the other side (record 1, FIRE SHIELD 19h for 5 rounds) at (21, 20);
// action 5, seed. Returns the attacker's record hp after ai_action_run; ar6_live false once a call
// left a live block behind (run_live).
static bool ar6_live = true;

static int16_t ar6_run(int side, int16_t hp, uint16_t seed)
{
    if (!ar_scene("ar6", -1, 0, AX + 1, AY, 5)) {
        exit(98);
    }
    figs[0].side = (uint8_t)side;
    rec_claw(side, 0, (DICE){1, 1, 20});
    rec_hp(side, 0, hp);
    (void)combat_active_read(&g_otc, &figs[0]);
    ids_count(0);
    natural_attack_item(&g_otc.ai_item, g_otc.active, 0);
    (void)fig_set(1, (uint8_t)(1 - side), 1, 1, AX + 1, AY);
    CHARACTER t = rec_get(1 - side, 1);
    t.conditions[0].code = 0x19;
    t.conditions[0].duration = 5;
    if (!rec_put(1 - side, 1, &t)) {
        exit(98);
    }
    brand_srand(&g_rand, seed);
    if (!run_live(ai_action_run)) {
        ar6_live = false;
    }
    return rec_get(side, 0).hp;
}

// AR-6: a member hit back by a FIRE SHIELD, side 1 and side 0. The bounced damage d is measured
// first with hp 1000 on a seed whose attack hits (the first of 1 to 200; attack_resolve's damage,
// CP_320 R-5); then hp d, d - 9 and d - 10 (left at 0, -9 and -10): counted off, the side's level
// sum 10 - 1, alive and able 1 - 1, unconscious + 1 at 0 and -9, not at -10; the record written
// with that hp. The other side's sum and the target figure's counts unchanged.
UTEST(ai, AR_6_fire_shield)
{
    ar6_live = true;
    for (int side = 1; side >= 0; side--) {
        uint16_t seed = 0;
        int16_t d = 0;
        for (uint16_t s = 1; s <= 200 && d == 0; s++) {
            int16_t left = ar6_run(side, 1000, s);
            if (left < 1000) {
                seed = s;
                d = (int16_t)(1000 - left);
            }
        }
        ASSERT_TRUE(d >= 11);
        // [DR-1.0.1 #326] Left at 1: not counted off.
        EXPECT_EQ(N(1), N(ar6_run(side, (int16_t)(d + 1), seed)));
        EXPECT_EQ(N(10), N(g_otc.crew_levels));
        EXPECT_EQ(N(10), N(g_otc.enemy_levels));
        EXPECT_EQ(N(1), N(figs[0].alive));
        EXPECT_EQ(N(1), N(figs[0].able));
        EXPECT_EQ(N(0), N(figs[0].unconscious));
        for (int k = 0; k < 3; k++) {
            int16_t after = (int16_t)(k == 0 ? 0 : k == 1 ? -9 : -10);
            int16_t left = ar6_run(side, (int16_t)(d + after), seed);
            EXPECT_EQ(N(after), N(left));
            EXPECT_EQ(N(9), N(side == 0 ? g_otc.crew_levels : g_otc.enemy_levels));
            EXPECT_EQ(N(10), N(side == 0 ? g_otc.enemy_levels : g_otc.crew_levels));
            EXPECT_EQ(N(0), N(figs[0].alive));
            EXPECT_EQ(N(0), N(figs[0].able));
            EXPECT_EQ(N(k < 2 ? 1 : 0), N(figs[0].unconscious));
            EXPECT_EQ(N(1), N(figs[1].alive));
        }
    }
    EXPECT_TRUE(ar6_live);
}

// AR-7 and IW-2: action 0, the wand (PRAYER, 58h; charges 9 in ITEMS.ITM) used by the enemy's E0 on
// our figure at (21, 21), with the sound off and on: item_effects_apply on the target's member 0
// with side 1 (GD-1.0.1 §13, kept; CP_317 UA-2): 29h (the user's side) on E0's record, 24h on M1's
// (SC-5's rule with side 1). GD-1.0.1 PD-18 (IW-2): the slot (charges 2) written back with the
// charges the use left: the file's 9 less item_effects_apply's 1 (bit 0), 3 (either bit) and 1
// (bit 0) for a slot of flags 1, 4. [DR-1.0.1 #376] AI-1 (CP_376 §4, D-7): with the sound on, the
// item's sound 26, then item_effects_apply's PRAYER 23; off, none; the rest asserted alike.
UTEST(ai, AR_7_IW_2_item)
{
    for (int sound = 0; sound < 2; sound++) {
        const int16_t ids[1] = {ID_WAND};
        ASSERT_TRUE(wc_scene("ar7", ids, 1));
        ent(1, 0, 0)->charges = 2;
        ai_weapon_choose(&g_otc);
        ASSERT_EQ(N(ID_WAND), N(g_otc.ai_item.id));
        (void)fig_set(1, 0, 1, 1, AX + 1, AY + 1);
        g_otc.adjacent_x = AX + 1;
        g_otc.adjacent_y = AY + 1;
        g_otc.ai_tactic = 0;
        g_otc.ai_action = 0;
        g_prefs.sound = (uint8_t)sound;
        g_rec_n = 0; // [DR-1.0.1 #376]
        EXPECT_TRUE(run_live(ai_action_run));
        EXPECT_STREQ(sound != 0 ? "sound 26 sound 23" : "", rec_text()); // [DR-1.0.1 #376] AI-1
        CHARACTER e0 = rec_get(1, 0);
        CHARACTER m1 = rec_get(0, 1);
        EXPECT_EQ(N(1), N(dur_of(&e0, 0x29)));
        EXPECT_EQ(N(-1), N(dur_of(&e0, 0x24)));
        EXPECT_EQ(N(1), N(dur_of(&m1, 0x24)));
        EXPECT_EQ(N(-1), N(dur_of(&m1, 0x29)));
        EXPECT_EQ(N(4), N(ent(1, 0, 0)->charges));
        EXPECT_EQ(N(ID_WAND), N(ent(1, 0, 0)->id));
    }
}

// AR-8: actions 4, 7 and 8 with our figure at (21, 20): the face (E) and the report only; no member
// acts (no draw, no record changed). [DR-1.0.1 #376] AI-2: the sound on, no sound.
UTEST(ai, AR_8_no_act)
{
    static const uint8_t actions[3] = {4, 7, 8};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(ar_scene("ar8", AX + 1, AY, AX + 1, AY, actions[k]));
        recs_snap(&snap_a);
        brand_srand(&g_rand, 4321);
        g_prefs.sound = 1; // [DR-1.0.1 #376] AI-2
        g_rec_n = 0;
        EXPECT_TRUE(run_live(ai_action_run));
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] AI-2
        recs_snap(&snap_b);
        EXPECT_EQ(N(4321), N(g_rand.seed));
        EXPECT_EQ(0, memcmp(&snap_a, &snap_b, sizeof snap_a));
        EXPECT_EQ(N(3), N(g_otc.active_pos->facing));
    }
}

// GR-1: GD-1.0.1 PD-92 through ai_action_run: a 3-member mage figure (E0-E2, class 20h,
// mage_memorized[6] 2, 0 and 1, [0] 5 each), ai_spell_choose choosing 6 (an attack spell, MU6,
// range 6) against our figure at (23, 20): each member's [6] - 1 (2 to 1, 0 to 255, 1 to 0), [0]
// unchanged in each.
UTEST(ai, GR_1_slots)
{
    ASSERT_TRUE(ar_scene("gr1", 23, AY, 0, 0, 5));
    figs[0].members = 3;
    figs[0].alive = 3;
    figs[0].able = 3;
    static const uint8_t count[3] = {2, 0, 1};
    for (int m = 0; m < 3; m++) {
        CHARACTER c = rec_get(1, m);
        c.class_bits = 0x20;
        c.mage_memorized[6] = count[m];
        c.mage_memorized[0] = 5;
        ASSERT_TRUE(rec_put(1, m, &c));
    }
    (void)combat_active_read(&g_otc, &figs[0]);
    ai_spell_choose(&g_otc);
    ASSERT_EQ(N(1), N(g_otc.ai_action));
    ASSERT_EQ(N(6), N(g_otc.ai_item.ship_hit));
    g_otc.adjacent_x = 23;
    g_otc.adjacent_y = AY;
    EXPECT_TRUE(run_live(ai_action_run));
    static const uint8_t want[3] = {1, 255, 0};
    for (int m = 0; m < 3; m++) {
        CHARACTER c = rec_get(1, m);
        EXPECT_EQ(N(want[m]), N(c.mage_memorized[6]));
        EXPECT_EQ(N(5), N(c.mage_memorized[0]));
    }
}

// ------------------------------------------------------------------ IW: GD-1.0.1 PD-18

// IW-1: GD-1.0.1 PD-18 (AC-30), after a weapon: action 5 with the melee (its entry flags 40h,
// quantity 7, charges 9, effect 33h) against our figure at (21, 20); action 6 with the bow (the
// same entry values) and arrows (5) against it at (23, 20): the slot's flags, quantity, charges and
// effects ai_item's, the file's record (all 0); the block's other entry unchanged.
UTEST(ai, IW_1_weapon)
{
    for (int k = 0; k < 2; k++) {
        const int16_t melee[2] = {ID_MELEE, ID_JUNK};
        const int16_t bow[2] = {ID_BOW, ID_ARROWS};
        ASSERT_TRUE(wc_scene("iw1", k == 0 ? melee : bow, 2));
        COMBAT_ITEM *e = ent(1, 0, 0);
        e->flags = 0x40;
        e->quantity = 7;
        e->charges = 9;
        e->effects[1].effect = 0x33;
        ent(1, 0, 1)->quantity = 5;
        COMBAT_ITEM other = *ent(1, 0, 1);
        ai_weapon_choose(&g_otc);
        ASSERT_TRUE(g_otc.ai_item_source == e);
        int x = k == 0 ? AX + 1 : AX + 3;
        (void)fig_set(1, 0, 1, 1, x, AY);
        g_otc.adjacent_x = (int16_t)x;
        g_otc.adjacent_y = AY;
        g_otc.ai_tactic = 0;
        g_otc.ai_action = (uint8_t)(k == 0 ? 5 : 6);
        EXPECT_TRUE(run_live(ai_action_run));
        EXPECT_EQ(N(g_otc.ai_item.flags), N(e->flags));
        EXPECT_EQ(N(0), N(e->flags));
        EXPECT_EQ(N(0), N(e->quantity));
        EXPECT_EQ(N(0), N(e->charges));
        EXPECT_EQ(0, memcmp(e->effects, g_otc.ai_item.effects, sizeof e->effects));
        EXPECT_EQ(N(0), N(e->effects[1].effect));
        EXPECT_EQ(0, memcmp(&other, ent(1, 0, 1), sizeof other));
    }
}

// The write-back rows' case: the melee entry as the slot and source unless the row says otherwise,
// action, ai_item the melee weapon (the file's record: flags, quantity, charges and effects 0), our
// figure at (21, 20). Each entry a row can name as the slot (record 0's entries 0 and 1, record 5's
// entry 0) holds the melee's id with flags 40h, quantity 7, charges 9 and effect byte 33h, values a
// GD-1.0.1 PD-18 write would replace, so that only the row's test keeps them (a slot equal to
// ai_item already is a broken fixture, 98); every block byte compared after ai_action_run, and no
// block left live (run_live).
static COMBAT_ITEM blk_before[2][LISTS][SLOTS];

static void iw_entry(COMBAT_ITEM *e)
{
    e->id = ID_MELEE;
    e->flags = 0x40;
    e->quantity = 7;
    e->charges = 9;
    e->effects[1].effect = 0x33;
}

static bool iw_unchanged(const char *leaf, uint8_t action, COMBAT_ITEM *slot, COMBAT_ITEM *source,
                         bool psi)
{
    if (!ar_scene(leaf, AX + 1, AY, AX + 1, AY, action)) {
        exit(98);
    }
    iw_entry(ent(1, 0, 0));
    iw_entry(ent(1, 0, 1));
    iw_entry(ent(1, 5, 0));
    if (psi) {
        g_otc.active->attacks[0].flags_b = 1;
        g_otc.ai_item_slot = slot;
        ai_weapon_choose(&g_otc);
        if (g_otc.ai_item_slot != slot || g_otc.ai_item_source != NULL) {
            exit(98);
        }
    } else {
        g_otc.ai_item_slot = slot;
        g_otc.ai_item_source = source;
    }
    if (action >= 1 && action <= 3) {
        g_otc.ai_item.ship_hit = 6;
        g_otc.ai_item.range[0] = 6;
    }
    if (slot != NULL &&
        (slot->flags == g_otc.ai_item.flags || slot->quantity == g_otc.ai_item.quantity ||
         slot->charges == g_otc.ai_item.charges ||
         slot->effects[1].effect == g_otc.ai_item.effects[1].effect)) {
        exit(98);
    }
    memcpy(blk_before, blk, sizeof blk);
    bool live = run_live(ai_action_run);
    return memcmp(blk_before, blk, sizeof blk) == 0 && live;
}

// IW-3: after a natural attack (no items: the slot and source NULL): no byte of any block changed,
// no fault. IW-9: action 5 with the slot and the source NULL, the melee in ai_item: the same.
UTEST(ai, IW_3_9_null)
{
    EXPECT_TRUE(iw_unchanged("iw3", 5, NULL, NULL, false));
    ASSERT_TRUE(ar_scene("iw3", AX + 1, AY, AX + 1, AY, 5));
    ids_count(0);
    ai_weapon_choose(&g_otc);
    EXPECT_TRUE(g_otc.ai_item_slot == NULL);
    memcpy(blk_before, blk, sizeof blk);
    EXPECT_TRUE(run_live(ai_action_run));
    EXPECT_EQ(0, memcmp(blk_before, blk, sizeof blk));
}

// IW-4: after a PSI BLAST with the slot left at another figure's entry (record 5's): that entry
// unchanged.
UTEST(ai, IW_4_psi)
{
    EXPECT_TRUE(iw_unchanged("iw4", 5, ent(1, 5, 0), NULL, true));
    EXPECT_STREQ("PSI BLAST", g_otc.ai_item.name);
}

// IW-5 to IW-7: actions 1, 2 and 3 (a spell, ship_hit 6), 4 (the confused branch) and 8 (AC-2's
// mage) with the source the slot: the entry unchanged.
UTEST(ai, IW_5_7_actions)
{
    static const uint8_t actions[5] = {1, 2, 3, 4, 8};
    for (int k = 0; k < 5; k++) {
        EXPECT_TRUE(iw_unchanged("iw5", actions[k], ent(1, 0, 0), ent(1, 0, 0), false));
    }
}

// IW-8: action 5 with the slot (entry 1) not the source (entry 0): both unchanged (the source
// test), the slot's flags 40h, quantity 7, charges 9 and effect byte 33h kept where the write
// would put the melee's 0s. Its other side, the slot the source, is IW-1.
UTEST(ai, IW_8_moved)
{
    EXPECT_TRUE(iw_unchanged("iw8", 5, ent(1, 0, 1), ent(1, 0, 0), false));
    const COMBAT_ITEM *e = ent(1, 0, 1);
    EXPECT_EQ(N(ID_MELEE), N(e->id));
    EXPECT_EQ(N(0x40), N(e->flags));
    EXPECT_EQ(N(7), N(e->quantity));
    EXPECT_EQ(N(9), N(e->charges));
    EXPECT_EQ(N(0x33), N(e->effects[1].effect));
}

// IW-10: ai_turn's state 0 on a 39h cloud after a turn that left a source: the source NULL.
UTEST(ai, IW_10_state_0)
{
    ASSERT_TRUE(ar_scene("iw10", -1, 0, 0, 0, 5));
    cloud(AX, AY, 0x39, 1);
    g_otc.ai_item_slot = ent(1, 0, 0);
    g_otc.ai_item_source = ent(1, 0, 0);
    g_otc.ai_state = 0;
    EXPECT_TRUE(run_live(ai_turn));
    EXPECT_TRUE(g_otc.ai_item_source == NULL);
    EXPECT_EQ(N(1), N(g_otc.ai_state));
}

// ------------------------------------------------------------------ AT: ai_turn

// AT-1: the order figure's able 0 with ai_state 3: phase 5, the state untouched; able 1 with state
// 1: the state runs (2), the phase 2.
UTEST(ai, AT_1_able)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("at1"));
        figs[0].able = (uint8_t)k;
        g_otc.ai_state = (uint8_t)(k == 0 ? 3 : 1);
        ai_turn();
        EXPECT_EQ(N(k == 0 ? 5 : 2), N(g_otc.phase));
        EXPECT_EQ(N(k == 0 ? 3 : 2), N(g_otc.ai_state));
    }
}

// AT-2: state 0 (ai_start_x/_y preset 0): (a) a 39h cloud on the cell: "THE E0 IS INCAPACITATED."
// (0Fh), tactic 1, state 1, next 6, ai_start the cell, no draw; (b) 39h and 3Ah together: the
// same, no gas damage (E0's record hp 60); (c) undead (200h) on the 39h cloud: no such line,
// combat_cell_effects runs (its save draw); (d) the 39h cloud on level 2: no line, the choice
// (tactic not 1); (e) a 3Ah cloud only: no line, combat_cell_effects' gas (E0 slain, -10, draws).
UTEST(ai, AT_2_state_0)
{
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(scene("at2"));
        if (k != 4) {
            cloud(AX, AY, 0x39, k == 3 ? 2 : 1);
        }
        if (k == 1 || k == 4) {
            cloud(AX, AY, 0x3A, 1);
        }
        if (k == 2) {
            g_otc.active->creature_bits = 0x200;
        }
        g_otc.ai_start_x = 0;
        g_otc.ai_start_y = 0;
        g_otc.ai_state = 0;
        g_otc.ai_tactic = 0;
        brand_srand(&g_rand, 4321);
        EXPECT_TRUE(run_live(ai_turn));
        bool line = line_any("THE E0 IS INCAPACITATED.", 0x0F);
        EXPECT_EQ(N(AX), N(g_otc.ai_start_x));
        EXPECT_EQ(N(AY), N(g_otc.ai_start_y));
        if (k < 2) {
            EXPECT_TRUE(line);
            EXPECT_EQ(N(1), N(g_otc.ai_tactic));
            EXPECT_EQ(N(1), N(g_otc.ai_state));
            EXPECT_EQ(N(6), N(g_otc.ai_next_state));
            EXPECT_EQ(N(4321), N(g_rand.seed));
            EXPECT_EQ(N(60), N(rec_get(1, 0).hp));
        } else {
            EXPECT_FALSE(line);
        }
        if (k == 2 || k == 4) {
            EXPECT_NE(N(4321), N(g_rand.seed));
        }
        if (k == 3) {
            EXPECT_NE(N(1), N(g_otc.ai_tactic));
        }
        if (k == 4) {
            EXPECT_EQ(N(-10), N(rec_get(1, 0).hp));
        }
    }
}

// The turn rows' scene: our figure 1 at (24, 20), the active E0 with a melee weapon counted.
static bool at_scene(const char *leaf)
{
    const int16_t ids[1] = {ID_MELEE};
    if (!wc_scene(leaf, ids, 1)) {
        return false;
    }
    (void)fig_set(1, 0, 1, 1, 24, AY);
    return true;
}

// AT-3: state 0, no condition: state 3, ai_action_choose's tactic 0 and action 5 (the melee's entry
// the slot), ai_move_plan(0)'s goal (24, 20) and path toward it (mode 1, range 1: three steps E).
UTEST(ai, AT_3_choice)
{
    ASSERT_TRUE(at_scene("at3"));
    g_otc.ai_state = 0;
    EXPECT_TRUE(run_live(ai_turn));
    EXPECT_EQ(N(3), N(g_otc.ai_state));
    EXPECT_EQ(N(0), N(g_otc.ai_tactic));
    EXPECT_EQ(N(5), N(g_otc.ai_action));
    EXPECT_TRUE(g_otc.ai_item_slot == ent(1, 0, 0));
    EXPECT_EQ(N(24), N(g_otc.adjacent_x));
    EXPECT_EQ(N(AY), N(g_otc.adjacent_y));
    EXPECT_EQ(N(3), N(g_otc.ai_path_len));
    EXPECT_EQ(N(0), N(g_otc.ai_path_step));
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(N(3), N(g_otc.ai_path[i]));
    }
}

// AT-4: confused (0Dh): draws 89 then 59: "E0 FLEES." (0Fh), action 8, tactic 2, state 3; 89 then
// 60 (and ai_move_plan's draw 50 or more, mode 0): action 4, tactic 0, state 3, the goal our figure
// and the slot chosen (ai_weapon_choose after the plan); 90: "E0 IS INCAPACITATED." (0Fh, the
// string + 4), tactic 1, state 1, next 6.
UTEST(ai, AT_4_confused)
{
    static const Q q[3][3] = {{{100, 89, 89}, {100, 59, 59}, {1, 0, 0}},
                              {{100, 89, 89}, {100, 60, 60}, {100, 50, 99}},
                              {{100, 90, 90}, {1, 0, 0}, {1, 0, 0}}};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(at_scene("at4"));
        char_condition_add(g_otc.active, 0x0D, 3);
        g_otc.ai_state = 0;
        g_otc.ai_item_slot = NULL;
        brand_srand(&g_rand, seed_q(q[k], 3));
        EXPECT_TRUE(run_live(ai_turn));
        if (k == 0) {
            EXPECT_TRUE(line_any("E0 FLEES.", 0x0F));
            EXPECT_EQ(N(8), N(g_otc.ai_action));
            EXPECT_EQ(N(2), N(g_otc.ai_tactic));
            EXPECT_EQ(N(3), N(g_otc.ai_state));
        } else if (k == 1) {
            EXPECT_TRUE(box_empty());
            EXPECT_EQ(N(4), N(g_otc.ai_action));
            EXPECT_EQ(N(0), N(g_otc.ai_tactic));
            EXPECT_EQ(N(3), N(g_otc.ai_state));
            EXPECT_EQ(N(24), N(g_otc.adjacent_x));
            EXPECT_TRUE(g_otc.ai_item_slot == ent(1, 0, 0));
        } else {
            EXPECT_TRUE(line_any("E0 IS INCAPACITATED.", 0x0F));
            EXPECT_EQ(N(1), N(g_otc.ai_tactic));
            EXPECT_EQ(N(1), N(g_otc.ai_state));
            EXPECT_EQ(N(6), N(g_otc.ai_next_state));
        }
    }
}

// AT-5: afraid (8): "E0 FLEES.", action 8, tactic 2, state 3, the goal our figure (mode 0, away);
// asleep (0Ah) and 22h: "E0 IS INCAPACITATED.", tactic 1, state 1, next 6.
UTEST(ai, AT_5_conditions)
{
    static const uint8_t codes[3] = {8, 0x0A, 0x22};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(at_scene("at5"));
        char_condition_add(g_otc.active, codes[k], 3);
        g_otc.ai_state = 0;
        brand_srand(&g_rand, 4321);
        EXPECT_TRUE(run_live(ai_turn));
        if (k == 0) {
            EXPECT_TRUE(line_any("E0 FLEES.", 0x0F));
            EXPECT_EQ(N(8), N(g_otc.ai_action));
            EXPECT_EQ(N(2), N(g_otc.ai_tactic));
            EXPECT_EQ(N(3), N(g_otc.ai_state));
            EXPECT_EQ(N(24), N(g_otc.adjacent_x));
        } else {
            EXPECT_TRUE(line_any("E0 IS INCAPACITATED.", 0x0F));
            EXPECT_EQ(N(1), N(g_otc.ai_tactic));
            EXPECT_EQ(N(1), N(g_otc.ai_state));
            EXPECT_EQ(N(6), N(g_otc.ai_next_state));
            EXPECT_EQ(N(4321), N(g_rand.seed));
        }
    }
}

// ai_turn's state 1 at the counter t with combat_delay delay and next state next.
static void pause_at(uint16_t t, int16_t delay, uint8_t next)
{
    g_timer_ticks = t;
    g_prefs.combat_delay = delay;
    g_otc.ai_state = 1;
    g_otc.ai_next_state = next;
    ai_turn();
}

// ai_turn's state 2 at the counter t: the state after it.
static int wait_at(uint16_t t)
{
    g_timer_ticks = t;
    ai_turn();
    return g_otc.ai_state;
}

// AT-6: state 1 at 1000 with combat_delay 0, 131, 132, 140, 170: ai_pause_until 1007, 1001, 1000,
// 1000, 999 ((150 - 170) / 19 = -1, truncated toward 0); ai_pause_start 1000; state 2.
UTEST(ai, AT_6_pause)
{
    static const int16_t delay[5] = {0, 131, 132, 140, 170};
    static const uint16_t until[5] = {1007, 1001, 1000, 1000, 999};
    ASSERT_TRUE(scene("at6"));
    for (int k = 0; k < 5; k++) {
        pause_at(1000, delay[k], 5);
        EXPECT_EQ(N(until[k]), N(g_otc.ai_pause_until));
        EXPECT_EQ(N(1000), N(g_otc.ai_pause_start));
        EXPECT_EQ(N(2), N(g_otc.ai_state));
    }
}

// AT-7: the unwrapped case: state 1 at 1000 (k 7), next 5, then state 2 at 1007: stays 2; at 1008:
// 5 (the counter above the end).
UTEST(ai, AT_7_wait)
{
    ASSERT_TRUE(scene("at7"));
    pause_at(1000, 0, 5);
    EXPECT_EQ(N(2), N(wait_at(1007)));
    EXPECT_EQ(N(5), N(wait_at(1008)));
}

// AT-8: GD-1.0.1 RL-6, the wrapped ends (k 7 each), the original's test kept: state 1 at 65530
// (end 1), then state 2 at 65531: the next state at its first test; at 65535 (end 6): stays 2 at 0
// and 6, the next state at 7; at 65529 (end 0): the next state at 65530.
UTEST(ai, AT_8_wrapped)
{
    ASSERT_TRUE(scene("at8"));
    pause_at(65530, 0, 5);
    EXPECT_EQ(N(1), N(g_otc.ai_pause_until));
    EXPECT_EQ(N(5), N(wait_at(65531)));
    pause_at(65535, 0, 5);
    EXPECT_EQ(N(6), N(g_otc.ai_pause_until));
    EXPECT_EQ(N(2), N(wait_at(0)));
    EXPECT_EQ(N(2), N(wait_at(6)));
    EXPECT_EQ(N(5), N(wait_at(7)));
    pause_at(65529, 0, 5);
    EXPECT_EQ(N(0), N(g_otc.ai_pause_until));
    EXPECT_EQ(N(5), N(wait_at(65530)));
}

// AT-9: GD-1.0.1 PD-15 (TA-1.0.1.10 AD-22), the ends that did not wrap: state 1 at 65528 with k 7
// and at 65535 with combat_delay 140 (k 0), each an end of 65535: stays 2 at 65535, the next state
// at the wrap's 0; state 1 at 65527 with k 7 (end 65534): stays 2 at 65534, the next state at 0
// (no test at 65535).
UTEST(ai, AT_9_pd15)
{
    ASSERT_TRUE(scene("at9"));
    static const uint16_t start[3] = {65528, 65535, 65527};
    static const int16_t delay[3] = {0, 140, 0};
    static const uint16_t end[3] = {65535, 65535, 65534};
    for (int k = 0; k < 3; k++) {
        pause_at(start[k], delay[k], 5);
        EXPECT_EQ(N(end[k]), N(g_otc.ai_pause_until));
        EXPECT_EQ(N(start[k]), N(g_otc.ai_pause_start));
        EXPECT_EQ(N(2), N(wait_at(end[k])));
        EXPECT_EQ(N(5), N(wait_at(0)));
    }
}

// AT-10: the steps, a path of five E steps, moves 10, tactic 0: state 3 with the goal |dx| 1 and 2
// and |dy| 2 and 1, each sign, and (1, 1): a step at 2 (path_step 1, the figure at (21, 20), next
// 3, state 1), none at 1 (state 1, next 5); state 4 with 0 and 1 (each axis): none at 0, a step at
// 1 (next 4); path_step = path_len with |dx| 5: no step.
UTEST(ai, AT_10_steps)
{
    static const int rows[12][4] = {{3, 1, 0, 0},  {3, 2, 0, 1},  {3, 0, 2, 1},  {3, 0, 1, 0},
                                    {3, -1, 0, 0}, {3, -2, 0, 1}, {3, 0, -2, 1}, {3, 0, -1, 0},
                                    {3, 1, 1, 0},  {4, 0, 0, 0},  {4, 1, 0, 1},  {4, 0, -1, 1}};
    for (int k = 0; k < 13; k++) {
        ASSERT_TRUE(scene("at10"));
        memset(g_otc.ai_path, 3, 5);
        g_otc.ai_path_len = 5;
        g_otc.ai_path_step = (uint8_t)(k == 12 ? 5 : 0);
        g_otc.moves = 10;
        g_otc.ai_tactic = 0;
        int state = k == 12 ? 3 : rows[k][0];
        int dx = k == 12 ? 5 : rows[k][1];
        int dy = k == 12 ? 0 : rows[k][2];
        bool step = k == 12 ? false : rows[k][3] != 0;
        g_otc.ai_state = (uint8_t)state;
        g_otc.adjacent_x = (int16_t)(AX + dx);
        g_otc.adjacent_y = (int16_t)(AY + dy);
        EXPECT_TRUE(run_live(ai_turn));
        EXPECT_EQ(N(1), N(g_otc.ai_state));
        EXPECT_EQ(N(step ? state : 5), N(g_otc.ai_next_state));
        EXPECT_EQ(N(step ? AX + 1 : AX), N(g_otc.active_pos->x));
        EXPECT_EQ(N(k == 12 ? 5 : step ? 1 : 0), N(g_otc.ai_path_step));
    }
}

// AT-11: no step (the goal the active's own cell, state 3): tactic 0, 3, 1, 2: next 5, 5, 6, 6,
// state 1.
UTEST(ai, AT_11_no_step)
{
    static const uint8_t tactic[4] = {0, 3, 1, 2};
    static const int next[4] = {5, 5, 6, 6};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("at11"));
        g_otc.ai_path_len = 5;
        g_otc.ai_path_step = 0;
        g_otc.ai_tactic = tactic[k];
        g_otc.ai_state = 3;
        g_otc.adjacent_x = AX;
        g_otc.adjacent_y = AY;
        EXPECT_TRUE(run_live(ai_turn));
        EXPECT_EQ(N(1), N(g_otc.ai_state));
        EXPECT_EQ(N(next[k]), N(g_otc.ai_next_state));
    }
}

// AT-12: state 5 with action 7 against our figure at (21, 20): ai_action_run (the face E), state
// 1, next 6; state 6: state 0, phase 5 (state 7 is AIX-6).
UTEST(ai, AT_12_act_and_end)
{
    ASSERT_TRUE(ar_scene("at12", AX + 1, AY, AX + 1, AY, 7));
    g_otc.ai_state = 5;
    EXPECT_TRUE(run_live(ai_turn));
    EXPECT_EQ(N(3), N(g_otc.active_pos->facing));
    EXPECT_EQ(N(1), N(g_otc.ai_state));
    EXPECT_EQ(N(6), N(g_otc.ai_next_state));
    EXPECT_EQ(N(2), N(g_otc.phase));
    g_otc.ai_state = 6;
    EXPECT_TRUE(run_live(ai_turn));
    EXPECT_EQ(N(0), N(g_otc.ai_state));
    EXPECT_EQ(N(5), N(g_otc.phase));
}

// AT-13: a whole turn by repeated calls, the counter moved past each pause's end while state 2
// waits (each wait first tested at its start): our figure at (23, 20), a melee weapon, seed 4321:
// the states 0, 3, 1, 2, 3, 1, 2, 3, 1, 2, 5, 1, 2, 6 (each 2 once, repeats collapsed); two steps,
// the last to (22, 20) beside our figure; the attack's draws in state 5 only; phase 5, state 0; no
// block left live by the turn.
UTEST(ai, AT_13_whole_turn)
{
    static const int want[14] = {0, 3, 1, 2, 3, 1, 2, 3, 1, 2, 5, 1, 2, 6};
    const int16_t ids[1] = {ID_MELEE};
    ASSERT_TRUE(wc_scene("at13", ids, 1));
    (void)fig_set(1, 0, 1, 1, 23, AY);
    g_otc.ai_state = 0;
    g_timer_ticks = 100;
    brand_srand(&g_rand, 4321);
    int seq[64];
    int n = 0;
    int calls = 0;
    int draws_outside = 0;
    size_t live = mem_test_live();
    int draws_5 = 0;
    int prev = -1;
    while (g_otc.phase != 5 && calls < 64) {
        int st = g_otc.ai_state;
        if (n == 0 || seq[n - 1] != st) {
            seq[n++] = st;
        }
        if (st == 2 && prev == 2) {
            g_timer_ticks = (uint16_t)(g_otc.ai_pause_until + 1);
        }
        prev = st;
        uint32_t before = g_rand.seed;
        ai_turn();
        calls++;
        if (g_rand.seed != before) {
            if (st == 5) {
                draws_5++;
            } else if (st != 0) {
                draws_outside++;
            }
        }
    }
    ASSERT_EQ(N(14), N(n));
    for (int i = 0; i < 14; i++) {
        EXPECT_EQ(N(want[i]), N(seq[i]));
    }
    EXPECT_EQ(N(22), N(g_otc.active_pos->x));
    EXPECT_EQ(N(AY), N(g_otc.active_pos->y));
    EXPECT_EQ(N(2), N(g_otc.ai_path_step));
    EXPECT_EQ(N(1), N(draws_5));
    EXPECT_EQ(N(0), N(draws_outside));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(5), N(g_otc.phase));
    EXPECT_EQ(N(0), N(g_otc.ai_state));
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr,
                "%s: run with SDL_VIDEO_DRIVER=dummy, so that no real message box opens "
                "(tests/CMakeLists.txt)\n",
                argv[0]);
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
