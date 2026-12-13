// [DR-1.0.1 #369] host.audio and host.audio_no_driver (TA-1.0.1.12 §4.3, §8; coding plan CP_369
// §4, D-11): host_audio_open's four rules, the fill asked for the frames SDL wants, the lock that
// keeps it out, the pause at virtual time, a second open, host_shutdown and a new start, on SDL's
// dummy audio driver. One executable, two CTests by suite: host.audio (suite audio, with
// SDL_AUDIO_DRIVER=dummy and SDL_AUDIO_DEVICE_SAMPLE_FRAMES=2500) and host.audio_no_driver (suite
// audio_no_driver, with SDL_AUDIO_DRIVER=nosuchdriver). main refuses to run without them, so no
// case opens a real device or window.
//
// utest runs the cases in file order, and virtual time is one-way for the process, so the two
// virtual-time cases come last. Each case starts with host down and ends with host_shutdown.
//
// [DR-1.0.1 #381] A third CTest, host.audio_no_video (suite audio_no_video, with
// SDL_VIDEO_DRIVER=nosuchdriver and SDL_AUDIO_DRIVER=dummy), checks host_init's drivers against
// the environment and host_shutdown's stop of SDL (host.h; coding plan CP_381 §4).

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "host/host.h"
#include "host/host_test.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "utest.h"

#define RATE 49716 /* TA-1.0.1.12 §4.1's AUDIO_RATE */
#define CHUNK 1024 /* the most frames one fill call is asked for (CP_369 D-6) */
#define LOGGED 16
#define MS 1000000ULL
#define WAIT_NS 3000000000LL
#define QUIET_MS 300 /* six of the dummy device's 50-ms periods */

// What one fill saw. The fill writes it under SDL's stream lock, the test reads it under
// host_audio_lock (or with no device).
typedef struct Recorder {
    int calls;
    long long frames;
    int counts[LOGGED]; /* the first calls' frame counts */
    bool wrong_ctx;
    bool bad_frames; /* a count outside 1-CHUNK */
    bool saw_holding;
} Recorder;

static Recorder rec_a;
static Recorder rec_b;
static bool holding; /* set and cleared only under host_audio_lock */

static void record(Recorder *r, const void *ctx, int16_t *stereo, int frames)
{
    if (ctx != r) {
        r->wrong_ctx = true;
    }
    if (frames < 1 || frames > CHUNK) {
        r->bad_frames = true;
    } else {
        // Every sample of the frames asked, so an undersized buffer is ASan's.
        for (int i = 0; i < 2 * frames; i++) {
            stereo[i] = (int16_t)(i - frames);
        }
    }
    if (holding) {
        r->saw_holding = true;
    }
    if (r->calls < LOGGED) {
        r->counts[r->calls] = frames;
    }
    r->calls++;
    r->frames += frames;
}

static void fill_a(void *ctx, int16_t *stereo, int frames) { record(&rec_a, ctx, stereo, frames); }
static void fill_b(void *ctx, int16_t *stereo, int frames) { record(&rec_b, ctx, stereo, frames); }

// With host down and no device, so no fill runs.
static void reset_recorders(void)
{
    static const Recorder zero = {0};
    rec_a = zero;
    rec_b = zero;
    holding = false;
}

static Recorder snapshot(const Recorder *r)
{
    host_audio_lock();
    Recorder s = *r;
    host_audio_unlock();
    return s;
}

static int calls_of(const Recorder *r) { return snapshot(r).calls; }

// The C library's real-time clock, which host does not read.
static long long raw_ns(void)
{
    struct timespec ts;
    if (timespec_get(&ts, TIME_UTC) == 0) {
        return 0;
    }
    return (long long)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

// Waits in real time, polling every 2 ms, until r has at least n calls or 3 s have passed;
// returns the count.
static int wait_calls(const Recorder *r, int n)
{
    long long start = raw_ns();
    int calls = calls_of(r);
    while (calls < n && raw_ns() - start < WAIT_NS) {
        host_sleep_until_ns(host_time_ns() + 2 * MS);
        calls = calls_of(r);
    }
    return calls;
}

// A busy wait with no host call, the lock included.
static void quiet(void)
{
    long long start = raw_ns();
    while (raw_ns() - start < QUIET_MS * 1000000LL) {
    }
}

static void locks_no_op(void)
{
    host_audio_lock();
    host_audio_unlock();
}

// host up headless, rule 3 lifted, fill A open and called at least three times.
static bool open_a(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_test_allow_audio(true);
    return host_audio_open(RATE, fill_a, &rec_a) && wait_calls(&rec_a, 3) >= 3;
}

// ------------------------------------------------------------------------------- real time

UTEST(audio, host_down)
{
    reset_recorders();
    host_test_allow_audio(false);
    EXPECT_FALSE(host_audio_open(RATE, fill_a, &rec_a));
    host_test_allow_audio(true);
    EXPECT_FALSE(host_audio_open(RATE, fill_a, &rec_a));
    EXPECT_FALSE(host_time_is_virtual());
    locks_no_op();
    quiet();
    EXPECT_EQ(rec_a.calls, 0);
    host_test_allow_audio(false);
}

UTEST(audio, headless_refused)
{
    reset_recorders();
    ASSERT_TRUE(host_init(true));
    host_test_allow_audio(false);
    EXPECT_FALSE(host_audio_open(RATE, fill_a, &rec_a));
    quiet();
    EXPECT_EQ(calls_of(&rec_a), 0);
    locks_no_op();
    host_shutdown();
}

UTEST(audio, not_headless_opens)
{
    const char *driver = host_getenv("SDL_AUDIO_DRIVER");
    ASSERT_TRUE(driver != NULL);
    ASSERT_STREQ(driver, "dummy");
    reset_recorders();
    ASSERT_TRUE(host_init(false));
    host_test_allow_audio(false);
    EXPECT_TRUE(host_audio_open(RATE, fill_a, &rec_a));
    EXPECT_GE(wait_calls(&rec_a, 3), 3);
    Recorder s = snapshot(&rec_a);
    EXPECT_GE(s.calls, 3);
    EXPECT_FALSE(s.wrong_ctx);
    host_shutdown();
}

UTEST(audio, fill_frames)
{
    const char *frames = host_getenv("SDL_AUDIO_DEVICE_SAMPLE_FRAMES");
    ASSERT_TRUE(frames != NULL);
    ASSERT_STREQ(frames, "2500");
    reset_recorders();
    ASSERT_TRUE(host_init(true));
    host_test_allow_audio(true);
    EXPECT_TRUE(host_audio_open(RATE, fill_a, &rec_a));
    EXPECT_GE(wait_calls(&rec_a, 9), 9);

    // Each request of 2,500 frames comes as 1,024, 1,024 and 452, and a locked read never sees
    // part of one.
    static const int expected[9] = {1024, 1024, 452, 1024, 1024, 452, 1024, 1024, 452};
    Recorder s = snapshot(&rec_a);
    ASSERT_GE(s.calls, 9);
    for (int i = 0; i < 9; i++) {
        EXPECT_EQ(s.counts[i], expected[i]);
    }
    EXPECT_GT(s.frames, 0LL);
    EXPECT_EQ(s.frames % 2500, 0LL);
    EXPECT_FALSE(s.wrong_ctx);
    EXPECT_FALSE(s.bad_frames);

    EXPECT_GE(wait_calls(&rec_a, s.calls + 3), s.calls + 3);
    Recorder t = snapshot(&rec_a);
    EXPECT_GT(t.calls, s.calls);
    EXPECT_EQ(t.frames % 2500, 0LL);
    EXPECT_FALSE(t.wrong_ctx);
    EXPECT_FALSE(t.bad_frames);
    host_shutdown();
}

UTEST(audio, lock)
{
    reset_recorders();
    EXPECT_TRUE(open_a());
    host_audio_lock();
    holding = true;
    int c1 = rec_a.calls;
    quiet();
    int c2 = rec_a.calls;
    holding = false;
    host_audio_unlock();
    EXPECT_GT(c1, 0);
    EXPECT_EQ(c2, c1);
    EXPECT_FALSE(snapshot(&rec_a).saw_holding);
    EXPECT_GT(wait_calls(&rec_a, c2 + 1), c2);
    host_shutdown();
}

UTEST(audio, second_open)
{
    reset_recorders();
    EXPECT_TRUE(open_a());

    // Another rate: false, and A keeps playing.
    EXPECT_FALSE(host_audio_open(RATE + 1, fill_b, &rec_b));
    EXPECT_FALSE(host_audio_open(RATE - 1, fill_b, &rec_b));
    int a = calls_of(&rec_a);
    EXPECT_GT(wait_calls(&rec_a, a + 1), a);
    EXPECT_EQ(calls_of(&rec_b), 0);

    // Rule 3 comes before the open device.
    host_test_allow_audio(false);
    EXPECT_FALSE(host_audio_open(RATE, fill_b, &rec_b));
    a = calls_of(&rec_a);
    EXPECT_GT(wait_calls(&rec_a, a + 1), a);
    EXPECT_EQ(calls_of(&rec_b), 0);

    // A NULL fill: true, and nothing is called.
    host_test_allow_audio(true);
    EXPECT_TRUE(host_audio_open(RATE, NULL, NULL));
    a = calls_of(&rec_a);
    quiet();
    EXPECT_EQ(calls_of(&rec_a), a);
    EXPECT_EQ(calls_of(&rec_b), 0);

    // B takes over with its own ctx.
    EXPECT_TRUE(host_audio_open(RATE, fill_b, &rec_b));
    EXPECT_GE(wait_calls(&rec_b, 3), 3);
    Recorder b = snapshot(&rec_b);
    EXPECT_GE(b.calls, 3);
    EXPECT_FALSE(b.wrong_ctx);
    EXPECT_EQ(calls_of(&rec_a), a);
    host_shutdown();
}

UTEST(audio, open_fails_then_retries)
{
    reset_recorders();
    ASSERT_TRUE(host_init(true));
    host_test_allow_audio(true);
    // SDL refuses rate 0 (CP_369 §1, measured): the failed open leaves nothing behind.
    EXPECT_FALSE(host_audio_open(0, fill_a, &rec_a));
    quiet();
    EXPECT_EQ(calls_of(&rec_a), 0);
    EXPECT_TRUE(host_audio_open(RATE, fill_a, &rec_a));
    EXPECT_GE(wait_calls(&rec_a, 3), 3);
    host_shutdown();
}

UTEST(audio, shutdown_and_new_start)
{
    reset_recorders();
    EXPECT_TRUE(open_a());
    host_shutdown();
    locks_no_op();
    int a = rec_a.calls;
    EXPECT_GE(a, 3);
    EXPECT_FALSE(host_audio_open(RATE, fill_a, &rec_a));
    quiet();
    EXPECT_EQ(rec_a.calls, a);

    ASSERT_TRUE(host_init(true));
    EXPECT_TRUE(host_audio_open(RATE, fill_b, &rec_b));
    EXPECT_GE(wait_calls(&rec_b, 3), 3);
    Recorder b = snapshot(&rec_b);
    EXPECT_FALSE(b.wrong_ctx);
    EXPECT_EQ(calls_of(&rec_a), a);
    host_shutdown();
}

UTEST(audio, null_clock_keeps_playing)
{
    reset_recorders();
    EXPECT_TRUE(open_a());
    host_use_virtual_time(NULL, NULL, NULL);
    EXPECT_FALSE(host_time_is_virtual());
    int a = calls_of(&rec_a);
    EXPECT_GE(wait_calls(&rec_a, a + 3), a + 3);
    host_shutdown();
}

// ---------------------------------------------------------------------------- virtual time

UTEST(audio, virtual_pauses)
{
    static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};
    reset_recorders();
    EXPECT_TRUE(open_a());
    host_use_virtual_time(&clock_1993, NULL, NULL);
    EXPECT_TRUE(host_time_is_virtual());
    int c1 = calls_of(&rec_a);
    EXPECT_GE(c1, 3);
    quiet();
    EXPECT_EQ(calls_of(&rec_a), c1);

    // Rule 2 with a paused device: true, and nothing plays.
    EXPECT_TRUE(host_audio_open(RATE, fill_b, &rec_b));
    quiet();
    EXPECT_EQ(calls_of(&rec_b), 0);
    EXPECT_EQ(calls_of(&rec_a), c1);

    // Rule 1 before rule 2.
    host_shutdown();
    EXPECT_FALSE(host_audio_open(RATE, fill_b, &rec_b));
}

UTEST(audio, virtual_no_device)
{
    reset_recorders();
    ASSERT_TRUE(host_time_is_virtual());
    ASSERT_TRUE(host_init(true));
    // Rule 2 before rule 3, and nothing is opened even when rule 3 is lifted.
    host_test_allow_audio(false);
    EXPECT_TRUE(host_audio_open(RATE, fill_a, &rec_a));
    quiet();
    locks_no_op();
    EXPECT_EQ(rec_a.calls, 0);
    host_test_allow_audio(true);
    EXPECT_TRUE(host_audio_open(RATE, fill_a, &rec_a));
    quiet();
    locks_no_op();
    EXPECT_EQ(rec_a.calls, 0);
    host_shutdown();
}

// --------------------------------------------------------------- host.audio_no_driver's suite

UTEST(audio_no_driver, false_and_retried)
{
    const char *driver = host_getenv("SDL_AUDIO_DRIVER");
    ASSERT_TRUE(driver != NULL);
    ASSERT_STREQ(driver, "nosuchdriver");
    reset_recorders();
    ASSERT_TRUE(host_init(false));
    host_test_allow_audio(false);
    EXPECT_FALSE(host_audio_open(RATE, fill_a, &rec_a));
    EXPECT_FALSE(host_audio_open(RATE, fill_a, &rec_a));
    quiet();
    locks_no_op();
    EXPECT_EQ(rec_a.calls, 0);
    host_shutdown();

    // The headless hint names dummy: the next start opens.
    ASSERT_TRUE(host_init(true));
    host_test_allow_audio(true);
    EXPECT_TRUE(host_audio_open(RATE, fill_a, &rec_a));
    EXPECT_GE(wait_calls(&rec_a, 3), 3);
    host_shutdown();
}

// ------------------------------------------------- [DR-1.0.1 #381] host.audio_no_video's suite

// host_init(true) takes SDL's dummy video driver whatever the environment names; host_init(false)
// takes the environment's, which does not exist, so SDL cannot start: nothing of the headless start
// is left, since host_shutdown stopped SDL. A headless start works again after the failed one.
UTEST(audio_no_video, headless_then_the_environment)
{
    const char *video = host_getenv("SDL_VIDEO_DRIVER");
    ASSERT_TRUE(video != NULL);
    ASSERT_STREQ(video, "nosuchdriver");
    ASSERT_TRUE(host_init(true));
    host_shutdown();
    EXPECT_FALSE(host_init(false));
    EXPECT_TRUE(host_init(true));
    host_shutdown();
}

UTEST_STATE();

// No case may open a real device or window: SDL's dummy video driver or, for host.audio_no_video,
// one that does not exist [DR-1.0.1 #381]; the dummy audio driver or one that does not exist. CTest
// sets them.
int main(int argc, const char *const argv[])
{
    const char *video = getenv("SDL_VIDEO_DRIVER");
    const char *audio = getenv("SDL_AUDIO_DRIVER");
    if (video == NULL || (strcmp(video, "dummy") != 0 && strcmp(video, "nosuchdriver") != 0) ||
        audio == NULL || (strcmp(audio, "dummy") != 0 && strcmp(audio, "nosuchdriver") != 0)) {
        // The analyzer asks for Annex K's fprintf_s, which is not portable C (TA-1.0.1 AD-24).
        // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
        fprintf(stderr, "test_host_audio: run with SDL_VIDEO_DRIVER dummy or nosuchdriver and "
                        "SDL_AUDIO_DRIVER dummy or nosuchdriver, so that no real device or window "
                        "opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}
