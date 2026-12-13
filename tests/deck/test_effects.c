// [DR-1.0.1 #317] deck.effects (TA-1.0.1.10 §4.1, §4.2, §4.8, §4.11, AD-4, AD-9, AD-12, AD-19,
// AD-20; GD-1.0.1 RL-1, RL-4, PD-17, PD-28, PD-29, PD-59, PD-63, AC-31, §13; coding plan CP_317 §4,
// D-14): game/deck's OVL09 spell_effect_apply and OVL18 item_effects_apply (SJ_decomp
// src/otc/OVL09.c, OVL18.c; docs/game/otc-spells.md "The driver", "The effects", "Quirks"), called
// directly with HERO's copy as the caster and E0's member copy and figure as the target.
//
// The fixture is deck.actions' scene, copied (as deck.figures did): the program images
// ([maintenance #389] no hook), a scratch folder with BOARD.CRW and OPCREW.CRW, virtual time with
// combat_tick_handler and the tick observer, a 320 x 200 buffer read through the identity font,
// a 13 x 13 level of visible floor, the target chain, a scratch ITEMS.ITM and the item blocks,
// deck.target's synthetic SPELLANM.LIB; and for these suites 1 x 1 FIREBALL, PRAYSTRM and
// ICESTRM.MSH, ITEMGET.BTN and SPELLGET.BTN, the spell lists and scratch MUSPELL.ITM and
// CLERICSP.ITM (never the game's). The expected values come from the tests' own models: Borland's
// generator (s * 015A4E35h + 1, the draw (s >> 16) & 7FFFh, a die sides * draw / 8000h + 1), the
// draws counted per effect from the original's order, and the test's records; nothing expected is
// computed by src/game/deck.
//
// Built a second time with DECK_EFFECTS_EXITS as test_deck_effects_exits, whose effects_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each
// writes "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture).
// main refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #376] FX-1-FX-15 (TA-1.0.1.12 §4.10, §6's C10 line, §10 T-3.4; GD-1.0.1 RL-14; coding
// plan CP_376 §4, D-3): the call hook's record, set by start, holds every call Mel reports. Each
// of spell_effect_apply's and item_effects_apply's sound sites with its number under its effect,
// with the sound on, and none off at two or more of them; a killed living member's cry (11 + the
// quotient of 6 of its draw) where the row's model places that draw (EF-1, ED-13).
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

#ifndef DECK_EFFECTS_EXITS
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

#ifndef DECK_EFFECTS_EXITS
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

#ifndef DECK_EFFECTS_EXITS
// The message boxes the cases see (gui_message_box's events), the last one's text.
static int box_n;
static char box_text[260];
// [DR-1.0.1 #326] The last box's OK button place (gui_message_box's dx, dy: 0, 0 at (144, 100)).
static int16_t box_x1, box_y1;

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX) {
        box_n++;
        snprintf(box_text, sizeof box_text, "%s", ev->text != NULL ? ev->text : "");
        box_x1 = g_gui_bounds_x1;
        box_y1 = g_gui_bounds_y1;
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

// [DR-1.0.1 #316] The tick observer: combat_tick_handler. [DR-1.0.1 #317] Review cycle 1 (findings
// 1, 2): each tick's target_mode, target cell, spell animation entry and frame count, pause_until
// and g_timer_ticks recorded (test_figures.c's records), with the generator steps taken since the
// last tick's end (the draws of the pass before it, -1 past 20000); and at every tick of
// target_mode 1 on the blast cell (the projectile's last ticks and the explosion's), g_rand's state
// set to blast_seed with blast_reseed (an explosion's last two passes draw nothing, so the stream
// after it starts there).
typedef struct Obs {
    int16_t mode, tx, ty;
    uint8_t entry, frames;
    uint16_t pause, timer;
    int draws;
} Obs;

enum { OBS_MAX = 4096, OBS_STEPS = 20000 };
static Obs obs[OBS_MAX];
static int obs_n;
static int16_t blast_x, blast_y;
static bool blast_reseed;
static uint32_t blast_seed;
static uint32_t obs_seed;

static void obs_reset(void)
{
    obs_n = 0;
    blast_x = -1;
    blast_y = -1;
    blast_reseed = false;
    blast_seed = 0;
    obs_seed = g_rand.seed;
}

static void obs_tick(void)
{
    int draws = -1;
    uint32_t m = obs_seed;
    for (int i = 0; i <= OBS_STEPS; i++) {
        if (m == g_rand.seed) {
            draws = i;
            break;
        }
        m = m * 0x015A4E35u + 1u;
    }
    combat_tick_handler();
    if (obs_n < OBS_MAX) {
        Obs *o = &obs[obs_n];
        o->mode = g_otc.target_mode;
        o->tx = g_otc.target_x;
        o->ty = g_otc.target_y;
        o->entry = g_otc.spell_anim.entry;
        o->frames = g_otc.spell_anim.frame_count;
        o->pause = g_otc.pause_until;
        o->timer = g_timer_ticks;
        o->draws = draws;
    }
    obs_n++;
    if (blast_reseed && g_otc.target_mode == 1 && g_otc.target_x == blast_x &&
        g_otc.target_y == blast_y) {
        g_rand.seed = blast_seed;
    }
    obs_seed = g_rand.seed;
}

// A cell (x, y) of the scene's level out of sight: its four neighbours walls (1, opaque), so
// combat_vis_update's flood, which every map redraw runs from the target cell, never reaches it,
// and it is no wall that combat_vis_walls marks.
#ifndef DECK_EFFECTS_EXITS
static void walled(int x, int y)
{
    static const int8_t d[4][2] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}};
    for (int i = 0; i < 4; i++) {
        OML_CELL *c = &g_otc.map->cells[(y + d[i][1]) * g_otc.map->h.width + x + d[i][0]];
        c->flags = 0x01;
    }
}
#endif

// [DR-1.0.1 #317] Review cycle 1: EF-15's 40 x 30 level of visible floor (test_figures.c's size),
// for the next scene only.
enum { BIG_W = 40, BIG_H = 30 };
static OML_CELL big_cells[BIG_W * BIG_H];
static bool big_level;

// The scene: start(leaf); the target cleared; the font; the level of visible floor; the images;
// the view; the crew files opened; OPOH.MSH; SPELLANM.LIB opened 'c' as spellanm_file (#316); the
// main and target chains, the panel the main one;
// ITEMS.ITM; the item blocks zeroed, crew_count, enemy_count and officer_count 10; the figures'
// block zeroed, figure 0 ours (record 0, HERO) at (5, 5), the order entry 0 figure 0, order_pos 0,
// active_pos figure 0's; the active a block read from figure 0 (combat_active_read); phase 1;
// combat_delay 0, no sound, music, bars or button animations; virtual time from 0 with the
// observer and the tick observer (combat_tick_handler, then the watch: #316); the choosers' and
// the spells' files (extra_files).
static bool extra_files(void);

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
    // [DR-1.0.1 #317] Review cycle 1: the 40 x 30 level when big_level asks for it (EF-15).
    int lw = big_level ? BIG_W : LW;
    int lh = big_level ? BIG_H : LW;
    OML_CELL *lc = big_level ? big_cells : cells;
    big_level = false;
    lvl.h.width = (uint8_t)lw;
    lvl.h.height = (uint8_t)lh;
    for (int i = 0; i < lw * lh; i++) {
        lc[i].tile = 0;
        lc[i].flags = 0x04;
        lc[i].area = 1;
    }
    lvl.cells = lc;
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
    g_otc.view_cell = (int16_t)(VIEW_Y * lw + VIEW_X);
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
        !inst_put("SPELLANM.LIB", anm_lib, anm_make()) || !extra_files() ||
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
    obs_reset();
#ifndef DECK_EFFECTS_EXITS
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
    timer_set_tick_handler(obs_tick);
    return true;
}

// Figure 1: side 1, first 0, members (1 x 1) at (x, y), figure_count 2.
static void enemy_at(uint8_t members, int x, int y)
{
    fig_set(1, 1, 0, members, x, y);
    g_otc.figure_count = 2;
}

#ifndef DECK_EFFECTS_EXITS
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

static bool btn_file(const char *file, const BtnRow *rows, size_t n)
{
    fb_n = 0;
    for (size_t i = 0; i < n; i++) {
        b_button(&rows[i]);
    }
    return inst_put(file, fb, fb_n);
}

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

// The choosers' and the spells' files (CP_317 D-14): test_spells.c's ITEMGET.BTN and SPELLGET.BTN
// rows (CANCEL 'C', OK 'O'; CAST 'C', EXIT 'X'); 4 x 4 FIREBALL, PRAYSTRM and ICESTRM.MSH (an
// explosion's step needs 3 pixels or more); the spell lists for spell_names_load; scratch
// MUSPELL.ITM (69 records) and CLERICSP.ITM (38) from mu and cl, record i id i named "MU<i>" /
// "CL<i>" and zero else, until a case changes them; and the map effects' list of 16 entries,
// empty (deck.turn's).
static const BtnRow ITEMGET[2] = {{20, 24, 94, 35, 15, 7, {20, 20, 21, 21}, 'C', 100, 4, "^CANCEL"},
                                  {21, 63, 94, 35, 15, 5, {21, 21, 20, 20}, 'O', 100, 4, "^OK"}};
static const BtnRow SPELLGET[2] = {
    {20, 6, 102, 40, 14, 7, {20, 20, 21, 21}, 'C', 100, 15, "^CAST"},
    {21, 94, 102, 40, 14, 5, {21, 21, 20, 20}, 'X', 100, 15, "E^XIT"}};

enum { MU_N = 69, CL_N = 38 };
static ITEM mu[MU_N];
static ITEM cl[CL_N];
static uint8_t spell_bytes[MU_N * ITEM_SIZE];
static COMBAT_EFFECT scene_effects[16];
enum { CLOUD_FRAME = 2 + 9 + 16 };
static uint8_t scene_anim10[4 * CLOUD_FRAME];

// mu and cl into the installation, seen again.
static bool spells_save(void)
{
    for (int i = 0; i < MU_N; i++) {
        world_item_write(&mu[i], spell_bytes + (size_t)i * ITEM_SIZE);
    }
    if (!inst_put("MUSPELL.ITM", spell_bytes, (size_t)MU_N * ITEM_SIZE)) {
        return false;
    }
    for (int i = 0; i < CL_N; i++) {
        world_item_write(&cl[i], spell_bytes + (size_t)i * ITEM_SIZE);
    }
    return inst_put("CLERICSP.ITM", spell_bytes, (size_t)CL_N * ITEM_SIZE) &&
           content_set_installation(game);
}

static bool extra_files(void)
{
    memset(scene_effects, 0, sizeof scene_effects);
    g_otc.effects = scene_effects;
    g_otc.effect_count = 0;
    g_otc.effect_max = (int16_t)COUNT(scene_effects);
    // [DR-1.0.1 #317] Review cycle 1: SPELLANM entry 10's block, 4 frames of 4 x 4 (test_turn.c's),
    // for the clouds a redraw paints (EF-2).
    for (int k = 0; k < 4; k++) {
        put_le16(scene_anim10 + k * CLOUD_FRAME, CLOUD_FRAME - 2);
        msh_put(scene_anim10 + k * CLOUD_FRAME + 2, 4, 4, 0x30);
    }
    g_otc.spellanm10 = scene_anim10;
    g_otc.anim10.frame = 0;
    g_otc.anim10.frame_count = 4;
    g_otc.anim10.mode = 0;
    for (int i = 0; i < MU_N; i++) {
        memset(&mu[i], 0, sizeof mu[i]);
        mu[i].id = (int16_t)i;
        snprintf(mu[i].name, sizeof mu[i].name, "MU%02d", i);
    }
    for (int i = 0; i < CL_N; i++) {
        memset(&cl[i], 0, sizeof cl[i]);
        cl[i].id = (int16_t)i;
        snprintf(cl[i].name, sizeof cl[i].name, "CL%02d", i);
    }
    return btn_file("ITEMGET.BTN", ITEMGET, COUNT(ITEMGET)) &&
           btn_file("SPELLGET.BTN", SPELLGET, COUNT(SPELLGET)) &&
           msh_file("FIREBALL.MSH", 4, 4, 0x90) && msh_file("PRAYSTRM.MSH", 4, 4, 0x91) &&
           msh_file("ICESTRM.MSH", 4, 4, 0x92) && spell_file("MUSPELLS.DAT", "MU", 69) &&
           spell_file("CLSPELLS.DAT", "CL", 37) && spells_save();
}

#ifdef DECK_EFFECTS_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// The exits' scene: E0 (record_make's, hp 100) one member at (5, 3), the cursor on it; slot 0 of
// *it the effect, no dice.
static void exit_scene(const char *leaf, uint8_t effect, ITEM *it)
{
    if (!scene(leaf)) {
        exit(98);
    }
    enemy_at(1, 5, 3);
    CHARACTER e = rec_of(1, 0);
    e.hp = 100;
    if (!rec_put(1, 0, &e)) {
        exit(98);
    }
    g_otc.target_x = 5;
    g_otc.target_y = 3;
    memset(it, 0, sizeof *it);
    it->effects[0].effect = effect;
}

// EFX-1-EFX-7: item_effects_apply with a cure (4Ch, 5Ch, 61h, the POTION's 1) or a cause (4Dh,
// 5Dh, 62h) of damage count 0 on E0: the original's stale word, proc_fatal(FATAL_PORT, 0,
// "item_effects_apply") after the projectile (AD-12 (d)); ED-8 is the other side.
static void count_0(const char *leaf, const char *id, uint8_t effect)
{
    ITEM it;
    exit_scene(leaf, effect, &it);
    CHARACTER *t = figure_member_read(&g_otc, &figs[1], 0);
    marker(id);
    item_effects_apply(g_otc.active, t, &figs[1], &it, &figs[0].pos, 0);
    returned();
}

UTEST(effects_exit, EFX_1_cure_light_count_0)
{
    (void)utest_result;
    count_0("efx1", "EFX-1", 0x4C);
}

UTEST(effects_exit, EFX_2_cure_serious_count_0)
{
    (void)utest_result;
    count_0("efx2", "EFX-2", 0x5C);
}

UTEST(effects_exit, EFX_3_cure_critical_count_0)
{
    (void)utest_result;
    count_0("efx3", "EFX-3", 0x61);
}

UTEST(effects_exit, EFX_4_potion_count_0)
{
    (void)utest_result;
    count_0("efx4", "EFX-4", 1);
}

UTEST(effects_exit, EFX_5_cause_light_count_0)
{
    (void)utest_result;
    count_0("efx5", "EFX-5", 0x4D);
}

UTEST(effects_exit, EFX_6_cause_serious_count_0)
{
    (void)utest_result;
    count_0("efx6", "EFX-6", 0x5D);
}

UTEST(effects_exit, EFX_7_cause_critical_count_0)
{
    (void)utest_result;
    count_0("efx7", "EFX-7", 0x62);
}

// EFX-8: CHARM PERSON (10h) with target NULL: proc_fatal(FATAL_PORT, 0, "spell_effect_apply")
// before the target is read (AD-12 (c)).
UTEST(effects_exit, EFX_8_charm_target_null)
{
    (void)utest_result;
    ITEM it;
    exit_scene("efx8", 0x10, &it);
    marker("EFX-8");
    (void)spell_effect_apply(g_otc.active, NULL, &figs[1], &it, &figs[0].pos, &figs[1].pos, 0, 0);
    returned();
}

// EFX-9: HASTE (0Eh) with target_fig NULL: proc_fatal(FATAL_PORT, 0, "item_effects_apply") (AD-12
// (c)).
UTEST(effects_exit, EFX_9_haste_figure_null)
{
    (void)utest_result;
    ITEM it;
    exit_scene("efx9", 0x0E, &it);
    CHARACTER *t = figure_member_read(&g_otc, &figs[1], 0);
    marker("EFX-9");
    item_effects_apply(g_otc.active, t, NULL, &it, &figs[0].pos, 0);
    returned();
}

// EFX-10-EFX-13: [DR-1.0.1 #326] a branch's NULL guard (AD-12 (c)): CONFUSION (27h) with
// target_fig NULL and FEAR (84h) with target NULL: proc_fatal(FATAL_PORT, 0,
// "item_effects_apply"); SLEEP (6Eh) and PROTECTION FROM MISSILES (7Eh) with a target but
// target_fig NULL: proc_fatal(FATAL_PORT, 0, "spell_effect_apply").
UTEST(effects_exit, EFX_10_confusion_figure_null)
{
    (void)utest_result;
    ITEM it;
    exit_scene("efx10", 0x27, &it);
    CHARACTER *t = figure_member_read(&g_otc, &figs[1], 0);
    marker("EFX-10");
    item_effects_apply(g_otc.active, t, NULL, &it, &figs[0].pos, 0);
    returned();
}

UTEST(effects_exit, EFX_11_fear_target_null)
{
    (void)utest_result;
    ITEM it;
    exit_scene("efx11", 0x84, &it);
    marker("EFX-11");
    item_effects_apply(g_otc.active, NULL, &figs[1], &it, &figs[0].pos, 0);
    returned();
}

static void spell_figure_null(const char *leaf, const char *id, uint8_t effect)
{
    ITEM it;
    exit_scene(leaf, effect, &it);
    CHARACTER *t = figure_member_read(&g_otc, &figs[1], 0);
    marker(id);
    (void)spell_effect_apply(g_otc.active, t, NULL, &it, &figs[0].pos, &figs[1].pos, 0, 0);
    returned();
}

UTEST(effects_exit, EFX_12_sleep_figure_null)
{
    (void)utest_result;
    spell_figure_null("efx12", "EFX-12", 0x6E);
}

UTEST(effects_exit, EFX_13_prot_missiles_figure_null)
{
    (void)utest_result;
    spell_figure_null("efx13", "EFX-13", 0x7E);
}

#else

// ------------------------------------------------------------------------------ the helpers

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

// ------------------------------------------------------------------------------ the rows' setup

// A zeroed record of effect in slot 0, named "SPELL", type 0.
static ITEM spell_of(uint8_t effect)
{
    ITEM it;
    memset(&it, 0, sizeof it);
    it.effects[0].effect = effect;
    snprintf(it.name, sizeof it.name, "SPELL");
    return it;
}

// The effects' scene: scene(leaf); E0 one member at (5, 3) (figure 1), hp 100, the target cursor
// on it; the caster HERO's buffer copied with level L into *c.
static bool eff_scene(const char *leaf, uint8_t level, CHARACTER *c)
{
    if (!scene(leaf)) {
        return false;
    }
    enemy_at(1, 5, 3);
    g_otc.target_x = 5;
    g_otc.target_y = 3;
    *c = *g_otc.active;
    c->level = level;
    return hp_put(1, 0, 100);
}

// E0's record with condition code for 5 rounds in slot 0 (0: none) and the fields given.
static bool e0_put(uint8_t code, uint8_t level, uint8_t dex, uint8_t mr)
{
    CHARACTER e = rec_get(1, 0);
    e.conditions[0].code = code;
    e.conditions[0].duration = (uint8_t)(code != 0 ? 5 : 0);
    if (level != 0) {
        e.level = level;
    }
    e.abilities[5] = dex;
    e.magic_resistance = mr;
    return rec_put(1, 0, &e);
}

// spell_effect_apply(c, E0's member 0 read now, figure 1, it, HERO's position, figure 1's, 0, 0),
// the copy freed; the returned target's identity as a bool.
static bool spell_on_e0(CHARACTER *c, ITEM *it)
{
    CHARACTER *t = figure_member_read(&g_otc, &figs[1], 0);
    CHARACTER *got = spell_effect_apply(c, t, &figs[1], it, &figs[0].pos, &figs[1].pos, 0, 0);
    bool same = got == t;
    mem_free(t, NULL);
    return same;
}

// item_effects_apply(u, E0's member 0 read now, figure 1, it, HERO's position, 0), the copy freed.
static void item_on_e0(CHARACTER *u, ITEM *it)
{
    CHARACTER *t = figure_member_read(&g_otc, &figs[1], 0);
    item_effects_apply(u, t, &figs[1], it, &figs[0].pos, 0);
    mem_free(t, NULL);
}

// The model's sum of n dice of sides from draw k of seed s on (each sides x draw / 8000h + 1).
static int dice_model(uint16_t s, int k, int n, int sides)
{
    int sum = 0;
    for (int i = 0; i < n; i++) {
        sum += q_at(s, k + i, sides) + 1;
    }
    return sum;
}

// The seed k draws before s: Borland's step inverted (its multiplier's inverse mod 2^32).
static uint32_t m_back(uint32_t s, int k)
{
    uint32_t a = 0x015A4E35u;
    uint32_t inv = a;
    for (int i = 0; i < 5; i++) {
        inv *= 2u - a * inv;
    }
    for (int i = 0; i < k; i++) {
        s = (s - 1u) * inv;
    }
    return s;
}

// The model's sum of n dice of sides drawn from the generator state m on.
static int dice_from(uint32_t m, int n, int sides)
{
    int sum = 0;
    for (int i = 0; i < n; i++) {
        sum += (int32_t)m_draw(&m) * sides / 0x8000 + 1;
    }
    return sum;
}

// A seed whose first n draws are any and whose next m are at quotient v of 20.
static uint16_t seed_then(int n, int m, int v)
{
    Q q[16];
    for (int i = 0; i < n + m && i < 16; i++) {
        q[i] = i < n ? (Q)ANY : (Q){20, v, v};
    }
    return seed_q(q, n + m);
}

// ------------------------------------------------------- review cycle 1's helpers (#317)

// [DR-1.0.1 #317] Review cycle 1: a 32-bit generator state whose draws k < n meet q[k] (several
// exact quotients need more than seed_q's 16-bit seeds); set straight into g_rand.seed.
static uint32_t seed32_q(const Q *q, int n)
{
    for (uint32_t s = 1; s != 0; s++) {
        uint32_t m = s;
        bool ok = true;
        for (int k = 0; ok && k < n; k++) {
            int v = (int32_t)m_draw(&m) * q[k].sides / 0x8000;
            ok = v >= q[k].lo && v <= q[k].hi;
        }
        if (ok) {
            return s;
        }
    }
    exit(98);
}

// Draw k of the state s as its quotient by sides.
static int q32_at(uint32_t s, int k, int sides)
{
    for (int i = 0; i < k; i++) {
        (void)m_draw(&s);
    }
    return (int32_t)m_draw(&s) * sides / 0x8000;
}

// [DR-1.0.1 #376] A living member's cry at draw k of the state s (CP_376 D-3): "sound <11 + the
// draw's quotient of 6>" (combat_death_sound; TA-1.0.1.10 §4.5).
static const char *cry_at(uint32_t s, int k)
{
    static char text[16];
    snprintf(text, sizeof text, "sound %d", 11 + q32_at(s, k, 6));
    return text;
}

// A key ms milliseconds after now (test_cast.c's).
static void key_in(int ms, int16_t code)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Action *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = host_time_ns() + (uint64_t)ms * MS;
    a->kind = A_REC;
    a->type = 6;
    a->code = code;
}

// The copies explosion_draw makes at radius r, spacing s (test_figures.c's ex_copies): k = r / s,
// at least 1, then per ring 1023 / step + 1 for step 1024 / 7k, at least 10, k - 1.
static int ex_copies(int r, int s)
{
    int copies = 0;
    int k = r / s;
    k = k == 0 ? 1 : k;
    for (int rr = r; rr > 0 && k > 0; rr -= s) {
        int step = 1024 / (k * 7);
        step = step < 10 ? 10 : step;
        copies += 1023 / step + 1;
        k--;
    }
    return copies;
}

// The explosion on (x, y) as the observer saw it (CP_316 C-5): its widest pass drew 4 x the copies
// of the widest r for the 4 x 4 image (step s = 4 - 0 - 1 = 3; r grows by s until it exceeds 24 x
// radius - 24, so the first multiple of 3 past it), the most draws of a tick on the cell; and each
// hold it started there set pause_until to g_timer_ticks + delay (the pause seen at a tick, less
// the timer of the tick before, wherever the pause changed by 2 or less: the projectile's holds
// are longer).
static bool blast_is(int x, int y, int radius, int delay)
{
    int widest = 24 * radius - 24;
    int r = (widest / 3 + 1) * 3;
    int want = 4 * ex_copies(r, 3);
    int most = -1;
    int holds = 0;
    bool same = true;
    for (int i = 1; i < obs_n && i < OBS_MAX; i++) {
        const Obs *o = &obs[i];
        if (o->mode != 1 || o->tx != x || o->ty != y) {
            continue;
        }
        most = o->draws > most ? o->draws : most;
        int d = (int16_t)(uint16_t)(o->pause - obs[i - 1].timer);
        if (o->pause != obs[i - 1].pause && d >= 0 && d <= 2) {
            holds++;
            same = same && d == delay;
        }
    }
    if (most != want || holds == 0 || !same) {
        fprintf(stderr, "blast (%d, %d): %d draws (model %d at radius %d), %d holds, same %d\n", x,
                y, most, want, radius, holds, same ? 1 : 0);
        return false;
    }
    return true;
}

// The projectile from the caster's cell (x, y) as the observer saw it: at least one tick of
// target_mode 1 on the cell, each with the spell animation entry and frame count of the kind's row
// (CP_316 C-4's table: kind 2 entry 0 and 5 frames, 0Bh entry 8, 6-0Ah entry kind - 2 and 6).
static bool proj_is(int x, int y, uint8_t entry, uint8_t frames)
{
    int n = 0;
    for (int i = 0; i < obs_n && i < OBS_MAX; i++) {
        const Obs *o = &obs[i];
        if (o->mode != 1 || o->tx != x || o->ty != y) {
            continue;
        }
        n++;
        if (o->entry != entry || o->frames != frames) {
            fprintf(stderr, "projectile (%d, %d): entry %d frames %d\n", x, y, o->entry, o->frames);
            return false;
        }
    }
    return n > 0;
}

// The rounds of the first map effect of kind at (x, y) on level, -1 when none.
static int map_effect(int x, int y, int level, uint8_t kind)
{
    for (int i = 0; i < g_otc.effect_count; i++) {
        const COMBAT_EFFECT *e = &g_otc.effects[i];
        if (e->x == x && e->y == y && e->level == level && e->kind == kind) {
            return e->rounds;
        }
    }
    return -1;
}

// Record k of side's file with conditions codes (0 ends the list) for 5 rounds each.
static bool conds_put(int side, int k, const uint8_t *codes)
{
    CHARACTER c = rec_get(side, k);
    memset(c.conditions, 0, sizeof c.conditions);
    for (int i = 0; codes[i] != 0 && i < 10; i++) {
        c.conditions[i].code = codes[i];
        c.conditions[i].duration = 5;
    }
    return rec_put(side, k, &c);
}

// A save number from the tests' model of save_bases (OVL10 1950; CP_314 C-2): the warriors' group
// at level 1 is the base itself (1 x k / 4096 is 0) by category: 14, 16, 15, 17, 17.
enum { SAVE_W1_CAT0 = 14, SAVE_W1_CAT1 = 16, SAVE_W1_CAT4 = 17 };

// ------------------------------------------------------------------------------ EF: OVL09

// EF-1: FIREBALL (2), the spell (count 0) at L 9, 10 and 11, and an item of 6,6,0, from HERO (5,
// 5) at E0 (5, 3). [DR-1.0.1 #317] Review cycle 1 (finding 2): the projectile kind 2 (entry 0, 5
// frames) from HERO's cell, then the explosion on E0's of radius 2 and delay 1 (CP_316 UA-2); the
// stream set at the explosion's ticks, so min(L, 10)d6 (6d6 for the item) are its first draws, then
// one save draw per hit member in the cells' order: E0 (5, 3) fails it (a draw below 17), M1 of
// ours (4, 4) makes it (17 or more), E1 (6, 4; hp 1, xp_value 20h) any: E0 loses the dice, M1 half
// of them (both sides, one roll: §13), E1 dies and the caster's xp FFF0h becomes 10010h (the 32-bit
// carry: CP_316 UA-3), its death sound one more draw; E2 on (4, 2) inside the 3 x 3, walled out of
// sight (walled), untouched and no save drawn for it (the visible-cell gate); nothing else drawn;
// no box. [DR-1.0.1 #376] FX-1 (CP_376 §4): with the sound on (k 0, 2) the record is sound 27,
// then E1's cry at its death sound's draw (dice + 3); off (k 1, 3) none, the draws kept.
UTEST(effects, EF_1_fireball)
{
    const uint8_t levels[4] = {9, 10, 11, 1};
    const int dice[4] = {9, 10, 10, 6};
    for (int k = 0; k < 4; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef1", levels[k], &c));
        fig_set(2, 1, 2, 1, 4, 2);
        fig_set(3, 0, 1, 1, 4, 4);
        fig_set(4, 1, 1, 1, 6, 4);
        g_otc.figure_count = 5;
        ASSERT_TRUE(hp_put(1, 2, 100));
        ASSERT_TRUE(hp_put(0, 1, 100));
        CHARACTER e1 = rec_of(1, 1);
        e1.hp = 1;
        e1.xp_value = 0x20;
        ASSERT_TRUE(rec_put(1, 1, &e1));
        c.xp = 0xFFF0;
        ITEM it = spell_of(2);
        if (k == 3) {
            it.damage_sm = (DICE){6, 6, 0};
        }
        Q q[16];
        for (int i = 0; i < dice[k]; i++) {
            q[i] = (Q)ANY;
        }
        q[dice[k]] = (Q){20, 0, SAVE_W1_CAT4 - 1};
        q[dice[k] + 1] = (Q){20, SAVE_W1_CAT4, 19};
        q[dice[k] + 2] = (Q)ANY;
        blast_x = 5;
        blast_y = 3;
        walled(4, 2);
        blast_seed = seed32_q(q, dice[k] + 3);
        blast_reseed = true;
        brand_srand(&g_rand, 77);
        size_t live = mem_test_live();
        g_prefs.sound = (uint8_t)(k % 2 == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-1
        g_rec_n = 0;
        EXPECT_TRUE(spell_on_e0(&c, &it));
        char rec_want[40] = ""; // [DR-1.0.1 #376] FX-1
        if (k % 2 == 0) {
            snprintf(rec_want, sizeof rec_want, "sound 27 %s", cry_at(blast_seed, dice[k] + 3));
        }
        EXPECT_STREQ(rec_want, rec_text());
        EXPECT_EQ(N(live), N(mem_test_live()));
        int d = dice_from(blast_seed, dice[k], 6);
        EXPECT_EQ(N(100 - d), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(100 - d / 2), N(rec_get(0, 1).hp));
        EXPECT_TRUE(rec_get(1, 1).hp < 1);
        EXPECT_EQ(N(100), N(rec_get(1, 2).hp));
        EXPECT_EQ(N(0), N(cells[2 * LW + 4].flags & 0x04));
        EXPECT_EQ(N(0x10010), N(c.xp));
        EXPECT_EQ(N(m_after(blast_seed, dice[k] + 4)), N(g_rand.seed));
        EXPECT_TRUE(proj_is(5, 5, 0, 5));
        EXPECT_TRUE(blast_is(5, 3, 2, 1));
        EXPECT_EQ(N(0), N(box_n));
    }
}

// EF-5: MAGIC MISSILE (4) at L 1, 7, 8 and 9: min(L / 2 + 1, 5) = 1, 4, 5, 5 rolls of 1d4, then
// figure_spell_damage's member draw, no save; E0 with SHIELD (37h): "E0 IS PROTECTED BY MAGIC
// SHIELD." and no damage, the rolls drawn. [DR-1.0.1 #376] FX-5: sound 26 with the sound on (k
// even), none off.
UTEST(effects, EF_5_magic_missile)
{
    const uint8_t levels[4] = {1, 7, 8, 9};
    const int count[4] = {1, 4, 5, 5};
    for (int shield = 0; shield < 2; shield++) {
        for (int k = 0; k < 4; k++) {
            CHARACTER c;
            ASSERT_TRUE(eff_scene("ef5", levels[k], &c));
            ASSERT_TRUE(e0_put((uint8_t)(shield != 0 ? 0x37 : 0), 0, 10, 0));
            ITEM it = spell_of(4);
            const uint16_t s = 77;
            brand_srand(&g_rand, s);
            g_prefs.sound = (uint8_t)(k % 2 == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-5
            EXPECT_TRUE(spell_on_e0(&c, &it));
            EXPECT_STREQ(k % 2 == 0 ? "sound 26" : "", rec_text()); // [DR-1.0.1 #376] FX-5
            int d = dice_model(s, 0, count[k], 4);
            EXPECT_EQ(N(shield != 0 ? 100 : 100 - d), N(rec_get(1, 0).hp));
            EXPECT_EQ(N(m_after(s, count[k] + (shield != 0 ? 0 : 1))), N(g_rand.seed));
            if (shield != 0) {
                EXPECT_TRUE(line_any("E0 IS PROTECTED BY MAGIC SHIELD.", 0x0F));
            }
        }
    }
}

// EF-6: GD-1.0.1 PD-17: SLEEP (6Eh) with target NULL: the projectile, then nothing: NULL returned,
// no draw, no message. With E0 (human): the save draw 0: 0Ah on its member, "E0 IS ASLEEP."; 19:
// none, "E0 IS UNEFFECTED.". [DR-1.0.1 #376] FX-11: the sound on, no sound in any row.
UTEST(effects, EF_6_sleep)
{
    CHARACTER c;
    ASSERT_TRUE(eff_scene("ef6", 1, &c));
    ITEM it = spell_of(0x6E);
    brand_srand(&g_rand, 77);
    size_t live = mem_test_live();
    g_prefs.sound = 1; // [DR-1.0.1 #376] FX-11
    EXPECT_TRUE(spell_effect_apply(&c, NULL, NULL, &it, &figs[0].pos, &figs[1].pos, 0, 0) == NULL);
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] FX-11
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(77), N(g_rand.seed));
    EXPECT_EQ(N(0), N(g_otc.msg_line));
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(eff_scene("ef6b", 1, &c));
        uint16_t s = seed_then(0, 1, k == 0 ? 0 : 19);
        brand_srand(&g_rand, s);
        g_prefs.sound = 1; // [DR-1.0.1 #376] FX-11
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] FX-11
        EXPECT_EQ(N(k == 0 ? 0 : -1), N(dur_rec(1, 0, 0x0A)));
        EXPECT_EQ(N(m_after(s, 1)), N(g_rand.seed));
        EXPECT_TRUE(line_any(k == 0 ? "E0 IS ASLEEP." : "E0 IS UNEFFECTED.", 0x0F));
    }
}

// EF-7: COLOR SPRAY (71h), the save draw 0: E0's level less the caster's 3: 1d4 rounds of 1Fh (a
// second draw); 4: 1 round; E0 undead (creature 200h): none. [DR-1.0.1 #376] FX-6: sound 25 with
// the sound on (k 0, 2: the undead too), none off (k 1).
UTEST(effects, EF_7_color_spray)
{
    for (int k = 0; k < 3; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef7", 1, &c));
        ASSERT_TRUE(e0_put(0, (uint8_t)(k == 1 ? 5 : 4), 10, 0));
        if (k == 2) {
            CHARACTER e = rec_get(1, 0);
            e.creature_bits = 0x200;
            ASSERT_TRUE(rec_put(1, 0, &e));
        }
        ITEM it = spell_of(0x71);
        uint16_t s = seed_then(0, 1, 0);
        brand_srand(&g_rand, s);
        g_prefs.sound = (uint8_t)(k == 1 ? 0 : 1); // [DR-1.0.1 #376] FX-6
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ(k == 1 ? "" : "sound 25", rec_text()); // [DR-1.0.1 #376] FX-6
        int want = k == 0 ? q_at(s, 1, 4) + 1 : k == 1 ? 1 : -1;
        EXPECT_EQ(N(want), N(dur_rec(1, 0, 0x1F)));
        EXPECT_EQ(N(m_after(s, k == 0 ? 2 : 1)), N(g_rand.seed));
    }
}

// EF-9: GD-1.0.1 PD-29 (AD-20): MIRROR IMAGE (76h) at L 2, 3, 11 and 12: 3Bh on the caster for 3,
// 4, 6 and 7 rounds, no draw, "HERO IS MIRRORED."; both runs alike (GD-1.0.1 AC-31).
// [DR-1.0.1 #376] FX-12: the sound on, no sound.
UTEST(effects, EF_9_mirror_image)
{
    const uint8_t levels[4] = {2, 3, 11, 12};
    const int want[4] = {3, 4, 6, 7};
    for (int run = 0; run < 2; run++) {
        for (int k = 0; k < 4; k++) {
            CHARACTER c;
            ASSERT_TRUE(eff_scene("ef9", levels[k], &c));
            ITEM it = spell_of(0x76);
            brand_srand(&g_rand, 77);
            g_prefs.sound = 1; // [DR-1.0.1 #376] FX-12
            EXPECT_TRUE(spell_on_e0(&c, &it));
            EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] FX-12
            EXPECT_EQ(N(want[k]), N(dur_of(&c, 0x3B)));
            EXPECT_EQ(N(77), N(g_rand.seed));
            EXPECT_TRUE(line_any("HERO IS MIRRORED.", 0x0F));
        }
    }
}

// EF-10: GD-1.0.1 PD-63 at ARMOUR (AD-20): ARMOUR (6Fh) by a caster of L 3 on E0 of DEX 18 and 19:
// condition 9 for L + 8 = 11, ac_bonus 8 for both (DEX 18 from the table's own entry 4, DEX 19 from
// the PD's), written; the member draw only (GD-1.0.1 AC-31).
UTEST(effects, EF_10_armour)
{
    for (int k = 0; k < 2; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef10", 3, &c));
        ASSERT_TRUE(e0_put(0, 0, (uint8_t)(18 + k), 0));
        ITEM it = spell_of(0x6F);
        brand_srand(&g_rand, 77);
        size_t live = mem_test_live(); // [DR-1.0.1 #326] the member's copy freed
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_EQ(N(live), N(mem_test_live()));
        CHARACTER e = rec_get(1, 0);
        EXPECT_EQ(N(8), N(e.ac_bonus));
        EXPECT_EQ(N(11), N(dur_of(&e, 9)));
        EXPECT_EQ(N(m_after(77, 1)), N(g_rand.seed));
    }
}

// [DR-1.0.1 #317] Review cycle 1 (finding 1): the rows cycle 1 left out, EF-2-EF-4, EF-8,
// EF-11-EF-16.

// The 3 x 3 around (5, 3), row by row.
static const int8_t area3[9][2] = {{4, 2}, {5, 2}, {6, 2}, {4, 3}, {5, 3},
                                   {6, 3}, {4, 4}, {5, 4}, {6, 4}};

// EF-2: the map effects on the 3 x 3 around E0 (5, 3), a caster of L 3, g_otc.level 1. SILENCE
// (50h): projectile kind 7 (entry 5, 6 frames) from HERO's cell, the praystrm explosion (2, 1),
// 2Fh for 2L = 6 on the nine cells, "THE AREA IS SILENT."; STINKING CLOUD (78h) and CLOUD KILL
// (8Bh): 39h and 3Ah for L on the nine, no draw; each then GUST OF WIND (7Fh): its explosion (2,
// 1), the nine removed, an entry of the same kind on level 2 at (5, 3) kept (the level passed is
// g_otc.level's), nothing drawn after the explosion. [DR-1.0.1 #376] FX-2: the sound on, SILENCE
// sound 25, STINKING CLOUD and CLOUD KILL 24, the first GUST 23; the second GUST with it off none.
UTEST(effects, EF_2_map_effects)
{
    CHARACTER c;
    ASSERT_TRUE(eff_scene("ef2", 3, &c));
    ITEM it = spell_of(0x50);
    blast_x = 5;
    blast_y = 3;
    g_prefs.sound = 1; // [DR-1.0.1 #376] FX-2
    EXPECT_TRUE(spell_on_e0(&c, &it));
    EXPECT_STREQ("sound 25", rec_text()); // [DR-1.0.1 #376] FX-2
    for (int i = 0; i < 9; i++) {
        EXPECT_EQ(N(6), N(map_effect(area3[i][0], area3[i][1], 1, 0x2F)));
    }
    EXPECT_EQ(N(9), N(g_otc.effect_count));
    EXPECT_TRUE(line_any("THE AREA IS SILENT.", 0x0F));
    EXPECT_TRUE(proj_is(5, 5, 5, 6));
    EXPECT_TRUE(blast_is(5, 3, 2, 1));
    const uint8_t clouds[2][2] = {{0x78, 0x39}, {0x8B, 0x3A}};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(eff_scene("ef2b", 3, &c));
        g_otc.level = 2;
        combat_effect_add(&g_otc, 5, 3, clouds[k][1], 9);
        g_otc.level = 1;
        it = spell_of(clouds[k][0]);
        brand_srand(&g_rand, 77);
        g_prefs.sound = 1; // [DR-1.0.1 #376] FX-2
        g_rec_n = 0;
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ("sound 24", rec_text()); // [DR-1.0.1 #376] FX-2
        EXPECT_EQ(N(77), N(g_rand.seed));
        for (int i = 0; i < 9; i++) {
            EXPECT_EQ(N(3), N(map_effect(area3[i][0], area3[i][1], 1, clouds[k][1])));
        }
        it = spell_of(0x7F);
        blast_x = 5;
        blast_y = 3;
        blast_seed = 99;
        blast_reseed = true;
        g_prefs.sound = (uint8_t)(k == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-2
        g_rec_n = 0;
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ(k == 0 ? "sound 23" : "", rec_text()); // [DR-1.0.1 #376] FX-2
        for (int i = 0; i < 9; i++) {
            EXPECT_EQ(N(-1), N(map_effect(area3[i][0], area3[i][1], 1, clouds[k][1])));
        }
        EXPECT_EQ(N(9), N(map_effect(5, 3, 2, clouds[k][1])));
        EXPECT_EQ(N(99), N(g_rand.seed));
        EXPECT_TRUE(blast_is(5, 3, 2, 1));
    }
}

// EF-2 (DISPEL MAGIC, 57h): 2Fh on the nine cells at level 1 and one on level 2 at (4, 2); E0 (5,
// 3) HELD (1Eh). Projectile kind 6, the praystrm explosion (2, 1); then per cell in row order a
// rand(100) below 60 removes its 2Fh, 39h and 3Ah on g_otc.level, and on a visible cell per figure
// alive there a rand(100) below 60 clears member 0's 1Eh, written. The first cell's draw 59
// (removed) and the second's 60 (kept), the others the model's; E0's draw (after its cell's) 59:
// 1Eh gone, 60: kept; the level-2 entry kept; ten draws after the explosion. [DR-1.0.1 #376] FX-3:
// sound 23 with the sound on (k 0), none off.
UTEST(effects, EF_2_dispel)
{
    for (int k = 0; k < 2; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef2d", 3, &c));
        ASSERT_TRUE(e0_put(0x1E, 0, 10, 0));
        for (int i = 0; i < 9; i++) {
            combat_effect_add(&g_otc, area3[i][0], area3[i][1], 0x2F, 6);
        }
        g_otc.level = 2;
        combat_effect_add(&g_otc, 4, 2, 0x2F, 6);
        g_otc.level = 1;
        Q q[10];
        for (int i = 0; i < 10; i++) {
            q[i] = (Q)ANY;
        }
        q[0] = (Q){100, 59, 59};
        q[1] = (Q){100, 60, 60};
        q[5] = (Q){100, 59 + k, 59 + k};
        blast_x = 5;
        blast_y = 3;
        blast_seed = seed32_q(q, 10);
        blast_reseed = true;
        ITEM it = spell_of(0x57);
        size_t live = mem_test_live();
        g_prefs.sound = (uint8_t)(k == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-3
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ(k == 0 ? "sound 23" : "", rec_text()); // [DR-1.0.1 #376] FX-3
        EXPECT_EQ(N(live), N(mem_test_live()));
        for (int i = 0; i < 9; i++) {
            bool gone = q32_at(blast_seed, i <= 4 ? i : i + 1, 100) < 60;
            EXPECT_EQ(N(gone ? -1 : 6), N(map_effect(area3[i][0], area3[i][1], 1, 0x2F)));
        }
        EXPECT_EQ(N(-1), N(map_effect(4, 2, 1, 0x2F)));
        EXPECT_EQ(N(6), N(map_effect(5, 2, 1, 0x2F)));
        EXPECT_EQ(N(6), N(map_effect(4, 2, 2, 0x2F)));
        EXPECT_EQ(N(k == 0 ? -1 : 5), N(dur_rec(1, 0, 0x1E)));
        EXPECT_EQ(N(m_after(blast_seed, 10)), N(g_rand.seed));
        EXPECT_TRUE(proj_is(5, 5, 4, 6));
        EXPECT_TRUE(blast_is(5, 3, 2, 1));
    }
}

// EF-3: ICE STORM (8) at E0 (5, 3) with dice 10,3,0 and with count 0: projectile kind 0Bh (entry
// 8, 5 frames), the icestrm explosion (3, 1); 3d10 (its draws the first after the explosion) or 10
// with no draw, on every figure of the 5 x 5's visible cells with no save (figure_spell_damage 4,
// 5, 2, 4): E0, HERO (5, 5) of ours, E1 on the last cell (7, 5); E2 on (8, 5) outside untouched.
// [DR-1.0.1 #376] FX-4: sound 27 with the sound on (k 0), none off.
UTEST(effects, EF_3_ice_storm)
{
    for (int k = 0; k < 2; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef3", 4, &c));
        fig_set(2, 1, 1, 1, 7, 5);
        fig_set(3, 1, 2, 1, 8, 5);
        g_otc.figure_count = 4;
        ASSERT_TRUE(hp_put(0, 0, 100));
        ASSERT_TRUE(hp_put(1, 1, 100));
        ASSERT_TRUE(hp_put(1, 2, 100));
        ITEM it = spell_of(8);
        if (k == 0) {
            it.damage_sm = (DICE){10, 3, 0};
        }
        blast_x = 5;
        blast_y = 3;
        blast_seed = 1234567u;
        blast_reseed = true;
        size_t live = mem_test_live();
        g_prefs.sound = (uint8_t)(k == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-4
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ(k == 0 ? "sound 27" : "", rec_text()); // [DR-1.0.1 #376] FX-4
        EXPECT_EQ(N(live), N(mem_test_live()));
        int d = k == 0 ? dice_from(blast_seed, 3, 10) : 10;
        EXPECT_EQ(N(100 - d), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(100 - d), N(rec_get(0, 0).hp));
        EXPECT_EQ(N(100 - d), N(rec_get(1, 1).hp));
        EXPECT_EQ(N(100), N(rec_get(1, 2).hp));
        EXPECT_EQ(N(m_after(blast_seed, k == 0 ? 3 : 0)), N(g_rand.seed));
        EXPECT_TRUE(proj_is(5, 5, 8, 5));
        EXPECT_TRUE(blast_is(5, 3, 3, 1));
    }
}

// EF-3 (KNOCK, 4Ah): projectile kind 9 (entry 7, 6 frames), the praystrm explosion (1, 1); a locked
// door (flags 2 and 10h) at (6, 2) inside the 3 x 3 unlocked, one at (7, 2) outside and a locked
// cell without the door flag at (4, 4) inside keep 10h.
UTEST(effects, EF_3_knock)
{
    CHARACTER c;
    ASSERT_TRUE(eff_scene("ef3k", 4, &c));
    cells[2 * LW + 6].flags = 0x16;
    cells[2 * LW + 7].flags = 0x16;
    cells[4 * LW + 4].flags = 0x14;
    // [DR-1.0.1 #326] Locked doors on the last row (5, 4) and the first column (4, 3) unlocked.
    cells[4 * LW + 5].flags = 0x16;
    cells[3 * LW + 4].flags = 0x16;
    ITEM it = spell_of(0x4A);
    blast_x = 5;
    blast_y = 3;
    EXPECT_TRUE(spell_on_e0(&c, &it));
    EXPECT_EQ(N(0), N(cells[2 * LW + 6].flags & 0x10));
    EXPECT_EQ(N(0x10), N(cells[2 * LW + 7].flags & 0x10));
    EXPECT_EQ(N(0x10), N(cells[4 * LW + 4].flags & 0x10));
    EXPECT_EQ(N(0), N(cells[4 * LW + 5].flags & 0x10));
    EXPECT_EQ(N(0), N(cells[3 * LW + 4].flags & 0x10));
    EXPECT_TRUE(proj_is(5, 5, 7, 6));
    EXPECT_TRUE(blast_is(5, 3, 1, 1));
}

// EF-4: LIGHTNING (3) at L 10 and 11 from HERO (5, 5) at E0 (5, 3): min(L, 10)d6, the first draws,
// then lightning_bolt; E0, the only figure the bolt lists, takes it with its save draw the stream's
// last (category 1: 16 or more halves). The seed is one whose 11 dice would differ from the 10.
// [DR-1.0.1 #376] FX-4: sound 26 with the sound on (k 0), none off.
UTEST(effects, EF_4_lightning)
{
    uint16_t s = 77;
    for (;; s++) {
        int d10 = dice_model(s, 0, 10, 6);
        int d11 = dice_model(s, 0, 11, 6);
        if (d11 != d10 && d11 != d10 / 2 && d11 / 2 != d10 && d11 / 2 != d10 / 2) {
            break;
        }
    }
    const uint8_t levels[2] = {10, 11};
    for (int k = 0; k < 2; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef4", levels[k], &c));
        ITEM it = spell_of(3);
        brand_srand(&g_rand, s);
        g_prefs.sound = (uint8_t)(k == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-4
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ(k == 0 ? "sound 26" : "", rec_text()); // [DR-1.0.1 #376] FX-4
        int d = dice_model(s, 0, 10, 6);
        int v = q32_at(m_back(g_rand.seed, 1), 0, 20);
        EXPECT_EQ(N(100 - (SAVE_W1_CAT1 <= v ? d / 2 : d)), N(rec_get(1, 0).hp));
    }
}

// EF-4 (CHARM PERSON, 10h): E0 of two members (E0, E1), one save draw: a human at the save number
// 17 - 1 (charmed: condition 2 on both members, "E0 IS CHARMED.") and 17 (not: "E0 IS
// UNEFFECTED."); an elf at 18 / 19 (19); a half-elf at 13 / 14 (capped at 14); creature 200h,
// immunity 4000h, small and race 6 at the draw 0: not charmed.
UTEST(effects, EF_4_charm_person)
{
    typedef struct Row {
        uint8_t race, small;
        uint16_t creature, immunity;
        int16_t v;
        bool charmed;
    } Row;
    const Row rows[10] = {{0, 0, 0, 0, 16, true},     {0, 0, 0, 0, 17, false},
                          {4, 0, 0, 0, 18, true},     {4, 0, 0, 0, 19, false},
                          {2, 0, 0, 0, 13, true},     {2, 0, 0, 0, 14, false},
                          {0, 0, 0x200, 0, 0, false}, {0, 0, 0, 0x4000, 0, false},
                          {0, 1, 0, 0, 0, false},     {6, 0, 0, 0, 0, false}};
    for (int k = 0; k < 10; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef4c", 3, &c));
        enemy_at(2, 5, 3);
        CHARACTER e = rec_get(1, 0);
        e.race = rows[k].race;
        e.small = rows[k].small;
        e.creature_bits = rows[k].creature;
        e.immunity = rows[k].immunity;
        ASSERT_TRUE(rec_put(1, 0, &e));
        ITEM it = spell_of(0x10);
        uint16_t s = seed_then(0, 1, rows[k].v);
        brand_srand(&g_rand, s);
        EXPECT_TRUE(spell_on_e0(&c, &it));
        int want = rows[k].charmed ? 0 : -1;
        EXPECT_EQ(N(want), N(dur_rec(1, 0, 2)));
        EXPECT_EQ(N(want), N(dur_rec(1, 1, 2)));
        EXPECT_EQ(N(m_after(s, 1)), N(g_rand.seed));
        EXPECT_TRUE(line_any(rows[k].charmed ? "E0 IS CHARMED." : "E0 IS UNEFFECTED.", 0x0F));
    }
}

// EF-8: ENLARGE (68h) and REDUCE (69h), the save draw 0 (17 or more: no effect): ENLARGE without
// 2Ah: 16h; with 2Ah: 2Ah removed; the draw 17: nothing. REDUCE without 35h: 2Ah; with 16h but no
// 35h: 2Ah, 16h kept (REDUCE tests 35h: §13); with 16h and 35h: 16h removed, 35h kept.
// [DR-1.0.1 #376] FX-7: sound 23 with the sound on (k even), none off.
UTEST(effects, EF_8_enlarge_reduce)
{
    typedef struct Row {
        uint8_t effect;
        uint8_t has[3];
        int v;
        uint8_t code;
        int dur;
        uint8_t other;
        int other_dur;
        const char *text;
    } Row;
    const Row rows[6] = {{0x68, {0}, 0, 0x16, 0, 0, 0, "E0 IS ENLARGED."},
                         {0x68, {0x2A, 0}, 0, 0x2A, -1, 0, 0, "E0 IS UN-REDUCED."},
                         {0x68, {0}, 17, 0x16, -1, 0, 0, "E0 IS UNEFFECTED."},
                         {0x69, {0}, 0, 0x2A, 0, 0, 0, "E0 IS REDUCED."},
                         {0x69, {0x16, 0}, 0, 0x2A, 0, 0x16, 5, "E0 IS REDUCED."},
                         {0x69, {0x16, 0x35, 0}, 0, 0x16, -1, 0x35, 5, "E0 IS UN-ENLARGED."}};
    for (int k = 0; k < 6; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef8", 3, &c));
        ASSERT_TRUE(conds_put(1, 0, rows[k].has));
        ITEM it = spell_of(rows[k].effect);
        uint16_t s = seed_then(0, 1, rows[k].v);
        brand_srand(&g_rand, s);
        g_prefs.sound = (uint8_t)(k % 2 == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-7
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ(k % 2 == 0 ? "sound 23" : "", rec_text()); // [DR-1.0.1 #376] FX-7
        EXPECT_EQ(N(rows[k].dur), N(dur_rec(1, 0, rows[k].code)));
        if (rows[k].other != 0) {
            EXPECT_EQ(N(rows[k].other_dur), N(dur_rec(1, 0, rows[k].other)));
        }
        EXPECT_EQ(N(m_after(s, 1)), N(g_rand.seed));
        EXPECT_TRUE(line_any(rows[k].text, 0x0F));
    }
}

// EF-11: FRIENDS (6Ah) by a caster of L 3, CHA 10, without 1Bh: 2d4, then rand(4): 1Bh for L +
// rand(4) + 1, CHA + 2d4 for good, "E0 IS FRIENDLY."; with 1Bh: no draw, CHA kept, "E0 IS
// UNEFFECTED.". STRENGTH (34h) at L 3: the member draw, 31h for 60L = 180, 1d6: STR 18 takes
// exc_str + 10d; STR 15 + 6 is capped at 18 with the excess 3 x 10 in exc_str; 15 + 1 is 16; STR
// 125
// + 6 = 131, above 18 as the original's unsigned byte compare (OVL09:496C1 jbe): 18, exc_str +
// (113 x 10) as a byte (106); "E0 IS STRONGER.". RAY (77h) at L 4: the member draw, 18h for L, STR
// 5 for good, "E0 IS ENFEEBLED.". [DR-1.0.1 #376] FX-8: FRIENDS' sound 25 with the sound on (k
// 0), none off.
UTEST(effects, EF_11_abilities)
{
    for (int k = 0; k < 2; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef11", 3, &c));
        c.abilities[4] = 10;
        if (k == 1) {
            c.conditions[0].code = 0x1B;
            c.conditions[0].duration = 5;
        }
        ITEM it = spell_of(0x6A);
        brand_srand(&g_rand, 77);
        g_prefs.sound = (uint8_t)(k == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-8
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ(k == 0 ? "sound 25" : "", rec_text()); // [DR-1.0.1 #376] FX-8
        if (k == 0) {
            EXPECT_EQ(N(3 + q_at(77, 2, 4) + 1), N(dur_of(&c, 0x1B)));
            EXPECT_EQ(N(10 + dice_model(77, 0, 2, 4)), N(c.abilities[4]));
            EXPECT_EQ(N(m_after(77, 3)), N(g_rand.seed));
            EXPECT_TRUE(line_any("E0 IS FRIENDLY.", 0x0F));
        } else {
            EXPECT_EQ(N(5), N(dur_of(&c, 0x1B)));
            EXPECT_EQ(N(10), N(c.abilities[4]));
            EXPECT_EQ(N(77), N(g_rand.seed));
            EXPECT_TRUE(line_any("E0 IS UNEFFECTED.", 0x0F));
        }
    }
    typedef struct Row {
        uint8_t str;
        int die;
        uint8_t str_after, exc_after;
    } Row;
    const Row rows[4] = {{18, 3, 18, 30}, {15, 6, 18, 30}, {15, 1, 16, 0}, {125, 6, 18, 106}};
    for (int k = 0; k < 4; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef11s", 3, &c));
        CHARACTER e = rec_get(1, 0);
        e.abilities[0] = rows[k].str;
        ASSERT_TRUE(rec_put(1, 0, &e));
        ITEM it = spell_of(0x34);
        const Q q[2] = {ANY, {6, rows[k].die - 1, rows[k].die - 1}};
        uint16_t s = seed_q(q, 2);
        brand_srand(&g_rand, s);
        EXPECT_TRUE(spell_on_e0(&c, &it));
        e = rec_get(1, 0);
        EXPECT_EQ(N(rows[k].str_after), N(e.abilities[0]));
        EXPECT_EQ(N(rows[k].exc_after), N(e.exc_str[0]));
        EXPECT_EQ(N(180), N(dur_of(&e, 0x31)));
        EXPECT_EQ(N(m_after(s, 2)), N(g_rand.seed));
        EXPECT_TRUE(line_any("E0 IS STRONGER.", 0x0F));
    }
    CHARACTER c;
    ASSERT_TRUE(eff_scene("ef11r", 4, &c));
    ITEM it = spell_of(0x77);
    brand_srand(&g_rand, 77);
    EXPECT_TRUE(spell_on_e0(&c, &it));
    CHARACTER e = rec_get(1, 0);
    EXPECT_EQ(N(5), N(e.abilities[0]));
    EXPECT_EQ(N(4), N(dur_of(&e, 0x18)));
    EXPECT_EQ(N(m_after(77, 1)), N(g_rand.seed));
    EXPECT_TRUE(line_any("E0 IS ENFEEBLED.", 0x0F));
}

// EF-12: BLINDNESS (54h) by a caster of L 6 (the save 17 - L / 2 = 14): the draw 13: the member
// draw, condition 1 on it, "E0 IS BLINDED."; 14: nothing, "E0 IS UNEFFECTED.". The caster's own
// conditions at L 4, no draw: SHIELD 37h for 5L, DETECT MAGIC 13h for 2L, DETECT INVISIBILITY 36h
// for 5L, DETECT UNDEAD 15h for 1Eh, DETECT EVIL 12h and DETECT GOOD 11h for 5L, FIND TRAPS 14h for
// 1Eh, BLUR 0Ch for L + 3, FIRE SHIELD 85h / 94h 1Ah / 19h for L + 2 with the order figure's flags
// bit 1.
UTEST(effects, EF_12_blindness_caster)
{
    for (int k = 0; k < 2; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef12", 6, &c));
        ITEM it = spell_of(0x54);
        uint16_t s = seed_then(0, 1, 13 + k);
        brand_srand(&g_rand, s);
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_EQ(N(k == 0 ? 0 : -1), N(dur_rec(1, 0, 1)));
        EXPECT_EQ(N(m_after(s, k == 0 ? 2 : 1)), N(g_rand.seed));
        EXPECT_TRUE(line_any(k == 0 ? "E0 IS BLINDED." : "E0 IS UNEFFECTED.", 0x0F));
    }
    const uint8_t rows[10][3] = {
        {0x6C, 0x37, 20}, {0x2E, 0x13, 8},  {0x75, 0x36, 20}, {0x72, 0x15, 30}, {0x8E, 0x12, 20},
        {0x8F, 0x11, 20}, {0x2F, 0x14, 30}, {0x79, 0x0C, 7},  {0x85, 0x1A, 6},  {0x94, 0x19, 6}};
    for (int k = 0; k < 10; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef12c", 4, &c));
        ITEM it = spell_of(rows[k][0]);
        brand_srand(&g_rand, 77);
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_EQ(N(rows[k][2]), N(dur_of(&c, rows[k][1])));
        EXPECT_EQ(N(77), N(g_rand.seed));
        EXPECT_EQ(N(k >= 8 ? 2 : 0), N(figs[0].flags & 2));
    }
}

// EF-13: DIMENSION DOOR (83h) on the 40 x 30 level from HERO (10, 10), the view (7, 7) keeping
// him: to the empty (20, 20) (no target, a stack position) and over E0 standing there on level 2:
// HERO's x and y the target's, his level 1 kept, the view followed (combat_view_follow: now
// holding (20, 20)); no draw. [DR-1.0.1 #376] FX-8: sound 23 before and after the jump with the
// sound on (k 0), none off.
UTEST(effects, EF_13_dimension_door)
{
    for (int k = 0; k < 2; k++) {
        big_level = true;
        ASSERT_TRUE(scene("ef13"));
        figs[0].pos.x = 10;
        figs[0].pos.y = 10;
        g_otc.view_cell = 7 + 7 * BIG_W;
        fig_set(1, 1, 0, 1, 20, 20);
        figs[1].pos.level = 2;
        g_otc.figure_count = 2;
        CHARACTER c = *g_otc.active;
        ITEM it = spell_of(0x83);
        FIGURE_POS cursor;
        memset(&cursor, 0, sizeof cursor);
        cursor.x = 20;
        cursor.y = 20;
        brand_srand(&g_rand, 77);
        size_t live = mem_test_live();
        g_prefs.sound = (uint8_t)(k == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-8
        if (k == 0) {
            EXPECT_TRUE(spell_effect_apply(&c, NULL, NULL, &it, &figs[0].pos, &cursor, 0, 0) ==
                        NULL);
        } else {
            CHARACTER *t = figure_member_read(&g_otc, &figs[1], 0);
            EXPECT_TRUE(
                spell_effect_apply(&c, t, &figs[1], &it, &figs[0].pos, &figs[1].pos, 0, 0) == t);
            mem_free(t, NULL);
        }
        EXPECT_STREQ(k == 0 ? "sound 23 sound 23" : "", rec_text()); // [DR-1.0.1 #376] FX-8
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(20), N(figs[0].pos.x));
        EXPECT_EQ(N(20), N(figs[0].pos.y));
        EXPECT_EQ(N(1), N(figs[0].pos.level));
        int vx = g_otc.view_cell % BIG_W;
        int vy = g_otc.view_cell / BIG_W;
        EXPECT_TRUE(vx < 20 && 20 < vx + 7 && vy < 20 && 20 < vy + 6);
        EXPECT_EQ(N(77), N(g_rand.seed));
    }
}

// EF-14: the message effects: READ MAGIC (6Bh), IDENTIFY (73h) and SUMMON MONSTER (42h-49h) each
// one box (0Fh) of its "NOT IMPLEMENTED" text, no draw, no line; 33h (KNOW ALIGNMENT's number in
// the records) nothing at all, no projectile; 7Ah: the member draw, "The E0 is LAWFUL GOOD."
// (alignment 9).
UTEST(effects, EF_14_messages)
{
    for (int k = 0; k < 10; k++) {
        CHARACTER c;
        ASSERT_TRUE(eff_scene("ef14", 3, &c));
        key_in(100, 0x1B);
        uint8_t effect = (uint8_t)(k == 0 ? 0x6B : k == 1 ? 0x73 : 0x42 + k - 2);
        ITEM it = spell_of(effect);
        brand_srand(&g_rand, 77);
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_EQ(N(1), N(box_n));
        EXPECT_STREQ(k == 0   ? "READ MAGIC NOT IMPLEMENTED"
                     : k == 1 ? "IDENTIFY NOT IMPLEMENTED"
                              : "SUMMON MONSTER NEVER IMPLEMENTED",
                     box_text);
        // [DR-1.0.1 #326] Each box at the default place (dx, dy 0).
        EXPECT_EQ(N(144), N(box_x1));
        EXPECT_EQ(N(100), N(box_y1));
        EXPECT_EQ(N(77), N(g_rand.seed));
        EXPECT_EQ(N(0), N(g_otc.msg_line));
    }
    CHARACTER c;
    ASSERT_TRUE(eff_scene("ef14n", 3, &c));
    ITEM it = spell_of(0x33);
    brand_srand(&g_rand, 77);
    EXPECT_TRUE(spell_on_e0(&c, &it));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_EQ(N(0), N(g_otc.msg_line));
    EXPECT_EQ(N(77), N(g_rand.seed));
    EXPECT_FALSE(proj_is(5, 5, 7, 6));
    ASSERT_TRUE(eff_scene("ef14a", 3, &c));
    CHARACTER e = rec_get(1, 0);
    e.alignment = 9;
    ASSERT_TRUE(rec_put(1, 0, &e));
    it = spell_of(0x7A);
    brand_srand(&g_rand, 77);
    EXPECT_TRUE(spell_on_e0(&c, &it));
    EXPECT_TRUE(line_any("The E0 is LAWFUL GOOD.", 0x0F));
    EXPECT_EQ(N(m_after(77, 1)), N(g_rand.seed));
}

// EF-15: CONE OF COLD (90h) on the 40 x 30 level from HERO (10, 10) at (11, 10), a figure of E<i -
// 1> (hp 100) on each of (11, 10)-(24, 10), at L 9, 10 and 11: the damage 1d4 + L (the first draw),
// `length` L / 2 + 1 = 5, 6, 6 figures hit (the cone's cells, the first cell's among them), each
// the damage or half of it with its save draw; nothing else drawn. #316's review note 1 (CP_316
// UA-1): the WAND OF FROST (6,6,0) at L 10 from (20, 20) at (23, 21), from the kept view (21, 19)
// and from (2, 2): both runs end, E0 on the first cell (hp 1, xp_value 20h) dies and its xp is the
// caster's. [DR-1.0.1 #376] FX-9: sound 27 with the sound on (k 0, 2), none off (k 1); the WAND's
// rows, the sound off: none, though E0 dies.
UTEST(effects, EF_15_cone)
{
    const uint8_t levels[3] = {9, 10, 11};
    const int length[3] = {5, 6, 6};
    for (int k = 0; k < 3; k++) {
        big_level = true;
        ASSERT_TRUE(scene("ef15"));
        figs[0].pos.x = 10;
        figs[0].pos.y = 10;
        for (int i = 1; i <= 14; i++) {
            fig_set(i, 1, (uint8_t)(i - 1), 1, 10 + i, 10);
            ASSERT_TRUE(hp_put(1, i - 1, 100));
        }
        g_otc.figure_count = 15;
        CHARACTER c = *g_otc.active;
        c.level = levels[k];
        ITEM it = spell_of(0x90);
        brand_srand(&g_rand, 77);
        size_t live = mem_test_live();
        CHARACTER *t = figure_member_read(&g_otc, &figs[1], 0);
        g_prefs.sound = (uint8_t)(k == 1 ? 0 : 1); // [DR-1.0.1 #376] FX-9
        EXPECT_TRUE(spell_effect_apply(&c, t, &figs[1], &it, &figs[0].pos, &figs[1].pos, 0, 0) ==
                    t);
        EXPECT_STREQ(k == 1 ? "" : "sound 27", rec_text()); // [DR-1.0.1 #376] FX-9
        mem_free(t, NULL);
        EXPECT_EQ(N(live), N(mem_test_live()));
        int d = q_at(77, 0, 4) + 1 + levels[k];
        int hit = 0;
        for (int i = 0; i < 14; i++) {
            int lost = 100 - rec_get(1, i).hp;
            if (lost != 0) {
                hit++;
                EXPECT_TRUE(lost == d || lost == d / 2);
            }
        }
        EXPECT_EQ(N(length[k]), N(hit));
        EXPECT_TRUE(rec_get(1, 0).hp < 100);
        EXPECT_EQ(N(m_after(77, 1 + length[k])), N(g_rand.seed));
    }
    const int16_t views[2] = {21 + 19 * BIG_W, VIEW_X + VIEW_Y * BIG_W};
    for (int k = 0; k < 2; k++) {
        big_level = true;
        ASSERT_TRUE(scene("ef15w"));
        figs[0].pos.x = 20;
        figs[0].pos.y = 20;
        g_otc.view_cell = views[k];
        enemy_at(1, 23, 21);
        CHARACTER e = rec_of(1, 0);
        e.hp = 1;
        e.xp_value = 0x20;
        ASSERT_TRUE(rec_put(1, 0, &e));
        CHARACTER c = *g_otc.active;
        c.level = 10;
        c.xp = 0;
        ITEM it = spell_of(0x90);
        it.damage_sm = (DICE){6, 6, 0};
        size_t live = mem_test_live();
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] FX-9: the sound off
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_TRUE(rec_get(1, 0).hp < 1);
        EXPECT_EQ(N(0), N(figs[1].alive));
        EXPECT_EQ(N(0x20), N(c.xp));
    }
}

// EF-16: STICKS TO SNAKES (60h) at L 3: the member draw, 3Ch for 2L on it. MELF'S (7Bh) at L 2 and
// 3: (L / 3 + 1) x 2d4 (1, 2 arrows), the member draw, no save: E0 loses the sum. SCARE (2Dh): a
// caster of L 6 none, no draw; L 2 on a human fighter: the draw, never (the save -1); on an elf of
// level 1 (17 - 1 = 16) and a human cleric (14) at the draw 0: 8 for L, "E0 IS AFRAID."; an elf
// of level 6: the draw, none; an undead elf: no draw (§13's gate). SPOOK (74h) at L 3: the draw
// 19 below 17 + 3: 8 for L; undead: none, no draw. SPARK (67h) at L 3 and 12: 1d3 + min(2L, 20),
// the save draw 0 (none): E0 loses it (figure_spell_damage(..., 4, 0, 0, 1)). [DR-1.0.1 #376]
// FX-10: with the sound on STICKS TO SNAKES and MELF'S sound 26, SPARK 24, SCARE and SPOOK none;
// MELF'S and SPARK with it off (k 1) none.
UTEST(effects, EF_16_others)
{
    CHARACTER c;
    ASSERT_TRUE(eff_scene("ef16", 3, &c));
    ITEM it = spell_of(0x60);
    brand_srand(&g_rand, 77);
    g_prefs.sound = 1; // [DR-1.0.1 #376] FX-10
    EXPECT_TRUE(spell_on_e0(&c, &it));
    EXPECT_STREQ("sound 26", rec_text()); // [DR-1.0.1 #376] FX-10
    EXPECT_EQ(N(6), N(dur_rec(1, 0, 0x3C)));
    EXPECT_EQ(N(m_after(77, 1)), N(g_rand.seed));
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(eff_scene("ef16m", (uint8_t)(2 + k), &c));
        it = spell_of(0x7B);
        brand_srand(&g_rand, 77);
        g_prefs.sound = (uint8_t)(k == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-10
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ(k == 0 ? "sound 26" : "", rec_text()); // [DR-1.0.1 #376] FX-10
        int arrows = 1 + k;
        EXPECT_EQ(N(100 - dice_model(77, 0, 2 * arrows, 4)), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(m_after(77, 2 * arrows + 1)), N(g_rand.seed));
    }
    typedef struct Row {
        uint8_t level, race, elevel, cls;
        uint16_t creature;
        int v;
        bool afraid;
    } Row;
    // [DR-1.0.1 #326] The last row: a caster of L 5 (below 6) on the elf: 17 - 5 / 2 = 15, the
    // draw 0: 8 for 5.
    const Row rows[7] = {{6, 0, 1, 4, 0, -1, false}, {2, 0, 1, 4, 0, 0, false},
                         {2, 4, 1, 4, 0, 0, true},   {2, 0, 1, 1, 0, 0, true},
                         {2, 4, 6, 4, 0, 0, false},  {2, 4, 1, 4, 0x200, -1, false},
                         {5, 4, 1, 4, 0, 0, true}};
    for (int k = 0; k < 7; k++) {
        ASSERT_TRUE(eff_scene("ef16s", rows[k].level, &c));
        CHARACTER e = rec_get(1, 0);
        e.race = rows[k].race;
        e.level = rows[k].elevel;
        e.class_bits = rows[k].cls;
        e.creature_bits = rows[k].creature;
        ASSERT_TRUE(rec_put(1, 0, &e));
        it = spell_of(0x2D);
        uint16_t s = rows[k].v < 0 ? 77 : seed_then(0, 1, rows[k].v);
        brand_srand(&g_rand, s);
        g_prefs.sound = 1; // [DR-1.0.1 #376] FX-10
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] FX-10
        EXPECT_EQ(N(rows[k].afraid ? rows[k].level : -1), N(dur_rec(1, 0, 8)));
        EXPECT_EQ(N(rows[k].v < 0 ? s : m_after(s, 1)), N(g_rand.seed));
        EXPECT_TRUE(line_any(rows[k].afraid ? "E0 IS AFRAID." : "E0 IS UNEFFECTED.", 0x0F));
    }
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(eff_scene("ef16p", 3, &c));
        if (k == 1) {
            CHARACTER e = rec_get(1, 0);
            e.creature_bits = 0x200;
            ASSERT_TRUE(rec_put(1, 0, &e));
        }
        it = spell_of(0x74);
        uint16_t s = k == 0 ? seed_then(0, 1, 19) : 77;
        brand_srand(&g_rand, s);
        g_prefs.sound = 1; // [DR-1.0.1 #376] FX-10
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] FX-10
        EXPECT_EQ(N(k == 0 ? 3 : -1), N(dur_rec(1, 0, 8)));
        EXPECT_EQ(N(k == 0 ? m_after(s, 1) : s), N(g_rand.seed));
    }
    const uint8_t levels[2] = {3, 12};
    const int bonus[2] = {6, 20};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(eff_scene("ef16k", levels[k], &c));
        it = spell_of(0x67);
        const Q q[2] = {ANY, {20, 0, 0}};
        uint16_t s = seed_q(q, 2);
        brand_srand(&g_rand, s);
        g_prefs.sound = (uint8_t)(k == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-10
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_STREQ(k == 0 ? "sound 24" : "", rec_text()); // [DR-1.0.1 #376] FX-10
        EXPECT_EQ(N(100 - (q_at(s, 0, 3) + 1 + bonus[k])), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(m_after(s, 2)), N(g_rand.seed));
    }
}

// ------------------------------------------------------------------------------ ED: OVL18

// ED-1: magic resistance 30 with the draw 29: "THE E0 IS UNAFFECTED." and nothing else (no charge
// spent, no SLOW); 30: the slots run (charges 10 - 1 - 3 - 1, 30h for L + 3); MR 0: no draw.
UTEST(effects, ED_1_resistance)
{
    for (int k = 0; k < 3; k++) {
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed1", 1, &u));
        ASSERT_TRUE(e0_put(0, 0, 10, (uint8_t)(k == 2 ? 0 : 30)));
        ITEM it = spell_of(0x0D);
        it.effects[0].flags = 1;
        it.charges = 10;
        const Q q[1] = {{100, k == 0 ? 29 : 30, k == 0 ? 29 : 30}};
        uint16_t s = seed_q(q, 1);
        brand_srand(&g_rand, s);
        item_on_e0(&u, &it);
        EXPECT_EQ(N(k == 0 ? 10 : 5), N(it.charges));
        EXPECT_EQ(N(k == 0 ? -1 : 4), N(dur_rec(1, 0, 0x30)));
        EXPECT_EQ(N(k == 2 ? s : m_after(s, 1)), N(g_rand.seed));
        if (k == 0) {
            EXPECT_TRUE(line_any("THE E0 IS UNAFFECTED.", 0x0F));
        }
    }
    // [DR-1.0.1 #317] Review cycle 1 (finding 4): target NULL (a mode-0 use): no resistance draw,
    // the slots run (DETECT MAGIC's 13h for 2L on the user, charges 10 - 1 - 3 - 1).
    CHARACTER u;
    ASSERT_TRUE(eff_scene("ed1n", 1, &u));
    ITEM it = spell_of(0x2E);
    it.effects[0].flags = 1;
    it.charges = 10;
    brand_srand(&g_rand, 77);
    size_t live = mem_test_live();
    item_effects_apply(&u, NULL, NULL, &it, &figs[0].pos, 0);
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(77), N(g_rand.seed));
    EXPECT_EQ(N(2), N(dur_of(&u, 0x13)));
    EXPECT_EQ(N(5), N(it.charges));
}

// ED-2: GD-1.0.1 PD-28: SPIRITUAL HAMMER (52h) by a user of L 6 with damage count 0: a hit (the
// attack draw 19) deals 2 with no draw for it (the projectile's hit sound, the attack's and the
// member's draws only), the user gets 3Dh for L + 3; the strike (93h): no 3Dh; 1d1: dice_roll's
// draw after the projectile's, 1 damage; a miss (the draw 0): "THE HAMMER MISSES.", no damage.
UTEST(effects, ED_2_hammer)
{
    typedef struct Row {
        uint8_t effect, count;
        int v;
        int hp, draws, hammer;
    } Row;
    const Row rows[4] = {{0x52, 0, 19, 98, 3, 9},
                         {0x93, 0, 19, 98, 3, -1},
                         {0x52, 1, 19, 99, 4, 9},
                         {0x52, 0, 0, 100, 2, 9}};
    for (int k = 0; k < 4; k++) {
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed2", 6, &u));
        ITEM it = spell_of(rows[k].effect);
        if (rows[k].count != 0) {
            it.damage_sm = (DICE){1, 1, 0};
        }
        uint16_t s = seed_then(1 + rows[k].count, 1, rows[k].v);
        brand_srand(&g_rand, s);
        item_on_e0(&u, &it);
        EXPECT_EQ(N(rows[k].hp), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(m_after(s, rows[k].draws)), N(g_rand.seed));
        EXPECT_EQ(N(rows[k].hammer), N(dur_of(&u, 0x3D)));
        if (rows[k].v == 0) {
            EXPECT_TRUE(line_any("THE HAMMER MISSES.", 0x0F));
        }
    }
}

// ED-3: the slot loop on the user (L 4): BLINK (7Ch) in slot 0, none in 1, BLUR (79h) in 2, SHIELD
// (6Ch) of flags 88h in 3, DETECT MAGIC (2Eh) in 4: 34h for L, 0Ch for L + 3, no 37h, 13h for 2L;
// flags 80h on slots 0, 2 and 4, slot 3's 88h and slot 1's 0 kept.
UTEST(effects, ED_3_slots)
{
    CHARACTER u;
    ASSERT_TRUE(eff_scene("ed3", 4, &u));
    ITEM it = spell_of(0x7C);
    it.effects[2].effect = 0x79;
    it.effects[3].effect = 0x6C;
    it.effects[3].flags = 0x88;
    it.effects[4].effect = 0x2E;
    item_on_e0(&u, &it);
    EXPECT_EQ(N(4), N(dur_of(&u, 0x34)));
    EXPECT_EQ(N(7), N(dur_of(&u, 0x0C)));
    EXPECT_EQ(N(-1), N(dur_of(&u, 0x37)));
    EXPECT_EQ(N(8), N(dur_of(&u, 0x13)));
    const uint8_t flags[5] = {0x80, 0, 0x80, 0x88, 0x80};
    for (int i = 0; i < 5; i++) {
        EXPECT_EQ(N(flags[i]), N(it.effects[i].flags));
    }
}

// ED-4: the charges of DETECT MAGIC (2Eh) with slot flags 1, 2, 3 and 0 from 40: 35, 33, 33, 40
// (§13); traits 20h and flags 1 from 5, 82h and 83h: 0, 7Dh, 7Eh, the self-destruct at 0 and 7Eh
// (id 0, "THE WAND OF Z SELF-DESTRUCTS" in 4), not at 7Dh; 5 without 20h: 0, no self-destruct.
UTEST(effects, ED_4_charges)
{
    const uint8_t flags[4] = {1, 2, 3, 0};
    const int want[4] = {35, 33, 33, 40};
    for (int k = 0; k < 4; k++) {
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed4", 1, &u));
        ITEM it = spell_of(0x2E);
        it.id = 16;
        it.effects[0].flags = flags[k];
        it.charges = 40;
        item_on_e0(&u, &it);
        EXPECT_EQ(N(want[k]), N(it.charges));
        EXPECT_EQ(N(16), N(it.id));
    }
    typedef struct Row {
        uint8_t traits, start, end;
        bool gone;
    } Row;
    const Row rows[4] = {
        {0x20, 5, 0, true}, {0x20, 0x82, 0x7D, false}, {0x20, 0x83, 0x7E, true}, {0, 5, 0, false}};
    for (int k = 0; k < 4; k++) {
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed4b", 1, &u));
        ITEM it = spell_of(0x2E);
        snprintf(it.name, sizeof it.name, "WAND OF Z");
        it.id = 16;
        it.traits = rows[k].traits;
        it.effects[0].flags = 1;
        it.charges = rows[k].start;
        item_on_e0(&u, &it);
        EXPECT_EQ(N(rows[k].end), N(it.charges));
        EXPECT_EQ(N(rows[k].gone ? 0 : 16), N(it.id));
        EXPECT_EQ(rows[k].gone, g_otc.msg_line > 0 && line_any("THE WAND OF Z SELF-DESTRUCTS", 4));
    }
}

// ED-5: HASTE (0Eh) on E0 with SLOW (30h): "E0 IS UN-SLOWED.", 30h removed; without: "E0 IS
// HASTED.", 1Dh for L; SLOW (0Dh) on E0 with 1Dh: "E0 IS UN-HASTED.", 1Dh removed; without: "E0 IS
// SLOWED.", 30h for L + 3.
UTEST(effects, ED_5_haste_slow)
{
    typedef struct Row {
        const char *text;
        int dur;
        uint8_t effect, has, code;
    } Row;
    const Row rows[4] = {{"E0 IS UN-SLOWED.", -1, 0x0E, 0x30, 0x30},
                         {"E0 IS HASTED.", 2, 0x0E, 0, 0x1D},
                         {"E0 IS UN-HASTED.", -1, 0x0D, 0x1D, 0x1D},
                         {"E0 IS SLOWED.", 5, 0x0D, 0, 0x30}};
    for (int k = 0; k < 4; k++) {
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed5", 2, &u));
        ASSERT_TRUE(e0_put(rows[k].has, 0, 10, 0));
        ITEM it = spell_of(rows[k].effect);
        item_on_e0(&u, &it);
        EXPECT_EQ(N(rows[k].dur), N(dur_rec(1, 0, rows[k].code)));
        EXPECT_TRUE(line_any(rows[k].text, 0x0F));
    }
}

// ED-6: AD-9 STONESKIN (8Ah) by a user of L 4 on E0, whose record gains hp + 5 through the file
// after the target's copy is read: 35h for 1d4 + L / 2 + 1 written, the outside hp kept (GD-1.0.1
// PD-59: a whole-record write would restore 100); with no outside change: the same 35h, hp 100.
UTEST(effects, ED_6_stoneskin)
{
    for (int k = 0; k < 2; k++) {
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed6", 4, &u));
        ITEM it = spell_of(0x8A);
        CHARACTER *t = figure_member_read(&g_otc, &figs[1], 0);
        if (k == 0) {
            ASSERT_TRUE(hp_put(1, 0, 105));
        }
        brand_srand(&g_rand, 77);
        item_effects_apply(&u, t, &figs[1], &it, &figs[0].pos, 0);
        mem_free(t, NULL);
        CHARACTER e = rec_get(1, 0);
        EXPECT_EQ(N(k == 0 ? 105 : 100), N(e.hp));
        EXPECT_EQ(N(q_at(77, 0, 4) + 1 + 2 + 1), N(dur_of(&e, 0x35)));
    }
}

// ED-7: AD-9 REMOVE CURSE (59h) on a figure whose member 0 has 0Eh, 0Fh and 10h (the copy read
// with them): all three gone from the record after the merged write (GD-1.0.1 PD-59: a
// whole-record write would restore them). [DR-1.0.1 #317] Review cycle 1 (finding 2): on E0 of two
// members, member 1 cursed too (gone: figure_condition_remove's write, which the merged write of
// member 0 leaves); on the caster's own figure (HERO, the user's record); on another of ours (M1's
// figure, (5, 4)).
UTEST(effects, ED_7_remove_curse)
{
    const uint8_t curses[4] = {0x0E, 0x0F, 0x10, 0};
    for (int k = 0; k < 3; k++) {
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed7", 4, &u));
        int side = k == 0 ? 1 : 0;
        int first = k == 2 ? 1 : 0;
        FIGURE *f = NULL;
        if (k == 0) {
            enemy_at(2, 5, 3);
            ASSERT_TRUE(conds_put(1, 1, curses));
            f = &figs[1];
        } else if (k == 1) {
            f = &figs[0];
        } else {
            fig_set(2, 0, 1, 1, 5, 4);
            g_otc.figure_count = 3;
            f = &figs[2];
        }
        ASSERT_TRUE(conds_put(side, first, curses));
        if (k == 1) {
            (void)combat_active_read(&g_otc, &figs[0]);
            u = *g_otc.active;
        }
        ITEM it = spell_of(0x59);
        CHARACTER *t = figure_member_read(&g_otc, f, 0);
        size_t live = mem_test_live();
        item_effects_apply(&u, t, f, &it, &figs[0].pos, 0);
        EXPECT_EQ(N(live), N(mem_test_live()));
        mem_free(t, NULL);
        for (int i = 0; i < 3; i++) {
            EXPECT_EQ(N(0), N(slots_rec(side, first, curses[i])));
            if (k == 0) {
                EXPECT_EQ(N(0), N(slots_rec(1, 1, curses[i])));
            }
        }
    }
}

// ED-8: the cures 4Ch, 5Ch, 61h and the POTION (1) with 1d8: E0 (hp 10) healed by the roll through
// figure_hp_adjust, one draw; the causes 4Dh, 5Dh, 62h with 1d8: the roll, then the touch's attack
// draw: 19 hits (hp 100 less the roll), 0 misses (100).
UTEST(effects, ED_8_cures_causes)
{
    const uint8_t cures[4] = {0x4C, 0x5C, 0x61, 1};
    for (int k = 0; k < 4; k++) {
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed8", 3, &u));
        ASSERT_TRUE(hp_put(1, 0, 10));
        ITEM it = spell_of(cures[k]);
        it.damage_sm = (DICE){8, 1, 0};
        brand_srand(&g_rand, 77);
        item_on_e0(&u, &it);
        EXPECT_EQ(N(10 + q_at(77, 0, 8) + 1), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(m_after(77, 1)), N(g_rand.seed));
    }
    const uint8_t causes[3] = {0x4D, 0x5D, 0x62};
    for (int k = 0; k < 6; k++) {
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed8b", 3, &u));
        ITEM it = spell_of(causes[k % 3]);
        it.damage_sm = (DICE){8, 1, 0};
        bool hit = k < 3;
        uint16_t s = seed_then(1, 1, hit ? 19 : 0);
        brand_srand(&g_rand, s);
        item_on_e0(&u, &it);
        EXPECT_EQ(N(hit ? 100 - (q_at(s, 0, 8) + 1) : 100), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(m_after(s, 2)), N(g_rand.seed));
    }
}

// ED-10: BLESS (4Bh) at the cursor (8, 2), no target: the y-stepping columns' last cells (7, 3),
// (4, 7) and (1, 11) blessed (0Bh for 6), the cursor's own cell not (GD §13, kept); ED-11: at (2,
// 9) the columns run below the 13 x 13 level and left of it (indexes past the cells counted not
// visible, nothing read: ASan), the in-cells (1, 10) blessed.
UTEST(effects, ED_10_stepped)
{
    CHARACTER u;
    ASSERT_TRUE(eff_scene("ed10", 1, &u));
    fig_set(1, 1, 0, 1, 7, 3);
    fig_set(2, 0, 1, 1, 4, 7);
    fig_set(3, 0, 2, 1, 1, 11);
    fig_set(4, 1, 1, 1, 8, 2);
    g_otc.figure_count = 5;
    g_otc.target_x = 8;
    g_otc.target_y = 2;
    ITEM it = spell_of(0x4B);
    item_effects_apply(&u, NULL, NULL, &it, &figs[0].pos, 0);
    EXPECT_EQ(N(6), N(dur_rec(1, 0, 0x0B)));
    EXPECT_EQ(N(6), N(dur_rec(0, 1, 0x0B)));
    EXPECT_EQ(N(6), N(dur_rec(0, 2, 0x0B)));
    EXPECT_EQ(N(-1), N(dur_rec(1, 1, 0x0B)));

    ASSERT_TRUE(eff_scene("ed11", 1, &u));
    fig_set(1, 1, 0, 1, 1, 10);
    g_otc.target_x = 2;
    g_otc.target_y = 9;
    size_t live = mem_test_live();
    item_effects_apply(&u, NULL, NULL, &it, &figs[0].pos, 0);
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(6), N(dur_rec(1, 0, 0x0B)));
}

// ED-12: a NULL target_fig: the stack position's x and y are the target cursor's (6, 6) and its
// other fields are never read (ASan): DIMENSION DOOR (83h) with no target moves the user's
// position there, its level kept.
UTEST(effects, ED_12_no_figure)
{
    CHARACTER u;
    ASSERT_TRUE(eff_scene("ed12", 1, &u));
    g_otc.target_x = 6;
    g_otc.target_y = 6;
    ITEM it = spell_of(0x83);
    size_t live = mem_test_live();
    item_effects_apply(&u, NULL, NULL, &it, &figs[0].pos, 0);
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(6), N(figs[0].pos.x));
    EXPECT_EQ(N(6), N(figs[0].pos.y));
    EXPECT_EQ(N(1), N(figs[0].pos.level));
}

// ED-9: CP_316 UA-2's explosions of OVL18. [DR-1.0.1 #317] Review cycle 1 (finding 1): 10'
// INVISIBILITY (7Dh) at E0 (5, 3): the projectile kind 6 (entry 4, 6 frames) from HERO's cell,
// the praystrm explosion (1, 1); condition 6 (0 rounds) and figure flags bit 0 on the figures of
// the visible 3 x 3, either side: E0, M1 (4, 4), E1 (6, 4); E2 on (4, 2) walled out of sight and E3
// on (7, 4), visible but outside, untouched. PRAYER (58h) by a user of L 4 on HERO's own figure (5,
// 5) with side 0, then 1: the explosion (4, 0) there, then over the kept 7 x 6 view from (2, 2):
// 29h for L on side's figures, 24h on the others: HERO, M1 on the last cell (8, 7) and E0 (5, 3);
// E1 on (9, 7) and E2 on (8, 8), visible but past the last column and row, untouched.
UTEST(effects, ED_9_invisibility_prayer)
{
    CHARACTER u;
    ASSERT_TRUE(eff_scene("ed9", 4, &u));
    fig_set(2, 0, 1, 1, 4, 4);
    fig_set(3, 1, 1, 1, 6, 4);
    fig_set(4, 1, 2, 1, 4, 2);
    fig_set(5, 1, 3, 1, 7, 4);
    g_otc.figure_count = 6;
    walled(4, 2);
    ITEM it = spell_of(0x7D);
    size_t live = mem_test_live();
    item_on_e0(&u, &it);
    EXPECT_EQ(N(live), N(mem_test_live()));
    const int in[6][3] = {{0, 0, 0}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}, {1, 2, 0}, {1, 3, 0}};
    for (int i = 0; i < 6; i++) {
        EXPECT_EQ(N(in[i][2] != 0 ? 0 : -1), N(dur_rec(in[i][0], in[i][1], 0x06)));
        EXPECT_EQ(N(in[i][2]), N(figs[i].flags & 0x01));
    }
    EXPECT_TRUE(proj_is(5, 5, 4, 6));
    EXPECT_TRUE(blast_is(5, 3, 1, 1));

    for (int16_t side = 0; side < 2; side++) {
        ASSERT_TRUE(eff_scene("ed9b", 4, &u));
        fig_set(2, 0, 1, 1, 8, 7);
        fig_set(3, 1, 1, 1, 9, 7);
        fig_set(4, 1, 2, 1, 8, 8);
        g_otc.figure_count = 5;
        int16_t vc = g_otc.view_cell;
        it = spell_of(0x58);
        CHARACTER *t = figure_member_read(&g_otc, &figs[0], 0);
        live = mem_test_live();
        g_prefs.sound = (uint8_t)(side == 0 ? 1 : 0); // [DR-1.0.1 #376] FX-15
        item_effects_apply(&u, t, &figs[0], &it, &figs[0].pos, side);
        EXPECT_STREQ(side == 0 ? "sound 23" : "", rec_text()); // [DR-1.0.1 #376] FX-15
        EXPECT_EQ(N(live), N(mem_test_live()));
        mem_free(t, NULL);
        uint8_t own = 0x29;
        uint8_t foe = 0x24;
        EXPECT_EQ(N(vc), N(g_otc.view_cell));
        EXPECT_EQ(N(4), N(dur_rec(0, 0, side == 0 ? own : foe)));
        EXPECT_EQ(N(4), N(dur_rec(0, 1, side == 0 ? own : foe)));
        EXPECT_EQ(N(4), N(dur_rec(1, 0, side == 1 ? own : foe)));
        EXPECT_EQ(N(-1), N(dur_rec(0, 0, side == 0 ? foe : own)));
        for (int k = 1; k < 3; k++) {
            EXPECT_EQ(N(-1), N(dur_rec(1, k, own)));
            EXPECT_EQ(N(-1), N(dur_rec(1, k, foe)));
        }
        EXPECT_TRUE(blast_is(5, 5, 4, 0));
    }
}

// The rows' draws: -1 any, else the quotient of 20; -2 ends the list.
enum { ED_ANY = -1, ED_END = -2, ED_SKIP = -1000 };

// A row's stream: draw k meets q[k] (any, or that quotient of 20), set straight into g_rand.
static uint32_t ed_stream(const int8_t *q)
{
    Q z[8];
    int n = 0;
    for (; n < 8 && q[n] != ED_END; n++) {
        z[n] = q[n] == ED_ANY ? (Q)ANY : (Q){20, q[n], q[n]};
    }
    uint32_t s = n == 0 ? 77u : seed32_q(z, n);
    g_rand.seed = s;
    return s;
}

// E0's record with creature_bits, class_bits, foe_bits and condition pre (5 rounds; 0 none).
static bool ed_e0(uint16_t creature, uint8_t cls, uint16_t foe, uint8_t pre)
{
    CHARACTER e = rec_get(1, 0);
    e.creature_bits = creature;
    e.class_bits = cls;
    e.foe_bits = foe;
    if (pre != 0) {
        e.conditions[0].code = pre;
        e.conditions[0].duration = 5;
    }
    return rec_put(1, 0, &e);
}

// ED-13: §13's rows of OVL18, by a user of L 4 on E0 (a warrior of L 1, hp 100: saves 14 by
// category 0, 17 by 4). [DR-1.0.1 #317] Review cycle 1 (finding 1). SLAY LIVING (66h) runs its two
// branches: A, the first's save made (a draw below 14 after the member pick): the death sound,
// hp -10, the second's three picks find no one: 6 draws, "E0 IS SLAIN."; B, both saves failed: 3d6
// off hp, "E0 TAKES n DAMAGE.": 7 draws; C, the first failed and the second made: hp -10, "E0 IS
// SLAIN!": 5 draws. DISPEL EVIL (63h): foe_bits 2 and a touch hit (19): the death sound, hp -10,
// "E0 IS DISSPELLED.", 3 draws; a miss (0) or no bit 2: hp 100, 2 draws. RAISE DEAD (65h) never
// finds a dead member: E0 at hp -3 stays so, the three picks drawn. SNAKE CHARM (51h): foe_bits
// 200h and a save draw of 16: 1Eh for (1d4 + 4) x 10, 2 draws; 17: 1 draw; without the bit none.
// SLOW POISON (15h) at L 5: 23h for the byte of 300, 44, "E0 IS LESS ILL.", the pick drawn. FLAME
// STRIKE (64h) with the item's 2d6 and a save draw of 0: the full roll off hp, 3 draws. POISON
// (2Ah): a touch hit gives 4 for 8 rounds, "E0 IS POISONED."; a miss "E0 IS MISSED.": 2 draws each.
// [DR-1.0.1 #376] FX-13 (CP_376 §4): the sound on but in C. SLAY LIVING's two branches each sound
// 24, A's slaying E0's cry between them (its draw 2); B both 24s; C none, its draws kept; DISPEL
// EVIL's kill the cry alone (draw 2); FLAME STRIKE sound 27; the other rows none.
UTEST(effects, ED_13_kept_rows)
{
    typedef struct {
        const char *text;
        uint8_t effect, level;
        uint16_t foe;
        int16_t hp0;
        int8_t q[8];
        int16_t draws;
        uint8_t code;
        int16_t dur;
        int16_t hp;
    } Row;
    const Row rows[] = {
        {"E0 IS SLAIN.",
         0x66,
         4,
         0,
         100,
         {ED_ANY, 13, ED_ANY, ED_ANY, ED_ANY, ED_ANY, ED_END},
         6,
         0,
         0,
         -10},
        {NULL,
         0x66,
         4,
         0,
         100,
         {ED_ANY, 14, ED_ANY, 14, ED_ANY, ED_ANY, ED_ANY, ED_END},
         7,
         0,
         0,
         ED_SKIP},
        {"E0 IS SLAIN!", 0x66, 4, 0, 100, {ED_ANY, 14, ED_ANY, 13, ED_ANY, ED_END}, 5, 0, 0, -10},
        {"E0 IS DISSPELLED.", 0x63, 4, 2, 100, {ED_ANY, 19, ED_ANY, ED_END}, 3, 0, 0, -10},
        {NULL, 0x63, 4, 2, 100, {ED_ANY, 0, ED_END}, 2, 0, 0, 100},
        {NULL, 0x63, 4, 0, 100, {ED_ANY, 19, ED_END}, 2, 0, 0, 100},
        {NULL, 0x65, 4, 0, -3, {ED_ANY, ED_ANY, ED_ANY, ED_END}, 3, 0, 0, -3},
        {NULL, 0x51, 4, 0x200, 100, {16, ED_ANY, ED_END}, 2, 0x1E, ED_SKIP, 100},
        {NULL, 0x51, 4, 0x200, 100, {17, ED_END}, 1, 0x1E, -1, 100},
        {NULL, 0x51, 4, 0, 100, {ED_END}, 0, 0x1E, -1, 100},
        {"E0 IS LESS ILL.", 0x15, 5, 0, 100, {ED_ANY, ED_END}, 1, 0x23, 44, 100},
        {NULL, 0x64, 4, 0, 100, {ED_ANY, ED_ANY, 0, ED_END}, 3, 0, 0, ED_SKIP},
        {"E0 IS POISONED.", 0x2A, 4, 0, 100, {ED_ANY, 19, ED_END}, 2, 0x04, 8, 100},
        {"E0 IS MISSED.", 0x2A, 4, 0, 100, {ED_ANY, 0, ED_END}, 2, 0x04, -1, 100},
    };
    for (size_t k = 0; k < COUNT(rows); k++) {
        const Row *r = &rows[k];
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed13", r->level, &u));
        ASSERT_TRUE(hp_put(1, 0, r->hp0));
        ASSERT_TRUE(ed_e0(0, 4, r->foe, 0));
        ITEM it = spell_of(r->effect);
        if (r->effect == 0x64) {
            it.damage_sm = (DICE){6, 2, 0};
        }
        uint32_t s = ed_stream(r->q);
        size_t live = mem_test_live();
        g_prefs.sound = (uint8_t)(k == 2 ? 0 : 1); // [DR-1.0.1 #376] FX-13
        item_on_e0(&u, &it);
        // [DR-1.0.1 #376] FX-13
        char rec_want[48] = "";
        if (k == 0) {
            snprintf(rec_want, sizeof rec_want, "sound 24 %s sound 24", cry_at(s, 2));
        } else if (k == 1) {
            snprintf(rec_want, sizeof rec_want, "sound 24 sound 24");
        } else if (k == 3) {
            snprintf(rec_want, sizeof rec_want, "%s", cry_at(s, 2));
        } else if (k == 11) {
            snprintf(rec_want, sizeof rec_want, "sound 27");
        }
        EXPECT_STREQ(rec_want, rec_text());
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(m_after(s, r->draws)), N(g_rand.seed));
        int16_t hp = rec_get(1, 0).hp;
        if (r->hp != ED_SKIP) {
            EXPECT_EQ(N(r->hp), N(hp));
        }
        if (r->code != 0) {
            int want = r->dur;
            if (want == ED_SKIP) {
                want = (q32_at(s, 1, 4) + 1 + 4) * 10;
            }
            EXPECT_EQ(N(want), N(dur_rec(1, 0, r->code)));
        }
        if (r->text != NULL) {
            EXPECT_TRUE(line_any(r->text, 0x0F));
        }
        if (k == 1) {
            int d = q32_at(s, 4, 6) + q32_at(s, 5, 6) + q32_at(s, 6, 6) + 3;
            EXPECT_EQ(N(100 - d), N(hp));
            char text[40];
            snprintf(text, sizeof text, "E0 TAKES %d DAMAGE.", d);
            EXPECT_TRUE(line_any(text, 0x0F));
        }
        if (k == 11) {
            EXPECT_EQ(N(100 - dice_from(s, 2, 6)), N(hp));
        }
    }
}

// ED-14: OVL18's conditions, by a user of L 4 (8Dh also of L 1) on E0 (warrior of L 1 unless a
// row says mage, 20h; saves 14 by category 0, 17 by 4, a mage's 12 by 4): each row's draws (-1
// any, else the quotient of 20: the save just below and at the number), the condition on E0's
// record or the user's buffer with its rounds (-1 none), the line, the draws counted.
// [DR-1.0.1 #317] Review cycle 1 (finding 1). [DR-1.0.1 #376] FX-14: SHOCKING GRASP's sound 26 at
// the miss with the sound on; at the hit with it off none.
UTEST(effects, ED_14_conditions)
{
    typedef struct {
        const char *text;
        uint8_t effect, level;
        uint16_t creature;
        uint8_t cls, pre;
        int8_t q[8];
        int16_t draws;
        bool user;
        uint8_t code;
        int16_t dur;
        int16_t hp;
    } Row;
    const Row rows[] = {
        {"E0 IS HELD.", 0x80, 4, 0x400, 4, 0, {16, ED_END}, 1, false, 0x1E, 7, 100},
        {"E0 IS UNEFFECTED.", 0x80, 4, 0, 4, 0, {ED_END}, 0, false, 0x1E, -1, 100},
        {NULL, 0x81, 4, 0, 4, 0, {ED_END}, 0, true, 0x27, 0, 100},
        {"E0 IS CHARMED.", 0x82, 4, 0, 4, 0, {16, ED_END}, 1, false, 0x02, 0, 100},
        {NULL, 0x82, 4, 0, 4, 0, {17, ED_END}, 1, false, 0x02, -1, 100},
        {"E0 IS CONFUSED.", 0x27, 4, 0, 4, 0, {18, ED_END}, 1, false, 0x0D, 6, 100},
        {NULL, 0x27, 4, 0, 4, 0, {19, ED_END}, 1, false, 0x0D, -1, 100},
        {"E0 IS AFRAID.", 0x84, 4, 0, 4, 0, {16, ED_END}, 1, false, 0x08, 4, 100},
        {NULL, 0x84, 4, 0, 4, 0, {17, ED_END}, 1, false, 0x08, -1, 100},
        {"E0 IS CLUMSY.", 0x86, 4, 0, 4, 0, {16, ED_END}, 1, false, 0x0D, 6, 100},
        {NULL, 0x86, 4, 0, 4, 0, {17, ED_END}, 1, false, 0x0D, -1, 100},
        {NULL, 0x88, 4, 0, 4, 0, {ED_END}, 0, true, 0x20, 4, 100},
        {"E0 IS CURSED.", 0x5A, 4, 0, 4, 0, {ED_END}, 0, false, 0x0F, 40, 100},
        {"E0 IS SLAIN.", 0x89, 4, 0, 4, 0, {12, ED_ANY, ED_ANY, ED_END}, 3, false, 0, 0, -10},
        {NULL, 0x89, 4, 0, 4, 0, {13, ED_END}, 1, false, 0, 0, 100},
        {"E0 IS ENFEEBLED.", 0x8C, 4, 0, 0x20, 0, {ED_ANY, 13, ED_END}, 2, false, 0x17, 0, 100},
        {NULL, 0x8C, 4, 0, 0x20, 0, {ED_ANY, 14, ED_END}, 2, false, 0x17, -1, 100},
        {NULL, 0x8C, 4, 0, 4, 0, {ED_ANY, ED_END}, 1, false, 0x17, -1, 100},
        {"E0 IS HELD.", 0x91, 4, 0, 4, 0, {16, ED_END}, 1, false, 0x1E, 7, 100},
        {NULL, 0x91, 4, 0, 4, 0, {17, ED_END}, 1, false, 0x1E, -1, 100},
        {NULL, 0x8D, 4, 0, 4, 0, {0, ED_END}, 1, false, 0x0D, -1, 100},
        {"E0 IS CONFUSED.", 0x8D, 1, 0, 4, 0, {18, ED_END}, 1, false, 0x0D, 3, 100},
        {NULL, 0x8D, 1, 0, 4, 0, {19, ED_END}, 1, false, 0x0D, -1, 100},
        {"E0 IS CURSED.", 0x92, 4, 0, 4, 0, {ED_END}, 0, false, 0x0E, 40, 100},
        {"E0 IS HELD.", 0x0F, 4, 0, 4, 0, {16, ED_END}, 1, false, 0x1E, 7, 100},
        {NULL, 0x0F, 4, 0, 4, 0, {17, ED_END}, 1, false, 0x1E, -1, 100},
        {NULL, 0x1E, 4, 0, 4, 0, {ED_ANY, ED_END}, 1, false, 0x2C, 4, 100},
        {NULL, 0x1F, 4, 0, 4, 0, {ED_ANY, ED_END}, 1, false, 0x2B, 4, 100},
        {"E0 IS CURED.", 0x53, 4, 0, 4, 0x01, {ED_ANY, ED_END}, 1, false, 0x01, -1, 100},
        {"E0 IS FEELS LESS ILL.", 0x55, 4, 0, 4, 0x05, {ED_ANY, ED_END}, 1, false, 0x05, -1, 100},
        {"E0 IS CURED.", 0x5B, 4, 0, 4, 0x22, {ED_ANY, ED_END}, 1, false, 0x22, -1, 100},
        {"E0 IS CURED.", 0x14, 4, 0, 4, 0x04, {ED_ANY, ED_END}, 1, false, 0x04, -1, 100},
        {NULL, 0x54, 4, 0, 4, 0, {14, ED_ANY, ED_ANY, 0, ED_END}, 4, false, 0x01, 0, 100},
        {"E0 IS BLINDED.", 0x54, 4, 0, 4, 0, {15, ED_ANY, 19, ED_END}, 3, false, 0x01, 0, 100},
        {NULL, 0x54, 4, 0, 4, 0, {15, ED_ANY, 0, ED_END}, 3, false, 0x01, -1, 100},
        {"E0 IS DISEASED.", 0x56, 4, 0, 4, 0, {ED_ANY, 19, ED_END}, 2, false, 0x05, 1, 100},
        {NULL, 0x56, 4, 0, 4, 0, {ED_ANY, 0, ED_END}, 2, false, 0x05, -1, 100},
        {NULL, 0x7C, 4, 0, 4, 0, {ED_END}, 0, true, 0x34, 4, 100},
        {"YOU MISS, BUT THE SPELL REMAINS IN EFFECT.",
         0x6D,
         4,
         0,
         4,
         0,
         {ED_ANY, 0, ED_END},
         2,
         true,
         0x3E,
         0,
         100},
        {NULL, 0x6D, 4, 0, 4, 0, {ED_ANY, 19, ED_ANY, 0, ED_END}, 4, true, 0x3E, -1, ED_SKIP},
    };
    for (size_t k = 0; k < COUNT(rows); k++) {
        const Row *r = &rows[k];
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed14", r->level, &u));
        ASSERT_TRUE(ed_e0(r->creature, r->cls, 0, r->pre));
        ITEM it = spell_of(r->effect);
        uint32_t s = ed_stream(r->q);
        size_t live = mem_test_live();
        bool grasp_miss = r->effect == 0x6D && r->dur == 0; // [DR-1.0.1 #376] FX-14
        g_prefs.sound = (uint8_t)(grasp_miss ? 1 : 0);
        item_on_e0(&u, &it);
        if (r->effect == 0x6D) {
            EXPECT_STREQ(grasp_miss ? "sound 26" : "", rec_text()); // [DR-1.0.1 #376] FX-14
        }
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(m_after(s, r->draws)), N(g_rand.seed));
        if (r->code != 0) {
            EXPECT_EQ(N(r->dur), N(r->user ? dur_of(&u, r->code) : dur_rec(1, 0, r->code)));
        }
        if (r->text != NULL) {
            EXPECT_TRUE(line_any(r->text, 0x0F));
        }
        CHARACTER e = rec_get(1, 0);
        if (r->hp != ED_SKIP) {
            EXPECT_EQ(N(r->hp), N(e.hp));
        } else {
            EXPECT_EQ(N(100 - (q32_at(s, 0, 8) + 1 + 4)), N(e.hp));
        }
        if (r->effect == 0x8C) {
            EXPECT_EQ(N(r->dur == 0 ? 3 : 0), N(e.abilities[1]));
        }
        if (k != 0 && r->code != 0 && r->dur == -1 && r->pre == 0) {
            // The miss and failed-save rows: no other condition either.
            EXPECT_EQ(N(0), N(e.conditions[0].code));
        }
    }
}

// ------------------------------------------------------- the mutation audit's ends (#326)

// ED-15: [DR-1.0.1 #326] OVL18's guards, by a user of L 4 on E0 (a warrior of L 1, hp 100: saves
// 14 by category 0, 17 by 4): FEAR (84h) and HOLD MONSTER (91h) on creature_bits 1 (not 400h), the
// save draw 16: 8 for 4, 1Eh for 7; HOLD PERSON (0Fh) on immunity 8000h (not the mind's 4000h):
// 1Eh for 7 and its projectile kind 8 (entry 6, 6 frames) from HERO's cell; CHARM MONSTER (82h) on
// an elf (save 19) immune in mind (4000h), the draw 0: none, "E0 IS UNEFFECTED."; SLAY LIVING (66h)
// on immunity 4000h (both saves of kind 7: 0), the draws {pick, 13, pick, 13, 3d6}: no slaying, the
// 3d6 off hp, "E0 TAKES n DAMAGE."; RAISE DEAD (65h) on the living E0: its projectile kind 8, the
// member draw, hp kept.
UTEST(effects, ED_15_ends)
{
    typedef struct {
        uint8_t effect, race;
        uint16_t creature, immunity;
        int8_t q[8];
        int16_t draws;
        uint8_t code;
        int16_t dur;
        const char *text;
    } Row;
    const Row rows[] = {
        {0x84, 0, 0x001, 0, {16, ED_END}, 1, 0x08, 4, "E0 IS AFRAID."},
        {0x91, 0, 0x001, 0, {16, ED_END}, 1, 0x1E, 7, "E0 IS HELD."},
        {0x0F, 0, 0, 0x8000, {16, ED_END}, 1, 0x1E, 7, "E0 IS HELD."},
        {0x82, 4, 0, 0x4000, {0, ED_END}, 1, 0x02, -1, "E0 IS UNEFFECTED."},
        {0x66,
         0,
         0,
         0x4000,
         {ED_ANY, 13, ED_ANY, 13, ED_ANY, ED_ANY, ED_ANY, ED_END},
         7,
         0,
         0,
         NULL},
        {0x65, 0, 0, 0, {ED_ANY, ED_END}, 1, 0, 0, NULL},
    };
    for (size_t k = 0; k < COUNT(rows); k++) {
        const Row *r = &rows[k];
        CHARACTER u;
        ASSERT_TRUE(eff_scene("ed15", 4, &u));
        CHARACTER e = rec_get(1, 0);
        e.race = r->race;
        e.creature_bits = r->creature;
        e.immunity = r->immunity;
        ASSERT_TRUE(rec_put(1, 0, &e));
        ITEM it = spell_of(r->effect);
        uint32_t s = ed_stream(r->q);
        size_t live = mem_test_live();
        item_on_e0(&u, &it);
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(m_after(s, r->draws)), N(g_rand.seed));
        if (r->code != 0) {
            EXPECT_EQ(N(r->dur), N(dur_rec(1, 0, r->code)));
        }
        if (r->text != NULL) {
            EXPECT_TRUE(line_any(r->text, 0x0F));
        }
        int16_t hp = rec_get(1, 0).hp;
        if (r->effect == 0x66) {
            int d = q32_at(s, 4, 6) + q32_at(s, 5, 6) + q32_at(s, 6, 6) + 3;
            EXPECT_EQ(N(100 - d), N(hp));
            char text[40];
            snprintf(text, sizeof text, "E0 TAKES %d DAMAGE.", d);
            EXPECT_TRUE(line_any(text, 0x0F));
        } else {
            EXPECT_EQ(N(100), N(hp));
        }
        if (r->effect == 0x0F || r->effect == 0x65) {
            EXPECT_TRUE(proj_is(5, 5, 6, 6));
        }
    }
}

// ED-16: [DR-1.0.1 #326] 10' INVISIBILITY (7Dh) at E0 (5, 3) with E1 on (6, 2), the area's first
// row, visible: 6 for 0 rounds on both and the figure flag on E1; PRAYER (58h) by a user of L 4 on
// HERO's figure (side 0) with E1 on (3, 3), inside the view but out of sight: E0 24h for 4, E1
// neither 24h nor 29h.
UTEST(effects, ED_16_areas)
{
    CHARACTER u;
    ASSERT_TRUE(eff_scene("ed16", 4, &u));
    fig_set(2, 1, 1, 1, 6, 2);
    g_otc.figure_count = 3;
    ITEM it = spell_of(0x7D);
    item_on_e0(&u, &it);
    EXPECT_EQ(N(0), N(dur_rec(1, 0, 0x06)));
    EXPECT_EQ(N(0), N(dur_rec(1, 1, 0x06)));
    EXPECT_EQ(N(1), N(figs[2].flags & 0x01));

    ASSERT_TRUE(eff_scene("ed16b", 4, &u));
    fig_set(2, 1, 1, 1, 3, 3);
    g_otc.figure_count = 3;
    walled(3, 3);
    cells[3 * LW + 3].flags = 0;
    it = spell_of(0x58);
    CHARACTER *t = figure_member_read(&g_otc, &figs[0], 0);
    item_effects_apply(&u, t, &figs[0], &it, &figs[0].pos, 0);
    mem_free(t, NULL);
    EXPECT_EQ(N(4), N(dur_rec(1, 0, 0x24)));
    EXPECT_EQ(N(-1), N(dur_rec(1, 1, 0x24)));
    EXPECT_EQ(N(-1), N(dur_rec(1, 1, 0x29)));
}

// EF-17: [DR-1.0.1 #326] a caster of L 3 at E0 (5, 3): STINKING CLOUD (78h) on the 3 x 3 only:
// nine entries, none in column 7; GUST OF WIND (7Fh) clears the 3 x 3 only: a cloud at (5, 4)
// gone, one at (5, 5) kept; PROTECTION FROM EVIL (4Eh): 26h for 2L = 6 on E0's member 0 (its
// record), none on record 1; STICKS TO SNAKES (60h) and DETECT UNDEAD (72h): the projectile kind
// 9 (entry 7, 6 frames) from HERO's cell.
UTEST(effects, EF_17_ends)
{
    CHARACTER c;
    ASSERT_TRUE(eff_scene("ef17", 3, &c));
    ITEM it = spell_of(0x78);
    EXPECT_TRUE(spell_on_e0(&c, &it));
    EXPECT_EQ(N(9), N(g_otc.effect_count));
    for (int y = 2; y < 5; y++) {
        EXPECT_EQ(N(-1), N(map_effect(7, y, 1, 0x39)));
    }
    ASSERT_TRUE(eff_scene("ef17g", 3, &c));
    combat_effect_add(&g_otc, 5, 4, 0x39, 9);
    combat_effect_add(&g_otc, 5, 5, 0x39, 9);
    it = spell_of(0x7F);
    EXPECT_TRUE(spell_on_e0(&c, &it));
    EXPECT_EQ(N(-1), N(map_effect(5, 4, 1, 0x39)));
    EXPECT_EQ(N(9), N(map_effect(5, 5, 1, 0x39)));
    ASSERT_TRUE(eff_scene("ef17p", 3, &c));
    it = spell_of(0x4E);
    EXPECT_TRUE(spell_on_e0(&c, &it));
    EXPECT_EQ(N(6), N(dur_rec(1, 0, 0x26)));
    EXPECT_EQ(N(-1), N(dur_rec(1, 1, 0x26)));
    const uint8_t projs[2] = {0x60, 0x72};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(eff_scene("ef17j", 3, &c));
        it = spell_of(projs[k]);
        brand_srand(&g_rand, 77);
        EXPECT_TRUE(spell_on_e0(&c, &it));
        EXPECT_TRUE(proj_is(5, 5, 7, 6));
    }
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
