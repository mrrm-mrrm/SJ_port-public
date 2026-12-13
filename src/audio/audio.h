// [DR-1.0.1 #27] [DR-1.0.1 #374] Public header of module audio: Mel's game-facing calls (TA-1.0.1
// §4.12), with the original's widths (§4.1: 16-bit int as int16_t, uchar as uint8_t) from SJ_decomp
// docs/platform/sound.md. #374 gives them Mel's states and adds g_sound_enabled and the
// dispatcher's three calls (TA-1.0.1.12 §4.2; coding plan CP_374 D-1 to D-11).
//
// Mel is down or started; started, it is sounding (host_audio_open gave true) or silent. While it
// is down or silent the calls play nothing and mel_music_is_playing returns 0 (GD-1.0.1 RL-14).
// sound_init, sound_shutdown, mel_music_play, mel_music_stop and mel_sound_play first report
// themselves to audio_test.h's call hook, whatever Mel's state; every call then runs audio_sync.
// Main thread only.
#ifndef SJ_AUDIO_AUDIO_H
#define SJ_AUDIO_AUDIO_H

#include <stdint.h>

// [DR-1.0.1 #374] The original's global of lib_init: 1 in a fresh program image. sound_init and
// sound_shutdown do nothing while it is 0 (TA-1.0.1.12 AD-3).
extern int16_t g_sound_enabled;

// Starts the sound system (engine start-up): nothing while g_sound_enabled is 0 or Mel is started;
// else Mel is started, sounding when host_audio_open(AUDIO_RATE, ...) gives true, else silent until
// the next start asks again. No file is read.
void sound_init(void);

// Stops the sound system (the "MEL" shutdown handler): nothing while g_sound_enabled is 0 or Mel is
// down; else a playing song stopped, the effect cut, the synth closed, the song's, the sample's and
// the library's blocks freed, Mel down. The device stays open. It never unregisters itself.
void sound_shutdown(void);

// Starts song number `song` (file ST<song+1>_GR1.XMI): nothing unless Mel is sounding and song is
// 0-19. The loaded song is unloaded (a playing one stopped first); an absent file is skipped with a
// log line, so nothing plays; at the first song of a start STDPATCH.AD is read and the synth
// opened; every TIMB entry must be in the library. An unreadable or refused file, and a missing
// library or timbre, is proc_fatal(FATAL_FILE, 0, "<NAME>").
void mel_music_play(int16_t song);

// Stops the current song when one plays; it stays loaded.
void mel_music_stop(void);

// 1 while the loaded song plays, else 0.
int16_t mel_music_is_playing(void);

// Plays sound effect `sound` at `volume` and `pan` (the game passes 6000 and 6001; neither is
// read): nothing unless Mel is sounding and sound is 40 or less. A playing effect is cut first; an
// absent file or one above 24,000 bytes is skipped with a log line; an unreadable or refused file
// is proc_fatal(FATAL_FILE, 0, "<n>.VOC").
void mel_sound_play(uint8_t sound, int16_t volume, int16_t pan);

// [DR-1.0.1 #374] engine/proc's audio stop (U§4.2 step 2): a playing song stopped, the effect cut;
// Mel stays as it is.
void audio_stop(void);

// [DR-1.0.1 #374] A proc reset: g_sound_enabled = 1 and a started Mel brought down as by
// sound_shutdown. The call hook stays set.
void audio_reset(void);

// [DR-1.0.1 #374] In virtual time, with Mel sounding: the sequencer services due on port time since
// the last sync (TA-1.0.1.12 §4.7); in real time nothing.
void audio_sync(void);

#endif
