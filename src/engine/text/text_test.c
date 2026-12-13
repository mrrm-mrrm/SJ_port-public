// [DR-1.0.1 #77] Synthetic fonts for the unit tests and the probe (TA-1.0.1.3 §4.12, AD-13; coding
// plan CP_77 D-10). Widths and glyphs come from a formula of this file's own, seeded differently
// per font so the three differ; each width is 1-5 and each glyph byte stays within its width. No
// byte of a game font is copied or derived (REQ-1.0.1 NFR-7).
#include "engine/text/text_test.h"

#include "host/host.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

enum { GLYPHS = 96, HEADER = 98, MAX_HEIGHT = 6 };

static const struct {
    const char *name;
    uint8_t height;
    uint8_t seed;
} text_test_fonts[3] = {{"TINY.FNT", 5, 11}, {"NORMAL.FNT", 6, 29}, {"LARGE.FNT", 6, 53}};

// The file: height, row_bytes 1, the widths, the glyphs. Its size.
static size_t text_test_build(uint8_t *file, uint8_t height, uint8_t seed)
{
    file[0] = height;
    file[1] = 1;
    uint8_t *glyph = file + HEADER;
    for (unsigned i = 0; i < GLYPHS; i++) {
        unsigned width = 1 + (i * 7u + seed) % 5u;
        file[2 + i] = (uint8_t)width;
        uint8_t within = (uint8_t)(0xFFu << (8u - width));
        for (unsigned row = 0; row < height; row++) {
            *glyph++ = (uint8_t)(((i + 3u) * (row + seed) * 37u + seed) & within);
        }
    }
    return HEADER + (size_t)GLYPHS * height;
}

bool text_test_write_fonts(const char *folder)
{
    if (!host_make_dirs(folder)) {
        return false;
    }
    for (size_t f = 0; f < sizeof text_test_fonts / sizeof text_test_fonts[0]; f++) {
        static uint8_t file[HEADER + GLYPHS * MAX_HEIGHT];
        char path[1024];
        int n = snprintf(path, sizeof path, "%s/%s", folder, text_test_fonts[f].name);
        if (n < 0 || (size_t)n >= sizeof path) {
            return false;
        }
        size_t size = text_test_build(file, text_test_fonts[f].height, text_test_fonts[f].seed);
        if (!host_save_file(path, file, size)) {
            return false;
        }
    }
    return true;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
