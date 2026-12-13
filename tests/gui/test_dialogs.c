// [DR-1.0.1 #84] gui.dialogs (TA-1.0.1.3 §4.10, §4.11, AD-9, AD-10, AD-12 (p), §8; GD:RL-5,
// GD:PD-41, GD:AC-31; TA-1.0.1 §4.13; coding plan CP_84 §4, every row but SWI, REP, PRB): the
// message box, message_box, the paged box and its page, the pause box (directly and through
// app_start's hook), the confirm, input and status boxes, the pager, the briefings, the button
// panel, gui_reset's new globals and the trace names, in virtual time with pushed host events and
// ring records. Expected values are literals worked from SJ_decomp's gui.c, gui_text.c,
// game_util.c and the disassembly through a scratch model of the geometry, the paged box's split
// and tick.c's clocks (tmp/impl84c1/model.py), never computed through engine/gui or engine/tick.
// Built a second time with GUI_DIALOGS_EXITS as test_gui_dialogs_exits, whose dialogs_exit case
// ends the process at briefing_show's FATAL_PORT for a 2-byte file (X-1). [DR-1.0.1 #144] The
// briefing rows run briefing_show to its end with mpl_load ported (CP_144 §4). [DR-1.0.1 #220]
// printer_check_ready (TA-1.0.1.8 §8's gui.dialogs row; CP_220 §4): PR-1, PR-2, TRC-2.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "app/app.h"
#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/events/events.h"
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
#include "host/host.h"

#include <setjmp.h>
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

#define NSYM(a) (sizeof(a) / sizeof((a)[0]))
#define MS 1000000ULL

enum { N_UPDATE = 50, SCREEN = 64000, W = 320 };

// ------------------------------------------------------------------------------------- fixtures

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// Exact blocks of a case, freed by the next case's start.
static void *blocks_made[64];
static size_t blocks_made_n;

#ifndef GUI_DIALOGS_EXITS
static uint8_t *block_new(size_t n)
{
    uint8_t *b = calloc(n, 1);
    if (b == NULL || blocks_made_n >= NSYM(blocks_made)) {
        exit(98);
    }
    blocks_made[blocks_made_n++] = b;
    return b;
}
#endif

// The pattern P of the plan.
static uint8_t pat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

// SCRATCH/<leaf>, made; false when it does not fit or cannot be made.
static bool scratch_dir(const char *leaf, char *dir, size_t size)
{
    int n = snprintf(dir, size, "%s/%s", SCRATCH, leaf);
    return n >= 0 && (size_t)n < size && host_make_dirs(dir);
}

// A synthetic MISS*.TXT (SJ_decomp docs/formats/TEXT.md): the length word, "HELLO" XORed with the
// 8-byte key, zeros up to total bytes. Test data of its own: not game data (REQ-1.0.1 NFR-7).
static bool write_miss(const char *dir, const char *name, uint16_t length_word, size_t total)
{
    static const uint8_t key[8] = {0xA1, 0x09, 0x1A, 0xFB, 0x6B, 0x55, 0x1C, 0x9A};
    static const char hello[] = "HELLO";
    uint8_t bytes[64];
    memset(bytes, 0, sizeof bytes);
    bytes[0] = (uint8_t)(length_word & 0xFF);
    bytes[1] = (uint8_t)(length_word >> 8);
    for (size_t i = 0; i < 5 && 2 + i < total; i++) {
        bytes[2 + i] = (uint8_t)((uint8_t)hello[i] ^ key[i]);
    }
    char path[700];
    int n = snprintf(path, sizeof path, "%s/%s", dir, name);
    return n >= 0 && (size_t)n < sizeof path && total <= sizeof bytes &&
           host_save_file(path, bytes, total);
}

// The briefing's installation (MISS0.TXT, MISS1.TXT: 9 bytes, length 5) and its save folder.
static char inst_dir[600];
static char save_dir[600];

static bool briefing_files(void)
{
    if (!scratch_dir("game", inst_dir, sizeof inst_dir) ||
        !scratch_dir("save", save_dir, sizeof save_dir)) {
        return false;
    }
    if (!write_miss(inst_dir, "MISS1.TXT", 5, 9) || !write_miss(inst_dir, "MISS0.TXT", 5, 9) ||
        !content_set_installation(inst_dir)) {
        return false;
    }
    FilesPlaces places = {save_dir, save_dir};
    files_set_places(&places);
    return true;
}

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
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    anim_reset();
    gui_reset();
    for (size_t i = 0; i < blocks_made_n; i++) {
        free(blocks_made[i]);
    }
    blocks_made_n = 0;
    return true;
}

// The target of D0: 320 x 200 at (0, 0), no margins, filled with P and presented in full.
static DRAWBUF *tgt_make(int16_t n_erase, int16_t erase_bytes)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *tgt = drawbuf_create(W, 200, 0, N_UPDATE, erase_bytes, n_erase, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < W; x++) {
            tgt->bits[y * W + x] = pat(x, y);
        }
    }
    drawbuf_present_full();
    return tgt;
}

#ifdef GUI_DIALOGS_EXITS

// ---------------------------------------------------------------------------- the exits build

// [DR-1.0.1 #144] X-1: a 2-byte MISS1.TXT outside any landing: the process ends with exit 1 and
// "Internal error: briefing_show." (TA-1.0.1.6 §8's process CTest; owner answer 3).
UTEST(dialogs_exit, X_1_briefing_two_bytes)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(briefing_files());
    ASSERT_TRUE(write_miss(inst_dir, "MISS1.TXT", 0, 2));
    ASSERT_TRUE(content_set_installation(inst_dir));
    tgt_make(0, 0);
    briefing_show(1);
    exit(97); // not reached
}

#else

// ------------------------------------------------------------------------------- fonts (D-18)

// Identity fonts (gui.controls): every glyph's rows are its character's code, MSB the left
// column, so a picture proves which character was drawn.
static FONT *font_make(uint8_t height, uint8_t advance, uint8_t caret_advance,
                       uint8_t space_advance)
{
    size_t size = 98 + (size_t)96 * height;
    uint8_t *b = calloc(size, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = height;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = (uint8_t)(advance - 1);
        memset(b + 98 + (size_t)i * height, 0x20 + i, height);
    }
    b[2 + ('^' - 0x20)] = (uint8_t)(caret_advance - 1);
    b[2 + 0] = (uint8_t)(space_advance - 1);
    return (FONT *)b;
}

static FONT *idf0, *idf1, *idf2, *idft1, *wide, *thin;

static void fonts_once(void)
{
    if (idf0 == NULL) {
        idf0 = font_make(5, 9, 9, 9);
        idf1 = font_make(6, 9, 5, 7);
        idf2 = font_make(7, 9, 9, 9);
        idft1 = font_make(6, 4, 2, 3);
        wide = font_make(6, 100, 100, 100);
        thin = font_make(6, 1, 1, 1);
    }
}

// A font's metrics for the model.
typedef struct FM {
    int h, adv, caret, space;
} FM;

static const FM FM_T1 = {6, 4, 2, 3};
static const FM FM_1 = {6, 9, 5, 7};

// The labels' font in the model (idf1 by D0; idft1 where a row puts idft1 in g_font_normal).
static const FM *label_fm = &FM_1;

// ---------------------------------------------------------------- the time observer (D-18)

typedef enum { A_PUSH, A_REC, A_SNAP, A_STATE } ActionKind;

typedef struct Action {
    uint64_t at;
    ActionKind kind;
    HostInput in;
    int16_t type, code, x, y;
    int snap;
    uint16_t state;
    bool done;
} Action;

static Action acts[256];
static int acts_n;

typedef struct Snap {
    uint64_t t;
    GADGET *active;
    uint16_t state;
    int16_t def;
    int16_t hide;
    int16_t bounds[4];
    bool taken;
    uint8_t suspended;
    uint8_t tgt[SCREEN];
    uint8_t scr[SCREEN];
    uint8_t dac[768]; // [DR-1.0.1 #144]
    uint8_t pal[768];
} Snap;

static Snap snaps[4];

static void snap_take(Snap *s, uint64_t now)
{
    s->taken = true;
    s->t = now;
    memcpy(s->tgt, g_drawbuf_current->bits, SCREEN);
    memcpy(s->scr, g_screen, SCREEN);
    s->state = g_gui_state;
    s->active = g_gui_active;
    s->bounds[0] = g_gui_bounds_x1;
    s->bounds[1] = g_gui_bounds_y1;
    s->bounds[2] = g_gui_bounds_x2;
    s->bounds[3] = g_gui_bounds_y2;
    s->def = g_gui_default_id;
    s->hide = g_mouse_hide_count;
    s->suspended = g_timer_suspended;
    memcpy(s->dac, host_dac(), sizeof s->dac); // [DR-1.0.1 #144]
    memcpy(s->pal, g_palette, sizeof s->pal);
}

// A ring record as the writers make it, g_mouse set for a mouse type.
static void ring_put(int16_t type, int16_t code, int16_t x, int16_t y)
{
    INPUT_EVENT *ev = &g_input_queue[g_input_head];
    memset(ev, 0, sizeof *ev);
    ev->type = type;
    ev->code = code;
    ev->x = x;
    ev->y = y;
    if (type >= 2 && type <= 5) {
        g_mouse_x = x;
        g_mouse_y = y;
    }
    if (g_input_count < 49) {
        g_input_count++;
    }
    g_input_head = (int16_t)((g_input_head + 1) % 50);
}

// Each action at the first observed time >= its time, in the order added.
static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    for (int i = 0; i < acts_n; i++) {
        Action *a = &acts[i];
        if (a->done || a->at > now) {
            continue;
        }
        switch (a->kind) {
        case A_PUSH:
            a->done = host_push_input(&a->in);
            break;
        case A_REC:
            ring_put(a->type, a->code, a->x, a->y);
            a->done = true;
            break;
        case A_SNAP:
            snap_take(&snaps[a->snap], now);
            a->done = true;
            break;
        case A_STATE:
            g_gui_state = a->state;
            a->done = true;
            break;
        }
    }
}

static Action *act_new(uint64_t at, ActionKind kind)
{
    if (acts_n >= (int)NSYM(acts)) {
        exit(98);
    }
    Action *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = at;
    a->kind = kind;
    return a;
}

static void push(uint64_t at, HostInput in) { act_new(at, A_PUSH)->in = in; }

static HostInput h_button(uint8_t button, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, button, x, y, 0};
    return in;
}

static HostInput h_key(uint8_t scan, bool down)
{
    HostInput in = {HOST_KEY, scan, false, down, 0, 0, 0, 0};
    return in;
}

// Set-1 make codes of the keys the rows type.
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_A = 0x1E,
    K_C = 0x2E,
    K_M = 0x32,
    K_N = 0x31,
    K_O = 0x18,
    K_P = 0x19,
    K_Q = 0x10,
    K_X = 0x2D
};

// A key's make and break at t.
static void key(uint64_t at, uint8_t scan)
{
    push(at, h_key(scan, true));
    push(at, h_key(scan, false));
}

static void press(uint64_t at, int16_t x, int16_t y) { push(at, h_button(0, true, x, y)); }
static void release(uint64_t at, int16_t x, int16_t y) { push(at, h_button(0, false, x, y)); }

static void move(uint64_t at, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    push(at, in);
}

// A left click: press at t, release at u.
static void click(uint64_t at, uint64_t up, int16_t x, int16_t y)
{
    press(at, x, y);
    release(up, x, y);
}

static void rec(uint64_t at, int16_t type, int16_t code, int16_t x, int16_t y)
{
    Action *a = act_new(at, A_REC);
    a->type = type;
    a->code = code;
    a->x = x;
    a->y = y;
}

static void snap(uint64_t at, int n)
{
    snaps[n].taken = false;
    act_new(at, A_SNAP)->snap = n;
}

static void setstate(uint64_t at, uint16_t s) { act_new(at, A_STATE)->state = s; }

// An event in the host queue before the call.
static void push_now(HostInput in)
{
    if (!host_push_input(&in)) {
        exit(98);
    }
}

// The retraces of the plan, R_k = floor(k * 10^9 / 70) ns.
#define R1 14285714ULL
#define R2 28571428ULL
#define R3 42857142ULL
#define R4 57142857ULL
#define R5 71428571ULL
#define R6 85714285ULL
#define R7 100000000ULL
#define R8 114285714ULL
#define R9 128571428ULL
#define R10 142857142ULL
#define R11 157142857ULL
#define R12 171428571ULL
#define R13 185714285ULL
#define R14 200000000ULL
#define R15 214285714ULL
#define R16 228571428ULL
#define R17 242857142ULL
#define R18 257142857ULL

// R_k for the long rows (IB-9), the plan's definition.
static uint64_t rk(int k) { return (uint64_t)k * 1000000000ULL / 70ULL; }

// The time after the call is exactly t (ns), printed when not.
static bool at_ns(uint64_t t)
{
    uint64_t now = host_time_ns();
    if (now != t) {
        fprintf(stderr, "time %llu, expected %llu\n", (unsigned long long)now,
                (unsigned long long)t);
        return false;
    }
    return true;
}

// ------------------------------------------------------------------- the events' subscriber

typedef struct Seen {
    const char *ptr;
    uint64_t at;
    DomainEventKind kind;
    bool tgt_p, scr_p;
    char text[320];
} Seen;

static Seen seen[32];
static int seen_n;

static bool tgt_is_p(void)
{
    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < W; x++) {
            if (g_drawbuf_current->bits[y * W + x] != pat(x, y)) {
                return false;
            }
        }
    }
    return true;
}

static bool scr_is_p(void)
{
    for (int i = 0; i < SCREEN; i++) {
        if (g_screen[i] != pat(i % W, i / W)) {
            return false;
        }
    }
    return true;
}

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (seen_n >= (int)NSYM(seen)) {
        return;
    }
    Seen *s = &seen[seen_n++];
    s->kind = ev->kind;
    s->ptr = ev->text;
    s->text[0] = '\0';
    if (ev->text != NULL) {
        snprintf(s->text, sizeof s->text, "%s", ev->text);
    }
    s->at = host_time_ns();
    s->tgt_p = g_drawbuf_current != NULL && tgt_is_p();
    s->scr_p = scr_is_p();
}

// ------------------------------------------------------------------------------ the defaults

static void defaults(void)
{
    fonts_once();
    g_font = idft1;
    g_font_tiny = idf0;
    g_font_normal = idf1;
    g_font_large = idf2;
    label_fm = &FM_1;
    g_gfx_color = 0x1234;
    g_gui_color_light = 0x11;
    g_gui_color_face = 0x22;
    g_gui_color_dark = 0x33;
    g_gui_state = 0;
    g_gui_active = NULL;
    g_gui_default_id = 77;
    g_gui_bounds_x1 = 111;
    g_gui_bounds_y1 = 222;
    g_gui_bounds_x2 = 333;
    g_gui_bounds_y2 = 444;
    g_mouse_x = 300;
    g_mouse_y = 190;
    // Present, so the hide count moves (plan deviation: D0's 0 left every hide-count check
    // vacuous and ST-1's 2 unreachable); the count of 1 keeps the cursor undrawn.
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    g_timer_suspended = 0;
    for (int i = 0; i < g_drawbuf_current->n_update; i++) {
        g_drawbuf_current->update[i].flag = 0;
    }
    acts_n = 0;
    seen_n = 0;
    for (size_t i = 0; i < NSYM(snaps); i++) {
        snaps[i].taken = false;
    }
    static bool subscribed;
    if (!subscribed) {
        events_subscribe(on_event, NULL);
        subscribed = true;
    }
}

// T0(): virtual time restarts at 0 with the observer and the tick service at its image.
static void t0(void)
{
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

#define T()                                                                                        \
    do {                                                                                           \
        ASSERT_TRUE(start());                                                                      \
        tgt_make(0, 0);                                                                            \
        defaults();                                                                                \
        t0();                                                                                      \
    } while (0)

// ------------------------------------------------------------------------------------ the model

static uint8_t want[SCREEN];

static void m_reset(void)
{
    for (int i = 0; i < SCREEN; i++) {
        want[i] = pat(i % W, i / W);
    }
}

// A pixel at the bitmap offset y * 320 + x, dropped outside (AD-12 (a)).
static void m_put(int x, int y, int c)
{
    long i = (long)y * W + x;
    if (i >= 0 && i < SCREEN) {
        want[i] = (uint8_t)c;
    }
}

static void m_hline(int x1, int x2, int y, int c)
{
    for (int x = x1; x <= x2; x++) {
        m_put(x, y, c);
    }
}

static void m_vline(int x, int y1, int y2, int c)
{
    for (int y = y1; y <= y2; y++) {
        m_put(x, y, c);
    }
}

static void m_fill(int x1, int y1, int x2, int y2, int c)
{
    for (int y = y1; y <= y2; y++) {
        m_hline(x1, x2, y, c);
    }
}

// gui_draw_frame's order: top c1, right c1, bottom c2, left c2.
static void m_ring(int x1, int y1, int x2, int y2, int c1, int c2)
{
    m_hline(x1, x2, y1, c1);
    m_vline(x2, y1, y2, c1);
    m_hline(x1, x2, y2, c2);
    m_vline(x1, y1, y2, c2);
}

static int fm_w(const FM *f, char c) { return c == ' ' ? f->space : c == '^' ? f->caret : f->adv; }

static int fm_tw(const FM *f, const char *s)
{
    int w = 0;
    for (; *s != '\0'; s++) {
        w += fm_w(f, *s);
    }
    return w;
}

static int m_sar1(int v) { return v >= 0 ? v / 2 : -((1 - v) / 2); }

// Character c's identity glyph at (x, y), h rows.
static void m_glyph(int x, int y, int h, char c, int color)
{
    uint8_t bits = (uint8_t)c;
    for (int col = 0; col < 8; col++) {
        if ((bits & (0x80 >> col)) != 0) {
            m_vline(x + col, y, y + h - 1, color);
        }
    }
}

// The string's glyphs from (x, y), each advancing by its width.
static void m_str(int x, int y, const FM *f, const char *s, int color)
{
    for (; *s != '\0'; s++) {
        m_glyph(x, y, f->h, *s, color);
        x += fm_w(f, *s);
    }
}

// A box's text: dark at (x, y), then color one pixel up and left.
static void m_two(int x, int y, const FM *f, const char *s, int color)
{
    m_str(x, y, f, s, 0x33);
    m_str(x - 1, y - 1, f, s, color);
}

// The panel of a box (x1, y1)-(x2, y2): the rectangle less 2, style 0.
static void m_panel(int x1, int y1, int x2, int y2)
{
    m_fill(x1 + 2, y1 + 2, x2 - 3, y2 - 3, 0x22);
    m_ring(x1 + 1, y1 + 1, x2 - 2, y2 - 2, 0x11, 0x33);
}

// gui.controls' text-button model: flags 3, state 5, the label centred (caret skipped by the
// shadow, its letter hot in the text pass), the frame raised.
static void m_button(int x, int y, int w, int h, const char *label, int color, int hot, const FM *f)
{
    m_fill(x, y, x + w - 1, y + h - 1, 0x22);
    m_ring(x - 1, y - 1, x + w, y + h, 0x11, 0x33);
    int width = fm_tw(f, label) - f->caret;
    int lx = x + m_sar1(w - width);
    int ly = y + m_sar1(h - f->h);
    int sx = lx + 1;
    for (const char *p = label; *p != '\0'; p++) {
        if (*p == '^') {
            p++;
            if (*p == '\0') {
                break;
            }
        }
        m_glyph(sx, ly + 1, f->h, *p, 0x33);
        sx += fm_w(f, *p);
    }
    int tx = lx;
    for (const char *p = label; *p != '\0'; p++) {
        if (*p == '^') {
            m_glyph(tx, ly, f->h, p[1], hot);
            tx += fm_w(f, p[1]);
            p++;
        } else {
            m_glyph(tx, ly, f->h, *p, color);
            tx += fm_w(f, *p);
        }
    }
    m_ring(x - 1, y - 1, x + w, y + h, 0x11, 0x33);
}

// A dialog's button: 30 x 15, light text, hotkey 10h.
static void m_dbtn(int x, int y, const char *label)
{
    m_button(x, y, 30, 15, label, 0x11, 0x10, label_fm);
}

static bool same(const uint8_t *bits)
{
    if (memcmp(bits, want, SCREEN) == 0) {
        return true;
    }
    for (int i = 0; i < SCREEN; i++) {
        if (bits[i] != want[i]) {
            fprintf(stderr, "first difference at (%d, %d): %02X, expected %02X\n", i % W, i / W,
                    bits[i], want[i]);
            break;
        }
    }
    return false;
}

// The model inside (x1, y1)-(x2, y2) only.
static bool same_in(const uint8_t *bits, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (bits[y * W + x] != want[y * W + x]) {
                fprintf(stderr, "difference at (%d, %d): %02X, expected %02X\n", x, y,
                        bits[y * W + x], want[y * W + x]);
                return false;
            }
        }
    }
    return true;
}

static int px(int x, int y) { return g_drawbuf_current->bits[y * W + x]; }

// The panel ring of a box (x1, y1)-(x2, y2) in a picture, its outer ring P: the box's rectangle.
static bool box_at(const uint8_t *bits, int x1, int y1, int x2, int y2)
{
    return bits[(y1 + 1) * W + x2 - 2] == 0x11 && bits[(y2 - 2) * W + x1 + 1] == 0x33 &&
           bits[(y1 + 2) * W + x1 + 2] == 0x22 && bits[y1 * W + x1] == pat(x1, y1) &&
           bits[y2 * W + x2] == pat(x2, y2) && bits[y1 * W + x2] == pat(x2, y1) &&
           bits[y2 * W + x1] == pat(x1, y2) && bits[y1 * W + x1 - 1] == pat(x1 - 1, y1) &&
           bits[(y1 + 1) * W + x1] == pat(x1, y1 + 1) &&
           bits[(y2 - 1) * W + x2 - 1] == pat(x2 - 1, y2 - 1) &&
           bits[(y1 + 1) * W + x2 - 1] == pat(x2 - 1, y1 + 1);
}

// The message box's picture of "ABCD" in colour 44h (MB-1): rect (127, 77)-(192, 122).
static void m_mb1(void)
{
    m_reset();
    m_panel(127, 77, 192, 122);
    m_two(151, 87, &FM_T1, "ABCD", 0x44);
    m_dbtn(144, 100, "^OK");
}

static const char ABCD[] = "ABCD";

// ------------------------------------------------------------------------------ gui_message_box

UTEST(dialogs, MB_1_box)
{
    T();
    snap(R2, 0);
    key(R3, K_ESC);
    gui_message_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R4));
    ASSERT_TRUE(snaps[0].taken);
    m_mb1();
    EXPECT_TRUE(same(snaps[0].tgt));
    EXPECT_TRUE(same(snaps[0].scr));
    EXPECT_EQ(0, (int)snaps[0].state);
    EXPECT_EQ(144, (int)snaps[0].bounds[0]);
    EXPECT_EQ(100, (int)snaps[0].bounds[1]);
    EXPECT_EQ(174, (int)snaps[0].bounds[2]);
    EXPECT_EQ(115, (int)snaps[0].bounds[3]);
    EXPECT_EQ(-1, (int)snaps[0].def);
    EXPECT_EQ(1, (int)snaps[0].hide);
}

UTEST(dialogs, MB_2_width_boundary)
{
    static const struct {
        const char *text;
        int x1, x2, tx;
    } cases[] = {{"AAAAAAAAAAAAA ", 127, 192, 132}, {"AAAAAAAAAAAAAA", 121, 197, 131}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        ASSERT_EQ(i == 0 ? 55 : 56, (int)text_width(cases[i].text));
        snap(R2, 0);
        key(R3, K_ESC);
        gui_message_box(cases[i].text, 0x44, 0, 0);
        ASSERT_TRUE(snaps[0].taken);
        m_reset();
        m_panel(cases[i].x1, 77, cases[i].x2, 122);
        int half = (cases[i].x2 - cases[i].x1) / 2;
        m_two(cases[i].tx, 87, &FM_T1, cases[i].text, 0x44);
        m_dbtn(cases[i].x1 + half - 15, 100, "^OK");
        EXPECT_TRUE(same(snaps[0].tgt));
    }
}

UTEST(dialogs, MB_3_offsets)
{
    T();
    snap(R2, 0);
    key(R3, K_ESC);
    gui_message_box(ABCD, 0x44, 7, -5);
    ASSERT_TRUE(snaps[0].taken);
    m_reset();
    m_panel(134, 72, 199, 117);
    m_two(158, 82, &FM_T1, ABCD, 0x44);
    m_dbtn(151, 95, "^OK");
    EXPECT_TRUE(same(snaps[0].tgt));
}

UTEST(dialogs, MB_4_pass_read)
{
    T();
    key(R1, K_ESC);
    gui_message_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R2));

    T();
    key(R1 + 1, K_ESC);
    gui_message_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R3));
}

UTEST(dialogs, MB_5_closing_codes)
{
    static const int16_t closers[] = {0x0D, 0x1B};
    for (size_t i = 0; i < NSYM(closers); i++) {
        T();
        rec(R1, 6, closers[i], 0, 0);
        gui_message_box(ABCD, 0x44, 0, 0);
        EXPECT_TRUE(at_ns(R2));
    }
    static const int16_t neighbours[] = {0x0C, 0x0E, 0x1A, 0x1C};
    for (size_t i = 0; i < NSYM(neighbours); i++) {
        T();
        rec(R1, 6, neighbours[i], 0, 0);
        key(R2, K_ESC);
        gui_message_box(ABCD, 0x44, 0, 0);
        EXPECT_TRUE(at_ns(R3));
        EXPECT_EQ(0x14, (int)g_gui_default_id); // dispatched
    }
}

UTEST(dialogs, MB_6_right_release)
{
    T();
    rec(R1, 4, 1, 10, 10);
    gui_message_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R2));

    static const int16_t others[] = {3, 5};
    for (size_t i = 0; i < NSYM(others); i++) {
        T();
        rec(R1, others[i], 1, 10, 10);
        key(R2, K_ESC);
        gui_message_box(ABCD, 0x44, 0, 0);
        EXPECT_TRUE(at_ns(R3));
        EXPECT_EQ(0x14, (int)g_gui_default_id);
        EXPECT_EQ(0, (int)g_gui_state);
    }
}

UTEST(dialogs, MB_7_ok_by_mouse)
{
    // Fired: the press's redraw presents (R2), the pass's frame (R3); the release read at R3, its
    // redraw (R4), the frame (R5), then the close (R6).
    T();
    click(R1, R2, 150, 105);
    snap(R2, 0);
    gui_message_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R6));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(4, (int)snaps[0].state);                // pressed
    EXPECT_EQ(0x33, (int)snaps[0].tgt[99 * W + 150]); // OK down: dark top edge
    EXPECT_TRUE(tgt_is_p());

    // Cancelled: released off it, OK up again, closed only by the ESC.
    T();
    press(R1, 150, 105);
    release(R2, 10, 10);
    snap(R5, 0);
    key(R5, K_ESC);
    gui_message_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R6));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, (int)snaps[0].state);
    m_mb1();
    EXPECT_TRUE(same(snaps[0].tgt)); // OK drawn up (state 5's frame)
}

UTEST(dialogs, MB_8_hotkey)
{
    // o fires OK: its two redraws present (R2, R3), the frame (R4), the close (R5).
    T();
    key(R1, K_O);
    gui_message_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R5));

    T();
    key(R1, K_P);
    key(R3, K_ESC);
    gui_message_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R4)); // not closed by p
    EXPECT_EQ(0x14, (int)g_gui_default_id);
}

UTEST(dialogs, MB_9_state_dispatch)
{
    T();
    press(R1, 150, 105);
    move(R2, 10, 10);
    snap(R5, 0);
    key(R5, K_ESC);
    gui_message_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R6));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, (int)snaps[0].state); // cancelled by a pass with no event
    m_mb1();
    EXPECT_TRUE(same(snaps[0].tgt)); // OK drawn up
}

UTEST(dialogs, MB_10_later_pass)
{
    T();
    key(R1, K_Q);
    key(R2, K_Q);
    key(R3, K_ESC);
    gui_message_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R4));
    EXPECT_EQ(0x14, (int)g_gui_default_id);
}

UTEST(dialogs, MB_11_after_close)
{
    for (int closer = 0; closer < 5; closer++) {
        T();
        size_t live = mem_test_live();
        switch (closer) {
        case 0:
            key(R1, K_ESC);
            break;
        case 1:
            key(R1, K_ENTER);
            break;
        case 2:
            rec(R1, 4, 1, 10, 10);
            break;
        case 3:
            click(R1, R2, 150, 105);
            break;
        default:
            key(R1, K_O);
            break;
        }
        gui_message_box(ABCD, 0x44, 0, 0);
        EXPECT_TRUE(tgt_is_p());
        EXPECT_TRUE(scr_is_p());
        EXPECT_EQ(1, (int)g_mouse_hide_count);
        EXPECT_EQ(live, mem_test_live());
        if (closer < 3) {
            EXPECT_EQ(-1, (int)g_gui_default_id);
        }
    }
}

UTEST(dialogs, MB_12_event)
{
    T();
    key(R1, K_ESC);
    gui_message_box(ABCD, 0x44, 0, 0);
    ASSERT_EQ(1, seen_n);
    EXPECT_EQ((int)EV_MESSAGE_BOX, (int)seen[0].kind);
    EXPECT_TRUE(seen[0].ptr == ABCD);
    EXPECT_STREQ("ABCD", seen[0].text);
    EXPECT_EQ(R2, seen[0].at);
    EXPECT_TRUE(seen[0].tgt_p);
    EXPECT_TRUE(seen[0].scr_p);
}

// ---------------------------------------------------------------------------------- message_box

UTEST(dialogs, MX_1_same_box)
{
    T();
    snap(R2, 0);
    key(R3, K_ESC);
    message_box(ABCD, 0x44, 0, 0, NULL);
    EXPECT_TRUE(at_ns(R4));
    ASSERT_TRUE(snaps[0].taken);
    m_mb1();
    EXPECT_TRUE(same(snaps[0].tgt));
    EXPECT_EQ(0, seen_n);
}

// The MDA file of gui.controls: 1 x 1, key pixel 05h, frame 1 a delta of one pixel 66h, frame 2
// the end frame.
static MDA_ANIM anim_at(int16_t x, int16_t y)
{
    uint8_t *b = block_new(32);
    memcpy(b, "TWDL", 4);
    b[4] = 1;
    b[6] = 1;
    b[8] = 3;
    b[12] = 24;
    b[16] = 25;
    b[20] = 31;
    b[24] = 0x05;
    b[25] = 0x02;
    b[28] = 0x01;
    b[29] = 0x66;
    b[30] = 0xFF;
    b[31] = 0xFF;
    MDA_ANIM a;
    memset(&a, 0, sizeof a);
    a.data = b;
    a.x = x;
    a.y = y;
    return a;
}

UTEST(dialogs, MX_2_anim)
{
    T();
    MDA_ANIM anim = anim_at(10, 10);
    snap(R2, 0);
    key(R3, K_ESC);
    message_box(ABCD, 0x44, 0, 0, &anim);
    EXPECT_TRUE(at_ns(R4));
    EXPECT_EQ(2, (int)anim.frame);
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0x05, (int)snaps[0].tgt[10 * W + 10]); // the key frame after pass 1
    EXPECT_EQ(0x66, px(10, 10));                     // delta 1, kept after the close
}

UTEST(dialogs, MX_3_no_anim)
{
    T();
    key(R3, K_ESC);
    message_box(ABCD, 0x44, 0, 0, NULL);
    EXPECT_EQ((int)pat(10, 10), px(10, 10));
    EXPECT_TRUE(tgt_is_p());
}

// A shown 3 x 3 cursor, opaque 09h, at (x, y), drawn now.
static void cursor_on(int16_t x, int16_t y)
{
    static uint8_t shape[9 + 9];
    shape[4] = 3;
    shape[6] = 3;
    memset(shape + 9, 0x09, 9);
    mouse_set_cursor(shape);
    g_mouse_present = 1;
    g_mouse_hide_count = 0;
    g_mouse_activity = 1;
    g_mouse_x = x;
    g_mouse_y = y;
    mouse_cursor_draw();
}

// Added under MX-2 (mutation run, CP_84 D-4): a shown cursor over the animation. Each pass erases
// the cursor before the animation draws and draws it after the pass: the cursor is up between
// passes, and the animation's pixels are not lost under it.
UTEST(dialogs, MX_4_cursor_over_anim)
{
    T();
    MDA_ANIM anim = anim_at(10, 10);
    cursor_on(10, 10);
    snap(R2, 0);
    key(R3, K_ESC);
    message_box(ABCD, 0x44, 0, 0, &anim);
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0x09, (int)snaps[0].tgt[10 * W + 10]); // the cursor drawn at pass 1's end
    EXPECT_EQ(0x09, px(10, 10));                     // shown again after the close
    mouse_cursor_erase();
    EXPECT_EQ(0x66, px(10, 10)); // delta 1 kept under it
}

// ---------------------------------------------------------------------------- gui_message_paged

UTEST(dialogs, PG_1_one_page)
{
    T();
    size_t live = mem_test_live();
    snap(R2, 0);
    click(R2, R3, 150, 108);
    gui_message_paged(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R7));
    EXPECT_EQ(live, mem_test_live()); // the layer and the buttons freed
    ASSERT_TRUE(snaps[0].taken);
    m_reset();
    m_panel(145, 77, 173, 122);
    m_two(151, 88, &FM_T1, ABCD, 0x44);
    m_dbtn(144, 103, "^OK");
    EXPECT_TRUE(same(snaps[0].tgt));
    // Restored inside the rectangle; OK, wider than this box, keeps its columns 143-144 and
    // 174-175 outside it (kept quirk).
    for (int y = 77; y <= 122; y++) {
        for (int x = 145; x <= 173; x++) {
            want[y * W + x] = pat(x, y);
        }
    }
    EXPECT_TRUE(same(g_drawbuf_current->bits));
    EXPECT_TRUE(same_in(g_screen, 145, 77, 173, 122)); // the rectangle marked and presented
    EXPECT_EQ(0, (int)g_gui_bounds_x1);
    EXPECT_EQ(0, (int)g_gui_bounds_y1);
    EXPECT_EQ(500, (int)g_gui_bounds_x2);
    EXPECT_EQ(500, (int)g_gui_bounds_y2);
    EXPECT_EQ(-1, (int)g_gui_default_id);
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_EQ(1, (int)g_mouse_hide_count);
}

// A text of n characters of c.
static char *rep(char *out, size_t size, char c, size_t n)
{
    if (n + 1 > size) {
        exit(98);
    }
    memset(out, c, n);
    out[n] = '\0';
    return out;
}

UTEST(dialogs, PG_2_box_width)
{
    char t287[80];
    rep(t287, sizeof t287, 'A', 72);
    t287[70] = ' ';
    char t288[80];
    rep(t288, sizeof t288, 'A', 72);
    static const struct {
        bool wide;
        int16_t dx, dy;
        int x1, y1, x2, y2;
    } cases[] = {{false, 0, 0, 10, 77, 309, 122},
                 {true, 0, 0, 75, 77, 243, 122},
                 {true, 3, 2, 78, 79, 246, 124}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        const char *text = cases[i].wide ? t288 : t287;
        ASSERT_EQ(cases[i].wide ? 288 : 287, (int)text_width(text));
        snap(R2, 0);
        key(R2, K_ESC);
        gui_message_paged(text, 0x44, cases[i].dx, cases[i].dy);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_TRUE(box_at(snaps[0].tgt, cases[i].x1, cases[i].y1, cases[i].x2, cases[i].y2));
        // One page: OK alone, at the box's middle less 15, y1 + 26.
        int ok = cases[i].x1 + (cases[i].x2 - cases[i].x1 + 1) / 2 - 15;
        EXPECT_EQ(0x11, (int)snaps[0].tgt[(cases[i].y1 + 25) * W + ok + 10]);
        EXPECT_EQ(0x22, (int)snaps[0].tgt[(cases[i].y1 + 27) * W + ok + 1]);
    }
}

UTEST(dialogs, PG_3_cap)
{
    char text[160];
    static const struct {
        int a, s, w, x1;
    } cases[] = {{137, 1, 551, 10}, {137, 2, 554, 9}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        rep(text, sizeof text, 'A', (size_t)(cases[i].a + cases[i].s));
        for (int k = 0; k < cases[i].s; k++) {
            text[k] = ' ';
        }
        ASSERT_EQ(cases[i].w, (int)text_width(text));
        snap(R2, 0);
        key(R2, K_ESC);
        gui_message_paged(text, 0x44, 0, 0);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_TRUE(box_at(snaps[0].tgt, cases[i].x1, 77, 309, 122));
    }
}

// A page of the capped box (9, 77)-(309, 122) as the model: the panel, two lines or one, OK or
// QUIT and MORE, labels in idft1 (the rows that page put idft1 in g_font_normal).
static void m_page(const char *l1, const char *l2, int x, bool more)
{
    m_reset();
    m_panel(9, 77, 309, 122);
    if (l2 == NULL) {
        m_two(x, 88, &FM_T1, l1, 0x44);
    } else {
        m_two(x, 81, &FM_T1, l1, 0x44);
        m_two(x, 90, &FM_T1, l2, 0x44);
    }
    if (more) {
        m_dbtn(127, 103, "^QUIT");
        m_dbtn(161, 103, "^MORE");
    } else {
        m_dbtn(144, 103, "^OK");
    }
}

// The rows of several pages keep one font: idft1 also as the labels' font.
static void paged_fonts(void)
{
    g_font_normal = idft1;
    label_fm = &FM_T1;
}

UTEST(dialogs, PG_4_page_limit)
{
    char text[200];
    // Width 553 (limit - 1) before the space: the space taken, then the cut at it; page 2 " BCD".
    // Width 554 (limit): the space not taken, the cut 12 back; page 2 twelve A's, " BCD".
    static const struct {
        int spaces, a;
        const char *page2;
        int x;
    } cases[] = {{3, 136, " BCD", 152}, {2, 137, "AAAAAAAAAAAA BCD", 128}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        paged_fonts();
        size_t n = (size_t)(cases[i].spaces + cases[i].a);
        rep(text, sizeof text, 'A', n);
        memset(text, ' ', (size_t)cases[i].spaces);
        memcpy(text + n, " BCD", 5);
        key(R2, K_M);
        snap(R7, 0);
        key(R7, K_ESC);
        gui_message_paged(text, 0x44, 0, 0);
        ASSERT_TRUE(snaps[0].taken);
        m_page(cases[i].page2, NULL, cases[i].x, false);
        EXPECT_TRUE(same_in(snaps[0].tgt, 10, 78, 307, 121));
    }
}

UTEST(dialogs, PG_5_back_up)
{
    char text[200];
    // A space 12 back from the page's end: the cut at it, page 2 starts with it. 13 back: the cut
    // 12 back, mid-word, page 2 starts with those 12.
    static const struct {
        int space;
        const char *page2;
        int x;
    } cases[] = {{127, " AAAAAAAAAAABCD", 130}, {126, "AAAAAAAAAAAABCD", 129}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        paged_fonts();
        rep(text, sizeof text, 'A', 139);
        text[cases[i].space] = ' ';
        memcpy(text + 139, "BCD", 4);
        key(R2, K_M);
        snap(R7, 0);
        key(R7, K_ESC);
        gui_message_paged(text, 0x44, 0, 0);
        ASSERT_TRUE(snaps[0].taken);
        m_page(cases[i].page2, NULL, cases[i].x, false);
        EXPECT_TRUE(same_in(snaps[0].tgt, 10, 78, 307, 121));
    }
}

// PG-6's text: A*69 " " A*68 " " B*69 " " B*67 " CDE".
static char *pg6_text(char *t, size_t size)
{
    char a69[80], a68[80], b69[80], b67[80];
    rep(a69, sizeof a69, 'A', 69);
    rep(a68, sizeof a68, 'A', 68);
    rep(b69, sizeof b69, 'B', 69);
    rep(b67, sizeof b67, 'B', 67);
    snprintf(t, size, "%s %s %s %s CDE", a69, a68, b69, b67);
    return t;
}

UTEST(dialogs, PG_6_three_pages)
{
    T();
    paged_fonts();
    char text[400];
    pg6_text(text, sizeof text);
    // MORE: press read at R2 (redraw R3, frame R4), release at R4 (redraw R5, frame R6); page 2
    // presented at R7, its first frame R8; m at R8 (redraws R9, R10, frame R11); page 3 at R12,
    // frame R13; OK: press at R13, release at R15 (redraw R16, frame R17); restored at R18.
    snap(R2, 0);
    click(R2, R3, 170, 108); // MORE
    snap(R8, 1);
    key(R8, K_M);
    snap(R13, 2);
    click(R13, R14, 150, 108); // OK
    gui_message_paged(text, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R18));
    char a69[80], a68[80], b69[80], b67[80];
    rep(a69, sizeof a69, 'A', 69);
    rep(a68, sizeof a68, 'A', 68);
    rep(b69 + 1, sizeof b69 - 1, 'B', 69);
    b69[0] = ' ';
    rep(b67, sizeof b67, 'B', 67);
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(snaps[i].taken);
    }
    m_page(a69, a68, 21, true);
    EXPECT_TRUE(same_in(snaps[0].tgt, 10, 78, 307, 121));
    m_page(b69, b67, 20, true);
    EXPECT_TRUE(same_in(snaps[1].tgt, 10, 78, 307, 121));
    m_page(" CDE", NULL, 152, false);
    EXPECT_TRUE(same_in(snaps[2].tgt, 10, 78, 307, 121));
}

UTEST(dialogs, PG_7_quit)
{
    T();
    paged_fonts();
    char text[400];
    pg6_text(text, sizeof text);
    key(R2, K_Q); // its redraws R3, R4, the frame R5, the restore R6
    snap(R7, 0);
    gui_message_paged(text, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R6));
    EXPECT_FALSE(snaps[0].taken); // no page 2 presented after the return
    EXPECT_TRUE(tgt_is_p());
}

UTEST(dialogs, PG_8_last_page)
{
    for (int closer = 0; closer < 3; closer++) {
        T();
        if (closer == 0) {
            key(R2, K_ENTER);
        } else if (closer == 1) {
            key(R2, K_ESC);
        } else {
            rec(R2, 4, 1, 10, 10);
        }
        gui_message_paged(ABCD, 0x44, 0, 0);
        EXPECT_TRUE(at_ns(closer == 0 ? R4 : R3));
        m_reset(); // the rectangle restored (OK's columns outside it stay: PG-1)
        EXPECT_TRUE(same_in(g_drawbuf_current->bits, 145, 77, 173, 122));
    }
}

// Added under PG-4 (mutation run, AD-12 (p)): a page takes at most 199 characters. 200 A's of the
// 1-px font: box 212, limit 212 (rect (53, 77)-(265, 122)); page 1 stops at 199 with text left,
// backs up 12 (187, QUIT and MORE); page 2 the last 13, drawn in idf1 (g_font after page 1's
// labels): 117 px at x 101.
UTEST(dialogs, PG_10_page_buffer)
{
    T();
    g_font = thin;
    char text[220];
    rep(text, sizeof text, 'A', 200);
    snap(R2, 0);
    key(R2, K_M);
    snap(R7, 1);
    key(R7, K_ESC);
    gui_message_paged(text, 0x44, 0, 0);
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0x11, (int)snaps[0].tgt[102 * W + 130]); // QUIT's frame: page 1 has more
    ASSERT_TRUE(snaps[1].taken);
    char a13[20];
    rep(a13, sizeof a13, 'A', 13);
    m_reset();
    m_panel(53, 77, 265, 122);
    m_two(101, 88, &FM_1, a13, 0x44);
    m_dbtn(144, 103, "^OK");
    EXPECT_TRUE(same_in(snaps[1].tgt, 54, 78, 263, 121));
}

UTEST(dialogs, PG_9_enter_as_more_twice)
{
    // GD:PD-41, AC-31: Enter on page 1 of two turns the page, the same in both runs.
    static uint8_t first[SCREEN];
    uint64_t returned[2] = {0, 0};
    char a69[80], a68[80];
    rep(a69, sizeof a69, 'A', 69);
    rep(a68, sizeof a68, 'A', 68);
    char text[200];
    snprintf(text, sizeof text, "%s %s CDE", a69, a68);
    for (int run = 0; run < 2; run++) {
        T();
        paged_fonts();
        key(R2, K_ENTER);
        snap(R5, 0);
        key(R5, K_ESC);
        gui_message_paged(text, 0x44, 0, 0);
        returned[run] = host_time_ns();
        ASSERT_TRUE(snaps[0].taken);
        m_page(" CDE", NULL, 152, false);
        EXPECT_TRUE(same_in(snaps[0].tgt, 10, 78, 307, 121));
        if (run == 0) {
            memcpy(first, snaps[0].tgt, SCREEN);
        } else {
            EXPECT_EQ(0, memcmp(first, snaps[0].tgt, SCREEN));
        }
    }
    EXPECT_EQ(R6, returned[0]);
    EXPECT_EQ(returned[0], returned[1]);
}

// ----------------------------------------------------------------------------- gui_message_page

static const RECT r_page = {10, 20, 178, 65};
static const RECT r_small = {10, 20, 90, 65};

// A page in r_page: the panel, OK (more 0) or QUIT and MORE, labels in idf1.
static void m_pge(bool more)
{
    m_reset();
    m_panel(10, 20, 178, 65);
    if (more) {
        m_dbtn(62, 46, "^QUIT");
        m_dbtn(96, 46, "^MORE");
    } else {
        m_dbtn(79, 46, "^OK");
    }
}

// A caller's text in an exact block (its NUL included), so a read past it is an ASan report.
static char *exact(const char *s)
{
    size_t n = strlen(s);
    char *b = (char *)block_new(n + 1);
    memcpy(b, s, n);
    return b;
}

UTEST(dialogs, PGE_1_one_line)
{
    T();
    char *text = exact(ABCD);
    size_t live = mem_test_live();
    click(R2, R3, 85, 50);
    int16_t r = gui_message_page(text, 0x44, 0, &r_page);
    EXPECT_EQ(0, (int)r);
    EXPECT_TRUE(at_ns(R6)); // press redraw R3, frame R4, release redraw R5, frame R6
    m_pge(false);
    m_two(86, 31, &FM_T1, ABCD, 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits)); // the box stays drawn
    EXPECT_TRUE(same(g_screen));                // marked and presented
    EXPECT_EQ(1, (int)g_mouse_hide_count);
    EXPECT_STREQ("ABCD", text);
    EXPECT_EQ(live, mem_test_live());
}

UTEST(dialogs, PGE_2_more_buttons)
{
    static const struct {
        int how; // 0 MORE by mouse, 1 QUIT by mouse, 2 m, 3 q
        int16_t result;
    } cases[] = {{0, 1}, {1, 0}, {2, 1}, {3, 0}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        char *text = exact(ABCD);
        snap(R2, 0);
        if (cases[i].how == 0) {
            click(R2, R3, 105, 50);
        } else if (cases[i].how == 1) {
            click(R2, R3, 70, 50);
        } else {
            key(R2, cases[i].how == 2 ? K_M : K_Q);
        }
        EXPECT_EQ((int)cases[i].result, (int)gui_message_page(text, 0x44, 1, &r_page));
        ASSERT_TRUE(snaps[0].taken);
        m_pge(true);
        m_two(86, 31, &FM_T1, ABCD, 0x44);
        EXPECT_TRUE(same(snaps[0].tgt));
    }
}

UTEST(dialogs, PGE_3_enter_esc_flush)
{
    static const struct {
        int16_t more;
        int how; // 0 Enter, 1 ESC, 2 type 4
        int16_t result;
    } cases[] = {{1, 0, 1}, {0, 0, 0}, {1, 1, 0}, {1, 2, 0}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        char *text = exact(ABCD);
        if (cases[i].how == 0) {
            key(R2, K_ENTER);
        } else if (cases[i].how == 1) {
            key(R2, K_ESC);
        } else {
            rec(R2, 4, 1, 10, 10);
        }
        EXPECT_EQ((int)cases[i].result, (int)gui_message_page(text, 0x44, cases[i].more, &r_page));
        EXPECT_TRUE(at_ns(cases[i].how == 0 ? R3 : R2));
    }
    // An ESC queued before the call is dropped by the flush: open until a later ESC.
    T();
    char *text = exact(ABCD);
    push_now(h_key(K_ESC, true));
    push_now(h_key(K_ESC, false));
    key(R3, K_ESC);
    EXPECT_EQ(0, (int)gui_message_page(text, 0x44, 1, &r_page));
    EXPECT_TRUE(at_ns(R3));

    // An Enter at R1 arrives with the first present and the flush after it drops it.
    T();
    text = exact(ABCD);
    key(R1, K_ENTER);
    key(R3, K_ESC);
    EXPECT_EQ(0, (int)gui_message_page(text, 0x44, 1, &r_page));
    EXPECT_TRUE(at_ns(R3));
}

UTEST(dialogs, PGE_4_two_lines)
{
    T();
    char *t157 = exact("AAAAAAAAAAAAAAAAAA AAAAAAAAAAAAAAAAAAA  ");
    ASSERT_EQ(157, (int)text_width(t157));
    key(R2, K_ESC);
    gui_message_page(t157, 0x44, 0, &r_page);
    m_pge(false);
    m_two(16, 31, &FM_T1, "AAAAAAAAAAAAAAAAAA AAAAAAAAAAAAAAAAAAA  ", 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
    EXPECT_EQ((size_t)40, strlen(t157)); // not split

    T();
    char *t158 = exact("AAAAAAAAAAAAAAAAAAA AAAAAAAAAAAAAAAAAAA ");
    ASSERT_EQ(158, (int)text_width(t158));
    key(R2, K_ESC);
    gui_message_page(t158, 0x44, 0, &r_page);
    m_pge(false);
    m_two(55, 24, &FM_T1, "AAAAAAAAAAAAAAAAAAA", 0x44);
    m_two(55, 33, &FM_T1, "AAAAAAAAAAAAAAAAAAA ", 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
    EXPECT_EQ((size_t)19, strlen(t158)); // the NUL at the split
}

// One split of text in r (ESC closes), the NUL's index returned and the two lines' picture
// compared with the model at x.
static size_t split_of(const char *s, const RECT *r)
{
    char *text = exact(s);
    key(R2, K_ESC);
    gui_message_page(text, 0x44, 0, r);
    return strlen(text);
}

UTEST(dialogs, PGE_5_middle)
{
    // width(prefix of 18) = t - 1 (73 - 1): k 19, a space there, split 19.
    T();
    EXPECT_EQ((size_t)19, split_of("AAAAAAAAAAAAAAAAAA  CCCCCCCCCCCCCCCCCCBBB", &r_page));
    m_pge(false);
    m_two(52, 24, &FM_T1, "AAAAAAAAAAAAAAAAAA ", 0x44);
    m_two(52, 33, &FM_T1, "CCCCCCCCCCCCCCCCCCBBB", 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
    // = t (72): k 18, split 18.
    T();
    EXPECT_EQ((size_t)18, split_of("AAAAAAAAAAAAAAAAAA  CCCCCCCCCCCCCCCCCCC  ", &r_page));
    m_pge(false);
    m_two(52, 24, &FM_T1, "AAAAAAAAAAAAAAAAAA", 0x44);
    m_two(52, 33, &FM_T1, " CCCCCCCCCCCCCCCCCCC  ", 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
}

// 40 A's with spaces at a and b.
static char *spaced(char *t, size_t size, size_t n, int a, int b)
{
    rep(t, size, 'A', n);
    if (a >= 0) {
        t[a] = ' ';
    }
    if (b >= 0) {
        t[b] = ' ';
    }
    return t;
}

UTEST(dialogs, PGE_6_nearer)
{
    char t[80];
    // k 18 in each. (b, f) = (2, 3): back, split 16.
    T();
    EXPECT_EQ((size_t)16, split_of(spaced(t, sizeof t, 40, 16, 21), &r_page));
    m_pge(false);
    m_two(49, 24, &FM_T1, "AAAAAAAAAAAAAAAA", 0x44);
    m_two(49, 33, &FM_T1, "AAAA AAAAAAAAAAAAAAAAAA", 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
    // (3, 3): forward, split 21.
    T();
    EXPECT_EQ((size_t)21, split_of(spaced(t, sizeof t, 40, 15, 21), &r_page));
    m_pge(false);
    m_two(53, 24, &FM_T1, "AAAAAAAAAAAAAAA AAAAA", 0x44);
    m_two(53, 33, &FM_T1, "AAAAAAAAAAAAAAAAAA", 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
    // (3, 2): forward, split 20.
    T();
    EXPECT_EQ((size_t)20, split_of(spaced(t, sizeof t, 40, 15, 20), &r_page));
    m_pge(false);
    m_two(55, 24, &FM_T1, "AAAAAAAAAAAAAAA AAAA", 0x44);
    m_two(55, 33, &FM_T1, "AAAAAAAAAAAAAAAAAAA", 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
}

UTEST(dialogs, PGE_7_back_limit)
{
    char t[80];
    // 50 characters, k 23, f 25 (a space at 48): a space 17 back (6), 18 back (5), 19 back (4).
    static const struct {
        int space;
        size_t split;
        int x;
        int lost; // the second line starts after the split
    } cases[] = {{6, 6, 9, 0}, {5, 5, 7, 0}, {4, 5, 7, 1}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        spaced(t, sizeof t, 50, cases[i].space, 48);
        char line2[80];
        snprintf(line2, sizeof line2, "%s", t + cases[i].split + 1);
        char line1[80];
        snprintf(line1, sizeof line1, "%.*s", (int)cases[i].split, t);
        EXPECT_EQ(cases[i].split, split_of(t, &r_page));
        m_pge(false);
        m_two(cases[i].x, 24, &FM_T1, line1, 0x44);
        m_two(cases[i].x, 33, &FM_T1, line2, 0x44);
        EXPECT_TRUE(same(g_drawbuf_current->bits));
        if (cases[i].lost != 0) {
            EXPECT_EQ((size_t)4, strlen(line1) - 1); // "AAAA " less the lost A at 5
        }
    }
}

UTEST(dialogs, PGE_8_no_byte_before)
{
    char t[80];
    // r_small (bw 81): k 7, f 4 (space at 11): b 18 >= 4, forward.
    T();
    EXPECT_EQ((size_t)11, split_of(spaced(t, sizeof t, 18, 11, -1), &r_small));
    // k 17, f 20 (space at 37): b 18 < 20, k - 18 below the text: forward, 37.
    T();
    EXPECT_EQ((size_t)37, split_of(spaced(t, sizeof t, 38, 37, -1), &r_small));
    // Added under PGE-8 (mutation run): the text's first byte is still searched. Spaces at 0 and
    // 15 of 18: k 7, f 8, b 7: the backward split at 0 (an empty first line).
    T();
    EXPECT_EQ((size_t)0, split_of(spaced(t, sizeof t, 18, 0, 15), &r_small));
}

UTEST(dialogs, PGE_9_split_at_end)
{
    // 18 A's in r_small: k 7, f 11 to the end, b 18 > 11: forward at the terminator, the second
    // line empty: only the first line drawn, at x 14.
    T();
    EXPECT_EQ((size_t)18, split_of("AAAAAAAAAAAAAAAAAA", &r_small));
    m_reset();
    m_panel(10, 20, 90, 65);
    m_dbtn(35, 46, "^OK");
    m_two(14, 24, &FM_T1, "AAAAAAAAAAAAAAAAAA", 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
    // Added under PGE-9 (mutation run): the forward search stops at the terminator; the bytes the
    // caller holds after it are not touched.
    T();
    char *held = (char *)block_new(21);
    memcpy(held, "AAAAAAAAAAAAAAAAAA\0Z", 21);
    key(R2, K_ESC);
    gui_message_page(held, 0x44, 0, &r_small);
    EXPECT_EQ((size_t)18, strlen(held));
    EXPECT_EQ('Z', held[19]);
}

// Added under PGE-2 (mutation run, CP_84 D-4): with g_gui_state set, a pass with no event still
// dispatches: OK pressed (redraw R3, frame R4), the mouse moved off, the next pass cancels it
// (redraw R5, frame R6).
UTEST(dialogs, PGE_11_state_dispatch)
{
    T();
    char *text = exact(ABCD);
    press(R2, 85, 50);
    move(R3, 10, 10);
    snap(R6, 0);
    key(R6, K_ESC);
    EXPECT_EQ(0, (int)gui_message_page(text, 0x44, 0, &r_page));
    EXPECT_TRUE(at_ns(R6));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, (int)snaps[0].state);
    m_pge(false);
    m_two(86, 31, &FM_T1, ABCD, 0x44);
    EXPECT_TRUE(same(snaps[0].tgt)); // OK up again
}

// Added under PGE-5 (mutation run, tmp/impl84c1/model4.py, model5.py): texts of one or two
// characters in boxes narrow enough to split them. "A " in bw 18: k 1, a space there: split 1.
// " " in bw 14: k 1 at the terminator, the space 1 back but not nearer: split 1, the text
// unchanged. "A" in bw 15, the caller's bytes after it "ZZ ": the forward search starts at k 1, the
// terminator: split 1, the bytes after it untouched.
UTEST(dialogs, PGE_12_short_texts)
{
    static const RECT r18 = {10, 20, 27, 65};
    static const RECT r14 = {10, 20, 23, 65};
    static const RECT r15 = {10, 20, 24, 65};
    T();
    EXPECT_EQ((size_t)1, split_of("A ", &r18));
    T();
    EXPECT_EQ((size_t)1, split_of(" ", &r14));
    T();
    char *held = (char *)block_new(6);
    memcpy(held, "A\0ZZ ", 6);
    key(R2, K_ESC);
    gui_message_page(held, 0x44, 0, &r15);
    EXPECT_EQ((size_t)1, strlen(held));
    EXPECT_EQ(' ', held[4]);
}

UTEST(dialogs, PGE_10_wider_line)
{
    char a30[40], a20[40], a2[4];
    rep(a30, sizeof a30, 'A', 30);
    rep(a20, sizeof a20, 'A', 20);
    rep(a2, sizeof a2, 'A', 2);
    char t[80];
    // First wider: split 30, lines 120 and 91 px: x 94 - 60 = 34.
    T();
    snprintf(t, sizeof t, "%s %s %s", a30, a20, a2);
    EXPECT_EQ((size_t)30, split_of(t, &r_page));
    char l2[40];
    snprintf(l2, sizeof l2, "%s %s", a20, a2);
    m_pge(false);
    m_two(34, 24, &FM_T1, a30, 0x44);
    m_two(34, 33, &FM_T1, l2, 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
    // Second wider: split 20, lines 80 and 120 px: x 34.
    T();
    snprintf(t, sizeof t, "%s %s", a20, a30);
    EXPECT_EQ((size_t)20, split_of(t, &r_page));
    m_pge(false);
    m_two(34, 24, &FM_T1, a20, 0x44);
    m_two(34, 33, &FM_T1, a30, 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
}

// -------------------------------------------------------------------------------- gui_pause_box

static char paused_abcd[] = "ABCD";

UTEST(dialogs, PS_1_box)
{
    T();
    snap(R2, 0);
    key(30 * MS, K_ESC);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R3));
    ASSERT_TRUE(snaps[0].taken);
    m_mb1();
    EXPECT_TRUE(same(snaps[0].tgt));
    EXPECT_EQ(1, (int)snaps[0].suspended);
    EXPECT_EQ(0, (int)g_timer_suspended);
}

UTEST(dialogs, PS_2_sleep)
{
    T();
    key(20 * MS, K_ESC);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R2));

    T();
    key(20 * MS + 1, K_ESC);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R3));
}

UTEST(dialogs, PS_3_strictly_after)
{
    T();
    key(R7, K_ESC); // 100 ms, read at 110 ms
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R8));
}

UTEST(dialogs, PS_4_closers)
{
    T();
    rec(20 * MS, 6, 0x0D, 0, 0);
    key(30 * MS, K_ESC);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R3)); // Enter dispatched, nothing

    T();
    rec(20 * MS, 4, 1, 10, 10);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R2));

    T();
    key(20 * MS, K_O); // read at 20 ms: redraws R2, R3, the frame R4, the close R5
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R5));

    // Added under PS-4 (mutation run): OK by mouse closes it. The press read at 20 ms (redraw R2,
    // frame R3), the release at 50 ms (redraw R4, frame R5), the close R6.
    T();
    click(20 * MS, 30 * MS, 150, 105);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R6));
}

static int hotkey_calls;
static void hotkey_count(void) { hotkey_calls++; }
static int stand_in_calls;

static void stand_in(char *text, int16_t color, int16_t dx, int16_t dy)
{
    (void)text;
    (void)color;
    (void)dx;
    (void)dy;
    stand_in_calls++;
}

UTEST(dialogs, PS_5_no_game_poll)
{
    T();
    static const int16_t q[1] = {0x71};
    hotkeys_set(hotkey_count, 1, q);
    hotkey_calls = 0;
    key(20 * MS, K_Q);
    key(40 * MS, K_ESC);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R4));
    EXPECT_EQ(0, hotkey_calls);

    T();
    tick_set_pause_box(stand_in);
    stand_in_calls = 0;
    rec(20 * MS, 6, -0x44, 0, 0);
    key(30 * MS, K_ESC);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R3));
    EXPECT_EQ(0, stand_in_calls); // one box: no nesting
    tick_set_pause_box(NULL);
}

UTEST(dialogs, PS_6_after)
{
    T();
    size_t live = mem_test_live();
    key(20 * MS, K_ESC);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_EQ(0, (int)g_gui_bounds_x1);
    EXPECT_EQ(0, (int)g_gui_bounds_y1);
    EXPECT_EQ(500, (int)g_gui_bounds_x2);
    EXPECT_EQ(500, (int)g_gui_bounds_y2);
    EXPECT_EQ(-1, (int)g_gui_default_id);
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_TRUE(tgt_is_p());
    EXPECT_EQ(1, (int)g_mouse_hide_count);
    EXPECT_EQ(live, mem_test_live());
}

// Added under PS-4 (mutation run, CP_84 D-8): with g_gui_state set, a pass with no event still
// dispatches. OK pressed in the pass at 20 ms (redraw R2, frame R3), the mouse moved off, the pass
// at 50 ms cancels it (redraw R4, frame R5); the ESC read at 80 ms, the close at R6.
UTEST(dialogs, PS_8_state_dispatch)
{
    T();
    press(20 * MS, 150, 105);
    move(30 * MS, 10, 10);
    snap(R5, 0);
    key(R5, K_ESC);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R6));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, (int)snaps[0].state);
    m_mb1();
    EXPECT_TRUE(same(snaps[0].tgt)); // OK up again
}

UTEST(dialogs, PS_7_geometry)
{
    static char t55[] = "AAAAAAAAAAAAA ";
    static char t56[] = "AAAAAAAAAAAAAA";
    static const struct {
        char *text;
        int16_t dx, dy;
        int x1, y1, x2, y2;
    } cases[] = {{t55, 0, 0, 127, 77, 192, 122},
                 {t56, 0, 0, 121, 77, 197, 122},
                 {paused_abcd, 7, -5, 134, 72, 199, 117}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        snap(R2, 0);
        key(30 * MS, K_ESC);
        gui_pause_box(cases[i].text, 0x44, cases[i].dx, cases[i].dy);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_TRUE(box_at(snaps[0].tgt, cases[i].x1, cases[i].y1, cases[i].x2, cases[i].y2));
    }
}

// ------------------------------------------------------------------------------ gui_confirm_box

UTEST(dialogs, CF_1_box)
{
    T();
    snap(R2, 0);
    key(R3, K_ENTER);
    EXPECT_EQ(1, (int)gui_confirm_box(ABCD, 0x44));
    EXPECT_TRUE(at_ns(R4));
    ASSERT_TRUE(snaps[0].taken);
    m_reset();
    m_panel(104, 77, 214, 122);
    m_two(151, 87, &FM_T1, ABCD, 0x44);
    m_dbtn(127, 100, "^NO");
    m_dbtn(161, 100, "^OK");
    EXPECT_TRUE(same(snaps[0].tgt));
    EXPECT_TRUE(same(snaps[0].scr)); // marked and presented
    EXPECT_EQ(1, (int)snaps[0].hide);
    EXPECT_TRUE(tgt_is_p());
    EXPECT_EQ(1, (int)g_mouse_hide_count);
}

UTEST(dialogs, CF_2_width_boundary)
{
    static char t90[] = "AAAAAAAAAAAAAAAAAAAAA  ";
    static char t91[] = "AAAAAAAAAAAAAAAAAAAAAA ";
    static const struct {
        const char *text;
        int w, x2;
    } cases[] = {{t90, 90, 214}, {t91, 91, 215}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        ASSERT_EQ(cases[i].w, (int)text_width(cases[i].text));
        snap(R2, 0);
        key(R2, K_ESC);
        gui_confirm_box(cases[i].text, 0x44);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_TRUE(box_at(snaps[0].tgt, 104, 77, cases[i].x2, 122));
    }
}

UTEST(dialogs, CF_3_results)
{
    for (int how = 0; how < 5; how++) {
        T();
        switch (how) {
        case 0:
            key(R2, K_ESC);
            break;
        case 1:
            click(R2, R3, 135, 105); // NO
            break;
        case 2:
            click(R2, R3, 170, 105); // OK
            break;
        case 3:
            key(R2, K_N);
            break;
        default:
            key(R2, K_O);
            break;
        }
        static const int16_t results[5] = {0, 0, 1, 0, 1};
        EXPECT_EQ((int)results[how], (int)gui_confirm_box(ABCD, 0x44));
    }
}

UTEST(dialogs, CF_4_no_right_button)
{
    T();
    rec(R2, 4, 1, 10, 10);
    key(R3, K_ENTER);
    EXPECT_EQ(1, (int)gui_confirm_box(ABCD, 0x44));
    EXPECT_TRUE(at_ns(R4)); // not closed by the right release at R2

    T();
    rec(R2, 6, 0x0C, 0, 0);
    rec(R2, 6, 0x0E, 0, 0);
    rec(R2, 6, 0x1A, 0, 0);
    rec(R2, 6, 0x1C, 0, 0);
    key(R6, K_ESC);
    EXPECT_EQ(0, (int)gui_confirm_box(ABCD, 0x44));
    EXPECT_TRUE(at_ns(R7));
}

UTEST(dialogs, CF_5_flushes)
{
    T();
    push_now(h_key(K_ESC, true));
    push_now(h_key(K_ESC, false));
    key(R3, K_ENTER);
    EXPECT_EQ(1, (int)gui_confirm_box(ABCD, 0x44)); // the queued ESC dropped
    EXPECT_TRUE(at_ns(R4));

    // Enter and x in one pass: the closing flush drops x.
    T();
    key(R2, K_ENTER);
    key(R2, K_X);
    EXPECT_EQ(1, (int)gui_confirm_box(ABCD, 0x44));
    kbd_poll();
    INPUT_EVENT got;
    memset(&got, 0, sizeof got);
    EXPECT_EQ(0, (int)input_get(&got));
}

// Added under CF-3 (mutation run, CP_84 D-9): with g_gui_state set, a pass with no event still
// dispatches: NO pressed (redraw R3, frame R4), the mouse moved off, the next pass cancels it
// (redraw R5, frame R6); the ESC at R6 returns 0, the close at R7.
UTEST(dialogs, CF_7_state_dispatch)
{
    T();
    press(R2, 135, 105);
    move(R3, 10, 10);
    snap(R6, 0);
    key(R6, K_ESC);
    EXPECT_EQ(0, (int)gui_confirm_box(ABCD, 0x44));
    EXPECT_TRUE(at_ns(R7));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, (int)snaps[0].state);
}

UTEST(dialogs, CF_6_pass_read)
{
    // Plan deviation: an Enter at R1 is the first present's and the flush drops it (CF-5); the
    // first pass that reads one is R2's.
    T();
    key(R2, K_ENTER);
    gui_confirm_box(ABCD, 0x44);
    EXPECT_TRUE(at_ns(R3));

    T();
    key(R2 + 1, K_ENTER);
    gui_confirm_box(ABCD, 0x44);
    EXPECT_TRUE(at_ns(R4));

    // An Enter at R1 arrives with the first present and the flush after it drops it.
    T();
    key(R1, K_ENTER);
    key(R3, K_ESC);
    EXPECT_EQ(0, (int)gui_confirm_box(ABCD, 0x44));
    EXPECT_TRUE(at_ns(R4));
}

// -------------------------------------------------------------------------- printer_check_ready
// [DR-1.0.1 #220] CP_220 §4. 25 glyphs x 4 + 4 spaces x 3 = 112 px: the box 132 wide about 159.

static const char printer_text[] = "PRINTER NOT READY. TRY AGAIN?";

UTEST(dialogs, PR_1_box)
{
    T();
    ASSERT_EQ(112, (int)text_width(printer_text));
    ASSERT_EQ(112, fm_tw(&FM_T1, printer_text));
    snap(R2, 0);
    key(R3, K_ENTER); // OK: still 0
    EXPECT_EQ(0, (int)printer_check_ready(0x20));
    EXPECT_TRUE(at_ns(R4));
    ASSERT_TRUE(snaps[0].taken);
    m_reset();
    m_panel(93, 77, 225, 122);
    m_two(103, 87, &FM_T1, printer_text, 0x20);
    m_dbtn(127, 100, "^NO");
    m_dbtn(161, 100, "^OK");
    EXPECT_TRUE(same(snaps[0].tgt));
    EXPECT_TRUE(tgt_is_p());
}

UTEST(dialogs, PR_2_once_and_zero)
{
    static const int16_t control[5] = {1, 1, 0, 0, 0};
    for (int how = 0; how < 5; how++) {
        for (int run = 0; run < 2; run++) {
            T();
            switch (how) {
            case 0:
                click(R2, R3, 170, 105); // OK
                break;
            case 1:
                key(R2, K_O);
                break;
            case 2:
                click(R2, R3, 135, 105); // NO
                break;
            case 3:
                key(R2, K_N);
                break;
            default:
                key(R2, K_ESC);
                break;
            }
            if (run == 0) {
                EXPECT_EQ((int)control[how], (int)gui_confirm_box(printer_text, 0x20));
            } else {
                key(R8, K_ENTER); // a second box would take it
                EXPECT_EQ(0, (int)printer_check_ready(0x20));
                EXPECT_TRUE(host_time_ns() < R8);
            }
        }
    }
}

// -------------------------------------------------------------------------------- gui_input_box

// A buffer of size bytes holding s.
static char *buf_of(const char *s, size_t size)
{
    char *b = (char *)block_new(size);
    snprintf(b, size, "%s", s);
    return b;
}

UTEST(dialogs, IB_1_box)
{
    T();
    char *buf = buf_of("XY", 8);
    snap(R2, 0);
    key(R3, K_ESC);
    EXPECT_EQ(7, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_TRUE(at_ns(R4));
    ASSERT_TRUE(snaps[0].taken);
    m_reset();
    m_panel(84, 54, 234, 105);
    m_two(91, 59, &FM_T1, ABCD, 0x44);
    m_fill(90, 67, 227, 77, 0x22);
    m_ring(89, 66, 228, 78, 0x33, 0x11);
    m_str(92, 69, &FM_T1, "XY", 1);
    m_dbtn(163, 83, "^OK");
    m_dbtn(125, 83, "^CANCEL");
    EXPECT_TRUE(same(snaps[0].tgt));
    EXPECT_TRUE(same(snaps[0].scr)); // marked and presented
    EXPECT_EQ(1, (int)snaps[0].hide);
    EXPECT_TRUE(tgt_is_p());
    EXPECT_EQ(1, (int)g_mouse_hide_count);
}

UTEST(dialogs, IB_2_width_boundary)
{
    static char t139[] = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA ";
    static char t140[] = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";
    static char t141[] = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA   ";
    static const struct {
        const char *prompt;
        int w, x2;
    } cases[] = {{t139, 139, 234}, {t140, 140, 234}, {t141, 141, 235}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        ASSERT_EQ(cases[i].w, (int)text_width(cases[i].prompt));
        char *buf = buf_of("XY", 8);
        snap(R2, 0);
        key(R2, K_ESC);
        gui_input_box(buf, 0x44, cases[i].prompt, 6, 7);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_TRUE(box_at(snaps[0].tgt, 84, 54, cases[i].x2, 105));
    }
}

UTEST(dialogs, IB_3_esc_untouched)
{
    static const int16_t escs[] = {7, -3};
    for (size_t i = 0; i < NSYM(escs); i++) {
        T();
        char *buf = buf_of("XY", 8);
        key(R2, K_ESC);
        EXPECT_EQ((int)escs[i], (int)gui_input_box(buf, 0x44, ABCD, 6, escs[i]));
        EXPECT_STREQ("XY", buf);
    }
}

UTEST(dialogs, IB_4_esc_while_editing)
{
    T();
    char *buf = buf_of("XY", 8);
    // a read at R2: the edit presents (R3), the frame (R4); each later pass one retrace.
    key(R2, K_A);
    snap(R4, 0);
    key(R4, K_ESC);
    snap(R5, 1);
    key(R5, K_ESC);
    EXPECT_EQ(7, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_TRUE(at_ns(R6));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(1, (int)snaps[0].state); // the input holds the keyboard
    ASSERT_TRUE(snaps[1].taken);
    EXPECT_EQ(0, (int)snaps[1].state); // the first ESC ended the edit; the box stays open
    EXPECT_STREQ("XY", buf);
}

UTEST(dialogs, IB_5_enter)
{
    T();
    char *buf = buf_of("XY", 8);
    key(R2, K_A);
    key(R4, K_ENTER);
    snap(R5, 0);
    key(R5, K_ENTER);
    EXPECT_EQ(1, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_TRUE(at_ns(R6));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, (int)snaps[0].state);
    EXPECT_EQ(-1, (int)snaps[0].def); // the dispatcher reset after the edit
    EXPECT_EQ(92, (int)snaps[0].bounds[0]);
    EXPECT_EQ(69, (int)snaps[0].bounds[1]);
    EXPECT_EQ(226, (int)snaps[0].bounds[2]);
    EXPECT_EQ(98, (int)snaps[0].bounds[3]);
    EXPECT_STREQ("a", buf);
}

UTEST(dialogs, IB_6_keyboard_bit)
{
    T();
    char *buf = buf_of("XY", 8);
    key(R2, K_A);
    key(R4, K_ENTER);
    setstate(R5, 2);
    key(R5, K_ESC);
    EXPECT_EQ(7, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_TRUE(at_ns(R6));
    EXPECT_STREQ("XY", buf);

    T();
    buf = buf_of("XY", 8);
    key(R2, K_A);
    setstate(R4, 3);
    key(R4, K_ESC);
    snap(R5, 0);
    key(R5, K_ESC);
    EXPECT_EQ(7, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_TRUE(at_ns(R6)); // the ESC at R4 ended the edit, the box stayed open
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(-1, (int)snaps[0].def);
}

UTEST(dialogs, IB_7_buttons)
{
    T();
    char *buf = buf_of("XY", 8);
    key(R2, K_A);
    key(R4, K_ENTER);
    click(R5, R6, 170, 90); // OK
    EXPECT_EQ(1, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_STREQ("a", buf);

    T();
    buf = buf_of("XY", 8);
    click(R2, R3, 135, 90); // CANCEL
    EXPECT_EQ(0, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_STREQ("XY", buf);

    T();
    buf = buf_of("XY", 8);
    buf[3] = 'Q'; // a byte past the terminator: the copy back is the string and its NUL alone
    key(R2, K_O); // quirk: OK fires before an edit
    EXPECT_EQ(1, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_STREQ("XY", buf);
    EXPECT_EQ('Q', buf[3]);

    T();
    buf = buf_of("XY", 8);
    key(R2, K_C);
    EXPECT_EQ(0, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_STREQ("XY", buf);
}

UTEST(dialogs, IB_8_code_only)
{
    T();
    char *buf = buf_of("XY", 8);
    press(R2, 170, 90); // its redraw R3, the frame R4
    move(R3, 10, 10);
    snap(R5, 0);
    key(R5, K_ESC);
    EXPECT_EQ(7, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(4, (int)snaps[0].state); // no dispatch without a code
}

UTEST(dialogs, IB_9_bounds)
{
    T();
    char b100[101];
    rep(b100, sizeof b100, 'B', 100);
    char *buf = buf_of(b100, sizeof b100);
    key(R2, K_ENTER);
    EXPECT_EQ(1, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    char b89[101];
    rep(b89, sizeof b89, 'B', 89);
    EXPECT_STREQ(b89, buf);

    T();
    buf = buf_of("", 128);
    // A typed key costs its edit's present and the frame: one key every second retrace.
    for (int k = 0; k < 90; k++) {
        key(rk(2 + 2 * k), K_A);
    }
    key(rk(182), K_ENTER);
    key(rk(183), K_ENTER);
    EXPECT_EQ(1, (int)gui_input_box(buf, 0x44, ABCD, 120, 7));
    char a89[101];
    rep(a89, sizeof a89, 'a', 89);
    EXPECT_STREQ(a89, buf);

    // Added under IB-9 (mutation run): maxlen 90, the first value above 89, is 89 too.
    T();
    buf = buf_of("", 128);
    for (int k = 0; k < 90; k++) {
        key(rk(2 + 2 * k), K_A);
    }
    key(rk(182), K_ENTER);
    key(rk(183), K_ENTER);
    EXPECT_EQ(1, (int)gui_input_box(buf, 0x44, ABCD, 90, 7));
    EXPECT_STREQ(a89, buf);
}

// Added under IB-1 (mutation run, CP_84 D-10): the input's record. While it holds the keyboard
// the underline under the cursor is cursor_color[0] (2), and after Tab (overwrite) cursor_color[1]
// (4). After a typed: the cursor at 1, 9 px in (idf1, g_font since the labels), a space's 7 px
// wide, at y 69 + 6.
UTEST(dialogs, IB_12_underline)
{
    T();
    char *buf = buf_of("XY", 8);
    key(R2, K_A); // the edit's redraw R3, the frame R4
    snap(R4, 0);
    key(R4, 0x0F); // Tab: redraw R5, frame R6
    snap(R6, 1);
    key(R6, K_ENTER); // the edit ends: the chain redrawn, no present; the frame R7
    snap(R7, 2);
    key(R7, K_ESC);
    EXPECT_EQ(7, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    ASSERT_TRUE(snaps[0].taken);
    ASSERT_TRUE(snaps[1].taken);
    ASSERT_TRUE(snaps[2].taken);
    EXPECT_EQ(0x22, (int)snaps[2].tgt[75 * W + 101]); // redrawn: the underline in the face colour
    EXPECT_EQ(2, (int)snaps[0].tgt[75 * W + 101]);
    EXPECT_EQ(2, (int)snaps[0].tgt[75 * W + 107]);
    EXPECT_EQ(0x22, (int)snaps[0].tgt[75 * W + 108]);
    EXPECT_EQ(4, (int)snaps[1].tgt[75 * W + 101]);
    EXPECT_EQ(4, (int)snaps[1].tgt[75 * W + 107]);
}

UTEST(dialogs, IB_10_flushes)
{
    T();
    char *buf = buf_of("XY", 8);
    size_t live = mem_test_live();
    push_now(h_key(K_ESC, true));
    push_now(h_key(K_ESC, false));
    key(R3, K_ESC);
    key(R3, K_X);
    EXPECT_EQ(7, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_TRUE(at_ns(R4)); // the queued ESC dropped
    kbd_poll();
    INPUT_EVENT got;
    memset(&got, 0, sizeof got);
    EXPECT_EQ(0, (int)input_get(&got));
    EXPECT_TRUE(tgt_is_p());
    EXPECT_EQ(1, (int)g_mouse_hide_count);
    EXPECT_EQ(live, mem_test_live());
}

UTEST(dialogs, IB_11_pass_read)
{
    // Plan deviation as CF-6: the first pass that reads an ESC is R2's.
    T();
    char *buf = buf_of("XY", 8);
    key(R2, K_ESC);
    gui_input_box(buf, 0x44, ABCD, 6, 7);
    EXPECT_TRUE(at_ns(R3));

    T();
    buf = buf_of("XY", 8);
    key(R2 + 1, K_ESC);
    gui_input_box(buf, 0x44, ABCD, 6, 7);
    EXPECT_TRUE(at_ns(R4));

    // An ESC at R1 arrives with the first present and the flush after it drops it.
    T();
    buf = buf_of("XY", 8);
    key(R1, K_ESC);
    key(R3, K_ENTER);
    EXPECT_EQ(1, (int)gui_input_box(buf, 0x44, ABCD, 6, 7));
    EXPECT_TRUE(at_ns(R4));
}

// ------------------------------------------------------------------------------- gui_status_box

UTEST(dialogs, ST_1_shown)
{
    T();
    size_t live = mem_test_live();
    gui_status_box(ABCD, 0x44, 0, 0);
    EXPECT_TRUE(at_ns(R1));
    EXPECT_EQ(127, (int)g_gui_status_rect.x1);
    EXPECT_EQ(89, (int)g_gui_status_rect.y1);
    EXPECT_EQ(192, (int)g_gui_status_rect.x2);
    EXPECT_EQ(109, (int)g_gui_status_rect.y2);
    EXPECT_TRUE(g_gui_status_layer != NULL);
    EXPECT_EQ(live + 2, mem_test_live());
    m_reset();
    m_panel(127, 89, 192, 109);
    m_two(151, 96, &FM_T1, ABCD, 0x44);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
    EXPECT_TRUE(same(g_screen));
    EXPECT_EQ(1, (int)g_timer_suspended);
    EXPECT_EQ(2, (int)g_mouse_hide_count);
}

UTEST(dialogs, ST_2_geometry)
{
    static char t55[] = "AAAAAAAAAAAAA ";
    static char t56[] = "AAAAAAAAAAAAAA";
    static const struct {
        const char *text;
        int16_t dx, dy;
        int x1, y1, x2, y2;
    } cases[] = {{t55, 0, 0, 127, 89, 192, 109},
                 {t56, 0, 0, 121, 89, 197, 109},
                 {ABCD, 7, -5, 134, 84, 199, 104}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        gui_status_box(cases[i].text, 0x44, cases[i].dx, cases[i].dy);
        EXPECT_EQ(cases[i].x1, (int)g_gui_status_rect.x1);
        EXPECT_EQ(cases[i].y1, (int)g_gui_status_rect.y1);
        EXPECT_EQ(cases[i].x2, (int)g_gui_status_rect.x2);
        EXPECT_EQ(cases[i].y2, (int)g_gui_status_rect.y2);
        EXPECT_TRUE(
            box_at(g_drawbuf_current->bits, cases[i].x1, cases[i].y1, cases[i].x2, cases[i].y2));
    }
}

static int tick_calls;
static void tick_count(void) { tick_calls++; }

UTEST(dialogs, ST_3_removed)
{
    T();
    size_t live = mem_test_live();
    timer_set_tick_handler(tick_count);
    tick_calls = 0;
    gui_status_box(ABCD, 0x44, 0, 0);
    host_advance_to_ns(host_time_ns() + 50 * MS);
    gui_status_box(NULL, 0x44, 0, 0);
    EXPECT_TRUE(tgt_is_p());
    EXPECT_TRUE(scr_is_p());
    EXPECT_TRUE(g_gui_status_layer == NULL);
    EXPECT_EQ(live, mem_test_live());
    EXPECT_EQ(1, (int)g_mouse_hide_count);
    EXPECT_EQ(0, (int)g_timer_suspended);
    timer_run_ticks();
    EXPECT_EQ(0, tick_calls); // resynced: not the five ticks that passed
    timer_disable_tick_handler();
}

UTEST(dialogs, ST_4_no_box)
{
    T();
    g_timer_suspended = 1;
    gui_status_box(NULL, 0x44, 0, 0);
    EXPECT_TRUE(g_gui_status_layer == NULL);
    EXPECT_EQ(0, (int)g_timer_suspended);
    EXPECT_EQ(0, (int)g_mouse_hide_count);
}

// ----------------------------------------------------------------------------------- text_pager

// The pager's rows on one font: the wide font (100 px a character) or idft1, as the current font
// and the labels' (so a box between lines changes no width).
static void pager_font(FONT *f)
{
    g_font = f;
    g_font_tiny = f;
    g_font_normal = f;
    g_font_large = f;
}

// The text_line events' texts joined with '|'.
static const char *lines_seen(char *out, size_t size)
{
    out[0] = '\0';
    for (int i = 0; i < seen_n; i++) {
        if (seen[i].kind == EV_TEXT_LINE) {
            size_t len = strlen(out);
            snprintf(out + len, size - len, "%s%s", len > 0 ? "|" : "", seen[i].text);
        }
    }
    return out;
}

static uint64_t line_at(int n)
{
    int k = 0;
    for (int i = 0; i < seen_n; i++) {
        if (seen[i].kind == EV_TEXT_LINE && k++ == n) {
            return seen[i].at;
        }
    }
    return 0;
}

UTEST(dialogs, TP_1_two_lines)
{
    T();
    pager_font(wide);
    key(R3, K_ESC);
    text_pager("AB CD", NULL);
    char out[600];
    EXPECT_STREQ("AB|CD", lines_seen(out, sizeof out));
    EXPECT_EQ(10 * MS, line_at(0));
    EXPECT_EQ(R1, line_at(1));
    EXPECT_TRUE(at_ns(R4)); // the EXIT box after line 2, closed by its ESC
}

UTEST(dialogs, TP_2_width)
{
    char t[200];
    char want_t[600];
    T();
    pager_font(idft1);
    key(R3, K_ESC);
    text_pager(rep(t, sizeof t, 'A', 73), NULL);
    char out[600];
    EXPECT_STREQ(t, lines_seen(out, sizeof out)); // 73 characters: 288 px before the 73rd

    T();
    pager_font(idft1);
    key(R4, K_ESC);
    text_pager(rep(t, sizeof t, 'A', 80), NULL);
    char a61[80], a19[40];
    rep(a61, sizeof a61, 'A', 61);
    rep(a19, sizeof a19, 'A', 19);
    snprintf(want_t, sizeof want_t, "%s|%s", a61, a19);
    EXPECT_STREQ(want_t, lines_seen(out, sizeof out)); // 73, backed up 12
}

UTEST(dialogs, TP_3_back_up)
{
    char t[200];
    char want_t[600];
    char out[600];
    char a[100], b[100];
    // A space 12 back (index 62 of 74): the cut at it, the next line drops it.
    T();
    pager_font(idft1);
    key(R4, K_ESC);
    rep(t, sizeof t, 'A', 90);
    t[62] = ' ';
    text_pager(t, NULL);
    rep(a, sizeof a, 'A', 62);
    rep(b, sizeof b, 'A', 27);
    snprintf(want_t, sizeof want_t, "%s|%s", a, b);
    EXPECT_STREQ(want_t, lines_seen(out, sizeof out));
    // 13 back (61): the cut 12 back, the 12 start the next line.
    T();
    pager_font(idft1);
    key(R4, K_ESC);
    rep(t, sizeof t, 'A', 90);
    t[61] = ' ';
    text_pager(t, NULL);
    rep(a, sizeof a, 'A', 62);
    a[61] = ' ';
    rep(b, sizeof b, 'A', 28);
    snprintf(want_t, sizeof want_t, "%s|%s", a, b);
    EXPECT_STREQ(want_t, lines_seen(out, sizeof out));
}

UTEST(dialogs, TP_4_leading_space)
{
    char out[600];
    T();
    pager_font(idft1);
    key(R2, K_ESC);
    text_pager(" AB", NULL);
    EXPECT_STREQ("AB", lines_seen(out, sizeof out));

    T();
    pager_font(idft1);
    key(R2, K_ESC);
    text_pager("  AB", NULL);
    EXPECT_STREQ(" AB", lines_seen(out, sizeof out));
}

UTEST(dialogs, TP_5_more_every_six)
{
    char out[600];
    // 6 lines: EXIT only (line 6's present R6, the box's R7, closed at its first pass: R8).
    T();
    pager_font(wide);
    key(R6, K_ESC);
    text_pager("AB CD EF GH IJ KL", NULL);
    EXPECT_STREQ("AB|CD|EF|GH|IJ|KL", lines_seen(out, sizeof out));
    EXPECT_EQ(R5, line_at(5));
    EXPECT_TRUE(at_ns(R8));

    // 7 lines: line 6 at R5, MORE (opened at R7), its ESC at R8: line 7 at R9; then EXIT.
    static const uint64_t escs[2] = {R8, R8 + 1};
    static const uint64_t line7[2] = {R9, R10};
    for (int i = 0; i < 2; i++) {
        T();
        pager_font(wide);
        key(escs[i], K_ESC);
        key(line7[i] + R2, K_ESC);
        text_pager("AB CD EF GH IJ KL MN", NULL);
        EXPECT_STREQ("AB|CD|EF|GH|IJ|KL|MN", lines_seen(out, sizeof out));
        EXPECT_EQ(R5, line_at(5));
        EXPECT_EQ(line7[i], line_at(6));
    }

    // 12 lines: MORE after line 6 only; 13: after 6 and 12 (each box closed by a queued ESC at
    // its first pass, two retraces).
    T();
    pager_font(wide);
    for (int i = 0; i < 4; i++) {
        push_now(h_key(K_ESC, true));
        push_now(h_key(K_ESC, false));
    }
    text_pager("AB CD EF GH IJ KL MN OP QR ST UV WX", NULL);
    EXPECT_EQ(R5, line_at(5));
    EXPECT_EQ(R8, line_at(6));
    EXPECT_EQ(R13, line_at(11));
    EXPECT_TRUE(at_ns(R16)); // EXIT opened at R14 after line 12's present, closed at R15

    T();
    pager_font(wide);
    for (int i = 0; i < 4; i++) {
        push_now(h_key(K_ESC, true));
        push_now(h_key(K_ESC, false));
    }
    text_pager("AB CD EF GH IJ KL MN OP QR ST UV WX YZ", NULL);
    EXPECT_EQ(R13, line_at(11));
    EXPECT_EQ(R16, line_at(12));
}

UTEST(dialogs, TP_6_anim)
{
    T();
    pager_font(wide);
    MDA_ANIM anim = anim_at(10, 10);
    key(R4, K_ESC); // the EXIT box's pass 2
    text_pager("AB CD", &anim);
    // Line 1 starts it (frame 1), line 2 draws delta 1 (frame 2), the box's pass 1 the end frame
    // (back to 1), its pass 2 closes first.
    EXPECT_EQ(1, (int)anim.frame);
    EXPECT_EQ(0x66, px(10, 10));
}

// Added under TP-1 (mutation run, CP_84 D-12): a shown cursor over the text window's first line.
// Each line erases the cursor before it prints and draws it after, so with the cursor erased at
// the end the picture is the run's without a cursor.
UTEST(dialogs, TP_8_cursor_over_line)
{
    static uint8_t plain[SCREEN];
    for (int run = 0; run < 2; run++) {
        T();
        if (run == 1) {
            cursor_on(11, 150);
        }
        key(R2, K_ESC); // line 1 at 10 ms (present R1), EXIT opened (R2), closed (R3)
        text_pager(ABCD, NULL);
        EXPECT_TRUE(at_ns(R3));
        if (run == 0) {
            memcpy(plain, g_drawbuf_current->bits, SCREEN);
            EXPECT_NE((int)pat(12, 150), (int)plain[150 * W + 12]); // the line drawn there
        } else {
            mouse_cursor_erase();
            EXPECT_EQ(0, memcmp(plain, g_drawbuf_current->bits, SCREEN));
        }
    }
}

// Added under TP-5 (mutation run, CP_84 D-12): the MORE and EXIT boxes in colour 20h moved by
// (60, 10). Their 4-character texts in the 1-px font: 65 px wide, rect (187, 87)-(252, 132), the
// text's colour pass from (216, 96). 1,200 A's: lines of 188 (200 copied, 12 backed up); line 6 at
// R5, MORE opened at R7, line 7 at R8, EXIT opened at R10.
UTEST(dialogs, TP_9_boxes)
{
    T();
    pager_font(thin);
    static char text[1201];
    rep(text, sizeof text, 'A', 1200);
    snap(R7, 0);
    key(R7, K_ESC);
    snap(R10, 1);
    key(R10, K_ESC);
    text_pager(text, NULL);
    EXPECT_TRUE(at_ns(R11));
    for (int i = 0; i < 2; i++) {
        ASSERT_TRUE(snaps[i].taken);
        EXPECT_TRUE(box_at(snaps[i].tgt, 187, 87, 252, 132));
        EXPECT_EQ(0x20, (int)snaps[i].tgt[96 * W + 217]); // M or E, column 1, its colour pass
    }
}

UTEST(dialogs, TP_7_line_buffer)
{
    char t[320];
    char out[600];
    char a[320], b[320], w[640];
    // 300 characters of a 1-px glyph: 200 copied, backed up 12: 188, then 112.
    T();
    pager_font(thin);
    key(R4, K_ESC);
    text_pager(rep(t, sizeof t, 'A', 300), NULL);
    rep(a, sizeof a, 'A', 188);
    rep(b, sizeof b, 'A', 112);
    snprintf(w, sizeof w, "%s|%s", a, b);
    EXPECT_STREQ(w, lines_seen(out, sizeof out));
    // 200 characters: one line of 200.
    T();
    pager_font(thin);
    key(R3, K_ESC);
    text_pager(rep(t, sizeof t, 'A', 200), NULL);
    EXPECT_STREQ(t, lines_seen(out, sizeof out));
}

// ------------------------------------------------------------------------------------ briefings

UTEST(dialogs, BC_1_clear)
{
    static const RECT views[2] = {{20, 30, 40, 50}, {8, 7, 167, 142}};
    for (int i = 0; i < 2; i++) {
        T();
        g_view_rect = views[i];
        briefing_clear_picture();
        EXPECT_TRUE(at_ns(R1));
        m_reset();
        m_fill(8, 7, 167, 142, 0);
        EXPECT_TRUE(same(g_drawbuf_current->bits));
        m_reset();
        m_fill(views[i].x1, views[i].y1, views[i].x2, views[i].y2, 0);
        EXPECT_TRUE(same(g_screen));
    }
}

// briefing_show(mission) in a landing (test_service.c's run_landed): true when it ended there.
static int16_t landed_mission;

static void landed_briefing(void) { briefing_show(landed_mission); }

static bool run_landed(void (*fn)(void), int *code)
{
    jmp_buf landing;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        proc_begin_dispatch(NULL);
        *code = proc_next()->exit_code;
        return true;
    }
    fn();
    proc_begin_dispatch(NULL);
    return false;
}

// The fatal of briefing_show(mission) in a landing: its kind and what or code.
static bool briefing_fatal(int16_t mission, FatalKind kind, const char *what, unsigned code)
{
    landed_mission = mission;
    int exit_code = -1;
    if (!run_landed(landed_briefing, &exit_code) || exit_code != 1) {
        return false;
    }
    const ProcFatal *fatal = proc_last_fatal();
    if (fatal == NULL || fatal->kind != kind) {
        return false;
    }
    if (what != NULL && strcmp(fatal->what, what) != 0) {
        fprintf(stderr, "fatal what '%s', expected '%s'\n", fatal->what, what);
        return false;
    }
    return fatal->code == code; // 0 for the PORT and FILE fatals
}

// [DR-1.0.1 #144] The palette P of the BR rows, a synthetic MPL (10h..11h: 6 bytes P does not hold
// there) and test_mda.c's F-A (3 x 2, 4 frames, delay 5): test data of their own (NFR-7).
// 6-bit values, as the DAC holds them.
static uint8_t br_p(int i) { return (uint8_t)((i * 3) & 0x3F); }

static const uint8_t br_mpl[8] = {0x10, 0x11, 1, 2, 3, 4, 5, 6};

static const uint8_t br_fa[46] = {
    'T',  'W',  'D',  'L',  3,    0,    2,    0,    4,    0,    5,    0,    0x1C, 0,    0,    0,
    0x21, 0,    0,    0,    0x27, 0,    0,    0,    0x28, 0,    0,    0,    0x01, 0x02, 0x03, 0xC3,
    0x07, 0x03, 0x00, 0x00, 0x01, 0x11, 0xFF, 0xFF, 0x02, 0x01, 0x01, 0x01, 0x44, 0xFF};

static bool br_save(const char *dir, const char *name, const void *data, size_t n)
{
    char path[700];
    int k = snprintf(path, sizeof path, "%s/%s", dir, name);
    return k >= 0 && (size_t)k < sizeof path && host_save_file(path, data, n);
}

// Mode 3 and P in g_palette and the DAC.
static void br_mode3(void)
{
    g_video_mode = 3;
    for (int i = 0; i < 768; i++) {
        g_palette[i] = br_p(i);
    }
    video_set_palette(g_palette);
}

static bool br_palette_is(const uint8_t *pal, bool with_mpl)
{
    for (int i = 0; i < 768; i++) {
        uint8_t w = with_mpl && i >= 48 && i < 54 ? br_mpl[2 + i - 48] : br_p(i);
        if (pal[i] != w) {
            fprintf(stderr, "palette[%d] %02X, expected %02X\n", i, pal[i], w);
            return false;
        }
    }
    return true;
}

UTEST(dialogs, BR_1_to_the_end)
{
    T();
    ASSERT_TRUE(briefing_files());
    char full[600];
    ASSERT_TRUE(scratch_dir("game_full", full, sizeof full));
    ASSERT_TRUE(write_miss(full, "MISS1.TXT", 5, 9));
    ASSERT_TRUE(br_save(full, "MISS1.MPL", br_mpl, sizeof br_mpl));
    ASSERT_TRUE(br_save(full, "MISS1.MDA", br_fa, sizeof br_fa));
    ASSERT_TRUE(content_set_installation(full));
    fonts_once();
    pager_font(idf1);
    br_mode3();
    uint8_t dac0[768];
    memcpy(dac0, host_dac(), sizeof dac0);
    g_view_rect = (RECT){8, 7, 167, 142};
    size_t live = mem_test_live();
    snap(500 * MS, 0);
    key(1000 * MS, K_ESC);
    briefing_show(1);
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(br_palette_is(snaps[0].pal, true));
    EXPECT_TRUE(br_palette_is(snaps[0].dac, true));
    bool frame = false;
    for (int y = 7; y < 9; y++) {
        for (int x = 8; x < 11; x++) {
            frame = frame || snaps[0].tgt[y * W + x] != 0;
        }
    }
    EXPECT_TRUE(frame);
    EXPECT_TRUE(br_palette_is(g_palette, false));
    EXPECT_EQ(0, memcmp(dac0, host_dac(), sizeof dac0));
    bool clear = true;
    for (int y = 7; y <= 142; y++) {
        for (int x = 8; x <= 167; x++) {
            clear = clear && g_drawbuf_current->bits[y * W + x] == 0;
        }
    }
    EXPECT_TRUE(clear);
    EXPECT_EQ(-1, (int)g_gui_default_id);
    EXPECT_EQ(live, mem_test_live());
    EXPECT_EQ(1, (int)g_mouse_hide_count);
    EXPECT_STREQ("miss1", g_sprintf_buf);
}

// [DR-1.0.1 #171] BR-7: what the pager and the animation get (the audit's survivors in
// briefing_show). MISS1.TXT is the length word 5, "HELLO" XORed with TEXT.md's key, then two raw
// nonzero bytes 'Q' and 'R' (never decoded): the pager's one line is "HELLO", the terminator at
// len + 2 cutting off the raw bytes (DEL-ae2def8d, CONST-08bd6305, -2f3e8857, -0c4438ae,
// -3d9cd516, DEL-734e8d99, CONST-cfdefecf, -11b7da86, -97ce4f20, -e133020c). At 500 ms the
// animation's 3 x 2 frame (test_mda.c's F-A, every pixel nonzero) is at (8, 7) exactly: the
// pattern kept left of it and above it (x 7, y 6: outside the cleared picture), the cleared 0
// right of it and below it (x 11, y 9) (CONST-dcf83adc, -4315377e, -d0a9b7c3, -a04377cf); the
// picture cleared before the pager: its corner (166, 141) 0 (DEL-8f57c973). After it, the
// dispatcher is reset on the screen's buttons: a second reset changes nothing (DEL-c96d73e4).
static bool br7_write(const char *dir)
{
    static const uint8_t key[8] = {0xA1, 0x09, 0x1A, 0xFB, 0x6B, 0x55, 0x1C, 0x9A};
    static const char hello[] = "HELLO";
    uint8_t bytes[9] = {5, 0};
    for (size_t i = 0; i < 5; i++) {
        bytes[2 + i] = (uint8_t)((uint8_t)hello[i] ^ key[i]);
    }
    bytes[7] = 'Q';
    bytes[8] = 'R';
    return br_save(dir, "MISS1.TXT", bytes, sizeof bytes);
}

UTEST(dialogs, BR_7_text_and_frame)
{
    T();
    ASSERT_TRUE(briefing_files());
    char full[600];
    ASSERT_TRUE(scratch_dir("game_br7", full, sizeof full));
    ASSERT_TRUE(br7_write(full));
    ASSERT_TRUE(br_save(full, "MISS1.MPL", br_mpl, sizeof br_mpl));
    ASSERT_TRUE(br_save(full, "MISS1.MDA", br_fa, sizeof br_fa));
    ASSERT_TRUE(content_set_installation(full));
    fonts_once();
    pager_font(idf1);
    br_mode3();
    g_view_rect = (RECT){8, 7, 167, 142};
    snap(500 * MS, 0);
    key(1000 * MS, K_ESC);
    briefing_show(1);
    char out[600];
    EXPECT_STREQ("HELLO", lines_seen(out, sizeof out));
    ASSERT_TRUE(snaps[0].taken);
    const uint8_t *t = snaps[0].tgt;
    bool frame = true;
    for (int y = 7; y < 9; y++) {
        for (int x = 8; x < 11; x++) {
            frame = frame && t[y * W + x] != 0;
        }
        EXPECT_EQ((int)(pat(7, y)), (int)(t[y * W + 7]));
        EXPECT_EQ((int)(0), (int)(t[y * W + 11]));
    }
    EXPECT_TRUE(frame);
    for (int x = 8; x < 11; x++) {
        EXPECT_EQ((int)(pat(x, 6)), (int)(t[6 * W + x]));
        EXPECT_EQ((int)(0), (int)(t[9 * W + x]));
    }
    EXPECT_EQ((int)(0), (int)(t[141 * W + 166]));
    int16_t b[4] = {g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2, g_gui_bounds_y2};
    GADGET *active = g_gui_active;
    uint16_t state = g_gui_state;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    EXPECT_EQ((int)(g_gui_bounds_x1), (int)(b[0]));
    EXPECT_EQ((int)(g_gui_bounds_y1), (int)(b[1]));
    EXPECT_EQ((int)(g_gui_bounds_x2), (int)(b[2]));
    EXPECT_EQ((int)(g_gui_bounds_y2), (int)(b[3]));
    EXPECT_TRUE(active == NULL);
    EXPECT_EQ((int)(0), (int)(state));
}

UTEST(dialogs, BR_2_names)
{
    T();
    ASSERT_TRUE(briefing_files());
    br_mode3();
    ASSERT_TRUE(write_miss(save_dir, "MISS12.TXT", 5, 9));
    ASSERT_TRUE(br_save(save_dir, "MISS12.MPL", br_mpl, sizeof br_mpl));
    size_t live = mem_test_live();
    EXPECT_TRUE(briefing_fatal(12, FATAL_PORT, "briefing_show", 0));
    EXPECT_TRUE(br_palette_is(g_palette, true));
    EXPECT_STREQ("miss12", g_sprintf_buf);
    EXPECT_EQ(live + 2, mem_test_live());

    T();
    ASSERT_TRUE(briefing_files());
    br_mode3();
    EXPECT_TRUE(briefing_fatal(0, FATAL_FILE, "MISS0.MPL", 0));
    EXPECT_STREQ("miss0", g_sprintf_buf);
}

UTEST(dialogs, BR_3_length_word)
{
    static const struct {
        uint16_t word;
        FatalKind kind;
        const char *what;
    } cases[] = {{6, FATAL_FILE, "MISS1.MPL"},
                 {7, FATAL_PORT, "briefing_show"},
                 {0, FATAL_FILE, "MISS1.MPL"},
                 {0xFFFF, FATAL_PORT, "briefing_show"}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        ASSERT_TRUE(briefing_files());
        br_mode3();
        ASSERT_TRUE(write_miss(inst_dir, "MISS1.TXT", cases[i].word, 9));
        EXPECT_TRUE(briefing_fatal(1, cases[i].kind, cases[i].what, 0));
    }
}

// [DR-1.0.1 #144] BR-6: a file under 3 bytes is FATAL_PORT before the length word is read.
UTEST(dialogs, BR_6_file_length)
{
    static const struct {
        size_t total;
        FatalKind kind;
        const char *what;
    } cases[] = {{1, FATAL_PORT, "briefing_show"},
                 {2, FATAL_PORT, "briefing_show"},
                 {3, FATAL_FILE, "MISS1.MPL"}};
    for (size_t i = 0; i < NSYM(cases); i++) {
        T();
        ASSERT_TRUE(briefing_files());
        br_mode3();
        ASSERT_TRUE(write_miss(inst_dir, "MISS1.TXT", 0, cases[i].total));
        ASSERT_TRUE(content_set_installation(inst_dir));
        EXPECT_TRUE(briefing_fatal(1, cases[i].kind, cases[i].what, 0));
    }
}

UTEST(dialogs, BR_4_missing)
{
    T();
    ASSERT_TRUE(briefing_files());
    char empty[600];
    ASSERT_TRUE(scratch_dir("game_without", empty, sizeof empty));
    ASSERT_TRUE(content_set_installation(empty));
    EXPECT_TRUE(briefing_fatal(1, FATAL_FILE, "MISS1.TXT", 0));

    T();
    ASSERT_TRUE(briefing_files());
    EXPECT_TRUE(briefing_fatal(3, FATAL_ERROR_CODE, NULL, 313));
}

UTEST(dialogs, BR_5_no_oldpal)
{
    T();
    ASSERT_TRUE(briefing_files());
    mem_test_fail_alloc(1);
    EXPECT_TRUE(briefing_fatal(1, FATAL_PORT, "briefing_show", 0));
    mem_test_fail_alloc(0);
}

// --------------------------------------------------------------------------- button_panel_redraw

// A synthetic OPSF.MSH: 6 x 4, unpacked, opaque 70h (test data of its own: REQ-1.0.1 NFR-7).
static bool panel_files(void)
{
    if (!briefing_files()) {
        return false;
    }
    uint8_t msh[9 + 24];
    memset(msh, 0x70, sizeof msh);
    memset(msh, 0, 9);
    msh[4] = 6;
    msh[6] = 4;
    char path[700];
    snprintf(path, sizeof path, "%s/OPSF.MSH", inst_dir);
    return host_save_file(path, msh, sizeof msh) && content_set_installation(inst_dir);
}

static GADGET pb[4];
static GUI_BUTTON pbr[4];

// B1 -> B2 -> B3 -> B4: text buttons at (10 + 40i, 10) 30 x 15, flags 2, state 5, labels "^A",
// "^B", "^C", "^D" (label blocks of length + 3), font 1.
static void panel_chain(void)
{
    static const char *labels[4] = {"^A", "^B", "^C", "^D"};
    for (int i = 0; i < 4; i++) {
        memset(&pb[i], 0, sizeof pb[i]);
        memset(&pbr[i], 0, sizeof pbr[i]);
        pb[i].type = 1;
        pb[i].x = (int16_t)(10 + 40 * i);
        pb[i].y = 10;
        pb[i].w = 30;
        pb[i].h = 15;
        pb[i].flags = 2;
        pb[i].state = 5;
        pb[i].data = &pbr[i];
        pbr[i].color = 0x66;
        pbr[i].hot_color = 0x77;
        pbr[i].font = 1;
        char *l = (char *)block_new(strlen(labels[i]) + 3);
        memcpy(l, labels[i], strlen(labels[i]));
        pbr[i].label = l;
        pb[i].next = i < 3 ? &pb[i + 1] : NULL;
    }
    g_screen_buttons = &pb[0];
    g_panel_last_button = &pb[2];
}

static void m_panel_buttons(int n)
{
    static const char *labels[4] = {"^A", "^B", "^C", "^D"};
    for (int i = 0; i < n; i++) {
        m_button(10 + 40 * i, 10, 30, 15, labels[i], 0x66, 0x77, &FM_1);
    }
}

UTEST(dialogs, BP_1_panel)
{
    T();
    ASSERT_TRUE(panel_files());
    panel_chain();
    g_drawbuf_erase_enabled = 7;
    size_t live = mem_test_live();
    button_panel_redraw();
    m_reset();
    m_fill(170, 4, 175, 7, 0x70);
    m_panel_buttons(3);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
    EXPECT_TRUE(same(g_screen)); // the image and the buttons marked and presented
    EXPECT_EQ(2, (int)pb[3].flags);
    EXPECT_TRUE(pb[2].next == &pb[3]);
    EXPECT_EQ(0, (int)g_drawbuf_erase_enabled);
    EXPECT_EQ(live, mem_test_live());
}

UTEST(dialogs, BP_2_erase_stack)
{
    // With an erase buffer: the saved block restored first.
    ASSERT_TRUE(start());
    tgt_make(10, 1024);
    defaults();
    t0();
    ASSERT_TRUE(panel_files());
    panel_chain();
    RECT saved = {200, 100, 203, 103};
    drawbuf_erase_save(&saved);
    ASSERT_EQ(1, (int)g_drawbuf_current->n_erase);
    g_drawbuf_current->bits[101 * W + 201] = 0x90;
    button_panel_redraw();
    EXPECT_EQ((int)pat(201, 101), px(201, 101));
    EXPECT_EQ(0, (int)g_drawbuf_current->n_erase);
    // Without one: the painted pixel stays.
    T();
    ASSERT_TRUE(panel_files());
    panel_chain();
    g_drawbuf_current->bits[101 * W + 201] = 0x90;
    button_panel_redraw();
    EXPECT_EQ(0x90, px(201, 101));
}

UTEST(dialogs, BP_3_no_last_button)
{
    T();
    ASSERT_TRUE(panel_files());
    panel_chain();
    g_panel_last_button = NULL;
    button_panel_redraw();
    m_reset();
    m_fill(170, 4, 175, 7, 0x70);
    m_panel_buttons(4);
    EXPECT_TRUE(same(g_drawbuf_current->bits));
}

UTEST(dialogs, BP_4_cursor)
{
    T();
    ASSERT_TRUE(panel_files());
    panel_chain();
    static uint8_t shape[9 + 9];
    shape[4] = 3;
    shape[6] = 3;
    memset(shape + 9, 0x09, 9);
    mouse_set_cursor(shape);
    g_mouse_present = 1;
    g_mouse_hide_count = 0;
    g_mouse_activity = 1;
    g_mouse_x = 5;
    g_mouse_y = 5;
    mouse_cursor_draw();
    ASSERT_EQ(0x09, px(5, 5));
    button_panel_redraw();
    EXPECT_EQ((int)pat(5, 5), px(5, 5)); // erased, not drawn again
}

// ------------------------------------------------------------------------------------ gui_reset

UTEST(dialogs, RST_1_image)
{
    T();
    static GADGET g;
    static GFX_LAYER layer;
    g_screen_buttons = &g;
    g_panel_last_button = &g;
    g_gui_status_rect = (RECT){1, 2, 3, 4};
    g_gui_status_layer = &layer;
    g_view_rect = (RECT){5, 6, 7, 8};
    g_gui_active = &g;
    g_gui_default_id = 5;
    gui_reset();
    EXPECT_TRUE(g_screen_buttons == NULL);
    EXPECT_TRUE(g_panel_last_button == NULL);
    EXPECT_EQ(0, g_gui_status_rect.x1 | g_gui_status_rect.y1 | g_gui_status_rect.x2 |
                     g_gui_status_rect.y2);
    EXPECT_TRUE(g_gui_status_layer == NULL);
    EXPECT_EQ(0, g_view_rect.x1 | g_view_rect.y1 | g_view_rect.x2 | g_view_rect.y2);
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(-1, (int)g_gui_default_id);
    EXPECT_EQ(0, g_gui_bounds_x1 | g_gui_bounds_y1 | g_gui_bounds_x2 | g_gui_bounds_y2);
}

// ------------------------------------------------------------------------------------- traces

#ifdef SJPORT_TRACE

UTEST(dialogs, TRC_1_trace_names)
{
    T();
    ASSERT_TRUE(panel_files());
    char trace_dir[800];
    snprintf(trace_dir, sizeof trace_dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_make_dirs(trace_dir));
    trace_enable(trace_dir);
    trace_begin_run("SJ");
    char page[] = "ABCD";
    char buf[8] = "XY";
    // Each closing ESC 30 ms after the call starts: after its first present and flush.
    key(host_time_ns() + 30 * MS, K_ESC);
    gui_message_box(ABCD, 0x44, 0, 0);
    key(host_time_ns() + 30 * MS, K_ESC);
    message_box(ABCD, 0x44, 0, 0, NULL);
    key(host_time_ns() + 30 * MS, K_ESC);
    gui_message_paged(ABCD, 0x44, 0, 0);
    key(host_time_ns() + 30 * MS, K_ESC);
    gui_message_page(page, 0x44, 0, &r_page);
    key(host_time_ns() + 30 * MS, K_ESC);
    gui_pause_box(paused_abcd, 0x44, 0, 0);
    key(host_time_ns() + 30 * MS, K_ESC);
    gui_confirm_box(ABCD, 0x44);
    key(host_time_ns() + 30 * MS, K_ESC);
    gui_input_box(buf, 0x44, ABCD, 6, 7);
    gui_status_box(ABCD, 0x44, 0, 0);
    gui_status_box(NULL, 0x44, 0, 0);
    key(host_time_ns() + 30 * MS, K_ESC);
    text_pager(ABCD, NULL);
    briefing_clear_picture();
    button_panel_redraw();
    landed_mission = 1;
    int code = -1;
    EXPECT_TRUE(run_landed(landed_briefing, &code));
    ASSERT_TRUE(trace_finish());
    char path[900];
    snprintf(path, sizeof path, "%s/functions.tsv", trace_dir);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    ASSERT_TRUE(data != NULL);
    char *text = malloc(size + 1);
    ASSERT_TRUE(text != NULL);
    memcpy(text, data, size);
    text[size] = '\0';
    host_free(data);
    static const char *const names[] = {
        "gui_message_box",        "message_box",    "gui_message_paged",
        "gui_message_page",       "gui_pause_box",  "gui_confirm_box",
        "gui_input_box",          "gui_status_box", "text_pager",
        "briefing_clear_picture", "briefing_show",  "button_panel_redraw"};
    for (size_t i = 0; i < NSYM(names); i++) {
        char needle[80];
        snprintf(needle, sizeof needle, "\t%s\t", names[i]);
        EXPECT_TRUE(strstr(text, needle) != NULL);
        if (strstr(text, needle) == NULL) {
            fprintf(stderr, "missing %s\n", names[i]);
        }
    }
    free(text);
}

// [DR-1.0.1 #220] TRC-2: printer_check_ready is platform layer, so only its box is traced.
UTEST(dialogs, TRC_2_printer_untraced)
{
    T();
    char trace_dir[800];
    snprintf(trace_dir, sizeof trace_dir, "%s/trace_printer", SCRATCH);
    ASSERT_TRUE(host_make_dirs(trace_dir));
    trace_enable(trace_dir);
    trace_begin_run("SF3");
    key(host_time_ns() + 30 * MS, K_ESC);
    EXPECT_EQ(0, (int)printer_check_ready(0x20));
    ASSERT_TRUE(trace_finish());
    char path[900];
    snprintf(path, sizeof path, "%s/functions.tsv", trace_dir);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    ASSERT_TRUE(data != NULL);
    ASSERT_TRUE(size > 0);
    char *text = malloc(size + 1);
    ASSERT_TRUE(text != NULL);
    memcpy(text, data, size);
    text[size] = '\0';
    host_free(data);
    EXPECT_TRUE(strstr(text, "\tSF3\tgui_confirm_box\t1\t1\n") != NULL);
    EXPECT_TRUE(strstr(text, "\tprinter_check_ready\t") == NULL);
    if (strstr(text, "\tSF3\tgui_confirm_box\t1\t1\n") == NULL) {
        fprintf(stderr, "functions.tsv:\n%s\n", text);
    }
    free(text);
}

#endif

// ----------------------------------------------------------------------------- app_start's hook

// Last in the file: app_start subscribes the replay's adapter and sets the hook for the process,
// and app_stop shuts the host down.
UTEST(dialogs, HK_1_pause_hook)
{
    T();
    ASSERT_TRUE(app_start(true));
    t0();
    rec(0, 6, -0x44, 0, 0); // F10, seen by game_poll's poll at 10 ms
    snap(R2, 0);
    key(30 * MS, K_ESC);
    game_poll();
    EXPECT_TRUE(at_ns(R3));
    ASSERT_TRUE(snaps[0].taken);
    m_reset();
    m_panel(127, 77, 192, 122);
    m_two(141, 87, &FM_T1, "PAUSED...", 0x0F);
    m_dbtn(144, 100, "^OK");
    EXPECT_TRUE(same(snaps[0].tgt));
    EXPECT_EQ(1, (int)snaps[0].suspended);
    EXPECT_EQ(0, (int)g_timer_suspended);
    tick_set_pause_box(NULL);
    app_stop();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths (BR, X-1) need SDL's dummy video driver, which CTest
// sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_gui_dialogs: run with SDL_VIDEO_DRIVER=dummy\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
