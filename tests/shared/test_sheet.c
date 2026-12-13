// [DR-1.0.1 #99] shared.sheet (TA-1.0.1.4 §4.5, §8, AD-8, AD-9 (f), (i); GD-1.0.1 PD-23, PD-62,
// PD-64, AC-30, AC-31; coding plan CP_99 §4, D-7): game/shared's char_sheet_draw, spell_names_load,
// spell_names_free and crew_select.
//
// Four suites. sheet always runs. Each case starts from the program image of every module it
// touches, a scratch installation (SCRATCH/<case>/game) of synthetic test data (GUIUP.MSH,
// GUIDOWN.MSH, MUSPELLS.DAT "MAGE00"-"MAGE68", CLSPELLS.DAT "CLER00"-"CLER36": not game data,
// REQ-1.0.1 NFR-7), identity fonts (every glyph's rows are its character's code) and a 320 x 200
// target filled with the pattern P, in virtual time with an observer that pushes host events and
// takes snapshots. Pictures are checked against REF, a second 320 x 200 buffer filled with P on
// which the case replays its own literal call script (fills, frames, titles, text_draw_shadowed,
// gui_draw_bar and a control chain the test builds) with the offsets, colours and texts of the
// disassembly (SJ_decomp work/xmatch/disasm_sj.txt 0x39d92-0x3b33b, CP_99 C-2, D-2-D-5), never
// values taken from the code under test; GD-1.0.1 PD-62's rows are checked by a glyph model.
// sheet_sandbox reads SJPORT_GAME_DIR's spell lists and skips without it; sheet_trace exists only
// under SJPORT_TRACE. Every case asserts the hand-off store empty first and clears it last.
//
// Built a second time with SHARED_SHEET_EXITS as test_shared_sheet_exits, whose sheet_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.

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
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"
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

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))
#define MS 1000000ULL
// The plan's event steps: 100 ms apart, far more than a pass of crew_select takes.
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

enum { W = 320, H = 200, SCREEN = W * H, SAVE = 24000, N_UPDATE = 50 };

// Set-1 make codes of the keys the rows type.
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_D = 0x20,
    K_O = 0x18,
    K_Q = 0x10,
    K_X = 0x2D,
    K_HOME = 0x47,
    K_UP = 0x48,
    K_END = 0x4F,
    K_DOWN = 0x50
};

// ------------------------------------------------------------------------------------- fixtures

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char save[PATH_LEN];
    int exports;
} Fixture;

static Fixture fx;

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

// A list file of the plan: line i is <stem><i, two digits> CR LF, or over[i] as given when i <
// n_over and over[i] is not NULL; then the installation indexed again.
static bool spell_file(const char *name, const char *stem, int lines, const char *const *over,
                       int n_over)
{
    static char text[8192];
    size_t n = 0;
    for (int i = 0; i < lines; i++) {
        int k = i < n_over && over[i] != NULL
                    ? snprintf(text + n, sizeof text - n, "%s", over[i])
                    : snprintf(text + n, sizeof text - n, "%s%02d\r\n", stem, i);
        if (k < 0 || (size_t)k >= sizeof text - n) {
            return false;
        }
        n += (size_t)k;
    }
    return put(fx.game, name, text, n) && content_set_installation(fx.game);
}

// An MSH image of the plan: w x h, unpacked, pixels first, first + 1, ...
static bool msh_file(const char *name, uint8_t w, uint8_t h, uint8_t first)
{
    uint8_t b[9 + 16];
    memset(b, 0, sizeof b);
    b[4] = w;
    b[6] = h;
    for (int i = 0; i < w * h; i++) {
        b[9 + i] = (uint8_t)(first + i);
    }
    return put(fx.game, name, b, (size_t)9 + (size_t)w * h);
}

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
    return true;
}

// The case's folders rebuilt from nothing with the plan's test data, made the installation and
// the save folder.
static bool setup(const char *leaf)
{
    if (!start()) {
        return false;
    }
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    snprintf(fx.game, sizeof fx.game, "%s/game", fx.root);
    snprintf(fx.save, sizeof fx.save, "%s/save", fx.root);
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.game) || !host_make_dirs(fx.save)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.save};
    files_set_places(&places);
    return msh_file("GUIUP.MSH", 3, 2, 0x61) && msh_file("GUIDOWN.MSH", 3, 2, 0x71) &&
           spell_file("MUSPELLS.DAT", "MAGE", 69, NULL, 0) &&
           spell_file("CLSPELLS.DAT", "CLER", 37, NULL, 0);
}

#ifdef SHARED_SHEET_EXITS

// ---------------------------------------------------------------------------- the exits build

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the call returned.
static void exit_load(void)
{
    spell_names_load();
    exit(99);
}

static void exit_mage_line(const char *line)
{
    const char *over[5] = {NULL, NULL, NULL, NULL, line};
    if (!spell_file("MUSPELLS.DAT", "MAGE", 69, over, 5)) {
        exit(98);
    }
    exit_load();
}

// X-1-X-4: AD-9 (f), a block without a CR.
UTEST(sheet_exit, X_1_mage_lf_only)
{
    ASSERT_TRUE(setup("x1"));
    exit_mage_line("MAGE04\n");
}

UTEST(sheet_exit, X_2_mage_34_chars)
{
    ASSERT_TRUE(setup("x2"));
    exit_mage_line("ABCDEFGHIJKLMNOPQRSTUVWXYZ01234567\r\n");
}

UTEST(sheet_exit, X_3_last_line_without_crlf)
{
    ASSERT_TRUE(setup("x3"));
    const char *over[69] = {NULL};
    over[68] = "MAGE68";
    ASSERT_TRUE(spell_file("MUSPELLS.DAT", "MAGE", 69, over, 69));
    exit_load();
}

UTEST(sheet_exit, X_4_cleric_last_lf_only)
{
    ASSERT_TRUE(setup("x4"));
    const char *over[37] = {NULL};
    over[36] = "CLER36\n";
    ASSERT_TRUE(spell_file("CLSPELLS.DAT", "CLER", 37, over, 37));
    exit_load();
}

// X-5: 33 characters: the 34-byte read ends at the CR, the LF reads as an empty line, the end.
UTEST(sheet_exit, X_5_mage_33_chars)
{
    ASSERT_TRUE(setup("x5"));
    exit_mage_line("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456\r\n");
}

UTEST(sheet_exit, X_6_mage_68_lines)
{
    ASSERT_TRUE(setup("x6"));
    ASSERT_TRUE(spell_file("MUSPELLS.DAT", "MAGE", 68, NULL, 0));
    exit_load();
}

UTEST(sheet_exit, X_7_cleric_36_lines)
{
    ASSERT_TRUE(setup("x7"));
    ASSERT_TRUE(spell_file("CLSPELLS.DAT", "CLER", 36, NULL, 0));
    exit_load();
}

// X-8, X-9: the first mage block, the first cleric block (the 70th allocation).
UTEST(sheet_exit, X_8_mage_alloc)
{
    ASSERT_TRUE(setup("x8"));
    mem_test_fail_alloc(1);
    exit_load();
}

UTEST(sheet_exit, X_9_cleric_alloc)
{
    ASSERT_TRUE(setup("x9"));
    mem_test_fail_alloc(70);
    exit_load();
}

// X-10, X-11: a required manifest name missing: C2's FATAL_FILE before the original's check.
static void exit_missing(const char *name)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", fx.game, name);
    if (!host_remove_tree(path) || !content_set_installation(fx.game)) {
        exit(98);
    }
    exit_load();
}

UTEST(sheet_exit, X_10_no_muspells)
{
    ASSERT_TRUE(setup("x10"));
    exit_missing("MUSPELLS.DAT");
}

UTEST(sheet_exit, X_11_no_clspells)
{
    ASSERT_TRUE(setup("x11"));
    exit_missing("CLSPELLS.DAT");
}

// X-12, X-13: the first and the tenth row's block.
static void exit_crew_alloc(int n)
{
    mem_test_fail_alloc(n);
    (void)crew_select(g_party.crew, "CREW", 0);
    exit(99);
}

UTEST(sheet_exit, X_12_row_1_alloc)
{
    ASSERT_TRUE(setup("x12"));
    exit_crew_alloc(1);
}

UTEST(sheet_exit, X_13_row_10_alloc)
{
    ASSERT_TRUE(setup("x13"));
    exit_crew_alloc(10);
}

// X-14-X-16: AD-9 (i).
static void exit_sheet(uint8_t race, bool full_name)
{
    static CHARACTER c;
    static ITEM items[16];
    memset(&c, 0, sizeof c);
    c.id = 2;
    c.race = race;
    memcpy(c.name, "NAME", 5);
    if (full_name) {
        memset(c.name, 'A', sizeof c.name);
    }
    char_sheet_draw(86, 50, &c, 0x20, items);
    exit(99);
}

UTEST(sheet_exit, X_14_race_6)
{
    ASSERT_TRUE(setup("x14"));
    exit_sheet(6, false);
}

UTEST(sheet_exit, X_15_race_255)
{
    ASSERT_TRUE(setup("x15"));
    exit_sheet(255, false);
}

UTEST(sheet_exit, X_16_name_without_nul)
{
    ASSERT_TRUE(setup("x16"));
    exit_sheet(0, true);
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
#define CASE_END() EXPECT_TRUE(handoff_clear())

// ------------------------------------------------------------------------------- the spell names

// The 106 blocks hold the lines given, the rest the fixture's.
static bool names_are(int mage_from, int cleric_from)
{
    char want[16];
    for (int i = mage_from; i < 69; i++) {
        snprintf(want, sizeof want, "MAGE%02d", i);
        if (g_mage_spell_names[i] == NULL || strcmp(g_mage_spell_names[i], want) != 0) {
            fprintf(stderr, "mage name %d is not %s\n", i, want);
            return false;
        }
    }
    for (int i = cleric_from; i < 37; i++) {
        snprintf(want, sizeof want, "CLER%02d", i);
        if (g_cleric_spell_names[i] == NULL || strcmp(g_cleric_spell_names[i], want) != 0) {
            fprintf(stderr, "cleric name %d is not %s\n", i, want);
            return false;
        }
    }
    return true;
}

// SPN-1: a 70th and a 38th line are not read; 106 blocks.
UTEST(sheet, SPN_1_lists)
{
    CASE_BEGIN("spn1");
    ASSERT_TRUE(spell_file("MUSPELLS.DAT", "MAGE", 70, NULL, 0));
    ASSERT_TRUE(spell_file("CLSPELLS.DAT", "CLER", 38, NULL, 0));
    size_t live = mem_test_live();
    spell_names_load();
    ASSERT_TRUE(g_mage_spell_names[68] != NULL);
    ASSERT_TRUE(g_cleric_spell_names[36] != NULL);
    EXPECT_TRUE(names_are(0, 0));
    EXPECT_STREQ("MAGE68", g_mage_spell_names[68]);
    EXPECT_STREQ("CLER00", g_cleric_spell_names[0]); // not the extra mage line
    EXPECT_STREQ("CLER36", g_cleric_spell_names[36]);
    EXPECT_EQ(N(live + 106), N(mem_test_live()));
    CASE_END();
}

// SPN-2: a CR at index 0; 20 and 32 characters (the 32's CR the 34-byte read's 33rd byte).
UTEST(sheet, SPN_2_cr_scan)
{
    CASE_BEGIN("spn2");
    static const char *const over[3] = {"\r\n", "ABCDEFGHIJKLMNOPQRST\r\n",
                                        "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345\r\n"};
    ASSERT_TRUE(spell_file("MUSPELLS.DAT", "MAGE", 69, over, 3));
    spell_names_load();
    ASSERT_TRUE(g_mage_spell_names[0] != NULL);
    EXPECT_STREQ("", g_mage_spell_names[0]);
    EXPECT_STREQ("ABCDEFGHIJKLMNOPQRST", g_mage_spell_names[1]);
    EXPECT_STREQ("ABCDEFGHIJKLMNOPQRSTUVWXYZ012345", g_mage_spell_names[2]);
    EXPECT_TRUE(names_are(3, 0));
    CASE_END();
}

// SPN-3: the scan starts at the string's end, so the last CR is cut.
UTEST(sheet, SPN_3_last_cr)
{
    CASE_BEGIN("spn3");
    static const char *const over[1] = {"AB\rCD\r\n"};
    ASSERT_TRUE(spell_file("MUSPELLS.DAT", "MAGE", 69, over, 1));
    spell_names_load();
    ASSERT_TRUE(g_mage_spell_names[0] != NULL);
    EXPECT_STREQ("AB\rCD", g_mage_spell_names[0]);
    EXPECT_TRUE(names_are(1, 0));
    CASE_END();
}

// SPF-1: every block freed each time, the last of each list included; NULL pointers after
// shared_reset free nothing.
UTEST(sheet, SPF_1_free)
{
    CASE_BEGIN("spf1");
    size_t live = mem_test_live();
    spell_names_load();
    ASSERT_EQ(N(live + 106), N(mem_test_live()));
    char *last_mage = g_mage_spell_names[68];
    char *last_cleric = g_cleric_spell_names[36];
    spell_names_free();
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(g_mage_spell_names[68] == last_mage); // the pointers kept, as the original
    EXPECT_TRUE(g_cleric_spell_names[36] == last_cleric);
    shared_reset();
    ASSERT_TRUE(g_mage_spell_names[0] == NULL);
    spell_names_free();
    EXPECT_EQ(N(live), N(mem_test_live()));
    spell_names_load();
    spell_names_free();
    spell_names_load();
    EXPECT_EQ(N(live + 106), N(mem_test_live()));
    spell_names_free();
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// --------------------------------------------------------------------------- fonts and targets

// Identity fonts (gui.controls): every glyph's rows are its character's code, MSB the left column.
static FONT *font_make(uint8_t height, uint8_t advance)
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
    return (FONT *)b;
}

// tiny, normal (5 px, so a 30-character row stays in the list), large; idt the caller's font
// (the title's and the sheet's), thin another one.
static FONT *f_tiny, *f_normal, *f_large, *f_caller, *f_thin;

static void fonts_once(void)
{
    if (f_tiny == NULL) {
        f_tiny = font_make(5, 9);
        f_normal = font_make(6, 5);
        f_large = font_make(7, 9);
        f_caller = font_make(6, 4);
        f_thin = font_make(6, 1);
    }
}

// The pattern P.
static uint8_t pat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

static DRAWBUF *tgt, *ref;

static DRAWBUF *buffer_p(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *b = drawbuf_create(W, H, 0, N_UPDATE, 0, 0, &pos, &margin);
    if (b == NULL) {
        exit(98);
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = pat(x, y);
        }
    }
    return b;
}

static void updates_clear(void)
{
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
}

// The screen of D-7: REF, then the target (current), the GUI colours, a present mouse hidden once.
static void screen(void)
{
    fonts_once();
    ref = buffer_p();
    tgt = buffer_p();
    drawbuf_select(tgt);
    g_font = f_caller;
    g_font_tiny = f_tiny;
    g_font_normal = f_normal;
    g_font_large = f_large;
    g_gui_color_light = 0x11;
    g_gui_color_face = 0x22;
    g_gui_color_dark = 0x33;
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    g_mouse_x = 300;
    g_mouse_y = 190;
    updates_clear();
}

static bool is_p(const uint8_t *bits)
{
    for (int i = 0; i < SCREEN; i++) {
        if (bits[i] != pat(i % W, i / W)) {
            fprintf(stderr, "(%d, %d) is %02X, not P\n", i % W, i / W, bits[i]);
            return false;
        }
    }
    return true;
}

// bits against REF, the first difference on stderr.
static bool same_as_ref(const uint8_t *bits)
{
    for (int i = 0; i < SCREEN; i++) {
        if (bits[i] != ref->bits[i]) {
            fprintf(stderr, "first difference at (%d, %d): %02X, REF %02X\n", i % W, i / W, bits[i],
                    ref->bits[i]);
            return false;
        }
    }
    return true;
}

// The target's pending update rectangles: their count, and whether one is r.
static int pending(const RECT *r, bool *found)
{
    int n = 0;
    *found = false;
    for (int i = 0; i < tgt->n_update; i++) {
        if (tgt->update[i].flag != 0) {
            n++;
            const RECT *u = &tgt->update[i].r;
            if (u->x1 == r->x1 && u->y1 == r->y1 && u->x2 == r->x2 && u->y2 == r->y2) {
                *found = true;
            }
        }
    }
    return n;
}

// ---------------------------------------------------------------------------- char_sheet_draw

// The texts of one sheet (REF): the values as the original's formats print them.
typedef struct SheetRef {
    int16_t x, y, label;
    const char *name;
    bool captain;
    const char *position, *prestige, *gender, *race, *algn, *cls, *xp;
    bool bar;
    int16_t bar_color, bar_fill;
    const char *hp, *hp_max;
    const char *str, *dex, *con, *intl, *wis, *cha, *ac, *weapon, *thac0, *cond;
} SheetRef;

// One shadowed text of REF at (x + dx, y + row).
static void r_text(const SheetRef *s, int dx, int row, int16_t color, const char *text)
{
    text_draw_shadowed((int16_t)(s->x + dx), (int16_t)(s->y + row), color, text);
}

// REF's script of the sheet (0x39d92-0x3a513): the fill and title, then each row's label at
// x + 5 and its values in colour 15 at the disassembly's offsets.
static void ref_sheet(const SheetRef *s)
{
    drawbuf_select(ref);
    RECT r = {(int16_t)(s->x + 2), (int16_t)(s->y + 2), (int16_t)(s->x + 135),
              (int16_t)(s->y + 100)};
    gfx_set_color(0x22);
    gfx_fill_rect(&r);
    gui_draw_title(132, s->x, (int16_t)(s->y + 4), s->name);
    int row = s->captain ? 11 : 14;
    r_text(s, 5, row, s->label, "POSITION:");
    r_text(s, 49, row, 15, s->position);
    if (s->captain) {
        row += 7;
        r_text(s, 5, row, s->label, "PRESTIGE:");
        r_text(s, 49, row, 15, s->prestige);
    }
    row += 7;
    r_text(s, 5, row, s->label, "GENDER:");
    r_text(s, 40, row, 15, s->gender);
    row += 7;
    r_text(s, 5, row, s->label, "RACE:");
    r_text(s, 31, row, 15, s->race);
    r_text(s, 90, row, s->label, "ALGN:");
    r_text(s, 116, row, 15, s->algn);
    row += 7;
    r_text(s, 5, row, s->label, "CLASS:");
    r_text(s, 36, row, 15, s->cls);
    row += 7;
    r_text(s, 5, row, s->label, "EXPERIENCE:");
    r_text(s, 55, row, 15, s->xp);
    row += 7;
    r_text(s, 5, row, s->label, "HIT POINTS:");
    if (!s->bar) {
        r_text(s, 70, row, s->label, "/");
        r_text(s, 59, row, 15, s->hp);
        r_text(s, 82, row, 15, s->hp_max);
    } else {
        gui_draw_bar((int16_t)(s->x + 54), (int16_t)(s->y + row), s->bar_color, 80, s->bar_fill);
    }
    row += 7;
    r_text(s, 5, row, s->label, "STR:");
    r_text(s, 26, row, 15, s->str);
    r_text(s, 65, row, s->label, "DEX:");
    r_text(s, 85, row, 15, s->dex);
    r_text(s, 102, row, s->label, "CON:");
    r_text(s, 124, row, 15, s->con);
    row += 7;
    r_text(s, 5, row, s->label, "INT:");
    r_text(s, 26, row, 15, s->intl);
    r_text(s, 65, row, s->label, "WIS:");
    r_text(s, 85, row, 15, s->wis);
    r_text(s, 102, row, s->label, "CHA:");
    r_text(s, 124, row, 15, s->cha);
    row += 7;
    r_text(s, 5, row, s->label, "ARMOR CLASS:");
    r_text(s, 67, row, 15, s->ac);
    row += 7;
    r_text(s, 5, row, s->label, "WEAPON:");
    r_text(s, 42, row, 15, s->weapon);
    row += 7;
    r_text(s, 5, row, s->label, "THACO:");
    r_text(s, 36, row, 15, s->thac0);
    row += 7;
    r_text(s, 5, row, s->label, "CONDITION:");
    r_text(s, 54, row, 15, s->cond);
    drawbuf_select(tgt);
}

static CHARACTER sheet_ch;
static ITEM sheet_items[16];

// An item of the WEAPON loop.
static void item_set(int i, int16_t id, uint8_t type, uint16_t flags, const char *name,
                     const char *generic)
{
    ITEM *it = &sheet_items[i];
    memset(it, 0, sizeof *it);
    it->id = id;
    it->type = type;
    it->flags = flags;
    snprintf(it->name, sizeof it->name, "%s", name);
    snprintf(it->generic_name, sizeof it->generic_name, "%s", generic);
}

// CSD-1's captain: position byte 1, prestige 0, male human, align 9, fighter 5, xp 16000, hp 30
// of 35, STR 18:57, INT-DEX 10-14, AC bonus 4, item #2 readied and identified, THAC0 16.
static void captain_set(void)
{
    memset(&sheet_ch, 0, sizeof sheet_ch);
    memset(sheet_items, 0, sizeof sheet_items);
    static const uint8_t positions[6] = {1, 2, 3, 4, 5, 6};
    memcpy(g_party.crew_positions, positions, sizeof positions);
    sheet_ch.id = 1;
    snprintf(sheet_ch.name, sizeof sheet_ch.name, "%s", "JOHN");
    sheet_ch.prestige = 0;
    sheet_ch.gender = 0;
    sheet_ch.race = 0;
    sheet_ch.alignment = 9;
    sheet_ch.class_bits = 0x04;
    sheet_ch.level = 5;
    sheet_ch.xp = 16000;
    sheet_ch.hp = 30;
    sheet_ch.hp_max = 35;
    static const uint8_t ab[6] = {18, 10, 11, 12, 13, 14};
    memcpy(sheet_ch.abilities, ab, sizeof ab);
    sheet_ch.exc_str[0] = 57;
    sheet_ch.ac_bonus = 4;
    sheet_ch.thac0 = 16;
    item_set(2, 5, 0x0A, 0x41, "LONG SWORD +1", "LONG SWORD");
}

static const SheetRef CAPTAIN_REF = {86,
                                     50,
                                     0xB0,
                                     "JOHN",
                                     true,
                                     "CAPTAIN         ",
                                     "AN UNKNOWN",
                                     "MALE",
                                     "HUMAN",
                                     "LG",
                                     "LEVEL 5 FIGHTER",
                                     "16000",
                                     false,
                                     0,
                                     0,
                                     "30",
                                     "35",
                                     "18:57",
                                     "14",
                                     "12",
                                     "10",
                                     "11",
                                     "13",
                                     "6",
                                     "LONG SWORD +1",
                                     "16",
                                     "OK"};

// CSD-2's member: the captain's record with id 2 at (176, 23), labels 20h.
static SheetRef member_ref(void)
{
    SheetRef s = CAPTAIN_REF;
    s.x = 176;
    s.y = 23;
    s.label = 0x20;
    s.captain = false;
    s.position = "1ST MATE        ";
    return s;
}

static void member_set(void)
{
    captain_set();
    sheet_ch.id = 2;
}

#define SHEET_CASE(leaf)                                                                           \
    do {                                                                                           \
        CASE_BEGIN(leaf);                                                                          \
        screen();                                                                                  \
    } while (0)

// The sheet of sheet_ch at s's place against REF's script of s, on a fresh P in both.
static bool sheet_matches(const SheetRef *s)
{
    for (int i = 0; i < SCREEN; i++) {
        tgt->bits[i] = ref->bits[i] = pat(i % W, i / W);
    }
    char_sheet_draw(s->x, s->y, &sheet_ch, s->label, sheet_items);
    ref_sheet(s);
    return same_as_ref(tgt->bits);
}

UTEST(sheet, CSD_1_captain)
{
    SHEET_CASE("csd1");
    captain_set();
    size_t live = mem_test_live();
    EXPECT_TRUE(sheet_matches(&CAPTAIN_REF));
    RECT want = {88, 52, 221, 150};
    bool found = false;
    EXPECT_EQ(1, pending(&want, &found));
    EXPECT_TRUE(found);
    EXPECT_EQ(1, N(g_mouse_hide_count));
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// CSD-2: a member's rows start at 14, without PRESTIGE; ids 0 and 257 (a 16-bit compare) too.
UTEST(sheet, CSD_2_layout)
{
    SHEET_CASE("csd2");
    member_set();
    SheetRef s = member_ref();
    EXPECT_TRUE(sheet_matches(&s));
    static const int16_t ids[2] = {0, 257};
    for (size_t i = 0; i < COUNT(ids); i++) {
        sheet_ch.id = ids[i];
        s.position = "CREW";
        EXPECT_TRUE(sheet_matches(&s));
    }
    CASE_END();
}

// CSD-3: each value's text, one field changed at a time from CSD-2's member.
UTEST(sheet, CSD_3_values)
{
    SHEET_CASE("csd3");
    static const char *const races[6] = {"HUMAN", "HALFLING", "HALF ELF", "GNOME", "ELF", "DWARF"};
    for (int k = 0; k < 22; k++) {
        member_set();
        SheetRef s = member_ref();
        switch (k) {
        case 0:
            sheet_ch.gender = 1;
            s.gender = "FEMALE";
            break;
        case 1:
            sheet_ch.gender = 255;
            s.gender = "FEMALE";
            break;
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
            sheet_ch.race = (uint8_t)(k - 1);
            s.race = races[k - 1];
            break;
        case 7:
            sheet_ch.alignment = 0x12;
            s.algn = "TN";
            break;
        case 8:
            sheet_ch.class_bits = 0;
            sheet_ch.level = 0;
            s.cls = "LEVEL 0 NONE";
            break;
        case 9:
            sheet_ch.class_bits = 0x40;
            sheet_ch.level = 255;
            s.cls = "LEVEL 255 THIEF";
            break;
        case 10:
            sheet_ch.xp = -1;
            s.xp = "-1";
            break;
        case 11:
            sheet_ch.xp = INT32_MAX;
            s.xp = "2147483647";
            break;
        case 12:
            sheet_ch.hp = -10;
            sheet_ch.hp_max = 7;
            s.hp = "-10";
            s.hp_max = "7";
            s.cond = "DEAD";
            break;
        case 13:
            sheet_ch.exc_str[0] = 0;
            sheet_ch.exc_str[1] = 5;
            sheet_ch.exc_str[2] = 6;
            s.str = "18";
            break;
        case 14:
            sheet_ch.exc_str[0] = 1;
            sheet_ch.exc_str[1] = 9;
            s.str = "18:1";
            break;
        case 15:
            sheet_ch.ac_bonus = -128;
            s.ac = "138";
            break;
        case 16:
            sheet_ch.ac_bonus = -1;
            s.ac = "11";
            break;
        case 17:
            sheet_ch.ac_bonus = 127;
            s.ac = "-117";
            break;
        case 18:
            sheet_ch.thac0 = -3;
            s.thac0 = "-3";
            break;
        case 19:
            sheet_ch.thac0 = 300;
            s.thac0 = "300";
            break;
        case 20:
            sheet_ch.hp = -9;
            s.hp = "-9";
            s.cond = "UNCONSCIOUS";
            break;
        default:
            sheet_ch.race = 5; // the last of the six names
            s.race = "DWARF";
            break;
        }
        if (!sheet_matches(&s)) {
            fprintf(stderr, "CSD-3 value case %d\n", k);
            EXPECT_TRUE(false);
        }
    }
    CASE_END();
}

// CSD-4: the first item with an id, type 0Ah and flags bit 6; its name with flags bit 0, else
// its generic name; NOT READIED when none; #15 the loop's last.
UTEST(sheet, CSD_4_weapon)
{
    SHEET_CASE("csd4");
    for (int k = 0; k < 4; k++) {
        member_set();
        memset(sheet_items, 0, sizeof sheet_items);
        SheetRef s = member_ref();
        if (k == 0) {
            item_set(0, 0, 0x0A, 0x41, "ZERO ID", "ZERO");
            item_set(1, 3, 0x09, 0x41, "TYPE 9", "NINE");
            item_set(2, 4, 0x0A, 0x01, "NOT READY", "READY");
            item_set(3, 6, 0x0A, 0x41, "SWORD +1", "SWORD");
            item_set(4, 7, 0x0A, 0x40, "AXE +2", "AXE");
            s.weapon = "SWORD +1";
        } else if (k == 1) {
            item_set(15, 9, 0x0A, 0x40, "MACE +3", "MACE");
            s.weapon = "MACE";
        } else if (k == 2) {
            s.weapon = "NOT READIED";
        } else {
            item_set(3, 6, 0x0A, 0x40, "SWORD +1", "SWORD");
            s.weapon = "SWORD";
        }
        if (!sheet_matches(&s)) {
            fprintf(stderr, "CSD-4 case %d\n", k);
            EXPECT_TRUE(false);
        }
    }
    CASE_END();
}

// The bar rows: hp, maximum, then the colour and fill worked from the disassembly's 32-bit
// arithmetic (tmp/impl99c1: (hp x 80 << 12) wrapped to 32 bits, truncated division, floor shift).
typedef struct BarRow {
    int16_t hp, max, color, fill;
} BarRow;

static bool bars_match(const BarRow *rows, size_t n, uint8_t hp_bars, const char *what)
{
    bool ok = true;
    for (size_t i = 0; i < n; i++) {
        member_set();
        sheet_ch.hp = rows[i].hp;
        sheet_ch.hp_max = rows[i].max;
        g_prefs.hp_bars = hp_bars;
        SheetRef s = member_ref();
        s.bar = true;
        s.bar_color = rows[i].color;
        s.bar_fill = rows[i].fill;
        s.cond = rows[i].hp < -9 ? "DEAD" : rows[i].hp < 1 ? "UNCONSCIOUS" : "OK";
        if (!sheet_matches(&s)) {
            fprintf(stderr, "%s row %zu (%d, %d)\n", what, i, rows[i].hp, rows[i].max);
            ok = false;
        }
    }
    g_prefs.hp_bars = 0;
    return ok;
}

// CSD-5: the colour boundaries 40/41 and 20/21, the high word, the 32-bit wrap at 6553/6554, a
// quotient 80000000h / -1 that does not trap; hp_bars 255 draws a bar too.
UTEST(sheet, CSD_5_bar)
{
    SHEET_CASE("csd5");
    static const BarRow rows[] = {{41, 80, 2, 41},    {40, 80, 0x0E, 40}, {21, 80, 0x0E, 21},
                                  {20, 80, 4, 20},    {80, 80, 2, 80},    {0, 10, 4, 0},
                                  {-1, 10, 4, -8},    {5, -1, 4, -400},   {4097, 5, 2, 16},
                                  {-4097, 5, 4, -16}, {6553, 1, 2, -48},  {6554, 1, 4, 32},
                                  {-32768, -1, 4, 0}};
    EXPECT_TRUE(bars_match(rows, COUNT(rows), 1, "CSD-5"));
    EXPECT_TRUE(bars_match(rows, 1, 255, "CSD-5 hp_bars 255"));
    CASE_END();
}

// CSD-6: GD-1.0.1 PD-64, a maximum of 0: full and green while hp > 0, else empty and red.
UTEST(sheet, CSD_6_pd64)
{
    SHEET_CASE("csd6");
    static const BarRow rows[] = {{1, 0, 2, 80}, {0, 0, 4, 0}, {-5, 0, 4, 0}};
    EXPECT_TRUE(bars_match(rows, COUNT(rows), 1, "CSD-6"));
    CASE_END();
}

// --------------------------------------------------------------------------------- crew_select

// The time observer: host events pushed and snapshots taken at their times.
typedef enum { A_PUSH, A_SNAP } ActionKind;

typedef struct Action {
    uint64_t at;
    ActionKind kind;
    HostInput in;
    int snap;
    bool done;
} Action;

static Action acts[128];
static int acts_n;

typedef struct Snap {
    bool taken;
    bool save_null;
    int16_t passthrough;
    uint16_t gui_state;
    GADGET *active;
    size_t live;
    uint8_t tgt[SCREEN];
    uint8_t save[SAVE];
} Snap;

static Snap snaps[4];

static void snap_take(Snap *s)
{
    s->taken = true;
    memcpy(s->tgt, g_drawbuf_current->bits, SCREEN);
    s->save_null = g_save_buffer == NULL;
    if (!s->save_null) {
        memcpy(s->save, g_save_buffer, SAVE);
    }
    s->passthrough = kbd_set_passthrough(-1);
    s->gui_state = g_gui_state;
    s->active = g_gui_active;
    s->live = mem_test_live();
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    for (int i = 0; i < acts_n; i++) {
        Action *a = &acts[i];
        if (a->done || a->at > now) {
            continue;
        }
        if (a->kind == A_PUSH) {
            a->done = host_push_input(&a->in);
        } else {
            snap_take(&snaps[a->snap]);
            a->done = true;
        }
    }
}

static Action *act_new(uint64_t at, ActionKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Action *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = at;
    a->kind = kind;
    return a;
}

static void push(uint64_t at, HostInput in) { act_new(at, A_PUSH)->in = in; }

// A key's make and break.
static void key_ext(uint64_t at, uint8_t scan, bool extended)
{
    HostInput make = {HOST_KEY, scan, extended, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, extended, false, 0, 0, 0, 0};
    push(at, make);
    push(at, brk);
}

static void key(uint64_t at, uint8_t scan) { key_ext(at, scan, false); }
static void arrow(uint64_t at, uint8_t scan) { key_ext(at, scan, true); }

static void button(uint64_t at, uint8_t which, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, which, x, y, 0};
    push(at, in);
}

// A left click: press and release queued together, read in two passes.
static void click(uint64_t at, int16_t x, int16_t y)
{
    button(at, 0, true, x, y);
    button(at, 0, false, x, y);
}

static void move(uint64_t at, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    push(at, in);
}

static void snap(uint64_t at, int n)
{
    snaps[n].taken = false;
    act_new(at, A_SNAP)->snap = n;
}

// The crew of D-7: ids 1-10, names "OFFICER 0"-"OFFICER 9".
static void crew_fill(void)
{
    memset(&g_party, 0, sizeof g_party);
    for (int i = 0; i < 10; i++) {
        g_party.crew[i].id = (int16_t)(i + 1);
        snprintf(g_party.crew[i].name, sizeof g_party.crew[i].name, "OFFICER %d", i);
    }
}

// A crew_select case: the screen, the crew, the observer at time 0.
static void crew_case(void)
{
    screen();
    crew_fill();
    acts_n = 0;
    for (size_t i = 0; i < COUNT(snaps); i++) {
        snaps[i].taken = false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

#define CREW_CASE(leaf)                                                                            \
    do {                                                                                           \
        CASE_BEGIN(leaf);                                                                          \
        crew_case();                                                                               \
    } while (0)

static const char TITLE[] = "CREW";

// The rows of D-5 for the default crew: "OFFICER n" padded with spaces to 30.
static char rows_text[10][31];

static void rows_default(void)
{
    for (int i = 0; i < 10; i++) {
        memset(rows_text[i], ' ', 30);
        rows_text[i][30] = '\0';
        char head[16];
        int n = snprintf(head, sizeof head, "OFFICER %d", i);
        memcpy(rows_text[i], head, (size_t)n);
    }
}

// The list's and slider's state REF draws.
typedef struct BoxRef {
    int16_t current, top, knob_start, knob_end;
} BoxRef;

static const BoxRef BOX_START = {0, 0, 0, 10};

// REF's script of the box (0x3ad30-0x3b095): the fill and frame of (92, 18) 185 x 107, the title
// in the caller's font, then in the normal font the chain list, slider, EXIT, OK, up, down with
// the disassembly's literals; the slider's knob and the list's current and top as given.
static void ref_box(const BoxRef *b)
{
    drawbuf_select(ref);
    FONT *keep = g_font;
    RECT r = {92, 18, 276, 124};
    gfx_set_color(0x22);
    gfx_fill_rect(&r);
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = 92;
    frame.y = 18;
    frame.w = 185;
    frame.h = 107;
    gui_draw_frame(&frame, 0x33, 0x11, 1);
    g_font = f_caller; // the cases' caller's font
    gui_draw_title(180, 91, 21, TITLE);
    font_set(f_normal);
    GUI_SLIDER sr;
    memset(&sr, 0, sizeof sr);
    sr.min = 0;
    sr.max = 71;
    sr.knob_start = b->knob_start;
    sr.knob_end = b->knob_end;
    GADGET slider;
    memset(&slider, 0, sizeof slider);
    slider.id = 0x3EA;
    slider.type = 2;
    slider.x = 253;
    slider.y = 30;
    slider.w = 15;
    slider.h = 72;
    slider.color = 0x24;
    slider.flags = 5;
    slider.data = &sr;
    GADGET *exit_b = gui_button_create(0x14, 0x3EB, 94, 107, 30, 15, 'X', "E^XIT");
    GADGET *ok = gui_button_create(0x15, 0x3EB, 164, 107, 30, 15, 'O', "^OK");
    GADGET *up = gui_button_create(0x16, 0x3EB, 253, 106, 15, 7, 'U', "~guiup.msh");
    GADGET *down = gui_button_create(0x17, 0x3EB, 253, 117, 15, 7, 'D', "~guidown.msh");
    exit_b->flags &= 0xFFF7;
    ok->flags &= 0xFFF7;
    ok->state |= 2;
    up->flags &= 0xFFF7;
    down->flags &= 0xFFF7;
    exit_b->next = ok;
    ok->next = up;
    up->next = down;
    char *items[10];
    for (int i = 0; i < 10; i++) {
        items[i] = rows_text[i];
    }
    int16_t mark = 0;
    GUI_LIST lr;
    memset(&lr, 0, sizeof lr);
    lr.color = 0x1E;
    lr.color_marked = 1;
    lr.color_current = 0x14;
    lr.color_current_marked = 4;
    lr.bar_color = 0x1E;
    lr.row_height = 8;
    lr.count = 10;
    lr.top = b->top;
    lr.current = b->current;
    lr.font = 1;
    lr.marks = &mark;
    lr.items = items;
    GADGET list;
    memset(&list, 0, sizeof list);
    list.id = 0x3E9;
    list.type = 4;
    list.x = 94;
    list.y = 30;
    list.w = 155;
    list.h = 72;
    list.color = 0x22;
    list.data = &lr;
    list.next = &slider;
    slider.next = exit_b;
    gui_draw_controls(&list);
    gui_controls_free(exit_b);
    g_font = keep;
    drawbuf_select(tgt);
}

// REF reset to P, then the box.
static void ref_box_p(const BoxRef *b)
{
    for (int i = 0; i < SCREEN; i++) {
        ref->bits[i] = pat(i % W, i / W);
    }
    ref_box(b);
}

// CS-1: the box, its rows, its background; passthrough 7 while open; ESC gives -1.
UTEST(sheet, CS_1_box)
{
    CREW_CASE("cs1");
    snap(15 * MS, 0);
    key(STEP(1), K_ESC);
    int16_t got = crew_select(g_party.crew, TITLE, 0);
    EXPECT_EQ(-1, N(got));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(7, N(snaps[0].passthrough));
    rows_default();
    ref_box_p(&BOX_START);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt)); // outside (90, 16)-(280, 126) P in both
    EXPECT_TRUE(is_p(tgt->bits));
    EXPECT_EQ(0, N(kbd_set_passthrough(-1)));
    CASE_END();
}

// CS-2: ESC and a right release (type 4) close; a left press and a right press (types 3, 5) do
// not.
UTEST(sheet, CS_2_exit_events)
{
    CREW_CASE("cs2a");
    key(STEP(1), K_ESC);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();

    CREW_CASE("cs2b");
    button(STEP(1), 1, false, 200, 115);
    snap(STEP(2), 0);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    EXPECT_FALSE(snaps[0].taken); // returned before
    CASE_END();

    CREW_CASE("cs2c");
    button(STEP(1), 0, true, 200, 115);
    button(STEP(2), 1, true, 200, 115);
    snap(STEP(3), 0);
    key(STEP(4), K_ESC);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    ASSERT_TRUE(snaps[0].taken);
    rows_default();
    ref_box_p(&BOX_START);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt)); // still open, unchanged
    CASE_END();
}

// CS-3: EXIT by click and by X give -1; OK by click gives 0, after Down x 3 by O gives 3.
UTEST(sheet, CS_3_buttons)
{
    CREW_CASE("cs3a");
    click(STEP(1), 100, 112);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();

    CREW_CASE("cs3b");
    key(STEP(1), K_X);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();

    CREW_CASE("cs3c");
    click(STEP(1), 170, 112);
    EXPECT_EQ(0, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();

    CREW_CASE("cs3d");
    arrow(STEP(1), K_DOWN);
    arrow(STEP(2), K_DOWN);
    arrow(STEP(3), K_DOWN);
    key(STEP(4), K_O);
    EXPECT_EQ(3, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();
}

// CS-4: Enter (the list's value 1) gives current; Down (value 0) leaves the box open.
UTEST(sheet, CS_4_list_value)
{
    CREW_CASE("cs4a");
    key(STEP(1), K_ENTER);
    EXPECT_EQ(0, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();

    CREW_CASE("cs4b");
    arrow(STEP(1), K_DOWN);
    snap(STEP(2), 0);
    key(STEP(3), K_ESC);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    ASSERT_TRUE(snaps[0].taken);
    rows_default();
    BoxRef b = {1, 0, 7, 17};
    ref_box_p(&b);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    CASE_END();
}

// CS-5: the arrow buttons (17h, 16h) dispatch Down and Up to the list again; Up at row 0 does
// nothing.
UTEST(sheet, CS_5_up_down)
{
    CREW_CASE("cs5a");
    click(STEP(1), 258, 120);
    click(STEP(2), 258, 120);
    click(STEP(3), 258, 109);
    click(STEP(4), 170, 112);
    EXPECT_EQ(1, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();

    CREW_CASE("cs5b");
    key(STEP(1), K_D);
    key(STEP(2), K_D);
    click(STEP(3), 170, 112);
    EXPECT_EQ(2, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();

    CREW_CASE("cs5c");
    click(STEP(1), 258, 109);
    click(STEP(2), 170, 112);
    EXPECT_EQ(0, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();
}

// CS-6: all 10 rows: End shows row 9 with the window at 1 and gives 9; Home gives 0.
UTEST(sheet, CS_6_ten_rows)
{
    CREW_CASE("cs6a");
    arrow(STEP(1), K_END);
    snap(STEP(2), 0);
    key(STEP(3), K_ENTER);
    EXPECT_EQ(9, N(crew_select(g_party.crew, TITLE, 0)));
    ASSERT_TRUE(snaps[0].taken);
    rows_default();
    BoxRef b = {9, 1, 61, 71};
    ref_box_p(&b);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt)); // "OFFICER 9" drawn in the window's last row
    CASE_END();

    CREW_CASE("cs6b");
    arrow(STEP(1), K_END);
    arrow(STEP(2), K_HOME);
    key(STEP(3), K_ENTER);
    EXPECT_EQ(0, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();
}

// CS-7: the knob follows current (x 7, clamped at 71); a key that moves nothing changes nothing.
UTEST(sheet, CS_7_sync)
{
    CREW_CASE("cs7");
    arrow(STEP(1), K_DOWN);
    arrow(STEP(2), K_DOWN);
    snap(STEP(3), 0);
    key(STEP(4), K_Q);
    snap(STEP(5), 1);
    arrow(STEP(6), K_END);
    snap(STEP(7), 2);
    key(STEP(8), K_ESC);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(snaps[i].taken);
    }
    rows_default();
    BoxRef b2 = {2, 0, 14, 24};
    ref_box_p(&b2);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_TRUE(same_as_ref(snaps[1].tgt));
    BoxRef b9 = {9, 1, 61, 71};
    ref_box_p(&b9);
    EXPECT_TRUE(same_as_ref(snaps[2].tgt));
    CASE_END();
}

// CS-8: a click below the knob moves it by its length (10-20) and scrolls the list one row; the
// slider's own id skips the sync, so the knob stays at 10-20.
UTEST(sheet, CS_8_slider_click)
{
    CREW_CASE("cs8");
    click(STEP(1), 260, 46);
    snap(STEP(6), 0);
    click(STEP(7), 170, 112);
    EXPECT_EQ(1, N(crew_select(g_party.crew, TITLE, 0)));
    ASSERT_TRUE(snaps[0].taken);
    rows_default();
    BoxRef b = {1, 0, 10, 20};
    ref_box_p(&b);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    CASE_END();
}

// CS-9: a held press on the knob drags it; the drag loop ends at the release, the dispatcher reset
// after it. The knob centred on y 80 is 44-54 (gui_slider_knob_to: 50 - 1 -+ 5); scroll_list
// takes its end, 54, past the track's middle 35, so item 54 / 7 = 7.
UTEST(sheet, CS_9_slider_drag)
{
    CREW_CASE("cs9");
    button(STEP(1), 0, true, 260, 34);
    move(STEP(5), 260, 80);
    button(STEP(9), 0, false, 260, 80);
    snap(STEP(12), 0);
    click(STEP(13), 170, 112);
    EXPECT_EQ(7, N(crew_select(g_party.crew, TITLE, 0)));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, N(snaps[0].gui_state));
    EXPECT_TRUE(snaps[0].active == NULL);
    rows_default();
    BoxRef b = {7, 0, 44, 54};
    ref_box_p(&b);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    CASE_END();
}

// CS-10: a double click on row 3 chooses it.
UTEST(sheet, CS_10_double_click)
{
    CREW_CASE("cs10");
    click(STEP(1), 120, 56);
    click(STEP(1), 120, 56);
    EXPECT_EQ(3, N(crew_select(g_party.crew, TITLE, 0)));
    CASE_END();
}

// CS-11: passes with no event and no GUI state dispatch nothing.
UTEST(sheet, CS_11_gate)
{
    CREW_CASE("cs11");
    snap(STEP(1), 0);
    snap(STEP(2), 1);
    key(STEP(2) + 50 * MS, K_ESC);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_EQ(0, memcmp(snaps[0].tgt, snaps[1].tgt, SCREEN));
    rows_default();
    ref_box_p(&BOX_START);
    EXPECT_TRUE(same_as_ref(snaps[1].tgt));
    CASE_END();
}

// CS-12: the third argument is never read.
UTEST(sheet, CS_12_unused)
{
    static const int16_t unused[2] = {0, 999};
    for (size_t i = 0; i < COUNT(unused); i++) {
        CREW_CASE(i == 0 ? "cs12a" : "cs12b");
        arrow(STEP(1), K_DOWN);
        key(STEP(2), K_ENTER);
        EXPECT_EQ(1, N(crew_select(g_party.crew, TITLE, unused[i])));
        CASE_END();
    }
}

// CS-13: the state crew_select leaves.
UTEST(sheet, CS_13_exit_state)
{
    CREW_CASE("cs13");
    g_drawbuf_erase_enabled = 0;
    g_font = f_thin;
    uint32_t seed = g_rand.seed;
    size_t live = mem_test_live();
    key(STEP(1), K_ESC);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    EXPECT_EQ(1, N(g_drawbuf_erase_enabled));
    EXPECT_EQ(0, N(kbd_set_passthrough(-1)));
    EXPECT_EQ(1, N(g_mouse_hide_count));
    EXPECT_EQ(0, N(g_gui_bounds_x1));
    EXPECT_EQ(0, N(g_gui_bounds_y1));
    EXPECT_EQ(500, N(g_gui_bounds_x2));
    EXPECT_EQ(500, N(g_gui_bounds_y2));
    EXPECT_EQ(-1, N(g_gui_default_id));
    EXPECT_EQ(0, N(g_gui_state));
    EXPECT_TRUE(g_gui_active == NULL);
    RECT want = {90, 16, 280, 126};
    bool found = false;
    EXPECT_EQ(1, pending(&want, &found));
    EXPECT_TRUE(found);
    EXPECT_TRUE(g_font == f_normal);
    EXPECT_EQ(N(live + 1), N(mem_test_live())); // the save buffer AD-8 allocated
    EXPECT_EQ(N(seed), N(g_rand.seed));
    CASE_END();
}

// PD23-1: in SJ and OTC (g_save_buffer NULL) the box's background goes into the allocated buffer
// and back: bytes 0-21,200 the 191 x 111 rectangle's P while open, then all P on the target and
// the buffer zero again (the spill's zeros), the spill deleted.
UTEST(sheet, PD23_1_null_buffer)
{
    CREW_CASE("pd231");
    ASSERT_TRUE(g_save_buffer == NULL);
    snap(15 * MS, 0);
    key(STEP(1), K_ESC);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    ASSERT_TRUE(snaps[0].taken);
    ASSERT_FALSE(snaps[0].save_null);
    bool box = true;
    for (int i = 0; i < 191 * 111; i++) {
        box = box && snaps[0].save[i] == pat(90 + i % 191, 16 + i / 191);
    }
    EXPECT_TRUE(box);
    bool zero = true;
    for (int i = 191 * 111; i < SAVE; i++) {
        zero = zero && snaps[0].save[i] == 0;
    }
    EXPECT_TRUE(zero);
    EXPECT_TRUE(is_p(tgt->bits));
    ASSERT_TRUE(g_save_buffer != NULL);
    bool cleared = true;
    for (int i = 0; i < SAVE; i++) {
        cleared = cleared && g_save_buffer[i] == 0;
    }
    EXPECT_TRUE(cleared);
    EXPECT_TRUE(handoff_empty());
    CASE_END();
}

// PD23-2: as SF3, a buffer of Q: the box over its first 21,201 bytes while open, then Q again.
UTEST(sheet, PD23_2_sf3_buffer)
{
    CREW_CASE("pd232");
    g_save_buffer = mem_alloc("save sf", SAVE);
    ASSERT_TRUE(g_save_buffer != NULL);
    memset(g_save_buffer, 0xA5, SAVE);
    uint8_t *before = g_save_buffer;
    size_t live = mem_test_live();
    snap(15 * MS, 0);
    key(STEP(1), K_ESC);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    ASSERT_TRUE(snaps[0].taken);
    bool box = true;
    for (int i = 0; i < 191 * 111; i++) {
        box = box && snaps[0].save[i] == pat(90 + i % 191, 16 + i / 191);
    }
    EXPECT_TRUE(box);
    bool q = true;
    for (int i = 191 * 111; i < SAVE; i++) {
        q = q && snaps[0].save[i] == 0xA5;
    }
    EXPECT_TRUE(q);
    EXPECT_TRUE(g_save_buffer == before);
    bool all_q = true;
    for (int i = 0; i < SAVE; i++) {
        all_q = all_q && g_save_buffer[i] == 0xA5;
    }
    EXPECT_TRUE(all_q);
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(is_p(tgt->bits));
    EXPECT_TRUE(handoff_empty());
    CASE_END();
}

// The glyph model of PD62's row 0 on REF: character c's identity glyph at (x, 31), 6 rows, in the
// current row's colour 14h.
static void m_glyph(int x, char c)
{
    uint8_t bits = (uint8_t)c;
    for (int col = 0; col < 8; col++) {
        if ((bits & (0x80 >> col)) != 0) {
            for (int y = 31; y < 37; y++) {
                ref->bits[y * W + x + col] = 0x14;
            }
        }
    }
}

// A PD-62 case: the captain's name, a snapshot of the open box, ESC; REF is the box with row 0
// empty and the model's glyphs: the first `letters` of the alphabet at x 96 + 5i, then a space
// glyph at the row's start when `space`.
static bool pd62_case(const char *name, int letters, bool space, Snap *out)
{
    crew_case();
    snprintf(g_party.crew[0].name, sizeof g_party.crew[0].name, "%s", name);
    snap(15 * MS, 0);
    key(STEP(1), K_ESC);
    uint32_t seed = g_rand.seed;
    int16_t got = crew_select(g_party.crew, TITLE, 0);
    if (got != -1 || !snaps[0].taken || g_rand.seed != seed) {
        return false;
    }
    rows_default();
    rows_text[0][0] = '\0';
    ref_box_p(&BOX_START);
    for (int i = 0; i < letters; i++) {
        m_glyph(96 + 5 * i, (char)('A' + i));
    }
    if (space) {
        m_glyph(96, ' ');
    }
    if (out != NULL) {
        memcpy(out, &snaps[0], sizeof *out);
    }
    return same_as_ref(snaps[0].tgt);
}

// PD62-1, PD62-2: the last '~' as the row's 24th and 25th character: the row ends at the tab stop
// (GD-1.0.1 PD-62), only the letters before it drawn.
UTEST(sheet, PD62_1_tilde_24th)
{
    CASE_BEGIN("pd621");
    EXPECT_TRUE(pd62_case("ABCDEFGHIJKLMNOPQRSTUVW~", 23, false, NULL));
    CASE_END();
}

UTEST(sheet, PD62_2_tilde_25th)
{
    CASE_BEGIN("pd622");
    EXPECT_TRUE(pd62_case("ABCDEFGHIJKLMNOPQRSTUVWX~", 24, false, NULL));
    CASE_END();
}

// PD62-3: the 23rd (no PD): the tab's five digits are spaces, the sixth closes it, so the pen goes
// back to the row's start and the seventh space is drawn there.
UTEST(sheet, PD62_3_tilde_23rd)
{
    CASE_BEGIN("pd623");
    EXPECT_TRUE(pd62_case("ABCDEFGHIJKLMNOPQRSTUV~", 22, true, NULL));
    CASE_END();
}

// PD62-4: GD-1.0.1 AC-31: each run twice gives the same picture and result, with no draw.
UTEST(sheet, PD62_4_replay)
{
    static Snap first, second;
    static const char *const names[2] = {"ABCDEFGHIJKLMNOPQRSTUVW~", "ABCDEFGHIJKLMNOPQRSTUVWX~"};
    for (int k = 0; k < 2; k++) {
        CASE_BEGIN(k == 0 ? "pd624a" : "pd624b");
        EXPECT_TRUE(pd62_case(names[k], 23 + k, false, &first));
        CASE_END();
        CASE_BEGIN(k == 0 ? "pd624c" : "pd624d");
        EXPECT_TRUE(pd62_case(names[k], 23 + k, false, &second));
        EXPECT_EQ(0, memcmp(first.tgt, second.tgt, SCREEN));
        CASE_END();
    }
}

// ------------------------------------------------------------------------------ the sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// SBX-1: the installation's lists, split here at CR LF, against the loaded names.
UTEST(sheet_sandbox, SBX_1_spell_lists)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-1 needs the sandbox's MUSPELLS.DAT and "
                   "CLSPELLS.DAT");
    }
    CASE_BEGIN("sbx1");
    ASSERT_TRUE(content_set_installation(game_dir()));
    spell_names_load();
    static const struct {
        const char *file;
        int lines;
        char **names;
        const char *first, *last;
    } lists[2] = {{"MUSPELLS.DAT", 69, g_mage_spell_names, "BURNING HANDS", "CHAOS"},
                  {"CLSPELLS.DAT", 37, g_cleric_spell_names, "BLESS", "SLAY LIVING"}};
    for (size_t k = 0; k < COUNT(lists); k++) {
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/%s", game_dir(), lists[k].file);
        size_t size = 0;
        char *text = host_load_file(path, &size);
        ASSERT_TRUE(text != NULL);
        ASSERT_TRUE(size > 0);
        const char *line = text;
        for (int i = 0; i < lists[k].lines; i++) {
            const char *end = strstr(line, "\r\n");
            ASSERT_TRUE(end != NULL);
            size_t len = (size_t)(end - line);
            EXPECT_TRUE(len <= 20);
            ASSERT_TRUE(lists[k].names[i] != NULL);
            EXPECT_EQ(N(len), N(strlen(lists[k].names[i])));
            EXPECT_EQ(0, memcmp(lists[k].names[i], line, len));
            line = end + 2;
        }
        EXPECT_STREQ(lists[k].first, lists[k].names[0]);
        EXPECT_STREQ(lists[k].last, lists[k].names[lists[k].lines - 1]);
        host_free(text);
    }
    spell_names_free();
    CASE_END();
}

// ------------------------------------------------------------------------------- the traces

#ifdef SJPORT_TRACE

static bool trace_row(const char *text, const char *name, int calls)
{
    char row[96];
    snprintf(row, sizeof row, "0\tSJ\t%s\t%d\t", name, calls);
    const char *at = strstr(text, row);
    bool ok = at != NULL && (at == text || at[-1] == '\n');
    if (!ok) {
        fprintf(stderr, "functions.tsv lacks %s with %d calls\n", name, calls);
    }
    return ok;
}

// TRC-1: each function once, a captain's sheet, crew_select closed by ESC.
UTEST(sheet_trace, TRC_1_functions)
{
    CREW_CASE("trc1");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", fx.root);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SJ");
    spell_names_load();
    spell_names_free();
    captain_set();
    char_sheet_draw(86, 50, &sheet_ch, 0xB0, sheet_items);
    key(STEP(1), K_ESC);
    EXPECT_EQ(-1, N(crew_select(g_party.crew, TITLE, 0)));
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const once[] = {
        "spell_names_load", "spell_names_free", "char_sheet_draw",
        "crew_select",      "position_name",    "prestige_name",
        "alignment_text",   "class_name",       "char_condition_text"};
    for (size_t i = 0; i < COUNT(once); i++) {
        EXPECT_TRUE(trace_row(text, once[i], 1));
    }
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
        fprintf(stderr, "test_shared_sheet: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
