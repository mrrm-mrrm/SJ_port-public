// [DR-1.0.1 #370] The song reader xmi_parse (TA-1.0.1.12 §4.4, AD-11; coding plan CP_370 S5, D-5 to
// D-7, D-10): a pure function over a whole file's bytes, views into them, nothing of its own on the
// heap and no static state. Port-only: SJ:formats/XMI.md#Layout; AIL's own reader is in its driver,
// never disassembled (TA-1.0.1.12 AD-1).
#include "audio_internal.h"

#include <stdint.h>
#include <string.h>

// One IFF chunk: its tag, its body's offset and its length.
typedef struct XmiChunk {
    const uint8_t *tag;
    size_t body;
    size_t size;
} XmiChunk;

static uint32_t xmi_be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static bool xmi_is(const uint8_t *p, const char *four) { return memcmp(p, four, 4) == 0; }

// The chunk at *pos of a level ending at end, *pos moved past it; false when its 8-byte header or
// its length passes end, or when it is a CAT or FORM shorter than its 4-byte kind (D-5).
static bool xmi_next_chunk(const uint8_t *d, size_t *pos, size_t end, XmiChunk *c)
{
    if (end - *pos < 8) {
        return false;
    }
    c->tag = d + *pos;
    c->body = *pos + 8;
    uint32_t n = xmi_be32(d + *pos + 4);
    if (n > end - c->body) {
        return false;
    }
    c->size = n;
    if ((xmi_is(c->tag, "CAT ") || xmi_is(c->tag, "FORM")) && n < 4) {
        return false;
    }
    *pos = c->body + n;
    return true;
}

// The first group chunk of that tag and kind in [pos, end); false when none is found before the
// level's end or a chunk before it is cut.
static bool xmi_find_group(const uint8_t *d, size_t pos, size_t end, const char *tag, XmiChunk *c)
{
    while (pos < end) {
        if (!xmi_next_chunk(d, &pos, end, c)) {
            return false;
        }
        if (xmi_is(c->tag, tag) && xmi_is(d + c->body, "XMID")) {
            return true;
        }
    }
    return false;
}

// A variable-length number of at most 4 bytes at *p (before n); false when cut or longer (D-6 (c)).
static bool xmi_vlq(const uint8_t *e, size_t n, size_t *p, uint32_t *value)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        if (*p >= n) {
            return false;
        }
        uint8_t b = e[(*p)++];
        v = v << 7 | (b & 0x7Fu);
        if (b < 0x80) {
            *value = v;
            return true;
        }
    }
    return false;
}

// count data bytes below 80h at *p (before n) into data; false when cut or one is 80h or more.
static bool xmi_data(const uint8_t *e, size_t n, size_t *p, int count, uint8_t *data)
{
    if (n - *p < (size_t)count) {
        return false;
    }
    for (int i = 0; i < count; i++) {
        data[i] = e[*p + (size_t)i];
        if (data[i] >= 0x80) {
            return false;
        }
    }
    *p += (size_t)count;
    return true;
}

// EVNT's walk to its first end of track (TA-1.0.1.12 §4.4; D-6, D-7): the end tick and the peak.
// The queue holds the end ticks of the notes still sounding; ticks never fall, so at a note at tick
// t every queued end at or before t has left, and the rest with the new note are the count.
static bool xmi_walk(const uint8_t *e, size_t n, int *end_tick, int *peak_notes)
{
    int64_t ends[XMI_PEAK_MAX];
    int queued = 0;
    int peak = 0;
    int64_t tick = 0;
    size_t p = 0;
    for (;;) {
        if (p >= n) {
            return false;
        }
        uint8_t status = e[p++];
        uint8_t data[2];
        if (status < 0x80) {
            if (status == 0) {
                return false;
            }
            tick += status;
            if (tick > INT32_MAX) {
                return false;
            }
            continue;
        }
        switch (status & 0xF0) {
        case 0x90: {
            uint32_t dur;
            if (!xmi_data(e, n, &p, 2, data) || !xmi_vlq(e, n, &p, &dur) || dur == 0) {
                return false;
            }
            int kept = 0;
            for (int i = 0; i < queued; i++) {
                if (ends[i] > tick) {
                    ends[kept++] = ends[i];
                }
            }
            if (kept + 1 > XMI_PEAK_MAX) {
                return false;
            }
            ends[kept] = tick + dur;
            queued = kept + 1;
            if (queued > peak) {
                peak = queued;
            }
            break;
        }
        case 0xB0:
            if (!xmi_data(e, n, &p, 2, data) || data[0] != 1) {
                return false;
            }
            break;
        case 0xC0:
            if (!xmi_data(e, n, &p, 1, data)) {
                return false;
            }
            break;
        default: {
            uint32_t len;
            if (status != 0xFF || p >= n) {
                return false;
            }
            uint8_t type = e[p++];
            if (!xmi_vlq(e, n, &p, &len) || len > n - p) {
                return false;
            }
            p += len;
            if (type == 0x2F) {
                *end_tick = (int)tick;
                *peak_notes = peak;
                return true;
            }
            break;
        }
        }
    }
}

bool xmi_parse(const void *data, size_t size, XmiSong *out)
{
    const uint8_t *d = data;
    // Bounded by its own size; the analyzer asks for Annex K's memset_s (TA-1.0.1 AD-24).
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    memset(out, 0, sizeof *out);
    XmiChunk cat;
    XmiChunk form;
    if (!xmi_find_group(d, 0, size, "CAT ", &cat) ||
        !xmi_find_group(d, cat.body + 4, cat.body + cat.size, "FORM", &form)) {
        return false;
    }
    // FORM XMID's children up to the first EVNT; the first TIMB before it (AIL stops at EVNT).
    const uint8_t *timb = NULL;
    int timb_count = 0;
    size_t pos = form.body + 4;
    size_t end = form.body + form.size;
    XmiChunk c;
    for (;;) {
        if (pos >= end || !xmi_next_chunk(d, &pos, end, &c)) {
            return false;
        }
        if (xmi_is(c.tag, "EVNT")) {
            break;
        }
        if (xmi_is(c.tag, "TIMB") && timb == NULL) {
            if (c.size < 2) {
                return false;
            }
            timb_count = d[c.body] | d[c.body + 1] << 8;
            if (2 + 2 * (size_t)timb_count > c.size) {
                return false;
            }
            timb = d + c.body + 2;
        }
    }
    XmiSong song = {d + c.body, c.size, timb, timb_count, 0, 0};
    if (!xmi_walk(song.evnt, song.evnt_size, &song.end_tick, &song.peak_notes)) {
        return false;
    }
    *out = song;
    return true;
}
