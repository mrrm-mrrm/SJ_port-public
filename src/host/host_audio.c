// [DR-1.0.1 #369] host's audio device (TA-1.0.1.12 §4.3, §4.1 Threads, AD-5; TA-1.0.1 §4.12,
// AD-1; coding plan CP_369 S2, D-2 to D-10): the process's one playback device with one bound
// stream of signed 16-bit stereo, its callback over the caller's fill, the stream's lock, the pause
// at virtual time and the close before SDL quits. Audio is started exactly while the stream exists.
// Port-only code: no original function (it replaces the DOS sound drivers, rows S1-S4).
#include "host/host.h"
#include "host_internal.h"

#include <stdint.h>

// D-6: the fill is asked in chunks of at most this many frames, one static buffer for them.
#define HOST_AUDIO_CHUNK_FRAMES 1024
#define HOST_AUDIO_FRAME_BYTES 4 /* two int16_t: L, R */

// Main thread: the stream and its rate. The fill and its context are written by the main thread
// before the device's first resume (D-3) or under the stream's lock (D-4), and read by the
// callback under that lock.
static SDL_AudioStream *host_audio_stream;
static int host_audio_rate;
static HostAudioFill host_audio_fill;
static void *host_audio_ctx;
// D-2: rule 3 lifted by host_test_allow_audio; process-wide, false at start.
static bool host_audio_headless_allowed;
// D-6: the callback's buffer (one device, one callback thread at a time).
static int16_t host_audio_buffer[HOST_AUDIO_CHUNK_FRAMES * 2];

void host_audio_allow_headless(bool allow) { host_audio_headless_allowed = allow; }

// D-6: on SDL's audio thread, with the stream's lock held by SDL. SDL asks in whole source frames;
// a failed put ends the call, and SDL plays silence for what it lacks. It allocates nothing, logs
// nothing and calls no host function (TA-1.0.1.12 §4.1 Threads).
static void SDLCALL host_audio_callback(void *userdata, SDL_AudioStream *stream,
                                        int additional_amount, int total_amount)
{
    (void)userdata;
    (void)total_amount;
    HostAudioFill fill = host_audio_fill;
    if (fill == NULL) {
        return;
    }
    int frames = additional_amount / HOST_AUDIO_FRAME_BYTES;
    while (frames > 0) {
        int n = frames < HOST_AUDIO_CHUNK_FRAMES ? frames : HOST_AUDIO_CHUNK_FRAMES;
        fill(host_audio_ctx, host_audio_buffer, n);
        if (!SDL_PutAudioStreamData(stream, host_audio_buffer, n * HOST_AUDIO_FRAME_BYTES)) {
            return;
        }
        frames -= n;
    }
}

// D-3: the stream ends, audio stops, the fill goes; nothing without a stream.
void host_audio_close(void)
{
    if (host_audio_stream == NULL) {
        return;
    }
    SDL_DestroyAudioStream(host_audio_stream);
    host_audio_stream = NULL;
    host_audio_rate = 0;
    host_audio_fill = NULL;
    host_audio_ctx = NULL;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

// D-3: rule 4 without a stream. A failed SDL_InitSubSystem has undone itself; any later failure
// undoes the start, so the next call starts afresh, the driver included.
static bool host_audio_start(int sample_rate, HostAudioFill fill, void *ctx)
{
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        host_log("host_audio_open: no audio driver: %s", SDL_GetError());
        return false;
    }
    // The device starts paused, so no callback reads the fill before the resume.
    host_audio_fill = fill;
    host_audio_ctx = ctx;
    SDL_AudioSpec spec;
    SDL_zero(spec);
    spec.format = SDL_AUDIO_S16; // D-10: native-order 16 bits, as int16_t
    spec.channels = 2;
    spec.freq = sample_rate;
    host_audio_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
                                                  host_audio_callback, NULL);
    if (host_audio_stream == NULL) {
        host_log("host_audio_open: no device at %d Hz: %s", sample_rate, SDL_GetError());
    } else if (!SDL_ResumeAudioStreamDevice(host_audio_stream)) {
        host_log("host_audio_open: SDL_ResumeAudioStreamDevice failed: %s", SDL_GetError());
        SDL_DestroyAudioStream(host_audio_stream);
        host_audio_stream = NULL;
    }
    if (host_audio_stream == NULL) {
        host_audio_fill = NULL;
        host_audio_ctx = NULL;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    host_audio_rate = sample_rate;
    const char *driver = SDL_GetCurrentAudioDriver();
    host_log("host_audio_open: audio driver %s, %d Hz", driver != NULL ? driver : "?", sample_rate);
    return true;
}

bool host_audio_open(int sample_rate, HostAudioFill fill, void *ctx)
{
    // D-9: rules 1-3 log nothing.
    if (!host_is_up()) {
        return false;
    }
    if (host_time_is_virtual()) {
        return true;
    }
    if (host_is_headless() && !host_audio_headless_allowed) {
        return false;
    }
    if (host_audio_stream == NULL) {
        return host_audio_start(sample_rate, fill, ctx);
    }
    // D-4: the open device keeps its rate; the swap is under the lock.
    if (sample_rate != host_audio_rate) {
        host_log("host_audio_open: the device runs at %d Hz, not %d", host_audio_rate, sample_rate);
        return false;
    }
    SDL_LockAudioStream(host_audio_stream);
    host_audio_fill = fill;
    host_audio_ctx = ctx;
    SDL_UnlockAudioStream(host_audio_stream);
    return true;
}

// D-7: SDL's stream lock, recursive; nothing without a stream.
void host_audio_lock(void)
{
    if (host_audio_stream != NULL) {
        SDL_LockAudioStream(host_audio_stream);
    }
}

void host_audio_unlock(void)
{
    if (host_audio_stream != NULL) {
        SDL_UnlockAudioStream(host_audio_stream);
    }
}

// D-8: SDL's pause takes the device's lock, which its thread holds through each iteration, so no
// callback starts after it returns. Nothing resumes the device: virtual time is one-way.
void host_audio_pause(void)
{
    if (host_audio_stream != NULL && !SDL_PauseAudioStreamDevice(host_audio_stream)) {
        host_log("host_audio_pause: SDL_PauseAudioStreamDevice failed: %s", SDL_GetError());
    }
}
