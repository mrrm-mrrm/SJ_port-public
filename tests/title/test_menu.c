// [DR-1.0.1 #108] title.menu (TA-1.0.1.4 §4.8, §8, AD-6, AD-9 (p), AD-13; GD-1.0.1 PD-8, RL-1,
// RL-4; coding plan CP_108 §4, D-8): game/title's title_credits, title_menu_tick,
// title_menu_close, title_menu_open, title_menu_on_button, title_menu and sj_main (SJ_decomp
// src/sj/OVL00.c, OVL02.c, CODE_04FA.c; docs/game/title.md "main", "The title menu (OVL02)").
//
// Five suites. menu always runs. Each case starts from the program image of every module it
// touches and a scratch installation (SCRATCH/<case>/game) of synthetic test data written field
// by field: the identity fonts; the title sequence's files (its four pictures, NEBULA1.PCX,
// SPINN.BDA, 2FLASH.MDA) with INTRO.BDA and SPHERE.MDA (1 x 1, delay 0, frame f one pixel 30h + f,
// so the pixel at (133, 59) names the frame); MTITLE.PCX and NEBULA1.PCX (each its own pixels and
// palette), CYBTEXT, SSITEXT, MOU2, MOU3 and SJINTRO0-2 (raw MSH, each its own size and pixels);
// PLAY.BTN as SJ_decomp's tools/fmt/btn.py -v lists the sandbox's, with text labels, and its
// variants; captain creation's files (test_captain.c's) and the sheet's (SHOWCR.BTN, ITMLOOK.BTN,
// GUIUP, GUIDOWN, the spell lists: test_spells.c's). A scratch current game (DEFAULT.PTY and the
// files captain creation reads) and a save folder. None of it is game data (REQ-1.0.1 NFR-7).
// Virtual time with an observer that pushes host events and runs actions when a condition holds
// (a time, the menu open, the sheet, the story, the credits), records what the case asks per
// callback and takes snapshots; a fixed seed; gui_pause_box as the pause box.
//
// MODEL never calls title code: its own stream copied from g_rand, the deadline and gold formulas
// typed from CP_108 C-4 and C-5, char_roll (proven by shared.rules) and world_party_write (proven
// by world.records). REF pictures replay each screen's literal call script on a second buffer
// (masks: the sphere's rectangle and the cursor's). sj_main cases run app_dispatch with
// {sj_main, fake_sf3, NULL}.
//
// menu_sandbox reads SJPORT_GAME_DIR as the installation and skips without it; menu_trace exists
// only under SJPORT_TRACE. Built a second time with TITLE_MENU_EXITS as test_title_menu_exits,
// whose menu_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake and
// matches its stderr. main refuses to run without SDL's dummy video driver, which keeps every
// fatal's box on stderr.
//
// [DR-1.0.1 #374] SM-6 (TA-1.0.1.12 §4.2; coding plan CP_374 §4, D-13): sj_main sets
// g_sound_enabled to 1 before its lib_init(3), so a flag left 0 still starts Mel and the song plays
// at the menu; the case runs sj_main through a wrapper entry on a built song and library.
//
// [DR-1.0.1 #375] TM-1-TM-6 (TA-1.0.1.12 §4.10, §10 T-3.3, AD-14; coding plan CP_375 §4): the
// call hook's record, set by start, holds every call Mel reports. sj_main's play with music on,
// against the zoom handler's first (the record up to its first sound 6), and its stop before the
// exec (SM-1, SM-3-SM-5); title_menu_tick's play at each fifth tick with music on when none plays,
// and in virtual time its playing branch on a song of the case's own (12 ticks: ended a second
// later). start brings Mel down, so no case inherits a started Mel.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "app/app.h"
// [DR-1.0.1 #374]
#include "audio/audio.h"
#include "audio/audio_test.h"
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
#include "engine/text/text_test.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/shared/shared_test.h"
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
// The screens' event steps (test_captain.c's): 200 ms apart, far more than a screen's change.
#define STEP_NS (200ULL * MS)

enum { W = 320, H = 200, SCREEN = W * H, N_UPDATE = 50, PAL = 768, PCX_HEADER = 0x80 };

// Set-1 make codes of the keys the cases type.
enum {
    K_ESC = 0x01,
    K_1 = 0x02,
    K_Q = 0x10,
    K_E = 0x12,
    K_R = 0x13,
    K_I = 0x17,
    K_O = 0x18,
    K_P = 0x19,
    K_ENTER = 0x1C,
    K_CTRL = 0x1D,
    K_A = 0x1E,
    K_S = 0x1F,
    K_F = 0x21,
    K_H = 0x23,
    K_Z = 0x2C,
    K_X = 0x2D,
    K_C = 0x2E,
    K_M = 0x32,
    K_SPACE = 0x39
};

// The fixture's record counts, the sphere's frames and key, the pictures' palettes (6-bit).
enum {
    ITEMS_N = 212,
    CARGO_N = 213,
    PORTS = 7,
    SPHERE_FRAMES = 200,
    SPHERE_KEY = 0x30,
    SPHERE_X = 133,
    SPHERE_Y = 59,
    FLASH_W = 74,
    FLASH_H = 13,
    FLASH_FRAMES = 21,
    PAL_NEBULA = 20,
    PAL_MTITLE = 40,
    PAL_OPTION = 30,
    SEED = 12345
};

static const int PORT_NUMBERS[PORTS] = {10, 20, 21, 30, 40, 60, 70};
static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------------- fixtures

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

// The fixture's bytes, which the checks read.
static uint8_t fx_pty[PARTY_SIZE];
static uint8_t fx_items[ITEMS_N * ITEM_SIZE];
static uint8_t fx_cargo[CARGO_N * CARGO_SIZE];

// A file being built.
static uint8_t fb[8192];
static size_t fb_n;

static void b8(uint8_t v)
{
    if (fb_n >= sizeof fb) {
        exit(98);
    }
    fb[fb_n++] = v;
}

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

// A button of the sandbox's files: place, size, state, navigation, hotkey, group, label.
typedef struct BtnRow {
    uint16_t id, x, y, w, h, state, nav[4], hotkey, group;
    const char *label;
} BtnRow;

// A type-1 control as btn.py -v lists the sandbox's (test_captain.c's layout): its GADGET (flags
// 0Bh, two stale far pointers), the 36-byte record (navigation, hotkey, group, label pointer,
// colour, hot colour, font 1) and the label.
static void b_button(const BtnRow *b, uint16_t gadget_color, uint16_t color, uint16_t hot)
{
    b16(b->id);
    b16(1);
    b16(b->x);
    b16(b->y);
    b16(b->w);
    b16(b->h);
    b16(gadget_color);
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
    for (size_t i = 0; i < n; i++) {
        b8((uint8_t)b->label[i]);
    }
}

// PLAY.BTN: SJ_decomp tools/fmt/btn.py -v of the sandbox's ART\PLAY.BTN (gadget colour 34h,
// colours 6Fh/77h, font 1), the labels as text.
static const BtnRow PLAY[3] = {
    {0x14, 90, 130, 150, 10, 7, {24, 21, 20, 20}, 'P', 100, "^PLAY GAME"},
    {0x15, 90, 144, 150, 10, 5, {20, 22, 21, 21}, 'C', 100, "^CREATE CAPTAIN"},
    {0x16, 90, 159, 150, 10, 5, {23, 20, 24, 24}, 'X', 100, "E^XIT"}};

// The variants of PLAY.BTN: the first button's group (100 the sandbox's), two more buttons 13h (Q)
// and 17h (Z) in group 100, a slider first, an empty file.
typedef enum { PB_SANDBOX, PB_GROUP, PB_EXTRA, PB_SLIDER, PB_EMPTY } PlayVariant;

static bool play_file(PlayVariant v, uint16_t first_group)
{
    fb_n = 0;
    if (v == PB_EMPTY) {
        return put(fx.game, "PLAY.BTN", fb, 0);
    }
    if (v == PB_SLIDER) {
        // A type-2 control: its GADGET, then the 12-byte slider record (0-10, knob 0-2).
        b16(0x1E);
        b16(2);
        b16(10);
        b16(10);
        b16(40);
        b16(6);
        b16(0x34);
        b16(0);
        b16(0);
        b32(0);
        b32(0);
        b16(0);
        b16(10);
        b16(0);
        b16(2);
        b32(0);
    }
    for (size_t i = 0; i < COUNT(PLAY); i++) {
        BtnRow b = PLAY[i];
        if (i == 0 && v == PB_GROUP) {
            b.group = first_group;
        }
        b_button(&b, 0x34, 0x6F, 0x77);
    }
    if (v == PB_EXTRA) {
        static const BtnRow extra[2] = {
            {0x13, 90, 100, 150, 10, 5, {0, 0, 0, 0}, 'Q', 100, "^QUIT"},
            {0x17, 90, 115, 150, 10, 5, {0, 0, 0, 0}, 'Z', 100, "^ZED"}};
        b_button(&extra[0], 0x34, 0x6F, 0x77);
        b_button(&extra[1], 0x34, 0x6F, 0x77);
    }
    return put(fx.game, "PLAY.BTN", fb, fb_n);
}

// Captain creation's files (test_captain.c's).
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
// The sheet's (test_spells.c's: SJ_decomp tools/fmt/btn.py of the sandbox's).
static const BtnRow SHOWCR[4] = {{20, 4, 102, 28, 14, 7, {20, 20, 23, 21}, 'I', 101, "^ITEMS"},
                                 {21, 36, 102, 30, 14, 5, {21, 21, 20, 22}, 'S', 101, "^SPELLS"},
                                 {22, 70, 102, 33, 14, 5, {22, 22, 21, 23}, 'R', 101, "^RE-ROLL"},
                                 {23, 106, 102, 28, 14, 5, {23, 23, 22, 20}, 'O', 101, "^OK"}};
static const BtnRow ITMLOOK[8] = {{20, 6, 84, 28, 14, 7, {24, 24, 23, 21}, 'R', 1000, "^READY"},
                                  {21, 39, 84, 28, 14, 5, {25, 25, 20, 22}, 'P', 1000, "^POOL"},
                                  {22, 72, 84, 28, 14, 5, {26, 26, 21, 23}, 'D', 1000, "^DROP"},
                                  {23, 105, 84, 28, 14, 5, {27, 27, 22, 20}, 'T', 1000, "^TRADE"},
                                  {24, 6, 102, 28, 14, 5, {20, 20, 27, 25}, 'J', 1000, "^JOIN"},
                                  {25, 39, 102, 28, 14, 5, {21, 21, 24, 26}, 'S', 1000, "^SPLIT"},
                                  {26, 72, 102, 28, 14, 5, {22, 22, 25, 27}, 'G', 1000, "^GIVE"},
                                  {27, 105, 102, 28, 14, 5, {23, 23, 26, 24}, 'X', 1000, "E^XIT"}};

static bool btn_file(const char *file, const BtnRow *rows, size_t n, uint16_t color, uint16_t hot)
{
    fb_n = 0;
    for (size_t i = 0; i < n; i++) {
        b_button(&rows[i], 0x17, color, hot);
    }
    return put(fx.game, file, fb, fb_n);
}

// A 320 x 200 PCX: every pixel base + ((x + 3y) & 3Fh) as a literal (below C0h), its palette all
// pal (6-bit; the file holds pal << 2).
static uint8_t pcx_px(uint8_t base, int x, int y) { return (uint8_t)(base + ((x + 3 * y) & 0x3F)); }

static bool pcx_file(const char *name, uint8_t base, uint8_t pal)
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
            b[PCX_HEADER + y * W + x] = pcx_px(base, x, y);
        }
    }
    memset(b + PCX_HEADER + SCREEN, pal << 2, PAL);
    return put(fx.game, name, b, sizeof b);
}

// A raw MSH (flags 0) of w x h, pixel i base + (i mod 37), none 0 or FFh.
static bool msh_file(const char *file, int w, int h, uint8_t base)
{
    static uint8_t b[9 + 256 * 64];
    size_t n = 9 + (size_t)w * (size_t)h;
    if (n > sizeof b) {
        return false;
    }
    memset(b, 0, n);
    b[4] = (uint8_t)(w & 0xFF);
    b[5] = (uint8_t)(w >> 8);
    b[6] = (uint8_t)h;
    for (size_t i = 0; i < (size_t)w * (size_t)h; i++) {
        b[9 + i] = (uint8_t)(base + i % 37);
    }
    return put(fx.game, file, b, n);
}

// A BDA of three frames (test_sequence.c's SPINN.BDA): a raw 10 x 6 key frame at (kx, ky), first
// pixel 20h, then two small delta frames; its palette all pal. INTRO.BDA's key frame is at (0, 0),
// so sj_main's clear has a nonzero pixel there to blacken (SM-2).
static bool bda_file(const char *name, uint8_t pal, uint16_t kx, uint16_t ky)
{
    fb_n = 0;
    b16(3);
    b16(5);
    for (int i = 0; i < PAL; i++) {
        b8(pal);
    }
    b16(0);
    b16(kx);
    b16(ky);
    b16(0);
    b16(0);
    b16(10);
    b16(6);
    b8(0);
    b8(0x9D);
    for (int i = 0; i < 60; i++) {
        b8((uint8_t)(0x20 + i));
    }
    b16(2);
    b16(60);
    b16(30);
    b16(4);
    b16(2);
    b16(8);
    for (int i = 1; i <= 8; i++) {
        b8((uint8_t)i);
    }
    b16(3);
    b16(2);
    b16(41);
    b16(21);
    b16(3);
    b16(1);
    b16(3);
    b8(0xFF);
    b8(3);
    b8(0x0F);
    b16(3);
    return put(fx.game, name, fb, fb_n);
}

// An MDA (test_sequence.c's): the key frame's rows, then each delta frame f one op 2 record of one
// pixel and op 4. 2FLASH's frame f sets (3f, f mod 13) to E0h + f; the sphere's (0, 0) to 30h + f.
static bool mda_file(const char *rel, bool flash, int count)
{
    int w = flash ? FLASH_W : 1;
    int h = flash ? FLASH_H : 1;
    fb_n = 0;
    b8('T');
    b8('W');
    b8('D');
    b8('L');
    b16((uint16_t)w);
    b16((uint16_t)h);
    b16((uint16_t)count);
    b16(flash ? 1 : 0);
    size_t at = 12 + 4 * (size_t)count;
    for (int f = 0; f < count; f++) {
        b32((uint32_t)at);
        at += f == 0 ? (size_t)w * (size_t)h : 7;
    }
    for (int f = 0; f < count; f++) {
        if (f == 0) {
            for (int y = 0; y < h; y++) {
                for (int x = 0; x < w; x++) {
                    b8(flash ? (uint8_t)(0x90 + (x + 4 * y) % 13) : SPHERE_KEY);
                }
            }
            continue;
        }
        b8(2);
        b8((uint8_t)(flash ? 3 * f : 0));
        b8((uint8_t)(flash ? f % FLASH_H : 0));
        b8(1);
        b8(0xC1);
        b8((uint8_t)(flash ? 0xE0 + f : SPHERE_KEY + f));
        b8(4);
    }
    return put(fx.game, rel, fb, fb_n);
}

// A spell list: stem00, stem01, ... with CR LF.
static bool spell_file(const char *name, const char *stem, int lines)
{
    static char text[8192];
    size_t n = 0;
    for (int i = 0; i < lines; i++) {
        int k = snprintf(text + n, sizeof text - n, "%s%02d\r\n", stem, i);
        if (k < 0 || (size_t)k >= sizeof text - n) {
            return false;
        }
        n += (size_t)k;
    }
    return put(fx.game, name, text, n);
}

// ITEMS.ITM, CARGO.CRG, DEFAULT.PTY and the ledgers: test_captain.c's patterns, but each item's
// name and generic name a short text ("ITEM<r>", "GEN<r>"), which the inventory's list draws.
static void records_make(void)
{
    for (int r = 0; r < ITEMS_N; r++) {
        uint8_t *p = fx_items + (size_t)r * ITEM_SIZE;
        for (int k = 0; k < ITEM_SIZE; k++) {
            p[k] = (uint8_t)((r * 29 + k * 11 + 5) & 0xFF);
        }
        p[0x26] = (uint8_t)(0x81 | ((r & 7) << 1) | (r == 0x3C ? 0x40 : 0));
        p[0x27] = (uint8_t)r;
        snprintf((char *)p + 0x4A, 31, "ITEM%03d", r);
        snprintf((char *)p + 0x69, 31, "GEN%03d", r);
    }
    for (int r = 0; r < CARGO_N; r++) {
        for (int k = 0; k < CARGO_SIZE; k++) {
            fx_cargo[(size_t)r * CARGO_SIZE + (size_t)k] = (uint8_t)((r * 17 + k * 5 + 9) & 0xFF);
        }
    }
    for (int i = 0; i < PARTY_SIZE; i++) {
        fx_pty[i] = (uint8_t)((i * 11 + 7) & 0xFF);
    }
    memcpy(fx_pty + 0x1E + 0x12C, "tracer", 7);
}

// The current game's and save folder's files; pty: DEFAULT.PTY is there.
static bool current_files(bool pty)
{
    static const uint8_t gsf[5] = {'G', 'S', 'F', 1, 2};
    static const uint8_t caplog[4] = {'L', 'O', 'G', 3};
    static const uint8_t opcrew[3] = {'O', 'P', 4};
    static const uint8_t nam[6] = {'N', 'A', 'M', 'E', 5, 6};
    bool ok = (!pty || put(fx.current, "DEFAULT.PTY", fx_pty, sizeof fx_pty)) &&
              put(fx.current, "DEFAULT.GSF", gsf, sizeof gsf) &&
              put(fx.current, "CAPLOG.LOG", caplog, sizeof caplog) &&
              put(fx.current, "OPCREW.CRW", opcrew, sizeof opcrew) &&
              put(fx.save, "DEFAULT.NAM", nam, sizeof nam);
    for (int p = 0; p < PORTS && ok; p++) {
        uint8_t rol[ROL_SIZE];
        for (int k = 0; k < ROL_SIZE; k++) {
            rol[k] = (uint8_t)((PORT_NUMBERS[p] * 3 + k * 7 + 1) & 0xFF);
        }
        char name[16];
        snprintf(name, sizeof name, "PORT%d.ROL", PORT_NUMBERS[p]);
        ok = put(fx.current, name, rol, ROL_SIZE);
    }
    return ok;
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

#ifndef TITLE_MENU_EXITS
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
    audio_reset(); // [DR-1.0.1 #375] Mel down (CP_375 D-2), the record cleared and the hook set
    rec_start();
    return true;
}

// The case's folders rebuilt from nothing with the plan's test data; play is PLAY.BTN's variant
// (group: the first button's group for PB_GROUP); pty: DEFAULT.PTY in the current game.
static bool setup_with(const char *leaf, PlayVariant play, uint16_t group, bool pty)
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
    records_make();
    return text_test_write_fonts(fx.game) && pcx_file("NEBULA1.PCX", 0x40, PAL_NEBULA) &&
           pcx_file("MTITLE.PCX", 0x80, PAL_MTITLE) && pcx_file("OPTION.PCX", 0x00, PAL_OPTION) &&
           bda_file("SPINN.BDA", 30, 40, 20) && bda_file("INTRO.BDA", 35, 0, 0) &&
           mda_file("2FLASH.MDA", true, FLASH_FRAMES) &&
           mda_file("SPHERE.MDA", false, SPHERE_FRAMES) && msh_file("PIRATE.MSH", 252, 27, 0x81) &&
           msh_file("ADND2.MSH", 209, 48, 0x91) && msh_file("2ND.MSH", 79, 18, 0xA1) &&
           msh_file("COPYR.MSH", 244, 16, 0xB1) && msh_file("CYBTEXT.MSH", 60, 20, 0x11) &&
           msh_file("SSITEXT.MSH", 100, 30, 0x51) && msh_file("MOU2.MSH", 3, 3, 0xC1) &&
           msh_file("MOU3.MSH", 2, 2, 0xD1) && msh_file("SJINTRO0.MSH", 40, 5, 0x21) &&
           msh_file("SJINTRO1.MSH", 40, 6, 0x31) && msh_file("SJINTRO2.MSH", 40, 7, 0x41) &&
           msh_file("MEDBRS.MSH", 140, 30, 0x90) && msh_file("LONGBRS.MSH", 172, 21, 0xB0) &&
           msh_file("SMALLBRS.MSH", 98, 19, 0xD0) && msh_file("GUIUP.MSH", 3, 2, 0x61) &&
           msh_file("GUIDOWN.MSH", 3, 2, 0x71) && play_file(play, group) &&
           btn_file("WARN.BTN", WARN, COUNT(WARN), 0x0F, 0x2F) &&
           btn_file("CLASS.BTN", CLASS, COUNT(CLASS), 0x01, 0x04) &&
           btn_file("ALGN.BTN", ALGN, COUNT(ALGN), 0x0F, 0x2F) &&
           btn_file("RACE.BTN", RACE, COUNT(RACE), 0x01, 0x04) &&
           btn_file("SEX.BTN", SEX, COUNT(SEX), 0x01, 0x04) &&
           btn_file("SHOWCR.BTN", SHOWCR, COUNT(SHOWCR), 1, 15) &&
           btn_file("ITMLOOK.BTN", ITMLOOK, COUNT(ITMLOOK), 1, 15) &&
           spell_file("MUSPELLS.DAT", "MU", 69) && spell_file("CLSPELLS.DAT", "CL", 37) &&
           put(fx.game, "ITEMS.ITM", fx_items, sizeof fx_items) &&
           put(fx.game, "CARGO.CRG", fx_cargo, sizeof fx_cargo) &&
           content_set_installation(fx.game) && current_files(pty);
}

static bool setup(const char *leaf) { return setup_with(leaf, PB_SANDBOX, 100, true); }

// ------------------------------------------------------------------------------ fonts and screen

// The identity font (gui.controls) for every font of the direct cases.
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
#ifndef TITLE_MENU_EXITS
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

// The direct cases' screen: REF, then the target (current), the font, a present mouse hidden once
// at (300, 190), the screen's size.
static void screen(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 5);
    }
#ifndef TITLE_MENU_EXITS
    ref = buffer_p();
#endif
    tgt = buffer_p();
    drawbuf_select(tgt);
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    g_screen_width = W;
    g_screen_height = H;
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    g_mouse_x = 300;
    g_mouse_y = 190;
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
}

// ------------------------------------------------------------------------- the time observer

// When an action arms: at a time, the menu open, the sheet shown, the story running, the n-th
// credits begun or ended, title_menu_on_button running, the zoom started, the ticks at n, the menu
// back after the story.
typedef enum {
    W_TIME,
    W_MENU,
    W_SHEET,
    W_STORY,
    W_CREDITS,
    W_AFTER_CREDITS,
    W_IN_HANDLER,
    W_SEQUENCE,
    W_TICKS,
    W_BACK
} When;

typedef enum { A_PUSH, A_CALL } ActionKind;

typedef struct Action {
    uint64_t delay, fire_at;
    void (*fn)(void);
    When when;
    long n;
    ActionKind kind;
    HostInput in;
    bool armed, done;
} Action;

static Action acts[256];
static int acts_n;

// The observer's state: the menu seen and its live blocks then, the credits begun and ended, the
// per-callback hook of the case.
static bool menu_seen, story_seen;
static size_t menu_live;
static int credits_begun, credits_ended;
static bool in_credits;
#ifndef TITLE_MENU_EXITS
static uint64_t now_ns;
#endif
static void (*hook)(uint64_t now);

static bool when_holds(const Action *a)
{
    switch (a->when) {
    case W_TIME:
        return true;
    case W_MENU:
        return menu_seen;
    case W_SHEET:
        return g_mage_spell_names[0] != NULL;
    case W_STORY:
        return menu_seen && g_unpack_buf == NULL;
    case W_CREDITS:
        return credits_begun >= a->n;
    case W_AFTER_CREDITS:
        return credits_ended >= a->n;
    case W_IN_HANDLER:
        return g_sj.title_in_handler != 0;
    case W_SEQUENCE:
        return g_sj.title_layer != NULL;
    case W_BACK:
        return story_seen && g_unpack_buf != NULL && g_sj.title_in_handler == 0;
    default:
        return menu_seen && g_timer_ticks >= (uint16_t)a->n;
    }
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
#ifndef TITLE_MENU_EXITS
    now_ns = now;
#endif
    if (!menu_seen && g_sj.title_buttons != NULL && g_drawbuf_current != NULL) {
        menu_seen = true;
        menu_live = mem_test_live();
    }
    if (menu_seen && g_unpack_buf == NULL) {
        story_seen = true;
    }
    if (menu_seen) {
        bool c = mem_test_live() == menu_live + 2;
        if (c && !in_credits) {
            credits_begun++;
        } else if (!c && in_credits) {
            credits_ended++;
        }
        in_credits = c;
    }
    if (hook != NULL) {
        hook(now);
    }
    for (int i = 0; i < acts_n; i++) {
        Action *a = &acts[i];
        if (a->done) {
            continue;
        }
        if (!a->armed && when_holds(a)) {
            a->armed = true;
            a->fire_at = (a->when == W_TIME ? 0 : now) + a->delay;
        }
        if (!a->armed || a->fire_at > now) {
            continue;
        }
        if (a->kind == A_PUSH) {
            a->done = host_push_input(&a->in);
        } else {
            a->fn();
            a->done = true;
        }
    }
}

static Action *act_new(When when, long n, uint64_t delay, ActionKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Action *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->when = when;
    a->n = n;
    a->delay = delay;
    a->kind = kind;
    return a;
}

static void push(When when, long n, uint64_t delay, HostInput in)
{
    act_new(when, n, delay, A_PUSH)->in = in;
}

// A key's make and break.
static void key(When when, long n, uint64_t delay, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    push(when, n, delay, make);
    push(when, n, delay, brk);
}

static void call(When when, long n, uint64_t delay, void (*fn)(void))
{
    act_new(when, n, delay, A_CALL)->fn = fn;
}

// The schedule empty, the observer at time 0, the clock's handlers at their image.
static void observe(void)
{
    acts_n = 0;
    menu_seen = false;
    story_seen = false;
    menu_live = 0;
    credits_begun = 0;
    credits_ended = 0;
    in_credits = false;
    hook = NULL;
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

// The image sj_main leaves for the menu: the decompression buffer of 64000 bytes, the sphere at
// (133, 59), the cursor MOU3, a fixed stream.
static bool menu_image(void)
{
    g_unpack_buf_size = 64000;
    g_unpack_buf = mem_alloc("unpack", g_unpack_buf_size);
    g_sj.title_sphere = mda_load("sphere", SPHERE_X, SPHERE_Y);
    g_sj.mouse_cursor_image = msh_load("mou3.msh");
    if (g_unpack_buf == NULL || g_sj.title_sphere == NULL || g_sj.mouse_cursor_image == NULL) {
        return false;
    }
    mouse_set_cursor(g_sj.mouse_cursor_image);
    g_rand.seed = SEED;
    return true;
}

#define MENU_CASE_WITH(leaf, play, group, pty)                                                     \
    do {                                                                                           \
        ASSERT_TRUE(setup_with((leaf), (play), (group), (pty)));                                   \
        screen();                                                                                  \
        observe();                                                                                 \
        ASSERT_TRUE(menu_image());                                                                 \
    } while (0)

#define MENU_CASE(leaf) MENU_CASE_WITH((leaf), PB_SANDBOX, 100, true)

// sj_main's dispatch: SF3's start mode, or -1 when it was not called.
static int fake_sf3_mode;
#ifndef TITLE_MENU_EXITS
static int fake_sf3_rec; // [DR-1.0.1 #375] g_rec_n when it ran (TM-2)
#endif

static void fake_sf3(int16_t start_mode)
{
    fake_sf3_mode = start_mode;
#ifndef TITLE_MENU_EXITS
    fake_sf3_rec = g_rec_n; // [DR-1.0.1 #375]
#endif
}

static const ModuleRequest REQUEST_SJ = {.module = MODULE_SJ};

// app_start's resets and the quit handler once, the fixture the installation, then sj_main
// through app_dispatch; its exit code. [DR-1.0.1 #374] sj_run_with takes the entries (SM-6).
static int sj_run_with(const ModuleEntries *entries)
{
    fake_sf3_mode = -1;
    if (!app_start(true)) {
        return 98;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    return app_dispatch(&REQUEST_SJ, entries);
}

static int sj_run(void)
{
    static const ModuleEntries entries = {sj_main, fake_sf3, NULL};
    return sj_run_with(&entries);
}

#ifdef TITLE_MENU_EXITS

// ---------------------------------------------------------------------------- the exits build

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the call returned, 98 a fixture failure; X-4 exits with app_dispatch's code.

static void fail_1(void) { mem_test_fail_alloc(1); }
static void fail_2(void) { mem_test_fail_alloc(2); }
static void fail_3(void) { mem_test_fail_alloc(3); }

// X-1: the credits' first allocation fails at the pass past 801: error_exit(72h).
UTEST(menu_exit, X_1_opal)
{
    MENU_CASE("x1");
    call(W_TICKS, 795, 0, fail_1);
    (void)title_menu();
    exit(99);
}

// X-2: the second: error_exit(75h).
UTEST(menu_exit, X_2_opal2)
{
    MENU_CASE("x2");
    call(W_TICKS, 795, 0, fail_2);
    (void)title_menu();
    exit(99);
}

// The story after CREATE CAPTAIN and EXIT at the warning, ended by a key 1.5 s in (after its
// opening fades and flush), the failing allocation counted from that key.
static void story_fail(void (*fail)(void))
{
    key(W_MENU, 0, STEP_NS, K_C);
    key(W_MENU, 0, 2 * STEP_NS, K_X);
    key(W_STORY, 0, 1500 * MS, K_ENTER);
    call(W_STORY, 0, 1500 * MS, fail);
    (void)title_menu();
}

// X-3: the story's unpack reallocation: error_exit(515h).
UTEST(menu_exit, X_3_unpack)
{
    MENU_CASE("x3");
    story_fail(fail_1);
    exit(99);
}

// X-4: sj_main's sphere control block (lib_init's allocations + 2, counted on a fresh image):
// AD-9 (p) 1's FATAL_PORT.
UTEST(menu_exit, X_4_sj_main_sphere)
{
    ASSERT_TRUE(setup("x4"));
    observe();
    size_t live = mem_test_live();
    lib_init(3);
    size_t n = mem_test_live() - live;
    ASSERT_TRUE(n > 0);
    mem_reset();
    shutdown_init();
    mem_test_fail_alloc((int)n + 2);
    // The dispatcher ends the module at the fatal and returns its code, 1; SF3 never starts.
    int code = sj_run();
    exit(fake_sf3_mode == -1 ? code : 97);
}

// X-5: the sphere's control block after the story: AD-9 (p) 1.
UTEST(menu_exit, X_5_reload_sphere)
{
    MENU_CASE("x5");
    story_fail(fail_3);
    exit(99);
}

// X-6: a slider first in PLAY.BTN, P: AD-9 (p) 2.
UTEST(menu_exit, X_6_slider_first)
{
    MENU_CASE_WITH("x6", PB_SLIDER, 100, true);
    key(W_MENU, 0, STEP_NS, K_P);
    (void)title_menu();
    exit(99);
}

#else

// ------------------------------------------------------------------------------- the checks

// The domain events' message boxes: their count and the last text.
static int boxes;
static char box_text[128];

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX) {
        boxes++;
        snprintf(box_text, sizeof box_text, "%s", ev->text != NULL ? ev->text : "");
    }
}

static void events_on(void)
{
    static bool subscribed;
    if (!subscribed) {
        events_subscribe(on_event, NULL);
        subscribed = true;
    }
    boxes = 0;
    box_text[0] = '\0';
}

// A snapshot: the target, the DAC, the mouse and a few words of state.
typedef struct Snap {
    size_t live;
    int16_t mouse_x, mouse_y;
    uint16_t gui_state, ticks;
    int16_t light, face, dark;
    bool taken;
    uint8_t in_handler;
    uint8_t dac[PAL];
    uint8_t tgt[SCREEN];
} Snap;

enum { SNAPS = 4 };
static Snap snaps[SNAPS];
static int snap_next;

static void snap_take(int n)
{
    Snap *s = &snaps[n];
    if (g_drawbuf_current == NULL) {
        return;
    }
    s->taken = true;
    memcpy(s->tgt, g_drawbuf_current->bits, SCREEN);
    memcpy(s->dac, host_dac(), PAL);
    s->mouse_x = g_mouse_x;
    s->mouse_y = g_mouse_y;
    s->gui_state = g_gui_state;
    s->ticks = g_timer_ticks;
    s->in_handler = g_sj.title_in_handler;
    s->light = g_gui_color_light;
    s->face = g_gui_color_face;
    s->dark = g_gui_color_dark;
    s->live = mem_test_live();
}

static void snap_0(void) { snap_take(0); }
static void snap_1(void) { snap_take(1); }
static void snap_2(void) { snap_take(2); }
static void snap_3(void) { snap_take(3); }
static void (*const snap_fns[SNAPS])(void) = {snap_0, snap_1, snap_2, snap_3};

static void snap(When when, long n, uint64_t delay)
{
    if (snap_next >= SNAPS) {
        exit(98);
    }
    snaps[snap_next].taken = false;
    call(when, n, delay, snap_fns[snap_next++]);
}

static void snaps_clear(void)
{
    snap_next = 0;
    for (int i = 0; i < SNAPS; i++) {
        snaps[i].taken = false;
    }
}

// The masks: the sphere's rectangle and a 12 x 12 box at the mouse.
static RECT mask_sphere = {SPHERE_X, SPHERE_Y, SPHERE_X, SPHERE_Y};

static bool masked(int x, int y, int16_t mx, int16_t my)
{
    if (x >= mask_sphere.x1 && x <= mask_sphere.x2 && y >= mask_sphere.y1 && y <= mask_sphere.y2) {
        return true;
    }
    return x >= mx - 2 && x < mx + 10 && y >= my - 2 && y < my + 10;
}

// Pixels against REF outside the masks, the first difference on stderr.
static bool pixels_are_ref(const char *what, const uint8_t *got, int16_t mx, int16_t my)
{
    for (int i = 0; i < SCREEN; i++) {
        int x = i % W;
        int y = i / W;
        if (got[i] != ref->bits[i] && !masked(x, y, mx, my)) {
            fprintf(stderr, "%s: first difference at (%d, %d): %02X, REF %02X\n", what, x, y,
                    got[i], ref->bits[i]);
            return false;
        }
    }
    return true;
}

static bool snap_is_ref(int n)
{
    if (!snaps[n].taken) {
        fprintf(stderr, "snapshot %d was not taken\n", n);
        return false;
    }
    char what[32];
    snprintf(what, sizeof what, "snapshot %d", n);
    return pixels_are_ref(what, snaps[n].tgt, snaps[n].mouse_x, snaps[n].mouse_y);
}

// Every DAC component v.
static bool dac_all(const uint8_t *dac, uint8_t v)
{
    for (int i = 0; i < PAL; i++) {
        if (dac[i] != v) {
            fprintf(stderr, "DAC component %d: %u, expected %u\n", i, dac[i], v);
            return false;
        }
    }
    return true;
}

// REF: the literal script of a screen on the REF buffer; the target, palette and colours kept.
typedef enum { REF_MENU, REF_CYBTEXT, REF_SSITEXT } RefScreen;

static void ref_draw(RefScreen which)
{
    uint8_t pal[PAL];
    memcpy(pal, g_palette, PAL);
    int16_t light = g_gui_color_light;
    int16_t face = g_gui_color_face;
    int16_t dark = g_gui_color_dark;
    DRAWBUF *cur = g_drawbuf_current;
    drawbuf_select(ref);
    if (which == REF_MENU) {
        pcx_draw("mtitle.pcx");
        gui_set_colors(0x53, 0x34, 0x0B);
        GADGET *chain = btn_load("play");
        gui_redraw_buttons(chain);
        gui_controls_free(chain);
    } else {
        pcx_draw("nebula1.pcx");
        uint8_t *img = msh_load(which == REF_CYBTEXT ? "cybtext" : "ssitext");
        if (img == NULL) {
            exit(98);
        }
        if (which == REF_CYBTEXT) {
            msh_draw(img, 20, 10);
        } else {
            msh_draw(img, 3, 5);
        }
        mem_free(img, NULL);
    }
    drawbuf_select(cur);
    memcpy(g_palette, pal, PAL);
    gui_set_colors(light, face, dark);
}

// The stream after n draws from seed.
static uint32_t after_draws(uint32_t seed, int n)
{
    BorlandRand r = {seed};
    for (int i = 0; i < n; i++) {
        (void)brand_rand(&r);
    }
    return r.seed;
}

// A stream whose next draw is v (test_captain.c's state_for).
static uint32_t state_for(int v)
{
    uint32_t a = 0x015A4E35u;
    uint32_t inv = a;
    for (int i = 0; i < 5; i++) {
        inv *= 2u - a * inv;
    }
    uint32_t next = (uint32_t)v << 16;
    return (next - 1u) * inv;
}

// The current game's file read whole (host_free it), NULL when absent.
static uint8_t *load(const char *dir, const char *name, size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    return host_load_file(path, n);
}

static bool file_is(const char *dir, const char *name, const uint8_t *want, size_t n)
{
    size_t got_n = 0;
    uint8_t *got = load(dir, name, &got_n);
    bool ok = got != NULL && got_n == n && memcmp(got, want, n) == 0;
    if (!ok) {
        fprintf(stderr, "%s/%s: %s, %zu bytes (expected %zu)\n", dir, name,
                got == NULL ? "absent" : "differs", got_n, n);
    }
    if (got != NULL) {
        host_free(got);
    }
    return ok;
}

static bool absent(const char *dir, const char *name)
{
    size_t n = 0;
    uint8_t *got = load(dir, name, &n);
    if (got != NULL) {
        host_free(got);
        return false;
    }
    return true;
}

// The MSH image loaded at p is the fixture's name (its bytes as written).
static bool image_is(const uint8_t *p, const char *name)
{
    size_t n = 0;
    uint8_t *want = load(fx.game, name, &n);
    bool ok = p != NULL && want != NULL && memcmp(p, want, n) == 0;
    if (want != NULL) {
        host_free(want);
    }
    return ok;
}

// The ESC that ends a case, delay after when.
static void esc(When when, long n, uint64_t delay) { key(when, n, delay, K_ESC); }

// title_menu run, its result; the virtual time it returned.
static uint64_t returned_at;

static int16_t menu_run(void)
{
    int16_t r = title_menu();
    returned_at = host_time_ns();
    return r;
}

// [DR-1.0.1 #375] The kept calls of kind with number (for a play or a sound; else 0); the index of
// the first, or -1. The record must fit (R-2): both fail the case's check otherwise.
static int rec_count(AudioCallKind kind, int number)
{
    int n = 0;
    for (int i = 0; i < g_rec_n && i < REC_MAX; i++) {
        n += g_rec[i].kind == kind && g_rec[i].number == number;
    }
    return g_rec_n <= REC_MAX ? n : -1;
}

static int rec_find(AudioCallKind kind, int number)
{
    for (int i = 0; i < g_rec_n && i < REC_MAX; i++) {
        if (g_rec[i].kind == kind && g_rec[i].number == number) {
            return i;
        }
    }
    return -1;
}

// [DR-1.0.1 #375] CP_375 D-2, a song that plays (TA-1.0.1.12 §4.10, AD-14): song 0 of 12 ticks and
// the library in the case's installation, Mel started in virtual time and the song played; true
// when it plays. The record is cleared after.
static bool song_playing(void)
{
    static const uint8_t lib[2][2] = {{0, 0}, {1, 0}};
    audio_reset();
    if (!audio_test_write_song(fx.game, 0, 12, lib, 2) ||
        !audio_test_write_library(fx.game, lib, 2) || !content_set_installation(fx.game)) {
        return false;
    }
    sound_init();
    mel_music_play(0);
    g_rec_n = 0;
    return mel_music_is_playing() != 0;
}

// A second of port time on: the 12 ticks have ended.
static void second_later(void) { host_advance_to_ns(host_time_ns() + 1000 * MS); }

// ---------------------------------------------------------------------------- title_menu_open

// MO-1: the six fields (the event's eight and the result's two each), quit_to_dos and the hide
// count preset: cleared, the chain of three
// (ids 14h, 15h, 16h, the last asserted), erasing off, the clock at 1, the mouse shown.
UTEST(menu, MO_1_open_state)
{
    MENU_CASE("mo1");
    static GADGET dummy;
    g_sj.title_in_handler = 5;
    g_sj.title_event.x = 12;
    g_sj.title_event.y = 13;
    g_sj.title_event.sec = 14;
    g_sj.title_event.ms = 15;
    g_sj.title_event.shift = 16;
    g_sj.title_event.scan = 17;
    g_sj.title_event.code = 7;
    g_sj.title_event.type = 6;
    g_sj.title_result.id = 9;
    g_sj.title_result.value = 11;
    g_sj.title_play = 3;
    g_sj.title_ticks = 77;
    g_sj.title_buttons = &dummy;
    g_sj.quit_to_dos = 4;
    g_drawbuf_erase_enabled = 1;
    g_mouse_hide_count = 2;
    title_menu_open();
    EXPECT_EQ(N(0), N(g_sj.title_in_handler));
    EXPECT_EQ(N(0), N(g_sj.title_event.x));
    EXPECT_EQ(N(0), N(g_sj.title_event.y));
    EXPECT_EQ(N(0), N(g_sj.title_event.sec));
    EXPECT_EQ(N(0), N(g_sj.title_event.ms));
    EXPECT_EQ(N(0), N(g_sj.title_event.shift));
    EXPECT_EQ(N(0), N(g_sj.title_event.scan));
    EXPECT_EQ(N(0), N(g_sj.title_event.code));
    EXPECT_EQ(N(0), N(g_sj.title_event.type));
    EXPECT_EQ(N(0), N(g_sj.title_result.id));
    EXPECT_EQ(N(0), N(g_sj.title_result.value));
    EXPECT_EQ(N(0), N(g_sj.title_play));
    EXPECT_EQ(N(0), N(g_sj.title_ticks));
    ASSERT_TRUE(g_sj.title_buttons != NULL && g_sj.title_buttons != &dummy);
    const GADGET *g = g_sj.title_buttons;
    EXPECT_EQ(N(0x14), N(g->id));
    ASSERT_TRUE(g->next != NULL && g->next->next != NULL);
    EXPECT_EQ(N(0x15), N(g->next->id));
    EXPECT_EQ(N(0x16), N(g->next->next->id));
    EXPECT_TRUE(g->next->next->next == NULL);
    EXPECT_EQ(N(0), N(g_sj.quit_to_dos));
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
    EXPECT_EQ(N(1), N(g_timer_ticks));
    EXPECT_EQ(N(1), N(g_mouse_hide_count));
    EXPECT_EQ(N(1), N(g_hotkey_count));
    EXPECT_EQ(N(0x13), N(g_hotkeys[0]));
}

// MO-2: the picture: MTITLE with the chain in 53h/34h/0Bh = REF; the DAC MTITLE's palette.
UTEST(menu, MO_2_open_picture)
{
    MENU_CASE("mo2");
    g_mouse_hide_count = 2;
    title_menu_open();
    EXPECT_EQ(N(0x53), N(g_gui_color_light));
    EXPECT_EQ(N(0x34), N(g_gui_color_face));
    EXPECT_EQ(N(0x0B), N(g_gui_color_dark));
    ref_draw(REF_MENU);
    EXPECT_TRUE(pixels_are_ref("target", tgt->bits, g_mouse_x, g_mouse_y));
    EXPECT_TRUE(dac_all(host_dac(), PAL_MTITLE));
}

// MO-3: the handler counts in 32 bits: N calls, then FFFFh and one more.
UTEST(menu, MO_3_ticks)
{
    MENU_CASE("mo3");
    title_menu_open();
    for (int i = 0; i < 37; i++) {
        title_menu_tick();
    }
    EXPECT_EQ(N(37), N(g_sj.title_ticks));
    g_sj.title_ticks = 0xFFFF;
    title_menu_tick();
    EXPECT_EQ(N(0x10000), N(g_sj.title_ticks));
    g_sj.title_ticks = 0xFFFFFFFFu;
    title_menu_tick();
    EXPECT_EQ(N(0), N(g_sj.title_ticks));
}

// MO-4: Ctrl+S at the menu, twice: music 0, 1, 0; the menu goes on (ESC ends it).
static uint8_t music_seen[2];
static void music_0(void) { music_seen[0] = g_prefs.music; }
static void music_1(void) { music_seen[1] = g_prefs.music; }

static void ctrl_s(uint64_t at)
{
    HostInput make = {HOST_KEY, K_CTRL, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, K_CTRL, false, false, 0, 0, 0, 0};
    push(W_MENU, 0, at, make);
    key(W_MENU, 0, at, K_S);
    push(W_MENU, 0, at, brk);
}

UTEST(menu, MO_4_ctrl_s)
{
    MENU_CASE("mo4");
    g_prefs.music = 0;
    ctrl_s(STEP_NS);
    call(W_MENU, 0, 2 * STEP_NS, music_0);
    ctrl_s(3 * STEP_NS);
    call(W_MENU, 0, 4 * STEP_NS, music_1);
    esc(W_MENU, 0, 5 * STEP_NS);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(1), N(music_seen[0]));
    EXPECT_EQ(N(0), N(music_seen[1]));
    EXPECT_EQ(N(0), N(g_prefs.music));
    EXPECT_GE(N(returned_at), N(5 * STEP_NS));
}

// MO-5: title_menu_close is the "roll char" entry: two passes run it once.
UTEST(menu, MO_5_shutdown_entry)
{
    MENU_CASE("mo5");
    size_t live = mem_test_live();
    title_menu_open();
    size_t open_live = mem_test_live();
    EXPECT_GT(N(open_live), N(live));
    int16_t hide = g_mouse_hide_count;
    shutdown_run_all();
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(hide + 1), N(g_mouse_hide_count));
    EXPECT_TRUE(dac_all(host_dac(), 0));
    shutdown_run_all();
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(hide + 1), N(g_mouse_hide_count));
}

// [DR-1.0.1 #375] n calls of title_menu_tick.
static void menu_ticks(int n)
{
    for (int i = 0; i < n; i++) {
        title_menu_tick();
    }
}

// [DR-1.0.1 #375] TM-4, TM-5 (CP_375 §4): from count 0 with music on and Mel down, song 0 at the
// fifth and tenth calls only; with music off, none.
UTEST(menu, TM_4_TM_5_tick_music)
{
    MENU_CASE("tm4");
    g_prefs.music = 1;
    g_sj.title_ticks = 0;
    g_rec_n = 0;
    menu_ticks(4);
    EXPECT_STREQ("", rec_text());
    menu_ticks(1);
    EXPECT_STREQ("play 0", rec_text());
    menu_ticks(4);
    EXPECT_STREQ("play 0", rec_text());
    menu_ticks(1);
    EXPECT_STREQ("play 0 play 0", rec_text());
    EXPECT_EQ(N(10), N(g_sj.title_ticks));
    g_prefs.music = 0;
    g_sj.title_ticks = 0;
    g_rec_n = 0;
    menu_ticks(10);
    EXPECT_STREQ("", rec_text());
}

// [DR-1.0.1 #375] TM-6 (CP_375 §4, D-2): music on, song 0 playing: the fifth call plays none; a
// second later, the song ended, calls 6-9 none and the tenth song 0, which plays again.
UTEST(menu, TM_6_tick_playing)
{
    MENU_CASE("tm6");
    g_prefs.music = 1;
    g_sj.title_ticks = 0;
    ASSERT_TRUE(song_playing());
    menu_ticks(5);
    EXPECT_STREQ("", rec_text());
    second_later();
    ASSERT_EQ(N(0), N(mel_music_is_playing()));
    menu_ticks(4);
    EXPECT_STREQ("", rec_text());
    menu_ticks(1);
    EXPECT_STREQ("play 0", rec_text());
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_reset();
}

// --------------------------------------------------------------------------- title_menu_close

// MC-1: quit_to_dos 0: the chain freed, the mouse hidden, the full present and the fade (DAC
// black), no tick counted while suspended, the clock's suspension cleared, later ticks not
// counted.
UTEST(menu, MC_1_close)
{
    MENU_CASE("mc1");
    size_t live = mem_test_live();
    title_menu_open();
    int16_t hide = g_mouse_hide_count;
    uint32_t ticks = g_sj.title_ticks;
    memset(g_screen, 0xEE, sizeof g_screen);
    title_menu_close();
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(hide + 1), N(g_mouse_hide_count));
    EXPECT_EQ(0, memcmp(g_screen, tgt->bits, SCREEN));
    EXPECT_TRUE(dac_all(host_dac(), 0));
    EXPECT_EQ(N(ticks), N(g_sj.title_ticks));
    EXPECT_EQ(N(0), N(g_timer_suspended));
    for (int i = 0; i < 20; i++) {
        game_poll();
    }
    EXPECT_EQ(N(ticks), N(g_sj.title_ticks));
}

// MC-2: quit_to_dos 1 and 2: no present and no fade; the rest as MC-1.
UTEST(menu, MC_2_close_quitting)
{
    for (int16_t q = 1; q <= 2; q++) {
        MENU_CASE(q == 1 ? "mc2a" : "mc2b");
        size_t live = mem_test_live();
        title_menu_open();
        int16_t hide = g_mouse_hide_count;
        g_sj.quit_to_dos = q;
        memset(g_screen, 0xEE, sizeof g_screen);
        title_menu_close();
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(hide + 1), N(g_mouse_hide_count));
        EXPECT_EQ(N(0xEE), N(g_screen[1000]));
        EXPECT_TRUE(dac_all(host_dac(), PAL_MTITLE));
        EXPECT_EQ(N(0), N(g_timer_suspended));
    }
}

// ---------------------------------------------------------------------------------- title_menu

// ML-1: P with DEFAULT.PTY: 1, title_play, the deadline's one draw, no box, the fade.
UTEST(menu, ML_1_play)
{
    MENU_CASE("ml1");
    events_on();
    size_t live = mem_test_live();
    key(W_MENU, 0, STEP_NS, K_P);
    EXPECT_EQ(N(1), N(menu_run()));
    EXPECT_EQ(N(1), N(g_sj.title_play));
    EXPECT_EQ(N(0), N(g_sj.quit_to_dos));
    EXPECT_EQ(N(after_draws(SEED, 1)), N(g_rand.seed));
    EXPECT_EQ(N(0), N(boxes));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(dac_all(host_dac(), 0));
}

// ML-2: P with DEFAULT.PTY only in the save folder and the installation: the box's text, the
// handler flag while it shows; Enter: the menu again, no play, one draw, the dispatcher reset;
// ESC: 0.
static uint8_t in_handler_seen;
static GADGET *active_seen;
static uint16_t gui_state_seen;
static void seen_in_handler(void) { in_handler_seen = g_sj.title_in_handler; }
static void seen_dispatcher(void)
{
    active_seen = g_gui_active;
    gui_state_seen = g_gui_state;
    in_handler_seen = (uint8_t)(in_handler_seen | (g_sj.title_in_handler << 1));
}

UTEST(menu, ML_2_play_without_party)
{
    MENU_CASE_WITH("ml2", PB_SANDBOX, 100, false);
    ASSERT_TRUE(put(fx.save, "DEFAULT.PTY", fx_pty, sizeof fx_pty));
    ASSERT_TRUE(put(fx.game, "DEFAULT.PTY", fx_pty, sizeof fx_pty));
    ASSERT_TRUE(content_set_installation(fx.game));
    events_on();
    in_handler_seen = 0;
    active_seen = (GADGET *)&fx;
    gui_state_seen = 0xFFFF;
    key(W_MENU, 0, STEP_NS, K_P);
    call(W_IN_HANDLER, 0, 300 * MS, seen_in_handler);
    key(W_IN_HANDLER, 0, 400 * MS, K_ENTER);
    call(W_IN_HANDLER, 0, 800 * MS, seen_dispatcher);
    esc(W_IN_HANDLER, 0, 1000 * MS);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(1), N(boxes));
    EXPECT_STREQ("YOU MUST CREATE A CAPTAIN", box_text);
    EXPECT_EQ(N(1), N(in_handler_seen));
    EXPECT_TRUE(active_seen == NULL);
    EXPECT_EQ(N(0), N(gui_state_seen));
    EXPECT_EQ(N(0), N(g_sj.title_play));
    EXPECT_EQ(N(after_draws(SEED, 1)), N(g_rand.seed));
}

// ML-3: ESC: 0, quit_to_dos, no draw, no fade.
UTEST(menu, ML_3_esc)
{
    MENU_CASE("ml3");
    esc(W_MENU, 0, STEP_NS);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(1), N(g_sj.quit_to_dos));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_TRUE(dac_all(host_dac(), PAL_MTITLE));
}

// ML-4: a right release (type 4) quits as ESC; a right press and a left release do not.
static void mouse_button(When when, uint64_t at, uint8_t button, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, button, x, y, 0};
    push(when, 0, at, in);
}

UTEST(menu, ML_4_right_release)
{
    MENU_CASE("ml4a");
    mouse_button(W_MENU, STEP_NS, 1, false, 10, 10);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(1), N(g_sj.quit_to_dos));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_TRUE(dac_all(host_dac(), PAL_MTITLE));

    MENU_CASE("ml4b");
    mouse_button(W_MENU, STEP_NS, 1, true, 10, 10);
    mouse_button(W_MENU, 2 * STEP_NS, 0, false, 10, 10);
    esc(W_MENU, 0, 4 * STEP_NS);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_GE(N(returned_at), N(4 * STEP_NS));
}

// ML-5: X, and a click on EXIT: 0, quit_to_dos, the deadline's draw, no fade.
UTEST(menu, ML_5_exit)
{
    MENU_CASE("ml5a");
    key(W_MENU, 0, STEP_NS, K_X);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(1), N(g_sj.quit_to_dos));
    EXPECT_EQ(N(after_draws(SEED, 1)), N(g_rand.seed));
    EXPECT_TRUE(dac_all(host_dac(), PAL_MTITLE));

    MENU_CASE("ml5b");
    mouse_button(W_MENU, STEP_NS, 0, true, 100, 163);
    mouse_button(W_MENU, STEP_NS + 50 * MS, 0, false, 100, 163);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(1), N(g_sj.quit_to_dos));
    EXPECT_EQ(N(after_draws(SEED, 1)), N(g_rand.seed));
}

// ML-6: a press on PLAY GAME held off it and back, released on it: off it g_gui_state 0 and the
// button raised (= REF); the release fires nothing.
static uint8_t play_seen;
static void seen_play(void) { play_seen = g_sj.title_play; }

static void mouse_move(uint64_t at, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    push(W_MENU, 0, at, in);
}

UTEST(menu, ML_6_press_held_off)
{
    MENU_CASE("ml6");
    snaps_clear();
    play_seen = 9;
    mouse_button(W_MENU, STEP_NS, 0, true, 100, 134);
    mouse_move(2 * STEP_NS, 10, 10);
    snap(W_MENU, 0, 3 * STEP_NS);
    mouse_move(4 * STEP_NS, 100, 134);
    mouse_button(W_MENU, 5 * STEP_NS, 0, false, 100, 134);
    call(W_MENU, 0, 6 * STEP_NS, seen_play);
    esc(W_MENU, 0, 7 * STEP_NS);
    EXPECT_EQ(N(0), N(menu_run()));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0), N(snaps[0].gui_state));
    EXPECT_EQ(N(0), N(play_seen));
    ref_draw(REF_MENU);
    EXPECT_TRUE(snap_is_ref(0));
}

// ML-7: the first button's group 99, then 101: P runs no handler, draws nothing.
UTEST(menu, ML_7_group)
{
    static const uint16_t groups[2] = {99, 101};
    for (int i = 0; i < 2; i++) {
        MENU_CASE_WITH(i == 0 ? "ml7a" : "ml7b", PB_GROUP, groups[i], true);
        key(W_MENU, 0, STEP_NS, K_P);
        esc(W_MENU, 0, 3 * STEP_NS);
        EXPECT_EQ(N(0), N(menu_run()));
        EXPECT_EQ(N(0), N(g_sj.title_play));
        EXPECT_EQ(N(SEED), N(g_rand.seed));
        EXPECT_GE(N(returned_at), N(3 * STEP_NS));
    }
}

// ML-8: buttons 13h (Q) and 17h (Z) in group 100: the reset and one draw each, nothing else.
static int16_t quit_seen;
static void seen_quit(void) { quit_seen = g_sj.quit_to_dos; }

UTEST(menu, ML_8_other_ids)
{
    MENU_CASE_WITH("ml8", PB_EXTRA, 100, true);
    quit_seen = 9;
    key(W_MENU, 0, STEP_NS, K_Q);
    key(W_MENU, 0, 2 * STEP_NS, K_Z);
    call(W_MENU, 0, 3 * STEP_NS, seen_quit);
    esc(W_MENU, 0, 4 * STEP_NS);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(0), N(quit_seen));
    EXPECT_EQ(N(0), N(g_sj.title_play));
    EXPECT_EQ(N(after_draws(SEED, 2)), N(g_rand.seed));
}

// ML-9: idle passes: the sphere's pixel names its frame, which moved on; the cursor MOU3 at the
// mouse.
static uint8_t sphere_px;
static int16_t sphere_frame;
static uint8_t cursor_px[4];
static void seen_sphere(void)
{
    sphere_px = tgt->bits[SPHERE_Y * W + SPHERE_X];
    sphere_frame = g_sj.title_sphere->frame;
    for (int i = 0; i < 4; i++) {
        cursor_px[i] = tgt->bits[(g_mouse_y + i / 2) * W + g_mouse_x + i % 2];
    }
}

UTEST(menu, ML_9_idle)
{
    MENU_CASE("ml9");
    call(W_MENU, 0, 1000 * MS, seen_sphere);
    esc(W_MENU, 0, 1100 * MS);
    EXPECT_EQ(N(0), N(menu_run()));
    // The player's frame is the next one to draw: the pixel is the one before it's.
    EXPECT_GT(N(sphere_frame), N(20));
    EXPECT_EQ(N(SPHERE_KEY + sphere_frame - 1), N(sphere_px));
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(N(0xD1 + i), N(cursor_px[i]));
    }
}

// ML-10: an empty PLAY.BTN (one bare GADGET): P fires nothing and nothing is fatal; ESC: 0.
UTEST(menu, ML_10_bare_gadget)
{
    MENU_CASE_WITH("ml10", PB_EMPTY, 100, true);
    key(W_MENU, 0, STEP_NS, K_P);
    esc(W_MENU, 0, 3 * STEP_NS);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(0), N(g_sj.title_play));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_GE(N(returned_at), N(3 * STEP_NS));
}

// ------------------------------------------------------------------------------ the deadlines

// The menu's passes seen at their presents: the last ticks of a menu pass before the n-th
// credits, and the ticks when the credits began and when the menu came back.
enum { CREDITS_MAX = 4 };
static uint16_t last_menu[CREDITS_MAX + 1];
static uint16_t credits_at[CREDITS_MAX + 1];
static uint16_t back_at[CREDITS_MAX + 1];
static bool seen_801;
static int prev_begun, prev_ended;

static void deadlines_hook(uint64_t now)
{
    (void)now;
    if (!menu_seen) {
        return;
    }
    if (credits_begun > prev_begun && credits_begun <= CREDITS_MAX) {
        credits_at[credits_begun] = g_timer_ticks;
    }
    if (credits_ended > prev_ended && credits_ended <= CREDITS_MAX) {
        back_at[credits_ended] = g_timer_ticks;
    }
    prev_begun = credits_begun;
    prev_ended = credits_ended;
    if (!in_credits && credits_begun < CREDITS_MAX) {
        last_menu[credits_begun + 1] = g_timer_ticks;
        if (credits_begun == 0 && g_timer_ticks == 801) {
            seen_801 = true;
        }
    }
}

static void deadlines_on(void)
{
    memset(last_menu, 0, sizeof last_menu);
    memset(credits_at, 0, sizeof credits_at);
    memset(back_at, 0, sizeof back_at);
    seen_801 = false;
    prev_begun = 0;
    prev_ended = 0;
    hook = deadlines_hook;
}

// CD-1: idle from the open: every pass up to 801 shows the menu, the credits at the first pass
// past it.
UTEST(menu, CD_1_first_credits)
{
    MENU_CASE("cd1");
    deadlines_on();
    esc(W_AFTER_CREDITS, 1, 500 * MS);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(1), N(credits_begun));
    EXPECT_TRUE(seen_801);
    EXPECT_EQ(N(801), N(last_menu[1]));
    // The credits' first callback comes after their pass's tick update or the one after it (R-3).
    EXPECT_GE(N(credits_at[1]), N(802));
    EXPECT_LE(N(credits_at[1]), N(803));
    EXPECT_EQ(N(after_draws(SEED, 1)), N(g_rand.seed));
}

// CD-2: after the credits, r from draws 109 (0), 110 (1) and 32767 (299): the next credits at the
// first pass past T0 + r + 900, T0 the ticks at the draw.
static int forced_draw;
static void force_draw(void) { g_rand.seed = state_for(forced_draw); }

UTEST(menu, CD_2_later_credits)
{
    static const int draws[3] = {109, 110, 32767};
    static const int rs[3] = {0, 1, 299};
    int exact = 0;
    for (int i = 0; i < 3; i++) {
        MENU_CASE(i == 0 ? "cd2a" : i == 1 ? "cd2b" : "cd2c");
        deadlines_on();
        forced_draw = draws[i];
        call(W_CREDITS, 1, 3000 * MS, force_draw);
        esc(W_AFTER_CREDITS, 2, 500 * MS);
        EXPECT_EQ(N(0), N(menu_run()));
        EXPECT_EQ(N(2), N(credits_begun));
        uint16_t deadline = (uint16_t)(back_at[1] + rs[i] + 900);
        EXPECT_LE(N(last_menu[2]), N(deadline));
        EXPECT_GE(N(credits_at[2]), N(deadline + 1));
        EXPECT_LE(N(credits_at[2]), N(deadline + 2));
        exact += last_menu[2] == deadline;
        EXPECT_EQ(N(after_draws(state_for(draws[i]), 2)), N(g_rand.seed));
    }
    // Non-vacuous: some run's menu pass sat at the deadline itself.
    EXPECT_GE(N(exact), N(1));
}

// CD-3: after ML-2's box, the next credits at the first pass past T0 + r + 800.
static bool box_done;
static uint16_t box_ticks;
static void box_hook(uint64_t now)
{
    (void)now;
    deadlines_hook(now);
    if (boxes > 0 && !box_done) {
        box_done = true;
        box_ticks = g_timer_ticks;
    }
}

UTEST(menu, CD_3_after_button)
{
    MENU_CASE_WITH("cd3", PB_SANDBOX, 100, false);
    events_on();
    deadlines_on();
    hook = box_hook;
    box_done = false;
    forced_draw = 110;
    key(W_MENU, 0, STEP_NS, K_P);
    call(W_IN_HANDLER, 0, 300 * MS, force_draw);
    key(W_IN_HANDLER, 0, 400 * MS, K_ENTER);
    esc(W_AFTER_CREDITS, 1, 500 * MS);
    EXPECT_EQ(N(0), N(menu_run()));
    ASSERT_TRUE(box_done);
    // r = 110 * 300 / 8000h = 1.
    uint16_t deadline = (uint16_t)(box_ticks + 1 + 800);
    EXPECT_LE(N(last_menu[1]), N(deadline));
    EXPECT_GE(N(credits_at[1]), N(deadline + 1));
    EXPECT_LE(N(credits_at[1]), N(deadline + 2));
}

// CD-4: the clock set to FF00h in the credits' second wait: the deadline wraps below the ticks,
// so the credits run again at the very next pass.
static void ticks_ff00(void) { g_timer_ticks = 0xFF00; }

UTEST(menu, CD_4_wrap)
{
    MENU_CASE("cd4");
    deadlines_on();
    call(W_CREDITS, 1, 9000 * MS, ticks_ff00);
    esc(W_AFTER_CREDITS, 2, 500 * MS);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(2), N(credits_begun));
    EXPECT_GE(N(back_at[1]), N(0xFF00));
    EXPECT_LE(N(credits_at[2] - back_at[1]), N(1));
}

// ------------------------------------------------------------------------------- the credits

// CR-1: the credits idle through: CYBTEXT at (20, 10) on NEBULA1, SSITEXT at (3, 5), each = REF
// with its DAC; then MTITLE and the chain = REF; the blocks freed; erasing off. CYBTEXT's fade out
// steps down from the palette kept before NEBULA1 (MTITLE's 40, so g_palette is above NEBULA1's 20
// with CYBTEXT drawn, which a fade from NEBULA1's own palette never reaches); the
// closing MTITLE is drawn and faded with the mouse hidden once, and shown again after.
static bool cyb_old_palette;
static bool ssi_seen;
static int credits_hide_max;
static void credits_hook(uint64_t now)
{
    (void)now;
    if (!in_credits || g_drawbuf_current == NULL) {
        return;
    }
    const uint8_t *bits = g_drawbuf_current->bits;
    if (bits[10 * W + 20] == 0x11 && g_palette[0] > PAL_NEBULA) {
        cyb_old_palette = true;
    }
    if (bits[5 * W + 3] == 0x51) {
        ssi_seen = true;
    }
    if (ssi_seen && bits[0] == pcx_px(0x80, 0, 0) && g_mouse_hide_count > credits_hide_max) {
        credits_hide_max = g_mouse_hide_count;
    }
}

static int16_t hide_after_credits;
static void seen_hide_after_credits(void) { hide_after_credits = g_mouse_hide_count; }

UTEST(menu, CR_1_pictures)
{
    MENU_CASE("cr1");
    snaps_clear();
    cyb_old_palette = false;
    ssi_seen = false;
    credits_hide_max = -1;
    hide_after_credits = -1;
    hook = credits_hook;
    snap(W_CREDITS, 1, 3400 * MS);
    snap(W_CREDITS, 1, 9000 * MS);
    snap(W_AFTER_CREDITS, 1, 400 * MS);
    call(W_AFTER_CREDITS, 1, 400 * MS, seen_hide_after_credits);
    esc(W_AFTER_CREDITS, 1, 500 * MS);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_TRUE(cyb_old_palette);
    EXPECT_TRUE(ssi_seen);
    EXPECT_EQ(N(1), N(credits_hide_max));
    EXPECT_EQ(N(0), N(hide_after_credits));
    ref_draw(REF_CYBTEXT);
    EXPECT_TRUE(snap_is_ref(0));
    EXPECT_TRUE(dac_all(snaps[0].dac, PAL_NEBULA));
    EXPECT_EQ(N(menu_live + 2), N(snaps[0].live));
    ref_draw(REF_SSITEXT);
    EXPECT_TRUE(snap_is_ref(1));
    EXPECT_TRUE(dac_all(snaps[1].dac, PAL_NEBULA));
    ref_draw(REF_MENU);
    EXPECT_TRUE(snap_is_ref(2));
    EXPECT_TRUE(dac_all(snaps[2].dac, PAL_MTITLE));
    EXPECT_EQ(N(menu_live), N(snaps[2].live));
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
}

// CR-2: each wait lasts 500 ticks: the ticks seen while the picture's palette stands after its
// fade in (rising to NEBULA1's 20, not yet falling) span 499: a pass's present is seen before its
// tick update, so the last pass seen in the wait is at start + 499 and the next one left it.
static uint16_t wait_first[2], wait_last[2];
static bool wait_seen[2];
static uint8_t dac_prev;
static bool dac_rising;
static int dac_picture;
static void waits_hook(uint64_t now)
{
    (void)now;
    if (!in_credits || g_drawbuf_current == NULL) {
        return;
    }
    const uint8_t *dac = host_dac();
    const uint8_t *bits = g_drawbuf_current->bits;
    int w = bits[10 * W + 20] == 0x11 ? 0 : bits[5 * W + 3] == 0x51 ? 1 : 2;
    if (w != dac_picture) {
        dac_picture = w;
        dac_rising = false;
    }
    if (dac[0] != dac_prev) {
        dac_rising = dac[0] > dac_prev;
        dac_prev = dac[0];
    }
    if (w == 2 || !dac_rising || dac[0] != PAL_NEBULA || dac[PAL - 1] != PAL_NEBULA) {
        return;
    }
    if (!wait_seen[w]) {
        wait_seen[w] = true;
        wait_first[w] = g_timer_ticks;
    }
    wait_last[w] = g_timer_ticks;
}

UTEST(menu, CR_2_waits)
{
    MENU_CASE("cr2");
    memset(wait_seen, 0, sizeof wait_seen);
    dac_prev = PAL_MTITLE;
    dac_rising = false;
    dac_picture = 0;
    hook = waits_hook;
    esc(W_AFTER_CREDITS, 1, 500 * MS);
    EXPECT_EQ(N(0), N(menu_run()));
    for (int w = 0; w < 2; w++) {
        EXPECT_TRUE(wait_seen[w]);
        int span = (uint16_t)(wait_last[w] - wait_first[w]);
        EXPECT_EQ(N(499), N(span));
    }
}

// CR-3: a key in each wait, a second key queued (in the second wait an ESC): each wait ends and
// the queued key is gone, so the menu goes on after the credits.
UTEST(menu, CR_3_key_ends_wait)
{
    MENU_CASE("cr3");
    snaps_clear();
    key(W_CREDITS, 1, 3000 * MS, K_A);
    key(W_CREDITS, 1, 3000 * MS, K_A);
    snap(W_CREDITS, 1, 4500 * MS);
    key(W_CREDITS, 1, 5000 * MS, K_A);
    key(W_CREDITS, 1, 5000 * MS, K_ESC);
    call(W_AFTER_CREDITS, 1, 600 * MS, seen_quit);
    esc(W_AFTER_CREDITS, 1, 800 * MS);
    quit_seen = 9;
    EXPECT_EQ(N(0), N(menu_run()));
    ref_draw(REF_SSITEXT);
    EXPECT_TRUE(snap_is_ref(0));
    EXPECT_EQ(N(0), N(quit_seen));
    EXPECT_EQ(N(1), N(credits_ended));
}

// CR-4: the clock at FF00h before the first wait: its deadline wraps to 00F4h + the ticks of the
// fade, below the ticks, so the wait (and the second) ends at once: the credits take well under
// the 1000 ticks of two waits.
static uint64_t credits_from, credits_to;
static void credits_from_now(void) { credits_from = now_ns; }
static void credits_to_now(void) { credits_to = now_ns; }

UTEST(menu, CR_4_wait_wraps)
{
    MENU_CASE("cr4");
    call(W_CREDITS, 1, 0, credits_from_now);
    call(W_CREDITS, 1, 0, ticks_ff00);
    call(W_AFTER_CREDITS, 1, 0, credits_to_now);
    esc(W_AFTER_CREDITS, 2, 500 * MS);
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_GT(N(credits_to), N(credits_from));
    EXPECT_LT(N(credits_to - credits_from), N(4000 * MS));
}

// ---------------------------------------------------------------------------- CREATE CAPTAIN

// The captain creation's keys from the warning on (test_captain.c's STD: CONTINUE, FIGHTER,
// LAWFUL GOOD, HUMAN, MALE, Enter at the name), 200 ms apart after C at the menu.
static void creation_keys(void)
{
    static const uint8_t keys[6] = {K_E, K_F, K_1, K_H, K_M, K_ENTER};
    key(W_MENU, 0, STEP_NS, K_C);
    for (int i = 0; i < 6; i++) {
        key(W_MENU, 0, STEP_NS * (uint64_t)(i + 2), keys[i]);
    }
}

// What the observer saw at the warning, at the sheet and in the story.
static uint8_t warn_cursor_mou2;
static PARTY party_at_sheet;
static uint32_t rand_at_sheet;
static bool story_buf_null;
static void seen_warning(void)
{
    snap_take(0);
    warn_cursor_mou2 = image_is(g_sj.mouse_cursor_image, "MOU2.MSH") ? 1 : 0;
}
static void seen_sheet(void)
{
    party_at_sheet = g_party;
    rand_at_sheet = g_rand.seed;
}
static void seen_story(void) { story_buf_null = g_unpack_buf == NULL; }
// The scroller's delay and song as the story runs (scroller_run's 0, 0: the delay 19h, song 0).
static SharedTestScroller story_scroller;
static void seen_scroller(void) { shared_test_scroller(&story_scroller); }
static uint32_t back_title_ticks;
static uint16_t back_clock;
static int16_t back_hide;
static void seen_back(void)
{
    back_title_ticks = g_sj.title_ticks;
    back_clock = g_timer_ticks;
    back_hide = g_mouse_hide_count;
}

// The story ended by Enter after its opening fades and flush, ESC after the title is back.
static void story_end(void)
{
    call(W_STORY, 0, 200 * MS, seen_story);
    call(W_STORY, 0, 1400 * MS, seen_scroller);
    key(W_STORY, 0, 1500 * MS, K_ENTER);
    snap(W_BACK, 0, 300 * MS);
    esc(W_BACK, 0, 500 * MS);
}

// OB-1: C, EXIT at the warning: MOU2 and the colours B0h/B5h/BAh at the warning, MOU3 after;
// hit-point bars off in memory, PREFS.DAT not written; no sheet and DEFAULT.PTY unchanged; the
// story with g_unpack_buf NULL, then a new block; the sphere again at (133, 59); the handler (the
// clock at 1, title_ticks counting); MTITLE and the chain = REF; the mouse shown after the handler
// (hidden once more by the close only); the story's scroller with delay 0 (19h) and song 0; the
// live blocks balanced (the cursor, the sphere and the buffer each freed before their reload).
UTEST(menu, OB_1_cancel)
{
    MENU_CASE("ob1");
    snaps_clear();
    g_prefs.hp_bars = 1;
    g_mouse_hide_count = 1;
    memset(&story_scroller, 0x55, sizeof story_scroller);
    back_hide = -1;
    size_t live = mem_test_live();
    key(W_MENU, 0, STEP_NS, K_C);
    call(W_MENU, 0, 2 * STEP_NS, seen_warning);
    snap_next = 1;
    key(W_MENU, 0, 3 * STEP_NS, K_X);
    call(W_BACK, 0, 100 * MS, seen_back);
    story_end();
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(0), N(back_hide));
    EXPECT_EQ(N(1), N(g_mouse_hide_count));
    EXPECT_EQ(N(0x19), N(story_scroller.delay));
    EXPECT_EQ(N(0), N(story_scroller.song));
    EXPECT_EQ(N(1), N(warn_cursor_mou2));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0xB0), N(snaps[0].light));
    EXPECT_EQ(N(0xB5), N(snaps[0].face));
    EXPECT_EQ(N(0xBA), N(snaps[0].dark));
    EXPECT_TRUE(image_is(g_sj.mouse_cursor_image, "MOU3.MSH"));
    EXPECT_EQ(N(0), N(g_prefs.hp_bars));
    EXPECT_TRUE(absent(fx.current, "PREFS.DAT"));
    EXPECT_TRUE(g_mage_spell_names[0] == NULL);
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", fx_pty, sizeof fx_pty));
    EXPECT_TRUE(story_buf_null);
    EXPECT_TRUE(g_unpack_buf != NULL);
    ASSERT_TRUE(g_sj.title_sphere != NULL);
    EXPECT_EQ(N(SPHERE_X), N(g_sj.title_sphere->x));
    EXPECT_EQ(N(SPHERE_Y), N(g_sj.title_sphere->y));
    EXPECT_LT(N(back_clock), N(30));
    EXPECT_GT(N(g_sj.title_ticks), N(back_title_ticks + 20));
    EXPECT_EQ(N(after_draws(SEED, 1)), N(g_rand.seed));
    ref_draw(REF_MENU);
    EXPECT_TRUE(snap_is_ref(1));
    EXPECT_TRUE(dac_all(snaps[1].dac, PAL_MTITLE));
}

// The model of DEFAULT.PTY: the party seen at the sheet with n RE-ROLLs on its stream, then the
// gold drawn; the stream after the gold and the deadline's draw.
static PARTY model_party;
static uint32_t model_rand;

static void model_after_sheet(int rerolls)
{
    model_party = party_at_sheet;
    BorlandRand r = {rand_at_sheet};
    for (int i = 0; i < rerolls; i++) {
        char_roll(&model_party.crew[0], &r);
    }
    int16_t quarter = (int16_t)(((int32_t)brand_rand(&r) * 4) / 0x8000 + 3);
    model_party.crew[0].gold += (int32_t)quarter * 1000;
    (void)brand_rand(&r);
    model_rand = r.seed;
}

static bool party_file_is_model(void)
{
    static uint8_t want[PARTY_SIZE];
    world_party_write(&model_party, want);
    return file_is(fx.current, "DEFAULT.PTY", want, sizeof want);
}

// A whole creation (creation_keys), then at the sheet the keys given, 300 ms apart from 300 ms
// after it showed, then the story.
static void sheet_keys(const uint8_t *keys, int n)
{
    creation_keys();
    call(W_SHEET, 0, 250 * MS, seen_sheet);
    for (int i = 0; i < n; i++) {
        key(W_SHEET, 0, 300 * MS * (uint64_t)(i + 1), keys[i]);
    }
    story_end();
}

// OB-2: a creation, OK at once: crew[0] the sheet's with the gold, DEFAULT.PTY as MODEL, the
// draws the gold's and the deadline's after the sheet.
UTEST(menu, OB_2_created)
{
    MENU_CASE("ob2");
    snaps_clear();
    static const uint8_t keys[1] = {K_O};
    sheet_keys(keys, 1);
    size_t live = mem_test_live();
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(live), N(mem_test_live()));
    model_after_sheet(0);
    EXPECT_EQ(N(model_party.crew[0].gold), N(g_party.crew[0].gold));
    EXPECT_EQ(0, memcmp(&model_party.crew[0], &g_party.crew[0], sizeof(CHARACTER)));
    EXPECT_TRUE(party_file_is_model());
    EXPECT_EQ(N(model_rand), N(g_rand.seed));
}

// OB-3: RE-ROLL twice, then OK: crew[0] after two char_rolls (not one) with the gold. The sheet is
// crew[0]'s: the box shown again after the first RE-ROLL differs from the first one (a sheet of
// any other character would not change with crew[0]'s roll).
UTEST(menu, OB_3_rerolls)
{
    MENU_CASE("ob3");
    snaps_clear();
    snap(W_SHEET, 0, 250 * MS);
    snap(W_SHEET, 0, 550 * MS);
    static const uint8_t keys[3] = {K_R, K_R, K_O};
    sheet_keys(keys, 3);
    size_t live = mem_test_live();
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(live), N(mem_test_live()));
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    long changed = 0;
    for (int y = 50; y < 170; y++) {
        for (int x = 86; x < 226; x++) {
            changed += snaps[0].tgt[y * W + x] != snaps[1].tgt[y * W + x];
        }
    }
    EXPECT_GT(N(changed), N(10));
    model_after_sheet(2);
    EXPECT_EQ(0, memcmp(&model_party.crew[0], &g_party.crew[0], sizeof(CHARACTER)));
    EXPECT_TRUE(party_file_is_model());
    EXPECT_EQ(N(model_rand), N(g_rand.seed));
    PARTY once = party_at_sheet;
    BorlandRand r = {rand_at_sheet};
    char_roll(&once.crew[0], &r);
    EXPECT_NE(0, memcmp(&once.crew[0], &model_party.crew[0], offsetof(CHARACTER, gold)));
}

// OB-4: the gold's draws at the quarters' edges: 3000-6000; then the 32-bit sum at its top: a gold
// set at the sheet whose sum wraps past 7FFFFFFFh, lands exactly on 80000000h, and exactly on
// 7FFFFFFFh (C-5: 32 bits, as the original's add).
static bool forced_gold_set;
static int32_t forced_gold;
static void force_gold(void)
{
    rand_at_sheet = state_for(forced_draw);
    if (forced_gold_set) {
        g_party.crew[0].gold = forced_gold;
    }
    party_at_sheet = g_party;
    g_rand.seed = rand_at_sheet;
}

// The original's 32-bit sum, as a signed value.
static long long gold_sum(int32_t gold, int32_t add)
{
    long long v = (long long)gold + add;
    return v > 0x7FFFFFFFLL ? v - 0x100000000LL : v;
}

UTEST(menu, OB_4_gold)
{
    enum { ROWS = 11 };
    static const int draws[ROWS] = {0, 8191, 8192, 16383, 16384, 24575, 24576, 32767, 0, 0, 32767};
    static const int32_t adds[ROWS] = {3000, 3000, 4000, 4000, 5000, 5000,
                                       6000, 6000, 3000, 3000, 6000};
    static const int32_t golds[3] = {0x7FFFFFFF - 1000, 0x7FFFFFFF - 2999, 0x7FFFFFFF - 6000};
    for (int i = 0; i < ROWS; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "ob4_%d", i);
        MENU_CASE(leaf);
        snaps_clear();
        forced_draw = draws[i];
        forced_gold_set = i >= 8;
        forced_gold = i >= 8 ? golds[i - 8] : 0;
        creation_keys();
        call(W_SHEET, 0, 250 * MS, force_gold);
        key(W_SHEET, 0, 300 * MS, K_O);
        story_end();
        size_t live = mem_test_live();
        EXPECT_EQ(N(0), N(menu_run()));
        EXPECT_EQ(N(live), N(mem_test_live()));
        if (forced_gold_set) {
            EXPECT_EQ(N(forced_gold), N(party_at_sheet.crew[0].gold));
        }
        EXPECT_EQ(gold_sum(party_at_sheet.crew[0].gold, adds[i]), N(g_party.crew[0].gold));
    }
    // The three rows at the top: past it (negative), on 80000000h, on 7FFFFFFFh.
    EXPECT_LT(gold_sum(golds[0], 3000), 0LL);
    EXPECT_EQ(gold_sum(golds[1], 3000), -0x80000000LL);
    EXPECT_EQ(gold_sum(golds[2], 6000), 0x7FFFFFFFLL);
}

// OB-5: ESC on the sheet, and ESC while ITEMS is held: as OK; after the handler the dispatcher
// is reset (no active control, state 0).
UTEST(menu, OB_5_sheet_esc)
{
    MENU_CASE("ob5a");
    snaps_clear();
    static const uint8_t keys[1] = {K_ESC};
    sheet_keys(keys, 1);
    call(W_BACK, 0, 400 * MS, seen_dispatcher);
    active_seen = (GADGET *)&fx;
    gui_state_seen = 0xFFFF;
    size_t live = mem_test_live();
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(live), N(mem_test_live()));
    model_after_sheet(0);
    EXPECT_TRUE(party_file_is_model());
    EXPECT_TRUE(active_seen == NULL);
    EXPECT_EQ(N(0), N(gui_state_seen));

    MENU_CASE("ob5b");
    snaps_clear();
    creation_keys();
    call(W_SHEET, 0, 250 * MS, seen_sheet);
    mouse_button(W_SHEET, 300 * MS, 0, true, 86 + 4 + 10, 50 + 102 + 5);
    key(W_SHEET, 0, 600 * MS, K_ESC);
    story_end();
    call(W_BACK, 0, 400 * MS, seen_dispatcher);
    active_seen = (GADGET *)&fx;
    gui_state_seen = 0xFFFF;
    live = mem_test_live();
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(live), N(mem_test_live()));
    model_after_sheet(0);
    EXPECT_TRUE(party_file_is_model());
    EXPECT_TRUE(active_seen == NULL);
    EXPECT_EQ(N(0), N(gui_state_seen));
}

// OB-6: the sheet at (86, 50): its box differs from the screen behind it, nothing else changed;
// ITEMS opens the inventory, whose EXIT goes back to the sheet; OK then ends it.
UTEST(menu, OB_6_sheet)
{
    MENU_CASE("ob6");
    snaps_clear();
    creation_keys();
    snap(W_TIME, 0, 7 * STEP_NS + 50 * MS);
    snap(W_SHEET, 0, 250 * MS);
    key(W_SHEET, 0, 300 * MS, K_I);
    snap(W_SHEET, 0, 550 * MS);
    key(W_SHEET, 0, 600 * MS, K_X);
    call(W_SHEET, 0, 850 * MS, seen_sheet);
    key(W_SHEET, 0, 900 * MS, K_O);
    story_end();
    size_t live = mem_test_live();
    EXPECT_EQ(N(0), N(menu_run()));
    EXPECT_EQ(N(live), N(mem_test_live()));
    ASSERT_TRUE(snaps[1].taken && snaps[2].taken);
    long inside = 0;
    for (int y = 50; y < 170; y++) {
        for (int x = 86; x < 226; x++) {
            inside += snaps[1].tgt[y * W + x] != snaps[2].tgt[y * W + x];
        }
    }
    EXPECT_GT(N(inside), N(100));
    model_after_sheet(0);
    EXPECT_TRUE(party_file_is_model());
}

// ------------------------------------------------------------------------------------ sj_main

// What the observer saw at the menu of sj_main.
typedef struct AtMenu {
    bool seen;
    uint16_t unpack_size;
    bool unpack;
    bool sphere_at;
    uint32_t rand;
    bool drawbuf;
    bool cursor_mou3;
    uint16_t erase;
    PREFS prefs;
    // [DR-1.0.1 #374] g_sound_enabled and mel_music_is_playing at the menu.
    int16_t sound_enabled;
    int16_t playing;
} AtMenu;

static AtMenu at_menu;

static void seen_menu(void)
{
    at_menu.seen = true;
    at_menu.unpack_size = g_unpack_buf_size;
    at_menu.unpack = g_unpack_buf != NULL;
    at_menu.sphere_at = g_sj.title_sphere != NULL && g_sj.title_sphere->x == SPHERE_X &&
                        g_sj.title_sphere->y == SPHERE_Y;
    at_menu.rand = g_rand.seed;
    const DRAWBUF *db = g_drawbuf_current;
    // C-7's drawbuf_create(width, height, 0, 32h, 0, 0, &(0, 0), &(0, 0)): no erase list.
    at_menu.drawbuf = db != NULL && db == g_sj.main_drawbuf && db->width == W && db->height == H &&
                      db->n_update == N_UPDATE && db->pos.x == 0 && db->pos.y == 0 &&
                      db->margin.x == 0 && db->margin.y == 0 && db->erase == NULL &&
                      db->erase_buf == NULL && db->n_erase == 0;
    at_menu.cursor_mou3 = image_is(g_sj.mouse_cursor_image, "MOU3.MSH");
    at_menu.erase = g_drawbuf_erase_enabled;
    at_menu.prefs = g_prefs;
    at_menu.sound_enabled = g_sound_enabled; // [DR-1.0.1 #374]
    at_menu.playing = mel_music_is_playing();
}

// The spy a case registers at the menu: its calls and what each saw.
static int spy_calls;
static uint16_t spy_size[2];
static uint16_t spy_erase[2];
static bool spy_no_drawbuf[2];
static void spy(void)
{
    if (spy_calls < 2) {
        spy_size[spy_calls] = g_unpack_buf_size;
        spy_erase[spy_calls] = g_drawbuf_erase_enabled;
        spy_no_drawbuf[spy_calls] = g_drawbuf_current == NULL;
    }
    spy_calls++;
}
static void spy_on(void) { shutdown_register(spy, "spy"); }

// An sj_main case: the fixture (PREFS.DAT: music, or none when < 0), Space in the sequence, the
// menu seen and the spy registered, then the key.
static void sj_case_keys(uint8_t menu_key)
{
    memset(&at_menu, 0, sizeof at_menu);
    spy_calls = 0;
    key(W_SEQUENCE, 0, 100 * MS, K_SPACE);
    call(W_MENU, 0, 300 * MS, seen_menu);
    call(W_MENU, 0, 300 * MS, spy_on);
    key(W_MENU, 0, 400 * MS, menu_key);
}

static bool prefs_file(int music)
{
    if (music < 0) {
        return true;
    }
    uint8_t b[8] = {(uint8_t)music, 1, 1, 1, 2, 0, 3, 0};
    return put(fx.current, "PREFS.DAT", b, sizeof b);
}

#define SJ_CASE(leaf, music)                                                                       \
    do {                                                                                           \
        ASSERT_TRUE(setup(leaf));                                                                  \
        ASSERT_TRUE(prefs_file(music));                                                            \
        observe();                                                                                 \
    } while (0)

// SM-1: Space, Space, ESC: 0 and no SF3; at the menu the buffer's size 64000 and a block, the
// sphere at (133, 59), the stream seeded from brand_time in the same second (nothing drew), the
// draw buffer current (320 x 200, 50 rectangles), the cursor MOU3, erasing off.
UTEST(menu, SM_1_sj_main_quit)
{
    SJ_CASE("sm1", 1);
    sj_case_keys(K_ESC);
    BorlandRand want = {0};
    brand_srand(&want, (uint16_t)brand_time(NULL));
    EXPECT_EQ(N(0), N(sj_run()));
    EXPECT_EQ(N(-1), N(fake_sf3_mode));
    ASSERT_TRUE(at_menu.seen);
    EXPECT_EQ(N(64000), N(at_menu.unpack_size));
    EXPECT_TRUE(at_menu.unpack);
    EXPECT_TRUE(at_menu.sphere_at);
    EXPECT_EQ(N(want.seed), N(at_menu.rand));
    EXPECT_TRUE(at_menu.drawbuf);
    EXPECT_TRUE(at_menu.cursor_mou3);
    EXPECT_EQ(N(0), N(at_menu.erase));
    EXPECT_EQ(N(0), N(rec_count(AUDIO_CALL_MUSIC_STOP, 0))); // [DR-1.0.1 #375] TM-3: no stop
}

// SM-2: no key until the menu: INTRO.BDA's key frame shown at (0, 0), then a black target and DAC
// (the clear from (0, 0)), then NEBULA1, in that order.
static int sm2_phase;
static void sm2_hook(uint64_t now)
{
    (void)now;
    const DRAWBUF *db = g_drawbuf_current;
    if (db == NULL || db->bits == NULL || sm2_phase >= 3) {
        return;
    }
    const uint8_t *b = db->bits;
    if (sm2_phase == 0 && b[0] == 0x20) {
        sm2_phase = 1;
    } else if (sm2_phase == 1) {
        const uint8_t *dac = host_dac();
        bool black = true;
        for (int i = 0; i < PAL && black; i++) {
            black = dac[i] == 0;
        }
        for (int i = 0; i < SCREEN && black; i++) {
            black = b[i] == 0;
        }
        if (black) {
            sm2_phase = 2;
        }
    } else if (sm2_phase == 2 && b[0] == pcx_px(0x40, 0, 0) &&
               b[W * H - 1] == pcx_px(0x40, 319, 199)) {
        sm2_phase = 3;
    }
}

UTEST(menu, SM_2_intro_order)
{
    SJ_CASE("sm2", 1);
    sm2_phase = 0;
    memset(&at_menu, 0, sizeof at_menu);
    hook = sm2_hook;
    call(W_MENU, 0, 300 * MS, seen_menu);
    key(W_MENU, 0, 400 * MS, K_ESC);
    EXPECT_EQ(N(0), N(sj_run()));
    EXPECT_EQ(N(3), N(sm2_phase));
    EXPECT_TRUE(at_menu.seen);
}

// SM-3: PREFS.DAT with music 1, with 0, and none: g_prefs the file's bytes, or zero.
UTEST(menu, SM_3_prefs)
{
    static const int music[3] = {1, 0, -1};
    for (int i = 0; i < 3; i++) {
        SJ_CASE(i == 0 ? "sm3a" : i == 1 ? "sm3b" : "sm3c", music[i]);
        sj_case_keys(K_ESC);
        EXPECT_EQ(N(0), N(sj_run()));
        ASSERT_TRUE(at_menu.seen);
        PREFS want = {0};
        if (music[i] >= 0) {
            want.music = (uint8_t)music[i];
            want.sound = 1;
            want.button_anims = 1;
            want.hp_bars = 1;
            want.difficulty = 2;
            want.combat_delay = 3;
        }
        EXPECT_EQ(N(want.music), N(at_menu.prefs.music));
        EXPECT_EQ(N(want.sound), N(at_menu.prefs.sound));
        EXPECT_EQ(N(want.button_anims), N(at_menu.prefs.button_anims));
        EXPECT_EQ(N(want.hp_bars), N(at_menu.prefs.hp_bars));
        EXPECT_EQ(N(want.difficulty), N(at_menu.prefs.difficulty));
        EXPECT_EQ(N(want.combat_delay), N(at_menu.prefs.combat_delay));
        // [DR-1.0.1 #375] TM-1 (CP_375 D-4 a): up to the zoom's first sound 6, sj_main's song 0
        // with music on, then the zoom handler's (Mel down: none plays).
        int six = rec_find(AUDIO_CALL_SOUND_PLAY, 6);
        ASSERT_GE(N(six), N(0));
        EXPECT_STREQ(music[i] == 1 ? "init play 0 play 0 sound 6" : "init play 0 sound 6",
                     rec_slice(0, six + 1));
    }
}

// SM-4: P with DEFAULT.PTY: SF3 once with 3; the spy twice, first in shutdown_run_all with the
// buffer's size 64000, erasing on and the draw buffer freed, then in proc_exec's pass after
// decomp_buffer_free (size 0).
UTEST(menu, SM_4_sj_main_play)
{
    SJ_CASE("sm4", 1);
    sj_case_keys(K_P);
    EXPECT_EQ(N(0), N(sj_run()));
    EXPECT_EQ(N(3), N(fake_sf3_mode));
    EXPECT_EQ(N(2), N(spy_calls));
    EXPECT_EQ(N(64000), N(spy_size[0]));
    EXPECT_EQ(N(1), N(spy_erase[0]));
    EXPECT_TRUE(spy_no_drawbuf[0]);
    EXPECT_EQ(N(0), N(spy_size[1]));
    // [DR-1.0.1 #375] TM-2: one stop, after it only shutdowns when SF3 runs: sound_shutdown in
    // shutdown_run_all and again in proc_exec's pass, as the spy runs twice.
    EXPECT_EQ(N(1), N(rec_count(AUDIO_CALL_MUSIC_STOP, 0)));
    int stop = rec_find(AUDIO_CALL_MUSIC_STOP, 0);
    ASSERT_GE(N(stop), N(0));
    EXPECT_STREQ("stop shutdown shutdown", rec_slice(stop, fake_sf3_rec));
}

// SM-5: X: no E1, the spy once (X1's pass), 0.
UTEST(menu, SM_5_sj_main_exit)
{
    SJ_CASE("sm5", 1);
    sj_case_keys(K_X);
    EXPECT_EQ(N(0), N(sj_run()));
    EXPECT_EQ(N(-1), N(fake_sf3_mode));
    EXPECT_EQ(N(1), N(spy_calls));
    EXPECT_EQ(N(1), N(spy_erase[0]));
    EXPECT_EQ(N(0), N(rec_count(AUDIO_CALL_MUSIC_STOP, 0))); // [DR-1.0.1 #375] TM-3: no stop
}

// [DR-1.0.1 #374] SM-6's SJ entry: the flag 0, then sj_main.
static void sm6_sj(void)
{
    g_sound_enabled = 0;
    sj_main();
}

// [DR-1.0.1 #374] SM-6 (CP_374 §4, D-13): song 0 built (ST1_GR1.XMI, 24,000 ticks) with the
// library, music on; sj_main entered with the flag 0. At the menu the flag is 1 and the song plays:
// sj_main's write precedes its lib_init(3), which started Mel.
UTEST(menu, SM_6_sound_flag)
{
    SJ_CASE("sm6", 1);
    static const uint8_t lib[2][2] = {{0, 0}, {1, 0}};
    ASSERT_TRUE(audio_test_write_song(fx.game, 0, 24000, lib, 2));
    ASSERT_TRUE(audio_test_write_library(fx.game, lib, 2));
    ASSERT_TRUE(content_set_installation(fx.game));
    sj_case_keys(K_ESC);
    static const ModuleEntries entries = {sm6_sj, fake_sf3, NULL};
    EXPECT_EQ(N(0), N(sj_run_with(&entries)));
    ASSERT_TRUE(at_menu.seen);
    EXPECT_EQ(N(1), N(at_menu.sound_enabled));
    EXPECT_EQ(N(1), N(at_menu.playing));
    EXPECT_EQ(N(1), N(g_sound_enabled));
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
}

// ------------------------------------------------------------------------------ the sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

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

// The sandbox as installation, its DEFAULT.PTY and PREFS.DAT in the scratch current game.
static bool sandbox_setup(const char *leaf)
{
    static uint8_t pty[PARTY_SIZE];
    uint8_t prefs[8];
    if (!setup(leaf) || sandbox_file("DEFAULT.PTY", pty, sizeof pty) != PARTY_SIZE ||
        sandbox_file("PREFS.DAT", prefs, sizeof prefs) != sizeof prefs ||
        !put(fx.current, "DEFAULT.PTY", pty, PARTY_SIZE) ||
        !put(fx.current, "PREFS.DAT", prefs, sizeof prefs)) {
        return false;
    }
    return content_set_installation(game_dir());
}

// The sandbox's pictures compared inside the run, with its own fonts and files: snapshot n, then
// a REF buffer made, drawn with the screen's script and freed again, the current buffer kept (the
// run's blocks are gone once app_dispatch returns). The sphere's rectangle masked.
static bool sbx_ok[SNAPS];

static void sbx_compare(int n, RefScreen which)
{
    snap_take(n);
    DRAWBUF *cur = g_drawbuf_current;
    ref = buffer_p();
    drawbuf_select(cur);
    const uint8_t *d = g_sj.title_sphere->data;
    mask_sphere.x1 = SPHERE_X;
    mask_sphere.y1 = SPHERE_Y;
    mask_sphere.x2 = (int16_t)(SPHERE_X + (d[4] | (d[5] << 8)) - 1);
    mask_sphere.y2 = (int16_t)(SPHERE_Y + (d[6] | (d[7] << 8)) - 1);
    ref_draw(which);
    sbx_ok[n] = snap_is_ref(n);
    drawbuf_free(ref);
    ref = NULL;
    mask_sphere = (RECT){SPHERE_X, SPHERE_Y, SPHERE_X, SPHERE_Y};
}

static void sbx_menu(void) { sbx_compare(0, REF_MENU); }
static void sbx_cybtext(void) { sbx_compare(1, REF_CYBTEXT); }
static void sbx_ssitext(void) { sbx_compare(2, REF_SSITEXT); }

// SBX-1: the sandbox, SM-4's keys: SF3 with 3; the menu = REF from the sandbox's MTITLE.PCX and
// PLAY.BTN.
UTEST(menu_sandbox, SBX_1_play)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-1 needs the sandbox's files");
    }
    ASSERT_TRUE(sandbox_setup("sbx1"));
    observe();
    snaps_clear();
    memset(sbx_ok, 0, sizeof sbx_ok);
    sj_case_keys(K_P);
    call(W_MENU, 0, 350 * MS, sbx_menu);
    EXPECT_EQ(N(0), N(sj_run()));
    EXPECT_EQ(N(3), N(fake_sf3_mode));
    EXPECT_TRUE(snaps[0].taken);
    EXPECT_TRUE(sbx_ok[0]);
}

// SBX-2: the sandbox, idle to the credits: CYBTEXT and SSITEXT = REF.
UTEST(menu_sandbox, SBX_2_credits)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-2 needs the sandbox's files");
    }
    ASSERT_TRUE(sandbox_setup("sbx2"));
    observe();
    snaps_clear();
    memset(sbx_ok, 0, sizeof sbx_ok);
    key(W_SEQUENCE, 0, 100 * MS, K_SPACE);
    call(W_CREDITS, 1, 3400 * MS, sbx_cybtext);
    call(W_CREDITS, 1, 10500 * MS, sbx_ssitext);
    esc(W_AFTER_CREDITS, 1, 500 * MS);
    EXPECT_EQ(N(0), N(sj_run()));
    EXPECT_TRUE(snaps[1].taken && snaps[2].taken);
    EXPECT_TRUE(sbx_ok[1]);
    EXPECT_TRUE(sbx_ok[2]);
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

// TRC-1: sj_main, P without DEFAULT.PTY, Enter, idle to the credits, ESC (traced): the first
// calls in the original's order; rand.tsv's seed row names sj_main.
UTEST(menu_trace, TRC_1_functions)
{
    ASSERT_TRUE(setup_with("trc1", PB_SANDBOX, 100, false));
    observe();
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", fx.root);
    ASSERT_TRUE(host_make_dirs(dir));
    key(W_SEQUENCE, 0, 100 * MS, K_SPACE);
    key(W_MENU, 0, 300 * MS, K_P);
    key(W_IN_HANDLER, 0, 400 * MS, K_ENTER);
    esc(W_AFTER_CREDITS, 1, 500 * MS);
    trace_enable(dir);
    EXPECT_EQ(N(0), N(sj_run()));
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[8] = {
        "sj_main",         "title_sequence",       "title_menu",    "title_menu_open",
        "title_menu_tick", "title_menu_on_button", "title_credits", "title_menu_close"};
    long prev = 0;
    for (int i = 0; i < 8; i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(strstr(text, "0\tseed\tsj_main\t") != NULL);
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
        fprintf(stderr, "test_title_menu: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
