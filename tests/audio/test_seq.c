// [DR-1.0.1 #371] audio.seq (TA-1.0.1.12 §4.5, §8; coding plan CP_371 §4 S and SD rows, D-7): the
// sequencer. A recording synth (a second MusicSynth, arrangement "TEST") logs each event with the
// service it came in, and a recording observer logs into the same log, so the order of a service's
// sends and the tick rule (tick = service - 1) are checked event by event; the synth's other four
// calls are forbidden. Suite seq plays built songs, each a CAT XMID { FORM XMID { EVNT } } in a
// malloc'ed block of exactly its size that xmi_parse accepted (S12 and S13 alone hand-build their
// XmiSong, their peak above XMI_PEAK_MAX); suite seq_dump plays every song of the installation
// against the sound files' oracle (tools.fmt_sound_dump, fixture fmt_sound under FMT_SOUND_OUT),
// and skips without SJPORT_GAME_DIR. The helpers up to the built songs are test_xmi.c's (CP_370
// R-9). The test reaches audio's private audio_internal.h through its own include directory.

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
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the seq_dump cases need the sound files' "     \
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

// A growing byte buffer.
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

#define EV(...) (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__})

// ---------------------------------------------------------------------------------- built songs

// A song's file in its exact block and xmi_parse's result on it.
typedef struct Song {
    uint8_t *data;
    XmiSong s;
} Song;

// CAT XMID { FORM XMID { EVNT of ev } } (CP_370 X2's minimal frame), in an exact block, parsed;
// false when refused, with nothing left allocated.
static bool song_of(const uint8_t *ev, size_t n, Song *out)
{
    Buf b = {0};
    size_t cat = group_open(&b, "CAT ", "XMID");
    size_t form = group_open(&b, "FORM", "XMID");
    put_chunk(&b, "EVNT", ev, n);
    group_close(&b, form);
    group_close(&b, cat);
    uint8_t *data = xmalloc(b.n);
    memcpy(data, b.p, b.n);
    free(b.p);
    XmiSong s;
    bool ok = xmi_parse(data, b.n, &s);
    if (!ok) {
        free(data);
        data = NULL;
    }
    *out = (Song){data, s};
    return ok;
}

// song_of on the events built in ev, which is freed.
static bool song_buf(Buf *ev, Song *out)
{
    bool ok = song_of(ev->p, ev->n, out);
    free(ev->p);
    *ev = (Buf){0};
    return ok;
}

// A note: status, key, velocity, the duration as a variable-length number of the fewest bytes.
static void ev_note(Buf *b, int status, int key, int velocity, uint32_t duration)
{
    put(b, (const uint8_t[]){(uint8_t)status, (uint8_t)key, (uint8_t)velocity}, 3);
    uint8_t groups[5];
    int k = 0;
    do {
        groups[k++] = (uint8_t)(duration & 0x7F);
        duration >>= 7;
    } while (duration != 0);
    while (k > 0) {
        k--;
        uint8_t byte = (uint8_t)(groups[k] | (k > 0 ? 0x80 : 0));
        put(b, &byte, 1);
    }
}

// Interval bytes of 7Fh and the rest, adding up to ticks.
static void ev_wait(Buf *b, int ticks)
{
    while (ticks > 0) {
        uint8_t byte = (uint8_t)(ticks > 0x7F ? 0x7F : ticks);
        put(b, &byte, 1);
        ticks -= byte;
    }
}

static void ev_end(Buf *b) { put(b, EV(0xFF, 0x2F, 0x00)); }

// -------------------------------------------------------------------- the recording synth and log

typedef enum RecKind { REC_SYNTH, REC_EVENT, REC_END } RecKind;

// One log entry: the synth's event or the observer's, or the observer's end with seq_status then.
typedef struct Rec {
    RecKind kind;
    int service; // the service it came in (from 1; at a stop, the services run + 1)
    int tick;    // the observer's tick; -1 for the synth's entries
    MidiEvent ev;
    SeqStatus status;
} Rec;

typedef struct Recorder {
    MusicSynth synth; // first: the synth's calls find their recorder
    Rec *rec;
    int n;
    int cap;
    int service;   // the service being run
    int ran;       // services run since the last start
    int forbidden; // calls of open, reset, render and close
    const Seq *seq;
} Recorder;

static void rec_push(Recorder *r, Rec x)
{
    if (r->n == r->cap) {
        int cap = r->cap == 0 ? 64 : r->cap * 2;
        Rec *p = realloc(r->rec, (size_t)cap * sizeof *p);
        if (p == NULL) {
            fprintf(stderr, "out of memory\n");
            abort();
        }
        r->rec = p;
        r->cap = cap;
    }
    r->rec[r->n++] = x;
}

static void synth_event(MusicSynth *s, const MidiEvent *ev)
{
    Recorder *r = (Recorder *)s;
    rec_push(r, (Rec){REC_SYNTH, r->service, -1, *ev, SEQ_STOPPED});
}

static bool synth_open(MusicSynth *s, int sample_rate)
{
    (void)sample_rate;
    ((Recorder *)s)->forbidden++;
    return false;
}

static void synth_reset(MusicSynth *s) { ((Recorder *)s)->forbidden++; }

static void synth_render(MusicSynth *s, int16_t *stereo, int frames)
{
    (void)stereo;
    (void)frames;
    ((Recorder *)s)->forbidden++;
}

static void synth_close(MusicSynth *s) { ((Recorder *)s)->forbidden++; }

static void obs_event(void *ctx, int tick, const MidiEvent *ev)
{
    Recorder *r = ctx;
    rec_push(r, (Rec){REC_EVENT, r->service, tick, *ev, SEQ_STOPPED});
}

static void obs_end(void *ctx, int tick)
{
    Recorder *r = ctx;
    rec_push(r, (Rec){REC_END, r->service, tick, {0, 0, 0}, seq_status(r->seq)});
}

static void rec_init(Recorder *r)
{
    memset(r, 0, sizeof *r);
    r->synth =
        (MusicSynth){"TEST", synth_open, synth_reset, synth_event, synth_render, synth_close};
}

static void rec_free(Recorder *r)
{
    free(r->rec);
    r->rec = NULL;
    r->n = r->cap = 0;
}

static SeqObserver rec_observer(Recorder *r) { return (SeqObserver){obs_event, obs_end, r}; }

// seq_start with r's synth and observer o (NULL: none); the log is kept.
static void rec_start(Recorder *r, Seq *q, const XmiSong *song, const SeqObserver *o)
{
    r->seq = q;
    r->ran = 0;
    seq_start(q, song, &r->synth, o);
}

// seq_start with r's synth and its full observer.
static void rec_play(Recorder *r, Seq *q, const XmiSong *song)
{
    SeqObserver o = rec_observer(r);
    rec_start(r, q, song, &o);
}

static void rec_run(Recorder *r, Seq *q, int services)
{
    for (int i = 0; i < services; i++) {
        r->service = ++r->ran;
        seq_service(q);
    }
}

// Services until the status is no longer playing, at most limit; the services run.
static int rec_run_done(Recorder *r, Seq *q, int limit)
{
    int n = 0;
    while (seq_status(q) == SEQ_PLAYING && n < limit) {
        rec_run(r, q, 1);
        n++;
    }
    return n;
}

static int rec_stop(Recorder *r, Seq *q)
{
    r->service = r->ran + 1;
    return seq_stop(q);
}

static int count_kind(const Recorder *r, RecKind kind)
{
    int n = 0;
    for (int i = 0; i < r->n; i++) {
        n += r->rec[i].kind == kind;
    }
    return n;
}

// The ends in the log; *tick and *status of the last.
static int ends(const Recorder *r, int *tick, SeqStatus *status)
{
    int n = 0;
    for (int i = 0; i < r->n; i++) {
        if (r->rec[i].kind == REC_END) {
            *tick = r->rec[i].tick;
            *status = r->rec[i].status;
            n++;
        }
    }
    return n;
}

static bool same_event(const MidiEvent *a, const MidiEvent *b)
{
    return a->status == b->status && a->data1 == b->data1 && a->data2 == b->data2;
}

// With a full observer: each synth entry followed at once by the observer's of the same event and
// service with tick = service - 1, every end at tick = service - 1, no observer event alone.
static bool pairs_ok(const Recorder *r)
{
    for (int i = 0; i < r->n; i++) {
        const Rec *x = &r->rec[i];
        if (x->kind == REC_END) {
            if (x->tick != x->service - 1) {
                fprintf(stderr, "entry %d: the end at tick %d in service %d\n", i, x->tick,
                        x->service);
                return false;
            }
            continue;
        }
        const Rec *o = i + 1 < r->n ? &r->rec[i + 1] : NULL;
        if (x->kind != REC_SYNTH || o == NULL || o->kind != REC_EVENT || o->service != x->service ||
            o->tick != x->service - 1 || !same_event(&o->ev, &x->ev)) {
            fprintf(stderr, "entry %d: not a synth entry and its observer entry\n", i);
            return false;
        }
        i++;
    }
    return true;
}

// An expected synth entry: sent at service tick + 1.
typedef struct Want {
    int tick;
    uint8_t status;
    uint8_t data1;
    uint8_t data2;
} Want;

#define WANT(...)                                                                                  \
    (const Want[]){__VA_ARGS__}, (int)(sizeof((const Want[]){__VA_ARGS__}) / sizeof(Want))

// The synth's entries are exactly want's n, in order (a message on stderr at the first mismatch).
static bool synth_is(const Recorder *r, const Want *want, int n)
{
    int k = 0;
    for (int i = 0; i < r->n; i++) {
        const Rec *x = &r->rec[i];
        if (x->kind != REC_SYNTH) {
            continue;
        }
        if (k == n) {
            fprintf(stderr,
                    "synth entry %d: {%02X %02X %02X} at service %d, beyond the %d wanted\n", k,
                    x->ev.status, x->ev.data1, x->ev.data2, x->service, n);
            return false;
        }
        const Want *w = &want[k];
        if (x->service != w->tick + 1 || x->ev.status != w->status || x->ev.data1 != w->data1 ||
            x->ev.data2 != w->data2) {
            fprintf(stderr,
                    "synth entry %d: {%02X %02X %02X} at service %d, wanted {%02X %02X %02X} at "
                    "tick %d\n",
                    k, x->ev.status, x->ev.data1, x->ev.data2, x->service, w->status, w->data1,
                    w->data2, w->tick);
            return false;
        }
        k++;
    }
    if (k != n) {
        fprintf(stderr, "%d synth entries of %d wanted\n", k, n);
        return false;
    }
    return true;
}

#define STATUS(q) ((int)seq_status(&(q)))
#define CHECK(r)                                                                                   \
    do {                                                                                           \
        EXPECT_EQ((r).forbidden, 0);                                                               \
        EXPECT_TRUE(pairs_ok(&(r)));                                                               \
    } while (0)

// S4's song: three events at tick 0, the note's Note Off at 3, the end at 4.
static bool s4_song(Song *out)
{
    return song_of(EV(0x90, 0x3C, 0x40, 0x03, 0xC0, 0x05, 0xB1, 0x01, 0x40, 0x04, 0xFF, 0x2F, 0x00),
                   out);
}
static const Want S4_WANT[] = {
    {0, 0x90, 0x3C, 0x40}, {0, 0xC0, 0x05, 0x00}, {0, 0xB1, 0x01, 0x40}, {3, 0x80, 0x3C, 0x00}};
enum { S4_WANTED = sizeof S4_WANT / sizeof S4_WANT[0] };

// S10's song: A (channel 1, key 10, D 1), B (2, 20, D 5), C (3, 30, D 5) at tick 0, D (4, 40, D 4)
// at tick 1, the end at 6.
static bool s10_song(Song *out)
{
    return song_of(EV(0x90, 0x0A, 0x40, 0x01, 0x91, 0x14, 0x40, 0x05, 0x92, 0x1E, 0x40, 0x05, 0x01,
                      0x93, 0x28, 0x40, 0x04, 0x05, 0xFF, 0x2F, 0x00),
                   out);
}

// ---------------------------------------------------------------------------------------- seq

UTEST(seq, S1_a_seq_of_zeros)
{
    EXPECT_EQ((int)SEQ_STOPPED, 0);
    EXPECT_EQ((int)SEQ_PLAYING, 1);
    EXPECT_EQ((int)SEQ_DONE, 2);
    Seq q;
    memset(&q, 0, sizeof q); // synth and evnt NULL: a read of either would crash
    EXPECT_EQ(STATUS(q), SEQ_STOPPED);
    seq_service(&q);
    EXPECT_EQ(seq_stop(&q), -1);
    EXPECT_EQ(STATUS(q), SEQ_STOPPED);
}

UTEST(seq, S2_the_start_sets_every_field)
{
    Song song;
    ASSERT_TRUE(s4_song(&song));
    Recorder r;
    rec_init(&r);
    Seq q;
    memset(&q, 0xA5, sizeof q);
    rec_play(&r, &q, &song.s);
    EXPECT_EQ(STATUS(q), SEQ_PLAYING);
    EXPECT_EQ(r.n, 0);
    // It plays as from a fresh Seq: no slot, count or position of the A5h bytes left.
    EXPECT_EQ(rec_run_done(&r, &q, 10), 5);
    EXPECT_TRUE(synth_is(&r, S4_WANT, S4_WANTED));
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

UTEST(seq, S3_the_end_at_tick_0)
{
    Song song;
    ASSERT_TRUE(song_of(EV(0xFF, 0x2F, 0x00), &song));
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    rec_run(&r, &q, 1);
    EXPECT_EQ(STATUS(q), SEQ_DONE);
    int tick = -1;
    SeqStatus status = SEQ_STOPPED;
    EXPECT_EQ(ends(&r, &tick, &status), 1);
    EXPECT_EQ(tick, 0);
    EXPECT_EQ(r.n, 1);
    rec_run(&r, &q, 1);
    EXPECT_EQ(r.n, 1);
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

UTEST(seq, S4_a_tick_s_events_in_order)
{
    Song song;
    ASSERT_TRUE(s4_song(&song));
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    rec_run(&r, &q, 1);
    EXPECT_TRUE(synth_is(&r, S4_WANT, 3));
    rec_run(&r, &q, 2);
    EXPECT_TRUE(synth_is(&r, S4_WANT, 3));
    rec_run(&r, &q, 1);
    EXPECT_EQ(STATUS(q), SEQ_PLAYING);
    EXPECT_TRUE(synth_is(&r, S4_WANT, S4_WANTED));
    rec_run(&r, &q, 1);
    EXPECT_EQ(STATUS(q), SEQ_DONE);
    EXPECT_TRUE(synth_is(&r, S4_WANT, S4_WANTED));
    int tick = -1;
    SeqStatus status = SEQ_STOPPED;
    EXPECT_EQ(ends(&r, &tick, &status), 1);
    EXPECT_EQ(tick, 4);
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

UTEST(seq, S5_an_interval_first)
{
    static const int intervals[] = {1, 2, 0x7F, 3};
    for (size_t i = 0; i < sizeof intervals / sizeof intervals[0]; i++) {
        int t = intervals[i];
        Buf b = {0};
        ev_wait(&b, t);
        ev_note(&b, 0x90, 0x3C, 0x40, 1);
        ev_wait(&b, 1);
        ev_end(&b);
        Song song;
        ASSERT_TRUE(song_buf(&b, &song));
        Recorder r;
        rec_init(&r);
        Seq q;
        rec_play(&r, &q, &song.s);
        rec_run(&r, &q, t);
        EXPECT_EQ(r.n, 0);
        rec_run(&r, &q, 1);
        Want w = {t, 0x90, 0x3C, 0x40};
        EXPECT_TRUE(synth_is(&r, &w, 1));
        CHECK(r);
        rec_free(&r);
        free(song.data);
    }
}

UTEST(seq, S6_intervals_add_up)
{
    Song song;
    ASSERT_TRUE(
        song_of(EV(0x7F, 0x7F, 0x05, 0x90, 0x3C, 0x40, 0x01, 0x01, 0xFF, 0x2F, 0x00), &song));
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    rec_run(&r, &q, 259);
    EXPECT_EQ(r.n, 0);
    rec_run(&r, &q, 1);
    EXPECT_TRUE(synth_is(&r, WANT({259, 0x90, 0x3C, 0x40})));
    CHECK(r);
    rec_free(&r);
    free(song.data);

    ASSERT_TRUE(song_of(
        EV(0x7F, 0x90, 0x3C, 0x40, 0x01, 0x05, 0x91, 0x3E, 0x40, 0x01, 0x01, 0xFF, 0x2F, 0x00),
        &song));
    rec_init(&r);
    rec_play(&r, &q, &song.s);
    EXPECT_EQ(rec_run_done(&r, &q, 200), 134);
    EXPECT_TRUE(synth_is(&r, WANT({127, 0x90, 0x3C, 0x40}, {128, 0x80, 0x3C, 0x00},
                                  {132, 0x91, 0x3E, 0x40}, {133, 0x81, 0x3E, 0x00})));
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

// A note at tick 0 with the duration's bytes dur, then after bytes, an interval of to_end, the end:
// played to its end, the synth's entries are want's.
static bool duration_row(const uint8_t *dur, size_t n, const uint8_t *after, size_t after_n,
                         int to_end, const Want *want, int wanted)
{
    Buf b = {0};
    put(&b, EV(0x90, 0x3C, 0x40));
    put(&b, dur, n);
    put(&b, after, after_n);
    ev_wait(&b, to_end);
    ev_end(&b);
    Song song;
    if (!song_buf(&b, &song)) {
        fprintf(stderr, "the song was refused\n");
        return false;
    }
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    int ran = rec_run_done(&r, &q, to_end + 10);
    bool ok = ran == to_end + 1 && synth_is(&r, want, wanted) && pairs_ok(&r) && r.forbidden == 0;
    rec_free(&r);
    free(song.data);
    return ok;
}

UTEST(seq, S7_durations)
{
    static const uint8_t none[] = {0};
    EXPECT_TRUE(
        duration_row(EV(0x01), none, 0, 2, WANT({0, 0x90, 0x3C, 0x40}, {1, 0x80, 0x3C, 0x00})));
    EXPECT_TRUE(
        duration_row(EV(0x02), none, 0, 3, WANT({0, 0x90, 0x3C, 0x40}, {2, 0x80, 0x3C, 0x00})));
    EXPECT_TRUE(duration_row(EV(0x81, 0x00), none, 0, 129,
                             WANT({0, 0x90, 0x3C, 0x40}, {128, 0x80, 0x3C, 0x00})));
    EXPECT_TRUE(duration_row(EV(0x81, 0x80, 0x00), none, 0, 16385,
                             WANT({0, 0x90, 0x3C, 0x40}, {16384, 0x80, 0x3C, 0x00})));
    // Four bytes, all consumed: C7 07 follows as the next event.
    EXPECT_TRUE(
        duration_row(EV(0x80, 0x80, 0x80, 0x01), EV(0xC7, 0x07), 2,
                     WANT({0, 0x90, 0x3C, 0x40}, {0, 0xC7, 0x07, 0x00}, {1, 0x80, 0x3C, 0x00})));
}

UTEST(seq, S8_a_note_off_before_the_tick_s_events)
{
    Song song;
    ASSERT_TRUE(song_of(
        EV(0x90, 0x3C, 0x40, 0x02, 0x02, 0x91, 0x3E, 0x40, 0x01, 0x01, 0xFF, 0x2F, 0x00), &song));
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    EXPECT_EQ(rec_run_done(&r, &q, 10), 4);
    EXPECT_TRUE(synth_is(&r, WANT({0, 0x90, 0x3C, 0x40}, {2, 0x80, 0x3C, 0x00},
                                  {2, 0x91, 0x3E, 0x40}, {3, 0x81, 0x3E, 0x00})));
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

UTEST(seq, S9_channels)
{
    Song song;
    ASSERT_TRUE(song_of(EV(0x90, 0x30, 0x40, 0x01, 0x99, 0x31, 0x41, 0x01, 0x9F, 0x32, 0x42, 0x01,
                           0xBF, 0x01, 0x7F, 0xCF, 0x7F, 0xC0, 0x00, 0x01, 0xFF, 0x2F, 0x00),
                        &song));
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    EXPECT_EQ(rec_run_done(&r, &q, 10), 2);
    EXPECT_TRUE(
        synth_is(&r, WANT({0, 0x90, 0x30, 0x40}, {0, 0x99, 0x31, 0x41}, {0, 0x9F, 0x32, 0x42},
                          {0, 0xBF, 0x01, 0x7F}, {0, 0xCF, 0x7F, 0x00}, {0, 0xC0, 0x00, 0x00},
                          {1, 0x80, 0x30, 0x00}, {1, 0x89, 0x31, 0x00}, {1, 0x8F, 0x32, 0x00})));
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

UTEST(seq, S10_the_lowest_free_slot)
{
    Song song;
    ASSERT_TRUE(s10_song(&song));
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    EXPECT_EQ(rec_run_done(&r, &q, 20), 7);
    EXPECT_TRUE(
        synth_is(&r, WANT({0, 0x90, 0x0A, 0x40}, {0, 0x91, 0x14, 0x40}, {0, 0x92, 0x1E, 0x40},
                          {1, 0x80, 0x0A, 0x00}, {1, 0x93, 0x28, 0x40}, {5, 0x83, 0x28, 0x00},
                          {5, 0x81, 0x14, 0x00}, {5, 0x82, 0x1E, 0x00})));
    int tick = -1;
    SeqStatus status = SEQ_STOPPED;
    EXPECT_EQ(ends(&r, &tick, &status), 1);
    EXPECT_EQ(tick, 6);
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

UTEST(seq, S11_the_stop_in_slot_order)
{
    Song song;
    ASSERT_TRUE(s10_song(&song));
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    rec_run(&r, &q, 3);
    EXPECT_EQ(rec_stop(&r, &q), 3);
    EXPECT_EQ(STATUS(q), SEQ_STOPPED);
    rec_run(&r, &q, 5);
    EXPECT_TRUE(
        synth_is(&r, WANT({0, 0x90, 0x0A, 0x40}, {0, 0x91, 0x14, 0x40}, {0, 0x92, 0x1E, 0x40},
                          {1, 0x80, 0x0A, 0x00}, {1, 0x93, 0x28, 0x40}, {3, 0x83, 0x28, 0x00},
                          {3, 0x81, 0x14, 0x00}, {3, 0x82, 0x1E, 0x00})));
    EXPECT_EQ(count_kind(&r, REC_END), 0);
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

// EVNT hand-built in an exact block, notes notes at tick 0 (key i, channel i mod 16, velocity 40h,
// duration 3; key 5 of duration 1 when key5_short), then the bytes tail; its XmiSong by hand.
static uint8_t *many_notes(int notes, bool key5_short, const uint8_t *tail, size_t tail_n,
                           XmiSong *s)
{
    Buf b = {0};
    for (int i = 0; i < notes; i++) {
        ev_note(&b, 0x90 | i % 16, i, 0x40, (uint32_t)(key5_short ? (i == 5 ? 1 : 9) : 3));
    }
    put(&b, tail, tail_n);
    uint8_t *block = xmalloc(b.n);
    memcpy(block, b.p, b.n);
    *s = (XmiSong){block, b.n, NULL, 0, 0, 0};
    free(b.p);
    return block;
}

UTEST(seq, S12_no_free_slot)
{
    XmiSong s;
    uint8_t *block = many_notes(33, false, EV(0x03, 0xFF, 0x2F, 0x00), &s);
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &s);
    EXPECT_EQ(rec_run_done(&r, &q, 10), 4);
    Want want[64];
    for (int i = 0; i < 32; i++) {
        want[i] = (Want){0, (uint8_t)(0x90 | i % 16), (uint8_t)i, 0x40};
        want[32 + i] = (Want){3, (uint8_t)(0x80 | i % 16), (uint8_t)i, 0x00};
    }
    EXPECT_TRUE(synth_is(&r, want, 64));
    int tick = -1;
    SeqStatus status = SEQ_STOPPED;
    EXPECT_EQ(ends(&r, &tick, &status), 1);
    EXPECT_EQ(tick, 3);
    EXPECT_EQ((int)r.rec[r.n - 1].kind, (int)REC_END);
    CHECK(r);
    rec_free(&r);
    free(block);
}

UTEST(seq, S13_a_freed_slot_taken_again)
{
    XmiSong s;
    uint8_t *block =
        many_notes(32, true, EV(0x01, 0x90, 0x64, 0x40, 0x09, 0x01, 0xFF, 0x2F, 0x00), &s);
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &s);
    rec_run(&r, &q, 2);
    EXPECT_EQ(rec_stop(&r, &q), 2);
    Want want[32 + 2 + 32];
    for (int i = 0; i < 32; i++) {
        want[i] = (Want){0, (uint8_t)(0x90 | i % 16), (uint8_t)i, 0x40};
        want[34 + i] = (Want){2, (uint8_t)(0x80 | i % 16), (uint8_t)i, 0x00};
    }
    want[32] = (Want){1, 0x85, 5, 0x00};
    want[33] = (Want){1, 0x90, 100, 0x40};
    want[34 + 5] = (Want){2, 0x80, 100, 0x00};
    EXPECT_TRUE(synth_is(&r, want, 66));
    CHECK(r);
    rec_free(&r);
    free(block);
}

UTEST(seq, S14_metas_skipped)
{
    Buf b = {0};
    put(&b, EV(0xFF, 0x51, 0x03, 0x0B, 0x71, 0xB0));
    put(&b, EV(0xFF, 0x58, 0x04, 0x04, 0x02, 0x18, 0x08));
    put(&b, EV(0xFF, 0x21, 0x01, 0x00));
    put(&b, EV(0xFF, 0x2E, 0x00));
    put(&b, EV(0xFF, 0x30, 0x00));
    put(&b, EV(0xFF, 0x01, 0x81, 0x00));
    for (int i = 0; i < 128; i++) {
        uint8_t byte = (uint8_t)(i * 2 + 1); // half of them 80h or more
        put(&b, &byte, 1);
    }
    put(&b, EV(0x05));
    ev_note(&b, 0x90, 0x3C, 0x40, 1);
    ev_end(&b);
    Song song;
    ASSERT_TRUE(song_buf(&b, &song));
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    EXPECT_EQ(rec_run_done(&r, &q, 20), 6);
    EXPECT_TRUE(synth_is(&r, WANT({5, 0x90, 0x3C, 0x40})));
    int tick = -1;
    SeqStatus status = SEQ_STOPPED;
    EXPECT_EQ(ends(&r, &tick, &status), 1);
    EXPECT_EQ(tick, 5);
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

UTEST(seq, S15_nothing_after_the_end)
{
    Song songs[2];
    ASSERT_TRUE(song_of(EV(0xFF, 0x2F, 0x00, 0x90, 0x3C, 0x40, 0x01), &songs[0]));
    if (!song_of(EV(0xFF, 0x2F, 0x01, 0x7F), &songs[1])) {
        free(songs[0].data);
        ASSERT_TRUE(false);
    }
    for (int i = 0; i < 2; i++) {
        Recorder r;
        rec_init(&r);
        Seq q;
        rec_play(&r, &q, &songs[i].s);
        rec_run(&r, &q, 1);
        EXPECT_EQ(STATUS(q), SEQ_DONE);
        rec_run(&r, &q, 3);
        EXPECT_EQ(count_kind(&r, REC_SYNTH), 0);
        int tick = -1;
        SeqStatus status = SEQ_STOPPED;
        EXPECT_EQ(ends(&r, &tick, &status), 1);
        EXPECT_EQ(tick, 0);
        CHECK(r);
        rec_free(&r);
        free(songs[i].data);
    }
}

UTEST(seq, S16_done_with_a_note_queued)
{
    Song song;
    ASSERT_TRUE(song_of(EV(0x90, 0x3C, 0x40, 0x03, 0x02, 0xFF, 0x2F, 0x00), &song));
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    rec_run(&r, &q, 2);
    EXPECT_EQ(STATUS(q), SEQ_PLAYING);
    rec_run(&r, &q, 1);
    EXPECT_EQ(STATUS(q), SEQ_DONE);
    rec_run(&r, &q, 10);
    EXPECT_EQ(rec_stop(&r, &q), -1);
    EXPECT_EQ(STATUS(q), SEQ_DONE);
    EXPECT_TRUE(synth_is(&r, WANT({0, 0x90, 0x3C, 0x40})));
    CHECK(r);
    rec_free(&r);
    free(song.data);

    // With D 2 the Note Off comes in the done service, before the end.
    ASSERT_TRUE(song_of(EV(0x90, 0x3C, 0x40, 0x02, 0x02, 0xFF, 0x2F, 0x00), &song));
    rec_init(&r);
    rec_play(&r, &q, &song.s);
    EXPECT_EQ(rec_run_done(&r, &q, 10), 3);
    EXPECT_TRUE(synth_is(&r, WANT({0, 0x90, 0x3C, 0x40}, {2, 0x80, 0x3C, 0x00})));
    ASSERT_GT(r.n, 0);
    EXPECT_EQ((int)r.rec[r.n - 1].kind, (int)REC_END);
    EXPECT_EQ(r.rec[r.n - 1].tick, 2);
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

UTEST(seq, S17_velocity_0)
{
    Song song;
    ASSERT_TRUE(song_of(EV(0x90, 0x3C, 0x00, 0x02, 0x02, 0xFF, 0x2F, 0x00), &song));
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &song.s);
    EXPECT_EQ(rec_run_done(&r, &q, 10), 3);
    EXPECT_TRUE(synth_is(&r, WANT({0, 0x90, 0x3C, 0x00}, {2, 0x80, 0x3C, 0x00})));
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

UTEST(seq, S18_stops)
{
    Song song;
    ASSERT_TRUE(song_of(EV(0x90, 0x3C, 0x40, 0x02, 0x05, 0xFF, 0x2F, 0x00), &song));
    Recorder r;
    rec_init(&r);
    Seq q;
    // At once: tick 0, nothing.
    rec_play(&r, &q, &song.s);
    EXPECT_EQ(rec_stop(&r, &q), 0);
    EXPECT_EQ(STATUS(q), SEQ_STOPPED);
    EXPECT_EQ(r.n, 0);
    // After 2 services: the queued note's Note Off at tick 2.
    rec_play(&r, &q, &song.s);
    rec_run(&r, &q, 2);
    EXPECT_EQ(rec_stop(&r, &q), 2);
    EXPECT_TRUE(synth_is(&r, WANT({0, 0x90, 0x3C, 0x40}, {2, 0x80, 0x3C, 0x00})));
    // After 3: step 1 sent it at tick 2, the stop nothing.
    r.n = 0;
    rec_play(&r, &q, &song.s);
    rec_run(&r, &q, 3);
    EXPECT_EQ(rec_stop(&r, &q), 3);
    EXPECT_TRUE(synth_is(&r, WANT({0, 0x90, 0x3C, 0x40}, {2, 0x80, 0x3C, 0x00})));
    // A second stop and later services: nothing.
    EXPECT_EQ(rec_stop(&r, &q), -1);
    rec_run(&r, &q, 3);
    EXPECT_EQ(STATUS(q), SEQ_STOPPED);
    EXPECT_TRUE(synth_is(&r, WANT({0, 0x90, 0x3C, 0x40}, {2, 0x80, 0x3C, 0x00})));
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

UTEST(seq, S19_a_start_over_a_playing_song)
{
    Song first;
    Song second;
    ASSERT_TRUE(s10_song(&first));
    if (!s4_song(&second)) {
        free(first.data);
        ASSERT_TRUE(false);
    }
    Recorder r;
    rec_init(&r);
    Seq q;
    rec_play(&r, &q, &first.s);
    rec_run(&r, &q, 2);
    EXPECT_EQ(count_kind(&r, REC_SYNTH), 5);
    r.n = 0;
    rec_play(&r, &q, &second.s);
    EXPECT_EQ(r.n, 0);
    EXPECT_EQ(STATUS(q), SEQ_PLAYING);
    rec_run(&r, &q, 2);
    EXPECT_EQ(rec_stop(&r, &q), 2);
    EXPECT_TRUE(synth_is(&r, WANT({0, 0x90, 0x3C, 0x40}, {0, 0xC0, 0x05, 0x00},
                                  {0, 0xB1, 0x01, 0x40}, {2, 0x80, 0x3C, 0x00})));
    CHECK(r);
    rec_free(&r);
    free(first.data);
    free(second.data);
}

UTEST(seq, S20_observers)
{
    Song song;
    ASSERT_TRUE(s4_song(&song));
    Recorder r;
    Seq q;
    int tick = -1;
    SeqStatus status = SEQ_STOPPED;

    // (a) None.
    rec_init(&r);
    rec_start(&r, &q, &song.s, NULL);
    EXPECT_EQ(rec_run_done(&r, &q, 10), 5);
    EXPECT_TRUE(synth_is(&r, S4_WANT, S4_WANTED));
    EXPECT_EQ(r.n, S4_WANTED);
    EXPECT_EQ(r.forbidden, 0);
    rec_free(&r);

    // (b) Its event alone.
    rec_init(&r);
    SeqObserver o = {obs_event, NULL, &r};
    rec_start(&r, &q, &song.s, &o);
    EXPECT_EQ(rec_run_done(&r, &q, 10), 5);
    EXPECT_TRUE(synth_is(&r, S4_WANT, S4_WANTED));
    EXPECT_EQ(count_kind(&r, REC_EVENT), S4_WANTED);
    EXPECT_EQ(count_kind(&r, REC_END), 0);
    CHECK(r);
    rec_free(&r);

    // (c) Its end alone.
    rec_init(&r);
    o = (SeqObserver){NULL, obs_end, &r};
    rec_start(&r, &q, &song.s, &o);
    EXPECT_EQ(rec_run_done(&r, &q, 10), 5);
    EXPECT_TRUE(synth_is(&r, S4_WANT, S4_WANTED));
    EXPECT_EQ(count_kind(&r, REC_EVENT), 0);
    EXPECT_EQ(ends(&r, &tick, &status), 1);
    EXPECT_EQ(tick, 4);
    EXPECT_EQ(r.forbidden, 0);
    rec_free(&r);

    // (d) A full one, the caller's struct changed after the start: the copy is used.
    rec_init(&r);
    Recorder other;
    rec_init(&other);
    o = rec_observer(&r);
    rec_start(&r, &q, &song.s, &o);
    o = rec_observer(&other);
    EXPECT_EQ(rec_run_done(&r, &q, 10), 5);
    EXPECT_TRUE(synth_is(&r, S4_WANT, S4_WANTED));
    EXPECT_EQ(count_kind(&r, REC_EVENT), S4_WANTED);
    EXPECT_EQ(ends(&r, &tick, &status), 1);
    EXPECT_EQ(tick, 4);
    EXPECT_EQ((int)status, SEQ_DONE);
    EXPECT_EQ(other.n, 0);
    CHECK(r);
    rec_free(&r);
    free(song.data);
}

// ----------------------------------------------------------------------------------- seq_dump

// SD-1's pins, measured at plan time (CP_371 §1): per song its end tick, the events sent (Note Offs
// with them), the Bn sent and the Note Ons on channel 10.
static const struct {
    const char *file;
    int end;
    int sent;
    int bn;
    int ch10;
} PINS[] = {
    {"ST1_GR1.XMI", 10824, 1645, 0, 0},     {"ST2_GR1.XMI", 10799, 1237, 0, 84},
    {"ST3_GR1.XMI", 7253, 4640, 2916, 120}, {"ST4_GR1.XMI", 9855, 2540, 1736, 21},
    {"ST5_GR1.XMI", 3063, 464, 0, 0},       {"ST6_GR1.XMI", 5759, 369, 0, 0},
    {"ST7_GR1.XMI", 552, 76, 0, 0},         {"ST8_GR1.XMI", 433, 33, 0, 0},
    {"ST9_GR1.XMI", 10839, 2454, 0, 416},
};
enum { PINNED = sizeof PINS / sizeof PINS[0] };

static int cmp_want(const void *a, const void *b)
{
    const Want *x = a;
    const Want *y = b;
    if (x->tick != y->tick) {
        return x->tick < y->tick ? -1 : 1;
    }
    if (x->status != y->status) {
        return x->status < y->status ? -1 : 1;
    }
    return (x->data1 > y->data1) - (x->data1 < y->data1);
}

// The synth's entries against the dump, tick by tick: first the Note Offs, equal as a set to those
// of the notes ending at that tick (offs, sorted), then the tick's events in file order (ev). false
// with a message at the first difference or an expected tick never sent.
static bool ticks_match(const Recorder *r, const Want *ev, int n_ev, const Want *offs, int n_offs)
{
    Want *got = xmalloc((size_t)r->n * sizeof *got + 1);
    int n = 0;
    for (int i = 0; i < r->n; i++) {
        const Rec *x = &r->rec[i];
        if (x->kind == REC_SYNTH) {
            got[n++] = (Want){x->service - 1, x->ev.status, x->ev.data1, x->ev.data2};
        }
    }
    int ei = 0;
    int oi = 0;
    bool ok = true;
    for (int i = 0; i < n && ok;) {
        int t = got[i].tick;
        int j = i;
        while (j < n && got[j].tick == t && (got[j].status & 0xF0) == 0x80) {
            j++;
        }
        qsort(got + i, (size_t)(j - i), sizeof *got, cmp_want);
        for (; i < j && ok; i++, oi++) {
            ok = oi < n_offs && cmp_want(&got[i], &offs[oi]) == 0 && got[i].data2 == 0;
        }
        ok = ok && (oi == n_offs || offs[oi].tick > t);
        for (; i < n && got[i].tick == t && ok; i++, ei++) {
            ok = ei < n_ev && ev[ei].tick == t && got[i].status == ev[ei].status &&
                 got[i].data1 == ev[ei].data1 && got[i].data2 == ev[ei].data2;
        }
        ok = ok && (ei == n_ev || ev[ei].tick > t);
        if (!ok) {
            fprintf(stderr, "tick %d differs from the dump\n", t);
        }
    }
    if (ok && (ei != n_ev || oi != n_offs)) {
        fprintf(stderr, "%d of %d events and %d of %d Note Offs sent\n", ei, n_ev, oi, n_offs);
        ok = false;
    }
    free(got);
    return ok;
}

// One song played to its end against its dump lines and the index's n.
static void check_song(int *utest_result, const char *file, const Dump *lines, const uint8_t *data,
                       size_t size, int index_n)
{
    XmiSong s;
    EXPECT_TRUE(xmi_parse(data, size, &s));
    Want *ev = xmalloc((size_t)lines->n * sizeof *ev + 1);
    Want *offs = xmalloc((size_t)lines->n * sizeof *offs + 1);
    int n_ev = 0;
    int n_offs = 0;
    int end = -1;
    int dump_ends = 0;
    for (int k = 0; k < lines->n; k++) {
        const DumpLine *l = &lines->line[k];
        if (strcmp(l->f[0], "end") == 0 && l->n == 2) {
            end = atoi(l->f[1]);
            dump_ends++;
        } else if (strcmp(l->f[0], "event") == 0) {
            EXPECT_EQ(l->n, 6);
            if (l->n != 6) {
                continue;
            }
            int tick = atoi(l->f[1]);
            int status = atoi(l->f[2]);
            ev[n_ev++] =
                (Want){tick, (uint8_t)status, (uint8_t)atoi(l->f[3]), (uint8_t)atoi(l->f[4])};
            if ((status & 0xF0) == 0x90) {
                offs[n_offs++] = (Want){tick + atoi(l->f[5]), (uint8_t)(0x80 | (status & 0x0F)),
                                        (uint8_t)atoi(l->f[3]), 0};
            }
        }
    }
    qsort(offs, (size_t)n_offs, sizeof *offs, cmp_want);
    EXPECT_EQ(dump_ends, 1);
    EXPECT_EQ(n_ev, index_n);
    EXPECT_GT(n_offs, 0);
    if (n_offs > 0) {
        EXPECT_LE(offs[n_offs - 1].tick, end); // no note ends after E (the dump's own check)
    }
    if (s.evnt != NULL && end >= 0) {
        Recorder r;
        rec_init(&r);
        Seq q;
        rec_play(&r, &q, &s);
        rec_run(&r, &q, end);
        EXPECT_EQ(STATUS(q), SEQ_PLAYING);
        rec_run(&r, &q, 1);
        EXPECT_EQ(STATUS(q), SEQ_DONE);
        int before = r.n;
        rec_run(&r, &q, 9);
        EXPECT_EQ(r.n, before);
        EXPECT_TRUE(ticks_match(&r, ev, n_ev, offs, n_offs));
        int tick = -1;
        SeqStatus status = SEQ_STOPPED;
        EXPECT_EQ(ends(&r, &tick, &status), 1);
        EXPECT_EQ(tick, end);
        CHECK(r);
        int sent = count_kind(&r, REC_SYNTH);
        int bn = 0;
        int ch10 = 0;
        for (int i = 0; i < r.n; i++) {
            const Rec *x = &r.rec[i];
            bn += x->kind == REC_SYNTH && (x->ev.status & 0xF0) == 0xB0;
            ch10 += x->kind == REC_SYNTH && x->ev.status == 0x99;
        }
        EXPECT_EQ(sent, n_ev + n_offs);
        int pin = 0;
        while (pin < PINNED && strcmp(PINS[pin].file, file) != 0) {
            pin++;
        }
        EXPECT_LT(pin, PINNED);
        if (pin < PINNED) {
            EXPECT_EQ(end, PINS[pin].end);
            EXPECT_EQ(sent, PINS[pin].sent);
            EXPECT_EQ(bn, PINS[pin].bn);
            EXPECT_EQ(ch10, PINS[pin].ch10);
        }
        rec_free(&r);
    }
    free(ev);
    free(offs);
}

UTEST(seq_dump, SD_1_every_song)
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
            check_song(utest_result, entry->f[0], &lines, data, size, atoi(entry->f[2]));
        }
        free(data);
        dump_free(&lines);
    }
    EXPECT_EQ(songs, 9);
    dump_free(&index);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
