// [DR-1.0.1 #79] anim.mda (TA-1.0.1.3 §4.7, AD-9, AD-12 (a), (d), (f), §8; TA-1.0.1 AD-22;
// GD:PD-14; coding plan CP_79 §4): the MDA player's loading, its readers of the BIOS tick count in
// virtual time, the RLE row and the delta records, anim_reset, the trace counts and the suite
// mda_dump against the pictures' oracle (tools/fmt_pictures.py, mda.py). Expected values are
// literals worked from CP_79 §2 and the disassembly, never computed through engine/anim. Files,
// frames and RLE sources are exact-size blocks, so a read past one is an ASan report.
// Deterministic, virtual time, host headless. Built a second time with ANIM_MDA_EXITS as
// test_anim_mda_exits, whose mda_exit cases end the process; CTest runs each through
// tests/app/expect_exit.cmake.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/files/files.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

static bool make_dir_of_save(const char *leaf, char *dir, size_t size)
{
    snprintf(dir, size, "%s/%s", SCRATCH, leaf);
    if (!host_make_dirs(dir)) {
        return false;
    }
    FilesPlaces places = {dir, dir};
    files_set_places(&places);
    return true;
}

static bool write_named(const char *dir, const char *name, const void *data, size_t n)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    return host_save_file(path, data, n);
}

#ifdef ANIM_MDA_EXITS

// A case ends the process through a fatal: CTest checks its exit code and stderr
// (tests/CMakeLists.txt). 99 means the call returned; 98 a broken fixture.
static char exit_dir[700];

static void exit_begin(const char *leaf)
{
    if (!host_init(true)) {
        exit(98);
    }
    draw_reset();
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    anim_reset();
    if (!make_dir_of_save(leaf, exit_dir, sizeof exit_dir)) {
        exit(98);
    }
}

// LOD-8: the file's own block cannot be had: file_load's error_exit(0x91D).
UTEST(mda_exit, LOD_8_load_no_memory)
{
    (void)utest_result;
    exit_begin("load_no_memory");
    static const uint8_t byte[1] = {1};
    if (!write_named(exit_dir, "X.MDA", byte, 1)) {
        exit(98);
    }
    mem_test_fail_alloc(1);
    mda_load("x", 0, 0);
    exit(99);
}

// LOD-9: a 0-byte file: mem_alloc gives NULL for a size of 0, file_load's error_exit(0x91D).
UTEST(mda_exit, LOD_9_load_empty)
{
    (void)utest_result;
    exit_begin("load_empty");
    static const uint8_t none[1] = {0};
    if (!write_named(exit_dir, "X.MDA", none, 0)) {
        exit(98);
    }
    mda_load("x", 0, 0);
    exit(99);
}

// LOD-10: an installation without SPHERE.MDA: the manifest name's FATAL_FILE inside file_open.
UTEST(mda_exit, LOD_10_load_manifest_missing)
{
    (void)utest_result;
    exit_begin("load_manifest_missing");
    char game[800];
    snprintf(game, sizeof game, "%s/game", exit_dir);
    if (!host_make_dirs(game) || !content_set_installation(game)) {
        exit(98);
    }
    mda_load("sphere", 0, 0);
    exit(99);
}

UTEST_STATE();

// A real box waits for OK: the fatal path needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_anim_mda_exits: run with SDL_VIDEO_DRIVER=dummy\n");
        return 1;
    }
    return utest_main(argc, argv);
}

#else

#ifndef FMT_PICTURES_OUT
#error "FMT_PICTURES_OUT names tools.fmt_pictures_dump's folder (tests/CMakeLists.txt)"
#endif

enum { PREFILL = 0xEE, NO_RECT = -7, N_UPDATE = 50 };

#define NSYM(a) (sizeof(a) / sizeof((a)[0]))

// -------------------------------------------------------------------------------- the fixtures

// The exact-size blocks of a case, freed by the next case's start.
static void *blocks_made[256];
static size_t blocks_made_n;

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    tick_reset();
    draw_reset();
    draw_test_fail_alloc(0);
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    anim_reset();
    for (size_t i = 0; i < blocks_made_n; i++) {
        free(blocks_made[i]);
    }
    blocks_made_n = 0;
    return true;
}

// An exact-size block of n bytes.
static uint8_t *block_new(size_t n)
{
    uint8_t *block = malloc(n);
    if (block == NULL || blocks_made_n >= NSYM(blocks_made)) {
        exit(98);
    }
    blocks_made[blocks_made_n++] = block;
    return block;
}

// An exact-size copy of n bytes.
static uint8_t *block_of(const uint8_t *bytes, size_t n)
{
    uint8_t *block = block_new(n);
    memcpy(block, bytes, n);
    return block;
}

// The bytes of a brace list, as block_of's two arguments.
#define BYTES(...) (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__})

// One row or one delta frame from an exact-size copy of the listed bytes.
#define ROW(x, y, count, ...) mda_draw_rle_row(block_of(BYTES(__VA_ARGS__)), (x), (y), (count))
#define DELTA(x, y, ...) mda_draw_delta(block_of(BYTES(__VA_ARGS__)), (x), (y))

// F-A (46 bytes): 3 x 2, 4 frames, delay 5.
static const uint8_t F_A[46] = {
    'T',  'W',  'D',  'L',  3,    0,    2,    0,    4,    0,    5,    0,    0x1C, 0,    0,    0,
    0x21, 0,    0,    0,    0x27, 0,    0,    0,    0x28, 0,    0,    0,    0x01, 0x02, 0x03, 0xC3,
    0x07, 0x03, 0x00, 0x00, 0x01, 0x11, 0xFF, 0xFF, 0x02, 0x01, 0x01, 0x01, 0x44, 0xFF};

// F-B (27 bytes): 1 x 1, 2 frames, delay 1.
static const uint8_t F_B[27] = {'T', 'W', 'D',  'L',  1,    0,    1,    0,    2,
                                0,   1,   0,    0x14, 0,    0,    0,    0x15, 0,
                                0,   0,   0x05, 0x02, 0x00, 0x00, 0x01, 0x66, 0xFF};

static uint8_t *fa(void) { return block_of(F_A, sizeof F_A); }

static uint8_t *fb(void) { return block_of(F_B, sizeof F_B); }

// F-ANIM(data, x, y, frame, delay, next).
static MDA_ANIM fanim(uint8_t *data, int16_t x, int16_t y, int16_t frame, uint16_t delay,
                      uint32_t next)
{
    MDA_ANIM a;
    a.data = data;
    a.x = x;
    a.y = y;
    a.frame = frame;
    a.delay = delay;
    a.next_tick = next;
    return a;
}

// A block with a one-offset table and the key frame right after it (mda_start reads only
// offset[0]).
static uint8_t *key_block(uint16_t w, uint16_t h, const uint8_t *key, size_t key_n)
{
    uint8_t *b = block_new(16 + key_n);
    memcpy(b, "TWDL", 4);
    b[4] = (uint8_t)(w & 0xFF);
    b[5] = (uint8_t)(w >> 8);
    b[6] = (uint8_t)(h & 0xFF);
    b[7] = (uint8_t)(h >> 8);
    b[8] = 1;
    b[9] = 0;
    b[10] = 0;
    b[11] = 0;
    b[12] = 16;
    b[13] = 0;
    b[14] = 0;
    b[15] = 0;
    memcpy(b + 16, key, key_n);
    return b;
}

// F-FILE: bytes saved as X.MDA in a new scratch save folder.
static bool file_fixture(const char *leaf, const uint8_t *bytes, size_t n, char *dir, size_t size)
{
    return make_dir_of_save(leaf, dir, size) && write_named(dir, "X.MDA", bytes, n);
}

// ---------------------------------------------------------------------------------- the target

static DRAWBUF *tgt_make(int16_t w, int16_t h, int16_t mx, int16_t my)
{
    POINT pos = {0, 0};
    POINT margin = {mx, my};
    DRAWBUF *tgt = drawbuf_create(w, h, 0, N_UPDATE, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    memset(tgt->bits, PREFILL, (size_t)g_gfx_target_stride * (size_t)g_gfx_target_rows);
    drawbuf_present();
    return tgt;
}

static uint8_t want[70000];

static size_t want_size(void) { return (size_t)g_gfx_target_stride * (size_t)g_gfx_target_rows; }

static void want_clear(void) { memset(want, PREFILL, want_size()); }

static void want_byte(size_t off, uint8_t v) { want[off] = v; }

// Bytes first..last of the bitmap.
static void want_bytes(size_t first, size_t last, uint8_t v)
{
    for (size_t off = first; off <= last; off++) {
        want[off] = v;
    }
}

static bool target_is_want(void) { return memcmp(g_gfx_target_bits, want, want_size()) == 0; }

static int pending(const DRAWBUF *db)
{
    int n = 0;
    for (int i = 0; i < db->n_update; i++) {
        n += db->update[i].flag != 0;
    }
    return n;
}

// Clean marks, by hand: drawbuf_present would wait and move time.
static void marks_clear(void)
{
    for (int i = 0; i < g_drawbuf_current->n_update; i++) {
        g_drawbuf_current->update[i].flag = 0;
    }
}

// Exactly one pending mark, this one.
static bool one_mark(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    const DRAWBUF *db = g_drawbuf_current;
    if (pending(db) != 1) {
        return false;
    }
    for (int i = 0; i < db->n_update; i++) {
        if (db->update[i].flag != 0) {
            const RECT *r = &db->update[i].r;
            return r->x1 == x1 && r->y1 == y1 && r->x2 == x2 && r->y2 == y2;
        }
    }
    return false;
}

static void rect_off(void) { g_mda_dirty_rect = (RECT){NO_RECT, NO_RECT, NO_RECT, NO_RECT}; }

// The rows' defaults: the bitmap and the model at the prefill, colour 1234h, the rect off, no mark.
static void model_reset(void)
{
    memset(g_gfx_target_bits, PREFILL, want_size());
    want_clear();
    gfx_set_color(0x1234);
    rect_off();
    marks_clear();
}

// A case on T(w, h) with margins (mx, my).
static bool case_start(int16_t w, int16_t h, int16_t mx, int16_t my)
{
    if (!start()) {
        return false;
    }
    tgt_make(w, h, mx, my);
    model_reset();
    return true;
}

#define T16() ASSERT_TRUE(case_start(16, 8, 0, 0))
#define T320() ASSERT_TRUE(case_start(320, 200, 0, 0))
#define TM() ASSERT_TRUE(case_start(16, 8, 4, 2))

#define EXPECT_RECT(a, b, c, d)                                                                    \
    do {                                                                                           \
        EXPECT_EQ((int)(a), (int)g_mda_dirty_rect.x1);                                             \
        EXPECT_EQ((int)(b), (int)g_mda_dirty_rect.y1);                                             \
        EXPECT_EQ((int)(c), (int)g_mda_dirty_rect.x2);                                             \
        EXPECT_EQ((int)(d), (int)g_mda_dirty_rect.y2);                                             \
    } while (0)

#define EXPECT_RECT_OFF() EXPECT_RECT(NO_RECT, NO_RECT, NO_RECT, NO_RECT)

#define EXPECT_ANIM(a, f, n)                                                                       \
    do {                                                                                           \
        EXPECT_EQ((int)(f), (int)(a).frame);                                                       \
        EXPECT_EQ((uint32_t)(n), (a).next_tick);                                                   \
    } while (0)

// at_ms(m): virtual time to m ms, whose BIOS tick the row names.
static bool at_ms(uint64_t m, uint32_t tick)
{
    host_advance_to_ns(m * 1000000ULL);
    return bios_ticks() == tick;
}

#define AT_MS(m, tick) ASSERT_TRUE(at_ms((m), (tick)))

// What "no change" compares.
static uint8_t snap_bits[70000];
static DRAWBUF_UPDATE snap_update[N_UPDATE];
static RECT snap_rect;
static MDA_ANIM snap_anim;
static int snap_pending;

static void snap_take(const MDA_ANIM *a)
{
    memcpy(snap_bits, g_gfx_target_bits, want_size());
    memcpy(snap_update, g_drawbuf_current->update, sizeof snap_update);
    snap_rect = g_mda_dirty_rect;
    snap_anim = *a;
    snap_pending = pending(g_drawbuf_current);
}

static bool snap_same(const MDA_ANIM *a)
{
    bool marks = pending(g_drawbuf_current) == snap_pending;
    for (int i = 0; i < N_UPDATE; i++) {
        const DRAWBUF_UPDATE *u = &g_drawbuf_current->update[i];
        marks = marks && u->flag == snap_update[i].flag && u->r.x1 == snap_update[i].r.x1 &&
                u->r.y1 == snap_update[i].r.y1 && u->r.x2 == snap_update[i].r.x2 &&
                u->r.y2 == snap_update[i].r.y2;
    }
    return marks && memcmp(snap_bits, g_gfx_target_bits, want_size()) == 0 &&
           g_mda_dirty_rect.x1 == snap_rect.x1 && g_mda_dirty_rect.y1 == snap_rect.y1 &&
           g_mda_dirty_rect.x2 == snap_rect.x2 && g_mda_dirty_rect.y2 == snap_rect.y2 &&
           a->frame == snap_anim.frame && a->next_tick == snap_anim.next_tick &&
           a->delay == snap_anim.delay && a->x == snap_anim.x && a->y == snap_anim.y &&
           a->data == snap_anim.data;
}

// An update that must change nothing.
#define EXPECT_UPDATE_NO_CHANGE(a)                                                                 \
    do {                                                                                           \
        snap_take(&(a));                                                                           \
        mda_update(&(a));                                                                          \
        EXPECT_TRUE(snap_same(&(a)));                                                              \
    } while (0)

// F-A's key frame at (2, 3) on T16, in the model.
static void want_key_at_2_3(void)
{
    want_byte(50, 0x01);
    want_byte(51, 0x02);
    want_byte(52, 0x03);
    want_bytes(66, 68, 0x07);
}

// ------------------------------------------------------------------------------------ mda_load

UTEST(mda, LOD_1_loads_the_file)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(file_fixture("lod1", F_A, sizeof F_A, dir, sizeof dir));
    size_t live = mem_test_live();
    MDA_ANIM *a = mda_load("x", 11, 13);
    ASSERT_TRUE(a != NULL);
    ASSERT_TRUE(a->data != NULL);
    EXPECT_EQ(0, memcmp(a->data, F_A, sizeof F_A));
    EXPECT_EQ(11, a->x);
    EXPECT_EQ(13, a->y);
    EXPECT_EQ(0, a->frame);
    EXPECT_EQ(5, a->delay);
    EXPECT_EQ(0u, a->next_tick);
    EXPECT_EQ(live + 2, mem_test_live());
}

UTEST(mda, LOD_2_delay_low_byte_first)
{
    ASSERT_TRUE(start());
    uint8_t file[sizeof F_A];
    memcpy(file, F_A, sizeof F_A);
    file[0x0A] = 0x34;
    file[0x0B] = 0x12;
    char dir[700];
    ASSERT_TRUE(file_fixture("lod2", file, sizeof file, dir, sizeof dir));
    MDA_ANIM *a = mda_load("x", 1, 2);
    ASSERT_TRUE(a != NULL);
    EXPECT_EQ(0x1234, a->delay);
}

UTEST(mda, LOD_3_extension_always_appended)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(file_fixture("lod3", F_A, sizeof F_A, dir, sizeof dir));
    size_t live = mem_test_live();
    EXPECT_TRUE(mda_load("x.mda", 1, 2) == NULL);
    EXPECT_EQ(live, mem_test_live());
}

UTEST(mda, LOD_4_name_past_the_original_buffer)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(make_dir_of_save("lod4", dir, sizeof dir));
    char art[800];
    snprintf(art, sizeof art, "%s/ART", dir);
    ASSERT_TRUE(host_make_dirs(art));
    ASSERT_TRUE(write_named(dir, "ART/ABCDEFGH.MDA", F_A, sizeof F_A));
    size_t live = mem_test_live();
    MDA_ANIM *a = mda_load("ART\\ABCDEFGH", 1, 2);
    ASSERT_TRUE(a != NULL);
    EXPECT_EQ(1, a->x);
    EXPECT_EQ(2, a->y);
    EXPECT_EQ(live + 2, mem_test_live());
}

UTEST(mda, LOD_5_name_of_300_characters)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(make_dir_of_save("lod5", dir, sizeof dir));
    char name[301];
    memset(name, 'a', 300);
    name[300] = '\0';
    size_t live = mem_test_live();
    EXPECT_TRUE(mda_load(name, 1, 2) == NULL);
    EXPECT_EQ(live, mem_test_live());
}

UTEST(mda, LOD_6_missing_file)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(make_dir_of_save("lod6", dir, sizeof dir));
    size_t live = mem_test_live();
    EXPECT_TRUE(mda_load("nofile", 1, 2) == NULL);
    EXPECT_EQ(live, mem_test_live());
}

UTEST(mda, LOD_7_no_memory_for_the_player)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(file_fixture("lod7", F_A, sizeof F_A, dir, sizeof dir));
    size_t live = mem_test_live();
    mem_test_fail_alloc(2);
    MDA_ANIM *a = mda_load("x", 1, 2);
    mem_test_fail_alloc(0);
    EXPECT_TRUE(a == NULL);
    EXPECT_EQ(live, mem_test_live());
}

// ------------------------------------------------------------------------------------ mda_free

UTEST(mda, FRE_1_frees_both_blocks)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(file_fixture("fre1", F_A, sizeof F_A, dir, sizeof dir));
    size_t live = mem_test_live();
    MDA_ANIM *a = mda_load("x", 1, 2);
    ASSERT_TRUE(a != NULL);
    ASSERT_EQ(live + 2, mem_test_live());
    mda_free(a);
    EXPECT_EQ(live, mem_test_live());
}

UTEST(mda, FRE_2_the_other_stays)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(file_fixture("fre2", F_A, sizeof F_A, dir, sizeof dir));
    MDA_ANIM *one = mda_load("x", 1, 2);
    MDA_ANIM *other = mda_load("x", 3, 4);
    ASSERT_TRUE(one != NULL && other != NULL);
    size_t live = mem_test_live();
    mda_free(one);
    EXPECT_EQ(live - 2, mem_test_live());
    EXPECT_EQ(0, memcmp(other->data, F_A, sizeof F_A));
}

// ------------------------------------------------------------------------------- mda_set_delay

UTEST(mda, DLY_1_sets_delay_and_next)
{
    T16();
    AT_MS(220, 4);
    uint8_t *data = fa();
    MDA_ANIM a = fanim(data, 2, 3, 2, 5, 99);
    mda_set_delay(&a, 3);
    EXPECT_EQ(3, a.delay);
    EXPECT_EQ(7u, a.next_tick);
    EXPECT_TRUE(a.data == data);
    EXPECT_EQ(2, a.x);
    EXPECT_EQ(3, a.y);
    EXPECT_EQ(2, a.frame);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0, pending(g_drawbuf_current));
}

UTEST(mda, DLY_2_zero_ticks)
{
    T16();
    AT_MS(220, 4);
    MDA_ANIM a = fanim(fa(), 2, 3, 1, 5, 99);
    mda_set_delay(&a, 0);
    EXPECT_EQ(0, a.delay);
    EXPECT_EQ(4u, a.next_tick);
    mda_update(&a);
    EXPECT_ANIM(a, 2, 4);
    want_byte(50, 0x11);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, DLY_3_no_16_bit_narrowing)
{
    T16();
    AT_MS(220, 4);
    MDA_ANIM a = fanim(fa(), 2, 3, 1, 5, 99);
    mda_set_delay(&a, 0xFFFF);
    EXPECT_EQ(0xFFFF, a.delay);
    EXPECT_EQ(65539u, a.next_tick);
    AT_MS(3599755, 65538);
    EXPECT_UPDATE_NO_CHANGE(a);
    AT_MS(3599756, 65539);
    mda_update(&a);
    EXPECT_ANIM(a, 2, 131074);
}

UTEST(mda, DLY_4_before_the_first_update)
{
    T16();
    AT_MS(220, 4);
    MDA_ANIM a = fanim(fa(), 2, 3, 0, 5, 99);
    mda_set_delay(&a, 3);
    AT_MS(275, 5);
    mda_update(&a);
    EXPECT_ANIM(a, 1, 8);
    want_key_at_2_3();
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, DLY_5_shortens_a_running_wait)
{
    T16();
    AT_MS(110, 2);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 5, 99);
    mda_start(&a);
    ASSERT_EQ(7u, a.next_tick);
    AT_MS(220, 4);
    mda_set_delay(&a, 2);
    EXPECT_EQ(2, a.delay);
    EXPECT_EQ(6u, a.next_tick);
    AT_MS(329, 5);
    EXPECT_UPDATE_NO_CHANGE(a);
    AT_MS(330, 6);
    mda_update(&a);
    EXPECT_ANIM(a, 2, 8);
}

UTEST(mda, DLY_6_touches_nothing_else)
{
    T16();
    AT_MS(220, 4);
    MDA_ANIM a = fanim(fa(), 2, 3, 2, 5, 99);
    uint64_t t = host_time_ns();
    mda_set_delay(&a, 2);
    EXPECT_EQ(t, host_time_ns());
    EXPECT_EQ(0x1234, g_gfx_color);
    EXPECT_RECT_OFF();
}

// ----------------------------------------------------------------------------------- mda_start

UTEST(mda, STA_1_key_frame)
{
    T16();
    AT_MS(385, 7);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 5, 99);
    mda_start(&a);
    want_key_at_2_3();
    EXPECT_TRUE(target_is_want());
    EXPECT_TRUE(one_mark(2, 3, 4, 4));
    EXPECT_ANIM(a, 1, 12);
}

UTEST(mda, STA_2_again_redraws_the_key)
{
    T16();
    AT_MS(110, 2);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 5, 99);
    mda_start(&a);
    AT_MS(385, 7);
    mda_update(&a);
    ASSERT_EQ(2, a.frame);
    ASSERT_EQ(0x11, g_gfx_target_bits[50]);
    AT_MS(495, 9);
    mda_start(&a);
    want_key_at_2_3();
    EXPECT_TRUE(target_is_want());
    EXPECT_ANIM(a, 1, 14);
}

UTEST(mda, STA_3_offset_of_the_key)
{
    T16();
    uint8_t *b = block_new(sizeof F_A + 4);
    memcpy(b, F_A, 28);
    b[0x0C] = 0x20;
    b[0x10] = 0x25;
    b[0x14] = 0x2B;
    b[0x18] = 0x2C;
    memset(b + 28, 0x9D, 4);
    memcpy(b + 32, F_A + 28, sizeof F_A - 28);
    MDA_ANIM a = fanim(b, 2, 3, 3, 5, 99);
    mda_start(&a);
    want_key_at_2_3();
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, STA_4_offset_high_word)
{
    T16();
    uint8_t *b = block_new(65792);
    memset(b, 0x9D, 65792);
    memcpy(b, F_A, 12);
    b[0x0C] = 0x05;
    b[0x0D] = 0x00;
    b[0x0E] = 0x01;
    b[0x0F] = 0x00;
    memcpy(b + 0x10005, F_A + 28, 5);
    MDA_ANIM a = fanim(b, 2, 3, 3, 5, 99);
    mda_start(&a);
    want_key_at_2_3();
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, STA_5_width_high_byte)
{
    T320();
    uint8_t *b =
        key_block(0x0103, 1, BYTES(0xFF, 0x22, 0xFF, 0x22, 0xFF, 0x22, 0xFF, 0x22, 0xC7, 0x22));
    MDA_ANIM a = fanim(b, 0, 0, 3, 5, 99);
    mda_start(&a);
    want_bytes(0, 258, 0x22);
    EXPECT_TRUE(target_is_want());
    EXPECT_TRUE(one_mark(0, 0, 258, 0));
}

UTEST(mda, STA_6_height_high_byte)
{
    T16();
    uint8_t key[256];
    memset(key, 0x0A, sizeof key);
    uint8_t *b = key_block(1, 0x0100, key, sizeof key);
    MDA_ANIM a = fanim(b, 1, 0, 3, 5, 99);
    mda_start(&a);
    for (size_t row = 0; row < 8; row++) {
        want_byte(row * 16 + 1, 0x0A);
    }
    EXPECT_TRUE(target_is_want());
    EXPECT_TRUE(one_mark(1, 0, 1, 7));
}

UTEST(mda, STA_7_sums_wrap_at_16_bits)
{
    T16();
    MDA_ANIM a = fanim(fa(), 2, 32767, 3, 5, 99);
    mda_start(&a);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0, pending(g_drawbuf_current));
    EXPECT_EQ(1, a.frame);

    model_reset();
    MDA_ANIM b = fanim(fa(), 32767, 0, 3, 5, 99);
    mda_start(&b);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0, pending(g_drawbuf_current));
    EXPECT_EQ(1, b.frame);
}

UTEST(mda, STA_8_margins)
{
    TM();
    MDA_ANIM a = fanim(fa(), 1, 1, 3, 5, 99);
    mda_start(&a);
    want_byte(25, 0x01);
    want_byte(26, 0x02);
    want_byte(27, 0x03);
    want_bytes(49, 51, 0x07);
    EXPECT_TRUE(target_is_want());
    EXPECT_TRUE(one_mark(5, 3, 7, 4));
}

UTEST(mda, STA_9_delay_zero)
{
    T16();
    AT_MS(165, 3);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 0, 99);
    mda_start(&a);
    EXPECT_ANIM(a, 1, 3);
}

UTEST(mda, STA_10_past_the_bitmap)
{
    T16();
    MDA_ANIM a = fanim(fa(), 14, 6, 3, 5, 99);
    mda_start(&a);
    want_byte(110, 0x01);
    want_byte(111, 0x02);
    want_byte(112, 0x03);
    want_bytes(126, 127, 0x07);
    EXPECT_TRUE(target_is_want());
    EXPECT_TRUE(one_mark(14, 6, 15, 7));
}

UTEST(mda, STA_11_touches_nothing_else)
{
    T16();
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 5, 99);
    uint64_t t = host_time_ns();
    mda_start(&a);
    EXPECT_EQ(t, host_time_ns());
    EXPECT_EQ(0x1234, g_gfx_color);
    EXPECT_RECT_OFF();
}

UTEST(mda, STA_12_no_target)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(g_gfx_target_bits == NULL);
    AT_MS(110, 2);
    uint8_t *data = fa();
    MDA_ANIM a = fanim(data, 2, 3, 3, 5, 99);
    mda_start(&a);
    EXPECT_ANIM(a, 1, 7);
    rect_off();
    mda_draw_delta(data + 0x21, 2, 3);
    EXPECT_RECT(0, 0, 2, 3);
}

// ---------------------------------------------------------------------------------- mda_update

// UPD-1's steps: F-A as an F-ANIM at (2, 3) on T16, key drawn by mda_update at tick 2, marks clean.
static bool upd_started(MDA_ANIM *a)
{
    if (!case_start(16, 8, 0, 0) || !at_ms(110, 2)) {
        return false;
    }
    *a = fanim(fa(), 2, 3, 0, 5, 999);
    mda_update(a);
    want_key_at_2_3();
    marks_clear();
    return a->frame == 1 && a->next_tick == 7 && target_is_want();
}

UTEST(mda, UPD_1_frame_zero_is_mda_start)
{
    ASSERT_TRUE(case_start(16, 8, 0, 0));
    AT_MS(110, 2);
    MDA_ANIM a = fanim(fa(), 2, 3, 0, 5, 999);
    mda_update(&a);
    want_key_at_2_3();
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x01, g_gfx_target_bits[50]);
    EXPECT_TRUE(one_mark(2, 3, 4, 4));
    EXPECT_ANIM(a, 1, 7);
}

UTEST(mda, UPD_2_before_the_tick)
{
    MDA_ANIM a;
    ASSERT_TRUE(upd_started(&a));
    AT_MS(384, 6);
    EXPECT_UPDATE_NO_CHANGE(a);
}

UTEST(mda, UPD_3_at_the_tick)
{
    MDA_ANIM a;
    ASSERT_TRUE(upd_started(&a));
    AT_MS(385, 7);
    mda_update(&a);
    want_byte(50, 0x11);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(2, 3, 2, 3);
    EXPECT_TRUE(one_mark(2, 3, 2, 3));
    EXPECT_EQ(0x0011, g_gfx_color);
    EXPECT_ANIM(a, 2, 12);
}

UTEST(mda, UPD_4_late_no_catch_up)
{
    MDA_ANIM a;
    ASSERT_TRUE(upd_started(&a));
    AT_MS(495, 9);
    mda_update(&a);
    EXPECT_ANIM(a, 2, 14);
}

UTEST(mda, UPD_5_second_call_same_ms)
{
    MDA_ANIM a;
    ASSERT_TRUE(upd_started(&a));
    AT_MS(385, 7);
    mda_update(&a);
    ASSERT_EQ(2, a.frame);
    EXPECT_UPDATE_NO_CHANGE(a);
}

// UPD-6's steps: frame 1's delta at tick 7, marks clean.
static bool upd_at_frame_2(MDA_ANIM *a)
{
    if (!upd_started(a) || !at_ms(385, 7)) {
        return false;
    }
    mda_update(a);
    want_byte(50, 0x11);
    marks_clear();
    return a->frame == 2 && a->next_tick == 12 && target_is_want();
}

UTEST(mda, UPD_6_lone_ff_frame)
{
    MDA_ANIM a;
    ASSERT_TRUE(upd_at_frame_2(&a));
    AT_MS(660, 12);
    mda_update(&a);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0, pending(g_drawbuf_current));
    EXPECT_RECT(2, 3, 2, 3);
    EXPECT_ANIM(a, 3, 17);
}

// UPD-7's steps: the lone FFh at tick 12.
static bool upd_at_frame_3(MDA_ANIM *a)
{
    if (!upd_at_frame_2(a) || !at_ms(660, 12)) {
        return false;
    }
    mda_update(a);
    return a->frame == 3 && a->next_tick == 17;
}

UTEST(mda, UPD_7_last_frame_wraps_to_1)
{
    MDA_ANIM a;
    ASSERT_TRUE(upd_at_frame_3(&a));
    AT_MS(934, 17);
    mda_update(&a);
    want_byte(67, 0x44);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(3, 4, 3, 4);
    EXPECT_TRUE(one_mark(3, 4, 3, 4));
    EXPECT_ANIM(a, 1, 22);
}

UTEST(mda, UPD_8_frame_1_again_key_not_redrawn)
{
    MDA_ANIM a;
    ASSERT_TRUE(upd_at_frame_3(&a));
    AT_MS(934, 17);
    mda_update(&a);
    want_byte(67, 0x44);
    ASSERT_EQ(1, a.frame);
    marks_clear();
    g_gfx_target_bits[50] = 0x99;
    AT_MS(1209, 22);
    mda_update(&a);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x11, g_gfx_target_bits[50]);
    EXPECT_EQ(0x44, g_gfx_target_bits[67]);
    EXPECT_RECT(2, 3, 2, 3);
    EXPECT_TRUE(one_mark(2, 3, 2, 3));
    EXPECT_ANIM(a, 2, 27);
}

UTEST(mda, UPD_9_two_frames_stay_on_1)
{
    T16();
    AT_MS(165, 3);
    MDA_ANIM a = fanim(fb(), 2, 3, 1, 1, 3);
    mda_update(&a);
    want_byte(50, 0x66);
    EXPECT_TRUE(target_is_want());
    EXPECT_ANIM(a, 1, 4);
    g_gfx_target_bits[50] = 0x99;
    AT_MS(220, 4);
    mda_update(&a);
    EXPECT_TRUE(target_is_want());
    EXPECT_ANIM(a, 1, 5);
}

UTEST(mda, UPD_10_delay_zero_every_call)
{
    T16();
    AT_MS(220, 4);
    MDA_ANIM a = fanim(fa(), 2, 3, 1, 0, 999);
    mda_update(&a);
    EXPECT_ANIM(a, 2, 4);
    EXPECT_EQ(1, pending(g_drawbuf_current));
    mda_update(&a);
    EXPECT_ANIM(a, 3, 4);
    EXPECT_EQ(1, pending(g_drawbuf_current));
    mda_update(&a);
    EXPECT_ANIM(a, 1, 4);
    EXPECT_EQ(2, pending(g_drawbuf_current));
}

UTEST(mda, UPD_11_margins)
{
    TM();
    AT_MS(385, 7);
    MDA_ANIM a = fanim(fa(), 1, 1, 3, 5, 7);
    mda_update(&a);
    want_byte(50, 0x44);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(2, 2, 2, 2);
    EXPECT_TRUE(one_mark(6, 4, 6, 4));
    EXPECT_EQ(1, a.frame);
}

UTEST(mda, UPD_12_untouched_pixels_keep_the_background)
{
    T16();
    MDA_ANIM a = fanim(fa(), 2, 3, 0, 0, 999);
    mda_update(&a);
    ASSERT_EQ(0x02, g_gfx_target_bits[51]);
    g_gfx_target_bits[51] = 0x99;
    for (int i = 0; i < 4; i++) {
        mda_update(&a);
    }
    EXPECT_EQ(0x99, g_gfx_target_bits[51]);
    EXPECT_EQ(2, a.frame);
}

UTEST(mda, UPD_13_time_unmoved)
{
    T16();
    AT_MS(220, 4);
    MDA_ANIM a = fanim(fa(), 2, 3, 1, 5, 7);
    uint64_t t = host_time_ns();
    mda_update(&a);
    EXPECT_EQ(t, host_time_ns());
    ASSERT_EQ(1, a.frame);
    a.next_tick = 4;
    mda_update(&a);
    EXPECT_EQ(t, host_time_ns());
    ASSERT_EQ(2, a.frame);
}

// Beyond §4's rows: a delta frame's 32-bit offset (D-7), STA-4's check for frame 1.
UTEST(mda, UPD_14_delta_offset_high_word)
{
    T16();
    AT_MS(385, 7);
    uint8_t *b = block_new(65792);
    memset(b, 0x9D, 65792);
    memcpy(b, F_A, 12);
    b[0x10] = 0x05;
    b[0x11] = 0x00;
    b[0x12] = 0x01;
    b[0x13] = 0x00;
    memcpy(b + 0x10005, F_A + 0x21, 6);
    MDA_ANIM a = fanim(b, 2, 3, 1, 5, 7);
    mda_update(&a);
    want_byte(50, 0x11);
    EXPECT_TRUE(target_is_want());
    EXPECT_ANIM(a, 2, 12);
}

// --------------------------------------------------------------------------------- the windows

// One window of a started animation: no change at the lower ms, fires at the upper one.
#define WINDOW(a, lower, lower_tick, upper, upper_tick, frame, next)                               \
    do {                                                                                           \
        AT_MS((lower), (lower_tick));                                                              \
        EXPECT_UPDATE_NO_CHANGE(a);                                                                \
        AT_MS((upper), (upper_tick));                                                              \
        mda_update(&(a));                                                                          \
        EXPECT_ANIM(a, (frame), (next));                                                           \
    } while (0)

UTEST(mda, WIN_1_delay_5)
{
    T16();
    AT_MS(110, 2);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 5, 99);
    mda_start(&a);
    ASSERT_EQ(7u, a.next_tick);
    WINDOW(a, 384, 6, 385, 7, 2, 12);
    WINDOW(a, 659, 11, 660, 12, 3, 17);
    WINDOW(a, 933, 16, 934, 17, 1, 22);
}

UTEST(mda, WIN_2_delay_1)
{
    T16();
    AT_MS(110, 2);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 1, 99);
    mda_start(&a);
    ASSERT_EQ(3u, a.next_tick);
    WINDOW(a, 164, 2, 165, 3, 2, 4);
    WINDOW(a, 219, 3, 220, 4, 3, 5);
}

UTEST(mda, WIN_3_delay_2)
{
    T16();
    AT_MS(110, 2);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 2, 99);
    mda_start(&a);
    ASSERT_EQ(4u, a.next_tick);
    WINDOW(a, 219, 3, 220, 4, 2, 6);
    WINDOW(a, 329, 5, 330, 6, 3, 8);
}

UTEST(mda, WIN_4_high_word_of_next)
{
    T16();
    AT_MS(3599537, 65535);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 5, 99);
    mda_start(&a);
    ASSERT_EQ(65540u, a.next_tick);
    WINDOW(a, 3599810, 65539, 3599811, 65540, 2, 65545);
}

UTEST(mda, WIN_5_high_word_decides)
{
    T16();
    AT_MS(3599262, 65530);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 5, 99);
    mda_start(&a);
    ASSERT_EQ(0xFFFFu, a.next_tick);
    AT_MS(3599592, 65536);
    mda_update(&a);
    EXPECT_ANIM(a, 2, 65541);
}

UTEST(mda, WIN_6_no_midnight)
{
    T16();
    AT_MS(86399744, 1573038);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 5, 99);
    mda_start(&a);
    ASSERT_EQ(1573043u, a.next_tick);
    AT_MS(86399908, 1573041);
    EXPECT_UPDATE_NO_CHANGE(a);
    AT_MS(86400017, 1573042);
    EXPECT_UPDATE_NO_CHANGE(a);
    AT_MS(86400018, 1573043);
    mda_update(&a);
    EXPECT_ANIM(a, 2, 1573048);
}

UTEST(mda, WIN_7_wrapped_next_is_past)
{
    T16();
    AT_MS(235902801568ULL, 4294967294u);
    MDA_ANIM a = fanim(fa(), 2, 3, 3, 5, 99);
    mda_start(&a);
    ASSERT_EQ(3u, a.next_tick);
    mda_update(&a);
    EXPECT_ANIM(a, 2, 3);
    mda_update(&a);
    EXPECT_ANIM(a, 3, 3);
}

UTEST(mda, PLR_1_two_players)
{
    T16();
    AT_MS(110, 2);
    MDA_ANIM a = fanim(fa(), 2, 3, 0, 5, 999);
    MDA_ANIM b = fanim(fb(), 8, 0, 0, 1, 999);
    mda_update(&a);
    mda_update(&b);
    EXPECT_ANIM(a, 1, 7);
    EXPECT_ANIM(b, 1, 3);
    want_key_at_2_3();
    want_byte(8, 0x05);
    ASSERT_TRUE(target_is_want());
    static const struct {
        uint64_t ms;
        uint32_t tick;
    } steps[] = {{165, 3}, {220, 4}, {275, 5},  {330, 6},  {385, 7},
                 {440, 8}, {495, 9}, {550, 10}, {605, 11}, {660, 12}};
    for (size_t i = 0; i < NSYM(steps); i++) {
        AT_MS(steps[i].ms, steps[i].tick);
        mda_update(&a);
        mda_update(&b);
        if (steps[i].tick == 6) {
            // Before F-A's first delta: its picture and state are its own; F-B has fired four
            // times.
            want_byte(8, 0x66);
            EXPECT_ANIM(a, 1, 7);
            EXPECT_ANIM(b, 1, 7);
            EXPECT_TRUE(target_is_want());
        }
    }
    want_byte(50, 0x11);
    EXPECT_ANIM(a, 3, 17);
    EXPECT_ANIM(b, 1, 13);
    EXPECT_TRUE(target_is_want());
}

// ---------------------------------------------------------------------------- mda_draw_rle_row

UTEST(mda, RLE_1_literals)
{
    T16();
    int16_t r = ROW(3, 2, 3, 0x00, 0x7F, 0xBF);
    EXPECT_EQ(3, r);
    want_byte(35, 0x00);
    want_byte(36, 0x7F);
    want_byte(37, 0xBF);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_2_runs)
{
    T16();
    int16_t r = ROW(0, 0, 1, 0xC1, 0xC5);
    EXPECT_EQ(2, r);
    want_byte(0, 0xC5);
    EXPECT_TRUE(target_is_want());
    r = ROW(4, 0, 2, 0xC2, 0xFF);
    EXPECT_EQ(2, r);
    want_bytes(4, 5, 0xFF);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(320, 200, 0, 0));
    r = ROW(0, 0, 63, 0xFF, 0x11);
    EXPECT_EQ(2, r);
    want_bytes(0, 62, 0x11);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_3_run_of_zero)
{
    T16();
    int16_t r = ROW(1, 1, 1, 0xC0, 0x77, 0x12);
    EXPECT_EQ(3, r);
    want_byte(17, 0x12);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_4_mixed)
{
    T16();
    int16_t r = ROW(2, 3, 5, 0x05, 0xC3, 0x66, 0x07);
    EXPECT_EQ(4, r);
    want_byte(50, 0x05);
    want_bytes(51, 53, 0x66);
    want_byte(54, 0x07);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_5_nothing_read_past)
{
    T16();
    int16_t r = ROW(0, 0, 2, 0x01, 0x02);
    EXPECT_EQ(2, r);
    want_byte(0, 0x01);
    want_byte(1, 0x02);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_6_count_zero)
{
    T16();
    uint8_t *b = block_of(BYTES(0x55));
    int16_t r = mda_draw_rle_row(b + 1, 0, 0, 0);
    EXPECT_EQ(0, r);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_7_exact_fill)
{
    T16();
    int16_t r = ROW(0, 0, 3, 0xC3, 0x55);
    EXPECT_EQ(2, r);
    want_bytes(0, 2, 0x55);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_8_cut_run)
{
    T16();
    int16_t r = ROW(0, 0, 3, 0xC4, 0x55, 0x99);
    EXPECT_EQ(2, r);
    want_bytes(0, 2, 0x55);
    EXPECT_TRUE(target_is_want());
    r = ROW(0, 1, 1, 0xFF, 0x44, 0x99);
    EXPECT_EQ(2, r);
    want_byte(16, 0x44);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_9_cut_after_a_literal)
{
    T16();
    int16_t r = ROW(0, 0, 3, 0x01, 0xC4, 0x55, 0x99);
    EXPECT_EQ(3, r);
    want_byte(0, 0x01);
    want_bytes(1, 2, 0x55);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_10_count_from_8000h)
{
    T16();
    uint8_t *b = block_new(2082);
    for (size_t i = 0; i < 2080; i += 2) {
        b[i] = 0xFF;
        b[i + 1] = 0x11;
    }
    b[2080] = 0xCF;
    b[2081] = 0x11;
    int16_t r = mda_draw_rle_row(b, 0, 0, -1);
    EXPECT_EQ(2082, r);
    want_bytes(0, 127, 0x11);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_11_arguments)
{
    T16();
    (void)ROW(0, 0, 1, 0xA1);
    (void)ROW(15, 0, 1, 0xA1);
    (void)ROW(0, 7, 1, 0xA1);
    (void)ROW(15, 7, 1, 0xA1);
    want_byte(0, 0xA1);
    want_byte(15, 0xA1);
    want_byte(112, 0xA1);
    want_byte(127, 0xA1);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_12_no_origin)
{
    TM();
    (void)ROW(1, 1, 1, 0xA1);
    want_byte(25, 0xA1);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(PREFILL, g_gfx_target_bits[77]);
}

UTEST(mda, RLE_13_stride)
{
    T320();
    (void)ROW(5, 3, 1, 0xA1);
    want_byte(965, 0xA1);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_14_left_edge)
{
    T16();
    (void)ROW(-1, 0, 2, 0xA1, 0xA2);
    want_byte(0, 0xA2);
    EXPECT_TRUE(target_is_want());
    (void)ROW(-1, 1, 1, 0xA1);
    want_byte(15, 0xA1);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_15_right_edge)
{
    T16();
    (void)ROW(15, 7, 2, 0xA1, 0xA2);
    want_byte(127, 0xA1);
    EXPECT_TRUE(target_is_want());
    (void)ROW(16, 0, 1, 0xA1);
    want_byte(16, 0xA1);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_16_top_edge)
{
    T16();
    (void)ROW(0, -1, 1, 0xA1);
    EXPECT_TRUE(target_is_want());
    (void)ROW(16, -1, 1, 0xA1);
    want_byte(0, 0xA1);
    EXPECT_TRUE(target_is_want());
    (void)ROW(15, -1, 1, 0xA2);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_17_bottom_edge)
{
    T16();
    (void)ROW(0, 8, 1, 0xA1);
    EXPECT_TRUE(target_is_want());
    (void)ROW(-1, 8, 1, 0xA1);
    want_byte(127, 0xA1);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_18_run_across_the_edge)
{
    T16();
    int16_t r = ROW(14, 7, 4, 0xC4, 0x77);
    EXPECT_EQ(2, r);
    want_bytes(126, 127, 0x77);
    EXPECT_TRUE(target_is_want());
    r = ROW(-2, 0, 4, 0xC4, 0x77);
    EXPECT_EQ(2, r);
    want_bytes(0, 1, 0x77);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_19_no_usable_target)
{
    ASSERT_TRUE(start());
    static uint8_t guarded[48];
    memset(guarded, 0x5A, sizeof guarded);
    uint8_t *bits = guarded + 16;
    // A usable target takes the pixel, so the sub-cases below can fail.
    g_gfx_target_bits = bits;
    g_gfx_target_stride = 4;
    g_gfx_target_rows = 2;
    int16_t r = ROW(1, 1, 1, 0xA1);
    EXPECT_EQ(1, r);
    EXPECT_EQ(0xA1, bits[5]);
    bits[5] = 0x5A;
    static const struct {
        bool has_bits;
        int16_t stride, rows;
    } cases[] = {{false, 4, 2}, {true, 0, 2},  {true, 4, 0},
                 {true, -1, 2}, {true, 4, -1}, {true, -1, -2}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        g_gfx_target_bits = cases[k].has_bits ? bits : NULL;
        g_gfx_target_stride = cases[k].stride;
        g_gfx_target_rows = cases[k].rows;
        r = ROW(0, 0, 1, 0xA1);
        EXPECT_EQ(1, r);
        for (size_t i = 0; i < sizeof guarded; i++) {
            EXPECT_EQ(0x5A, guarded[i]);
        }
    }
    g_gfx_target_bits = NULL;
}

UTEST(mda, RLE_20_32_bit_offset)
{
    T320();
    (void)ROW(32767, 199, 1, 0xA1);
    EXPECT_EQ(PREFILL, g_gfx_target_bits[30911]);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_21_the_product_is_not_narrowed)
{
    T320();
    (void)ROW(0, 205, 1, 0xA1);
    EXPECT_EQ(PREFILL, g_gfx_target_bits[64]);
    EXPECT_TRUE(target_is_want());
    (void)ROW(319, 199, 1, 0xA2);
    want_byte(63999, 0xA2);
    EXPECT_TRUE(target_is_want());
    (void)ROW(320, 199, 1, 0xA3);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_22_extremes)
{
    T16();
    (void)ROW(-32768, -32768, 1, 0xA1);
    EXPECT_TRUE(target_is_want());
    (void)ROW(32767, 32767, 1, 0xA1);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_23_past_the_16_bit_offset)
{
    T320();
    (void)ROW(127, 102, 2, 0xB1, 0xB2);
    want_byte(32767, 0xB1);
    want_byte(32768, 0xB2);
    EXPECT_TRUE(target_is_want());
    (void)ROW(0, 103, 1, 0xB1);
    want_byte(32960, 0xB1);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, RLE_24_side_effects)
{
    T16();
    (void)ROW(2, 2, 2, 0xA1, 0xA2);
    want_byte(34, 0xA1);
    want_byte(35, 0xA2);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x1234, g_gfx_color);
    EXPECT_RECT_OFF();
    EXPECT_EQ(0, pending(g_drawbuf_current));
}

// ------------------------------------------------------------------------------ mda_draw_delta

UTEST(mda, DLT_1_end_only)
{
    T16();
    DELTA(3, 1, 0xFF);
    EXPECT_RECT(15, 7, 0, 0);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x1234, g_gfx_color);
}

UTEST(mda, DLT_2_limits_of_the_target)
{
    T320();
    DELTA(3, 1, 0xFF);
    EXPECT_RECT(319, 199, 0, 0);
}

UTEST(mda, DLT_3_any_other_opcode_ends)
{
    T16();
    static const uint8_t ops[3] = {0x04, 0x80, 0xFE};
    for (size_t k = 0; k < NSYM(ops); k++) {
        rect_off();
        mda_draw_delta(block_of(&ops[k], 1), 3, 1);
        EXPECT_RECT(15, 7, 0, 0);
        EXPECT_TRUE(target_is_want());
        EXPECT_EQ(0x1234, g_gfx_color);
    }
}

UTEST(mda, DLT_4_span_bytes)
{
    T16();
    DELTA(2, 1, 0x02, 0x03, 0x01, 0x02, 0xA1, 0xA2, 0xFF);
    want_byte(37, 0xA1);
    want_byte(38, 0xA2);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(5, 2, 6, 2);
}

UTEST(mda, DLT_5_span_words)
{
    T16();
    DELTA(2, 1, 0x00, 0x03, 0x00, 0x01, 0x00, 0x02, 0x00, 0xA1, 0xA2, 0xFF);
    want_byte(37, 0xA1);
    want_byte(38, 0xA2);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(5, 2, 6, 2);
}

UTEST(mda, DLT_6_span_words_high_bytes)
{
    T320();
    DELTA(2, 1, 0x00, 0x02, 0x01, 0x04, 0x00, 0x02, 0x00, 0xA1, 0xA2, 0xFF);
    want_byte(1860, 0xA1);
    want_byte(1861, 0xA2);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(260, 5, 261, 5);

    model_reset();
    DELTA(0, -100, 0x00, 0x05, 0x00, 0x00, 0x01, 0x01, 0x00, 0xA3, 0xFF);
    want_byte(49925, 0xA3);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(5, 156, 5, 156);

    model_reset();
    DELTA(0, 0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x01, 0xFF, 0x99, 0xFF, 0x99, 0xFF, 0x99, 0xFF,
          0x99, 0xC6, 0x99, 0xFF);
    want_bytes(0, 257, 0x99);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(0, 0, 257, 0);
}

UTEST(mda, DLT_7_line_bytes)
{
    T16();
    DELTA(2, 1, 0x03, 0x03, 0x01, 0x02, 0x5A, 0xFF);
    want_bytes(37, 38, 0x5A);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(5, 2, 6, 2);
    EXPECT_EQ(0x005A, g_gfx_color);
}

UTEST(mda, DLT_8_line_words)
{
    T16();
    DELTA(2, 1, 0x01, 0x03, 0x00, 0x01, 0x00, 0x02, 0x00, 0x5A, 0xFF);
    want_bytes(37, 38, 0x5A);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(5, 2, 6, 2);
    EXPECT_EQ(0x005A, g_gfx_color);

    ASSERT_TRUE(case_start(320, 200, 0, 0));
    DELTA(2, 1, 0x01, 0x02, 0x01, 0x04, 0x00, 0x02, 0x00, 0x5A, 0xFF);
    want_bytes(1860, 1861, 0x5A);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x015A, g_gfx_color);
}

UTEST(mda, DLT_9_line_colour_word)
{
    T320();
    DELTA(250, 0, 0x03, 0x0A, 0x01, 0x01, 0x77, 0xFF);
    want_byte(580, 0x77);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x0177, g_gfx_color);

    ASSERT_TRUE(case_start(16, 8, 0, 0));
    DELTA(-5, 1, 0x03, 0x00, 0x00, 0x03, 0x77, 0xFF);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0xFF77, g_gfx_color);
    EXPECT_RECT(-5, 1, 0, 1);

    ASSERT_TRUE(case_start(320, 200, 0, 0));
    DELTA(300, 0, 0x03, 0x00, 0x00, 0x01, 0x00, 0xFF);
    want_byte(300, 0x00);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x0100, g_gfx_color);

    // The high byte is the end's, where the start's differs (D-5): start 00FFh, end 0100h.
    ASSERT_TRUE(case_start(320, 200, 0, 0));
    DELTA(0, 0, 0x03, 0xFF, 0x00, 0x02, 0x66, 0xFF);
    want_bytes(255, 256, 0x66);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x0166, g_gfx_color);
}

UTEST(mda, DLT_10_line_colour_each_record)
{
    T16();
    DELTA(0, 0, 0x03, 0x00, 0x00, 0x01, 0x11, 0x03, 0x01, 0x00, 0x01, 0x22, 0xFF);
    want_byte(0, 0x11);
    want_byte(1, 0x22);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x0022, g_gfx_color);
    EXPECT_RECT(0, 0, 1, 0);
}

UTEST(mda, DLT_11_span_keeps_the_colour)
{
    T16();
    DELTA(0, 0, 0x02, 0x00, 0x00, 0x01, 0x33, 0xFF);
    want_byte(0, 0x33);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x1234, g_gfx_color);
}

UTEST(mda, DLT_12_all_four_opcodes)
{
    T16();
    DELTA(0, 0, 0x01, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x31, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01,
          0x00, 0x32, 0x03, 0x05, 0x00, 0x01, 0x33, 0x02, 0x07, 0x00, 0x01, 0x34, 0xFF);
    want_byte(1, 0x31);
    want_byte(3, 0x32);
    want_byte(5, 0x33);
    want_byte(7, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(1, 0, 7, 0);
    EXPECT_EQ(0x0033, g_gfx_color);
}

UTEST(mda, DLT_13_rect_growth)
{
    T16();
    DELTA(0, 0, 0x02, 0x08, 0x04, 0x05, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0x02, 0x03, 0x06, 0x01, 0xB1,
          0x02, 0x05, 0x02, 0x01, 0xB2, 0xFF);
    EXPECT_RECT(3, 2, 12, 6);
    want_byte(72, 0xA1);
    want_byte(73, 0xA2);
    want_byte(74, 0xA3);
    want_byte(75, 0xA4);
    want_byte(76, 0xA5);
    want_byte(99, 0xB1);
    want_byte(37, 0xB2);
    EXPECT_TRUE(target_is_want());

    model_reset();
    DELTA(0, 0, 0x02, 0x05, 0x02, 0x01, 0xB2, 0x02, 0x03, 0x06, 0x01, 0xB1, 0x02, 0x08, 0x04, 0x05,
          0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xFF);
    EXPECT_RECT(3, 2, 12, 6);
    want_byte(72, 0xA1);
    want_byte(73, 0xA2);
    want_byte(74, 0xA3);
    want_byte(75, 0xA4);
    want_byte(76, 0xA5);
    want_byte(99, 0xB1);
    want_byte(37, 0xB2);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, DLT_14_line_ends)
{
    T16();
    DELTA(0, 0, 0x03, 0x05, 0x01, 0x03, 0x66, 0xFF);
    EXPECT_RECT(5, 1, 7, 1);
    want_bytes(21, 23, 0x66);
    EXPECT_TRUE(target_is_want());

    model_reset();
    DELTA(0, 0, 0x03, 0x05, 0x01, 0x01, 0x66, 0xFF);
    EXPECT_RECT(5, 1, 5, 1);
    want_byte(21, 0x66);
    EXPECT_TRUE(target_is_want());

    model_reset();
    DELTA(0, 0, 0x03, 0x06, 0x01, 0x00, 0x66, 0xFF);
    EXPECT_RECT(5, 1, 6, 1);
    want_bytes(21, 22, 0x66);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, DLT_15_span_of_zero)
{
    T16();
    DELTA(0, 0, 0x02, 0x09, 0x01, 0x00, 0x02, 0x02, 0x02, 0x01, 0x33, 0xFF);
    want_byte(34, 0x33);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(2, 1, 8, 2);
}

UTEST(mda, DLT_16_margins)
{
    TM();
    DELTA(0, 0, 0x02, 0x01, 0x01, 0x01, 0xA5, 0x03, 0x01, 0x02, 0x01, 0xB5, 0xFF);
    want_byte(25, 0xA5);
    want_byte(101, 0xB5);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(1, 1, 1, 2);
}

UTEST(mda, DLT_17_clipping)
{
    T16();
    DELTA(0, 0, 0x03, 0x0E, 0x00, 0x05, 0x66, 0xFF);
    want_bytes(14, 15, 0x66);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(14, 0, 18, 0);

    model_reset();
    DELTA(0, 0, 0x02, 0x0E, 0x01, 0x05, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xFF);
    want_byte(30, 0xA1);
    want_byte(31, 0xA2);
    want_byte(32, 0xA3);
    want_byte(33, 0xA4);
    want_byte(34, 0xA5);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(14, 1, 18, 1);

    model_reset();
    DELTA(0, 0, 0x03, 0x00, 0x09, 0x02, 0x66, 0xFF);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(0, 7, 1, 9);
}

UTEST(mda, DLT_18_signed_compares)
{
    T16();
    DELTA(-3, -2, 0x02, 0x01, 0x01, 0x02, 0xA1, 0xA2, 0xFF);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(-2, -1, 0, 0);
}

UTEST(mda, DLT_19_16_bit_wrap)
{
    T16();
    DELTA(32767, 0, 0x03, 0x01, 0x00, 0x01, 0x66, 0xFF);
    EXPECT_RECT(-32768, 0, 0, 0);
    EXPECT_EQ(0x8066, g_gfx_color);
    EXPECT_TRUE(target_is_want());

    model_reset();
    DELTA(0, 32767, 0x02, 0x00, 0x01, 0x01, 0xA1, 0xFF);
    EXPECT_RECT(0, -32768, 0, 0);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda, DLT_20_no_mark)
{
    T16();
    DELTA(0, 0, 0x02, 0x01, 0x01, 0x01, 0xA1, 0x03, 0x02, 0x02, 0x02, 0x66, 0xFF);
    EXPECT_EQ(0, pending(g_drawbuf_current));
    EXPECT_RECT(1, 1, 3, 2);
}

UTEST(mda, DLT_21_byte_fields_unsigned)
{
    T16();
    DELTA(-240, 0, 0x02, 0xFF, 0x00, 0x01, 0xA1, 0xFF);
    want_byte(15, 0xA1);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(15, 0, 15, 0);

    model_reset();
    DELTA(0, -250, 0x02, 0x00, 0xFF, 0x01, 0xA1, 0xFF);
    want_byte(80, 0xA1);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(0, 5, 0, 5);

    model_reset();
    DELTA(-240, 0, 0x03, 0xFF, 0x00, 0x01, 0x66, 0xFF);
    want_byte(15, 0x66);
    EXPECT_TRUE(target_is_want());

    model_reset();
    DELTA(0, 0, 0x03, 0x00, 0x00, 0xFF, 0x66, 0xFF);
    want_bytes(0, 15, 0x66);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(0, 0, 254, 0);

    ASSERT_TRUE(case_start(320, 200, 0, 0));
    DELTA(0, 0, 0x02, 0x00, 0x00, 0xFF, 0xFF, 0x99, 0xFF, 0x99, 0xFF, 0x99, 0xFF, 0x99, 0xC3, 0x99,
          0xFF);
    want_bytes(0, 254, 0x99);
    EXPECT_TRUE(target_is_want());
    EXPECT_RECT(0, 0, 254, 0);
}

// ---------------------------------------------------------------------------------- anim_reset

UTEST(mda, RST_1_zeroes_the_rect)
{
    ASSERT_TRUE(start());
    g_mda_dirty_rect = (RECT){1, 2, 3, 4};
    anim_reset();
    EXPECT_EQ(0, g_mda_dirty_rect.x1);
    EXPECT_EQ(0, g_mda_dirty_rect.y1);
    EXPECT_EQ(0, g_mda_dirty_rect.x2);
    EXPECT_EQ(0, g_mda_dirty_rect.y2);
}

UTEST(mda, RST_2_frees_nothing)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(file_fixture("rst2", F_A, sizeof F_A, dir, sizeof dir));
    size_t live = mem_test_live();
    MDA_ANIM *a = mda_load("x", 1, 2);
    ASSERT_TRUE(a != NULL);
    ASSERT_EQ(live + 2, mem_test_live());
    anim_reset();
    EXPECT_EQ(live + 2, mem_test_live());
}

// ---------------------------------------------------------------------------------- the trace

#ifdef SJPORT_TRACE

UTEST(mda, TRC_1_trace_counts)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    char dir[700];
    ASSERT_TRUE(file_fixture("trc1", F_B, sizeof F_B, dir, sizeof dir));
    char trace_dir[800];
    snprintf(trace_dir, sizeof trace_dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_make_dirs(trace_dir));
    trace_enable(trace_dir);
    trace_begin_run("SJ");
    MDA_ANIM *a = mda_load("x", 0, 0);
    ASSERT_TRUE(a != NULL);
    mda_set_delay(a, 0);
    mda_update(a);
    mda_update(a);
    mda_free(a);
    anim_reset();
    ASSERT_TRUE(trace_finish());

    static const char expected[] = "run\tmodule\tfunction\tcalls\tfirst\n"
                                   "0\tSJ\tmda_load\t1\t1\n"
                                   "0\tSJ\tmda_set_delay\t1\t2\n"
                                   "0\tSJ\tmda_update\t2\t3\n"
                                   "0\tSJ\tmda_start\t1\t4\n"
                                   "0\tSJ\tmda_draw_rle_row\t2\t5\n"
                                   "0\tSJ\tmda_draw_delta\t1\t6\n"
                                   "0\tSJ\tmda_free\t1\t7\n";
    char path[900];
    snprintf(path, sizeof path, "%s/functions.tsv", trace_dir);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    ASSERT_TRUE(data != NULL);
    bool same = size == sizeof expected - 1 && memcmp(data, expected, size) == 0;
    if (!same) {
        fprintf(stderr, "--- got\n%.*s--- expected\n%s---\n", (int)size, data, expected);
    }
    host_free(data);
    EXPECT_TRUE(same);
}

#endif

// ----------------------------------------------------------------------------------- the dumps

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP(                                                                            \
                "SJPORT_GAME_DIR is not set: the mda_dump cases need the pictures' oracle");       \
        }                                                                                          \
    } while (0)

static bool dump_read(const char *rel, uint8_t **data, size_t *size)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", FMT_PICTURES_OUT, rel);
    *data = host_load_file(path, size);
    return *data != NULL;
}

// A file of the dumps: its name, size and pictures from index.json.
typedef struct MdaDump {
    char name[16];
    int width, height, pictures;
} MdaDump;

static MdaDump dumps[100];
static size_t dumps_n;
static int dump_keys;
static int dump_keys_00;

// Every "mda/<NAME>_<nn>.idx" key of index.json, by file.
static bool dumps_read(void)
{
    uint8_t *index = NULL;
    size_t size = 0;
    dumps_n = 0;
    dump_keys = 0;
    dump_keys_00 = 0;
    if (!dump_read("index.json", &index, &size)) {
        return false;
    }
    bool ok = true;
    const char *p = (const char *)index;
    while (ok && (p = strstr(p, "\"mda/")) != NULL) {
        const char *base = p + 5;
        const char *end = strchr(base, '"');
        const char *suffix = end != NULL ? strstr(base, ".idx") : NULL;
        ok = suffix != NULL && suffix < end && suffix - base >= 3 && suffix[-3] == '_';
        if (!ok) {
            break;
        }
        int nn = atoi(suffix - 2);
        size_t name_len = (size_t)(suffix - 3 - base);
        int w = 0;
        int h = 0;
        ok = name_len < sizeof dumps[0].name &&
             sscanf(end + 1, ": {\"width\": %d, \"height\": %d}", &w, &h) == 2;
        if (!ok) {
            break;
        }
        size_t k = 0;
        while (k < dumps_n &&
               (strlen(dumps[k].name) != name_len || strncmp(dumps[k].name, base, name_len) != 0)) {
            k++;
        }
        if (k == dumps_n) {
            ok = dumps_n < NSYM(dumps);
            if (!ok) {
                break;
            }
            memcpy(dumps[k].name, base, name_len);
            dumps[k].name[name_len] = '\0';
            dumps[k].width = 0;
            dumps[k].height = 0;
            dumps[k].pictures = 0;
            dumps_n++;
        }
        if (nn == 0) {
            dumps[k].width = w;
            dumps[k].height = h;
            dump_keys_00++;
        }
        dumps[k].pictures++;
        dump_keys++;
        p = end;
    }
    host_free(index);
    return ok;
}

// The picture <name>_<kk> against the whole target.
static int compare_dump(const MdaDump *m, int kk)
{
    char rel[64];
    snprintf(rel, sizeof rel, "mda/%s_%02d.idx", m->name, kk);
    uint8_t *idx = NULL;
    size_t idx_size = 0;
    if (!dump_read(rel, &idx, &idx_size)) {
        return 200;
    }
    int bad = idx_size != (size_t)m->width * (size_t)m->height ||
              memcmp(g_gfx_target_bits, idx, idx_size) != 0;
    host_free(idx);
    return bad;
}

// Virtual time to BIOS tick t.
static bool to_tick(uint32_t t)
{
    uint64_t ms = ((uint64_t)t * 65536000u + 1193181u) / 1193182u;
    host_advance_to_ns(ms * 1000000ULL);
    return bios_ticks() == t;
}

static char lower_name[24];

// lower_name: the file's name, lowercase, as the game's callers pass it ("sphere").
static void lower_name_of(const char *name)
{
    size_t i = 0;
    for (; name[i] != '\0' && i + 1 < sizeof lower_name; i++) {
        lower_name[i] = (char)tolower((unsigned char)name[i]);
    }
    lower_name[i] = '\0';
}

// One file played through: the key frame, every delta at its own next_tick, then frame 1 again.
// Returns 0, or what failed; *compares counts the pictures compared.
static int play_file(const MdaDump *m, int *compares)
{
    if (!start() || !content_set_installation(game_dir())) {
        return 100;
    }
    tgt_make((int16_t)m->width, (int16_t)m->height, 0, 0);
    lower_name_of(m->name);
    MDA_ANIM *a = mda_load(lower_name, 0, 0);
    if (a == NULL) {
        return 101;
    }
    if (((int)a->data[8] | ((int)a->data[9] << 8)) != m->pictures) {
        return 102;
    }
    mda_update(a);
    if (compare_dump(m, 0) != 0) {
        return 300;
    }
    (*compares)++;
    for (int k = 1; k <= m->pictures; k++) {
        int picture = k < m->pictures ? k : 1;
        if (!to_tick(a->next_tick)) {
            return 104;
        }
        mda_update(a);
        if (compare_dump(m, picture) != 0) {
            return 301;
        }
        (*compares)++;
    }
    mda_free(a);
    return 0;
}

UTEST(mda_dump, DMP_1_index)
{
    DUMP_NEEDED();
    ASSERT_TRUE(dumps_read());
    EXPECT_EQ(2200, dump_keys);
    EXPECT_EQ(85, dump_keys_00);
    EXPECT_EQ((size_t)85, dumps_n);
}

UTEST(mda_dump, DMP_2_every_frame)
{
    DUMP_NEEDED();
    ASSERT_TRUE(dumps_read());
    ASSERT_EQ((size_t)85, dumps_n);
    int compares = 0;
    for (size_t k = 0; k < dumps_n; k++) {
        int r = play_file(&dumps[k], &compares);
        if (r != 0) {
            fprintf(stderr, "DMP_2: %s: %d\n", dumps[k].name, r);
        }
        ASSERT_EQ(0, r);
    }
    EXPECT_EQ(2285, compares);
}

UTEST(mda_dump, DMP_3_delays)
{
    DUMP_NEEDED();
    static const struct {
        const char *name;
        int delay;
    } files[] = {{"sphere", 2},  {"2flash", 1}, {"go", 25},
                 {"showus", 15}, {"cmbt", 3},   {"tpl4", 9}};
    for (size_t k = 0; k < NSYM(files); k++) {
        ASSERT_TRUE(start());
        ASSERT_TRUE(content_set_installation(game_dir()));
        MDA_ANIM *a = mda_load(files[k].name, 0, 0);
        ASSERT_TRUE(a != NULL);
        EXPECT_EQ(files[k].delay, a->delay);
    }
}

UTEST(mda_dump, DMP_4_position)
{
    DUMP_NEEDED();
    uint8_t *idx = NULL;
    size_t idx_size = 0;
    ASSERT_TRUE(dump_read("mda/SPHERE_00.idx", &idx, &idx_size));
    ASSERT_EQ((size_t)(45 * 38), idx_size);
    ASSERT_TRUE(start());
    ASSERT_TRUE(content_set_installation(game_dir()));
    tgt_make(320, 200, 0, 0);
    want_clear();
    MDA_ANIM *a = mda_load("sphere", 133, 59);
    ASSERT_TRUE(a != NULL);
    mda_update(a);
    for (size_t row = 0; row < 38; row++) {
        memcpy(want + (59 + row) * 320 + 133, idx + row * 45, 45);
    }
    host_free(idx);
    EXPECT_TRUE(target_is_want());
}

UTEST(mda_dump, DMP_5_missing_path_reported)
{
    DUMP_NEEDED();
    uint8_t *data = NULL;
    size_t size = 123;
    EXPECT_FALSE(dump_read("mda/NO_SUCH_FILE.idx", &data, &size));
    EXPECT_TRUE(data == NULL);
}

UTEST_MAIN();

#endif

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
