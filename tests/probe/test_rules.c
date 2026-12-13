// [DR-1.0.1 #43] [DR-1.0.1 #379] probe.rules (coding plan CP_43 §4): the probe's pure rules in
// probe.h, the exit rule that folds the verdicts into a run's code (D-2) and the rate verdict of
// clock's unfocused and minimized checks (D-5); #379 the sound mode's song, driver and phases rules
// (CP_379 D-7). Pure: no host, no file, no clock.
#include "probe.h"

#include "utest.h"

#define SEC 1000000000LL

// ------------------------------------------------------------------------------------ exit_fold

UTEST(exit_fold, zero_stays_without_failures) { ASSERT_EQ(0, probe_exit_code(0, 0)); }

UTEST(exit_fold, zero_becomes_one_after_a_failure)
{
    ASSERT_EQ(1, probe_exit_code(0, 1));
    ASSERT_EQ(1, probe_exit_code(0, 7));
}

UTEST(exit_fold, other_codes_stay)
{
    ASSERT_EQ(1, probe_exit_code(1, 0));
    ASSERT_EQ(2, probe_exit_code(2, 0));
    ASSERT_EQ(2, probe_exit_code(2, 3));
    ASSERT_EQ(1, probe_exit_code(1, 3));
}

// --------------------------------------------------------------------------------- rate_verdict

// The unfocused and minimized checks' band and threshold (the probe's own constant, so a moved
// threshold fails the cases below, which state 3 s literally).
static ProbeVerdict rate(unsigned long long count, long long raw_ns, bool required)
{
    return probe_rate_verdict(count, raw_ns, 99.0, 101.0, PROBE_MIN_STATE_NS, required);
}

UTEST(rate_verdict, inside_the_band_passes)
{
    ASSERT_EQ(PROBE_PASS, rate(10000, 100 * SEC, true));
    ASSERT_EQ(PROBE_PASS, rate(10000, 100 * SEC, false));
}

UTEST(rate_verdict, outside_the_band_fails)
{
    ASSERT_EQ(PROBE_FAIL, rate(9899, 100 * SEC, true));
    ASSERT_EQ(PROBE_FAIL, rate(10101, 100 * SEC, true));
    ASSERT_EQ(PROBE_FAIL, rate(9899, 100 * SEC, false));
    ASSERT_EQ(PROBE_FAIL, rate(10101, 100 * SEC, false));
}

UTEST(rate_verdict, the_edges_pass)
{
    ASSERT_EQ(PROBE_PASS, rate(9900, 100 * SEC, true));
    ASSERT_EQ(PROBE_PASS, rate(10100, 100 * SEC, true));
}

UTEST(rate_verdict, under_the_threshold_fails_when_required_else_skips)
{
    long long raw = 3 * SEC - 1000000; // 2.999 s
    unsigned long long in_band = 300;  // 100 per second: a figure that would pass
    ASSERT_EQ(PROBE_FAIL, rate(in_band, raw, true));
    ASSERT_EQ(PROBE_SKIP, rate(in_band, raw, false));
}

UTEST(rate_verdict, at_the_threshold_it_is_judged)
{
    ASSERT_EQ(PROBE_PASS, rate(300, 3 * SEC, true));
    ASSERT_EQ(PROBE_PASS, rate(300, 3 * SEC, false));
    ASSERT_EQ(PROBE_FAIL, rate(250, 3 * SEC, false));
}

UTEST(rate_verdict, no_time_never_passes)
{
    ASSERT_EQ(PROBE_FAIL, rate(0, 0, true));
    ASSERT_EQ(PROBE_SKIP, rate(0, 0, false));
    // A threshold of 0 (clock's steady rates) judges 0 s: a fail, not a pass of 0 per second.
    ASSERT_EQ(PROBE_FAIL, probe_rate_verdict(0, 0, 0.0, 101.0, 0, true));
    ASSERT_EQ(PROBE_FAIL, probe_rate_verdict(5, 0, 0.0, 101.0, 0, false));
}

// [DR-1.0.1 #379] ----------------------------------------------- the sound mode (CP_379 D-7, PR)

#define MS 1000000LL

// PR-1: the song's verdict, the band stated literally (48 s ± 480 ms), so a moved constant fails.
UTEST(song_verdict, not_judged_skips)
{
    ASSERT_EQ(PROBE_SKIP, probe_song_verdict(48 * SEC, true, false));
    ASSERT_EQ(PROBE_SKIP, probe_song_verdict(0, false, false));
}

UTEST(song_verdict, judged_not_ended_fails)
{
    ASSERT_EQ(PROBE_FAIL, probe_song_verdict(48 * SEC, false, true));
}

UTEST(song_verdict, the_band_and_its_edges)
{
    ASSERT_EQ(PROBE_FAIL, probe_song_verdict(47520 * MS - 1, true, true));
    ASSERT_EQ(PROBE_PASS, probe_song_verdict(47520 * MS, true, true));
    ASSERT_EQ(PROBE_PASS, probe_song_verdict(48 * SEC, true, true));
    ASSERT_EQ(PROBE_PASS, probe_song_verdict(48480 * MS, true, true));
    ASSERT_EQ(PROBE_FAIL, probe_song_verdict(48480 * MS + 1, true, true));
}

// PR-2: the drivers paced by sleeping, the first item of SDL's list alone, case ignored.
UTEST(audio_paced, the_rule)
{
    ASSERT_FALSE(probe_audio_paced_by_sleep(NULL));
    ASSERT_FALSE(probe_audio_paced_by_sleep(""));
    ASSERT_TRUE(probe_audio_paced_by_sleep("dummy"));
    ASSERT_TRUE(probe_audio_paced_by_sleep("DISK"));
    ASSERT_FALSE(probe_audio_paced_by_sleep("dis"));
    ASSERT_FALSE(probe_audio_paced_by_sleep("diskx"));
    ASSERT_FALSE(probe_audio_paced_by_sleep("wasapi"));
    ASSERT_TRUE(probe_audio_paced_by_sleep("dummy,wasapi"));
    ASSERT_FALSE(probe_audio_paced_by_sleep("wasapi,dummy"));
}

// PR-3: the phases' verdict at 3 s, stated literally.
UTEST(phases_verdict, the_rule)
{
    ASSERT_EQ(PROBE_SKIP, probe_phases_verdict(3 * SEC, 3 * SEC, true, false));
    ASSERT_EQ(PROBE_PASS, probe_phases_verdict(3 * SEC, 3 * SEC, true, true));
    ASSERT_EQ(PROBE_FAIL, probe_phases_verdict(3 * SEC - 1, 3 * SEC, true, true));
    ASSERT_EQ(PROBE_FAIL, probe_phases_verdict(3 * SEC, 3 * SEC - 1, true, true));
    ASSERT_EQ(PROBE_FAIL, probe_phases_verdict(3 * SEC, 3 * SEC, false, true));
}

UTEST_MAIN()
