// [DR-1.0.1 #314] deck.actions (TA-1.0.1.10 §4.1, §4.2, §4.6, §4.7, §4.11, §8, AD-4, AD-9, AD-12,
// AD-13, AD-18; GD-1.0.1 RL-1, RL-5, PD-27, PD-39, PD-58, PD-59, PD-89, PD-90, AC-30, AC-31, §13;
// coding plan CP_314 §4): game/deck's OVL10, combat_attack_member, combat_attack, turn_undead,
// combat_heal, walk_render_aid, combat_view_control, item_target_mode, save_number_base,
// char_save_number and item_use (SJ_decomp src/otc/OVL10.c; docs/game/otc-attacks.md "Saving
// throws", "The other panel actions", "Quirks (P5.64)").
//
// [DR-1.0.1 #316] T-6.1 ports the line stepper and the projectile (coding plan CP_316 §4, C-10):
// the lines of sight run on real cells (AC-13 stands on them), a missile's report flies the
// projectile, so the scene gains deck.target's synthetic SPELLANM.LIB and a tick observer in
// combat_tick_handler's place (the ticks with target_mode 1 on a watched cell); AC-27-AC-30
// (#314's note 2) run on a 26 x 34 level of floor (go_wide) for ranges 6, 7, 10 and 11.
//
// [DR-1.0.1 #317] T-6.2 ports the effects, the choosers and the cast (coding plan CP_317 §4):
// #314's D-13 seam is gone, so USE runs the real combat_item_choose on the scene's ITEMGET.BTN
// (CANCEL 'C', OK 'O') and the real item_effects_apply; the WAND (SLOW, 0Dh), the POTION (effect 1,
// 2d4 + 2) and the RING are usable (traits bit 0). AC-24-AC-26, AC-28 and AC-29 drive the chooser
// by input, AC-31 runs its four results, AC-32 a self-destructing wand into VIEW; ACX-18 and ACX-19
// choose their item there, and ACX-20 (a NULL slot on result 0) is dropped: the real chooser never
// returns 0 without a slot (CP_317 R-4).
//
// The fixture is test_round.c's scene, copied: the program images ([maintenance #389] no hook), a
// scratch folder of the test's own with
// BOARD.CRW (40 records, record 0 "HERO", the others "M<k>") and OPCREW.CRW (its count word, then
// 40 records "E<k>") opened 'c' as combat_init opens them; virtual time on the fixed clock with
// combat_tick_handler and a time observer, which puts ring records (keys, clicks, the boxes'
// answers: Enter yes, ESC no) or calls a case's function at set times; a 320 x 200 buffer whose
// message lines the cases read through the identity font; a 13 x 13 level of visible floor; the
// main chain, TARGET.BTN's chain as deck.target builds it; for VIEW SHOWC.BTN and ITMLOOK.BTN
// through test_spells.c's BtnRow builder (copied), GUIUP.MSH, GUIDOWN.MSH, the two spell lists and
// a scratch DEFAULT.PIM of 10 x 16 records (record m x 16 + s: id 100 + m x 16 + s, flags s,
// quantity m + 1, charges 2s, effect byte m) in the current game; a scratch ITEMS.ITM of 64 records
// (CP_313's, with the weapons this test names); the crew's and the enemy's item blocks; ITEMGET.BTN
// for the chooser (#317). The expected values come from the test's own models: CP_314 C-2's
// rules and save table (save_model), C-3's turn bytes copied from OTC.bin (turn_bytes), Borland's
// generator (s * 015A4E35h + 1, the draw (s >> 16) & 7FFFh, a die sides * draw / 8000h + 1) with
// figure_target_member's and attack_resolve's draws counted by CP_313's rules (a member picked per
// try, a roll, the damage dice when damage_sm's count is nonzero), OTC DGROUP 1EF0's STR 10 entry
// (0) and the test's records; nothing expected is computed by src/game/deck.
//
// Built a second time with DECK_ACTIONS_EXITS as test_deck_actions_exits, whose actions_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each
// writes "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture).
// main refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #376] US-1, US-2 (TA-1.0.1.12 §4.10, §10 T-3.4; GD-1.0.1 RL-14; coding plan CP_376
// §4): the call hook's record, set by start, holds every call Mel reports. item_use's sound 26
// once an item and its target are chosen, with the sound on; none off or where no item is used
// (AC-24).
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

// The screen, the level, a tile, the time unit, the crew files, the figures block (figures_max with
// crew_count and enemy_count 10: 2 + 2 + 20), the icon library, the view's place, the item lists
// (13, for AC-22's squad of records 10-12) and the sides' counts, DEFAULT.PIM's officers and slots.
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
    FMAX = 24,
    ICON_SLOTS = 6,
    ICON_ENTRY = 4 + 4 * TILE,
    VIEW_X = 2,
    VIEW_Y = 2,
    LISTS = 13,
    SIDE_N = 10,
    OFFICERS = 10,
    SLOTS = 16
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

static Action acts[32];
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

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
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

// fn ms milliseconds after now.
static void call_in(int ms, void (*fn)(void))
{
    act_at_ns(host_time_ns() + (uint64_t)ms * MS, A_CALL)->fn = fn;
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
static COMBAT_ITEM blk[2][LISTS][SLOTS];
static COMBAT_ITEM *crew_l[LISTS];
static COMBAT_ITEM *enemy_l[LISTS];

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

#ifndef DECK_ACTIONS_EXITS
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
// Every module the functions touch at its program image; leaf's
// scratch folder with an empty installation, the save folder and the current game.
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

// Crew record k of a file ('M' BOARD.CRW, 'E' OPCREW.CRW): name HERO for 'M' 0, else "<p><k>";
// hp 10, hp_max 60, move 5, level 1, class 4, STR 10, race 0; ai 1 for 'E'; no condition; one
// attack slot (chance 100, a weapon's).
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

// Record k of side's crew file rewritten in place.
static bool rec_put(int side, int k, const CHARACTER *c)
{
    uint8_t rec[REC];
    world_character_write(c, rec);
    FILEOBJ *f = side == 0 ? g_otc.board_file : g_otc.opcrew_file;
    int32_t at = (int32_t)k * REC + (side == 0 ? 0 : 2);
    return f != NULL && file_seek(f, at, 0) == 0 && file_write(f, rec, REC) == REC;
}

// Record k of side's file as record_make made it.
static CHARACTER rec_of(int side, int k)
{
    CHARACTER c;
    record_make(side == 0 ? 'M' : 'E', k, &c);
    return c;
}

#ifndef DECK_ACTIONS_EXITS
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

// Figure i: side, its first record first, members (alive and able), 1 x 1 at (x, y) on level 1.
static void fig_set(int i, uint8_t side, uint8_t first, uint8_t members, int x, int y)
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
}

// ------------------------------------------------------------------------------ ITEMS.ITM

// CP_313's 64 records, record j with id j, weight 7j + 3 and name "I<j>", type 0; the ones this
// test names: SWORD (5, damage 1d1 + 9), AXE (6, 1d1 + 10), BOW (7, use 41h, 2 attacks, range 6,
// no damage dice), PLATE (12, type 9), RING (14, type 2, "RING OF X"), POTION (15, use 4), WAND
// (16, use 8, range 6), ARROWS (60, type 0Bh). [DR-1.0.1 #317] For the real chooser and effects
// (CP_317 §4): the RING, the POTION and the WAND usable (traits 1); the RING of flags 0 (its
// generic name); the POTION effect 1 with damage_sm 2d4 + 2, quantity 1, range potion_range; the
// WAND "WAND OF X" of flags 1, quantity 3, charges 9, effect SLOW (0Dh); SPENT (17, "WAND OF Y",
// type 3, use 4, traits 21h, flags 1, charges 5, effect BLINK (7Ch) with slot flags 1: AC-32's
// self-destruct).
enum {
    ITEMS_N = 64,
    ID_SWORD = 5,
    ID_AXE = 6,
    ID_BOW = 7,
    ID_PLATE = 12,
    ID_RING = 14,
    ID_POTION = 15,
    ID_WAND = 16,
    ID_SPENT = 17,
    ID_DART = 11, // [DR-1.0.1 #326] with dart_on
    ID_ARROWS = 60
};

static uint8_t items_bytes[ITEMS_N * ITEM_SIZE];

// [DR-1.0.1 #316] AC-27's BOW and ARROWS with damage dice 1d1 + 2, so that a hit and a miss alike
// fly the projectile (CP_312 C-2's report rule); off for every other case.
static bool bow_dice;

// [DR-1.0.1 #317] AC-28's POTION range (0 for every other case); ACX-18's and ACX-19's RING with a
// name (1) or a generic name (2) of 'A's without a NUL (0 for every other case).
static uint8_t potion_range;
static int ring_unended;

// [DR-1.0.1 #326] AC-14's DART (0Bh: a missile weapon, 1 attack of 1d1 + 9, range 6, its own
// ammunition); off for every other case.
static bool dart_on;

static void item_model(int j, ITEM *it)
{
    memset(it, 0, sizeof *it);
    it->id = (int16_t)j;
    it->weight = (uint16_t)(7 * j + 3);
    snprintf(it->name, sizeof it->name, "I%d", j);
    switch (j) {
    case ID_SWORD:
    case ID_AXE:
        it->type = 0x0A;
        it->damage_l = (DICE){1, 1, (uint8_t)(j == ID_SWORD ? 9 : 10)};
        it->damage_sm = it->damage_l;
        it->attacks = 1;
        it->range[0] = 1;
        snprintf(it->generic_name, sizeof it->generic_name, "%s", j == ID_SWORD ? "SWORD" : "AXE");
        break;
    case ID_BOW:
        it->type = 0x0A;
        it->use = 0x41;
        it->attacks = 2;
        it->range[0] = 6;
        if (bow_dice) {
            it->damage_l = (DICE){1, 1, 2};
            it->damage_sm = it->damage_l;
        }
        snprintf(it->generic_name, sizeof it->generic_name, "BOW");
        break;
    case ID_PLATE:
        it->type = 9;
        break;
    case ID_RING:
        it->type = 2;
        it->traits = 1;
        snprintf(it->name, sizeof it->name, "RING OF X");
        snprintf(it->generic_name, sizeof it->generic_name, "RING");
        if (ring_unended != 0) {
            it->flags = (uint16_t)(ring_unended == 1 ? 1 : 0);
            memset(ring_unended == 1 ? it->name : it->generic_name, 'A', sizeof it->name);
        }
        break;
    case ID_POTION:
        it->type = 0x0E;
        it->use = 4;
        it->traits = 1;
        it->quantity = 1;
        it->range[0] = potion_range;
        it->damage_sm = (DICE){4, 2, 2};
        it->effects[0].effect = 1;
        snprintf(it->generic_name, sizeof it->generic_name, "POTION");
        break;
    case ID_WAND:
        it->type = 3;
        it->use = 8;
        it->range[0] = 6;
        it->traits = 1;
        it->flags = 1;
        it->quantity = 3;
        it->charges = 9;
        it->effects[0].effect = 0x0D;
        snprintf(it->name, sizeof it->name, "WAND OF X");
        snprintf(it->generic_name, sizeof it->generic_name, "WAND");
        break;
    case ID_SPENT:
        it->type = 3;
        it->use = 4;
        it->traits = 0x21;
        it->flags = 1;
        it->quantity = 1;
        it->charges = 5;
        it->effects[0].effect = 0x7C;
        it->effects[0].flags = 1;
        snprintf(it->name, sizeof it->name, "WAND OF Y");
        snprintf(it->generic_name, sizeof it->generic_name, "WAND");
        break;
    // [DR-1.0.1 #326] AC-14's DART, with dart_on.
    case ID_DART:
        if (dart_on) {
            it->type = 0x0A;
            it->use = 0x01;
            it->attacks = 1;
            it->range[0] = 6;
            it->damage_l = (DICE){1, 1, 9};
            it->damage_sm = it->damage_l;
            snprintf(it->generic_name, sizeof it->generic_name, "DART");
        }
        break;
    case ID_ARROWS:
        it->type = 0x0B;
        if (bow_dice) {
            it->damage_l = (DICE){1, 1, 2};
            it->damage_sm = it->damage_l;
        }
        snprintf(it->generic_name, sizeof it->generic_name, "ARROWS");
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
    if (!inst_put("ITEMS.ITM", items_bytes, sizeof items_bytes) ||
        !content_set_installation(game)) {
        return NULL;
    }
    return file_open("items.itm", "c");
}

#ifndef DECK_ACTIONS_EXITS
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

// [DR-1.0.1 #316] deck.target's synthetic SPELLANM.LIB (CP_316 C-6): 12 offsets, then entry e:
// its frame count n, then n frames of a size word s and a type-0 MSH of w x h (s = 9 + w h), every
// pixel of frame f 0A0h + 8e + f. Entries 0-9 as the shipped library's, 10 and 11 as entry 3.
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

// [DR-1.0.1 #316] The tick observer: combat_tick_handler, then a tick with target_mode 1 on the
// watched cell counted (a projectile's flight passes cells the target cursor never visits).
#ifndef DECK_ACTIONS_EXITS
static int watch_x = -1;
static int watch_y = -1;
static int watch_n;
#endif

static void obs_tick(void)
{
    combat_tick_handler();
#ifndef DECK_ACTIONS_EXITS
    if (g_otc.target_mode == 1 && g_otc.target_x == watch_x && g_otc.target_y == watch_y) {
        watch_n++;
    }
#endif
}

// The scene: start(leaf); the target cleared; the font; the level of visible floor; the images;
// the view; the crew files opened; OPOH.MSH; SPELLANM.LIB opened 'c' as spellanm_file (#316); the
// main and target chains, the panel the main one;
// ITEMS.ITM; the item blocks zeroed, crew_count, enemy_count and officer_count 10; the figures'
// block zeroed, figure 0 ours (record 0, HERO) at (5, 5), the order entry 0 figure 0, order_pos 0,
// active_pos figure 0's; the active a block read from figure 0 (combat_active_read); phase 1;
// combat_delay 0, no sound, music, bars or button animations; virtual time from 0 with the
// observer and the tick observer (combat_tick_handler, then the watch: #316). [DR-1.0.1 #317]
// ITEMGET.BTN in the installation (itemget_file).
static bool itemget_file(void);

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
        !inst_put("OPOH.MSH", opoh, sizeof opoh) ||
        !inst_put("SPELLANM.LIB", anm_lib, anm_make()) || !itemget_file() ||
        !content_set_installation(game)) {
        return false;
    }
    g_otc.spellanm_file = file_open("spellanm.lib", "c");
    if (g_otc.spellanm_file == NULL) {
        return false;
    }
    static const int16_t main_ids[7] = {0x14, 0x17, 0x1A, 0x1B, 0x1E, 0x1F, 0x20};
    static const int16_t target_ids[12] = {0x14, 0x15, 0x16, 0x17, 0x18, 0x19,
                                           0x1A, 0x1B, 0x1C, 0x1D, 0x13, 0x1E};
    g_otc.main_buttons = chain_make(main_ids, 7, 100, "XKABCDE");
    g_otc.target_buttons = chain_make(target_ids, 12, 100, "789456123XQZ");
    g_otc.panel = g_otc.main_buttons;
    g_otc.items_file = items_open();
    if (g_otc.items_file == NULL) {
        return false;
    }
    memset(blk, 0, sizeof blk);
    for (int i = 0; i < LISTS; i++) {
        crew_l[i] = blk[0][i];
        enemy_l[i] = blk[1][i];
    }
    g_otc.crew_items = crew_l;
    g_otc.enemy_items = enemy_l;
    g_otc.crew_count = SIDE_N;
    g_otc.enemy_count = SIDE_N;
    g_otc.officer_count = OFFICERS;
    g_otc.crew_levels = 10;
    g_otc.enemy_levels = 10;
    figs = mem_alloc("test figures", FMAX * sizeof(FIGURE));
    order = mem_alloc("test order", FMAX * sizeof(COMBAT_ORDER));
    if (figs == NULL || order == NULL) {
        return false;
    }
    memset(figs, 0, FMAX * sizeof(FIGURE));
    memset(order, 0, FMAX * sizeof(COMBAT_ORDER));
    fig_set(0, 0, 0, 1, 5, 5);
    g_otc.figures = figs;
    g_otc.init_order = order;
    g_otc.figure_count = 1;
    g_otc.order_pos = 0;
    g_otc.active_pos = &figs[0].pos;
    g_otc.active = NULL;
    (void)combat_active_read(&g_otc, &figs[0]);
    g_otc.phase = 1;
    g_otc.round = 0;
    g_prefs.combat_delay = 0;
    g_prefs.sound = 0;
    g_prefs.music = 0;
    g_prefs.hp_bars = 0;
    g_prefs.button_anims = 0;
    acts_n = 0;
#ifndef DECK_ACTIONS_EXITS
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
#ifndef DECK_ACTIONS_EXITS
    watch_x = -1;
    watch_y = -1;
    watch_n = 0;
#endif
    timer_set_tick_handler(obs_tick);
    return true;
}

// Figure 1: side 1, first 0, members (1 x 1) at (x, y), figure_count 2.
static void enemy_at(uint8_t members, int x, int y)
{
    fig_set(1, 1, 0, members, x, y);
    g_otc.figure_count = 2;
}

#ifndef DECK_ACTIONS_EXITS
// Record k of side's file with hp, the rest record_make's.
static bool hp_put(int side, int k, int16_t hp)
{
    CHARACTER c = rec_of(side, k);
    c.hp = hp;
    return rec_put(side, k, &c);
}
#endif

// ------------------------------------------------------------------------------ the sheet's files

static uint8_t fb[4096];
static size_t fb_n;

static void b16(uint16_t v)
{
    fb[fb_n++] = (uint8_t)(v & 0xFF);
    fb[fb_n++] = (uint8_t)(v >> 8);
}

static void b32(uint32_t v)
{
    b16((uint16_t)(v & 0xFFFF));
    b16((uint16_t)(v >> 16));
}

// test_spells.c's BtnRow: place, size, state, navigation, hotkey, group, hot colour, label.
typedef struct BtnRow {
    uint16_t id, x, y, w, h, state, nav[4], hotkey, group, hot;
    const char *label;
} BtnRow;

static void b_button(const BtnRow *b)
{
    b16(b->id);
    b16(1);
    b16(b->x);
    b16(b->y);
    b16(b->w);
    b16(b->h);
    b16(23);
    b16(0x0B);
    b16(b->state);
    b32(0x2A8B0004u);
    b32(0x2A900006u);
    for (int i = 0; i < 4; i++) {
        b16(b->nav[i]);
    }
    b16(b->hotkey);
    b16(b->group);
    b32(0x2A8F0004u);
    b16(1);
    b16(0);
    b16(b->hot);
    b16(0);
    b16(1);
    b16(0);
    b16(0);
    b16(0);
    b32(0);
    size_t n = strlen(b->label);
    b16((uint16_t)n);
    memcpy(fb + fb_n, b->label, n);
    fb_n += n;
}

static const BtnRow SHOWC[3] = {{20, 6, 102, 40, 14, 7, {20, 20, 22, 21}, 'I', 101, 15, "^ITEMS"},
                                {21, 50, 102, 40, 14, 5, {21, 21, 20, 22}, 'S', 101, 15, "^SPELLS"},
                                {22, 94, 102, 40, 14, 5, {22, 22, 21, 20}, 'X', 101, 15, "E^XIT"}};
static const BtnRow ITMLOOK[8] = {
    {20, 6, 84, 28, 14, 7, {24, 24, 23, 21}, 'R', 1000, 15, "^READY"},
    {21, 39, 84, 28, 14, 5, {25, 25, 20, 22}, 'P', 1000, 15, "^POOL"},
    {22, 72, 84, 28, 14, 5, {26, 26, 21, 23}, 'D', 1000, 15, "^DROP"},
    {23, 105, 84, 28, 14, 5, {27, 27, 22, 20}, 'T', 1000, 15, "^TRADE"},
    {24, 6, 102, 28, 14, 5, {20, 20, 27, 25}, 'J', 1000, 15, "^JOIN"},
    {25, 39, 102, 28, 14, 5, {21, 21, 24, 26}, 'S', 1000, 15, "^SPLIT"},
    {26, 72, 102, 28, 14, 5, {22, 22, 25, 27}, 'G', 1000, 15, "^GIVE"},
    {27, 105, 102, 28, 14, 5, {23, 23, 26, 24}, 'X', 1000, 15, "E^XIT"}};

static bool btn_file(const char *file, const BtnRow *rows, size_t n)
{
    fb_n = 0;
    for (size_t i = 0; i < n; i++) {
        b_button(&rows[i]);
    }
    return inst_put(file, fb, fb_n);
}

// [DR-1.0.1 #317] test_spells.c's ITEMGET.BTN rows: CANCEL (14h, 'C') and OK (15h, 'O').
static const BtnRow ITEMGET[2] = {{20, 24, 94, 35, 15, 7, {20, 20, 21, 21}, 'C', 100, 4, "^CANCEL"},
                                  {21, 63, 94, 35, 15, 5, {21, 21, 20, 20}, 'O', 100, 4, "^OK"}};

static bool itemget_file(void) { return btn_file("ITEMGET.BTN", ITEMGET, COUNT(ITEMGET)); }

// A spell list: stem00, stem01, ... with CR LF.
static bool spell_file(const char *name, const char *stem, int lines)
{
    static char text[4096];
    size_t n = 0;
    for (int i = 0; i < lines; i++) {
        int k = snprintf(text + n, sizeof text - n, "%s%02d\r\n", stem, i);
        if (k < 0 || (size_t)k >= sizeof text - n) {
            return false;
        }
        n += (size_t)k;
    }
    return inst_put(name, text, n);
}

// An MSH of w x h (test_spells.c's).
static bool msh_file(const char *name, uint8_t w, uint8_t h, uint8_t first)
{
    uint8_t b[9 + 16];
    memset(b, 0, sizeof b);
    b[4] = w;
    b[6] = h;
    for (int i = 0; i < w * h; i++) {
        b[9 + i] = (uint8_t)(first + i);
    }
    return inst_put(name, b, (size_t)9 + (size_t)w * h);
}

// DEFAULT.PIM: pim[m][s], record m x 16 + s.
static ITEM pim[OFFICERS][SLOTS];
static uint8_t pim_bytes[OFFICERS * SLOTS * ITEM_SIZE];

static void pim_default(void)
{
    for (int m = 0; m < OFFICERS; m++) {
        for (int s = 0; s < SLOTS; s++) {
            ITEM *it = &pim[m][s];
            memset(it, 0, sizeof *it);
            it->id = (int16_t)(100 + m * SLOTS + s);
            it->flags = (uint16_t)s;
            it->quantity = (int8_t)(m + 1);
            it->charges = (uint8_t)(2 * s);
            it->effects[0].effect = (uint8_t)m;
            it->type = 1;
            snprintf(it->generic_name, sizeof it->generic_name, "P%d", s);
        }
    }
}

static bool pim_save(void)
{
    for (int m = 0; m < OFFICERS; m++) {
        for (int s = 0; s < SLOTS; s++) {
            world_item_write(&pim[m][s], pim_bytes + (size_t)(m * SLOTS + s) * ITEM_SIZE);
        }
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", current);
    return host_save_file(path, pim_bytes, sizeof pim_bytes);
}

// The sheet's files in the installation (pim_save writes DEFAULT.PIM).
static bool sheet_files(void)
{
    return msh_file("GUIUP.MSH", 3, 2, 0x61) && msh_file("GUIDOWN.MSH", 3, 2, 0x71) &&
           spell_file("MUSPELLS.DAT", "MU", 69) && spell_file("CLSPELLS.DAT", "CL", 37) &&
           btn_file("SHOWC.BTN", SHOWC, COUNT(SHOWC)) &&
           btn_file("ITMLOOK.BTN", ITMLOOK, COUNT(ITMLOOK)) && content_set_installation(game);
}

#ifdef DECK_ACTIONS_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

static void name_unended(CHARACTER *c) { memset(c->name, 'A', sizeof c->name); }

// A seed whose first draw x sides / 8000h is target.
static uint16_t seed_first(int target, int sides)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        uint32_t m = s * 0x015A4E35u + 1u;
        if ((int32_t)((m >> 16) & 0x7FFF) * sides / 0x8000 == target) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

static CHARACTER xa;
static ITEM xw;
static ATTACK_RESULT xr;

// The attacker xa (record_make's HERO) with a SWORD-like xw of range 1, figure 1 the enemy's
// adjacent (E0 alive).
static void member_setup(const char *leaf)
{
    if (!scene(leaf)) {
        exit(98);
    }
    enemy_at(1, 5, 4);
    record_make('M', 0, &xa);
    memset(&xw, 0, sizeof xw);
    xw.range[0] = 1;
    xw.attacks = 1;
    memset(&xr, 0, sizeof xr);
}

static void member_run(void)
{
    combat_attack_member(&xa, &figs[1], &xw, &figs[0].pos, &figs[1].pos, &xr);
}

// ACX-1: attack_count 4, before the slots.
UTEST(actions_exit, ACX_1_attack_count_4)
{
    (void)utest_result;
    member_setup("acx1");
    xa.attack_count = 4;
    marker("ACX-1");
    member_run();
    returned();
}

// ACX-2: the slowed miss (30h, round 2) with the attacker's 26-letter name.
UTEST(actions_exit, ACX_2_slowed_name)
{
    (void)utest_result;
    member_setup("acx2");
    xa.conditions[0].code = 0x30;
    name_unended(&xa);
    g_otc.round = 2;
    marker("ACX-2");
    member_run();
    returned();
}

// ACX-3: a mind blast with member 0's 26-letter name.
UTEST(actions_exit, ACX_3_blast_name)
{
    (void)utest_result;
    member_setup("acx3");
    xa.attacks[0].flags_a = 0;
    xa.attacks[0].flags_b = 1;
    CHARACTER e = rec_of(1, 0);
    name_unended(&e);
    if (!rec_put(1, 0, &e)) {
        exit(98);
    }
    marker("ACX-3");
    member_run();
    returned();
}

// ACX-4: a paralysis taken (the draw 0 below E0's 17) with member 0's 26-letter name.
UTEST(actions_exit, ACX_4_paralysed_name)
{
    (void)utest_result;
    member_setup("acx4");
    xa.attacks[0].flags_a = 0x40;
    CHARACTER e = rec_of(1, 0);
    name_unended(&e);
    if (!rec_put(1, 0, &e)) {
        exit(98);
    }
    // The chance draw any, the save draw 0: seeds whose second draw x 20 is 0.
    for (uint32_t s = 0; s < 0x10000u; s++) {
        uint32_t m = s * 0x015A4E35u + 1u;
        m = m * 0x015A4E35u + 1u;
        if ((int32_t)((m >> 16) & 0x7FFF) * 20 / 0x8000 == 0) {
            brand_srand(&g_rand, (uint16_t)s);
            break;
        }
    }
    marker("ACX-4");
    member_run();
    returned();
}

// ACX-5: combat_attack with order_pos = figures_max (24).
UTEST(actions_exit, ACX_5_attack_order_pos)
{
    (void)utest_result;
    if (!scene("acx5")) {
        exit(98);
    }
    g_otc.order_pos = 24;
    marker("ACX-5");
    (void)combat_attack();
    returned();
}

// ACX-6: combat_attack, HERO (hp 1) killed by E0's fire shield (19h) bouncing the SWORD's 10,
// with a 26-letter name: Enter on E0 in the target panel. [DR-1.0.1 #326] attack_resolve's bounce
// text reads the name first, so its guard is the one reached.
UTEST(actions_exit, ACX_6_killed_name)
{
    (void)utest_result;
    if (!scene("acx6")) {
        exit(98);
    }
    enemy_at(1, 5, 4);
    CHARACTER h = rec_of(0, 0);
    h.hp = 1;
    h.item_ids[0] = ID_SWORD;
    name_unended(&h);
    CHARACTER e = rec_of(1, 0);
    e.hp = 100;
    e.conditions[0].code = 0x19;
    e.conditions[0].duration = 5;
    if (!rec_put(0, 0, &h) || !rec_put(1, 0, &e)) {
        exit(98);
    }
    blk[0][0][0] = (COMBAT_ITEM){ID_SWORD, 0x40, 1, 0, {{{0, 0}, 0, 0}}};
    brand_srand(&g_rand, seed_first(50, 100));
    key_in(150, 0x0D);
    marker("ACX-6");
    (void)combat_attack();
    returned();
}

// ACX-7: turn_undead, a level-12 cleric against member 0 of level 31 (idx 211).
UTEST(actions_exit, ACX_7_turn_index_211)
{
    (void)utest_result;
    if (!scene("acx7")) {
        exit(98);
    }
    enemy_at(1, 5, 4);
    CHARACTER h = rec_of(0, 0);
    h.class_bits = 1;
    h.level = 12;
    CHARACTER e = rec_of(1, 0);
    e.foe_bits = 1;
    e.level = 31;
    if (!rec_put(0, 0, &h) || !rec_put(1, 0, &e)) {
        exit(98);
    }
    key_in(150, 0x0D);
    marker("ACX-7");
    (void)turn_undead();
    returned();
}

// ACX-8: turn_undead with the order's figure byte = figures_max.
UTEST(actions_exit, ACX_8_turn_order_pos)
{
    (void)utest_result;
    if (!scene("acx8")) {
        exit(98);
    }
    order[0].figure = 24;
    marker("ACX-8");
    (void)turn_undead();
    returned();
}

static void order_past(void) { g_otc.order_pos = 24; }

// ACX-9: LAY ON HANDS (Yes) with order_pos = figures_max, set while "LAY ON HANDS?" waits.
UTEST(actions_exit, ACX_9_lay_order_pos)
{
    (void)utest_result;
    if (!scene("acx9")) {
        exit(98);
    }
    fig_set(1, 0, 1, 1, 5, 4);
    g_otc.figure_count = 2;
    g_otc.active->class_bits = 8;
    g_otc.active->level = 4;
    key_in(150, 0x0D);
    call_in(300, order_past);
    key_in(350, 0x0D);
    marker("ACX-9");
    (void)combat_heal();
    returned();
}

// ACX-10-ACX-13: save_number_base's category 5, -1, group 4, and char_save_number's category 5.
UTEST(actions_exit, ACX_10_base_category_5)
{
    (void)utest_result;
    marker("ACX-10");
    (void)save_number_base(1, 0, 5);
    returned();
}

UTEST(actions_exit, ACX_11_base_category_minus_1)
{
    (void)utest_result;
    marker("ACX-11");
    (void)save_number_base(1, 0, -1);
    returned();
}

UTEST(actions_exit, ACX_12_base_group_4)
{
    (void)utest_result;
    marker("ACX-12");
    (void)save_number_base(1, 4, 0);
    returned();
}

UTEST(actions_exit, ACX_13_save_category_5)
{
    (void)utest_result;
    CHARACTER c;
    record_make('M', 0, &c);
    marker("ACX-13");
    (void)char_save_number(&c, 5, 0, 0);
    returned();
}

// ACX-14: QUICK on HERO's figure (Enter at the cursor) with a 26-letter name. [DR-1.0.1 #326] The
// target panel (target_info_draw) reads the name before view_quick, so its guard is the one
// reached.
UTEST(actions_exit, ACX_14_quick_name)
{
    (void)utest_result;
    if (!scene("acx14")) {
        exit(98);
    }
    CHARACTER h = rec_of(0, 0);
    name_unended(&h);
    if (!rec_put(0, 0, &h)) {
        exit(98);
    }
    key_in(150, 0x0D);
    marker("ACX-14");
    combat_view_control(2);
    returned();
}

// ACX-15: VIEW on officer HERO (Enter at the cursor) without DEFAULT.PIM: error_exit(36Fh).
UTEST(actions_exit, ACX_15_view_no_pim)
{
    (void)utest_result;
    if (!scene("acx15")) {
        exit(98);
    }
    key_in(150, 0x0D);
    marker("ACX-15");
    combat_view_control(0);
    returned();
}

// ACX-16: VIEW on officer HERO with crew_items NULL.
UTEST(actions_exit, ACX_16_view_lists_null)
{
    (void)utest_result;
    if (!scene("acx16")) {
        exit(98);
    }
    g_otc.crew_items = NULL;
    key_in(150, 0x0D);
    marker("ACX-16");
    combat_view_control(0);
    returned();
}

// ACX-17: VIEW on the active (HERO, id 1) with order_pos set to figures_max while the sheet waits,
// then ESC: the order's figure after the sheet.
UTEST(actions_exit, ACX_17_view_order_pos)
{
    (void)utest_result;
    if (!scene("acx17")) {
        exit(98);
    }
    pim_default();
    CHARACTER h = rec_of(0, 0);
    h.id = 1;
    if (!rec_put(0, 0, &h) || !sheet_files() || !pim_save()) {
        exit(98);
    }
    key_in(150, 0x0D);
    call_in(400, order_past);
    key_in(500, 0x1B);
    marker("ACX-17");
    combat_view_control(0);
    returned();
}

// ACX-18, ACX-19: a dwarf's failure (the draw 0) on a named item with a 31-byte name, then an
// unnamed one with a 31-byte generic name. [DR-1.0.1 #317] The RING of ITEMS.ITM (ring_unended)
// chosen with OK in the real chooser, whose "%-25.25s" line reads 25 bytes only (CP_317 §4).
static void dwarf_setup(const char *leaf, int unended)
{
    ring_unended = unended;
    bool made = scene(leaf);
    ring_unended = 0;
    if (!made) {
        exit(98);
    }
    CHARACTER h = rec_of(0, 0);
    h.race = 5;
    h.item_ids[0] = ID_RING;
    blk[0][0][0] = (COMBAT_ITEM){ID_RING, 0, 1, 0, {{{0, 0}, 0, 0}}};
    if (!rec_put(0, 0, &h)) {
        exit(98);
    }
    (void)combat_active_read(&g_otc, &figs[0]);
    key_in(100, 'O');
    brand_srand(&g_rand, seed_first(0, 100));
}

UTEST(actions_exit, ACX_18_fails_name)
{
    (void)utest_result;
    dwarf_setup("acx18", 1);
    marker("ACX-18");
    (void)item_use();
    returned();
}

UTEST(actions_exit, ACX_19_fails_generic)
{
    (void)utest_result;
    dwarf_setup("acx19", 2);
    marker("ACX-19");
    (void)item_use();
    returned();
}

// [DR-1.0.1 #317] ACX-20 (item_use's result 0 with a NULL slot) is dropped: the real chooser sets
// the slot whenever it returns 0, so that FATAL_PORT is unreachable (CP_317 R-4).

// ACX-21: item_use with order_pos = figures_max.
UTEST(actions_exit, ACX_21_use_order_pos)
{
    (void)utest_result;
    if (!scene("acx21")) {
        exit(98);
    }
    g_otc.order_pos = 24;
    marker("ACX-21");
    (void)item_use();
    returned();
}

#else

// ------------------------------------------------------------------------------ the helpers

// A mouse record (press 3, release 2) at (x, y) ms milliseconds after now.
static void mouse_in(int ms, int16_t type, int16_t x, int16_t y)
{
    Action *a = act_at_ns(host_time_ns() + (uint64_t)ms * MS, A_REC);
    a->type = type;
    a->code = 1;
    a->x = x;
    a->y = y;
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

// One draw's constraint: its quotient draw x sides / 8000h within [lo, hi].
typedef struct Q {
    int sides, lo, hi;
} Q;

#define ANY {1, 0, 0}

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

// Draw k of seed as its quotient by sides.
static int q_at(uint16_t seed, int k, int sides)
{
    uint32_t m = seed;
    for (int i = 0; i < k; i++) {
        (void)m_draw(&m);
    }
    return (int32_t)m_draw(&m) * sides / 0x8000;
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

// The text drawn anywhere on the buffer.
static bool text_seen(const char *text)
{
    for (int y = 0; y < SH; y++) {
        for (int x = 0; x < SW; x++) {
            if (text_at(x, y, text, NULL)) {
                return true;
            }
        }
    }
    return false;
}

// The message box's line k holds text in color (test_round.c's line_is).
static bool line_is(int k, const char *text, uint8_t color)
{
    uint8_t c = 0;
    return text_at(11, 159 + 7 * k, text, &c) && c == color;
}

// One of the box's five lines holds text in color.
static bool line_any(const char *text, uint8_t color)
{
    for (int k = 0; k < 5; k++) {
        if (line_is(k, text, color)) {
            return true;
        }
    }
    fprintf(stderr, "no line \"%s\" in %02X\n", text, color);
    return false;
}

// Condition code's duration in c, or -1 when c lacks it; how many slots hold it.
static int dur_of(const CHARACTER *c, uint8_t code)
{
    for (size_t i = 0; i < COUNT(c->conditions); i++) {
        if (c->conditions[i].code == code) {
            return c->conditions[i].duration;
        }
    }
    return -1;
}

static int slots_of(const CHARACTER *c, uint8_t code)
{
    int n = 0;
    for (size_t i = 0; i < COUNT(c->conditions); i++) {
        n += c->conditions[i].code == code ? 1 : 0;
    }
    return n;
}

// The same on record k of side's file.
static int dur_rec(int side, int k, uint8_t code)
{
    CHARACTER c = rec_get(side, k);
    return dur_of(&c, code);
}

static int slots_rec(int side, int k, uint8_t code)
{
    CHARACTER c = rec_get(side, k);
    return slots_of(&c, code);
}

// ------------------------------------------------------------------------------ the models

// CP_314 C-2's table (OTC DGROUP 1950's switch; GD-1.0.1 PD-27 at group 3 category 4, PD-90 at
// category 1): {base, k}.
static const int save_table[4][5][2] = {
    {{14, 0xA5B}, {16, 0xA5B}, {15, 0xA5B}, {17, 0xC3D}, {17, 0xA5B}},
    {{14, 0x493}, {11, 0x618}, {13, 0x61A}, {15, 0x618}, {12, 0x618}},
    {{10, 0x6BC}, {14, 0x6BC}, {13, 0x6BC}, {16, 0x6BC}, {15, 0x6BC}},
    {{13, 0x3CF}, {14, 0x618}, {12, 0x618}, {16, 0x3CF}, {15, 0x618}},
};

static int floor4096(long v) { return (int)(v >= 0 ? v / 4096 : -((-v + 4095) / 4096)); }

static int base_model(int level, int g, int c)
{
    return save_table[g][c][0] - floor4096((long)level * save_table[g][c][1]);
}

// The class group: 0 for race 6 or class 0; 2 for 1 or 2; 1 for 20h; 3 for 40h; else 0.
static int group_model(const CHARACTER *c)
{
    if (c->race == 6 || c->class_bits == 0) {
        return 0;
    }
    switch (c->class_bits) {
    case 1:
    case 2:
        return 2;
    case 0x20:
        return 1;
    case 0x40:
        return 3;
    default:
        return 0;
    }
}

// The number with no kind modifier, condition or immunity: base - save_bonus[category].
static int save_model(const CHARACTER *c, int category)
{
    return (int16_t)(base_model(c->level, group_model(c), category) - c->save_bonus[category]);
}

static int save_rec(int side, int k, int category)
{
    CHARACTER c = rec_get(side, k);
    return save_model(&c, category);
}

// CP_314 C-3: OTC DGROUP 105C-11F1 (OTC.bin): the turn table, the destroy table, 16 bytes more.
static const int8_t turn_bytes[406] = {
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 10, 13, 16, 19, 20, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 7,  10, 13, 16, 19, 20, 99, 99, 99, 99, 99, 99, 99, 99, 99, 4,  7,
    10, 13, 16, 19, 20, 99, 99, 99, 99, 99, 99, 99, 99, 0,  4,  7,  10, 13, 16, 19, 20, 99, 99, 99,
    99, 99, 99, 99, 0,  0,  4,  7,  10, 13, 16, 19, 20, 99, 99, 99, 99, 99, 99, 0,  0,  0,  4,  7,
    10, 13, 16, 19, 20, 99, 99, 99, 99, 99, 0,  0,  0,  0,  4,  7,  10, 13, 16, 19, 20, 99, 99, 99,
    99, 0,  0,  0,  0,  0,  4,  7,  10, 13, 16, 19, 20, 99, 99, 99, 0,  0,  0,  0,  0,  0,  4,  7,
    10, 13, 16, 19, 20, 99, 99, 0,  0,  0,  0,  0,  0,  0,  4,  7,  10, 13, 16, 19, 20, 99, 0,  0,
    0,  0,  0,  0,  0,  0,  4,  7,  10, 13, 16, 19, 99, 0,  0,  0,  0,  0,  0,  0,  0,  0,  4,  7,
    10, 13, 16, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 0,  99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 0,  0,  99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 0,  0,  99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 0,  0,  0,  0,  99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 0,  0,  0,  0,  0,  99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 0,  0,  0,  0,  0,  99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 0,  0,  0,  0,  0,  99, 99, 99,
    99, 99, 99, 99, 99, 99, 83, 72, 79, 79, 84, 83, 0,  83, 87, 73, 78, 71, 83, 0,  37, 115};

// ------------------------------------------------------------------------------ the rule state

static uint8_t g_before[sizeof(OtcState)];
static uint32_t rand_before;

static void rule_begin(void)
{
    memcpy(g_before, &g_otc, sizeof g_otc);
    rand_before = g_rand.seed;
}

static bool rule_kept(void)
{
    return memcmp(g_before, &g_otc, sizeof g_otc) == 0 && rand_before == g_rand.seed;
}

// ---------------------------------------------------------------- AC-1-AC-5: the saves and modes

// AC-1: save_number_base against the model at every group, category and level 0-40, 255, -1 and
// -4096 (each k's step boundaries lie in 0-40), the literal rows of GD-1.0.1 PD-27 and PD-90, run
// twice alike (GD-1.0.1 AC-31); g_otc and g_rand untouched.
UTEST(actions, AC_1_save_number_base)
{
    rule_begin();
    for (int run = 0; run < 2; run++) {
        for (int g = 0; g < 4; g++) {
            for (int c = 0; c < 5; c++) {
                for (int l = -1; l <= 44; l++) {
                    int level = l == 41 ? 255 : l == 42 ? -4096 : l == 43 ? -1 : l == 44 ? 21 : l;
                    int16_t got = save_number_base((int16_t)level, (int16_t)g, (int16_t)c);
                    if (got != base_model(level, g, c)) {
                        fprintf(stderr, "g %d c %d L %d: %d\n", g, c, level, got);
                    }
                    EXPECT_EQ(N(base_model(level, g, c)), N(got));
                }
            }
        }
        EXPECT_EQ(N(save_table[2][0][0] + 1), N(save_number_base(-1, 2, 0)));
        EXPECT_EQ(N(save_table[2][0][0] + 0x6BC), N(save_number_base(-4096, 2, 0)));
        EXPECT_EQ(N(5), N(save_number_base(21, 1, 2)));
        EXPECT_EQ(N(8), N(save_number_base(21, 1, 3)));
        EXPECT_EQ(N(5), N(save_number_base(21, 1, 4)));
        const int16_t pd27_l[4] = {2, 3, 21, 255};
        const int16_t pd27[4] = {15, 14, 8, -82};
        for (int i = 0; i < 4; i++) {
            EXPECT_EQ(N(pd27[i]), N(save_number_base(pd27_l[i], 3, 4)));
        }
        const int16_t pd90_l[6] = {0, 2, 3, 21, 255, -1};
        const int16_t pd90[4][6] = {{16, 15, 15, 3, -149, 17},
                                    {11, 11, 10, 4, -86, 12},
                                    {14, 14, 13, 6, -93, 15},
                                    {14, 14, 13, 7, -83, 15}};
        for (int g = 0; g < 4; g++) {
            for (int i = 0; i < 6; i++) {
                EXPECT_EQ(N(pd90[g][i]), N(save_number_base(pd90_l[i], (int16_t)g, 1)));
            }
        }
    }
    EXPECT_TRUE(rule_kept());
}

// A character for the saves: level, race, class, nothing else.
static CHARACTER save_char(uint8_t level, uint8_t race, uint8_t class_bits)
{
    CHARACTER c;
    memset(&c, 0, sizeof c);
    c.level = level;
    c.race = race;
    c.class_bits = class_bits;
    return c;
}

// AC-2: the class groups at level 3 (category 0, kind 2): race 6 with 20h, then each class; level
// 255; GD-1.0.1 PD-90 through char_save_number at level 21 (category 1), save_bonus[1] 0 then 3,
// twice alike.
UTEST(actions, AC_2_groups)
{
    const uint8_t classes[14] = {0x20, 0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 3, 5, 0x21, 0x41, 0x80};
    const int groups[14] = {0, 0, 2, 2, 0, 0, 0, 1, 3, 0, 0, 0, 0, 0};
    for (int i = 0; i < 14; i++) {
        for (int lv = 0; lv < 2; lv++) {
            uint8_t level = (uint8_t)(lv == 0 ? 3 : 255);
            CHARACTER c = save_char(level, (uint8_t)(i == 0 ? 6 : 0), classes[i]);
            EXPECT_EQ(N(groups[i]), N(group_model(&c)));
            EXPECT_EQ(N(base_model(level, groups[i], 0)), N(char_save_number(&c, 0, 2, 0)));
        }
    }
    const uint8_t pd90_class[6] = {0x20, 0, 0x20, 1, 2, 0x40};
    const int pd90[6] = {3, 3, 4, 6, 6, 7};
    for (int run = 0; run < 2; run++) {
        for (int b = 0; b < 2; b++) {
            for (int i = 0; i < 6; i++) {
                CHARACTER c = save_char(21, (uint8_t)(i == 0 ? 6 : 0), pd90_class[i]);
                c.save_bonus[1] = (uint8_t)(b == 0 ? 0 : 3);
                EXPECT_EQ(N(pd90[i] - 3 * b), N(char_save_number(&c, 1, 2, 0)));
            }
        }
    }
}

// AC-3: the kinds at category 0, level 3 (base 13): kind 0 with 2Ch, 19h, both, and immunity 80h;
// kind 1 with 400h, with 800h; kind 4 with 800h; kind 5 with 2Bh, 1Ah, 100h; kind 7 with 4000h;
// kinds 6, 8 and -1 with all; save_bonus [0] 3 and [4] 9; immune with save_bonus 2; save_bonus
// 255 (the 16-bit result).
UTEST(actions, AC_3_kinds)
{
    typedef struct Row {
        int16_t kind;
        uint8_t c1, c2;
        uint16_t immunity;
        uint8_t bonus0, bonus4;
        int want;
    } Row;
    const int b = base_model(3, 0, 0);
    EXPECT_EQ(N(13), N(b));
    const Row rows[] = {
        {0, 0x2C, 0, 0, 0, 0, b - 3},     {0, 0x19, 0, 0, 0, 0, b - 2},
        {0, 0x2C, 0x19, 0, 0, 0, b - 5},  {0, 0x2C, 0x19, 0x80, 0, 0, 0},
        {1, 0, 0, 0x400, 0, 0, 0},        {1, 0, 0, 0x800, 0, 0, b},
        {4, 0, 0, 0x800, 0, 0, 0},        {5, 0x2B, 0, 0, 0, 0, b - 3},
        {5, 0x1A, 0, 0, 0, 0, b - 2},     {5, 0x2B, 0x1A, 0x100, 0, 0, 0},
        {7, 0, 0, 0x4000, 0, 0, 0},       {6, 0x2C, 0x2B, 0xFFFF, 0, 0, b},
        {8, 0x2C, 0x2B, 0xFFFF, 0, 0, b}, {-1, 0x2C, 0x2B, 0xFFFF, 0, 0, b},
        {2, 0, 0, 0, 3, 9, b - 3},        {7, 0, 0, 0x4000, 2, 0, -2},
        {2, 0, 0, 0, 255, 0, b - 255},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        CHARACTER c = save_char(3, 0, 4);
        c.conditions[0].code = rows[i].c1;
        c.conditions[1].code = rows[i].c2;
        c.immunity = rows[i].immunity;
        c.save_bonus[0] = rows[i].bonus0;
        c.save_bonus[4] = rows[i].bonus4;
        EXPECT_EQ(N(rows[i].want), N(char_save_number(&c, 0, rows[i].kind, 0)));
    }
}

// AC-4: category 4 with 20h (MINOR GLOBE): spell_level 3, 4, -1, 99; category 0 with 20h at 2;
// category 4 without 20h; 20h after save_bonus 5; after kind 7's 4000h.
UTEST(actions, AC_4_globe)
{
    const int b4 = base_model(3, 0, 4);
    CHARACTER c = save_char(3, 0, 4);
    c.conditions[2].code = 0x20;
    EXPECT_EQ(N(0), N(char_save_number(&c, 4, 2, 3)));
    EXPECT_EQ(N(b4), N(char_save_number(&c, 4, 2, 4)));
    EXPECT_EQ(N(0), N(char_save_number(&c, 4, 2, -1)));
    EXPECT_EQ(N(b4), N(char_save_number(&c, 4, 2, 99)));
    EXPECT_EQ(N(base_model(3, 0, 0)), N(char_save_number(&c, 0, 2, 2)));
    c.save_bonus[4] = 5;
    EXPECT_EQ(N(0), N(char_save_number(&c, 4, 2, 2)));
    c.immunity = 0x4000;
    EXPECT_EQ(N(0), N(char_save_number(&c, 4, 7, 2)));
    CHARACTER d = save_char(3, 0, 4);
    EXPECT_EQ(N(b4), N(char_save_number(&d, 4, 2, 2)));
}

// AC-5: item_target_mode by use.
UTEST(actions, AC_5_target_mode)
{
    const uint8_t use[11] = {0, 2, 0x10, 8, 4, 1, 0x20, 0x1E, 0x18, 0x12, 0xFF};
    const int want[11] = {4, 0, 1, 2, 3, 4, 4, 3, 2, 1, 3};
    for (int i = 0; i < 11; i++) {
        ITEM it;
        memset(&it, 0, sizeof it);
        it.use = use[i];
        EXPECT_EQ(N(want[i]), N(item_target_mode(&it)));
    }
}

// ------------------------------------------------------------ AC-6-AC-12: combat_attack_member

static CHARACTER A;
static ITEM W;
static ATTACK_RESULT res;

// The attacker A (record_make's HERO, level 1, class 4, STR 10, its slot 0 chance 100 a weapon's),
// a melee weapon W of range 1 and one attack with no damage dice, figure 1 the enemy's of members
// adjacent north (its records E0.. at hp, record_make's otherwise).
static bool am_scene(const char *leaf, uint8_t members, int16_t hp)
{
    if (!scene(leaf)) {
        return false;
    }
    enemy_at(members, 5, 4);
    for (int k = 0; k < members; k++) {
        if (!hp_put(1, k, hp)) {
            return false;
        }
    }
    record_make('M', 0, &A);
    memset(&W, 0, sizeof W);
    W.range[0] = 1;
    W.attacks = 1;
    W.type = 0x0A;
    memset(&res, 0, sizeof res);
    return true;
}

// combat_attack_member from seed; true with the draws n.
static void am_run(uint16_t seed)
{
    brand_srand(&g_rand, seed);
    combat_attack_member(&A, &figs[1], &W, &figs[0].pos, &figs[1].pos, &res);
}

// AC-6: the chance draws, the target dead (each used weapon slot's blow takes
// figure_target_member's three picks and no more): slot 0 chance 50 at draws 50 / 51 (slot 1 chance
// 0 drawn after); slot 1 chance 0 at 0 / 1 (line 514); chance 255; attack_count 0; 3 with slot 2
// used; no kind flag.
UTEST(actions, AC_6_chance)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(am_scene("ac6", 1, 0));
        A.attack_count = 2;
        A.attacks[0].chance = 50;
        A.attacks[1].chance = 0;
        A.attacks[1].flags_a = 0;
        const Q q[1] = {{100, 50 + k, 50 + k}};
        uint16_t s = seed_q(q, 1);
        am_run(s);
        EXPECT_EQ(N(m_after(s, k == 0 ? 5 : 2)), N(g_rand.seed));
        EXPECT_EQ(N(k == 0 ? 7 : 0), N(res.animate));
    }
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(am_scene("ac6b", 1, 0));
        A.attack_count = 2;
        A.attacks[0].chance = 0;
        A.attacks[0].flags_a = 0;
        A.attacks[1].chance = 0;
        A.attacks[1].flags_a = 1;
        const Q q[2] = {ANY, {100, k, k}};
        uint16_t s = seed_q(q, 2);
        am_run(s);
        EXPECT_EQ(N(m_after(s, k == 0 ? 5 : 2)), N(g_rand.seed));
        EXPECT_EQ(N(k == 0 ? 7 : 0), N(res.animate));
    }
    ASSERT_TRUE(am_scene("ac6c", 1, 0));
    A.attacks[0].chance = 255;
    const Q q99[1] = {{100, 99, 99}};
    uint16_t s = seed_q(q99, 1);
    am_run(s);
    EXPECT_EQ(N(m_after(s, 4)), N(g_rand.seed));
    ASSERT_TRUE(am_scene("ac6d", 1, 0));
    A.attack_count = 0;
    am_run(77);
    EXPECT_EQ(N(77), N(g_rand.seed));
    EXPECT_EQ(N(0), N(res.animate));
    ASSERT_TRUE(am_scene("ac6e", 1, 0));
    A.attack_count = 3;
    A.attacks[0].chance = 0;
    A.attacks[0].flags_a = 1;
    A.attacks[1].chance = 0;
    A.attacks[1].flags_a = 1;
    A.attacks[2].chance = 100;
    A.attacks[2].flags_a = 1;
    const Q q3[2] = {{100, 1, 99}, {100, 1, 99}};
    s = seed_q(q3, 2);
    am_run(s);
    EXPECT_EQ(N(m_after(s, 6)), N(g_rand.seed));
    EXPECT_EQ(N(7), N(res.animate));
    ASSERT_TRUE(am_scene("ac6f", 1, 0));
    A.attacks[0].flags_a = 0;
    am_run(77);
    EXPECT_EQ(N(m_after(77, 1)), N(g_rand.seed));
    EXPECT_EQ(N(0), N(res.animate));
}

// AC-7: the range (line 513), range[0] 1, the target dead: (dx, dy) (1, 5), (2, 2), (2, 1), (0, 0):
// in, skipped, in, in; range[0] -1 at (0, 0): skipped; a slot of weapon | 40h out of range: no
// blow and no paralysis draw; fear (flags_c 1000h) | natural (flags_a 2) out of range: skipped
// whole; in range both (the fear's save draw 19, E0's number 17: no fear; the natural blow's
// three picks).
UTEST(actions, AC_7_range)
{
    const int dx[5] = {1, 2, 2, 0, 0};
    const int dy[5] = {5, 2, 1, 0, 0};
    const bool in[5] = {true, false, true, true, false};
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(am_scene("ac7", 1, 0));
        figs[1].pos.x = (int16_t)(5 + dx[k]);
        figs[1].pos.y = (int16_t)(5 + dy[k]);
        W.range[0] = (int16_t)(k == 4 ? -1 : 1);
        am_run(77);
        EXPECT_EQ(N(m_after(77, in[k] ? 4 : 1)), N(g_rand.seed));
        EXPECT_EQ(N(in[k] ? 7 : 0), N(res.animate));
    }
    ASSERT_TRUE(am_scene("ac7b", 1, 0));
    A.attacks[0].flags_a = 0x41;
    figs[1].pos.x = 7;
    figs[1].pos.y = 7;
    am_run(77);
    EXPECT_EQ(N(m_after(77, 1)), N(g_rand.seed));
    EXPECT_EQ(N(-1), N(dur_rec(1, 0, 0x22)));
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(am_scene("ac7c", 1, 0));
        A.attacks[0].flags_a = 2;
        A.attacks[0].flags_c = 0x1000;
        if (k == 0) {
            figs[1].pos.x = 7;
            figs[1].pos.y = 7;
        }
        CHARACTER e0 = rec_get(1, 0);
        EXPECT_EQ(N(17), N(save_model(&e0, 4)));
        const Q q[2] = {ANY, {20, 19, 19}};
        uint16_t s = seed_q(q, 2);
        am_run(s);
        EXPECT_EQ(N(m_after(s, k == 0 ? 1 : 5)), N(g_rand.seed));
        EXPECT_EQ(N(k == 0 ? 0 : 7), N(res.animate));
        EXPECT_EQ(N(-1), N(dur_rec(1, 0, 8)));
    }
}

// AC-8: the blows, each one figure_target_member pick and one roll (no damage dice) on E0 at hp
// 100: class 4 level 6 / 7 on rounds 1 and 2: 1, 1, 2, 1; class 8 and 10h level 7 round 1: 2, 2;
// 20h and 0Ch: 1, 1; 1Dh at level 7 round 1: 4; 30h there: 1; 30h at level 1 round 2: 0 and "HERO,
// IS SLOWED AND MISSES AN ATTACK." (0Fh); round 1: 1, no line; 1Dh | 30h at level 1: 1, no line.
UTEST(actions, AC_8_blows)
{
    typedef struct Row {
        uint8_t class_bits, level, c1, c2;
        int16_t round;
        int blows;
    } Row;
    const Row rows[] = {
        {4, 6, 0, 0, 1, 1},       {4, 6, 0, 0, 2, 1},    {4, 7, 0, 0, 1, 2},
        {4, 7, 0, 0, 2, 1},       {8, 7, 0, 0, 1, 2},    {0x10, 7, 0, 0, 1, 2},
        {0x20, 7, 0, 0, 1, 1},    {0x0C, 7, 0, 0, 1, 1}, {4, 7, 0x1D, 0, 1, 4},
        {4, 7, 0x30, 0, 1, 1},    {4, 1, 0x30, 0, 2, 0}, {4, 1, 0x30, 0, 1, 1},
        {4, 1, 0x1D, 0x30, 2, 1},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(am_scene("ac8", 1, 100));
        A.class_bits = rows[i].class_bits;
        A.level = rows[i].level;
        A.conditions[0].code = rows[i].c1;
        A.conditions[1].code = rows[i].c2;
        g_otc.round = rows[i].round;
        am_run(77);
        EXPECT_EQ(N(m_after(77, 1 + 2 * rows[i].blows)), N(g_rand.seed));
        bool missed = rows[i].blows == 0;
        EXPECT_EQ(N(missed ? 1 : 0), N(g_otc.msg_line));
        if (missed) {
            EXPECT_TRUE(line_is(0, "HERO, IS SLOWED AND MISSES AN ATTACK.", 0x0F));
        }
    }
}

// AC-9: the weapon's results: use 1 and 0: "SHOOTS" / "SWINGS", animate and report 7; a 3-member
// target (hp 5/5/5) whose pick is member 2 (a roll of 19, damage 1d1 + 50) killed: record first + 2
// written, HERO's xp FFFFh + xp_value 1 = 10000h (the carry), 7FFFFFFFh + 1 the wrap to 80000000h,
// 0 + 12345678h; damage 1d1 + 0 leaves it at 4: no xp; every member at hp 0: no roll, no write, the
// records unchanged, nothing left allocated.
UTEST(actions, AC_9_results)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(am_scene("ac9", 1, 0));
        W.use = (uint8_t)k;
        am_run(77);
        EXPECT_STREQ(k == 1 ? "SHOOTS" : "SWINGS", res.verb);
        EXPECT_EQ(N(7), N(res.animate));
        EXPECT_EQ(N(7), N(res.report));
    }
    const int32_t xp0[4] = {0xFFFF, 0x7FFFFFFF, 0, 0};
    const int32_t value[4] = {1, 1, 0x12345678, 1};
    const uint8_t bonus[4] = {50, 50, 50, 0};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(am_scene("ac9b", 3, 5));
        for (int m = 0; m < 3; m++) {
            CHARACTER e = rec_get(1, m);
            e.xp_value = value[k];
            ASSERT_TRUE(rec_put(1, m, &e));
        }
        W.damage_sm = (DICE){1, 1, bonus[k]};
        W.damage_l = W.damage_sm;
        A.xp = xp0[k];
        const Q q[3] = {ANY, {3, 2, 2}, {20, 19, 19}};
        uint16_t s = seed_q(q, 3);
        size_t live = mem_test_live();
        am_run(s);
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(m_after(s, 4)), N(g_rand.seed));
        CHARACTER e2 = rec_get(1, 2);
        EXPECT_EQ(N(k < 3 ? 5 - 51 : 4), N(e2.hp));
        const int32_t want[4] = {0x10000, INT32_MIN, 0x12345678, 0};
        EXPECT_EQ(N(want[k]), N(A.xp));
        EXPECT_EQ(N(5), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(5), N(rec_get(1, 1).hp));
    }
    ASSERT_TRUE(am_scene("ac9c", 3, 0));
    uint8_t before[3][REC];
    for (int m = 0; m < 3; m++) {
        CHARACTER e = rec_get(1, m);
        world_character_write(&e, before[m]);
    }
    size_t live = mem_test_live();
    am_run(77);
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(m_after(77, 1 + 9)), N(g_rand.seed));
    EXPECT_EQ(N(0), N(res.hits));
    for (int m = 0; m < 3; m++) {
        uint8_t now[REC];
        CHARACTER e = rec_get(1, m);
        world_character_write(&e, now);
        EXPECT_EQ(0, memcmp(before[m], now, REC));
    }
}

// The members' INT and WIS (abilities 1 and 2) of E<k>.
static bool mind_put(int k, uint8_t intel, uint8_t wis, int16_t hp)
{
    CHARACTER e = rec_of(1, k);
    e.abilities[1] = intel;
    e.abilities[2] = wis;
    e.hp = hp;
    return rec_put(1, k, &e);
}

// AC-10: the mind blast (flags_b 1): one member of INT + WIS 36 (need 11) at the draws 10 / 11,
// of 6 (19) at 18 / 19, of 0 (20) at 19, of 510 (-107) at 0; the stun's rand(6) 0 and 5: 1Fh for
// 2 and 7; a member at hp -10 stunned too; able 0 to 255; then a squad of 3 (36 each) with members
// 0 and 2 stunned: "2 of SQUAD E0 STUNNED!", able 3 to 1; none: "SQUAD E0, IS UNAFFECTED BY
// MIND-BLAST.!". "HERO DOES MIND BLAST." (0Fh) first.
UTEST(actions, AC_10_mind_blast)
{
    typedef struct Row {
        uint8_t intel, wis;
        int16_t hp;
        int draw, six;
        bool stunned;
    } Row;
    const Row rows[] = {
        {18, 18, 10, 10, 0, true},  {18, 18, 10, 11, 0, false}, {3, 3, 10, 18, 5, true},
        {3, 3, 10, 19, 0, false},   {0, 0, 10, 19, 5, true},    {255, 255, 10, 0, 0, false},
        {18, 18, -10, 10, 0, true},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(am_scene("ac10", 1, 10));
        A.attacks[0].flags_a = 0;
        A.attacks[0].flags_b = 1;
        ASSERT_TRUE(mind_put(0, rows[i].intel, rows[i].wis, rows[i].hp));
        if (i == 6) {
            figs[1].able = 0;
        }
        const Q q[3] = {ANY, {20, rows[i].draw, rows[i].draw}, {6, rows[i].six, rows[i].six}};
        uint16_t s = seed_q(q, 3);
        am_run(s);
        bool st = rows[i].stunned;
        EXPECT_EQ(N(m_after(s, st ? 3 : 2)), N(g_rand.seed));
        EXPECT_EQ(N(st ? rows[i].six + 2 : -1), N(dur_rec(1, 0, 0x1F)));
        EXPECT_EQ(N(i == 6 ? 255 : st ? 0 : 1), N(figs[1].able));
        EXPECT_TRUE(line_is(0, "HERO DOES MIND BLAST.", 0x0F));
        EXPECT_TRUE(line_is(1, st ? "E0 IS STUNNED!" : "E0 IS UNAFFECTED BY MIND-BLAST!", 0x0F));
    }
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(am_scene("ac10b", 3, 10));
        A.attacks[0].flags_a = 0;
        A.attacks[0].flags_b = 1;
        for (int m = 0; m < 3; m++) {
            ASSERT_TRUE(mind_put(m, 18, 18, 10));
        }
        const Q two[6] = {ANY, {20, 10, 10}, ANY, {20, 11, 11}, {20, 0, 0}, ANY};
        const Q none[4] = {ANY, {20, 19, 19}, {20, 11, 11}, {20, 15, 15}};
        uint16_t s = k == 0 ? seed_q(two, 6) : seed_q(none, 4);
        am_run(s);
        EXPECT_EQ(N(m_after(s, k == 0 ? 6 : 4)), N(g_rand.seed));
        EXPECT_EQ(N(k == 0 ? 1 : 3), N(figs[1].able));
        EXPECT_TRUE(line_is(
            1, k == 0 ? "2 of SQUAD E0 STUNNED!" : "SQUAD E0, IS UNAFFECTED BY MIND-BLAST.!",
            0x0F));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(slots_rec(1, 2, 0x1F)));
    }
}

// E<k> at class 4, level 2 (the number 16 at category 4) with a condition and immunity.
static bool disable_put(int k, uint8_t code, uint8_t duration, uint16_t immunity)
{
    CHARACTER e = rec_of(1, k);
    e.level = 2;
    e.conditions[0].code = code;
    e.conditions[0].duration = duration;
    e.immunity = immunity;
    return rec_put(1, k, &e);
}

// AC-11: paralysis (flags_a 40h, 22h for 2d4), confusion (flags_c 40h, 0Dh for 3d4) and fear
// (flags_c 1000h, 8 for 1d4) on E0 (class 4 level 2: the model's 16): the draws 15 / 16; immunity
// 4000h (the number 0) at 0; 20h (spell level 99: no zero) at 15; already paralysed (5 rounds):
// taken again, not renewed, able - 1, the line; 3 members taken at 15, 16, 0: "2 of SQUAD E0
// PARALYSED!"; one slot with all three on one member: PARALYSED, CONFUSED, AFRAID in that order.
UTEST(actions, AC_11_disable)
{
    const uint16_t fa[3] = {0x40, 0, 0};
    const uint16_t fc[3] = {0, 0x40, 0x1000};
    const uint8_t code[3] = {0x22, 0x0D, 0x08};
    const int dice[3] = {2, 3, 1};
    const char *const one[3] = {"E0 IS PARALYSED!", "E0 IS CONFUSED!", "E0 IS AFRAID!"};
    for (int kind = 0; kind < 3; kind++) {
        for (int k = 0; k < 2; k++) {
            ASSERT_TRUE(am_scene("ac11", 1, 10));
            ASSERT_TRUE(disable_put(0, 0, 0, 0));
            EXPECT_EQ(N(16), N(save_rec(1, 0, 4)));
            A.attacks[0].flags_a = fa[kind];
            A.attacks[0].flags_c = fc[kind];
            const Q q[2] = {ANY, {20, 15 + k, 15 + k}};
            uint16_t s = seed_q(q, 2);
            am_run(s);
            int rounds = 0;
            for (int d = 0; d < dice[kind]; d++) {
                rounds += q_at(s, 2 + d, 4) + 1;
            }
            EXPECT_EQ(N(m_after(s, k == 0 ? 2 + dice[kind] : 2)), N(g_rand.seed));
            EXPECT_EQ(N(k == 0 ? rounds : -1), N(dur_rec(1, 0, code[kind])));
            EXPECT_EQ(N(k == 0 ? 0 : 1), N(figs[1].able));
            EXPECT_EQ(N(k == 0 ? 1 : 0), N(g_otc.msg_line));
            if (k == 0) {
                EXPECT_TRUE(line_is(0, one[kind], 0x0F));
            }
        }
    }
    const uint8_t pre_code[3] = {0, 0x20, 0x22};
    const uint16_t pre_imm[3] = {0x4000, 0, 0};
    const int pre_draw[3] = {0, 15, 15};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(am_scene("ac11b", 1, 10));
        ASSERT_TRUE(disable_put(0, pre_code[k], 5, pre_imm[k]));
        A.attacks[0].flags_a = 0x40;
        const Q q[2] = {ANY, {20, pre_draw[k], pre_draw[k]}};
        uint16_t s = seed_q(q, 2);
        am_run(s);
        bool taken = k != 0;
        EXPECT_EQ(N(m_after(s, taken ? 4 : 2)), N(g_rand.seed));
        CHARACTER e = rec_get(1, 0);
        EXPECT_EQ(N(k == 2  ? 5
                    : taken ? q_at(s, 2, 4) + q_at(s, 3, 4) + 2
                            : -1),
                  N(dur_of(&e, 0x22)));
        EXPECT_EQ(N(k == 2 ? 1 : slots_of(&e, 0x22)), N(slots_of(&e, 0x22)));
        EXPECT_EQ(N(taken ? 0 : 1), N(figs[1].able));
        EXPECT_EQ(N(taken ? 1 : 0), N(g_otc.msg_line));
    }
    ASSERT_TRUE(am_scene("ac11c", 3, 10));
    for (int m = 0; m < 3; m++) {
        ASSERT_TRUE(disable_put(m, 0, 0, 0));
    }
    A.attacks[0].flags_a = 0x40;
    const Q q3[7] = {ANY, {20, 15, 15}, ANY, ANY, {20, 16, 16}, {20, 0, 0}, ANY};
    uint16_t s = seed_q(q3, 7);
    am_run(s);
    EXPECT_EQ(N(m_after(s, 8)), N(g_rand.seed));
    EXPECT_EQ(N(1), N(figs[1].able));
    EXPECT_TRUE(line_is(0, "2 of SQUAD E0 PARALYSED!", 0x0F));
    ASSERT_TRUE(am_scene("ac11d", 1, 10));
    ASSERT_TRUE(disable_put(0, 0, 0, 0));
    A.attacks[0].flags_a = 0x40;
    A.attacks[0].flags_c = 0x1040;
    const Q all[10] = {ANY, {20, 0, 0}, ANY, ANY, {20, 0, 0}, ANY, ANY, ANY, {20, 0, 0}, ANY};
    s = seed_q(all, 10);
    am_run(s);
    EXPECT_EQ(N(m_after(s, 10)), N(g_rand.seed));
    for (int kind = 0; kind < 3; kind++) {
        EXPECT_TRUE(line_is(kind, one[kind], 0x0F));
    }
}

// AC-12: the natural attack (flags_a 2, damage 2d6 + 3: CLAW's dice), each blow a pick, a roll of
// at least 1 and its two dice on E0 at hp 100: level 7 class 4 round 1: 1 blow (no class rule);
// 1Dh: 2; 30h on round 2: none, the slowed line; at (dx, dy) (5, 5): attacks (no range test); a
// kill (hp 5): "ATTACKS", the xp.
UTEST(actions, AC_12_natural)
{
    typedef struct Row {
        uint8_t c1;
        int16_t round;
        int far;
        int blows;
    } Row;
    const Row rows[4] = {{0, 1, 0, 1}, {0x1D, 1, 0, 2}, {0x30, 2, 0, 0}, {0, 1, 1, 1}};
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(am_scene("ac12", 1, 100));
        A.level = 7;
        A.attacks[0].flags_a = 2;
        A.attacks[0].damage = (DICE){6, 2, 3};
        A.conditions[0].code = rows[i].c1;
        g_otc.round = rows[i].round;
        if (rows[i].far != 0) {
            figs[1].pos.x = 10;
            figs[1].pos.y = 10;
        }
        const Q q[9] = {ANY, ANY, {20, 1, 19}, ANY, ANY, ANY, {20, 1, 19}, ANY, ANY};
        uint16_t s = seed_q(q, 9);
        am_run(s);
        int dealt = 0;
        for (int b = 0; b < rows[i].blows; b++) {
            dealt += q_at(s, 3 + 4 * b, 6) + q_at(s, 4 + 4 * b, 6) + 2 + 3;
        }
        EXPECT_EQ(N(m_after(s, 1 + 4 * rows[i].blows)), N(g_rand.seed));
        EXPECT_EQ(N(100 - dealt), N(rec_get(1, 0).hp));
        EXPECT_STREQ("ATTACKS", res.verb);
        if (rows[i].blows == 0) {
            EXPECT_TRUE(line_is(0, "HERO, IS SLOWED AND MISSES AN ATTACK.", 0x0F));
        }
    }
    ASSERT_TRUE(am_scene("ac12b", 1, 5));
    CHARACTER e = rec_get(1, 0);
    e.xp_value = 40;
    ASSERT_TRUE(rec_put(1, 0, &e));
    A.attacks[0].flags_a = 2;
    A.attacks[0].damage = (DICE){6, 2, 3};
    const Q q[3] = {ANY, ANY, {20, 1, 19}};
    am_run(seed_q(q, 3));
    EXPECT_STREQ("ATTACKS", res.verb);
    EXPECT_EQ(N(40), N(A.xp));
    EXPECT_TRUE(rec_get(1, 0).hp < 1);
}

// AR-1 (deck.actions' leg; CP_313 Appendix A): slot 0's weapon | 40h on E0 (class 4, level 6):
// attack_resolve's own paralysis (the number 11 at category 0, the draw 0: 22h for 99, "E0 IS
// PARALYZED.") then combat_attack_member's (14 at category 4, the draw 0: its 2d4 drawn, not
// renewed): both lines, the condition once at 99 (line 526).
UTEST(actions, AR_1_two_paralyses)
{
    ASSERT_TRUE(am_scene("ar1", 1, 100));
    CHARACTER e = rec_get(1, 0);
    e.level = 6;
    ASSERT_TRUE(rec_put(1, 0, &e));
    EXPECT_EQ(N(11), N(save_model(&e, 0)));
    EXPECT_EQ(N(14), N(save_model(&e, 4)));
    A.attacks[0].flags_a = 0x41;
    W.damage_sm = (DICE){1, 1, 0};
    W.damage_l = W.damage_sm;
    const Q q[8] = {ANY, ANY, {20, 19, 19}, ANY, {20, 0, 0}, {20, 0, 0}, ANY, ANY};
    uint16_t s = seed_q(q, 8);
    am_run(s);
    EXPECT_EQ(N(m_after(s, 8)), N(g_rand.seed));
    CHARACTER t = rec_get(1, 0);
    EXPECT_EQ(N(1), N(slots_of(&t, 0x22)));
    EXPECT_EQ(N(99), N(dur_of(&t, 0x22)));
    EXPECT_TRUE(line_any("E0 IS PARALYZED.", 0x0F));
    EXPECT_TRUE(line_any("E0 IS PARALYSED!", 0x0F));
}

// AR-3: a 3-member target with members 0 and 1 dead: the picks 0, 1, 2 (IT-2's draws), member 2
// hit (1d1 + 0 at STR 10: hp 50 to 49), members 0 and 1 unchanged, nothing left allocated.
UTEST(actions, AR_3_dead_members)
{
    ASSERT_TRUE(am_scene("ar3", 3, 0));
    ASSERT_TRUE(hp_put(1, 2, 50));
    W.damage_sm = (DICE){1, 1, 0};
    W.damage_l = W.damage_sm;
    const Q q[5] = {ANY, {3, 0, 0}, {3, 1, 1}, {3, 2, 2}, {20, 19, 19}};
    uint16_t s = seed_q(q, 5);
    size_t live = mem_test_live();
    am_run(s);
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(m_after(s, 6)), N(g_rand.seed));
    EXPECT_EQ(N(49), N(rec_get(1, 2).hp));
    EXPECT_EQ(N(0), N(rec_get(1, 0).hp));
    EXPECT_EQ(N(0), N(rec_get(1, 1).hp));
}

// ------------------------------------------------------------ AC-13, AC-14, AR-4: combat_attack

static int16_t seen_x, seen_y, seen_mode;
static int16_t seen_colors[3];

static void panel_seen(void)
{
    seen_x = g_otc.target_x;
    seen_y = g_otc.target_y;
    seen_mode = g_otc.target_mode;
    seen_colors[0] = g_gui_color_light;
    seen_colors[1] = g_gui_color_face;
    seen_colors[2] = g_gui_color_dark;
}

// HERO's record with item_ids[0] id and its block's entry 0 {id, 40h readied}.
static bool hero_weapon(int16_t id)
{
    CHARACTER h = rec_of(0, 0);
    h.item_ids[0] = id;
    blk[0][0][0] = (COMBAT_ITEM){id, 0x40, 1, 0, {{{0, 0}, 0, 0}}};
    return rec_put(0, 0, &h);
}

// AC-13: combat_attack from order_pos 1 (figure 2, HERO's at (5, 10); figure 0 ours, far): the
// SWORD (range 1) with E0 one north: the panel (target_mode 1, the cursor on E0, colours
// B0h/B7h/BFh) and Enter attacks: 1; E0 two north: the cursor stays and ESC: 0; the BOW (range 6)
// with E0 one north: the cursor on it; seven north: not (#316: on real sight over floor, out of
// range); ESC each: 0, no roll, no report, nothing left allocated.
UTEST(actions, AC_13_attack_panel)
{
    const int16_t ids[4] = {ID_SWORD, ID_SWORD, ID_BOW, ID_BOW};
    const int dist[4] = {1, 2, 1, 7};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("ac13"));
        figs[2] = figs[0];
        figs[2].pos.y = 10;
        fig_set(0, 0, 5, 1, 12, 1);
        order[1].figure = 2;
        g_otc.order_pos = 1;
        g_otc.active_pos = &figs[2].pos;
        enemy_at(1, 5, 10 - dist[k]);
        g_otc.figure_count = 3;
        ASSERT_TRUE(hp_put(1, 0, 100));
        ASSERT_TRUE(hero_weapon(ids[k]));
        seen_mode = 0;
        call_in(100, panel_seen);
        key_in(150, k == 0 ? 0x0D : 0x1B);
        brand_srand(&g_rand, 77);
        size_t live = mem_test_live();
        int16_t got = combat_attack();
        EXPECT_EQ(N(1), N(seen_mode));
        EXPECT_EQ(N(0xB0), N(seen_colors[0]));
        EXPECT_EQ(N(0xB7), N(seen_colors[1]));
        EXPECT_EQ(N(0xBF), N(seen_colors[2]));
        bool on = k == 0 || k == 2;
        EXPECT_EQ(N(5), N(seen_x));
        EXPECT_EQ(N(on ? 10 - dist[k] : 10), N(seen_y));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(got));
        if (k != 0) {
            EXPECT_EQ(N(77), N(g_rand.seed));
            EXPECT_EQ(N(live), N(mem_test_live()));
            EXPECT_EQ(N(0), N(g_otc.msg_line));
        }
        EXPECT_EQ(N(0x30), N(g_gui_color_light));
    }
}

// Our squad (figure 0: records 4-6, members 3) against E0 one north (hp 100), each member with the
// SWORD in the first member's block (entry 0, readied) and item_ids[0] 5.
static bool squad_scene(const char *leaf)
{
    if (!scene(leaf)) {
        return false;
    }
    fig_set(0, 0, 4, 3, 5, 5);
    enemy_at(1, 5, 4);
    blk[0][4][0] = (COMBAT_ITEM){ID_SWORD, 0x40, 1, 0, {{{0, 0}, 0, 0}}};
    for (int m = 0; m < 3; m++) {
        CHARACTER c = rec_of(0, 4 + m);
        c.item_ids[0] = ID_SWORD;
        c.level = 2;
        if (!rec_put(0, 4 + m, &c)) {
            return false;
        }
    }
    return hp_put(1, 0, 100);
}

// A member of the squad: hp and a condition.
static bool squad_member(int m, int16_t hp, uint8_t code)
{
    CHARACTER c = rec_get(0, 4 + m);
    c.hp = hp;
    c.conditions[0].code = code;
    c.conditions[0].duration = (uint8_t)(code != 0 ? 5 : 0);
    return rec_put(0, 4 + m, &c);
}

// AC-14: the squad of 3 (hp 5/0/5, member 2 with 22h): member 0 alone attacks (its chance, pick,
// roll 19 and damage 1d1 + 9: E0 100 to 90); the member killed by E0's fire shield (19h, the 10
// bounced) from hp 1: -9, unconscious + 1, from hp 0 + 1 with the AXE (11): -10, not; crew_levels
// 10 - level 2 = 8, alive and able - 1, "M4 YOU ARE KILLED." (0Fh); the SWORD's slot given the
// item's flags, quantity, charges and effects, its id kept; HAND (no item) leaves no slot; an order
// figure of side 1: enemy_levels - level. Every block freed.
UTEST(actions, AC_14_attack_members)
{
    ASSERT_TRUE(squad_scene("ac14"));
    ASSERT_TRUE(squad_member(0, 5, 0));
    ASSERT_TRUE(squad_member(1, 0, 0));
    ASSERT_TRUE(squad_member(2, 5, 0x22));
    key_in(150, 0x0D);
    const Q q[4] = {ANY, ANY, {20, 19, 19}, ANY};
    brand_srand(&g_rand, seed_q(q, 4));
    size_t live = mem_test_live();
    EXPECT_EQ(N(1), N(combat_attack()));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(90), N(rec_get(1, 0).hp));
    EXPECT_EQ(N(0x40), N(blk[0][4][0].flags));
    EXPECT_EQ(N(ID_SWORD), N(blk[0][4][0].id));
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(squad_scene("ac14b"));
        int16_t id = k == 1 ? ID_AXE : ID_SWORD;
        blk[0][4][0] = (COMBAT_ITEM){id, 0x40, 3, 4, {{{1, 2}, 3, 4}}};
        for (int m = 0; m < 3; m++) {
            CHARACTER c = rec_get(0, 4 + m);
            c.item_ids[0] = id;
            c.hp = m == 0 ? 1 : 0;
            ASSERT_TRUE(rec_put(0, 4 + m, &c));
        }
        CHARACTER e = rec_get(1, 0);
        e.conditions[0].code = 0x19;
        e.conditions[0].duration = 9;
        ASSERT_TRUE(rec_put(1, 0, &e));
        figs[0].unconscious = 0;
        if (k == 2) {
            figs[0].side = 0;
            order[0].figure = 0;
        }
        key_in(150, 0x0D);
        const Q qk[4] = {ANY, ANY, {20, 19, 19}, ANY};
        brand_srand(&g_rand, seed_q(qk, 4));
        EXPECT_EQ(N(1), N(combat_attack()));
        CHARACTER m0 = rec_get(0, 4);
        EXPECT_EQ(N(k == 1 ? -10 : -9), N(m0.hp));
        EXPECT_EQ(N(8), N(g_otc.crew_levels));
        EXPECT_EQ(N(2), N(figs[0].alive));
        EXPECT_EQ(N(2), N(figs[0].able));
        EXPECT_EQ(N(k == 1 ? 0 : 1), N(figs[0].unconscious));
        EXPECT_TRUE(line_any("M4 YOU ARE KILLED.", 0x0F));
        EXPECT_EQ(N(id), N(blk[0][4][0].id));
    }
    ASSERT_TRUE(squad_scene("ac14c"));
    for (int m = 0; m < 3; m++) {
        CHARACTER c = rec_get(0, 4 + m);
        c.item_ids[0] = 0;
        c.hp = m == 0 ? 5 : 0;
        ASSERT_TRUE(rec_put(0, 4 + m, &c));
    }
    blk[0][4][0] = (COMBAT_ITEM){0, 0, 0, 0, {{{0, 0}, 0, 0}}};
    key_in(150, 0x0D);
    EXPECT_EQ(N(1), N(combat_attack()));
    EXPECT_EQ(N(0), N(blk[0][4][0].id));
    EXPECT_EQ(N(0), N(blk[0][4][0].flags));
}

// AC-14b: [DR-1.0.1 #326] The DART (0Bh, its own ammunition) readied with quantity 5, member 0
// alone able: the slot given the item's values back, quantity 5.
UTEST(actions, AC_14b_attack_ends)
{
    dart_on = true;
    bool ok = squad_scene("ac14e");
    dart_on = false;
    ASSERT_TRUE(ok);
    blk[0][4][0] = (COMBAT_ITEM){ID_DART, 0x40, 5, 0, {{{0, 0}, 0, 0}}};
    for (int m = 0; m < 3; m++) {
        CHARACTER c = rec_get(0, 4 + m);
        c.item_ids[0] = ID_DART;
        c.hp = (int16_t)(m == 0 ? 5 : 0);
        ASSERT_TRUE(rec_put(0, 4 + m, &c));
    }
    key_in(150, 0x0D);
    EXPECT_EQ(N(1), N(combat_attack()));
    EXPECT_EQ(N(ID_DART), N(blk[0][4][0].id));
    EXPECT_EQ(N(5), N(blk[0][4][0].quantity));
}

// AR-4 (re-scoped: C-5): the squad of 3 with the BOW readied and ARROWS 10 in the first member's
// block (each member's count 4) shoots E0 one north: each member's combat_weapon_get(…, 1)
// spends the BOW's 2 attacks: 10 - 3 x 2 = 4 (line 512); the BOW's slot written back each time.
// [DR-1.0.1 #316] Each report now flies the projectile (CP_316 R-3): the one key comes before the
// shots, so its time stands.
UTEST(actions, AR_4_squad_arrows)
{
    ASSERT_TRUE(squad_scene("ar4"));
    blk[0][4][0] = (COMBAT_ITEM){ID_BOW, 0x40, 1, 0, {{{0, 0}, 0, 0}}};
    blk[0][4][1] = (COMBAT_ITEM){ID_ARROWS, 0, 10, 0, {{{0, 0}, 0, 0}}};
    blk[0][4][2] = (COMBAT_ITEM){ID_PLATE, 0, 1, 0, {{{0, 0}, 0, 0}}};
    blk[0][4][3] = (COMBAT_ITEM){ID_RING, 0, 1, 0, {{{0, 0}, 0, 0}}};
    for (int m = 0; m < 3; m++) {
        CHARACTER c = rec_get(0, 4 + m);
        for (int i = 0; i < 4; i++) {
            c.item_ids[i] = (int16_t)(i + 1);
        }
        ASSERT_TRUE(rec_put(0, 4 + m, &c));
    }
    key_in(150, 0x0D);
    EXPECT_EQ(N(1), N(combat_attack()));
    EXPECT_EQ(N(4), N(blk[0][4][1].quantity));
    EXPECT_EQ(N(ID_BOW), N(blk[0][4][0].id));
    EXPECT_EQ(N(0x40), N(blk[0][4][0].flags));
}

// ------------------------------------------------------------------- AC-15, AC-16: turn_undead

// The turner's figure 0 (records 4.., members, the classes and levels given) and the undead
// figure 1 one north (E0.. at level, foe_bits 1 unless named, hp 10, members n).
static bool turn_scene(const char *leaf, int turners, const uint8_t *cls, const uint8_t *lvls,
                       int undead, uint8_t level)
{
    if (!scene(leaf)) {
        return false;
    }
    fig_set(0, 0, 4, (uint8_t)turners, 5, 5);
    for (int m = 0; m < turners; m++) {
        CHARACTER c = rec_of(0, 4 + m);
        c.class_bits = cls[m];
        c.level = lvls[m];
        if (!rec_put(0, 4 + m, &c)) {
            return false;
        }
    }
    enemy_at((uint8_t)undead, 5, 4);
    for (int m = 0; m < undead; m++) {
        CHARACTER e = rec_of(1, m);
        e.level = level;
        e.foe_bits = 1;
        if (!rec_put(1, m, &e)) {
            return false;
        }
    }
    return true;
}

// AC-15: the turner: [fighter, cleric L5]: the cleric (row 5, turn 0 against level 2): turned;
// paladin L3: turns (row 1: turn 10 at the draw 19); paladin L2: "ONLY CLERICS CAN TURN UNDEAD."
// and 0, no panel; class 2: turns; class 5: the box; ESC in the panel: 1, no draw; member 0 with
// foe_bits 0: "NO EFFECT!", no draw, 1. Nothing left allocated each time.
UTEST(actions, AC_15_turner)
{
    typedef struct Row {
        int n;
        uint8_t cls[2], lvl[2];
        int16_t key;
        uint16_t foe;
        int want; // 0 the box, 1 turned, 2 no effect, 3 nothing
    } Row;
    const Row rows[] = {
        {2, {4, 1}, {5, 5}, 0x0D, 1, 1}, {1, {8, 0}, {3, 0}, 0x0D, 1, 1},
        {1, {8, 0}, {2, 0}, 0x0D, 1, 0}, {1, {2, 0}, {5, 0}, 0x0D, 1, 1},
        {1, {5, 0}, {5, 0}, 0x0D, 1, 0}, {1, {1, 0}, {5, 0}, 0x1B, 1, 3},
        {1, {1, 0}, {5, 0}, 0x0D, 0, 2},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(turn_scene("ac15", rows[i].n, rows[i].cls, rows[i].lvl, 1, 2));
        if (rows[i].foe == 0) {
            CHARACTER e = rec_get(1, 0);
            e.foe_bits = 0;
            ASSERT_TRUE(rec_put(1, 0, &e));
        }
        key_in(150, rows[i].key);
        const Q q[4] = {{20, 19, 19}, ANY, ANY, ANY};
        uint16_t s = seed_q(q, 4);
        brand_srand(&g_rand, s);
        size_t live = mem_test_live();
        int16_t got = turn_undead();
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(rows[i].want == 0 ? 0 : 1), N(got));
        EXPECT_EQ(N(rows[i].want == 0 ? 1 : 0), N(box_n));
        if (rows[i].want == 0) {
            EXPECT_STREQ("ONLY CLERICS CAN TURN UNDEAD.", box_text);
        }
        EXPECT_EQ(N(rows[i].want == 1 ? m_after(s, 4) : s), N(g_rand.seed));
        if (rows[i].want == 1) {
            EXPECT_TRUE(line_is(0, "YOU TURN THE UNDEAD.", 0x0F));
        } else if (rows[i].want == 2) {
            EXPECT_TRUE(line_is(0, "NO EFFECT!", 0x0F));
        }
    }
}

// AC-16: the tables on 3 skeletons (level 2 unless named) through the model's bytes: cleric L5
// (turn 0, destroy 99): turned, 32h for (uint8)(3d4 + round) each, one 3d4 per member; L6 against
// level 1 (destroy 0): destroyed; row 1 col 1 (turn 10) at r 9 / 10; row 9 col 4 / 5 (destroy 0 /
// 99); GD-1.0.1 PD-58: L10 against level 1: every member's own record hp -10, alive, able and
// unconscious 0, the turner's record unchanged, and after combat_figures_recount alive 0; round 250
// with 3d4 = 12: 6; row 5 against level 16 (row 6 col 1): destroyed; GD-1.0.1 RL-5: row 12 against
// level 15, 20, 21, 22, 28, 30: no effect, no effect, destroyed, no effect, destroyed, no effect.
UTEST(actions, AC_16_tables)
{
    typedef struct Row {
        uint8_t cls, lvl, target;
        int r;
        int16_t round;
    } Row;
    const Row rows[] = {
        {1, 5, 2, 0, 0},    {1, 6, 1, 0, 0},    {1, 1, 1, 9, 0},    {1, 1, 1, 10, 0},
        {1, 9, 4, 19, 0},   {1, 9, 5, 19, 0},   {1, 10, 1, 0, 0},   {1, 5, 2, 0, 250},
        {1, 5, 16, 0, 0},   {1, 12, 15, 19, 0}, {1, 12, 20, 19, 0}, {1, 12, 21, 0, 0},
        {1, 12, 22, 19, 0}, {1, 12, 28, 0, 0},  {1, 12, 30, 19, 0},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(turn_scene("ac16", 1, &rows[i].cls, &rows[i].lvl, 3, rows[i].target));
        g_otc.round = rows[i].round;
        CHARACTER turner = rec_get(0, 4);
        int idx = rows[i].lvl * 15 + rows[i].target;
        int turn = turn_bytes[idx];
        int destroy = turn_bytes[195 + idx];
        Q q[10] = {{20, rows[i].r, rows[i].r}, ANY, ANY, ANY, ANY, ANY, ANY, ANY, ANY, ANY};
        if (i == 7) {
            for (int d = 1; d <= 3; d++) {
                q[d] = (Q){4, 3, 3};
            }
        }
        uint16_t s = seed_q(q, 10);
        brand_srand(&g_rand, s);
        key_in(150, 0x0D);
        EXPECT_EQ(N(1), N(turn_undead()));
        bool destroyed = rows[i].r >= destroy;
        bool turned = !destroyed && rows[i].r >= turn;
        EXPECT_EQ(N(m_after(s, turned ? 10 : 1)), N(g_rand.seed));
        for (int m = 0; m < 3; m++) {
            CHARACTER e = rec_get(1, m);
            EXPECT_EQ(N(destroyed ? -10 : 10), N(e.hp));
            int sum = q_at(s, 1 + 3 * m, 4) + q_at(s, 2 + 3 * m, 4) + q_at(s, 3 + 3 * m, 4) + 3;
            EXPECT_EQ(N(turned ? (uint8_t)(sum + rows[i].round) : -1), N(dur_of(&e, 0x32)));
        }
        EXPECT_TRUE(line_is(0,
                            destroyed ? "YOU DESTROY THE UNDEAD!"
                            : turned  ? "YOU TURN THE UNDEAD."
                                      : "NO EFFECT!",
                            0x0F));
        EXPECT_EQ(N(destroyed ? 0 : 3), N(figs[1].alive));
        EXPECT_EQ(N(destroyed ? 0 : 3), N(figs[1].able));
        CHARACTER after = rec_get(0, 4);
        EXPECT_EQ(N(turner.hp), N(after.hp));
        if (i == 6) {
            figs[1].alive = 3;
            combat_figures_recount();
            EXPECT_EQ(N(0), N(figs[1].alive));
        }
    }
}

// ------------------------------------------------------------- AC-17, AC-18: combat_heal

// Figure 1 ours one north (records 4-6, members 3, hp given), the active a block read from figure
// 0 (HERO, class, level, identify_used).
static bool heal_scene(const char *leaf, uint8_t cls, uint8_t level, int16_t used,
                       const int16_t *hp, int n)
{
    if (!scene(leaf)) {
        return false;
    }
    CHARACTER h = rec_of(0, 0);
    h.class_bits = cls;
    h.level = level;
    h.identify_used = used;
    if (!rec_put(0, 0, &h)) {
        return false;
    }
    (void)combat_active_read(&g_otc, &figs[0]);
    fig_set(1, 0, 4, (uint8_t)n, 5, 4);
    g_otc.figure_count = 2;
    for (int m = 0; m < n; m++) {
        CHARACTER c = rec_of(0, 4 + m);
        c.hp = hp[m];
        c.hp_max = 10;
        if (!rec_put(0, 4 + m, &c)) {
            return false;
        }
    }
    return true;
}

static char confirm_text[64];

static void confirm_seen(void) { snprintf(confirm_text, sizeof confirm_text, "%s", g_sprintf_buf); }

// The confirm box's literal text (gui_confirm_box draws it; no g_sprintf_buf).
static void lay_seen(void)
{
    snprintf(confirm_text, sizeof confirm_text, "%s",
             text_seen("LAY ON HANDS?") ? "LAY ON HANDS?" : "");
}

// AC-17: ESC: 0, nothing; HERO (class 4) on the squad (hp 5, -10, 0): 33h for 0 on all three (no
// hp test), "YOU RENDER AID." (0Fh), 1, nothing left allocated; a paladin with identify_used 2:
// plain aid, no box; 1 answering No: "LAY ON HANDS?" then plain aid; -1 answering No: the box.
UTEST(actions, AC_17_heal)
{
    const int16_t hp[3] = {5, -10, 0};
    ASSERT_TRUE(heal_scene("ac17", 4, 1, 0, hp, 3));
    key_in(150, 0x1B);
    EXPECT_EQ(N(0), N(combat_heal()));
    EXPECT_EQ(N(-1), N(dur_rec(0, 4, 0x33)));
    // [DR-1.0.1 #326] Plain aid reaches the target's members only: record 3, before them, kept.
    ASSERT_TRUE(heal_scene("ac17c", 4, 1, 0, hp, 3));
    key_in(150, 0x0D);
    EXPECT_EQ(N(1), N(combat_heal()));
    EXPECT_EQ(N(-1), N(dur_rec(0, 3, 0x33)));
    EXPECT_EQ(N(0), N(dur_rec(0, 4, 0x33)));
    const uint8_t cls[4] = {4, 8, 8, 8};
    const int16_t used[4] = {0, 2, 1, -1};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(heal_scene("ac17b", cls[k], 4, used[k], hp, 3));
        confirm_text[0] = '\0';
        key_in(150, 0x0D);
        call_in(250, lay_seen);
        key_in(300, 0x1B);
        size_t live = mem_test_live();
        EXPECT_EQ(N(1), N(combat_heal()));
        EXPECT_EQ(N(live), N(mem_test_live()));
        for (int m = 0; m < 3; m++) {
            CHARACTER c = rec_get(0, 4 + m);
            EXPECT_EQ(N(0), N(dur_of(&c, 0x33)));
            EXPECT_EQ(N(hp[m]), N(c.hp));
        }
        EXPECT_TRUE(line_is(0, "YOU RENDER AID.", 0x0F));
        EXPECT_STREQ(k >= 2 ? "LAY ON HANDS?" : "", confirm_text);
    }
}

// The paladin's gas: his BOARD.CRW record hp - 4 after the active's read.
static void gas_on_paladin(void)
{
    CHARACTER h = rec_get(0, 0);
    h.hp = (int16_t)(h.hp - 4);
    (void)rec_put(0, 0, &h);
}

// AC-18: LAY ON HANDS (Yes), the paladin at level 4 with identify_used 0: 1 in his record; the
// members at hp -10, -9, -3, 5, 0 (hp_max 10): -10 untouched (no 33h), -1, 5 (alive, able + 1,
// unconscious - 1), 10 (capped), 8 (counted too); "YOU RENDER AID AND LAY ON HANDS."; level 255:
// capped; GD-1.0.1 PD-59: his record given hp - 4 after the read keeps it beside identify_used 1;
// untouched: the original's bytes; the buffer's ac_bonus 50 set after the read is stored (line
// 503); healing his own figure heals from the merged hp.
UTEST(actions, AC_18_lay_on_hands)
{
    const int16_t hp[5] = {-10, -9, -3, 5, 0};
    const int16_t want[5] = {-10, -1, 5, 10, 8};
    ASSERT_TRUE(heal_scene("ac18", 8, 4, 0, hp, 5));
    figs[1].alive = 1;
    figs[1].able = 1;
    figs[1].unconscious = 3;
    key_in(150, 0x0D);
    key_in(300, 0x0D);
    EXPECT_EQ(N(1), N(combat_heal()));
    for (int m = 0; m < 5; m++) {
        CHARACTER c = rec_get(0, 4 + m);
        EXPECT_EQ(N(want[m]), N(c.hp));
        EXPECT_EQ(N(m == 0 ? -1 : 0), N(dur_of(&c, 0x33)));
    }
    EXPECT_EQ(N(3), N(figs[1].alive));
    EXPECT_EQ(N(3), N(figs[1].able));
    EXPECT_EQ(N(1), N(figs[1].unconscious));
    EXPECT_EQ(N(1), N(rec_get(0, 0).identify_used));
    EXPECT_TRUE(line_is(0, "YOU RENDER AID AND LAY ON HANDS.", 0x0F));
    // [DR-1.0.1 #326] hp -8, -7, 0 at level 4 (+ 8): 0 is not up; 1 and 8 are (alive and able + 2,
    // unconscious - 2).
    const int16_t hp3[3] = {-8, -7, 0};
    ASSERT_TRUE(heal_scene("ac18e", 8, 4, 0, hp3, 3));
    figs[1].alive = 0;
    figs[1].able = 0;
    figs[1].unconscious = 3;
    key_in(150, 0x0D);
    key_in(300, 0x0D);
    EXPECT_EQ(N(1), N(combat_heal()));
    EXPECT_EQ(N(0), N(rec_get(0, 4).hp));
    EXPECT_EQ(N(1), N(rec_get(0, 5).hp));
    EXPECT_EQ(N(2), N(figs[1].alive));
    EXPECT_EQ(N(2), N(figs[1].able));
    EXPECT_EQ(N(1), N(figs[1].unconscious));
    ASSERT_TRUE(heal_scene("ac18b", 8, 255, 0, hp, 5));
    key_in(150, 0x0D);
    key_in(300, 0x0D);
    EXPECT_EQ(N(1), N(combat_heal()));
    EXPECT_EQ(N(10), N(rec_get(0, 5).hp));
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(heal_scene("ac18c", 8, 4, 0, hp, 1));
        if (k == 0) {
            gas_on_paladin();
        }
        if (k == 2) {
            g_otc.active->ac_bonus = 50;
        }
        key_in(150, 0x0D);
        key_in(300, 0x0D);
        EXPECT_EQ(N(1), N(combat_heal()));
        CHARACTER h = rec_get(0, 0);
        EXPECT_EQ(N(1), N(h.identify_used));
        EXPECT_EQ(N(k == 0 ? 6 : 10), N(h.hp));
        EXPECT_EQ(N(k == 2 ? 50 : 0), N(h.ac_bonus));
    }
    ASSERT_TRUE(heal_scene("ac18d", 8, 4, 0, hp, 1));
    figs[1].pos.x = 1;
    figs[1].pos.y = 12;
    CHARACTER h = rec_get(0, 0);
    h.hp = 2;
    h.hp_max = 60;
    ASSERT_TRUE(rec_put(0, 0, &h));
    (void)combat_active_read(&g_otc, &figs[0]);
    gas_on_paladin();
    key_in(150, 0x35);
    key_in(300, 0x0D);
    EXPECT_EQ(N(1), N(combat_heal()));
    EXPECT_EQ(N(-2 + 8), N(rec_get(0, 0).hp));
}

// ------------------------------------------------------------- AC-19: walk_render_aid

// AC-19: crew_count 5: hp 0, -9, 1 (33h), -10 (33h), -5: add, add, cleared, cleared, add; a record
// with 33h for 3 at hp -2: kept at 3; one with all 10 slots taken at hp -1: unchanged; record 5,
// past the count, untouched; "AID IS RENDERED UNTO ALL YOUR CREW." (0Fh).
UTEST(actions, AC_19_walk_aid)
{
    ASSERT_TRUE(scene("ac19"));
    g_otc.crew_count = 5;
    const int16_t hp[6] = {0, -9, 1, -10, -5, -1};
    for (int k = 0; k < 6; k++) {
        CHARACTER c = rec_of(0, k);
        c.hp = hp[k];
        if (k == 2 || k == 3) {
            c.conditions[4].code = 0x33;
        }
        ASSERT_TRUE(rec_put(0, k, &c));
    }
    walk_render_aid();
    const int want[6] = {0, 0, -1, -1, 0, -1};
    for (int k = 0; k < 6; k++) {
        EXPECT_EQ(N(want[k]), N(dur_rec(0, k, 0x33)));
    }
    EXPECT_TRUE(line_is(0, "AID IS RENDERED UNTO ALL YOUR CREW.", 0x0F));
    ASSERT_TRUE(scene("ac19b"));
    g_otc.crew_count = 2;
    CHARACTER c = rec_of(0, 0);
    c.hp = -2;
    c.conditions[3].code = 0x33;
    c.conditions[3].duration = 3;
    ASSERT_TRUE(rec_put(0, 0, &c));
    CHARACTER d = rec_of(0, 1);
    d.hp = -1;
    for (int i = 0; i < 10; i++) {
        d.conditions[i].code = (uint8_t)(0x40 + i);
    }
    ASSERT_TRUE(rec_put(0, 1, &d));
    walk_render_aid();
    EXPECT_EQ(N(3), N(dur_rec(0, 0, 0x33)));
    EXPECT_EQ(N(-1), N(dur_rec(0, 1, 0x33)));
}

// --------------------------------------------------------------- AC-20-AC-23: VIEW and QUICK

static int16_t sheet_colors[3];
static bool squad_box_seen;

static void sheet_seen(void)
{
    sheet_colors[0] = g_gui_color_light;
    sheet_colors[1] = g_gui_color_face;
    sheet_colors[2] = g_gui_color_dark;
}

static void squad_seen(void) { squad_box_seen = text_seen("SQUAD STATUS"); }

// DEFAULT.PIM's record (m, s) through the file.
static ITEM pim_get(int m, int s)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", current);
    size_t n = 0;
    uint8_t *b = host_load_file(path, &n);
    ITEM it;
    memset(&it, 0, sizeof it);
    size_t at = (size_t)(m * SLOTS + s) * ITEM_SIZE;
    if (b != NULL && n >= at + ITEM_SIZE) {
        world_item_read(b + at, &it);
    }
    free(b);
    return it;
}

// The view's scene: the sheet's files; DEFAULT.PIM's default records with officer 2 (id 3)
// holding [0] SWORD, [2] BOW, [3] ARROWS q 20 and the rest 0; figure 1 ours one north (record 2,
// id 3, members 1); HERO's record id 1; officer 2's block: SWORD {40h, q 1, charges 3, effect 7},
// BOW {41h, q 2, charges 4, effect 8}, ARROWS {0, q 12, charges 0, effect 9}.
static bool view_scene(const char *leaf)
{
    if (!scene(leaf) || !sheet_files()) {
        return false;
    }
    pim_default();
    for (int s = 0; s < SLOTS; s++) {
        memset(&pim[2][s], 0, sizeof pim[2][s]);
    }
    item_model(ID_SWORD, &pim[2][0]);
    item_model(ID_BOW, &pim[2][2]);
    item_model(ID_ARROWS, &pim[2][3]);
    pim[2][3].quantity = 20;
    if (!pim_save()) {
        return false;
    }
    CHARACTER h = rec_of(0, 0);
    h.id = 1;
    CHARACTER o = rec_of(0, 2);
    o.id = 3;
    if (!rec_put(0, 0, &h) || !rec_put(0, 2, &o)) {
        return false;
    }
    (void)combat_active_read(&g_otc, &figs[0]);
    fig_set(1, 0, 2, 1, 5, 4);
    g_otc.figure_count = 2;
    blk[0][2][0] = (COMBAT_ITEM){ID_SWORD, 0x40, 1, 3, {{{0, 0}, 7, 0}}};
    blk[0][2][1] = (COMBAT_ITEM){ID_BOW, 0x41, 2, 4, {{{0, 0}, 8, 0}}};
    blk[0][2][2] = (COMBAT_ITEM){ID_ARROWS, 0, 12, 0, {{{0, 0}, 9, 0}}};
    return true;
}

// The record took the entry's id, flags, quantity, charges and effects.
static bool took(const ITEM *it, const COMBAT_ITEM *e)
{
    return it->id == e->id && it->flags == e->flags && it->quantity == e->quantity &&
           it->charges == e->charges && it->effects[0].effect == e->effects[0].effect;
}

static bool took_pim(int m, int s, const COMBAT_ITEM *e)
{
    ITEM it = pim_get(m, s);
    return took(&it, e);
}

// AC-20: VIEW (mode 0) on officer 2 (id 3), '8' then Enter in the panel, the sheet's EXIT clicked
// at (B5h + 94 + 20, 102 + 7): pass 1 wrote the three entries into slots 0, 2, 3 (slot 1 and the
// other officers' records unchanged); the sheet at (B5h, 0) in B0h/B7h/BFh, 30h/34h/3Dh after; pass
// 2 the entries refilled in order; the target panel again until ESC. Then ITEMS, DROP of the first
// row and Yes: the block closes up, entry 2 keeps its old bytes; an entry of id 0 at [0] empties
// slot 0. GD-1.0.1 PD-89's officer side: the last officer (first 9, id 10, members 1): the sheet
// and both passes on DEFAULT.PIM's last 16 records only (GD-1.0.1 AC-30).
UTEST(actions, AC_20_view_officer)
{
    ASSERT_TRUE(view_scene("ac20"));
    COMBAT_ITEM e[3];
    memcpy(e, blk[0][2], sizeof e);
    memset(sheet_colors, 0, sizeof sheet_colors);
    key_in(150, '8');
    key_in(300, 0x0D);
    call_in(450, sheet_seen);
    mouse_in(500, 3, 0xB5 + 94 + 20, 102 + 7);
    mouse_in(550, 2, 0xB5 + 94 + 20, 102 + 7);
    key_in(800, 0x1B);
    size_t live = mem_test_live();
    combat_view_control(0);
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(0xB0), N(sheet_colors[0]));
    EXPECT_EQ(N(0xB7), N(sheet_colors[1]));
    EXPECT_EQ(N(0xBF), N(sheet_colors[2]));
    EXPECT_EQ(N(0x30), N(g_gui_color_light));
    ITEM r0 = pim_get(2, 0);
    ITEM r1 = pim_get(2, 1);
    ITEM r2 = pim_get(2, 2);
    ITEM r3 = pim_get(2, 3);
    EXPECT_TRUE(took(&r0, &e[0]));
    EXPECT_EQ(N(0), N(r1.id));
    EXPECT_TRUE(took(&r2, &e[1]));
    EXPECT_TRUE(took(&r3, &e[2]));
    for (int m = 0; m < OFFICERS; m++) {
        if (m == 2) {
            continue;
        }
        for (int s = 0; s < SLOTS; s++) {
            EXPECT_EQ(N(100 + m * SLOTS + s), N(pim_get(m, s).id));
        }
    }
    EXPECT_EQ(0, memcmp(e, blk[0][2], sizeof e));

    ASSERT_TRUE(view_scene("ac20b"));
    memcpy(e, blk[0][2], sizeof e);
    key_in(150, '8');
    key_in(300, 0x0D);
    key_in(450, 'I');
    key_in(600, 'D');
    key_in(750, 0x0D);
    key_in(900, 0x1B);
    key_in(1050, 0x1B);
    key_in(1200, 0x1B);
    combat_view_control(0);
    EXPECT_EQ(N(0), N(pim_get(2, 0).id));
    EXPECT_EQ(N(e[1].id), N(blk[0][2][0].id));
    EXPECT_EQ(N(e[1].flags), N(blk[0][2][0].flags));
    EXPECT_EQ(N(e[2].id), N(blk[0][2][1].id));
    EXPECT_EQ(0, memcmp(&e[2], &blk[0][2][2], sizeof e[2]));

    ASSERT_TRUE(view_scene("ac20c"));
    blk[0][2][0].id = 0;
    key_in(150, '8');
    key_in(300, 0x0D);
    key_in(450, 0x1B);
    key_in(600, 0x1B);
    combat_view_control(0);
    EXPECT_EQ(N(0), N(pim_get(2, 0).id));
    EXPECT_EQ(N(ID_BOW), N(blk[0][2][0].id));
    EXPECT_EQ(N(ID_ARROWS), N(blk[0][2][1].id));

    ASSERT_TRUE(view_scene("ac20d"));
    CHARACTER last = rec_of(0, 9);
    last.id = 10;
    ASSERT_TRUE(rec_put(0, 9, &last));
    fig_set(1, 0, 9, 1, 5, 4);
    blk[0][9][0] = (COMBAT_ITEM){ID_SWORD, 0x40, 1, 3, {{{0, 0}, 7, 0}}};
    memset(sheet_colors, 0, sizeof sheet_colors);
    key_in(150, '8');
    key_in(300, 0x0D);
    call_in(450, sheet_seen);
    key_in(500, 'X');
    key_in(700, 0x1B);
    combat_view_control(0);
    EXPECT_EQ(N(0xB0), N(sheet_colors[0]));
    EXPECT_TRUE(took_pim(9, 0, &blk[0][9][0]));
    for (int m = 0; m < 9; m++) {
        for (int s = 0; s < SLOTS; s++) {
            EXPECT_EQ(N(m == 2 ? pim[2][s].id : 100 + m * SLOTS + s), N(pim_get(m, s).id));
        }
    }
}

// AC-21: VIEW on the active officer (HERO, flags 18h) with 3 moves spent: combat_turn_begin gives
// the moves back (line 516); on another officer (0Ch): the moves stay; ITMLOOK's READY in each
// ('R' on the readied first row): unreadied under 18h (its flags 0 in the block after pass 2),
// disabled under 0Ch (40h kept).
UTEST(actions, AC_21_view_flags)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(view_scene("ac21"));
        blk[0][0][0] = (COMBAT_ITEM){ID_SWORD, 0x40, 1, 3, {{{0, 0}, 7, 0}}};
        pim[0][0] = pim[2][0];
        for (int s = 1; s < SLOTS; s++) {
            memset(&pim[0][s], 0, sizeof pim[0][s]);
        }
        ASSERT_TRUE(pim_save());
        g_otc.moves = 2;
        if (k == 1) {
            key_in(150, '8');
        }
        key_in(300, 0x0D);
        key_in(450, 'I');
        key_in(600, 'R');
        key_in(750, 0x1B);
        key_in(900, 0x1B);
        key_in(1050, 0x1B);
        combat_view_control(0);
        EXPECT_EQ(N(k == 0 ? 5 : 2), N(g_otc.moves));
        COMBAT_ITEM *first = k == 0 ? &blk[0][0][0] : &blk[0][2][0];
        EXPECT_EQ(N(k == 0 ? 0 : 0x40), N(first->flags));
    }
}

// AC-22: VIEW on our 3-sailor squad (first 10, members 3): "SQUAD STATUS" (ESC closes), DEFAULT.PIM
// unchanged; on E0's figure: enemy_figure_info's box "1 E0"; GD-1.0.1 PD-89's squad side: a lone
// sailor (members 1, first = officer_count, id 0) from HERO's turn: the squad box, DEFAULT.PIM and
// his block unchanged, no sheet, HERO's moves kept; the lone sailor as the active figure with 1
// move spent: the same, his moves as spent; a 2-member figure at first 8: the squad box; mode 1:
// the panel in mode 0, nothing else, until ESC (GD-1.0.1 AC-30).
UTEST(actions, AC_22_view_squads)
{
    typedef struct Row {
        uint8_t side, first, members;
        bool active;
    } Row;
    const Row rows[4] = {{0, 10, 3, false}, {0, 10, 1, false}, {0, 10, 1, true}, {0, 8, 2, false}};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(view_scene("ac22"));
        g_otc.crew_count = LISTS;
        fig_set(1, rows[k].side, rows[k].first, rows[k].members, 5, 4);
        blk[0][rows[k].first][0] = (COMBAT_ITEM){ID_SWORD, 0x40, 1, 3, {{{0, 0}, 7, 0}}};
        COMBAT_ITEM before = blk[0][rows[k].first][0];
        uint8_t pim_before[sizeof pim_bytes];
        memcpy(pim_before, pim_bytes, sizeof pim_bytes);
        if (rows[k].active) {
            order[0].figure = 1;
            g_otc.active_pos = &figs[1].pos;
            g_otc.officer_count = 10;
            (void)combat_active_read(&g_otc, &figs[1]);
            g_otc.moves = 4;
        } else {
            key_in(150, '8');
            g_otc.moves = 3;
        }
        squad_box_seen = false;
        key_in(300, 0x0D);
        call_in(450, squad_seen);
        key_in(500, 0x1B);
        key_in(700, 0x1B);
        combat_view_control(0);
        EXPECT_TRUE(squad_box_seen);
        EXPECT_EQ(N(0), N(box_n));
        EXPECT_EQ(N(rows[k].active ? 4 : 3), N(g_otc.moves));
        EXPECT_EQ(0, memcmp(&before, &blk[0][rows[k].first][0], sizeof before));
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/DEFAULT.PIM", current);
        size_t n = 0;
        uint8_t *b = host_load_file(path, &n);
        ASSERT_TRUE(b != NULL);
        EXPECT_EQ(N(sizeof pim_bytes), N(n));
        EXPECT_EQ(0, memcmp(pim_before, b, sizeof pim_bytes));
        free(b);
    }
    ASSERT_TRUE(view_scene("ac22e"));
    fig_set(1, 1, 0, 1, 5, 4);
    key_in(150, '8');
    key_in(300, 0x0D);
    key_in(450, 0x0D);
    key_in(600, 0x1B);
    combat_view_control(0);
    EXPECT_EQ(N(1), N(box_n));
    EXPECT_STREQ("1 E0", box_text);
    ASSERT_TRUE(view_scene("ac22m"));
    seen_mode = 0;
    key_in(150, 0x0D);
    call_in(250, panel_seen);
    key_in(300, 0x1B);
    combat_view_control(1);
    EXPECT_EQ(N(1), N(seen_mode));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_EQ(N(0x0B0), N(seen_colors[0]));
}

static int16_t quick_colors[3];

static void quick_seen(void)
{
    confirm_seen();
    quick_colors[0] = g_gui_color_light;
    quick_colors[1] = g_gui_color_face;
    quick_colors[2] = g_gui_color_dark;
}

// AC-23: QUICK (mode 2) on HERO's figure: ai 0 Yes: "MAKE HERO UNDER COMPUTER CONTROL." (B0h
// colours), ai 1 written and the active re-read (ai 1); No: unchanged; ai 1 Yes: "YOUR", 0; ai 3
// Yes: "YOUR", 0; a 3-member squad Yes: all three; E0's figure: no box. Colours 30h/34h/3Dh after;
// nothing left allocated.
UTEST(actions, AC_23_quick)
{
    const uint8_t ai[5] = {0, 0, 1, 3, 0};
    const int16_t answer[5] = {0x0D, 0x1B, 0x0D, 0x0D, 0x0D};
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(scene("ac23"));
        uint8_t n = (uint8_t)(k == 4 ? 3 : 1);
        fig_set(0, 0, 0, n, 5, 5);
        for (int m = 0; m < n; m++) {
            CHARACTER c = rec_of(0, m);
            c.ai = ai[k];
            ASSERT_TRUE(rec_put(0, m, &c));
        }
        (void)combat_active_read(&g_otc, &figs[0]);
        confirm_text[0] = '\0';
        key_in(150, 0x0D);
        call_in(250, quick_seen);
        key_in(300, answer[k]);
        key_in(450, 0x1B);
        size_t live = mem_test_live();
        combat_view_control(2);
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_STREQ(ai[k] == 0 ? "MAKE HERO UNDER COMPUTER CONTROL."
                                : "MAKE HERO UNDER YOUR CONTROL.",
                     confirm_text);
        EXPECT_EQ(N(0xB0), N(quick_colors[0]));
        EXPECT_EQ(N(0xB7), N(quick_colors[1]));
        EXPECT_EQ(N(0xBF), N(quick_colors[2]));
        uint8_t want = answer[k] == 0x1B ? ai[k] : (uint8_t)(ai[k] == 0 ? 1 : 0);
        for (int m = 0; m < n; m++) {
            EXPECT_EQ(N(want), N(rec_get(0, m).ai));
        }
        EXPECT_EQ(N(want), N(g_otc.active->ai));
        EXPECT_EQ(N(0x30), N(g_gui_color_light));
        EXPECT_EQ(N(0x34), N(g_gui_color_face));
        EXPECT_EQ(N(0x3D), N(g_gui_color_dark));
    }
    ASSERT_TRUE(scene("ac23e"));
    enemy_at(1, 5, 4);
    confirm_text[0] = '\0';
    key_in(150, '8');
    key_in(300, 0x0D);
    call_in(400, confirm_seen);
    key_in(450, 0x1B);
    combat_view_control(2);
    EXPECT_STREQ("", confirm_text);
    EXPECT_EQ(N(0), N(box_n));
}

// ------------------------------------------------------------------ AC-24-AC-26: item_use

// [DR-1.0.1 #317] HERO's pack for the real chooser (CP_317 §4): item_ids[k] and his block's entry
// k {ids[k], flags 0, quantity 1}, the record written and read back into the active.
static bool pack(const int16_t *ids, int n)
{
    CHARACTER h = rec_get(0, 0);
    for (int k = 0; k < n; k++) {
        h.item_ids[k] = ids[k];
        blk[0][0][k] = (COMBAT_ITEM){ids[k], 0, 1, 0, {{{0, 0}, 0, 0}}};
    }
    if (!rec_put(0, 0, &h)) {
        return false;
    }
    (void)combat_active_read(&g_otc, &figs[0]);
    return true;
}

// The POTION's 2d4 + 2 on seed s's first two draws (dice_roll: sides x draw / 8000h + 1 each).
static int heal_model(uint16_t s) { return q_at(s, 0, 4) + 1 + q_at(s, 1, 4) + 1 + 2; }

// AC-24: item_use through the real chooser (#317): no ids: "YOU HAVE NO USABLE ITEMS." (B0h), 0,
// no draw, the colours untouched; the WAND listed and CANCEL ('C'): result 1, the panel redrawn
// (30h); ESC: 1Bh, the same; a right click: 1, the same; the entry untouched and nothing left
// allocated each time. OK on the WAND (use 8, range 6), then ESC at the target: 0, E0 not slowed,
// the entry untouched; Enter on E0 one north, sound off and on: SLOW's 30h on E0 for HERO's level
// + 3, "E0 IS SLOWED.", the entry given the record's id, flags, quantity, charges and effects (the
// slot's flags 80h after its run), the target freed, 1; OK on the POTION (use 4, range 0): the own
// figure at once (mode 3), HERO healed by the model's 2d4 + 2 (#314's hook on item_effects_apply
// gives way to the real effects: CP_317 D-15). [DR-1.0.1 #376] US-1, US-2 (CP_376 §4): the sound
// on, no sound where no item is used (the four rows of the first loop, ESC at the target); sound
// 26 at the WAND's and the POTION's use, before their effects, which make none; the WAND with the
// sound off none.
UTEST(actions, AC_24_use)
{
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("ac24"));
        if (k > 0) {
            const int16_t ids[1] = {ID_WAND};
            ASSERT_TRUE(pack(ids, 1));
        }
        if (k == 0) {
            key_in(100, 0x1B); // the box's answer
        } else if (k == 1) {
            key_in(100, 'C');
        } else if (k == 2) {
            key_in(100, 0x1B);
        } else if (k == 3) {
            mouse_in(100, 4, 20, 20);
        }
        brand_srand(&g_rand, 77);
        int16_t light = g_gui_color_light;
        size_t live = mem_test_live();
        g_prefs.sound = 1; // [DR-1.0.1 #376] US-2
        EXPECT_EQ(N(0), N(item_use()));
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] US-2
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(77), N(g_rand.seed));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(box_n));
        if (k == 0) {
            EXPECT_STREQ("YOU HAVE NO USABLE ITEMS.", box_text);
        }
        EXPECT_EQ(N(k == 0 ? light : 0x30), N(g_gui_color_light));
        EXPECT_EQ(N(k == 0 ? 0 : 1), N(blk[0][0][0].quantity));
    }
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("ac24b"));
        enemy_at(1, 5, 4);
        const int16_t ids[1] = {k == 3 ? ID_POTION : ID_WAND};
        ASSERT_TRUE(pack(ids, 1));
        g_prefs.sound = (uint8_t)(k == 1 ? 0 : 1); // [DR-1.0.1 #376] US-1
        key_in(100, 'O');
        if (k < 3) {
            key_in(250, k == 0 ? 0x1B : 0x0D);
        }
        const uint16_t s = 77;
        brand_srand(&g_rand, s);
        size_t live = mem_test_live();
        int16_t got = item_use();
        EXPECT_STREQ(k >= 2 ? "sound 26" : "", rec_text()); // [DR-1.0.1 #376] US-1
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(k == 0 ? 0 : 1), N(got));
        EXPECT_EQ(N(k == 1 || k == 2 ? 4 : -1), N(dur_rec(1, 0, 0x30)));
        ITEM rec;
        item_model(ids[0], &rec);
        const COMBAT_ITEM *e = &blk[0][0][0];
        if (k != 0) {
            EXPECT_EQ(N(rec.id), N(e->id));
            EXPECT_EQ(N(rec.flags), N(e->flags));
            EXPECT_EQ(N(rec.quantity), N(e->quantity));
            EXPECT_EQ(N(rec.charges), N(e->charges));
            EXPECT_EQ(N(rec.effects[0].effect), N(e->effects[0].effect));
            EXPECT_EQ(N(0x80), N(e->effects[0].flags));
        } else {
            EXPECT_EQ(N(0), N(e->flags));
            EXPECT_EQ(N(1), N(e->quantity));
            EXPECT_EQ(N(0), N(e->effects[0].effect));
        }
        if (k == 1 || k == 2) {
            EXPECT_TRUE(line_any("E0 IS SLOWED.", 0x0F));
        }
        EXPECT_EQ(N(k == 3 ? 10 + heal_model(s) : 10), N(rec_get(0, 0).hp));
    }
}

// AC-25: GD-1.0.1 PD-39 through the real chooser (#317; TA-1.0.1.10 §4.7 amended, AD-20; GD-1.0.1
// AC-31), a dwarf (race 5, ai 0) at the failing draw 19 and the draw 20 after it: no ids: "THE
// FAILS TO WORK." and the panel / "YOU HAVE NO USABLE ITEMS."; OK on the WAND (flags 1): "THE WAND
// OF X FAILS TO WORK." / no box (the target ESC); ESC after a scan whose last item is the RING:
// "THE FAILS TO WORK." / no box (1Bh: the panel); OK on the RING (flags 0): "THE RING FAILS TO
// WORK."; a last scanned SWORD (0Ah) or PLATE (9), then ESC: no draw, no box; race 4: no draw; ai
// 1: the draw, no box; the colours untouched after the "NO USABLE ITEMS" box, 30h after the panel
// (-1: not asserted); each run twice alike.
UTEST(actions, AC_25_dwarf)
{
    typedef struct Row {
        int n;
        int16_t ids[2];
        int16_t key;
        int draw;
        uint8_t race, ai;
        bool drawn;
        int light;
        const char *box;
    } Row;
    const Row rows[] = {
        {0, {0, 0}, 0, 19, 5, 0, true, 0x30, "THE  FAILS TO WORK."},
        {0, {0, 0}, 0, 20, 5, 0, true, 0, "YOU HAVE NO USABLE ITEMS."},
        {1, {ID_WAND, 0}, 'O', 19, 5, 0, true, 0x30, "THE WAND OF X FAILS TO WORK."},
        {1, {ID_WAND, 0}, 'O', 20, 5, 0, true, -1, ""},
        {2, {ID_WAND, ID_RING}, 0x1B, 19, 5, 0, true, 0x30, "THE  FAILS TO WORK."},
        {2, {ID_WAND, ID_RING}, 0x1B, 20, 5, 0, true, 0x30, ""},
        {1, {ID_RING, 0}, 'O', 19, 5, 0, true, 0x30, "THE RING FAILS TO WORK."},
        {2, {ID_WAND, ID_SWORD}, 0x1B, 19, 5, 0, false, 0x30, ""},
        {2, {ID_WAND, ID_PLATE}, 0x1B, 19, 5, 0, false, 0x30, ""},
        {0, {0, 0}, 0, 19, 4, 0, false, 0, "YOU HAVE NO USABLE ITEMS."},
        {1, {ID_WAND, 0}, 'O', 19, 5, 1, true, 0x30, ""},
    };
    for (int run = 0; run < 2; run++) {
        for (size_t i = 0; i < COUNT(rows); i++) {
            const Row *r = &rows[i];
            ASSERT_TRUE(scene("ac25"));
            enemy_at(1, 5, 4);
            ASSERT_TRUE(pack(r->ids, r->n));
            g_otc.active->race = r->race;
            g_otc.active->ai = r->ai;
            if (r->key != 0) {
                key_in(100, r->key);
            }
            key_in(250, 0x1B);
            const Q q[1] = {{100, r->draw, r->draw}};
            uint16_t s = seed_q(q, 1);
            brand_srand(&g_rand, s);
            int16_t light = g_gui_color_light;
            EXPECT_EQ(N(0), N(item_use()));
            EXPECT_EQ(N(r->drawn ? m_after(s, 1) : s), N(g_rand.seed));
            EXPECT_EQ(N(r->box[0] != '\0' ? 1 : 0), N(box_n));
            EXPECT_STREQ(r->box, box_text);
            if (r->light >= 0) {
                EXPECT_EQ(N(r->light == 0 ? light : r->light), N(g_gui_color_light));
            }
        }
    }
}

// AC-26: GD-1.0.1 PD-59 at item_use with the real POTION (#317; CP_314 UA-2): OK, the own figure at
// once, 2d4 + 2 through figure_hp_adjust into HERO's BOARD.CRW record: the healed hp kept by the
// write after item_effects_apply (a whole-record write would restore 10); his record given hp - 4
// before USE (the gas): kept by the write before it, then healed from 6; the buffer's ac_bonus 50
// set after the read: written (line 503).
UTEST(actions, AC_26_use_merged)
{
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(scene("ac26"));
        const int16_t ids[1] = {ID_POTION};
        ASSERT_TRUE(pack(ids, 1));
        if (k == 1) {
            gas_on_paladin();
        }
        if (k == 2) {
            g_otc.active->ac_bonus = 50;
        }
        key_in(100, 'O');
        const uint16_t s = 77;
        brand_srand(&g_rand, s);
        EXPECT_EQ(N(1), N(item_use()));
        CHARACTER h = rec_get(0, 0);
        EXPECT_EQ(N((k == 1 ? 6 : 10) + heal_model(s)), N(h.hp));
        EXPECT_EQ(N(k == 2 ? 50 : 0), N(h.ac_bonus));
        EXPECT_EQ(N(m_after(s, 2)), N(g_rand.seed));
    }
}

// ------------------------------------------------- AC-27-AC-30: the ranges on real sight (#316)

// [DR-1.0.1 #316] The wide level (#314's note 2): 26 x 34 cells of visible floor in lvl's place,
// the view (2, 2); figure 0 moved to (12, 22).
enum { WW = 26, WH = 34, HX = 12, HY = 22 };
static OML_CELL wide_cells[WW * WH];

static void go_wide(void)
{
    for (int i = 0; i < WW * WH; i++) {
        wide_cells[i] = (OML_CELL){0};
        wide_cells[i].flags = 0x04;
        wide_cells[i].area = 1;
    }
    lvl.h.width = WW;
    lvl.h.height = WH;
    lvl.cells = wide_cells;
    g_otc.view_cell = VIEW_Y * WW + VIEW_X;
    figs[0].pos.x = HX;
    figs[0].pos.y = HY;
}

// AC-27: combat_attack with the BOW (range 6) and ARROWS 10, both with damage dice (bow_dice), A at
// (12, 22) on the wide level: E0
// six north over floor, Enter: the cursor on E0 at 100 ms, the shot: the projectile's flight seen
// on (12, 19), between them (a cell the cursor never visits), the arrows spent (2 attacks: 8), the
// report's line, 1; E0 seven north: the cursor stays on A (range), ESC: 0; six north behind a wall
// at (12, 19): stays (no sight), ESC: 0; the SWORD (range 1) with E0 two north: stays, ESC: 0. No
// flight, no draw and nothing left allocated on the refused ones.
UTEST(actions, AC_27_attack_range)
{
    for (int k = 0; k < 4; k++) {
        bow_dice = true;
        bool made = scene("ac27");
        bow_dice = false;
        ASSERT_TRUE(made);
        go_wide();
        int dist = k == 1 ? 7 : k == 3 ? 2 : 6;
        enemy_at(1, HX, HY - dist);
        ASSERT_TRUE(hp_put(1, 0, 100));
        ASSERT_TRUE(hero_weapon(k == 3 ? ID_SWORD : ID_BOW));
        if (k != 3) {
            blk[0][0][1] = (COMBAT_ITEM){ID_ARROWS, 0, 10, 0, {{{0, 0}, 0, 0}}};
            CHARACTER h = rec_get(0, 0);
            h.item_ids[1] = ID_ARROWS;
            ASSERT_TRUE(rec_put(0, 0, &h));
        }
        if (k == 2) {
            wide_cells[19 * WW + HX].flags = 0x05;
        }
        watch_x = HX;
        watch_y = 19;
        seen_mode = 0;
        call_in(100, panel_seen);
        key_in(150, k == 0 ? 0x0D : 0x1B);
        brand_srand(&g_rand, 77);
        size_t live = mem_test_live();
        int16_t got = combat_attack();
        EXPECT_EQ(N(1), N(seen_mode));
        EXPECT_EQ(N(HX), N(seen_x));
        EXPECT_EQ(N(k == 0 ? HY - dist : HY), N(seen_y));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(got));
        EXPECT_EQ(N(live), N(mem_test_live()));
        if (k == 0) {
            EXPECT_TRUE(watch_n > 0);
            EXPECT_EQ(N(8), N(blk[0][0][1].quantity));
            EXPECT_TRUE(g_otc.msg_line > 0);
        } else {
            EXPECT_EQ(N(0), N(watch_n));
            EXPECT_EQ(N(77), N(g_rand.seed));
            EXPECT_EQ(N(0), N(g_otc.msg_line));
        }
    }
}

// AC-28: the modes on the wide level, A at (12, 22): combat_attack with the BOW (mode 2), one of
// ours (figure 2) three north and E0 four north: the cursor skips ours to E0; item_use with an item
// of use 4 (mode 3) and range 6 (the POTION at potion_range 6, OK in the real chooser: #317), E0
// two north and ours three north: the cursor skips E0 to ours. ESC each: 0.
UTEST(actions, AC_28_modes)
{
    for (int k = 0; k < 2; k++) {
        potion_range = (uint8_t)(k == 1 ? 6 : 0);
        bool made = scene("ac28");
        potion_range = 0;
        ASSERT_TRUE(made);
        go_wide();
        enemy_at(1, HX, HY - (k == 0 ? 4 : 2));
        fig_set(2, 0, 2, 1, HX, HY - 3);
        g_otc.figure_count = 3;
        seen_mode = 0;
        int later = k == 1 ? 300 : 0; // the chooser's OK first (#317)
        call_in(100 + later, panel_seen);
        key_in(150 + later, 0x1B);
        int16_t got = 0;
        if (k == 0) {
            ASSERT_TRUE(hero_weapon(ID_BOW));
            got = combat_attack();
        } else {
            const int16_t ids[1] = {ID_POTION};
            ASSERT_TRUE(pack(ids, 1));
            key_in(50, 'O');
            got = item_use();
        }
        EXPECT_EQ(N(0), N(got));
        EXPECT_EQ(N(1), N(seen_mode));
        EXPECT_EQ(N(HX), N(seen_x));
        EXPECT_EQ(N(k == 0 ? HY - 4 : HY - 3), N(seen_y));
    }
}

// AC-29: AC-24's WAND (use 8, range 6) on the wide level, OK in the real chooser (#317): Enter on
// E0 six north: SLOW's 30h on E0, 1; seven north: out of range (the cursor stays on A), ESC: 0, E0
// not slowed.
UTEST(actions, AC_29_wand_range)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("ac29"));
        go_wide();
        enemy_at(1, HX, HY - (k == 0 ? 6 : 7));
        const int16_t ids[1] = {ID_WAND};
        ASSERT_TRUE(pack(ids, 1));
        key_in(50, 'O');
        seen_mode = 0;
        call_in(400, panel_seen);
        key_in(450, k == 0 ? 0x0D : 0x1B);
        size_t live = mem_test_live();
        int16_t got = item_use();
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(got));
        EXPECT_EQ(N(k == 0 ? 4 : -1), N(dur_rec(1, 0, 0x30)));
        EXPECT_EQ(N(k == 0 ? HY - 6 : HY), N(seen_y));
    }
}

// AC-30: AC-15's TURN (range 10) by a cleric L5 on the wide level against an undead E0 (level 2):
// ten north in sight, Enter: turned ("YOU TURN THE UNDEAD.", the four draws), 1; eleven north: the
// cursor stays on A, ESC: 1 (line 519), no draw.
UTEST(actions, AC_30_turn_range)
{
    static const uint8_t cls[1] = {1};
    static const uint8_t lvls[1] = {5};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(turn_scene("ac30", 1, cls, lvls, 1, 2));
        go_wide();
        figs[1].pos.x = HX;
        figs[1].pos.y = (int16_t)(HY - (k == 0 ? 10 : 11));
        seen_mode = 0;
        call_in(100, panel_seen);
        key_in(150, k == 0 ? 0x0D : 0x1B);
        const Q q[4] = {{20, 19, 19}, ANY, ANY, ANY};
        uint16_t s = seed_q(q, 4);
        brand_srand(&g_rand, s);
        size_t live = mem_test_live();
        int16_t got = turn_undead();
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(1), N(got));
        EXPECT_EQ(N(k == 0 ? HY - 10 : HY), N(seen_y));
        EXPECT_EQ(N(k == 0 ? m_after(s, 4) : s), N(g_rand.seed));
        if (k == 0) {
            EXPECT_TRUE(line_is(0, "YOU TURN THE UNDEAD.", 0x0F));
        }
    }
}

// ------------------------------------------------- AC-31, AC-32: the real chooser (#317)

// AC-31 ([DR-1.0.1 #317]; CP_314 UA-1, superseded by TA-1.0.1.10 §4.7's amended line, AD-20):
// combat_item_choose's four results on HERO's pack {WAND, SWORD}: ESC: 1Bh, the item the last
// scanned record (the SWORD), the slot untouched; a right click: 1, the same; no ids: 2, the item
// untouched (zero), the pass-through left at 7; OK: 0, the WAND's record re-read, the slot entry 0;
// the pass-through 0 after the others, nothing left allocated. item_use's path for each is AC-24's.
UTEST(actions, AC_31_choose_results)
{
    const int16_t want[4] = {0x1B, 1, 2, 0};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("ac31"));
        if (k != 2) {
            const int16_t ids[2] = {ID_WAND, ID_SWORD};
            ASSERT_TRUE(pack(ids, 2));
        }
        if (k == 0) {
            key_in(100, 0x1B);
        } else if (k == 1) {
            mouse_in(100, 4, 20, 20);
        } else if (k == 3) {
            key_in(100, 'O');
        }
        ITEM it;
        memset(&it, 0, sizeof it);
        COMBAT_ITEM sentinel;
        COMBAT_ITEM *slot = &sentinel;
        size_t live = mem_test_live();
        int16_t got = combat_item_choose(&figs[0], g_otc.active, &it, &slot);
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(want[k]), N(got));
        EXPECT_EQ(N(k == 2 ? 0 : k == 3 ? ID_WAND : ID_SWORD), N(it.id));
        EXPECT_TRUE(slot == (k == 3 ? &blk[0][0][0] : &sentinel));
        EXPECT_EQ(N(k == 2 ? 7 : 0), N(kbd_set_passthrough(-1)));
        kbd_set_passthrough(0);
    }
}

// AC-32 ([DR-1.0.1 #317]; CP_314 UA-3): SPENT (traits 21h, flags 1, 5 charges, BLINK in a slot of
// flags 1) as HERO's entry 0 beside a SWORD, DEFAULT.PIM's slots 0 and 1 holding them: OK, the own
// figure at once: BLINK's 34h on HERO for his level, the charges 5 - 1 - 3 - 1 = 0, "THE WAND OF Y
// SELF-DESTRUCTS" (4), the entry's id 0, 1; then VIEW on HERO (Enter, the sheet's EXIT, ESC):
// DEFAULT.PIM's slot 0 emptied, the SWORD's slot 1 kept, the block closed up (the SWORD at [0]).
UTEST(actions, AC_32_self_destruct)
{
    ASSERT_TRUE(view_scene("ac32"));
    item_model(ID_SPENT, &pim[0][0]);
    item_model(ID_SWORD, &pim[0][1]);
    for (int s = 2; s < SLOTS; s++) {
        memset(&pim[0][s], 0, sizeof pim[0][s]);
    }
    ASSERT_TRUE(pim_save());
    const int16_t ids[2] = {ID_SPENT, ID_SWORD};
    ASSERT_TRUE(pack(ids, 2));
    key_in(100, 'O');
    EXPECT_EQ(N(1), N(item_use()));
    EXPECT_EQ(N(0), N(blk[0][0][0].id));
    EXPECT_EQ(N(0), N(blk[0][0][0].charges));
    EXPECT_EQ(N(1), N(dur_rec(0, 0, 0x34)));
    EXPECT_TRUE(line_any("THE WAND OF Y SELF-DESTRUCTS", 4));
    key_in(150, 0x0D);
    key_in(400, 'X');
    key_in(600, 0x1B);
    combat_view_control(0);
    EXPECT_EQ(N(0), N(pim_get(0, 0).id));
    EXPECT_EQ(N(ID_SWORD), N(pim_get(0, 1).id));
    EXPECT_EQ(N(ID_SWORD), N(blk[0][0][0].id));
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_actions: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
