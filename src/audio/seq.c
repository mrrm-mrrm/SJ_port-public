// [DR-1.0.1 #371] The sequencer (TA-1.0.1.12 §4.5, AD-11; coding plan CP_371 S2, D-2 to D-6): a
// state machine over one song's EVNT bytes, all its state in the caller's Seq: no static state, no
// heap, no file, log or host call; it reaches the synth only through MusicSynth's event.
// Port-only: TA-1.0.1.12 §4.5 and SJ:formats/XMI.md; AIL 2.14's XMIDI.ASM is the behaviour the TA's
// words describe, and nothing of it is copied (AD-1). The sequencer of the shipped .ADV driver was
// never disassembled, so no function here names an original.
#include "audio_internal.h"

#include <stdint.h>

// D-5: every note of a song xmi_parse accepts finds a free slot.
_Static_assert(XMI_PEAK_MAX <= SEQ_NOTES,
               "an accepted song's notes must fit the sequencer's slots");

// A variable-length number at the read position, read to its first byte below 80h (D-4).
static uint32_t seq_number(Seq *q)
{
    uint32_t v = 0;
    uint8_t b;
    do {
        b = q->evnt[q->pos++];
        v = v << 7 | (b & 0x7Fu);
    } while (b >= 0x80);
    return v;
}

// One event to the synth, then to the observer with its tick (D-6).
static void seq_send(Seq *q, int tick, uint8_t status, uint8_t data1, uint8_t data2)
{
    MidiEvent ev = {status, data1, data2};
    q->synth->event(q->synth, &ev);
    if (q->observer.event != NULL) {
        q->observer.event(q->observer.ctx, tick, &ev);
    }
}

static void seq_note_off(Seq *q, int tick, SeqSlot *s)
{
    s->used = false;
    seq_send(q, tick, (uint8_t)(0x80 | s->channel), s->key, 0);
}

// The event whose status byte (80h or more) was just read (D-4 to D-6).
static void seq_event(Seq *q, int tick, uint8_t status)
{
    const uint8_t *e = q->evnt;
    switch (status & 0xF0) {
    case 0x90: {
        uint8_t key = e[q->pos];
        uint8_t velocity = e[q->pos + 1];
        q->pos += 2;
        uint32_t duration = seq_number(q);
        // The lowest free slot; with none, the note is dropped whole (D-5).
        for (int i = 0; i < SEQ_NOTES; i++) {
            SeqSlot *s = &q->slot[i];
            if (!s->used) {
                *s = (SeqSlot){true, (uint8_t)(status & 0x0F), key, (int)(duration - 1)};
                seq_send(q, tick, status, key, velocity);
                break;
            }
        }
        break;
    }
    case 0xB0:
        seq_send(q, tick, status, e[q->pos], e[q->pos + 1]);
        q->pos += 2;
        break;
    case 0xC0:
        seq_send(q, tick, status, e[q->pos], 0);
        q->pos += 1;
        break;
    default: { // FFh: type, size, the size's bytes
        uint8_t type = e[q->pos++];
        uint32_t size = seq_number(q);
        q->pos += size;
        if (type == 0x2F) {
            q->status = SEQ_DONE;
            if (q->observer.end != NULL) {
                q->observer.end(q->observer.ctx, tick);
            }
        }
        break;
    }
    }
}

void seq_start(Seq *q, const XmiSong *song, MusicSynth *synth, const SeqObserver *observer)
{
    *q = (Seq){0};
    q->evnt = song->evnt;
    q->status = SEQ_PLAYING;
    q->synth = synth;
    if (observer != NULL) {
        q->observer = *observer;
    }
}

void seq_service(Seq *q)
{
    if (q->status != SEQ_PLAYING) {
        return;
    }
    int tick = (int)q->services; // at most the end tick, an int, while playing (D-3)
    // 1. The slots, lowest first: a count below 0 is the Note Off.
    for (int i = 0; i < SEQ_NOTES; i++) {
        SeqSlot *s = &q->slot[i];
        if (s->used && --s->count < 0) {
            seq_note_off(q, tick, s);
        }
    }
    // 2. The interval; at 0 the events up to the next interval byte or the end.
    if (--q->interval <= 0) {
        while (q->status == SEQ_PLAYING) {
            uint8_t b = q->evnt[q->pos++];
            if (b < 0x80) {
                q->interval = b;
                break;
            }
            seq_event(q, tick, b);
        }
    }
    // 3. Every service that found the song playing counts, the done one too (D-3).
    q->services++;
}

int seq_stop(Seq *q)
{
    if (q->status != SEQ_PLAYING) {
        return -1;
    }
    int tick = (int)q->services;
    for (int i = 0; i < SEQ_NOTES; i++) {
        if (q->slot[i].used) {
            seq_note_off(q, tick, &q->slot[i]);
        }
    }
    q->status = SEQ_STOPPED;
    return tick;
}

SeqStatus seq_status(const Seq *q) { return q->status; }
