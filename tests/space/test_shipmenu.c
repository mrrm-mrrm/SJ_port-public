// [DR-1.0.1 #238] [DR-1.0.1 #240]
// space.shipmenu (TA-1.0.1.8 §4.1, §4.2, §4.6, §8, §10 T-4.4, AD-17, AD-18;
// GD-1.0.1 RL-1, PD-40, AC-31, Q-15; coding plan CP_238 §4): game/space's SHIP menu, ship_menu,
// ship_specs_screen, ship_specs_draw_main, ship_specs_draw_more, weapon_status_screen and
// weapon_info_show (SJ_decomp src/sf3/OVL20.c and SF3's disassembly, linear 60480-623D2;
// docs/game/sf3-crew.md "The SHIP menu", "Quirks"; CP_238 F-1 to F-11's readings, SF3.bin's
// strings, btn.py's SHIP, SHOWSHP and SWLOOK, the sandbox's OFFSET.DAT, SFWIN.MPL and SHP9 images
// written in as literals; the bars' rows from tmp/plan238/specs_model.py).
//
// The screen cases make SJPORT_GAME_DIR the installation and skip without it; they run
// lib_init(3)'s engine headless in virtual time with the identity font (height 6, advance 4) for
// every font, the GUI colours 11h/22h/33h, a 320 x 200 target with an erase buffer of 1,024 bytes
// and 10 records filled with a pattern, g_view_rect (8, 7)-(A7h, 8Eh), sysmenu_load's panel with
// its next NULL and saving 0 (as sysmenu_run leaves both), g_save_buffer holding the view's pattern
// row by row (as sysmenu_run's layer saves it), the nine enemy images mem_alloc blocks and a
// pattern palette in the DAC. The draw cases (DM, DR) run on the same target without files or time.
// The ship SM is STAR OF TORIL (sm_base): weapons in slots 1, 3 and 9, slots 0, 2 and 8 empty with
// names and weights of their own, so a wrong slot or a counted empty slot shows. Inputs are timed
// acts at 100-ms steps after the screen opens (the observer's first sight of its reset: SHIP after
// the panel, SHOWSHP's bounds (C8h, 7Dh), passthrough 7, INFO's bounds (E2h, 64h)): keys, mouse
// presses and releases, snapshots, calls and tick counts. Expected pictures are drawn on ref with
// C3's drawers from the literals. Every run checks no draw (g_rand), the blocks' count and the log
// (stub names, boxes), and where the screen resets the dispatcher at its end, that reset.
//
// Built a second time with SPACE_SHIPMENU_EXITS as test_space_shipmenu_exits, whose shipmenu_exit
// cases end the process (CTest runs each through tests/app/expect_exit.cmake): each writes "<ID>
// ok" to stderr before its fatal call, and "returned" and exit 99 after it; a sandbox case without
// SJPORT_GAME_DIR prints "SKIPPED: SJPORT_GAME_DIR is not set" and exits 0. main refuses to run
// without SDL's dummy video driver, which keeps every fatal's box on stderr. TRC_1 exists only
// under SJPORT_TRACE and writes its session into SCRATCH/trc1.
//
// [DR-1.0.1 #239] REPAIR and the cargo's helpers (TA-1.0.1.8 §4.4, §4.6, AD-4, AD-13, AD-17,
// AD-21; GD-1.0.1 RL-1, RL-5, PD-76, §13; coding plan CP_239 §4): ship_repair,
// repair_material_match, repair_material_consume, ship_cargo_space_free, ship_assets_value and
// cargo_confiscate (SJ_decomp src/sf3/OVL34.c, CODE_0BC5.c, OVL00.c and SF3's disassembly, linear
// 76DAC-77194, 1BC96-1C0C4, 4C2D0-4C307; CP_239 F-1 to F-11's readings, SF3.bin's strings and
// g_helm_cargo_ids, db.py's CARGO.CRG and tmp/plan239/model.py's values written in as literals).
// MM and MC run on local records; CS and AV on the plain start with a current game
// SCRATCH/<leaf>/current (its DEFAULT.CRG written here) and, for the CARGO.CRG reads, the
// sandbox's installation (AV-1, skipped without SJPORT_GAME_DIR) or a crafted one
// SCRATCH/<leaf>/inst whose CARGO.CRG record k holds amount 4000 and price 1000 + k; RP and CF run
// the boxes on the engine in virtual time without an installation, answered by timed keys from
// the first observation (OPEN_FIRST). The ship is SM. SM-2 runs REPAIRS' refusal; TRC-2 exists only
// under SJPORT_TRACE (SCRATCH/trc2); X-26 and X-27 are the exits build's AD-17 cases.
//
// [DR-1.0.1 #240] The captain's log (TA-1.0.1.8 §4.6; coding plan CP_240 D-6): SM-2's L meets no
// current game ("NO LOG ENTRIES."), and SM-6 opens the LOG screen on a 3-line CAPLOG.LOG of the
// current game SCRATCH/sm6 and leaves it back to the menu; space.log tests the screen itself.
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

// [DR-1.0.1 #239] Both builds have a scratch folder (sjport_add_scratch_test, CP_239 §3).
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH
#define PATH_LEN 1024

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum { W = 320, H = 200, SEED = 0x2468ACE1, LIGHT = 0x11, FACE = 0x22, DARK = 0x33 };

// The view (CP_238 F-3) and the two save buffers' bytes; the box's corner and the menu's colour.
enum {
    VX1 = 8,
    VY1 = 7,
    VX2 = 0xA7,
    VY2 = 0x8E,
    VW = 160,
    VH = 136,
    SAVE_SF = 24000,
    SAVE_OP = 22000,
    BX = 0xB0,
    BY = 0x17,
    COLOR = 0x20
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 32, LOG_NAME = 160 };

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

static FONT *f_one;
static DRAWBUF *tgt;
static uint8_t save_sf[SAVE_SF], save_op[SAVE_OP];

// The identity font (gui.controls) for every font: a glyph's rows are its character's code, but
// the space is blank, so that WEAPON STATUS's rows padded to 30 characters draw nothing past the
// list.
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

static void fonts_identity(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 4);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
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

// A block for an image slot.
static uint8_t *block(void)
{
    uint8_t *b = mem_alloc("image", 16);
    if (b == NULL) {
        exit(98);
    }
    return b;
}

// A weapon slot: id, NUL-padded name, weight, charges; the ship's slot item the id.
static void item_set(int slot, int16_t id, const char *name, uint16_t weight, uint8_t charges)
{
    ITEM *it = &g_world.game.weapons[slot];
    memset(it, 0, sizeof *it);
    it->id = id;
    it->weight = weight;
    it->charges = charges;
    snprintf(it->name, sizeof it->name, "%s", name);
    g_world.game.ship.slots[slot].item = id;
}

// SM (CP_238 §4): STAR OF TORIL, type 10, picture 9 (DRAGONFLY), tonnage 10, 100' x 20', cargo
// 6 with 3 loaded, crew 7 of 3-10, hull 6/10, air 120 fresh, maneuver 2, speed 4, landing 2, ram
// 0, no options, material 0, helm 3, its party, weapons_items the World's weapons; g_party 9 alive;
// weapons in slots 1 (LIGHT BALLISTA: 2 lb, range 10/20/30, reload 3, damage {6, 2, 1}, charges
// 1), 3 (HEAVY CATAPULT, 5) and 9 (MEDIUM JETTISON, 1); slots 0, 2 and 8 empty (id 0, item 0)
// with the names SLOT ZERO, SLOT TWO, SLOT EIGHT and weights 7, 11, 13, charges 0; no cargo job,
// bars off, not docking, no fight, the tick count 0.
static void sm_base(void)
{
    SF3_GAME *g = &g_world.game;
    SHIP *s = &g->ship;
    memset(s, 0, sizeof *s);
    s->type = 10;
    s->picture = 9;
    s->tonnage = 10;
    s->length = 100;
    s->width = 20;
    s->cargo_capacity = 6;
    s->cargo_load = 3;
    s->crew_min = 3;
    s->crew_max = 10;
    s->crew = 7;
    s->hull = 6;
    s->hull_max = 10;
    s->air = 120;
    s->maneuver = 2;
    s->speed = 4;
    s->landing = 2;
    s->helm = 3;
    s->party = 1;
    s->weapons_items = g->weapons;
    snprintf(s->name, sizeof s->name, "%s", "STAR OF TORIL");
    g_party.crew_alive = 9;
    memset(g->weapons, 0, sizeof g->weapons);
    item_set(1, 51, "LIGHT BALLISTA", 2, 1);
    g->weapons[1].range[0] = 10;
    g->weapons[1].range[1] = 20;
    g->weapons[1].range[2] = 30;
    g->weapons[1].reload = 3;
    g->weapons[1].damage_sm.sides = 6;
    g->weapons[1].damage_sm.count = 2;
    g->weapons[1].damage_sm.bonus = 1;
    item_set(3, 55, "HEAVY CATAPULT", 5, 1);
    item_set(9, 58, "MEDIUM JETTISON", 1, 1);
    item_set(0, 0, "SLOT ZERO", 7, 0);
    item_set(2, 0, "SLOT TWO", 11, 0);
    item_set(8, 0, "SLOT EIGHT", 13, 0);
    g->cargo_job.active = 0;
    g_prefs.hp_bars = 0;
    g_world.dgroup.docking = 0;
    g_world.dgroup.combat_state = 0;
    g_world.dgroup.wild_tick_count = 0;
}

// The modules the screens touch at their program image, virtual time at 0 on the fixed clock with
// observer, the log empty. [maintenance #389]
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

// The target current with its erase stack, the identity font, the colours, the view's rectangle,
// g_save_buffer holding the view's pattern row by row (the rest EEh), save_op_buffer EEh, SM.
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
    fonts_identity();
    g_gui_color_light = LIGHT;
    g_gui_color_face = FACE;
    g_gui_color_dark = DARK;
    RECT view = {VX1, VY1, VX2, VY2};
    g_view_rect = view;
    memset(save_sf, 0xEE, sizeof save_sf);
    for (int y = 0; y < VH; y++) {
        for (int x = 0; x < VW; x++) {
            save_sf[y * VW + x] = spat(VX1 + x, VY1 + y);
        }
    }
    g_save_buffer = save_sf;
    memset(save_op, 0xEE, sizeof save_op);
    g_sf3.save_op_buffer = save_op;
    sm_base();
    g_rand.seed = SEED;
    return true;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// The specifications' open has ended: SHOWSHP reset (its bounds' corner) and, not docking, the
// first frame drawn (image 0's unpack id given out), past the file loads, which take virtual time.
static bool specs_open_ended(void)
{
    if (g_gui_bounds_x1 != 0xC8 || g_gui_bounds_y1 != 0x7D) {
        return false;
    }
    const uint8_t *img = g_sf3.enemy_ship_images[0];
    return g_world.dgroup.docking != 0 || (img != NULL && (img[2] | img[3]) != 0);
}

// The pattern palette, as the DAC holds it at the call.
static uint8_t pal_saved[768];

// The sandbox (the header's): the engine with observer, the installation, lib_init(3), the screen,
// sysmenu_load's panel with its next NULL and saving 0, the nine enemy blocks, the palette.
static bool sandbox_setup(void (*observer)(uint64_t now, void *ctx))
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
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = block();
    }
    for (int i = 0; i < 768; i++) {
        g_palette[i] = (uint8_t)((i * 37 + 11) & 0x3F);
    }
    video_set_palette(g_palette);
    memcpy(pal_saved, g_palette, sizeof pal_saved);
    g_rand.seed = SEED;
    return true;
}

// [DR-1.0.1 #239] [DR-1.0.1 #248] [DR-1.0.1 #259] The holds, in both builds (CP_248 X-28-X-38
// write them too).

// A cargo record: id, item, kind, amount, price, a name of its own.
static CARGO crec(int16_t id, int16_t item, uint8_t kind, uint16_t amount, int32_t price)
{
    CARGO c;
    memset(&c, 0, sizeof c);
    c.id = id;
    c.item = item;
    c.kind = kind;
    c.amount = amount;
    c.price = price;
    snprintf(c.name, sizeof c.name, "RECORD %d", (int)id);
    return c;
}

// CP_239 §4's records: ELM PLANKS (138), IRON ORE (146), CATTLE (180), ELM PLANKS of kind 2,
// STEEL (147), items 1150 and 1151, all of kind 1 but W2; A(a, p) a kind-1 record of price p.
#define WOOD(id, a) crec((id), 138, 1, (a), 0)
#define ORE(id, a) crec((id), 146, 1, (a), 0)
#define CATTLE(id, a) crec((id), 180, 1, (a), 0)
#define WOOD2(id, a) crec((id), 138, 2, (a), 0)
#define STEEL(id, a) crec((id), 147, 1, (a), 0)
#define X1150(id, a) crec((id), 1150, 1, (a), 0)
#define X1151(id, a) crec((id), 1151, 1, (a), 0)
#define AREC(id, a, p) crec((id), 500, 1, (a), (p))

static char hold_dir[PATH_LEN];

// DEFAULT.CRG in the current game: the count word count, then n records.
static bool hold_write(const CARGO *recs, int count, int n)
{
    size_t size = 2 + (size_t)n * CARGO_SIZE;
    uint8_t *b = calloc(size, 1);
    if (b == NULL) {
        return false;
    }
    b[0] = (uint8_t)(count & 0xFF);
    b[1] = (uint8_t)((count >> 8) & 0xFF);
    for (int i = 0; i < n; i++) {
        world_cargo_write(&recs[i], b + 2 + (size_t)i * CARGO_SIZE);
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRG", hold_dir);
    bool ok = host_save_file(path, b, size);
    free(b);
    return ok;
}

// SCRATCH/<leaf>/current (and save) fresh as the current game, with DEFAULT.CRG holding n records
// (none for n -1).
static bool hold_place(const char *leaf, const CARGO *recs, int n)
{
    char root[PATH_LEN];
    char sav[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(hold_dir, sizeof hold_dir, "%s/current", root);
    snprintf(sav, sizeof sav, "%s/save", root);
    if (!host_remove_tree(hold_dir) || !host_remove_tree(sav) || !host_make_dirs(hold_dir) ||
        !host_make_dirs(sav)) {
        return false;
    }
    FilesPlaces p = {.save_folder = sav, .current_folder = hold_dir};
    files_set_places(&p);
    return n < 0 || hold_write(recs, n, n);
}

// [DR-1.0.1 #248] A named record of CARGO STATUS's cases: id, kind 1, quantity, amount.
static CARGO cg_rec(int16_t id, const char *name, uint16_t quantity, uint16_t amount)
{
    CARGO c = crec(id, (int16_t)(100 + id), 1, amount, 10);
    c.quantity = quantity;
    memset(c.name, 0, sizeof c.name);
    snprintf(c.name, sizeof c.name, "%s", name);
    return c;
}

#ifndef SPACE_SHIPMENU_EXITS

// [DR-1.0.1 #248] The stamped holds (CP_248 D-5): record i id i, item 200 + i mod 50, kind 1,
// quantity i mod 97 + 1, amount 7i + 1 (16-bit), price i, name "L%05d", so neighbours and records
// 256 apart differ. [DR-1.0.1 #259] Here since X-39 left (CP_259 D-4).
static CARGO held[32767];

static void big_stamp(int n)
{
    for (int i = 0; i < n; i++) {
        CARGO *c = &held[i];
        memset(c, 0, sizeof *c);
        c->id = (int16_t)i;
        c->item = (int16_t)(200 + i % 50);
        c->kind = 1;
        c->quantity = (uint16_t)(i % 97 + 1);
        c->amount = (uint16_t)(7 * i + 1);
        c->price = i;
        snprintf(c->name, sizeof c->name, "L%05d", i);
    }
}

#define MS 1000000ULL
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

static DRAWBUF *ref; // the expected pictures are drawn here

// Set-1 make codes of the keys the cases press (arrows and Home extended).
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_V = 0x2F,
    K_C = 0x2E,
    K_W = 0x11,
    K_R = 0x13,
    K_L = 0x26,
    K_M = 0x32,
    K_X = 0x2D,
    K_I = 0x17,
    K_Z = 0x2C,
    K_Y = 0x15,
    K_F1 = 0x3B,
    K_F3 = 0x3D,
    K_UP = 0x48,
    K_DOWN = 0x50,
    K_HOME = 0x47
};

// ------------------------------------------------------------------------------ timed acts

typedef enum { A_PUSH, A_SNAP, A_CALL, A_COUNT } ActKind;

typedef struct Act {
    uint64_t at;
    ActKind kind;
    HostInput in;
    int slot;
    void (*fn)(void);
    uint32_t count;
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
    uint8_t pal[768], dac[768];
    int16_t n_erase;
    uint16_t erase_enabled;
} Snap;

static Snap snaps[10];

// What tells the observer the screen is open: SHIP after the panel; the specifications' open
// ended (specs_open_ended); WEAPON STATUS's passthrough 7 with its list's reset, the open's last
// step; INFO's reset; or the first observation (a box).
// [DR-1.0.1 #248] OPEN_CARGO: CARGO STATUS's passthrough 7 with its chain's reset bounds (B4h,
// 25h), POOL lying left of the list.
typedef enum { OPEN_SHIP, OPEN_SPECS, OPEN_STATUS, OPEN_INFO, OPEN_FIRST, OPEN_CARGO } OpenTest;
static OpenTest open_test;

static bool open_seen(void)
{
    switch (open_test) {
    case OPEN_SHIP:
        return g_panel_last_button != NULL && g_panel_last_button->next != NULL;
    case OPEN_SPECS:
        return specs_open_ended();
    case OPEN_STATUS:
        return kbd_set_passthrough(-1) == 7 && g_gui_bounds_x1 == 0xB6 && g_gui_bounds_y1 == 0x25;
    case OPEN_INFO:
        return g_gui_bounds_x1 == 0xE2 && g_gui_bounds_y1 == 0x64;
    case OPEN_CARGO:
        return kbd_set_passthrough(-1) == 7 && g_gui_bounds_x1 == 0xB4 && g_gui_bounds_y1 == 0x25;
    default:
        return true;
    }
}

static void snap_take(Snap *s)
{
    s->taken = true;
    memcpy(s->pic, tgt->bits, sizeof s->pic);
    memcpy(s->pal, g_palette, sizeof s->pal);
    memcpy(s->dac, host_dac(), sizeof s->dac);
    s->n_erase = tgt->n_erase;
    s->erase_enabled = g_drawbuf_erase_enabled;
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    now_ns = now;
    if (!opened && open_seen()) {
        opened = true;
        open_at = now;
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
        case A_COUNT:
            g_world.dgroup.wild_tick_count = a->count;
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

static void button(int step, uint8_t which, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, which, x, y, 0};
    push(step, in);
}

// [DR-1.0.1 #252] The mouse moved to (x, y).
static void move_to(int step, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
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
    button(step, 1, true, 0x60, 0xA0);
    button(step, 1, false, 0x60, 0xA0);
}

static void snap(int step, int slot)
{
    snaps[slot].taken = false;
    act_new(step, A_SNAP)->slot = slot;
}

static void call_at(int step, void (*fn)(void)) { act_new(step, A_CALL)->fn = fn; }

static void count_at(int step, uint32_t count) { act_new(step, A_COUNT)->count = count; }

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

// The sandbox start with the open test t; no acts, no snapshots.
static bool start(OpenTest t)
{
    if (!sandbox_setup(time_seen) || !ref_make()) {
        return false;
    }
    acts_n = 0;
    opened = false;
    open_test = t;
    memset(snaps, 0, sizeof snaps);
    return true;
}

#define CASE_START(t)                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(start(t));                                                                     \
    } while (0)

// The draw cases' start: the engine, the screen and ref, no files and no time.
static bool plain_start(void) { return engine_start(NULL) && screen_ready() && ref_make(); }

// ------------------------------------------------------------------------------ the run

typedef struct RunOut {
    bool opened, no_draw, reset;
    long long live; // the blocks after less before
} RunOut;

static RunOut R;
static int16_t menu_ret;
static int info_slot;
static SHIP other; // a passed ship other than ours (SS-6, DR-2)

static void go_menu(void) { menu_ret = ship_menu(); }
static void go_specs(void) { ship_specs_screen(&g_world.game.ship, COLOR); }
static void go_specs_other(void) { ship_specs_screen(&other, COLOR); }
static void go_status(void) { weapon_status_screen(g_world.game.weapons, COLOR); }
static void go_info(void) { weapon_info_show(&g_world.game.weapons[info_slot], COLOR); }
static void go_sysmenu(void) { sysmenu_run(2); }

// fn with the acts scheduled before it; the acts are dropped after it.
static void run(void (*fn)(void))
{
    memset(&R, 0, sizeof R);
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    opened = false;
    log_n = 0;
    menu_ret = -99;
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

// The log equal to want's n entries.
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0;
    }
    if (!ok) {
        fprintf(stderr, "want %zu log entries, got %zu\n", n, log_n);
    }
    return ok;
}

#define LOG_IS(want) log_is((want), COUNT(want))
#define LOG_EMPTY() log_is(NULL, 0)

// Every run: opened, no draw, the blocks' count.
#define EXPECT_RUN(live_delta)                                                                     \
    do {                                                                                           \
        EXPECT_TRUE(R.opened);                                                                     \
        EXPECT_TRUE(R.no_draw);                                                                    \
        EXPECT_EQ(N(live_delta), N(R.live));                                                       \
    } while (0)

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

static bool picture_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, 0, 0, W - 1, H - 1);
}

// The view, the specifications' and WEAPON STATUS's box, the op area, INFO's box.
static bool view_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, VX1, VY1, VX2, VY2);
}

static bool box_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, BX, BY, BX + 0x8C, BY + 0x76);
}

static bool op_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, 0xAA, 4, 0x13F, 0x92);
}

static bool info_equal(const char *what, const uint8_t *got)
{
    return region_equal(what, got, 0xB2, 0x21, 0x137, 0x8B);
}

// ref filled with the pattern and current; tgt current again.
static void ref_on(void)
{
    fill_spat(ref);
    drawbuf_select(ref);
}

static void ref_off(void) { drawbuf_select(tgt); }

// The panel as button_panel_redraw draws it with the panel's next severed.
static void ref_panel(void)
{
    GADGET *keep = g_panel_last_button->next;
    g_panel_last_button->next = NULL;
    button_panel_redraw();
    g_panel_last_button->next = keep;
}

// A fresh SHIP.BTN drawn by gui_redraw_buttons.
static void ref_ship_chain(void)
{
    GADGET *c = btn_load("ship");
    gui_redraw_buttons(c);
    gui_controls_free(c);
}

// The zeroed panel (B2h, 19h) 87h x 74h, flags 40h, drawn raised.
static void ref_box_panel(void)
{
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = 0xB2;
    panel.y = 0x19;
    panel.w = 0x87;
    panel.h = 0x74;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
}

// name's buttons coloured 20h and moved by (B0h, 17h); *ok when they are two, at (x0, 7Dh) and
// (F8h, 7Dh), ids 14h and 15h.
static GADGET *ref_buttons(const char *name, int16_t x0, bool *ok)
{
    GADGET *list = btn_load(name);
    int n = 0;
    for (GADGET *g = list; g != NULL; g = g->next) {
        if (g->type != 1 || g->data == NULL) {
            exit(98);
        }
        ((GUI_BUTTON *)g->data)->color = COLOR;
        g->x = (int16_t)(g->x + BX);
        g->y = (int16_t)(g->y + BY);
        n++;
    }
    *ok = n == 2 && list->x == x0 && list->y == 0x7D && list->id == 0x14 && list->next->x == 0xF8 &&
          list->next->y == 0x7D && list->next->id == 0x15;
    return list;
}

// Page 1's values as F-4 prints them, or its bars' fills and colours.
typedef struct MainWant {
    const char *name, *type, *crew, *crew_max, *hull, *hull_max, *air, *quality, *helm, *ram, *man,
        *rating, *landing;
    bool bars;
    int16_t crew_fill, crew_color, hull_fill, hull_color, air_fill, air_color;
} MainWant;

static const MainWant MAIN_BASE = {"STAR OF TORIL",
                                   "DRAGONFLY",
                                   "7",
                                   "10",
                                   "6",
                                   "10",
                                   "120",
                                   "FRESH",
                                   "MINOR HELM",
                                   "NONE",
                                   "C",
                                   "4",
                                   "LAND ONLY",
                                   false,
                                   0,
                                   0,
                                   0,
                                   0,
                                   0,
                                   0};

// Page 1 at (x, y) in COLOR on the current target (CP_238 F-4's literals): the fill (x + 2, y + 2)-
// (x + 87h, y + 64h), the title 84h wide at (x, y + 4), the rows from y + 10h, 8 apart, labels at
// x + 5, values in 0Fh at their columns.
static void ref_main(int16_t x, int16_t y, const MainWant *w)
{
    RECT r = {(int16_t)(x + 2), (int16_t)(y + 2), (int16_t)(x + 0x87), (int16_t)(y + 0x64)};
    gfx_set_color(FACE);
    gfx_fill_rect(&r);
    gui_draw_title(0x84, x, (int16_t)(y + 4), w->name);
    int16_t lx = (int16_t)(x + 5);
    text_draw_shadowed(lx, (int16_t)(y + 0x10), COLOR, "TYPE:");
    text_draw_shadowed((int16_t)(x + 0x1E), (int16_t)(y + 0x10), 0x0F, w->type);
    text_draw_shadowed(lx, (int16_t)(y + 0x18), COLOR, "CREW:");
    if (w->bars) {
        gui_draw_bar((int16_t)(x + 0x22), (int16_t)(y + 0x18), w->crew_color, 100, w->crew_fill);
    } else {
        text_draw_shadowed((int16_t)(x + 0x2D), (int16_t)(y + 0x18), COLOR, "/");
        text_draw_shadowed((int16_t)(x + 0x1F), (int16_t)(y + 0x18), 0x0F, w->crew);
        text_draw_shadowed((int16_t)(x + 0x37), (int16_t)(y + 0x18), 0x0F, w->crew_max);
    }
    text_draw_shadowed(lx, (int16_t)(y + 0x20), COLOR, "HULL:");
    if (w->bars) {
        gui_draw_bar((int16_t)(x + 0x22), (int16_t)(y + 0x20), w->hull_color, 100, w->hull_fill);
    } else {
        text_draw_shadowed((int16_t)(x + 0x2C), (int16_t)(y + 0x20), COLOR, "/");
        text_draw_shadowed((int16_t)(x + 0x1E), (int16_t)(y + 0x20), 0x0F, w->hull);
        text_draw_shadowed((int16_t)(x + 0x36), (int16_t)(y + 0x20), 0x0F, w->hull_max);
    }
    if (w->bars) {
        text_draw_shadowed(lx, (int16_t)(y + 0x28), COLOR, "AIR:");
        gui_draw_bar((int16_t)(x + 0x22), (int16_t)(y + 0x28), w->air_color, 100, w->air_fill);
    } else {
        text_draw_shadowed(lx, (int16_t)(y + 0x28), COLOR, "DAYS OF AIR:");
        text_draw_shadowed((int16_t)(x + 0x3F), (int16_t)(y + 0x28), 0x0F, w->air);
    }
    text_draw_shadowed(lx, (int16_t)(y + 0x30), COLOR, "AIR QUALITY:");
    text_draw_shadowed((int16_t)(x + 0x3C), (int16_t)(y + 0x30), 0x0F, w->quality);
    text_draw_shadowed(lx, (int16_t)(y + 0x38), COLOR, "POWER SOURCE:");
    text_draw_shadowed((int16_t)(x + 0x46), (int16_t)(y + 0x38), 0x0F, w->helm);
    text_draw_shadowed(lx, (int16_t)(y + 0x40), COLOR, "RAM:");
    text_draw_shadowed((int16_t)(x + 0x1E), (int16_t)(y + 0x40), 0x0F, w->ram);
    text_draw_shadowed(lx, (int16_t)(y + 0x48), COLOR, "MANEUVERABILITY:");
    text_draw_shadowed((int16_t)(x + 0x52), (int16_t)(y + 0x48), 0x0F, w->man);
    text_draw_shadowed(lx, (int16_t)(y + 0x50), COLOR, "SHIPS RATING:");
    text_draw_shadowed((int16_t)(x + 0x46), (int16_t)(y + 0x50), 0x0F, w->rating);
    text_draw_shadowed(lx, (int16_t)(y + 0x58), COLOR, "LANDING:");
    text_draw_shadowed((int16_t)(x + 0x2F), (int16_t)(y + 0x58), 0x0F, w->landing);
}

// Page 2's values as F-5 prints them; the OPTIONS lines.
typedef struct MoreWant {
    const char *keel, *beam, *tonnage, *capacity, *space, *material;
    const char *opts[5];
    int nopts;
} MoreWant;

static const MoreWant MORE_BASE = {"100'", "20'", "10", "6", "-5", "WD", {"NONE"}, 1};

// Page 2 at (x, y) (CP_238 F-5's literals): the fill (x + 2, y + 0Ah)-(x + 87h, y + 64h), the
// rows from y + 10h, the OPTIONS lines at x + 2Fh from y + 40h, 8 apart.
static void ref_more(int16_t x, int16_t y, const MoreWant *w)
{
    RECT r = {(int16_t)(x + 2), (int16_t)(y + 0x0A), (int16_t)(x + 0x87), (int16_t)(y + 0x64)};
    gfx_set_color(FACE);
    gfx_fill_rect(&r);
    int16_t lx = (int16_t)(x + 5);
    static const char *const labels[6] = {
        "KEEL LENGTH:",    "BEAM LENGTH:",           "TONNAGE:",
        "CARGO CAPACITY:", "CARGO SPACE REMAINING:", "SHIP MATERIAL:"};
    static const int16_t cols[6] = {0x3C, 0x3E, 0x2F, 0x4F, 0x70, 0x47};
    const char *values[6] = {w->keel, w->beam, w->tonnage, w->capacity, w->space, w->material};
    for (int i = 0; i < 6; i++) {
        int16_t row = (int16_t)(y + 0x10 + 8 * i);
        text_draw_shadowed(lx, row, COLOR, labels[i]);
        text_draw_shadowed((int16_t)(x + cols[i]), row, 0x0F, values[i]);
    }
    text_draw_shadowed(lx, (int16_t)(y + 0x40), COLOR, "OPTIONS:");
    for (int i = 0; i < w->nopts; i++) {
        text_draw_shadowed((int16_t)(x + 0x2F), (int16_t)(y + 0x40 + 8 * i), 0x0F, w->opts[i]);
    }
}

// The specifications' box (CP_238 F-2) on ref: the panel redrawn, the zeroed panel, SHOWSHP placed
// and drawn, page 1, and page 2 over it when more; *ok as ref_buttons'.
static void ref_specs_box(const MainWant *m, const MoreWant *more, bool *ok)
{
    ref_on();
    ref_panel();
    ref_box_panel();
    GADGET *b = ref_buttons("showshp", 0xC8, ok);
    gui_draw_controls(b);
    gui_controls_free(b);
    ref_main(BX, BY, m);
    if (more != NULL) {
        ref_more(BX, BY, more);
    }
    ref_off();
}

// OFFSET.DAT's record of a picture (16 bearings, dx and dy signed bytes).
static int8_t off_dx[16], off_dy[16];

static uint8_t *game_file(const char *rel, size_t *n)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", game_dir(), rel);
    uint8_t *b = host_load_file(path, n);
    if (b == NULL) {
        exit(98);
    }
    return b;
}

static void offsets_read(int picture)
{
    size_t n = 0;
    uint8_t *b = game_file("ART/OFFSET.DAT", &n);
    if (n < (size_t)(picture + 1) * 32) {
        exit(98);
    }
    for (int i = 0; i < 16; i++) {
        off_dx[i] = (int8_t)b[picture * 32 + 2 * i];
        off_dy[i] = (int8_t)b[picture * 32 + 2 * i + 1];
    }
    host_free(b);
}

// The image file ART/<name>.MSH equal to the block's first bytes but the unpack id (+2), which a
// draw writes.
static bool image_is(const uint8_t *img, const char *name)
{
    if (img == NULL) {
        return false;
    }
    char rel[64];
    snprintf(rel, sizeof rel, "ART/%s.MSH", name);
    size_t n = 0;
    uint8_t *file = game_file(rel, &n);
    bool ok = n > 4 && memcmp(img, file, 2) == 0 && memcmp(img + 4, file + 4, n - 4) == 0;
    host_free(file);
    return ok;
}

// One frame (CP_238 F-3's literals) on the current target: the view filled with 0, SHP<picture>S<i>
// unpacked and blitted in mode m at (58h - w / 2 + dx[b], 4Bh - h / 2 + dy[b]), clipped to the
// view; *ok when the image is packed and holds pixels.
static void ref_frame(int picture, int i, int16_t m, int b, bool *ok)
{
    gfx_fill_area(0, VX1, VY1, VX2, VY2);
    char rel[64];
    snprintf(rel, sizeof rel, "ART/SHP%dS%d.MSH", picture, i);
    size_t n = 0;
    uint8_t *img = game_file(rel, &n);
    uint16_t w = (uint16_t)(img[4] | img[5] << 8);
    uint16_t h = (uint16_t)(img[6] | img[7] << 8);
    uint16_t packed = (uint16_t)(img[0] | img[1] << 8);
    static uint8_t buf[14000];
    memset(buf, 0, sizeof buf);
    *ok = (img[8] & 8) != 0 && w > 0 && h > 0 && (uint32_t)w * h <= sizeof buf;
    (void)msh_unpack(img + 9, buf, packed, (uint16_t)sizeof buf);
    RECT view = {VX1, VY1, VX2, VY2};
    gfx_blit_scaled_clipped(m, buf, (int16_t)w, (int16_t)h, 0, 0, (int16_t)w, (int16_t)h,
                            g_gfx_target_bits, g_gfx_target_stride,
                            (int16_t)(0x58 - (w >> 1) + off_dx[b]),
                            (int16_t)(0x4B - (h >> 1) + off_dy[b]), (int16_t)w, (int16_t)h, &view);
    host_free(img);
}

// The snapshot's view equal to the frame (asserted taken, the image packed).
#define EXPECT_FRAME_IS(slot, i, m, b)                                                             \
    do {                                                                                           \
        ASSERT_TRUE(snaps[(slot)].taken);                                                          \
        bool ok_ = false;                                                                          \
        ref_on();                                                                                  \
        ref_frame(9, (i), (int16_t)(m), (b), &ok_);                                                \
        ref_off();                                                                                 \
        ASSERT_TRUE(ok_);                                                                          \
        EXPECT_TRUE(view_equal("frame", snaps[(slot)].pic));                                       \
    } while (0)

// WEAPON STATUS's controls on ref (CP_238 F-6's literals): the list at (B6h, 25h) 6Ch x 53h in
// 27h, colours 1Eh, 1, 14h, 4, bar 1Eh, rows of 8 px, font 1, not markable; the slider at (126h,
// 25h) 0Fh x 53h, face + 2, flags 5, 0-52h, its knob ks-ke.
static int16_t ref_mark;

static void ref_ws_gadgets(GADGET *list, GUI_LIST *lr, GADGET *slider, GUI_SLIDER *sr, char **rows,
                           int16_t count, int16_t current, int16_t top, int16_t ks, int16_t ke)
{
    memset(sr, 0, sizeof *sr);
    sr->max = 0x52;
    sr->knob_start = ks;
    sr->knob_end = ke;
    memset(slider, 0, sizeof *slider);
    slider->id = 0x3EA;
    slider->type = 2;
    slider->x = 0x126;
    slider->y = 0x25;
    slider->w = 0x0F;
    slider->h = 0x53;
    slider->color = FACE + 2;
    slider->flags = 5;
    slider->data = sr;
    memset(lr, 0, sizeof *lr);
    lr->color = 0x1E;
    lr->color_marked = 1;
    lr->color_current = 0x14;
    lr->color_current_marked = 4;
    lr->bar_color = 0x1E;
    lr->row_height = 8;
    lr->count = count;
    lr->top = top;
    lr->current = current;
    lr->font = 1;
    lr->marks = &ref_mark;
    lr->items = rows;
    memset(list, 0, sizeof *list);
    list->id = 0x3E9;
    list->type = 4;
    list->x = 0xB6;
    list->y = 0x25;
    list->w = 0x6C;
    list->h = 0x53;
    list->color = 0x27;
    list->data = lr;
    list->next = slider;
}

// WEAPON STATUS's box on ref: the panel redrawn, the zeroed panel, SWLOOK placed, the title
// "SHIP WEAPONS" 84h wide at (B0h, 1Bh), then the list, the slider and SWLOOK drawn; after_info,
// as INFO leaves it.
static void ref_ws_box(char **rows, int16_t count, int16_t current, int16_t ks, int16_t ke,
                       bool after_info, bool *ok)
{
    ref_on();
    ref_panel();
    ref_box_panel();
    GADGET *b = ref_buttons("swlook", 0xCA, ok);
    gui_draw_title(0x84, BX, 0x1B, "SHIP WEAPONS");
    font_set(g_font_normal);
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_ws_gadgets(&list, &lr, &slider, &sr, rows, count, current, 0, ks, ke);
    slider.next = b;
    gui_draw_controls(&list);
    if (after_info) {
        // INFO's area left in the face colour, then the chain and SWLOOK drawn again.
        RECT r = {0xB2, 0x21, 0x137, 0x8B};
        gfx_set_color(FACE);
        gfx_fill_rect(&r);
        slider.flags |= 4;
        gui_draw_controls(&list);
        gui_redraw_buttons(b);
    }
    gui_controls_free(b);
    ref_off();
}

// The list alone and the slider alone on ref.
static void ref_ws_list(char **rows, int16_t count, int16_t current, int16_t top)
{
    ref_on();
    font_set(g_font_normal);
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_ws_gadgets(&list, &lr, &slider, &sr, rows, count, current, top, 0, 10);
    gui_list_draw(&list);
    ref_off();
}

static void ref_ws_slider(int16_t ks, int16_t ke)
{
    ref_on();
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_ws_gadgets(&list, &lr, &slider, &sr, NULL, 0, 0, 0, ks, ke);
    gui_slider_draw(&slider);
    ref_off();
}

static bool ws_list_equal(const uint8_t *got)
{
    return region_equal("list", got, 0xB5, 0x24, 0x122, 0x78);
}

static bool ws_slider_equal(const uint8_t *got)
{
    return region_equal("slider", got, 0x125, 0x24, 0x135, 0x78);
}

// INFO's values as F-7 prints them.
typedef struct InfoWant {
    const char *name, *s, *m, *l, *reload, *damage, *status;
} InfoWant;

static const InfoWant INFO_BALLISTA = {"LIGHT BALLISTA", "10", "20", "30", "3", "2 - 7", "OK"};

// INFO's box on the current target (CP_238 F-7's literals): (B2h, 21h)-(137h, 8Bh) in the face
// colour, the rows from 27h, 8 apart, the labels in COLOR, the values in 0Fh, then the EXIT button
// (14h, group 3EBh) at (E2h, 64h) 1Eh x 0Fh, 'X', its flag 8 cleared, drawn.
static void ref_info(const InfoWant *w)
{
    RECT r = {0xB2, 0x21, 0x137, 0x8B};
    gfx_set_color(FACE);
    gfx_fill_rect(&r);
    static const char *const labels[7] = {
        "NAME:", "RANGE SHORT:", "MEDIUM:", "LONG:", "RELOAD TIME:", "DAMAGE:", "STATUS:"};
    static const int16_t lx[7] = {0xB5, 0xB5, 0xCB, 0xD7, 0xB5, 0xB5, 0xB5};
    static const int16_t vx[7] = {0xD0, 0xEF, 0xF0, 0xF0, 0xEE, 0xDA, 0xDA};
    const char *values[7] = {w->name, w->s, w->m, w->l, w->reload, w->damage, w->status};
    for (int i = 0; i < 7; i++) {
        int16_t row = (int16_t)(0x27 + 8 * i);
        text_draw_shadowed(lx[i], row, COLOR, labels[i]);
        text_draw_shadowed(vx[i], row, 0x0F, values[i]);
    }
    GADGET *g = gui_button_create(0x14, 0x3EB, 0xE2, 0x64, 0x1E, 0x0F, 'X', "E^XIT");
    if (g == NULL) {
        exit(98);
    }
    g->flags &= 0xFFF7u;
    gui_draw_controls(g);
    gui_controls_free(g);
}

// The snapshot's INFO box equal to w's.
#define EXPECT_INFO_IS(slot, w)                                                                    \
    do {                                                                                           \
        ASSERT_TRUE(snaps[(slot)].taken);                                                          \
        ref_on();                                                                                  \
        ref_info(w);                                                                               \
        ref_off();                                                                                 \
        EXPECT_TRUE(info_equal("info", snaps[(slot)].pic));                                        \
    } while (0)

// The rows WEAPON STATUS formats: "%-30.30s" of each name.
static char ws_text[10][40];
static char *ws_rows[10];

static void ws_rows_of(const char *const *names, int n)
{
    for (int i = 0; i < n; i++) {
        snprintf(ws_text[i], sizeof ws_text[i], "%-30.30s", names[i]);
        ws_rows[i] = ws_text[i];
    }
}

static const char *const SM_NAMES[3] = {"LIGHT BALLISTA", "HEAVY CATAPULT", "MEDIUM JETTISON"};

// Whether the picture holds colour c in the rectangle.
static bool holds(const uint8_t *pic, int x1, int y1, int x2, int y2, uint8_t c)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (pic[y * W + x] == c) {
                fprintf(stderr, "holds: %02Xh at (%d, %d)\n", c, x, y);
                return true;
            }
        }
    }
    return false;
}

// ----------------------------------------------------------------------- SM: ship_menu

// What the chain after the panel held at a call.
static int chain_n;
static int16_t chain_first, chain_last;

static void chain_note(void)
{
    chain_n = 0;
    for (GADGET *g = g_panel_last_button->next; g != NULL; g = g->next) {
        if (chain_n == 0) {
            chain_first = g->id;
        }
        chain_last = g->id;
        chain_n++;
    }
}

// SM-1 (CP_238 F-1): ESC, a right release, X: at the open SHIP (7 controls, ids 20-26) after the
// panel and drawn over the pattern; each returns 0, the panel's next NULL, SHIP freed, the
// dispatcher reset, the op area button_panel_redraw's, the log empty.
UTEST(shipmenu, SM_1_open_leave)
{
    for (int k = 0; k < 3; k++) {
        CASE_START(OPEN_SHIP);
        snap(1, 0);
        call_at(1, chain_note);
        if (k == 0) {
            key(2, K_ESC);
        } else if (k == 1) {
            right_click(2);
        } else {
            key(2, K_X);
        }
        chain_n = 0;
        run(go_menu);
        EXPECT_RUN(0);
        EXPECT_TRUE(R.reset);
        EXPECT_TRUE(LOG_EMPTY());
        EXPECT_EQ(N(0), N(menu_ret));
        EXPECT_TRUE(g_panel_last_button->next == NULL);
        EXPECT_EQ(N(7), N(chain_n));
        EXPECT_EQ(N(20), N(chain_first));
        EXPECT_EQ(N(26), N(chain_last));
        ASSERT_TRUE(snaps[0].taken);
        ref_on();
        ref_ship_chain();
        ref_off();
        EXPECT_TRUE(picture_equal("SHIP at the open", snaps[0].pic));
        ref_on();
        ref_panel();
        ref_off();
        EXPECT_TRUE(op_equal("op area after", tgt->bits));
    }
}

static void job_on(void) { g_world.game.cargo_job.active = 1; }

// [DR-1.0.1 #252] The dispatcher's bounds while a box is open, noted by a timed call: its OK
// button, at (144, 100) for a box centred unmoved (C3 gui_box_open: (159 - half + dx) + half -
// 0Fh and (99 - 16h + dy) + 17h for dx = dy = 0).
static int16_t box_at[4][2];
static int box_at_n;

static void box_at_note(void)
{
    if (box_at_n < 4) {
        box_at[box_at_n][0] = g_gui_bounds_x1;
        box_at[box_at_n][1] = g_gui_bounds_y1;
        box_at_n++;
    }
}

// [DR-1.0.1 #252] Whether the presented screen holds the target's pixels in (x1, y1)-(x2, y2).
static bool presented_region(int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        if (memcmp(g_screen + y * W + x1, tgt->bits + y * W + x1, (size_t)(x2 - x1 + 1)) != 0) {
            fprintf(stderr, "presented row %d differs from the target's\n", y);
            return false;
        }
    }
    return true;
}

// [DR-1.0.1 #252] The two snapshots' list regions (rows 24h to y2) equal.
static bool lists_same(const uint8_t *a, const uint8_t *b, int y2)
{
    for (int y = 0x24; y <= y2; y++) {
        if (memcmp(a + y * W + 0xB5, b + y * W + 0xB5, 0x122 - 0xB5 + 1) != 0) {
            fprintf(stderr, "the lists differ on row %d\n", y);
            return false;
        }
    }
    return true;
}

// Whether n boxes were noted, each at (144, 100).
static bool boxes_centred(int n)
{
    bool ok = box_at_n == n;
    for (int i = 0; i < box_at_n; i++) {
        if (box_at[i][0] != 144 || box_at[i][1] != 100) {
            fprintf(stderr, "box %d's OK at (%d, %d), want (144, 100)\n", i, box_at[i][0],
                    box_at[i][1]);
            ok = false;
        }
    }
    if (box_at_n != n) {
        fprintf(stderr, "%d boxes noted, want %d\n", box_at_n, n);
    }
    return ok;
}

// SM-2 (CP_238 F-1): C, R, L, M without a job (Enter closes the box), the job made active, M, a
// click on ^REPAIRS (id 23, (177, 69)), X: each press runs its entry and the menu stays; returns 0.
// [DR-1.0.1 #239] R and the click run ship_repair: no current game is set, so each gives "NO
// REPAIR MATERIAL IN CARGO.", closed by Enter (CP_239 D-10).
// [DR-1.0.1 #240] L runs log_screen: no current game is set, so it gives "NO LOG ENTRIES.", closed
// by an Enter added after L (CP_240 D-6).
// [DR-1.0.1 #248] C runs cargo_status_screen: no current game is set, so it gives "NO CARGO.",
// closed by an Enter added after C, the later acts one step on (CP_248 SM-2).
// [DR-1.0.1 #252] "NO LOG ENTRIES." and "NO CURRENT DELIVERY." centred unmoved while open (the
// audit's CONST-eb7a01e2, CONST-2b0e127a).
// [DR-1.0.1 #278] M with the job active opens the job's manifest (no "cargo_job_manifest" in the
// log), closed by ESC at step 11, the later acts one step on (CP_278 §4).
UTEST(shipmenu, SM_2_entries)
{
    CASE_START(OPEN_SHIP);
    box_at_n = 0;
    key(1, K_C);
    key(2, K_ENTER);
    key(3, K_R);
    key(4, K_ENTER);
    key(5, K_L);
    call_at(6, box_at_note);
    key(6, K_ENTER);
    key(7, K_M);
    call_at(8, box_at_note);
    key(8, K_ENTER);
    call_at(9, job_on);
    key(10, K_M);
    key(11, K_ESC);     // [DR-1.0.1 #278] the manifest
    click(12, 200, 72); // [DR-1.0.1 #278]
    key(13, K_ENTER);   // [DR-1.0.1 #278]
    key(14, K_X);       // [DR-1.0.1 #278]
    run(go_menu);
    EXPECT_RUN(0);
    EXPECT_TRUE(R.reset);
    // [DR-1.0.1 #278]
    static const char *const want[5] = {"box: NO CARGO.", "box: NO REPAIR MATERIAL IN CARGO.",
                                        "box: NO LOG ENTRIES.", "box: NO CURRENT DELIVERY.",
                                        "box: NO REPAIR MATERIAL IN CARGO."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(0), N(menu_ret));
    EXPECT_GE(N(now_ns), N(open_at + STEP(14))); // [DR-1.0.1 #278]
    EXPECT_TRUE(boxes_centred(2));
}

// [DR-1.0.1 #240] What a call saw of the LOG screen: passthrough 7 and the list's reset bounds
// (B6h, 25h) (CP_240 F-3).
static bool log_open_seen;

static void log_note(void)
{
    log_open_seen =
        kbd_set_passthrough(-1) == 7 && g_gui_bounds_x1 == 0xB6 && g_gui_bounds_y1 == 0x25;
}

// [DR-1.0.1 #240] SM-6 (CP_240 D-6): L on a 3-line CAPLOG.LOG of the current game SCRATCH/sm6, X,
// X: the LOG screen open, X back to the menu with the panel and SHIP redrawn (SHIP's 7 controls
// after the panel), X returns 0; no stub name and no box in the log.
UTEST(shipmenu, SM_6_log)
{
    CASE_START(OPEN_SHIP);
    char cur[PATH_LEN];
    char sav[PATH_LEN];
    char path[PATH_LEN];
    snprintf(cur, sizeof cur, "%s/sm6/current", SCRATCH);
    snprintf(sav, sizeof sav, "%s/sm6/save", SCRATCH);
    ASSERT_TRUE(host_remove_tree(cur) && host_remove_tree(sav) && host_make_dirs(cur) &&
                host_make_dirs(sav));
    FilesPlaces places = {.save_folder = sav, .current_folder = cur};
    files_set_places(&places);
    snprintf(path, sizeof path, "%s/CAPLOG.LOG", cur);
    static const char lines[] =
        "D000 OF X: T000 TEXT\nD001 OF X: T001 TEXT\nD002 OF X: T002 TEXT\n";
    ASSERT_TRUE(host_save_file(path, lines, sizeof lines - 1));
    log_open_seen = false;
    key(1, K_L);
    call_at(3, log_note);
    key(4, K_X);
    snap(6, 0);
    call_at(6, chain_note);
    key(7, K_X);
    chain_n = 0;
    run(go_menu);
    EXPECT_RUN(0);
    EXPECT_TRUE(R.reset);
    EXPECT_TRUE(LOG_EMPTY());
    EXPECT_TRUE(log_open_seen);
    EXPECT_EQ(N(0), N(menu_ret));
    EXPECT_EQ(N(7), N(chain_n));
    ASSERT_TRUE(snaps[0].taken);
    ref_on();
    ref_panel();
    ref_ship_chain();
    ref_off();
    EXPECT_TRUE(op_equal("op area after LOG", snaps[0].pic));
}

// [DR-1.0.1 #248] SM-7 (CP_248 SM-7): C on a hold [A, B, C] of the current game SCRATCH/sm7, X, X:
// CARGO STATUS open (a call's note), X back to the menu with the panel and SHIP redrawn, X returns
// 0; no stub name and no box in the log; DEFAULT.CRG as it was. CARGO STATUS's open: passthrough 7
// with its chain's reset bounds (B4h, 25h).
static void sm7_note(void)
{
    log_open_seen =
        kbd_set_passthrough(-1) == 7 && g_gui_bounds_x1 == 0xB4 && g_gui_bounds_y1 == 0x25;
}

UTEST(shipmenu, SM_7_cargo)
{
    CASE_START(OPEN_SHIP);
    CARGO r[3] = {crec(1, 101, 1, 100, 10), crec(2, 102, 1, 200, 10), crec(3, 103, 1, 300, 10)};
    ASSERT_TRUE(hold_place("sm7", r, 3));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRG", hold_dir);
    size_t n0 = 0;
    uint8_t *before = host_load_file(path, &n0);
    ASSERT_TRUE(before != NULL);
    log_open_seen = false;
    key(1, K_C);
    call_at(3, sm7_note);
    key(4, K_X);
    snap(6, 0);
    call_at(6, chain_note);
    key(7, K_X);
    chain_n = 0;
    run(go_menu);
    EXPECT_RUN(0);
    EXPECT_TRUE(R.reset);
    EXPECT_TRUE(LOG_EMPTY());
    EXPECT_TRUE(log_open_seen);
    EXPECT_EQ(N(0), N(menu_ret));
    EXPECT_EQ(N(7), N(chain_n));
    size_t n1 = 0;
    uint8_t *after = host_load_file(path, &n1);
    EXPECT_TRUE(after != NULL && n1 == n0 && memcmp(after, before, n0) == 0);
    host_free(before);
    host_free(after);
    ASSERT_TRUE(snaps[0].taken);
    ref_on();
    ref_panel();
    ref_ship_chain();
    ref_off();
    EXPECT_TRUE(op_equal("op area after CARGO STATUS", snaps[0].pic));
}

// SM-3 (CP_238 F-1): F3 returns 3 and F1 returns 1 (another group's id), SHIP freed.
UTEST(shipmenu, SM_3_panel_buttons)
{
    static const struct {
        uint8_t scan;
        int16_t ret;
    } rows[2] = {{K_F3, 3}, {K_F1, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CASE_START(OPEN_SHIP);
        key(1, rows[i].scan);
        run(go_menu);
        EXPECT_RUN(0);
        EXPECT_TRUE(LOG_EMPTY());
        EXPECT_EQ(N(rows[i].ret), N(menu_ret));
        EXPECT_TRUE(g_panel_last_button->next == NULL);
    }
}

// A group-100 control of id and hotkey appended at SHIP's end (freed with it).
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

static void append_27(void)
{
    append_id = 27;
    append_key = 'Z';
    chain_append();
}

static void append_19(void)
{
    append_id = 19;
    append_key = 'Y';
    chain_append();
}

// SM-4 (CP_238 F-1, the jump table's bound): group-100 controls of id 27 ('Z': k 7) and 19 ('Y': k
// FFFFh) appended: Z and Y run nothing and the menu stays open; X returns 0.
UTEST(shipmenu, SM_4_k_outside)
{
    CASE_START(OPEN_SHIP);
    call_at(0, append_27);
    call_at(0, append_19);
    key(1, K_Z);
    key(2, K_Y);
    key(3, K_X);
    run(go_menu);
    EXPECT_RUN(0);
    EXPECT_TRUE(LOG_EMPTY());
    EXPECT_EQ(N(0), N(menu_ret));
    EXPECT_GE(N(now_ns), N(open_at + STEP(3)));
}

// SM-5 (CP_238 F-1; space.menus OM-13's control): an MDA-labelled button first in
// g_screen_buttons, its frame recorded at step 1; with button_anims 1 the menu's passes update it
// (frame past 1), with 0 not (still 1).
static uint8_t sm5_data[0x401];
static MDA_ANIM sm5_anim;
static GADGET sm5_ctl;
static GUI_BUTTON sm5_rec;
static int16_t sm5_frame;

static void sm5_record(void) { sm5_frame = sm5_anim.frame; }

UTEST(shipmenu, SM_5_anims)
{
    for (int on = 1; on >= 0; on--) {
        CASE_START(OPEN_SHIP);
        memset(sm5_data, 0, sizeof sm5_data);
        sm5_data[8] = 250;
        for (int f = 0; f < 250; f++) {
            sm5_data[0x0C + 4 * f + 1] = 0x04;
        }
        sm5_data[0x400] = 0xFF;
        memset(&sm5_anim, 0, sizeof sm5_anim);
        sm5_anim.data = sm5_data;
        sm5_anim.frame = 1;
        memset(&sm5_ctl, 0, sizeof sm5_ctl);
        memset(&sm5_rec, 0, sizeof sm5_rec);
        sm5_ctl.id = 0x7E;
        sm5_ctl.type = 1;
        sm5_ctl.flags = 0xC0;
        sm5_ctl.data = &sm5_rec;
        sm5_rec.label = &sm5_anim;
        sm5_rec.group = 0x63;
        sm5_ctl.next = g_screen_buttons;
        g_screen_buttons = &sm5_ctl;
        g_prefs.button_anims = (uint8_t)on;
        sm5_frame = -1;
        call_at(1, sm5_record);
        key(3, K_ESC);
        run(go_menu);
        g_screen_buttons = sm5_ctl.next;
        EXPECT_RUN(0);
        ASSERT_GE(N(sm5_frame), N(1));
        if (on != 0) {
            EXPECT_GT(N(sm5_frame), N(1));
        } else {
            EXPECT_EQ(N(1), N(sm5_frame));
        }
    }
}

// --------------------------------------------------------------- SS: ship_specs_screen

// What the call at the open saw: SHP9S0-S8 in the nine slots, OFFSET.DAT's record 9.
static bool ss_images, ss_offsets;

static void specs_note(void)
{
    ss_images = true;
    for (int k = 0; k < 9; k++) {
        char name[16];
        snprintf(name, sizeof name, "SHP9S%d", k);
        ss_images = ss_images && image_is(g_sf3.enemy_ship_images[k], name);
    }
    ss_offsets = true;
    for (int b = 0; b < 16; b++) {
        if (g_ship_offsets[b].dx != off_dx[b] || g_ship_offsets[b].dy != off_dy[b]) {
            fprintf(stderr, "offsets[%d]: (%d, %d), want (%d, %d)\n", b, g_ship_offsets[b].dx,
                    g_ship_offsets[b].dy, off_dx[b], off_dy[b]);
        }
        ss_offsets =
            ss_offsets && g_ship_offsets[b].dx == off_dx[b] && g_ship_offsets[b].dy == off_dy[b];
    }
}

// SFWIN.MPL's palette: its first 0 and last 255, so its 768 bytes are the palette.
static bool sfwin_is(const uint8_t *pal)
{
    size_t n = 0;
    uint8_t *f = game_file("ART/SFWIN.MPL", &n);
    bool ok = n == 770 && f[0] == 0 && f[1] == 255 && memcmp(pal, f + 2, 768) == 0;
    host_free(f);
    return ok;
}

static bool images_none(void)
{
    for (int i = 0; i < 9; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            return false;
        }
    }
    return true;
}

// SS-1 (CP_238 F-2, F-3): the open: SFWIN in g_palette and the DAC; the panel, SHOWSHP at (C8h,
// 7Dh) and (F8h, 7Dh) in 20h, page 1 (DM-1's); SHP9S0-S8 loaded, OFFSET.DAT's record 9; the view 0
// with SHP9S0 unmirrored at F-3's place. X: the view back from g_save_buffer, the palette and the
// DAC back, the nine images freed and NULL (the test's nine blocks freed: -9), the panel redrawn
// with its next (a SHIP chain) drawn, SHOWSHP freed.
UTEST(shipmenu, SS_1_open_leave)
{
    CASE_START(OPEN_SPECS);
    offsets_read(9);
    GADGET *ship = btn_load("ship");
    g_panel_last_button->next = ship;
    ss_images = false;
    ss_offsets = false;
    snap(1, 0);
    call_at(1, specs_note);
    key(2, K_X);
    run(go_specs);
    EXPECT_RUN(-9);
    EXPECT_TRUE(LOG_EMPTY());
    EXPECT_TRUE(ss_images);
    EXPECT_TRUE(ss_offsets);
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(sfwin_is(snaps[0].pal));
    EXPECT_TRUE(sfwin_is(snaps[0].dac));
    bool ok = false;
    ref_specs_box(&MAIN_BASE, NULL, &ok);
    ASSERT_TRUE(ok);
    EXPECT_TRUE(box_equal("box", snaps[0].pic));
    EXPECT_FRAME_IS(0, 0, 0, 0);
    // After.
    EXPECT_TRUE(images_none());
    EXPECT_EQ(0, memcmp(g_palette, pal_saved, sizeof pal_saved));
    EXPECT_EQ(0, memcmp(host_dac(), pal_saved, sizeof pal_saved));
    ref_on();
    ref_panel();
    ref_ship_chain();
    ref_off();
    EXPECT_TRUE(op_equal("op area after", tgt->bits));
    ref_on();
    ref_off();
    EXPECT_TRUE(view_equal("view after", tgt->bits));
    g_panel_last_button->next = NULL;
    gui_controls_free(ship);
}

// [DR-1.0.1 #252] SS-8 (CP_238 F-2): the cursor hidden at the open and shown once drawn: a present
// mouse hidden once before (count 1) is hidden once after X (the audit's DEL-a57655db shows it to
// 0).
UTEST(shipmenu, SS_8_hide_count)
{
    CASE_START(OPEN_SPECS);
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    key(1, K_X);
    run(go_specs);
    int16_t hidden = g_mouse_hide_count;
    g_mouse_hide_count = 0;
    g_mouse_present = 0;
    EXPECT_RUN(-9);
    EXPECT_EQ(N(1), N(hidden));
}

// SS-2 (CP_238 F-2): M, M, M with a snapshot after each, ESC: page 2 (the title kept), page 1,
// page 2.
UTEST(shipmenu, SS_2_pages)
{
    CASE_START(OPEN_SPECS);
    key(1, K_M);
    snap(2, 0);
    key(3, K_M);
    snap(4, 1);
    key(5, K_M);
    snap(6, 2);
    key(7, K_ESC);
    run(go_specs);
    EXPECT_RUN(-9);
    bool ok = false;
    static const bool more[3] = {true, false, true};
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(snaps[i].taken);
        ref_specs_box(&MAIN_BASE, more[i] ? &MORE_BASE : NULL, &ok);
        ASSERT_TRUE(ok);
        EXPECT_TRUE(box_equal("page", snaps[i].pic));
    }
}

// SS-3 (CP_238 F-2): docking: counts 15 and 30 set; the palette, the DAC, the nine blocks and the
// view untouched (the pattern), page 1 drawn, no frame.
UTEST(shipmenu, SS_3_docking)
{
    CASE_START(OPEN_SPECS);
    g_world.dgroup.docking = 1;
    uint8_t *kept[9];
    memcpy(kept, g_sf3.enemy_ship_images, sizeof kept);
    count_at(1, 15);
    count_at(2, 30);
    snap(3, 0);
    key(4, K_ESC);
    run(go_specs);
    EXPECT_RUN(0);
    EXPECT_EQ(0, memcmp(kept, g_sf3.enemy_ship_images, sizeof kept));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, memcmp(snaps[0].pal, pal_saved, sizeof pal_saved));
    EXPECT_EQ(0, memcmp(snaps[0].dac, pal_saved, sizeof pal_saved));
    bool ok = false;
    ref_specs_box(&MAIN_BASE, NULL, &ok);
    ASSERT_TRUE(ok);
    EXPECT_TRUE(box_equal("box", snaps[0].pic));
    EXPECT_TRUE(view_equal("view", snaps[0].pic));
}

// SS-4 (CP_238 F-3): counts 14 (no frame), 15 (bearing 1: image 7, unmirrored), 15 again and 16
// (no frame), then 30, 45, ..., 255: bearings 2-15, 0, 1 (17 frames in all); snapshots at 14, the
// second 15 with 16, 105 (b 7: image 1, mode 0), 120 (b 8: image 0, mirrored), 225 (b 15: image 7,
// mirrored), 240 (b 0: image 8, mirrored), 255 (b 1 again: image 7, unmirrored), each with
// offsets[b].
UTEST(shipmenu, SS_4_rotation)
{
    CASE_START(OPEN_SPECS);
    offsets_read(9);
    count_at(1, 14);
    snap(2, 0);
    count_at(3, 15);
    snap(4, 1);
    count_at(5, 15);
    count_at(6, 16);
    snap(7, 2);
    static const struct {
        int k, slot;
    } shots[5] = {{7, 3}, {8, 4}, {15, 5}, {16, 6}, {17, 7}};
    for (int k = 2; k <= 17; k++) {
        int step = 8 + 2 * (k - 2);
        count_at(step, (uint32_t)(15 * k));
        for (int j = 0; j < 5; j++) {
            if (shots[j].k == k) {
                snap(step + 1, shots[j].slot);
            }
        }
    }
    key(40, K_ESC);
    run(go_specs);
    EXPECT_RUN(-9);
    EXPECT_FRAME_IS(0, 0, 0, 0);
    EXPECT_FRAME_IS(1, 7, 0, 1);
    EXPECT_FRAME_IS(2, 7, 0, 1);
    EXPECT_FRAME_IS(3, 1, 0, 7);
    EXPECT_FRAME_IS(4, 0, 2, 8);
    EXPECT_FRAME_IS(5, 7, 2, 15);
    EXPECT_FRAME_IS(6, 8, 2, 0);
    EXPECT_FRAME_IS(7, 7, 0, 1);
}

// SS-5 (CP_238 F-2: the count's signed modulo, the unsigned compare): the count at the open (last)
// and the counts set after it; whether bearing 1's frame is drawn: last 15, then 1000Eh (the high
// word greater, the low less): drawn; last 30, then 15: not; last 15, then 80000008h (the sign
// bit): drawn; last FFFFFFE2h, then FFFFFFF0h (-16: not), then FFFFFFF1h (-15): drawn.
UTEST(shipmenu, SS_5_compares)
{
    static const struct {
        uint32_t last, a, b;
        bool drawn_a, drawn_b;
    } rows[4] = {{15, 0x1000E, 0x1000E, true, true},
                 {30, 15, 15, false, false},
                 {15, 0x80000008u, 0x80000008u, true, true},
                 {0xFFFFFFE2u, 0xFFFFFFF0u, 0xFFFFFFF1u, false, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CASE_START(OPEN_SPECS);
        offsets_read(9);
        g_world.dgroup.wild_tick_count = rows[i].last;
        count_at(1, rows[i].a);
        snap(2, 0);
        count_at(3, rows[i].b);
        snap(4, 1);
        key(5, K_ESC);
        run(go_specs);
        EXPECT_RUN(-9);
        if (rows[i].drawn_a) {
            EXPECT_FRAME_IS(0, 7, 0, 1);
        } else {
            EXPECT_FRAME_IS(0, 0, 0, 0);
        }
        if (rows[i].drawn_b) {
            EXPECT_FRAME_IS(1, 7, 0, 1);
        } else {
            EXPECT_FRAME_IS(1, 0, 0, 0);
        }
    }
}

// SS-6 (CP_238 F-2): our type FFh: the box alone (Enter closes it), nothing loaded or drawn; our
// type FEh with the passed ship's FFh: the screen opens (ESC).
UTEST(shipmenu, SS_6_no_ship)
{
    CASE_START(OPEN_FIRST);
    g_world.game.ship.type = 0xFF;
    uint8_t *kept[9];
    memcpy(kept, g_sf3.enemy_ship_images, sizeof kept);
    key(1, K_ENTER);
    run(go_specs);
    EXPECT_RUN(0);
    static const char *const want[1] = {"box: YOU DON'T HAVE A SHIP!"};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(0, memcmp(kept, g_sf3.enemy_ship_images, sizeof kept));
    EXPECT_EQ(0, memcmp(g_palette, pal_saved, sizeof pal_saved));

    CASE_START(OPEN_SPECS);
    g_world.game.ship.type = 0xFE;
    other = g_world.game.ship;
    other.type = 0xFF;
    key(1, K_ESC);
    run(go_specs_other);
    EXPECT_RUN(-9);
    EXPECT_TRUE(LOG_EMPTY());
}

// SS-7 (GD:RL-1, sf3-crew.md "Quirks": the offsets the ship view leaves behind): combat 1, the
// enemy's picture 0, the offsets preset 55h: sysmenu_run(2), V, X, X: the enemy's images SHP0S0-S8
// again, the offsets OFFSET.DAT's record 9 (ours).
UTEST(shipmenu, SS_7_offsets_left)
{
    CASE_START(OPEN_SHIP);
    offsets_read(9);
    g_world.dgroup.combat_state = 1;
    g_world.game.enemy.picture = 0;
    memset(g_ship_offsets, 0x55, sizeof g_ship_offsets);
    key(1, K_V);
    key(3, K_X);
    key(5, K_X);
    run(go_sysmenu);
    EXPECT_RUN(0);
    EXPECT_TRUE(LOG_EMPTY());
    for (int k = 0; k < 9; k++) {
        char name[16];
        snprintf(name, sizeof name, "SHP0S%d", k);
        EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[k], name));
    }
    for (int b = 0; b < 16; b++) {
        EXPECT_EQ(N(off_dx[b]), N(g_ship_offsets[b].dx));
        EXPECT_EQ(N(off_dy[b]), N(g_ship_offsets[b].dy));
    }
    EXPECT_NE(N(0x55), N((uint8_t)off_dx[0]));
}

// ----------------------------------------------------------- DM: ship_specs_draw_main

// Page 1 of SM at (x, y) on the pattern against ref_main's w (the whole picture).
static bool dm_draw_is(int16_t x, int16_t y, const SHIP *ship, const MainWant *w)
{
    fill_spat(tgt);
    SHIP copy = *ship;
    ship_specs_draw_main(x, y, &copy, COLOR);
    ref_on();
    ref_main(x, y, w);
    ref_off();
    return picture_equal("page 1", tgt->bits);
}

// DM-1 (CP_238 F-4): SM's page 1 at (B0h, 17h) and (10, 40), bars off: STAR OF TORIL, DRAGONFLY,
// 7 / 10, 6 / 10, 120, FRESH, MINOR HELM, NONE, C, 4, LAND ONLY; g_sprintf_buf "4".
UTEST(shipmenu, DM_1_page_1)
{
    ASSERT_TRUE(plain_start());
    EXPECT_TRUE(dm_draw_is(BX, BY, &g_world.game.ship, &MAIN_BASE));
    EXPECT_STREQ("4", g_sprintf_buf);
    EXPECT_TRUE(dm_draw_is(10, 40, &g_world.game.ship, &MAIN_BASE));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
}

// DM-2 (CP_238 F-4, F-10): the tables' ends and the values' widths: pictures 0 and 11, qualities
// 1-3, helms 0, 12 (with its space) and 13, rams 1-3, landings 0, 1, 3, maneuver 5, speed FFh,
// crew 255, hull -5, a name of 30 characters drawn whole.
UTEST(shipmenu, DM_2_tables)
{
    ASSERT_TRUE(plain_start());
    static const char *const qualities[4] = {"FRESH", "FOULED", "DEADLY", "DEPLETED"};
    static const char *const landings[4] = {"MAY NOT", "WATER ONLY", "LAND ONLY", "WATER OR LAND"};
    static const char *const rams[4] = {"NONE", "BLUNT", "PIERCING", "GRAPPLING"};
    for (int row = 0; row < 18; row++) {
        SHIP s = g_world.game.ship;
        MainWant w = MAIN_BASE;
        switch (row) {
        case 0:
            s.picture = 0;
            w.type = "GALLEON";
            break;
        case 1:
            s.picture = 11;
            w.type = "SHO LUNG TRADER";
            break;
        case 2:
        case 3:
        case 4:
            s.air_quality = (uint8_t)(row - 1);
            w.quality = qualities[row - 1];
            break;
        case 5:
            s.helm = 0;
            w.helm = "NONE";
            break;
        case 6:
            s.helm = 12;
            w.helm = "ARTIFURNACE ";
            break;
        case 7:
            s.helm = 13;
            w.helm = "ORBUS";
            break;
        case 8:
        case 9:
        case 10:
            s.ram_type = (uint8_t)(row - 7);
            w.ram = rams[row - 7];
            break;
        case 11:
            s.landing = 0;
            w.landing = landings[0];
            break;
        case 12:
            s.landing = 1;
            w.landing = landings[1];
            break;
        case 13:
            s.landing = 3;
            w.landing = landings[3];
            break;
        case 14:
            s.maneuver = 5;
            w.man = "F";
            break;
        case 15:
            s.speed = 0xFF;
            w.rating = "-1";
            break;
        case 16:
            s.crew = 255;
            w.crew = "255";
            s.hull = -5;
            w.hull = "-5";
            break;
        default:
            snprintf(s.name, sizeof s.name, "%s", "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123");
            w.name = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123";
            break;
        }
        if (!dm_draw_is(BX, BY, &s, &w)) {
            fprintf(stderr, "DM-2 row %d\n", row);
            EXPECT_TRUE(false);
        }
    }
}

// DM-3 (GD:PD-40, AC-31): ram_type 4 (STAR WOLF's): the label, no value (face pixels where it
// would be), the same picture both times.
UTEST(shipmenu, DM_3_ram_4)
{
    ASSERT_TRUE(plain_start());
    SHIP s = g_world.game.ship;
    s.ram_type = 4;
    MainWant w = MAIN_BASE;
    w.ram = "";
    EXPECT_TRUE(dm_draw_is(BX, BY, &s, &w));
    static uint8_t first[W * H];
    memcpy(first, tgt->bits, sizeof first);
    EXPECT_TRUE(dm_draw_is(BX, BY, &s, &w));
    EXPECT_EQ(0, memcmp(first, tgt->bits, sizeof first));
    bool face = true;
    for (int y = BY + 0x40; y < BY + 0x40 + 7; y++) {
        for (int x = BX + 0x1E; x < BX + 0x1E + 40; x++) {
            face = face && tgt->bits[y * W + x] == FACE;
        }
    }
    EXPECT_TRUE(face);
    // The label is drawn (dm_draw_is compared it): its row holds the label's colour.
    EXPECT_TRUE(holds(tgt->bits, BX + 5, BY + 0x40, BX + 0x1D, BY + 0x46, COLOR));
}

// One bar row of DM-4: the ship's page 1 with bars and the bar at row y + dy against
// gui_draw_bar(B0h + 22h, row, colour, 100, fill).
static bool dm_bar_is(const SHIP *ship, int16_t dy, int16_t fill, int16_t color)
{
    fill_spat(tgt);
    SHIP copy = *ship;
    ship_specs_draw_main(BX, BY, &copy, COLOR);
    ref_on();
    gui_draw_bar(BX + 0x22, (int16_t)(BY + dy), color, 100, fill);
    ref_off();
    return region_equal("bar", tgt->bits, BX + 0x22, BY + dy - 1, BX + 0x22 + 100, BY + dy + 4);
}

// DM-4 (CP_238 F-4, F-8; specs_model.py): bars on. CREW (crew, max): (0, 10) 1/4, (1, 10) 10/4,
// (0, 0) 1/4, (49, 100) 49/4, (50, 100) 50/2, (101, 100) 100/2. HULL: (49, 100) 49/4, (50, 100)
// 50/2, (150, 100) 150/2, (-3, 10) no fill. AIR (tonnage 10, 9 alive): fresh 0, -10, 120: 50/9,
// 42/9, 100/9; fouled 120, 0, -1, -200: 84/35h, 0, 1/35h, 1/35h; deadly 120 1/4; depleted 120
// 1/0; one alive, fresh 5000 100/9 and 6000 (wrapped) 1/9; no party, crew (1, 1) 59/9 and (3, 10)
// 100/9.
UTEST(shipmenu, DM_4_bars)
{
    ASSERT_TRUE(plain_start());
    g_prefs.hp_bars = 1;
    static const struct {
        uint8_t crew, max;
        int16_t fill, color;
    } crews[6] = {{0, 10, 1, 4},    {1, 10, 10, 4},   {0, 0, 1, 4},
                  {49, 100, 49, 4}, {50, 100, 50, 2}, {101, 100, 100, 2}};
    for (size_t i = 0; i < COUNT(crews); i++) {
        SHIP s = g_world.game.ship;
        s.crew = crews[i].crew;
        s.crew_max = crews[i].max;
        if (!dm_bar_is(&s, 0x18, crews[i].fill, crews[i].color)) {
            fprintf(stderr, "DM-4 crew row %zu\n", i);
            EXPECT_TRUE(false);
        }
    }
    static const struct {
        int16_t hull, max, fill, color;
    } hulls[4] = {{49, 100, 49, 4}, {50, 100, 50, 2}, {150, 100, 150, 2}, {-3, 10, -30, 4}};
    for (size_t i = 0; i < COUNT(hulls); i++) {
        SHIP s = g_world.game.ship;
        s.hull = hulls[i].hull;
        s.hull_max = hulls[i].max;
        if (!dm_bar_is(&s, 0x20, hulls[i].fill, hulls[i].color)) {
            fprintf(stderr, "DM-4 hull row %zu\n", i);
            EXPECT_TRUE(false);
        }
    }
    // air, quality, alive, party, crew_min, crew_max, then the fill and the colour.
    static const struct {
        int16_t air, quality, alive, party, cmin, cmax, fill, color;
    } airs[14] = {{0, 0, 9, 1, 3, 10, 50, 9},      {-10, 0, 9, 1, 3, 10, 42, 9},
                  {120, 0, 9, 1, 3, 10, 100, 9},   {120, 1, 9, 1, 3, 10, 84, 0x35},
                  {0, 1, 9, 1, 3, 10, 0, 0x35},    {-1, 1, 9, 1, 3, 10, 1, 0x35},
                  {-200, 1, 9, 1, 3, 10, 1, 0x35}, {120, 2, 9, 1, 3, 10, 1, 4},
                  {120, 3, 9, 1, 3, 10, 1, 0},     {5000, 0, 1, 1, 3, 10, 100, 9},
                  {6000, 0, 1, 1, 3, 10, 1, 9},    {120, 0, 9, 0, 1, 1, 59, 9},
                  {120, 0, 9, 0, 3, 10, 100, 9},   {120, 0, 9, 1, 3, 10, 100, 9}};
    for (size_t i = 0; i < COUNT(airs); i++) {
        SHIP s = g_world.game.ship;
        s.air = airs[i].air;
        s.air_quality = (uint8_t)airs[i].quality;
        s.party = airs[i].party != 0 ? 1u : 0u;
        s.crew_min = (uint8_t)airs[i].cmin;
        s.crew_max = (uint8_t)airs[i].cmax;
        g_party.crew_alive = airs[i].alive;
        if (!dm_bar_is(&s, 0x28, airs[i].fill, airs[i].color)) {
            fprintf(stderr, "DM-4 air row %zu\n", i);
            EXPECT_TRUE(false);
        }
    }
}

// ----------------------------------------------------------- DR: ship_specs_draw_more

// Page 1 then page 2 of ship at (B0h, 17h) on the pattern against ref's (the whole picture).
static bool dr_draw_is(SHIP *ship, const MoreWant *w)
{
    fill_spat(tgt);
    ship_specs_draw_main(BX, BY, ship, COLOR);
    ship_specs_draw_more(BX, BY, ship, COLOR);
    ref_on();
    ref_main(BX, BY, &MAIN_BASE);
    ref_more(BX, BY, w);
    ref_off();
    return picture_equal("page 2", tgt->bits);
}

// DR-1 (CP_238 F-5): over page 1: 100', 20', 10, 6, -5 (6 - (3 + 2 + 5 + 1): slots 1, 3 and 9
// counted, the empty 0, 2 and 8 not), WD, NONE; the title's rows kept; g_sprintf_buf "WD".
UTEST(shipmenu, DR_1_page_2)
{
    ASSERT_TRUE(plain_start());
    EXPECT_TRUE(dr_draw_is(&g_world.game.ship, &MORE_BASE));
    EXPECT_STREQ("WD", g_sprintf_buf);
}

// DR-2 (CP_238 F-5): our hull_material 5, the passed ship's 2: CRYSTAL (ours).
UTEST(shipmenu, DR_2_our_material)
{
    ASSERT_TRUE(plain_start());
    g_world.game.ship.hull_material = 5;
    other = g_world.game.ship;
    other.hull_material = 2;
    MoreWant w = MORE_BASE;
    w.material = "CRYSTAL";
    EXPECT_TRUE(dr_draw_is(&other, &w));
}

// DR-3 (CP_238 F-5): options 1Fh: the five lines from y + 40h, STRIPPED last; 14h: THICKER HULL,
// STRIPPED at y + 40h and 48h; E0h: nothing after the label.
UTEST(shipmenu, DR_3_options)
{
    ASSERT_TRUE(plain_start());
    static const MoreWant rows[3] = {
        {"100'",
         "20'",
         "10",
         "6",
         "-5",
         "WD",
         {"EXTRA RIGGING", "ARMOUR PLATING", "THICKER HULL", "NETTING", "STRIPPED"},
         5},
        {"100'", "20'", "10", "6", "-5", "WD", {"THICKER HULL", "STRIPPED"}, 2},
        {"100'", "20'", "10", "6", "-5", "WD", {NULL}, 0}};
    static const uint8_t options[3] = {0x1F, 0x14, 0xE0};
    for (int i = 0; i < 3; i++) {
        g_world.game.ship.options = options[i];
        if (!dr_draw_is(&g_world.game.ship, &rows[i])) {
            fprintf(stderr, "DR-3 row %d\n", i);
            EXPECT_TRUE(false);
        }
    }
}

// DR-4 (CP_238 F-9 (a)): weapons_items NULL and no slot filled: 3 (6 - 3), no fault.
UTEST(shipmenu, DR_4_no_weapons)
{
    ASSERT_TRUE(plain_start());
    g_world.game.ship.weapons_items = NULL;
    for (int i = 0; i < 10; i++) {
        g_world.game.ship.slots[i].item = 0;
    }
    MoreWant w = MORE_BASE;
    w.space = "3";
    EXPECT_TRUE(dr_draw_is(&g_world.game.ship, &w));
}

// ------------------------------------------------------------ WS: weapon_status_screen

// WS-1 (CP_238 F-6): the box: passthrough 7; the rows "%-30.30s" of slots 1, 3 and 9, row 0 with
// its bar 1Eh and text 14h, rows 1 and 2 in 1Eh; the slider 0-27 (82 / 3) with its track; SWLOOK at
// (CAh, 7Dh) and (F8h, 7Dh) in 20h; X: the three blocks and SWLOOK freed, passthrough 0, the
// dispatcher reset, the panel and its next (a SHIP chain) redrawn.
UTEST(shipmenu, WS_1_open_leave)
{
    CASE_START(OPEN_STATUS);
    GADGET *ship = btn_load("ship");
    g_panel_last_button->next = ship;
    snap(1, 0);
    key(2, K_X);
    run(go_status);
    EXPECT_RUN(0);
    EXPECT_TRUE(R.reset);
    EXPECT_TRUE(LOG_EMPTY());
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
    ASSERT_TRUE(snaps[0].taken);
    ws_rows_of(SM_NAMES, 3);
    bool ok = false;
    ref_ws_box(ws_rows, 3, 0, 0, 27, false, &ok);
    ASSERT_TRUE(ok);
    EXPECT_TRUE(box_equal("box", snaps[0].pic));
    EXPECT_TRUE(holds(snaps[0].pic, 0xB7, 0x26, 0x121, 0x2D, 0x14));
    EXPECT_TRUE(holds(snaps[0].pic, 0xB7, 0x2E, 0x121, 0x35, 0x1E));
    EXPECT_FALSE(holds(snaps[0].pic, 0xB7, 0x2E, 0x121, 0x3D, 0x14));
    ref_on();
    ref_panel();
    ref_ship_chain();
    ref_off();
    EXPECT_TRUE(op_equal("op area after", tgt->bits));
    g_panel_last_button->next = NULL;
    gui_controls_free(ship);
}

// WS-2 (CP_238 F-6, F-11; C3:Q-3 as TA-1.0.1.8 §11 answers it): no weapon: "NONE" at (B8h, 26h)
// in 1Eh with no bar (the list's count 0); I: INFO of weapons[0] (SLOT ZERO, DAMAGED); X, X; the
// one block freed.
UTEST(shipmenu, WS_2_none)
{
    CASE_START(OPEN_STATUS);
    for (int i = 0; i < 10; i++) {
        g_world.game.weapons[i].id = 0;
    }
    snap(1, 0);
    key(2, K_I);
    snap(3, 1);
    key(4, K_X);
    key(6, K_X);
    run(go_status);
    EXPECT_RUN(0);
    ASSERT_TRUE(snaps[0].taken);
    static const char *const none[1] = {"NONE"};
    ws_rows[0] = (char *)none[0];
    ref_ws_list(ws_rows, 0, 0, 0);
    EXPECT_TRUE(ws_list_equal(snaps[0].pic));
    EXPECT_TRUE(holds(snaps[0].pic, 0xB8, 0x26, 0xB8 + 16, 0x26 + 6, 0x1E));
    EXPECT_FALSE(holds(snaps[0].pic, 0xB6, 0x25, 0x121, 0x2E, 0x14));
    EXPECT_FALSE(holds(snaps[0].pic, 0xD0, 0x26, 0x120, 0x2D, 0x1E));
    static const InfoWant zero = {"SLOT ZERO", "0", "0", "0", "0", "1 - 0", "DAMAGED"};
    EXPECT_INFO_IS(1, &zero);
}

// WS-3 (CP_238 F-6, the kept quirk: INFO by row, not by slot): Down, Down, I: weapons[2] (SLOT
// TWO); X; Enter: weapons[2] again; X; a double click on row 1: weapons[1]; X; X. After each X the
// list, the slider and the buttons drawn again.
UTEST(shipmenu, WS_3_info_by_row)
{
    CASE_START(OPEN_STATUS);
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    key(3, K_I);
    snap(4, 0);
    key(5, K_X);
    snap(6, 1);
    key(7, K_ENTER);
    snap(8, 2);
    key(9, K_X);
    dclick(10, 0xB6 + 20, (int16_t)(0x25 + 1 * 8 + 3));
    snap(15, 3);
    key(16, K_X);
    snap(17, 4);
    key(18, K_X);
    run(go_status);
    EXPECT_RUN(0);
    static const InfoWant two = {"SLOT TWO", "0", "0", "0", "0", "1 - 0", "DAMAGED"};
    EXPECT_INFO_IS(0, &two);
    EXPECT_INFO_IS(2, &two);
    EXPECT_INFO_IS(3, &INFO_BALLISTA);
    ws_rows_of(SM_NAMES, 3);
    bool ok = false;
    ref_ws_box(ws_rows, 3, 2, 54, 81, true, &ok);
    ASSERT_TRUE(ok);
    ASSERT_TRUE(snaps[1].taken);
    EXPECT_TRUE(box_equal("after INFO", snaps[1].pic));
    ref_ws_box(ws_rows, 3, 1, 27, 54, true, &ok);
    ASSERT_TRUE(snaps[4].taken);
    EXPECT_TRUE(box_equal("after the double click's INFO", snaps[4].pic));
}

static const char *const TEN[10] = {"WEAPON A", "WEAPON B", "WEAPON C", "WEAPON D", "WEAPON E",
                                    "WEAPON F", "WEAPON G", "WEAPON H", "WEAPON I", "WEAPON J"};

// WS-4 (CP_238 F-6: the sync after a pass that is not the slider's): ten weapons (knob 10 long, 8
// px a row): a click below the knob moves it by its length (10-20) and the list follows (row 1),
// with no sync; Down: row 2, the knob synced (16-26); Home: row 0 (0-10); Up at row 0: unchanged.
UTEST(shipmenu, WS_4_slider_sync)
{
    CASE_START(OPEN_STATUS);
    for (int i = 0; i < 10; i++) {
        item_set(i, (int16_t)(60 + i), TEN[i], 1, 1);
    }
    click(1, 0x12D, 0x4E);
    snap(8, 0);
    arrow(9, K_DOWN);
    snap(10, 1);
    arrow(11, K_HOME);
    snap(12, 2);
    arrow(13, K_UP);
    snap(14, 3);
    key(15, K_ESC);
    run(go_status);
    EXPECT_RUN(0);
    ws_rows_of(TEN, 10);
    static const int16_t current[4] = {1, 2, 0, 0};
    static const int16_t knob[4] = {10, 16, 0, 0};
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(snaps[i].taken);
        ref_ws_list(ws_rows, 10, current[i], 0);
        EXPECT_TRUE(ws_list_equal(snaps[i].pic));
        ref_ws_slider(knob[i], (int16_t)(knob[i] + 10));
        EXPECT_TRUE(ws_slider_equal(snaps[i].pic));
    }
}

static bool ws7_presented;
static void ws7_record(void) { ws7_presented = presented_region(0xB0, 0x17, 0x13C, 0x8D); }

// [DR-1.0.1 #252] WS-7 (CP_238 F-6, F-11): ten weapons: at the first observation (before any pass's
// present) the presented box is the target's (the open's own present: the audit's DEL-e5c156b6);
// the knob pressed, moved to the track's end in one move and released: the list follows in the
// drag's own loop to the end, the same list End shows (EQ-33605204 never enters the loop and
// resets the dispatcher mid-drag, DEL-83dc4d3e moves the knob alone: the list stays at row 0).
UTEST(shipmenu, WS_7_open_present_drag)
{
    CASE_START(OPEN_STATUS);
    for (int i = 0; i < 10; i++) {
        item_set(i, (int16_t)(60 + i), TEN[i], 1, 1);
    }
    ws7_presented = false;
    call_at(0, ws7_record);
    button(1, 0, true, 0x12D, 0x27);
    move_to(4, 0x12D, 0x77);
    button(7, 0, false, 0x12D, 0x77);
    snap(10, 0);
    arrow(11, 0x4F); // End
    snap(12, 1);
    key(13, K_ESC);
    run(go_status);
    EXPECT_RUN(0);
    EXPECT_TRUE(ws7_presented);
    ASSERT_TRUE(snaps[0].taken);
    ASSERT_TRUE(snaps[1].taken);
    EXPECT_TRUE(lists_same(snaps[0].pic, snaps[1].pic, 0x78));
    ws_rows_of(TEN, 10);
    ref_ws_list(ws_rows, 10, 0, 0);
    EXPECT_FALSE(ws_list_equal(snaps[1].pic));
}

// WS-5 (CP_238 F-6): ESC; a right release: left, passthrough 0, the blocks freed.
UTEST(shipmenu, WS_5_leave)
{
    for (int k = 0; k < 2; k++) {
        CASE_START(OPEN_STATUS);
        if (k == 0) {
            key(1, K_ESC);
        } else {
            right_click(1);
        }
        run(go_status);
        EXPECT_RUN(0);
        EXPECT_TRUE(R.reset);
        EXPECT_TRUE(LOG_EMPTY());
        EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
    }
}

// WS-6 (CP_238 F-6): our type FFh: the box alone (Enter), the passthrough untouched (3 set
// before), nothing allocated.
UTEST(shipmenu, WS_6_no_ship)
{
    CASE_START(OPEN_FIRST);
    g_world.game.ship.type = 0xFF;
    (void)kbd_set_passthrough(3);
    key(1, K_ENTER);
    run(go_status);
    EXPECT_RUN(0);
    static const char *const want[1] = {"box: YOU DON'T HAVE A SHIP!"};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(3), N(kbd_set_passthrough(-1)));
    (void)kbd_set_passthrough(0);
}

// ---------------------------------------------------------------- WI: weapon_info_show

// WI-1 (CP_238 F-7): INFO of weapons[1] over the pattern: LIGHT BALLISTA, 10, 20, 30, 3, "2 - 7",
// OK, EXIT at (E2h, 64h); X: the area in the face colour, the button freed; g_sprintf_buf "OK".
UTEST(shipmenu, WI_1_info)
{
    CASE_START(OPEN_INFO);
    info_slot = 1;
    snap(1, 0);
    key(2, K_X);
    run(go_info);
    EXPECT_RUN(0);
    EXPECT_TRUE(LOG_EMPTY());
    ASSERT_TRUE(snaps[0].taken);
    ref_on();
    ref_info(&INFO_BALLISTA);
    ref_off();
    EXPECT_TRUE(picture_equal("INFO", snaps[0].pic));
    EXPECT_STREQ("OK", g_sprintf_buf);
    ref_on();
    RECT r = {0xB2, 0x21, 0x137, 0x8B};
    gfx_set_color(FACE);
    gfx_fill_rect(&r);
    ref_off();
    EXPECT_TRUE(picture_equal("after", tgt->bits));
}

// WI-2 (CP_238 F-7): reload FEh "-2"; damage {FFh, 3, FFh} "256 - 510"; range[0] -1; charges 0
// DAMAGED and 1 OK; count 1 against 3 the same text.
UTEST(shipmenu, WI_2_values)
{
    for (int row = 0; row < 4; row++) {
        CASE_START(OPEN_INFO);
        info_slot = 1;
        ITEM *it = &g_world.game.weapons[1];
        InfoWant w = INFO_BALLISTA;
        switch (row) {
        case 0:
            it->reload = 0xFE;
            w.reload = "-2";
            it->range[0] = -1;
            w.s = "-1";
            break;
        case 1:
            it->damage_sm.sides = 0xFF;
            it->damage_sm.count = 3;
            it->damage_sm.bonus = 0xFF;
            w.damage = "256 - 510";
            break;
        case 2:
            it->charges = 0;
            w.status = "DAMAGED";
            break;
        default:
            it->damage_sm.count = 1;
            break;
        }
        snap(1, 0);
        key(2, K_ESC);
        run(go_info);
        EXPECT_RUN(0);
        ASSERT_TRUE(snaps[0].taken);
        ref_on();
        ref_info(&w);
        ref_off();
        if (!picture_equal("INFO", snaps[0].pic)) {
            fprintf(stderr, "WI-2 row %d\n", row);
            EXPECT_TRUE(false);
        }
    }
}

// WI-3 (CP_238 F-7): ESC; a right release: left as WI-1 (the area filled).
UTEST(shipmenu, WI_3_leave)
{
    for (int k = 0; k < 2; k++) {
        CASE_START(OPEN_INFO);
        info_slot = 1;
        if (k == 0) {
            key(1, K_ESC);
        } else {
            right_click(1);
        }
        run(go_info);
        EXPECT_RUN(0);
        ref_on();
        RECT r = {0xB2, 0x21, 0x137, 0x8B};
        gfx_set_color(FACE);
        gfx_fill_rect(&r);
        ref_off();
        EXPECT_TRUE(picture_equal("after", tgt->bits));
    }
}

// ------------------------------------------------------------------------ LY: the layers

// LY-1 (TA-1.0.1.8 AD-18; CP_238 F-11): a save-under record and saving 1 before SS-1's, WS-1's and
// sysmenu_run(2)'s runs: while open the stack is empty and saving 0.
UTEST(shipmenu, LY_1_no_layer)
{
    static void (*const fns[3])(void) = {go_specs, go_status, go_sysmenu};
    static const OpenTest tests[3] = {OPEN_SPECS, OPEN_STATUS, OPEN_SHIP};
    for (int i = 0; i < 3; i++) {
        CASE_START(tests[i]);
        RECT r = {0x10, 0x98, 0x17, 0x9F};
        g_drawbuf_erase_enabled = 1;
        drawbuf_erase_save(&r);
        ASSERT_EQ(N(1), N(tgt->n_erase));
        snap(1, 0);
        key(2, K_ESC);
        run(fns[i]);
        EXPECT_TRUE(R.opened);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_EQ(N(0), N(snaps[0].n_erase));
        EXPECT_EQ(N(0), N(snaps[0].erase_enabled));
    }
}

// [DR-1.0.1 #239] ------------------------------------------- REPAIR and the cargo's helpers

// DEFAULT.CRG's count word and records (at most max): false without the file or for a size other
// than the count's.
static bool hold_read(CARGO *out, int max, int *count)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRG", hold_dir);
    size_t size = 0;
    uint8_t *b = host_load_file(path, &size);
    if (b == NULL) {
        fprintf(stderr, "no DEFAULT.CRG\n");
        return false;
    }
    bool ok = size >= 2;
    int n = ok ? (int16_t)(b[0] | (b[1] << 8)) : 0;
    ok = ok && n >= 0 && n <= max && size == 2 + (size_t)n * CARGO_SIZE;
    for (int i = 0; ok && i < n; i++) {
        world_cargo_read(b + 2 + (size_t)i * CARGO_SIZE, &out[i]);
    }
    host_free(b);
    *count = n;
    if (!ok) {
        fprintf(stderr, "DEFAULT.CRG of %zu bytes, count %d\n", size, n);
    }
    return ok;
}

// The records' ids and amounts are want's n, in order.
static bool recs_are(const CARGO *got, int got_n, const int16_t *ids, const uint16_t *amounts,
                     int n)
{
    bool ok = got_n == n;
    for (int i = 0; ok && i < n; i++) {
        ok = got[i].id == ids[i] && got[i].amount == amounts[i];
    }
    if (!ok) {
        fprintf(stderr, "records:");
        for (int i = 0; i < got_n && i < 400; i++) {
            fprintf(stderr, " %d:%u", (int)got[i].id, (unsigned)got[i].amount);
        }
        fprintf(stderr, " (%d, want %d)\n", got_n, n);
    }
    return ok;
}

// DEFAULT.CRG holds the ids and amounts given, in order.
static bool hold_is(const int16_t *ids, const uint16_t *amounts, int n)
{
    // [DR-1.0.1 #248] Up to 32,767 records (CP_248 D-5).
    static CARGO got[32767];
    int got_n = -1;
    return hold_read(got, (int)COUNT(got), &got_n) && recs_are(got, got_n, ids, amounts, n);
}

// SCRATCH/<leaf>/inst a crafted installation of an ART/CARGO.CRG of n records, record k id k, item
// k, kind 1, amount 4000 and price 1000 + k; made the installation.
static bool inst_place(const char *leaf, int n)
{
    char root[PATH_LEN];
    char art[PATH_LEN];
    char path[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s/inst", SCRATCH, leaf);
    snprintf(art, sizeof art, "%s/ART", root);
    if (!host_remove_tree(root) || !host_make_dirs(art)) {
        return false;
    }
    size_t size = (size_t)n * CARGO_SIZE;
    uint8_t *b = calloc(size, 1);
    if (b == NULL) {
        return false;
    }
    for (int k = 0; k < n; k++) {
        CARGO c = crec((int16_t)k, (int16_t)k, 1, 4000, 1000 + k);
        world_cargo_write(&c, b + (size_t)k * CARGO_SIZE);
    }
    snprintf(path, sizeof path, "%s/CARGO.CRG", art);
    bool ok = host_save_file(path, b, size);
    free(b);
    return ok && content_set_installation(root);
}

// ------------------------------------------------------------------ MM: repair_material_match

// MM-1 to MM-3 (CP_239 F-1): each material against the items on both sides of its bounds.
UTEST(shipmenu, MM_materials)
{
    static const struct {
        int16_t material, item, want;
    } rows[] = {
        {0, 133, 0}, {0, 134, 1},  {0, 143, 1},      {0, 144, 0}, {0, -1, 0},  {1, 133, 0},
        {1, 134, 1}, {1, 143, 1},  {1, 144, 0},      {1, -1, 0},  {2, 146, 0}, {2, 147, 1},
        {2, 151, 1}, {2, 1150, 1}, {2, 1151, 0},     {3, 170, 0}, {3, 171, 1}, {3, 172, 0},
        {4, 134, 0}, {4, 147, 0},  {4, 171, 0},      {5, 134, 0}, {5, 147, 0}, {5, 171, 0},
        {6, 134, 0}, {-1, 134, 0}, {0x7FFF, 134, 0}, {1, 138, 1}, {0, 0, 0},   {2, 0x47E, 1},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        CARGO c = crec(1, rows[i].item, 0, 1, 0); // kind 0: not read
        int16_t got = repair_material_match(&c, rows[i].material);
        EXPECT_EQ(N(rows[i].want), N(got));
        if (got != rows[i].want) {
            fprintf(stderr, "MM: material %d item %d\n", rows[i].material, rows[i].item);
        }
    }
}

// --------------------------------------------------------------- MC: repair_material_consume

// The walk on n records (material 0 unless given) taking amount: the count it leaves.
static int16_t mc(CARGO *recs, int16_t n, int32_t amount, int16_t material)
{
    int16_t count = n;
    repair_material_consume(recs, amount, material, &count);
    return count;
}

// MC-1, MC-2 (CP_239 F-2): a record above the rest, equal to it and below it; the walk over
// three records with the rest above 65535.
UTEST(shipmenu, MC_1_2_rest)
{
    CARGO a[2] = {WOOD(1, 10000), WOOD(2, 9000)};
    int16_t n = mc(a, 2, 4000, 0);
    static const int16_t ids1[2] = {1, 2};
    static const uint16_t am1[2] = {6000, 9000};
    EXPECT_TRUE(recs_are(a, n, ids1, am1, 2));

    static const struct {
        uint16_t amount;
        int16_t count;
    } one[3] = {{4001, 1}, {4000, 0}, {3999, 0}};
    for (size_t i = 0; i < COUNT(one); i++) {
        CARGO b[1] = {WOOD(7, one[i].amount)};
        n = mc(b, 1, 4000, 0);
        EXPECT_EQ(N(one[i].count), N(n));
        if (one[i].count == 1) {
            EXPECT_EQ(N(1), N(b[0].amount));
        }
    }

    CARGO c[3] = {WOOD(1, 65535), ORE(2, 4000), WOOD(3, 9000)};
    n = mc(c, 3, 70000, 0);
    static const int16_t ids2[2] = {2, 3};
    static const uint16_t am2[2] = {4000, 4535};
    EXPECT_TRUE(recs_are(c, n, ids2, am2, 2));
}

// MC-3 (CP_239 F-2): a negative rest (its low word taken) and a rest of 0 (records of 0 used up).
UTEST(shipmenu, MC_3_negative_zero)
{
    CARGO a[1] = {WOOD(1, 100)};
    EXPECT_EQ(N(1), N(mc(a, 1, -1, 0)));
    EXPECT_EQ(N(101), N(a[0].amount));
    CARGO b[1] = {WOOD(1, 20000)};
    EXPECT_EQ(N(1), N(mc(b, 1, -4000, 0)));
    EXPECT_EQ(N(24000), N(b[0].amount));
    CARGO c[4] = {WOOD(1, 0), ORE(2, 4000), WOOD(3, 0), WOOD(4, 7)};
    int16_t n = mc(c, 4, 0, 0);
    static const int16_t ids[2] = {2, 4};
    static const uint16_t am[2] = {4000, 7};
    EXPECT_TRUE(recs_are(c, n, ids, am, 2));
}

// MC-4 (CP_239 F-2, GD §13): the record moved into a removed one's place is skipped.
UTEST(shipmenu, MC_4_skipped)
{
    CARGO a[3] = {WOOD(1, 3000), WOOD(2, 5000), ORE(3, 4000)};
    int16_t n = mc(a, 3, 8000, 0);
    static const int16_t ids[2] = {2, 3};
    static const uint16_t am[2] = {5000, 4000};
    EXPECT_TRUE(recs_are(a, n, ids, am, 2));
}

// MC-5 (CP_239 F-2): the kind and the match filter; the walk to the last record; the last record
// removed without a move, the first with one.
UTEST(shipmenu, MC_5_filters)
{
    CARGO a[5] = {ORE(1, 4000), WOOD2(2, 4000), WOOD(3, 1000), CATTLE(4, 4000), WOOD(5, 9000)};
    int16_t n = mc(a, 5, 4000, 0);
    static const int16_t ids[4] = {1, 2, 4, 5};
    static const uint16_t am[4] = {4000, 4000, 4000, 6000};
    EXPECT_TRUE(recs_are(a, n, ids, am, 4));

    CARGO b[2] = {ORE(1, 4000), WOOD(2, 1000)};
    n = mc(b, 2, 4000, 0);
    static const int16_t ids_b[1] = {1};
    static const uint16_t am_b[1] = {4000};
    EXPECT_TRUE(recs_are(b, n, ids_b, am_b, 1));
    EXPECT_EQ(N(2), N(b[1].id)); // no move: the last record stays behind the count

    CARGO c[2] = {WOOD(1, 1000), ORE(2, 4000)};
    n = mc(c, 2, 4000, 0);
    static const int16_t ids_c[1] = {2};
    EXPECT_TRUE(recs_are(c, n, ids_c, am_b, 1));
}

// MC-6 (CP_239 F-2): a count of 0 and of -1 take nothing and stay.
UTEST(shipmenu, MC_6_counts)
{
    CARGO a[1] = {WOOD(1, 9000)};
    EXPECT_EQ(N(0), N(mc(a, 0, 4000, 0)));
    EXPECT_EQ(N(9000), N(a[0].amount));
    EXPECT_EQ(N(-1), N(mc(a, -1, 4000, 0)));
    EXPECT_EQ(N(9000), N(a[0].amount));
}

// ----------------------------------------------------------------- CS: ship_cargo_space_free

// The plain start with SM and the current game SCRATCH/<leaf>/current holding the amounts given
// (none for n -1), as kind-0 records of distinct ids.
static bool cs_start(const char *leaf, const uint16_t *amounts, int n)
{
    if (!plain_start()) {
        return false;
    }
    CARGO recs[4];
    for (int i = 0; i < n && i < 4; i++) {
        recs[i] = crec((int16_t)(i + 1), 700, 0, amounts[i], 5);
    }
    return hold_place(leaf, recs, n);
}

// CS-1, CS-2 (CP_239 F-4): the hold's lines and the weights of slots 1, 3 and 9 (2, 5, 1), not
// those of the empty slots 0, 2 and 8 (7, 11, 13); 11,999 / 12,000 at the division; the 32-bit
// sum.
UTEST(shipmenu, CS_1_2_space)
{
    static const struct {
        uint16_t amounts[3];
        int n;
        int16_t want, load;
    } rows[3] = {{{4000, 4000, 3999}, 3, -4, 2},
                 {{4000, 4000, 4000}, 3, -5, 3},
                 {{65535, 65535, 0}, 2, -34, 32}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[32];
        snprintf(leaf, sizeof leaf, "cs1_%zu", i);
        ASSERT_TRUE(cs_start(leaf, rows[i].amounts, rows[i].n));
        size_t live = mem_test_live();
        EXPECT_EQ(N(rows[i].want), N(ship_cargo_space_free(&g_world)));
        EXPECT_EQ(N(rows[i].load), N(g_world.game.ship.cargo_load));
        EXPECT_EQ(N(live), N(mem_test_live()));
        static const int16_t ids[3] = {1, 2, 3};
        EXPECT_TRUE(hold_is(ids, rows[i].amounts, rows[i].n));
    }
}

// CS-3 (CP_239 F-4, F-8 (a), (d)): no DEFAULT.CRG and a count-0 one are an empty hold; no filled
// slot needs no weapons_items.
UTEST(shipmenu, CS_3_empty)
{
    ASSERT_TRUE(cs_start("cs3_none", NULL, -1));
    EXPECT_EQ(N(-2), N(ship_cargo_space_free(&g_world)));
    EXPECT_EQ(N(0), N(g_world.game.ship.cargo_load));
    ASSERT_TRUE(cs_start("cs3_zero", NULL, 0));
    EXPECT_EQ(N(-2), N(ship_cargo_space_free(&g_world)));
    EXPECT_EQ(N(0), N(g_world.game.ship.cargo_load));
    ASSERT_TRUE(cs_start("cs3_bare", NULL, -1));
    for (int i = 0; i < 10; i++) {
        g_world.game.ship.slots[i].item = 0;
    }
    g_world.game.ship.weapons_items = NULL;
    EXPECT_EQ(N(6), N(ship_cargo_space_free(&g_world)));
    EXPECT_EQ(N(0), N(g_world.game.ship.cargo_load));
}

static World w2;
static World world_before;

// w2: SM's World copied, its weapons_items its own weapons.
static void w2_from_sm(void)
{
    memcpy(&w2, &g_world, sizeof w2);
    w2.game.ship.weapons_items = w2.game.weapons;
}

// CS-4 (CP_239 D-2): on w2 alone: capacity -32768 less slot 1's weight 1 wraps to 32767; w2's
// cargo_load 0, g_world untouched (its load 3).
UTEST(shipmenu, CS_4_other_world)
{
    ASSERT_TRUE(cs_start("cs4", NULL, -1));
    w2_from_sm();
    w2.game.ship.cargo_capacity = -32768;
    w2.game.ship.slots[3].item = 0;
    w2.game.ship.slots[9].item = 0;
    w2.game.weapons[1].weight = 1;
    memcpy(&world_before, &g_world, sizeof world_before);
    EXPECT_EQ(N(32767), N(ship_cargo_space_free(&w2)));
    EXPECT_EQ(N(0), N(w2.game.ship.cargo_load));
    EXPECT_EQ(N(3), N(g_world.game.ship.cargo_load));
    EXPECT_EQ(0, memcmp(&world_before, &g_world, sizeof world_before));
}

// -------------------------------------------------------------------- AV: ship_assets_value

// No weapon counted: every slot's item 0.
static void slots_empty(World *w)
{
    for (int i = 0; i < 10; i++) {
        w->game.ship.slots[i].item = 0;
    }
}

// AV's start: the plain start with SM, the hold's records (none for n -1) in SCRATCH/<leaf>.
static bool av_start(const char *leaf, const CARGO *recs, int n)
{
    return plain_start() && hold_place(leaf, recs, n);
}

// ship_assets_value of w, the blocks' count kept.
static int32_t av(World *w)
{
    size_t live = mem_test_live();
    int32_t v = ship_assets_value(w);
    if (live != mem_test_live()) {
        fprintf(stderr, "AV: %zu blocks, then %zu\n", live, mem_test_live());
        return -999;
    }
    return v;
}

// AV-1 (CP_239 F-5, F-7): the sandbox's CARGO.CRG: SM's weapons 51, 55, 58 priced by records 62,
// 66, 69 (99, 5,000, 5,000) with helm 3's record 181 (100,000); no weapons, each helm's record.
UTEST(shipmenu, AV_1_sandbox)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's CARGO.CRG");
    }
    ASSERT_TRUE(av_start("av1", NULL, -1));
    ASSERT_TRUE(content_set_installation(game_dir()));
    EXPECT_EQ(N(110099), N(av(&g_world)));
    slots_empty(&g_world);
    static const struct {
        uint8_t helm;
        int32_t want;
    } rows[8] = {{0, 1000},    {3, 100000},  {4, 250000},     {5, 1000},
                 {10, 500000}, {11, 100000}, {12, 200000000}, {13, 1000}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        g_world.game.ship.helm = rows[i].helm;
        EXPECT_EQ(N(rows[i].want), N(av(&g_world)));
    }
}

// AV-2 to AV-4 (CP_239 F-5, F-9): DEFAULT.CRG's values alone (no weapon, helm 0): the price bound
// on both sides, its high word 14 and 16, negative prices; the 32-bit products and sums; the
// floor of 1000.
UTEST(shipmenu, AV_2_4_values)
{
    const struct {
        CARGO recs[3];
        int n;
        int32_t want;
    } rows[] = {
        {{AREC(1, 400, 999999), AREC(2, 400, 1000000), AREC(3, 400, 0x100000)}, 3, 304653},
        {{AREC(1, 400, 0xEFFFF)}, 1, 98159},
        {{AREC(1, 4000, 4000000), AREC(2, 4000, -4001)}, 2, 3995999},
        {{AREC(1, 4000, 4000000), AREC(2, 16000, 999999)}, 2, 3805692},
        {{AREC(1, 4000, 0x7FFFFFFF), AREC(2, 16000, 800000000)}, 2, 1052512704},
        {{AREC(1, 4000, 0x7FFFFFFF), AREC(2, 4000, 0x7FFFFFFF)}, 2, 1000},
        {{AREC(1, 4000, 999)}, 1, 1000},
        {{AREC(1, 4000, 1000)}, 1, 1000},
        {{AREC(1, 4000, 1001)}, 1, 1001},
        {{AREC(1, 4000, -5000)}, 1, 1000},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[32];
        snprintf(leaf, sizeof leaf, "av2_%zu", i);
        ASSERT_TRUE(av_start(leaf, rows[i].recs, rows[i].n));
        slots_empty(&g_world);
        g_world.game.ship.helm = 0;
        int32_t got = av(&g_world);
        EXPECT_EQ(N(rows[i].want), N(got));
        if (got != rows[i].want) {
            fprintf(stderr, "AV row %zu\n", i);
        }
    }
}

static ITEM zero_items[10];

// AV-5 (CP_239 F-5, F-7): a crafted CARGO.CRG of 200; SM's weapons (records 62, 66, 69: 3,197),
// slot 0's charges without an item and slot 2's item 52 without charges not counted; each helm's
// record (181-185: 1,181-1,185; 13 none); the charges from the World's array, not weapons_items.
UTEST(shipmenu, AV_5_crafted)
{
    ASSERT_TRUE(av_start("av5", NULL, -1));
    ASSERT_TRUE(inst_place("av5", 200));
    g_world.game.weapons[0].charges = 1;
    g_world.game.ship.slots[2].item = 52;
    g_world.game.weapons[2].charges = 0;
    static const struct {
        uint8_t helm;
        int32_t want;
    } rows[6] = {{3, 4378}, {4, 4379}, {10, 4380}, {11, 4381}, {12, 4382}, {13, 3197}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        g_world.game.ship.helm = rows[i].helm;
        EXPECT_EQ(N(rows[i].want), N(av(&g_world)));
    }
    memset(zero_items, 0, sizeof zero_items);
    g_world.game.ship.helm = 3;
    g_world.game.ship.weapons_items = zero_items;
    EXPECT_EQ(N(4378), N(av(&g_world)));
}

// AV-6 (CP_239 F-8 (d)): a CARGO.CRG of 63: records 66 and 69 past the file keep record 62's value
// (3 x 1,062); a first read past it from the zeroed record (0 with DEFAULT.CRG's 2,000).
UTEST(shipmenu, AV_6_past_file)
{
    ASSERT_TRUE(av_start("av6", NULL, -1));
    ASSERT_TRUE(inst_place("av6", 63));
    g_world.game.ship.helm = 0;
    EXPECT_EQ(N(3186), N(av(&g_world)));
    CARGO one[1] = {AREC(1, 4000, 2000)};
    ASSERT_TRUE(hold_place("av6", one, 1));
    g_world.game.ship.slots[1].item = 0;
    g_world.game.ship.slots[9].item = 0;
    EXPECT_EQ(N(2000), N(av(&g_world)));
}

// AV-7 (CP_239 D-2): on w2 (SM, helm 3) with g_world holding no weapon and helm 0: w2's value, both
// Worlds unchanged.
UTEST(shipmenu, AV_7_other_world)
{
    ASSERT_TRUE(av_start("av7", NULL, -1));
    ASSERT_TRUE(inst_place("av7", 200));
    w2_from_sm();
    slots_empty(&g_world);
    g_world.game.ship.helm = 0;
    memcpy(&world_before, &g_world, sizeof world_before);
    static World w2_before;
    memcpy(&w2_before, &w2, sizeof w2_before);
    EXPECT_EQ(N(4378), N(av(&w2)));
    EXPECT_EQ(0, memcmp(&world_before, &g_world, sizeof world_before));
    EXPECT_EQ(0, memcmp(&w2_before, &w2, sizeof w2_before));
}

// ------------------------------------------------------------- the boxes: RP and CF's start

// Set-1 make codes of the digits and the minus.
static uint8_t digit_scan(char c)
{
    if (c == '-') {
        return 0x0C;
    }
    return c == '0' ? 0x0B : (uint8_t)(0x02 + (c - '1'));
}

// s typed from step, one character a step, then Enter (the edit's end) and Enter (OK): the step
// after them.
static int typed(int step, const char *s)
{
    for (const char *p = s; *p != '\0'; p++) {
        key(step++, digit_scan(*p));
    }
    key(step++, K_ENTER);
    key(step++, K_ENTER);
    return step;
}

// The engine in virtual time with the observer, the screen, SM, no installation; acts from the
// first observation; the current game SCRATCH/<leaf> holding the records (none for n -1); day 100
// of year 2.
static bool box_start(const char *leaf, const CARGO *recs, int n)
{
    if (!engine_start(time_seen) || !screen_ready()) {
        return false;
    }
    acts_n = 0;
    opened = false;
    open_test = OPEN_FIRST;
    memset(snaps, 0, sizeof snaps);
    g_world.dgroup.day = 100;
    g_world.dgroup.year = 2;
    return hold_place(leaf, recs, n);
}

static void go_repair(void) { ship_repair(); }
static void go_confiscate(void) { cargo_confiscate(); }

// ---------------------------------------------------------------------- CF: cargo_confiscate

static int32_t cf_gold;
static bool cf_empty;

// At the box: the captain's gold and DEFAULT.CRG's bytes.
static void cf_note(void)
{
    cf_gold = g_party.crew[0].gold;
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRG", hold_dir);
    size_t size = 0;
    uint8_t *b = host_load_file(path, &size);
    cf_empty = b != NULL && size == 2 && b[0] == 0 && b[1] == 0;
    host_free(b);
}

// CF-1, CF-2 (CP_239 F-6): before the box the captain's gold 0 and DEFAULT.CRG its count word 0
// alone (made when missing); the box's text; the other crew's gold kept.
UTEST(shipmenu, CF_confiscate)
{
    for (int k = 0; k < 2; k++) {
        CARGO recs[3] = {WOOD(1, 4000), ORE(2, 4000), CATTLE(3, 4000)};
        ASSERT_TRUE(box_start(k == 0 ? "cf1" : "cf2", recs, k == 0 ? 3 : -1));
        g_party.crew[0].gold = k == 0 ? 0x12345678 : -5;
        g_party.crew[1].gold = 777;
        cf_gold = -1;
        cf_empty = false;
        call_at(1, cf_note);
        key(2, K_ENTER);
        run(go_confiscate);
        EXPECT_RUN(0);
        static const char *const want[1] = {
            "box: YOUR GOLD AND CARGO ARE CONFISCATED FOR TAXES OWING!"};
        EXPECT_TRUE(LOG_IS(want));
        EXPECT_EQ(N(0), N(cf_gold));
        EXPECT_TRUE(cf_empty);
        EXPECT_EQ(N(0), N(g_party.crew[0].gold));
        EXPECT_EQ(N(777), N(g_party.crew[1].gold));
        EXPECT_GE(N(now_ns), N(open_at + STEP(2)));
    }
}

// ---------------------------------------------------------------------------- RP: ship_repair

// What a REPAIRS run left: the hull, the day and year, the log.
typedef struct RpWant {
    int16_t hull, day, year;
    const char *box; // the one box, NULL for none
} RpWant;

static bool rp_is(const RpWant *w)
{
    bool ok = g_world.game.ship.hull == w->hull && g_world.dgroup.day == w->day &&
              g_world.dgroup.year == w->year;
    if (!ok) {
        fprintf(stderr, "RP: hull %d day %d year %d, want %d %d %d\n", g_world.game.ship.hull,
                g_world.dgroup.day, g_world.dgroup.year, w->hull, w->day, w->year);
    }
    if (w->box == NULL) {
        return ok && log_is(NULL, 0);
    }
    char line[LOG_NAME];
    snprintf(line, sizeof line, "box: %s", w->box);
    const char *const want[1] = {line};
    return ok && log_is(want, 1);
}

// A refusal: its one box closed by Enter; the hull, the day and year and DEFAULT.CRG kept.
static bool rp_refused(const char *box, const int16_t *ids, const uint16_t *amounts, int n)
{
    key(1, K_ENTER);
    int16_t hull = g_world.game.ship.hull;
    run(go_repair);
    RpWant w = {hull, 100, 2, box};
    bool ok = R.opened && R.no_draw && R.live == 0 && rp_is(&w);
    return ok && (n < 0 || hold_is(ids, amounts, n));
}

// RP-1 (CP_239 F-3): each refusal before the file on both sides of its test, in order.
UTEST(shipmenu, RP_1_refusals)
{
    static const int16_t ids[1] = {1};
    static const uint16_t am[1] = {20000};
    CARGO recs[1] = {WOOD(1, 20000)};

    ASSERT_TRUE(box_start("rp1_a", recs, 1));
    g_world.dgroup.combat_state = 1;
    g_world.game.ship.hull = 10;
    g_party.crew_alive = 4;
    EXPECT_TRUE(rp_refused("Can't Repair ship during combat.", ids, am, 1));

    ASSERT_TRUE(box_start("rp1_b", recs, 1));
    g_world.dgroup.combat_state = 2;
    key(1, K_ESC);
    key(2, K_ENTER);
    run(go_repair);
    EXPECT_RUN(0);
    RpWant w4 = {10, 128, 2, "4 Hull Points Repaired."};
    EXPECT_TRUE(rp_is(&w4));

    ASSERT_TRUE(box_start("rp1_c", recs, 1));
    g_world.game.ship.hull = 10;
    g_party.crew_alive = 4;
    EXPECT_TRUE(rp_refused("SHIP IS NOT DAMAGED.", ids, am, 1));

    ASSERT_TRUE(box_start("rp1_d", recs, 1));
    g_world.game.ship.hull = 9;
    key(1, K_ESC);
    key(2, K_ENTER);
    run(go_repair);
    EXPECT_RUN(0);
    RpWant w1 = {10, 107, 2, "1 Hull Points Repaired."};
    EXPECT_TRUE(rp_is(&w1));
    static const uint16_t am1[1] = {16000};
    EXPECT_TRUE(hold_is(ids, am1, 1));

    ASSERT_TRUE(box_start("rp1_e", recs, 1));
    g_party.crew_alive = 4;
    EXPECT_TRUE(rp_refused("Not enough crew to repair ship.", ids, am, 1));

    ASSERT_TRUE(box_start("rp1_f", recs, 1));
    g_party.crew_alive = 5;
    key(1, K_ESC);
    key(2, K_ENTER);
    run(go_repair);
    EXPECT_RUN(0);
    EXPECT_TRUE(rp_is(&w4));
}

// [DR-1.0.1 #252] RP-9 (CP_239 F-3): "SHIP IS NOT DAMAGED." and "NOT ENOUGH MATERIALS TO REPAIR
// SHIP." (3,999) centred unmoved while open (the audit's CONST-336d93df, CONST-fae246fe).
UTEST(shipmenu, RP_9_boxes_centred)
{
    CARGO recs[1] = {WOOD(1, 20000)};
    ASSERT_TRUE(box_start("rp9_a", recs, 1));
    g_world.game.ship.hull = 10;
    box_at_n = 0;
    call_at(1, box_at_note);
    key(1, K_ENTER);
    run(go_repair);
    RpWant w = {10, 100, 2, "SHIP IS NOT DAMAGED."};
    EXPECT_TRUE(rp_is(&w));
    EXPECT_TRUE(boxes_centred(1));

    CARGO d[1] = {WOOD(1, 3999)};
    ASSERT_TRUE(box_start("rp9_b", d, 1));
    int16_t hull = g_world.game.ship.hull;
    box_at_n = 0;
    call_at(1, box_at_note);
    key(1, K_ENTER);
    run(go_repair);
    RpWant w_short = {hull, 100, 2, "NOT ENOUGH MATERIALS TO REPAIR SHIP."};
    EXPECT_TRUE(rp_is(&w_short));
    EXPECT_TRUE(boxes_centred(1));
}

// RP-2 (CP_239 F-3): the hold's refusals (no file, a count of 0, no matching record, 3,999) and
// the sums: the last record counted, metal's items, the materials of no repair.
UTEST(shipmenu, RP_2_hold)
{
    ASSERT_TRUE(box_start("rp2_a", NULL, -1));
    EXPECT_TRUE(rp_refused("NO REPAIR MATERIAL IN CARGO.", NULL, NULL, -1));

    ASSERT_TRUE(box_start("rp2_b", NULL, 0));
    EXPECT_TRUE(rp_refused("NO REPAIR MATERIAL IN CARGO.", NULL, NULL, 0));

    CARGO c[2] = {ORE(1, 20000), WOOD2(2, 20000)};
    static const int16_t ids_c[2] = {1, 2};
    static const uint16_t am_c[2] = {20000, 20000};
    ASSERT_TRUE(box_start("rp2_c", c, 2));
    EXPECT_TRUE(rp_refused("NO REPAIR MATERIAL IN CARGO.", ids_c, am_c, 2));

    CARGO d[1] = {WOOD(1, 3999)};
    static const int16_t ids_d[1] = {1};
    static const uint16_t am_d[1] = {3999};
    ASSERT_TRUE(box_start("rp2_d", d, 1));
    EXPECT_TRUE(rp_refused("NOT ENOUGH MATERIALS TO REPAIR SHIP.", ids_d, am_d, 1));

    CARGO e[3] = {WOOD(1, 2000), ORE(2, 9000), WOOD(3, 2000)};
    ASSERT_TRUE(box_start("rp2_e", e, 3));
    key(1, K_ESC);
    key(2, K_ENTER);
    run(go_repair);
    EXPECT_RUN(0);
    RpWant w1 = {7, 107, 2, "1 Hull Points Repaired."};
    EXPECT_TRUE(rp_is(&w1));
    static const int16_t ids_e[1] = {2};
    static const uint16_t am_e[1] = {9000};
    EXPECT_TRUE(hold_is(ids_e, am_e, 1));

    CARGO f[2] = {STEEL(1, 2000), X1150(2, 2000)};
    ASSERT_TRUE(box_start("rp2_f", f, 2));
    g_world.game.ship.hull_material = 2;
    key(1, K_ESC);
    key(2, K_ENTER);
    run(go_repair);
    EXPECT_RUN(0);
    EXPECT_TRUE(rp_is(&w1));
    // STEEL used up, X1150 moved into its place and skipped (GD §13).
    static const int16_t ids_f[1] = {2};
    static const uint16_t am_f[1] = {2000};
    EXPECT_TRUE(hold_is(ids_f, am_f, 1));

    CARGO g[1] = {X1151(1, 4000)};
    static const uint16_t am_g[1] = {4000};
    ASSERT_TRUE(box_start("rp2_g", g, 1));
    g_world.game.ship.hull_material = 2;
    EXPECT_TRUE(rp_refused("NO REPAIR MATERIAL IN CARGO.", ids_d, am_g, 1));

    CARGO h[1] = {WOOD(1, 20000)};
    static const uint16_t am_h[1] = {20000};
    ASSERT_TRUE(box_start("rp2_h", h, 1));
    g_world.game.ship.hull_material = 4;
    EXPECT_TRUE(rp_refused("NO REPAIR MATERIAL IN CARGO.", ids_d, am_h, 1));
}

// RP-3 (CP_239 F-3, AD-13): the box's answers on [W 20000] (points 5, damage 4): ESC on the
// untouched box and Enter repair the default 4; CANCEL nothing; an edit ended by ESC, then ESC,
// the default; the default the points when fewer (2 and 4).
UTEST(shipmenu, RP_3_box)
{
    CARGO recs[1] = {WOOD(1, 20000)};
    static const int16_t ids[1] = {1};
    static const uint16_t am4[1] = {4000};
    RpWant w4 = {10, 128, 2, "4 Hull Points Repaired."};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(box_start("rp3_a", recs, 1));
        int16_t air = g_world.game.ship.air;
        uint8_t quality = g_world.game.ship.air_quality;
        if (k == 0) {
            key(1, K_ESC);
            key(2, K_ENTER);
        } else if (k == 1) {
            key(1, K_ENTER);
            key(2, K_ENTER);
        } else {
            key(1, digit_scan('2'));
            key(2, K_ESC);
            key(3, K_ESC);
            key(4, K_ENTER);
        }
        run(go_repair);
        EXPECT_RUN(0);
        EXPECT_TRUE(rp_is(&w4));
        EXPECT_TRUE(hold_is(ids, am4, 1));
        EXPECT_STREQ("4 Hull Points Repaired.", g_sprintf_buf);
        EXPECT_EQ(N(air), N(g_world.game.ship.air));
        EXPECT_EQ(N(quality), N(g_world.game.ship.air_quality));
    }

    ASSERT_TRUE(box_start("rp3_c", recs, 1));
    key(1, K_C);
    run(go_repair);
    EXPECT_RUN(0);
    RpWant none = {6, 100, 2, NULL};
    EXPECT_TRUE(rp_is(&none));
    static const uint16_t am20[1] = {20000};
    EXPECT_TRUE(hold_is(ids, am20, 1));

    static const struct {
        uint16_t amount;
        int16_t hull, day;
        const char *box;
    } rows[2] = {{8000, 8, 114, "2 Hull Points Repaired."},
                 {16000, 10, 128, "4 Hull Points Repaired."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CARGO one[1] = {WOOD(1, rows[i].amount)};
        ASSERT_TRUE(box_start("rp3_d", one, 1));
        key(1, K_ESC);
        key(2, K_ENTER);
        run(go_repair);
        EXPECT_RUN(0);
        RpWant w = {rows[i].hull, rows[i].day, 2, rows[i].box};
        EXPECT_TRUE(rp_is(&w));
        EXPECT_TRUE(hold_is(NULL, NULL, 0));
    }
}

// RP-4 (CP_239 F-3, F-9): typed amounts on [W 20000] (points 5, damage 4): below 1, above the
// points, cut to the damage, the low word of 65537, a negative one.
UTEST(shipmenu, RP_4_typed)
{
    static const struct {
        const char *text;
        int16_t hull, day;
        uint16_t left;
        const char *box;
    } rows[7] = {
        {"0", 6, 100, 20000, "Can't Repair that much."},
        {"1", 7, 107, 16000, "1 Hull Points Repaired."},
        {"4", 10, 128, 4000, "4 Hull Points Repaired."},
        {"5", 10, 128, 4000, "4 Hull Points Repaired."},
        {"6", 6, 100, 20000, "Can't Repair that much."},
        {"65537", 7, 107, 16000, "1 Hull Points Repaired."},
        {"-1", 6, 100, 20000, "Can't Repair that much."},
    };
    static const int16_t ids[1] = {1};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CARGO recs[1] = {WOOD(1, 20000)};
        ASSERT_TRUE(box_start("rp4", recs, 1));
        int step = typed(1, rows[i].text);
        key(step, K_ENTER);
        run(go_repair);
        EXPECT_RUN(0);
        RpWant w = {rows[i].hull, rows[i].day, 2, rows[i].box};
        EXPECT_TRUE(rp_is(&w));
        const uint16_t left[1] = {rows[i].left};
        EXPECT_TRUE(hold_is(ids, left, 1));
        if (g_world.game.ship.hull != rows[i].hull) {
            fprintf(stderr, "RP-4: \"%s\"\n", rows[i].text);
        }
    }
}

static CARGO rp5_hold[287];

// RP-5 (CP_239 F-3, F-9): the days: crew 10 (2 a day), 14, 15 and 20 for an amount of 1; the year's
// carry at 365 / 366; amount x 7 at 16 bits' edge (4681 / 4682) on a hold of 287 x 65,535.
UTEST(shipmenu, RP_5_days)
{
    static const struct {
        int16_t alive, hull, day, want_day, want_year;
    } rows[6] = {
        {10, 6, 100, 114, 2}, {14, 9, 100, 103, 2}, {15, 9, 100, 102, 2},
        {20, 9, 100, 102, 2}, {9, 6, 337, 365, 2},  {9, 6, 338, 1, 3},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        CARGO recs[1] = {WOOD(1, 20000)};
        ASSERT_TRUE(box_start("rp5", recs, 1));
        g_party.crew_alive = rows[i].alive;
        g_world.game.ship.hull = rows[i].hull;
        g_world.dgroup.day = rows[i].day;
        key(1, K_ESC);
        key(2, K_ENTER);
        run(go_repair);
        EXPECT_RUN(0);
        EXPECT_EQ(N(10), N(g_world.game.ship.hull));
        EXPECT_EQ(N(rows[i].want_day), N(g_world.dgroup.day));
        EXPECT_EQ(N(rows[i].want_year), N(g_world.dgroup.year));
    }

    for (int16_t i = 0; i < 287; i++) {
        rp5_hold[i] = WOOD((int16_t)(i + 1), 65535);
    }
    static const struct {
        const char *text;
        int16_t hull, day;
    } big[2] = {{"4681", 4681, -32669}, {"4682", 4682, 102}};
    for (size_t i = 0; i < COUNT(big); i++) {
        ASSERT_TRUE(box_start("rp5_big", rp5_hold, 287));
        g_world.game.ship.hull = 0;
        g_world.game.ship.hull_max = 5000;
        int step = typed(1, big[i].text);
        key(step, K_ENTER);
        run(go_repair);
        EXPECT_RUN(0);
        EXPECT_EQ(N(big[i].hull), N(g_world.game.ship.hull));
        EXPECT_EQ(N(big[i].day), N(g_world.dgroup.day));
        EXPECT_EQ(N(2), N(g_world.dgroup.year));
    }
}

// RP-6 (CP_239 F-2, F-3, GD §13): REPAIR's skipped record: [W 3000, W 5000, ORE 4000] repairs 2
// and leaves W 5000.
UTEST(shipmenu, RP_6_skipped)
{
    CARGO recs[3] = {WOOD(1, 3000), WOOD(2, 5000), ORE(3, 4000)};
    ASSERT_TRUE(box_start("rp6", recs, 3));
    key(1, K_ESC);
    key(2, K_ENTER);
    run(go_repair);
    EXPECT_RUN(0);
    RpWant w = {8, 114, 2, "2 Hull Points Repaired."};
    EXPECT_TRUE(rp_is(&w));
    static const int16_t ids[2] = {2, 3};
    static const uint16_t am[2] = {5000, 4000};
    EXPECT_TRUE(hold_is(ids, am, 2));
}

// RP-7 (CP_239 F-3, D-8): a hull above its maximum (damage -1): ESC refuses its default "-1"; a
// typed 1 is cut to -1, the hull back to its maximum and the record grown by 4,000.
UTEST(shipmenu, RP_7_over_maximum)
{
    CARGO recs[1] = {WOOD(1, 20000)};
    static const int16_t ids[1] = {1};
    ASSERT_TRUE(box_start("rp7_a", recs, 1));
    g_world.game.ship.hull = 11;
    key(1, K_ESC);
    key(2, K_ENTER);
    run(go_repair);
    EXPECT_RUN(0);
    RpWant refused = {11, 100, 2, "Can't Repair that much."};
    EXPECT_TRUE(rp_is(&refused));
    static const uint16_t am20[1] = {20000};
    EXPECT_TRUE(hold_is(ids, am20, 1));

    ASSERT_TRUE(box_start("rp7_b", recs, 1));
    g_world.game.ship.hull = 11;
    int step = typed(1, "1");
    key(step, K_ENTER);
    run(go_repair);
    EXPECT_RUN(0);
    RpWant w = {10, 102, 2, "-1 Hull Points Repaired."};
    EXPECT_TRUE(rp_is(&w));
    static const uint16_t am24[1] = {24000};
    EXPECT_TRUE(hold_is(ids, am24, 1));
}

// [DR-1.0.1 #248] ------------------------------------------------- CG: cargo_status_screen

// The keys CARGO STATUS's cases add (set 1; End extended).
enum { K_P = 0x19, K_S = 0x1F, K_D = 0x20, K_N = 0x31, K_END = 0x4F };

static void go_cargo(void) { cargo_status_screen(COLOR); }
static void go_cargo_21(void) { cargo_status_screen(0x21); }

// CARGO STATUS's controls on ref (CP_248 F-1's literals): WS's list and slider with the height 49h
// and the slider's maximum 48h.
static void ref_cg_gadgets(GADGET *list, GUI_LIST *lr, GADGET *slider, GUI_SLIDER *sr, char **rows,
                           int16_t count, int16_t current, int16_t top, int16_t ks, int16_t ke)
{
    ref_ws_gadgets(list, lr, slider, sr, rows, count, current, top, ks, ke);
    sr->max = 0x48;
    slider->h = 0x49;
    list->h = 0x49;
}

// LOOKCRG coloured 20h and moved by (B0h, 17h); *ok when its four buttons are POOL, SPLIT, DROP and
// EXIT (14h-17h) at (B4h, 7Dh), (D4h, 7Dh), (F6h, 7Dh) and (11Ah, 7Dh).
static GADGET *ref_lookcrg(bool *ok)
{
    GADGET *list = btn_load("lookcrg");
    static const int16_t xs[4] = {0xB4, 0xD4, 0xF6, 0x11A};
    int n = 0;
    bool at = true;
    for (GADGET *g = list; g != NULL; g = g->next) {
        if (g->type != 1 || g->data == NULL) {
            exit(98);
        }
        ((GUI_BUTTON *)g->data)->color = COLOR;
        g->x = (int16_t)(g->x + BX);
        g->y = (int16_t)(g->y + BY);
        at = at && n < 4 && g->x == xs[n] && g->y == 0x7D && g->id == 0x14 + n;
        n++;
    }
    *ok = n == 4 && at;
    return list;
}

// The CARGO line as F-1 draws it: numbers (load, capacity) or a bar's fill.
typedef struct CgLine {
    bool bars;
    int16_t load, capacity, fill;
} CgLine;

static const CgLine LINE_SM = {false, 11, 6, 0};

static void ref_cg_line(const CgLine *l)
{
    text_draw_shadowed(0xB5, 0x74, COLOR, "CARGO:");
    if (l->bars) {
        gui_draw_bar(0xD2, 0x74, 2, 100, l->fill);
        return;
    }
    char t[16];
    text_draw_shadowed(0xEC, 0x74, COLOR, "/");
    snprintf(t, sizeof t, "%d", (int)l->load);
    text_draw_shadowed(0xDD, 0x74, 0x0F, t);
    snprintf(t, sizeof t, "%d", (int)l->capacity);
    text_draw_shadowed(0xFB, 0x74, 0x0F, t);
}

// CARGO STATUS's box on ref: the panel redrawn, the zeroed panel, LOOKCRG placed, the title "SHIP'S
// CARGO", the CARGO line, then the list, the slider and LOOKCRG drawn; *ok as ref_lookcrg's.
static void ref_cg_box(char **rows, int16_t count, int16_t current, int16_t ks, int16_t ke,
                       const CgLine *line, bool *ok)
{
    ref_on();
    ref_panel();
    ref_box_panel();
    GADGET *b = ref_lookcrg(ok);
    gui_draw_title(0x84, BX, 0x1B, "SHIP'S CARGO");
    font_set(g_font_normal);
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_cg_gadgets(&list, &lr, &slider, &sr, rows, count, current, 0, ks, ke);
    slider.next = b;
    ref_cg_line(line);
    gui_draw_controls(&list);
    gui_controls_free(b);
    ref_off();
}

// The title swapped on ref as POOL swaps it: (B4h, 19h)-(132h, 20h) in the face colour, the text.
static void ref_cg_title(const char *text)
{
    drawbuf_select(ref);
    RECT r = {0xB4, 0x19, 0x132, 0x20};
    gfx_set_color(FACE);
    gfx_fill_rect(&r);
    gui_draw_title(0x84, BX, 0x1B, text);
    ref_off();
}

// The list alone and the slider alone on ref.
static void ref_cg_list(char **rows, int16_t count, int16_t current, int16_t top)
{
    ref_on();
    font_set(g_font_normal);
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_cg_gadgets(&list, &lr, &slider, &sr, rows, count, current, top, 0, 10);
    gui_list_draw(&list);
    ref_off();
}

static void ref_cg_slider(int16_t ks, int16_t ke)
{
    ref_on();
    GADGET list;
    GADGET slider;
    GUI_LIST lr;
    GUI_SLIDER sr;
    ref_cg_gadgets(&list, &lr, &slider, &sr, NULL, 0, 0, 0, ks, ke);
    gui_slider_draw(&slider);
    ref_off();
}

static bool cg_list_equal(const uint8_t *got)
{
    return region_equal("list", got, 0xB5, 0x24, 0x122, 0x6E);
}

static bool cg_slider_equal(const uint8_t *got)
{
    return region_equal("slider", got, 0x125, 0x24, 0x135, 0x6E);
}

static bool cg_title_equal(const uint8_t *got)
{
    return region_equal("title", got, BX, BY, BX + 0x8C, 0x21);
}

// The expected rows (CP_248 F-2's format in the identity font, 4 px a character: a name of more
// than 15 characters cut to 15).
enum { ROWS_MAX = 1440 };
static char cg_text[ROWS_MAX][40];
static char *cg_rows[ROWS_MAX];

static void cg_row(int i, const char *name, uint16_t amount)
{
    char n[32];
    snprintf(n, sizeof n, "%s", name);
    size_t len = strlen(n);
    while (len > 0 && n[len - 1] == ' ') {
        n[--len] = '\0';
    }
    if (len > 15) {
        n[15] = '\0';
    }
    if (amount < 400) {
        snprintf(cg_text[i], sizeof cg_text[i], "%s~66~%u LBS", n, (unsigned)amount);
    } else if (amount < 4000) {
        snprintf(cg_text[i], sizeof cg_text[i], "%s~66~0.%u TONS", n,
                 (unsigned)(amount * 10u / 4000u));
    } else {
        unsigned tons = amount / 4000u;
        snprintf(cg_text[i], sizeof cg_text[i], "%s~66~%u.%u TONS", n, tons,
                 (amount - tons * 4000u) * 10u / 4000u);
    }
    cg_rows[i] = cg_text[i];
}

static void cg_rows_of(const CARGO *recs, int n)
{
    for (int i = 0; i < n && i < ROWS_MAX; i++) {
        cg_row(i, recs[i].name, recs[i].amount);
    }
}

// DEFAULT.CRG's bytes, and whether it holds exactly the n given.
static uint8_t *hold_bytes(size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRG", hold_dir);
    return host_load_file(path, n);
}

static bool hold_bytes_are(const uint8_t *want, size_t n)
{
    size_t got_n = 0;
    uint8_t *got = hold_bytes(&got_n);
    bool ok = got != NULL && got_n == n && memcmp(got, want, n) == 0;
    if (!ok) {
        fprintf(stderr, "DEFAULT.CRG: %zu bytes, want %zu\n", got_n, n);
    }
    host_free(got);
    return ok;
}

// DEFAULT.CRG holds the count and exactly the n records given (all their bytes).
static bool hold_recs_are(int count, const CARGO *recs, int n)
{
    size_t size = 2 + (size_t)n * CARGO_SIZE;
    uint8_t *want = calloc(size, 1);
    if (want == NULL) {
        return false;
    }
    want[0] = (uint8_t)(count & 0xFF);
    want[1] = (uint8_t)((count >> 8) & 0xFF);
    for (int i = 0; i < n; i++) {
        world_cargo_write(&recs[i], want + 2 + (size_t)i * CARGO_SIZE);
    }
    bool ok = hold_bytes_are(want, size);
    free(want);
    return ok;
}

// CG-1 (CP_248 F-1, F-2, F-7; AD-18; GD:RL-1): [SALT q3 399, B q5 3999, C q7 4001]; X, ESC, a right
// release: the box at the open (the rows, the knob 0-24 (72 / 3), LOOKCRG in 20h, CARGO 11 / 6), no
// save-under record; left: the file byte for byte, cargo_load 2 (8399 / 4000, rounded down), every
// block freed, passthrough 0, the dispatcher reset, the panel and its next (a SHIP chain) redrawn.
UTEST(shipmenu, CG_1_open_leave)
{
    CARGO recs[3] = {cg_rec(1, "SALT  ", 3, 399), cg_rec(2, "B", 5, 3999), cg_rec(3, "C", 7, 4001)};
    for (int k = 0; k < 3; k++) {
        CASE_START(OPEN_CARGO);
        ASSERT_TRUE(hold_place("cg1", recs, 3));
        size_t n0 = 0;
        uint8_t *before = hold_bytes(&n0);
        ASSERT_TRUE(before != NULL);
        GADGET *ship = btn_load("ship");
        g_panel_last_button->next = ship;
        snap(1, 0);
        if (k == 0) {
            key(2, K_X);
        } else if (k == 1) {
            key(2, K_ESC);
        } else {
            right_click(2);
        }
        run(go_cargo);
        EXPECT_RUN(0);
        EXPECT_TRUE(R.reset);
        EXPECT_TRUE(LOG_EMPTY());
        EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
        EXPECT_EQ(N(2), N(g_world.game.ship.cargo_load));
        EXPECT_TRUE(hold_bytes_are(before, n0));
        host_free(before);
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_EQ(N(0), N(snaps[0].n_erase));
        cg_rows_of(recs, 3);
        EXPECT_STREQ("SALT~66~399 LBS", cg_rows[0]);
        EXPECT_STREQ("B~66~0.9 TONS", cg_rows[1]);
        EXPECT_STREQ("C~66~1.0 TONS", cg_rows[2]);
        bool ok = false;
        ref_cg_box(cg_rows, 3, 0, 0, 24, &LINE_SM, &ok);
        ASSERT_TRUE(ok);
        EXPECT_TRUE(box_equal("box", snaps[0].pic));
        ref_on();
        ref_panel();
        ref_ship_chain();
        ref_off();
        EXPECT_TRUE(op_equal("op area after", tgt->bits));
        g_panel_last_button->next = NULL;
        gui_controls_free(ship);
    }
}

// The fonts CG-2 swaps in for every font.
static void fonts_all(FONT *f)
{
    g_font = f;
    g_font_tiny = f;
    g_font_normal = f;
    g_font_large = f;
}

// One CG-2 run: the hold of n, the list at the open against the rows given.
static void cg2_run(int *utest_result, const char *leaf, const CARGO *recs, int n,
                    const char *const *want)
{
    ASSERT_TRUE(hold_place(leaf, recs, n));
    snap(1, 0);
    key(2, K_ESC);
    run(go_cargo);
    EXPECT_RUN(0);
    ASSERT_TRUE(snaps[0].taken);
    static char *rows[8];
    for (int i = 0; i < n; i++) {
        rows[i] = (char *)want[i];
    }
    ref_cg_list(rows, (int16_t)n, 0, 0);
    EXPECT_TRUE(cg_list_equal(snaps[0].pic));
}

// CG-2 (CP_248 F-2): amounts 0, 400, 4,000 and 65,535, and a 30-character name (cut to 15, 60 px);
// a font of 4 px with 'W' of 5: a name of 62 px whole, one of 63 px less its last character; a font
// of 3 px: a row of 31 characters drawn.
UTEST(shipmenu, CG_2_rows)
{
    CASE_START(OPEN_CARGO);
    CARGO a[5] = {cg_rec(1, "R0", 1, 0), cg_rec(2, "R1", 1, 400), cg_rec(3, "R2", 1, 4000),
                  cg_rec(4, "R3", 1, 65535), cg_rec(5, "ABCDEFGHIJKLMNOPQRSTUVWXYZ1234", 1, 1)};
    static const char *const wa[5] = {"R0~66~0 LBS", "R1~66~0.1 TONS", "R2~66~1.0 TONS",
                                      "R3~66~16.3 TONS", "ABCDEFGHIJKLMNO~66~1 LBS"};
    cg2_run(utest_result, "cg2a", a, 5, wa);

    CASE_START(OPEN_CARGO);
    static FONT *two;
    if (two == NULL) {
        two = font_make(6, 4);
        ((uint8_t *)two)[2 + ('W' - 0x20)] = 4; // 'W' 5 px
    }
    fonts_all(two);
    CARGO b[2] = {cg_rec(1, "WWAAAAAAAAAAAAA", 1, 1), cg_rec(2, "WWWAAAAAAAAAAAA", 1, 1)};
    static const char *const wb[2] = {"WWAAAAAAAAAAAAA~66~1 LBS", "WWWAAAAAAAAAAA~66~1 LBS"};
    cg2_run(utest_result, "cg2b", b, 2, wb);

    CASE_START(OPEN_CARGO);
    static FONT *three;
    if (three == NULL) {
        three = font_make(6, 3);
    }
    fonts_all(three);
    CARGO c[1] = {cg_rec(1, "ABCDEFGHIJKLMNOPQR", 1, 65535)};
    static const char *const wc[1] = {"ABCDEFGHIJKLMNOPQR~66~16.3 TONS"};
    EXPECT_EQ(N(31), N(strlen(wc[0])));
    cg2_run(utest_result, "cg2c", c, 1, wc);
}

// CG-3 (CP_248 F-1): bars on: SM (11 / 6) 100 (cut); capacity 100 with a load of 100 and 101 (cut);
// a load of 0 1; a capacity of 0 1; a load of -1 (capacity 100) -1, kept. The load is cargo_load +
// 8 (slots 1, 3, 9).
UTEST(shipmenu, CG_3_bars)
{
    static const struct {
        int16_t cargo_load, capacity, fill;
    } rows[6] = {{3, 6, 100},  {92, 100, 100}, {93, 100, 100},
                 {-8, 100, 1}, {3, 0, 1},      {-9, 100, -1}};
    CARGO recs[1] = {cg_rec(1, "A", 1, 100)};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CASE_START(OPEN_CARGO);
        ASSERT_TRUE(hold_place("cg3", recs, 1));
        g_prefs.hp_bars = 1;
        g_world.game.ship.cargo_load = rows[i].cargo_load;
        g_world.game.ship.cargo_capacity = rows[i].capacity;
        snap(1, 0);
        key(2, K_ESC);
        run(go_cargo);
        EXPECT_RUN(0);
        ASSERT_TRUE(snaps[0].taken);
        cg_rows_of(recs, 1);
        CgLine line = {true, 0, 0, rows[i].fill};
        bool ok = false;
        ref_cg_box(cg_rows, 1, 0, 0, 72, &line, &ok);
        ASSERT_TRUE(ok);
        if (!box_equal("bars", snaps[0].pic)) {
            fprintf(stderr, "CG-3 row %zu\n", i);
            EXPECT_TRUE(false);
        }
    }
}

// CG-4 (CP_248 F-4; GD:RL-1): [A id 7 q10 30000, B id 7 q20 33999]: P (the title "SELECT CARGO TO
// POOL WITH"), Down, P: joined [A q30 63999], the title back and the row rebuilt; B 34000 and
// [40000, 40000] (a carry): "NOT THE SAME TYPE OF CARGO." twice (P again: the mark kept), the file
// as it was.
UTEST(shipmenu, CG_4_pool_sum)
{
    CASE_START(OPEN_CARGO);
    CARGO j[2] = {cg_rec(7, "A", 10, 30000), cg_rec(7, "B", 20, 33999)};
    ASSERT_TRUE(hold_place("cg4a", j, 2));
    key(1, K_P);
    snap(2, 0);
    arrow(3, K_DOWN);
    key(4, K_P);
    snap(5, 1);
    key(6, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    EXPECT_TRUE(LOG_EMPTY());
    CARGO joined = j[0];
    joined.quantity = 30;
    joined.amount = 63999;
    EXPECT_TRUE(hold_recs_are(1, &joined, 1));
    cg_rows_of(j, 2);
    bool ok = false;
    ref_cg_box(cg_rows, 2, 0, 0, 36, &LINE_SM, &ok);
    ref_cg_title("SELECT CARGO TO POOL WITH");
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(cg_title_equal(snaps[0].pic));
    cg_rows_of(&joined, 1);
    EXPECT_STREQ("A~66~15.9 TONS", cg_rows[0]);
    ref_cg_box(cg_rows, 1, 0, 0, 72, &LINE_SM, &ok);
    ASSERT_TRUE(snaps[1].taken);
    EXPECT_TRUE(box_equal("joined", snaps[1].pic));

    static const uint16_t second[2] = {34000, 40000};
    for (int k = 0; k < 2; k++) {
        CASE_START(OPEN_CARGO);
        CARGO r[2] = {cg_rec(7, "A", 10, k == 0 ? 30000 : 40000), cg_rec(7, "B", 20, second[k])};
        ASSERT_TRUE(hold_place("cg4b", r, 2));
        key(1, K_P);
        arrow(2, K_DOWN);
        key(3, K_P);
        key(4, K_ENTER);
        key(5, K_P);
        key(6, K_ENTER);
        key(7, K_X);
        run(go_cargo);
        EXPECT_RUN(0);
        static const char *const want[2] = {"box: NOT THE SAME TYPE OF CARGO.",
                                            "box: NOT THE SAME TYPE OF CARGO."};
        EXPECT_TRUE(LOG_IS(want));
        EXPECT_TRUE(hold_recs_are(2, r, 2));
    }
}

// CG-5 (CP_248 F-4, F-5; GD:RL-1): [A id 7 q1 500, B id 8, C id 7 kind 2, D id 7 q1 40]: P, Down, P
// "TOO LARGE TO POOL" (the id); Down, P the same (the kind); Up x2, P "CAN'T POOL CARGO WITH
// ITSELF."; the mark kept through each: Down x3, Enter joins D into A (q2 540); P (the title
// swapped), S: the title back, then SPLIT refuses A ("Only have one A."); Enter without a mark:
// nothing.
UTEST(shipmenu, CG_5_pool_refusals)
{
    CASE_START(OPEN_CARGO);
    CARGO r[4] = {cg_rec(7, "A", 1, 500), cg_rec(8, "B", 1, 100), cg_rec(7, "C", 1, 100),
                  cg_rec(7, "D", 1, 40)};
    r[2].kind = 2;
    ASSERT_TRUE(hold_place("cg5", r, 4));
    key(1, K_P);
    arrow(2, K_DOWN);
    key(3, K_P);
    key(4, K_ENTER);
    arrow(5, K_DOWN);
    key(6, K_P);
    key(7, K_ENTER);
    arrow(8, K_UP);
    arrow(9, K_UP);
    key(10, K_P);
    key(11, K_ENTER);
    arrow(12, K_DOWN);
    arrow(13, K_DOWN);
    arrow(14, K_DOWN);
    key(15, K_ENTER);
    key(16, K_P);
    snap(17, 0);
    key(18, K_S);
    key(19, K_ENTER);
    snap(20, 1);
    key(21, K_ENTER);
    key(22, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    static const char *const want[4] = {"box: TOO LARGE TO POOL", "box: TOO LARGE TO POOL",
                                        "box: CAN'T POOL CARGO WITH ITSELF.",
                                        "box: Only have one A."};
    EXPECT_TRUE(LOG_IS(want));
    CARGO left[3] = {r[0], r[1], r[2]};
    left[0].quantity = 2;
    left[0].amount = 540;
    EXPECT_TRUE(hold_recs_are(3, left, 3));
    cg_rows_of(left, 3);
    bool ok = false;
    ref_cg_box(cg_rows, 3, 0, 0, 24, &LINE_SM, &ok);
    ref_cg_title("SELECT CARGO TO POOL WITH");
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(cg_title_equal(snaps[0].pic));
    ref_cg_title("SHIP'S CARGO");
    ASSERT_TRUE(snaps[1].taken);
    EXPECT_TRUE(cg_title_equal(snaps[1].pic));
}

// [DR-1.0.1 #252] CG-10 (CP_248 F-4): CG-5's hold: P, Down, P "TOO LARGE TO POOL" (the id); Up, P
// "CAN'T POOL CARGO WITH ITSELF."; each centred unmoved while open (the audit's CONST-e6d6f2ec,
// CONST-090bcfa4, CONST-097044b6, CONST-7fd1cdf6).
UTEST(shipmenu, CG_10_pool_boxes_centred)
{
    CASE_START(OPEN_CARGO);
    CARGO r[2] = {cg_rec(7, "A", 1, 500), cg_rec(8, "B", 1, 100)};
    ASSERT_TRUE(hold_place("cg10", r, 2));
    box_at_n = 0;
    key(1, K_P);
    arrow(2, K_DOWN);
    key(3, K_P);
    call_at(4, box_at_note);
    key(4, K_ENTER);
    arrow(5, K_UP);
    key(6, K_P);
    call_at(7, box_at_note);
    key(7, K_ENTER);
    key(8, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    static const char *const want[2] = {"box: TOO LARGE TO POOL",
                                        "box: CAN'T POOL CARGO WITH ITSELF."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_TRUE(boxes_centred(2));
}

static bool cg11_presented, cg11_synced;
static void cg11_record(void) { cg11_presented = presented_region(0xB0, 0x17, 0x13C, 0x8D); }
static void cg11_after_home(void) { cg11_synced = presented_region(0x123, 0x24, 0x135, 0x6E); }

// [DR-1.0.1 #252] CG-11 (CP_248 F-1, F-3; WS-7's pattern): ten lines; at the first observation the
// presented box is the target's; the knob dragged to the track's end in one move: the list follows
// in the drag's loop to End's list (the audit's NEG-a43e7b25 never enters the loop, DEL-d60b0f7f
// moves the knob alone); then Home: one step after it the slider, synced without a present of its
// own (gui_slider_sync), is presented by the pass's end (DEL-58884446 leaves the knob of the drag
// on the screen); a present mouse hidden once before is hidden once after (DEL-e3861b1d leaves it
// 2).
UTEST(shipmenu, CG_11_open_drag_hide_count)
{
    CASE_START(OPEN_CARGO);
    big_stamp(10);
    ASSERT_TRUE(hold_place("cg11", held, 10));
    cg11_presented = false;
    cg11_synced = false;
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    call_at(0, cg11_record);
    button(1, 0, true, 0x12D, 0x27);
    move_to(4, 0x12D, 0x6D);
    button(7, 0, false, 0x12D, 0x6D);
    snap(10, 0);
    arrow(11, K_END);
    snap(12, 1);
    arrow(13, K_HOME);
    call_at(14, cg11_after_home);
    key(15, K_ESC);
    run(go_cargo);
    int16_t hidden = g_mouse_hide_count;
    g_mouse_hide_count = 0;
    g_mouse_present = 0;
    EXPECT_RUN(0);
    EXPECT_TRUE(cg11_presented);
    EXPECT_TRUE(cg11_synced);
    EXPECT_EQ(N(1), N(hidden));
    ASSERT_TRUE(snaps[0].taken);
    ASSERT_TRUE(snaps[1].taken);
    EXPECT_TRUE(lists_same(snaps[0].pic, snaps[1].pic, 0x6E));
    cg_rows_of(held, 10);
    ref_cg_list(cg_rows, 10, 0, 0);
    EXPECT_FALSE(cg_list_equal(snaps[1].pic));
}

// [DR-1.0.1 #252] CG-12 (CP_248 F-1, F-3; CG-9's ten lines, the knob 0-10): a click on the track
// below the knob (10-20), then one above it: the knob back to 0-10, held at the slider's minimum 0
// (the audit's CONST-e69033e0 holds it at 1: 1-11), the list at row 0.
UTEST(shipmenu, CG_12_slider_minimum)
{
    CASE_START(OPEN_CARGO);
    big_stamp(10);
    ASSERT_TRUE(hold_place("cg12", held, 10));
    click(1, 0x12D, 0x4E);
    click(4, 0x12D, 0x27);
    snap(8, 0);
    key(9, K_ESC);
    run(go_cargo);
    EXPECT_RUN(0);
    cg_rows_of(held, 10);
    ASSERT_TRUE(snaps[0].taken);
    ref_cg_list(cg_rows, 10, 0, 0);
    EXPECT_TRUE(cg_list_equal(snaps[0].pic));
    ref_cg_slider(0, 10);
    EXPECT_TRUE(cg_slider_equal(snaps[0].pic));
}

// [DR-1.0.1 #252] CG-13 (CP_248 F-6): [A, "B  ", C], Down, D: while the question is open its text,
// g_sprintf_buf, is "Drop B?", the current record's name trimmed (the audit's DEL-c71a34b2 formats
// an unset local, DEL-b74f97e0 leaves the buffer's earlier text); NO keeps the hold.
static char cg13_text[64];
static void cg13_note(void) { snprintf(cg13_text, sizeof cg13_text, "%s", g_sprintf_buf); }

UTEST(shipmenu, CG_13_drop_question)
{
    CASE_START(OPEN_CARGO);
    CARGO r[3] = {cg_rec(1, "A", 1, 100), cg_rec(2, "B  ", 1, 200), cg_rec(3, "C", 1, 300)};
    ASSERT_TRUE(hold_place("cg13", r, 3));
    memset(cg13_text, 0, sizeof cg13_text);
    arrow(1, K_DOWN);
    key(2, K_D);
    call_at(3, cg13_note);
    key(3, K_N);
    key(4, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    EXPECT_STREQ("Drop B?", cg13_text);
    EXPECT_TRUE(hold_recs_are(3, r, 3));
}

// CG-6 (CP_248 F-5; GD:RL-2): [Z q1 100, T] with Down, S: T [q1 1000 "A  "] "Only have one A.";
// [q2 550] refused; [q2 551] [Z, T q1 276, T q1 275]; [q3 1101] [Z, T q2 551, T q1 550]; [q8000h
// 4000] refused (signed); after a split the list at row 0.
UTEST(shipmenu, CG_6_split)
{
    static const struct {
        const char *name;
        uint16_t q, a;
        const char *box; // NULL: split
        uint16_t q0, a0, q1, a1;
    } rows[5] = {
        {"A  ", 1, 1000, "box: Only have one A.", 0, 0, 0, 0},
        {"T", 2, 550, "box: Only have one T.", 0, 0, 0, 0},
        {"T", 2, 551, NULL, 1, 276, 1, 275},
        {"T", 3, 1101, NULL, 2, 551, 1, 550},
        {"T", 0x8000, 4000, "box: Only have one T.", 0, 0, 0, 0},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        CASE_START(OPEN_CARGO);
        CARGO r[3] = {cg_rec(1, "Z", 1, 100), cg_rec(2, rows[i].name, rows[i].q, rows[i].a)};
        ASSERT_TRUE(hold_place("cg6", r, 2));
        arrow(1, K_DOWN);
        key(2, K_S);
        key(3, K_ENTER);
        snap(4, 0);
        key(5, K_X);
        run(go_cargo);
        EXPECT_RUN(0);
        if (rows[i].box != NULL) {
            const char *const want[1] = {rows[i].box};
            EXPECT_TRUE(log_is(want, 1));
            EXPECT_TRUE(hold_recs_are(2, r, 2));
            continue;
        }
        EXPECT_TRUE(LOG_EMPTY());
        r[2] = r[1];
        r[1].quantity = rows[i].q0;
        r[1].amount = rows[i].a0;
        r[2].quantity = rows[i].q1;
        r[2].amount = rows[i].a1;
        EXPECT_TRUE(hold_recs_are(3, r, 3));
        ASSERT_TRUE(snaps[0].taken);
        cg_rows_of(r, 3);
        ref_cg_list(cg_rows, 3, 0, 0);
        EXPECT_TRUE(cg_list_equal(snaps[0].pic));
    }
}

// CG-7 (CP_248 F-6, F-7): [A, B, C]: Down, D, NO: kept; D, OK: [A, C] saved. A 1-line hold: D, OK:
// "NO CARGO LEFT.", the screen ends, DEFAULT.CRG 00 00, cargo_load 0, every block freed.
UTEST(shipmenu, CG_7_drop)
{
    CASE_START(OPEN_CARGO);
    CARGO r[3] = {cg_rec(1, "A", 1, 100), cg_rec(2, "B", 1, 200), cg_rec(3, "C", 1, 300)};
    ASSERT_TRUE(hold_place("cg7a", r, 3));
    arrow(1, K_DOWN);
    key(2, K_D);
    key(3, K_N);
    key(4, K_D);
    key(5, K_ENTER);
    key(6, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    EXPECT_TRUE(LOG_EMPTY());
    CARGO left[2] = {r[0], r[2]};
    EXPECT_TRUE(hold_recs_are(2, left, 2));

    CASE_START(OPEN_CARGO);
    ASSERT_TRUE(hold_place("cg7b", r, 1));
    key(1, K_D);
    key(2, K_ENTER);
    key(3, K_ENTER);
    run(go_cargo);
    EXPECT_RUN(0);
    EXPECT_TRUE(R.reset);
    static const char *const want[1] = {"box: NO CARGO LEFT."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_TRUE(hold_recs_are(0, NULL, 0));
    EXPECT_EQ(N(0), N(g_world.game.ship.cargo_load));
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
}

// CG-8 (CP_248 F-1, F-9 (d)): no DEFAULT.CRG, a count of 0, and the colour 21h: "NO CARGO." alone,
// passthrough 0 after, no block; our type FFh: "YOU DON'T HAVE A SHIP!" with the passthrough
// untouched (3); FEh: the screen opens.
UTEST(shipmenu, CG_8_nothing)
{
    for (int k = 0; k < 3; k++) {
        CASE_START(OPEN_FIRST);
        ASSERT_TRUE(hold_place("cg8", NULL, k == 1 ? 0 : -1));
        key(1, K_ENTER);
        run(k == 2 ? go_cargo_21 : go_cargo);
        EXPECT_RUN(0);
        EXPECT_TRUE(R.reset);
        static const char *const want[1] = {"box: NO CARGO."};
        EXPECT_TRUE(LOG_IS(want));
        EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
    }
    CASE_START(OPEN_FIRST);
    g_world.game.ship.type = 0xFF;
    (void)kbd_set_passthrough(3);
    key(1, K_ENTER);
    run(go_cargo);
    EXPECT_RUN(0);
    static const char *const no_ship[1] = {"box: YOU DON'T HAVE A SHIP!"};
    EXPECT_TRUE(LOG_IS(no_ship));
    EXPECT_EQ(N(3), N(kbd_set_passthrough(-1)));
    (void)kbd_set_passthrough(0);

    CASE_START(OPEN_CARGO);
    CARGO r[1] = {cg_rec(1, "A", 1, 100)};
    ASSERT_TRUE(hold_place("cg8e", r, 1));
    g_world.game.ship.type = 0xFE;
    key(1, K_ESC);
    run(go_cargo);
    EXPECT_RUN(0);
    EXPECT_TRUE(LOG_EMPTY());
}

// CG-9 (CP_248 F-3, WS-4's pattern): ten lines (knob 10 long, factor 7): a click below the knob
// moves it to 10-20 and the list follows (row 1) with no sync; Down: row 2, the knob synced
// (14-24); Home: row 0 (0-10).
UTEST(shipmenu, CG_9_slider_sync)
{
    CASE_START(OPEN_CARGO);
    big_stamp(10);
    ASSERT_TRUE(hold_place("cg9", held, 10));
    click(1, 0x12D, 0x4E);
    snap(8, 0);
    arrow(9, K_DOWN);
    snap(10, 1);
    arrow(11, K_HOME);
    snap(12, 2);
    key(13, K_ESC);
    run(go_cargo);
    EXPECT_RUN(0);
    cg_rows_of(held, 10);
    static const int16_t current[3] = {1, 2, 0};
    static const int16_t knob[3] = {10, 14, 0};
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(snaps[i].taken);
        ref_cg_list(cg_rows, 10, current[i], 0);
        EXPECT_TRUE(cg_list_equal(snaps[i].pic));
        ref_cg_slider(knob[i], (int16_t)(knob[i] + 10));
        EXPECT_TRUE(cg_slider_equal(snaps[i].pic));
    }
}

// CH-1 (CP_248 F-11; GD:PD-76, AC-30): 706 stamped lines: End lists rows 697-705; X saves all 706
// byte for byte.
UTEST(shipmenu, CH_1_list_past_704)
{
    CASE_START(OPEN_CARGO);
    big_stamp(706);
    ASSERT_TRUE(hold_place("ch1", held, 706));
    arrow(1, K_END);
    snap(2, 0);
    key(3, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    EXPECT_TRUE(hold_recs_are(706, held, 706));
    cg_rows_of(held, 706);
    ASSERT_TRUE(snaps[0].taken);
    ref_cg_list(cg_rows, 706, 705, 697);
    EXPECT_TRUE(cg_list_equal(snaps[0].pic));
}

// CH-2 (CP_248 F-4, F-6, F-11): 706 lines, 704 and 705 joinable (id 9999): End, P, Up, P: 705 holds
// both, row 704 removed: 705 records saved, the joined one at 704.
UTEST(shipmenu, CH_2_pool_past_704)
{
    CASE_START(OPEN_CARGO);
    big_stamp(706);
    held[704].id = 9999;
    held[705].id = 9999;
    ASSERT_TRUE(hold_place("ch2", held, 706));
    arrow(1, K_END);
    key(2, K_P);
    arrow(3, K_UP);
    key(4, K_P);
    key(5, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    EXPECT_TRUE(LOG_EMPTY());
    CARGO joined = held[705];
    joined.quantity = (uint16_t)(held[705].quantity + held[704].quantity);
    joined.amount = (uint16_t)(held[705].amount + held[704].amount);
    held[704] = joined;
    EXPECT_TRUE(hold_recs_are(705, held, 705));
}

// CH-3 (CP_248 F-6, F-11): 706 lines: End, Up, D, OK: record 705 at 704, 705 records saved.
UTEST(shipmenu, CH_3_drop_past_704)
{
    CASE_START(OPEN_CARGO);
    big_stamp(706);
    ASSERT_TRUE(hold_place("ch3", held, 706));
    arrow(1, K_END);
    arrow(2, K_UP);
    key(3, K_D);
    key(4, K_ENTER);
    key(5, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    held[704] = held[705];
    EXPECT_TRUE(hold_recs_are(705, held, 705));
}

// CH-4 (CP_248 F-5, F-11): 704 lines, record 0 [q10 4000]: S: 705 records saved, record 704 [q5
// 2000], record 0 [q5 2000]; 705 lines: S: 706 saved.
UTEST(shipmenu, CH_4_split_past_704)
{
    for (int n = 704; n <= 705; n++) {
        CASE_START(OPEN_CARGO);
        big_stamp(n);
        held[0].quantity = 10;
        held[0].amount = 4000;
        ASSERT_TRUE(hold_place("ch4", held, n));
        key(1, K_S);
        key(2, K_X);
        run(go_cargo);
        EXPECT_RUN(0);
        EXPECT_TRUE(LOG_EMPTY());
        held[0].quantity = 5;
        held[0].amount = 2000;
        held[n] = held[0];
        EXPECT_TRUE(hold_recs_are(n + 1, held, n + 1));
    }
}

// CH-5 (CP_248 F-5, F-11): 1 line [q1000 64000] (room 10): S x7, (Down, S) x3: after the 10th split
// 11 rows, the pointers grown: End lists rows 2-10; saved amounts 500, 4000, 16000, 8000, 4000,
// 2000, 1000, 500, 16000, 8000, 4000 and quantities 8, 63, 250, 125, 62, 31, 16, 8, 250, 125, 62;
// cargo_load 16.
UTEST(shipmenu, CH_5_rows_grow)
{
    CASE_START(OPEN_CARGO);
    CARGO one[1] = {cg_rec(1, "BIG", 1000, 64000)};
    ASSERT_TRUE(hold_place("ch5", one, 1));
    int step = 1;
    for (int i = 0; i < 7; i++) {
        key(step++, K_S);
    }
    for (int i = 0; i < 3; i++) {
        arrow(step++, K_DOWN);
        key(step++, K_S);
    }
    arrow(step++, K_END);
    snap(step++, 0);
    key(step, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    EXPECT_TRUE(LOG_EMPTY());
    static const uint16_t amounts[11] = {500,  4000, 16000, 8000, 4000, 2000,
                                         1000, 500,  16000, 8000, 4000};
    static const uint16_t quantities[11] = {8, 63, 250, 125, 62, 31, 16, 8, 250, 125, 62};
    static CARGO want[11];
    for (int i = 0; i < 11; i++) {
        want[i] = one[0];
        want[i].amount = amounts[i];
        want[i].quantity = quantities[i];
    }
    EXPECT_TRUE(hold_recs_are(11, want, 11));
    EXPECT_EQ(N(16), N(g_world.game.ship.cargo_load));
    cg_rows_of(want, 11);
    ASSERT_TRUE(snaps[0].taken);
    ref_cg_list(cg_rows, 11, 10, 2);
    EXPECT_TRUE(cg_list_equal(snaps[0].pic));
}

// CH-6 (CP_248 F-11; TA-1.0.1.8 Q-4): 791, 792 and 1,440 lines, Down x20: knobs 2-12, 20-30, 10-20
// (row 20 divided by 10, 1 and 2: the multiply 0); 1,440 lines, a click below the knob (10-20):
// item 2 x 10 = 20, two PgDn's from row 0 (row 18 at the top), where a multiply of 1 gave five
// Downs.
UTEST(shipmenu, CH_6_coarse_scale)
{
    static const struct {
        int n;
        int16_t ks;
    } rows[3] = {{791, 2}, {792, 20}, {1440, 10}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CASE_START(OPEN_CARGO);
        big_stamp(rows[i].n);
        ASSERT_TRUE(hold_place("ch6", held, rows[i].n));
        for (int k = 1; k <= 20; k++) {
            arrow(k, K_DOWN);
        }
        snap(21, 0);
        key(22, K_ESC);
        run(go_cargo);
        EXPECT_RUN(0);
        ASSERT_TRUE(snaps[0].taken);
        ref_cg_slider(rows[i].ks, (int16_t)(rows[i].ks + 10));
        if (!cg_slider_equal(snaps[0].pic)) {
            fprintf(stderr, "CH-6 %d lines\n", rows[i].n);
            EXPECT_TRUE(false);
        }
    }
    CASE_START(OPEN_CARGO);
    big_stamp(1440);
    ASSERT_TRUE(hold_place("ch6c", held, 1440));
    click(1, 0x12D, 0x4E);
    snap(8, 0);
    key(9, K_ESC);
    run(go_cargo);
    EXPECT_RUN(0);
    cg_rows_of(held, 1440);
    ASSERT_TRUE(snaps[0].taken);
    ref_cg_list(cg_rows, 1440, 18, 18);
    EXPECT_TRUE(cg_list_equal(snaps[0].pic));
    ref_cg_slider(10, 20);
    EXPECT_TRUE(cg_slider_equal(snaps[0].pic));
}

// CN-1 (CP_248 F-12; C3:Q-3): the count word FFFFh with two nonzero records: "NONE" with no bar
// (the list's count 0); S "Only have one ." (a zeroed record); P, P "CAN'T POOL CARGO WITH
// ITSELF."; X: DEFAULT.CRG FF FF, cargo_load 0, every block freed.
UTEST(shipmenu, CN_1_negative_count)
{
    CASE_START(OPEN_CARGO);
    ASSERT_TRUE(hold_place("cn1", NULL, -1));
    CARGO r[2] = {cg_rec(1, "A", 5, 4000), cg_rec(2, "B", 5, 4000)};
    ASSERT_TRUE(hold_write(r, -1, 2));
    snap(1, 0);
    key(2, K_S);
    key(3, K_ENTER);
    key(4, K_P);
    key(5, K_P);
    key(6, K_ENTER);
    key(7, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    static const char *const want[2] = {"box: Only have one .",
                                        "box: CAN'T POOL CARGO WITH ITSELF."};
    EXPECT_TRUE(LOG_IS(want));
    static const uint8_t ffff[2] = {0xFF, 0xFF};
    EXPECT_TRUE(hold_bytes_are(ffff, 2));
    EXPECT_EQ(N(0), N(g_world.game.ship.cargo_load));
    ASSERT_TRUE(snaps[0].taken);
    static char none[] = "NONE";
    char *rows[1] = {none};
    ref_cg_list(rows, 0, 0, 0);
    EXPECT_TRUE(cg_list_equal(snaps[0].pic));
    EXPECT_FALSE(holds(snaps[0].pic, 0xB6, 0x25, 0x121, 0x2E, 0x14));
}

// [DR-1.0.1 #259] SPLIT's limit (GD:PD-82, AC-32; AD-25; CP_259 §4). A probe records the
// dispatcher's default id between two keys: -1 after SPLIT's reset, 3E9h (the list's, latched by a
// pass) after a press that ends without one.
static int16_t cl_probes[4];
static int cl_probe_n;

static void cl_probe(void)
{
    if (cl_probe_n < (int)COUNT(cl_probes)) {
        cl_probes[cl_probe_n] = g_gui_default_id;
    }
    cl_probe_n++;
}

static bool cl_snaps_equal(int a, int b)
{
    if (!snaps[a].taken || !snaps[b].taken) {
        fprintf(stderr, "snap %d or %d not taken\n", a, b);
        return false;
    }
    bool ok = memcmp(snaps[a].pic, snaps[b].pic, sizeof snaps[a].pic) == 0;
    if (!ok) {
        fprintf(stderr, "snaps %d and %d differ\n", a, b);
    }
    return ok;
}

// CL-1: 31,999 stamped lines, record 0 [q8 4000]: S (32,000 lines), S (refused): 32,000 records
// saved, record 0 [q4 2000] and record 31,999 a copy of it; the log empty; probes -1 then 3E9h;
// the screen unchanged by the second press; every block freed.
UTEST(shipmenu, CL_1_split_limit)
{
    CASE_START(OPEN_CARGO);
    big_stamp(31999);
    held[0].quantity = 8;
    held[0].amount = 4000;
    ASSERT_TRUE(hold_place("cl1", held, 31999));
    cl_probe_n = 0;
    key(1, K_S);
    call_at(2, cl_probe);
    snap(2, 0);
    key(3, K_S);
    call_at(4, cl_probe);
    snap(4, 1);
    key(5, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    EXPECT_TRUE(LOG_EMPTY());
    held[0].quantity = 4;
    held[0].amount = 2000;
    held[31999] = held[0];
    EXPECT_TRUE(hold_recs_are(32000, held, 32000));
    ASSERT_EQ(2, cl_probe_n);
    EXPECT_EQ(N(-1), N(cl_probes[0]));
    EXPECT_EQ(N(0x3E9), N(cl_probes[1]));
    EXPECT_TRUE(cl_snaps_equal(0, 1));
}

// CL-2: 32,767 stamped lines, record 0 [q8 4000], record 1 [q1 1000]: S at once, S on the one-piece
// line and S with POOL's mark pending each do nothing (no box, the mark kept, no reset); P on the
// same line then "CAN'T POOL CARGO WITH ITSELF."; X saves the 32,767 records byte for byte.
UTEST(shipmenu, CL_2_split_refused)
{
    CASE_START(OPEN_CARGO);
    big_stamp(32767);
    held[0].quantity = 8;
    held[0].amount = 4000;
    held[1].quantity = 1;
    held[1].amount = 1000;
    ASSERT_TRUE(hold_place("cl2", held, 32767));
    cl_probe_n = 0;
    snap(1, 0);
    key(2, K_S);
    call_at(3, cl_probe);
    snap(3, 1);
    arrow(4, K_DOWN);
    snap(5, 2);
    key(6, K_S);
    call_at(7, cl_probe);
    snap(7, 3);
    key(8, K_P);
    snap(9, 4);
    key(10, K_S);
    call_at(11, cl_probe);
    snap(11, 5);
    key(12, K_P);
    key(14, K_ENTER);
    key(16, K_X);
    run(go_cargo);
    EXPECT_RUN(0);
    static const char *const want[1] = {"box: CAN'T POOL CARGO WITH ITSELF."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_TRUE(hold_recs_are(32767, held, 32767));
    ASSERT_EQ(3, cl_probe_n);
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(N(0x3E9), N(cl_probes[i]));
    }
    EXPECT_TRUE(cl_snaps_equal(0, 1));
    EXPECT_TRUE(cl_snaps_equal(2, 3));
    EXPECT_TRUE(cl_snaps_equal(4, 5));
    ASSERT_TRUE(snaps[5].taken);
    memcpy(ref->bits, snaps[5].pic, sizeof snaps[5].pic); // the box as shown, the title redrawn
    ref_cg_title("SELECT CARGO TO POOL WITH");
    EXPECT_TRUE(cg_title_equal(snaps[5].pic));
}

// RP-8 (CP_248 §4; CP_239 F-2 at full width, GD:PD-76): 710 records ORE with WOOD 8000 at 705, then
// at 0: ESC, Enter: "2 Hull Points Repaired.", hull 8; 709 records saved without the WOOD one, the
// later ones moved down.
UTEST(shipmenu, RP_8_past_704)
{
    static CARGO hold[710];
    static int16_t ids[709];
    static uint16_t am[709];
    static const int at[2] = {705, 0};
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 710; i++) {
            hold[i] = i == at[k] ? WOOD((int16_t)(i + 1), 8000) : ORE((int16_t)(i + 1), 100);
        }
        for (int i = 0, j = 0; i < 710; i++) {
            if (i != at[k]) {
                ids[j] = (int16_t)(i + 1);
                am[j] = 100;
                j++;
            }
        }
        ASSERT_TRUE(box_start("rp8", hold, 710));
        key(1, K_ESC);
        key(2, K_ENTER);
        run(go_repair);
        EXPECT_RUN(0);
        RpWant w = {8, 114, 2, "2 Hull Points Repaired."};
        EXPECT_TRUE(rp_is(&w));
        EXPECT_TRUE(hold_is(ids, am, 709));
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

// TRC-1 (REQ-1.0.1 NFR-2; GD:Q-15): ship_menu with V, M, M, X, W, I, X, X, X: functions.tsv
// ship_menu, ship_specs_screen, ship_specs_draw_main (2 calls), ship_specs_draw_more,
// weapon_status_screen, weapon_info_show in first-call order, button_panel_redraw before
// draw_main (SJ_TRACE_FN first in each), ship_offsets_load after it; rand.tsv no draw row.
UTEST(shipmenu, TRC_1_trace)
{
    CASE_START(OPEN_SHIP);
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/trc1", SCRATCH);
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_remove_tree(root) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    key(1, K_V);
    key(2, K_M);
    key(3, K_M);
    key(4, K_X);
    key(5, K_W);
    key(6, K_I);
    key(7, K_X);
    key(8, K_X);
    key(9, K_X);
    run(go_menu);
    ASSERT_TRUE(trace_finish());
    EXPECT_RUN(-9);
    EXPECT_EQ(N(0), N(menu_ret));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[6] = {"ship_menu",
                                         "ship_specs_screen",
                                         "ship_specs_draw_main",
                                         "ship_specs_draw_more",
                                         "weapon_status_screen",
                                         "weapon_info_show"};
    long calls = 0;
    long rank[6] = {0};
    for (int i = 0; i < 6; i++) {
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank[i]));
        EXPECT_EQ(N(i == 2 ? 2 : 1), N(calls));
        if (i > 0) {
            EXPECT_LT(N(rank[i - 1]), N(rank[i]));
        }
    }
    long r_panel = 0;
    long r_offsets = 0;
    EXPECT_TRUE(trace_row(text, "button_panel_redraw", &calls, &r_panel));
    EXPECT_TRUE(trace_row(text, "ship_offsets_load", &calls, &r_offsets));
    EXPECT_LT(N(rank[1]), N(r_panel));
    EXPECT_LT(N(r_panel), N(rank[2]));
    EXPECT_LT(N(rank[2]), N(r_offsets));
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(strstr(text, "\tdraw\t") == NULL);
    host_free(text);
}

// [DR-1.0.1 #239] The four entries in turn on g_world.
static void go_trc2(void)
{
    ship_repair();
    (void)ship_cargo_space_free(&g_world);
    (void)ship_assets_value(&g_world);
    cargo_confiscate();
}

// [DR-1.0.1 #239] TRC-2 (REQ-1.0.1 NFR-2; GD:Q-15; CP_239 §4): a crafted CARGO.CRG of 200, [W
// 20000, ORE 4000]; ship_repair (ESC, Enter), ship_cargo_space_free, ship_assets_value,
// cargo_confiscate (Enter): functions.tsv holds the six once each but repair_material_match (3
// calls: the sum's two, the consumption's one), in first-call order with the C4 and C3 functions
// they call (SJ_TRACE_FN first in each); rand.tsv no draw row.
UTEST(shipmenu, TRC_2_trace)
{
    CARGO recs[2] = {WOOD(1, 20000), ORE(2, 4000)};
    ASSERT_TRUE(box_start("trc2", recs, 2));
    ASSERT_TRUE(inst_place("trc2", 200));
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/trc2/trace", SCRATCH);
    snprintf(dir, sizeof dir, "%s/run", root);
    ASSERT_TRUE(host_remove_tree(root) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    key(1, K_ESC);
    key(2, K_ENTER);
    key(3, K_ENTER);
    run(go_trc2);
    ASSERT_TRUE(trace_finish());
    EXPECT_RUN(0);
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[10] = {
        "ship_repair",           "cargo_file_load",         "repair_material_match",
        "gui_input_box",         "repair_material_consume", "cargo_file_save",
        "ship_cargo_space_free", "ship_assets_value",       "cargo_read",
        "cargo_confiscate"};
    long calls = 0;
    long rank[10] = {0};
    for (int i = 0; i < 10; i++) {
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank[i]));
        if (i == 2) {
            EXPECT_EQ(N(3), N(calls));
        } else if (i == 0 || i == 4 || i == 6 || i == 7 || i == 9) {
            EXPECT_EQ(N(1), N(calls));
        }
        if (i > 0) {
            EXPECT_LT(N(rank[i - 1]), N(rank[i]));
        }
    }
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(strstr(text, "\tdraw\t") == NULL);
    host_free(text);
}

// [DR-1.0.1 #248] TRC-3 (REQ-1.0.1 NFR-2; GD:Q-15; CP_248 §4): CG-1's run (X): functions.tsv holds
// cargo_status_screen, cargo_file_load and cargo_file_save once each, in first-call order
// (SJ_TRACE_FN first in cargo_status_screen); rand.tsv no draw row.
UTEST(shipmenu, TRC_3_trace)
{
    CASE_START(OPEN_CARGO);
    CARGO recs[3] = {cg_rec(1, "SALT  ", 3, 399), cg_rec(2, "B", 5, 3999), cg_rec(3, "C", 7, 4001)};
    ASSERT_TRUE(hold_place("trc3", recs, 3));
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/trc3/trace", SCRATCH);
    snprintf(dir, sizeof dir, "%s/run", root);
    ASSERT_TRUE(host_remove_tree(root) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    key(1, K_X);
    run(go_cargo);
    ASSERT_TRUE(trace_finish());
    EXPECT_RUN(0);
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[3] = {"cargo_status_screen", "cargo_file_load",
                                         "cargo_file_save"};
    long calls = 0;
    long rank[3] = {0};
    for (int i = 0; i < 3; i++) {
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank[i]));
        EXPECT_EQ(N(1), N(calls));
        if (i > 0) {
            EXPECT_LT(N(rank[i - 1]), N(rank[i]));
        }
    }
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(strstr(text, "\tdraw\t") == NULL);
    host_free(text);
}

#endif

#else

// ------------------------------------------------- suite shipmenu_exit: one process for each case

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

// X-24 and X-25's change, made by the observer 100 ms after the specifications' open has ended
// (specs_open_ended; the present after the first frame takes time, the loop's start count is read
// after it): image 7 freed and cleared (1) or replaced by a packed 200 x 100 header (2), and the
// tick count 15.
static int x_mode;
static bool x_done, x_seen;
static uint64_t x_seen_at;
static uint8_t x_header[16];

static void x_observer(uint64_t now, void *ctx)
{
    (void)ctx;
    if (x_mode == 0 || x_done) {
        return;
    }
    if (!x_seen) {
        x_seen = specs_open_ended();
        x_seen_at = now;
        return;
    }
    if (now < x_seen_at + 100000000ULL) {
        return;
    }
    x_done = true;
    mem_free_wrapper(g_sf3.enemy_ship_images[7], NULL);
    g_sf3.enemy_ship_images[7] = NULL;
    if (x_mode == 2) {
        memset(x_header, 0, sizeof x_header);
        x_header[0] = 7;   // packed size
        x_header[4] = 200; // width
        x_header[6] = 100; // height
        x_header[8] = 8;   // packed
        g_sf3.enemy_ship_images[7] = x_header;
    }
    g_world.dgroup.wild_tick_count = 15;
}

// The sandbox, or "SKIPPED:" and exit 0 without SJPORT_GAME_DIR.
static void sandbox_or_skip(void)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!sandbox_setup(x_observer)) {
        exit(98);
    }
}

// No installation: the engine and the screen.
static void plain_begin(void)
{
    if (!engine_start(NULL) || !screen_ready()) {
        exit(98);
    }
}

// ESC pushed before the call.
static void esc_pushed(void)
{
    HostInput make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
    if (!host_push_input(&make) || !host_push_input(&brk)) {
        exit(98);
    }
}

// A scratch installation SCRATCH/<leaf>: a synthetic OPSF.MSH (150 x 143, unpacked) and the
// empty <btn>; docking 1.
static void scratch_begin(const char *leaf, const char *btn)
{
    plain_begin();
    char root[PATH_LEN];
    char path[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    if (!host_remove_tree(root) || !host_make_dirs(root)) {
        exit(98);
    }
    static uint8_t opsf[9 + 150 * 143];
    memset(opsf, 0, sizeof opsf);
    opsf[4] = 150;
    opsf[6] = 143;
    for (int i = 0; i < 150 * 143; i++) {
        opsf[9 + i] = (uint8_t)(0x40 + i % 64);
    }
    snprintf(path, sizeof path, "%s/OPSF.MSH", root);
    if (!host_save_file(path, opsf, sizeof opsf)) {
        exit(98);
    }
    snprintf(path, sizeof path, "%s/%s", root, btn);
    if (!host_save_file(path, opsf, 0) || !content_set_installation(root)) {
        exit(98);
    }
    g_world.dgroup.docking = 1;
}

// X-1 (AD-17 (a)): no panel button at ship_menu's chaining.
UTEST(shipmenu_exit, X_1_no_panel)
{
    (void)utest_result;
    sandbox_or_skip();
    g_panel_last_button = NULL;
    mark("X-1");
    (void)ship_menu();
    fatal_returned();
}

// X-2 (AD-17 (a)): an empty SHOWSHP.BTN, one bare control: FATAL_PORT before its colour's write.
UTEST(shipmenu_exit, X_2_showshp_bare)
{
    (void)utest_result;
    scratch_begin("x2", "SHOWSHP.BTN");
    mark("X-2");
    ship_specs_screen(&g_world.game.ship, COLOR);
    fatal_returned();
}

// X-3 (AD-17 (a)): an empty SWLOOK.BTN.
UTEST(shipmenu_exit, X_3_swlook_bare)
{
    (void)utest_result;
    scratch_begin("x3", "SWLOOK.BTN");
    mark("X-3");
    weapon_status_screen(g_world.game.weapons, COLOR);
    fatal_returned();
}

// X-4 (AD-17 (a)): no panel button at the specifications' close (ESC).
UTEST(shipmenu_exit, X_4_specs_no_panel)
{
    (void)utest_result;
    sandbox_or_skip();
    g_panel_last_button = NULL;
    esc_pushed();
    mark("X-4");
    ship_specs_screen(&g_world.game.ship, COLOR);
    fatal_returned();
}

// X-5 (AD-17 (a)): no panel button at WEAPON STATUS's close (ESC).
UTEST(shipmenu_exit, X_5_status_no_panel)
{
    (void)utest_result;
    sandbox_or_skip();
    g_panel_last_button = NULL;
    esc_pushed();
    mark("X-5");
    weapon_status_screen(g_world.game.weapons, COLOR);
    fatal_returned();
}

// X-6 (AD-17 (a)): g_save_buffer NULL at the specifications' close (not docking, ESC).
UTEST(shipmenu_exit, X_6_no_save_buffer)
{
    (void)utest_result;
    sandbox_or_skip();
    g_save_buffer = NULL;
    esc_pushed();
    mark("X-6");
    ship_specs_screen(&g_world.game.ship, COLOR);
    fatal_returned();
}

// X-7 to X-17 (AD-17 (b), (c)): page 1 of SM changed by one field (bars on for X-7 to X-11).
static void x_main(const char *id, int which)
{
    plain_begin();
    SHIP *s = &g_world.game.ship;
    g_prefs.hp_bars = which <= 11 ? 1 : 0;
    switch (which) {
    case 7:
        s->crew = 3;
        s->crew_max = 0;
        break;
    case 8:
        s->hull_max = 0;
        break;
    case 9:
        g_party.crew_alive = 0;
        break;
    case 10:
        s->party = 0;
        s->crew_min = 0;
        s->crew_max = 1;
        break;
    case 11:
        s->tonnage = 0;
        break;
    case 12:
        s->picture = 12;
        break;
    case 13:
        s->air_quality = 4;
        break;
    case 14:
        s->helm = 14;
        break;
    case 15:
        s->ram_type = 5;
        break;
    case 16:
        s->landing = 4;
        break;
    default:
        memset(s->name, 'N', sizeof s->name);
        break;
    }
    mark(id);
    ship_specs_draw_main(BX, BY, s, COLOR);
    fatal_returned();
}

UTEST(shipmenu_exit, X_7_crew_max_0)
{
    (void)utest_result;
    x_main("X-7", 7);
}

UTEST(shipmenu_exit, X_8_hull_max_0)
{
    (void)utest_result;
    x_main("X-8", 8);
}

UTEST(shipmenu_exit, X_9_alive_0)
{
    (void)utest_result;
    x_main("X-9", 9);
}

UTEST(shipmenu_exit, X_10_no_party_crew_0_1)
{
    (void)utest_result;
    x_main("X-10", 10);
}

UTEST(shipmenu_exit, X_11_tonnage_0)
{
    (void)utest_result;
    x_main("X-11", 11);
}

UTEST(shipmenu_exit, X_12_picture_12)
{
    (void)utest_result;
    x_main("X-12", 12);
}

UTEST(shipmenu_exit, X_13_quality_4)
{
    (void)utest_result;
    x_main("X-13", 13);
}

UTEST(shipmenu_exit, X_14_helm_14)
{
    (void)utest_result;
    x_main("X-14", 14);
}

UTEST(shipmenu_exit, X_15_ram_5)
{
    (void)utest_result;
    x_main("X-15", 15);
}

UTEST(shipmenu_exit, X_16_landing_4)
{
    (void)utest_result;
    x_main("X-16", 16);
}

UTEST(shipmenu_exit, X_17_name_31)
{
    (void)utest_result;
    x_main("X-17", 17);
}

// X-18 (AD-17 (c)): our hull_material 6.
UTEST(shipmenu_exit, X_18_material_6)
{
    (void)utest_result;
    plain_begin();
    g_world.game.ship.hull_material = 6;
    mark("X-18");
    ship_specs_draw_more(BX, BY, &g_world.game.ship, COLOR);
    fatal_returned();
}

// X-19 (AD-17 (a)): weapons_items NULL with slot 1 filled.
UTEST(shipmenu_exit, X_19_no_weapons_items)
{
    (void)utest_result;
    plain_begin();
    g_world.game.ship.weapons_items = NULL;
    mark("X-19");
    ship_specs_draw_more(BX, BY, &g_world.game.ship, COLOR);
    fatal_returned();
}

// X-20 (AD-17 (c)): a weapon's name of 31 bytes without a NUL.
UTEST(shipmenu_exit, X_20_weapon_name_31)
{
    (void)utest_result;
    plain_begin();
    memset(g_world.game.weapons[1].name, 'N', sizeof g_world.game.weapons[1].name);
    mark("X-20");
    weapon_info_show(&g_world.game.weapons[1], COLOR);
    fatal_returned();
}

// X-21 (CP_238 F-9 (a)): picture 10 has no SHP files: error_exit(30Ch).
UTEST(shipmenu_exit, X_21_picture_10)
{
    (void)utest_result;
    sandbox_or_skip();
    g_world.game.ship.picture = 10;
    mark("X-21");
    ship_specs_screen(&g_world.game.ship, COLOR);
    fatal_returned();
}

// The allocation of the first row block in weapon_status_screen: after the panel's OPSF load (one
// block).
enum { X_ROW_ALLOC = 2 };

// X-22 (CP_238 F-6): the first row's block not allocated: error_exit(0D4h).
UTEST(shipmenu_exit, X_22_row_block)
{
    (void)utest_result;
    sandbox_or_skip();
    mem_test_fail_alloc(X_ROW_ALLOC);
    mark("X-22");
    weapon_status_screen(g_world.game.weapons, COLOR);
    fatal_returned();
}

// X-23 (CP_238 F-6): no weapon, NONE's block not allocated: error_exit(0E0h).
UTEST(shipmenu_exit, X_23_none_block)
{
    (void)utest_result;
    sandbox_or_skip();
    for (int i = 0; i < 10; i++) {
        g_world.game.weapons[i].id = 0;
    }
    mem_test_fail_alloc(X_ROW_ALLOC);
    mark("X-23");
    weapon_status_screen(g_world.game.weapons, COLOR);
    fatal_returned();
}

// X-24 (AD-17 (a)): image 7 freed and cleared at the open, count 15 (bearing 1's image 7).
UTEST(shipmenu_exit, X_24_image_null)
{
    (void)utest_result;
    sandbox_or_skip();
    x_mode = 1;
    mark("X-24");
    ship_specs_screen(&g_world.game.ship, COLOR);
    fatal_returned();
}

// X-25 (AD-17 (a)): image 7 a packed 200 x 100 header, over the 14,000-byte buffer.
UTEST(shipmenu_exit, X_25_image_oversized)
{
    (void)utest_result;
    sandbox_or_skip();
    x_mode = 2;
    mark("X-25");
    ship_specs_screen(&g_world.game.ship, COLOR);
    fatal_returned();
}

// [DR-1.0.1 #239] X-26 (CP_239 F-8 (a)): SM with weapons_items NULL, slot 1 filled; no places (an
// empty hold).
UTEST(shipmenu_exit, X_26_space_free_no_items)
{
    (void)utest_result;
    plain_begin();
    g_world.game.ship.weapons_items = NULL;
    mark("X-26");
    (void)ship_cargo_space_free(&g_world);
    fatal_returned();
}

// [DR-1.0.1 #239] X-27 (CP_239 F-8 (c)): no filled slot, helm 14: before the table's read.
UTEST(shipmenu_exit, X_27_helm_14)
{
    (void)utest_result;
    plain_begin();
    for (int i = 0; i < 10; i++) {
        g_world.game.ship.slots[i].item = 0;
    }
    g_world.game.ship.helm = 14;
    mark("X-27");
    (void)ship_assets_value(&g_world);
    fatal_returned();
}

// [DR-1.0.1 #248] [DR-1.0.1 #259] ---------------------------- X-28-X-38: cargo_status_screen

// X-36-X-38's keys (set-1 make codes), pushed by the observer 100 ms apart once CARGO STATUS is
// open (passthrough 7 with the chain's reset bounds (B4h, 25h): POOL lies left of the list); with
// the n-th allocation's failure armed at the first.
static const uint8_t *xc_keys;
static int xc_keys_n, xc_keys_at, xc_fail;

static void xc_observer(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!x_seen) {
        x_seen = kbd_set_passthrough(-1) == 7 && g_gui_bounds_x1 == 0xB4 && g_gui_bounds_y1 == 0x25;
        x_seen_at = now;
        return;
    }
    if (xc_keys_at >= xc_keys_n || now < x_seen_at + (uint64_t)(xc_keys_at + 1) * 100000000ULL) {
        return;
    }
    if (xc_keys_at == 0 && xc_fail > 0) {
        mem_test_fail_alloc(xc_fail);
    }
    HostInput make = {HOST_KEY, xc_keys[xc_keys_at], false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, xc_keys[xc_keys_at], false, false, 0, 0, 0, 0};
    if (!host_push_input(&make) || !host_push_input(&brk)) {
        exit(98);
    }
    xc_keys_at++;
}

// The sandbox with xc_observer and the current game SCRATCH/<leaf> holding n records (none for
// -1), or "SKIPPED:" and exit 0 without SJPORT_GAME_DIR.
static void xc_begin(const char *leaf, const CARGO *recs, int n)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!sandbox_setup(xc_observer) || !hold_place(leaf, recs, n)) {
        exit(98);
    }
}

// The keys to push and the allocation to fail.
static void xc_keys_set(const uint8_t *keys, int n, int fail)
{
    xc_keys = keys;
    xc_keys_n = n;
    xc_fail = fail;
}

// One plain record of q and a.
static CARGO xc_one(uint16_t q, uint16_t a) { return cg_rec(1, "X", q, a); }

// The allocations of CARGO STATUS's open before its pointers: the panel's OPSF and the hold.
enum { XC_POINTERS = 3, XC_ROW = 4 };
static const uint8_t XC_S[1] = {0x1F};
static const uint8_t XC_DROP[2] = {0x20, 0x1C};

// X-28 (AD-17 (a)): an empty LOOKCRG.BTN, one bare control: FATAL_PORT before its colour's write.
UTEST(shipmenu_exit, X_28_lookcrg_bare)
{
    (void)utest_result;
    scratch_begin("x28", "LOOKCRG.BTN");
    CARGO one[1] = {xc_one(1, 100)};
    if (!hold_place("x28h", one, 1)) {
        exit(98);
    }
    mark("X-28");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// X-29 (AD-17 (a)): no panel button at "NO CARGO." (no hold; ESC closes the box).
UTEST(shipmenu_exit, X_29_no_cargo_no_panel)
{
    (void)utest_result;
    xc_begin("x29", NULL, -1);
    g_panel_last_button = NULL;
    esc_pushed();
    mark("X-29");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// X-30 (AD-17 (a)): no panel button at the close (ESC).
UTEST(shipmenu_exit, X_30_close_no_panel)
{
    (void)utest_result;
    CARGO one[1] = {xc_one(1, 100)};
    xc_begin("x30", one, 1);
    g_panel_last_button = NULL;
    esc_pushed();
    mark("X-30");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// X-31 (AD-17 (c)): a name of 31 bytes without a NUL.
UTEST(shipmenu_exit, X_31_name_31)
{
    (void)utest_result;
    CARGO one[1] = {xc_one(1, 100)};
    memset(one[0].name, 'N', sizeof one[0].name);
    xc_begin("x31", one, 1);
    mark("X-31");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// X-32 (AD-17 (c)): a row of 32 characters: a font of 3 px, a name of 19 (57 px), 65,535 ("16.3
// TONS").
UTEST(shipmenu_exit, X_32_row_32)
{
    (void)utest_result;
    CARGO one[1] = {xc_one(1, 65535)};
    memset(one[0].name, 0, sizeof one[0].name);
    memcpy(one[0].name, "ABCDEFGHIJKLMNOPQRS", 19);
    xc_begin("x32", one, 1);
    FONT *three = font_make(6, 3);
    g_font = three;
    g_font_tiny = three;
    g_font_normal = three;
    g_font_large = three;
    mark("X-32");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// X-33 (AD-17 (a)): a filled slot (1) without weapons_items at the CARGO line.
UTEST(shipmenu_exit, X_33_no_weapons_items)
{
    (void)utest_result;
    CARGO one[1] = {xc_one(1, 100)};
    xc_begin("x33", one, 1);
    g_world.game.ship.weapons_items = NULL;
    mark("X-33");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// X-34 (CP_248 F-1): the row pointers not allocated: error_exit(1F4h).
UTEST(shipmenu_exit, X_34_pointers_block)
{
    (void)utest_result;
    CARGO one[1] = {xc_one(1, 100)};
    xc_begin("x34", one, 1);
    mem_test_fail_alloc(XC_POINTERS);
    mark("X-34");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// X-35 (CP_248 F-1): the first row's block not allocated: error_exit(1FBh).
UTEST(shipmenu_exit, X_35_row_block)
{
    (void)utest_result;
    CARGO one[1] = {xc_one(1, 100)};
    xc_begin("x35", one, 1);
    mem_test_fail_alloc(XC_ROW);
    mark("X-35");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// X-36 (CP_248 F-5): SPLIT's block not allocated: error_exit(2F0h).
UTEST(shipmenu_exit, X_36_split_block)
{
    (void)utest_result;
    CARGO one[1] = {xc_one(2, 1000)};
    xc_begin("x36", one, 1);
    xc_keys_set(XC_S, 1, 1);
    mark("X-36");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// X-37 (AD-17 (a)): SPLIT's row block not allocated, unchecked in the original.
UTEST(shipmenu_exit, X_37_split_row_block)
{
    (void)utest_result;
    CARGO one[1] = {xc_one(2, 1000)};
    xc_begin("x37", one, 1);
    xc_keys_set(XC_S, 1, 2);
    mark("X-37");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// X-38 (CP_248 F-12): the count word FFFFh, D, OK: the removal with a negative count.
UTEST(shipmenu_exit, X_38_drop_negative)
{
    (void)utest_result;
    CARGO two[2] = {xc_one(5, 4000), xc_one(5, 4000)};
    xc_begin("x38", NULL, -1);
    if (!hold_write(two, -1, 2)) {
        exit(98);
    }
    xc_keys_set(XC_DROP, 2, 0);
    mark("X-38");
    cargo_status_screen(COLOR);
    fatal_returned();
}

// [DR-1.0.1 #259] X-39 left with SPLIT's copy guard (GD:PD-82, AD-25: SPLIT stops at 32,000).

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_shipmenu: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
