// [DR-1.0.1 #107] title.captain (TA-1.0.1.4 §4.8, §8, AD-5, AD-9 (a), (o), AD-11; GD-1.0.1 RL-1,
// RL-4; coding plan CP_107 §4, D-8): game/title's captain_create, class_index,
// char_set_start_items, crew_alignment_roll and captain_write_start_cargo (SJ_decomp
// src/sj/OVL02.c, docs/game/title.md "Captain creation (captain_create)"), and engine/util's
// brand_strupr.
//
// Four suites. captain always runs. Each case starts from the program image of every module it
// touches and a scratch installation (SCRATCH/<case>/game) of synthetic test data written field
// by field: OPTION.PCX (320 x 200, its own pixels), MEDBRS, LONGBRS and SMALLBRS (raw MSH at the
// game's sizes, each with its own pixels), the five .BTN files with the controls SJ_decomp's
// tools/fmt/btn.py -v lists for the sandbox's (ids, rectangles, states, navigation, hotkeys,
// groups, colours) under text labels, and a variant whose class and gender buttons 14h carry an
// MDA label (CLERIC.MDA: 1 x 1, 60 frames, delay 0, frame f one pixel 30h + f); ITEMS.ITM (212
// records of distinct bytes, the flags' bit 6 set only in record 3Ch, other bits in all) and
// CARGO.CRG (213 records). A scratch current game holds DEFAULT.PTY (every byte patterned, the
// captain's name "tracer~x"), DEFAULT.GSF, CAPLOG.LOG, OPCREW.CRW and PORT10-PORT70.ROL with
// PORT40.ROL (every byte distinct); the save folder DEFAULT.NAM. None of it is game data
// (REQ-1.0.1 NFR-7). One identity font for every font, the GUI colours B0h/B5h/BAh (T-4.3 sets
// them), a 320 x 200 target filled with the pattern P, the mouse hidden, gui_pause_box as the
// pause box, and virtual time with an observer that pushes host events and takes snapshots.
//
// MODEL never calls title code: its own stream from the case's seed; captain creation's records
// built field by field in the original's order from CP_107 C-1-C-7 (SJ_decomp
// work/xmatch/disasm_sj.txt 0x35b10-0x374ba) with the shared char_roll (proven draw by draw by
// shared.rules), its own alignment roll, race and gender formulas; the files encoded with
// game/world's codecs (proven by world.records) or built byte by byte (.ROL, .PIM, .CRG). REF
// pictures replay each screen's literal call script (C-3) on a second buffer filled with P.
//
// captain_sandbox reads SJPORT_GAME_DIR as the installation and skips without it; captain_trace
// exists only under SJPORT_TRACE. Built a second time with TITLE_CAPTAIN_EXITS as
// test_title_captain_exits, whose captain_exit cases end the process; CTest runs each through
// tests/app/expect_exit.cmake and matches its stderr. main refuses to run without SDL's dummy
// video driver, which keeps every fatal's box on stderr.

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
#include "game/title/title.h"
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
// The screens' event steps: 200 ms apart, far more than a screen's change takes (a pass is a 10-ms
// tick, each present waits for a 70-Hz retrace, and the ranger's alignment screen presents eight
// times before its loop), so each scripted event comes after the screen that reads it opened and
// a snapshot 10 ms before it sees that screen idle; a typed name's letters 20 ms apart.
#define STEP_NS (200ULL * MS)
#define LETTER_NS (20ULL * MS)
#define SNAP_BEFORE_NS (10ULL * MS)

enum { W = 320, H = 200, SCREEN = W * H, N_UPDATE = 50, PAL = 768, PCX_HEADER = 0x80 };

// Set-1 make codes of the keys the cases type.
enum { K_ESC = 0x01, K_ENTER = 0x1C, K_CTRL = 0x1D, K_X = 0x2D, K_F10 = 0x44 };

// The fixture's record counts and the captain's name's place in DEFAULT.PTY (crew +1Eh, name
// +12Ch).
enum {
    ITEMS_N = 212,
    CARGO_N = 213,
    NAME_AT = 0x1E + 0x12C,
    NAME_LEN = 26,
    PORTS = 7,
    MDA_FRAMES = 60,
    MDA_KEY = 0x30
};

// The current game's ports: the six captain creation resets and PORT40, which it leaves.
static const int PORT_NUMBERS[PORTS] = {10, 20, 21, 30, 40, 60, 70};

// ------------------------------------------------------------------------------------- fixtures

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
} Fixture;

static Fixture fx;

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

// The fixture's bytes, which the model and the checks read.
static uint8_t fx_pty[PARTY_SIZE];
static uint8_t fx_rol[PORTS][ROL_SIZE];
static uint8_t fx_items[ITEMS_N * ITEM_SIZE];
static uint8_t fx_cargo[CARGO_N * CARGO_SIZE];
static const uint8_t fx_gsf[5] = {'G', 'S', 'F', 1, 2};
static const uint8_t fx_caplog[4] = {'L', 'O', 'G', 3};
static const uint8_t fx_opcrew[3] = {'O', 'P', 4};
static const uint8_t fx_nam[6] = {'N', 'A', 'M', 'E', 5, 6};

// A file being built.
static uint8_t fb[8192];
static size_t fb_n;

static void b16(uint16_t v)
{
    fb[fb_n++] = (uint8_t)(v & 0xFF);
    fb[fb_n++] = (uint8_t)(v >> 8);
}

static void b32(uint32_t v)
{
    b16((uint16_t)(v & 0xFFFF));
    b16((uint16_t)(v >> 16));
}

// A button of the sandbox's files: place, size, state, navigation, hotkey, group, label.
typedef struct BtnRow {
    uint16_t id, x, y, w, h, state, nav[4], hotkey, group;
    const char *label;
} BtnRow;

// A type-1 control as btn.py -v lists the sandbox's: its GADGET (colour 17h, flags 0Bh, two stale
// far pointers), the 36-byte record (navigation, hotkey, group, label pointer, colour, hot colour,
// font 1) and the label (test_prefs.c's layout).
static void b_button(const BtnRow *b, uint16_t color, uint16_t hot)
{
    b16(b->id);
    b16(1);
    b16(b->x);
    b16(b->y);
    b16(b->w);
    b16(b->h);
    b16(0x17);
    b16(0x0B);
    b16(b->state);
    b32(0x24D90006u);
    b32(0x24DD0006u);
    for (int i = 0; i < 4; i++) {
        b16(b->nav[i]);
    }
    b16(b->hotkey);
    b16(b->group);
    b32(0x24DC0006u);
    b16(color);
    b16(0);
    b16(hot);
    b16(0);
    b16(1);
    b16(0);
    b16(0);
    b16(0);
    b32(0);
    size_t n = strlen(b->label);
    b16((uint16_t)n);
    memcpy(fb + fb_n, b->label, n);
    fb_n += n;
}

// SJ_decomp tools/fmt/btn.py -v of the sandbox's ART files, the labels as text (the sandbox's
// class and race labels are MDA, its gender labels MSH).
static const BtnRow WARN[2] = {{20, 120, 110, 48, 20, 7, {20, 20, 21, 21}, 'X', 101, "E^XIT"},
                               {21, 178, 110, 48, 20, 5, {21, 21, 20, 20}, 'E', 101, "CONTINU^E"}};
static const BtnRow CLASS[6] = {{20, 90, 70, 48, 38, 7, {23, 23, 22, 21}, 'C', 101, "^CLERIC"},
                                {21, 144, 70, 48, 38, 5, {24, 24, 20, 22}, 'F', 101, "^FIGHTER"},
                                {22, 198, 70, 48, 38, 5, {25, 25, 21, 20}, 'R', 101, "^RANGER"},
                                {23, 90, 114, 48, 38, 5, {20, 20, 25, 24}, 'P', 101, "^PALADIN"},
                                {24, 144, 114, 48, 38, 5, {21, 21, 23, 25}, 'M', 101, "^MAGE"},
                                {25, 198, 114, 48, 38, 5, {22, 22, 24, 23}, 'T', 101, "^THIEF"}};
static const BtnRow ALGN[9] = {
    {20, 105, 60, 110, 8, 7, {28, 21, 20, 20}, '1', 100, "^1. LAWFUL GOOD"},
    {21, 105, 72, 110, 8, 5, {20, 22, 21, 21}, '2', 100, "^2. NEUTRAL GOOD"},
    {22, 105, 84, 110, 8, 5, {21, 23, 22, 22}, '3', 100, "^3. CHAOTIC GOOD"},
    {23, 105, 96, 110, 8, 5, {22, 24, 23, 23}, '4', 100, "^4. LAWFUL NEUTRAL"},
    {24, 105, 108, 110, 8, 5, {23, 25, 24, 24}, '5', 100, "^5. TRUE NEUTRAL"},
    {25, 105, 120, 110, 8, 5, {24, 26, 25, 25}, '6', 100, "^6. CHAOTIC NEUTRAL"},
    {26, 105, 132, 110, 8, 5, {25, 27, 26, 26}, '7', 100, "^7. LAWFUL EVIL"},
    {27, 105, 144, 110, 8, 5, {26, 28, 27, 27}, '8', 100, "^8. NEUTRAL EVIL"},
    {28, 105, 156, 110, 8, 5, {27, 20, 28, 28}, '9', 100, "^9. CHAOTIC EVIL"}};
static const BtnRow RACE[6] = {{20, 90, 70, 48, 38, 7, {23, 23, 22, 21}, 'H', 101, "^HUMAN"},
                               {21, 144, 70, 48, 38, 5, {24, 24, 20, 22}, 'A', 101, "H^ALFLING"},
                               {22, 198, 70, 48, 38, 5, {25, 25, 21, 20}, 'F', 101, "HAL^F ELF"},
                               {23, 90, 114, 48, 38, 5, {20, 20, 25, 24}, 'G', 101, "^GNOME"},
                               {24, 144, 114, 48, 38, 5, {21, 21, 23, 25}, 'E', 101, "^ELF"},
                               {25, 198, 114, 48, 38, 5, {22, 22, 24, 23}, 'D', 101, "^DWARF"}};
static const BtnRow SEX[2] = {{20, 108, 93, 54, 42, 7, {20, 20, 21, 21}, 'F', 101, "^FEMALE"},
                              {21, 171, 93, 54, 42, 5, {21, 21, 20, 20}, 'M', 101, "^MALE"}};

// A .BTN file; mda_first gives its first button the label "`cleric".
static bool btn_file(const char *file, const BtnRow *rows, size_t n, uint16_t color, uint16_t hot,
                     bool mda_first)
{
    fb_n = 0;
    for (size_t i = 0; i < n; i++) {
        BtnRow b = rows[i];
        if (i == 0 && mda_first) {
            b.label = "`cleric";
        }
        b_button(&b, color, hot);
    }
    return put(fx.game, file, fb, fb_n);
}

// OPTION.PCX: 320 x 200, every pixel a literal 40h + ((x + 3y) & 3Fh), its palette all 20.
static uint8_t pcx_px(int x, int y) { return (uint8_t)(0x40 + ((x + 3 * y) & 0x3F)); }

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
    memset(b + PCX_HEADER + SCREEN, 80, PAL);
    return put(fx.game, "OPTION.PCX", b, sizeof b);
}

// A raw MSH (flags 0) of w x h, pixel i base + (i mod 37), none 0.
static bool msh_file(const char *file, int w, int h, uint8_t base)
{
    static uint8_t b[9 + 200 * 40];
    size_t n = 9 + (size_t)w * (size_t)h;
    memset(b, 0, n);
    b[4] = (uint8_t)(w & 0xFF);
    b[5] = (uint8_t)(w >> 8);
    b[6] = (uint8_t)h;
    for (size_t i = 0; i < (size_t)w * (size_t)h; i++) {
        b[9 + i] = (uint8_t)(base + i % 37);
    }
    return put(fx.game, file, b, n);
}

// CLERIC.MDA (docs/formats/MDA.md "Layout"): 1 x 1, MDA_FRAMES frames, delay 0; the key frame's
// pixel MDA_KEY, delta frame f one op 2 record setting (0, 0) to MDA_KEY + f, then op 4.
static bool mda_file(void)
{
    static uint8_t b[12 + 4 * MDA_FRAMES + 1 + 7 * (MDA_FRAMES - 1)];
    memset(b, 0, sizeof b);
    memcpy(b, "TWDL", 4);
    b[4] = 1;
    b[6] = 1;
    b[8] = MDA_FRAMES;
    size_t at = 12 + 4 * (size_t)MDA_FRAMES;
    for (int f = 0; f < MDA_FRAMES; f++) {
        b[12 + 4 * f] = (uint8_t)(at & 0xFF);
        b[13 + 4 * f] = (uint8_t)(at >> 8);
        if (f == 0) {
            b[at++] = MDA_KEY;
            continue;
        }
        b[at++] = 2;
        b[at++] = 0;
        b[at++] = 0;
        b[at++] = 1;
        b[at++] = 0xC1;
        b[at++] = (uint8_t)(MDA_KEY + f);
        b[at++] = 4;
    }
    return put(fx.game, "CLERIC.MDA", b, at);
}

// ITEMS.ITM: byte k of record r (r * 29 + k * 11 + 5) & FFh, but the flags (+26h) 81h with bits
// 1-3 from r, bit 6 only in record 3Ch, and their high byte r.
static void items_make(void)
{
    for (int r = 0; r < ITEMS_N; r++) {
        uint8_t *p = fx_items + (size_t)r * ITEM_SIZE;
        for (int k = 0; k < ITEM_SIZE; k++) {
            p[k] = (uint8_t)((r * 29 + k * 11 + 5) & 0xFF);
        }
        p[0x26] = (uint8_t)(0x81 | ((r & 7) << 1) | (r == 0x3C ? 0x40 : 0));
        p[0x27] = (uint8_t)r;
    }
}

// CARGO.CRG: byte k of record r (r * 17 + k * 5 + 9) & FFh.
static void cargo_make(void)
{
    for (int r = 0; r < CARGO_N; r++) {
        for (int k = 0; k < CARGO_SIZE; k++) {
            fx_cargo[(size_t)r * CARGO_SIZE + (size_t)k] = (uint8_t)((r * 17 + k * 5 + 9) & 0xFF);
        }
    }
}

// DEFAULT.PTY: byte i (i * 11 + 7) & FFh, the captain's name "tracer~x" with its NUL.
static void pty_make(void)
{
    for (int i = 0; i < PARTY_SIZE; i++) {
        fx_pty[i] = (uint8_t)((i * 11 + 7) & 0xFF);
    }
    memcpy(fx_pty + NAME_AT, "tracer~x", 9);
}

// The ports' ledgers: byte k of port p (p * 3 + k * 7 + 1) & FFh.
static void rol_make(void)
{
    for (int p = 0; p < PORTS; p++) {
        for (int k = 0; k < ROL_SIZE; k++) {
            fx_rol[p][k] = (uint8_t)((PORT_NUMBERS[p] * 3 + k * 7 + 1) & 0xFF);
        }
    }
}

static bool rol_name(int p, char *out, size_t n)
{
    return snprintf(out, n, "PORT%d.ROL", PORT_NUMBERS[p]) > 0;
}

// The current game's and save folder's files of the fixture.
static bool current_files(void)
{
    bool ok = put(fx.current, "DEFAULT.PTY", fx_pty, sizeof fx_pty) &&
              put(fx.current, "DEFAULT.GSF", fx_gsf, sizeof fx_gsf) &&
              put(fx.current, "CAPLOG.LOG", fx_caplog, sizeof fx_caplog) &&
              put(fx.current, "OPCREW.CRW", fx_opcrew, sizeof fx_opcrew) &&
              put(fx.save, "DEFAULT.NAM", fx_nam, sizeof fx_nam);
    for (int p = 0; p < PORTS && ok; p++) {
        char name[16];
        ok = rol_name(p, name, sizeof name) && put(fx.current, name, fx_rol[p], ROL_SIZE);
    }
    return ok;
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
    tick_set_pause_box(gui_pause_box);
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
    title_reset();
    util_reset();
    return true;
}

// The case's folders rebuilt from nothing with the plan's test data; mda gives the class and
// gender files their MDA-labelled variant.
static bool setup_with(const char *leaf, bool mda)
{
    if (!start()) {
        return false;
    }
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
    items_make();
    cargo_make();
    pty_make();
    rol_make();
    return pcx_file() && msh_file("MEDBRS.MSH", 140, 30, 0x90) &&
           msh_file("LONGBRS.MSH", 172, 21, 0xB0) && msh_file("SMALLBRS.MSH", 98, 19, 0xD0) &&
           btn_file("WARN.BTN", WARN, COUNT(WARN), 0x0F, 0x2F, false) &&
           btn_file("CLASS.BTN", CLASS, COUNT(CLASS), 0x01, 0x04, mda) &&
           btn_file("ALGN.BTN", ALGN, COUNT(ALGN), 0x0F, 0x2F, false) &&
           btn_file("RACE.BTN", RACE, COUNT(RACE), 0x01, 0x04, false) &&
           btn_file("SEX.BTN", SEX, COUNT(SEX), 0x01, 0x04, mda) && mda_file() &&
           put(fx.game, "ITEMS.ITM", fx_items, sizeof fx_items) &&
           put(fx.game, "CARGO.CRG", fx_cargo, sizeof fx_cargo) &&
           content_set_installation(fx.game) && current_files();
}

static bool setup(const char *leaf) { return setup_with(leaf, false); }

// --------------------------------------------------------------------------- fonts and targets

// The identity font (gui.controls) for every font: a glyph's rows are its character's code.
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
        for (int r = 0; r < height; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

static FONT *f_one;

// The pattern P.
static uint8_t pat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

static DRAWBUF *tgt;
#ifndef TITLE_CAPTAIN_EXITS
static DRAWBUF *ref; // REF: the cases that compare pictures draw it
#endif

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

// The screen of D-8: REF, then the target (current), the font, the GUI colours, a present mouse
// hidden once.
static void screen(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 5);
    }
#ifndef TITLE_CAPTAIN_EXITS
    ref = buffer_p();
#endif
    tgt = buffer_p();
    drawbuf_select(tgt);
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    g_mouse_x = 300;
    g_mouse_y = 190;
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
}

// ------------------------------------------------------------------------- the time observer

// Host events pushed and snapshots taken at their times; A_SNAP_STATUS waits for the status box.
typedef enum { A_PUSH, A_SNAP, A_SNAP_STATUS } ActionKind;

typedef struct Action {
    uint64_t at;
    ActionKind kind;
    HostInput in;
    int n;
    bool done;
} Action;

static Action acts[512];
static int acts_n;

enum {
    SNAPS = 10,
    SNAP_WARN = 0,
    SNAP_CLASS,
    SNAP_ALGN,
    SNAP_RACE,
    SNAP_SEX,
    SNAP_NAME,
    SNAP_WAIT
};

// [DR-1.0.1 #138] With the cursor's save-under (draw_test_cursor): drawn or not, its rectangle and
// its 400 bytes.
typedef struct Snap {
    bool taken;
    bool cursor_drawn;
    RECT cursor_rect;
    uint8_t cursor_save[400];
    uint8_t tgt[SCREEN];
} Snap;

static Snap snaps[SNAPS];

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
        } else if (a->kind == A_SNAP || g_gui_status_layer != NULL) {
            // [DR-1.0.1 #138]
            Snap *s = &snaps[a->n];
            s->taken = true;
            memcpy(s->tgt, g_drawbuf_current->bits, SCREEN);
            DrawTestCursor c;
            draw_test_cursor(&c);
            s->cursor_drawn = c.save_valid != 0;
            s->cursor_rect = c.save_rect;
            memcpy(s->cursor_save, c.save_buf, sizeof s->cursor_save);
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
static void key(uint64_t at, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    push(at, make);
    push(at, brk);
}

#ifndef TITLE_CAPTAIN_EXITS
// A right release, the screens' type-4 event.
static void right_release(uint64_t at)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, false, 1, 10, 10, 0};
    push(at, in);
}
#endif

static void snap(uint64_t at, int n, ActionKind kind)
{
    snaps[n].taken = false;
    act_new(at, kind)->n = n;
}

// A screen case: the screen, the observer at time 0, the schedule empty.
static uint64_t at_ns;

static void scr_case(void)
{
    screen();
    acts_n = 0;
    at_ns = 0;
    for (size_t i = 0; i < COUNT(snaps); i++) {
        snaps[i].taken = false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

// The scan code of a letter or digit (set 1).
static uint8_t scan_of(char c)
{
    static const char *const rows[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    static const uint8_t first[3] = {0x10, 0x1E, 0x2C};
    if (c >= '1' && c <= '9') {
        return (uint8_t)(0x02 + (c - '1'));
    }
    if (c >= 'A' && c <= 'Z') {
        c = (char)(c - 'A' + 'a');
    }
    for (int r = 0; r < 3; r++) {
        const char *p = strchr(rows[r], c);
        if (p != NULL && c != '\0') {
            return (uint8_t)(first[r] + (p - rows[r]));
        }
    }
    exit(98);
}

// The next step's time.
static uint64_t step(void)
{
    at_ns += STEP_NS;
    return at_ns;
}

// A key at the next step, snapshot n just before it (n < 0: none).
static void step_key(uint8_t scan, int n)
{
    uint64_t t = step();
    if (n >= 0) {
        snap(t - SNAP_BEFORE_NS, n, A_SNAP);
    }
    key(t, scan);
}

// Ctrl+X at t.
static void ctrl_x(uint64_t t)
{
    HostInput make = {HOST_KEY, K_CTRL, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, K_CTRL, false, false, 0, 0, 0, 0};
    push(t, make);
    key(t, K_X);
    push(t, brk);
}

// A whole creation's choices: the digits typed at the alignment screen ("" for a paladin); the
// letters typed at the race screen; the name typed after Ctrl+X (NULL: Enter at once); the class's
// and the gender's hotkeys.
typedef struct Spec {
    const char *align;
    const char *race;
    const char *name;
    char cls;
    char gender;
} Spec;

static const Spec STD = {"1", "h", "tracer", 'f', 'm'};

// The keys up to the name screen: CONTINUE, the class, the alignment, the race, the gender, each
// screen's snapshot before its first key.
static void sch_screens(const Spec *s)
{
    step_key(scan_of('e'), SNAP_WARN);
    step_key(scan_of(s->cls), SNAP_CLASS);
    for (const char *p = s->align; *p != '\0'; p++) {
        step_key(scan_of(*p), p == s->align ? SNAP_ALGN : -1);
    }
    for (const char *p = s->race; *p != '\0'; p++) {
        step_key(scan_of(*p), p == s->race ? SNAP_RACE : -1);
    }
    step_key(scan_of(s->gender), SNAP_SEX);
}

// A whole creation's keys: sch_screens, then at the name screen Ctrl+X and the letters, or nothing,
// then Enter; the status box's snapshot.
static void sch_run(const Spec *s)
{
    sch_screens(s);
    if (s->name != NULL) {
        uint64_t t = step();
        snap(t - SNAP_BEFORE_NS, SNAP_NAME, A_SNAP);
        ctrl_x(t);
        for (const char *p = s->name; *p != '\0'; p++) {
            t += LETTER_NS;
            key(t, scan_of(*p));
        }
        at_ns = t;
        step_key(K_ENTER, -1);
    } else {
        step_key(K_ENTER, SNAP_NAME);
    }
    snap(at_ns, SNAP_WAIT, A_SNAP_STATUS);
}

#ifdef TITLE_CAPTAIN_EXITS

// ---------------------------------------------------------------------------- the exits build

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the call returned, 98 a fixture failure.

#define EXIT_CASE(leaf)                                                                            \
    do {                                                                                           \
        ASSERT_TRUE(setup(leaf));                                                                  \
        scr_case();                                                                                \
    } while (0)

// X-1-X-6: class_index outside the six classes: AD-9 (a)'s FATAL_PORT.
UTEST(captain_exit, X_1_class_0)
{
    EXIT_CASE("x1");
    (void)class_index(0);
    exit(99);
}

UTEST(captain_exit, X_2_class_2)
{
    EXIT_CASE("x2");
    (void)class_index(2);
    exit(99);
}

UTEST(captain_exit, X_3_class_11)
{
    EXIT_CASE("x3");
    (void)class_index(0x11);
    exit(99);
}

UTEST(captain_exit, X_4_class_41)
{
    EXIT_CASE("x4");
    (void)class_index(0x41);
    exit(99);
}

UTEST(captain_exit, X_5_class_80)
{
    EXIT_CASE("x5");
    (void)class_index(0x80);
    exit(99);
}

UTEST(captain_exit, X_6_class_minus_1)
{
    EXIT_CASE("x6");
    (void)class_index(-1);
    exit(99);
}

// X-7: a whole creation without PORT20.ROL: error_exit(465h).
UTEST(captain_exit, X_7_no_port20)
{
    EXIT_CASE("x7");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/PORT20.ROL", fx.current);
    ASSERT_TRUE(host_remove_tree(path));
    sch_run(&STD);
    (void)captain_create();
    exit(99);
}

// X-8: a folder DEFAULT.CRW: error_exit(474h).
UTEST(captain_exit, X_8_crw_folder)
{
    EXIT_CASE("x8");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRW", fx.current);
    ASSERT_TRUE(host_make_dirs(path));
    sch_run(&STD);
    (void)captain_create();
    exit(99);
}

// X-9: a folder DEFAULT.PIM: error_exit(4A5h).
UTEST(captain_exit, X_9_pim_folder)
{
    EXIT_CASE("x9");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", fx.current);
    ASSERT_TRUE(host_make_dirs(path));
    sch_run(&STD);
    (void)captain_create();
    exit(99);
}

// X-10: captain_write_start_cargo with a folder DEFAULT.CRG: error_exit(3Bh).
UTEST(captain_exit, X_10_crg_folder)
{
    EXIT_CASE("x10");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRG", fx.current);
    ASSERT_TRUE(host_make_dirs(path));
    captain_write_start_cargo();
    exit(99);
}

// X-11: DEFAULT.PTY's captain name 26 bytes without a NUL, then CONTINUE: AD-9 (o) 3.
UTEST(captain_exit, X_11_name_without_nul)
{
    EXIT_CASE("x11");
    memcpy(fx_pty + NAME_AT, "abcdefghijklmnopqrstuvwxyz", NAME_LEN);
    ASSERT_TRUE(put(fx.current, "DEFAULT.PTY", fx_pty, sizeof fx_pty));
    step_key(scan_of('e'), -1);
    (void)captain_create();
    exit(99);
}

#else

// ---------------------------------------------------------------------------------- the model

// CP_107 C-1, C-4: the model's own copy of the binary's tables (SJ DGROUP 02E8-0399).
static const uint8_t M_PORTS[6] = {10, 20, 21, 30, 60, 70};
static const uint8_t M_ITEMS[6][8] = {{0x2D, 0xC5, 0xC3, 0x19, 0x2E, 0x20, 0x3C, 0x00},
                                      {0x25, 0x2E, 0xC6, 0xC4, 0xC7, 0x1A, 0x1F, 0x3C},
                                      {0x2D, 0xC5, 0xC3, 0x13, 0x31, 0xC8, 0xC9, 0x00},
                                      {0x24, 0xC7, 0x14, 0xC5, 0xC2, 0x3E, 0xC8, 0xC9},
                                      {0x25, 0xCA, 0x19, 0xC7, 0xC2, 0xCC, 0x3E, 0x00},
                                      {0xC7, 0x24, 0xCA, 0x17, 0xCB, 0x00, 0x00, 0x00}};
static const uint8_t M_READIED[6] = {5, 6, 5, 4, 4, 4};
static const char *const M_MALE[10] = {"",
                                       "GRENDAL",
                                       "LORIC BRIGHTSHIELD",
                                       "MORAN SILVERLEAF",
                                       "MELCAR THE WISE",
                                       "NORY GREYBEARD",
                                       "GROG STIFFBEARD",
                                       "SIR AERON",
                                       "STEPHAN LONGLEGS",
                                       "SOPA SWIFTFINGERS"};
static const char *const M_FEMALE[10] = {
    "",           "ERICA RAVENHAIR", "JASMINE BLOSSOM",   "JULIA VALADOR",    "MADAM MONA",
    "LADY ARINA", "EVA DULAC",       "CYSTAL CLOVERLEAF", "LATITIA LENDLOFT", "ROBIN SWIFTSAIL"};
static const uint8_t M_CLASSES[10] = {1, 1, 1, 0x20, 0x20, 0x20, 4, 8, 0x10, 0x40};
static const uint8_t M_ICONS[10] = {7, 7, 7, 0x0A, 0x0A, 0x0A, 9, 0x0C, 8, 0x0B};
static const uint8_t M_RACES[10] = {0, 2, 0, 4, 0, 0, 0, 0, 2, 1};

enum {
    CRW_N = 2 + 30 * CHARACTER_SIZE,
    PIM_N = 10 * 16 * ITEM_SIZE,
    CREW_PIM_N = 30 * 16 * ITEM_SIZE,
    CRG_N = 2 + 3 * CARGO_SIZE
};

// The choices of a creation as the records hold them.
typedef struct Choice {
    uint8_t cls, icon, align, race, gender;
    const char *typed; // the name typed after Ctrl+X, at most 25 letters; NULL: the old name
} Choice;

static uint8_t m_class(char c)
{
    switch (c) {
    case 'c':
        return 1;
    case 'f':
        return 4;
    case 'r':
        return 0x10;
    case 'p':
        return 8;
    case 'm':
        return 0x20;
    default:
        return 0x40;
    }
}

static uint8_t m_icon(char c)
{
    switch (c) {
    case 'c':
        return 7;
    case 'f':
        return 9;
    case 'r':
        return 8;
    case 'p':
        return 0x0C;
    case 'm':
        return 0x0A;
    default:
        return 0x0B;
    }
}

static const uint8_t M_ALIGNMENTS[9] = {9, 0x0A, 0x0C, 0x11, 0x12, 0x14, 0x21, 0x22, 0x24};

static uint8_t m_race(char c)
{
    static const char order[] = "hafged";
    return (uint8_t)(strchr(order, c) - order);
}

// A Spec's choices: the last digit and letter typed decide (disabled buttons ignore theirs).
static Choice choice_of(const Spec *s)
{
    Choice c;
    c.cls = m_class(s->cls);
    c.icon = m_icon(s->cls);
    size_t na = strlen(s->align);
    c.align = na == 0 ? 9 : M_ALIGNMENTS[s->align[na - 1] - '1'];
    c.race = m_race(s->race[strlen(s->race) - 1]);
    c.gender = s->gender == 'f' ? 1 : 0;
    c.typed = s->name;
    return c;
}

typedef struct Model {
    PARTY party;
    BorlandRand rng;
    int cleric_tn;    // the members' cleric re-rolls from true neutral
    int16_t d100[30]; // the sailors' gender draws
    uint8_t pty[PARTY_SIZE];
    uint8_t crw[CRW_N];
    uint8_t pim[PIM_N];
    uint8_t crew_pim[CREW_PIM_N];
    uint8_t crg[CRG_N];
    uint8_t rol[6][ROL_SIZE];
} Model;

static Model mdl;

static int m_row(uint8_t cls)
{
    switch (cls) {
    case 4:
        return 0;
    case 0x10:
        return 1;
    case 8:
        return 2;
    case 1:
        return 3;
    case 0x40:
        return 4;
    case 0x20:
        return 5;
    default:
        return -1;
    }
}

static void m_start_items(CHARACTER *ch)
{
    memset(ch->item_ids, 0, sizeof ch->item_ids);
    int row = m_row(ch->class_bits);
    for (int i = 0; row >= 0 && i < 8; i++) {
        ch->item_ids[i] = M_ITEMS[row][i];
    }
}

static int16_t m_d100(BorlandRand *r) { return (int16_t)((int32_t)brand_rand(r) * 100 / 32768); }

// CP_107 C-2's alignment roll.
static uint8_t m_align(uint8_t al, uint8_t *cls, BorlandRand *r, int *tn)
{
    uint8_t a = (uint8_t)(al & 0x38);
    int16_t k = (int16_t)((int32_t)brand_rand(r) * 3 / 32768);
    a = (uint8_t)(a | (k == 0 ? 1 : k == 1 ? 2 : 4));
    if (*cls == 1 && a == 0x12) {
        (*tn)++;
        a = m_d100(r) < 50 ? 0x11 : 0x14;
    }
    if (*cls == 0x40 && a == 9) {
        a = m_d100(r) < 50 ? 0x0A : 0x0C;
    }
    if (*cls == 0x10 && (a & 0x20) != 0) {
        *cls = 4;
    }
    if (*cls == 8 && a != 9) {
        *cls = 4;
    }
    return a;
}

// The name field after the input: the old name over zeros, the typed letters with their NUL over
// it, then a-z upper-cased up to the NUL.
static void m_name(char *field, const char *old, const char *typed)
{
    memset(field, 0, NAME_LEN);
    memcpy(field, old, strlen(old) + 1);
    if (typed != NULL) {
        size_t k = strlen(typed);
        memcpy(field, typed, k);
        field[k] = '\0';
    }
    for (int i = 0; i < NAME_LEN && field[i] != '\0'; i++) {
        if (field[i] >= 'a' && field[i] <= 'z') {
            field[i] = (char)(field[i] - 32);
        }
    }
}

// A .PIM item: the record of id at its 16-bit offset when the file holds it whole, flags bit 6
// added when readied; else zeros.
static void m_item(uint8_t *dst, const uint8_t *items, size_t n, int16_t id, bool readied)
{
    size_t off = (uint16_t)((uint16_t)id * ITEM_SIZE);
    if (off + ITEM_SIZE <= n) {
        memcpy(dst, items + off, ITEM_SIZE);
        if (readied) {
            dst[0x26] |= 0x40;
        }
    } else {
        memset(dst, 0, ITEM_SIZE);
    }
}

// CP_107 C-7 on the given inputs (pty NULL: no DEFAULT.PTY; rols the six reset ports' bytes).
static void m_run(Model *m, const Choice *c, uint32_t seed, const uint8_t *pty,
                  const uint8_t *items, size_t items_n, const uint8_t *cargo,
                  const uint8_t (*rols)[ROL_SIZE])
{
    uint8_t rec[PARTY_SIZE];
    memset(rec, 0, sizeof rec);
    if (pty != NULL) {
        memcpy(rec, pty, sizeof rec);
    }
    PARTY *p = &m->party;
    world_party_read(rec, p);
    CHARACTER old = p->crew[0];
    CHARACTER *cap = &p->crew[0];
    memset(cap, 0, sizeof *cap);
    cap->class_bits = c->cls;
    cap->icon = c->icon;
    cap->alignment = c->align;
    cap->race = c->race;
    cap->gender = c->gender;
    m_name(cap->name, old.name, c->typed);
    m->rng.seed = seed;
    m->cleric_tn = 0;
    cap->move = 0x0C;
    cap->attack_count = 1;
    cap->level = 5;
    char_roll(cap, &m->rng);
    p->unknown_12 = 0;
    p->sailor_chain = 0;
    p->unknown_1a = 0;
    cap->id = 1;
    cap->ac_bonus = 0;
    cap->attack_count = 1;
    cap->attacks[0].chance = 100;
    cap->attacks[0].flags_b = 0;
    cap->attacks[0].flags_a = 1;
    m_start_items(cap);
    for (int i = 1; i < 10; i++) {
        CHARACTER *mb = &p->crew[i];
        *mb = *cap;
        const char *nm = cap->gender == 0 ? M_MALE[i] : M_FEMALE[i];
        memcpy(mb->name, nm, strlen(nm) + 1);
        mb->class_bits = M_CLASSES[i];
        mb->icon = M_ICONS[i];
        mb->id = (int16_t)(i + 1);
        mb->xp = 0;
        mb->race = M_RACES[i];
        mb->alignment = i == 9 ? 0x0C : 9;
        if ((cap->alignment & 8) == 0) {
            mb->alignment = m_align(cap->alignment, &mb->class_bits, &m->rng, &m->cleric_tn);
        }
        m_start_items(mb);
        memset(mb->mage_memorized, 0, sizeof mb->mage_memorized);
        char_roll(mb, &m->rng);
    }
    int sum = cap->level * 10;
    p->sailor_count = 30;
    for (int i = 0; i < 6; i++) {
        memcpy(m->rol[i], rols[i], ROL_SIZE);
        m->rol[i][5] = 3;
        m->rol[i][0x0A] = 3;
        memset(m->rol[i] + 0x1A, 0, 12);
    }
    CHARACTER t;
    memset(&t, 0, sizeof t);
    t.attacks[0].chance = 100;
    t.attacks[0].damage.sides = 6;
    t.attacks[0].damage.count = 1;
    t.attacks[0].flags_a = 1;
    t.class_bits = 4;
    t.item_ids[0] = 0x23;
    t.item_ids[1] = 0x25;
    t.item_ids[2] = 0x1F;
    t.item_ids[3] = 0x3C;
    t.ac_bonus = 8;
    t.level = 2;
    t.move = 0x0C;
    t.attack_count = 1;
    t.icon = 0x0D;
    m->crw[0] = 30;
    m->crw[1] = 0;
    for (int i = 0; i < 30; i++) {
        sum += t.level;
        t.race = (uint8_t)((int32_t)brand_rand(&m->rng) * 6 / 32768);
        m->d100[i] = m_d100(&m->rng);
        t.gender = m->d100[i] > 89 ? 1 : 0;
        char nm[16];
        snprintf(nm, sizeof nm, "CREW %d", i);
        memcpy(t.name, nm, strlen(nm) + 1);
        memset(t.mage_memorized, 0, sizeof t.mage_memorized);
        char_roll(&t, &m->rng);
        world_character_write(&t, m->crw + 2 + (size_t)i * CHARACTER_SIZE);
    }
    p->avg_level = (uint8_t)(sum / 40);
    world_party_write(p, m->pty);
    for (int i = 0; i < 10; i++) {
        int row = m_row(p->crew[i].class_bits);
        for (int j = 0; j < 16; j++) {
            m_item(m->pim + ((size_t)i * 16 + (size_t)j) * ITEM_SIZE, items, items_n,
                   p->crew[i].item_ids[j], row >= 0 && j < M_READIED[row]);
        }
    }
    for (int i = 0; i < 30; i++) {
        for (int j = 0; j < 16; j++) {
            m_item(m->crew_pim + ((size_t)i * 16 + (size_t)j) * ITEM_SIZE, items, items_n,
                   t.item_ids[j], false);
        }
    }
    m->crg[0] = 3;
    m->crg[1] = 0;
    static const int ids[3] = {0x8A, 0x89, 0xAB};
    for (int i = 0; i < 3; i++) {
        memcpy(m->crg + 2 + i * CARGO_SIZE, cargo + (size_t)ids[i] * CARGO_SIZE, CARGO_SIZE);
    }
}

// The six reset ports' fixture bytes in the model's order.
static const uint8_t (*fx_rol6(void)) [ROL_SIZE] {
    static uint8_t six[6][ROL_SIZE];
    int k = 0;
    for (int p = 0; p < PORTS; p++) {
        if (PORT_NUMBERS[p] != 40) {
            memcpy(six[k++], fx_rol[p], ROL_SIZE);
        }
    }
    return (const uint8_t (*)[ROL_SIZE])six;
}

// The model on the fixture.
static void m_fixture(const Choice *c, uint32_t seed, bool pty)
{
    m_run(&mdl, c, seed, pty ? fx_pty : NULL, fx_items, sizeof fx_items, fx_cargo, fx_rol6());
}

// ---------------------------------------------------------------------------------- the files

// A file of the case, loaded (NULL when absent); free with host_free.
static uint8_t *load(const char *dir, const char *name, size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    *n = 0;
    return host_load_file(path, n);
}

static bool absent(const char *dir, const char *name)
{
    size_t n = 0;
    uint8_t *b = load(dir, name, &n);
    if (b != NULL) {
        host_free(b);
        fprintf(stderr, "%s is present\n", name);
        return false;
    }
    return true;
}

// The file holds exactly want[0..n-1], else its size and first difference on stderr.
static bool file_is(const char *dir, const char *name, const uint8_t *want, size_t n)
{
    size_t got = 0;
    uint8_t *b = load(dir, name, &got);
    bool ok = b != NULL && got == n && memcmp(b, want, n) == 0;
    if (!ok) {
        size_t at = 0;
        while (b != NULL && at < got && at < n && b[at] == want[at]) {
            at++;
        }
        fprintf(stderr, "%s: %zu bytes (want %zu), first difference at %zu\n", name,
                b != NULL ? got : (size_t)0, n, at);
    }
    if (b != NULL) {
        host_free(b);
    }
    return ok;
}

// The current game and the save folder as the fixture made them, nothing else written.
static bool current_unchanged(void)
{
    bool ok = file_is(fx.current, "DEFAULT.PTY", fx_pty, sizeof fx_pty) &&
              file_is(fx.current, "DEFAULT.GSF", fx_gsf, sizeof fx_gsf) &&
              file_is(fx.current, "CAPLOG.LOG", fx_caplog, sizeof fx_caplog) &&
              file_is(fx.current, "OPCREW.CRW", fx_opcrew, sizeof fx_opcrew) &&
              file_is(fx.save, "DEFAULT.NAM", fx_nam, sizeof fx_nam) &&
              absent(fx.current, "DEFAULT.CRW") && absent(fx.current, "DEFAULT.PIM") &&
              absent(fx.current, "CREW.PIM") && absent(fx.current, "DEFAULT.CRG");
    for (int p = 0; p < PORTS && ok; p++) {
        char name[16];
        ok = rol_name(p, name, sizeof name) && file_is(fx.current, name, fx_rol[p], ROL_SIZE);
    }
    return ok;
}

// g_party equals the given bytes through the codec.
static bool party_is(const uint8_t *want)
{
    static uint8_t got[PARTY_SIZE];
    world_party_write(&g_party, got);
    bool ok = memcmp(got, want, PARTY_SIZE) == 0;
    if (!ok) {
        size_t at = 0;
        while (got[at] == want[at]) {
            at++;
        }
        fprintf(stderr, "g_party differs at +%zXh: %02X, want %02X\n", at, got[at], want[at]);
    }
    return ok;
}

// The written files against the model: DEFAULT.PTY, .CRW, .PIM, CREW.PIM, DEFAULT.CRG, the six
// ports (PORT40 kept), the four deletions.
static bool files_are_model(void)
{
    bool ok = file_is(fx.current, "DEFAULT.PTY", mdl.pty, PARTY_SIZE);
    ok = file_is(fx.current, "DEFAULT.CRW", mdl.crw, CRW_N) && ok;
    ok = file_is(fx.current, "DEFAULT.PIM", mdl.pim, PIM_N) && ok;
    ok = file_is(fx.current, "CREW.PIM", mdl.crew_pim, CREW_PIM_N) && ok;
    ok = file_is(fx.current, "DEFAULT.CRG", mdl.crg, CRG_N) && ok;
    int k = 0;
    for (int p = 0; p < PORTS; p++) {
        char name[16];
        rol_name(p, name, sizeof name);
        if (PORT_NUMBERS[p] == 40) {
            ok = file_is(fx.current, name, fx_rol[p], ROL_SIZE) && ok;
        } else {
            ok = file_is(fx.current, name, mdl.rol[k++], ROL_SIZE) && ok;
        }
    }
    ok = absent(fx.current, "DEFAULT.GSF") && absent(fx.current, "CAPLOG.LOG") &&
         absent(fx.current, "OPCREW.CRW") && absent(fx.save, "DEFAULT.NAM") && ok;
    return ok;
}

// ----------------------------------------------------------------------------------------- REF

// A screen's title as C-3 draws it.
static void ref_title(int16_t x, int16_t y, const char *s)
{
    gfx_set_color(0xBA);
    text_move_to((int16_t)(x + 1), (int16_t)(y + 1));
    text_draw(s);
    gfx_set_color(0x0F);
    text_move_to(x, y);
    text_draw(s);
}

static void ref_border(const char *name, int16_t x, int16_t y)
{
    uint8_t *b = msh_load(name);
    if (b == NULL) {
        exit(98);
    }
    msh_draw(b, x, y);
    mem_free_wrapper(b, NULL);
}

// A chain loaded, the ids disabled in order, drawn and freed.
static void ref_chain(const char *name, const int16_t *off, int n)
{
    GADGET *c = btn_load(name);
    for (int i = 0; i < n; i++) {
        gui_button_disable(c, off[i]);
    }
    gui_draw_controls(c);
    gui_controls_free(c);
}

// [DR-1.0.1 #138] The name input's state word in REF's picture 5: 0, or 1 (overwrite, which draws
// the underline in the second cursor colour).
static uint16_t ref_name_state;

// REF's pictures (CP_107 C-3), each from P: 0 the warning, 1 class, 2 alignment and 3 race (with
// cls's disables), 4 gender, 5 the name input holding name, 6 PLEASE WAIT, 7 option.pcx alone.
static void ref_screen(int which, uint8_t cls, const char *name)
{
    acts_n = 0; // REF's presents push nothing
    for (int i = 0; i < SCREEN; i++) {
        ref->bits[i] = pat(i % W, i / W);
    }
    drawbuf_select(ref);
    pcx_show("option.pcx");
    static const int16_t ALGN_OFF_CLERIC[1] = {0x18};
    static const int16_t ALGN_OFF_RANGER[6] = {0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C};
    static const int16_t ALGN_OFF_THIEF[1] = {0x14};
    static const int16_t RACE_OFF_PALADIN[5] = {0x15, 0x16, 0x17, 0x18, 0x19};
    static const int16_t RACE_OFF_RM[3] = {0x15, 0x17, 0x19};
    switch (which) {
    case 0:
        ref_border("medbrs", 0x64, 0x3C);
        ref_title(0x7C, 0x42, "WARNING! THIS OPTION");
        ref_title(0x7C, 0x4B, "DELETES YOUR PLAYER!!!");
        ref_chain("warn", NULL, 0);
        break;
    case 1:
        ref_border("smallbrs", 0x78, 0x2D);
        ref_title(0x90, 0x33, "SELECT CLASS");
        ref_chain("class", NULL, 0);
        break;
    case 2:
        ref_border("smallbrs", 0x6E, 0x23);
        ref_title(0x7C, 0x29, "SELECT ALIGNMENT");
        ref_chain("algn",
                  cls == 1      ? ALGN_OFF_CLERIC
                  : cls == 0x10 ? ALGN_OFF_RANGER
                  : cls == 0x40 ? ALGN_OFF_THIEF
                                : NULL,
                  cls == 1      ? 1
                  : cls == 0x10 ? 6
                  : cls == 0x40 ? 1
                                : 0);
        break;
    case 3:
        ref_border("smallbrs", 0x78, 0x2D);
        ref_title(0x90, 0x33, "SELECT RACE");
        ref_chain("race",
                  cls == 8                     ? RACE_OFF_PALADIN
                  : cls == 0x10 || cls == 0x20 ? RACE_OFF_RM
                                               : NULL,
                  cls == 8                     ? 5
                  : cls == 0x10 || cls == 0x20 ? 3
                                               : 0);
        break;
    case 4:
        ref_border("smallbrs", 0x78, 0x41);
        ref_title(0x90, 0x47, "SELECT GENDER");
        ref_chain("sex", NULL, 0);
        break;
    case 5: {
        ref_border("smallbrs", 0x78, 0x41);
        ref_title(0x90, 0x47, "ENTER NAME");
        char buf[NAME_LEN];
        memcpy(buf, name, NAME_LEN);
        GUI_INPUT in;
        memset(&in, 0, sizeof in);
        in.maxlen = 0x19;
        in.color = 1;
        in.cursor_color[0] = 2;
        in.cursor_color[1] = 4;
        in.unknown_c = 1;
        in.buf = buf;
        GADGET g;
        memset(&g, 0, sizeof g);
        g.id = 99;
        g.type = 3;
        g.x = 0x55;
        g.y = 0x69;
        g.w = 0xA0;
        g.h = 0x0B;
        g.color = 0xB5;
        g.flags = 1;
        g.state = ref_name_state; // [DR-1.0.1 #138]
        g.data = &in;
        // C-6: the input holds the keyboard (g_gui_state bit 0) before it is drawn, which gives
        // the underline the cursor colour.
        uint16_t state = g_gui_state;
        g_gui_state = (uint16_t)(g_gui_state | 1u);
        gui_draw_controls(&g);
        g_gui_state = state;
        break;
    }
    case 6:
        gui_status_box("PLEASE WAIT...", 0x0F, 0, 0);
        gfx_layer_free(g_gui_status_layer);
        g_gui_status_layer = NULL;
        g_timer_suspended = 0;
        mouse_show();
        break;
    default:
        break;
    }
    drawbuf_select(tgt);
}

// A snapshot against REF, the first difference on stderr.
static bool snap_is_ref(int n)
{
    if (!snaps[n].taken) {
        fprintf(stderr, "snapshot %d was not taken\n", n);
        return false;
    }
    for (int i = 0; i < SCREEN; i++) {
        if (snaps[n].tgt[i] != ref->bits[i]) {
            fprintf(stderr, "snapshot %d: first difference at (%d, %d): %02X, REF %02X\n", n, i % W,
                    i / W, snaps[n].tgt[i], ref->bits[i]);
            return false;
        }
    }
    return true;
}

static bool tgt_is_ref(void)
{
    for (int i = 0; i < SCREEN; i++) {
        if (tgt->bits[i] != ref->bits[i]) {
            fprintf(stderr, "target: first difference at (%d, %d): %02X, REF %02X\n", i % W, i / W,
                    tgt->bits[i], ref->bits[i]);
            return false;
        }
    }
    return true;
}

// ----------------------------------------------------------------------------- the runs

#define CASE_BEGIN(leaf)                                                                           \
    do {                                                                                           \
        ASSERT_TRUE(setup(leaf));                                                                  \
        scr_case();                                                                                \
    } while (0)

enum { SEED = 12345 };

// A whole creation of s on the case's fixture from seed: the model first (pty: DEFAULT.PTY is
// there), the keys, captain_create; its result, the stream against the model's and the live
// blocks balanced (all on stderr). Returns the result.
static int16_t whole_run(const Spec *s, uint32_t seed, bool pty, bool *ok)
{
    Choice c = choice_of(s);
    m_fixture(&c, seed, pty);
    sch_run(s);
    g_rand.seed = seed;
    size_t live = mem_test_live();
    int16_t r = captain_create();
    *ok = true;
    if (r != 1 || g_rand.seed != mdl.rng.seed || mem_test_live() != live) {
        fprintf(stderr, "run: result %d, seed %08X (model %08X), live %zu (before %zu)\n", r,
                (unsigned)g_rand.seed, (unsigned)mdl.rng.seed, mem_test_live(), live);
        *ok = false;
    }
    return r;
}

// A creation cancelled after the warning: 0, g_party DEFAULT.PTY decoded, the files unchanged, no
// draw, the borders left (live + 2).
static bool cancel_ok(int16_t r, size_t live)
{
    bool ok = r == 0 && g_rand.seed == SEED && mem_test_live() == live + 2;
    if (!ok) {
        fprintf(stderr, "cancel: result %d, seed %08X, live %zu (before %zu)\n", r,
                (unsigned)g_rand.seed, mem_test_live(), live);
    }
    return party_is(fx_pty) && current_unchanged() && ok;
}

// ----------------------------------------------------------------------------- brand_strupr

// BS-1: "`abz{" and every byte 20h-7Eh, 7Fh, 80h, E4h, FFh: only a-z change; s returned.
UTEST(captain, BS_1_bytes)
{
    char s[] = "`abz{";
    EXPECT_TRUE(brand_strupr(s) == s);
    EXPECT_STREQ("`ABZ{", s);
    unsigned char all[0x60 + 5];
    int n = 0;
    for (int c = 0x20; c <= 0x7F; c++) {
        all[n++] = (unsigned char)c;
    }
    all[n++] = 0x80u;
    all[n++] = 0xE4u;
    all[n++] = 0xFFu;
    all[n] = 0u;
    ASSERT_EQ(N(0x63), N(n));
    EXPECT_TRUE(brand_strupr((char *)all) == (char *)all);
    for (int i = 0; i < n; i++) {
        unsigned char was = i < 0x60    ? (unsigned char)(0x20 + i)
                            : i == 0x60 ? 0x80u
                            : i == 0x61 ? 0xE4u
                                        : 0xFFu;
        unsigned char want = was >= 'a' && was <= 'z' ? (unsigned char)(was - 32) : was;
        EXPECT_EQ(N(want), N(all[i]));
    }
}

// BS-2: "abc", "ab\0cd", "": the first and last letters; nothing after the NUL; the empty string.
UTEST(captain, BS_2_strings)
{
    char a[] = "abc";
    brand_strupr(a);
    EXPECT_STREQ("ABC", a);
    char b[] = {'a', 'b', '\0', 'c', 'd', '\0'};
    brand_strupr(b);
    EXPECT_EQ(0, memcmp(b, "AB\0cd", 6));
    char e[] = "";
    EXPECT_TRUE(brand_strupr(e) == e);
    EXPECT_EQ(N(0), N(e[0]));
}

// ------------------------------------------------------------------- class_index, start items

// CI-1: the six classes.
UTEST(captain, CI_1_six)
{
    static const int16_t cls[6] = {4, 0x10, 8, 1, 0x40, 0x20};
    for (int i = 0; i < 6; i++) {
        EXPECT_EQ(N(i), N(class_index(cls[i])));
    }
}

// A record with item ids 7777h and every other byte patterned, as its bytes.
static void si_record(CHARACTER *ch, uint8_t cls)
{
    uint8_t b[CHARACTER_SIZE];
    for (int i = 0; i < CHARACTER_SIZE; i++) {
        b[i] = (uint8_t)(i * 3 + 1);
    }
    world_character_read(b, ch);
    for (int i = 0; i < 16; i++) {
        ch->item_ids[i] = 0x7777;
    }
    ch->class_bits = cls;
}

// The record's bytes outside the item ids (+62h-+81h) equal before's.
static bool si_rest_kept(const CHARACTER *before, const CHARACTER *after)
{
    uint8_t a[CHARACTER_SIZE];
    uint8_t b[CHARACTER_SIZE];
    world_character_write(before, a);
    world_character_write(after, b);
    return memcmp(a, b, 0x62) == 0 && memcmp(a + 0x82, b + 0x82, CHARACTER_SIZE - 0x82) == 0;
}

// SI-1: each class: ids 0-7 the row (the 8th included), 8-15 zero, the rest kept.
UTEST(captain, SI_1_classes)
{
    static const uint8_t cls[6] = {4, 0x10, 8, 1, 0x40, 0x20};
    static const int16_t eighth[6] = {0, 0x3C, 0, 0xC9, 0, 0};
    for (int c = 0; c < 6; c++) {
        CHARACTER ch;
        si_record(&ch, cls[c]);
        CHARACTER before = ch;
        char_set_start_items(&ch);
        for (int i = 0; i < 8; i++) {
            EXPECT_EQ(N(M_ITEMS[c][i]), N(ch.item_ids[i]));
        }
        EXPECT_EQ(N(eighth[c]), N(ch.item_ids[7]));
        for (int i = 8; i < 16; i++) {
            EXPECT_EQ(N(0), N(ch.item_ids[i]));
        }
        EXPECT_TRUE(si_rest_kept(&before, &ch));
    }
}

// SI-2: classes 0, 2, 80h: the 16 ids zero, the rest kept.
UTEST(captain, SI_2_other_classes)
{
    static const uint8_t cls[3] = {0, 2, 0x80};
    for (int c = 0; c < 3; c++) {
        CHARACTER ch;
        si_record(&ch, cls[c]);
        CHARACTER before = ch;
        char_set_start_items(&ch);
        for (int i = 0; i < 16; i++) {
            EXPECT_EQ(N(0), N(ch.item_ids[i]));
        }
        EXPECT_TRUE(si_rest_kept(&before, &ch));
    }
}

// ----------------------------------------------------------------------- crew_alignment_roll

// rand's multiplier's inverse mod 2^32 (Newton's iteration).
static uint32_t rand_inverse(void)
{
    uint32_t a = 0x015A4E35u;
    uint32_t x = a;
    for (int i = 0; i < 5; i++) {
        x *= 2u - a * x;
    }
    return x;
}

// A stream whose next draws are v1, then v2 (v2 < 0: any), searched over the state after the
// first draw; false when none.
static bool state_for(int v1, int v2, BorlandRand *out)
{
    uint32_t inv = rand_inverse();
    for (uint32_t hb = 0; hb < 2; hb++) {
        for (uint32_t low = 0; low < 0x10000u; low++) {
            uint32_t next = (hb << 31) | ((uint32_t)v1 << 16) | low;
            BorlandRand r = {next};
            if (v2 >= 0 && brand_rand(&r) != v2) {
                continue;
            }
            out->seed = (next - 1u) * inv;
            return true;
        }
    }
    return false;
}

// One CA row: the stream built for (v1, v2), its draws asserted, then the roll against the
// expected alignment, class and draw count (CA-6: g_rand untouched, the stream advanced by n).
static bool ca_row(uint8_t al, uint8_t cls, int v1, int v2, uint8_t want, uint8_t want_cls,
                   int draws)
{
    BorlandRand rng;
    if (!state_for(v1, v2, &rng)) {
        fprintf(stderr, "no stream for %d, %d\n", v1, v2);
        return false;
    }
    BorlandRand check = rng;
    if (brand_rand(&check) != v1 || (v2 >= 0 && brand_rand(&check) != v2)) {
        fprintf(stderr, "the stream does not draw %d, %d\n", v1, v2);
        return false;
    }
    BorlandRand after = rng;
    for (int i = 0; i < draws; i++) {
        (void)brand_rand(&after);
    }
    g_rand.seed = 0xC0FFEEu;
    uint8_t c = cls;
    uint8_t got = crew_alignment_roll(al, &c, &rng);
    bool ok = got == want && c == want_cls && rng.seed == after.seed && g_rand.seed == 0xC0FFEEu;
    if (!ok) {
        fprintf(stderr, "roll(%02X, class %02X) on %d: %02X class %02X; want %02X class %02X\n", al,
                cls, v1, got, c, want, want_cls);
    }
    return ok;
}

// CA-1: 24h for a fighter on 10922, 10923, 21845, 21846: r 0, 1, 1, 2.
UTEST(captain, CA_1_thirds)
{
    EXPECT_TRUE(ca_row(0x24, 4, 10922, -1, 0x21, 4, 1));
    EXPECT_TRUE(ca_row(0x24, 4, 10923, -1, 0x22, 4, 1));
    EXPECT_TRUE(ca_row(0x24, 4, 21845, -1, 0x22, 4, 1));
    EXPECT_TRUE(ca_row(0x24, 4, 21846, -1, 0x24, 4, 1));
}

// CA-2: the mask 38h: E7h, 1Fh, 07h at r 0.
UTEST(captain, CA_2_mask)
{
    EXPECT_TRUE(ca_row(0xE7, 4, 0, -1, 0x21, 4, 1));
    EXPECT_TRUE(ca_row(0x1F, 4, 0, -1, 0x19, 4, 1));
    EXPECT_TRUE(ca_row(0x07, 4, 0, -1, 0x01, 4, 1));
}

// CA-3: a cleric at 10h with r 1 draws again: 16383 (49) LN, 16384 (50) CN; at r 0 and 2 one
// draw; a fighter at r 1 stays TN.
UTEST(captain, CA_3_cleric)
{
    EXPECT_TRUE(ca_row(0x10, 1, 16384, 16383, 0x11, 1, 2));
    EXPECT_TRUE(ca_row(0x10, 1, 16384, 16384, 0x14, 1, 2));
    EXPECT_TRUE(ca_row(0x10, 1, 0, -1, 0x11, 1, 1));
    EXPECT_TRUE(ca_row(0x10, 1, 32767, -1, 0x14, 1, 1));
    EXPECT_TRUE(ca_row(0x10, 4, 16384, -1, 0x12, 4, 1));
}

// CA-4: a thief at 08h with r 0 draws again: 16383 NG, 16384 CG; at r 1 one draw.
UTEST(captain, CA_4_thief)
{
    EXPECT_TRUE(ca_row(0x08, 0x40, 0, 16383, 0x0A, 0x40, 2));
    EXPECT_TRUE(ca_row(0x08, 0x40, 0, 16384, 0x0C, 0x40, 2));
    EXPECT_TRUE(ca_row(0x08, 0x40, 16384, -1, 0x0A, 0x40, 1));
}

// CA-5: the ranger at evil, neutral, good; the paladin at LG, NG and evil; a mage and a fighter at
// evil.
UTEST(captain, CA_5_classes)
{
    EXPECT_TRUE(ca_row(0x20, 0x10, 0, -1, 0x21, 4, 1));
    EXPECT_TRUE(ca_row(0x10, 0x10, 0, -1, 0x11, 0x10, 1));
    EXPECT_TRUE(ca_row(0x08, 0x10, 0, -1, 0x09, 0x10, 1));
    EXPECT_TRUE(ca_row(0x08, 8, 0, -1, 0x09, 8, 1));
    EXPECT_TRUE(ca_row(0x08, 8, 16384, -1, 0x0A, 4, 1));
    EXPECT_TRUE(ca_row(0x20, 8, 0, -1, 0x21, 4, 1));
    EXPECT_TRUE(ca_row(0x20, 0x20, 0, -1, 0x21, 0x20, 1));
    EXPECT_TRUE(ca_row(0x20, 4, 0, -1, 0x21, 4, 1));
}

// --------------------------------------------------------------------------- the start cargo

// CW-1: a longer old DEFAULT.CRG: 281 bytes, 3, records 8Ah, 89h, ABh in that order.
UTEST(captain, CW_1_start_cargo)
{
    CASE_BEGIN("cw1");
    uint8_t old[400];
    memset(old, 0xEE, sizeof old);
    ASSERT_TRUE(put(fx.current, "DEFAULT.CRG", old, sizeof old));
    captain_write_start_cargo();
    uint8_t want[CRG_N];
    want[0] = 3;
    want[1] = 0;
    memcpy(want + 2, fx_cargo + 0x8A * CARGO_SIZE, CARGO_SIZE);
    memcpy(want + 2 + CARGO_SIZE, fx_cargo + 0x89 * CARGO_SIZE, CARGO_SIZE);
    memcpy(want + 2 + 2 * CARGO_SIZE, fx_cargo + 0xAB * CARGO_SIZE, CARGO_SIZE);
    ASSERT_EQ(N(281), N(sizeof want));
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.CRG", want, sizeof want));
}

// ------------------------------------------------------------------------------ the cancels

// CC-1: the warning's EXIT, ESC and a right release: 0, g_party and every file unchanged, no draw,
// the live blocks balanced.
UTEST(captain, CC_1_warning_cancels)
{
    for (int k = 0; k < 3; k++) {
        CASE_BEGIN("cc1");
        memset(&g_party, 0x5A, sizeof g_party);
        PARTY before = g_party;
        uint64_t t = step();
        if (k == 0) {
            key(t, scan_of('x'));
        } else if (k == 1) {
            key(t, K_ESC);
        } else {
            right_release(t);
        }
        g_rand.seed = SEED;
        size_t live = mem_test_live();
        EXPECT_EQ(N(0), N(captain_create()));
        EXPECT_EQ(0, memcmp(&before, &g_party, sizeof g_party));
        EXPECT_EQ(N(SEED), N(g_rand.seed));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_TRUE(current_unchanged());
    }
}

// CC-2: the warning's picture.
UTEST(captain, CC_2_warning_picture)
{
    CASE_BEGIN("cc2");
    step_key(scan_of('x'), SNAP_WARN);
    EXPECT_EQ(N(0), N(captain_create()));
    ref_screen(0, 0, NULL);
    EXPECT_TRUE(snap_is_ref(SNAP_WARN));
}

// CC-3: cancel at the class, alignment (fighter), race, race (paladin) and gender screens, by ESC
// and by a right release.
UTEST(captain, CC_3_screen_cancels)
{
    static const Spec specs[5] = {{"", "", NULL, 'f', 'm'},
                                  {"1", "", NULL, 'f', 'm'},
                                  {"1", "h", NULL, 'f', 'm'},
                                  {"", "h", NULL, 'p', 'm'},
                                  {"1", "h", NULL, 'f', 'm'}};
    for (int k = 0; k < 10; k++) {
        int at = k / 2; // 0 class, 1 alignment, 2 race, 3 race (paladin), 4 gender
        CASE_BEGIN("cc3");
        const Spec *s = &specs[at];
        step_key(scan_of('e'), -1);
        if (at >= 1) {
            step_key(scan_of(s->cls), -1);
        }
        if (at == 2 || at == 4) {
            step_key(scan_of('1'), -1);
        }
        if (at == 4) {
            step_key(scan_of('h'), -1);
        }
        uint64_t t = step();
        if (k % 2 == 0) {
            key(t, K_ESC);
        } else {
            right_release(t);
        }
        g_rand.seed = SEED;
        size_t live = mem_test_live();
        int16_t r = captain_create();
        EXPECT_TRUE(cancel_ok(r, live));
    }
}

// CC-4: the name screen: F10, ESC (the box), then ESC, or a right release: 0, the captain put
// back, no read of the freed chain (AD-9 (o) 1; ASan clean), live + 2.
UTEST(captain, CC_4_name_cancel_after_f10)
{
    for (int k = 0; k < 2; k++) {
        CASE_BEGIN("cc4");
        sch_screens(&STD);
        step_key(K_F10, -1);
        step_key(K_ESC, -1);
        uint64_t t = step();
        if (k == 0) {
            key(t, K_ESC);
        } else {
            right_release(t);
        }
        g_rand.seed = SEED;
        size_t live = mem_test_live();
        int16_t r = captain_create();
        EXPECT_TRUE(cancel_ok(r, live));
        EXPECT_EQ(N(0), N(g_gui_state));
        EXPECT_TRUE(g_gui_active == NULL);
    }
}

// CC-5: the name screen's ESC without F10 accepts the name: a whole creation.
UTEST(captain, CC_5_name_esc_accepts)
{
    CASE_BEGIN("cc5");
    Spec s = STD;
    s.name = NULL;
    Choice c = choice_of(&s);
    m_fixture(&c, SEED, true);
    sch_screens(&s);
    step_key(K_ESC, -1);
    g_rand.seed = SEED;
    EXPECT_EQ(N(1), N(captain_create()));
    EXPECT_EQ(N(mdl.rng.seed), N(g_rand.seed));
    EXPECT_STREQ("TRACER~X", g_party.crew[0].name);
    EXPECT_TRUE(files_are_model());
}

// ------------------------------------------------------------------------------ the choices

// CC-6: each class with a good alignment: class_bits and icon; the paladin has no alignment screen
// (its next key H is race's) and is LG.
UTEST(captain, CC_6_classes)
{
    static const char cls[6] = {'c', 'f', 'r', 'p', 'm', 't'};
    static const uint8_t bits[6] = {1, 4, 0x10, 8, 0x20, 0x40};
    static const uint8_t icons[6] = {7, 9, 8, 0x0C, 0x0A, 0x0B};
    for (int i = 0; i < 6; i++) {
        CASE_BEGIN("cc6");
        Spec s = STD;
        s.cls = cls[i];
        s.align = cls[i] == 'p' ? "" : cls[i] == 't' ? "2" : "1";
        bool ok = false;
        EXPECT_EQ(N(1), N(whole_run(&s, SEED, true, &ok)));
        EXPECT_TRUE(ok);
        EXPECT_EQ(N(bits[i]), N(g_party.crew[0].class_bits));
        EXPECT_EQ(N(icons[i]), N(g_party.crew[0].icon));
        EXPECT_EQ(N(cls[i] == 'p' ? 9 : cls[i] == 't' ? 0x0A : 9), N(g_party.crew[0].alignment));
        EXPECT_EQ(N(0), N(g_party.crew[0].race));
        EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", mdl.pty, PARTY_SIZE));
    }
}

// CC-7: a fighter with each of 1-9.
UTEST(captain, CC_7_alignments)
{
    static const uint8_t want[9] = {9, 0x0A, 0x0C, 0x11, 0x12, 0x14, 0x21, 0x22, 0x24};
    static const char *const digits[9] = {"1", "2", "3", "4", "5", "6", "7", "8", "9"};
    for (int i = 0; i < 9; i++) {
        CASE_BEGIN("cc7");
        Spec s = STD;
        s.align = digits[i];
        bool ok = false;
        EXPECT_EQ(N(1), N(whole_run(&s, SEED, true, &ok)));
        EXPECT_TRUE(ok);
        EXPECT_EQ(N(want[i]), N(g_party.crew[0].alignment));
        EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", mdl.pty, PARTY_SIZE));
    }
}

// CC-8: disabled alignments: a cleric's 5 then 4, a ranger's 4-9 then 3, a thief's 1 then 2; the
// pictures with the disables.
UTEST(captain, CC_8_disabled_alignments)
{
    static const Spec specs[3] = {
        {"54", "h", NULL, 'c', 'm'}, {"4567893", "h", NULL, 'r', 'm'}, {"12", "h", NULL, 't', 'm'}};
    static const uint8_t want[3] = {0x11, 0x0C, 0x0A};
    for (int i = 0; i < 3; i++) {
        CASE_BEGIN("cc8");
        bool ok = false;
        EXPECT_EQ(N(1), N(whole_run(&specs[i], SEED, true, &ok)));
        EXPECT_TRUE(ok);
        EXPECT_EQ(N(want[i]), N(g_party.crew[0].alignment));
        ref_screen(2, m_class(specs[i].cls), NULL);
        EXPECT_TRUE(snap_is_ref(SNAP_ALGN));
    }
}

// CC-9: the races H A F G E D; a paladin's A F G E D then H; a ranger's and a mage's A G D then F;
// the pictures with the disables.
UTEST(captain, CC_9_races)
{
    static const char *const races[6] = {"h", "a", "f", "g", "e", "d"};
    for (int i = 0; i < 6; i++) {
        CASE_BEGIN("cc9");
        Spec s = STD;
        s.race = races[i];
        bool ok = false;
        EXPECT_EQ(N(1), N(whole_run(&s, SEED, true, &ok)));
        EXPECT_TRUE(ok);
        EXPECT_EQ(N(i), N(g_party.crew[0].race));
    }
    static const Spec specs[3] = {{"", "afgedh", NULL, 'p', 'm'},
                                  {"1", "agdf", NULL, 'r', 'm'},
                                  {"1", "agdf", NULL, 'm', 'm'}};
    static const uint8_t want[3] = {0, 2, 2};
    for (int i = 0; i < 3; i++) {
        CASE_BEGIN("cc9");
        bool ok = false;
        EXPECT_EQ(N(1), N(whole_run(&specs[i], SEED, true, &ok)));
        EXPECT_TRUE(ok);
        EXPECT_EQ(N(want[i]), N(g_party.crew[0].race));
        ref_screen(3, m_class(specs[i].cls), NULL);
        EXPECT_TRUE(snap_is_ref(SNAP_RACE));
    }
}

// CC-10: F and M: the gender and the members' names.
UTEST(captain, CC_10_gender)
{
    for (int i = 0; i < 2; i++) {
        CASE_BEGIN("cc10");
        Spec s = STD;
        s.gender = i == 0 ? 'f' : 'm';
        bool ok = false;
        EXPECT_EQ(N(1), N(whole_run(&s, SEED, true, &ok)));
        EXPECT_TRUE(ok);
        EXPECT_EQ(N(i == 0 ? 1 : 0), N(g_party.crew[0].gender));
        EXPECT_STREQ(i == 0 ? "ERICA RAVENHAIR" : "GRENDAL", g_party.crew[1].name);
        EXPECT_STREQ(i == 0 ? "ROBIN SWIFTSAIL" : "SOPA SWIFTFINGERS", g_party.crew[9].name);
        EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", mdl.pty, PARTY_SIZE));
    }
}

// CC-11: Enter at once: the old name upper-cased, zeros after its NUL.
UTEST(captain, CC_11_old_name)
{
    CASE_BEGIN("cc11");
    Spec s = STD;
    s.name = NULL;
    bool ok = false;
    EXPECT_EQ(N(1), N(whole_run(&s, SEED, true, &ok)));
    EXPECT_TRUE(ok);
    EXPECT_STREQ("TRACER~X", g_party.crew[0].name);
    for (int i = 8; i < NAME_LEN; i++) {
        EXPECT_EQ(N(0), N(g_party.crew[0].name[i]));
    }
}

// CC-12: Ctrl+X and 25 letters, then 26: 25 kept, the 26th refused (maxlen 25).
UTEST(captain, CC_12_name_length)
{
    static const char *const typed[2] = {"abcdefghijklmnopqrstuvwxy", "abcdefghijklmnopqrstuvwxyz"};
    for (int i = 0; i < 2; i++) {
        CASE_BEGIN("cc12");
        Spec s = STD;
        s.name = typed[i];
        Choice c = choice_of(&s);
        c.typed = typed[0];
        m_fixture(&c, SEED, true);
        sch_run(&s);
        g_rand.seed = SEED;
        EXPECT_EQ(N(1), N(captain_create()));
        EXPECT_EQ(N(mdl.rng.seed), N(g_rand.seed));
        EXPECT_STREQ("ABCDEFGHIJKLMNOPQRSTUVWXY", g_party.crew[0].name);
        EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", mdl.pty, PARTY_SIZE));
    }
}

// The MDA label's pixel of a button at (x, y), w x h (1 x 1, centred: gui.c's label load).
static uint8_t mda_px(int n, int x, int y, int w, int h)
{
    return snaps[n].tgt[(y + h / 2) * W + x + w / 2];
}

// CC-13: button_anims 1, then 0, on the MDA variant: the class label's frame moves each pass, or
// stays at the key frame; the gender label never moves.
UTEST(captain, CC_13_anims)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(setup_with("cc13", true));
        scr_case();
        g_prefs.button_anims = (uint8_t)(k == 0 ? 1 : 0);
        step_key(scan_of('e'), -1);
        uint64_t t = step();
        snap(t - 80 * MS, 7, A_SNAP);
        snap(t - 10 * MS, 8, A_SNAP);
        key(t, scan_of('f'));
        step_key(scan_of('1'), -1);
        step_key(scan_of('h'), -1);
        t = step();
        snap(t - 80 * MS, 9, A_SNAP);
        snap(t - 10 * MS, SNAP_SEX, A_SNAP);
        key(t, K_ESC);
        g_rand.seed = SEED;
        EXPECT_EQ(N(0), N(captain_create()));
        ASSERT_TRUE(snaps[7].taken && snaps[8].taken && snaps[9].taken && snaps[SNAP_SEX].taken);
        uint8_t a = mda_px(7, 90, 70, 48, 38);
        uint8_t b = mda_px(8, 90, 70, 48, 38);
        if (k == 0) {
            EXPECT_NE(N(a), N(b));
            EXPECT_GT(N(a), N(MDA_KEY));
            EXPECT_GT(N(b), N(MDA_KEY));
        } else {
            EXPECT_EQ(N(MDA_KEY), N(a));
            EXPECT_EQ(N(MDA_KEY), N(b));
        }
        EXPECT_EQ(N(MDA_KEY), N(mda_px(9, 108, 93, 54, 42)));
        EXPECT_EQ(N(MDA_KEY), N(mda_px(SNAP_SEX, 108, 93, 54, 42)));
    }
}

// CC-14: the class, alignment, race, gender and name pictures, PLEASE WAIT, and the screen after
// the box (CC-23).
UTEST(captain, CC_14_pictures)
{
    CASE_BEGIN("cc14");
    bool ok = false;
    EXPECT_EQ(N(1), N(whole_run(&STD, SEED, true, &ok)));
    EXPECT_TRUE(ok);
    char old[NAME_LEN];
    memset(old, 0, sizeof old);
    memcpy(old, "tracer~x", 9);
    static const int which[6] = {1, 2, 3, 4, 5, 6};
    static const int snap_n[6] = {SNAP_CLASS, SNAP_ALGN, SNAP_RACE, SNAP_SEX, SNAP_NAME, SNAP_WAIT};
    for (int i = 0; i < 6; i++) {
        ref_screen(which[i], 4, old);
        EXPECT_TRUE(snap_is_ref(snap_n[i]));
    }
    ref_screen(7, 4, NULL);
    EXPECT_TRUE(tgt_is_ref());
}

// [DR-1.0.1 #138] CC-25: Tab at the name toggles overwrite, whose underline takes the input's
// second cursor colour, 4 (C-6: cursor colours 2, 4): the picture is REF's name input with state 1
// (the audit's DEL-17dd78a0).
UTEST(captain, CC_25_overwrite_cursor)
{
    CASE_BEGIN("cc25");
    Spec s = STD;
    s.name = NULL;
    Choice c = choice_of(&s);
    m_fixture(&c, SEED, true);
    sch_screens(&s);
    uint64_t t = step();
    key(t, 0x0F); // Tab: code 9, gui_input_edit's overwrite toggle
    snap(t + 50 * MS, 7, A_SNAP);
    step_key(K_ENTER, -1);
    g_rand.seed = SEED;
    EXPECT_EQ(N(1), N(captain_create()));
    char old[NAME_LEN];
    memset(old, 0, sizeof old);
    memcpy(old, "tracer~x", 9);
    ref_name_state = 1;
    ref_screen(5, 4, old);
    ref_name_state = 0;
    EXPECT_TRUE(snap_is_ref(7));
    // The oracle can fail: the first colour's underline is another picture.
    ref_screen(5, 4, old);
    EXPECT_FALSE(snap_is_ref(7));
}

// [DR-1.0.1 #138] A snapshot's cursor save-under equals REF over its rectangle, the first
// difference on stderr.
static bool saved_is_ref(const Snap *s)
{
    const RECT *r = &s->cursor_rect;
    int sw = r->x2 - r->x1 + 1;
    for (int y = r->y1; y <= r->y2; y++) {
        for (int x = r->x1; x <= r->x2; x++) {
            uint8_t saved = s->cursor_save[(y - r->y1) * sw + (x - r->x1)];
            if (saved != ref->bits[y * W + x]) {
                fprintf(stderr, "saved (%d, %d): %02X, REF %02X\n", x, y, saved,
                        ref->bits[y * W + x]);
                return false;
            }
        }
    }
    return true;
}

// [DR-1.0.1 #138] CC-26: with the mouse shown over the titles' place, the name screen starts by
// erasing the gender screen's cursor (C-3), so the cursor drawn on the name screen saves the name
// screen's own pixels (REF's picture 5), not the gender screen's (the audit's DEL-88409579).
UTEST(captain, CC_26_cursor_erased_before_name)
{
    CASE_BEGIN("cc26");
    Spec s = STD;
    s.name = NULL;
    Choice c = choice_of(&s);
    m_fixture(&c, SEED, true);
    g_mouse_hide_count = 0; // the title leaves the mouse shown
    g_mouse_activity = 1;
    g_mouse_x = 0x90; // the gender's and the name's titles, both at (90h, 47h)
    g_mouse_y = 0x47;
    sch_screens(&s);
    step_key(K_ENTER, 7);
    g_rand.seed = SEED;
    EXPECT_EQ(N(1), N(captain_create()));
    ASSERT_TRUE(snaps[7].taken);
    ASSERT_TRUE(snaps[7].cursor_drawn);
    const RECT *r = &snaps[7].cursor_rect;
    EXPECT_EQ(0x90, N(r->x1));
    EXPECT_EQ(0x47, N(r->y1));
    char old[NAME_LEN];
    memset(old, 0, sizeof old);
    memcpy(old, "tracer~x", 9);
    g_mouse_present = 0; // REF is drawn with no cursor
    ref_screen(5, 4, old);
    EXPECT_TRUE(saved_is_ref(&snaps[7]));
    // The oracle can fail: the gender screen differs from the name screen under the cursor.
    ref_screen(4, 4, NULL);
    EXPECT_FALSE(saved_is_ref(&snaps[7]));
    g_mouse_present = 1;
}

// --------------------------------------------------------------------------------- the files

// CC-15: the four deletions; with none present, the same run.
UTEST(captain, CC_15_deletions)
{
    for (int k = 0; k < 2; k++) {
        CASE_BEGIN("cc15");
        if (k == 1) {
            char path[PATH_LEN];
            static const char *const names[3] = {"DEFAULT.GSF", "CAPLOG.LOG", "OPCREW.CRW"};
            for (int i = 0; i < 3; i++) {
                snprintf(path, sizeof path, "%s/%s", fx.current, names[i]);
                ASSERT_TRUE(host_remove_tree(path));
            }
            snprintf(path, sizeof path, "%s/DEFAULT.NAM", fx.save);
            ASSERT_TRUE(host_remove_tree(path));
        }
        bool ok = false;
        EXPECT_EQ(N(1), N(whole_run(&STD, SEED, true, &ok)));
        EXPECT_TRUE(ok);
        EXPECT_TRUE(absent(fx.current, "DEFAULT.GSF"));
        EXPECT_TRUE(absent(fx.current, "CAPLOG.LOG"));
        EXPECT_TRUE(absent(fx.current, "OPCREW.CRW"));
        EXPECT_TRUE(absent(fx.save, "DEFAULT.NAM"));
        EXPECT_TRUE(files_are_model());
    }
}

// CC-16: the six ledgers (+05, +0A 3, +1A-+25 0; PORT70 the last), PORT40 kept, g_sprintf_buf.
UTEST(captain, CC_16_ledgers)
{
    CASE_BEGIN("cc16");
    bool ok = false;
    EXPECT_EQ(N(1), N(whole_run(&STD, SEED, true, &ok)));
    EXPECT_TRUE(ok);
    for (int p = 0; p < PORTS; p++) {
        char name[16];
        rol_name(p, name, sizeof name);
        uint8_t want[ROL_SIZE];
        memcpy(want, fx_rol[p], ROL_SIZE);
        if (PORT_NUMBERS[p] != 40) {
            want[5] = 3;
            want[0x0A] = 3;
            memset(want + 0x1A, 0, 12);
        }
        EXPECT_TRUE(file_is(fx.current, name, want, ROL_SIZE));
    }
    EXPECT_STREQ("port70.rol", g_sprintf_buf);
}

// CC-17: DEFAULT.CRW: 15,722 bytes, 30, CREW 0-CREW 29, every sailor after the first with the
// first's experience; a seed whose gender draws include 89 (male) and 90 (female).
UTEST(captain, CC_17_crew)
{
    Choice c = choice_of(&STD);
    uint32_t seed = 0;
    int at89 = -1;
    int at90 = -1;
    for (uint32_t s = 1; s <= 2000u && seed == 0; s++) {
        m_fixture(&c, s, true);
        at89 = -1;
        at90 = -1;
        for (int i = 0; i < 30; i++) {
            if (mdl.d100[i] == 89) {
                at89 = i;
            }
            if (mdl.d100[i] == 90) {
                at90 = i;
            }
        }
        if (at89 >= 0 && at90 >= 0) {
            seed = s;
        }
    }
    ASSERT_NE(N(0), N(seed));
    CASE_BEGIN("cc17");
    bool ok = false;
    EXPECT_EQ(N(1), N(whole_run(&STD, seed, true, &ok)));
    EXPECT_TRUE(ok);
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.CRW", mdl.crw, CRW_N));
    size_t n = 0;
    uint8_t *b = load(fx.current, "DEFAULT.CRW", &n);
    ASSERT_TRUE(b != NULL);
    ASSERT_EQ(N(15722), N(n));
    EXPECT_EQ(N(30), N(b[0] | (b[1] << 8)));
    CHARACTER first;
    world_character_read(b + 2, &first);
    EXPECT_NE(N(0), N(first.xp));
    for (int i = 0; i < 30; i++) {
        CHARACTER ch;
        world_character_read(b + 2 + (size_t)i * CHARACTER_SIZE, &ch);
        char want[16];
        snprintf(want, sizeof want, "CREW %d", i);
        EXPECT_STREQ(want, ch.name);
        EXPECT_EQ(N(first.xp), N(ch.xp));
        EXPECT_EQ(N(4), N(ch.class_bits));
        EXPECT_EQ(N(2), N(ch.level));
        if (i == at89) {
            EXPECT_EQ(N(0), N(ch.gender));
        }
        if (i == at90) {
            EXPECT_EQ(N(1), N(ch.gender));
        }
    }
    host_free(b);
}

// CC-18: a 25-letter name: DEFAULT.PTY as the model; the header kept but C-7's fields; 30 sailors,
// average level 2; members' ids 2-10, their names over the captain's (its tail kept), alignment 9
// and member 9's 0Ch.
UTEST(captain, CC_18_party)
{
    CASE_BEGIN("cc18");
    Spec s = STD;
    s.name = "abcdefghijklmnopqrstuvwxy";
    bool ok = false;
    EXPECT_EQ(N(1), N(whole_run(&s, SEED, true, &ok)));
    EXPECT_TRUE(ok);
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", mdl.pty, PARTY_SIZE));
    PARTY fixture;
    world_party_read(fx_pty, &fixture);
    EXPECT_EQ(N(fixture.unknown_00), N(g_party.unknown_00));
    EXPECT_EQ(N(fixture.crew_alive), N(g_party.crew_alive));
    EXPECT_EQ(0, memcmp(fixture.crew_positions, g_party.crew_positions, 6));
    EXPECT_EQ(N(0), N(g_party.unknown_12));
    EXPECT_EQ(N(0), N(g_party.sailor_chain));
    EXPECT_EQ(N(0), N(g_party.unknown_1a));
    EXPECT_EQ(N(30), N(g_party.sailor_count));
    EXPECT_EQ(N(2), N(g_party.avg_level));
    for (int i = 1; i < 10; i++) {
        const CHARACTER *m = &g_party.crew[i];
        EXPECT_EQ(N(i + 1), N(m->id));
        EXPECT_STREQ(M_MALE[i], m->name);
        size_t len = strlen(M_MALE[i]);
        EXPECT_EQ(0, memcmp(m->name + len + 1, g_party.crew[0].name + len + 1, NAME_LEN - len - 1));
        EXPECT_EQ(N(i == 9 ? 0x0C : 9), N(m->alignment));
        EXPECT_EQ(N(M_CLASSES[i]), N(m->class_bits));
    }
    EXPECT_EQ(N('Y'), N(g_party.crew[9].name[24]));
}

// CC-19: an LN and an LE captain: the members' alignments by the model's roll; a cleric's TN
// re-roll in the LN run; members 7 and 8 fighters in the LE run, with the fighter's items, 5
// readied.
UTEST(captain, CC_19_not_good)
{
    Spec ln = STD;
    ln.align = "4";
    Choice c = choice_of(&ln);
    uint32_t seed = 0;
    for (uint32_t s = 1; s <= 200u && seed == 0; s++) {
        m_fixture(&c, s, true);
        if (mdl.cleric_tn > 0) {
            seed = s;
        }
    }
    ASSERT_NE(N(0), N(seed));
    CASE_BEGIN("cc19");
    bool ok = false;
    EXPECT_EQ(N(1), N(whole_run(&ln, seed, true, &ok)));
    EXPECT_TRUE(ok);
    EXPECT_GT(N(mdl.cleric_tn), N(0));
    EXPECT_TRUE(files_are_model());
    for (int i = 1; i < 10; i++) {
        EXPECT_EQ(N(mdl.party.crew[i].alignment), N(g_party.crew[i].alignment));
        EXPECT_NE(N(0x12), N(i <= 2 ? g_party.crew[i].alignment : 0));
    }

    CASE_BEGIN("cc19");
    Spec le = STD;
    le.align = "7";
    EXPECT_EQ(N(1), N(whole_run(&le, SEED, true, &ok)));
    EXPECT_TRUE(ok);
    EXPECT_TRUE(files_are_model());
    for (int i = 7; i <= 8; i++) {
        EXPECT_EQ(N(4), N(g_party.crew[i].class_bits));
        for (int j = 0; j < 8; j++) {
            EXPECT_EQ(N(M_ITEMS[0][j]), N(g_party.crew[i].item_ids[j]));
        }
    }
    size_t n = 0;
    uint8_t *pim = load(fx.current, "DEFAULT.PIM", &n);
    ASSERT_TRUE(pim != NULL);
    ASSERT_EQ(N(PIM_N), N(n));
    for (int i = 7; i <= 8; i++) {
        EXPECT_NE(N(0), N(pim[((size_t)i * 16 + 4) * ITEM_SIZE + 0x26] & 0x40));
        EXPECT_EQ(N(0), N(pim[((size_t)i * 16 + 5) * ITEM_SIZE + 0x26] & 0x40));
    }
    host_free(pim);
}

// CC-20: DEFAULT.PIM: 21,760 bytes as the model; bit 6 at slot N - 1 and not N for every class;
// record 3Ch's own bit 6 kept; member 9's slot 15.
UTEST(captain, CC_20_party_items)
{
    CASE_BEGIN("cc20");
    bool ok = false;
    EXPECT_EQ(N(1), N(whole_run(&STD, SEED, true, &ok)));
    EXPECT_TRUE(ok);
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.PIM", mdl.pim, PIM_N));
    size_t n = 0;
    uint8_t *pim = load(fx.current, "DEFAULT.PIM", &n);
    ASSERT_TRUE(pim != NULL);
    ASSERT_EQ(N(21760), N(n));
    // One member of each class: cleric 1, mage 3, fighter 6, paladin 7, ranger 8, thief 9.
    static const int member[6] = {1, 3, 6, 7, 8, 9};
    static const int readied[6] = {4, 4, 5, 5, 6, 4};
    for (int k = 0; k < 6; k++) {
        const uint8_t *row = pim + (size_t)member[k] * 16 * ITEM_SIZE;
        int nr = readied[k];
        EXPECT_NE(N(0), N(row[(size_t)(nr - 1) * ITEM_SIZE + 0x26] & 0x40));
        EXPECT_EQ(N(0), N(row[(size_t)nr * ITEM_SIZE + 0x26] & 0x40));
        // The rest of the readied record is items.itm's.
        int16_t id = g_party.crew[member[k]].item_ids[nr - 1];
        EXPECT_EQ(
            0, memcmp(row + (size_t)(nr - 1) * ITEM_SIZE, fx_items + (size_t)id * ITEM_SIZE, 0x26));
        EXPECT_EQ(N(fx_items[(size_t)id * ITEM_SIZE + 0x26] | 0x40),
                  N(row[(size_t)(nr - 1) * ITEM_SIZE + 0x26]));
    }
    // The fighter captain's slot 6 holds record 3Ch with its own bit 6, past the readied five.
    EXPECT_EQ(N(fx_items[0x3C * ITEM_SIZE + 0x26]), N(pim[6 * ITEM_SIZE + 0x26]));
    EXPECT_NE(N(0), N(pim[6 * ITEM_SIZE + 0x26] & 0x40));
    // Member 9's slot 15: record 0, not readied.
    EXPECT_EQ(0, memcmp(pim + (9 * 16 + 15) * ITEM_SIZE, fx_items, ITEM_SIZE));
    host_free(pim);
}

// CC-21: ITEMS.ITM ending inside record C5h: ids from C5h zeros without bit 6; C4h read whole.
UTEST(captain, CC_21_short_items)
{
    CASE_BEGIN("cc21");
    size_t n = 0xC5 * ITEM_SIZE + 0x40;
    ASSERT_TRUE(put(fx.game, "ITEMS.ITM", fx_items, n));
    ASSERT_TRUE(content_set_installation(fx.game));
    Choice c = choice_of(&STD);
    m_run(&mdl, &c, SEED, fx_pty, fx_items, n, fx_cargo, fx_rol6());
    sch_run(&STD);
    g_rand.seed = SEED;
    EXPECT_EQ(N(1), N(captain_create()));
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.PIM", mdl.pim, PIM_N));
    size_t got = 0;
    uint8_t *pim = load(fx.current, "DEFAULT.PIM", &got);
    ASSERT_TRUE(pim != NULL);
    ASSERT_EQ(N(PIM_N), N(got));
    static const uint8_t zero[ITEM_SIZE] = {0};
    // The fighter captain's slot 1 is C5h: zeros, no bit 6 though readied.
    EXPECT_EQ(0, memcmp(pim + 1 * ITEM_SIZE, zero, ITEM_SIZE));
    // The ranger (member 8) has C4h at slot 3: whole, readied.
    const uint8_t *r = pim + (8 * 16 + 3) * ITEM_SIZE;
    EXPECT_EQ(0, memcmp(r, fx_items + 0xC4 * ITEM_SIZE, 0x26));
    EXPECT_EQ(N(fx_items[0xC4 * ITEM_SIZE + 0x26] | 0x40), N(r[0x26]));
    host_free(pim);
}

// CC-22: CREW.PIM: 65,280 bytes, per sailor 23h, 25h, 1Fh, 3Ch, then record 0 twelve times, no bit
// added; with a folder named CREW.PIM, no exit and DEFAULT.CRG written.
UTEST(captain, CC_22_crew_items)
{
    CASE_BEGIN("cc22");
    bool ok = false;
    EXPECT_EQ(N(1), N(whole_run(&STD, SEED, true, &ok)));
    EXPECT_TRUE(ok);
    EXPECT_TRUE(file_is(fx.current, "CREW.PIM", mdl.crew_pim, CREW_PIM_N));
    size_t n = 0;
    uint8_t *b = load(fx.current, "CREW.PIM", &n);
    ASSERT_TRUE(b != NULL);
    ASSERT_EQ(N(65280), N(n));
    static const int ids[4] = {0x23, 0x25, 0x1F, 0x3C};
    for (int s = 0; s < 30; s += 29) {
        for (int j = 0; j < 16; j++) {
            int id = j < 4 ? ids[j] : 0;
            EXPECT_EQ(0, memcmp(b + ((size_t)s * 16 + (size_t)j) * ITEM_SIZE,
                                fx_items + (size_t)id * ITEM_SIZE, ITEM_SIZE));
        }
    }
    host_free(b);

    CASE_BEGIN("cc22");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/CREW.PIM", fx.current);
    ASSERT_TRUE(host_make_dirs(path));
    EXPECT_EQ(N(1), N(whole_run(&STD, SEED, true, &ok)));
    EXPECT_TRUE(ok);
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.CRG", mdl.crg, CRG_N));
}

// CC-23: DEFAULT.CRG as CW-1, 1, the box gone (g_gui_status_layer NULL, the screen option.pcx
// again), the live blocks balanced.
UTEST(captain, CC_23_end)
{
    CASE_BEGIN("cc23");
    bool ok = false;
    EXPECT_EQ(N(1), N(whole_run(&STD, SEED, true, &ok)));
    EXPECT_TRUE(ok);
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.CRG", mdl.crg, CRG_N));
    EXPECT_TRUE(g_gui_status_layer == NULL);
    EXPECT_EQ(N(0), N(g_timer_suspended));
    ref_screen(7, 0, NULL);
    EXPECT_TRUE(tgt_is_ref());
}

// CC-24: no DEFAULT.PTY: the name starts empty; the files as the model on a zero party.
UTEST(captain, CC_24_no_party_file)
{
    CASE_BEGIN("cc24");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PTY", fx.current);
    ASSERT_TRUE(host_remove_tree(path));
    Spec s = STD;
    s.name = NULL;
    bool ok = false;
    EXPECT_EQ(N(1), N(whole_run(&s, SEED, false, &ok)));
    EXPECT_TRUE(ok);
    EXPECT_STREQ("", g_party.crew[0].name);
    EXPECT_TRUE(files_are_model());
}

// ------------------------------------------------------------------------------ the sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// The sandbox's file copied into buf (at most cap bytes); its size, or 0 when absent or larger.
static size_t sandbox_file(const char *rel, uint8_t *buf, size_t cap)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game_dir(), rel);
    size_t n = 0;
    void *h = host_load_file(path, &n);
    if (h == NULL) {
        return 0;
    }
    if (n > cap) {
        n = 0;
    } else {
        memcpy(buf, h, n);
    }
    host_free(h);
    return n;
}

// SBX-1: the sandbox as installation, its DEFAULT.PTY and ledgers in the scratch current game; E F
// 1 H M, Ctrl+X, "tracer", Enter: every file as the model on the sandbox's records; one
// experience for every sailor.
UTEST(captain_sandbox, SBX_1_creation)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-1 needs the sandbox's files");
    }
    CASE_BEGIN("sbx1");
    static uint8_t pty[PARTY_SIZE];
    static uint8_t items[ITEMS_N * ITEM_SIZE];
    static uint8_t cargo[CARGO_N * CARGO_SIZE];
    size_t pty_n = sandbox_file("DEFAULT.PTY", pty, sizeof pty);
    size_t items_n = sandbox_file("ART/ITEMS.ITM", items, sizeof items);
    size_t cargo_n = sandbox_file("ART/CARGO.CRG", cargo, sizeof cargo);
    ASSERT_EQ(N(PARTY_SIZE), N(pty_n));
    ASSERT_EQ(N(ITEMS_N * ITEM_SIZE), N(items_n));
    ASSERT_EQ(N(CARGO_N * CARGO_SIZE), N(cargo_n));
    ASSERT_TRUE(put(fx.current, "DEFAULT.PTY", pty, pty_n));
    uint8_t rols[6][ROL_SIZE];
    for (int i = 0; i < 6; i++) {
        char name[16];
        snprintf(name, sizeof name, "PORT%d.ROL", M_PORTS[i]);
        ASSERT_EQ(N(ROL_SIZE), N(sandbox_file(name, rols[i], ROL_SIZE)));
        ASSERT_TRUE(put(fx.current, name, rols[i], ROL_SIZE));
        memcpy(fx_rol[i < 4 ? i : i + 1], rols[i], ROL_SIZE);
    }
    char art[PATH_LEN];
    snprintf(art, sizeof art, "%s", game_dir());
    ASSERT_TRUE(content_set_installation(art));
    Choice c = choice_of(&STD);
    m_run(&mdl, &c, SEED, pty, items, items_n, cargo, (const uint8_t (*)[ROL_SIZE])rols);
    sch_run(&STD);
    g_rand.seed = SEED;
    size_t live = mem_test_live();
    EXPECT_EQ(N(1), N(captain_create()));
    EXPECT_EQ(N(mdl.rng.seed), N(g_rand.seed));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(files_are_model());
    size_t n = 0;
    uint8_t *crw = load(fx.current, "DEFAULT.CRW", &n);
    ASSERT_TRUE(crw != NULL);
    ASSERT_EQ(N(CRW_N), N(n));
    CHARACTER first;
    world_character_read(crw + 2, &first);
    for (int i = 1; i < 30; i++) {
        CHARACTER ch;
        world_character_read(crw + 2 + (size_t)i * CHARACTER_SIZE, &ch);
        EXPECT_EQ(N(first.xp), N(ch.xp));
    }
    host_free(crw);
}

// ------------------------------------------------------------------------------- the traces

#ifdef SJPORT_TRACE

// Run 0's row of the function: its calls and rank (false when absent).
static bool trace_row(const char *text, const char *name, long *calls, long *rank)
{
    char head[96];
    snprintf(head, sizeof head, "0\tSJ\t%s\t", name);
    for (const char *at = strstr(text, head); at != NULL; at = strstr(at + 1, head)) {
        if (at == text || at[-1] == '\n') {
            return sscanf(at + strlen(head), "%ld\t%ld", calls, rank) == 2;
        }
    }
    return false;
}

// TRC-1: CC-19's LE run traced: the five present, the ranks captain_create < party_read <
// char_roll < char_set_start_items < crew_alignment_roll < party_write < class_index <
// captain_write_start_cargo < cargo_read; no brand_strupr row.
UTEST(captain_trace, TRC_1_functions)
{
    CASE_BEGIN("trc1");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", fx.root);
    ASSERT_TRUE(host_make_dirs(dir));
    Spec le = STD;
    le.align = "7";
    Choice c = choice_of(&le);
    m_fixture(&c, SEED, true);
    trace_enable(dir);
    trace_begin_run("SJ");
    sch_run(&le);
    g_rand.seed = SEED;
    EXPECT_EQ(N(1), N(captain_create()));
    ASSERT_TRUE(trace_finish());
    EXPECT_EQ(N(mdl.rng.seed), N(g_rand.seed));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[9] = {
        "captain_create",      "party_read",  "char_roll",   "char_set_start_items",
        "crew_alignment_roll", "party_write", "class_index", "captain_write_start_cargo",
        "cargo_read"};
    long prev = 0;
    for (int i = 0; i < 9; i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    long calls = 0;
    long rank = 0;
    EXPECT_TRUE(trace_row(text, "captain_create", &calls, &rank));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "captain_write_start_cargo", &calls, &rank));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_FALSE(trace_row(text, "brand_strupr", &calls, &rank));
    host_free(text);
}

#endif

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_title_captain: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
