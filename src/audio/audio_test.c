// [DR-1.0.1 #374] Test support of module audio (TA-1.0.1.12 §4.10; coding plan CP_374 S3, D-12):
// the call hook's setter and three writers of built files, as engine/text's text_test.c writes its
// fonts. The files are this file's own formulas, not game data (REQ-1.0.1 NFR-7); their layouts are
// those test_xmi.c, test_gtl.c and test_voc.c build (SJ:formats/XMI.md#Layout,
// SJ:formats/ADLIB.md#.AD: the Global Timbre Library, SJ:formats/VOC.md#Layout).
// [DR-1.0.1 #377] audio_test_write_xmi: a song file with the caller's EVNT payload (coding plan
// CP_377 D-8).
#include "audio/audio_test.h"
#include "audio_internal.h"

#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

enum {
    TEST_INTERVAL_MAX = 0x7F, // the largest interval byte
    TEST_TIMBRE = 14,         // a timbre's bytes, its length word 0Eh first
    TEST_VOC_HEADER = 0x1A,   // the header's size
    TEST_PATH = 1024,
};

void audio_test_set_call_hook(void (*hook)(const AudioCall *call, void *ctx), void *ctx)
{
    mel_call_hook.fn = hook;
    mel_call_hook.ctx = ctx;
}

// dir made, then dir/name written with size bytes of data.
static bool test_save(const char *dir, const char *name, const uint8_t *data, size_t size)
{
    char path[TEST_PATH];
    int n = snprintf(path, sizeof path, "%s/%s", dir, name);
    return n >= 0 && (size_t)n < sizeof path && host_make_dirs(dir) &&
           host_save_file(path, data, size);
}

static void test_be32(uint8_t *p, size_t v)
{
    p[0] = (uint8_t)(v >> 24 & 0xFF);
    p[1] = (uint8_t)(v >> 16 & 0xFF);
    p[2] = (uint8_t)(v >> 8 & 0xFF);
    p[3] = (uint8_t)(v & 0xFF);
}

// A chunk's tag and its length at p; the header's size.
static size_t test_chunk(uint8_t *p, const char *tag, size_t length)
{
    memcpy(p, tag, 4);
    test_be32(p + 4, length);
    return 8;
}

// [DR-1.0.1 #377] CP_377 D-8: the layout of audio_test_write_song with the caller's EVNT payload.
bool audio_test_write_xmi(const char *dir, int song, const uint8_t *evnt, size_t evnt_size,
                          const uint8_t (*timb)[2], int count)
{
    if (dir == NULL || song < 0 || evnt == NULL || evnt_size == 0 || count < 0 ||
        (count > 0 && timb == NULL)) {
        return false;
    }
    size_t timb_size = count > 0 ? 2 + 2 * (size_t)count : 0;
    size_t form = 4 + (count > 0 ? 8 + timb_size : 0) + 8 + evnt_size;
    size_t cat = 4 + 8 + form;
    size_t size = 8 + cat;
    uint8_t *b = malloc(size);
    if (b == NULL) {
        return false;
    }
    size_t at = test_chunk(b, "CAT ", cat);
    memcpy(b + at, "XMID", 4);
    at += 4;
    at += test_chunk(b + at, "FORM", form);
    memcpy(b + at, "XMID", 4);
    at += 4;
    if (count > 0) {
        at += test_chunk(b + at, "TIMB", timb_size);
        b[at++] = (uint8_t)(count & 0xFF);
        b[at++] = (uint8_t)(count >> 8 & 0xFF);
        for (int i = 0; i < count; i++) {
            b[at++] = timb[i][0];
            b[at++] = timb[i][1];
        }
    }
    at += test_chunk(b + at, "EVNT", evnt_size);
    memcpy(b + at, evnt, evnt_size); // [DR-1.0.1 #377]
    at += evnt_size;
    char name[32];
    snprintf(name, sizeof name, "ST%d_GR1.XMI", song + 1);
    bool ok = test_save(dir, name, b, at);
    free(b);
    return ok;
}

// [DR-1.0.1 #377] CP_377 D-8: the payload built here, the file written by audio_test_write_xmi,
// its bytes as before.
bool audio_test_write_song(const char *dir, int song, int end_tick, const uint8_t (*timb)[2],
                           int count)
{
    if (dir == NULL || song < 0 || end_tick < 0 || count < 0 || (count > 0 && timb == NULL)) {
        return false;
    }
    size_t intervals = ((size_t)end_tick + TEST_INTERVAL_MAX - 1) / TEST_INTERVAL_MAX;
    size_t evnt = 2 + intervals + 3; // C0 patch, the intervals, FF 2F 00
    uint8_t *b = malloc(evnt);
    if (b == NULL) {
        return false;
    }
    size_t at = 0;
    b[at++] = 0xC0;
    b[at++] = count > 0 ? timb[0][0] : 0;
    for (int left = end_tick; left > 0; left -= TEST_INTERVAL_MAX) {
        b[at++] = (uint8_t)(left > TEST_INTERVAL_MAX ? TEST_INTERVAL_MAX : left);
    }
    b[at++] = 0xFF;
    b[at++] = 0x2F;
    b[at++] = 0x00;
    bool ok = audio_test_write_xmi(dir, song, b, at, timb, count);
    free(b);
    return ok;
}

bool audio_test_write_library(const char *dir, const uint8_t (*entries)[2], int count)
{
    if (dir == NULL || count < 0 || (count > 0 && entries == NULL)) {
        return false;
    }
    size_t base = 6 * (size_t)count + 2;
    size_t size = base + TEST_TIMBRE * (size_t)count;
    uint8_t *b = malloc(size);
    if (b == NULL) {
        return false;
    }
    for (int i = 0; i < count; i++) {
        size_t off = base + TEST_TIMBRE * (size_t)i;
        uint8_t *e = b + 6 * i;
        e[0] = entries[i][0];
        e[1] = entries[i][1];
        for (int k = 0; k < 4; k++) {
            e[2 + k] = (uint8_t)(off >> (8 * k) & 0xFF);
        }
        b[off] = TEST_TIMBRE;
        b[off + 1] = 0;
        for (size_t j = 2; j < TEST_TIMBRE; j++) {
            b[off + j] = (uint8_t)(i * 29 + (int)j * 7 + 3);
        }
    }
    b[6 * (size_t)count] = 0xFF;
    b[6 * (size_t)count + 1] = 0xFF;
    bool ok = test_save(dir, "STDPATCH.AD", b, size);
    free(b);
    return ok;
}

bool audio_test_write_sample(const char *dir, int sound, int count, uint8_t tc, uint8_t value)
{
    if (dir == NULL || sound < 0 || count < 1) {
        return false;
    }
    size_t n = (size_t)count + 2; // the block: time constant, codec, samples
    size_t size = TEST_VOC_HEADER + 4 + n + 1;
    uint8_t *b = malloc(size);
    if (b == NULL) {
        return false;
    }
    memcpy(b, "Creative Voice File\x1A", 20);
    b[0x14] = TEST_VOC_HEADER;
    b[0x15] = 0;
    b[0x16] = 0x0A; // version 010Ah
    b[0x17] = 0x01;
    b[0x18] = 0x29; // its check word 1129h
    b[0x19] = 0x11;
    uint8_t *block = b + TEST_VOC_HEADER;
    block[0] = 1;
    block[1] = (uint8_t)(n & 0xFF);
    block[2] = (uint8_t)(n >> 8 & 0xFF);
    block[3] = (uint8_t)(n >> 16 & 0xFF);
    block[4] = tc;
    block[5] = 0;
    memset(block + 6, value, (size_t)count);
    b[size - 1] = 0;
    char name[32];
    snprintf(name, sizeof name, "%d.VOC", sound);
    bool ok = test_save(dir, name, b, size);
    free(b);
    return ok;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
