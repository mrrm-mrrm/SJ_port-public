// [DR-1.0.1 #54] engine/content: the LIB archives' entries (TA-1.0.1.2 §4.2 "LIB entries", §2
// Exact results, §12 seam 5; coding plan CP_54 D-8). The layout is SJ_decomp docs/formats/LIB.md
// "Layout", as tools/fmt/lib.py decodes it; content.lib proves every shipped entry against it.
// The archive is read whole through content_load at each call, and the entry's bytes are moved to
// the start of that block, so content_free frees every result alike. No v1.0 game function calls
// it: OTC's and SF3's readers keep the original's file-layer calls (TA-1.0.1 §4.1). Port-only
// platform code: no trace, main thread only (TA-1.0.1.2 §7).
#include "engine/content/content.h"
#include "content_internal.h"

#include "engine/trace/trace.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Every buffer call below is bounded by a length computed beside it; the analyzer asks for Annex
// K's _s functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// LIB.md: a tile is a 24 x 24 MSH image of 9 + 576 bytes (249h).
#define CONTENT_TILE_SIZE 585u
#define CONTENT_SLOT_EMPTY 0xFFFFFFFFu

// A u32 little-endian field.
static uint32_t content_u32le(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

// The archive's table slots by its final component's name, upper-cased: 0 for TILE<digits>.LIB
// (no table), 100 for STORY.LIB, 256 for any other name.
static size_t content_lib_slots(const char *lib)
{
    const char *base = strrchr(lib, '\\');
    base = base != NULL ? base + 1 : lib;
    char key[CONTENT_KEY_MAX];
    if (!content_upper(base, key, sizeof key)) {
        return 256;
    }
    if (strcmp(key, "STORY.LIB") == 0) {
        return 100;
    }
    if (strncmp(key, "TILE", 4) == 0 && key[4] >= '0' && key[4] <= '9') {
        const char *p = key + 4;
        while (*p >= '0' && *p <= '9') {
            p++;
        }
        if (strcmp(p, ".LIB") == 0) {
            return 0;
        }
    }
    return 256;
}

// D-8. The bounds are computed in size_t, which a uint16_t index times 585 cannot overflow.
ContentStatus content_lib_entry(const char *lib, uint16_t index, void **data, size_t *size)
{
    if (data != NULL) {
        *data = NULL;
    }
    if (size != NULL) {
        *size = 0;
    }
    if (lib == NULL || data == NULL || size == NULL) {
        return CONTENT_MISSING;
    }
    size_t slots = content_lib_slots(lib);
    void *block = NULL;
    size_t n = 0;
    ContentStatus status = content_load(lib, &block, &n);
    if (status != CONTENT_OK) {
        return status;
    }
    uint8_t *bytes = block;
    size_t start = 0;
    size_t end = 0;
    if (slots == 0) {
        start = (size_t)index * CONTENT_TILE_SIZE;
        end = start + CONTENT_TILE_SIZE;
        status = end <= n ? CONTENT_OK : CONTENT_MISSING;
    } else if (index >= slots) {
        status = CONTENT_MISSING;
    } else if (n < slots * 4) {
        SJ_LOG("content: %s is shorter than its %u-slot table", lib, (unsigned)slots);
        status = CONTENT_UNREADABLE;
    } else {
        uint32_t offset = content_u32le(bytes + (size_t)index * 4);
        if (offset == CONTENT_SLOT_EMPTY) {
            status = CONTENT_MISSING;
        } else {
            // The entry runs to the next used slot's offset, or to the end of the file.
            end = n;
            for (size_t i = (size_t)index + 1; i < slots; i++) {
                uint32_t next = content_u32le(bytes + i * 4);
                if (next != CONTENT_SLOT_EMPTY) {
                    end = next;
                    break;
                }
            }
            start = offset;
            if (start > n || end > n || end < start) {
                SJ_LOG("content: %s entry %u runs from %zu to %zu in %zu bytes", lib,
                       (unsigned)index, start, end, n);
                status = CONTENT_UNREADABLE;
            }
        }
    }
    if (status != CONTENT_OK) {
        content_free(block);
        return status;
    }
    memmove(bytes, bytes + start, end - start);
    *data = block;
    *size = end - start;
    return CONTENT_OK;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
