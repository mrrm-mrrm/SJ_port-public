// [DR-1.0.1 #370] audio.xmi (TA-1.0.1.12 §4.4, §8, AD-11; coding plan CP_370 §4 X rows, D-5 to D-7,
// D-10, D-11): the song reader xmi_parse. Suite xmi runs on built songs (FORM XDIR, CAT XMID, FORM
// XMID, TIMB, EVNT, each row varying one part), each in a malloc'ed block of exactly its size (an
// overread is an ASan report); suite xmi_dump compares every song of the sound files' oracle
// (tools.fmt_sound_dump, fixture fmt_sound under FMT_SOUND_OUT) with the reader's result on the
// file read whole from SJPORT_GAME_DIR, and skips without that variable. The test reaches audio's
// private audio_internal.h through its own include directory (CP_370 D-4).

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
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the xmi_dump cases need the sound files' "     \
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

// ---------------------------------------------------------------------------------- the built
// songs

// A growing byte buffer; its bytes are copied into an exact block before a parse.
typedef struct Buf {
    uint8_t *p;
    size_t n;
    size_t cap;
} Buf;

static void put(Buf *b, const void *bytes, size_t n)
{
    if (b->n + n > b->cap) {
        size_t cap = b->cap == 0 ? 256 : b->cap;
        while (cap < b->n + n) {
            cap *= 2;
        }
        uint8_t *p = realloc(b->p, cap);
        if (p == NULL) {
            fprintf(stderr, "out of memory\n");
            abort();
        }
        b->p = p;
        b->cap = cap;
    }
    memcpy(b->p + b->n, bytes, n);
    b->n += n;
}

static void set_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16 & 0xFF);
    p[2] = (uint8_t)(v >> 8 & 0xFF);
    p[3] = (uint8_t)(v & 0xFF);
}

static uint32_t get_be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void put_be32(Buf *b, uint32_t v)
{
    uint8_t bytes[4];
    set_be32(bytes, v);
    put(b, bytes, 4);
}

static void put_chunk(Buf *b, const char *tag, const void *body, size_t n)
{
    put(b, tag, 4);
    put_be32(b, (uint32_t)n);
    put(b, body, n);
}

// A group's tag, its length to be set by group_close, its kind; the length's offset.
static size_t group_open(Buf *b, const char *tag, const char *kind)
{
    put(b, tag, 4);
    size_t at = b->n;
    put_be32(b, 0);
    put(b, kind, 4);
    return at;
}

static void group_close(Buf *b, size_t at) { set_be32(b->p + at, (uint32_t)(b->n - at - 4)); }

static void put_xdir(Buf *b)
{
    size_t at = group_open(b, "FORM", "XDIR");
    put_chunk(b, "INFO", (const uint8_t[]){1, 0}, 2);
    group_close(b, at);
}

// The top level and CAT XMID's variations; zero is the standard frame.
typedef struct Layout {
    bool no_xdir;         // no FORM XDIR first
    const char *junk;     // a plain chunk at the top level before the CAT
    const char *cat_kind; // the CAT's kind, XMID unless set
    bool xdir_in_cat;     // a FORM XDIR inside the CAT before FORM XMID
    bool no_form;         // no FORM XMID in the CAT
} Layout;

// FORM XDIR { INFO }, CAT XMID { FORM XMID { children } } as l varies them.
static Buf frame(const Layout *l, const Buf *children)
{
    Buf b = {0};
    if (!l->no_xdir) {
        put_xdir(&b);
    }
    if (l->junk != NULL) {
        put_chunk(&b, l->junk, "junk", 4);
    }
    size_t cat = group_open(&b, "CAT ", l->cat_kind != NULL ? l->cat_kind : "XMID");
    if (l->xdir_in_cat) {
        put_xdir(&b);
    }
    if (!l->no_form) {
        size_t form = group_open(&b, "FORM", "XMID");
        put(&b, children->p, children->n);
        group_close(&b, form);
    }
    group_close(&b, cat);
    return b;
}

// TIMB of one entry, patch 42, bank 0.
static const uint8_t TIMB_ONE[] = {1, 0, 42, 0};
static const Layout STANDARD = {0};

// The standard song: TIMB_ONE, then EVNT of those n bytes.
static Buf song(const uint8_t *ev, size_t n)
{
    Buf c = {0};
    put_chunk(&c, "TIMB", TIMB_ONE, sizeof TIMB_ONE);
    put_chunk(&c, "EVNT", ev, n);
    Buf b = frame(&STANDARD, &c);
    free(c.p);
    return b;
}

// The standard song's offsets: FORM XDIR at 0 (22 bytes), CAT at 22, FORM XMID at 34, TIMB at 46,
// EVNT at 58, EVNT's payload at 66.
enum { AT_CAT = 22, AT_FORM = 34, AT_TIMB = 46, AT_EVNT = 58, AT_EVNT_BODY = 66 };

// xmi_parse on the first size bytes of b, copied into an exact block and into an out prefilled
// with 5Ah; b's own bytes are freed. The block is *data, the caller's to free when accepted, freed
// here and NULL when refused, so a failed ASSERT on the result leaves nothing allocated.
static bool parse(Buf *b, size_t size, XmiSong *out, uint8_t **data)
{
    *data = block_of(b->p, size);
    free(b->p);
    *b = (Buf){0};
    memset(out, 0x5A, sizeof *out);
    bool ok = xmi_parse(*data, size, out);
    if (!ok) {
        free(*data);
        *data = NULL;
    }
    return ok;
}

// xmi_parse on all of b; b is freed. A refusal must leave out all zero; the views are cleared.
static bool parse_all(Buf *b, XmiSong *out)
{
    uint8_t *data;
    bool ok = parse(b, b->n, out, &data);
    if (!ok && !all_zero(out, sizeof *out)) {
        fprintf(stderr, "a refusal left out set\n");
        ok = true; // fails the caller's expected false
    }
    out->evnt = NULL;
    out->timb = NULL;
    free(data);
    return ok;
}

// The standard song around the EVNT bytes ev.
static bool parse_ev(const uint8_t *ev, size_t n, XmiSong *out)
{
    Buf b = song(ev, n);
    return parse_all(&b, out);
}

static bool ev_accepted(const uint8_t *ev, size_t n)
{
    XmiSong s;
    return parse_ev(ev, n, &s);
}

#define EV(...) (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__})

// ---------------------------------------------------------------------------------------- xmi

UTEST(xmi, X1_the_minimal_song)
{
    Buf b = song(EV(0xFF, 0x2F, 0x00));
    XmiSong s;
    uint8_t *data;
    ASSERT_TRUE(parse(&b, b.n, &s, &data));
    EXPECT_EQ(s.end_tick, 0);
    EXPECT_EQ(s.peak_notes, 0);
    EXPECT_TRUE(s.evnt == data + AT_EVNT_BODY);
    EXPECT_EQ(s.evnt_size, (size_t)3);
    EXPECT_EQ(memcmp(data + AT_EVNT, "EVNT", 4), 0);
    EXPECT_TRUE(s.timb == data + AT_TIMB + 8 + 2);
    EXPECT_EQ(s.timb_count, 1);
    EXPECT_EQ(s.timb[0], 42);
    EXPECT_EQ(s.timb[1], 0);
    free(data);
}

UTEST(xmi, X2_optional_parts)
{
    XmiSong s;
    uint8_t *data;
    // No FORM XDIR: accepted.
    Buf c = {0};
    put_chunk(&c, "TIMB", TIMB_ONE, sizeof TIMB_ONE);
    put_chunk(&c, "EVNT", (const uint8_t[]){0xFF, 0x2F, 0x00}, 3);
    Layout l = {.no_xdir = true};
    Buf b = frame(&l, &c);
    free(c.p);
    EXPECT_TRUE(parse_all(&b, &s));

    // No TIMB: NULL and 0.
    c = (Buf){0};
    put_chunk(&c, "EVNT", (const uint8_t[]){0xFF, 0x2F, 0x00}, 3);
    b = frame(&STANDARD, &c);
    free(c.p);
    ASSERT_TRUE(parse(&b, b.n, &s, &data));
    EXPECT_TRUE(s.timb == NULL);
    EXPECT_EQ(s.timb_count, 0);
    free(data);

    // TIMB of count 0: its entries' place and 0.
    c = (Buf){0};
    put_chunk(&c, "TIMB", (const uint8_t[]){0, 0}, 2);
    put_chunk(&c, "EVNT", (const uint8_t[]){0xFF, 0x2F, 0x00}, 3);
    b = frame(&STANDARD, &c);
    free(c.p);
    ASSERT_TRUE(parse(&b, b.n, &s, &data));
    EXPECT_TRUE(s.timb == data + AT_TIMB + 8 + 2);
    EXPECT_EQ(s.timb_count, 0);
    free(data);
}

UTEST(xmi, X3_the_top_level)
{
    Buf c = {0};
    put_chunk(&c, "TIMB", TIMB_ONE, sizeof TIMB_ONE);
    put_chunk(&c, "EVNT", (const uint8_t[]){0xFF, 0x2F, 0x00}, 3);
    XmiSong s;
    Buf b = {0};
    put_xdir(&b);
    EXPECT_FALSE(parse_all(&b, &s));
    Layout xdir_cat = {.cat_kind = "XDIR"};
    b = frame(&xdir_cat, &c);
    EXPECT_FALSE(parse_all(&b, &s));
    Layout junk = {.junk = "JUNK"};
    b = frame(&junk, &c);
    EXPECT_TRUE(parse_all(&b, &s));
    free(c.p);
}

UTEST(xmi, X4_in_the_cat)
{
    Buf c = {0};
    put_chunk(&c, "TIMB", TIMB_ONE, sizeof TIMB_ONE);
    put_chunk(&c, "EVNT", (const uint8_t[]){0xFF, 0x2F, 0x00}, 3);
    XmiSong s;
    Layout none = {.xdir_in_cat = true, .no_form = true};
    Buf b = frame(&none, &c);
    EXPECT_FALSE(parse_all(&b, &s));
    Layout second = {.xdir_in_cat = true};
    b = frame(&second, &c);
    EXPECT_TRUE(parse_all(&b, &s));
    free(c.p);
}

UTEST(xmi, X5_in_the_form)
{
    static const uint8_t end[] = {0xFF, 0x2F, 0x00};
    static const uint8_t timb_a[] = {2, 0, 10, 0, 11, 127};
    static const uint8_t timb_b[] = {1, 0, 20, 1};
    XmiSong s;
    uint8_t *data;

    // No EVNT.
    Buf c = {0};
    put_chunk(&c, "TIMB", timb_a, sizeof timb_a);
    Buf b = frame(&STANDARD, &c);
    free(c.p);
    EXPECT_FALSE(parse_all(&b, &s));

    // RBRN, TIMB, EVNT: TIMB's entries.
    c = (Buf){0};
    put_chunk(&c, "RBRN", (const uint8_t[]){0, 0}, 2);
    put_chunk(&c, "TIMB", timb_a, sizeof timb_a);
    put_chunk(&c, "EVNT", end, sizeof end);
    b = frame(&STANDARD, &c);
    free(c.p);
    ASSERT_TRUE(parse(&b, b.n, &s, &data));
    EXPECT_EQ(s.timb_count, 2);
    EXPECT_TRUE(s.timb == data + AT_TIMB + 10 + 8 + 2);
    EXPECT_EQ(s.timb[2], 11);
    EXPECT_EQ(s.timb[3], 127);
    free(data);

    // EVNT, then TIMB: no TIMB.
    c = (Buf){0};
    put_chunk(&c, "EVNT", end, sizeof end);
    put_chunk(&c, "TIMB", timb_a, sizeof timb_a);
    b = frame(&STANDARD, &c);
    free(c.p);
    ASSERT_TRUE(parse(&b, b.n, &s, &data));
    EXPECT_TRUE(s.timb == NULL);
    EXPECT_EQ(s.timb_count, 0);
    free(data);

    // Two TIMBs, then EVNT: the first's entries.
    c = (Buf){0};
    put_chunk(&c, "TIMB", timb_a, sizeof timb_a);
    put_chunk(&c, "TIMB", timb_b, sizeof timb_b);
    put_chunk(&c, "EVNT", end, sizeof end);
    b = frame(&STANDARD, &c);
    free(c.p);
    ASSERT_TRUE(parse(&b, b.n, &s, &data));
    EXPECT_EQ(s.timb_count, 2);
    EXPECT_TRUE(s.timb == data + AT_TIMB + 8 + 2);
    EXPECT_EQ(s.timb[0], 10);
    free(data);
}

UTEST(xmi, X6_cut_chunks)
{
    static const uint8_t seven[] = {'J', 'U', 'N', 'K', 0, 0, 0};
    XmiSong s;
    // The level ends 7 bytes into a header: the top level, the CAT, the FORM.
    Buf b = {0};
    put_xdir(&b);
    put(&b, seven, sizeof seven);
    EXPECT_FALSE(parse_all(&b, &s));
    b = (Buf){0};
    put_xdir(&b);
    size_t cat = group_open(&b, "CAT ", "XMID");
    put_xdir(&b);
    put(&b, seven, sizeof seven);
    group_close(&b, cat);
    EXPECT_FALSE(parse_all(&b, &s));
    Buf c = {0};
    put_chunk(&c, "TIMB", TIMB_ONE, sizeof TIMB_ONE);
    put(&c, seven, sizeof seven);
    b = frame(&STANDARD, &c);
    EXPECT_FALSE(parse_all(&b, &s));
    free(c.p);

    // A CAT or FORM of length 3, the file's last bytes at the top level and in the CAT.
    b = (Buf){0};
    put_xdir(&b);
    put_chunk(&b, "CAT ", "XMI", 3);
    EXPECT_FALSE(parse_all(&b, &s));
    b = (Buf){0};
    put_xdir(&b);
    cat = group_open(&b, "CAT ", "XMID");
    put_chunk(&b, "FORM", "XMI", 3);
    group_close(&b, cat);
    EXPECT_FALSE(parse_all(&b, &s));
    c = (Buf){0};
    put_chunk(&c, "FORM", "XMI", 3);
    put_chunk(&c, "EVNT", (const uint8_t[]){0xFF, 0x2F, 0x00}, 3);
    b = frame(&STANDARD, &c);
    EXPECT_FALSE(parse_all(&b, &s));
    free(c.p);

    // At each level, a length 1 past its parent's end against exactly to it.
    static const size_t at[] = {AT_CAT + 4, AT_FORM + 4, AT_EVNT + 4};
    for (size_t i = 0; i < sizeof at / sizeof at[0]; i++) {
        b = song(EV(0xFF, 0x2F, 0x00));
        set_be32(b.p + at[i], get_be32(b.p + at[i]) + 1);
        EXPECT_FALSE(parse_all(&b, &s));
        b = song(EV(0xFF, 0x2F, 0x00));
        EXPECT_TRUE(parse_all(&b, &s));
    }
}

UTEST(xmi, X7_timb_sizes)
{
    static const uint8_t entries[] = {3, 0, 1, 0, 2, 0, 9, 127, 0xEE};
    static const uint8_t end[] = {0xFF, 0x2F, 0x00};
    XmiSong s;
    uint8_t *data;
    Buf c = {0};
    put_chunk(&c, "TIMB", entries, 1);
    put_chunk(&c, "EVNT", end, sizeof end);
    Buf b = frame(&STANDARD, &c);
    free(c.p);
    EXPECT_FALSE(parse_all(&b, &s));
    // Three entries in 2 + 2 x 3 - 1, 2 + 2 x 3 and 2 + 2 x 3 + 1 bytes.
    for (size_t n = 7; n <= 9; n++) {
        c = (Buf){0};
        put_chunk(&c, "TIMB", entries, n);
        put_chunk(&c, "EVNT", end, sizeof end);
        b = frame(&STANDARD, &c);
        free(c.p);
        if (n == 7) {
            EXPECT_FALSE(parse_all(&b, &s));
            continue;
        }
        ASSERT_TRUE(parse(&b, b.n, &s, &data));
        EXPECT_EQ(s.timb_count, 3);
        EXPECT_EQ(s.timb[4], 9);
        EXPECT_EQ(s.timb[5], 127);
        free(data);
    }
}

UTEST(xmi, X8_intervals)
{
    XmiSong s;
    ASSERT_TRUE(parse_ev(EV(0x7F, 0x05, 0x90, 0x3C, 0x40, 0x01, 0xFF, 0x2F, 0x00), &s));
    EXPECT_EQ(s.end_tick, 132);
    EXPECT_EQ(s.peak_notes, 1);
    ASSERT_TRUE(parse_ev(EV(0x01, 0xFF, 0x2F, 0x00), &s));
    EXPECT_EQ(s.end_tick, 1);
    EXPECT_FALSE(parse_ev(EV(0x00, 0xFF, 0x2F, 0x00), &s));
    EXPECT_FALSE(parse_ev(EV(0x80, 0x3C, 0x40, 0xFF, 0x2F, 0x00), &s));
}

UTEST(xmi, X9_data_bytes)
{
    EXPECT_TRUE(ev_accepted(EV(0x90, 0x7F, 0x40, 0x01, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0x90, 0x80, 0x40, 0x01, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0x90, 0x3C, 0x7F, 0x01, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0x90, 0x3C, 0x80, 0x01, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0xB0, 0x01, 0x7F, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0xB0, 0x01, 0x80, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0xC0, 0x7F, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0xC0, 0x80, 0xFF, 0x2F, 0x00)));
}

UTEST(xmi, X10_controllers)
{
    EXPECT_FALSE(ev_accepted(EV(0xB1, 0x00, 0x40, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0xB1, 0x01, 0x40, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0xB1, 0x02, 0x40, 0xFF, 0x2F, 0x00)));
}

UTEST(xmi, X11_durations)
{
    XmiSong s;
    EXPECT_TRUE(ev_accepted(EV(0x90, 0x3C, 0x40, 0x7F, 0xFF, 0x2F, 0x00)));
    // 81 00 is 128: a second note at tick 127 finds the first queued, at tick 128 not.
    ASSERT_TRUE(parse_ev(
        EV(0x90, 0x3C, 0x40, 0x81, 0x00, 0x7F, 0x90, 0x3E, 0x40, 0x01, 0xFF, 0x2F, 0x00), &s));
    EXPECT_EQ(s.peak_notes, 2);
    ASSERT_TRUE(parse_ev(
        EV(0x90, 0x3C, 0x40, 0x81, 0x00, 0x7F, 0x01, 0x90, 0x3E, 0x40, 0x01, 0xFF, 0x2F, 0x00),
        &s));
    EXPECT_EQ(s.peak_notes, 1);
    EXPECT_EQ(s.end_tick, 128);
    EXPECT_TRUE(ev_accepted(EV(0x90, 0x3C, 0x40, 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0x90, 0x3C, 0x40, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0x90, 0x3C, 0x40, 0x81)));
    EXPECT_FALSE(ev_accepted(EV(0x90, 0x3C, 0x40, 0x00, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0x90, 0x3C, 0x40, 0x01, 0xFF, 0x2F, 0x00)));
}

UTEST(xmi, X12_statuses)
{
    EXPECT_FALSE(ev_accepted(EV(0x8F, 0x3C, 0x40, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0x90, 0x3C, 0x40, 0x01, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0x9F, 0x3C, 0x40, 0x01, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0xA0, 0x3C, 0x40, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0xBF, 0x01, 0x40, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0xC0, 0x05, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0xCF, 0x05, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0xD0, 0x40, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0xE0, 0x00, 0x40, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0xEF, 0x00, 0x40, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0xF0, 0x01, 0x00, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0xF7, 0x01, 0x00, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0xFE, 0xFF, 0x2F, 0x00)));
    EXPECT_TRUE(ev_accepted(EV(0xFF, 0x01, 0x00, 0xFF, 0x2F, 0x00)));
}

UTEST(xmi, X13_metas)
{
    XmiSong s;
    ASSERT_TRUE(parse_ev(EV(0xFF, 0x51, 0x03, 0x0B, 0x71, 0xB0, 0x05, 0xFF, 0x2F, 0x00), &s));
    EXPECT_EQ(s.end_tick, 5);
    // A size of two bytes (81 00, 128), its data holding bytes of 80h and more.
    uint8_t ev[4 + 128 + 4];
    ev[0] = 0xFF;
    ev[1] = 0x01;
    ev[2] = 0x81;
    ev[3] = 0x00;
    for (int i = 0; i < 128; i++) {
        ev[4 + i] = (uint8_t)(i * 2 + 1);
    }
    memcpy(ev + 4 + 128, (const uint8_t[]){0x05, 0xFF, 0x2F, 0x00}, 4);
    ASSERT_TRUE(parse_ev(ev, sizeof ev, &s));
    EXPECT_EQ(s.end_tick, 5);
    EXPECT_FALSE(ev_accepted(EV(0xFF, 0x01, 0x10, 0x05, 0xFF, 0x2F, 0x00)));
    EXPECT_FALSE(ev_accepted(EV(0x05, 0xFF)));
    EXPECT_FALSE(ev_accepted(EV(0x05, 0xFF, 0x01, 0x81)));
}

UTEST(xmi, X14_the_end_of_track)
{
    XmiSong s;
    ASSERT_TRUE(parse_ev(EV(0x03, 0xFF, 0x2F, 0x00, 0x00, 0x80, 0x91), &s));
    EXPECT_EQ(s.end_tick, 3);
    EXPECT_FALSE(ev_accepted(EV(0x05)));
    EXPECT_TRUE(ev_accepted(EV(0xFF, 0x2F, 0x01, 0x42)));
    EXPECT_FALSE(ev_accepted(EV(0xFF, 0x2F, 0x01)));
    EXPECT_FALSE(ev_accepted(EV(0x90, 0x3C)));
    EXPECT_FALSE(ev_accepted(EV(0xB0, 0x01)));
    EXPECT_FALSE(ev_accepted(EV(0xC0)));
}

UTEST(xmi, X15_a_note_ending_at_the_next)
{
    XmiSong s;
    ASSERT_TRUE(
        parse_ev(EV(0x90, 0x3C, 0x40, 0x05, 0x05, 0x90, 0x3E, 0x40, 0x01, 0xFF, 0x2F, 0x00), &s));
    EXPECT_EQ(s.peak_notes, 1);
    ASSERT_TRUE(
        parse_ev(EV(0x90, 0x3C, 0x40, 0x05, 0x04, 0x90, 0x3E, 0x40, 0x01, 0xFF, 0x2F, 0x00), &s));
    EXPECT_EQ(s.peak_notes, 2);
}

// EVNT of `first` notes at tick 0, the first `short_notes` of them of duration 5 and the rest of
// 100, then after an interval of 10 `later` notes of duration 1, then the end.
static size_t notes_ev(uint8_t *ev, int first, int short_notes, int later)
{
    size_t n = 0;
    for (int i = 0; i < first; i++) {
        memcpy(ev + n, (const uint8_t[]){0x90, (uint8_t)(20 + i), 0x40, 0x00}, 4);
        ev[n + 3] = i < short_notes ? 5 : 100;
        n += 4;
    }
    if (later > 0) {
        ev[n++] = 10;
    }
    for (int i = 0; i < later; i++) {
        memcpy(ev + n, (const uint8_t[]){0x91, (uint8_t)(60 + i), 0x40, 0x01}, 4);
        n += 4;
    }
    memcpy(ev + n, (const uint8_t[]){0xFF, 0x2F, 0x00}, 3);
    return n + 3;
}

UTEST(xmi, X16_the_peak_limit)
{
    uint8_t ev[4 * 40 + 4];
    XmiSong s;
    ASSERT_TRUE(parse_ev(ev, notes_ev(ev, XMI_PEAK_MAX, 0, 0), &s));
    EXPECT_EQ(s.peak_notes, 18);
    EXPECT_FALSE(parse_ev(ev, notes_ev(ev, XMI_PEAK_MAX + 1, 0, 0), &s));
    ASSERT_TRUE(parse_ev(ev, notes_ev(ev, 18, 17, 17), &s));
    EXPECT_EQ(s.peak_notes, 18);
    EXPECT_EQ(s.end_tick, 10);
}

UTEST(xmi, X17_the_queue_keeps_order)
{
    XmiSong s;
    // A (0, D 10), B (1, D 2), C at 5: B leaves from behind A.
    ASSERT_TRUE(parse_ev(EV(0x90, 0x3C, 0x40, 0x0A, 0x01, 0x90, 0x3E, 0x40, 0x02, 0x04, 0x90, 0x40,
                            0x40, 0x01, 0xFF, 0x2F, 0x00),
                         &s));
    EXPECT_EQ(s.peak_notes, 2);
    // The peak first reached at the last note.
    ASSERT_TRUE(parse_ev(EV(0x90, 0x3C, 0x40, 0x0A, 0x01, 0x90, 0x3E, 0x40, 0x0A, 0x01, 0x90, 0x40,
                            0x40, 0x01, 0xFF, 0x2F, 0x00),
                         &s));
    EXPECT_EQ(s.peak_notes, 3);
}

UTEST(xmi, X18_the_largest_end_tick)
{
    // 16,909,320 x 7F and 07 is INT32_MAX; 08 one tick more.
    enum { FULL = 16909320 };
    size_t n = (size_t)FULL + 1 + 3;
    uint8_t *ev = xmalloc(n);
    memset(ev, 0x7F, FULL);
    ev[FULL] = 0x07;
    memcpy(ev + FULL + 1, (const uint8_t[]){0xFF, 0x2F, 0x00}, 3);
    XmiSong s;
    EXPECT_TRUE(parse_ev(ev, n, &s));
    EXPECT_EQ(s.end_tick, INT32_MAX);
    ev[FULL] = 0x08;
    EXPECT_FALSE(parse_ev(ev, n, &s));
    free(ev);
}

UTEST(xmi, X19_a_refusal_clears_out)
{
    Buf b = song(EV(0xFF, 0x2F, 0x00));
    XmiSong s;
    uint8_t *data;
    EXPECT_FALSE(parse(&b, b.n - 1, &s, &data));
    EXPECT_TRUE(all_zero(&s, sizeof s));
    EXPECT_TRUE(data == NULL);
    free(data); // a mistaken accept would have kept it
    memset(&s, 0x5A, sizeof s);
    EXPECT_FALSE(xmi_parse(TIMB_ONE, 0, &s));
    EXPECT_TRUE(all_zero(&s, sizeof s));
}

// [DR-1.0.1 #381] X20: a header cut 7 bytes before its level's end is refused though the file goes
// on (D-5): the CAT's length 11 holds XMID, FORM and three of the FORM's length bytes; the fourth,
// XMID and the FORM's children follow in the file. With the CAT's length over all of them, a song.
UTEST(xmi, X20_a_header_cut_by_its_level_not_the_file)
{
    Buf c = {0};
    put_chunk(&c, "TIMB", TIMB_ONE, sizeof TIMB_ONE);
    put_chunk(&c, "EVNT", (const uint8_t[]){0xFF, 0x2F, 0x00}, 3);
    XmiSong s;
    for (int whole = 0; whole < 2; whole++) {
        Buf b = {0};
        put(&b, "CAT ", 4);
        put_be32(&b, whole ? (uint32_t)(4 + 8 + 4 + c.n) : 11);
        put(&b, "XMID", 4);
        put(&b, "FORM", 4);
        put_be32(&b, (uint32_t)(4 + c.n));
        put(&b, "XMID", 4);
        put(&b, c.p, c.n);
        if (whole) {
            EXPECT_TRUE(parse_all(&b, &s));
        } else {
            EXPECT_FALSE(parse_all(&b, &s));
        }
    }
    free(c.p);
}

// [DR-1.0.1 #381] X21: a CAT shorter than its 4-byte kind is refused where it stands, first at the
// top level, though the standard song follows it (D-5); a whole CAT of another kind there is passed
// over.
UTEST(xmi, X21_a_short_cat_before_the_song)
{
    static const char *const bodies[3] = {"", "XMI", "XDIR"};
    XmiSong s;
    for (size_t i = 0; i < 3; i++) {
        Buf b = {0};
        put_chunk(&b, "CAT ", bodies[i], strlen(bodies[i]));
        Buf t = song(EV(0xFF, 0x2F, 0x00));
        put(&b, t.p, t.n);
        free(t.p);
        if (i < 2) {
            EXPECT_FALSE(parse_all(&b, &s));
        } else {
            EXPECT_TRUE(parse_all(&b, &s));
        }
    }
}

// [DR-1.0.1 #381] X22: TIMB's count is 16 bits, low byte first (SJ:formats/XMI.md#Layout): 256
// entries, the count bytes 00 01; the last entry {7Fh, 127}.
UTEST(xmi, X22_a_timb_of_256_entries)
{
    enum { ENTRIES = 256 };
    static uint8_t timb[2 + 2 * ENTRIES];
    timb[0] = 0x00;
    timb[1] = 0x01;
    for (int i = 0; i < ENTRIES; i++) {
        timb[2 + 2 * i] = (uint8_t)(i & 0x7F);
        timb[3 + 2 * i] = (uint8_t)(i < 128 ? 0 : 127);
    }
    Buf c = {0};
    put_chunk(&c, "TIMB", timb, sizeof timb);
    put_chunk(&c, "EVNT", (const uint8_t[]){0xFF, 0x2F, 0x00}, 3);
    Buf b = frame(&STANDARD, &c);
    free(c.p);
    XmiSong s;
    uint8_t *data;
    ASSERT_TRUE(parse(&b, b.n, &s, &data));
    EXPECT_EQ(s.timb_count, ENTRIES);
    EXPECT_TRUE(s.timb == data + AT_TIMB + 8 + 2);
    EXPECT_EQ(s.timb[2 * (ENTRIES - 1)], 0x7F);
    EXPECT_EQ(s.timb[2 * (ENTRIES - 1) + 1], 127);
    free(data);
}

// One song against its dump lines: the TIMB entries, the end tick, the peak, and EVNT's view.
static void check_song(int *utest_result, const Dump *lines, const uint8_t *data, size_t size)
{
    XmiSong s;
    EXPECT_TRUE(xmi_parse(data, size, &s));
    int timb = 0;
    int ends = 0;
    int peaks = 0;
    for (int k = 0; k < lines->n; k++) {
        const DumpLine *l = &lines->line[k];
        if (strcmp(l->f[0], "timb") == 0) {
            EXPECT_EQ(l->n, 3);
            EXPECT_LT(timb, s.timb_count);
            if (l->n == 3 && timb < s.timb_count) {
                EXPECT_EQ(s.timb[2 * timb], atoi(l->f[1]));
                EXPECT_EQ(s.timb[2 * timb + 1], atoi(l->f[2]));
            }
            timb++;
        } else if (strcmp(l->f[0], "end") == 0) {
            EXPECT_EQ(s.end_tick, atoi(l->f[1]));
            ends++;
        } else if (strcmp(l->f[0], "peak") == 0) {
            EXPECT_EQ(s.peak_notes, atoi(l->f[1]));
            EXPECT_GE(s.peak_notes, 1);
            peaks++;
        }
    }
    EXPECT_GT(timb, 0);
    EXPECT_EQ(s.timb_count, timb);
    EXPECT_EQ(ends, 1);
    EXPECT_EQ(peaks, 1);
    // evnt lies in the file after "EVNT" and its big-endian length, which is evnt_size.
    bool inside =
        s.evnt != NULL && s.evnt >= data + 8 && s.evnt_size <= size - (size_t)(s.evnt - data);
    EXPECT_TRUE(inside);
    if (inside) {
        EXPECT_EQ(memcmp(s.evnt - 8, "EVNT", 4), 0);
        EXPECT_EQ((size_t)get_be32(s.evnt - 4), s.evnt_size);
    }
}

UTEST(xmi_dump, XD_1_every_song)
{
    DUMP_NEEDED();
    Dump index;
    ASSERT_TRUE(dump_load("index", &index));
    int songs = 0;
    for (int i = 0; i < index.n; i++) {
        const DumpLine *entry = &index.line[i];
        EXPECT_EQ(entry->n, 3);
        if (entry->n != 3 || strcmp(entry->f[1], "song") != 0) {
            continue;
        }
        songs++;
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", game_dir(), entry->f[0]);
        size_t size = 0;
        uint8_t *data = load_file(path, &size);
        Dump lines;
        bool loaded = dump_load(entry->f[0], &lines);
        EXPECT_TRUE(loaded);
        EXPECT_TRUE(data != NULL);
        if (loaded && data != NULL) {
            check_song(utest_result, &lines, data, size);
        }
        free(data);
        dump_free(&lines);
    }
    EXPECT_EQ(songs, 9);
    dump_free(&index);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
