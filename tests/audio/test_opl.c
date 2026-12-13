// [DR-1.0.1 #372] audio.opl (TA-1.0.1.12 §4.6, §8, AD-4, AD-12; coding plan CP_372 §4, D-14): the
// OPL synth through its register sink. Each row calls the synth through opl_synth()'s MusicSynth
// pointers, as Mel will, and a recording sink logs every {register, value} write. Suite opl plays a
// built library (8 timbres, each with bytes of its own); suite opl_dump plays the installation's
// STDPATCH.AD and songs, compares each playable timbre's notes with the sound files' oracle
// (tools.fmt_sound_dump, fixture fmt_sound under FMT_SOUND_OUT: SJ_decomp's adlib.registers and
// adlib.ail_volume) and skips without SJPORT_GAME_DIR. The helpers up to the dump are test_gtl.c's
// (CP_372 R-3). The test reaches audio's private audio_internal.h through its own include
// directory.

// getenv and fopen are the C library's; MSVC's CRT asks for their _s forms, which are not portable
// C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "audio_internal.h"

#include <math.h>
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

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the opl_dump cases need the installation "     \
                       "and the sound files' oracle (tools.fmt_sound_dump)");                      \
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

// ------------------------------------------------------------------------------- the built library

enum { TIMBRE = 14 };

// D-14's timbres, from the length word: +2 the transpose (the note byte on channel 10), +3 to +7
// the modulator's 20h, 40h, 60h, 80h, E0h, +8 C0h's byte, +9 to +13 the carrier's.
// T0: audio.nuked's voice.
static const uint8_t T0[TIMBRE] = {0x0E, 0x00, 0x00, 0x21, 0x3F, 0xF0, 0x0F,
                                   0x00, 0x00, 0x21, 0x00, 0xF0, 0x0F, 0x00};
// T1: additive (C0h bit 0), both 40h with KSL bits.
static const uint8_t T1[TIMBRE] = {0x0E, 0x00, 0x00, 0x22, 0x95, 0xE1, 0x1E,
                                   0x01, 0x0B, 0x23, 0x4A, 0xD2, 0x2D, 0x02};
// T2: bit 6 stored in the modulator's 20h alone; the carrier at TL 63.
static const uint8_t T2[TIMBRE] = {0x0E, 0x00, 0x00, 0x61, 0x10, 0xC3, 0x3C,
                                   0x03, 0x0E, 0x01, 0x3F, 0xB4, 0x4B, 0x01};
// T3: transpose -1.
static const uint8_t T3[TIMBRE] = {0x0E, 0x00, 0xFF, 0x24, 0x20, 0xA5, 0x5A,
                                   0x00, 0x02, 0x25, 0x21, 0x96, 0x69, 0x01};
// T4: transpose +127.
static const uint8_t T4[TIMBRE] = {0x0E, 0x00, 0x7F, 0x26, 0x22, 0x87, 0x78,
                                   0x02, 0x04, 0x27, 0x23, 0x78, 0x87, 0x03};
// T5: transpose -12.
static const uint8_t T5[TIMBRE] = {0x0E, 0x00, 0xF4, 0x28, 0x24, 0x69, 0x96,
                                   0x00, 0x06, 0x29, 0x25, 0x5A, 0xA5, 0x01};
// R1: rhythm key 40: note 60.
static const uint8_t R1[TIMBRE] = {0x0E, 0x00, 0x3C, 0x2A, 0x26, 0x4B, 0xB4,
                                   0x02, 0x08, 0x2B, 0x27, 0x3C, 0xC3, 0x03};
// R2: rhythm key 41: note 244, read unsigned.
static const uint8_t R2[TIMBRE] = {0x0E, 0x00, 0xF4, 0x2C, 0x28, 0x2D, 0xD2,
                                   0x00, 0x0A, 0x2E, 0x29, 0x1E, 0xE1, 0x01};

static const struct {
    uint8_t bank;
    uint8_t patch;
    const uint8_t *timbre;
} BUILT[] = {
    {0, 0, T0}, {0, 1, T1}, {0, 2, T2},    {0, 3, T3},
    {0, 4, T4}, {0, 5, T5}, {127, 40, R1}, {127, 41, R2},
};
enum { BUILT_N = sizeof BUILT / sizeof BUILT[0] };

// Static: the library must outlive the open synth.
static uint8_t g_lib_file[6 * BUILT_N + 2 + TIMBRE * BUILT_N];
static GtlLibrary g_lib;

// The built library, parsed; NULL when gtl_parse refuses it.
static const GtlLibrary *built(void)
{
    size_t base = 6 * BUILT_N + 2;
    for (size_t i = 0; i < BUILT_N; i++) {
        size_t off = base + TIMBRE * i;
        g_lib_file[6 * i] = BUILT[i].patch;
        g_lib_file[6 * i + 1] = BUILT[i].bank;
        for (int b = 0; b < 4; b++) {
            g_lib_file[6 * i + 2 + (size_t)b] = (uint8_t)(off >> (8 * b) & 0xFF);
        }
        memcpy(g_lib_file + off, BUILT[i].timbre, TIMBRE);
    }
    g_lib_file[6 * BUILT_N] = 0xFF;
    g_lib_file[6 * BUILT_N + 1] = 0xFF;
    return gtl_parse(g_lib_file, sizeof g_lib_file, &g_lib) && g_lib.count == BUILT_N ? &g_lib
                                                                                      : NULL;
}

// ----------------------------------------------------------------------------------- the recorder

typedef struct W {
    uint16_t reg;
    uint8_t value;
} W;

enum { LOG_MAX = 16384 };

// A sink's log: up to cap writes kept (overflow set past it), and every B0h-B8h write (either
// array) counted by its key-on bit.
typedef struct Log {
    W *w;
    int cap;
    int n;
    bool overflow;
    int on;
    int off;
} Log;

static W g_main_w[LOG_MAX];
static Log g_log = {g_main_w, LOG_MAX, 0, false, 0, 0};

static void sink(void *ctx, uint16_t reg, uint8_t value)
{
    Log *log = ctx;
    if (log->n < log->cap) {
        log->w[log->n++] = (W){reg, value};
    } else {
        log->overflow = true;
    }
    int low = reg & 0xFF;
    if (low >= 0xB0 && low <= 0xB8) {
        if ((value & 0x20) != 0) {
            log->on++;
        } else {
            log->off++;
        }
    }
}

static void clear(Log *log)
{
    log->n = 0;
    log->overflow = false;
    log->on = 0;
    log->off = 0;
}

static MusicSynth *synth(void) { return opl_synth(); }

static void ev(int status, int data1, int data2)
{
    MidiEvent e = {(uint8_t)status, (uint8_t)data1, (uint8_t)data2};
    synth()->event(synth(), &e);
}

// The library set, the sink on g_log, open; the log cleared after open's writes.
static bool begin_with(const GtlLibrary *lib)
{
    opl_set_library(lib);
    opl_test_set_sink(sink, &g_log);
    bool ok = synth()->open(synth(), AUDIO_RATE);
    clear(&g_log);
    return ok;
}

static bool begin(void)
{
    const GtlLibrary *lib = built();
    return lib != NULL && begin_with(lib);
}

// The registers of a voice by §4.6's layout, written out here.
static const int OFFSET[9] = {0, 1, 2, 8, 9, 10, 16, 17, 18};
static const int OP_REG[5] = {0x20, 0x40, 0x60, 0x80, 0xE0};

static int op_reg(int v, int reg, bool carrier)
{
    return (v >= 9 ? 0x100 : 0) + reg + OFFSET[v % 9] + (carrier ? 3 : 0);
}

static int voice_reg(int v, int reg) { return (v >= 9 ? 0x100 : 0) + reg + v % 9; }

// The voice whose B0h is reg, or -1.
static int voice_of_b0(int reg)
{
    int low = reg & 0xFF;
    if (low < 0xB0 || low > 0xB8 || reg > 0x1FF) {
        return -1;
    }
    return (reg >> 8) * 9 + low - 0xB0;
}

// The voice of the last write (a Note On's B0h), or -1.
static int last_voice(void) { return g_log.n > 0 ? voice_of_b0(g_log.w[g_log.n - 1].reg) : -1; }

// §4.6's frequency, from the equal-temperament formula with pow and lround: A0h and B0h (key on).
static void want_freq(int note, uint8_t *a0, uint8_t *b0)
{
    int n = note - 12;
    while (n < 0) {
        n += 12;
    }
    while (n > 95) {
        n -= 12;
    }
    int h = n % 12;
    int o = n / 12;
    double scale = h < 7 ? 131072.0 : 65536.0;
    int f = (int)lround(440.0 * pow(2.0, (h - 9) / 12.0) * scale / 49716.0);
    int block = h < 7 ? o - 1 : o;
    if (block < 0) {
        block = 0;
        f /= 2;
    }
    *a0 = (uint8_t)(f & 0xFF);
    *b0 = (uint8_t)(0x20 | block << 2 | f >> 8);
}

// A Note On's 13 values: the modulator's five, the carrier's five, C0h, A0h, B0h.
typedef struct Note {
    uint8_t v[13];
} Note;

static uint8_t want_level(uint8_t byte, int vol)
{
    return (uint8_t)((byte & 0xC0) | (63 - (63 - (byte & 0x3F)) * vol / 127));
}

// §4.6's values of a note of timbre t, read here from the TA's words.
static Note want_note(const uint8_t *t, int velocity, int modulation, int note)
{
    Note w;
    int vol = 82 + 3 * (velocity >> 3);
    for (int op = 0; op < 2; op++) {
        int at = op == 0 ? 3 : 9;
        for (int r = 0; r < 5; r++) {
            w.v[5 * op + r] = t[at + r];
        }
        if (modulation >= 64) {
            w.v[5 * op] = (uint8_t)(t[at] | 0x40);
        }
        if (op == 1 || (t[8] & 1) != 0) {
            w.v[5 * op + 1] = want_level(t[at + 1], vol);
        }
    }
    w.v[10] = (uint8_t)((t[8] & 0x0F) | 0x30);
    want_freq(note, &w.v[11], &w.v[12]);
    return w;
}

// The register of a Note On's j-th write at voice v.
static int note_reg(int v, int j)
{
    if (j < 10) {
        return op_reg(v, OP_REG[j % 5], j >= 5);
    }
    static const int VOICE_REG[3] = {0xC0, 0xA0, 0xB0};
    return voice_reg(v, VOICE_REG[j - 10]);
}

// The log from at holds exactly a Note On's 13 writes at voice v with the values of want.
static bool note_at(int at, int v, const Note *want)
{
    if (g_log.n - at != 13) {
        fprintf(stderr, "%d writes, not a Note On's 13\n", g_log.n - at);
        return false;
    }
    for (int j = 0; j < 13; j++) {
        const W *w = &g_log.w[at + j];
        if (w->reg != note_reg(v, j) || w->value != want->v[j]) {
            fprintf(stderr, "write %d: %03Xh = %02Xh, not %03Xh = %02Xh\n", j, w->reg, w->value,
                    note_reg(v, j), want->v[j]);
            return false;
        }
    }
    return true;
}

static bool write_is(int i, int reg, int value)
{
    return i < g_log.n && g_log.w[i].reg == reg && g_log.w[i].value == value;
}

// open's writes from at: 239, 105h = 01h first, each register of D-2's list once with its value.
static bool open_writes_at(int at)
{
    int want[0x200];
    for (int r = 0; r < 0x200; r++) {
        want[r] = -1;
    }
    want[0x105] = 0x01;
    want[0x104] = 0x00;
    want[0x001] = 0x20;
    want[0x004] = 0x60;
    want[0x0BD] = 0xC0;
    static const int OP_INIT[5] = {0x01, 0x3F, 0xFF, 0x0F, 0x00};
    for (int v = 0; v < 18; v++) {
        for (int r = 0; r < 5; r++) {
            want[op_reg(v, OP_REG[r], false)] = OP_INIT[r];
            want[op_reg(v, OP_REG[r], true)] = OP_INIT[r];
        }
        want[voice_reg(v, 0xA0)] = 0;
        want[voice_reg(v, 0xB0)] = 0;
        want[voice_reg(v, 0xC0)] = 0;
    }
    int listed = 0;
    for (int r = 0; r < 0x200; r++) {
        listed += want[r] >= 0;
    }
    if (listed != 239 || g_log.n - at != 239 || !write_is(at, 0x105, 0x01)) {
        fprintf(stderr, "open: %d registers listed, %d written\n", listed, g_log.n - at);
        return false;
    }
    for (int i = at; i < g_log.n; i++) {
        const W *w = &g_log.w[i];
        if (w->reg >= 0x200 || want[w->reg] != w->value) {
            fprintf(stderr, "open: %03Xh = %02Xh unexpected or repeated\n", w->reg, w->value);
            return false;
        }
        want[w->reg] = -2; // a second write of it fails
    }
    return true;
}

static int peak(const int16_t *frames, int n, int channel)
{
    int p = 0;
    for (int i = 0; i < n; i++) {
        int s = frames[2 * i + channel];
        if ((s < 0 ? -s : s) > p) {
            p = s < 0 ? -s : s;
        }
    }
    return p;
}

// ---------------------------------------------------------------------------------------- opl

UTEST(opl, MS_1_the_one_instance)
{
    MusicSynth *a = opl_synth();
    MusicSynth *b = opl_synth();
    ASSERT_TRUE(a != NULL);
    EXPECT_TRUE(a == b);
    ASSERT_TRUE(a->arrangement != NULL);
    EXPECT_STREQ(a->arrangement, "GR1");
    ASSERT_TRUE(a->open != NULL && a->reset != NULL && a->event != NULL && a->render != NULL &&
                a->close != NULL);
    opl_set_library(built());
    opl_test_set_sink(NULL, NULL);
    EXPECT_TRUE(a->open(a, AUDIO_RATE));
    EXPECT_TRUE(a->open(a, 44100)); // any rate asked (D-2)
}

UTEST(opl, O_1_open)
{
    opl_set_library(built());
    opl_test_set_sink(sink, &g_log);
    clear(&g_log);
    ASSERT_TRUE(synth()->open(synth(), AUDIO_RATE));
    EXPECT_TRUE(open_writes_at(0));
    // An open while open starts again the same way.
    clear(&g_log);
    ASSERT_TRUE(synth()->open(synth(), AUDIO_RATE));
    EXPECT_TRUE(open_writes_at(0));
}

UTEST(opl, O_2_close_and_open_start_clean)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0xC9, 1, 0);
    ev(0xB1, 1, 64);
    ev(0x91, 60, 127);
    ev(0x99, 40, 127);
    ASSERT_EQ(g_log.on, 2);
    synth()->close(synth());
    clear(&g_log);
    ASSERT_TRUE(synth()->open(synth(), AUDIO_RATE));
    EXPECT_TRUE(open_writes_at(0));
    clear(&g_log);
    ev(0x91, 60, 127); // no timbre since the open
    EXPECT_EQ(g_log.n, 0);
    ev(0xC1, 0, 0);
    ev(0x91, 60, 127);
    Note w = want_note(T0, 127, 0, 60);
    EXPECT_EQ(w.v[0], 0x21);
    EXPECT_TRUE(note_at(0, 0, &w));
}

UTEST(opl, N_1_a_note_on)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    EXPECT_EQ(g_log.n, 0);
    ev(0x91, 69, 127);
    static const Note want = {
        {0x21, 0x3F, 0xF0, 0x0F, 0x00, 0x21, 0x00, 0xF0, 0x0F, 0x00, 0x30, 0x44, 0x32}};
    EXPECT_TRUE(note_at(0, 0, &want));
    EXPECT_TRUE(write_is(0, 0x020, 0x21));
    EXPECT_TRUE(write_is(12, 0x0B0, 0x32));
}

UTEST(opl, N_2_channels_2_to_10)
{
    ASSERT_TRUE(begin());
    ev(0xC0, 0, 0);
    ev(0xC1, 0, 0);
    ev(0xC9, 0, 0);
    ev(0xCA, 0, 0);
    EXPECT_EQ(g_log.n, 0);
    ev(0x90, 60, 127);
    EXPECT_EQ(g_log.n, 0);
    ev(0x91, 60, 127);
    Note w = want_note(T0, 127, 0, 60);
    EXPECT_TRUE(note_at(0, 0, &w));
    clear(&g_log);
    ev(0x99, 40, 127);
    w = want_note(R1, 127, 0, 0x3C);
    EXPECT_TRUE(note_at(0, 1, &w));
    clear(&g_log);
    ev(0x9A, 60, 127);
    EXPECT_EQ(g_log.n, 0);
}

UTEST(opl, N_3_no_timbre)
{
    ASSERT_TRUE(begin());
    ev(0x92, 60, 127);
    EXPECT_EQ(g_log.n, 0);
    ev(0xC1, 6, 0); // absent from the library
    ev(0x91, 60, 127);
    EXPECT_EQ(g_log.n, 0);
    ev(0xC1, 0, 0);
    ev(0x91, 60, 127);
    EXPECT_EQ(last_voice(), 0); // no voice was taken
}

UTEST(opl, N_4_channel_10)
{
    ASSERT_TRUE(begin());
    ev(0xC9, 1, 0);
    ev(0x99, 40, 127);
    Note w = want_note(R1, 127, 0, 60);
    EXPECT_EQ(w.v[0], 0x2A); // R1's byte, not T1's 22h
    EXPECT_TRUE(note_at(0, 0, &w));
    EXPECT_TRUE(write_is(11, 0x0A0, 0xB2));
    EXPECT_TRUE(write_is(12, 0x0B0, 0x2E));
    clear(&g_log);
    ev(0x99, 41, 127); // F4h unsigned: note 244, as 100
    w = want_note(R2, 127, 0, 100);
    EXPECT_TRUE(note_at(0, 1, &w));
    EXPECT_TRUE(write_is(11, 0x0A1, 0x65));
    EXPECT_TRUE(write_is(12, 0x0B1, 0x3B));
    clear(&g_log);
    ev(0x99, 42, 127);
    EXPECT_EQ(g_log.n, 0);
}

UTEST(opl, N_5_transposes)
{
    ASSERT_TRUE(begin());
    static const struct {
        int program;
        int key;
        uint8_t a0;
        uint8_t b0;
    } rows[] = {{3, 0, 0x8B, 0x22}, {5, 60, 0xB2, 0x2A}, {4, 127, 0x06, 0x3B}};
    for (int i = 0; i < 3; i++) {
        ev(0xC1, rows[i].program, 0);
        clear(&g_log);
        ev(0x91, rows[i].key, 127);
        ASSERT_EQ(g_log.n, 13);
        EXPECT_EQ(g_log.w[11].value, rows[i].a0);
        EXPECT_EQ(g_log.w[12].value, rows[i].b0);
        ev(0x81, rows[i].key, 0);
    }
}

// [DR-1.0.1 #381] N-6: opl_set_library(NULL) is an empty library (D-11): set after the built one, a
// Program Change and channel 10's keys find no timbre, so nothing is written.
UTEST(opl, N_6_no_library)
{
    ASSERT_TRUE(begin());
    opl_set_library(NULL);
    ev(0xC1, 0, 0);
    ev(0x91, 60, 127);
    EXPECT_EQ(g_log.n, 0);
    ev(0x99, 40, 127);
    EXPECT_EQ(g_log.n, 0);
}

UTEST(opl, L_1_the_level_by_velocity)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 1, 0);
    static const int velocity[5] = {1, 7, 8, 64, 127};
    static const int vol[5] = {82, 82, 85, 106, 127};
    for (int i = 0; i < 5; i++) {
        clear(&g_log);
        ev(0x91, 60, velocity[i]);
        ASSERT_EQ(g_log.n, 13);
        // T1: modulator 95h (KSL 80h, TL 21), carrier 4Ah (KSL 40h, TL 10).
        EXPECT_EQ(g_log.w[1].value, 0x80 | (63 - (63 - 21) * vol[i] / 127));
        EXPECT_EQ(g_log.w[6].value, 0x40 | (63 - (63 - 10) * vol[i] / 127));
        ev(0x81, 60, 0);
    }
}

UTEST(opl, L_2_the_modulator_by_connection)
{
    ASSERT_TRUE(begin());
    static const int velocity[2] = {7, 127};
    for (int i = 0; i < 2; i++) {
        ev(0xC1, 0, 0);
        clear(&g_log);
        ev(0x91, 60, velocity[i]);
        ASSERT_EQ(g_log.n, 13);
        EXPECT_EQ(g_log.w[1].value, 0x3F); // T0: C0 bit 0 is 0, stored
        ev(0x81, 60, 0);
        ev(0xC1, 1, 0);
        clear(&g_log);
        ev(0x91, 60, velocity[i]);
        ASSERT_EQ(g_log.n, 13);
        EXPECT_EQ(g_log.w[1].value, i == 0 ? 0xA4 : 0x95); // T1: scaled
        ev(0x81, 60, 0);
    }
}

UTEST(opl, L_3_the_carrier_s_edges)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 2, 0);
    ev(0x91, 60, 7);
    ASSERT_EQ(g_log.n, 13);
    EXPECT_EQ(g_log.w[6].value, 63);
    ev(0xC1, 0, 0);
    clear(&g_log);
    ev(0x91, 62, 7);
    ASSERT_EQ(g_log.n, 13);
    EXPECT_EQ(g_log.w[6].value, 23);
}

UTEST(opl, M_1_modulation_64)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0xB1, 1, 63);
    EXPECT_EQ(g_log.n, 0);
    ev(0x91, 60, 127);
    ASSERT_EQ(g_log.n, 13);
    EXPECT_EQ(g_log.w[0].value, 0x21);
    EXPECT_EQ(g_log.w[5].value, 0x21);
    ev(0x81, 60, 0);
    ev(0xB1, 1, 64);
    clear(&g_log);
    ev(0x91, 62, 127);
    ASSERT_EQ(g_log.n, 13);
    EXPECT_EQ(g_log.w[0].value, 0x61);
    EXPECT_EQ(g_log.w[5].value, 0x61);
}

UTEST(opl, M_2_a_stored_bit_6_kept)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 2, 0);
    static const int modulation[3] = {0, 63, 64};
    static const uint8_t carrier[3] = {0x01, 0x01, 0x41};
    for (int i = 0; i < 3; i++) {
        ev(0xB1, 1, modulation[i]);
        clear(&g_log);
        ev(0x91, 60, 127);
        ASSERT_EQ(g_log.n, 13);
        EXPECT_EQ(g_log.w[0].value, 0x61);
        EXPECT_EQ(g_log.w[5].value, carrier[i]);
        ev(0x81, 60, 0);
    }
    ev(0xB1, 1, 0);
    clear(&g_log);
    ev(0x91, 60, 127);
    int v = last_voice();
    ASSERT_GE(v, 0);
    clear(&g_log);
    ev(0xB1, 1, 64);
    ASSERT_EQ(g_log.n, 2);
    EXPECT_TRUE(write_is(0, op_reg(v, 0x20, false), 0x61));
    EXPECT_TRUE(write_is(1, op_reg(v, 0x20, true), 0x41));
    clear(&g_log);
    ev(0xB1, 1, 0);
    ASSERT_EQ(g_log.n, 2);
    EXPECT_TRUE(write_is(0, op_reg(v, 0x20, false), 0x61));
    EXPECT_TRUE(write_is(1, op_reg(v, 0x20, true), 0x01));
}

// M-3's notes: X, Y, Z on channel 2 (slots 0-2, voices 0-2), one on 3 (voice 3), X off, W on 2
// (slot 0, voice 4).
static void m3_notes(void)
{
    ev(0xC1, 0, 0);
    ev(0xC2, 0, 0);
    ev(0x91, 60, 127);
    ev(0x91, 62, 127);
    ev(0x91, 64, 127);
    ev(0x92, 60, 127);
    ev(0x81, 60, 0);
    ev(0x91, 67, 127);
}

UTEST(opl, M_3_controller_1_in_slot_order)
{
    ASSERT_TRUE(begin());
    m3_notes();
    ASSERT_EQ(last_voice(), 4);
    static const int voices[3] = {4, 1, 2};
    static const uint8_t value[2] = {0x61, 0x21};
    for (int pass = 0; pass < 2; pass++) {
        clear(&g_log);
        ev(0xB1, 1, pass == 0 ? 64 : 0);
        ASSERT_EQ(g_log.n, 6);
        for (int i = 0; i < 3; i++) {
            EXPECT_TRUE(write_is(2 * i, op_reg(voices[i], 0x20, false), value[pass]));
            EXPECT_TRUE(write_is(2 * i + 1, op_reg(voices[i], 0x20, true), value[pass]));
        }
    }
}

UTEST(opl, M_4_a_program_change_keeps_sounding_notes)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0x91, 60, 127);
    clear(&g_log);
    ev(0xC1, 1, 0);
    EXPECT_EQ(g_log.n, 0);
    ev(0xB1, 1, 64);
    ASSERT_EQ(g_log.n, 2);
    EXPECT_TRUE(write_is(0, 0x020, 0x61)); // T0's 21h, not T1's 22h
    EXPECT_TRUE(write_is(1, 0x023, 0x61)); // not T1's 23h
}

UTEST(opl, M_5_other_controllers)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0x91, 60, 127);
    clear(&g_log);
    ev(0xB1, 7, 127);
    ev(0xB1, 0, 64);
    EXPECT_EQ(g_log.n, 0);
    ev(0x91, 62, 127);
    ASSERT_EQ(g_log.n, 13);
    EXPECT_EQ(g_log.w[0].value, 0x21);
    EXPECT_EQ(g_log.w[5].value, 0x21);
}

UTEST(opl, M_6_modulation_without_a_note)
{
    ASSERT_TRUE(begin());
    ev(0xB3, 1, 64);
    EXPECT_EQ(g_log.n, 0);
    ev(0xC3, 0, 0);
    ev(0x93, 60, 127);
    ASSERT_EQ(g_log.n, 13);
    EXPECT_EQ(g_log.w[0].value, 0x61);
    EXPECT_EQ(g_log.w[5].value, 0x61);
}

UTEST(opl, F_1_notes_12_to_107)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    int checked = 0;
    for (int key = 12; key <= 107; key++) {
        clear(&g_log);
        ev(0x91, key, 127);
        ASSERT_EQ(g_log.n, 13);
        uint8_t a0;
        uint8_t b0;
        want_freq(key, &a0, &b0);
        EXPECT_EQ(g_log.w[11].value, a0);
        EXPECT_EQ(g_log.w[12].value, b0);
        int f = g_log.w[11].value | (g_log.w[12].value & 3) << 8;
        int block = g_log.w[12].value >> 2 & 7;
        double hz = f * 49716.0 / pow(2.0, 20 - block);
        double cents = 1200.0 * log2(hz / (440.0 * pow(2.0, (key - 69) / 12.0)));
        EXPECT_LT(fabs(cents), 3.0);
        ev(0x81, key, 0);
        checked++;
    }
    EXPECT_EQ(checked, 96);
}

UTEST(opl, F_2_the_edges)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    static const struct {
        int key;
        uint8_t a0;
        uint8_t b0;
    } rows[] = {{0, 0x59, 0x21},   {11, 0x8B, 0x22},  {12, 0x59, 0x21},
                {18, 0xE7, 0x21},  {19, 0x05, 0x22},  {24, 0xB2, 0x22},
                {107, 0x8B, 0x3E}, {108, 0xB2, 0x3A}, {127, 0x05, 0x3E}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        clear(&g_log);
        ev(0x91, rows[i].key, 127);
        ASSERT_EQ(g_log.n, 13);
        EXPECT_EQ(g_log.w[11].value, rows[i].a0);
        EXPECT_EQ(g_log.w[12].value, rows[i].b0);
        ev(0x81, rows[i].key, 0);
    }
}

// V-1: 18 notes on channel 2 (keys 30-47), voices 0-17 in turn.
static bool v1_notes(void)
{
    ev(0xC1, 0, 0);
    for (int i = 0; i < 18; i++) {
        clear(&g_log);
        ev(0x91, 30 + i, 127);
        Note w = want_note(T0, 127, 0, 30 + i);
        if (!note_at(0, i, &w)) {
            fprintf(stderr, "V-1: note %d\n", i);
            return false;
        }
    }
    return true;
}

UTEST(opl, V_1_eighteen_voices)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(v1_notes());
    EXPECT_EQ(voice_of_b0(0x1B8), 17);
    clear(&g_log);
    ev(0x91, 60, 127); // a 19th
    EXPECT_EQ(g_log.n, 0);
    ev(0x81, 60, 0);
    EXPECT_EQ(g_log.n, 0);
}

UTEST(opl, V_2_the_first_free_after_the_last)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(v1_notes());
    ev(0x81, 33, 0);
    ev(0x81, 39, 0);
    clear(&g_log);
    ev(0x91, 70, 127);
    EXPECT_EQ(last_voice(), 3);
    ev(0x91, 71, 127);
    EXPECT_EQ(last_voice(), 9);
    ev(0x81, 42, 0);
    ev(0x81, 34, 0);
    ev(0x91, 72, 127);
    EXPECT_EQ(last_voice(), 12);
    ev(0x91, 73, 127);
    EXPECT_EQ(last_voice(), 4);
}

UTEST(opl, V_3_reset_and_open)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    for (int i = 0; i < 3; i++) {
        ev(0x91, 60 + i, 127);
        EXPECT_EQ(last_voice(), i);
    }
    synth()->reset(synth());
    ev(0x91, 70, 127);
    EXPECT_EQ(last_voice(), 3);
    synth()->close(synth());
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0x91, 70, 127);
    EXPECT_EQ(last_voice(), 0);
}

UTEST(opl, NO_1_by_channel_and_key)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0xC2, 0, 0);
    ev(0x91, 60, 127); // X, voice 0
    ev(0x92, 60, 127); // Y, voice 1
    ev(0x91, 62, 127); // Z, voice 2
    uint8_t a0;
    uint8_t b0;
    want_freq(60, &a0, &b0);
    clear(&g_log);
    ev(0x82, 60, 0);
    ASSERT_EQ(g_log.n, 1);
    EXPECT_TRUE(write_is(0, 0x0B1, b0 & 0xDF));
    clear(&g_log);
    ev(0x91, 60, 0);
    ASSERT_EQ(g_log.n, 1);
    EXPECT_TRUE(write_is(0, 0x0B0, b0 & 0xDF));
}

UTEST(opl, NO_2_every_slot_of_the_key)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0x91, 60, 127);
    ev(0x91, 60, 127);
    EXPECT_EQ(last_voice(), 1);
    uint8_t a0;
    uint8_t b0;
    want_freq(60, &a0, &b0);
    clear(&g_log);
    ev(0x81, 60, 0);
    ASSERT_EQ(g_log.n, 2);
    EXPECT_TRUE(write_is(0, 0x0B0, b0 & 0xDF));
    EXPECT_TRUE(write_is(1, 0x0B1, b0 & 0xDF));
    clear(&g_log);
    ev(0x81, 60, 0);
    EXPECT_EQ(g_log.n, 0);
}

UTEST(opl, NO_3_other_notes_untouched)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0x91, 60, 127);
    clear(&g_log);
    ev(0x81, 61, 0);
    ev(0x80, 60, 0);
    ev(0x8F, 60, 0);
    EXPECT_EQ(g_log.n, 0);
}

UTEST(opl, NO_4_velocity_1)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0x91, 60, 1);
    Note w = want_note(T0, 1, 0, 60);
    EXPECT_EQ(w.v[6], 23);
    EXPECT_TRUE(note_at(0, 0, &w));
}

UTEST(opl, R_1_reset_keeps_the_channels)
{
    ASSERT_TRUE(begin());
    ev(0xB1, 1, 64);
    m3_notes();
    clear(&g_log);
    synth()->reset(synth());
    static const int voices[4] = {4, 1, 2, 3};
    static const int keys[4] = {67, 62, 64, 60};
    ASSERT_EQ(g_log.n, 4);
    for (int i = 0; i < 4; i++) {
        uint8_t a0;
        uint8_t b0;
        want_freq(keys[i], &a0, &b0);
        EXPECT_TRUE(write_is(i, voice_reg(voices[i], 0xB0), b0 & 0xDF));
    }
    clear(&g_log);
    ev(0x91, 69, 127);
    Note w = want_note(T0, 127, 64, 69);
    EXPECT_EQ(w.v[0], 0x61);
    EXPECT_TRUE(note_at(0, 5, &w));
}

UTEST(opl, R_2_reset_with_nothing_sounding)
{
    ASSERT_TRUE(begin());
    synth()->reset(synth());
    synth()->reset(synth());
    EXPECT_EQ(g_log.n, 0);
}

UTEST(opl, CL_1_close)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0x91, 60, 127);
    ev(0x91, 64, 127);
    uint8_t a0;
    uint8_t b60;
    uint8_t b64;
    want_freq(60, &a0, &b60);
    want_freq(64, &a0, &b64);
    clear(&g_log);
    synth()->close(synth());
    ASSERT_EQ(g_log.n, 2);
    EXPECT_TRUE(write_is(0, 0x0B0, b60 & 0xDF));
    EXPECT_TRUE(write_is(1, 0x0B1, b64 & 0xDF));
    clear(&g_log);
    ev(0x91, 62, 127);
    ev(0xB1, 1, 64);
    synth()->reset(synth());
    EXPECT_EQ(g_log.n, 0);
    int16_t frames[16];
    memset(frames, 0x5A, sizeof frames);
    synth()->render(synth(), frames, 8);
    for (int i = 0; i < 16; i++) {
        EXPECT_EQ(frames[i], 0);
    }
    synth()->close(synth());
    EXPECT_EQ(g_log.n, 0);
}

UTEST(opl, ST_1_other_statuses)
{
    ASSERT_TRUE(begin());
    ev(0xC1, 0, 0);
    ev(0x91, 60, 127);
    clear(&g_log);
    ev(0xA1, 60, 64);
    ev(0xD1, 64, 0);
    ev(0xE1, 0, 64);
    ev(0xF0, 1, 2);
    EXPECT_EQ(g_log.n, 0);
}

// RE-1's windows: 0.1 s of frames, audio.nuked's figures.
enum { WINDOW = 4972, NOTE_PEAK_MIN = 1000, IDLE_PEAK_MAX = 15 };
static int16_t g_frames_a[2 * 2 * WINDOW];
static int16_t g_frames_b[2 * 2 * WINDOW];

// T0 key 69 on channel 2: a window, the Note On, a window (the second split at split frames).
static bool render_note(int16_t *frames, int split)
{
    if (!begin()) {
        return false;
    }
    ev(0xC1, 0, 0);
    synth()->render(synth(), frames, WINDOW);
    ev(0x91, 69, 127);
    synth()->render(synth(), frames + 2 * WINDOW, split);
    synth()->render(synth(), frames + 2 * (WINDOW + split), WINDOW - split);
    return true;
}

UTEST(opl, RE_1_a_note_sounds)
{
    ASSERT_TRUE(render_note(g_frames_a, WINDOW));
    EXPECT_LE(peak(g_frames_a, WINDOW, 0), IDLE_PEAK_MAX);
    EXPECT_LE(peak(g_frames_a, WINDOW, 1), IDLE_PEAK_MAX);
    EXPECT_GE(peak(g_frames_a + 2 * WINDOW, WINDOW, 0), NOTE_PEAK_MIN);
    EXPECT_GE(peak(g_frames_a + 2 * WINDOW, WINDOW, 1), NOTE_PEAK_MIN);
}

UTEST(opl, RE_2_the_same_frames_again)
{
    ASSERT_TRUE(render_note(g_frames_a, WINDOW));
    ASSERT_TRUE(begin());
    opl_test_set_sink(NULL, NULL); // the chip still gets every write
    ev(0xC1, 0, 0);
    synth()->render(synth(), g_frames_b, WINDOW);
    ev(0x91, 69, 127);
    synth()->render(synth(), g_frames_b + 2 * WINDOW, 1000);
    synth()->render(synth(), g_frames_b + 2 * (WINDOW + 1000), WINDOW - 1000);
    EXPECT_EQ(g_log.n, 0);
    EXPECT_GE(peak(g_frames_b + 2 * WINDOW, WINDOW, 0), NOTE_PEAK_MIN);
    EXPECT_EQ(memcmp(g_frames_a, g_frames_b, sizeof g_frames_a), 0);
    opl_test_set_sink(sink, &g_log);
}

UTEST(opl, RE_3_no_frames)
{
    ASSERT_TRUE(begin());
    int16_t frames[4];
    memset(frames, 0x5A, sizeof frames);
    synth()->render(synth(), frames, 0);
    synth()->render(synth(), frames, -1);
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(frames[i], 0x5A5A);
    }
}

UTEST(opl, SK_1_the_sink_s_context)
{
    static W other_w[LOG_MAX];
    Log other = {other_w, LOG_MAX, 0, false, 0, 0};
    opl_set_library(built());
    opl_test_set_sink(sink, &other);
    clear(&g_log);
    ASSERT_TRUE(synth()->open(synth(), AUDIO_RATE));
    EXPECT_EQ(other.n, 239);
    EXPECT_EQ(g_log.n, 0);
    opl_test_set_sink(NULL, NULL);
    ev(0xC1, 0, 0);
    ev(0x91, 60, 127);
    synth()->close(synth());
    EXPECT_EQ(other.n, 239);
    EXPECT_EQ(g_log.n, 0);
    opl_test_set_sink(sink, &g_log);
}

// ------------------------------------------------------------------------------------- opl_dump

// STDPATCH.AD from the installation, parsed into *lib; NULL when missing or refused.
static uint8_t *load_library(GtlLibrary *lib)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/STDPATCH.AD", game_dir());
    size_t size = 0;
    uint8_t *data = load_file(path, &size);
    if (data != NULL && !gtl_parse(data, size, lib)) {
        free(data);
        data = NULL;
    }
    return data;
}

// The synth closed and its library emptied, before the library's bytes are freed.
static void end_library(uint8_t *data)
{
    synth()->close(synth());
    opl_set_library(NULL);
    free(data);
}

static int hex_byte(const char *hex, int i)
{
    char two[3] = {hex[2 * i], hex[2 * i + 1], '\0'};
    return (int)strtol(two, NULL, 16);
}

// One note of OD-1 against its level line: the 11 values at the voice's registers, C0h with 30h,
// then A0h and B0h of note.
static bool level_note(const DumpLine *l, int note)
{
    if (l->n != 15 || g_log.n != 13) {
        fprintf(stderr, "level line of %d fields, %d writes\n", l->n, g_log.n);
        return false;
    }
    int v = last_voice();
    if (v < 0) {
        return false;
    }
    Note want;
    for (int j = 0; j < 10; j++) {
        want.v[j] = (uint8_t)atoi(l->f[4 + j]);
    }
    want.v[10] = (uint8_t)((atoi(l->f[14]) & 0x0F) | 0x30);
    want_freq(note, &want.v[11], &want.v[12]);
    return note_at(0, v, &want);
}

UTEST(opl_dump, OD_1_every_playable_timbre)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_load("STDPATCH.AD", &d));
    GtlLibrary lib;
    uint8_t *data = load_library(&lib);
    EXPECT_TRUE(data != NULL);
    int timbres = 0;
    for (int i = 0; i < d.n; i++) {
        timbres += strcmp(d.line[i].f[0], "timbre") == 0;
    }
    EXPECT_EQ(timbres, 258);
    const DumpLine **timbre = xmalloc((size_t)(timbres + 1) * sizeof *timbre);
    const DumpLine **level = xmalloc((size_t)(16 * timbres + 1) * sizeof *level);
    for (int i = 0; i < timbres; i++) {
        timbre[i] = NULL;
    }
    for (int i = 0; i < 16 * timbres; i++) {
        level[i] = NULL;
    }
    for (int i = 0; i < d.n; i++) {
        const DumpLine *l = &d.line[i];
        int index = l->n > 2 ? atoi(l->f[1]) : -1;
        int k = l->n > 2 ? atoi(l->f[2]) : -1;
        if (strcmp(l->f[0], "timbre") == 0 && l->n == 6 && index >= 0 && index < timbres) {
            timbre[index] = l;
        } else if (strcmp(l->f[0], "level") == 0 && index >= 0 && index < timbres && k >= 0 &&
                   k < 16) {
            level[16 * index + k] = l;
        }
    }
    int playable = 0;
    int notes = 0;
    int skipped = 0;
    int failures = 0;
    if (data != NULL && begin_with(&lib)) {
        for (int i = 0; i < timbres; i++) {
            const DumpLine *t = timbre[i];
            EXPECT_TRUE(t != NULL);
            if (t == NULL) {
                continue;
            }
            int bank = atoi(t->f[2]);
            int patch = atoi(t->f[3]);
            if (bank != 0 && bank != 127) { // D-15: no event selects another bank
                for (int k = 0; k < 16; k++) {
                    skipped += level[16 * i + k] != NULL;
                }
                continue;
            }
            const uint8_t *bytes = gtl_find(&lib, (uint8_t)bank, (uint8_t)patch);
            EXPECT_TRUE(bytes == data + atoi(t->f[4]));
            if (bytes == NULL) {
                continue;
            }
            playable++;
            int transpose = hex_byte(t->f[5], 2);
            int note =
                bank == 127 ? transpose : 60 + (transpose >= 0x80 ? transpose - 256 : transpose);
            for (int k = 0; k < 16; k++) {
                const DumpLine *l = level[16 * i + k];
                EXPECT_TRUE(l != NULL);
                if (l == NULL) {
                    continue;
                }
                EXPECT_EQ(atoi(l->f[3]), 82 + 3 * k);
                if (bank == 0) {
                    ev(0xC1, patch, 0);
                    clear(&g_log);
                    ev(0x91, 60, 8 * k + 7);
                } else {
                    clear(&g_log);
                    ev(0x99, patch, 8 * k + 7);
                }
                if (!level_note(l, note)) {
                    failures++;
                    fprintf(stderr, "timbre %d (%d, %d) level %d differs\n", i, bank, patch, k);
                }
                notes++;
                ev(bank == 0 ? 0x81 : 0x89, bank == 0 ? 60 : patch, 0);
            }
        }
    }
    EXPECT_EQ(failures, 0);
    EXPECT_EQ(playable, 206);
    EXPECT_EQ(notes, 3296);
    EXPECT_EQ(skipped, 832);
    free((void *)timbre);
    free((void *)level);
    end_library(data);
    dump_free(&d);
}

UTEST(opl_dump, OD_2_the_silent_timbre)
{
    DUMP_NEEDED();
    GtlLibrary lib;
    uint8_t *data = load_library(&lib);
    ASSERT_TRUE(data != NULL);
    EXPECT_TRUE(begin_with(&lib));
    const uint8_t *t = gtl_find(&lib, 0, 122);
    EXPECT_TRUE(t != NULL);
    if (t != NULL) {
        ev(0xC1, 122, 0);
        ev(0x91, 60, 127);
        Note w = want_note(t, 127, 0, 60 + (t[2] >= 0x80 ? t[2] - 256 : t[2]));
        EXPECT_TRUE(note_at(0, 0, &w));
        EXPECT_EQ(g_log.on, 1);
        ev(0xC2, 1, 0);
        ev(0x92, 60, 127);
        EXPECT_EQ(last_voice(), 1);
    }
    end_library(data);
}

UTEST(opl_dump, OD_3_the_whole_library)
{
    DUMP_NEEDED();
    GtlLibrary lib;
    uint8_t *data = load_library(&lib);
    ASSERT_TRUE(data != NULL);
    EXPECT_TRUE(begin_with(&lib));
    const uint8_t *t1 = gtl_find(&lib, 0, 1);
    const uint8_t *t35 = gtl_find(&lib, 127, 35);
    EXPECT_TRUE(gtl_find(&lib, 0, 92) == NULL);
    EXPECT_TRUE(gtl_find(&lib, 0, 93) == NULL);
    EXPECT_TRUE(gtl_find(&lib, 127, 52) == NULL);
    EXPECT_TRUE(t1 != NULL && t35 != NULL);
    ev(0xC1, 92, 0);
    ev(0x91, 60, 127);
    ev(0xC1, 93, 0);
    ev(0x91, 60, 127);
    ev(0x99, 52, 127);
    EXPECT_EQ(g_log.n, 0);
    if (t1 != NULL && t35 != NULL) {
        ev(0xC1, 1, 0);
        ev(0x91, 60, 127);
        Note w = want_note(t1, 127, 0, 60 + (t1[2] >= 0x80 ? t1[2] - 256 : t1[2]));
        EXPECT_TRUE(note_at(0, 0, &w));
        clear(&g_log);
        ev(0x99, 35, 127);
        w = want_note(t35, 127, 0, t35[2]);
        EXPECT_TRUE(note_at(0, 1, &w));
    }
    end_library(data);
}

// A pass of a song: its writes, and per event sent the log's length after it (D-14).
enum { MARKS_MAX = 4096 };
typedef struct Mark {
    MidiEvent ev;
    int tick;
    int end;
} Mark;
typedef struct Pass {
    Log log;
    Mark mark[MARKS_MAX];
    int marks;
    bool overflow;
    int note_ons; // Note Ons sent (velocity above 0)
} Pass;

static void pass_event(void *ctx, int tick, const MidiEvent *ev)
{
    Pass *p = ctx;
    p->note_ons += (ev->status & 0xF0) == 0x90 && ev->data2 > 0;
    if (p->marks < MARKS_MAX) {
        p->mark[p->marks++] = (Mark){*ev, tick, p->log.n};
    } else {
        p->overflow = true;
    }
}

// The song played to done into p, the sink on p's log from seq_start; false if not done.
static bool play(Pass *p, const XmiSong *song)
{
    clear(&p->log);
    p->marks = 0;
    p->overflow = false;
    p->note_ons = 0;
    opl_test_set_sink(sink, &p->log);
    Seq q;
    SeqObserver o = {pass_event, NULL, p};
    seq_start(&q, song, synth(), &o);
    for (int i = 0; i <= song->end_tick + 1 && seq_status(&q) == SEQ_PLAYING; i++) {
        seq_service(&q);
    }
    opl_test_set_sink(sink, &g_log);
    return seq_status(&q) == SEQ_DONE;
}

static uint8_t *load_song(const char *name, XmiSong *song)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", game_dir(), name);
    size_t size = 0;
    uint8_t *data = load_file(path, &size);
    if (data != NULL && !xmi_parse(data, size, song)) {
        free(data);
        data = NULL;
    }
    return data;
}

static W g_pass_w[3][LOG_MAX];
static Pass g_pass[3];

UTEST(opl_dump, OD_4_the_channels_carry_from_song_to_song)
{
    DUMP_NEEDED();
    GtlLibrary lib;
    uint8_t *data = load_library(&lib);
    XmiSong song;
    uint8_t *song_data = load_song("ST4_GR1.XMI", &song);
    EXPECT_TRUE(data != NULL);
    EXPECT_TRUE(song_data != NULL);
    if (data != NULL && song_data != NULL) {
        for (int i = 0; i < 3; i++) {
            g_pass[i].log = (Log){g_pass_w[i], LOG_MAX, 0, false, 0, 0};
        }
        Pass *a = &g_pass[0];
        Pass *b = &g_pass[1];
        Pass *c = &g_pass[2];
        EXPECT_TRUE(begin_with(&lib));
        EXPECT_TRUE(play(a, &song));
        synth()->reset(synth());
        EXPECT_TRUE(play(b, &song));
        synth()->close(synth());
        EXPECT_TRUE(synth()->open(synth(), AUDIO_RATE));
        EXPECT_TRUE(play(c, &song));
        for (int i = 0; i < 3; i++) {
            EXPECT_FALSE(g_pass[i].log.overflow);
            EXPECT_FALSE(g_pass[i].overflow);
        }
        EXPECT_EQ(a->marks, 2540);
        EXPECT_EQ(a->log.n, 8634);
        // A: the first channel-7 Note On and the first controller 1 on channel 7.
        int on = 0;
        while (on < a->marks && !(a->mark[on].ev.status == 0x96 && a->mark[on].ev.data2 > 0)) {
            on++;
        }
        int cc = 0;
        while (cc < a->marks && !(a->mark[cc].ev.status == 0xB6 && a->mark[cc].ev.data1 == 1)) {
            cc++;
        }
        ASSERT_LT(on, a->marks);
        ASSERT_LT(cc, a->marks);
        ASSERT_GT(on, 0);
        ASSERT_GT(cc, 0);
        EXPECT_EQ(a->mark[on].tick, 0);
        EXPECT_EQ(a->mark[on].ev.data1, 36);
        EXPECT_EQ(a->mark[cc].tick, 5);
        int at = a->mark[on - 1].end;
        ASSERT_EQ(a->mark[on].end - at, 13);
        int v = voice_of_b0(a->log.w[at + 12].reg);
        ASSERT_GE(v, 0);
        EXPECT_EQ(a->log.w[at].reg, op_reg(v, 0x20, false));
        EXPECT_EQ(a->log.w[at].value, 0x01);
        EXPECT_EQ(a->log.w[at + 5].reg, op_reg(v, 0x20, true));
        EXPECT_EQ(a->log.w[at + 5].value, 0x12);
        int cc_at = a->mark[cc - 1].end;
        ASSERT_EQ(a->mark[cc].end - cc_at, 2);
        EXPECT_EQ(a->log.w[cc_at].reg, op_reg(v, 0x20, false));
        EXPECT_EQ(a->log.w[cc_at].value, 0x41);
        EXPECT_EQ(a->log.w[cc_at + 1].reg, op_reg(v, 0x20, true));
        EXPECT_EQ(a->log.w[cc_at + 1].value, 0x52);
        // B: A's values but at that Note On's two 20h writes (the carried modulation).
        ASSERT_EQ(b->log.n, a->log.n);
        EXPECT_EQ(b->marks, a->marks);
        int differ = 0;
        for (int i = 0; i < a->log.n; i++) {
            if (a->log.w[i].value != b->log.w[i].value) {
                differ++;
                EXPECT_TRUE(i == at || i == at + 5);
            }
        }
        EXPECT_EQ(differ, 2);
        EXPECT_EQ(b->log.w[at].value, 0x41);
        EXPECT_EQ(b->log.w[at + 5].value, 0x52);
        // C: after close and open, A's log write for write.
        ASSERT_EQ(c->log.n, a->log.n);
        int same = 0;
        for (int i = 0; i < a->log.n; i++) {
            same += a->log.w[i].reg == c->log.w[i].reg && a->log.w[i].value == c->log.w[i].value;
        }
        EXPECT_EQ(same, a->log.n);
    }
    free(song_data);
    end_library(data);
}

UTEST(opl_dump, OD_5_every_note_of_every_song)
{
    DUMP_NEEDED();
    static const int NOTES[9] = {819, 615, 858, 398, 230, 183, 36, 15, 1224};
    GtlLibrary lib;
    uint8_t *data = load_library(&lib);
    ASSERT_TRUE(data != NULL);
    for (int n = 0; n < 9; n++) {
        char name[16];
        snprintf(name, sizeof name, "ST%d_GR1.XMI", n + 1);
        XmiSong song;
        uint8_t *song_data = load_song(name, &song);
        EXPECT_TRUE(song_data != NULL);
        if (song_data == NULL) {
            continue;
        }
        EXPECT_TRUE(begin_with(&lib));
        Pass *p = &g_pass[0];
        p->log = (Log){NULL, 0, 0, false, 0, 0}; // counts only
        EXPECT_TRUE(play(p, &song));
        EXPECT_EQ(p->log.on, NOTES[n]);
        EXPECT_EQ(p->log.off, NOTES[n]);
        EXPECT_EQ(p->note_ons, NOTES[n]);
        free(song_data);
    }
    end_library(data);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
