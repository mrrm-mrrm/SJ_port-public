// [DR-1.0.1 #183] persist.file (TA-1.0.1.7 §4.3, §8, AD-5; TA-1.0.1 §4.8; GD-1.0.1 PD-12, RL-20;
// coding plan CP_183 §4): the save file's CRC-32, build and reader's check. The test has its own
// bitwise CRC (checked against "123456789" before use) and its own model of the file, so nothing
// expected is computed by persist_file.c. Synthetic spans have byte j of record r equal to
// (59r + 7j + 3) mod 256, every record a different r below 256. Every file handed to the reader
// lies in a heap block of exactly its size, so the sanitizer build sees any over-read; a crafted
// file is re-sealed with the test's CRC unless its row is about the CRC. Outputs of a refusal are
// prefilled and asserted unchanged. The O cases read SJPORT_GAME_DIR's saves S1-S7 and skip
// without it.
// [DR-1.0.1 #173] The file has five sections, ECHP the fifth (TA-1.0.1.7 §4.3 as amended
// 2026-11-29, §8; coding plan CP_173 §4 F-1 to F-9, D-11): the test's model gains ECHP, every
// input a 144-entry enemy crew table whose entries have distinct high and low bytes, and every
// reader's scratch table is prefilled with a sentinel that entries 0-119 must keep.

// getenv and fopen are the C library's; MSVC's CRT asks for their _s forms, which are not portable
// C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "game/world/world.h"
#include "persist/persist.h"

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

// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))
#define PATH_LEN 1024

enum {
    TABLE_END = 68, /* [DR-1.0.1 #173] five sections */
    FRAME = 72,
    OWNR = 132,
    ECHP = 48, /* [DR-1.0.1 #173] */
    ECHP_FIRST = 120,
    SLOTS = 144,
    SENTINEL = 0x5A5A,
    OWNERS = 66,
    ITEMS = 160,
    BLOCK_ITEMS = 16,
    PORTS = 6,
    LOG_LEN = 35,

    // The synthetic records' numbers, all below 256 so that no two spans share bytes.
    R_CRW = 1,
    R_CRG = 2,
    R_ITEM = 10,
    R_GSF = 180,
    R_PTY = 190,
    R_BLOCK = 200,
    R_ROL = 240,
    R_LOG = 246,
    R_EXTRA = 247
};

// ------------------------------------------------------------------------------------- helpers

// Blocks the cases allocate, freed at the next case's start, so a failed assertion leaks nothing
// past its case.
#define ALLOCS_MAX 256
static void *allocs[ALLOCS_MAX];

static void *adopt(void *p)
{
    size_t i = 0;
    while (i < ALLOCS_MAX && allocs[i] != NULL) {
        i++;
    }
    if (p == NULL || i == ALLOCS_MAX) {
        fprintf(stderr, "test_persist_file: out of memory\n");
        exit(97);
    }
    allocs[i] = p;
    return p;
}

// n bytes, zero; a block of exactly n bytes (one for 0).
static uint8_t *xalloc(size_t n) { return adopt(calloc(n > 0 ? n : 1, 1)); }

static void allocs_release(void)
{
    for (size_t i = 0; i < ALLOCS_MAX; i++) {
        free(allocs[i]);
        allocs[i] = NULL;
    }
}

static uint8_t synth(int r, size_t j)
{
    return (uint8_t)(59u * (unsigned)r + 7u * (unsigned)j + 3u);
}

// nrec records of size bytes from record first on at p.
static void fill(uint8_t *p, int first, size_t nrec, size_t size)
{
    for (size_t k = 0; k < nrec * size; k++) {
        p[k] = synth(first + (int)(k / size), k % size);
    }
}

static void put16(uint8_t *p, unsigned v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8 & 0xFFu);
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8 & 0xFFu);
    p[2] = (uint8_t)(v >> 16 & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

static unsigned le16(const uint8_t *p) { return (unsigned)p[0] | (unsigned)p[1] << 8; }

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

// Whether got equals want, the first difference on stderr.
static bool same(const char *what, const uint8_t *got, const uint8_t *want, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (got[i] != want[i]) {
            fprintf(stderr, "%s: byte %zu is %02X, expected %02X\n", what, i, got[i], want[i]);
            return false;
        }
    }
    return true;
}

static bool all_bytes(const void *p, size_t n, uint8_t v)
{
    const uint8_t *b = p;
    for (size_t i = 0; i < n; i++) {
        if (b[i] != v) {
            return false;
        }
    }
    return true;
}

// The test's own CRC-32: reflected EDB88320h, start and final XOR FFFFFFFFh.
static uint32_t ref_crc(const uint8_t *b, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= b[i];
        for (int k = 0; k < 8; k++) {
            c = (c & 1u) != 0 ? (c >> 1) ^ 0xEDB88320u : c >> 1;
        }
    }
    return c ^ 0xFFFFFFFFu;
}

static bool ref_crc_ok(void)
{
    static const uint8_t check[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    return ref_crc(check, sizeof check) == 0xCBF43926u;
}

// Each case starts with the last case's blocks freed and the test's CRC checked.
#define CASE()                                                                                     \
    do {                                                                                           \
        allocs_release();                                                                          \
        ASSERT_TRUE(ref_crc_ok());                                                                 \
    } while (0)

// ------------------------------------------------------------------------------------- inputs

// Owner k of 66 in OWNR's order: all distinct, each with distinct high and low bytes.
static uint16_t owner_value(int k) { return (uint16_t)((0x11 + k) << 8 | (0xA0 + k)); }

static void owners_distinct(WorldOwners *o)
{
    for (int i = 0; i < 6; i++) {
        o->port[i] = owner_value(i);
    }
    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 10; j++) {
            o->building[i][j] = owner_value(6 + 10 * i + j);
        }
    }
}

static void owners_none(WorldOwners *o)
{
    for (int i = 0; i < 6; i++) {
        o->port[i] = OWNER_NONE;
        for (int j = 0; j < 10; j++) {
            o->building[i][j] = OWNER_NONE;
        }
    }
}

// TA-1.0.1.7 §4.3's OWNR: port[0..5], then building[0][0..9] to building[5][0..9], LE16 each.
static void owners_encode(const WorldOwners *o, uint8_t out[OWNR])
{
    uint8_t *p = out;
    for (int i = 0; i < 6; i++, p += 2) {
        put16(p, o->port[i]);
    }
    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 10; j++, p += 2) {
            put16(p, o->building[i][j]);
        }
    }
}

static bool owners_equal(const WorldOwners *a, const WorldOwners *b)
{
    for (int i = 0; i < 6; i++) {
        if (a->port[i] != b->port[i]) {
            fprintf(stderr, "port[%d] is %04X, expected %04X\n", i, a->port[i], b->port[i]);
            return false;
        }
        for (int j = 0; j < 10; j++) {
            if (a->building[i][j] != b->building[i][j]) {
                fprintf(stderr, "building[%d][%d] is %04X, expected %04X\n", i, j,
                        a->building[i][j], b->building[i][j]);
                return false;
            }
        }
    }
    return true;
}

// [DR-1.0.1 #173] Entry i of the enemy crew table: all distinct, each with distinct high and low
// bytes (high 10h + i, low FFh - i), as an int16 without an implementation-defined conversion.
static uint16_t crew_bits(int i) { return (uint16_t)((0x10 + i) << 8 | (0xFF - i)); }

static int16_t crew_value(int i)
{
    uint16_t u = crew_bits(i);
    return (int16_t)((int32_t)u - (u >= 0x8000u ? 0x10000 : 0));
}

static void crew_distinct(int16_t t[SLOTS])
{
    for (int i = 0; i < SLOTS; i++) {
        t[i] = crew_value(i);
    }
}

static void crew_fill(int16_t t[SLOTS], int16_t v)
{
    for (int i = 0; i < SLOTS; i++) {
        t[i] = v;
    }
}

// TA-1.0.1.7 §4.3's ECHP: entries 120-143, LE16 each.
static void crew_encode(const int16_t t[SLOTS], uint8_t out[ECHP])
{
    for (int k = 0; k < SLOTS - ECHP_FIRST; k++) {
        put16(out + 2 * k, (unsigned)(uint16_t)t[ECHP_FIRST + k]);
    }
}

// Whether a reader's scratch table holds want's entries 120-143 and the sentinel in 0-119.
static bool crew_taken(const int16_t got[SLOTS], const int16_t want[SLOTS])
{
    for (int i = 0; i < SLOTS; i++) {
        int16_t w = i < ECHP_FIRST ? (int16_t)SENTINEL : want[i];
        if (got[i] != w) {
            fprintf(stderr, "enemy_crew_hp[%d] is %04X, expected %04X\n", i,
                    (unsigned)(uint16_t)got[i], (unsigned)(uint16_t)w);
            return false;
        }
    }
    return true;
}

// A .SFI with counts 1/0/1, 160 items, blocks sailor blocks, six ROLs, a 35-byte log and extra
// bytes after it.
static uint8_t *span_sfi(int blocks, uint32_t extra, uint32_t *n)
{
    size_t size = 2 + CHARACTER_SIZE + 2 + 2 + CARGO_SIZE + ITEMS * ITEM_SIZE +
                  (size_t)blocks * BLOCK_ITEMS * ITEM_SIZE + PORTS * ROL_SIZE + 4 + LOG_LEN + extra;
    uint8_t *b = xalloc(size);
    uint8_t *p = b;
    put16(p, 1);
    fill(p + 2, R_CRW, 1, CHARACTER_SIZE);
    p += 2 + CHARACTER_SIZE;
    put16(p, 0);
    p += 2;
    put16(p, 1);
    fill(p + 2, R_CRG, 1, CARGO_SIZE);
    p += 2 + CARGO_SIZE;
    fill(p, R_ITEM, ITEMS, ITEM_SIZE);
    p += ITEMS * ITEM_SIZE;
    fill(p, R_BLOCK, (size_t)blocks * BLOCK_ITEMS, ITEM_SIZE);
    p += (size_t)blocks * BLOCK_ITEMS * ITEM_SIZE;
    fill(p, R_ROL, PORTS, ROL_SIZE);
    p += PORTS * ROL_SIZE;
    put32(p, LOG_LEN);
    fill(p + 4, R_LOG, 1, LOG_LEN);
    p += 4 + LOG_LEN;
    fill(p, R_EXTRA, 1, extra);
    *n = (uint32_t)size;
    return b;
}

// A case's input: the three spans, the owners and their OWNR bytes, [DR-1.0.1 #173] the enemy
// crew table and its ECHP bytes.
typedef struct Input {
    PersistSections in;
    WorldOwners owners;
    uint8_t ownr[OWNR];
    int16_t crew[SLOTS];
    uint8_t echp[ECHP];
} Input;

// G of g bytes; P of p bytes with sailor_count (+10h) sailors; S with blocks sailor blocks and
// extra bytes after its log; owners distinct or all OWNER_NONE, [DR-1.0.1 #173] and the enemy crew
// table with them (distinct, or all 0).
static void input_make(Input *x, uint32_t g, uint32_t p, int sailors, int blocks, uint32_t extra,
                       bool distinct)
{
    uint8_t *gb = xalloc(g);
    fill(gb, R_GSF, 1, g);
    uint8_t *pb = xalloc(p);
    fill(pb, R_PTY, 1, p);
    put16(pb + 0x10, (unsigned)sailors & 0xFFFFu);
    uint32_t s = 0;
    uint8_t *sb = span_sfi(blocks, extra, &s);
    x->in.gsf = gb;
    x->in.pty = pb;
    x->in.sfi = sb;
    x->in.gsf_size = g;
    x->in.pty_size = p;
    x->in.sfi_size = s;
    if (distinct) {
        owners_distinct(&x->owners);
    } else {
        owners_none(&x->owners);
    }
    owners_encode(&x->owners, x->ownr);
    if (distinct) { // [DR-1.0.1 #173]
        crew_distinct(x->crew);
    } else {
        crew_fill(x->crew, 0);
    }
    crew_encode(x->crew, x->echp);
}

// B-1's input: every span at its minimum, two sailors with two blocks, distinct owners.
static void input_std(Input *x) { input_make(x, WORLD_GSF_SIZE, PARTY_SIZE, 2, 2, 0, true); }

// The file of the spans, ownr_len OWNR bytes and [DR-1.0.1 #173] echp_len ECHP bytes, per
// TA-1.0.1.7 §4.3, in a block of its size; sections 4 leaves ECHP out (a file of the first four
// sections only, its table of four entries).
static uint8_t *model_n(const PersistSections *in, const uint8_t *ownr, uint32_t ownr_len,
                        const uint8_t *echp, uint32_t echp_len, int sections, uint32_t *size)
{
    static const char tags[5][5] = {".GSF", ".PTY", ".SFI", "OWNR", "ECHP"};
    const uint8_t *src[5] = {in->gsf, in->pty, in->sfi, ownr, echp};
    uint32_t len[5] = {in->gsf_size, in->pty_size, in->sfi_size, ownr_len, echp_len};
    uint32_t table_end = 8u + 12u * (uint32_t)sections;
    uint32_t n = table_end + 4u;
    for (int i = 0; i < sections; i++) {
        n += len[i];
    }
    uint8_t *f = xalloc(n);
    memcpy(f, "SJPS", 4);
    put16(f + 4, 1);
    put16(f + 6, (unsigned)sections);
    uint32_t at = table_end;
    for (int i = 0; i < sections; i++) {
        uint8_t *e = f + 8 + 12 * i;
        memcpy(e, tags[i], 4);
        put32(e + 4, at);
        put32(e + 8, len[i]);
        memcpy(f + at, src[i], len[i]);
        at += len[i];
    }
    put32(f + at, ref_crc(f, at));
    *size = n;
    return f;
}

static uint8_t *model(const PersistSections *in, const uint8_t *ownr, uint32_t ownr_len,
                      const uint8_t *echp, uint32_t echp_len, uint32_t *size)
{
    return model_n(in, ownr, ownr_len, echp, echp_len, 5, size);
}

static uint8_t *model_of(const Input *x, uint32_t *size)
{
    return model(&x->in, x->ownr, OWNR, x->echp, ECHP, size);
}

// A copy of n bytes in a block of exactly n bytes.
static uint8_t *copy_of(const uint8_t *src, uint32_t n)
{
    uint8_t *f = xalloc(n);
    memcpy(f, src, n);
    return f;
}

// The CRC of the n bytes' first n - 4 written into their last 4.
static void reseal(uint8_t *f, uint32_t n) { put32(f + n - 4, ref_crc(f, n - 4)); }

// Whether persist_file_sections refuses the n bytes at src, copied into a block of exactly n
// bytes, and leaves its prefilled outputs, [DR-1.0.1 #173] the scratch table included, as they
// were.
static bool refused(const uint8_t *src, uint32_t n)
{
    uint8_t *f = copy_of(src, n);
    PersistSections out;
    WorldOwners owners;
    int16_t crew[SLOTS];
    memset(&out, 0x5A, sizeof out);
    memset(&owners, 0x5A, sizeof owners);
    memset(crew, 0x5A, sizeof crew);
    if (persist_file_sections(f, n, &out, &owners, crew)) {
        fprintf(stderr, "a file of %u bytes was taken\n", (unsigned)n);
        return false;
    }
    return all_bytes(&out, sizeof out, 0x5A) && all_bytes(&owners, sizeof owners, 0x5A) &&
           all_bytes(crew, sizeof crew, 0x5A);
}

// Whether persist_file_sections takes the n bytes at src, copied into a block of exactly n bytes,
// with the spans at want's places (68, 68 + g, 68 + g + p), want's sizes and bytes, owners equal
// to want_owners, [DR-1.0.1 #173] and a sentinel scratch table's entries 120-143 want_crew's, its
// entries 0-119 still the sentinel.
static bool taken(const uint8_t *src, uint32_t n, const PersistSections *want,
                  const WorldOwners *want_owners, const int16_t *want_crew)
{
    uint8_t *f = copy_of(src, n);
    PersistSections out;
    WorldOwners owners;
    int16_t crew[SLOTS];
    memset(&out, 0x5A, sizeof out);
    memset(&owners, 0x5A, sizeof owners);
    crew_fill(crew, (int16_t)SENTINEL);
    if (!persist_file_sections(f, n, &out, &owners, crew)) {
        fprintf(stderr, "a file of %u bytes was refused\n", (unsigned)n);
        return false;
    }
    uint32_t g = want->gsf_size;
    uint32_t p = want->pty_size;
    if (out.gsf != f + TABLE_END || out.pty != f + TABLE_END + g ||
        out.sfi != f + TABLE_END + g + p) {
        fprintf(stderr, "a span is off its place\n");
        return false;
    }
    if (out.gsf_size != g || out.pty_size != p || out.sfi_size != want->sfi_size) {
        fprintf(stderr, "spans of %u, %u, %u bytes\n", (unsigned)out.gsf_size,
                (unsigned)out.pty_size, (unsigned)out.sfi_size);
        return false;
    }
    return same(".GSF", out.gsf, want->gsf, g) && same(".PTY", out.pty, want->pty, p) &&
           same(".SFI", out.sfi, want->sfi, want->sfi_size) && owners_equal(&owners, want_owners) &&
           crew_taken(crew, want_crew);
}

// Whether persist_file_build refuses: NULL with *size 0 from a prefilled FFFFFFFFh.
static bool build_refused(const PersistSections *in, const WorldOwners *owners, const int16_t *crew)
{
    uint32_t size = 0xFFFFFFFFu;
    uint8_t *b = persist_file_build(in, owners, crew, &size);
    if (b != NULL) {
        free(b);
        fprintf(stderr, "a build gave %u bytes\n", (unsigned)size);
        return false;
    }
    return size == 0;
}

// ------------------------------------------------------------------------------------- CRC-32

UTEST(file, C_1_crc_empty)
{
    CASE();
    uint8_t *b = xalloc(1);
    b[0] = 0x31;
    EXPECT_EQ(N(0x00000000u), N(persist_crc32(b, 0)));
}

UTEST(file, C_2_crc_check)
{
    CASE();
    uint8_t *b = copy_of((const uint8_t *)"123456789", 9);
    EXPECT_EQ(N(0xCBF43926u), N(persist_crc32(b, 9)));
}

UTEST(file, C_3_crc_size_bounds)
{
    CASE();
    uint8_t *b = copy_of((const uint8_t *)"123456789", 9);
    EXPECT_EQ(N(0x9AE0DAAFu), N(persist_crc32(b, 8)));
}

UTEST(file, C_4_crc_bytes)
{
    CASE();
    uint8_t *zero = xalloc(1);
    EXPECT_EQ(N(0xD202EF8Du), N(persist_crc32(zero, 1)));
    uint8_t *ones = xalloc(4);
    memset(ones, 0xFF, 4);
    EXPECT_EQ(N(0xFFFFFFFFu), N(persist_crc32(ones, 4)));
}

UTEST(file, C_5_crc_every_byte)
{
    CASE();
    uint8_t *b = xalloc(256);
    for (int i = 0; i < 256; i++) {
        b[i] = (uint8_t)i;
    }
    EXPECT_EQ(N(0x29058C73u), N(persist_crc32(b, 256)));
}

// ------------------------------------------------------------------------------------- build

UTEST(file, B_1_build)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t want_n = 0;
    uint8_t *want = model_of(&x, &want_n);
    uint32_t n = 0;
    uint8_t *b = persist_file_build(&x.in, &x.owners, x.crew, &n);
    ASSERT_TRUE(b != NULL);
    adopt(b);
    ASSERT_GT(N(n), 0);
    uint32_t s = x.in.sfi_size;
    // [DR-1.0.1 #173] CP_173 F-1: five sections, ECHP the fifth.
    EXPECT_EQ(N(68u + 13329u + 5290u + s + 132u + 48u + 4u), N(n));
    EXPECT_EQ(N(18871u + s), N(n));
    EXPECT_TRUE(n == want_n && same("B-1", b, want, n));
    EXPECT_TRUE(memcmp(b, "SJPS", 4) == 0);
    EXPECT_EQ(N(1), N(le16(b + 4)));
    EXPECT_EQ(N(5), N(le16(b + 6)));
    EXPECT_TRUE(memcmp(b + 8, ".GSF", 4) == 0);
    EXPECT_TRUE(memcmp(b + 20, ".PTY", 4) == 0);
    EXPECT_TRUE(memcmp(b + 32, ".SFI", 4) == 0);
    EXPECT_TRUE(memcmp(b + 44, "OWNR", 4) == 0);
    EXPECT_TRUE(memcmp(b + 56, "ECHP", 4) == 0);
    EXPECT_EQ(N(68), N(le32(b + 12)));
    EXPECT_EQ(N(13397), N(le32(b + 24)));
    EXPECT_EQ(N(18687), N(le32(b + 36)));
    EXPECT_EQ(N(18687u + s), N(le32(b + 48)));
    EXPECT_EQ(N(18819u + s), N(le32(b + 60)));
    EXPECT_EQ(N(13329), N(le32(b + 16)));
    EXPECT_EQ(N(5290), N(le32(b + 28)));
    EXPECT_EQ(N(s), N(le32(b + 40)));
    EXPECT_EQ(N(132), N(le32(b + 52)));
    EXPECT_EQ(N(48), N(le32(b + 64)));
    EXPECT_EQ(N(ref_crc(b, n - 4)), N(le32(b + n - 4)));
}

UTEST(file, B_2_ownr)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t n = 0;
    uint8_t *b = persist_file_build(&x.in, &x.owners, x.crew, &n);
    ASSERT_TRUE(b != NULL);
    adopt(b);
    ASSERT_GT(N(n), OWNR + ECHP + 4);
    const uint8_t *o = b + n - 4 - ECHP - OWNR;
    for (int k = 0; k < OWNERS; k++) {
        EXPECT_EQ(N(owner_value(k) & 0xFFu), N(o[2 * k]));
        EXPECT_EQ(N(owner_value(k) >> 8), N(o[2 * k + 1]));
    }
    EXPECT_EQ(N(owner_value(65)), N(le16(o + 130)));
    EXPECT_EQ(N(x.owners.building[5][9]), N(le16(o + 130)));

    WorldOwners none;
    owners_none(&none);
    uint32_t n2 = 0;
    uint8_t *b2 = persist_file_build(&x.in, &none, x.crew, &n2);
    ASSERT_TRUE(b2 != NULL);
    adopt(b2);
    ASSERT_EQ(N(n), N(n2));
    EXPECT_TRUE(all_bytes(b2 + n2 - 4 - ECHP - OWNR, OWNR, 0));
}

// [DR-1.0.1 #173] CP_173 F-2: ECHP's 24 words are entries 120-143, little-endian, at n - 52;
// entries 0-119 never reach the file, entry 120 changes ECHP's first word only.
UTEST(file, B_7_echp)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t n = 0;
    uint8_t *b = persist_file_build(&x.in, &x.owners, x.crew, &n);
    ASSERT_TRUE(b != NULL);
    adopt(b);
    ASSERT_GT(N(n), FRAME + ECHP);
    const uint8_t *h = b + n - 52;
    ASSERT_TRUE(h == b + le32(b + 60));
    for (int k = 0; k < SLOTS - ECHP_FIRST; k++) {
        EXPECT_EQ(N(crew_bits(ECHP_FIRST + k) & 0xFFu), N(h[2 * k]));
        EXPECT_EQ(N(crew_bits(ECHP_FIRST + k) >> 8), N(h[2 * k + 1]));
    }
    EXPECT_EQ(N(crew_bits(120)), N(le16(h)));
    EXPECT_EQ(N(crew_bits(143)), N(le16(h + 46)));
    EXPECT_NE(N(h[0]), N(h[1]));

    // Entries 0-119 changed, 119 included: the same file.
    int16_t low[SLOTS];
    memcpy(low, x.crew, sizeof low);
    for (int i = 0; i < ECHP_FIRST; i++) {
        low[i] = (int16_t)(low[i] ^ 0x0101);
    }
    ASSERT_NE(N(x.crew[119]), N(low[119]));
    uint32_t n2 = 0;
    uint8_t *b2 = persist_file_build(&x.in, &x.owners, low, &n2);
    ASSERT_TRUE(b2 != NULL);
    adopt(b2);
    EXPECT_TRUE(n2 == n && same("entries 0-119", b2, b, n));

    // Entry 120 changed: the bytes before the CRC differ at ECHP's first word only.
    int16_t first[SLOTS];
    memcpy(first, x.crew, sizeof first);
    first[120] = (int16_t)(first[120] ^ 0x0101);
    uint32_t n3 = 0;
    uint8_t *b3 = persist_file_build(&x.in, &x.owners, first, &n3);
    ASSERT_TRUE(b3 != NULL);
    adopt(b3);
    ASSERT_EQ(N(n), N(n3));
    int diffs = 0;
    for (uint32_t i = 0; i < n - 4; i++) {
        if (b3[i] != b[i]) {
            diffs++;
            EXPECT_TRUE(i == n - 52 || i == n - 51);
        }
    }
    EXPECT_EQ(2, diffs);
}

UTEST(file, B_3_longer_spans)
{
    CASE();
    Input x;
    input_make(&x, WORLD_GSF_SIZE + 1, PARTY_SIZE + 1, 2, 2, 7, true);
    uint32_t want_n = 0;
    uint8_t *want = model_of(&x, &want_n);
    uint32_t n = 0;
    uint8_t *b = persist_file_build(&x.in, &x.owners, x.crew, &n);
    ASSERT_TRUE(b != NULL);
    adopt(b);
    ASSERT_GT(N(n), 0);
    EXPECT_TRUE(n == want_n && same("B-3", b, want, n));
    EXPECT_EQ(N(13330), N(le32(b + 16)));
    EXPECT_EQ(N(5291), N(le32(b + 28)));
    EXPECT_EQ(N(x.in.sfi_size), N(le32(b + 40)));
}

UTEST(file, B_4_span_fails)
{
    CASE();
    Input x;
    input_make(&x, WORLD_GSF_SIZE - 1, PARTY_SIZE, 2, 2, 0, true);
    EXPECT_TRUE(build_refused(&x.in, &x.owners, x.crew));
    input_make(&x, WORLD_GSF_SIZE, PARTY_SIZE - 1, 2, 2, 0, true);
    EXPECT_TRUE(build_refused(&x.in, &x.owners, x.crew));
    input_std(&x);
    x.in.sfi_size--;
    EXPECT_TRUE(build_refused(&x.in, &x.owners, x.crew));
    input_make(&x, WORLD_GSF_SIZE, PARTY_SIZE, 3, 2, 0, true);
    EXPECT_TRUE(build_refused(&x.in, &x.owners, x.crew));
}

// The .GSF's size claims more than its real bytes: the size guard refuses before any is read.
UTEST(file, B_5_too_large)
{
    CASE();
    Input x;
    input_std(&x);
    uint64_t g = ((uint64_t)UINT32_MAX + 1u) - FRAME - x.in.pty_size - x.in.sfi_size - OWNR - ECHP;
    ASSERT_TRUE(g <= UINT32_MAX && g >= WORLD_GSF_SIZE);
    x.in.gsf_size = (uint32_t)g;
    EXPECT_TRUE(build_refused(&x.in, &x.owners, x.crew));
}

UTEST(file, B_6_repeatable)
{
    CASE();
    Input x;
    input_std(&x);
    uint8_t *g0 = copy_of(x.in.gsf, x.in.gsf_size);
    uint8_t *p0 = copy_of(x.in.pty, x.in.pty_size);
    uint8_t *s0 = copy_of(x.in.sfi, x.in.sfi_size);
    WorldOwners o0 = x.owners;
    int16_t c0[SLOTS];
    memcpy(c0, x.crew, sizeof c0);
    uint32_t n1 = 0;
    uint32_t n2 = 0;
    uint8_t *b1 = persist_file_build(&x.in, &x.owners, x.crew, &n1);
    ASSERT_TRUE(b1 != NULL);
    adopt(b1);
    uint8_t *b2 = persist_file_build(&x.in, &x.owners, x.crew, &n2);
    ASSERT_TRUE(b2 != NULL);
    adopt(b2);
    ASSERT_GT(N(n1), 0);
    EXPECT_TRUE(n1 == n2 && same("B-6", b2, b1, n1));
    EXPECT_TRUE(same(".GSF", x.in.gsf, g0, x.in.gsf_size));
    EXPECT_TRUE(same(".PTY", x.in.pty, p0, x.in.pty_size));
    EXPECT_TRUE(same(".SFI", x.in.sfi, s0, x.in.sfi_size));
    EXPECT_TRUE(owners_equal(&x.owners, &o0));
    // [DR-1.0.1 #173] CP_173 F-3: the table only read.
    EXPECT_EQ(0, memcmp(x.crew, c0, sizeof c0));
}

// ------------------------------------------------------------------------------------- sections

UTEST(file, S_1_sections)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t n = 0;
    uint8_t *f = model_of(&x, &n);
    ASSERT_GT(N(n), 0);
    EXPECT_TRUE(taken(f, n, &x.in, &x.owners, x.crew));
    EXPECT_EQ(N(owner_value(65)), N(x.owners.building[5][9]));
    // [DR-1.0.1 #173] CP_173 F-4: entry 143 distinct and nonzero, so its decode is seen.
    EXPECT_EQ(N(crew_bits(143)), N((uint16_t)x.crew[143]));
}

UTEST(file, S_2_short)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t n = 0;
    uint8_t *f = model_of(&x, &n);
    ASSERT_GT(N(n), FRAME);
    EXPECT_TRUE(refused(f, 0));
    EXPECT_TRUE(refused(f, 7));
    EXPECT_TRUE(refused(f, 8));
    EXPECT_TRUE(refused(f, 71));
    EXPECT_TRUE(refused(f, n - 1));
}

UTEST(file, S_3_magic)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t n = 0;
    uint8_t *f = model_of(&x, &n);
    ASSERT_GT(N(n), FRAME);
    static const char *const magic[] = {"SJPT", "sjps"};
    for (size_t i = 0; i < 2; i++) {
        uint8_t *c = copy_of(f, n);
        memcpy(c, magic[i], 4);
        reseal(c, n);
        EXPECT_TRUE(refused(c, n));
    }
}

UTEST(file, S_4_version)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t n = 0;
    uint8_t *f = model_of(&x, &n);
    ASSERT_GT(N(n), FRAME);
    static const unsigned version[] = {0, 2, 0xFFFF};
    for (size_t i = 0; i < 3; i++) {
        uint8_t *c = copy_of(f, n);
        put16(c + 4, version[i]);
        reseal(c, n);
        EXPECT_TRUE(refused(c, n));
    }
}

// [DR-1.0.1 #173] CP_173 F-6: counts 4 and 6 in a five-section file, and a valid file of the first
// four sections only (count 4, four entries, its CRC right), are refused.
UTEST(file, S_5_section_count)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t n = 0;
    uint8_t *f = model_of(&x, &n);
    ASSERT_GT(N(n), FRAME);
    static const unsigned count[] = {4, 6};
    for (size_t i = 0; i < 2; i++) {
        uint8_t *c = copy_of(f, n);
        put16(c + 6, count[i]);
        reseal(c, n);
        EXPECT_TRUE(refused(c, n));
    }
    uint32_t n4 = 0;
    uint8_t *four = model_n(&x.in, x.ownr, OWNR, x.echp, ECHP, 4, &n4);
    ASSERT_EQ(N(n - ECHP - 12), N(n4));
    ASSERT_EQ(N(4), N(le16(four + 6)));
    ASSERT_EQ(N(ref_crc(four, n4 - 4)), N(le32(four + n4 - 4)));
    EXPECT_TRUE(refused(four, n4));
}

// [DR-1.0.1 #173] CP_173 F-7: each of the five tags changed in its last byte, and OWNR and ECHP
// swapped.
UTEST(file, S_6_tags)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t n = 0;
    uint8_t *f = model_of(&x, &n);
    ASSERT_GT(N(n), FRAME);
    for (int i = 0; i < 5; i++) {
        uint8_t *c = copy_of(f, n);
        c[8 + 12 * i + 3]++; /* ".GSG", ".PTZ", ".SFJ", "OWNS", "ECHQ" */
        reseal(c, n);
        EXPECT_TRUE(refused(c, n));
    }
    uint8_t *c = copy_of(f, n);
    memcpy(c + 8, ".PTY", 4);
    memcpy(c + 20, ".GSF", 4);
    reseal(c, n);
    EXPECT_TRUE(refused(c, n));
    c = copy_of(f, n);
    memcpy(c + 44, "ECHP", 4);
    memcpy(c + 56, "OWNR", 4);
    reseal(c, n);
    EXPECT_TRUE(refused(c, n));
}

UTEST(file, S_7_crc)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t n = 0;
    uint8_t *f = model_of(&x, &n);
    ASSERT_GT(N(n), FRAME);
    uint32_t at[3] = {TABLE_END, n - 5, n - 1};
    for (int i = 0; i < 3; i++) {
        uint8_t *c = copy_of(f, n);
        c[at[i]] ^= 0x01;
        EXPECT_TRUE(refused(c, n));
    }
}

// [DR-1.0.1 #173] CP_173 F-8, F-9: the layout's anchors on the five-section frame, and ECHP's own
// place: a gap byte between OWNR and ECHP, ECHP over OWNR's last byte, a byte between ECHP and the
// CRC.
UTEST(file, S_8_layout)
{
    CASE();
    Input x;
    input_std(&x);
    uint32_t n = 0;
    uint8_t *f = model_of(&x, &n);
    ASSERT_GT(N(n), FRAME);
    uint32_t o2 = le32(f + 36);
    uint32_t o3 = le32(f + 48);
    uint32_t o4 = le32(f + 60);
    ASSERT_EQ(N(o3 + OWNR), N(o4));
    ASSERT_EQ(N(o4 + ECHP + 4), N(n));

    static const uint32_t gsf_offset[] = {67, 69};
    for (size_t i = 0; i < 2; i++) {
        uint8_t *c = copy_of(f, n);
        put32(c + 12, gsf_offset[i]);
        reseal(c, n);
        EXPECT_TRUE(refused(c, n));
    }

    // A gap byte before the .SFI: the .SFI, OWNR and ECHP one further on.
    uint8_t *gap = xalloc(n + 1);
    memcpy(gap, f, o2);
    memcpy(gap + o2 + 1, f + o2, n - o2);
    put32(gap + 36, o2 + 1);
    put32(gap + 48, o3 + 1);
    put32(gap + 60, o4 + 1);
    reseal(gap, n + 1);
    EXPECT_TRUE(refused(gap, n + 1));

    // OWNR over the .SFI's last byte, ECHP right after it, the file one byte shorter.
    uint8_t *over = xalloc(n - 1);
    memcpy(over, f, o3 - 1);
    memcpy(over + o3 - 1, f + o3, n - o3);
    put32(over + 48, o3 - 1);
    put32(over + 60, o4 - 1);
    reseal(over, n - 1);
    EXPECT_TRUE(refused(over, n - 1));

    // A gap byte between OWNR and ECHP.
    uint8_t *gap4 = xalloc(n + 1);
    memcpy(gap4, f, o4);
    memcpy(gap4 + o4 + 1, f + o4, n - o4);
    put32(gap4 + 60, o4 + 1);
    reseal(gap4, n + 1);
    EXPECT_TRUE(refused(gap4, n + 1));

    // ECHP over OWNR's last byte, the file ending right after it.
    uint8_t *over4 = xalloc(n - 1);
    memcpy(over4, f, o4 - 1);
    memcpy(over4 + o4 - 1, f + o4, n - o4);
    put32(over4 + 60, o4 - 1);
    reseal(over4, n - 1);
    EXPECT_TRUE(refused(over4, n - 1));

    // A byte between ECHP and the CRC.
    uint8_t *tail = xalloc(n + 1);
    memcpy(tail, f, n - 4);
    reseal(tail, n + 1);
    EXPECT_TRUE(refused(tail, n + 1));

    // A .PTY length that would wrap a 32-bit sum.
    uint8_t *wrap = copy_of(f, n);
    put32(wrap + 28, 0xFFFFFFFFu);
    reseal(wrap, n);
    EXPECT_TRUE(refused(wrap, n));
}

// A file of x's spans, its OWNR of ownr_len bytes and [DR-1.0.1 #173] its ECHP of echp_len bytes:
// taken or refused as want says.
static bool sections_row(const Input *x, uint32_t ownr_len, uint32_t echp_len, bool want)
{
    uint8_t ownr[OWNR + 2];
    memcpy(ownr, x->ownr, OWNR);
    ownr[OWNR] = 0;
    ownr[OWNR + 1] = 0;
    uint8_t echp[ECHP + 2];
    memcpy(echp, x->echp, ECHP);
    echp[ECHP] = 0x77;
    echp[ECHP + 1] = 0x66;
    uint32_t n = 0;
    uint8_t *f = model(&x->in, ownr, ownr_len, echp, echp_len, &n);
    return want ? taken(f, n, &x->in, &x->owners, x->crew) : refused(f, n);
}

UTEST(file, S_9_span_checks)
{
    CASE();
    Input x;
    input_make(&x, WORLD_GSF_SIZE - 1, PARTY_SIZE, 2, 2, 0, true);
    EXPECT_TRUE(sections_row(&x, OWNR, ECHP, false));
    input_make(&x, WORLD_GSF_SIZE + 1, PARTY_SIZE, 2, 2, 0, true);
    EXPECT_TRUE(sections_row(&x, OWNR, ECHP, true));
    input_make(&x, WORLD_GSF_SIZE, PARTY_SIZE - 1, 2, 2, 0, true);
    EXPECT_TRUE(sections_row(&x, OWNR, ECHP, false));
    input_make(&x, WORLD_GSF_SIZE, PARTY_SIZE + 1, 2, 2, 0, true);
    EXPECT_TRUE(sections_row(&x, OWNR, ECHP, true));
    input_std(&x);
    x.in.sfi_size--;
    EXPECT_TRUE(sections_row(&x, OWNR, ECHP, false));
    input_make(&x, WORLD_GSF_SIZE, PARTY_SIZE, 3, 2, 0, true);
    EXPECT_TRUE(sections_row(&x, OWNR, ECHP, false));
    input_make(&x, WORLD_GSF_SIZE, PARTY_SIZE, -1, 0, 0, true);
    EXPECT_TRUE(sections_row(&x, OWNR, ECHP, true));
    input_std(&x);
    EXPECT_TRUE(sections_row(&x, OWNR - 1, ECHP, false));
    EXPECT_TRUE(sections_row(&x, OWNR + 1, ECHP, false));
}

// [DR-1.0.1 #173] CP_173 F-5: an ECHP of 46, 47, 49 or 50 bytes is refused, outputs and scratch
// table untouched; of 48 taken.
UTEST(file, S_11_echp_length)
{
    CASE();
    Input x;
    input_std(&x);
    static const uint32_t bad[] = {ECHP - 2, ECHP - 1, ECHP + 1, ECHP + 2};
    for (size_t i = 0; i < 4; i++) {
        EXPECT_TRUE(sections_row(&x, OWNR, bad[i], false));
    }
    EXPECT_TRUE(sections_row(&x, OWNR, ECHP, true));
}

UTEST(file, S_10_round_trip)
{
    CASE();
    for (int k = 0; k < 2; k++) {
        Input x;
        if (k == 0) {
            input_std(&x);
        } else {
            input_make(&x, WORLD_GSF_SIZE + 1, PARTY_SIZE + 1, 2, 2, 7, true);
        }
        uint32_t n = 0;
        uint8_t *b = persist_file_build(&x.in, &x.owners, x.crew, &n);
        ASSERT_TRUE(b != NULL);
        adopt(b);
        ASSERT_GT(N(n), 0);
        EXPECT_TRUE(taken(b, n, &x.in, &x.owners, x.crew));
    }
}
// ------------------------------------------------------------------------------------- sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// dir/name read whole into a block of its size; NULL when it cannot be read.
static uint8_t *read_file(const char *dir, const char *name, uint32_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    *n = 0;
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "%s: missing\n", path);
        return NULL;
    }
    long len = -1;
    if (fseek(f, 0, SEEK_END) == 0) {
        len = ftell(f);
    }
    uint8_t *b = NULL;
    if (len > 0 && fseek(f, 0, SEEK_SET) == 0) {
        b = xalloc((size_t)len);
        if (fread(b, 1, (size_t)len, f) != (size_t)len) {
            b = NULL;
        }
    }
    fclose(f);
    if (b != NULL) {
        *n = (uint32_t)len;
    }
    return b;
}

// O-1: every sandbox save S1-S7 built with all OWNER_NONE and with distinct owners, then sectioned:
// the three spans come back as the files' bytes, the owners as built, [DR-1.0.1 #173] the enemy
// crew table with them (all 0, then distinct).
UTEST(file, O_1_sandbox)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the sandbox's saves are missing");
    }
    for (int i = 1; i <= 7; i++) {
        CASE();
        char name[16];
        Input x;
        uint32_t size[3] = {0, 0, 0};
        uint8_t *part[3];
        static const char *const ext[3] = {"GSF", "PTY", "SFI"};
        for (int k = 0; k < 3; k++) {
            snprintf(name, sizeof name, "S%d.%s", i, ext[k]);
            part[k] = read_file(game_dir(), name, &size[k]);
            ASSERT_TRUE(part[k] != NULL);
        }
        ASSERT_EQ(N(13329), N(size[0]));
        ASSERT_EQ(N(5290), N(size[1]));
        ASSERT_EQ(N(i == 5 || i == 6 ? 103336 : 103301), N(size[2]));
        x.in.gsf = part[0];
        x.in.pty = part[1];
        x.in.sfi = part[2];
        x.in.gsf_size = size[0];
        x.in.pty_size = size[1];
        x.in.sfi_size = size[2];
        for (int d = 0; d < 2; d++) {
            if (d == 0) {
                owners_none(&x.owners);
                crew_fill(x.crew, 0);
            } else {
                owners_distinct(&x.owners);
                crew_distinct(x.crew);
            }
            owners_encode(&x.owners, x.ownr);
            crew_encode(x.crew, x.echp);
            uint32_t want_n = 0;
            uint8_t *want = model_of(&x, &want_n);
            uint32_t n = 0;
            uint8_t *b = persist_file_build(&x.in, &x.owners, x.crew, &n);
            ASSERT_TRUE(b != NULL);
            adopt(b);
            ASSERT_GT(N(n), 0);
            EXPECT_EQ(N(68u + size[0] + size[1] + size[2] + 132u + 48u + 4u), N(n));
            EXPECT_TRUE(n == want_n && same(name, b, want, n));
            EXPECT_TRUE(taken(b, n, &x.in, &x.owners, x.crew));
        }
    }
}

UTEST_MAIN()

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
