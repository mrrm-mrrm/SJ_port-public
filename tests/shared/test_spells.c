// [DR-1.0.1 #101] shared.spells (TA-1.0.1.4 §4.5, §8, AD-7, AD-9 (k); GD-1.0.1 RL-1, RL-4, RL-5,
// PD-65, AC-31; coding plan CP_101 §4, D-8): game/shared's spell_heal_all, item_identify_screen,
// spell_identify, spell_list_memorized, spell_list_studyable, spell_wisdom_bonus,
// spell_study_screen, spell_cast_screen and char_sheet_screen.
//
// Four suites. spells always runs. Each case starts from the program image of every module it
// touches, a scratch installation (SCRATCH/<case>/game) of synthetic test data (SHOWC.BTN,
// SHOWCR.BTN, ITEMGET.BTN, SPLBOOK.BTN, SPLLOOK.BTN and ITMLOOK.BTN with the controls SJ_decomp's
// tools/fmt/btn.py --json lists for the sandbox's files, written field by field; GUIUP.MSH,
// GUIDOWN.MSH; MUSPELLS.DAT "MU00"-"MU68" and CLSPELLS.DAT "CL00"-"CL36") and a scratch current
// game (SCRATCH/<case>/current) holding a synthetic DEFAULT.PIM: not game data (REQ-1.0.1 NFR-7).
// Identity fonts, a 320 x 200 target filled with the pattern P and virtual time with an observer
// that pushes host events, arms an allocation failure and takes snapshots. Pictures are checked
// against REF, a second buffer filled with P on which the case replays its own literal call script
// (the panel, its own btn_load chain moved and coloured, the title, a list and slider chain it
// builds with the rows, marks, current and top it expects, the labels and summaries, the disabled
// buttons; char_sheet_draw and the GUI's primitives, which shared.sheet and gui.* prove) with the
// offsets, ids, texts and colours of the disassembly (SJ_decomp work/xmatch/disasm_sj.txt
// 0x378d0-0x39b1f, 0x3a757-0x3ac33; CP_101 C-1-C-7, D-2), never values taken from the code under
// test. An EV_MESSAGE_BOX subscriber records each message box's text in order. spells_sandbox reads
// SJPORT_GAME_DIR's five .BTN files, spell lists, DEFAULT.PTY and DEFAULT.PIM and skips without it;
// spells_trace exists only under SJPORT_TRACE. Every case asserts the hand-off store empty first
// and clears it last.
//
// Built a second time with SHARED_SPELLS_EXITS as test_shared_spells_exits, whose spells_exit
// cases end the process; CTest runs each through tests/app/expect_exit.cmake and matches its
// stderr. main refuses to run without SDL's dummy video driver, which keeps every fatal's box on
// stderr.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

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
// The plan's event steps: 100 ms apart, far more than a pass of a screen or a box takes, so each
// scripted event comes one step after the screen that reads it opened (CP_101 R-2).
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

enum { W = 320, H = 200, SCREEN = W * H, N_UPDATE = 50, SLOTS = 16, CREW = 10, LINES = 79 };

// The plan's place and colour of the screens.
enum { X0 = 90, Y0 = 40, COLOR = 0x2C };

// Set-1 make codes of the keys the cases type.
enum {
    K_ESC = 0x01,
    K_Q = 0x10,
    K_R = 0x13,
    K_T = 0x14,
    K_Y = 0x15,
    K_I = 0x17,
    K_O = 0x18,
    K_P = 0x19,
    K_ENTER = 0x1C,
    K_A = 0x1E,
    K_S = 0x1F,
    K_Z = 0x2C,
    K_X = 0x2D,
    K_C = 0x2E,
    K_SPACE = 0x39,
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

// A .BTN file written field by field (tests/gui/test_btn.c's way).
static uint8_t fb[4096];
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

// A button of the sandbox's files: place, size, state, navigation, hotkey, group, hot colour,
// label.
typedef struct BtnRow {
    uint16_t id, x, y, w, h, state, nav[4], hotkey, group, hot;
    const char *label;
} BtnRow;

// A type-1 control: its GADGET (colour 23, flags 0Bh, two stale far pointers), the 36-byte record
// (navigation, hotkey, group, label pointer, colour 1, hot colour, font 1) and the label.
static void b_button(const BtnRow *b)
{
    b16(b->id);
    b16(1);
    b16(b->x);
    b16(b->y);
    b16(b->w);
    b16(b->h);
    b16(23);
    b16(0x0B);
    b16(b->state);
    b32(0x2A8B0004u);
    b32(0x2A900006u);
    for (int i = 0; i < 4; i++) {
        b16(b->nav[i]);
    }
    b16(b->hotkey);
    b16(b->group);
    b32(0x2A8F0004u);
    b16(1);
    b16(0);
    b16(b->hot);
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

// SJ_decomp tools/fmt/btn.py --json of the sandbox's ART files.
static const BtnRow SHOWC[3] = {{20, 6, 102, 40, 14, 7, {20, 20, 22, 21}, 'I', 101, 15, "^ITEMS"},
                                {21, 50, 102, 40, 14, 5, {21, 21, 20, 22}, 'S', 101, 15, "^SPELLS"},
                                {22, 94, 102, 40, 14, 5, {22, 22, 21, 20}, 'X', 101, 15, "E^XIT"}};
static const BtnRow SHOWCR[4] = {
    {20, 4, 102, 28, 14, 7, {20, 20, 23, 21}, 'I', 101, 15, "^ITEMS"},
    {21, 36, 102, 30, 14, 5, {21, 21, 20, 22}, 'S', 101, 15, "^SPELLS"},
    {22, 70, 102, 33, 14, 5, {22, 22, 21, 23}, 'R', 101, 15, "^RE-ROLL"},
    {23, 106, 102, 28, 14, 5, {23, 23, 22, 20}, 'O', 101, 15, "^OK"}};
static const BtnRow ITEMGET[2] = {{20, 24, 94, 35, 15, 7, {20, 20, 21, 21}, 'C', 100, 4, "^CANCEL"},
                                  {21, 63, 94, 35, 15, 5, {21, 21, 20, 20}, 'O', 100, 4, "^OK"}};
static const BtnRow SPLBOOK[4] = {
    {20, 6, 102, 26, 14, 7, {20, 20, 23, 21}, 'A', 100, 15, "^ADD"},
    {21, 36, 102, 26, 14, 5, {21, 21, 20, 22}, 'S', 100, 15, "^SUB"},
    {22, 66, 102, 36, 14, 5, {22, 22, 21, 23}, 'C', 100, 15, "^CANCEL"},
    {23, 106, 102, 26, 14, 5, {23, 23, 22, 20}, 'X', 100, 15, "E^XIT"}};
static const BtnRow SPLLOOK[3] = {
    {20, 6, 102, 40, 14, 7, {20, 20, 22, 21}, 'C', 100, 15, "^CAST"},
    {21, 50, 102, 40, 14, 5, {21, 21, 20, 22}, 'S', 100, 15, "^STUDY"},
    {22, 94, 102, 40, 14, 5, {22, 22, 21, 20}, 'X', 100, 15, "E^XIT"}};
// ITMLOOK.BTN as shared.inventory writes it (28 x 14, group 1000).
static const BtnRow ITMLOOK[8] = {
    {20, 6, 84, 28, 14, 7, {24, 24, 23, 21}, 'R', 1000, 15, "^READY"},
    {21, 39, 84, 28, 14, 5, {25, 25, 20, 22}, 'P', 1000, 15, "^POOL"},
    {22, 72, 84, 28, 14, 5, {26, 26, 21, 23}, 'D', 1000, 15, "^DROP"},
    {23, 105, 84, 28, 14, 5, {27, 27, 22, 20}, 'T', 1000, 15, "^TRADE"},
    {24, 6, 102, 28, 14, 5, {20, 20, 27, 25}, 'J', 1000, 15, "^JOIN"},
    {25, 39, 102, 28, 14, 5, {21, 21, 24, 26}, 'S', 1000, 15, "^SPLIT"},
    {26, 72, 102, 28, 14, 5, {22, 22, 25, 27}, 'G', 1000, 15, "^GIVE"},
    {27, 105, 102, 28, 14, 5, {23, 23, 26, 24}, 'X', 1000, 15, "E^XIT"}};

// The variants' extra buttons, hotkeys Y, Z and Q, at y 120 (ids given per variant).
static bool btn_file(const char *file, const BtnRow *rows, size_t n, const uint16_t *extra,
                     size_t n_extra)
{
    static const uint16_t keys[3] = {'Y', 'Z', 'Q'};
    fb_n = 0;
    for (size_t i = 0; i < n; i++) {
        b_button(&rows[i]);
    }
    for (size_t i = 0; i < n_extra && i < COUNT(keys); i++) {
        BtnRow b = {extra[i], (uint16_t)(6 + 33 * i), 120, 28, 14, 5, {0, 0, 0, 0}, keys[i], 99, 15,
                    "^EE"};
        b_button(&b);
    }
    return put(fx.game, file, fb, fb_n) && content_set_installation(fx.game);
}

#ifdef SHARED_SPELLS_EXITS
// An empty .BTN file: btn_load gives one bare GADGET.
static bool btn_empty(const char *file)
{
    return put(fx.game, file, fb, 0) && content_set_installation(fx.game);
}
#endif

// A spell list: stem00, stem01, ... with CR LF; over[i], when given, replaces line i whole.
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

// The members' items in DEFAULT.PIM: pim[m][s], written by pim_save; empty by default.
static ITEM pim[CREW][SLOTS];
static uint8_t pim_bytes[CREW * SLOTS * ITEM_SIZE];

static bool pim_save(void)
{
    for (int m = 0; m < CREW; m++) {
        for (int s = 0; s < SLOTS; s++) {
            world_item_write(&pim[m][s], pim_bytes + (size_t)(m * SLOTS + s) * ITEM_SIZE);
        }
    }
    return put(fx.current, "DEFAULT.PIM", pim_bytes, sizeof pim_bytes);
}

// Item s of member m: type 1, quantity 1, flags, names.
static void pim_item(int m, int s, int16_t id, uint16_t flags, const char *name,
                     const char *generic)
{
    ITEM *it = &pim[m][s];
    memset(it, 0, sizeof *it);
    it->id = id;
    it->type = 1;
    it->quantity = 1;
    it->flags = flags;
    snprintf(it->name, sizeof it->name, "%s", name);
    snprintf(it->generic_name, sizeof it->generic_name, "%s", generic);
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

// The case's folders rebuilt from nothing with the plan's test data: the installation, the save
// folder and the current game.
static bool setup(const char *leaf)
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
    memset(pim, 0, sizeof pim);
    return msh_file("GUIUP.MSH", 3, 2, 0x61) && msh_file("GUIDOWN.MSH", 3, 2, 0x71) && pim_save() &&
           spell_file("MUSPELLS.DAT", "MU", 69, NULL, 0) &&
           spell_file("CLSPELLS.DAT", "CL", 37, NULL, 0) &&
           btn_file("SHOWC.BTN", SHOWC, COUNT(SHOWC), NULL, 0) &&
           btn_file("SHOWCR.BTN", SHOWCR, COUNT(SHOWCR), NULL, 0) &&
           btn_file("ITEMGET.BTN", ITEMGET, COUNT(ITEMGET), NULL, 0) &&
           btn_file("SPLBOOK.BTN", SPLBOOK, COUNT(SPLBOOK), NULL, 0) &&
           btn_file("SPLLOOK.BTN", SPLLOOK, COUNT(SPLLOOK), NULL, 0) &&
           btn_file("ITMLOOK.BTN", ITMLOOK, COUNT(ITMLOOK), NULL, 0);
}

// --------------------------------------------------------------------------- fonts and targets

// Identity fonts (gui.controls): a glyph's rows are its character's code, MSB the left column.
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
        // The upper rows hold the code, the lower its low nibble shifted up, so that a glyph of 4
        // columns tells every character apart (the digits share their high nibble).
        for (int r = 0; r < height; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

// tiny, normal (the lists': 6 px, rows 8 apart), large; the caller's font (the titles').
static FONT *f_tiny, *f_normal, *f_large, *f_caller;

static void fonts_once(void)
{
    if (f_tiny == NULL) {
        f_tiny = font_make(5, 9);
        f_normal = font_make(6, 5);
        f_large = font_make(7, 9);
        f_caller = font_make(6, 4);
    }
}

// The pattern P.
static uint8_t pat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

static DRAWBUF *tgt;
#ifndef SHARED_SPELLS_EXITS
static DRAWBUF *ref; // REF: only the cases that compare pictures draw it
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

// The screen of D-8: REF, then the target (current), the GUI colours 11h, 22h, 33h, a present
// mouse hidden once.
static void screen(void)
{
    fonts_once();
#ifndef SHARED_SPELLS_EXITS
    ref = buffer_p();
#endif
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
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
}

// ------------------------------------------------------------------------- the time observer

// Host events pushed, an allocation failure armed and snapshots taken at their times.
typedef enum { A_PUSH, A_SNAP, A_ARM } ActionKind;

typedef struct Action {
    uint64_t at;
    ActionKind kind;
    HostInput in;
    int n;
    bool done;
} Action;

static Action acts[256];
static int acts_n;

typedef struct Snap {
    bool taken;
    bool save_null;
    int16_t passthrough;
    uint16_t gui_state;
    GADGET *active;
    int16_t bounds_x1, bounds_y1, bounds_x2;
    size_t live;
    uint8_t level;
    int32_t pim_flags; // member 0 slot 0's flags in DEFAULT.PIM, -1 without the file
    uint8_t tgt[SCREEN];
    uint8_t scr[SCREEN]; // [DR-1.0.1 #138] the last presented picture (host_screen)
} Snap;

static Snap snaps[4];
// The record whose level byte a snapshot records (STU-9).
static const CHARACTER *watched;

static void snap_take(Snap *s)
{
    s->taken = true;
    memcpy(s->tgt, g_drawbuf_current->bits, SCREEN);
    // [DR-1.0.1 #138]
    memcpy(s->scr, host_screen(), SCREEN);
    s->save_null = g_save_buffer == NULL;
    s->passthrough = kbd_set_passthrough(-1);
    s->gui_state = g_gui_state;
    s->active = g_gui_active;
    s->bounds_x1 = g_gui_bounds_x1;
    s->bounds_y1 = g_gui_bounds_y1;
    s->bounds_x2 = g_gui_bounds_x2;
    s->live = mem_test_live();
    s->level = watched != NULL ? watched->level : 0;
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", fx.current);
    size_t n = 0;
    uint8_t *pim_file = host_load_file(path, &n);
    s->pim_flags = pim_file != NULL && n >= ITEM_SIZE ? pim_file[0x26] | (pim_file[0x27] << 8) : -1;
    if (pim_file != NULL) {
        host_free(pim_file);
    }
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
        } else if (a->kind == A_ARM) {
            mem_test_fail_alloc(a->n);
            a->done = true;
        } else {
            snap_take(&snaps[a->n]);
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

// The crew of D-8: ids 1-10, names "OFFICER 0"-"OFFICER 9", every one at 10/10 hit points.
static void crew_fill(void)
{
    memset(&g_party, 0, sizeof g_party);
    for (int i = 0; i < CREW; i++) {
        g_party.crew[i].id = (int16_t)(i + 1);
        snprintf(g_party.crew[i].name, sizeof g_party.crew[i].name, "OFFICER %d", i);
        g_party.crew[i].hp = 10;
        g_party.crew[i].hp_max = 10;
    }
}

// The caster of the rule and screen cases: not an officer.
static CHARACTER who;

// A mage (20h) or another class at a level, nothing memorized, no book.
static void who_set(uint8_t class_bits, uint8_t level)
{
    memset(&who, 0, sizeof who);
    who.id = 1;
    who.class_bits = class_bits;
    who.level = level;
    who.hp = 5;
    who.hp_max = 5;
    snprintf(who.name, sizeof who.name, "CASTER");
}

// Book bit i of the mage's (cleric false) or the cleric's spells.
static void book(bool mage, int i)
{
    uint8_t *b = mage ? who.mage_spellbook : who.cleric_spells;
    b[i >> 3] = (uint8_t)(b[i >> 3] | (1u << (i & 7)));
}

// A screen case: the screen, the crew, the observer at time 0.
static void scr_case(void)
{
    screen();
    crew_fill();
    acts_n = 0;
    watched = NULL;
    for (size_t i = 0; i < COUNT(snaps); i++) {
        snaps[i].taken = false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

#ifdef SHARED_SPELLS_EXITS

// ---------------------------------------------------------------------------- the exits build

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the call returned, 98 a fixture failure.

#define EXIT_CASE(leaf)                                                                            \
    do {                                                                                           \
        ASSERT_TRUE(setup(leaf));                                                                  \
        scr_case();                                                                                \
    } while (0)

static char *x_lines[LINES];
static uint8_t x_ids[LINES + 1], x_spells[LINES + 1], x_levels[LINES + 1];
static char x_summary[64], x_counts[10];

// X-1: the sheet's item block.
UTEST(spells_exit, X_1_sheet_items)
{
    EXIT_CASE("x1");
    mem_test_fail_alloc(1);
    (void)char_sheet_screen(X0, Y0, &g_party.crew[0], 0, COLOR);
    exit(99);
}

// X-2: the identification's item block.
UTEST(spells_exit, X_2_identify_items)
{
    EXIT_CASE("x2");
    mem_test_fail_alloc(1);
    (void)item_identify_screen(4);
    exit(99);
}

// X-3, X-4: a memorized line's block (the second allocation); a studyable line's.
UTEST(spells_exit, X_3_memorized_line)
{
    EXIT_CASE("x3");
    spell_names_load();
    who_set(0x20, 5);
    who.mage_memorized[0] = 1;
    mem_test_fail_alloc(2);
    (void)spell_list_memorized(&who, x_lines, x_ids, x_summary);
    exit(99);
}

UTEST(spells_exit, X_4_studyable_line)
{
    EXIT_CASE("x4");
    spell_names_load();
    who_set(0x20, 5);
    book(true, 0);
    mem_test_fail_alloc(2);
    (void)spell_list_studyable(&who, x_lines, x_ids, x_spells, x_levels, x_counts);
    exit(99);
}

// X-5, X-6: the memorized title block; the first header block (title, empty line, header).
UTEST(spells_exit, X_5_memorized_title)
{
    EXIT_CASE("x5");
    spell_names_load();
    who_set(0x20, 5);
    mem_test_fail_alloc(1);
    (void)spell_list_memorized(&who, x_lines, x_ids, x_summary);
    exit(99);
}

UTEST(spells_exit, X_6_memorized_header)
{
    EXIT_CASE("x6");
    spell_names_load();
    who_set(0x20, 5);
    mem_test_fail_alloc(3);
    (void)spell_list_memorized(&who, x_lines, x_ids, x_summary);
    exit(99);
}

// X-7: the studyable empty line's block.
UTEST(spells_exit, X_7_studyable_blank)
{
    EXIT_CASE("x7");
    spell_names_load();
    who_set(0x20, 5);
    mem_test_fail_alloc(2);
    (void)spell_list_studyable(&who, x_lines, x_ids, x_spells, x_levels, x_counts);
    exit(99);
}

// X-8: the identification's first row block.
UTEST(spells_exit, X_8_identify_row)
{
    EXIT_CASE("x8");
    pim_item(4, 0, 5, 0, "A", "A");
    ASSERT_TRUE(pim_save());
    mem_test_fail_alloc(2);
    (void)item_identify_screen(4);
    exit(99);
}

// X-9: a memorized 33-character name as the last mage line (68), so its LF is never read: the line
// "  <33>" is 35 characters.
UTEST(spells_exit, X_9_memorized_35)
{
    EXIT_CASE("x9");
    static const char *over[69];
    over[68] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456\r\n";
    ASSERT_TRUE(spell_file("MUSPELLS.DAT", "MU", 69, over, 69));
    spell_names_load();
    who_set(0x20, 5);
    who.mage_memorized[68] = 1;
    (void)spell_list_memorized(&who, x_lines, x_ids, x_summary);
    exit(99);
}

// X-10: ADD on a 31-character name: "  <31>x2" is 35 characters.
UTEST(spells_exit, X_10_study_add_35)
{
    EXIT_CASE("x10");
    static const char *over[1] = {"ABCDEFGHIJKLMNOPQRSTUVWXYZ01234\r\n"};
    ASSERT_TRUE(spell_file("MUSPELLS.DAT", "MU", 69, over, 1));
    spell_names_load();
    who_set(0x20, 5);
    book(true, 0);
    who.mage_memorized[0] = 1;
    arrow(STEP(1), K_DOWN);
    key(STEP(2), K_A);
    spell_study_screen(&who, "STUDY", 2, X0, Y0, COLOR);
    exit(99);
}

// X-11: heal with level 12, after the confirm's Enter.
UTEST(spells_exit, X_11_heal_level_12)
{
    EXIT_CASE("x11");
    who_set(0x01, 12);
    key(STEP(1), K_ENTER);
    spell_heal_all(&who);
    exit(99);
}

// X-12: a cleric's WIS 20.
UTEST(spells_exit, X_12_wisdom_20)
{
    EXIT_CASE("x12");
    who_set(0x01, 5);
    who.abilities[2] = 20;
    spell_wisdom_bonus(&who, x_counts);
    exit(99);
}

// X-13: a mage of level 239: the per-level table's place is past the run.
UTEST(spells_exit, X_13_memorized_level_239)
{
    EXIT_CASE("x13");
    spell_names_load();
    who_set(0x20, 239);
    (void)spell_list_memorized(&who, x_lines, x_ids, x_summary);
    exit(99);
}

// X-14: ADD at mage level 32: the place 077Dh.
UTEST(spells_exit, X_14_study_add_level_32)
{
    EXIT_CASE("x14");
    spell_names_load();
    who_set(0x20, 32);
    book(true, 0);
    arrow(STEP(1), K_DOWN);
    key(STEP(2), K_A);
    spell_study_screen(&who, "STUDY", 2, X0, Y0, COLOR);
    exit(99);
}

// X-15: a cleric of level 10 with counts of 100 at levels 0-4: "100 100 100 100 100 0 " is 22.
UTEST(spells_exit, X_15_study_summary_22)
{
    EXIT_CASE("x15");
    spell_names_load();
    who_set(0x01, 10);
    static const int first[5] = {0, 7, 15, 24, 31};
    for (int i = 0; i < 5; i++) {
        book(false, first[i]);
        who.cleric_memorized[first[i]] = 100;
    }
    spell_study_screen(&who, "STUDY", 2, X0, Y0, COLOR);
    exit(99);
}

// X-16: OK on an item whose identified name has no NUL in its 31 bytes.
UTEST(spells_exit, X_16_identified_without_nul)
{
    EXIT_CASE("x16");
    pim_item(4, 0, 5, 0, "A", "A");
    memset(pim[4][0].name, 'N', sizeof pim[4][0].name);
    ASSERT_TRUE(pim_save());
    key(STEP(1), K_O);
    (void)item_identify_screen(4);
    exit(99);
}

// X-17: no row and a member's name with no NUL in its 26 bytes.
UTEST(spells_exit, X_17_member_without_nul)
{
    EXIT_CASE("x17");
    memset(g_party.crew[4].name, 'Z', sizeof g_party.crew[4].name);
    (void)item_identify_screen(4);
    exit(99);
}

// X-18-X-21: an empty ITEMGET, SHOWC, SPLBOOK, SPLLOOK (a bare GADGET).
UTEST(spells_exit, X_18_itemget_empty)
{
    EXIT_CASE("x18");
    ASSERT_TRUE(btn_empty("ITEMGET.BTN"));
    pim_item(4, 0, 5, 0, "A", "A");
    ASSERT_TRUE(pim_save());
    (void)item_identify_screen(4);
    exit(99);
}

UTEST(spells_exit, X_19_showc_empty)
{
    EXIT_CASE("x19");
    ASSERT_TRUE(btn_empty("SHOWC.BTN"));
    (void)char_sheet_screen(X0, Y0, &g_party.crew[0], 0, COLOR);
    exit(99);
}

UTEST(spells_exit, X_20_splbook_empty)
{
    EXIT_CASE("x20");
    ASSERT_TRUE(btn_empty("SPLBOOK.BTN"));
    spell_names_load();
    who_set(0x20, 5);
    spell_study_screen(&who, "STUDY", 2, X0, Y0, COLOR);
    exit(99);
}

UTEST(spells_exit, X_21_spllook_empty)
{
    EXIT_CASE("x21");
    ASSERT_TRUE(btn_empty("SPLLOOK.BTN"));
    spell_names_load();
    who_set(0x20, 5);
    spell_cast_screen(&who, "CAST", 2, X0, Y0, COLOR);
    exit(99);
}

// X-22: the sheet without DEFAULT.PIM: crew_items_read's error_exit(285h).
UTEST(spells_exit, X_22_no_pim)
{
    EXIT_CASE("x22");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", fx.current);
    ASSERT_TRUE(host_remove_tree(path));
    (void)char_sheet_screen(X0, Y0, &g_party.crew[0], 0, COLOR);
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

// ---------------------------------------------------------------------------- the message boxes

#define MSGS_MAX 16
static char msgs[MSGS_MAX][128];
static int msgs_n;

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX && msgs_n < MSGS_MAX) {
        snprintf(msgs[msgs_n++], sizeof msgs[0], "%s", ev->text != NULL ? ev->text : "(null)");
    }
}

static void subscribe_once(void)
{
    static bool subscribed;
    if (!subscribed) {
        events_subscribe(on_event, NULL);
        subscribed = true;
    }
}

// The boxes seen are exactly want[0..n-1], in order.
static bool msgs_are(const char *const *want, int n)
{
    bool ok = msgs_n == n;
    for (int i = 0; ok && i < n; i++) {
        ok = strcmp(msgs[i], want[i]) == 0;
    }
    if (!ok) {
        fprintf(stderr, "message boxes (%d):", msgs_n);
        for (int i = 0; i < msgs_n; i++) {
            fprintf(stderr, " [%s]", msgs[i]);
        }
        fprintf(stderr, "\n");
    }
    return ok;
}

static bool no_msg(void) { return msgs_are(NULL, 0); }

static bool one_msg(const char *text)
{
    const char *want[1] = {text};
    return msgs_are(want, 1);
}

#define CASE_BEGIN(name)                                                                           \
    do {                                                                                           \
        ASSERT_TRUE(setup(name));                                                                  \
        ASSERT_TRUE(handoff_empty());                                                              \
        subscribe_once();                                                                          \
        msgs_n = 0;                                                                                \
    } while (0)
#define CASE_END() EXPECT_TRUE(handoff_clear())

#define SCR_CASE(leaf)                                                                             \
    do {                                                                                           \
        CASE_BEGIN(leaf);                                                                          \
        scr_case();                                                                                \
    } while (0)

// ------------------------------------------------------------------------------- more input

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
    act_new(at, A_SNAP)->n = n;
}

// Down n times, one step each from step k; the next step.
static int downs(int k, int n)
{
    for (int i = 0; i < n; i++) {
        arrow(STEP(k + i), K_DOWN);
    }
    return k + n;
}

// The picker's choice of member m at steps k + 1 ... (Down m times, then Enter); the next step.
static int pick(int k, int m)
{
    for (int i = 0; i < m; i++) {
        arrow(STEP(k + 1 + i), K_DOWN);
    }
    key(STEP(k + 1 + m), K_ENTER);
    return k + 2 + m;
}

// Two snapshots equal over (x1, y1)-(x2, y2).
static bool same_between(const uint8_t *a, const uint8_t *b, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        if (memcmp(a + y * W + x1, b + y * W + x1, (size_t)(x2 - x1 + 1)) != 0) {
            fprintf(stderr, "snapshots differ in row %d\n", y);
            return false;
        }
    }
    return true;
}

// ----------------------------------------------------------------------------------------- REF

static void ref_p(void)
{
    for (int i = 0; i < SCREEN; i++) {
        ref->bits[i] = pat(i % W, i / W);
    }
}

// What REF draws for a spell dialog: the panel, the buttons of btn moved to (x, y) in color with
// the file's hot colour (#109), the title in title_font, the slider (maximum, page; knob from
// gui_slider_scale_init, then gui_slider_sync when sync), the list (rows, marks, current, top,
// markability), the label and summary, the summary redrawn after ADD or SUB, the disabled buttons,
// in order.
typedef struct Dlg {
    const char *btn;
    int16_t x, y, color;
    FONT *title_font;
    const char *title;
    int16_t list_h, max, page;
    bool markable;
    int16_t count, current, top;
    const char *rows[LINES];
    int16_t marks[LINES];
    bool sync;
    int downs;
    const char *label;
    int16_t summary_x;
    const char *summary, *summary_after;
    int16_t disabled[2];
    int n_disabled;
} Dlg;

// The identification's dialog (0x37ae1-0x37d91): ITEMGET at (0B5h, 0) in 20h, 39h high, 38h, 7.
static void dlg_identify(Dlg *d, int16_t count)
{
    memset(d, 0, sizeof *d);
    d->btn = "itemget";
    d->x = 0xB5;
    d->y = 0;
    d->color = 0x20;
    d->title_font = f_caller;
    d->title = "SELECT ITEM TO ID";
    d->list_h = 0x39;
    d->max = 0x38;
    d->page = 7;
    d->count = count;
}

// The study (0x38879-0x38cc3) and cast (0x3943e-0x3979b) dialogs at (X0, Y0) in COLOR: 48h high,
// 47h, 9; "SPELLS STUDIED:" with the summary at x + 4Fh, "SPELLS CAST:" at x + 45h.
static void dlg_book(Dlg *d, bool study, const char *title, int16_t count, const char *summary)
{
    memset(d, 0, sizeof *d);
    d->btn = study ? "splbook" : "spllook";
    d->x = X0;
    d->y = Y0;
    d->color = COLOR;
    d->title_font = f_caller;
    d->title = title;
    d->list_h = 0x48;
    d->max = 0x47;
    d->page = 9;
    d->markable = study;
    d->count = count;
    d->label = study ? "SPELLS STUDIED:" : "SPELLS CAST:";
    d->summary_x = study ? 0x4F : 0x45;
    d->summary = summary;
}

static void ref_dlg(const Dlg *d)
{
    ref_p();
    drawbuf_select(ref);
    FONT *keep = g_font;
    g_font = d->title_font;
    int16_t x = d->x;
    int16_t y = d->y;
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = (int16_t)(x + 2);
    panel.y = (int16_t)(y + 2);
    panel.w = 0x87;
    panel.h = 0x74;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
    GADGET *buttons = btn_load(d->btn);
    // [DR-1.0.1 #109] F-1: the original's store at +12h is the unused word, not the hot colour
    // (+14h), which keeps the file's value (0x38a4e, 0x3954d, 0x37bc5).
    for (GADGET *g = buttons; g != NULL; g = g->next) {
        ((GUI_BUTTON *)g->data)->color = d->color;
        g->x = (int16_t)(g->x + x);
        g->y = (int16_t)(g->y + y);
    }
    gui_draw_title(0x84, x, (int16_t)(y + 4), d->title);
    GUI_SLIDER sr;
    memset(&sr, 0, sizeof sr);
    sr.max = d->max;
    GUI_SCALE sc;
    memset(&sc, 0, sizeof sc);
    sc.page = d->page;
    gui_slider_scale_init(&sc, d->count, &sr);
    GADGET slider;
    memset(&slider, 0, sizeof slider);
    slider.id = 0x3EA;
    slider.type = 2;
    slider.x = (int16_t)(x + 0x76);
    slider.y = (int16_t)(y + 0x0E);
    slider.w = 0x0F;
    slider.h = d->list_h;
    slider.color = 0x24;
    slider.flags = 5;
    slider.data = &sr;
    static char rows[LINES][40];
    static char *items[LINES];
    static int16_t marks[LINES];
    for (int i = 0; i < LINES; i++) {
        snprintf(rows[i], sizeof rows[i], "%s", d->rows[i] != NULL ? d->rows[i] : "");
        items[i] = rows[i];
        marks[i] = d->marks[i];
    }
    font_set(f_normal);
    GUI_LIST lr;
    memset(&lr, 0, sizeof lr);
    lr.color = 0x1E;
    lr.color_marked = 1;
    lr.color_current = 0x14;
    lr.color_current_marked = 4;
    lr.bar_color = 0x1E;
    lr.row_height = 8;
    lr.count = d->count;
    lr.top = d->top;
    lr.current = d->current;
    lr.font = 1;
    lr.marks = marks;
    lr.items = items;
    GADGET list;
    memset(&list, 0, sizeof list);
    list.id = 0x3E9;
    list.type = 4;
    list.x = (int16_t)(x + 6);
    list.y = (int16_t)(y + 0x0E);
    list.w = 0x6C;
    list.h = d->list_h;
    list.state = d->markable ? 1 : 0;
    list.color = 0x22;
    list.data = &lr;
    list.next = &slider;
    slider.next = buttons;
    gui_draw_controls(&list);
    if (d->sync) {
        gui_slider_sync(&sc, &slider, &list);
    }
    // Down pressed downs times: each moves the current row (scrolling past the page), redraws
    // the list and syncs the knob, as the screen's loop does.
    for (int i = 1; i <= d->downs; i++) {
        lr.current = (int16_t)i;
        if (lr.top + d->list_h / 8 - 1 < lr.current) {
            lr.top = (int16_t)(lr.top + 1);
        }
        gui_list_draw(&list);
        gui_slider_sync(&sc, &slider, &list);
    }
    if (d->label != NULL) {
        text_draw_shadowed((int16_t)(x + 9), (int16_t)(y + 0x5C), COLOR, d->label);
        text_draw_shadowed((int16_t)(x + d->summary_x), (int16_t)(y + 0x5C), 15, d->summary);
    }
    if (d->summary_after != NULL) {
        RECT r = {(int16_t)(x + 0x4E), (int16_t)(y + 0x5A), (int16_t)(x + 0x80),
                  (int16_t)(y + 0x64)};
        gfx_set_color(0x22);
        gfx_fill_rect(&r);
        text_draw_shadowed((int16_t)(x + 0x4F), (int16_t)(y + 0x5C), 15, d->summary_after);
    }
    for (int i = 0; i < d->n_disabled; i++) {
        gui_button_disable(buttons, d->disabled[i]);
    }
    gui_controls_free(buttons);
    g_font = keep;
    drawbuf_select(tgt);
}

// What REF draws for the sheet dialog (0x3a7de-0x3a959): the panel, the chain of flags bit 0
// moved and coloured with the file's hot colour (#109), the chain drawn, char_sheet_draw, SPELLS
// disabled.
static void ref_sheet(int16_t x, int16_t y, CHARACTER *c, int16_t flags, int16_t label, ITEM *items,
                      bool spells_disabled)
{
    ref_p();
    drawbuf_select(ref);
    FONT *keep = g_font;
    g_font = f_caller;
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = (int16_t)(x + 2);
    panel.y = (int16_t)(y + 2);
    panel.w = 0x87;
    panel.h = 0x74;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
    GADGET *buttons = btn_load((flags & 1) != 0 ? "showcr" : "showc");
    // [DR-1.0.1 #109] F-1: the hot colour (+14h) keeps the file's value (0x3a897).
    for (GADGET *g = buttons; g != NULL; g = g->next) {
        ((GUI_BUTTON *)g->data)->color = label;
        g->x = (int16_t)(g->x + x);
        g->y = (int16_t)(g->y + y);
    }
    gui_draw_controls(buttons);
    char_sheet_draw(x, y, c, label, items);
    if (spells_disabled) {
        gui_button_disable(buttons, 0x15);
    }
    gui_controls_free(buttons);
    g_font = keep;
    drawbuf_select(tgt);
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

// bits against REF over (x1, y1)-(x2, y2), the first difference on stderr.
static bool same_in(const uint8_t *bits, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            int i = y * W + x;
            if (bits[i] != ref->bits[i]) {
                fprintf(stderr, "first difference at (%d, %d): %02X, REF %02X\n", x, y, bits[i],
                        ref->bits[i]);
                return false;
            }
        }
    }
    return true;
}

static bool same_as_ref(const uint8_t *bits) { return same_in(bits, 0, 0, W - 1, H - 1); }

// A book dialog's list with its frame, its slider and its summary line at (X0, Y0).
static bool same_list(const uint8_t *bits)
{
    return same_in(bits, X0 + 5, Y0 + 13, X0 + 114, Y0 + 14 + 0x48);
}
static bool same_slider(const uint8_t *bits)
{
    return same_in(bits, X0 + 117, Y0 + 13, X0 + 134, Y0 + 14 + 0x48);
}
static bool same_summary(const uint8_t *bits)
{
    return same_in(bits, X0 + 9, Y0 + 0x5A, X0 + 0x80, Y0 + 0x64);
}

// ------------------------------------------------------------------------------- the rules

// The heal cases' officers: hp and max of each.
static void hp_set(int m, int16_t hp, int16_t max)
{
    g_party.crew[m].hp = hp;
    g_party.crew[m].hp_max = max;
}

static void heal_run(int k_enter)
{
    if (k_enter != 0) {
        key(STEP(1), K_ENTER);
    } else {
        key(STEP(1), K_ESC);
    }
    spell_heal_all(&who);
}

// HEA-1: the confirm's ESC heals nobody and leaves g_heal_days.
UTEST(spells, HEA_1_confirm_esc)
{
    SCR_CASE("hea1");
    who_set(0x01, 5);
    hp_set(2, 1, 20);
    g_heal_days = 99;
    heal_run(0);
    EXPECT_EQ(1, N(g_party.crew[2].hp));
    EXPECT_EQ(99, N(g_heal_days));
    EXPECT_TRUE(no_msg());
    CASE_END();
}

// HEA-2: level 5's pool of 50 over rounds: -10 kept; -9 to 20 (21 left); 5/30 needs 25 > 21, full
// and the round ends; round 2: 0/12 (38 left), 1/40 needs 39 > 38; round 3 heals nobody: 3 days.
UTEST(spells, HEA_2_rounds)
{
    SCR_CASE("hea2");
    who_set(0x01, 5);
    hp_set(0, 10, 10);
    hp_set(1, -10, 30);
    hp_set(2, -9, 20);
    hp_set(3, 5, 30);
    hp_set(4, 0, 12);
    hp_set(9, 1, 40);
    heal_run(1);
    static const int16_t want[CREW] = {10, -10, 20, 30, 12, 10, 10, 10, 10, 40};
    for (int m = 0; m < CREW; m++) {
        EXPECT_EQ(N(want[m]), N(g_party.crew[m].hp));
    }
    EXPECT_EQ(3, N(g_heal_days));
    CASE_END();
}

// HEA-3: level 0's pool of 1: a need of 1 (= the pool) healed and the round ended; a need of 2
// (> the pool) healed fully next round; hp above max unchanged; 3 days.
UTEST(spells, HEA_3_pool_edges)
{
    SCR_CASE("hea3");
    who_set(0x01, 0);
    hp_set(0, 9, 10);
    hp_set(1, 8, 10);
    hp_set(2, 15, 10);
    heal_run(1);
    EXPECT_EQ(10, N(g_party.crew[0].hp));
    EXPECT_EQ(10, N(g_party.crew[1].hp));
    EXPECT_EQ(15, N(g_party.crew[2].hp));
    EXPECT_EQ(3, N(g_heal_days));
    CASE_END();
}

// HEA-4: nobody hurt counts 1 day; level 11's pool of 170 against a need of 170: healed, 2 days.
UTEST(spells, HEA_4_nobody_and_level_11)
{
    SCR_CASE("hea4");
    who_set(0x01, 5);
    heal_run(1);
    EXPECT_EQ(1, N(g_heal_days));
    CASE_END();

    SCR_CASE("hea4b");
    who_set(0x01, 11);
    hp_set(6, 10, 180);
    heal_run(1);
    EXPECT_EQ(180, N(g_party.crew[6].hp));
    EXPECT_EQ(2, N(g_heal_days));
    CASE_END();
}

// HEA-5: max 32767 and hp -9: the need wraps negative and nobody is healed.
UTEST(spells, HEA_5_need_wraps)
{
    SCR_CASE("hea5");
    who_set(0x01, 5);
    hp_set(3, -9, 32767);
    heal_run(1);
    EXPECT_EQ(-9, N(g_party.crew[3].hp));
    EXPECT_EQ(1, N(g_heal_days));
    CASE_END();
}

// WIS-1: bytes 0-9 cleared, byte 10 untouched; WIS 12 adds nothing, 13 the first row.
UTEST(spells, WIS_1_clear_and_13)
{
    CASE_BEGIN("wis1");
    uint8_t bonus[11];
    who_set(0x01, 5);
    who.abilities[2] = 12;
    memset(bonus, 0xAA, sizeof bonus);
    spell_wisdom_bonus(&who, (char *)bonus);
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(0, N(bonus[i]));
    }
    EXPECT_EQ(0xAA, N(bonus[10]));
    who.abilities[2] = 13;
    spell_wisdom_bonus(&who, (char *)bonus);
    static const uint8_t want[4] = {1, 0, 0, 0};
    EXPECT_EQ(0, memcmp(want, bonus, 4));
    CASE_END();
}

// WIS-2: WIS 18 adds rows 0-5, 19 rows 0-6 (row 6's column 3).
UTEST(spells, WIS_2_rows)
{
    CASE_BEGIN("wis2");
    uint8_t bonus[10];
    who_set(0x01, 5);
    who.abilities[2] = 18;
    spell_wisdom_bonus(&who, (char *)bonus);
    static const uint8_t want18[4] = {2, 2, 1, 1};
    EXPECT_EQ(0, memcmp(want18, bonus, 4));
    who.abilities[2] = 19;
    spell_wisdom_bonus(&who, (char *)bonus);
    static const uint8_t want19[4] = {3, 2, 1, 2};
    EXPECT_EQ(0, memcmp(want19, bonus, 4));
    for (int i = 4; i < 10; i++) {
        EXPECT_EQ(0, N(bonus[i]));
    }
    CASE_END();
}

// WIS-3: only class 1: 0, 8, 21h and 20h at WIS 18 get zeros.
UTEST(spells, WIS_3_classes)
{
    CASE_BEGIN("wis3");
    static const uint8_t classes[4] = {0x00, 0x08, 0x21, 0x20};
    for (size_t c = 0; c < COUNT(classes); c++) {
        uint8_t bonus[10];
        memset(bonus, 0x55, sizeof bonus);
        who_set(classes[c], 5);
        who.abilities[2] = 18;
        spell_wisdom_bonus(&who, (char *)bonus);
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(0, N(bonus[i]));
        }
    }
    CASE_END();
}

// -------------------------------------------------------------------------------- the builders

static char *lines[LINES];
static uint8_t ids[LINES + 1], spells_of[LINES + 1], levels_of[LINES + 1];
static char summary[64];
static uint8_t counts[10];

static void lines_free(int n)
{
    for (int i = 0; i < n; i++) {
        mem_free(lines[i], NULL);
        lines[i] = NULL;
    }
}

// The lines are exactly want[0..n-1].
static bool lines_are(const char *const *want, int n, int got)
{
    bool ok = n == got;
    for (int i = 0; ok && i < n; i++) {
        ok = lines[i] != NULL && strcmp(lines[i], want[i]) == 0;
    }
    if (!ok) {
        fprintf(stderr, "lines (%d):", got);
        for (int i = 0; i < got; i++) {
            fprintf(stderr, " [%s]", lines[i] != NULL ? lines[i] : "(null)");
        }
        fprintf(stderr, "\n");
    }
    return ok;
}

static int16_t memorized(void)
{
    memset(ids, 0xEE, sizeof ids);
    memset(summary, 'Z', sizeof summary);
    return spell_list_memorized(&who, lines, ids, summary);
}

static int16_t studyable(void)
{
    memset(ids, 0xEE, sizeof ids);
    memset(spells_of, 0xEE, sizeof spells_of);
    memset(levels_of, 0xEE, sizeof levels_of);
    memset(counts, 0x55, sizeof counts);
    return spell_list_studyable(&who, lines, ids, spells_of, levels_of, (char *)counts);
}

#define BUILD_CASE(leaf)                                                                           \
    do {                                                                                           \
        CASE_BEGIN(leaf);                                                                          \
        spell_names_load();                                                                        \
    } while (0)
#define BUILD_END()                                                                                \
    do {                                                                                           \
        spell_names_free();                                                                        \
        CASE_END();                                                                                \
    } while (0)

// LMM-1: a mage of level 5: the lines by level, ids, the summary "per-level - count" (4-3, 2-3 ->
// 0, 1-0).
UTEST(spells, LMM_1_mage)
{
    BUILD_CASE("lmm1");
    size_t live = mem_test_live();
    who_set(0x20, 5);
    who.mage_memorized[0] = 1;
    who.mage_memorized[18] = 2;
    who.mage_memorized[19] = 3;
    who.mage_memorized[68] = 1;
    int16_t n = memorized();
    static const char *const want[13] = {
        "LEVEL 1 SPELLS:", "  MU00", "  MU18x2",        "", "LEVEL 2 SPELLS:", "  MU19x3", "",
        "LEVEL 3 SPELLS:", "",       "LEVEL 4 SPELLS:", "", "LEVEL 5 SPELLS:", "  MU68"};
    EXPECT_TRUE(lines_are(want, 13, n));
    static const uint8_t want_ids[14] = {0xFF, 0,    18,   0xFF, 0xFF, 19, 0xFF,
                                         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 68, 0xEE};
    EXPECT_EQ(0, memcmp(want_ids, ids, sizeof want_ids));
    EXPECT_STREQ("1 0 1 ", summary);
    EXPECT_EQ(N(live + 13), N(mem_test_live()));
    lines_free(n);
    EXPECT_EQ(N(live), N(mem_test_live()));
    BUILD_END();
}

// LMM-2: a cleric of level 5: the cleric's names and ranges 0-6, 7-14, 31-36; row 5 {3, 3, 1}.
UTEST(spells, LMM_2_cleric)
{
    BUILD_CASE("lmm2");
    who_set(0x01, 5);
    who.cleric_memorized[0] = 1;
    who.cleric_memorized[6] = 1;
    who.cleric_memorized[7] = 1;
    who.cleric_memorized[36] = 2;
    who.mage_memorized[1] = 1; // not the mage's
    int16_t n = memorized();
    static const char *const want[13] = {
        "LEVEL 1 SPELLS:", "  CL00", "  CL06",          "", "LEVEL 2 SPELLS:", "  CL07",  "",
        "LEVEL 3 SPELLS:", "",       "LEVEL 4 SPELLS:", "", "LEVEL 5 SPELLS:", "  CL36x2"};
    EXPECT_TRUE(lines_are(want, 13, n));
    EXPECT_EQ(36, N(ids[12]));
    EXPECT_STREQ("1 2 1 ", summary);
    lines_free(n);
    BUILD_END();
}

// LMM-3: nothing memorized, a paladin (8) of level 9: the title and four empty and header pairs;
// the cleric's row 9.
UTEST(spells, LMM_3_empty_paladin)
{
    BUILD_CASE("lmm3");
    who_set(0x08, 9);
    int16_t n = memorized();
    static const char *const want[9] = {"LEVEL 1 SPELLS:", "", "LEVEL 2 SPELLS:", "",
                                        "LEVEL 3 SPELLS:", "", "LEVEL 4 SPELLS:", "",
                                        "LEVEL 5 SPELLS:"};
    EXPECT_TRUE(lines_are(want, 9, n));
    EXPECT_STREQ("4 4 3 2 1 ", summary);
    lines_free(n);
    BUILD_END();
}

// LMM-4: count against per-level: equal 0, one below 1, one above 0 (FFh negative), 1 against 0
// gives 0; a count of 255: "x255" and (4 - 255) & FFh = 5.
UTEST(spells, LMM_4_remainders)
{
    BUILD_CASE("lmm4");
    static const struct {
        uint8_t count;
        const char *summary;
    } rows[4] = {{4, "0 2 1 "}, {3, "1 2 1 "}, {5, "0 2 1 "}, {255, "5 2 1 "}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        who_set(0x20, 5);
        who.mage_memorized[0] = rows[i].count;
        int16_t n = memorized();
        EXPECT_STREQ(rows[i].summary, summary);
        if (rows[i].count == 255) {
            EXPECT_STREQ("  MU00x255", lines[1]);
        }
        lines_free(n);
    }
    who_set(0x20, 4); // row 4: {3, 2, 0}
    who.mage_memorized[35] = 1;
    int16_t n = memorized();
    EXPECT_STREQ("3 2 0 ", summary);
    lines_free(n);
    BUILD_END();
}

// LMM-5: GD-1.0.1 PD-65: a level-10 cleric's or paladin's sixth count is 0; level 11 reads the next
// table's first byte (cleric 1: one number, 5 - c0; mage 0: none).
UTEST(spells, LMM_5_pd65_and_level_11)
{
    BUILD_CASE("lmm5");
    static const struct {
        uint8_t cls, level;
        const char *summary;
    } rows[5] = {{0x01, 10, "2 5 3 3 2 0 "},
                 {0x08, 10, "2 5 3 3 2 0 "},
                 {0x08, 11, "3 "},
                 {0x01, 11, "3 "},
                 {0x20, 11, ""}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        who_set(rows[i].cls, rows[i].level);
        who.cleric_memorized[0] = 2;
        who.mage_memorized[0] = 2;
        int16_t n = memorized();
        EXPECT_STREQ(rows[i].summary, summary);
        lines_free(n);
    }
    BUILD_END();
}

// LMM-6: all 69 memorized: 78 lines, the last "  MU68" with id 68.
UTEST(spells, LMM_6_all_mage)
{
    BUILD_CASE("lmm6");
    who_set(0x20, 5);
    memset(who.mage_memorized, 1, sizeof who.mage_memorized);
    int16_t n = memorized();
    EXPECT_EQ(78, N(n));
    EXPECT_STREQ("  MU68", lines[77]);
    EXPECT_EQ(68, N(ids[77]));
    EXPECT_STREQ("LEVEL 5 SPELLS:", lines[71]);
    lines_free(n);
    BUILD_END();
}

// LST-1: the book's bits (byte 0 bits 0 and 7, byte 1 bit 0, byte 8 bit 4): every listed spell
// with its count, level and id; the header lines keep their spells and levels.
UTEST(spells, LST_1_bits)
{
    BUILD_CASE("lst1");
    who_set(0x20, 5);
    book(true, 0);
    book(true, 7);
    book(true, 8);
    book(true, 68);
    who.mage_memorized[7] = 2;
    who.mage_memorized[68] = 1;
    who.mage_memorized[9] = 4; // not in the book
    int16_t n = studyable();
    static const char *const want[13] = {"LEVEL 1 SPELLS:",
                                         "  MU00",
                                         "  MU07x2",
                                         "  MU08",
                                         "",
                                         "LEVEL 2 SPELLS:",
                                         "",
                                         "LEVEL 3 SPELLS:",
                                         "",
                                         "LEVEL 4 SPELLS:",
                                         "",
                                         "LEVEL 5 SPELLS:",
                                         "  MU68"};
    EXPECT_TRUE(lines_are(want, 13, n));
    static const uint8_t want_ids[13] = {0xFF, 0,    7,    8,    0xFF, 0xFF, 0xFF,
                                         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 68};
    EXPECT_EQ(0, memcmp(want_ids, ids, sizeof want_ids));
    static const uint8_t want_spells[13] = {0xEE, 0,    2,    0,    0xEE, 0xEE, 0xEE,
                                            0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 1};
    EXPECT_EQ(0, memcmp(want_spells, spells_of, sizeof want_spells));
    static const uint8_t want_levels[13] = {0xEE, 0,    0,    0,    0xEE, 0xEE, 0xEE,
                                            0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 4};
    EXPECT_EQ(0, memcmp(want_levels, levels_of, sizeof want_levels));
    static const uint8_t want_counts[10] = {2, 0, 0, 0, 1, 0x55, 0x55, 0x55, 0x55, 0x55};
    EXPECT_EQ(0, memcmp(want_counts, counts, sizeof want_counts));
    lines_free(n);
    BUILD_END();
}

// LST-2: classes 1 and 8 read the cleric's bits (+1FC) and names; 21h the mage's.
UTEST(spells, LST_2_cleric_bits)
{
    BUILD_CASE("lst2");
    static const uint8_t classes[2] = {0x01, 0x08};
    for (size_t c = 0; c < COUNT(classes); c++) {
        who_set(classes[c], 5);
        book(false, 6);
        book(false, 36);
        book(true, 1);
        int16_t n = studyable();
        EXPECT_EQ(11, N(n));
        EXPECT_STREQ("  CL06", lines[1]);
        EXPECT_STREQ("  CL36", lines[10]);
        lines_free(n);
    }
    who_set(0x21, 5);
    book(false, 6);
    book(true, 1);
    int16_t n = studyable();
    EXPECT_STREQ("  MU01", lines[1]);
    lines_free(n);
    BUILD_END();
}

// LST-3: an empty book: 9 lines, counts 0; two level-0 spells with 3 and 4: counts[0] 7.
UTEST(spells, LST_3_counts)
{
    BUILD_CASE("lst3");
    who_set(0x20, 5);
    who.mage_memorized[2] = 9;
    int16_t n = studyable();
    EXPECT_EQ(9, N(n));
    for (int i = 0; i < 5; i++) {
        EXPECT_EQ(0, N(counts[i]));
    }
    lines_free(n);
    book(true, 2);
    book(true, 18);
    who.mage_memorized[2] = 3;
    who.mage_memorized[18] = 4;
    n = studyable();
    EXPECT_EQ(7, N(counts[0]));
    EXPECT_EQ(11, N(n));
    lines_free(n);
    BUILD_END();
}

// -------------------------------------------------------------------------- the identification

// Member 4's items: unidentified (flags 0) at the slots of mask, "ITEM<s>" with generic "GEN<s>".
static void id_items(uint32_t unidentified, uint32_t identified)
{
    for (int s = 0; s < SLOTS; s++) {
        char name[16];
        char gen[16];
        snprintf(name, sizeof name, "ITEM%d", s);
        snprintf(gen, sizeof gen, "GEN%d", s);
        if ((unidentified >> s) & 1u) {
            pim_item(4, s, (int16_t)(50 + s), 0, name, gen);
        } else if ((identified >> s) & 1u) {
            pim_item(4, s, (int16_t)(50 + s), 1, name, gen);
        }
    }
}

// The rows "%-25.25s" of GEN<s> for slots.
static void id_rows(Dlg *d, const int *slots, int n)
{
    static char rows[SLOTS][32];
    for (int i = 0; i < n; i++) {
        char gen[16];
        snprintf(gen, sizeof gen, "GEN%d", slots[i]);
        snprintf(rows[i], sizeof rows[i], "%-25.25s", gen);
        d->rows[i] = rows[i];
    }
}

static uint8_t *pim_now(size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", fx.current);
    return host_load_file(path, n);
}

// The current DEFAULT.PIM equals pim_bytes (the last pim_save), except the 2-byte flags of member
// m's slot s, which differ by bit 0 only (m -1: none).
static bool pim_same_but(int m, int s)
{
    size_t n = 0;
    uint8_t *now = pim_now(&n);
    bool ok = now != NULL && n == sizeof pim_bytes;
    size_t at = (size_t)(m * SLOTS + s) * ITEM_SIZE + 0x26;
    for (size_t i = 0; ok && i < n; i++) {
        if (m >= 0 && i == at) {
            ok = (now[i] ^ pim_bytes[i]) == 1;
        } else {
            ok = now[i] == pim_bytes[i];
        }
        if (!ok) {
            fprintf(stderr, "DEFAULT.PIM differs at %zu\n", i);
        }
    }
    if (now != NULL) {
        host_free(now);
    }
    return ok;
}

// IDS-1: three unidentified items: the box at (0B5h, 0) (REF), the pass-through 7 during and
// after, CANCEL returns 1, the background back, DEFAULT.PIM unchanged, no box, blocks balanced.
UTEST(spells, IDS_1_layout)
{
    SCR_CASE("ids1");
    id_items(0x0007, 0);
    ASSERT_TRUE(pim_save());
    size_t live = mem_test_live();
    snap(15 * MS, 0);
    key(STEP(1), K_C);
    EXPECT_EQ(1, N(item_identify_screen(4)));
    ASSERT_TRUE(snaps[0].taken);
    Dlg d;
    dlg_identify(&d, 3);
    static const int slots[3] = {0, 1, 2};
    id_rows(&d, slots, 3);
    ref_dlg(&d);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_EQ(7, N(snaps[0].passthrough));
    EXPECT_EQ(7, N(kbd_set_passthrough(-1)));
    EXPECT_TRUE(is_p(tgt->bits));
    EXPECT_TRUE(pim_same_but(-1, 0));
    EXPECT_TRUE(no_msg());
    EXPECT_EQ(N(live), N(mem_test_live()));
    // A changed row is seen: the oracle can fail.
    d.rows[1] = "GEN9";
    ref_dlg(&d);
    EXPECT_FALSE(same_as_ref(snaps[0].tgt));
    CASE_END();
}

// IDS-2: rows only from the slots below the number carried: slots 0, 2, 3 of 0-3 and 5 (5 carried).
UTEST(spells, IDS_2_carried)
{
    SCR_CASE("ids2");
    id_items(0x002D, 0x0002);
    ASSERT_TRUE(pim_save());
    snap(15 * MS, 0);
    key(STEP(1), K_ESC);
    EXPECT_EQ(27, N(item_identify_screen(4)));
    ASSERT_TRUE(snaps[0].taken);
    Dlg d;
    dlg_identify(&d, 3);
    static const int slots[3] = {0, 2, 3};
    id_rows(&d, slots, 3);
    ref_dlg(&d);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    CASE_END();
}

// IDS-3: nothing to identify (all identified; then slot 5 past the 2 carried): the message, 1, no
// box, the pass-through 7, nothing written.
UTEST(spells, IDS_3_none)
{
    for (int c = 0; c < 2; c++) {
        SCR_CASE(c == 0 ? "ids3a" : "ids3b");
        if (c == 0) {
            id_items(0, 0x00FF);
        } else {
            id_items(0x0020, 0x0008);
        }
        ASSERT_TRUE(pim_save());
        snap(15 * MS, 0);
        key(STEP(1), K_ENTER);
        EXPECT_EQ(1, N(item_identify_screen(4)));
        EXPECT_TRUE(one_msg("OFFICER 4 HAS NO ITEMS TO BE ID'ED"));
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_EQ(7, N(kbd_set_passthrough(-1)));
        EXPECT_TRUE(is_p(tgt->bits));
        EXPECT_TRUE(pim_same_but(-1, 0));
        CASE_END();
    }
}

// IDS-4: Down, Down, OK identifies row 2's slot (5): "ITS A ITEM5", only its bit 0, in DEFAULT.PIM.
UTEST(spells, IDS_4_ok)
{
    SCR_CASE("ids4");
    id_items(0x0025, 0x001A);
    ASSERT_TRUE(pim_save());
    int k = downs(1, 2);
    key(STEP(k), K_O);
    key(STEP(k + 1), K_ENTER); // the message's
    EXPECT_EQ(0, N(item_identify_screen(4)));
    EXPECT_TRUE(one_msg("ITS A ITEM5"));
    EXPECT_TRUE(pim_same_but(4, 5));
    ITEM got[SLOTS];
    crew_items_read(got, 4);
    EXPECT_EQ(1, N(got[5].flags));
    EXPECT_EQ(0, N(got[0].flags));
    EXPECT_EQ(0, N(got[2].flags));
    CASE_END();
}

// IDS-5: Enter chooses row 1; a double click row 2; a single click only moves.
UTEST(spells, IDS_5_list_choice)
{
    for (int c = 0; c < 3; c++) {
        SCR_CASE(c == 0 ? "ids5a" : c == 1 ? "ids5b" : "ids5c");
        id_items(0x0007, 0);
        ASSERT_TRUE(pim_save());
        if (c == 0) {
            arrow(STEP(1), K_DOWN);
            key(STEP(2), K_ENTER);
            key(STEP(3), K_ENTER); // the message's
        } else if (c == 1) {
            click(STEP(1), 0xB5 + 20, 14 + 16 + 2);
            click(STEP(1), 0xB5 + 20, 14 + 16 + 2);
            key(STEP(3), K_ENTER); // the message's
        } else {
            click(STEP(1), 0xB5 + 20, 14 + 16 + 2);
            snap(STEP(3), 0);
            key(STEP(4), K_ESC);
        }
        int16_t r = item_identify_screen(4);
        if (c == 2) {
            EXPECT_EQ(27, N(r));
            EXPECT_TRUE(snaps[0].taken); // still open
            EXPECT_TRUE(no_msg());
        } else {
            EXPECT_EQ(0, N(r));
            EXPECT_TRUE(one_msg(c == 0 ? "ITS A ITEM1" : "ITS A ITEM2"));
            EXPECT_TRUE(pim_same_but(4, c == 0 ? 1 : 2));
        }
        CASE_END();
    }
}

// IDS-6: ESC returns 27, a right release 1 (a button's code), nothing written; a left release and
// a right press leave it open.
UTEST(spells, IDS_6_leave)
{
    for (int c = 0; c < 3; c++) {
        SCR_CASE(c == 0 ? "ids6a" : c == 1 ? "ids6b" : "ids6c");
        id_items(0x0007, 0);
        ASSERT_TRUE(pim_save());
        if (c == 0) {
            key(STEP(1), K_ESC);
        } else if (c == 1) {
            button(STEP(1), 1, false, 10, 10);
        } else {
            button(STEP(1), 0, false, 10, 10);
            button(STEP(2), 1, true, 10, 10);
            snap(STEP(3), 0);
            key(STEP(4), K_ESC);
        }
        int16_t r = item_identify_screen(4);
        EXPECT_EQ(c == 1 ? 1 : 27, N(r));
        EXPECT_EQ(c == 2, snaps[0].taken);
        EXPECT_TRUE(pim_same_but(-1, 0));
        EXPECT_TRUE(no_msg());
        EXPECT_TRUE(is_p(tgt->bits));
        CASE_END();
    }
}

// IDS-7: 16 rows: Down 9 times syncs the knob (REF); a click on the track scrolls; a drag resets
// the dispatcher first; End and OK identify slot 15.
UTEST(spells, IDS_7_slider)
{
    SCR_CASE("ids7a");
    id_items(0xFFFF, 0);
    ASSERT_TRUE(pim_save());
    int k = downs(1, 9);
    snap(STEP(k + 1), 0);
    key(STEP(k + 2), K_ESC);
    (void)item_identify_screen(4);
    ASSERT_TRUE(snaps[0].taken);
    Dlg d;
    dlg_identify(&d, 16);
    static const int all[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    id_rows(&d, all, 16);
    d.downs = 9;
    ref_dlg(&d);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    CASE_END();

    SCR_CASE("ids7b");
    id_items(0xFFFF, 0);
    ASSERT_TRUE(pim_save());
    snap(STEP(1), 0);
    click(STEP(2), 0xB5 + 0x76 + 7, 14 + 50);
    snap(STEP(6), 1);
    key(STEP(7), K_ESC);
    (void)item_identify_screen(4);
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_NE(0, memcmp(snaps[0].tgt, snaps[1].tgt, SCREEN)); // scrolled
    CASE_END();

    SCR_CASE("ids7c");
    id_items(0xFFFF, 0);
    ASSERT_TRUE(pim_save());
    button(STEP(1), 0, true, 0xB5 + 0x76 + 7, 14 + 3);
    snap(STEP(3), 0);
    move(STEP(5), 0xB5 + 0x76 + 7, 14 + 30);
    button(STEP(9), 0, false, 0xB5 + 0x76 + 7, 14 + 30);
    arrow(STEP(11), K_END);
    key(STEP(12), K_O);
    key(STEP(13), K_ENTER); // the message's
    EXPECT_EQ(0, N(item_identify_screen(4)));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, N(snaps[0].gui_state)); // the reset before the drag loop
    EXPECT_TRUE(snaps[0].active == NULL);
    EXPECT_TRUE(one_msg("ITS A ITEM15"));
    EXPECT_TRUE(pim_same_but(4, 15));
    CASE_END();
}

// IDS-8: buttons 13h, 16h and 3EBh do nothing; idle passes change nothing; then CANCEL.
UTEST(spells, IDS_8_other_ids)
{
    SCR_CASE("ids8");
    static const uint16_t extra[3] = {0x13, 0x16, 0x3EB};
    ASSERT_TRUE(btn_file("ITEMGET.BTN", ITEMGET, COUNT(ITEMGET), extra, 3));
    id_items(0x0007, 0);
    ASSERT_TRUE(pim_save());
    snap(STEP(1), 0);
    snap(STEP(3), 1);
    key(STEP(4), K_Y);
    key(STEP(5), K_Z);
    key(STEP(6), K_Q);
    snap(STEP(7), 2);
    key(STEP(8), K_C);
    EXPECT_EQ(1, N(item_identify_screen(4)));
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken && snaps[2].taken);
    EXPECT_EQ(0, memcmp(snaps[0].tgt, snaps[1].tgt, SCREEN));
    EXPECT_TRUE(pim_same_but(-1, 0));
    EXPECT_TRUE(no_msg());
    CASE_END();
}

// [DR-1.0.1 #138] A snapshot's presented picture equals its target over (x1, y1)-(x2, y2), and the
// target there is not P (something was drawn), the first difference on stderr.
static bool presented_in(const Snap *s, int x1, int y1, int x2, int y2)
{
    bool drawn = false;
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            int i = y * W + x;
            if (s->scr[i] != s->tgt[i]) {
                fprintf(stderr, "presented (%d, %d): %02X, target %02X\n", x, y, s->scr[i],
                        s->tgt[i]);
                return false;
            }
            drawn = drawn || s->tgt[i] != pat(x, y);
        }
    }
    if (!drawn) {
        fprintf(stderr, "nothing drawn in (%d, %d)-(%d, %d)\n", x1, y1, x2, y2);
    }
    return drawn;
}

// [DR-1.0.1 #138] IDS-9: the identification's opening marks its whole box, so the panel reaches the
// screen with the first present (its face is drawn by no control); "ITS A %s" is centred, unmoved:
// its OK button at (144, 100), as gui_box_open's arithmetic for dx = dy = 0 (the audit's
// DEL-b1490e27, CONST-41689e97).
UTEST(spells, IDS_9_presented_and_centred)
{
    SCR_CASE("ids9");
    id_items(0x0025, 0x001A);
    ASSERT_TRUE(pim_save());
    // A blank screen first: an earlier case's dialog, left presented at the same place, would
    // otherwise show the panel whatever the opening marks.
    memset(g_screen, 0, sizeof g_screen);
    host_present(g_screen);
    snap(50 * MS, 0);
    int k = downs(1, 2);
    key(STEP(k), K_O);
    snap(STEP(k + 1) - 5 * MS, 1);
    key(STEP(k + 1), K_ENTER); // the message's
    EXPECT_EQ(0, N(item_identify_screen(4)));
    EXPECT_TRUE(one_msg("ITS A ITEM5"));
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    // The panel (0x37ae1-0x37d91: at (0B5h + 2, 2), 87h x 74h).
    EXPECT_TRUE(presented_in(&snaps[0], 0xB5 + 2, 2, 0xB5 + 2 + 0x86, 2 + 0x73));
    EXPECT_EQ(144, N(snaps[1].bounds_x1));
    EXPECT_EQ(100, N(snaps[1].bounds_y1));
    CASE_END();
}

// SID-1: classes 21h, 1 and 4 do nothing: no box, no picker (no save buffer).
UTEST(spells, SID_1_classes)
{
    SCR_CASE("sid1");
    static const uint8_t classes[3] = {0x21, 0x01, 0x04};
    for (size_t c = 0; c < COUNT(classes); c++) {
        who_set(classes[c], 5);
        spell_identify(&who);
        EXPECT_EQ(0, N(who.identify_used));
    }
    EXPECT_TRUE(no_msg());
    EXPECT_TRUE(g_save_buffer == NULL);
    CASE_END();
}

// SID-2: identify_used 1 or -1: the day's message, no picker.
UTEST(spells, SID_2_used)
{
    SCR_CASE("sid2");
    static const int16_t used[2] = {1, -1};
    for (size_t i = 0; i < COUNT(used); i++) {
        msgs_n = 0;
        who_set(0x20, 5);
        who.identify_used = used[i];
        key(host_time_ns() + STEP(1), K_ENTER);
        spell_identify(&who);
        EXPECT_TRUE(one_msg("MAY ONLY ID ONE ITEM PER DAY"));
        EXPECT_EQ(N(used[i]), N(who.identify_used));
    }
    EXPECT_TRUE(g_save_buffer == NULL);
    CASE_END();
}

// SID-3: picker ESC leaves identify_used 0; member 4 then OK sets it; CANCEL and ESC do not.
UTEST(spells, SID_3_picker)
{
    for (int c = 0; c < 4; c++) {
        static const char *const leaves[4] = {"sid3a", "sid3b", "sid3c", "sid3d"};
        SCR_CASE(leaves[c]);
        id_items(0x0007, 0);
        ASSERT_TRUE(pim_save());
        who_set(0x20, 5);
        if (c == 0) {
            key(STEP(1), K_ESC);
        } else {
            int k = pick(0, 4);
            key(STEP(k + 1), c == 1 ? K_O : c == 2 ? K_C : K_ESC);
            if (c == 1) {
                key(STEP(k + 2), K_ENTER); // the message's
            }
        }
        spell_identify(&who);
        EXPECT_EQ(c == 1 ? 1 : 0, N(who.identify_used));
        EXPECT_TRUE(g_save_buffer != NULL); // the picker opened
        CASE_END();
    }
}

// -------------------------------------------------------------------------------- the study

// The study screen at (X0, Y0) in COLOR with flags.
static void study(int16_t flags) { spell_study_screen(&who, "STUDY", flags, X0, Y0, COLOR); }

// The mage of the study cases: level 5, book bits 0, 7 and 19, MU00 memorized once.
static void study_mage(void)
{
    who_set(0x20, 5);
    book(true, 0);
    book(true, 7);
    book(true, 19);
    who.mage_memorized[0] = 1;
}

// Its dialog: "  MU00" marked, "  MU07", the headers; the summary of its counts.
static void study_ref(Dlg *d, const char *summary_text)
{
    dlg_book(d, true, "STUDY", 12, summary_text);
    static const char *const rows[12] = {
        "LEVEL 1 SPELLS:", "  MU00", "  MU07",          "", "LEVEL 2 SPELLS:", "  MU19", "",
        "LEVEL 3 SPELLS:", "",       "LEVEL 4 SPELLS:", "", "LEVEL 5 SPELLS:"};
    for (int i = 0; i < 12; i++) {
        d->rows[i] = rows[i];
    }
    d->marks[1] = 1;
}

#define SPELL_CASE(leaf)                                                                           \
    do {                                                                                           \
        SCR_CASE(leaf);                                                                            \
        spell_names_load();                                                                        \
    } while (0)
#define SPELL_END()                                                                                \
    do {                                                                                           \
        spell_names_free();                                                                        \
        CASE_END();                                                                                \
    } while (0)

// STU-1: the layout (REF), the pass-through 7 during and 0 after, the background back, nothing
// written, blocks balanced.
UTEST(spells, STU_1_layout)
{
    SPELL_CASE("stu1");
    study_mage();
    CHARACTER before = who;
    size_t live = mem_test_live();
    snap(15 * MS, 0);
    key(STEP(1), K_X);
    kbd_set_passthrough(3);
    study(2);
    ASSERT_TRUE(snaps[0].taken);
    Dlg d;
    study_ref(&d, "1 0 0 ");
    ref_dlg(&d);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_EQ(7, N(snaps[0].passthrough));
    EXPECT_EQ(0, N(kbd_set_passthrough(-1)));
    EXPECT_TRUE(is_p(tgt->bits));
    EXPECT_EQ(0, memcmp(&before, &who, sizeof who));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(0, N(g_gui_state));
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(500, N(g_gui_bounds_x2)); // the reset with NULL at the exit
    SPELL_END();
}

// STU-2: flags without bit 1 (FDh, 0): no layer, the box stays after the exit.
UTEST(spells, STU_2_no_layer)
{
    static const int16_t flags[2] = {0xFD, 0};
    for (size_t f = 0; f < COUNT(flags); f++) {
        SPELL_CASE(f == 0 ? "stu2a" : "stu2b");
        study_mage();
        snap(STEP(1), 0);
        key(STEP(2), K_ESC);
        study(flags[f]);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_EQ(0, memcmp(snaps[0].tgt, tgt->bits, SCREEN));
        EXPECT_FALSE(is_p(tgt->bits));
        SPELL_END();
    }
}

// STU-3: ADD on "  MU00": "  MU00x2" marked, the summary redrawn; EXIT clears bytes 0-68 and
// writes the rows (68, not listed, cleared).
UTEST(spells, STU_3_add_exit)
{
    SPELL_CASE("stu3");
    study_mage();
    who.mage_memorized[68] = 5;
    who.mage_memorized[7] = 0;
    arrow(STEP(1), K_DOWN);
    key(STEP(2), K_A);
    snap(STEP(3), 0);
    key(STEP(4), K_X);
    study(2);
    ASSERT_TRUE(snaps[0].taken);
    Dlg d;
    study_ref(&d, "1 0 0 ");
    d.rows[1] = "  MU00x2";
    d.current = 1;
    d.summary_after = "2 0 0 ";
    ref_dlg(&d);
    EXPECT_TRUE(same_list(snaps[0].tgt));
    EXPECT_TRUE(same_summary(snaps[0].tgt));
    uint8_t want[69];
    memset(want, 0, sizeof want);
    want[0] = 2;
    EXPECT_EQ(0, memcmp(want, who.mage_memorized, sizeof want));
    SPELL_END();
}

// STU-4: one below the limit adds; at it "MEMORIZED MAX LEVEL 1 SPELLS" and a reset; a level-2
// spell at level 1 "THAT SPELL IS TOO HIGH LEVEL" and a reset; a header row nothing.
UTEST(spells, STU_4_limits)
{
    SPELL_CASE("stu4a");
    study_mage();
    who.mage_memorized[0] = 3; // limit 4 at level 5
    arrow(STEP(1), K_DOWN);
    key(STEP(2), K_A);
    key(STEP(3), K_A);
    key(STEP(4), K_ENTER);
    snap(STEP(5), 0);
    key(STEP(6), K_X);
    study(2);
    EXPECT_TRUE(one_msg("MEMORIZED MAX LEVEL 1 SPELLS"));
    EXPECT_EQ(4, N(who.mage_memorized[0]));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(X0 + 6, N(snaps[0].bounds_x1)); // the reset with the list after the box
    EXPECT_EQ(Y0 + 14, N(snaps[0].bounds_y1));
    SPELL_END();

    SPELL_CASE("stu4b");
    who_set(0x20, 1);
    book(true, 19);
    downs(1, 3); // row 3 "  MU19"
    key(STEP(4), K_A);
    key(STEP(5), K_ENTER);
    snap(STEP(6), 0);
    key(STEP(7), K_X);
    study(2);
    EXPECT_TRUE(one_msg("THAT SPELL IS TOO HIGH LEVEL"));
    EXPECT_EQ(0, N(who.mage_memorized[19]));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(X0 + 6, N(snaps[0].bounds_x1));
    SPELL_END();

    SPELL_CASE("stu4c");
    study_mage();
    key(STEP(1), K_A);
    key(STEP(2), K_X);
    study(2);
    EXPECT_TRUE(no_msg());
    EXPECT_EQ(1, N(who.mage_memorized[0]));
    SPELL_END();
}

// STU-5: a cleric of level 1: WIS 13 makes the limit 2, WIS 12 leaves 1.
UTEST(spells, STU_5_wisdom)
{
    for (int c = 0; c < 2; c++) {
        SPELL_CASE(c == 0 ? "stu5a" : "stu5b");
        who_set(0x01, 1);
        who.abilities[2] = (uint8_t)(c == 0 ? 13 : 12);
        book(false, 0);
        who.cleric_memorized[0] = 1;
        arrow(STEP(1), K_DOWN);
        key(STEP(2), K_A);
        key(STEP(3), K_ENTER);
        key(STEP(4), K_X);
        study(2);
        if (c == 0) {
            EXPECT_TRUE(no_msg());
            EXPECT_EQ(2, N(who.cleric_memorized[0]));
        } else {
            EXPECT_TRUE(one_msg("MEMORIZED MAX LEVEL 1 SPELLS"));
            EXPECT_EQ(1, N(who.cleric_memorized[0]));
        }
        SPELL_END();
    }
}

// STU-6: SUB on a header and on a count of 0 does nothing; on 2 "  MU01" still marked; on 1
// unmarked; the summary less each.
UTEST(spells, STU_6_sub)
{
    SPELL_CASE("stu6");
    who_set(0x20, 5);
    book(true, 0);
    book(true, 1);
    book(true, 2);
    who.mage_memorized[1] = 2;
    who.mage_memorized[2] = 1;
    key(STEP(1), K_S);
    arrow(STEP(2), K_DOWN);
    key(STEP(3), K_S);
    arrow(STEP(4), K_DOWN);
    key(STEP(5), K_S);
    arrow(STEP(6), K_DOWN);
    key(STEP(7), K_S);
    snap(STEP(8), 0);
    key(STEP(9), K_ESC);
    study(2);
    ASSERT_TRUE(snaps[0].taken);
    Dlg d;
    dlg_book(&d, true, "STUDY", 12, "3 0 0 ");
    static const char *const rows[12] = {"LEVEL 1 SPELLS:",
                                         "  MU00",
                                         "  MU01",
                                         "  MU02",
                                         "",
                                         "LEVEL 2 SPELLS:",
                                         "",
                                         "LEVEL 3 SPELLS:",
                                         "",
                                         "LEVEL 4 SPELLS:",
                                         "",
                                         "LEVEL 5 SPELLS:"};
    for (int i = 0; i < 12; i++) {
        d.rows[i] = rows[i];
    }
    d.marks[2] = 1;
    d.current = 3;
    d.summary_after = "1 0 0 ";
    ref_dlg(&d);
    EXPECT_TRUE(same_list(snaps[0].tgt));
    EXPECT_TRUE(same_summary(snaps[0].tgt));
    EXPECT_EQ(2, N(who.mage_memorized[1])); // ESC writes nothing
    SPELL_END();
}

// STU-7: ADD then CANCEL, ESC or a right release: nothing written.
UTEST(spells, STU_7_no_write)
{
    for (int c = 0; c < 3; c++) {
        SPELL_CASE(c == 0 ? "stu7a" : c == 1 ? "stu7b" : "stu7c");
        study_mage();
        arrow(STEP(1), K_DOWN);
        key(STEP(2), K_A);
        if (c == 0) {
            key(STEP(3), K_C);
        } else if (c == 1) {
            key(STEP(3), K_ESC);
        } else {
            button(STEP(3), 1, false, 10, 10);
        }
        study(2);
        EXPECT_EQ(1, N(who.mage_memorized[0]));
        EXPECT_EQ(0, N(kbd_set_passthrough(-1)));
        SPELL_END();
    }
}

// STU-8: a cleric's EXIT rewrites cleric bytes 0-36 (36 cleared), the mage's bytes intact.
UTEST(spells, STU_8_cleric_exit)
{
    SPELL_CASE("stu8");
    who_set(0x01, 5);
    book(false, 0);
    who.cleric_memorized[0] = 1;
    who.cleric_memorized[36] = 3;
    memset(who.mage_memorized, 0x11, sizeof who.mage_memorized);
    arrow(STEP(1), K_DOWN);
    key(STEP(2), K_A);
    key(STEP(3), K_X);
    study(2);
    uint8_t want[37];
    memset(want, 0, sizeof want);
    want[0] = 2;
    EXPECT_EQ(0, memcmp(want, who.cleric_memorized, sizeof want));
    for (int i = 0; i < 69; i++) {
        EXPECT_EQ(0x11, N(who.mage_memorized[i]));
    }
    SPELL_END();
}

// [DR-1.0.1 #288] STU-13: the study mage with MU68 (level 5) in the book, memorized twice: the list
// ends with "  MU68"; X: EXIT writes every row, the last one too (MU00 1, MU68 2; the audit's
// LOOPE-edef71b8 stops before the last, leaving 68 cleared).
UTEST(spells, STU_13_last_row)
{
    SPELL_CASE("stu13");
    study_mage();
    book(true, 68);
    who.mage_memorized[68] = 2;
    key(STEP(1), K_X);
    study(2);
    uint8_t want[69];
    memset(want, 0, sizeof want);
    want[0] = 1;
    want[68] = 2;
    EXPECT_EQ(0, memcmp(want, who.mage_memorized, sizeof want));
    SPELL_END();
}

// STU-9: a paladin's level is 8 less while the screen runs: 9 gives level 1 (one number), 10
// level 2 (two); back after the exit.
UTEST(spells, STU_9_paladin)
{
    for (int c = 0; c < 2; c++) {
        SPELL_CASE(c == 0 ? "stu9a" : "stu9b");
        who_set(0x08, (uint8_t)(9 + c));
        watched = &who;
        snap(15 * MS, 0);
        key(STEP(1), K_ESC);
        study(2);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_EQ(1 + c, N(snaps[0].level));
        EXPECT_EQ(9 + c, N(who.level));
        Dlg d;
        dlg_book(&d, true, "STUDY", 9, c == 0 ? "0 " : "0 0 ");
        ref_dlg(&d);
        EXPECT_TRUE(same_summary(snaps[0].tgt));
        SPELL_END();
    }
}

// STU-10: the summary's maximum: mage levels 239 (13h: 7), 249 (7), 248 (0), 11 (0); a cleric of
// level 10: six numbers, the sixth 0 (GD-1.0.1 PD-65).
UTEST(spells, STU_10_summary)
{
    static const struct {
        uint8_t cls, level;
        const char *summary;
    } rows[5] = {{0x20, 239, "1 0 0 0 0 0 0 "},
                 {0x20, 249, "1 0 0 0 0 0 0 "},
                 {0x20, 248, ""},
                 {0x20, 11, ""},
                 {0x01, 10, "1 0 0 0 0 0 "}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "stu10_%d", (int)i);
        SPELL_CASE(leaf);
        who_set(rows[i].cls, rows[i].level);
        book(true, 0);
        book(false, 0);
        who.mage_memorized[0] = 1;
        who.cleric_memorized[0] = 1;
        snap(15 * MS, 0);
        key(STEP(1), K_ESC);
        study(2);
        ASSERT_TRUE(snaps[0].taken);
        Dlg d;
        dlg_book(&d, true, "STUDY", 10, rows[i].summary);
        ref_dlg(&d);
        EXPECT_TRUE(same_summary(snaps[0].tgt));
        SPELL_END();
    }
}

// STU-11: the list's results refresh the marks of the current row and the one above: Enter on row
// 5 leaves row 0's -1 (marked); Space on row 2 is undone on the move to row 3.
UTEST(spells, STU_11_marks)
{
    SPELL_CASE("stu11");
    who_set(0x20, 5);
    for (int i = 0; i < 6; i++) {
        book(true, i);
    }
    who.mage_memorized[1] = 1;
    who.mage_memorized[3] = 2;
    who.mage_memorized[4] = 1;
    arrow(STEP(1), K_DOWN);
    arrow(STEP(2), K_HOME);
    int k = downs(3, 5);
    key(STEP(k), K_ENTER);
    arrow(STEP(k + 1), K_UP);
    arrow(STEP(k + 2), K_UP);
    arrow(STEP(k + 3), K_UP);
    key(STEP(k + 4), K_SPACE);
    snap(STEP(k + 5), 0);
    key(STEP(k + 6), K_ESC);
    study(2);
    ASSERT_TRUE(snaps[0].taken);
    Dlg d;
    dlg_book(&d, true, "STUDY", 15, "4 0 0 ");
    static const char *const rows[15] = {"LEVEL 1 SPELLS:", "  MU00", "  MU01",          "  MU02",
                                         "  MU03x2",        "  MU04", "  MU05",          "",
                                         "LEVEL 2 SPELLS:", "",       "LEVEL 3 SPELLS:", "",
                                         "LEVEL 4 SPELLS:", "",       "LEVEL 5 SPELLS:"};
    for (int i = 0; i < 15; i++) {
        d.rows[i] = rows[i];
    }
    d.marks[0] = -1;
    d.marks[2] = 1;
    d.marks[4] = 1;
    d.marks[5] = 1;
    d.current = 3;
    d.sync = true;
    ref_dlg(&d);
    EXPECT_TRUE(same_list(snaps[0].tgt));
    SPELL_END();
}

// The 78-line mage: all 69 in the book, each memorized once.
static void full_mage(void)
{
    who_set(0x20, 5);
    memset(who.mage_spellbook, 0xFF, sizeof who.mage_spellbook);
    memset(who.mage_memorized, 1, sizeof who.mage_memorized);
}

// The study or the cast screen at (X0, Y0) with flags 2.
static void book_run(bool study_screen)
{
    if (study_screen) {
        study(2);
    } else {
        spell_cast_screen(&who, "CAST", 2, X0, Y0, COLOR);
    }
}

// STU-12 and CST-6, part a: a click on the track scrolls; a drag first resets the dispatcher.
static void long_list_a(bool study_screen)
{
    full_mage();
    snap(STEP(1), 0);
    click(STEP(2), X0 + 0x76 + 7, Y0 + 14 + 60);
    snap(STEP(6), 1);
    button(STEP(7), 0, true, X0 + 0x76 + 7, Y0 + 14 + 3);
    snap(STEP(9), 2);
    move(STEP(10), X0 + 0x76 + 7, Y0 + 14 + 20);
    button(STEP(12), 0, false, X0 + 0x76 + 7, Y0 + 14 + 20);
    key(STEP(13), K_ESC);
    book_run(study_screen);
}

// Part b: Down 10 times syncs the knob; idle passes change nothing; the variant's two buttons do
// nothing.
static void long_list_b(bool study_screen)
{
    int k = downs(1, 10);
    snap(STEP(k + 1), 0);
    snap(STEP(k + 3), 1);
    key(STEP(k + 4), K_Y);
    key(STEP(k + 5), K_Z);
    snap(STEP(k + 6), 2);
    key(STEP(k + 7), K_ESC);
    book_run(study_screen);
}

// The checks of both parts.
#define LONG_LIST_CHECK_A()                                                                        \
    do {                                                                                           \
        ASSERT_TRUE(snaps[0].taken && snaps[1].taken && snaps[2].taken);                           \
        EXPECT_NE(0, memcmp(snaps[0].tgt, snaps[1].tgt, SCREEN)); /* scrolled */                   \
        EXPECT_EQ(0, N(snaps[2].gui_state));                      /* the reset before the drag */  \
        EXPECT_TRUE(snaps[2].active == NULL);                                                      \
    } while (0)
#define LONG_LIST_CHECK_B(study_screen, before)                                                    \
    do {                                                                                           \
        ASSERT_TRUE(snaps[0].taken && snaps[1].taken && snaps[2].taken);                           \
        EXPECT_EQ(0, memcmp(snaps[0].tgt, snaps[1].tgt, SCREEN));                                  \
        EXPECT_TRUE(same_between(snaps[1].tgt, snaps[2].tgt, X0, Y0, X0 + 0x8C, Y0 + 0x64));       \
        EXPECT_EQ(0, memcmp(&(before), &who, sizeof who));                                         \
        EXPECT_TRUE(no_msg());                                                                     \
        Dlg d_;                                                                                    \
        dlg_book(&d_, (study_screen), (study_screen) ? "STUDY" : "CAST", 78, "");                  \
        d_.current = 10;                                                                           \
        d_.top = 2;                                                                                \
        d_.sync = true;                                                                            \
        ref_dlg(&d_);                                                                              \
        EXPECT_TRUE(same_slider(snaps[0].tgt));                                                    \
    } while (0)

UTEST(spells, STU_12_long_list)
{
    SPELL_CASE("stu12a");
    long_list_a(true);
    LONG_LIST_CHECK_A();
    SPELL_END();

    SPELL_CASE("stu12b");
    static const uint16_t extra[2] = {0x18, 0x3EB};
    ASSERT_TRUE(btn_file("SPLBOOK.BTN", SPLBOOK, COUNT(SPLBOOK), extra, 2));
    full_mage();
    CHARACTER before = who;
    long_list_b(true);
    LONG_LIST_CHECK_B(true, before);
    SPELL_END();
}

// --------------------------------------------------------------------------------- the cast

static void cast(int16_t flags) { spell_cast_screen(&who, "CAST", flags, X0, Y0, COLOR); }

// The cast dialog of study_mage: its memorized lines and the summary of row 5 less its counts.
static void cast_ref(Dlg *d)
{
    dlg_book(d, false, "CAST", 12, "3 2 1 ");
    static const char *const rows[12] = {"LEVEL 1 SPELLS:",
                                         "  MU00",
                                         "",
                                         "LEVEL 2 SPELLS:",
                                         "",
                                         "LEVEL 3 SPELLS:",
                                         "",
                                         "LEVEL 4 SPELLS:",
                                         "",
                                         "LEVEL 5 SPELLS:",
                                         "",
                                         ""};
    for (int i = 0; i < 10; i++) {
        d->rows[i] = rows[i];
    }
    d->count = 10;
}

// CST-1: the layout (REF), the pass-through 7 then 0, the background back, blocks balanced.
UTEST(spells, CST_1_layout)
{
    SPELL_CASE("cst1");
    study_mage();
    size_t live = mem_test_live();
    snap(15 * MS, 0);
    key(STEP(1), K_X);
    cast(2);
    ASSERT_TRUE(snaps[0].taken);
    Dlg d;
    cast_ref(&d);
    ref_dlg(&d);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_EQ(7, N(snaps[0].passthrough));
    EXPECT_EQ(0, N(kbd_set_passthrough(-1)));
    EXPECT_TRUE(is_p(tgt->bits));
    EXPECT_EQ(N(live), N(mem_test_live()));
    // A changed summary is seen: the oracle can fail.
    d.summary = "9 2 1 ";
    ref_dlg(&d);
    EXPECT_FALSE(same_as_ref(snaps[0].tgt));
    SPELL_END();
}

// CST-2: flags bit 3 disables CAST, spell_lock STUDY (REF); a disabled button's key does nothing.
UTEST(spells, CST_2_disabled)
{
    for (int c = 0; c < 3; c++) {
        SPELL_CASE(c == 0 ? "cst2a" : c == 1 ? "cst2b" : "cst2c");
        study_mage();
        who.identify_used = 1; // CAST would show the day's message
        who.spell_lock = (uint8_t)(c == 1 ? 1 : 0);
        key(STEP(1), c == 0 ? K_C : K_S);
        snap(STEP(2), 0);
        key(STEP(3), K_X);
        if (c == 2) {
            key(STEP(4), K_X); // the reopened cast screen's
        }
        cast(c == 0 ? 0x0A : 2);
        ASSERT_TRUE(snaps[0].taken);
        Dlg d;
        cast_ref(&d);
        if (c == 0) {
            d.disabled[d.n_disabled++] = 0x14;
        } else if (c == 1) {
            d.disabled[d.n_disabled++] = 0x15;
        }
        ref_dlg(&d);
        if (c == 2) {
            // STUDY worked: the study screen is open, not the cast screen
            EXPECT_FALSE(same_as_ref(snaps[0].tgt));
        } else {
            EXPECT_TRUE(same_as_ref(snaps[0].tgt));
            EXPECT_TRUE(no_msg());
        }
        SPELL_END();
    }
}

// CST-3: CAST at hp 0 shows "MAY NOT CAST WHEN INJURED"; a cleric heals all; a mage opens the
// picker; a paladin nothing; each followed by the NULL reset.
UTEST(spells, CST_3_cast)
{
    static const struct {
        uint8_t cls;
        int16_t hp;
    } rows[4] = {{0x01, 0}, {0x01, 1}, {0x20, 1}, {0x08, 1}};
    for (size_t c = 0; c < COUNT(rows); c++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "cst3_%d", (int)c);
        SPELL_CASE(leaf);
        who_set(rows[c].cls, 5);
        who.hp = rows[c].hp;
        g_party.crew[3].hp = 2;
        g_heal_days = 0;
        key(STEP(1), K_C);
        if (c < 3) {
            key(STEP(2), c == 1 ? K_ENTER : K_ESC); // the box's, the confirm's or the picker's
        }
        snap(STEP(3), 0);
        key(STEP(4), K_X);
        cast(2);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_EQ(0, N(snaps[0].bounds_x1)); // the NULL reset after CAST
        EXPECT_EQ(500, N(snaps[0].bounds_x2));
        EXPECT_TRUE(snaps[0].active == NULL);
        if (c == 0) {
            EXPECT_TRUE(one_msg("MAY NOT CAST WHEN INJURED"));
        } else {
            EXPECT_TRUE(no_msg());
        }
        EXPECT_EQ(c == 1 ? 10 : 2, N(g_party.crew[3].hp));
        EXPECT_EQ(c == 1 ? 2 : 0, N(g_heal_days)); // a round that heals, a round that does not
        EXPECT_EQ(c == 2, g_save_buffer != NULL);
        SPELL_END();
    }
}

// CST-4: STUDY closes the screen and opens the study titled "STUDY SPELLS" at (90, 40); after its
// EXIT the cast screen reopens with "  MU00x2" at the pass-through 0; the background back.
UTEST(spells, CST_4_study)
{
    SPELL_CASE("cst4");
    study_mage();
    key(STEP(1), K_S);
    snap(STEP(2), 0);
    arrow(STEP(3), K_DOWN);
    key(STEP(4), K_A);
    key(STEP(5), K_X);
    snap(STEP(6), 1);
    key(STEP(7), K_X);
    cast(2);
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    Dlg d;
    study_ref(&d, "1 0 0 ");
    d.title = "STUDY SPELLS";
    d.title_font = f_normal;
    ref_dlg(&d);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_EQ(7, N(snaps[0].passthrough));
    cast_ref(&d);
    d.rows[1] = "  MU00x2";
    d.summary = "2 2 1 ";
    ref_dlg(&d);
    EXPECT_TRUE(same_list(snaps[1].tgt));
    EXPECT_TRUE(same_summary(snaps[1].tgt));
    EXPECT_EQ(0, N(snaps[1].passthrough));
    EXPECT_EQ(2, N(who.mage_memorized[0]));
    EXPECT_TRUE(is_p(tgt->bits));
    EXPECT_EQ(0, N(kbd_set_passthrough(-1)));
    SPELL_END();
}

// CST-5: the list's Enter and double click do nothing; ESC and a right release close.
UTEST(spells, CST_5_list_and_leave)
{
    for (int c = 0; c < 2; c++) {
        SPELL_CASE(c == 0 ? "cst5a" : "cst5b");
        study_mage();
        arrow(STEP(1), K_DOWN);
        key(STEP(2), K_ENTER);
        click(STEP(3), X0 + 20, Y0 + 14 + 8 + 2);
        click(STEP(3), X0 + 20, Y0 + 14 + 8 + 2);
        snap(STEP(5), 0);
        if (c == 0) {
            key(STEP(6), K_ESC);
        } else {
            button(STEP(6), 1, false, 10, 10);
        }
        snap(STEP(8), 1);
        cast(2);
        EXPECT_TRUE(snaps[0].taken);  // still open after the list's results
        EXPECT_FALSE(snaps[1].taken); // closed by then
        EXPECT_TRUE(no_msg());
        EXPECT_TRUE(is_p(tgt->bits));
        SPELL_END();
    }
}

UTEST(spells, CST_6_long_list)
{
    SPELL_CASE("cst6a");
    long_list_a(false);
    LONG_LIST_CHECK_A();
    SPELL_END();

    SPELL_CASE("cst6b");
    static const uint16_t extra[2] = {0x17, 0x3EB};
    ASSERT_TRUE(btn_file("SPLLOOK.BTN", SPLLOOK, COUNT(SPLLOOK), extra, 2));
    full_mage();
    CHARACTER before = who;
    long_list_b(false);
    LONG_LIST_CHECK_B(false, before);
    SPELL_END();
}

// CST-7: GD-1.0.1 PD-65 on screen: a level-10 cleric's summary ends in 0; a level-11 paladin's is
// one number, 5 less its level-1 count.
UTEST(spells, CST_7_summary)
{
    for (int c = 0; c < 2; c++) {
        SPELL_CASE(c == 0 ? "cst7a" : "cst7b");
        who_set((uint8_t)(c == 0 ? 0x01 : 0x08), (uint8_t)(c == 0 ? 10 : 11));
        who.cleric_memorized[0] = 1;
        snap(15 * MS, 0);
        key(STEP(1), K_ESC);
        cast(2);
        ASSERT_TRUE(snaps[0].taken);
        Dlg d;
        dlg_book(&d, false, "CAST", 10, c == 0 ? "3 5 3 3 2 0 " : "4 ");
        ref_dlg(&d);
        EXPECT_TRUE(same_summary(snaps[0].tgt));
        SPELL_END();
    }
}

// [DR-1.0.1 #138] CST-8: a pass with no event still dispatches while g_gui_state is set: CAST
// pressed by the mouse, the pointer moved off it (the pass with no event cancels the press), back
// on, released: nothing is cast, so a cleric at hp 0 sees no box (the audit's DROP-043be37f).
UTEST(spells, CST_8_press_cancelled_off_button)
{
    SPELL_CASE("cst8");
    who_set(0x01, 5);
    who.hp = 0;
    // CAST: spllook.btn's (6, 102), 40 x 14, at (X0, Y0).
    const int16_t cx = X0 + 6 + 20;
    const int16_t cy = Y0 + 102 + 7;
    button(STEP(1), 0, true, cx, cy);
    move(STEP(2), 20, 20);
    move(STEP(3), cx, cy);
    button(STEP(4), 0, false, cx, cy);
    key(STEP(5), K_X);
    key(STEP(6), K_ENTER); // a box's, should one have opened
    key(STEP(7), K_X);
    cast(2);
    EXPECT_TRUE(no_msg());
    SPELL_END();
}

// [DR-1.0.1 #288] CST-9 (the close with the layer): the cast box at (20, 60), y above x; X: the
// background restored and its box (20, 60)-(A0h, B4h) marked, so after one present the screen's box
// area is the target's (the audit's DEL-645a42c0 keeps the open's mark, whose bottom is x + 78h:
// rows 8Dh-B4h left with the box on the screen).
UTEST(spells, CST_9_close_mark)
{
    SPELL_CASE("cst9");
    study_mage();
    key(STEP(1), K_X);
    spell_cast_screen(&who, "CAST", 2, 20, 60, COLOR);
    EXPECT_TRUE(is_p(tgt->bits));
    drawbuf_present();
    bool same = true;
    for (int y = 60; y <= 60 + 0x78; y++) {
        same = same && memcmp(g_screen + y * W + 20, tgt->bits + y * W + 20, 0x8D) == 0;
    }
    EXPECT_TRUE(same);
    SPELL_END();
}

// ------------------------------------------------------------------------------ the sheet

// The sheet of officer 0 (the captain, id 1) at (x, y): its items from DEFAULT.PIM.
static int16_t sheet(int16_t x, int16_t y, int16_t flags, int16_t label)
{
    return char_sheet_screen(x, y, &g_party.crew[0], flags, label);
}

// SHS-1: SHOWCR at (86, 50) in B0h: OK returns 0, RE-ROLL 1; SHOWC's EXIT 0 (REF).
UTEST(spells, SHS_1_layout)
{
    static const struct {
        int16_t flags;
        uint8_t key;
        int16_t result;
    } rows[3] = {{1, K_O, 0}, {1, K_R, 1}, {0, K_X, 0}};
    for (size_t c = 0; c < COUNT(rows); c++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "shs1_%d", (int)c);
        SCR_CASE(leaf);
        g_party.crew[0].class_bits = 0x04;
        g_party.crew[0].level = 3;
        size_t live = mem_test_live();
        snap(15 * MS, 0);
        key(STEP(1), rows[c].key);
        EXPECT_EQ(N(rows[c].result), N(sheet(86, 50, rows[c].flags, 0xB0)));
        ASSERT_TRUE(snaps[0].taken);
        ITEM items[SLOTS];
        memset(items, 0, sizeof items);
        ref_sheet(86, 50, &g_party.crew[0], rows[c].flags, 0xB0, items, true);
        EXPECT_TRUE(same_as_ref(snaps[0].tgt));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_TRUE(no_msg());
        CASE_END();
    }
}

// SHS-2: SPELLS for classes 1, 20h, 21h and a paladin above level 8 only: the cast screen opens.
UTEST(spells, SHS_2_spells_rule)
{
    static const uint8_t classes[6] = {0x01, 0x20, 0x21, 0x04, 0x40, 0x08};
    for (size_t c = 0; c < COUNT(classes); c++) {
        for (uint8_t level = 8; level <= 9; level++) {
            char leaf[16];
            snprintf(leaf, sizeof leaf, "shs2_%d_%d", (int)c, level);
            SCR_CASE(leaf);
            g_party.crew[0].class_bits = classes[c];
            g_party.crew[0].level = level;
            key(STEP(1), K_S);
            snap(STEP(2), 0);
            key(STEP(3), K_X);
            key(STEP(4), K_X);
            (void)sheet(X0, Y0, 0, COLOR);
            ASSERT_TRUE(snaps[0].taken);
            bool opens =
                classes[c] != 0x04 && classes[c] != 0x40 && (classes[c] != 0x08 || level == 9);
            EXPECT_EQ(opens ? 7 : 0, N(snaps[0].passthrough));
            CASE_END();
        }
    }
}

// SHS-3: ITEMS: TRADE's ESC value starts from y (AD-7): at y 0 nothing, at y 1 the picker; flags
// 104h leave the inventory's DROP and EXIT only (POOL does nothing), 400h all (POOL's picker).
UTEST(spells, SHS_3_items)
{
    static const struct {
        int16_t y, flags;
        uint8_t key;
        bool picker;
    } rows[4] = {
        {0, 0, K_T, false}, {1, 0, K_T, true}, {Y0, 0x104, K_P, false}, {Y0, 0x400, K_P, true}};
    for (size_t c = 0; c < COUNT(rows); c++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "shs3_%d", (int)c);
        SCR_CASE(leaf);
        pim_item(0, 0, 5, 0, "SWORD", "SWORD");
        ASSERT_TRUE(pim_save());
        key(STEP(1), K_I);
        key(STEP(2), rows[c].key);
        snap(STEP(3), 0);
        key(STEP(3), K_ESC);
        key(STEP(4), K_ESC);
        key(STEP(5), K_ESC);
        key(STEP(6), K_ESC);
        key(STEP(7), K_ESC);
        (void)sheet(X0, rows[c].y, rows[c].flags, COLOR);
        EXPECT_EQ(rows[c].picker, g_save_buffer != NULL);
        if (c == 2) {
            ASSERT_TRUE(snaps[0].taken);
            // The inventory's band holds the record's name, in the font the sheet's buttons left.
            ref_p();
            drawbuf_select(ref);
            g_font = f_normal;
            GADGET panel;
            memset(&panel, 0, sizeof panel);
            panel.x = X0 + 2;
            panel.y = Y0 + 2;
            panel.w = 0x87;
            panel.h = 0x74;
            panel.flags = 0x40;
            gui_draw_panel(&panel, 0);
            gui_draw_title(0x84, X0, Y0 + 4, "OFFICER 0");
            drawbuf_select(tgt);
            EXPECT_TRUE(same_in(snaps[0].tgt, X0 + 4, Y0 + 2, X0 + 0x82, Y0 + 9));
        }
        CASE_END();
    }
}

// SHS-4: ITEMS: READY an armour, EXIT: the sheet redrawn with the new ARMOR CLASS (REF); OK
// writes DEFAULT.PIM with bit 6.
UTEST(spells, SHS_4_items_redraw)
{
    SCR_CASE("shs4");
    g_party.crew[0].class_bits = 0x04;
    pim_item(0, 0, 5, 0, "PLATE", "PLATE");
    pim[0][0].type = 9;
    pim[0][0].ac_base = 7;
    ASSERT_TRUE(pim_save());
    int8_t ac_before = g_party.crew[0].ac_bonus;
    key(STEP(1), K_I);
    key(STEP(2), K_R);
    key(STEP(3), K_X);
    snap(STEP(4), 0);
    key(STEP(5), K_O);
    EXPECT_EQ(0, N(sheet(86, 50, 1, 0xB0)));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_NE(N(ac_before), N(g_party.crew[0].ac_bonus));
    ITEM items[SLOTS];
    crew_items_read(items, 0);
    EXPECT_EQ(0x40, N(items[0].flags & 0x40));
    ref_sheet(86, 50, &g_party.crew[0], 1, 0xB0, items, true);
    EXPECT_TRUE(same_in(snaps[0].tgt, 86 + 2, 50 + 2, 86 + 0x87, 50 + 100));
    CASE_END();
}

// SHS-5: a mage with an unidentified readied weapon: flags 108h's low byte disables CAST in the
// cast screen titled "SPELLS MEMORIZED"; with 101h CAST identifies it through the picker and the
// redrawn sheet's WEAPON row shows its name.
UTEST(spells, SHS_5_spells_and_identify)
{
    SCR_CASE("shs5a");
    g_party.crew[0].class_bits = 0x20;
    pim_item(0, 0, 5, 0x40, "SWORD +2", "SWORD");
    pim[0][0].type = 0x0A;
    ASSERT_TRUE(pim_save());
    key(STEP(1), K_S);
    snap(STEP(2), 0);
    key(STEP(3), K_C);
    key(STEP(4), K_X);
    key(STEP(5), K_X);
    (void)sheet(X0, Y0, 0x108, COLOR);
    EXPECT_TRUE(g_save_buffer == NULL);
    ASSERT_TRUE(snaps[0].taken);
    Dlg d;
    dlg_book(&d, false, "SPELLS MEMORIZED", 9, "0 ");
    d.title_font = f_normal; // the sheet's buttons left it
    d.disabled[d.n_disabled++] = 0x14;
    ref_dlg(&d);
    EXPECT_TRUE(same_in(snaps[0].tgt, X0, Y0, X0 + 0x8C, Y0 + 12)); // the title band
    CASE_END();

    SCR_CASE("shs5b");
    g_party.crew[0].class_bits = 0x20;
    pim_item(0, 0, 5, 0x40, "SWORD +2", "SWORD");
    pim[0][0].type = 0x0A;
    ASSERT_TRUE(pim_save());
    key(STEP(1), K_S);
    key(STEP(2), K_C);
    int k = pick(2, 0);
    key(STEP(k + 1), K_O);
    key(STEP(k + 2), K_ENTER); // "ITS A SWORD +2"
    key(STEP(k + 3), K_X);
    snap(STEP(k + 4), 0);
    key(STEP(k + 5), K_O);
    EXPECT_EQ(0, N(sheet(X0, Y0, 0x101, COLOR)));
    EXPECT_TRUE(one_msg("ITS A SWORD +2"));
    ASSERT_TRUE(snaps[0].taken);
    ITEM items[SLOTS];
    crew_items_read(items, 0);
    EXPECT_EQ(0x41, N(items[0].flags));
    ref_sheet(X0, Y0, &g_party.crew[0], 1, COLOR, items, false);
    EXPECT_TRUE(same_in(snaps[0].tgt, X0 + 2, Y0 + 2, X0 + 0x87, Y0 + 100));
    CASE_END();
}

// SHS-5c: SPELLS writes the sheet's block first: the sword unreadied in ITEMS is unreadied in
// DEFAULT.PIM while the cast screen is open.
UTEST(spells, SHS_5c_items_written)
{
    SCR_CASE("shs5c");
    g_party.crew[0].class_bits = 0x20;
    pim_item(0, 0, 5, 0x40, "SWORD +2", "SWORD");
    pim[0][0].type = 0x0A;
    ASSERT_TRUE(pim_save());
    key(STEP(1), K_I);
    key(STEP(2), K_R);
    key(STEP(3), K_X);
    snap(STEP(4), 0);
    key(STEP(5), K_S);
    snap(STEP(6), 1);
    key(STEP(7), K_X);
    key(STEP(8), K_O);
    EXPECT_EQ(0, N(sheet(X0, Y0, 0x101, COLOR)));
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_EQ(0x40, N(snaps[0].pim_flags)); // ITEMS changed only the sheet's block
    EXPECT_EQ(0, N(snaps[1].pim_flags));
    EXPECT_EQ(7, N(snaps[1].passthrough));
    CASE_END();
}

// SHS-6: flags 2: ESC and a right release return 0 with the background back; flags 0: the sheet
// stays; the pass-through untouched; the spell names freed.
UTEST(spells, SHS_6_leave)
{
    for (int c = 0; c < 3; c++) {
        SCR_CASE(c == 0 ? "shs6a" : c == 1 ? "shs6b" : "shs6c");
        kbd_set_passthrough(3);
        size_t live = mem_test_live();
        snap(STEP(1), 0);
        if (c == 1) {
            button(STEP(2), 1, false, 10, 10);
        } else {
            key(STEP(2), K_ESC);
        }
        EXPECT_EQ(0, N(sheet(X0, Y0, c == 2 ? 0 : 2, COLOR)));
        ASSERT_TRUE(snaps[0].taken);
        if (c == 2) {
            EXPECT_EQ(0, memcmp(snaps[0].tgt, tgt->bits, SCREEN));
            EXPECT_FALSE(is_p(tgt->bits));
        } else {
            EXPECT_TRUE(is_p(tgt->bits));
        }
        EXPECT_EQ(3, N(kbd_set_passthrough(-1)));
        EXPECT_EQ(3, N(snaps[0].passthrough));
        EXPECT_EQ(N(live), N(mem_test_live()));
        CASE_END();
    }
}

// SHS-7: SHOWCR's buttons 13h and 18h do nothing.
UTEST(spells, SHS_7_other_ids)
{
    SCR_CASE("shs7");
    static const uint16_t extra[2] = {0x13, 0x18};
    ASSERT_TRUE(btn_file("SHOWCR.BTN", SHOWCR, COUNT(SHOWCR), extra, 2));
    snap(STEP(1), 0);
    key(STEP(2), K_Y);
    key(STEP(3), K_Z);
    snap(STEP(4), 1);
    key(STEP(5), K_O);
    EXPECT_EQ(0, N(sheet(X0, Y0, 1, COLOR)));
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_EQ(0, N(snaps[1].passthrough));
    EXPECT_TRUE(g_save_buffer == NULL);
    EXPECT_TRUE(no_msg());
    CASE_END();
}

// ------------------------------------------------------------------------ the hotkey colours

// [DR-1.0.1 #109] F-1 (CP_109 S3, rows HK-1-HK-5): the original zeroes each button's unused word
// +12h and writes the label colour at +10h, leaving the hot colour +14h as the .BTN file gives it
// (SJ_decomp work/xmatch/disasm_sj.txt 0x37bc5, 0x38a4e, 0x3954d, 0x3a897; SJ:platform/gui.md's
// button record). A model of gui_button_draw_label's two passes in font 1, the identity font
// f_normal (6 rows, glyphs 5 columns apart; a glyph's upper three rows are its code and its lower
// three the code shifted up four bits, MSB its left column), centred in the button: the shadow at
// (+1, +1) in g_gui_color_dark, then the text, the letter after '^' in hot and the others in color.
enum { LBL_H = 6, LBL_ADV = 5, LBL_ROWS = LBL_H + 1, LBL_COLS = 40 * LBL_ADV + 9 };

static uint8_t glyph_row(char c, int r)
{
    uint8_t code = (uint8_t)c;
    return r < LBL_H / 2 ? code : (uint8_t)(code << 4);
}

// Every pixel the model of button b's label paints, the button moved by (dx, dy), has the model's
// colour in bits (the first difference on stderr); *hot_n counts the pixels painted in hot.
static bool label_is(const uint8_t *bits, const BtnRow *b, int16_t dx, int16_t dy, int16_t color,
                     int16_t hot, int *hot_n)
{
    static int16_t canvas[LBL_ROWS][LBL_COLS];
    for (int r = 0; r < LBL_ROWS; r++) {
        for (int c = 0; c < LBL_COLS; c++) {
            canvas[r][c] = -1;
        }
    }
    int shown = 0;
    for (const char *p = b->label; *p != '\0'; p++) {
        shown += *p != '^';
    }
    if (shown > 40) {
        return false;
    }
    for (int pass = 0; pass < 2; pass++) {
        int off = pass == 0 ? 1 : 0; // the shadow one column right and one row down
        int col = off;
        bool next_hot = false;
        for (const char *p = b->label; *p != '\0'; p++) {
            if (*p == '^') {
                next_hot = true;
                continue;
            }
            int16_t ink = pass == 0 ? g_gui_color_dark : next_hot ? hot : color;
            for (int r = 0; r < LBL_H; r++) {
                for (int k = 0; k < 8; k++) {
                    if ((glyph_row(*p, r) & (0x80 >> k)) != 0) {
                        canvas[r + off][col + k] = ink;
                    }
                }
            }
            col += LBL_ADV;
            next_hot = false;
        }
    }
    int x0 = dx + b->x + (((int)b->w - shown * LBL_ADV) >> 1);
    int y0 = dy + b->y + (((int)b->h - LBL_H) >> 1);
    *hot_n = 0;
    for (int r = 0; r < LBL_ROWS; r++) {
        for (int c = 0; c < LBL_COLS; c++) {
            int x = x0 + c;
            int y = y0 + r;
            // The identity glyphs are 8 columns wide: what the last one paints past the button's
            // face, later drawing may cover.
            if (canvas[r][c] < 0 || x <= dx + b->x || x >= dx + b->x + b->w - 1) {
                continue;
            }
            if (y < 0 || y >= H || bits[y * W + x] != (uint8_t)canvas[r][c]) {
                fprintf(stderr, "%s: (%d, %d) is %02X, the model's %02X\n", b->label, x, y,
                        y >= 0 && y < H ? (unsigned)bits[y * W + x] : 0xFFFFu,
                        (unsigned)canvas[r][c]);
                return false;
            }
            *hot_n += canvas[r][c] == hot;
        }
    }
    return true;
}

// The labels of rows[0..n) at (dx, dy) in color, each hotkey letter in hots[i] and seen.
static bool labels_are(const uint8_t *bits, const BtnRow *rows, size_t n, int16_t dx, int16_t dy,
                       int16_t color, const int16_t *hots)
{
    bool ok = true;
    for (size_t i = 0; i < n; i++) {
        int hot_n = 0;
        ok = label_is(bits, &rows[i], dx, dy, color, hots[i], &hot_n) && hot_n > 0 && ok;
    }
    return ok;
}

static const int16_t HOT15[4] = {15, 15, 15, 15};

// HK-1: SHOWCR's sheet of a mage (SPELLS enabled): every label as the model draws it, the hotkey
// letters (I of the first button, O of the last) in the file's 15, the others in the label
// colour, the shadows in g_gui_color_dark. Before #109 the hotkey letters were 0.
UTEST(spells, HK_1_showcr)
{
    SCR_CASE("hk1");
    g_party.crew[0].class_bits = 0x20;
    g_party.crew[0].level = 3;
    snap(15 * MS, 0);
    key(STEP(1), K_O);
    EXPECT_EQ(0, N(sheet(86, 50, 1, 0xB0)));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(labels_are(snaps[0].tgt, SHOWCR, COUNT(SHOWCR), 86, 50, 0xB0, HOT15));
    // The hot colour 0 is seen: the model can fail.
    int hot_n = 0;
    EXPECT_FALSE(label_is(snaps[0].tgt, &SHOWCR[0], 86, 50, 0xB0, 0, &hot_n));
    EXPECT_TRUE(no_msg());
    CASE_END();
}

// HK-2: SHOWC's sheet: I of ITEMS and the mid-label X of E^XIT, the last button, in 15.
UTEST(spells, HK_2_showc)
{
    SCR_CASE("hk2");
    g_party.crew[0].class_bits = 0x20;
    g_party.crew[0].level = 3;
    snap(15 * MS, 0);
    key(STEP(1), K_X);
    EXPECT_EQ(0, N(sheet(X0, Y0, 0, COLOR)));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(labels_are(snaps[0].tgt, SHOWC, COUNT(SHOWC), X0, Y0, COLOR, HOT15));
    CASE_END();
}

// HK-3: the identification's ITEMGET at (0B5h, 0) in 20h: C of CANCEL and O of OK, the last, in
// the file's 4.
UTEST(spells, HK_3_itemget)
{
    SCR_CASE("hk3");
    id_items(0x0007, 0);
    ASSERT_TRUE(pim_save());
    snap(15 * MS, 0);
    key(STEP(1), K_C);
    EXPECT_EQ(1, N(item_identify_screen(4)));
    ASSERT_TRUE(snaps[0].taken);
    static const int16_t hots[2] = {4, 4};
    EXPECT_TRUE(labels_are(snaps[0].tgt, ITEMGET, COUNT(ITEMGET), 0xB5, 0, 0x20, hots));
    CASE_END();
}

// HK-4: the study's SPLBOOK (A of ADD first, X of E^XIT last) and the cast's SPLLOOK (C of CAST
// first, X of E^XIT last) at (X0, Y0) in COLOR, every hotkey letter in 15.
UTEST(spells, HK_4_books)
{
    for (int c = 0; c < 2; c++) {
        SPELL_CASE(c == 0 ? "hk4a" : "hk4b");
        study_mage();
        snap(15 * MS, 0);
        key(STEP(1), K_X);
        if (c == 0) {
            study(2);
        } else {
            cast(2);
        }
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_TRUE(c == 0
                        ? labels_are(snaps[0].tgt, SPLBOOK, COUNT(SPLBOOK), X0, Y0, COLOR, HOT15)
                        : labels_are(snaps[0].tgt, SPLLOOK, COUNT(SPLLOOK), X0, Y0, COLOR, HOT15));
        SPELL_END();
    }
}

// HK-5: a SHOWCR whose four buttons have the hot colours 71h-74h: each hotkey letter in its own
// button's, so a walk that reuses the first record or stops early fails.
UTEST(spells, HK_5_own_colours)
{
    SCR_CASE("hk5");
    BtnRow rows[4];
    static const int16_t hots[4] = {0x71, 0x72, 0x73, 0x74};
    for (int i = 0; i < 4; i++) {
        rows[i] = SHOWCR[i];
        rows[i].hot = (uint16_t)hots[i];
    }
    ASSERT_TRUE(btn_file("SHOWCR.BTN", rows, COUNT(rows), NULL, 0));
    g_party.crew[0].class_bits = 0x20;
    g_party.crew[0].level = 3;
    snap(15 * MS, 0);
    key(STEP(1), K_O);
    EXPECT_EQ(0, N(sheet(X0, Y0, 1, COLOR)));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(labels_are(snaps[0].tgt, rows, COUNT(rows), X0, Y0, COLOR, hots));
    CASE_END();
}

// ------------------------------------------------------------------------------ the sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// SBX-1: the sandbox's five .BTN files equal the synthetic ones field by field.
UTEST(spells_sandbox, SBX_1_btn)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-1 needs the sandbox's .BTN files");
    }
    CASE_BEGIN("sbx1");
    static const char *const names[5] = {"showc", "showcr", "itemget", "splbook", "spllook"};
    static const int sizes[5] = {3, 4, 2, 4, 3};
    GADGET *mine[5];
    for (int f = 0; f < 5; f++) {
        mine[f] = btn_load(names[f]);
    }
    ASSERT_TRUE(content_set_installation(game_dir()));
    for (int f = 0; f < 5; f++) {
        GADGET *game = btn_load(names[f]);
        int n = 0;
        const GADGET *a = mine[f];
        const GADGET *b = game;
        for (; a != NULL && b != NULL; a = a->next, b = b->next, n++) {
            EXPECT_EQ(N(a->id), N(b->id));
            EXPECT_EQ(N(a->type), N(b->type));
            EXPECT_EQ(N(a->x), N(b->x));
            EXPECT_EQ(N(a->y), N(b->y));
            EXPECT_EQ(N(a->w), N(b->w));
            EXPECT_EQ(N(a->h), N(b->h));
            EXPECT_EQ(N(a->color), N(b->color));
            EXPECT_EQ(N(a->flags), N(b->flags));
            EXPECT_EQ(N(a->state), N(b->state));
            ASSERT_TRUE(a->data != NULL && b->data != NULL);
            const GUI_BUTTON *ra = a->data;
            const GUI_BUTTON *rb = b->data;
            EXPECT_EQ(N(ra->nav_up), N(rb->nav_up));
            EXPECT_EQ(N(ra->nav_down), N(rb->nav_down));
            EXPECT_EQ(N(ra->nav_left), N(rb->nav_left));
            EXPECT_EQ(N(ra->nav_right), N(rb->nav_right));
            EXPECT_EQ(N(ra->hotkey), N(rb->hotkey));
            EXPECT_EQ(N(ra->group), N(rb->group));
            EXPECT_EQ(N(ra->color), N(rb->color));
            EXPECT_EQ(N(ra->hot_color), N(rb->hot_color));
            EXPECT_EQ(N(ra->font), N(rb->font));
            EXPECT_STREQ((const char *)ra->label, (const char *)rb->label);
        }
        EXPECT_EQ(sizes[f], n);
        EXPECT_TRUE(a == NULL && b == NULL);
        gui_controls_free(mine[f]);
        gui_controls_free(game);
    }
    CASE_END();
}

// The names of a sandbox spell list, read from the file: the text before each CR.
static int list_names(const char *file, char names[][40], int max)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game_dir(), file);
    size_t n = 0;
    char *text = host_load_file(path, &n);
    if (text == NULL) {
        return 0;
    }
    int count = 0;
    size_t start = 0;
    for (size_t i = 0; i < n && count < max; i++) {
        if (text[i] == '\r') {
            size_t len = i - start < 39 ? i - start : 39;
            memcpy(names[count], text + start, len);
            names[count][len] = '\0';
            count++;
        }
        if (text[i] == '\n') {
            start = i + 1;
        }
    }
    host_free(text);
    return count;
}

// SBX-2: the sandbox's officers (DEFAULT.PTY) and spell lists: both builders equal a model from
// the record's bytes and the lists' names; every memorized count is at most 9 (CP_101 C-7).
UTEST(spells_sandbox, SBX_2_lists)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-2 needs the sandbox's DEFAULT.PTY and lists");
    }
    CASE_BEGIN("sbx2");
    static char mu_names[69][40];
    static char cl_names[37][40];
    ASSERT_EQ(69, list_names("MUSPELLS.DAT", mu_names, 69));
    ASSERT_EQ(37, list_names("CLSPELLS.DAT", cl_names, 37));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PTY", game_dir());
    size_t size = 0;
    uint8_t *pty = host_load_file(path, &size);
    ASSERT_TRUE(pty != NULL);
    ASSERT_TRUE(size >= (size_t)PARTY_SIZE);
    ASSERT_TRUE(put(fx.current, "DEFAULT.PTY", pty, size));
    ASSERT_TRUE(content_set_installation(game_dir()));
    spell_names_load();
    party_read(&g_party, "DEFAULT.PTY");
    static const uint8_t mage_ranges[10] = {0, 19, 19, 35, 35, 50, 50, 63, 63, 69};
    static const uint8_t cleric_ranges[10] = {0, 7, 7, 15, 15, 24, 24, 31, 31, 37};
    for (int m = 0; m < CREW; m++) {
        const uint8_t *rec = pty + 0x1E + (size_t)m * CHARACTER_SIZE;
        bool mage = (rec[0x160] & 0x20) != 0;
        const uint8_t *mem = rec + (mage ? 0x189 : 0x1CE);
        const uint8_t *bits = rec + (mage ? 0x1F3 : 0x1FC);
        const uint8_t *ranges = mage ? mage_ranges : cleric_ranges;
        int spells = mage ? 69 : 37;
        for (int i = 0; i < spells; i++) {
            EXPECT_TRUE(mem[i] <= 9);
        }
        for (int pass = 0; pass < 2; pass++) {
            char want[LINES][48];
            int n = 0;
            snprintf(want[n++], sizeof want[0], "LEVEL 1 SPELLS:");
            for (int lv = 0; lv < 5; lv++) {
                for (int i = ranges[lv * 2]; i < ranges[lv * 2 + 1]; i++) {
                    bool listed = pass == 0 ? mem[i] != 0 : (bits[i >> 3] & (1 << (i & 7))) != 0;
                    if (!listed) {
                        continue;
                    }
                    const char *name = mage ? mu_names[i] : cl_names[i];
                    if (mem[i] < 2) {
                        snprintf(want[n++], sizeof want[0], "  %s", name);
                    } else {
                        snprintf(want[n++], sizeof want[0], "  %sx%d", name, mem[i]);
                    }
                }
                if (lv < 4) {
                    want[n++][0] = '\0';
                    snprintf(want[n++], sizeof want[0], "LEVEL %d SPELLS:", lv + 2);
                }
            }
            int16_t got = pass == 0 ? spell_list_memorized(&g_party.crew[m], lines, ids, summary)
                                    : spell_list_studyable(&g_party.crew[m], lines, ids, spells_of,
                                                           levels_of, (char *)counts);
            EXPECT_EQ(N(n), N(got));
            for (int i = 0; i < n && i < got; i++) {
                EXPECT_STREQ(want[i], lines[i]);
            }
            lines_free(got);
        }
    }
    spell_names_free();
    host_free(pty);
    CASE_END();
}

// SBX-3: the sandbox's DEFAULT.PTY and DEFAULT.PIM in the scratch current game: each officer's
// sheet with flags 0Dh and 0, ESC: no fatal, DEFAULT.PIM unchanged.
UTEST(spells_sandbox, SBX_3_sheets)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-3 needs the sandbox's DEFAULT.PTY and PIM");
    }
    char path[PATH_LEN];
    size_t pty_n = 0;
    size_t pim_n = 0;
    snprintf(path, sizeof path, "%s/DEFAULT.PTY", game_dir());
    uint8_t *pty = host_load_file(path, &pty_n);
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", game_dir());
    uint8_t *pim_file = host_load_file(path, &pim_n);
    ASSERT_TRUE(pty != NULL && pim_file != NULL);
    for (int m = 0; m < CREW; m++) {
        for (int f = 0; f < 2; f++) {
            char leaf[16];
            snprintf(leaf, sizeof leaf, "sbx3_%d_%d", m, f);
            SCR_CASE(leaf);
            ASSERT_TRUE(put(fx.current, "DEFAULT.PTY", pty, pty_n));
            ASSERT_TRUE(put(fx.current, "DEFAULT.PIM", pim_file, pim_n));
            party_read(&g_party, "DEFAULT.PTY");
            key(STEP(1), K_ESC);
            EXPECT_EQ(0, N(char_sheet_screen(86, 50, &g_party.crew[m], f == 0 ? 0x0D : 0, 0x20)));
            size_t after_n = 0;
            snprintf(path, sizeof path, "%s/DEFAULT.PIM", fx.current);
            uint8_t *after = host_load_file(path, &after_n);
            ASSERT_TRUE(after != NULL);
            EXPECT_EQ(N(pim_n), N(after_n));
            EXPECT_EQ(0, memcmp(pim_file, after, pim_n));
            host_free(after);
            CASE_END();
        }
    }
    host_free(pty);
    host_free(pim_file);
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

// TRC-1: the script: a cleric's sheet, SPELLS, CAST (the confirm's ESC), STUDY, EXIT, EXIT, EXIT;
// then a mage's identification of member 4 with CANCEL.
UTEST(spells_trace, TRC_1_functions)
{
    SCR_CASE("trc1");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", fx.root);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SJ");
    g_party.crew[0].class_bits = 0x01;
    g_party.crew[0].level = 5;
    key(STEP(1), K_S);
    key(STEP(2), K_C);
    key(STEP(3), K_ESC);
    key(STEP(4), K_S);
    key(STEP(5), K_X);
    key(STEP(6), K_X);
    key(STEP(7), K_X);
    (void)sheet(X0, Y0, 0, COLOR);
    id_items(0x0007, 0);
    ASSERT_TRUE(pim_save());
    who_set(0x20, 5);
    uint64_t now = host_time_ns();
    for (int i = 0; i < 4; i++) {
        arrow(now + STEP(1 + i), K_DOWN);
    }
    key(now + STEP(5), K_ENTER);
    key(now + STEP(6), K_C);
    spell_identify(&who);
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(trace_row(text, "char_sheet_screen", 1));
    EXPECT_TRUE(trace_row(text, "spell_cast_screen", 1));
    EXPECT_TRUE(trace_row(text, "spell_list_memorized", 2));
    EXPECT_TRUE(trace_row(text, "spell_heal_all", 1));
    EXPECT_TRUE(trace_row(text, "spell_study_screen", 1));
    EXPECT_TRUE(trace_row(text, "spell_list_studyable", 1));
    EXPECT_TRUE(trace_row(text, "spell_wisdom_bonus", 1));
    EXPECT_TRUE(trace_row(text, "spell_identify", 1));
    EXPECT_TRUE(trace_row(text, "item_identify_screen", 1));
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
        fprintf(stderr, "test_shared_spells: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
