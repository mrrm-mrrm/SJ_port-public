// [DR-1.0.1 #82] [DR-1.0.1 #83] gui.controls (TA-1.0.1.3 §4.8, AD-12 (h), (j), (n), §8; coding plan
// CP_82 §4, every row but ALC, FRE, RDG, BTL, DMP; #83 removed INP-20's two exit cases, the stub
// gui_input_edit's keys replace: CP_83 S5): drawing of frames, panels, labels, buttons, sliders,
// inputs, lists, tab stops, the anims, the chain walkers, gui_init, gui_reset and the trace names.
// Every picture check compares the whole bitmap with a model painted from literals worked from
// gui.c and the disassembly (CP_82 §4), never computed through engine/gui. Fonts, labels, marks and
// files are exact-size blocks, so a read past one is an ASan report. Built a second time with
// GUI_CONTROLS_EXITS as test_gui_controls_exits, whose controls_exit cases end the process.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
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

enum { PREFILL = 0xEE, N_UPDATE = 50 };

// ------------------------------------------------------------------------------------- fixtures

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// Exact blocks of a case, freed by the next case's start.
static void *blocks_made[64];
static size_t blocks_made_n;

static uint8_t *block_new(size_t n)
{
    uint8_t *b = calloc(n, 1);
    if (b == NULL || blocks_made_n >= sizeof blocks_made / sizeof blocks_made[0]) {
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

#ifndef GUI_CONTROLS_EXITS
// An exact block of a NUL-terminated text, no spare byte.
static char *exact_text(const char *s)
{
    size_t n = strlen(s);
    char *b = (char *)block_new(n + 1);
    memcpy(b, s, n);
    return b;
}
#endif

// The three fonts of the plan, bytes as loaded: one row byte per glyph row.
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
    text_reset();
    anim_reset();
    gui_reset();
    fonts_once();
    for (size_t i = 0; i < blocks_made_n; i++) {
        free(blocks_made[i]);
    }
    blocks_made_n = 0;
    return true;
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

static uint8_t want[70000];

static void marks_clear(void)
{
    for (int i = 0; i < g_drawbuf_current->n_update; i++) {
        g_drawbuf_current->update[i].flag = 0;
    }
}

#ifndef GUI_CONTROLS_EXITS
static int pending(void)
{
    int n = 0;
    for (int i = 0; i < g_drawbuf_current->n_update; i++) {
        n += g_drawbuf_current->update[i].flag != 0;
    }
    return n;
}

// Exactly one pending mark, this one (drawable coordinates, the margins of the target added).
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

// The pending marks are exactly these, in the order they were added (update slots fill from 0).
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
#endif

// The defaults every row starts from (CP_82 §4).
static void defaults(void)
{
    g_gfx_color = 0x1234;
    g_gui_color_light = 0x11;
    g_gui_color_face = 0x22;
    g_gui_color_dark = 0x33;
    g_text_x = 99;
    g_text_y = 99;
    g_drawbuf_erase_enabled = 7;
    g_gui_bounds_x1 = 111;
    g_gui_bounds_y1 = 222;
    g_gui_bounds_x2 = 333;
    g_gui_bounds_y2 = 444;
    g_gui_state = 0;
    g_mouse_present = 0;
    g_font = tf2;
    marks_clear();
    memset(want, PREFILL, (size_t)g_gfx_target_stride * (size_t)g_gfx_target_rows);
}

// T, T320 and M of the plan.
#define T()                                                                                        \
    do {                                                                                           \
        ASSERT_TRUE(start());                                                                      \
        tgt_make(80, 60, 0, 0);                                                                    \
        defaults();                                                                                \
    } while (0)
#define T320()                                                                                     \
    do {                                                                                           \
        ASSERT_TRUE(start());                                                                      \
        tgt_make(320, 200, 0, 0);                                                                  \
        defaults();                                                                                \
    } while (0)
#define TM()                                                                                       \
    do {                                                                                           \
        ASSERT_TRUE(start());                                                                      \
        tgt_make(80, 60, 4, 2);                                                                    \
        defaults();                                                                                \
    } while (0)

#ifndef GUI_CONTROLS_EXITS
static void m_put(int x, int y, int c) { want[y * g_gfx_target_stride + x] = (uint8_t)c; }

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

// A glyph: the two-column stem, rows y to y + h - 1.
static void m_stem(int x, int y, int h, int c) { m_fill(x, y, x + 1, y + h - 1, c); }

// n glyphs at x, spaced advance apart.
static void m_glyphs(int x, int y, int h, int adv, int n, int c)
{
    for (int i = 0; i < n; i++) {
        m_stem(x + i * adv, y, h, c);
    }
}

// Identity fonts: every printable glyph's rows are the character's own code, MSB the left column
// (font_draw_char), all rows alike and blank nowhere, so a picture proves which character was drawn
// and not only where (review cycle 3, finding 1; the stem fonts above hide it). Same height and
// advance as the stem font they stand in for, so positions stay the plan's.
static FONT *id_font_make(uint8_t height, uint8_t advance, uint8_t caret_advance,
                          uint8_t space_advance)
{
    FONT *f = font_make(height, advance, caret_advance, space_advance);
    uint8_t *b = (uint8_t *)f;
    for (int i = 0; i < 96; i++) {
        memset(b + 98 + (size_t)i * height, 0x20 + i, height);
    }
    return f;
}

static FONT *idf0, *idf1, *idf2, *idft1;

// The identity fonts in the three font slots, the current font idf2. idft1 has TF1's metrics
// (height 6, advance 4, '^' 2, space 3), for the input rows the plan works out in advances of 4.
static void use_id_fonts(void)
{
    if (idf0 == NULL) {
        idf0 = id_font_make(5, 9, 9, 9);
        idf1 = id_font_make(6, 9, 5, 7);
        idf2 = id_font_make(7, 9, 9, 9);
        idft1 = id_font_make(6, 4, 2, 3);
    }
    g_font_tiny = idf0;
    g_font_normal = idf1;
    g_font_large = idf2;
    g_font = idf2;
}

// Character c's identity glyph at (x, y), h rows high.
static void m_id(int x, int y, int h, char c, int color)
{
    uint8_t bits = (uint8_t)c;
    for (int col = 0; col < 8; col++) {
        if ((bits & (0x80 >> col)) != 0) {
            m_vline(x + col, y, y + h - 1, color);
        }
    }
}

// The string's identity glyphs from x, advance adv apart.
static void m_text(int x, int y, int h, int adv, const char *s, int color)
{
    for (; *s != '\0'; s++, x += adv) {
        m_id(x, y, h, *s, color);
    }
}

// The rows of a list's item text are at x 12: c's glyph at row y, h high.
static void m_item(int y, char c, int h, int color) { m_id(12, y, h, c, color); }

static bool target_is_want(void)
{
    return memcmp(g_gfx_target_bits, want,
                  (size_t)g_gfx_target_stride * (size_t)g_gfx_target_rows) == 0;
}

#define PIC() EXPECT_TRUE(target_is_want())
#endif

// ------------------------------------------------------------------------------------ controls

static GADGET g_b, g_l;
static GUI_BUTTON r_b;
#ifndef GUI_CONTROLS_EXITS
static GADGET g_s;
static GUI_SLIDER r_s;
// [DR-1.0.1 #83] The input only the suite builds uses since INP-20's exits went (CP_83 S5).
static GADGET g_i;
static GUI_INPUT r_i;
#endif
static GUI_LIST r_l;
static char *list_items[6];
static int16_t list_marks[6];

// B1 with a label of length + 3.
static void b1(const char *label)
{
    memset(&g_b, 0, sizeof g_b);
    memset(&r_b, 0, sizeof r_b);
    g_b.type = 1;
    g_b.x = 10;
    g_b.y = 8;
    g_b.w = 30;
    g_b.h = 12;
    g_b.color = 0x44;
    g_b.flags = 3;
    g_b.state = 5;
    g_b.data = &r_b;
    r_b.color = 0x66;
    r_b.hot_color = 0x77;
    r_b.font = 1;
    r_b.label = label_block(label);
}

#ifndef GUI_CONTROLS_EXITS
static void sld(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t flags)
{
    memset(&g_s, 0, sizeof g_s);
    memset(&r_s, 0, sizeof r_s);
    g_s.type = 2;
    g_s.x = x;
    g_s.y = y;
    g_s.w = w;
    g_s.h = h;
    g_s.color = 0x44;
    g_s.flags = flags;
    g_s.data = &r_s;
    r_s.knob_start = 6;
    r_s.knob_end = 16;
}
#endif

#ifndef GUI_CONTROLS_EXITS
// [DR-1.0.1 #83] INP1 with text in a 90-byte block (the suite build only: CP_83 S5).
static void inp1(const char *text, int16_t cursor)
{
    memset(&g_i, 0, sizeof g_i);
    memset(&r_i, 0, sizeof r_i);
    g_i.type = 3;
    g_i.x = 20;
    g_i.y = 30;
    g_i.w = 20;
    g_i.h = 12;
    g_i.color = 0x44;
    g_i.flags = 1;
    g_i.data = &r_i;
    r_i.cursor = cursor;
    r_i.maxlen = 30;
    r_i.color = 0x55;
    r_i.cursor_color[0] = 0x56;
    r_i.cursor_color[1] = 0x57;
    r_i.buf = (char *)block_new(90);
    memcpy(r_i.buf, text, strlen(text) + 1);
}
#endif

// LST1 at (10, 20, 60, 32), items "A"-"F", marks all zero.
static void lst1(void)
{
    memset(&g_l, 0, sizeof g_l);
    memset(&r_l, 0, sizeof r_l);
    g_l.type = 4;
    g_l.x = 10;
    g_l.y = 20;
    g_l.w = 60;
    g_l.h = 32;
    g_l.color = 0x44;
    g_l.data = &r_l;
    r_l.color = 0x61;
    r_l.color_marked = 0x62;
    r_l.color_current = 0x63;
    r_l.color_current_marked = 0x64;
    r_l.bar_color = 0x65;
    r_l.row_height = 8;
    r_l.count = 6;
    r_l.top = 1;
    r_l.current = 2;
    r_l.font = 1;
    static char a[2], b[2], c[2], d[2], e[2], f[2];
    a[0] = 'A';
    b[0] = 'B';
    c[0] = 'C';
    d[0] = 'D';
    e[0] = 'E';
    f[0] = 'F';
    list_items[0] = a;
    list_items[1] = b;
    list_items[2] = c;
    list_items[3] = d;
    list_items[4] = e;
    list_items[5] = f;
    r_l.items = list_items;
    memset(list_marks, 0, sizeof list_marks);
    r_l.marks = list_marks;
}

#ifndef GUI_CONTROLS_EXITS
// An MSH file in memory: W x H pixels, unpacked, opaque.
static uint8_t *msh_block(uint16_t w, uint16_t h, uint8_t p)
{
    size_t n = (size_t)9 + (size_t)w * h;
    uint8_t *b = block_new(n);
    b[4] = (uint8_t)w;
    b[5] = (uint8_t)(w >> 8);
    b[6] = (uint8_t)h;
    b[7] = (uint8_t)(h >> 8);
    memset(b + 9, p, (size_t)w * h);
    return b;
}

// An MDA file of 1 x 1: key pixel 05h, frame 1 a delta of one pixel 66h, frame 2 empty.
static uint8_t *mda3_block(void)
{
    uint8_t *b = block_new(32);
    memcpy(b, "TWDL", 4);
    b[4] = 1;
    b[6] = 1;
    b[8] = 3; // frames
    b[12] = 24;
    b[16] = 25;
    b[20] = 31;
    b[24] = 0x05; // key frame
    b[25] = 0x02;
    b[28] = 0x01;
    b[29] = 0x66;
    b[30] = 0xFF;
    b[31] = 0xFF;
    return b;
}

static MDA_ANIM anim_at(int16_t x, int16_t y, int16_t frame)
{
    MDA_ANIM a;
    memset(&a, 0, sizeof a);
    a.data = mda3_block();
    a.x = x;
    a.y = y;
    a.frame = frame;
    return a;
}

static void cursor_on(int16_t x, int16_t y)
{
    static uint8_t shape[9 + 9];
    shape[4] = 3;
    shape[6] = 3;
    static const uint8_t pix[9] = {0x09, 0xFF, 0x09, 0xFF, 0x09, 0xFF, 0x09, 0xFF, 0x09};
    memcpy(shape + 9, pix, 9);
    g_mouse_present = 0xFFFF;
    mouse_set_cursor(shape);
    g_mouse_hide_count = 0;
    g_mouse_activity = 1;
    g_mouse_x = x;
    g_mouse_y = y;
    mouse_cursor_draw();
    marks_clear();
}

// The cursor's opaque pixels at (x, y) in the model.
static void m_cursor(int x, int y)
{
    m_put(x, y, 0x09);
    m_put(x + 2, y, 0x09);
    m_put(x + 1, y + 1, 0x09);
    m_put(x, y + 2, 0x09);
    m_put(x + 2, y + 2, 0x09);
}
#endif

#ifdef GUI_CONTROLS_EXITS

static void exit_begin(void)
{
    if (!start()) {
        exit(98);
    }
    tgt_make(80, 60, 0, 0);
    defaults();
    g_font = tf2;
}

static void lbl7(int16_t font)
{
    exit_begin();
    b1("^A");
    r_b.font = font;
    gui_button_draw_label(&g_b);
    exit(99);
}

UTEST(controls_exit, LBL_7_font_3)
{
    (void)utest_result;
    lbl7(3);
}

UTEST(controls_exit, LBL_7_font_minus_one)
{
    (void)utest_result;
    lbl7(-1);
}

UTEST(controls_exit, LDR_7_font_3)
{
    (void)utest_result;
    exit_begin();
    lst1();
    r_l.font = 3;
    gui_list_draw(&g_l);
    exit(99);
}

UTEST(controls_exit, CRE_7_no_sys_butt)
{
    (void)utest_result;
    exit_begin();
    mem_test_fail_alloc(3);
    gui_button_create(1, 2, 3, 4, 5, 6, 7, "OK");
    exit(99);
}

UTEST(controls_exit, SET_7_no_change_str)
{
    (void)utest_result;
    exit_begin();
    GADGET *g = gui_button_create(5, 2, 3, 4, 5, 6, 7, "OK");
    mem_test_fail_alloc(1);
    gui_button_set_label(g, 5, "NEW", 'N');
    exit(99);
}

UTEST_STATE();

// A real box waits for OK: the fatal path needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_gui_controls_exits: run with SDL_VIDEO_DRIVER=dummy\n");
        return 1;
    }
    return utest_main(argc, argv);
}

#else

// INI-1
UTEST(controls, INI_1_no_effect)
{
    T();
    gui_init();
    EXPECT_EQ(0x11, (int)g_gui_color_light);
    EXPECT_EQ(0x22, (int)g_gui_color_face);
    EXPECT_EQ(0x33, (int)g_gui_color_dark);
    EXPECT_EQ(111, (int)g_gui_bounds_x1);
    EXPECT_EQ(444, (int)g_gui_bounds_y2);
    EXPECT_EQ(99, (int)g_text_x);
    EXPECT_EQ(99, (int)g_text_y);
    EXPECT_TRUE(g_font == tf2);
}

UTEST(controls, COL_1_each_argument)
{
    T();
    gui_set_colors(0xC0, 0xC8, 0xCF);
    EXPECT_EQ(0xC0, (int)g_gui_color_light);
    EXPECT_EQ(0xC8, (int)g_gui_color_face);
    EXPECT_EQ(0xCF, (int)g_gui_color_dark);
}

UTEST(controls, COL_2_whole_word)
{
    T();
    gui_set_colors(-1, 0x1234, 0);
    EXPECT_EQ(-1, (int)g_gui_color_light);
    EXPECT_EQ(0x1234, (int)g_gui_color_face);
    EXPECT_EQ(0, (int)g_gui_color_dark);
}

// ---------------------------------------------------------------------------------- list bounds

UTEST(controls, BND_1_null)
{
    T();
    gui_list_bounds(NULL);
    EXPECT_EQ(0, (int)g_gui_bounds_x1);
    EXPECT_EQ(0, (int)g_gui_bounds_y1);
    EXPECT_EQ(500, (int)g_gui_bounds_x2);
    EXPECT_EQ(500, (int)g_gui_bounds_y2);
}

static GADGET ctl(int16_t x, int16_t y, int16_t w, int16_t h)
{
    GADGET g;
    memset(&g, 0, sizeof g);
    g.x = x;
    g.y = y;
    g.w = w;
    g.h = h;
    return g;
}

UTEST(controls, BND_2_one_control)
{
    T();
    GADGET g = ctl(10, 20, 30, 40);
    gui_list_bounds(&g);
    EXPECT_EQ(10, (int)g_gui_bounds_x1);
    EXPECT_EQ(20, (int)g_gui_bounds_y1);
    EXPECT_EQ(40, (int)g_gui_bounds_x2);
    EXPECT_EQ(60, (int)g_gui_bounds_y2);
}

UTEST(controls, BND_3_union_both_orders)
{
    T();
    GADGET a = ctl(50, 60, 5, 5);
    GADGET b = ctl(10, 70, 100, 2);
    a.next = &b;
    gui_list_bounds(&a);
    EXPECT_EQ(10, (int)g_gui_bounds_x1);
    EXPECT_EQ(60, (int)g_gui_bounds_y1);
    EXPECT_EQ(110, (int)g_gui_bounds_x2);
    EXPECT_EQ(72, (int)g_gui_bounds_y2);
    a.next = NULL;
    b.next = &a;
    gui_list_bounds(&b);
    EXPECT_EQ(10, (int)g_gui_bounds_x1);
    EXPECT_EQ(60, (int)g_gui_bounds_y1);
    EXPECT_EQ(110, (int)g_gui_bounds_x2);
    EXPECT_EQ(72, (int)g_gui_bounds_y2);
}

UTEST(controls, BND_4_sentinel_boundary)
{
    T();
    static const int xs[3] = {19999, 20000, 20001};
    static const int ex[3] = {19999, 20000, 20000};
    for (int i = 0; i < 3; i++) {
        GADGET g = ctl((int16_t)xs[i], (int16_t)xs[i], 1, 1);
        gui_list_bounds(&g);
        EXPECT_EQ(ex[i], (int)g_gui_bounds_x1);
        EXPECT_EQ(ex[i], (int)g_gui_bounds_y1);
    }
}

UTEST(controls, BND_5_zero_start)
{
    T();
    static const int sums[3] = {-1, 0, 1};
    static const int ex[3] = {0, 0, 1};
    for (int i = 0; i < 3; i++) {
        GADGET g = ctl((int16_t)(sums[i] - 5), (int16_t)(sums[i] - 7), 5, 7);
        gui_list_bounds(&g);
        EXPECT_EQ(ex[i], (int)g_gui_bounds_x2);
        EXPECT_EQ(ex[i], (int)g_gui_bounds_y2);
        EXPECT_EQ(sums[i] - 5, (int)g_gui_bounds_x1);
    }
}

UTEST(controls, BND_6_16_bit_sum)
{
    T();
    GADGET g = ctl(32760, 32760, 10, 10);
    gui_list_bounds(&g);
    EXPECT_EQ(0, (int)g_gui_bounds_x2);
    EXPECT_EQ(0, (int)g_gui_bounds_y2);
    GADGET g2 = ctl(30000, 40, 5000, 6);
    gui_list_bounds(&g2);
    EXPECT_EQ(0, (int)g_gui_bounds_x2);
    EXPECT_EQ(46, (int)g_gui_bounds_y2);
}

UTEST(controls, BND_7_only_the_four)
{
    T();
    GADGET g = ctl(10, 20, 30, 40);
    gui_list_bounds(&g);
    EXPECT_EQ(0x1234, (int)g_gfx_color);
    EXPECT_EQ(0x11, (int)g_gui_color_light);
    EXPECT_EQ(0x22, (int)g_gui_color_face);
    EXPECT_EQ(0x33, (int)g_gui_color_dark);
}

// [DR-1.0.1 #82] Added under BND-2, BND-3 (the walks, review cycle 4): a chain of four where a
// different control decides each bound, so a walk that skips the first, stops one early or stops
// after the first gets a different result.
UTEST(controls, BND_8_each_control_decides_one_bound)
{
    T();
    GADGET a = ctl(5, 30, 10, 10); // x1 5: only this control is left of 20
    GADGET b = ctl(20, 6, 10, 10); // y1 6: only this control is above 20
    GADGET c = ctl(25, 20, 60, 5); // x2 85
    GADGET d = ctl(30, 25, 5, 70); // y2 95
    a.next = &b;
    b.next = &c;
    c.next = &d;
    gui_list_bounds(&a);
    EXPECT_EQ(5, (int)g_gui_bounds_x1);
    EXPECT_EQ(6, (int)g_gui_bounds_y1);
    EXPECT_EQ(85, (int)g_gui_bounds_x2);
    EXPECT_EQ(95, (int)g_gui_bounds_y2);
}

// --------------------------------------------------------------------------------------- frames

// gui_draw_frame takes its colours as arguments: the GUI colours held differ from every argument
// (11h, 33h) the rows pass, so a call that read the held ones would not match.
static void frame_args_differ(void)
{
    g_gui_color_light = 0x71;
    g_gui_color_face = 0x72;
    g_gui_color_dark = 0x73;
}

UTEST(controls, FRM_1_ring)
{
    T();
    frame_args_differ();
    GADGET g = ctl(5, 6, 10, 4);
    gui_draw_frame(&g, 0x11, 0x33, 1);
    m_ring(4, 5, 15, 10, 0x11, 0x33);
    PIC();
    EXPECT_EQ(0x33, (int)g_gfx_target_bits[5 * 80 + 4]);   // TL
    EXPECT_EQ(0x11, (int)g_gfx_target_bits[5 * 80 + 15]);  // TR
    EXPECT_EQ(0x33, (int)g_gfx_target_bits[10 * 80 + 4]);  // BL
    EXPECT_EQ(0x33, (int)g_gfx_target_bits[10 * 80 + 15]); // BR
}

UTEST(controls, FRM_2_second_ring)
{
    T();
    frame_args_differ();
    GADGET g = ctl(5, 6, 10, 4);
    gui_draw_frame(&g, 0x11, 0x33, 2);
    m_ring(4, 5, 15, 10, 0x11, 0x33);
    m_ring(3, 4, 16, 11, 0x11, 0x33);
    PIC();
}

UTEST(controls, FRM_3_width_0)
{
    T();
    frame_args_differ();
    GADGET g = ctl(5, 6, 10, 4);
    gui_draw_frame(&g, 0x11, 0x33, 0);
    PIC();
    EXPECT_EQ(0x1234, (int)g_gfx_color);
}

UTEST(controls, FRM_4_width_negative)
{
    T();
    frame_args_differ();
    GADGET g = ctl(5, 6, 10, 4);
    gui_draw_frame(&g, 0x11, 0x33, -1);
    PIC();
    EXPECT_EQ(0x1234, (int)g_gfx_color);
}

UTEST(controls, FRM_5_colour_left)
{
    T();
    frame_args_differ();
    GADGET g = ctl(5, 6, 10, 4);
    gui_draw_frame(&g, 0x11, 0x33, 1);
    EXPECT_EQ(0x33, (int)g_gfx_color);
}

UTEST(controls, FRM_6_margins)
{
    TM();
    frame_args_differ();
    GADGET g = ctl(5, 6, 10, 4);
    gui_draw_frame(&g, 0x11, 0x33, 1);
    // gfx_hline adds the margins, gfx_line does not (kept quirk).
    m_hline(4 + 4, 15 + 4, 5 + 2, 0x11);
    m_vline(15, 5, 10, 0x11);
    m_hline(4 + 4, 15 + 4, 10 + 2, 0x33);
    m_vline(4, 5, 10, 0x33);
    PIC();
}

UTEST(controls, FRM_7_no_mark)
{
    T();
    frame_args_differ();
    GADGET g = ctl(5, 6, 10, 4);
    gui_draw_frame(&g, 0x11, 0x33, 1);
    EXPECT_EQ(0, pending());
}

UTEST(controls, FRM_8_x2_wraps)
{
    T();
    frame_args_differ();
    GADGET g = ctl(32767, 6, 1, 4);
    gui_draw_frame(&g, 0x11, 0x33, 1);
    // x2 wraps to -32768: gfx_hline swaps and clips, so rows y - 1 and y + h are full; the columns
    // land outside the bitmap.
    m_hline(0, 79, 5, 0x11);
    m_hline(0, 79, 10, 0x33);
    PIC();
}

// --------------------------------------------------------------------------------------- panels

UTEST(controls, PNL_1_style_0)
{
    T();
    b1("^A");
    gui_draw_panel(&g_b, 0);
    m_fill(10, 8, 39, 19, 0x22);
    m_ring(9, 7, 40, 20, 0x11, 0x33);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x77);
    PIC();
}

UTEST(controls, PNL_2_style_1)
{
    T();
    b1("^A");
    gui_draw_panel(&g_b, 1);
    m_ring(9, 7, 40, 20, 0x33, 0x11);
    PIC();
    EXPECT_EQ(0x11, (int)g_gfx_target_bits[7 * 80 + 9]);
    EXPECT_EQ(0x33, (int)g_gfx_target_bits[7 * 80 + 40]);
}

UTEST(controls, PNL_3_style_2)
{
    T();
    b1("^A");
    gui_draw_panel(&g_b, 2);
    m_ring(9, 7, 40, 20, 0x11, 0x33);
    PIC();
}

UTEST(controls, PNL_4_style_3)
{
    T();
    b1("^A");
    gui_draw_panel(&g_b, 3);
    PIC();
    EXPECT_EQ(0x1234, (int)g_gfx_color);
}

UTEST(controls, PNL_5_style_4)
{
    T();
    b1("^A");
    gui_draw_panel(&g_b, 4);
    m_fill(10, 8, 39, 19, 0x22);
    m_ring(9, 7, 40, 20, 0x33, 0x11);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x77);
    PIC();
}

UTEST(controls, PNL_6_styles_nothing)
{
    T();
    b1("^A");
    static const int styles[3] = {5, -1, 0x100};
    for (int i = 0; i < 3; i++) {
        gui_draw_panel(&g_b, (int16_t)styles[i]);
        PIC();
    }
}

UTEST(controls, PNL_7_no_mark)
{
    T();
    b1("^A");
    gui_draw_panel(&g_b, 0);
    EXPECT_EQ(0, pending());
}

UTEST(controls, PNL_8_stack_panel_flags_40)
{
    T();
    GADGET g = ctl(10, 8, 30, 12);
    g.flags = 0x40;
    g.data = (void *)1;
    gui_draw_panel(&g, 0);
    m_fill(10, 8, 39, 19, 0x22);
    m_ring(9, 7, 40, 20, 0x11, 0x33);
    PIC();
}

// Added under PNL-1: on a target with margins, the panel's fill is moved twice and the ring's
// columns not at all, so no ring pixel covers an edge of the fill: its rectangle is exposed.
UTEST(controls, PNL_9_margins)
{
    TM();
    b1("^A");
    gui_draw_panel(&g_b, 0);
    m_fill(18, 12, 47, 23, 0x22);
    m_hline(13, 44, 9, 0x11);
    m_vline(40, 7, 20, 0x11);
    m_hline(13, 44, 22, 0x33);
    m_vline(9, 7, 20, 0x33);
    m_stem(28, 14, 6, 0x33);
    m_stem(27, 13, 6, 0x77);
    PIC();
}

// ---------------------------------------------------------------------------------- labels

UTEST(controls, LBL_1_hot_first)
{
    T();
    b1("^A");
    gui_button_draw_label(&g_b);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x77);
    PIC();
    EXPECT_EQ(0x77, (int)g_gfx_target_bits[12 * 80 + 24]);
    EXPECT_EQ(0x33, (int)g_gfx_target_bits[17 * 80 + 24]);
    EXPECT_EQ(0x33, (int)g_gfx_target_bits[12 * 80 + 25]);
    EXPECT_TRUE(g_font == tf1);
}

UTEST(controls, LBL_2_no_caret)
{
    T();
    b1("AB");
    gui_button_draw_label(&g_b);
    // Shadow from (23, 12), text from (22, 11).
    m_stem(23, 12, 6, 0x33);
    m_stem(27, 12, 6, 0x33);
    m_stem(22, 11, 6, 0x66);
    m_stem(26, 11, 6, 0x66);
    PIC();
}

UTEST(controls, LBL_3_hot_in_the_middle)
{
    T();
    b1("A^BC");
    gui_button_draw_label(&g_b);
    m_stem(20, 12, 6, 0x33);
    m_stem(24, 12, 6, 0x33);
    m_stem(28, 12, 6, 0x33);
    m_stem(19, 11, 6, 0x66);
    m_stem(23, 11, 6, 0x77);
    m_stem(27, 11, 6, 0x66);
    PIC();
    EXPECT_EQ(0x66, (int)g_gfx_color);
}

UTEST(controls, LBL_4_trailing_caret)
{
    T();
    b1("A^");
    gui_button_draw_label(&g_b);
    // Width 4 + 2 - 2 = 4: origin 23; the NUL after the caret draws nothing.
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x66);
    PIC();
}

UTEST(controls, LBL_5_caret_after_caret)
{
    T();
    b1("^^A");
    gui_button_draw_label(&g_b);
    m_stem(23, 12, 6, 0x33); // '^' of the shadow
    m_stem(25, 12, 6, 0x33); // 'A' of the shadow
    m_stem(22, 11, 6, 0x77); // '^' hot
    m_stem(24, 11, 6, 0x66); // 'A' normal
    PIC();
}

UTEST(controls, LBL_6_font_index)
{
    static const struct {
        int16_t font;
        int ox, oy, h, adv;
        FONT **f;
    } cases[3] = {{0, 22, 12, 5, 3, &tf0}, {1, 21, 11, 6, 4, &tf1}, {2, 20, 11, 7, 5, &tf2}};
    for (int i = 0; i < 3; i++) {
        T();
        g_font = *cases[i].f == tf2 ? tf0 : tf2; // the current font differs from the indexed one
        b1("^AB");
        g_b.h = 13;
        r_b.font = cases[i].font;
        gui_button_draw_label(&g_b);
        // Shadow, then text: A hot, B normal, after one advance of A.
        m_stem(cases[i].ox + 1, cases[i].oy + 1, cases[i].h, 0x33);
        m_stem(cases[i].ox + 1 + cases[i].adv, cases[i].oy + 1, cases[i].h, 0x33);
        m_stem(cases[i].ox, cases[i].oy, cases[i].h, 0x77);
        m_stem(cases[i].ox + cases[i].adv, cases[i].oy, cases[i].h, 0x66);
        PIC();
        EXPECT_TRUE(g_font == *cases[i].f);
    }
}

UTEST(controls, LBL_8_arithmetic_shift_width)
{
    static const struct {
        int16_t w;
        int ox;
    } cases[2] = {{1, 25}, {2, 26}};
    for (int i = 0; i < 2; i++) {
        T();
        b1("ABC");
        g_b.x = 30;
        g_b.w = cases[i].w;
        gui_button_draw_label(&g_b);
        m_stem(cases[i].ox + 1, 12, 6, 0x33);
        m_stem(cases[i].ox + 5, 12, 6, 0x33);
        m_stem(cases[i].ox + 9, 12, 6, 0x33);
        m_stem(cases[i].ox, 11, 6, 0x66);
        m_stem(cases[i].ox + 4, 11, 6, 0x66);
        m_stem(cases[i].ox + 8, 11, 6, 0x66);
        PIC();
    }
}

UTEST(controls, LBL_9_arithmetic_shift_height)
{
    static const struct {
        int16_t h;
        int oy;
    } cases[2] = {{5, 19}, {9, 21}};
    for (int i = 0; i < 2; i++) {
        T();
        b1("^A");
        g_b.y = 20;
        g_b.h = cases[i].h;
        gui_button_draw_label(&g_b);
        m_stem(24, cases[i].oy + 1, 6, 0x33);
        m_stem(23, cases[i].oy, 6, 0x77);
        PIC();
    }
}

UTEST(controls, LBL_10_msh_label)
{
    T();
    b1("x");
    g_b.flags = 0x20;
    r_b.label = msh_block(5, 3, 0x70);
    gui_button_draw_label(&g_b);
    m_fill(23, 13, 27, 15, 0x70);
    PIC();
    EXPECT_EQ(0, (int)g_drawbuf_erase_enabled);
    EXPECT_TRUE(one_mark(23, 13, 27, 15)); // msh_draw's own mark, of the image
}

UTEST(controls, LBL_11_flags_60_msh_first)
{
    T();
    b1("x");
    g_b.flags = 0x60;
    r_b.label = msh_block(5, 3, 0x70);
    gui_button_draw_label(&g_b);
    m_fill(23, 13, 27, 15, 0x70);
    PIC();
}

UTEST(controls, LBL_12_mda_draws_nothing)
{
    T();
    b1("x");
    g_b.flags = 0x40;
    gui_button_draw_label(&g_b);
    PIC();
    EXPECT_EQ(0x1234, (int)g_gfx_color);
}

UTEST(controls, LBL_13_msh_null_label)
{
    T();
    b1("x");
    g_b.flags = 0x22;
    r_b.label = NULL;
    gui_button_draw_label(&g_b);
    PIC();
    EXPECT_EQ(7, (int)g_drawbuf_erase_enabled);
}

UTEST(controls, LBL_14_no_record_flags_0)
{
    T();
    b1("x");
    g_b.flags = 0;
    g_b.data = NULL;
    gui_button_draw_label(&g_b);
    PIC();
    EXPECT_TRUE(g_font == tf2);
}

UTEST(controls, LBL_15_no_record_flags_20)
{
    T();
    b1("x");
    g_b.flags = 0x20;
    g_b.data = NULL;
    gui_button_draw_label(&g_b);
    PIC();
}

UTEST(controls, LBL_16_margins)
{
    TM();
    b1("^A");
    gui_button_draw_label(&g_b);
    m_stem(24 + 4, 12 + 2, 6, 0x33);
    m_stem(23 + 4, 11 + 2, 6, 0x77);
    PIC();
}

// Added under LBL-3, LBL-4, LBL-5: which character each of the two passes draws, in the identity
// font (shadow skips the caret and draws the letter; the text pass draws the letter after a caret
// hot). Width: 9 for a letter, 5 for '^', minus one caret.
UTEST(controls, LBL_19_text_identity)
{
    T();
    b1("A^BC");
    use_id_fonts();
    gui_button_draw_label(&g_b);
    // Width 27: origin (11, 11). Shadow from (12, 12): A, B, C; text: A 66h, B hot, C 66h.
    m_text(12, 12, 6, 9, "ABC", 0x33);
    m_id(11, 11, 6, 'A', 0x66);
    m_id(20, 11, 6, 'B', 0x77);
    m_id(29, 11, 6, 'C', 0x66);
    PIC();
    EXPECT_EQ(0x66, (int)g_gfx_color);

    T();
    b1("^^A");
    use_id_fonts();
    gui_button_draw_label(&g_b);
    // Width 9 + 5 + 5 - 5 = 14: origin (18, 11). Shadow: '^' then A; text: '^' hot, then A.
    m_id(19, 12, 6, '^', 0x33);
    m_id(24, 12, 6, 'A', 0x33);
    m_id(18, 11, 6, '^', 0x77);
    m_id(23, 11, 6, 'A', 0x66);
    PIC();

    T();
    b1("A^");
    use_id_fonts();
    gui_button_draw_label(&g_b);
    // Width 9: origin (20, 11). The NUL after the caret draws nothing.
    m_id(21, 12, 6, 'A', 0x33);
    m_id(20, 11, 6, 'A', 0x66);
    PIC();

    T();
    b1("AB");
    use_id_fonts();
    gui_button_draw_label(&g_b);
    // Width 18 - 5 = 13: origin (18, 11).
    m_text(19, 12, 6, 9, "AB", 0x33);
    m_id(18, 11, 6, 'A', 0x66);
    m_id(27, 11, 6, 'B', 0x66);
    PIC();
}

// Added under LBL-1, LBL-10, LBL-11, LBL-12: the two label bits apart from every other bit. Bit 5
// wins over bit 6; bit 6 alone draws nothing; neither one draws the text.
UTEST(controls, LBL_18_label_bits_independent)
{
    enum { DRAWS_TEXT, DRAWS_MSH, DRAWS_NOTHING };
    static const struct {
        uint16_t flags;
        int draws;
    } cases[] = {
        {0x0003, DRAWS_TEXT},    {0xFF9F, DRAWS_TEXT},    {0x0020, DRAWS_MSH},
        {0x002B, DRAWS_MSH},     {0xFFBF, DRAWS_MSH},     {0xFFFF, DRAWS_MSH},
        {0x0040, DRAWS_NOTHING}, {0x004B, DRAWS_NOTHING}, {0xFFDF, DRAWS_NOTHING},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        b1("^A");
        g_b.flags = cases[i].flags;
        if (cases[i].draws == DRAWS_MSH) {
            r_b.label = msh_block(5, 3, 0x70);
        }
        gui_button_draw_label(&g_b);
        if (cases[i].draws == DRAWS_TEXT) {
            m_stem(24, 12, 6, 0x33);
            m_stem(23, 11, 6, 0x77);
        } else if (cases[i].draws == DRAWS_MSH) {
            m_fill(23, 13, 27, 15, 0x70);
        }
        PIC();
        EXPECT_EQ(cases[i].draws == DRAWS_MSH ? 0 : 7, (int)g_drawbuf_erase_enabled);
        if (cases[i].draws == DRAWS_NOTHING) {
            EXPECT_EQ(0x1234, (int)g_gfx_color);
        }
        EXPECT_EQ((int)cases[i].flags, (int)g_b.flags);
    }
}

// ------------------------------------------------------------------------------------- buttons

UTEST(controls, BDR_1_hidden)
{
    T();
    b1("^A");
    g_b.flags = 0x81;
    gui_button_draw(&g_b);
    PIC();
    EXPECT_EQ(0x81, (int)g_b.flags);
    EXPECT_EQ(0, pending());
}

UTEST(controls, BDR_2_full_redraw)
{
    T();
    b1("^A");
    gui_button_draw(&g_b);
    m_fill(10, 8, 39, 19, 0x22);
    m_ring(9, 7, 40, 20, 0x11, 0x33);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x77);
    PIC();
    EXPECT_EQ(2, (int)g_b.flags);
    EXPECT_TRUE(one_mark(8, 6, 42, 22));
}

UTEST(controls, BDR_3_frame_only)
{
    T();
    b1("^A");
    g_b.flags = 2;
    gui_button_draw(&g_b);
    m_ring(9, 7, 40, 20, 0x11, 0x33);
    PIC();
    EXPECT_TRUE(one_mark(8, 6, 42, 22));
}

UTEST(controls, BDR_4_disabled)
{
    T();
    b1("^A");
    g_b.flags = 2;
    g_b.state = 4;
    gui_button_draw(&g_b);
    m_fill(10, 8, 39, 19, 0x22);
    m_ring(9, 7, 40, 20, 0x33, 0x11);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x77);
    PIC();
}

UTEST(controls, BDR_5_disabled_and_redraw)
{
    T();
    b1("^A");
    g_b.state = 4;
    gui_button_draw(&g_b);
    m_fill(10, 8, 39, 19, 0x22);
    m_ring(9, 7, 40, 20, 0x33, 0x11);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x77);
    PIC();
    EXPECT_EQ(2, (int)g_b.flags);
}

UTEST(controls, BDR_6_down)
{
    T();
    b1("^A");
    g_b.flags = 2;
    g_b.state = 0x15;
    gui_button_draw(&g_b);
    m_ring(9, 7, 40, 20, 0x33, 0x11);
    PIC();
}

UTEST(controls, BDR_7_down_and_disabled)
{
    T();
    b1("^A");
    g_b.flags = 2;
    g_b.state = 0x14;
    gui_button_draw(&g_b);
    m_fill(10, 8, 39, 19, 0x22);
    m_ring(9, 7, 40, 20, 0x33, 0x11);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x77);
    PIC();
}

UTEST(controls, BDR_8_selected_highlight)
{
    T();
    b1("^A");
    g_b.flags = 0x0A;
    g_b.state = 7;
    gui_button_draw(&g_b);
    m_ring(9, 7, 40, 20, 0x11, 0x33);
    PIC();
}

UTEST(controls, BDR_9_image_style_redraw)
{
    T();
    b1("x");
    g_b.flags = 1;
    r_b.label = msh_block(4, 2, 0x70);
    gui_button_draw(&g_b);
    m_fill(10, 8, 13, 9, 0x70);
    PIC();
    EXPECT_EQ(0, (int)g_b.flags);
    EXPECT_TRUE(one_mark(10, 8, 13, 9));
}

UTEST(controls, BDR_10_image_style_no_redraw)
{
    T();
    b1("x");
    g_b.flags = 0;
    r_b.label = msh_block(4, 2, 0x70);
    gui_button_draw(&g_b);
    PIC();
    EXPECT_EQ(0, pending());
}

UTEST(controls, BDR_11_image_style_null_label)
{
    T();
    b1("x");
    g_b.flags = 1;
    r_b.label = NULL;
    gui_button_draw(&g_b);
    PIC();
    EXPECT_EQ(0, (int)g_b.flags);
}

UTEST(controls, BDR_12_image_style_no_record)
{
    T();
    b1("x");
    g_b.flags = 1;
    g_b.data = NULL;
    gui_button_draw(&g_b);
    PIC();
    EXPECT_EQ(0, (int)g_b.flags);
}

// Added under BDR-1, BDR-2, BDR-3, BDR-8, BDR-9, BDR-10: each flag bit apart from the others. The
// tested bit clear with the other bits set, the tested bit set with the other bits set, and the
// bits a clear must keep.
UTEST(controls, BDR_13_flag_bits_independent)
{
    enum { NOTHING, RING, PANEL_TEXT, PANEL_NO_LABEL, PANEL_MSH, IMAGE, IMAGE_NOT_DRAWN };
    static const struct {
        uint16_t flags;
        uint16_t picture;
        uint16_t final;
    } cases[] = {
        // Hidden set among others: nothing, nothing changes.
        {0x0080, NOTHING, 0x0080},
        {0x0083, NOTHING, 0x0083},
        {0xFFFF, NOTHING, 0xFFFF},
        // Hidden clear, bit 1 and bit 0 set among others: the panel, bit 0 cleared alone.
        {0x000B, PANEL_TEXT, 0x000A},
        {0xFF1F, PANEL_TEXT, 0xFF1E},
        // The label bits on the same path: bit 6 no label, bit 5 the image.
        {0x0043, PANEL_NO_LABEL, 0x0042},
        {0xFF5F, PANEL_NO_LABEL, 0xFF5E},
        {0x0023, PANEL_MSH, 0x0022},
        {0xFF3F, PANEL_MSH, 0xFF3E},
        // Bit 0 clear, bit 1 set among others: the ring only.
        {0x007E, RING, 0x007E},
        {0xFF7E, RING, 0xFF7E},
        // Bit 1 clear among others: the image path; bit 0 picks the redraw, cleared alone.
        {0x000D, IMAGE, 0x000C},
        {0xFF7D, IMAGE, 0xFF7C},
        {0x000C, IMAGE_NOT_DRAWN, 0x000C},
        {0xFF7C, IMAGE_NOT_DRAWN, 0xFF7C},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        b1("^A");
        g_b.flags = cases[i].flags;
        if (cases[i].picture == PANEL_MSH) {
            r_b.label = msh_block(5, 3, 0x70);
        } else if (cases[i].picture == IMAGE || cases[i].picture == IMAGE_NOT_DRAWN) {
            r_b.label = msh_block(4, 2, 0x70);
        }
        gui_button_draw(&g_b);
        if (cases[i].picture == IMAGE) {
            m_fill(10, 8, 13, 9, 0x70);
        } else if (cases[i].picture == RING) {
            m_ring(9, 7, 40, 20, 0x11, 0x33);
        } else if (cases[i].picture != NOTHING && cases[i].picture != IMAGE_NOT_DRAWN) {
            m_fill(10, 8, 39, 19, 0x22);
            m_ring(9, 7, 40, 20, 0x11, 0x33);
            if (cases[i].picture == PANEL_TEXT) {
                m_stem(24, 12, 6, 0x33);
                m_stem(23, 11, 6, 0x77);
            } else if (cases[i].picture == PANEL_MSH) {
                m_fill(23, 13, 27, 15, 0x70);
            }
        }
        PIC();
        EXPECT_EQ((int)cases[i].final, (int)g_b.flags);
        // The marks' arguments, not only their number: the button's own mark (8, 6, 42, 22), an
        // image's mark first where one is drawn.
        if (cases[i].picture == NOTHING || cases[i].picture == IMAGE_NOT_DRAWN) {
            EXPECT_EQ(0, pending());
        } else if (cases[i].picture == IMAGE) {
            EXPECT_TRUE(one_mark(10, 8, 13, 9));
        } else if (cases[i].picture == PANEL_MSH) {
            static const RECT marks[2] = {{23, 13, 27, 15}, {8, 6, 42, 22}};
            EXPECT_TRUE(marks_are(marks, 2));
        } else {
            EXPECT_TRUE(one_mark(8, 6, 42, 22));
        }
    }
}

// Added under BDR-2, BDR-4, BDR-6, BDR-7: the two state bits apart from every other bit.
UTEST(controls, BDR_14_state_bits_independent)
{
    enum { RAISED, DOWN, DISABLED };
    static const struct {
        uint16_t state;
        int picture;
    } cases[] = {
        {0x0000, DISABLED}, {0x0010, DISABLED}, {0xFFFE, DISABLED}, {0x0001, RAISED},
        {0xFFEF, RAISED},   {0x0011, DOWN},     {0xFFFF, DOWN},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        b1("^A");
        g_b.flags = 2;
        g_b.state = cases[i].state;
        gui_button_draw(&g_b);
        if (cases[i].picture == DISABLED) {
            m_fill(10, 8, 39, 19, 0x22);
            m_ring(9, 7, 40, 20, 0x33, 0x11);
            m_stem(24, 12, 6, 0x33);
            m_stem(23, 11, 6, 0x77);
        } else if (cases[i].picture == DOWN) {
            m_ring(9, 7, 40, 20, 0x33, 0x11);
        } else {
            m_ring(9, 7, 40, 20, 0x11, 0x33);
        }
        PIC();
        EXPECT_EQ((int)cases[i].state, (int)g_b.state);
        EXPECT_TRUE(one_mark(8, 6, 42, 22));
    }
}

// ------------------------------------------------------------------------------------- sliders

UTEST(controls, SLD_1_knob_horizontal)
{
    T();
    sld(10, 5, 40, 8, 0);
    gui_slider_draw(&g_s);
    m_fill(16, 5, 26, 12, 0x22);
    m_ring(16, 5, 26, 12, 0x11, 0x33);
    PIC();
    EXPECT_TRUE(one_mark(16, 5, 26, 12));
}

UTEST(controls, SLD_2_knob_vertical)
{
    T();
    sld(10, 5, 8, 40, 1);
    gui_slider_draw(&g_s);
    m_fill(10, 11, 17, 21, 0x22);
    m_ring(10, 11, 17, 21, 0x11, 0x33);
    PIC();
    EXPECT_TRUE(one_mark(10, 11, 17, 21));
}

UTEST(controls, SLD_3_track_and_knob)
{
    T();
    sld(10, 5, 40, 8, 4);
    gui_slider_draw(&g_s);
    m_fill(9, 4, 50, 13, 0x44);
    m_ring(9, 4, 50, 13, 0x33, 0x11);
    m_fill(16, 5, 26, 12, 0x22);
    m_ring(16, 5, 26, 12, 0x11, 0x33);
    PIC();
    EXPECT_EQ(0, (int)g_s.flags);
    // Both marks in chain order: the ring hides the track's fill edge, so only the rectangle
    // proves the track's mark (review cycle 3, finding 2).
    static const RECT marks[2] = {{9, 4, 50, 13}, {16, 5, 26, 12}};
    EXPECT_TRUE(marks_are(marks, 2));
}

UTEST(controls, SLD_4_erase_knob)
{
    T();
    sld(10, 5, 40, 8, 8);
    gui_slider_draw(&g_s);
    m_fill(16, 5, 26, 12, 0x44);
    PIC();
    EXPECT_EQ(0, (int)g_s.flags);
    EXPECT_TRUE(one_mark(16, 5, 26, 12));
}

UTEST(controls, SLD_5_bar_horizontal)
{
    T();
    sld(10, 5, 40, 8, 2);
    r_s.knob_start = 9;
    gui_slider_draw(&g_s);
    m_fill(10, 5, 33, 12, 0x22);
    m_ring(10, 5, 33, 12, 0x11, 0x33);
    PIC();
    EXPECT_TRUE(one_mark(10, 5, 33, 12));
}

UTEST(controls, SLD_6_bar_vertical)
{
    T();
    sld(10, 5, 8, 40, 3);
    r_s.knob_end = 30;
    gui_slider_draw(&g_s);
    m_fill(10, 11, 17, 43, 0x22);
    m_ring(10, 11, 17, 43, 0x11, 0x33);
    PIC();
    EXPECT_TRUE(one_mark(10, 11, 17, 43));
}

UTEST(controls, SLD_7_bar_erase)
{
    T();
    sld(10, 5, 40, 8, 0x0A);
    gui_slider_draw(&g_s);
    m_fill(10, 5, 33, 12, 0x44);
    PIC();
    EXPECT_EQ(2, (int)g_s.flags);
    EXPECT_TRUE(one_mark(10, 5, 33, 12));
}

UTEST(controls, SLD_8_high_byte)
{
    T320();
    sld(10, 5, 300, 8, 0);
    r_s.knob_start = 0x0102;
    r_s.knob_end = 0x010C;
    gui_slider_draw(&g_s);
    m_fill(268, 5, 278, 12, 0x22);
    m_ring(268, 5, 278, 12, 0x11, 0x33);
    PIC();
}

UTEST(controls, SLD_9_cursor_over_knob)
{
    T();
    sld(10, 5, 40, 8, 0);
    cursor_on(20, 8);
    gui_slider_draw(&g_s);
    m_fill(16, 5, 26, 12, 0x22);
    m_ring(16, 5, 26, 12, 0x11, 0x33);
    m_cursor(20, 8);
    PIC();
    g_mouse_present = 0;
}

// Added under SLD-3: the track drawn on a vertical slider; clearing bit 2 keeps bit 0, and the knob
// is vertical on the same call.
UTEST(controls, SLD_10_track_keeps_vertical)
{
    T();
    sld(10, 5, 8, 40, 5);
    gui_slider_draw(&g_s);
    m_fill(9, 4, 18, 45, 0x44);
    m_ring(9, 4, 18, 45, 0x33, 0x11);
    m_fill(10, 11, 17, 21, 0x22);
    m_ring(10, 11, 17, 21, 0x11, 0x33);
    PIC();
    EXPECT_EQ(1, (int)g_s.flags);
    static const RECT marks[2] = {{9, 4, 18, 45}, {10, 11, 17, 21}};
    EXPECT_TRUE(marks_are(marks, 2));
}

// Added under SLD-3, SLD-4, SLD-5, SLD-6, SLD-7: each of the four bits set and clear with the
// others set, and the bits above them kept through both clears.
UTEST(controls, SLD_11_flag_bits_independent)
{
    static const struct {
        uint16_t flags;
        int16_t w, h;
        int16_t track;
        int16_t x1, y1, x2, y2;
        int16_t erase;
        uint16_t final;
    } cases[] = {
        // Bit 2 set, cleared alone.
        {0xFF05, 8, 40, 1, 10, 11, 17, 21, 0, 0xFF01},
        {0x0006, 40, 8, 1, 10, 5, 33, 12, 0, 0x0002},
        {0x0007, 8, 40, 1, 10, 11, 17, 43, 0, 0x0003},
        {0x000C, 40, 8, 1, 16, 5, 26, 12, 1, 0x0000},
        {0x000D, 8, 40, 1, 10, 11, 17, 21, 1, 0x0001},
        {0x000E, 40, 8, 1, 10, 5, 33, 12, 1, 0x0002},
        {0x000F, 8, 40, 1, 10, 11, 17, 43, 1, 0x0003},
        // One tested bit clear, every other bit set.
        {0xFFFB, 8, 40, 0, 10, 11, 17, 43, 1, 0xFFF3}, // bit 2
        {0xFFFE, 40, 8, 1, 10, 5, 33, 12, 1, 0xFFF2},  // bit 0
        {0xFFFD, 8, 40, 1, 10, 11, 17, 21, 1, 0xFFF1}, // bit 1
        {0xFFF7, 8, 40, 1, 10, 11, 17, 43, 0, 0xFFF3}, // bit 3
        // Every bit set.
        {0xFFFF, 8, 40, 1, 10, 11, 17, 43, 1, 0xFFF3},
        // The four clear, the bits above them set; each one on its own beside them.
        {0xFFF0, 40, 8, 0, 16, 5, 26, 12, 0, 0xFFF0},
        {0xFFF1, 8, 40, 0, 10, 11, 17, 21, 0, 0xFFF1},
        {0xFFF2, 40, 8, 0, 10, 5, 33, 12, 0, 0xFFF2},
        {0xFFF3, 8, 40, 0, 10, 11, 17, 43, 0, 0xFFF3},
        {0xFFF8, 40, 8, 0, 16, 5, 26, 12, 1, 0xFFF0},
        // Bit 3 set with bit 0 or bit 1, no bit 2.
        {0x0009, 8, 40, 0, 10, 11, 17, 21, 1, 0x0001},
        {0x000B, 8, 40, 0, 10, 11, 17, 43, 1, 0x0003},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        sld(10, 5, cases[i].w, cases[i].h, cases[i].flags);
        gui_slider_draw(&g_s);
        if (cases[i].track != 0) {
            int x2 = 10 + cases[i].w;
            int y2 = 5 + cases[i].h;
            m_fill(9, 4, x2, y2, 0x44);
            m_ring(9, 4, x2, y2, 0x33, 0x11);
        }
        if (cases[i].erase != 0) {
            m_fill(cases[i].x1, cases[i].y1, cases[i].x2, cases[i].y2, 0x44);
        } else {
            m_fill(cases[i].x1, cases[i].y1, cases[i].x2, cases[i].y2, 0x22);
            m_ring(cases[i].x1, cases[i].y1, cases[i].x2, cases[i].y2, 0x11, 0x33);
        }
        PIC();
        EXPECT_EQ((int)cases[i].final, (int)g_s.flags);
        // Both marks' rectangles, chain order: the track's from its own geometry, then the knob's
        // or bar's.
        const RECT knob = {cases[i].x1, cases[i].y1, cases[i].x2, cases[i].y2};
        if (cases[i].track != 0) {
            const RECT marks[2] = {{9, 4, (int16_t)(10 + cases[i].w), (int16_t)(5 + cases[i].h)},
                                   knob};
            EXPECT_TRUE(marks_are(marks, 2));
        } else {
            EXPECT_TRUE(marks_are(&knob, 1));
        }
    }
}

// Added under SLD-3: on a target with margins the rings stay at x with gfx_line (no margin) while
// the fills are moved twice, so no ring hides a fill's edge: the track's and the knob's rectangles
// are drawn exposed (review cycle 3, notes 3, v58's picture side).
UTEST(controls, SLD_12_margins)
{
    TM();
    sld(10, 5, 40, 8, 4);
    gui_slider_draw(&g_s);
    // Track fill (9, 4)-(50, 13): gfx_fill_rect adds the margins once and gfx_hline again.
    m_fill(17, 8, 58, 17, 0x44);
    // Its ring: rows moved by (4, 2), columns not (kept quirk).
    m_hline(13, 54, 6, 0x33);
    m_vline(50, 4, 13, 0x33);
    m_hline(13, 54, 15, 0x11);
    m_vline(9, 4, 13, 0x11);
    // Knob (16, 5)-(26, 12), the same way.
    m_fill(24, 9, 34, 16, 0x22);
    m_hline(20, 30, 7, 0x11);
    m_vline(26, 5, 12, 0x11);
    m_hline(20, 30, 14, 0x33);
    m_vline(16, 5, 12, 0x33);
    PIC();
    static const RECT marks[2] = {{13, 6, 54, 15}, {20, 7, 30, 14}};
    EXPECT_TRUE(marks_are(marks, 2));
}

// -------------------------------------------------------------------------------- text inputs

// The box of INP1 and its bits; TF1 text "ABCDE" at (20, 30), underline as given.
static void m_input_box(int x1, int y1, int x2, int y2)
{
    m_fill(x1, y1, x2, y2, 0x44);
    m_ring(x1 - 1, y1 - 1, x2 + 1, y2 + 1, 0x33, 0x11);
}

UTEST(controls, INP_1_redraw_flag)
{
    T();
    font_set(tf1);
    inp1("ABCDE", 2);
    gui_input_draw(&g_i);
    m_input_box(18, 28, 41, 39);
    m_glyphs(20, 30, 6, 4, 5, 0x55);
    m_hline(28, 31, 36, 0x22);
    PIC();
    EXPECT_EQ(0, (int)g_i.flags);
}

UTEST(controls, INP_2_no_redraw_flag)
{
    T();
    font_set(tf1);
    inp1("ABCDE", 2);
    g_i.flags = 0;
    gui_input_draw(&g_i);
    PIC();
    EXPECT_EQ(0, pending());
}

UTEST(controls, INP_3_erase_restore_without_redraw)
{
    ASSERT_TRUE(start());
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *db = drawbuf_create(80, 60, 0, N_UPDATE, 1024, 10, &pos, &margin);
    ASSERT_TRUE(db != NULL);
    memset(db->bits, PREFILL, 4800);
    drawbuf_present();
    defaults();
    m_fill(0, 0, 79, 59, PREFILL);
    RECT r = {4, 4, 7, 7};
    drawbuf_erase_save(&r);                 // saved EEh
    memset(db->bits + 4 * 80 + 4, 0x90, 4); // overdrawn
    marks_clear();
    font_set(tf1);
    inp1("ABCDE", 2);
    g_i.flags = 0;
    gui_input_draw(&g_i);
    PIC(); // restored although flags bit 0 is clear
    drawbuf_free(db);
}

// [DR-1.0.1 #82] Added under INP-1, INP-3 (review cycle 5, note 3): flags 1 and a saved rectangle
// overlapping the box. The restore comes first: its overdrawn pixel (14, 24), outside the box, is
// restored, and the box is drawn over the restored pixels inside it.
UTEST(controls, INP_27_erase_restore_under_box)
{
    ASSERT_TRUE(start());
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *db = drawbuf_create(80, 60, 0, N_UPDATE, 1024, 10, &pos, &margin);
    ASSERT_TRUE(db != NULL);
    memset(db->bits, PREFILL, 4800);
    drawbuf_present();
    defaults();
    m_fill(0, 0, 79, 59, PREFILL);
    RECT r = {14, 24, 25, 33};
    drawbuf_erase_save(&r); // saved EEh, over the box's top-left corner
    ASSERT_EQ(1, (int)db->n_erase);
    db->bits[24 * 80 + 14] = 0x90; // overdrawn outside the box
    marks_clear();
    font_set(tf1);
    inp1("ABCDE", 2);
    gui_input_draw(&g_i);
    m_input_box(18, 28, 41, 39);
    m_glyphs(20, 30, 6, 4, 5, 0x55);
    m_hline(28, 31, 36, 0x22);
    PIC();
    EXPECT_EQ(0, (int)db->n_erase);
    EXPECT_EQ(0, (int)g_i.flags);
    drawbuf_free(db);
}

UTEST(controls, INP_4_no_erase_buffer)
{
    T();
    font_set(tf1);
    inp1("ABCDE", 2);
    gui_input_draw(&g_i); // no restore, no fault, the box drawn
    m_input_box(18, 28, 41, 39);
    m_glyphs(20, 30, 6, 4, 5, 0x55);
    m_hline(28, 31, 36, 0x22);
    PIC();
    // AD-12 (n): no current buffer, flags 0: the restore is skipped.
    drawbuf_free(g_drawbuf_current);
    g_i.flags = 0;
    gui_input_draw(&g_i);
    EXPECT_TRUE(g_drawbuf_current == NULL);
}

UTEST(controls, INP_5_box)
{
    T();
    use_id_fonts();
    font_set(idft1);
    inp1("ABCDE", 2);
    int16_t r = gui_input_edit(&g_i, 0);
    EXPECT_EQ(7, (int)r);
    m_input_box(18, 28, 41, 39);
    m_text(20, 30, 6, 4, "ABCDE", 0x55);
    m_hline(28, 31, 36, 0x22);
    PIC();
    EXPECT_TRUE(one_mark(17, 27, 43, 41));
    EXPECT_EQ(20, (int)g_i.x);
    EXPECT_EQ(30, (int)g_i.y);
    EXPECT_EQ(20, (int)g_i.w);
}

UTEST(controls, INP_6_cursor_below_0)
{
    T();
    font_set(tf1);
    inp1("ABCDE", -1);
    r_i.scroll = 3;
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(0, (int)r_i.cursor);
    EXPECT_EQ(0, (int)r_i.scroll);
}

// [DR-1.0.1 #82] Added under INP-6 (mutation gate, cycle 6): a negative scroll with the cursor
// below 0 is set to 0 by the prelude itself; the scroll clamp after it would keep -2 (0 < -2 is
// false) and the text would start two bytes before the buffer.
UTEST(controls, INP_28_cursor_and_scroll_negative)
{
    T();
    font_set(tf1);
    inp1("ABCDE", -1);
    r_i.scroll = -2;
    EXPECT_EQ(7, (int)gui_input_edit(&g_i, 0));
    EXPECT_EQ(0, (int)r_i.cursor);
    EXPECT_EQ(0, (int)r_i.scroll);
    m_input_box(18, 28, 41, 39);
    m_glyphs(20, 30, 6, 4, 5, 0x55);
    m_hline(20, 23, 36, 0x22);
    PIC();
}

UTEST(controls, INP_7_cursor_past_end)
{
    T();
    font_set(tf1);
    inp1("ABCDE", 6);
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(5, (int)r_i.cursor);
}

UTEST(controls, INP_8_cursor_at_end)
{
    T();
    use_id_fonts();
    font_set(idft1);
    inp1("ABCDE", 5);
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(5, (int)r_i.cursor);
    EXPECT_EQ(1, (int)r_i.scroll);
    m_input_box(18, 28, 41, 39);
    m_text(20, 30, 6, 4, "BCDE", 0x55); // scrolled by one: B first
    m_hline(36, 38, 36, 0x22);
    PIC();
}

UTEST(controls, INP_9_scroll_past_cursor)
{
    T();
    font_set(tf1);
    inp1("ABCDE", 3);
    r_i.scroll = 4;
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(3, (int)r_i.scroll);
}

UTEST(controls, INP_10_scroll_equal)
{
    T();
    font_set(tf1);
    inp1("ABCDE", 3);
    r_i.scroll = 3;
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(3, (int)r_i.scroll);
    EXPECT_EQ(3, (int)r_i.cursor);
}

UTEST(controls, INP_11_w_exact_five)
{
    T();
    use_id_fonts();
    font_set(idft1);
    inp1("ABCDEFGHIJ", 8);
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(5, (int)r_i.scroll);
    m_input_box(18, 28, 41, 39);
    m_text(20, 30, 6, 4, "FGHIJ", 0x55);
    m_hline(32, 35, 36, 0x22); // x + 12: 'I'
    PIC();
}

UTEST(controls, INP_12_w_one_wider)
{
    T();
    use_id_fonts();
    font_set(idft1);
    inp1("ABCDEFGHIJ", 8);
    g_i.w = 21;
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(4, (int)r_i.scroll);
    m_input_box(18, 28, 42, 39);
    m_text(20, 30, 6, 4, "EFGHI", 0x55);
    m_hline(36, 39, 36, 0x22); // x + 16: 'I'
    PIC();
}

UTEST(controls, INP_13_below_one_advance)
{
    T();
    font_set(tf1);
    inp1("ABCDE", 0);
    g_i.w = 3;
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(1, (int)r_i.scroll);
    m_input_box(18, 28, 24, 39);
    m_hline(20, 23, 36, 0x22);
    PIC();
}

UTEST(controls, INP_14_glyph_fit)
{
    T();
    font_set(tf1);
    inp1("ABCDE", 0);
    g_i.w = 19;
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(0, (int)r_i.scroll);
    m_input_box(18, 28, 40, 39);
    m_glyphs(20, 30, 6, 4, 4, 0x55);
    m_hline(20, 23, 36, 0x22);
    PIC();
    T();
    font_set(tf1);
    inp1("ABCDE", 0);
    g_i.w = 20;
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(0, (int)r_i.scroll);
    m_input_box(18, 28, 41, 39);
    m_glyphs(20, 30, 6, 4, 5, 0x55);
    m_hline(20, 23, 36, 0x22);
    PIC();
}

UTEST(controls, INP_15_cut_byte_restored)
{
    T();
    font_set(tf1);
    inp1("ABCDE", 0);
    g_i.w = 19;
    gui_input_edit(&g_i, 0);
    EXPECT_STREQ("ABCDE", r_i.buf);
}

UTEST(controls, INP_16_cursor_colours)
{
    static const struct {
        uint16_t gui, state;
        int color;
    } cases[] = {
        {0, 0, 0x22},
        {0, 1, 0x22},
        {1, 0, 0x56},
        {1, 1, 0x57},
        // Added cases: bit 0 of the state word alone picks the colour; state 2 is an edited input.
        {1, 2, 0x56},
        {1, 3, 0x57},
        {1, 0xFFFE, 0x56},
        {1, 0xFFFF, 0x57},
        // Added cases: bit 0 of g_gui_state alone turns the cursor colour on.
        {3, 0, 0x56},
        {3, 1, 0x57},
        {0xFFFF, 0, 0x56},
        {0xFFFF, 1, 0x57},
        {2, 1, 0x22},
        {0xFFFE, 1, 0x22},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        font_set(tf1);
        inp1("AB", 0);
        g_gui_state = cases[i].gui;
        g_i.state = cases[i].state;
        gui_input_edit(&g_i, 0);
        m_input_box(18, 28, 41, 39);
        m_glyphs(20, 30, 6, 4, 2, 0x55);
        m_hline(20, 23, 36, cases[i].color);
        PIC();
    }
}

UTEST(controls, INP_17_other_gui_state_bit)
{
    T();
    font_set(tf1);
    inp1("AB", 0);
    g_gui_state = 2;
    gui_input_edit(&g_i, 0);
    m_input_box(18, 28, 41, 39);
    m_glyphs(20, 30, 6, 4, 2, 0x55);
    m_hline(20, 23, 36, 0x22);
    PIC();
}

UTEST(controls, INP_18_current_font_not_text_font)
{
    T();
    font_set(tf0);
    inp1("ABCDE", 2);
    gui_input_edit(&g_i, 0);
    m_input_box(18, 28, 41, 39);
    m_glyphs(20, 30, 5, 3, 5, 0x55);
    m_hline(26, 28, 35, 0x22);
    PIC();
    EXPECT_TRUE(g_font == tf0);
}

UTEST(controls, INP_19_empty_text)
{
    T();
    font_set(tf1);
    inp1("", 0);
    gui_input_edit(&g_i, 0);
    m_input_box(18, 28, 41, 39);
    m_hline(20, 22, 36, 0x22);
    PIC();
}

// gui_input_draw's bracket: the cursor is erased before the box and drawn after it, on top.
UTEST(controls, INP_21_cursor_over_box)
{
    T();
    font_set(tf1);
    inp1("ABCDE", 2);
    cursor_on(30, 33);
    gui_input_draw(&g_i);
    m_input_box(18, 28, 41, 39);
    m_glyphs(20, 30, 6, 4, 5, 0x55);
    m_hline(28, 31, 36, 0x22);
    m_cursor(30, 33);
    PIC();
    EXPECT_EQ(0, (int)g_i.flags);
    g_mouse_present = 0;
}

// Added under INP-8: at the end of the text the walk takes a space's advance (3 here), not the
// NUL's own width (2 in this font): w 19 scrolls by one (16 + 3 reaches w, 16 + 2 would not).
UTEST(controls, INP_24_end_cell_takes_a_space)
{
    T();
    font_set(tf1);
    inp1("ABCD", 4);
    g_i.w = 19;
    gui_input_edit(&g_i, 0);
    EXPECT_EQ(1, (int)r_i.scroll);
    EXPECT_EQ(4, (int)r_i.cursor);
    m_input_box(18, 28, 40, 39);
    m_glyphs(20, 30, 6, 4, 3, 0x55);
    m_hline(32, 34, 36, 0x22);
    PIC();
}

// A font of height 6 whose glyphs are the identity rows of id_font_make and whose advances differ
// by letter: A..J advance 5, 3, 6, 4, 7, 5, 3, 6, 4, 7, space 8, the rest 9.
static FONT *adv_font(void)
{
    uint8_t *b = block_new(98 + (size_t)96 * 6);
    b[0] = 6;
    b[1] = 1;
    memset(b + 2, 8, 96);
    b[2] = 7; // space: advance 8
    static const uint8_t advance[10] = {5, 3, 6, 4, 7, 5, 3, 6, 4, 7};
    for (int i = 0; i < 10; i++) {
        b[2 + ('A' - 0x20) + i] = (uint8_t)(advance[i] - 1);
    }
    for (int i = 0; i < 96; i++) {
        memset(b + 98 + (size_t)i * 6, 0x20 + i, 6);
    }
    return (FONT *)b;
}

// Added under INP-5, INP-8, INP-11, INP-12, INP-14: which characters the box shows and which one
// the cursor's cell and the walk measure, in the font of different advances: the window, the
// glyphs, the pen's walk from scroll (not from the start of the buffer) and the character under the
// cursor.
UTEST(controls, INP_25_text_identity)
{
    static const struct {
        const char *text;
        int16_t w, scroll, cursor, scroll_out;
        const char *shown;
        int16_t xs[5];
        int16_t under_x, under_end;
    } cases[] = {
        // Cursor on D: A + B + C = 14 is the pen; the walk ends with D's 18 < 20. E would not fit.
        {"ABCDEFGHIJ", 20, 0, 3, 0, "ABCD", {20, 25, 28, 34, 0}, 34, 37},
        // Cursor on E (7): scroll 0 reaches 25, scroll 1 reaches 20 (w <= pen), scroll 2 fits.
        {"ABCDEFGHIJ", 20, 0, 4, 2, "CDE", {20, 26, 30, 0, 0}, 30, 36},
        // Cursor on I, the first window that fits starts at F.
        {"ABCDEFGHIJ", 20, 0, 8, 5, "FGHI", {20, 25, 28, 34, 0}, 34, 37},
        // Scroll past the cursor comes back to it: the cell is D's.
        {"ABCDEFGHIJ", 20, 4, 3, 3, "DEFG", {20, 24, 31, 36, 0}, 20, 23},
        // At the end of the text the cell is a space's advance (8), after A and B (8).
        {"AB", 20, 0, 2, 0, "AB", {20, 25, 0, 0, 0}, 28, 35},
        // The fit test: exactly w fits, one past does not.
        {"ABCD", 18, 0, 0, 0, "ABCD", {20, 25, 28, 34, 0}, 20, 24},
        {"ABCD", 17, 0, 0, 0, "ABC", {20, 25, 28, 0, 0}, 20, 24},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        font_set(adv_font());
        inp1(cases[i].text, cases[i].cursor);
        g_i.w = cases[i].w;
        r_i.scroll = cases[i].scroll;
        EXPECT_EQ(7, (int)gui_input_edit(&g_i, 0));
        EXPECT_EQ(cases[i].scroll_out, (int)r_i.scroll);
        EXPECT_EQ((int)cases[i].cursor, (int)r_i.cursor);
        m_input_box(18, 28, 21 + cases[i].w, 39);
        for (int c = 0; cases[i].shown[c] != '\0'; c++) {
            m_id(cases[i].xs[c], 30, 6, cases[i].shown[c], 0x55);
        }
        m_hline(cases[i].under_x, cases[i].under_end, 36, 0x22);
        PIC();
        EXPECT_STREQ(cases[i].text, r_i.buf);
    }
}

// Added under INP-5: on a target with margins the input box's fill is moved twice and the ring's
// columns not at all, so no ring pixel covers an edge of the fill (v46's kind).
UTEST(controls, INP_26_margins)
{
    TM();
    font_set(tf1);
    inp1("ABCDE", 2);
    gui_input_edit(&g_i, 0);
    m_fill(26, 32, 49, 43, 0x44);
    m_hline(21, 46, 29, 0x33);
    m_vline(42, 27, 40, 0x33);
    m_hline(21, 46, 42, 0x11);
    m_vline(17, 27, 40, 0x11);
    m_glyphs(24, 32, 6, 4, 5, 0x55);
    m_hline(32, 35, 38, 0x22);
    PIC();
    EXPECT_TRUE(one_mark(21, 29, 47, 43));
}

// Added under INP-1, INP-2: bit 0 alone picks the redraw, and the clear keeps every other bit.
UTEST(controls, INP_22_redraw_bit_independent)
{
    static const struct {
        uint16_t flags;
        int draws;
        uint16_t final;
    } cases[] = {
        {0x000F, 1, 0x000E}, {0x8001, 1, 0x8000}, {0xFFFF, 1, 0xFFFE},
        {0x0002, 0, 0x0002}, {0xFFFE, 0, 0xFFFE},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        font_set(tf1);
        inp1("ABCDE", 2);
        g_i.flags = cases[i].flags;
        gui_input_draw(&g_i);
        if (cases[i].draws != 0) {
            m_input_box(18, 28, 41, 39);
            m_glyphs(20, 30, 6, 4, 5, 0x55);
            m_hline(28, 31, 36, 0x22);
        }
        PIC();
        EXPECT_EQ((int)cases[i].final, (int)g_i.flags);
    }
}

// Added under INP-7, INP-9, INP-10: cursor, scroll and length are compared as whole words past the
// low byte: a scroll window crossing 256, and a length of 512 whose low byte is below the cursor's.
UTEST(controls, INP_23_whole_word_comparisons)
{
    static const struct {
        size_t len;
        int16_t scroll, cursor;
        int underline_x;
    } cases[] = {{300, 254, 256, 28}, {512, 256, 258, 28}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        font_set(tf1);
        inp1("", 0);
        r_i.buf = (char *)block_new(cases[i].len + 1);
        memset(r_i.buf, 'A', cases[i].len);
        r_i.scroll = cases[i].scroll;
        r_i.cursor = cases[i].cursor;
        gui_input_edit(&g_i, 0);
        EXPECT_EQ((int)cases[i].scroll, (int)r_i.scroll);
        EXPECT_EQ((int)cases[i].cursor, (int)r_i.cursor);
        m_input_box(18, 28, 41, 39);
        m_glyphs(20, 30, 6, 4, 5, 0x55);
        m_hline(cases[i].underline_x, cases[i].underline_x + 3, 36, 0x22);
        PIC();
    }
}

// -------------------------------------------------------------------------------- item colours

UTEST(controls, LIC_1_plain_current)
{
    T();
    lst1();
    EXPECT_EQ(0x63, (int)gui_list_item_color(&g_l, 2));
}

UTEST(controls, LIC_2_plain_other_marks_ignored)
{
    T();
    lst1();
    list_marks[3] = 1;
    EXPECT_EQ(0x61, (int)gui_list_item_color(&g_l, 3));
}

UTEST(controls, LIC_3_markable_current_unmarked)
{
    T();
    lst1();
    g_l.state = 1;
    EXPECT_EQ(0x63, (int)gui_list_item_color(&g_l, 2));
}

UTEST(controls, LIC_4_markable_current_marked)
{
    T();
    lst1();
    g_l.state = 1;
    list_marks[2] = 0x0100;
    EXPECT_EQ(0x64, (int)gui_list_item_color(&g_l, 2));
}

UTEST(controls, LIC_5_markable_other_marked)
{
    T();
    lst1();
    g_l.state = 1;
    list_marks[3] = 1;
    EXPECT_EQ(0x62, (int)gui_list_item_color(&g_l, 3));
}

UTEST(controls, LIC_6_markable_other_unmarked)
{
    T();
    lst1();
    g_l.state = 1;
    EXPECT_EQ(0x61, (int)gui_list_item_color(&g_l, 3));
}

UTEST(controls, LIC_7_state_2_is_plain)
{
    T();
    lst1();
    g_l.state = 2;
    list_marks[2] = 1;
    list_marks[3] = 1;
    EXPECT_EQ(0x63, (int)gui_list_item_color(&g_l, 2));
    EXPECT_EQ(0x61, (int)gui_list_item_color(&g_l, 3));
}

UTEST(controls, LIC_8_item_minus_one)
{
    T();
    lst1();
    g_l.state = 1;
    r_l.marks = (int16_t *)block_new(6 * 2);
    EXPECT_EQ(0x61, (int)gui_list_item_color(&g_l, -1));
    // D-10, Q-3: current -1 and item -1 take the current branch without reading before the block.
    r_l.current = -1;
    EXPECT_EQ(0x63, (int)gui_list_item_color(&g_l, -1));
}

// Added under LIC-1, LIC-3, LIC-4, LIC-5, LIC-6, LIC-7: the state bit, the mark word and the item
// comparison each apart from the rest.
UTEST(controls, LIC_9_bits_independent)
{
    static const struct {
        int16_t current;
        uint16_t state;
        int16_t item;
        int16_t mark;
        int color;
    } cases[] = {
        // State bit 0 set among others: marks count.
        {2, 0x0003, 3, 1, 0x62},
        {2, 0xFFFF, 3, 1, 0x62},
        {2, 0x0003, 2, 1, 0x64},
        {2, 0xFFFF, 2, 1, 0x64},
        {2, 0x0003, 3, 0, 0x61},
        {2, 0xFFFF, 2, 0, 0x63},
        // State bit 0 clear among others: marks ignored.
        {2, 0xFFFE, 3, 1, 0x61},
        {2, 0xFFFE, 2, 1, 0x63},
        {2, 0x0002, 2, 0x0100, 0x63},
        // A mark's other bits, in both branches.
        {2, 1, 3, 0x0100, 0x62},
        {2, 1, 2, -32768, 0x64},
        {2, 1, 3, -32768, 0x62},
        {2, 1, 3, -1, 0x62},
        // The item and current compared as whole words.
        {0x0102, 0, 2, 0, 0x61},
        {0x0102, 1, 2, 1, 0x62},
        // [DR-1.0.1 #82] Review cycle 5, finding 1: item 0 of a markable list, both sides of D-10's
        // item >= 0 (LIC-8 has -1): marked 1 and Enter's -1, as another row and as the current one.
        {2, 1, 0, 1, 0x62},
        {0, 1, 0, 1, 0x64},
        {2, 1, 0, -1, 0x62},
        {0, 1, 0, -1, 0x64},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        lst1();
        r_l.current = cases[i].current;
        g_l.state = cases[i].state;
        list_marks[cases[i].item] = cases[i].mark;
        EXPECT_EQ(cases[i].color, (int)gui_list_item_color(&g_l, cases[i].item));
    }
}

// ------------------------------------------------------------------------------------ tab stops

// Pen (10, 20), TF1, colour 34h (the default's low byte).
static void tab_begin(void)
{
    font_set(tf1);
    text_move_to(10, 20);
}

UTEST(controls, TAB_1_no_tab)
{
    T();
    tab_begin();
    text_draw_tabbed("AB");
    m_stem(10, 20, 6, 0x34);
    m_stem(14, 20, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_2_stop)
{
    T();
    tab_begin();
    text_draw_tabbed("A~12~B");
    m_stem(10, 20, 6, 0x34);
    m_stem(22, 20, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_3_two_stops)
{
    T();
    tab_begin();
    text_draw_tabbed("~3~A~7~B");
    m_stem(13, 20, 6, 0x34);
    m_stem(17, 20, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_4_five_digits)
{
    T();
    tab_begin();
    text_draw_tabbed("~00008~B");
    m_stem(18, 20, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_5_sixth_digit_swallowed)
{
    T();
    tab_begin();
    text_draw_tabbed("~000081~B");
    m_stem(18, 20, 6, 0x34); // the '~' glyph
    m_stem(22, 20, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_6_empty_number)
{
    T();
    tab_begin();
    text_draw_tabbed("~~B");
    m_stem(10, 20, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_7_not_a_number)
{
    T();
    tab_begin();
    text_draw_tabbed("~x~B");
    m_stem(10, 20, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_8_negative)
{
    T();
    tab_begin();
    text_draw_tabbed("~-3~B");
    m_stem(7, 20, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_9_next_char_untested)
{
    T();
    tab_begin();
    text_draw_tabbed("~5~~Z");
    m_stem(15, 20, 6, 0x34); // the '~' glyph
    m_stem(19, 20, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_10_end_after_a_stop)
{
    T();
    tab_begin();
    text_draw_tabbed(exact_text("AB~12~"));
    m_stem(10, 20, 6, 0x34);
    m_stem(14, 20, 6, 0x34);
    PIC();
    EXPECT_EQ(22, (int)g_text_x);
}

UTEST(controls, TAB_11_end_in_the_number)
{
    T();
    tab_begin();
    text_draw_tabbed(exact_text("A~12"));
    m_stem(10, 20, 6, 0x34);
    PIC();
    EXPECT_EQ(22, (int)g_text_x);
}

// [DR-1.0.1 #82] Added under TAB-11 (AD-12 (h), mutation gate, cycle 6): known bytes after the NUL,
// "9~B", so a number walk that passes the NUL shows: it would close at that '~' and draw B at 22.
UTEST(controls, TAB_18_number_stops_at_the_nul)
{
    static const char s[] = {'A', '~', '1', '2', '\0', '9', '~', 'B', '\0'};
    T();
    tab_begin();
    text_draw_tabbed(s);
    m_stem(10, 20, 6, 0x34); // A only
    PIC();
    EXPECT_EQ(22, (int)g_text_x);
}

UTEST(controls, TAB_12_end_at_once)
{
    T();
    tab_begin();
    text_draw_tabbed(exact_text("~"));
    PIC();
    EXPECT_EQ(10, (int)g_text_x);
}

UTEST(controls, TAB_13_start_y)
{
    T();
    tab_begin();
    text_draw_tabbed("A\nB~3~C");
    m_stem(10, 20, 6, 0x34);
    m_stem(14, 27, 6, 0x34);
    m_stem(13, 20, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_14_double_origin)
{
    TM();
    tab_begin();
    text_draw_tabbed("~3~A");
    m_stem(21, 24, 6, 0x34);
    PIC();
}

UTEST(controls, TAB_15_16_bit_wrap)
{
    T();
    tab_begin();
    text_draw_tabbed("~32768~");
    EXPECT_EQ(-32758, (int)g_text_x);
    text_move_to(10, 20);
    text_draw_tabbed("~32768~A");
    EXPECT_EQ(-32754, (int)g_text_x);
    PIC();
    text_move_to(10, 20);
    text_draw_tabbed("~99999~");
    EXPECT_EQ(-31063, (int)g_text_x);
    text_move_to(10, 20);
    text_draw_tabbed("~99999~A");
    EXPECT_EQ(-31059, (int)g_text_x);
    PIC();
}

UTEST(controls, TAB_16_colour)
{
    T();
    tab_begin();
    gfx_set_color(0x66);
    text_draw_tabbed("A~6~B");
    m_stem(10, 20, 6, 0x66);
    m_stem(16, 20, 6, 0x66);
    PIC();
    EXPECT_EQ(0x66, (int)g_gfx_color);
}

// Added under TAB-2, TAB-3, TAB-5, TAB-9, TAB-13: which character is drawn at each stop, in the
// identity font of advance 9 (the sixth digit's swallow and the untested next char are visible).
UTEST(controls, TAB_17_text_identity)
{
    static const struct {
        const char *s;
        struct {
            int x, y;
            char c;
        } glyph[3];
        int n;
    } cases[] = {
        {"A~12~B", {{10, 20, 'A'}, {22, 20, 'B'}}, 2},
        {"~3~A~7~B", {{13, 20, 'A'}, {17, 20, 'B'}}, 2},
        // [DR-1.0.1 #82] Review cycle 4, note 3: a stop whose number is shorter than the one
        // before it: the terminator ends "3" so the "2" of "12" cannot follow it.
        {"~12~A~3~B", {{22, 20, 'A'}, {13, 20, 'B'}}, 2},
        {"~000081~B", {{18, 20, '~'}, {27, 20, 'B'}}, 2},
        {"~5~~Z", {{15, 20, '~'}, {24, 20, 'Z'}}, 2},
        {"A\nB~3~C", {{10, 20, 'A'}, {19, 27, 'B'}, {13, 20, 'C'}}, 3},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        use_id_fonts();
        font_set(idf1);
        text_move_to(10, 20);
        text_draw_tabbed(cases[i].s);
        for (int g = 0; g < cases[i].n; g++) {
            m_id(cases[i].glyph[g].x, cases[i].glyph[g].y, 6, cases[i].glyph[g].c, 0x34);
        }
        PIC();
    }
}

// --------------------------------------------------------------------------------------- lists

// LST1's fill and sunken ring at h 32.
static void m_list_box(void)
{
    m_fill(10, 20, 69, 51, 0x44);
    m_ring(9, 19, 70, 52, 0x33, 0x11);
}

// LST1 in the identity fonts, so a picture proves which item each row shows (review cycle 3,
// finding 1): idf0, idf1, idf2 in the font slots, the current font idf2.
static void lst1_id(void)
{
    lst1();
    use_id_fonts();
}

UTEST(controls, LDR_1_list)
{
    T();
    lst1_id();
    gui_list_draw(&g_l);
    m_list_box();
    m_fill(11, 28, 68, 34, 0x65); // the bar, row current
    m_item(21, 'B', 6, 0x61);     // rows 1-4: top 1, not 0
    m_item(29, 'C', 6, 0x63);     // current
    m_item(37, 'D', 6, 0x61);
    m_item(45, 'E', 6, 0x61);
    PIC();
    EXPECT_TRUE(one_mark(9, 19, 71, 53));
    EXPECT_TRUE(g_font == idf1);
}

UTEST(controls, LDR_2_height_gives_rows)
{
    static const struct {
        int16_t h;
        int rows;
        int16_t mark_y2; // y + h + 1, clipped to the target's last row 59
    } cases[3] = {{32, 4, 53}, {31, 3, 52}, {39, 4, 59}};
    for (int i = 0; i < 3; i++) {
        T();
        lst1_id();
        g_l.h = cases[i].h;
        r_l.current = 9; // no bar
        gui_list_draw(&g_l);
        m_fill(10, 20, 69, 20 + cases[i].h - 1, 0x44);
        m_ring(9, 19, 70, 20 + cases[i].h, 0x33, 0x11);
        for (int row = 0; row < cases[i].rows; row++) {
            m_item(21 + 8 * row, (char)('B' + row), 6, 0x61); // the rows are items 1, 2, ...
        }
        PIC();
        EXPECT_TRUE(one_mark(9, 19, 71, cases[i].mark_y2));
    }
}

UTEST(controls, LDR_3_count_ends_it)
{
    T();
    lst1_id();
    r_l.top = 4;
    gui_list_draw(&g_l);
    m_list_box();
    m_item(21, 'E', 6, 0x61); // the rows of top 4, not 0
    m_item(29, 'F', 6, 0x61);
    PIC();
}

UTEST(controls, LDR_4_nothing_visible)
{
    T();
    lst1();
    r_l.top = 6;
    gui_list_draw(&g_l);
    m_list_box();
    PIC();
}

UTEST(controls, LDR_5_current_outside_window)
{
    T();
    lst1_id();
    r_l.current = 5;
    gui_list_draw(&g_l);
    m_list_box();
    m_item(21, 'B', 6, 0x61);
    m_item(29, 'C', 6, 0x61);
    m_item(37, 'D', 6, 0x61);
    m_item(45, 'E', 6, 0x61);
    PIC();
}

UTEST(controls, LDR_6_font_index)
{
    static const struct {
        int16_t font;
        int h;
        FONT **f;
    } cases[2] = {{0, 5, &idf0}, {2, 7, &idf2}};
    for (int i = 0; i < 2; i++) {
        T();
        lst1_id();
        g_font = *cases[i].f == idf2 ? idf0 : idf2; // the current font differs from the indexed one
        r_l.font = cases[i].font;
        r_l.current = 9;
        gui_list_draw(&g_l);
        m_list_box();
        for (int row = 0; row < 4; row++) {
            m_item(21 + 8 * row, (char)('B' + row), cases[i].h, 0x61);
        }
        PIC();
        EXPECT_TRUE(g_font == *cases[i].f);
    }
}

UTEST(controls, LDR_8_marked_rows)
{
    T();
    lst1_id();
    g_l.state = 1;
    list_marks[2] = 1; // current
    list_marks[3] = 1;
    gui_list_draw(&g_l);
    m_list_box();
    m_fill(11, 28, 68, 34, 0x65);
    m_item(21, 'B', 6, 0x61);
    m_item(29, 'C', 6, 0x64); // current and marked
    m_item(37, 'D', 6, 0x62); // marked
    m_item(45, 'E', 6, 0x61);
    PIC();
}

// [DR-1.0.1 #82] Added under LDR-8 (review cycle 5, finding 1): top 0 and item 0 marked, so the
// drawn row 0 shows its mark: 62h as another row (marks[0] 1), 64h as the current row under the bar
// (marks[0] -1, Enter's value). Item 1 is marked too, in the other sub-case's colour's place.
UTEST(controls, LDR_21_item_0_marked)
{
    static const struct {
        int16_t current;
        int16_t mark0;
        int row0;
        int row2;
    } cases[2] = {{2, 1, 0x62, 0x63}, {0, -1, 0x64, 0x61}};
    for (int i = 0; i < 2; i++) {
        T();
        lst1_id();
        g_l.state = 1;
        r_l.top = 0;
        r_l.current = cases[i].current;
        list_marks[0] = cases[i].mark0;
        list_marks[1] = 1;
        gui_list_draw(&g_l);
        m_list_box();
        m_fill(11, 20 + 8 * cases[i].current, 68, 26 + 8 * cases[i].current, 0x65); // the bar
        m_item(21, 'A', 6, cases[i].row0);
        m_item(29, 'B', 6, 0x62);
        m_item(37, 'C', 6, cases[i].row2);
        m_item(45, 'D', 6, 0x61);
        PIC();
    }
}

UTEST(controls, LDR_9_empty_shows_item_0)
{
    T();
    lst1_id();
    r_l.count = 0;
    list_items[0][0] = 'Q';
    gui_list_draw(&g_l);
    m_list_box();
    m_item(21, 'Q', 7, 0x61); // item 0, not item 1's B; the current font (idf2), rows 21-27
    PIC();
    EXPECT_TRUE(g_font == idf2);
    list_items[0][0] = 'A';
}

// A font of height 7, one row byte per glyph row, every glyph blank and of advance 9 but N, o, n,
// e: each its own rows and advance, so the text of LDR-10 is proved letter by letter.
static FONT *none_font(void)
{
    uint8_t *b = block_new(98 + (size_t)96 * 7);
    b[0] = 7;
    b[1] = 1;
    memset(b + 2, 8, 96); // advance 9
    static const struct {
        char c;
        uint8_t advance, row;
    } letters[4] = {{'N', 5, 0xC0}, {'o', 4, 0xA0}, {'n', 5, 0x90}, {'e', 6, 0x88}};
    for (int i = 0; i < 4; i++) {
        size_t index = (size_t)letters[i].c - 0x20;
        b[2 + index] = (uint8_t)(letters[i].advance - 1);
        memset(b + 98 + 7 * index, letters[i].row, 7);
    }
    return (FONT *)b;
}

UTEST(controls, LDR_10_empty_none)
{
    T();
    lst1();
    r_l.count = 0;
    char *no_items[1] = {NULL};
    r_l.items = no_items;
    FONT *f = none_font();
    g_font = f;
    gui_list_draw(&g_l);
    m_list_box();
    // "None" from (12, 21), colour 61h, rows 21-27: N columns 12, 13; o at 17: 17, 19; n at 21: 21,
    // 24; e at 26: 26, 30.
    static const int columns[8] = {12, 13, 17, 19, 21, 24, 26, 30};
    for (int i = 0; i < 8; i++) {
        m_vline(columns[i], 21, 27, 0x61);
    }
    PIC();
    EXPECT_TRUE(g_font == f); // the empty path sets no font
}

UTEST(controls, LDR_11_empty_current_0)
{
    T();
    lst1_id();
    r_l.count = 0;
    r_l.current = 0;
    gui_list_draw(&g_l);
    m_list_box();
    m_item(21, 'A', 7, 0x61); // item 0's text in the list colour: current 0 does not win
    PIC();
}

UTEST(controls, LDR_12_negative_height)
{
    T();
    lst1();
    g_l.h = -9;
    gui_list_draw(&g_l);
    // gfx_fill_rect's 16-bit wrap: rows 0-10 and 20-59 are filled (65,527 rows of y from 20),
    // columns 10-69, rows 11-19 stay. No row, no bar.
    m_fill(10, 20, 69, 59, 0x44);
    m_fill(10, 0, 69, 10, 0x44);
    // The ring: top at 19, bottom at 11 (reversed span), as gui_draw_frame draws it.
    m_hline(9, 70, 19, 0x33);
    m_vline(70, 11, 19, 0x33);
    m_hline(9, 70, 11, 0x11);
    m_vline(9, 11, 19, 0x11);
    PIC();
    EXPECT_TRUE(one_mark(9, 19, 71, 12));
}

UTEST(controls, LDR_13_row_height_zero)
{
    T();
    lst1();
    r_l.row_height = 0;
    r_l.count = 3;
    gui_list_draw(&g_l);
    m_list_box();
    PIC();
}

// [DR-1.0.1 #82] Added under LDR-13 (AD-12 (n), mutation gate, cycle 6): row_height 0 counts no
// visible row even at top -32768, where any other count would wrap the window's end to positive.
UTEST(controls, LDR_22_row_height_zero_lowest_top)
{
    T();
    lst1();
    r_l.row_height = 0;
    r_l.count = 3;
    r_l.top = -32768;
    gui_list_draw(&g_l);
    m_list_box();
    PIC();
}

UTEST(controls, LDR_14_cursor_over_list)
{
    T();
    lst1_id();
    cursor_on(40, 24);
    gui_list_draw(&g_l);
    m_list_box();
    m_fill(11, 28, 68, 34, 0x65);
    m_item(21, 'B', 6, 0x61);
    m_item(29, 'C', 6, 0x63);
    m_item(37, 'D', 6, 0x61);
    m_item(45, 'E', 6, 0x61);
    m_cursor(40, 24);
    PIC();
    g_mouse_present = 0;
}

// Added under LDR-1, LDR-5: current and count compared as whole words. current 0102h matches no row
// whose low byte is 2, so no bar and no 63h; count 0100h is not empty.
UTEST(controls, LDR_15_current_whole_word)
{
    T();
    lst1_id();
    r_l.current = 0x0102;
    gui_list_draw(&g_l);
    m_list_box();
    m_item(21, 'B', 6, 0x61);
    m_item(29, 'C', 6, 0x61);
    m_item(37, 'D', 6, 0x61);
    m_item(45, 'E', 6, 0x61);
    PIC();
}

UTEST(controls, LDR_16_count_whole_word)
{
    T();
    lst1_id();
    r_l.count = 0x0100;
    gui_list_draw(&g_l);
    m_list_box();
    m_fill(11, 28, 68, 34, 0x65);
    m_item(21, 'B', 6, 0x61);
    m_item(29, 'C', 6, 0x63);
    m_item(37, 'D', 6, 0x61);
    m_item(45, 'E', 6, 0x61);
    PIC();
}

// Added under LDR-1, LDR-9: a row's text goes through text_draw_tabbed, so a tab stop in an item
// moves the pen within the row, from the row's own x (not the plain text_draw).
UTEST(controls, LDR_17_item_tab_stops)
{
    T();
    lst1_id();
    static char tabbed[] = "X~20~Y";
    list_items[1] = tabbed;
    r_l.current = 9;
    gui_list_draw(&g_l);
    m_list_box();
    m_item(21, 'X', 6, 0x61); // item 1, row 0: X at 12, Y at the stop 12 + 20
    m_id(32, 21, 6, 'Y', 0x61);
    m_item(29, 'C', 6, 0x61);
    m_item(37, 'D', 6, 0x61);
    m_item(45, 'E', 6, 0x61);
    PIC();
    // The empty list's text takes the same path, item 0 at (12, 21), in the current font idf2.
    T();
    lst1_id();
    r_l.count = 0;
    list_items[0] = tabbed;
    gui_list_draw(&g_l);
    m_list_box();
    m_item(21, 'X', 7, 0x61);
    m_id(32, 21, 7, 'Y', 0x61);
    PIC();
}

// Added under LDR-9, LDR-10: an empty list reads items[0] alone: item 0 present with item 1 NULL
// shows item 0; item 0 NULL with item 1 present shows "None". And with current -1 the empty list's
// text takes color_current, as LIC-8 fixes for index -1.
UTEST(controls, LDR_18_empty_item_selection)
{
    T();
    lst1_id();
    r_l.count = 0;
    list_items[0][0] = 'Q';
    list_items[1] = NULL;
    gui_list_draw(&g_l);
    m_list_box();
    m_item(21, 'Q', 7, 0x61);
    PIC();

    T();
    lst1_id();
    r_l.count = 0;
    list_items[0] = NULL;
    list_items[1] = (char *)"B";
    gui_list_draw(&g_l);
    m_list_box();
    m_text(12, 21, 7, 9, "None", 0x61);
    PIC();

    T();
    lst1_id();
    r_l.count = 0;
    r_l.current = -1;
    list_items[0][0] = 'Q';
    gui_list_draw(&g_l);
    m_list_box();
    m_item(21, 'Q', 7, 0x63);
    PIC();
    list_items[0][0] = 'A';
}

// Added under LDR-1: on a target with margins the list box's fill and the bar are moved twice and
// the ring's columns not at all, so no ring pixel covers a fill's edge (v46's kind).
UTEST(controls, LDR_19_margins)
{
    TM();
    lst1_id();
    gui_list_draw(&g_l);
    m_fill(18, 24, 77, 55, 0x44);
    m_hline(13, 74, 21, 0x33);
    m_vline(70, 19, 52, 0x33);
    m_hline(13, 74, 54, 0x11);
    m_vline(9, 19, 52, 0x11);
    m_fill(19, 32, 76, 38, 0x65);
    m_id(16, 23, 6, 'B', 0x61);
    m_id(16, 31, 6, 'C', 0x63);
    m_id(16, 39, 6, 'D', 0x61);
    m_id(16, 47, 6, 'E', 0x61);
    PIC();
    EXPECT_TRUE(one_mark(13, 21, 75, 55));
}

// [DR-1.0.1 #82] Added under LDR-3, LDR-16 (review cycle 4, note 4): a negative count is not the
// empty list: no row (top 1 is not below it), no item 0 text, and the non-empty path sets the font.
UTEST(controls, LDR_20_negative_count)
{
    T();
    lst1_id();
    r_l.count = -1;
    gui_list_draw(&g_l);
    m_list_box();
    PIC();
    EXPECT_TRUE(one_mark(9, 19, 71, 53));
    EXPECT_TRUE(g_font == idf1);
}

// ---------------------------------------------------------------------------------- the chains

UTEST(controls, CTL_1_order)
{
    T320();
    b1("^A");
    sld(60, 5, 40, 8, 0);
    inp1("AB", 0);
    g_i.x = 100;
    g_i.y = 30;
    lst1();
    g_l.x = 10;
    g_l.y = 40;
    r_l.current = 9;
    r_l.font = 2; // the identity font in slot 2: the rows' text is proved; the label keeps tf1
    use_id_fonts();
    g_font_normal = tf1;
    g_font = tf2;
    g_b.next = &g_s;
    g_s.next = &g_i;
    g_i.next = &g_l;
    gui_draw_controls(&g_b);
    m_fill(10, 8, 39, 19, 0x22);
    m_ring(9, 7, 40, 20, 0x11, 0x33);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x77);
    m_fill(66, 5, 76, 12, 0x22);
    m_ring(66, 5, 76, 12, 0x11, 0x33);
    m_input_box(98, 28, 121, 39);
    m_glyphs(100, 30, 6, 4, 2, 0x55);
    m_hline(100, 103, 36, 0x22);
    m_fill(10, 40, 69, 71, 0x44);
    m_ring(9, 39, 70, 72, 0x33, 0x11);
    for (int row = 0; row < 4; row++) {
        m_item(41 + 8 * row, (char)('B' + row), 7, 0x61);
    }
    PIC();
    // Each control's mark, in chain order, every coordinate.
    static const RECT marks[4] = {
        {8, 6, 42, 22}, {66, 5, 76, 12}, {97, 27, 123, 41}, {9, 39, 71, 73}};
    EXPECT_TRUE(marks_are(marks, 4));
    // [DR-1.0.1 #82] Review cycle 5, note 2: the input went through gui_input_draw, which clears
    // the redraw bit (flags 1 before), not straight to gui_input_edit.
    EXPECT_EQ(0, (int)g_i.flags);
}

UTEST(controls, CTL_2_other_types)
{
    T();
    GADGET a = ctl(5, 6, 10, 4);
    GADGET b = ctl(5, 6, 10, 4);
    GADGET c = ctl(5, 6, 10, 4);
    b1("^A");
    g_b.type = 0x0101; // the low byte alone is a button: it would draw, the whole word is tested
    a.type = 0;
    b.type = 5;
    c.type = -1;
    a.next = &b;
    b.next = &c;
    c.next = &g_b;
    gui_draw_controls(&a);
    PIC();
    EXPECT_EQ(0, pending());
}

UTEST(controls, CTL_3_null)
{
    T();
    gui_draw_controls(NULL);
    PIC();
}

UTEST(controls, CTL_4_anims_after_drawing)
{
    T();
    b1("");
    MDA_ANIM anim = anim_at(12, 10, 0);
    // A: MDA-labelled, drawn first; B: filled, drawn later over the same place.
    static GUI_BUTTON rec_a;
    static GADGET a;
    memset(&a, 0, sizeof a);
    memset(&rec_a, 0, sizeof rec_a);
    a.type = 1;
    a.x = 10;
    a.y = 8;
    a.w = 30;
    a.h = 12;
    a.flags = 0x42;
    a.state = 5;
    a.data = &rec_a;
    a.next = &g_b;
    rec_a.label = &anim;
    gui_draw_controls(&a);
    m_fill(10, 8, 39, 19, 0x22);
    m_ring(9, 7, 40, 20, 0x11, 0x33);
    m_put(12, 10, 0x05); // the key frame on top of B
    PIC();
    EXPECT_EQ(1, (int)anim.frame);
}

// ---------------------------------------------------------------------------------- the anims

UTEST(controls, ANI_1_start_second_of_three)
{
    T();
    MDA_ANIM anim = anim_at(30, 30, 0);
    GUI_BUTTON rec2;
    memset(&rec2, 0, sizeof rec2);
    rec2.label = &anim;
    GADGET a = ctl(0, 0, 1, 1);
    a.type = 1;
    GADGET b = ctl(0, 0, 1, 1);
    b.type = 1;
    b.flags = 0x40;
    b.data = &rec2;
    GADGET c = ctl(0, 0, 1, 1);
    c.type = 1;
    a.next = &b;
    b.next = &c;
    gui_start_anims(&a);
    EXPECT_EQ(1, (int)anim.frame);
    m_put(30, 30, 0x05);
    PIC();
}

UTEST(controls, ANI_2_type_not_button)
{
    T();
    MDA_ANIM anim = anim_at(30, 30, 0);
    GUI_SLIDER rec;
    memset(&rec, 0, sizeof rec);
    rec.knob_start = 1234;
    GADGET g = ctl(0, 0, 1, 1);
    g.type = 2;
    g.flags = 0x40;
    g.data = &rec;
    gui_start_anims(&g);
    EXPECT_EQ(0, (int)anim.frame);
    EXPECT_EQ(1234, (int)rec.knob_start);
    PIC();
}

UTEST(controls, ANI_3_null_label)
{
    T();
    GUI_BUTTON rec;
    memset(&rec, 0, sizeof rec);
    GADGET g = ctl(0, 0, 1, 1);
    g.type = 1;
    g.flags = 0x40;
    g.data = &rec;
    gui_start_anims(&g);
    PIC();
}

UTEST(controls, ANI_4_update_delta)
{
    T();
    MDA_ANIM anim = anim_at(30, 30, 1);
    GUI_BUTTON rec;
    memset(&rec, 0, sizeof rec);
    rec.label = &anim;
    GADGET g = ctl(0, 0, 1, 1);
    g.type = 1;
    g.flags = 0x40;
    g.data = &rec;
    gui_update_anims(&g);
    EXPECT_EQ(2, (int)anim.frame);
    m_put(30, 30, 0x66);
    PIC();
}

UTEST(controls, ANI_5_update_skips)
{
    T();
    GUI_SLIDER rec;
    memset(&rec, 0, sizeof rec);
    GADGET g = ctl(0, 0, 1, 1);
    g.type = 2;
    g.flags = 0x40;
    g.data = &rec;
    GUI_BUTTON empty;
    memset(&empty, 0, sizeof empty);
    GADGET n = ctl(0, 0, 1, 1);
    n.type = 1;
    n.flags = 0x40;
    n.data = &empty;
    g.next = &n;
    gui_update_anims(&g);
    PIC();
}

UTEST(controls, ANI_6_null_lists)
{
    T();
    gui_start_anims(NULL);
    gui_update_anims(NULL);
    PIC();
}

// A button whose label is a real animation, for both walkers.
static void ani_walk(MDA_ANIM *anim, GUI_BUTTON *rec, GADGET *g, int16_t type, uint16_t flags,
                     bool update)
{
    memset(rec, 0, sizeof *rec);
    rec->label = anim;
    *g = ctl(0, 0, 1, 1);
    g->type = type;
    g->flags = flags;
    g->data = rec;
    if (update) {
        gui_update_anims(g);
    } else {
        gui_start_anims(g);
    }
}

// Added under ANI-1, ANI-4, ANI-5: a type-1 button without flag 40h whose label is a real animation
// is not touched by either walker, with other bits set or not.
UTEST(controls, ANI_7_flag_clear_ignored)
{
    static const uint16_t flags[] = {0x0000, 0x0002, 0x000B, 0xFFBF};
    for (size_t i = 0; i < sizeof flags / sizeof flags[0]; i++) {
        for (int update = 0; update < 2; update++) {
            T();
            int16_t frame = update != 0 ? 1 : 2;
            MDA_ANIM anim = anim_at(30, 30, frame);
            GUI_BUTTON rec;
            GADGET g;
            ani_walk(&anim, &rec, &g, 1, flags[i], update != 0);
            EXPECT_EQ((int)frame, (int)anim.frame);
            PIC();
        }
    }
}

// Added under ANI-1, ANI-4: flag 40h among other bits still runs each walker.
UTEST(controls, ANI_8_flag_among_others_runs)
{
    static const uint16_t flags[] = {0x004B, 0xFFFF};
    for (size_t i = 0; i < sizeof flags / sizeof flags[0]; i++) {
        T();
        MDA_ANIM started = anim_at(30, 30, 0);
        GUI_BUTTON rec;
        GADGET g;
        ani_walk(&started, &rec, &g, 1, flags[i], false);
        EXPECT_EQ(1, (int)started.frame);
        m_put(30, 30, 0x05);
        PIC();
        T();
        MDA_ANIM updated = anim_at(30, 30, 1);
        ani_walk(&updated, &rec, &g, 1, flags[i], true);
        EXPECT_EQ(2, (int)updated.frame);
        m_put(30, 30, 0x66);
        PIC();
    }
}

// Added under ANI-2, ANI-5: only exactly type 1 is walked, with a real animation as the label.
UTEST(controls, ANI_9_type_tested_exactly)
{
    static const int16_t types[] = {0, 2, 3, 4, 5, -1, 0x0101};
    for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
        for (int update = 0; update < 2; update++) {
            T();
            MDA_ANIM anim = anim_at(30, 30, 1);
            GUI_BUTTON rec;
            GADGET g;
            ani_walk(&anim, &rec, &g, types[i], 0x40, update != 0);
            EXPECT_EQ(1, (int)anim.frame);
            PIC();
        }
    }
}

// Added under ANI-3, ANI-5: flag 40h on a button with no record: both walkers skip it (AD-12 (n)).
UTEST(controls, ANI_10_no_record)
{
    T();
    GADGET g = ctl(0, 0, 1, 1);
    g.type = 1;
    g.flags = 0x40;
    gui_start_anims(&g);
    gui_update_anims(&g);
    PIC();
}

// [DR-1.0.1 #82] A button of a chain whose label is the given animation, at its own record.
static void ani_chain_link(GADGET *g, GUI_BUTTON *rec, MDA_ANIM *anim, uint16_t flags, GADGET *next)
{
    memset(rec, 0, sizeof *rec);
    rec->label = anim;
    *g = ctl(0, 0, 1, 1);
    g->type = 1;
    g->flags = flags;
    g->data = rec;
    g->next = next;
}

// [DR-1.0.1 #82] Added under ANI-4, ANI-5 (review cycle 4, finding 1; z35): the form of ANI-1 for
// gui_update_anims. The first button, flag 40h clear, keeps its frame though its label is a real
// animation; the second and third, at their own places, each go to frame 2 and draw their delta.
UTEST(controls, ANI_11_update_walks_chain)
{
    T();
    MDA_ANIM one = anim_at(30, 30, 1);
    MDA_ANIM two = anim_at(40, 20, 1);
    MDA_ANIM three = anim_at(50, 45, 1);
    GUI_BUTTON rec[3];
    GADGET g[3];
    ani_chain_link(&g[2], &rec[2], &three, 0x40, NULL);
    ani_chain_link(&g[1], &rec[1], &two, 0x40, &g[2]);
    ani_chain_link(&g[0], &rec[0], &one, 0, &g[1]);
    gui_update_anims(&g[0]);
    EXPECT_EQ(1, (int)one.frame);
    EXPECT_EQ(2, (int)two.frame);
    EXPECT_EQ(2, (int)three.frame);
    m_put(40, 20, 0x66);
    m_put(50, 45, 0x66);
    PIC();
}

// [DR-1.0.1 #82] Added under ANI-1, ANI-4 (the walks, review cycle 4): all three of a chain
// animated at their own places, for each walker, so skipping the first, stopping one early or
// stopping after the first leaves its own control's frame and pixel behind.
UTEST(controls, ANI_12_every_control_walked)
{
    static const struct {
        int16_t x, y;
    } places[3] = {{10, 15}, {30, 25}, {50, 35}};
    for (int update = 0; update < 2; update++) {
        T();
        int16_t before = update != 0 ? 1 : 0;
        MDA_ANIM anim[3];
        GUI_BUTTON rec[3];
        GADGET g[3];
        for (int i = 2; i >= 0; i--) {
            anim[i] = anim_at(places[i].x, places[i].y, before);
            ani_chain_link(&g[i], &rec[i], &anim[i], 0x40, i < 2 ? &g[i + 1] : NULL);
        }
        if (update != 0) {
            gui_update_anims(&g[0]);
        } else {
            gui_start_anims(&g[0]);
        }
        for (int i = 0; i < 3; i++) {
            EXPECT_EQ((int)before + 1, (int)anim[i].frame);
            m_put(places[i].x, places[i].y, update != 0 ? 0x66 : 0x05);
        }
        PIC();
    }
}

// ------------------------------------------------------------------------------- the redrawers

UTEST(controls, RDB_1_every_control)
{
    T();
    b1("^A");
    g_b.flags = 2;
    static GUI_BUTTON rec2;
    static GADGET two;
    memset(&rec2, 0, sizeof rec2);
    memset(&two, 0, sizeof two);
    two.type = 1;
    two.x = 10;
    two.y = 30;
    two.w = 30;
    two.h = 12;
    two.flags = 2;
    two.state = 5;
    two.data = &rec2;
    rec2.color = 0x66;
    rec2.hot_color = 0x77;
    rec2.font = 1;
    rec2.label = label_block("^B");
    g_b.next = &two;
    gui_redraw_buttons(&g_b);
    m_fill(10, 8, 39, 19, 0x22);
    m_ring(9, 7, 40, 20, 0x11, 0x33);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x77);
    m_fill(10, 30, 39, 41, 0x22);
    m_ring(9, 29, 40, 42, 0x11, 0x33);
    m_stem(24, 34, 6, 0x33);
    m_stem(23, 33, 6, 0x77);
    PIC();
    EXPECT_EQ(2, (int)g_b.flags); // the panel path cleared the bit gui_redraw_buttons set
    EXPECT_EQ(2, (int)two.flags);
}

UTEST(controls, RDB_2_slider_gains_bit_0)
{
    T();
    sld(10, 5, 8, 40, 0); // a track of its own, here without a track bit
    gui_redraw_buttons(&g_s);
    EXPECT_EQ(1, (int)(g_s.flags & 1)); // quirk: bit 0 means vertical for a slider
    m_fill(10, 11, 17, 21, 0x22);
    m_ring(10, 11, 17, 21, 0x11, 0x33);
    PIC();
}

UTEST(controls, RDB_3_other_bits_kept)
{
    T();
    b1("^A");
    g_b.flags = 0x0A;
    gui_redraw_buttons(&g_b);
    EXPECT_EQ(0x0A, (int)g_b.flags);
}

UTEST(controls, RDB_4_null)
{
    T();
    gui_redraw_buttons(NULL);
    PIC();
}

// ---------------------------------------------------------------------------------- create

UTEST(controls, CRE_1_eight_arguments)
{
    T();
    GADGET *g = gui_button_create(11, 22, 33, 44, 55, 66, 77, "^HI");
    ASSERT_TRUE(g != NULL);
    GUI_BUTTON *rec = g->data;
    EXPECT_EQ(1, (int)g->type);
    EXPECT_EQ(11, (int)g->id);
    EXPECT_EQ(33, (int)g->x);
    EXPECT_EQ(44, (int)g->y);
    EXPECT_EQ(55, (int)g->w);
    EXPECT_EQ(66, (int)g->h);
    EXPECT_EQ(22, (int)rec->group);
    EXPECT_EQ(77, (int)rec->hotkey);
    EXPECT_EQ(3, (int)g->flags);
    EXPECT_EQ(5, (int)g->state);
    EXPECT_EQ(0x22, (int)g->color); // the face colour, not 11h
    EXPECT_EQ(0x11, (int)rec->color);
    EXPECT_EQ(0x10, (int)rec->hot_color);
    EXPECT_EQ(1, (int)rec->font);
    EXPECT_STREQ("^HI", (const char *)rec->label);
}

UTEST(controls, CRE_2_label_copied)
{
    T();
    char text[] = "^HI";
    GADGET *g = gui_button_create(1, 2, 3, 4, 5, 6, 7, text);
    text[1] = 'Q';
    EXPECT_STREQ("^HI", (const char *)((GUI_BUTTON *)g->data)->label);
}

// A save folder for a test's files.
static bool make_saves(const char *leaf)
{
    char dir[700];
    snprintf(dir, sizeof dir, "%s/%s", SCRATCH, leaf);
    if (!host_make_dirs(dir)) {
        return false;
    }
    FilesPlaces places = {dir, dir};
    files_set_places(&places);
    return true;
}

UTEST(controls, CRE_3_tilde_msh)
{
    T();
    ASSERT_TRUE(make_saves("cre3"));
    char dir[700];
    snprintf(dir, sizeof dir, "%s/cre3/ICON.MSH", SCRATCH);
    uint8_t icon[13] = {0, 0, 0, 0, 2, 0, 2, 0, 0, 0x55, 0x56, 0x57, 0x58};
    ASSERT_TRUE(host_save_file(dir, icon, sizeof icon));
    size_t live = mem_test_live();
    GADGET *g = gui_button_create(1, 2, 3, 4, 5, 6, 7, "~ICON");
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(0x23, (int)g->flags);
    GUI_BUTTON *rec = g->data;
    ASSERT_TRUE(rec->label != NULL);
    EXPECT_EQ(0, memcmp(rec->label, icon, 13));
    EXPECT_EQ(live + 3, mem_test_live()); // gadget, record, image; the text block is gone
}

UTEST(controls, CRE_4_backquote_not_special)
{
    T();
    GADGET *g = gui_button_create(1, 2, 3, 4, 5, 6, 7, "`X");
    EXPECT_EQ(3, (int)g->flags);
    EXPECT_STREQ("`X", (const char *)((GUI_BUTTON *)g->data)->label);
}

UTEST(controls, CRE_5_empty_label)
{
    T();
    GADGET *g = gui_button_create(1, 2, 10, 8, 30, 12, 7, "");
    ASSERT_TRUE(g != NULL);
    gui_button_draw_label(g); // draws nothing
    PIC();
    const char *label = ((GUI_BUTTON *)g->data)->label;
    EXPECT_STREQ("", label);
    EXPECT_EQ(0, (int)label[2]); // the block of 3: a shorter one is an ASan report
}

UTEST(controls, CRE_6_tilde_long_name)
{
    T();
    ASSERT_TRUE(make_saves("cre6"));
    char s[40];
    s[0] = '~';
    memset(s + 1, 'N', 30);
    s[31] = '\0';
    size_t live = mem_test_live();
    GADGET *g = gui_button_create(1, 2, 3, 4, 5, 6, 7, s);
    ASSERT_TRUE(g != NULL);
    EXPECT_TRUE(((GUI_BUTTON *)g->data)->label == NULL);
    EXPECT_EQ(live + 2, mem_test_live()); // gadget and record; no text block left
}

// The + 3 of gui_button_create's block: a trailing caret reads one past the NUL (as LBL-4), and the
// last of the three spare bytes exists.
UTEST(controls, CRE_8_trailing_caret_then_draw)
{
    T();
    GADGET *g = gui_button_create(1, 2, 10, 8, 30, 12, 7, "A^");
    ASSERT_TRUE(g != NULL);
    gui_button_draw_label(g);
    // The record's colour is the light 11h here, the text in it; the shadow 33h.
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x11);
    PIC();
    const char *label = ((GUI_BUTTON *)g->data)->label;
    EXPECT_EQ(0, (int)label[4]); // length + 2
}

// [DR-1.0.1 #82] Added under CRE-2, CRE-8 (mutation gate, cycle 6): the copy ends at the caller's
// NUL. The caller's byte after it is 'Z', which the trailing caret's read one past the NUL would
// draw if it were copied.
UTEST(controls, CRE_9_copy_ends_at_the_nul)
{
    static const char src[] = {'A', '^', '\0', 'Z', '\0'};
    T();
    GADGET *g = gui_button_create(1, 2, 10, 8, 30, 12, 7, src);
    ASSERT_TRUE(g != NULL && g->data != NULL);
    gui_button_draw_label(g);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x11);
    PIC();
    EXPECT_EQ(0, (int)((const char *)((GUI_BUTTON *)g->data)->label)[3]);
}

// The + 3 of gui_control_read's block: a label "A^" from a real .BTN file, then its draw (as
// LBL-4).
UTEST(controls, LBL_17_btn_file_trailing_caret)
{
    T();
    ASSERT_TRUE(make_saves("lbl17"));
    static const uint8_t file[66] = {
        // GADGET: id 9, type 1, (10, 8, 30, 12), colour 44h, flags 3, state 5, then 8 bytes.
        9, 0, 1, 0, 10, 0, 8, 0, 30, 0, 12, 0, 0x44, 0, 3, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        // GUI_BUTTON: colour 66h at 10h, hotkey colour 77h at 14h, font 1 at 18h.
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x66, 0, 0, 0, 0x77, 0, 0, 0, 1, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0,
        // The label's length and "A^", then the end of the file.
        2, 0, 'A', '^'};
    char path[800];
    snprintf(path, sizeof path, "%s/lbl17/CARET.BTN", SCRATCH);
    ASSERT_TRUE(host_save_file(path, file, sizeof file));
    GADGET *g = btn_load("caret");
    ASSERT_TRUE(g != NULL && g->data != NULL);
    EXPECT_EQ(9, (int)g->id);
    gui_button_draw_label(g);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x66);
    PIC();
    const char *label = ((GUI_BUTTON *)g->data)->label;
    EXPECT_STREQ("A^", label);
    EXPECT_EQ(0, (int)label[4]); // length + 2: a shorter block is an ASan report
}

// ------------------------------------------------------------------------------ enable, disable

// Three buttons at their own places, ids 1, 2, 3; flags 2, state as given.
static GADGET bt1, bt2, bt3;
static GUI_BUTTON br1, br2, br3;

static void three_buttons(uint16_t state1, uint16_t state2, uint16_t state3)
{
    GADGET *g[3] = {&bt1, &bt2, &bt3};
    GUI_BUTTON *r[3] = {&br1, &br2, &br3};
    for (int i = 0; i < 3; i++) {
        memset(g[i], 0, sizeof *g[i]);
        memset(r[i], 0, sizeof *r[i]);
        g[i]->type = 1;
        g[i]->id = (int16_t)(i + 1);
        g[i]->x = 10;
        g[i]->y = (int16_t)(8 + 15 * i);
        g[i]->w = 30;
        g[i]->h = 12;
        g[i]->flags = 2;
        g[i]->data = r[i];
        r[i]->color = 0x66;
        r[i]->hot_color = 0x77;
        r[i]->font = 1;
        r[i]->label = label_block("^A");
    }
    bt1.state = state1;
    bt2.state = state2;
    bt3.state = state3;
    bt1.next = &bt2;
    bt2.next = &bt3;
}

// Button i's enabled redraw: fill, raised ring, label at its own y.
static void m_button_raised(int y)
{
    m_fill(10, y, 39, y + 11, 0x22);
    m_ring(9, y - 1, 40, y + 12, 0x11, 0x33);
    m_stem(24, y + 4, 6, 0x33);
    m_stem(23, y + 3, 6, 0x77);
}

static void m_button_sunken(int y)
{
    m_fill(10, y, 39, y + 11, 0x22);
    m_ring(9, y - 1, 40, y + 12, 0x33, 0x11);
    m_stem(24, y + 4, 6, 0x33);
    m_stem(23, y + 3, 6, 0x77);
}

// The button's own y 23 region presented to g_screen.
static bool screen_matches_target(int y1, int y2)
{
    for (int y = y1; y <= y2; y++) {
        if (memcmp(g_screen + y * 320, g_gfx_target_bits + y * 80, 80) != 0) {
            return false;
        }
    }
    return true;
}

UTEST(controls, ENB_1_second_of_three)
{
    T();
    three_buttons(4, 4, 4);
    gui_button_enable(&bt1, 2);
    m_button_raised(23);
    PIC();
    EXPECT_EQ(5, (int)bt2.state);
    EXPECT_EQ(2, (int)bt2.flags); // bit 0 set, then cleared by the panel path
    EXPECT_EQ(4, (int)bt1.state);
    EXPECT_EQ(2, (int)bt1.flags);
    EXPECT_TRUE(screen_matches_target(21, 37)); // presented
    EXPECT_EQ(0, pending());
}

UTEST(controls, ENB_2_other_state_bits)
{
    T();
    three_buttons(4, 0x14, 4);
    gui_button_enable(&bt1, 2);
    EXPECT_EQ(0x15, (int)bt2.state);
}

UTEST(controls, ENB_3_id_absent)
{
    T();
    three_buttons(4, 4, 4);
    gui_button_enable(&bt1, 9);
    PIC();
    EXPECT_EQ(0, pending());
}

UTEST(controls, ENB_4_duplicate_ids)
{
    T();
    three_buttons(4, 4, 4);
    bt3.id = 1;
    gui_button_enable(&bt1, 1);
    EXPECT_EQ(5, (int)bt1.state);
    EXPECT_EQ(4, (int)bt3.state);
}

UTEST(controls, ENB_5_null)
{
    T();
    gui_button_enable(NULL, 1);
    PIC();
    EXPECT_EQ(0, pending());
}

// gui_button_enable's bracket: the cursor over the redrawn button stays on top, presented.
UTEST(controls, ENB_6_cursor_over_button)
{
    T();
    three_buttons(4, 4, 4);
    cursor_on(20, 26);
    gui_button_enable(&bt1, 2);
    m_button_raised(23);
    m_cursor(20, 26);
    PIC();
    EXPECT_TRUE(screen_matches_target(21, 37));
    g_mouse_present = 0;
}

// Added under ENB-1, ENB-2: enable sets only state bit 0 and the redraw only flags bit 0, the other
// bits of both words kept; a state with bit 4 draws the down ring.
UTEST(controls, ENB_7_other_bits_kept)
{
    static const struct {
        uint16_t state_in, flags_in, state_out;
        bool down;
    } cases[] = {
        {0x0014, 0x0002, 0x0015, true},
        {0xFFFE, 0xFF1E, 0xFFFF, true},
        {0x0004, 0x000A, 0x0005, false},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        three_buttons(4, cases[i].state_in, 4);
        bt2.flags = cases[i].flags_in;
        gui_button_enable(&bt1, 2);
        if (cases[i].down) {
            m_button_sunken(23); // the down ring covers the raised one
        } else {
            m_button_raised(23);
        }
        PIC();
        EXPECT_EQ((int)cases[i].state_out, (int)bt2.state);
        EXPECT_EQ((int)cases[i].flags_in, (int)bt2.flags);
    }
}

// Added under ENB-1, ENB-4: ids compared as whole words (shared by enable, disable, set_label).
UTEST(controls, ENB_8_id_whole_word)
{
    T();
    three_buttons(4, 4, 4);
    bt1.id = 0x0102;
    bt2.id = 0x0202;
    bt3.id = 0x0302;
    gui_button_enable(&bt1, 0x0202);
    EXPECT_EQ(4, (int)bt1.state);
    EXPECT_EQ(5, (int)bt2.state);
    EXPECT_EQ(4, (int)bt3.state);
    T();
    three_buttons(4, 4, 4);
    bt1.id = 0x00FF;
    bt2.id = -1;
    bt3.id = 3;
    gui_button_enable(&bt1, -1);
    EXPECT_EQ(4, (int)bt1.state);
    EXPECT_EQ(5, (int)bt2.state);
}

// [DR-1.0.1 #82] Added under ENB-1, ENB-3 (the walks, review cycle 4): the id in each position of
// the chain, the first and the last included, each with its own picture and state.
UTEST(controls, ENB_9_each_position)
{
    for (int i = 0; i < 3; i++) {
        T();
        three_buttons(4, 4, 4);
        GADGET *g[3] = {&bt1, &bt2, &bt3};
        gui_button_enable(&bt1, (int16_t)(i + 1));
        m_button_raised(8 + 15 * i);
        PIC();
        for (int k = 0; k < 3; k++) {
            EXPECT_EQ(k == i ? 5 : 4, (int)g[k]->state);
        }
        EXPECT_TRUE(screen_matches_target(6 + 15 * i, 22 + 15 * i));
    }
}

UTEST(controls, DIS_1_second_of_three)
{
    T();
    three_buttons(5, 5, 5);
    gui_button_disable(&bt1, 2);
    m_button_sunken(23);
    PIC();
    EXPECT_EQ(4, (int)bt2.state);
    EXPECT_EQ(5, (int)bt1.state);
    EXPECT_TRUE(screen_matches_target(21, 37));
}

UTEST(controls, DIS_2_absent_or_null)
{
    T();
    three_buttons(5, 5, 5);
    gui_button_disable(&bt1, 9);
    gui_button_disable(NULL, 1);
    PIC();
    EXPECT_EQ(5, (int)bt2.state);
    EXPECT_EQ(0, pending());
}

// gui_button_disable's bracket, as ENB-6.
UTEST(controls, DIS_3_cursor_over_button)
{
    T();
    three_buttons(5, 5, 5);
    cursor_on(20, 26);
    gui_button_disable(&bt1, 2);
    m_button_sunken(23);
    m_cursor(20, 26);
    PIC();
    EXPECT_TRUE(screen_matches_target(21, 37));
    g_mouse_present = 0;
}

// Added under DIS-1: disable clears only state bit 0 and keeps the rest of both words (review
// cycle 2, note 4: state 15h goes to 14h).
UTEST(controls, DIS_4_other_bits_kept)
{
    static const struct {
        uint16_t state_in, flags_in, state_out;
    } cases[] = {{0x0015, 0x0002, 0x0014}, {0xFFFF, 0xFF1E, 0xFFFE}, {0x0005, 0x000A, 0x0004}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        T();
        three_buttons(5, cases[i].state_in, 5);
        bt2.flags = cases[i].flags_in;
        gui_button_disable(&bt1, 2);
        m_button_sunken(23);
        PIC();
        EXPECT_EQ((int)cases[i].state_out, (int)bt2.state);
        EXPECT_EQ((int)cases[i].flags_in, (int)bt2.flags);
        EXPECT_EQ(5, (int)bt1.state);
    }
}

// Added under DIS-1: ids compared as whole words.
UTEST(controls, DIS_5_id_whole_word)
{
    T();
    three_buttons(5, 5, 5);
    bt1.id = 0x0102;
    bt2.id = 0x0202;
    bt3.id = 0x0302;
    gui_button_disable(&bt1, 0x0202);
    EXPECT_EQ(5, (int)bt1.state);
    EXPECT_EQ(4, (int)bt2.state);
    EXPECT_EQ(5, (int)bt3.state);
}

// [DR-1.0.1 #82] Added under DIS-1, DIS-2 (the walks, review cycle 4): as ENB-9.
UTEST(controls, DIS_6_each_position)
{
    for (int i = 0; i < 3; i++) {
        T();
        three_buttons(5, 5, 5);
        GADGET *g[3] = {&bt1, &bt2, &bt3};
        gui_button_disable(&bt1, (int16_t)(i + 1));
        m_button_sunken(8 + 15 * i);
        PIC();
        for (int k = 0; k < 3; k++) {
            EXPECT_EQ(k == i ? 4 : 5, (int)g[k]->state);
        }
        EXPECT_TRUE(screen_matches_target(6 + 15 * i, 22 + 15 * i));
    }
}

UTEST(controls, SET_1_second_of_three)
{
    T();
    GADGET *a = gui_button_create(1, 2, 3, 4, 5, 6, 7, "OLD1");
    GADGET *b = gui_button_create(2, 2, 3, 4, 5, 6, 7, "OLD2");
    GADGET *c = gui_button_create(3, 2, 3, 4, 5, 6, 7, "OLD3");
    a->next = b;
    b->next = c;
    uint16_t flags = b->flags;
    gui_button_set_label(a, 2, "NEW", 'N');
    EXPECT_STREQ("OLD1", (const char *)((GUI_BUTTON *)a->data)->label);
    EXPECT_STREQ("NEW", (const char *)((GUI_BUTTON *)b->data)->label);
    EXPECT_EQ('N', (int)((GUI_BUTTON *)b->data)->hotkey);
    EXPECT_EQ((int)flags, (int)b->flags);
    PIC();
    EXPECT_EQ(0, pending());
}

UTEST(controls, SET_2_old_block_freed)
{
    T();
    GADGET *a = gui_button_create(1, 2, 3, 4, 5, 6, 7, "OLD");
    char keep[] = "NEW";
    size_t live = mem_test_live();
    gui_button_set_label(a, 1, keep, 'N');
    EXPECT_EQ(live, mem_test_live());
    const char *label = ((GUI_BUTTON *)a->data)->label;
    EXPECT_TRUE(label != keep);
    keep[0] = 'Z';
    EXPECT_STREQ("NEW", label);
}

UTEST(controls, SET_3_absent_or_null)
{
    T();
    GADGET *a = gui_button_create(1, 2, 3, 4, 5, 6, 7, "OLD");
    size_t live = mem_test_live();
    gui_button_set_label(a, 9, "NEW", 'N');
    gui_button_set_label(NULL, 1, "NEW", 'N');
    EXPECT_EQ(live, mem_test_live());
    EXPECT_STREQ("OLD", (const char *)((GUI_BUTTON *)a->data)->label);
}

UTEST(controls, SET_4_duplicate_ids)
{
    T();
    GADGET *a = gui_button_create(1, 2, 3, 4, 5, 6, 7, "ONE");
    GADGET *b = gui_button_create(1, 2, 3, 4, 5, 6, 7, "TWO");
    a->next = b;
    gui_button_set_label(a, 1, "NEW", 'N');
    EXPECT_STREQ("NEW", (const char *)((GUI_BUTTON *)a->data)->label);
    EXPECT_STREQ("TWO", (const char *)((GUI_BUTTON *)b->data)->label);
}

UTEST(controls, SET_5_tilde_no_handling)
{
    T();
    GADGET *a = gui_button_create(1, 2, 3, 4, 5, 6, 7, "OLD");
    uint16_t flags = a->flags;
    gui_button_set_label(a, 1, "~ICON", 'N');
    EXPECT_STREQ("~ICON", (const char *)((GUI_BUTTON *)a->data)->label);
    EXPECT_EQ((int)flags, (int)a->flags);
}

// Added under SET-1, SET-4: the id is compared as a whole word.
UTEST(controls, SET_8_id_whole_word)
{
    T();
    GADGET *a = gui_button_create(0x0102, 2, 3, 4, 5, 6, 7, "ONE");
    GADGET *b = gui_button_create(0x0202, 2, 3, 4, 5, 6, 7, "TWO");
    a->next = b;
    gui_button_set_label(a, 0x0202, "NEW", 'N');
    EXPECT_STREQ("ONE", (const char *)((GUI_BUTTON *)a->data)->label);
    EXPECT_STREQ("NEW", (const char *)((GUI_BUTTON *)b->data)->label);
}

// [DR-1.0.1 #82] Added under SET-1, SET-3 (the walks, review cycle 4): the id in each position,
// each with its own old text and hotkey, so only the found button's change and no other.
UTEST(controls, SET_9_each_position)
{
    static const char *const old[3] = {"OLD1", "OLD2", "OLD3"};
    for (int i = 0; i < 3; i++) {
        T();
        GADGET *g[3];
        for (int k = 0; k < 3; k++) {
            g[k] = gui_button_create((int16_t)(k + 1), 2, 3, 4, 5, 6, (int16_t)(100 + k), old[k]);
        }
        g[0]->next = g[1];
        g[1]->next = g[2];
        gui_button_set_label(g[0], (int16_t)(i + 1), "NEW", 'N');
        for (int k = 0; k < 3; k++) {
            const GUI_BUTTON *rec = g[k]->data;
            EXPECT_STREQ(k == i ? "NEW" : old[k], (const char *)rec->label);
            EXPECT_EQ(k == i ? 'N' : 100 + k, (int)rec->hotkey);
        }
    }
}

UTEST(controls, SET_6_trailing_caret_then_draw)
{
    T();
    GADGET *a = gui_button_create(1, 2, 10, 8, 30, 12, 7, "OLD");
    GUI_BUTTON *rec = a->data;
    rec->color = 0x66;
    rec->hot_color = 0x77;
    gui_button_set_label(a, 1, "A^", 'N');
    gui_button_draw_label(a);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x66);
    PIC();
    EXPECT_EQ(0, (int)((const char *)rec->label)[4]); // length + 2
}

// [DR-1.0.1 #82] Added under SET-2, SET-6 (mutation gate, cycle 6): the new copy ends at the
// caller's NUL; the 'Z' after it would be drawn by the trailing caret's read if it were copied.
UTEST(controls, SET_10_copy_ends_at_the_nul)
{
    static const char src[] = {'A', '^', '\0', 'Z', '\0'};
    T();
    GADGET *a = gui_button_create(1, 2, 10, 8, 30, 12, 7, "OLD");
    ASSERT_TRUE(a != NULL && a->data != NULL);
    GUI_BUTTON *rec = a->data;
    rec->color = 0x66;
    rec->hot_color = 0x77;
    gui_button_set_label(a, 1, src, 'N');
    gui_button_draw_label(a);
    m_stem(24, 12, 6, 0x33);
    m_stem(23, 11, 6, 0x66);
    PIC();
    EXPECT_EQ(0, (int)((const char *)rec->label)[3]);
}

// ---------------------------------------------------------------------------------- the reset

UTEST(controls, RST_1_reset)
{
    T();
    g_gui_state = 2;
    gui_reset();
    EXPECT_EQ(0, (int)g_gui_bounds_x1);
    EXPECT_EQ(0, (int)g_gui_bounds_y1);
    EXPECT_EQ(0, (int)g_gui_bounds_x2);
    EXPECT_EQ(0, (int)g_gui_bounds_y2);
    EXPECT_EQ(0x11, (int)g_gui_color_light);
    EXPECT_EQ(2, (int)g_gui_state);
}

// ---------------------------------------------------------------------------------- the trace

#ifdef SJPORT_TRACE

UTEST(controls, TRC_1_trace_names)
{
    T();
    char trace_dir[800];
    snprintf(trace_dir, sizeof trace_dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_make_dirs(trace_dir));
    trace_enable(trace_dir);
    trace_begin_run("SJ");
    b1("^A");
    GADGET *cg = gui_button_create(1, 2, 3, 4, 5, 6, 7, "OK");
    sld(10, 5, 40, 8, 0);
    inp1("AB", 0);
    lst1();
    gui_init();
    gui_set_colors(1, 2, 3);
    gui_list_bounds(NULL);
    GADGET fr = ctl(5, 6, 10, 4);
    gui_draw_frame(&fr, 1, 2, 1);
    gui_draw_panel(&fr, 3);
    gui_button_draw_label(&g_b);
    g_b.flags = 2;
    gui_button_draw(&g_b);
    gui_slider_draw(&g_s);
    gui_input_draw(&g_i);
    font_set(tf1);
    gui_input_edit(&g_i, 0);
    gui_list_draw(&g_l);
    gui_list_item_color(&g_l, 1);
    text_draw_tabbed("A");
    gui_start_anims(NULL);
    gui_update_anims(NULL);
    gui_draw_controls(NULL);
    gui_redraw_buttons(NULL);
    gui_button_enable(NULL, 1);
    gui_button_disable(NULL, 1);
    gui_button_set_label(NULL, 1, "", 1);
    GADGET *alloc = gui_control_alloc(5);
    gui_controls_free(alloc);
    gui_control_read(cg, NULL);
    btn_load("nosuch");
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
    static const struct {
        const char *name;
        int calls;
    } rows[] = {{"gui_control_alloc", 3},
                {"gui_controls_free", 1},
                {"gui_control_read", 2},
                {"btn_load", 1},
                {"gui_init", 1},
                {"gui_set_colors", 1},
                {"gui_list_bounds", 1},
                {"gui_draw_frame", 6},
                {"gui_draw_controls", 2},
                {"gui_draw_panel", 2},
                {"gui_button_draw", 1},
                {"gui_button_draw_label", 1},
                {"gui_slider_draw", 1},
                {"gui_input_draw", 1},
                {"gui_input_edit", 2},
                {"gui_list_draw", 1},
                {"gui_list_item_color", 5},
                {"text_draw_tabbed", 5},
                {"gui_start_anims", 3},
                {"gui_update_anims", 1},
                {"gui_redraw_buttons", 1},
                {"gui_button_create", 1},
                {"gui_button_enable", 1},
                {"gui_button_disable", 1},
                {"gui_button_set_label", 1}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        char pat[64];
        snprintf(pat, sizeof pat, "\t%s\t%d\t", rows[i].name, rows[i].calls);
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
