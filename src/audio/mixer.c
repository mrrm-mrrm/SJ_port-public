// [DR-1.0.1 #373] The effect channel, the mixer and the 120-Hz service (TA-1.0.1.12 §4.7, AD-6,
// AD-8, AD-9; coding plan CP_373 S2, D-1 to D-11). All its state is this file's statics, zero at
// the process's start: it takes no heap memory, reads no file, writes no log or trace row and calls
// no host function, so mixer_render may run as the fill (§4.1); it calls only the music synth's
// render and seq_service, whose own fill rules CP_371 and CP_372 settled. It takes no lock: its
// callers do (D-2). Its frames and its counter are the music's only clock in real time (AD-6);
// mixer_service's count is it in virtual time. Port-only: TA-1.0.1.12 §4.7 and
// SJ:formats/VOC.md#For the port; the original's digital driver mixed in the sound card, so no
// function here names an original.
#include "audio_internal.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    MIXER_GAIN_ONE = 256,     // the gains' unit: AUDIO_*_GAIN of 256
    MIXER_SAMPLE_ZERO = 128,  // an 8-bit unsigned sample's silence
    MIXER_SAMPLE_SCALE = 256, // 8 bits to 16
    MIXER_OUT_MIN = -32768,
    MIXER_OUT_MAX = 32767,
};

// D-1: the music (each pointer on its own), the effect and the counter (0 to AUDIO_RATE - 1
// between frames).
static Seq *mixer_seq;
static MusicSynth *mixer_synth;
static VocSample mixer_effect; // a copy; its bytes are the caller's
static bool mixer_effect_on;
static int64_t mixer_effect_frame; // n: the effect's next output frame, from 0
static int mixer_counter;

void mixer_set_music(Seq *seq, MusicSynth *synth)
{
    mixer_seq = seq;
    mixer_synth = synth;
}

void mixer_effect_start(const VocSample *sample)
{
    mixer_effect = *sample;
    mixer_effect_frame = 0;
    mixer_effect_on = true;
}

void mixer_effect_cut(void) { mixer_effect_on = false; }

// s(k): the k-th sample as a 16-bit value.
static int mixer_sample(int k)
{
    return (mixer_effect.pcm[k] - MIXER_SAMPLE_ZERO) * MIXER_SAMPLE_SCALE;
}

// D-5: the effect's value for this output frame, 0 without one; the effect ends at the first frame
// whose position i is not below count, and that frame has none. The products are 64-bit: n × rate
// passes 32 bits on a long effect, (b - a) × f already at 65,280 × 40,000.
static int mixer_effect_value(void)
{
    if (!mixer_effect_on) {
        return 0;
    }
    int64_t p = mixer_effect_frame * mixer_effect.rate;
    int64_t i = p / AUDIO_RATE;
    int64_t f = p % AUDIO_RATE;
    if (i >= mixer_effect.count) {
        mixer_effect_on = false;
        return 0;
    }
    int a = mixer_sample((int)i);
    int b = i + 1 < mixer_effect.count ? mixer_sample((int)i + 1) : a; // s(count) = s(count - 1)
    mixer_effect_frame++;
    return a + (int)((int64_t)(b - a) * f / AUDIO_RATE);
}

// D-7: one side of the mix, held to int16_t; the sum stays within ±12,353,536.
static int16_t mixer_side(int music, int effect)
{
    int v = (music * AUDIO_MUSIC_GAIN + effect * AUDIO_EFFECT_GAIN) / MIXER_GAIN_ONE;
    if (v > MIXER_OUT_MAX) {
        v = MIXER_OUT_MAX;
    } else if (v < MIXER_OUT_MIN) {
        v = MIXER_OUT_MIN;
    }
    return (int16_t)v;
}

void mixer_render(void *ctx, int16_t *stereo, int frames)
{
    (void)ctx;
    for (int k = 0; k < frames; k++) {
        int16_t *out = stereo + 2 * k;
        // D-7: one synth frame per output frame, so the service can fall between any two frames.
        if (mixer_synth != NULL) {
            mixer_synth->render(mixer_synth, out, 1);
        } else {
            out[0] = 0;
            out[1] = 0;
        }
        int effect = mixer_effect_value(); // Mel's centre: both sides
        out[0] = mixer_side(out[0], effect);
        out[1] = mixer_side(out[1], effect);
        // D-8: the service by frames, before the next frame.
        mixer_counter += AUDIO_TICK_HZ;
        if (mixer_counter >= AUDIO_RATE) {
            mixer_counter -= AUDIO_RATE;
            if (mixer_seq != NULL) {
                seq_service(mixer_seq);
            }
        }
    }
}

void mixer_service(int count)
{
    if (mixer_seq == NULL) {
        return;
    }
    for (int i = 0; i < count; i++) {
        seq_service(mixer_seq);
    }
}

void mixer_test_reset(void)
{
    mixer_seq = NULL;
    mixer_synth = NULL;
    mixer_effect = (VocSample){NULL, 0, 0};
    mixer_effect_on = false;
    mixer_effect_frame = 0;
    mixer_counter = 0;
}
