// [DR-1.0.1 #370] audio.voc (TA-1.0.1.12 §4.4, §8; coding plan CP_370 §4 V rows, D-9 to D-11): the
// sample reader voc_parse. Suite voc runs on built samples, each in a malloc'ed block of exactly
// its size (an overread is an ASan report); suite voc_dump compares every sample of the sound
// files' oracle (tools.fmt_sound_dump, fixture fmt_sound under FMT_SOUND_OUT) with the reader's
// result on the file read whole from SJPORT_GAME_DIR, and skips without that variable. The test
// reaches audio's private audio_internal.h through its own include directory (CP_370 D-4).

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
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the voc_dump cases need the sound files' "     \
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

// ------------------------------------------------------------------------------ the built samples

enum {
    VOC_FILE_MAX = 70100,
    AT_HEADER_SIZE = 0x14,
    AT_VERSION = 0x16,
    AT_CHECK = 0x18,
};

// The file being built: signature, header size (1Ah, or more with EEh bytes after 1Ah), 010Ah,
// 1129h, a type-1 block of length n (time constant tc, codec 0, n - 2 distinct samples), the end
// byte 00.
static uint8_t g_file[VOC_FILE_MAX];

static void put16(size_t at, unsigned v)
{
    g_file[at] = (uint8_t)(v & 0xFF);
    g_file[at + 1] = (uint8_t)(v >> 8);
}

static uint8_t sample_at(size_t i) { return (uint8_t)((i * 37 + 11) & 0xFF); }

// The size of the file built with that header size, block length and time constant.
static size_t build(size_t header, uint32_t n, uint8_t tc)
{
    memcpy(g_file, "Creative Voice File\x1A", 20);
    put16(AT_HEADER_SIZE, (unsigned)header);
    put16(AT_VERSION, 0x010A);
    put16(AT_CHECK, 0x1129);
    memset(g_file + 0x1A, 0xEE, header - 0x1A);
    uint8_t *b = g_file + header;
    b[0] = 1;
    b[1] = (uint8_t)(n & 0xFF);
    b[2] = (uint8_t)(n >> 8 & 0xFF);
    b[3] = (uint8_t)(n >> 16);
    b[4] = tc;
    b[5] = 0;
    for (size_t i = 0; i + 2 < n; i++) {
        b[6 + i] = sample_at(i);
    }
    b[4 + n] = 0;
    return header + 4 + n + 1;
}

// voc_parse on the first size bytes of g_file, copied into an exact block (*data, freed by the
// caller when accepted, freed here and NULL when refused) and into an out prefilled with 5Ah.
static bool parse(size_t size, VocSample *out, uint8_t **data)
{
    *data = block_of(g_file, size);
    memset(out, 0x5A, sizeof *out);
    bool ok = voc_parse(*data, size, out);
    if (!ok) {
        free(*data);
        *data = NULL;
    }
    return ok;
}

// voc_parse on the first size bytes of g_file: accepted.
static bool accepts(size_t size)
{
    VocSample s;
    uint8_t *data;
    bool ok = parse(size, &s, &data);
    free(data);
    return ok;
}

// voc_parse on the first size bytes of g_file: refused, with out all zero.
static bool refused(size_t size)
{
    VocSample s;
    uint8_t *data;
    bool ok = parse(size, &s, &data);
    bool zero = all_zero(&s, sizeof s);
    free(data);
    return !ok && zero;
}

static int rate_of(uint8_t tc)
{
    VocSample s;
    uint8_t *data;
    int rate = parse(build(0x1A, 5, tc), &s, &data) ? s.rate : -1;
    free(data);
    return rate;
}

// ---------------------------------------------------------------------------------------- voc

UTEST(voc, V1_the_built_sample)
{
    VocSample s;
    uint8_t *data;
    size_t size = build(0x1A, 5, 131);
    ASSERT_EQ(size, (size_t)36);
    ASSERT_TRUE(parse(size, &s, &data));
    EXPECT_EQ(s.rate, 8000);
    EXPECT_EQ(s.count, 3);
    EXPECT_TRUE(s.pcm == data + 32);
    EXPECT_EQ(memcmp(s.pcm, g_file + 32, 3), 0);
    EXPECT_EQ(s.pcm[2], sample_at(2));
    free(data);
    EXPECT_EQ(rate_of(166), 11111);
}

UTEST(voc, V2_rates_in_integers)
{
    EXPECT_EQ(rate_of(0), 3906);
    EXPECT_EQ(rate_of(1), 3921);
    EXPECT_EQ(rate_of(255), 1000000);
}

UTEST(voc, V3_signature_and_short_files)
{
    size_t size = build(0x1A, 5, 131);
    g_file[0] = 'c';
    EXPECT_TRUE(refused(size));
    size = build(0x1A, 5, 131);
    g_file[19] = 0x1B;
    EXPECT_TRUE(refused(size));
    size = build(0x1A, 5, 131);
    EXPECT_TRUE(refused(25));
    EXPECT_TRUE(refused(26));
    EXPECT_TRUE(accepts(size));
}

UTEST(voc, V4_header_size)
{
    size_t size = build(0x1A, 5, 131);
    put16(AT_HEADER_SIZE, 0x19);
    EXPECT_TRUE(refused(size));
    put16(AT_HEADER_SIZE, 0x1A);
    EXPECT_TRUE(accepts(size));
    put16(AT_HEADER_SIZE, (unsigned)size + 1);
    EXPECT_TRUE(refused(size));

    VocSample s;
    uint8_t *data;
    size = build(0x1B, 5, 131);
    ASSERT_TRUE(parse(size, &s, &data));
    EXPECT_TRUE(s.pcm == data + 33);
    EXPECT_EQ(s.count, 3);
    EXPECT_EQ(s.pcm[0], sample_at(0));
    free(data);
}

UTEST(voc, V5_check_word)
{
    size_t size = build(0x1A, 5, 131);
    put16(AT_CHECK, 0x112A);
    EXPECT_TRUE(refused(size));
    put16(AT_VERSION, 0x0114);
    put16(AT_CHECK, 0x111F);
    EXPECT_TRUE(accepts(size));
    put16(AT_CHECK, 0x1129);
    EXPECT_TRUE(refused(size));
}

UTEST(voc, V6_block_type_and_codec)
{
    size_t size = build(0x1A, 5, 131);
    static const uint8_t others[] = {0, 2, 8, 9};
    for (size_t i = 0; i < sizeof others; i++) {
        g_file[0x1A] = others[i];
        EXPECT_TRUE(refused(size));
    }
    g_file[0x1A] = 1;
    EXPECT_TRUE(accepts(size));
    g_file[0x1F] = 1;
    EXPECT_TRUE(refused(size));
    g_file[0x1F] = 0;
    EXPECT_TRUE(accepts(size));
}

UTEST(voc, V7_block_length)
{
    VocSample s;
    uint8_t *data;
    EXPECT_TRUE(refused(build(0x1A, 2, 131)));
    ASSERT_TRUE(parse(build(0x1A, 3, 131), &s, &data));
    EXPECT_EQ(s.count, 1);
    free(data);
    ASSERT_TRUE(parse(build(0x1A, 300, 131), &s, &data));
    EXPECT_EQ(s.count, 298);
    EXPECT_EQ(s.pcm[297], sample_at(297));
    free(data);
    size_t size = build(0x1A, 70002, 131);
    ASSERT_EQ(size, (size_t)(0x1A + 4 + 70002 + 1));
    ASSERT_TRUE(parse(size, &s, &data));
    EXPECT_EQ(s.count, 70000);
    EXPECT_EQ(s.pcm[69999], sample_at(69999));
    free(data);
}

UTEST(voc, V8_block_past_the_file)
{
    size_t size = build(0x1A, 5, 131);
    g_file[0x1B] = 7; // reaches one byte past the file
    EXPECT_TRUE(refused(size));
    g_file[0x1B] = 6; // reaches the file's end: no end byte
    EXPECT_TRUE(refused(size));
    EXPECT_TRUE(refused(0x1A + 3)); // the block header cut
    // A length of 3 with nothing after the block header: the codec byte lies past the file.
    build(0x1A, 3, 131);
    EXPECT_TRUE(refused(0x1A + 4));
}

UTEST(voc, V9_the_end_byte)
{
    size_t size = build(0x1A, 5, 131);
    g_file[size - 1] = 1;
    EXPECT_TRUE(refused(size));
    g_file[size - 1] = 0;
    EXPECT_TRUE(refused(size - 1));
    g_file[size] = 0;
    EXPECT_TRUE(refused(size + 1));
    EXPECT_TRUE(accepts(size));
}

UTEST(voc, V10_a_refusal_clears_out)
{
    size_t size = build(0x1A, 5, 131);
    g_file[0x1A] = 2;
    VocSample s;
    uint8_t *data;
    EXPECT_FALSE(parse(size, &s, &data));
    EXPECT_TRUE(all_zero(&s, sizeof s));
    free(data);
    memset(&s, 0x5A, sizeof s);
    EXPECT_FALSE(voc_parse(g_file, 0, &s));
    EXPECT_TRUE(all_zero(&s, sizeof s));
}

// [DR-1.0.1 #381] V11: a header size below 1Ah is refused even when the bytes at it read as a whole
// sound block (CP_370 D-9): header size 18h, version 0D32h, so the check word ~0D32h + 1234h =
// 0501h at 18h is the block's type 1 and length 5, then 00 00 at 1Ah, time constant 131, codec 0,
// three samples and the end byte, 34 bytes.
UTEST(voc, V11_a_header_size_below_1ah)
{
    memcpy(g_file, "Creative Voice File\x1A", 20);
    put16(AT_HEADER_SIZE, 0x18);
    put16(AT_VERSION, 0x0D32);
    put16(AT_CHECK, 0x0501);
    static const uint8_t rest[] = {0x00, 0x00, 131, 0x00, 0x40, 0x80, 0xC0, 0x00};
    memcpy(g_file + 0x1A, rest, sizeof rest);
    EXPECT_TRUE(refused(0x1A + sizeof rest));
}

// ----------------------------------------------------------------------------------- voc_dump

// One sample against its dump lines; *rate is the reader's rate.
static void check_sound(int *utest_result, const Dump *lines, const DumpLine *entry,
                        const uint8_t *data, size_t size, int *rate)
{
    VocSample s;
    EXPECT_TRUE(voc_parse(data, size, &s));
    *rate = s.rate;
    EXPECT_EQ(lines->n, 3);
    if (lines->n != 3) {
        return;
    }
    EXPECT_STREQ(lines->line[0].f[0], "rate");
    EXPECT_STREQ(lines->line[1].f[0], "count");
    EXPECT_STREQ(lines->line[2].f[0], "pcm");
    EXPECT_EQ(s.rate, atoi(lines->line[0].f[1]));
    EXPECT_EQ(s.count, atoi(lines->line[1].f[1]));
    EXPECT_EQ(s.count, atoi(entry->f[2]));
    EXPECT_TRUE(s.pcm == data + 32);
    EXPECT_GT(s.count, 0);
    EXPECT_TRUE(s.pcm != NULL && hex_equals(lines->line[2].f[1], s.pcm, (size_t)s.count));
}

UTEST(voc_dump, VD_1_every_sound)
{
    DUMP_NEEDED();
    Dump index;
    ASSERT_TRUE(dump_load("index", &index));
    int sounds = 0;
    int at_8000 = 0;
    int at_11111 = 0;
    for (int i = 0; i < index.n; i++) {
        const DumpLine *entry = &index.line[i];
        EXPECT_EQ(entry->n, 3);
        if (entry->n != 3 || strcmp(entry->f[1], "sound") != 0) {
            continue;
        }
        sounds++;
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", game_dir(), entry->f[0]);
        size_t size = 0;
        uint8_t *data = load_file(path, &size);
        Dump lines;
        bool loaded = dump_load(entry->f[0], &lines);
        EXPECT_TRUE(loaded);
        EXPECT_TRUE(data != NULL);
        if (loaded && data != NULL) {
            int rate = 0;
            check_sound(utest_result, &lines, entry, data, size, &rate);
            at_8000 += rate == 8000;
            at_11111 += rate == 11111;
        }
        free(data);
        dump_free(&lines);
    }
    EXPECT_EQ(sounds, 36);
    EXPECT_EQ(at_8000 + at_11111, 36);
    EXPECT_GT(at_8000, 0);
    EXPECT_GT(at_11111, 0);
    dump_free(&index);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
