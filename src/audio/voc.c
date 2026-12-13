// [DR-1.0.1 #370] The sample reader voc_parse (TA-1.0.1.12 §4.4, AD-11; coding plan CP_370 S7, D-9,
// D-10): a pure function over a whole file's bytes, views into them, nothing of its own on the heap
// and no static state. Port-only parse: SJ:formats/VOC.md#Layout.
#include "audio_internal.h"

#include <stdint.h>
#include <string.h>

enum {
    VOC_SIGNATURE = 20,      // "Creative Voice File" 1Ah
    VOC_HEADER = 0x1A,       // the least header size
    VOC_CHECK_BASE = 0x1234, // check = ~version + 1234h
    VOC_BLOCK_HEADER = 4,    // u8 type, u24 length
    VOC_SOUND = 1,           // the block type of a sound
    VOC_SOUND_HEADER = 2,    // its time constant and codec before the samples
};

static unsigned voc_le16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }

bool voc_parse(const void *data, size_t size, VocSample *out)
{
    const uint8_t *d = data;
    // Bounded by its own size; the analyzer asks for Annex K's memset_s (TA-1.0.1 AD-24).
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    memset(out, 0, sizeof *out);
    if (size < VOC_HEADER || memcmp(d, "Creative Voice File\x1A", VOC_SIGNATURE) != 0) {
        return false;
    }
    unsigned header = voc_le16(d + 0x14);
    unsigned version = voc_le16(d + 0x16);
    if (header < VOC_HEADER || header > size) {
        return false;
    }
    if (voc_le16(d + 0x18) != ((~version + VOC_CHECK_BASE) & 0xFFFFu)) {
        return false;
    }
    // At the header size, one sound block of codec 0 with at least one sample inside the file, then
    // the end byte 00 as the file's last byte (header bytes past 1Ah are skipped).
    const uint8_t *block = d + header;
    if (size - header < VOC_BLOCK_HEADER || block[0] != VOC_SOUND) {
        return false;
    }
    size_t n = block[1] | (size_t)block[2] << 8 | (size_t)block[3] << 16;
    if (n < VOC_SOUND_HEADER + 1 || n > size - header - VOC_BLOCK_HEADER || block[5] != 0) {
        return false;
    }
    size_t end = header + VOC_BLOCK_HEADER + n;
    if (size - end != 1 || d[end] != 0) {
        return false;
    }
    out->pcm = block + VOC_BLOCK_HEADER + VOC_SOUND_HEADER;
    out->count = (int)(n - VOC_SOUND_HEADER);
    // The rate of the time constant tc, as SJ ail_voc_rate_to_hz (CODE_19B2:0F49) computes it:
    // 1,000,000 / (256 - tc). The original's callers keep its low 16 bits, which differ above tc
    // 240; the shipped files' 131 and 166 lie below (CP_370 R-3).
    out->rate = 1000000 / (256 - block[4]);
    return true;
}
