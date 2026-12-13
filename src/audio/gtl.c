// [DR-1.0.1 #370] The timbre library's reader gtl_parse and gtl_find (TA-1.0.1.12 §4.4, AD-11,
// AD-12; coding plan CP_370 S6, D-8, D-10): pure functions over a whole file's bytes, views into
// them, nothing of their own on the heap and no static state. Port-only parse:
// SJ:formats/ADLIB.md#.AD: the Global Timbre Library.
#include "audio_internal.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

enum {
    GTL_ENTRY = 6,       // {u8 patch, u8 bank, u32 offset}
    GTL_TIMBRE = 14,     // a 2-operator timbre with its length word
    GTL_LENGTH = 0x0E,   // that length word
    GTL_END_BANK = 0xFF, // the bank byte that ends the header
};

static uint32_t gtl_le32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

bool gtl_parse(const void *data, size_t size, GtlLibrary *out)
{
    const uint8_t *d = data;
    // Bounded by its own size; the analyzer asks for Annex K's memset_s (TA-1.0.1 AD-24).
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    memset(out, 0, sizeof *out);
    // The header: entry i at 6i, 2 bytes needed to read its bank byte, 6 for an entry that is not
    // the end (D-8).
    size_t count = 0;
    for (;;) {
        size_t at = GTL_ENTRY * count;
        if (size - at < 2) {
            return false;
        }
        if (d[at + 1] == GTL_END_BANK) {
            break;
        }
        if (size - at < GTL_ENTRY || count == INT_MAX) {
            return false;
        }
        count++;
    }
    // Every entry's timbre: 14 bytes from its offset, with the length word 0Eh.
    for (size_t i = 0; i < count; i++) {
        uint32_t off = gtl_le32(d + GTL_ENTRY * i + 2);
        if (size < GTL_TIMBRE || off > size - GTL_TIMBRE) {
            return false;
        }
        if ((d[off] | d[off + 1] << 8) != GTL_LENGTH) {
            return false;
        }
    }
    out->data = d;
    out->size = size;
    out->count = (int)count;
    return true;
}

// Original: SJ mel_gtl_read_timbre (CODE_1BB6:00D4), its header scan: the first entry whose bank
// and patch match. Mel sign-extends both bytes before its compare, which no request (programs and
// keys below 80h, banks 0 and 127) can tell from this unsigned one (CP_370 R-4).
const uint8_t *gtl_find(const GtlLibrary *lib, uint8_t bank, uint8_t patch)
{
    for (int i = 0; i < lib->count; i++) {
        const uint8_t *entry = lib->data + (size_t)GTL_ENTRY * (size_t)i;
        if (entry[1] == bank && entry[0] == patch) {
            return lib->data + gtl_le32(entry + 2);
        }
    }
    return NULL;
}
