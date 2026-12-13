// [DR-1.0.1 #96] [DR-1.0.1 #215] [DR-1.0.1 #248] [DR-1.0.1 #300] shared.records (TA-1.0.1.4 §4.3,
// §8, AD-4, AD-8, AD-9; GD-1.0.1 PD-23, PD-76, RL-5; coding plans CP_96 §4, D-11, CP_215 §4, CP_248
// §4): game/shared's record readers, the save buffer's push and pop and shared_reset, against the
// original's results (SJ_decomp docs/game/characters.md, src/common/game_records.c) and T-1.1's
// dumps.
//
// Four suites. records builds, per case, SCRATCH/<case>: a fake installation (game, its files in
// game/ART), a save folder and a current game, and hands them to content_set_installation and
// files_set_places; its synthetic records have byte j of record r equal to (59r + 7j + 3) mod 256,
// so neighbouring records differ (they repeat every 256; long cargo files stamp each record's
// index) and some values are negative. The expected value of a read is the codec of the file's
// bytes at the original's offset (game/world's codecs are T-1.2's, proven against the dump): a
// keep reader's record is prefilled from 5Ah bytes and its codec bytes must be the prefill with the
// file's bytes laid over it as far as the file reaches, a clear reader's the same over zeros.
// records_dump reads SJPORT_GAME_DIR, SJ_decomp's sandbox, as the installation (the file layer
// opens it read-only) with a scratch copy of its current-game files, against the dump of
// tools.fmt_records_dump (FMT_RECORDS_OUT); without the variable its cases skip. records_trace
// exists only under SJPORT_TRACE. Inputs are asserted non-empty before their properties.
//
// The hand-off store lives for the process: each case asserts it empty first and clears it last
// (CP_96 R-4). Built a second time with SHARED_RECORDS_EXITS as test_shared_records_exits, whose
// records_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake and
// matches its stderr. main refuses to run without SDL's dummy video driver, which keeps every
// fatal's box on stderr.

// getenv and remove are the C library's; MSVC's CRT asks for their _s forms, which are not portable
// C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/content/content.h"
#include "engine/files/files.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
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

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#ifndef FMT_RECORDS_OUT
#error "FMT_RECORDS_OUT names tools.fmt_records_dump's folder (tests/CMakeLists.txt)"
#endif

#define SCRATCH SJPORT_TEST_SCRATCH

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

#define SAVE_SIZE 24000
#define PIM_BLOCK (16 * ITEM_SIZE)

// ------------------------------------------------------------------------------------- helpers

// Blocks the cases allocate, kept here until xfree or the next case's setup frees them, so a
// failed assertion leaks nothing past its case.
#define ALLOCS_MAX 256
static void *allocs[ALLOCS_MAX];

static void *xmalloc(size_t n)
{
    void *p = calloc(n > 0 ? n : 1, 1);
    size_t i = 0;
    while (i < ALLOCS_MAX && allocs[i] != NULL) {
        i++;
    }
    if (p == NULL || i == ALLOCS_MAX) {
        fprintf(stderr, "test_shared_records: out of memory\n");
        exit(97);
    }
    allocs[i] = p;
    return p;
}

static void xfree(void *p)
{
    for (size_t i = 0; p != NULL && i < ALLOCS_MAX; i++) {
        if (allocs[i] == p) {
            allocs[i] = NULL;
            free(p);
            return;
        }
    }
}

static void allocs_release(void)
{
    for (size_t i = 0; i < ALLOCS_MAX; i++) {
        free(allocs[i]);
        allocs[i] = NULL;
    }
}

// Byte j of synthetic record r.
static uint8_t synth(int r, size_t j)
{
    return (uint8_t)(59u * (unsigned)r + 7u * (unsigned)j + 3u);
}

// nrec synthetic records of size bytes from record base on, and extra bytes of the next.
static uint8_t *records_make(size_t size, size_t nrec, size_t extra, int base, size_t *n)
{
    *n = size * nrec + extra;
    uint8_t *p = xmalloc(*n);
    for (size_t k = 0; k < *n; k++) {
        p[k] = synth(base + (int)(k / size), k % size);
    }
    return p;
}

// want's n bytes with file's from off laid over them, as far as the file reaches.
static void overlay(uint8_t *want, size_t n, const uint8_t *file, size_t file_size, size_t off)
{
    for (size_t j = 0; j < n && off + j < file_size; j++) {
        want[j] = file[off + j];
    }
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

static bool all_zero(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != 0) {
            return false;
        }
    }
    return true;
}

static void hex_of(const void *p, size_t n, char *out, size_t size)
{
    const uint8_t *b = p;
    out[0] = '\0';
    for (size_t i = 0; i < n && 2 * i + 2 < size; i++) {
        snprintf(out + 2 * i, size - 2 * i, "%02x", b[i]);
    }
}

// The 5Ah prefill of every keep and clear row, as large as the largest record.
static uint8_t fill5a[PARTY_SIZE];

static void prefill_init(void) { memset(fill5a, 0x5A, sizeof fill5a); }

// ------------------------------------------------------------------------------------- fixture

typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char art[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
    int exports;
} Fixture;

static Fixture fx;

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

// An installation file in game/ART, then the installation indexed again.
static bool put_art(const char *rel, const void *data, size_t n)
{
    return put(fx.art, rel, data, n) && content_set_installation(fx.game);
}

static uint8_t *load(const char *dir, const char *rel, size_t *n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    *n = 0;
    return host_load_file(path, n);
}

static bool count_entry(const char *name, HostPathKind kind, void *ctx)
{
    (void)name;
    (void)kind;
    (*(int *)ctx)++;
    return true;
}

// The entries of a folder; -1 when it cannot be listed.
static int entries(const char *dir)
{
    int n = 0;
    return host_list_folder(dir, count_entry, &n) ? n : -1;
}

// The case's folders rebuilt from nothing; the installation is installation, or game when NULL.
// The open objects, the blocks and game/shared's state are reset, as at a switch.
static bool setup_with(const char *name, const char *installation)
{
    memset(&fx, 0, sizeof fx);
    allocs_release();
    prefill_init();
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, name);
    join(fx.game, fx.root, "game");
    join(fx.art, fx.game, "ART");
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.art) || !host_make_dirs(fx.save) ||
        !host_make_dirs(fx.current)) {
        return false;
    }
    if (!content_set_installation(installation != NULL ? installation : fx.game)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    files_reset();
    mem_reset();
    mem_test_fail_alloc(0);
    // [DR-1.0.1 #126] g_party is game/world's from C5: world_reset right before shared_reset,
    // app_start's order (TA-1.0.1.5 §4.6; CP_126 D-8).
    world_reset();
    shared_reset();
    return true;
}

static bool setup(const char *name) { return setup_with(name, NULL); }

// ------------------------------------------------------------------------------ the hand-off store

#define NAMES_MAX 64
#define NAME_LEN 16

typedef struct Names {
    char items[NAMES_MAX][NAME_LEN];
    size_t count;
} Names;

static bool collect_name(const char *name, HostPathKind kind, void *ctx)
{
    Names *names = ctx;
    (void)kind;
    if (names->count == NAMES_MAX || strlen(name) >= NAME_LEN) {
        return false;
    }
    snprintf(names->items[names->count++], NAME_LEN, "%s", name);
    return true;
}

// The store's named entries, exported into a fresh folder of the case.
static bool handoff_names(Names *names)
{
    char folder[PATH_LEN];
    snprintf(folder, sizeof folder, "%s/handoff_%d", fx.root, fx.exports++);
    memset(names, 0, sizeof *names);
    return files_handoff_export(folder) && host_list_folder(folder, collect_name, names);
}

static bool handoff_has(const char *name)
{
    Names names;
    if (!handoff_names(&names)) {
        return false;
    }
    for (size_t i = 0; i < names.count; i++) {
        if (strcmp(names.items[i], name) == 0) {
            return true;
        }
    }
    return false;
}

static bool handoff_empty(void)
{
    Names names;
    return handoff_names(&names) && names.count == 0;
}

static bool handoff_clear(void)
{
    Names names;
    if (!handoff_names(&names)) {
        return false;
    }
    for (size_t i = 0; i < names.count; i++) {
        files_unlink(names.items[i]);
    }
    return handoff_empty();
}

// A hand-off entry's bytes through the file layer: *n bytes read into buf (at most cap).
static bool entry_read(const char *name, uint8_t *buf, size_t cap, size_t *n)
{
    FILEOBJ *f = file_open(name, "r");
    if (f == NULL) {
        return false;
    }
    *n = file_read(f, buf, (uint32_t)cap);
    file_close(f);
    return true;
}

#define CASE_BEGIN(name)                                                                           \
    do {                                                                                           \
        ASSERT_TRUE(setup(name));                                                                  \
        ASSERT_TRUE(handoff_empty());                                                              \
    } while (0)
#define CASE_END() EXPECT_TRUE(handoff_clear())

// ------------------------------------------------------------------------------- the save buffer

static uint8_t buf_a[SAVE_SIZE];
static uint8_t buf_b[SAVE_SIZE];
static uint8_t entry[SAVE_SIZE + 1];

static void pattern(uint8_t *p, unsigned k)
{
    for (size_t i = 0; i < SAVE_SIZE; i++) {
        p[i] = (uint8_t)(i * k + k / 2u + 1u);
    }
}

// RST-1: every global off the image and the depth 1 after a push; shared_reset puts every one at
// it (AD-4): codec bytes zero, integers 0, every pointer NULL, the next push temp1.sf.
// [DR-1.0.1 #126] The reset split (TA-1.0.1.5 §4.2, §4.6; CP_126 RST-1): g_party is game/world's
// from C5, so shared_reset leaves its bytes as set and world_reset zeroes them.
UTEST(records, RST_1_reset)
{
    CASE_BEGIN("RST_1");
    save_buffer_push();
    ASSERT_TRUE(g_save_buffer != NULL);
    ASSERT_STREQ("temp1.sf", g_sprintf_buf);
    world_party_read(fill5a, &g_party);
    world_prefs_read(fill5a, &g_prefs);
    g_heal_days = 7;
    for (int b = 0; b < 16; b++) {
        g_ship_offsets[b].dx = (int8_t)(b + 1);
        g_ship_offsets[b].dy = (int8_t)-(b + 1);
        g_ship_yoffsets[b] = (int8_t)(b + 1);
    }
    static char dummy[] = "name";
    for (size_t i = 0; i < COUNT(g_mage_spell_names); i++) {
        g_mage_spell_names[i] = dummy;
    }
    for (size_t i = 0; i < COUNT(g_cleric_spell_names); i++) {
        g_cleric_spell_names[i] = dummy;
    }
    uint8_t bytes[PARTY_SIZE];
    world_party_write(&g_party, bytes);
    ASSERT_FALSE(all_zero(bytes, PARTY_SIZE));
    // [DR-1.0.1 #126] The party's bytes as set: fill5a's.
    ASSERT_EQ(0, memcmp(bytes, fill5a, PARTY_SIZE));

    shared_reset();
    // [DR-1.0.1 #126] shared_reset leaves the party as set (CP_126 RST-1).
    world_party_write(&g_party, bytes);
    EXPECT_EQ(0, memcmp(bytes, fill5a, PARTY_SIZE));
    world_prefs_write(&g_prefs, bytes);
    EXPECT_TRUE(all_zero(bytes, PREFS_SIZE));
    EXPECT_TRUE(g_save_buffer == NULL);
    EXPECT_EQ(N(0), N(g_heal_days));
    for (int b = 0; b < 16; b++) {
        world_ship_offset_write(&g_ship_offsets[b], bytes + 2 * b);
        bytes[32 + b] = (uint8_t)g_ship_yoffsets[b];
    }
    EXPECT_TRUE(all_zero(bytes, 48));
    int named = 0;
    for (size_t i = 0; i < COUNT(g_mage_spell_names); i++) {
        named += g_mage_spell_names[i] != NULL;
    }
    for (size_t i = 0; i < COUNT(g_cleric_spell_names); i++) {
        named += g_cleric_spell_names[i] != NULL;
    }
    EXPECT_EQ(0, named);
    EXPECT_TRUE(g_mage_spell_names[68] == NULL);
    EXPECT_TRUE(g_cleric_spell_names[36] == NULL);
    EXPECT_EQ(N(69), N(COUNT(g_mage_spell_names)));
    EXPECT_EQ(N(37), N(COUNT(g_cleric_spell_names)));
    // The depth: the next push writes temp1.sf again.
    save_buffer_push();
    EXPECT_STREQ("temp1.sf", g_sprintf_buf);
    // [DR-1.0.1 #126] world_reset zeroes the party (CP_126 RST-1).
    world_reset();
    world_party_write(&g_party, bytes);
    EXPECT_TRUE(all_zero(bytes, PARTY_SIZE));
    CASE_END();
}

// SAV-1: AD-8 with no buffer: one block allocated and spilled as 24,000 zero bytes.
UTEST(records, SAV_1_push_allocates)
{
    CASE_BEGIN("SAV_1");
    ASSERT_TRUE(g_save_buffer == NULL);
    size_t live = mem_test_live();
    save_buffer_push();
    ASSERT_TRUE(g_save_buffer != NULL);
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_STREQ("temp1.sf", g_sprintf_buf);
    size_t n = 0;
    memset(entry, 0xFF, sizeof entry);
    ASSERT_TRUE(entry_read("TEMP1.SF", entry, sizeof entry, &n));
    EXPECT_EQ(N(SAVE_SIZE), N(n));
    EXPECT_TRUE(all_zero(entry, SAVE_SIZE));
    EXPECT_TRUE(all_zero(g_save_buffer, SAVE_SIZE));
    CASE_END();
}

// SAV-2: a buffer already there: no allocation, its bytes spilled whole.
UTEST(records, SAV_2_push_spills)
{
    CASE_BEGIN("SAV_2");
    pattern(buf_a, 3u);
    memcpy(buf_b, buf_a, SAVE_SIZE);
    g_save_buffer = buf_a;
    size_t live = mem_test_live();
    save_buffer_push();
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(g_save_buffer == buf_a);
    size_t n = 0;
    ASSERT_TRUE(entry_read("temp1.sf", entry, sizeof entry, &n));
    ASSERT_EQ(N(SAVE_SIZE), N(n));
    EXPECT_TRUE(same("TEMP1.SF", entry, buf_a, SAVE_SIZE));
    EXPECT_EQ(N(buf_a[SAVE_SIZE - 1]), N(entry[SAVE_SIZE - 1]));
    EXPECT_TRUE(same("buffer", buf_a, buf_b, SAVE_SIZE));
    CASE_END();
}

// SAV-3: nesting: each pop restores its push's bytes and deletes its own file.
UTEST(records, SAV_3_nesting)
{
    CASE_BEGIN("SAV_3");
    static uint8_t a[SAVE_SIZE];
    static uint8_t b[SAVE_SIZE];
    pattern(a, 5u);
    pattern(b, 11u);
    ASSERT_FALSE(same("a and b", a, b, SAVE_SIZE));
    memcpy(buf_a, a, SAVE_SIZE);
    g_save_buffer = buf_a;
    save_buffer_push();
    memcpy(buf_a, b, SAVE_SIZE);
    save_buffer_push();
    EXPECT_STREQ("temp2.sf", g_sprintf_buf);
    memset(buf_a, 0xC3, SAVE_SIZE);
    save_buffer_pop();
    EXPECT_TRUE(same("first pop", buf_a, b, SAVE_SIZE));
    EXPECT_FALSE(handoff_has("TEMP2.SF"));
    EXPECT_TRUE(handoff_has("TEMP1.SF"));
    save_buffer_pop();
    EXPECT_TRUE(same("second pop", buf_a, a, SAVE_SIZE));
    EXPECT_TRUE(handoff_empty());
    save_buffer_push();
    EXPECT_STREQ("temp1.sf", g_sprintf_buf);
    CASE_END();
}

// ------------------------------------------------------------------------------------- rumours

static const uint8_t xor_key[8] = {0xA1, 0x09, 0x1A, 0xFB, 0x6B, 0x55, 0x1C, 0x9A};

// Three plain records of a rumour file, the last with no space; encoded with the original's key.
static void rum_plain(int file, int r, uint8_t rec[256])
{
    memset(rec, ' ', 256);
    if (r == 2) {
        for (size_t j = 0; j < 256; j++) {
            rec[j] = (uint8_t)('A' + (j + (size_t)file) % 26u);
        }
        return;
    }
    char text[64];
    snprintf(text, sizeof text, "RUMOUR %d OF TEXT%d", r, file);
    memcpy(rec, text, strlen(text));
}

static uint8_t *rum_file(int file, size_t *n)
{
    *n = 3 * 256;
    uint8_t *p = xmalloc(*n);
    for (int r = 0; r < 3; r++) {
        rum_plain(file, r, p + r * 256);
        for (size_t j = 0; j < 256; j++) {
            p[r * 256 + j] = (uint8_t)(p[r * 256 + j] ^ xor_key[j % 8]);
        }
    }
    return p;
}

// rumor_read's result of plain bytes: NUL at 256, trailing spaces cut.
static void rum_expect(const uint8_t plain[256], char out[257])
{
    memcpy(out, plain, 256);
    out[256] = '\0';
    size_t n = strlen(out);
    while (n > 0 && out[n - 1] == ' ') {
        out[--n] = '\0';
    }
}

static bool rum_setup(const char *name)
{
    if (!setup(name)) {
        return false;
    }
    size_t n1 = 0;
    size_t n2 = 0;
    uint8_t *t1 = rum_file(1, &n1);
    uint8_t *t2 = rum_file(2, &n2);
    bool ok = put_art("TEXT1.RUM", t1, n1) && put_art("TEXT2.RUM", t2, n2);
    xfree(t1);
    xfree(t2);
    return ok;
}

// RUM-1: the file by is_true == 0, both sides.
UTEST(records, RUM_1_file_choice)
{
    ASSERT_TRUE(rum_setup("RUM_1"));
    ASSERT_TRUE(handoff_empty());
    uint8_t plain[256];
    char want[257];
    char buf[257];
    rum_plain(2, 0, plain);
    rum_expect(plain, want);
    ASSERT_TRUE(strlen(want) > 0);
    EXPECT_STREQ(want, rumor_read(0, 0, buf));
    rum_plain(1, 0, plain);
    rum_expect(plain, want);
    EXPECT_STREQ(want, rumor_read(1, 0, buf));
    EXPECT_STREQ(want, rumor_read(-1, 0, buf));
    CASE_END();
}

// RUM-2: records 0, 1 and the last, whose 256 bytes hold no space.
UTEST(records, RUM_2_records)
{
    ASSERT_TRUE(rum_setup("RUM_2"));
    ASSERT_TRUE(handoff_empty());
    for (int r = 0; r < 3; r++) {
        uint8_t plain[256];
        char want[257];
        char buf[257];
        memset(buf, 0x77, sizeof buf);
        rum_plain(1, r, plain);
        rum_expect(plain, want);
        EXPECT_TRUE(rumor_read(1, (int16_t)r, buf) == buf);
        EXPECT_EQ(0, memcmp(buf, want, 257));
        EXPECT_EQ(N(r == 2 ? 256 : (int)strlen(want)), N(strlen(buf)));
    }
    char buf[257];
    rumor_read(1, 2, buf);
    EXPECT_EQ(N(256), N(strlen(buf)));
    CASE_END();
}

// RUM-3: past the end the buffer's own bytes are decoded; -1 is a refused seek, record 0.
UTEST(records, RUM_3_ends)
{
    ASSERT_TRUE(rum_setup("RUM_3"));
    ASSERT_TRUE(handoff_empty());
    char buf[257];
    for (size_t j = 0; j < 256; j++) {
        buf[j] = (char)((j < 200 ? 'x' : ' ') ^ xor_key[j % 8]);
    }
    buf[256] = 'z';
    rumor_read(1, 3, buf);
    char want[257];
    memset(want, 0, sizeof want);
    memset(want, 'x', 200);
    EXPECT_EQ(0, memcmp(buf, want, 257));
    uint8_t plain[256];
    rum_plain(1, 0, plain);
    rum_expect(plain, want);
    EXPECT_STREQ(want, rumor_read(1, -1, buf));
    CASE_END();
}

// ------------------------------------------------------------------------------------- cargo

// The codec bytes of a cargo prefilled from 5Ah.
static CARGO cargo_prefilled(void)
{
    CARGO c;
    world_cargo_read(fill5a, &c);
    return c;
}

static bool cargo_is(const CARGO *c, const uint8_t *want, const char *what)
{
    uint8_t got[CARGO_SIZE];
    world_cargo_write(c, got);
    return same(what, got, want, CARGO_SIZE);
}

// CRG-1: records 0, the last, -1 (record 0); past the end keep(0); a partial record keep(40).
UTEST(records, CRG_1_cargo_read)
{
    CASE_BEGIN("CRG_1");
    size_t n = 0;
    uint8_t *file = records_make(CARGO_SIZE, 4, 0, 0, &n);
    ASSERT_TRUE(put_art("CARGO.CRG", file, n));
    const int16_t index[3] = {0, 3, -1};
    const size_t rec[3] = {0, 3, 0};
    for (int k = 0; k < 3; k++) {
        CARGO c = cargo_prefilled();
        cargo_read(index[k], &c);
        EXPECT_TRUE(cargo_is(&c, file + rec[k] * CARGO_SIZE, "cargo_read"));
    }
    CARGO c = cargo_prefilled();
    cargo_read(4, &c);
    EXPECT_TRUE(cargo_is(&c, fill5a, "past the end"));
    xfree(file);
    file = records_make(CARGO_SIZE, 4, 40, 0, &n);
    ASSERT_TRUE(put_art("CARGO.CRG", file, n));
    c = cargo_prefilled();
    cargo_read(4, &c);
    uint8_t want[CARGO_SIZE];
    memcpy(want, fill5a, CARGO_SIZE);
    overlay(want, CARGO_SIZE, file, n, 4 * CARGO_SIZE);
    EXPECT_FALSE(same("partial differs from prefill", want, fill5a, CARGO_SIZE));
    EXPECT_TRUE(cargo_is(&c, want, "partial"));
    xfree(file);
    CASE_END();
}

// A cargo of synthetic record r.
static CARGO cargo_synth(int r)
{
    uint8_t rec[CARGO_SIZE];
    for (size_t j = 0; j < CARGO_SIZE; j++) {
        rec[j] = synth(r, j);
    }
    CARGO c;
    world_cargo_read(rec, &c);
    return c;
}

// Whether dir/rel holds the count word and the given records.
static bool cargo_file_is(const char *dir, const char *rel, uint16_t count, const CARGO *rec,
                          int nrec)
{
    size_t n = 0;
    uint8_t *data = load(dir, rel, &n);
    bool ok = data != NULL && n == 2 + (size_t)nrec * CARGO_SIZE && data[0] == (count & 0xFF) &&
              data[1] == (count >> 8);
    for (int i = 0; ok && i < nrec; i++) {
        ok = cargo_is(&rec[i], data + 2 + (size_t)i * CARGO_SIZE, rel);
    }
    if (!ok) {
        fprintf(stderr, "%s: %zu bytes\n", rel, n);
    }
    host_free(data);
    return ok;
}

// A cargo file of count and nrec synthetic records from base, plus extra bytes.
static uint8_t *cargo_file_make(uint16_t count, size_t nrec, size_t extra, int base, size_t *n)
{
    *n = 2 + nrec * CARGO_SIZE + extra;
    uint8_t *p = xmalloc(*n);
    p[0] = (uint8_t)(count & 0xFF);
    p[1] = (uint8_t)(count >> 8);
    for (size_t k = 0; k + 2 < *n; k++) {
        p[k + 2] = synth(base + (int)(k / CARGO_SIZE), k % CARGO_SIZE);
    }
    return p;
}

// [DR-1.0.1 #215] A cargo file of count and nrec synthetic records from 0, each with its index in
// bytes 0-1, little-endian: synth's records repeat every 256, so records 0, 256 and 512 of a long
// file would look alike.
static uint8_t *cargo_file_make_stamped(uint16_t count, size_t nrec, size_t *n)
{
    uint8_t *p = cargo_file_make(count, nrec, 0, 0, n);
    for (size_t i = 0; i < nrec; i++) {
        p[2 + i * CARGO_SIZE] = (uint8_t)(i & 0xFF);
        p[3 + i * CARGO_SIZE] = (uint8_t)(i >> 8);
    }
    return p;
}

// [DR-1.0.1 #215] Whether records 0 to nrec - 1 of the block are the file's, each at its own
// position; reports the first that is not.
static bool cargo_all_file(const CARGO *c, const uint8_t *file, int nrec)
{
    for (int i = 0; i < nrec; i++) {
        if (!cargo_is(&c[i], file + 2 + (size_t)i * CARGO_SIZE, "record")) {
            fprintf(stderr, "record %d differs from the file's\n", i);
            return false;
        }
    }
    return true;
}

// APP-1: created as count 1 and the record; a count 2 file gets 3 and the record last.
// [DR-1.0.1 #259] The 7FFFh check left with GD:PD-82 (APP-3 holds the word's limits).
UTEST(records, APP_1_append)
{
    CASE_BEGIN("APP_1");
    CARGO p = cargo_synth(10);
    CARGO q = cargo_synth(11);
    CARGO r = cargo_synth(12);
    cargo_file_append(&r, "a.crg");
    EXPECT_TRUE(cargo_file_is(fx.save, "A.CRG", 1, &r, 1));
    size_t n = 0;
    uint8_t *file = cargo_file_make(2, 2, 0, 10, &n);
    ASSERT_TRUE(put(fx.save, "B.CRG", file, n));
    xfree(file);
    cargo_file_append(&r, "b.crg");
    const CARGO three[3] = {p, q, r};
    EXPECT_TRUE(cargo_file_is(fx.save, "B.CRG", 3, three, 3));
    CASE_END();
}

// [DR-1.0.1 #259] Whether dir/rel holds exactly the n bytes of want; reports the length.
static bool file_bytes_are(const char *dir, const char *rel, const uint8_t *want, size_t n)
{
    size_t got_n = 0;
    uint8_t *got = load(dir, rel, &got_n);
    bool ok = got != NULL && got_n == n && memcmp(got, want, n) == 0;
    if (!ok) {
        fprintf(stderr, "%s: %zu bytes, want %zu\n", rel, got_n, n);
    }
    host_free(got);
    return ok;
}

// [DR-1.0.1 #259] One APP-3 file: put file (n bytes) as rel, append r, and expect the file with the
// count word new_word and r last, or (stop) the file byte for byte.
static bool app3_one(const char *rel, const char *name, const uint8_t *file, size_t n,
                     uint16_t new_word, bool stop, const CARGO *r)
{
    if (!put(fx.save, rel, file, n)) {
        return false;
    }
    cargo_file_append(r, name);
    if (stop) {
        return file_bytes_are(fx.save, rel, file, n);
    }
    uint8_t *want = xmalloc(n + CARGO_SIZE);
    memcpy(want, file, n);
    want[0] = (uint8_t)(new_word & 0xFF);
    want[1] = (uint8_t)(new_word >> 8);
    world_cargo_write(r, want + n);
    bool ok = file_bytes_are(fx.save, rel, want, n + CARGO_SIZE);
    xfree(want);
    return ok;
}

// [DR-1.0.1 #259] APP-3 (GD:PD-82; TA-1.0.1.4 §4.3): (a) 32,766 stamped records, word 7FFEh: FF 7F,
// the records unchanged, r last; (b) 32,767, word 7FFFh: the file byte for byte; (c) word 8000h
// with two records: 01 80, r last; (d) word FFFFh with two: 00 00, r last (the 16-bit add kept).
UTEST(records, APP_3_append_limit)
{
    CASE_BEGIN("APP_3");
    CARGO r = cargo_synth(12);
    size_t n = 0;
    uint8_t *file = cargo_file_make_stamped(0x7FFE, 32766, &n);
    EXPECT_TRUE(app3_one("A.CRG", "a.crg", file, n, 0x7FFF, false, &r));
    xfree(file);
    file = cargo_file_make_stamped(0x7FFF, 32767, &n);
    EXPECT_TRUE(app3_one("B.CRG", "b.crg", file, n, 0, true, &r));
    xfree(file);
    file = cargo_file_make(0x8000, 2, 0, 10, &n);
    EXPECT_TRUE(app3_one("C.CRG", "c.crg", file, n, 0x8001, false, &r));
    xfree(file);
    file = cargo_file_make(0xFFFF, 2, 0, 10, &n);
    EXPECT_TRUE(app3_one("D.CRG", "d.crg", file, n, 0x0000, false, &r));
    xfree(file);
    CASE_END();
}

// APP-2: an unresolvable name writes nothing; a file shorter than its count word reads it from a
// zeroed word (D-7): empty gives 1, one byte 5 gives 6.
UTEST(records, APP_2_open_fails_and_short)
{
    CASE_BEGIN("APP_2");
    CARGO r = cargo_synth(12);
    cargo_file_append(&r, "toolongname1.crg");
    EXPECT_EQ(0, entries(fx.save));
    EXPECT_EQ(0, entries(fx.current));
    ASSERT_TRUE(put(fx.save, "D.CRG", "", 0));
    cargo_file_append(&r, "d.crg");
    EXPECT_TRUE(cargo_file_is(fx.save, "D.CRG", 1, &r, 1));
    const uint8_t five = 5;
    ASSERT_TRUE(put(fx.save, "E.CRG", &five, 1));
    cargo_file_append(&r, "e.crg");
    EXPECT_TRUE(cargo_file_is(fx.save, "E.CRG", 6, &r, 1));
    CASE_END();
}

// LOAD-1: missing: NULL, *count kept; count 0: NULL, *count 0, no block; count 1: one record.
UTEST(records, LOAD_1_counts)
{
    CASE_BEGIN("LOAD_1");
    int16_t count = 1234;
    EXPECT_TRUE(cargo_file_load("a.crg", &count) == NULL);
    EXPECT_EQ(N(1234), N(count));
    size_t n = 0;
    uint8_t *file = cargo_file_make(0, 0, 0, 0, &n);
    ASSERT_TRUE(put(fx.save, "Z.CRG", file, n));
    xfree(file);
    size_t live = mem_test_live();
    EXPECT_TRUE(cargo_file_load("z.crg", &count) == NULL);
    EXPECT_EQ(N(0), N(count));
    EXPECT_EQ(N(live), N(mem_test_live()));
    file = cargo_file_make(1, 1, 0, 20, &n);
    ASSERT_TRUE(put(fx.save, "O.CRG", file, n));
    CARGO *c = cargo_file_load("o.crg", &count);
    ASSERT_TRUE(c != NULL);
    EXPECT_EQ(N(1), N(count));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_TRUE(cargo_is(&c[0], file + 2, "record 0"));
    xfree(file);
    CASE_END();
}

// LOAD-2: three distinct records in one block, the last checked.
UTEST(records, LOAD_2_loop)
{
    CASE_BEGIN("LOAD_2");
    size_t n = 0;
    uint8_t *file = cargo_file_make(3, 3, 0, 30, &n);
    ASSERT_TRUE(put(fx.current, "OP.CRG", file, n));
    size_t live = mem_test_live();
    int16_t count = 0;
    CARGO *c = cargo_file_load("op.crg", &count);
    ASSERT_TRUE(c != NULL);
    ASSERT_EQ(N(3), N(count));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    for (int i = 0; i < 3; i++) {
        EXPECT_TRUE(cargo_is(&c[i], file + 2 + (size_t)i * CARGO_SIZE, "record"));
    }
    EXPECT_TRUE(cargo_is(&c[2], file + 2 + 2 * CARGO_SIZE, "record 2"));
    xfree(file);
    CASE_END();
}

// LOAD-3: a short last record keeps the block's zero fill.
UTEST(records, LOAD_3_short)
{
    CASE_BEGIN("LOAD_3");
    size_t n = 0;
    uint8_t *file = cargo_file_make(3, 2, 46, 40, &n);
    ASSERT_TRUE(put(fx.save, "S.CRG", file, n));
    int16_t count = 0;
    CARGO *c = cargo_file_load("s.crg", &count);
    ASSERT_TRUE(c != NULL);
    ASSERT_EQ(N(3), N(count));
    uint8_t want[CARGO_SIZE];
    memset(want, 0, sizeof want);
    overlay(want, CARGO_SIZE, file, n, 2 + 2 * CARGO_SIZE);
    EXPECT_FALSE(all_zero(want, 46));
    EXPECT_TRUE(all_zero(want + 46, CARGO_SIZE - 46));
    EXPECT_TRUE(cargo_is(&c[2], want, "record 2"));
    EXPECT_TRUE(cargo_is(&c[1], file + 2 + CARGO_SIZE, "record 1"));
    xfree(file);
    CASE_END();
}

// LOAD-4: AD-9 (c): 352 records, the last count below the old 353 bound (size 7FE0h); every record
// the file's. [DR-1.0.1 #215]
UTEST(records, LOAD_4_count_352)
{
    CASE_BEGIN("LOAD_4");
    size_t n = 0;
    uint8_t *file = cargo_file_make_stamped(352, 352, &n);
    ASSERT_TRUE(put(fx.save, "BIG.CRG", file, n));
    int16_t count = 0;
    CARGO *c = cargo_file_load("big.crg", &count);
    ASSERT_TRUE(c != NULL);
    ASSERT_EQ(N(352), N(count));
    EXPECT_TRUE(cargo_all_file(c, file, 352));
    EXPECT_TRUE(cargo_is(&c[351], file + 2 + 351 * CARGO_SIZE, "record 351"));
    EXPECT_TRUE(cargo_is(&c[0], file + 2, "record 0"));
    xfree(file);
    CASE_END();
}

// LOAD-5: AD-9 (c): count -353, size +32,707: a block, no record read.
UTEST(records, LOAD_5_negative_count)
{
    CASE_BEGIN("LOAD_5");
    size_t n = 0;
    uint8_t *file = cargo_file_make((uint16_t)0xFE9Fu, 2, 0, 0, &n);
    ASSERT_TRUE(put(fx.save, "NEG.CRG", file, n));
    xfree(file);
    int16_t count = 0;
    CARGO *c = cargo_file_load("neg.crg", &count);
    ASSERT_TRUE(c != NULL);
    EXPECT_EQ(N(-353), N(count));
    uint8_t zero[CARGO_SIZE];
    memset(zero, 0, sizeof zero);
    for (int i = 0; i < 352; i++) {
        EXPECT_TRUE(cargo_is(&c[i], zero, "no record read"));
    }
    CASE_END();
}

// [DR-1.0.1 #215] A stamped cargo file of count records in the save folder, loaded: a block of
// count records, every record the file's, and the named record. The block stays live to the case's
// end, as LOAD-1-LOAD-5's.
static void load_full(int *utest_result, uint16_t count, int named)
{
    size_t n = 0;
    uint8_t *file = cargo_file_make_stamped(count, count, &n);
    ASSERT_TRUE(put(fx.save, "FULL.CRG", file, n));
    size_t live = mem_test_live();
    int16_t got = 0;
    CARGO *c = cargo_file_load("full.crg", &got);
    ASSERT_TRUE(c != NULL);
    ASSERT_EQ(N(count), N(got));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_TRUE(cargo_all_file(c, file, count));
    EXPECT_TRUE(cargo_is(&c[named], file + 2 + (size_t)named * CARGO_SIZE, "named record"));
    xfree(file);
}

// [DR-1.0.1 #215] LOAD-6: AD-9 (c): 353 records (size 803Dh), past the old bound, all read; record
// 352 the first past it.
UTEST(records, LOAD_6_count_353)
{
    CASE_BEGIN("LOAD_6");
    load_full(utest_result, 353, 352);
    CASE_END();
}

// [DR-1.0.1 #215] LOAD-7: AD-9 (c): 704 records (size FFC0h, 65,474 file bytes), the last count
// whose size fits the word, all read; record 703 the read loop's last.
UTEST(records, LOAD_7_count_704)
{
    CASE_BEGIN("LOAD_7");
    load_full(utest_result, 704, 703);
    CASE_END();
}

// [DR-1.0.1 #248] LOAD-9: AD-9 (c) as amended (GD:PD-76; CP_248 D-1): 705 records, the first
// count whose size no longer fits the word (the old FATAL_PORT), all read; record 704 named.
UTEST(records, LOAD_9_count_705)
{
    CASE_BEGIN("LOAD_9");
    load_full(utest_result, 705, 704);
    CASE_END();
}

// [DR-1.0.1 #248] LOAD-10: AD-9 (c) as amended: 32,767 records, the largest positive count word,
// all read; record 32,766 named.
UTEST(records, LOAD_10_count_32767)
{
    CASE_BEGIN("LOAD_10");
    load_full(utest_result, 32767, 32766);
    CASE_END();
}

// [DR-1.0.1 #248] LOAD-11: AD-9 (c) (CP_248 F-12): count word 8000h, two nonzero records after it:
// *count -32,768, one block of ceil(8000h * 5Dh mod 10000h / 5Dh) = ceil(32,768 / 93) = 353
// records, records 0-352 zero, none read.
UTEST(records, LOAD_11_count_8000h)
{
    CASE_BEGIN("LOAD_11");
    size_t n = 0;
    uint8_t *file = cargo_file_make(0x8000u, 2, 0, 0, &n);
    ASSERT_FALSE(all_zero(file + 2, CARGO_SIZE));
    ASSERT_FALSE(all_zero(file + 2 + CARGO_SIZE, CARGO_SIZE));
    ASSERT_TRUE(put(fx.save, "M8.CRG", file, n));
    xfree(file);
    size_t live = mem_test_live();
    int16_t count = 0;
    CARGO *c = cargo_file_load("m8.crg", &count);
    ASSERT_TRUE(c != NULL);
    EXPECT_EQ(N(-32768), N(count));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    uint8_t zero[CARGO_SIZE];
    memset(zero, 0, sizeof zero);
    int nonzero = 0;
    for (int i = 0; i < 353; i++) {
        nonzero += cargo_is(&c[i], zero, "no record read") ? 0 : 1;
    }
    EXPECT_EQ(0, nonzero);
    EXPECT_TRUE(cargo_is(&c[352], zero, "record 352"));
    CASE_END();
}

// [DR-1.0.1 #215] LOAD-8: AD-9 (c): count -1 (word FFA3h): a block of 704 records, all zero, though
// two records of synthetic data follow the count; c[703] reads the block's last record.
UTEST(records, LOAD_8_count_minus_1)
{
    CASE_BEGIN("LOAD_8");
    size_t n = 0;
    uint8_t *file = cargo_file_make(0xFFFFu, 2, 0, 0, &n);
    ASSERT_FALSE(all_zero(file + 2, CARGO_SIZE));
    ASSERT_TRUE(put(fx.save, "M1.CRG", file, n));
    xfree(file);
    size_t live = mem_test_live();
    int16_t count = 0;
    CARGO *c = cargo_file_load("m1.crg", &count);
    ASSERT_TRUE(c != NULL);
    EXPECT_EQ(N(-1), N(count));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    uint8_t zero[CARGO_SIZE];
    memset(zero, 0, sizeof zero);
    int nonzero = 0;
    for (int i = 0; i < 704; i++) {
        nonzero += cargo_is(&c[i], zero, "no record read") ? 0 : 1;
    }
    EXPECT_EQ(0, nonzero);
    CASE_END();
}

// [DR-1.0.1 #252] LOAD-12: AD-9 (c) as amended: count word D3F5h (-11,275), whose size word
// (uint16_t)(D3F5h x 5Dh) is 1, the least a negative count gives: a block of ceil(1 / 93) = 1
// record, zero, none read (the audit's CONST-54a61b4f, CONST-34cf9362, MASK-3ef0ef5e: a block of
// 0 records is no block, error_exit(0EDh)).
UTEST(records, LOAD_12_size_word_1)
{
    CASE_BEGIN("LOAD_12");
    size_t n = 0;
    uint8_t *file = cargo_file_make(0xD3F5u, 2, 0, 0, &n);
    ASSERT_FALSE(all_zero(file + 2, CARGO_SIZE));
    ASSERT_TRUE(put(fx.save, "W1.CRG", file, n));
    xfree(file);
    size_t live = mem_test_live();
    int16_t count = 0;
    CARGO *c = cargo_file_load("w1.crg", &count);
    ASSERT_TRUE(c != NULL);
    EXPECT_EQ(N(-11275), N(count));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    uint8_t zero[CARGO_SIZE];
    memset(zero, 0, sizeof zero);
    EXPECT_TRUE(cargo_is(&c[0], zero, "no record read"));
    CASE_END();
}

// [DR-1.0.1 #252] LOAD-13: D-7: a file shorter than its count word reads it from a zeroed word:
// empty, count 0; one byte 00h, count 0; each NULL with no block (the audit's CONST-1ef34dcf,
// CONST-8a045a8f, CONST-aa75e855, CONST-ea1d8c7d: a word not zeroed gives a count).
UTEST(records, LOAD_13_short_count_word)
{
    CASE_BEGIN("LOAD_13");
    ASSERT_TRUE(put(fx.save, "E0.CRG", "", 0));
    const uint8_t zero_byte = 0;
    ASSERT_TRUE(put(fx.save, "E1.CRG", &zero_byte, 1));
    size_t live = mem_test_live();
    int16_t count = 1234;
    EXPECT_TRUE(cargo_file_load("e0.crg", &count) == NULL);
    EXPECT_EQ(N(0), N(count));
    count = 1234;
    EXPECT_TRUE(cargo_file_load("e1.crg", &count) == NULL);
    EXPECT_EQ(N(0), N(count));
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// CSV-1: cargo_file_save's count word and records; NULL and negative counts write the word only.
UTEST(records, CSV_1_save)
{
    CASE_BEGIN("CSV_1");
    const CARGO three[3] = {cargo_synth(50), cargo_synth(51), cargo_synth(52)};
    cargo_file_save(three, "default.crg", 3);
    EXPECT_TRUE(cargo_file_is(fx.current, "DEFAULT.CRG", 3, three, 3));
    int16_t count = 0;
    CARGO *back = cargo_file_load("default.crg", &count);
    ASSERT_TRUE(back != NULL);
    ASSERT_EQ(N(3), N(count));
    uint8_t want[CARGO_SIZE];
    for (int i = 0; i < 3; i++) {
        world_cargo_write(&three[i], want);
        EXPECT_TRUE(cargo_is(&back[i], want, "round trip"));
    }
    cargo_file_save(three, "z0.crg", 0);
    EXPECT_TRUE(cargo_file_is(fx.save, "Z0.CRG", 0, NULL, 0));
    cargo_file_save(three, "z1.crg", 1);
    EXPECT_TRUE(cargo_file_is(fx.save, "Z1.CRG", 1, three, 1));
    cargo_file_save(NULL, "z2.crg", 2);
    EXPECT_TRUE(cargo_file_is(fx.save, "Z2.CRG", 2, NULL, 0));
    cargo_file_save(three, "z3.crg", -1);
    EXPECT_TRUE(cargo_file_is(fx.save, "Z3.CRG", 0xFFFF, NULL, 0));
    int before = entries(fx.save) + entries(fx.current);
    cargo_file_save(three, "toolongname1.crg", 3);
    EXPECT_EQ(before, entries(fx.save) + entries(fx.current));
    CASE_END();
}

// ------------------------------------------------------------------------------- ship offsets

static bool offsets_are(const uint8_t *want)
{
    uint8_t got[32];
    for (int b = 0; b < 16; b++) {
        world_ship_offset_write(&g_ship_offsets[b], got + 2 * b);
    }
    return same("g_ship_offsets", got, want, 32);
}

static void offsets_dirty(void)
{
    for (int b = 0; b < 16; b++) {
        g_ship_offsets[b].dx = 0x55;
        g_ship_offsets[b].dy = 0x55;
        g_ship_yoffsets[b] = 0x55;
    }
}

// OFF-1: types 0, 1 and the last: the record's 16 pairs, [15] included.
UTEST(records, OFF_1_records)
{
    CASE_BEGIN("OFF_1");
    size_t n = 0;
    uint8_t *file = records_make(32, 4, 0, 0, &n);
    ASSERT_TRUE(put_art("OFFSET.DAT", file, n));
    const int16_t types[3] = {0, 1, 3};
    for (int k = 0; k < 3; k++) {
        offsets_dirty();
        ship_offsets_load(types[k]);
        EXPECT_TRUE(offsets_are(file + types[k] * 32));
    }
    SHIP_OFFSET last;
    world_ship_offset_read(file + 3 * 32 + 30, &last);
    EXPECT_EQ(N(last.dx), N(g_ship_offsets[15].dx));
    EXPECT_EQ(N(last.dy), N(g_ship_offsets[15].dy));
    xfree(file);
    CASE_END();
}

// OFF-2: type -1 means 1; -2 is a refused seek, record 0.
UTEST(records, OFF_2_minus_one)
{
    CASE_BEGIN("OFF_2");
    size_t n = 0;
    uint8_t *file = records_make(32, 4, 0, 0, &n);
    ASSERT_TRUE(put_art("OFFSET.DAT", file, n));
    const int16_t types[3] = {-2, -1, 0};
    const int rec[3] = {0, 1, 0};
    for (int k = 0; k < 3; k++) {
        offsets_dirty();
        ship_offsets_load(types[k]);
        EXPECT_TRUE(offsets_are(file + rec[k] * 32));
    }
    xfree(file);
    CASE_END();
}

// OFF-3: cleared first: past the end all zero; 8 bytes past the records give 4 pairs.
UTEST(records, OFF_3_clear_first)
{
    CASE_BEGIN("OFF_3");
    size_t n = 0;
    uint8_t *file = records_make(32, 4, 0, 0, &n);
    ASSERT_TRUE(put_art("OFFSET.DAT", file, n));
    offsets_dirty();
    ship_offsets_load(4);
    uint8_t want[32];
    memset(want, 0, sizeof want);
    EXPECT_TRUE(offsets_are(want));
    xfree(file);
    file = records_make(32, 4, 8, 0, &n);
    ASSERT_TRUE(put_art("OFFSET.DAT", file, n));
    offsets_dirty();
    ship_offsets_load(4);
    overlay(want, 32, file, n, 4 * 32);
    EXPECT_FALSE(all_zero(want, 8));
    EXPECT_TRUE(offsets_are(want));
    xfree(file);
    CASE_END();
}

static bool yoffsets_are(const uint8_t *want)
{
    uint8_t got[16];
    memcpy(got, g_ship_yoffsets, 16);
    return same("g_ship_yoffsets", got, want, 16);
}

// YOF-1: as OFF-1 to OFF-3 for YOFFSET.DAT's 16 signed bytes.
UTEST(records, YOF_1_yoffsets)
{
    CASE_BEGIN("YOF_1");
    size_t n = 0;
    uint8_t *file = records_make(16, 4, 0, 0, &n);
    ASSERT_TRUE(put_art("YOFFSET.DAT", file, n));
    const int16_t types[6] = {0, 1, 3, -2, -1, 0};
    const int rec[6] = {0, 1, 3, 0, 1, 0};
    for (int k = 0; k < 6; k++) {
        offsets_dirty();
        ship_yoffsets_load(types[k]);
        EXPECT_TRUE(yoffsets_are(file + rec[k] * 16));
    }
    // [15] of the last record, a signed byte.
    ship_yoffsets_load(3);
    EXPECT_EQ(N(file[3 * 16 + 15]), N((uint8_t)g_ship_yoffsets[15]));
    uint8_t want[16];
    memset(want, 0, sizeof want);
    offsets_dirty();
    ship_yoffsets_load(4);
    EXPECT_TRUE(yoffsets_are(want));
    xfree(file);
    file = records_make(16, 4, 4, 0, &n);
    ASSERT_TRUE(put_art("YOFFSET.DAT", file, n));
    offsets_dirty();
    ship_yoffsets_load(4);
    overlay(want, 16, file, n, 4 * 16);
    EXPECT_FALSE(all_zero(want, 4));
    EXPECT_TRUE(yoffsets_are(want));
    xfree(file);
    CASE_END();
}

// ------------------------------------------------------------------------------------- ships

static ITEM sentinel_items[1];

static SHIP ship_prefilled(void)
{
    SHIP s;
    world_ship_read(fill5a, &s);
    s.weapons_items = sentinel_items;
    return s;
}

static bool ship_is(const SHIP *s, const uint8_t *want, const char *what)
{
    uint8_t got[SHIP_SIZE];
    world_ship_write(s, got);
    return same(what, got, want, SHIP_SIZE);
}

// SHP-1: records 0 and the last; -2 (record 0) and -1 (record 1); past the end clear(0); a
// partial clear(100); weapons_items untouched in all.
UTEST(records, SHP_1_ship_read)
{
    CASE_BEGIN("SHP_1");
    size_t n = 0;
    uint8_t *file = records_make(SHIP_SIZE, 3, 0, 0, &n);
    ASSERT_TRUE(put_art("SHIPS.SHI", file, n));
    const int16_t types[4] = {0, 2, -2, -1};
    const int rec[4] = {0, 2, 0, 1};
    for (int k = 0; k < 4; k++) {
        SHIP s = ship_prefilled();
        ship_read(types[k], &s);
        EXPECT_TRUE(ship_is(&s, file + rec[k] * SHIP_SIZE, "ship_read"));
        EXPECT_TRUE(s.weapons_items == sentinel_items);
    }
    uint8_t want[SHIP_SIZE];
    memset(want, 0, sizeof want);
    SHIP s = ship_prefilled();
    ship_read(3, &s);
    EXPECT_TRUE(ship_is(&s, want, "past the end"));
    EXPECT_TRUE(s.weapons_items == sentinel_items);
    xfree(file);
    file = records_make(SHIP_SIZE, 3, 100, 0, &n);
    ASSERT_TRUE(put_art("SHIPS.SHI", file, n));
    s = ship_prefilled();
    ship_read(3, &s);
    overlay(want, SHIP_SIZE, file, n, 3 * SHIP_SIZE);
    EXPECT_FALSE(all_zero(want, 100));
    EXPECT_TRUE(all_zero(want + 100, SHIP_SIZE - 100));
    EXPECT_TRUE(ship_is(&s, want, "partial"));
    EXPECT_TRUE(s.weapons_items == sentinel_items);
    xfree(file);
    CASE_END();
}

// ------------------------------------------------------------------------------------- items

static ITEM item_prefilled(void)
{
    ITEM it;
    world_item_read(fill5a, &it);
    return it;
}

static bool item_is(const ITEM *it, const uint8_t *want, const char *what)
{
    uint8_t got[ITEM_SIZE];
    world_item_write(it, got);
    return same(what, got, want, ITEM_SIZE);
}

// item_read's expectation: base with the file's bytes at off over it, fired -10.
static void item_expect(uint8_t want[ITEM_SIZE], const uint8_t *base, const uint8_t *file, size_t n,
                        size_t off)
{
    memcpy(want, base, ITEM_SIZE);
    overlay(want, ITEM_SIZE, file, n, off);
    want[0x3B] = 0xF6;
    want[0x3C] = 0xF6;
}

// ITM-1: ids 0, the last, -1 (record 0), the file's fired bytes replaced by -10.
UTEST(records, ITM_1_item_read)
{
    CASE_BEGIN("ITM_1");
    size_t n = 0;
    uint8_t *file = records_make(ITEM_SIZE, 4, 0, 0, &n);
    ASSERT_TRUE(put_art("ITEMS.ITM", file, n));
    const int16_t ids[3] = {0, 3, -1};
    const size_t rec[3] = {0, 3, 0};
    for (int k = 0; k < 3; k++) {
        ASSERT_NE(N(0xF6), N(file[rec[k] * ITEM_SIZE + 0x3B]));
        ASSERT_NE(N(0xF6), N(file[rec[k] * ITEM_SIZE + 0x3C]));
        ITEM it = item_prefilled();
        item_read(ids[k], &it);
        uint8_t want[ITEM_SIZE];
        item_expect(want, fill5a, file, n, rec[k] * ITEM_SIZE);
        EXPECT_TRUE(item_is(&it, want, "item_read"));
        EXPECT_EQ(N(-10), N(it.fired_sec));
        EXPECT_EQ(N(-10), N(it.fired_min));
    }
    xfree(file);
    CASE_END();
}

// ITM-2: past the end keep(0), a partial keep(68), each with fired -10.
UTEST(records, ITM_2_keep)
{
    CASE_BEGIN("ITM_2");
    size_t n = 0;
    uint8_t *file = records_make(ITEM_SIZE, 4, 68, 0, &n);
    ASSERT_TRUE(put_art("ITEMS.ITM", file, n));
    ITEM it = item_prefilled();
    item_read(5, &it);
    uint8_t want[ITEM_SIZE];
    item_expect(want, fill5a, file, n, 5 * ITEM_SIZE);
    EXPECT_TRUE(item_is(&it, want, "past the end"));
    it = item_prefilled();
    item_read(4, &it);
    item_expect(want, fill5a, file, n, 4 * ITEM_SIZE);
    EXPECT_FALSE(same("partial differs", want, fill5a, 68));
    EXPECT_EQ(N(file[4 * ITEM_SIZE + 67]), N(want[67]));
    EXPECT_EQ(N(0x5A), N(want[68]));
    EXPECT_TRUE(item_is(&it, want, "partial"));
    EXPECT_EQ(N(0x5A), N(want[ITEM_SIZE - 1]));
    xfree(file);
    CASE_END();
}

// ------------------------------------------------------------------------------------ ship_load

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)(v >> 8);
}

// The installation of SLD-1, SLD-2 and TRC-1: ships 0-2 with ship 1's slots given, items 0-3
// (item 1's flags 8001h, durability 127 / 128 by durability_1), OFFSET.DAT and YOFFSET.DAT with
// 4 records. ITEMS.ITM is left out without items.
typedef struct LoadFiles {
    uint8_t *ships, *items, *offsets, *yoffsets;
    size_t n_ships, n_items, n_offsets, n_yoffsets;
} LoadFiles;

static const int16_t sld_slots[10] = {0, 0, 0, 1, 0, 0, 0, 0, 2, 1};

static bool load_files(LoadFiles *lf, uint8_t unknown_196, uint8_t durability_1, bool items)
{
    memset(lf, 0, sizeof *lf);
    lf->ships = records_make(SHIP_SIZE, 3, 0, 0, &lf->n_ships);
    uint8_t *s1 = lf->ships + SHIP_SIZE;
    for (int i = 0; i < 10; i++) {
        put16(s1 + 0xD6 + i * 14, (uint16_t)sld_slots[i]);
    }
    s1[0x196] = unknown_196;
    lf->items = records_make(ITEM_SIZE, 4, 0, 100, &lf->n_items);
    put16(lf->items + ITEM_SIZE + 0x26, 0x8001);
    lf->items[ITEM_SIZE + 0x47] = durability_1;
    lf->offsets = records_make(32, 4, 0, 7, &lf->n_offsets);
    lf->yoffsets = records_make(16, 4, 0, 9, &lf->n_yoffsets);
    return put_art("SHIPS.SHI", lf->ships, lf->n_ships) &&
           (!items || put_art("ITEMS.ITM", lf->items, lf->n_items)) &&
           put_art("OFFSET.DAT", lf->offsets, lf->n_offsets) &&
           put_art("YOFFSET.DAT", lf->yoffsets, lf->n_yoffsets);
}

static void load_files_free(LoadFiles *lf)
{
    xfree(lf->ships);
    xfree(lf->items);
    xfree(lf->offsets);
    xfree(lf->yoffsets);
}

// weapons[i] prefilled from 5Ah + i.
static void weapons_prefill(ITEM weapons[10], uint8_t pre[10][ITEM_SIZE])
{
    for (int i = 0; i < 10; i++) {
        memset(pre[i], 0x5A + i, ITEM_SIZE);
        world_item_read(pre[i], &weapons[i]);
    }
}

// ship_load's expectation for slot i: an item 0 clears only id; another item is item_read over
// the prefill, flags bit 6 set, ac_magic the durability byte.
static void weapon_expect(uint8_t want[ITEM_SIZE], const uint8_t pre[ITEM_SIZE], int16_t item,
                          const uint8_t *items, size_t n_items)
{
    if (item == 0) {
        memcpy(want, pre, ITEM_SIZE);
        want[0x28] = 0;
        want[0x29] = 0;
        return;
    }
    item_expect(want, pre, items, n_items, (size_t)item * ITEM_SIZE);
    want[0x26] = (uint8_t)(want[0x26] | 0x40);
    want[0x46] = want[0x47];
}

// SLD-1: the slots loop, the hull, the offsets of record type (not type - 1), weapons_items.
UTEST(records, SLD_1_ship_load)
{
    CASE_BEGIN("SLD_1");
    LoadFiles lf;
    ASSERT_TRUE(load_files(&lf, 0, 127, true));
    ITEM weapons[10];
    uint8_t pre[10][ITEM_SIZE];
    weapons_prefill(weapons, pre);
    SHIP s = ship_prefilled();
    ship_load(&s, weapons, 1);
    // The slots as given, item 1 and 2 distinct.
    ASSERT_EQ(N(1), N(s.slots[3].item));
    ASSERT_EQ(N(2), N(s.slots[8].item));
    ASSERT_EQ(N(1), N(s.slots[9].item));
    ASSERT_FALSE(same("items 1 and 2", lf.items + ITEM_SIZE, lf.items + 2 * ITEM_SIZE, ITEM_SIZE));
    for (int i = 0; i < 10; i++) {
        uint8_t want[ITEM_SIZE];
        weapon_expect(want, pre[i], sld_slots[i], lf.items, lf.n_items);
        EXPECT_TRUE(item_is(&weapons[i], want, "weapon"));
    }
    EXPECT_EQ(N(0x8041), N(weapons[3].flags));
    EXPECT_EQ(N(0x8041), N(weapons[9].flags));
    EXPECT_EQ(N(weapons[9].durability), N(weapons[9].ac_magic));
    EXPECT_EQ(N(0), N(weapons[0].id));
    uint8_t want[SHIP_SIZE];
    memcpy(want, lf.ships + SHIP_SIZE, SHIP_SIZE);
    want[0xD2] = want[0xD4];
    want[0xD3] = want[0xD5];
    want[0x164] = want[0x194];
    EXPECT_TRUE(ship_is(&s, want, "ship"));
    EXPECT_EQ(N(s.hull_max), N(s.hull));
    EXPECT_TRUE(s.weapons_items == weapons);
    EXPECT_TRUE(offsets_are(lf.offsets + 1 * 32));
    EXPECT_TRUE(yoffsets_are(lf.yoffsets + 1 * 16));
    EXPECT_FALSE(same("records 0 and 1", lf.offsets, lf.offsets + 32, 32));
    load_files_free(&lf);
    CASE_END();
}

// SLD-2: unknown_196 0 and 1; no weapons (no item read: ITEMS.ITM is absent, so a read would be
// FATAL_FILE); durability 127 and 128.
UTEST(records, SLD_2_guards)
{
    CASE_BEGIN("SLD_2");
    LoadFiles lf;
    ASSERT_TRUE(load_files(&lf, 1, 128, false));
    SHIP s = ship_prefilled();
    ship_load(&s, NULL, 1);
    EXPECT_TRUE(s.weapons_items == NULL);
    EXPECT_EQ(N(lf.ships[SHIP_SIZE + 0x164]), N(s.maneuver_base));
    EXPECT_NE(N(s.maneuver), N(s.maneuver_base));
    load_files_free(&lf);
    ASSERT_TRUE(load_files(&lf, 0, 128, true));
    ITEM weapons[10];
    uint8_t pre[10][ITEM_SIZE];
    weapons_prefill(weapons, pre);
    s = ship_prefilled();
    ship_load(&s, weapons, 1);
    EXPECT_EQ(N(s.maneuver), N(s.maneuver_base));
    EXPECT_EQ(N(128), N(weapons[3].durability));
    EXPECT_EQ(N(-128), N(weapons[3].ac_magic));
    load_files_free(&lf);
    ASSERT_TRUE(load_files(&lf, 0, 127, true));
    weapons_prefill(weapons, pre);
    ship_load(&s, weapons, 1);
    EXPECT_EQ(N(127), N(weapons[3].ac_magic));
    load_files_free(&lf);
    CASE_END();
}

// ------------------------------------------------------------------------------------- the party

static bool party_is(const PARTY *p, const uint8_t *want, const char *what)
{
    static uint8_t got[PARTY_SIZE];
    world_party_write(p, got);
    return same(what, got, want, PARTY_SIZE);
}

// PTY-1: the record (crew[9] checked); missing: all zero; short: clear(100); the writer's bytes and
// round trip; an unresolvable name writes nothing.
UTEST(records, PTY_1_party)
{
    CASE_BEGIN("PTY_1");
    size_t n = 0;
    uint8_t *file = records_make(PARTY_SIZE, 1, 0, 3, &n);
    ASSERT_TRUE(put(fx.current, "DEFAULT.PTY", file, n));
    static PARTY p;
    world_party_read(fill5a, &p);
    party_read(&p, "default.pty");
    EXPECT_TRUE(party_is(&p, file, "party_read"));
    uint8_t crew9[CHARACTER_SIZE];
    world_character_write(&p.crew[9], crew9);
    EXPECT_TRUE(same("crew[9]", crew9, file + 0x1E + 9 * CHARACTER_SIZE, CHARACTER_SIZE));
    static uint8_t zero[PARTY_SIZE];
    world_party_read(fill5a, &p);
    party_read(&p, "nosuch.pty");
    EXPECT_TRUE(party_is(&p, zero, "missing"));
    ASSERT_TRUE(put(fx.current, "DEFAULT.PTY", file, 100));
    world_party_read(fill5a, &p);
    party_read(&p, "default.pty");
    static uint8_t want[PARTY_SIZE];
    memset(want, 0, sizeof want);
    memcpy(want, file, 100);
    EXPECT_TRUE(party_is(&p, want, "short"));
    world_party_read(file, &p);
    party_write(&p, "s1.pty");
    size_t m = 0;
    uint8_t *written = load(fx.save, "S1.PTY", &m);
    ASSERT_TRUE(written != NULL);
    EXPECT_EQ(N(PARTY_SIZE), N(m));
    EXPECT_TRUE(m == PARTY_SIZE && same("party_write", written, file, PARTY_SIZE));
    host_free(written);
    static PARTY back;
    party_read(&back, "s1.pty");
    EXPECT_TRUE(party_is(&back, file, "round trip"));
    int before = entries(fx.save) + entries(fx.current);
    party_write(&p, "toolongname1.pty");
    EXPECT_EQ(before, entries(fx.save) + entries(fx.current));
    xfree(file);
    CASE_END();
}

// ------------------------------------------------------------------------------------- monsters

static CHARACTER *monster_prefilled(void)
{
    static CHARACTER ch;
    world_character_read(fill5a, &ch);
    return &ch;
}

static bool monster_is(const CHARACTER *ch, const uint8_t *want, const char *what)
{
    uint8_t got[CHARACTER_SIZE];
    world_character_write(ch, got);
    return same(what, got, want, CHARACTER_SIZE);
}

// MON-1: index -1, 0, N-2 read records 0, 1, N-1; N-1 is past the end, keep(0); a partial keep.
UTEST(records, MON_1_monster_read)
{
    CASE_BEGIN("MON_1");
    size_t n = 0;
    uint8_t *file = records_make(CHARACTER_SIZE, 5, 0, 0, &n);
    ASSERT_TRUE(put_art("MONSTERS.CHR", file, n));
    const int16_t index[3] = {-1, 0, 3};
    const size_t rec[3] = {0, 1, 4};
    for (int k = 0; k < 3; k++) {
        CHARACTER *ch = monster_prefilled();
        monster_read(index[k], ch);
        EXPECT_TRUE(monster_is(ch, file + rec[k] * CHARACTER_SIZE, "monster_read"));
    }
    CHARACTER *ch = monster_prefilled();
    monster_read(4, ch);
    EXPECT_TRUE(monster_is(ch, fill5a, "past the end"));
    xfree(file);
    file = records_make(CHARACTER_SIZE, 5, 300, 0, &n);
    ASSERT_TRUE(put_art("MONSTERS.CHR", file, n));
    ch = monster_prefilled();
    monster_read(4, ch);
    uint8_t want[CHARACTER_SIZE];
    memcpy(want, fill5a, CHARACTER_SIZE);
    overlay(want, CHARACTER_SIZE, file, n, 5 * CHARACTER_SIZE);
    EXPECT_FALSE(same("partial differs", want, fill5a, 300));
    EXPECT_TRUE(monster_is(ch, want, "partial"));
    xfree(file);
    CASE_END();
}

// MON-2: the 16-bit offset: index 124 reads record 125 at 65,500; 125 the 524 bytes at 488.
UTEST(records, MON_2_16_bit_offset)
{
    CASE_BEGIN("MON_2");
    size_t n = 0;
    uint8_t *file = records_make(CHARACTER_SIZE, 127, 0, 0, &n);
    ASSERT_TRUE(put_art("MONSTERS.CHR", file, n));
    CHARACTER *ch = monster_prefilled();
    monster_read(124, ch);
    EXPECT_TRUE(monster_is(ch, file + 65500, "index 124"));
    ch = monster_prefilled();
    monster_read(125, ch);
    EXPECT_TRUE(monster_is(ch, file + 488, "index 125"));
    xfree(file);
    CASE_END();
}

// ---------------------------------------------------------------------------- the officers' items

static ITEM pim_items[16];

static void pim_prefill(void)
{
    for (int i = 0; i < 16; i++) {
        world_item_read(fill5a, &pim_items[i]);
    }
}

static bool pim_is(const uint8_t *want, const char *what)
{
    static uint8_t got[PIM_BLOCK];
    for (int i = 0; i < 16; i++) {
        world_item_write(&pim_items[i], got + i * ITEM_SIZE);
    }
    return same(what, got, want, PIM_BLOCK);
}

// PIM-1: blocks 0 and 9 (items[15] checked); block 10 keep(0); 9.5 blocks, index 9 keep(1,088).
UTEST(records, PIM_1_crew_items_read)
{
    CASE_BEGIN("PIM_1");
    size_t n = 0;
    uint8_t *file = records_make(PIM_BLOCK, 10, 0, 0, &n);
    ASSERT_TRUE(put(fx.current, "DEFAULT.PIM", file, n));
    const int16_t index[2] = {0, 9};
    for (int k = 0; k < 2; k++) {
        pim_prefill();
        crew_items_read(pim_items, index[k]);
        EXPECT_TRUE(pim_is(file + (size_t)index[k] * PIM_BLOCK, "crew_items_read"));
    }
    uint8_t last[ITEM_SIZE];
    world_item_write(&pim_items[15], last);
    EXPECT_TRUE(same("items[15]", last, file + 9 * PIM_BLOCK + 15 * ITEM_SIZE, ITEM_SIZE));
    static uint8_t want[PIM_BLOCK];
    memset(want, 0x5A, sizeof want);
    pim_prefill();
    crew_items_read(pim_items, 10);
    EXPECT_TRUE(pim_is(want, "past the end"));
    ASSERT_TRUE(put(fx.current, "DEFAULT.PIM", file, 9 * PIM_BLOCK + 1088));
    pim_prefill();
    crew_items_read(pim_items, 9);
    memcpy(want, file + 9 * PIM_BLOCK, 1088);
    EXPECT_TRUE(pim_is(want, "partial"));
    xfree(file);
    CASE_END();
}

// PIM-2: block 3 written through the "r" object; blocks 2 and 4 and the size unchanged.
UTEST(records, PIM_2_crew_items_write)
{
    CASE_BEGIN("PIM_2");
    size_t n = 0;
    uint8_t *file = records_make(PIM_BLOCK, 10, 0, 0, &n);
    ASSERT_TRUE(put(fx.current, "DEFAULT.PIM", file, n));
    size_t m = 0;
    uint8_t *other = records_make(PIM_BLOCK, 1, 0, 50, &m);
    for (int i = 0; i < 16; i++) {
        world_item_read(other + i * ITEM_SIZE, &pim_items[i]);
    }
    crew_items_write(pim_items, 3);
    size_t got_n = 0;
    uint8_t *got = load(fx.current, "DEFAULT.PIM", &got_n);
    ASSERT_TRUE(got != NULL);
    EXPECT_EQ(N(n), N(got_n));
    if (got_n == n) {
        EXPECT_TRUE(same("block 3", got + 3 * PIM_BLOCK, other, PIM_BLOCK));
        EXPECT_TRUE(same("block 2", got + 2 * PIM_BLOCK, file + 2 * PIM_BLOCK, PIM_BLOCK));
        EXPECT_TRUE(same("block 4", got + 4 * PIM_BLOCK, file + 4 * PIM_BLOCK, PIM_BLOCK));
    }
    host_free(got);
    xfree(other);
    xfree(file);
    CASE_END();
}

// ------------------------------------------------------------------------------- .PRT and .ROL

static bool prt_is(const PRT *p, const uint8_t *want, const char *what)
{
    uint8_t got[PRT_SIZE];
    world_prt_write(p, got);
    return same(what, got, want, PRT_SIZE);
}

// PRT-1: 152 and 200 bytes: 0 and the first 152 bytes (AD-9 (e)'s guard, its passing side).
UTEST(records, PRT_1_port_file_load)
{
    CASE_BEGIN("PRT_1");
    size_t n = 0;
    uint8_t *file = records_make(PRT_SIZE, 1, 48, 1, &n);
    ASSERT_TRUE(put_art("PORT10.PRT", file, PRT_SIZE) && put_art("STR1.PRT", file + 1, 200));
    PRT p;
    world_prt_read(fill5a, &p);
    EXPECT_EQ(0, port_file_load(&p, "port10"));
    EXPECT_TRUE(prt_is(&p, file, "port10"));
    world_prt_read(fill5a, &p);
    EXPECT_EQ(0, port_file_load(&p, "str1"));
    EXPECT_TRUE(prt_is(&p, file + 1, "str1"));
    xfree(file);
    CASE_END();
}

// PRT-2: a missing file: 1, dest unchanged.
UTEST(records, PRT_2_missing)
{
    CASE_BEGIN("PRT_2");
    PRT p;
    world_prt_read(fill5a, &p);
    EXPECT_EQ(1, port_file_load(&p, "nosuch"));
    EXPECT_TRUE(prt_is(&p, fill5a, "unchanged"));
    CASE_END();
}

// PRT-3: AD-9 (b): a 12-character name, which overflowed the original's buffer, and a DOS path
// into the save folder.
UTEST(records, PRT_3_names)
{
    CASE_BEGIN("PRT_3");
    PRT p;
    world_prt_read(fill5a, &p);
    EXPECT_EQ(1, port_file_load(&p, "abcdefghijkl"));
    EXPECT_TRUE(prt_is(&p, fill5a, "unchanged"));
    size_t n = 0;
    uint8_t *file = records_make(PRT_SIZE, 1, 0, 9, &n);
    char dir[PATH_LEN];
    join(dir, fx.save, "SAVEPRTS");
    ASSERT_TRUE(host_make_dirs(dir) && put(dir, "MYPORT.PRT", file, n));
    EXPECT_EQ(0, port_file_load(&p, "C:\\SPELLJAM\\SAVEPRTS\\MYPORT"));
    EXPECT_TRUE(prt_is(&p, file, "save folder"));
    xfree(file);
    CASE_END();
}

static bool rol_is(const ROL *r, const uint8_t *want, const char *what)
{
    uint8_t got[ROL_SIZE];
    world_rol_write(r, got);
    return same(what, got, want, ROL_SIZE);
}

// ROL-1: 42 bytes: 0 and the record; 20 bytes: keep(20); the writer's bytes and 0.
UTEST(records, ROL_1_rol)
{
    CASE_BEGIN("ROL_1");
    size_t n = 0;
    uint8_t *file = records_make(ROL_SIZE, 1, 0, 4, &n);
    ASSERT_TRUE(put(fx.current, "PORT10.ROL", file, n));
    ROL r;
    world_rol_read(fill5a, &r);
    EXPECT_EQ(0, rol_file_read(&r, "port10.rol"));
    EXPECT_TRUE(rol_is(&r, file, "record"));
    ASSERT_TRUE(put(fx.current, "PORT20.ROL", file, 20));
    world_rol_read(fill5a, &r);
    EXPECT_EQ(0, rol_file_read(&r, "port20.rol"));
    uint8_t want[ROL_SIZE];
    memcpy(want, fill5a, ROL_SIZE);
    memcpy(want, file, 20);
    EXPECT_TRUE(rol_is(&r, want, "keep(20)"));
    world_rol_read(file, &r);
    EXPECT_EQ(0, rol_file_write(&r, "port30.rol"));
    size_t m = 0;
    uint8_t *got = load(fx.current, "PORT30.ROL", &m);
    ASSERT_TRUE(got != NULL);
    EXPECT_TRUE(m == ROL_SIZE && same("rol_file_write", got, file, ROL_SIZE));
    host_free(got);
    xfree(file);
    CASE_END();
}

// ---------------------------------------------------------------------------------- the traces

#ifdef SJPORT_TRACE

// Whether functions.tsv has name's row of run 0 with calls calls.
static bool trace_row(const char *text, const char *name, int calls)
{
    char row[96];
    snprintf(row, sizeof row, "0\tSJ\t%s\t%d\t", name, calls);
    const char *at = strstr(text, row);
    bool ok = at != NULL && (at == text || at[-1] == '\n');
    if (!ok) {
        fprintf(stderr, "functions.tsv lacks %s with %d calls\n", name, calls);
    }
    return ok;
}

// TRC-1: one call of each of the 20 functions (ship_load with weapons, so its callees count
// twice and item_read four times, three of them for ship 1's slots); shared_reset and
// shared_records_reset have no row.
UTEST(records_trace, TRC_1_functions)
{
    CASE_BEGIN("TRC_1");
    ASSERT_TRUE(host_init(true));
    LoadFiles lf;
    ASSERT_TRUE(load_files(&lf, 0, 127, true));
    size_t n1 = 0;
    uint8_t *t1 = rum_file(1, &n1);
    size_t n = 0;
    uint8_t *db = records_make(CHARACTER_SIZE, 3, 0, 0, &n);
    ASSERT_TRUE(put_art("TEXT1.RUM", t1, n1) && put_art("TEXT2.RUM", t1, n1) &&
                put_art("CARGO.CRG", db, n) && put_art("MONSTERS.CHR", db, n) &&
                put_art("PORT10.PRT", db, PRT_SIZE));
    ASSERT_TRUE(put(fx.current, "DEFAULT.PIM", db, n) && put(fx.current, "PORT10.ROL", db, 42));
    char dir[PATH_LEN];
    join(dir, fx.root, "trace");
    ASSERT_TRUE(host_make_dirs(dir));
    shared_reset();
    trace_enable(dir);
    trace_begin_run("SJ");
    char buf[257];
    rumor_read(1, 0, buf);
    save_buffer_push();
    save_buffer_pop();
    CARGO c = cargo_synth(1);
    cargo_read(0, &c);
    cargo_file_append(&c, "a.crg");
    int16_t count = 0;
    (void)cargo_file_load("a.crg", &count);
    cargo_file_save(&c, "b.crg", 1);
    ship_offsets_load(0);
    ship_yoffsets_load(0);
    SHIP s = ship_prefilled();
    ship_read(0, &s);
    ITEM it = item_prefilled();
    item_read(0, &it);
    ITEM weapons[10];
    uint8_t pre[10][ITEM_SIZE];
    weapons_prefill(weapons, pre);
    ship_load(&s, weapons, 1);
    static PARTY p;
    party_read(&p, "default.pty");
    party_write(&p, "default.pty");
    monster_read(0, monster_prefilled());
    pim_prefill();
    crew_items_read(pim_items, 0);
    crew_items_write(pim_items, 0);
    PRT prt;
    (void)port_file_load(&prt, "port10");
    ROL rol;
    (void)rol_file_read(&rol, "port10.rol");
    (void)rol_file_write(&rol, "port10.rol");
    shared_reset();
    ASSERT_TRUE(trace_finish());
    size_t size = 0;
    char path[PATH_LEN];
    join(path, dir, "functions.tsv");
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const once[] = {
        "rumor_read",        "save_buffer_push", "save_buffer_pop", "cargo_read",
        "cargo_file_append", "cargo_file_load",  "cargo_file_save", "ship_load",
        "party_read",        "party_write",      "monster_read",    "crew_items_read",
        "crew_items_write",  "port_file_load",   "rol_file_read",   "rol_file_write"};
    for (size_t i = 0; i < COUNT(once); i++) {
        EXPECT_TRUE(trace_row(text, once[i], 1));
    }
    EXPECT_TRUE(trace_row(text, "ship_read", 2));
    EXPECT_TRUE(trace_row(text, "ship_offsets_load", 2));
    EXPECT_TRUE(trace_row(text, "ship_yoffsets_load", 2));
    EXPECT_TRUE(trace_row(text, "item_read", 4));
    EXPECT_TRUE(strstr(text, "\tshared_reset\t") == NULL);
    EXPECT_TRUE(strstr(text, "\tshared_records_reset\t") == NULL);
    host_free(text);
    xfree(t1);
    xfree(db);
    load_files_free(&lf);
    CASE_END();
}

#endif

// ------------------------------------------------------------------------------ records_dump

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the records_dump cases need the sandbox and "  \
                       "the records' oracle (tools.fmt_records_dump)");                            \
        }                                                                                          \
    } while (0)

// One dump file split into its rows (record, path, value), pointers into its text.
typedef struct DumpRow {
    int record;
    const char *path;
    const char *value;
} DumpRow;

typedef struct DumpRows {
    char *text;
    DumpRow *row;
    int n;
} DumpRows;

// <name>.tsv (or index.tsv) of the dump; false when missing or malformed (a message on stderr).
static bool dump_load(const char *name, DumpRows *out)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", FMT_RECORDS_OUT, name);
    memset(out, 0, sizeof *out);
    size_t size = 0;
    out->text = host_load_file(path, &size);
    if (out->text == NULL) {
        fprintf(stderr, "dump file missing: %s\n", path);
        return false;
    }
    int lines = 0;
    for (size_t i = 0; i < size; i++) {
        lines += out->text[i] == '\n';
    }
    out->row = xmalloc((size_t)(lines + 1) * sizeof *out->row);
    char *p = out->text;
    char *limit = p + size;
    while (p < limit) {
        char *end = memchr(p, '\n', (size_t)(limit - p));
        char *tab1 = end == NULL ? NULL : memchr(p, '\t', (size_t)(end - p));
        char *tab2 = tab1 == NULL ? NULL : memchr(tab1 + 1, '\t', (size_t)(end - tab1 - 1));
        if (tab2 == NULL || out->n == lines) {
            fprintf(stderr, "%s: malformed line %d\n", path, out->n + 1);
            return false;
        }
        *tab1 = *tab2 = *end = '\0';
        DumpRow *r = &out->row[out->n++];
        r->record = atoi(p);
        r->path = tab1 + 1;
        r->value = tab2 + 1;
        p = end + 1;
    }
    return out->n > 0;
}

static void dump_free(DumpRows *d)
{
    host_free(d->text);
    xfree(d->row);
    memset(d, 0, sizeof *d);
}

// The value of (record, path), NULL when the dump has none.
static const char *dump_value(const DumpRows *d, int record, const char *path)
{
    for (int i = 0; i < d->n; i++) {
        if (d->row[i].record == record && strcmp(d->row[i].path, path) == 0) {
            return d->row[i].value;
        }
    }
    return NULL;
}

// index.tsv read as <FILE>\t<records>\t<rows> lines.
typedef struct IndexEntry {
    char name[32];
    int records;
} IndexEntry;

// [DR-1.0.1 #300] The dump's 141 files (C10 adds 40 OML and IPC, CP_300): room for all of them;
// an index past the room fails the load instead of dropping its last files.
enum { INDEX_CAP = 256 };

static int index_load(IndexEntry *out, int cap)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/index.tsv", FMT_RECORDS_OUT);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    if (text == NULL) {
        fprintf(stderr, "index missing: %s\n", path);
        return -1;
    }
    int n = 0;
    const char *p = text;
    while (*p != '\0' && n < cap) {
        int records = 0;
        int rows = 0;
        char name[32];
        if (sscanf(p, "%31[^\t]\t%d\t%d", name, &records, &rows) != 3) {
            break;
        }
        snprintf(out[n].name, sizeof out[n].name, "%s", name);
        out[n].records = records;
        n++;
        const char *nl = strchr(p, '\n');
        if (nl == NULL) {
            break;
        }
        p = nl + 1;
    }
    // [DR-1.0.1 #300] Lines left past the room: the caller would miss files, so fail.
    bool more = n == cap && *p != '\0';
    host_free(text);
    if (more) {
        fprintf(stderr, "index past %d entries: %s\n", cap, path);
        return -1;
    }
    return n;
}

static int index_find(const IndexEntry *e, int n, const char *name)
{
    for (int i = 0; i < n; i++) {
        if (strcmp(e[i].name, name) == 0) {
            return e[i].records;
        }
    }
    return -1;
}

static uint8_t *game_file(const char *rel, size_t *n)
{
    uint8_t *data = load(game_dir(), rel, n);
    if (data == NULL) {
        fprintf(stderr, "game file missing: %s/%s\n", game_dir(), rel);
    }
    return data;
}

// The current-game files the sandbox tier copies (CP_96 D-11).
static const char *const CURRENT_FILES[] = {"DEFAULT.PTY", "DEFAULT.PIM", "PORT10.ROL",
                                            "PORT20.ROL",  "PORT21.ROL",  "PORT30.ROL",
                                            "PORT60.ROL",  "PORT70.ROL",  "DEFAULT.CRG"};

// The sandbox as the installation and a scratch copy of its current game.
static bool dump_setup(const char *name)
{
    if (!setup_with(name, game_dir())) {
        return false;
    }
    for (size_t i = 0; i < COUNT(CURRENT_FILES); i++) {
        size_t n = 0;
        uint8_t *data = game_file(CURRENT_FILES[i], &n);
        bool ok = data != NULL && put(fx.current, CURRENT_FILES[i], data, n);
        host_free(data);
        if (!ok) {
            return false;
        }
    }
    return true;
}

#define DUMP_BEGIN(name)                                                                           \
    do {                                                                                           \
        DUMP_NEEDED();                                                                             \
        ASSERT_TRUE(dump_setup(name));                                                             \
        ASSERT_TRUE(handoff_empty());                                                              \
    } while (0)

// DMP-0: the index holds T-1.3's three files (the skip side: V3's run without the variable).
UTEST(records_dump, DMP_0_index)
{
    DUMP_BEGIN("DMP_0");
    IndexEntry e[INDEX_CAP]; // [DR-1.0.1 #300]
    int n = index_load(e, INDEX_CAP);
    ASSERT_TRUE(n > 0);
    EXPECT_TRUE(index_find(e, n, "YOFFSET.DAT") > 0);
    EXPECT_EQ(80, index_find(e, n, "TEXT1.RUM"));
    EXPECT_EQ(80, index_find(e, n, "TEXT2.RUM"));
    CASE_END();
}

// DMP-1: #94 R-3: g_ship_yoffsets and g_ship_offsets for t = -1, 0 ... 12 against the dump; the
// records past it zero, as the file's own padding.
UTEST(records_dump, DMP_1_offsets)
{
    DUMP_BEGIN("DMP_1");
    IndexEntry e[INDEX_CAP]; // [DR-1.0.1 #300]
    int ne = index_load(e, INDEX_CAP);
    int ny = index_find(e, ne, "YOFFSET.DAT");
    int no = index_find(e, ne, "OFFSET.DAT");
    ASSERT_TRUE(ny > 0 && ny <= 12);
    ASSERT_TRUE(no > 0 && no <= 12);
    DumpRows dy;
    DumpRows dofs;
    ASSERT_TRUE(dump_load("YOFFSET.DAT.tsv", &dy));
    ASSERT_TRUE(dump_load("OFFSET.DAT.tsv", &dofs));
    size_t fy = 0;
    size_t fo = 0;
    uint8_t *yfile = game_file("ART/YOFFSET.DAT", &fy);
    uint8_t *ofile = game_file("ART/OFFSET.DAT", &fo);
    ASSERT_TRUE(yfile != NULL && ofile != NULL);
    int compared = 0;
    int past = 0;
    for (int t = -1; t <= 12; t++) {
        int r = t == -1 ? 1 : t;
        ship_yoffsets_load((int16_t)t);
        ship_offsets_load((int16_t)t);
        ASSERT_TRUE((size_t)(r + 1) * 32 <= fo && (size_t)(r + 1) * 16 <= fy);
        if (r < ny) {
            for (int b = 0; b < 16; b++) {
                char path[16];
                snprintf(path, sizeof path, "[%d]", b);
                const char *v = dump_value(&dy, r, path);
                ASSERT_TRUE(v != NULL);
                EXPECT_EQ(atoi(v), (int)g_ship_yoffsets[b]);
            }
            // Each dumped record once: t = -1 repeats record 1.
            compared += t >= 0;
        } else {
            uint8_t zero[16];
            memset(zero, 0, sizeof zero);
            EXPECT_TRUE(yoffsets_are(zero));
            EXPECT_TRUE(yoffsets_are(yfile + (size_t)r * 16));
            past++;
        }
        if (r < no) {
            for (int b = 0; b < 16; b++) {
                char path[16];
                snprintf(path, sizeof path, "[%d][0]", b);
                const char *dx = dump_value(&dofs, r, path);
                snprintf(path, sizeof path, "[%d][1]", b);
                const char *dyv = dump_value(&dofs, r, path);
                ASSERT_TRUE(dx != NULL && dyv != NULL);
                EXPECT_EQ(atoi(dx), (int)g_ship_offsets[b].dx);
                EXPECT_EQ(atoi(dyv), (int)g_ship_offsets[b].dy);
            }
        } else {
            uint8_t zero[32];
            memset(zero, 0, sizeof zero);
            EXPECT_TRUE(offsets_are(zero));
            EXPECT_TRUE(offsets_are(ofile + (size_t)r * 32));
        }
    }
    EXPECT_EQ(ny, compared);
    EXPECT_TRUE(past > 0);
    host_free(yfile);
    host_free(ofile);
    dump_free(&dy);
    dump_free(&dofs);
    CASE_END();
}

// A hex text's bytes; false when it is not 2 * n hex digits.
static bool hex_bytes(const char *hex, uint8_t *out, size_t n)
{
    if (strlen(hex) != 2 * n) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        unsigned v = 0;
        if (sscanf(hex + 2 * i, "%2x", &v) != 1) {
            return false;
        }
        out[i] = (uint8_t)v;
    }
    return true;
}

// DMP-2: every rumour of both files against the dump's decoded text.
UTEST(records_dump, DMP_2_rumours)
{
    DUMP_BEGIN("DMP_2");
    IndexEntry e[INDEX_CAP]; // [DR-1.0.1 #300]
    int ne = index_load(e, INDEX_CAP);
    const char *const files[2] = {"TEXT1.RUM", "TEXT2.RUM"};
    for (int k = 0; k < 2; k++) {
        int records = index_find(e, ne, files[k]);
        ASSERT_EQ(80, records);
        char tsv[32];
        snprintf(tsv, sizeof tsv, "%s.tsv", files[k]);
        DumpRows d;
        ASSERT_TRUE(dump_load(tsv, &d));
        int compared = 0;
        int last = -1;
        for (int r = 0; r < records; r++) {
            const char *hex = dump_value(&d, r, "text");
            ASSERT_TRUE(hex != NULL);
            uint8_t plain[256];
            ASSERT_TRUE(hex_bytes(hex, plain, 256));
            char want[257];
            rum_expect(plain, want);
            char buf[257];
            rumor_read(k == 0 ? 1 : 0, (int16_t)r, buf);
            EXPECT_EQ(0, memcmp(buf, want, 257));
            compared++;
            last = r;
        }
        EXPECT_EQ(records, compared);
        EXPECT_EQ(79, last);
        dump_free(&d);
    }
    CASE_END();
}

// The hex of a record field's codec bytes against its dump row.
static bool anchor(const DumpRows *d, int record, const char *path, const void *field, size_t n)
{
    const char *v = dump_value(d, record, path);
    char hex[128];
    hex_of(field, n, hex, sizeof hex);
    bool ok = v != NULL && strcmp(v, hex) == 0;
    if (!ok) {
        fprintf(stderr, "%d %s: %s, dump %s\n", record, path, hex, v != NULL ? v : "(none)");
    }
    return ok;
}

// DMP-3: the database readers over their whole files: codec bytes the file's at the original's
// offsets (items with fired -10), and the dump's anchors.
UTEST(records_dump, DMP_3_databases)
{
    DUMP_BEGIN("DMP_3");
    IndexEntry e[INDEX_CAP]; // [DR-1.0.1 #300]
    int ne = index_load(e, INDEX_CAP);
    size_t n = 0;
    // ITEMS.ITM 0 ... 211.
    int items = index_find(e, ne, "ITEMS.ITM");
    uint8_t *file = game_file("ART/ITEMS.ITM", &n);
    ASSERT_TRUE(file != NULL && items > 0 && (size_t)items * ITEM_SIZE == n);
    int compared = 0;
    for (int id = 0; id < items; id++) {
        ITEM it = item_prefilled();
        item_read((int16_t)id, &it);
        uint8_t want[ITEM_SIZE];
        item_expect(want, fill5a, file, n, (size_t)id * ITEM_SIZE);
        EXPECT_TRUE(item_is(&it, want, "ITEMS.ITM"));
        compared += id == items - 1;
    }
    EXPECT_EQ(1, compared);
    DumpRows d;
    ASSERT_TRUE(dump_load("ITEMS.ITM.tsv", &d));
    ITEM it = item_prefilled();
    item_read(1, &it);
    EXPECT_TRUE(anchor(&d, 1, "name", it.name, sizeof it.name));
    dump_free(&d);
    host_free(file);
    // CARGO.CRG 0 ... 212.
    int cargos = index_find(e, ne, "CARGO.CRG");
    file = game_file("ART/CARGO.CRG", &n);
    ASSERT_TRUE(file != NULL && cargos > 138 && (size_t)cargos * CARGO_SIZE == n);
    for (int i = 0; i < cargos; i++) {
        CARGO c = cargo_prefilled();
        cargo_read((int16_t)i, &c);
        EXPECT_TRUE(cargo_is(&c, file + (size_t)i * CARGO_SIZE, "CARGO.CRG"));
    }
    ASSERT_TRUE(dump_load("CARGO.CRG.tsv", &d));
    CARGO c = cargo_prefilled();
    cargo_read(0x8A, &c);
    EXPECT_TRUE(anchor(&d, 0x8A, "name", c.name, sizeof c.name));
    EXPECT_EQ(0, memcmp(c.name, "ELM", 4));
    dump_free(&d);
    host_free(file);
    // MONSTERS.CHR -1 ... 29: records 0 ... 30.
    int monsters = index_find(e, ne, "MONSTERS.CHR");
    file = game_file("ART/MONSTERS.CHR", &n);
    ASSERT_TRUE(file != NULL && monsters > 1 && (size_t)monsters * CHARACTER_SIZE == n);
    ASSERT_TRUE(dump_load("MONSTERS.CHR.tsv", &d));
    for (int i = -1; i <= monsters - 2; i++) {
        CHARACTER *ch = monster_prefilled();
        monster_read((int16_t)i, ch);
        EXPECT_TRUE(monster_is(ch, file + (size_t)(i + 1) * CHARACTER_SIZE, "MONSTERS.CHR"));
        if (i >= 0) {
            EXPECT_EQ(i + 1, (int)ch->id);
            const char *v = dump_value(&d, i + 1, "id");
            ASSERT_TRUE(v != NULL);
            EXPECT_EQ(atoi(v), (int)ch->id);
        }
    }
    dump_free(&d);
    host_free(file);
    // SHIPS.SHI -1 ... 12.
    int ships = index_find(e, ne, "SHIPS.SHI");
    file = game_file("ART/SHIPS.SHI", &n);
    ASSERT_TRUE(file != NULL && ships > 2 && (size_t)ships * SHIP_SIZE == n);
    for (int t = -1; t < ships; t++) {
        SHIP s = ship_prefilled();
        ship_read((int16_t)t, &s);
        EXPECT_TRUE(ship_is(&s, file + (size_t)(t == -1 ? 1 : t) * SHIP_SIZE, "SHIPS.SHI"));
    }
    ASSERT_TRUE(dump_load("SHIPS.SHI.tsv", &d));
    SHIP s = ship_prefilled();
    ship_read(2, &s);
    EXPECT_TRUE(anchor(&d, 2, "name", s.name, sizeof s.name));
    dump_free(&d);
    host_free(file);
    CASE_END();
}

// DMP-4: the ends of the sandbox's files.
UTEST(records_dump, DMP_4_ends)
{
    DUMP_BEGIN("DMP_4");
    size_t n = 0;
    uint8_t *file = game_file("ART/ITEMS.ITM", &n);
    ASSERT_TRUE(file != NULL && n == 212u * ITEM_SIZE);
    const int16_t ids[3] = {212, 540, 580};
    for (int k = 0; k < 3; k++) {
        ITEM it = item_prefilled();
        item_read(ids[k], &it);
        uint8_t want[ITEM_SIZE];
        item_expect(want, fill5a, file, n, (size_t)ids[k] * ITEM_SIZE);
        EXPECT_TRUE(item_is(&it, want, "item past the end"));
    }
    host_free(file);
    CARGO c = cargo_prefilled();
    cargo_read(213, &c);
    EXPECT_TRUE(cargo_is(&c, fill5a, "cargo 213"));
    file = game_file("ART/MONSTERS.CHR", &n);
    ASSERT_TRUE(file != NULL && n == 31u * CHARACTER_SIZE);
    CHARACTER *ch = monster_prefilled();
    monster_read(30, ch);
    EXPECT_TRUE(monster_is(ch, fill5a, "monster 30"));
    ch = monster_prefilled();
    monster_read(125, ch);
    EXPECT_TRUE(monster_is(ch, file + 488, "monster 125"));
    host_free(file);
    uint8_t zero[SHIP_SIZE];
    memset(zero, 0, sizeof zero);
    SHIP s = ship_prefilled();
    ship_read(13, &s);
    EXPECT_TRUE(ship_is(&s, zero, "ship 13"));
    CASE_END();
}

// DMP-5: GD-1.0.1 RL-5: STAR OF GLYTH's weapons 540 and 580 past ITEMS.ITM's end keep the item
// buffer's previous contents but for bit 6, ac_magic and fired -10.
UTEST(records_dump, DMP_5_star_of_glyth)
{
    DUMP_BEGIN("DMP_5");
    size_t n = 0;
    uint8_t *items = game_file("ART/ITEMS.ITM", &n);
    size_t ns = 0;
    uint8_t *ships = game_file("ART/SHIPS.SHI", &ns);
    ASSERT_TRUE(items != NULL && ships != NULL && ns >= 3u * SHIP_SIZE);
    ITEM weapons[10];
    uint8_t pre[10][ITEM_SIZE];
    weapons_prefill(weapons, pre);
    SHIP s = ship_prefilled();
    ship_load(&s, weapons, 2);
    ASSERT_EQ(N(540), N(s.slots[3].item));
    ASSERT_EQ(N(580), N(s.slots[4].item));
    EXPECT_EQ(0, memcmp(s.name, "STAR OF GLYTH", 14));
    for (int i = 0; i < 10; i++) {
        uint8_t want[ITEM_SIZE];
        weapon_expect(want, pre[i], s.slots[i].item, items, n);
        EXPECT_TRUE(item_is(&weapons[i], want, "weapon"));
    }
    uint8_t want[ITEM_SIZE];
    memcpy(want, pre[3], ITEM_SIZE);
    want[0x26] = (uint8_t)(want[0x26] | 0x40);
    want[0x46] = want[0x47];
    want[0x3B] = 0xF6;
    want[0x3C] = 0xF6;
    EXPECT_TRUE(item_is(&weapons[3], want, "weapon 3 keeps the prefill"));
    EXPECT_TRUE(s.weapons_items == weapons);
    size_t no = 0;
    size_t ny = 0;
    uint8_t *ofile = game_file("ART/OFFSET.DAT", &no);
    uint8_t *yfile = game_file("ART/YOFFSET.DAT", &ny);
    ASSERT_TRUE(ofile != NULL && yfile != NULL && no >= 96 && ny >= 48);
    EXPECT_TRUE(offsets_are(ofile + 2 * 32));
    EXPECT_TRUE(yoffsets_are(yfile + 2 * 16));
    host_free(ofile);
    host_free(yfile);
    host_free(items);
    host_free(ships);
    CASE_END();
}

// Whether the scratch current game's file equals the sandbox's.
static bool current_is_sandbox(const char *rel)
{
    size_t n = 0;
    size_t m = 0;
    uint8_t *a = load(fx.current, rel, &n);
    uint8_t *b = game_file(rel, &m);
    bool ok = a != NULL && b != NULL && n == m && n > 0 && memcmp(a, b, n) == 0;
    if (!ok) {
        fprintf(stderr, "%s differs from the sandbox's (%zu, %zu bytes)\n", rel, n, m);
    }
    host_free(a);
    host_free(b);
    return ok;
}

// DMP-6: the current game's readers, then each writer into the scratch copy: the sandbox's bytes.
UTEST(records_dump, DMP_6_current_game)
{
    DUMP_BEGIN("DMP_6");
    IndexEntry e[INDEX_CAP]; // [DR-1.0.1 #300]
    int ne = index_load(e, INDEX_CAP);
    size_t n = 0;
    uint8_t *file = game_file("DEFAULT.PTY", &n);
    ASSERT_TRUE(file != NULL && n == PARTY_SIZE);
    static PARTY p;
    world_party_read(fill5a, &p);
    party_read(&p, "default.pty");
    EXPECT_TRUE(party_is(&p, file, "DEFAULT.PTY"));
    DumpRows d;
    ASSERT_TRUE(dump_load("DEFAULT.PTY.tsv", &d));
    const char *v = dump_value(&d, 0, "header.sailor_count");
    ASSERT_TRUE(v != NULL);
    EXPECT_EQ(atoi(v), (int)p.sailor_count);
    EXPECT_TRUE(anchor(&d, 0, "records[0].name", p.crew[0].name, sizeof p.crew[0].name));
    dump_free(&d);
    host_free(file);
    file = game_file("DEFAULT.PIM", &n);
    ASSERT_TRUE(file != NULL && n == 10u * PIM_BLOCK);
    static ITEM blocks[10][16];
    for (int i = 0; i < 10; i++) {
        pim_prefill();
        crew_items_read(pim_items, (int16_t)i);
        EXPECT_TRUE(pim_is(file + (size_t)i * PIM_BLOCK, "DEFAULT.PIM"));
        memcpy(blocks[i], pim_items, sizeof pim_items);
    }
    host_free(file);
    static const char *const rols[6] = {"PORT10.ROL", "PORT20.ROL", "PORT21.ROL",
                                        "PORT30.ROL", "PORT60.ROL", "PORT70.ROL"};
    ROL rol[6];
    for (int i = 0; i < 6; i++) {
        file = game_file(rols[i], &n);
        ASSERT_TRUE(file != NULL && n == ROL_SIZE);
        world_rol_read(fill5a, &rol[i]);
        EXPECT_EQ(0, rol_file_read(&rol[i], rols[i]));
        EXPECT_TRUE(rol_is(&rol[i], file, rols[i]));
        host_free(file);
    }
    int16_t count = 0;
    CARGO *cargo = cargo_file_load("default.crg", &count);
    ASSERT_TRUE(cargo != NULL);
    EXPECT_EQ(index_find(e, ne, "DEFAULT.CRG"), (int)count);
    ASSERT_TRUE(count > 0);
    file = game_file("DEFAULT.CRG", &n);
    ASSERT_TRUE(file != NULL && n == 2 + (size_t)count * CARGO_SIZE);
    for (int i = 0; i < count; i++) {
        EXPECT_TRUE(cargo_is(&cargo[i], file + 2 + (size_t)i * CARGO_SIZE, "DEFAULT.CRG"));
    }
    host_free(file);
    // The writers into the scratch copy, each file emptied first; DEFAULT.PIM's blocks from the
    // last, whose write leaves a gap of zeros the others fill.
    for (size_t i = 0; i < COUNT(CURRENT_FILES); i++) {
        ASSERT_TRUE(put(fx.current, CURRENT_FILES[i], "", 0));
    }
    party_write(&p, "default.pty");
    EXPECT_TRUE(current_is_sandbox("DEFAULT.PTY"));
    for (int i = 9; i >= 0; i--) {
        crew_items_write(blocks[i], (int16_t)i);
    }
    EXPECT_TRUE(current_is_sandbox("DEFAULT.PIM"));
    for (int i = 0; i < 6; i++) {
        EXPECT_EQ(0, rol_file_write(&rol[i], rols[i]));
        EXPECT_TRUE(current_is_sandbox(rols[i]));
    }
    cargo_file_save(cargo, "default.crg", count);
    EXPECT_TRUE(current_is_sandbox("DEFAULT.CRG"));
    CASE_END();
}

// DMP-7: every .PRT of the index (46): the manifest's 45 give 0, the file's 152 bytes and record
// 0's name as dumped; the stray POERT20.PRT is not found.
UTEST(records_dump, DMP_7_prt)
{
    DUMP_BEGIN("DMP_7");
    IndexEntry e[INDEX_CAP]; // [DR-1.0.1 #300]
    int ne = index_load(e, INDEX_CAP);
    int prts = 0;
    int unlisted = 0;
    for (int i = 0; i < ne; i++) {
        size_t len = strlen(e[i].name);
        if (len < 5 || strcmp(e[i].name + len - 4, ".PRT") != 0) {
            continue;
        }
        char base[32];
        snprintf(base, sizeof base, "%.*s", (int)(len - 4), e[i].name);
        char rel[48];
        snprintf(rel, sizeof rel, "ART/%s", e[i].name);
        size_t n = 0;
        uint8_t *file = game_file(rel, &n);
        ASSERT_TRUE(file != NULL && n >= PRT_SIZE);
        PRT p;
        world_prt_read(fill5a, &p);
        if (content_manifest_find(e[i].name) == NULL) {
            // POERT20.PRT: no name builds it and the manifest leaves it out (TA-1.0.1.2 AD-6;
            // SJ:formats/LOCATIONS.md "Never opened"), so it resolves to the save folder, where
            // it is missing (CP_96 deviation 1).
            EXPECT_STREQ("POERT20.PRT", e[i].name);
            EXPECT_EQ(1, port_file_load(&p, base));
            EXPECT_TRUE(prt_is(&p, fill5a, "unchanged"));
            host_free(file);
            unlisted++;
            continue;
        }
        EXPECT_EQ(0, port_file_load(&p, base));
        EXPECT_TRUE(prt_is(&p, file, e[i].name));
        char tsv[48];
        snprintf(tsv, sizeof tsv, "%s.tsv", e[i].name);
        DumpRows d;
        ASSERT_TRUE(dump_load(tsv, &d));
        EXPECT_TRUE(anchor(&d, 0, "name", p.name, sizeof p.name));
        dump_free(&d);
        host_free(file);
        prts++;
    }
    EXPECT_EQ(45, prts);
    EXPECT_EQ(1, unlisted);
    CASE_END();
}

// ------------------------------------------------------------------------ exit paths (CTest)

#ifdef SHARED_RECORDS_EXITS

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the fatal call returned; 98 a broken fixture.
#define EXIT_CASE_BEGIN(name)                                                                      \
    do {                                                                                           \
        (void)utest_result;                                                                        \
        if (!setup(name)) {                                                                        \
            exit(98);                                                                              \
        }                                                                                          \
    } while (0)

// cargo_file_load of a save-folder cargo file with count and nrec records.
static void exit_cargo_load(uint16_t count, size_t nrec)
{
    size_t n = 0;
    uint8_t *file = cargo_file_make(count, nrec, 0, 0, &n);
    if (!put(fx.save, "X.CRG", file, n)) {
        exit(98);
    }
    xfree(file);
    int16_t c = 0;
    cargo_file_load("x.crg", &c);
}

UTEST(records_exit, X_1_pop_without_push)
{
    EXIT_CASE_BEGIN("X_1");
    save_buffer_pop();
    exit(99);
}

UTEST(records_exit, X_2_push_no_memory)
{
    EXIT_CASE_BEGIN("X_2");
    mem_test_fail_alloc(1);
    save_buffer_push();
    exit(99);
}

// [DR-1.0.1 #215] X_3, X_4 and X_6 (353, 704 and -1 records) load now (TA-1.0.1.4 AD-9 (c)):
// records.LOAD_6-LOAD_8.

// [DR-1.0.1 #248] X_5 (705 records) loads now (TA-1.0.1.4 AD-9 (c) as amended, GD:PD-76):
// records.LOAD_9.

UTEST(records_exit, X_7_load_no_memory)
{
    EXIT_CASE_BEGIN("X_7");
    mem_test_fail_alloc(1);
    exit_cargo_load(1, 1);
    exit(99);
}

UTEST(records_exit, X_8_crew_items_read_missing)
{
    EXIT_CASE_BEGIN("X_8");
    crew_items_read(pim_items, 0);
    exit(99);
}

UTEST(records_exit, X_9_crew_items_write_missing)
{
    EXIT_CASE_BEGIN("X_9");
    crew_items_write(pim_items, 0);
    exit(99);
}

UTEST(records_exit, X_10_rol_read_missing)
{
    EXIT_CASE_BEGIN("X_10");
    ROL r;
    rol_file_read(&r, "port10.rol");
    exit(99);
}

UTEST(records_exit, X_11_rol_write_unresolved)
{
    EXIT_CASE_BEGIN("X_11");
    ROL r;
    memset(&r, 0, sizeof r);
    rol_file_write(&r, "toolongname1.rol");
    exit(99);
}

UTEST(records_exit, X_12_prt_151_bytes)
{
    EXIT_CASE_BEGIN("X_12");
    size_t n = 0;
    uint8_t *file = records_make(PRT_SIZE, 1, 0, 0, &n);
    if (!put_art("HAL1.PRT", file, PRT_SIZE - 1)) {
        exit(98);
    }
    xfree(file);
    PRT p;
    port_file_load(&p, "hal1");
    exit(99);
}

UTEST(records_exit, X_13_offsets_missing)
{
    EXIT_CASE_BEGIN("X_13");
    ship_offsets_load(1);
    exit(99);
}

UTEST(records_exit, X_14_yoffsets_missing)
{
    EXIT_CASE_BEGIN("X_14");
    ship_yoffsets_load(1);
    exit(99);
}

UTEST(records_exit, X_15_items_missing)
{
    EXIT_CASE_BEGIN("X_15");
    ITEM it;
    memset(&it, 0, sizeof it);
    item_read(1, &it);
    exit(99);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_shared_records: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
