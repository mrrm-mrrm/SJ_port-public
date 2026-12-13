// [DR-1.0.1 #223] space.enemy (TA-1.0.1.8 §4.2, §4.3, §4.4, §8, §12 seam 3, AD-4, AD-17; TA-1.0.1
// §4.3 rule 2; GD-1.0.1 RL-1, RL-4, RL-5, RL-8; coding plan CP_223 §4): game/space's
// enemy_personality_roll, enemy_ship_roll, enemy_helm_roll, enemy_ship_options_roll,
// enemy_cargo_add and enemy_cargo_generate against SJ_decomp docs/game/sf3-encounters.md "The enemy
// ship, its helm and its cargo" and "Quirks" (its tables copied in below as literals and doc_
// models) and CP_223 F-1 to F-9's readings of the disassembly, written in as literals.
//
// Every case starts from the program images of engine/files, game/world and engine/util (begin),
// with SCRATCH/<leaf>/game an installation holding a synthetic ART/CARGO.CRG and
// SCRATCH/<leaf>/current the current game. The six run on a local World, scene state, SHIP and
// stream; every case asserts g_world, g_sf3 and g_rand unchanged (TA-1.0.1.8 AD-4, seam 3). Seeds
// come from the test's own Borland generator by the rolls a row names (a row whose seed is not
// found fails), and every row asserts the draws taken. Nothing expected is computed by src/.
//
// The synthetic CARGO.CRG: 213 records, record r with id = item = r, price 100, every
// port_percent 0 and byte j elsewhere (59r + 7j + 3) mod 256; records 60-75 carry the amount
// fixtures' prices and 80-85 the market fixtures (80-82 port_percent[2] -1, 84 port_percent[5] -1),
// outside every enemy range.
//
// Built a second time with SPACE_ENEMY_EXITS as test_space_enemy_exits, whose enemy_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/content/content.h"
#include "engine/files/files.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/space/space.h"
#include "game/world/world.h"
#include "host/host.h"

#include <stdarg.h>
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

// ------------------------------------------------------------------------------ the fixture

enum { CARGO_RECS = 213, AMOUNT_FIRST = 60, MARKET_FIRST = 80 };

// The amount fixtures' prices, records 60-75.
static const int32_t amount_prices[16] = {-1,     0,       5000,      16666,    16667,  49999,
                                          50000,  50001,   99999,     100000,   200000, 200001,
                                          850000, 1000000, 102400000, 102450000};

static uint8_t crg[CARGO_RECS * CARGO_SIZE];

static void put16(uint8_t *p, int32_t v)
{
    p[0] = (uint8_t)((uint32_t)v & 0xFFu);
    p[1] = (uint8_t)(((uint32_t)v >> 8) & 0xFFu);
}

static void put32(uint8_t *p, int32_t v)
{
    for (int b = 0; b < 4; b++) {
        p[b] = (uint8_t)(((uint32_t)v >> (8 * b)) & 0xFFu);
    }
}

// CRG.md's offsets.
enum { CRG_ID = 0x00, CRG_ITEM = 0x02, CRG_AMOUNT = 0x06, CRG_PRICE = 0x08, CRG_PORT = 0x0C };

static void crg_build(void)
{
    for (int r = 0; r < CARGO_RECS; r++) {
        uint8_t *p = &crg[(size_t)r * CARGO_SIZE];
        for (size_t j = 0; j < CARGO_SIZE; j++) {
            p[j] = (uint8_t)(59u * (unsigned)r + 7u * (unsigned)j + 3u);
        }
        put16(p + CRG_ID, r);
        put16(p + CRG_ITEM, r);
        put32(p + CRG_PRICE, 100);
        for (int m = 0; m < 6; m++) {
            put16(p + CRG_PORT + 2 * m, 0);
        }
    }
    for (int i = 0; i < 16; i++) {
        put32(&crg[(size_t)(AMOUNT_FIRST + i) * CARGO_SIZE + CRG_PRICE], amount_prices[i]);
    }
    for (int r = MARKET_FIRST; r <= MARKET_FIRST + 2; r++) {
        put16(&crg[(size_t)r * CARGO_SIZE + CRG_PORT + 2 * 2], -1);
    }
    put16(&crg[(size_t)(MARKET_FIRST + 4) * CARGO_SIZE + CRG_PORT + 2 * 5], -1);
}

static char root[PATH_LEN], game[PATH_LEN], art[PATH_LEN], cur[PATH_LEN];

// The local World, scene state, SHIP and stream the six run on; the globals' marks.
static World tw;
static Sf3SceneState ts;
static SHIP tsh;
static BorlandRand trng;
#ifndef SPACE_ENEMY_EXITS
static World mark_world;
static Sf3SceneState mark_sf3;
static uint32_t mark_rand;
#endif

// The three modules at their program image, SCRATCH/<leaf> fresh with installation (NULL: the
// synthetic one in game/) and current/ the current game; the locals zero but the sentinels
// (enemy_type EEh, market EEh, gold 7FFFFFFFh, helm EEh); the globals marked.
static void begin_with(const char *leaf, const char *installation)
{
    if (!host_init(true)) {
        exit(98);
    }
    files_reset();
    world_reset();
    util_reset();
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(game, sizeof game, "%s/game", root);
    snprintf(art, sizeof art, "%s/ART", game);
    snprintf(cur, sizeof cur, "%s/current", root);
    if (!host_remove_tree(root) || !host_make_dirs(art) || !host_make_dirs(cur)) {
        exit(98);
    }
    crg_build();
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/CARGO.CRG", art);
    if (!host_save_file(path, crg, sizeof crg) ||
        !content_set_installation(installation != NULL ? installation : game)) {
        exit(98);
    }
    FilesPlaces places = {NULL, cur};
    files_set_places(&places);
    memset(&tw, 0, sizeof tw);
    memset(&ts, 0, sizeof ts);
    memset(&tsh, 0, sizeof tsh);
    trng.seed = 1;
    tw.game.enemy_type = 0xEE;
    tw.enemy_crew.enemy_market = 0xEE;
    tw.enemy_crew.enemy_gold = 0x7FFFFFFF;
    tsh.helm = 0xEE;
#ifndef SPACE_ENEMY_EXITS
    memcpy(&mark_world, &g_world, sizeof mark_world);
    memcpy(&mark_sf3, &g_sf3, sizeof mark_sf3);
    mark_rand = g_rand.seed;
#endif
}

static void begin(const char *leaf) { begin_with(leaf, NULL); }

// OP.CRG opened "w" in the current game with init's n bytes written; NULL when it cannot be.
static FILEOBJ *op_open(const void *init, size_t n)
{
    FILEOBJ *f = file_open("op.crg", "w");
    if (f != NULL && n > 0) {
        file_write(f, init, (uint32_t)n);
    }
    return f;
}

#ifndef SPACE_ENEMY_EXITS

// Record r of the synthetic file.
static const uint8_t *rec_bytes(int r) { return &crg[(size_t)r * CARGO_SIZE]; }

static int32_t get32(const uint8_t *p)
{
    uint32_t u =
        (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    return u < 0x80000000u ? (int32_t)u : -(int32_t)~u - 1;
}

// ------------------------------------------------------------------------------ the generator

// Borland's generator, the test's own: the seed after n draws, the i-th draw (1-based) and its
// roll by k.
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

static uint32_t seed_after(uint32_t s, int n)
{
    for (int i = 0; i < n; i++) {
        s = lcg(s);
    }
    return s;
}

static int32_t draw_at(uint32_t seed, int i)
{
    return (int32_t)((seed_after(seed, i) >> 16) & 0x7FFF);
}

static int32_t roll_at(uint32_t seed, int i, int32_t k) { return draw_at(seed, i) * k / 0x8000; }

// A roll the found seed must give: draw i by k within lo to hi.
typedef struct Roll {
    int i;
    int32_t k, lo, hi;
} Roll;

enum { ROLLS_MAX = 8 };

// The first seed from 1 whose draws give every roll; 0 when none below the bound.
static uint32_t seed_for(const Roll *want, size_t n)
{
    for (uint32_t s = 1; s < 50000000u; s++) {
        bool ok = true;
        for (size_t j = 0; ok && j < n; j++) {
            int32_t r = roll_at(s, want[j].i, want[j].k);
            ok = r >= want[j].lo && r <= want[j].hi;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

// seed_for of n rolls given as n groups of four ints (i, k, lo, hi).
static uint32_t seed_of(int n, ...)
{
    Roll want[ROLLS_MAX];
    va_list ap;
    va_start(ap, n);
    for (int j = 0; j < n && j < ROLLS_MAX; j++) {
        want[j].i = va_arg(ap, int);
        want[j].k = va_arg(ap, int);
        want[j].lo = va_arg(ap, int);
        want[j].hi = va_arg(ap, int);
    }
    va_end(ap);
    return seed_for(want, (size_t)(n < ROLLS_MAX ? n : ROLLS_MAX));
}

// The seed whose first d100 is d, cached.
static uint32_t d100_seed(int d)
{
    static uint32_t cache[100];
    if (cache[d] == 0) {
        cache[d] = seed_of(1, 1, 100, d, d);
    }
    return cache[d];
}

// g_world, g_sf3 and g_rand as begin left them.
static bool globals_kept(void)
{
    bool ok = memcmp(&mark_world, &g_world, sizeof mark_world) == 0 &&
              memcmp(&mark_sf3, &g_sf3, sizeof mark_sf3) == 0 && mark_rand == g_rand.seed;
    if (!ok) {
        fprintf(stderr, "a global changed\n");
    }
    return ok;
}

// The current game's OP.CRG (the host file: TA-1.0.1 §4.3 rule 2) equal to want's n bytes.
static bool op_is(const uint8_t *want, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/OP.CRG", cur);
    size_t got_n = 0;
    uint8_t *got = host_load_file(path, &got_n);
    if (got == NULL) {
        fprintf(stderr, "OP.CRG: missing\n");
        return false;
    }
    bool ok = got_n == n && memcmp(got, want, n) == 0;
    if (!ok) {
        size_t at = 0;
        while (at < n && at < got_n && got[at] == want[at]) {
            at++;
        }
        fprintf(stderr, "OP.CRG: %zu bytes, want %zu; first difference at %zu\n", got_n, n, at);
    }
    host_free(got);
    return ok;
}

// OP.CRG's count word, -1 when it is missing or shorter.
static long op_word(void)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/OP.CRG", cur);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    long w = got != NULL && n >= 2 ? (long)(got[0] | (got[1] << 8)) : -1;
    host_free(got);
    return w;
}

// An expected OP.CRG: the word, then records with their amounts.
typedef struct Want {
    uint8_t b[2 + 40 * CARGO_SIZE];
    size_t n;
} Want;

static Want want;

static void want_word(int32_t word)
{
    put16(want.b, word);
    want.n = 2;
}

static void want_bytes(const uint8_t *p, size_t n)
{
    memcpy(want.b + want.n, p, n);
    want.n += n;
}

// Record r of the synthetic file with amount.
static void want_rec(int r, int32_t amount)
{
    uint8_t rec[CARGO_SIZE];
    memcpy(rec, rec_bytes(r), CARGO_SIZE);
    put16(rec + CRG_AMOUNT, amount);
    want_bytes(rec, CARGO_SIZE);
}

// ------------------------------------------------------------------- the doc's tables (models)

// sf3-encounters.md's personality table: per planet the bands (lo, hi, personality), deep space
// ninth; {-1, -1, -1} ends a row.
typedef struct DocBand {
    int lo, hi, p;
} DocBand;

static const DocBand doc_pers[9][9] = {
    {{0, 5, 11},
     {6, 15, 6},
     {16, 20, 5},
     {21, 30, 3},
     {31, 50, 4},
     {51, 60, 2},
     {61, 99, 1},
     {-1, -1, -1}},
    {{0, 5, 11},
     {6, 15, 6},
     {16, 20, 5},
     {21, 30, 3},
     {31, 50, 4},
     {51, 65, 2},
     {66, 99, 1},
     {-1, -1, -1}},
    {{0, 5, 11},
     {6, 15, 6},
     {16, 20, 5},
     {21, 35, 3},
     {36, 55, 4},
     {56, 75, 2},
     {76, 90, 10},
     {91, 99, 1},
     {-1, -1, -1}},
    {{0, 10, 11}, {11, 20, 6}, {21, 25, 3}, {26, 30, 4}, {31, 70, 2}, {71, 99, 1}, {-1, -1, -1}},
    {{0, 5, 11},
     {6, 15, 6},
     {16, 20, 5},
     {21, 30, 3},
     {31, 45, 4},
     {46, 60, 2},
     {61, 99, 1},
     {-1, -1, -1}},
    {{0, 5, 11},
     {6, 20, 6},
     {21, 25, 5},
     {26, 55, 3},
     {56, 65, 4},
     {66, 75, 2},
     {76, 85, 10},
     {86, 99, 1},
     {-1, -1, -1}},
    {{0, 5, 11},
     {6, 25, 6},
     {26, 30, 5},
     {31, 45, 3},
     {46, 80, 4},
     {81, 90, 2},
     {91, 99, 1},
     {-1, -1, -1}},
    {{0, 5, 11},
     {6, 15, 6},
     {16, 20, 5},
     {21, 30, 3},
     {31, 40, 4},
     {41, 55, 2},
     {56, 99, 1},
     {-1, -1, -1}},
    {{0, 5, 11},
     {6, 15, 6},
     {16, 20, 5},
     {21, 45, 3},
     {46, 75, 4},
     {76, 85, 2},
     {86, 99, 1},
     {-1, -1, -1}},
};

enum { ANADIA = 0, TORIL = 2, KARPRI = 3, CHANDOS = 4, GLYTH = 5, HCATHA = 7, DEEP = 8 };

static int doc_band(const DocBand *row, int d)
{
    for (int i = 0; row[i].lo >= 0; i++) {
        if (d >= row[i].lo && d <= row[i].hi) {
            return row[i].p;
        }
    }
    return -1;
}

// The doc's personality of table t with no override: the band, a 6, 7 or 9 re-rolled to 7 (0-15),
// 6 (16-55) or 9 (56-99); the draws in *draws.
static int doc_personality(int t, uint32_t seed, int *draws)
{
    int p = doc_band(doc_pers[t], roll_at(seed, 1, 100));
    *draws = 1;
    if (p == 6 || p == 7 || p == 9) {
        int d = roll_at(seed, 2, 100);
        p = d <= 15 ? 7 : d <= 55 ? 6 : 9;
        *draws = 2;
    }
    return p;
}

// The doc's undead kinds by a d100.
static const DocBand doc_undead[9] = {{0, 2, 19},   {3, 5, 20},   {6, 15, 21},
                                      {16, 20, 22}, {21, 30, 23}, {31, 50, 24},
                                      {51, 70, 25}, {71, 99, 26}, {-1, -1, -1}};

// The doc's "type 5 (0-x), 7 (..y), 8 (30 %) / 0" on a d100 d, the 30 % its own draw.
static int doc_type_5780(uint32_t seed, int *n, int d, int last5, int last7)
{
    if (d <= last5) {
        return 5;
    }
    if (d <= last7) {
        return 7;
    }
    return roll_at(seed, ++*n, 100) < 30 ? 8 : 0;
}

// The doc's neogi type: 6 (30 %) or 3.
static int doc_neogi(uint32_t seed, int *n) { return roll_at(seed, ++*n, 100) < 30 ? 6 : 3; }

// The doc's ship table (sf3-encounters.md "The ship and crew kind"), no override: the type, *kind
// and *draws.
static int doc_ship(int pers, uint32_t seed, int *kind, int *draws)
{
    int n = 1;
    int type = roll_at(seed, 1, 8);
    for (;;) {
        switch (pers) {
        case 0:
        case 1:
        case 11: {
            int d = roll_at(seed, ++n, 100);
            *kind = roll_at(seed, ++n, 5);
            int last5 = pers == 11 ? 20 : 15;
            int last7 = pers == 11 ? 40 : 25;
            int last8 = pers == 11 ? 90 : 50;
            if (d <= last8) {
                type = doc_type_5780(seed, &n, d, last5, last7);
            } else {
                type = roll_at(seed, ++n, 100) < 20 ? 9 : 4;
            }
            *draws = n;
            return type;
        }
        case 2:
        case 10:
            *kind = 3;
            *draws = n;
            return 2;
        case 3: {
            int d = roll_at(seed, ++n, 100);
            if (d >= 56) {
                *kind = 12;
                type = 1;
            } else if (d >= 26) {
                *kind = 15;
                type = doc_neogi(seed, &n);
            } else if (d >= 11) {
                *kind = 0;
                int d2 = roll_at(seed, ++n, 100);
                type = doc_type_5780(seed, &n, d2, 25, 60);
            } else if (d >= 6) {
                *kind = 6;
                type = 5;
            } else {
                *kind = roll_at(seed, ++n, 12);
                type = 5;
            }
            *draws = n;
            return type;
        }
        case 4: {
            int d = roll_at(seed, ++n, 100);
            if (d >= 61) {
                *kind = 0;
                int d2 = roll_at(seed, ++n, 100);
                type = doc_type_5780(seed, &n, d2, 25, 75);
            } else if (d >= 41) {
                *kind = 12;
                type = 1;
            } else if (d >= 26) {
                *kind = 6;
                int d2 = roll_at(seed, ++n, 100);
                type = doc_type_5780(seed, &n, d2, 20, 50);
            } else if (d >= 16) {
                *kind = roll_at(seed, ++n, 11);
                int d2 = roll_at(seed, ++n, 100);
                type = doc_type_5780(seed, &n, d2, 20, 50);
            } else if (d >= 6) {
                *kind = 15;
                type = doc_neogi(seed, &n);
            } else {
                pers = 5;
                continue;
            }
            *draws = n;
            return type;
        }
        case 5:
            *kind = doc_band(doc_undead, roll_at(seed, ++n, 100));
            *draws = n;
            return type;
        case 6:
        case 8:
            *kind = 0;
            *draws = n;
            return type;
        default: { // 7, 9
            int d = roll_at(seed, ++n, 100);
            if (d >= 51) {
                pers = 4;
            } else if (d >= 31) {
                pers = 3;
            } else if (d >= 11) {
                *kind = 15;
                type = doc_neogi(seed, &n);
                *draws = n;
                return type;
            } else {
                pers = 5;
            }
            break;
        }
        }
    }
}

// The doc's helm: hull_max below 50 by a d100 (0-70 4, 71-79 10, 80 7, 81-99 3), then illithids
// 90 % 6, neogi 70 % 7; else 4; personalities 6 and 7 none.
static int doc_helm(int hull_max, int kind, int pers, uint32_t seed, int *draws)
{
    int helm = 4;
    int n = 0;
    if (hull_max < 50) {
        int d = roll_at(seed, ++n, 100);
        helm = d <= 70 ? 4 : d <= 79 ? 10 : d == 80 ? 7 : 3;
        if (kind == 12 && roll_at(seed, ++n, 100) < 90) {
            helm = 6;
        } else if (kind == 15 && roll_at(seed, ++n, 100) < 70) {
            helm = 7;
        }
    }
    if (pers == 6 || pers == 7) {
        helm = 0;
    }
    *draws = n;
    return helm;
}

// ------------------------------------------------------------------------------ PR: personality

// The image a loaded planet holds; never read.
static uint8_t dummy_image;

// Table t's planet: planet_count 8 and t's image alone; deep space none.
static void table_set(int t)
{
    memset(ts.planet_images, 0, sizeof ts.planet_images);
    tw.dgroup.planet_count = 8;
    if (t < 8) {
        ts.planet_images[t] = &dummy_image;
    }
}

// One personality roll on seed against want and its draws; tw and ts unchanged.
static bool pers_is(uint32_t seed, int want_p, int want_draws)
{
    World before_w;
    Sf3SceneState before_s;
    memcpy(&before_w, &tw, sizeof before_w);
    memcpy(&before_s, &ts, sizeof before_s);
    trng.seed = seed;
    int16_t p = enemy_personality_roll(&tw, &ts, &trng);
    bool ok = seed != 0 && p == want_p && trng.seed == seed_after(seed, want_draws) &&
              memcmp(&before_w, &tw, sizeof before_w) == 0 &&
              memcmp(&before_s, &ts, sizeof before_s) == 0;
    if (!ok) {
        fprintf(stderr, "seed %lu: personality %d, want %d (%d draws)\n", (unsigned long)seed,
                (int)p, want_p, want_draws);
    }
    return ok;
}

// PR-1: each table at every band's bound (lo - 1 and lo), 0 and 99, against the doc; a 6 draws
// again. KARPRI 20 is 6 then re-rolled, 21 is 3.
UTEST(enemy, PR_1_tables)
{
    begin("pr1");
    size_t rows = 0;
    for (int t = 0; t < 9; t++) {
        table_set(t);
        for (int b = 0; doc_pers[t][b].lo >= 0; b++) {
            int lo = doc_pers[t][b].lo;
            int ds[4] = {lo - 1, lo, 0, 99};
            for (int k = 0; k < 4; k++) {
                if (ds[k] < 0) {
                    continue;
                }
                uint32_t seed = d100_seed(ds[k]);
                ASSERT_NE(0u, seed);
                int draws = 0;
                int p = doc_personality(t, seed, &draws);
                EXPECT_TRUE(pers_is(seed, p, draws));
                rows++;
            }
        }
    }
    EXPECT_GT(N(rows), N(200));
    table_set(KARPRI);
    EXPECT_EQ(6, doc_band(doc_pers[KARPRI], 20));
    EXPECT_TRUE(pers_is(d100_seed(21), 3, 1));
    int d2 = roll_at(d100_seed(20), 2, 100);
    EXPECT_TRUE(pers_is(d100_seed(20), d2 <= 15 ? 7 : d2 <= 55 ? 6 : 9, 2));
    EXPECT_TRUE(globals_kept());
}

// PR-2: the walk: images at 3 and 6 (KARPRI's); at 7 (H'CATHA's); count 0 (ANADIA's); count 3,
// 7 and 8 with none (KARPRI's, H'CATHA's, deep space's); count 9 with an image at 4 (CHANDOS's, no
// fatal); every d100 0-99 against that table.
UTEST(enemy, PR_2_walk)
{
    static const struct {
        uint8_t count;
        int img1, img2, table;
    } walks[7] = {{8, 3, 6, KARPRI},   {8, 7, -1, HCATHA}, {0, -1, -1, ANADIA}, {3, -1, -1, KARPRI},
                  {7, -1, -1, HCATHA}, {8, -1, -1, DEEP},  {9, 4, -1, CHANDOS}};
    begin("pr2");
    for (size_t w = 0; w < COUNT(walks); w++) {
        memset(ts.planet_images, 0, sizeof ts.planet_images);
        tw.dgroup.planet_count = walks[w].count;
        if (walks[w].img1 >= 0) {
            ts.planet_images[walks[w].img1] = &dummy_image;
        }
        if (walks[w].img2 >= 0) {
            ts.planet_images[walks[w].img2] = &dummy_image;
        }
        for (int d = 0; d < 100; d++) {
            uint32_t seed = d100_seed(d);
            ASSERT_NE(0u, seed);
            int draws = 0;
            int p = doc_personality(walks[w].table, seed, &draws);
            EXPECT_TRUE(pers_is(seed, p, draws));
        }
    }
    EXPECT_TRUE(globals_kept());
}

// PR-3: ANADIA's d100 70 (personality 1) under each override, both ways; a 6 with the asteroid
// field (no re-roll) and with story 3 (re-rolled, then 6).
UTEST(enemy, PR_3_overrides)
{
    static const struct {
        uint8_t asteroid, me, flags;
        int16_t stage, trigger, arg;
        int d, want, draws;
    } rows[] = {
        {1, 0, 0x00, 0, 0, 0, 70, 4, 1}, {0, 1, 0x80, 0, 0, 0, 70, 5, 1},
        {0, 1, 0xA0, 0, 0, 0, 70, 5, 1}, {0, 1, 0x20, 0, 0, 0, 70, 3, 1},
        {0, 1, 0x40, 0, 0, 0, 70, 3, 1}, {0, 1, 0x00, 0, 0, 0, 70, 4, 1},
        {0, 1, 0x1F, 0, 0, 0, 70, 4, 1}, {0, 0, 0x80, 0, 0, 0, 70, 1, 1},
        {1, 1, 0x80, 0, 0, 0, 70, 5, 1}, {0, 0, 0x00, 1, 1, 0, 70, 4, 1},
        {0, 0, 0x00, 1, 0, 0, 70, 1, 1}, {0, 0, 0x00, 2, 1, 0, 70, 1, 1},
        {0, 1, 0x80, 1, 1, 0, 70, 4, 1}, {0, 0, 0x00, 3, 0, 1, 70, 6, 1},
        {0, 0, 0x00, 3, 0, 0, 70, 1, 1}, {0, 0, 0x00, 4, 0, 1, 70, 1, 1},
        {1, 0, 0x00, 0, 0, 0, 6, 4, 1},  {0, 0, 0x00, 3, 0, 1, 6, 6, 2},
    };
    begin("pr3");
    for (size_t i = 0; i < COUNT(rows); i++) {
        table_set(ANADIA);
        tw.dgroup.in_asteroid_field = rows[i].asteroid;
        tw.game.mission_encounter = rows[i].me;
        tw.game.mission.flags = rows[i].flags;
        tw.dgroup.story_stage = rows[i].stage;
        tw.dgroup.story_trigger = rows[i].trigger;
        tw.dgroup.story_arg = rows[i].arg;
        uint32_t seed = d100_seed(rows[i].d);
        ASSERT_NE(0u, seed);
        EXPECT_TRUE(pers_is(seed, rows[i].want, rows[i].draws));
    }
    EXPECT_TRUE(globals_kept());
}

// PR-4: seeds 1-2000 on each table with no override, against the doc: never 0 or 8, 10 only in
// TORIL and GLYTH, KARPRI never 5, the union {1, 2, 3, 4, 5, 6, 7, 9, 10, 11}.
UTEST(enemy, PR_4_seeds)
{
    begin("pr4");
    uint32_t seen = 0;
    for (int t = 0; t < 9; t++) {
        table_set(t);
        for (uint32_t s = 1; s <= 2000; s++) {
            int draws = 0;
            int want_p = doc_personality(t, s, &draws);
            trng.seed = s;
            int16_t p = enemy_personality_roll(&tw, &ts, &trng);
            EXPECT_EQ(N(want_p), N(p));
            EXPECT_EQ(N(seed_after(s, draws)), N(trng.seed));
            EXPECT_TRUE(p != 0 && p != 8);
            EXPECT_TRUE(p != 10 || t == TORIL || t == GLYTH);
            EXPECT_TRUE(p != 5 || t != KARPRI);
            if (p >= 0 && p < 32) {
                seen |= 1u << p;
            }
        }
    }
    EXPECT_EQ(N(0x0EFEu), N(seen)); // 1-7, 9, 10, 11
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------------------------ SR: ship roll

// One ship roll of pers on seed against the doc's table (no override): type, kind, draws, and
// enemy_type kept.
static bool ship_is_doc(int pers, uint32_t seed)
{
    tw.game.enemy_type = 0xEE;
    trng.seed = seed;
    int16_t kind = 0x7777;
    int16_t type = enemy_ship_roll(&tw, (int16_t)pers, &kind, &trng);
    int want_kind = -1;
    int draws = 0;
    int want_type = doc_ship(pers, seed, &want_kind, &draws);
    bool ok = seed != 0 && type == want_type && kind == want_kind &&
              trng.seed == seed_after(seed, draws) && tw.game.enemy_type == 0xEE;
    if (!ok) {
        fprintf(stderr, "personality %d seed %lu: type %d kind %d, want %d %d (%d draws)\n", pers,
                (unsigned long)seed, (int)type, (int)kind, want_type, want_kind, draws);
    }
    return ok;
}

// One ship roll of pers on seed: type, kind, draws and enemy_type literal.
static bool ship_is(int pers, uint32_t seed, int want_type, int want_kind, int draws,
                    int enemy_type)
{
    trng.seed = seed;
    int16_t kind = 0x7777;
    int16_t type = enemy_ship_roll(&tw, (int16_t)pers, &kind, &trng);
    bool ok = seed != 0 && type == want_type && kind == want_kind &&
              trng.seed == seed_after(seed, draws) && tw.game.enemy_type == enemy_type;
    if (!ok) {
        fprintf(stderr, "personality %d seed %lu: type %d kind %d enemy_type %d, want %d %d %d\n",
                pers, (unsigned long)seed, (int)type, (int)kind, (int)tw.game.enemy_type, want_type,
                want_kind, enemy_type);
    }
    return ok;
}

// SR-1: 6 and 8 keep the random type (draw 0 and 7), kind 0, one draw, enemy_type kept.
UTEST(enemy, SR_1_six_eight)
{
    begin("sr1");
    static const int pers[2] = {6, 8};
    static const int types[2] = {0, 7};
    for (int p = 0; p < 2; p++) {
        for (int t = 0; t < 2; t++) {
            uint32_t seed = seed_of(1, 1, 8, types[t], types[t]);
            ASSERT_NE(0u, seed);
            EXPECT_TRUE(ship_is(pers[p], seed, types[t], 0, 1, 0xEE));
        }
    }
    EXPECT_TRUE(globals_kept());
}

// SR-2: 0, 1 and 11 at their bounds (draw 2), with the kind (draw 3) 0 or 4 and the 30 % / 20 %
// roll (draw 4) at 29/30 and 19/20.
UTEST(enemy, SR_2_human_races)
{
    begin("sr2");
    static const int d01[8] = {0, 15, 16, 25, 26, 50, 51, 99};
    static const int d11[8] = {0, 20, 21, 40, 41, 90, 91, 99};
    static const int pers[3] = {0, 1, 11};
    size_t rows = 0;
    for (int pi = 0; pi < 3; pi++) {
        const int *ds = pers[pi] == 11 ? d11 : d01;
        int third = pers[pi] == 11 ? 41 : 26; // the first roll of the 30 % band
        int fourth = pers[pi] == 11 ? 91 : 51;
        for (int i = 0; i < 8; i++) {
            int d = ds[i];
            int k = i % 2 == 0 ? 0 : 4;
            if (d < third) {
                uint32_t seed = seed_of(2, 2, 100, d, d, 3, 5, k, k);
                EXPECT_TRUE(ship_is_doc(pers[pi], seed));
                rows++;
                continue;
            }
            int r4a = d < fourth ? 29 : 19;
            for (int r = r4a; r <= r4a + 1; r++) {
                uint32_t seed = seed_of(3, 2, 100, d, d, 3, 5, k, k, 4, 100, r, r);
                EXPECT_TRUE(ship_is_doc(pers[pi], seed));
                rows++;
            }
        }
    }
    EXPECT_EQ(N(36), N(rows));
    // Literals: 0's 15 a hammership and 16 a squid ship; 51-99 with 19 a dragonfly, 20 a
    // tradesman; 11's 41-90 with 29 a war galley, 30 a galleon; the kind draw 4 a dwarf.
    EXPECT_TRUE(ship_is(0, seed_of(2, 2, 100, 15, 15, 3, 5, 4, 4), 5, 4, 3, 0xEE));
    EXPECT_TRUE(ship_is(0, seed_of(2, 2, 100, 16, 16, 3, 5, 0, 0), 7, 0, 3, 0xEE));
    EXPECT_TRUE(ship_is(1, seed_of(3, 2, 100, 51, 51, 3, 5, 0, 0, 4, 100, 19, 19), 9, 0, 4, 0xEE));
    EXPECT_TRUE(ship_is(1, seed_of(3, 2, 100, 99, 99, 3, 5, 0, 0, 4, 100, 20, 20), 4, 0, 4, 0xEE));
    EXPECT_TRUE(ship_is(11, seed_of(3, 2, 100, 90, 90, 3, 5, 0, 0, 4, 100, 29, 29), 8, 0, 4, 0xEE));
    EXPECT_TRUE(ship_is(11, seed_of(3, 2, 100, 41, 41, 3, 5, 0, 0, 4, 100, 30, 30), 0, 0, 4, 0xEE));
    EXPECT_TRUE(globals_kept());
}

// SR-3: 2 and 10: elves in THE INVINCIBLE, one draw.
UTEST(enemy, SR_3_elves)
{
    begin("sr3");
    for (uint32_t s = 1; s <= 20; s++) {
        EXPECT_TRUE(ship_is(2, s, 2, 3, 1, 0xEE));
        EXPECT_TRUE(ship_is(10, s, 2, 3, 1, 0xEE));
    }
    EXPECT_TRUE(globals_kept());
}

// SR-4: 3 at 5/6, 10/11, 25/26, 55/56; in 11-25 the second d100 at 25/26, 60/61 and the 30 % at
// 29/30; in 26-55 the 30 % at 29/30. 0-5 a type 5 whatever the kind (the reused roll).
UTEST(enemy, SR_4_three)
{
    begin("sr4");
    static const struct {
        int n;
        Roll r[3];
    } rows[] = {
        {1, {{2, 100, 0, 0}}},
        {2, {{2, 100, 5, 5}, {3, 12, 11, 11}}},
        {1, {{2, 100, 6, 6}}},
        {1, {{2, 100, 10, 10}}},
        {2, {{2, 100, 11, 11}, {3, 100, 25, 25}}},
        {2, {{2, 100, 25, 25}, {3, 100, 26, 26}}},
        {2, {{2, 100, 11, 11}, {3, 100, 60, 60}}},
        {3, {{2, 100, 25, 25}, {3, 100, 61, 61}, {4, 100, 29, 29}}},
        {3, {{2, 100, 11, 11}, {3, 100, 99, 99}, {4, 100, 30, 30}}},
        {2, {{2, 100, 26, 26}, {3, 100, 29, 29}}},
        {2, {{2, 100, 55, 55}, {3, 100, 30, 30}}},
        {1, {{2, 100, 56, 56}}},
        {1, {{2, 100, 99, 99}}},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        uint32_t seed = seed_for(rows[i].r, (size_t)rows[i].n);
        EXPECT_TRUE(ship_is_doc(3, seed));
    }
    EXPECT_TRUE(ship_is(3, seed_of(2, 2, 100, 5, 5, 3, 12, 11, 11), 5, 11, 3, 0xEE));
    EXPECT_TRUE(ship_is(3, seed_of(2, 2, 100, 0, 0, 3, 12, 0, 0), 5, 0, 3, 0xEE));
    EXPECT_TRUE(ship_is(3, seed_of(1, 2, 100, 10, 10), 5, 6, 2, 0xEE));
    EXPECT_TRUE(ship_is(3, seed_of(1, 2, 100, 56, 56), 1, 12, 2, 0xEE));
    EXPECT_TRUE(ship_is(3, seed_of(2, 2, 100, 26, 26, 3, 100, 29, 29), 6, 15, 3, 0xEE));
    EXPECT_TRUE(ship_is(3, seed_of(2, 2, 100, 55, 55, 3, 100, 30, 30), 3, 15, 3, 0xEE));
    EXPECT_TRUE(globals_kept());
}

// SR-5: 4 at 5/6, 15/16, 25/26, 40/41, 60/61 and the inner bounds; 16-25 draws the kind by 11
// before the type's d100; 0-5 goes on as 5 with the first draw's type.
UTEST(enemy, SR_5_four)
{
    begin("sr5");
    static const struct {
        int n;
        Roll r[4];
    } rows[] = {
        {1, {{2, 100, 5, 5}}},
        {2, {{2, 100, 6, 6}, {3, 100, 29, 29}}},
        {2, {{2, 100, 15, 15}, {3, 100, 30, 30}}},
        {3, {{2, 100, 16, 16}, {3, 11, 10, 10}, {4, 100, 20, 20}}},
        {3, {{2, 100, 25, 25}, {3, 11, 0, 0}, {4, 100, 21, 21}}},
        {3, {{2, 100, 16, 16}, {4, 100, 50, 50}, {3, 11, 5, 5}}},
        {3, {{2, 100, 25, 25}, {4, 100, 51, 51}, {5, 100, 29, 29}}},
        {2, {{2, 100, 26, 26}, {3, 100, 20, 20}}},
        {2, {{2, 100, 40, 40}, {3, 100, 21, 21}}},
        {2, {{2, 100, 26, 26}, {3, 100, 50, 50}}},
        {3, {{2, 100, 40, 40}, {3, 100, 51, 51}, {4, 100, 30, 30}}},
        {1, {{2, 100, 41, 41}}},
        {1, {{2, 100, 60, 60}}},
        {2, {{2, 100, 61, 61}, {3, 100, 25, 25}}},
        {2, {{2, 100, 99, 99}, {3, 100, 26, 26}}},
        {2, {{2, 100, 61, 61}, {3, 100, 75, 75}}},
        {3, {{2, 100, 61, 61}, {3, 100, 76, 76}, {4, 100, 29, 29}}},
        {3, {{2, 100, 99, 99}, {3, 100, 99, 99}, {4, 100, 30, 30}}},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        uint32_t seed = seed_for(rows[i].r, (size_t)rows[i].n);
        EXPECT_TRUE(ship_is_doc(4, seed));
    }
    // 0-5: an undead kind by the next d100 (20 ghasts' 16-20), the first draw's type (3).
    EXPECT_TRUE(ship_is(4, seed_of(3, 1, 8, 3, 3, 2, 100, 5, 5, 3, 100, 16, 16), 3, 22, 3, 0xEE));
    // 16-25: the kind by 11 (draw 3) before the type's d100 (draw 4).
    EXPECT_TRUE(ship_is(4, seed_of(3, 2, 100, 16, 16, 3, 11, 7, 7, 4, 100, 20, 20), 5, 7, 4, 0xEE));
    EXPECT_TRUE(ship_is(4, seed_of(1, 2, 100, 41, 41), 1, 12, 2, 0xEE));
    EXPECT_TRUE(globals_kept());
}

// SR-6: 5 at its bounds: the undead kinds 19-26, the first draw's type, two draws.
UTEST(enemy, SR_6_five)
{
    begin("sr6");
    static const int ds[14] = {2, 3, 5, 6, 15, 16, 20, 21, 30, 31, 50, 51, 70, 71};
    static const int kinds[14] = {19, 20, 20, 21, 21, 22, 22, 23, 23, 24, 24, 25, 25, 26};
    for (int i = 0; i < 14; i++) {
        int t = i % 8;
        uint32_t seed = seed_of(2, 1, 8, t, t, 2, 100, ds[i], ds[i]);
        EXPECT_TRUE(ship_is(5, seed, t, kinds[i], 2, 0xEE));
        EXPECT_TRUE(ship_is_doc(5, seed));
    }
    EXPECT_TRUE(globals_kept());
}

// SR-7: 7 and 9 at 10/11, 30/31, 50/51, each with the later pass's rolls named: 0-10 as 5, 11-30
// neogi, 31-50 as 3, 51-99 as 4.
UTEST(enemy, SR_7_seven_nine)
{
    begin("sr7");
    static const struct {
        int n;
        Roll r[4];
    } rows[] = {
        {2, {{2, 100, 10, 10}, {3, 100, 70, 70}}},
        {2, {{2, 100, 11, 11}, {3, 100, 29, 29}}},
        {2, {{2, 100, 30, 30}, {3, 100, 30, 30}}},
        {2, {{2, 100, 31, 31}, {3, 100, 56, 56}}},
        {3, {{2, 100, 50, 50}, {3, 100, 26, 26}, {4, 100, 29, 29}}},
        {2, {{2, 100, 51, 51}, {3, 100, 41, 41}}},
        {3, {{2, 100, 99, 99}, {3, 100, 5, 5}, {4, 100, 0, 0}}},
        {3, {{2, 100, 51, 51}, {3, 100, 61, 61}, {4, 100, 25, 25}}},
    };
    for (int p = 7; p <= 9; p += 2) {
        for (size_t i = 0; i < COUNT(rows); i++) {
            uint32_t seed = seed_for(rows[i].r, (size_t)rows[i].n);
            EXPECT_TRUE(ship_is_doc(p, seed));
        }
    }
    // Literals: 10 then 70 spectres (25) in the first draw's type; 31 then 56 illithids in type 1;
    // 51 then 41 illithids in type 1; 11 then 29 neogi in a deathspider.
    EXPECT_TRUE(ship_is(7, seed_of(3, 1, 8, 2, 2, 2, 100, 10, 10, 3, 100, 70, 70), 2, 25, 3, 0xEE));
    EXPECT_TRUE(ship_is(9, seed_of(2, 2, 100, 31, 31, 3, 100, 56, 56), 1, 12, 3, 0xEE));
    EXPECT_TRUE(ship_is(7, seed_of(2, 2, 100, 51, 51, 3, 100, 41, 41), 1, 12, 3, 0xEE));
    EXPECT_TRUE(ship_is(9, seed_of(2, 2, 100, 11, 11, 3, 100, 29, 29), 6, 15, 3, 0xEE));
    EXPECT_TRUE(globals_kept());
}

// SR-8: the overrides on personality 6 with the random type 4 (draw 1), each both ways.
UTEST(enemy, SR_8_overrides)
{
    static const struct {
        uint8_t me, flags;
        int16_t ship_type, stage, trigger, arg, count;
        int d2; // the mission's 25 % roll, -1 none
        int type, kind, draws, enemy_type;
    } rows[] = {
        {1, 0x00, 254, 0, 0, 0, 0, -1, 254, 0, 1, 0xEE},
        {1, 0x00, 255, 0, 0, 0, 0, -1, 4, 0, 1, 0xEE},
        {1, 0x20, 255, 0, 0, 0, 0, 24, 6, 15, 2, 3},
        {1, 0x20, 255, 0, 0, 0, 0, 25, 3, 15, 2, 3},
        {1, 0x20, 9, 0, 0, 0, 0, -1, 9, 15, 1, 3},
        {0, 0x20, 9, 0, 0, 0, 0, -1, 4, 0, 1, 0xEE},
        {0, 0x00, 0, 1, 1, 0, 0, -1, 5, 0, 1, 4},
        {0, 0x00, 0, 1, 0, 0, 0, -1, 4, 0, 1, 0xEE},
        {0, 0x00, 0, 5, 0, 0, 1, -1, 6, 15, 1, 3},
        {0, 0x00, 0, 5, 0, 0, 0, -1, 4, 0, 1, 0xEE},
        {0, 0x00, 0, 6, 0, 1, 0, -1, 6, 15, 1, 3},
        {0, 0x00, 0, 6, 0, 0, 0, -1, 4, 0, 1, 0xEE},
        {0, 0x00, 0, 7, 0, 1, 4, -1, 3, 15, 1, 3},
        {0, 0x00, 0, 7, 0, 1, 5, -1, 6, 15, 1, 3},
        {0, 0x00, 0, 7, 0, 1, 6, -1, 10, 15, 1, 3},
        {0, 0x00, 0, 7, 0, 1, 7, -1, 6, 15, 1, 3},
        {0, 0x00, 0, 7, 0, 0, 4, -1, 4, 0, 1, 0xEE},
        {0, 0x00, 0, 9, 0, 0, 0, -1, 2, 3, 1, 2},
        {1, 0x20, 9, 9, 0, 0, 0, -1, 2, 3, 1, 2},
        {0, 0x00, 0, 8, 1, 1, 1, -1, 4, 0, 1, 0xEE},
    };
    begin("sr8");
    for (size_t i = 0; i < COUNT(rows); i++) {
        tw.game.enemy_type = 0xEE;
        tw.game.mission_encounter = rows[i].me;
        tw.game.mission.flags = rows[i].flags;
        tw.game.mission.ship_type = rows[i].ship_type;
        tw.dgroup.story_stage = rows[i].stage;
        tw.dgroup.story_trigger = rows[i].trigger;
        tw.dgroup.story_arg = rows[i].arg;
        tw.dgroup.story_count = rows[i].count;
        uint32_t seed = rows[i].d2 < 0 ? seed_of(1, 1, 8, 4, 4)
                                       : seed_of(2, 1, 8, 4, 4, 2, 100, rows[i].d2, rows[i].d2);
        EXPECT_TRUE(
            ship_is(6, seed, rows[i].type, rows[i].kind, rows[i].draws, rows[i].enemy_type));
    }
    EXPECT_TRUE(globals_kept());
}

// SR-9: a personality outside 0-11 with an override that sets the kind is determined (F-2): 12
// with story 9, -1 with story 1's trigger; one draw each.
UTEST(enemy, SR_9_outside)
{
    begin("sr9");
    tw.dgroup.story_stage = 9;
    EXPECT_TRUE(ship_is(12, 7, 2, 3, 1, 2));
    tw.game.enemy_type = 0xEE;
    tw.dgroup.story_stage = 1;
    tw.dgroup.story_trigger = 1;
    EXPECT_TRUE(ship_is(-1, 7, 5, 0, 1, 4));
    EXPECT_TRUE(globals_kept());
}

// SR-10: 3000 spread seeds on personalities 0-11 against the doc: never kind 13, each kind within
// its personality's literal set, the union {0-12, 15, 19-26}; then with each override that sets the
// kind, the kind 0, 3 or 15.
UTEST(enemy, SR_10_kinds)
{
    static const uint32_t sets[12] = {0x1Fu,
                                      0x1Fu,
                                      1u << 3,
                                      0x1FFFu | 1u << 15,
                                      0x7FFu | 1u << 12 | 1u << 15 | 0xFFu << 19,
                                      0xFFu << 19,
                                      1u,
                                      0x1FFFu | 1u << 15 | 0xFFu << 19,
                                      1u,
                                      0x1FFFu | 1u << 15 | 0xFFu << 19,
                                      1u << 3,
                                      0x1Fu};
    begin("sr10");
    uint32_t seen = 0;
    // Seeds 1-3000 spread over the generator by Knuth's multiplier: consecutive small seeds give
    // correlated second and third draws (with them personality 3's 0-5 never draws kind 11).
    for (uint32_t s = 1; s <= 3000; s++) {
        uint32_t seed = s * 2654435761u;
        for (int p = 0; p < 12; p++) {
            tw.game.enemy_type = 0xEE;
            trng.seed = seed;
            int16_t kind = 0x7777;
            (void)enemy_ship_roll(&tw, (int16_t)p, &kind, &trng);
            EXPECT_NE(N(13), N(kind));
            EXPECT_TRUE(kind >= 0 && kind < 32 && (sets[p] & (1u << kind)) != 0);
            if (kind >= 0 && kind < 32) {
                seen |= 1u << kind;
            }
            if (s <= 500) {
                EXPECT_TRUE(ship_is_doc(p, seed));
            }
        }
    }
    EXPECT_EQ(N(0x1FFFu | 1u << 15 | 0xFFu << 19), N(seen));
    for (int o = 0; o < 6; o++) {
        for (uint32_t s = 1; s <= 200; s++) {
            for (int p = 0; p < 12; p++) {
                memset(&tw.game.mission, 0, sizeof tw.game.mission);
                tw.game.mission_encounter = 0;
                tw.dgroup.story_stage = 0;
                tw.dgroup.story_trigger = 0;
                tw.dgroup.story_arg = 0;
                tw.dgroup.story_count = 0;
                static const int16_t stages[6] = {0, 1, 5, 6, 7, 9};
                if (o == 0) {
                    tw.game.mission_encounter = 1;
                    tw.game.mission.flags = 0x20;
                    tw.game.mission.ship_type = 255;
                } else {
                    tw.dgroup.story_stage = stages[o];
                    tw.dgroup.story_trigger = 1;
                    tw.dgroup.story_arg = 1;
                    tw.dgroup.story_count = 1;
                }
                trng.seed = s;
                int16_t kind = 0x7777;
                (void)enemy_ship_roll(&tw, (int16_t)p, &kind, &trng);
                EXPECT_TRUE(kind == 0 || kind == 3 || kind == 15);
            }
        }
    }
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------------------------ HR: the helm

// One helm roll on seed: helm and draws.
static bool helm_is(int hull_max, int kind, int pers, uint32_t seed, int want_helm, int draws)
{
    memset(&tsh, 0, sizeof tsh);
    tsh.helm = 0xEE;
    tsh.hull_max = (int16_t)hull_max;
    SHIP before;
    memcpy(&before, &tsh, sizeof before);
    trng.seed = seed;
    enemy_helm_roll(&tsh, (int16_t)kind, (int16_t)pers, &trng);
    before.helm = (uint8_t)want_helm;
    int doc_draws = 0;
    int doc = doc_helm(hull_max, kind, pers, seed, &doc_draws);
    bool ok = seed != 0 && memcmp(&before, &tsh, sizeof before) == 0 && doc == want_helm &&
              doc_draws == draws && trng.seed == seed_after(seed, draws);
    if (!ok) {
        fprintf(stderr, "helm: hull_max %d kind %d pers %d seed %lu: %d, want %d (doc %d)\n",
                hull_max, kind, pers, (unsigned long)seed, (int)tsh.helm, want_helm, doc);
    }
    return ok;
}

// HR-1: hull_max 50 a major helm with no draw; 49 by the d100 at 70/71, 79/80, 80/81.
UTEST(enemy, HR_1_bands)
{
    begin("hr1");
    EXPECT_TRUE(helm_is(50, 0, 1, 9, 4, 0));
    static const int ds[6] = {70, 71, 79, 80, 81, 99};
    static const int helms[6] = {4, 10, 10, 7, 3, 3};
    for (int i = 0; i < 6; i++) {
        EXPECT_TRUE(helm_is(49, 0, 1, d100_seed(ds[i]), helms[i], 1));
    }
    EXPECT_TRUE(helm_is(49, 0, 1, d100_seed(0), 4, 1));
    EXPECT_TRUE(helm_is(-1, 0, 1, d100_seed(80), 7, 1));
    EXPECT_TRUE(globals_kept());
}

// HR-2: illithids' series helm at 89/90, neogi's life jammer at 69/70; kinds 13 and 14 no second
// draw.
UTEST(enemy, HR_2_kinds)
{
    begin("hr2");
    EXPECT_TRUE(helm_is(49, 12, 1, seed_of(2, 1, 100, 0, 0, 2, 100, 89, 89), 6, 2));
    EXPECT_TRUE(helm_is(49, 12, 1, seed_of(2, 1, 100, 0, 0, 2, 100, 90, 90), 4, 2));
    EXPECT_TRUE(helm_is(49, 15, 1, seed_of(2, 1, 100, 85, 85, 2, 100, 69, 69), 7, 2));
    EXPECT_TRUE(helm_is(49, 15, 1, seed_of(2, 1, 100, 85, 85, 2, 100, 70, 70), 3, 2));
    EXPECT_TRUE(helm_is(49, 13, 1, seed_of(2, 1, 100, 75, 75, 2, 100, 0, 0), 10, 1));
    EXPECT_TRUE(helm_is(49, 14, 1, seed_of(2, 1, 100, 75, 75, 2, 100, 0, 0), 10, 1));
    EXPECT_TRUE(helm_is(50, 12, 1, 5, 4, 0));
    EXPECT_TRUE(globals_kept());
}

// HR-3: personalities 6 and 7 none, at 49 with their draws and at 50 with none; 5 and 8 kept.
UTEST(enemy, HR_3_none)
{
    begin("hr3");
    uint32_t seed = seed_of(2, 1, 100, 0, 0, 2, 100, 0, 0);
    EXPECT_TRUE(helm_is(49, 12, 6, seed, 0, 2));
    EXPECT_TRUE(helm_is(49, 0, 7, seed, 0, 1));
    EXPECT_TRUE(helm_is(50, 15, 6, seed, 0, 0));
    EXPECT_TRUE(helm_is(50, 0, 7, seed, 0, 0));
    EXPECT_TRUE(helm_is(49, 12, 5, seed, 6, 2));
    EXPECT_TRUE(helm_is(49, 0, 8, seed, 4, 1));
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------------------------ OR: the options

// The base ship: options 0, maneuver 3, crew_min 20, gunnery 2, material 2, capacity 60, hull 100
// of 100, maneuver_base EEh.
static void ship_base(void)
{
    memset(&tsh, 0, sizeof tsh);
    tsh.maneuver = 3;
    tsh.crew_min = 20;
    tsh.gunnery = 2;
    tsh.hull_material = 2;
    tsh.cargo_capacity = 60;
    tsh.hull = 100;
    tsh.hull_max = 100;
    tsh.maneuver_base = 0xEE;
    tsh.helm = 0xEE;
}

// The options roll on seed: the ship equal to want and the draws.
static bool options_are(int pers, int kind, uint32_t seed, const SHIP *want_ship, int draws)
{
    trng.seed = seed;
    enemy_ship_options_roll(&tsh, (int16_t)pers, (int16_t)kind, &trng);
    bool ok = seed != 0 && memcmp(want_ship, &tsh, sizeof tsh) == 0 &&
              trng.seed == seed_after(seed, draws);
    if (!ok) {
        fprintf(
            stderr,
            "options: pers %d seed %lu: options %02X maneuver %d crew_min %d base %d gunnery %d "
            "material %d capacity %d hull %d; want %02X %d %d %d %d %d %d %d (%d draws)\n",
            pers, (unsigned long)seed, tsh.options, tsh.maneuver, tsh.crew_min, tsh.maneuver_base,
            tsh.gunnery, tsh.hull_material, tsh.cargo_capacity, tsh.hull, want_ship->options,
            want_ship->maneuver, want_ship->crew_min, want_ship->maneuver_base, want_ship->gunnery,
            want_ship->hull_material, want_ship->cargo_capacity, want_ship->hull, draws);
    }
    return ok;
}

// A seed whose draws 1..n by 100 pass n - 1 links (below pct; the link before the last at pct - 1
// exactly), then fail at pct exactly when fail, else pass at pct - 1 exactly: each link is met at
// both its bounds across chain_seed(k, true) and chain_seed(k + 1, ...).
static uint32_t chain_seed(int n, int pct, bool fail)
{
    Roll r[ROLLS_MAX];
    for (int i = 0; i < n; i++) {
        int lo = i < n - 2 ? 0 : pct - 1;
        int hi = pct - 1;
        if (fail && i == n - 1) {
            lo = pct;
            hi = pct;
        }
        r[i] = (Roll){i + 1, 100, lo, hi};
    }
    return seed_for(r, (size_t)n);
}

// OR-1: 0 and 1: rigging, stripped, netting, rebuilt at 19/20 each.
UTEST(enemy, OR_1_zero_one)
{
    begin("or1");
    for (int p = 0; p <= 1; p++) {
        SHIP w;
        ship_base();
        memcpy(&w, &tsh, sizeof w);
        EXPECT_TRUE(options_are(p, 0, chain_seed(1, 20, true), &w, 1));
        ship_base();
        memcpy(&w, &tsh, sizeof w);
        w.options = 0x01;
        w.maneuver = 2;
        w.crew_min = 30;
        w.maneuver_base = 2;
        EXPECT_TRUE(options_are(p, 0, chain_seed(2, 20, true), &w, 2));
        ship_base();
        w.options = 0x11;
        w.maneuver = 1;
        w.gunnery = 4;
        EXPECT_TRUE(options_are(p, 0, chain_seed(3, 20, true), &w, 3));
        ship_base();
        w.options = 0x19;
        EXPECT_TRUE(options_are(p, 0, chain_seed(4, 20, true), &w, 4));
        ship_base();
        w.options = 0x39;
        w.hull_material = 3;
        EXPECT_TRUE(options_are(p, 0, chain_seed(4, 20, false), &w, 4));
    }
    EXPECT_TRUE(globals_kept());
}

// OR-2: 3: rigging, netting at 14/15.
UTEST(enemy, OR_2_three)
{
    begin("or2");
    SHIP w;
    ship_base();
    memcpy(&w, &tsh, sizeof w);
    EXPECT_TRUE(options_are(3, 0, chain_seed(1, 15, true), &w, 1));
    ship_base();
    w.options = 0x01;
    w.maneuver = 2;
    w.crew_min = 30;
    w.maneuver_base = 2;
    EXPECT_TRUE(options_are(3, 0, chain_seed(2, 15, true), &w, 2));
    ship_base();
    w.options = 0x09;
    EXPECT_TRUE(options_are(3, 0, chain_seed(2, 15, false), &w, 2));
    EXPECT_TRUE(globals_kept());
}

// OR-3: 4: netting, rigging, plating, rebuilt at 19/20; maneuver 5 and 6 through rigging and
// plating give 5 (4 + 1) and 5 (5 + 1 clamped).
UTEST(enemy, OR_3_four)
{
    begin("or3");
    SHIP w;
    ship_base();
    memcpy(&w, &tsh, sizeof w);
    EXPECT_TRUE(options_are(4, 0, chain_seed(1, 20, true), &w, 1));
    ship_base();
    w.options = 0x08;
    EXPECT_TRUE(options_are(4, 0, chain_seed(2, 20, true), &w, 2));
    ship_base();
    w.options = 0x09;
    w.maneuver = 2;
    w.crew_min = 30;
    w.maneuver_base = 2;
    EXPECT_TRUE(options_are(4, 0, chain_seed(3, 20, true), &w, 3));
    ship_base();
    w.options = 0x0B;
    w.maneuver = 3;
    w.gunnery = 1;
    EXPECT_TRUE(options_are(4, 0, chain_seed(4, 20, true), &w, 4));
    ship_base();
    w.options = 0x2B;
    w.hull_material = 3;
    EXPECT_TRUE(options_are(4, 0, chain_seed(4, 20, false), &w, 4));
    for (int m = 5; m <= 6; m++) {
        ship_base();
        tsh.maneuver = (uint8_t)m;
        memcpy(&w, &tsh, sizeof w);
        w.options = 0x0B;
        w.maneuver = 5;
        w.maneuver_base = (uint8_t)(m - 1);
        w.crew_min = 30;
        w.gunnery = 1;
        EXPECT_TRUE(options_are(4, 0, chain_seed(4, 20, true), &w, 4));
    }
    EXPECT_TRUE(globals_kept());
}

// OR-4: 5: 19/20, then one of six by rand(6) 0-5.
UTEST(enemy, OR_4_five)
{
    begin("or4");
    SHIP w;
    ship_base();
    memcpy(&w, &tsh, sizeof w);
    EXPECT_TRUE(options_are(5, 0, chain_seed(1, 20, true), &w, 1));
    for (int o = 0; o < 6; o++) {
        ship_base();
        memcpy(&w, &tsh, sizeof w);
        switch (o) {
        case 0: // rigging
            w.options = 0x01;
            w.maneuver = 2;
            w.crew_min = 30;
            w.maneuver_base = 2;
            break;
        case 1: // plating
            w.options = 0x02;
            w.gunnery = 1;
            w.maneuver = 4;
            break;
        case 2: // thicker hull
            w.options = 0x04;
            w.gunnery = 1;
            w.cargo_capacity = 48;
            break;
        case 3: // netting
            w.options = 0x08;
            break;
        case 4: // stripped
            w.options = 0x10;
            w.maneuver = 2;
            w.gunnery = 4;
            break;
        default: // rebuilt
            w.options = 0x20;
            w.hull_material = 3;
            break;
        }
        EXPECT_TRUE(options_are(5, 0, seed_of(2, 1, 100, 19, 19, 2, 6, o, o), &w, 2));
    }
    EXPECT_TRUE(globals_kept());
}

// OR-5: 11: thicker hull, rigging, netting at 29/30, then rebuilt at 4/5; material 5 kept.
UTEST(enemy, OR_5_eleven)
{
    begin("or5");
    SHIP w;
    ship_base();
    memcpy(&w, &tsh, sizeof w);
    EXPECT_TRUE(options_are(11, 0, chain_seed(1, 30, true), &w, 1));
    ship_base();
    w.options = 0x04;
    w.gunnery = 1;
    w.cargo_capacity = 48;
    EXPECT_TRUE(options_are(11, 0, chain_seed(2, 30, true), &w, 2));
    ship_base();
    w.options = 0x05;
    w.maneuver = 2;
    w.crew_min = 30;
    w.maneuver_base = 2;
    EXPECT_TRUE(options_are(11, 0, chain_seed(3, 30, true), &w, 3));
    ship_base();
    w.options = 0x0D;
    EXPECT_TRUE(options_are(
        11, 0, seed_of(4, 1, 100, 0, 29, 2, 100, 0, 29, 3, 100, 29, 29, 4, 100, 5, 5), &w, 4));
    ship_base();
    w.options = 0x2D;
    w.hull_material = 3;
    uint32_t pass = seed_of(4, 1, 100, 0, 29, 2, 100, 0, 29, 3, 100, 29, 29, 4, 100, 4, 4);
    EXPECT_TRUE(options_are(11, 0, pass, &w, 4));
    ship_base();
    tsh.hull_material = 5;
    w.hull_material = 5;
    EXPECT_TRUE(options_are(11, 0, pass, &w, 4));
    EXPECT_TRUE(globals_kept());
}

// OR-6: 2 and 10: kind 3 nothing with no draw (the kept quirk); kind 0 thicker hull, rigging,
// netting, plating at 4/5.
UTEST(enemy, OR_6_two_ten)
{
    begin("or6");
    for (int p = 2; p <= 10; p += 8) {
        SHIP w;
        ship_base();
        memcpy(&w, &tsh, sizeof w);
        EXPECT_TRUE(options_are(p, 3, chain_seed(4, 5, false), &w, 0));
        EXPECT_TRUE(options_are(p, 0, chain_seed(1, 5, true), &w, 1));
        ship_base();
        w.options = 0x04;
        w.gunnery = 1;
        w.cargo_capacity = 48;
        EXPECT_TRUE(options_are(p, 0, chain_seed(2, 5, true), &w, 2));
        ship_base();
        w.options = 0x05;
        w.maneuver = 2;
        w.crew_min = 30;
        w.maneuver_base = 2;
        EXPECT_TRUE(options_are(p, 0, chain_seed(3, 5, true), &w, 3));
        ship_base();
        w.options = 0x0D;
        EXPECT_TRUE(options_are(p, 0, chain_seed(4, 5, true), &w, 4));
        ship_base();
        w.options = 0x0F;
        w.gunnery = 0;
        w.maneuver = 3;
        EXPECT_TRUE(options_are(p, 0, chain_seed(4, 5, false), &w, 4));
    }
    EXPECT_TRUE(globals_kept());
}

// OR-7: 8, 12 and -1: nothing, no draw.
UTEST(enemy, OR_7_none)
{
    begin("or7");
    static const int pers[3] = {8, 12, -1};
    for (int i = 0; i < 3; i++) {
        ship_base();
        SHIP w;
        memcpy(&w, &tsh, sizeof w);
        EXPECT_TRUE(options_are(pers[i], 0, chain_seed(4, 50, false), &w, 0));
    }
    EXPECT_TRUE(globals_kept());
}

// OR-8: 6, 7 and 9: the hull (d100 0 gives 1, 50 gives 50), then rand(11) 8 (nothing); 7 then 3
// (the second pass's hull and 3's chain); 10 with kind 3 (nothing more).
UTEST(enemy, OR_8_damaged)
{
    begin("or8");
    static const int pers[3] = {6, 7, 9};
    for (int i = 0; i < 3; i++) {
        SHIP w;
        ship_base();
        memcpy(&w, &tsh, sizeof w);
        w.hull = 1;
        EXPECT_TRUE(options_are(pers[i], 0, seed_of(2, 1, 100, 0, 0, 2, 11, 8, 8), &w, 2));
        ship_base();
        w.hull = 50;
        EXPECT_TRUE(options_are(pers[i], 0, seed_of(2, 1, 100, 50, 50, 2, 11, 8, 8), &w, 2));
        ship_base();
        memcpy(&w, &tsh, sizeof w);
        uint32_t s73 = seed_of(6, 1, 100, 0, 99, 2, 11, 7, 7, 3, 100, 1, 99, 4, 11, 3, 3, 5, 100, 0,
                               14, 6, 100, 0, 14);
        ASSERT_NE(0u, s73);
        w.hull = (int16_t)roll_at(s73, 3, 100); // the second pass's d100 x 100 / 100
        w.options = 0x09;
        w.maneuver = 2;
        w.crew_min = 30;
        w.maneuver_base = 2;
        EXPECT_TRUE(options_are(pers[i], 0, s73, &w, 6));
        ship_base();
        memcpy(&w, &tsh, sizeof w);
        w.hull = 99;
        EXPECT_TRUE(options_are(pers[i], 3, seed_of(2, 1, 100, 99, 99, 2, 11, 10, 10), &w, 2));
    }
    EXPECT_TRUE(globals_kept());
}

// OR-9: the widths: maneuver 0 and 1 under rigging and stripped; crew_min 21, 171, 200; gunnery
// 255 + 2 and 0 - 1; material 4, 5, 200; maneuver 128 through rigging then plating (2 kind 0, 4)
// and 127 through plating alone; capacity 60 and 1639 under thicker; hull_max 400 at d100 99.
UTEST(enemy, OR_9_widths)
{
    begin("or9");
    uint32_t rig = seed_of(2, 1, 100, 19, 19, 2, 6, 0, 0); // 5: rigging
    uint32_t pla = seed_of(2, 1, 100, 19, 19, 2, 6, 1, 1); // 5: plating
    uint32_t thi = seed_of(2, 1, 100, 19, 19, 2, 6, 2, 2); // 5: thicker hull
    uint32_t str = seed_of(2, 1, 100, 19, 19, 2, 6, 4, 4); // 5: stripped
    uint32_t reb = seed_of(2, 1, 100, 19, 19, 2, 6, 5, 5); // 5: rebuilt
    SHIP w;
    static const uint8_t man_from[2] = {0, 1};
    static const uint8_t man_to[2] = {0, 0};
    for (int i = 0; i < 2; i++) {
        ship_base();
        tsh.maneuver = man_from[i];
        memcpy(&w, &tsh, sizeof w);
        w.options = 0x01;
        w.maneuver = man_to[i];
        w.maneuver_base = man_to[i];
        w.crew_min = 30;
        EXPECT_TRUE(options_are(5, 0, rig, &w, 2));
        ship_base();
        tsh.maneuver = man_from[i];
        memcpy(&w, &tsh, sizeof w);
        w.options = 0x10;
        w.maneuver = man_to[i];
        w.gunnery = 4;
        EXPECT_TRUE(options_are(5, 0, str, &w, 2));
    }
    static const uint8_t crew_from[3] = {21, 171, 200};
    static const uint8_t crew_to[3] = {31, 0, 44};
    for (int i = 0; i < 3; i++) {
        ship_base();
        tsh.crew_min = crew_from[i];
        memcpy(&w, &tsh, sizeof w);
        w.options = 0x01;
        w.maneuver = 2;
        w.maneuver_base = 2;
        w.crew_min = crew_to[i];
        EXPECT_TRUE(options_are(5, 0, rig, &w, 2));
    }
    ship_base();
    tsh.gunnery = 255;
    memcpy(&w, &tsh, sizeof w);
    w.options = 0x10;
    w.maneuver = 2;
    w.gunnery = 1;
    EXPECT_TRUE(options_are(5, 0, str, &w, 2));
    ship_base();
    tsh.gunnery = 0;
    memcpy(&w, &tsh, sizeof w);
    w.options = 0x02;
    w.maneuver = 4;
    w.gunnery = 255;
    EXPECT_TRUE(options_are(5, 0, pla, &w, 2));
    static const uint8_t mat_from[3] = {4, 5, 200};
    static const uint8_t mat_to[3] = {5, 5, 200};
    for (int i = 0; i < 3; i++) {
        ship_base();
        tsh.hull_material = mat_from[i];
        memcpy(&w, &tsh, sizeof w);
        w.options = 0x20;
        w.hull_material = mat_to[i];
        EXPECT_TRUE(options_are(5, 0, reb, &w, 2));
    }
    // 128 through rigging (127) then plating (128, signed -128: not above 5).
    ship_base();
    tsh.maneuver = 128;
    memcpy(&w, &tsh, sizeof w);
    w.options = 0x0F;
    w.maneuver = 128;
    w.maneuver_base = 127;
    w.crew_min = 30;
    w.gunnery = 0;
    w.cargo_capacity = 48;
    EXPECT_TRUE(options_are(2, 0, chain_seed(4, 5, false), &w, 4));
    ship_base();
    tsh.maneuver = 128;
    memcpy(&w, &tsh, sizeof w);
    w.options = 0x0B;
    w.maneuver = 128;
    w.maneuver_base = 127;
    w.crew_min = 30;
    w.gunnery = 1;
    EXPECT_TRUE(options_are(4, 0, chain_seed(4, 20, true), &w, 4));
    ship_base();
    tsh.maneuver = 127;
    memcpy(&w, &tsh, sizeof w);
    w.options = 0x02;
    w.maneuver = 128;
    w.gunnery = 1;
    EXPECT_TRUE(options_are(5, 0, pla, &w, 2));
    static const int16_t cap_from[2] = {60, 1639};
    static const int16_t cap_to[2] = {48, 1966};
    for (int i = 0; i < 2; i++) {
        ship_base();
        tsh.cargo_capacity = cap_from[i];
        memcpy(&w, &tsh, sizeof w);
        w.options = 0x04;
        w.gunnery = 1;
        w.cargo_capacity = cap_to[i];
        EXPECT_TRUE(options_are(5, 0, thi, &w, 2));
    }
    ship_base();
    tsh.hull_max = 400;
    memcpy(&w, &tsh, sizeof w);
    w.hull = -259;
    EXPECT_TRUE(options_are(6, 0, seed_of(2, 1, 100, 99, 99, 2, 11, 8, 8), &w, 2));
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------------------------ CA: cargo_add

// enemy_cargo_add on a fresh OP.CRG of init's n bytes, w's enemy capacity cap and market, on seed;
// the draws asserted.
static bool add_run(const void *init, size_t n, int16_t cap, uint8_t market, int16_t pct,
                    int16_t count, int16_t first, int16_t last, uint32_t seed, int draws)
{
    tw.game.enemy.cargo_capacity = cap;
    tw.enemy_crew.enemy_market = market;
    FILEOBJ *f = op_open(init, n);
    if (f == NULL || seed == 0) {
        fprintf(stderr, "add_run: no OP.CRG or no seed\n");
        file_close(f);
        return false;
    }
    trng.seed = seed;
    enemy_cargo_add(&tw, pct, count, first, last, f, &trng);
    file_close(f);
    bool ok = trng.seed == seed_after(seed, draws);
    if (!ok) {
        fprintf(stderr, "add_run: draws differ from %d\n", draws);
    }
    return ok;
}

static const uint8_t word0[2] = {0, 0};

// CA-1: the units on record 140 (price 100): (50, 20, 1) 10, (50, 22, 1) 11 -> 10, (50, 18, 1) 9,
// (2, 50, 1) 1, (1, 99, 1) 0 -> 1, (99, 60, 3) 19 -> 10, (30, 60, 2) 9, (99, 400, 1) the 16-bit
// wrap -> 1; count -1: word 5 - 1, nothing appended, no draw.
UTEST(enemy, CA_1_units)
{
    static const struct {
        int16_t pct, cap, count;
        int32_t amount;
    } rows[8] = {{50, 20, 1, 40000}, {50, 22, 1, 40000}, {50, 18, 1, 36000}, {2, 50, 1, 4000},
                 {1, 99, 1, 4000},   {99, 60, 3, 40000}, {30, 60, 2, 36000}, {99, 400, 1, 4000}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("ca1");
        EXPECT_TRUE(add_run(word0, 2, rows[i].cap, 0, rows[i].pct, rows[i].count, 140, 140, 1, 0));
        want_word(rows[i].count);
        for (int k = 0; k < rows[i].count; k++) {
            want_rec(140, rows[i].amount);
        }
        EXPECT_TRUE(op_is(want.b, want.n));
        EXPECT_TRUE(globals_kept());
    }
    begin("ca1");
    static const uint8_t word5[2] = {5, 0};
    EXPECT_TRUE(add_run(word5, 2, 60, 0, 50, -1, 126, 150, 1, 0));
    want_word(4);
    EXPECT_TRUE(op_is(want.b, want.n));
    EXPECT_TRUE(globals_kept());
}

// CA-2: OP.CRG with word 5 and a filler record; count 3: word 8 at 0, the filler kept, three
// records after it.
UTEST(enemy, CA_2_append)
{
    begin("ca2");
    static uint8_t init[2 + CARGO_SIZE];
    init[0] = 5;
    init[1] = 0;
    memset(init + 2, 0xA5, CARGO_SIZE);
    EXPECT_TRUE(add_run(init, sizeof init, 20, 0, 50, 3, 141, 141, 1, 0));
    want_word(8);
    want_bytes(init + 2, CARGO_SIZE);
    for (int k = 0; k < 3; k++) {
        want_rec(141, 12000); // 50 x 20 / 100 / 3 = 3 units
    }
    EXPECT_TRUE(op_is(want.b, want.n));
    EXPECT_TRUE(globals_kept());
}

// CA-3: first = last no draw; 140-141 one draw per record, each record the drawn one; 140-142
// with picks 2, 0, 1 (three distinct records, the last asserted).
UTEST(enemy, CA_3_picks)
{
    begin("ca3");
    EXPECT_TRUE(add_run(word0, 2, 20, 0, 50, 1, 150, 150, 1, 0));
    want_word(1);
    want_rec(150, 40000);
    EXPECT_TRUE(op_is(want.b, want.n));

    begin("ca3");
    uint32_t seed = seed_of(3, 1, 2, 1, 1, 2, 2, 0, 0, 3, 2, 1, 1);
    EXPECT_TRUE(add_run(word0, 2, 30, 0, 100, 3, 140, 141, seed, 3));
    want_word(3);
    for (int i = 1; i <= 3; i++) {
        want_rec(140 + roll_at(seed, i, 2), 40000); // 100 x 30 / 100 / 3 = 10
    }
    EXPECT_TRUE(op_is(want.b, want.n));

    begin("ca3");
    seed = seed_of(3, 1, 3, 2, 2, 2, 3, 0, 0, 3, 3, 1, 1);
    EXPECT_TRUE(add_run(word0, 2, 30, 0, 100, 3, 140, 142, seed, 3));
    want_word(3);
    want_rec(142, 40000);
    want_rec(140, 40000);
    want_rec(141, 40000);
    EXPECT_TRUE(op_is(want.b, want.n));
    EXPECT_TRUE(globals_kept());
}

// CA-4: market 2 on 80-83 with picks 80, 81, 83 (83 written, 3 draws); on 80-82 exactly 16 draws,
// the 16th pick written; 83 alone kept with no draw; on 84-85 market 5 re-picks 84, 4 keeps it.
UTEST(enemy, CA_4_markets)
{
    begin("ca4");
    uint32_t seed = seed_of(3, 1, 4, 0, 0, 2, 4, 1, 1, 3, 4, 3, 3);
    EXPECT_TRUE(add_run(word0, 2, 20, 2, 5, 1, 80, 83, seed, 3));
    want_word(1);
    want_rec(83, 4000);
    EXPECT_TRUE(op_is(want.b, want.n));

    begin("ca4");
    seed = 12345;
    EXPECT_TRUE(add_run(word0, 2, 20, 2, 5, 1, 80, 82, seed, 16));
    want_word(1);
    want_rec(80 + roll_at(seed, 16, 3), 4000);
    EXPECT_TRUE(op_is(want.b, want.n));

    begin("ca4");
    EXPECT_TRUE(add_run(word0, 2, 20, 2, 5, 1, 83, 83, 1, 0));
    want_word(1);
    want_rec(83, 4000);
    EXPECT_TRUE(op_is(want.b, want.n));

    begin("ca4");
    seed = seed_of(2, 1, 2, 0, 0, 2, 2, 1, 1);
    EXPECT_TRUE(add_run(word0, 2, 20, 5, 5, 1, 84, 85, seed, 2));
    want_word(1);
    want_rec(85, 4000);
    EXPECT_TRUE(op_is(want.b, want.n));

    begin("ca4");
    EXPECT_TRUE(add_run(word0, 2, 20, 4, 5, 1, 84, 85, seed, 1));
    want_word(1);
    want_rec(84, 4000);
    EXPECT_TRUE(op_is(want.b, want.n));
    EXPECT_TRUE(globals_kept());
}

// CA-5: the amounts (first = last, units u from percent 10u of capacity 10): F-8's branches.
UTEST(enemy, CA_5_amounts)
{
    static const struct {
        int r, units;
        int32_t amount;
    } rows[] = {
        {60, 1, 4000}, {61, 1, 4000},  {62, 10, 40000}, {64, 3, 1},    {63, 3, 12000},
        {65, 2, 1},    {66, 1, 4000},  {66, 2, 4000},   {67, 1, 4000}, {68, 1, 4000},
        {69, 1, 8000}, {70, 1, 16000}, {71, 1, 16000},  {72, 1, 2464}, {73, 1, 14464},
        {74, 1, 1},    {75, 1, 4000},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("ca5");
        EXPECT_EQ(N(amount_prices[rows[i].r - AMOUNT_FIRST]),
                  N(get32(rec_bytes(rows[i].r) + CRG_PRICE)));
        EXPECT_TRUE(add_run(word0, 2, 10, 0, (int16_t)(10 * rows[i].units), 1, (int16_t)rows[i].r,
                            (int16_t)rows[i].r, 1, 0));
        want_word(1);
        want_rec(rows[i].r, rows[i].amount);
        EXPECT_TRUE(op_is(want.b, want.n));
        EXPECT_TRUE(globals_kept());
    }
}

// CA-6: an empty OP.CRG with count 2: the word read as 0 (F-6), so 2.
UTEST(enemy, CA_6_empty)
{
    begin("ca6");
    EXPECT_TRUE(add_run(NULL, 0, 20, 0, 50, 2, 140, 140, 1, 0));
    want_word(2);
    want_rec(140, 20000);
    want_rec(140, 20000);
    EXPECT_TRUE(op_is(want.b, want.n));
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------------------- CG: cargo_generate

// The doc's cargo table: percent base and span, record count span (0: one), range.
typedef struct DocCargo {
    int pct_base, pct_span, count_span, first, last;
} DocCargo;

static const DocCargo doc_cargo[12] = {
    {75, 24, 4, 126, 150}, {75, 24, 4, 126, 150}, {1, 20, 0, 156, 175},  {10, 90, 5, 126, 144},
    {1, 20, 3, 126, 139},  {1, 20, 0, 156, 175},  {1, 100, 4, 134, 146}, {1, 100, 4, 134, 146},
    {50, 50, 4, 1, 54},    {1, 100, 4, 134, 146}, {1, 20, 0, 156, 175},  {1, 20, 0, 156, 175}};

// The doc's cargo chance; 10 and 11 read the "op" past the table, 111 and 112: always.
static const int doc_chance[12] = {90, 90, 8, 60, 20, 5, 20, 20, 20, 5, 111, 112};

// The draws of a generate with cargo on seed for pers, treasure level 0, no re-pick.
static int doc_cargo_draws(int pers, uint32_t seed)
{
    const DocCargo *c = &doc_cargo[pers];
    int n = 2;
    int count = 1;
    if (c->count_span != 0) {
        count = roll_at(seed, ++n, c->count_span) + 1;
    }
    n++;
    if (c->last > c->first) {
        n += count;
    }
    return n;
}

// enemy_cargo_generate on seed: the draws asserted.
static bool gen_run(int16_t tl, int16_t pers, uint32_t seed, int draws)
{
    if (seed == 0) {
        fprintf(stderr, "gen_run: no seed\n");
        return false;
    }
    trng.seed = seed;
    enemy_cargo_generate(&tw, tl, pers, &trng);
    bool ok = trng.seed == seed_after(seed, draws);
    if (!ok) {
        fprintf(stderr, "gen_run: pers %d draws differ from %d\n", (int)pers, draws);
    }
    return ok;
}

// CG-1: 6 over an OP.CRG of 3 records, treasure level 0: no draw, market 0, OP.CRG 00 00, gold
// 2000.
UTEST(enemy, CG_1_six)
{
    begin("cg1");
    static uint8_t init[2 + 3 * CARGO_SIZE];
    init[0] = 3;
    FILEOBJ *f = op_open(init, sizeof init);
    ASSERT_TRUE(f != NULL);
    file_close(f);
    EXPECT_TRUE(gen_run(0, 6, 1, 0));
    EXPECT_EQ(N(0), N(tw.enemy_crew.enemy_market));
    EXPECT_EQ(N(2000), N(tw.enemy_crew.enemy_gold));
    want_word(0);
    EXPECT_TRUE(op_is(want.b, want.n));
    EXPECT_TRUE(globals_kept());
}

// CG-2: 0-5 and 7-9 at chance - 1 (cargo) and chance (none: market 0, 00 00, one draw); 10 and 11
// at 99 (cargo: GD-1.0.1 RL-5); 9 at 99 (none).
UTEST(enemy, CG_2_chance)
{
    begin("cg2");
    tw.game.enemy.cargo_capacity = 10;
    for (int p = 0; p < 12; p++) {
        if (p == 6) {
            continue;
        }
        int ds[2] = {doc_chance[p] - 1, doc_chance[p]};
        if (p >= 10) {
            ds[0] = 99;
            ds[1] = 99;
        }
        for (int k = 0; k < 2; k++) {
            uint32_t seed = d100_seed(ds[k]);
            bool cargo = ds[k] < doc_chance[p];
            tw.enemy_crew.enemy_market = 0xEE;
            EXPECT_TRUE(gen_run(0, (int16_t)p, seed, cargo ? doc_cargo_draws(p, seed) : 1));
            if (cargo) {
                EXPECT_EQ(N(roll_at(seed, 2, 6)), N(tw.enemy_crew.enemy_market));
                int count = doc_cargo[p].count_span != 0
                                ? roll_at(seed, 3, doc_cargo[p].count_span) + 1
                                : 1;
                EXPECT_EQ(N(count), N(op_word()));
            } else {
                EXPECT_EQ(N(0), N(tw.enemy_crew.enemy_market));
                want_word(0);
                EXPECT_TRUE(op_is(want.b, want.n));
            }
            EXPECT_EQ(N(2000), N(tw.enemy_crew.enemy_gold));
        }
    }
    uint32_t seed = d100_seed(99);
    EXPECT_TRUE(gen_run(0, 9, seed, 1));
    EXPECT_EQ(N(0), N(op_word()));
    EXPECT_TRUE(globals_kept());
}

// CG-3: each personality with cargo, capacity 10, the market draw 2, count 1, the pick at its
// range's first and last: OP.CRG in current/ (the host file, rule 2) = 01 00 and that record with
// the amount from the percent.
UTEST(enemy, CG_3_cases)
{
    static const int pers[11] = {0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11};
    for (int i = 0; i < 11; i++) {
        int p = pers[i];
        const DocCargo *c = &doc_cargo[p];
        int range = c->last - c->first + 1;
        for (int end = 0; end < 2; end++) {
            begin("cg3");
            tw.game.enemy.cargo_capacity = 10;
            int pick = end == 0 ? 0 : range - 1;
            int n = 0;
            Roll r[5];
            r[n++] = (Roll){1, 100, 0, doc_chance[p] - 1 < 99 ? doc_chance[p] - 1 : 99};
            r[n++] = (Roll){2, 6, 2, 2};
            int at = 3;
            if (c->count_span != 0) {
                r[n++] = (Roll){at++, c->count_span, 0, 0};
            }
            int pct_at = at++;
            r[n++] = (Roll){at, range, pick, pick};
            uint32_t seed = seed_for(r, (size_t)n);
            ASSERT_NE(0u, seed);
            EXPECT_TRUE(gen_run(0, (int16_t)p, seed, at));
            EXPECT_EQ(N(2), N(tw.enemy_crew.enemy_market));
            int pct = c->pct_base + roll_at(seed, pct_at, c->pct_span);
            int units = pct * 10 / 100;
            units = units > 10 ? 10 : units < 1 ? 1 : units;
            want_word(1);
            want_rec(c->first + pick, units * 4000);
            EXPECT_TRUE(op_is(want.b, want.n));
            EXPECT_TRUE(globals_kept());
        }
    }
}

// CG-4: the gold: treasure level 0 and -1 2000 with no draw; 1 one term (2 draws); 3 six distinct
// terms (12 draws), each d100 (dice_roll: draw by 100 + 1) + 10 x a draw by 100 + 10.
UTEST(enemy, CG_4_gold)
{
    begin("cg4");
    EXPECT_TRUE(gen_run(0, 6, 1, 0));
    EXPECT_EQ(N(2000), N(tw.enemy_crew.enemy_gold));
    tw.enemy_crew.enemy_gold = 0x7FFFFFFF;
    EXPECT_TRUE(gen_run(-1, 6, 1, 0));
    EXPECT_EQ(N(2000), N(tw.enemy_crew.enemy_gold));
    uint32_t seed = 4242;
    EXPECT_TRUE(gen_run(1, 6, seed, 2));
    EXPECT_EQ(N(2000 + (roll_at(seed, 1, 100) + 1) + 10 * roll_at(seed, 2, 100) + 10),
              N(tw.enemy_crew.enemy_gold));
    uint32_t s = 1;
    long terms[6] = {0};
    for (; s < 100000u; s++) {
        bool distinct = true;
        for (int m = 0; m < 6 && distinct; m++) {
            terms[m] = (roll_at(s, 2 * m + 1, 100) + 1) + 10L * roll_at(s, 2 * m + 2, 100) + 10;
            for (int q = 0; q < m; q++) {
                distinct = distinct && terms[q] != terms[m];
            }
        }
        if (distinct) {
            break;
        }
    }
    ASSERT_LT(N(s), N(100000));
    long sum = 2000;
    for (int m = 0; m < 6; m++) {
        sum += terms[m];
    }
    EXPECT_TRUE(gen_run(3, 6, s, 12));
    EXPECT_EQ(N(sum), N(tw.enemy_crew.enemy_gold));
    EXPECT_TRUE(globals_kept());
}

// CG-5: seeds 1-200: 10 and 11 always carry cargo; 9 does not always.
UTEST(enemy, CG_5_always)
{
    begin("cg5");
    tw.game.enemy.cargo_capacity = 10;
    int without9 = 0;
    int with9 = 0;
    for (uint32_t s = 1; s <= 200; s++) {
        for (int16_t p = 10; p <= 11; p++) {
            trng.seed = s;
            enemy_cargo_generate(&tw, 0, p, &trng);
            EXPECT_EQ(N(1), N(op_word()));
        }
        trng.seed = s;
        enemy_cargo_generate(&tw, 0, 9, &trng);
        if (op_word() == 0) {
            without9++;
        } else {
            with9++;
        }
    }
    EXPECT_GT(N(without9), N(0));
    EXPECT_GT(N(with9), N(0));
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------------------------ SB: sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// SB-1: the sandbox's CARGO.CRG (SJ_decomp's oracle file): record 12 HAND CROSSBOW at 400,000
// gives 32000 (8 tons); record 22 SMOKE POWDER at 50,000 with 10 units gives 4000 (the 1-ton
// fixed point).
UTEST(enemy, SB_1_sandbox)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SB-1 needs SJ_decomp's sandbox");
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/CARGO.CRG", game_dir());
    size_t n = 0;
    uint8_t *file = host_load_file(path, &n);
    ASSERT_TRUE(file != NULL);
    ASSERT_GE(N(n), N(23 * CARGO_SIZE));
    const uint8_t *r12 = file + 12 * CARGO_SIZE;
    const uint8_t *r22 = file + 22 * CARGO_SIZE;
    EXPECT_EQ(N(400000), N(get32(r12 + CRG_PRICE)));
    EXPECT_EQ(0, memcmp(r12 + 0x1E, "HAND CROSSBOW", 14));
    EXPECT_EQ(N(50000), N(get32(r22 + CRG_PRICE)));
    EXPECT_EQ(0, memcmp(r22 + 0x1E, "SMOKE POWDER", 13));
    static const struct {
        int16_t index, pct;
        int32_t amount;
    } rows[2] = {{12, 10, 32000}, {22, 100, 4000}};
    for (int i = 0; i < 2; i++) {
        begin_with("sb1", game_dir());
        EXPECT_TRUE(add_run(word0, 2, 10, 0, rows[i].pct, 1, rows[i].index, rows[i].index, 1, 0));
        uint8_t rec[CARGO_SIZE];
        memcpy(rec, i == 0 ? r12 : r22, CARGO_SIZE);
        put16(rec + CRG_AMOUNT, rows[i].amount);
        want_word(1);
        want_bytes(rec, CARGO_SIZE);
        EXPECT_TRUE(op_is(want.b, want.n));
        EXPECT_TRUE(globals_kept());
    }
    host_free(file);
}

// ------------------------------------------------------------------------------- the trace

#ifdef SJPORT_TRACE

// Run 0's row of the function: its calls and rank (false when absent).
static bool trace_row(const char *text, const char *name, long *calls, long *rank)
{
    char head[96];
    snprintf(head, sizeof head, "0\tSF3\t%s\t", name);
    for (const char *at = strstr(text, head); at != NULL; at = strstr(at + 1, head)) {
        if (at == text || at[-1] == '\n') {
            return sscanf(at + strlen(head), "%ld\t%ld", calls, rank) == 2;
        }
    }
    return false;
}

// The generate of TRC-1 and TRC-2: personality 0 with cargo (chance draw below 90), one record
// (the count draw 0).
static uint32_t trc_seed(void) { return seed_of(2, 1, 100, 0, 89, 3, 4, 0, 0); }

// TRC-1: the four rolls, then enemy_cargo_generate: the six one call each, ranked personality,
// ship, helm, options, generate, add (SJ_TRACE_FN first in each).
UTEST(enemy, TRC_1_functions)
{
    begin("trc1");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    (void)enemy_personality_roll(&tw, &ts, &trng);
    int16_t kind = 0;
    (void)enemy_ship_roll(&tw, 6, &kind, &trng);
    tsh.hull_max = 50;
    enemy_helm_roll(&tsh, 0, 1, &trng);
    enemy_ship_options_roll(&tsh, 8, 0, &trng);
    tw.game.enemy.cargo_capacity = 10;
    trng.seed = trc_seed();
    enemy_cargo_generate(&tw, 0, 0, &trng);
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[6] = {"enemy_personality_roll", "enemy_ship_roll",
                                         "enemy_helm_roll",        "enemy_ship_options_roll",
                                         "enemy_cargo_generate",   "enemy_cargo_add"};
    long prev = 0;
    for (int i = 0; i < 6; i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_EQ(N(1), N(calls));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    host_free(text);
    EXPECT_EQ(N(1), N(op_word()));
}

// TRC-2: a session holding only that generate: rand.tsv exactly the chance, market, count and
// percent under enemy_cargo_generate, then the pick under enemy_cargo_add.
UTEST(enemy, TRC_2_draws)
{
    begin("trc2");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_make_dirs(dir));
    uint32_t seed = trc_seed();
    ASSERT_NE(0u, seed);
    char wanted[512];
    size_t len = (size_t)snprintf(wanted, sizeof wanted, "run\tkind\tfunction\tvalue\n");
    for (int i = 1; i <= 5; i++) {
        len += (size_t)snprintf(wanted + len, sizeof wanted - len, "0\tdraw\t%s\t%ld\n",
                                i <= 4 ? "enemy_cargo_generate" : "enemy_cargo_add",
                                (long)draw_at(seed, i));
    }
    trace_enable(dir);
    trace_begin_run("SF3");
    tw.game.enemy.cargo_capacity = 10;
    trng.seed = seed;
    enemy_cargo_generate(&tw, 0, 0, &trng);
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    bool same = size == len && memcmp(text, wanted, len) == 0;
    if (!same) {
        fprintf(stderr, "--- got\n%.*s--- expected\n%s---\n", (int)size, text, wanted);
    }
    EXPECT_TRUE(same);
    host_free(text);
}

#endif

#else

// ---------------------------------------------------- suite enemy_exit: one process for each case

// Each case ends the process in its call: CTest checks the exit code 1, the marker and the fatal
// on stderr and no "returned" (tests/CMakeLists.txt). 98 means a broken fixture. Each case has a
// scratch leaf of its own (its id), as CTest may run them at once.

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// X-1: the walk with planet_count 9 and no image reaches index 8 (F-1).
UTEST(enemy_exit, X_1_walk_9)
{
    (void)utest_result;
    begin("x1");
    tw.dgroup.planet_count = 9;
    marker("X-1");
    (void)enemy_personality_roll(&tw, &ts, &trng);
    returned();
}

// X-2, X-3: the ship roll of 12 and -1 with no override: the kind never set (F-2).
static void ship_case(const char *id, int16_t pers)
{
    begin(id);
    int16_t kind = 0;
    marker(id);
    (void)enemy_ship_roll(&tw, pers, &kind, &trng);
    returned();
}

UTEST(enemy_exit, X_2_ship_12)
{
    (void)utest_result;
    ship_case("X-2", 12);
}

UTEST(enemy_exit, X_3_ship_minus_1)
{
    (void)utest_result;
    ship_case("X-3", -1);
}

// X-4: the add with count 0 (F-4); X-5: with market 6 (F-5).
static void add_case(const char *id, int16_t count, uint8_t market)
{
    begin(id);
    tw.game.enemy.cargo_capacity = 20;
    tw.enemy_crew.enemy_market = market;
    FILEOBJ *f = op_open(NULL, 0);
    if (f == NULL) {
        exit(98);
    }
    marker(id);
    enemy_cargo_add(&tw, 50, count, 140, 140, f, &trng);
    returned();
}

UTEST(enemy_exit, X_4_add_count_0)
{
    (void)utest_result;
    add_case("X-4", 0, 0);
}

UTEST(enemy_exit, X_5_add_market_6)
{
    (void)utest_result;
    add_case("X-5", 1, 6);
}

// X-6, X-7: the generate of 12 and -1 (F-3); X-8: OP.CRG a folder with cargo (10), the
// original's error_exit(94h); X-9: the same with personality 6, error_exit(E3h).
static void gen_case(const char *id, int16_t pers, bool folder)
{
    begin(id);
    tw.game.enemy.cargo_capacity = 10;
    if (folder) {
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/OP.CRG", cur);
        if (!host_make_dirs(path)) {
            exit(98);
        }
    }
    marker(id);
    enemy_cargo_generate(&tw, 0, pers, &trng);
    returned();
}

UTEST(enemy_exit, X_6_generate_12)
{
    (void)utest_result;
    gen_case("X-6", 12, false);
}

UTEST(enemy_exit, X_7_generate_minus_1)
{
    (void)utest_result;
    gen_case("X-7", -1, false);
}

UTEST(enemy_exit, X_8_folder_cargo)
{
    (void)utest_result;
    gen_case("X-8", 10, true);
}

UTEST(enemy_exit, X_9_folder_empty)
{
    (void)utest_result;
    gen_case("X-9", 6, true);
}

#endif

UTEST_STATE();

int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "space.enemy needs SDL_VIDEO_DRIVER=dummy\n");
        return 2;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
