// [DR-1.0.1 #104] shared.scroller (TA-1.0.1.4 §4.7, §8, AD-9 (m); GD-1.0.1 RL-1, RL-3, RL-4;
// coding plan CP_104 §4, D-7): game/shared's scroller_tick, scroller_stop, scroller_start and
// scroller_run.
//
// Four suites. scroller always runs. Each case starts from the program image of every module it
// touches, a scratch installation (SCRATCH/<case>/game) and save folder (SCRATCH/<case>/save) of
// synthetic test data: unpacked MSH pictures with flags 1, as the game's, each (20 + 7i) wide with
// its own pixel values and a few transparent ones, under the callers' manifest names (SJINTRO0-2,
// DEFSF0, FINALE0) in the installation and under the base "scr" (SCR0-4) in the save folder, and a
// 320 x 200 NEBULA1.PCX of its own, its palette all 20 (x 4 in the file): not game data
// (REQ-1.0.1 NFR-7). A 320 x 200 target filled with the pattern P, g_screen prefilled with Q
// (never P), and virtual time with an observer that pushes host events, watches the DAC and runs
// the frame check. The unit cases call the functions directly and set g_timer_ticks by hand.
//
// The frame check compares every frame of a run with MODEL, the test's own step function written
// from CP_104 C-3/C-4 (SJ_decomp work/xmatch/disasm_sj.txt 0x3c63e-0x3cbad), never calling scroller
// code: the positions, the placements, the gone test with AD-9 (m)'s 0070h for a NULL slot, and
// the end. The expected target is the background with the live pictures blitted (the key their
// first pixel), the expected screen the last one with each live picture's clipped rectangle and
// each strip copied from the expected target. The observer reads the scroller's globals through
// game/shared/shared_test.h only to see when a step has been drawn (g_scroll_next_tick changed and
// g_scroll_redraw 0 again); the case compares the last frame after the return.
//
// scroller_sandbox reads SJPORT_GAME_DIR's pictures and NEBULA1.PCX and skips without it;
// scroller_trace exists only under SJPORT_TRACE. Every case asserts the hand-off store empty first
// and clears it last, and ends with shutdown_init.
//
// Built a second time with SHARED_SCROLLER_EXITS as test_shared_scroller_exits, whose
// scroller_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake and
// matches its stderr. main refuses to run without SDL's dummy video driver, which keeps every
// fatal's box on stderr.
//
// [DR-1.0.1 #375] SC-1-SC-4 (TA-1.0.1.12 §4.10, §10 T-3.3, AD-14; coding plan CP_375 §4): the
// call hook's record, set by start, holds every call Mel reports. scroller_tick plays its song at
// a step when it has one and none plays; in virtual time its playing branch on a song of the
// case's own (12 ticks: ended a second later). start brings Mel down, so no case inherits a started
// Mel.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// [DR-1.0.1 #375]
#include "audio/audio.h"
#include "audio/audio_test.h"
#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/shared/shared_test.h"
#include "host/host.h"

#include <stdarg.h>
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

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))
#define MS 1000000ULL
#define TICK_NS (10ULL * MS)

enum { W = 320, H = 200, SCREEN = W * H, N_UPDATE = 50, PIC_MAX = 8, PAL = 768 };

// The disassembly's constants (CP_104 C-3, C-4): the start (4, 199), 200 below, the default delay
// 19h, the gap 2, the strip limit C7h, the MSH height at +6, AD-9 (m)'s 0070h.
enum {
    X0 = 4,
    Y0 = 199,
    BELOW = 200,
    DELAY_DEFAULT = 25,
    GAP = 2,
    STRIP_LIMIT = 199,
    NULL_HEIGHT = 0x70
};

// Set-1 make codes of the keys the cases type.
enum { K_A = 0x1E, K_B = 0x30 };

// ------------------------------------------------------------------------------------- fixtures

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
    int exports;
} Fixture;

static Fixture fx;

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

// The synthetic NEBULA1.PCX: 320 x 200, every pixel a literal 40h + ((x + 3y) & 3Fh), the palette
// all 80 (20 after the loader's >> 2).
static uint8_t pcx_px(int x, int y) { return (uint8_t)(0x40 + ((x + 3 * y) & 0x3F)); }

enum { PCX_HEADER = 0x80, PCX_PAL_FILE = 80, PCX_PAL = 20 };

static bool pcx_file(void)
{
    static uint8_t b[PCX_HEADER + SCREEN + PAL];
    memset(b, 0, sizeof b);
    b[0] = 0x0A;
    b[1] = 5;
    b[2] = 1;
    b[3] = 8;
    b[8] = (uint8_t)((W - 1) & 0xFF);
    b[9] = (uint8_t)((W - 1) >> 8);
    b[10] = (uint8_t)(H - 1);
    b[0x42] = (uint8_t)(W & 0xFF);
    b[0x43] = (uint8_t)(W >> 8);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b[PCX_HEADER + y * W + x] = pcx_px(x, y);
        }
    }
    memset(b + PCX_HEADER + SCREEN, PCX_PAL_FILE, PAL);
    return put(fx.game, "NEBULA1.PCX", b, sizeof b);
}

// The pictures the model knows: index i's bytes, NULL for a picture without a file.
typedef struct Pic {
    uint8_t *bytes;
    bool host; // host_load_file's block (the sandbox's), else malloc's
} Pic;

static Pic pics[PIC_MAX];
static int pics_n;

static void pics_free(void)
{
    for (int i = 0; i < PIC_MAX; i++) {
        if (pics[i].bytes != NULL) {
            if (pics[i].host) {
                host_free(pics[i].bytes);
            } else {
                free(pics[i].bytes);
            }
        }
        pics[i].bytes = NULL;
        pics[i].host = false;
    }
    pics_n = 0;
}

static uint8_t pic_key(int i) { return (uint8_t)(0x10 + i); }

// Picture i's pixel: its key (transparent) where (3x + 5y) mod 11 is 0, the first pixel among them;
// else 80h + 10h i + (x + 2y) mod 15.
static uint8_t pic_px(int i, int x, int y)
{
    if ((x * 3 + y * 5) % 11 == 0) {
        return pic_key(i);
    }
    return (uint8_t)(0x80 + 0x10 * i + (x + 2 * y) % 15);
}

// Picture i, (20 + 7i) x h, flags 1, as <dir>/<upper><i>.MSH.
static bool pic_put(const char *dir, const char *upper, int i, int h)
{
    int w = 20 + 7 * i;
    size_t n = 9 + (size_t)w * (size_t)h;
    uint8_t *b = calloc(n, 1);
    if (b == NULL) {
        exit(98);
    }
    b[4] = (uint8_t)w;
    b[6] = (uint8_t)h;
    b[7] = (uint8_t)(h >> 8);
    b[8] = 1;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            b[9 + y * w + x] = pic_px(i, x, y);
        }
    }
    pics[i].bytes = b;
    pics[i].host = false;
    char rel[64];
    snprintf(rel, sizeof rel, "%s%d.MSH", upper, i);
    return put(dir, rel, b, n);
}

// The base's n pictures of these heights: a manifest base in the installation, "scr" in the save
// folder; a height of 0 leaves picture i without a file.
static bool pics_make(const char *base, const int *heights, int n)
{
    pics_free();
    char upper[16];
    size_t len = strlen(base);
    if (len >= sizeof upper || n > PIC_MAX) {
        return false;
    }
    for (size_t i = 0; i <= len; i++) {
        upper[i] = (base[i] >= 'a' && base[i] <= 'z') ? (char)(base[i] - 'a' + 'A') : base[i];
    }
    const char *dir = strcmp(base, "scr") == 0 ? fx.save : fx.game;
    for (int i = 0; i < n; i++) {
        if (heights[i] > 0 && !pic_put(dir, upper, i, heights[i])) {
            return false;
        }
    }
    pics_n = n;
    return content_set_installation(fx.game);
}

// [DR-1.0.1 #375] The call hook's record (TA-1.0.1.12 §4.10; coding plan CP_375 D-1): every call
// Mel reports, the first REC_MAX kept and all counted in g_rec_n. The fixture's start clears it
// and sets the hook; rec_slice gives the kept calls [from, to) as "init", "shutdown", "play <n>",
// "stop" and "sound <n>" joined by spaces ("" for none), rec_text the whole record.
enum { REC_MAX = 4096 };
static AudioCall g_rec[REC_MAX];
static int g_rec_n;

static void rec_hook(const AudioCall *call, void *ctx)
{
    (void)ctx;
    if (g_rec_n < REC_MAX) {
        g_rec[g_rec_n] = *call;
    }
    g_rec_n++;
}

static void rec_start(void)
{
    g_rec_n = 0;
    audio_test_set_call_hook(rec_hook, NULL);
}

#ifndef SHARED_SCROLLER_EXITS
static const char *rec_slice(int from, int to)
{
    static char text[REC_MAX * 14 + 1];
    static const char *const names[] = {"init", "shutdown", "play", "stop", "sound"};
    size_t n = 0;
    text[0] = '\0';
    for (int i = from < 0 ? 0 : from; i < to && i < REC_MAX; i++) {
        const AudioCall *c = &g_rec[i];
        const char *sep = n == 0 ? "" : " ";
        int k = c->kind == AUDIO_CALL_MUSIC_PLAY || c->kind == AUDIO_CALL_SOUND_PLAY
                    ? snprintf(text + n, sizeof text - n, "%s%s %d", sep, names[c->kind], c->number)
                    : snprintf(text + n, sizeof text - n, "%s%s", sep, names[c->kind]);
        if (k < 0 || (size_t)k >= sizeof text - n) {
            break;
        }
        n += (size_t)k;
    }
    return text;
}

static const char *rec_text(void) { return rec_slice(0, g_rec_n); }
#endif

// Every module the functions touch at its program image, virtual time at 0 without an observer.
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
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    tick_set_pause_box(NULL);
    draw_reset();
    draw_test_fail_alloc(0);
    files_reset();
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    anim_reset();
    gui_reset();
    // [DR-1.0.1 #126] g_party is game/world's from C5: world_reset right before shared_reset,
    // app_start's order (TA-1.0.1.5 §4.6; CP_126 D-8).
    world_reset();
    shared_reset();
    util_reset();
    audio_reset(); // [DR-1.0.1 #375] Mel down (CP_375 D-2), the record cleared and the hook set
    rec_start();
    return true;
}

// The case's folders rebuilt from nothing: the installation with NEBULA1.PCX, the save folder and
// the current game.
static bool setup(const char *leaf)
{
    if (!start()) {
        return false;
    }
    pics_free();
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    snprintf(fx.game, sizeof fx.game, "%s/game", fx.root);
    snprintf(fx.save, sizeof fx.save, "%s/save", fx.root);
    snprintf(fx.current, sizeof fx.current, "%s/current", fx.root);
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.game) || !host_make_dirs(fx.save) ||
        !host_make_dirs(fx.current)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    return pcx_file() && content_set_installation(fx.game);
}

// --------------------------------------------------------------------------------- the screen

// The patterns P (the target) and Q (g_screen), which differ at every pixel.
static uint8_t pat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }
static uint8_t qat(int x, int y) { return (uint8_t)(pat(x, y) ^ 0xA5); }

static DRAWBUF *tgt;

// The target filled with P, current, its update list empty; g_screen Q; a mouse present.
static void screen(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, N_UPDATE, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            tgt->bits[y * W + x] = pat(x, y);
            g_screen[y * W + x] = qat(x, y);
        }
    }
    drawbuf_select(tgt);
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
    g_mouse_present = 1;
}

// ---------------------------------------------------------------------------------- the model

static int16_t t_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int16_t t_add(int16_t a, int16_t b) { return t_s16((uint16_t)((uint16_t)a + (uint16_t)b)); }

static int16_t t_le16(const uint8_t *p) { return t_s16((uint16_t)(p[0] | p[1] << 8)); }

typedef struct Model {
    bool armed, started, done;
    int16_t count, delay; // delay: the effective one (0 is 25)
    uint64_t t0;          // virtual time at the call
    int slot[2];          // the picture index in each slot, -1 for NULL
    int16_t y[2];
    int16_t si, di;
    int steps;
    uint16_t next; // g_scroll_next_tick after the last step checked
    int gone_step; // the step at which a picture was freed with no replacement, and its y
    int16_t gone_y;
    char miss[256]; // the first mismatch
    uint8_t bg[SCREEN], tgt[SCREEN], scr[SCREEN], scr0[SCREEN];
} Model;

static Model m;

static void miss(const char *fmt, ...)
{
    if (m.miss[0] != '\0') {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(m.miss, sizeof m.miss, fmt, ap);
    va_end(ap);
}

// A slot's height: its picture's word at +6, AD-9 (m) 1's 0070h for NULL.
static int16_t m_height(int slot)
{
    return slot < 0 ? (int16_t)NULL_HEIGHT : t_le16(pics[slot].bytes + 6);
}

static bool m_gone(int slot, int16_t y)
{
    return t_s16((uint16_t)(0u - (uint16_t)m_height(slot))) > y;
}

static int m_load(int i) { return i < pics_n && i < PIC_MAX && pics[i].bytes != NULL ? i : -1; }

// The picture blitted at (x, y) into the expected target, its key skipped, clipped to the screen.
static void m_blit(const uint8_t *img, int x, int y)
{
    int w = t_le16(img + 4);
    int h = t_le16(img + 6);
    uint8_t key = img[9];
    for (int sy = 0; sy < h; sy++) {
        for (int sx = 0; sx < w; sx++) {
            int dx = x + sx;
            int dy = y + sy;
            uint8_t v = img[9 + sy * w + sx];
            if (dx >= 0 && dx < W && dy >= 0 && dy < H && v != key) {
                m.tgt[dy * W + dx] = v;
            }
        }
    }
}

// The expected target's rectangle, clipped, into the expected screen (a mark and the present).
static void m_copy(int x1, int y1, int x2, int y2)
{
    x1 = x1 < 0 ? 0 : x1;
    y1 = y1 < 0 ? 0 : y1;
    x2 = x2 > W - 1 ? W - 1 : x2;
    y2 = y2 > H - 1 ? H - 1 : y2;
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            m.scr[y * W + x] = m.tgt[y * W + x];
        }
    }
}

#ifndef SHARED_SCROLLER_EXITS
// Before the call: the run's count and delay; the scroller's globals cleared, so a start is seen.
static void model_arm(int16_t count, int16_t delay)
{
    memset(&m, 0, sizeof m);
    m.armed = true;
    m.count = count;
    m.delay = delay != 0 ? delay : DELAY_DEFAULT;
    m.t0 = host_time_ns();
    SharedTestScroller zero;
    memset(&zero, 0, sizeof zero);
    shared_test_scroller_set(&zero);
}
#endif

// C-4's setup and C-3: pictures 0 and (count > 1) 1, the positions; the screen as it is now.
static void model_start(void)
{
    m.started = true;
    m.slot[0] = m_load(0);
    m.si = 1;
    m.slot[1] = -1;
    if (m.si < m.count) {
        m.slot[1] = m_load(1);
        m.si = 2;
    }
    m.y[0] = Y0;
    m.y[1] = t_add(m_height(m.slot[0]), BELOW);
    m.di = -1;
    m.next = (uint16_t)(1 + m.delay);
    memcpy(m.bg, tgt->bits, SCREEN);
    memcpy(m.tgt, m.bg, SCREEN);
    memcpy(m.scr, g_screen, SCREEN);
    memcpy(m.scr0, g_screen, SCREEN);
}

// One slot's check of C-4 (other: the other slot).
static void model_slot(int s)
{
    int o = 1 - s;
    if (m.slot[s] < 0 || !m_gone(m.slot[s], m.y[s])) {
        return;
    }
    if (m.si < m.count) {
        m.slot[s] = m_load(m.si);
        m.si++;
        m.y[s] = t_add(t_add(m.y[o], m_height(m.slot[o])), GAP);
    } else {
        m.slot[s] = -1;
        m.di = (int16_t)(m.slot[o] >= 0 ? o : s);
        m.gone_step = m.steps + 1;
        m.gone_y = m.y[s];
    }
}

// One step: the positions, the frame, the slot checks, the end test.
static void model_step(void)
{
    for (int s = 0; s < 2; s++) {
        m.y[s] = t_add(m.y[s], -1);
    }
    memcpy(m.tgt, m.bg, SCREEN);
    for (int s = 0; s < 2; s++) {
        if (m.slot[s] >= 0) {
            m_blit(pics[m.slot[s]].bytes, X0, m.y[s]);
        }
    }
    for (int s = 0; s < 2; s++) {
        if (m.slot[s] >= 0) {
            const uint8_t *img = pics[m.slot[s]].bytes;
            int top = m.y[s];
            int bottom = top + t_le16(img + 6) - 1;
            if (top <= H - 1 && bottom >= 0) {
                m_copy(X0, top, X0 + t_le16(img + 4) - 1, bottom);
            }
        }
    }
    for (int s = 0; s < 2; s++) {
        if (m.slot[s] >= 0) {
            int y1 = t_add(m_height(m.slot[s]), m.y[s]);
            if (y1 < STRIP_LIMIT) {
                int y2 = y1 + 1 > STRIP_LIMIT ? STRIP_LIMIT : y1 + 1;
                m_copy(0, y1, W - 1, y2);
            }
        }
    }
    model_slot(0);
    model_slot(1);
    m.steps++;
    if (m.di == 0) {
        m.done = m_gone(m.slot[0], m.y[0]);
    } else if (m.di == 1) {
        m.done = m_gone(m.slot[1], m.y[1]);
    }
    m.next = (uint16_t)(m.next + (uint16_t)m.delay);
}

static void compare_bytes(const char *what, const uint8_t *got, const uint8_t *want)
{
    for (int i = 0; i < SCREEN; i++) {
        if (got[i] != want[i]) {
            miss("step %d: %s (%d, %d) is %02X, want %02X", m.steps, what, i % W, i / W, got[i],
                 want[i]);
            return;
        }
    }
}

static void model_compare_frames(void)
{
    compare_bytes("target", tgt->bits, m.tgt);
    compare_bytes("screen", g_screen, m.scr);
}

static void model_compare_positions(const SharedTestScroller *s)
{
    if (s->pos[0].y != m.y[0] || s->pos[1].y != m.y[1] || s->pos[0].x != X0 || s->pos[1].x != X0) {
        miss("step %d: positions (%d, %d) (%d, %d), want (4, %d) (4, %d)", m.steps, s->pos[0].x,
             s->pos[0].y, s->pos[1].x, s->pos[1].y, m.y[0], m.y[1]);
    }
}

// The observer's part: the start seen, then each step once it has been drawn.
static void frame_check(void)
{
    if (!m.armed) {
        return;
    }
    SharedTestScroller s;
    shared_test_scroller(&s);
    if (!m.started) {
        if (s.next_tick == (uint16_t)(1 + m.delay) && s.delay == m.delay) {
            model_start();
        }
        return;
    }
    if (s.redraw != 0 || s.next_tick == m.next) {
        return;
    }
    if (m.done) {
        miss("a step after the end (next %u)", s.next_tick);
        return;
    }
    uint16_t want = (uint16_t)(m.next + (uint16_t)m.delay);
    if (s.next_tick != want) {
        miss("step %d at an unexpected tick: next %u, want %u", m.steps + 1, s.next_tick, want);
        m.next = s.next_tick;
        return;
    }
    model_step();
    model_compare_frames();
    model_compare_positions(&s);
}

#ifndef SHARED_SCROLLER_EXITS
// After the return: the last drawn step checked, or, for a run ended by input, the frame of the
// last step drawn; then the check disarmed.
static void frame_final(void)
{
    SharedTestScroller s;
    shared_test_scroller(&s);
    if (!m.started) {
        miss("the start was never seen");
    } else if (s.redraw == 0 && s.next_tick != m.next) {
        frame_check();
    } else {
        model_compare_frames();
        if (s.redraw == 0) {
            model_compare_positions(&s);
        }
    }
    m.armed = false;
}
#endif

// ------------------------------------------------------------------------- the time observer

// Host events pushed at their times.
typedef struct Action {
    uint64_t at;
    HostInput in;
    bool done;
} Action;

static Action acts[64];
static int acts_n;
#ifndef SHARED_SCROLLER_EXITS
// PCX-1's watch: the DAC's first component took 62 at some time.
static bool watch_dac;
static bool saw_62;
#endif

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    for (int i = 0; i < acts_n; i++) {
        Action *a = &acts[i];
        if (!a->done && a->at <= now) {
            a->done = host_push_input(&a->in);
        }
    }
#ifndef SHARED_SCROLLER_EXITS
    if (watch_dac && host_dac()[0] == 62) {
        saw_62 = true;
    }
#endif
    frame_check();
}

#ifndef SHARED_SCROLLER_EXITS
static void push(uint64_t at, HostInput in)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Action *a = &acts[acts_n++];
    a->at = at;
    a->in = in;
    a->done = false;
}

// A key's make and break.
static void key(uint64_t at, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    push(at, make);
    push(at, brk);
}
#endif

// A screen case: the screen, the observer at time 0, nothing watched.
static void scr_case(void)
{
    screen();
    acts_n = 0;
#ifndef SHARED_SCROLLER_EXITS
    watch_dac = false;
    saw_62 = false;
#endif
    memset(&m, 0, sizeof m);
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

#ifndef SHARED_SCROLLER_EXITS
// The time of step k's tick in a run armed now: the clock restarts at 1 at the call (TA-1.0.1.1
// §4.4) and step k comes at tick 1 + k * delay.
static uint64_t step_at(int k)
{
    return (m.t0 / TICK_NS + (uint64_t)m.delay * (uint64_t)k) * TICK_NS;
}

// A whole run with the frame check.
static void run_case(const char *pcx, const char *base, int16_t count, int16_t song, int16_t delay)
{
    scroller_run(pcx, base, count, song, delay);
    frame_final();
}
#endif

#ifdef SHARED_SCROLLER_EXITS

// ---------------------------------------------------------------------------- the exits build

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the call returned, 98 a fixture failure.

#define EXIT_CASE(leaf)                                                                            \
    do {                                                                                           \
        ASSERT_TRUE(setup(leaf));                                                                  \
        scr_case();                                                                                \
        static const int h5[1] = {5};                                                              \
        ASSERT_TRUE(pics_make("sjintro", h5, 1));                                                  \
    } while (0)

// X-1: the first allocation, "opal", fails: error_exit(81h).
UTEST(scroller_exit, X_1_opal)
{
    EXIT_CASE("x1");
    mem_test_fail_alloc(1);
    scroller_run("nebula1.pcx", "sjintro", 1, -1, 3);
    exit(99);
}

// X-2: the second, "opal2", fails: error_exit(85h).
UTEST(scroller_exit, X_2_opal2)
{
    EXIT_CASE("x2");
    mem_test_fail_alloc(2);
    scroller_run("nebula1.pcx", "sjintro", 1, -1, 3);
    exit(99);
}

// X-3: a base of 89 'A's, a 90-character name: AD-9 (m) 2's FATAL_PORT.
UTEST(scroller_exit, X_3_name_90)
{
    EXIT_CASE("x3");
    char base[90];
    memset(base, 'A', 89);
    base[89] = '\0';
    scroller_run(NULL, base, 1, -1, 3);
    exit(99);
}

#else

// ------------------------------------------------------------------------------ the hand-off store

#define NAMES_MAX 64
#define NAME_LEN 16

typedef struct Names {
    char items[NAMES_MAX][NAME_LEN];
    size_t count;
} Names;

static bool collect_name(const char *name, HostPathKind kind, void *ctx)
{
    Names *names = ctx;
    (void)kind;
    if (names->count == NAMES_MAX || strlen(name) >= NAME_LEN) {
        return false;
    }
    snprintf(names->items[names->count++], NAME_LEN, "%s", name);
    return true;
}

// The store's named entries, exported into a fresh folder of the case.
static bool handoff_names(Names *names)
{
    char folder[PATH_LEN];
    snprintf(folder, sizeof folder, "%s/handoff_%d", fx.root, fx.exports++);
    memset(names, 0, sizeof *names);
    return files_handoff_export(folder) && host_list_folder(folder, collect_name, names);
}

static bool handoff_empty(void)
{
    Names names;
    return handoff_names(&names) && names.count == 0;
}

static bool handoff_clear(void)
{
    Names names;
    if (!handoff_names(&names)) {
        return false;
    }
    for (size_t i = 0; i < names.count; i++) {
        files_unlink(names.items[i]);
    }
    return handoff_empty();
}

#define CASE_BEGIN(name)                                                                           \
    do {                                                                                           \
        ASSERT_TRUE(setup(name));                                                                  \
        ASSERT_TRUE(handoff_empty());                                                              \
    } while (0)
#define CASE_END()                                                                                 \
    do {                                                                                           \
        EXPECT_TRUE(handoff_clear());                                                              \
        shutdown_init();                                                                           \
        pics_free();                                                                               \
    } while (0)

#define SCR_CASE(leaf)                                                                             \
    do {                                                                                           \
        CASE_BEGIN(leaf);                                                                          \
        scr_case();                                                                                \
    } while (0)

// ------------------------------------------------------------------------------------ helpers

static SharedTestScroller peek(void)
{
    SharedTestScroller s;
    shared_test_scroller(&s);
    return s;
}

// Picture i's y now.
static int16_t pos_y(int i)
{
    SharedTestScroller s = peek();
    return s.pos[i].y;
}

// A 9-byte MSH header of this height (scroller_start reads only that).
static void header(uint8_t *b, int16_t h)
{
    memset(b, 0, 9);
    b[4] = 20;
    b[6] = (uint8_t)((uint16_t)h & 0xFF);
    b[7] = (uint8_t)((uint16_t)h >> 8);
    b[8] = 1;
}

// The six globals are exactly these, else the difference on stderr.
static bool scroller_is(int16_t redraw, int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                        int16_t delay, uint16_t next, int16_t song)
{
    SharedTestScroller s = peek();
    bool ok = s.redraw == redraw && s.pos[0].x == x0 && s.pos[0].y == y0 && s.pos[1].x == x1 &&
              s.pos[1].y == y1 && s.step[0].x == 0 && s.step[0].y == -1 && s.step[1].x == 0 &&
              s.step[1].y == -1 && s.delay == delay && s.next_tick == next && s.song == song;
    if (!ok) {
        fprintf(stderr,
                "scroller {redraw %d, (%d,%d) (%d,%d), steps (%d,%d) (%d,%d), delay %d, next %u, "
                "song %d}, want {%d, (%d,%d) (%d,%d), (0,-1) (0,-1), %d, %u, %d}\n",
                s.redraw, s.pos[0].x, s.pos[0].y, s.pos[1].x, s.pos[1].y, s.step[0].x, s.step[0].y,
                s.step[1].x, s.step[1].y, s.delay, s.next_tick, s.song, redraw, x0, y0, x1, y1,
                delay, next, song);
    }
    return ok;
}

// No step comes any more: 80 polls (each one tick, with no handler) leave the globals as they are,
// while the clock moves on.
static bool steps_stopped(void)
{
    SharedTestScroller a = peek();
    uint16_t ticks = g_timer_ticks;
    for (int i = 0; i < 80; i++) {
        game_poll();
    }
    SharedTestScroller b = peek();
    bool ok = memcmp(&a, &b, sizeof a) == 0 && (uint16_t)(g_timer_ticks - ticks) >= 60;
    if (!ok) {
        fprintf(stderr, "a step after the stop: y0 %d -> %d, ticks %u -> %u\n", a.pos[0].y,
                b.pos[0].y, ticks, g_timer_ticks);
    }
    return ok;
}

// The run's frames passed the check, the steps it drew, its end by the last picture or not, and
// the final positions.
static bool run_is(int steps, bool done, int16_t y0, int16_t y1)
{
    SharedTestScroller s = peek();
    bool ok = m.miss[0] == '\0' && m.started && m.steps == steps && m.done == done &&
              s.pos[0].y == y0 && s.pos[1].y == y1;
    if (!ok) {
        fprintf(stderr,
                "run: miss \"%s\", started %d, steps %d, done %d, y (%d, %d); want %d "
                "steps, done %d, y (%d, %d)\n",
                m.miss, m.started, m.steps, m.done, s.pos[0].y, s.pos[1].y, steps, done, y0, y1);
    }
    return ok;
}

static bool all_bytes(const uint8_t *p, size_t n, uint8_t v)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != v) {
            return false;
        }
    }
    return true;
}

// Logging shutdown handlers L0-L10.
static char hlog[128];

static void log_word(const char *w)
{
    size_t len = strlen(hlog);
    snprintf(hlog + len, sizeof hlog - len, "%s%s", len > 0 ? " " : "", w);
}

#define LOGGER(n)                                                                                  \
    static void logger_##n(void) { log_word("L" #n); }
LOGGER(0)
LOGGER(1)
LOGGER(2)
LOGGER(3)
LOGGER(4)
LOGGER(5)
LOGGER(6)
LOGGER(7)
LOGGER(8)
LOGGER(10)

static void (*const loggers[9])(void) = {logger_0, logger_1, logger_2, logger_3, logger_4,
                                         logger_5, logger_6, logger_7, logger_8};

static void nine_loggers(void)
{
    shutdown_init();
    for (int i = 0; i < 9; i++) {
        shutdown_register(loggers[i], "log");
    }
}

static const char *const LOG_9 = "L8 L7 L6 L5 L4 L3 L2 L1 L0";
static const char *const LOG_10 = "L10 L8 L7 L6 L5 L4 L3 L2 L1 L0";

// --------------------------------------------------------------------------------- the start

// ST-1: from ticks 500 and redraw 1, start(h 10, song 5, delay 0): the positions, the steps, the
// redraw cleared, the default delay, the song, the clock restarted at 1, the first step at 26.
UTEST(scroller, ST_1_start)
{
    CASE_BEGIN("st1");
    SharedTestScroller pre;
    memset(&pre, 0, sizeof pre);
    pre.redraw = 1;
    shared_test_scroller_set(&pre);
    g_timer_ticks = 500;
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, 5, 0);
    EXPECT_EQ(1, N(g_timer_ticks));
    EXPECT_TRUE(scroller_is(0, 4, 199, 4, 210, 25, 26, 5));
    CASE_END();
}

// ST-2: delays 1, -1 and 7: delay and next 1/2, -1/0 (16 bits), 7/8.
UTEST(scroller, ST_2_delays)
{
    CASE_BEGIN("st2");
    uint8_t h10[9];
    header(h10, 10);
    static const int16_t delays[3] = {1, -1, 7};
    static const uint16_t nexts[3] = {2, 0, 8};
    for (int i = 0; i < 3; i++) {
        scroller_start(h10, -1, delays[i]);
        EXPECT_TRUE(scroller_is(0, 4, 199, 4, 210, delays[i], nexts[i], -1));
    }
    CASE_END();
}

// ST-3: heights -300, 0 and 32700: y1 -100, 200 and -32636 (16 bits).
UTEST(scroller, ST_3_heights)
{
    CASE_BEGIN("st3");
    static const int16_t heights[3] = {-300, 0, 32700};
    static const int16_t y1s[3] = {-100, 200, -32636};
    for (int i = 0; i < 3; i++) {
        uint8_t b[9];
        header(b, heights[i]);
        scroller_start(b, -1, 3);
        EXPECT_EQ(N(y1s[i]), N(pos_y(1)));
    }
    CASE_END();
}

// ST-4: a NULL first picture: y1 312, AD-9 (m) 1's 70h + 200.
UTEST(scroller, ST_4_null_first)
{
    CASE_BEGIN("st4");
    scroller_start(NULL, -1, 3);
    EXPECT_TRUE(scroller_is(0, 4, 199, 4, 312, 3, 4, -1));
    CASE_END();
}

static int counted_ticks;
static void count_tick(void) { counted_ticks++; }

// ST-5: start replaces a handler already set; game_poll until tick 27: that handler never runs,
// one step at 26.
UTEST(scroller, ST_5_replaces_handler)
{
    CASE_BEGIN("st5");
    counted_ticks = 0;
    timer_set_tick_handler(count_tick);
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, -1, 0);
    for (int i = 0; i < 100 && g_timer_ticks < 27; i++) {
        game_poll();
    }
    EXPECT_EQ(27, N(g_timer_ticks));
    EXPECT_EQ(0, N(counted_ticks));
    EXPECT_TRUE(scroller_is(1, 4, 198, 4, 209, 25, 51, -1));
    scroller_stop();
    CASE_END();
}

// [DR-1.0.1 #138] ST-6: from steps (7, 9) and (-5, 3), start sets both steps to (0, -1): each x
// word is written, the second slot's too (C-3; the audit's CONST-21a1a23c, -031c2d07, -538aeae0).
UTEST(scroller, ST_6_steps_written)
{
    CASE_BEGIN("st6");
    SharedTestScroller pre;
    memset(&pre, 0, sizeof pre);
    pre.step[0].x = 7;
    pre.step[0].y = 9;
    pre.step[1].x = -5;
    pre.step[1].y = 3;
    shared_test_scroller_set(&pre);
    g_timer_ticks = 500;
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, 5, 0);
    EXPECT_TRUE(scroller_is(0, 4, 199, 4, 210, 25, 26, 5));
    scroller_stop();
    CASE_END();
}

// ------------------------------------------------------------------------------ the tick handler

// TK-1: after ST-1's start: ticks 25 does nothing; 26 steps (redraw 1, next 51); 26 again nothing.
UTEST(scroller, TK_1_tick)
{
    CASE_BEGIN("tk1");
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, 5, 0);
    g_timer_ticks = 25;
    scroller_tick();
    EXPECT_TRUE(scroller_is(0, 4, 199, 4, 210, 25, 26, 5));
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] SC-1: no step, no song
    g_timer_ticks = 26;
    scroller_tick();
    EXPECT_TRUE(scroller_is(1, 4, 198, 4, 209, 25, 51, 5));
    EXPECT_STREQ("play 5", rec_text()); // [DR-1.0.1 #375] SC-1: the step's song (Mel down)
    scroller_tick();
    EXPECT_TRUE(scroller_is(1, 4, 198, 4, 209, 25, 51, 5));
    EXPECT_STREQ("play 5", rec_text()); // [DR-1.0.1 #375] SC-1
    scroller_stop();
    CASE_END();
}

// TK-2: the unsigned compare across the wrap: next FFF0h; ticks FFF0h steps (next 0009h), FFF1h
// steps (0009h <= FFF1h unsigned; next 000Ah), 0009h does nothing, 000Ah steps.
UTEST(scroller, TK_2_wrap)
{
    CASE_BEGIN("tk2");
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, -1, 0);
    SharedTestScroller s = peek();
    s.next_tick = 0xFFF0;
    shared_test_scroller_set(&s);
    static const uint16_t ticks[4] = {0xFFF0, 0xFFF1, 0x0009, 0x000A};
    static const int16_t y0s[4] = {198, 197, 197, 196};
    static const uint16_t nexts[4] = {0x0009, 0x000A, 0x000A, 0x0023};
    for (int i = 0; i < 4; i++) {
        g_timer_ticks = ticks[i];
        scroller_tick();
        EXPECT_EQ(N(y0s[i]), N(pos_y(0)));
        EXPECT_EQ(N(nexts[i]), N(peek().next_tick));
    }
    scroller_stop();
    CASE_END();
}

// TK-3: delay -1: next = ticks - 1, so three calls at tick 1 step three times.
UTEST(scroller, TK_3_delay_minus_1)
{
    CASE_BEGIN("tk3");
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, -1, -1);
    g_timer_ticks = 1;
    for (int i = 0; i < 3; i++) {
        scroller_tick();
    }
    EXPECT_TRUE(scroller_is(1, 4, 196, 4, 207, -1, 0, -1));
    scroller_stop();
    CASE_END();
}

// TK-4: song -1 and song 5 step alike (the restart's call: C-8, review). [DR-1.0.1 #375] SC-2
// (CP_375 §4): and song 0; the step plays no song for -1, else its song (Mel down).
UTEST(scroller, TK_4_songs)
{
    CASE_BEGIN("tk4");
    uint8_t h10[9];
    header(h10, 10);
    static const int16_t songs[3] = {-1, 5, 0};
    static const char *const calls[3] = {"", "play 5", "play 0"};
    for (int i = 0; i < 3; i++) {
        scroller_start(h10, songs[i], 0);
        g_timer_ticks = 26;
        g_rec_n = 0;
        scroller_tick();
        EXPECT_TRUE(scroller_is(1, 4, 198, 4, 209, 25, 51, songs[i]));
        EXPECT_STREQ(calls[i], rec_text());
    }
    scroller_stop();
    CASE_END();
}

// [DR-1.0.1 #375] SC-3 (CP_375 §4): TK-2's wrap with song 5: each step plays it (Mel down), the
// tick 0009h, no step, none.
UTEST(scroller, SC_3_wrap_song)
{
    CASE_BEGIN("sc3");
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, 5, 0);
    SharedTestScroller s = peek();
    s.next_tick = 0xFFF0;
    shared_test_scroller_set(&s);
    static const uint16_t ticks[4] = {0xFFF0, 0xFFF1, 0x0009, 0x000A};
    static const char *const calls[4] = {"play 5", "play 5", "", "play 5"};
    for (int i = 0; i < 4; i++) {
        g_timer_ticks = ticks[i];
        g_rec_n = 0;
        scroller_tick();
        EXPECT_STREQ(calls[i], rec_text());
    }
    scroller_stop();
    CASE_END();
}

// [DR-1.0.1 #375] SC-4 (CP_375 §4, D-2): song 5 playing (12 ticks of the case's own): a step plays
// none; a second later, the song ended, the next step plays it again.
UTEST(scroller, SC_4_playing)
{
    CASE_BEGIN("sc4");
    static const uint8_t lib[2][2] = {{0, 0}, {1, 0}};
    ASSERT_TRUE(audio_test_write_song(fx.game, 5, 12, lib, 2));
    ASSERT_TRUE(audio_test_write_library(fx.game, lib, 2));
    ASSERT_TRUE(content_set_installation(fx.game));
    sound_init();
    mel_music_play(5);
    ASSERT_EQ(N(1), N(mel_music_is_playing()));
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, 5, 0);
    g_rec_n = 0;
    g_timer_ticks = 26;
    scroller_tick();
    EXPECT_TRUE(scroller_is(1, 4, 198, 4, 209, 25, 51, 5));
    EXPECT_STREQ("", rec_text());
    host_advance_to_ns(host_time_ns() + 1000 * MS);
    ASSERT_EQ(N(0), N(mel_music_is_playing()));
    g_timer_ticks = 51;
    scroller_tick();
    EXPECT_TRUE(scroller_is(1, 4, 197, 4, 208, 25, 76, 5));
    EXPECT_STREQ("play 5", rec_text());
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_reset();
    scroller_stop();
    CASE_END();
}

// TK-5: delay -1 from y0 199: 32,967 steps reach -32768, one more wraps to 32767 (16 bits).
UTEST(scroller, TK_5_position_wrap)
{
    CASE_BEGIN("tk5");
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, -1, -1);
    g_timer_ticks = 1;
    for (int i = 0; i < 32967; i++) {
        scroller_tick();
    }
    EXPECT_EQ(-32768, N(pos_y(0)));
    scroller_tick();
    EXPECT_EQ(32767, N(pos_y(0)));
    EXPECT_EQ(210 - 32968, N(pos_y(1)));
    scroller_stop();
    CASE_END();
}

// SP-1: start, stop: the globals kept; 100 ticks of game_poll make no step.
UTEST(scroller, SP_1_stop)
{
    CASE_BEGIN("sp1");
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, -1, 3);
    SharedTestScroller before = peek();
    scroller_stop();
    SharedTestScroller after = peek();
    EXPECT_EQ(0, memcmp(&before, &after, sizeof before));
    for (int i = 0; i < 200 && g_timer_ticks < 101; i++) {
        game_poll();
    }
    EXPECT_EQ(101, N(g_timer_ticks));
    EXPECT_TRUE(scroller_is(0, 4, 199, 4, 210, 3, 4, -1));
    CASE_END();
}

// --------------------------------------------------------------------------------- the handlers

// HND-1: with nine loggers, start takes the tenth slot (L10 finds none); a step comes; run_all
// calls scroller_stop, which unregisters itself (L10 then fits), and no step comes after it.
UTEST(scroller, HND_1_start_registers)
{
    CASE_BEGIN("hnd1");
    nine_loggers();
    uint8_t h10[9];
    header(h10, 10);
    scroller_start(h10, -1, 3);
    shutdown_register(logger_10, "log");
    for (int i = 0; i < 100 && g_timer_ticks < 5; i++) {
        game_poll();
    }
    EXPECT_EQ(198, N(pos_y(0)));
    hlog[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ(LOG_9, hlog);
    EXPECT_TRUE(steps_stopped());
    shutdown_register(logger_10, "log");
    hlog[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ(LOG_10, hlog);
    CASE_END();
}

// HND-2: with nine loggers, a whole run leaves the tenth slot free and no step after it.
UTEST(scroller, HND_2_run_unregisters)
{
    SCR_CASE("hnd2");
    static const int h5[1] = {5};
    ASSERT_TRUE(pics_make("sjintro", h5, 1));
    nine_loggers();
    model_arm(1, 3);
    run_case(NULL, "sjintro", 1, -1, 3);
    EXPECT_TRUE(run_is(312, true, -113, -107));
    EXPECT_TRUE(steps_stopped());
    shutdown_register(logger_10, "log");
    hlog[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ(LOG_10, hlog);
    CASE_END();
}

// RST-1: every field set off the image; shared_reset: all six zero.
UTEST(scroller, RST_1_reset)
{
    CASE_BEGIN("rst1");
    SharedTestScroller s = {1, {{2, 3}, {4, 5}}, {{6, 7}, {8, 9}}, 10, 11, 12};
    shared_test_scroller_set(&s);
    SharedTestScroller set = peek();
    EXPECT_EQ(0, memcmp(&s, &set, sizeof s));
    shared_reset();
    SharedTestScroller z = peek();
    SharedTestScroller zero;
    memset(&zero, 0, sizeof zero);
    EXPECT_EQ(0, memcmp(&zero, &z, sizeof z));
    CASE_END();
}

// ------------------------------------------------------------------------------------- the runs

// RUN-1: count 1, h 5: every frame the model's; steps at ticks 4, 7, …; the picture gone at -6,
// the end at y0 -113 (AD-9 (m)); pictures and layer freed; the handler off; the save-under off.
UTEST(scroller, RUN_1_one_picture)
{
    SCR_CASE("run1");
    static const int h5[1] = {5};
    ASSERT_TRUE(pics_make("sjintro", h5, 1));
    ASSERT_EQ(7, N(g_drawbuf_erase_enabled));
    size_t live = mem_test_live();
    model_arm(1, 3);
    run_case(NULL, "sjintro", 1, -1, 3);
    EXPECT_TRUE(run_is(312, true, -113, -107));
    EXPECT_EQ(205, N(m.gone_step));
    EXPECT_EQ(-6, N(m.gone_y));
    EXPECT_EQ(1 + 3 * 313, N(peek().next_tick));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(0, N(g_drawbuf_erase_enabled));
    EXPECT_TRUE(steps_stopped());
    CASE_END();
}

// RUN-2: count 1, h 111, 112, 113: final y0 -113, -113, -114 (the 70h boundary).
UTEST(scroller, RUN_2_null_height_boundary)
{
    SCR_CASE("run2");
    static const int heights[3] = {111, 112, 113};
    static const int steps[3] = {312, 312, 313};
    static const int16_t y0s[3] = {-113, -113, -114};
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(pics_make("sjintro", &heights[i], 1));
        model_arm(1, 3);
        run_case(NULL, "sjintro", 1, -1, 3);
        EXPECT_TRUE(run_is(steps[i], true, y0s[i], (int16_t)(heights[i] + 200 - steps[i])));
        EXPECT_EQ(heights[i] + 200, N(m.gone_step));
    }
    CASE_END();
}

// RUN-3: count 2, h 4, 6: slot 1 at 204; final y0 -118, y1 -113.
UTEST(scroller, RUN_3_two_pictures)
{
    SCR_CASE("run3");
    static const int h[2] = {4, 6};
    ASSERT_TRUE(pics_make("sjintro", h, 2));
    size_t live = mem_test_live();
    model_arm(2, 3);
    run_case(NULL, "sjintro", 2, -1, 3);
    EXPECT_TRUE(run_is(317, true, -118, -113));
    EXPECT_EQ(211, N(m.gone_step));
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// RUN-4: count 3, h 5, 4, 120 (SJ's shape): slot 0 replaced at y 6 at step 205; the end as
// picture 2 goes: final y0 -121, y1 -127.
UTEST(scroller, RUN_4_three_pictures)
{
    SCR_CASE("run4");
    static const int h[3] = {5, 4, 120};
    ASSERT_TRUE(pics_make("sjintro", h, 3));
    size_t live = mem_test_live();
    model_arm(3, 3);
    run_case(NULL, "sjintro", 3, -1, 3);
    EXPECT_TRUE(run_is(332, true, -121, -127));
    EXPECT_EQ(332, N(m.gone_step));
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// RUN-5: "scr", count 5, h 3-7: replacements in slots 0, 1, 0 at steps 203, 208, 215, placed at
// 6, 8, 9; the last picture decides the end: final y0 -113, y1 -121.
UTEST(scroller, RUN_5_five_pictures)
{
    SCR_CASE("run5");
    static const int h[5] = {3, 4, 5, 6, 7};
    ASSERT_TRUE(pics_make("scr", h, 5));
    size_t live = mem_test_live();
    model_arm(5, 3);
    run_case(NULL, "scr", 5, -1, 3);
    EXPECT_TRUE(run_is(337, true, -113, -121));
    EXPECT_EQ(232, N(m.gone_step));
    EXPECT_EQ(N(live), N(mem_test_live()));
    // The model's placements, which the frames followed.
    model_arm(5, 3);
    model_start();
    int placed = 0;
    static const int at_step[3] = {203, 208, 215};
    static const int16_t at_y[3] = {6, 8, 9};
    static const int in_slot[3] = {0, 1, 0};
    int16_t si = m.si;
    while (m.steps < 216) {
        model_step();
        if (m.si != si) {
            si = m.si;
            ASSERT_LT(placed, 3);
            EXPECT_EQ(at_step[placed], N(m.steps));
            EXPECT_EQ(N(at_y[placed]), N(m.y[in_slot[placed]]));
            placed++;
        }
    }
    EXPECT_EQ(3, placed);
    m.armed = false;
    CASE_END();
}

// RUN-6: counts 0 and -1 run as count 1.
UTEST(scroller, RUN_6_counts_below_1)
{
    SCR_CASE("run6");
    static const int h5[1] = {5};
    ASSERT_TRUE(pics_make("sjintro", h5, 1));
    static const int16_t counts[2] = {0, -1};
    for (int i = 0; i < 2; i++) {
        model_arm(counts[i], 3);
        run_case(NULL, "sjintro", counts[i], -1, 3);
        EXPECT_TRUE(run_is(312, true, -113, -107));
    }
    CASE_END();
}

// RUN-7: count 2; keys A and B in one pass at step 10: the run returns that pass, freed, the
// handler off; B's event is still queued.
UTEST(scroller, RUN_7_two_keys)
{
    SCR_CASE("run7");
    static const int h[2] = {5, 6};
    ASSERT_TRUE(pics_make("sjintro", h, 2));
    size_t live = mem_test_live();
    model_arm(2, 3);
    key(step_at(10), K_A);
    key(step_at(10), K_B);
    run_case(NULL, "sjintro", 2, -1, 3);
    EXPECT_TRUE(run_is(9, false, 189, 195));
    EXPECT_EQ(1, N(peek().redraw));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(steps_stopped());
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    EXPECT_EQ(1, N(input_get(&ev)));
    EXPECT_EQ(6, N(ev.type));
    EXPECT_EQ('b', N(ev.code));
    EXPECT_EQ(0, N(input_get(&ev)));
    CASE_END();
}

// RUN-8: a key queued before the call is flushed; a key at step 20 ends the run.
UTEST(scroller, RUN_8_flush)
{
    SCR_CASE("run8");
    static const int h5[1] = {5};
    ASSERT_TRUE(pics_make("sjintro", h5, 1));
    HostInput make = {HOST_KEY, K_A, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, K_A, false, false, 0, 0, 0, 0};
    ASSERT_TRUE(host_push_input(&make));
    ASSERT_TRUE(host_push_input(&brk));
    model_arm(1, 3);
    key(step_at(20), K_B);
    run_case(NULL, "sjintro", 1, -1, 3);
    EXPECT_TRUE(run_is(19, false, 179, 185));
    CASE_END();
}

// RUN-9: a key at step 10's tick: the globals show step 10, the target still step 9's frame (no
// redraw; frame_final compares it).
UTEST(scroller, RUN_9_no_redraw_on_input)
{
    SCR_CASE("run9");
    static const int h5[1] = {5};
    ASSERT_TRUE(pics_make("sjintro", h5, 1));
    model_arm(1, 3);
    key(step_at(10), K_A);
    run_case(NULL, "sjintro", 1, -1, 3);
    EXPECT_TRUE(run_is(9, false, 189, 195));
    EXPECT_EQ(1, N(peek().redraw));
    EXPECT_EQ(N(1 + 3 * 11), N(peek().next_tick));
    // The model's step-9 frame is the target's: the oracle can fail on step 10's.
    ASSERT_TRUE(m.miss[0] == '\0');
    m.armed = true;
    model_step();
    model_compare_frames();
    EXPECT_TRUE(m.miss[0] != '\0');
    m.armed = false;
    CASE_END();
}

// RUN-10: a left press at step 10 ends the run.
UTEST(scroller, RUN_10_mouse)
{
    SCR_CASE("run10");
    static const int h5[1] = {5};
    ASSERT_TRUE(pics_make("sjintro", h5, 1));
    model_arm(1, 3);
    HostInput press = {HOST_MOUSE_BUTTON, 0, false, true, 0, 10, 10, 0};
    push(step_at(10), press);
    run_case(NULL, "sjintro", 1, -1, 3);
    EXPECT_TRUE(run_is(9, false, 189, 195));
    CASE_END();
}

// RUN-11: "scr", count 2 with no SCR1.MSH: slot 1 never drawn; the end at y0 -113 (70h).
UTEST(scroller, RUN_11_missing_second)
{
    SCR_CASE("run11");
    static const int h[2] = {3, 0};
    ASSERT_TRUE(pics_make("scr", h, 2));
    size_t live = mem_test_live();
    model_arm(2, 3);
    run_case(NULL, "scr", 2, -1, 3);
    EXPECT_TRUE(run_is(312, true, -113, -109));
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// RUN-12: "scr", count 1 with no SCR0.MSH: y1 312; the target P and the screen Q at every step (no
// mark); no end before the key at step 400 (di -1).
UTEST(scroller, RUN_12_missing_first)
{
    SCR_CASE("run12");
    static const int h[1] = {0};
    ASSERT_TRUE(pics_make("scr", h, 1));
    model_arm(1, 3);
    key(step_at(400), K_A);
    run_case(NULL, "scr", 1, -1, 3);
    EXPECT_TRUE(run_is(399, false, -201, -88));
    bool p = true;
    bool q = true;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            p = p && tgt->bits[y * W + x] == pat(x, y);
            q = q && g_screen[y * W + x] == qat(x, y);
        }
    }
    EXPECT_TRUE(p);
    EXPECT_TRUE(q);
    CASE_END();
}

// RUN-13: delay 0: steps at ticks 26, 51, 76; a key after the third.
UTEST(scroller, RUN_13_default_delay)
{
    SCR_CASE("run13");
    static const int h5[1] = {5};
    ASSERT_TRUE(pics_make("sjintro", h5, 1));
    model_arm(1, 0);
    key(step_at(3) + TICK_NS, K_A);
    run_case(NULL, "sjintro", 1, -1, 0);
    EXPECT_TRUE(run_is(3, false, 196, 202));
    EXPECT_EQ(101, N(peek().next_tick));
    EXPECT_EQ(0, N(peek().redraw));
    CASE_END();
}

// RUN-14: a base of 88 'A's: the 89-character name fits the 90 bytes; no picture; a key ends it.
UTEST(scroller, RUN_14_name_89)
{
    SCR_CASE("run14");
    char base[89];
    memset(base, 'A', 88);
    base[88] = '\0';
    model_arm(1, 3);
    key(step_at(5), K_A);
    run_case(NULL, base, 1, -1, 3);
    EXPECT_TRUE(run_is(4, false, 194, 307));
    CASE_END();
}

// ------------------------------------------------------------------------------- the palettes

static bool pcx_on(const uint8_t *bits)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            if (bits[y * W + x] != pcx_px(x, y)) {
                return false;
            }
        }
    }
    return true;
}

// PCX-1: nebula1.pcx over an old palette of 63: the fade out starts from the old palette (the DAC
// takes 62), then the file's palette in g_palette and the DAC; the background the PCX on target
// and screen; live blocks balanced.
UTEST(scroller, PCX_1_fade)
{
    SCR_CASE("pcx1");
    static const int h5[1] = {5};
    ASSERT_TRUE(pics_make("sjintro", h5, 1));
    uint8_t old[PAL];
    memset(old, 63, sizeof old);
    video_set_palette(old);
    ASSERT_TRUE(all_bytes(host_dac(), PAL, 63));
    watch_dac = true;
    size_t live = mem_test_live();
    model_arm(1, 3);
    run_case("nebula1.pcx", "sjintro", 1, -1, 3);
    EXPECT_TRUE(saw_62);
    EXPECT_TRUE(all_bytes(g_palette, PAL, PCX_PAL));
    EXPECT_TRUE(all_bytes(host_dac(), PAL, PCX_PAL));
    EXPECT_TRUE(run_is(312, true, -113, -107));
    EXPECT_TRUE(pcx_on(m.bg));
    EXPECT_TRUE(pcx_on(m.scr0));
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// PCX-2: pcx NULL: g_palette and the DAC unchanged; the first step 3 ticks after the call (a key
// then ends the run with y0 198).
UTEST(scroller, PCX_2_no_pcx)
{
    SCR_CASE("pcx2");
    static const int h5[1] = {5};
    ASSERT_TRUE(pics_make("sjintro", h5, 1));
    uint8_t pal[PAL];
    for (int i = 0; i < PAL; i++) {
        pal[i] = (uint8_t)(i % 64);
    }
    video_set_palette(pal);
    model_arm(1, 3);
    key(step_at(1), K_A);
    run_case(NULL, "sjintro", 1, -1, 3);
    EXPECT_TRUE(run_is(0, false, 198, 204));
    EXPECT_EQ(0, memcmp(g_palette, pal, PAL));
    EXPECT_EQ(0, memcmp(host_dac(), pal, PAL));
    CASE_END();
}

// ------------------------------------------------------------------------------ the sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// The sandbox's <upper>0 .. <upper><n-1>.MSH from ART as the model's pictures.
static bool pics_sandbox(const char *upper, int n)
{
    pics_free();
    for (int i = 0; i < n; i++) {
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/ART/%s%d.MSH", game_dir(), upper, i);
        size_t size = 0;
        pics[i].bytes = host_load_file(path, &size);
        pics[i].host = true;
        if (pics[i].bytes == NULL || size < 9) {
            return false;
        }
    }
    pics_n = n;
    return true;
}

// g_palette is the sandbox's NEBULA1.PCX palette (its last 768 bytes >> 2).
static bool palette_is_nebula1(void)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/NEBULA1.PCX", game_dir());
    size_t size = 0;
    uint8_t *b = host_load_file(path, &size);
    bool ok = b != NULL && size >= PAL;
    for (size_t i = 0; ok && i < PAL; i++) {
        ok = g_palette[i] == (uint8_t)(b[size - PAL + i] >> 2);
    }
    host_free(b);
    return ok;
}

// SBX-1: SJ's story as the title calls it: every frame the model's on the real pictures; 728 steps,
// final y0 -128, y1 -329; NEBULA1's palette.
UTEST(scroller_sandbox, SBX_1_story)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-1 needs the sandbox's SJINTRO pictures");
    }
    SCR_CASE("sbx1");
    ASSERT_TRUE(content_set_installation(game_dir()));
    ASSERT_TRUE(pics_sandbox("SJINTRO", 3));
    EXPECT_EQ(127, N(t_le16(pics[2].bytes + 6)));
    size_t live = mem_test_live();
    model_arm(3, 0);
    run_case("nebula1.pcx", "sjintro", 3, 0, 0);
    EXPECT_TRUE(run_is(728, true, -128, -329));
    EXPECT_TRUE(palette_is_nebula1());
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// SBX-2: the finale (NULL, "finale", 1, 0, 0) ends at step 351 (y0 -152), as its picture goes; the
// ending ("nebula1.pcx", "defsf", 1, 5, 0): the picture gone at 287 (-88), the end at 312 (-113).
UTEST(scroller_sandbox, SBX_2_endings)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-2 needs the sandbox's FINALE0 and DEFSF0");
    }
    SCR_CASE("sbx2");
    ASSERT_TRUE(content_set_installation(game_dir()));
    ASSERT_TRUE(pics_sandbox("FINALE", 1));
    model_arm(1, 0);
    run_case(NULL, "finale", 1, 0, 0);
    EXPECT_TRUE(run_is(351, true, -152, 151 + 200 - 351));
    EXPECT_EQ(351, N(m.gone_step));
    ASSERT_TRUE(pics_sandbox("DEFSF", 1));
    model_arm(1, 0);
    run_case("nebula1.pcx", "defsf", 1, 5, 0);
    EXPECT_TRUE(run_is(312, true, -113, 87 + 200 - 312));
    EXPECT_EQ(287, N(m.gone_step));
    EXPECT_EQ(-88, N(m.gone_y));
    CASE_END();
}

// ------------------------------------------------------------------------------- the traces

#ifdef SJPORT_TRACE

static bool trace_row(const char *text, int run, const char *name, int calls)
{
    char row[96];
    snprintf(row, sizeof row, "%d\tSJ\t%s\t%d\t", run, name, calls);
    const char *at = strstr(text, row);
    bool ok = at != NULL && (at == text || at[-1] == '\n');
    if (!ok) {
        fprintf(stderr, "functions.tsv lacks run %d's %s with %d calls\n", run, name, calls);
    }
    return ok;
}

// Whether run's rows name the function at all.
static bool trace_has(const char *text, int run, const char *name)
{
    char row[96];
    snprintf(row, sizeof row, "%d\tSJ\t%s\t", run, name);
    for (const char *at = strstr(text, row); at != NULL; at = strstr(at + 1, row)) {
        if (at == text || at[-1] == '\n') {
            return true;
        }
    }
    return false;
}

// TRC-1: a run ended by a key: scroller_run, scroller_start and scroller_stop once each,
// scroller_tick present.
UTEST(scroller_trace, TRC_1_functions)
{
    SCR_CASE("trc1");
    static const int h5[1] = {5};
    ASSERT_TRUE(pics_make("sjintro", h5, 1));
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", fx.root);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SJ");
    model_arm(1, 3);
    key(step_at(3), K_A);
    run_case(NULL, "sjintro", 1, -1, 3);
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(run_is(2, false, 196, 202));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(trace_row(text, 0, "scroller_run", 1));
    EXPECT_TRUE(trace_row(text, 0, "scroller_start", 1));
    EXPECT_TRUE(trace_row(text, 0, "scroller_stop", 1));
    EXPECT_TRUE(trace_has(text, 0, "scroller_tick"));
    host_free(text);
    CASE_END();
}

#endif

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_shared_scroller: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
