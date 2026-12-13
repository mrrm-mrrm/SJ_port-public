// [DR-1.0.1 #317] deck.cast (TA-1.0.1.10 §4.1, §4.2, §4.7, §4.8, §4.11, AD-4, AD-9, AD-12, AD-20;
// GD-1.0.1 RL-1, PD-28, PD-59, §13; coding plan CP_317 §4, D-14): game/deck's OVL13 choosers,
// combat_item_choose and combat_spell_choose, and OVL17's spell_read, spiritual_hammer_strike and
// combat_cast_spell (SJ_decomp src/otc/OVL13.c, OVL17.c; docs/game/otc-spells.md "USE", "SPELLS",
// "Quirks"), driven by timed keys and clicks.
//
// The fixture is deck.actions' scene, copied (as deck.figures did): the program images
// ([maintenance #389] no hook), a scratch folder with BOARD.CRW and OPCREW.CRW, virtual time with
// combat_tick_handler and the tick observer, a 320 x 200 buffer read through the identity font,
// a 13 x 13 level of visible floor, the main and target chains, a scratch ITEMS.ITM and the item
// blocks, deck.target's synthetic SPELLANM.LIB; and for these suites 1 x 1 FIREBALL, PRAYSTRM and
// ICESTRM.MSH, ITEMGET.BTN and SPELLGET.BTN (test_spells.c's rows), the spell lists for
// spell_names_load and scratch MUSPELL.ITM (69 records) and CLERICSP.ITM (38), never the game's.
// The expected values come from the tests' own models and records; nothing expected is computed
// by src/game/deck.
//
// Built a second time with DECK_CAST_EXITS as test_deck_cast_exits, whose cast_exit cases end the
// process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each writes
// "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture). main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #376] CA-1, CA-2 (TA-1.0.1.12 §4.10, §10 T-3.4; GD-1.0.1 RL-14; coding plan CP_376
// §4): the call hook's record, set by start, holds every call Mel reports. combat_cast_spell's
// sound 26 after its message with the sound on, none off or with no target chosen (CS-3, CS-10).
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

#ifndef DECK_CAST_EXITS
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
#endif

#ifndef DECK_CAST_EXITS
// A key ms milliseconds after now.
static void key_in(int ms, int16_t code)
{
    Action *a = act_at_ns(host_time_ns() + (uint64_t)ms * MS, A_REC);
    a->type = 6;
    a->code = code;
}
#endif

#ifndef DECK_CAST_EXITS
// fn ms milliseconds after now.
static void call_in(int ms, void (*fn)(void))
{
    act_at_ns(host_time_ns() + (uint64_t)ms * MS, A_CALL)->fn = fn;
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

#ifndef DECK_CAST_EXITS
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

#ifndef DECK_CAST_EXITS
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

// [DR-1.0.1 #317] CH-3's WAND name and POTION generic name of 31 'A's without a NUL.
static bool long_names;

// [DR-1.0.1 #317] Review cycle 1: CH-6's records all usable (traits bit 0 on every one).
static bool all_usable;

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
        if (long_names) {
            memset(it->generic_name, 'A', sizeof it->generic_name);
        }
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
        if (long_names) {
            memset(it->name, 'A', sizeof it->name);
        }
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
    if (all_usable) {
        it->traits = (uint8_t)(it->traits | 1);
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

#ifndef DECK_CAST_EXITS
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

// [DR-1.0.1 #316] The tick observer: combat_tick_handler.
static void obs_tick(void) { combat_tick_handler(); }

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
#ifndef DECK_CAST_EXITS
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

#ifndef DECK_CAST_EXITS
// Figure 1: side 1, first 0, members (1 x 1) at (x, y), figure_count 2.
static void enemy_at(uint8_t members, int x, int y)
{
    fig_set(1, 1, 0, members, x, y);
    g_otc.figure_count = 2;
}
#endif

#ifndef DECK_CAST_EXITS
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

#ifdef DECK_CAST_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// CHX-1: combat_item_choose with HERO's WAND usable and the next allocation (its "use itm" line)
// failing: proc_fatal(FATAL_PORT, 0, "combat_item_choose") (AD-12 (a)).
UTEST(cast_exit, CHX_1_use_itm_alloc)
{
    (void)utest_result;
    if (!scene("chx1")) {
        exit(98);
    }
    CHARACTER h = rec_of(0, 0);
    h.item_ids[0] = ID_WAND;
    blk[0][0][0] = (COMBAT_ITEM){ID_WAND, 0, 1, 0, {{{0, 0}, 0, 0}}};
    if (!rec_put(0, 0, &h)) {
        exit(98);
    }
    (void)combat_active_read(&g_otc, &figs[0]);
    ITEM it;
    memset(&it, 0, sizeof it);
    COMBAT_ITEM *slot = NULL;
    mem_test_fail_alloc(1);
    marker("CHX-1");
    (void)combat_item_choose(&figs[0], g_otc.active, &it, &slot);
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

// [DR-1.0.1 #326] text_at, and in rows 3-5 (the low nibble's, which no neighbour overlaps in a
// letter's first six columns) every clear bit another colour, so a uniform area does not match.
static bool text_strict_at(int x, int y, const char *text)
{
    uint8_t c = 0;
    if (!text_at(x, y, text, &c)) {
        return false;
    }
    for (const char *s = text; *s != '\0'; s++) {
        uint8_t b = (uint8_t)*s;
        if (b != ' ') {
            uint8_t bits = (uint8_t)(b << 4);
            for (int r = 3; r < 6; r++) {
                for (int k = 0; k < 6; k++) {
                    if (x + k >= SW) {
                        return false;
                    }
                    if ((bits & (0x80 >> k)) == 0 && tgt->bits[(y + r) * SW + x + k] == c) {
                        return false;
                    }
                }
            }
        }
        x += b == ' ' ? 2 : 6;
    }
    return true;
}

static bool text_strict_seen(const char *text)
{
    for (int y = 0; y < SH; y++) {
        for (int x = 0; x < SW; x++) {
            if (text_strict_at(x, y, text)) {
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

// The same on record k of side's file.
static int dur_rec(int side, int k, uint8_t code)
{
    CHARACTER c = rec_get(side, k);
    return dur_of(&c, code);
}

// ------------------------------------------------------------------------------ the rows' setup

static int16_t seen_x, seen_y, seen_mode;

static void panel_seen(void)
{
    seen_x = g_otc.target_x;
    seen_y = g_otc.target_y;
    seen_mode = g_otc.target_mode;
}

// HERO's pack: item_ids[k] and his block's entry k {ids[k], flags[k], quantity 1}, the record
// written and read back into the active.
static bool pack(const int16_t *ids, const uint16_t *flags, int n)
{
    CHARACTER h = rec_get(0, 0);
    for (int k = 0; k < n; k++) {
        h.item_ids[k] = ids[k];
        blk[0][0][k] = (COMBAT_ITEM){ids[k], flags != NULL ? flags[k] : 0, 1, 0, {{{0, 0}, 0, 0}}};
    }
    if (!rec_put(0, 0, &h)) {
        return false;
    }
    (void)combat_active_read(&g_otc, &figs[0]);
    return true;
}

// Record k of BOARD.CRW as a caster: class and level, spell's memorized count (the mage's for 20h,
// else the cleric's; spell < 0: none); the active read again.
static bool caster_put(int k, uint8_t cls, uint8_t level, int spell, uint8_t count)
{
    CHARACTER h = rec_get(0, k);
    h.class_bits = cls;
    h.level = level;
    if (spell >= 0) {
        if (cls == 0x20) {
            h.mage_memorized[spell] = count;
        } else {
            h.cleric_memorized[spell] = count;
        }
    }
    if (!rec_put(0, k, &h)) {
        return false;
    }
    (void)combat_active_read(&g_otc, &figs[0]);
    return true;
}

// The SPELLS box's place and the list's row r (the dialog at (B5h, 0): rows of 8 from y 0Eh).
enum { CH_X = 0xB5, DOWN = -0x50, END = -0x4F };

// [DR-1.0.1 #317] Review cycle 1 (findings 1, 4): the screen as a case saw it while a dialog was
// open (call_in), with the face colour then; up to three.
enum { SNAPS = 3 };
static uint8_t snaps[SNAPS][SW * SH];
static uint8_t snap_face[SNAPS];
static int snap_n;

static void snap(void)
{
    if (snap_n < SNAPS) {
        memcpy(snaps[snap_n], tgt->bits, sizeof snaps[snap_n]);
        snap_face[snap_n] = (uint8_t)g_gui_color_face;
        snap_n++;
    }
}

// Snapshot i put back on the buffer, for text_at.
static void snap_show(int i) { memcpy(tgt->bits, snaps[i], sizeof snaps[i]); }

// The list's row r on the buffer holds text (the list at (CH_X + 6, 0Eh), rows of 8).
static bool row_has(int r, const char *text)
{
    for (int y = 0x0E + 8 * r - 1; y <= 0x0E + 8 * r + 3; y++) {
        for (int x = CH_X + 4; x <= CH_X + 16; x++) {
            if (text_at(x, y, text, NULL)) {
                return true;
            }
        }
    }
    return false;
}

// The knob on snapshot i: the first and last rows, from the track's top (0Eh), of the slider's
// middle column (CH_X + 76h + 7) whose pixel is not the track's colour (face + 2), over h rows.
static void knob_of(int i, int h, int *first, int *last)
{
    uint8_t track = (uint8_t)(snap_face[i] + 2);
    *first = -1;
    *last = -1;
    for (int y = 0; y < h; y++) {
        uint8_t p = snaps[i][(0x0E + y) * SW + CH_X + 0x76 + 7];
        if (p != track) {
            if (*first < 0) {
                *first = y;
            }
            *last = y;
        }
    }
}

// The knob's span on the track for the slider of max over count rows with current at row c (the
// tests' model of gui_slider_scale_init and gui_slider_sync, CP_317 D-5, D-6): count at most max /
// 10: the factor max / count and the knob that long; else 10 long, the factor max / count
// multiplied up to max rows, divided (count / max) past it; the knob at c x factor (or / factor),
// held inside max.
static void knob_model(int max, int count, int c, int *start, int *end)
{
    int length = 10;
    int at = 0;
    if (count <= max / 10) {
        length = max / count;
        at = c * length;
    } else if (count <= max) {
        at = c * (max / count);
    } else {
        at = c / (count / max);
    }
    if (max < at + length) {
        at = max - length;
    }
    *start = at;
    *end = at + length;
}

// ------------------------------------------------------------------------------ CH: OVL13

// CH-1, CH-2: combat_item_choose with no item ids: 2 before any draw or panel, the pass-through
// left at 7, the item untouched; 3 ids all unusable (traits bit 0 clear): 2 after the reads, the
// pass-through 0, the item the third scanned record (PLATE).
UTEST(cast, CH_1_none)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("ch1"));
        if (k == 1) {
            const int16_t ids[3] = {ID_SWORD, ID_AXE, ID_PLATE};
            ASSERT_TRUE(pack(ids, NULL, 3));
        }
        ITEM it;
        memset(&it, 0, sizeof it);
        COMBAT_ITEM sentinel;
        COMBAT_ITEM *slot = &sentinel;
        brand_srand(&g_rand, 77);
        size_t live = mem_test_live();
        EXPECT_EQ(N(2), N(combat_item_choose(&figs[0], g_otc.active, &it, &slot)));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(77), N(g_rand.seed));
        EXPECT_EQ(N(k == 0 ? 7 : 0), N(kbd_set_passthrough(-1)));
        EXPECT_EQ(N(k == 0 ? 0 : ID_PLATE), N(it.id));
        EXPECT_TRUE(slot == &sentinel);
    }
}

// CH-3, CH-4: 3 ids, the WAND (entry 0, flags 1) and the POTION (entry 2, flags 0) usable with
// 31-byte names (long_names: "%-25.25s" reads 25 bytes, ASan), the SWORD between: Down, OK: 0, the
// POTION's record re-read, *slot entry 2; CANCEL: 1, *slot NULL; ESC: 1Bh; a right click: 1, *slot
// untouched; Enter on row 0 (the list's choice, as a double click): 0, entry 0; nothing left
// allocated.
UTEST(cast, CH_3_choose)
{
    const int16_t want[5] = {0, 1, 0x1B, 1, 0};
    for (int k = 0; k < 5; k++) {
        long_names = true;
        bool made = scene("ch3");
        long_names = false;
        ASSERT_TRUE(made);
        const int16_t ids[3] = {ID_WAND, ID_SWORD, ID_POTION};
        const uint16_t flags[3] = {1, 0, 0};
        ASSERT_TRUE(pack(ids, flags, 3));
        if (k == 0) {
            key_in(100, DOWN);
            key_in(200, 'O');
        } else if (k == 1) {
            key_in(100, 'C');
        } else if (k == 2) {
            key_in(100, 0x1B);
        } else if (k == 3) {
            mouse_in(100, 4, 20, 20);
        } else {
            key_in(100, 0x0D);
        }
        ITEM it;
        memset(&it, 0, sizeof it);
        COMBAT_ITEM sentinel;
        COMBAT_ITEM *slot = &sentinel;
        size_t live = mem_test_live();
        EXPECT_EQ(N(want[k]), N(combat_item_choose(&figs[0], g_otc.active, &it, &slot)));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
        if (k == 0 || k == 4) {
            EXPECT_TRUE(slot == &blk[0][0][k == 0 ? 2 : 0]);
            EXPECT_EQ(N(k == 0 ? ID_POTION : ID_WAND), N(it.id));
        } else if (k == 1) {
            EXPECT_TRUE(slot == NULL);
        } else {
            EXPECT_TRUE(slot == &sentinel);
            EXPECT_EQ(N(ID_POTION), N(it.id)); // the last scanned
        }
    }
}

// CH-6: 16 usable items (records 20-35, named: flags 1; all_usable): 16 rows, 7 shown, I20-I26
// first and the knob 0-10 of the slider's 38h (factor 38h / 16 = 3); End: I29-I35 and the knob at
// 15 x 3 = 45-55; OK: entry 15. One usable item (the POTION, its generic name): one row, the knob
// the whole track (factor 38h: Q-4), End changes nothing; OK: entry 0. [DR-1.0.1 #317] Review cycle
// 1 (finding 4): the slider maximum and the last row drawn after a scroll.
UTEST(cast, CH_6_rows)
{
    for (int k = 0; k < 2; k++) {
        all_usable = k == 0;
        bool made = scene("ch6");
        all_usable = false;
        ASSERT_TRUE(made);
        int n = k == 0 ? 16 : 1;
        int16_t ids[16];
        uint16_t flags[16];
        for (int i = 0; i < 16; i++) {
            ids[i] = (int16_t)(k == 0 ? 20 + i : ID_POTION);
            flags[i] = (uint16_t)(k == 0 ? 1 : 0);
        }
        ASSERT_TRUE(pack(ids, flags, n));
        snap_n = 0;
        call_in(100, snap);
        key_in(200, END);
        call_in(300, snap);
        key_in(400, 'O');
        ITEM it;
        memset(&it, 0, sizeof it);
        COMBAT_ITEM *slot = NULL;
        size_t live = mem_test_live();
        EXPECT_EQ(N(0), N(combat_item_choose(&figs[0], g_otc.active, &it, &slot)));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_TRUE(slot == &blk[0][0][n - 1]);
        ASSERT_EQ(N(2), N(snap_n));
        for (int i = 0; i < 2; i++) {
            int first = 0;
            int last = 0;
            int start = 0;
            int end = 0;
            knob_of(i, 0x39, &first, &last);
            knob_model(0x38, n, i == 0 ? 0 : n - 1, &start, &end);
            EXPECT_EQ(N(start), N(first));
            EXPECT_EQ(N(end), N(last));
        }
        snap_show(0);
        EXPECT_TRUE(row_has(0, k == 0 ? "I20" : "POTION"));
        EXPECT_TRUE(text_strict_seen("SELECT ITEM")); // [DR-1.0.1 #326] the dialog's title
        if (k == 0) {
            EXPECT_TRUE(row_has(6, "I26"));
            snap_show(1);
            EXPECT_TRUE(row_has(0, "I29"));
            EXPECT_TRUE(row_has(6, "I35"));
        }
    }
}

// [DR-1.0.1 #326] The mouse at the slider's middle column, 40 rows down the item list's track.
static void mouse_down_track_40(void)
{
    g_mouse_x = CH_X + 0x76 + 7;
    g_mouse_y = 0x0E + 40;
}

// CH-9: [DR-1.0.1 #326] the walk covers the counted entries only: one item id (the SWORD, entry 0,
// unusable) and the WAND usable in the block's entry 1: 2, no dialog (an ESC queued is never
// read), the pass-through 0, the item the SWORD. CH-6's 16 rows with the knob dragged as CH-8's
// (pressed on row 5 of the track, held, moved 40 rows down, released): the knob at 40 - 1 - 5 =
// 34-44, the list scrolled to its end's row 44 / 3 = 14 (factor 38h / 16 = 3); OK: entry 14.
UTEST(cast, CH_9_ends)
{
    ASSERT_TRUE(scene("ch9"));
    const int16_t ids[1] = {ID_SWORD};
    ASSERT_TRUE(pack(ids, NULL, 1));
    blk[0][0][1] = (COMBAT_ITEM){ID_WAND, 1, 1, 0, {{{0, 0}, 0, 0}}};
    key_in(100, 0x1B);
    ITEM it;
    memset(&it, 0, sizeof it);
    COMBAT_ITEM sentinel;
    COMBAT_ITEM *slot = &sentinel;
    size_t live = mem_test_live();
    EXPECT_EQ(N(2), N(combat_item_choose(&figs[0], g_otc.active, &it, &slot)));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
    EXPECT_EQ(N(ID_SWORD), N(it.id));
    EXPECT_TRUE(slot == &sentinel);

    all_usable = true;
    bool made = scene("ch9d");
    all_usable = false;
    ASSERT_TRUE(made);
    int16_t many[16];
    uint16_t flags[16];
    for (int i = 0; i < 16; i++) {
        many[i] = (int16_t)(20 + i);
        flags[i] = 1;
    }
    ASSERT_TRUE(pack(many, flags, 16));
    int16_t x = CH_X + 0x76 + 7;
    snap_n = 0;
    mouse_in(100, 3, x, 0x0E + 5);
    call_in(400, mouse_down_track_40);
    mouse_in(800, 2, x, 0x0E + 40);
    call_in(900, snap);
    key_in(1000, 'O');
    memset(&it, 0, sizeof it);
    slot = NULL;
    live = mem_test_live();
    EXPECT_EQ(N(0), N(combat_item_choose(&figs[0], g_otc.active, &it, &slot)));
    EXPECT_EQ(N(live), N(mem_test_live()));
    ASSERT_EQ(N(1), N(snap_n));
    snap_show(0);
    int first = 0;
    int last = 0;
    knob_of(0, 0x39, &first, &last);
    EXPECT_EQ(N(34), N(first));
    EXPECT_EQ(N(44), N(last));
    EXPECT_TRUE(slot == &blk[0][0][14]);
}

// CH-5: combat_spell_choose for a mage (L 5) with spells 0 and 1 memorized (rows 1 and 2 under the
// title, id FFh): CAST on the title refused, then EXIT: -1; Down, Down, CAST: 1; Down, Enter (the
// list's choice): 0; ESC: -1; a right click: -1; with flags 2 the box's pixels restored after;
// nothing left allocated, the pass-through 0.
UTEST(cast, CH_5_spells)
{
    const int16_t want[6] = {-1, 1, 0, -1, -1, 1};
    for (int k = 0; k < 6; k++) {
        ASSERT_TRUE(scene("ch5"));
        ASSERT_TRUE(caster_put(0, 0x20, 5, 0, 1));
        ASSERT_TRUE(caster_put(0, 0x20, 5, 1, 1));
        if (k == 0) {
            key_in(100, 'C');
            key_in(200, 'X');
        } else if (k == 1 || k == 5) {
            key_in(100, DOWN);
            key_in(150, DOWN);
            key_in(200, 'C');
        } else if (k == 2) {
            key_in(100, DOWN);
            key_in(200, 0x0D);
        } else if (k == 3) {
            key_in(100, 0x1B);
        } else {
            mouse_in(100, 4, 20, 20);
        }
        static uint8_t before[SW * SH];
        memcpy(before, tgt->bits, sizeof before);
        char title[] = "CAST SPELL";
        size_t live = mem_test_live();
        EXPECT_EQ(N(want[k]),
                  N(combat_spell_choose(g_otc.active, title, k == 5 ? 2 : 0, CH_X, 0, 0xB0)));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
        bool same = memcmp(before, tgt->bits, sizeof before) == 0;
        EXPECT_EQ(k == 5, same);
    }
}

// HERO's record a mage of L 12 with each spell of spells (count n) memorized once.
static bool mage_with(const int *spells, int n)
{
    CHARACTER h = rec_get(0, 0);
    h.class_bits = 0x20;
    h.level = 12;
    memset(h.mage_memorized, 0, sizeof h.mage_memorized);
    for (int i = 0; i < n; i++) {
        h.mage_memorized[spells[i]] = 1;
    }
    if (!rec_put(0, 0, &h)) {
        return false;
    }
    (void)combat_active_read(&g_otc, &figs[0]);
    return true;
}

// CH-5 (two levels): a mage with spell 0 once and spell 19 (level 2) twice: spell_list_memorized's
// lines "LEVEL 1 SPELLS:", "  MU00", "", "LEVEL 2 SPELLS:", "  MU19x2", "", "LEVEL 3 SPELLS:" in
// rows 0-6, "SPELLS CAST:" below; Down x 3 and CAST on the header refused, Down, CAST: 19; Down,
// CAST: 0. [DR-1.0.1 #317] Review cycle 1 (finding 4).
UTEST(cast, CH_5_two_levels)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("ch5b"));
        ASSERT_TRUE(caster_put(0, 0x20, 5, 0, 1));
        ASSERT_TRUE(caster_put(0, 0x20, 5, 19, 2));
        snap_n = 0;
        call_in(100, snap);
        if (k == 0) {
            key_in(200, DOWN);
            key_in(250, DOWN);
            key_in(300, DOWN);
            key_in(350, 'C');
            key_in(400, DOWN);
            key_in(450, 'C');
        } else {
            key_in(200, DOWN);
            key_in(300, 'C');
        }
        char title[] = "CAST SPELL";
        size_t live = mem_test_live();
        EXPECT_EQ(N(k == 0 ? 19 : 0),
                  N(combat_spell_choose(g_otc.active, title, 0, CH_X, 0, 0xB0)));
        EXPECT_EQ(N(live), N(mem_test_live()));
        ASSERT_EQ(N(1), N(snap_n));
        snap_show(0);
        EXPECT_TRUE(row_has(0, "LEVEL 1 SPELLS:"));
        EXPECT_TRUE(row_has(1, "MU00"));
        EXPECT_TRUE(row_has(3, "LEVEL 2 SPELLS:"));
        EXPECT_TRUE(row_has(4, "MU19x2"));
        EXPECT_TRUE(row_has(6, "LEVEL 3 SPELLS:"));
        EXPECT_TRUE(text_seen("SPELLS CAST:"));
    }
}

// CH-7: AD-13 / C3:Q-3, Q-4. A mage with all 69 spells memorized: 78 lines (the title, the 69,
// and an empty line and a header after levels 1-4), 9 shown: the title first, MU07 in row 8, the
// knob 0-10 of the slider's 47h (78 rows past it: the factor 78 / 47h = 1, divided); End: MU62 to
// MU68 in rows 0-8 (the 78th line last), the knob held at 47h - 10 = 61-71; CAST: 68. One spell
// (spell 0): 10 lines (the title, the spell, the four empty lines and headers), never an empty
// list: the knob 0-10 (factor 47h / 10 = 7); Down: 7-17; CAST: 0. [DR-1.0.1 #317] Review cycle 1.
UTEST(cast, CH_7_long_list)
{
    int all[69];
    for (int i = 0; i < 69; i++) {
        all[i] = i;
    }
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("ch7"));
        ASSERT_TRUE(mage_with(all, k == 0 ? 69 : 1));
        int lines = k == 0 ? 78 : 10;
        snap_n = 0;
        call_in(100, snap);
        key_in(200, k == 0 ? END : DOWN);
        call_in(300, snap);
        key_in(400, 'C');
        char title[] = "CAST SPELL";
        size_t live = mem_test_live();
        EXPECT_EQ(N(k == 0 ? 68 : 0),
                  N(combat_spell_choose(g_otc.active, title, 0, CH_X, 0, 0xB0)));
        EXPECT_EQ(N(live), N(mem_test_live()));
        ASSERT_EQ(N(2), N(snap_n));
        for (int i = 0; i < 2; i++) {
            int first = 0;
            int last = 0;
            int start = 0;
            int end = 0;
            knob_of(i, 0x48, &first, &last);
            knob_model(0x47, lines, i == 0 ? 0 : (k == 0 ? lines - 1 : 1), &start, &end);
            EXPECT_EQ(N(start), N(first));
            EXPECT_EQ(N(end), N(last));
        }
        snap_show(0);
        EXPECT_TRUE(row_has(0, "LEVEL 1 SPELLS:"));
        EXPECT_TRUE(row_has(k == 0 ? 8 : 1, k == 0 ? "MU07" : "MU00"));
        if (k == 0) {
            snap_show(1);
            EXPECT_TRUE(row_has(0, "MU62"));
            EXPECT_TRUE(row_has(8, "MU68"));
        }
    }
}

// The mouse at the slider's middle column, 60 rows down its track.
static void mouse_down_track(void)
{
    g_mouse_x = CH_X + 0x76 + 7;
    g_mouse_y = 0x0E + 60;
}

// CH-8: the slider drag over the 78 lines of CH-7: a press on the knob (row 5 of the track), held
// past gui_click_classify's window: the drag; the mouse moved 60 rows down the track: the knob at
// 60 - 1 - 5 = 54-64, the list scrolled to its end's row 64 (the knob's end past the track's
// middle, factor 1); the release ends the loop; seen after it: the knob 54-64, the title scrolled
// away; CAST: line 64's spell, 57. [DR-1.0.1 #317] Review cycle 1 (finding 1).
UTEST(cast, CH_8_drag)
{
    int all[69];
    for (int i = 0; i < 69; i++) {
        all[i] = i;
    }
    ASSERT_TRUE(scene("ch8"));
    ASSERT_TRUE(mage_with(all, 69));
    int16_t x = CH_X + 0x76 + 7;
    snap_n = 0;
    mouse_in(100, 3, x, 0x0E + 5);
    call_in(400, mouse_down_track);
    mouse_in(800, 2, x, 0x0E + 60);
    call_in(900, snap);
    key_in(1000, 'C');
    char title[] = "CAST SPELL";
    size_t live = mem_test_live();
    EXPECT_EQ(N(57), N(combat_spell_choose(g_otc.active, title, 0, CH_X, 0, 0xB0)));
    EXPECT_EQ(N(live), N(mem_test_live()));
    ASSERT_EQ(N(1), N(snap_n));
    int first = 0;
    int last = 0;
    knob_of(0, 0x48, &first, &last);
    EXPECT_EQ(N(54), N(first));
    EXPECT_EQ(N(64), N(last));
    snap_show(0);
    EXPECT_FALSE(row_has(0, "LEVEL 1 SPELLS:"));
}

// ------------------------------------------------------------------------------ SR, HS: OVL17

// SR-1-SR-3: spell_read of MUSPELL.ITM records 0 and 68 and CLERICSP.ITM record 37 (each record's
// effect and name through the codec), twice in a row alike; an index past the file: the record
// unchanged.
UTEST(cast, SR_1_read)
{
    ASSERT_TRUE(scene("sr1"));
    mu[68].effects[0].effect = 0x44;
    cl[37].effects[0].effect = 0x93;
    ASSERT_TRUE(spells_save());
    const int16_t mage[3] = {1, 1, 0};
    const int16_t index[3] = {0, 68, 37};
    for (int run = 0; run < 2; run++) {
        for (int k = 0; k < 3; k++) {
            ITEM got;
            memset(&got, 0, sizeof got);
            size_t live = mem_test_live();
            spell_read(mage[k], index[k], &got);
            EXPECT_EQ(N(live), N(mem_test_live()));
            const ITEM *want = mage[k] != 0 ? &mu[index[k]] : &cl[index[k]];
            EXPECT_STREQ(want->name, got.name);
            EXPECT_EQ(N(want->effects[0].effect), N(got.effects[0].effect));
        }
    }
    ITEM past;
    memset(&past, 0, sizeof past);
    snprintf(past.name, sizeof past.name, "KEPT");
    past.effects[0].effect = 9;
    spell_read(1, 69, &past);
    EXPECT_STREQ("KEPT", past.name);
    EXPECT_EQ(N(9), N(past.effects[0].effect));
}

// SR-3: spell_read twice in a row with MUSPELL.ITM rewritten between them: the second read sees
// the new record 5 (each read opens the file anew). [DR-1.0.1 #317] Review cycle 1 (finding 4).
UTEST(cast, SR_3_reopens)
{
    ASSERT_TRUE(scene("sr3"));
    ITEM got;
    memset(&got, 0, sizeof got);
    spell_read(1, 5, &got);
    EXPECT_STREQ("MU05", got.name);
    snprintf(mu[5].name, sizeof mu[5].name, "NEW05");
    mu[5].effects[0].effect = 0x33;
    ASSERT_TRUE(spells_save());
    memset(&got, 0, sizeof got);
    size_t live = mem_test_live();
    spell_read(1, 5, &got);
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_STREQ("NEW05", got.name);
    EXPECT_EQ(N(0x33), N(got.effects[0].effect));
}

// HS-1: spiritual_hammer_strike with CLERICSP.ITM record 37 (93h, range 10, use 8, no dice): Enter
// on E0 two north: the hammer hits (the attack draw 19, after the projectile's hit sound) for 2
// (GD-1.0.1 PD-28), the member's draw last, no 3Dh given; ESC: no effect, no draw; the target copy
// freed each time.
UTEST(cast, HS_1_hammer)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("hs1"));
        cl[37].effects[0].effect = 0x93;
        cl[37].range[0] = 10;
        cl[37].use = 8;
        ASSERT_TRUE(spells_save());
        enemy_at(1, 5, 3);
        ASSERT_TRUE(hp_put(1, 0, 100));
        key_in(100, k == 0 ? 0x0D : 0x1B);
        const Q q[3] = {ANY, {20, 19, 19}, ANY};
        uint16_t s = seed_q(q, 3);
        brand_srand(&g_rand, s);
        size_t live = mem_test_live();
        spiritual_hammer_strike();
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(k == 0 ? 98 : 100), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(k == 0 ? m_after(s, 3) : s), N(g_rand.seed));
        EXPECT_EQ(N(-1), N(dur_of(g_otc.active, 0x3D)));
    }
}

// ------------------------------------------------------------------------------ CS: SPELLS

// CS-1: combat_cast_spell with a fighter-only figure (HERO, class 4): 0, no dialog ("CAST SPELL"
// not drawn); a silence (2Fh) on HERO's cell: "CANNOT CAST, IN A SILENT AREA!", 0 without a caster
// and 1 with a mage.
UTEST(cast, CS_1_no_caster)
{
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(scene("cs1"));
        if (k == 2) {
            ASSERT_TRUE(caster_put(0, 0x20, 5, 0, 1));
        }
        if (k > 0) {
            combat_effect_add(&g_otc, 5, 5, 0x2F, 10);
        }
        size_t live = mem_test_live();
        EXPECT_EQ(N(k == 2 ? 1 : 0), N(combat_cast_spell()));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_FALSE(text_seen("CAST SPELL"));
        if (k > 0) {
            EXPECT_TRUE(line_any("CANNOT CAST, IN A SILENT AREA!", 0x0F));
        }
    }
}

// CS-2: a mage with foe_bits 800h: "MAY NOT CAST SPELL AFTER TAKING DAMAGE." (B0h), 0; a paladin
// (8) at L 8: no caster, no dialog; at L 9: the dialog (ESC: 0); figure 0 of two members, HERO a
// fighter and M1 a cleric: M1 casts (the dialog, ESC: 0).
UTEST(cast, CS_2_casters)
{
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("cs2"));
        if (k == 0) {
            ASSERT_TRUE(caster_put(0, 0x20, 5, 0, 1));
            CHARACTER h = rec_get(0, 0);
            h.foe_bits = 0x800;
            ASSERT_TRUE(rec_put(0, 0, &h));
            (void)combat_active_read(&g_otc, &figs[0]);
        } else if (k < 3) {
            ASSERT_TRUE(caster_put(0, 8, (uint8_t)(k == 1 ? 8 : 9), 2, 1));
        } else {
            ASSERT_TRUE(caster_put(1, 1, 5, 2, 1));
            figs[0].members = 2;
            figs[0].alive = 2;
            figs[0].able = 2;
        }
        key_in(100, 0x1B);
        size_t live = mem_test_live();
        EXPECT_EQ(N(0), N(combat_cast_spell()));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(k >= 2, text_seen("CAST SPELL"));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(box_n));
        if (k == 0) {
            EXPECT_STREQ("MAY NOT CAST SPELL AFTER TAKING DAMAGE.", box_text);
        }
    }
}

// CS-3: a mage (L 5) with spell 0 (MAGIC MISSILE, use 8, range 6) memorized twice: EXIT: 0, the
// count kept; the spell (Down, CAST), then ESC at the target: 1 (§13: spent), the count 1 written.
// [DR-1.0.1 #317] Review cycle 1 (finding 4): the panel redrawn after either (OPOH.MSH's first
// pixel, 80h, at (182, 0) over the dialog) in the current colours: B0h/B7h/BFh, the colours the
// cast found, after EXIT; 30h/34h/3Dh, the target panel's exit's (C-7), after ESC. [DR-1.0.1 #376]
// CA-2 (CP_376 §4): the sound on, no sound after either.
enum { PANEL_AT = 182 };

UTEST(cast, CS_3_spent)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("cs3"));
        mu[0].effects[0].effect = 4;
        mu[0].use = 8;
        mu[0].range[0] = 6;
        ASSERT_TRUE(spells_save());
        ASSERT_TRUE(caster_put(0, 0x20, 5, 0, 2));
        enemy_at(1, 5, 3);
        if (k == 0) {
            key_in(100, 'X');
        } else {
            key_in(100, DOWN);
            key_in(200, 'C');
            key_in(500, 0x1B);
        }
        g_gui_color_light = 0xB0;
        g_gui_color_face = 0xB7;
        g_gui_color_dark = 0xBF;
        tgt->bits[PANEL_AT] = 0;
        size_t live = mem_test_live();
        g_prefs.sound = 1; // [DR-1.0.1 #376] CA-2
        EXPECT_EQ(N(k), N(combat_cast_spell()));
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] CA-2
        EXPECT_EQ(N(live), N(mem_test_live()));
        CHARACTER h = rec_get(0, 0);
        EXPECT_EQ(N(k == 0 ? 2 : 1), N(h.mage_memorized[0]));
        EXPECT_EQ(N(0x80), N(tgt->bits[PANEL_AT]));
        EXPECT_EQ(N(k == 0 ? 0xB0 : 0x30), N(g_gui_color_light));
        EXPECT_EQ(N(k == 0 ? 0xB7 : 0x34), N(g_gui_color_face));
        EXPECT_EQ(N(k == 0 ? 0xBF : 0x3D), N(g_gui_color_dark));
    }
}

// CS-4, CS-6, CS-8: a mage (L 5) casting on his own figure (use 4, range 0: at once) through the
// cast's merged write (GD-1.0.1 PD-59): FIRE SHIELD (85h) answered yes: 1Ah for L + 2, no: 19h
// (94h); HASTE (0Eh): 1Dh for L stays on his record; STONESKIN (8Ah): 35h stays; each with the
// count - 1 written beside it, "HERO CASTS A <name>", 1.
UTEST(cast, CS_4_own_figure)
{
    typedef struct Row {
        uint8_t effect;
        int16_t answer;
        uint8_t code;
    } Row;
    const Row rows[4] = {{0x85, 0x0D, 0x1A}, {0x85, 0x1B, 0x19}, {0x0E, 0, 0x1D}, {0x8A, 0, 0x35}};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("cs4"));
        mu[1].effects[0].effect = rows[k].effect;
        mu[1].use = 4;
        snprintf(mu[1].name, sizeof mu[1].name, "OWN SPELL");
        ASSERT_TRUE(spells_save());
        ASSERT_TRUE(caster_put(0, 0x20, 5, 1, 3));
        key_in(100, DOWN);
        key_in(200, 'C');
        if (rows[k].answer != 0) {
            key_in(400, rows[k].answer);
        }
        brand_srand(&g_rand, 77);
        EXPECT_EQ(N(1), N(combat_cast_spell()));
        CHARACTER h = rec_get(0, 0);
        EXPECT_EQ(N(2), N(h.mage_memorized[1]));
        int dur = dur_of(&h, rows[k].code);
        if (rows[k].effect == 0x85) {
            EXPECT_EQ(N(7), N(dur));
        } else if (rows[k].effect == 0x0E) {
            EXPECT_EQ(N(5), N(dur));
        } else {
            EXPECT_EQ(N(q_at(77, 0, 4) + 1 + 5 / 2 + 1), N(dur));
        }
        EXPECT_TRUE(line_any("HERO CASTS A OWN SPELL", 0x0F));
    }
}

// CS-5: a cleric (L 5) with spell 2 (a cure, use 8) and spell 3 (use 8): 2 is targeted in mode 5
// (ours: the cursor on HERO's own figure), 3 in item_target_mode's (E0 two north); ESC: 1.
UTEST(cast, CS_5_mode_5)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("cs5"));
        int spell = k == 0 ? 2 : 3;
        cl[spell].use = 8;
        cl[spell].range[0] = 6;
        ASSERT_TRUE(spells_save());
        ASSERT_TRUE(caster_put(0, 1, 5, spell, 1));
        enemy_at(1, 5, 3);
        key_in(100, DOWN);
        key_in(200, 'C');
        seen_mode = 0;
        call_in(500, panel_seen);
        key_in(600, 0x1B);
        EXPECT_EQ(N(1), N(combat_cast_spell()));
        EXPECT_EQ(N(1), N(seen_mode));
        EXPECT_EQ(N(5), N(seen_x));
        EXPECT_EQ(N(k == 0 ? 5 : 3), N(seen_y));
    }
}

// Record k of BOARD.CRW cursed: 0Eh, 0Fh and 10h for 9 rounds.
static bool cursed(int k)
{
    CHARACTER c = rec_get(0, k);
    const uint8_t codes[3] = {0x0E, 0x0F, 0x10};
    for (int i = 0; i < 3; i++) {
        c.conditions[i].code = codes[i];
        c.conditions[i].duration = 9;
    }
    return rec_put(0, k, &c);
}

// CS-7: PD-59 at casting. A cleric (L 5) casts BLESS (cleric spell 0, effect 4Bh, use 2: an area,
// range 6) at the cell east of him (Right, Enter): the y-stepping 3 x 3 from (5, 4) covers his own
// cell, so 0Bh for 6 reaches his record, and the cast's merged write keeps it (the caster's buffer
// never had it); the count 0 written; "HERO CASTS A CL00". [DR-1.0.1 #317] Review cycle 1.
UTEST(cast, CS_7_bless)
{
    ASSERT_TRUE(scene("cs7"));
    cl[0].effects[0].effect = 0x4B;
    cl[0].use = 2;
    cl[0].range[0] = 6;
    ASSERT_TRUE(spells_save());
    ASSERT_TRUE(caster_put(0, 1, 5, 0, 1));
    key_in(100, DOWN);
    key_in(200, 'C');
    key_in(500, -0x4D);
    call_in(550, panel_seen);
    key_in(600, 0x0D);
    EXPECT_EQ(N(1), N(combat_cast_spell()));
    EXPECT_EQ(N(6), N(seen_x));
    EXPECT_EQ(N(5), N(seen_y));
    CHARACTER h = rec_get(0, 0);
    EXPECT_EQ(N(0), N(h.cleric_memorized[0]));
    EXPECT_EQ(N(6), N(dur_of(&h, 0x0B)));
    EXPECT_TRUE(line_any("HERO CASTS A CL00", 0x0F));
}

// CS-8 (CURE LIGHT WOUNDS): TA §8's "a cure on the cleric's figure reaches the cleric". A cleric
// (L 5, hp 10) casts cleric spell 2 (effect 4Ch, 1d8, use 8, range 6; mode 5) on his own figure
// (the cursor starts there; Enter): hp 10 + the roll kept on his record after the merged write, the
// count 0, one draw. [DR-1.0.1 #317] Review cycle 1 (finding 2).
UTEST(cast, CS_8_cure_own)
{
    ASSERT_TRUE(scene("cs8"));
    cl[2].effects[0].effect = 0x4C;
    cl[2].use = 8;
    cl[2].range[0] = 6;
    cl[2].damage_sm = (DICE){8, 1, 0};
    ASSERT_TRUE(spells_save());
    ASSERT_TRUE(caster_put(0, 1, 5, 2, 1));
    key_in(100, DOWN);
    key_in(200, 'C');
    key_in(500, 0x0D);
    brand_srand(&g_rand, 77);
    EXPECT_EQ(N(1), N(combat_cast_spell()));
    CHARACTER h = rec_get(0, 0);
    EXPECT_EQ(N(10 + q_at(77, 0, 8) + 1), N(h.hp));
    EXPECT_EQ(N(0), N(h.cleric_memorized[2]));
    EXPECT_EQ(N(m_after(77, 1)), N(g_rand.seed));
}

// CS-9: the TA §8 pair. A cleric (L 5) casts REMOVE CURSE (cleric spell 21, effect 59h, use 4: our
// side, range 6) on his own figure (Enter), then on M1's (5, 4; target_search's start for our
// side, the nearest other of ours: Enter), each cursed with 0Eh, 0Fh and 10h: all three gone from
// member 0's record (the effect's and the cast's merged writes leave figure_condition_remove's),
// the count 0. [DR-1.0.1 #317] Review cycle 1 (finding 1).
UTEST(cast, CS_9_remove_curse)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("cs9"));
        cl[21].effects[0].effect = 0x59;
        cl[21].use = 4;
        cl[21].range[0] = 6;
        ASSERT_TRUE(spells_save());
        if (k == 1) {
            fig_set(1, 0, 1, 1, 5, 4);
            g_otc.figure_count = 2;
        }
        ASSERT_TRUE(cursed(k));
        ASSERT_TRUE(caster_put(0, 1, 5, 21, 1));
        for (int i = 0; i < 5; i++) {
            key_in(100 + 10 * i, DOWN); // row 5: CL21 under "LEVEL 3 SPELLS:"
        }
        key_in(200, 'C');
        call_in(550, panel_seen);
        key_in(600, 0x0D);
        EXPECT_EQ(N(1), N(combat_cast_spell()));
        EXPECT_EQ(N(5), N(seen_x));
        EXPECT_EQ(N(k == 0 ? 5 : 4), N(seen_y));
        for (uint8_t code = 0x0E; code <= 0x10; code++) {
            EXPECT_EQ(N(-1), N(dur_rec(0, k, code)));
        }
        CHARACTER h = rec_get(0, 0);
        EXPECT_EQ(N(0), N(h.cleric_memorized[21]));
    }
}

// CS-10: figure 0 of two members, HERO a fighter and M1 a mage (L 5) casting spell 1 (BLUR, use
// 4) on the own figure: "HERO CASTS A OWN SPELL" (the active's name, §13), M1's count - 1 and 0Ch
// on M1's record; HERO's record untouched. [DR-1.0.1 #317] Review cycle 1 (finding 4): with the
// sound off and on, alike: the cast's sound draws nothing. [DR-1.0.1 #376] CA-1 (CP_376 §4, D-7):
// the cast's sound 26 with the sound on, none off; BLUR's effect makes none.
UTEST(cast, CS_10_member_1)
{
    uint32_t seed[2] = {0, 0};
    for (int sound = 0; sound < 2; sound++) {
        ASSERT_TRUE(scene("cs10"));
        g_prefs.sound = (uint8_t)sound;
        mu[1].effects[0].effect = 0x79;
        mu[1].use = 4;
        snprintf(mu[1].name, sizeof mu[1].name, "OWN SPELL");
        ASSERT_TRUE(spells_save());
        ASSERT_TRUE(caster_put(1, 0x20, 5, 1, 1));
        figs[0].members = 2;
        figs[0].alive = 2;
        figs[0].able = 2;
        key_in(100, DOWN);
        key_in(200, 'C');
        brand_srand(&g_rand, 77);
        EXPECT_EQ(N(1), N(combat_cast_spell()));
        EXPECT_STREQ(sound != 0 ? "sound 26" : "", rec_text()); // [DR-1.0.1 #376] CA-1
        seed[sound] = g_rand.seed;
        CHARACTER m1 = rec_get(0, 1);
        EXPECT_EQ(N(0), N(m1.mage_memorized[1]));
        EXPECT_EQ(N(8), N(dur_of(&m1, 0x0C)));
        EXPECT_EQ(N(-1), N(dur_rec(0, 0, 0x0C)));
        EXPECT_TRUE(line_any("HERO CASTS A OWN SPELL", 0x0F));
    }
    EXPECT_EQ(N(seed[0]), N(seed[1]));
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
