// [DR-1.0.1 #100] shared.inventory (TA-1.0.1.4 §4.6, §8, AD-7, AD-9 (j); GD-1.0.1 RL-4, RL-5,
// Q-18; coding plan CP_100 §4, D-6): game/shared's item_can_ready and inventory_screen.
//
// Four suites. inventory always runs. Each case starts from the program image of every module it
// touches, a scratch installation (SCRATCH/<case>/game) of synthetic test data (ITMLOOK.BTN with
// the game's eight controls written field by field, GUIUP.MSH, GUIDOWN.MSH) and a scratch current
// game (SCRATCH/<case>/current) holding a synthetic DEFAULT.PIM: not game data (REQ-1.0.1 NFR-7).
// Identity fonts, a 320 x 200 target filled with the pattern P and virtual time with an observer
// that pushes host events, arms an allocation failure and takes snapshots. Pictures are checked
// against REF, a second buffer filled with P on which the case replays its own literal call
// script (the panel, its own btn_load chain moved and coloured, the title, a list and slider chain
// it builds with the rows, marks, current, top and knob it expects, the gold texts, the disabled
// buttons) with the offsets, ids and colours of the disassembly (SJ_decomp work/xmatch/
// disasm_sj.txt 0x3d057-0x3ec87, CP_100 D-2), never values taken from the code under test. An
// EV_MESSAGE_BOX subscriber records each message box's text in order. inventory_sandbox reads
// SJPORT_GAME_DIR's ITMLOOK.BTN and DEFAULT.PIM and skips without it; inventory_trace exists only
// under SJPORT_TRACE. Every case asserts the hand-off store empty first and clears it last.
//
// Built a second time with SHARED_INVENTORY_EXITS as test_shared_inventory_exits, whose
// inventory_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake and
// matches its stderr. main refuses to run without SDL's dummy video driver, which keeps every
// fatal's box on stderr.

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
// The plan's event steps: 100 ms apart, far more than a pass of the screen or a box takes, so each
// scripted event comes one step after the box that reads it opened (CP_100 R-2).
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

enum { W = 320, H = 200, SCREEN = W * H, N_UPDATE = 50, SLOTS = 16, CREW = 10 };

// The plan's place and colour of the screen, and the member whose items it shows.
enum { X0 = 90, Y0 = 40, COLOR = 0x2C, OWN = 2 };

// Set-1 make codes of the keys the cases type.
enum {
    K_ESC = 0x01,
    K_1 = 0x02,
    K_2 = 0x03,
    K_5 = 0x06,
    K_0 = 0x0B,
    K_MINUS = 0x0C,
    K_Q = 0x10,
    K_R = 0x13,
    K_T = 0x14,
    K_Y = 0x15,
    K_O = 0x18,
    K_P = 0x19,
    K_ENTER = 0x1C,
    K_A = 0x1E,
    K_S = 0x1F,
    K_D = 0x20,
    K_G = 0x22,
    K_J = 0x24,
    K_Z = 0x2C,
    K_X = 0x2D,
    K_C = 0x2E,
    K_N = 0x31,
    K_HOME = 0x47,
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

// ITMLOOK.BTN written field by field (tests/gui/test_btn.c's way): the game's eight controls
// (SJ_decomp tools/fmt/btn.py of the sandbox's file), a variant with three more buttons, one with
// a slider control after them, or an empty file.
typedef enum { BTN_GAME, BTN_VARIANT, BTN_SLIDER, BTN_EMPTY } BtnKind;

static uint8_t fb[2048];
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

// A GADGET: id, type, place, 28 x 14, colour 23, flags 0Bh, state, two far pointers.
static void b_gadget(uint16_t id, uint16_t type, uint16_t x, uint16_t y, uint16_t state)
{
    b16(id);
    b16(type);
    b16(x);
    b16(y);
    b16(28);
    b16(14);
    b16(23);
    b16(0x0B);
    b16(state);
    b32(0x2A8B0004u);
    b32(0x2A900006u);
}

// A type-1 control: its GADGET, the 36-byte record (navigation, hotkey, group 1000, colours 1 and
// 15, font 1) and the label.
static void b_button(uint16_t id, uint16_t x, uint16_t y, uint16_t state, const uint16_t nav[4],
                     uint16_t hotkey, const char *label)
{
    b_gadget(id, 1, x, y, state);
    for (int i = 0; i < 4; i++) {
        b16(nav[i]);
    }
    b16(hotkey);
    b16(1000);
    b32(0x2A8F0004u);
    b16(1);
    b16(0);
    b16(15);
    b16(0);
    b16(1);
    b16(0);
    b16(0);
    b16(0);
    b32(0);
    size_t n = strlen(label);
    b16((uint16_t)n);
    memcpy(fb + fb_n, label, n);
    fb_n += n;
}

typedef struct BtnRow {
    uint16_t id, x, y, state, nav[4], hotkey;
    const char *label;
} BtnRow;

static const BtnRow GAME_BUTTONS[8] = {{20, 6, 84, 7, {24, 24, 23, 21}, 'R', "^READY"},
                                       {21, 39, 84, 5, {25, 25, 20, 22}, 'P', "^POOL"},
                                       {22, 72, 84, 5, {26, 26, 21, 23}, 'D', "^DROP"},
                                       {23, 105, 84, 5, {27, 27, 22, 20}, 'T', "^TRADE"},
                                       {24, 6, 102, 5, {20, 20, 27, 25}, 'J', "^JOIN"},
                                       {25, 39, 102, 5, {21, 21, 24, 26}, 'S', "^SPLIT"},
                                       {26, 72, 102, 5, {22, 22, 25, 27}, 'G', "^GIVE"},
                                       {27, 105, 102, 5, {23, 23, 26, 24}, 'X', "E^XIT"}};

static const BtnRow VARIANT_BUTTONS[3] = {{0x13, 6, 120, 5, {0, 0, 0, 0}, 'Y', "^YY"},
                                          {0x1C, 39, 120, 5, {0, 0, 0, 0}, 'Z', "^ZZ"},
                                          {0x3EB, 72, 120, 5, {0, 0, 0, 0}, 'Q', "^QQ"}};

static bool btn_file(BtnKind kind)
{
    fb_n = 0;
    if (kind != BTN_EMPTY) {
        for (size_t i = 0; i < COUNT(GAME_BUTTONS); i++) {
            const BtnRow *b = &GAME_BUTTONS[i];
            b_button(b->id, b->x, b->y, b->state, b->nav, b->hotkey, b->label);
        }
    }
    if (kind == BTN_VARIANT || kind == BTN_SLIDER) {
        for (size_t i = 0; i < COUNT(VARIANT_BUTTONS); i++) {
            const BtnRow *b = &VARIANT_BUTTONS[i];
            b_button(b->id, b->x, b->y, b->state, b->nav, b->hotkey, b->label);
        }
    }
    if (kind == BTN_SLIDER) {
        b_gadget(0x3EC, 2, 120, 20, 5);
        b16(0);
        b16(56);
        b16(0);
        b16(10);
        b32(0);
    }
    return put(fx.game, "ITMLOOK.BTN", fb, fb_n) && content_set_installation(fx.game);
}

// The members' items in DEFAULT.PIM: member m's slot s holds id 100 + 16m + s named "M<m>S<s>";
// member 4's slot 15 is empty, member 5 is full, the others hold slots 0-7.
static bool pim_filled(int m, int s) { return m == 5 || (m == 4 ? s < 15 : s < 8); }

static void pim_item(int m, int s, ITEM *it)
{
    memset(it, 0, sizeof *it);
    if (pim_filled(m, s)) {
        it->id = (int16_t)(100 + 16 * m + s);
        it->type = 1;
        it->quantity = 1;
        snprintf(it->name, sizeof it->name, "M%dS%d", m, s);
        snprintf(it->generic_name, sizeof it->generic_name, "M%dS%d", m, s);
    }
}

static uint8_t pim_bytes[CREW * SLOTS * ITEM_SIZE];

static bool pim_file(void)
{
    for (int m = 0; m < CREW; m++) {
        for (int s = 0; s < SLOTS; s++) {
            ITEM it;
            pim_item(m, s, &it);
            world_item_write(&it, pim_bytes + (size_t)(m * SLOTS + s) * ITEM_SIZE);
        }
    }
    return put(fx.current, "DEFAULT.PIM", pim_bytes, sizeof pim_bytes);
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
    return msh_file("GUIUP.MSH", 3, 2, 0x61) && msh_file("GUIDOWN.MSH", 3, 2, 0x71) && pim_file() &&
           btn_file(BTN_GAME);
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

// tiny, normal (the list's: 6 px, rows 8 apart), large; the caller's font (the title's).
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
#ifndef SHARED_INVENTORY_EXITS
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

// The screen of D-6: REF, then the target (current), the GUI colours 11h, 22h, 33h, a present
// mouse hidden once.
static void screen(void)
{
    fonts_once();
#ifndef SHARED_INVENTORY_EXITS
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
    size_t live;
    int16_t bounds[4]; // [DR-1.0.1 #138] the dispatcher's bounds x1, y1, x2, y2
    uint8_t tgt[SCREEN];
} Snap;

static Snap snaps[4];

static void snap_take(Snap *s)
{
    s->taken = true;
    memcpy(s->tgt, g_drawbuf_current->bits, SCREEN);
    s->save_null = g_save_buffer == NULL;
    s->passthrough = kbd_set_passthrough(-1);
    s->gui_state = g_gui_state;
    s->active = g_gui_active;
    s->live = mem_test_live();
    // [DR-1.0.1 #138]
    s->bounds[0] = g_gui_bounds_x1;
    s->bounds[1] = g_gui_bounds_y1;
    s->bounds[2] = g_gui_bounds_x2;
    s->bounds[3] = g_gui_bounds_y2;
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

// The picker's choice of member m at steps k + 1 ... (Down m times, then Enter); the next step.
static int pick(int k, int m)
{
    for (int i = 0; i < m; i++) {
        arrow(STEP(k + 1 + i), K_DOWN);
    }
    key(STEP(k + 1 + m), K_ENTER);
    return k + 2 + m;
}

// The crew of D-6: ids 1-10, names "OFFICER 0"-"OFFICER 9", golds 100, 200, ... 1000.
static void crew_fill(void)
{
    memset(&g_party, 0, sizeof g_party);
    for (int i = 0; i < CREW; i++) {
        g_party.crew[i].id = (int16_t)(i + 1);
        snprintf(g_party.crew[i].name, sizeof g_party.crew[i].name, "OFFICER %d", i);
        g_party.crew[i].gold = 100 * (i + 1);
    }
}

static CHARACTER *ch;
static ITEM inv[SLOTS];

// Slot s: an item of type 1 with id, flags, quantity and names; the member's item id too.
static void item(int s, int16_t id, uint16_t flags, int8_t q, const char *name, const char *generic)
{
    ITEM *it = &inv[s];
    memset(it, 0, sizeof *it);
    it->id = id;
    it->type = 1;
    it->flags = flags;
    it->quantity = q;
    snprintf(it->name, sizeof it->name, "%s", name);
    snprintf(it->generic_name, sizeof it->generic_name, "%s", generic);
    ch->item_ids[s] = id;
}

// A screen case: the screen, the crew, no items, ch the crew's index 2, the observer at time 0.
static void inv_case(void)
{
    screen();
    crew_fill();
    memset(inv, 0, sizeof inv);
    ch = &g_party.crew[OWN];
    acts_n = 0;
    for (size_t i = 0; i < COUNT(snaps); i++) {
        snaps[i].taken = false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

static void run_at(int16_t y, uint8_t flags)
{
    inventory_screen(ch, ch->name, flags, X0, y, COLOR, inv);
}

static void run(uint8_t flags) { run_at(Y0, flags); }

#ifdef SHARED_INVENTORY_EXITS

// ---------------------------------------------------------------------------- the exits build

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the call returned, 98 a fixture failure.

// The n-th allocation from the action's time fails.
static void arm(uint64_t at, int n) { act_new(at, A_ARM)->n = n; }

static void exit_run(void)
{
    run(0);
    exit(99);
}

#define EXIT_CASE(leaf)                                                                            \
    do {                                                                                           \
        ASSERT_TRUE(setup(leaf));                                                                  \
        inv_case();                                                                                \
    } while (0)

// X-1, X-2: the first row's block; the third of three.
UTEST(inventory_exit, X_1_first_row_alloc)
{
    EXIT_CASE("x1");
    item(0, 5, 0, 1, "A", "A");
    mem_test_fail_alloc(1);
    exit_run();
}

UTEST(inventory_exit, X_2_third_row_alloc)
{
    EXIT_CASE("x2");
    item(0, 5, 0, 1, "A", "A");
    item(4, 6, 0, 1, "B", "B");
    item(15, 7, 0, 1, "C", "C");
    mem_test_fail_alloc(3);
    exit_run();
}

// X-3: GIVE's block of the member's items, armed at the picker's Enter.
UTEST(inventory_exit, X_3_give_block)
{
    EXIT_CASE("x3");
    item(0, 5, 0, 1, "A", "A");
    key(STEP(1), K_G);
    arrow(STEP(2), K_DOWN);
    arm(STEP(3), 1);
    key(STEP(3), K_ENTER);
    exit_run();
}

// X-4: SPLIT's new row block (AD-9 (j)).
UTEST(inventory_exit, X_4_split_block)
{
    EXIT_CASE("x4");
    item(0, 5, 0, 4, "A", "A");
    arm(STEP(1), 1);
    key(STEP(1), K_S);
    exit_run();
}

// X-5: the emptied list's block, armed at "No Items Left."'s Enter (AD-9 (j)).
UTEST(inventory_exit, X_5_emptied_block)
{
    EXIT_CASE("x5");
    item(3, 5, 0, 1, "A", "A");
    key(STEP(1), K_D);
    key(STEP(2), K_ENTER);
    arm(STEP(3), 1);
    key(STEP(3), K_ENTER);
    exit_run();
}

// X-6, X-7: a name field of 31 bytes without a NUL, generic and identified (AD-9 (j)).
UTEST(inventory_exit, X_6_generic_without_nul)
{
    EXIT_CASE("x6");
    item(0, 5, 0, 1, "A", "A");
    memset(inv[0].generic_name, 'G', sizeof inv[0].generic_name);
    exit_run();
}

UTEST(inventory_exit, X_7_identified_without_nul)
{
    EXIT_CASE("x7");
    item(0, 5, 1, 1, "A", "A");
    memset(inv[0].name, 'N', sizeof inv[0].name);
    exit_run();
}

// X-8: DROP's copy of a 32-character text, "<28 characters>x100" (AD-9 (j)).
UTEST(inventory_exit, X_8_drop_32_chars)
{
    EXIT_CASE("x8");
    item(0, 5, 0, 100, "ABCDEFGHIJKLMNOPQRSTUVWXYZ01", "ABCDEFGHIJKLMNOPQRSTUVWXYZ01");
    key(STEP(1), K_D);
    exit_run();
}

// X-9: GIVE to a full member whose name has 26 bytes without a NUL (AD-9 (j)).
UTEST(inventory_exit, X_9_full_member_name)
{
    EXIT_CASE("x9");
    item(0, 5, 0, 1, "A", "A");
    memset(g_party.crew[5].name, 'Z', sizeof g_party.crew[5].name);
    key(STEP(1), K_G);
    pick(1, 5);
    exit_run();
}

// X-10, X-11: ITMLOOK.BTN empty (a bare GADGET), and with a slider control (AD-9 (j)).
UTEST(inventory_exit, X_10_btn_empty)
{
    EXIT_CASE("x10");
    ASSERT_TRUE(btn_file(BTN_EMPTY));
    item(0, 5, 0, 1, "A", "A");
    exit_run();
}

UTEST(inventory_exit, X_11_btn_slider)
{
    EXIT_CASE("x11");
    ASSERT_TRUE(btn_file(BTN_SLIDER));
    item(0, 5, 0, 1, "A", "A");
    exit_run();
}

// X-12: item_can_ready of a type 11h with a readied 11h: its name is past the 17 (AD-9 (j)).
UTEST(inventory_exit, X_12_type_17)
{
    EXIT_CASE("x12");
    item(0, 5, 0, 1, "A", "A");
    item(1, 6, 0x40, 1, "B", "B");
    inv[0].type = 0x11;
    inv[1].type = 0x11;
    (void)item_can_ready(ch, 0, inv, COLOR);
    exit(99);
}

// X-13: GIVE with no DEFAULT.PIM: crew_items_read's error_exit(285h).
UTEST(inventory_exit, X_13_no_pim)
{
    EXIT_CASE("x13");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", fx.current);
    ASSERT_TRUE(host_remove_tree(path));
    item(0, 5, 0, 1, "A", "A");
    key(STEP(1), K_G);
    pick(1, 4);
    exit_run();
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
        msgs_n = 0;                                                                                \
    } while (0)
#define CASE_END() EXPECT_TRUE(handoff_clear())

#define INV_CASE(leaf)                                                                             \
    do {                                                                                           \
        CASE_BEGIN(leaf);                                                                          \
        inv_case();                                                                                \
    } while (0)

// ---------------------------------------------------------------------------- the message boxes

#define MSGS_MAX 16
static char msgs[MSGS_MAX][128];
static int msgs_n;

// [DR-1.0.1 #288] The last box's OK button, the bounds its open's reset leaves at the event
// (gui_box_open): (144, 100) for a box moved by (0, 0).
static int16_t msg_ok_x, msg_ok_y;

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX && msgs_n < MSGS_MAX) {
        snprintf(msgs[msgs_n++], sizeof msgs[0], "%s", ev->text != NULL ? ev->text : "(null)");
        msg_ok_x = g_gui_bounds_x1;
        msg_ok_y = g_gui_bounds_y1;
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

// The digits and signs the cases type, one step apart from step k; the next step.
static int type_text(int k, const char *s)
{
    for (; *s != '\0'; s++, k++) {
        uint8_t scan = 0;
        if (*s >= '1' && *s <= '9') {
            scan = (uint8_t)(K_1 + (*s - '1'));
        } else if (*s == '0') {
            scan = K_0;
        } else if (*s == '-') {
            scan = K_MINUS;
        } else if (*s == 'A') {
            scan = K_A;
        }
        key(STEP(k), scan);
    }
    return k;
}

// ----------------------------------------------------------------------------------------- REF

// What REF draws: the screen at (x, y) with title "OFFICER 2" in COLOR, the disabled buttons of
// flags, the list's rows, marks, current and top, the knob (from gui_slider_scale_init unless
// given), the gold, the gold redrawn after POOL or TRADE, and the band's redraws in the list's
// font, in order.
typedef struct InvRef {
    int16_t x, y;
    uint8_t flags;
    int16_t count, current, top;
    const char *rows[SLOTS];
    int16_t marks[SLOTS];
    bool knob;
    int16_t knob_start, knob_end;
    const char *gold, *gold_after;
    const char *bands[3];
} InvRef;

static InvRef ref_new(void)
{
    InvRef r;
    memset(&r, 0, sizeof r);
    r.x = X0;
    r.y = Y0;
    r.gold = "300";
    return r;
}

// REF's script of the screen (0x3d2c0-0x3d61d), then the later redraws the case expects.
static void ref_draw(const InvRef *r)
{
    for (int i = 0; i < SCREEN; i++) {
        ref->bits[i] = pat(i % W, i / W);
    }
    drawbuf_select(ref);
    FONT *keep = g_font;
    g_font = f_caller;
    int16_t x = r->x;
    int16_t y = r->y;
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = (int16_t)(x + 2);
    panel.y = (int16_t)(y + 2);
    panel.w = 135;
    panel.h = 116;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
    GADGET *buttons = btn_load("itmlook");
    for (GADGET *g = buttons; g != NULL; g = g->next) {
        ((GUI_BUTTON *)g->data)->color = COLOR;
        g->x = (int16_t)(g->x + x);
        g->y = (int16_t)(g->y + y);
    }
    gui_draw_title(132, x, (int16_t)(y + 4), "OFFICER 2");
    GUI_SLIDER sr;
    memset(&sr, 0, sizeof sr);
    sr.max = 56;
    GUI_SCALE sc;
    memset(&sc, 0, sizeof sc);
    sc.page = 7;
    gui_slider_scale_init(&sc, r->count, &sr);
    if (r->knob) {
        sr.knob_start = r->knob_start;
        sr.knob_end = r->knob_end;
    }
    GADGET slider;
    memset(&slider, 0, sizeof slider);
    slider.id = 0x3EA;
    slider.type = 2;
    slider.x = (int16_t)(x + 118);
    slider.y = (int16_t)(y + 14);
    slider.w = 15;
    slider.h = 57;
    slider.color = 0x24;
    slider.flags = 5;
    slider.data = &sr;
    static char rows[SLOTS][40];
    char *items[SLOTS];
    int16_t marks[SLOTS];
    for (int i = 0; i < SLOTS; i++) {
        snprintf(rows[i], sizeof rows[i], "%s", r->rows[i] != NULL ? r->rows[i] : "");
        items[i] = rows[i];
        marks[i] = r->marks[i];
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
    lr.count = r->count;
    lr.top = r->top;
    lr.current = r->current;
    lr.font = 1;
    lr.marks = marks;
    lr.items = items;
    GADGET list;
    memset(&list, 0, sizeof list);
    list.id = 0x3E9;
    list.type = 4;
    list.x = (int16_t)(x + 6);
    list.y = (int16_t)(y + 14);
    list.w = 108;
    list.h = 57;
    list.state = 1;
    list.color = 0x22;
    list.data = &lr;
    list.next = &slider;
    slider.next = buttons;
    gui_draw_controls(&list);
    if ((r->flags & 0x04) != 0) {
        static const int16_t ids[6] = {0x14, 0x15, 0x17, 0x18, 0x19, 0x1A};
        for (size_t i = 0; i < COUNT(ids); i++) {
            gui_button_disable(buttons, ids[i]);
        }
    }
    if ((r->flags & 0x10) != 0) {
        static const int16_t ids[5] = {0x15, 0x17, 0x18, 0x19, 0x1A};
        for (size_t i = 0; i < COUNT(ids); i++) {
            gui_button_disable(buttons, ids[i]);
        }
    }
    text_draw_shadowed((int16_t)(x + 9), (int16_t)(y + 76), COLOR, "GOLD PIECES:");
    text_draw_shadowed((int16_t)(x + 69), (int16_t)(y + 76), 15, r->gold);
    if (r->gold_after != NULL) {
        RECT g = {(int16_t)(x + 67), (int16_t)(y + 72), (int16_t)(x + 130), (int16_t)(y + 81)};
        gfx_set_color(0x22);
        gfx_fill_rect(&g);
        text_draw_shadowed((int16_t)(x + 69), (int16_t)(y + 76), 15, r->gold_after);
    }
    for (size_t i = 0; i < COUNT(r->bands) && r->bands[i] != NULL; i++) {
        RECT b = {(int16_t)(x + 4), (int16_t)(y + 2), (int16_t)(x + 130), (int16_t)(y + 9)};
        gfx_set_color(0x22);
        gfx_fill_rect(&b);
        gui_draw_title(132, x, (int16_t)(y + 4), r->bands[i]);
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

// The list with its frame, the gold's line and the title band of the screen at (X0, y).
static bool same_list(const uint8_t *bits, int y)
{
    return same_in(bits, X0 + 5, y + 13, X0 + 114, y + 71);
}
static bool same_gold(const uint8_t *bits)
{
    return same_in(bits, X0 + 9, Y0 + 70, X0 + 132, Y0 + 84);
}
static bool same_band(const uint8_t *bits) { return same_in(bits, X0, Y0, X0 + 134, Y0 + 12); }

// --------------------------------------------------------------------------- item_can_ready

static CHARACTER icr_ch;
static ITEM icr_items[SLOTS];

// A fighter (class 4), alignment 09h, human, nothing carried.
static void icr_reset(void)
{
    memset(&icr_ch, 0, sizeof icr_ch);
    memset(icr_items, 0, sizeof icr_items);
    icr_ch.id = 1;
    icr_ch.class_bits = 0x04;
    icr_ch.alignment = 0x09;
}

static ITEM *icr_item(int s, int16_t id, uint8_t type, uint16_t flags, uint8_t traits)
{
    ITEM *it = &icr_items[s];
    memset(it, 0, sizeof *it);
    it->id = id;
    it->type = type;
    it->flags = flags;
    it->traits = traits;
    return it;
}

// item_can_ready on index 0 with an Enter for each of `boxes` boxes, one step apart from now.
static int16_t icr_run(int boxes)
{
    msgs_n = 0;
    uint64_t now = host_time_ns();
    for (int k = 1; k <= boxes; k++) {
        key(now + STEP(k), K_ENTER);
    }
    return item_can_ready(&icr_ch, 0, icr_items, COLOR);
}

static void icr_case(void)
{
    screen();
    icr_reset();
    acts_n = 0;
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

#define ICR_CASE(leaf)                                                                             \
    do {                                                                                           \
        CASE_BEGIN(leaf);                                                                          \
        icr_case();                                                                                \
    } while (0)

static const char WRONG_ALIGNMENT[] = "YOU ARE THE WRONG ALIGNMENT.";
static const char WRONG_CLASS[] = "YOU ARE THE WRONG CLASS.";
static const char WRONG_RACE[] = "YOU ARE THE WRONG RACE.";
static const char TWO_HANDED_SHIELD[] = "WEAPON IS TWO HANDED, MAY NOT READY SHIELD.";
static const char SHIELD_PUT_AWAY[] = "MAY NOT READY TWO HANDED WEAPON UNLESS SHIELD IS PUT AWAY.";

// ICR-1: FURNITURE (0Dh) is refused without a box; 0Ch and 0Eh pass.
UTEST(inventory, ICR_1_furniture)
{
    ICR_CASE("icr1");
    subscribe_once();
    icr_item(0, 5, 0x0D, 0, 0);
    EXPECT_EQ(0, N(icr_run(0)));
    EXPECT_TRUE(no_msg());
    icr_item(0, 5, 0x0C, 0, 0);
    EXPECT_EQ(1, N(icr_run(0)));
    icr_item(0, 5, 0x0E, 0, 0);
    EXPECT_EQ(1, N(icr_run(0)));
    EXPECT_TRUE(no_msg());
    CASE_END();
}

// ICR-2: the alignment mask must lie wholly in the alignment; a failure also shows WRONG CLASS,
// with a class mask of 0 and with a fighter's passing mask 1.
UTEST(inventory, ICR_2_alignment)
{
    ICR_CASE("icr2");
    subscribe_once();
    ITEM *it = icr_item(0, 5, 1, 0, 0);
    EXPECT_EQ(1, N(icr_run(0)));
    it->alignment_mask = 0x11;
    static const uint8_t pass[2] = {0x11, 0x13};
    for (size_t i = 0; i < COUNT(pass); i++) {
        icr_ch.alignment = pass[i];
        EXPECT_EQ(1, N(icr_run(0)));
        EXPECT_TRUE(no_msg());
    }
    const char *both[2] = {WRONG_ALIGNMENT, WRONG_CLASS};
    icr_ch.alignment = 0x10;
    EXPECT_EQ(0, N(icr_run(2)));
    EXPECT_TRUE(msgs_are(both, 2));
    it->class_mask = 1;
    EXPECT_EQ(0, N(icr_run(2)));
    EXPECT_TRUE(msgs_are(both, 2));
    CASE_END();
}

// ICR-3: each class tests its bit (4, 8, 10h bit 0; 1, 2 bit 2; 20h bit 1; 40h bit 3); other
// class values pass.
UTEST(inventory, ICR_3_class)
{
    ICR_CASE("icr3");
    subscribe_once();
    ITEM *it = icr_item(0, 5, 1, 0, 0);
    EXPECT_EQ(1, N(icr_run(0)));
    static const struct {
        uint8_t cls;
        uint16_t bit;
    } classes[7] = {{0x01, 4}, {0x02, 4}, {0x04, 1}, {0x08, 1}, {0x10, 1}, {0x20, 2}, {0x40, 8}};
    for (size_t i = 0; i < COUNT(classes); i++) {
        icr_ch.class_bits = classes[i].cls;
        it->class_mask = classes[i].bit;
        EXPECT_EQ(1, N(icr_run(0)));
        EXPECT_TRUE(no_msg());
        it->class_mask = (uint16_t)(0x0F & ~classes[i].bit);
        EXPECT_EQ(0, N(icr_run(1)));
        EXPECT_TRUE(one_msg(WRONG_CLASS));
    }
    static const uint8_t others[4] = {0x00, 0x03, 0x09, 0x80};
    it->class_mask = 1;
    for (size_t i = 0; i < COUNT(others); i++) {
        icr_ch.class_bits = others[i];
        EXPECT_EQ(1, N(icr_run(0)));
        EXPECT_TRUE(no_msg());
    }
    CASE_END();
}

// ICR-4: only race 6 is checked: refused when the whole mask is in its creature bits.
UTEST(inventory, ICR_4_race)
{
    ICR_CASE("icr4");
    subscribe_once();
    ITEM *it = icr_item(0, 5, 1, 0, 0);
    icr_ch.race = 6;
    icr_ch.creature_bits = 0xFFFF;
    EXPECT_EQ(1, N(icr_run(0)));
    it->race_mask = 0x0005;
    icr_ch.creature_bits = 0x0007;
    EXPECT_EQ(0, N(icr_run(1)));
    EXPECT_TRUE(one_msg(WRONG_RACE));
    icr_ch.creature_bits = 0x0004;
    EXPECT_EQ(1, N(icr_run(0)));
    static const uint16_t masks[2] = {0x1F, 0x20};
    for (uint8_t race = 0; race <= 5; race++) {
        icr_ch.race = race;
        icr_ch.creature_bits = 0xFFFF;
        for (size_t i = 0; i < COUNT(masks); i++) {
            it->race_mask = masks[i];
            EXPECT_EQ(1, N(icr_run(0)));
        }
    }
    icr_ch.race = 7;
    EXPECT_EQ(1, N(icr_run(0)));
    EXPECT_TRUE(no_msg());
    CASE_END();
}

// ICR-5: one readied item per type, two RINGs; the name from the type's text.
UTEST(inventory, ICR_5_count)
{
    ICR_CASE("icr5");
    subscribe_once();
    icr_item(0, 5, 0x0A, 0, 0);
    ITEM *other = icr_item(15, 6, 0x0A, 0x40, 0);
    EXPECT_EQ(0, N(icr_run(1)));
    EXPECT_TRUE(one_msg("MAY NOT READY ANOTHER WEAPON."));
    other->id = 0;
    EXPECT_EQ(1, N(icr_run(0)));
    other->id = 6;
    other->flags = 0;
    EXPECT_EQ(1, N(icr_run(0)));
    other->flags = 0x40;
    other->type = 0x09;
    EXPECT_EQ(1, N(icr_run(0)));
    EXPECT_TRUE(no_msg());
    icr_reset();
    icr_item(0, 5, 0x07, 0, 0);
    icr_item(3, 6, 0x07, 0x40, 0);
    EXPECT_EQ(1, N(icr_run(0)));
    icr_item(15, 7, 0x07, 0x40, 0);
    EXPECT_EQ(0, N(icr_run(1)));
    EXPECT_TRUE(one_msg("MAY NOT READY ANOTHER RING."));
    icr_reset();
    icr_item(0, 5, 0x10, 0, 0);
    icr_item(15, 6, 0x10, 0x40, 0);
    EXPECT_EQ(0, N(icr_run(1)));
    EXPECT_TRUE(one_msg("MAY NOT READY ANOTHER WAND / ROD."));
    icr_reset();
    icr_item(0, 5, 0x00, 0, 0);
    icr_item(15, 6, 0x00, 0x40, 0);
    EXPECT_EQ(0, N(icr_run(1)));
    EXPECT_TRUE(one_msg("MAY NOT READY ANOTHER NONE."));
    CASE_END();
}

// ICR-6: a SHIELD against the first readied WEAPON's two-handed bit.
UTEST(inventory, ICR_6_shield)
{
    ICR_CASE("icr6");
    subscribe_once();
    icr_item(0, 5, 0x0F, 0, 0);
    ITEM *w = icr_item(15, 6, 0x0A, 0x40, 0x40);
    EXPECT_EQ(0, N(icr_run(1)));
    EXPECT_TRUE(one_msg(TWO_HANDED_SHIELD));
    w->traits = 0xBF;
    EXPECT_EQ(1, N(icr_run(0)));
    w->traits = 0x40;
    w->flags = 0;
    EXPECT_EQ(1, N(icr_run(0)));
    w->flags = 0x40;
    w->id = 0;
    EXPECT_EQ(1, N(icr_run(0)));
    icr_item(2, 7, 0x0A, 0x40, 0x00);
    icr_item(5, 8, 0x0A, 0x40, 0x40);
    EXPECT_EQ(1, N(icr_run(0))); // only the first readied weapon is looked at
    EXPECT_TRUE(no_msg());
    CASE_END();
}

// ICR-7: a two-handed WEAPON against any readied SHIELD.
UTEST(inventory, ICR_7_two_handed)
{
    ICR_CASE("icr7");
    subscribe_once();
    ITEM *it = icr_item(0, 5, 0x0A, 0, 0x40);
    ITEM *s = icr_item(15, 6, 0x0F, 0x40, 0);
    EXPECT_EQ(0, N(icr_run(1)));
    EXPECT_TRUE(one_msg(SHIELD_PUT_AWAY));
    s->flags = 0;
    EXPECT_EQ(1, N(icr_run(0)));
    s->flags = 0x40;
    s->id = 0;
    EXPECT_EQ(1, N(icr_run(0)));
    s->id = 6;
    it->traits = 0xBF;
    EXPECT_EQ(1, N(icr_run(0)));
    EXPECT_TRUE(no_msg());
    CASE_END();
}

// ICR-8: a two-handed WEAPON failing the count shows only the count's box.
UTEST(inventory, ICR_8_first_refusal)
{
    ICR_CASE("icr8");
    subscribe_once();
    icr_item(0, 5, 0x0A, 0, 0x40);
    icr_item(1, 6, 0x0A, 0x40, 0);
    icr_item(15, 7, 0x0F, 0x40, 0);
    EXPECT_EQ(0, N(icr_run(1)));
    EXPECT_TRUE(one_msg("MAY NOT READY ANOTHER WEAPON."));
    EXPECT_STREQ("MAY NOT READY ANOTHER WEAPON.", g_sprintf_buf);
    CASE_END();
}

// [DR-1.0.1 #138] item_can_ready on index with an Enter one step from now (for a box a fault would
// show; unread when none shows), on the 16 slots at items.
static int16_t icr_run_on(ITEM *items, int16_t index)
{
    msgs_n = 0;
    key(host_time_ns() + STEP(1), K_ENTER);
    return item_can_ready(&icr_ch, index, items, COLOR);
}

// [DR-1.0.1 #138] ICR-9: the two walks start at slot 0 and read no slot before it (the audit's
// CONST-ba318c1c, -04853099, -d123d4a9). (a) A readied WEAPON just before the 16 slots does not
// count; (b) a SHIELD at index 1 against a readied two-handed WEAPON in slot 0 is refused; (c) a
// readied two-handed WEAPON just before the slots does not refuse a SHIELD.
UTEST(inventory, ICR_9_first_slot)
{
    static ITEM wide[SLOTS + 1];
    for (int c = 0; c < 3; c++) {
        ICR_CASE(c == 0 ? "icr9a" : c == 1 ? "icr9b" : "icr9c");
        subscribe_once();
        memset(wide, 0, sizeof wide);
        ITEM *before = &wide[0];
        before->id = 9;
        before->type = 0x0A;
        before->flags = 0x40;
        before->traits = 0x40;
        if (c == 0) {
            ITEM *it = &wide[1];
            it->id = 5;
            it->type = 0x0A;
            EXPECT_EQ(1, N(icr_run_on(&wide[1], 0)));
            EXPECT_TRUE(no_msg());
        } else if (c == 1) {
            icr_item(0, 6, 0x0A, 0x40, 0x40);
            icr_item(1, 5, 0x0F, 0, 0);
            EXPECT_EQ(0, N(icr_run_on(icr_items, 1)));
            EXPECT_TRUE(one_msg(TWO_HANDED_SHIELD));
        } else {
            ITEM *it = &wide[1];
            it->id = 5;
            it->type = 0x0F;
            EXPECT_EQ(1, N(icr_run_on(&wide[1], 0)));
            EXPECT_TRUE(no_msg());
        }
        CASE_END();
    }
}

// [DR-1.0.1 #138] ICR-10: the refusals' boxes are centred, unmoved: during WRONG RACE and MAY NOT
// READY ANOTHER the dispatcher's bounds are the box's OK button at (144, 100), C3 gui_box_open's
// (159 - half + dx) + half - 0Fh and (99 - 16h + dy) + 17h for dx = dy = 0 (the audit's
// CONST-05abd359, -700a9523).
UTEST(inventory, ICR_10_boxes_centred)
{
    for (int c = 0; c < 2; c++) {
        ICR_CASE(c == 0 ? "icr10a" : "icr10b");
        subscribe_once();
        if (c == 0) {
            ITEM *it = icr_item(0, 5, 1, 0, 0);
            it->race_mask = 0x0005;
            icr_ch.race = 6;
            icr_ch.creature_bits = 0x0007;
        } else {
            icr_item(0, 5, 0x0A, 0, 0);
            icr_item(15, 6, 0x0A, 0x40, 0);
        }
        snap(host_time_ns() + STEP(1) / 2, 0);
        EXPECT_EQ(0, N(icr_run(1)));
        EXPECT_TRUE(one_msg(c == 0 ? WRONG_RACE : "MAY NOT READY ANOTHER WEAPON."));
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_EQ(144, N(snaps[0].bounds[0]));
        EXPECT_EQ(100, N(snaps[0].bounds[1]));
        CASE_END();
    }
}

// ------------------------------------------------------------------------------ the screen

// INV-1's three items: a readied SWORD, a stack of 5 ARROWS, an identified RING +1.
static void three_items(void)
{
    item(0, 5, 0x40, 1, "LONG SWORD +1", "SWORD");
    item(1, 6, 0x00, 5, "ARROWS +1", "ARROWS  ");
    item(2, 7, 0x01, 1, "RING +1", "RING");
}

static InvRef three_ref(void)
{
    InvRef r = ref_new();
    r.count = 3;
    r.rows[0] = "SWORD";
    r.rows[1] = "ARROWSx5";
    r.rows[2] = "RING +1";
    r.marks[0] = 1;
    return r;
}

// INV-1: the layout, the pass-through 7 while open and 0 after, the blocks balanced, the
// dispatcher reset with NULL at the exit, the normal font left set.
UTEST(inventory, INV_1_layout)
{
    INV_CASE("inv1");
    subscribe_once();
    three_items();
    size_t live = mem_test_live();
    GADGET *chain = btn_load("itmlook");
    size_t chain_blocks = mem_test_live() - live;
    gui_controls_free(chain);
    ASSERT_EQ(N(live), N(mem_test_live()));
    snap(15 * MS, 0);
    key(STEP(1), K_X);
    run(0);
    ASSERT_TRUE(snaps[0].taken);
    InvRef r = three_ref();
    ref_draw(&r);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_EQ(7, N(snaps[0].passthrough));
    EXPECT_EQ(N(live + 3 + chain_blocks), N(snaps[0].live)); // the three rows' blocks, the chain
    EXPECT_EQ(0, N(kbd_set_passthrough(-1)));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(0, N(g_gui_state));
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(-1, N(g_gui_default_id));
    EXPECT_EQ(0, N(g_gui_bounds_x1));
    EXPECT_EQ(500, N(g_gui_bounds_x2));
    EXPECT_TRUE(g_font == f_normal);
    EXPECT_EQ(1, N(g_mouse_hide_count));
    EXPECT_TRUE(no_msg());
    RECT want = {X0, Y0, X0 + 140, Y0 + 120};
    bool found = false;
    for (int i = 0; i < tgt->n_update; i++) {
        const RECT *u = &tgt->update[i].r;
        found =
            found || (u->x1 == want.x1 && u->y1 == want.y1 && u->x2 == want.x2 && u->y2 == want.y2);
    }
    EXPECT_TRUE(found); // the panel's rectangle marked
    CASE_END();
}

// INV-2: the rows: identified or generic, "%-s" untrimmed below 2, trimmed "%-sx%d" from 2, a
// 31-character text, slot 15 the last row, marked.
UTEST(inventory, INV_2_rows)
{
    INV_CASE("inv2");
    subscribe_once();
    item(1, 5, 0x00, 1, "DAGGER +2", "DAGGER  ");
    item(2, 6, 0x01, 2, "ARROWS  ", "ARROW");
    item(3, 7, 0x00, 127, "X", "BOLT");
    item(4, 8, 0x00, -1, "X", "BOLT ");
    item(5, 9, 0x00, 100, "X", "ABCDEFGHIJKLMNOPQRSTUVWXYZ0");
    item(15, 10, 0x40, 0, "X", "LAST");
    snap(15 * MS, 0);
    key(STEP(1), K_ESC);
    run(0);
    ASSERT_TRUE(snaps[0].taken);
    InvRef r = ref_new();
    r.count = 6;
    r.rows[0] = "DAGGER  ";
    r.rows[1] = "ARROWSx2";
    r.rows[2] = "BOLTx127";
    r.rows[3] = "BOLT ";
    r.rows[4] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0x100";
    r.rows[5] = "LAST";
    r.marks[5] = 1;
    ref_draw(&r);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    // A changed row is seen: the oracle can fail.
    r.rows[3] = "BOLT";
    ref_draw(&r);
    EXPECT_FALSE(same_list(snaps[0].tgt, Y0));
    CASE_END();
}

// INV-3: nothing carried: "No Items." in the colour, no panel, the pass-through left at 7, no
// block; then one item at slot 15 opens the panel.
UTEST(inventory, INV_3_no_items)
{
    INV_CASE("inv3a");
    subscribe_once();
    size_t live = mem_test_live();
    snap(15 * MS, 0);
    key(STEP(1), K_ENTER);
    run(0);
    EXPECT_TRUE(one_msg("No Items."));
    // [DR-1.0.1 #288] the box centred: its OK at (144, 100) (the audit's CONST-b05954db)
    EXPECT_EQ(N(144), N(msg_ok_x));
    EXPECT_EQ(N(100), N(msg_ok_y));
    EXPECT_EQ(7, N(kbd_set_passthrough(-1)));
    EXPECT_TRUE(is_p(tgt->bits));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(1, N(g_mouse_hide_count));
    ASSERT_TRUE(snaps[0].taken);
    static uint8_t first[SCREEN];
    memcpy(first, snaps[0].tgt, SCREEN);
    CASE_END();

    // The same box in colour 2Dh: every pixel that differs is the text's, 2Ch then 2Dh.
    INV_CASE("inv3b");
    snap(15 * MS, 0);
    key(STEP(1), K_ENTER);
    inventory_screen(ch, ch->name, 0, X0, Y0, COLOR + 1, inv);
    ASSERT_TRUE(snaps[0].taken);
    int differ = 0;
    bool text_only = true;
    for (int i = 0; i < SCREEN; i++) {
        if (first[i] != snaps[0].tgt[i]) {
            differ++;
            text_only = text_only && first[i] == COLOR && snaps[0].tgt[i] == COLOR + 1;
        }
    }
    EXPECT_TRUE(differ > 0);
    EXPECT_TRUE(text_only);
    CASE_END();

    INV_CASE("inv3c");
    item(15, 5, 0, 1, "X", "ONLY");
    snap(15 * MS, 0);
    key(STEP(1), K_ESC);
    run(0);
    ASSERT_TRUE(snaps[0].taken);
    InvRef r = ref_new();
    r.count = 1;
    r.rows[0] = "ONLY";
    ref_draw(&r);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_TRUE(no_msg());
    CASE_END();
}

// INV-4: the flags' disabled buttons; a disabled button's key changes nothing; D and X work.
UTEST(inventory, INV_4_flags)
{
    static const uint8_t flags[6] = {0x04, 0x10, 0x14, 0x0D, 0x08, 0x01};
    for (size_t f = 0; f < COUNT(flags); f++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "inv4_%02x", flags[f]);
        INV_CASE(leaf);
        subscribe_once();
        three_items();
        snap(STEP(2), 0); // after the disables' presents (up to 11 retraces)
        static const uint8_t keys[5] = {K_P, K_T, K_J, K_S, K_G};
        int k = 3;
        bool ready_off = (flags[f] & 0x04) != 0;
        bool rest_off = (flags[f] & 0x14) != 0;
        if (rest_off) {
            if (ready_off) {
                key(STEP(k++), K_R);
            }
            for (size_t i = 0; i < COUNT(keys); i++) {
                key(STEP(k++), keys[i]);
            }
            snap(STEP(k++), 1);
            key(STEP(k++), K_D);
            key(STEP(k++), K_ENTER);
        }
        key(STEP(k), K_X);
        int32_t golds[CREW];
        for (int i = 0; i < CREW; i++) {
            golds[i] = g_party.crew[i].gold;
        }
        run(flags[f]);
        ASSERT_TRUE(snaps[0].taken);
        InvRef r = three_ref();
        r.flags = flags[f];
        ref_draw(&r);
        EXPECT_TRUE(same_as_ref(snaps[0].tgt));
        if (rest_off) {
            ASSERT_TRUE(snaps[1].taken);
            EXPECT_TRUE(same_list(snaps[1].tgt, Y0)); // no row moved, split or joined
            EXPECT_TRUE(snaps[1].save_null);          // no picker opened (AD-8)
            EXPECT_EQ(0, N(inv[0].id));               // D dropped the current row
            EXPECT_EQ(6, N(inv[1].id));
            EXPECT_EQ(5, N(inv[1].quantity));
            EXPECT_EQ(0x40, N(inv[0].flags));
            EXPECT_EQ(7, N(inv[2].id));
            for (int i = 0; i < CREW; i++) {
                EXPECT_EQ(N(golds[i]), N(g_party.crew[i].gold));
            }
            EXPECT_TRUE(no_msg());
        }
        CASE_END();
    }

    // Bit 4 alone leaves READY: R readies the current row (row 1, after Down).
    INV_CASE("inv4_ready");
    subscribe_once();
    three_items();
    inv[1].type = 2; // not the readied SWORD's type
    arrow(STEP(1), K_DOWN);
    key(STEP(2), K_R);
    key(STEP(3), K_X);
    run(0x10);
    EXPECT_EQ(0x40, N(inv[1].flags));
    EXPECT_TRUE(no_msg());
    CASE_END();
}

// INV-5: READY an allowed armour (bit 6, mark, char_update_ac's AC), READY it again (cleared, no
// AC update), a refused item (WRONG CLASS, unmarked).
UTEST(inventory, INV_5_ready)
{
    INV_CASE("inv5");
    subscribe_once();
    item(0, 5, 0x00, 1, "X", "PLATE");
    inv[0].type = 0x09;
    inv[0].ac_base = 7;
    item(1, 6, 0x00, 1, "X", "STAFF");
    inv[1].class_mask = 0x02; // a mage's
    ch->class_bits = 0x04;
    ch->ac_bonus = 0;
    // The AC char_update_ac gives with the armour readied (shared.rules proves the rule).
    static CHARACTER want_ch;
    static ITEM want_items[SLOTS];
    want_ch = *ch;
    memcpy(want_items, inv, sizeof inv);
    want_items[0].flags = 0x40;
    char_update_ac(&want_ch, want_items);
    ASSERT_TRUE(want_ch.ac_bonus != 0);
    key(STEP(1), K_R);
    snap(STEP(2), 0);
    key(STEP(3), K_R);
    snap(STEP(4), 1);
    arrow(STEP(5), K_DOWN);
    key(STEP(6), K_R);
    key(STEP(7), K_ENTER);
    snap(STEP(8), 2);
    key(STEP(9), K_ESC);
    int8_t ac_after_first = 0;
    run(0);
    ac_after_first = want_ch.ac_bonus;
    EXPECT_EQ(0, N(inv[0].flags));
    EXPECT_EQ(N(ac_after_first), N(ch->ac_bonus)); // the unready left the AC
    EXPECT_EQ(0, N(inv[1].flags));
    EXPECT_TRUE(one_msg(WRONG_CLASS));
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(snaps[i].taken);
    }
    InvRef r = ref_new();
    r.count = 2;
    r.rows[0] = "PLATE";
    r.rows[1] = "STAFF";
    r.marks[0] = 1;
    ref_draw(&r);
    EXPECT_TRUE(same_list(snaps[0].tgt, Y0));
    r.marks[0] = 0;
    ref_draw(&r);
    EXPECT_TRUE(same_list(snaps[1].tgt, Y0));
    r.current = 1;
    r.knob = true;
    r.knob_start = 28;
    r.knob_end = 56;
    ref_draw(&r);
    EXPECT_TRUE(same_list(snaps[2].tgt, Y0));
    CASE_END();
}

// INV-6: POOL: every other member's gold to the chosen one (member 9 counted when choosing 0), the
// gold redrawn; ESC in the picker changes nothing; the sum wraps in 32 bits.
UTEST(inventory, INV_6_pool)
{
    static const int chosen[3] = {9, 0, 2};
    for (size_t c = 0; c < COUNT(chosen); c++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "inv6_%d", chosen[c]);
        INV_CASE(leaf);
        subscribe_once();
        three_items();
        for (int i = 0; i < CREW; i++) {
            g_party.crew[i].gold = 1 << i;
        }
        key(STEP(1), K_P);
        int k = pick(1, chosen[c]);
        snap(STEP(k), 0);
        key(STEP(k + 1), K_ESC);
        run(0);
        for (int i = 0; i < CREW; i++) {
            EXPECT_EQ(N(i == chosen[c] ? 1023 : 0), N(g_party.crew[i].gold));
        }
        ASSERT_TRUE(snaps[0].taken);
        InvRef r = three_ref();
        r.gold = "4";
        r.gold_after = chosen[c] == OWN ? "1023" : "0";
        ref_draw(&r);
        EXPECT_TRUE(same_gold(snaps[0].tgt));
        EXPECT_TRUE(no_msg());
        CASE_END();
    }

    INV_CASE("inv6_esc");
    three_items();
    key(STEP(1), K_P);
    key(STEP(2), K_ESC);
    snap(STEP(3), 0);
    key(STEP(4), K_ESC);
    run(0);
    for (int i = 0; i < CREW; i++) {
        EXPECT_EQ(N(100 * (i + 1)), N(g_party.crew[i].gold));
    }
    ASSERT_TRUE(snaps[0].taken);
    InvRef r = three_ref();
    ref_draw(&r);
    EXPECT_TRUE(same_gold(snaps[0].tgt));
    CASE_END();

    INV_CASE("inv6_wrap");
    three_items();
    for (int i = 0; i < CREW; i++) {
        g_party.crew[i].gold = 0;
    }
    g_party.crew[0].gold = INT32_MAX;
    g_party.crew[9].gold = 1;
    key(STEP(1), K_P);
    pick(1, 0);
    key(STEP(4), K_ESC);
    run(0);
    EXPECT_EQ(N(INT32_MIN), N(g_party.crew[0].gold));
    EXPECT_EQ(0, N(g_party.crew[9].gold));
    CASE_END();
}

// INV-7: DROP's question of the trimmed text, the removal of the slot's id and the member's item
// id only, the rows shifted, current 0; NO changes nothing; a 31-character text fits.
UTEST(inventory, INV_7_drop)
{
    INV_CASE("inv7a");
    subscribe_once();
    item(0, 5, 0x00, 1, "X", "SWORD");
    item(1, 6, 0x01, 2, "ARROWS  ", "ARROW");
    item(2, 7, 0x00, 1, "X", "RING");
    static ITEM before[SLOTS];
    memcpy(before, inv, sizeof inv);
    size_t live = mem_test_live();
    arrow(STEP(1), K_DOWN);
    key(STEP(2), K_D);
    key(STEP(3), K_ENTER);
    snap(STEP(4), 0);
    key(STEP(5), K_ESC);
    run(0);
    EXPECT_STREQ("Drop ARROWSx2?", g_sprintf_buf);
    EXPECT_EQ(0, N(inv[1].id));
    EXPECT_EQ(0, N(ch->item_ids[1]));
    EXPECT_EQ(5, N(ch->item_ids[0]));
    before[1].id = 0;
    EXPECT_EQ(0, memcmp(before, inv, sizeof inv)); // every other byte intact
    EXPECT_EQ(N(live), N(mem_test_live()));
    ASSERT_TRUE(snaps[0].taken);
    InvRef r = ref_new();
    r.count = 2;
    r.rows[0] = "SWORD";
    r.rows[1] = "RING";
    ref_draw(&r);
    EXPECT_TRUE(same_list(snaps[0].tgt, Y0));
    EXPECT_TRUE(no_msg());
    CASE_END();

    INV_CASE("inv7b");
    item(0, 5, 0x00, 1, "X", "SWORD");
    memcpy(before, inv, sizeof inv);
    key(STEP(1), K_D);
    key(STEP(2), K_N);
    key(STEP(3), K_ESC);
    run(0);
    EXPECT_STREQ("Drop SWORD?", g_sprintf_buf);
    EXPECT_EQ(0, memcmp(before, inv, sizeof inv));
    EXPECT_EQ(5, N(ch->item_ids[0]));
    CASE_END();

    INV_CASE("inv7c");
    item(0, 5, 0x00, 100, "X", "ABCDEFGHIJKLMNOPQRSTUVWXYZ0");
    key(STEP(1), K_D);
    key(STEP(2), K_ESC);
    key(STEP(3), K_ESC);
    run(0);
    EXPECT_STREQ("Drop ABCDEFGHIJKLMNOPQRSTUVWXYZ0x100?", g_sprintf_buf);
    EXPECT_EQ(5, N(inv[0].id));
    CASE_END();
}

// INV-8: DROP of the last item: "No Items Left." and the screen ends with no further key.
UTEST(inventory, INV_8_last_item)
{
    INV_CASE("inv8");
    subscribe_once();
    item(7, 5, 0x00, 1, "X", "SWORD");
    size_t live = mem_test_live();
    key(STEP(1), K_D);
    key(STEP(2), K_ENTER);
    key(STEP(3), K_ENTER);
    run(0);
    EXPECT_TRUE(one_msg("No Items Left."));
    EXPECT_EQ(0, N(inv[7].id));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(0, N(kbd_set_passthrough(-1)));
    CASE_END();
}

// One TRADE of a typed amount to member m (ch's gold 300); what the boxes said.
static void trade(const char *typed, int m)
{
    key(STEP(1), K_T);
    int k = type_text(2, typed);
    key(STEP(k), K_ENTER);
    key(STEP(k + 1), K_ENTER);
    k = pick(k + 1, m);
    key(STEP(k), K_ENTER); // closes a refusal's box, if any; else the list takes it
    key(STEP(k + 1), K_ESC);
    key(STEP(k + 2), K_ESC);
}

// INV-9: TRADE's amount: 1 up to the gold moves; 0, more than the gold and negative refuse; an
// amount is read up to its first non-digit; the picker's ESC, the own index and CANCEL do nothing.
UTEST(inventory, INV_9_trade)
{
    static const struct {
        const char *typed;
        int32_t moved;
    } rows[] = {{"50", 50},  {"0", -1},  {"1", 1},   {"300", 300},
                {"301", -1}, {"-5", -1}, {"12A", 12}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "inv9_%zu", i);
        INV_CASE(leaf);
        subscribe_once();
        three_items();
        trade(rows[i].typed, 4);
        run(0);
        if (rows[i].moved < 0) {
            EXPECT_TRUE(one_msg("You don't have that much gold."));
            EXPECT_EQ(300, N(ch->gold));
            EXPECT_EQ(500, N(g_party.crew[4].gold));
        } else {
            EXPECT_TRUE(no_msg());
            EXPECT_EQ(N(300 - rows[i].moved), N(ch->gold));
            EXPECT_EQ(N(500 + rows[i].moved), N(g_party.crew[4].gold));
        }
        CASE_END();
    }

    // The gold redrawn: 250 after 50.
    INV_CASE("inv9_ref");
    three_items();
    key(STEP(1), K_T);
    type_text(2, "50");
    key(STEP(4), K_ENTER);
    key(STEP(5), K_ENTER);
    int k = pick(5, 4);
    snap(STEP(k), 0);
    key(STEP(k + 1), K_ESC);
    run(0);
    ASSERT_TRUE(snaps[0].taken);
    InvRef r = three_ref();
    r.gold_after = "250";
    ref_draw(&r);
    EXPECT_TRUE(same_gold(snaps[0].tgt));
    CASE_END();

    // The picker's ESC; the own index; CANCEL (no picker: the save buffer never allocated).
    for (int c = 0; c < 3; c++) {
        INV_CASE(c == 0 ? "inv9_esc" : c == 1 ? "inv9_own" : "inv9_cancel");
        subscribe_once();
        three_items();
        key(STEP(1), K_T);
        k = 3;
        if (c == 0) {
            key(STEP(2), K_ENTER); // no edit: the box returns 1 at once
            key(STEP(3), K_ESC);
            k = 4;
        } else if (c == 1) {
            key(STEP(2), K_ENTER);
            k = pick(2, OWN);
        } else {
            key(STEP(2), K_C);
        }
        key(STEP(k), K_ESC);
        run(0);
        EXPECT_TRUE(no_msg());
        for (int i = 0; i < CREW; i++) {
            EXPECT_EQ(N(100 * (i + 1)), N(g_party.crew[i].gold));
        }
        EXPECT_EQ(c == 2, g_save_buffer == NULL);
        CASE_END();
    }
}

// INV-10: JOIN adds the second choice's quantity to the first's and removes the second (CP_100
// C-2); the same row and another id refuse with JOIN pending; ESC clears it first; an 8-bit sum;
// READY clears it.
UTEST(inventory, INV_10_join)
{
    INV_CASE("inv10a");
    subscribe_once();
    item(0, 7, 0x01, 3, "ARROWS", "ARROW");
    item(1, 7, 0x01, 4, "ARROWS", "ARROW");
    size_t live = mem_test_live();
    key(STEP(1), K_J);
    snap(STEP(2), 0);
    arrow(STEP(3), K_DOWN); // the list moves without a result
    key(STEP(4), K_ENTER);  // the list's result: the second choice
    snap(STEP(5), 1);
    key(STEP(6), K_ESC);
    run(0);
    EXPECT_EQ(7, N(inv[0].id));
    EXPECT_EQ(7, N(inv[0].quantity));
    EXPECT_STREQ("ARROWS", inv[0].name);
    EXPECT_EQ(0, N(inv[1].id));
    EXPECT_EQ(0, N(ch->item_ids[1]));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(no_msg());
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    InvRef r = ref_new();
    r.count = 2;
    r.rows[0] = "ARROWSx3";
    r.rows[1] = "ARROWSx4";
    r.bands[0] = "SELECT ITEM TO POOL WITH";
    ref_draw(&r);
    EXPECT_TRUE(same_band(snaps[0].tgt));
    r.count = 1;
    r.rows[0] = "ARROWSx7";
    r.rows[1] = NULL;
    r.bands[0] = "SELECT ITEM TO POOL WITH";
    r.bands[1] = "OFFICER 2";
    ref_draw(&r);
    EXPECT_TRUE(same_band(snaps[1].tgt));
    EXPECT_TRUE(same_list(snaps[1].tgt, Y0));
    CASE_END();

    // J J: the same row; JOIN still pending (the prompt stays).
    INV_CASE("inv10b");
    subscribe_once();
    item(0, 7, 0x01, 3, "ARROWS", "ARROW");
    item(1, 7, 0x01, 4, "ARROWS", "ARROW");
    key(STEP(1), K_J);
    key(STEP(2), K_J);
    key(STEP(3), K_ENTER);
    snap(STEP(4), 0);
    key(STEP(5), K_ESC);
    snap(STEP(6), 1);
    key(STEP(7), K_ESC);
    run(0);
    EXPECT_TRUE(one_msg("Can't pool item with itself."));
    EXPECT_EQ(3, N(inv[0].quantity));
    EXPECT_EQ(7, N(inv[1].id));
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    r = ref_new();
    r.count = 2;
    r.rows[0] = "ARROWSx3";
    r.rows[1] = "ARROWSx4";
    r.bands[0] = "SELECT ITEM TO POOL WITH";
    ref_draw(&r);
    EXPECT_TRUE(same_band(snaps[0].tgt));
    r.bands[0] = "SELECT ITEM TO POOL WITH";
    r.bands[1] = "OFFICER 2";
    ref_draw(&r);
    EXPECT_TRUE(same_band(snaps[1].tgt)); // the first ESC restored the title and stayed
    CASE_END();

    // J, then another id chosen: refused, pending; ESC clears, a second ESC leaves.
    INV_CASE("inv10c");
    subscribe_once();
    item(0, 7, 0x01, 3, "ARROWS", "ARROW");
    item(1, 8, 0x01, 4, "BOLTS", "BOLT");
    key(STEP(1), K_J);
    arrow(STEP(2), K_DOWN);
    key(STEP(3), K_ENTER);
    key(STEP(4), K_ENTER); // the box
    key(STEP(5), K_ESC);
    snap(STEP(6), 0);
    key(STEP(7), K_ESC);
    snap(STEP(8), 1);
    run(0);
    EXPECT_TRUE(one_msg("Not the same type of item."));
    EXPECT_EQ(3, N(inv[0].quantity));
    EXPECT_EQ(4, N(inv[1].quantity));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_FALSE(snaps[1].taken); // returned at the second ESC
    CASE_END();

    // 100 + 100 in 8 bits: -56, shown untrimmed.
    INV_CASE("inv10d");
    item(0, 7, 0x00, 100, "X", "ARROWS  ");
    item(1, 7, 0x00, 100, "X", "ARROWS  ");
    key(STEP(1), K_J);
    arrow(STEP(2), K_DOWN);
    key(STEP(3), K_ENTER);
    snap(STEP(4), 0);
    key(STEP(5), K_ESC);
    run(0);
    EXPECT_EQ(-56, N(inv[0].quantity));
    EXPECT_EQ(0, N(inv[1].id));
    ASSERT_TRUE(snaps[0].taken);
    r = ref_new();
    r.count = 1;
    r.rows[0] = "ARROWS  ";
    ref_draw(&r);
    EXPECT_TRUE(same_list(snaps[0].tgt, Y0));
    CASE_END();

    // J then R: READY clears JOIN first.
    INV_CASE("inv10e");
    item(0, 7, 0x00, 1, "X", "SWORD");
    item(1, 8, 0x00, 1, "X", "AXE");
    key(STEP(1), K_J);
    key(STEP(2), K_R);
    snap(STEP(3), 0);
    arrow(STEP(4), K_DOWN);
    key(STEP(5), K_ENTER);
    key(STEP(6), K_ESC);
    run(0);
    EXPECT_EQ(0x40, N(inv[0].flags));
    EXPECT_EQ(8, N(inv[1].id)); // the list's result did not join
    EXPECT_TRUE(no_msg());
    ASSERT_TRUE(snaps[0].taken);
    r = ref_new();
    r.count = 2;
    r.rows[0] = "SWORD";
    r.rows[1] = "AXE";
    r.marks[0] = 1;
    r.bands[0] = "SELECT ITEM TO POOL WITH";
    r.bands[1] = "OFFICER 2";
    ref_draw(&r);
    EXPECT_TRUE(same_band(snaps[0].tgt));
    CASE_END();
}

// One SPLIT of row `row`; the case's checks follow.
static void split_at(int row)
{
    for (int i = 0; i < row; i++) {
        arrow(STEP(1 + i), K_DOWN);
    }
    key(STEP(row + 1), K_S);
    key(STEP(row + 2), K_ENTER); // a box's, if any
    snap(STEP(row + 3), 0);
    key(STEP(row + 4), K_ESC);
    key(STEP(row + 5), K_ESC);
}

// INV-11: SPLIT: half (q >> 1) to the first free slot, the copy's bit 7 cleared and bit 6 kept,
// the rows rebuilt; "Only have one" below 2; no free slot; slot 15; 127.
UTEST(inventory, INV_11_split)
{
    INV_CASE("inv11a");
    subscribe_once();
    item(0, 5, 0x00, 1, "X", "SWORD");
    item(1, 6, 0x00, 1, "X", "AXE");
    item(2, 7, 0xC0, 7, "X", "ARROWS");
    size_t live = mem_test_live();
    split_at(2);
    run(0);
    EXPECT_EQ(4, N(inv[2].quantity));
    EXPECT_EQ(0xC0, N(inv[2].flags));
    EXPECT_EQ(7, N(inv[3].id));
    EXPECT_EQ(3, N(inv[3].quantity));
    EXPECT_EQ(0x40, N(inv[3].flags));
    EXPECT_STREQ("ARROWS", inv[3].generic_name);
    EXPECT_EQ(0, N(ch->item_ids[3])); // the member's ids untouched
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(no_msg());
    ASSERT_TRUE(snaps[0].taken);
    InvRef r = ref_new();
    r.count = 4;
    r.rows[0] = "SWORD";
    r.rows[1] = "AXE";
    r.rows[2] = "ARROWSx4";
    r.rows[3] = "ARROWSx3";
    r.marks[2] = 1;
    r.marks[3] = 1;
    ref_draw(&r);
    EXPECT_TRUE(same_list(snaps[0].tgt, Y0));
    CASE_END();

    static const struct {
        int8_t q, left, half;
    } halves[2] = {{2, 1, 1}, {127, 64, 63}};
    for (size_t i = 0; i < COUNT(halves); i++) {
        INV_CASE(i == 0 ? "inv11b" : "inv11c");
        item(0, 7, 0x00, halves[i].q, "X", "ARROWS");
        split_at(0);
        run(0);
        EXPECT_EQ(N(halves[i].left), N(inv[0].quantity));
        EXPECT_EQ(N(halves[i].half), N(inv[1].quantity));
        CASE_END();
    }

    static const int8_t ones[3] = {1, 0, -1};
    for (size_t i = 0; i < COUNT(ones); i++) {
        INV_CASE(i == 0 ? "inv11d" : i == 1 ? "inv11e" : "inv11f");
        subscribe_once();
        item(0, 7, 0x00, ones[i], "X", "ARROWS  ");
        split_at(0);
        run(0);
        EXPECT_TRUE(one_msg("Only have one ARROWS."));
        EXPECT_EQ(0, N(inv[1].id));
        CASE_END();
    }

    INV_CASE("inv11g");
    subscribe_once();
    for (int s = 0; s < SLOTS; s++) {
        item(s, (int16_t)(10 + s), 0x00, 4, "X", "ARROWS");
    }
    split_at(0);
    run(0);
    EXPECT_TRUE(one_msg("CAN'T SPLIT, NO ROOM."));
    EXPECT_EQ(4, N(inv[0].quantity));
    CASE_END();

    INV_CASE("inv11h");
    for (int s = 0; s < SLOTS - 1; s++) {
        item(s, (int16_t)(10 + s), 0x00, 4, "X", "ARROWS");
    }
    split_at(0);
    run(0);
    EXPECT_EQ(10, N(inv[15].id));
    EXPECT_EQ(2, N(inv[15].quantity));
    EXPECT_EQ(2, N(inv[0].quantity));
    CASE_END();
}

// The member's 16 items read back from the scratch DEFAULT.PIM.
static void member_items(int m, ITEM *out)
{
    ITEM *b = mem_alloc("test items", (uint32_t)(SLOTS * sizeof(ITEM)));
    if (b == NULL) {
        exit(98);
    }
    crew_items_read(b, (int16_t)m);
    memcpy(out, b, SLOTS * sizeof(ITEM));
    mem_free(b, NULL);
}

// INV-12: GIVE: the item unreadied into member 4's free slot 15, the source removed; a full
// member's message; no file read after the picker's ESC or the own index; the last item.
UTEST(inventory, INV_12_give)
{
    INV_CASE("inv12a");
    subscribe_once();
    item(0, 5, 0x41, 3, "SWORD +1", "SWORD");
    item(1, 6, 0x00, 1, "X", "AXE");
    static ITEM given;
    given = inv[0];
    size_t live = mem_test_live();
    key(STEP(1), K_G);
    pick(1, 4);
    key(STEP(8), K_ESC);
    run(0);
    EXPECT_EQ(0, N(inv[0].id));
    EXPECT_EQ(0, N(ch->item_ids[0]));
    EXPECT_EQ(6, N(inv[1].id));
    EXPECT_EQ(N(live + 1), N(mem_test_live())); // the save buffer (AD-8)
    EXPECT_TRUE(no_msg());
    static ITEM got[SLOTS];
    member_items(4, got);
    given.flags = 0x01;
    uint8_t a[ITEM_SIZE], b[ITEM_SIZE];
    world_item_write(&given, a);
    world_item_write(&got[15], b);
    EXPECT_EQ(0, memcmp(a, b, ITEM_SIZE));
    for (int s = 0; s < 15; s++) {
        ITEM want;
        pim_item(4, s, &want);
        world_item_write(&want, a);
        world_item_write(&got[s], b);
        EXPECT_EQ(0, memcmp(a, b, ITEM_SIZE));
    }
    member_items(3, got); // another member's block untouched
    EXPECT_EQ(N(100 + 16 * 3), N(got[0].id));
    EXPECT_EQ(0, N(got[8].id));
    CASE_END();

    INV_CASE("inv12b");
    subscribe_once();
    item(0, 5, 0x00, 1, "X", "SWORD");
    key(STEP(1), K_G);
    int k = pick(1, 5);
    key(STEP(k), K_ENTER);
    key(STEP(k + 1), K_ESC);
    run(0);
    EXPECT_TRUE(one_msg("OFFICER 5, HAS NO PLACE TO PUT IT."));
    EXPECT_EQ(5, N(inv[0].id));
    CASE_END();

    // No DEFAULT.PIM: a read would be error_exit(285h).
    for (int c = 0; c < 2; c++) {
        INV_CASE(c == 0 ? "inv12c" : "inv12d");
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/DEFAULT.PIM", fx.current);
        ASSERT_TRUE(host_remove_tree(path));
        item(0, 5, 0x00, 1, "X", "SWORD");
        key(STEP(1), K_G);
        k = c == 0 ? 3 : pick(1, OWN);
        if (c == 0) {
            key(STEP(2), K_ESC);
        }
        key(STEP(k), K_ESC);
        run(0);
        EXPECT_EQ(5, N(inv[0].id));
        CASE_END();
    }

    INV_CASE("inv12e");
    subscribe_once();
    item(9, 5, 0x00, 1, "X", "SWORD");
    key(STEP(1), K_G);
    k = pick(1, 0);
    key(STEP(k), K_ENTER);
    run(0);
    EXPECT_TRUE(one_msg("No Items Left."));
    static ITEM got0[SLOTS];
    member_items(0, got0);
    EXPECT_EQ(5, N(got0[8].id));
    EXPECT_EQ(0, N(inv[9].id));
    CASE_END();
}

// INV-13: the list's marks quirk (marks[slot[row]] from items[row]) and READY-free rebuilds.
UTEST(inventory, INV_13_marks_quirk)
{
    INV_CASE("inv13");
    item(0, 5, 0x40, 1, "X", "A");
    item(1, 6, 0x00, 1, "X", "B");
    item(3, 7, 0x40, 1, "X", "C");
    item(4, 8, 0x00, 2, "X", "D");
    inv[2].flags = 0x40; // empty, a stale readied bit
    arrow(STEP(1), K_DOWN);
    key(STEP(2), K_ENTER); // the list's result at row 1
    snap(STEP(3), 0);
    arrow(STEP(4), K_END);
    key(STEP(5), K_ENTER); // at the last row
    snap(STEP(6), 1);
    key(STEP(7), K_S);
    snap(STEP(8), 2);
    key(STEP(9), K_ESC);
    run(0);
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(snaps[i].taken);
    }
    InvRef r = ref_new();
    r.count = 4;
    r.rows[0] = "A";
    r.rows[1] = "B";
    r.rows[2] = "C";
    r.rows[3] = "Dx2";
    r.marks[0] = 1;
    r.marks[2] = 1;
    r.marks[3] = 1; // marks[slot 3] from items[2]'s stale bit: row 3 (D) drawn marked
    r.current = 1;
    r.knob = true;
    r.knob_start = 14;
    r.knob_end = 28;
    ref_draw(&r);
    EXPECT_TRUE(same_list(snaps[0].tgt, Y0));
    r.current = 3;
    r.knob_start = 42;
    r.knob_end = 56;
    ref_draw(&r);
    EXPECT_TRUE(same_list(snaps[1].tgt, Y0)); // at the last row no second update
    // SPLIT rebuilds the marks from the slots: D's half into slot 2.
    r = ref_new();
    r.count = 5;
    r.rows[0] = "A";
    r.rows[1] = "B";
    r.rows[2] = "D";
    r.rows[3] = "C";
    r.rows[4] = "D";
    r.marks[0] = 1;
    r.marks[3] = 1;
    ref_draw(&r);
    EXPECT_TRUE(same_list(snaps[2].tgt, Y0));
    CASE_END();
}

// INV-14: ESC and a right release leave at once; a left release and a right press do not; X
// leaves after its pass.
UTEST(inventory, INV_14_leave)
{
    for (int c = 0; c < 4; c++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "inv14_%d", c);
        INV_CASE(leaf);
        three_items();
        if (c == 0) {
            key(STEP(1), K_ESC);
        } else if (c == 1) {
            button(STEP(1), 1, false, 10, 10);
        } else if (c == 2) {
            button(STEP(1), 0, false, 10, 10);
            button(STEP(2), 1, true, 10, 10);
            snap(STEP(3), 0);
            key(STEP(4), K_ESC);
        } else {
            key(STEP(1), K_X);
        }
        snap(STEP(c == 2 ? 6 : 3), 1);
        run(0);
        EXPECT_EQ(c == 2, snaps[0].taken);
        EXPECT_FALSE(snaps[1].taken); // returned before
        if (c == 2) {
            InvRef r = three_ref();
            ref_draw(&r);
            EXPECT_TRUE(same_as_ref(snaps[0].tgt));
        }
        CASE_END();
    }
}

// INV-15: buttons of ids the switch does not name do nothing.
UTEST(inventory, INV_15_other_ids)
{
    INV_CASE("inv15");
    subscribe_once();
    ASSERT_TRUE(btn_file(BTN_VARIANT));
    three_items();
    static ITEM before[SLOTS];
    memcpy(before, inv, sizeof inv);
    key(STEP(1), K_Y);
    key(STEP(2), K_Z);
    key(STEP(3), K_Q);
    snap(STEP(4), 0);
    key(STEP(5), K_X);
    run(0);
    ASSERT_TRUE(snaps[0].taken);
    InvRef r = three_ref();
    ref_draw(&r);
    EXPECT_TRUE(same_list(snaps[0].tgt, Y0));
    EXPECT_TRUE(same_band(snaps[0].tgt));
    EXPECT_TRUE(snaps[0].save_null);
    EXPECT_EQ(0, memcmp(before, inv, sizeof inv));
    EXPECT_TRUE(no_msg());
    CASE_END();
}

static void ten_items(void)
{
    for (int s = 0; s < 10; s++) {
        char name[8];
        snprintf(name, sizeof name, "ITEM%d", s);
        item(s, (int16_t)(10 + s), 0x00, 1, "X", name);
    }
}

static InvRef ten_ref(int16_t current, int16_t knob_start, int16_t knob_end)
{
    static const char *const names[10] = {"ITEM0", "ITEM1", "ITEM2", "ITEM3", "ITEM4",
                                          "ITEM5", "ITEM6", "ITEM7", "ITEM8", "ITEM9"};
    InvRef r = ref_new();
    r.count = 10;
    for (int i = 0; i < 10; i++) {
        r.rows[i] = names[i];
    }
    r.current = current;
    r.knob = true;
    r.knob_start = knob_start;
    r.knob_end = knob_end;
    return r;
}

// INV-16: the knob synced after a key (factor 5: 10-20 at row 2); a click on the track moves it
// with no sync; a drag first resets the dispatcher, then follows the knob (24-34, row 29 / 5).
UTEST(inventory, INV_16_slider)
{
    INV_CASE("inv16a");
    ten_items();
    arrow(STEP(1), K_DOWN);
    arrow(STEP(2), K_DOWN);
    snap(STEP(3), 0);
    key(STEP(4), K_ESC);
    run(0);
    ASSERT_TRUE(snaps[0].taken);
    InvRef r = ten_ref(2, 10, 20);
    ref_draw(&r);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    CASE_END();

    INV_CASE("inv16b");
    ten_items();
    click(STEP(1), X0 + 125, Y0 + 30);
    snap(STEP(6), 0);
    key(STEP(7), K_ESC);
    run(0);
    ASSERT_TRUE(snaps[0].taken);
    r = ten_ref(2, 10, 20);
    ref_draw(&r);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    CASE_END();

    INV_CASE("inv16c");
    ten_items();
    button(STEP(1), 0, true, X0 + 125, Y0 + 18);
    snap(STEP(3), 0);
    move(STEP(5), X0 + 125, Y0 + 44);
    button(STEP(9), 0, false, X0 + 125, Y0 + 44);
    snap(STEP(12), 1);
    key(STEP(13), K_ESC);
    run(0);
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_EQ(0, N(snaps[0].gui_state)); // the reset before the drag loop (0x3d874)
    EXPECT_TRUE(snaps[0].active == NULL);
    r = ten_ref(5, 24, 34);
    ref_draw(&r);
    EXPECT_TRUE(same_as_ref(snaps[1].tgt));
    CASE_END();
}

// INV-17: passes without an event change nothing.
UTEST(inventory, INV_17_idle)
{
    INV_CASE("inv17");
    three_items();
    snap(STEP(1), 0);
    snap(STEP(3), 1);
    key(STEP(4), K_ESC);
    run(0);
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_EQ(0, memcmp(snaps[0].tgt, snaps[1].tgt, SCREEN));
    EXPECT_EQ(N(snaps[0].live), N(snaps[1].live));
    CASE_END();
}

// [DR-1.0.1 #138] INV-18: GIVE's two dispatcher effects (the audit's CONST-0760f4d8, DEL-0274dcb7).
// (a) "HAS NO PLACE TO PUT IT." is centred, unmoved: its OK button at (144, 100), as ICR-10. (b)
// GIVE ends with the reset to the screen's chain: after a cancelled picker the bounds are the
// opening's again, not the picker's.
UTEST(inventory, INV_18_give_dispatcher)
{
    INV_CASE("inv18a");
    subscribe_once();
    item(0, 5, 0x00, 1, "X", "SWORD");
    key(STEP(1), K_G);
    int k = pick(1, 5);
    snap(STEP(k - 1) + 50 * MS, 0);
    key(STEP(k), K_ENTER);
    key(STEP(k + 1), K_ESC);
    run(0);
    EXPECT_TRUE(one_msg("OFFICER 5, HAS NO PLACE TO PUT IT."));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(144, N(snaps[0].bounds[0]));
    EXPECT_EQ(100, N(snaps[0].bounds[1]));
    CASE_END();

    INV_CASE("inv18b");
    subscribe_once();
    three_items();
    snap(50 * MS, 0);
    key(STEP(1), K_G);
    key(STEP(2), K_ESC); // the picker's
    snap(STEP(3), 1);
    key(STEP(4), K_ESC);
    run(0);
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_NE(0, N(snaps[0].bounds[2])); // the screen's chain, not a NULL reset's
    EXPECT_NE(500, N(snaps[0].bounds[2]));
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(N(snaps[0].bounds[i]), N(snaps[1].bounds[i]));
    }
    EXPECT_EQ(5, N(inv[0].id));
    CASE_END();
}

// [DR-1.0.1 #138] INV-19: the slider starts with no state bit: a first click on the track below
// the knob, far from it, pages the knob by its length as INV-16's (10-20 at row 2), not a drag to
// the mouse (the audit's CONST-d365ab3b).
UTEST(inventory, INV_19_slider_first_click)
{
    INV_CASE("inv19");
    ten_items();
    click(STEP(1), X0 + 125, Y0 + 40);
    snap(STEP(6), 0);
    key(STEP(7), K_ESC);
    run(0);
    ASSERT_TRUE(snaps[0].taken);
    InvRef r = ten_ref(2, 10, 20);
    ref_draw(&r);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    CASE_END();
}

// ------------------------------------------------------------------- TRADE's ESC value (AD-7)

// TRADE with an immediate ESC in its box at step k, then, should the box return nonzero, the
// picker's choice of member 4; ch's gold before the case.
static int trade_esc(int k)
{
    key(STEP(k), K_T);
    key(STEP(k + 1), K_ESC);
    return pick(k + 1, 4);
}

// The result of a TRADE ESC: the picker opened and member 4 got all of ch's gold (the untouched
// "%ld"), or nothing moved.
static bool esc_moved(int32_t gold4, int32_t ch_gold, bool picker)
{
    bool ok = picker ? g_party.crew[4].gold == gold4 + ch_gold && ch->gold == 0
                     : g_party.crew[4].gold == gold4 && ch->gold == ch_gold;
    if (!ok) {
        fprintf(stderr, "member 4 %ld, ch %ld\n", (long)g_party.crew[4].gold, (long)ch->gold);
    }
    return ok;
}

// ESC-1: with no earlier set, the value is y: 0 does nothing, 1 opens the picker.
UTEST(inventory, ESC_1_from_y)
{
    for (int16_t y = 0; y < 2; y++) {
        INV_CASE(y == 0 ? "esc1a" : "esc1b");
        three_items();
        int k = trade_esc(1);
        key(STEP(k), K_ESC);
        key(STEP(k + 1), K_ESC);
        run_at(y, 0);
        EXPECT_TRUE(esc_moved(500, 300, y == 1));
        EXPECT_EQ(y == 0, g_save_buffer == NULL);
        CASE_END();
    }
}

// ESC-2: POOL's loop leaves 10; a POOL whose picker was left with ESC leaves y.
UTEST(inventory, ESC_2_after_pool)
{
    INV_CASE("esc2a");
    three_items();
    key(STEP(1), K_P);
    int k = pick(1, OWN);
    int32_t total = 0;
    for (int i = 0; i < CREW; i++) {
        total += g_party.crew[i].gold;
    }
    k = trade_esc(k);
    key(STEP(k), K_ESC);
    key(STEP(k + 1), K_ESC);
    run_at(0, 0);
    EXPECT_EQ(N(total), N(g_party.crew[4].gold));
    EXPECT_EQ(0, N(ch->gold));
    CASE_END();

    INV_CASE("esc2b");
    three_items();
    key(STEP(1), K_P);
    key(STEP(2), K_ESC);
    k = trade_esc(3);
    key(STEP(k), K_ESC);
    key(STEP(k + 1), K_ESC);
    run_at(0, 0);
    EXPECT_TRUE(esc_moved(500, 300, false));
    CASE_END();
}

// ESC-3: TRADE's picker sets it (0 after member 0, -1 after its ESC); a CANCEL does not.
UTEST(inventory, ESC_3_after_trade)
{
    INV_CASE("esc3a");
    three_items();
    key(STEP(1), K_T);
    int k = type_text(2, "10");
    key(STEP(k), K_ENTER);
    key(STEP(k + 1), K_ENTER);
    k = pick(k + 1, 0);
    k = trade_esc(k);
    key(STEP(k), K_ESC);
    key(STEP(k + 1), K_ESC);
    run_at(1, 0);
    EXPECT_EQ(110, N(g_party.crew[0].gold));
    EXPECT_TRUE(esc_moved(500, 290, false));
    CASE_END();

    INV_CASE("esc3b");
    three_items();
    key(STEP(1), K_T);
    key(STEP(2), K_ENTER);
    key(STEP(3), K_ESC);
    k = trade_esc(4);
    key(STEP(k), K_ESC);
    key(STEP(k + 1), K_ESC);
    run_at(0, 0);
    EXPECT_TRUE(esc_moved(500, 300, true));
    CASE_END();

    INV_CASE("esc3c");
    three_items();
    key(STEP(1), K_T);
    key(STEP(2), K_C);
    k = trade_esc(3);
    key(STEP(k), K_ESC);
    key(STEP(k + 1), K_ESC);
    run_at(0, 0);
    EXPECT_TRUE(esc_moved(500, 300, false));
    EXPECT_TRUE(g_save_buffer == NULL);
    CASE_END();
}

// ESC-4: SPLIT's search leaves the free slot or 16; "Only have one" leaves it as it was.
UTEST(inventory, ESC_4_after_split)
{
    static const struct {
        int16_t y;
        int free_slot; // -1: none
        int8_t q;
        bool picker;
    } rows[4] = {{1, 0, 4, false}, {0, 5, 4, true}, {0, -1, 4, true}, {0, 5, 1, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "esc4_%zu", i);
        INV_CASE(leaf);
        subscribe_once();
        for (int s = 0; s < SLOTS; s++) {
            if (s != rows[i].free_slot) {
                item(s, (int16_t)(10 + s), 0x00, rows[i].q, "X", "ARROWS");
            }
        }
        key(STEP(1), K_S);
        int k = 2;
        if (rows[i].q < 2 || rows[i].free_slot < 0) {
            key(STEP(2), K_ENTER); // the box
            k = 3;
        }
        k = trade_esc(k);
        key(STEP(k), K_ESC);
        key(STEP(k + 1), K_ESC);
        run_at(rows[i].y, 0);
        EXPECT_TRUE(esc_moved(500, 300, rows[i].picker));
        CASE_END();
    }
}

// ESC-5: GIVE's picker sets it: member 0, its ESC (-1), the own index.
UTEST(inventory, ESC_5_after_give)
{
    static const struct {
        int16_t y;
        int member; // -1: ESC
        bool picker;
    } rows[3] = {{1, 0, false}, {0, -1, true}, {0, OWN, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "esc5_%zu", i);
        INV_CASE(leaf);
        three_items();
        key(STEP(1), K_G);
        int k = 3;
        if (rows[i].member < 0) {
            key(STEP(2), K_ESC);
        } else {
            k = pick(1, rows[i].member);
        }
        k = trade_esc(k);
        key(STEP(k), K_ESC);
        key(STEP(k + 1), K_ESC);
        run_at(rows[i].y, 0);
        EXPECT_TRUE(esc_moved(500, 300, rows[i].picker));
        CASE_END();
    }
}

// ESC-6: an ESC after an edit gives the untouched text, not the typed one.
UTEST(inventory, ESC_6_typed_then_esc)
{
    INV_CASE("esc6");
    three_items();
    key(STEP(1), K_P);
    int k = pick(1, OWN);
    int32_t total = 0;
    for (int i = 0; i < CREW; i++) {
        total += g_party.crew[i].gold;
    }
    key(STEP(k), K_T);
    key(STEP(k + 1), K_5);
    key(STEP(k + 2), K_ESC);
    key(STEP(k + 3), K_ESC);
    k = pick(k + 3, 4);
    key(STEP(k), K_ESC);
    key(STEP(k + 1), K_ESC);
    run_at(0, 0);
    EXPECT_EQ(N(total), N(g_party.crew[4].gold));
    EXPECT_EQ(0, N(ch->gold));
    CASE_END();
}

// ------------------------------------------------------------------------------ the sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// SBX-1: the sandbox's ITMLOOK.BTN equals the synthetic file field by field.
UTEST(inventory_sandbox, SBX_1_itmlook)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-1 needs the sandbox's ITMLOOK.BTN");
    }
    CASE_BEGIN("sbx1");
    GADGET *mine = btn_load("itmlook");
    ASSERT_TRUE(content_set_installation(game_dir()));
    GADGET *game = btn_load("itmlook");
    int n = 0;
    const GADGET *a = mine;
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
    EXPECT_EQ(8, n);
    EXPECT_TRUE(a == NULL && b == NULL);
    gui_controls_free(mine);
    gui_controls_free(game);
    CASE_END();
}

// SBX-2: the sandbox's DEFAULT.PIM in the scratch current game: each officer's rows from the
// bytes (D-4's rule: the field by flags bit 0, "%s" below 2, trimmed "%sx%d" from 2), no fatal,
// the file unchanged.
UTEST(inventory_sandbox, SBX_2_default_pim)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-2 needs the sandbox's DEFAULT.PIM");
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", game_dir());
    size_t size = 0;
    uint8_t *pim = host_load_file(path, &size);
    ASSERT_TRUE(pim != NULL);
    ASSERT_TRUE(size >= (size_t)CREW * SLOTS * ITEM_SIZE);
    int shown = 0;
    for (int m = 0; m < CREW; m++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "sbx2_%d", m);
        INV_CASE(leaf);
        subscribe_once();
        ASSERT_TRUE(put(fx.current, "DEFAULT.PIM", pim, size));
        crew_items_read(inv, (int16_t)m);
        static char rows[SLOTS][40];
        InvRef r = ref_new();
        int count = 0;
        for (int s = 0; s < SLOTS; s++) {
            const uint8_t *rec = pim + (size_t)(m * SLOTS + s) * ITEM_SIZE;
            int16_t id = (int16_t)(rec[0x28] | (rec[0x29] << 8));
            if (id == 0) {
                continue;
            }
            const char *field = (const char *)rec + ((rec[0x26] & 1) != 0 ? 0x4A : 0x69);
            ASSERT_TRUE(memchr(field, '\0', 31) != NULL);
            int8_t q = (int8_t)rec[0x41];
            if (q < 2) {
                snprintf(rows[count], sizeof rows[count], "%s", field);
            } else {
                char t[32];
                snprintf(t, sizeof t, "%s", field);
                size_t n = strlen(t);
                while (n > 0 && t[n - 1] == ' ') {
                    t[--n] = '\0';
                }
                snprintf(rows[count], sizeof rows[count], "%sx%d", t, (int)q);
            }
            r.rows[count] = rows[count];
            r.marks[count] = (rec[0x26] & 0x40) != 0 ? 1 : 0;
            count++;
        }
        r.count = (int16_t)count;
        if (count == 0) {
            key(STEP(1), K_ENTER);
        } else {
            snap(15 * MS, 0);
            key(STEP(1), K_ESC);
        }
        run(0);
        if (count == 0) {
            EXPECT_TRUE(one_msg("No Items."));
        } else {
            ASSERT_TRUE(snaps[0].taken);
            ref_draw(&r);
            EXPECT_TRUE(same_list(snaps[0].tgt, Y0));
            shown++;
        }
        size_t after_n = 0;
        snprintf(path, sizeof path, "%s/DEFAULT.PIM", fx.current);
        uint8_t *after = host_load_file(path, &after_n);
        ASSERT_TRUE(after != NULL);
        EXPECT_EQ(N(size), N(after_n));
        EXPECT_EQ(0, memcmp(pim, after, size));
        host_free(after);
        CASE_END();
    }
    EXPECT_TRUE(shown > 0);
    host_free(pim);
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

// TRC-1: each function once: item_can_ready passing, the screen closed by X.
UTEST(inventory_trace, TRC_1_functions)
{
    INV_CASE("trc1");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", fx.root);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SJ");
    three_items();
    inv[2].type = 2; // no readied item of its type: no box
    EXPECT_EQ(1, N(item_can_ready(ch, 2, inv, COLOR)));
    key(STEP(1), K_X);
    run(0);
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(trace_row(text, "item_can_ready", 1));
    EXPECT_TRUE(trace_row(text, "inventory_screen", 1));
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
        fprintf(stderr, "test_shared_inventory: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
