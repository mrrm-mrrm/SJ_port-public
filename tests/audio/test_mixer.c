// [DR-1.0.1 #373] audio.mixer (TA-1.0.1.12 §4.7, §8, AD-6, AD-8, AD-9; coding plan CP_373 §4,
// D-12): the effect channel, the mix and the 120-Hz service. A test synth (a MusicSynth,
// arrangement "TEST") renders a set frame, a ramp of its own frame count, and on its right side the
// events it has received, so each output frame shows the services run before it; a watching
// observer keeps the sequencer's last tick and its end. Every case starts with mixer_test_reset, so
// its service frames are known (D-10). Suite mixer plays built songs and built samples, each sample
// followed by eight guard bytes 00h so a read past its count shows; the expected effect comes from
// a model of TA §4.7 written here, and the rows' anchors are the plan's prototype values. Suite
// mixer_dump plays two songs and every sound of the installation against the sound files' oracle
// (tools.fmt_sound_dump, fixture fmt_sound under FMT_SOUND_OUT), and skips without SJPORT_GAME_DIR.
// The helpers up to the test synth are test_seq.c's and test_voc.c's (CP_373 R-5). The test reaches
// audio's private audio_internal.h through its own include directory.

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

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the mixer_dump cases need the sound files' "   \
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

// ------------------------------------------------------------------------------------ the model

// TA-1.0.1.12 §4.7's effect at output frame n, written from the TA (64-bit products, C's
// division): true with *value, false from the frame whose position reaches count on.
static bool model_effect(const uint8_t *pcm, int count, int rate, int64_t n, int *value)
{
    int64_t p = n * rate;
    int64_t i = p / AUDIO_RATE;
    int64_t f = p % AUDIO_RATE;
    if (i >= count) {
        return false;
    }
    int a = (pcm[i] - 128) * 256;
    int b = i + 1 < count ? (pcm[i + 1] - 128) * 256 : a;
    *value = a + (int)((b - a) * f / AUDIO_RATE);
    return true;
}

// The mix of one side, held to 16 bits.
static int model_mix(int music, int effect)
{
    int v = (music * AUDIO_MUSIC_GAIN + effect * AUDIO_EFFECT_GAIN) / 256;
    return v > 32767 ? 32767 : v < -32768 ? -32768 : v;
}

// The output of one side at the effect's frame n (s NULL: no effect) over music.
static int model_out(const VocSample *s, int64_t n, int music)
{
    int e = 0;
    if (s != NULL && !model_effect(s->pcm, s->count, s->rate, n, &e)) {
        e = 0;
    }
    return model_mix(music, e);
}

// The effect's length in frames: ceil(count × AUDIO_RATE / rate).
static int64_t model_length(int count, int rate)
{
    return ((int64_t)count * AUDIO_RATE + rate - 1) / rate;
}

// ------------------------------------------------------------------------------------ the fills

enum {
    FILL_MAX = 4096,
    FILL_WORD = 0x5A5A, // a frame's sides before a fill: 5Ah bytes
    TRACE_MAX = 60000,  // frames whose output run keeps
};

static int16_t g_buf[2 * (FILL_MAX + 1)]; // a fill's frames and one frame after them
static int64_t g_frames;                  // frames rendered since the case's reset
static int16_t g_l[TRACE_MAX];            // run's frames by their index since the reset
static int16_t g_r[TRACE_MAX];

static void reset(void)
{
    mixer_test_reset();
    g_frames = 0;
}

// One fill of n frames (at most FILL_MAX) into g_buf, its bytes 5Ah before; false (a message) when
// the frame after them was written.
static bool fill(int n)
{
    memset(g_buf, 0x5A, sizeof g_buf);
    mixer_render(NULL, g_buf, n);
    int after = n > 0 ? n : 0;
    if (n > 0) {
        g_frames += n;
    }
    if ((uint16_t)g_buf[2 * after] != FILL_WORD || (uint16_t)g_buf[2 * after + 1] != FILL_WORD) {
        fprintf(stderr, "a fill of %d frames wrote past them\n", n);
        return false;
    }
    return true;
}

// frames frames in fills of size (the last one smaller), keeping each frame's sides at its index
// since the reset (below TRACE_MAX); false when a fill wrote past its frames.
static bool run(int64_t frames, int size)
{
    bool ok = true;
    while (frames > 0) {
        int n = frames < size ? (int)frames : size;
        int64_t first = g_frames;
        ok = fill(n) && ok;
        for (int k = 0; k < n && first + k < TRACE_MAX; k++) {
            g_l[first + k] = g_buf[2 * k];
            g_r[first + k] = g_buf[2 * k + 1];
        }
        frames -= n;
    }
    return ok;
}

// g_buf's first n frames against the effect s from its frame from (s NULL: none) over the music
// (l, r); false with a message at the first difference.
static bool effect_is(int n, const VocSample *s, int64_t from, int l, int r)
{
    for (int k = 0; k < n; k++) {
        int want_l = model_out(s, from + k, l);
        int want_r = model_out(s, from + k, r);
        if (g_buf[2 * k] != want_l || g_buf[2 * k + 1] != want_r) {
            fprintf(stderr, "frame %d of the fill (effect frame %lld): (%d, %d), wanted (%d, %d)\n",
                    k, (long long)(from + k), g_buf[2 * k], g_buf[2 * k + 1], want_l, want_r);
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------- the test synth and songs

typedef struct TestSynth {
    MusicSynth synth; // first: the synth's calls find their TestSynth
    int l;
    int r;
    bool ramp;      // L is the synth's own frame count
    int64_t frames; // frames rendered
    int events;
    uint32_t sum;  // the events folded in order
    int forbidden; // calls of open, reset and close
} TestSynth;

static void ts_render(MusicSynth *s, int16_t *stereo, int frames)
{
    TestSynth *t = (TestSynth *)s;
    for (int i = 0; i < frames; i++) {
        stereo[2 * i] = (int16_t)(t->ramp ? t->frames : t->l);
        stereo[2 * i + 1] = (int16_t)(t->r + t->events);
        t->frames++;
    }
}

static void ts_event(MusicSynth *s, const MidiEvent *ev)
{
    TestSynth *t = (TestSynth *)s;
    t->events++;
    t->sum = t->sum * 31u + ((uint32_t)ev->status << 16 | (uint32_t)ev->data1 << 8 | ev->data2);
}

static bool ts_open(MusicSynth *s, int sample_rate)
{
    (void)sample_rate;
    ((TestSynth *)s)->forbidden++;
    return false;
}

static void ts_reset(MusicSynth *s) { ((TestSynth *)s)->forbidden++; }

static void ts_close(MusicSynth *s) { ((TestSynth *)s)->forbidden++; }

static void ts_init(TestSynth *t, int l, int r)
{
    memset(t, 0, sizeof *t);
    t->synth = (MusicSynth){"TEST", ts_open, ts_reset, ts_event, ts_render, ts_close};
    t->l = l;
    t->r = r;
}

// The observer: the last event's tick and the end's.
typedef struct Watch {
    int last_tick;
    int end_tick;
    int ends;
} Watch;

static void w_event(void *ctx, int tick, const MidiEvent *ev)
{
    (void)ev;
    ((Watch *)ctx)->last_tick = tick;
}

static void w_end(void *ctx, int tick)
{
    Watch *w = ctx;
    w->end_tick = tick;
    w->ends++;
}

static Seq g_seq;
static Watch g_watch;

// seq_start of song with t's synth and the watch, then mixer_set_music of both.
static void play(const XmiSong *song, TestSynth *t)
{
    g_watch = (Watch){-1, -1, 0};
    SeqObserver o = {w_event, w_end, &g_watch};
    seq_start(&g_seq, song, &t->synth, &o);
    mixer_set_music(&g_seq, &t->synth);
}

// TICKS: C1 05 01 at every tick, 200 times, then the end (CP_371 D-2's form, hand-built as
// test_seq.c's S12): one event a service, so the synth's events are the services run.
enum { TICKS_EVENTS = 200 };
static uint8_t g_ticks[3 * TICKS_EVENTS + 3];

static XmiSong ticks_song(void)
{
    for (int i = 0; i < TICKS_EVENTS; i++) {
        g_ticks[3 * i] = 0xC1;
        g_ticks[3 * i + 1] = 0x05;
        g_ticks[3 * i + 2] = 0x01;
    }
    g_ticks[3 * TICKS_EVENTS] = 0xFF;
    g_ticks[3 * TICKS_EVENTS + 1] = 0x2F;
    g_ticks[3 * TICKS_EVENTS + 2] = 0x00;
    return (XmiSong){g_ticks, sizeof g_ticks, NULL, 0, TICKS_EVENTS, 0};
}

// ------------------------------------------------------------------------------- built samples

// Each followed by eight guard bytes 00h, so a read of byte count shows.
static const uint8_t B[] = {0x10, 0xF0, 0x81, 0x7F, 0x00, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t S81[] = {0x81, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t SFF[] = {0xFF, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t S7F[] = {0x7F, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t S00[] = {0x00, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t S8000[] = {0x80, 0x00, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t S80FF[] = {0x80, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t S00FF[] = {0x00, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t S11[] = {0x11, 0x22, 0x33, 0x44, 0x55, 0, 0, 0, 0, 0, 0, 0, 0};

static const VocSample B8000 = {B, 6, 8000};
static const VocSample B11111 = {B, 6, 11111};

// A one-byte sample: 7 frames at 8,000 Hz, the same value in each.
static VocSample one(const uint8_t *pcm) { return (VocSample){pcm, 1, 8000}; }

// ---------------------------------------------------------------------------------------- mixer

UTEST(mixer, MX_0_the_constants)
{
    EXPECT_EQ(AUDIO_RATE, 49716);
    EXPECT_EQ(AUDIO_TICK_HZ, 120);
    // [DR-1.0.1 #379] TA AD-9's gains, kept by ear in T-4.3 (TA Q-1); a change to either
    // recomputes the literal mix values below (CP_373 R-1).
    EXPECT_EQ(AUDIO_MUSIC_GAIN, 256);
    EXPECT_EQ(AUDIO_EFFECT_GAIN, 121);
}

UTEST(mixer, MX_1_nothing_set)
{
    reset();
    ASSERT_TRUE(fill(1000));
    for (int k = 0; k < 1000; k++) {
        ASSERT_EQ(g_buf[2 * k], 0);
        ASSERT_EQ(g_buf[2 * k + 1], 0);
    }
    for (int n = 0; n >= -1; n--) {
        EXPECT_TRUE(fill(n));
        EXPECT_EQ((uint16_t)g_buf[0], FILL_WORD);
        EXPECT_EQ((uint16_t)g_buf[1], FILL_WORD);
    }
    EXPECT_EQ(g_frames, 1000);
}

UTEST(mixer, MX_2_the_music_alone)
{
    reset();
    TestSynth t;
    ts_init(&t, 1000, -1000);
    mixer_set_music(NULL, &t.synth);
    EXPECT_TRUE(fill(1));
    EXPECT_TRUE(effect_is(1, NULL, 0, 1000, -1000));
    EXPECT_TRUE(fill(FILL_MAX));
    EXPECT_TRUE(effect_is(FILL_MAX, NULL, 0, 1000, -1000));
    EXPECT_EQ(g_buf[2 * (FILL_MAX - 1)], 1000);
    EXPECT_EQ(g_buf[2 * (FILL_MAX - 1) + 1], -1000);
    EXPECT_EQ(t.frames, 4097);
    EXPECT_EQ(t.events, 0);
    EXPECT_EQ(t.forbidden, 0);
}

UTEST(mixer, MX_3_the_effect_on_both_sides)
{
    reset();
    TestSynth t;
    ts_init(&t, 1000, -1000);
    mixer_set_music(NULL, &t.synth);
    VocSample s = one(S81);
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(8));
    EXPECT_EQ(g_buf[0], 1121);
    EXPECT_EQ(g_buf[1], -879);
    EXPECT_EQ(g_buf[2 * 6], 1121); // the length: ceil(49,716 / 8,000) = 7 frames
    EXPECT_EQ(g_buf[2 * 7], 1000);
    EXPECT_EQ(g_buf[2 * 7 + 1], -1000);
    EXPECT_TRUE(effect_is(8, &s, 0, 1000, -1000));
}

UTEST(mixer, MX_4_held_at_32767)
{
    reset();
    TestSynth t;
    ts_init(&t, 32646, 32647);
    mixer_set_music(NULL, &t.synth);
    VocSample s = one(S81);
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(1));
    EXPECT_EQ(g_buf[0], 32767); // unheld
    EXPECT_EQ(g_buf[1], 32767); // 32,768 held, not -32,768
    t.l = t.r = 32767;
    s = one(SFF);
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(1));
    EXPECT_EQ(g_buf[0], 32767); // from 48,134
    EXPECT_EQ(g_buf[1], 32767);
}

UTEST(mixer, MX_5_held_at_minus_32768)
{
    reset();
    TestSynth t;
    ts_init(&t, -32647, -32648);
    mixer_set_music(NULL, &t.synth);
    VocSample s = one(S7F);
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(1));
    EXPECT_EQ(g_buf[0], -32768); // kept
    EXPECT_EQ(g_buf[1], -32768); // -32,769 held, not 32,767
    t.l = t.r = -32768;
    s = one(S00);
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(1));
    EXPECT_EQ(g_buf[0], -32768); // from -48,256
    EXPECT_EQ(g_buf[1], -32768);
}

UTEST(mixer, MX_6_division_toward_zero)
{
    reset();
    VocSample s = {S8000, 2, 8000};
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(2));
    EXPECT_EQ(g_buf[0], 0);
    EXPECT_EQ(g_buf[2], -2491); // the effect -5,272; a floor anywhere gives -2,492
    EXPECT_EQ(g_buf[3], -2491);
    s = (VocSample){S80FF, 2, 8000};
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(2));
    EXPECT_EQ(g_buf[0], 0);
    EXPECT_EQ(g_buf[2], 2472); // the effect 5,231
}

UTEST(mixer, MX_7_one_synth_frame_per_output_frame)
{
    reset();
    TestSynth t;
    ts_init(&t, 0, 0);
    t.ramp = true;
    mixer_set_music(NULL, &t.synth);
    ASSERT_TRUE(run(1, 1));
    ASSERT_TRUE(run(7, 7));
    ASSERT_TRUE(run(FILL_MAX, FILL_MAX));
    ASSERT_EQ(g_frames, 4104);
    for (int k = 0; k < 4104; k++) {
        ASSERT_EQ(g_l[k], k);
    }
    EXPECT_EQ(t.frames, 4104);
}

UTEST(mixer, MX_8_no_music_again)
{
    reset();
    TestSynth t;
    ts_init(&t, 1000, -1000);
    mixer_set_music(NULL, &t.synth);
    ASSERT_TRUE(fill(10));
    EXPECT_TRUE(effect_is(10, NULL, 0, 1000, -1000));
    mixer_set_music(NULL, NULL);
    ASSERT_TRUE(fill(100));
    EXPECT_TRUE(effect_is(100, NULL, 0, 0, 0));
    EXPECT_EQ(t.frames, 10);
}

UTEST(mixer, MX_9_a_closed_opl_synth_adds_0)
{
    reset();
    MusicSynth *opl = opl_synth();
    opl_set_library(NULL);
    ASSERT_TRUE(opl->open(opl, AUDIO_RATE));
    opl->close(opl);
    mixer_set_music(NULL, opl);
    VocSample s = one(S81);
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(1));
    EXPECT_EQ(g_buf[0], 121);
    EXPECT_EQ(g_buf[1], 121);
}

// [DR-1.0.1 #381] MX-10: mixer_test_reset leaves the mixer as at the process's start (D-10): after
// a song, its synth and a sounding effect, fills are zeros and neither a fill nor mixer_service
// reaches the song or the synth.
UTEST(mixer, MX_10_the_test_reset)
{
    reset();
    TestSynth t;
    ts_init(&t, 1000, -1000);
    XmiSong song = ticks_song();
    play(&song, &t);
    ASSERT_TRUE(fill(FILL_MAX));
    mixer_effect_start(&B8000);
    ASSERT_TRUE(fill(1));
    ASSERT_NE(g_buf[0], 1000); // the effect sounds
    int events = t.events;
    int64_t frames = t.frames;
    ASSERT_GT(events, 0);
    reset();
    ASSERT_TRUE(fill(FILL_MAX));
    EXPECT_TRUE(effect_is(FILL_MAX, NULL, 0, 0, 0));
    mixer_service(3);
    EXPECT_EQ(t.events, events);
    EXPECT_EQ(t.frames, frames);
    EXPECT_EQ(t.forbidden, 0);
}

UTEST(mixer, E_1_the_effect_at_8000)
{
    reset();
    mixer_effect_start(&B8000);
    ASSERT_TRUE(fill(64));
    EXPECT_TRUE(effect_is(64, &B8000, 0, 0, 0));
    EXPECT_EQ(model_length(6, 8000), 38);
    static const struct {
        int frame;
        int out;
    } ANCHORS[] = {{0, -13552}, {1, -9190},  {8, 9693}, {16, -17}, {31, 15006},
                   {32, 15367}, {37, 15367}, {38, 0},   {63, 0}};
    for (size_t i = 0; i < sizeof ANCHORS / sizeof ANCHORS[0]; i++) {
        EXPECT_EQ(g_buf[2 * ANCHORS[i].frame], ANCHORS[i].out);
        EXPECT_EQ(g_buf[2 * ANCHORS[i].frame + 1], ANCHORS[i].out);
    }
    for (int k = 38; k < 64; k++) {
        EXPECT_EQ(g_buf[2 * k], 0);
    }
}

UTEST(mixer, E_2_the_effect_at_11111)
{
    reset();
    mixer_effect_start(&B11111);
    ASSERT_TRUE(fill(64));
    EXPECT_TRUE(effect_is(64, &B11111, 0, 0, 0));
    EXPECT_EQ(model_length(6, 11111), 27);
    EXPECT_EQ(g_buf[2 * 1], -7494);
    EXPECT_EQ(g_buf[2 * 12], -43);
    EXPECT_EQ(g_buf[2 * 22], 12798);
    EXPECT_EQ(g_buf[2 * 26], 15367); // i 5, f 40,306
    for (int k = 27; k < 64; k++) {
        EXPECT_EQ(g_buf[2 * k], 0);
    }
}

UTEST(mixer, E_3_the_effect_across_fills)
{
    reset();
    mixer_effect_start(&B8000);
    static const int FILLS[] = {1, 2, 5, 13, 20, 23};
    int64_t from = 0;
    for (size_t i = 0; i < sizeof FILLS / sizeof FILLS[0]; i++) {
        ASSERT_TRUE(fill(FILLS[i]));
        EXPECT_TRUE(effect_is(FILLS[i], &B8000, from, 0, 0));
        from += FILLS[i];
    }
    EXPECT_EQ(from, 64);
}

UTEST(mixer, E_4_rates_at_and_above_the_output_s)
{
    reset();
    VocSample s = {S11, 4, AUDIO_RATE};
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(6));
    static const uint8_t ONE_A_FRAME[] = {0x11, 0x22, 0x33, 0x44};
    for (int k = 0; k < 4; k++) {
        EXPECT_EQ(g_buf[2 * k], model_mix(0, (ONE_A_FRAME[k] - 128) * 256));
    }
    EXPECT_EQ(g_buf[2 * 4], 0);
    EXPECT_TRUE(effect_is(6, &s, 0, 0, 0));

    s = (VocSample){S11, 5, 2 * AUDIO_RATE};
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(5));
    EXPECT_EQ(g_buf[0], model_mix(0, (0x11 - 128) * 256));
    EXPECT_EQ(g_buf[2], model_mix(0, (0x33 - 128) * 256));
    EXPECT_EQ(g_buf[4], model_mix(0, (0x55 - 128) * 256));
    EXPECT_EQ(g_buf[6], 0); // i passes count at 6
    EXPECT_EQ(g_buf[8], 0);

    s = (VocSample){S11, 5, 1000000};
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(3));
    EXPECT_EQ(g_buf[0], model_mix(0, (0x11 - 128) * 256));
    EXPECT_EQ(g_buf[2], 0);
    EXPECT_EQ(g_buf[4], 0);
}

UTEST(mixer, E_5_a_64_bit_product)
{
    reset();
    VocSample s = {S00FF, 2, 8000};
    mixer_effect_start(&s);
    ASSERT_TRUE(fill(8));
    EXPECT_TRUE(effect_is(8, &s, 0, 0, 0));
    EXPECT_EQ(g_buf[2 * 5], 9336); // the effect 19,754; a 32-bit product gives -31,495
    EXPECT_EQ(g_buf[2 * 6], 14301);
    EXPECT_EQ(g_buf[2 * 7], 15367);
}

UTEST(mixer, E_6_the_cut)
{
    reset();
    mixer_effect_start(&B8000);
    ASSERT_TRUE(fill(10));
    EXPECT_TRUE(effect_is(10, &B8000, 0, 0, 0));
    mixer_effect_cut();
    ASSERT_TRUE(fill(10));
    EXPECT_TRUE(effect_is(10, NULL, 0, 0, 0));
    mixer_effect_cut();
    mixer_effect_cut();
    ASSERT_TRUE(fill(10));
    EXPECT_TRUE(effect_is(10, NULL, 0, 0, 0));
}

UTEST(mixer, E_7_a_start_replaces_at_once)
{
    reset();
    mixer_effect_start(&B8000);
    ASSERT_TRUE(fill(10));
    EXPECT_TRUE(effect_is(10, &B8000, 0, 0, 0));
    mixer_effect_start(&B11111);
    ASSERT_TRUE(fill(5));
    EXPECT_TRUE(effect_is(5, &B11111, 0, 0, 0));
    EXPECT_EQ(g_buf[2], -7494); // E-2's frame 1
    {
        VocSample again = B8000; // a struct that dies after the call: the mixer keeps a copy
        mixer_effect_start(&again);
    }
    ASSERT_TRUE(fill(64));
    EXPECT_TRUE(effect_is(64, &B8000, 0, 0, 0));
}

UTEST(mixer, E_8_a_start_after_the_end)
{
    reset();
    mixer_effect_start(&B8000);
    ASSERT_TRUE(fill(48));
    EXPECT_TRUE(effect_is(48, &B8000, 0, 0, 0));
    for (int k = 38; k < 48; k++) {
        EXPECT_EQ(g_buf[2 * k], 0);
    }
    mixer_effect_start(&B8000);
    ASSERT_TRUE(fill(64));
    EXPECT_TRUE(effect_is(64, &B8000, 0, 0, 0));
}

UTEST(mixer, E_9_the_effect_over_music_and_services)
{
    reset();
    TestSynth t;
    ts_init(&t, 0, 0);
    XmiSong song = ticks_song();
    play(&song, &t);
    mixer_effect_start(&B8000);
    ASSERT_TRUE(fill(10));
    EXPECT_TRUE(effect_is(10, &B8000, 0, 0, 0));
    mixer_service(50);
    EXPECT_EQ(t.events, 50);
    ASSERT_TRUE(fill(10));
    EXPECT_TRUE(effect_is(10, &B8000, 10, 0, 50)); // frame 10 is E-1's 10: n did not move
    mixer_set_music(NULL, NULL);
    ASSERT_TRUE(fill(44));
    EXPECT_TRUE(effect_is(44, &B8000, 20, 0, 0)); // frame 20 is E-1's 20
    EXPECT_EQ(t.frames, 20);                      // nothing rendered for the services
    EXPECT_EQ(t.events, 50);
    EXPECT_EQ(t.forbidden, 0);
}

// SV-1's R: the services run before frame k, from a counter of 0.
static int services_before(int64_t k) { return (int)(k * AUDIO_TICK_HZ / AUDIO_RATE); }

// g_r's frames [first, first + n) against R0 + the services before frame (k - shift) since the
// grid's start; false with a message at the first difference.
static bool r_is(int64_t first, int64_t n, int r0, int64_t shift)
{
    for (int64_t k = first; k < first + n; k++) {
        int want = r0 + services_before(k - shift);
        if (g_r[k] != want) {
            fprintf(stderr, "frame %lld: R %d, wanted %d\n", (long long)k, g_r[k], want);
            return false;
        }
    }
    return true;
}

UTEST(mixer, SV_1_the_service_by_frames)
{
    reset();
    TestSynth t;
    ts_init(&t, 0, 0);
    XmiSong song = ticks_song();
    play(&song, &t);
    ASSERT_TRUE(run(AUDIO_RATE, 1));
    EXPECT_TRUE(r_is(0, AUDIO_RATE, 0, 0));
    EXPECT_EQ(g_r[414], 0);
    EXPECT_EQ(g_r[415], 1); // the service follows the 415th frame
    EXPECT_EQ(g_r[4142], 9);
    EXPECT_EQ(g_r[4143], 10); // the counter reaches 49,716 exactly after the 4,143rd frame
    EXPECT_EQ(g_r[49715], 119);
    EXPECT_EQ(t.events, 120);
    EXPECT_EQ(g_watch.last_tick, 119);
    EXPECT_EQ(t.forbidden, 0);
}

UTEST(mixer, SV_2_any_fills)
{
    reset();
    TestSynth t;
    ts_init(&t, 0, 0);
    XmiSong song = ticks_song();
    play(&song, &t);
    static const int FILLS[] = {1, 413, 414, 415, 416, 4096, 7, 3};
    int64_t total = 0;
    for (size_t i = 0; i < sizeof FILLS / sizeof FILLS[0]; i++) {
        ASSERT_TRUE(run(FILLS[i], FILLS[i]));
        total += FILLS[i];
    }
    ASSERT_TRUE(run(AUDIO_RATE - total, FILL_MAX));
    ASSERT_EQ(g_frames, AUDIO_RATE);
    EXPECT_TRUE(r_is(0, AUDIO_RATE, 0, 0));
    EXPECT_EQ(t.events, 120);
}

UTEST(mixer, SV_3_the_grid_runs_from_the_device_s_start)
{
    reset();
    ASSERT_TRUE(run(1000, 1000)); // two service points pass with no seq
    TestSynth t;
    ts_init(&t, 0, 0);
    XmiSong song = ticks_song();
    play(&song, &t);
    ASSERT_TRUE(run(AUDIO_RATE, FILL_MAX));
    EXPECT_EQ(g_r[1242], 0);
    EXPECT_EQ(g_r[1243], 1); // 243 frames after the set, not 415
    EXPECT_TRUE(r_is(1000, AUDIO_RATE, -2, 0));
    EXPECT_EQ(t.events, 120);
}

UTEST(mixer, SV_4_a_new_start_keeps_the_grid)
{
    reset();
    TestSynth t;
    ts_init(&t, 0, 0);
    XmiSong song = ticks_song();
    play(&song, &t);
    ASSERT_TRUE(run(1000, 1000));
    EXPECT_EQ(t.events, 2);
    EXPECT_EQ(g_watch.last_tick, 1);
    play(&song, &t);
    ASSERT_TRUE(run(500, 500));
    EXPECT_EQ(g_r[1242], 2);
    EXPECT_EQ(g_r[1243], 3);
    EXPECT_TRUE(r_is(0, 1500, 0, 0));
    EXPECT_EQ(g_watch.last_tick, 0); // the new start's first service
    EXPECT_EQ(t.events, 3);
}

UTEST(mixer, SV_5_services_in_virtual_time)
{
    reset();
    TestSynth t;
    ts_init(&t, 0, 0);
    XmiSong song = ticks_song();
    play(&song, &t);
    mixer_service(0);
    EXPECT_EQ(t.events, 0);
    mixer_service(-1);
    EXPECT_EQ(t.events, 0);
    mixer_service(1);
    EXPECT_EQ(t.events, 1);
    mixer_service(5);
    EXPECT_EQ(t.events, 6);
    EXPECT_EQ(t.frames, 0);
    ASSERT_TRUE(run(416, 416));
    EXPECT_EQ(g_r[0], 6);
    EXPECT_EQ(g_r[414], 6);
    EXPECT_EQ(g_r[415], 7); // the counter untouched by the services
    EXPECT_TRUE(r_is(0, 416, 6, 0));
    mixer_set_music(NULL, &t.synth);
    mixer_service(3);
    EXPECT_EQ(t.events, 7);
    EXPECT_EQ(seq_status(&g_seq), SEQ_PLAYING);
    EXPECT_EQ(t.forbidden, 0);
}

// ----------------------------------------------------------------------------------- mixer_dump

// The song's file through xmi_parse and its end tick from the dump, which must be end; *ok when
// both hold (utest's checks return from a void function only).
static void load_song(int *utest_result, const char *file, int end, uint8_t **data, XmiSong *s,
                      bool *ok)
{
    *ok = false;
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", game_dir(), file);
    size_t size = 0;
    *data = load_file(path, &size);
    EXPECT_TRUE(*data != NULL);
    if (*data == NULL) {
        return;
    }
    bool parsed = xmi_parse(*data, size, s);
    EXPECT_TRUE(parsed);
    Dump lines;
    bool loaded = dump_load(file, &lines);
    EXPECT_TRUE(loaded);
    int dump_end = -1;
    for (int k = 0; loaded && k < lines.n; k++) {
        if (strcmp(lines.line[k].f[0], "end") == 0 && lines.line[k].n == 2) {
            dump_end = atoi(lines.line[k].f[1]);
        }
    }
    dump_free(&lines);
    EXPECT_EQ(dump_end, end);
    EXPECT_EQ(s->end_tick, end);
    *ok = parsed && dump_end == end;
}

// SD-1 and SD-2: the song by frames (done after frames), then afresh by mixer_service; the two give
// the synth the same events.
static void song_by_frames(int *utest_result, const char *file, int end, int64_t frames)
{
    uint8_t *data = NULL;
    XmiSong s;
    bool ok = false;
    load_song(utest_result, file, end, &data, &s, &ok);
    if (!ok) {
        free(data);
        return;
    }
    EXPECT_EQ(frames, ((int64_t)(end + 1) * AUDIO_RATE + AUDIO_TICK_HZ - 1) / AUDIO_TICK_HZ);
    reset();
    TestSynth a;
    ts_init(&a, 0, 0);
    play(&s, &a);
    EXPECT_TRUE(run(frames - 1, FILL_MAX));
    EXPECT_EQ(seq_status(&g_seq), SEQ_PLAYING);
    EXPECT_EQ(g_watch.ends, 0);
    EXPECT_TRUE(run(1, 1));
    EXPECT_EQ(seq_status(&g_seq), SEQ_DONE);
    EXPECT_EQ(g_watch.ends, 1);
    EXPECT_EQ(g_watch.end_tick, end);
    int events = a.events;
    EXPECT_GT(events, 0);
    EXPECT_TRUE(run(10000, FILL_MAX));
    EXPECT_EQ(a.events, events);
    EXPECT_EQ(a.frames, frames + 10000);
    EXPECT_EQ(a.forbidden, 0);

    reset();
    TestSynth b;
    ts_init(&b, 0, 0);
    play(&s, &b);
    mixer_service(end);
    EXPECT_EQ(seq_status(&g_seq), SEQ_PLAYING);
    mixer_service(1);
    EXPECT_EQ(seq_status(&g_seq), SEQ_DONE);
    EXPECT_EQ(g_watch.end_tick, end);
    EXPECT_EQ(b.frames, 0);
    EXPECT_EQ(b.events, a.events);
    EXPECT_EQ(b.sum, a.sum);
    mixer_set_music(NULL, NULL);
    free(data);
}

UTEST(mixer_dump, SD_1_song_7)
{
    DUMP_NEEDED();
    song_by_frames(utest_result, "ST8_GR1.XMI", 433, 179807);
}

UTEST(mixer_dump, SD_2_song_5_48_seconds)
{
    DUMP_NEEDED();
    song_by_frames(utest_result, "ST6_GR1.XMI", 5759, 2386368); // 48 × 49,716
}

// One sound against its dump lines, then played from its start in fills of FILL_MAX until
// FILL_MAX frames past its length; *rate is the reader's rate, *length the effect's.
static void check_sound(int *utest_result, const Dump *lines, const uint8_t *data, size_t size,
                        int *rate, int64_t *length)
{
    VocSample s;
    EXPECT_TRUE(voc_parse(data, size, &s));
    *rate = s.rate;
    *length = 0;
    EXPECT_EQ(lines->n, 3);
    if (lines->n != 3 || s.pcm == NULL) {
        return;
    }
    EXPECT_STREQ(lines->line[0].f[0], "rate");
    EXPECT_STREQ(lines->line[1].f[0], "count");
    EXPECT_STREQ(lines->line[2].f[0], "pcm");
    EXPECT_EQ(s.rate, atoi(lines->line[0].f[1]));
    EXPECT_EQ(s.count, atoi(lines->line[1].f[1]));
    EXPECT_GT(s.count, 0);
    EXPECT_TRUE(hex_equals(lines->line[2].f[1], s.pcm, (size_t)s.count));
    EXPECT_TRUE(s.pcm + s.count < data + size);
    EXPECT_EQ(s.pcm[s.count], 0x00); // the type-0 byte: a read of it would show
    *length = model_length(s.count, s.rate);
    reset();
    mixer_effect_start(&s);
    int64_t from = 0;
    bool ok = true;
    while (ok && from < *length + FILL_MAX) {
        ok = fill(FILL_MAX) && effect_is(FILL_MAX, &s, from, 0, 0);
        from += FILL_MAX;
    }
    EXPECT_TRUE(ok);
    // The last frame of the effect and the first after it.
    int last = 0;
    EXPECT_TRUE(model_effect(s.pcm, s.count, s.rate, *length - 1, &last));
    EXPECT_FALSE(model_effect(s.pcm, s.count, s.rate, *length, &last));
}

UTEST(mixer_dump, SD_3_every_sound)
{
    DUMP_NEEDED();
    Dump index;
    ASSERT_TRUE(dump_load("index", &index));
    int sounds = 0;
    int at_8000 = 0;
    int at_11111 = 0;
    int64_t frames = 0;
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
            int64_t length = 0;
            check_sound(utest_result, &lines, data, size, &rate, &length);
            at_8000 += rate == 8000;
            at_11111 += rate == 11111;
            frames += length;
            if (strcmp(entry->f[0], "10.VOC") == 0) {
                EXPECT_EQ(length, 3947);
            } else if (strcmp(entry->f[0], "6.VOC") == 0) {
                EXPECT_EQ(length, 142692);
            } else if (strcmp(entry->f[0], "28.VOC") == 0) {
                EXPECT_EQ(length, 25823);
            }
        }
        free(data);
        dump_free(&lines);
    }
    EXPECT_EQ(sounds, 36);
    EXPECT_EQ(at_8000, 29);
    EXPECT_EQ(at_11111, 7);
    EXPECT_EQ(frames, 2183929);
    dump_free(&index);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
