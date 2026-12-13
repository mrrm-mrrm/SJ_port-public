// [DR-1.0.1 #155] [DR-1.0.1 #156] [DR-1.0.1 #157] [DR-1.0.1 #159] [DR-1.0.1 #160] [DR-1.0.1 #163]
// space.navmap
// (TA-1.0.1.6 §4.6, §4.7, §8, AD-8, AD-9; GD-1.0.1 RL-1, RL-4; coding plans CP_155 §4, CP_156 §4):
// game/space's NAVIGATE menu and map screen, nav_menu, navmap_screen, navmap_default_scale,
// navmap_cycle_palette and navmap_blink_ship (SJ_decomp src/sf3/OVL10.c and SF3's disassembly;
// docs/game/sf3-navigation.md "Navigation", "Quirks"), and #156's drawers navmap_draw_planet,
// navmap_draw_pois, navmap_draw_planets, navmap_draw_selection, navmap_hotspots_create and
// nav_status_panel_draw (src/sf3/OVL11.c and SF3's disassembly; CP_156 C-1 to C-8's readings
// written in as literals).
//
// The plain cases (DS, PC, BL, DP, DA, DO, SE, HC, SP) need no file: the program image of every
// module the functions touch, in virtual time, a 320 x 200 target of pattern (3x + 7y) & FFh
// current without an erase buffer (SP: with one), the ship at sys (1440, -1152); the drawers' rows
// place the 8 planets at the layout L and the points of interest P where named (CP_156 §4). The
// screen cases (NM, AD, NV) make SJPORT_GAME_DIR the installation and skip without it; they run
// lib_init(3)'s engine in virtual time with the identity font for every font, a 320 x 200 target
// with SF3's draw buffer (57 rectangles, a 1,024-byte erase buffer, 10 records) current, the panel
// of sysmenu_load (STANDARD with F1-F5 as its hotkeys, NSPACE chained), g_save_buffer of 24,000
// pattern bytes, clearvw as view_frame_images[4], navstat as status_panel_image, a pattern palette
// in the DAC, the 8 planets ANADIA ... H'CATHA at L in colours 30h + i, the ship at sys
// (640, -320) (INNER) and wild_tick_count 7 unless named. The expected pictures are drawn by the
// test with the engine's drawers from the sandbox's own files and the literal points; NAVWIN.MPL's
// bytes are read by the test. Input is timed: host events are pushed by the virtual-time observer
// at 100-ms steps after the screen opens (each read in its own frame), and the observer also
// records what a row names at its calls: a snapshot one step after an input sees its redraw.
//
// One log holds, in call order, "line: <text>" for each EV_TEXT_LINE with its colour and
// "box: <text>" for each EV_MESSAGE_BOX; consecutive repeats collapse to "name*N" ([maintenance
// #389] no hook). No case draws a random number but a course set on closing (each checks the
// stream) and the sandbox's cases free what they allocate.
//
// [DR-1.0.1 #157] The course setters are real (coding plan CP_157 D-6): a course set on closing
// leaves no name in the log and draws 1 number, or 5 when the navigation error takes the narrow
// cells (SEED's first draw is r 17, so with the sandbox's empty party the error is d - 3); each
// such case checks the course the setter leaves and the stream after its draws.
//
// [DR-1.0.1 #159] planet_orbit_steps_due and planet_orbit_advance are real (coding plan CP_159
// D-13): they leave no name in the log. The screen's planets have unit 3, period 1 and the clock's
// date as their orbit date, so none is due unless a row sets the clock on (NM-3).
//
// [DR-1.0.1 #160] spelljam_start is real (coding plan CP_160 D-10): it leaves no name in the log.
// NV-2 and NV-3 give the party a helmsman (the sandbox's is empty) and read its effects: the
// course's or the manual branch's mode 4, the autopilot, NV-2's course and ETA, view_frame_draw.
//
// [DR-1.0.1 #163] speed_text and view_frame_draw are real (coding plan CP_163 D-6, CP_156 R-1):
// neither leaves a name, so the opening's names are none. The panel's records move from the hook
// at speed_text to the virtual-time observer: a panel shows as g_sprintf_buf beginning
// "LOCATION: " (the panel's last formatting), which the observer records (the picture, the
// palette, the chain, the course fields, NM-4's paint and NM-9's state at the first) and then
// clears (byte 0 to NUL); the map is open at the first such record. The reads in the middle of a
// panel (saving 0, the picture before its lines) go; every expected panel prints "SPEED: 0" (or
// the row's speed: SP-6). NV-2's view_frame_draw shows as clearvw over a painted strip.
//
// Built a second time with SPACE_NAVMAP_EXITS as test_space_navmap_exits, whose navmap_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it; a sandbox case
// without SJPORT_GAME_DIR prints "SKIPPED: SJPORT_GAME_DIR is not set" and exits 0. main refuses
// to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook function goes; the log stays with its other writers. The
// paragraphs above that name the hook or a stub describe the file before #389.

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

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum { W = 320, H = 200, SEED = 0x2468ACE1, NO_COLOR = -1 };

// The map's view, the strip clearvw covers and the label's place (CP_155 C-4).
enum { VX1 = 8, VY1 = 7, VW = 160, VH = 136, SX1 = 44, SW = 92, SH = 7, LX = 74 };

// Set-1 make codes of the keys the cases press.
enum {
    SC_ESC = 0x01,
    SC_ENTER = 0x1C,
    SC_S = 0x1F,
    SC_I = 0x17,
    SC_O = 0x18,
    SC_P = 0x19,
    SC_N = 0x31,
    SC_M = 0x32,
    SC_X = 0x2D,
    SC_Z = 0x2C,
    SC_F1 = 0x3B,
    SC_F3 = 0x3D,
    SC_F5 = 0x3F
};

// 100 ms between timed actions: several frames, so each event is read in a frame of its own.
static const uint64_t STEP = 100000000u;

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static const char *const planet_names[8] = {"ANADIA",  "COLIAR", "TORIL",  "KARPRI",
                                            "CHANDOS", "GLYTH",  "GARDEN", "H'CATHA"};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 128, LOG_NAME = 160 };

static char log_names[LOG_MAX][LOG_NAME];
static int log_reps[LOG_MAX];
static int log_colors[LOG_MAX];
static size_t log_n;

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

// Appends text with its colour; a repeat of the last entry counts there.
static void log_push(const char *text, int color)
{
    if (log_n > 0 && log_n <= LOG_MAX && is(log_names[log_n - 1], text) &&
        log_colors[log_n - 1] == color) {
        log_reps[log_n - 1]++;
        return;
    }
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
        log_reps[log_n] = 1;
        log_colors[log_n] = color;
    }
    log_n++;
}

// ---------------------------------------------------------------------- the observations

enum { REC = 16 };

// [maintenance #389] What the observers do at named calls, and what they saw. [DR-1.0.1 #156] The
// panel's actions are speed_text's, which each real nav_status_panel_draw calls once (CP_156 D-9).
typedef struct Hook {
    // What it does.
    bool paint;        // the view painted at speed_text
    bool gui_at_panel; // NM-9: g_gui_state 2 with SET NEW COURSE active at the first panel
    // What it saw.
    int panel_n;
    uint8_t pic[W * H]; // the picture at the first speed_text
    uint8_t pal[768], dac[768];
    uint16_t saving_panel;
    int16_t next_ids[REC];
    size_t n_next;
    uint8_t legs[REC];
    int16_t to_planet[REC];
    int8_t planet_at[REC], poi_at[REC];
    char dest[REC][24];
} Hook;

static Hook hk;
static DRAWBUF *tgt;
static uint8_t navwin_px[VH][VW];
static uint8_t save_buf[24000];
static uint8_t pal_saved[768]; // the palette before the screen opened

#ifndef SPACE_NAVMAP_EXITS
// The view's pixels equal g_save_buffer's 160 x 136 bytes ([DR-1.0.1 #157] the plain build's
// alone since the course hook went: CP_157 D-6).
static bool view_is_saved(const uint8_t *bits)
{
    for (int y = 0; y < VH; y++) {
        if (memcmp(bits + (VY1 + y) * W + VX1, save_buf + (size_t)y * VW, VW) != 0) {
            return false;
        }
    }
    return true;
}
#endif

// The view painted, so that only a redraw brings navwin back.
static void view_paint(void)
{
    for (int y = 0; y < VH; y++) {
        memset(tgt->bits + (VY1 + y) * W + VX1, 0xEE, VW);
    }
}

static void strip_copy(uint8_t *out, const uint8_t *bits)
{
    for (int y = 0; y < SH; y++) {
        memcpy(out + (size_t)y * SW, bits + y * W + SX1, SW);
    }
}

// The control of id in the panel's chain after the panel's last, or NULL.
static GADGET *chain_find(int16_t id)
{
    if (g_panel_last_button == NULL) {
        return NULL;
    }
    for (GADGET *g = g_panel_last_button->next; g != NULL; g = g->next) {
        if (g->id == id) {
            return g;
        }
    }
    return NULL;
}

// [DR-1.0.1 #156] At speed_text (CP_156 D-9); a plain case has no panel. [DR-1.0.1 #163] At the
// observer's sight of a finished panel (CP_163 D-6).
static void panel_at(void)
{
    int i = hk.panel_n++;
    if (i == 0) {
        memcpy(hk.pic, tgt->bits, sizeof hk.pic);
        memcpy(hk.pal, g_palette, sizeof hk.pal);
        memcpy(hk.dac, host_dac(), sizeof hk.dac);
        hk.saving_panel = g_drawbuf_erase_enabled;
        hk.n_next = 0;
        GADGET *first = g_panel_last_button != NULL ? g_panel_last_button->next : NULL;
        for (GADGET *g = first; g != NULL && hk.n_next < REC; g = g->next) {
            hk.next_ids[hk.n_next++] = g->id;
        }
        if (hk.gui_at_panel) {
            g_gui_state = 2;
            g_gui_active = chain_find(24);
        }
    }
    if (i < REC) {
        hk.legs[i] = g_world.dgroup.route_legs;
        hk.to_planet[i] = g_world.game.course_to_planet;
        hk.planet_at[i] = g_sf3.nav_planet;
        hk.poi_at[i] = g_sf3.nav_poi;
        snprintf(hk.dest[i], sizeof hk.dest[i], "%s", g_world.dgroup.destination_name);
    }
    if (hk.paint) {
        view_paint();
    }
}

static GADGET *prev_next; // the panel's next before the screen opened (NSPACE)

// The subscriber: each printed line with its colour, each message box.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->text == NULL) {
        return;
    }
    char line[LOG_NAME];
    if (ev->kind == EV_TEXT_LINE) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_push(line, g_gfx_color & 0xFF);
    } else if (ev->kind == EV_MESSAGE_BOX) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_push(line, NO_COLOR);
    }
}

// ------------------------------------------------------------------------------ timed input

typedef struct Act {
    uint64_t at;
    void (*fn)(void);
    HostInput in;
    bool push;
    bool done;
} Act;

static Act acts[64];
static int acts_n;
static bool opened;
static uint64_t open_at;
#ifndef SPACE_NAVMAP_EXITS
static uint64_t now_ns; // the last call's time: when a run returned (the exits build reads none)
static int snap_n;      // [DR-1.0.1 #156] the snapshots taken (the exits build takes none)
#endif
static bool (*open_fn)(void);
static void (*recorder)(void);

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
#ifndef SPACE_NAVMAP_EXITS
    now_ns = now;
#endif
    // [DR-1.0.1 #163] A finished status panel: its records, then the mark cleared (CP_163 D-6).
    if (strncmp(g_sprintf_buf, "LOCATION: ", 10) == 0) {
        panel_at();
        g_sprintf_buf[0] = '\0';
    }
    if (!opened && open_fn != NULL && open_fn()) {
        opened = true;
        open_at = now;
    }
    if (!opened) {
        return;
    }
    if (recorder != NULL) {
        recorder();
    }
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || now < open_at + a->at) {
            continue;
        }
        if (a->push) {
            a->done = host_push_input(&a->in);
        } else {
            a->fn();
            a->done = true;
        }
    }
}

static Act *act_new(uint64_t at)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Act *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = at;
    return a;
}

static void at_input(uint64_t at, HostInput in)
{
    Act *a = act_new(at);
    a->push = true;
    a->in = in;
}

// A key's make and break at the step.
static void at_key(int step, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    at_input((uint64_t)step * STEP, make);
    at_input((uint64_t)step * STEP, brk);
}

// [DR-1.0.1 #156] A call at the step (the exits build's X-5 to X-8 too: CP_156 D-9).
static void at_call(int step, void (*fn)(void))
{
    Act *a = act_new((uint64_t)step * STEP);
    a->fn = fn;
}

// The map is open once its first status panel has been seen ([DR-1.0.1 #163] by the observer).
static bool map_open(void) { return hk.panel_n > 0; }

// The menu is open once the panel's next is no longer the chain it found.
static bool menu_open(void)
{
    return g_panel_last_button != NULL && g_panel_last_button->next != NULL &&
           g_panel_last_button->next != prev_next;
}

// ------------------------------------------------------------------------------ the starts

static FONT *f_one;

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

static void fonts_identity(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 5);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
}

// Every module the functions touch at its program image, in virtual time at 0 on the fixed clock
// with the observer, the log empty, the schedule empty. [maintenance #389]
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
    input_test_observe(NULL, NULL);
    tick_reset();
    tick_set_pause_box(gui_pause_box);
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
    memset(&hk, 0, sizeof hk);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    acts_n = 0;
    opened = false;
    open_fn = NULL;
    recorder = NULL;
    prev_next = NULL;
#ifndef SPACE_NAVMAP_EXITS
    snap_n = 0;
#endif
    events_subscribe(on_event, NULL);
    g_rand.seed = SEED;
    return true;
}

// The plain pattern.
static uint8_t pat3(int x, int y) { return (uint8_t)((3 * x + 7 * y) & 0xFF); }

// The plain start: a 320 x 200 target of pat3 current, no erase buffer ([DR-1.0.1 #156] or one of
// erase_size bytes and n_erase records), every update flag clear; the ship at sys (1440, -1152),
// the marker's colour 5, nav_blink_tick 0.
static void plain_begin_with(int32_t erase_size, int16_t n_erase)
{
    if (!start()) {
        exit(98);
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, erase_size, n_erase, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            tgt->bits[y * W + x] = pat3(x, y);
        }
    }
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
    g_world.dgroup.ship_obj.pos.sys_x = 1440;
    g_world.dgroup.ship_obj.pos.sys_y = -1152;
    g_sf3.nav_marker_color = 5;
    g_world.nav_blink_tick = 0;
}

static void plain_begin(void) { plain_begin_with(0, 0); }

// [DR-1.0.1 #156] The layout L (CP_156 §4): planet i at its sys, in colour 30h + i.
static const int32_t layout[8][2] = {{1280, 0},    {0, 1600},     {-1950, 0},     {0, -1930},
                                     {3000, 1000}, {-3000, 6500}, {-7700, -2000}, {9000, -10300}};

static void layout_set(void)
{
    for (int i = 0; i < 8; i++) {
        PLANET *p = &g_world.dgroup.planets[i];
        p->pos.sys_x = layout[i][0];
        p->pos.sys_y = layout[i][1];
        p->color = (int16_t)(0x30 + i);
    }
}

// A point found (sys_x, sys_y) with its name "POINTnn".
static void poi_set(int i, int32_t sys_x, int32_t sys_y)
{
    MAP_POI *p = &g_world.game.pois[i];
    p->pos.x = 77;
    p->pos.sys_x = sys_x;
    p->pos.sys_y = sys_y;
    snprintf(p->name, sizeof p->name, "POINT%02d", i);
}

// [DR-1.0.1 #156] SP's status panel image: 6 x 4 unpacked, pixel i A0h + i (MSH: packed size, id,
// width, height, flags, pixels).
static uint8_t sp_img[9 + 24] = {0, 0, 0, 0, 6, 0, 4, 0, 0};

// [DR-1.0.1 #156] SP's start: the plain start with an erase buffer of 1,024 bytes and 10 records,
// saving 7, the identity font, the image, the 8 planets' names.
#ifndef SPACE_NAVMAP_EXITS
// [DR-1.0.1 #163] The speed sp_ref prints (CP_163 D-6; the exits build draws no reference).
static const char *sp_speed = "0";
#endif

static void sp_begin(void)
{
    plain_begin_with(0x400, 10);
    fonts_identity();
    for (int i = 0; i < 24; i++) {
        sp_img[9 + i] = (uint8_t)(0xA0 + i);
    }
    g_sf3.status_panel_image = sp_img;
    g_drawbuf_erase_enabled = 7;
#ifndef SPACE_NAVMAP_EXITS
    sp_speed = "0"; // [DR-1.0.1 #163]
#endif
    for (int i = 0; i < 8; i++) {
        snprintf(g_world.dgroup.planets[i].name, sizeof g_world.dgroup.planets[i].name, "%s",
                 planet_names[i]);
    }
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// The sandbox's pattern.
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

static DRAWBUF *ref; // the expected pictures are drawn here
static uint8_t *clearvw;
static uint8_t strip_ref[5][SW * SH]; // clearvw alone, then under inner, outer, system, pnt
#ifndef SPACE_NAVMAP_EXITS
static size_t live_before; // the blocks before the run (the exits build reads none)
#endif

enum { STRIP_ALONE, STRIP_INNER, STRIP_OUTER, STRIP_SYSTEM, STRIP_PNT };

// An image of the sandbox drawn at (x, y) on the current target.
static void image_at(const char *name, int16_t x, int16_t y)
{
    uint8_t *img = msh_load(name);
    if (img == NULL) {
        exit(98);
    }
    msh_draw(img, x, y);
    mem_free(img, NULL);
}

// The references the cases share, drawn on ref: navwin's pixels, the strips.
static void refs_make(void)
{
    static const char *const labels[4] = {"inner", "outer", "system", "pnt"};
    drawbuf_select(ref);
    fill_spat(ref);
    image_at("navwin", VX1, VY1);
    for (int y = 0; y < VH; y++) {
        memcpy(navwin_px[y], ref->bits + (VY1 + y) * W + VX1, VW);
    }
    msh_draw(clearvw, SX1, 0);
    strip_copy(strip_ref[STRIP_ALONE], ref->bits);
    for (int i = 0; i < 4; i++) {
        msh_draw(clearvw, SX1, 0);
        image_at(labels[i], LX, 0);
        strip_copy(strip_ref[STRIP_INNER + i], ref->bits);
    }
    fill_spat(ref);
    drawbuf_select(tgt);
}

// The sandbox start (CP_155 §4): lib_init(3)'s engine, the identity font, ref and the target
// (SF3's draw buffer with an erase stack of erase_size bytes and n_erase records), the panel of
// sysmenu_load, the save buffer, clearvw, the palette in the DAC, the planets, the ship.
static bool sandbox_begin_with(int32_t erase_size, int16_t n_erase)
{
    if (!start() || !content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    fonts_identity();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    tgt = drawbuf_create(W, H, 0, 0x39, erase_size, n_erase, &pos, &margin);
    if (ref == NULL || tgt == NULL) {
        return false;
    }
    fill_spat(tgt);
    sysmenu_load();
    prev_next = g_panel_last_button->next;
    for (size_t i = 0; i < sizeof save_buf; i++) {
        save_buf[i] = (uint8_t)((i * 11 + 5) & 0xFF);
    }
    g_save_buffer = save_buf;
    clearvw = msh_load("clearvw");
    if (clearvw == NULL) {
        return false;
    }
    g_sf3.view_frame_images[4] = clearvw;
    // [DR-1.0.1 #156] The real panel's image (CP_156 §4), freed by sandbox_end.
    g_sf3.status_panel_image = msh_load("navstat");
    if (g_sf3.status_panel_image == NULL) {
        return false;
    }
    refs_make();
    for (int i = 0; i < 768; i++) {
        g_palette[i] = (uint8_t)((i * 37 + 11) & 0x3F);
    }
    video_set_palette(g_palette);
    memcpy(pal_saved, g_palette, sizeof pal_saved);
    WorldDgroup *d = &g_world.dgroup;
    d->planet_count = 8;
    for (int i = 0; i < 8; i++) {
        snprintf(d->planets[i].name, sizeof d->planets[i].name, "%s", planet_names[i]);
        // [DR-1.0.1 #159] Days, one a step, none due at the clock's date (CP_159 D-13).
        d->planets[i].period_unit = 3;
        d->planets[i].period = 1;
    }
    layout_set();
    d->ship_obj.pos.sys_x = 640;
    d->ship_obj.pos.sys_y = -320;
    d->wild_tick_count = 7;
    g_rand.seed = SEED;
    log_n = 0;
#ifndef SPACE_NAVMAP_EXITS
    live_before = mem_test_live();
#endif
    return true;
}

static bool sandbox_begin(void) { return sandbox_begin_with(0x400, 10); }

// [DR-1.0.1 #156] A group-100 control of id append_id and hotkey append_key appended at the
// chain's end (NV-7; X-5 to X-7 after a scale's redraw: CP_156 D-9).
static int16_t append_id, append_key;
static void chain_append(void)
{
    GADGET *last = g_panel_last_button->next;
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

// The map run with the schedule, open by its first status panel.
static int16_t map_run(void)
{
    open_fn = map_open;
    return navmap_screen();
}

// The menu run with the schedule, open once NAV is chained.
static int16_t menu_run(void)
{
    open_fn = menu_open;
    return nav_menu();
}

#ifndef SPACE_NAVMAP_EXITS

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// ------------------------------------------------------------------------------ timed clicks

static void at_mouse(uint64_t at, uint8_t button, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, button, x, y, 0};
    at_input(at, in);
}

// A left click at (x, y): the press at the step, the release half a step later.
static void at_click(int step, int16_t x, int16_t y)
{
    at_mouse((uint64_t)step * STEP, 0, true, x, y);
    at_mouse((uint64_t)step * STEP + STEP / 2, 0, false, x, y);
}

// ------------------------------------------------------------------------------ the snapshots

// NAV2's sixth control, EXIT (btn_load's chain ends at the file's last record): the real
// navmap_hotspots_create's last.
static GADGET *nav2_last(void)
{
    GADGET *g = g_panel_last_button->next;
    for (int i = 0; i < 5 && g != NULL; i++) {
        g = g->next;
    }
    return g;
}

// [DR-1.0.1 #156] What an at_call snapshot sees (CP_156 D-9): the picture, the marker's
// background, the hotspots after NAV2's sixth control with their ids and places, and whether each
// has the shape navmap_hotspots_create gives (type 1, 6 x 5, flags 80h, state 1, group 100,
// hotkey 0).
enum { SNAP_MAX = 6, HOTS_MAX = 16 };
typedef struct Snap {
    uint8_t pic[W * H];
    int16_t under;
    int n_hots;
    int16_t hot_id[HOTS_MAX], hot_x[HOTS_MAX], hot_y[HOTS_MAX];
    bool hots_shape_ok;
} Snap;
static Snap snaps[SNAP_MAX];

static void snap(void)
{
    if (snap_n >= SNAP_MAX) {
        snap_n++;
        return;
    }
    Snap *s = &snaps[snap_n++];
    memcpy(s->pic, tgt->bits, sizeof s->pic);
    s->under = g_sf3.nav_marker_under;
    s->n_hots = 0;
    s->hots_shape_ok = true;
    GADGET *last = nav2_last();
    for (GADGET *g = last != NULL ? last->next : NULL; g != NULL; g = g->next) {
        if (s->n_hots < HOTS_MAX) {
            s->hot_id[s->n_hots] = g->id;
            s->hot_x[s->n_hots] = g->x;
            s->hot_y[s->n_hots] = g->y;
        }
        const GUI_BUTTON *rec = g->data;
        s->hots_shape_ok = s->hots_shape_ok && g->type == 1 && g->w == 6 && g->h == 5 &&
                           g->flags == 0x80 && g->state == 1 && rec != NULL && rec->group == 100 &&
                           rec->hotkey == 0;
        s->n_hots++;
    }
}

// [DR-1.0.1 #156] The controls after NAV2's sixth: the real hotspots.
static int chain_hots(void)
{
    GADGET *last = nav2_last();
    int n = 0;
    for (GADGET *g = last != NULL ? last->next : NULL; g != NULL; g = g->next) {
        n++;
    }
    return n;
}

// ------------------------------------------------------------------------------ the checks

// The log's i-th entry as text: "name*N" for a repeat.
static const char *entry(size_t i, char *buf, size_t size)
{
    if (log_reps[i] > 1) {
        snprintf(buf, size, "%s*%d", log_names[i], log_reps[i]);
    } else {
        snprintf(buf, size, "%s", log_names[i]);
    }
    return buf;
}

static void log_dump(void)
{
    char buf[LOG_NAME + 16];
    fprintf(stderr, "the log (%zu entries):\n", log_n);
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "  %zu %s (%d)\n", i, entry(i, buf, sizeof buf), log_colors[i]);
    }
}

// The log equal to want's n entries; the log on stderr if not.
static bool log_is(const char *const *want, size_t n)
{
    char buf[LOG_NAME + 16];
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = is(entry(i, buf, sizeof buf), want[i]);
    }
    if (!ok) {
        fprintf(stderr, "want %zu entries:\n", n);
        for (size_t i = 0; i < n; i++) {
            fprintf(stderr, "  %zu %s\n", i, want[i]);
        }
        log_dump();
    }
    return ok;
}

#define LOG_IS(want) log_is((want), COUNT(want))

// The calls of name, repeats included.
static int log_count(const char *name)
{
    int c = 0;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        c += is(log_names[i], name) ? log_reps[i] : 0;
    }
    return c;
}

// The colour a line was drawn in, or NO_COLOR when it was not printed.
static int line_color(const char *text)
{
    char want[LOG_NAME];
    snprintf(want, sizeof want, "line: %s", text);
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        if (is(log_names[i], want)) {
            return log_colors[i];
        }
    }
    return NO_COLOR;
}

// The opening's names (O) (CP_155 §4; [DR-1.0.1 #156] the real drawers log only speed_text, a
// redraw nothing: CP_156 D-9; [DR-1.0.1 #159] the planets' loop nothing: CP_159 D-13;
// [DR-1.0.1 #163] speed_text nothing: none, CP_163 D-6).
#define LOG_IS_O8() log_is(NULL, 0)

// The pixel of the navwin view at a screen point.
static uint8_t navwin_at(int x, int y) { return navwin_px[y - VY1][x - VX1]; }

// The strip of a picture equals reference r.
static bool strip_of_is(const uint8_t *bits, int r)
{
    uint8_t got[SW * SH];
    strip_copy(got, bits);
    return memcmp(got, strip_ref[r], SW * SH) == 0;
}

// The target's strip now equals reference r.
static bool strip_now_is(int r)
{
    uint8_t now[SW * SH];
    strip_copy(now, tgt->bits);
    return memcmp(now, strip_ref[r], SW * SH) == 0;
}

// [DR-1.0.1 #163] The strip painted EEh, and whether it still is (CP_163 D-5).
static void strip_paint(void)
{
    for (int y = 0; y < SH; y++) {
        memset(tgt->bits + y * W + SX1, 0xEE, SW);
    }
}

static bool strip_painted(void)
{
    for (int y = 0; y < SH; y++) {
        for (int x = 0; x < SW; x++) {
            if (tgt->bits[y * W + SX1 + x] != 0xEE) {
                return false;
            }
        }
    }
    return true;
}

// The first differing pixel of two pictures on stderr; true when they are equal.
static bool pictures_equal(const char *what, const uint8_t *got, const uint8_t *want)
{
    for (int i = 0; i < W * H; i++) {
        if (got[i] != want[i]) {
            fprintf(stderr, "%s: (%d, %d) is %02Xh, want %02Xh\n", what, i % W, i / W, got[i],
                    want[i]);
            return false;
        }
    }
    return true;
}

// The panel as button_panel_redraw and then chain draw it, on ref (which the caller filled).
static void ref_panel(GADGET *chain)
{
    drawbuf_select(ref);
    GADGET *keep = g_panel_last_button->next;
    g_panel_last_button->next = NULL;
    button_panel_redraw();
    g_panel_last_button->next = keep;
    if (chain != NULL) {
        gui_redraw_buttons(chain);
    }
    drawbuf_select(tgt);
}

// A fresh copy of a .BTN chain drawn on ref.
static void ref_chain(const char *name)
{
    GADGET *chain = btn_load(name);
    drawbuf_select(ref);
    gui_redraw_buttons(chain);
    drawbuf_select(tgt);
    gui_controls_free(chain);
}

// NAVWIN.MPL over the saved palette, colours 0-63 from the saved copy: the map's palette.
static void map_palette(uint8_t *out)
{
    memcpy(out, pal_saved, 768);
    char path[1024];
    snprintf(path, sizeof path, "%s/ART/NAVWIN.MPL", game_dir());
    size_t n = 0;
    uint8_t *mpl = host_load_file(path, &n);
    if (mpl == NULL || n < 2) {
        exit(98);
    }
    size_t first = mpl[0];
    size_t last = mpl[1];
    size_t bytes = (last - first + 1) * 3;
    if (bytes > n - 2) {
        bytes = n - 2;
    }
    if (first * 3 + bytes > 768) {
        bytes = 768 - first * 3;
    }
    memcpy(out + first * 3, mpl + 2, bytes);
    host_free(mpl);
    memcpy(out, pal_saved, 64 * 3);
}

// One cycle of the map's palette (CP_155 C-2): 65-255 take 64-254, 64 the old 254.
static void cycle_once(uint8_t *p)
{
    uint8_t t[3];
    memcpy(t, p + 254 * 3, 3);
    memmove(p + 65 * 3, p + 64 * 3, 191 * 3);
    memcpy(p + 64 * 3, t, 3);
}

// [DR-1.0.1 #157] The stream after n draws from SEED (Borland's generator; CP_157 D-6): a course
// set on closing draws 1 or 5 numbers (9 needs an error above 40, which SEED's r 17 never gives).
static uint32_t seed_after(int n)
{
    switch (n) {
    case 0:
        return SEED;
    case 1:
        return 0x16725896u;
    case 5:
        return 0xA425CD72u;
    default:
        return 0;
    }
}

// What every screen case ends with: the stream after the draws the case expects ([DR-1.0.1 #157]
// a course's: CP_157 D-6), every block freed, clearvw and [DR-1.0.1 #156] navstat freed.
static void sandbox_end(int *utest_result, int draws)
{
    EXPECT_EQ(N(seed_after(draws)), N(g_rand.seed));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    mem_free(clearvw, NULL);
    clearvw = NULL;
    g_sf3.view_frame_images[4] = NULL;
    mem_free(g_sf3.status_panel_image, NULL);
    g_sf3.status_panel_image = NULL;
}

#define SANDBOX_END() sandbox_end(utest_result, 0)
// [DR-1.0.1 #157] A case whose course drew n numbers (CP_157 D-6).
#define SANDBOX_END_DRAWS(n) sandbox_end(utest_result, (n))

// [DR-1.0.1 #157] The course the real setters leave (CP_157 D-6): with a target, one leg from 0,
// the name, both waypoints the target's six fields, the cells + (108, 778) on waypoint 0 and
// + (-283, 349) on waypoint 1 when narrow (SEED's draws 2-5); without one (NULL), no course and
// "None".
static const int32_t NARROW_CELLS[2][2] = {{108, 778}, {-283, 349}};

static void course_check(int *utest_result, const SPACE_POS *target, const char *name, bool narrow)
{
    const WorldDgroup *d = &g_world.dgroup;
    if (target == NULL) {
        EXPECT_EQ(N(0), N(d->route_legs));
        EXPECT_STREQ("None", d->destination_name);
        return;
    }
    EXPECT_EQ(N(1), N(d->route_legs));
    EXPECT_EQ(N(0), N(d->route_leg));
    EXPECT_STREQ(name, d->destination_name);
    for (int i = 0; i < 2; i++) {
        const SPACE_POS *w = &d->route[i];
        int32_t dx = narrow ? NARROW_CELLS[i][0] : 0;
        int32_t dy = narrow ? NARROW_CELLS[i][1] : 0;
        EXPECT_EQ(N(target->x), N(w->x));
        EXPECT_EQ(N(target->y), N(w->y));
        EXPECT_EQ(N(target->cell_x + dx), N(w->cell_x));
        EXPECT_EQ(N(target->cell_y + dy), N(w->cell_y));
        EXPECT_EQ(N(target->sys_x), N(w->sys_x));
        EXPECT_EQ(N(target->sys_y), N(w->sys_y));
    }
}

#define COURSE_CHECK(target, name, narrow) course_check(utest_result, (target), (name), (narrow))

// [DR-1.0.1 #157] A waypoint of the six fields.
static SPACE_POS pos6(int32_t x, int32_t y, int32_t cell_x, int32_t cell_y, int32_t sys_x,
                      int32_t sys_y)
{
    SPACE_POS p = {x, y, cell_x, cell_y, sys_x, sys_y};
    return p;
}

// ------------------------------------------------------------------------- DS: the default scale

static int16_t ds(int32_t x, int32_t y)
{
    plain_begin();
    g_world.dgroup.ship_obj.pos.sys_x = x;
    g_world.dgroup.ship_obj.pos.sys_y = y;
    return navmap_default_scale(&g_world);
}

// DS-1: within 2200 of the sun 1, else 2: each axis, both sides, the diagonal (isqrt 2199, 2201).
UTEST(navmap, DS_1_radius)
{
    EXPECT_EQ(1, ds(0, 0));
    EXPECT_EQ(1, ds(2199, 0));
    EXPECT_EQ(2, ds(2200, 0));
    EXPECT_EQ(2, ds(0, -2200));
    EXPECT_EQ(1, ds(1555, 1555));
    EXPECT_EQ(2, ds(1556, 1556));
}

// DS-2: the squares and the sum wrap at 32 bits (LXMUL@'s low half, unsigned into isqrt_long).
UTEST(navmap, DS_2_wrap)
{
    EXPECT_EQ(2, ds(46341, 0));
    EXPECT_EQ(1, ds(65536, 0));
    EXPECT_EQ(1, ds(46341, 46341));
}

// DS-3: the World it is given, not g_world (TA-1.0.1.6 §4.6's w row).
UTEST(navmap, DS_3_reads_w)
{
    static World w;
    plain_begin();
    memset(&w, 0, sizeof w);
    g_world.dgroup.ship_obj.pos.sys_x = 5000;
    EXPECT_EQ(1, navmap_default_scale(&w));
    w.dgroup.ship_obj.pos.sys_x = 5000;
    EXPECT_EQ(2, navmap_default_scale(&w));
}

// --------------------------------------------------------------------------- PC: the cycling

static void pal_pattern(void)
{
    for (int i = 0; i < 768; i++) {
        g_palette[i] = (uint8_t)((i * 37 + 11) & 0x3F);
    }
}

// PC-1: one call: 0-63 kept, 64 the old 254, 65-255 the old 64-254 (the 23Dh bytes reach colour
// 255), the DAC the palette.
UTEST(navmap, PC_1_once)
{
    plain_begin();
    pal_pattern();
    uint8_t old[768];
    memcpy(old, g_palette, sizeof old);
    navmap_cycle_palette();
    EXPECT_EQ(0, memcmp(g_palette, old, 64 * 3));
    EXPECT_EQ(0, memcmp(g_palette + 64 * 3, old + 254 * 3, 3));
    EXPECT_EQ(0, memcmp(g_palette + 65 * 3, old + 64 * 3, 191 * 3));
    EXPECT_EQ(0, memcmp(g_palette + 255 * 3, old + 254 * 3, 3));
    EXPECT_EQ(0, memcmp(host_dac(), g_palette, 768));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
}

// PC-2: two calls: 64 the old 253, 65 the old 254, 254 the old 252, 255 the old 253.
UTEST(navmap, PC_2_twice)
{
    plain_begin();
    pal_pattern();
    uint8_t old[768];
    memcpy(old, g_palette, sizeof old);
    navmap_cycle_palette();
    navmap_cycle_palette();
    EXPECT_EQ(0, memcmp(g_palette, old, 64 * 3));
    EXPECT_EQ(0, memcmp(g_palette + 64 * 3, old + 253 * 3, 3));
    EXPECT_EQ(0, memcmp(g_palette + 65 * 3, old + 254 * 3, 3));
    EXPECT_EQ(0, memcmp(g_palette + 254 * 3, old + 252 * 3, 3));
    EXPECT_EQ(0, memcmp(g_palette + 255 * 3, old + 253 * 3, 3));
}

// ------------------------------------------------------------------------------ BL: the blink

static bool bitmap_is_pattern(void)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            if (tgt->bits[y * W + x] != pat3(x, y)) {
                return false;
            }
        }
    }
    return true;
}

// Every pixel the pattern's but (x, y), which is c.
static bool bitmap_is_pattern_but(int x, int y, uint8_t c)
{
    if (tgt->bits[y * W + x] != c) {
        return false;
    }
    tgt->bits[y * W + x] = pat3(x, y);
    bool ok = bitmap_is_pattern();
    tgt->bits[y * W + x] = c;
    return ok;
}

// BL-1: count 24 (no blink): a negative scale reads the pixel under the marker by the truncating
// quotient (floor would give rows 82 and 80), 0 the centre; nothing written, the tick kept.
UTEST(navmap, BL_1_under)
{
    static const struct {
        int16_t scale;
        int x, y;
    } rows[4] = {{-1, 133, 111}, {-2, 96, 81}, {-3, 93, 79}, {0, 88, 75}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        g_world.dgroup.wild_tick_count = 24;
        navmap_blink_ship(rows[i].scale);
        EXPECT_EQ(N(pat3(rows[i].x, rows[i].y)), N(g_sf3.nav_marker_under));
        EXPECT_EQ(N(0), N(g_world.nav_blink_tick));
        EXPECT_TRUE(bitmap_is_pattern());
        EXPECT_EQ(N(5), N(g_sf3.nav_marker_color));
    }
}

// BL-2: scale 1 at (133, 111): every 25th count later than the tick plots, and the tick takes it.
UTEST(navmap, BL_2_period)
{
    static const struct {
        uint32_t tick, count;
        bool plotted;
        uint32_t after;
    } rows[6] = {{0, 25, true, 25},   {0, 24, false, 0},  {0, 26, false, 0},
                 {25, 25, false, 25}, {25, 50, true, 50}, {0, 0, false, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        g_world.nav_blink_tick = rows[i].tick;
        g_world.dgroup.wild_tick_count = rows[i].count;
        navmap_blink_ship(1);
        EXPECT_EQ(N(rows[i].after), N(g_world.nav_blink_tick));
        if (rows[i].plotted) {
            EXPECT_TRUE(bitmap_is_pattern_but(133, 111, 0x0F));
        } else {
            EXPECT_TRUE(bitmap_is_pattern());
        }
    }
}

// BL-3: Borland's signed long modulo and a signed compare with the tick.
UTEST(navmap, BL_3_signed)
{
    static const struct {
        uint32_t tick, count;
        bool plotted;
    } rows[4] = {{0xFFFFFFFFu, 25, true},
                 {0x80000000u, 0x80000017u, true},
                 {0, 0x80000017u, false},
                 {0x80000000u, 0x80000002u, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        g_world.nav_blink_tick = rows[i].tick;
        g_world.dgroup.wild_tick_count = rows[i].count;
        navmap_blink_ship(1);
        if (rows[i].plotted) {
            EXPECT_TRUE(bitmap_is_pattern_but(133, 111, 0x0F));
            EXPECT_EQ(N(rows[i].count), N(g_world.nav_blink_tick));
        } else {
            EXPECT_TRUE(bitmap_is_pattern());
            EXPECT_EQ(N(rows[i].tick), N(g_world.nav_blink_tick));
        }
    }
}

// The update records hold (x1, y1)-(x2, y2) flagged.
static bool dirty_has(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    for (int i = 0; i < tgt->n_update; i++) {
        const DRAWBUF_UPDATE *u = &tgt->update[i];
        if (u->flag != 0 && u->r.x1 == x1 && u->r.y1 == y1 && u->r.x2 == x2 && u->r.y2 == y2) {
            return true;
        }
    }
    return false;
}

// BL-4: white toggles with the saved colour: 0Fh gives the colour under, another gives 0Fh; the
// pixel and the rectangle (x - 1, y - 1)-(x, y) dirty.
UTEST(navmap, BL_4_toggle)
{
    static const struct {
        int16_t color, under, want;
    } rows[3] = {{0x0F, 0x23, 0x23}, {0x23, 0x11, 0x0F}, {5, 0x11, 0x0F}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        g_world.dgroup.wild_tick_count = 25;
        g_sf3.nav_marker_color = rows[i].color;
        g_sf3.nav_marker_under = rows[i].under;
        navmap_blink_ship(1);
        EXPECT_EQ(N(rows[i].want), N(g_sf3.nav_marker_color));
        EXPECT_TRUE(bitmap_is_pattern_but(133, 111, (uint8_t)rows[i].want));
        EXPECT_TRUE(dirty_has(132, 110, 133, 111));
    }
}

// BL-5: the window by the 16-bit quotients on scale 1: |q_x| 73 / 74, |q_y| 60 / 61, both signs;
// the tick taken in or out of it.
UTEST(navmap, BL_5_window)
{
    static const struct {
        int32_t x, y;
        bool plotted;
        int px, py;
    } rows[8] = {{2336, 0, true, 161, 75},  {2368, 0, false, 0, 0},  {-2367, 0, true, 15, 75},
                 {-2368, 0, false, 0, 0},   {0, 1920, true, 88, 15}, {0, 1952, false, 0, 0},
                 {0, -1951, true, 88, 135}, {0, -1952, false, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        g_world.dgroup.ship_obj.pos.sys_x = rows[i].x;
        g_world.dgroup.ship_obj.pos.sys_y = rows[i].y;
        g_world.dgroup.wild_tick_count = 25;
        navmap_blink_ship(1);
        EXPECT_EQ(N(25), N(g_world.nav_blink_tick));
        if (rows[i].plotted) {
            EXPECT_TRUE(bitmap_is_pattern_but(rows[i].px, rows[i].py, 0x0F));
        } else {
            EXPECT_TRUE(bitmap_is_pattern());
            EXPECT_EQ(N(5), N(g_sf3.nav_marker_color));
        }
    }
}

// BL-6: the low words: 65536 gives 0 (plotted at the centre); 32768 gives 8000h, which stays
// negative and passes: the colour toggles, the write lands off the bitmap and is dropped.
UTEST(navmap, BL_6_low_word)
{
    plain_begin();
    g_world.dgroup.ship_obj.pos.sys_x = 2097152;
    g_world.dgroup.ship_obj.pos.sys_y = 0;
    g_world.dgroup.wild_tick_count = 25;
    navmap_blink_ship(1);
    EXPECT_TRUE(bitmap_is_pattern_but(88, 75, 0x0F));

    plain_begin();
    g_world.dgroup.ship_obj.pos.sys_x = 1048576;
    g_world.dgroup.ship_obj.pos.sys_y = 0;
    g_world.dgroup.wild_tick_count = 25;
    navmap_blink_ship(1);
    EXPECT_EQ(N(0x0F), N(g_sf3.nav_marker_color));
    EXPECT_TRUE(bitmap_is_pattern());
}

// BL-7: a positive scale reads nothing.
UTEST(navmap, BL_7_no_read)
{
    plain_begin();
    g_sf3.nav_marker_under = 0x23;
    g_world.dgroup.wild_tick_count = 24;
    navmap_blink_ship(1);
    EXPECT_EQ(N(0x23), N(g_sf3.nav_marker_under));
}

// ------------------------------------------------- [DR-1.0.1 #156] the drawers' points (C-1, C-6)

// The points of interest P (CP_156 §4): 0, 3 and 14 plotted, 7 and 9 found but with one
// coordinate 0, the others empty.
static void pois_p(void)
{
    poi_set(0, 2560, -1280);
    poi_set(3, -300, 300);
    poi_set(7, 0, 512);
    poi_set(9, 512, 0);
    poi_set(14, -2600, 2600);
}

// L's planets at their own scale (0-3 INNER by 32, 4-7 OUTER by 180) and at SYSTEM's (256), by
// truncating division (CP_156 §4: floor would give planet 2 x 27 on INNER); a hotspot is its
// point less (3, 2).
static const int16_t pts_own[8][2] = {{128, 75}, {88, 25}, {28, 75}, {88, 135},
                                      {104, 70}, {72, 39}, {46, 86}, {138, 132}};
static const int16_t pts_sys[8][2] = {{93, 75}, {88, 69}, {81, 75}, {88, 82},
                                      {99, 72}, {77, 50}, {58, 82}, {123, 115}};
// P's 15 hotspots on scale 4, each as the point it stands for (its place plus (3, 2)): 0 (98, 80),
// 3 (87, 74), 7 (88, 73), 9 (90, 75), 14 (78, 65), the empty ones the centre.
static const int16_t pts_poi[15][2] = {{98, 80}, {88, 75}, {88, 75}, {87, 74}, {88, 75},
                                       {88, 75}, {88, 75}, {88, 73}, {88, 75}, {90, 75},
                                       {88, 75}, {88, 75}, {88, 75}, {88, 75}, {78, 65}};

// ----------------------------------------------- [DR-1.0.1 #156] DP, DA, DO, SE: the plain plots

// The expected picture: the plain pattern with the listed changes.
static uint8_t want_pic[W * H];

static void want_reset(void)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            want_pic[y * W + x] = pat3(x, y);
        }
    }
}

static void want_px(int x, int y, uint8_t c)
{
    if (x >= 0 && x < W && y >= 0 && y < H) {
        want_pic[y * W + x] = c;
    }
}

// A box at (x, y): its 16 outline pixels.
static void want_box(int x, int y, uint8_t c)
{
    for (int d = -2; d <= 2; d++) {
        want_px(x + d, y - 2, c);
        want_px(x + d, y + 2, c);
        want_px(x - 2, y + d, c);
        want_px(x + 2, y + d, c);
    }
}

// The target equals the expected picture, and nothing was logged or drawn from the stream.
static bool plain_result(const char *what)
{
    return pictures_equal(what, tgt->bits, want_pic) && log_n == 0 && g_rand.seed == SEED;
}

// DP-1: the planet's pixel by 32, 180, 256 in the colour set before, its rectangle dirty.
UTEST(navmap, DP_1_scales)
{
    static const struct {
        int16_t scale;
        int x, y;
    } rows[3] = {{0, 98, 95}, {1, 89, 78}, {2, 89, 77}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        PLANET p;
        memset(&p, 0, sizeof p);
        p.pos.sys_x = 320;
        p.pos.sys_y = -640;
        gfx_set_color(0x33);
        navmap_draw_planet(&p, rows[i].scale);
        want_reset();
        want_px(rows[i].x, rows[i].y, 0x33);
        EXPECT_TRUE(plain_result("DP-1"));
        EXPECT_TRUE(dirty_has((int16_t)(rows[i].x - 1), (int16_t)(rows[i].y - 1),
                              (int16_t)rows[i].x, (int16_t)rows[i].y));
        EXPECT_EQ(N(0x33), N(g_gfx_color));
    }
}

// DP-2: truncation (-33 / 32 is -1, floor -2), the quotient's low word (65546 gives 10), and
// 8000h off the bitmap (nothing written, no sanitizer report).
UTEST(navmap, DP_2_quotients)
{
    static const struct {
        int32_t x, y;
        int px, py;
        bool drawn;
    } rows[3] = {
        {-33, 33, 87, 74, true}, {2097152 + 320, 0, 98, 75, true}, {0, 1048576, 0, 0, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        PLANET p;
        memset(&p, 0, sizeof p);
        p.pos.sys_x = rows[i].x;
        p.pos.sys_y = rows[i].y;
        gfx_set_color(0x33);
        navmap_draw_planet(&p, 0);
        want_reset();
        if (rows[i].drawn) {
            want_px(rows[i].px, rows[i].py, 0x33);
        }
        EXPECT_TRUE(plain_result("DP-2"));
    }
}

// The sun's pixel and L's planets [first, end) at pts in colours 30h + i.
static void want_planets(int first, int end, const int16_t (*pts)[2])
{
    want_px(88, 75, 0x0E);
    for (int i = first; i < end; i++) {
        want_px(pts[i][0], pts[i][1], (uint8_t)(0x30 + i));
    }
}

// DA-1: the three ranges the map draws: the sun and only those planets at their own or SYSTEM
// points; the sun's and the last planet's rectangles dirty; the colour the last planet's.
UTEST(navmap, DA_1_ranges)
{
    static const struct {
        int16_t first, end, scale;
        bool own;
        int16_t color;
    } rows[3] = {{0, 4, 0, true, 0x33}, {4, 8, 1, true, 0x37}, {0, 8, 2, false, 0x37}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        layout_set();
        navmap_draw_planets(rows[i].first, rows[i].end, rows[i].scale);
        const int16_t (*pts)[2] = rows[i].own ? pts_own : pts_sys;
        want_reset();
        want_planets(rows[i].first, rows[i].end, pts);
        EXPECT_TRUE(plain_result("DA-1"));
        EXPECT_TRUE(dirty_has(87, 74, 88, 75));
        int last = rows[i].end - 1;
        EXPECT_TRUE(dirty_has((int16_t)(pts[last][0] - 1), (int16_t)(pts[last][1] - 1),
                              pts[last][0], pts[last][1]));
        EXPECT_EQ(N(rows[i].color), N(g_gfx_color));
    }
}

// DA-2: an empty range draws the sun alone (colour 0Eh); end - 1 is drawn, end not.
UTEST(navmap, DA_2_bounds)
{
    plain_begin();
    layout_set();
    navmap_draw_planets(3, 3, 0);
    want_reset();
    want_planets(0, 0, pts_own);
    EXPECT_TRUE(plain_result("DA-2 empty"));
    EXPECT_EQ(N(0x0E), N(g_gfx_color));

    plain_begin();
    layout_set();
    navmap_draw_planets(3, 4, 0);
    want_reset();
    want_planets(3, 4, pts_own);
    EXPECT_TRUE(plain_result("DA-2 one"));
}

// DA-3: the colour is the planet's word (its low byte drawn); a later planet wins an overlap; a
// planet at the centre over the sun.
UTEST(navmap, DA_3_colour_order)
{
    plain_begin();
    layout_set();
    g_world.dgroup.planets[0].color = 0x0133;
    navmap_draw_planets(0, 1, 0);
    want_reset();
    want_px(88, 75, 0x0E);
    want_px(128, 75, 0x33);
    EXPECT_TRUE(plain_result("DA-3 word"));
    EXPECT_EQ(N(0x0133), N(g_gfx_color));

    plain_begin();
    layout_set();
    g_world.dgroup.planets[1].pos.sys_x = 1280;
    g_world.dgroup.planets[1].pos.sys_y = 0;
    navmap_draw_planets(0, 2, 0);
    want_reset();
    want_px(88, 75, 0x0E);
    want_px(128, 75, 0x31);
    EXPECT_TRUE(plain_result("DA-3 overlap"));

    plain_begin();
    layout_set();
    g_world.dgroup.planets[0].pos.sys_x = 0;
    navmap_draw_planets(0, 1, 0);
    want_reset();
    want_px(88, 75, 0x30);
    EXPECT_TRUE(plain_result("DA-3 centre"));
}

// The sun and P's three plotted points (DO-1).
static void want_pois(void)
{
    want_px(88, 75, 0x0E);
    want_px(98, 80, 0x09);
    want_px(87, 74, 0x09);
    want_px(78, 65, 0x09);
}

// DA-4: scale 3 and 4 draw the points of interest in place of the planets.
UTEST(navmap, DA_4_pois)
{
    static const int16_t scales[2] = {3, 4};
    for (size_t i = 0; i < COUNT(scales); i++) {
        plain_begin();
        layout_set();
        pois_p();
        navmap_draw_planets((int16_t)(i == 0 ? 4 : 0), 8, scales[i]);
        want_reset();
        want_pois();
        EXPECT_TRUE(plain_result("DA-4"));
        EXPECT_EQ(N(9), N(g_gfx_color));
    }
}

// DO-1: the sun, then the points with both coordinates nonzero (0, 3, 14; not 7, 9) by 256 in
// colour 9; the last one's rectangle dirty.
UTEST(navmap, DO_1_points)
{
    plain_begin();
    pois_p();
    navmap_draw_pois(g_world.game.pois);
    want_reset();
    want_pois();
    EXPECT_TRUE(plain_result("DO-1"));
    EXPECT_TRUE(dirty_has(87, 74, 88, 75));
    EXPECT_TRUE(dirty_has(77, 64, 78, 65));
    EXPECT_EQ(N(9), N(g_gfx_color));
}

// DO-2: no point: the sun alone, the colour 9.
UTEST(navmap, DO_2_none)
{
    plain_begin();
    navmap_draw_pois(g_world.game.pois);
    want_reset();
    want_px(88, 75, 0x0E);
    EXPECT_TRUE(plain_result("DO-2"));
    EXPECT_EQ(N(9), N(g_gfx_color));
}

// One selection row's check: the box in colour c at (x, y) and its rectangle dirty, or nothing
// with the colour kept.
static bool selection_is(const char *what, bool drawn, int x, int y, int16_t c)
{
    want_reset();
    if (!drawn) {
        return plain_result(what) && g_gfx_color == 0x55;
    }
    want_box(x, y, (uint8_t)c);
    return plain_result(what) && g_gfx_color == c &&
           dirty_has((int16_t)(x - 2), (int16_t)(y - 2), (int16_t)(x + 2), (int16_t)(y + 2));
}

typedef struct SelRow {
    int16_t scale;
    int8_t sel; // nav_planet, or nav_poi on scale 4
    bool drawn;
    int x, y;
} SelRow;

static void sel_run(const SelRow *r)
{
    gfx_set_color(0x55);
    if (r->scale == 4) {
        g_sf3.nav_poi = r->sel;
    } else {
        g_sf3.nav_planet = r->sel;
    }
    navmap_draw_selection(r->scale);
}

// SE-1: no selection: the ship's box (colour 4) by 32, 180, 256, and on scale 4 by 256.
UTEST(navmap, SE_1_ship)
{
    static const SelRow rows[4] = {{1, -1, true, 133, 111},
                                   {2, -1, true, 96, 81},
                                   {3, -1, true, 93, 79},
                                   {4, -1, true, 93, 79}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        sel_run(&rows[i]);
        EXPECT_TRUE(selection_is("SE-1", true, rows[i].x, rows[i].y, 4));
    }
}

// SE-2: a planet (colour 0Eh) where the scale shows it: INNER 0-3, OUTER 4-7, SYSTEM all.
UTEST(navmap, SE_2_planets)
{
    static const SelRow rows[8] = {{1, 0, true, 128, 75}, {1, 3, true, 88, 135},
                                   {1, 4, false, 0, 0},   {2, 3, false, 0, 0},
                                   {2, 4, true, 104, 70}, {2, 7, true, 138, 132},
                                   {3, 0, true, 93, 75},  {3, 7, true, 123, 115}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        layout_set();
        sel_run(&rows[i]);
        EXPECT_TRUE(selection_is("SE-2", rows[i].drawn, rows[i].x, rows[i].y, 0x0E));
    }
}

// SE-3: a point on scale 4 by 256 (colour 0Eh), an empty one too (no found test).
UTEST(navmap, SE_3_points)
{
    static const SelRow rows[3] = {
        {4, 0, true, 98, 80}, {4, 14, true, 78, 65}, {4, 5, true, 88, 75}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        pois_p();
        sel_run(&rows[i]);
        EXPECT_TRUE(selection_is("SE-3", true, rows[i].x, rows[i].y, 0x0E));
    }
}

// SE-4: scale 0, and a scale outside 1-4 with a planet selected, draw nothing and keep the colour.
UTEST(navmap, SE_4_nothing)
{
    static const SelRow rows[3] = {{0, -1, false, 0, 0}, {5, 0, false, 0, 0}, {-1, 2, false, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        layout_set();
        sel_run(&rows[i]);
        EXPECT_TRUE(selection_is("SE-4", false, 0, 0, 0));
    }
}

// SE-5: the window on scale 1: |q_x| 73 / 74, |q_y| 60 / 61, both signs; outside, the colour is set
// (4) and nothing drawn.
UTEST(navmap, SE_5_window)
{
    static const struct {
        int32_t x, y;
        bool drawn;
        int px, py;
    } rows[8] = {{2336, 0, true, 161, 75},  {2368, 0, false, 0, 0},  {-2367, 0, true, 15, 75},
                 {-2368, 0, false, 0, 0},   {0, 1920, true, 88, 15}, {0, 1952, false, 0, 0},
                 {0, -1951, true, 88, 135}, {0, -1952, false, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        g_world.dgroup.ship_obj.pos.sys_x = rows[i].x;
        g_world.dgroup.ship_obj.pos.sys_y = rows[i].y;
        gfx_set_color(0x55);
        navmap_draw_selection(1);
        want_reset();
        if (rows[i].drawn) {
            want_box(rows[i].px, rows[i].py, 4);
        }
        EXPECT_TRUE(plain_result("SE-5"));
        EXPECT_EQ(N(4), N(g_gfx_color));
    }
}

// SE-6: q_x 8000h passes the window (CWD/XOR/SUB) and lands off the bitmap: nothing drawn, no
// sanitizer report.
UTEST(navmap, SE_6_low_word)
{
    plain_begin();
    g_world.dgroup.ship_obj.pos.sys_x = 1048576;
    g_world.dgroup.ship_obj.pos.sys_y = 0;
    navmap_draw_selection(1);
    want_reset();
    EXPECT_TRUE(plain_result("SE-6"));
    EXPECT_EQ(N(4), N(g_gfx_color));
}

// ------------------------------------------------------------- [DR-1.0.1 #156] HC: the hotspots

static GADGET hc_last;

// The chain after hc_last: n controls, ids 1Ah up, each of navmap_hotspots_create's shape with
// no label and colour 0, at pts[first + i] less (3, 2), the last one's next NULL.
static bool hc_chain_is(int n, const int16_t (*pts)[2], int first)
{
    int i = 0;
    bool ok = true;
    for (GADGET *g = hc_last.next; g != NULL; g = g->next, i++) {
        const GUI_BUTTON *rec = g->data;
        ok = ok && i < n && g->id == 0x1A + i && g->type == 1 && g->w == 6 && g->h == 5 &&
             g->flags == 0x80 && g->state == 1 && g->color == 0 && rec != NULL &&
             rec->group == 100 && rec->hotkey == 0 && rec->label == NULL;
        if (ok && (g->x != pts[first + i][0] - 3 || g->y != pts[first + i][1] - 2)) {
            fprintf(stderr, "hotspot %d at (%d, %d)\n", i, g->x, g->y);
            ok = false;
        }
    }
    return ok && i == n;
}

// HC-1: scales 1, 2, 3 and 4 after a control with no next: 4, 8 and 15 hotspots at their points
// less (3, 2), two blocks each.
UTEST(navmap, HC_1_scales)
{
    static const struct {
        int16_t scale;
        int n, first;
        const int16_t (*pts)[2];
    } rows[4] = {{1, 4, 0, pts_own}, {2, 4, 4, pts_own}, {3, 8, 0, pts_sys}, {4, 15, 0, pts_poi}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        plain_begin();
        layout_set();
        pois_p();
        memset(&hc_last, 0, sizeof hc_last);
        size_t live = mem_test_live();
        navmap_hotspots_create(&hc_last, rows[i].scale);
        EXPECT_TRUE(hc_chain_is(rows[i].n, rows[i].pts, rows[i].first));
        EXPECT_EQ(N(live + 2 * (size_t)rows[i].n), N(mem_test_live()));
        EXPECT_EQ(N(0), N(log_n));
        gui_controls_free(hc_last.next);
        hc_last.next = NULL;
    }
}

// HC-2: the three controls after last are freed and four made (scale 1); scale 0 frees and makes
// none.
UTEST(navmap, HC_2_free)
{
    plain_begin();
    layout_set();
    memset(&hc_last, 0, sizeof hc_last);
    size_t live = mem_test_live();
    GADGET *tail = &hc_last;
    for (int i = 0; i < 3; i++) {
        tail->next = gui_control_alloc(1);
        ASSERT_TRUE(tail->next != NULL);
        tail = tail->next;
    }
    ASSERT_EQ(N(live + 6), N(mem_test_live()));
    navmap_hotspots_create(&hc_last, 1);
    EXPECT_TRUE(hc_chain_is(4, pts_own, 0));
    EXPECT_EQ(N(live + 8), N(mem_test_live()));
    navmap_hotspots_create(&hc_last, 0);
    EXPECT_TRUE(hc_last.next == NULL);
    EXPECT_EQ(N(live), N(mem_test_live()));
}

// HC-3: the 16-bit sums: q_x 65546 gives 85 + 10, q_y 8000h gives 49h + 8000h.
UTEST(navmap, HC_3_low_word)
{
    plain_begin();
    g_world.dgroup.planets[0].pos.sys_x = 2097152 + 320;
    g_world.dgroup.planets[0].pos.sys_y = 1048576;
    memset(&hc_last, 0, sizeof hc_last);
    navmap_hotspots_create(&hc_last, 1);
    ASSERT_TRUE(hc_last.next != NULL);
    EXPECT_EQ(N(95), N(hc_last.next->x));
    EXPECT_EQ(N(-32695), N(hc_last.next->y));
    gui_controls_free(hc_last.next);
    hc_last.next = NULL;
}

// ------------------------------------------------------------ [DR-1.0.1 #156] SP: the status panel

// The panel's expected picture on ref: the pattern, the image at (ix, iy), then the four lines in
// colour 10h shadowed at (tx, ty), (hx, ty), (tx, ty + 11), (tx, ty + 22). [DR-1.0.1 #163] The
// speed sp_speed ("0" unless the row sets it: CP_163 D-6).

static void sp_ref(int16_t ix, int16_t iy, int16_t tx, int16_t ty, int16_t hx, const char *heading,
                   const char *dest, const char *loc)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
    if (ref == NULL) {
        exit(98);
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            ref->bits[y * W + x] = pat3(x, y);
        }
    }
    msh_draw(sp_img, ix, iy);
    static char line[256];
    snprintf(line, sizeof line, "SPEED: %s", sp_speed);
    text_draw_shadowed(tx, ty, 0x10, line);
    snprintf(line, sizeof line, "HEADING: %s", heading);
    text_draw_shadowed(hx, ty, 0x10, line);
    snprintf(line, sizeof line, "DESTINATION: %s", dest);
    text_draw_shadowed(tx, (int16_t)(ty + 11), 0x10, line);
    snprintf(line, sizeof line, "LOCATION: %s", loc);
    text_draw_shadowed(tx, (int16_t)(ty + 22), 0x10, line);
    drawbuf_select(tgt);
}

// SP-1: at (8, 99): saving off for the image (no record) and on at the end; the image at
// (179, 103) dirty, the lines at (185, 109), (258, 109), (185, 120), (185, 131); the heading 100h
// gives 89; [DR-1.0.1 #163] the speed speed_text's "0", no name logged (CP_163 D-6).
UTEST(navmap, SP_1_panel)
{
    sp_begin();
    g_world.dgroup.ship_obj.heading = 0x100;
    snprintf(g_world.dgroup.destination_name, sizeof g_world.dgroup.destination_name, "TORIL");
    nav_status_panel_draw(8, 99);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
    EXPECT_TRUE(dirty_has(179, 103, 184, 106));
    EXPECT_STREQ("LOCATION: WILDSPACE", g_sprintf_buf);
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    sp_ref(179, 103, 185, 109, 258, "89", "TORIL", "WILDSPACE");
    EXPECT_TRUE(pictures_equal("SP-1", tgt->bits, ref->bits));
}

// SP-2: the places follow (x, y).
UTEST(navmap, SP_2_place)
{
    sp_begin();
    nav_status_panel_draw(20, 50);
    sp_ref(191, 54, 197, 60, 270, "0", "", "WILDSPACE");
    EXPECT_TRUE(pictures_equal("SP-2", tgt->bits, ref->bits));
}

// SP-3: the heading's degrees: the word zero-extended, shifted left 12, divided by 11651.
UTEST(navmap, SP_3_heading)
{
    static const struct {
        int16_t heading;
        const char *text;
    } rows[6] = {{2, "0"},       {3, "1"},      {0x3FF, "359"},
                 {0x400, "359"}, {-1, "23039"}, {-32768, "11519"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        sp_begin();
        g_world.dgroup.ship_obj.heading = rows[i].heading;
        nav_status_panel_draw(8, 99);
        sp_ref(179, 103, 185, 109, 258, rows[i].text, "", "WILDSPACE");
        EXPECT_TRUE(pictures_equal("SP-3", tgt->bits, ref->bits));
    }
}

// SP-4: the docked planet's name while docking is nonzero, else WILDSPACE.
UTEST(navmap, SP_4_location)
{
    static const struct {
        uint8_t docking, planet;
        const char *want;
    } rows[3] = {
        {1, 0, "LOCATION: ANADIA"}, {1, 7, "LOCATION: H'CATHA"}, {0, 3, "LOCATION: WILDSPACE"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        sp_begin();
        g_world.dgroup.docking = rows[i].docking;
        g_world.dgroup.dock_planet = rows[i].planet;
        nav_status_panel_draw(8, 99);
        EXPECT_STREQ(rows[i].want, g_sprintf_buf);
    }
}

// SP-5: a name of 20 and a destination of 90 characters with no NUL, a nonzero byte after each,
// print whole and no further.
UTEST(navmap, SP_5_long_names)
{
    sp_begin();
    WorldDgroup *d = &g_world.dgroup;
    memset(d->planets[0].name, 'Y', sizeof d->planets[0].name);
    d->planets[1].pos.x = 0x41414141;
    memset(d->destination_name, 'D', sizeof d->destination_name);
    d->route_legs = 1;
    d->docking = 1;
    d->dock_planet = 0;
    nav_status_panel_draw(8, 99);
    char y20[21];
    memset(y20, 'Y', 20);
    y20[20] = '\0';
    char d90[91];
    memset(d90, 'D', 90);
    d90[90] = '\0';
    char want[64];
    snprintf(want, sizeof want, "LOCATION: %s", y20);
    EXPECT_STREQ(want, g_sprintf_buf);
    sp_ref(179, 103, 185, 109, 258, "0", d90, y20);
    EXPECT_TRUE(pictures_equal("SP-5", tgt->bits, ref->bits));
}

// [DR-1.0.1 #163] SP-6 (CP_163 §4's SP-5, CP_156 R-1): the speed by the real speed_text: 7 prints
// "SPEED: 7", spelljamming "SPEED: SPELLJAM".
UTEST(navmap, SP_6_speed)
{
    sp_begin();
    g_world.dgroup.ship_obj.speed = 7;
    nav_status_panel_draw(8, 99);
    sp_speed = "7";
    sp_ref(179, 103, 185, 109, 258, "0", "", "WILDSPACE");
    EXPECT_TRUE(pictures_equal("SP-6 speed 7", tgt->bits, ref->bits));
    sp_begin();
    g_world.dgroup.ship_obj.speed = 7;
    g_world.dgroup.ship_obj.spelljamming = 1;
    nav_status_panel_draw(8, 99);
    sp_speed = "SPELLJAM";
    sp_ref(179, 103, 185, 109, 258, "0", "", "WILDSPACE");
    EXPECT_TRUE(pictures_equal("SP-6 spelljam", tgt->bits, ref->bits));
}

// ---------------------------------------------------------------------------- NM: the map

// [DR-1.0.1 #156] The expected view (CP_156 §4): navwin with the scale's objects and the box,
// compared over the view's 160 x 136 pixels.
static uint8_t vref[VH][VW];

static void vref_begin(void) { memcpy(vref, navwin_px, sizeof vref); }

static void vref_px(int x, int y, uint8_t c)
{
    if (x >= VX1 && x < VX1 + VW && y >= VY1 && y < VY1 + VH) {
        vref[y - VY1][x - VX1] = c;
    }
}

static void vref_box(int x, int y, uint8_t c)
{
    for (int d = -2; d <= 2; d++) {
        vref_px(x + d, y - 2, c);
        vref_px(x + d, y + 2, c);
        vref_px(x - 2, y + d, c);
        vref_px(x + 2, y + d, c);
    }
}

// The sun and L's planets [first, end) at pts in colours 30h + i.
static void vref_planets(int first, int end, const int16_t (*pts)[2])
{
    vref_px(88, 75, 0x0E);
    for (int i = first; i < end; i++) {
        vref_px(pts[i][0], pts[i][1], (uint8_t)(0x30 + i));
    }
}

// A picture's view equals vref; the first differing pixel on stderr if not.
static bool view_ref_is(const char *what, const uint8_t *bits)
{
    for (int y = 0; y < VH; y++) {
        for (int x = 0; x < VW; x++) {
            uint8_t got = bits[(VY1 + y) * W + VX1 + x];
            if (got != vref[y][x]) {
                fprintf(stderr, "%s: view (%d, %d) is %02Xh, want %02Xh\n", what, VX1 + x, VY1 + y,
                        got, vref[y][x]);
                return false;
            }
        }
    }
    return true;
}

// The 16 outline pixels of a box at (x, y) are c in a picture.
static bool box_in(const uint8_t *bits, int x, int y, uint8_t c)
{
    for (int d = -2; d <= 2; d++) {
        if (bits[(y - 2) * W + x + d] != c || bits[(y + 2) * W + x + d] != c ||
            bits[(y + d) * W + x - 2] != c || bits[(y + d) * W + x + 2] != c) {
            return false;
        }
    }
    return true;
}

// A snapshot's hotspots: n, ids 1Ah up, at pts[first + i] less (3, 2), of the real shape.
static void hots_check(int *utest_result, const Snap *s, const int16_t (*pts)[2], int first, int n)
{
    ASSERT_EQ(N(n), N(s->n_hots));
    EXPECT_TRUE(s->hots_shape_ok);
    for (int i = 0; i < n && i < HOTS_MAX; i++) {
        EXPECT_EQ(N(0x1A + i), N(s->hot_id[i]));
        EXPECT_EQ(N(pts[first + i][0] - 3), N(s->hot_x[i]));
        EXPECT_EQ(N(pts[first + i][1] - 2), N(s->hot_y[i]));
    }
}

#define HOTS_CHECK(s, pts, first, n) hots_check(utest_result, (s), (pts), (first), (n))

// NM-1: INNER, ESC at frame 1. At speed_text: the map's palette in the DAC, saving 0, NAV2's six
// then the four hotspots chained. [DR-1.0.1 #163] At the panel's sight (the observer, CP_163 D-6):
// the palette and the chain; saving 0 in the middle of the panel no longer shows. At the first call
// after the open the picture: navwin, the panel with STANDARD and NAV2's six, clearvw under inner,
// the ship's box (4) at (108, 85) under the sun and planets 0-3, navstat at (179, 103) with its
// four lines. After: 0, the palette and the DAC back, the view from the save buffer in the target
// and g_screen, [DR-1.0.1 #156] clearvw with the label back over the strip (the real panel ends
// with saving 1, so AD-9's record exists: no scale was drawn since the open), NSPACE chained and
// drawn, no course, no selection.
UTEST(navmap, NM_1_open_close)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    at_call(0, snap);
    at_key(0, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_TRUE(LOG_IS_O8());
    ASSERT_EQ(1, hk.panel_n);
    ASSERT_EQ(1, snap_n);
    uint8_t pal[768];
    map_palette(pal);
    EXPECT_EQ(0, memcmp(hk.pal, pal, 768));
    EXPECT_EQ(0, memcmp(hk.dac, pal, 768));
    static const int16_t ids[10] = {20, 21, 22, 23, 24, 25, 0x1A, 0x1B, 0x1C, 0x1D};
    ASSERT_EQ(N(10), N(hk.n_next));
    for (size_t i = 0; i < 10; i++) {
        EXPECT_EQ(N(ids[i]), N(hk.next_ids[i]));
    }
    EXPECT_EQ(0, memcmp(g_palette, pal_saved, 768));
    EXPECT_EQ(0, memcmp(host_dac(), pal_saved, 768));
    EXPECT_TRUE(view_is_saved(tgt->bits));
    EXPECT_TRUE(view_is_saved(g_screen));
    EXPECT_TRUE(strip_now_is(STRIP_INNER));
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_EQ(N(-1), N(g_sf3.nav_planet));
    EXPECT_EQ(N(-1), N(g_sf3.nav_poi));
    // [DR-1.0.1 #157] No course: the real setters leave no name (CP_157 D-6).
    EXPECT_EQ(N(0), N(g_world.dgroup.route_legs));
    EXPECT_STREQ("", g_world.dgroup.destination_name);
    // The pictures, after the g_screen checks (ref's draws present).
    static uint8_t after[W * H];
    memcpy(after, tgt->bits, sizeof after);
    fill_spat(ref);
    drawbuf_select(ref);
    image_at("navwin", VX1, VY1);
    msh_draw(clearvw, SX1, 0);
    image_at("inner", LX, 0);
    drawbuf_select(tgt);
    ref_panel(NULL);
    ref_chain("nav2");
    vref_begin();
    for (int y = 0; y < VH; y++) {
        memcpy(vref[y], ref->bits + (VY1 + y) * W + VX1, VW);
    }
    vref_box(108, 85, 4);
    vref_planets(0, 4, pts_own);
    for (int y = 0; y < VH; y++) {
        memcpy(ref->bits + (VY1 + y) * W + VX1, vref[y], VW);
    }
    drawbuf_select(ref);
    image_at("navstat", 179, 103);
    text_draw_shadowed(185, 109, 0x10, "SPEED: 0"); // [DR-1.0.1 #163]
    text_draw_shadowed(258, 109, 0x10, "HEADING: 0");
    text_draw_shadowed(185, 120, 0x10, "DESTINATION: ");
    text_draw_shadowed(185, 131, 0x10, "LOCATION: WILDSPACE");
    drawbuf_select(tgt);
    EXPECT_TRUE(pictures_equal("at the open", snaps[0].pic, ref->bits));
    fill_spat(ref);
    drawbuf_select(ref);
    gfx_put_area(save_buf, VX1, VY1, VX1 + VW - 1, VY1 + VH - 1);
    msh_draw(clearvw, SX1, 0);
    image_at("inner", LX, 0);
    drawbuf_select(tgt);
    ref_panel(prev_next);
    EXPECT_TRUE(pictures_equal("after", after, ref->bits));
    SANDBOX_END();
}

// NM-2: 2200 from the sun opens on OUTER, 2199 on INNER.
UTEST(navmap, NM_2_default)
{
    SANDBOX_CASE();
    static const struct {
        int32_t x;
        int strip;
    } rows[2] = {{2200, STRIP_OUTER}, {2199, STRIP_INNER}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin());
        g_world.dgroup.ship_obj.pos.sys_x = rows[i].x;
        g_world.dgroup.ship_obj.pos.sys_y = 0;
        at_call(0, snap); // [DR-1.0.1 #171]
        at_key(0, SC_ESC);
        EXPECT_EQ(0, map_run());
        ASSERT_EQ(1, hk.panel_n);
        EXPECT_TRUE(strip_of_is(hk.pic, rows[i].strip));
        // [DR-1.0.1 #171] OUTER's open draws planets 4-7, planet 4 (colour 34h) at (104, 70) the
        // first (the audit's CONST-bc637a87 starts at 5); INNER's draws 0-3 and not 4.
        ASSERT_EQ(1, snap_n);
        uint8_t p4 = snaps[0].pic[70 * W + 104];
        if (rows[i].strip == STRIP_OUTER) {
            EXPECT_EQ(N(0x34), N(p4));
        } else {
            EXPECT_NE(N(0x34), N(p4));
        }
        SANDBOX_END();
    }
}

// [DR-1.0.1 #159] NM-3's planets 0 and 1 on orbits 1280 and 1600 at angles 0 and 100h, 5 days
// due (day 5).
static void nm3_due(void)
{
    PLANET *p = g_world.dgroup.planets;
    p[0].orbit = 1280;
    p[1].orbit = 1600;
    p[1].angle = 0x100;
    g_world.dgroup.day = 5;
}

// The planet's angle, sys and orbit day.
static bool planet_is(int i, int16_t angle, int32_t sys_x, int32_t sys_y, int16_t day)
{
    const PLANET *p = &g_world.dgroup.planets[i];
    bool ok =
        p->angle == angle && p->pos.sys_x == sys_x && p->pos.sys_y == sys_y && p->orbit_day == day;
    if (!ok) {
        fprintf(stderr, "planet %d: angle %d at (%ld, %ld), day %d; want %d at (%ld, %ld), %d\n", i,
                p->angle, (long)p->pos.sys_x, (long)p->pos.sys_y, p->orbit_day, angle, (long)sys_x,
                (long)sys_y, day);
    }
    return ok;
}

// NM-3: the planets' loop runs planet_count times: 0 moves none; [DR-1.0.1 #159] 2 with 5 days due
// advances planets 0 and 1 (CP_159 C-3, C-4: angle + 5, sys from the orbit, the orbit date the
// clock's), planet 2, due too, stays (CP_159 D-13).
UTEST(navmap, NM_3_orbits)
{
    SANDBOX_CASE();
    // [DR-1.0.1 #163] No name: speed_text is real (CP_163 D-6).
    ASSERT_TRUE(sandbox_begin());
    nm3_due();
    g_world.dgroup.planet_count = 0;
    at_key(0, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(planet_is(0, 0, 1280, 0, 0));
    EXPECT_TRUE(planet_is(1, 0x100, 0, 1600, 0));
    SANDBOX_END();
    ASSERT_TRUE(sandbox_begin());
    nm3_due();
    g_world.dgroup.planet_count = 2;
    at_key(0, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(planet_is(0, 5, 39, 1279, 5));
    EXPECT_TRUE(planet_is(1, 0x105, 1599, -49, 5));
    EXPECT_TRUE(planet_is(2, 0, -1950, 0, 0));
    SANDBOX_END();
}

// A redraw's checks on snapshot i, taken a step after its input: the view vref (painted at the
// opening's speed_text ([DR-1.0.1 #163] the opening panel's sight), so only the redraw brings
// navwin back), the strip, the marker's
// background navwin's pixel at (x, y), n hotspots.
static void redraw_checks(int *utest_result, int i, int strip, int x, int y, int n)
{
    ASSERT_GT(N(snap_n), N(i));
    const Snap *s = &snaps[i];
    EXPECT_TRUE(view_ref_is("redraw", s->pic));
    EXPECT_TRUE(strip_of_is(s->pic, strip));
    EXPECT_EQ(N(navwin_at(x, y)), N(s->under));
    EXPECT_EQ(N(n), N(s->n_hots));
}

#define REDRAW_CHECKS(i, strip, x, y, n) redraw_checks(utest_result, (i), (strip), (x), (y), (n))

// NM-4: from INNER: SYSTEM by a click (all 8 at SYSTEM's points, the ship's box at (90, 76) over
// the sun's pixel), O (4-7, the box at (91, 76)) then I (0-3, (108, 85)), P with point 2 found at
// the centre (its 09h over the sun, the box 0Eh around it); P with none (the box, closed by
// Enter), then SET NEW COURSE: a redraw logs nothing.
UTEST(navmap, NM_4_scales)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    hk.paint = true;
    at_click(0, 200, 30);
    at_call(1, snap);
    at_key(2, SC_ESC);
    EXPECT_EQ(0, map_run());
    vref_begin();
    vref_planets(0, 8, pts_sys);
    vref_box(90, 76, 4);
    REDRAW_CHECKS(0, STRIP_SYSTEM, 90, 76, 8);
    SANDBOX_END();

    ASSERT_TRUE(sandbox_begin());
    hk.paint = true;
    at_key(0, SC_O);
    at_call(1, snap);
    at_key(2, SC_I);
    at_call(3, snap);
    at_key(4, SC_ESC);
    EXPECT_EQ(0, map_run());
    vref_begin();
    vref_planets(4, 8, pts_own);
    vref_box(91, 76, 4);
    REDRAW_CHECKS(0, STRIP_OUTER, 91, 76, 4);
    vref_begin();
    vref_planets(0, 4, pts_own);
    vref_box(108, 85, 4);
    REDRAW_CHECKS(1, STRIP_INNER, 108, 85, 4);
    SANDBOX_END();

    ASSERT_TRUE(sandbox_begin());
    hk.paint = true;
    poi_set(2, 5, 6);
    at_key(0, SC_P);
    at_call(1, snap);
    at_key(2, SC_ESC);
    EXPECT_EQ(0, map_run());
    vref_begin();
    vref_px(88, 75, 0x0E);
    vref_px(88, 75, 0x09);
    vref_box(88, 75, 0x0E);
    REDRAW_CHECKS(0, STRIP_PNT, 90, 76, 15);
    EXPECT_EQ(N(2), N(g_sf3.nav_poi));
    SANDBOX_END();

    ASSERT_TRUE(sandbox_begin());
    at_key(0, SC_P);
    at_key(1, SC_ENTER);
    at_key(2, SC_N);
    at_key(3, SC_ESC);
    EXPECT_EQ(0, map_run());
    // [DR-1.0.1 #157] The course to planet 0 set on closing, 715 from the ship: one draw, no error
    // (CP_157 D-6).
    static const char *const want[] = {"box: YOU HAVEN'T FOUND ANY YET!"}; // [DR-1.0.1 #163]
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(-1), N(g_sf3.nav_poi));
    EXPECT_EQ(N(0), N(g_sf3.nav_planet));
    SPACE_POS planet0 = pos6(0, 0, 0, 0, 1280, 0);
    COURSE_CHECK(&planet0, "ANADIA", false);
    SANDBOX_END_DRAWS(1);
}

// One SET NEW COURSE row: the scale's key first (0: none), the start, n presses (N) with the
// planet and the destination each gives; [DR-1.0.1 #157] the draws the course on closing makes (0
// for "None", 1 without an error, 5 narrow: CP_157 D-6).
typedef struct CourseRow {
    int32_t ship_x;
    int n;
    uint8_t scale_key;
    uint8_t count;
    int8_t from;
    int8_t want[5];
    int draws;
} CourseRow;

static void course_row(int *utest_result, const CourseRow *r)
{
    ASSERT_TRUE(sandbox_begin());
    g_world.dgroup.ship_obj.pos.sys_x = r->ship_x;
    g_world.dgroup.ship_obj.pos.sys_y = r->ship_x == 640 ? -320 : 0;
    g_world.dgroup.planet_count = r->count;
    g_sf3.nav_planet = r->from;
    int step = 0;
    if (r->scale_key != 0) {
        at_key(step++, r->scale_key);
    }
    for (int i = 0; i < r->n; i++) {
        if (i == 0) {
            at_click(step++, 200, 78);
        } else {
            at_key(step++, SC_N);
        }
    }
    at_call(step++, snap);
    at_key(step, SC_ESC);
    EXPECT_EQ(0, map_run());
    ASSERT_EQ(N(1 + r->n), N(hk.panel_n));
    // [DR-1.0.1 #156] After the last press the box at the selected planet's point (0Eh) or at the
    // ship's (4): INNER (108, 85), SYSTEM (90, 76) (CP_156 D-9).
    ASSERT_EQ(1, snap_n);
    ASSERT_TRUE(r->n >= 1 && r->n <= (int)COUNT(r->want));
    int8_t last = r->want[r->n > 0 ? r->n - 1 : 0];
    ASSERT_LT(N(last), N(8));
    const int16_t (*pts)[2] = r->scale_key == SC_S ? pts_sys : pts_own;
    if (last == -1) {
        int sx = r->scale_key == SC_S ? 90 : 108;
        int sy = r->scale_key == SC_S ? 76 : 85;
        EXPECT_TRUE(box_in(snaps[0].pic, sx, sy, 4));
    } else {
        EXPECT_TRUE(box_in(snaps[0].pic, pts[last][0], pts[last][1], 0x0E));
    }
    for (int i = 0; i < r->n; i++) {
        int8_t want = r->want[i];
        EXPECT_EQ(N(want), N(hk.planet_at[1 + i]));
        EXPECT_EQ(N(1), N(hk.legs[1 + i]));
        EXPECT_EQ(N(1), N(hk.to_planet[1 + i]));
        EXPECT_STREQ(want == -1 ? "NONE" : planet_names[want], hk.dest[1 + i]);
    }
    // [DR-1.0.1 #157] The real course from the last selection (CP_157 D-6).
    if (last == -1) {
        COURSE_CHECK(NULL, NULL, false);
    } else {
        COURSE_CHECK(&g_world.dgroup.planets[last].pos, planet_names[last], r->draws == 5);
    }
    SANDBOX_END_DRAWS(r->draws);
}

// NM-5: the planet steps: INNER from -1 five times; OUTER from -1, 7, 5; SYSTEM from 6, 7, -1;
// SYSTEM with planet_count 6 from 5 and 4; INNER from 127 ([DR-1.0.1 #156] not SYSTEM, whose
// real selection would read planet 127: CP_156 C-7); INNER from 2 and 3.
UTEST(navmap, NM_5_course_planets)
{
    SANDBOX_CASE();
    // [DR-1.0.1 #157] With the draws: planet 4 from B (d 1) and 0 and 3 from A (d 0, 1) one; 6
    // from B (d 10), 7 and 5 from A (d 13, 7) narrow (CP_157 D-6).
    static const CourseRow rows[] = {{640, 5, 0, 8, -1, {0, 1, 2, 3, -1}, 0},
                                     {2200, 1, 0, 8, -1, {4}, 1},
                                     {2200, 1, 0, 8, 7, {4}, 1},
                                     {2200, 1, 0, 8, 5, {6}, 5},
                                     {640, 1, SC_S, 8, 6, {7}, 5},
                                     {640, 1, SC_S, 8, 7, {-1}, 0},
                                     {640, 1, SC_S, 8, -1, {0}, 1},
                                     {640, 1, SC_S, 6, 5, {-1}, 0},
                                     {640, 1, SC_S, 6, 4, {5}, 5},
                                     {640, 1, 0, 8, 127, {-1}, 0},
                                     {640, 1, 0, 8, 2, {3}, 1},
                                     {640, 1, 0, 8, 3, {-1}, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        course_row(utest_result, &rows[i]);
    }
}

// NM-6: the points: 2 (2560, 1280: both words), 9 (0, 1792: sys_y only), 14 (-2560, 0: sys_x
// only) found, 5 not: P, then SET NEW COURSE three times: 2, 9, 14, 2, each redraw with the box
// 0Eh at (88, 68), (78, 75), (98, 70) and only point 2 plotted (98, 70); only 0 found: P, SET NEW
// COURSE: 0, 0; P with nav_poi 5 (not found) and 14 kept, the box at the centre; 15: the box and
// -1, INNER's strip and four hotspots kept.
UTEST(navmap, NM_6_course_points)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    poi_set(2, 2560, 1280);
    poi_set(9, 0, 1792);
    poi_set(14, -2560, 0);
    poi_set(5, 0, 0);
    at_key(0, SC_P);
    at_key(1, SC_N);
    at_call(2, snap);
    at_key(3, SC_N);
    at_call(4, snap);
    at_key(5, SC_N);
    at_call(6, snap);
    at_key(7, SC_ESC);
    EXPECT_EQ(0, map_run());
    static const int8_t want[3] = {9, 14, 2};
    static const int boxes[3][2] = {{88, 68}, {78, 75}, {98, 70}};
    ASSERT_EQ(4, hk.panel_n);
    ASSERT_EQ(3, snap_n);
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(N(want[i]), N(hk.poi_at[1 + i]));
        char name[24];
        snprintf(name, sizeof name, "POINT%02d", want[i]);
        EXPECT_STREQ(name, hk.dest[1 + i]);
        EXPECT_EQ(N(0), N(hk.to_planet[1 + i]));
        EXPECT_EQ(N(1), N(hk.legs[1 + i]));
        EXPECT_TRUE(strip_of_is(snaps[i].pic, STRIP_PNT));
        vref_begin();
        vref_px(88, 75, 0x0E);
        vref_px(98, 70, 0x09);
        vref_box(boxes[i][0], boxes[i][1], 0x0E);
        EXPECT_TRUE(view_ref_is("NM-6", snaps[i].pic));
    }
    // [DR-1.0.1 #157] The course to point 2, 2499 from the ship: one draw (CP_157 D-6).
    SPACE_POS point2 = pos6(77, 0, 0, 0, 2560, 1280);
    COURSE_CHECK(&point2, "POINT02", false);
    SANDBOX_END_DRAWS(1);

    ASSERT_TRUE(sandbox_begin());
    poi_set(0, 3, 3);
    at_key(0, SC_P);
    at_key(1, SC_N);
    at_key(2, SC_ESC);
    EXPECT_EQ(0, map_run());
    ASSERT_EQ(2, hk.panel_n);
    EXPECT_EQ(N(0), N(hk.poi_at[1]));
    EXPECT_STREQ("POINT00", hk.dest[1]);
    // [DR-1.0.1 #157] CP_157 D-6.
    SPACE_POS point0 = pos6(77, 0, 0, 0, 3, 3);
    COURSE_CHECK(&point0, "POINT00", false);
    SANDBOX_END_DRAWS(1);

    static const int8_t presets[2] = {5, 14};
    for (size_t i = 0; i < COUNT(presets); i++) {
        ASSERT_TRUE(sandbox_begin());
        g_sf3.nav_poi = presets[i];
        at_key(0, SC_P);
        at_call(1, snap);
        at_key(2, SC_ESC);
        EXPECT_EQ(0, map_run());
        ASSERT_EQ(1, snap_n);
        EXPECT_TRUE(strip_of_is(snaps[0].pic, STRIP_PNT));
        EXPECT_TRUE(box_in(snaps[0].pic, 88, 75, 0x0E));
        EXPECT_EQ(N(presets[i]), N(g_sf3.nav_poi));
        SANDBOX_END();
    }

    ASSERT_TRUE(sandbox_begin());
    g_sf3.nav_poi = 15;
    poi_set(2, 5, 6);
    at_key(0, SC_P);
    at_key(1, SC_ENTER);
    at_call(2, snap);
    at_key(3, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_EQ(1, log_count("box: YOU HAVEN'T FOUND ANY YET!"));
    ASSERT_EQ(1, snap_n);
    EXPECT_TRUE(strip_of_is(snaps[0].pic, STRIP_INNER));
    HOTS_CHECK(&snaps[0], pts_own, 0, 4);
    EXPECT_EQ(N(-1), N(g_sf3.nav_poi));
    SANDBOX_END();
}

// One hotspot row: the scale's key (0: none; P needs point 2 found), the ship, hotspot k and the
// point clicked (its object's point, inside its 6 x 5 hotspot).
typedef struct HotRow {
    uint8_t scale_key;
    int32_t ship_x;
    int16_t k;
    int8_t planet, poi;
    int16_t x, y;
    int draws; // [DR-1.0.1 #157] the course's (CP_157 D-6)
} HotRow;

// NM-7: a click on a real hotspot selects planet k (k + 4 on OUTER) or point k (unchecked: point
// 0 is empty, its hotspot at the centre the first of those there), its name, the course fields,
// then the panel and the scale's redraw (the strip by a snapshot).
UTEST(navmap, NM_7_hotspots)
{
    SANDBOX_CASE();
    // [DR-1.0.1 #157] With the draws: planets 0, 3 (A) and 4 (B) and point 0 one; planet 7 from B
    // and from A, point 14 from A (d 12, 13, 5) narrow (CP_157 D-6).
    static const HotRow rows[] = {
        {0, 640, 0, 0, -1, 128, 75, 1},     {0, 640, 3, 3, -1, 88, 135, 1},
        {0, 2200, 0, 4, -1, 104, 70, 1},    {0, 2200, 3, 7, -1, 138, 132, 5},
        {SC_S, 640, 7, 7, -1, 123, 115, 5}, {SC_P, 640, 0, -1, 0, 88, 75, 1},
        {SC_P, 640, 14, -1, 14, 108, 65, 5}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        const HotRow *r = &rows[i];
        ASSERT_TRUE(sandbox_begin());
        g_world.dgroup.ship_obj.pos.sys_x = r->ship_x;
        g_world.dgroup.ship_obj.pos.sys_y = r->ship_x == 640 ? -320 : 0;
        poi_set(2, 5, 6);
        poi_set(14, 5120, 2560);
        snprintf(g_world.game.pois[0].name, sizeof g_world.game.pois[0].name, "UNFOUND");
        int step = 0;
        if (r->scale_key != 0) {
            at_key(step++, r->scale_key);
        }
        at_click(step++, r->x, r->y);
        at_call(step++, snap);
        at_key(step, SC_ESC);
        EXPECT_EQ(0, map_run());
        ASSERT_EQ(2, hk.panel_n);
        ASSERT_EQ(1, snap_n);
        EXPECT_EQ(N(1), N(hk.legs[1]));
        if (r->poi >= 0) {
            EXPECT_EQ(N(r->poi), N(g_sf3.nav_poi));
            EXPECT_EQ(N(0), N(hk.to_planet[1]));
            EXPECT_STREQ(r->poi == 0 ? "UNFOUND" : "POINT14", hk.dest[1]);
            EXPECT_TRUE(strip_of_is(snaps[0].pic, STRIP_PNT));
            // [DR-1.0.1 #157] CP_157 D-6.
            COURSE_CHECK(&g_world.game.pois[r->poi].pos, r->poi == 0 ? "UNFOUND" : "POINT14",
                         r->draws == 5);
        } else {
            EXPECT_EQ(N(r->planet), N(g_sf3.nav_planet));
            EXPECT_EQ(N(1), N(hk.to_planet[1]));
            EXPECT_STREQ(planet_names[r->planet], hk.dest[1]);
            int strip = r->scale_key == SC_S ? STRIP_SYSTEM
                        : r->ship_x == 640   ? STRIP_INNER
                                             : STRIP_OUTER;
            EXPECT_TRUE(strip_of_is(snaps[0].pic, strip));
            // [DR-1.0.1 #157] CP_157 D-6.
            COURSE_CHECK(&g_world.dgroup.planets[r->planet].pos, planet_names[r->planet],
                         r->draws == 5);
        }
        SANDBOX_END_DRAWS(r->draws);
    }
}

// NM-8: X and ESC give 0; a right press leaves it open, its release closes; F1 (DISK) gives 1, F5
// (PREFS) 5; a course is set again on closing: [DR-1.0.1 #157] with no selection the real setters
// leave no course and "None", without a draw (CP_157 D-6; the order after the palette, the view
// and the panel's next is no longer observed: CP_157 R-2).
UTEST(navmap, NM_8_closing)
{
    SANDBOX_CASE();
    static const uint8_t keys[2] = {SC_X, SC_ESC};
    for (size_t i = 0; i < COUNT(keys); i++) {
        ASSERT_TRUE(sandbox_begin());
        at_key(0, keys[i]);
        EXPECT_EQ(0, map_run());
        SANDBOX_END();
    }

    ASSERT_TRUE(sandbox_begin());
    at_mouse(0, 1, true, 10, 10);
    at_mouse(2 * STEP, 1, false, 10, 10);
    EXPECT_EQ(0, map_run());
    EXPECT_GE(N(now_ns), N(open_at + 2 * STEP));
    SANDBOX_END();

    static const struct {
        uint8_t scan;
        int16_t want;
    } panel[2] = {{SC_F1, 1}, {SC_F5, 5}};
    for (size_t i = 0; i < COUNT(panel); i++) {
        ASSERT_TRUE(sandbox_begin());
        at_key(0, panel[i].scan);
        EXPECT_EQ(panel[i].want, map_run());
        EXPECT_TRUE(g_panel_last_button->next == prev_next);
        SANDBOX_END();
    }

    static const int16_t to_planet[2] = {1, 0};
    for (size_t i = 0; i < COUNT(to_planet); i++) {
        ASSERT_TRUE(sandbox_begin());
        g_world.dgroup.route_legs = 1;
        g_world.game.course_to_planet = to_planet[i];
        at_key(0, SC_ESC);
        EXPECT_EQ(0, map_run());
        COURSE_CHECK(NULL, NULL, false);
        SANDBOX_END();
    }
}

// NM-9's recorder: the planet and g_gui_state at the first call after the open.
static int8_t nm9_planet;
static uint16_t nm9_state;
static bool nm9_seen;
static void nm9_record(void)
{
    if (!nm9_seen) {
        nm9_seen = true;
        nm9_planet = g_sf3.nav_planet;
        nm9_state = g_gui_state;
    }
}

// NM-9: with g_gui_state 2 and SET NEW COURSE active from the open's speed_text ([DR-1.0.1 #163]
// the open panel's sight), the first frame
// dispatches with no event (the planet 0, the dispatcher reset); without it nothing changes; with a
// mouse, SET NEW COURSE's redraw and I's draw the box at planet 0 (128, 75) and the hide count is
// 0 after ([DR-1.0.1 #156] no stub runs inside a redraw to see the count there: CP_156 R-2).
UTEST(navmap, NM_9_state)
{
    SANDBOX_CASE();
    static const bool with[2] = {true, false};
    for (size_t i = 0; i < COUNT(with); i++) {
        ASSERT_TRUE(sandbox_begin());
        hk.gui_at_panel = with[i];
        nm9_seen = false;
        at_call(1, nm9_record);
        at_key(3, SC_ESC);
        EXPECT_EQ(0, map_run());
        ASSERT_TRUE(nm9_seen);
        EXPECT_EQ(N(with[i] ? 0 : -1), N(nm9_planet));
        EXPECT_EQ(N(0), N(nm9_state));
        EXPECT_EQ(N(with[i] ? 2 : 1), N(hk.panel_n));
        // [DR-1.0.1 #157] With the state the course to planet 0, one draw (CP_157 D-6).
        if (with[i]) {
            COURSE_CHECK(&g_world.dgroup.planets[0].pos, "ANADIA", false);
        } else {
            EXPECT_EQ(N(0), N(g_world.dgroup.route_legs));
        }
        SANDBOX_END_DRAWS(with[i] ? 1 : 0);
    }

    ASSERT_TRUE(sandbox_begin());
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 0;
    at_key(0, SC_N);
    at_call(1, snap);
    at_key(2, SC_I);
    at_call(3, snap);
    at_key(4, SC_ESC);
    EXPECT_EQ(0, map_run());
    ASSERT_EQ(2, snap_n);
    EXPECT_TRUE(box_in(snaps[0].pic, 128, 75, 0x0E));
    EXPECT_TRUE(box_in(snaps[1].pic, 128, 75, 0x0E));
    EXPECT_EQ(N(0), N(g_mouse_hide_count));
    // [DR-1.0.1 #157] CP_157 D-6.
    COURSE_CHECK(&g_world.dgroup.planets[0].pos, "ANADIA", false);
    SANDBOX_END_DRAWS(1);

    // [DR-1.0.1 #171] The closing's mouse_hide pairs with the mouse_show at the end: a hide count
    // of 1 comes back 1 (the audit's DEL-b8416274 leaves 0; from 0 both give 0).
    ASSERT_TRUE(sandbox_begin());
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 1;
    at_key(0, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_EQ(N(1), N(g_mouse_hide_count));
    SANDBOX_END();
}

// NM-10's recorder: the rotations of the map's palette seen at each call (-1: none matches), and
// the ESC once three are seen (or after 40 calls).
static uint8_t nm10_open[768];
static int nm10_seen[128];
static int nm10_n;
static bool nm10_done;
static void nm10_record(void)
{
    if (nm10_done) {
        return;
    }
    uint8_t p[768];
    memcpy(p, nm10_open, sizeof p);
    int k = -1;
    for (int j = 0; j < 8 && k < 0; j++) {
        if (memcmp(p, g_palette, 768) == 0) {
            k = j;
        }
        cycle_once(p);
    }
    if (nm10_n < (int)COUNT(nm10_seen)) {
        nm10_seen[nm10_n] = k;
    }
    nm10_n++;
    if (k == 3 || nm10_n == 40) {
        nm10_done = true;
        HostInput make = {HOST_KEY, SC_ESC, false, true, 0, 0, 0, 0};
        HostInput brk = {HOST_KEY, SC_ESC, false, false, 0, 0, 0, 0};
        (void)host_push_input(&make);
        (void)host_push_input(&brk);
    }
}

static int nm10_max(void)
{
    int m = -1;
    for (int i = 0; i < nm10_n && i < (int)COUNT(nm10_seen); i++) {
        m = nm10_seen[i] > m ? nm10_seen[i] : m;
    }
    return m;
}

// Each call's rotation is the last one's or one more (one cycle a frame at most).
static bool nm10_steps(void)
{
    for (int i = 1; i < nm10_n && i < (int)COUNT(nm10_seen); i++) {
        int d = nm10_seen[i] - nm10_seen[i - 1];
        if (nm10_seen[i] < 0 || d < 0 || d > 1) {
            return false;
        }
    }
    return true;
}

// NM-10's blink recorder: once the redraw named is done ([DR-1.0.1 #156] the chain after NAV2's
// sixth holds need hotspots: 4 after the open, 15 after P) the count 25, then the marker's pixel
// once the blink has taken it.
static uint8_t nm10_pixel;
static bool nm10_pixel_seen;
static int nm10_need, nm10_x, nm10_y;
static void nm10_pixel_record(void)
{
    if (nm10_pixel_seen || chain_hots() < nm10_need) {
        return;
    }
    if (g_world.dgroup.wild_tick_count != 25) {
        g_world.dgroup.wild_tick_count = 25;
        return;
    }
    if (g_world.nav_blink_tick == 25) {
        nm10_pixel_seen = true;
        nm10_pixel = tgt->bits[nm10_y * W + nm10_x];
    }
}

// NM-10: the cycling by Borland's signed modulo by 5 (5: once a frame up to three; 6 never;
// 80000003h cycles, 80000002h not), the palette given back; the blink of count 25 plotted once at
// the open on INNER at (108, 85), the tick 25; in POI mode on scale 3's divisor at (90, 76).
UTEST(navmap, NM_10_cycle_blink)
{
    SANDBOX_CASE();
    static const struct {
        uint32_t count;
        bool cycles;
    } rows[4] = {{5, true}, {6, false}, {0x80000003u, true}, {0x80000002u, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin());
        g_world.dgroup.wild_tick_count = rows[i].count;
        map_palette(nm10_open);
        nm10_n = 0;
        nm10_done = false;
        recorder = nm10_record;
        EXPECT_EQ(0, map_run());
        EXPECT_TRUE(nm10_steps());
        EXPECT_EQ(N(rows[i].cycles ? 3 : 0), N(nm10_max()));
        EXPECT_EQ(0, memcmp(g_palette, pal_saved, 768));
        SANDBOX_END();
    }

    ASSERT_TRUE(sandbox_begin());
    g_world.dgroup.wild_tick_count = 25;
    g_sf3.nav_marker_color = 5;
    nm10_pixel_seen = false;
    nm10_need = 4;
    nm10_x = 108;
    nm10_y = 85;
    recorder = nm10_pixel_record;
    at_key(1, SC_ESC);
    EXPECT_EQ(0, map_run());
    ASSERT_TRUE(nm10_pixel_seen);
    EXPECT_EQ(N(0x0F), N(nm10_pixel));
    EXPECT_EQ(N(25), N(g_world.nav_blink_tick));
    EXPECT_EQ(N(0x0F), N(g_sf3.nav_marker_color));
    SANDBOX_END();

    ASSERT_TRUE(sandbox_begin());
    g_world.dgroup.wild_tick_count = 24;
    g_sf3.nav_marker_color = 5;
    poi_set(2, 5, 6);
    nm10_pixel_seen = false;
    nm10_need = 15;
    nm10_x = 90;
    nm10_y = 76;
    recorder = nm10_pixel_record;
    at_key(0, SC_P);
    at_key(2, SC_ESC);
    EXPECT_EQ(0, map_run());
    ASSERT_TRUE(nm10_pixel_seen);
    EXPECT_EQ(N(0x0F), N(nm10_pixel));
    EXPECT_EQ(N(25), N(g_world.nav_blink_tick));
    SANDBOX_END();
}

// NM-11: a planet's name of 20 characters without a NUL is copied whole, NUL-ended; 19 too.
UTEST(navmap, NM_11_long_name)
{
    SANDBOX_CASE();
    static const size_t lens[2] = {20, 19};
    for (size_t i = 0; i < COUNT(lens); i++) {
        ASSERT_TRUE(sandbox_begin());
        PLANET *p = &g_world.dgroup.planets[1];
        memset(p->name, 0, sizeof p->name);
        memset(p->name, 'X', lens[i]);
        g_sf3.nav_planet = 0;
        at_key(0, SC_N);
        at_key(1, SC_ESC);
        EXPECT_EQ(0, map_run());
        ASSERT_EQ(2, hk.panel_n);
        char want[24];
        memset(want, 0, sizeof want);
        memset(want, 'X', lens[i]);
        EXPECT_STREQ(want, hk.dest[1]);
        EXPECT_EQ(N(lens[i]), N(strlen(g_world.dgroup.destination_name)));
        // [DR-1.0.1 #157] After the course's own copy, planet 1 2023 from the ship: one draw
        // (CP_157 D-6).
        SPACE_POS planet1 = pos6(0, 0, 0, 0, 0, 1600);
        COURSE_CHECK(&planet1, want, false);
        SANDBOX_END_DRAWS(1);
    }
}

// [DR-1.0.1 #156] NM-12: the coordinates per scale with a selection (CP_156 §4): INNER at the open
// with planet 2 (the box 0Eh at (28, 75) under the planets), O with planet 6 (46, 86), S with 7
// (123, 115), P with P set and nav_poi 3 kept (87, 74); each view navwin with the scale's objects
// and the box, the strip, the hotspots' ids and places.
UTEST(navmap, NM_12_selection_views)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    g_sf3.nav_planet = 2;
    at_call(0, snap);
    at_key(0, SC_ESC);
    EXPECT_EQ(0, map_run());
    ASSERT_EQ(1, snap_n);
    vref_begin();
    vref_box(28, 75, 0x0E);
    vref_planets(0, 4, pts_own);
    EXPECT_TRUE(view_ref_is("NM-12 INNER", snaps[0].pic));
    EXPECT_TRUE(strip_of_is(snaps[0].pic, STRIP_INNER));
    HOTS_CHECK(&snaps[0], pts_own, 0, 4);
    SANDBOX_END();

    static const struct {
        uint8_t key;
        int8_t planet;
        int first, end, strip;
        int box_x, box_y;
    } rows[2] = {{SC_O, 6, 4, 8, STRIP_OUTER, 46, 86}, {SC_S, 7, 0, 8, STRIP_SYSTEM, 123, 115}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin());
        g_sf3.nav_planet = rows[i].planet;
        at_key(0, rows[i].key);
        at_call(1, snap);
        at_key(2, SC_ESC);
        EXPECT_EQ(0, map_run());
        ASSERT_EQ(1, snap_n);
        const int16_t (*pts)[2] = rows[i].key == SC_S ? pts_sys : pts_own;
        vref_begin();
        vref_planets(rows[i].first, rows[i].end, pts);
        vref_box(rows[i].box_x, rows[i].box_y, 0x0E);
        EXPECT_TRUE(view_ref_is("NM-12", snaps[0].pic));
        EXPECT_TRUE(strip_of_is(snaps[0].pic, rows[i].strip));
        HOTS_CHECK(&snaps[0], pts, rows[i].first, rows[i].end - rows[i].first);
        SANDBOX_END();
    }

    ASSERT_TRUE(sandbox_begin());
    pois_p();
    g_sf3.nav_poi = 3;
    at_key(0, SC_P);
    at_call(1, snap);
    at_key(2, SC_ESC);
    EXPECT_EQ(0, map_run());
    ASSERT_EQ(1, snap_n);
    EXPECT_EQ(N(3), N(g_sf3.nav_poi));
    vref_begin();
    vref_px(88, 75, 0x0E);
    vref_px(98, 80, 0x09);
    vref_px(87, 74, 0x09);
    vref_px(78, 65, 0x09);
    vref_box(87, 74, 0x0E);
    EXPECT_TRUE(view_ref_is("NM-12 POI", snaps[0].pic));
    EXPECT_TRUE(strip_of_is(snaps[0].pic, STRIP_PNT));
    HOTS_CHECK(&snaps[0], pts_poi, 0, 15);
    SANDBOX_END();
}

// ----------------------------------------------------------------- AD: TA-1.0.1.6 AD-9's record

// AD-1: saving left 1 by the status panel ([DR-1.0.1 #156] the real one's end): clearvw at the
// closing keeps one record (the label over clearvw), which button_panel_redraw restores: the
// stack empty after, the label back.
UTEST(navmap, AD_1_record)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    at_key(0, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_TRUE(tgt->erase_top == tgt->erase_buf);
    EXPECT_TRUE(strip_now_is(STRIP_INNER));
    SANDBOX_END();
}

// AD-2: a stack of 644 bytes and one record holds it; 643 bytes drop the save (C3:AD-6).
UTEST(navmap, AD_2_stack_size)
{
    SANDBOX_CASE();
    static const struct {
        int32_t size;
        int strip;
    } rows[2] = {{644, STRIP_INNER}, {643, STRIP_ALONE}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin_with(rows[i].size, 1));
        at_key(0, SC_ESC);
        EXPECT_EQ(0, map_run());
        EXPECT_TRUE(strip_now_is(rows[i].strip));
        EXPECT_EQ(N(0), N(tgt->n_erase));
        SANDBOX_END();
    }
}

// [DR-1.0.1 #156] Saving set 0 after the open (AD-3's first row).
static void saving_off(void) { g_drawbuf_erase_enabled = 0; }

// AD-3: saving set 0 after the open: clearvw alone; saving 1 then a scale drawn (I): clearvw
// alone; saving 1 with P and none found (the box, no redraw): the label back.
UTEST(navmap, AD_3_when)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    at_call(0, saving_off);
    at_key(1, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_TRUE(strip_now_is(STRIP_ALONE));
    SANDBOX_END();

    ASSERT_TRUE(sandbox_begin());
    at_key(0, SC_I);
    at_key(1, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_TRUE(strip_now_is(STRIP_ALONE));
    SANDBOX_END();

    ASSERT_TRUE(sandbox_begin());
    at_key(0, SC_P);
    at_key(1, SC_ENTER);
    at_key(2, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_EQ(1, log_count("box: YOU HAVEN'T FOUND ANY YET!"));
    EXPECT_TRUE(strip_now_is(STRIP_INNER));
    SANDBOX_END();
}

// [DR-1.0.1 #171] NM-15: each frame ends with the screen's update (TA-1.0.1.6 §4.7): one step
// after O the presented view is the target's, OUTER's redraw included (the audit's DEL-29178386
// presents nothing until the close). NM-16: INNER's redraw draws clearvw before its label, so
// after SYSTEM (a click, as NM-4) the strip is clearvw with INNER alone (DEL-6bb336ad keeps what
// SYSTEM's label leaves beside it).
static bool nm15_same;
static void nm15_record(void)
{
    nm15_same = true;
    for (int y = VY1; y < VY1 + VH; y++) {
        nm15_same = nm15_same && memcmp(g_screen + y * W + VX1, tgt->bits + y * W + VX1, VW) == 0;
    }
}

UTEST(navmap, NM_15_presented)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    nm15_same = false;
    at_key(0, SC_O);
    at_call(1, nm15_record);
    at_key(2, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_TRUE(nm15_same);
    SANDBOX_END();
}

UTEST(navmap, NM_16_inner_after_system)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    at_click(0, 200, 30);
    at_key(1, SC_I);
    at_call(2, snap);
    at_key(3, SC_ESC);
    EXPECT_EQ(0, map_run());
    ASSERT_EQ(1, snap_n);
    EXPECT_TRUE(strip_of_is(snaps[0].pic, STRIP_INNER));
    SANDBOX_END();
}

// [DR-1.0.1 #171] BA-1, BA-2: the button animations (TA-1.0.1.6 §4.7: gui_update_anims each
// frame with g_prefs.button_anims on): a hidden MDA-labelled button put first in the screen's
// chain (as test_frame.c's BA-1), its animation 0 x 0 with 250 frames, delay 0 and every delta
// frame empty, so each update steps its frame by one and draws nothing. One step after the open,
// on: its frame past 1; off: still 1 (the audit's CONST-b57e955b, DEL-d0903b7e in navmap_screen,
// CONST-1284ce2b, CONST-683f8b3d, DEL-2d052f7a in nav_menu).
static uint8_t ba_data[0x401];
static MDA_ANIM ba_anim;
static GADGET ba_ctl;
static GUI_BUTTON ba_rec;
static int16_t ba_frame_seen;

static void ba_insert(void)
{
    memset(ba_data, 0, sizeof ba_data);
    ba_data[8] = 250;
    for (int f = 0; f < 250; f++) {
        ba_data[0x0C + 4 * f] = 0x00;
        ba_data[0x0C + 4 * f + 1] = 0x04; // 400h: the end-frame byte
    }
    ba_data[0x400] = 0xFF;
    memset(&ba_anim, 0, sizeof ba_anim);
    ba_anim.data = ba_data;
    ba_anim.frame = 1;
    memset(&ba_ctl, 0, sizeof ba_ctl);
    memset(&ba_rec, 0, sizeof ba_rec);
    ba_ctl.id = 0x7E;
    ba_ctl.type = 1;
    ba_ctl.flags = 0xC0;
    ba_ctl.data = &ba_rec;
    ba_rec.label = &ba_anim;
    ba_rec.group = 0x63;
    ba_ctl.next = g_screen_buttons;
    g_screen_buttons = &ba_ctl;
    ba_frame_seen = -1;
}

static void ba_record(void) { ba_frame_seen = ba_anim.frame; }

UTEST(navmap, BA_1_map_anims)
{
    SANDBOX_CASE();
    for (int on = 1; on >= 0; on--) {
        ASSERT_TRUE(sandbox_begin());
        ba_insert();
        g_prefs.button_anims = (uint8_t)on;
        at_call(1, ba_record);
        at_key(2, SC_ESC);
        EXPECT_EQ(0, map_run());
        g_screen_buttons = ba_ctl.next;
        ASSERT_GE(N(ba_frame_seen), N(1));
        if (on != 0) {
            EXPECT_GT(N(ba_frame_seen), N(1));
        } else {
            EXPECT_EQ(N(1), N(ba_frame_seen));
        }
        SANDBOX_END();
    }
}

UTEST(navmap, BA_2_menu_anims)
{
    SANDBOX_CASE();
    for (int on = 1; on >= 0; on--) {
        ASSERT_TRUE(sandbox_begin());
        ba_insert();
        g_prefs.button_anims = (uint8_t)on;
        at_call(1, ba_record);
        at_key(2, SC_ESC);
        EXPECT_EQ(0, menu_run());
        g_screen_buttons = ba_ctl.next;
        ASSERT_GE(N(ba_frame_seen), N(1));
        if (on != 0) {
            EXPECT_GT(N(ba_frame_seen), N(1));
        } else {
            EXPECT_EQ(N(1), N(ba_frame_seen));
        }
        SANDBOX_END();
    }
}

// [DR-1.0.1 #171] AD-4: the box of P with none found is centred, unmoved: while it is open the
// dispatcher's bounds are its OK button at (144, 100), C3 gui_box_open's (159 - half + dx) + half -
// 0Fh and (99 - 16h + dy) + 17h for dx = dy = 0 (the audit's CONST-3cae7b31).
static int16_t ad4_bounds[2];
static void ad4_record(void)
{
    ad4_bounds[0] = g_gui_bounds_x1;
    ad4_bounds[1] = g_gui_bounds_y1;
}

UTEST(navmap, AD_4_box_centred)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    ad4_bounds[0] = ad4_bounds[1] = -1;
    at_key(0, SC_P);
    at_call(1, ad4_record);
    at_key(1, SC_ENTER);
    at_key(2, SC_ESC);
    EXPECT_EQ(0, map_run());
    EXPECT_EQ(1, log_count("box: YOU HAVEN'T FOUND ANY YET!"));
    EXPECT_EQ(N(144), N(ad4_bounds[0]));
    EXPECT_EQ(N(100), N(ad4_bounds[1]));
    SANDBOX_END();
}

// ------------------------------------------------------------------------- NV: the NAVIGATE menu

// The travel screen as the game shows it before F4: the panel with NSPACE drawn.
static void travel_panel(void)
{
    button_panel_redraw();
    gui_redraw_buttons(prev_next);
}

// NV-1's recorder: at the first call after the open, NAV's ids and the picture.
static int16_t nv1_ids[8];
static size_t nv1_n;
static uint8_t nv1_pic[W * H];
static bool nv1_seen;
static void nv1_record(void)
{
    if (nv1_seen) {
        return;
    }
    nv1_seen = true;
    nv1_n = 0;
    for (GADGET *g = g_panel_last_button->next; g != NULL && nv1_n < COUNT(nv1_ids); g = g->next) {
        nv1_ids[nv1_n++] = g->id;
    }
    memcpy(nv1_pic, tgt->bits, sizeof nv1_pic);
}

// NV-1: at frame 1 NAV (ids 20-23) chained after the panel and drawn over
// it; after ESC: 0, the panel's next NULL, NAV freed, the panel with STANDARD alone, no stub.
UTEST(navmap, NV_1_open_close)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    travel_panel();
    live_before = mem_test_live();
    nv1_seen = false;
    recorder = nv1_record;
    at_key(1, SC_ESC);
    EXPECT_EQ(0, menu_run());
    ASSERT_TRUE(nv1_seen);
    static const int16_t ids[4] = {20, 21, 22, 23};
    ASSERT_EQ(N(4), N(nv1_n));
    for (size_t i = 0; i < 4; i++) {
        EXPECT_EQ(N(ids[i]), N(nv1_ids[i]));
    }
    EXPECT_TRUE(g_panel_last_button->next == NULL);
    EXPECT_EQ(N(0), N(log_n));
    static uint8_t after[W * H];
    memcpy(after, tgt->bits, sizeof after);
    fill_spat(ref);
    ref_panel(prev_next);
    ref_chain("nav");
    EXPECT_TRUE(pictures_equal("at frame 1", nv1_pic, ref->bits));
    fill_spat(ref);
    ref_panel(NULL);
    EXPECT_TRUE(pictures_equal("after", after, ref->bits));
    SANDBOX_END();
}

// NV-2: SPELLJAM TO DESTINATION (a click) with a course jams and closes; without one the line
// with SIR (gender 0) or M'AAM (1) in colour 14h, still open. [DR-1.0.1 #160] spelljam_start is
// real (CP_160 D-10): with a helmsman and the sun far (5000) the course from (640, -320) to
// route[0] at the origin: autopilot 1, mode 4, the course 34Ch, the ETA (1, 2), view_frame_draw
// once; without a course nothing jams (mode 0, no view_frame_draw). [DR-1.0.1 #163] view_frame_draw
// by its clearvw over the strip painted EEh first (spelljamming: clearvw alone; CP_163 D-5); none
// leaves the paint.
UTEST(navmap, NV_2_to_destination)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->sun_dist = 5000;
    g_party.crew_positions[2] = 1;
    at_click(0, 200, 36);
    strip_paint();
    EXPECT_EQ(0, menu_run());
    EXPECT_TRUE(strip_now_is(STRIP_ALONE));
    EXPECT_EQ(N(1), N(d->autopilot));
    EXPECT_EQ(N(4), N(d->ship_obj.spelljamming));
    EXPECT_EQ(N(0x34C), N(d->course_heading));
    EXPECT_EQ(N(1), N(g_world.game.eta_days));
    EXPECT_EQ(N(2), N(g_world.game.eta_hours));
    EXPECT_TRUE(g_panel_last_button->next == NULL);
    SANDBOX_END();

    static const struct {
        uint8_t gender;
        const char *line;
    } rows[2] = {{0, "BUT SIR, YOU HAVEN'T CHOSEN A DESTINATION."},
                 {1, "BUT M'AAM, YOU HAVEN'T CHOSEN A DESTINATION."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin());
        g_party.crew[0].gender = rows[i].gender;
        g_party.crew_positions[2] = 1;
        at_click(0, 200, 36);
        at_key(2, SC_ESC);
        strip_paint();
        EXPECT_EQ(0, menu_run());
        EXPECT_EQ(N(0x14), N(line_color(rows[i].line)));
        EXPECT_TRUE(strip_painted());
        EXPECT_EQ(N(0), N(g_world.dgroup.ship_obj.spelljamming));
        EXPECT_GE(N(now_ns), N(open_at + 2 * STEP));
        SANDBOX_END();
    }
}

// NV-3: SPELLJAM MANUALLY drops the course before it jams. [DR-1.0.1 #160] spelljam_start is real
// (CP_160 D-10): with a helmsman, the manual branch's effects: route_legs 0, the autopilot off
// (preset 1), mode 4 at speed 24, no view_frame_draw ([DR-1.0.1 #163] the strip's paint kept).
UTEST(navmap, NV_3_manually)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->autopilot = 1;
    g_party.crew_positions[2] = 1;
    at_click(0, 200, 48);
    strip_paint();
    EXPECT_EQ(0, menu_run());
    EXPECT_EQ(N(0), N(d->route_legs));
    EXPECT_EQ(N(0), N(d->autopilot));
    EXPECT_EQ(N(4), N(d->ship_obj.spelljamming));
    EXPECT_EQ(N(24), N(d->ship_obj.speed));
    EXPECT_TRUE(strip_painted());
    SANDBOX_END();
}

// NV-4's recorder: NAV chained again after the map closed.
static GADGET *nv4_nav;
static bool nv4_back;
static void nv4_record(void)
{
    if (nv4_nav == NULL) {
        nv4_nav = g_panel_last_button->next;
    } else if (hk.panel_n > 0 && g_panel_last_button->next == nv4_nav) {
        nv4_back = true;
    }
}

// NV-4: NAVIGATE runs the map; closed by ESC the menu stays open with NAV chained again (then X:
// 0); closed by F1 (DISK) the menu closes at once with 1.
UTEST(navmap, NV_4_navigate)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    nv4_nav = NULL;
    nv4_back = false;
    recorder = nv4_record;
    at_click(0, 200, 60);
    at_key(2, SC_ESC);
    at_key(4, SC_X);
    EXPECT_EQ(0, menu_run());
    EXPECT_TRUE(LOG_IS_O8());
    EXPECT_TRUE(nv4_back);
    EXPECT_GE(N(now_ns), N(open_at + 4 * STEP));
    SANDBOX_END();

    ASSERT_TRUE(sandbox_begin());
    at_click(0, 200, 60);
    at_key(2, SC_F1);
    at_key(4, SC_X);
    EXPECT_EQ(1, menu_run());
    EXPECT_LT(N(now_ns), N(open_at + 4 * STEP));
    SANDBOX_END();
}

// NV-5: X and a right release give 0; F1 (DISK) 1, F3 (SHOWUS) 3.
UTEST(navmap, NV_5_closing)
{
    SANDBOX_CASE();
    static const struct {
        uint8_t scan;
        int16_t want;
    } rows[3] = {{SC_X, 0}, {SC_F1, 1}, {SC_F3, 3}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin());
        at_key(0, rows[i].scan);
        EXPECT_EQ(rows[i].want, menu_run());
        EXPECT_TRUE(g_panel_last_button->next == NULL);
        SANDBOX_END();
    }
    ASSERT_TRUE(sandbox_begin());
    at_mouse(0, 1, false, 10, 10);
    EXPECT_EQ(0, menu_run());
    SANDBOX_END();
}

static void nv6_state(void)
{
    g_gui_state = 2;
    g_gui_active = chain_find(23);
}

// NV-6: g_gui_state 2 with EXIT active and no event: closed in that frame with 0; without it the
// menu stays open until the ESC.
UTEST(navmap, NV_6_state)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    at_call(0, nv6_state);
    at_key(3, SC_ESC);
    EXPECT_EQ(0, menu_run());
    EXPECT_LT(N(now_ns), N(open_at + STEP));
    SANDBOX_END();

    ASSERT_TRUE(sandbox_begin());
    at_key(3, SC_ESC);
    EXPECT_EQ(0, menu_run());
    EXPECT_GE(N(now_ns), N(open_at + 3 * STEP));
    SANDBOX_END();
}

// NV-7: a group-100 control of k 4 does nothing (Z); X then closes with 0.
UTEST(navmap, NV_7_k4)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    append_id = 24;
    append_key = 'Z';
    at_call(0, chain_append);
    at_key(1, SC_Z);
    at_key(3, SC_X);
    EXPECT_EQ(0, menu_run());
    EXPECT_GE(N(now_ns), N(open_at + 3 * STEP));
    EXPECT_EQ(N(0), N(log_n));
    SANDBOX_END();
}

#else

// ------------------------------------------------- suite navmap_exit: one process for each case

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

// A sandbox case without the sandbox: the CTest's skip expression takes the line.
static void sandbox_or_skip(void)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!sandbox_begin()) {
        exit(98);
    }
    shutdown_init();
}

// X-1: nav_menu without a panel (after btn_load).
UTEST(navmap_exit, X_1_menu_no_panel)
{
    (void)utest_result;
    sandbox_or_skip();
    g_panel_last_button = NULL;
    mark("X-1");
    (void)menu_run();
    fatal_returned();
}

// X-2: navmap_screen without a panel, after the planets' loop (no files); [DR-1.0.1 #159] planet
// 0 not due (CP_159 D-13).
UTEST(navmap_exit, X_2_map_no_panel)
{
    (void)utest_result;
    plain_begin();
    g_world.dgroup.planet_count = 1;
    g_world.dgroup.planets[0].period_unit = 3;
    g_world.dgroup.planets[0].period = 1;
    g_panel_last_button = NULL;
    mark("X-2");
    (void)navmap_screen();
    fatal_returned();
}

// [DR-1.0.1 #159] X-22: the same with planet 0's period 0: the planets' loop runs before the
// panel's test and ends in the original's error_exit(3FCh) (CP_159 D-14; the issue's decision on
// R-1).
UTEST(navmap_exit, X_22_map_no_panel_period_0)
{
    (void)utest_result;
    plain_begin();
    g_world.dgroup.planet_count = 1;
    g_world.dgroup.planets[0].period_unit = 3;
    g_world.dgroup.planets[0].period = 0;
    g_panel_last_button = NULL;
    mark("X-22");
    (void)navmap_screen();
    fatal_returned();
}

// X-3, X-4: a blink scale outside -3..3.
UTEST(navmap_exit, X_3_blink_4)
{
    (void)utest_result;
    plain_begin();
    mark("X-3");
    navmap_blink_ship(4);
    fatal_returned();
}

UTEST(navmap_exit, X_4_blink_minus_4)
{
    (void)utest_result;
    plain_begin();
    mark("X-4");
    navmap_blink_ship(-4);
    fatal_returned();
}

// X-5: a POI hotspot k 15 (a point's name outside 0-14): [DR-1.0.1 #156] a control of id
// 1Ah + 15 appended after the P redraw, pressed by its key G (CP_156 D-9).
UTEST(navmap_exit, X_5_poi_hotspot_15)
{
    (void)utest_result;
    sandbox_or_skip();
    poi_set(2, 5, 6);
    append_id = 0x1A + 15;
    append_key = 'G';
    at_key(0, SC_P);
    at_call(1, chain_append);
    at_key(2, 0x22);
    at_key(3, SC_ESC);
    mark("X-5");
    (void)map_run();
    fatal_returned();
}

// X-6: a SYSTEM hotspot k 8 (a planet's name outside 0-7): id 1Ah + 8, key 8.
UTEST(navmap_exit, X_6_planet_hotspot_8)
{
    (void)utest_result;
    sandbox_or_skip();
    append_id = 0x1A + 8;
    append_key = '8';
    at_key(0, SC_S);
    at_call(1, chain_append);
    at_key(2, 0x09);
    at_key(3, SC_ESC);
    mark("X-6");
    (void)map_run();
    fatal_returned();
}

// X-7: a SYSTEM hotspot of id 281 (k 261: planet (int8)255, -1), key H.
UTEST(navmap_exit, X_7_planet_hotspot_minus_1)
{
    (void)utest_result;
    sandbox_or_skip();
    append_id = 281;
    append_key = 'H';
    at_key(0, SC_S);
    at_call(1, chain_append);
    at_key(2, 0x23);
    at_key(3, SC_ESC);
    mark("X-7");
    (void)map_run();
    fatal_returned();
}

// [DR-1.0.1 #156] Every point cleared (X-8).
static void pois_clear(void) { memset(g_world.game.pois, 0, sizeof g_world.game.pois); }

// X-8: POI mode at point 2, every point cleared after the redraw, then SET NEW COURSE (a walk that
// finds none).
UTEST(navmap_exit, X_8_walk_none)
{
    (void)utest_result;
    sandbox_or_skip();
    poi_set(2, 5, 6);
    at_key(0, SC_P);
    at_call(1, pois_clear);
    at_key(2, SC_N);
    at_key(3, SC_ESC);
    mark("X-8");
    (void)map_run();
    fatal_returned();
}

// [DR-1.0.1 #156] X-9 to X-21 (CP_156 C-7): the drawers' reads outside their tables, no file.

static PLANET x_planet;
static GADGET x_last;

// X-9, X-10: navmap_draw_planet with scale 3 and -1 (g_navmap_scales has 3 entries).
UTEST(navmap_exit, X_9_planet_scale_3)
{
    (void)utest_result;
    plain_begin();
    mark("X-9");
    navmap_draw_planet(&x_planet, 3);
    fatal_returned();
}

UTEST(navmap_exit, X_10_planet_scale_minus_1)
{
    (void)utest_result;
    plain_begin();
    mark("X-10");
    navmap_draw_planet(&x_planet, -1);
    fatal_returned();
}

// X-11, X-12: navmap_draw_planets past the 8 planets (0 to 9) and before them (-1 to 0).
UTEST(navmap_exit, X_11_planets_end_9)
{
    (void)utest_result;
    plain_begin();
    mark("X-11");
    navmap_draw_planets(0, 9, 0);
    fatal_returned();
}

UTEST(navmap_exit, X_12_planets_first_minus_1)
{
    (void)utest_result;
    plain_begin();
    mark("X-12");
    navmap_draw_planets(-1, 0, 0);
    fatal_returned();
}

// X-13 to X-17: navmap_draw_selection with scale 5 and no planet (s[4]), planet -2 on scale 1,
// planet 8 on scale 2, point 15 and -2 on scale 4.
UTEST(navmap_exit, X_13_selection_scale_5)
{
    (void)utest_result;
    plain_begin();
    g_sf3.nav_planet = -1;
    mark("X-13");
    navmap_draw_selection(5);
    fatal_returned();
}

UTEST(navmap_exit, X_14_selection_planet_minus_2)
{
    (void)utest_result;
    plain_begin();
    g_sf3.nav_planet = -2;
    mark("X-14");
    navmap_draw_selection(1);
    fatal_returned();
}

UTEST(navmap_exit, X_15_selection_planet_8)
{
    (void)utest_result;
    plain_begin();
    g_sf3.nav_planet = 8;
    mark("X-15");
    navmap_draw_selection(2);
    fatal_returned();
}

UTEST(navmap_exit, X_16_selection_poi_15)
{
    (void)utest_result;
    plain_begin();
    g_sf3.nav_poi = 15;
    mark("X-16");
    navmap_draw_selection(4);
    fatal_returned();
}

UTEST(navmap_exit, X_17_selection_poi_minus_2)
{
    (void)utest_result;
    plain_begin();
    g_sf3.nav_poi = -2;
    mark("X-17");
    navmap_draw_selection(4);
    fatal_returned();
}

// X-18, X-19: navmap_hotspots_create with scale 5 and -1 (the original's bounds unset).
UTEST(navmap_exit, X_18_hotspots_scale_5)
{
    (void)utest_result;
    plain_begin();
    mark("X-18");
    navmap_hotspots_create(&x_last, 5);
    fatal_returned();
}

UTEST(navmap_exit, X_19_hotspots_scale_minus_1)
{
    (void)utest_result;
    plain_begin();
    mark("X-19");
    navmap_hotspots_create(&x_last, -1);
    fatal_returned();
}

// X-20: nav_status_panel_draw with no status panel image.
UTEST(navmap_exit, X_20_panel_no_image)
{
    (void)utest_result;
    plain_begin();
    g_sf3.status_panel_image = NULL;
    mark("X-20");
    nav_status_panel_draw(8, 99);
    fatal_returned();
}

// X-21: nav_status_panel_draw docked at planet 8.
UTEST(navmap_exit, X_21_panel_dock_8)
{
    (void)utest_result;
    sp_begin();
    g_world.dgroup.docking = 1;
    g_world.dgroup.dock_planet = 8;
    mark("X-21");
    nav_status_panel_draw(8, 99);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_navmap: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
