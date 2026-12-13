// [DR-1.0.1 #82] gui.btn (TA-1.0.1.3 §4.8, AD-3, AD-12 (d), (j), (n), §8; coding plan CP_82 §4 rows
// ALC, FRE, RDG, BTL, DMP): the .BTN records read field by field, the allocation and the free of a
// chain, and the suite gui_dump against the pictures' oracle (tools/fmt_pictures.py, btn.py).
// Expected values are literals worked from the plan and the disassembly, never computed through
// engine/gui. Built a second time with GUI_BTN_EXITS as test_gui_btn_exits, whose btn_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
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

static char test_dir[700];

static bool make_dir_of_save(const char *leaf)
{
    snprintf(test_dir, sizeof test_dir, "%s/%s", SCRATCH, leaf);
    if (!host_make_dirs(test_dir)) {
        return false;
    }
    FilesPlaces places = {test_dir, test_dir};
    files_set_places(&places);
    return true;
}

static bool write_named(const char *name, const void *data, size_t n)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", test_dir, name);
    return host_save_file(path, data, n);
}

// The file being built.
static uint8_t fb[70000];
static size_t fb_n;

static void b_reset(void) { fb_n = 0; }

static void b8(uint8_t v) { fb[fb_n++] = v; }

static void b16(uint16_t v)
{
    b8((uint8_t)(v & 0xFF));
    b8((uint8_t)(v >> 8));
}

static void b32(uint32_t v)
{
    b16((uint16_t)(v & 0xFFFF));
    b16((uint16_t)(v >> 16));
}

static void bstr(const char *s)
{
    while (*s != '\0') {
        b8((uint8_t)*s++);
    }
}

// F-G with every word its own.
static void b_gadget(uint16_t id, uint16_t type, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                     uint16_t color, uint16_t flags, uint16_t state)
{
    b16(id);
    b16(type);
    b16(x);
    b16(y);
    b16(w);
    b16(h);
    b16(color);
    b16(flags);
    b16(state);
    b32(0xDEADBEEF);
    b32(0xCAFEBABE);
}

// F-G(type).
static void fg(uint16_t type)
{
    b_gadget(0x0301, type, 0x0405, 0x0607, 0x0809, 0x0A0B, 0x0C0D, 0x0E0B, 0x1007);
}

// F-B: a button's 36 bytes.
static void fbutton(void)
{
    b16(0x2111);
    b16(0x2212);
    b16(0x2313);
    b16(0x2414);
    b16(0x2515);
    b16(0x2616);
    b32(0xFEEDFACE);
    b16(0x2717);
    b16(0xFFFF);
    b16(0x2818);
    b16(0xFFFF);
    b16(0x2919);
    for (int i = 0; i < 10; i++) {
        b8(0xFF);
    }
}

// F-L(n; s).
static void flabel(uint16_t n, const char *s)
{
    b16(n);
    bstr(s);
}

#ifndef GUI_BTN_EXITS
static void fslider(void)
{
    b16(0x3121);
    b16(0x3222);
    b16(0x3323);
    b16(0x3424);
    b8(0x41);
    b8(0x42);
    b8(0x43);
    b8(0x44);
}

static void finput(void)
{
    b16(0x5161);
    b16(0x5262);
    b16(0x5363);
    b16(0x5464);
    b16(0x5565);
    b16(0x5666);
    b16(0x5767);
    b32(0xFEEDFACE);
}

static void flist(void)
{
    b16(0x6171);
    b16(0x6272);
    b16(0x6373);
    b16(0x6474);
    b16(0x6575);
    b16(0x6676);
    b16(0x6777);
    b16(0x6878);
    b16(0x6979);
    b16(0x6A7A);
    b32(0xFEEDFACE);
    b32(0xBADC0DE5);
}

// A real MDA file W x H: "TWDL", W, H, one frame, delay 0, the offset table, one key byte.
static void fmda_save(const char *name, uint16_t w, uint16_t h)
{
    b_reset();
    bstr("TWDL");
    b16(w);
    b16(h);
    b16(1);
    b16(0);
    b32(16);
    b8(0);
    if (!write_named(name, fb, fb_n)) {
        exit(98);
    }
}

// An MSH file W x H of pixels P, unpacked, opaque.
static void fmsh_save(const char *name, uint16_t w, uint16_t h, uint8_t p)
{
    b_reset();
    b16(0);
    b16(0);
    b16(w);
    b16(h);
    b8(0);
    for (int i = 0; i < w * h; i++) {
        b8(p);
    }
    if (!write_named(name, fb, fb_n)) {
        exit(98);
    }
}
#endif

#ifdef GUI_BTN_EXITS

// A case ends the process through a fatal: CTest checks its exit code and stderr. 99 means the call
// returned; 98 a broken fixture.
static void exit_begin(const char *leaf)
{
    if (!host_init(true)) {
        exit(98);
    }
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    if (!make_dir_of_save(leaf)) {
        exit(98);
    }
}

// A .BTN of b_gadget's bytes, opened.
static FILEOBJ *exit_open(void)
{
    if (!write_named("X.BTN", fb, fb_n)) {
        exit(98);
    }
    FILEOBJ *f = file_open("x.btn", "r");
    if (f == NULL) {
        exit(98);
    }
    return f;
}

UTEST(btn_exit, ALC_6_no_dia_struct)
{
    (void)utest_result;
    exit_begin("alc6");
    mem_test_fail_alloc(1);
    gui_control_alloc(1);
    exit(99);
}

UTEST(btn_exit, ALC_7_no_dia_subgadget)
{
    (void)utest_result;
    exit_begin("alc7");
    mem_test_fail_alloc(2);
    gui_control_alloc(1);
    exit(99);
}

static void rdg9_type(const char *leaf, uint16_t type)
{
    exit_begin(leaf);
    b_reset();
    fg(type);
    FILEOBJ *f = exit_open();
    GADGET *g = gui_control_alloc(5);
    gui_control_read(g, f);
    exit(99);
}

UTEST(btn_exit, RDG_9_type_0)
{
    (void)utest_result;
    rdg9_type("rdg9a", 0);
}

UTEST(btn_exit, RDG_9_type_5)
{
    (void)utest_result;
    rdg9_type("rdg9b", 5);
}

UTEST(btn_exit, RDG_9_type_FFFF)
{
    (void)utest_result;
    rdg9_type("rdg9c", 0xFFFF);
}

// The test takes the whole word: a low byte of 1 with a high byte is not a button.
UTEST(btn_exit, RDG_9_type_0101)
{
    (void)utest_result;
    rdg9_type("rdg9d", 0x0101);
}

static void rdg17_length(const char *leaf, uint16_t n)
{
    exit_begin(leaf);
    b_reset();
    fg(1);
    fbutton();
    b16(n);
    FILEOBJ *f = exit_open();
    GADGET *g = gui_control_alloc(5);
    gui_control_read(g, f);
    exit(99);
}

UTEST(btn_exit, RDG_17_length_8000)
{
    (void)utest_result;
    rdg17_length("rdg17a", 0x8000);
}

UTEST(btn_exit, RDG_17_length_FFFF)
{
    (void)utest_result;
    rdg17_length("rdg17b", 0xFFFF);
}

UTEST(btn_exit, RDG_17_length_FFFD)
{
    (void)utest_result;
    rdg17_length("rdg17c", 0xFFFD);
}

UTEST(btn_exit, RDG_18_no_sys_text)
{
    (void)utest_result;
    exit_begin("rdg18");
    b_reset();
    fg(1);
    fbutton();
    flabel(2, "OK");
    FILEOBJ *f = exit_open();
    GADGET *g = gui_control_alloc(5);
    mem_test_fail_alloc(2);
    gui_control_read(g, f);
    exit(99);
}

static void rdg19_type(const char *leaf, uint16_t type)
{
    exit_begin(leaf);
    b_reset();
    fg(type);
    FILEOBJ *f = exit_open();
    GADGET *g = gui_control_alloc(5);
    mem_test_fail_alloc(1);
    gui_control_read(g, f);
    exit(99);
}

UTEST(btn_exit, RDG_19_no_record_type_1)
{
    (void)utest_result;
    rdg19_type("rdg19a", 1);
}

UTEST(btn_exit, RDG_19_no_record_type_2)
{
    (void)utest_result;
    rdg19_type("rdg19b", 2);
}

UTEST(btn_exit, RDG_19_no_record_type_3)
{
    (void)utest_result;
    rdg19_type("rdg19c", 3);
}

UTEST(btn_exit, RDG_19_no_record_type_4)
{
    (void)utest_result;
    rdg19_type("rdg19d", 4);
}

UTEST(btn_exit, BTL_12_manifest_missing)
{
    (void)utest_result;
    exit_begin("btl12");
    char game[800];
    snprintf(game, sizeof game, "%s/game", test_dir);
    if (!host_make_dirs(game) || !content_set_installation(game)) {
        exit(98);
    }
    btn_load("play");
    exit(99);
}

UTEST(btn_exit, BTL_13_no_memory_first_gadget)
{
    (void)utest_result;
    exit_begin("btl13");
    mem_test_fail_alloc(1);
    btn_load("nosuch");
    exit(99);
}

UTEST_STATE();

// A real box waits for OK: the fatal path needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_gui_btn_exits: run with SDL_VIDEO_DRIVER=dummy\n");
        return 1;
    }
    return utest_main(argc, argv);
}

#else

#ifndef FMT_PICTURES_OUT
#error "FMT_PICTURES_OUT names tools.fmt_pictures_dump's folder (tests/CMakeLists.txt)"
#endif

// ---------------------------------------------------------------------------------- the fixtures

static bool start(const char *leaf)
{
    if (!host_init(true)) {
        return false;
    }
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    return leaf == NULL || make_dir_of_save(leaf);
}

// g prior: every word 5A5Ah, the pointers sentinels.
static int sentinel_a, sentinel_b;

static void g_prior(GADGET *g)
{
    g->id = 0x5A5A;
    g->type = 0x5A5A;
    g->x = 0x5A5A;
    g->y = 0x5A5A;
    g->w = 0x5A5A;
    g->h = 0x5A5A;
    g->color = 0x5A5A;
    g->flags = 0x5A5A;
    g->state = 0x5A5A;
    g->data = &sentinel_a;
    g->next = (GADGET *)&sentinel_b;
}

#define EXPECT_PRIOR(g)                                                                            \
    do {                                                                                           \
        EXPECT_EQ(0x5A5A, (int)(g).id);                                                            \
        EXPECT_EQ(0x5A5A, (int)(g).type);                                                          \
        EXPECT_EQ(0x5A5A, (int)(g).x);                                                             \
        EXPECT_EQ(0x5A5A, (int)(g).y);                                                             \
        EXPECT_EQ(0x5A5A, (int)(g).w);                                                             \
        EXPECT_EQ(0x5A5A, (int)(g).h);                                                             \
        EXPECT_EQ(0x5A5A, (int)(g).color);                                                         \
        EXPECT_EQ(0x5A5A, (int)(g).flags);                                                         \
        EXPECT_EQ(0x5A5A, (int)(g).state);                                                         \
        EXPECT_TRUE((g).data == (void *)&sentinel_a);                                              \
        EXPECT_TRUE((g).next == (GADGET *)&sentinel_b);                                            \
    } while (0)

// The bytes built so far as X.BTN, opened.
static FILEOBJ *open_built(void)
{
    if (!write_named("X.BTN", fb, fb_n)) {
        return NULL;
    }
    return file_open("x.btn", "r");
}

// RDG-1's nine words of F-G(1).
static void expect_fg_words(int *utest_result_ptr, const GADGET *g, int type)
{
    int *utest_result = utest_result_ptr;
    EXPECT_EQ(0x0301, (int)g->id);
    EXPECT_EQ(type, (int)g->type);
    EXPECT_EQ(0x0405, (int)g->x);
    EXPECT_EQ(0x0607, (int)g->y);
    EXPECT_EQ(0x0809, (int)g->w);
    EXPECT_EQ(0x0A0B, (int)g->h);
    EXPECT_EQ(0x0C0D, (int)g->color);
    EXPECT_EQ(0x0E0B, (int)g->flags);
    EXPECT_EQ(0x1007, (int)g->state);
}

// ---------------------------------------------------------------------------------- the rows

UTEST(btn, ALC_1_button)
{
    ASSERT_TRUE(start(NULL));
    size_t live = mem_test_live();
    GADGET *g = gui_control_alloc(1);
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(live + 2, mem_test_live());
    EXPECT_EQ(0, (int)g->id);
    EXPECT_EQ(0, (int)g->type);
    EXPECT_EQ(0, (int)g->x);
    EXPECT_EQ(0, (int)g->flags);
    EXPECT_EQ(0, (int)g->state);
    EXPECT_TRUE(g->next == NULL);
    ASSERT_TRUE(g->data != NULL);
    GUI_BUTTON *rec = g->data;
    EXPECT_EQ(0, (int)rec->hotkey);
    EXPECT_TRUE(rec->label == NULL);
    EXPECT_EQ(0, (int)rec->font);
    rec->font = 1;
    EXPECT_EQ(1, (int)rec->font);
}

UTEST(btn, ALC_2_other_records)
{
    ASSERT_TRUE(start(NULL));
    size_t live = mem_test_live();
    GADGET *g2 = gui_control_alloc(2);
    EXPECT_EQ(live + 2, mem_test_live());
    GADGET *g3 = gui_control_alloc(3);
    EXPECT_EQ(live + 4, mem_test_live());
    GADGET *g4 = gui_control_alloc(4);
    EXPECT_EQ(live + 6, mem_test_live());
    ASSERT_TRUE(g2 != NULL && g3 != NULL && g4 != NULL);
    ((GUI_SLIDER *)g2->data)->unknown_8[3] = 7;
    ((GUI_INPUT *)g3->data)->buf = (char *)&sentinel_a;
    ((GUI_LIST *)g4->data)->items = (char **)&sentinel_a;
    EXPECT_EQ(7, (int)((GUI_SLIDER *)g2->data)->unknown_8[3]);
    EXPECT_TRUE(((GUI_INPUT *)g3->data)->buf == (char *)&sentinel_a);
    EXPECT_TRUE(((GUI_LIST *)g4->data)->items == (char **)&sentinel_a);
}

UTEST(btn, ALC_3_type_0)
{
    ASSERT_TRUE(start(NULL));
    size_t live = mem_test_live();
    GADGET *g = gui_control_alloc(0);
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(live + 1, mem_test_live());
    EXPECT_TRUE(g->data == NULL);
}

UTEST(btn, ALC_4_type_5)
{
    ASSERT_TRUE(start(NULL));
    size_t live = mem_test_live();
    GADGET *g = gui_control_alloc(5);
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(live + 1, mem_test_live());
    EXPECT_TRUE(g->data == NULL);
}

UTEST(btn, ALC_5_type_minus_one)
{
    ASSERT_TRUE(start(NULL));
    size_t live = mem_test_live();
    GADGET *g = gui_control_alloc(-1);
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(live + 1, mem_test_live());
    EXPECT_TRUE(g->data == NULL);
}

// Added under ALC-5: the type is taken as a whole word, so 0101h-0104h name no record.
UTEST(btn, ALC_8_type_high_byte)
{
    static const int16_t types[] = {0x0101, 0x0102, 0x0103, 0x0104, -255};
    for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
        ASSERT_TRUE(start(NULL));
        size_t live = mem_test_live();
        GADGET *g = gui_control_alloc(types[i]);
        ASSERT_TRUE(g != NULL);
        EXPECT_EQ(live + 1, mem_test_live());
        EXPECT_TRUE(g->data == NULL);
    }
}

UTEST(btn, FRE_1_null)
{
    ASSERT_TRUE(start(NULL));
    size_t live = mem_test_live();
    gui_controls_free(NULL);
    EXPECT_EQ(live, mem_test_live());
}

UTEST(btn, FRE_2_bare)
{
    ASSERT_TRUE(start(NULL));
    GADGET *g = gui_control_alloc(5);
    g->flags = 0x40;
    size_t live = mem_test_live();
    gui_controls_free(g);
    EXPECT_EQ(live - 1, mem_test_live());
}

// A type-1 control with a heap label.
static GADGET *button_with_label(uint16_t flags)
{
    GADGET *g = gui_control_alloc(1);
    g->type = 1;
    g->flags = flags;
    ((GUI_BUTTON *)g->data)->label = mem_alloc("t", 4);
    return g;
}

UTEST(btn, FRE_3_text_label)
{
    ASSERT_TRUE(start(NULL));
    GADGET *g = button_with_label(2);
    size_t live = mem_test_live();
    gui_controls_free(g);
    EXPECT_EQ(live - 3, mem_test_live());
}

UTEST(btn, FRE_4_mda_label)
{
    ASSERT_TRUE(start(NULL));
    GADGET *g = gui_control_alloc(1);
    g->type = 1;
    g->flags = 0x40;
    MDA_ANIM *a = mem_alloc("a", sizeof(MDA_ANIM));
    a->data = mem_alloc("d", 16);
    ((GUI_BUTTON *)g->data)->label = a;
    size_t live = mem_test_live();
    gui_controls_free(g);
    EXPECT_EQ(live - 4, mem_test_live());
}

UTEST(btn, FRE_5_flags_42_null_label)
{
    ASSERT_TRUE(start(NULL));
    GADGET *g = gui_control_alloc(1);
    g->type = 1;
    g->flags = 0x42;
    size_t live = mem_test_live();
    gui_controls_free(g);
    EXPECT_EQ(live - 2, mem_test_live());
}

UTEST(btn, FRE_6_msh_label)
{
    ASSERT_TRUE(start(NULL));
    GADGET *g = button_with_label(0x22);
    size_t live = mem_test_live();
    gui_controls_free(g);
    EXPECT_EQ(live - 3, mem_test_live());
}

UTEST(btn, FRE_7_image_style_keeps_label)
{
    ASSERT_TRUE(start(NULL));
    GADGET *g = button_with_label(0);
    void *label = ((GUI_BUTTON *)g->data)->label;
    size_t live = mem_test_live();
    gui_controls_free(g);
    EXPECT_EQ(live - 2, mem_test_live());
    mem_free(label, NULL);
    EXPECT_EQ(live - 3, mem_test_live());
}

UTEST(btn, FRE_8_slider_flags_40)
{
    ASSERT_TRUE(start(NULL));
    GADGET *g = gui_control_alloc(2);
    g->type = 2;
    g->flags = 0x40;
    size_t live = mem_test_live();
    gui_controls_free(g);
    EXPECT_EQ(live - 2, mem_test_live());
}

UTEST(btn, FRE_9_chain_of_three)
{
    ASSERT_TRUE(start(NULL));
    size_t live = mem_test_live();
    GADGET *a = button_with_label(2);
    GADGET *b = gui_control_alloc(2);
    b->type = 2;
    GADGET *c = gui_control_alloc(5);
    a->next = b;
    b->next = c;
    gui_controls_free(a);
    EXPECT_EQ(live, mem_test_live());
}

// An animation the record really holds: a block for itself and a block for its file's bytes.
static MDA_ANIM *anim_block(void)
{
    MDA_ANIM *a = mem_alloc("a", sizeof(MDA_ANIM));
    a->data = mem_alloc("d", 16);
    return a;
}

// Added under FRE-8: only exactly type 1 reaches the label; the record holds a real animation, so a
// loose type test frees it.
UTEST(btn, FRE_10_type_tested_exactly)
{
    static const int16_t types[] = {0, 2, 3, 4, 5, -1, 0x0101};
    for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
        ASSERT_TRUE(start(NULL));
        GADGET *g = gui_control_alloc(1);
        g->type = types[i];
        g->flags = 0x40;
        MDA_ANIM *a = anim_block();
        ((GUI_BUTTON *)g->data)->label = a;
        size_t live = mem_test_live();
        gui_controls_free(g);
        EXPECT_EQ(live - 2, mem_test_live());
        mem_free(a->data, NULL);
        mem_free(a, NULL);
        EXPECT_EQ(live - 4, mem_test_live());
    }
}

// Added under FRE-4: bit 6 among other bits still goes to mda_free (-4, not the text path's -3).
UTEST(btn, FRE_11_mda_bit_among_others)
{
    static const uint16_t flags[] = {0x0042, 0x004B, 0xFFFF};
    for (size_t i = 0; i < sizeof flags / sizeof flags[0]; i++) {
        ASSERT_TRUE(start(NULL));
        GADGET *g = gui_control_alloc(1);
        g->type = 1;
        g->flags = flags[i];
        ((GUI_BUTTON *)g->data)->label = anim_block();
        size_t live = mem_test_live();
        gui_controls_free(g);
        EXPECT_EQ(live - 4, mem_test_live());
    }
}

// Added under FRE-3 and FRE-7: bit 1 among other bits frees the text (-3); bit 1 and bit 6 clear
// with other bits set leaves it (-2), and the test frees it.
UTEST(btn, FRE_12_text_bit_among_others)
{
    static const struct {
        uint16_t flags;
        size_t freed;
    } cases[] = {{0x000B, 3}, {0xFFBF, 3}, {0x000D, 2}, {0x0021, 2}, {0xFFBD, 2}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        ASSERT_TRUE(start(NULL));
        GADGET *g = button_with_label(cases[i].flags);
        void *label = ((GUI_BUTTON *)g->data)->label;
        size_t live = mem_test_live();
        gui_controls_free(g);
        EXPECT_EQ(live - cases[i].freed, mem_test_live());
        if (cases[i].freed == 2) {
            mem_free(label, NULL);
            EXPECT_EQ(live - 3, mem_test_live());
        }
    }
}

// Added under FRE-3: bit 1 without bit 6 is a text label, freed by mem_free alone. The block is
// shaped like an animation whose data names a live block, so a wrong mda_free takes that block too.
UTEST(btn, FRE_14_text_label_is_not_an_anim)
{
    ASSERT_TRUE(start(NULL));
    GADGET *g = button_with_label(2);
    GUI_BUTTON *rec = g->data;
    mem_free(rec->label, NULL);
    MDA_ANIM *looks_like = mem_alloc("t", sizeof(MDA_ANIM));
    void *kept = mem_alloc("kept", 16);
    looks_like->data = kept;
    rec->label = looks_like;
    size_t live = mem_test_live();
    gui_controls_free(g);
    EXPECT_EQ(live - 3, mem_test_live()); // gadget, record, label; not the block it names
    mem_free(kept, NULL);
    EXPECT_EQ(live - 4, mem_test_live());
}

// Added under FRE-2: type 1 with no record: nothing reads through data.
UTEST(btn, FRE_13_type_1_no_record)
{
    ASSERT_TRUE(start(NULL));
    GADGET *g = gui_control_alloc(5);
    g->type = 1;
    g->flags = 0x42;
    size_t live = mem_test_live();
    gui_controls_free(g);
    EXPECT_EQ(live - 1, mem_test_live());
}

UTEST(btn, RDG_1_nine_words)
{
    ASSERT_TRUE(start("rdg1"));
    b_reset();
    fg(1);
    fbutton();
    flabel(2, "^X");
    b8(0);
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    EXPECT_EQ(0, (int)gui_control_read(&g, f));
    expect_fg_words(utest_result, &g, 1);
    file_close(f);
}

UTEST(btn, RDG_2_stale_pointers)
{
    ASSERT_TRUE(start("rdg2"));
    b_reset();
    fg(1);
    fbutton();
    flabel(2, "^X");
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    size_t live = mem_test_live();
    gui_control_read(&g, f);
    EXPECT_TRUE(g.next == NULL);
    EXPECT_TRUE(g.data != NULL && g.data != (void *)&sentinel_a);
    EXPECT_EQ(live + 2, mem_test_live());
    file_close(f);
}

UTEST(btn, RDG_3_button_record)
{
    ASSERT_TRUE(start("rdg3"));
    b_reset();
    fg(1);
    fbutton();
    flabel(3, "^AB");
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL);
    EXPECT_EQ(0x2111, (int)rec->nav_up);
    EXPECT_EQ(0x2212, (int)rec->nav_down);
    EXPECT_EQ(0x2313, (int)rec->nav_left);
    EXPECT_EQ(0x2414, (int)rec->nav_right);
    EXPECT_EQ(0x2515, (int)rec->hotkey);
    EXPECT_EQ(0x2616, (int)rec->group);
    EXPECT_EQ(0x2717, (int)rec->color);
    EXPECT_EQ(0x2818, (int)rec->hot_color);
    EXPECT_EQ(0x2919, (int)rec->font);
    EXPECT_STREQ("^AB", (const char *)rec->label);
    EXPECT_EQ(0, (int)((const char *)rec->label)[5]); // length + 2: the block's last byte
    file_close(f);
}

UTEST(btn, RDG_4_image_style)
{
    ASSERT_TRUE(start("rdg4"));
    b_reset();
    b_gadget(0x0301, 1, 0x0405, 0x0607, 0x0809, 0x0A0B, 0x0C0D, 0x0E09, 0x1007);
    fbutton();
    flabel(2, "^X");
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL);
    EXPECT_TRUE(rec->label == NULL);
    EXPECT_EQ(62, (int)file_tell(f));
    file_close(f);
}

UTEST(btn, RDG_5_slider)
{
    ASSERT_TRUE(start("rdg5"));
    b_reset();
    fg(2);
    fslider();
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    EXPECT_EQ(1, (int)gui_control_read(&g, f)); // the end
    GUI_SLIDER *rec = g.data;
    ASSERT_TRUE(rec != NULL);
    EXPECT_EQ(0x3121, (int)rec->min);
    EXPECT_EQ(0x3222, (int)rec->max);
    EXPECT_EQ(0x3323, (int)rec->knob_start);
    EXPECT_EQ(0x3424, (int)rec->knob_end);
    EXPECT_EQ(0x41, (int)rec->unknown_8[0]);
    EXPECT_EQ(0x42, (int)rec->unknown_8[1]);
    EXPECT_EQ(0x43, (int)rec->unknown_8[2]);
    EXPECT_EQ(0x44, (int)rec->unknown_8[3]);
    file_close(f);
}

UTEST(btn, RDG_6_input)
{
    ASSERT_TRUE(start("rdg6"));
    b_reset();
    fg(3);
    finput();
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    GUI_INPUT *rec = g.data;
    ASSERT_TRUE(rec != NULL);
    EXPECT_EQ(0x5161, (int)rec->scroll);
    EXPECT_EQ(0x5262, (int)rec->cursor);
    EXPECT_EQ(0x5363, (int)rec->maxlen);
    EXPECT_EQ(0x5464, (int)rec->color);
    EXPECT_EQ(0x5565, (int)rec->cursor_color[0]);
    EXPECT_EQ(0x5666, (int)rec->cursor_color[1]);
    EXPECT_EQ(0x5767, (int)rec->unknown_c);
    EXPECT_TRUE(rec->buf == NULL);
    file_close(f);
}

UTEST(btn, RDG_7_list)
{
    ASSERT_TRUE(start("rdg7"));
    b_reset();
    fg(4);
    flist();
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    GUI_LIST *rec = g.data;
    ASSERT_TRUE(rec != NULL);
    EXPECT_EQ(0x6171, (int)rec->color);
    EXPECT_EQ(0x6272, (int)rec->color_marked);
    EXPECT_EQ(0x6373, (int)rec->color_current);
    EXPECT_EQ(0x6474, (int)rec->color_current_marked);
    EXPECT_EQ(0x6575, (int)rec->bar_color);
    EXPECT_EQ(0x6676, (int)rec->row_height);
    EXPECT_EQ(0x6777, (int)rec->count);
    EXPECT_EQ(0x6878, (int)rec->top);
    EXPECT_EQ(0x6979, (int)rec->current);
    EXPECT_EQ(0x6A7A, (int)rec->font);
    EXPECT_TRUE(rec->marks == NULL);
    EXPECT_TRUE(rec->items == NULL);
    file_close(f);
}

UTEST(btn, RDG_8_second_file_same_g)
{
    ASSERT_TRUE(start("rdg8"));
    b_reset();
    fg(1);
    fbutton();
    flabel(2, "^X");
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    file_close(f);
    expect_fg_words(utest_result, &g, 1);
    b_reset();
    b_gadget(0x1122, 2, 0x3344, 0x5566, 0x7788, 0x99AA, 0xBBCC, 0x0010, 0x0020);
    fslider();
    f = open_built();
    ASSERT_TRUE(f != NULL);
    g.next = (GADGET *)&sentinel_b;
    gui_control_read(&g, f);
    EXPECT_EQ(0x1122, (int)g.id);
    EXPECT_EQ(2, (int)g.type);
    EXPECT_EQ(0x3344, (int)g.x);
    EXPECT_EQ(0x5566, (int)g.y);
    EXPECT_EQ(0x7788, (int)g.w);
    EXPECT_EQ(-26198, (int)g.h);
    EXPECT_EQ(-17460, (int)g.color);
    EXPECT_EQ(0x0010, (int)g.flags);
    EXPECT_EQ(0x0020, (int)g.state);
    EXPECT_TRUE(g.next == NULL);
    file_close(f);
}

UTEST(btn, RDG_10_short_0_bytes)
{
    ASSERT_TRUE(start("rdg10"));
    b_reset();
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    EXPECT_EQ(1, (int)gui_control_read(&g, f));
    EXPECT_PRIOR(g);
    file_close(f);
}

UTEST(btn, RDG_11_short_1_byte)
{
    ASSERT_TRUE(start("rdg11"));
    b_reset();
    b8(0x01);
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    EXPECT_EQ(1, (int)gui_control_read(&g, f));
    EXPECT_EQ(0x5A01, (int)g.id);
    EXPECT_EQ(0x5A5A, (int)g.type);
    EXPECT_EQ(0x5A5A, (int)g.state);
    EXPECT_TRUE(g.data == (void *)&sentinel_a);
    EXPECT_TRUE(g.next == (GADGET *)&sentinel_b);
    file_close(f);
}

UTEST(btn, RDG_12_short_25_bytes)
{
    ASSERT_TRUE(start("rdg12"));
    b_reset();
    fg(1);
    fb_n = 25;
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    EXPECT_EQ(1, (int)gui_control_read(&g, f));
    expect_fg_words(utest_result, &g, 1);
    EXPECT_TRUE(g.data == (void *)&sentinel_a);
    EXPECT_TRUE(g.next == (GADGET *)&sentinel_b);
    file_close(f);
}

// [DR-1.0.1 #82] Added under RDG-11, RDG-12 (the walks, review cycle 4): nine prior words each its
// own, so the words-to-bytes walk is shown word by word: three bytes overlaid, the rest kept.
UTEST(btn, RDG_28_short_read_keeps_each_word)
{
    ASSERT_TRUE(start("rdg28"));
    b_reset();
    b8(0x81);
    b8(0x82);
    b8(0x83);
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    g.id = 0x1111;
    g.type = 0x2222;
    g.x = 0x3333;
    g.y = 0x4444;
    g.w = 0x5555;
    g.h = 0x6666;
    g.color = 0x7777;
    g.flags = 0x1188;
    g.state = 0x2299;
    EXPECT_EQ(1, (int)gui_control_read(&g, f));
    EXPECT_EQ(-32127, (int)g.id); // 8281h
    EXPECT_EQ(0x2283, (int)g.type);
    EXPECT_EQ(0x3333, (int)g.x);
    EXPECT_EQ(0x4444, (int)g.y);
    EXPECT_EQ(0x5555, (int)g.w);
    EXPECT_EQ(0x6666, (int)g.h);
    EXPECT_EQ(0x7777, (int)g.color);
    EXPECT_EQ(0x1188, (int)g.flags);
    EXPECT_EQ(0x2299, (int)g.state);
    EXPECT_TRUE(g.data == (void *)&sentinel_a);
    EXPECT_TRUE(g.next == (GADGET *)&sentinel_b);
    file_close(f);
}

// [DR-1.0.1 #82] Added under RDG-3, RDG-5, RDG-6, RDG-7 (mutation gate, cycle 6): a file that ends
// right after the 26 bytes of each type. Each record is decoded from its zero-initialized bytes, so
// its first word is 0, not a stale byte; type 1 (flags 0E0Bh, bit 1) reads no length and gets "".
UTEST(btn, RDG_29_record_short_reads_zero)
{
    ASSERT_TRUE(start("rdg29"));
    for (uint16_t type = 1; type <= 4; type++) {
        b_reset();
        fg(type);
        FILEOBJ *f = open_built();
        ASSERT_TRUE(f != NULL);
        GADGET g;
        g_prior(&g);
        EXPECT_EQ(1, (int)gui_control_read(&g, f));
        expect_fg_words(utest_result, &g, type);
        ASSERT_TRUE(g.data != NULL && g.data != (void *)&sentinel_a);
        EXPECT_TRUE(g.next == NULL);
        switch (type) {
        case 1: {
            const GUI_BUTTON *rec = g.data;
            EXPECT_EQ(0, (int)rec->nav_up);
            EXPECT_EQ(0, (int)rec->nav_down);
            EXPECT_EQ(0, (int)rec->font);
            ASSERT_TRUE(rec->label != NULL);
            EXPECT_STREQ("", (const char *)rec->label);
            break;
        }
        case 2:
            EXPECT_EQ(0, (int)((const GUI_SLIDER *)g.data)->min);
            EXPECT_EQ(0, (int)((const GUI_SLIDER *)g.data)->max);
            break;
        case 3:
            EXPECT_EQ(0, (int)((const GUI_INPUT *)g.data)->scroll);
            EXPECT_EQ(0, (int)((const GUI_INPUT *)g.data)->cursor);
            break;
        default:
            EXPECT_EQ(0, (int)((const GUI_LIST *)g.data)->color);
            EXPECT_EQ(0, (int)((const GUI_LIST *)g.data)->color_marked);
            break;
        }
        file_close(f);
    }
}

UTEST(btn, RDG_13_null_file)
{
    ASSERT_TRUE(start(NULL));
    GADGET g;
    g_prior(&g);
    EXPECT_EQ(1, (int)gui_control_read(&g, NULL));
    EXPECT_PRIOR(g);
}

UTEST(btn, RDG_14_label_length_0)
{
    ASSERT_TRUE(start("rdg14"));
    b_reset();
    fg(1);
    fbutton();
    flabel(0, "");
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    size_t live = mem_test_live();
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL && rec->label != NULL);
    EXPECT_STREQ("", (const char *)rec->label);
    EXPECT_EQ(0, (int)((const char *)rec->label)[2]); // the block of 3
    EXPECT_EQ(live + 2, mem_test_live());
    file_close(f);
}

UTEST(btn, RDG_15_label_length_0102)
{
    ASSERT_TRUE(start("rdg15"));
    b_reset();
    fg(1);
    fbutton();
    b16(0x0102);
    for (int i = 0; i < 258; i++) {
        b8((uint8_t)('A' + i % 26));
    }
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL && rec->label != NULL);
    const char *text = rec->label;
    EXPECT_EQ(258, (int)strlen(text));
    EXPECT_EQ('A', (int)text[0]);
    EXPECT_EQ('A' + 257 % 26, (int)text[257]);
    file_close(f);
}

UTEST(btn, RDG_16_length_7FFF_short_file)
{
    ASSERT_TRUE(start("rdg16"));
    b_reset();
    fg(1);
    fbutton();
    b16(0x7FFF);
    bstr("13 BYTES HERE");
    FILEOBJ *f = open_built();
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL && rec->label != NULL);
    const char *text = rec->label;
    EXPECT_EQ(0, memcmp(text, "13 BYTES HERE", 13));
    bool rest_zero = true;
    for (int i = 13; i < 0x7FFF; i++) {
        rest_zero = rest_zero && text[i] == 0;
    }
    EXPECT_TRUE(rest_zero);
    file_close(f);
}

// A button's bytes with a label, the gadget at (30, 20, w, h).
static FILEOBJ *open_label(uint16_t w, uint16_t h, const char *s)
{
    b_reset();
    b_gadget(0x0301, 1, 30, 20, w, h, 0x0C0D, 0x0E0B, 0x1007);
    fbutton();
    flabel((uint16_t)strlen(s), s);
    return open_built();
}

UTEST(btn, RDG_20_tilde_loads_msh)
{
    ASSERT_TRUE(start("rdg20"));
    fmsh_save("ICON.MSH", 2, 2, 0x55);
    uint8_t icon[13];
    ASSERT_EQ(13, (int)fb_n);
    memcpy(icon, fb, 13);
    FILEOBJ *f = open_label(10, 10, "~ICON");
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    size_t live = mem_test_live();
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL && rec->label != NULL);
    EXPECT_EQ(0x0E2B, (int)g.flags); // the bit ORed in, F-G's 0E0Bh kept
    EXPECT_EQ(0, memcmp(rec->label, icon, 13));
    EXPECT_EQ(live + 2, mem_test_live()); // record and image; the text block is gone
    file_close(f);
}

UTEST(btn, RDG_21_tilde_long_name)
{
    ASSERT_TRUE(start("rdg21"));
    char s[120];
    s[0] = '~';
    memset(s + 1, 'N', 100);
    s[101] = '\0';
    FILEOBJ *f = open_label(10, 10, s);
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    size_t live = mem_test_live();
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL);
    EXPECT_TRUE(rec->label == NULL);
    EXPECT_EQ(live + 1, mem_test_live()); // the record only
    file_close(f);
}

UTEST(btn, RDG_22_tilde_no_file)
{
    ASSERT_TRUE(start("rdg22"));
    FILEOBJ *f = open_label(10, 10, "~NOPE");
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL);
    EXPECT_EQ(0x0E2B, (int)g.flags);
    EXPECT_TRUE(rec->label == NULL);
    file_close(f);
}

UTEST(btn, RDG_23_backquote_loads_mda)
{
    ASSERT_TRUE(start("rdg23"));
    fmda_save("ANIM.MDA", 10, 7);
    FILEOBJ *f = open_label(21, 11, "`ANIM");
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    size_t live = mem_test_live();
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL && rec->label != NULL);
    EXPECT_EQ(0x0E4B, (int)g.flags); // the bit ORed in, F-G's 0E0Bh kept
    MDA_ANIM *a = rec->label;
    EXPECT_EQ(35, (int)a->x);
    EXPECT_EQ(22, (int)a->y);
    EXPECT_EQ(live + 3, mem_test_live()); // record, animation, file; the text block is gone
    file_close(f);
}

UTEST(btn, RDG_24_negative_size_arithmetic_shift)
{
    ASSERT_TRUE(start("rdg24"));
    fmda_save("ANIM.MDA", 10, 7);
    FILEOBJ *f = open_label(0xFFFD, 0xFFFF, "`ANIM"); // w -3, h -1
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL && rec->label != NULL);
    MDA_ANIM *a = rec->label;
    EXPECT_EQ(23, (int)a->x);
    EXPECT_EQ(16, (int)a->y);
    file_close(f);
}

UTEST(btn, RDG_25_width_u16_shift)
{
    ASSERT_TRUE(start("rdg25"));
    fmda_save("ANIM.MDA", 0x8002, 7);
    FILEOBJ *f = open_label(21, 11, "`ANIM");
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL && rec->label != NULL);
    MDA_ANIM *a = rec->label;
    EXPECT_EQ(-16345, (int)a->x);
    file_close(f);
}

UTEST(btn, RDG_26_backquote_no_file)
{
    ASSERT_TRUE(start("rdg26"));
    FILEOBJ *f = open_label(10, 10, "`NOPE");
    ASSERT_TRUE(f != NULL);
    GADGET g;
    g_prior(&g);
    gui_control_read(&g, f);
    GUI_BUTTON *rec = g.data;
    ASSERT_TRUE(rec != NULL);
    EXPECT_EQ(0x0E4B, (int)g.flags);
    EXPECT_TRUE(rec->label == NULL);
    file_close(f);
}

UTEST(btn, RDG_27_peek_next_byte)
{
    static const struct {
        int byte;
        int expected;
    } cases[] = {{0x00, 0}, {0x7F, 0}, {0x80, 0}, {0xFE, 0}, {0xFF, 1}, {-1, 1}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char leaf[32];
        snprintf(leaf, sizeof leaf, "rdg27_%d", (int)i);
        ASSERT_TRUE(start(leaf));
        b_reset();
        fg(2);
        fslider();
        if (cases[i].byte >= 0) {
            b8((uint8_t)cases[i].byte);
        }
        FILEOBJ *f = open_built();
        ASSERT_TRUE(f != NULL);
        GADGET g;
        g_prior(&g);
        EXPECT_EQ(cases[i].expected, (int)gui_control_read(&g, f));
        if (cases[i].expected == 0) {
            EXPECT_EQ(38, (int)file_tell(f)); // back on the peeked byte
        }
        file_close(f);
    }
}

UTEST(btn, BTL_1_name_decides)
{
    ASSERT_TRUE(start("btl1"));
    b_reset();
    b_gadget(0x0044, 2, 1, 2, 3, 4, 5, 0, 0);
    fslider();
    ASSERT_TRUE(write_named("X.BTN", fb, fb_n));
    b_reset();
    b_gadget(0x0055, 2, 1, 2, 3, 4, 5, 0, 0);
    fslider();
    ASSERT_TRUE(write_named("Y.BTN", fb, fb_n));
    GADGET *x = btn_load("x");
    GADGET *y = btn_load("y");
    ASSERT_TRUE(x != NULL && y != NULL);
    EXPECT_EQ(0x44, (int)x->id);
    EXPECT_EQ(0x55, (int)y->id);
}

// A slider control with the given id as a file's next record.
static void b_slider_control(uint16_t id)
{
    b_gadget(id, 2, 1, 2, 3, 4, 5, 0, 0);
    fslider();
}

UTEST(btn, BTL_2_chain_order)
{
    ASSERT_TRUE(start("btl2"));
    b_reset();
    b_slider_control(11);
    b_slider_control(12);
    b_slider_control(13);
    ASSERT_TRUE(write_named("X.BTN", fb, fb_n));
    GADGET *g = btn_load("x");
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(11, (int)g->id);
    ASSERT_TRUE(g->next != NULL);
    EXPECT_EQ(12, (int)g->next->id);
    ASSERT_TRUE(g->next->next != NULL);
    EXPECT_EQ(13, (int)g->next->next->id);
    EXPECT_TRUE(g->next->next->next == NULL);
}

UTEST(btn, BTL_3_mixed_types)
{
    ASSERT_TRUE(start("btl3"));
    b_reset();
    b_gadget(21, 1, 1, 2, 3, 4, 5, 2, 5);
    fbutton();
    flabel(2, "HI");
    b_slider_control(22);
    b_gadget(23, 3, 1, 2, 3, 4, 5, 0, 0);
    finput();
    b_gadget(24, 4, 1, 2, 3, 4, 5, 0, 0);
    flist();
    ASSERT_TRUE(write_named("X.BTN", fb, fb_n));
    GADGET *g = btn_load("x");
    ASSERT_TRUE(g != NULL && g->next != NULL && g->next->next != NULL &&
                g->next->next->next != NULL);
    GADGET *g2 = g->next;
    GADGET *g3 = g2->next;
    GADGET *g4 = g3->next;
    EXPECT_EQ(21, (int)g->id);
    EXPECT_EQ(1, (int)g->type);
    EXPECT_EQ(0x2919, (int)((GUI_BUTTON *)g->data)->font);
    EXPECT_STREQ("HI", (const char *)((GUI_BUTTON *)g->data)->label);
    EXPECT_EQ(22, (int)g2->id);
    EXPECT_EQ(0x3424, (int)((GUI_SLIDER *)g2->data)->knob_end);
    EXPECT_EQ(23, (int)g3->id);
    EXPECT_EQ(0x5464, (int)((GUI_INPUT *)g3->data)->color);
    EXPECT_EQ(24, (int)g4->id);
    EXPECT_EQ(0x6A7A, (int)((GUI_LIST *)g4->data)->font);
    // [DR-1.0.1 #82] Review cycle 4, note 2: the list is the last record, so its 28-byte size shows
    // here: a shorter read leaves a byte for the peek and appends a fifth, bare control.
    EXPECT_TRUE(g4->next == NULL);
}

UTEST(btn, BTL_4_id_low_byte_FF_second)
{
    ASSERT_TRUE(start("btl4"));
    b_reset();
    b_slider_control(11);
    b_slider_control(0x01FF);
    ASSERT_TRUE(write_named("X.BTN", fb, fb_n));
    GADGET *g = btn_load("x");
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(11, (int)g->id);
    EXPECT_TRUE(g->next == NULL);
}

UTEST(btn, BTL_5_id_low_byte_05_second)
{
    ASSERT_TRUE(start("btl5"));
    b_reset();
    b_slider_control(11);
    b_slider_control(0xFF05);
    ASSERT_TRUE(write_named("X.BTN", fb, fb_n));
    GADGET *g = btn_load("x");
    ASSERT_TRUE(g != NULL && g->next != NULL);
    EXPECT_EQ(-251, (int)g->next->id);
    EXPECT_TRUE(g->next->next == NULL);
}

UTEST(btn, BTL_6_empty_file)
{
    ASSERT_TRUE(start("btl6"));
    ASSERT_TRUE(write_named("X.BTN", fb, 0));
    size_t live = mem_test_live();
    GADGET *g = btn_load("x");
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(live + 1, mem_test_live());
    EXPECT_EQ(0, (int)g->id);
    EXPECT_EQ(0, (int)g->type);
    EXPECT_TRUE(g->next == NULL && g->data == NULL);
}

UTEST(btn, BTL_7_missing_non_manifest)
{
    ASSERT_TRUE(start("btl7"));
    GADGET *g = btn_load("nosuch");
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(0, (int)g->type);
    EXPECT_TRUE(g->next == NULL);
}

UTEST(btn, BTL_8_long_name)
{
    ASSERT_TRUE(start("btl8"));
    char name[310];
    memset(name, 'n', 300);
    name[300] = '\0';
    GADGET *g = btn_load(name);
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(0, (int)g->type);
}

UTEST(btn, BTL_9_extension_always_added)
{
    ASSERT_TRUE(start("btl9"));
    b_reset();
    b_slider_control(11);
    ASSERT_TRUE(write_named("X.BTN", fb, fb_n));
    GADGET *g = btn_load("x.btn");
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(0, (int)g->id); // x.btn.btn does not exist
}

UTEST(btn, BTL_10_control_then_5_bytes)
{
    ASSERT_TRUE(start("btl10"));
    b_reset();
    b_slider_control(11);
    b8(0x21);
    b8(0x22);
    b8(0x23);
    b8(0x24);
    b8(0x25);
    ASSERT_TRUE(write_named("X.BTN", fb, fb_n));
    GADGET *g = btn_load("x");
    ASSERT_TRUE(g != NULL && g->next != NULL);
    GADGET *b = g->next;
    EXPECT_EQ(0x2221, (int)b->id);
    EXPECT_EQ(0x2423, (int)b->type);
    EXPECT_EQ(0x0025, (int)b->x); // the 5th byte, the rest zero
    EXPECT_EQ(0, (int)b->y);
    EXPECT_TRUE(b->data == NULL && b->next == NULL);
}

UTEST(btn, BTL_11_name_unchanged)
{
    ASSERT_TRUE(start("btl11"));
    char name[] = "nosuch";
    btn_load(name);
    EXPECT_STREQ("nosuch", name);
}

// ------------------------------------------------------------------------------------ the dumps

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP(                                                                            \
                "SJPORT_GAME_DIR is not set: the gui_dump cases need the pictures' oracle");       \
        }                                                                                          \
    } while (0)

// A dump file, NUL-terminated.
static char *dump_text(const char *rel)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", FMT_PICTURES_OUT, rel);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    if (data == NULL) {
        return NULL;
    }
    char *text = malloc(size + 1);
    if (text == NULL) {
        exit(98);
    }
    memcpy(text, data, size);
    text[size] = '\0';
    host_free(data);
    return text;
}

// btn.to_json's keys come in a fixed order: each key is searched from the cursor.
static bool json_key(const char **cur, const char *key)
{
    char pat[40];
    snprintf(pat, sizeof pat, "\"%s\":", key);
    const char *at = strstr(*cur, pat);
    if (at == NULL) {
        return false;
    }
    *cur = at + strlen(pat);
    return true;
}

static bool json_int(const char **cur, const char *key, int *out)
{
    return json_key(cur, key) && sscanf(*cur, " %d", out) == 1;
}

// Strings decode \\, \" and \u00XX to one byte.
static bool json_str(const char **cur, const char *key, char *out, size_t size)
{
    if (!json_key(cur, key)) {
        return false;
    }
    const char *p = *cur;
    while (*p == ' ') {
        p++;
    }
    if (*p != '"') {
        return false;
    }
    p++;
    size_t n = 0;
    while (*p != '"' && *p != '\0') {
        char c = *p++;
        if (c == '\\') {
            char e = *p++;
            if (e == 'u') {
                unsigned v = 0;
                if (sscanf(p, "%4x", &v) != 1) {
                    return false;
                }
                p += 4;
                c = (char)v;
            } else {
                c = e;
            }
        }
        if (n + 1 >= size) {
            return false;
        }
        out[n++] = c;
    }
    if (*p != '"') {
        return false;
    }
    out[n] = '\0';
    *cur = p + 1;
    return true;
}

// The names (without .json) of the dump folder's files.
static char dump_names[128][32];
static int dump_names_n;

static bool list_visit(const char *name, HostPathKind kind, void *ctx)
{
    (void)ctx;
    size_t len = strlen(name);
    if (kind == HOST_PATH_FILE && len > 5 && strcmp(name + len - 5, ".json") == 0 &&
        dump_names_n < 128 && len - 5 < sizeof dump_names[0]) {
        memcpy(dump_names[dump_names_n], name, len - 5);
        dump_names[dump_names_n][len - 5] = '\0';
        dump_names_n++;
    }
    return true;
}

static bool dumps_list(void)
{
    char dir[900];
    snprintf(dir, sizeof dir, "%s/btn", FMT_PICTURES_OUT);
    dump_names_n = 0;
    return host_list_folder(dir, list_visit, NULL);
}

// Every control of one file's chain against its JSON text: one mismatch is enough.
static bool chain_matches(const GADGET *g, const char *json, char *why, size_t why_size)
{
    const char *cur = json;
    for (; g != NULL; g = g->next) {
        int v[9];
        static const char *const words[9] = {"id", "type",  "x",     "y",    "w",
                                             "h",  "color", "flags", "state"};
        for (int i = 0; i < 9; i++) {
            if (!json_int(&cur, words[i], &v[i])) {
                snprintf(why, why_size, "no key %s", words[i]);
                return false;
            }
        }
        int nav[4], hotkey, group, color, hot, font;
        char label[300];
        if (!json_int(&cur, "nav_up", &nav[0]) || !json_int(&cur, "nav_down", &nav[1]) ||
            !json_int(&cur, "nav_left", &nav[2]) || !json_int(&cur, "nav_right", &nav[3]) ||
            !json_int(&cur, "hotkey", &hotkey) || !json_int(&cur, "group", &group) ||
            !json_int(&cur, "color", &color) || !json_int(&cur, "hot_color", &hot) ||
            !json_int(&cur, "font", &font) || !json_str(&cur, "label", label, sizeof label)) {
            snprintf(why, why_size, "button keys of id %d", v[0]);
            return false;
        }
        unsigned extra = label[0] == '~' ? 0x20u : label[0] == '`' ? 0x40u : 0u;
        const GUI_BUTTON *rec = g->data;
        if (g->id != v[0] || g->type != v[1] || g->x != v[2] || g->y != v[3] || g->w != v[4] ||
            g->h != v[5] || g->color != v[6] || g->flags != (uint16_t)(v[7] | (int)extra) ||
            g->state != (uint16_t)v[8] || rec == NULL || rec->nav_up != nav[0] ||
            rec->nav_down != nav[1] || rec->nav_left != nav[2] || rec->nav_right != nav[3] ||
            rec->hotkey != hotkey || rec->group != group || rec->color != color ||
            rec->hot_color != hot || rec->font != font || rec->label == NULL) {
            snprintf(why, why_size, "fields of id %d", v[0]);
            return false;
        }
        if (extra == 0 && strcmp((const char *)rec->label, label) != 0) {
            snprintf(why, why_size, "label of id %d", v[0]);
            return false;
        }
        if (extra == 0x40u) {
            const MDA_ANIM *a = rec->label;
            int width = a->data[4] | (a->data[5] << 8);
            int height = a->data[6] | (a->data[7] << 8);
            int want_x = v[2] + (v[4] >> 1) - (width >> 1);
            int want_y = v[3] + (v[5] >> 1) - (height >> 1);
            if (a->x != want_x || a->y != want_y) {
                snprintf(why, why_size, "animation of id %d", v[0]);
                return false;
            }
        }
    }
    return true;
}

// JSON controls of one file.
static int json_controls(const char *json)
{
    int n = 0;
    const char *cur = json;
    int id;
    while (json_int(&cur, "id", &id)) {
        n++;
    }
    return n;
}

static const char *game_setup(void)
{
    const char *dir = game_dir();
    if (dir != NULL && !content_set_installation(dir)) {
        return NULL;
    }
    return dir;
}

UTEST(gui_dump, DMP_1_every_file_listed)
{
    DUMP_NEEDED();
    ASSERT_TRUE(start(NULL));
    ASSERT_TRUE(dumps_list());
    EXPECT_EQ(97, dump_names_n);
    int controls = 0;
    int empty = 0;
    for (int i = 0; i < dump_names_n; i++) {
        char rel[64];
        snprintf(rel, sizeof rel, "btn/%s.json", dump_names[i]);
        char *text = dump_text(rel);
        ASSERT_TRUE(text != NULL);
        int n = json_controls(text);
        controls += n;
        if (n == 0) {
            empty++;
            EXPECT_TRUE(strcmp(dump_names[i], "GETSPELL") == 0 ||
                        strcmp(dump_names[i], "OTARGET") == 0);
        }
        free(text);
    }
    EXPECT_EQ(479, controls);
    EXPECT_EQ(2, empty);
}

UTEST(gui_dump, DMP_2_every_chain_against_json)
{
    DUMP_NEEDED();
    ASSERT_TRUE(start(NULL));
    ASSERT_TRUE(game_setup() != NULL);
    ASSERT_TRUE(dumps_list());
    ASSERT_EQ(97, dump_names_n);
    for (int i = 0; i < dump_names_n; i++) {
        char rel[64];
        snprintf(rel, sizeof rel, "btn/%s.json", dump_names[i]);
        char *text = dump_text(rel);
        ASSERT_TRUE(text != NULL);
        int n = json_controls(text);
        mem_reset();
        GADGET *g = btn_load(dump_names[i]);
        EXPECT_TRUE(g != NULL); // btn_load never returns NULL
        int chain = 0;
        for (const GADGET *c = g; c != NULL; c = c->next) {
            chain++;
        }
        char why[80] = "";
        if (n == 0) {
            EXPECT_EQ(1, chain);
            EXPECT_EQ(0, (int)g->type);
        } else {
            EXPECT_EQ(n, chain);
            bool ok = chain_matches(g, text, why, sizeof why);
            if (!ok) {
                fprintf(stderr, "%s: %s\n", dump_names[i], why);
            }
            EXPECT_TRUE(ok);
        }
        free(text);
    }
}

UTEST(gui_dump, DMP_3_play_spot_values)
{
    DUMP_NEEDED();
    ASSERT_TRUE(start(NULL));
    ASSERT_TRUE(game_setup() != NULL);
    GADGET *g = btn_load("play");
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(20, (int)g->id);
    EXPECT_EQ(90, (int)g->x);
    EXPECT_EQ(130, (int)g->y);
    EXPECT_EQ(150, (int)g->w);
    EXPECT_EQ(10, (int)g->h);
    EXPECT_EQ(0x34, (int)g->color);
    EXPECT_EQ(0x0B, (int)g->flags);
    EXPECT_EQ(7, (int)g->state);
    const GUI_BUTTON *rec = g->data;
    ASSERT_TRUE(rec != NULL);
    EXPECT_EQ(100, (int)rec->group);
    EXPECT_EQ('P', (int)rec->hotkey);
    EXPECT_EQ(0x6F, (int)rec->color);
    EXPECT_EQ(0x77, (int)rec->hot_color);
    EXPECT_EQ(1, (int)rec->font);
    EXPECT_STREQ("^PLAY GAME", (const char *)rec->label);
}

UTEST(gui_dump, DMP_4_no_block_left)
{
    DUMP_NEEDED();
    ASSERT_TRUE(start(NULL));
    ASSERT_TRUE(game_setup() != NULL);
    ASSERT_TRUE(dumps_list());
    ASSERT_EQ(97, dump_names_n);
    for (int i = 0; i < dump_names_n; i++) {
        mem_reset();
        size_t live = mem_test_live();
        GADGET *g = btn_load(dump_names[i]);
        ASSERT_TRUE(g != NULL);
        gui_controls_free(g);
        EXPECT_EQ(live, mem_test_live());
    }
}

UTEST(gui_dump, DMP_5_missing_dump_fails)
{
    DUMP_NEEDED();
    char *text = dump_text("btn/NO_SUCH_FILE.json");
    EXPECT_TRUE(text == NULL);
    free(text);
}

UTEST_MAIN();

#endif
// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
