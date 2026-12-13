// [DR-1.0.1 #241] space.crewmenu (TA-1.0.1.8 §4.1, §4.4, §4.6, §8, §10 T-4.8, AD-4, AD-17,
// AD-18; GD-1.0.1 RL-1, PD-62, AC-31, Q-15; coding plan CP_241 §4): game/space's CREW menu and
// bridge crew, crew_menu, bridge_crew_screen, bridge_position_assign and position_holder_name
// (SJ_decomp src/sf3/OVL12.c and SF3's disassembly, linear 58C00-59939; docs/game/sf3-crew.md
// "The CREW menu", "The bridge crew", "Quirks"; CP_241 F-1 to F-11's readings, SF3.bin's strings
// and btn.py's STAT.BTN written in as literals).
//
// The PH cases need nothing but g_party and a PARTY of their own. The screen cases (BP, BC, CM,
// LY) make SJPORT_GAME_DIR the installation and skip without it; they run lib_init(3)'s engine
// headless in virtual time with the identity font (height 6, advance 4: list rows of 8 px, all six
// rows shown; BC-5 height 8: rows of 10 px, four shown) for every font, the GUI colours
// 11h/22h/33h, a 320 x 200 target with an erase buffer of 1,024 bytes and 10 records,
// sysmenu_load's panel with its next NULL and saving 0 (as sysmenu_run leaves both), g_save_buffer
// a static 24,000-byte block of EEh, the nine enemy images mem_alloc blocks, and a current game
// SCRATCH/<leaf>/current holding a synthetic DEFAULT.PIM of empty items (the sheet's), where the
// save buffer's TEMP<n>.SF go. The crew base: ten officers of ids 1-10 named "OFFICER A" ...
// "OFFICER J", class_bits 1, 20h, 21h, 2, 4, 8, 10h, 20h, 1, 2, levels 5 + i, THAC0s 0114h + i; the
// positions {1, 2, 3, 0, 5, 6} with their holders' levels and THAC0s' low bytes; spare_crew 10; our
// ship helm 1 with a party, maneuver_base 4, crew_min 20, sailing 20, no penalties; difficulty 1;
// no fight.
//
// Inputs are timed acts at 100-ms steps after the screen opens: the CREW menu at the observer's
// first sight of STAT (first id 20) after the panel, the box at its list's reset bounds (4Bh, 2Ch)
// with passthrough 7, the picker at its own (5Eh, 1Eh). The observer also counts the pickers and
// keeps the picture at the box's first sight. The subscriber logs each box ("box: <text>")
// ([maintenance #389] no hook). Every run checks the stream (no draw unless named) and the live
// blocks against the baseline. Expected pictures are drawn on ref with C3's drawers from CP_241
// F-6's literals and compared by region.
//
// Built a second time with SPACE_CREWMENU_EXITS as test_space_crewmenu_exits, whose crewmenu_exit
// cases end the process (CTest runs each through tests/app/expect_exit.cmake): each writes "<ID>
// ok" to stderr before its fatal call, and "returned" and exit 99 after it; a sandbox case without
// SJPORT_GAME_DIR prints "SKIPPED: SJPORT_GAME_DIR is not set" and exits 0. main refuses to run
// without SDL's dummy video driver, which keeps every fatal's box on stderr. TRC_1 exists only
// under SJPORT_TRACE and writes its session into SCRATCH/trc1.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook function goes with its action pointer; the log stays with
// its other writers. The paragraphs above that name the hook or a stub describe the file before
// #389.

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
#include "game/space/space.h"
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

enum { W = 320, H = 200, SEED = 0x2468ACE1, LIGHT = 0x11, FACE = 0x22, DARK = 0x33 };

// CP_241 F-6's box: its corner, its layer's corner, the open's and the close's marks; the list,
// the slider, the buttons and the arrows; the picker's list (crew_select); the save buffer.
enum {
    BOX_X = 0x46,
    BOX_Y = 0x1E,
    LAYER_X2 = 0x113,
    LAYER_Y2 = 0x91,
    LAYER_W = 0xCE,
    LAYER_H = 0x74,
    MARK_Y2 = 0x77,
    CLOSE_Y2 = 0x8C,
    FILL_X1 = 0x48,
    FILL_Y1 = 0x20,
    FILL_X2 = 0x111,
    FILL_Y2 = 0x75,
    LIST_X = 0x4B,
    LIST_Y = 0x2C,
    LIST_W = 0xAF,
    LIST_H = 0x31,
    SLIDER_X = 0xFE,
    SLIDER_W = 0x0F,
    ARROW_X = 0xFD,
    UP_Y = 0x60,
    DOWN_Y = 0x6B,
    BUTTON_Y = 0x64,
    EXIT_X = 0x4B,
    CHANGE_X = 0x90,
    PICK_X = 0x5E,
    PICK_Y = 0x1E,
    SAVE_SF = 24000
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// The base crew's classes and positions.
static const uint8_t base_classes[10] = {1, 0x20, 0x21, 2, 4, 8, 0x10, 0x20, 1, 2};
static const uint8_t base_positions[6] = {1, 2, 3, 0, 5, 6};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 64, LOG_NAME = 200 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

static void log_add(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

// The subscriber: each box.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line);
    }
}

// ------------------------------------------------------------------------------ the fixtures

static FONT *f_six, *f_eight;
static DRAWBUF *tgt;
static uint8_t save_sf[SAVE_SF];

// The identity font (gui.controls): a glyph's rows are its character's code, the space blank.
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
        for (int r = 0; r < height && i > 0; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

// Every font the identity font of height 6, or 8.
static void fonts_set(bool eight)
{
    if (f_six == NULL) {
        f_six = font_make(6, 4);
        f_eight = font_make(8, 4);
    }
    FONT *f = eight ? f_eight : f_six;
    g_font = f;
    g_font_tiny = f;
    g_font_normal = f;
    g_font_large = f;
}

// The pattern.
static uint8_t spat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

static void fill_spat(DRAWBUF *b)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = spat(x, y);
        }
    }
    for (int i = 0; i < b->n_update; i++) {
        b->update[i].flag = 0;
    }
}

// The modules the screens touch at their program image, virtual time at 0 on the fixed clock with
// observer, the log empty, no places. [maintenance #389]
static bool engine_start(void (*observer)(uint64_t now, void *ctx))
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, observer, NULL);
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
    files_set_places(NULL);
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    events_subscribe(on_event, NULL);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    return true;
}

// The target current with its erase stack, the identity font, the colours.
static bool screen_ready(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    fill_spat(tgt);
    fonts_set(false);
    g_gui_color_light = LIGHT;
    g_gui_color_face = FACE;
    g_gui_color_dark = DARK;
    g_rand.seed = SEED;
    return true;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static char cur_dir[PATH_LEN], sav_dir[PATH_LEN];

// SCRATCH/<leaf>/current (and save) fresh as the current game, with DEFAULT.PIM of empty items
// for the ten members (crew_items_read's 16 items each).
static bool place(const char *leaf)
{
    char root[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(cur_dir, sizeof cur_dir, "%s/current", root);
    snprintf(sav_dir, sizeof sav_dir, "%s/save", root);
    if (!host_remove_tree(cur_dir) || !host_remove_tree(sav_dir) || !host_make_dirs(cur_dir) ||
        !host_make_dirs(sav_dir)) {
        return false;
    }
    FilesPlaces p = {.save_folder = sav_dir, .current_folder = cur_dir};
    files_set_places(&p);
    static uint8_t pim[10 * 16 * ITEM_SIZE];
    ITEM empty;
    memset(&empty, 0, sizeof empty);
    for (int i = 0; i < 10 * 16; i++) {
        world_item_write(&empty, pim + (size_t)i * ITEM_SIZE);
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", cur_dir);
    return host_save_file(path, pim, sizeof pim);
}

// The crew base (the header's).
static void crew_base(void)
{
    for (int i = 0; i < 10; i++) {
        CHARACTER *c = &g_party.crew[i];
        c->id = (int16_t)(i + 1);
        memset(c->name, 0, sizeof c->name);
        snprintf(c->name, sizeof c->name, "OFFICER %c", 'A' + i);
        c->class_bits = base_classes[i];
        c->level = (uint8_t)(5 + i);
        c->thac0 = (int16_t)(0x114 + i);
    }
    for (int j = 0; j < 6; j++) {
        uint8_t id = base_positions[j];
        g_party.crew_positions[j] = id;
        g_party.position_level[j] = (uint8_t)(id == 0 ? 0 : 5 + id - 1);
        g_party.position_thac0[j] = (uint8_t)(id == 0 ? 0 : 0x14 + id - 1);
    }
    g_party.spare_crew = 10;
    g_party.sailing_crew = 20;
    g_party.gunners = 0;
    SHIP *s = &g_world.game.ship;
    s->type = 0;
    s->helm = 1;
    s->party = 1;
    s->unknown_196 = 0;
    s->maneuver_base = 4;
    s->crew_min = 20;
    g_world.game.maneuver_penalty = 0;
    g_world.game.speed_penalty = 0;
    g_prefs.difficulty = 1;
    g_world.dgroup.combat_state = 0;
}

// A block for an image slot.
static uint8_t *block(void)
{
    uint8_t *b = mem_alloc("image", 16);
    if (b == NULL) {
        exit(98);
    }
    return b;
}

// The sandbox (the header's): the engine with observer, the installation, lib_init(3), the screen,
// sysmenu_load's panel with its next NULL and saving 0, the save buffer, the nine images, the
// current game SCRATCH/<leaf>, the crew base.
static bool sandbox_setup(void (*observer)(uint64_t now, void *ctx), const char *leaf)
{
    if (!engine_start(observer) || !content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    if (!screen_ready()) {
        return false;
    }
    sysmenu_load();
    if (g_panel_last_button == NULL) {
        return false;
    }
    g_panel_last_button->next = NULL;
    g_drawbuf_erase_enabled = 0;
    memset(save_sf, 0xEE, sizeof save_sf);
    g_save_buffer = save_sf;
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = block();
    }
    if (!place(leaf)) {
        return false;
    }
    crew_base();
    g_rand.seed = SEED;
    return true;
}

#ifndef SPACE_CREWMENU_EXITS

// The positions' names (SF3.bin 2E76-2EC7).
static const char *const pos_names[6] = {"CAPTAIN         ", "1ST MATE        ",
                                         "HELMSMAN       ",  "2nd HELMSMAN  ",
                                         "NAVIGATOR      ",  "LOOKOUT         "};

#define MS 1000000ULL
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

static DRAWBUF *ref; // the expected pictures are drawn here

// Set-1 make codes of the keys the cases press (arrows, Home and End extended).
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_X = 0x2D,
    K_C = 0x2E,
    K_O = 0x18,
    K_V = 0x2F,
    K_J = 0x24,
    K_U = 0x16,
    K_D = 0x20,
    K_Z = 0x2C,
    K_Y = 0x15,
    K_M = 0x32, // [DR-1.0.1 #282] the scroll's More (CM-7)
    K_F1 = 0x3B,
    K_F5 = 0x3F,
    K_UP = 0x48,
    K_DOWN = 0x50,
    K_HOME = 0x47,
    K_END = 0x4F
};

// ------------------------------------------------------------------------------ timed acts

typedef enum { A_PUSH, A_SNAP, A_CALL } ActKind;

typedef struct Act {
    uint64_t at;
    ActKind kind;
    HostInput in;
    int slot;
    void (*fn)(void);
    bool done;
} Act;

static Act acts[128];
static int acts_n;
static bool opened;
static uint64_t open_at, now_ns;

// What a snapshot saw.
typedef struct Snap {
    bool taken;
    uint8_t pic[W * H];
    int16_t n_erase;
    uint16_t erase_enabled;
    int16_t passthrough;
} Snap;

static Snap snaps[6];
static Snap box_snap; // the picture at the box's first sight

// What tells the observer the screen is open.
typedef enum { OPEN_STAT, OPEN_BOX, OPEN_PICKER, OPEN_FIRST } OpenTest;
static OpenTest open_test;

static bool box_bounds(void) { return g_gui_bounds_x1 == LIST_X && g_gui_bounds_y1 == LIST_Y; }

static bool picker_bounds(void) { return g_gui_bounds_x1 == PICK_X && g_gui_bounds_y1 == PICK_Y; }

static GADGET *panel_next(void)
{
    return g_panel_last_button != NULL ? g_panel_last_button->next : NULL;
}

static bool open_seen(void)
{
    switch (open_test) {
    case OPEN_STAT:
        return panel_next() != NULL && panel_next()->id == 20;
    case OPEN_BOX:
        return kbd_set_passthrough(-1) == 7 && box_bounds();
    case OPEN_PICKER:
        return kbd_set_passthrough(-1) == 7 && picker_bounds();
    default:
        return true;
    }
}

// The pickers seen (each entry into the picker's bounds); STAT as seen at the open.
static int pickers;
static bool in_picker, in_box;
static int stat_len;
static int16_t stat_ids[8];

static void snap_take(Snap *s)
{
    s->taken = true;
    memcpy(s->pic, tgt->bits, sizeof s->pic);
    s->n_erase = tgt->n_erase;
    s->erase_enabled = g_drawbuf_erase_enabled;
    s->passthrough = kbd_set_passthrough(-1);
}

static void stat_note(void)
{
    stat_len = 0;
    for (GADGET *g = panel_next(); g != NULL; g = g->next) {
        if (stat_len < (int)COUNT(stat_ids)) {
            stat_ids[stat_len] = g->id;
        }
        stat_len++;
    }
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    now_ns = now;
    bool pk = picker_bounds();
    if (pk && !in_picker) {
        pickers++;
    }
    in_picker = pk;
    bool bx = box_bounds();
    if (bx && !in_box && !box_snap.taken) {
        snap_take(&box_snap);
    }
    in_box = bx;
    if (!opened && open_seen()) {
        opened = true;
        open_at = now;
        if (open_test == OPEN_STAT) {
            stat_note();
        }
    }
    if (!opened) {
        return;
    }
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || now < open_at + a->at) {
            continue;
        }
        switch (a->kind) {
        case A_PUSH:
            a->done = host_push_input(&a->in);
            break;
        case A_SNAP:
            snap_take(&snaps[a->slot]);
            a->done = true;
            break;
        case A_CALL:
            a->fn();
            a->done = true;
            break;
        }
    }
}

static Act *act_new(int step, ActKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Act *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = STEP(step);
    a->kind = kind;
    return a;
}

static void push(int step, HostInput in) { act_new(step, A_PUSH)->in = in; }

static void key_ext(int step, uint8_t scan, bool extended)
{
    HostInput make = {HOST_KEY, scan, extended, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, extended, false, 0, 0, 0, 0};
    push(step, make);
    push(step, brk);
}

static void key(int step, uint8_t scan) { key_ext(step, scan, false); }
static void arrow(int step, uint8_t scan) { key_ext(step, scan, true); }

static void move_to(int step, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    push(step, in);
}

static void button(int step, uint8_t which, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, which, x, y, 0};
    push(step, in);
}

// A left click (press and release in one step), a double click, a right click.
static void click(int step, int16_t x, int16_t y)
{
    button(step, 0, true, x, y);
    button(step, 0, false, x, y);
}

static void dclick(int step, int16_t x, int16_t y)
{
    click(step, x, y);
    click(step, x, y);
}

static void right_click(int step)
{
    button(step, 1, true, 0x10, 0xA0);
    button(step, 1, false, 0x10, 0xA0);
}

static void snap(int step, int slot)
{
    snaps[slot].taken = false;
    act_new(step, A_SNAP)->slot = slot;
}

static void call_at(int step, void (*fn)(void)) { act_new(step, A_CALL)->fn = fn; }

// The picker's row: Down row times from step, Enter after; the next free step.
static int pick(int step, int row)
{
    for (int i = 0; i < row; i++) {
        arrow(step + i, K_DOWN);
    }
    key(step + row, K_ENTER);
    return step + row + 1;
}

// ------------------------------------------------------------------------------ the starts

static bool ref_make(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    if (ref == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    return true;
}

static void acts_clear(OpenTest t)
{
    acts_n = 0;
    opened = false;
    open_test = t;
    memset(snaps, 0, sizeof snaps);
    memset(&box_snap, 0, sizeof box_snap);
}

// The sandbox start with the current game SCRATCH/<leaf>; no acts.
static bool start(const char *leaf, OpenTest t)
{
    if (!sandbox_setup(time_seen, leaf) || !ref_make()) {
        return false;
    }
    acts_clear(t);
    return true;
}

#define CASE_START(leaf, t)                                                                        \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(start((leaf), (t)));                                                           \
    } while (0)

// ------------------------------------------------------------------------------ the run

typedef struct RunOut {
    bool opened, no_draw, reset;
    long long live; // the blocks after less before
    int16_t ret;
} RunOut;

static RunOut R;

// fn with the acts scheduled before it; the acts are dropped after it.
static void run(void (*fn)(void))
{
    memset(&R, 0, sizeof R);
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    opened = false;
    pickers = 0;
    in_picker = false;
    in_box = false;
    stat_len = 0;
    log_n = 0;
    size_t live = mem_test_live();
    uint32_t seed = g_rand.seed;
    fn();
    R.opened = opened;
    R.live = (long long)mem_test_live() - (long long)live;
    R.no_draw = g_rand.seed == seed;
    R.reset = g_gui_state == 0 && g_gui_active == NULL && g_gui_default_id == -1;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "log: %s\n", log_names[i]);
    }
    acts_n = 0;
}

static void go_menu(void) { R.ret = crew_menu(); }

static char box_title[] = "Select Bridge Crew";
static void go_box(void) { bridge_crew_screen(box_title, 90); }

static int16_t bp_pos;
static char bp_rows[6][100];
static char *bp_ptr[6];
static void go_assign(void) { bridge_position_assign(bp_pos, bp_ptr); }

// The log equal to want's n entries.
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0;
        if (!ok) {
            fprintf(stderr, "log entry %zu: want \"%s\"\n", i, want[i]);
        }
    }
    if (log_n != n) {
        fprintf(stderr, "want %zu log entries, got %zu\n", n, log_n);
    }
    return ok;
}

#define LOG_IS(want) log_is((want), COUNT(want))

// Every run: opened, no draw, the blocks' count.
#define EXPECT_RUN(live_delta)                                                                     \
    do {                                                                                           \
        EXPECT_TRUE(R.opened);                                                                     \
        EXPECT_TRUE(R.no_draw);                                                                    \
        EXPECT_EQ(N(live_delta), N(R.live));                                                       \
        EXPECT_TRUE(R.reset);                                                                      \
    } while (0)

// The rows: a position's name, a space and the holder's first 22 characters padded to 22.
static char row_text[6][64];
static char *row_ptr[6];

static void row_make(int pos, const char *holder)
{
    char *out = row_text[pos];
    size_t k = strlen(pos_names[pos]);
    memcpy(out, pos_names[pos], k);
    out[k++] = ' ';
    bool ended = false;
    for (int i = 0; i < 22; i++) {
        ended = ended || holder[i] == '\0';
        out[k++] = ended ? ' ' : holder[i];
    }
    out[k] = '\0';
    row_ptr[pos] = out;
}

// The base crew's rows, holders by position byte.
static void rows_base(void)
{
    for (int j = 0; j < 6; j++) {
        uint8_t id = base_positions[j];
        row_make(j, id == 0 ? "UNASSIGNED" : g_party.crew[id - 1].name);
    }
}

// The direct rows' sentinels.
static void bp_rows_reset(void)
{
    for (int j = 0; j < 6; j++) {
        snprintf(bp_rows[j], sizeof bp_rows[j], "ROW %d", j);
        bp_ptr[j] = bp_rows[j];
    }
}

// The save buffer's spill TEMP<depth>.SF, a hand-off entry (engine/files).
static bool temp_exists(int depth)
{
    char name[16];
    snprintf(name, sizeof name, "temp%d.sf", depth);
    return files_access(name, 0) == 0;
}

// ------------------------------------------------------------------------------ the pictures

// The rectangle of got equal to ref's, the first difference on stderr.
static bool region_equal(const char *what, const uint8_t *got, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (got[y * W + x] != ref->bits[y * W + x]) {
                fprintf(stderr, "%s: (%d, %d) is %02Xh, want %02Xh\n", what, x, y, got[y * W + x],
                        ref->bits[y * W + x]);
                return false;
            }
        }
    }
    return true;
}

static bool box_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, BOX_X, BOX_Y, LAYER_X2, MARK_Y2);
}

static bool inner_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, FILL_X1, FILL_Y1, FILL_X2, FILL_Y2);
}

static bool list_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, LIST_X, LIST_Y, LIST_X + LIST_W - 1, LIST_Y + LIST_H - 1);
}

static bool slider_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, SLIDER_X, LIST_Y, SLIDER_X + SLIDER_W - 1, LIST_Y + LIST_H - 1);
}

static bool arrows_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, ARROW_X, UP_Y, ARROW_X + 0x0E, DOWN_Y + 6);
}

// ref filled with the pattern and current, saving off; tgt current again, saving back.
static uint16_t saving_kept;

static void ref_on(void)
{
    saving_kept = g_drawbuf_erase_enabled;
    g_drawbuf_erase_enabled = 0;
    fill_spat(ref);
    drawbuf_select(ref);
}

static void ref_off(void)
{
    drawbuf_select(tgt);
    g_drawbuf_erase_enabled = saving_kept;
}

// The box's controls as F-6 builds them over rows, with the list's current and top and the
// knob; the buttons created (the caller frees them).
typedef struct RefBox {
    GADGET list, slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    GUI_SCALE sc;
    GADGET *buttons;
    int16_t mark;
} RefBox;

static void ref_controls(RefBox *rb, char **rows, int16_t current, int16_t top, int16_t ks,
                         int16_t ke)
{
    memset(rb, 0, sizeof *rb);
    rb->sr.max = 0x30;
    rb->sc.page = 6;
    gui_slider_scale_init(&rb->sc, 6, &rb->sr);
    if (ks >= 0) {
        rb->sr.knob_start = ks;
        rb->sr.knob_end = ke;
    }
    rb->slider.id = 0x3EA;
    rb->slider.type = 2;
    rb->slider.x = SLIDER_X;
    rb->slider.y = LIST_Y;
    rb->slider.w = SLIDER_W;
    rb->slider.h = LIST_H;
    rb->slider.color = FACE + 2;
    rb->slider.flags = 5;
    rb->slider.data = &rb->sr;
    GADGET *ex = gui_button_create(0x14, 0x3EB, EXIT_X, BUTTON_Y, 0x1E, 0x0F, 'X', "E^XIT");
    ex->flags &= 0xFFF7u;
    GADGET *ch = gui_button_create(0x15, 0x3EB, CHANGE_X, BUTTON_Y, 0x28, 0x0F, 'C', "^CHANGE");
    ch->flags &= 0xFFF7u;
    ch->state |= 2;
    ex->next = ch;
    GADGET *up = gui_button_create(0x16, 0x3EB, ARROW_X, UP_Y, 0x0F, 7, 'U', "~guiup.msh");
    up->flags &= 0xFFF7u;
    ch->next = up;
    GADGET *dn = gui_button_create(0x17, 0x3EB, ARROW_X, DOWN_Y, 0x0F, 7, 'D', "~guidown.msh");
    dn->flags &= 0xFFF7u;
    up->next = dn;
    rb->buttons = ex;
    font_set(g_font_normal);
    rb->lr.color = 0x1E;
    rb->lr.color_marked = 1;
    rb->lr.color_current = 0x14;
    rb->lr.color_current_marked = 4;
    rb->lr.bar_color = 0x1E;
    rb->lr.row_height = (int16_t)(g_font->height + 2);
    rb->lr.count = 6;
    rb->lr.top = top;
    rb->lr.current = current;
    rb->lr.font = 1;
    rb->lr.marks = &rb->mark;
    rb->lr.items = rows;
    rb->list.id = 0x3E9;
    rb->list.type = 4;
    rb->list.x = LIST_X;
    rb->list.y = LIST_Y;
    rb->list.w = LIST_W;
    rb->list.h = LIST_H;
    rb->list.color = FACE;
    rb->list.data = &rb->lr;
    rb->list.next = &rb->slider;
    rb->slider.next = rb->buttons;
}

// The box on ref: the fill (48h, 20h)-(111h, 75h), the frame (dark, light, 1), the title B9h wide
// at (4Ah, 23h), the list, the slider (its knob from the scale) and the four buttons.
static void ref_box(const char *title, char **rows)
{
    ref_on();
    RECT r = {FILL_X1, FILL_Y1, FILL_X2, FILL_Y2};
    gfx_set_color(FACE);
    gfx_fill_rect(&r);
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = FILL_X1;
    frame.y = FILL_Y1;
    frame.w = 0xCA;
    frame.h = 0x56;
    gui_draw_frame(&frame, DARK, LIGHT, 1);
    gui_draw_title(0xB9, 0x4A, 0x23, title);
    RefBox rb;
    ref_controls(&rb, rows, 0, 0, -1, -1);
    gui_draw_controls(&rb.list);
    gui_controls_free(rb.buttons);
    ref_off();
}

// The list alone on ref.
static void ref_list(char **rows, int16_t current, int16_t top)
{
    ref_on();
    RefBox rb;
    ref_controls(&rb, rows, current, top, -1, -1);
    gui_list_draw(&rb.list);
    gui_controls_free(rb.buttons);
    ref_off();
}

// The slider alone on ref, its knob ks-ke.
static void ref_slider(int16_t ks, int16_t ke)
{
    ref_on();
    RefBox rb;
    ref_controls(&rb, NULL, 0, 0, ks, ke);
    gui_slider_draw(&rb.slider);
    gui_controls_free(rb.buttons);
    ref_off();
}

// The arrows alone on ref over the box's face.
static void ref_arrows(void)
{
    ref_on();
    RECT r = {FILL_X1, FILL_Y1, FILL_X2, FILL_Y2};
    gfx_set_color(FACE);
    gfx_fill_rect(&r);
    GADGET *up = gui_button_create(0x16, 0x3EB, ARROW_X, UP_Y, 0x0F, 7, 'U', "~guiup.msh");
    up->flags &= 0xFFF7u;
    GADGET *dn = gui_button_create(0x17, 0x3EB, ARROW_X, DOWN_Y, 0x0F, 7, 'D', "~guidown.msh");
    dn->flags &= 0xFFF7u;
    up->next = dn;
    gui_draw_controls(up);
    gui_controls_free(up);
    ref_off();
}

// The picker's title band on ref: crew_select's fill (5Ch, 12h)-(114h, 7Ch) and its title B4h wide
// at (5Bh, 15h); compared over (5Fh, 13h)-(110h, 1Bh), above its list and its frame.
static void ref_picker_title(const char *title)
{
    ref_on();
    RECT r = {0x5C, 0x12, 0x114, 0x7C};
    gfx_set_color(FACE);
    gfx_fill_rect(&r);
    gui_draw_title(0xB4, 0x5B, 0x15, title);
    ref_off();
}

static bool picker_title_equal(const uint8_t *got)
{
    return region_equal("picker title", got, 0x5F, 0x13, 0x110, 0x1B);
}

// The panel as button_panel_redraw draws it with the panel's next severed.
static void ref_panel(void)
{
    GADGET *keep = g_panel_last_button->next;
    g_panel_last_button->next = NULL;
    button_panel_redraw();
    g_panel_last_button->next = keep;
}

static bool op_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, 0xAA, 4, 0x13F, 0x92);
}

// The image file ART/<name>.MSH of the sandbox equal to the block's first bytes.
static bool image_is(const uint8_t *img, const char *name)
{
    if (img == NULL) {
        return false;
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/%s.MSH", game_dir(), name);
    size_t n = 0;
    uint8_t *file = host_load_file(path, &n);
    if (file == NULL) {
        exit(98);
    }
    bool ok = memcmp(img, file, n) == 0;
    host_free(file);
    return ok;
}

// The update list's flagged rectangles after a close: one holds (46h, 1Eh)-(113h, 8Ch), none
// reaches below row 8Ch.
static bool close_marked(void)
{
    bool held = false;
    for (int i = 0; i < tgt->n_update; i++) {
        const DRAWBUF_UPDATE *u = &tgt->update[i];
        if (u->flag == 0) {
            continue;
        }
        if (u->r.y2 > CLOSE_Y2) {
            fprintf(stderr, "flagged (%d, %d)-(%d, %d) below row 8Ch\n", u->r.x1, u->r.y1, u->r.x2,
                    u->r.y2);
            return false;
        }
        held = held ||
               (u->r.x1 <= BOX_X && u->r.y1 <= BOX_Y && u->r.x2 >= LAYER_X2 && u->r.y2 >= CLOSE_Y2);
    }
    return held;
}

// ---------------------------------------------------------------- PH: position_holder_name

static PARTY ph;

static void ph_base(void)
{
    memset(&ph, 0, sizeof ph);
    for (int i = 0; i < 10; i++) {
        ph.crew[i].id = (int16_t)(i + 1);
        snprintf(ph.crew[i].name, sizeof ph.crew[i].name, "P%d NAME", i);
    }
}

// PH-1 (CP_241 F-4; TA:§4.4, AD-4): a PARTY other than g_party (g_party zeroed), positions {1, 2,
// 3, 0, 5, 6}: the names of p's records for 0-2, 4, 5 (pointers into p.crew), "UNASSIGNED" for 3.
UTEST(crewmenu, PH_1_party)
{
    memset(&g_party, 0, sizeof g_party);
    ph_base();
    memcpy(ph.crew_positions, base_positions, 6);
    static const int rec[6] = {0, 1, 2, -1, 4, 5};
    for (int16_t i = 0; i < 6; i++) {
        char *got = position_holder_name(&ph, i);
        ASSERT_TRUE(got != NULL);
        if (rec[i] < 0) {
            EXPECT_STREQ("UNASSIGNED", got);
        } else {
            EXPECT_TRUE(got == ph.crew[rec[i]].name);
        }
    }
}

// PH-2, PH-3, PH-4 (CP_241 F-4): bytes 1 and 10 (records 0 and 9, the walk's last); byte 11 with no
// record 11; byte 3 with record 2's id 0103h and record 6's 3 (the word compare); two records of id
// 4 (3 and 8): the first.
UTEST(crewmenu, PH_2_4_walk)
{
    ph_base();
    ph.crew_positions[0] = 1;
    ph.crew_positions[1] = 10;
    ph.crew_positions[2] = 11;
    ph.crew[2].id = 0x103;
    ph.crew[6].id = 3;
    ph.crew_positions[3] = 3;
    ph.crew[8].id = 4;
    ph.crew_positions[4] = 4;
    EXPECT_TRUE(position_holder_name(&ph, 0) == ph.crew[0].name);
    EXPECT_TRUE(position_holder_name(&ph, 1) == ph.crew[9].name);
    EXPECT_STREQ("UNASSIGNED", position_holder_name(&ph, 2));
    EXPECT_TRUE(position_holder_name(&ph, 3) == ph.crew[6].name);
    EXPECT_TRUE(position_holder_name(&ph, 4) == ph.crew[3].name);
}

// ------------------------------------------------------------- BP: bridge_position_assign

// The direct run: rows the sentinels, pos, the acts scheduled.
static void bp_go(int16_t pos)
{
    bp_rows_reset();
    bp_pos = pos;
    run(go_assign);
}

// BP-1 (CP_241 F-5): pos 1, the picker left by ESC, then by its EXIT: nothing changes (positions,
// levels, THAC0s, spare, the rows); the picker titled "Select 1ST MATE        ".
UTEST(crewmenu, BP_1_none)
{
    for (int k = 0; k < 2; k++) {
        CASE_START("bp1", OPEN_PICKER);
        snap(1, 0);
        if (k == 0) {
            key(2, K_ESC);
        } else {
            click(2, 0x5E + 10, 0x6B + 7);
        }
        PARTY before;
        memcpy(&before, &g_party, sizeof before);
        bp_go(1);
        EXPECT_RUN(0);
        EXPECT_TRUE(log_is(NULL, 0));
        EXPECT_EQ(0, memcmp(&before, &g_party, sizeof before));
        for (int j = 0; j < 6; j++) {
            char want[16];
            snprintf(want, sizeof want, "ROW %d", j);
            EXPECT_STREQ(want, bp_rows[j]);
        }
        ASSERT_TRUE(snaps[0].taken);
        ref_picker_title("Select 1ST MATE        ");
        EXPECT_TRUE(picker_title_equal(snaps[0].pic));
    }
}

// BP-2 (CP_241 F-5): pos 2 with class 1 (record 0) and 20h (record 1): accepted (each vacating
// its holder's position); pos 2 with 21h (record 2), 2 (record 3) and 0 (record 9 so set): "The
// Helmsman must be a Spellcaster" and nothing changed; pos 3 with 21h: refused; pos 1 and 4 with 2
// (record 3, unplaced): accepted, spare - 1.
UTEST(crewmenu, BP_2_helmsman)
{
    static const struct {
        const char *box;
        int row;
        int16_t pos;
        uint8_t cls;
        bool accepted;
    } rows[7] = {{"box: The CAPTAIN's job is now vacant.", 0, 2, 1, true},
                 {"box: The 1ST's job is now vacant.", 1, 2, 0x20, true},
                 {"box: The Helmsman must be a Spellcaster", 2, 2, 0x21, false},
                 {"box: The Helmsman must be a Spellcaster", 3, 2, 2, false},
                 {"box: The Helmsman must be a Spellcaster", 9, 2, 0, false},
                 {"box: The Helmsman must be a Spellcaster", 2, 3, 0x21, false},
                 {NULL, 3, 1, 2, true}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        CASE_START("bp2", OPEN_PICKER);
        g_party.crew[rows[r].row].class_bits = rows[r].cls;
        int s = pick(1, rows[r].row);
        if (rows[r].box != NULL) {
            key(s + 1, K_ENTER);
        }
        PARTY before;
        memcpy(&before, &g_party, sizeof before);
        bp_go(rows[r].pos);
        EXPECT_RUN(0);
        if (rows[r].box != NULL) {
            const char *want[1] = {rows[r].box};
            EXPECT_TRUE(log_is(want, 1));
        } else {
            EXPECT_TRUE(log_is(NULL, 0));
        }
        const CHARACTER *c = &g_party.crew[rows[r].row];
        if (rows[r].accepted) {
            EXPECT_EQ(N(c->id), N(g_party.crew_positions[rows[r].pos]));
            EXPECT_EQ(N(c->level), N(g_party.position_level[rows[r].pos]));
        } else {
            EXPECT_EQ(0, memcmp(&before, &g_party, sizeof before));
            EXPECT_STREQ("ROW 2", bp_rows[2]);
            EXPECT_STREQ("ROW 3", bp_rows[3]);
        }
    }
    // pos 4 with class 2 (record 3, unplaced): accepted, spare - 1.
    CASE_START("bp2", OPEN_PICKER);
    pick(1, 3);
    bp_go(4);
    EXPECT_RUN(0);
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_EQ(N(4), N(g_party.crew_positions[4]));
    EXPECT_EQ(N(9), N(g_party.spare_crew));
}

// BP-3 (CP_241 F-5): the LOOKOUT's member (record 5, id 6) to pos 3 (class 20h so set): "The
// LOOKOUT's job is now vacant.", position 5's id, level and THAC0 0, its row "LOOKOUT
// UNASSIGNED"; the CAPTAIN's (record 0) to pos 1: "The CAPTAIN's job ...", position 0 cleared;
// spare unchanged; pos's row with the member.
UTEST(crewmenu, BP_3_vacate)
{
    static const struct {
        int16_t pos, from;
        int row;
        const char *box;
    } rows[2] = {{3, 5, 5, "box: The LOOKOUT's job is now vacant."},
                 {1, 0, 0, "box: The CAPTAIN's job is now vacant."}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        CASE_START("bp3", OPEN_PICKER);
        g_party.crew[rows[r].row].class_bits = 0x20;
        int s = pick(1, rows[r].row);
        key(s + 1, K_ENTER);
        bp_go(rows[r].pos);
        EXPECT_RUN(0);
        const char *want[1] = {rows[r].box};
        EXPECT_TRUE(log_is(want, 1));
        int16_t f = rows[r].from;
        EXPECT_EQ(N(0), N(g_party.crew_positions[f]));
        EXPECT_EQ(N(0), N(g_party.position_level[f]));
        EXPECT_EQ(N(0), N(g_party.position_thac0[f]));
        row_make(f, "UNASSIGNED");
        EXPECT_STREQ(row_text[f], bp_rows[f]);
        const CHARACTER *c = &g_party.crew[rows[r].row];
        EXPECT_EQ(N(c->id), N(g_party.crew_positions[rows[r].pos]));
        EXPECT_EQ(N(c->level), N(g_party.position_level[rows[r].pos]));
        EXPECT_EQ(N(c->thac0 & 0xFF), N(g_party.position_thac0[rows[r].pos]));
        row_make(rows[r].pos, c->name);
        EXPECT_STREQ(row_text[rows[r].pos], bp_rows[rows[r].pos]);
        EXPECT_EQ(N(10), N(g_party.spare_crew));
    }
}

// BP-4, BP-5 (CP_241 F-5; GD:RL-1): an unplaced member (record 7, class 20h) to empty pos 3:
// stored, spare 9; record 3 (class 2) to pos 1 held by record 1: replaced, spare 9; spare 0: -1;
// spare -32768: 32767; position 1's own holder (record 1) to pos 1: no box, spare 9, the row
// rewritten.
UTEST(crewmenu, BP_4_5_spare)
{
    static const struct {
        int16_t pos;
        int row;
        int16_t spare, want;
    } rows[5] = {{3, 7, 10, 9}, {1, 3, 10, 9}, {1, 3, 0, -1}, {1, 3, -32768, 32767}, {1, 1, 10, 9}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        CASE_START("bp4", OPEN_PICKER);
        g_party.spare_crew = rows[r].spare;
        pick(1, rows[r].row);
        bp_go(rows[r].pos);
        EXPECT_RUN(0);
        EXPECT_TRUE(log_is(NULL, 0));
        const CHARACTER *c = &g_party.crew[rows[r].row];
        EXPECT_EQ(N(c->id), N(g_party.crew_positions[rows[r].pos]));
        EXPECT_EQ(N(rows[r].want), N(g_party.spare_crew));
        row_make(rows[r].pos, c->name);
        EXPECT_STREQ(row_text[rows[r].pos], bp_rows[rows[r].pos]);
        // The other positions as they were.
        for (int j = 0; j < 6; j++) {
            if (j != rows[r].pos) {
                EXPECT_EQ(N(base_positions[j]), N(g_party.crew_positions[j]));
            }
        }
    }
}

// BP-6 (CP_241 F-5): the stores' low bytes: record 3 of id 0105h, level 9, THAC0 0214h to pos 1:
// position 1's byte 05h, level 9, THAC0 14h; its row the holder of byte 5, record 4 (OFFICER E).
UTEST(crewmenu, BP_6_low_bytes)
{
    CASE_START("bp6", OPEN_PICKER);
    g_party.crew[3].id = 0x105;
    g_party.crew[3].level = 9;
    g_party.crew[3].thac0 = 0x214;
    pick(1, 3);
    bp_go(1);
    EXPECT_RUN(0);
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_EQ(N(5), N(g_party.crew_positions[1]));
    EXPECT_EQ(N(9), N(g_party.position_level[1]));
    EXPECT_EQ(N(0x14), N(g_party.position_thac0[1]));
    EXPECT_EQ(N(9), N(g_party.spare_crew));
    row_make(1, "OFFICER E");
    EXPECT_STREQ(row_text[1], bp_rows[1]);
}

// BP-7, BP-8 (CP_241 F-5): record 3 of id 0 to pos 1 with position 3 empty: "The 2nd's job is now
// vacant.", position 3 cleared again, pos 1 stored 0 (its row UNASSIGNED), spare unchanged; record
// 7 of id 0101h to pos 3 with position 0's byte 1: no match (the word compare), spare 9, pos 3's
// byte 01h (its row record 0's).
UTEST(crewmenu, BP_7_8_ids)
{
    CASE_START("bp7", OPEN_PICKER);
    g_party.crew[3].id = 0;
    int s = pick(1, 3);
    key(s + 1, K_ENTER);
    bp_go(1);
    EXPECT_RUN(0);
    static const char *const want[1] = {"box: The 2nd's job is now vacant."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(0), N(g_party.crew_positions[1]));
    EXPECT_EQ(N(0), N(g_party.crew_positions[3]));
    EXPECT_EQ(N(10), N(g_party.spare_crew));
    row_make(1, "UNASSIGNED");
    EXPECT_STREQ(row_text[1], bp_rows[1]);
    row_make(3, "UNASSIGNED");
    EXPECT_STREQ(row_text[3], bp_rows[3]);

    CASE_START("bp8", OPEN_PICKER);
    g_party.crew[7].id = 0x101;
    pick(1, 7);
    bp_go(3);
    EXPECT_RUN(0);
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_EQ(N(1), N(g_party.crew_positions[3]));
    EXPECT_EQ(N(1), N(g_party.crew_positions[0]));
    EXPECT_EQ(N(9), N(g_party.spare_crew));
    row_make(3, "OFFICER A");
    EXPECT_STREQ(row_text[3], bp_rows[3]);
}

// ------------------------------------------------------------------ BC: bridge_crew_screen

// What a call saw inside the box: g_save_buffer holding the layer's pixels, TEMP1.SF.
static bool bufs_ok, temp_seen;
static bool images_null;

static void box_note(void)
{
    bufs_ok = true;
    for (int y = 0; y < LAYER_H && bufs_ok; y++) {
        for (int x = 0; x < LAYER_W; x++) {
            if (save_sf[y * LAYER_W + x] != spat(BOX_X + x, BOX_Y + y)) {
                bufs_ok = false;
                break;
            }
        }
    }
    for (int i = LAYER_W * LAYER_H; i < SAVE_SF && bufs_ok; i++) {
        bufs_ok = save_sf[i] == 0xEE;
    }
    temp_seen = temp_exists(1);
    images_null = true;
    for (int i = 0; i < 9; i++) {
        images_null = images_null && g_sf3.enemy_ship_images[i] == NULL;
    }
}

// The box's close (BC-1's): the picture before, no TEMP1.SF, g_save_buffer EEh, saving 1, the
// keyboard back.
static uint8_t pic_before[W * H];

#define EXPECT_CLOSED()                                                                            \
    do {                                                                                           \
        EXPECT_EQ(0, memcmp(pic_before, tgt->bits, sizeof pic_before));                            \
        EXPECT_FALSE(temp_exists(1));                                                              \
        bool ee = true;                                                                            \
        for (int i_ = 0; i_ < SAVE_SF; i_++) {                                                     \
            ee = ee && save_sf[i_] == 0xEE;                                                        \
        }                                                                                          \
        EXPECT_TRUE(ee);                                                                           \
        EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));                                               \
        EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));                                               \
    } while (0)

// BC-1 (CP_241 F-6, F-8; TA:§4.1's layer): the box titled "Select Bridge Crew" (unused 90), then
// X: passthrough 7 while open; the box (fill, frame, title, the six rows, EXIT, CHANGE as the
// default, the arrows, the slider at (FEh, 2Ch)); g_save_buffer holding the 206 x 116 pixels under
// (46h, 1Eh) row by row, the rest EEh, TEMP1.SF written; after: the picture back, TEMP1.SF gone,
// g_save_buffer EEh, the update list's close (46h, 1Eh)-(113h, 8Ch) and nothing below row 8Ch,
// saving 1, passthrough 0, rows and buttons freed, the dispatcher reset.
UTEST(crewmenu, BC_1_open_close)
{
    CASE_START("bc1", OPEN_BOX);
    memcpy(pic_before, tgt->bits, sizeof pic_before);
    snap(1, 0);
    call_at(1, box_note);
    key(2, K_X);
    run(go_box);
    EXPECT_RUN(0);
    EXPECT_TRUE(log_is(NULL, 0));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(7), N(snaps[0].passthrough));
    rows_base();
    ref_box("Select Bridge Crew", row_ptr);
    EXPECT_TRUE(box_equal("box", snaps[0].pic));
    EXPECT_TRUE(bufs_ok);
    EXPECT_TRUE(temp_seen);
    EXPECT_CLOSED();
    EXPECT_TRUE(close_marked());
}

// BC-2 (CP_241 F-5, F-7): Down x3, C: the picker "Select 2nd HELMSMAN  "; its Down and Enter
// (record 1, class 20h, holding position 1): "The 1ST's job is now vacant.", pos 3 record 1's,
// position 1 cleared, spare unchanged; the list's rows 1 and 3 redrawn with current 3; X.
UTEST(crewmenu, BC_2_change)
{
    CASE_START("bc2", OPEN_BOX);
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    arrow(3, K_DOWN);
    key(4, K_C);
    snap(5, 0);
    int s = pick(5, 1);
    key(s + 1, K_ENTER);
    snap(s + 3, 1);
    key(s + 4, K_X);
    run(go_box);
    EXPECT_RUN(0);
    static const char *const want[1] = {"box: The 1ST's job is now vacant."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(1), N(pickers));
    EXPECT_EQ(N(2), N(g_party.crew_positions[3]));
    EXPECT_EQ(N(6), N(g_party.position_level[3]));
    EXPECT_EQ(N(0x15), N(g_party.position_thac0[3]));
    EXPECT_EQ(N(0), N(g_party.crew_positions[1]));
    EXPECT_EQ(N(10), N(g_party.spare_crew));
    ASSERT_TRUE(snaps[0].taken);
    ref_picker_title("Select 2nd HELMSMAN  ");
    EXPECT_TRUE(picker_title_equal(snaps[0].pic));
    ASSERT_TRUE(snaps[1].taken);
    rows_base();
    row_make(1, "UNASSIGNED");
    row_make(3, "OFFICER B");
    ref_list(row_ptr, 3, 0);
    EXPECT_TRUE(list_equal("list", snaps[1].pic));
    EXPECT_CLOSED();
}

// BC-3 (CP_241 F-7): Enter on row 4: the picker for NAVIGATOR (record 3 chosen: stored, spare 9);
// a double click on row 2: the picker for HELMSMAN (left by ESC: nothing); a single click on row
// 5: the current row 5, no picker; X.
UTEST(crewmenu, BC_3_rows)
{
    CASE_START("bc3", OPEN_BOX);
    for (int i = 1; i <= 4; i++) {
        arrow(i, K_DOWN);
    }
    key(5, K_ENTER);
    pick(6, 3);
    dclick(12, LIST_X + 20, LIST_Y + 2 * 8 + 3);
    key(14, K_ESC);
    click(16, LIST_X + 20, LIST_Y + 5 * 8 + 3);
    snap(18, 0);
    key(19, K_X);
    run(go_box);
    EXPECT_RUN(0);
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_EQ(N(2), N(pickers));
    EXPECT_EQ(N(4), N(g_party.crew_positions[4]));
    EXPECT_EQ(N(3), N(g_party.crew_positions[2]));
    EXPECT_EQ(N(9), N(g_party.spare_crew));
    ASSERT_TRUE(snaps[0].taken);
    rows_base();
    row_make(4, "OFFICER D");
    ref_list(row_ptr, 5, 0);
    EXPECT_TRUE(list_equal("list", snaps[0].pic));
}

// BC-4 (CP_241 F-7): the D and U hotkeys, then clicks on DOWN and UP (each rewritten to the list's
// Down and Up): current 1, 0, 1, 0; no picker.
UTEST(crewmenu, BC_4_arrows)
{
    CASE_START("bc4", OPEN_BOX);
    key(1, K_D);
    snap(2, 0);
    key(3, K_U);
    snap(4, 1);
    click(5, ARROW_X + 7, DOWN_Y + 3);
    snap(6, 2);
    click(7, ARROW_X + 7, UP_Y + 3);
    snap(8, 3);
    key(9, K_X);
    run(go_box);
    EXPECT_RUN(0);
    EXPECT_EQ(N(0), N(pickers));
    rows_base();
    static const int16_t current[4] = {1, 0, 1, 0};
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(snaps[i].taken);
        ref_list(row_ptr, current[i], 0);
        EXPECT_TRUE(list_equal("list", snaps[i].pic));
    }
}

// BC-5, BC-6 (CP_241 F-7; the scale: 6 rows, factor 8, the knob 10 long; font height 8: 4 rows
// shown): Down: current 1, the knob synced to 8; a click on the track below the knob: the knob
// moved by its length (18-28), the list follows to row 2 (no sync after the slider's result);
// End: current 5, top 2, the knob synced to 38-48; a drag of the knob to the track's start: the
// list home (current 0, top 0), the knob 0-10, the dispatcher reset with the list; no picker.
UTEST(crewmenu, BC_5_6_slider)
{
    CASE_START("bc5", OPEN_BOX);
    fonts_set(true);
    arrow(1, K_DOWN);
    snap(2, 0);
    click(3, SLIDER_X + 7, LIST_Y + 30);
    snap(8, 1);
    arrow(9, K_END);
    snap(10, 2);
    move_to(11, SLIDER_X + 7, LIST_Y + 43);
    button(12, 0, true, SLIDER_X + 7, LIST_Y + 43);
    move_to(17, SLIDER_X + 7, LIST_Y + 2);
    button(21, 0, false, SLIDER_X + 7, LIST_Y + 2);
    snap(24, 3);
    key(25, K_X);
    run(go_box);
    EXPECT_RUN(0);
    EXPECT_EQ(N(0), N(pickers));
    rows_base();
    static const int16_t current[4] = {1, 2, 5, 0};
    static const int16_t top[4] = {0, 0, 2, 0};
    static const int16_t knob[4] = {8, 18, 38, 0};
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(snaps[i].taken);
        fprintf(stderr, "BC-5 snapshot %d\n", i);
        ref_list(row_ptr, current[i], top[i]);
        EXPECT_TRUE(list_equal("list", snaps[i].pic));
        ref_slider(knob[i], (int16_t)(knob[i] + 10));
        EXPECT_TRUE(slider_equal("slider", snaps[i].pic));
    }
    fonts_set(false);
}

// [DR-1.0.1 #252] BC-13 (CP_241 F-7; BC-5's scale): a click on the track below the knob (0-10)
// moves it by its length (10-20) and the list follows to row 1 (the slider's result: no sync); a
// click on row 1, the current row, gives the list's result with the current row unchanged: no
// sync, the knob still 10-20 (the audit's DEL-093e37eb keeps the last row 0 and syncs: 8-18).
UTEST(crewmenu, BC_13_no_sync_unchanged)
{
    CASE_START("bc13", OPEN_BOX);
    fonts_set(true);
    click(1, SLIDER_X + 7, LIST_Y + 30);
    click(4, LIST_X + 20, LIST_Y + 14);
    snap(7, 0);
    key(8, K_X);
    run(go_box);
    EXPECT_RUN(0);
    EXPECT_EQ(N(0), N(pickers));
    rows_base();
    ASSERT_TRUE(snaps[0].taken);
    ref_list(row_ptr, 1, 0);
    EXPECT_TRUE(list_equal("list", snaps[0].pic));
    ref_slider(10, 20);
    EXPECT_TRUE(slider_equal("slider", snaps[0].pic));
    fonts_set(false);
}

// [DR-1.0.1 #252] BC-14 (CP_241 F-6, F-7): the cursor hidden at the open and shown once drawn: a
// present mouse hidden once before (count 1) is hidden once after X (the audit's DEL-c9e928ef
// leaves it 2).
UTEST(crewmenu, BC_14_hide_count)
{
    CASE_START("bc14", OPEN_BOX);
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    key(1, K_X);
    run(go_box);
    EXPECT_RUN(0);
    EXPECT_EQ(N(1), N(g_mouse_hide_count));
    g_mouse_hide_count = 0;
    g_mouse_present = 0;
}

// BC-7 (CP_241 F-7): ESC; a right release: left at once, closed as BC-1.
UTEST(crewmenu, BC_7_leave)
{
    for (int k = 0; k < 2; k++) {
        CASE_START("bc7", OPEN_BOX);
        memcpy(pic_before, tgt->bits, sizeof pic_before);
        if (k == 0) {
            key(1, K_ESC);
        } else {
            right_click(1);
        }
        run(go_box);
        EXPECT_RUN(0);
        EXPECT_CLOSED();
    }
}

// BC-8 (CP_241 F-6, F-8): combat 1 with pictures 0, 11 and 'b': the nine images freed and NULL at
// the open; at the close SHP0S0-S8, SHP11S0-S8, or CITADEL in [0] alone; combat 0 and 2: the
// images untouched.
UTEST(crewmenu, BC_8_images)
{
    static const uint8_t pictures[3] = {0, 11, 'b'};
    for (size_t i = 0; i < COUNT(pictures); i++) {
        CASE_START("bc8", OPEN_BOX);
        g_world.dgroup.combat_state = 1;
        g_world.game.enemy.picture = pictures[i];
        call_at(0, box_note);
        key(1, K_ESC);
        run(go_box);
        EXPECT_TRUE(R.opened);
        EXPECT_TRUE(images_null);
        if (pictures[i] == 'b') {
            EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[0], "CITADEL"));
            for (int k = 1; k < 9; k++) {
                EXPECT_TRUE(g_sf3.enemy_ship_images[k] == NULL);
            }
            EXPECT_EQ(N(-8), N(R.live));
        } else {
            for (int k = 0; k < 9; k++) {
                char name[16];
                snprintf(name, sizeof name, "SHP%dS%d", pictures[i], k);
                EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[k], name));
            }
            EXPECT_EQ(N(0), N(R.live));
        }
    }
    static const uint8_t states[2] = {0, 2};
    for (size_t i = 0; i < COUNT(states); i++) {
        CASE_START("bc8", OPEN_BOX);
        g_world.dgroup.combat_state = states[i];
        uint8_t *kept[9];
        memcpy(kept, g_sf3.enemy_ship_images, sizeof kept);
        key(1, K_ESC);
        run(go_box);
        EXPECT_RUN(0);
        EXPECT_EQ(0, memcmp(kept, g_sf3.enemy_ship_images, sizeof kept));
    }
}

// BC-9 (CP_241 F-8): our ship after the box (ESC): helm 1 with the helmsman's (position 2) level
// 21, 24, 6, 9, 3: speed 7, 8, 2, 3, 1 and reverse 2, 2, 2, 2, 1 at difficulty 1, maneuver 4 (no
// penalty), the timers rebuilt; at difficulty 0 speed 8, reverse 2, maneuver 0; helm 0: speed 0,
// reverse 0 (EASY 8, 2); speed_penalty 2 with 24: 6; maneuver_penalty FFh (-1): 3; helm 6: one
// draw, speed 3 + r x 4 / 8000h.
UTEST(crewmenu, BC_9_ship)
{
    static const struct {
        uint8_t helm, level, speed_penalty;
        int8_t maneuver_penalty;
        int16_t difficulty;
        int speed, reverse, maneuver;
    } rows[15] = {
        {1, 21, 0, 0, 1, 7, 2, 4}, {1, 24, 0, 0, 1, 8, 2, 4},  {1, 6, 0, 0, 1, 2, 2, 4},
        {1, 9, 0, 0, 1, 3, 2, 4},  {1, 3, 0, 0, 1, 1, 1, 4},   {1, 21, 0, 0, 0, 8, 2, 0},
        {1, 24, 0, 0, 0, 8, 2, 0}, {1, 6, 0, 0, 0, 8, 2, 0},   {1, 9, 0, 0, 0, 8, 2, 0},
        {1, 3, 0, 0, 0, 8, 2, 0},  {0, 21, 0, 0, 1, 0, 0, 4},  {0, 21, 0, 0, 0, 8, 2, 0},
        {1, 24, 2, 0, 1, 6, 2, 4}, {1, 24, 0, -1, 1, 8, 2, 3}, {6, 24, 0, 0, 1, -1, 2, 4}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CASE_START("bc9", OPEN_BOX);
        SHIP *s = &g_world.game.ship;
        s->helm = rows[i].helm;
        g_party.position_level[2] = rows[i].level;
        g_world.game.speed_penalty = rows[i].speed_penalty;
        g_world.game.maneuver_penalty = rows[i].maneuver_penalty;
        g_prefs.difficulty = rows[i].difficulty;
        for (int k = 0; k < 10; k++) {
            g_world.game.weapon_timers[k] = 0x55;
        }
        s->speed = 0x77;
        s->maneuver = 0x77;
        g_world.dgroup.reverse_speed_max = 0x77;
        int want = rows[i].speed;
        if (want < 0) {
            BorlandRand t = g_rand;
            int32_t r = brand_rand(&t);
            want = (int)(3 + r * 4 / 32768);
        }
        key(1, K_ESC);
        run(go_box);
        EXPECT_TRUE(R.opened);
        EXPECT_EQ(N(rows[i].speed >= 0), N(R.no_draw));
        EXPECT_EQ(N(want), N(s->speed));
        EXPECT_EQ(N(rows[i].reverse), N(g_world.dgroup.reverse_speed_max));
        EXPECT_EQ(N(rows[i].maneuver), N(s->maneuver));
        EXPECT_EQ(N(0), N(g_world.game.weapon_timers[0]));
        EXPECT_EQ(N(0), N(g_world.game.weapon_timers[9]));
    }
}

// BC-10 (CP_241 F-7, F-8): Down x2, C, the picker's record 8 (class 1, level 13, unplaced), then
// ESC in the box: position 2 kept (id 9, level 13), spare 9, the ship recomputed (speed 13 / 3 =
// 4).
UTEST(crewmenu, BC_10_esc_keeps)
{
    CASE_START("bc10", OPEN_BOX);
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    key(3, K_C);
    int s = pick(4, 8);
    key(s + 1, K_ESC);
    run(go_box);
    EXPECT_RUN(0);
    EXPECT_EQ(N(9), N(g_party.crew_positions[2]));
    EXPECT_EQ(N(13), N(g_party.position_level[2]));
    EXPECT_EQ(N(9), N(g_party.spare_crew));
    EXPECT_EQ(N(4), N(g_world.game.ship.speed));
    EXPECT_CLOSED();
}

// BC-12 (GD:PD-62, AC-31; TA:§4.6): the captain named with a '~' as its 16th, 17th and 22nd
// character: row 0's block the position and the name's first 22 characters (39 characters); the
// list equal to ref's list of the same six strings, and two openings alike.
UTEST(crewmenu, BC_12_pd62)
{
    static const char *const names[3] = {"ABCDEFGHIJKLMNO~QRSTUVWXY", "ABCDEFGHIJKLMNOP~RSTUVWXY",
                                         "ABCDEFGHIJKLMNOPQRSTU~WXY"};
    for (size_t i = 0; i < COUNT(names); i++) {
        CASE_START("bc12", OPEN_BOX);
        memcpy(g_party.crew[0].name, names[i], 26);
        snap(1, 0);
        key(2, K_X);
        run(go_box);
        EXPECT_RUN(0);
        snap(1, 1);
        key(2, K_X);
        run(go_box);
        EXPECT_RUN(0);
        rows_base();
        row_make(0, names[i]);
        EXPECT_EQ(N(39), N(strlen(row_text[0])));
        ASSERT_TRUE(snaps[0].taken);
        ASSERT_TRUE(snaps[1].taken);
        ref_list(row_ptr, 0, 0);
        EXPECT_TRUE(list_equal("list", snaps[0].pic));
        EXPECT_TRUE(list_equal("list again", snaps[1].pic));
    }
}

// ---------------------------------------------------------------------------- CM: crew_menu

// Every left menu: the panel's next NULL.
#define EXPECT_MENU_LEFT(ret_want)                                                                 \
    do {                                                                                           \
        EXPECT_EQ(N(ret_want), N(R.ret));                                                          \
        EXPECT_TRUE(g_panel_last_button->next == NULL);                                            \
    } while (0)

// STAT as seen at the open: 5 controls, ids 20-24.
static bool stat_seen(void)
{
    bool ok = stat_len == 5;
    for (int i = 0; ok && i < 5; i++) {
        ok = stat_ids[i] == 20 + i;
    }
    return ok;
}

// CM-1 (CP_241 F-1): ESC, a right release, X: STAT (5 controls, ids 20-24) after the panel; each
// returns 0, the panel's next NULL, STAT freed, the op area button_panel_redraw's.
UTEST(crewmenu, CM_1_leave)
{
    for (int k = 0; k < 3; k++) {
        CASE_START("cm1", OPEN_STAT);
        if (k == 0) {
            key(1, K_ESC);
        } else if (k == 1) {
            right_click(1);
        } else {
            key(1, K_X);
        }
        run(go_menu);
        EXPECT_RUN(0);
        EXPECT_TRUE(stat_seen());
        EXPECT_MENU_LEFT(0);
        EXPECT_TRUE(log_is(NULL, 0));
        ref_on();
        ref_panel();
        ref_off();
        EXPECT_TRUE(op_equal("op area", tgt->bits));
    }
}

// CM-2 (CP_241 F-1): F1 and F5, panel buttons: returned (1, 5), STAT freed.
UTEST(crewmenu, CM_2_panel_button)
{
    static const struct {
        uint8_t scan;
        int16_t ret;
    } rows[2] = {{K_F1, 1}, {K_F5, 5}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CASE_START("cm2", OPEN_STAT);
        key(1, rows[i].scan);
        run(go_menu);
        EXPECT_RUN(0);
        EXPECT_MENU_LEFT(rows[i].ret);
    }
}

// CM-3 (CP_241 F-1): group-100 controls appended to STAT, id 25 'Z' (k 5) and id 19 'Y' (k
// FFFFh): nothing, the menu stays; X then returns 0 (at its step).
static int16_t append_id, append_key;

static void chain_append(void)
{
    GADGET *last = panel_next();
    while (last->next != NULL) {
        last = last->next;
    }
    GADGET *g = gui_control_alloc(1);
    if (g == NULL) {
        exit(98);
    }
    GUI_BUTTON *rec = g->data;
    g->id = append_id;
    g->type = 1;
    g->x = 20;
    g->y = 20;
    g->w = 6;
    g->h = 5;
    g->flags = 0x80;
    g->state = 1;
    rec->group = 100;
    rec->hotkey = append_key;
    last->next = g;
}

static void append_z(void)
{
    append_id = 25;
    append_key = 'Z';
    chain_append();
}

static void append_y(void)
{
    append_id = 19;
    append_key = 'Y';
    chain_append();
}

UTEST(crewmenu, CM_3_other_k)
{
    CASE_START("cm3", OPEN_STAT);
    call_at(0, append_z);
    call_at(0, append_y);
    key(1, K_Z);
    key(2, K_Y);
    key(4, K_X);
    run(go_menu);
    EXPECT_RUN(0);
    EXPECT_MENU_LEFT(0);
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_GE(N(now_ns), N(open_at + STEP(4)));
}

// CM-4 (CP_241 F-2; TA:§4.1's sheet rule): V, the picker "Select Character to View", record 2's
// sheet (ESC), record 9's, the picker left: at combat 0, 1 and 2, with every spell_lock preset to
// the other value, records 2 and 9 take 0, 1, 1, the others keep theirs; back in the menu, X.
UTEST(crewmenu, CM_4_view)
{
    static const uint8_t states[3] = {0, 1, 2};
    for (size_t k = 0; k < COUNT(states); k++) {
        CASE_START("cm4", OPEN_STAT);
        g_world.dgroup.combat_state = states[k];
        uint8_t lock = (uint8_t)(states[k] != 0 ? 1 : 0);
        for (int i = 0; i < 10; i++) {
            g_party.crew[i].spell_lock = (uint8_t)(1 - lock);
        }
        key(1, K_V);
        snap(2, 0);
        int s = pick(2, 2);
        key(s + 1, K_ESC);
        s = pick(s + 3, 9);
        key(s + 1, K_ESC);
        key(s + 3, K_ESC);
        key(s + 5, K_X);
        run(go_menu);
        EXPECT_TRUE(R.opened);
        EXPECT_TRUE(R.no_draw);
        EXPECT_TRUE(R.reset);
        EXPECT_MENU_LEFT(0);
        EXPECT_EQ(N(3), N(pickers));
        EXPECT_GE(N(now_ns), N(open_at + STEP(s + 5)));
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(N(i == 2 || i == 9 ? lock : 1 - lock), N(g_party.crew[i].spell_lock));
        }
        ASSERT_TRUE(snaps[0].taken);
        ref_picker_title("Select Character to View");
        EXPECT_TRUE(picker_title_equal(snaps[0].pic));
    }
}

// CM-5 (CP_241 F-1, F-6): O: the box titled "Select Bridge Crew" (BC-1's inside), its X, then X:
// back in the menu, 0.
UTEST(crewmenu, CM_5_officers)
{
    CASE_START("cm5", OPEN_STAT);
    key(1, K_O);
    snap(2, 0);
    key(3, K_X);
    key(5, K_X);
    run(go_menu);
    EXPECT_RUN(0);
    EXPECT_MENU_LEFT(0);
    EXPECT_GE(N(now_ns), N(open_at + STEP(5)));
    ASSERT_TRUE(snaps[0].taken);
    rows_base();
    ref_box("Select Bridge Crew", row_ptr);
    EXPECT_TRUE(inner_equal("box", snaps[0].pic));
}

// CM-6 (CP_241 F-1): C with gunners, sailing and spare 0: "YOU HAVE NO CREW TO ASSIGN."; X.
UTEST(crewmenu, CM_6_assign_crew)
{
    CASE_START("cm6", OPEN_STAT);
    g_party.gunners = 0;
    g_party.sailing_crew = 0;
    g_party.spare_crew = 0;
    key(1, K_C);
    key(2, K_ENTER);
    key(4, K_X);
    run(go_menu);
    EXPECT_RUN(0);
    EXPECT_MENU_LEFT(0);
    static const char *const want[1] = {"box: YOU HAVE NO CREW TO ASSIGN."};
    EXPECT_TRUE(LOG_IS(want));
}

// CM-7 (CP_241 F-3): J without a mission: "DO NOT HAVE A JOB."; with one (active 1) and the unpack
// buffer's size 12345 and ids 7 and 9 before: mission_text_show with g_unpack_buf the save buffer,
// its size 22000, both ids 0, TEMP1.SF written; after: the pointer back, the size 14000 (the kept
// quirk), the ids 0, TEMP1.SF gone, g_save_buffer EEh. [DR-1.0.1 #282] Past the stub (CP_282 §4):
// story 15 (one page), reward 12345, pay (2, 0); J at 1, the note and a snapshot at 2 (the scroll
// over (B0h, 17h)-(13Bh, 86h) equal to a reference of the panel redrawn, the scroll and the page),
// M at 3 closes it, X at 5; no stub; More's label block kept (CP_282 F-5): one live block more.
static uint8_t *job_buf;
static uint16_t job_size, job_id, job_last;
static bool job_temp;

static void job_note(void)
{
    job_buf = g_unpack_buf;
    job_size = g_unpack_buf_size;
    job_id = g_unpack_buf_id;
    job_last = g_unpack_last_id;
    job_temp = temp_exists(1);
}

UTEST(crewmenu, CM_7_job)
{
    CASE_START("cm7", OPEN_STAT);
    key(1, K_J);
    key(2, K_ENTER);
    key(4, K_X);
    run(go_menu);
    EXPECT_RUN(0);
    static const char *const want[1] = {"box: DO NOT HAVE A JOB."};
    EXPECT_TRUE(LOG_IS(want));

    CASE_START("cm7", OPEN_STAT);
    g_world.game.mission.active = 1;
    // [DR-1.0.1 #282] The mission the scroll shows (CP_282 §4).
    g_world.game.mission.story = 15;
    g_world.game.mission.reward = 12345;
    g_world.game.mission.pay_planet = 2;
    g_world.game.mission.pay_port = 0;
    uint8_t *buf = g_unpack_buf;
    g_unpack_buf_size = 12345;
    g_unpack_buf_id = 7;
    g_unpack_last_id = 9;
    job_buf = NULL;
    key(1, K_J);
    call_at(2, job_note);
    snap(2, 0);
    key(3, K_M);
    key(5, K_X);
    run(go_menu);
    EXPECT_RUN(1);
    EXPECT_EQ(N(0), N(log_n));
    // [DR-1.0.1 #282] The scroll's page as mission_text_show drew it, on ref through a 22,000-byte
    // unpack buffer.
    ASSERT_TRUE(snaps[0].taken);
    static uint8_t big[22000];
    uint8_t *keep = g_unpack_buf;
    uint16_t keep_size = g_unpack_buf_size;
    g_unpack_buf = big;
    g_unpack_buf_size = sizeof big;
    g_unpack_buf_id = 0;
    g_unpack_last_id = 0;
    fill_spat(ref);
    drawbuf_select(ref);
    button_panel_redraw();
    uint8_t *scroll = msh_load("scroll");
    ASSERT_TRUE(scroll != NULL);
    msh_draw(scroll, 0xB0, 0x17);
    static char text[1800];
    memset(text, 0, sizeof text);
    (void)mission_text_build(&g_world, text);
    (void)scroll_text_page(text, 0xB0, 0x17, scroll);
    mem_free(scroll, NULL);
    drawbuf_select(tgt);
    g_unpack_buf = keep;
    g_unpack_buf_size = keep_size;
    g_unpack_buf_id = 0;
    g_unpack_last_id = 0;
    EXPECT_TRUE(region_equal("scroll", snaps[0].pic, 0xB0, 0x17, 0xB0 + 139, 0x17 + 111));
    EXPECT_TRUE(job_buf == save_sf);
    EXPECT_EQ(N(22000), N(job_size));
    // [DR-1.0.1 #282] At step 2 the scroll holds the first id given out after the ids' 0 (7 and 9
    // before the call): 1 and 1.
    EXPECT_EQ(N(1), N(job_id));
    EXPECT_EQ(N(1), N(job_last));
    EXPECT_TRUE(job_temp);
    EXPECT_TRUE(g_unpack_buf == buf);
    EXPECT_EQ(N(14000), N(g_unpack_buf_size));
    EXPECT_EQ(N(0), N(g_unpack_buf_id));
    EXPECT_EQ(N(0), N(g_unpack_last_id));
    EXPECT_FALSE(temp_exists(1));
    bool ee = true;
    for (int i = 0; i < SAVE_SF; i++) {
        ee = ee && save_sf[i] == 0xEE;
    }
    EXPECT_TRUE(ee);
}

// CM-8 (CP_241 F-1): OM-13's MDA-labelled button first in g_screen_buttons: with
// g_prefs.button_anims 1 its frame moves in the menu's passes, with 0 it stays 1.
static uint8_t cm8_data[0x401];
static MDA_ANIM cm8_anim;
static GADGET cm8_ctl;
static GUI_BUTTON cm8_rec;
static int16_t cm8_frame;

static void cm8_record(void) { cm8_frame = cm8_anim.frame; }

UTEST(crewmenu, CM_8_anims)
{
    for (int on = 1; on >= 0; on--) {
        CASE_START("cm8", OPEN_STAT);
        memset(cm8_data, 0, sizeof cm8_data);
        cm8_data[8] = 250;
        for (int f = 0; f < 250; f++) {
            cm8_data[0x0C + 4 * f + 1] = 0x04; // 400h: the end-frame byte
        }
        cm8_data[0x400] = 0xFF;
        memset(&cm8_anim, 0, sizeof cm8_anim);
        cm8_anim.data = cm8_data;
        cm8_anim.frame = 1;
        memset(&cm8_ctl, 0, sizeof cm8_ctl);
        memset(&cm8_rec, 0, sizeof cm8_rec);
        cm8_ctl.id = 0x7E;
        cm8_ctl.type = 1;
        cm8_ctl.flags = 0xC0;
        cm8_ctl.data = &cm8_rec;
        cm8_rec.label = &cm8_anim;
        cm8_rec.group = 0x63;
        cm8_ctl.next = g_screen_buttons;
        g_screen_buttons = &cm8_ctl;
        g_prefs.button_anims = (uint8_t)on;
        cm8_frame = -1;
        call_at(2, cm8_record);
        key(3, K_ESC);
        run(go_menu);
        g_screen_buttons = cm8_ctl.next;
        EXPECT_TRUE(R.opened);
        ASSERT_GE(N(cm8_frame), N(1));
        if (on != 0) {
            EXPECT_GT(N(cm8_frame), N(1));
        } else {
            EXPECT_EQ(N(1), N(cm8_frame));
        }
    }
}

// ------------------------------------------------------------------------------ LY: layers

// LY-1 (TA:AD-18; CP_241 F-10 as the code reads it): a save-under record pushed before the box,
// saving 1 or 0: at the box's first sight the stack is empty and saving 0 (the arrows' labels are
// drawn with saving turned off: C3's gui_button_draw_label), so no record is left to restore.
UTEST(crewmenu, LY_1_records)
{
    for (int on = 1; on >= 0; on--) {
        CASE_START("ly1", OPEN_BOX);
        RECT r = {0x10, 0x98, 0x17, 0x9F};
        g_drawbuf_erase_enabled = 1;
        drawbuf_erase_save(&r);
        ASSERT_EQ(N(1), N(tgt->n_erase));
        g_drawbuf_erase_enabled = (uint16_t)on;
        key(1, K_ESC);
        run(go_box);
        EXPECT_TRUE(R.opened);
        ASSERT_TRUE(box_snap.taken);
        EXPECT_EQ(N(0), N(box_snap.n_erase));
        EXPECT_EQ(N(0), N(box_snap.erase_enabled));
    }
}

// LY-2 (CP_241 F-10 as the code reads it): in the CREW menu, V then the picker's ESC (saving 1
// after its close), then O; and O first (saving 0): at the box's first sight no record and the
// arrows drawn, a few passes later the arrows still drawn.
UTEST(crewmenu, LY_2_arrows)
{
    for (int view = 1; view >= 0; view--) {
        CASE_START("ly2", OPEN_STAT);
        int s = 1;
        if (view != 0) {
            key(1, K_V);
            key(3, K_ESC);
            s = 5;
        }
        key(s, K_O);
        snap(s + 3, 0);
        key(s + 4, K_X);
        key(s + 6, K_X);
        run(go_menu);
        EXPECT_RUN(0);
        EXPECT_MENU_LEFT(0);
        ASSERT_TRUE(box_snap.taken);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_EQ(N(0), N(box_snap.n_erase));
        ref_arrows();
        EXPECT_TRUE(arrows_equal("arrows at the open", box_snap.pic));
        EXPECT_TRUE(arrows_equal("arrows later", snaps[0].pic));
    }
}

// ------------------------------------------------------------------------------- the trace

#ifdef SJPORT_TRACE

// Run 0's row of the function: its calls and rank (false when absent).
static bool trace_row(const char *text, const char *name, long *calls, long *rank)
{
    char head[96];
    snprintf(head, sizeof head, "0\tSF3\t%s\t", name);
    for (const char *at = strstr(text, head); at != NULL; at = strstr(at + 1, head)) {
        if (at == text || at[-1] == '\n') {
            return sscanf(at + strlen(head), "%ld\t%ld", calls, rank) == 2;
        }
    }
    return false;
}

// TRC-1 (REQ-1.0.1 NFR-2; GD:Q-15): the CREW menu, O, C, the picker's row 0 (to pos 0), X, X:
// functions.tsv crew_menu, bridge_crew_screen, position_holder_name, bridge_position_assign in
// first-call order (SJ_TRACE_FN first in each), crew_select after bridge_position_assign,
// ship_crew_update before ship_speed_update; rand.tsv no draw row.
UTEST(crewmenu, TRC_1_trace)
{
    CASE_START("trc1", OPEN_STAT);
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trc1/trace", SCRATCH);
    ASSERT_TRUE(host_remove_tree(dir) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    key(1, K_O);
    key(2, K_C);
    int s = pick(3, 0);
    key(s + 1, K_X);
    key(s + 3, K_X);
    run(go_menu);
    ASSERT_TRUE(trace_finish());
    EXPECT_RUN(0);
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[5] = {"crew_menu", "bridge_crew_screen", "position_holder_name",
                                         "bridge_position_assign", "crew_select"};
    long calls = 0;
    long rank[5] = {0};
    for (int i = 0; i < 5; i++) {
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank[i]));
        EXPECT_GE(N(calls), N(1));
        if (i > 0) {
            EXPECT_LT(N(rank[i - 1]), N(rank[i]));
        }
    }
    long crew_rank = 0;
    long speed_rank = 0;
    EXPECT_TRUE(trace_row(text, "ship_crew_update", &calls, &crew_rank));
    EXPECT_TRUE(trace_row(text, "ship_speed_update", &calls, &speed_rank));
    EXPECT_LT(N(crew_rank), N(speed_rank));
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(strstr(text, "\tdraw\t") == NULL);
    host_free(text);
}

#endif

#else

// --------------------------------------------------- suite crewmenu_exit: one process for each
// case

// The marker proves the case ran to this point, whatever the exit code says.
static void mark(const char *id)
{
    fprintf(stderr, "%s ok\n", id);
    fflush(stderr);
}

// After a call that must have been fatal.
static void fatal_returned(void)
{
    fprintf(stderr, "returned\n");
    fflush(stderr);
    exit(99);
}

// No installation: the engine and the screen, the crew base.
static void plain_begin(void)
{
    if (!engine_start(NULL) || !screen_ready()) {
        exit(98);
    }
    crew_base();
}

static void sandbox_or_skip(const char *leaf)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!sandbox_setup(NULL, leaf)) {
        exit(98);
    }
}

// X-1 (AD-17 (a)): crew_menu with no panel button, before the chaining's write; the sandbox.
UTEST(crewmenu_exit, X_1_no_panel)
{
    (void)utest_result;
    sandbox_or_skip("x1");
    g_panel_last_button = NULL;
    mark("X-1");
    (void)crew_menu();
    fatal_returned();
}

// X-2 (CP_241 F-6): the first row block's allocation (bridge_crew_screen's first) failing:
// error_exit(0B1h).
UTEST(crewmenu_exit, X_2_row_block)
{
    (void)utest_result;
    plain_begin();
    mem_test_fail_alloc(1);
    static char title[] = "Select Bridge Crew";
    mark("X-2");
    bridge_crew_screen(title, 0);
    fatal_returned();
}

// X-3 (CP_241 F-8): combat 1, picture 200 (no SHP200S0): the box's ESC, error_exit(1B8h); the
// sandbox.
UTEST(crewmenu_exit, X_3_picture_200)
{
    (void)utest_result;
    sandbox_or_skip("x3");
    g_world.dgroup.combat_state = 1;
    g_world.game.enemy.picture = 200;
    HostInput make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
    if (!host_push_input(&make) || !host_push_input(&brk)) {
        exit(98);
    }
    static char title[] = "Select Bridge Crew";
    mark("X-3");
    bridge_crew_screen(title, 0);
    fatal_returned();
}

// X-4, X-5 (AD-17 (c)): position_holder_name of positions 6 and -1, before the read.
UTEST(crewmenu_exit, X_4_holder_6)
{
    (void)utest_result;
    plain_begin();
    mark("X-4");
    (void)position_holder_name(&g_party, 6);
    fatal_returned();
}

UTEST(crewmenu_exit, X_5_holder_minus_1)
{
    (void)utest_result;
    plain_begin();
    mark("X-5");
    (void)position_holder_name(&g_party, -1);
    fatal_returned();
}

// X-6, X-7 (AD-17 (c)): bridge_position_assign of positions 6 and -1, before the first read.
static char x_rows[6][100];
static char *x_ptr[6] = {x_rows[0], x_rows[1], x_rows[2], x_rows[3], x_rows[4], x_rows[5]};

UTEST(crewmenu_exit, X_6_assign_6)
{
    (void)utest_result;
    plain_begin();
    mark("X-6");
    bridge_position_assign(6, x_ptr);
    fatal_returned();
}

UTEST(crewmenu_exit, X_7_assign_minus_1)
{
    (void)utest_result;
    plain_begin();
    mark("X-7");
    bridge_position_assign(-1, x_ptr);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_crewmenu: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
