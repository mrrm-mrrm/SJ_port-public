// [DR-1.0.1 #374] Test support of module audio (TA-1.0.1.12 §4.10; coding plan CP_374 D-12; the
// pattern of host/host_test.h and engine/text/text_test.h): a public header for the unit tests and
// the probe only; game code never includes it. sjport calls none of it, so it links none of
// audio_test.c: the hook's storage is mel.c's.
//
// The writers make files of the test's own (REQ-1.0.1 NFR-7: no game data) that the readers
// accept, so a test in virtual time can play a song or an effect (TA-1.0.1.12 §4.10, "A song that
// plays, in a test"). Each makes dir, parents included, and returns false at a failure. A caller
// that loads them sets the installation afterwards (content_set_installation reads the names).
#ifndef SJ_AUDIO_AUDIO_TEST_H
#define SJ_AUDIO_AUDIO_TEST_H

#include <stdbool.h>
#include <stddef.h> // [DR-1.0.1 #377] size_t
#include <stdint.h>

typedef enum AudioCallKind {
    AUDIO_CALL_INIT,
    AUDIO_CALL_SHUTDOWN,
    AUDIO_CALL_MUSIC_PLAY,
    AUDIO_CALL_MUSIC_STOP,
    AUDIO_CALL_SOUND_PLAY
} AudioCallKind;

typedef struct AudioCall {
    AudioCallKind kind;
    int16_t number; // the song or the sound (as int16_t); else 0
} AudioCall;

// Each of sound_init, sound_shutdown, mel_music_play, mel_music_stop and mel_sound_play calls hook
// first, with ctx, whatever Mel's state, the flag and the host. NULL clears it; audio_reset leaves
// it set.
void audio_test_set_call_hook(void (*hook)(const AudioCall *call, void *ctx), void *ctx);

// ST<song + 1>_GR1.XMI: CAT XMID { FORM XMID { TIMB, EVNT } } with no FORM XDIR before it. TIMB
// holds the count {patch, bank} pairs of timb (no TIMB for count 0); EVNT is C0 <timb's first
// patch, or 0>, then intervals of 7Fh and a remainder that make end_tick (0 or more), then FF 2F
// 00. So the song sends one Program Change and is done at service end_tick + 1.
bool audio_test_write_song(const char *dir, int song, int end_tick, const uint8_t (*timb)[2],
                           int count);

// [DR-1.0.1 #377] ST<song + 1>_GR1.XMI as audio_test_write_song lays it out, with the caller's
// EVNT payload of evnt_size bytes (1 or more), which the caller makes one xmi_parse accepts
// (coding plan CP_377 D-8): a song with notes for music.tsv's rows.
bool audio_test_write_xmi(const char *dir, int song, const uint8_t *evnt, size_t evnt_size,
                          const uint8_t (*timb)[2], int count);

// STDPATCH.AD with count entries {patch, bank} in that order (6-byte header entries, FF FF, then
// the 14-byte timbres, each the length word 0Eh and 12 bytes of its own).
bool audio_test_write_library(const char *dir, const uint8_t (*entries)[2], int count);

// <sound>.VOC (the number in decimal) of count samples, each value, at time constant tc (131: 8,000
// Hz): 33 + count bytes. count is 1 or more.
bool audio_test_write_sample(const char *dir, int sound, int count, uint8_t tc, uint8_t value);

#endif
