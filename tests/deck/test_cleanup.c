// [DR-1.0.1 #303] deck.cleanup (TA-1.0.1.10 §4.3, §4.11, §8, AD-4, AD-7, AD-8, AD-12, AD-15;
// GD-1.0.1 PD-2, PD-6, AC-16, AC-20, Q-51, RL-1, RL-22; coding plan CP_303 §4, D-7): game/deck's
// clean-up and exec, combat_items_write_back, crew_file_purge_dead, combat_cleanup and otc_main's
// end (SJ_decomp src/otc OVL00, OVL02, CODE_04C2; docs/game/otc-combat.md "The clean-up", "Quirks";
// docs/exe-flow.md "The command lines", "At exit"). [DR-1.0.1 #305] CU-1 counts the ported tick
// handler's g_otc.ticks (coding plan CP_305 §4). [DR-1.0.1 #309] combat_loop is ported: the
// EM cases' action runs at the first "combat_weapon_get" (in combat_loop's first turn) and sets
// over, so the loop returns before its first poll (coding plan CP_309 §4 EM-1 to EM-4).
// [DR-1.0.1 #310] combat_init's crew_file_ac_update is ported: its reads of T-5.2's
// combat_item_read stub are counted apart from the log and EM-1 checks them against the test's
// model (coding plan CP_310 §4). [DR-1.0.1 #313] combat_item_read and combat_weapon_get are
// ported: the EM cases' action runs at the virtual-time observer's first call with an active
// record and phase 1, before the loop's first pass, so their logs are empty; the model reads the
// sandbox's ITEMS.ITM with char_combat_ac_update's rule (coding plan CP_313 §4).
//
// test_setup.c's fixture, copied as test_map.c does: every case starts from the program images, in
// virtual time on a fixed clock, with shutdown_init, and at the first turn ([maintenance #389])
// running the case's own action. Its scratch folder holds the save folder, the current game and an
// empty installation; the "sandbox" cases take the sandbox's installation and copies of its
// current-game files (SJPORT_GAME_DIR, read at run time; skipped without it). The rule functions
// run on a local OtcState, PARTY and stream, and each locals case checks g_otc, g_party and g_rand
// unchanged (TA-1.0.1.10 §4.11). The expectations come from the files' raw bytes and the test's own
// Borland model (s * 015A4E35h + 1, the draw (s >> 16) & 7FFFh); nothing expected is computed by
// src/. The fixture ITEMs are pattern-filled across all 88h bytes, so a changed byte outside the
// four copied fields fails.
//
// Built a second time with DECK_CLEANUP_EXITS as test_deck_cleanup_exits, whose cleanup_exit cases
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
#include "engine/anim/anim.h"
#include "engine/content/content.h"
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

enum {
    // An ITEM's fields the write-back copies (ITEM.md): flags, id, charges, quantity.
    OFF_FLAGS = 0x26,
    OFF_ID = 0x28,
    OFF_CHARGES = 0x40,
    OFF_Q = 0x41,
    // A .PIM block: 16 ITEMs.
    SLOTS = 16,
    BLOCK = SLOTS * ITEM_SIZE,
    // The fixtures' flags (no 40h) and charges.
    FLAGS = 0x0103,
    READIED = 0x40,
    CHARGES = 2,
    SEED = 0x2468
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ---------------------------------------------------------------------------- the case's action

// A case's action at "combat_loop"; NULL from start. [DR-1.0.1 #309] At the first
// "combat_weapon_get" instead (CP_309 §4). [DR-1.0.1 #313] At the virtual-time observer's first
// call with an active record and phase 1 instead (CP_313 §4).
static void (*hook_at_loop)(void);

// [DR-1.0.1 #313] The virtual-time observer: the case's action, if any, at its first call with an
// active record and phase 1 (the fight's first turn begun), which then clears itself.
static void time_seen(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    if (hook_at_loop != NULL && g_otc.active != NULL && g_otc.phase == 1) {
        void (*act)(void) = hook_at_loop;
        hook_at_loop = NULL;
        act();
    }
}

// ----------------------------------------------------------------------------- the set-up

typedef struct Fixture {
    char root[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
    char game[PATH_LEN];
} Fixture;

static Fixture fx;

// Every Raw block is also held here until raw_free or the next case's start, so that a failed
// ASSERT's early return leaks nothing past its case.
enum { POOL_MAX = 64 };
static uint8_t *pool[POOL_MAX];

static void pool_free_all(void)
{
    for (size_t i = 0; i < POOL_MAX; i++) {
        free(pool[i]);
        pool[i] = NULL;
    }
}

// Every module the functions touch at its program image, virtual time at 0 on the fixed clock;
// [maintenance #389] leaf's scratch folder made with the save folder, the current game and an empty
// installation folder, the places set and no BOARD.CRW in the hand-off store.
static bool start(const char *leaf)
{
    pool_free_all();
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL); // [DR-1.0.1 #313]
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
    hook_at_loop = NULL;
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    snprintf(fx.save, sizeof fx.save, "%s/save", fx.root);
    snprintf(fx.current, sizeof fx.current, "%s/current", fx.root);
    snprintf(fx.game, sizeof fx.game, "%s/game", fx.root);
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.save) || !host_make_dirs(fx.current) ||
        !host_make_dirs(fx.game)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    (void)files_unlink("BOARD.CRW");
    (void)files_unlink("TTEMP.CRW");
    return true;
}

// name through the game's namespace (the current game or the hand-off store), in 32 KB writes.
static bool put(const char *name, const void *bytes, size_t n)
{
    FILEOBJ *f = file_open(name, "w");
    if (f == NULL) {
        return false;
    }
    const uint8_t *p = bytes;
    size_t done = 0;
    while (done < n) {
        size_t k = n - done < 0x8000 ? n - done : 0x8000;
        if (file_write(f, p + done, (uint32_t)k) != k) {
            file_close(f);
            return false;
        }
        done += k;
    }
    file_close(f);
    return true;
}

#ifndef DECK_CLEANUP_EXITS
static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

// ------------------------------------------------------------------------------- the files

typedef struct Raw {
    uint8_t *bytes;
    size_t size;
} Raw;

static Raw raw_new(size_t size)
{
    Raw r = {calloc(size == 0 ? 1 : size, 1), size};
    if (r.bytes == NULL) {
        exit(98);
    }
    for (size_t i = 0; i < POOL_MAX; i++) {
        if (pool[i] == NULL) {
            pool[i] = r.bytes;
            return r;
        }
    }
    exit(98);
}

static void raw_free(Raw *r)
{
    for (size_t i = 0; i < POOL_MAX; i++) {
        if (pool[i] == r->bytes) {
            pool[i] = NULL;
        }
    }
    free(r->bytes);
    r->bytes = NULL;
}

// The bytes of name as the game reads them; size 0 and NULL when it cannot be opened.
static Raw get(const char *name)
{
    Raw r = {NULL, 0};
    FILEOBJ *f = file_open(name, "r");
    if (f == NULL) {
        return r;
    }
    r = raw_new(files_open_length(f));
    size_t done = 0;
    while (done < r.size) {
        size_t k = r.size - done < 0x8000 ? r.size - done : 0x8000;
        uint16_t got = file_read(f, r.bytes + done, (uint32_t)k);
        done += got;
        if (got != k) {
            break;
        }
    }
    r.size = done;
    file_close(f);
    return r;
}

// a and b of one size and the same bytes; the first difference on stderr if not.
static bool same(const char *what, const Raw *a, const Raw *b)
{
    if (a->bytes == NULL || b->bytes == NULL || a->size != b->size) {
        fprintf(stderr, "%s: sizes %zu and %zu\n", what, a->size, b->size);
        return false;
    }
    for (size_t i = 0; i < a->size; i++) {
        if (a->bytes[i] != b->bytes[i]) {
            fprintf(stderr, "%s: byte %zu is %02X, not %02X\n", what, i, a->bytes[i], b->bytes[i]);
            return false;
        }
    }
    return true;
}

// No TTEMP.CRW in the hand-off store.
static bool no_ttemp(void)
{
    Raw t = get("TTEMP.CRW");
    bool none = t.bytes == NULL;
    if (!none) {
        raw_free(&t);
    }
    return none;
}

// The sandbox's rel; NULL bytes when missing.
static Raw sand(const char *rel)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game_dir(), rel);
    Raw r = {NULL, 0};
    void *b = host_load_file(path, &r.size);
    if (b != NULL) {
        r = raw_new(r.size);
        memcpy(r.bytes, b, r.size);
        host_free(b);
    }
    return r;
}

// The sandbox's file rel as name in the current game.
static bool sand_current(const char *rel, const char *name)
{
    Raw r = sand(rel);
    bool ok = r.bytes != NULL && put(name, r.bytes, r.size);
    raw_free(&r);
    return ok;
}

// ----------------------------------------------------------------------------- the records

// A warrior (class 4) of hp, level and icon.
static CHARACTER chr(int16_t hp, uint8_t level, uint8_t icon)
{
    CHARACTER c;
    memset(&c, 0, sizeof c);
    c.hp = hp;
    c.hp_max = hp;
    c.level = level;
    c.class_bits = 4;
    c.icon = icon;
    snprintf(c.name, sizeof c.name, "HP%d LV%d", hp, level);
    return c;
}

// n records after the count word word.
static Raw crw_bytes(const CHARACTER *cs, size_t n, uint16_t word)
{
    Raw r = raw_new(2 + n * CHARACTER_SIZE);
    put_le16(r.bytes, word);
    for (size_t i = 0; i < n; i++) {
        world_character_write(&cs[i], r.bytes + 2 + i * CHARACTER_SIZE);
    }
    return r;
}

static bool crw_put(const char *name, const CHARACTER *cs, size_t n, uint16_t word)
{
    Raw r = crw_bytes(cs, n, word);
    bool ok = put(name, r.bytes, r.size);
    raw_free(&r);
    return ok;
}

// A record's hp in raw CRW bytes (after the count word).
static int16_t raw_hp(const Raw *crw, size_t record)
{
    CHARACTER c;
    world_character_read(crw->bytes + 2 + record * CHARACTER_SIZE, &c);
    return c.hp;
}

// A .PIM item: every byte a pattern of seed, then id, flags 0103h, quantity q and charges.
typedef struct PimItem {
    int block, slot;
    int16_t id;
    int8_t q;
    uint8_t charges;
} PimItem;

static void raw_item(uint8_t *p, unsigned seed, int16_t id, int8_t q, uint8_t charges)
{
    for (int k = 0; k < ITEM_SIZE; k++) {
        p[k] = (uint8_t)(seed * 37u + (unsigned)k * 7u + 1u);
    }
    put_le16(p + OFF_FLAGS, FLAGS);
    put_le16(p + OFF_ID, (uint16_t)id);
    p[OFF_CHARGES] = charges;
    p[OFF_Q] = (uint8_t)q;
}

// A .PIM of blocks blocks, each slot pattern-filled with id 0 but the given items; seed adds to
// every slot's pattern, so that two files differ.
static Raw pim_bytes(int blocks, const PimItem *items, size_t n, unsigned seed)
{
    Raw r = raw_new((size_t)blocks * BLOCK);
    for (int k = 0; k < blocks * SLOTS; k++) {
        raw_item(r.bytes + (size_t)k * ITEM_SIZE, seed + (unsigned)k, 0, 0, 0);
    }
    for (size_t i = 0; i < n; i++) {
        size_t k = (size_t)items[i].block * SLOTS + (size_t)items[i].slot;
        raw_item(r.bytes + k * ITEM_SIZE, seed + (unsigned)k, items[i].id, items[i].q,
                 items[i].charges);
    }
    return r;
}

static bool pim_put(const char *name, int blocks, const PimItem *items, size_t n, unsigned seed)
{
    Raw r = pim_bytes(blocks, items, n, seed);
    bool ok = put(name, r.bytes, r.size);
    raw_free(&r);
    return ok;
}

// Slot slot of block block in raw .PIM bytes.
static uint8_t *pim_at(const Raw *pim, int block, int slot)
{
    return pim->bytes + ((size_t)block * SLOTS + (size_t)slot) * ITEM_SIZE;
}

static int16_t item_id(const uint8_t *p) { return (int16_t)le16(p + OFF_ID); }

// ---------------------------------------------------------------------------- Borland's model

static int16_t m_draw(uint32_t *s)
{
    *s = *s * 0x015A4E35u + 1u;
    return (int16_t)((*s >> 16) & 0x7FFF);
}

static int8_t m_refill(uint32_t *s) { return (int8_t)((int32_t)m_draw(s) * 5 / 0x8000 + 15); }

static bool is_ammunition(int16_t id) { return id >= 0x3C && id <= 0x3E; }

// ---------------------------------------------------------------- the rule functions' locals

static OtcState otc_before;
static PARTY party_before;
static BorlandRand rand_before;

// g_otc, g_party and g_rand as they are, with sentinels in g_rand and g_otc.
static void globals_snap(void)
{
    g_rand.seed = 0x13572468u;
    g_otc.round = 0x55;
    memcpy(&otc_before, &g_otc, sizeof otc_before);
    memcpy(&party_before, &g_party, sizeof party_before);
    rand_before = g_rand;
}

// TA-1.0.1.10 §4.11: a rule function leaves the three alone.
static bool globals_kept(void)
{
    return memcmp(&otc_before, &g_otc, sizeof otc_before) == 0 &&
           memcmp(&party_before, &g_party, sizeof party_before) == 0 &&
           rand_before.seed == g_rand.seed;
}
#endif

#ifdef DECK_CLEANUP_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

// Each case ends the process in its call: CTest checks the exit code 1 and the stderr
// (tests/CMakeLists.txt). 99 means the exit did not come; 98 a broken fixture.

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

static OtcState x_state;

// X-1: no DEFAULT.PIM: 1C0h (TA-1.0.1.10 §7).
UTEST(cleanup_exit, X_1_default_pim)
{
    (void)utest_result;
    if (!start("x1")) {
        exit(98);
    }
    memset(&x_state, 0, sizeof x_state);
    static COMBAT_ITEM *lists[10];
    x_state.crew_items = lists;
    x_state.crew_count = 10;
    marker("X-1");
    combat_items_write_back(&x_state);
    returned();
}

// X-2: DEFAULT.PIM of 160 empty ITEMs, no CREW.PIM: 1D8h after the officers.
UTEST(cleanup_exit, X_2_crew_pim)
{
    (void)utest_result;
    static uint8_t empty[160 * ITEM_SIZE];
    if (!start("x2") || !put("DEFAULT.PIM", empty, sizeof empty)) {
        exit(98);
    }
    memset(&x_state, 0, sizeof x_state);
    static COMBAT_ITEM *lists[10];
    x_state.crew_items = lists;
    x_state.crew_count = 10;
    marker("X-2");
    combat_items_write_back(&x_state);
    returned();
}

// X-3: no OPCREW.CRW: 9Bh.
UTEST(cleanup_exit, X_3_opcrew)
{
    (void)utest_result;
    if (!start("x3")) {
        exit(98);
    }
    static char name[] = "opcrew.crw";
    marker("X-3");
    crew_file_purge_dead(name);
    returned();
}

#else

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox");                  \
        }                                                                                          \
    } while (0)

// ---------------------------------------------------------------- WB: combat_items_write_back

// The WB current game: 10 living officers; DEFAULT.CRW's 6 records 0 dead, 1 living, 2 dead, 3 and
// 4 living, 5 dead; DEFAULT.PIM officer 0's slots 0 (59, q 3), 2 (60, q 10) and 3 (61, q 4),
// officer 4's 16 slots (100 + k, q k), officer 9's slot 15 (63, q 1); CREW.PIM's 6 blocks each with
// slots 0 and 5 (ids 120 + 2b and 121 + 2b, q 5 + b, charges 3). Every item flags 0103h.
static const int16_t wb_hp[6] = {0, 1, 0, 1, 1, 0};

static PimItem wb_officer_items[3 + 16 + 1];

static size_t wb_officers(void)
{
    size_t n = 0;
    wb_officer_items[n++] = (PimItem){0, 0, 59, 3, CHARGES};
    wb_officer_items[n++] = (PimItem){0, 2, 60, 10, CHARGES};
    wb_officer_items[n++] = (PimItem){0, 3, 61, 4, CHARGES};
    for (int k = 0; k < 16; k++) {
        wb_officer_items[n++] = (PimItem){4, k, (int16_t)(100 + k), (int8_t)k, CHARGES};
    }
    wb_officer_items[n++] = (PimItem){9, 15, 63, 1, CHARGES};
    return n;
}

// The sailors' CREW.PIM of blocks blocks.
static bool wb_crew_pim(int blocks)
{
    PimItem *items = calloc((size_t)blocks * 2, sizeof *items);
    if (items == NULL) {
        return false;
    }
    for (int b = 0; b < blocks; b++) {
        items[b * 2] = (PimItem){b, 0, (int16_t)(120 + 2 * b), (int8_t)(5 + b), 3};
        items[b * 2 + 1] = (PimItem){b, 5, (int16_t)(121 + 2 * b), (int8_t)(5 + b), 3};
    }
    bool ok = pim_put("CREW.PIM", blocks, items, (size_t)blocks * 2, 0x500);
    free(items);
    return ok;
}

static bool wb_party(void)
{
    PARTY p;
    memset(&p, 0, sizeof p);
    for (int i = 0; i < 10; i++) {
        p.crew[i] = chr(1, 1, (uint8_t)(9 + i));
    }
    static uint8_t pty[PARTY_SIZE];
    world_party_write(&p, pty);
    return put("DEFAULT.PTY", pty, sizeof pty);
}

// The sailors of hp (count word n).
static bool wb_sailors(const int16_t *hp, size_t n)
{
    CHARACTER *cs = calloc(n == 0 ? 1 : n, sizeof *cs);
    if (cs == NULL) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        cs[i] = chr(hp[i], 1, 20);
    }
    bool ok = crw_put("DEFAULT.CRW", cs, n, (uint16_t)n);
    free(cs);
    return ok;
}

static bool wb_setup(const char *leaf)
{
    return start(leaf) && wb_party() && wb_sailors(wb_hp, COUNT(wb_hp)) &&
           pim_put("DEFAULT.PIM", 10, wb_officer_items, wb_officers(), 0) && wb_crew_pim(6);
}

static PARTY wb_party_out;
static OtcState wb_s;
static BorlandRand wb_rng;

// board_crew_build on the locals from SEED.
static void wb_build(void)
{
    memset(&wb_party_out, 0, sizeof wb_party_out);
    memset(&wb_s, 0, sizeof wb_s);
    wb_rng.seed = SEED;
    board_crew_build(&wb_party_out, &wb_s, &wb_rng);
}

// The locals' lists freed.
static void wb_free(OtcState *s)
{
    item_lists_free(s->crew_items, s->crew_count);
    mem_free(s->sailor_index, NULL);
    s->crew_items = NULL;
    s->sailor_index = NULL;
}

// WB-1's changes: officer 0's entry 0 flags | 40h, entry 1 q R1 - 3, entry 2 id 0; officer 9's
// charges 1; crew_items[10] q 2, charges 9, id 0; [11]'s 2nd entry q 7.
static void wb1_change(OtcState *s, int8_t r1)
{
    s->crew_items[0][0].flags |= READIED;
    s->crew_items[0][1].quantity = (int8_t)(r1 - 3);
    s->crew_items[0][2].id = 0;
    s->crew_items[9][0].charges = 1;
    s->crew_items[10][0].quantity = 2;
    s->crew_items[10][0].charges = 9;
    s->crew_items[10][0].id = 0;
    s->crew_items[11][1].quantity = 7;
}

// WB-1's (changed) or WB-2's DEFAULT.PIM and CREW.PIM from the files' bytes before.
static void wb1_expect(Raw *pim, Raw *crew, int8_t r1, int8_t r2, bool changed)
{
    pim_at(pim, 0, 2)[OFF_Q] = (uint8_t)(changed ? r1 - 3 : r1);
    pim_at(pim, 0, 3)[OFF_Q] = (uint8_t)r2;
    if (changed) {
        put_le16(pim_at(pim, 0, 0) + OFF_FLAGS, FLAGS | READIED);
        put_le16(pim_at(pim, 0, 3) + OFF_ID, 0);
        pim_at(pim, 9, 15)[OFF_CHARGES] = 1;
    }
    static const int living[3] = {1, 3, 4};
    for (int k = 0; k < 3; k++) {
        put_le16(pim_at(crew, living[k], 0) + OFF_FLAGS, FLAGS | READIED);
        put_le16(pim_at(crew, living[k], 5) + OFF_FLAGS, FLAGS | READIED);
    }
    if (changed) {
        pim_at(crew, 1, 0)[OFF_Q] = 2;
        pim_at(crew, 1, 0)[OFF_CHARGES] = 9;
        pim_at(crew, 3, 5)[OFF_Q] = 7;
    }
}

// WB-1: the officers' copy with the id (GD-1.0.1 Q-51: the arrows' refilled count less what he
// spent, not the file's; an entry whose id went to 0 keeps its refilled count), the sailors' at
// their own blocks through sailor_index, without the id; every other byte and the lengths
// unchanged.
UTEST(cleanup, WB_1_write_back)
{
    ASSERT_TRUE(wb_setup("wb1"));
    Raw pim = get("DEFAULT.PIM");
    Raw crew = get("CREW.PIM");
    ASSERT_TRUE(pim.size == 10 * BLOCK && crew.size == 6 * BLOCK);
    wb_build();
    uint32_t m = SEED;
    int8_t r1 = m_refill(&m);
    int8_t r2 = m_refill(&m);
    ASSERT_EQ(N(13), N(wb_s.crew_count));
    EXPECT_EQ(N(1), N(wb_s.sailor_index[10]));
    EXPECT_EQ(N(3), N(wb_s.sailor_index[11]));
    EXPECT_EQ(N(4), N(wb_s.sailor_index[12]));
    ASSERT_EQ(N(r1), N(wb_s.crew_items[0][1].quantity));
    ASSERT_EQ(N(r2), N(wb_s.crew_items[0][2].quantity));
    wb1_change(&wb_s, r1);
    combat_items_write_back(&wb_s);
    wb1_expect(&pim, &crew, r1, r2, true);
    Raw pim_after = get("DEFAULT.PIM");
    Raw crew_after = get("CREW.PIM");
    EXPECT_TRUE(same("DEFAULT.PIM", &pim_after, &pim));
    EXPECT_TRUE(same("CREW.PIM", &crew_after, &crew));
    wb_free(&wb_s);
}

// WB-2: nothing changed: only the refills and the 40h.
UTEST(cleanup, WB_2_unchanged)
{
    ASSERT_TRUE(wb_setup("wb2"));
    Raw pim = get("DEFAULT.PIM");
    Raw crew = get("CREW.PIM");
    ASSERT_TRUE(pim.bytes != NULL && crew.bytes != NULL);
    wb_build();
    uint32_t m = SEED;
    int8_t r1 = m_refill(&m);
    int8_t r2 = m_refill(&m);
    combat_items_write_back(&wb_s);
    wb1_expect(&pim, &crew, r1, r2, false);
    Raw pim_after = get("DEFAULT.PIM");
    Raw crew_after = get("CREW.PIM");
    EXPECT_TRUE(same("DEFAULT.PIM", &pim_after, &pim));
    EXPECT_TRUE(same("CREW.PIM", &crew_after, &crew));
    wb_free(&wb_s);
}

// WB-3: officer 4's 16 entries, entry k's q 30 + k: slot k holds it, slot 15 last.
UTEST(cleanup, WB_3_sixteen)
{
    ASSERT_TRUE(wb_setup("wb3"));
    wb_build();
    for (int k = 0; k < 16; k++) {
        ASSERT_EQ(N(100 + k), N(wb_s.crew_items[4][k].id));
        wb_s.crew_items[4][k].quantity = (int8_t)(30 + k);
    }
    combat_items_write_back(&wb_s);
    Raw pim = get("DEFAULT.PIM");
    ASSERT_TRUE(pim.size == 10 * BLOCK);
    for (int k = 0; k < 16; k++) {
        EXPECT_EQ(N(30 + k), N((int8_t)pim_at(&pim, 4, k)[OFF_Q]));
        EXPECT_EQ(N(100 + k), N(item_id(pim_at(&pim, 4, k))));
    }
    wb_free(&wb_s);
}

// WB-4: WB-1, then board_crew_build again on the stream: officer 0's arrows (slot 2) refilled to
// the model's next draw (GD-1.0.1 AC-20); slot 3 gone from his block.
UTEST(cleanup, WB_4_next_fight)
{
    ASSERT_TRUE(wb_setup("wb4"));
    wb_build();
    uint32_t m = SEED;
    int8_t r1 = m_refill(&m);
    (void)m_refill(&m);
    wb1_change(&wb_s, r1);
    combat_items_write_back(&wb_s);
    wb_free(&wb_s);
    BorlandRand rng = wb_rng;
    ASSERT_EQ(N(m), N(rng.seed));
    int8_t r3 = m_refill(&m);
    memset(&wb_party_out, 0, sizeof wb_party_out);
    memset(&wb_s, 0, sizeof wb_s);
    board_crew_build(&wb_party_out, &wb_s, &rng);
    static const int16_t ids0[16] = {59, 0, 60, 0};
    for (int j = 0; j < 16; j++) {
        EXPECT_EQ(N(ids0[j]), N(wb_party_out.crew[0].item_ids[j]));
    }
    EXPECT_EQ(N(59), N(wb_s.crew_items[0][0].id));
    EXPECT_EQ(N(60), N(wb_s.crew_items[0][1].id));
    EXPECT_EQ(N(r3), N(wb_s.crew_items[0][1].quantity));
    EXPECT_EQ(N(m), N(rng.seed));
    wb_free(&wb_s);
}

// WB-5: 33 sailors, 0-30 dead: blocks 31 (at 67,456, past 64 KB) and 32 written, the rest of
// CREW.PIM byte-identical.
UTEST(cleanup, WB_5_past_64k)
{
    int16_t hp[33];
    for (int i = 0; i < 33; i++) {
        hp[i] = (int16_t)(i < 31 ? 0 : 1);
    }
    ASSERT_TRUE(start("wb5") && wb_party() && wb_sailors(hp, 33) &&
                pim_put("DEFAULT.PIM", 10, wb_officer_items, wb_officers(), 0) && wb_crew_pim(33));
    Raw crew = get("CREW.PIM");
    ASSERT_EQ(N(33 * BLOCK), N(crew.size));
    wb_build();
    ASSERT_EQ(N(12), N(wb_s.crew_count));
    EXPECT_EQ(N(31), N(wb_s.sailor_index[10]));
    EXPECT_EQ(N(32), N(wb_s.sailor_index[11]));
    wb_s.crew_items[10][0].quantity = 11;
    wb_s.crew_items[11][1].charges = 12;
    combat_items_write_back(&wb_s);
    EXPECT_EQ(N(67456), N(pim_at(&crew, 31, 0) - crew.bytes));
    for (int b = 31; b < 33; b++) {
        put_le16(pim_at(&crew, b, 0) + OFF_FLAGS, FLAGS | READIED);
        put_le16(pim_at(&crew, b, 5) + OFF_FLAGS, FLAGS | READIED);
    }
    pim_at(&crew, 31, 0)[OFF_Q] = 11;
    pim_at(&crew, 32, 5)[OFF_CHARGES] = 12;
    Raw after = get("CREW.PIM");
    EXPECT_TRUE(same("CREW.PIM", &after, &crew));
    wb_free(&wb_s);
}

// WB-6: DEFAULT.PIM cut to 159 ITEMs, officer 9's 63 at slot 14: board_crew_build's stale read
// gives his block 2 entries (CP_302 D-8); the whole read writes entry 0's values, the short one
// nothing.
UTEST(cleanup, WB_6_short_read)
{
    ASSERT_TRUE(start("wb6"));
    size_t n = wb_officers();
    wb_officer_items[n - 1].slot = 14;
    Raw full = pim_bytes(10, wb_officer_items, n, 0);
    int16_t none = 0;
    ASSERT_TRUE(wb_party() && wb_sailors(&none, 0) &&
                put("DEFAULT.PIM", full.bytes, 159 * ITEM_SIZE) && wb_crew_pim(1));
    Raw pim = get("DEFAULT.PIM");
    ASSERT_EQ(N(159 * ITEM_SIZE), N(pim.size));
    wb_build();
    ASSERT_EQ(N(10), N(wb_s.crew_count));
    ASSERT_EQ(N(63), N(wb_s.crew_items[9][0].id));
    ASSERT_EQ(N(63), N(wb_s.crew_items[9][1].id));
    wb_s.crew_items[9][0].charges = 1;
    wb_s.crew_items[9][1].quantity = 5;
    combat_items_write_back(&wb_s);
    uint32_t m = SEED;
    pim_at(&pim, 0, 2)[OFF_Q] = (uint8_t)m_refill(&m);
    pim_at(&pim, 0, 3)[OFF_Q] = (uint8_t)m_refill(&m);
    pim_at(&pim, 9, 14)[OFF_CHARGES] = 1;
    Raw after = get("DEFAULT.PIM");
    EXPECT_TRUE(same("DEFAULT.PIM", &after, &pim));
    EXPECT_EQ(N(1), N((int8_t)pim_at(&after, 9, 14)[OFF_Q]));
    wb_free(&wb_s);
}

// WB-7: TA-1.0.1.10 §4.11.
UTEST(cleanup, WB_7_locals)
{
    ASSERT_TRUE(wb_setup("wb7"));
    wb_build();
    wb1_change(&wb_s, 15);
    globals_snap();
    combat_items_write_back(&wb_s);
    EXPECT_TRUE(globals_kept());
    wb_free(&wb_s);
}

// ------------------------------------------------------------------- PG: crew_file_purge_dead

static char opcrew_name[] = "opcrew.crw";

// The purge's expectation: the count word living, then records keep of raw (after its word).
static Raw pg_expect(const Raw *raw, const int *keep, size_t n)
{
    Raw r = raw_new(2 + n * CHARACTER_SIZE);
    put_le16(r.bytes, (uint16_t)n);
    for (size_t i = 0; i < n; i++) {
        memcpy(r.bytes + 2 + i * CHARACTER_SIZE, raw->bytes + 2 + (size_t)keep[i] * CHARACTER_SIZE,
               CHARACTER_SIZE);
    }
    return r;
}

// The records of hp, levels 1 + i, after the count word word.
static Raw pg_put(const int16_t *hp, size_t n, uint16_t word)
{
    CHARACTER cs[8];
    for (size_t i = 0; i < n; i++) {
        cs[i] = chr(hp[i], (uint8_t)(1 + i), 30);
    }
    Raw r = crw_bytes(cs, n, word);
    if (!put("OPCREW.CRW", r.bytes, r.size)) {
        r.size = 0;
    }
    return r;
}

// PG-1: hp 1, 0, -3, 7, 1: count 3, records 0, 3 and 4 byte-exact; no TTEMP.CRW.
UTEST(cleanup, PG_1_living)
{
    ASSERT_TRUE(start("pg1"));
    static const int16_t hp[5] = {1, 0, -3, 7, 1};
    Raw raw = pg_put(hp, 5, 5);
    ASSERT_TRUE(raw.size > 0);
    crew_file_purge_dead(opcrew_name);
    static const int keep[3] = {0, 3, 4};
    Raw want = pg_expect(&raw, keep, 3);
    Raw after = get("OPCREW.CRW");
    EXPECT_TRUE(same("OPCREW.CRW", &after, &want));
    EXPECT_TRUE(no_ttemp());
}

// PG-2: the count word 3 before a 4th living record: the 4th dropped.
UTEST(cleanup, PG_2_count_word)
{
    ASSERT_TRUE(start("pg2"));
    static const int16_t hp[4] = {1, 2, 3, 4};
    Raw raw = pg_put(hp, 4, 3);
    ASSERT_TRUE(raw.size > 0);
    crew_file_purge_dead(opcrew_name);
    static const int keep[3] = {0, 1, 2};
    Raw want = pg_expect(&raw, keep, 3);
    Raw after = get("OPCREW.CRW");
    EXPECT_TRUE(same("OPCREW.CRW", &after, &want));
}

// PG-3: both dead: 2 bytes, count 0.
UTEST(cleanup, PG_3_all_dead)
{
    ASSERT_TRUE(start("pg3"));
    static const int16_t hp[2] = {0, -1};
    Raw raw = pg_put(hp, 2, 2);
    ASSERT_TRUE(raw.size > 0);
    crew_file_purge_dead(opcrew_name);
    Raw after = get("OPCREW.CRW");
    ASSERT_EQ(N(2), N(after.size));
    EXPECT_EQ(N(0), N(le16(after.bytes)));
    EXPECT_TRUE(no_ttemp());
}

// C8's largest count: 144 records, dead at 0, 63, 100 and 142.
static Raw pg4_raw(void)
{
    static CHARACTER cs[144];
    for (int i = 0; i < 144; i++) {
        int16_t hp = (int16_t)(i == 0 || i == 63 || i == 100 || i == 142 ? 0 : 1 + i % 7);
        cs[i] = chr(hp, (uint8_t)(i % 9), 30);
        cs[i].item_ids[0] = (int16_t)i;
    }
    return crw_bytes(cs, 144, 144);
}

// PG-4: count 140, the living in order, the 144th last; past 64 KB.
UTEST(cleanup, PG_4_144)
{
    ASSERT_TRUE(start("pg4"));
    Raw raw = pg4_raw();
    ASSERT_TRUE(put("OPCREW.CRW", raw.bytes, raw.size));
    crew_file_purge_dead(opcrew_name);
    static int keep[140];
    size_t n = 0;
    for (int i = 0; i < 144; i++) {
        if (raw_hp(&raw, (size_t)i) > 0) {
            keep[n++] = i;
        }
    }
    ASSERT_EQ(N(140), N(n));
    EXPECT_EQ(N(143), N(keep[139]));
    Raw want = pg_expect(&raw, keep, n);
    Raw after = get("OPCREW.CRW");
    EXPECT_TRUE(same("OPCREW.CRW", &after, &want));
    EXPECT_TRUE(after.size > 0x10000);
    EXPECT_TRUE(no_ttemp());
}

// PG-5: a 5,000-byte TTEMP.CRW in the hand-off store first: PG-1's bytes exactly, no TTEMP.CRW.
UTEST(cleanup, PG_5_old_ttemp)
{
    ASSERT_TRUE(start("pg5"));
    Raw old = raw_new(5000);
    memset(old.bytes, 0xA5, old.size);
    ASSERT_TRUE(put("TTEMP.CRW", old.bytes, old.size));
    static const int16_t hp[5] = {1, 0, -3, 7, 1};
    Raw raw = pg_put(hp, 5, 5);
    ASSERT_TRUE(raw.size > 0);
    crew_file_purge_dead(opcrew_name);
    static const int keep[3] = {0, 3, 4};
    Raw want = pg_expect(&raw, keep, 3);
    Raw after = get("OPCREW.CRW");
    EXPECT_TRUE(same("OPCREW.CRW", &after, &want));
    EXPECT_TRUE(no_ttemp());
}

// PG-6: record 0 dead and undead, 1 and 2 living: before the purge enemy_items_load sees the
// undead first (enemy_talks 0), after it the living (GD-1.0.1 PD-2): talks 1, count 2.
UTEST(cleanup, PG_6_second_fight)
{
    ASSERT_TRUE(start("pg6"));
    CHARACTER cs[3] = {chr(0, 5, 30), chr(4, 3, 30), chr(2, 4, 30)};
    cs[0].creature_bits = 0x200;
    ASSERT_TRUE(crw_put("OPCREW.CRW", cs, 3, 3));
    OtcState s;
    BorlandRand rng = {SEED};
    memset(&s, 0, sizeof s);
    s.enemy_talks = 1;
    EXPECT_EQ(N(2), N(enemy_items_load(&s, opcrew_name, &rng)));
    EXPECT_EQ(N(0), N(s.enemy_talks));
    EXPECT_EQ(N(3), N(s.enemy_count));
    EXPECT_EQ(N(7), N(s.enemy_levels));
    item_lists_free(s.enemy_items, s.enemy_count);
    crew_file_purge_dead(opcrew_name);
    memset(&s, 0, sizeof s);
    s.enemy_talks = 1;
    EXPECT_EQ(N(2), N(enemy_items_load(&s, opcrew_name, &rng)));
    EXPECT_EQ(N(1), N(s.enemy_talks));
    EXPECT_EQ(N(2), N(s.enemy_count));
    EXPECT_EQ(N(7), N(s.enemy_levels));
    item_lists_free(s.enemy_items, s.enemy_count);
}

// PG-7: TA-1.0.1.10 §4.11.
UTEST(cleanup, PG_7_locals)
{
    ASSERT_TRUE(start("pg7"));
    static const int16_t hp[5] = {1, 0, -3, 7, 1};
    Raw raw = pg_put(hp, 5, 5);
    ASSERT_TRUE(raw.size > 0);
    globals_snap();
    crew_file_purge_dead(opcrew_name);
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------- CU, EM: combat_cleanup, otc_main

// The sandbox as installation; its current game's files copied, OPCREW.CRW as DEFAULT.CRW unless
// opcrew is false, PREFS.DAT music `music`.
static bool sandbox_setup(const char *leaf, bool opcrew, uint8_t music)
{
    if (!start(leaf) || !content_set_installation(game_dir())) {
        return false;
    }
    PREFS p = {music, 1, 1, 1, 2, 3};
    uint8_t prefs[PREFS_SIZE];
    world_prefs_write(&p, prefs);
    return sand_current("DEFAULT.CRW", "DEFAULT.CRW") &&
           sand_current("DEFAULT.PTY", "DEFAULT.PTY") &&
           sand_current("DEFAULT.PIM", "DEFAULT.PIM") && sand_current("CREW.PIM", "CREW.PIM") &&
           put("PREFS.DAT", prefs, sizeof prefs) &&
           (!opcrew || sand_current("DEFAULT.CRW", "OPCREW.CRW"));
}

// lib_init(3)'s engine and the mode, a key queued, the seed SEED.
static void ci_lib(void)
{
    lib_init(3);
    shutdown_init();
    video_load_mode();
    HostInput key;
    memset(&key, 0, sizeof key);
    key.kind = HOST_KEY;
    key.scan = 0x1E;
    key.down = true;
    (void)host_push_input(&key);
    (void)kbd_poll();
    g_rand.seed = SEED;
}

// OPCREW record r's hp 0 through g_otc.opcrew_file, the fight's own object.
static bool opcrew_kill(int r)
{
    uint8_t rec[CHARACTER_SIZE];
    int32_t at = 2 + r * CHARACTER_SIZE;
    if (file_seek(g_otc.opcrew_file, at, 0) != 0 ||
        file_read(g_otc.opcrew_file, rec, CHARACTER_SIZE) != CHARACTER_SIZE) {
        return false;
    }
    CHARACTER c;
    world_character_read(rec, &c);
    c.hp = 0;
    world_character_write(&c, rec);
    return file_seek(g_otc.opcrew_file, at, 0) == 0 &&
           file_write(g_otc.opcrew_file, rec, CHARACTER_SIZE) == CHARACTER_SIZE;
}

// [DR-1.0.1 #310] r's bytes as the open f holds them: combat_init's armour classes are written
// through the handle, which the store's copy shows only at the close (CP_310 §4).
static bool reread(FILEOBJ *f, Raw *r)
{
    return f != NULL && file_seek(f, 0, 0) == 0 &&
           file_read(f, r->bytes, (uint32_t)r->size) == (uint16_t)r->size;
}

// The model's refill of every officer's ammunition slot in raw DEFAULT.PIM, in officer then slot
// order from SEED; *draws their count.
static void cu_refills(const Raw *pim, int8_t r[10][16], int *draws)
{
    uint32_t m = SEED;
    *draws = 0;
    for (int o = 0; o < 10; o++) {
        for (int j = 0; j < 16; j++) {
            r[o][j] = 0;
            if (is_ammunition(item_id(pim_at(pim, o, j)))) {
                r[o][j] = m_refill(&m);
                (*draws)++;
            }
        }
    }
}

// The slot of block's entry k in raw .PIM bytes (its k-th nonzero id); -1 when none.
static int entry_slot(const Raw *pim, int block, int k)
{
    for (int j = 0; j < 16; j++) {
        if (item_id(pim_at(pim, block, j)) != 0 && k-- == 0) {
            return j;
        }
    }
    return -1;
}

// The purge's expectation of raw OPCREW.CRW less the killed records.
static Raw cu_purged(const Raw *op, const int *killed, size_t k)
{
    size_t count = le16(op->bytes);
    static int keep[200];
    size_t n = 0;
    for (size_t i = 0; i < count && n < COUNT(keep); i++) {
        bool dead = raw_hp(op, i) < 1;
        for (size_t j = 0; j < k; j++) {
            dead = dead || (size_t)killed[j] == i;
        }
        if (!dead) {
            keep[n++] = (int)i;
        }
    }
    return pg_expect(op, keep, n);
}

static const int cu_killed[3] = {0, 14, 29};

// CU-1: combat_init(1, 1, 0), music off, its tick handler running; then three enemies killed and a
// BOARD.CRW byte changed through the fight's objects, officer 0's arrows spent and his entry 0's
// charges 7, sailor 4's entry 0 q -1, the suspension 5; then combat_cleanup: the files as
// CP_303 §4 lists, everything freed, nothing drawn from the stream, unregistered. [DR-1.0.1 #305]
// The ported handler logs nothing: it runs while g_otc.ticks counts, and stops with the clean-up
// (CP_305 §4 CU-1).
UTEST(cleanup, CU_1_cleanup)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_setup("cu1", true, 0));
    Raw pim = get("DEFAULT.PIM");
    Raw crew = get("CREW.PIM");
    Raw op = get("OPCREW.CRW");
    ASSERT_TRUE(pim.size == 10 * BLOCK && crew.size == 30 * BLOCK && op.size > 2);
    ASSERT_EQ(N(30), N(le16(op.bytes)));
    ci_lib();
    size_t mem0 = mem_test_live();
    int draw0 = draw_test_live_blocks();
    combat_init(1, 1, 0);
    ASSERT_EQ(N(30), N(g_otc.enemy_count));
    for (int i = 0; i < 20 && g_otc.ticks == 0; i++) {
        timer_run_ticks();
    }
    ASSERT_NE(N(0), N(g_otc.ticks));
    Raw board = get("BOARD.CRW");
    ASSERT_TRUE(board.size == 40 * CHARACTER_SIZE);
    ASSERT_TRUE(reread(g_otc.board_file, &board)); // [DR-1.0.1 #310]
    ASSERT_TRUE(reread(g_otc.opcrew_file, &op));
    for (size_t i = 0; i < COUNT(cu_killed); i++) {
        ASSERT_TRUE(opcrew_kill(cu_killed[i]));
    }
    uint8_t byte = (uint8_t)(board.bytes[0x100] ^ 0x5A);
    ASSERT_EQ(N(0), N(file_seek(g_otc.board_file, 0x100, 0)));
    ASSERT_EQ(N(1), N(file_write(g_otc.board_file, &byte, 1)));
    board.bytes[0x100] = byte;
    int8_t r[10][16];
    int draws = 0;
    cu_refills(&pim, r, &draws);
    ASSERT_EQ(N(6), N(draws));
    int ammo0 = -1;
    for (int j = 0; j < 16 && ammo0 < 0; j++) {
        ammo0 = r[0][j] != 0 ? j : -1;
    }
    ASSERT_TRUE(ammo0 >= 0);
    int k_ammo = 0;
    for (int j = 0; j < ammo0; j++) {
        k_ammo += item_id(pim_at(&pim, 0, j)) != 0 ? 1 : 0;
    }
    ASSERT_EQ(N(r[0][ammo0]), N(g_otc.crew_items[0][k_ammo].quantity));
    g_otc.crew_items[0][k_ammo].quantity = (int8_t)(r[0][ammo0] - 3);
    g_otc.crew_items[0][0].charges = 7;
    int sailor4 = entry_slot(&crew, 4, 0);
    int officer0 = entry_slot(&pim, 0, 0);
    ASSERT_TRUE(sailor4 >= 0 && officer0 >= 0);
    g_otc.crew_items[14][0].quantity = -1;
    g_timer_suspended = 5;
    uint32_t seed = g_rand.seed;
    uint16_t ticks = g_otc.ticks;

    combat_cleanup();

    EXPECT_EQ(N(0), N(g_timer_suspended));
    for (int i = 0; i < 20; i++) {
        timer_run_ticks();
    }
    EXPECT_EQ(N(ticks), N(g_otc.ticks));
    Raw board_after = get("BOARD.CRW");
    EXPECT_TRUE(same("BOARD.CRW", &board_after, &board));
    Raw want_op = cu_purged(&op, cu_killed, COUNT(cu_killed));
    EXPECT_EQ(N(27), N(le16(want_op.bytes)));
    Raw op_after = get("OPCREW.CRW");
    EXPECT_TRUE(same("OPCREW.CRW", &op_after, &want_op));
    EXPECT_TRUE(no_ttemp());
    for (int o = 0; o < 10; o++) {
        for (int j = 0; j < 16; j++) {
            if (r[o][j] != 0) {
                pim_at(&pim, o, j)[OFF_Q] = (uint8_t)(o == 0 && j == ammo0 ? r[o][j] - 3 : r[o][j]);
            }
        }
    }
    pim_at(&pim, 0, officer0)[OFF_CHARGES] = 7;
    Raw pim_after = get("DEFAULT.PIM");
    EXPECT_TRUE(same("DEFAULT.PIM", &pim_after, &pim));
    for (int b = 0; b < 30; b++) {
        for (int j = 0; j < 16; j++) {
            uint8_t *p = pim_at(&crew, b, j);
            if (item_id(p) != 0) {
                put_le16(p + OFF_FLAGS, (uint16_t)(le16(p + OFF_FLAGS) | READIED));
            }
        }
    }
    pim_at(&crew, 4, sailor4)[OFF_Q] = 0xFF;
    Raw crew_after = get("CREW.PIM");
    EXPECT_TRUE(same("CREW.PIM", &crew_after, &crew));
    EXPECT_EQ(N(mem0), N(mem_test_live()));
    EXPECT_EQ(N(draw0), N(draw_test_live_blocks()));
    EXPECT_EQ(N(seed), N(g_rand.seed));
    // Unregistered: a second pass changes nothing.
    shutdown_run_all();
    EXPECT_EQ(N(mem0), N(mem_test_live()));
    Raw op_again = get("OPCREW.CRW");
    EXPECT_TRUE(same("OPCREW.CRW again", &op_again, &want_op));
}

// CU-2: the walk (all three enemies dead): OPCREW.CRW 2 bytes, count 0; active (the captain) not
// freed; the op item blocks leak (otc-combat.md "Quirks"): 3 blocks live.
UTEST(cleanup, CU_2_walk)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_setup("cu2", false, 0));
    CHARACTER c[3] = {chr(0, 1, 0x0D), chr(0, 1, 0x0D), chr(-2, 1, 0x0D)};
    ASSERT_TRUE(crw_put("OPCREW.CRW", c, 3, 3));
    ci_lib();
    size_t mem0 = mem_test_live();
    combat_init(1, 1, 0);
    ASSERT_EQ(N(0x32), N(g_otc.phase));
    ASSERT_TRUE(g_otc.active == &g_party.crew[0]);
    combat_cleanup();
    Raw after = get("OPCREW.CRW");
    ASSERT_EQ(N(2), N(after.size));
    EXPECT_EQ(N(0), N(le16(after.bytes)));
    EXPECT_TRUE(no_ttemp());
    EXPECT_EQ(N(mem0 + 3), N(mem_test_live()));
}

// CU-3: active a block of its own: freed at phase 31h, kept at 32h.
UTEST(cleanup, CU_3_active_by_phase)
{
    SANDBOX_CASE();
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(sandbox_setup(k == 0 ? "cu3a" : "cu3b", true, 0));
        ci_lib();
        size_t mem0 = mem_test_live();
        combat_init(1, 1, 0);
        CHARACTER *active = mem_alloc("cu3", (uint32_t)sizeof(CHARACTER));
        ASSERT_TRUE(active != NULL);
        g_otc.active = active;
        g_otc.phase = (uint8_t)(k == 0 ? 0x31 : 0x32);
        combat_cleanup();
        EXPECT_EQ(N(mem0 + (size_t)k), N(mem_test_live()));
        if (k == 1) {
            mem_free(active, NULL);
        }
    }
}

// CU-4: CU-1's purge as OPCREW.CRW of a new fight (GD-1.0.1 AC-16): 27 enemies, their levels, 28
// figures, every enemy figure's members living.
static uint8_t cu4_bytes[2 + 30 * CHARACTER_SIZE];
static size_t cu4_n;

UTEST(cleanup, CU_4_second_fight)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_setup("cu4a", true, 0));
    ci_lib();
    combat_init(1, 1, 0);
    for (size_t i = 0; i < COUNT(cu_killed); i++) {
        ASSERT_TRUE(opcrew_kill(cu_killed[i]));
    }
    combat_cleanup();
    Raw purged = get("OPCREW.CRW");
    ASSERT_TRUE(purged.bytes != NULL && purged.size <= sizeof cu4_bytes);
    memcpy(cu4_bytes, purged.bytes, purged.size);
    cu4_n = purged.size;

    ASSERT_TRUE(sandbox_setup("cu4b", true, 0));
    ASSERT_TRUE(put("OPCREW.CRW", cu4_bytes, cu4_n));
    Raw op = get("OPCREW.CRW");
    ASSERT_EQ(N(2 + 27 * CHARACTER_SIZE), N(op.size));
    int levels = 0;
    for (size_t i = 0; i < 27; i++) {
        CHARACTER c;
        world_character_read(op.bytes + 2 + i * CHARACTER_SIZE, &c);
        EXPECT_TRUE(c.hp > 0);
        levels += c.level;
    }
    ci_lib();
    combat_init(1, 1, 0);
    EXPECT_EQ(N(27), N(g_otc.enemy_count));
    EXPECT_EQ(N(54), N(levels));
    EXPECT_EQ(N(levels), N(g_otc.enemy_levels));
    EXPECT_EQ(N(28), N(g_otc.figure_count));
    int enemies = 0;
    for (int i = 0; i < g_otc.figure_count; i++) {
        const FIGURE *f = &g_otc.figures[i];
        if (f->side != 1) {
            continue;
        }
        EXPECT_EQ(N(f->members), N(f->alive));
        for (int m = 0; m < f->members; m++) {
            EXPECT_TRUE(raw_hp(&op, (size_t)f->first + (size_t)m) > 0);
            enemies++;
        }
    }
    EXPECT_EQ(N(27), N(enemies));
}

// EM: otc_main(1, 1, 0) to its exec, the hook setting talk_result and loot at "combat_loop"; EM-1
// kills OPCREW record 5 there and registers a probe handler, which records at its first call
// (otc_main's own shutdown_run_all) the live blocks and OPCREW.CRW. [DR-1.0.1 #309] The action
// runs at combat_loop's first "combat_weapon_get" and also sets over; it records the first
// active's ai, which decides the log's tail (CP_309 §4). [DR-1.0.1 #313] It runs at time_seen's
// first call in the first turn instead, so no stub is reached and the log is empty (CP_313 §4).
static uint8_t em_talk;
static uint8_t em_loot;
static bool em_probe;
static bool em_probe_seen;
static size_t em_probe_mem;
static int em_probe_count;
static bool em_probe_ttemp;
static bool em_kill_ok;
static uint8_t em_ai;

static void em_probe_handler(void)
{
    if (em_probe_seen) {
        return;
    }
    em_probe_seen = true;
    em_probe_mem = mem_test_live();
    Raw op = get("OPCREW.CRW");
    em_probe_count = op.bytes != NULL && op.size >= 2 ? le16(op.bytes) : -1;
    if (op.bytes != NULL) {
        raw_free(&op);
    }
    em_probe_ttemp = !no_ttemp();
}

// [DR-1.0.1 #310] GD-1.0.1 PD-63's DEX entries, DEX 0-18 (SJ_decomp OVL03.c's
// g_combat_dex_ac_adjust).
static const int8_t dex_entry[19] = {0, -5, -5, -4, -3, -2, -1, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 4};

// [DR-1.0.1 #313] The model's read of item id over buf (88h bytes): the sandbox's ITEMS.ITM bytes
// at id x 88h as far as the file holds them, the rest kept (as combat_item_read's short read).
static void item_model_read(const Raw *itm, int16_t id, uint8_t *buf, ITEM *it)
{
    long at = (long)id * ITEM_SIZE;
    for (long k = 0; k < ITEM_SIZE; k++) {
        if (at >= 0 && (size_t)(at + k) < itm->size) {
            buf[k] = itm->bytes[at + k];
        }
    }
    world_item_read(buf, it);
}

// [DR-1.0.1 #313] An 8-bit add of the armour class (char_combat_ac_update's).
static int8_t ac_add_model(int8_t ac, int8_t a, int8_t b)
{
    uint8_t v = (uint8_t)((uint8_t)ac + (uint8_t)a + (uint8_t)b);
    return (int8_t)(v < 0x80 ? v : v - 0x100);
}

// [DR-1.0.1 #310] crew_file_ac_update's model (CP_310 §4; test_setup.c's): over count records of f
// at offset, n a record's nonzero item ids; with n and a race other than 6, the record as written
// holds the armour class of its readied (40h) entries among items[i]'s first n, then the DEX entry
// (above 18 the DEX-18 entry: GD-1.0.1 PD-63). [DR-1.0.1 #313] The entries read from the sandbox's
// ITEMS.ITM over one buffer, zeroed per record, with char_combat_ac_update's rule (CP_313 §4): the
// first armour (9) adds ac_base + ac_magic and ends pass 1; the first readied weapon (0Ah), unless
// two-handed (traits 40h), lets the first readied shield (0Fh) add; then every readied type but 9,
// 0Ah, 0Eh and 0Fh adds; each add 8-bit. The speed effect's conditions are not modelled (only the
// armour class is checked). The records modelled returned; *ac_ok cleared at the first record that
// holds another ac_bonus.
static long ac_model(FILEOBJ *f, int16_t count, COMBAT_ITEM **items, int32_t offset, bool *ac_ok)
{
    Raw itm = sand("ART/ITEMS.ITM");
    if (itm.bytes == NULL) {
        *ac_ok = false;
        return -1;
    }
    long modelled = 0;
    for (int16_t i = 0; i < count; i++) {
        uint8_t rec[CHARACTER_SIZE];
        memset(rec, 0, sizeof rec);
        if (f == NULL || file_seek(f, (int32_t)i * CHARACTER_SIZE + offset, 0) != 0 ||
            file_read(f, rec, CHARACTER_SIZE) != CHARACTER_SIZE) {
            *ac_ok = false;
            raw_free(&itm);
            return -1;
        }
        CHARACTER c;
        world_character_read(rec, &c);
        int n = 0;
        for (int j = 0; j < 16; j++) {
            n += c.item_ids[j] != 0 ? 1 : 0;
        }
        if (n == 0 || c.race == 6) {
            continue;
        }
        modelled++;
        uint8_t buf[ITEM_SIZE];
        memset(buf, 0, sizeof buf);
        ITEM it;
        int8_t ac = 0;
        const COMBAT_ITEM *e = items[i];
        for (int j = 0; j < n; j++) {
            if ((e[j].flags & 0x40) == 0) {
                continue;
            }
            item_model_read(&itm, e[j].id, buf, &it);
            if (it.type == 9) {
                ac = ac_add_model(ac, it.ac_base, it.ac_magic);
                break;
            }
        }
        for (int j = 0; j < n; j++) {
            if ((e[j].flags & 0x40) == 0) {
                continue;
            }
            item_model_read(&itm, e[j].id, buf, &it);
            if (it.type != 0x0A) {
                continue;
            }
            if ((it.traits & 0x40) == 0) {
                for (int k = 0; k < n; k++) {
                    if ((e[k].flags & 0x40) == 0) {
                        continue;
                    }
                    item_model_read(&itm, e[k].id, buf, &it);
                    if (it.type == 0x0F) {
                        ac = ac_add_model(ac, it.ac_base, it.ac_magic);
                        break;
                    }
                }
            }
            break;
        }
        for (int j = 0; j < n; j++) {
            if ((e[j].flags & 0x40) == 0) {
                continue;
            }
            item_model_read(&itm, e[j].id, buf, &it);
            if (it.type != 9 && it.type != 0x0A && it.type != 0x0F && it.type != 0x0E) {
                ac = ac_add_model(ac, it.ac_base, it.ac_magic);
            }
        }
        int dex = c.abilities[5] > 18 ? 18 : c.abilities[5];
        ac = ac_add_model(ac, dex_entry[dex], 0);
        if (c.ac_bonus != ac) {
            fprintf(stderr, "record %d at %ld: ac_bonus %d, the model's %d\n", i, (long)offset,
                    c.ac_bonus, ac);
            *ac_ok = false;
        }
    }
    raw_free(&itm);
    return modelled;
}

// [DR-1.0.1 #310] combat_init's armour classes by ac_model at the first turn, the files still
// open. [DR-1.0.1 #313] The records modelled, not the reads.
static long em_modelled;
static bool em_ac_ok;

static void em_at_loop(void)
{
    em_ac_ok = true;
    em_modelled = ac_model(g_otc.board_file, g_otc.crew_count, g_otc.crew_items, 0, &em_ac_ok) +
                  ac_model(g_otc.opcrew_file, g_otc.enemy_count, g_otc.enemy_items, 2, &em_ac_ok);
    g_otc.over = 1;
    em_ai = g_otc.active != NULL ? g_otc.active->ai : 0xFF;
    g_otc.talk_result = em_talk;
    g_otc.loot = em_loot;
    if (em_probe) {
        em_kill_ok = opcrew_kill(5);
        shutdown_register(em_probe_handler, "probe");
    }
}

static void em_go(void) { otc_main(1, 1, 0); }

// fn in a landing (test_parley.c's run_landed, less the code): true when it ended there.
static bool run_landed(void (*fn)(void))
{
    jmp_buf landing;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        proc_begin_dispatch(NULL);
        return true;
    }
    fn();
    proc_begin_dispatch(NULL);
    return false;
}

// otc_main in leaf's sandbox with talk_result talk and loot loot: the start mode it lands with, -1
// when it did not land or the request is not SF3's alone.
static int em_run(const char *leaf, uint8_t talk, uint8_t loot, bool probe)
{
    if (!sandbox_setup(leaf, true, 0)) {
        return -1;
    }
    em_talk = talk;
    em_loot = loot;
    em_probe = probe;
    em_probe_seen = false;
    em_kill_ok = false;
    em_ai = 0xFF;
    hook_at_loop = em_at_loop;
    if (!run_landed(em_go)) {
        return -1;
    }
    const ModuleRequest *next = proc_next();
    if (next->module != MODULE_SF3 || next->otc_our_type != 0 || next->otc_enemy_type != 0 ||
        next->otc_refusal != 0 || next->exit_code != 0) {
        return -1;
    }
    return next->sf3_start_mode;
}

// EM-1: mode 2; the clean-up before otc_main's pass (OPCREW.CRW already purged to 29, no
// TTEMP.CRW), the cursor freed after it (one block fewer at the landing); the log. [DR-1.0.1 #309]
// The fight's "curr char" block, combat_loop's first turn's, is freed by combat_cleanup before the
// probe, so the difference stays 1 (CP_309 §4).
UTEST(cleanup, EM_1_no_result)
{
    SANDBOX_CASE();
    EXPECT_EQ(N(2), N(em_run("em1", 0, 0, true)));
    EXPECT_TRUE(em_kill_ok);
    EXPECT_TRUE(em_probe_seen);
    EXPECT_EQ(N(29), N(em_probe_count));
    EXPECT_FALSE(em_probe_ttemp);
    EXPECT_EQ(N(1), N((long long)em_probe_mem - (long long)mem_test_live()));
    ASSERT_TRUE(em_ai != 0xFF);
    EXPECT_TRUE(em_modelled > 0); // [DR-1.0.1 #310]
    EXPECT_TRUE(em_ac_ok);
}

// EM-2: LOOT: mode 4.
UTEST(cleanup, EM_2_loot)
{
    SANDBOX_CASE();
    EXPECT_EQ(N(4), N(em_run("em2", 0, 1, false)));
}

// EM-3: the parley's results 5-9, and 80h zero-extended to 128.
UTEST(cleanup, EM_3_talk_results)
{
    SANDBOX_CASE();
    static const uint8_t results[6] = {5, 6, 7, 8, 9, 0x80};
    for (size_t i = 0; i < COUNT(results); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "em3_%u", (unsigned)results[i]);
        EXPECT_EQ(N(results[i]), N(em_run(leaf, results[i], 0, false)));
    }
}

// EM-4: talk_result 6 and LOOT: the result's 6.
UTEST(cleanup, EM_4_talk_and_loot)
{
    SANDBOX_CASE();
    EXPECT_EQ(N(6), N(em_run("em4", 6, 1, false)));
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_cleanup: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
