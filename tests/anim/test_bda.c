// [DR-1.0.1 #80] anim.bda (TA-1.0.1.3 §4.7, AD-9, AD-12 (a), (m), §8; coding plan CP_80 §4): the
// BDA player's spans, its key frame, frames, deadline wait and input in virtual time, and the suite
// bda_dump against the pictures' oracle (tools/fmt_pictures.py, bda.py). Expected values are
// literals worked from CP_80 §2 and the disassembly, never computed through engine/anim. Spans sit
// in exact-size blocks, so a read past one is an ASan report. Deterministic, virtual time, host
// headless. Built a second time with ANIM_BDA_EXITS as test_anim_bda_exits, whose bda_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/files/files.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "host/host.h"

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

enum { PREFILL = 0xEE, NO_RECT = -7, N_UPDATE = 50 };

#define NSYM(a) (sizeof(a) / sizeof((a)[0]))

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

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

// ------------------------------------------------------------------------------- the file builder

static uint8_t fb[300000];
static size_t fb_n;

static void fb_start(void) { fb_n = 0; }

static void fb_byte(uint8_t v)
{
    if (fb_n >= sizeof fb) {
        exit(98);
    }
    fb[fb_n++] = v;
}

static void fb_u16(uint16_t v)
{
    fb_byte((uint8_t)(v & 0xFF));
    fb_byte((uint8_t)(v >> 8));
}

static void fb_copy(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        fb_byte(p[i]);
    }
}

// The bytes of a brace list, as two arguments.
#define BYTES(...) (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__})

// count, delay and F-PAL (768 bytes, i mod 64).
static void fb_head(uint16_t count, uint16_t delay)
{
    fb_u16(count);
    fb_u16(delay);
    for (int i = 0; i < 768; i++) {
        fb_byte((uint8_t)(i % 64));
    }
}

// A raw key frame: type, x, y, the MSH header (packed size 0, id 0, w, h, flags), pad 9Dh, payload.
static void fb_key_raw(uint16_t type, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t flags,
                       const uint8_t *payload, size_t n)
{
    fb_u16(type);
    fb_u16(x);
    fb_u16(y);
    fb_u16(0);
    fb_u16(0);
    fb_u16(w);
    fb_u16(h);
    fb_byte(flags);
    fb_byte(0x9D);
    fb_copy(payload, n);
}

// K: the key frame 2 x 2 at (3, 1), pixels 11h 22h 33h 44h.
static void fb_k(void) { fb_key_raw(0, 3, 1, 2, 2, 0, BYTES(0x11, 0x22, 0x33, 0x44)); }

// The word.
static void fb_word(uint16_t v) { fb_u16(v); }

// R(x, y, w, h; spans): word 2, five LE16 fields (size = the span bytes), the spans.
static void fb_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint8_t *spans, size_t n)
{
    fb_word(2);
    fb_u16(x);
    fb_u16(y);
    fb_u16(w);
    fb_u16(h);
    fb_u16((uint16_t)n);
    fb_copy(spans, n);
}

#define FB_R(x, y, w, h, ...) fb_rect((x), (y), (w), (h), BYTES(__VA_ARGS__))

// The frame 'R(x, y, 1, 1; v) E', one pixel.
static void fb_pixel_frame(uint16_t x, uint16_t y, uint8_t v)
{
    fb_rect(x, y, 1, 1, &v, 1);
    fb_word(3);
}

// F-T(n, d): frames all N (none for a count below 2).
static void fb_ft(uint16_t count, uint16_t delay)
{
    fb_start();
    fb_head(count, delay);
    fb_k();
    if (count < 0x8000u) {
        for (uint16_t i = 1; i < count; i++) {
            fb_word(1);
        }
    }
}

// F-P(n, d; ) up to and including K; the frames follow.
static void fb_fp(uint16_t count, uint16_t delay)
{
    fb_start();
    fb_head(count, delay);
    fb_k();
}

#ifdef ANIM_BDA_EXITS

// A case ends the process through a fatal: CTest checks its exit code and stderr
// (tests/CMakeLists.txt). 99 means the call returned; 98 a broken fixture.
static char exit_dir[700];

// The string bda_play was given: the hook shows what the fatal path left in it.
static char shown_name[400];

static void show_name(void) { fprintf(stderr, "name=%s\n", shown_name); }

static void exit_begin(const char *leaf)
{
    if (!host_init(true)) {
        exit(98);
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
    input_reset();
    tick_reset();
    draw_reset();
    draw_test_fail_alloc(0);
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    anim_reset();
    if (!make_dir_of_save(leaf, exit_dir, sizeof exit_dir)) {
        exit(98);
    }
    tgt_make(320, 200, 0, 0);
}

static void write_fb(const char *name)
{
    if (!write_named(exit_dir, name, fb, fb_n)) {
        exit(98);
    }
}

// The play that must not come back.
static void play_exit(const char *name)
{
    snprintf(shown_name, sizeof shown_name, "%s", name);
    (void)bda_play(shown_name, 0);
    exit(99);
}

// NAM-4: 4 characters are not cut: ".abc.bda" is missing, though X.BDA and a cut name's ".bda" are
// not what is opened.
UTEST(bda_exit, NAM_4_length_4)
{
    (void)utest_result;
    exit_begin("nam4");
    shutdown_register(show_name, "name");
    fb_ft(1, 0);
    write_fb("X.BDA");
    play_exit(".abc");
}

// NAM-5: the dot at len - 3 is not an extension to cut: a wrong cut would play AB.BDA.
UTEST(bda_exit, NAM_5_dot_at_len_3)
{
    (void)utest_result;
    exit_begin("nam5");
    shutdown_register(show_name, "name");
    fb_ft(1, 0);
    write_fb("AB.BDA");
    play_exit("ab.cd");
}

// NAM-6: the dot at len - 5, likewise.
UTEST(bda_exit, NAM_6_dot_at_len_5)
{
    (void)utest_result;
    exit_begin("nam6");
    shutdown_register(show_name, "name");
    fb_ft(1, 0);
    write_fb("X.BDA");
    play_exit("x.abcd");
}

// NAM-7: AD-12 (m): a 300-character name is cut at the buffer: the cut name is missing.
UTEST(bda_exit, NAM_7_long_name)
{
    (void)utest_result;
    exit_begin("nam7");
    static char name[301];
    memset(name, 'a', 300);
    name[300] = '\0';
    play_exit(name);
}

// NAM-8: missing and not a manifest name: error_exit(0x7F).
UTEST(bda_exit, NAM_8_missing)
{
    (void)utest_result;
    exit_begin("nam8");
    play_exit("nofile");
}

// NAM-9: an installation without INTRO.BDA: the manifest name's FATAL_FILE.
UTEST(bda_exit, NAM_9_manifest_missing)
{
    (void)utest_result;
    exit_begin("nam9");
    char game[800];
    snprintf(game, sizeof game, "%s/game", exit_dir);
    if (!host_make_dirs(game) || !content_set_installation(game)) {
        exit(98);
    }
    play_exit("intro");
}

// KF-8: key type 1.
UTEST(bda_exit, KF_8_key_type)
{
    (void)utest_result;
    exit_begin("kf8");
    fb_start();
    fb_head(1, 0);
    fb_key_raw(1, 3, 1, 2, 2, 0, BYTES(0x11, 0x22, 0x33, 0x44));
    write_fb("X.BDA");
    play_exit("x");
}

// KF-9: key type 0100h: low byte 0, so both bytes are tested.
UTEST(bda_exit, KF_9_key_type_word)
{
    (void)utest_result;
    exit_begin("kf9");
    fb_start();
    fb_head(1, 0);
    fb_key_raw(0x0100, 3, 1, 2, 2, 0, BYTES(0x11, 0x22, 0x33, 0x44));
    write_fb("X.BDA");
    play_exit("x");
}

// KF-10: AD-12 (m): the first mem_alloc of the play is "buff".
UTEST(bda_exit, KF_10_no_memory)
{
    (void)utest_result;
    exit_begin("kf10");
    fb_ft(1, 0);
    write_fb("X.BDA");
    mem_test_fail_alloc(1);
    play_exit("x");
}

// FRM-15: word 3 first.
UTEST(bda_exit, FRM_15_word_3_first)
{
    (void)utest_result;
    exit_begin("frm15");
    fb_fp(2, 0);
    fb_word(3);
    write_fb("X.BDA");
    play_exit("x");
}

// FRM-16: word 3 first in frame 2.
UTEST(bda_exit, FRM_16_word_3_later)
{
    (void)utest_result;
    exit_begin("frm16");
    fb_fp(3, 0);
    fb_pixel_frame(0, 0, 0xA1);
    fb_word(3);
    write_fb("X.BDA");
    play_exit("x");
}

UTEST_STATE();

// A real box waits for OK: the fatal path needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_anim_bda_exits: run with SDL_VIDEO_DRIVER=dummy\n");
        return 1;
    }
    return utest_main(argc, argv);
}

#else

#ifndef FMT_PICTURES_OUT
#error "FMT_PICTURES_OUT names tools.fmt_pictures_dump's folder (tests/CMakeLists.txt)"
#endif

static void fb_fill(uint8_t v, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        fb_byte(v);
    }
}

#define MS 1000000ULL
#define R2 28571428ULL
#define R3 42857142ULL

// ---------------------------------------------------------------------------- the observer's log

enum { MAX_STEPS = 70000, MAX_PUSH = 4 };

typedef struct Push {
    uint64_t at;
    HostInput in;
    bool done;
} Push;

// Every time the observer sees, from the moment the play's case turns the log on.
static uint64_t steps[MAX_STEPS];
static size_t steps_n;
static bool log_on;
static Push pushes[MAX_PUSH];
static int pushes_n;
static uint64_t jump_to;
static bool jump_pushed;
static void (*step_hook)(uint64_t now);

static void step_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!log_on) {
        return;
    }
    if (steps_n < MAX_STEPS) {
        steps[steps_n] = now;
    }
    steps_n++;
    if (jump_to != 0 && !jump_pushed && now == 50 * MS) {
        HostInput move = {HOST_MOUSE_MOVE, 0, false, false, 0, 5, 5, 0};
        jump_pushed = host_push_input(&move);
    }
    for (int i = 0; i < pushes_n; i++) {
        if (!pushes[i].done && pushes[i].at == now) {
            pushes[i].done = host_push_input(&pushes[i].in);
        }
    }
    if (step_hook != NULL) {
        step_hook(now);
    }
}

// J(t): input_pump's observer moves time as it takes the mouse move, so the time moves inside the
// next frame's game_poll, after its tick_update.
static void jump_observe(const HostInput *in, void *ctx)
{
    (void)ctx;
    if (in->kind == HOST_MOUSE_MOVE && jump_to != 0) {
        uint64_t t = jump_to;
        jump_to = 0;
        host_advance_to_ns(t);
    }
}

static void jump_at(uint64_t t)
{
    jump_to = t;
    jump_pushed = false;
    input_test_observe(jump_observe, NULL);
}

static void push_at(uint64_t at, HostInput in)
{
    if (pushes_n >= MAX_PUSH) {
        exit(98);
    }
    pushes[pushes_n].at = at;
    pushes[pushes_n].in = in;
    pushes[pushes_n].done = false;
    pushes_n++;
}

static HostInput key_down(uint8_t scan)
{
    HostInput in = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    return in;
}

static HostInput key_up(uint8_t scan)
{
    HostInput in = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    return in;
}

static HostInput button_down(void)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, true, 0, 7, 7, 0};
    return in;
}

// The expected steps of a case.
static uint64_t xs[MAX_STEPS];
static size_t xs_n;

static void xs_clear(void) { xs_n = 0; }

static void xs_add(uint64_t t)
{
    if (xs_n < MAX_STEPS) {
        xs[xs_n] = t;
    }
    xs_n++;
}

// A 10-ms step list from from_ms to to_ms, inclusive.
static void xs_ms(uint64_t from_ms, uint64_t to_ms)
{
    for (uint64_t m = from_ms; m <= to_ms; m += 10) {
        xs_add(m * MS);
    }
}

static bool steps_match(void)
{
    if (steps_n != xs_n) {
        fprintf(stderr, "steps: %zu, expected %zu\n", steps_n, xs_n);
        for (size_t i = 0; i < steps_n && i < 8; i++) {
            fprintf(stderr, "  %llu\n", (unsigned long long)steps[i]);
        }
        return false;
    }
    for (size_t i = 0; i < steps_n; i++) {
        if (steps[i] != xs[i]) {
            fprintf(stderr, "step %zu: %llu, expected %llu\n", i, (unsigned long long)steps[i],
                    (unsigned long long)xs[i]);
            return false;
        }
    }
    return true;
}

#define EXPECT_STEPS(...)                                                                          \
    do {                                                                                           \
        static const uint64_t list[] = {__VA_ARGS__};                                              \
        xs_clear();                                                                                \
        for (size_t step_k = 0; step_k < NSYM(list); step_k++) {                                   \
            xs_add(list[step_k]);                                                                  \
        }                                                                                          \
        EXPECT_TRUE(steps_match());                                                                \
    } while (0)

#define EXPECT_XS() EXPECT_TRUE(steps_match())

// -------------------------------------------------------------------------------- the fixtures

// The exact-size blocks of a case, freed by the next case's start.
static void *blocks_made[256];
static size_t blocks_made_n;

static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, step_seen, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    tick_set_pause_box(NULL);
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
    log_on = false;
    steps_n = 0;
    pushes_n = 0;
    jump_to = 0;
    jump_pushed = false;
    step_hook = NULL;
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

// bda_apply_delta of an exact-size copy of the listed spans, type 2 and size the span bytes.
static void apply(int16_t x, int16_t y, int16_t w, int16_t h, const uint8_t *spans, size_t n)
{
    BDA_DELTA d = {2, x, y, w, h, (uint16_t)n};
    bda_apply_delta(block_of(spans, n), &d);
}

#define APPLY(x, y, w, h, ...) apply((x), (y), (w), (h), BYTES(__VA_ARGS__))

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

static bool screen_is_want(void) { return memcmp(g_screen, want, 64000) == 0; }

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

// The rows' defaults: the bitmap, g_screen and the model at the prefill, colour 1234h, the rect
// off, no mark, g_palette all 7Fh, g_sprintf_buf all Z.
static void model_reset(void)
{
    memset(g_gfx_target_bits, PREFILL, want_size());
    want_clear();
    memset(g_screen, PREFILL, sizeof g_screen);
    gfx_set_color(0x1234);
    g_mda_dirty_rect = (RECT){NO_RECT, NO_RECT, NO_RECT, NO_RECT};
    marks_clear();
    memset(g_palette, 0x7F, sizeof g_palette);
    memset(g_sprintf_buf, 'Z', sizeof g_sprintf_buf);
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

#define EXPECT_WANT() EXPECT_TRUE(target_is_want())

// ------------------------------------------------------------------------------- bda_apply_delta

UTEST(bda, APL_1_xor_and_the_mark)
{
    T16();
    uint8_t *spans = block_of(BYTES(0xA1, 0xA2));
    BDA_DELTA d = {2, 2, 1, 2, 1, 2};
    BDA_DELTA before = d;
    bda_apply_delta(spans, &d);
    want_byte(18, 0x4F);
    want_byte(19, 0x4C);
    EXPECT_WANT();
    EXPECT_TRUE(one_mark(2, 1, 3, 1));
    EXPECT_EQ(0xA1, (int)spans[0]);
    EXPECT_EQ(0xA2, (int)spans[1]);
    EXPECT_EQ(0, memcmp(&d, &before, sizeof d));
}

UTEST(bda, APL_2_xor_not_a_write)
{
    T16();
    APPLY(2, 1, 2, 1, 0xA1, 0xA2);
    EXPECT_EQ(0x4F, (int)g_gfx_target_bits[18]);
    APPLY(2, 1, 2, 1, 0xA1, 0xA2);
    EXPECT_WANT();
    EXPECT_EQ(2, pending(g_drawbuf_current));
}

UTEST(bda, APL_3_zero_skips_one)
{
    T16();
    APPLY(0, 0, 2, 1, 0x00, 0xA1);
    want_byte(1, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, APL_4_run_of_zero_value_skips)
{
    T16();
    APPLY(0, 0, 4, 1, 0xFF, 0x03, 0x00, 0xA1);
    want_byte(3, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, APL_5_run_xors)
{
    T16();
    APPLY(0, 0, 4, 1, 0xFF, 0x03, 0x5A, 0xA1);
    want_bytes(0, 2, 0xB4);
    want_byte(3, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, APL_6_run_value_ff)
{
    T16();
    APPLY(0, 0, 2, 1, 0xFF, 0x02, 0xFF);
    want_bytes(0, 1, 0x11);
    EXPECT_WANT();
}

UTEST(bda, APL_7_run_of_0)
{
    T16();
    APPLY(0, 0, 1, 1, 0xFF, 0x00, 0x5A, 0xA1);
    want_byte(0, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, APL_8_run_of_255)
{
    T320();
    APPLY(0, 0, 255, 1, 0xFF, 0xFF, 0x5A);
    want_bytes(0, 254, 0xB4);
    EXPECT_WANT();
    EXPECT_TRUE(one_mark(0, 0, 254, 0));
}

UTEST(bda, APL_9_literal_edges)
{
    T16();
    APPLY(0, 0, 2, 1, 0xFE, 0x01);
    want_byte(0, 0x10);
    want_byte(1, 0xEF);
    EXPECT_WANT();
}

UTEST(bda, APL_10_rows)
{
    T16();
    APPLY(1, 1, 2, 2, 0xA1, 0xA2, 0xA3, 0xA4);
    want_byte(17, 0x4F);
    want_byte(18, 0x4C);
    want_byte(33, 0x4D);
    want_byte(34, 0x4A);
    EXPECT_WANT();
    EXPECT_TRUE(one_mark(1, 1, 2, 2));
}

UTEST(bda, APL_11_run_past_the_row)
{
    T16();
    APPLY(1, 0, 3, 2, 0xFF, 0x05, 0x5A, 0xA1, 0xA2, 0xA3);
    want_bytes(1, 5, 0xB4);
    want_byte(17, 0x4F);
    want_byte(18, 0x4C);
    want_byte(19, 0x4D);
    EXPECT_WANT();
    EXPECT_TRUE(one_mark(1, 0, 3, 1));
}

UTEST(bda, APL_12_exact_fill)
{
    T16();
    APPLY(0, 0, 3, 1, 0xFF, 0x03, 0x5A);
    want_bytes(0, 2, 0xB4);
    EXPECT_WANT();
}

UTEST(bda, APL_13_all_skip)
{
    T16();
    APPLY(0, 0, 16, 1, 0xFF, 0x10, 0x00);
    EXPECT_WANT();
    EXPECT_EQ(1, pending(g_drawbuf_current));
}

UTEST(bda, APL_14_x_and_y)
{
    T16();
    static const struct {
        int16_t x, y;
        size_t off;
    } points[] = {{0, 0, 0}, {15, 0, 15}, {0, 7, 112}, {15, 7, 127}};
    for (size_t k = 0; k < NSYM(points); k++) {
        model_reset();
        APPLY(points[k].x, points[k].y, 1, 1, 0xA1);
        want_byte(points[k].off, 0x4F);
        EXPECT_WANT();
    }
}

UTEST(bda, APL_15_no_origin)
{
    TM();
    APPLY(1, 1, 1, 1, 0xA1);
    EXPECT_EQ(0x4F, (int)g_gfx_target_bits[25]);
    EXPECT_EQ(PREFILL, (int)g_gfx_target_bits[77]);
    want_byte(25, 0x4F);
    EXPECT_WANT();
    EXPECT_TRUE(one_mark(5, 3, 5, 3));
}

UTEST(bda, APL_16_stride)
{
    T320();
    APPLY(5, 3, 1, 1, 0xA1);
    want_byte(965, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, APL_17_ignored_fields)
{
    T16();
    uint8_t *spans = block_of(BYTES(0xA1));
    BDA_DELTA d = {7, 0, 0, 1, 1, 99};
    bda_apply_delta(spans, &d);
    want_byte(0, 0x4F);
    EXPECT_WANT();
    EXPECT_TRUE(one_mark(0, 0, 0, 0));
}

UTEST(bda, APL_18_width_0)
{
    T16();
    APPLY(4, 2, 0, 3, 0xA1);
    EXPECT_WANT();
    EXPECT_TRUE(one_mark(4, 2, 3, 4));
}

UTEST(bda, APL_19_height_0)
{
    T16();
    APPLY(4, 2, 3, 0, 0xA1);
    EXPECT_WANT();
    EXPECT_TRUE(one_mark(4, 2, 6, 1));
}

UTEST(bda, APL_20_width_from_8000h)
{
    T320();
    size_t n = 128 * 3 + 3;
    uint8_t *spans = block_new(n);
    for (size_t i = 0; i < 128; i++) {
        spans[i * 3] = 0xFF;
        spans[i * 3 + 1] = 0xFF;
        spans[i * 3 + 2] = 0x5A;
    }
    spans[128 * 3] = 0xFF;
    spans[128 * 3 + 1] = 0x80;
    spans[128 * 3 + 2] = 0x5A;
    BDA_DELTA d = {2, 0, 0, -32768, 1, (uint16_t)n};
    bda_apply_delta(spans, &d);
    want_bytes(0, 32767, 0xB4);
    EXPECT_WANT();
    EXPECT_EQ(PREFILL, (int)g_gfx_target_bits[32768]);
    EXPECT_TRUE(one_mark(0, 0, 319, 0));
}

UTEST(bda, APL_21_height_from_8000h)
{
    T16();
    uint8_t *spans = block_new(32768);
    memset(spans, 0xA1, 32768);
    BDA_DELTA d = {2, 1, 0, 1, -32768, 0};
    bda_apply_delta(spans, &d);
    static const size_t off[] = {1, 17, 33, 49, 65, 81, 97, 113};
    for (size_t k = 0; k < NSYM(off); k++) {
        want_byte(off[k], 0x4F);
    }
    EXPECT_WANT();
    EXPECT_TRUE(one_mark(1, 0, 1, 7));
}

UTEST(bda, APL_22_high_byte_of_width)
{
    T320();
    APPLY(0, 0, 0x0102, 1, 0xFF, 0xFF, 0x5A, 0xFF, 0x03, 0x5A);
    want_bytes(0, 257, 0xB4);
    EXPECT_WANT();
}

UTEST(bda, APL_23_16_bit_sums)
{
    T16();
    APPLY(32767, 0, 2, 1, 0xA1, 0xA2);
    EXPECT_WANT();
    EXPECT_EQ(0, pending(g_drawbuf_current));
    model_reset();
    APPLY(0, 32767, 1, 2, 0xA1, 0xA2);
    EXPECT_WANT();
    EXPECT_EQ(0, pending(g_drawbuf_current));
}

UTEST(bda, APL_24_side_effects)
{
    T16();
    uint64_t t = host_time_ns();
    APPLY(0, 0, 3, 1, 0xFF, 0x02, 0x5A, 0xFF, 0x01, 0x00);
    EXPECT_EQ(0x1234, (int)g_gfx_color);
    EXPECT_EQ(NO_RECT, (int)g_mda_dirty_rect.x1);
    EXPECT_EQ(NO_RECT, (int)g_mda_dirty_rect.y1);
    EXPECT_EQ(NO_RECT, (int)g_mda_dirty_rect.x2);
    EXPECT_EQ(NO_RECT, (int)g_mda_dirty_rect.y2);
    EXPECT_EQ(t, host_time_ns());
}

UTEST(bda, APL_25_left)
{
    T16();
    APPLY(-1, 0, 2, 1, 0xA1, 0xA2);
    want_byte(0, 0x4C);
    EXPECT_WANT();
    model_reset();
    APPLY(-1, 1, 1, 1, 0xA1);
    want_byte(15, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, APL_26_right)
{
    T16();
    APPLY(15, 7, 2, 1, 0xA1, 0xA2);
    want_byte(127, 0x4F);
    EXPECT_WANT();
    model_reset();
    APPLY(16, 0, 1, 1, 0xA1);
    want_byte(16, 0x4F);
    EXPECT_WANT();
    // The bound's last byte itself, past the bitmap, where the model cannot see.
    static uint8_t guarded[160];
    memset(guarded, 0x5A, sizeof guarded);
    g_gfx_target_bits = guarded + 16;
    g_gfx_target_stride = 16;
    g_gfx_target_rows = 8;
    APPLY(15, 7, 2, 1, 0xA1, 0xA2);
    EXPECT_EQ(0xFB, (int)guarded[16 + 127]);
    EXPECT_EQ(0x5A, (int)guarded[16 + 128]);
    g_gfx_target_bits = NULL;
}

UTEST(bda, APL_27_top)
{
    T16();
    APPLY(0, -1, 1, 1, 0xA1);
    EXPECT_WANT();
    model_reset();
    APPLY(16, -1, 1, 1, 0xA1);
    want_byte(0, 0x4F);
    EXPECT_WANT();
    model_reset();
    APPLY(15, -1, 1, 1, 0xA1);
    EXPECT_WANT();
}

UTEST(bda, APL_28_bottom)
{
    T16();
    APPLY(0, 8, 1, 1, 0xA1);
    EXPECT_WANT();
    model_reset();
    APPLY(-1, 8, 1, 1, 0xA1);
    want_byte(127, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, APL_29_run_across)
{
    T16();
    APPLY(14, 7, 4, 1, 0xFF, 0x04, 0x77);
    want_bytes(126, 127, 0x99);
    EXPECT_WANT();
    model_reset();
    APPLY(-2, 0, 4, 1, 0xFF, 0x04, 0x77);
    want_bytes(0, 1, 0x99);
    EXPECT_WANT();
}

UTEST(bda, APL_30_skip_across)
{
    T16();
    APPLY(14, 7, 5, 1, 0xFF, 0x04, 0x00, 0xA1);
    EXPECT_WANT();
    model_reset();
    APPLY(-3, 0, 5, 1, 0xFF, 0x04, 0x00, 0xA1);
    want_byte(1, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, APL_31_no_usable_target)
{
    ASSERT_TRUE(start());
    static uint8_t guarded[48];
    memset(guarded, 0x5A, sizeof guarded);
    uint8_t *bits = guarded + 16;
    // A usable target takes the pixel, so the sub-cases below can fail.
    g_gfx_target_bits = bits;
    g_gfx_target_stride = 4;
    g_gfx_target_rows = 2;
    APPLY(1, 1, 1, 1, 0xA1);
    EXPECT_EQ(0xFB, (int)bits[5]);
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
        APPLY(0, 0, 1, 1, 0xA1);
        for (size_t i = 0; i < sizeof guarded; i++) {
            EXPECT_EQ(0x5A, (int)guarded[i]);
        }
    }
    g_gfx_target_bits = NULL;
}

UTEST(bda, APL_32_32_bit_offset)
{
    T320();
    APPLY(32767, 199, 1, 1, 0xA1);
    EXPECT_EQ(PREFILL, (int)g_gfx_target_bits[30911]);
    EXPECT_WANT();
}

UTEST(bda, APL_33_product)
{
    T320();
    APPLY(0, 205, 1, 1, 0xA1);
    EXPECT_EQ(PREFILL, (int)g_gfx_target_bits[64]);
    EXPECT_WANT();
    APPLY(319, 199, 1, 1, 0xA1);
    want_byte(63999, 0x4F);
    EXPECT_WANT();
    APPLY(320, 199, 1, 1, 0xA1);
    EXPECT_WANT();
}

UTEST(bda, APL_34_extremes)
{
    T16();
    APPLY(-32768, -32768, 1, 1, 0xA1);
    EXPECT_WANT();
    APPLY(32767, 32767, 1, 1, 0xA1);
    EXPECT_WANT();
    T320();
    APPLY(127, 102, 2, 1, 0xB1, 0xB2);
    want_byte(32767, 0x5F);
    want_byte(32768, 0x5C);
    EXPECT_WANT();
}

// ----------------------------------------------------------------------------------- the plays

static char play_dir[700];

// A play case: T320, its defaults, the log on from here.
static bool play_setup(void)
{
    if (!case_start(320, 200, 0, 0)) {
        return false;
    }
    if (!make_dir_of_save("play", play_dir, sizeof play_dir)) {
        return false;
    }
    steps_n = 0;
    log_on = true;
    return true;
}

static bool save_as(const char *file) { return write_named(play_dir, file, fb, fb_n); }

static bool save_x(void) { return save_as("X.BDA"); }

// bda_play("x", delay), from a writable copy.
static int16_t play_x(int16_t delay)
{
    char name[8] = "x";
    return bda_play(name, delay);
}

#define PLAY_SETUP() ASSERT_TRUE(play_setup())
#define SAVE_X() ASSERT_TRUE(save_x())

// K's four bytes on T320.
static void want_k(void)
{
    want_byte(323, 0x11);
    want_byte(324, 0x22);
    want_byte(643, 0x33);
    want_byte(644, 0x44);
}

// F-KE: frame k is 'R(k - 1, 0, 1, 1; A1) E'; played with argument 2.
static void fb_ke(void)
{
    fb_fp(4, 5);
    for (uint16_t k = 1; k <= 3; k++) {
        fb_pixel_frame((uint16_t)(k - 1), 0, 0xA1);
    }
}

// -------------------------------------------------------------------------------- the names

UTEST(bda, NAM_1_no_extension)
{
    PLAY_SETUP();
    fb_ft(1, 0);
    SAVE_X();
    char name[8] = "x";
    EXPECT_EQ(0, (int)bda_play(name, 0));
    EXPECT_EQ(0, strcmp(g_sprintf_buf, "x.bda"));
    EXPECT_EQ(0, strcmp(name, "x"));
}

UTEST(bda, NAM_2_length_5)
{
    PLAY_SETUP();
    fb_ft(1, 0);
    SAVE_X();
    char name[8] = "x.bda";
    EXPECT_EQ(0, (int)bda_play(name, 0));
    EXPECT_EQ(0, memcmp(name, "x\0bda", 6));
    EXPECT_EQ(0, strcmp(g_sprintf_buf, "x.bda"));
}

UTEST(bda, NAM_3_any_extension)
{
    PLAY_SETUP();
    fb_ft(1, 0);
    SAVE_X();
    char name[8] = "x.xyz";
    EXPECT_EQ(0, (int)bda_play(name, 0));
    EXPECT_EQ(0, memcmp(name, "x\0xyz", 6));
    EXPECT_EQ(0, strcmp(g_sprintf_buf, "x.bda"));
}

// ------------------------------------------------------------------------------- the key frame

UTEST(bda, KF_1_raw_key)
{
    PLAY_SETUP();
    fb_ft(1, 0);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    EXPECT_WANT();
    EXPECT_TRUE(screen_is_want());
    EXPECT_STEPS(R2, R3);
}

// ------------------------------------------------------------------------------ F-PACK
// (test_msh.c)

enum { SYM_END = 256, SYM_RLE = 0x90 };

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)((uint16_t)v >> 8);
}

// A whole payload in an exact-size malloc block from its tree (pairs of children) and code bytes:
// +0 the unpacked-size word (0: not read), +4 the node count, the tree, the code.
static uint8_t *payload_raw(const int16_t *tree, int nodes, const uint8_t *code, size_t code_len,
                            uint16_t *size)
{
    size_t total = 6 + (size_t)nodes * 4 + code_len;
    uint8_t *p = malloc(total);
    if (p == NULL) {
        exit(98);
    }
    memset(p, 0, 6);
    put16(p + 4, nodes);
    for (int i = 0; i < nodes * 2; i++) {
        put16(p + 6 + i * 2, tree[i]);
    }
    if (code_len > 0) {
        memcpy(p + 6 + nodes * 4, code, code_len);
    }
    *size = (uint16_t)total;
    return p;
}

// The comb encoder: distinct symbols in order of first appearance, code of the i-th = i ones then
// a zero, LSB first, the last byte zero-padded. Calls nothing in engine/draw.
static uint8_t *encode_symbols(const int *syms, size_t n, uint16_t *size)
{
    static int table[512];
    int d = 0;
    size_t bits = 0;
    for (size_t i = 0; i < n; i++) {
        int k = 0;
        while (k < d && table[k] != syms[i]) {
            k++;
        }
        if (k == d) {
            table[d++] = syms[i];
        }
        bits += (size_t)k + 1;
    }
    size_t code_len = (bits + 7) / 8;
    uint8_t *code = calloc(code_len + 1, 1);
    int16_t *tree = malloc(sizeof(int16_t) * 2 * (size_t)(d + 1));
    if (code == NULL || tree == NULL) {
        exit(98);
    }
    for (int i = 0; i < d; i++) {
        tree[i * 2] = (int16_t)~table[i];
        tree[i * 2 + 1] = (int16_t)(i + 1 < d ? i + 1 : ~table[i]);
    }
    size_t at = 0;
    for (size_t i = 0; i < n; i++) {
        int k = 0;
        while (table[k] != syms[i]) {
            k++;
        }
        for (int b = 0; b < k; b++) {
            code[at / 8] = (uint8_t)(code[at / 8] | (1u << (at % 8)));
            at++;
        }
        at++;
    }
    uint8_t *p = payload_raw(tree, d, code, code_len, size);
    free(tree);
    free(code);
    return p;
}

// A packed key frame of the picture px (w x h, RLE90 literals, the end symbol) at (0, 0).
static void fb_key_packed(const uint8_t *px, int w, int h, uint8_t flags)
{
    size_t n = (size_t)w * (size_t)h;
    int *syms = malloc(sizeof(int) * (n * 2 + 1));
    if (syms == NULL) {
        exit(98);
    }
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        syms[k++] = px[i];
        if (px[i] == SYM_RLE) {
            syms[k++] = 0;
        }
    }
    syms[k++] = SYM_END;
    uint16_t size = 0;
    uint8_t *payload = encode_symbols(syms, k, &size);
    free(syms);
    fb_u16(0);
    fb_u16(0);
    fb_u16(0);
    fb_u16(size);
    fb_u16(0);
    fb_u16((uint16_t)w);
    fb_u16((uint16_t)h);
    fb_byte(flags);
    fb_byte(0x9D);
    fb_copy(payload, size);
    free(payload);
}

static const uint8_t PACK_PICTURE[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};

static void want_pack_picture(void)
{
    for (size_t row = 0; row < 3; row++) {
        for (size_t col = 0; col < 4; col++) {
            want_byte(row * 320 + col, PACK_PICTURE[row * 4 + col]);
        }
    }
}

static void packed_ready(void)
{
    g_unpack_buf_size = 64000;
    decomp_buffer_init();
}

UTEST(bda, KF_2_packed_key)
{
    PLAY_SETUP();
    packed_ready();
    fb_start();
    fb_head(1, 0);
    fb_key_packed(PACK_PICTURE, 4, 3, 0x08);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_pack_picture();
    EXPECT_WANT();
    EXPECT_TRUE(screen_is_want());
}

UTEST(bda, KF_3_flag_bit_3_only)
{
    PLAY_SETUP();
    fb_start();
    fb_head(1, 0);
    fb_key_raw(0, 3, 1, 2, 2, 0x06, BYTES(0x11, 0x22, 0x33, 0x44));
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    EXPECT_WANT();

    PLAY_SETUP();
    packed_ready();
    fb_start();
    fb_head(1, 0);
    fb_key_packed(PACK_PICTURE, 4, 3, 0xF8);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_pack_picture();
    EXPECT_WANT();
}

UTEST(bda, KF_4_x_and_y_words)
{
    PLAY_SETUP();
    fb_start();
    fb_head(1, 0);
    fb_key_raw(0, 0x0102, 3, 3, 2, 0, BYTES(1, 2, 3, 4, 5, 6));
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_byte(1218, 1);
    want_byte(1219, 2);
    want_byte(1220, 3);
    want_byte(1538, 4);
    want_byte(1539, 5);
    want_byte(1540, 6);
    EXPECT_WANT();
}

UTEST(bda, KF_5_raw_length)
{
    PLAY_SETUP();
    fb_start();
    fb_head(2, 0);
    fb_key_raw(0, 10, 10, 2, 3, 0, BYTES(1, 2, 3, 4, 5, 6));
    fb_pixel_frame(0, 0, 0xA1);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    EXPECT_EQ(0x4F, (int)g_gfx_target_bits[0]);
}

UTEST(bda, KF_6_packed_length)
{
    PLAY_SETUP();
    packed_ready();
    fb_start();
    fb_head(2, 0);
    fb_key_packed(PACK_PICTURE, 4, 3, 0x08);
    fb_pixel_frame(0, 0, 0xA1);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    EXPECT_EQ(0xA0, (int)g_gfx_target_bits[0]);
}

static size_t live_at_r3;

static void see_live(uint64_t now)
{
    if (now == R3) {
        live_at_r3 = mem_test_live();
    }
}

UTEST(bda, KF_7_buff_block)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    size_t baseline = mem_test_live();
    live_at_r3 = 0;
    step_hook = see_live;
    EXPECT_EQ(0, (int)play_x(2));
    EXPECT_EQ(baseline + 1, live_at_r3);
    EXPECT_EQ(baseline, mem_test_live());
}

// ---------------------------------------------------------------------------------- the palette

static bool pal_seen;
static bool pal_ok;

static void see_palette(uint64_t now)
{
    if (now != R3) {
        return;
    }
    pal_seen = true;
    pal_ok = true;
    const uint8_t *dac = host_dac();
    for (int i = 0; i < 768; i++) {
        pal_ok = pal_ok && g_palette[i] == (uint8_t)(i % 64) && dac[i] == (uint8_t)(i % 64);
    }
}

UTEST(bda, PAL_1_palette_before_the_key)
{
    PLAY_SETUP();
    fb_ft(2, 0);
    SAVE_X();
    pal_seen = false;
    pal_ok = false;
    step_hook = see_palette;
    (void)play_x(0);
    EXPECT_TRUE(pal_seen);
    EXPECT_TRUE(pal_ok);
}

// ----------------------------------------------------------------------------------- the frames

UTEST(bda, FRM_1_count)
{
    PLAY_SETUP();
    fb_fp(3, 0);
    fb_pixel_frame(0, 0, 0xA1);
    fb_pixel_frame(1, 0, 0xA2);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    want_byte(0, 0x4F);
    want_byte(1, 0x4C);
    EXPECT_WANT();
    EXPECT_TRUE(screen_is_want());
}

// A tick handler counting game_poll's calls of it: enabled, it shows whether any poll ran.
static int handler_calls;

static void count_handler(void) { handler_calls++; }

// FRM-2 to FRM-5: a play with no frame in it: K only, [R2, R3], no poll.
static int play_no_frames(uint16_t header)
{
    if (!play_setup()) {
        return 1;
    }
    fb_ft(header, 0);
    if (!save_x()) {
        return 2;
    }
    handler_calls = 0;
    timer_set_tick_handler(count_handler);
    if (play_x(0) != 0) {
        return 3;
    }
    want_k();
    if (!target_is_want()) {
        return 4;
    }
    if (handler_calls != 0) {
        return 5;
    }
    xs_clear();
    xs_add(R2);
    xs_add(R3);
    return steps_match() ? 0 : 6;
}

UTEST(bda, FRM_2_count_1) { EXPECT_EQ(0, play_no_frames(1)); }

UTEST(bda, FRM_3_count_0) { EXPECT_EQ(0, play_no_frames(0)); }

UTEST(bda, FRM_4_count_8000h) { EXPECT_EQ(0, play_no_frames(0x8000)); }

UTEST(bda, FRM_5_count_ffffh) { EXPECT_EQ(0, play_no_frames(0xFFFF)); }

UTEST(bda, FRM_6_high_byte_of_count)
{
    PLAY_SETUP();
    fb_ft(0x0102, 0);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    xs_clear();
    xs_add(R2);
    xs_add(R3);
    for (uint64_t k = 4; k <= 260; k++) {
        xs_add(k * 1000000000ULL / 70ULL);
    }
    EXPECT_EQ((size_t)259, xs_n);
    EXPECT_EQ(3714285714ULL, xs[258]);
    EXPECT_XS();
    EXPECT_EQ(371, (int)g_timer_ticks);
}

UTEST(bda, FRM_7_record_fields)
{
    PLAY_SETUP();
    fb_fp(2, 0);
    FB_R(0x0105, 2, 3, 2, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6);
    fb_word(3);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    want_byte(901, 0x4F);
    want_byte(902, 0x4C);
    want_byte(903, 0x4D);
    want_byte(1221, 0x4A);
    want_byte(1222, 0x4B);
    want_byte(1223, 0x48);
    EXPECT_WANT();

    // The height's high byte: 258 rows, of which the bitmap holds the first 200.
    PLAY_SETUP();
    fb_fp(2, 0);
    fb_word(2);
    fb_u16(0);
    fb_u16(0);
    fb_u16(1);
    fb_u16(0x0102);
    fb_u16(258);
    fb_fill(0xA1, 258);
    fb_word(3);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    for (size_t row = 0; row < 200; row++) {
        want_byte(row * 320, 0x4F);
    }
    EXPECT_WANT();
}

UTEST(bda, FRM_8_high_byte_of_size)
{
    PLAY_SETUP();
    fb_fp(3, 0);
    fb_word(2);
    fb_u16(0);
    fb_u16(0);
    fb_u16(256);
    fb_u16(1);
    fb_u16(256);
    fb_fill(0xA1, 256);
    fb_word(3);
    fb_word(1);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    want_bytes(0, 255, 0x4F);
    EXPECT_WANT();
    EXPECT_EQ(PREFILL, (int)g_gfx_target_bits[256]);
}

UTEST(bda, FRM_9_size_from_8000h)
{
    PLAY_SETUP();
    fb_fp(3, 0);
    fb_word(2);
    fb_u16(0);
    fb_u16(0);
    fb_u16(320);
    fb_u16(125);
    fb_u16(40000);
    fb_fill(0xA1, 40000);
    fb_word(3);
    fb_pixel_frame(10, 130, 0xA2);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_bytes(0, 39999, 0x4F);
    want_byte(323, 0xB0);
    want_byte(324, 0x83);
    want_byte(643, 0x92);
    want_byte(644, 0xE5);
    want_byte(41610, 0x4C);
    EXPECT_WANT();
}

UTEST(bda, FRM_10_size_64000)
{
    PLAY_SETUP();
    fb_fp(3, 0);
    fb_word(2);
    fb_u16(0);
    fb_u16(0);
    fb_u16(320);
    fb_u16(200);
    fb_u16(64000);
    fb_fill(0xA1, 64000);
    fb_word(3);
    fb_word(1);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_bytes(0, 63999, 0x4F);
    want_byte(323, 0xB0);
    want_byte(324, 0x83);
    want_byte(643, 0x92);
    want_byte(644, 0xE5);
    EXPECT_WANT();
}

UTEST(bda, FRM_11_size_0)
{
    PLAY_SETUP();
    // The last frame proves the alignment: a span byte too many or too few would misread it.
    fb_fp(4, 0);
    fb_rect(0, 0, 0, 0, NULL, 0);
    fb_word(3);
    fb_word(1);
    fb_pixel_frame(3, 0, 0xA1);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    want_byte(3, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, FRM_12_two_records)
{
    PLAY_SETUP();
    fb_fp(2, 0);
    FB_R(5, 0, 1, 1, 0xA1);
    FB_R(6, 0, 1, 1, 0xA2);
    fb_word(3);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    want_byte(5, 0x4F);
    want_byte(6, 0x4C);
    EXPECT_WANT();
    EXPECT_EQ(0x4F, (int)g_screen[5]);
    EXPECT_EQ(0x4C, (int)g_screen[6]);
}

// The target's byte b at the present of frame 1 (the first retrace after R3 with delay 0).
static int byte_at_frame_1;

static void see_frame_1(uint64_t now)
{
    if (now == 57142857ULL) {
        byte_at_frame_1 = g_gfx_target_bits[0];
    }
}

UTEST(bda, FRM_13_no_change_word)
{
    PLAY_SETUP();
    fb_fp(3, 0);
    fb_word(1);
    fb_pixel_frame(0, 0, 0xA1);
    SAVE_X();
    byte_at_frame_1 = -1;
    step_hook = see_frame_1;
    EXPECT_EQ(0, (int)play_x(0));
    EXPECT_EQ(PREFILL, byte_at_frame_1);
    EXPECT_EQ(0x4F, (int)g_gfx_target_bits[0]);
}

UTEST(bda, FRM_14_other_first_words)
{
    static const uint16_t words[] = {0, 0x0102, 0x0203, 0xFFFF};
    for (size_t k = 0; k < NSYM(words); k++) {
        PLAY_SETUP();
        fb_fp(3, 0);
        fb_word(words[k]);
        fb_pixel_frame(0, 0, 0xA1);
        SAVE_X();
        byte_at_frame_1 = -1;
        step_hook = see_frame_1;
        EXPECT_EQ(0, (int)play_x(0));
        EXPECT_EQ(PREFILL, byte_at_frame_1);
        EXPECT_EQ(0x4F, (int)g_gfx_target_bits[0]);
    }
}

UTEST(bda, FRM_17_words_after_a_record)
{
    PLAY_SETUP();
    fb_fp(3, 0);
    FB_R(0, 0, 1, 1, 0xA1);
    fb_word(1);
    fb_word(5);
    FB_R(1, 0, 1, 1, 0xA2);
    fb_word(3);
    fb_pixel_frame(2, 0, 0xA3);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    want_byte(0, 0x4F);
    want_byte(1, 0x4C);
    want_byte(2, 0x4D);
    EXPECT_WANT();
}

UTEST(bda, FRM_18_low_byte_2_after_a_record)
{
    PLAY_SETUP();
    fb_fp(3, 0);
    FB_R(0, 0, 1, 1, 0xA1);
    fb_word(0x0102);
    fb_word(3);
    fb_pixel_frame(1, 0, 0xA2);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    want_byte(0, 0x4F);
    want_byte(1, 0x4C);
    EXPECT_WANT();
}

UTEST(bda, FRM_19_low_byte_3_after_a_record)
{
    PLAY_SETUP();
    fb_fp(3, 0);
    FB_R(0, 0, 1, 1, 0xA1);
    fb_word(0x0203);
    fb_word(3);
    fb_pixel_frame(1, 0, 0xA2);
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(0));
    want_k();
    want_byte(0, 0x4F);
    want_byte(1, 0x4C);
    EXPECT_WANT();
}

static int byte_323_at_frame_1;

static void see_323(uint64_t now)
{
    if (now == 57142857ULL) {
        byte_323_at_frame_1 = g_gfx_target_bits[323];
    }
}

UTEST(bda, FRM_20_xor_persists)
{
    PLAY_SETUP();
    fb_fp(3, 0);
    fb_pixel_frame(3, 1, 0xA1);
    fb_pixel_frame(3, 1, 0xA1);
    SAVE_X();
    byte_323_at_frame_1 = -1;
    step_hook = see_323;
    EXPECT_EQ(0, (int)play_x(0));
    EXPECT_EQ(0xB0, byte_323_at_frame_1);
    EXPECT_EQ(0x11, (int)g_gfx_target_bits[323]);
}

static int target_10_at_50, screen_10_at_50;

static void poke_at_50(uint64_t now)
{
    if (now == 50 * MS) {
        target_10_at_50 = g_gfx_target_bits[10];
        screen_10_at_50 = g_screen[10];
        g_gfx_target_bits[20] = 0x01;
    }
}

UTEST(bda, FRM_21_target_and_screen)
{
    PLAY_SETUP();
    fb_fp(2, 5);
    fb_pixel_frame(10, 0, 0xA1);
    SAVE_X();
    target_10_at_50 = -1;
    screen_10_at_50 = -1;
    step_hook = poke_at_50;
    EXPECT_EQ(0, (int)play_x(2));
    EXPECT_EQ(0x4F, target_10_at_50);
    EXPECT_EQ(PREFILL, screen_10_at_50);
    EXPECT_EQ(0x4F, (int)g_screen[10]);
    EXPECT_EQ(PREFILL, (int)g_screen[20]);
}

// ------------------------------------------------------------------------------------ the wait

// A play of F-T(n, d) with arg, its steps left in steps.
static int play_ft(uint16_t count, uint16_t delay, int16_t arg)
{
    fb_ft(count, delay);
    if (!save_x()) {
        return 7;
    }
    return play_x(arg);
}

UTEST(bda, WAI_1_argument_replaces_the_files)
{
    PLAY_SETUP();
    EXPECT_EQ(0, play_ft(2, 5, 2));
    EXPECT_STEPS(R2, R3, 50 * MS, 60 * MS, 71428571ULL);
    EXPECT_EQ(7, (int)g_timer_ticks);
}

UTEST(bda, WAI_2_argument_0_keeps_the_files)
{
    PLAY_SETUP();
    EXPECT_EQ(0, play_ft(2, 2, 0));
    EXPECT_STEPS(R2, R3, 50 * MS, 60 * MS, 71428571ULL);
}

UTEST(bda, WAI_3_exactly_the_deadline)
{
    PLAY_SETUP();
    EXPECT_EQ(0, play_ft(2, 1, 0));
    EXPECT_STEPS(R2, R3, 50 * MS, 57142857ULL);
}

UTEST(bda, WAI_4_delay_5)
{
    PLAY_SETUP();
    EXPECT_EQ(0, play_ft(2, 5, 0));
    EXPECT_STEPS(R2, R3, 50 * MS, 60 * MS, 70 * MS, 80 * MS, 90 * MS, 100000000ULL);
    EXPECT_EQ(10, (int)g_timer_ticks);
}

UTEST(bda, WAI_5_delay_0)
{
    PLAY_SETUP();
    EXPECT_EQ(0, play_ft(3, 0, 0));
    EXPECT_STEPS(R2, R3, 57142857ULL, 71428571ULL);
    EXPECT_EQ(7, (int)g_timer_ticks);
}

UTEST(bda, WAI_6_high_byte_of_argument)
{
    PLAY_SETUP();
    EXPECT_EQ(0, play_ft(2, 5, 0x0100));
    xs_clear();
    xs_add(R2);
    xs_add(R3);
    xs_ms(50, 2600);
    xs_add(2614285714ULL);
    EXPECT_EQ((size_t)259, xs_n);
    EXPECT_XS();
}

UTEST(bda, WAI_7_high_byte_of_the_files)
{
    PLAY_SETUP();
    EXPECT_EQ(0, play_ft(2, 0x0102, 0));
    xs_clear();
    xs_add(R2);
    xs_add(R3);
    xs_ms(50, 2620);
    xs_add(2628571428ULL);
    EXPECT_EQ((size_t)261, xs_n);
    EXPECT_XS();
}

UTEST(bda, WAI_8_argument_minus_1)
{
    PLAY_SETUP();
    EXPECT_EQ(0, play_ft(3, 5, -1));
    EXPECT_STEPS(R2, R3, 57142857ULL, 71428571ULL);
}

UTEST(bda, WAI_9_unsigned_compare)
{
    PLAY_SETUP();
    EXPECT_EQ(0, play_ft(2, 5, -32768));
    xs_clear();
    xs_add(R2);
    xs_add(R3);
    xs_ms(50, 327720);
    xs_add(327728571428ULL);
    EXPECT_EQ((size_t)32771, xs_n);
    EXPECT_XS();
}

UTEST(bda, WAI_10_deadline_wraps)
{
    PLAY_SETUP();
    g_timer_ticks = 65526;
    EXPECT_EQ(0, play_ft(3, 5, 20));
    EXPECT_STEPS(R2, R3, 57142857ULL, 71428571ULL);
    EXPECT_EQ(65532, (int)g_timer_ticks);
}

UTEST(bda, WAI_11_deadline_0)
{
    PLAY_SETUP();
    g_timer_ticks = 65513;
    EXPECT_EQ(0, play_ft(2, 5, 20));
    EXPECT_STEPS(R2, R3, 57142857ULL);
    EXPECT_EQ(65517, (int)g_timer_ticks);
}

UTEST(bda, WAI_12_deadline_ffffh)
{
    PLAY_SETUP();
    g_timer_ticks = 65512;
    EXPECT_EQ(0, play_ft(2, 5, 20));
    xs_clear();
    xs_add(R2);
    xs_add(R3);
    xs_ms(50, 240);
    xs_add(242857142ULL);
    EXPECT_EQ((size_t)23, xs_n);
    EXPECT_XS();
    EXPECT_EQ(65535, (int)g_timer_ticks);
}

UTEST(bda, WAI_13_ticks_wrap_past_the_deadline)
{
    PLAY_SETUP();
    g_timer_ticks = 65492;
    jump_at(470000000ULL);
    EXPECT_EQ(0, play_ft(3, 5, 20));
    xs_clear();
    xs_add(R2);
    xs_add(R3);
    xs_ms(50, 240);
    xs_add(242857142ULL);
    xs_add(470000000ULL);
    xs_ms(480, 655800);
    xs_add(655814285714ULL);
    EXPECT_EQ((size_t)65558, xs_n);
    EXPECT_XS();
    EXPECT_EQ(0, (int)g_timer_ticks);
}

UTEST(bda, WAI_14_late_no_catch_up)
{
    PLAY_SETUP();
    jump_at(200000000ULL);
    EXPECT_EQ(0, play_ft(4, 5, 5));
    EXPECT_STEPS(R2, R3, 50 * MS, 60 * MS, 70 * MS, 80 * MS, 90 * MS, 100000000ULL, 200000000ULL,
                 214285714ULL, 220 * MS, 230 * MS, 240 * MS, 250 * MS, 260 * MS, 271428571ULL);
    EXPECT_EQ(27, (int)g_timer_ticks);
}

UTEST(bda, WAI_15_tick_update_before_the_test)
{
    PLAY_SETUP();
    jump_at(150000000ULL);
    EXPECT_EQ(0, play_ft(3, 5, 5));
    EXPECT_STEPS(R2, R3, 50 * MS, 60 * MS, 70 * MS, 80 * MS, 90 * MS, 100000000ULL, 150000000ULL,
                 157142857ULL);
}

// ------------------------------------------------------------------------------------ the input

static void want_ke_all(void)
{
    want_k();
    want_bytes(0, 2, 0x4F);
}

UTEST(bda, KEY_1_no_input)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(2));
    want_ke_all();
    EXPECT_WANT();
}

UTEST(bda, KEY_2_before_the_call)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    HostInput in = key_down(0x1E);
    ASSERT_TRUE(host_push_input(&in));
    EXPECT_EQ(0, (int)play_x(2));
    want_ke_all();
    EXPECT_WANT();
}

UTEST(bda, KEY_3_at_the_keys_present)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    push_at(R3, key_down(0x1E));
    EXPECT_EQ(0, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
    want_ke_all();
    EXPECT_WANT();
}

UTEST(bda, KEY_4_button_at_the_keys_present)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    push_at(R3, button_down());
    EXPECT_EQ(0, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
    want_ke_all();
    EXPECT_WANT();
}

UTEST(bda, KEY_5_first_sleep_of_frame_1)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    push_at(50 * MS, key_down(0x1E));
    EXPECT_EQ(1, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
    want_k();
    want_byte(0, 0x4F);
    EXPECT_WANT();
    EXPECT_EQ(0x4F, (int)g_screen[0]);
    EXPECT_EQ(0, (int)g_input_count);
}

UTEST(bda, KEY_6_last_sleep_of_frame_1)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    push_at(60 * MS, key_down(0x1E));
    EXPECT_EQ(1, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
    want_k();
    want_byte(0, 0x4F);
    EXPECT_WANT();
    EXPECT_EQ(0x4F, (int)g_screen[0]);
}

UTEST(bda, KEY_7_at_frame_2s_present)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    push_at(100000000ULL, key_down(0x1E));
    EXPECT_EQ(1, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
    want_k();
    want_bytes(0, 1, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, KEY_8_frame_2s_wait)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    push_at(80 * MS, key_down(0x1E));
    EXPECT_EQ(1, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
    want_k();
    want_bytes(0, 1, 0x4F);
    EXPECT_WANT();
}

UTEST(bda, KEY_9_last_frames_wait)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    push_at(110 * MS, key_down(0x1E));
    EXPECT_EQ(0, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
    want_ke_all();
    EXPECT_WANT();
    (void)kbd_poll();
    INPUT_EVENT ev;
    EXPECT_NE(0, (int)input_get(&ev));
    EXPECT_EQ(0, (int)g_input_count);
}

UTEST(bda, KEY_10_release)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    push_at(50 * MS, key_up(0x1E));
    EXPECT_EQ(0, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
}

UTEST(bda, KEY_11_mouse_move)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    HostInput move = {HOST_MOUSE_MOVE, 0, false, false, 0, 9, 9, 0};
    push_at(50 * MS, move);
    EXPECT_EQ(0, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
    EXPECT_EQ(9, (int)g_mouse_x);
}

UTEST(bda, KEY_12_button)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    push_at(50 * MS, button_down());
    EXPECT_EQ(1, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
}

static bool handler_pushed;

static void pushing_handler(void)
{
    if (!handler_pushed) {
        HostInput in = key_down(0x1E);
        handler_pushed = host_push_input(&in);
    }
}

UTEST(bda, KEY_13_at_frame_1s_poll)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    handler_pushed = false;
    timer_set_tick_handler(pushing_handler);
    EXPECT_EQ(1, (int)play_x(2));
    EXPECT_TRUE(handler_pushed);
    want_k();
    EXPECT_WANT();
    timer_disable_tick_handler();
}

static int pause_calls;

static void pause_hook(char *text, int16_t color, int16_t dx, int16_t dy)
{
    (void)text;
    (void)color;
    (void)dx;
    (void)dy;
    pause_calls++;
}

UTEST(bda, KEY_14_f10)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    pause_calls = 0;
    tick_set_pause_box(pause_hook);
    push_at(50 * MS, key_down(0x44));
    EXPECT_EQ(1, (int)play_x(2));
    EXPECT_TRUE(pushes[0].done);
    EXPECT_EQ(1, pause_calls);
    tick_set_pause_box(NULL);
}

// -------------------------------------------------------------------------------------- the end

UTEST(bda, END_1_returns_0_and_frees)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    size_t baseline = mem_test_live();
    EXPECT_EQ(0, (int)play_x(2));
    EXPECT_EQ(baseline, mem_test_live());
}

UTEST(bda, END_2_returns_1_and_frees)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    size_t baseline = mem_test_live();
    push_at(50 * MS, key_down(0x1E));
    EXPECT_EQ(1, (int)play_x(2));
    EXPECT_EQ(baseline, mem_test_live());
}

UTEST(bda, END_3_side_effects)
{
    PLAY_SETUP();
    fb_ke();
    SAVE_X();
    EXPECT_EQ(0, (int)play_x(2));
    EXPECT_EQ(0x1234, (int)g_gfx_color);
    EXPECT_EQ(NO_RECT, (int)g_mda_dirty_rect.x1);
    EXPECT_EQ(NO_RECT, (int)g_mda_dirty_rect.y1);
    EXPECT_EQ(NO_RECT, (int)g_mda_dirty_rect.x2);
    EXPECT_EQ(NO_RECT, (int)g_mda_dirty_rect.y2);
}

// ------------------------------------------------------------------------------------ the trace

#ifdef SJPORT_TRACE

UTEST(bda, TRC_1_trace_counts)
{
    PLAY_SETUP();
    fb_fp(3, 0);
    fb_pixel_frame(0, 0, 0xA1);
    fb_word(1);
    SAVE_X();
    char trace_dir[800];
    snprintf(trace_dir, sizeof trace_dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_make_dirs(trace_dir));
    trace_enable(trace_dir);
    trace_begin_run("SJ");
    EXPECT_EQ(0, (int)play_x(0));
    ASSERT_TRUE(trace_finish());

    static const char expected[] = "run\tmodule\tfunction\tcalls\tfirst\n"
                                   "0\tSJ\tbda_play\t1\t1\n"
                                   "0\tSJ\tmsh_draw\t1\t2\n"
                                   "0\tSJ\tgame_poll\t2\t3\n"
                                   "0\tSJ\tbda_apply_delta\t1\t4\n";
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

// -------------------------------------------------------------------------- the dumps' oracle

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP(                                                                            \
                "SJPORT_GAME_DIR is not set: the bda_dump cases need the pictures' oracle");       \
        }                                                                                          \
    } while (0)

static bool dump_read(const char *rel, uint8_t **data, size_t *size)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", FMT_PICTURES_OUT, rel);
    *data = host_load_file(path, size);
    return *data != NULL;
}

static const struct {
    const char *upper;
    const char *lower;
    int16_t arg;
    int pictures;
} DUMP_FILES[] = {
    {"INTRO", "intro", 20, 79}, {"SPINN", "spinn", 10, 30}, {"FINALE", "finale", 10, 50}};

static int dump_keys, dump_keys_00, dump_bad_size;

// Every "bda/<NAME>_<nn>.idx" key of index.json.
static bool dumps_read(void)
{
    uint8_t *index = NULL;
    size_t size = 0;
    dump_keys = 0;
    dump_keys_00 = 0;
    dump_bad_size = 0;
    if (!dump_read("index.json", &index, &size)) {
        return false;
    }
    bool ok = true;
    const char *p = (const char *)index;
    while (ok && (p = strstr(p, "\"bda/")) != NULL) {
        const char *base = p + 5;
        const char *end = strchr(base, '"');
        const char *suffix = end != NULL ? strstr(base, ".idx") : NULL;
        ok = suffix != NULL && suffix < end && suffix - base >= 3 && suffix[-3] == '_';
        if (!ok) {
            break;
        }
        int w = 0;
        int h = 0;
        ok = sscanf(end + 1, ": {\"width\": %d, \"height\": %d}", &w, &h) == 2;
        if (!ok) {
            break;
        }
        if (w != 320 || h != 200) {
            dump_bad_size++;
        }
        if (atoi(suffix - 2) == 0) {
            dump_keys_00++;
        }
        dump_keys++;
        p = end;
    }
    host_free(index);
    return ok;
}

// The pictures of one play, every g_screen change against the next distinct one.
static uint8_t *dump_pictures[100];
static int dump_n, dump_cur, dump_mismatches;
static uint8_t dump_last[64000];

static bool dump_load(size_t file)
{
    dump_n = DUMP_FILES[file].pictures;
    for (int k = 0; k < dump_n; k++) {
        char rel[64];
        snprintf(rel, sizeof rel, "bda/%s_%02d.idx", DUMP_FILES[file].upper, k);
        uint8_t *data = NULL;
        size_t size = 0;
        if (!dump_read(rel, &data, &size) || size != 64000) {
            return false;
        }
        dump_pictures[k] = data;
    }
    dump_cur = -1;
    dump_mismatches = 0;
    memset(dump_last, PREFILL, sizeof dump_last);
    return true;
}

static void dump_free(void)
{
    for (int k = 0; k < dump_n; k++) {
        host_free(dump_pictures[k]);
    }
    dump_n = 0;
}

// The index of the next picture different from the current one, or dump_n.
static int dump_next(void)
{
    int next = dump_cur + 1;
    while (dump_cur >= 0 && next < dump_n &&
           memcmp(dump_pictures[next], dump_pictures[dump_cur], 64000) == 0) {
        next++;
    }
    return next;
}

static void dump_see(void)
{
    if (memcmp(g_screen, dump_last, 64000) == 0) {
        return;
    }
    int next = dump_next();
    if (next >= dump_n || memcmp(g_screen, dump_pictures[next], 64000) != 0) {
        dump_mismatches++;
    } else {
        dump_cur = next;
    }
    memcpy(dump_last, g_screen, 64000);
}

static void dump_step(uint64_t now)
{
    (void)now;
    dump_see();
}

// One play of a shipped file on T320 with the unpack buffer of its callers.
static int dump_play(size_t file, int16_t arg, void (*hook)(uint64_t now), int16_t *result)
{
    if (!case_start(320, 200, 0, 0) || !content_set_installation(game_dir())) {
        return 100;
    }
    g_unpack_buf_size = 64000;
    decomp_buffer_init();
    step_hook = hook;
    log_on = true;
    char name[16];
    snprintf(name, sizeof name, "%s", DUMP_FILES[file].lower);
    *result = bda_play(name, arg);
    return 0;
}

UTEST(bda_dump, DMP_1_index)
{
    DUMP_NEEDED();
    ASSERT_TRUE(dumps_read());
    EXPECT_EQ(159, dump_keys);
    EXPECT_EQ(3, dump_keys_00);
    EXPECT_EQ(0, dump_bad_size);
}

UTEST(bda_dump, DMP_2_every_frame)
{
    DUMP_NEEDED();
    for (size_t f = 0; f < NSYM(DUMP_FILES); f++) {
        int16_t result = -1;
        ASSERT_TRUE(dump_load(f));
        ASSERT_EQ(0, dump_play(f, DUMP_FILES[f].arg, dump_step, &result));
        dump_see();
        step_hook = NULL;
        EXPECT_EQ(0, (int)result);
        EXPECT_EQ(0, dump_mismatches);
        EXPECT_GE(dump_cur, 0);
        EXPECT_EQ(dump_n, dump_next());
        dump_free();
    }
}

UTEST(bda_dump, DMP_3_palettes)
{
    DUMP_NEEDED();
    for (size_t f = 0; f < NSYM(DUMP_FILES); f++) {
        int16_t result = -1;
        ASSERT_EQ(0, dump_play(f, DUMP_FILES[f].arg, NULL, &result));
        ASSERT_EQ(0, (int)result);
        char rel[32];
        snprintf(rel, sizeof rel, "bda/%s.pal", DUMP_FILES[f].upper);
        uint8_t *pal = NULL;
        size_t size = 0;
        ASSERT_TRUE(dump_read(rel, &pal, &size));
        ASSERT_EQ((size_t)768, size);
        EXPECT_EQ(0, memcmp(g_palette, pal, 768));
        EXPECT_EQ(0, memcmp(host_dac(), pal, 768));
        host_free(pal);
    }
}

UTEST(bda_dump, DMP_4_callers_delay)
{
    DUMP_NEEDED();
    static const uint64_t times[] = {15642857142ULL, 2942857142ULL, 4942857142ULL};
    for (size_t f = 0; f < NSYM(DUMP_FILES); f++) {
        int16_t result = -1;
        ASSERT_EQ(0, dump_play(f, DUMP_FILES[f].arg, NULL, &result));
        EXPECT_EQ(0, (int)result);
        EXPECT_EQ(times[f], host_time_ns());
    }
}

UTEST(bda_dump, DMP_5_files_delay)
{
    DUMP_NEEDED();
    int16_t result = -1;
    ASSERT_EQ(0, dump_play(1, 0, NULL, &result));
    EXPECT_EQ(0, (int)result);
    EXPECT_EQ(1528571428ULL, host_time_ns());
}

UTEST(bda_dump, DMP_6_missing_path_reported)
{
    DUMP_NEEDED();
    uint8_t *data = NULL;
    size_t size = 123;
    EXPECT_FALSE(dump_read("bda/NO_SUCH_FILE.idx", &data, &size));
    EXPECT_TRUE(data == NULL);
}

UTEST_MAIN();

#endif

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
