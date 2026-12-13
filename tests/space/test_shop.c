// [DR-1.0.1 #272] space.shop (TA-1.0.1.9 §4.1, §4.5, §4.11, §6 C2, §8, AD-4, AD-7, AD-10, AD-12;
// GD-1.0.1 RL-1, RL-4, RL-8, PD-46, §13; coding plan CP_272 §4): game/space's stock files and
// restock, inv_header_read, inv_item_read, inv_item_write, inv_stock_update with GD:PD-46's lines,
// the rule functions inv_restock and inv_stock_add, and list_name_strip_count (SJ_decomp
// src/sf3/OVL28.c, OVL29.c and SF3's disassembly; docs/formats/LOCATIONS.md "INV"; CP_272 F-1 to
// F-11's readings written in as literals).
//
// Every case builds SCRATCH/<case>/ (shared.records' fixture): a fake installation game/ART with a
// synthetic CARGO.CRG of records 0-5 (record r's id r; records 1-5 priced 10,000, 10,001, 10000h,
// -1 and 5), a save folder and a current game, handed to content_set_installation and
// files_set_places; then world_reset, shared_reset and space_reset. A stock file is built from the
// codecs, saved as the current game's STR<n>.INV, opened file_open("str<n>.inv", "r") and closed
// after the call; its bytes are compared with the expected file loaded by host_load_file. A row
// that needs given draws takes the first 16-bit seed (scanned from 1 on a copy of a BorlandRand)
// whose scaled draws are its values, asserted found; every row asserts the stream advanced by
// exactly its draws, g_rand unchanged and no block left. RS-8 needs SJPORT_GAME_DIR and skips
// without it.
//
// Built a second time with SPACE_SHOP_EXITS as test_space_shop_exits, whose shop_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #273] BUY (TA-1.0.1.9 §4.1, §4.5, §6 C3, C4, C8, §8, AD-7, AD-10, AD-12, AD-15;
// GD-1.0.1 RL-1, RL-8, PD-46, PD-85, AC-31, AC-32, §13; coding plan CP_273 §4): store_action,
// shop_buy and shop_buy_items (SJ_decomp src/sf3/OVL28.c and SF3's disassembly; CP_273 F-1 to F-15
// written in as literals). The buy cases build SCRATCH/<case>/ with a synthetic CARGO.CRG and
// ITEMS.ITM of 60 records and DEFAULT.PIM, and run lib_init(3)'s engine in virtual time with the
// identity font on a 320 x 200 target with SF3's draw buffer; the panel cases copy the sandbox's
// BUYSTUFF.BTN, OPSF.MSH and the files sysmenu_load opens into the fake installation and skip
// without SJPORT_GAME_DIR (the BI cases need no sandbox). Input is timed (keys, mouse, snapshots);
// a snapshot's regions are compared with a reference drawn on a second buffer by CP_273 F-5's
// calls from literal rows, title and COST. The log holds stub names and "box: <text>". Every call
// ends with no erase record, the blocks freed, the keyboard back and the stream as the row says.
// The exits build adds X-6 to X-13 on a scratch installation (a synthetic OPSF.MSH and an empty
// BUYSTUFF.BTN where the panel is reached).
//
// [DR-1.0.1 #274] The cargo purchase (TA-1.0.1.9 §4.1, §4.5, §4.11, §6 C4, C8, §8, AD-4, AD-6,
// AD-10, AD-12; GD-1.0.1 RL-1, RL-8, PD-49, PD-50, PD-82, AC-32, §13; coding plan CP_274 §4):
// shop_buy_cargo with GD:PD-50's helm and GD:PD-82's refusal, ship_weapon_install,
// ship_slot_template_read (GD:PD-49) and ship_hull_replace (SJ_decomp src/sf3/OVL28.c and SF3's
// disassembly; CP_274 F-1 to F-7 written in as literals). The cargo fixture adds to BUY's the
// catalog's helms, ship weapons and hulls, a synthetic SHIPW.SWD, SHIPS.SHI, OFFSET.DAT and
// YOFFSET.DAT, the World's ship and the party's crew; holds of up to 32,767 lines are written from
// one image built once. The direct rows need no sandbox; BY-15, BY-16, RB-1, RB-2 and EM-5 run
// BUY's panel past shop_buy_cargo's stub. The exits build adds X-14 to X-17.
//
// [DR-1.0.1 #275] SELL (TA-1.0.1.9 §4.1, §4.5, §4.11, §8, AD-4, AD-7, AD-10, AD-12, AD-13;
// GD-1.0.1 RL-1, RL-4, PD-24, PD-47, PD-76, PD-83, AC-30, AC-32, §13; coding plan CP_275 §4):
// shop_sell, sell_list_add_items and shop_sell_apply (SJ_decomp src/sf3/OVL29.c and SF3's
// disassembly; CP_275 F-1 to F-15). The SELL cases take BUY's fixture with a SELL catalog of 90
// records; the direct rows (LA, AP) need no sandbox, the panel rows (SR-4, SE) take BUY's panel
// files; expected prices are literals or a 64-bit model of F-2-F-7. SE-1b needs msvc-debug's CRT
// debug heap and skips elsewhere. The exits build adds X-18 to X-29.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): buy_hook goes; its log stays with its other writers. The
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

// [DR-1.0.1 #275] SE-1b: the UCRT's debug heap in msvc-debug (/MDd defines _DEBUG), as
// files.layer's reset_frees.
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#define SHOP_CRTDBG 1
#else
#define SHOP_CRTDBG 0
#endif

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

// g_rand's seed in every case: no row may draw from it.
enum { G_SEED = 0x2468ACE1 };
// The largest stock file a row builds (the sandbox's STR6.INV is 180 bytes).
enum { STOCK_MAX = 1024 };

// ------------------------------------------------------------------------------ the fixture

typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char art[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
} Fixture;

static Fixture fx;
#ifndef SPACE_SHOP_EXITS
static size_t live_at_setup;
#endif
// The World the rule functions get.
static World tw;

static void join(char out[PATH_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_LEN, "%s/%s", dir, rel);
}

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    return host_save_file(path, data, n);
}

// The synthetic CARGO.CRG: records 0-5, record r with id r and item r, records 1-5 priced 10,000,
// 10,001, 10000h, -1 and 5 (record 0 at 0).
static const int32_t cargo_prices[6] = {0, 10000, 10001, 0x10000, -1, 5};

static bool cargo_put(void)
{
    uint8_t file[6 * CARGO_SIZE];
    for (int r = 0; r < 6; r++) {
        CARGO c;
        memset(&c, 0, sizeof c);
        c.id = (int16_t)r;
        c.item = (int16_t)r;
        c.price = cargo_prices[r];
        snprintf(c.name, sizeof c.name, "CARGO%d", r);
        world_cargo_write(&c, file + (size_t)r * CARGO_SIZE);
    }
    return put(fx.art, "CARGO.CRG", file, sizeof file);
}

// The case's folders rebuilt from nothing, the installation game (or installation when not NULL,
// with no synthetic CARGO.CRG), the modules at their image, tw zero, g_rand at G_SEED.
static bool setup_with(const char *name, const char *installation)
{
    if (!host_init(true)) {
        return false;
    }
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, name);
    join(fx.game, fx.root, "game");
    join(fx.art, fx.game, "ART");
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.art) || !host_make_dirs(fx.save) ||
        !host_make_dirs(fx.current)) {
        return false;
    }
    if (installation == NULL && !cargo_put()) {
        return false;
    }
    if (!content_set_installation(installation != NULL ? installation : fx.game)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    files_reset();
    world_reset();
    shared_reset();
    space_reset();
    memset(&tw, 0, sizeof tw);
    g_rand.seed = G_SEED;
#ifndef SPACE_SHOP_EXITS
    live_at_setup = mem_test_live();
#endif
    return true;
}

static bool setup(const char *name) { return setup_with(name, NULL); }

#ifndef SPACE_SHOP_EXITS
// No block left since the setup and g_rand untouched.
static bool clean(void)
{
    bool ok = mem_test_live() == live_at_setup && g_rand.seed == (uint32_t)G_SEED;
    if (!ok) {
        fprintf(stderr, "blocks %zu (at the setup %zu), g_rand %08X\n", mem_test_live(),
                live_at_setup, (unsigned)g_rand.seed);
    }
    return ok;
}
#endif

// ------------------------------------------------------------------------------ the stock files

// The file as built (before) and as the row expects it (want; not in the exits build).
static uint8_t before_b[STOCK_MAX];
static size_t before_n;
#ifndef SPACE_SHOP_EXITS
static uint8_t want_b[STOCK_MAX];
static size_t want_n;
#endif

static INV_ITEM line_of(int16_t id, int16_t count, uint8_t chance, uint8_t minimum)
{
    INV_ITEM it = {id, count, chance, minimum};
    return it;
}

// A stock file <upper> in the current game: hdr (NULL: {0, 0, 0, 0, 08h, 1}), n lines, extra bytes
// A1h, A2h, ...; want becomes a copy.
static bool stock_put(const char *upper, const uint8_t *hdr, const INV_ITEM *lines, int n,
                      size_t extra)
{
    static const uint8_t hdr_default[INV_HEADER_SIZE] = {0, 0, 0, 0, 0x08, 0x01};
    before_n = INV_HEADER_SIZE + (size_t)n * INV_ITEM_SIZE + extra;
    if (before_n > STOCK_MAX) {
        return false;
    }
    memcpy(before_b, hdr != NULL ? hdr : hdr_default, INV_HEADER_SIZE);
    for (int i = 0; i < n; i++) {
        world_inv_item_write(&lines[i], before_b + INV_HEADER_SIZE + (size_t)i * INV_ITEM_SIZE);
    }
    for (size_t j = 0; j < extra; j++) {
        before_b[before_n - extra + j] = (uint8_t)(0xA1 + j);
    }
#ifndef SPACE_SHOP_EXITS
    memcpy(want_b, before_b, before_n);
    want_n = before_n;
#endif
    return put(fx.current, upper, before_b, before_n);
}

#ifndef SPACE_SHOP_EXITS
// A raw file <upper> of n bytes in the current game; want a copy.
static bool raw_put(const char *upper, const uint8_t *bytes, size_t n)
{
    before_n = n;
    if (n > 0) {
        memcpy(before_b, bytes, n);
        memcpy(want_b, bytes, n);
    }
    want_n = n;
    return put(fx.current, upper, bytes, n);
}

// it expected at byte offset off of want, which grows to cover it.
static void want_at(size_t off, const INV_ITEM *it)
{
    world_inv_item_write(it, want_b + off);
    if (off + INV_ITEM_SIZE > want_n) {
        want_n = off + INV_ITEM_SIZE;
    }
}

static void want_line(int index, INV_ITEM it)
{
    want_at(INV_HEADER_SIZE + (size_t)index * INV_ITEM_SIZE, &it);
}

// Whether the current game's <upper> holds want's bytes, the first difference on stderr.
static bool file_is_want(const char *upper)
{
    char path[PATH_LEN];
    join(path, fx.current, upper);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    bool ok = got != NULL && n == want_n;
    if (got == NULL || n != want_n) {
        fprintf(stderr, "%s: %zu bytes, expected %zu\n", upper, n, want_n);
    }
    for (size_t i = 0; ok && i < n; i++) {
        if (got[i] != want_b[i]) {
            fprintf(stderr, "%s: byte %zu is %02X, expected %02X\n", upper, i, got[i], want_b[i]);
            ok = false;
        }
    }
    host_free(got);
    return ok;
}

// ------------------------------------------------------------------------------ the draws

// A draw scaled to 0..span - 1 as the original's (r x span / 8000h).
static int scaled(BorlandRand *r, int span)
{
    return (int)((int32_t)brand_rand(r) * span / 0x8000);
}

typedef struct Want {
    int span;
    int value; // -1: any
} Want;

// The first seed from 1 whose scaled draws are want's values; 0 when none is.
static uint16_t seed_for(const Want *want, size_t n)
{
    for (uint32_t s = 1; s <= 0xFFFFu; s++) {
        BorlandRand r;
        brand_srand(&r, (uint16_t)s);
        bool ok = true;
        for (size_t i = 0; ok && i < n; i++) {
            int v = scaled(&r, want[i].span);
            ok = want[i].value < 0 || v == want[i].value;
        }
        if (ok) {
            return (uint16_t)s;
        }
    }
    return 0;
}

// The k-th draw (from 0) of seed, scaled.
static int draw_at(uint16_t seed, int k, int span)
{
    BorlandRand r;
    brand_srand(&r, seed);
    for (int i = 0; i < k; i++) {
        (void)brand_rand(&r);
    }
    return scaled(&r, span);
}

// seed's stream after k draws.
static uint32_t advanced(uint16_t seed, int k)
{
    BorlandRand r;
    brand_srand(&r, seed);
    for (int i = 0; i < k; i++) {
        (void)brand_rand(&r);
    }
    return r.seed;
}

// ------------------------------------------------------------------------------ the calls

// inv_restock on the current game's <lower> with w and a stream from seed; the stream after.
static uint32_t run_restock(const char *lower, World *w, uint16_t seed, bool *opened)
{
    BorlandRand rng;
    brand_srand(&rng, seed);
    FILEOBJ *f = file_open(lower, "r");
    *opened = f != NULL;
    if (f != NULL) {
        inv_restock(w, f, &rng);
        file_close(f);
    }
    return rng.seed;
}

// inv_stock_add(id, count) on STR1.INV with a stream from seed; the stream after.
static uint32_t run_add(int16_t id, int16_t count, uint16_t seed, bool *opened)
{
    BorlandRand rng;
    brand_srand(&rng, seed);
    FILEOBJ *f = file_open("str1.inv", "r");
    *opened = f != NULL;
    if (f != NULL) {
        inv_stock_add(id, count, f, &rng);
        file_close(f);
    }
    return rng.seed;
}

// inv_stock_update on STR1.INV; its result, -1 without the file.
static int run_update(int16_t count, uint8_t *bought, int16_t add, const int16_t *lines)
{
    FILEOBJ *f = file_open("str1.inv", "r");
    if (f == NULL) {
        return -1;
    }
    int r = inv_stock_update(count, bought, f, add, lines);
    file_close(f);
    return r;
}

// ------------------------------------------------------------------------------ HR: the header

// HR-1: the header 00 00 00 00 91 01 and two lines: read whole, 0.
UTEST(shop, HR_1_header)
{
    ASSERT_TRUE(setup("hr1"));
    static const uint8_t hdr[INV_HEADER_SIZE] = {0, 0, 0, 0, 0x91, 0x01};
    INV_ITEM lines[2] = {line_of(1, 2, 3, 4), line_of(5, 6, 7, 8)};
    ASSERT_TRUE(stock_put("STR1.INV", hdr, lines, 2, 0));
    INV_HEADER h;
    memset(&h, 0x5A, sizeof h);
    FILEOBJ *f = file_open("str1.inv", "r");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(0, inv_header_read(&h, f));
    file_close(f);
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(0, N(h.unused_00[i]));
    }
    EXPECT_EQ(0x91, N(h.sells));
    EXPECT_EQ(1, N(h.items));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(clean());
}

// HR-2: a 4-byte file over a 5Ah record keeps sells and items; an empty file keeps all; 0.
UTEST(shop, HR_2_short_header_keeps)
{
    ASSERT_TRUE(setup("hr2"));
    static const uint8_t four[4] = {1, 2, 3, 4};
    ASSERT_TRUE(raw_put("STR1.INV", four, sizeof four));
    INV_HEADER h;
    memset(&h, 0x5A, sizeof h);
    FILEOBJ *f = file_open("str1.inv", "r");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(0, inv_header_read(&h, f));
    file_close(f);
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(i + 1, N(h.unused_00[i]));
    }
    EXPECT_EQ(0x5A, N(h.sells));
    EXPECT_EQ(0x5A, N(h.items));
    EXPECT_TRUE(file_is_want("STR1.INV"));

    ASSERT_TRUE(raw_put("STR2.INV", NULL, 0));
    memset(&h, 0x5A, sizeof h);
    f = file_open("str2.inv", "r");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(0, inv_header_read(&h, f));
    file_close(f);
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(0x5A, N(h.unused_00[i]));
    }
    EXPECT_EQ(0x5A, N(h.sells));
    EXPECT_EQ(0x5A, N(h.items));
    EXPECT_TRUE(file_is_want("STR2.INV"));
    EXPECT_TRUE(clean());
}

// ------------------------------------------------------------------------------ IR, IW: lines

// IR-1: three lines, the last {-7, -300, FFh, FEh}: index 0 and 2 read signed; 0.
UTEST(shop, IR_1_lines)
{
    ASSERT_TRUE(setup("ir1"));
    INV_ITEM lines[3] = {line_of(10, 20, 30, 40), line_of(11, 21, 31, 41),
                         line_of(-7, -300, 0xFF, 0xFE)};
    ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 3, 0));
    FILEOBJ *f = file_open("str1.inv", "r");
    ASSERT_TRUE(f != NULL);
    INV_ITEM it;
    memset(&it, 0x5A, sizeof it);
    EXPECT_EQ(0, inv_item_read(&it, 0, f));
    EXPECT_EQ(10, N(it.id));
    EXPECT_EQ(20, N(it.count));
    EXPECT_EQ(30, N(it.chance));
    EXPECT_EQ(40, N(it.minimum));
    memset(&it, 0x5A, sizeof it);
    EXPECT_EQ(0, inv_item_read(&it, 2, f));
    EXPECT_EQ(-7, N(it.id));
    EXPECT_EQ(-300, N(it.count));
    EXPECT_EQ(0xFF, N(it.chance));
    EXPECT_EQ(0xFE, N(it.minimum));
    file_close(f);
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(clean());
}

// IR-2: index 3 of three lines, and index 3 where the fourth line has 3 bytes: 1, all zero.
UTEST(shop, IR_2_past_the_end)
{
    ASSERT_TRUE(setup("ir2"));
    INV_ITEM lines[3] = {line_of(10, 20, 30, 40), line_of(11, 21, 31, 41), line_of(12, 22, 32, 42)};
    for (int extra = 0; extra <= 3; extra += 3) {
        ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 3, (size_t)extra));
        FILEOBJ *f = file_open("str1.inv", "r");
        ASSERT_TRUE(f != NULL);
        INV_ITEM it;
        memset(&it, 0x5A, sizeof it);
        EXPECT_EQ(1, inv_item_read(&it, 3, f));
        file_close(f);
        EXPECT_EQ(0, N(it.id));
        EXPECT_EQ(0, N(it.count));
        EXPECT_EQ(0, N(it.chance));
        EXPECT_EQ(0, N(it.minimum));
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
    EXPECT_TRUE(clean());
}

// IW-1: a line written at index 1 of three (bytes 12-17), and at index 3 (the file grows to 30).
UTEST(shop, IW_1_write)
{
    ASSERT_TRUE(setup("iw1"));
    INV_ITEM lines[3] = {line_of(10, 20, 30, 40), line_of(11, 21, 31, 41), line_of(12, 22, 32, 42)};
    INV_ITEM it = line_of(-77, 1234, 0x99, 0x88);
    for (int16_t index = 1; index <= 3; index += 2) {
        ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 3, 0));
        FILEOBJ *f = file_open("str1.inv", "r");
        ASSERT_TRUE(f != NULL);
        EXPECT_EQ(0, inv_item_write(&it, index, f));
        file_close(f);
        want_line(index, it);
        EXPECT_EQ((size_t)(index == 1 ? 24 : 30), want_n);
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
    EXPECT_TRUE(clean());
}

// ------------------------------------------------------------------------------ SU: the purchase

// Five lines of distinct ids, counts, chances and minima.
static void five_lines(INV_ITEM lines[5])
{
    for (int i = 0; i < 5; i++) {
        lines[i] =
            line_of((int16_t)(100 + i), (int16_t)(10 + i), (uint8_t)(30 + i), (uint8_t)(1 + i));
    }
}

// SU-1: count 2, lines {3, 1}, bought {2, 5}: each count meets its own line (GD:PD-46).
UTEST(shop, SU_1_own_lines)
{
    ASSERT_TRUE(setup("su1"));
    INV_ITEM lines[5];
    five_lines(lines);
    ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 5, 0));
    uint8_t bought[2] = {2, 5};
    const int16_t at[2] = {3, 1};
    EXPECT_EQ(0, run_update(2, bought, 0, at));
    want_line(3, line_of(103, 11, 33, 4));
    want_line(1, line_of(101, 6, 31, 2));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(clean());
}

// SU-2: p704_stock's shape: line 0 at count 0, line 1 at 4, the one listed line bought once:
// line 1 becomes 3 and line 0 stays 0 (the original would have lowered line 0 and left 4).
UTEST(shop, SU_2_after_a_zero_line)
{
    ASSERT_TRUE(setup("su2"));
    INV_ITEM lines[2] = {line_of(20, 0, 50, 0), line_of(21, 4, 60, 0)};
    ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 2, 0));
    uint8_t bought[1] = {1};
    const int16_t at[1] = {1};
    EXPECT_EQ(0, run_update(1, bought, 0, at));
    want_line(1, line_of(21, 3, 60, 0));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(clean());
}

// SU-3: the floor: bought 4 / 5 / 6 on 5 give 1 / 0 / 0; 200 on 300 gives 100; 0 on -1 and on 0
// give 0.
UTEST(shop, SU_3_floor)
{
    ASSERT_TRUE(setup("su3"));
    static const struct {
        int16_t count;
        uint8_t bought;
        int16_t want;
    } rows[] = {{5, 4, 1}, {5, 5, 0}, {5, 6, 0}, {300, 200, 100}, {-1, 0, 0}, {0, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        INV_ITEM line = line_of(7, rows[i].count, 40, 2);
        ASSERT_TRUE(stock_put("STR1.INV", NULL, &line, 1, 0));
        uint8_t bought[1] = {rows[i].bought};
        const int16_t at[1] = {0};
        EXPECT_EQ(0, run_update(1, bought, 0, at));
        want_line(0, line_of(7, rows[i].want, 40, 2));
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
    EXPECT_TRUE(clean());
}

// SU-4: SU-1's arrays with count 1 change line 3 only; with 0 and -1 nothing.
UTEST(shop, SU_4_count)
{
    ASSERT_TRUE(setup("su4"));
    INV_ITEM lines[5];
    five_lines(lines);
    uint8_t bought[2] = {2, 5};
    const int16_t at[2] = {3, 1};
    ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 5, 0));
    EXPECT_EQ(0, run_update(1, bought, 0, at));
    want_line(3, line_of(103, 11, 33, 4));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    for (int16_t count = 0; count >= -1; count--) {
        ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 5, 0));
        EXPECT_EQ(0, run_update(count, bought, 0, at));
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
    EXPECT_TRUE(clean());
}

// SU-5: add's low byte decides: 1 adds (7 + 200, 32767 + 1 wrapping); 100h subtracts; 101h adds;
// FF00h (-256) subtracts.
UTEST(shop, SU_5_adding)
{
    ASSERT_TRUE(setup("su5"));
    static const struct {
        int16_t add, count;
        uint8_t bought;
        int16_t want;
    } rows[] = {{1, 7, 200, 207},
                {1, 32767, 1, -32768},
                {0x100, 7, 2, 5},
                {0x101, 7, 2, 9},
                {-256, 7, 2, 5}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        INV_ITEM line = line_of(8, rows[i].count, 41, 3);
        ASSERT_TRUE(stock_put("STR1.INV", NULL, &line, 1, 0));
        uint8_t bought[1] = {rows[i].bought};
        const int16_t at[1] = {0};
        EXPECT_EQ(0, run_update(1, bought, rows[i].add, at));
        want_line(0, line_of(8, rows[i].want, 41, 3));
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
    EXPECT_TRUE(clean());
}

// SU-6: the first line and the last, each written at its place.
UTEST(shop, SU_6_first_and_last)
{
    ASSERT_TRUE(setup("su6"));
    INV_ITEM lines[5];
    five_lines(lines);
    for (int16_t index = 0; index <= 4; index += 4) {
        ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 5, 0));
        uint8_t bought[1] = {3};
        const int16_t at[1] = {index};
        EXPECT_EQ(0, run_update(1, bought, 0, at));
        INV_ITEM w = lines[index];
        w.count = (int16_t)(w.count - 3);
        want_line(index, w);
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
    EXPECT_TRUE(clean());
}

// ------------------------------------------------------------------------------ RS: the restock

// One line's restock in STR1.INV on seed: want's line 0 changed to out when changed; the file, the
// flag cleared and the stream after draws checked.
static bool restock_one(INV_ITEM in, uint16_t seed, bool changed, INV_ITEM out, int draws)
{
    if (seed == 0 || !stock_put("STR1.INV", NULL, &in, 1, 0)) {
        fprintf(stderr, "no seed or no file\n");
        return false;
    }
    if (changed) {
        want_line(0, out);
    }
    tw.dgroup.week_updated = 1;
    bool opened = false;
    uint32_t after = run_restock("str1.inv", &tw, seed, &opened);
    bool ok = opened && file_is_want("STR1.INV") && tw.dgroup.week_updated == 0;
    if (after != advanced(seed, draws)) {
        fprintf(stderr, "seed %04X: the stream is not %d draws on\n", seed, draws);
        ok = false;
    }
    return ok;
}

// RS-1: week_updated 0: nothing, no draw; 2 (any nonzero byte): the restock runs, cleared.
UTEST(shop, RS_1_week_flag)
{
    ASSERT_TRUE(setup("rs1"));
    INV_ITEM line = line_of(1, 5, 0, 0);
    ASSERT_TRUE(stock_put("STR1.INV", NULL, &line, 1, 0));
    tw.dgroup.week_updated = 0;
    bool opened = false;
    EXPECT_EQ(advanced(0x1234, 0), run_restock("str1.inv", &tw, 0x1234, &opened));
    EXPECT_TRUE(opened);
    EXPECT_EQ(0, N(tw.dgroup.week_updated));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    tw.dgroup.week_updated = 2;
    EXPECT_EQ(advanced(0x1234, 1), run_restock("str1.inv", &tw, 0x1234, &opened));
    EXPECT_TRUE(opened);
    EXPECT_EQ(0, N(tw.dgroup.week_updated));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(clean());
}

// RS-2: the chance: c 50 with r100 50 kept (one draw, no write), 49 changed; chance 0 never;
// chance 100 with 99 changed, 99 with 99 kept; chance 250 changed. The line is dear at count 0
// (id 2), so a change is 1 without a further draw.
UTEST(shop, RS_2_chance)
{
    ASSERT_TRUE(setup("rs2"));
    static const struct {
        uint8_t chance;
        int pct; // -1 any
        bool changed;
    } rows[] = {{50, 50, false}, {50, 49, true},  {0, -1, false},
                {100, 99, true}, {99, 99, false}, {250, -1, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        Want want[1] = {{100, rows[i].pct}};
        uint16_t seed = rows[i].pct < 0 ? 0x4321 : seed_for(want, 1);
        EXPECT_TRUE(restock_one(line_of(2, 0, rows[i].chance, 0), seed, rows[i].changed,
                                line_of(2, 1, rows[i].chance, 0), 1));
    }
    EXPECT_TRUE(clean());
}

// RS-3: dear: id 2 at count 0 becomes 1 (one draw); id 2 at 5 with r100 49 / 50 becomes 4 / 6
// (two draws); id 3 (10000h) at 5 with 50 becomes 6.
UTEST(shop, RS_3_dear)
{
    ASSERT_TRUE(setup("rs3"));
    EXPECT_TRUE(restock_one(line_of(2, 0, 100, 0), 0x1111, true, line_of(2, 1, 100, 0), 1));
    static const struct {
        int16_t id;
        int dir;
        int16_t want;
    } rows[] = {{2, 49, 4}, {2, 50, 6}, {3, 50, 6}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        Want want[2] = {{100, -1}, {100, rows[i].dir}};
        EXPECT_TRUE(restock_one(line_of(rows[i].id, 5, 100, 0), seed_for(want, 2), true,
                                line_of(rows[i].id, rows[i].want, 100, 0), 2));
    }
    EXPECT_TRUE(clean());
}

// RS-4: cheap (id 1 at 10,000; id 4 at -1): delta = (the low word of count x k) / 100, 0 taken
// as 1, r100 below 50 down: three draws each.
UTEST(shop, RS_4_cheap)
{
    ASSERT_TRUE(setup("rs4"));
    static const struct {
        int16_t id, count;
        int r30, dir;
        int16_t want;
    } rows[] = {
        {1, 20, 0, 49, 18},      {1, 20, 0, 50, 22},     {1, 20, 29, 49, 13}, {1, 20, 29, 50, 27},
        {1, 2, 0, 49, 1},        {1, 2, 0, 50, 3},       {1, 5, 10, 49, 4},   {1, 5, 10, 50, 6},
        {1, 1000, 29, 49, 1265}, {1, 1000, 29, 50, 735}, {4, 20, 0, 49, 18},  {4, 20, 0, 50, 22},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        Want want[3] = {{100, -1}, {30, rows[i].r30}, {100, rows[i].dir}};
        EXPECT_TRUE(restock_one(line_of(rows[i].id, rows[i].count, 100, 0), seed_for(want, 3), true,
                                line_of(rows[i].id, rows[i].want, 100, 0), 3));
    }
    EXPECT_TRUE(clean());
}

// RS-5: the minimum: chance 0 and minimum 5 at count 4 gives 5 + r10, at 5 nothing; minimum 255
// at 254 gives 255 + r10, at 255 nothing; cheap count 0 with r100 49 goes to -1, then minimum 0
// gives 0 + r10 (four draws).
UTEST(shop, RS_5_minimum)
{
    ASSERT_TRUE(setup("rs5"));
    const uint16_t seed = 0x5555;
    int r10 = draw_at(seed, 1, 10);
    EXPECT_TRUE(
        restock_one(line_of(5, 4, 0, 5), seed, true, line_of(5, (int16_t)(5 + r10), 0, 5), 2));
    EXPECT_TRUE(restock_one(line_of(5, 5, 0, 5), seed, false, line_of(0, 0, 0, 0), 1));
    EXPECT_TRUE(restock_one(line_of(5, 254, 0, 255), seed, true,
                            line_of(5, (int16_t)(255 + r10), 0, 255), 2));
    EXPECT_TRUE(restock_one(line_of(5, 255, 0, 255), seed, false, line_of(0, 0, 0, 0), 1));
    Want want[3] = {{100, -1}, {30, -1}, {100, 49}};
    uint16_t s4 = seed_for(want, 3);
    EXPECT_TRUE(restock_one(line_of(1, 0, 100, 0), s4, true,
                            line_of(1, (int16_t)draw_at(s4, 3, 10), 100, 0), 4));
    EXPECT_TRUE(clean());
}

// RS-6: four lines and 3 bytes: lines 0 and 2 (dear at 0, chances 255 and 100) become 1, line 1
// (chance 0, minimum 3 at 7) stays, line 3 (chance 0, minimum 9 at 2) becomes 9 + the fifth draw;
// the 3 bytes and the header stay; five draws.
UTEST(shop, RS_6_lines)
{
    ASSERT_TRUE(setup("rs6"));
    INV_ITEM lines[4] = {line_of(2, 0, 255, 0), line_of(5, 7, 0, 3), line_of(3, 0, 100, 0),
                         line_of(4, 2, 0, 9)};
    ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 4, 3));
    const uint16_t seed = 0x2222;
    want_line(0, line_of(2, 1, 255, 0));
    want_line(2, line_of(3, 1, 100, 0));
    want_line(3, line_of(4, (int16_t)(9 + draw_at(seed, 4, 10)), 0, 9));
    tw.dgroup.week_updated = 1;
    bool opened = false;
    EXPECT_EQ(advanced(seed, 5), run_restock("str1.inv", &tw, seed, &opened));
    EXPECT_TRUE(opened);
    EXPECT_EQ(0, N(tw.dgroup.week_updated));
    EXPECT_EQ((size_t)33, want_n);
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(clean());
}

// RS-7: the 16-bit wraps: dear 32767 with r100 50 becomes -32768, then minimum 0 gives 0 + r10;
// dear -32768 with 49 becomes 32767 and stays.
UTEST(shop, RS_7_wraps)
{
    ASSERT_TRUE(setup("rs7"));
    Want up[2] = {{100, -1}, {100, 50}};
    uint16_t s1 = seed_for(up, 2);
    EXPECT_TRUE(restock_one(line_of(2, 32767, 100, 0), s1, true,
                            line_of(2, (int16_t)draw_at(s1, 2, 10), 100, 0), 3));
    Want down[2] = {{100, -1}, {100, 49}};
    EXPECT_TRUE(restock_one(line_of(2, -32768, 100, 0), seed_for(down, 2), true,
                            line_of(2, 32767, 100, 0), 2));
    EXPECT_TRUE(clean());
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static int16_t wrap16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int32_t le32(const uint8_t *p)
{
    uint32_t u = (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
    return u < 0x80000000u ? (int32_t)u : -(int32_t)~u - 1;
}

// RS-8: the sandbox's STR6.INV (29 lines) on seed 1234h against LOCATIONS.md's rule written here
// (with CARGO.CRG's prices) on the same draws: every line as the rule gives it, at least one cheap
// and one dear line changed, the draws counted, the header kept.
UTEST(shop, RS_8_sandbox_str6)
{
    const char *dir = game_dir();
    if (dir == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");
    }
    ASSERT_TRUE(setup_with("rs8", dir));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/STR6.INV", dir);
    size_t inv_n = 0;
    uint8_t *inv = host_load_file(path, &inv_n);
    ASSERT_TRUE(inv != NULL);
    ASSERT_EQ((size_t)(6 + 29 * 6), inv_n);
    snprintf(path, sizeof path, "%s/ART/CARGO.CRG", dir);
    size_t crg_n = 0;
    uint8_t *crg = host_load_file(path, &crg_n);
    ASSERT_TRUE(crg != NULL);
    ASSERT_TRUE(crg_n >= (size_t)CARGO_SIZE);
    ASSERT_TRUE(raw_put("STR6.INV", inv, inv_n));

    // The rule on a copy of the stream.
    const uint16_t seed = 0x1234;
    BorlandRand r;
    brand_srand(&r, seed);
    int draws = 0, cheap = 0, dear = 0;
    for (int i = 0; i < 29; i++) {
        INV_ITEM it;
        world_inv_item_read(inv + 6 + 6 * i, &it);
        int16_t count = it.count;
        int pct = scaled(&r, 100);
        draws++;
        if (pct < it.chance) {
            size_t off = (size_t)it.id * CARGO_SIZE;
            ASSERT_TRUE(it.id >= 0 && off + CARGO_SIZE <= crg_n); // C-4
            int32_t price = le32(crg + off + 8);
            if (price > 10000) {
                if (count == 0) {
                    count = 1;
                } else {
                    count = wrap16(count + (scaled(&r, 100) < 50 ? -1 : 1));
                    draws++;
                }
            } else {
                int k = scaled(&r, 30) + 10;
                int16_t delta = (int16_t)(wrap16((int32_t)count * k) / 100);
                if (delta == 0) {
                    delta = 1;
                }
                count = wrap16(count + (scaled(&r, 100) < 50 ? -delta : delta));
                draws += 2;
            }
            if (count != it.count) {
                if (price > 10000) {
                    dear++;
                } else {
                    cheap++;
                }
            }
        }
        if (it.minimum > count) {
            count = (int16_t)(it.minimum + scaled(&r, 10));
            draws++;
        }
        it.count = count;
        want_line(i, it);
    }
    EXPECT_TRUE(cheap >= 1);
    EXPECT_TRUE(dear >= 1);
    EXPECT_EQ(0, memcmp(want_b, inv, 6)); // the header kept

    tw.dgroup.week_updated = 1;
    bool opened = false;
    EXPECT_EQ(advanced(seed, draws), run_restock("str6.inv", &tw, seed, &opened));
    EXPECT_TRUE(opened);
    EXPECT_EQ(0, N(tw.dgroup.week_updated));
    EXPECT_TRUE(file_is_want("STR6.INV"));
    fprintf(stderr, "RS-8: %d draws, %d cheap and %d dear lines changed\n", draws, cheap, dear);
    host_free(inv);
    host_free(crg);
    EXPECT_TRUE(clean());
}

// RS-9: one weekly update restocks the first shop visited, STR1.INV; STR2.INV after it stays as it
// was and draws nothing (one restock a port and week).
UTEST(shop, RS_9_one_restock_a_week)
{
    ASSERT_TRUE(setup("rs9"));
    INV_ITEM line = line_of(2, 0, 255, 0);
    ASSERT_TRUE(stock_put("STR2.INV", NULL, &line, 1, 0));
    uint8_t str2[STOCK_MAX];
    memcpy(str2, before_b, before_n);
    size_t str2_n = before_n;
    EXPECT_TRUE(restock_one(line, 0x3333, true, line_of(2, 1, 255, 0), 1));
    bool opened = false;
    EXPECT_EQ(advanced(0x3333, 0), run_restock("str2.inv", &tw, 0x3333, &opened));
    EXPECT_TRUE(opened);
    memcpy(want_b, str2, str2_n);
    want_n = str2_n;
    EXPECT_TRUE(file_is_want("STR2.INV"));
    EXPECT_TRUE(clean());
}

// RS-10: w is the World read and cleared, never g_world; the stream is rng, never g_rand.
UTEST(shop, RS_10_its_own_world)
{
    ASSERT_TRUE(setup("rs10"));
    g_world.dgroup.week_updated = 0;
    EXPECT_TRUE(restock_one(line_of(2, 0, 255, 0), 0x4444, true, line_of(2, 1, 255, 0), 1));
    EXPECT_EQ(0, N(g_world.dgroup.week_updated));

    INV_ITEM line = line_of(2, 0, 255, 0);
    ASSERT_TRUE(stock_put("STR1.INV", NULL, &line, 1, 0));
    tw.dgroup.week_updated = 0;
    g_world.dgroup.week_updated = 1;
    bool opened = false;
    EXPECT_EQ(advanced(0x4444, 0), run_restock("str1.inv", &tw, 0x4444, &opened));
    EXPECT_TRUE(opened);
    EXPECT_EQ(1, N(g_world.dgroup.week_updated));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    g_world.dgroup.week_updated = 0;
    EXPECT_TRUE(clean());
}

// ------------------------------------------------------------------------------ SA: the sale

// Four lines of ids 10-13.
static void four_lines(INV_ITEM lines[4])
{
    for (int i = 0; i < 4; i++) {
        lines[i] =
            line_of((int16_t)(10 + i), (int16_t)(20 + i), (uint8_t)(40 + i), (uint8_t)(5 + i));
    }
}

// SA-1: the last line's id gains 5 (its chance and minimum kept, no draw); then the first's.
UTEST(shop, SA_1_found)
{
    ASSERT_TRUE(setup("sa1"));
    INV_ITEM lines[4];
    four_lines(lines);
    for (int index = 3; index >= 0; index -= 3) {
        ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 4, 0));
        bool opened = false;
        EXPECT_EQ(advanced(0x1234, 0), run_add(lines[index].id, 5, 0x1234, &opened));
        EXPECT_TRUE(opened);
        INV_ITEM w = lines[index];
        w.count = (int16_t)(w.count + 5);
        want_line(index, w);
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
    EXPECT_TRUE(clean());
}

// SA-2: an id at lines 1 and 3: line 1 only.
UTEST(shop, SA_2_first_match)
{
    ASSERT_TRUE(setup("sa2"));
    INV_ITEM lines[4] = {line_of(11, 1, 41, 1), line_of(20, 2, 42, 2), line_of(30, 3, 43, 3),
                         line_of(20, 4, 44, 4)};
    ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 4, 0));
    bool opened = false;
    EXPECT_EQ(advanced(0x1234, 0), run_add(20, 7, 0x1234, &opened));
    EXPECT_TRUE(opened);
    want_line(1, line_of(20, 9, 42, 2));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(clean());
}

// SA-3: an absent id, count 9: {id, 9, 25 + r75, 0} appended at 30 (the file 36 bytes), one draw;
// r75 0 gives 25, 74 gives 99.
UTEST(shop, SA_3_appended)
{
    ASSERT_TRUE(setup("sa3"));
    INV_ITEM lines[4];
    four_lines(lines);
    for (int r75 = 0; r75 <= 74; r75 += 74) {
        Want want[1] = {{75, r75}};
        uint16_t seed = seed_for(want, 1);
        ASSERT_TRUE(seed != 0);
        ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 4, 0));
        bool opened = false;
        EXPECT_EQ(advanced(seed, 1), run_add(99, 9, seed, &opened));
        EXPECT_TRUE(opened);
        want_line(4, line_of(99, 9, (uint8_t)(25 + r75), 0));
        EXPECT_EQ((size_t)36, want_n);
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
    EXPECT_TRUE(clean());
}

// SA-4: the header alone: the line at 6.
UTEST(shop, SA_4_header_alone)
{
    ASSERT_TRUE(setup("sa4"));
    ASSERT_TRUE(stock_put("STR1.INV", NULL, NULL, 0, 0));
    const uint16_t seed = 0x6666;
    bool opened = false;
    EXPECT_EQ(advanced(seed, 1), run_add(42, 3, seed, &opened));
    EXPECT_TRUE(opened);
    want_line(0, line_of(42, 3, (uint8_t)(25 + draw_at(seed, 0, 75)), 0));
    EXPECT_EQ((size_t)12, want_n);
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(clean());
}

// SA-5: the 16-bit sums: 32767 + 1 gives -32768; 10 + (-15) gives -5.
UTEST(shop, SA_5_sums)
{
    ASSERT_TRUE(setup("sa5"));
    static const struct {
        int16_t count, add, want;
    } rows[] = {{32767, 1, -32768}, {10, -15, -5}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        INV_ITEM line = line_of(12, rows[i].count, 50, 6);
        ASSERT_TRUE(stock_put("STR1.INV", NULL, &line, 1, 0));
        bool opened = false;
        EXPECT_EQ(advanced(0x1234, 0), run_add(12, rows[i].add, 0x1234, &opened));
        EXPECT_TRUE(opened);
        want_line(0, line_of(12, rows[i].want, 50, 6));
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
    EXPECT_TRUE(clean());
}

// SA-6: two lines and 3 bytes more, an absent id: the line after the 3 bytes (offset 21), they
// kept.
UTEST(shop, SA_6_after_a_partial_line)
{
    ASSERT_TRUE(setup("sa6"));
    INV_ITEM lines[2] = {line_of(10, 1, 41, 1), line_of(11, 2, 42, 2)};
    ASSERT_TRUE(stock_put("STR1.INV", NULL, lines, 2, 3));
    const uint16_t seed = 0x7777;
    bool opened = false;
    EXPECT_EQ(advanced(seed, 1), run_add(55, 4, seed, &opened));
    EXPECT_TRUE(opened);
    INV_ITEM w = line_of(55, 4, (uint8_t)(25 + draw_at(seed, 0, 75)), 0);
    want_at(21, &w);
    EXPECT_EQ((size_t)27, want_n);
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(clean());
}

// ------------------------------------------------------------------------------ NS: the names

// name through list_name_strip_count into a 5Ah buffer: the result, dst returned, the bytes past
// the copy's NUL untouched.
static bool strip_is(const char *name, const char *want)
{
    char src[32], dst[32];
    snprintf(src, sizeof src, "%s", name);
    memset(dst, 0x5A, sizeof dst);
    char *got = list_name_strip_count(src, dst);
    size_t n = strlen(want);
    bool ok = got == dst && strcmp(dst, want) == 0 && (uint8_t)dst[n + 1] == 0x5A;
    if (!ok) {
        fprintf(stderr, "\"%s\": \"%s\", expected \"%s\"\n", name, dst, want);
    }
    return ok;
}

// NS-1: a digit-led name loses its count up to the first 'x'; NS-3: dst returned.
UTEST(shop, NS_1_counts)
{
    EXPECT_TRUE(strip_is("3xLONG SWORD", "LONG SWORD"));
    EXPECT_TRUE(strip_is("12xA", "A"));
    EXPECT_TRUE(strip_is("0x", ""));
    EXPECT_TRUE(strip_is("9xB", "B"));
    EXPECT_TRUE(strip_is("3x2xB", "2xB"));
}

// NS-2: no digit first (2Fh, 3Ah, 'x', empty, 7Fh, FFh): unchanged; NS-3: dst returned.
UTEST(shop, NS_2_others)
{
    EXPECT_TRUE(strip_is("/xA", "/xA"));
    EXPECT_TRUE(strip_is(":xA", ":xA"));
    EXPECT_TRUE(strip_is("x3", "x3"));
    EXPECT_TRUE(strip_is("", ""));
    EXPECT_TRUE(strip_is("\x7F"
                         "A",
                         "\x7F"
                         "A"));
    EXPECT_TRUE(strip_is("\xFF"
                         "A",
                         "\xFF"
                         "A"));
}

// ------------------------------------------------------------------------------ C2

// C2-1: the installation's ART\STR6.INV and the current game's differ; inv_stock_add through
// "str6.inv" and through "ART\STR6.INV" both change the current game's; the installation's stays
// (TA-1.0.1.9 §6 C2, rule 2).
UTEST(shop, C2_1_current_game)
{
    ASSERT_TRUE(setup("c21"));
    INV_ITEM inst_line = line_of(10, 50, 40, 0);
    ASSERT_TRUE(stock_put("STR6.INV", NULL, &inst_line, 1, 0));
    uint8_t inst[STOCK_MAX];
    size_t inst_n = before_n;
    memcpy(inst, before_b, inst_n);
    ASSERT_TRUE(put(fx.art, "STR6.INV", inst, inst_n) && content_set_installation(fx.game));
    INV_ITEM cur_line = line_of(10, 5, 40, 0);
    ASSERT_TRUE(stock_put("STR6.INV", NULL, &cur_line, 1, 0));
    static const char *const names[2] = {"str6.inv", "ART\\STR6.INV"};
    for (int i = 0; i < 2; i++) {
        BorlandRand rng;
        brand_srand(&rng, 0x1234);
        FILEOBJ *f = file_open(names[i], "r");
        ASSERT_TRUE(f != NULL);
        inv_stock_add(10, 1, f, &rng);
        file_close(f);
        EXPECT_EQ(advanced(0x1234, 0), rng.seed);
    }
    want_line(0, line_of(10, 7, 40, 0));
    EXPECT_TRUE(file_is_want("STR6.INV"));
    char path[PATH_LEN];
    join(path, fx.art, "STR6.INV");
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    ASSERT_TRUE(got != NULL);
    EXPECT_EQ(inst_n, n);
    EXPECT_EQ(0, memcmp(got, inst, n < inst_n ? n : inst_n));
    host_free(got);
    EXPECT_TRUE(clean());
}

#endif // !SPACE_SHOP_EXITS: the stock cases

// ============================================================================== BUY (#273)

// [DR-1.0.1 #273] The BUY cases' fixture (CP_273 §4), shared by both builds. The case's fake
// installation SCRATCH/<case>/game/ART holds a synthetic CARGO.CRG and ITEMS.ITM of 60 records
// (record i: id i, CARGO<i> / ITEM<i>, cargo amount 4000 at price 100 + i (its price, by F-4's
// first formula), port percents 0, kind 1; item price 10 + i, quantity 1), each row changing what
// it needs before cat_put; a panel case also gets the sandbox's BUYSTUFF.BTN, OPSF.MSH, the three
// panel BTNs with their MSH labels, the picker's arrows and the fonts, copied byte for byte. The
// current game holds DEFAULT.PIM (ten members x 16 items: members' slots 0 and 1 filled) and the
// row's stock file. The officers are MEMBER0-MEMBER9 with gold 5000 + i; docking 1, dock_port_slot
// 0, week_updated 0, g_rand at G_SEED.

enum { CAT_N = 60, BUY_W = 320, BUY_H = 200, PIM_SLOTS = 16, PIM_MEMBERS = 10 };
enum { PIM_BYTES = PIM_MEMBERS * PIM_SLOTS * ITEM_SIZE, SAVE_SF_BYTES = 24000 };

static CARGO cat_cargo[CAT_N];
static ITEM cat_item[CAT_N];
static uint8_t pim_b[PIM_BYTES];
static uint8_t save_sf_b[SAVE_SF_BYTES];
static DRAWBUF *tgt;
static FONT *f_one;

// The log: stub names and "box: <text>" for each EV_MESSAGE_BOX.
enum { BLOG_MAX = 32, BLOG_NAME = 160 };
static char blog[BLOG_MAX][BLOG_NAME];
static size_t blog_n;

static void blog_push(const char *text)
{
    if (blog_n < BLOG_MAX) {
        snprintf(blog[blog_n], BLOG_NAME, "%s", text);
    }
    blog_n++;
}

static void buy_on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        char line[BLOG_NAME];
        snprintf(line, sizeof line, "box: %s", ev->text);
        blog_push(line);
    }
}

// The identity font (gui.controls) for every font: a glyph's rows are its character's code.
static FONT *buy_font_make(uint8_t height, uint8_t advance)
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
        for (int r = 0; r < height; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

static void buy_fonts(void)
{
    if (f_one == NULL) {
        f_one = buy_font_make(6, 4);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
}

// The pattern under everything.
static void buy_fill_pattern(DRAWBUF *b)
{
    for (int y = 0; y < BUY_H; y++) {
        for (int x = 0; x < BUY_W; x++) {
            b->bits[y * BUY_W + x] = (uint8_t)((x * 7 + y * 13) & 0xFF);
        }
    }
    for (int i = 0; i < b->n_update; i++) {
        b->update[i].flag = 0;
    }
}

// The catalogs at their defaults.
static void cat_default(void)
{
    for (int i = 0; i < CAT_N; i++) {
        CARGO *c = &cat_cargo[i];
        memset(c, 0, sizeof *c);
        c->id = (int16_t)i;
        c->item = (int16_t)i;
        c->quantity = 1;
        c->amount = 4000;
        c->price = 100 + i;
        c->kind = 1;
        snprintf(c->name, sizeof c->name, "CARGO%d", i);
        ITEM *it = &cat_item[i];
        memset(it, 0, sizeof *it);
        it->id = (int16_t)i;
        it->price = 10 + i;
        it->quantity = 1;
        snprintf(it->name, sizeof it->name, "ITEM%d", i);
    }
}

// CARGO.CRG and ITEMS.ITM written from the catalogs, the installation set again.
static bool cat_put(void)
{
    static uint8_t crg[CAT_N * CARGO_SIZE];
    static uint8_t itm[CAT_N * ITEM_SIZE];
    for (int i = 0; i < CAT_N; i++) {
        world_cargo_write(&cat_cargo[i], crg + (size_t)i * CARGO_SIZE);
        world_item_write(&cat_item[i], itm + (size_t)i * ITEM_SIZE);
    }
    return put(fx.art, "CARGO.CRG", crg, sizeof crg) && put(fx.art, "ITEMS.ITM", itm, sizeof itm) &&
           content_set_installation(fx.game);
}

// An item the member already owns in slot s.
static ITEM pim_own(int m, int s)
{
    ITEM it;
    memset(&it, 0, sizeof it);
    it.id = (int16_t)(200 + m * PIM_SLOTS + s);
    it.quantity = 1;
    snprintf(it.name, sizeof it.name, "OWN%d", m * PIM_SLOTS + s);
    return it;
}

// Member m's slot s in the image pim_b.
static void pim_set(int m, int s, const ITEM *it)
{
    world_item_write(it, pim_b + ((size_t)m * PIM_SLOTS + (size_t)s) * ITEM_SIZE);
}

static void pim_clear(int m, int s)
{
    ITEM it;
    memset(&it, 0, sizeof it);
    pim_set(m, s, &it);
}

// The image: every member's slots 0 and 1 filled.
static void pim_default(void)
{
    for (int m = 0; m < PIM_MEMBERS; m++) {
        for (int s = 0; s < PIM_SLOTS; s++) {
            if (s < 2) {
                ITEM it = pim_own(m, s);
                pim_set(m, s, &it);
            } else {
                pim_clear(m, s);
            }
        }
    }
}

static bool pim_put(void) { return put(fx.current, "DEFAULT.PIM", pim_b, sizeof pim_b); }

// The sandbox's files a panel needs, copied into the fake installation.
static bool sandbox_copy(const char *dir)
{
    static const char *const names[] = {
        "BUYSTUFF.BTN", "OPSF.MSH",   "STANDARD.BTN", "NSPACE.BTN", "COMBAT.BTN", "DISK.MSH",
        "SHOWSHIP.MSH", "SHOWUS.MSH", "DOCK.MSH",     "PREFS.MSH",  "GO.MSH",     "UP.MSH",
        "STOP.MSH",     "LEFT.MSH",   "DOWN.MSH",     "RIGHT.MSH",  "FIRE.MSH",   "RAM.MSH",
        "SHEAR.MSH",    "SWEAP.MSH",  "GRAPPLE.MSH",  "NEGOT.MSH",  "GUIUP.MSH",  "GUIDOWN.MSH",
        "TINY.FNT",     "NORMAL.FNT", "LARGE.FNT"};
    for (size_t i = 0; i < COUNT(names); i++) {
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/ART/%s", dir, names[i]);
        size_t n = 0;
        uint8_t *b = host_load_file(path, &n);
        if (b == NULL) {
            fprintf(stderr, "sandbox: no %s\n", names[i]);
            return false;
        }
        bool ok = put(fx.art, names[i], b, n);
        host_free(b);
        if (!ok) {
            return false;
        }
    }
    return true;
}

static const HostDateTime buy_clock = {1993, 6, 1, 8, 0, 0, 0};

// Every module at its image in virtual time on the fixed clock with observer, the subscriber set
// with an empty log. [maintenance #389]
static bool buy_engine(void (*observer)(uint64_t now, void *ctx))
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&buy_clock, observer, NULL);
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
    memset(blog, 0, sizeof blog);
    blog_n = 0;
    events_subscribe(buy_on_event, NULL);
    return true;
}

// The case's folders from nothing, the catalogs and DEFAULT.PIM at their defaults; with panel,
// the sandbox's files from dir, lib_init(3) and sysmenu_load's panel; the target with the pattern,
// the identity font, the colours 11h/22h/33h, the save buffer, the officers, the World's fields.
static bool buy_begin(const char *leaf, void (*observer)(uint64_t now, void *ctx), const char *dir)
{
    if (!buy_engine(observer)) {
        return false;
    }
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    join(fx.game, fx.root, "game");
    join(fx.art, fx.game, "ART");
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.art) || !host_make_dirs(fx.save) ||
        !host_make_dirs(fx.current)) {
        return false;
    }
    if (dir != NULL && !sandbox_copy(dir)) {
        return false;
    }
    cat_default();
    if (!cat_put()) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    pim_default();
    if (!pim_put()) {
        return false;
    }
    if (dir != NULL) {
        lib_init(3);
        shutdown_init();
    }
    buy_fonts();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(BUY_W, BUY_H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    buy_fill_pattern(tgt);
    g_gui_color_light = 0x11;
    g_gui_color_face = 0x22;
    g_gui_color_dark = 0x33;
    if (dir != NULL) {
        sysmenu_load();
        if (g_panel_last_button == NULL) {
            return false;
        }
    }
    memset(save_sf_b, 0xEE, sizeof save_sf_b);
    g_save_buffer = save_sf_b;
    for (int i = 0; i < PIM_MEMBERS; i++) {
        CHARACTER *c = &g_party.crew[i];
        memset(c->name, 0, sizeof c->name);
        snprintf(c->name, sizeof c->name, "MEMBER%d", i);
        c->gold = 5000 + i;
    }
    g_world.dgroup.docking = 1;
    g_world.dgroup.dock_port_slot = 0;
    g_world.dgroup.week_updated = 0;
    g_rand.seed = G_SEED;
    blog_n = 0;
    return true;
}

// A stock file in the current game: items 1 (an items shop) or 0 (cargo), n lines.
static bool shop_file(const char *upper, uint8_t items, const INV_ITEM *lines, int n)
{
    uint8_t hdr[INV_HEADER_SIZE] = {0, 0, 0, 0, 0x08, items};
    return stock_put(upper, hdr, lines, n, 0);
}

// [DR-1.0.1 #275] ============================================================== SELL (#275)

// CP_275 §4: the SELL cases on BUY's fixture. A SELL catalog replaces BUY's CARGO.CRG: records 0-59
// as cat_default, 60-89 with id and item r, amount 4000, price 1000 + 37r, percent (r + s) % 7 x 5
// at port slot s, name SC<r> (the hull records 70-82 each its own price). The World's ship of type
// 1, picture 0, its weapons_items the World's weapons, no weapon. The direct rows run on tw and
// tparty (copies of g_world and g_party) with their own stream; the panel rows take BUY's sandbox
// files. Expected prices come from a model of CP_275 F-2-F-7 in 64-bit arithmetic (m_*), or
// literals.

enum { SELL_CAT_N = 90, SELL_HULL_AT = 0x46, AP_SEED = 0x1357 };
static CARGO sell_cat[SELL_CAT_N];
static World tw2;
static PARTY tparty;

static void sell_cat_default(void)
{
    for (int r = 0; r < SELL_CAT_N; r++) {
        CARGO *c = &sell_cat[r];
        if (r < CAT_N) {
            *c = cat_cargo[r];
            continue;
        }
        memset(c, 0, sizeof *c);
        c->id = (int16_t)r;
        c->item = (int16_t)r;
        c->quantity = 1;
        c->amount = 4000;
        c->price = 1000 + 37 * r;
        c->kind = 1;
        for (int s = 0; s < 6; s++) {
            c->port_percent[s] = (int16_t)((r + s) % 7 * 5);
        }
        snprintf(c->name, sizeof c->name, "SC%d", r);
    }
}

static bool sell_cat_put(void)
{
    static uint8_t crg[SELL_CAT_N * CARGO_SIZE];
    for (int r = 0; r < SELL_CAT_N; r++) {
        world_cargo_write(&sell_cat[r], crg + (size_t)r * CARGO_SIZE);
    }
    return put(fx.art, "CARGO.CRG", crg, sizeof crg) && content_set_installation(fx.game);
}

// The SELL fixture on a case begun by buy_case or buy_plain.
static bool sell_setup(void)
{
    sell_cat_default();
    if (!sell_cat_put()) {
        return false;
    }
    SHIP *ship = &g_world.game.ship;
    ship->type = 1;
    ship->picture = 0;
    ship->weapons_items = g_world.game.weapons;
    return true;
}

// A stock file with sells and items in its header.
static bool sell_file(const char *upper, uint8_t sells, uint8_t items, const INV_ITEM *lines, int n)
{
    uint8_t hdr[INV_HEADER_SIZE] = {0, 0, 0, 0, sells, items};
    return stock_put(upper, hdr, lines, n, 0);
}

// A hold record.
static CARGO hrec(int16_t id, int16_t item, uint16_t amount, int32_t price, const char *name)
{
    CARGO c;
    memset(&c, 0, sizeof c);
    c.id = id;
    c.item = item;
    c.quantity = 1;
    c.amount = amount;
    c.price = price;
    c.kind = 1;
    snprintf(c.name, sizeof c.name, "%s", name);
    return c;
}

// DEFAULT.CRG: the count word, then n records.
static bool sell_hold_put(uint16_t word, const CARGO *recs, int n)
{
    size_t size = 2 + (size_t)n * CARGO_SIZE;
    uint8_t *b = malloc(size);
    if (b == NULL) {
        return false;
    }
    b[0] = (uint8_t)(word & 0xFFu);
    b[1] = (uint8_t)(word >> 8);
    for (int k = 0; k < n; k++) {
        world_cargo_write(&recs[k], b + 2 + (size_t)k * CARGO_SIZE);
    }
    bool ok = put(fx.current, "DEFAULT.CRG", b, size);
    free(b);
    return ok;
}

// An item of the member's: its name name, its generic name "g" + name.
static ITEM sitem(int16_t id, uint8_t type, int8_t qty, uint16_t flags, int32_t price,
                  const char *name)
{
    ITEM it;
    memset(&it, 0, sizeof it);
    it.id = id;
    it.type = type;
    it.quantity = qty;
    it.flags = flags;
    it.price = price;
    snprintf(it.name, sizeof it.name, "%s", name);
    snprintf(it.generic_name, sizeof it.generic_name, "g%s", name);
    return it;
}

#ifndef SPACE_SHOP_EXITS

// [DR-1.0.1 #273] ------------------------------------------------------------- timed input

// Inputs are timed acts at 100-ms steps from the call's first observation of time: keys, mouse
// presses and moves in picture coordinates, snapshots of the picture and calls.
#define BSTEP(k) ((uint64_t)(k) * 100000000ULL)

// Set-1 make codes of the keys the cases press (End, PgDn and the arrows extended).
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_SPACE = 0x39,
    K_A = 0x1E,
    K_S = 0x1F,
    K_X = 0x2D,
    K_O = 0x18,
    K_DOWN = 0x50,
    K_END = 0x4F,
    K_PGDN = 0x51,
    K_UP = 0x48,  // [DR-1.0.1 #275]
    K_HOME = 0x47 // [DR-1.0.1 #275]
};

typedef enum { BA_PUSH, BA_SNAP, BA_CALL } BActKind;

typedef struct BAct {
    uint64_t at;
    BActKind kind;
    HostInput in;
    int slot;
    void (*fn)(void);
    bool done;
} BAct;

enum { BACTS = 192, SNAPS = 12 }; // [DR-1.0.1 #275] 12 snapshots (SE-2)
static BAct bacts[BACTS];
static int bacts_n;
static bool bopened;
static uint64_t bopen_at;
static uint8_t bsnap[SNAPS][BUY_W * BUY_H];
static bool bsnap_taken[SNAPS];

static void buy_time(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!bopened) {
        bopened = true;
        bopen_at = now;
    }
    for (int i = 0; i < bacts_n; i++) {
        BAct *a = &bacts[i];
        if (a->done || now < bopen_at + a->at) {
            continue;
        }
        switch (a->kind) {
        case BA_PUSH:
            a->done = host_push_input(&a->in);
            break;
        case BA_SNAP:
            memcpy(bsnap[a->slot], tgt->bits, sizeof bsnap[0]);
            bsnap_taken[a->slot] = true;
            a->done = true;
            break;
        case BA_CALL:
            a->fn();
            a->done = true;
            break;
        }
    }
}

static BAct *bact_new(int step, BActKind kind)
{
    if (bacts_n >= BACTS) {
        exit(98);
    }
    BAct *a = &bacts[bacts_n++];
    memset(a, 0, sizeof *a);
    a->at = BSTEP(step);
    a->kind = kind;
    return a;
}

static void bpush(int step, HostInput in) { bact_new(step, BA_PUSH)->in = in; }

static void bkey_ext(int step, uint8_t scan, bool extended)
{
    HostInput make = {HOST_KEY, scan, extended, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, extended, false, 0, 0, 0, 0};
    bpush(step, make);
    bpush(step, brk);
}

static void bkey(int step, uint8_t scan) { bkey_ext(step, scan, false); }
static void barrow(int step, uint8_t scan) { bkey_ext(step, scan, true); }

static void bbutton(int step, uint8_t which, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, which, x, y, 0};
    bpush(step, in);
}

static void bmove(int step, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    bpush(step, in);
}

// A right click (press and release) inside the box.
static void bright(int step)
{
    bbutton(step, 1, true, 0xD0, 0x50);
    bbutton(step, 1, false, 0xD0, 0x50);
}

static void bsnap_at(int step, int slot)
{
    bsnap_taken[slot] = false;
    bact_new(step, BA_SNAP)->slot = slot;
}

// ------------------------------------------------------------------------------ the runs

static size_t blive;
static DRAWBUF *ref;

// The case's start with the sandbox's panel files and the reference buffer.
static bool buy_case(const char *leaf)
{
    if (!buy_begin(leaf, buy_time, game_dir())) {
        return false;
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(BUY_W, BUY_H, 0, 0x39, 0, 0, &pos, &margin);
    if (ref == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    bacts_n = 0;
    memset(bsnap_taken, 0, sizeof bsnap_taken);
    return true;
}

// A plain case (no panel, no sandbox): the boxes only.
static bool buy_plain(const char *leaf)
{
    if (!buy_begin(leaf, buy_time, NULL)) {
        return false;
    }
    bacts_n = 0;
    memset(bsnap_taken, 0, sizeof bsnap_taken);
    return true;
}

#define BUY_CASE(leaf)                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(buy_case(leaf));                                                               \
    } while (0)

// Before a call: the input drained, the schedule restarts at its first observation, the log
// empty, the blocks counted; ESC at steps 90-93 ends a call still waiting there.
static void bprepare(void)
{
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
    for (int i = 90; i < 94; i++) {
        bkey(i, K_ESC);
    }
    bopened = false;
    blog_n = 0;
    blive = mem_test_live();
}

// After a call: the acts dropped.
static void bdone(void)
{
    bacts_n = 0;
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
}

static void buy_shop(int16_t number, const char *base, int16_t member)
{
    bprepare();
    shop_buy(number, (char *)base, member);
    bdone();
}

// What every call ends with: no erase record, the blocks freed, the keyboard back, the stream
// draws on from G_SEED.
static void buy_end_check(int *utest_result, int draws)
{
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(blive), N(mem_test_live()));
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
    BorlandRand r = {G_SEED};
    for (int i = 0; i < draws; i++) {
        (void)brand_rand(&r);
    }
    EXPECT_EQ(N(r.seed), N(g_rand.seed));
}

#define BUY_END(draws) buy_end_check(utest_result, (draws))

// The log equal to want's n entries; both on stderr if not.
static bool blog_is(const char *const *want, size_t n)
{
    bool ok = blog_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(blog[i], want[i]) == 0;
    }
    if (!ok) {
        for (size_t i = 0; i < n; i++) {
            fprintf(stderr, "want %zu: %s\n", i, want[i]);
        }
        for (size_t i = 0; i < blog_n && i < BLOG_MAX; i++) {
            fprintf(stderr, "log %zu: %s\n", i, blog[i]);
        }
    }
    return ok;
}

#define BLOG_IS(want) blog_is((want), COUNT(want))

static bool blog_one(const char *entry) { return blog_is(&entry, 1); }

// The current game's DEFAULT.PIM equal to pim_b (the expected image), the first differing item on
// stderr.
static bool pim_is(void)
{
    char path[PATH_LEN];
    join(path, fx.current, "DEFAULT.PIM");
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    bool ok = got != NULL && n == sizeof pim_b;
    for (size_t i = 0; ok && i < n; i++) {
        if (got[i] != pim_b[i]) {
            fprintf(stderr, "DEFAULT.PIM: member %zu slot %zu byte %zu is %02X, expected %02X\n",
                    i / (PIM_SLOTS * ITEM_SIZE), i / ITEM_SIZE % PIM_SLOTS, i % ITEM_SIZE, got[i],
                    pim_b[i]);
            ok = false;
        }
    }
    host_free(got);
    return ok;
}

// The item a purchase of count of catalog id leaves in a slot: item_read's record (fired counters
// -10), quantity the low byte of quantity x count, flags bit 0.
static ITEM bought_item(int id, int count)
{
    ITEM it = cat_item[id];
    it.fired_min = -10;
    it.fired_sec = -10;
    unsigned byte = ((unsigned)(uint8_t)it.quantity * (unsigned)count) & 0xFFu;
    it.quantity = (int8_t)(byte < 0x80u ? (int)byte : (int)byte - 0x100);
    it.flags |= 1u;
    return it;
}

// ------------------------------------------------------------------------------ the pictures

// [DR-1.0.1 #275] Room for SELL's lists of more than 32,767 rows (CP_275 §4): the rows of any
// window.
enum { REF_ROWS = 32800 };
static char *ref_names[REF_ROWS];
static int16_t ref_marks[REF_ROWS];

// The rows (NULL names: none) and marks (NULL: none marked) as the reference list's items.
static void ref_rows(const char *const *rows, const int16_t *marks, int count)
{
    memset(ref_names, 0, sizeof ref_names);
    memset(ref_marks, 0, sizeof ref_marks);
    for (int i = 0; i < count && i < 50; i++) {
        ref_names[i] = (char *)rows[i];
        ref_marks[i] = marks != NULL ? marks[i] : 0;
    }
}

// [DR-1.0.1 #275] n rows from row first (marks NULL: none marked), the others none.
static void ref_window(const char *const *rows, const int16_t *marks, int32_t first, int n)
{
    memset(ref_names, 0, sizeof ref_names);
    memset(ref_marks, 0, sizeof ref_marks);
    for (int i = 0; i < n && first + i < REF_ROWS; i++) {
        ref_names[first + i] = (char *)rows[i];
        ref_marks[first + i] = marks != NULL ? marks[i] : 0;
    }
}

// BUY's list (CP_273 F-5): (B9h, 2Ah) 64h x 40h in 27h, markable, colours 1Eh, 1, 14h, 4, bar
// 1Eh, rows of 8 px, font 1.
// [DR-1.0.1 #275] count, current and top 32-bit rows.
static void ref_list_gadget(GADGET *g, GUI_LIST *lr, int32_t count, int32_t current, int32_t top)
{
    memset(lr, 0, sizeof *lr);
    lr->color = 0x1E;
    lr->color_marked = 1;
    lr->color_current = 0x14;
    lr->color_current_marked = 4;
    lr->bar_color = 0x1E;
    lr->row_height = 8;
    lr->count = count;
    lr->top = top;
    lr->current = current;
    lr->font = 1;
    lr->marks = ref_marks;
    lr->items = ref_names;
    memset(g, 0, sizeof *g);
    g->id = 0x3E9;
    g->type = 4;
    g->x = 0xB9;
    g->y = 0x2A;
    g->w = 0x64;
    g->h = 0x40;
    g->color = 0x27;
    g->state = 1;
    g->data = lr;
}

// BUY's slider (124h, 2Ah) 0Fh x 40h, face + 2, flags 5, 0-3Fh, its knob ks-ke.
static void ref_slider_gadget(GADGET *g, GUI_SLIDER *sr, int16_t ks, int16_t ke)
{
    memset(sr, 0, sizeof *sr);
    sr->min = 0;
    sr->max = 0x3F;
    sr->knob_start = ks;
    sr->knob_end = ke;
    memset(g, 0, sizeof *g);
    g->id = 0x3EA;
    g->type = 2;
    g->x = 0x124;
    g->y = 0x2A;
    g->w = 0x0F;
    g->h = 0x40;
    g->color = (int16_t)(0x22 + 2);
    g->flags = 5;
    g->data = sr;
}

// [DR-1.0.1 #275] The list of ref_names' rows (ref_rows or ref_window).
static void ref_list_at(int32_t count, int32_t current, int32_t top)
{
    drawbuf_select(ref);
    font_set(g_font_normal);
    GUI_LIST lr;
    GADGET g;
    ref_list_gadget(&g, &lr, count, current, top);
    gui_list_draw(&g);
    drawbuf_select(tgt);
}

static void ref_list(const char *const *rows, const int16_t *marks, int count, int current, int top)
{
    ref_rows(rows, marks, count);
    ref_list_at(count, current, top); // [DR-1.0.1 #275]
}

static void ref_slider(int16_t ks, int16_t ke)
{
    drawbuf_select(ref);
    GUI_SLIDER sr;
    GADGET g;
    ref_slider_gadget(&g, &sr, ks, ke);
    gui_slider_draw(&g);
    drawbuf_select(tgt);
}

// COST's box (D3h, 6Dh)-(12Dh, 74h) in 27h and "%ld" of value at (D7h, 70h) in 0Bh.
static void ref_cost_draw(long value)
{
    RECT r = {0xD3, 0x6D, 0x12D, 0x74};
    gfx_set_color(0x27);
    gfx_fill_rect(&r);
    char text[16];
    snprintf(text, sizeof text, "%ld", value);
    text_draw_shadowed(0xD7, 0x70, 0x0B, text);
}

static void ref_cost(long value)
{
    drawbuf_select(ref);
    ref_cost_draw(value);
    drawbuf_select(tgt);
}

// The whole box as CP_273 F-5 and F-6 give it: (B5h, 20h)-(138h, 8Ah) filled in 27h, framed in
// 3Eh/24h, the title, the slider scaled to count, BUYSTUFF placed with its colour 20h, the list
// (current 0, top 0), "COST:" and the cost.
// [DR-1.0.1 #275] The title a parameter: SELL's box is BUY's with "SELECT ITEMS TO SELL".
static void ref_box_titled(const char *title, const char *const *rows, const int16_t *marks,
                           int count, long cost)
{
    ref_rows(rows, marks, count);
    drawbuf_select(ref);
    RECT r = {0xB5, 0x20, 0x138, 0x8A};
    gfx_set_color(0x27);
    gfx_fill_rect(&r);
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = 0xB5;
    frame.y = 0x20;
    frame.w = 0x84;
    frame.h = 0x6B;
    gui_draw_frame(&frame, 0x3E, 0x24, 1);
    gui_draw_title(0x82, 0xB4, 0x23, title);
    GUI_SLIDER sr;
    GADGET slider;
    ref_slider_gadget(&slider, &sr, 0, 0);
    GUI_SCALE scale;
    memset(&scale, 0, sizeof scale);
    scale.page = 8;
    gui_slider_scale_init(&scale, count, &sr);
    GADGET *buttons = btn_load("buystuff");
    for (GADGET *g = buttons; g != NULL; g = g->next) {
        ((GUI_BUTTON *)g->data)->color = 0x20;
        g->x = (int16_t)(g->x + 0xB5);
        g->y = (int16_t)(g->y + 0x20);
    }
    font_set(g_font_normal);
    GUI_LIST lr;
    GADGET list;
    ref_list_gadget(&list, &lr, (int16_t)count, 0, 0);
    list.next = &slider;
    slider.next = buttons;
    gui_draw_controls(&list);
    text_draw_shadowed(0xB9, 0x70, 0x0F, "COST:");
    ref_cost_draw(cost);
    gui_controls_free(buttons);
    drawbuf_select(tgt);
}

static void ref_box(long gold, const char *const *rows, const int16_t *marks, int count, long cost)
{
    char title[32];
    snprintf(title, sizeof title, "BUY - GOLD %ld", gold);
    ref_box_titled(title, rows, marks, count, cost);
}

// The rectangle of got equal to ref's, the first difference on stderr.
static bool region_eq(const char *what, const uint8_t *got, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (got[y * BUY_W + x] != ref->bits[y * BUY_W + x]) {
                fprintf(stderr, "%s: (%d, %d) is %02Xh, want %02Xh\n", what, x, y,
                        got[y * BUY_W + x], ref->bits[y * BUY_W + x]);
                return false;
            }
        }
    }
    return true;
}

static bool list_eq(const uint8_t *got) { return region_eq("list", got, 0xB8, 0x29, 0x11D, 0x6A); }
static bool cost_eq(const uint8_t *got) { return region_eq("cost", got, 0xD3, 0x6D, 0x12D, 0x74); }
static bool box_eq(const uint8_t *got) { return region_eq("box", got, 0xB4, 0x1F, 0x139, 0x8B); }
static bool slider_eq(const uint8_t *got)
{
    return region_eq("slider", got, 0x123, 0x29, 0x133, 0x6A);
}

#define EXPECT_LIST(slot, rows, marks, count, current, top)                                        \
    do {                                                                                           \
        ASSERT_TRUE(bsnap_taken[(slot)]);                                                          \
        ref_list((rows), (marks), (count), (current), (top));                                      \
        EXPECT_TRUE(list_eq(bsnap[(slot)]));                                                       \
    } while (0)

#define EXPECT_COST(slot, value)                                                                   \
    do {                                                                                           \
        ASSERT_TRUE(bsnap_taken[(slot)]);                                                          \
        ref_cost(value);                                                                           \
        EXPECT_TRUE(cost_eq(bsnap[(slot)]));                                                       \
    } while (0)

#define EXPECT_BOX(slot, gold, rows, marks, count, cost)                                           \
    do {                                                                                           \
        ASSERT_TRUE(bsnap_taken[(slot)]);                                                          \
        ref_box((gold), (rows), (marks), (count), (cost));                                         \
        EXPECT_TRUE(box_eq(bsnap[(slot)]));                                                        \
    } while (0)

// The empty list's box (GD:PD-85): "None", COST 0.
#define EXPECT_EMPTY_BOX(slot, gold) EXPECT_BOX((slot), (gold), NULL, NULL, 0, 0)

// n lines of one count, ids 1-n.
static void lines_of(INV_ITEM *lines, int n, int16_t count)
{
    for (int i = 0; i < n; i++) {
        lines[i] = line_of((int16_t)(i + 1), count, 0, 0);
    }
}

// "ITEM1".."ITEM<n>" as rows.
static char item_rows_b[50][8];
static const char *item_rows[50];
static void item_rows_make(int first, int n)
{
    for (int i = 0; i < n && i < 50; i++) {
        snprintf(item_rows_b[i], sizeof item_rows_b[i], "ITEM%d", first + i);
        item_rows[i] = item_rows_b[i];
    }
}

// [DR-1.0.1 #274] ------------------------------------------------------------- the cargo fixture

// CP_274 §4: on BUY's catalog, record 2 crated (kind 2); records 50-59 ship weapons (kind 4, the
// item the record, amounts 4000, 8000, 16000 in turn); 41-45 helms (kind 3, ids 3, 4, 11, 10, 12,
// items 181-185); 30-39 hulls (kind 5, ids 0-9); items 50-59 with flags 5, durability 90h + i,
// weight 10 + i. A synthetic SHIPW.SWD (10 records), SHIPS.SHI (13), OFFSET.DAT and YOFFSET.DAT
// (ramps). The World's ship of type 1, helm 3, party 1, its weapons_items the World's weapons,
// every slot empty; the helmsman's level 12, sailing crew 100, gunners 10, spare crew 6;
// difficulty 1.
enum {
    SWD_N = 10,
    SHI_N = 13,
    OFF_REC = 32,
    YOFF_REC = 16,
    HELM_REC = 41,
    HULL_REC = 30,
    WEAPON_REC = 50,
    HELMSMAN = 2,
    HOLD_MOST = 0x7FFF
};
static const int16_t helm_ids[5] = {3, 4, 11, 10, 12};

// SHIPW.SWD record i.
static SHIP_SLOT swd_rec(int i)
{
    SHIP_SLOT s = {(int16_t)(50 + i),   (int16_t)(i & 1), (int16_t)(100 + i),
                   (int16_t)(200 + i),  (int16_t)(1 + i), (uint8_t)i,
                   (uint8_t)(0x20 + i), (uint8_t)(i & 3), (uint8_t)(0x80 + i)};
    return s;
}

// SHIPS.SHI record t: type t, hull 1000 + t, hull_max 40 + t, maneuver 2 + t % 3, maneuver_base
// 70h + t, crew_min t, unknown_196 0, name "SHIP<t>" with stale 'Z's, every other field distinct.
static SHIP shi_rec(int t)
{
    SHIP s;
    memset(&s, 0, sizeof s);
    s.tonnage = (int16_t)(300 + t);
    s.length = (int16_t)(20 + t);
    s.width = (int16_t)(10 + t);
    s.air = (int16_t)(60 + t);
    s.cargo_capacity = (int16_t)(50 + t);
    s.cargo_load = (int16_t)(7 + t);
    memset(s.unknown_0c, 0x30 + t, sizeof s.unknown_0c);
    s.hull = (int16_t)(1000 + t);
    s.hull_max = (int16_t)(40 + t);
    for (int k = 0; k < 10; k++) {
        SHIP_SLOT sl = {(int16_t)(500 + t * 10 + k),
                        (int16_t)k,
                        (int16_t)(600 + k),
                        (int16_t)(700 + k),
                        (int16_t)(2 + k),
                        (uint8_t)k,
                        (uint8_t)t,
                        (uint8_t)k,
                        (uint8_t)(t + k)};
        s.slots[k] = sl;
    }
    s.unknown_162[0] = (uint8_t)(0x40 + t);
    s.unknown_162[1] = (uint8_t)(0x50 + t);
    s.maneuver_base = (uint8_t)(0x70 + t);
    memset(s.unknown_165, 0x60 + t, sizeof s.unknown_165);
    s.party = 0x11110000u + (uint32_t)t;
    s.weapons = 0x22220000u + (uint32_t)t;
    memset(s.name, 'Z', sizeof s.name);
    snprintf(s.name, 8, "SHIP%d", t);
    s.type = (uint8_t)t;
    s.crew_min = (uint8_t)t;
    s.crew_max = (uint8_t)(20 + t);
    s.crew = (uint8_t)(30 + t);
    s.air_quality = (uint8_t)(t & 3);
    s.maneuver = (uint8_t)(2 + t % 3);
    s.speed = 9;
    s.unknown_196 = 0;
    s.landing = (uint8_t)(t + 1);
    s.ram_type = (uint8_t)(t + 2);
    s.options = (uint8_t)(t + 3);
    s.gunnery = (uint8_t)(t + 4);
    s.hull_material = (uint8_t)(t & 3);
    s.helm = (uint8_t)(40 + t);
    s.picture = (uint8_t)t;
    return s;
}

// OFFSET.DAT's and YOFFSET.DAT's bytes.
static uint8_t off_byte(int j) { return (uint8_t)(j * 5 + 1); }
static uint8_t yoff_byte(int j) { return (uint8_t)(j * 3 + 2); }

// The four ship files in the fake installation; SHIPW.SWD cut to swd_bytes.
static bool ship_files_put_n(size_t swd_bytes)
{
    uint8_t swd[SWD_N * SHIP_SLOT_SIZE];
    for (int i = 0; i < SWD_N; i++) {
        SHIP_SLOT sl = swd_rec(i);
        world_ship_slot_write(&sl, swd + (size_t)i * SHIP_SLOT_SIZE);
    }
    static uint8_t shi[SHI_N * SHIP_SIZE];
    for (int t = 0; t < SHI_N; t++) {
        SHIP sh = shi_rec(t);
        world_ship_write(&sh, shi + (size_t)t * SHIP_SIZE);
    }
    uint8_t off[SHI_N * OFF_REC];
    uint8_t yoff[SHI_N * YOFF_REC];
    for (int j = 0; j < SHI_N * OFF_REC; j++) {
        off[j] = off_byte(j);
    }
    for (int j = 0; j < SHI_N * YOFF_REC; j++) {
        yoff[j] = yoff_byte(j);
    }
    return swd_bytes <= sizeof swd && put(fx.art, "SHIPW.SWD", swd, swd_bytes) &&
           put(fx.art, "SHIPS.SHI", shi, sizeof shi) &&
           put(fx.art, "OFFSET.DAT", off, sizeof off) &&
           put(fx.art, "YOFFSET.DAT", yoff, sizeof yoff) && content_set_installation(fx.game);
}

// The cargo fixture on a case begun by buy_case or buy_plain.
static bool cargo_setup(void)
{
    cat_cargo[2].kind = 2;
    static const uint16_t amounts[3] = {4000, 8000, 16000};
    for (int i = 0; i < 10; i++) {
        CARGO *w = &cat_cargo[WEAPON_REC + i];
        w->kind = 4;
        w->amount = amounts[i % 3];
        ITEM *it = &cat_item[WEAPON_REC + i];
        it->flags = 5;
        it->durability = (uint8_t)(0x90 + i);
        it->weight = (uint16_t)(10 + i);
        CARGO *h = &cat_cargo[HULL_REC + i];
        h->kind = 5;
        h->id = (int16_t)i;
    }
    for (int k = 0; k < 5; k++) {
        CARGO *h = &cat_cargo[HELM_REC + k];
        h->kind = 3;
        h->id = helm_ids[k];
        h->item = (int16_t)(181 + k);
    }
    if (!cat_put() || !ship_files_put_n(SWD_N * SHIP_SLOT_SIZE)) {
        return false;
    }
    SHIP *ship = &g_world.game.ship;
    ship->type = 1;
    ship->helm = 3;
    ship->party = 1;
    ship->weapons_items = g_world.game.weapons;
    snprintf(ship->name, sizeof ship->name, "OURS");
    g_party.position_level[HELMSMAN] = 12;
    g_party.sailing_crew = 100;
    g_party.gunners = 10;
    g_party.spare_crew = 6;
    g_prefs.difficulty = 1;
    return true;
}

// The World's ship's slots 0 to 9 - empties filled (item 900 + k, crew 1), the last empties empty.
static void slots_empty_last(int empties)
{
    for (int k = 0; k < 10; k++) {
        SHIP_SLOT *sl = &g_world.game.ship.slots[k];
        memset(sl, 0, sizeof *sl);
        if (k < 10 - empties) {
            sl->item = (int16_t)(900 + k);
            sl->crew = 1;
        }
    }
}

// CARGO.CRG record r at amount.
static CARGO crg(int r, uint16_t amount)
{
    CARGO c = cat_cargo[r];
    c.amount = amount;
    return c;
}

// The hold's image, built once: count word, then 32,767 records, record k with id and item k,
// quantity 1, kind 1, amount 0.
static uint8_t *hold_img;

// DEFAULT.CRG in the current game: word, then the image's first n records.
static bool hold_put(uint16_t word, int n)
{
    if (hold_img == NULL) {
        hold_img = malloc(2 + (size_t)HOLD_MOST * CARGO_SIZE);
        if (hold_img == NULL) {
            return false;
        }
        for (int k = 0; k < HOLD_MOST; k++) {
            CARGO c;
            memset(&c, 0, sizeof c);
            c.id = (int16_t)k;
            c.item = (int16_t)k;
            c.quantity = 1;
            c.kind = 1;
            world_cargo_write(&c, hold_img + 2 + (size_t)k * CARGO_SIZE);
        }
    }
    hold_img[0] = (uint8_t)(word & 0xFFu);
    hold_img[1] = (uint8_t)(word >> 8);
    return put(fx.current, "DEFAULT.CRG", hold_img, 2 + (size_t)n * CARGO_SIZE);
}

// DEFAULT.CRG of n records of the given amounts (ids 0 to n - 1).
static bool hold_put_amounts(const uint16_t *amounts, int n)
{
    uint8_t b[2 + 4 * CARGO_SIZE];
    if (n > 4) {
        return false;
    }
    b[0] = (uint8_t)n;
    b[1] = 0;
    for (int k = 0; k < n; k++) {
        CARGO c;
        memset(&c, 0, sizeof c);
        c.id = (int16_t)k;
        c.amount = amounts[k];
        c.kind = 1;
        world_cargo_write(&c, b + 2 + (size_t)k * CARGO_SIZE);
    }
    return put(fx.current, "DEFAULT.CRG", b, 2 + (size_t)n * CARGO_SIZE);
}

static uint8_t *hold_load(size_t *n)
{
    char path[PATH_LEN];
    join(path, fx.current, "DEFAULT.CRG");
    return host_load_file(path, n);
}

static bool hold_absent(void)
{
    size_t n = 0;
    uint8_t *b = hold_load(&n);
    host_free(b);
    if (b != NULL) {
        fprintf(stderr, "DEFAULT.CRG: %zu bytes, expected none\n", n);
    }
    return b == NULL;
}

// DEFAULT.CRG: count word word and records records, of which the first n are hold_put's and the
// last k extra's (extra NULL: those not checked); the first difference on stderr.
static bool hold_check(uint16_t word, int records, int n, const CARGO *extra, int k)
{
    size_t got_n = 0;
    uint8_t *got = hold_load(&got_n);
    size_t want_size = 2 + (size_t)records * CARGO_SIZE;
    bool ok = got != NULL && got_n == want_size && got[0] == (uint8_t)(word & 0xFFu) &&
              got[1] == (uint8_t)(word >> 8);
    if (!ok) {
        fprintf(stderr, "DEFAULT.CRG: %zu bytes (want %zu), word %02X%02X (want %04X)\n", got_n,
                want_size, got != NULL && got_n > 1 ? got[1] : 0u,
                got != NULL && got_n > 0 ? got[0] : 0u, (unsigned)word);
    }
    if (ok && n > 0 &&
        (hold_img == NULL || memcmp(got + 2, hold_img + 2, (size_t)n * CARGO_SIZE) != 0)) {
        fprintf(stderr, "DEFAULT.CRG: the first %d records differ\n", n);
        ok = false;
    }
    for (int j = 0; ok && extra != NULL && j < k; j++) {
        uint8_t rec[CARGO_SIZE];
        world_cargo_write(&extra[j], rec);
        size_t at = 2 + (size_t)(records - k + j) * CARGO_SIZE;
        if (memcmp(got + at, rec, CARGO_SIZE) != 0) {
            fprintf(stderr, "DEFAULT.CRG: record %d differs\n", records - k + j);
            ok = false;
        }
    }
    host_free(got);
    return ok;
}

// DEFAULT.CRG: word, hold_put's first n records, then the k records of extra.
static bool hold_is(uint16_t word, int n, const CARGO *extra, int k)
{
    return hold_check(word, n + k, n, extra, k);
}

// ============================================================================== SR: the store

// SR-1 (F-1): store_action 0, 3 and -1: no picker, no box, the log empty, the picture as it was.
UTEST(buy, SR_1_other_actions)
{
    BUY_CASE("sr1");
    static uint8_t before[BUY_W * BUY_H];
    memcpy(before, tgt->bits, sizeof before);
    static const int16_t actions[3] = {0, 3, -1};
    for (int i = 0; i < 3; i++) {
        bprepare();
        store_action(actions[i], 1);
        bdone();
        EXPECT_EQ(N(0), N(blog_n));
        BUY_END(0);
    }
    EXPECT_EQ(0, memcmp(before, tgt->bits, sizeof before));
}

// SR-2 (F-1, C4): BUY with the picker's ESC, week_updated 1: nothing: no stock file opened (none
// exists), the flag still 1, no draw, the log empty.
UTEST(buy, SR_2_picker_esc)
{
    BUY_CASE("sr2");
    g_world.dgroup.week_updated = 1;
    bkey(1, K_ESC);
    bprepare();
    store_action(1, 4);
    bdone();
    EXPECT_EQ(N(0), N(blog_n));
    EXPECT_EQ(N(1), N(g_world.dgroup.week_updated));
    BUY_END(0);
}

// SR-3 (F-1, F-5): BUY, member 9 (Down x 9, Enter), STR4.INV of one line, X: the title "BUY - GOLD
// 5009" (member 9's gold) over ITEM1; nothing bought.
UTEST(buy, SR_3_member_9)
{
    BUY_CASE("sr3");
    INV_ITEM line = line_of(1, 1, 0, 0);
    ASSERT_TRUE(shop_file("STR4.INV", 1, &line, 1));
    for (int i = 1; i <= 9; i++) {
        barrow(i, K_DOWN);
    }
    bkey(10, K_ENTER);
    bsnap_at(13, 0);
    bkey(14, K_X);
    static PARTY party;
    memcpy(&party, &g_party, sizeof party);
    bprepare();
    store_action(1, 4);
    bdone();
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    item_rows_make(1, 1);
    EXPECT_BOX(0, 5009, item_rows, NULL, 1, 11);
    EXPECT_TRUE(file_is_want("STR4.INV"));
    EXPECT_TRUE(pim_is());
    EXPECT_EQ(0, memcmp(&party, &g_party, sizeof party));
}

// [DR-1.0.1 #275] SR-4 is SELL's (extended past shop_sell's stub): with SELL's cases.

// ============================================================================== BY: BUY

// BY-1 (F-2): stock files of 0, 5, 6 and 11 bytes: "STORE OUT OF STOCK" (Enter), no panel (the
// picture as it was), the file as it was; 12 bytes (one line of count 1): the panel, then X.
UTEST(buy, BY_1_whole_lines)
{
    static const size_t sizes[4] = {0, 5, 6, 11};
    for (int i = 0; i < 4; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "by1_%d", i);
        BUY_CASE(leaf);
        uint8_t bytes[12] = {0, 0, 0, 0, 0x08, 1, 1, 0, 1, 0, 0, 0};
        ASSERT_TRUE(raw_put("STR1.INV", bytes, sizes[i]));
        static uint8_t before[BUY_W * BUY_H];
        memcpy(before, tgt->bits, sizeof before);
        bkey(1, K_ENTER);
        buy_shop(1, "str", 0);
        EXPECT_TRUE(blog_one("box: STORE OUT OF STOCK"));
        EXPECT_EQ(0, memcmp(before, tgt->bits, sizeof before));
        EXPECT_TRUE(file_is_want("STR1.INV"));
        BUY_END(0);
    }
    BUY_CASE("by1_4");
    INV_ITEM line = line_of(1, 1, 0, 0);
    ASSERT_TRUE(shop_file("STR1.INV", 1, &line, 1));
    bsnap_at(1, 0);
    bkey(2, K_X);
    buy_shop(1, "str", 0);
    EXPECT_EQ(N(0), N(blog_n));
    item_rows_make(1, 1);
    EXPECT_BOX(0, 5000, item_rows, NULL, 1, 11);
    EXPECT_TRUE(file_is_want("STR1.INV"));
    BUY_END(0);
}

// BY-2 (F-2; GD:RL-1): week_updated 1, three lines of chance 0 and minimum 0: three draws, the flag
// 0, the rows as the file; BUY again: no draw (one restock a port and week).
UTEST(buy, BY_2_restock_once)
{
    BUY_CASE("by2");
    INV_ITEM lines[3];
    lines_of(lines, 3, 2);
    ASSERT_TRUE(shop_file("STR1.INV", 1, lines, 3));
    g_world.dgroup.week_updated = 1;
    bsnap_at(1, 0);
    bkey(2, K_X);
    buy_shop(1, "str", 0);
    BUY_END(3);
    EXPECT_EQ(N(0), N(g_world.dgroup.week_updated));
    item_rows_make(1, 3);
    EXPECT_LIST(0, item_rows, NULL, 3, 0, 0);
    EXPECT_TRUE(file_is_want("STR1.INV"));
    bsnap_at(1, 1);
    bkey(2, K_X);
    buy_shop(1, "str", 0);
    BUY_END(3);
    EXPECT_LIST(1, item_rows, NULL, 3, 0, 0);
    EXPECT_TRUE(file_is_want("STR1.INV"));
}

// BY-3 (F-3): items, member 3: lines {1, 2}, {2, 0}, {3, -1}, {4, 300}, X: the rows ITEM1, ITEM3,
// ITEM4 (0 skipped, -1 listed), COST row 0's price, the title member 3's gold; the file as it was.
UTEST(buy, BY_3_listed)
{
    BUY_CASE("by3");
    INV_ITEM lines[4] = {line_of(1, 2, 0, 0), line_of(2, 0, 0, 0), line_of(3, -1, 0, 0),
                         line_of(4, 300, 0, 0)};
    ASSERT_TRUE(shop_file("STR1.INV", 1, lines, 4));
    bsnap_at(1, 0);
    bkey(2, K_X);
    buy_shop(1, "str", 3);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    static const char *const rows[3] = {"ITEM1", "ITEM3", "ITEM4"};
    EXPECT_BOX(0, 5003, rows, NULL, 3, 11);
    EXPECT_TRUE(file_is_want("STR1.INV"));
}

// BY-4 (F-2, F-3): 50 and 51 lines of count 1 (ids 1-51, distinct prices), End: 50 rows, the last
// ITEM50 current (top 42) with its COST 60; line 51 never listed.
UTEST(buy, BY_4_fifty)
{
    for (int n = 50; n <= 51; n++) {
        BUY_CASE(n == 50 ? "by4a" : "by4b");
        INV_ITEM lines[51];
        lines_of(lines, n, 1);
        ASSERT_TRUE(shop_file("STR1.INV", 1, lines, n));
        barrow(1, K_END);
        bsnap_at(2, 0);
        bkey(3, K_X);
        buy_shop(1, "str", 0);
        BUY_END(0);
        item_rows_make(1, 50);
        EXPECT_LIST(0, item_rows, NULL, 50, 49, 42);
        EXPECT_COST(0, 60);
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
}

// BY-5 (F-4): a cargo shop (wrh), (amount, price) (5, 999,999), (5, 1,000,000), (4000, 500,000),
// (16000, 800), (4000, -4000), (4000, 999,999); Down through them: COST 1220, 1250 (the first
// formula's 1220), 500000, 3200, -4000, -48577 (4096 x 999,999 wraps).
UTEST(buy, BY_5_cargo_prices)
{
    BUY_CASE("by5");
    static const struct {
        uint16_t amount;
        int32_t price;
        long cost;
    } rows[6] = {{5, 999999, 1220},  {5, 1000000, 1250},   {4000, 500000, 500000},
                 {16000, 800, 3200}, {4000, -4000, -4000}, {4000, 999999, -48577}};
    for (int i = 0; i < 6; i++) {
        cat_cargo[i + 1].amount = rows[i].amount;
        cat_cargo[i + 1].price = rows[i].price;
    }
    ASSERT_TRUE(cat_put());
    INV_ITEM lines[6];
    lines_of(lines, 6, 1);
    ASSERT_TRUE(shop_file("WRH1.INV", 0, lines, 6));
    bsnap_at(1, 0);
    for (int i = 1; i < 6; i++) {
        barrow(2 * i, K_DOWN);
        bsnap_at(2 * i + 1, i);
    }
    bkey(13, K_X);
    buy_shop(1, "wrh", 0);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    for (int i = 0; i < 6; i++) {
        EXPECT_COST(i, rows[i].cost);
    }
    EXPECT_TRUE(file_is_want("WRH1.INV"));
}

// BY-6 (F-4): dock_port_slot 3. Cargo of 999 at percents 0, 20, -20, -100 and -999 at 20: COST
// 999, 1198, 800, 0, -1198. Items of price 7 and quantity 3, FFh, and 3 with 50 %: 21, -7, 31.
// dock_port_slot 5, 999 at 20 %: 1198.
UTEST(buy, BY_6_percent)
{
    BUY_CASE("by6a");
    g_world.dgroup.dock_port_slot = 3;
    static const struct {
        int32_t price;
        int16_t pct;
        long cost;
    } rows[5] = {
        {999, 0, 999}, {999, 20, 1198}, {999, -20, 800}, {999, -100, 0}, {-999, 20, -1198}};
    for (int i = 0; i < 5; i++) {
        cat_cargo[i + 1].price = rows[i].price;
        cat_cargo[i + 1].port_percent[3] = rows[i].pct;
        cat_cargo[i + 1].port_percent[0] = 77; // another slot's percent, unread
    }
    ASSERT_TRUE(cat_put());
    INV_ITEM lines[5];
    lines_of(lines, 5, 1);
    ASSERT_TRUE(shop_file("WRH1.INV", 0, lines, 5));
    bsnap_at(1, 0);
    for (int i = 1; i < 5; i++) {
        barrow(2 * i, K_DOWN);
        bsnap_at(2 * i + 1, i);
    }
    bkey(11, K_X);
    buy_shop(1, "wrh", 0);
    BUY_END(0);
    for (int i = 0; i < 5; i++) {
        EXPECT_COST(i, rows[i].cost);
    }

    BUY_CASE("by6b");
    g_world.dgroup.dock_port_slot = 3;
    static const int8_t quantity[3] = {3, -1, 3};
    static const long cost[3] = {21, -7, 31};
    for (int i = 0; i < 3; i++) {
        cat_item[7 + i].price = 7;
        cat_item[7 + i].quantity = quantity[i];
    }
    cat_cargo[9].port_percent[3] = 50;
    ASSERT_TRUE(cat_put());
    INV_ITEM items[3] = {line_of(7, 1, 0, 0), line_of(8, 1, 0, 0), line_of(9, 1, 0, 0)};
    ASSERT_TRUE(shop_file("STR1.INV", 1, items, 3));
    bsnap_at(1, 0);
    barrow(2, K_DOWN);
    bsnap_at(3, 1);
    barrow(4, K_DOWN);
    bsnap_at(5, 2);
    bkey(6, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    for (int i = 0; i < 3; i++) {
        EXPECT_COST(i, cost[i]);
    }

    // The sixth port slot, the last port_percent word (CP_273 §4 Boundaries: slot 5/6): 999 at
    // 20 % there, every other slot's percent 77 (unread): COST 1198.
    BUY_CASE("by6c");
    g_world.dgroup.dock_port_slot = 5;
    for (int s = 0; s < 5; s++) {
        cat_cargo[1].port_percent[s] = 77;
    }
    cat_cargo[1].price = 999;
    cat_cargo[1].port_percent[5] = 20;
    ASSERT_TRUE(cat_put());
    INV_ITEM last = line_of(1, 1, 0, 0);
    ASSERT_TRUE(shop_file("WRH1.INV", 0, &last, 1));
    bsnap_at(1, 0);
    bkey(2, K_X);
    buy_shop(1, "wrh", 0);
    BUY_END(0);
    EXPECT_COST(0, 1198);
}

// BY-7 (F-8): ADD on a count of 2: A "ITEM1" marked (current: 4), A "2xITEM1", A "NO MORE IN
// STOCK."; counts 256 (stock byte 0): the box at once; 257 and -255 (byte 1): one A, then the box.
UTEST(buy, BY_7_add)
{
    BUY_CASE("by7a");
    INV_ITEM line = line_of(1, 2, 0, 0);
    ASSERT_TRUE(shop_file("STR1.INV", 1, &line, 1));
    bkey(1, K_A);
    bsnap_at(2, 0);
    bkey(3, K_A);
    bsnap_at(4, 1);
    bkey(5, K_A);
    bkey(6, K_ENTER);
    bsnap_at(7, 2);
    bkey(8, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    EXPECT_TRUE(blog_one("box: NO MORE IN STOCK."));
    static const int16_t marked[1] = {1};
    static const char *const one[1] = {"ITEM1"};
    static const char *const two[1] = {"2xITEM1"};
    EXPECT_LIST(0, one, marked, 1, 0, 0);
    EXPECT_LIST(1, two, marked, 1, 0, 0);
    EXPECT_LIST(2, two, marked, 1, 0, 0);
    EXPECT_TRUE(file_is_want("STR1.INV"));

    static const int16_t counts[3] = {256, 257, -255};
    for (int i = 0; i < 3; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "by7_%d", i);
        BUY_CASE(leaf);
        line = line_of(1, counts[i], 0, 0);
        ASSERT_TRUE(shop_file("STR1.INV", 1, &line, 1));
        int step = 1;
        if (i > 0) {
            bkey(step++, K_A);
        }
        bkey(step++, K_A);
        bkey(step++, K_ENTER);
        bsnap_at(step++, 0);
        bkey(step, K_X);
        buy_shop(1, "str", 0);
        BUY_END(0);
        EXPECT_TRUE(blog_one("box: NO MORE IN STOCK."));
        static const int16_t none[1] = {0};
        EXPECT_LIST(0, one, i > 0 ? marked : none, 1, 0, 0);
    }
}

// BY-8 (F-9): SUB at count 0: nothing redrawn (the list as at the open); count 3: A, A, S, S:
// "ITEM1" marked, then unmarked (14h).
UTEST(buy, BY_8_sub)
{
    BUY_CASE("by8a");
    INV_ITEM line = line_of(1, 3, 0, 0);
    ASSERT_TRUE(shop_file("STR1.INV", 1, &line, 1));
    bsnap_at(1, 0);
    bkey(2, K_S);
    bsnap_at(3, 1);
    bkey(4, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    static const char *const one[1] = {"ITEM1"};
    EXPECT_LIST(0, one, NULL, 1, 0, 0);
    EXPECT_LIST(1, one, NULL, 1, 0, 0);

    BUY_CASE("by8b");
    ASSERT_TRUE(shop_file("STR1.INV", 1, &line, 1));
    bkey(1, K_A);
    bkey(2, K_A);
    bkey(3, K_S);
    bsnap_at(4, 0);
    bkey(5, K_S);
    bsnap_at(6, 1);
    bkey(7, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    static const int16_t marked[1] = {1};
    EXPECT_LIST(0, one, marked, 1, 0, 0);
    EXPECT_LIST(1, one, NULL, 1, 0, 0);
    EXPECT_TRUE(file_is_want("STR1.INV"));
}

// BY-9 (F-8, F-9): a count of 12: A x 10 "10xITEM1", S "9xITEM1" (both digits stripped).
UTEST(buy, BY_9_two_digits)
{
    BUY_CASE("by9");
    INV_ITEM line = line_of(1, 12, 0, 0);
    ASSERT_TRUE(shop_file("STR1.INV", 1, &line, 1));
    for (int i = 1; i <= 10; i++) {
        bkey(i, K_A);
    }
    bsnap_at(11, 0);
    bkey(12, K_S);
    bsnap_at(13, 1);
    bkey(14, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    static const int16_t marked[1] = {1};
    static const char *const ten[1] = {"10xITEM1"};
    static const char *const nine[1] = {"9xITEM1"};
    EXPECT_LIST(0, ten, marked, 1, 0, 0);
    EXPECT_LIST(1, nine, marked, 1, 0, 0);
}

// Two lines of items 1 (price 10) and 2 (price 7) at 5; 2 x row 0 and 3 x row 1 chosen, then
// ends (the steps 1-6 used).
static void by10_choose(void)
{
    bkey(1, K_A);
    bkey(2, K_A);
    barrow(3, K_DOWN);
    bkey(4, K_A);
    bkey(5, K_A);
    bkey(6, K_A);
}

static bool by10_begin(const char *leaf)
{
    if (!buy_case(leaf)) {
        return false;
    }
    cat_item[1].price = 10;
    cat_item[2].price = 7;
    INV_ITEM lines[2] = {line_of(1, 5, 0, 0), line_of(2, 5, 0, 0)};
    return cat_put() && shop_file("STR1.INV", 1, lines, 2);
}

// BY-10 (F-7, F-11, F-12): 2 x 10 and 3 x 7 (41): gold 41, OK: bought (gold 0, slots 2 and 3, the
// lines 3 and 2); gold 40, OK: the cannot-afford box, the panel stays, X: nothing bought; nothing
// chosen, gold -1, OK: the box, X; gold 0, OK: closes, DEFAULT.PIM and the file as they were.
UTEST(buy, BY_10_ok)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");
    }
    ASSERT_TRUE(by10_begin("by10a"));
    g_party.crew[0].gold = 41;
    by10_choose();
    bkey(7, K_O);
    buy_shop(1, "str", 0);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    EXPECT_EQ(N(0), N(g_party.crew[0].gold));
    ITEM a = bought_item(1, 2);
    ITEM b = bought_item(2, 3);
    pim_set(0, 2, &a);
    pim_set(0, 3, &b);
    EXPECT_TRUE(pim_is());
    want_line(0, line_of(1, 3, 0, 0));
    want_line(1, line_of(2, 2, 0, 0));
    EXPECT_TRUE(file_is_want("STR1.INV"));

    ASSERT_TRUE(by10_begin("by10b"));
    g_party.crew[0].gold = 40;
    by10_choose();
    bkey(7, K_O);
    bkey(8, K_ENTER);
    bsnap_at(9, 0);
    bkey(10, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    EXPECT_TRUE(blog_one("box: MEMBER0, YOU CANNOT AFFORD TO BUY THIS."));
    static const char *const rows[2] = {"2xITEM1", "3xITEM2"};
    static const int16_t marks[2] = {1, 1};
    EXPECT_LIST(0, rows, marks, 2, 1, 0);
    EXPECT_EQ(N(40), N(g_party.crew[0].gold));
    EXPECT_TRUE(pim_is());
    EXPECT_TRUE(file_is_want("STR1.INV"));

    for (int i = 0; i < 2; i++) {
        ASSERT_TRUE(by10_begin(i == 0 ? "by10c" : "by10d"));
        g_party.crew[0].gold = i == 0 ? -1 : 0;
        bkey(1, K_O);
        if (i == 0) {
            bkey(2, K_ENTER);
            bkey(3, K_X);
        }
        buy_shop(1, "str", 0);
        BUY_END(0);
        if (i == 0) {
            EXPECT_TRUE(blog_one("box: MEMBER0, YOU CANNOT AFFORD TO BUY THIS."));
        } else {
            EXPECT_EQ(N(0), N(blog_n));
        }
        EXPECT_EQ(N(i == 0 ? -1 : 0), N(g_party.crew[0].gold));
        EXPECT_TRUE(pim_is());
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
}

// BY-11 (F-7, F-10): A on row 0 (price 10), Space (the list's result: row 1 current, row 0's mark
// its count again), gold 9, OK: the cannot-afford box (row 0 still summed).
UTEST(buy, BY_11_resync)
{
    BUY_CASE("by11");
    cat_item[1].price = 10;
    ASSERT_TRUE(cat_put());
    INV_ITEM lines[2] = {line_of(1, 5, 0, 0), line_of(2, 5, 0, 0)};
    ASSERT_TRUE(shop_file("STR1.INV", 1, lines, 2));
    g_party.crew[0].gold = 9;
    bkey(1, K_A);
    bkey(2, K_SPACE);
    bsnap_at(3, 0);
    bkey(4, K_O);
    bkey(5, K_ENTER);
    bkey(6, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    EXPECT_TRUE(blog_one("box: MEMBER0, YOU CANNOT AFFORD TO BUY THIS."));
    static const char *const rows[2] = {"ITEM1", "ITEM2"};
    static const int16_t marks[2] = {1, 0};
    EXPECT_LIST(0, rows, marks, 2, 1, 0);
    EXPECT_TRUE(file_is_want("STR1.INV"));
}

// BY-12 (F-6, F-10): 20 lines: Down x 9: current 9, top 2, the knob synced to 27-37 (63 / 20 = 3
// per row, 10 long); the knob dragged to the end: End (current 19, top 12).
UTEST(buy, BY_12_slider)
{
    BUY_CASE("by12");
    INV_ITEM lines[20];
    lines_of(lines, 20, 1);
    ASSERT_TRUE(shop_file("STR1.INV", 1, lines, 20));
    for (int i = 1; i <= 9; i++) {
        barrow(i, K_DOWN);
    }
    bsnap_at(10, 0);
    bbutton(11, 0, true, 0x12B, (int16_t)(0x2A + 27 + 4));
    bmove(13, 0x12B, 0xA0);
    bbutton(15, 0, false, 0x12B, 0xA0);
    bsnap_at(17, 1);
    bkey(18, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    item_rows_make(1, 20);
    EXPECT_LIST(0, item_rows, NULL, 20, 9, 2);
    ref_slider(27, 37);
    EXPECT_TRUE(slider_eq(bsnap[0]));
    EXPECT_LIST(1, item_rows, NULL, 20, 19, 12);
}

// [DR-1.0.1 #288] BY-17 (F-6, F-10): BY-12's 20 lines and Down x 9 (the knob 27-37); the knob
// dragged past the track's top: Home (current 0, top 0) and the knob held at the slider's 0, 0-10
// (the audit's CONST-3c8299f8, a minimum of -1, holds it at -1-9).
UTEST(buy, BY_17_slider_top)
{
    BUY_CASE("by17");
    INV_ITEM lines[20];
    lines_of(lines, 20, 1);
    ASSERT_TRUE(shop_file("STR1.INV", 1, lines, 20));
    for (int i = 1; i <= 9; i++) {
        barrow(i, K_DOWN);
    }
    bbutton(11, 0, true, 0x12B, (int16_t)(0x2A + 27 + 4));
    bmove(13, 0x12B, 0x10);
    bbutton(15, 0, false, 0x12B, 0x10);
    bsnap_at(17, 0);
    bkey(18, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    item_rows_make(1, 20);
    EXPECT_LIST(0, item_rows, NULL, 20, 0, 0);
    ref_slider(0, 10);
    EXPECT_TRUE(slider_eq(bsnap[0]));
}

// BY-13 (F-6, F-11): after A: ESC, a right release and X buy nothing (the files as they were); O
// buys (slot 2, the gold, the line 2).
UTEST(buy, BY_13_ends)
{
    for (int i = 0; i < 4; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "by13_%d", i);
        BUY_CASE(leaf);
        INV_ITEM line = line_of(1, 3, 0, 0);
        ASSERT_TRUE(shop_file("STR1.INV", 1, &line, 1));
        bkey(1, K_A);
        if (i == 0) {
            bkey(2, K_ESC);
        } else if (i == 1) {
            bright(2);
        } else {
            bkey(2, i == 2 ? K_X : K_O);
        }
        buy_shop(1, "str", 0);
        BUY_END(0);
        EXPECT_EQ(N(0), N(blog_n));
        if (i == 3) {
            ITEM it = bought_item(1, 1);
            pim_set(0, 2, &it);
            want_line(0, line_of(1, 2, 0, 0));
        }
        EXPECT_EQ(N(i == 3 ? 5000 - 11 : 5000), N(g_party.crew[0].gold));
        EXPECT_TRUE(pim_is());
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
}

// BY-14 (F-11): the end: the panel redrawn and g_screen_buttons drawn (the picture as the two
// calls draw it over the one before BUY), the name blocks and BUYSTUFF freed.
UTEST(buy, BY_14_end)
{
    BUY_CASE("by14");
    INV_ITEM lines[3];
    lines_of(lines, 3, 1);
    ASSERT_TRUE(shop_file("STR1.INV", 1, lines, 3));
    memcpy(ref->bits, tgt->bits, (size_t)BUY_W * BUY_H);
    bkey(1, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    drawbuf_select(ref);
    button_panel_redraw();
    gui_redraw_buttons(g_screen_buttons);
    drawbuf_select(tgt);
    EXPECT_TRUE(region_eq("picture", tgt->bits, 0, 0, BUY_W - 1, BUY_H - 1));
}

// BY-15 (F-11): a drydock's cargo shop (dry), two rows chosen, O: the two lines lowered.
// [DR-1.0.1 #274] Past shop_buy_cargo's stub (CP_274 §4): no stub, records 1 and 2 in DEFAULT.CRG
// at their amounts, the member paying both prices.
UTEST(buy, BY_15_cargo_shop)
{
    BUY_CASE("by15");
    INV_ITEM lines[2] = {line_of(1, 3, 0, 0), line_of(2, 4, 0, 0)};
    ASSERT_TRUE(shop_file("DRY1.INV", 0, lines, 2));
    bkey(1, K_A);
    barrow(2, K_DOWN);
    bkey(3, K_A);
    bkey(4, K_O);
    buy_shop(1, "dry", 0);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    want_line(0, line_of(1, 2, 0, 0));
    want_line(1, line_of(2, 3, 0, 0));
    EXPECT_TRUE(file_is_want("DRY1.INV"));
    EXPECT_TRUE(pim_is());
    CARGO want[2] = {cat_cargo[1], cat_cargo[2]};
    EXPECT_TRUE(hold_is(2, 0, want, 2));
    EXPECT_EQ(N(5000 - 101 - 102), N(g_party.crew[0].gold));
}

// ============================================================================== PD: GD:PD-46

// PD-1 (GD:PD-46, AC-32): items {1, 0}, {2, 4}, {3, 0}, {4, 2}: row 0 x 1, row 1 x 2, O: line 1
// = 3 and line 3 = 0, lines 0 and 2 stay 0 (the original lowers lines 0 and 1).
UTEST(buy, PD_1_own_lines)
{
    BUY_CASE("pd1");
    INV_ITEM lines[4] = {line_of(1, 0, 0, 0), line_of(2, 4, 0, 0), line_of(3, 0, 0, 0),
                         line_of(4, 2, 0, 0)};
    ASSERT_TRUE(shop_file("STR1.INV", 1, lines, 4));
    bkey(1, K_A);
    barrow(2, K_DOWN);
    bkey(3, K_A);
    bkey(4, K_A);
    bkey(5, K_O);
    buy_shop(1, "str", 0);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    want_line(1, line_of(2, 3, 0, 0));
    want_line(3, line_of(4, 0, 0, 0));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    ITEM a = bought_item(2, 1);
    ITEM b = bought_item(4, 2);
    pim_set(0, 2, &a);
    pim_set(0, 3, &b);
    EXPECT_TRUE(pim_is());
    EXPECT_EQ(N(5000 - 12 - 2 * 14), N(g_party.crew[0].gold));
}

// PD-2 (GD:PD-46): p704_stock's shape: line 0 at 0, line 1 at 4, one bought: line 1 = 3, line 0
// stays 0.
UTEST(buy, PD_2_after_a_zero_line)
{
    BUY_CASE("pd2");
    INV_ITEM lines[2] = {line_of(1, 0, 0, 0), line_of(2, 4, 0, 0)};
    ASSERT_TRUE(shop_file("STR1.INV", 1, lines, 2));
    bkey(1, K_A);
    bkey(2, K_O);
    buy_shop(1, "str", 0);
    BUY_END(0);
    want_line(1, line_of(2, 3, 0, 0));
    EXPECT_TRUE(file_is_want("STR1.INV"));
}

// ============================================================================== EM: GD:PD-85

// What one EM-1 run left: the log, the snapshots, the files.
typedef struct Em1 {
    char log[BLOG_MAX][BLOG_NAME];
    size_t log_n;
    uint8_t snaps[4][BUY_W * BUY_H];
    uint8_t inv[64], pim[PIM_BYTES];
    size_t inv_n;
    PARTY party; // the party before the call
} Em1;
static Em1 em1_out[2];

// EM-1's run: an items file of two lines at 0 (ids 5, 6), member 2 at gold 0: snapshot; Down, End,
// PgDn, the slider's knob pressed and released, snapshot; A (the box), Enter, snapshot; S,
// snapshot; O.
static bool em1_run(const char *leaf, Em1 *out)
{
    if (!buy_case(leaf)) {
        return false;
    }
    INV_ITEM lines[2] = {line_of(5, 0, 0, 0), line_of(6, 0, 0, 0)};
    if (!shop_file("STR1.INV", 1, lines, 2)) {
        return false;
    }
    g_party.crew[2].gold = 0;
    bsnap_at(1, 0);
    barrow(2, K_DOWN);
    barrow(3, K_END);
    barrow(4, K_PGDN);
    bbutton(5, 0, true, 0x12B, 0x2E);
    bbutton(6, 0, false, 0x12B, 0x2E);
    bsnap_at(7, 1);
    bkey(8, K_A);
    bkey(9, K_ENTER);
    bsnap_at(10, 2);
    bkey(11, K_S);
    bsnap_at(12, 3);
    bkey(13, K_O);
    memcpy(&out->party, &g_party, sizeof out->party);
    buy_shop(1, "str", 2);
    memcpy(out->log, blog, sizeof out->log);
    out->log_n = blog_n;
    for (int i = 0; i < 4; i++) {
        memcpy(out->snaps[i], bsnap[i], sizeof out->snaps[i]);
    }
    char path[PATH_LEN];
    join(path, fx.current, "STR1.INV");
    uint8_t *b = host_load_file(path, &out->inv_n);
    if (b == NULL || out->inv_n > sizeof out->inv) {
        host_free(b);
        return false;
    }
    memcpy(out->inv, b, out->inv_n);
    host_free(b);
    join(path, fx.current, "DEFAULT.PIM");
    size_t n = 0;
    b = host_load_file(path, &n);
    if (b == NULL || n != sizeof out->pim) {
        host_free(b);
        return false;
    }
    memcpy(out->pim, b, n);
    host_free(b);
    return true;
}

// EM-1 (GD:PD-85, AC-31): the empty list: "None" in 1Eh with no bar, COST "0", the title gold 0;
// the moves, the slider, ADD's box ("NO MORE IN STOCK.", the original's) and SUB change nothing;
// OK closes, buying nothing: the log that box alone, no shop_buy_cargo, STR1.INV and DEFAULT.PIM
// as they were, the party and the stream unchanged. Twice from fresh files: alike.
UTEST(buy, EM_1_empty_list)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");
    }
    for (int run = 0; run < 2; run++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "em1_%d", run);
        ASSERT_TRUE(em1_run(leaf, &em1_out[run]));
        BUY_END(0);
        EXPECT_TRUE(blog_one("box: NO MORE IN STOCK."));
        for (int i = 0; i < 4; i++) {
            ASSERT_TRUE(bsnap_taken[i]);
        }
        EXPECT_EMPTY_BOX(0, 0);
        for (int i = 1; i < 4; i++) {
            EXPECT_TRUE(box_eq(bsnap[i]));
        }
        EXPECT_TRUE(file_is_want("STR1.INV"));
        EXPECT_TRUE(pim_is());
        EXPECT_EQ(N(0), N(g_party.crew[2].gold));
        EXPECT_EQ(N(5000), N(g_party.crew[0].gold));
        EXPECT_EQ(0, memcmp(&em1_out[run].party, &g_party, sizeof g_party));
    }
    EXPECT_EQ(N(em1_out[0].log_n), N(em1_out[1].log_n));
    EXPECT_EQ(0, memcmp(em1_out[0].log, em1_out[1].log, sizeof em1_out[0].log));
    EXPECT_EQ(0, memcmp(em1_out[0].snaps, em1_out[1].snaps, sizeof em1_out[0].snaps));
    EXPECT_EQ(N(em1_out[0].inv_n), N(em1_out[1].inv_n));
    EXPECT_EQ(0, memcmp(em1_out[0].inv, em1_out[1].inv, em1_out[0].inv_n));
    EXPECT_EQ(0, memcmp(em1_out[0].pim, em1_out[1].pim, sizeof em1_out[0].pim));
}

// EM-2 (GD:PD-85): EM-1's file: gold -1, O: "MEMBER2, YOU CANNOT AFFORD TO BUY THIS.", the panel
// stays ("None", COST "0"), X closes; gold 0: ESC closes, a right release closes; nothing bought.
UTEST(buy, EM_2_empty_ends)
{
    for (int i = 0; i < 3; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "em2_%d", i);
        BUY_CASE(leaf);
        INV_ITEM lines[2] = {line_of(5, 0, 0, 0), line_of(6, 0, 0, 0)};
        ASSERT_TRUE(shop_file("STR1.INV", 1, lines, 2));
        g_party.crew[2].gold = i == 0 ? -1 : 0;
        if (i == 0) {
            bkey(1, K_O);
            bkey(2, K_ENTER);
            bsnap_at(3, 0);
            bkey(4, K_X);
        } else if (i == 1) {
            bkey(1, K_ESC);
        } else {
            bright(1);
        }
        buy_shop(1, "str", 2);
        BUY_END(0);
        if (i == 0) {
            EXPECT_TRUE(blog_one("box: MEMBER2, YOU CANNOT AFFORD TO BUY THIS."));
            EXPECT_EMPTY_BOX(0, -1);
        } else {
            EXPECT_EQ(N(0), N(blog_n));
        }
        EXPECT_TRUE(file_is_want("STR1.INV"));
        EXPECT_TRUE(pim_is());
    }
}

// EM-3 (GD:PD-85, the condition's other side): one line {7, 1}, price 9, gold 9: "ITEM7" on the bar
// in 14h, COST 9; A: marked (4); S: unmarked (SUB at current = k - 1); A, O: bought (slot 2 item
// 7, gold 0, line 0 at 0); BUY again the same week: EM-1's picture ("None", COST "0"), X.
UTEST(buy, EM_3_last_line_sold)
{
    BUY_CASE("em3");
    cat_item[7].price = 9;
    ASSERT_TRUE(cat_put());
    INV_ITEM line = line_of(7, 1, 0, 0);
    ASSERT_TRUE(shop_file("STR1.INV", 1, &line, 1));
    g_party.crew[0].gold = 9;
    bsnap_at(1, 0);
    bkey(2, K_A);
    bsnap_at(3, 1);
    bkey(4, K_S);
    bsnap_at(5, 2);
    bkey(6, K_A);
    bkey(7, K_O);
    buy_shop(1, "str", 0);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    static const char *const one[1] = {"ITEM7"};
    static const int16_t marked[1] = {1};
    EXPECT_BOX(0, 9, one, NULL, 1, 9);
    EXPECT_LIST(1, one, marked, 1, 0, 0);
    EXPECT_LIST(2, one, NULL, 1, 0, 0);
    EXPECT_EQ(N(0), N(g_party.crew[0].gold));
    ITEM it = bought_item(7, 1);
    pim_set(0, 2, &it);
    EXPECT_TRUE(pim_is());
    want_line(0, line_of(7, 0, 0, 0));
    EXPECT_TRUE(file_is_want("STR1.INV"));

    bsnap_at(1, 3);
    bkey(2, K_X);
    buy_shop(1, "str", 0);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    EXPECT_EMPTY_BOX(3, 0);
    EXPECT_TRUE(file_is_want("STR1.INV"));
}

// EM-4 (GD:PD-85's condition): 51 lines, 0-49 at 0, line 50 at 3: the empty panel ("None"), X:
// the file as it was; 50 lines, line 49 at 3: one row, ITEM50, COST 60.
UTEST(buy, EM_4_fifty_read)
{
    for (int n = 51; n >= 50; n--) {
        BUY_CASE(n == 51 ? "em4a" : "em4b");
        INV_ITEM lines[51];
        lines_of(lines, n, 0);
        lines[n - 1].count = 3;
        ASSERT_TRUE(shop_file("STR1.INV", 1, lines, n));
        bsnap_at(1, 0);
        bkey(2, K_X);
        buy_shop(1, "str", 0);
        BUY_END(0);
        if (n == 51) {
            EXPECT_EMPTY_BOX(0, 5000);
        } else {
            item_rows_make(50, 1);
            EXPECT_BOX(0, 5000, item_rows, NULL, 1, 60);
        }
        EXPECT_TRUE(file_is_want("STR1.INV"));
    }
}

// EM-5 (GD:PD-85; TA:§4.5's OK on the empty list): a cargo file of two lines at 0, gold 0, O: the
// empty panel; the file as it was. [DR-1.0.1 #274] shop_buy_cargo with 0 lines: no stub, no box,
// no DEFAULT.CRG (CP_274 §4).
UTEST(buy, EM_5_cargo_empty)
{
    BUY_CASE("em5");
    INV_ITEM lines[2] = {line_of(5, 0, 0, 0), line_of(6, 0, 0, 0)};
    ASSERT_TRUE(shop_file("WRH1.INV", 0, lines, 2));
    g_party.crew[0].gold = 0;
    bsnap_at(1, 0);
    bkey(2, K_O);
    buy_shop(1, "wrh", 0);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    EXPECT_TRUE(hold_absent());
    EXPECT_EMPTY_BOX(0, 0);
    EXPECT_TRUE(file_is_want("WRH1.INV"));
}

// ============================================================================== BI: the purchase

// Member m's slots 0 to n - 1 filled, the rest empty, in pim_b; written.
static bool pim_fill(int m, int n)
{
    for (int s = 0; s < PIM_SLOTS; s++) {
        if (s < n) {
            ITEM it = pim_own(m, s);
            pim_set(m, s, &it);
        } else {
            pim_clear(m, s);
        }
    }
    return pim_put();
}

static void buy_items(int16_t *ids, uint8_t *counts, int32_t *prices, int16_t member, int16_t lines)
{
    bprepare();
    shop_buy_items(ids, counts, prices, member, lines);
    bdone();
}

// BI-1 (F-12): member 4, slots 0-4 and 6 full: ids 7 and 9, counts 2 and 3, prices 5 and 11: slot
// 5 item 7 x 2, slot 7 item 9 x 3, flags bit 0; gold - 43; the other members' blocks as they were.
UTEST(buy, BI_1_slots)
{
    ASSERT_TRUE(buy_plain("bi1"));
    ASSERT_TRUE(pim_fill(4, 5));
    ITEM own = pim_own(4, 6);
    pim_set(4, 6, &own);
    ASSERT_TRUE(pim_put());
    int16_t ids[2] = {7, 9};
    uint8_t counts[2] = {2, 3};
    int32_t prices[2] = {5, 11};
    buy_items(ids, counts, prices, 4, 2);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    ITEM a = bought_item(7, 2);
    ITEM b = bought_item(9, 3);
    EXPECT_EQ(N(1), N(a.flags & 1u));
    pim_set(4, 5, &a);
    pim_set(4, 7, &b);
    EXPECT_TRUE(pim_is());
    EXPECT_EQ(N(5004 - 43), N(g_party.crew[4].gold));
    EXPECT_EQ(N(5003), N(g_party.crew[3].gold));
    EXPECT_EQ(N(2), N(counts[0]));
    EXPECT_EQ(N(3), N(counts[1]));
}

// BI-2 (F-12; GD:RL-1, one stack in a byte): quantity x count 15 x 18, 10 x 13, 127 x 1, 1 x 128:
// 14, -126, 127, -128.
UTEST(buy, BI_2_stack_byte)
{
    ASSERT_TRUE(buy_plain("bi2"));
    static const int8_t q[4] = {15, 10, 127, 1};
    static const int8_t want[4] = {14, -126, 127, -128};
    int16_t ids[4] = {11, 12, 13, 14};
    uint8_t counts[4] = {18, 13, 1, 128};
    int32_t prices[4] = {0, 0, 0, 0};
    for (int i = 0; i < 4; i++) {
        cat_item[11 + i].quantity = q[i];
    }
    ASSERT_TRUE(cat_put());
    buy_items(ids, counts, prices, 0, 4);
    BUY_END(0);
    for (int i = 0; i < 4; i++) {
        ITEM it = bought_item(11 + i, counts[i]);
        EXPECT_EQ(N(want[i]), N(it.quantity));
        pim_set(0, 2 + i, &it);
    }
    EXPECT_TRUE(pim_is());
    EXPECT_EQ(N(5000), N(g_party.crew[0].gold));
}

// BI-3 (F-12): one free slot, three lines: the first bought; one box "MEMBER4, YOU CANNOT CARRY
// ANYTHING ELSE."; counts[1] and counts[2] 0; the gold for the first only.
UTEST(buy, BI_3_full_after_one)
{
    ASSERT_TRUE(buy_plain("bi3"));
    ASSERT_TRUE(pim_fill(4, 15));
    int16_t ids[3] = {1, 2, 3};
    uint8_t counts[3] = {1, 2, 3};
    int32_t prices[3] = {5, 6, 7};
    bkey(1, K_ENTER);
    buy_items(ids, counts, prices, 4, 3);
    BUY_END(0);
    EXPECT_TRUE(blog_one("box: MEMBER4, YOU CANNOT CARRY ANYTHING ELSE."));
    EXPECT_EQ(N(1), N(counts[0]));
    EXPECT_EQ(N(0), N(counts[1]));
    EXPECT_EQ(N(0), N(counts[2]));
    ITEM it = bought_item(1, 1);
    pim_set(4, 15, &it);
    EXPECT_TRUE(pim_is());
    EXPECT_EQ(N(5004 - 5), N(g_party.crew[4].gold));
}

// BI-4 (F-12): 16 full: the box on line 0, every count 0; 15 full, then a 0-count line and two:
// the 0-count line takes no slot, the first of the two slot 15, the second the box.
UTEST(buy, BI_4_full)
{
    ASSERT_TRUE(buy_plain("bi4a"));
    ASSERT_TRUE(pim_fill(4, 16));
    int16_t ids[3] = {1, 2, 3};
    uint8_t counts[2] = {1, 2};
    int32_t prices[3] = {5, 6, 7};
    bkey(1, K_ENTER);
    buy_items(ids, counts, prices, 4, 2);
    BUY_END(0);
    EXPECT_TRUE(blog_one("box: MEMBER4, YOU CANNOT CARRY ANYTHING ELSE."));
    EXPECT_EQ(N(0), N(counts[0]));
    EXPECT_EQ(N(0), N(counts[1]));
    EXPECT_TRUE(pim_is());
    EXPECT_EQ(N(5004), N(g_party.crew[4].gold));

    ASSERT_TRUE(buy_plain("bi4b"));
    ASSERT_TRUE(pim_fill(4, 15));
    uint8_t counts3[3] = {0, 1, 1};
    bkey(1, K_ENTER);
    buy_items(ids, counts3, prices, 4, 3);
    BUY_END(0);
    EXPECT_TRUE(blog_one("box: MEMBER4, YOU CANNOT CARRY ANYTHING ELSE."));
    EXPECT_EQ(N(0), N(counts3[0]));
    EXPECT_EQ(N(1), N(counts3[1]));
    EXPECT_EQ(N(0), N(counts3[2]));
    ITEM it = bought_item(2, 1);
    pim_set(4, 15, &it);
    EXPECT_TRUE(pim_is());
    EXPECT_EQ(N(5004 - 6), N(g_party.crew[4].gold));
}

// BI-5 (F-12): member 0, lines 0 and -1: nothing bought, DEFAULT.PIM as it was, the block freed.
UTEST(buy, BI_5_no_lines)
{
    ASSERT_TRUE(buy_plain("bi5"));
    int16_t ids[1] = {1};
    uint8_t counts[1] = {1};
    int32_t prices[1] = {5};
    for (int16_t lines = 0; lines >= -1; lines--) {
        buy_items(ids, counts, prices, 0, lines);
        BUY_END(0);
        EXPECT_EQ(N(0), N(blog_n));
        EXPECT_TRUE(pim_is());
        EXPECT_EQ(N(5000), N(g_party.crew[0].gold));
    }
}

// BI-6 (F-12): member 9 with no item, gold -2,147,483,648, price 1 x 1: gold 2,147,483,647 (the
// wrap), slot 0 filled.
UTEST(buy, BI_6_gold_wraps)
{
    ASSERT_TRUE(buy_plain("bi6"));
    ASSERT_TRUE(pim_fill(9, 0));
    g_party.crew[9].gold = INT32_MIN;
    int16_t ids[1] = {3};
    uint8_t counts[1] = {1};
    int32_t prices[1] = {1};
    buy_items(ids, counts, prices, 9, 1);
    BUY_END(0);
    EXPECT_EQ(N(INT32_MAX), N(g_party.crew[9].gold));
    ITEM it = bought_item(3, 1);
    pim_set(9, 0, &it);
    EXPECT_TRUE(pim_is());
}

// [DR-1.0.1 #274] ============================================================ CB: the cargo
// purchase

static void buy_cargo(int16_t *ids, uint8_t *kinds, uint8_t *counts, int32_t *prices,
                      int16_t member, int16_t lines)
{
    bprepare();
    shop_buy_cargo(ids, kinds, counts, prices, member, lines);
    bdone();
}

// The slot's x and y as ship_slot_template_read draws them from a copy of r: r100 below 50 gives
// r15, else -r15, x then y.
static void xy_model(BorlandRand r, int16_t *x, int16_t *y)
{
    *x = (int16_t)(scaled(&r, 100) < 50 ? scaled(&r, 15) : -scaled(&r, 15));
    *y = (int16_t)(scaled(&r, 100) < 50 ? scaled(&r, 15) : -scaled(&r, 15));
}

// SHIPW.SWD record i with the model's x and y on r.
static SHIP_SLOT slot_want(int i, BorlandRand r)
{
    SHIP_SLOT s = swd_rec(i);
    xy_model(r, &s.x, &s.y);
    return s;
}

// item_read's record of a ship weapon installed: fired -10, flags bit 6, ac_magic its durability.
static ITEM weapon_want(int item)
{
    ITEM it = cat_item[item];
    it.fired_min = -10;
    it.fired_sec = -10;
    it.flags |= 0x40u;
    it.ac_magic = (int8_t)((int)it.durability - (it.durability >= 0x80u ? 256 : 0));
    return it;
}

static bool item_same(const ITEM *want, const ITEM *got)
{
    uint8_t a[ITEM_SIZE], b[ITEM_SIZE];
    world_item_write(want, a);
    world_item_write(got, b);
    for (int i = 0; i < ITEM_SIZE; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "ITEM byte +%Xh is %02X, expected %02X\n", i, b[i], a[i]);
            return false;
        }
    }
    return true;
}

static bool slot_same(const SHIP_SLOT *want, const SHIP_SLOT *got)
{
    uint8_t a[SHIP_SLOT_SIZE], b[SHIP_SLOT_SIZE];
    world_ship_slot_write(want, a);
    world_ship_slot_write(got, b);
    for (int i = 0; i < SHIP_SLOT_SIZE; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "SHIP_SLOT byte +%Xh is %02X, expected %02X\n", i, b[i], a[i]);
            return false;
        }
    }
    return true;
}

static bool ship_same(const SHIP *want, const SHIP *got)
{
    uint8_t a[SHIP_SIZE], b[SHIP_SIZE];
    world_ship_write(want, a);
    world_ship_write(got, b);
    for (int i = 0; i < SHIP_SIZE; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "SHIP byte +%Xh is %02X, expected %02X\n", i, b[i], a[i]);
            return false;
        }
    }
    if (want->weapons_items != got->weapons_items) {
        fprintf(stderr, "SHIP weapons_items differs\n");
        return false;
    }
    return true;
}

// ship_hull_replace's ship: rec at full hull, maneuver_base its maneuver, old's name up to and with
// its NUL over the record's, old's helm, crew, slots, party, cargo_load, weapons, weapons_items.
static SHIP hull_want(const SHIP *old, const SHIP *rec)
{
    SHIP s = *rec;
    s.hull = s.hull_max;
    s.maneuver_base = s.maneuver;
    const char *nul = memchr(old->name, '\0', sizeof old->name);
    size_t len = nul != NULL ? (size_t)(nul - old->name) + 1u : sizeof old->name;
    memcpy(s.name, old->name, len);
    s.helm = old->helm;
    s.crew = old->crew;
    memcpy(s.slots, old->slots, sizeof s.slots);
    s.party = old->party;
    s.cargo_load = old->cargo_load;
    s.weapons = old->weapons;
    s.weapons_items = old->weapons_items;
    return s;
}

// g_ship_offsets and g_ship_yoffsets as the files' record t (t past the files: zero).
static bool offsets_are(int t)
{
    bool ok = true;
    for (int b = 0; b < 16; b++) {
        int j = t * OFF_REC + 2 * b;
        int8_t dx = t < SHI_N ? (int8_t)((int)off_byte(j) - (off_byte(j) >= 0x80u ? 256 : 0)) : 0;
        int8_t dy =
            t < SHI_N ? (int8_t)((int)off_byte(j + 1) - (off_byte(j + 1) >= 0x80u ? 256 : 0)) : 0;
        int y = t * YOFF_REC + b;
        int8_t yo = t < SHI_N ? (int8_t)((int)yoff_byte(y) - (yoff_byte(y) >= 0x80u ? 256 : 0)) : 0;
        ok = ok && g_ship_offsets[b].dx == dx && g_ship_offsets[b].dy == dy &&
             g_ship_yoffsets[b] == yo;
    }
    if (!ok) {
        fprintf(stderr, "the offsets are not record %d's\n", t);
    }
    return ok;
}

// What a rule function must leave: g_world and g_party as before.
static World w_before;
static PARTY p_before;

static void globals_snap(void)
{
    memcpy(&w_before, &g_world, sizeof w_before);
    memcpy(&p_before, &g_party, sizeof p_before);
}

static bool globals_kept(void)
{
    bool ok = memcmp(&w_before, &g_world, sizeof w_before) == 0 &&
              memcmp(&p_before, &g_party, sizeof p_before) == 0;
    if (!ok) {
        fprintf(stderr, "g_world or g_party changed\n");
    }
    return ok;
}

// CB-1 (F-1, F-2): goods 1 (amount 4000, price 101) x 2 and crated 2 (3000, 102) x 3, member 4:
// DEFAULT.CRG created with record 1 at 8000 and record 2 at 9000; the gold less 508; no box.
UTEST(buy, CB_1_goods_and_crated)
{
    ASSERT_TRUE(buy_plain("cb1"));
    ASSERT_TRUE(cargo_setup());
    cat_cargo[2].amount = 3000;
    ASSERT_TRUE(cat_put());
    ASSERT_TRUE(hold_absent());
    int16_t ids[2] = {1, 2};
    uint8_t kinds[2] = {1, 2};
    uint8_t counts[2] = {2, 3};
    int32_t prices[2] = {101, 102};
    buy_cargo(ids, kinds, counts, prices, 4, 2);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    CARGO want[2] = {crg(1, 8000), crg(2, 9000)};
    EXPECT_TRUE(hold_is(2, 0, want, 2));
    EXPECT_EQ(N(5004 - 508), N(g_party.crew[4].gold));
    EXPECT_EQ(N(5003), N(g_party.crew[3].gold));
    EXPECT_EQ(N(2), N(counts[0]));
    EXPECT_EQ(N(3), N(counts[1]));
}

// CB-2 (F-1; GD §13's wrapped weight): a good of 4000 x 16, x 17 and x 255: 64000, 2464, 36960.
UTEST(buy, CB_2_weight_wraps)
{
    ASSERT_TRUE(buy_plain("cb2"));
    ASSERT_TRUE(cargo_setup());
    int16_t ids[3] = {1, 1, 1};
    uint8_t kinds[3] = {1, 1, 1};
    uint8_t counts[3] = {16, 17, 255};
    int32_t prices[3] = {0, 0, 0};
    buy_cargo(ids, kinds, counts, prices, 0, 3);
    BUY_END(0);
    CARGO want[3] = {crg(1, 64000), crg(1, 2464), crg(1, 36960)};
    EXPECT_TRUE(hold_is(3, 0, want, 3));
    EXPECT_EQ(N(5000), N(g_party.crew[0].gold));
}

// CB-3 (F-2): price 1,000,000,000 x 3: the gold less the 32-bit product, wrapping.
UTEST(buy, CB_3_price_wraps)
{
    ASSERT_TRUE(buy_plain("cb3"));
    ASSERT_TRUE(cargo_setup());
    int16_t ids[1] = {1};
    uint8_t kinds[1] = {1};
    uint8_t counts[1] = {3};
    int32_t prices[1] = {1000000000};
    buy_cargo(ids, kinds, counts, prices, 0, 1);
    BUY_END(0);
    EXPECT_EQ(N(5000LL + 1294967296LL), N(g_party.crew[0].gold));
}

// CB-4 (GD:PD-50, AC-32; C-6): no helm: each of records 41-45 x 1 sets the helm to its id 3, 4, 11,
// 10, 12 (not its item 181-185), the speed 4, 6, 4, 2, 5 at level 12, reverse 2; no record, no
// box, no draw. Record 42 x 2: paid twice, one helm.
UTEST(buy, CB_4_helm_type)
{
    ASSERT_TRUE(buy_plain("cb4"));
    ASSERT_TRUE(cargo_setup());
    static const uint8_t speeds[5] = {4, 6, 4, 2, 5};
    SHIP *ship = &g_world.game.ship;
    int64_t gold = 5000;
    for (int k = 0; k < 5; k++) {
        ship->helm = 0;
        ship->speed = 77;
        g_world.dgroup.reverse_speed_max = 99;
        int16_t ids[1] = {(int16_t)(HELM_REC + k)};
        uint8_t kinds[1] = {3};
        uint8_t counts[1] = {1};
        int32_t prices[1] = {7};
        buy_cargo(ids, kinds, counts, prices, 0, 1);
        BUY_END(0);
        gold -= 7;
        EXPECT_EQ(N(helm_ids[k]), N(ship->helm));
        EXPECT_EQ(N(speeds[k]), N(ship->speed));
        EXPECT_EQ(N(2), N(g_world.dgroup.reverse_speed_max));
        EXPECT_EQ(N(gold), N(g_party.crew[0].gold));
        EXPECT_EQ(N(0), N(blog_n));
    }
    ship->helm = 0;
    int16_t ids[1] = {HELM_REC + 1};
    uint8_t kinds[1] = {3};
    uint8_t counts[1] = {2};
    int32_t prices[1] = {7};
    buy_cargo(ids, kinds, counts, prices, 0, 1);
    BUY_END(0);
    EXPECT_EQ(N(4), N(ship->helm));
    EXPECT_EQ(N(gold - 14), N(g_party.crew[0].gold));
    EXPECT_EQ(N(0), N(blog_n));
    EXPECT_TRUE(hold_absent());
}

// CB-5 (F-2): EASY: helm 10 (speed 2) and helm 3 at level 21 (7) give 8, at level 27 9; reverse 2.
// Difficulty 1: helm 3 at levels 3, 6, 9: speeds 1, 2, 3, reverse 1, 2, 2.
UTEST(buy, CB_5_easy_and_reverse)
{
    ASSERT_TRUE(buy_plain("cb5"));
    ASSERT_TRUE(cargo_setup());
    static const struct {
        int16_t difficulty;
        int rec;
        uint8_t level;
        uint8_t speed;
        int16_t reverse;
    } rows[6] = {{0, HELM_REC + 3, 12, 8, 2}, {0, HELM_REC, 21, 8, 2}, {0, HELM_REC, 27, 9, 2},
                 {1, HELM_REC, 3, 1, 1},      {1, HELM_REC, 6, 2, 2},  {1, HELM_REC, 9, 3, 2}};
    SHIP *ship = &g_world.game.ship;
    for (int i = 0; i < 6; i++) {
        g_prefs.difficulty = rows[i].difficulty;
        g_party.position_level[HELMSMAN] = rows[i].level;
        ship->helm = 0;
        g_world.dgroup.reverse_speed_max = 99;
        int16_t ids[1] = {(int16_t)rows[i].rec};
        uint8_t kinds[1] = {3};
        uint8_t counts[1] = {1};
        int32_t prices[1] = {0};
        buy_cargo(ids, kinds, counts, prices, 0, 1);
        BUY_END(0);
        EXPECT_EQ(N(rows[i].speed), N(ship->speed));
        EXPECT_EQ(N(rows[i].reverse), N(g_world.dgroup.reverse_speed_max));
    }
}

// CB-6 (F-2; GD §13: the second helm paid and lost): helm 3 installed, record 42 x 2: the helm
// stays, record 42 in the hold at 8000, "PUTTING NEW HELM IN CARGO HOLD.", paid twice.
UTEST(buy, CB_6_helm_to_hold)
{
    ASSERT_TRUE(buy_plain("cb6"));
    ASSERT_TRUE(cargo_setup());
    SHIP *ship = &g_world.game.ship;
    ship->speed = 77;
    g_world.dgroup.reverse_speed_max = 99;
    int16_t ids[1] = {HELM_REC + 1};
    uint8_t kinds[1] = {3};
    uint8_t counts[1] = {2};
    int32_t prices[1] = {7};
    bkey(1, K_ENTER);
    buy_cargo(ids, kinds, counts, prices, 0, 1);
    BUY_END(0);
    EXPECT_TRUE(blog_one("box: PUTTING NEW HELM IN CARGO HOLD."));
    EXPECT_EQ(N(3), N(ship->helm));
    EXPECT_EQ(N(77), N(ship->speed));
    EXPECT_EQ(N(99), N(g_world.dgroup.reverse_speed_max));
    CARGO want = crg(HELM_REC + 1, 8000);
    EXPECT_TRUE(hold_is(1, 0, &want, 1));
    EXPECT_EQ(N(5000 - 14), N(g_party.crew[0].gold));
}

// CB-7 (F-2, F-3; GD:PD-49): slots 0-2 and 5-9 filled, 3 and 4 empty: record 59 x 3: slot 3 gets
// SHIPW.SWD record 9 with the drawn x and y, weapons[3] item 59; slot 4 stays empty; paid once; no
// record; 4 draws; weapon_count 1, gunners 20, spare crew 0; counts {3}.
UTEST(buy, CB_7_weapon_first_empty)
{
    ASSERT_TRUE(buy_plain("cb7"));
    ASSERT_TRUE(cargo_setup());
    slots_empty_last(0);
    SHIP *ship = &g_world.game.ship;
    memset(&ship->slots[3], 0, sizeof ship->slots[3]);
    memset(&ship->slots[4], 0, sizeof ship->slots[4]);
    int16_t ids[1] = {59};
    uint8_t kinds[1] = {4};
    uint8_t counts[1] = {3};
    int32_t prices[1] = {9};
    BorlandRand r = {G_SEED};
    SHIP_SLOT want = slot_want(9, r);
    buy_cargo(ids, kinds, counts, prices, 0, 1);
    BUY_END(4);
    EXPECT_EQ(N(0), N(blog_n));
    EXPECT_TRUE(slot_same(&want, &ship->slots[3]));
    EXPECT_EQ(N(0), N(ship->slots[4].item));
    EXPECT_EQ(N(902), N(ship->slots[2].item));
    ITEM wi = weapon_want(59);
    EXPECT_TRUE(item_same(&wi, &g_world.game.weapons[3]));
    EXPECT_EQ(N(1), N(g_world.game.weapon_count));
    EXPECT_EQ(N(20), N(g_party.gunners));
    EXPECT_EQ(N(0), N(g_party.spare_crew));
    EXPECT_EQ(N(5000 - 9), N(g_party.crew[0].gold));
    EXPECT_EQ(N(3), N(counts[0]));
    EXPECT_TRUE(hold_absent());
}

// CB-8 (F-2): slots 0-8 filled: record 50 x 1 takes slot 9 (the last); then, all ten filled,
// record 52 x 2: into the hold at 32000, "PUTTING NEW SHIP WEAPON IN CARGO HOLD.", paid once.
UTEST(buy, CB_8_weapon_last_and_none)
{
    ASSERT_TRUE(buy_plain("cb8"));
    ASSERT_TRUE(cargo_setup());
    slots_empty_last(1);
    SHIP *ship = &g_world.game.ship;
    int16_t ids[1] = {50};
    uint8_t kinds[1] = {4};
    uint8_t counts[1] = {1};
    int32_t prices[1] = {11};
    BorlandRand r = {G_SEED};
    SHIP_SLOT want = slot_want(0, r);
    buy_cargo(ids, kinds, counts, prices, 0, 1);
    BUY_END(4);
    EXPECT_EQ(N(0), N(blog_n));
    EXPECT_TRUE(slot_same(&want, &ship->slots[9]));
    EXPECT_TRUE(hold_absent());

    ids[0] = 52;
    counts[0] = 2;
    prices[0] = 13;
    bkey(1, K_ENTER);
    buy_cargo(ids, kinds, counts, prices, 0, 1);
    BUY_END(4);
    EXPECT_TRUE(blog_one("box: PUTTING NEW SHIP WEAPON IN CARGO HOLD."));
    EXPECT_TRUE(slot_same(&want, &ship->slots[9]));
    CARGO hold = crg(52, 32000);
    EXPECT_TRUE(hold_is(1, 0, &hold, 1));
    EXPECT_EQ(N(5000 - 11 - 13), N(g_party.crew[0].gold));
}

// CB-9 (F-2, F-5): our hull sold (type FFh): hull 34 (id 4) x 2: the ship SHIPS.SHI record 5 by
// HL-1's rule, paid once; difficulty 1: speed 4 by the kept helm, maneuver the record's 4; EASY:
// speed 8, maneuver 0; reverse 2; no draw.
UTEST(buy, CB_9_hull)
{
    for (int easy = 0; easy < 2; easy++) {
        ASSERT_TRUE(buy_plain(easy == 0 ? "cb9a" : "cb9b"));
        ASSERT_TRUE(cargo_setup());
        g_prefs.difficulty = easy == 0 ? 1 : 0;
        SHIP *ship = &g_world.game.ship;
        ship->type = 0xFF;
        ship->crew = 33;
        ship->weapons = 0x12345678u;
        slots_empty_last(4);
        SHIP old = *ship;
        int16_t ids[1] = {HULL_REC + 4};
        uint8_t kinds[1] = {5};
        uint8_t counts[1] = {2};
        int32_t prices[1] = {500};
        SHIP rec = shi_rec(5);
        SHIP want = hull_want(&old, &rec);
        want.speed = easy == 0 ? 4 : 8;
        want.maneuver = easy == 0 ? 4 : 0;
        buy_cargo(ids, kinds, counts, prices, 0, 1);
        BUY_END(0);
        EXPECT_EQ(N(0), N(blog_n));
        EXPECT_TRUE(ship_same(&want, ship));
        EXPECT_EQ(N(5), N(ship->type));
        EXPECT_EQ(N(45), N(ship->hull));
        EXPECT_EQ(N(2), N(g_world.dgroup.reverse_speed_max));
        EXPECT_TRUE(offsets_are(5));
        EXPECT_EQ(N(5000 - 500), N(g_party.crew[0].gold));
        EXPECT_TRUE(hold_absent());
    }
}

// CB-10 (F-2; GD §13): type 1, then FEh: hull 34 x 1: "MUST SELL OLD HULL FIRST", unpaid, the ship
// as it was.
UTEST(buy, CB_10_hull_not_sold)
{
    ASSERT_TRUE(buy_plain("cb10"));
    ASSERT_TRUE(cargo_setup());
    SHIP *ship = &g_world.game.ship;
    static const uint8_t types[2] = {1, 0xFE};
    for (int i = 0; i < 2; i++) {
        ship->type = types[i];
        SHIP old = *ship;
        int16_t ids[1] = {HULL_REC + 4};
        uint8_t kinds[1] = {5};
        uint8_t counts[1] = {1};
        int32_t prices[1] = {500};
        bkey(1, K_ENTER);
        buy_cargo(ids, kinds, counts, prices, 0, 1);
        BUY_END(0);
        EXPECT_TRUE(blog_one("box: MUST SELL OLD HULL FIRST"));
        EXPECT_TRUE(ship_same(&old, ship));
        EXPECT_EQ(N(5000), N(g_party.crew[0].gold));
    }
}

// CB-11 (F-2): kinds 0 and 6 (records of kind 1) x 1: nothing, unpaid, no box, no record.
UTEST(buy, CB_11_other_kinds)
{
    ASSERT_TRUE(buy_plain("cb11"));
    ASSERT_TRUE(cargo_setup());
    int16_t ids[2] = {1, 1};
    uint8_t kinds[2] = {0, 6};
    uint8_t counts[2] = {1, 1};
    int32_t prices[2] = {5, 5};
    buy_cargo(ids, kinds, counts, prices, 0, 2);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    EXPECT_TRUE(hold_absent());
    EXPECT_EQ(N(5000), N(g_party.crew[0].gold));
}

// CB-12 (F-1): lines {count 0 goods 1, count 1 crated 2}: record 2 alone; lines 0 and -1 with a
// hold of 8000 + 4000: nothing but cargo_load 3 (ship_cargo_space_free's call).
UTEST(buy, CB_12_lines_and_counts)
{
    ASSERT_TRUE(buy_plain("cb12"));
    ASSERT_TRUE(cargo_setup());
    int16_t ids[2] = {1, 2};
    uint8_t kinds[2] = {1, 2};
    uint8_t counts[2] = {0, 1};
    int32_t prices[2] = {5, 6};
    buy_cargo(ids, kinds, counts, prices, 0, 2);
    BUY_END(0);
    CARGO want = crg(2, 4000);
    EXPECT_TRUE(hold_is(1, 0, &want, 1));
    EXPECT_EQ(N(5000 - 6), N(g_party.crew[0].gold));

    ASSERT_TRUE(buy_plain("cb12b"));
    ASSERT_TRUE(cargo_setup());
    static const uint16_t amounts[2] = {8000, 4000};
    ASSERT_TRUE(hold_put_amounts(amounts, 2));
    counts[0] = 1;
    for (int16_t lines = 0; lines >= -1; lines--) {
        g_world.game.ship.cargo_load = 0;
        buy_cargo(ids, kinds, counts, prices, 0, lines);
        BUY_END(0);
        EXPECT_EQ(N(3), N(g_world.game.ship.cargo_load));
        EXPECT_EQ(N(0), N(blog_n));
        EXPECT_TRUE(hold_check(2, 2, 0, NULL, 0));
        EXPECT_EQ(N(5000), N(g_party.crew[0].gold));
    }
}

// CB-13 (F-6 (d); the kept record): id 60, past CARGO.CRG, x 1: a zeroed record into the hold; then
// id 5 x 2 and id 61 x 3: record 5 at 8000, then record 5 again at 24000 (the record kept, its
// amount weighed again).
UTEST(buy, CB_13_kept_record)
{
    ASSERT_TRUE(buy_plain("cb13"));
    ASSERT_TRUE(cargo_setup());
    int16_t ids[2] = {60, 0};
    uint8_t kinds[2] = {1, 1};
    uint8_t counts[2] = {1, 0};
    int32_t prices[2] = {1, 1};
    buy_cargo(ids, kinds, counts, prices, 0, 1);
    BUY_END(0);
    CARGO want[3];
    memset(&want[0], 0, sizeof want[0]);
    EXPECT_TRUE(hold_is(1, 0, want, 1));
    ids[0] = 5;
    ids[1] = 61;
    counts[0] = 2;
    counts[1] = 3;
    buy_cargo(ids, kinds, counts, prices, 0, 2);
    BUY_END(0);
    want[1] = crg(5, 8000);
    want[2] = crg(5, 24000);
    EXPECT_TRUE(hold_is(3, 0, want, 3));
    EXPECT_EQ(N(5000 - 1 - 2 - 3), N(g_party.crew[0].gold));
}

// CB-14 (F-6 (c)): member 9 pays; member 10 with a kind-0 line and a refused hull pays nothing and
// meets no fatal.
UTEST(buy, CB_14_members)
{
    ASSERT_TRUE(buy_plain("cb14"));
    ASSERT_TRUE(cargo_setup());
    int16_t ids[2] = {1, HULL_REC + 4};
    uint8_t kinds[2] = {1, 5};
    uint8_t counts[2] = {1, 0};
    int32_t prices[2] = {77, 5};
    buy_cargo(ids, kinds, counts, prices, 9, 1);
    BUY_END(0);
    EXPECT_EQ(N(5009 - 77), N(g_party.crew[9].gold));
    kinds[0] = 0;
    counts[1] = 1;
    bkey(1, K_ENTER);
    buy_cargo(ids, kinds, counts, prices, 10, 2);
    BUY_END(0);
    EXPECT_TRUE(blog_one("box: MUST SELL OLD HULL FIRST"));
    for (int m = 0; m < 9; m++) {
        EXPECT_EQ(N(5000 + m), N(g_party.crew[m].gold));
    }
    EXPECT_EQ(N(5009 - 77), N(g_party.crew[9].gold));
}

// CB-15 (GD §13: the hold unchecked): cargo_capacity 1 and a hold of three 4000s: goods x 2 go in,
// no box.
UTEST(buy, CB_15_hold_unchecked)
{
    ASSERT_TRUE(buy_plain("cb15"));
    ASSERT_TRUE(cargo_setup());
    g_world.game.ship.cargo_capacity = 1;
    static const uint16_t amounts[3] = {4000, 4000, 4000};
    ASSERT_TRUE(hold_put_amounts(amounts, 3));
    int16_t ids[1] = {1};
    uint8_t kinds[1] = {1};
    uint8_t counts[1] = {2};
    int32_t prices[1] = {5};
    buy_cargo(ids, kinds, counts, prices, 0, 1);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    CARGO want = crg(1, 8000);
    EXPECT_TRUE(hold_check(4, 4, 0, &want, 1));
    EXPECT_EQ(N(5000 - 10), N(g_party.crew[0].gold));
}

// ============================================================================== RF: GD:PD-82

// RF's middle line X: its record and kind, the helm and type it meets, whether it goes through.
typedef struct RfX {
    int16_t id;
    uint8_t kind;
    uint8_t helm;
    uint8_t type;
    bool delivered;
} RfX;
static const RfX rf_x[6] = {{2, 2, 3, 1, false},           {HELM_REC + 1, 3, 3, 1, false},
                            {HELM_REC + 1, 3, 0, 1, true}, {51, 4, 3, 1, false},
                            {51, 4, 3, 1, true},           {HULL_REC + 4, 5, 3, 0xFF, true}};

// RF-1-6 (full false) and RF-7-12 (full true), X = rf_x[v] (GD:PD-82, AC-32; TA:§4.5, AD-6): a hold
// of 32,766 lines with {goods 1, X, goods 3} x 1, or of 32,767 with {weapon 50 into an empty slot,
// X, goods 3}: line 0 goes through; a refused X (crated, a helm to the hold, a weapon with no empty
// slot) shows "OUT OF CARGO SPACE." once and zeroes its count and the next; a delivered X (a helm
// installed, a weapon installed, a hull) is paid and the box comes at line 2. Then the hold is
// 32,767 lines (RF-1-6: record 1 last) or as it was, byte for byte.
static void rf_case(int *utest_result, int v, bool full)
{
    const RfX *x = &rf_x[v];
    char leaf[16];
    snprintf(leaf, sizeof leaf, "rf%d", full ? v + 7 : v + 1);
    ASSERT_TRUE(buy_plain(leaf));
    ASSERT_TRUE(cargo_setup());
    int most = full ? HOLD_MOST : HOLD_MOST - 1;
    ASSERT_TRUE(hold_put((uint16_t)most, most));
    int empties = v == 3 ? (full ? 1 : 0) : v == 4 ? (full ? 2 : 1) : 1;
    slots_empty_last(empties);
    SHIP *ship = &g_world.game.ship;
    ship->helm = x->helm;
    ship->type = x->type;
    int16_t ids[3] = {(int16_t)(full ? 50 : 1), x->id, 3};
    uint8_t kinds[3] = {(uint8_t)(full ? 4 : 1), x->kind, 1};
    uint8_t counts[3] = {1, 1, 1};
    int32_t prices[3] = {full ? 150 : 101, 50, 103};
    bkey(1, K_ENTER);
    buy_cargo(ids, kinds, counts, prices, 0, 3);
    BUY_END((full ? 4 : 0) + (v == 4 ? 4 : 0));
    EXPECT_TRUE(blog_one("box: OUT OF CARGO SPACE."));
    EXPECT_EQ(N(1), N(counts[0]));
    EXPECT_EQ(N(x->delivered ? 1 : 0), N(counts[1]));
    EXPECT_EQ(N(0), N(counts[2]));
    EXPECT_EQ(N(5000 - prices[0] - (x->delivered ? prices[1] : 0)), N(g_party.crew[0].gold));
    if (full) {
        EXPECT_TRUE(hold_is(HOLD_MOST, HOLD_MOST, NULL, 0));
        EXPECT_EQ(N(50), N(ship->slots[10 - empties].item));
    } else {
        CARGO one = crg(1, 4000);
        EXPECT_TRUE(hold_is(HOLD_MOST, HOLD_MOST - 1, &one, 1));
    }
    EXPECT_EQ(N(v == 2 ? 4 : x->helm), N(ship->helm));
    EXPECT_EQ(N(v == 4 ? 51 : full ? 50 : v == 3 ? 909 : 0), N(ship->slots[9].item));
    EXPECT_EQ(N(v == 5 ? 5 : x->type), N(ship->type));
}

UTEST(buy, RF_1_6_hold_32766)
{
    for (int v = 0; v < 6; v++) {
        rf_case(utest_result, v, false);
    }
}

UTEST(buy, RF_7_12_hold_32767)
{
    for (int v = 0; v < 6; v++) {
        rf_case(utest_result, v, true);
    }
}

// RF-13 (C4's stop, C-5): a hull record (kind 5) passed as kind 1, x 2: no test (no weight); at
// 32,767 lines no box, paid x 2, DEFAULT.CRG unchanged; at 32,766 appended at its own amount.
UTEST(buy, RF_13_c4_stop)
{
    for (int full = 1; full >= 0; full--) {
        ASSERT_TRUE(buy_plain(full ? "rf13a" : "rf13b"));
        ASSERT_TRUE(cargo_setup());
        int most = full ? HOLD_MOST : HOLD_MOST - 1;
        ASSERT_TRUE(hold_put((uint16_t)most, most));
        int16_t ids[1] = {HULL_REC + 4};
        uint8_t kinds[1] = {1};
        uint8_t counts[1] = {2};
        int32_t prices[1] = {9};
        buy_cargo(ids, kinds, counts, prices, 0, 1);
        BUY_END(0);
        EXPECT_EQ(N(0), N(blog_n));
        EXPECT_EQ(N(5000 - 18), N(g_party.crew[0].gold));
        if (full) {
            EXPECT_TRUE(hold_is(HOLD_MOST, HOLD_MOST, NULL, 0));
        } else {
            CARGO one = crg(HULL_REC + 4, 4000);
            EXPECT_TRUE(hold_is(HOLD_MOST, HOLD_MOST - 1, &one, 1));
        }
    }
}

// HC-1 (D-2: space_hold_count through the refusal): DEFAULT.CRG none, of 0 bytes, of one byte FFh,
// of the words 7FFFh, 7FFEh, 8000h, FFFFh and of 3 with 3 records: only 7FFFh refuses a goods line
// (the box, its count 0, unpaid); every other one lets it through.
UTEST(buy, HC_1_hold_count)
{
    static const struct {
        int bytes; // -1: no file
        uint16_t word;
        int records;
    } rows[8] = {{-1, 0, 0},     {0, 0, 0},      {1, 0xFF, 0},   {2, 0x7FFF, 0},
                 {2, 0x7FFE, 0}, {2, 0x8000, 0}, {2, 0xFFFF, 0}, {2, 3, 3}};
    for (int i = 0; i < 8; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "hc1_%d", i);
        ASSERT_TRUE(buy_plain(leaf));
        ASSERT_TRUE(cargo_setup());
        if (rows[i].bytes == 1) {
            uint8_t one = 0xFF;
            ASSERT_TRUE(put(fx.current, "DEFAULT.CRG", &one, 1));
        } else if (rows[i].bytes == 0) {
            uint8_t none = 0;
            ASSERT_TRUE(put(fx.current, "DEFAULT.CRG", &none, 0));
        } else if (rows[i].bytes == 2) {
            ASSERT_TRUE(hold_put(rows[i].word, rows[i].records));
        }
        bool refused = rows[i].bytes == 2 && rows[i].word == 0x7FFF;
        int16_t ids[1] = {1};
        uint8_t kinds[1] = {1};
        uint8_t counts[1] = {1};
        int32_t prices[1] = {5};
        bkey(1, K_ENTER);
        buy_cargo(ids, kinds, counts, prices, 0, 1);
        BUY_END(0);
        if (refused) {
            EXPECT_TRUE(blog_one("box: OUT OF CARGO SPACE."));
            EXPECT_TRUE(hold_is(0x7FFF, 0, NULL, 0));
        } else {
            EXPECT_EQ(N(0), N(blog_n));
        }
        EXPECT_EQ(N(refused ? 0 : 1), N(counts[0]));
        EXPECT_EQ(N(refused ? 5000 : 4995), N(g_party.crew[0].gold));
    }
}

// ============================================================================== WI, TR, HL: rules

// WI-1 (F-3; TA:§4.11): ship_weapon_install(&tw, &tp, 59, 9, &r) over a junk slot 9 and weapon 9,
// weapon_count 3, gunners 10, spare crew 6: weapons[9] item 59 (fired -10, flags 45h, ac_magic
// -103); slots[9] SHIPW.SWD record 9 with the model's x and y; weapon_count 4; gunners 20; spare
// crew 0; 4 draws on r; g_world, g_party and g_rand untouched.
UTEST(buy, WI_1_install)
{
    ASSERT_TRUE(buy_plain("wi1"));
    ASSERT_TRUE(cargo_setup());
    memset(&tw, 0, sizeof tw);
    memset(&tw.game.ship.slots[9], 0x5C, sizeof tw.game.ship.slots[9]);
    memset(&tw.game.weapons[9], 0x6D, sizeof tw.game.weapons[9]);
    tw.game.weapon_count = 3;
    PARTY tp;
    memset(&tp, 0, sizeof tp);
    tp.gunners = 10;
    tp.spare_crew = 6;
    BorlandRand r = {0x13579BDFu};
    BorlandRand after = r;
    for (int i = 0; i < 4; i++) {
        (void)brand_rand(&after);
    }
    SHIP_SLOT want = slot_want(9, r);
    globals_snap();
    bprepare();
    ship_weapon_install(&tw, &tp, 59, 9, &r);
    bdone();
    BUY_END(0);
    EXPECT_TRUE(globals_kept());
    ITEM wi = weapon_want(59);
    EXPECT_TRUE(item_same(&wi, &tw.game.weapons[9]));
    EXPECT_EQ(N(59), N(tw.game.weapons[9].id));
    EXPECT_EQ(N(0x45), N(tw.game.weapons[9].flags));
    EXPECT_EQ(N(-103), N(tw.game.weapons[9].ac_magic));
    EXPECT_EQ(N(-10), N(tw.game.weapons[9].fired_min));
    EXPECT_TRUE(slot_same(&want, &tw.game.ship.slots[9]));
    EXPECT_EQ(N(4), N(tw.game.weapon_count));
    EXPECT_EQ(N(20), N(tp.gunners));
    EXPECT_EQ(N(0), N(tp.spare_crew));
    EXPECT_EQ(N(after.seed), N(r.seed));
}

// WI-2 (F-3): item 50 into slot 0 (crew 1): spare crew 0 stays 0, 2 becomes 1; weapon_count 255
// wraps to 0; gunners 32767 to -32768.
UTEST(buy, WI_2_bytes_and_words)
{
    ASSERT_TRUE(buy_plain("wi2"));
    ASSERT_TRUE(cargo_setup());
    static const struct {
        int16_t spare, gunners;
        uint8_t count;
        int16_t want_spare, want_gunners;
        uint8_t want_count;
    } rows[4] = {{0, 10, 3, 0, 11, 4},
                 {2, 10, 3, 1, 11, 4},
                 {6, 10, 255, 5, 11, 0},
                 {6, 32767, 3, 5, -32768, 4}};
    for (int i = 0; i < 4; i++) {
        memset(&tw, 0, sizeof tw);
        tw.game.weapon_count = rows[i].count;
        PARTY tp;
        memset(&tp, 0, sizeof tp);
        tp.gunners = rows[i].gunners;
        tp.spare_crew = rows[i].spare;
        BorlandRand r = {0x2468u};
        ship_weapon_install(&tw, &tp, 50, 0, &r);
        EXPECT_EQ(N(rows[i].want_spare), N(tp.spare_crew));
        EXPECT_EQ(N(rows[i].want_gunners), N(tp.gunners));
        EXPECT_EQ(N(rows[i].want_count), N(tw.game.weapon_count));
        EXPECT_EQ(N(1), N(tw.game.ship.slots[0].crew));
    }
}

// TR-1, TR-5 (F-4; GD:PD-49): ids 50, 54, 59 over junk slots: SHIPW.SWD records 0, 4, 9 whole, x
// and y from the model; 0; 4 draws on the row's own stream; g_world, g_party and g_rand untouched.
UTEST(buy, TR_1_own_record)
{
    ASSERT_TRUE(buy_plain("tr1"));
    ASSERT_TRUE(cargo_setup());
    static const int16_t ids[3] = {50, 54, 59};
    globals_snap();
    for (int i = 0; i < 3; i++) {
        SHIP_SLOT s;
        memset(&s, 0x5C, sizeof s);
        BorlandRand r = {0x1111u * (uint32_t)(i + 1)};
        BorlandRand after = r;
        for (int k = 0; k < 4; k++) {
            (void)brand_rand(&after);
        }
        SHIP_SLOT want = slot_want(ids[i] - 50, r);
        EXPECT_EQ(N(0), N(ship_slot_template_read(&s, ids[i], &r)));
        EXPECT_TRUE(slot_same(&want, &s));
        EXPECT_EQ(N(ids[i]), N(s.item));
        EXPECT_EQ(N(after.seed), N(r.seed));
    }
    EXPECT_TRUE(globals_kept());
    EXPECT_EQ(N(G_SEED), N(g_rand.seed));
}

// The first 32-bit state from 1 whose four scaled draws are want's (the 16-bit seeds of seed_for
// hold too few for four exact draws); 0 when none below 2^31 is.
static uint32_t state_for(const Want *want)
{
    for (uint32_t s = 1; s < 0x80000000u; s++) {
        BorlandRand r = {s};
        bool ok = true;
        for (int i = 0; ok && i < 4; i++) {
            ok = scaled(&r, want[i].span) == want[i].value;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

// TR-2 (F-4): draws r100 49, r15 14, r100 50, r15 1 give x 14, y -1; 50, 1, 49, 14 give x -1, y 14.
UTEST(buy, TR_2_signs)
{
    ASSERT_TRUE(buy_plain("tr2"));
    ASSERT_TRUE(cargo_setup());
    static const Want a[4] = {{100, 49}, {15, 14}, {100, 50}, {15, 1}};
    static const Want b[4] = {{100, 50}, {15, 1}, {100, 49}, {15, 14}};
    static const int16_t want_xy[2][2] = {{14, -1}, {-1, 14}};
    for (int i = 0; i < 2; i++) {
        uint32_t state = state_for(i == 0 ? a : b);
        ASSERT_NE(N(0), N(state));
        BorlandRand r = {state};
        BorlandRand after = r;
        for (int k = 0; k < 4; k++) {
            (void)brand_rand(&after);
        }
        SHIP_SLOT s;
        memset(&s, 0, sizeof s);
        (void)ship_slot_template_read(&s, 50, &r);
        EXPECT_EQ(N(want_xy[i][0]), N(s.x));
        EXPECT_EQ(N(want_xy[i][1]), N(s.y));
        EXPECT_EQ(N(after.seed), N(r.seed));
    }
}

// TR-3 (F-4): ids 60 and 32767, past SHIPW.SWD: the slot as it was but x and y drawn.
UTEST(buy, TR_3_past_the_file)
{
    ASSERT_TRUE(buy_plain("tr3"));
    ASSERT_TRUE(cargo_setup());
    static const int16_t ids[2] = {60, 32767};
    for (int i = 0; i < 2; i++) {
        SHIP_SLOT s;
        memset(&s, 0x5C, sizeof s);
        SHIP_SLOT want = s;
        BorlandRand r = {0x7777u};
        xy_model(r, &want.x, &want.y);
        (void)ship_slot_template_read(&s, ids[i], &r);
        EXPECT_TRUE(slot_same(&want, &s));
    }
}

// TR-4 (F-4: a short read keeps the rest): a SHIPW.SWD of 20 bytes, id 51: record 1's first 6
// bytes (item, lob, x) over the slot, the rest kept, then x and y drawn.
UTEST(buy, TR_4_short_read)
{
    ASSERT_TRUE(buy_plain("tr4"));
    ASSERT_TRUE(cargo_setup());
    ASSERT_TRUE(ship_files_put_n(20));
    SHIP_SLOT s;
    memset(&s, 0x5C, sizeof s);
    SHIP_SLOT want = s;
    want.item = 51;
    want.lob = 1;
    BorlandRand r = {0x3333u};
    xy_model(r, &want.x, &want.y);
    (void)ship_slot_template_read(&s, 51, &r);
    EXPECT_TRUE(slot_same(&want, &s));
}

// HL-1 (F-5; TA:§4.11): ship_hull_replace(&tw, 4): a name "BB" with stale 'Q's, helm 10, crew 33,
// distinct slots, party, cargo_load, weapons, weapons_items: SHIPS.SHI record 5 at full hull with
// maneuver_base its maneuver; the name "BB", its NUL, then record 5's bytes 3-30; the kept fields;
// the offsets record 5's; g_world untouched; no draw.
UTEST(buy, HL_1_hull)
{
    ASSERT_TRUE(buy_plain("hl1"));
    ASSERT_TRUE(cargo_setup());
    memset(&tw, 0, sizeof tw);
    SHIP *ship = &tw.game.ship;
    memset(ship, 0x77, sizeof *ship);
    memset(ship->name, 'Q', sizeof ship->name);
    ship->name[0] = 'B';
    ship->name[1] = 'B';
    ship->name[2] = '\0';
    ship->helm = 10;
    ship->crew = 33;
    for (int k = 0; k < 10; k++) {
        SHIP_SLOT sl = {(int16_t)(900 + k), (int16_t)k,       (int16_t)(10 + k),
                        (int16_t)(20 + k),  (int16_t)(3 + k), (uint8_t)k,
                        (uint8_t)(k + 1),   (uint8_t)(k + 2), (uint8_t)(k + 3)};
        ship->slots[k] = sl;
    }
    ship->party = 0xABCD0001u;
    ship->cargo_load = 44;
    ship->weapons = 0xDCBA0002u;
    ship->weapons_items = tw.game.weapons;
    SHIP old = *ship;
    SHIP rec = shi_rec(5);
    SHIP want = hull_want(&old, &rec);
    globals_snap();
    bprepare();
    ship_hull_replace(&tw, 4);
    bdone();
    BUY_END(0);
    EXPECT_TRUE(globals_kept());
    EXPECT_TRUE(ship_same(&want, ship));
    EXPECT_EQ(N(45), N(ship->hull));
    EXPECT_EQ(N(45), N(ship->hull_max));
    EXPECT_EQ(N(4), N(ship->maneuver_base));
    EXPECT_EQ(0, memcmp(ship->name, "BB", 3));
    EXPECT_EQ(0, memcmp(ship->name + 3, rec.name + 3, 28));
    EXPECT_EQ(N(10), N(ship->helm));
    EXPECT_EQ(N(5), N(ship->type));
    EXPECT_TRUE(offsets_are(5));
}

// HL-2 (F-5): a name of 30 characters, its NUL at byte 30: copied whole.
UTEST(buy, HL_2_long_name)
{
    ASSERT_TRUE(buy_plain("hl2"));
    ASSERT_TRUE(cargo_setup());
    memset(&tw, 0, sizeof tw);
    memset(tw.game.ship.name, 'N', 30);
    tw.game.ship.name[30] = '\0';
    SHIP old = tw.game.ship;
    ship_hull_replace(&tw, 0);
    EXPECT_EQ(0, memcmp(old.name, tw.game.ship.name, sizeof old.name));
    EXPECT_EQ(N(1), N(tw.game.ship.type));
}

// HL-3 (F-5): type 12, record 13 past SHIPS.SHI: the zeroed record with the kept fields; the
// offsets zero.
UTEST(buy, HL_3_past_the_file)
{
    ASSERT_TRUE(buy_plain("hl3"));
    ASSERT_TRUE(cargo_setup());
    memset(&tw, 0, sizeof tw);
    SHIP *ship = &tw.game.ship;
    memset(ship, 0x66, sizeof *ship);
    snprintf(ship->name, sizeof ship->name, "XY");
    ship->weapons_items = NULL;
    SHIP old = *ship;
    SHIP zero;
    memset(&zero, 0, sizeof zero);
    SHIP want = hull_want(&old, &zero);
    ship_hull_replace(&tw, 12);
    EXPECT_TRUE(ship_same(&want, ship));
    EXPECT_EQ(N(0), N(ship->hull));
    EXPECT_TRUE(offsets_are(SHI_N));
}

// ============================================================================== RB, BY: BUY's

// BY-16 (F-2; GD §13: the refused hull leaving the stock): DRY1 hull 34 x 2, type 1: A, O: "MUST
// SELL OLD HULL FIRST"; unpaid; line 1.
UTEST(buy, BY_16_hull_refused)
{
    BUY_CASE("by16");
    ASSERT_TRUE(cargo_setup());
    INV_ITEM line = line_of(HULL_REC + 4, 2, 0, 0);
    ASSERT_TRUE(shop_file("DRY1.INV", 0, &line, 1));
    bkey(1, K_A);
    bkey(2, K_O);
    bkey(4, K_ENTER);
    buy_shop(1, "dry", 0);
    BUY_END(0);
    EXPECT_TRUE(blog_one("box: MUST SELL OLD HULL FIRST"));
    EXPECT_EQ(N(5000), N(g_party.crew[0].gold));
    want_line(0, line_of(HULL_REC + 4, 1, 0, 0));
    EXPECT_TRUE(file_is_want("DRY1.INV"));
    EXPECT_TRUE(hold_absent());
}

// RB-1 (GD:PD-82 through BUY): WRH1 goods 1, crated 2, goods 3 x 3, a hold of 32,766: one of each,
// O: one "OUT OF CARGO SPACE."; lines 2, 3, 3; the hold 32,767 with record 1 last; gold - 101.
UTEST(buy, RB_1_refused_in_buy)
{
    BUY_CASE("rb1");
    ASSERT_TRUE(cargo_setup());
    ASSERT_TRUE(hold_put(HOLD_MOST - 1, HOLD_MOST - 1));
    INV_ITEM lines[3] = {line_of(1, 3, 0, 0), line_of(2, 3, 0, 0), line_of(3, 3, 0, 0)};
    ASSERT_TRUE(shop_file("WRH1.INV", 0, lines, 3));
    bkey(1, K_A);
    barrow(2, K_DOWN);
    bkey(3, K_A);
    barrow(4, K_DOWN);
    bkey(5, K_A);
    bkey(6, K_O);
    bkey(8, K_ENTER);
    buy_shop(1, "wrh", 0);
    BUY_END(0);
    EXPECT_TRUE(blog_one("box: OUT OF CARGO SPACE."));
    want_line(0, line_of(1, 2, 0, 0));
    EXPECT_TRUE(file_is_want("WRH1.INV"));
    CARGO one = crg(1, 4000);
    EXPECT_TRUE(hold_is(HOLD_MOST, HOLD_MOST - 1, &one, 1));
    EXPECT_EQ(N(5000 - 101), N(g_party.crew[0].gold));
}

// RB-2 (GD:PD-49, GD:PD-82 through BUY): DRY1 weapon 50, crated 2, goods 3 x 3, a hold of 32,767,
// slot 9 empty: 2, 1, 1 chosen, O: slot 9 SHIPW.SWD record 0 (4 draws); gold - 150 once; one box;
// lines 1, 3, 3; the hold byte for byte.
UTEST(buy, RB_2_weapon_then_refused)
{
    BUY_CASE("rb2");
    ASSERT_TRUE(cargo_setup());
    ASSERT_TRUE(hold_put(HOLD_MOST, HOLD_MOST));
    slots_empty_last(1);
    INV_ITEM lines[3] = {line_of(50, 3, 0, 0), line_of(2, 3, 0, 0), line_of(3, 3, 0, 0)};
    ASSERT_TRUE(shop_file("DRY1.INV", 0, lines, 3));
    bkey(1, K_A);
    bkey(2, K_A);
    barrow(3, K_DOWN);
    bkey(4, K_A);
    barrow(5, K_DOWN);
    bkey(6, K_A);
    bkey(7, K_O);
    bkey(9, K_ENTER);
    BorlandRand r = {G_SEED};
    SHIP_SLOT want = slot_want(0, r);
    buy_shop(1, "dry", 0);
    BUY_END(4);
    EXPECT_TRUE(blog_one("box: OUT OF CARGO SPACE."));
    EXPECT_TRUE(slot_same(&want, &g_world.game.ship.slots[9]));
    EXPECT_EQ(N(5000 - 150), N(g_party.crew[0].gold));
    want_line(0, line_of(50, 1, 0, 0));
    EXPECT_TRUE(file_is_want("DRY1.INV"));
    EXPECT_TRUE(hold_is(HOLD_MOST, HOLD_MOST, NULL, 0));
}

// [DR-1.0.1 #275] ------------------------------------------------------------- SELL's cases

#define SELL_CASE(leaf)                                                                            \
    do {                                                                                           \
        BUY_CASE(leaf);                                                                            \
        ASSERT_TRUE(sell_setup());                                                                 \
    } while (0)

#define SELL_PLAIN(leaf)                                                                           \
    do {                                                                                           \
        ASSERT_TRUE(buy_plain(leaf));                                                              \
        ASSERT_TRUE(sell_setup());                                                                 \
        blive = mem_test_live();                                                                   \
    } while (0)

// DEFAULT.CRG holds exactly the count word n and the n records.
static bool sell_hold_is(const CARGO *recs, int n)
{
    size_t got_n = 0;
    uint8_t *got = hold_load(&got_n);
    bool ok = got != NULL && got_n == 2 + (size_t)n * CARGO_SIZE && got[0] == (uint8_t)(n & 0xFF) &&
              got[1] == (uint8_t)((unsigned)n >> 8);
    if (!ok) {
        fprintf(stderr, "DEFAULT.CRG: %zu bytes, want %d records\n", got_n, n);
    }
    for (int k = 0; ok && k < n; k++) {
        uint8_t rec[CARGO_SIZE];
        world_cargo_write(&recs[k], rec);
        if (memcmp(got + 2 + (size_t)k * CARGO_SIZE, rec, CARGO_SIZE) != 0) {
            fprintf(stderr, "DEFAULT.CRG: record %d differs\n", k);
            ok = false;
        }
    }
    host_free(got);
    return ok;
}

// The model (CP_275 F-2-F-7): a 32-bit pattern signed; the cargo value; the percent; the half.
static int32_t m_s32(int64_t v)
{
    uint32_t u = (uint32_t)((uint64_t)v & 0xFFFFFFFFu);
    return u < 0x80000000u ? (int32_t)u : (int32_t)((int64_t)u - 0x100000000LL);
}

static int32_t m_value(const CARGO *c)
{
    if (c->price < 1000000) {
        int64_t q = ((int64_t)c->amount << 12) / 4000;
        int64_t p = m_s32(q * c->price);
        return (int32_t)(p >= 0 ? p / 4096 : -((-p + 4095) / 4096));
    }
    return m_s32((int64_t)(c->price / 4000) * c->amount);
}

static int32_t m_pct(int32_t v, int16_t pct)
{
    return pct == 0 ? v : m_s32((int64_t)v + m_s32((int64_t)v * pct) / 100);
}

static int32_t m_half(int32_t v) { return v / 2 < 1 ? 1 : v / 2; }

// A hold record's or a weapon's price at port slot 0; our hull's of type t.
static int32_t m_hold(const CARGO *c) { return m_half(m_pct(m_value(c), c->port_percent[0])); }

static int32_t m_hull(int t)
{
    const CARGO *c = &sell_cat[t + SELL_HULL_AT];
    return m_pct(m_half(m_value(c)), c->port_percent[0]);
}

// An item's price: price x quantity with its id's catalog percent at slot 0.
static int32_t m_item(const ITEM *it)
{
    int16_t pct = it->id < SELL_CAT_N ? sell_cat[it->id].port_percent[0] : 0;
    return m_half(m_pct(m_s32((int64_t)it->price * it->quantity), pct));
}

// The chance byte of the k-th draw (from 0) of a stream from seed: 25 + r75.
static uint8_t chance_at(uint32_t seed, int k)
{
    BorlandRand r = {seed};
    for (int i = 0; i < k; i++) {
        (void)brand_rand(&r);
    }
    return (uint8_t)(25 + scaled(&r, 75));
}

static void sell_shop(int16_t number, const char *base, int16_t member)
{
    bprepare();
    shop_sell(number, (char *)base, member);
    bdone();
}

static const char *const sell_title = "SELECT ITEMS TO SELL";

// The empty SELL's end (GD:PD-24): the keyboard left with the BIOS, then given back.
static void nothing_end_check(int *utest_result)
{
    EXPECT_TRUE(blog_one("box: YOU HAVE NOTHING I WISH TO BUY."));
    EXPECT_EQ(N(7), N(kbd_set_passthrough(-1)));
    (void)kbd_set_passthrough(0);
    buy_end_check(utest_result, 0);
}

#define NOTHING_END() nothing_end_check(utest_result)

// ------------------------------------------------------------------------------ SR-4 (extended)

// SR-4 (F-1): SELL, member 1 (Down, Enter), STR1.INV 20h, member 1 with one item; ESC: the panel
// (SELL's title, member 1's row), nothing sold, no stub logged; SELL with the picker's ESC:
// nothing.
UTEST(buy, SR_4_sell)
{
    SELL_CASE("sr4");
    ITEM it = sitem(61, 4, 1, 1, 40, "WAND");
    pim_set(1, 2, &it);
    ASSERT_TRUE(pim_put());
    INV_ITEM line = line_of(61, 1, 0, 0);
    ASSERT_TRUE(sell_file("STR1.INV", 0x20, 1, &line, 1));
    barrow(1, K_DOWN);
    bkey(2, K_ENTER);
    bsnap_at(5, 0);
    bkey(6, K_ESC);
    bprepare();
    store_action(2, 1);
    bdone();
    EXPECT_EQ(N(0), N(blog_n));
    static const char *const rows[1] = {"WAND"};
    ASSERT_TRUE(bsnap_taken[0]);
    ref_box_titled(sell_title, rows, NULL, 1, m_item(&it));
    EXPECT_TRUE(box_eq(bsnap[0]));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(pim_is());
    EXPECT_EQ(N(5001), N(g_party.crew[1].gold));
    BUY_END(0);
    bkey(1, K_ESC);
    bprepare();
    store_action(2, 1);
    bdone();
    EXPECT_EQ(N(0), N(blog_n));
    BUY_END(0);
}

// ------------------------------------------------------------------------------ LA: the items

static char *la_names[64];
static uint8_t la_types[64];
static int16_t la_slots[64];
static int32_t la_prices[64];
static ITEM la_items[16];

static void la_fill(void)
{
    memset(la_names, 0, sizeof la_names);
    memset(la_types, 0xEE, sizeof la_types);
    for (int i = 0; i < 64; i++) {
        la_slots[i] = 0x7777;
        la_prices[i] = 0x55555555;
    }
}

static void la_free(void)
{
    for (int i = 0; i < 64; i++) {
        mem_free(la_names[i], NULL);
        la_names[i] = NULL;
    }
}

static int16_t la_call(int16_t category, int32_t *count)
{
    return sell_list_add_items(&tw2, category, count, la_names, la_types, la_slots, la_prices,
                               la_items);
}

// The arrays from index from on as la_fill left them.
static bool la_untouched(int from)
{
    for (int i = from; i < 64; i++) {
        if (la_names[i] != NULL || la_types[i] != 0xEE || la_slots[i] != 0x7777 ||
            la_prices[i] != 0x55555555) {
            fprintf(stderr, "entry %d written\n", i);
            return false;
        }
    }
    return true;
}

// The World copy with its own dock_port_slot.
static void tw2_take(uint8_t slot)
{
    memcpy(&tw2, &g_world, sizeof tw2);
    tw2.dgroup.dock_port_slot = slot;
    memcpy(&tparty, &g_party, sizeof tparty);
}

// LA-1 (F-6): 16 items of types 1-10h in slots 0-15; categories 0-3 list exactly their types in
// slot order, 4 and -1 nothing.
UTEST(buy, LA_1_categories)
{
    SELL_PLAIN("la1");
    tw2_take(0);
    for (int s = 0; s < 16; s++) {
        char name[8];
        snprintf(name, sizeof name, "N%d", s);
        la_items[s] = sitem((int16_t)(s + 1), (uint8_t)(s + 1), 1, 0, 10 * (s + 1), name);
    }
    static const int want[4][8] = {
        {3, 5, 6, 11, 13, 15, -1}, {0, 1, 2, 4, 7, 8, 14, -1}, {9, -1}, {10, 12, 13, -1}};
    for (int c = 0; c < 4; c++) {
        la_fill();
        int32_t count = 0;
        EXPECT_EQ(N(0), N(la_call((int16_t)c, &count)));
        int n = 0;
        for (; want[c][n] >= 0; n++) {
            int s = want[c][n];
            char name[8];
            snprintf(name, sizeof name, "gN%d", s);
            ASSERT_TRUE(la_names[n] != NULL);
            EXPECT_STREQ(name, la_names[n]);
            EXPECT_EQ(N(s + 1), N(la_types[n]));
            EXPECT_EQ(N(s), N(la_slots[n]));
            EXPECT_EQ(N(5 * (s + 1)), N(la_prices[n]));
        }
        EXPECT_EQ(N(n), N(count));
        EXPECT_TRUE(la_untouched(n));
        la_free();
    }
    static const int16_t none[2] = {4, -1};
    for (int i = 0; i < 2; i++) {
        la_fill();
        int32_t count = 7;
        EXPECT_EQ(N(0), N(la_call(none[i], &count)));
        EXPECT_EQ(N(7), N(count));
        EXPECT_TRUE(la_untouched(0));
    }
    BUY_END(0);
}

// LA-2 (F-6): id 0 type 9, id 5 type 0, slot 15 type 9: slot 15 alone.
UTEST(buy, LA_2_id_and_type_0)
{
    SELL_PLAIN("la2");
    tw2_take(0);
    memset(la_items, 0, sizeof la_items);
    la_items[0] = sitem(0, 9, 1, 0, 10, "A");
    la_items[1] = sitem(5, 0, 1, 0, 10, "B");
    la_items[15] = sitem(7, 9, 1, 0, 10, "C");
    la_fill();
    int32_t count = 0;
    EXPECT_EQ(N(0), N(la_call(1, &count)));
    EXPECT_EQ(N(1), N(count));
    EXPECT_EQ(N(15), N(la_slots[0]));
    EXPECT_STREQ("gC", la_names[0]);
    EXPECT_TRUE(la_untouched(1));
    la_free();
    BUY_END(0);
}

// LA-3 (F-6): the names: flags 1 the name, 0 the generic; quantity 2 "2xNAME"; 127 with a name of
// 30 characters "127x..." (34 characters in the 35-byte block); 0, -1, -128 plain.
UTEST(buy, LA_3_names)
{
    SELL_PLAIN("la3");
    tw2_take(0);
    memset(la_items, 0, sizeof la_items);
    static const char long_name[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123";
    la_items[0] = sitem(1, 0x0A, 1, 1, 10, "NAMED");
    la_items[1] = sitem(2, 0x0A, 1, 0, 10, "PLAIN");
    la_items[2] = sitem(3, 0x0A, 2, 1, 10, "TWO");
    la_items[3] = sitem(4, 0x0A, 127, 1, 10, long_name);
    la_items[4] = sitem(5, 0x0A, 0, 1, 10, "ZERO");
    la_items[5] = sitem(6, 0x0A, -1, 1, 10, "MINUS");
    la_items[6] = sitem(7, 0x0A, -128, 0, 10, "LOW");
    la_fill();
    int32_t count = 0;
    EXPECT_EQ(N(0), N(la_call(2, &count)));
    EXPECT_EQ(N(7), N(count));
    static const char *const want[7] = {
        "NAMED", "gPLAIN", "2xTWO", "127xABCDEFGHIJKLMNOPQRSTUVWXYZ0123", "ZERO", "MINUS", "gLOW"};
    for (int i = 0; i < 7; i++) {
        ASSERT_TRUE(la_names[i] != NULL);
        EXPECT_STREQ(want[i], la_names[i]);
    }
    EXPECT_EQ(N(34), N(strlen(la_names[3])));
    la_free();
    BUY_END(0);
}

// LA-4 (F-6): the prices: price x quantity wrapping, halved, at least 1; the percent at slot 0
// (20 % and -100 %) and at slot 5.
UTEST(buy, LA_4_prices)
{
    SELL_PLAIN("la4");
    // Records 1-6 at percent 0 (cat_default); 61 at slot 0 20 %, 62 at slot 0 -100 %, 63 50 % at
    // slot 5 alone.
    sell_cat[61].port_percent[0] = 20;
    sell_cat[62].port_percent[0] = -100;
    for (int s = 0; s < 6; s++) {
        sell_cat[63].port_percent[s] = (int16_t)(s == 5 ? 50 : 77);
    }
    ASSERT_TRUE(sell_cat_put());
    tw2_take(0);
    memset(la_items, 0, sizeof la_items);
    la_items[0] = sitem(1, 0x0A, 1, 1, 3, "A");
    la_items[1] = sitem(2, 0x0A, 1, 1, 1, "B");
    la_items[2] = sitem(3, 0x0A, 1, 1, -5, "C");
    la_items[3] = sitem(4, 0x0A, -1, 1, 7, "D");
    la_items[4] = sitem(5, 0x0A, 2, 1, 101, "E");
    la_items[5] = sitem(6, 0x0A, 4, 1, 0x40000000, "F");
    la_items[6] = sitem(61, 0x0A, 1, 1, 1000, "G");
    la_items[7] = sitem(62, 0x0A, 1, 1, 1000, "H");
    la_fill();
    int32_t count = 0;
    EXPECT_EQ(N(0), N(la_call(2, &count)));
    EXPECT_EQ(N(8), N(count));
    static const int32_t want[8] = {1, 1, 1, 1, 101, 1, 600, 1};
    for (int i = 0; i < 8; i++) {
        EXPECT_EQ(N(want[i]), N(la_prices[i]));
    }
    la_free();
    tw2_take(5);
    memset(la_items, 0, sizeof la_items);
    la_items[0] = sitem(63, 0x0A, 1, 1, 1000, "I");
    la_fill();
    count = 0;
    EXPECT_EQ(N(0), N(la_call(2, &count)));
    EXPECT_EQ(N(750), N(la_prices[0]));
    la_free();
    BUY_END(0);
}

// LA-5 (F-6; GD:PD-83): from *count 3 the entries at 3 on, *count 3 + n; from 40,000 at 40,000 on.
UTEST(buy, LA_5_count)
{
    SELL_PLAIN("la5");
    tw2_take(0);
    memset(la_items, 0, sizeof la_items);
    la_items[4] = sitem(1, 0x0A, 1, 1, 10, "A");
    la_items[9] = sitem(2, 0x0A, 1, 1, 20, "B");
    la_fill();
    int32_t count = 3;
    EXPECT_EQ(N(0), N(la_call(2, &count)));
    EXPECT_EQ(N(5), N(count));
    EXPECT_EQ(N(4), N(la_slots[3]));
    EXPECT_EQ(N(9), N(la_slots[4]));
    EXPECT_EQ(N(0x7777), N(la_slots[2]));
    EXPECT_TRUE(la_untouched(5));
    la_free();
    enum { BIG = 40000 };
    static char *names[BIG + 16];
    static uint8_t types[BIG + 16];
    static int16_t slots[BIG + 16];
    static int32_t prices[BIG + 16];
    memset(names, 0, sizeof names);
    count = BIG;
    EXPECT_EQ(N(0), N(sell_list_add_items(&tw2, 2, &count, names, types, slots, prices, la_items)));
    EXPECT_EQ(N(BIG + 2), N(count));
    EXPECT_STREQ("A", names[BIG]);
    EXPECT_STREQ("B", names[BIG + 1]);
    EXPECT_EQ(N(9), N(slots[BIG + 1]));
    EXPECT_EQ(N(10), N(prices[BIG + 1]));
    EXPECT_TRUE(names[BIG - 1] == NULL && names[BIG + 2] == NULL);
    mem_free(names[BIG], NULL);
    mem_free(names[BIG + 1], NULL);
    BUY_END(0);
}

// LA-6 (F-6; TA-1.0.1.9 §4.11): on tw2's dock_port_slot 3 (record 61: 30 % there), g_world's 0:
// 30 %; g_world, g_party and g_rand untouched.
UTEST(buy, LA_6_own_world)
{
    SELL_PLAIN("la6");
    sell_cat[61].port_percent[3] = 30;
    sell_cat[61].port_percent[0] = 0;
    ASSERT_TRUE(sell_cat_put());
    tw2_take(3);
    memset(la_items, 0, sizeof la_items);
    la_items[0] = sitem(61, 0x0A, 1, 1, 1000, "A");
    globals_snap();
    la_fill();
    int32_t count = 0;
    EXPECT_EQ(N(0), N(la_call(2, &count)));
    EXPECT_EQ(N(650), N(la_prices[0]));
    EXPECT_TRUE(globals_kept());
    la_free();
    BUY_END(0);
}

// LA-7 (F-14 (d)): id 20 (20 %) then 200 (past the file): the second keeps record 20's 20 %; a
// first id 200: 0 %.
UTEST(buy, LA_7_kept_record)
{
    SELL_PLAIN("la7");
    sell_cat[20].port_percent[0] = 20;
    ASSERT_TRUE(sell_cat_put());
    tw2_take(0);
    memset(la_items, 0, sizeof la_items);
    la_items[0] = sitem(20, 0x0A, 1, 1, 1000, "A");
    la_items[1] = sitem(200, 0x0A, 1, 1, 1000, "B");
    la_fill();
    int32_t count = 0;
    EXPECT_EQ(N(0), N(la_call(2, &count)));
    EXPECT_EQ(N(600), N(la_prices[0]));
    EXPECT_EQ(N(600), N(la_prices[1]));
    la_free();
    memset(la_items, 0, sizeof la_items);
    la_items[0] = sitem(200, 0x0A, 1, 1, 1000, "B");
    la_fill();
    count = 0;
    EXPECT_EQ(N(0), N(la_call(2, &count)));
    EXPECT_EQ(N(500), N(la_prices[0]));
    la_free();
    BUY_END(0);
}

// ------------------------------------------------------------------------------ AP: the sale

// shop_sell_apply on tw2 and tparty with the stream rs, the stock file <lower> and the hold loaded
// from DEFAULT.CRG (a missing one: none); the hold's count after.
static BorlandRand rs;

static int16_t ap_run(int32_t lines, int16_t *marks, int16_t *slots, uint8_t *types,
                      int32_t *prices, ITEM *items, const char *lower, int16_t member)
{
    FILEOBJ *f = file_open(lower, "r");
    if (f == NULL) {
        return -999;
    }
    INV_HEADER hdr;
    (void)inv_header_read(&hdr, f);
    int16_t count = 0;
    CARGO *cargo = cargo_file_load("default.crg", &count);
    shop_sell_apply(&tw2, &tparty, lines, marks, slots, types, prices, items, &hdr, f, cargo,
                    &count, member, &rs);
    file_close(f);
    mem_free(cargo, NULL);
    return count;
}

static void ap_begin(void)
{
    tw2_take(0);
    tw2.game.ship.weapons_items = tw2.game.weapons;
    rs.seed = AP_SEED;
}

// The stream rs after k draws from AP_SEED.
static bool rs_after(int k)
{
    BorlandRand r = {AP_SEED};
    for (int i = 0; i < k; i++) {
        (void)brand_rand(&r);
    }
    return r.seed == rs.seed;
}

// AP-1 (F-12): marks {1, 0, -1, 5} of type 15h at 10-40, member 3: + 80; lines 0 and -1: nothing
// paid, the hold saved as it was, cargo_load recomputed; member 10 with no mark: no fatal.
UTEST(buy, AP_1_marks)
{
    SELL_PLAIN("ap1");
    CARGO hold[2] = {hrec(1, 1, 4000, 10, "A"), hrec(2, 2, 8000, 10, "B")};
    ASSERT_TRUE(sell_hold_put(2, hold, 2));
    INV_ITEM line = line_of(9, 1, 0, 0);
    ASSERT_TRUE(sell_file("STR1.INV", 0x20, 1, &line, 1));
    int16_t marks[4] = {1, 0, -1, 5};
    int16_t slots[4] = {0, 0, 0, 0};
    uint8_t types[4] = {0x15, 0x15, 0x15, 0x15};
    int32_t prices[4] = {10, 20, 30, 40};
    ap_begin();
    tw2.game.ship.cargo_load = 99;
    EXPECT_EQ(N(2), N(ap_run(4, marks, slots, types, prices, la_items, "str1.inv", 3)));
    EXPECT_EQ(N(5003 + 80), N(tparty.crew[3].gold));
    EXPECT_EQ(N(3), N(tw2.game.ship.cargo_load));
    static const int32_t none[2] = {0, -1};
    for (int i = 0; i < 2; i++) {
        ap_begin();
        tw2.game.ship.cargo_load = 99;
        EXPECT_EQ(N(2), N(ap_run(none[i], marks, slots, types, prices, la_items, "str1.inv", 3)));
        EXPECT_EQ(N(5003), N(tparty.crew[3].gold));
        EXPECT_EQ(N(3), N(tw2.game.ship.cargo_load));
        EXPECT_TRUE(sell_hold_is(hold, 2));
    }
    int16_t no_mark[1] = {0};
    ap_begin();
    EXPECT_EQ(N(2), N(ap_run(1, no_mark, slots, types, prices, la_items, "str1.inv", 10)));
    EXPECT_TRUE(rs_after(0));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    BUY_END(0);
}

// AP-2 (F-12): gold 2^31 - 1 + 1 wraps to -2^31.
UTEST(buy, AP_2_gold_wraps)
{
    SELL_PLAIN("ap2");
    INV_ITEM line = line_of(9, 1, 0, 0);
    ASSERT_TRUE(sell_file("STR1.INV", 0x20, 1, &line, 1));
    ap_begin();
    tparty.crew[0].gold = INT32_MAX;
    int16_t marks[1] = {1};
    int16_t slots[1] = {0};
    uint8_t types[1] = {0x15};
    int32_t prices[1] = {1};
    (void)ap_run(1, marks, slots, types, prices, la_items, "str1.inv", 0);
    EXPECT_EQ(N(INT32_MIN), N(tparty.crew[0].gold));
    BUY_END(0);
}

// AP-3 (F-12): items in slots 2 (id 30 x 3), 5 (id 31 x -1), 15 (id 32), STR1 holding 30 at 4: 30
// at 7 (no draw), 31 appended {31, -1, 25 + r75, 0}, 32 appended (two draws); their ids 0.
UTEST(buy, AP_3_items)
{
    SELL_PLAIN("ap3");
    INV_ITEM line = line_of(30, 4, 40, 2);
    ASSERT_TRUE(sell_file("STR1.INV", 0x20, 1, &line, 1));
    memset(la_items, 0, sizeof la_items);
    la_items[2] = sitem(30, 4, 3, 1, 10, "A");
    la_items[5] = sitem(31, 4, -1, 1, 10, "B");
    la_items[15] = sitem(32, 4, 1, 1, 10, "C");
    ITEM before[16];
    memcpy(before, la_items, sizeof before);
    int16_t marks[3] = {1, 1, 1};
    int16_t slots[3] = {2, 5, 15};
    uint8_t types[3] = {4, 0x10, 1};
    int32_t prices[3] = {1, 2, 4};
    ap_begin();
    (void)ap_run(3, marks, slots, types, prices, la_items, "str1.inv", 0);
    want_line(0, line_of(30, 7, 40, 2));
    want_line(1, line_of(31, -1, chance_at(AP_SEED, 0), 0));
    want_line(2, line_of(32, 1, chance_at(AP_SEED, 1), 0));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(rs_after(2));
    EXPECT_EQ(N(5000 + 7), N(tparty.crew[0].gold));
    for (int s = 0; s < 16; s++) {
        if (s == 2 || s == 5 || s == 15) {
            before[s].id = 0;
        }
    }
    EXPECT_EQ(0, memcmp(before, la_items, sizeof before));
    BUY_END(0);
}

// AP-4 (F-12; GD:PD-47, GD:Q-46): our hull of each type 0-12, one call each, DRY2 holding 190 at
// 2: 1-8 restock 186-193 (190 to 3), 9 205, 10 206; 0, 11 and 12 nothing; type FFh, the ship
// otherwise as it was; the gold + the price each time.
UTEST(buy, AP_4_hull)
{
    SELL_PLAIN("ap4");
    for (int t = 0; t <= 12; t++) {
        INV_ITEM line = line_of(190, 2, 30, 0);
        ASSERT_TRUE(sell_file("DRY2.INV", 0x91, 0, &line, 1));
        ap_begin();
        tw2.game.ship.type = (uint8_t)t;
        SHIP ship = tw2.game.ship;
        int16_t marks[1] = {1};
        int16_t slots[1] = {(int16_t)t};
        uint8_t types[1] = {0x11};
        int32_t prices[1] = {100 + t};
        (void)ap_run(1, marks, slots, types, prices, la_items, "dry2.inv", 1);
        int record = t >= 1 && t <= 8 ? 185 + t : (t == 9 || t == 10 ? 196 + t : 0);
        int draws = 0;
        if (record == 190) {
            want_line(0, line_of(190, 3, 30, 0));
        } else if (record != 0) {
            want_line(1, line_of((int16_t)record, 1, chance_at(AP_SEED, 0), 0));
            draws = 1;
        }
        EXPECT_TRUE(file_is_want("DRY2.INV"));
        EXPECT_TRUE(rs_after(draws));
        EXPECT_EQ(N(0xFF), N(tw2.game.ship.type));
        ship.type = 0xFF;
        ship.cargo_load = tw2.game.ship.cargo_load;
        EXPECT_EQ(0, memcmp(&ship, &tw2.game.ship, sizeof ship));
        EXPECT_EQ(N(5001 + 100 + t), N(tparty.crew[1].gold));
    }
    BUY_END(0);
}

// AP-5 (F-12; GD:PD-47): weapon slot 9 (59) at DRY2 (items 0) and slot 0 (50) at STR1 (items 1),
// weapon_count 3: 59 and 50 restocked (not 70 and 61), the slot's item and the weapon's id 0, the
// rest kept, the count 2; a count of 0 becomes 255.
UTEST(buy, AP_5_weapon)
{
    SELL_PLAIN("ap5");
    static const struct {
        const char *upper, *lower;
        uint8_t items;
        int16_t slot, item;
        uint8_t count, after;
    } rows[3] = {{"DRY2.INV", "dry2.inv", 0, 9, 59, 3, 2},
                 {"STR1.INV", "str1.inv", 1, 0, 50, 3, 2},
                 {"STR1.INV", "str1.inv", 1, 0, 50, 0, 255}};
    for (int i = 0; i < 3; i++) {
        INV_ITEM line = line_of(rows[i].item, 5, 30, 0);
        ASSERT_TRUE(sell_file(rows[i].upper, 0x80, rows[i].items, &line, 1));
        ap_begin();
        SHIP_SLOT *sl = &tw2.game.ship.slots[rows[i].slot];
        sl->item = rows[i].item;
        sl->crew = 3;
        sl->x = 7;
        tw2.game.weapons[rows[i].slot].id = rows[i].item;
        tw2.game.weapons[rows[i].slot].charges = 4;
        tw2.game.weapon_count = rows[i].count;
        SHIP_SLOT want_slot = *sl;
        want_slot.item = 0;
        ITEM want_weapon = tw2.game.weapons[rows[i].slot];
        want_weapon.id = 0;
        int16_t marks[1] = {1};
        int16_t slots[1] = {rows[i].slot};
        uint8_t types[1] = {0x12};
        int32_t prices[1] = {9};
        (void)ap_run(1, marks, slots, types, prices, la_items, rows[i].lower, 0);
        want_line(0, line_of(rows[i].item, 6, 30, 0));
        EXPECT_TRUE(file_is_want(rows[i].upper));
        EXPECT_TRUE(rs_after(0));
        EXPECT_EQ(0, memcmp(&want_slot, sl, sizeof want_slot));
        EXPECT_EQ(0, memcmp(&want_weapon, &tw2.game.weapons[rows[i].slot], sizeof want_weapon));
        EXPECT_EQ(N(rows[i].after), N(tw2.game.weapon_count));
    }
    BUY_END(0);
}

// AP-6 (F-12; GD:RL-4): type 13h, slot word 184, helm 10: helm 0, 184 appended.
UTEST(buy, AP_6_helm)
{
    SELL_PLAIN("ap6");
    INV_ITEM line = line_of(9, 1, 0, 0);
    ASSERT_TRUE(sell_file("DRY2.INV", 0x91, 0, &line, 1));
    ap_begin();
    tw2.game.ship.helm = 10;
    int16_t marks[1] = {1};
    int16_t slots[1] = {184};
    uint8_t types[1] = {0x13};
    int32_t prices[1] = {9};
    (void)ap_run(1, marks, slots, types, prices, la_items, "dry2.inv", 0);
    EXPECT_EQ(N(0), N(tw2.game.ship.helm));
    want_line(1, line_of(184, 1, chance_at(AP_SEED, 0), 0));
    EXPECT_TRUE(file_is_want("DRY2.INV"));
    EXPECT_TRUE(rs_after(1));
    EXPECT_EQ(N(5009), N(tparty.crew[0].gold));
    BUY_END(0);
}

// AP-7 (F-12): types 15h and FFh: the gold alone.
UTEST(buy, AP_7_other_types)
{
    SELL_PLAIN("ap7");
    INV_ITEM line = line_of(9, 1, 0, 0);
    ASSERT_TRUE(sell_file("STR1.INV", 0x20, 1, &line, 1));
    ap_begin();
    SHIP ship = tw2.game.ship;
    int16_t marks[2] = {1, 1};
    int16_t slots[2] = {3, 3};
    uint8_t types[2] = {0x15, 0xFF};
    int32_t prices[2] = {5, 6};
    (void)ap_run(2, marks, slots, types, prices, la_items, "str1.inv", 0);
    EXPECT_EQ(N(5011), N(tparty.crew[0].gold));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_TRUE(rs_after(0));
    ship.cargo_load = tw2.game.ship.cargo_load;
    EXPECT_EQ(0, memcmp(&ship, &tw2.game.ship, sizeof ship));
    BUY_END(0);
}

// AP-8 (F-12; GD:PD-47): hold records (amount; base) (4000; 4000), (1000; 4000), (0; 4000),
// (1; 0), (1; 8000h), (1; 7FFFh): pieces 1, 4, 4000, 1, 1, 32767; a helm record (id 3, item 181)
// and a hull record (id 4, item 190) restock 181 and 190 by records 3's and 4's ratio; each
// record removed.
UTEST(buy, AP_8_hold)
{
    SELL_PLAIN("ap8");
    static const uint16_t base[6] = {4000, 4000, 4000, 0, 0x8000, 0x7FFF};
    static const uint16_t amount[6] = {4000, 1000, 0, 1, 1, 1};
    static const int16_t pieces[6] = {1, 4, 4000, 1, 1, 32767};
    for (int i = 0; i < 6; i++) {
        sell_cat[60 + i].amount = base[i];
    }
    sell_cat[3].amount = 8000;
    sell_cat[4].amount = 4000;
    ASSERT_TRUE(sell_cat_put());
    CARGO hold[8];
    for (int i = 0; i < 6; i++) {
        hold[i] = hrec((int16_t)(60 + i), (int16_t)(100 + i), amount[i], 10, "H");
    }
    hold[6] = hrec(3, 181, 2000, 10, "HELM");
    hold[7] = hrec(4, 190, 4000, 10, "HULL");
    ASSERT_TRUE(sell_hold_put(8, hold, 8));
    ASSERT_TRUE(sell_file("WRH1.INV", 0x40, 0, NULL, 0));
    int16_t marks[8];
    int16_t slots[8];
    uint8_t types[8];
    int32_t prices[8];
    for (int i = 0; i < 8; i++) {
        marks[i] = 1;
        slots[i] = (int16_t)i;
        types[i] = 0x14;
        prices[i] = 1;
    }
    ap_begin();
    EXPECT_EQ(N(0), N(ap_run(8, marks, slots, types, prices, la_items, "wrh1.inv", 0)));
    for (int i = 0; i < 6; i++) {
        want_line(i, line_of((int16_t)(100 + i), pieces[i], chance_at(AP_SEED, i), 0));
    }
    want_line(6, line_of(181, 4, chance_at(AP_SEED, 6), 0));
    want_line(7, line_of(190, 1, chance_at(AP_SEED, 7), 0));
    EXPECT_TRUE(file_is_want("WRH1.INV"));
    EXPECT_TRUE(rs_after(8));
    EXPECT_TRUE(sell_hold_is(NULL, 0));
    EXPECT_EQ(N(0), N(tw2.game.ship.cargo_load));
    BUY_END(0);
}

// AP-9 (F-13): A(5) B(0) C D E F, A, D, E, F sold: {C}; zeros first, in the middle and last, none
// sold: the zeros gone, the order kept; all sold: the count word 0 alone.
UTEST(buy, AP_9_removal)
{
    SELL_PLAIN("ap9");
    ASSERT_TRUE(sell_file("WRH1.INV", 0x40, 0, NULL, 0));
    CARGO six[6] = {hrec(1, 1, 5, 1, "A"),    hrec(2, 2, 0, 1, "B"),    hrec(3, 3, 4000, 1, "C"),
                    hrec(4, 4, 4000, 1, "D"), hrec(5, 5, 4000, 1, "E"), hrec(6, 6, 4000, 1, "F")};
    ASSERT_TRUE(sell_hold_put(6, six, 6));
    int16_t marks[4] = {1, 1, 1, 1};
    int16_t slots[4] = {0, 3, 4, 5};
    uint8_t types[4] = {0x14, 0x14, 0x14, 0x14};
    int32_t prices[4] = {1, 1, 1, 1};
    ap_begin();
    EXPECT_EQ(N(1), N(ap_run(4, marks, slots, types, prices, la_items, "wrh1.inv", 0)));
    EXPECT_TRUE(sell_hold_is(&six[2], 1));

    CARGO zeros[7] = {hrec(1, 1, 0, 1, "Z1"), hrec(2, 2, 4000, 1, "K1"), hrec(3, 3, 0, 1, "Z2"),
                      hrec(4, 4, 0, 1, "Z3"), hrec(5, 5, 4000, 1, "K2"), hrec(6, 6, 4000, 1, "K3"),
                      hrec(7, 7, 0, 1, "Z4")};
    ASSERT_TRUE(sell_hold_put(7, zeros, 7));
    ap_begin();
    EXPECT_EQ(N(3), N(ap_run(0, marks, slots, types, prices, la_items, "wrh1.inv", 0)));
    CARGO kept[3] = {zeros[1], zeros[4], zeros[5]};
    EXPECT_TRUE(sell_hold_is(kept, 3));

    CARGO two[2] = {hrec(1, 1, 4000, 1, "A"), hrec(2, 2, 4000, 1, "B")};
    ASSERT_TRUE(sell_hold_put(2, two, 2));
    int16_t all_slots[2] = {0, 1};
    ap_begin();
    EXPECT_EQ(N(0), N(ap_run(2, marks, all_slots, types, prices, la_items, "wrh1.inv", 0)));
    EXPECT_TRUE(sell_hold_is(NULL, 0));
    BUY_END(0);
}

// AP-10 (F-13; GD:PD-76): 800 distinct records, 0 and 750 sold: 798 saved in order (the move of
// 799 records is past 64 KB).
UTEST(buy, AP_10_full_width_move)
{
    SELL_PLAIN("ap10");
    ASSERT_TRUE(sell_file("WRH1.INV", 0x40, 0, NULL, 0));
    enum { RECS = 800 };
    static CARGO hold[RECS];
    static CARGO kept[RECS];
    int k = 0;
    for (int i = 0; i < RECS; i++) {
        char name[8];
        snprintf(name, sizeof name, "R%d", i);
        hold[i] = hrec((int16_t)(i % 60), (int16_t)(1000 + i), (uint16_t)(4000 + i), 1, name);
        if (i != 0 && i != 750) {
            kept[k++] = hold[i];
        }
    }
    ASSERT_TRUE(sell_hold_put(RECS, hold, RECS));
    int16_t marks[2] = {1, 1};
    int16_t slots[2] = {0, 750};
    uint8_t types[2] = {0x14, 0x14};
    int32_t prices[2] = {1, 1};
    ap_begin();
    EXPECT_EQ(N(RECS - 2), N(ap_run(2, marks, slots, types, prices, la_items, "wrh1.inv", 0)));
    EXPECT_TRUE(sell_hold_is(kept, RECS - 2));
    BUY_END(0);
}

// AP-11 (F-12; GD:PD-83): 40,000 lines of type 15h, marks at 0, 32,767, 32,768 and 39,999 (1, 10,
// 100, 1000): + 1111.
UTEST(buy, AP_11_lines_past_32767)
{
    SELL_PLAIN("ap11");
    INV_ITEM line = line_of(9, 1, 0, 0);
    ASSERT_TRUE(sell_file("STR1.INV", 0x20, 1, &line, 1));
    enum { LINES = 40000 };
    static int16_t marks[LINES];
    static int16_t slots[LINES];
    static uint8_t types[LINES];
    static int32_t prices[LINES];
    memset(marks, 0, sizeof marks);
    memset(prices, 0, sizeof prices);
    memset(types, 0x15, LINES);
    static const int32_t at[4] = {0, 32767, 32768, 39999};
    static const int32_t pay[4] = {1, 10, 100, 1000};
    for (int i = 0; i < 4; i++) {
        marks[at[i]] = 1;
        prices[at[i]] = pay[i];
    }
    prices[1] = 0x10000; // unmarked: unpaid
    ap_begin();
    (void)ap_run(LINES, marks, slots, types, prices, la_items, "str1.inv", 0);
    EXPECT_EQ(N(5000 + 1111), N(tparty.crew[0].gold));
    BUY_END(0);
}

// AP-12 (TA-1.0.1.9 §4.11): on tw2, tparty and rs: g_world, g_party and g_rand untouched; tw2's
// cargo_load.
UTEST(buy, AP_12_own_world)
{
    SELL_PLAIN("ap12");
    CARGO hold[1] = {hrec(1, 1, 8000, 1, "A")};
    ASSERT_TRUE(sell_hold_put(1, hold, 1));
    INV_ITEM line = line_of(9, 1, 0, 0);
    ASSERT_TRUE(sell_file("STR1.INV", 0x20, 1, &line, 1));
    memset(la_items, 0, sizeof la_items);
    la_items[0] = sitem(40, 4, 1, 1, 10, "A");
    int16_t marks[2] = {1, 1};
    int16_t slots[2] = {0, 0};
    uint8_t types[2] = {4, 0x11};
    int32_t prices[2] = {3, 4};
    globals_snap();
    ap_begin();
    tw2.game.ship.cargo_load = 99;
    (void)ap_run(2, marks, slots, types, prices, la_items, "str1.inv", 2);
    EXPECT_TRUE(globals_kept());
    EXPECT_EQ(N(2), N(tw2.game.ship.cargo_load));
    EXPECT_EQ(N(0xFF), N(tw2.game.ship.type));
    EXPECT_EQ(N(5002 + 7), N(tparty.crew[2].gold));
    EXPECT_TRUE(rs_after(1));
    BUY_END(0);
}

// ------------------------------------------------------------------------------ SE: SELL's panel

// SE-1a (F-8; GD:PD-24): STR7 (02h) with a member owning no listed item; DRY1 (01h) with our hull
// sold (type FFh): the box (Enter), no panel, the blocks freed, the files as they were, the
// keyboard left with the BIOS. DRY1 with our hull of type 1: the hull listed.
UTEST(buy, SE_1a_nothing)
{
    SELL_CASE("se1a");
    INV_ITEM line = line_of(61, 1, 0, 0);
    ASSERT_TRUE(sell_file("STR7.INV", 0x02, 1, &line, 1));
    static uint8_t before[BUY_W * BUY_H];
    memcpy(before, tgt->bits, sizeof before);
    bkey(1, K_ENTER);
    sell_shop(7, "str", 0);
    NOTHING_END();
    EXPECT_EQ(0, memcmp(before, tgt->bits, sizeof before));
    EXPECT_TRUE(file_is_want("STR7.INV"));
    EXPECT_TRUE(pim_is());
    EXPECT_TRUE(hold_absent());

    ASSERT_TRUE(sell_file("DRY1.INV", 0x01, 0, &line, 1));
    g_world.game.ship.type = 0xFF;
    bkey(1, K_ENTER);
    sell_shop(1, "dry", 0);
    NOTHING_END();
    EXPECT_EQ(0, memcmp(before, tgt->bits, sizeof before));
    EXPECT_TRUE(file_is_want("DRY1.INV"));

    g_world.game.ship.type = 1;
    bsnap_at(2, 0);
    bkey(3, K_X);
    sell_shop(1, "dry", 0);
    BUY_END(0);
    EXPECT_EQ(N(0), N(blog_n));
    static const char *const hull[1] = {"GALLEON"};
    EXPECT_LIST(0, hull, NULL, 1, 0, 0);
    EXPECT_COST(0, m_hull(1));
}

#if SHOP_CRTDBG
// The heap's state difference across one empty SELL (Enter closes its box).
static int se1b_once(void)
{
    bkey(1, K_ENTER);
    bprepare();
    _CrtMemState a, b, d;
    _CrtMemCheckpoint(&a);
    shop_sell(7, (char *)"str", 0);
    _CrtMemCheckpoint(&b);
    bdone();
    (void)kbd_set_passthrough(0);
    return _CrtMemDifference(&d, &a, &b);
}
#endif

// SE-1b (GD:PD-24): SE-1a's call after a warm-up between two of the CRT's heap checkpoints: no
// difference (the stock file closed); control: an object left open between them is one.
UTEST(buy, SE_1b_file_closed)
{
#if SHOP_CRTDBG
    SELL_CASE("se1b");
    INV_ITEM line = line_of(61, 1, 0, 0);
    ASSERT_TRUE(sell_file("STR7.INV", 0x02, 1, &line, 1));
    (void)se1b_once();
    EXPECT_EQ(0, se1b_once());
    _CrtMemState a, b, d;
    _CrtMemCheckpoint(&a);
    FILEOBJ *f = file_open("str7.inv", "r");
    _CrtMemCheckpoint(&b);
    ASSERT_TRUE(f != NULL);
    EXPECT_NE(0, _CrtMemDifference(&d, &a, &b));
    file_close(f);
#else
    UTEST_SKIP("SE-1b needs msvc-debug's CRT debug heap (_DEBUG, crtdbg.h)");
#endif
}

// SE-2 (F-2-F-5): DRY2 (91h), our hull of type 3, picture 2; slots 0 (52, charges 1), 3 (55, 0),
// 9 (59, 2); a hold of items 50, 51, 56, 59, 60, 61: MAN-O-WAR; 56, 59, 60; 52, 59; 51, 56, 59
// (GD §13's double and missing lines), each at its COST.
UTEST(buy, SE_2_drydock_order)
{
    SELL_CASE("se2");
    SHIP *ship = &g_world.game.ship;
    ship->type = 3;
    ship->picture = 2;
    static const int16_t slot_at[3] = {0, 3, 9};
    static const int16_t slot_item[3] = {52, 55, 59};
    static const uint8_t charges[3] = {1, 0, 2};
    for (int i = 0; i < 3; i++) {
        ship->slots[slot_at[i]].item = slot_item[i];
        g_world.game.weapons[slot_at[i]].charges = charges[i];
    }
    static const int16_t items[6] = {50, 51, 56, 59, 60, 61};
    CARGO hold[6];
    for (int k = 0; k < 6; k++) {
        char name[8];
        snprintf(name, sizeof name, "H%d", items[k]);
        hold[k] = hrec((int16_t)k, items[k], (uint16_t)(1000 * (k + 1)), 3000 + 11 * k, name);
        hold[k].port_percent[0] = (int16_t)(5 * k);
    }
    ASSERT_TRUE(sell_hold_put(6, hold, 6));
    INV_ITEM line = line_of(9, 1, 0, 0);
    ASSERT_TRUE(sell_file("DRY2.INV", 0x91, 0, &line, 1));
    bsnap_at(1, 0);
    for (int i = 1; i < 9; i++) {
        barrow(2 * i, K_DOWN);
        bsnap_at(2 * i + 1, i);
    }
    bkey(19, K_X);
    sell_shop(2, "dry", 0);
    BUY_END(0);
    static const char *const rows[9] = {"MAN-O-WAR", "H56", "H59", "H60", "CARGO52",
                                        "CARGO59",   "H51", "H56", "H59"};
    EXPECT_LIST(0, rows, NULL, 9, 0, 0);
    const int32_t cost[9] = {m_hull(3),        m_hold(&hold[2]),      m_hold(&hold[3]),
                             m_hold(&hold[4]), m_hold(&sell_cat[52]), m_hold(&sell_cat[59]),
                             m_hold(&hold[1]), m_hold(&hold[2]),      m_hold(&hold[3])};
    for (int i = 0; i < 9; i++) {
        EXPECT_COST(i, cost[i]);
    }
}

// SE-3 (F-3, F-5, F-7): WRH1 (40h): hold prices 999,999 (the product wraps), 1,000,000 at 20 %
// and at -100 %, -4000, 1 and 5000 at 20 %: COST 1, 600000, 1, 1, 1, 3000.
UTEST(buy, SE_3_warehouse_prices)
{
    SELL_CASE("se3");
    static const int32_t price[6] = {999999, 1000000, 1000000, -4000, 1, 5000};
    static const int16_t pct[6] = {0, 20, -100, 0, 0, 20};
    static const long cost[6] = {1, 600000, 1, 1, 1, 3000};
    CARGO hold[6];
    for (int k = 0; k < 6; k++) {
        hold[k] = hrec((int16_t)k, (int16_t)k, 4000, price[k], "R");
        hold[k].port_percent[0] = pct[k];
        hold[k].port_percent[1] = 77;
    }
    ASSERT_TRUE(sell_hold_put(6, hold, 6));
    INV_ITEM line = line_of(9, 1, 0, 0);
    ASSERT_TRUE(sell_file("WRH1.INV", 0x40, 0, &line, 1));
    bsnap_at(1, 0);
    for (int i = 1; i < 6; i++) {
        barrow(2 * i, K_DOWN);
        bsnap_at(2 * i + 1, i);
    }
    bkey(13, K_X);
    sell_shop(1, "wrh", 0);
    BUY_END(0);
    for (int i = 0; i < 6; i++) {
        EXPECT_COST(i, cost[i]);
        EXPECT_EQ(N(cost[i]), N(m_hold(&hold[i])));
    }
}

// SE-4's member 2: slots 2-6 of types 4, 9, 0Ah, 0Bh, 0Eh (ids 61-65, prices 100-500).
static ITEM se4_items[5];

static bool se4_member(void)
{
    static const uint8_t types[5] = {4, 9, 0x0A, 0x0B, 0x0E};
    static const char *const names[5] = {"M4", "M9", "MA", "MB", "ME"};
    for (int i = 0; i < 5; i++) {
        se4_items[i] = sitem((int16_t)(61 + i), types[i], 1, 1, 100 * (i + 1), names[i]);
        pim_set(2, 2 + i, &se4_items[i]);
    }
    INV_ITEM line = line_of(999, 1, 0, 0);
    return pim_put() && sell_file("STR1.INV", 0x20, 1, &line, 1);
}

// SE-4 (F-6): STR1 (20h), member 2: categories 0-3 in turn: M4, ME; M9; MA; MB, ME (the potion
// twice).
UTEST(buy, SE_4_items_shop)
{
    SELL_CASE("se4");
    ASSERT_TRUE(se4_member());
    bsnap_at(1, 0);
    bkey(2, K_X);
    sell_shop(1, "str", 2);
    BUY_END(0);
    static const char *const rows[6] = {"M4", "ME", "M9", "MA", "MB", "ME"};
    ASSERT_TRUE(bsnap_taken[0]);
    ref_box_titled(sell_title, rows, NULL, 6, m_item(&se4_items[0]));
    EXPECT_TRUE(box_eq(bsnap[0]));
}

// SE-5 (F-10): SE-4's rows: A on row 2 marks it, S unmarks it; Space on row 0 marks it and moves
// down; Up, S unmarks row 0; Enter marks row 0 (C3's markable Enter: -1), undrawn; O sells row 0
// alone.
UTEST(buy, SE_5_marks_and_enter)
{
    SELL_CASE("se5");
    ASSERT_TRUE(se4_member());
    barrow(1, K_DOWN);
    barrow(2, K_DOWN);
    bkey(3, K_A);
    bsnap_at(4, 0);
    bkey(5, K_S);
    bsnap_at(6, 1);
    barrow(7, K_HOME);
    bkey(8, K_SPACE);
    bsnap_at(9, 2);
    barrow(10, K_UP);
    bkey(11, K_S);
    bsnap_at(12, 3);
    bkey(13, K_ENTER);
    bsnap_at(14, 4);
    bkey(15, K_O);
    sell_shop(1, "str", 2);
    BUY_END(1);
    static const char *const rows[6] = {"M4", "ME", "M9", "MA", "MB", "ME"};
    static const int16_t row2[6] = {0, 0, 1, 0, 0, 0};
    static const int16_t row0[6] = {1, 0, 0, 0, 0, 0};
    EXPECT_LIST(0, rows, row2, 6, 2, 0);
    EXPECT_LIST(1, rows, NULL, 6, 2, 0);
    EXPECT_LIST(2, rows, row0, 6, 1, 0);
    EXPECT_LIST(3, rows, NULL, 6, 0, 0);
    // Enter's mark is not drawn (neither C3's Enter nor SELL's list result redraws); O sells it.
    EXPECT_LIST(4, rows, NULL, 6, 0, 0);
    ITEM sold = se4_items[0];
    sold.id = 0;
    pim_set(2, 2, &sold);
    EXPECT_TRUE(pim_is());
    want_line(1, line_of(61, 1, chance_at(G_SEED, 0), 0));
    EXPECT_TRUE(file_is_want("STR1.INV"));
    EXPECT_EQ(N(5002 + m_item(&se4_items[0])), N(g_party.crew[2].gold));
}

// SE-6 (F-10, F-11): rows 0 and 1 marked; ESC, a right release and X sell nothing (the files and
// the gold as they were), O sells both; each end redraws the panel and the screen's buttons.
UTEST(buy, SE_6_ends)
{
    for (int i = 0; i < 4; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "se6_%d", i);
        SELL_CASE(leaf);
        ASSERT_TRUE(se4_member());
        memcpy(ref->bits, tgt->bits, (size_t)BUY_W * BUY_H);
        bkey(1, K_A);
        barrow(2, K_DOWN);
        bkey(3, K_A);
        if (i == 0) {
            bkey(4, K_ESC);
        } else if (i == 1) {
            bright(4);
        } else {
            bkey(4, i == 2 ? K_X : K_O);
        }
        sell_shop(1, "str", 2);
        BUY_END(i == 3 ? 2 : 0);
        EXPECT_EQ(N(0), N(blog_n));
        long gold = 5002;
        if (i == 3) {
            for (int s = 0; s < 2; s++) {
                ITEM sold = se4_items[s == 0 ? 0 : 4];
                sold.id = 0;
                pim_set(2, s == 0 ? 2 : 6, &sold);
            }
            gold += m_item(&se4_items[0]) + m_item(&se4_items[4]);
            want_line(1, line_of(61, 1, chance_at(G_SEED, 0), 0));
            want_line(2, line_of(65, 1, chance_at(G_SEED, 1), 0));
        }
        EXPECT_EQ(N(gold), N(g_party.crew[2].gold));
        EXPECT_TRUE(pim_is());
        EXPECT_TRUE(file_is_want("STR1.INV"));
        drawbuf_select(ref);
        button_panel_redraw();
        gui_redraw_buttons(g_screen_buttons);
        drawbuf_select(tgt);
        EXPECT_TRUE(region_eq("picture", tgt->bits, 0, 0, BUY_W - 1, BUY_H - 1));
    }
}

// SE-7 (F-12, F-13): WRH1, a hold {130 x 4000, 140 x 1000, 150 x 8000}, rows 0 and 2 sold: the
// gold + both; the hold {140}; 130 + 1 (no draw), 150 appended (one draw).
UTEST(buy, SE_7_warehouse_sale)
{
    SELL_CASE("se7");
    CARGO hold[3] = {hrec(130, 130, 4000, 3000, "A"), hrec(140, 140, 1000, 4000, "B"),
                     hrec(150, 150, 8000, 5000, "C")};
    ASSERT_TRUE(sell_hold_put(3, hold, 3));
    INV_ITEM line = line_of(130, 5, 40, 0);
    ASSERT_TRUE(sell_file("WRH1.INV", 0x40, 0, &line, 1));
    bkey(1, K_A);
    barrow(2, K_DOWN);
    barrow(3, K_DOWN);
    bkey(4, K_A);
    bkey(5, K_O);
    sell_shop(1, "wrh", 0);
    BUY_END(1);
    EXPECT_EQ(N(5000 + m_hold(&hold[0]) + m_hold(&hold[2])), N(g_party.crew[0].gold));
    EXPECT_TRUE(sell_hold_is(&hold[1], 1));
    want_line(0, line_of(130, 6, 40, 0));
    want_line(1, line_of(150, 1, chance_at(G_SEED, 0), 0));
    EXPECT_TRUE(file_is_want("WRH1.INV"));
    EXPECT_EQ(N(0), N(g_world.game.ship.cargo_load));
}

// SE-8 (F-12): STR1, member 2's slots 3 (x 3) and 7 marked: their ids 0 in DEFAULT.PIM, the
// other items as they were; the lines + the quantities.
UTEST(buy, SE_8_items_sale)
{
    SELL_CASE("se8");
    ITEM a = sitem(61, 9, 3, 1, 100, "A");
    ITEM b = sitem(62, 0x0A, 1, 1, 200, "B");
    pim_set(2, 3, &a);
    pim_set(2, 7, &b);
    ASSERT_TRUE(pim_put());
    INV_ITEM lines[2] = {line_of(61, 10, 30, 0), line_of(62, 20, 30, 0)};
    ASSERT_TRUE(sell_file("STR1.INV", 0x20, 1, lines, 2));
    bkey(1, K_A);
    barrow(2, K_DOWN);
    bkey(3, K_A);
    bkey(4, K_O);
    sell_shop(1, "str", 2);
    BUY_END(0);
    EXPECT_EQ(N(5002 + m_item(&a) + m_item(&b)), N(g_party.crew[2].gold));
    a.id = 0;
    b.id = 0;
    pim_set(2, 3, &a);
    pim_set(2, 7, &b);
    EXPECT_TRUE(pim_is());
    want_line(0, line_of(61, 13, 30, 0));
    want_line(1, line_of(62, 21, 30, 0));
    EXPECT_TRUE(file_is_want("STR1.INV"));
}

// A warehouse hold of n records R<k> (id k % 60, item 300 + k, amount 4000, price 100 + 7k).
static CARGO *big_hold;
static char (*big_names)[8];
static const char **big_rows;

static bool big_hold_make(int n, int16_t (*item_of)(int k), const char *prefix)
{
    free(big_hold);
    free(big_names);
    free((void *)big_rows);
    big_hold = calloc((size_t)n, sizeof *big_hold);
    big_names = calloc((size_t)n, sizeof *big_names);
    big_rows = calloc((size_t)n, sizeof *big_rows);
    if (big_hold == NULL || big_names == NULL || big_rows == NULL) {
        return false;
    }
    for (int k = 0; k < n; k++) {
        snprintf(big_names[k], sizeof big_names[k], "%s%d", prefix, k);
        big_rows[k] = big_names[k];
        big_hold[k] = hrec((int16_t)(k % 60), item_of(k), 4000, 100 + 7 * k, big_names[k]);
    }
    return sell_hold_put((uint16_t)n, big_hold, n);
}

static int16_t item_300(int k) { return (int16_t)(300 + k); }

// SE-9 (GD:PD-83): WRH1 holds of 50, 51, 66 and 67 lines: the first and the last page; End, A, O:
// the last row's COST; it sold, removed and restocked.
UTEST(buy, SE_9_past_50)
{
    static const int sizes[4] = {50, 51, 66, 67};
    for (int i = 0; i < 4; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "se9_%d", i);
        SELL_CASE(leaf);
        int n = sizes[i];
        ASSERT_TRUE(big_hold_make(n, item_300, "R"));
        ASSERT_TRUE(sell_file("WRH1.INV", 0x40, 0, NULL, 0));
        bsnap_at(1, 0);
        barrow(2, K_END);
        bsnap_at(3, 1);
        bkey(4, K_A);
        bkey(5, K_O);
        sell_shop(1, "wrh", 0);
        BUY_END(1);
        ASSERT_TRUE(bsnap_taken[0]);
        ref_window(big_rows, NULL, 0, 8);
        ref_list_at(n, 0, 0);
        EXPECT_TRUE(list_eq(bsnap[0]));
        ASSERT_TRUE(bsnap_taken[1]);
        ref_window(big_rows + n - 8, NULL, n - 8, 8);
        ref_list_at(n, n - 1, n - 8);
        EXPECT_TRUE(list_eq(bsnap[1]));
        EXPECT_COST(1, m_hold(&big_hold[n - 1]));
        EXPECT_EQ(N(5000 + m_hold(&big_hold[n - 1])), N(g_party.crew[0].gold));
        EXPECT_TRUE(sell_hold_is(big_hold, n - 1));
        INV_ITEM appended = line_of((int16_t)(300 + n - 1), 1, chance_at(G_SEED, 0), 0);
        want_line(0, appended);
        EXPECT_TRUE(file_is_want("WRH1.INV"));
    }
}

// SE-10 (GD:PD-83, C3:Q-4): 566 and 567 lines: End's knob (53, 63), Home's (0, 10); 1,200 lines:
// Down x 40 puts the knob at 20 (40 / factor 2: the quotient, the product's 80 would be 53), and
// the knob dragged to the end reaches the last row.
UTEST(buy, SE_10_slider)
{
    static const int sizes[2] = {566, 567};
    for (int i = 0; i < 2; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "se10_%d", i);
        SELL_CASE(leaf);
        ASSERT_TRUE(big_hold_make(sizes[i], item_300, "R"));
        ASSERT_TRUE(sell_file("WRH1.INV", 0x40, 0, NULL, 0));
        barrow(1, K_END);
        bsnap_at(2, 0);
        barrow(3, K_HOME);
        bsnap_at(4, 1);
        bkey(5, K_X);
        sell_shop(1, "wrh", 0);
        BUY_END(0);
        ASSERT_TRUE(bsnap_taken[0] && bsnap_taken[1]);
        ref_slider(53, 63);
        EXPECT_TRUE(slider_eq(bsnap[0]));
        ref_slider(0, 10);
        EXPECT_TRUE(slider_eq(bsnap[1]));
    }
    SELL_CASE("se10_2");
    ASSERT_TRUE(big_hold_make(1200, item_300, "R"));
    ASSERT_TRUE(sell_file("WRH1.INV", 0x40, 0, NULL, 0));
    for (int k = 1; k <= 40; k++) {
        barrow(k, K_DOWN);
    }
    bsnap_at(42, 0);
    bbutton(43, 0, true, 0x12B, (int16_t)(0x2A + 20 + 4));
    bmove(45, 0x12B, 0xA0);
    bbutton(47, 0, false, 0x12B, 0xA0);
    bsnap_at(49, 1);
    bkey(50, K_X);
    sell_shop(1, "wrh", 0);
    BUY_END(0);
    ASSERT_TRUE(bsnap_taken[0]);
    ref_slider(20, 30);
    EXPECT_TRUE(slider_eq(bsnap[0]));
    ASSERT_TRUE(bsnap_taken[1]);
    ref_window(big_rows + 1192, NULL, 1192, 8);
    ref_list_at(1200, 1199, 1192);
    EXPECT_TRUE(list_eq(bsnap[1]));
}

static int16_t item_56_59(int k) { return (int16_t)(56 + k % 4); }

// SE-11 (GD:PD-83, AC-30): DRY2 (91h), our hull of type 1, no weapon, 16,384 hold lines of items
// 56-59 "L<k>": 32,769 entries (the hull, the 10h pass, the 80h pass). Home: the hull, L0-L6; End:
// L16376-L16383 of the 80h pass, the knob (53, 63); A, Up, A, Up, A, O: three sold, the 16,381
// others saved in order, each sold one restocked.
UTEST(buy, SE_11_past_32767)
{
    SELL_CASE("se11");
    enum { LINES = 16384, ENTRIES = 1 + 2 * LINES };
    ASSERT_TRUE(big_hold_make(LINES, item_56_59, "L"));
    ASSERT_TRUE(sell_file("DRY2.INV", 0x91, 0, NULL, 0));
    bsnap_at(2, 0);
    barrow(3, K_END);
    bsnap_at(5, 1);
    bkey(6, K_A);
    barrow(7, K_UP);
    bkey(8, K_A);
    barrow(9, K_UP);
    bkey(10, K_A);
    bkey(11, K_O);
    sell_shop(2, "dry", 0);
    BUY_END(3);
    ASSERT_TRUE(bsnap_taken[0]);
    static const char *home[8];
    home[0] = "GALLEON";
    for (int k = 0; k < 7; k++) {
        home[k + 1] = big_rows[k];
    }
    ref_window(home, NULL, 0, 8);
    ref_list_at(ENTRIES, 0, 0);
    EXPECT_TRUE(list_eq(bsnap[0]));
    ASSERT_TRUE(bsnap_taken[1]);
    ref_window(big_rows + LINES - 8, NULL, ENTRIES - 8, 8);
    ref_list_at(ENTRIES, ENTRIES - 1, ENTRIES - 8);
    EXPECT_TRUE(list_eq(bsnap[1]));
    ref_slider(53, 63);
    EXPECT_TRUE(slider_eq(bsnap[1]));
    long gold = 5000;
    for (int k = LINES - 3; k < LINES; k++) {
        gold += m_hold(&big_hold[k]);
    }
    EXPECT_EQ(N(gold), N(g_party.crew[0].gold));
    EXPECT_TRUE(sell_hold_is(big_hold, LINES - 3));
    want_line(0, line_of(item_56_59(LINES - 3), 1, chance_at(G_SEED, 0), 0));
    want_line(1, line_of(item_56_59(LINES - 2), 1, chance_at(G_SEED, 1), 0));
    want_line(2, line_of(item_56_59(LINES - 1), 1, chance_at(G_SEED, 2), 0));
    EXPECT_TRUE(file_is_want("DRY2.INV"));
}

// SE-12 (GD:PD-47, GD:Q-46): DRY2, our hull of type 11 (picture 11) and of 12: paid, type FFh,
// DRY2.INV as it was; of type 10: 206 restocked.
UTEST(buy, SE_12_hulls_11_and_12)
{
    static const uint8_t types[3] = {11, 12, 10};
    static const uint8_t pictures[3] = {11, 11, 9};
    static const char *const names[3] = {"SHO LUNG TRADER", "SHO LUNG TRADER", "DRAGONFLY"};
    for (int i = 0; i < 3; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "se12_%d", i);
        SELL_CASE(leaf);
        g_world.game.ship.type = types[i];
        g_world.game.ship.picture = pictures[i];
        INV_ITEM line = line_of(9, 1, 0, 0);
        ASSERT_TRUE(sell_file("DRY2.INV", 0x01, 0, &line, 1));
        bsnap_at(1, 0);
        bkey(2, K_A);
        bkey(3, K_O);
        sell_shop(2, "dry", 0);
        BUY_END(i == 2 ? 1 : 0);
        const char *rows[1] = {names[i]};
        EXPECT_LIST(0, rows, NULL, 1, 0, 0);
        EXPECT_EQ(N(5000 + m_hull(types[i])), N(g_party.crew[0].gold));
        EXPECT_EQ(N(0xFF), N(g_world.game.ship.type));
        if (i == 2) {
            want_line(1, line_of(206, 1, chance_at(G_SEED, 0), 0));
        }
        EXPECT_TRUE(file_is_want("DRY2.INV"));
    }
}

// SE-13 (AD-7, GD §13): the sandbox's CARGO.CRG: records 186-193 kind 5 with ids 0-7, 205 and 206
// with 8 and 9, no kind-5 record with id 10 or 11; SELL at DRY2 of our hull of types 1 and 12:
// COST 2500 each.
UTEST(buy, SE_13_sandbox_hulls)
{
    static const uint8_t types[2] = {1, 12};
    static const uint8_t pictures[2] = {0, 11};
    for (int i = 0; i < 2; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "se13_%d", i);
        SELL_CASE(leaf);
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/ART/CARGO.CRG", game_dir());
        size_t n = 0;
        uint8_t *b = host_load_file(path, &n);
        ASSERT_TRUE(b != NULL && n % CARGO_SIZE == 0 && n / CARGO_SIZE == 213);
        if (i == 0) {
            for (size_t r = 0; r < n / CARGO_SIZE; r++) {
                CARGO c;
                world_cargo_read(b + r * CARGO_SIZE, &c);
                bool hull_rec = (r >= 186 && r <= 193) || r == 205 || r == 206;
                if (hull_rec) {
                    EXPECT_EQ(N(5), N(c.kind));
                    EXPECT_EQ(N(r <= 193 ? (long long)r - 186 : (long long)r - 197), N(c.id));
                } else if (c.kind == 5) {
                    EXPECT_TRUE(c.id != 10 && c.id != 11);
                }
            }
        }
        ASSERT_TRUE(put(fx.art, "CARGO.CRG", b, n) && content_set_installation(fx.game));
        host_free(b);
        g_world.game.ship.type = types[i];
        g_world.game.ship.picture = pictures[i];
        INV_ITEM line = line_of(9, 1, 0, 0);
        ASSERT_TRUE(sell_file("DRY2.INV", 0x01, 0, &line, 1));
        bsnap_at(1, 0);
        bkey(2, K_X);
        sell_shop(2, "dry", 0);
        BUY_END(0);
        EXPECT_COST(0, 2500);
    }
}

// SE-14 (F-8, F-14 (d)): WRH1 (40h) with no DEFAULT.CRG and with a count word of 8000h: the box,
// the files as they were.
UTEST(buy, SE_14_no_hold)
{
    SELL_CASE("se14");
    INV_ITEM line = line_of(9, 1, 0, 0);
    ASSERT_TRUE(sell_file("WRH1.INV", 0x40, 0, &line, 1));
    bkey(1, K_ENTER);
    sell_shop(1, "wrh", 0);
    NOTHING_END();
    EXPECT_TRUE(hold_absent());
    EXPECT_TRUE(file_is_want("WRH1.INV"));
    static const uint8_t word[2] = {0x00, 0x80};
    ASSERT_TRUE(put(fx.current, "DEFAULT.CRG", word, sizeof word));
    bkey(1, K_ENTER);
    sell_shop(1, "wrh", 0);
    NOTHING_END();
    size_t n = 0;
    uint8_t *got = hold_load(&n);
    EXPECT_TRUE(got != NULL && n == 2 && got[0] == 0x00 && got[1] == 0x80);
    host_free(got);
    EXPECT_TRUE(file_is_want("WRH1.INV"));
}

#else // SPACE_SHOP_EXITS

// ------------------------------------------------------------------------------ the exits

// Each case ends the process in its call: CTest checks the exit code 1, the marker and the fatal
// on stderr and no "returned" (tests/CMakeLists.txt). 98 means a broken fixture.

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// inv_stock_update(1, {3}, f, 0, {line}) on five lines.
static void update_case(const char *id, const char *leaf, int16_t line)
{
    INV_ITEM lines[5];
    for (int i = 0; i < 5; i++) {
        lines[i] = line_of((int16_t)(100 + i), (int16_t)(10 + i), 30, 0);
    }
    if (!setup(leaf) || !stock_put("STR1.INV", NULL, lines, 5, 0)) {
        exit(98);
    }
    FILEOBJ *f = file_open("str1.inv", "r");
    if (f == NULL) {
        exit(98);
    }
    uint8_t bought[1] = {3};
    const int16_t at[1] = {line};
    marker(id);
    (void)inv_stock_update(1, bought, f, 0, at);
    returned();
}

// X-1: line 5 of five: the read is short (F-8).
UTEST(shop_exit, X_1_update_past_the_end)
{
    (void)utest_result;
    update_case("X-1", "x1", 5);
}

// X-2: line -1 (F-8).
UTEST(shop_exit, X_2_update_minus_1)
{
    (void)utest_result;
    update_case("X-2", "x2", -1);
}

static void strip_case(const char *id, const char *name)
{
    char src[16], dst[16];
    snprintf(src, sizeof src, "%s", name);
    marker(id);
    (void)list_name_strip_count(src, dst);
    returned();
}

// X-3: a digit first and no 'x' before the NUL (F-9).
UTEST(shop_exit, X_3_strip_no_x)
{
    (void)utest_result;
    strip_case("X-3", "3 ARROWS");
}

// X-4: a first byte 80h (F-9).
UTEST(shop_exit, X_4_strip_80)
{
    (void)utest_result;
    strip_case("X-4", "\x80"
                      "A");
}

// X-5: a first byte FEh (F-9).
UTEST(shop_exit, X_5_strip_fe)
{
    (void)utest_result;
    strip_case("X-5", "\xFE"
                      "A");
}

// [DR-1.0.1 #273] ------------------------------------------------------------- BUY's exits

// The exits' fixture (CP_273 §4 X-6 to X-13): buy_begin without the sandbox, a stock file STR1.INV
// of one items line {1, 1}; with panel, a synthetic OPSF.MSH (150 x 143, unpacked) and BUYSTUFF.BTN
// of bytes (empty: one bare control).
static void x_buy(const char *leaf, bool panel, size_t buystuff_n)
{
    if (!buy_begin(leaf, NULL, NULL)) {
        exit(98);
    }
    INV_ITEM line = line_of(1, 1, 0, 0);
    if (!shop_file("STR1.INV", 1, &line, 1)) {
        exit(98);
    }
    if (panel) {
        static uint8_t opsf[9 + 150 * 143];
        memset(opsf, 0, sizeof opsf);
        opsf[4] = 150;
        opsf[6] = 143;
        for (int i = 0; i < 150 * 143; i++) {
            opsf[9 + i] = (uint8_t)(0x40 + i % 64);
        }
        static const uint8_t buystuff[1] = {0};
        if (!put(fx.art, "OPSF.MSH", opsf, sizeof opsf) ||
            !put(fx.art, "BUYSTUFF.BTN", buystuff, buystuff_n) ||
            !content_set_installation(fx.game)) {
            exit(98);
        }
    }
}

// X-6 (F-2): no STR99.INV (no manifest name): error_exit 1EAh.
UTEST(shop_exit, X_6_no_stock_file)
{
    (void)utest_result;
    x_buy("x6", false, 0);
    marker("X-6");
    shop_buy(99, (char *)"str", 0);
    returned();
}

// X-7 (F-13 (a)): the first name block refused: FATAL_PORT after the call.
UTEST(shop_exit, X_7_name_block)
{
    (void)utest_result;
    x_buy("x7", false, 0);
    mem_test_fail_alloc(1);
    marker("X-7");
    shop_buy(1, (char *)"str", 0);
    returned();
}

// X-8 (F-13 (c)): dock_port_slot 6, past port_percent: FATAL_PORT before the read.
UTEST(shop_exit, X_8_port_slot_6)
{
    (void)utest_result;
    x_buy("x8", false, 0);
    g_world.dgroup.dock_port_slot = 6;
    marker("X-8");
    shop_buy(1, (char *)"str", 0);
    returned();
}

// X-9 (F-13 (a)): an empty BUYSTUFF.BTN, one bare control (no button, no record): FATAL_PORT before
// its colour's write.
UTEST(shop_exit, X_9_buystuff_bare)
{
    (void)utest_result;
    x_buy("x9", true, 0);
    marker("X-9");
    shop_buy(1, (char *)"str", 0);
    returned();
}

// X-10 (F-13 (c)): an item's name and a cargo's name of 31 bytes without a NUL: FATAL_PORT before
// the name's write.
UTEST(shop_exit, X_10_item_name)
{
    (void)utest_result;
    x_buy("x10a", false, 0);
    memset(cat_item[1].name, 'N', sizeof cat_item[1].name);
    if (!cat_put()) {
        exit(98);
    }
    marker("X-10");
    shop_buy(1, (char *)"str", 0);
    returned();
}

UTEST(shop_exit, X_10_cargo_name)
{
    (void)utest_result;
    x_buy("x10b", false, 0);
    memset(cat_cargo[1].name, 'C', sizeof cat_cargo[1].name);
    INV_ITEM line = line_of(1, 1, 0, 0);
    if (!cat_put() || !shop_file("WRH1.INV", 0, &line, 1)) {
        exit(98);
    }
    marker("X-10");
    shop_buy(1, (char *)"wrh", 0);
    returned();
}

// X-11 (F-13 (c)): shop_buy for member 10: FATAL_PORT before its gold's read (the panel's title).
// BUYSTUFF.BTN is one whole button and ESC waits in the input, so that without the check the panel
// would open and close with no fatal (X-9's bare control would end it with the same text).
UTEST(shop_exit, X_11_buy_member_10)
{
    (void)utest_result;
    x_buy("x11", true, 0);
    // A GADGET (id 16h, type 1, 10 x 10, flags 0: no label) and its 36-byte button record.
    static uint8_t button[26 + 36];
    memset(button, 0, sizeof button);
    button[0] = 0x16;
    button[2] = 1;
    button[8] = 10;
    button[10] = 10;
    HostInput esc_make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
    HostInput esc_break = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
    if (!put(fx.art, "BUYSTUFF.BTN", button, sizeof button) || !content_set_installation(fx.game) ||
        !host_push_input(&esc_make) || !host_push_input(&esc_break)) {
        exit(98);
    }
    marker("X-11");
    shop_buy(1, (char *)"str", 10);
    returned();
}

// X-12 (F-13 (c)): shop_buy_items for member -1, a line of count 1: FATAL_PORT before the gold's
// read.
UTEST(shop_exit, X_12_items_member_minus_1)
{
    (void)utest_result;
    x_buy("x12", false, 0);
    int16_t ids[1] = {1};
    uint8_t counts[1] = {1};
    int32_t prices[1] = {5};
    marker("X-12");
    shop_buy_items(ids, counts, prices, -1, 1);
    returned();
}

// X-13 (F-12): shop_buy_items' block refused: error_exit 13Ch.
UTEST(shop_exit, X_13_items_block)
{
    (void)utest_result;
    x_buy("x13", false, 0);
    int16_t ids[1] = {1};
    uint8_t counts[1] = {1};
    int32_t prices[1] = {5};
    mem_test_fail_alloc(1);
    marker("X-13");
    shop_buy_items(ids, counts, prices, 0, 1);
    returned();
}

// [DR-1.0.1 #274] ------------------------------------------------------ the cargo purchase's exits

// X-14 (CP_274 F-6 (c)): shop_buy_cargo for member 10, a goods line x 1: FATAL_PORT before the
// gold's write.
UTEST(shop_exit, X_14_cargo_member_10)
{
    (void)utest_result;
    if (!buy_begin("x14", NULL, NULL)) {
        exit(98);
    }
    int16_t ids[1] = {1};
    uint8_t kinds[1] = {1};
    uint8_t counts[1] = {1};
    int32_t prices[1] = {5};
    marker("X-14");
    shop_buy_cargo(ids, kinds, counts, prices, 10, 1);
    returned();
}

// X-15 (CP_274 F-6 (c)): ship_weapon_install into slot 10 and slot -1: FATAL_PORT before the slot's
// access.
static void install_case(const char *leaf, int16_t slot)
{
    if (!buy_begin(leaf, NULL, NULL)) {
        exit(98);
    }
    marker("X-15");
    ship_weapon_install(&g_world, &g_party, 50, slot, &g_rand);
    returned();
}

UTEST(shop_exit, X_15_install_slot_10)
{
    (void)utest_result;
    install_case("x15a", 10);
}

UTEST(shop_exit, X_15_install_slot_minus_1)
{
    (void)utest_result;
    install_case("x15b", -1);
}

// X-16 (CP_274 F-6 (c); GD:PD-49): ship_slot_template_read for id 49: FATAL_PORT before the open.
UTEST(shop_exit, X_16_template_id_49)
{
    (void)utest_result;
    if (!buy_begin("x16", NULL, NULL)) {
        exit(98);
    }
    SHIP_SLOT slot;
    memset(&slot, 0, sizeof slot);
    marker("X-16");
    (void)ship_slot_template_read(&slot, 49, &g_rand);
    returned();
}

// X-17 (CP_274 F-6 (c)): ship_hull_replace with a name of 31 bytes and no NUL: FATAL_PORT before
// the name's read.
UTEST(shop_exit, X_17_hull_name_no_nul)
{
    (void)utest_result;
    if (!buy_begin("x17", NULL, NULL)) {
        exit(98);
    }
    memset(g_world.game.ship.name, 'N', sizeof g_world.game.ship.name);
    marker("X-17");
    ship_hull_replace(&g_world, 4);
    returned();
}

// [DR-1.0.1 #275] ------------------------------------------------------------- SELL's exits

// The exits' SELL fixture (CP_275 §4 X-18 to X-29): BUY's x_buy (panel: the synthetic OPSF.MSH
// and BUYSTUFF.BTN of buystuff_n bytes), the SELL catalog and ship, and the stock file <upper>
// with sells; tw2 and tparty copies of g_world and g_party; member 0's slot 2 an item of type 0Ah.
static void x_sell(const char *leaf, bool panel, const char *upper, uint8_t sells)
{
    x_buy(leaf, panel, 0);
    INV_ITEM line = line_of(9, 1, 0, 0);
    if (!sell_setup() || !sell_file(upper, sells, 0, &line, 1)) {
        exit(98);
    }
    memcpy(&tw2, &g_world, sizeof tw2);
    memcpy(&tparty, &g_party, sizeof tparty);
}

// sell_list_add_items on tw2 over one item of category 2 (items[2]).
static void x_add_items(const char *id, ITEM it)
{
    static char *names[16];
    static uint8_t types[16];
    static int16_t slots[16];
    static int32_t prices[16];
    static ITEM items[16];
    memset(items, 0, sizeof items);
    items[2] = it;
    int32_t count = 0;
    marker(id);
    (void)sell_list_add_items(&tw2, 2, &count, names, types, slots, prices, items);
    returned();
}

// X-18 (F-14 (c)): sell_list_add_items at tw2's dock_port_slot 6: FATAL_PORT before the read.
UTEST(shop_exit, X_18_add_items_slot_6)
{
    (void)utest_result;
    x_sell("x18", false, "STR1.INV", 0x20);
    tw2.dgroup.dock_port_slot = 6;
    x_add_items("X-18", sitem(1, 0x0A, 1, 1, 10, "A"));
}

// X-19 (F-14 (a)): its name block refused: FATAL_PORT after the call.
UTEST(shop_exit, X_19_add_items_block)
{
    (void)utest_result;
    x_sell("x19", false, "STR1.INV", 0x20);
    mem_test_fail_alloc(1);
    x_add_items("X-19", sitem(1, 0x0A, 1, 1, 10, "A"));
}

// X-20 (F-14 (c)): a name (flags 1) and a generic name (flags 0) of 31 bytes without a NUL:
// FATAL_PORT before the copy.
UTEST(shop_exit, X_20_add_items_name)
{
    (void)utest_result;
    x_sell("x20a", false, "STR1.INV", 0x20);
    ITEM it = sitem(1, 0x0A, 2, 1, 10, "A");
    memset(it.name, 'N', sizeof it.name);
    x_add_items("X-20", it);
}

UTEST(shop_exit, X_20_add_items_generic)
{
    (void)utest_result;
    x_sell("x20b", false, "STR1.INV", 0x20);
    ITEM it = sitem(1, 0x0A, 1, 0, 10, "A");
    memset(it.generic_name, 'G', sizeof it.generic_name);
    x_add_items("X-20", it);
}

// shop_sell_apply on tw2 and tparty of one marked line (type, slot) for member, at <lower> with the
// hold of DEFAULT.CRG (two records).
static void x_apply(const char *id, const char *lower, uint8_t type, int16_t slot, int16_t member)
{
    CARGO hold[2] = {hrec(1, 1, 4000, 10, "A"), hrec(2, 2, 4000, 10, "B")};
    if (!sell_hold_put(2, hold, 2)) {
        exit(98);
    }
    FILEOBJ *f = file_open(lower, "r");
    if (f == NULL) {
        exit(98);
    }
    INV_HEADER hdr;
    (void)inv_header_read(&hdr, f);
    int16_t count = 0;
    CARGO *cargo = cargo_file_load("default.crg", &count);
    static ITEM items[16];
    int16_t marks[1] = {1};
    int16_t slots[1] = {slot};
    uint8_t types[1] = {type};
    int32_t prices[1] = {5};
    BorlandRand r = {AP_SEED};
    marker(id);
    shop_sell_apply(&tw2, &tparty, 1, marks, slots, types, prices, items, &hdr, f, cargo, &count,
                    member, &r);
    returned();
}

// X-21 (F-14 (c)): a marked line paid to member 10 and to -1: FATAL_PORT before the gold.
UTEST(shop_exit, X_21_apply_member_10)
{
    (void)utest_result;
    x_sell("x21a", false, "STR1.INV", 0x20);
    x_apply("X-21", "str1.inv", 0x15, 0, 10);
}

UTEST(shop_exit, X_21_apply_member_minus_1)
{
    (void)utest_result;
    x_sell("x21b", false, "STR1.INV", 0x20);
    x_apply("X-21", "str1.inv", 0x15, 0, -1);
}

// X-22 (F-14 (c)): an item slot of 16, a weapon slot of 10, a hold slot of the count (2):
// FATAL_PORT before the access.
UTEST(shop_exit, X_22_apply_item_slot_16)
{
    (void)utest_result;
    x_sell("x22a", false, "STR1.INV", 0x20);
    x_apply("X-22", "str1.inv", 4, 16, 0);
}

UTEST(shop_exit, X_22_apply_weapon_slot_10)
{
    (void)utest_result;
    x_sell("x22b", false, "DRY2.INV", 0x91);
    x_apply("X-22", "dry2.inv", 0x12, 10, 0);
}

UTEST(shop_exit, X_22_apply_hold_slot_count)
{
    (void)utest_result;
    x_sell("x22c", false, "WRH1.INV", 0x40);
    x_apply("X-22", "wrh1.inv", 0x14, 2, 0);
}

// X-23 (F-1): no STR99.INV: error_exit 162h.
UTEST(shop_exit, X_23_sell_no_stock_file)
{
    (void)utest_result;
    x_sell("x23", false, "STR1.INV", 0x20);
    marker("X-23");
    shop_sell(99, (char *)"str", 0);
    returned();
}

// X-24 (F-1): the items block refused: error_exit 15Bh.
UTEST(shop_exit, X_24_sell_items_block)
{
    (void)utest_result;
    x_sell("x24", false, "STR1.INV", 0x20);
    mem_test_fail_alloc(1);
    marker("X-24");
    shop_sell(1, (char *)"str", 0);
    returned();
}

// X-25 (F-14 (c)): our hull's picture 12, past the class names: FATAL_PORT before the read.
UTEST(shop_exit, X_25_sell_picture_12)
{
    (void)utest_result;
    x_sell("x25", false, "DRY1.INV", 0x01);
    g_world.game.ship.picture = 12;
    marker("X-25");
    shop_sell(1, (char *)"dry", 0);
    returned();
}

// X-26 (F-14 (c)): dock_port_slot 6 at our hull's price: FATAL_PORT before the read.
UTEST(shop_exit, X_26_sell_port_slot_6)
{
    (void)utest_result;
    x_sell("x26", false, "DRY1.INV", 0x01);
    g_world.dgroup.dock_port_slot = 6;
    marker("X-26");
    shop_sell(1, (char *)"dry", 0);
    returned();
}

// X-27 (F-14 (c)): a hold record's name of 31 bytes without a NUL: FATAL_PORT before the copy.
UTEST(shop_exit, X_27_sell_hold_name)
{
    (void)utest_result;
    x_sell("x27", false, "WRH1.INV", 0x40);
    CARGO rec = hrec(1, 1, 4000, 10, "A");
    memset(rec.name, 'C', sizeof rec.name);
    if (!sell_hold_put(1, &rec, 1)) {
        exit(98);
    }
    marker("X-27");
    shop_sell(1, (char *)"wrh", 0);
    returned();
}

// X-28 (F-14 (a); GD:PD-83): the hull's name block refused (the 7th block: the items, the five
// arrays, the name) and the first array refused (the 2nd): FATAL_PORT after the call.
UTEST(shop_exit, X_28_sell_name_block)
{
    (void)utest_result;
    x_sell("x28a", false, "DRY1.INV", 0x01);
    mem_test_fail_alloc(7);
    marker("X-28");
    shop_sell(1, (char *)"dry", 0);
    returned();
}

UTEST(shop_exit, X_28_sell_array)
{
    (void)utest_result;
    x_sell("x28b", false, "DRY1.INV", 0x01);
    mem_test_fail_alloc(2);
    marker("X-28");
    shop_sell(1, (char *)"dry", 0);
    returned();
}

// X-29 (F-9): an empty BUYSTUFF.BTN, one bare control: FATAL_PORT before its colour's write.
UTEST(shop_exit, X_29_sell_buystuff_bare)
{
    (void)utest_result;
    x_sell("x29", true, "DRY1.INV", 0x01);
    marker("X-29");
    shop_sell(1, (char *)"dry", 0);
    returned();
}

#endif

UTEST_STATE();

int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "space.shop needs SDL_VIDEO_DRIVER=dummy\n");
        return 2;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
