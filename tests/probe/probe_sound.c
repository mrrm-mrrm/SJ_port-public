// [DR-1.0.1 #379] sjport_probe sound: Mel's song timed by the raw clock and an effect cut by
// another (TA-1.0.1.12 §4.10, §8 row T-4.3, AD-6, AD-7, AD-8; GD:AC-7, GD:AC-12, GD:RL-6, GD:RL-7;
// coding plan CP_379 D-1 to D-8). On the installation SJPORT_GAME_DIR names (probe.c refuses the
// mode without it): the installation set and ST6_GR1.XMI, STDPATCH.AD, 6.VOC and 4.VOC read once
// each, so Mel never meets a missing file (one failed "installation" check names every one missing
// and the mode ends before Mel starts). Then sound_init without lib_init, mel_music_play(5) and,
// right after it, t0 and the first mel_music_is_playing, which tells a sounding Mel from a silent
// one. The song runs as a game's frame loop, as probe_clock.c's: do game_poll(); while
// (!g_timer_ticked); the queued records read; one mel_music_is_playing per frame; a white bar along
// the bottom reaching the right edge at 48 s after t0; tick_wait_retrace; host_present. The song
// ends at the first read of 0, or at raw 60 s still playing. Inside it: the first frame after 5 s
// holds a 2-s busy block with no host call; the window is minimized at the first frame after 20 s
// and restored at the first after 30 s; a row per raw second; the raw time of frames ending
// without focus, and minimized, summed (the busy frame excepted). Then effect 6, after 1 s effect
// 4 (which cuts it: AD-8, heard, not measured), 1.5 s more, mel_music_stop and sound_shutdown.
// Checks: installation; song_time (judged only when Mel is sounding and SDL_AUDIO_DRIVER does not
// name the dummy or disk driver, which pace themselves by sleeping); phases (judged only with a
// real video driver); silent (only when Mel is silent: every read gave 0 and every call
// returned). Exit 0 when not closed (a failed check: the exit rule), else 1. --frames has no
// effect. No original function: a test program's mode.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24).
#define _CRT_SECURE_NO_WARNINGS
#include "probe.h"

#include "audio/audio.h"
#include "engine/content/content.h"
#include "engine/input/input.h"
#include "engine/tick/tick.h"
#include "host/host.h"
#include "host/host_test.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define SOUND_MS 1000000LL
#define SOUND_SEC 1000000000LL
#define SOUND_LIMIT (60 * SOUND_SEC)       /* the song's raw limit */
#define SOUND_BUSY_AT (5 * SOUND_SEC)      /* the busy block: the first frame after 5 s */
#define SOUND_BUSY_FOR (2 * SOUND_SEC)     /* its spin */
#define SOUND_MINIMIZE_AT (20 * SOUND_SEC) /* CP_43 D-5's minimize ... */
#define SOUND_RESTORE_AT (30 * SOUND_SEC)  /* ... and restore */
#define SOUND_CUT_AFTER (1 * SOUND_SEC)    /* effect 4 after effect 6 */
#define SOUND_TAIL (1500 * SOUND_MS)       /* then this long before the stop */

enum {
    SOUND_SONG = 5, // ST6_GR1.XMI
    SOUND_LONG = 6, // 6.VOC, the longest effect (about 2.9 s)
    SOUND_SHORT = 4,
    SOUND_VOLUME = 6000, // the game's arguments; neither is read (TA-1.0.1.12 AD-11)
    SOUND_PAN = 6001,
    SOUND_BAR_TOP = 192,
    SOUND_BAR_BOTTOM = 197,
    SOUND_WHITE = 15,
    SOUND_MISSING_TEXT = 128,
};

// D-2: what the mode reads, in this order.
static const char *const sound_files[] = {"ST6_GR1.XMI", "STDPATCH.AD", "6.VOC", "4.VOC"};

static bool sound_closed;
static bool sound_write_failed;
static long sound_reads;   // mel_music_is_playing calls
static long sound_nonzero; // ... that gave other than 0
static uint8_t sound_screen[64000];
static int sound_bar;

static void sound_on_close(void) { sound_closed = true; }

// A row of this mode; a failed write is remembered for the exit code.
static void sound_row(const char *key, const char *fmt, ...)
{
    char value[400];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(value, sizeof value, fmt, ap);
    va_end(ap);
    if (n < 0) {
        value[0] = '\0';
    }
    if (!probe_row("sound", key, "%s", value)) {
        sound_write_failed = true;
    }
}

// One read of the song's state, counted for the silent check.
static int16_t sound_is_playing(void)
{
    int16_t playing = mel_music_is_playing();
    sound_reads++;
    sound_nonzero += playing != 0;
    return playing;
}

// D-2: the installation, then each file read once and freed; false (its check failed) when the
// folder cannot be listed or any file is missing or unreadable, naming every one.
static bool sound_installation(void)
{
    const char *game = getenv("SJPORT_GAME_DIR");
    if (game == NULL || !content_set_installation(game)) {
        probe_check("installation", PROBE_FAIL, "SJPORT_GAME_DIR cannot be listed");
        return false;
    }
    char missing[SOUND_MISSING_TEXT] = "";
    size_t len = 0;
    for (size_t i = 0; i < sizeof sound_files / sizeof sound_files[0]; i++) {
        void *data = NULL;
        size_t size = 0;
        ContentStatus status = content_load(sound_files[i], &data, &size);
        content_free(data);
        if (status != CONTENT_OK) {
            int n = snprintf(missing + len, sizeof missing - len, "%s%s%s", len > 0 ? ", " : "",
                             sound_files[i], status == CONTENT_UNREADABLE ? " (unreadable)" : "");
            if (n > 0 && (size_t)n < sizeof missing - len) {
                len += (size_t)n;
            }
        }
    }
    if (len > 0) {
        probe_check("installation", PROBE_FAIL, "missing: %s", missing);
        return false;
    }
    probe_check("installation", PROBE_PASS, "%s %s %s %s", sound_files[0], sound_files[1],
                sound_files[2], sound_files[3]);
    return true;
}

// A frame's wait: game_poll until a tick, the queued records read.
static void sound_poll(void)
{
    do {
        game_poll();
    } while (g_timer_ticked == 0);
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
}

// A frame's end: the bar to elapsed (48 s: the right edge), the retrace, the picture, probe.tsv.
static void sound_present(long long elapsed)
{
    long long width = elapsed * PROBE_W / PROBE_SONG_NS;
    for (; sound_bar < width && sound_bar < PROBE_W; sound_bar++) {
        for (int y = SOUND_BAR_TOP; y <= SOUND_BAR_BOTTOM; y++) {
            sound_screen[y * PROBE_W + sound_bar] = SOUND_WHITE;
        }
    }
    tick_wait_retrace();
    host_present(sound_screen);
    if (!probe_tsv_flush(false)) {
        sound_write_failed = true;
    }
}

// The busy block: 2 s raw with no host call; the song must play on through it (GD:RL-7).
static long long sound_busy_block(void)
{
    long long start = probe_now_ns();
    while (probe_now_ns() - start < SOUND_BUSY_FOR) {
    }
    return probe_now_ns() - start;
}

// What the song loop measured.
typedef struct SoundSong {
    long long ns; // from t0 to the frame that ended the loop
    bool ended;   // a read of 0 ended it
    long long unfocused;
    long long minimized;
    bool busy_done;
} SoundSong;

static const char *sound_state(const HostTestWindow *w)
{
    return w->fullscreen  ? "fullscreen"
           : w->maximized ? "maximized"
           : w->minimized ? "minimized"
                          : "windowed";
}

// D-4: the song from t0, while it plays (playing: the first read).
static SoundSong sound_song(long long t0, int16_t playing)
{
    SoundSong song = {0, playing == 0, 0, 0, false};
    if (song.ended) {
        song.ns = probe_now_ns() - t0;
        return song;
    }
    bool minimize_done = false;
    bool restore_done = false;
    bool busy_frame = false;
    int second_no = 1;
    long long prev = t0;
    HostTestWindow w;
    for (;;) {
        sound_poll();
        long long now = probe_now_ns();
        long long elapsed = now - t0;
        long long d_raw = now - prev;
        prev = now;
        playing = sound_is_playing();
        bool focus = true;
        bool is_minimized = false;
        const char *state = "windowed";
        memset(&w, 0, sizeof w);
        if (host_test_window(&w)) {
            focus = w.input_focus;
            is_minimized = w.minimized;
            state = sound_state(&w);
        }
        // As probe_clock.c: the busy block's own frame is the probe's stall, not the window's.
        if (!busy_frame) {
            song.unfocused += focus ? 0 : d_raw;
            song.minimized += is_minimized ? d_raw : 0;
        }
        busy_frame = false;
        while (elapsed >= (long long)second_no * SOUND_SEC && second_no <= 60) {
            sound_row("second", "%d playing %d focus %s %s", second_no, playing,
                      focus ? "gained" : "lost", state);
            second_no++;
        }
        song.ns = elapsed;
        if (playing == 0) {
            song.ended = true;
            break;
        }
        if (sound_closed || elapsed >= SOUND_LIMIT) {
            break;
        }
        if (!song.busy_done && elapsed >= SOUND_BUSY_AT) {
            song.busy_done = true;
            busy_frame = true;
            sound_row("busy", "%lld", sound_busy_block() / SOUND_MS);
        }
        if (!minimize_done && elapsed >= SOUND_MINIMIZE_AT) {
            minimize_done = true;
            sound_row("minimize", "%s", host_test_minimize() ? "done" : "refused");
        }
        if (minimize_done && !restore_done && elapsed >= SOUND_RESTORE_AT) {
            restore_done = true;
            sound_row("restore", "%s", host_test_restore() ? "done" : "refused");
        }
        sound_present(elapsed);
    }
    // A song that ended early leaves no window minimized.
    if (minimize_done && !restore_done) {
        sound_row("restore", "%s", host_test_restore() ? "done" : "refused");
    }
    return song;
}

// Frames until `until` raw (or a close), each reading the song's state.
static void sound_wait(long long t0, long long until)
{
    while (!sound_closed && probe_now_ns() < until) {
        sound_poll();
        (void)sound_is_playing();
        sound_present(probe_now_ns() - t0);
    }
}

// [DR-1.0.1 #379] probe_entry opened probe.tsv (CP_43 D-2).
int probe_sound(const ProbeOptions *options)
{
    (void)options;
    sound_row("start", "song %d, at most %lld s", SOUND_SONG, SOUND_LIMIT / SOUND_SEC);
    if (!sound_installation()) {
        return 1;
    }
    HostTestWindow w;
    memset(&w, 0, sizeof w);
    bool real_video = host_test_window(&w) && strcmp(w.driver, "dummy") != 0;
    sound_row("driver", "%s", w.driver[0] != '\0' ? w.driver : "(no window)");
    // D-8: the driver's judgement reads the variable, not host.
    const char *audio = getenv("SDL_AUDIO_DRIVER");
    bool paced = probe_audio_paced_by_sleep(audio);
    sound_row("audio", "%s", audio != NULL && audio[0] != '\0' ? audio : "(default)");
    // The host is up: app_start ran before the entry (CP_37 D-13).
    host_set_quit_handler(sound_on_close);
    static uint8_t pal[768];
    static uint8_t ramp[PROBE_RAMP * 3];
    probe_pattern(sound_screen);
    probe_palette(pal, ramp);
    host_set_dac(0, 256, pal);
    host_present(sound_screen);
    host_show_window();
    input_init();
    tick_reset();

    // D-3: Mel without lib_init; D-2 proved the files, so the first read tells the device.
    sound_init();
    mel_music_play(SOUND_SONG);
    long long t0 = probe_now_ns();
    int16_t first = sound_is_playing();
    bool sounding = first != 0;
    sound_row("device", "%s", sounding ? "sounding" : "silent");

    SoundSong song = sound_song(t0, first);
    sound_row("song", "%lld %s", song.ns / SOUND_MS,
              song.ended     ? "ended"
              : sound_closed ? "closed"
                             : "limit");
    // D-5: the song's time, judged only on a sounding Mel and a driver with a sample clock.
    ProbeVerdict verdict = probe_song_verdict(song.ns, song.ended, sounding && !paced);
    if (!sounding) {
        probe_check("song_time", verdict, "Mel silent: no device");
    } else if (paced) {
        int n = (int)strcspn(audio, ",");
        probe_check("song_time", verdict, "%lld ms %s (paced by %.*s)", song.ns / SOUND_MS,
                    song.ended ? "ended" : "not ended", n, audio);
    } else {
        probe_check("song_time", verdict, "%lld ms %s (want %lld-%lld)", song.ns / SOUND_MS,
                    song.ended ? "ended" : "not ended",
                    (PROBE_SONG_NS - PROBE_SONG_TOLERANCE_NS) / SOUND_MS,
                    (PROBE_SONG_NS + PROBE_SONG_TOLERANCE_NS) / SOUND_MS);
    }
    probe_check(
        "phases", probe_phases_verdict(song.unfocused, song.minimized, song.busy_done, real_video),
        "unfocused %.1f s, minimized %.1f s, busy block %s%s",
        (double)song.unfocused / (double)SOUND_SEC, (double)song.minimized / (double)SOUND_SEC,
        song.busy_done ? "done" : "not reached", real_video ? "" : " (no real video driver)");

    // D-6: the cut is heard; the rows record when each call was made.
    if (!sound_closed) {
        long long e0 = probe_now_ns();
        mel_sound_play(SOUND_LONG, SOUND_VOLUME, SOUND_PAN);
        sound_row("effect", "%d %lld", SOUND_LONG, (e0 - t0) / SOUND_MS);
        sound_wait(t0, e0 + SOUND_CUT_AFTER);
    }
    if (!sound_closed) {
        long long e1 = probe_now_ns();
        mel_sound_play(SOUND_SHORT, SOUND_VOLUME, SOUND_PAN);
        sound_row("effect", "%d %lld", SOUND_SHORT, (e1 - t0) / SOUND_MS);
        sound_wait(t0, e1 + SOUND_TAIL);
    }
    mel_music_stop();
    sound_shutdown();
    // D-5: a silent Mel's calls all returned, and none of its reads gave other than 0 (GD:AC-12).
    if (!sounding) {
        probe_check("silent", sound_nonzero == 0 ? PROBE_PASS : PROBE_FAIL,
                    "reads %ld, playing %ld; every call returned", sound_reads, sound_nonzero);
    }
    sound_row("end", "%s", sound_closed ? "closed" : "done");
    if (!probe_tsv_flush(true)) {
        sound_write_failed = true;
    }
    // The mode's own code; a failed check: the exit rule (CP_43 D-2).
    return sound_closed || sound_write_failed ? 1 : 0;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
