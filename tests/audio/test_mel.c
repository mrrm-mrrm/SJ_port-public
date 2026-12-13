// [DR-1.0.1 #374] audio.mel (TA-1.0.1.12 §4.2, §4.7, §4.10, §8, AD-3, AD-10, AD-11, AD-16; GD-1.0.1
// RL-1, RL-4, RL-14, RL-22; coding plan CP_374 §4, D-14): Mel's six calls, its states and their
// life, audio_stop, audio_reset, audio_sync and the call hook (SJ_decomp docs/platform/sound.md
// "Music (XMIDI)", "Digital sound effects (VOC)"; docs/platform/mel.md "Engine start-up:
// lib_init"). It replaces #27's audio.mel_stubs.
//
// Every case starts host headless, Mel down (audio_reset), the mixer fresh (mixer_test_reset) and
// no hook, writes its files into its own scratch folder with audio_test.h's writers (test data, not
// game data: REQ-1.0.1 NFR-7) before it makes that folder the installation (the index is read
// there), and leaves Mel down. The built set: STDPATCH.AD with {patch, bank} {0, 0} and {1, 0};
// songs 0 (end tick 2), 1 (4), 2 (2,400) and 19 (2), each listing both timbres; ST0_GR1.XMI,
// ST21_GR1.XMI and 41.VOC of 16 junk bytes, so a read of one is a fatal; no ST10_GR1.XMI and no
// 9.VOC; samples at 8,000 Hz: 0.VOC 100 x C0h, 1.VOC 8,000 x FFh, 40.VOC 100 x FFh, 12.VOC 23,967 x
// 00h (24,000 bytes), 13.VOC 23,968 x FFh (24,001). An effect is read by the case's own
// mixer_render of 64 frames, since no fill runs in virtual time: with no song in that start a value
// b gives ((b - 128) x 256) x 121 / 256 on both sides (FFh 15,367, C0h 7,744, 00h -15,488).
//
// Virtual time is one-way per process, so the suites run as their own CTests, the real-time ones
// first in file order: mel_silent (a headless host in real time: Mel down or silent), mel_device
// (real time with host_test_allow_audio on SDL's dummy device; its last case enters virtual time),
// mel (virtual time: times are port ns from the case's host_use_virtual_time with Mel started at
// 0, and a song of end tick E is done at service E + 1, which falls at ceil((E + 1) x 25,000,000 /
// 3) ns), mel_install (the installation SJPORT_GAME_DIR names against the sound files' oracle,
// tools.fmt_sound_dump; skipped without it) and mel_log (debug builds: the skip lines on stderr).
// Built a second time with AUDIO_MEL_EXITS as test_audio_mel_exits, whose mel_exit cases end the
// process in TA-1.0.1.12 AD-10's fatal; CTest runs each through tests/app/expect_exit.cmake and
// matches its stderr. main refuses to run without SDL's dummy video driver, which keeps a fatal's
// box on stderr.
//
// [DR-1.0.1 #377] music.tsv's rows (TA-1.0.1.12 §4.8, AD-13; coding plan CP_377 §4 rows MR-1 to
// MR-9, D-9): a case opens a trace session in SCRATCH/<leaf>_out, runs, finishes the session and
// compares music.tsv whole before any ASSERT can return, then brings Mel down unless the case says
// otherwise. Song 3 (ST4_GR1.XMI, TIMB {0, 0}) is written by audio_test_write_xmi with EVNT
// C1 00 | 91 3C 40 0C | 92 40 50 7F | 0A | B1 01 64 | 7F 3F | FF 2F 00: at tick 0 a Program Change
// and two notes (key 60 for 12 ticks in slot 0, key 64 for 127 in slot 1), at tick 10 controller 1,
// end tick 200. In expected rows \t is the tab byte.
//
// [DR-1.0.1 #381] Suite mel_writers (its own CTest, real time, no Mel call) checks audio_test.h's
// writers on their own files: refusals, the layouts the readers accept, a song with no TIMB and
// lengths past 16 MiB (coding plan CP_381 §4).

// getenv, fopen and remove are the C library's; MSVC's CRT asks for their _s forms, which are not
// portable C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "audio/audio.h"
#include "audio/audio_test.h"
#include "audio_internal.h"
#include "engine/content/content.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h" // [DR-1.0.1 #377]
#include "host/host.h"
#include "host/host_test.h"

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
#ifndef FMT_SOUND_OUT
#error "FMT_SOUND_OUT names tools.fmt_sound_dump's folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

#define MS 1000000ULL
#define SEC 1000000000ULL
#define N(x) ((long long)(x))

enum {
    FRAMES = 64,       // the frames a case renders to read the effect
    FF_OUT = 15367,    // FFh through the mix
    C0_OUT = 7744,     // C0h
    ZERO_OUT = -15488, // 00h
    TC_8000 = 131,     // 1,000,000 / (256 - 131) = 8,000 Hz
    PATH_LEN = 1024,
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};
static const uint8_t LIB[2][2] = {{0, 0}, {1, 0}}; // {patch, bank}

// ----------------------------------------------------------------------------------- the helpers

static char g_dir[PATH_LEN];

// SCRATCH/<leaf> made anew; g_dir names it.
static bool folder(const char *leaf)
{
    int n = snprintf(g_dir, sizeof g_dir, "%s/%s", SCRATCH, leaf);
    return n > 0 && (size_t)n < sizeof g_dir && host_remove_tree(g_dir) && host_make_dirs(g_dir);
}

static bool path_of(const char *name, char *path)
{
    int n = snprintf(path, PATH_LEN, "%s/%s", g_dir, name);
    return n > 0 && n < PATH_LEN;
}

// g_dir/name of 16 junk bytes, which no reader accepts.
static bool junk(const char *name)
{
    char path[PATH_LEN];
    return path_of(name, path) && host_save_file(path, "junk junk junk!!", 16);
}

static bool remove_file(const char *name)
{
    char path[PATH_LEN];
    return path_of(name, path) && remove(path) == 0;
}

// The built set (the header) in g_dir, without the installation set.
static bool built_files(void)
{
    return audio_test_write_library(g_dir, LIB, 2) && audio_test_write_song(g_dir, 0, 2, LIB, 2) &&
           audio_test_write_song(g_dir, 1, 4, LIB, 2) &&
           audio_test_write_song(g_dir, 2, 2400, LIB, 2) &&
           audio_test_write_song(g_dir, 19, 2, LIB, 2) && junk("ST0_GR1.XMI") &&
           junk("ST21_GR1.XMI") && junk("41.VOC") &&
           audio_test_write_sample(g_dir, 0, 100, TC_8000, 0xC0) &&
           audio_test_write_sample(g_dir, 1, 8000, TC_8000, 0xFF) &&
           audio_test_write_sample(g_dir, 40, 100, TC_8000, 0xFF) &&
           audio_test_write_sample(g_dir, 12, 23967, TC_8000, 0x00) &&
           audio_test_write_sample(g_dir, 13, 23968, TC_8000, 0xFF);
}

// The host up headless, Mel down with the flag 1, no hook, the mixer as at the process's start.
static bool begin(void)
{
    if (!host_init(true)) {
        return false;
    }
    audio_test_set_call_hook(NULL, NULL);
    audio_reset();
    mixer_test_reset();
    opl_test_set_sink(NULL, NULL);
    return true;
}

// begin, then virtual time from 0.
static bool begin_virtual(void)
{
    if (!begin()) {
        return false;
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
    return true;
}

#ifndef AUDIO_MEL_EXITS

// SCRATCH/<leaf> with the built set, made the installation.
static bool built(const char *leaf)
{
    return folder(leaf) && built_files() && content_set_installation(g_dir);
}

static void at(uint64_t t) { host_advance_to_ns(t); }

static int16_t g_out[2 * FRAMES];

// FRAMES frames of the mixer as a fill would take them; true when every side is v.
static bool frames_are(int v)
{
    mixer_render(NULL, g_out, FRAMES);
    for (int i = 0; i < 2 * FRAMES; i++) {
        if (g_out[i] != v) {
            fprintf(stderr, "frame %d side %d: %d, wanted %d\n", i / 2, i % 2, g_out[i], v);
            return false;
        }
    }
    return true;
}

// The call hook's record: each call, its number and its ctx.
enum { CALLS_MAX = 64 };
typedef struct Seen {
    AudioCall call[CALLS_MAX];
    void *ctx[CALLS_MAX];
    int n;
} Seen;
static Seen g_seen;
static int g_ctx_mark;

static void record(const AudioCall *call, void *ctx)
{
    if (g_seen.n < CALLS_MAX) {
        g_seen.call[g_seen.n] = *call;
        g_seen.ctx[g_seen.n] = ctx;
    }
    g_seen.n++;
}

static void hook_on(void)
{
    memset(&g_seen, 0, sizeof g_seen);
    audio_test_set_call_hook(record, &g_ctx_mark);
}

// The record equals want (n entries), each with the ctx given; false with a message.
static bool seen_is(const AudioCall *want, int n)
{
    if (g_seen.n != n) {
        fprintf(stderr, "the hook saw %d calls, wanted %d\n", g_seen.n, n);
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (g_seen.call[i].kind != want[i].kind || g_seen.call[i].number != want[i].number ||
            g_seen.ctx[i] != &g_ctx_mark) {
            fprintf(stderr, "call %d: kind %d, number %d; wanted kind %d, number %d\n", i,
                    (int)g_seen.call[i].kind, g_seen.call[i].number, (int)want[i].kind,
                    want[i].number);
            return false;
        }
    }
    return true;
}

#define CALL(kind, number) {AUDIO_CALL_##kind, (int16_t)(number)}

// ------------------------------------------------------------- [DR-1.0.1 #377] music.tsv's rows

#define H_MUSIC "run\tkind\tnumber\ttick\tstatus\tdata1\tdata2\n"

static char g_out_dir[PATH_LEN];

// CP_377 D-9: a session writing into SCRATCH/<leaf>_out (made anew), its run 0 begun.
static void session_begin(const char *leaf)
{
    snprintf(g_out_dir, sizeof g_out_dir, "%s/%s_out", SCRATCH, leaf);
    (void)host_remove_tree(g_out_dir);
    (void)host_make_dirs(g_out_dir);
    trace_enable(g_out_dir);
    trace_begin_run("SJ");
}

// The session finished: true when it was written and music.tsv is exactly its header and rows;
// otherwise both are printed.
static bool session_is(const char *rows)
{
    bool finished = trace_finish();
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/music.tsv", g_out_dir);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    static char want[8192];
    int n = snprintf(want, sizeof want, "%s%s", H_MUSIC, rows);
    bool same = finished && data != NULL && n > 0 && (size_t)n < sizeof want && size == (size_t)n &&
                memcmp(data, want, size) == 0;
    if (!same) {
        fprintf(stderr, "%s: finished %d\n--- got\n%.*s--- expected\n%s---\n", path, finished,
                data != NULL ? (int)size : 0, data != NULL ? data : "", want);
    }
    host_free(data);
    return same;
}

// Song 3 (the header) into g_dir.
static bool song_3(void)
{
    static const uint8_t evnt[] = {0xC1, 0x00, 0x91, 0x3C, 0x40, 0x0C, 0x92, 0x40, 0x50, 0x7F,
                                   0x0A, 0xB1, 0x01, 0x64, 0x7F, 0x3F, 0xFF, 0x2F, 0x00};
    return audio_test_write_xmi(g_dir, 3, evnt, sizeof evnt, LIB, 1);
}

// SCRATCH/<leaf> with the built set and song 3, made the installation (after the writes: the index
// is read there).
static bool built3(const char *leaf)
{
    return folder(leaf) && built_files() && song_3() && content_set_installation(g_dir);
}

// Song 3's rows from its play to tick 127, its last Note Off.
#define ROWS_PLAY_3 "0\tplay\t3\t\t\t\t\n"
#define ROWS_3_TICK_0                                                                              \
    "0\tevent\t3\t0\t193\t0\t0\n"                                                                  \
    "0\tevent\t3\t0\t145\t60\t64\n"                                                                \
    "0\tevent\t3\t0\t146\t64\t80\n"
#define ROWS_3_TO_127                                                                              \
    ROWS_PLAY_3 ROWS_3_TICK_0 "0\tevent\t3\t10\t177\t1\t100\n"                                     \
                              "0\tevent\t3\t12\t129\t60\t0\n"                                      \
                              "0\tevent\t3\t127\t130\t64\t0\n"
// Song 3 stopped at tick 5: both notes' Note Offs, lowest slot first, then the stop row.
#define ROWS_3_STOPPED_AT_5                                                                        \
    ROWS_PLAY_3 ROWS_3_TICK_0 "0\tevent\t3\t5\t129\t60\t0\n"                                       \
                              "0\tevent\t3\t5\t130\t64\t0\n"                                       \
                              "0\tstop\t3\t5\t\t\t\n"
// Song 0 (end tick 2) played and run to its end.
#define ROWS_PLAY_0 "0\tplay\t0\t\t\t\t\n"
#define ROWS_0_WHOLE ROWS_PLAY_0 "0\tevent\t0\t0\t192\t0\t0\n0\tend\t0\t2\t\t\t\n"

// The OPL synth's opens, counted by its first write (105h = 01h).
static int g_opens;
static void count_opens(void *ctx, uint16_t reg, uint8_t value)
{
    (void)ctx;
    if (reg == 0x105 && value == 0x01) {
        g_opens++;
    }
}

// Every call of the five and the three others, in a state where none plays (the numbers out of
// range); each of the five reported once by a set hook.
static void every_call(void)
{
    mel_music_play(-1);
    mel_music_play(20);
    mel_music_play(0);
    mel_music_stop();
    mel_sound_play(41, 6000, 6001);
    mel_sound_play(255, 6000, 6001);
    mel_sound_play(1, 6000, 6001);
    (void)mel_music_is_playing();
    audio_stop();
    audio_sync();
}

// ----------------------------------------------------------------------- mel_silent (real time)

// SL-1: Mel down in real time over junk files: nothing is read (no fatal), nothing plays.
UTEST(mel_silent, SL_1_down)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(folder("sl1"));
    ASSERT_TRUE(junk("ST1_GR1.XMI") && junk("STDPATCH.AD") && junk("1.VOC"));
    ASSERT_TRUE(content_set_installation(g_dir));
    ASSERT_FALSE(host_time_is_virtual());
    session_begin("sl1"); // [DR-1.0.1 #377] MR-7
    mel_music_play(0);
    mel_music_stop();
    mel_sound_play(1, 6000, 6001);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    EXPECT_TRUE(frames_are(0));
    audio_reset();
    EXPECT_TRUE(session_is("")); // [DR-1.0.1 #377] MR-7: no row while down
}

// SL-2, SL-3: started on a headless host in real time, Mel is silent (host_audio_open's rule 3),
// and a second start, a shutdown and a start leave it so.
UTEST(mel_silent, SL_2_SL_3_silent)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(folder("sl2"));
    ASSERT_TRUE(junk("ST1_GR1.XMI") && junk("STDPATCH.AD") && junk("1.VOC"));
    ASSERT_TRUE(content_set_installation(g_dir));
    session_begin("sl2"); // [DR-1.0.1 #377] MR-7
    sound_init();
    mel_music_play(0);
    mel_sound_play(1, 6000, 6001);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    EXPECT_TRUE(frames_are(0));
    sound_init();
    sound_shutdown();
    sound_init();
    mel_music_play(0);
    mel_music_stop();
    mel_sound_play(1, 6000, 6001);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    EXPECT_TRUE(frames_are(0));
    audio_reset();
    EXPECT_TRUE(session_is("")); // [DR-1.0.1 #377] MR-7: no row while silent
}

// SL-4: host down, a new start finds host_audio_open's rule 1: silent.
UTEST(mel_silent, SL_4_host_down)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(folder("sl4"));
    ASSERT_TRUE(junk("ST1_GR1.XMI") && junk("STDPATCH.AD") && junk("1.VOC"));
    ASSERT_TRUE(content_set_installation(g_dir));
    session_begin("sl4"); // [DR-1.0.1 #377] MR-7
    host_shutdown();
    audio_reset();
    sound_init();
    mel_music_play(0);
    mel_sound_play(1, 6000, 6001);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    audio_reset();
    EXPECT_TRUE(session_is("")); // [DR-1.0.1 #377] MR-7: no row with the host down
}

// HK-1: the hook through Mel down, silent and with the host down: each of the five calls once, in
// order, with its number and the ctx; mel_music_is_playing, audio_stop, audio_reset and audio_sync
// never.
UTEST(mel_silent, HK_1_hook_in_every_state)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(folder("hk1"));
    ASSERT_TRUE(content_set_installation(g_dir));
    hook_on();
    every_call();
    sound_shutdown();
    sound_init(); // silent
    every_call();
    sound_shutdown();
    host_shutdown();
    audio_reset();
    sound_init(); // host down
    every_call();
    sound_shutdown();
    audio_reset();
    static const AudioCall one[8] = {
        CALL(MUSIC_PLAY, -1), CALL(MUSIC_PLAY, 20),  CALL(MUSIC_PLAY, 0), CALL(MUSIC_STOP, 0),
        CALL(SOUND_PLAY, 41), CALL(SOUND_PLAY, 255), CALL(SOUND_PLAY, 1), CALL(SHUTDOWN, 0)};
    AudioCall want[3 * 8 + 2];
    int n = 0;
    for (int round = 0; round < 3; round++) {
        if (round > 0) {
            want[n++] = (AudioCall)CALL(INIT, 0);
        }
        for (int i = 0; i < 8; i++) {
            want[n++] = one[i];
        }
    }
    EXPECT_TRUE(seen_is(want, n));
    audio_test_set_call_hook(NULL, NULL);
    ASSERT_TRUE(host_init(true));
}

// --------------------------------------------------- mel_device (real time on the dummy device)

// DV-1: with rule 3 in force Mel is silent, and a started Mel does not ask again; the next start
// opens the device: sounding.
UTEST(mel_device, DV_1_silent_until_the_next_start)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(built("dv1"));
    host_test_allow_audio(false);
    sound_init();
    mel_music_play(2);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    host_test_allow_audio(true);
    sound_init();
    mel_music_play(2);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    sound_shutdown();
    sound_init();
    mel_music_play(2);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_reset();
}

// DV-2: a started song's sequencer advances on the device's frames: a song of end tick 24 (25
// services, about 0.21 s) is done within 10 s.
UTEST(mel_device, DV_2_the_fill_runs_the_services)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(folder("dv2"));
    ASSERT_TRUE(built_files() && audio_test_write_song(g_dir, 3, 24, LIB, 2));
    ASSERT_TRUE(content_set_installation(g_dir));
    host_test_allow_audio(true);
    sound_init();
    mel_music_play(3);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    uint64_t deadline = host_time_ns() + 10 * SEC;
    while (mel_music_is_playing() != 0 && host_time_ns() < deadline) {
        host_sleep_until_ns(host_time_ns() + 2 * MS);
    }
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    audio_reset();
}

// DV-3: song 2 (20 s) plays after 300 ms; sound_shutdown ends it at once; mel_music_stop and
// audio_stop stop it.
UTEST(mel_device, DV_3_shutdown_and_stops)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(built("dv3"));
    host_test_allow_audio(true);
    session_begin("dv3"); // [DR-1.0.1 #377] MR-8
    sound_init();
    mel_music_play(2);
    host_sleep_until_ns(host_time_ns() + 300 * MS);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    sound_shutdown();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    sound_init();
    mel_music_play(2);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    mel_music_stop();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_music_play(2);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_stop();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_sound_play(1, 6000, 6001); // [DR-1.0.1 #377] MR-8: an effect in real time
    audio_reset();
    EXPECT_TRUE(session_is("")); // [DR-1.0.1 #377] MR-8: real time writes no row
}

// DV-4 (the suite's last: virtual time is one-way): a song started in real time, then virtual time:
// the first sync only sets t0, and service 2,401 falls at 20,008,333,334 ns. [DR-1.0.1 #377] MR-9:
// song 2, started in real time, writes no row (no event, end or stop); song 0, played then, and a
// sync 25,000,000 ns later write its play, its event and its end.
UTEST(mel_device, DV_4_into_virtual_time)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(built("dv4"));
    host_test_allow_audio(true);
    session_begin("dv4"); // [DR-1.0.1 #377]
    sound_init();
    mel_music_play(2);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    host_use_virtual_time(&clock_1993, NULL, NULL);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(20008333334ULL);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_music_play(0); // [DR-1.0.1 #377] MR-9
    at(20033333334ULL);
    audio_sync();
    EXPECT_TRUE(session_is(ROWS_0_WHOLE)); // [DR-1.0.1 #377]
    audio_reset();
    host_test_allow_audio(false);
}

// ------------------------------------------------------------------------- mel (virtual time)

// HK-2: the hook while Mel sounds, the flag 0 at sound_init and sound_shutdown included; still set
// after audio_reset; nothing after NULL.
UTEST(mel, HK_2_hook_while_sounding)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("hk2"));
    hook_on();
    g_sound_enabled = 0;
    sound_init();
    g_sound_enabled = 1;
    sound_init();
    mel_music_play(0);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    mel_music_stop();
    mel_sound_play(1, 6000, 6001);
    g_sound_enabled = 0;
    sound_shutdown();
    g_sound_enabled = 1;
    audio_stop();
    audio_sync();
    audio_reset();
    mel_music_play(3);
    audio_test_set_call_hook(NULL, NULL);
    sound_init();
    mel_music_play(0);
    static const AudioCall want[7] = {CALL(INIT, 0),       CALL(INIT, 0),       CALL(MUSIC_PLAY, 0),
                                      CALL(MUSIC_STOP, 0), CALL(SOUND_PLAY, 1), CALL(SHUTDOWN, 0),
                                      CALL(MUSIC_PLAY, 3)};
    EXPECT_TRUE(seen_is(want, 7));
    audio_reset();
}

// MP-1, MP-2: song 0 (end tick 2) from 0 is done at service 3, 25,000,000 ns; played again there,
// at service 6.
UTEST(mel, MP_1_MP_2_play_and_restart)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mp1"));
    sound_init();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_music_play(0);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(24999999);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(25000000);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_music_play(0);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(49999999);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(50000000);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    audio_reset();
}

// MP-3: the grid is port time's, not the song's: played at 10,000,000 ns (the play's sync runs
// service 1 first), song 0 is done at service 4, 33,333,334 ns.
UTEST(mel, MP_3_the_grid)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mp3"));
    sound_init();
    at(10000000);
    mel_music_play(0);
    at(33333333);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(33333334);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    audio_reset();
}

// MP-4: mel_music_stop, a second stop, then a play again.
UTEST(mel, MP_4_stop)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mp4"));
    sound_init();
    mel_music_play(2);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    mel_music_stop();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    at(SEC);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_music_stop();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_music_play(2);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_reset();
}

// MP-5: a play replaces a playing song (stop, unload, load, start: AD-16); the old one is not
// resumed.
UTEST(mel, MP_5_a_play_replaces_the_song)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mp5"));
    sound_init();
    mel_music_play(2);
    at(8333334);
    mel_music_play(0);
    at(33333333);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(33333334);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    at(2 * SEC);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    audio_reset();
}

// MP-6: songs 20 and -1 fail the range test (their junk files unread: no fatal); song 9 passes it
// and has no file: the old song stopped first, nothing plays; song 19 plays ST20_GR1.XMI.
UTEST(mel, MP_6_the_range)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mp6"));
    sound_init();
    mel_music_play(2);
    mel_music_play(20);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    mel_music_play(-1);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    mel_music_play(9);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_music_play(19);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(24999999);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(25000000);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    audio_reset();
}

// MP-7: the library is read and the synth opened once per start (AD-3, AD-4): a deleted
// STDPATCH.AD goes unnoticed until the next start reads it.
UTEST(mel, MP_7_the_library_once_per_start)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mp7"));
    g_opens = 0;
    opl_test_set_sink(count_opens, NULL);
    sound_init();
    mel_music_play(0);
    EXPECT_EQ(N(1), N(g_opens));
    ASSERT_TRUE(remove_file("STDPATCH.AD"));
    mel_music_play(1);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    EXPECT_EQ(N(1), N(g_opens));
    sound_shutdown();
    sound_init();
    ASSERT_TRUE(audio_test_write_library(g_dir, LIB, 2));
    ASSERT_TRUE(content_set_installation(g_dir));
    mel_music_play(0);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    EXPECT_EQ(N(2), N(g_opens));
    opl_test_set_sink(NULL, NULL);
    audio_reset();
}

// MP-8: a song whose TIMB lists both of the library's entries, the last one included, plays.
UTEST(mel, MP_8_timb_found)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(folder("mp8"));
    static const uint8_t timb[2][2] = {{1, 0}, {0, 0}};
    ASSERT_TRUE(audio_test_write_library(g_dir, LIB, 2) &&
                audio_test_write_song(g_dir, 4, 2, timb, 2));
    ASSERT_TRUE(content_set_installation(g_dir));
    sound_init();
    mel_music_play(4);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_reset();
}

// MP-9: the flag at sound_init and at sound_shutdown (AD-3); a second shutdown finds Mel down.
UTEST(mel, MP_9_the_flag)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mp9"));
    g_sound_enabled = 0;
    sound_init();
    mel_music_play(0);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    g_sound_enabled = 1;
    sound_init();
    mel_music_play(0);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    g_sound_enabled = 0;
    sound_shutdown();
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    g_sound_enabled = 1;
    sound_shutdown();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    sound_shutdown();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    sound_init();
    mel_music_play(0);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_reset();
}

// MP-10: audio_stop stops the song and cuts the effect, Mel still sounding; with nothing playing it
// changes nothing.
UTEST(mel, MP_10_audio_stop)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mp10"));
    sound_init();
    mel_music_play(2);
    audio_stop();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_music_play(2);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    sound_shutdown();
    sound_init();
    mel_sound_play(1, 6000, 6001);
    EXPECT_TRUE(frames_are(FF_OUT));
    audio_stop();
    EXPECT_TRUE(frames_are(0));
    audio_stop();
    EXPECT_TRUE(frames_are(0));
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_sound_play(40, 6000, 6001);
    EXPECT_TRUE(frames_are(FF_OUT));
    audio_reset();
}

// MP-11: audio_reset: the flag 1 again and Mel down until the next sound_init; the hook stays and
// audio_reset is not reported.
UTEST(mel, MP_11_audio_reset)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mp11"));
    sound_init();
    mel_music_play(2);
    g_sound_enabled = 0;
    hook_on();
    audio_reset();
    EXPECT_EQ(N(1), N(g_sound_enabled));
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_music_play(2);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    sound_init();
    mel_music_play(2);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    static const AudioCall want[3] = {CALL(MUSIC_PLAY, 2), CALL(INIT, 0), CALL(MUSIC_PLAY, 2)};
    EXPECT_TRUE(seen_is(want, 3));
    audio_test_set_call_hook(NULL, NULL);
    audio_reset();
}

// MP-12: virtual time begun again below the last sync only sets t0; the song goes on from there.
UTEST(mel, MP_12_virtual_time_again)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mp12"));
    sound_init();
    mel_music_play(1);
    at(16666667);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    host_use_virtual_time(&clock_1993, NULL, NULL);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(24999999);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    at(25000000);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    audio_reset();
}

// MP-13: sound_init reads no file (AD-3): a junk library is no fatal until a song.
UTEST(mel, MP_13_no_file_at_the_start)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(folder("mp13"));
    ASSERT_TRUE(junk("STDPATCH.AD") && audio_test_write_sample(g_dir, 1, 8000, TC_8000, 0xFF));
    ASSERT_TRUE(content_set_installation(g_dir));
    sound_init();
    mel_sound_play(1, 6000, 6001);
    EXPECT_TRUE(frames_are(FF_OUT));
    sound_shutdown();
    sound_init();
    audio_reset();
}

// SP-1: an effect at Mel's defaults and at (0, 0) alike (volume and pan unread); sound 0.
UTEST(mel, SP_1_effects)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("sp1"));
    sound_init();
    mel_sound_play(1, 6000, 6001);
    EXPECT_TRUE(frames_are(FF_OUT));
    mel_sound_play(1, 0, 0);
    EXPECT_TRUE(frames_are(FF_OUT));
    mel_sound_play(0, 6000, 6001);
    EXPECT_TRUE(frames_are(C0_OUT));
    audio_reset();
}

// SP-2: the cut before the load (AD-8): an absent sample and one of 24,001 bytes leave silence; one
// of 24,000 bytes plays.
UTEST(mel, SP_2_cut_and_size)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("sp2"));
    sound_init();
    mel_sound_play(1, 6000, 6001);
    EXPECT_TRUE(frames_are(FF_OUT));
    mel_sound_play(9, 6000, 6001);
    EXPECT_TRUE(frames_are(0));
    mel_sound_play(1, 6000, 6001);
    EXPECT_TRUE(frames_are(FF_OUT));
    mel_sound_play(13, 6000, 6001);
    EXPECT_TRUE(frames_are(0));
    mel_sound_play(12, 6000, 6001);
    EXPECT_TRUE(frames_are(ZERO_OUT));
    audio_reset();
}

// SP-3: sound 41 fails the range test before any cut (41.VOC unread: no fatal); sound 40 passes.
UTEST(mel, SP_3_the_range)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("sp3"));
    sound_init();
    mel_sound_play(0, 6000, 6001);
    EXPECT_TRUE(frames_are(C0_OUT));
    mel_sound_play(41, 6000, 6001);
    EXPECT_TRUE(frames_are(C0_OUT));
    mel_sound_play(40, 6000, 6001);
    EXPECT_TRUE(frames_are(FF_OUT));
    audio_reset();
}

// DN-1: sound_shutdown ends the song and the effect, and Mel stays down until sound_init.
UTEST(mel, DN_1_down)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("dn1"));
    sound_init();
    mel_music_play(2);
    mel_sound_play(1, 6000, 6001);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    mixer_render(NULL, g_out, FRAMES);
    EXPECT_NE(N(0), N(g_out[2 * FRAMES - 2]));
    sound_shutdown();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    EXPECT_TRUE(frames_are(0));
    mel_music_play(2);
    mel_sound_play(1, 6000, 6001);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    EXPECT_TRUE(frames_are(0));
    audio_reset();
}

// [DR-1.0.1 #381] The OPL synth's register writes, counted.
static int g_writes;
static void count_writes(void *ctx, uint16_t reg, uint8_t value)
{
    (void)ctx;
    (void)reg;
    (void)value;
    g_writes++;
}

// [DR-1.0.1 #381] DN-2: Mel down after a song closes the OPL synth (D-6): given the built library
// itself, a Program Change and a Note On on channel 2 write no register (CP_372 D-10).
UTEST(mel, DN_2_down_closes_the_synth)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("dn2"));
    sound_init();
    mel_music_play(0);
    ASSERT_EQ(N(1), N(mel_music_is_playing()));
    sound_shutdown();
    char path[PATH_LEN];
    ASSERT_TRUE(path_of("STDPATCH.AD", path));
    size_t size = 0;
    void *block = host_load_file(path, &size);
    ASSERT_TRUE(block != NULL);
    GtlLibrary lib;
    EXPECT_TRUE(gtl_parse(block, size, &lib));
    opl_set_library(&lib);
    g_writes = 0;
    opl_test_set_sink(count_writes, NULL);
    MusicSynth *opl = opl_synth();
    static const MidiEvent program = {0xC1, 0, 0};
    static const MidiEvent note = {0x91, 60, 100};
    opl->event(opl, &program);
    opl->event(opl, &note);
    EXPECT_EQ(N(0), N(g_writes));
    opl_test_set_sink(NULL, NULL);
    opl_set_library(NULL);
    host_free(block);
    audio_reset();
}

// ------------------------------------------------------------- [DR-1.0.1 #377] music.tsv's rows

// MR-1: song 0 from 0: its play, its tick-0 event at the sync one ns before its done service, its
// end at that service (25,000,000 ns); played again there, done (no stop row), the same three.
UTEST(mel, MR_1_a_song_to_its_end)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mr1"));
    session_begin("mr1");
    sound_init();
    mel_music_play(0);
    at(24999999);
    audio_sync();
    at(25000000);
    audio_sync();
    mel_music_play(0);
    at(50000000);
    audio_sync();
    EXPECT_TRUE(session_is(ROWS_0_WHOLE ROWS_0_WHOLE));
    audio_reset();
}

// MR-2: song 3's every event in tick order, its Note Offs before a later tick's events, and its end
// at 1,675,000,000 ns; one ns earlier it is playing, and audio_reset's stop has no Note Off left.
UTEST(mel, MR_2_notes_and_the_end)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built3("mr2"));
    session_begin("mr2a");
    sound_init();
    mel_music_play(3);
    at(1675000000);
    audio_sync();
    EXPECT_TRUE(session_is(ROWS_3_TO_127 "0\tend\t3\t200\t\t\t\n"));
    audio_reset();
    ASSERT_TRUE(begin_virtual());
    session_begin("mr2b");
    sound_init();
    mel_music_play(3);
    at(1674999999);
    audio_sync();
    audio_reset();
    EXPECT_TRUE(session_is(ROWS_3_TO_127 "0\tstop\t3\t200\t\t\t\n"));
}

// MR-3: mel_music_stop at 41,666,667 ns (5 services): the two queued notes' Note Offs at tick 5,
// lowest slot first, then the stop row; a second stop writes nothing.
UTEST(mel, MR_3_a_stop)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built3("mr3"));
    session_begin("mr3");
    sound_init();
    mel_music_play(3);
    at(41666667);
    mel_music_stop();
    mel_music_stop();
    at(SEC);
    audio_sync();
    EXPECT_TRUE(session_is(ROWS_3_STOPPED_AT_5));
    audio_reset();
}

// MR-4's start: song 3 from 0 in a session, time at 41,666,667 ns.
static bool mr4_start(const char *leaf)
{
    if (!begin_virtual() || !built3(leaf)) {
        return false;
    }
    session_begin(leaf);
    sound_init();
    mel_music_play(3);
    at(41666667);
    return true;
}

// MR-4: each stopper in its own start writes song 3's stop at tick 5 after its Note Offs, and the
// next play's rows follow it with the new song's number: (a) a play; (b) sound_shutdown; (c)
// audio_stop; (d) audio_reset; (e) a play of a missing song, after two out of range that change
// nothing.
UTEST(mel, MR_4_the_stoppers)
{
    ASSERT_TRUE(mr4_start("mr4a"));
    mel_music_play(0);
    at(66666667);
    audio_sync();
    EXPECT_TRUE(session_is(ROWS_3_STOPPED_AT_5 ROWS_0_WHOLE));
    audio_reset();

    ASSERT_TRUE(mr4_start("mr4b"));
    sound_shutdown();
    mel_music_play(3);
    sound_init();
    mel_music_play(0);
    EXPECT_TRUE(session_is(ROWS_3_STOPPED_AT_5 ROWS_PLAY_0));
    audio_reset();

    ASSERT_TRUE(mr4_start("mr4c"));
    audio_stop();
    mel_music_play(0);
    EXPECT_TRUE(session_is(ROWS_3_STOPPED_AT_5 ROWS_PLAY_0));
    audio_reset();

    ASSERT_TRUE(mr4_start("mr4d"));
    audio_reset();
    EXPECT_TRUE(session_is(ROWS_3_STOPPED_AT_5));

    ASSERT_TRUE(mr4_start("mr4e"));
    mel_music_play(20);
    mel_music_play(-1);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    mel_music_play(9);
    EXPECT_TRUE(session_is(ROWS_3_STOPPED_AT_5));
    audio_reset();
}

// MR-5: a stop at tick 0 writes its row; a stop with nothing playing, of a done song included,
// writes none.
UTEST(mel, MR_5_stop_at_tick_0)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mr5"));
    session_begin("mr5");
    sound_init();
    mel_music_play(0);
    mel_music_stop();
    mel_music_stop();
    mel_music_play(0);
    at(25000000);
    audio_sync();
    mel_music_stop();
    audio_stop();
    mel_music_play(0);
    EXPECT_TRUE(session_is(ROWS_PLAY_0 "0\tstop\t0\t0\t\t\t\n" ROWS_0_WHOLE ROWS_PLAY_0));
    audio_reset();
}

// MR-6: an effect row for each sample started; none for an absent one (9), one of 24,001 bytes
// (13) or one out of range (41).
UTEST(mel, MR_6_effects)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("mr6"));
    session_begin("mr6");
    sound_init();
    mel_sound_play(1, 6000, 6001);
    mel_sound_play(0, 6000, 6001);
    mel_sound_play(9, 6000, 6001);
    mel_sound_play(13, 6000, 6001);
    mel_sound_play(41, 6000, 6001);
    mel_sound_play(12, 6000, 6001);
    EXPECT_TRUE(session_is("0\teffect\t1\t\t\t\t\n"
                           "0\teffect\t0\t\t\t\t\n"
                           "0\teffect\t12\t\t\t\t\n"));
    audio_reset();
}

// ------------------------------------------------------------------ mel_install (the installation)

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the mel_install cases need the installation "  \
                       "and the sound files' oracle (tools.fmt_sound_dump)");                      \
        }                                                                                          \
    } while (0)

// A whole file read with stdio, NUL-terminated (a zeroed block one byte longer); NULL when missing
// or unreadable.
static char *load_text(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    char *data = NULL;
    long n = -1;
    if (fseek(f, 0, SEEK_END) == 0) {
        n = ftell(f);
    }
    if (n >= 0 && fseek(f, 0, SEEK_SET) == 0) {
        data = calloc((size_t)n + 1, 1);
        if (data != NULL && fread(data, 1, (size_t)n, f) != (size_t)n) {
            free(data);
            data = NULL;
        }
    }
    fclose(f);
    if (data != NULL) {
        *size = (size_t)n;
    }
    return data;
}

// The dump of file (<FMT_SOUND_OUT>/<file>.tsv); NULL when missing.
static char *dump_text(const char *file)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s.tsv", FMT_SOUND_OUT, file);
    size_t size = 0;
    return load_text(path, &size);
}

// The integer after "<key>\t" at a line's start in text; -1 when absent.
static long dump_int(const char *text, const char *key)
{
    size_t k = strlen(key);
    for (const char *p = text; p != NULL && *p != '\0';) {
        if (strncmp(p, key, k) == 0 && p[k] == '\t') {
            return strtol(p + k + 1, NULL, 10);
        }
        p = strchr(p, '\n');
        p = p != NULL ? p + 1 : NULL;
    }
    return -1;
}

// A lower-case hex digit's value; -1 for any other character.
static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

// A dump's "pcm\t<hex>" line as count bytes into a new block; NULL when absent or malformed.
static uint8_t *dump_pcm(const char *text, long count)
{
    const char *p = strstr(text, "pcm\t");
    if (p == NULL || count <= 0) {
        return NULL;
    }
    p += 4;
    uint8_t *b = malloc((size_t)count);
    if (b == NULL) {
        return NULL;
    }
    for (long i = 0; i < count; i++) {
        int hi = hex_digit(p[2 * i]);
        int lo = hi < 0 ? -1 : hex_digit(p[2 * i + 1]);
        if (lo < 0) {
            free(b);
            return NULL;
        }
        b[i] = (uint8_t)(hi << 4 | lo);
    }
    return b;
}

// IN-1: each of the installation's nine songs in one start, virtual time begun again at 0 for each:
// playing one ns before ceil((E + 1) x 25,000,000 / 3), done at it; the library read and the synth
// opened once, every TIMB entry found.
UTEST(mel_install, IN_1_the_nine_songs)
{
    DUMP_NEEDED();
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(content_set_installation(game_dir()));
    g_opens = 0;
    opl_test_set_sink(count_opens, NULL);
    sound_init();
    for (int song = 0; song < 9; song++) {
        char file[32];
        snprintf(file, sizeof file, "ST%d_GR1.XMI", song + 1);
        char *text = dump_text(file);
        ASSERT_TRUE(text != NULL);
        long end = dump_int(text, "end");
        free(text);
        ASSERT_GT(end, 0L);
        if (song == 7) {
            EXPECT_EQ(433L, end);
        } else if (song == 5) {
            EXPECT_EQ(5759L, end);
        }
        uint64_t done = ((uint64_t)(end + 1) * 25000000ULL + 2) / 3;
        host_use_virtual_time(&clock_1993, NULL, NULL);
        mel_music_play((int16_t)song);
        EXPECT_EQ(N(1), N(mel_music_is_playing()));
        at(done - 1);
        EXPECT_EQ(N(1), N(mel_music_is_playing()));
        at(done);
        EXPECT_EQ(N(0), N(mel_music_is_playing()));
        if (song == 7) {
            EXPECT_EQ(3616666667ULL, done);
        } else if (song == 5) {
            EXPECT_EQ(48000000000ULL, done);
        }
    }
    EXPECT_EQ(N(1), N(g_opens));
    opl_test_set_sink(NULL, NULL);
    audio_reset();
}

// IN-2: songs 9 and 19 have no file in the installation: the playing song stopped, nothing plays.
UTEST(mel_install, IN_2_absent_songs)
{
    DUMP_NEEDED();
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(content_set_installation(game_dir()));
    sound_init();
    mel_music_play(7);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    mel_music_play(9);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    mel_music_play(7);
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    mel_music_play(19);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    audio_reset();
}

// The frames of the effect now started, its length and 64 past it, into a new block.
static int16_t *render_all(int64_t frames)
{
    int16_t *out = calloc((size_t)frames * 2, sizeof *out);
    if (out != NULL) {
        for (int64_t at_frame = 0; at_frame < frames; at_frame += FRAMES) {
            int n = frames - at_frame < FRAMES ? (int)(frames - at_frame) : FRAMES;
            mixer_render(NULL, out + 2 * at_frame, n);
        }
    }
    return out;
}

// Whether any of the n values is not 0.
static bool any_nonzero(const int16_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != 0) {
            return true;
        }
    }
    return false;
}

// IN-3: each of the dump's 36 sounds in a fresh start: the frames Mel plays are those of
// mixer_effect_start on the dump's samples, and not all zero; sounds 0 and 9 have no file.
UTEST(mel_install, IN_3_the_sounds)
{
    DUMP_NEEDED();
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(content_set_installation(game_dir()));
    char *index = dump_text("index");
    ASSERT_TRUE(index != NULL);
    int sounds = 0;
    for (const char *line = index; line != NULL && *line != '\0';) {
        char file[64];
        char kind[16];
        if (sscanf(line, "%63[^\t]\t%15[^\t]", file, kind) == 2 && strcmp(kind, "sound") == 0) {
            sounds++;
            char *text = dump_text(file);
            EXPECT_TRUE(text != NULL);
            long rate = text != NULL ? dump_int(text, "rate") : -1;
            long count = text != NULL ? dump_int(text, "count") : -1;
            uint8_t *pcm = text != NULL ? dump_pcm(text, count) : NULL;
            free(text);
            EXPECT_TRUE(pcm != NULL && rate > 0);
            if (pcm != NULL && rate > 0) {
                int64_t frames = (count * (int64_t)AUDIO_RATE + rate - 1) / rate + FRAMES;
                sound_shutdown();
                sound_init();
                mixer_test_reset();
                mel_sound_play((uint8_t)atoi(file), 6000, 6001);
                int16_t *got = render_all(frames);
                mixer_test_reset();
                VocSample s = {pcm, (int)count, (int)rate};
                mixer_effect_start(&s);
                int16_t *want = render_all(frames);
                EXPECT_TRUE(got != NULL && want != NULL);
                bool same = got != NULL && want != NULL &&
                            memcmp(got, want, (size_t)frames * 2 * sizeof *got) == 0;
                bool sound = got != NULL && any_nonzero(got, (size_t)frames * 2);
                if (!same || !sound) {
                    fprintf(stderr, "%s: same %d, not all zero %d\n", file, same, sound);
                }
                EXPECT_TRUE(same);
                EXPECT_TRUE(sound);
                mixer_effect_cut();
                free(got);
                free(want);
            }
            free(pcm);
        }
        line = strchr(line, '\n');
        line = line != NULL ? line + 1 : NULL;
    }
    free(index);
    EXPECT_EQ(36, sounds);
    sound_shutdown();
    sound_init();
    mixer_test_reset();
    mel_sound_play(0, 6000, 6001);
    EXPECT_TRUE(frames_are(0));
    mel_sound_play(9, 6000, 6001);
    EXPECT_TRUE(frames_are(0));
    audio_reset();
}

// ----------------------------------------------------------------- mel_log (debug builds' lines)

// LG-1: the three skips leave their log lines (CTest matches stderr; release builds log nothing).
UTEST(mel_log, LG_1_skips)
{
    ASSERT_TRUE(begin_virtual());
    ASSERT_TRUE(built("lg1"));
    sound_init();
    mel_music_play(9);
    mel_sound_play(9, 6000, 6001);
    mel_sound_play(13, 6000, 6001);
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    audio_reset();
}

// ------------------------------------------- [DR-1.0.1 #381] mel_writers (audio_test.h's writers)

// g_dir/name read whole (free with host_free); NULL when unreadable.
static uint8_t *written(const char *name, size_t *size)
{
    char path[PATH_LEN];
    *size = 0;
    return path_of(name, path) ? host_load_file(path, size) : NULL;
}

// A written song file and xmi_parse's result on it (all zero when refused).
typedef struct Written {
    uint8_t *data; // free with host_free
    size_t size;
    bool parsed;
    XmiSong song;
} Written;

static Written read_song(const char *name)
{
    Written w = {0};
    w.data = written(name, &w.size);
    w.parsed = w.data != NULL && xmi_parse(w.data, w.size, &w.song);
    return w;
}

// W-1: audio_test_write_xmi refuses a song below 0 and an empty EVNT; with no TIMB (count 0) and
// with an odd count it writes a song xmi_parse accepts, TIMB as given.
UTEST(mel_writers, W_1_write_xmi)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(folder("w1"));
    static const uint8_t end[] = {0xFF, 0x2F, 0x00};
    static const uint8_t timb3[3][2] = {{5, 0}, {6, 0}, {7, 127}};
    EXPECT_FALSE(audio_test_write_xmi(g_dir, -1, end, sizeof end, NULL, 0));
    EXPECT_FALSE(audio_test_write_xmi(g_dir, 0, end, 0, NULL, 0));
    ASSERT_TRUE(audio_test_write_xmi(g_dir, 0, end, sizeof end, NULL, 0));
    Written w = read_song("ST1_GR1.XMI");
    EXPECT_TRUE(w.parsed);
    EXPECT_TRUE(w.song.timb == NULL);
    EXPECT_EQ(N(0), N(w.song.timb_count));
    EXPECT_EQ(N(3), N(w.song.evnt_size));
    host_free(w.data);
    ASSERT_TRUE(audio_test_write_xmi(g_dir, 1, end, sizeof end, timb3, 3));
    w = read_song("ST2_GR1.XMI");
    EXPECT_TRUE(w.parsed);
    EXPECT_EQ(N(3), N(w.song.timb_count));
    if (w.parsed && w.song.timb_count == 3) {
        EXPECT_EQ(N(7), N(w.song.timb[4]));
        EXPECT_EQ(N(127), N(w.song.timb[5]));
    }
    host_free(w.data);
}

// W-2: audio_test_write_song with no TIMB (count 0, timb NULL) at end tick 0 gives EVNT C0 00 FF 2F
// 00; with one entry at end tick 127, C0 <its patch> 7F FF 2F 00 (audio_test.h).
UTEST(mel_writers, W_2_write_song)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(folder("w2"));
    ASSERT_TRUE(audio_test_write_song(g_dir, 0, 0, NULL, 0));
    Written w = read_song("ST1_GR1.XMI");
    static const uint8_t ev0[] = {0xC0, 0x00, 0xFF, 0x2F, 0x00};
    EXPECT_TRUE(w.parsed && w.song.evnt_size == sizeof ev0 &&
                memcmp(w.song.evnt, ev0, sizeof ev0) == 0);
    EXPECT_EQ(N(0), N(w.song.end_tick));
    EXPECT_TRUE(w.song.timb == NULL);
    host_free(w.data);
    static const uint8_t one[1][2] = {{5, 0}};
    ASSERT_TRUE(audio_test_write_song(g_dir, 1, 127, one, 1));
    w = read_song("ST2_GR1.XMI");
    static const uint8_t ev127[] = {0xC0, 0x05, 0x7F, 0xFF, 0x2F, 0x00};
    EXPECT_TRUE(w.parsed && w.song.evnt_size == sizeof ev127 &&
                memcmp(w.song.evnt, ev127, sizeof ev127) == 0);
    EXPECT_EQ(N(127), N(w.song.end_tick));
    EXPECT_EQ(N(1), N(w.song.timb_count));
    host_free(w.data);
}

// W-3: audio_test_write_library with no entries (NULL, 0) writes the end entry FF FF alone; with
// 20, test_gtl.c's built library byte for byte (audio_test.c's header): the entries {patch, bank,
// offset}, FF FF, then each timbre 0Eh 00h and (i x 29 + j x 7 + 3) for j 2-13. The offsets from
// entry 10 on pass 255.
UTEST(mel_writers, W_3_write_library)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(folder("w3"));
    ASSERT_TRUE(audio_test_write_library(g_dir, NULL, 0));
    size_t size = 0;
    uint8_t *data = written("STDPATCH.AD", &size);
    EXPECT_TRUE(data != NULL && size == 2 && data[0] == 0xFF && data[1] == 0xFF);
    host_free(data);
    enum { K = 20, BASE = 6 * K + 2, SIZE = BASE + 14 * K };
    uint8_t entries[K][2];
    static uint8_t want[SIZE];
    for (int i = 0; i < K; i++) {
        entries[i][0] = (uint8_t)(i + 3);
        entries[i][1] = (uint8_t)(i % 2 == 0 ? 0 : 127);
        size_t off = BASE + 14 * (size_t)i;
        want[6 * i] = entries[i][0];
        want[6 * i + 1] = entries[i][1];
        for (int k = 0; k < 4; k++) {
            want[6 * i + 2 + k] = (uint8_t)(off >> (8 * k) & 0xFF);
        }
        want[off] = 0x0E;
        want[off + 1] = 0x00;
        for (size_t j = 2; j < 14; j++) {
            want[off + j] = (uint8_t)(i * 29 + (int)j * 7 + 3);
        }
    }
    want[6 * K] = 0xFF;
    want[6 * K + 1] = 0xFF;
    ASSERT_TRUE(audio_test_write_library(g_dir, (const uint8_t (*)[2])entries, K));
    data = written("STDPATCH.AD", &size);
    EXPECT_TRUE(data != NULL && size == SIZE && memcmp(data, want, SIZE) == 0);
    host_free(data);
}

// W-4: a chunk's length is 32 bits, high byte first (SJ:formats/XMI.md#Layout): with an EVNT of
// 01000203h bytes (intervals of 1, then FF 2F 00) the CAT's length is 0100021Bh, and the song is
// accepted whole.
UTEST(mel_writers, W_4_lengths_past_16_mib)
{
    ASSERT_TRUE(begin());
    ASSERT_TRUE(folder("w4"));
    enum { EVNT = 0x01000203 };
    uint8_t *evnt = malloc(EVNT);
    ASSERT_TRUE(evnt != NULL);
    memset(evnt, 0x01, EVNT - 3);
    evnt[EVNT - 3] = 0xFF;
    evnt[EVNT - 2] = 0x2F;
    evnt[EVNT - 1] = 0x00;
    bool ok = audio_test_write_xmi(g_dir, 0, evnt, EVNT, NULL, 0);
    free(evnt);
    ASSERT_TRUE(ok);
    Written w = read_song("ST1_GR1.XMI");
    static const uint8_t cat[8] = {'C', 'A', 'T', ' ', 0x01, 0x00, 0x02, 0x1B};
    EXPECT_TRUE(w.data != NULL && w.size == 8 + (size_t)0x0100021B && memcmp(w.data, cat, 8) == 0);
    EXPECT_TRUE(w.parsed);
    EXPECT_EQ(N(EVNT), N(w.song.evnt_size));
    EXPECT_EQ(N(EVNT - 3), N(w.song.end_tick));
    host_free(w.data);
    EXPECT_TRUE(remove_file("ST1_GR1.XMI"));
}

#else

// ------------------------------------------------------------------ mel_exit (the exits build)

// Each case ends the process in proc_fatal with sound_shutdown registered as a handler, as lib_init
// registers it, so the fatal's pass brings Mel down after the failure (no block freed twice under
// ASan). CTest checks the exit code 1 and stderr: the marker, the box's text; never "returned".

static void mark(const char *id)
{
    fprintf(stderr, "%s ok\n", id);
    fflush(stderr);
}

// Virtual time, the folder made with the built set, the slots clear.
static bool exit_begin(const char *leaf)
{
    if (!begin_virtual() || !folder(leaf) || !built_files()) {
        return false;
    }
    shutdown_init();
    return true;
}

// The installation set, Mel started and "MEL" registered.
static void exit_start(void)
{
    if (!content_set_installation(g_dir)) {
        exit(98);
    }
    sound_init();
    shutdown_register(sound_shutdown, "MEL");
}

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

static void print_play(const AudioCall *call, void *ctx)
{
    (void)ctx;
    if (call->kind == AUDIO_CALL_MUSIC_PLAY) {
        fprintf(stderr, "hook: play %d\n", call->number);
        fflush(stderr);
    }
}

// X-1: a song file the reader refuses; the hook has reported the play before the fatal.
UTEST(mel_exit, X_1_song_refused)
{
    ASSERT_TRUE(exit_begin("x1"));
    ASSERT_TRUE(junk("ST1_GR1.XMI"));
    exit_start();
    audio_test_set_call_hook(print_play, NULL);
    mark("X-1");
    mel_music_play(0);
    returned();
}

// X-2: song 19's junk ST20_GR1.XMI.
UTEST(mel_exit, X_2_song_19_refused)
{
    ASSERT_TRUE(exit_begin("x2"));
    ASSERT_TRUE(junk("ST20_GR1.XMI"));
    exit_start();
    mark("X-2");
    mel_music_play(19);
    returned();
}

// Opens dir/name for appending, so that SDL's read open fails on sharing (test_check.c's hold);
// NULL off Windows.
static FILE *hold(const char *name)
{
#ifdef _WIN32
    char path[PATH_LEN];
    return path_of(name, path) ? fopen(path, "ab") : NULL;
#else
    (void)name;
    return NULL;
#endif
}

// X-3: a song file that exists and cannot be read (CONTENT_UNREADABLE).
UTEST(mel_exit, X_3_song_unreadable)
{
    ASSERT_TRUE(exit_begin("x3"));
    ASSERT_TRUE(audio_test_write_song(g_dir, 0, 2, LIB, 2));
    exit_start();
    FILE *held = hold("ST1_GR1.XMI");
    ASSERT_TRUE(held != NULL);
    mark("X-3");
    mel_music_play(0);
    fclose(held);
    returned();
}

// X-4: no STDPATCH.AD at the first song (required: CONTENT_MISSING is fatal too).
UTEST(mel_exit, X_4_no_library)
{
    ASSERT_TRUE(exit_begin("x4"));
    ASSERT_TRUE(remove_file("STDPATCH.AD"));
    exit_start();
    mark("X-4");
    mel_music_play(0);
    returned();
}

// X-5: a library the reader refuses.
UTEST(mel_exit, X_5_library_refused)
{
    ASSERT_TRUE(exit_begin("x5"));
    ASSERT_TRUE(junk("STDPATCH.AD"));
    exit_start();
    mark("X-5");
    mel_music_play(0);
    returned();
}

// X-6: a TIMB entry the library lacks, the last one (7, 0), after one it holds; the library is held
// then, and the pass frees it.
UTEST(mel_exit, X_6_timbre_missing)
{
    ASSERT_TRUE(exit_begin("x6"));
    static const uint8_t timb[2][2] = {{0, 0}, {7, 0}};
    ASSERT_TRUE(audio_test_write_song(g_dir, 5, 2, timb, 2));
    exit_start();
    mel_music_play(0);
    if (mel_music_is_playing() != 1) {
        exit(98);
    }
    mark("X-6");
    mel_music_play(5);
    returned();
}

// X-7: the library is read at each start: deleted after the first start's song, the next start's
// first song fails.
UTEST(mel_exit, X_7_library_at_each_start)
{
    ASSERT_TRUE(exit_begin("x7"));
    exit_start();
    mel_music_play(0);
    if (mel_music_is_playing() != 1 || !remove_file("STDPATCH.AD")) {
        exit(98);
    }
    sound_shutdown();
    sound_init();
    mark("X-7");
    mel_music_play(0);
    returned();
}

// X-8: a sample the reader refuses, while another plays.
UTEST(mel_exit, X_8_sample_refused)
{
    ASSERT_TRUE(exit_begin("x8"));
    ASSERT_TRUE(junk("12.VOC"));
    exit_start();
    mel_sound_play(1, 6000, 6001);
    mark("X-8");
    mel_sound_play(12, 6000, 6001);
    returned();
}

// X-9: a sample file that cannot be read.
UTEST(mel_exit, X_9_sample_unreadable)
{
    ASSERT_TRUE(exit_begin("x9"));
    ASSERT_TRUE(audio_test_write_sample(g_dir, 7, 100, TC_8000, 0x90));
    exit_start();
    FILE *held = hold("7.VOC");
    ASSERT_TRUE(held != NULL);
    mark("X-9");
    mel_sound_play(7, 6000, 6001);
    fclose(held);
    returned();
}

#endif

UTEST_STATE();

// A fatal's box waits for OK: the tests need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_audio_mel: run with SDL_VIDEO_DRIVER=dummy, so that no real message "
                        "box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
