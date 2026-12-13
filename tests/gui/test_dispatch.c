// [DR-1.0.1 #83] gui.dispatch (TA-1.0.1.3 §4.9, AD-9, AD-12 (k), (o), §8; coding plan CP_83 §4,
// every row but SWI): the dispatcher, the target finder, the four handlers, the click classifier,
// the slider's hit test, knob, drag, scale, sync and scroll, the list's row, the input editor's
// keys, delete, scanners and word moves, gui_reset and the trace names, in virtual time with pushed
// host events. Expected values are literals worked from gui.c and the disassembly through a scratch
// model of the original's 16-bit arithmetic and of tick.c's clocks (CP_83 D-16), never computed
// through engine/gui or engine/tick. Controls, records, labels, texts and marks are exact-size
// blocks, so a read past one is an ASan report. Built a second time with GUI_DISPATCH_EXITS as
// test_gui_dispatch_exits, whose dispatch_exit cases end the process (AD-12 (o)'s FATAL_PORT).
// [DR-1.0.1 #189] CP_189 §4: the list handler's GD PD-72 (LSH_M4 rewritten, LSH_M10) and PD-73
// (LSH_K18), each run twice where AC-31 asks.
// [DR-1.0.1 #275] CP_275 §4 (TA-1.0.1.3 §4.9, amended; TA-1.0.1.9 AD-13): a list and its slider
// past 32,767 rows (L32_1-L32_5); SYN_4's 20,000-row product at full width (CP_275 R-1).

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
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

#define NSYM(a) (sizeof(a) / sizeof((a)[0]))
#define MS 1000000ULL

enum { PREFILL = 0xEE, N_UPDATE = 50, MAX_PUSH = 16 };

// The retraces of the plan, R_k = floor(k * 10^9 / 70) ns.
#define R1 14285714ULL
#define R2 28571428ULL
#define R3 42857142ULL
#define R5 71428571ULL
#define R6 85714285ULL
#define R12 171428571ULL
#define R16 228571428ULL
#define R20 285714285ULL
#define R27 385714285ULL

// ------------------------------------------------------------------------------------- fixtures

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// Exact blocks of a case, freed by the next case's start.
static void *blocks_made[256];
static size_t blocks_made_n;

static uint8_t *block_new(size_t n)
{
    uint8_t *b = calloc(n, 1);
    if (b == NULL || blocks_made_n >= NSYM(blocks_made)) {
        exit(98);
    }
    blocks_made[blocks_made_n++] = b;
    return b;
}

// A NUL-terminated text in a block of its length + 3, the room labels have.
static char *label_block(const char *s)
{
    size_t n = strlen(s);
    char *b = (char *)block_new(n + 3);
    memcpy(b, s, n);
    return b;
}

// The three fonts of gui.controls, bytes as loaded: one row byte per glyph row.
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
    }
    b[2 + ('^' - 0x20)] = (uint8_t)(caret_advance - 1);
    b[2 + 0] = (uint8_t)(space_advance - 1);
    memset(b + 98, 0xC0, (size_t)96 * height);
    return (FONT *)b;
}

static FONT *tf0, *tf1, *tf2;

static void fonts_once(void)
{
    if (tf0 == NULL) {
        tf0 = font_make(5, 3, 3, 3);
        tf1 = font_make(6, 4, 2, 3);
        tf2 = font_make(7, 5, 5, 5);
    }
    g_font_tiny = tf0;
    g_font_normal = tf1;
    g_font_large = tf2;
}

// ---------------------------------------------------------------------- pushes and time jumps

typedef struct Push {
    uint64_t at;
    HostInput in;
    uint64_t jump;
    bool done;
} Push;

static Push pushes[MAX_PUSH];
static int pushes_n;
// The jump of each host event in the order it was pushed (0: none); input_pump takes them in the
// same order.
static uint64_t jump_fifo[MAX_PUSH * 2];
static int jump_head, jump_tail;

static void fifo_add(uint64_t jump)
{
    if (jump_tail >= (int)NSYM(jump_fifo)) {
        exit(98);
    }
    jump_fifo[jump_tail++] = jump;
}

// push(t, e): the time observer pushes e at the first observed time >= t.
static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    for (int i = 0; i < pushes_n; i++) {
        if (!pushes[i].done && pushes[i].at <= now) {
            pushes[i].done = host_push_input(&pushes[i].in);
            if (pushes[i].done) {
                fifo_add(pushes[i].jump);
            }
        }
    }
}

// jump(e, t): input_pump's observer moves time to t as it takes e.
static void input_seen(const HostInput *in, void *ctx)
{
    (void)in;
    (void)ctx;
    if (jump_head < jump_tail) {
        uint64_t to = jump_fifo[jump_head++];
        if (to != 0) {
            host_advance_to_ns(to);
        }
    }
}

#ifndef GUI_DISPATCH_EXITS
static void push_jump(uint64_t at, HostInput in, uint64_t jump)
{
    if (pushes_n >= MAX_PUSH) {
        exit(98);
    }
    pushes[pushes_n].at = at;
    pushes[pushes_n].in = in;
    pushes[pushes_n].jump = jump;
    pushes[pushes_n].done = false;
    pushes_n++;
}

static void push(uint64_t at, HostInput in) { push_jump(at, in, 0); }

// An event in the host queue before the call.
static void push_now(HostInput in)
{
    if (!host_push_input(&in)) {
        exit(98);
    }
    fifo_add(0);
}

static HostInput h_button(uint8_t button, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, button, x, y, 0};
    return in;
}

static HostInput h_press(int16_t x, int16_t y) { return h_button(0, true, x, y); }
static HostInput h_release(int16_t x, int16_t y) { return h_button(0, false, x, y); }

static HostInput h_move(int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    return in;
}

static HostInput h_key(uint8_t scan, bool down)
{
    HostInput in = {HOST_KEY, scan, false, down, 0, 0, 0, 0};
    return in;
}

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

// The ring holds exactly one event, of this type (a pushed event not taken; its push is forced
// by moving time past it).
static bool queued_type(int16_t type)
{
    host_advance_to_ns(host_time_ns() + 20 * MS);
    INPUT_EVENT got;
    memset(&got, 0, sizeof got);
    if (input_get(&got) != 1 || got.type != type) {
        return false;
    }
    return input_get(&got) == 0;
}

#endif

// ------------------------------------------------------------------------------------ the start

static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(input_seen, NULL);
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
    fonts_once();
    for (size_t i = 0; i < blocks_made_n; i++) {
        free(blocks_made[i]);
    }
    blocks_made_n = 0;
    pushes_n = 0;
    jump_head = 0;
    jump_tail = 0;
    return true;
}

static DRAWBUF *tgt_make(int16_t px, int16_t py)
{
    POINT pos = {px, py};
    POINT margin = {0, 0};
    DRAWBUF *tgt = drawbuf_create(80, 60, 0, N_UPDATE, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    memset(tgt->bits, PREFILL, (size_t)g_gfx_target_stride * (size_t)g_gfx_target_rows);
    drawbuf_present();
    return tgt;
}

static void marks_clear(void)
{
    for (int i = 0; i < g_drawbuf_current->n_update; i++) {
        g_drawbuf_current->update[i].flag = 0;
    }
}

#ifndef GUI_DISPATCH_EXITS
static int pending(void)
{
    int n = 0;
    for (int i = 0; i < g_drawbuf_current->n_update; i++) {
        n += g_drawbuf_current->update[i].flag != 0;
    }
    return n;
}

// Exactly one pending mark, this one.
static bool one_mark(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    if (pending() != 1) {
        return false;
    }
    for (int i = 0; i < g_drawbuf_current->n_update; i++) {
        if (g_drawbuf_current->update[i].flag != 0) {
            const RECT *r = &g_drawbuf_current->update[i].r;
            return r->x1 == x1 && r->y1 == y1 && r->x2 == x2 && r->y2 == y2;
        }
    }
    return false;
}

// The pending marks are exactly these, in the order they were added.
static bool marks_are(const RECT *expected, int n)
{
    if (pending() != n) {
        return false;
    }
    int at = 0;
    for (int i = 0; i < g_drawbuf_current->n_update; i++) {
        if (g_drawbuf_current->update[i].flag != 0) {
            const RECT *r = &g_drawbuf_current->update[i].r;
            const RECT *e = &expected[at++];
            if (r->x1 != e->x1 || r->y1 != e->y1 || r->x2 != e->x2 || r->y2 != e->y2) {
                return false;
            }
        }
    }
    return at == n;
}

static uint8_t bits_before[80 * 60];

static void bits_save(void) { memcpy(bits_before, g_drawbuf_current->bits, sizeof bits_before); }

static bool bits_same(void)
{
    return memcmp(bits_before, g_drawbuf_current->bits, sizeof bits_before) == 0;
}

// A pixel of the target (the target has no margin, so drawable coordinates).
static int px(int x, int y) { return g_drawbuf_current->bits[y * g_gfx_target_stride + x]; }

// The picture a handler drew with no cursor, to compare a run with a shown cursor against.
static uint8_t bits_plain[80 * 60];

static void plain_save(void) { memcpy(bits_plain, g_drawbuf_current->bits, sizeof bits_plain); }

// A shown arrow (draw_reset's cursor) at (x, y), drawn now.
static void cursor_on(int16_t x, int16_t y)
{
    g_mouse_present = 1;
    g_mouse_activity = 1;
    g_mouse_hide_count = 0;
    g_mouse_x = x;
    g_mouse_y = y;
    mouse_cursor_draw();
}

// The cursor is shown over the plain picture, and erasing it gives that picture back exactly: the
// handler erased the cursor before drawing and drew it again after.
static bool cursor_over_plain(void)
{
    if (memcmp(bits_plain, g_drawbuf_current->bits, sizeof bits_plain) == 0) {
        return false;
    }
    mouse_cursor_erase();
    return memcmp(bits_plain, g_drawbuf_current->bits, sizeof bits_plain) == 0;
}
#endif

// The defaults every row starts from (CP_83 §4).
static GUI_RESULT res;
static INPUT_EVENT ev;

static void defaults(void)
{
    g_gui_color_light = 0x11;
    g_gui_color_face = 0x22;
    g_gui_color_dark = 0x33;
    res.id = 0x7777;
    res.value = 0x12345678;
    g_gui_state = 0;
    g_gui_active = NULL;
    g_gui_default_id = -1;
    g_gui_bounds_x1 = 0;
    g_gui_bounds_y1 = 0;
    g_gui_bounds_x2 = 500;
    g_gui_bounds_y2 = 500;
    g_mouse_x = 300;
    g_mouse_y = 190;
    g_mouse_present = 0;
    g_font = tf1;
    memset(&ev, 0, sizeof ev);
    marks_clear();
}

// T0(): virtual time restarts at 0 and the tick service at its image, so every timing row starts
// at 0 ms with equal wait counts and no tick handler.
static void t0(void)
{
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

// T (target D) and TP (target DP, pos (100, 50)) of the plan.
#define T()                                                                                        \
    do {                                                                                           \
        ASSERT_TRUE(start());                                                                      \
        tgt_make(0, 0);                                                                            \
        defaults();                                                                                \
        t0();                                                                                      \
    } while (0)
#define TP()                                                                                       \
    do {                                                                                           \
        ASSERT_TRUE(start());                                                                      \
        tgt_make(100, 50);                                                                         \
        defaults();                                                                                \
        t0();                                                                                      \
    } while (0)

// ------------------------------------------------------------------------------------- controls

static GADGET *gad(int16_t id, int16_t type, int16_t x, int16_t y, int16_t w, int16_t h)
{
    GADGET *g = (GADGET *)block_new(sizeof(GADGET));
    g->id = id;
    g->type = type;
    g->x = x;
    g->y = y;
    g->w = w;
    g->h = h;
    g->color = 0x44;
    return g;
}

#ifndef GUI_DISPATCH_EXITS
// A text-style button: flags 3, label "A" in a label block, font 1.
static GADGET *btn(int16_t id, int16_t group, int16_t x, int16_t y, int16_t w, int16_t h,
                   int16_t hotkey, uint16_t state)
{
    GADGET *g = gad(id, 1, x, y, w, h);
    GUI_BUTTON *r = (GUI_BUTTON *)block_new(sizeof(GUI_BUTTON));
    g->flags = 3;
    g->state = state;
    g->data = r;
    r->hotkey = hotkey;
    r->group = group;
    r->label = label_block("A");
    r->color = 0x66;
    r->hot_color = 0x77;
    r->font = 1;
    return g;
}

// A button off the target's picture, for the key and walk rows.
static GADGET *kbtn(int16_t id, int16_t group, int16_t hotkey)
{
    return btn(id, group, 2, 50, 4, 4, hotkey, 5);
}

// The n controls linked in order; the head.
static GADGET *chain(int n, ...)
{
    va_list ap;
    va_start(ap, n);
    GADGET *head = NULL;
    GADGET *last = NULL;
    for (int i = 0; i < n; i++) {
        GADGET *g = va_arg(ap, GADGET *);
        g->next = NULL;
        if (last == NULL) {
            head = g;
        } else {
            last->next = g;
        }
        last = g;
    }
    va_end(ap);
    return head;
}

// K.
static GADGET *ba, *bb, *bc, *bd;

static GADGET *k_make(void)
{
    ba = btn(20, 100, 10, 10, 20, 10, 'A', 5);
    bb = btn(21, 100, 40, 10, 20, 10, 'B', 5);
    bc = btn(22, 100, 10, 25, 20, 10, 'C', 5);
    bd = btn(30, 200, 40, 25, 20, 10, 'D', 5);
    return chain(4, ba, bb, bc, bd);
}

#endif

// SL and SV.
static GADGET *sl;
static GUI_SLIDER *slr;

static GADGET *sl_make(void)
{
    sl = gad(50, 2, 10, 45, 50, 8);
    slr = (GUI_SLIDER *)block_new(sizeof(GUI_SLIDER));
    sl->data = slr;
    slr->min = 0;
    slr->max = 48;
    slr->knob_start = 10;
    slr->knob_end = 20;
    return sl;
}

#ifndef GUI_DISPATCH_EXITS
static GADGET *sv_make(void)
{
    sl = gad(51, 2, 10, 5, 8, 40);
    slr = (GUI_SLIDER *)block_new(sizeof(GUI_SLIDER));
    sl->data = slr;
    sl->flags = 1;
    slr->max = 38;
    slr->knob_start = 10;
    slr->knob_end = 20;
    return sl;
}

// A slider record of its own (the type-2 rows that only need a word at +8 or +0Ah).
static GADGET *slw(int16_t id, uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3)
{
    GADGET *g = gad(id, 2, 2, 50, 4, 4);
    GUI_SLIDER *r = (GUI_SLIDER *)block_new(sizeof(GUI_SLIDER));
    g->data = r;
    r->max = 48;
    r->knob_end = 10;
    r->unknown_8[0] = b0;
    r->unknown_8[1] = b1;
    r->unknown_8[2] = b2;
    r->unknown_8[3] = b3;
    return g;
}

// IN: text, NUL, 99h to the end of a 16-byte block.
static GADGET *in;
static GUI_INPUT *inr;

static GADGET *in_make(const char *text)
{
    in = gad(60, 3, 20, 30, 40, 9);
    inr = (GUI_INPUT *)block_new(sizeof(GUI_INPUT));
    in->data = inr;
    in->state = 2;
    inr->cursor = 1;
    inr->maxlen = 6;
    inr->color = 0x55;
    inr->cursor_color[0] = 0x56;
    inr->cursor_color[1] = 0x57;
    inr->buf = (char *)block_new(16);
    memset(inr->buf, 0x99, 16);
    memcpy(inr->buf, text, strlen(text) + 1);
    return in;
}

static bool buf_is(const uint8_t *bytes, size_t n) { return memcmp(inr->buf, bytes, n) == 0; }

#define BUF_IS(...)                                                                                \
    do {                                                                                           \
        static const uint8_t want_bytes[] = {__VA_ARGS__};                                         \
        EXPECT_TRUE(buf_is(want_bytes, sizeof want_bytes));                                        \
    } while (0)

#endif

// LS: items "I0"-"I9" (or count items "I<n>"), marks a 1-word block 7777h (plain) or ten words
// {0, 5, 0, 0, 7, 0, 0, 0, 0, 0} (markable).
static GADGET *ls;
static GUI_LIST *lsr;
static int16_t *marks, *marks_guard;

static GADGET *ls_items(bool markable, int16_t count)
{
    ls = gad(40, 4, 10, 10, 60, 32);
    lsr = (GUI_LIST *)block_new(sizeof(GUI_LIST));
    ls->data = lsr;
    ls->state = markable ? 1 : 0;
    lsr->color = 0x61;
    lsr->color_marked = 0x62;
    lsr->color_current = 0x63;
    lsr->color_current_marked = 0x64;
    lsr->bar_color = 0x65;
    lsr->row_height = 8;
    lsr->count = 10;
    lsr->top = 2;
    lsr->current = 3;
    lsr->font = 1;
    char **items = (char **)block_new(sizeof(char *) * (size_t)count);
    for (int16_t i = 0; i < count; i++) {
        char text[8];
        snprintf(text, sizeof text, "I%d", i);
        items[i] = label_block(text);
    }
    lsr->items = items;
    if (!markable) {
        marks = (int16_t *)block_new(sizeof(int16_t));
        marks[0] = 0x7777;
        marks_guard = NULL;
    } else {
        // A guard word before the ten: a toggle of the word before marks shows there.
        marks_guard = (int16_t *)block_new(sizeof(int16_t) * 11);
        marks_guard[0] = 0x7777;
        marks = marks_guard + 1;
        marks[1] = 5;
        marks[4] = 7;
    }
    lsr->marks = marks;
    return ls;
}

static GADGET *ls_make(bool markable) { return ls_items(markable, 10); }

#ifndef GUI_DISPATCH_EXITS
// LS was drawn with its bar on the current row (x 60 lies right of every item's text).
static bool bar_on_current(void) { return px(60, 10 + 8 * (lsr->current - lsr->top) + 3) == 0x65; }

// [DR-1.0.1 #189] Every pixel of the target is still the prefill (nothing drawn).
static bool all_prefill(void)
{
    size_t n = (size_t)g_gfx_target_stride * (size_t)g_gfx_target_rows;
    for (size_t i = 0; i < n; i++) {
        if (g_drawbuf_current->bits[i] != PREFILL) {
            return false;
        }
    }
    return n != 0;
}
#endif

#define LS_AT(cur, tp)                                                                             \
    do {                                                                                           \
        EXPECT_EQ((int)(cur), (int)lsr->current);                                                  \
        EXPECT_EQ((int)(tp), (int)lsr->top);                                                       \
    } while (0)

#ifndef GUI_DISPATCH_EXITS
// ----------------------------------------------------------------------------------- the events

static void ev_key(int16_t code)
{
    memset(&ev, 0, sizeof ev);
    ev.type = 6;
    ev.code = code;
    ev.x = 300;
    ev.y = 190;
}

static void ev_at(int16_t type, int16_t x, int16_t y)
{
    memset(&ev, 0, sizeof ev);
    ev.type = type;
    ev.code = 1;
    ev.x = x;
    ev.y = y;
}

// A press handed to a handler sets g_mouse to its point, as a pumped press would.
static void ev_press(int16_t x, int16_t y)
{
    ev_at(3, x, y);
    g_mouse_x = x;
    g_mouse_y = y;
}

#endif

#define RES_IS(i, v)                                                                               \
    do {                                                                                           \
        EXPECT_EQ((int)(i), (int)res.id);                                                          \
        EXPECT_EQ((long long)(v), (long long)res.value);                                           \
    } while (0)
#define RES_UNTOUCHED() RES_IS(0x7777, 0x12345678)
#define BOUNDS_ARE(x1, y1, x2, y2)                                                                 \
    do {                                                                                           \
        EXPECT_EQ((int)(x1), (int)g_gui_bounds_x1);                                                \
        EXPECT_EQ((int)(y1), (int)g_gui_bounds_y1);                                                \
        EXPECT_EQ((int)(x2), (int)g_gui_bounds_x2);                                                \
        EXPECT_EQ((int)(y2), (int)g_gui_bounds_y2);                                                \
    } while (0)
#define KNOB_IS(a, b)                                                                              \
    do {                                                                                           \
        EXPECT_EQ((int)(a), (int)slr->knob_start);                                                 \
        EXPECT_EQ((int)(b), (int)slr->knob_end);                                                   \
    } while (0)

#ifdef GUI_DISPATCH_EXITS

static void exit_begin(void)
{
    if (!start()) {
        exit(98);
    }
    tgt_make(0, 0);
    defaults();
    t0();
}

static GUI_SCALE xscale;

// X-1: factor / page with page 0.
UTEST(dispatch_exit, X_1_scale_page_0)
{
    (void)utest_result;
    exit_begin();
    sl_make();
    slr->max = 100;
    xscale.page = 0;
    gui_slider_scale_init(&xscale, 800, slr);
    exit(99);
}

// X-2: count / max with max 0.
UTEST(dispatch_exit, X_2_scale_max_0)
{
    (void)utest_result;
    exit_begin();
    sl_make();
    slr->max = 0;
    xscale.page = 7;
    gui_slider_scale_init(&xscale, 5, slr);
    exit(99);
}

// X-3: current / factor with factor 0.
UTEST(dispatch_exit, X_3_sync_factor_0)
{
    (void)utest_result;
    exit_begin();
    sl_make();
    ls_make(false);
    xscale.multiply = 0;
    xscale.factor = 0;
    gui_slider_sync(&xscale, sl, ls);
    exit(99);
}

// X-4: the knob's item over a factor of 0.
UTEST(dispatch_exit, X_4_scroll_factor_0)
{
    (void)utest_result;
    exit_begin();
    sl_make();
    slr->knob_start = 13;
    slr->knob_end = 23;
    ls_make(false);
    xscale.multiply = 1;
    xscale.factor = 0;
    xscale.page = 3;
    gui_slider_scroll_list(&xscale, slr, ls);
    exit(99);
}

// X-5: the difference over a page of 0.
UTEST(dispatch_exit, X_5_scroll_page_0)
{
    (void)utest_result;
    exit_begin();
    sl_make();
    slr->knob_start = 26;
    slr->knob_end = 36;
    ls_make(false);
    lsr->current = 10;
    xscale.multiply = 1;
    xscale.factor = 2;
    xscale.page = 0;
    gui_slider_scroll_list(&xscale, slr, ls);
    exit(99);
}

UTEST_STATE();

// A real box waits for OK: the fatal path needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_gui_dispatch_exits: run with SDL_VIDEO_DRIVER=dummy\n");
        return 1;
    }
    return utest_main(argc, argv);
}

#else

// ------------------------------------------------------------------------------- the dispatcher

UTEST(dispatch, DSP_1_reset_by_default_id)
{
    T();
    GADGET *k = k_make();
    g_gui_state = 6;
    g_gui_active = ba;
    g_gui_default_id = 21;
    g_gui_bounds_x1 = 111;
    g_gui_bounds_y1 = 222;
    g_gui_bounds_x2 = 333;
    g_gui_bounds_y2 = 444;
    ev_key('A');
    EXPECT_EQ(0, (int)gui_dispatch(k, &res, &ev, -1));
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == NULL);
    BOUNDS_ARE(10, 10, 60, 35);
    EXPECT_EQ(-1, (int)g_gui_default_id);
    RES_UNTOUCHED();
}

UTEST(dispatch, DSP_2_reset_by_null_res)
{
    T();
    GADGET *k = k_make();
    g_gui_state = 6;
    g_gui_active = ba;
    g_gui_default_id = 21;
    g_gui_bounds_x1 = 111;
    g_gui_bounds_y1 = 222;
    g_gui_bounds_x2 = 333;
    g_gui_bounds_y2 = 444;
    EXPECT_EQ(0, (int)gui_dispatch(k, NULL, NULL, 21));
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == NULL);
    BOUNDS_ARE(10, 10, 60, 35);
    EXPECT_EQ(-1, (int)g_gui_default_id);
    RES_UNTOUCHED();
    // A NULL list: the whole screen.
    g_gui_state = 6;
    g_gui_active = ba;
    g_gui_default_id = 21;
    g_gui_bounds_x1 = 111;
    g_gui_bounds_y1 = 222;
    g_gui_bounds_x2 = 333;
    g_gui_bounds_y2 = 444;
    EXPECT_EQ(0, (int)gui_dispatch(NULL, NULL, NULL, 21));
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == NULL);
    BOUNDS_ARE(0, 0, 500, 500);
    EXPECT_EQ(-1, (int)g_gui_default_id);
}

UTEST(dispatch, DSP_3_minus_two_is_no_reset)
{
    T();
    GADGET *k = k_make();
    g_gui_bounds_x1 = 111;
    g_gui_bounds_y1 = 222;
    g_gui_bounds_x2 = 333;
    g_gui_bounds_y2 = 444;
    ev_key('Q');
    EXPECT_EQ(0, (int)gui_dispatch(k, &res, &ev, -2));
    EXPECT_EQ(-2, (int)g_gui_default_id);
    BOUNDS_ARE(111, 222, 333, 444);
    RES_UNTOUCHED();
}

UTEST(dispatch, DSP_4_latch_kept)
{
    T();
    ba = btn(20, 100, 10, 45, 20, 10, 'A', 5);
    GADGET *list = chain(2, ba, ls_make(false));
    ev_key(-0x47);
    EXPECT_EQ(0, (int)gui_dispatch(list, &res, &ev, 40));
    LS_AT(0, 0);
    EXPECT_EQ(40, (int)g_gui_default_id);
    RES_IS(40, 0);
    res.id = 0x7777;
    res.value = 0x12345678;
    ev_key(-0x4F);
    EXPECT_EQ(0, (int)gui_dispatch(list, &res, &ev, 20));
    LS_AT(9, 6);
    EXPECT_EQ(40, (int)g_gui_default_id);
    RES_IS(40, 0);
}

UTEST(dispatch, DSP_5_latched_zero)
{
    T();
    GADGET *k = k_make();
    g_gui_default_id = 0;
    ev_key('A');
    EXPECT_EQ(0, (int)gui_dispatch(k, &res, &ev, 21));
    EXPECT_EQ(5, (int)ba->state);
    EXPECT_EQ(0, (int)g_gui_default_id);
    RES_UNTOUCHED();
    ev_key('A');
    ev.x = 15;
    ev.y = 15;
    EXPECT_EQ(1, (int)gui_dispatch(k, &res, &ev, 21));
    RES_IS(20, 100);
}

UTEST(dispatch, DSP_6_press_goes_to_group_head)
{
    T();
    GADGET *k = k_make();
    ev_press(45, 15);
    EXPECT_EQ(0, (int)gui_dispatch(k, &res, &ev, 21));
    EXPECT_EQ(4, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == bb);
    EXPECT_EQ(0x15, (int)bb->state);
    EXPECT_EQ(5, (int)ba->state);
}

UTEST(dispatch, DSP_7_release_goes_by_id)
{
    T();
    bb = btn(21, 100, 40, 10, 20, 10, 'B', 5);
    GADGET *list = chain(2, bb, ls_make(false));
    ev_at(2, 45, 15);
    EXPECT_EQ(0, (int)gui_dispatch(list, &res, &ev, 40));
    RES_IS(40, 0);
    EXPECT_EQ(5, (int)bb->state);
    EXPECT_TRUE(g_gui_active == NULL);
}

UTEST(dispatch, DSP_8_active_gets_the_event)
{
    T();
    ba = btn(20, 100, 10, 10, 20, 10, 'A', 5);
    GADGET *list = chain(2, ba, ls_make(false));
    g_gui_state = 1;
    g_gui_active = ls;
    ev_key(-0x50);
    ev.x = 15;
    ev.y = 15;
    EXPECT_EQ(0, (int)gui_dispatch(list, &res, &ev, 20));
    EXPECT_EQ(4, (int)lsr->current);
    RES_IS(40, 0);
    EXPECT_EQ(5, (int)ba->state);
}

UTEST(dispatch, DSP_9_no_active)
{
    T();
    GADGET *k = k_make();
    g_gui_state = 2;
    ev_key('A');
    EXPECT_EQ(0, (int)gui_dispatch(k, &res, &ev, 20));
    RES_UNTOUCHED();
    EXPECT_EQ(5, (int)ba->state);
}

// A control with id 50 of the given type, with the record its handler reads.
static GADGET *dsp10_control(int16_t type)
{
    if (type == 1) {
        GADGET *g = kbtn(50, 7, 'Z');
        return g;
    }
    if (type == 4) {
        GADGET *g = ls_make(false);
        g->id = 50;
        return g;
    }
    GADGET *g = gad(50, type, 2, 50, 4, 4);
    g->data = block_new(sizeof(GUI_LIST));
    return g;
}

UTEST(dispatch, DSP_10_handler_by_type)
{
    static const int16_t none[] = {0, 5, -1};
    for (size_t i = 0; i < NSYM(none); i++) {
        T();
        GADGET *g = dsp10_control(none[i]);
        ev_key('Q');
        EXPECT_EQ(0, (int)gui_dispatch(g, &res, &ev, 50));
        RES_UNTOUCHED();
    }
    T();
    GADGET *g1 = dsp10_control(1);
    ev_key('Q');
    EXPECT_EQ(0, (int)gui_dispatch(g1, &res, &ev, 50));
    RES_IS(0, 0);
    T();
    GADGET *g4 = dsp10_control(4);
    ev_key('Q');
    EXPECT_EQ(0, (int)gui_dispatch(g4, &res, &ev, 50));
    RES_IS(50, 0);
}

UTEST(dispatch, DSP_11_handler_result)
{
    T();
    GADGET *k = k_make();
    ev_key('b');
    EXPECT_EQ(1, (int)gui_dispatch(k, &res, &ev, 20));
    RES_IS(21, 100);
}

// --------------------------------------------------------------------------------- find target

UTEST(dispatch, FND_1_bounds_each_side)
{
    static const int16_t xs[] = {9, 10, 60, 61};
    static const bool in_x[] = {false, true, true, false};
    for (size_t i = 0; i < NSYM(xs); i++) {
        T();
        GADGET *lw = gad(1, 4, 0, 0, 79, 59);
        g_gui_bounds_x1 = 10;
        g_gui_bounds_y1 = 10;
        g_gui_bounds_x2 = 60;
        g_gui_bounds_y2 = 40;
        ev_at(3, xs[i], 20);
        GADGET *got = gui_find_target(lw, 0, &ev);
        EXPECT_TRUE(got == (in_x[i] ? lw : NULL));
    }
    static const int16_t ys[] = {9, 10, 40, 41};
    for (size_t i = 0; i < NSYM(ys); i++) {
        T();
        GADGET *lw = gad(1, 4, 0, 0, 79, 59);
        g_gui_bounds_x1 = 10;
        g_gui_bounds_y1 = 10;
        g_gui_bounds_x2 = 60;
        g_gui_bounds_y2 = 40;
        ev_at(3, 20, ys[i]);
        GADGET *got = gui_find_target(lw, 0, &ev);
        EXPECT_TRUE(got == (in_x[i] ? lw : NULL));
    }
}

UTEST(dispatch, FND_2_pos_added)
{
    static const bool inside[] = {false, true, true, false};
    static const int16_t xs[] = {109, 110, 170, 171};
    static const int16_t ys[] = {59, 60, 92, 93};
    for (size_t i = 0; i < 4; i++) {
        TP();
        GADGET *l0 = gad(1, 4, 10, 10, 60, 32);
        ev_at(3, xs[i], 70);
        EXPECT_TRUE(gui_find_target(l0, 0, &ev) == (inside[i] ? l0 : NULL));
        ev_at(3, 120, ys[i]);
        EXPECT_TRUE(gui_find_target(l0, 0, &ev) == (inside[i] ? l0 : NULL));
    }
}

UTEST(dispatch, FND_3_bounds_without_pos)
{
    TP();
    GADGET *l0 = gad(1, 4, 10, 10, 60, 32);
    g_gui_bounds_x2 = 150;
    ev_at(3, 160, 70);
    EXPECT_TRUE(gui_find_target(l0, 0, &ev) == NULL);
    // Inside the bounds the same control is found: the bounds alone made the NULL.
    g_gui_bounds_x2 = 160;
    EXPECT_TRUE(gui_find_target(l0, 0, &ev) == l0);
}

UTEST(dispatch, FND_4_first_holding_control)
{
    T();
    GADGET *la = gad(1, 4, 0, 0, 10, 10);
    GADGET *lb = gad(2, 4, 20, 20, 10, 10);
    GADGET *lc = gad(3, 4, 40, 40, 10, 10);
    GADGET *ld = gad(4, 4, 40, 40, 10, 10);
    GADGET *list = chain(4, la, lb, lc, ld);
    ev_at(3, 45, 45);
    EXPECT_TRUE(gui_find_target(list, 0, &ev) == lc);
    ev_at(3, 5, 5);
    EXPECT_TRUE(gui_find_target(list, 0, &ev) == la);
}

UTEST(dispatch, FND_5_paging_keys_by_id)
{
    static const int16_t codes[] = {-0x47, -0x4F, -0x51, -0x49};
    static const int16_t decoys[] = {0xB9, 0xB1, 0xAF, 0xB7};
    for (size_t i = 0; i < NSYM(codes); i++) {
        T();
        GADGET *bx = kbtn(5, 1, decoys[i]);
        GADGET *by = kbtn(6, 2, 'Y');
        GADGET *list = chain(3, bx, by, ls_make(false));
        ev_key(codes[i]);
        EXPECT_TRUE(gui_find_target(list, 40, &ev) == ls);
    }
}

UTEST(dispatch, FND_6_up_by_hotkey)
{
    T();
    GADGET *bx = kbtn(5, 1, 0xB8);
    GADGET *by = kbtn(6, 2, 'Y');
    GADGET *list = chain(3, bx, by, ls_make(false));
    ev_key(-0x48);
    EXPECT_TRUE(gui_find_target(list, 40, &ev) == bx);
}

UTEST(dispatch, FND_7_function_key_window)
{
    static const int16_t codes[] = {-0x3B, -0x44, -0x3A, -0x45};
    static const int want[] = {0, 2, 5, 7};
    for (size_t i = 0; i < NSYM(codes); i++) {
        T();
        static const int16_t keys[] = {-0x3B, 0xC5, -0x44, 0xBC, -0x3A, 0xC6, -0x45, 0xBB};
        GADGET *h[8];
        for (int j = 0; j < 8; j++) {
            h[j] = kbtn((int16_t)(1 + j), (int16_t)(10 + j), keys[j]);
        }
        GADGET *list = chain(8, h[0], h[1], h[2], h[3], h[4], h[5], h[6], h[7]);
        ev_key(codes[i]);
        EXPECT_TRUE(gui_find_target(list, 99, &ev) == h[want[i]]);
    }
}

UTEST(dispatch, FND_8_toupper)
{
    static const struct {
        int16_t code, decoy, target;
    } rows[] = {{'a', 0x61, 'A'},      {'z', 0x7A, 'Z'}, {'`', 0x40, 0x60},       {'{', 0x5B, 0x7B},
                {0x0161, 0x0161, 'A'}, {-1, 0x00FF, -1}, {0x01FF, 0x01FF, 0x00FF}};
    for (size_t i = 0; i < NSYM(rows); i++) {
        T();
        GADGET *decoy = kbtn(1, 1, rows[i].decoy);
        GADGET *target = kbtn(2, 2, rows[i].target);
        GADGET *list = chain(2, decoy, target);
        ev_key(rows[i].code);
        EXPECT_TRUE(gui_find_target(list, 99, &ev) == target);
    }
}

UTEST(dispatch, FND_9_word_at_8_by_type)
{
    T();
    GADGET *sla = slw(1, 0x51, 0x00, 0, 0);
    GADGET *ina = in_make("AB");
    inr->cursor_color[0] = 'R';
    GADGET *lsa = ls_make(false);
    lsr->bar_color = 'S';
    GADGET *list = chain(3, sla, ina, lsa);
    ev_key('q');
    GADGET *got = gui_find_target(list, 99, &ev);
    EXPECT_TRUE(got == sla);
    // The high byte counts.
    ((GUI_SLIDER *)sla->data)->unknown_8[1] = 0x01;
    EXPECT_TRUE(gui_find_target(list, 99, &ev) == NULL);
    g_gui_state = 6;
    marks_clear();
    ev_key('r');
    EXPECT_TRUE(gui_find_target(list, 99, &ev) == ina);
    EXPECT_EQ(1, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == ina);
    EXPECT_EQ(0, (int)(ina->flags & 1));
    EXPECT_TRUE(one_mark(17, 27, 63, 38));
    ev_key('s');
    EXPECT_TRUE(gui_find_target(list, 99, &ev) == lsa);
    // The slider's high byte as the word's: {C5h, FFh} is F1 (-3Bh), matched as it is.
    T();
    GADGET *slf = slw(1, 0xC5, 0xFF, 0, 0);
    ev_key(-0x3B);
    EXPECT_TRUE(gui_find_target(slf, 99, &ev) == slf);
}

UTEST(dispatch, FND_10_no_record_no_key)
{
    T();
    GADGET *g5 = gad(1, 5, 2, 50, 4, 4);
    GADGET *g0 = gad(2, 0, 2, 50, 4, 4);
    uint8_t *rec0 = block_new(12);
    rec0[8] = 'T';
    g0->data = rec0;
    GADGET *sln = gad(3, 2, 2, 50, 4, 4);
    GADGET *bt = kbtn(4, 9, 'T');
    GADGET *list = chain(4, g5, g0, sln, bt);
    ev_key('t');
    EXPECT_TRUE(gui_find_target(list, 99, &ev) == bt);
}

UTEST(dispatch, FND_11_default_id_later_element)
{
    T();
    GADGET *c[4];
    for (int i = 0; i < 4; i++) {
        c[i] = gad((int16_t)(11 + i), 4, 2, 50, 4, 4);
    }
    GADGET *list = chain(4, c[0], c[1], c[2], c[3]);
    ev_key('Q');
    EXPECT_TRUE(gui_find_target(list, 14, &ev) == c[3]);
    EXPECT_TRUE(gui_find_target(list, 15, &ev) == NULL);
}

UTEST(dispatch, FND_12_group_substitution)
{
    T();
    GADGET *slx = slw(1, 0, 0, 100, 0);
    GADGET *bd2 = kbtn(2, 200, 'D');
    GADGET *ba2 = kbtn(3, 100, 'A');
    GADGET *bb2 = kbtn(4, 100, 'B');
    GADGET *list = chain(4, slx, bd2, ba2, bb2);
    ev_key('b');
    EXPECT_TRUE(gui_find_target(list, 99, &ev) == ba2);
    ev_key('a');
    EXPECT_TRUE(gui_find_target(list, 99, &ev) == ba2);
    // S0: a button without a record is in no group.
    T();
    GADGET *bx = kbtn(2, 100, 'X');
    GADGET *bnr = gad(5, 1, 2, 50, 4, 4);
    GADGET *list2 = chain(2, bx, bnr);
    ev_key('Q');
    EXPECT_TRUE(gui_find_target(list2, 5, &ev) == NULL);
}

UTEST(dispatch, FND_13_input_by_position)
{
    T();
    GADGET *i0 = in_make("AB");
    // A flag bit the input does not use stays: only bit 0 is set (and cleared by the redraw).
    i0->flags = 0x10;
    ev_press(30, 35);
    EXPECT_TRUE(gui_find_target(i0, 0, &ev) == i0);
    EXPECT_EQ(1, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == i0);
    EXPECT_TRUE(one_mark(17, 27, 63, 38));
    EXPECT_EQ(0x10, (int)i0->flags);
}

// ------------------------------------------------------------------------------ button release

// K with BB pressed: state 4, BB active and 15h; g BB.
static GADGET *pressed_k(void)
{
    GADGET *k = k_make();
    g_gui_state = 4;
    g_gui_active = bb;
    bb->state = 0x15;
    return k;
}

UTEST(dispatch, BUT_R1_fire)
{
    T();
    pressed_k();
    bc->state = 7;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(0, (int)g_gui_state);
    RES_IS(21, 100);
    EXPECT_EQ(7, (int)bb->state);
    EXPECT_EQ(5, (int)bc->state);
    // Redrawn up: the raised frame's top edge in the light colour.
    EXPECT_EQ(0x11, px(50, 9));
}

UTEST(dispatch, BUT_R2_walk_from_g)
{
    T();
    pressed_k();
    ba->state = 7;
    bc->state = 5;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(7, (int)ba->state);
    EXPECT_EQ(7, (int)bb->state);
    EXPECT_EQ(5, (int)bc->state);
    EXPECT_EQ(5, (int)bd->state);
    // K without BD: the walk ends at NULL and clears nothing.
    T();
    pressed_k();
    bc->next = NULL;
    ba->state = 7;
    bc->state = 5;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(7, (int)ba->state);
    EXPECT_EQ(7, (int)bb->state);
    EXPECT_EQ(5, (int)bc->state);
    // A later member: the walk passes BC (05h) and stops at BE (07h), whose bit it clears.
    T();
    pressed_k();
    GADGET *be = kbtn(23, 100, 'E');
    be->state = 7;
    bc->next = be;
    be->next = bd;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(5, (int)bc->state);
    EXPECT_EQ(5, (int)be->state);
    EXPECT_EQ(7, (int)bb->state);
}

UTEST(dispatch, BUT_R3_other_group_at_the_stop)
{
    T();
    pressed_k();
    bd->state = 7;
    bc->state = 5;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(7, (int)bd->state);
    EXPECT_EQ(7, (int)bb->state);
    // A non-member ends the walk: BC's choice after BD keeps its bit.
    T();
    pressed_k();
    bb->next = bd;
    bd->next = bc;
    bc->next = NULL;
    bc->state = 7;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(7, (int)bc->state);
    EXPECT_EQ(7, (int)bb->state);
}

UTEST(dispatch, BUT_R4_stop_at_the_active)
{
    T();
    pressed_k();
    bb->state = 0x17;
    bc->state = 7;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(7, (int)bb->state);
    EXPECT_EQ(7, (int)bc->state);
}

UTEST(dispatch, BUT_R5_cancel)
{
    T();
    pressed_k();
    bc->state = 7;
    g_mouse_x = 39;
    g_mouse_y = 15;
    ev_at(2, 39, 15);
    EXPECT_EQ(0, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(0, (int)g_gui_state);
    RES_IS(0, 0);
    EXPECT_EQ(5, (int)bb->state);
    EXPECT_EQ(7, (int)bc->state);
}

UTEST(dispatch, BUT_R6_each_edge)
{
    static const int16_t xs[] = {139, 140, 160, 161};
    static const int16_t ys[] = {59, 60, 70, 71};
    static const int want[] = {0, 1, 1, 0};
    for (size_t i = 0; i < 4; i++) {
        TP();
        pressed_k();
        g_mouse_x = xs[i];
        g_mouse_y = 65;
        ev_at(2, xs[i], 65);
        EXPECT_EQ(want[i], (int)gui_button_handle(bb, &res, &ev));
        TP();
        pressed_k();
        g_mouse_x = 150;
        g_mouse_y = ys[i];
        ev_at(2, 150, ys[i]);
        EXPECT_EQ(want[i], (int)gui_button_handle(bb, &res, &ev));
    }
}

UTEST(dispatch, BUT_R7_inside_not_a_release)
{
    T();
    pressed_k();
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(0, 50, 15);
    EXPECT_EQ(0, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(4, (int)g_gui_state);
    EXPECT_EQ(0x15, (int)bb->state);
    EXPECT_TRUE(at_ns(0));
}

UTEST(dispatch, BUT_R8_event_position_unread)
{
    T();
    pressed_k();
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 300, 190);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    RES_IS(21, 100);
}

UTEST(dispatch, BUT_R9_toggle_button)
{
    T();
    pressed_k();
    bb->state = 0x11;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(0x13, (int)bb->state);
    T();
    pressed_k();
    bb->state = 0x11;
    g_mouse_x = 39;
    g_mouse_y = 15;
    ev_at(2, 39, 15);
    EXPECT_EQ(0, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(0x11, (int)bb->state);
}

UTEST(dispatch, BUT_R10_group_sign)
{
    T();
    pressed_k();
    ((GUI_BUTTON *)bb->data)->group = (int16_t)-32767;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    RES_IS(21, -32767);
    T();
    pressed_k();
    ((GUI_BUTTON *)bb->data)->group = 1000;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    RES_IS(21, 1000);
}

UTEST(dispatch, BUT_R11_bit_2_before_bit_1)
{
    T();
    pressed_k();
    g_gui_state = 6;
    g_mouse_x = 50;
    g_mouse_y = 15;
    ev_at(2, 50, 15);
    EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(0, (int)g_gui_state);
    RES_IS(21, 100);
}

// ------------------------------------------------------------------------- button auto-repeat

UTEST(dispatch, BUT_A1_repeat_while_held)
{
    static const int16_t types[] = {0, 3};
    for (size_t i = 0; i < NSYM(types); i++) {
        T();
        k_make();
        g_gui_state = 2;
        g_gui_active = bb;
        bb->state = 0x35;
        ev_at(types[i], 300, 190);
        EXPECT_EQ(1, (int)gui_button_handle(bb, &res, &ev));
        RES_IS(21, 100);
        EXPECT_EQ(2, (int)g_gui_state);
        EXPECT_EQ(0x35, (int)bb->state);
    }
}

UTEST(dispatch, BUT_A2_release)
{
    T();
    k_make();
    g_gui_state = 2;
    g_gui_active = bb;
    bb->state = 0x35;
    ev_at(2, 300, 190);
    EXPECT_EQ(0, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_EQ(0x25, (int)bb->state);
    RES_IS(0, 0);
    EXPECT_EQ(0x11, px(50, 9));
}

// ---------------------------------------------------------------------------------- button keys

UTEST(dispatch, BUT_K1_enter_only)
{
    T();
    GADGET *be = kbtn(9, 9, 0x0D);
    ev_key(0x0D);
    EXPECT_EQ(0, (int)gui_button_handle(be, &res, &ev));
    EXPECT_EQ(5, (int)be->state);
    static const int16_t keys[] = {0x0C, 0x0E};
    for (size_t i = 0; i < NSYM(keys); i++) {
        T();
        be = kbtn(9, 9, keys[i]);
        ev_key(keys[i]);
        EXPECT_EQ(1, (int)gui_button_handle(be, &res, &ev));
        RES_IS(9, 9);
    }
}

UTEST(dispatch, BUT_K2_hotkey_fires)
{
    T();
    k_make();
    ba->state = 7;
    ev_key('b');
    EXPECT_EQ(1, (int)gui_button_handle(ba, &res, &ev));
    RES_IS(21, 100);
    EXPECT_EQ(7, (int)bb->state);
    EXPECT_EQ(7, (int)ba->state);
    EXPECT_TRUE(at_ns(R2));
}

UTEST(dispatch, BUT_K3_function_keys)
{
    static const int16_t codes[] = {-0x3B, -0x3A};
    static const int want[] = {0, 5};
    for (size_t i = 0; i < NSYM(codes); i++) {
        T();
        static const int16_t keys[] = {-0x3B, 0xC5, -0x44, 0xBC, -0x3A, 0xC6, -0x45, 0xBB};
        GADGET *h[8];
        for (int j = 0; j < 8; j++) {
            h[j] = kbtn((int16_t)(1 + j), (int16_t)(10 + j), keys[j]);
        }
        chain(8, h[0], h[1], h[2], h[3], h[4], h[5], h[6], h[7]);
        ev_key(codes[i]);
        EXPECT_EQ(1, (int)gui_button_handle(h[0], &res, &ev));
        RES_IS(1 + want[i], 10 + want[i]);
    }
}

UTEST(dispatch, BUT_K4_key_no_button_has)
{
    T();
    k_make();
    ev_key('Q');
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    RES_IS(0, 0);
    EXPECT_EQ(5, (int)ba->state);
    EXPECT_EQ(5, (int)bb->state);
    EXPECT_EQ(5, (int)bc->state);
    EXPECT_EQ(5, (int)bd->state);
    EXPECT_TRUE(at_ns(0));
    // The walk starts at g: BA's key from BD finds nothing.
    ev_key('A');
    EXPECT_EQ(0, (int)gui_button_handle(bd, &res, &ev));
    EXPECT_EQ(5, (int)ba->state);
}

UTEST(dispatch, BUT_K5_auto_repeat_no_hotkey)
{
    T();
    k_make();
    bb->state = 0x25;
    ev_key('b');
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(0x25, (int)bb->state);
}

UTEST(dispatch, BUT_K6_disabled)
{
    T();
    k_make();
    bb->state = 4;
    ev_key('b');
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(4, (int)bb->state);
}

UTEST(dispatch, BUT_K7_non_button_match)
{
    T();
    GADGET *k = k_make();
    GADGET *slq = slw(70, 'X', 0, 0, 0);
    bd->next = slq;
    (void)k;
    ev_key('x');
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(0, (int)slq->state);
    slq->state = 0x20;
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(0x20, (int)slq->state);
    // With its enabled bit set the slider is still no button.
    slq->state = 1;
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(1, (int)slq->state);
    RES_IS(0, 0);
}

UTEST(dispatch, BUT_K8_toggle_one_present)
{
    T();
    k_make();
    bb->state = 1;
    ev_key('b');
    EXPECT_EQ(1, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(0x13, (int)bb->state);
    EXPECT_TRUE(at_ns(R1));
    // Drawn down: the sunken frame's top edge in the dark colour.
    EXPECT_EQ(0x33, px(50, 9));
    plain_save();
    // The same key under a shown cursor: erased before the draw, drawn again after it.
    T();
    k_make();
    bb->state = 1;
    cursor_on(45, 15);
    ev_key('b');
    EXPECT_EQ(1, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_TRUE(cursor_over_plain());
}

UTEST(dispatch, BUT_K9_across_groups_last_element)
{
    T();
    k_make();
    ev_key('d');
    EXPECT_EQ(1, (int)gui_button_handle(ba, &res, &ev));
    RES_IS(30, 200);
}

UTEST(dispatch, BUT_K11_no_record_skipped)
{
    T();
    ba = btn(20, 100, 10, 10, 20, 10, 'A', 5);
    bb = btn(21, 100, 40, 10, 20, 10, 'B', 5);
    chain(3, ba, gad(1, 5, 2, 50, 4, 4), bb);
    ev_key('b');
    EXPECT_EQ(1, (int)gui_button_handle(ba, &res, &ev));
    RES_IS(21, 100);
}

// -------------------------------------------------------------------------------- button press

UTEST(dispatch, BUT_P1_press)
{
    T();
    k_make();
    ev_press(45, 15);
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(4, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == bb);
    EXPECT_EQ(0x15, (int)bb->state);
    RES_IS(0, 0);
    EXPECT_TRUE(at_ns(R1));
    EXPECT_EQ(0x33, px(50, 9));
    plain_save();
    // Under a shown cursor at the press: erased before the draw, drawn again after it.
    T();
    k_make();
    cursor_on(45, 15);
    ev_press(45, 15);
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_TRUE(cursor_over_plain());
}

UTEST(dispatch, BUT_P2_state_ored)
{
    T();
    k_make();
    g_gui_state = 1;
    ev_press(45, 15);
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(5, (int)g_gui_state);
}

UTEST(dispatch, BUT_P3_last_member)
{
    T();
    k_make();
    ev_press(15, 30);
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_TRUE(g_gui_active == bc);
    EXPECT_EQ(0x15, (int)bc->state);
}

UTEST(dispatch, BUT_P4_other_group_or_none)
{
    T();
    k_make();
    ev_press(45, 30);
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(5, (int)bd->state);
    ev_press(300, 190);
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == NULL);
    // K without BD: the walk ends at NULL.
    bc->next = NULL;
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == NULL);
}

UTEST(dispatch, BUT_P5_disabled)
{
    T();
    k_make();
    bb->state = 4;
    ev_press(45, 15);
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_EQ(4, (int)bb->state);
    EXPECT_TRUE(g_gui_active == NULL);
}

UTEST(dispatch, BUT_P6_auto_repeat)
{
    static const uint16_t before[] = {0x25, 0x35, 0x24};
    static const uint16_t after[] = {0x35, 0x35, 0x34};
    for (size_t i = 0; i < NSYM(before); i++) {
        T();
        k_make();
        bb->state = before[i];
        ev_press(45, 15);
        EXPECT_EQ(1, (int)gui_button_handle(ba, &res, &ev));
        EXPECT_EQ(2, (int)g_gui_state);
        EXPECT_TRUE(g_gui_active == bb);
        RES_IS(21, 100);
        EXPECT_EQ((int)after[i], (int)bb->state);
        EXPECT_EQ(0x33, px(50, 9));
    }
    // The state is ORed, as for BUT-P2.
    T();
    k_make();
    bb->state = 0x25;
    g_gui_state = 1;
    ev_press(45, 15);
    EXPECT_EQ(1, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_EQ(3, (int)g_gui_state);
}

UTEST(dispatch, BUT_P7_each_edge)
{
    static const int16_t xs[] = {109, 110, 130, 131};
    static const int16_t ys[] = {59, 60, 70, 71};
    static const bool on[] = {false, true, true, false};
    for (size_t i = 0; i < 4; i++) {
        TP();
        k_make();
        ev_press(xs[i], 65);
        gui_button_handle(ba, &res, &ev);
        EXPECT_TRUE(g_gui_active == (on[i] ? ba : NULL));
        TP();
        k_make();
        ev_press(120, ys[i]);
        gui_button_handle(ba, &res, &ev);
        EXPECT_TRUE(g_gui_active == (on[i] ? ba : NULL));
    }
}

UTEST(dispatch, BUT_P8_walk_from_g)
{
    T();
    k_make();
    ev_press(15, 15);
    EXPECT_EQ(0, (int)gui_button_handle(bb, &res, &ev));
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(5, (int)ba->state);
}

UTEST(dispatch, BUT_P10_no_record_ends_the_walk)
{
    T();
    ba = btn(20, 100, 10, 10, 20, 10, 'A', 5);
    bb = btn(21, 100, 40, 10, 20, 10, 'B', 5);
    chain(3, ba, gad(1, 5, 2, 50, 4, 4), bb);
    ev_press(45, 15);
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(5, (int)bb->state);
}

UTEST(dispatch, BUT_P11_non_button_ends_the_walk)
{
    T();
    ba = btn(20, 100, 10, 10, 20, 10, 'A', 5);
    bb = btn(21, 100, 40, 10, 20, 10, 'B', 5);
    chain(3, ba, slw(1, 0, 0, 100, 0), bb);
    ev_press(45, 15);
    EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(5, (int)bb->state);
}

UTEST(dispatch, BUT_T1_other_types)
{
    static const int16_t types[] = {1, 4, 5, 8};
    for (size_t i = 0; i < NSYM(types); i++) {
        T();
        k_make();
        ev_at(types[i], 45, 15);
        g_mouse_x = 45;
        g_mouse_y = 15;
        EXPECT_EQ(0, (int)gui_button_handle(ba, &res, &ev));
        RES_IS(0, 0);
        EXPECT_EQ(0, (int)g_gui_state);
        EXPECT_EQ(5, (int)bb->state);
    }
}

UTEST(dispatch, BUT_N1_no_group)
{
    T();
    pressed_k();
    sl_make();
    ev_at(2, 300, 190);
    EXPECT_EQ(0, (int)gui_button_handle(sl, &res, &ev));
    RES_IS(0, 0);
    EXPECT_EQ(4, (int)g_gui_state);
    EXPECT_EQ(0x15, (int)bb->state);
    T();
    pressed_k();
    GADGET *bnr = gad(5, 1, 40, 10, 20, 10);
    EXPECT_EQ(0, (int)gui_button_handle(bnr, &res, &ev));
    RES_IS(0, 0);
    EXPECT_EQ(4, (int)g_gui_state);
    EXPECT_EQ(0x15, (int)bb->state);
}

// ------------------------------------------------------------------------------ slider handler

UTEST(dispatch, SLH_1_off_the_slider)
{
    T();
    sl_make();
    ev_press(5, 48);
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 0);
    KNOB_IS(10, 20);
    EXPECT_TRUE(at_ns(0));
}

UTEST(dispatch, SLH_2_bar_mode)
{
    T();
    sl_make();
    sl->flags = 2;
    ev_press(25, 48);
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 0);
    EXPECT_TRUE(at_ns(0));
}

UTEST(dispatch, SLH_3_not_a_press)
{
    T();
    sl_make();
    ev_at(2, 25, 48);
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 0);
    EXPECT_TRUE(at_ns(0));
}

UTEST(dispatch, SLH_4_click_before)
{
    T();
    sl_make();
    ev_press(15, 48);
    push(100 * MS, h_release(15, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 2);
    KNOB_IS(0, 10);
    EXPECT_EQ(0, (int)(sl->flags & 8));
    EXPECT_EQ(0, pending());
    EXPECT_TRUE(at_ns(R20));
    // The old knob erased in the slider's colour, the new one drawn in the face colour.
    EXPECT_EQ(0x44, px(25, 48));
    EXPECT_EQ(0x22, px(14, 48));
    // An unused flag bit stays (the erase is ORed in).
    T();
    sl_make();
    sl->flags = 0x10;
    ev_press(15, 48);
    push(100 * MS, h_release(15, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    EXPECT_EQ(0x10, (int)sl->flags);
    // An unclamped move back: 30-40 less 10.
    T();
    sl_make();
    slr->knob_start = 30;
    slr->knob_end = 40;
    ev_press(15, 48);
    push(100 * MS, h_release(15, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    KNOB_IS(20, 30);
    // The clamp at min: 9-19 less 10 is 0-10, not -1-9.
    T();
    sl_make();
    slr->knob_start = 9;
    slr->knob_end = 19;
    ev_press(15, 48);
    push(100 * MS, h_release(15, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 2);
    KNOB_IS(0, 10);
}

UTEST(dispatch, SLH_5_click_after)
{
    static const int16_t from[][2] = {{10, 20}, {28, 38}, {29, 39}};
    static const int16_t to[][2] = {{20, 30}, {38, 48}, {38, 48}};
    for (size_t i = 0; i < NSYM(from); i++) {
        T();
        sl_make();
        slr->knob_start = from[i][0];
        slr->knob_end = from[i][1];
        ev_press(55, 48);
        push(100 * MS, h_release(55, 48));
        EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
        RES_IS(50, 3);
        KNOB_IS(to[i][0], to[i][1]);
        if (i == 0) {
            EXPECT_EQ(0x44, px(24, 48));
            EXPECT_EQ(0x22, px(34, 48));
        }
    }
}

UTEST(dispatch, SLH_6_double_before)
{
    T();
    sl_make();
    ev_press(15, 48);
    push(100 * MS, h_release(15, 48));
    push(150 * MS, h_press(15, 48));
    push(200 * MS, h_release(18, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 1);
    KNOB_IS(2, 12);
}

UTEST(dispatch, SLH_7_double_after)
{
    T();
    sl_make();
    ev_press(55, 48);
    push(100 * MS, h_release(55, 48));
    push(150 * MS, h_press(55, 48));
    push(200 * MS, h_release(45, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 1);
    KNOB_IS(29, 39);
    EXPECT_EQ(0x44, px(24, 48));
    EXPECT_EQ(0x22, px(44, 48));
}

UTEST(dispatch, SLH_8_on_the_knob)
{
    T();
    sl_make();
    bits_save();
    ev_press(25, 48);
    push(100 * MS, h_release(25, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 0);
    KNOB_IS(10, 20);
    EXPECT_TRUE(bits_same());
    EXPECT_EQ(0, pending());
    T();
    sl_make();
    bits_save();
    ev_press(25, 48);
    push(100 * MS, h_release(25, 48));
    push(150 * MS, h_press(25, 48));
    push(200 * MS, h_release(25, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 0);
    KNOB_IS(10, 20);
    EXPECT_TRUE(bits_same());
    EXPECT_EQ(0, pending());
}

UTEST(dispatch, SLH_9_held_on_the_knob)
{
    T();
    sl_make();
    ev_press(25, 48);
    push(R27, h_release(25, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 6);
    EXPECT_EQ(0, (int)(sl->state & 1));
    EXPECT_EQ(2, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == sl);
    EXPECT_TRUE(at_ns(R27));
    T();
    sl_make();
    ev_press(25, 48);
    push(R27 + 1, h_release(25, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 6);
    EXPECT_EQ(1, (int)(sl->state & 1));
    EXPECT_EQ(2, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == sl);
    EXPECT_TRUE(at_ns(R27));
    // The state bit is ORed in, as the buttons' (BUT-P2).
    T();
    sl_make();
    g_gui_state = 1;
    ev_press(25, 48);
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    EXPECT_EQ(3, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == sl);
    EXPECT_TRUE(at_ns(R27));
}

UTEST(dispatch, SLH_10_held_off_the_knob)
{
    static const int16_t xs[] = {15, 55};
    for (size_t i = 0; i < NSYM(xs); i++) {
        T();
        sl_make();
        ev_press(xs[i], 48);
        EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
        RES_IS(50, 0);
        KNOB_IS(10, 20);
        EXPECT_TRUE(at_ns(220 * MS));
        EXPECT_TRUE(g_gui_active == NULL);
    }
}

UTEST(dispatch, SLH_11_drag_ends)
{
    T();
    sl_make();
    sl->state = 0x11;
    g_gui_state = 2;
    g_gui_active = sl;
    ev_at(2, 25, 48);
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    EXPECT_EQ(0x10, (int)sl->state);
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == NULL);
    RES_IS(50, 0);
}

UTEST(dispatch, SLH_12_drag_continues)
{
    T();
    sl_make();
    sl->state = 1;
    g_gui_state = 2;
    g_gui_active = sl;
    g_mouse_x = 25;
    g_mouse_y = 48;
    ev_at(0, 25, 48);
    push(R12, h_release(25, 48));
    EXPECT_EQ(1, (int)gui_slider_handle(sl, &res, &ev));
    RES_IS(50, 6);
    EXPECT_EQ(0, (int)(sl->state & 1));
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_TRUE(at_ns(R12));
}

// ------------------------------------------------------------------------------- input handler

UTEST(dispatch, INH_1_enter_and_esc)
{
    static const int16_t keys[] = {0x0D, 0x1B};
    for (size_t i = 0; i < NSYM(keys); i++) {
        T();
        in_make("ABC");
        g_gui_state = 1;
        g_gui_active = in;
        ev_key(keys[i]);
        EXPECT_EQ(1, (int)gui_input_handle(in, &res, &ev));
        RES_IS(60, keys[i]);
        EXPECT_EQ(0, (int)g_gui_state);
        EXPECT_TRUE(g_gui_active == NULL);
    }
}

UTEST(dispatch, INH_2_neighbours_to_the_editor)
{
    static const int16_t keys[] = {0x0C, 0x0E, 0x1A, 0x1C};
    for (size_t i = 0; i < NSYM(keys); i++) {
        T();
        in_make("ABC");
        in->state = 0;
        g_gui_state = 1;
        g_gui_active = in;
        ev_key(keys[i]);
        EXPECT_EQ(0, (int)gui_input_handle(in, &res, &ev));
        RES_IS(60, 0);
        EXPECT_EQ(2, (int)in->state);
        EXPECT_EQ(1, (int)g_gui_state);
        EXPECT_TRUE(g_gui_active == in);
        BUF_IS('A', 'B', 'C', 0, 0x99);
    }
}

UTEST(dispatch, INH_3_key_edits)
{
    T();
    in_make("ABC");
    ev_key('x');
    EXPECT_EQ(0, (int)gui_input_handle(in, &res, &ev));
    RES_IS(60, 0);
    BUF_IS('A', 'x', 'B', 'C', 0, 0x99);
    EXPECT_TRUE(at_ns(R1));
    plain_save();
    // Under a shown cursor: erased before the redraw, drawn again after it.
    T();
    in_make("ABC");
    cursor_on(30, 33);
    ev_key('x');
    EXPECT_EQ(0, (int)gui_input_handle(in, &res, &ev));
    EXPECT_TRUE(cursor_over_plain());
}

UTEST(dispatch, INH_4_not_a_key)
{
    T();
    in_make("ABC");
    ev_press(30, 35);
    EXPECT_EQ(0, (int)gui_input_handle(in, &res, &ev));
    RES_IS(60, 0);
    EXPECT_EQ(2, (int)in->state);
    EXPECT_EQ(1, (int)inr->cursor);
    BUF_IS('A', 'B', 'C', 0, 0x99);
    EXPECT_TRUE(at_ns(0));
}

// --------------------------------------------------------------------------------- list keys

// One key to LS (plain) at top, current; the result.
static int16_t ls_key(int16_t code, int16_t top, int16_t cur)
{
    lsr->top = top;
    lsr->current = cur;
    marks_clear();
    ev_key(code);
    return gui_list_handle(ls, &res, &ev);
}

UTEST(dispatch, LSH_K1_up)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_key(-0x48, 0, 0));
    LS_AT(0, 0);
    EXPECT_EQ(0, pending());
    EXPECT_TRUE(at_ns(0));
    EXPECT_EQ(0, (int)ls_key(-0x48, 2, 3));
    LS_AT(2, 2);
    EXPECT_TRUE(bar_on_current());
    EXPECT_EQ(0, (int)ls_key(-0x48, 2, 2));
    LS_AT(1, 1);
    EXPECT_TRUE(bar_on_current());
    RES_IS(40, 0);
}

UTEST(dispatch, LSH_K2_down)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_key(-0x50, 2, 4));
    LS_AT(5, 2);
    EXPECT_TRUE(bar_on_current());
    EXPECT_EQ(0, (int)ls_key(-0x50, 2, 5));
    LS_AT(6, 3);
    EXPECT_TRUE(bar_on_current());
    EXPECT_EQ(0, (int)ls_key(-0x50, 6, 9));
    LS_AT(9, 6);
}

UTEST(dispatch, LSH_K3_page_down)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_key(-0x51, 2, 3));
    LS_AT(7, 6);
    EXPECT_TRUE(bar_on_current());
    EXPECT_EQ(0, (int)ls_key(-0x51, 3, 5));
    LS_AT(9, 7);
    EXPECT_EQ(0, (int)ls_key(-0x51, 3, 6));
    LS_AT(9, 6);
    EXPECT_TRUE(bar_on_current());
}

UTEST(dispatch, LSH_K4_end)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_key(-0x4F, 2, 3));
    LS_AT(9, 6);
    lsr->count = 4;
    EXPECT_EQ(0, (int)ls_key(-0x4F, 2, 3));
    LS_AT(3, 0);
    lsr->count = 5;
    EXPECT_EQ(0, (int)ls_key(-0x4F, 2, 3));
    LS_AT(4, 1);
}

UTEST(dispatch, LSH_K5_page_up)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_key(-0x49, 5, 6));
    LS_AT(2, 1);
    EXPECT_EQ(0, (int)ls_key(-0x49, 4, 6));
    LS_AT(2, 0);
    EXPECT_EQ(0, (int)ls_key(-0x49, 3, 6));
    LS_AT(0, 0);
}

UTEST(dispatch, LSH_K6_home)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_key(-0x47, 4, 5));
    LS_AT(0, 0);
}

UTEST(dispatch, LSH_K7_table_gap_and_ends)
{
    static const int16_t keys[] = {-0x4E, -0x4D, -0x4C, -0x4B, -0x4A, -0x52, -0x46};
    for (size_t i = 0; i < NSYM(keys); i++) {
        T();
        ls_make(false);
        EXPECT_EQ(0, (int)ls_key(keys[i], 2, 3));
        LS_AT(3, 2);
        EXPECT_EQ(0, pending());
        EXPECT_EQ(0x7777, (int)marks[0]);
        RES_IS(40, 0);
    }
}

UTEST(dispatch, LSH_K8_enter)
{
    T();
    ls_make(false);
    g_gui_state = 1;
    EXPECT_EQ(1, (int)ls_key(0x0D, 2, 3));
    RES_IS(40, 1);
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_EQ(3, (int)marks[0]);
    T();
    ls_make(true);
    g_gui_state = 1;
    EXPECT_EQ(1, (int)ls_key(0x0D, 2, 3));
    RES_IS(40, 1);
    EXPECT_EQ(1, (int)g_gui_state);
    EXPECT_EQ(-1, (int)marks[0]);
    EXPECT_EQ(5, (int)marks[1]);
}

UTEST(dispatch, LSH_K9_space)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_key(0x20, 2, 3));
    LS_AT(4, 2);
    EXPECT_EQ(0x7777, (int)marks[0]);
    T();
    ls_make(true);
    EXPECT_EQ(1, (int)ls_key(0x20, 2, 3));
    EXPECT_EQ(1, (int)marks[3]);
    LS_AT(4, 2);
    EXPECT_EQ(1, (int)ls_key(0x20, 2, 4));
    EXPECT_EQ(0, (int)marks[4]);
    LS_AT(5, 2);
    T();
    ls_make(true);
    EXPECT_EQ(1, (int)ls_key(0x20, 6, 9));
    EXPECT_EQ(1, (int)marks[9]);
    LS_AT(9, 6);
    EXPECT_EQ(5, (int)marks[1]);
    // The mark's redraw alone (the last item cannot move down): item 9 in the marked colours.
    EXPECT_TRUE(bar_on_current());
    // Item 0's mark.
    T();
    ls_make(true);
    EXPECT_EQ(1, (int)ls_key(0x20, 0, 0));
    EXPECT_EQ(1, (int)marks[0]);
    LS_AT(1, 0);
}

UTEST(dispatch, LSH_K10_neighbours)
{
    static const int16_t keys[] = {0x1F, 0x21, 0x0C, 0x0E};
    for (size_t i = 0; i < NSYM(keys); i++) {
        T();
        ls_make(true);
        EXPECT_EQ(0, (int)ls_key(keys[i], 2, 3));
        LS_AT(3, 2);
        EXPECT_EQ(0, pending());
        EXPECT_EQ(0, (int)marks[3]);
        EXPECT_EQ(0, (int)marks[0]);
        RES_IS(40, 0);
    }
}

UTEST(dispatch, LSH_K16_toggle_below_0)
{
    T();
    ls_make(true);
    static const int16_t before[10] = {0, 5, 0, 0, 7, 0, 0, 0, 0, 0};
    EXPECT_EQ(1, (int)ls_key(0x20, 0, -1));
    EXPECT_EQ(0, memcmp(marks, before, sizeof before));
    EXPECT_EQ(0x7777, (int)marks_guard[0]);
    LS_AT(0, 0);
}

UTEST(dispatch, LSH_K17_row_height_0)
{
    T();
    ls_make(false);
    lsr->row_height = 0;
    EXPECT_EQ(0, (int)ls_key(-0x51, 2, 3));
    LS_AT(3, 2);
    EXPECT_EQ(0, (int)ls_key(-0x4F, 2, 3));
    LS_AT(9, 10);
    EXPECT_EQ(0, (int)ls_key(-0x49, 2, 3));
    LS_AT(3, 2);
}

// [DR-1.0.1 #189] CP_189 LSH-K18, GD PD-73 (TA-1.0.1.3 §4.9): PgUp (page 4) on LS with top above
// current. Top 6, current 3: the page fits above top but not above current, so Home (current 0,
// top 0, the bar on row 0); top 6, current 4 and top 7, current 5: a page from both (current
// stays 2 before top, as the original). One redraw each (one present from time 0: R1). The whole
// run twice, the pictures alike (AC-31).
UTEST(dispatch, LSH_K18_page_up_top_above_current)
{
    static const int16_t at[3][2] = {{6, 3}, {6, 4}, {7, 5}};
    static const int16_t want[3][2] = {{0, 0}, {0, 2}, {1, 3}};
    static uint8_t pics[3][80 * 60];
    for (int run = 0; run < 2; run++) {
        for (int i = 0; i < 3; i++) {
            T();
            ls_make(false);
            EXPECT_EQ(0, (int)ls_key(-0x49, at[i][0], at[i][1]));
            LS_AT(want[i][0], want[i][1]);
            RES_IS(40, 0);
            EXPECT_EQ(0x7777, (int)marks[0]);
            if (i == 0) {
                // The other two leave current out of view, 2 before top.
                EXPECT_TRUE(bar_on_current());
            }
            EXPECT_TRUE(at_ns(R1));
            EXPECT_FALSE(all_prefill());
            if (run == 0) {
                memcpy(pics[i], g_drawbuf_current->bits, sizeof pics[i]);
            } else {
                EXPECT_EQ(0, memcmp(pics[i], g_drawbuf_current->bits, sizeof pics[i]));
            }
        }
    }
}

UTEST(dispatch, LSH_E1_empty)
{
    T();
    ls_make(false);
    lsr->count = 0;
    g_gui_state = 1;
    ev_key(0x0D);
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    RES_IS(40, 1);
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_EQ(0x7777, (int)marks[0]);
    g_gui_state = 1;
    ev_key(-0x50);
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    RES_IS(40, 0);
    EXPECT_EQ(0, (int)g_gui_state);
    LS_AT(3, 2);
    g_gui_state = 1;
    ev_press(20, 27);
    ev.code = 0x0D;
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    RES_IS(40, 1);
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(at_ns(0));
}

// ------------------------------------------------------------------------------- list mouse

// M1's double click: press (20, 27), release 100 (20, 27), press 150, release 200 at (lx, ly).
static void m1(int16_t lx, int16_t ly)
{
    ev_press(20, 27);
    push(100 * MS, h_release(20, 27));
    push(150 * MS, h_press(20, 27));
    push(200 * MS, h_release(lx, ly));
}

UTEST(dispatch, LSH_M1_double_plain)
{
    T();
    ls_make(false);
    m1(20, 35);
    EXPECT_EQ(1, (int)gui_list_handle(ls, &res, &ev));
    LS_AT(5, 2);
    EXPECT_EQ(5, (int)marks[0]);
    RES_IS(40, 1);
    EXPECT_TRUE(bar_on_current());
}

UTEST(dispatch, LSH_M2_double_markable)
{
    T();
    ls_make(true);
    m1(20, 35);
    EXPECT_EQ(1, (int)gui_list_handle(ls, &res, &ev));
    EXPECT_EQ(1, (int)marks[5]);
    EXPECT_EQ(0, (int)marks[0]);
    EXPECT_EQ(5, (int)lsr->current);
    RES_IS(40, 0);
}

UTEST(dispatch, LSH_M3_double_row_vs_count)
{
    T();
    ls_make(false);
    lsr->count = 5;
    m1(20, 35);
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    LS_AT(3, 2);
    EXPECT_EQ(0x7777, (int)marks[0]);
    RES_IS(40, 0);
    T();
    ls_make(false);
    lsr->count = 6;
    m1(20, 35);
    EXPECT_EQ(1, (int)gui_list_handle(ls, &res, &ev));
    EXPECT_EQ(5, (int)lsr->current);
}

// [DR-1.0.1 #189] CP_189 LSH-M4, rewritten to GD PD-72 (TA-1.0.1.3 §4.9): a double click whose
// last release lies off the list (x 75; the list ends at 70) is no click, on the plain and the
// markable list: 0, res {40, 0}, current, top, the marks and g_gui_state as they were, nothing
// drawn or marked, the call ending when classify does (200 ms: the last release taken on its
// tick, no present). The whole run twice, alike (AC-31).
UTEST(dispatch, LSH_M4_double_off_the_list)
{
    static const int16_t before[10] = {0, 5, 0, 0, 7, 0, 0, 0, 0, 0};
    for (int run = 0; run < 2; run++) {
        T();
        ls_make(false);
        g_gui_state = 1;
        m1(75, 35);
        EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
        RES_IS(40, 0);
        LS_AT(3, 2);
        EXPECT_EQ(0x7777, (int)marks[0]);
        EXPECT_EQ(1, (int)g_gui_state);
        EXPECT_EQ(0, pending());
        EXPECT_TRUE(all_prefill());
        EXPECT_TRUE(at_ns(200 * MS));
        T();
        ls_make(true);
        g_gui_state = 1;
        m1(75, 35);
        EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
        RES_IS(40, 0);
        LS_AT(3, 2);
        EXPECT_EQ(0, memcmp(marks, before, sizeof before));
        EXPECT_EQ(0x7777, (int)marks_guard[0]);
        EXPECT_EQ(1, (int)g_gui_state);
        EXPECT_EQ(0, pending());
        EXPECT_TRUE(all_prefill());
        EXPECT_TRUE(at_ns(200 * MS));
    }
}

// [DR-1.0.1 #189] CP_189 LSH-M10, both sides of PD-72's guard: the list's last column x 70
// (gui_holds takes x + w) chooses row 5; x 71 is off the list and chooses nothing; row 0 at top 0
// is chosen (the guard tests -1, not row 0).
UTEST(dispatch, LSH_M10_double_guard_sides)
{
    T();
    ls_make(false);
    m1(70, 35);
    EXPECT_EQ(1, (int)gui_list_handle(ls, &res, &ev));
    RES_IS(40, 1);
    EXPECT_EQ(5, (int)lsr->current);
    EXPECT_EQ(5, (int)marks[0]);
    EXPECT_TRUE(bar_on_current());
    T();
    ls_make(false);
    m1(71, 35);
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    RES_IS(40, 0);
    EXPECT_EQ(3, (int)lsr->current);
    EXPECT_EQ(0x7777, (int)marks[0]);
    EXPECT_TRUE(all_prefill());
    T();
    ls_make(false);
    lsr->top = 0;
    m1(20, 11);
    EXPECT_EQ(1, (int)gui_list_handle(ls, &res, &ev));
    RES_IS(40, 1);
    EXPECT_EQ(0, (int)lsr->current);
    EXPECT_EQ(0, (int)marks[0]);
    EXPECT_TRUE(bar_on_current());
}

UTEST(dispatch, LSH_M5_click)
{
    T();
    ls_make(false);
    ev_press(20, 27);
    push(100 * MS, h_release(20, 35));
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    EXPECT_EQ(5, (int)lsr->current);
    EXPECT_EQ(0x7777, (int)marks[0]);
    RES_IS(40, 0);
    // classify returns at 280 ms; the redraw's present waits to the next retrace.
    EXPECT_TRUE(at_ns(R20));
}

UTEST(dispatch, LSH_M6_click_final_mouse)
{
    T();
    ls_make(false);
    ev_press(20, 27);
    push(100 * MS, h_release(20, 35));
    push(200 * MS, h_move(20, 11));
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    EXPECT_EQ(2, (int)lsr->current);
}

UTEST(dispatch, LSH_M7_click_row_vs_count)
{
    T();
    ls_make(false);
    lsr->count = 5;
    ev_press(20, 27);
    push(100 * MS, h_release(20, 35));
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    LS_AT(3, 2);
    EXPECT_TRUE(at_ns(280 * MS));
    T();
    ls_make(false);
    lsr->count = 6;
    ev_press(20, 27);
    push(100 * MS, h_release(20, 35));
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    EXPECT_EQ(5, (int)lsr->current);
}

UTEST(dispatch, LSH_M8_click_off_the_list)
{
    T();
    ls_make(false);
    ev_press(20, 27);
    push(100 * MS, h_release(75, 35));
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    LS_AT(3, 2);
    EXPECT_TRUE(at_ns(280 * MS));
}

UTEST(dispatch, LSH_M9_other_types)
{
    static const int16_t types[] = {2, 5};
    for (size_t i = 0; i < NSYM(types); i++) {
        T();
        ls_make(false);
        ev_at(types[i], 20, 27);
        EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
        RES_IS(40, 0);
        LS_AT(3, 2);
        EXPECT_TRUE(at_ns(0));
    }
}

// ------------------------------------------------------------------------------- list hold

// A held press at (x, y) on LS at top, current, released at the time given.
static int16_t ls_hold(int16_t x, int16_t y, int16_t top, int16_t cur, uint64_t release)
{
    lsr->top = top;
    lsr->current = cur;
    ev_press(x, y);
    push(release, h_release(x, y));
    return gui_list_handle(ls, &res, &ev);
}

UTEST(dispatch, LSH_H1_up)
{
    static const uint64_t at[] = {330 * MS, 330 * MS + 1, 550 * MS};
    static const int16_t cur[] = {5, 4, 3};
    static const int16_t top[] = {4, 4, 3};
    static const uint64_t end[] = {330 * MS, 440 * MS, 550 * MS};
    for (size_t i = 0; i < NSYM(at); i++) {
        T();
        ls_make(false);
        EXPECT_EQ(0, (int)ls_hold(20, 11, 4, 6, at[i]));
        LS_AT(cur[i], top[i]);
        EXPECT_TRUE(at_ns(end[i]));
    }
}

UTEST(dispatch, LSH_H2_up_at_0)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_hold(20, 11, 0, 1, 550 * MS));
    LS_AT(0, 0);
    EXPECT_TRUE(at_ns(550 * MS));
}

UTEST(dispatch, LSH_H3_down)
{
    static const uint64_t at[] = {330 * MS, 330 * MS + 1, 550 * MS};
    static const int16_t cur[] = {5, 6, 7};
    static const int16_t top[] = {2, 3, 4};
    for (size_t i = 0; i < NSYM(at); i++) {
        T();
        ls_make(false);
        EXPECT_EQ(0, (int)ls_hold(20, 35, 2, 4, at[i]));
        LS_AT(cur[i], top[i]);
    }
}

UTEST(dispatch, LSH_H4_down_at_the_end)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_hold(20, 35, 6, 8, 550 * MS));
    LS_AT(9, 6);
}

UTEST(dispatch, LSH_H5_middle)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_hold(20, 19, 2, 3, 550 * MS));
    LS_AT(3, 2);
    EXPECT_TRUE(at_ns(220 * MS));
}

UTEST(dispatch, LSH_H6_page_from_h)
{
    T();
    ls_make(false);
    ls->h = 31;
    EXPECT_EQ(0, (int)ls_hold(20, 27, 2, 3, 330 * MS));
    LS_AT(4, 2);
    T();
    ls_make(false);
    ls->h = 33;
    EXPECT_EQ(0, (int)ls_hold(20, 27, 2, 3, 330 * MS));
    LS_AT(3, 2);
    EXPECT_TRUE(at_ns(220 * MS));
}

UTEST(dispatch, LSH_H7_off_the_list)
{
    T();
    ls_make(false);
    EXPECT_EQ(0, (int)ls_hold(75, 11, 2, 3, 550 * MS));
    LS_AT(3, 2);
    EXPECT_TRUE(at_ns(220 * MS));
}

// --------------------------------------------------------------------------------- classify

UTEST(dispatch, CLS_1_no_event)
{
    T();
    g_mouse_x = 33;
    g_mouse_y = 44;
    ev.type = 7;
    EXPECT_EQ(1, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(220 * MS));
    EXPECT_EQ(0, (int)ev.type);
    EXPECT_EQ(33, (int)ev.x);
    EXPECT_EQ(44, (int)ev.y);
}

UTEST(dispatch, CLS_2_last_pass_of_loop_1)
{
    T();
    push(220 * MS, h_release(1, 1));
    EXPECT_EQ(2, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(440 * MS));
    T();
    push(220 * MS + 1, h_release(1, 1));
    EXPECT_EQ(1, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(220 * MS));
    EXPECT_TRUE(queued_type(2));
}

UTEST(dispatch, CLS_3_start_tick_at_entry)
{
    T();
    host_advance_to_ns(50 * MS);
    EXPECT_EQ(1, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(220 * MS));
    T();
    host_advance_to_ns(60 * MS);
    EXPECT_EQ(1, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(280 * MS));
}

UTEST(dispatch, CLS_4_loop_2_from_its_tick)
{
    T();
    push(100 * MS, h_release(1, 1));
    EXPECT_EQ(2, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(280 * MS));
}

UTEST(dispatch, CLS_5_last_pass_of_loop_2)
{
    T();
    push(100 * MS, h_release(1, 1));
    push(280 * MS, h_press(1, 1));
    EXPECT_EQ(2, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(500 * MS));
    T();
    push(100 * MS, h_release(1, 1));
    push(280 * MS + 1, h_press(1, 1));
    EXPECT_EQ(2, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(280 * MS));
    EXPECT_TRUE(queued_type(3));
}

UTEST(dispatch, CLS_6_last_pass_of_loop_3)
{
    T();
    push(100 * MS, h_release(1, 1));
    push(150 * MS, h_press(1, 1));
    push(330 * MS, h_release(1, 1));
    EXPECT_EQ(3, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(330 * MS));
    T();
    push(100 * MS, h_release(1, 1));
    push(150 * MS, h_press(1, 1));
    push(330 * MS + 1, h_release(1, 1));
    EXPECT_EQ(2, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(330 * MS));
    EXPECT_TRUE(queued_type(2));
}

UTEST(dispatch, CLS_7_only_a_left_release)
{
    T();
    push(50 * MS, h_press(1, 1));
    EXPECT_EQ(1, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(220 * MS));
    T();
    push(50 * MS, h_button(1, true, 1, 1));
    push(60 * MS, h_button(1, false, 1, 1));
    EXPECT_EQ(1, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(220 * MS));
}

UTEST(dispatch, CLS_8_release_is_not_a_press)
{
    T();
    push(100 * MS, h_release(1, 1));
    push(150 * MS, h_release(1, 1));
    EXPECT_EQ(2, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(280 * MS));
}

UTEST(dispatch, CLS_9_first_passes_at_once)
{
    T();
    push_now(h_release(1, 1));
    push_now(h_press(1, 1));
    push_now(h_release(1, 1));
    EXPECT_EQ(3, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(0));
}

UTEST(dispatch, CLS_J1_test_on_the_before_read)
{
    T();
    push_jump(210 * MS, h_move(1, 1), 230 * MS);
    push(240 * MS, h_release(1, 1));
    EXPECT_EQ(2, (int)gui_click_classify(&ev));
}

UTEST(dispatch, CLS_J2_loop_2_starts_at_the_after_read)
{
    T();
    push_jump(100 * MS, h_release(1, 1), 170 * MS);
    push(300 * MS, h_press(1, 1));
    push(310 * MS, h_release(1, 1));
    EXPECT_EQ(3, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(310 * MS));
    T();
    push(100 * MS, h_release(1, 1));
    push(300 * MS, h_press(1, 1));
    push(310 * MS, h_release(1, 1));
    EXPECT_EQ(2, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(280 * MS));
}

UTEST(dispatch, CLS_J3_loop_3_starts_at_the_after_read)
{
    T();
    push(100 * MS, h_release(1, 1));
    push_jump(150 * MS, h_press(1, 1), 250 * MS);
    push(400 * MS, h_release(1, 1));
    EXPECT_EQ(3, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(400 * MS));
    T();
    push(100 * MS, h_release(1, 1));
    push(150 * MS, h_press(1, 1));
    push(400 * MS, h_release(1, 1));
    EXPECT_EQ(2, (int)gui_click_classify(&ev));
    EXPECT_TRUE(at_ns(330 * MS));
}

// ---------------------------------------------------------------------------------- the drag

// DRG's start: SL, the mouse at (x, 48), state 2, SL active.
static void drg(int16_t x)
{
    sl_make();
    g_mouse_x = x;
    g_mouse_y = 48;
    g_gui_state = 2;
    g_gui_active = sl;
    ev_at(0, x, 48);
}

UTEST(dispatch, DRG_1_window_3_ticks)
{
    T();
    drg(35);
    // Unused state and flag bits stay: the drag ORs and masks single bits.
    sl->state = 0x10;
    sl->flags = 0x10;
    EXPECT_EQ(6, (int)gui_slider_drag(sl, &ev));
    EXPECT_TRUE(at_ns(R12));
    EXPECT_EQ(0x11, (int)sl->state);
    KNOB_IS(19, 29);
    EXPECT_EQ(0x10, (int)sl->flags);
    EXPECT_EQ(2, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == sl);
    // The old knob erased, the last pass's knob drawn.
    EXPECT_EQ(0x44, px(24, 48));
    EXPECT_EQ(0x22, px(34, 48));
}

UTEST(dispatch, DRG_7_vertical_takes_the_mouse_y)
{
    T();
    sv_make();
    g_mouse_x = 12;
    g_mouse_y = 25;
    g_gui_state = 2;
    g_gui_active = sl;
    ev_at(0, 12, 25);
    EXPECT_EQ(6, (int)gui_slider_drag(sl, &ev));
    KNOB_IS(14, 24);
}

UTEST(dispatch, DRG_2_release_on_the_last_pass)
{
    T();
    drg(35);
    sl->state = 0x11;
    push(R12, h_release(35, 48));
    EXPECT_EQ(0, (int)gui_slider_drag(sl, &ev));
    EXPECT_TRUE(at_ns(R12));
    EXPECT_EQ(0x10, (int)sl->state);
    EXPECT_EQ(0, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == NULL);
}

UTEST(dispatch, DRG_3_release_after_the_window)
{
    T();
    drg(35);
    push(R12 + 1, h_release(35, 48));
    EXPECT_EQ(6, (int)gui_slider_drag(sl, &ev));
    EXPECT_TRUE(at_ns(R12));
    EXPECT_TRUE(queued_type(2));
}

UTEST(dispatch, DRG_4_only_a_left_release)
{
    T();
    drg(35);
    push(R2, h_press(35, 48));
    push(R3, h_button(1, false, 35, 48));
    EXPECT_EQ(6, (int)gui_slider_drag(sl, &ev));
    EXPECT_TRUE(at_ns(R12));
}

UTEST(dispatch, DRG_5_earlier_pass)
{
    T();
    drg(35);
    push(R5, h_release(35, 48));
    EXPECT_EQ(0, (int)gui_slider_drag(sl, &ev));
    EXPECT_TRUE(at_ns(R5));
}

UTEST(dispatch, DRG_6_later_pass_mouse)
{
    T();
    drg(35);
    push(R2, h_move(45, 48));
    EXPECT_EQ(6, (int)gui_slider_drag(sl, &ev));
    KNOB_IS(29, 39);
}

// ------------------------------------------------------------------------- slider hit and knob

UTEST(dispatch, HIT_1_each_edge)
{
    static const int16_t xs[] = {9, 10, 21, 22, 31, 32, 60, 61};
    static const int want[] = {0, 1, 1, 2, 2, 3, 3, 0};
    T();
    sl_make();
    for (size_t i = 0; i < NSYM(xs); i++) {
        ev_at(3, xs[i], 48);
        EXPECT_EQ(want[i], (int)gui_slider_hit(sl, &ev));
    }
}

UTEST(dispatch, HIT_2_across)
{
    static const int16_t ys[] = {44, 45, 53, 54};
    static const int want[] = {0, 2, 2, 0};
    T();
    sl_make();
    for (size_t i = 0; i < NSYM(ys); i++) {
        ev_at(3, 25, ys[i]);
        EXPECT_EQ(want[i], (int)gui_slider_hit(sl, &ev));
    }
}

UTEST(dispatch, HIT_3_pos_in_both)
{
    static const int16_t xs[] = {109, 110, 122, 160, 161};
    static const int want[] = {0, 1, 2, 3, 0};
    TP();
    sl_make();
    for (size_t i = 0; i < NSYM(xs); i++) {
        ev_at(3, xs[i], 98);
        EXPECT_EQ(want[i], (int)gui_slider_hit(sl, &ev));
    }
}

UTEST(dispatch, HIT_4_vertical)
{
    static const int16_t ys[] = {16, 17, 26, 27, 45, 46};
    static const int want[] = {1, 2, 2, 3, 3, 0};
    T();
    sv_make();
    for (size_t i = 0; i < NSYM(ys); i++) {
        ev_at(3, 12, ys[i]);
        EXPECT_EQ(want[i], (int)gui_slider_hit(sl, &ev));
    }
}

// The knob from (a, b) after gui_slider_knob_to at (x, y).
static void kto(int16_t a, int16_t b, int16_t x, int16_t y)
{
    slr->knob_start = a;
    slr->knob_end = b;
    ev_at(3, x, y);
    gui_slider_knob_to(sl, &ev);
}

UTEST(dispatch, KTO_1_even_odd)
{
    T();
    sl_make();
    kto(10, 20, 30, 48);
    KNOB_IS(14, 24);
    kto(10, 21, 30, 48);
    KNOB_IS(14, 25);
}

UTEST(dispatch, KTO_2_clamp_at_min)
{
    T();
    sl_make();
    kto(10, 20, 12, 48);
    KNOB_IS(0, 10);
    kto(10, 20, 16, 48);
    KNOB_IS(0, 10);
    // One pixel right of the clamp: the knob is not clamped.
    kto(10, 20, 17, 48);
    KNOB_IS(1, 11);
}

UTEST(dispatch, KTO_3_clamp_at_max)
{
    T();
    sl_make();
    kto(10, 20, 56, 48);
    KNOB_IS(38, 48);
    kto(10, 20, 54, 48);
    KNOB_IS(38, 48);
    kto(10, 20, 53, 48);
    KNOB_IS(37, 47);
}

UTEST(dispatch, KTO_4_both_clamps)
{
    T();
    sl_make();
    kto(0, 60, 30, 48);
    KNOB_IS(-12, 48);
}

UTEST(dispatch, KTO_5_negative_length)
{
    T();
    sl_make();
    kto(20, 10, 30, 48);
    KNOB_IS(24, 14);
    kto(21, 10, 30, 48);
    KNOB_IS(25, 14);
}

UTEST(dispatch, KTO_6_no_pos)
{
    TP();
    sl_make();
    kto(10, 20, 130, 98);
    KNOB_IS(38, 48);
}

UTEST(dispatch, KTO_7_vertical)
{
    T();
    sv_make();
    kto(10, 20, 99, 25);
    KNOB_IS(14, 24);
    EXPECT_EQ(0, pending());
}

// ---------------------------------------------------------------------------------- list row

UTEST(dispatch, ROW_1_each_edge)
{
    static const int16_t xs[] = {9, 10, 70, 71};
    static const int want[] = {-1, 3, 3, -1};
    T();
    ls_make(false);
    for (size_t i = 0; i < NSYM(xs); i++) {
        ev_at(3, xs[i], 20);
        EXPECT_EQ(want[i], (int)gui_list_row_at(&ev, ls));
    }
}

UTEST(dispatch, ROW_2_row_edges)
{
    static const int16_t ys[] = {9, 10, 17, 18, 41, 42, 43};
    static const int want[] = {-1, 2, 2, 3, 5, 6, -1};
    T();
    ls_make(false);
    for (size_t i = 0; i < NSYM(ys); i++) {
        ev_at(3, 20, ys[i]);
        EXPECT_EQ(want[i], (int)gui_list_row_at(&ev, ls));
    }
}

UTEST(dispatch, ROW_3_pos)
{
    static const int16_t ys[] = {59, 60, 92, 93};
    static const int want[] = {-1, 2, 6, -1};
    TP();
    ls_make(false);
    for (size_t i = 0; i < NSYM(ys); i++) {
        ev_at(3, 120, ys[i]);
        EXPECT_EQ(want[i], (int)gui_list_row_at(&ev, ls));
    }
}

UTEST(dispatch, ROW_6_row_height_0)
{
    T();
    ls_make(false);
    lsr->row_height = 0;
    ev_at(3, 20, 20);
    EXPECT_EQ(-1, (int)gui_list_row_at(&ev, ls));
}

// ---------------------------------------------------------------------------- scale and sync

static GUI_SCALE scale;

// SCI's start: max, page 7, the scale {55h, 66h, 77h}, the knob 33-44.
static void sci(int16_t max)
{
    sl_make();
    slr->max = max;
    slr->knob_start = 33;
    slr->knob_end = 44;
    scale.multiply = 0x55;
    scale.factor = 0x66;
    scale.coarse = 0x77;
    scale.page = 7;
}

#define SCALE_IS(m, f, c)                                                                          \
    do {                                                                                           \
        EXPECT_EQ((int)(m), (int)scale.multiply);                                                  \
        EXPECT_EQ((int)(f), (int)scale.factor);                                                    \
        EXPECT_EQ((int)(c), (int)scale.coarse);                                                    \
    } while (0)

UTEST(dispatch, SCI_1_no_items)
{
    T();
    sci(100);
    gui_slider_scale_init(&scale, 0, slr);
    SCALE_IS(1, 1, 0);
    KNOB_IS(0, 99);
}

UTEST(dispatch, SCI_2_up_to_a_tenth)
{
    T();
    sci(100);
    gui_slider_scale_init(&scale, 10, slr);
    SCALE_IS(1, 10, 0);
    KNOB_IS(0, 10);
    sci(105);
    gui_slider_scale_init(&scale, 10, slr);
    SCALE_IS(1, 10, 0);
    KNOB_IS(0, 10);
    sci(105);
    gui_slider_scale_init(&scale, 11, slr);
    SCALE_IS(1, 9, 0);
    KNOB_IS(0, 10);
    // At count == max / 10 the knob is the factor long, not 10.
    sci(19);
    gui_slider_scale_init(&scale, 1, slr);
    SCALE_IS(1, 19, 0);
    KNOB_IS(0, 19);
}

UTEST(dispatch, SCI_3_up_to_max)
{
    T();
    sci(100);
    gui_slider_scale_init(&scale, 100, slr);
    SCALE_IS(1, 1, 0);
    KNOB_IS(0, 10);
    sci(100);
    gui_slider_scale_init(&scale, 101, slr);
    SCALE_IS(0, 1, 0);
    KNOB_IS(0, 10);
}

UTEST(dispatch, SCI_4_factor_vs_page)
{
    T();
    sci(100);
    gui_slider_scale_init(&scale, 700, slr);
    SCALE_IS(0, 7, 0);
    sci(100);
    gui_slider_scale_init(&scale, 800, slr);
    SCALE_IS(0x55, 1, 1);
    KNOB_IS(0, 10);
}

UTEST(dispatch, SCI_5_byte_factor)
{
    T();
    sci(100);
    gui_slider_scale_init(&scale, 25600, slr);
    SCALE_IS(0, 1, 0);
    sci(100);
    gui_slider_scale_init(&scale, 25500, slr);
    SCALE_IS(0x55, 36, 1);
}

UTEST(dispatch, SCI_6_byte_and_no_division)
{
    T();
    sci(300);
    gui_slider_scale_init(&scale, 1, slr);
    EXPECT_EQ(44, (int)scale.factor);
    KNOB_IS(0, 44);
    sci(0);
    gui_slider_scale_init(&scale, 0, slr);
    KNOB_IS(0, -1);
    sci(100);
    scale.page = 0;
    gui_slider_scale_init(&scale, 11, slr);
    EXPECT_EQ(9, (int)scale.factor);
}

// SYN's start: SL, LS with current, the scale. [DR-1.0.1 #275] current a 32-bit row.
static void syn(uint8_t multiply, uint8_t factor, int32_t current)
{
    sl_make();
    ls_make(false);
    lsr->current = current;
    scale.multiply = multiply;
    scale.factor = factor;
    scale.coarse = 0;
    scale.page = 7;
    marks_clear();
}

UTEST(dispatch, SYN_1_product)
{
    T();
    syn(1, 3, 5);
    sl->flags = 0x10;
    gui_slider_sync(&scale, sl, ls);
    KNOB_IS(15, 25);
    static const RECT want[] = {{20, 45, 30, 52}, {25, 45, 35, 52}};
    EXPECT_TRUE(marks_are(want, 2));
    // The erase is ORed in and cleared by the draw; the old knob in the slider's colour.
    EXPECT_EQ(0x10, (int)sl->flags);
    EXPECT_EQ(0x44, px(22, 48));
    EXPECT_EQ(0x22, px(30, 48));
}

UTEST(dispatch, SYN_2_quotient)
{
    T();
    syn(0, 3, 10);
    gui_slider_sync(&scale, sl, ls);
    KNOB_IS(3, 13);
}

UTEST(dispatch, SYN_3_clamp_at_max)
{
    T();
    syn(1, 1, 39);
    gui_slider_sync(&scale, sl, ls);
    KNOB_IS(38, 48);
    syn(1, 1, 38);
    gui_slider_sync(&scale, sl, ls);
    KNOB_IS(38, 48);
    syn(1, 1, 37);
    gui_slider_sync(&scale, sl, ls);
    KNOB_IS(37, 47);
}

UTEST(dispatch, SYN_4_sixteen_bits)
{
    T();
    syn(1, 3, -1);
    gui_slider_sync(&scale, sl, ls);
    KNOB_IS(-3, 7);
    // [DR-1.0.1 #275] CP_275 R-1: 20,000 x 2 at full width (TA-1.0.1.3 §4.9, amended; TA-1.0.1.9
    // AD-13) is 40,000, clamped at max 48; the original's 16-bit product wrapped to -25,536.
    syn(1, 2, 20000);
    gui_slider_sync(&scale, sl, ls);
    KNOB_IS(38, 48);
    syn(1, 0, 5);
    gui_slider_sync(&scale, sl, ls);
    KNOB_IS(0, 10);
}

// SCL's start: page 3, multiply, factor 2; the list count 40, h 32, rh 8 at cur, top; the knob.
static void scl(uint8_t multiply, int16_t a, int16_t b, int16_t cur, int16_t top)
{
    sl_make();
    slr->knob_start = a;
    slr->knob_end = b;
    ls_items(false, 40);
    lsr->count = 40;
    lsr->current = cur;
    lsr->top = top;
    scale.multiply = multiply;
    scale.factor = 2;
    scale.coarse = 0;
    scale.page = 3;
}

UTEST(dispatch, SCL_1_home)
{
    T();
    scl(1, 0, 10, 10, 8);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(0, 0);
    // One Home: the handler's present and the scroll's.
    EXPECT_TRUE(at_ns(R2));
    // Home, not the moves the knob's item would make (PgUp from top 4 stops at item 1).
    T();
    scl(1, 0, 10, 5, 4);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(0, 0);
    T();
    scl(1, 1, 11, 10, 8);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(0, 0);
    // One present by the handler's redraw and one by the scroll per event: three events.
    EXPECT_TRUE(at_ns(R6));
}

UTEST(dispatch, SCL_2_end)
{
    T();
    scl(1, 38, 48, 10, 8);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(39, 36);
    EXPECT_TRUE(at_ns(R2));
    T();
    scl(1, 37, 47, 10, 8);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(26, 24);
}

UTEST(dispatch, SCL_3_each_side_of_the_middle)
{
    T();
    scl(1, 13, 23, 10, 8);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(6, 4);
    T();
    scl(1, 14, 24, 10, 8);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(9, 8);
    T();
    scl(1, 25, 35, 10, 8);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(18, 16);
    T();
    scl(1, 24, 34, 10, 8);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(14, 12);
    // An odd min + max: the middle is (0 + 47) >> 1 = 23, so the knob 13-23 maps by its middle.
    T();
    scl(1, 13, 23, 10, 8);
    slr->max = 47;
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(9, 8);
    // The knob's middle exactly: (15 + 25) >> 1 = 20 is item 10, no move; (14 + 25) >> 1 = 19 is 9.
    T();
    scl(1, 15, 25, 10, 8);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(10, 8);
    EXPECT_TRUE(at_ns(0));
    T();
    scl(1, 14, 25, 10, 8);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(9, 8);
}

UTEST(dispatch, SCL_4_quotient_vs_product)
{
    T();
    scl(1, 13, 23, 3, 0);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(6, 3);
    T();
    scl(0, 13, 23, 20, 18);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(28, 26);
}

UTEST(dispatch, SCL_5_diff_vs_page)
{
    static const int16_t from[][2] = {{15, 13}, {14, 12}, {26, 24}, {21, 19}, {18, 16}};
    static const int16_t to[][2] = {{18, 15}, {18, 16}, {18, 16}, {18, 18}, {18, 16}};
    for (size_t i = 0; i < NSYM(from); i++) {
        T();
        scl(1, 26, 36, from[i][0], from[i][1]);
        gui_slider_scroll_list(&scale, slr, ls);
        LS_AT(to[i][0], to[i][1]);
    }
    EXPECT_TRUE(at_ns(0));
    // A difference of 1: one Down.
    T();
    scl(1, 26, 36, 17, 15);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(18, 15);
}

UTEST(dispatch, SCL_6_page_0_diff_0)
{
    T();
    scl(1, 26, 36, 18, 16);
    scale.page = 0;
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(18, 16);
    EXPECT_TRUE(at_ns(0));
}

// [DR-1.0.1 #275] ------------------------------------------------------- a list past 32,767 rows

// CP_275 §4 L32 (TA-1.0.1.3 §4.9, amended; TA-1.0.1.9 AD-13, §8's gui.dispatch row): LS's gadget
// over n rows; rows near 0, near 32,767 and near n - 1 have labels of their own, 2 + row % 4
// characters long, every other row the shared 1-character label; the marks a guard word 7777h,
// then n words (markable) or one word 7777h (plain).
static bool big_own(int32_t r, int32_t n)
{
    return r <= 10 || (r >= 32750 && r <= 32790) || r >= n - 10;
}

static int big_len(int32_t r, int32_t n) { return big_own(r, n) ? 2 + (int)(r % 4) : 1; }

static GADGET *ls_big(bool markable, int32_t n)
{
    ls = gad(40, 4, 10, 10, 60, 32);
    lsr = (GUI_LIST *)block_new(sizeof(GUI_LIST));
    ls->data = lsr;
    ls->state = markable ? 1 : 0;
    lsr->color = 0x61;
    lsr->color_marked = 0x62;
    lsr->color_current = 0x63;
    lsr->color_current_marked = 0x64;
    lsr->bar_color = 0x65;
    lsr->row_height = 8;
    lsr->count = n;
    lsr->font = 1;
    char **items = (char **)block_new(sizeof(char *) * (size_t)n);
    char *shared = label_block("X");
    for (int32_t i = 0; i < n; i++) {
        if (!big_own(i, n)) {
            items[i] = shared;
            continue;
        }
        char text[8] = {0};
        memset(text, 'A' + (int)(i % 4), (size_t)big_len(i, n));
        items[i] = label_block(text);
    }
    lsr->items = items;
    size_t words = markable ? (size_t)n + 1 : 2;
    marks_guard = (int16_t *)block_new(sizeof(int16_t) * words);
    marks_guard[0] = 0x7777;
    marks = marks_guard + 1;
    if (!markable) {
        marks[0] = 0x7777;
    }
    lsr->marks = marks;
    return ls;
}

// The text drawn on visible row k: the glyphs (2 px wide, 4 px apart from x 12) in a text colour.
static int drawn_len(int k)
{
    int y = 10 + 8 * k + 3;
    int n = 0;
    while (n < 14) {
        int c = px(12 + 4 * n, y);
        if (c < 0x61 || c > 0x64) {
            break;
        }
        n++;
    }
    return n;
}

// The last draw: the bar on current and each visible row's own label (items[top + k]).
static bool big_drawn(void)
{
    if (!bar_on_current()) {
        return false;
    }
    for (int k = 0; k < 4 && lsr->top + k < lsr->count; k++) {
        if (drawn_len(k) != big_len(lsr->top + k, lsr->count)) {
            return false;
        }
    }
    return true;
}

// One key to the list at top, current; the result.
static int16_t big_key(int16_t code, int32_t top, int32_t cur)
{
    lsr->top = top;
    lsr->current = cur;
    ev_key(code);
    return gui_list_handle(ls, &res, &ev);
}

UTEST(dispatch, L32_1_keys)
{
    T();
    ls_big(false, 40000);
    EXPECT_EQ(0, (int)big_key(-0x50, 32763, 32766));
    LS_AT(32767, 32764);
    EXPECT_TRUE(big_drawn());
    EXPECT_EQ(0, (int)big_key(-0x50, lsr->top, lsr->current));
    LS_AT(32768, 32765);
    EXPECT_TRUE(big_drawn());
    EXPECT_EQ(0, (int)big_key(-0x48, lsr->top, lsr->current));
    LS_AT(32767, 32765);
    EXPECT_TRUE(big_drawn());
    EXPECT_EQ(0, (int)big_key(-0x4F, lsr->top, lsr->current));
    LS_AT(39999, 39996);
    EXPECT_TRUE(big_drawn());
    EXPECT_EQ(0, (int)big_key(-0x51, 32760, 32760));
    LS_AT(32764, 32764);
    EXPECT_TRUE(big_drawn());
    EXPECT_EQ(0, (int)big_key(-0x51, 39996, 39996));
    LS_AT(39999, 39996);
    EXPECT_TRUE(big_drawn());
    EXPECT_EQ(0, (int)big_key(-0x49, 39996, 39999));
    LS_AT(39995, 39992);
    EXPECT_TRUE(big_drawn());
    EXPECT_EQ(0, (int)big_key(-0x47, lsr->top, lsr->current));
    LS_AT(0, 0);
    EXPECT_TRUE(big_drawn());
    EXPECT_EQ(0x7777, (int)marks[0]);
    EXPECT_EQ(0x7777, (int)marks_guard[0]);
    RES_IS(40, 0);
}

UTEST(dispatch, L32_2_mouse)
{
    // A click on the third visible row at top 39,996.
    T();
    ls_big(false, 40000);
    lsr->top = 39996;
    lsr->current = 39996;
    ev_press(20, 29);
    push(100 * MS, h_release(20, 29));
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    LS_AT(39998, 39996);
    EXPECT_TRUE(big_drawn());
    // A markable double click on the third row at top 32,766: row 32,768's mark toggled.
    T();
    ls_big(true, 40000);
    lsr->top = 32766;
    lsr->current = 32766;
    m1(20, 29);
    EXPECT_EQ(1, (int)gui_list_handle(ls, &res, &ev));
    LS_AT(32768, 32766);
    EXPECT_EQ(1, (int)marks[32768]);
    EXPECT_EQ(0, (int)marks[32767]);
    EXPECT_EQ(0, (int)marks[0]);
    EXPECT_EQ(0x7777, (int)marks_guard[0]);
    RES_IS(40, 0);
    // The plain list: the row into marks[0] as its low word (CP_275 D-15 (e)).
    T();
    ls_big(false, 40000);
    lsr->top = 32766;
    lsr->current = 32766;
    m1(20, 29);
    EXPECT_EQ(1, (int)gui_list_handle(ls, &res, &ev));
    LS_AT(32768, 32766);
    EXPECT_EQ(-32768, (int)marks[0]);
    EXPECT_EQ(0x7777, (int)marks_guard[0]);
    RES_IS(40, 1);
    EXPECT_TRUE(big_drawn());
    // A held press on the last visible row at top 32,764, released after two moves.
    T();
    ls_big(false, 40000);
    lsr->top = 32764;
    lsr->current = 32766;
    ev_press(20, 35);
    push(330 * MS + 1, h_release(20, 35));
    EXPECT_EQ(0, (int)gui_list_handle(ls, &res, &ev));
    LS_AT(32768, 32765);
    EXPECT_TRUE(big_drawn());
}

UTEST(dispatch, L32_3_scale)
{
    static const int32_t counts[] = {32767, 32768, 40000, 48384};
    static const int want[][3] = {{0, 8, 0}, {0, 8, 0}, {0x55, 15, 1}, {0, 1, 0}};
    for (size_t i = 0; i < NSYM(counts); i++) {
        T();
        sci(63);
        scale.page = 8;
        gui_slider_scale_init(&scale, counts[i], slr);
        SCALE_IS(want[i][0], want[i][1], want[i][2]);
        KNOB_IS(0, 10);
    }
}

UTEST(dispatch, L32_4_sync)
{
    static const int32_t current[] = {400, 39999, 48000};
    static const uint8_t factor[] = {15, 15, 1};
    static const int16_t want[][2] = {{26, 36}, {53, 63}, {53, 63}};
    for (size_t i = 0; i < NSYM(current); i++) {
        T();
        syn(0, factor[i], current[i]);
        slr->max = 63;
        gui_slider_sync(&scale, sl, ls);
        KNOB_IS(want[i][0], want[i][1]);
    }
}

// L32-5's start: SL with max 63 and the knob a-b; the big list at cur, top; multiply 0, factor
// 15, page 100.
static void big_scl(int16_t a, int16_t b, int32_t cur, int32_t top)
{
    sl_make();
    slr->max = 63;
    slr->knob_start = a;
    slr->knob_end = b;
    ls_big(false, 40000);
    lsr->current = cur;
    lsr->top = top;
    scale.multiply = 0;
    scale.factor = 15;
    scale.coarse = 0;
    scale.page = 100;
}

UTEST(dispatch, L32_5_scroll)
{
    T();
    big_scl(53, 63, 100, 98);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(39999, 39996);
    EXPECT_TRUE(big_drawn());
    T();
    big_scl(0, 10, 39999, 39996);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(0, 0);
    EXPECT_TRUE(big_drawn());
    // The knob's middle 31 is item 465: 39,534 rows up, 395 pages of 100 as PgUps of 4 rows.
    T();
    big_scl(26, 36, 39999, 39996);
    gui_slider_scroll_list(&scale, slr, ls);
    LS_AT(38419, 38416);
    EXPECT_TRUE(big_drawn());
}

// --------------------------------------------------------------------------------- editor keys

// IN with text at cursor and state; the result of one key.
static int16_t edt(const char *text, int16_t cursor, uint16_t state, int16_t key)
{
    in_make(text);
    inr->cursor = cursor;
    in->state = state;
    marks_clear();
    return gui_input_edit(in, key);
}

UTEST(dispatch, EDT_1_key_0_redraws)
{
    T();
    EXPECT_EQ(7, (int)edt("ABC", 1, 0, 0));
    EXPECT_TRUE(one_mark(17, 27, 63, 38));
    EXPECT_EQ(0, (int)in->state);
}

UTEST(dispatch, EDT_2_left)
{
    static const int16_t keys[] = {-0x4B, 0x13};
    for (size_t i = 0; i < NSYM(keys); i++) {
        T();
        EXPECT_EQ(7, (int)edt("ABC", 1, 0, keys[i]));
        EXPECT_EQ(0, (int)inr->cursor);
        EXPECT_EQ(2, (int)in->state);
        EXPECT_TRUE(one_mark(17, 27, 63, 38));
        EXPECT_EQ(7, (int)edt("ABC", 0, 0, keys[i]));
        EXPECT_EQ(0, (int)inr->cursor);
        EXPECT_EQ(2, (int)in->state);
    }
}

UTEST(dispatch, EDT_3_right)
{
    static const int16_t keys[] = {-0x4D, 0x04};
    for (size_t i = 0; i < NSYM(keys); i++) {
        T();
        EXPECT_EQ(7, (int)edt("ABC", 1, 2, keys[i]));
        EXPECT_EQ(2, (int)inr->cursor);
        EXPECT_EQ(7, (int)edt("ABC", 3, 2, keys[i]));
        EXPECT_EQ(3, (int)inr->cursor);
    }
}

UTEST(dispatch, EDT_4_home_end)
{
    T();
    EXPECT_EQ(7, (int)edt("ABC", 2, 2, -0x47));
    EXPECT_EQ(0, (int)inr->cursor);
    EXPECT_EQ(7, (int)edt("ABC", 1, 2, -0x4F));
    EXPECT_EQ(3, (int)inr->cursor);
}

UTEST(dispatch, EDT_5_word_moves)
{
    T();
    EXPECT_EQ(7, (int)edt("AB  CD", 4, 2, 0x01));
    EXPECT_EQ(0, (int)inr->cursor);
    EXPECT_EQ(7, (int)edt("AB  CD", 0, 2, 0x06));
    EXPECT_EQ(4, (int)inr->cursor);
}

UTEST(dispatch, EDT_6_delete)
{
    static const int16_t keys[] = {-0x53, 0x07};
    for (size_t i = 0; i < NSYM(keys); i++) {
        T();
        EXPECT_EQ(7, (int)edt("ABC DE", 1, 2, keys[i]));
        BUF_IS(0x41, 0x43, 0x20, 0x44, 0x45, 0x00, 0x00, 0x99);
        EXPECT_EQ(1, (int)inr->cursor);
        EXPECT_EQ(7, (int)edt("ABC", 3, 2, keys[i]));
        BUF_IS('A', 'B', 'C', 0, 0x99);
    }
}

UTEST(dispatch, EDT_7_backspace)
{
    T();
    EXPECT_EQ(0, (int)edt("ABC", 0, 0, 0x08));
    EXPECT_EQ(0, pending());
    EXPECT_EQ(2, (int)in->state);
    BUF_IS('A', 'B', 'C', 0, 0x99);
    EXPECT_EQ(7, (int)edt("ABC DE", 2, 2, 0x08));
    EXPECT_EQ(1, (int)inr->cursor);
    BUF_IS(0x41, 0x43, 0x20, 0x44, 0x45, 0x00);
}

UTEST(dispatch, EDT_8_overwrite_toggle)
{
    T();
    EXPECT_EQ(7, (int)edt("ABC", 1, 2, -0x52));
    EXPECT_EQ(3, (int)in->state);
    EXPECT_EQ(7, (int)edt("ABC", 1, 3, 0x09));
    EXPECT_EQ(2, (int)in->state);
}

UTEST(dispatch, EDT_9_cut)
{
    T();
    EXPECT_EQ(7, (int)edt("ABC", 1, 2, 0x0B));
    BUF_IS(0x41, 0x00, 0x43, 0x00);
}

UTEST(dispatch, EDT_10_word_deletes)
{
    T();
    EXPECT_EQ(7, (int)edt("ABC DE", 1, 2, 0x14));
    BUF_IS(0x41, 0x44, 0x45, 0x00, 0x44, 0x45, 0x00);
    EXPECT_EQ(1, (int)inr->cursor);
    EXPECT_EQ(7, (int)edt("ABC DE", 5, 2, 0x17));
    BUF_IS(0x41, 0x42, 0x43, 0x20, 0x45, 0x00, 0x00);
    EXPECT_EQ(4, (int)inr->cursor);
}

UTEST(dispatch, EDT_11_clear)
{
    static const int16_t keys[] = {0x18, 0x19};
    for (size_t i = 0; i < NSYM(keys); i++) {
        T();
        EXPECT_EQ(7, (int)edt("ABC", 2, 2, keys[i]));
        EXPECT_EQ(0, (int)inr->cursor);
        BUF_IS(0x00, 0x42, 0x43, 0x00);
    }
}

UTEST(dispatch, EDT_12_insert)
{
    T();
    EXPECT_EQ(7, (int)edt("ABC", 1, 2, 'x'));
    BUF_IS('A', 'x', 'B', 'C', 0, 0x99);
    EXPECT_EQ(2, (int)inr->cursor);
    EXPECT_EQ(7, (int)edt("ABC", 0, 2, 'x'));
    BUF_IS('x', 'A', 'B', 'C', 0, 0x99);
    EXPECT_EQ(1, (int)inr->cursor);
    EXPECT_EQ(7, (int)edt("ABC", 3, 2, 'x'));
    BUF_IS('A', 'B', 'C', 'x', 0, 0x99);
    EXPECT_EQ(4, (int)inr->cursor);
}

UTEST(dispatch, EDT_13_maxlen)
{
    T();
    EXPECT_EQ(7, (int)edt("ABCDE", 5, 2, 'x'));
    BUF_IS('A', 'B', 'C', 'D', 'E', 'x', 0, 0x99);
    EXPECT_EQ(6, (int)inr->cursor);
    EXPECT_EQ(7, (int)edt("ABCDEF", 6, 2, 'x'));
    BUF_IS('A', 'B', 'C', 'D', 'E', 'F', 0, 0x99);
    EXPECT_EQ(6, (int)inr->cursor);
}

UTEST(dispatch, EDT_14_overwrite)
{
    T();
    EXPECT_EQ(7, (int)edt("ABC", 1, 3, 'x'));
    BUF_IS('A', 'x', 'C', 0, 0x99);
    EXPECT_EQ(2, (int)inr->cursor);
    EXPECT_EQ(7, (int)edt("ABC", 2, 3, 'x'));
    BUF_IS('A', 'B', 'x', 0, 0x99);
    EXPECT_EQ(3, (int)inr->cursor);
    EXPECT_EQ(7, (int)edt("ABC", 3, 3, 'x'));
    BUF_IS('A', 'B', 'C', 'x', 0, 0x99);
    EXPECT_EQ(4, (int)inr->cursor);
}

UTEST(dispatch, EDT_15_printable_edges)
{
    T();
    EXPECT_EQ(0, (int)edt("ABC", 1, 2, 0x1F));
    BUF_IS('A', 'B', 'C', 0, 0x99);
    EXPECT_EQ(7, (int)edt("ABC", 1, 2, 0x20));
    BUF_IS('A', ' ', 'B', 'C', 0, 0x99);
    EXPECT_EQ(7, (int)edt("ABC", 1, 2, 0x7E));
    BUF_IS('A', '~', 'B', 'C', 0, 0x99);
    EXPECT_EQ(0, (int)edt("ABC", 1, 2, 0x7F));
    BUF_IS('A', 'B', 'C', 0, 0x99);
    EXPECT_EQ(0, (int)edt("ABC", 1, 2, 0x0120));
    BUF_IS('A', 'B', 'C', 0, 0x99);
    EXPECT_EQ(1, (int)inr->cursor);
}

UTEST(dispatch, EDT_16_first_key_clears)
{
    T();
    EXPECT_EQ(7, (int)edt("ABC", 0, 0, 'x'));
    BUF_IS(0x78, 0x00, 0x43, 0x00);
    EXPECT_EQ(1, (int)inr->cursor);
    EXPECT_EQ(2, (int)in->state);
    EXPECT_EQ(7, (int)edt("ABC", 2, 0, 'x'));
    BUF_IS(0x00, 0x78, 0x43, 0x00);
    EXPECT_EQ(3, (int)inr->cursor);
    EXPECT_EQ(2, (int)in->state);
}

UTEST(dispatch, EDT_17_unknown_keys)
{
    static const int16_t keys[] = {-0x50, -0x51, -0x4E, -0x54, -0x4C, -0x48, 0x02, 0x03, 0x05,
                                   0x0A,  0x0C,  0x0D,  0x0E,  0x0F,  0x10,  0x11, 0x12, 0x15,
                                   0x16,  0x1A,  0x1B,  0x1C,  0x1D,  0x1E,  0x1F};
    for (size_t i = 0; i < NSYM(keys); i++) {
        T();
        EXPECT_EQ(0, (int)edt("ABC", 1, 0, keys[i]));
        EXPECT_EQ(0, pending());
        BUF_IS('A', 'B', 'C', 0, 0x99);
        EXPECT_EQ(1, (int)inr->cursor);
        EXPECT_EQ(0, (int)inr->scroll);
        EXPECT_EQ(2, (int)in->state);
    }
}

UTEST(dispatch, EDT_18_clamps)
{
    T();
    in_make("ABC");
    inr->cursor = -1;
    inr->scroll = 2;
    EXPECT_EQ(7, (int)gui_input_edit(in, 0x02));
    EXPECT_EQ(0, (int)inr->cursor);
    EXPECT_EQ(0, (int)inr->scroll);
    EXPECT_EQ(7, (int)edt("ABC", 9, 2, 0x02));
    EXPECT_EQ(3, (int)inr->cursor);
    EXPECT_EQ(0, (int)edt("ABC", 3, 2, 0x02));
    EXPECT_EQ(3, (int)inr->cursor);
    in_make("ABC");
    inr->scroll = 2;
    inr->cursor = 1;
    EXPECT_EQ(7, (int)gui_input_edit(in, 0x02));
    EXPECT_EQ(1, (int)inr->scroll);
    in_make("ABC");
    inr->scroll = 1;
    inr->cursor = 1;
    marks_clear();
    EXPECT_EQ(0, (int)gui_input_edit(in, 0x02));
    EXPECT_EQ(1, (int)inr->scroll);
    EXPECT_EQ(0, pending());
}

// ------------------------------------------------------------------------------ input delete

UTEST(dispatch, DEL_1_from_below_0)
{
    T();
    in_make("ABCDE");
    gui_input_delete(in, -1, 2);
    BUF_IS('A', 'B', 'C', 'D', 'E', 0, 0x99);
    in_make("ABCDE");
    gui_input_delete(in, 0, 2);
    BUF_IS(0x43, 0x44, 0x45, 0x00, 0x45, 0x00, 0x99);
}

UTEST(dispatch, DEL_2_from_clamp)
{
    static const int16_t args[][2] = {{5, 6}, {6, 9}, {7, 2}};
    for (size_t i = 0; i < NSYM(args); i++) {
        T();
        in_make("ABCDE");
        gui_input_delete(in, args[i][0], args[i][1]);
        BUF_IS('A', 'B', 'C', 'D', 'E', 0, 0x99);
    }
}

UTEST(dispatch, DEL_3_to_clamps)
{
    T();
    in_make("ABCDE");
    gui_input_delete(in, 3, 1);
    BUF_IS('A', 'B', 'C', 'D', 'E', 0, 0x99);
    in_make("ABCDE");
    gui_input_delete(in, 1, 6);
    BUF_IS(0x41, 0x00, 0x43);
    in_make("ABCDE");
    gui_input_delete(in, 1, 2);
    BUF_IS(0x41, 0x43, 0x44, 0x45, 0x00, 0x00, 0x99);
}

// ------------------------------------------------------------------------------- the scanners

// An exact block of a NUL-terminated text, no spare byte.
static const char *exact_text(const char *s)
{
    size_t n = strlen(s);
    char *b = (char *)block_new(n + 1);
    memcpy(b, s, n);
    return b;
}

UTEST(dispatch, SCN_1_find_space_left)
{
    T();
    const char *s = exact_text(" AB  CD");
    static const int16_t pos[] = {0, 1, 3, 4, 6};
    static const int want[] = {0, 0, 3, 4, 4};
    for (size_t i = 0; i < NSYM(pos); i++) {
        EXPECT_EQ(want[i], (int)gui_input_find_space_left(s, pos[i]));
    }
    // A space at index 1 is found: pos 1 is still tested.
    EXPECT_EQ(1, (int)gui_input_find_space_left(exact_text("A B"), 1));
}

UTEST(dispatch, SCN_2_skip_spaces_left)
{
    T();
    const char *s = exact_text(" AB  CD");
    static const int16_t pos[] = {0, 1, 4};
    static const int want[] = {0, 1, 2};
    for (size_t i = 0; i < NSYM(pos); i++) {
        EXPECT_EQ(want[i], (int)gui_input_skip_spaces_left(s, pos[i]));
    }
    EXPECT_EQ(0, (int)gui_input_skip_spaces_left(exact_text("  X"), 1));
    // Three spaces stepped over one by one.
    EXPECT_EQ(1, (int)gui_input_skip_spaces_left(exact_text("AB   C"), 4));
}

UTEST(dispatch, SCN_3_find_space_right)
{
    T();
    const char *s = exact_text(" AB  CD");
    static const int16_t pos[] = {0, 1, 5, 7, 8};
    static const int want[] = {0, 3, 7, 7, 7};
    for (size_t i = 0; i < NSYM(pos); i++) {
        EXPECT_EQ(want[i], (int)gui_input_find_space_right(s, pos[i]));
    }
    // The last character tested; each character in turn.
    EXPECT_EQ(2, (int)gui_input_find_space_right(exact_text("AB "), 0));
    EXPECT_EQ(1, (int)gui_input_find_space_right(exact_text("A B"), 0));
}

UTEST(dispatch, SCN_4_skip_spaces_right)
{
    T();
    const char *s = exact_text(" AB  CD");
    static const int16_t pos[] = {0, 3, 7};
    static const int want[] = {1, 5, 7};
    for (size_t i = 0; i < NSYM(pos); i++) {
        EXPECT_EQ(want[i], (int)gui_input_skip_spaces_right(s, pos[i]));
    }
    EXPECT_EQ(4, (int)gui_input_skip_spaces_right(exact_text("AB  "), 2));
    // The last character tested.
    EXPECT_EQ(2, (int)gui_input_skip_spaces_right(exact_text("  A"), 0));
}

// The cursor after a word move from cursor in text.
static int16_t wrd(const char *text, int16_t cursor, bool left)
{
    in_make(text);
    inr->cursor = cursor;
    if (left) {
        gui_input_word_left(inr);
    } else {
        gui_input_word_right(inr);
    }
    return inr->cursor;
}

UTEST(dispatch, WRD_1_word_left)
{
    T();
    static const int16_t cursor[] = {0, 1, 4, 6};
    static const int want[] = {0, 0, 0, 4};
    for (size_t i = 0; i < NSYM(cursor); i++) {
        EXPECT_EQ(want[i], (int)wrd("AB  CD", cursor[i], true));
    }
    EXPECT_EQ(1, (int)wrd(" AB", 0, true));
    EXPECT_EQ(1, (int)wrd(" AB", 3, true));
    // Cursor 1 after a space: the spaces before it are stepped over first.
    EXPECT_EQ(1, (int)wrd("  AB", 1, true));
}

UTEST(dispatch, WRD_2_word_right)
{
    T();
    static const int16_t cursor[] = {0, 1, 4, 6};
    static const int want[] = {4, 4, 6, 6};
    for (size_t i = 0; i < NSYM(cursor); i++) {
        EXPECT_EQ(want[i], (int)wrd("AB  CD", cursor[i], false));
    }
    EXPECT_EQ(0, (int)wrd("", 0, false));
    EXPECT_EQ(2, (int)wrd("  ", 0, false));
}

// ------------------------------------------------------------------------- through the ring

UTEST(dispatch, E2E_1_mouse_through_the_ring)
{
    T();
    ba = btn(20, 100, 10, 10, 20, 10, 'A', 5);
    bb = btn(21, 100, 40, 10, 20, 10, 'B', 5);
    GADGET *list = chain(2, ba, bb);
    EXPECT_EQ(0, (int)gui_dispatch(list, NULL, NULL, -1));
    push_now(h_press(45, 15));
    push_now(h_release(45, 15));
    ASSERT_EQ(1, (int)input_get(&ev));
    ASSERT_EQ(3, (int)ev.type);
    EXPECT_EQ(0, (int)gui_dispatch(list, &res, &ev, 21));
    EXPECT_EQ(4, (int)g_gui_state);
    EXPECT_TRUE(g_gui_active == bb);
    ASSERT_EQ(1, (int)input_get(&ev));
    ASSERT_EQ(2, (int)ev.type);
    EXPECT_EQ(1, (int)gui_dispatch(list, &res, &ev, 21));
    RES_IS(21, 100);
    EXPECT_EQ(0, (int)g_gui_state);
}

UTEST(dispatch, E2E_2_key_through_the_ring)
{
    T();
    ba = btn(20, 100, 10, 10, 20, 10, 'A', 5);
    bb = btn(21, 100, 40, 10, 20, 10, 'B', 5);
    GADGET *list = chain(2, ba, bb);
    EXPECT_EQ(0, (int)gui_dispatch(list, NULL, NULL, -1));
    input_test_bios_init(0);
    push_now(h_key(0x30, true));
    push_now(h_key(0x30, false));
    kbd_poll();
    ASSERT_EQ(1, (int)input_get(&ev));
    ASSERT_EQ(6, (int)ev.type);
    ASSERT_EQ(0x62, (int)ev.code);
    EXPECT_EQ(1, (int)gui_dispatch(list, &res, &ev, 21));
    RES_IS(21, 100);
}

UTEST(dispatch, E2E_3_enter_through_the_ring)
{
    T();
    in_make("AB");
    ba = btn(20, 100, 10, 10, 20, 10, 'A', 5);
    GADGET *list = chain(2, in, ba);
    g_gui_state = 1;
    g_gui_active = in;
    input_test_bios_init(0);
    push_now(h_key(0x1C, true));
    push_now(h_key(0x1C, false));
    kbd_poll();
    ASSERT_EQ(1, (int)input_get(&ev));
    ASSERT_EQ(0x0D, (int)ev.code);
    EXPECT_EQ(1, (int)gui_dispatch(list, &res, &ev, 20));
    RES_IS(60, 13);
    EXPECT_EQ(0, (int)g_gui_state);
}

// -------------------------------------------------------------------------------- the reset

UTEST(dispatch, RST_1_gui_reset)
{
    T();
    k_make();
    g_gui_active = ba;
    g_gui_default_id = 5;
    g_gui_bounds_x1 = 1;
    g_gui_bounds_y1 = 2;
    g_gui_bounds_x2 = 3;
    g_gui_bounds_y2 = 4;
    g_gui_state = 6;
    gui_reset();
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(-1, (int)g_gui_default_id);
    BOUNDS_ARE(0, 0, 0, 0);
    EXPECT_EQ(6, (int)g_gui_state);
}

// -------------------------------------------------------------------------------- the trace

#ifdef SJPORT_TRACE

UTEST(dispatch, TRC_1_trace_names)
{
    T();
    char trace_dir[800];
    snprintf(trace_dir, sizeof trace_dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_make_dirs(trace_dir));
    trace_enable(trace_dir);
    trace_begin_run("SJ");
    GADGET *k = k_make();
    ev_key('Q');
    gui_dispatch(k, &res, &ev, 20);
    gui_find_target(k, 20, &ev);
    gui_button_handle(ba, &res, &ev);
    sl_make();
    ev_at(2, 25, 48);
    gui_slider_handle(sl, &res, &ev);
    gui_slider_hit(sl, &ev);
    gui_slider_knob_to(sl, &ev);
    in_make("AB");
    ev_key(0x0D);
    gui_input_handle(in, &res, &ev);
    ls_make(false);
    ev_at(2, 20, 20);
    gui_list_handle(ls, &res, &ev);
    gui_list_row_at(&ev, ls);
    push_now(h_release(1, 1));
    push_now(h_press(1, 1));
    push_now(h_release(1, 1));
    gui_click_classify(&ev);
    push_now(h_release(25, 48));
    gui_slider_drag(sl, &ev);
    scale.page = 7;
    gui_slider_scale_init(&scale, 10, slr);
    gui_slider_sync(&scale, sl, ls);
    gui_slider_scroll_list(&scale, slr, ls);
    gui_input_delete(in, 0, 1);
    gui_input_find_space_left("A B", 2);
    gui_input_skip_spaces_left("A B", 2);
    gui_input_find_space_right("A B", 0);
    gui_input_skip_spaces_right("A B", 0);
    gui_input_word_left(inr);
    gui_input_word_right(inr);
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
    static const char *const names[] = {"gui_dispatch",
                                        "gui_find_target",
                                        "gui_button_handle",
                                        "gui_slider_handle",
                                        "gui_input_handle",
                                        "gui_list_handle",
                                        "gui_click_classify",
                                        "gui_slider_hit",
                                        "gui_slider_knob_to",
                                        "gui_slider_drag",
                                        "gui_list_row_at",
                                        "gui_slider_scale_init",
                                        "gui_slider_sync",
                                        "gui_slider_scroll_list",
                                        "gui_input_delete",
                                        "gui_input_find_space_left",
                                        "gui_input_skip_spaces_left",
                                        "gui_input_find_space_right",
                                        "gui_input_skip_spaces_right",
                                        "gui_input_word_left",
                                        "gui_input_word_right"};
    EXPECT_EQ(21, (int)NSYM(names));
    for (size_t i = 0; i < NSYM(names); i++) {
        char pat[64];
        snprintf(pat, sizeof pat, "\t%s\t", names[i]);
        bool found = strstr(text, pat) != NULL;
        if (!found) {
            fprintf(stderr, "functions.tsv lacks %s\n%s\n", pat, text);
        }
        EXPECT_TRUE(found);
    }
    free(text);
}

#endif

UTEST_MAIN();

#endif

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
