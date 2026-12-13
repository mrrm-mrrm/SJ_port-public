// [DR-1.0.1 #370] audio.gtl (TA-1.0.1.12 §4.4, §8; coding plan CP_370 §4 G rows, D-8, D-10, D-11):
// the timbre library's reader gtl_parse and gtl_find. Suite gtl runs on built libraries, each in a
// malloc'ed block of exactly its size (an overread is an ASan report); suite gtl_dump compares the
// library of the sound files' oracle (tools.fmt_sound_dump, fixture fmt_sound under FMT_SOUND_OUT)
// with the reader's result on STDPATCH.AD read whole from SJPORT_GAME_DIR, and skips without that
// variable. The test reaches audio's private audio_internal.h through its own include directory
// (CP_370 D-4).

// getenv and fopen are the C library's; MSVC's CRT asks for their _s forms, which are not portable
// C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "audio_internal.h"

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

#ifndef FMT_SOUND_OUT
#error "FMT_SOUND_OUT names tools.fmt_sound_dump's folder (tests/CMakeLists.txt)"
#endif

// ----------------------------------------------------------------------------------- the helpers

static void *xmalloc(size_t n)
{
    void *p = malloc(n);
    if (p == NULL && n != 0) {
        fprintf(stderr, "out of memory\n");
        abort();
    }
    return p;
}

// A copy of n bytes in a block of exactly n bytes.
static uint8_t *block_of(const void *bytes, size_t n)
{
    uint8_t *p = xmalloc(n);
    if (n != 0) {
        memcpy(p, bytes, n);
    }
    return p;
}

static bool all_zero(const void *p, size_t n)
{
    const uint8_t *b = p;
    for (size_t i = 0; i < n; i++) {
        if (b[i] != 0) {
            return false;
        }
    }
    return true;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the gtl_dump cases need the sound files' "     \
                       "oracle (tools.fmt_sound_dump)");                                           \
        }                                                                                          \
    } while (0)

// A whole file read with stdio, in a block of exactly its size; NULL when missing or unreadable.
static uint8_t *load_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    uint8_t *data = NULL;
    long n = -1;
    if (fseek(f, 0, SEEK_END) == 0) {
        n = ftell(f);
    }
    if (n > 0 && fseek(f, 0, SEEK_SET) == 0) {
        data = xmalloc((size_t)n);
        if (fread(data, 1, (size_t)n, f) != (size_t)n) {
            free(data);
            data = NULL;
        }
    }
    fclose(f);
    *size = n < 0 ? 0 : (size_t)n;
    return data;
}

// One dump line split on its tabs into NUL-terminated fields (pointers into the loaded text).
enum { DUMP_FIELDS = 16 };
typedef struct DumpLine {
    int n;
    char *f[DUMP_FIELDS];
} DumpLine;

typedef struct Dump {
    uint8_t *text;
    DumpLine *line;
    int n;
} Dump;

static void dump_free(Dump *d);

// <name>.tsv of the dump split into its lines and fields; false when missing or malformed (a line
// without its LF or with more than DUMP_FIELDS fields; a message on stderr), with nothing left
// allocated.
static bool dump_load(const char *name, Dump *out)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.tsv", FMT_SOUND_OUT, name);
    size_t size = 0;
    memset(out, 0, sizeof *out);
    out->text = load_file(path, &size);
    if (out->text == NULL) {
        fprintf(stderr, "dump file missing or empty: %s\n", path);
        return false;
    }
    char *p = (char *)out->text;
    char *limit = p + size;
    int lines = 0;
    for (const char *q = p; (q = memchr(q, '\n', (size_t)(limit - q))) != NULL; q++) {
        lines++;
    }
    out->line = xmalloc((size_t)(lines + 1) * sizeof *out->line);
    while (p < limit) {
        char *end = memchr(p, '\n', (size_t)(limit - p));
        if (end == NULL || out->n == lines) {
            fprintf(stderr, "%s: line %d without its LF\n", path, out->n + 1);
            dump_free(out);
            return false;
        }
        *end = '\0';
        DumpLine *l = &out->line[out->n++];
        l->n = 0;
        for (char *field = p;;) {
            if (l->n == DUMP_FIELDS) {
                fprintf(stderr, "%s: line %d has too many fields\n", path, out->n);
                dump_free(out);
                return false;
            }
            l->f[l->n++] = field;
            char *tab = strchr(field, '\t');
            if (tab == NULL) {
                break;
            }
            *tab = '\0';
            field = tab + 1;
        }
        p = end + 1;
    }
    return true;
}

static void dump_free(Dump *d)
{
    free(d->text);
    free(d->line);
    memset(d, 0, sizeof *d);
}

// True when hex is exactly the n bytes in lower-case hex.
static bool hex_equals(const char *hex, const uint8_t *bytes, size_t n)
{
    static const char digits[] = "0123456789abcdef";
    if (strlen(hex) != 2 * n) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if (hex[2 * i] != digits[bytes[i] >> 4] || hex[2 * i + 1] != digits[bytes[i] & 15]) {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------- the built libraries

enum { GTL_FILE_MAX = 256, TIMBRE = 14 };

// The library being built: k 6-byte entries {patch, bank, offset}, FF FF, then the k timbres in
// entry order, each the length word 0Eh and 12 bytes distinct from every other timbre's.
static uint8_t g_file[GTL_FILE_MAX];

static void put32(size_t at, uint32_t v)
{
    for (int i = 0; i < 4; i++) {
        g_file[at + (size_t)i] = (uint8_t)(v >> (8 * i) & 0xFF);
    }
}

// The size of the library of k entries {bank, patch}.
static size_t build(const uint8_t (*entries)[2], int k)
{
    size_t base = 6 * (size_t)k + 2;
    for (int i = 0; i < k; i++) {
        size_t off = base + TIMBRE * (size_t)i;
        g_file[6 * i] = entries[i][1];
        g_file[6 * i + 1] = entries[i][0];
        put32(6 * (size_t)i + 2, (uint32_t)off);
        g_file[off] = 0x0E;
        g_file[off + 1] = 0;
        for (size_t j = 2; j < TIMBRE; j++) {
            g_file[off + j] = (uint8_t)(i * 29 + (int)j * 7 + 3);
        }
    }
    g_file[6 * k] = 0xFF;
    g_file[6 * k + 1] = 0xFF;
    return base + TIMBRE * (size_t)k;
}

// gtl_parse on the first size bytes of g_file, copied into an exact block (*data, freed by the
// caller when accepted, freed here and NULL when refused) and into an out prefilled with 5Ah.
static bool parse(size_t size, GtlLibrary *out, uint8_t **data)
{
    *data = block_of(g_file, size);
    memset(out, 0x5A, sizeof *out);
    bool ok = gtl_parse(*data, size, out);
    if (!ok) {
        free(*data);
        *data = NULL;
    }
    return ok;
}

// gtl_parse on the first size bytes of g_file: the count when accepted, else -1.
static int count_of(size_t size)
{
    GtlLibrary lib;
    uint8_t *data;
    int count = parse(size, &lib, &data) ? lib.count : -1;
    free(data);
    return count;
}

// gtl_parse on the first size bytes of g_file: refused, with out all zero.
static bool refused(size_t size)
{
    GtlLibrary lib;
    uint8_t *data;
    bool ok = parse(size, &lib, &data);
    bool zero = all_zero(&lib, sizeof lib);
    free(data);
    return !ok && zero;
}

static const uint8_t G1_ENTRIES[3][2] = {{0, 5}, {127, 36}, {1, 0}};

// ---------------------------------------------------------------------------------------- gtl

UTEST(gtl, G1_three_entries)
{
    GtlLibrary lib;
    uint8_t *data;
    size_t size = build(G1_ENTRIES, 3);
    ASSERT_EQ(size, (size_t)(20 + 3 * TIMBRE));
    ASSERT_TRUE(parse(size, &lib, &data));
    EXPECT_EQ(lib.count, 3);
    EXPECT_TRUE(lib.data == data);
    EXPECT_EQ(lib.size, size);
    for (int i = 0; i < 3; i++) {
        const uint8_t *t = gtl_find(&lib, G1_ENTRIES[i][0], G1_ENTRIES[i][1]);
        EXPECT_TRUE(t == data + 20 + TIMBRE * i);
        EXPECT_TRUE(t != NULL && memcmp(t, g_file + 20 + TIMBRE * i, TIMBRE) == 0);
    }
    EXPECT_TRUE(gtl_find(&lib, 0, 36) == NULL);
    EXPECT_TRUE(gtl_find(&lib, 127, 5) == NULL);
    EXPECT_TRUE(gtl_find(&lib, 255, 255) == NULL);
    free(data);
}

UTEST(gtl, G2_the_first_of_two_entries)
{
    static const uint8_t entries[3][2] = {{0, 7}, {127, 36}, {0, 7}};
    GtlLibrary lib;
    uint8_t *data;
    size_t size = build(entries, 3);
    ASSERT_NE(memcmp(g_file + 20, g_file + 20 + 2 * TIMBRE, TIMBRE), 0);
    ASSERT_TRUE(parse(size, &lib, &data));
    EXPECT_TRUE(gtl_find(&lib, 0, 7) == data + 20);
    free(data);
}

UTEST(gtl, G3_the_end_entry)
{
    GtlLibrary lib;
    uint8_t *data;
    g_file[0] = 0xFF;
    g_file[1] = 0xFF;
    ASSERT_TRUE(parse(2, &lib, &data));
    EXPECT_EQ(lib.count, 0);
    EXPECT_TRUE(gtl_find(&lib, 0, 0) == NULL);
    EXPECT_TRUE(gtl_find(&lib, 255, 255) == NULL);
    free(data);
    static const uint8_t bank_fe[1][2] = {{0xFE, 3}};
    EXPECT_EQ(count_of(build(bank_fe, 1)), 1);
    static const uint8_t patch_ff[1][2] = {{0, 0xFF}};
    size_t size = build(patch_ff, 1);
    ASSERT_TRUE(parse(size, &lib, &data));
    EXPECT_EQ(lib.count, 1);
    EXPECT_TRUE(gtl_find(&lib, 0, 0xFF) == data + 8);
    free(data);
}

UTEST(gtl, G4_the_end_cut)
{
    g_file[0] = 0xFF;
    EXPECT_TRUE(refused(1));
    static const uint8_t one[1][2] = {{0, 5}};
    build(one, 1);
    EXPECT_TRUE(refused(6));
    EXPECT_TRUE(refused(7));
    EXPECT_TRUE(refused(5));
    EXPECT_EQ(count_of(build(one, 1)), 1);
}

UTEST(gtl, G5_the_offset)
{
    static const uint8_t one[1][2] = {{0, 5}};
    size_t size = build(one, 1);
    ASSERT_EQ(size, (size_t)22);
    put32(2, (uint32_t)size - 13);
    EXPECT_TRUE(refused(size));
    put32(2, (uint32_t)size - 14);
    EXPECT_EQ(count_of(size), 1);
    put32(2, 0xFFFFFFFFu);
    EXPECT_TRUE(refused(size));
}

UTEST(gtl, G6_the_length_word)
{
    static const uint8_t others[] = {0x0D, 0x0F, 0x19};
    size_t size = build(G1_ENTRIES, 3);
    for (size_t i = 0; i < sizeof others; i++) {
        g_file[20] = others[i];
        EXPECT_TRUE(refused(size));
    }
    g_file[20] = 0x0E;
    EXPECT_EQ(count_of(size), 3);
    // The third entry's alone: every entry is checked.
    g_file[20 + 2 * TIMBRE] = 0x0D;
    EXPECT_TRUE(refused(size));
    g_file[20 + 2 * TIMBRE] = 0x0E;
    put32(6 * 2 + 2, (uint32_t)size - 13);
    EXPECT_TRUE(refused(size));
    put32(6 * 2 + 2, 20 + 2 * TIMBRE);
    EXPECT_EQ(count_of(size), 3);
}

UTEST(gtl, G7_a_refusal_clears_out)
{
    size_t size = build(G1_ENTRIES, 3);
    g_file[20] = 0x19;
    GtlLibrary lib;
    uint8_t *data;
    EXPECT_FALSE(parse(size, &lib, &data));
    EXPECT_TRUE(all_zero(&lib, sizeof lib));
    free(data);
    memset(&lib, 0x5A, sizeof lib);
    EXPECT_FALSE(gtl_parse(g_file, 0, &lib));
    EXPECT_TRUE(all_zero(&lib, sizeof lib));
}

// [DR-1.0.1 #381] G8: the offset's third byte (SJ:formats/ADLIB.md#.AD: a u32): one entry {patch 5,
// bank 0} whose timbre lies at 10008h, past 64 KiB, in a block of exactly the library's size, every
// other byte 0.
UTEST(gtl, G8_an_offset_past_64_kib)
{
    enum { AT = 0x10008, SIZE = AT + TIMBRE };
    uint8_t *file = xmalloc(SIZE);
    memset(file, 0, SIZE);
    file[0] = 5;
    file[1] = 0;
    file[2] = 0x08; // 00010008h, low byte first
    file[4] = 0x01;
    file[6] = 0xFF;
    file[7] = 0xFF;
    file[AT] = 0x0E;
    for (size_t j = 2; j < TIMBRE; j++) {
        file[AT + j] = (uint8_t)(j * 7 + 3);
    }
    GtlLibrary lib;
    ASSERT_TRUE(gtl_parse(file, SIZE, &lib));
    EXPECT_EQ(lib.count, 1);
    EXPECT_TRUE(gtl_find(&lib, 0, 5) == file + AT);
    free(file);
}

// ----------------------------------------------------------------------------------- gtl_dump

// The library against its dump lines: every timbre line found by gtl_find at its offset with its
// 14 bytes.
static void check_library(int *utest_result, const Dump *lines, const uint8_t *data, size_t size)
{
    GtlLibrary lib;
    EXPECT_TRUE(gtl_parse(data, size, &lib));
    EXPECT_TRUE(lib.data == data);
    EXPECT_EQ(lib.size, size);
    int timbres = 0;
    for (int i = 0; i < lines->n; i++) {
        const DumpLine *l = &lines->line[i];
        if (strcmp(l->f[0], "timbre") != 0) {
            continue;
        }
        EXPECT_EQ(l->n, 6);
        if (l->n != 6) {
            continue;
        }
        EXPECT_EQ(atoi(l->f[1]), timbres);
        timbres++;
        const uint8_t *t = gtl_find(&lib, (uint8_t)atoi(l->f[2]), (uint8_t)atoi(l->f[3]));
        EXPECT_TRUE(t == data + atoi(l->f[4]));
        EXPECT_TRUE(t != NULL && hex_equals(l->f[5], t, TIMBRE));
    }
    EXPECT_EQ(timbres, 258);
    EXPECT_EQ(lib.count, timbres);
    // SJ:formats/ADLIB.md#What the game uses: bank 0 lacks patch 92, bank 127 key 52.
    EXPECT_TRUE(gtl_find(&lib, 0, 92) == NULL);
    EXPECT_TRUE(gtl_find(&lib, 127, 52) == NULL);
}

UTEST(gtl_dump, GD_1_the_library)
{
    DUMP_NEEDED();
    char path[1024];
    snprintf(path, sizeof path, "%s/STDPATCH.AD", game_dir());
    size_t size = 0;
    uint8_t *data = load_file(path, &size);
    Dump lines;
    bool loaded = dump_load("STDPATCH.AD", &lines);
    EXPECT_TRUE(loaded);
    EXPECT_TRUE(data != NULL);
    if (loaded && data != NULL) {
        check_library(utest_result, &lines, data, size);
    }
    free(data);
    dump_free(&lines);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
