// [DR-1.0.1 #27] [DR-1.0.1 #374] Mel's game-facing calls (TA-1.0.1 §4.12). #27 gave them as stubs
// with the original's API (SJ_decomp docs/platform/sound.md, docs/platform/mel.md); #374 gives them
// Mel's states and their life (TA-1.0.1.12 §4.2, §4.7, §4.10, AD-3, AD-10, AD-11, AD-16; coding
// plan CP_374 S4, D-1 to D-11). They are platform-layer calls, so they carry no SJ_TRACE_FN
// (TA-1.0.1 §4.1). They run on the main thread; what host's fill touches (the sequencer, the synth,
// the mixer) changes only between host_audio_lock and host_audio_unlock, and file reads, parsing,
// frees, logs, the hook, the clock and fatals stay outside (TA-1.0.1.12 §4.1; D-2). Before any
// proc_fatal every block is held consistently or freed and NULL, since the fatal's handler pass may
// run sound_shutdown (D-1).
// [DR-1.0.1 #377] music.tsv's rows (TA-1.0.1.12 §4.8, AD-13; coding plan CP_377 D-2 to D-6): play,
// event, end, stop and effect, only for what starts in virtual time, where every service runs in
// audio_sync on the main thread. The observer's rows are written inside seq_stop and mixer_service,
// between host_audio_lock and host_audio_unlock; play, stop and effect after the unlock. Mel emits
// no game event (seam 7).
#include "audio/audio.h"
#include "audio_internal.h"

#include "engine/content/content.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// D-4: a service every 1/120 s of port time, 120 / 1,000,000,000 reduced; D-7, D-9: the range
// tests (AD-11); the library's name (TA-1.0.1.12 §4.2).
enum {
    MEL_SERVICES = 3,          // services ...
    MEL_SERVICE_NS = 25000000, // ... per this many ns
    MEL_SONG_LAST = 19,        // songs 0-19 pass the range test
    MEL_SOUND_LAST = 40,       // sounds 0-40 pass it
    MEL_NAME_SIZE = 16,        // "ST20_GR1.XMI", "255.VOC" and their NUL
};
static const char mel_library_name[] = "STDPATCH.AD";

// D-1: Mel's state. A held block is one Mel frees once; its view is valid while it is held.
typedef enum MelState { MEL_DOWN, MEL_SILENT, MEL_SOUNDING } MelState;
static MelState mel_state;
static MusicSynth *mel_synth; // opl_synth(), set at each start
static Seq mel_seq;           // zero: stopped
static void *mel_song_block;
static XmiSong mel_song;
static void *mel_sample_block;
static VocSample mel_sample;
static void *mel_lib_block;
static GtlLibrary mel_lib;
static bool mel_setup;  // the synth opened and the library set in this start
static uint64_t mel_t0; // D-4: port time of the last sync
static bool mel_t0_set;

// [DR-1.0.1 #377] CP_377 D-2: the current song was started in virtual time, so its rows are
// written, and its number.
static bool mel_rows;
static int mel_row_song;

// [DR-1.0.1 #377] CP_377 D-2, D-4: the sequencer's observer, attached only in virtual time: each
// event sent to the synth (a Program Change's data2 is 0 already) and the end of track.
static void mel_row_event(void *ctx, int tick, const MidiEvent *ev)
{
    (void)ctx;
    trace_music("event", mel_row_song, tick, ev->status, ev->data1, ev->data2);
}

static void mel_row_end(void *ctx, int tick)
{
    (void)ctx;
    trace_music("end", mel_row_song, tick, -1, -1, -1);
}

static const SeqObserver mel_observer = {mel_row_event, mel_row_end, NULL};

// [DR-1.0.1 #377] CP_377 D-3: the stop row of a song stopped at tick (-1: none was playing), after
// the unlock, when the song writes rows.
static void mel_stop_row(int tick)
{
    if (tick >= 0 && mel_rows) {
        trace_music("stop", mel_row_song, tick, -1, -1, -1);
    }
}

// SJ_decomp src/common/lib_init.c g_sound_enabled: 1 in a fresh program image.
int16_t g_sound_enabled = 1;

// D-12: audio_test.h's hook (audio_internal.h).
MelCallHook mel_call_hook;

// D-3: the call reported to a set hook.
static void mel_report(AudioCallKind kind, int16_t number)
{
    if (mel_call_hook.fn != NULL) {
        AudioCall call = {kind, number};
        mel_call_hook.fn(&call, mel_call_hook.ctx);
    }
}

// D-8: a playing song stopped (its Note Offs) and the synth's notes ended; a done or stopped one
// left as it is. Under the lock. [DR-1.0.1 #377] CP_377 D-3: the stop's tick, or -1 when no song
// was playing.
static int mel_stop_song_locked(void)
{
    if (seq_status(&mel_seq) != SEQ_PLAYING) {
        return -1;
    }
    int tick = seq_stop(&mel_seq);
    mel_synth->reset(mel_synth);
    return tick;
}

static void mel_free_song(void)
{
    content_free(mel_song_block);
    mel_song_block = NULL;
    mel_song = (XmiSong){NULL, 0, NULL, 0, 0, 0};
}

static void mel_free_sample(void)
{
    content_free(mel_sample_block);
    mel_sample_block = NULL;
    mel_sample = (VocSample){NULL, 0, 0};
}

// D-6: Mel down. The fill is given no music and no effect under the lock, then the blocks are
// freed. Never mixer_test_reset: the 120-Hz counter runs on (TA-1.0.1.12 §4.7, AD-6). The device
// stays open and renders silence.
static void mel_down(void)
{
    host_audio_lock();
    int stopped = mel_stop_song_locked(); // [DR-1.0.1 #377]
    mixer_set_music(NULL, NULL);
    mixer_effect_cut();
    if (mel_setup) {
        mel_synth->close(mel_synth);
        opl_set_library(NULL);
    }
    mel_seq = (Seq){0};
    host_audio_unlock();
    mel_stop_row(stopped); // [DR-1.0.1 #377] CP_377 D-3
    mel_rows = false;
    mel_free_song();
    mel_free_sample();
    content_free(mel_lib_block);
    mel_lib_block = NULL;
    mel_lib = (GtlLibrary){NULL, 0, 0};
    mel_setup = false;
    mel_t0_set = false;
    mel_state = MEL_DOWN;
}

// D-4: nothing unless Mel is sounding in virtual time (no clock read in real time). The first sync
// of a start in real time, and one at a port time below the last (virtual time begun again), only
// set t0. The count is given to mixer_service in parts of at most INT_MAX.
void audio_sync(void)
{
    if (mel_state != MEL_SOUNDING || !host_time_is_virtual()) {
        return;
    }
    uint64_t t1 = host_time_ns();
    if (!mel_t0_set || t1 < mel_t0) {
        mel_t0 = t1;
        mel_t0_set = true;
        return;
    }
    uint64_t due = t1 * MEL_SERVICES / MEL_SERVICE_NS - mel_t0 * MEL_SERVICES / MEL_SERVICE_NS;
    mel_t0 = t1;
    host_audio_lock();
    while (due > 0) {
        int part = due > (uint64_t)INT_MAX ? INT_MAX : (int)due;
        mixer_service(part);
        due -= (uint64_t)part;
    }
    host_audio_unlock();
}

// Original: SJ sound_init (CODE_0A94:00CB). D-5: the original's mel_init with its timer and
// drivers has no counterpart (AD-3); its registration of "MEL" is lib_init's.
void sound_init(void)
{
    mel_report(AUDIO_CALL_INIT, 0);
    audio_sync();
    if (g_sound_enabled == 0 || mel_state != MEL_DOWN) {
        return;
    }
    mel_synth = opl_synth();
    mel_setup = false;
    if (!host_audio_open(AUDIO_RATE, mixer_render, NULL)) {
        mel_state = MEL_SILENT;
        return;
    }
    mel_state = MEL_SOUNDING;
    mel_t0_set = host_time_is_virtual();
    if (mel_t0_set) {
        mel_t0 = host_time_ns();
    }
}

// Original: SJ sound_shutdown (CODE_0A94:00A8). D-6: the original's mel_shutdown; it does not
// unregister itself (AD-3), so a second call finds Mel down.
void sound_shutdown(void)
{
    mel_report(AUDIO_CALL_SHUTDOWN, 0);
    audio_sync();
    if (g_sound_enabled == 0 || mel_state == MEL_DOWN) {
        return;
    }
    mel_down();
}

// D-7 (3): the OPL synth's set-up at the first song of a start: the library read and parsed, set,
// the synth opened and given to the mixer. The song's block, not yet held, is freed before a fatal.
static void mel_setup_synth(void *song_block)
{
    void *block = NULL;
    size_t size = 0;
    GtlLibrary lib;
    if (content_load(mel_library_name, &block, &size) != CONTENT_OK ||
        !gtl_parse(block, size, &lib)) {
        content_free(block);
        content_free(song_block);
        proc_fatal(FATAL_FILE, 0, mel_library_name);
    }
    mel_lib_block = block;
    mel_lib = lib;
    host_audio_lock();
    opl_set_library(&mel_lib);
    bool open = mel_synth->open(mel_synth, AUDIO_RATE);
    if (open) {
        mixer_set_music(&mel_seq, mel_synth);
    } else {
        opl_set_library(NULL);
    }
    host_audio_unlock();
    if (!open) {
        // AD-10: a MusicSynth that cannot open; the OPL synth's always does (CP_374 R-3).
        content_free(mel_lib_block);
        mel_lib_block = NULL;
        mel_lib = (GtlLibrary){NULL, 0, 0};
        content_free(song_block);
        proc_fatal(FATAL_PORT, 0, "mel_music_play");
    }
    mel_setup = true;
}

// Original: SJ mel_music_play (CODE_1C64:000C). D-7: the original's order, stop, unload, load,
// start (AD-16); the file's name takes the synth's arrangement (REQ-1.0.1 NFR-5); the library and
// the TIMB check are the OPL synth's set-up (AD-12), the original's timbre install.
void mel_music_play(int16_t song)
{
    mel_report(AUDIO_CALL_MUSIC_PLAY, song);
    audio_sync();
    if (mel_state != MEL_SOUNDING || song < 0 || song > MEL_SONG_LAST) {
        return;
    }
    host_audio_lock();
    int stopped = mel_stop_song_locked(); // [DR-1.0.1 #377]
    host_audio_unlock();
    mel_stop_row(stopped); // [DR-1.0.1 #377] CP_377 D-3: before a new song's play row
    mel_free_song();
    char name[MEL_NAME_SIZE];
    snprintf(name, sizeof name, "ST%d_%s.XMI", song + 1, mel_synth->arrangement);
    void *block = NULL;
    size_t size = 0;
    ContentStatus status = content_load(name, &block, &size);
    if (status == CONTENT_MISSING) {
        SJ_LOG("mel_music_play: %s missing, skipped", name);
        return;
    }
    if (status != CONTENT_OK) {
        proc_fatal(FATAL_FILE, 0, name);
    }
    XmiSong parsed;
    if (!xmi_parse(block, size, &parsed)) {
        content_free(block);
        proc_fatal(FATAL_FILE, 0, name);
    }
    if (!mel_setup) {
        mel_setup_synth(block);
    }
    for (int i = 0; i < parsed.timb_count; i++) {
        uint8_t patch = parsed.timb[2 * i];
        uint8_t bank = parsed.timb[2 * i + 1];
        if (gtl_find(&mel_lib, bank, patch) == NULL) {
            content_free(block);
            proc_fatal(FATAL_FILE, 0, mel_library_name);
        }
    }
    mel_song_block = block;
    mel_song = parsed;
    // [DR-1.0.1 #377] CP_377 D-2: a song started in virtual time gets the observer and its rows;
    // the clock is read before the lock.
    bool rows = host_time_is_virtual();
    host_audio_lock();
    mel_synth->reset(mel_synth);
    mel_rows = rows;
    mel_row_song = song;
    seq_start(&mel_seq, &mel_song, mel_synth, rows ? &mel_observer : NULL);
    host_audio_unlock();
    if (rows) {
        trace_music("play", song, -1, -1, -1, -1); // [DR-1.0.1 #377]
    }
}

// Original: SJ mel_music_stop (CODE_1C64:00D1). D-8: the song stays loaded.
void mel_music_stop(void)
{
    mel_report(AUDIO_CALL_MUSIC_STOP, 0);
    audio_sync();
    host_audio_lock();
    int stopped = mel_stop_song_locked(); // [DR-1.0.1 #377]
    host_audio_unlock();
    mel_stop_row(stopped); // [DR-1.0.1 #377] CP_377 D-3
}

// Original: SJ mel_music_is_playing (CODE_1C28:016B). D-8: Mel down or silent holds a stopped
// sequencer, so it gives 0.
int16_t mel_music_is_playing(void)
{
    audio_sync();
    host_audio_lock();
    SeqStatus status = seq_status(&mel_seq);
    host_audio_unlock();
    return status == SEQ_PLAYING ? 1 : 0;
}

// Original: SJ mel_sound_play (CODE_18B4:0003). D-9: the cut before the load (AD-8); volume and pan
// are not read (AD-11).
void mel_sound_play(uint8_t sound, int16_t volume, int16_t pan)
{
    (void)volume;
    (void)pan;
    mel_report(AUDIO_CALL_SOUND_PLAY, (int16_t)sound);
    audio_sync();
    if (mel_state != MEL_SOUNDING || sound > MEL_SOUND_LAST) {
        return;
    }
    host_audio_lock();
    mixer_effect_cut();
    host_audio_unlock();
    mel_free_sample();
    char name[MEL_NAME_SIZE];
    snprintf(name, sizeof name, "%u.VOC", (unsigned)sound);
    void *block = NULL;
    size_t size = 0;
    ContentStatus status = content_load(name, &block, &size);
    if (status == CONTENT_MISSING) {
        SJ_LOG("mel_sound_play: %s missing, skipped", name);
        return;
    }
    if (status != CONTENT_OK) {
        proc_fatal(FATAL_FILE, 0, name);
    }
    if (size > AUDIO_SAMPLE_MAX) {
        content_free(block);
        SJ_LOG("mel_sound_play: %s has %zu bytes, above %d, skipped", name, size,
               (int)AUDIO_SAMPLE_MAX);
        return;
    }
    VocSample sample;
    if (!voc_parse(block, size, &sample)) {
        content_free(block);
        proc_fatal(FATAL_FILE, 0, name);
    }
    mel_sample_block = block;
    mel_sample = sample;
    host_audio_lock();
    mixer_effect_start(&mel_sample);
    host_audio_unlock();
    // [DR-1.0.1 #377] CP_377 D-5: the effect row, for a sample started in virtual time.
    if (host_time_is_virtual()) {
        trace_music("effect", sound, -1, -1, -1, -1);
    }
}

// D-10: port-only, engine/proc's audio stop (U§4.2 step 2); the blocks are kept.
void audio_stop(void)
{
    audio_sync();
    host_audio_lock();
    int stopped = mel_stop_song_locked(); // [DR-1.0.1 #377]
    mixer_effect_cut();
    host_audio_unlock();
    mel_stop_row(stopped); // [DR-1.0.1 #377] CP_377 D-3
}

// D-10: port-only, a proc reset (seam 4): a fresh program image's flag, Mel down; the hook stays.
void audio_reset(void)
{
    audio_sync();
    g_sound_enabled = 1;
    if (mel_state != MEL_DOWN) {
        mel_down();
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
