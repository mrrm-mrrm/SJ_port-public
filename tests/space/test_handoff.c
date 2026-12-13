// [DR-1.0.1 #339] space.handoff (TA-1.0.1.11 §4.2, §4.3, §8, AD-3 to AD-7; GD-1.0.1 PD-1, PD-4,
// PD-6, PD-7, PD-95, RL-4, RL-22, AC-8, AC-15, AC-18, AC-21, AC-22; coding plan CP_339 §4): the
// hand-off to OTC at board_enemy_ship's end (E2: SJ_decomp src/sf3/CODE_0BC5.c 2892-2900) and the
// return through apply_start_mode's branch for modes 2 and 4-9 (E3: linear 1E91F-1E9F9), with
// load_game's snapshot case (docs/exe-flow.md "E2: ...", "E3: ...", "What the port does instead";
// docs/formats/GSF.md "Saving and loading", "Quirks").
//
// Every case starts from every module's program image, in virtual time on a fixed clock, with the
// identity font (advance 4) for every font, a 320 x 200 target current, g_save_buffer,
// crafted icons and frame-strip images and the crafted panel (space.ends' buttons_set), each a
// mem_alloc block where E2's teardown frees it ([DR-1.0.1 #355]); the hand-off store's CAPLOG.TMP,
// TEMP.GSF and BOARD.CRW entries removed ([maintenance #389] no hook). The subscriber logs
// "line XX: <text>" with the hex colour of each line and keeps the first EV_LOG_APPEND's text (the
// date of an entry begun). The time observer notes the requester (kbd_set_passthrough(-1) == 7) and
// answers ESC a step later, and, when asked, logs each status box's coming and going with whether
// the TEMP.GSF entry is present, copying the screen at the first coming (space.disk's BX-2).
//
// E2's current game (e2_game, in SCRATCH/<case>/current): DEFAULT.CRW of count 0; OPCREW.CRW of
// count 0, or of count 1 with one patterned record (hp_max 20, hp 15) and enemy_crew_hp[0] 3;
// DEFAULT.CRG of count 1 with a patterned record; DEFAULT.PIM 160 and CREW.PIM 16 patterned items
// (sailor_count 1); the six PORT<n>.ROL patterned; CAPLOG.LOG sixteen 'L'. The World: combat_state
// 2, ship type 3, enemy type 99, flags 81h, enemy_tactic 3, the enemy's speed 7, travel_song 2, no
// enemy present, not docking, picture 0, no story; the officers' crew_hp 4 for the first, 30 for
// the others (party hp 10-19). E2 is board_enemy_ship in a landing (tests/deck/test_cleanup.c's
// run_landed), whose request is read through proc_next.
//
// The OTC step stands for OTC's run between E2 and E3: every module at its image again (the
// hand-off store's named entries outlive it), the same places, BOARD.CRW put in the store, OTC's
// files written over the current game (DEFAULT.CRW of count 1, DEFAULT.PIM and CREW.PIM with other
// patterns, OPCREW.CRW of count 0 with a stale record after it), the files the snapshot restores
// written with junk (DEFAULT.CRG, the six ROL, CAPLOG.LOG: the test's own addition, so that the
// restore shows), the World and the party all A5h through their codecs. E3 is apply_start_mode
// ([maintenance #389] no hook). The (S) rows need the sandbox (SJPORT_GAME_DIR, read at run time:
// its OPSF, RADAR, the buttons and SHP0S0-8; skipped without it), on which the OTC step loads the
// real panel with sysmenu_load and chains it to the travel buttons.
//
// Expected values are the fixture's bytes, the row's literals and the snapshot's own bytes as
// persist_save_read gives them back; nothing expected is computed by src/.
//
// [DR-1.0.1 #340] board_result_apply is ported (CP_340 D-6): E3 runs it for modes 2 and 4-9, so
// the hook sees no stub for modes 2 and 5-9. [DR-1.0.1 #342] Mode 4 runs the real loot_enemy_ship
// (CP_342 D-8): E3 gives it a mem_alloc'd 22,000-byte save_op_buffer (SF3's screen set-up's
// stand-in), the observer answers its confirm box (the buttons' bounds 7Fh, 64h) with ESC a step
// after the first sight and keeps that box's g_sprintf_buf. [DR-1.0.1 #343] The loot's other three
// are ported (CP_343 D-9): the hook sees no stub in mode 4; the observer keeps every ask's text,
// answers each list screen (bounds B6h, 25h with passthrough 7) with ESC and each message box
// (bounds 90h, 64h) with Enter a step after its first sight, and counts both; the requester is the
// passthrough 7 seen before any ask. E2's World adds its inputs
// (crew_hp[10..12] 70-72, the ship helm 9 with a party, crew_min 2, maneuver_base 2, no slot,
// speed_penalty 1, no position filled). The OTC step's DEFAULT.CRW is of count 3: r0 alive (hp 6,
// hp_max 0), r1 downed, r2 alive (hp 3, hp_max 9), ids 101-103; BOARD.CRW holds 10 officers
// (patterns, hp 0 for the first, 3 + i for the others), then r0's and r2's sailors (hp 4 and 2);
// OPCREW.CRW is purged to count 1 at hp 5 (HO-15: count 0) with a stale record after it;
// difficulty 1. The expected records are the test's own byte patching at CHR.md's offsets
// (space.board's).
//
// Built a second time with SPACE_HANDOFF_EXITS as test_space_handoff_exits with its own scratch
// folder, whose handoff_exit cases end the process; CTest runs each through
// tests/app/expect_exit.cmake. Each case writes its marker "<ID> ok" to stderr before its fatal
// call, and "returned" and exit 99 after it. HX-1 and HX-2 are space.ends' X-7 and space.start's
// X-2 moved here (CP_339 D-7). main refuses to run without SDL's dummy video driver, which keeps
// every fatal's box on stderr.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook, its stub log and the checks that read it go; the event
// log stays. The paragraphs above that name the hook or a stub describe the file before #389.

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
#include "persist/persist.h"
#include "persist/persist_test.h"

#include <setjmp.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum {
    W = 320,
    H = 200,
    SCREEN = W * H,
    SEED = 0x2468ACE1,
    SHIP_TYPE = 3,
    ENEMY_TYPE = 99,
    // The formats' record sizes (GSF.md's .SFI parts).
    REC = 0x20C,
    CRG_REC = 0x5D,
    ITEM_BYTES = 0x88,
    PIM_BYTES = 160 * ITEM_BYTES,
    CREW_PIM_BYTES = 16 * ITEM_BYTES,
    ROL_BYTES = 0x2A,
    LOG_L = 16,
    SAVE_BYTES = 24000,
    ICON_RAW = 9 + 4,
    RAW_STRIP = 9 + 6,
    // [DR-1.0.1 #355] The fixture's blocks E2's teardown frees besides g_save_buffer: the two
    // icons, the five strip images, the three gadgets and their records.
    FIXTURE_FREED = 13,
    // The fixture's patterns: E2's files, then OTC's.
    P_CRG = 1,
    P_PIM = 2,
    P_CREW_PIM = 3,
    P_OPCREW = 4,
    P_ROL = 10,
    P_OTC_CRW = 20,
    P_OTC_PIM = 21,
    P_OTC_CREW_PIM = 22,
    P_OTC_PURGED = 23,
    P_BOARD = 24,
    // [DR-1.0.1 #340] The OTC step's sailors in BOARD.CRW, and CHR.md's offsets board_member_merge
    // keeps (CP_340 D-6).
    P_BOARD_SAILOR = 40,
    OFF_HP = 0x08,
    OFF_HP_MAX = 0x0A,
    OFF_ITEM_IDS = 0x62,
    OFF_THAC0 = 0x82,
    OFF_AC = 0x171,
    OFF_SAVE = 0x17B,
    OFF_SPELL_LOCK = 0x188,
    OFF_AI = 0x205
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};
static const char *const rols[6] = {"PORT10.ROL", "PORT20.ROL", "PORT21.ROL",
                                    "PORT30.ROL", "PORT60.ROL", "PORT70.ROL"};

// ------------------------------------------------------------------------------ the logs

enum { LOG_MAX = 32, LOG_NAME = 200 };

static char ev_log[LOG_MAX][LOG_NAME];
static size_t ev_n;
static char first_append[LOG_NAME];
static bool append_seen;

static void log_add(char (*log)[LOG_NAME], size_t *n, const char *text)
{
    if (*n < LOG_MAX) {
        snprintf(log[*n], LOG_NAME, "%s", text);
    }
    (*n)++;
}

// The subscriber: each line with its colour (hex); the first appended text kept.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_LOG_APPEND && !append_seen && ev->text != NULL) {
        snprintf(first_append, sizeof first_append, "%s", ev->text);
        append_seen = true;
    } else if (ev->kind == EV_TEXT_LINE && ev->text != NULL) {
        snprintf(line, sizeof line, "line %02X: %s", (unsigned)(g_gfx_color & 0xFF), ev->text);
        log_add(ev_log, &ev_n, line);
    }
}

// ------------------------------------------------------------------------- the time observer

static DRAWBUF *tgt;
static bool req_opened, req_esc_done;
static uint64_t req_open_at;

typedef struct BoxSeen {
    bool up;
    bool entry;
} BoxSeen;

static bool bx_on, bx_last_up;
static int bx_n;
static BoxSeen bx_log[8];
static uint8_t bx_up_px[SCREEN];

// [DR-1.0.1 #342] The loot's confirm boxes (CP_342 D-8): one up, when it came, how many came, the
// first one's g_sprintf_buf.
static bool ask_up;
static uint64_t ask_at;
static int ask_n;
static char ask_text[LOG_NAME];
// [DR-1.0.1 #351] The enemy's speed at the first ask's first sight.
static int16_t ask_speed;
// [DR-1.0.1 #343] Every ask's g_sprintf_buf; the list screens and the message boxes: one up, when
// it came, how many came (CP_343 D-9).
static char ask_log[LOG_MAX][LOG_NAME];

typedef struct Screen {
    bool up;
    uint64_t at;
    int n;
} Screen;

static Screen list_s, msg_s;

// [DR-1.0.1 #343] A screen at its first sight noted and counted; a step later, key's make and break
// pushed and the bounds cleared.
static void answer(Screen *s, bool sighted, uint64_t now, uint8_t key)
{
    if (!s->up && sighted) {
        s->up = true;
        s->at = now;
        s->n++;
    }
    if (s->up && now >= s->at + 100000000ULL) {
        HostInput make = {HOST_KEY, key, false, true, 0, 0, 0, 0};
        HostInput brk = {HOST_KEY, key, false, false, 0, 0, 0, 0};
        (void)host_push_input(&make);
        (void)host_push_input(&brk);
        s->up = false;
        g_gui_bounds_x1 = 0;
    }
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    // [DR-1.0.1 #343] The loot's lists set passthrough 7 too, always after its TAKE ask: the
    // requester is the one before any ask (CP_343 D-9).
    if (!req_opened && ask_n == 0 && kbd_set_passthrough(-1) == 7) {
        req_opened = true;
        req_open_at = now;
    }
    if (req_opened && !req_esc_done && now >= req_open_at + 100000000ULL) {
        HostInput make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
        HostInput brk = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
        req_esc_done = host_push_input(&make) && host_push_input(&brk);
    }
    // [DR-1.0.1 #342] A confirm box's buttons reset the bounds to (7Fh, 64h), which outlive it: ESC
    // a step after its first sight, the bounds cleared there (CP_342 D-8).
    if (!ask_up && g_gui_bounds_x1 == 0x7F && g_gui_bounds_y1 == 0x64) {
        ask_up = true;
        ask_at = now;
        if (ask_n == 0) {
            snprintf(ask_text, sizeof ask_text, "%s", g_sprintf_buf);
            ask_speed = g_world.dgroup.enemy_obj.speed; // [DR-1.0.1 #351]
            (void)ask_speed;                            // the exits build reads it nowhere else
        }
        if (ask_n < LOG_MAX) { // [DR-1.0.1 #343]
            snprintf(ask_log[ask_n], LOG_NAME, "%s", g_sprintf_buf);
        }
        ask_n++;
    }
    if (ask_up && now >= ask_at + 100000000ULL) {
        HostInput make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
        HostInput brk = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
        (void)host_push_input(&make);
        (void)host_push_input(&brk);
        ask_up = false;
        g_gui_bounds_x1 = 0;
    }
    // [DR-1.0.1 #343] A loot list (the bounds B6h, 25h with passthrough 7): ESC a step after its
    // first sight; a message box (90h, 64h): Enter a step after. Each clears the bounds (CP_343
    // D-9).
    answer(&list_s,
           g_gui_bounds_x1 == 0xB6 && g_gui_bounds_y1 == 0x25 && kbd_set_passthrough(-1) == 7, now,
           0x01);
    answer(&msg_s, g_gui_bounds_x1 == 0x90 && g_gui_bounds_y1 == 0x64, now, 0x1C);
    bool up = g_gui_status_layer != NULL;
    if (!bx_on || up == bx_last_up) {
        return;
    }
    bx_last_up = up;
    if (bx_n < (int)COUNT(bx_log)) {
        bx_log[bx_n].up = up;
        bx_log[bx_n].entry = files_access("temp.gsf", 0) == 0;
        if (up && bx_n == 0 && tgt != NULL) {
            memcpy(bx_up_px, tgt->bits, SCREEN);
        }
    }
    bx_n++;
}

// ------------------------------------------------------------------------------ the start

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

// [DR-1.0.1 #355] A block the code under test may free; modules_reset frees what a case leaves.
static void *block_make(uint32_t size)
{
    void *block = mem_alloc("handoff fixture", size);
    if (block == NULL) {
        exit(98);
    }
    return block;
}

// A raw w x 1 or 2 x 2 image of colour c (MSH.md's header, then the pixels).
static uint8_t *raw_make(uint8_t *img, int w, int h, uint8_t c)
{
    memset(img, 0, 9);
    img[4] = (uint8_t)w;
    img[6] = (uint8_t)h;
    memset(img + 9, c, (size_t)w * (size_t)h);
    return img;
}

// The crafted panel (space.ends' buttons_set): the panel's last button, chained to the combat
// buttons, the travel buttons beside it. [DR-1.0.1 #355] The screen's, combat and travel buttons
// are blocks, which sysmenu_free frees; b_panel is static and heads no freed chain, as HO-2's probe
// reads it after sysmenu_free.
static GADGET b_panel;
static GUI_BUTTON b_panel_rec;

static void button_make(GADGET *g, GUI_BUTTON *rec, int16_t id, int16_t x, int16_t group)
{
    memset(g, 0, sizeof *g);
    memset(rec, 0, sizeof *rec);
    g->id = id;
    g->type = 1;
    g->x = x;
    g->y = 150;
    g->w = 20;
    g->h = 16;
    g->flags = 0x80;
    g->state = 0x01;
    g->data = rec;
    rec->group = group;
}

// [DR-1.0.1 #355] A button and its record, both blocks.
static GADGET *button_block(int16_t id, int16_t x, int16_t group)
{
    GADGET *g = block_make(sizeof(GADGET));
    button_make(g, block_make(sizeof(GUI_BUTTON)), id, x, group);
    return g;
}

static void buttons_set(void)
{
    // [DR-1.0.1 #355]
    button_make(&b_panel, &b_panel_rec, 0x30, 200, 0x63);
    g_screen_buttons = button_block(0x30, 200, 0x63);
    g_sf3.combat_buttons = button_block(0x40, 230, 0x62);
    g_sf3.nspace_buttons = button_block(0x41, 260, 0x64);
    g_panel_last_button = &b_panel;
    b_panel.next = g_sf3.combat_buttons;
}

// The crafted panel chained to the travel buttons, as outside a fight: apply_start_mode's panel
// part redraws nothing, so its E3 cases need no installation. [DR-1.0.1 #355]
static void panel_travel(void) { b_panel.next = g_sf3.nspace_buttons; }

// The party: the captain "KARA", officers ids 1-10 with hp 10-19, crew_alive 30, one sailor.
static void party_base(PARTY *p)
{
    memcpy(p->crew[0].name, "KARA", 5);
    for (int i = 0; i < 10; i++) {
        p->crew[i].id = (int16_t)(i + 1);
        p->crew[i].hp = (int16_t)(10 + i);
    }
    p->crew_alive = 30;
    p->sailor_count = 1;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// Every module at its image, virtual time at 0 with the observer, the log empty; the hand-off
// store's named entries kept. [maintenance #389]
static void modules_reset(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    draw_reset();
    draw_test_fail_alloc(0);
    files_reset();
    files_set_places(NULL);
    mem_reset();
    mem_test_fail_alloc(0);
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    shutdown_init();
    persist_test_fail_at(0, 0);
    memset(ev_log, 0, sizeof ev_log);
    ev_n = 0;
    append_seen = false;
    req_opened = false;
    req_esc_done = false;
    // [DR-1.0.1 #342] The confirm boxes' watch (CP_342 D-8).
    ask_up = false;
    ask_at = 0;
    ask_n = 0;
    ask_text[0] = '\0';
    ask_speed = -1; // [DR-1.0.1 #351]
    // [DR-1.0.1 #343] The lists' and message boxes' watch (CP_343 D-9).
    memset(ask_log, 0, sizeof ask_log);
    memset(&list_s, 0, sizeof list_s);
    memset(&msg_s, 0, sizeof msg_s);
    bx_on = false;
    bx_last_up = false;
    bx_n = 0;
    tgt = NULL;
}

// The installation the sandbox's, lib_init(3) and shutdown_init (space.start's setup_in).
static bool sandbox_set(void)
{
    const char *dir = game_dir();
    if (dir == NULL || !content_set_installation(dir)) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    return true;
}

// The fonts, the target, the colours, g_save_buffer, the icons, the strip's images; the crafted
// panel unless real. [DR-1.0.1 #355] g_save_buffer and the images are blocks, which
// wildspace_screen_shutdown frees.
static void screen_set(bool crafted_panel)
{
    if (f_one == NULL) {
        f_one = font_make(6, 4);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    drawbuf_select(tgt);
    gui_set_colors(0xB0, 0xB5, 0xBA);
    g_mouse_present = 0;
    g_save_buffer = block_make(SAVE_BYTES);
    memset(g_save_buffer, 0xEE, SAVE_BYTES);
    g_sf3.icon_own_ship[0] = raw_make(block_make(ICON_RAW), 2, 2, 0x5C);
    g_sf3.icon_enemy_ship[0] = raw_make(block_make(ICON_RAW), 2, 2, 0x5D);
    for (int i = 0; i < 5; i++) {
        g_sf3.view_frame_images[i] = raw_make(block_make(RAW_STRIP), 2 + i, 1, (uint8_t)(0x27 + i));
    }
    if (crafted_panel) {
        buttons_set();
    }
}

// A case from nothing: the modules, the store's entries gone, the sandbox when asked, the screen
// with the crafted panel, the subscriber, the seed, the party.
static bool begin_in(bool sandbox)
{
    static bool subscribed;
    modules_reset();
    (void)files_unlink("caplog.tmp");
    (void)files_unlink("temp.gsf");
    (void)files_unlink("board.crw");
    if (sandbox && !sandbox_set()) {
        return false;
    }
    screen_set(true);
    if (!subscribed) {
        events_subscribe(on_event, NULL);
        subscribed = true;
    }
    g_rand.seed = SEED;
    party_base(&g_party);
    return true;
}

// ------------------------------------------------------------------------------ the files

static char root[PATH_LEN];
static char cur[PATH_LEN];
static char sav[PATH_LEN];

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

// SCRATCH/<leaf>/current and save fresh, the places set.
static bool places(const char *leaf)
{
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(cur, sizeof cur, "%s/current", root);
    snprintf(sav, sizeof sav, "%s/save", root);
    if (!host_remove_tree(root) || !host_make_dirs(cur) || !host_make_dirs(sav)) {
        return false;
    }
    FilesPlaces p = {sav, cur};
    files_set_places(&p);
    return true;
}

// Pattern p's byte i.
static uint8_t pat(int p, size_t i)
{
    return (uint8_t)((p * 53 + (int)(i * 7) + (int)(i >> 8) * 13 + 1) & 0xFF);
}

static uint8_t fbuf[2 + PIM_BYTES];

// head's hn bytes, then n bytes of pattern p, into fbuf; their count.
static size_t fill(const uint8_t *head, size_t hn, int p, size_t n)
{
    if (hn > 0) {
        memcpy(fbuf, head, hn);
    }
    for (size_t i = 0; i < n; i++) {
        fbuf[hn + i] = pat(p, i);
    }
    return hn + n;
}

static const uint8_t count0[2] = {0, 0};
static const uint8_t count1[2] = {1, 0};

static bool put_fill(const char *rel, const uint8_t *head, size_t hn, int p, size_t n)
{
    return put(cur, rel, fbuf, fill(head, hn, p, n));
}

static bool put_text(const char *rel, char c, size_t n)
{
    memset(fbuf, c, n);
    return put(cur, rel, fbuf, n);
}

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

// E2's current game and World (the head comment); opcrew_one: OPCREW.CRW of count 1.
static bool e2_game(const char *leaf, bool opcrew_one)
{
    bool ok = places(leaf) && put(cur, "DEFAULT.CRW", count0, 2) &&
              put_fill("DEFAULT.CRG", count1, 2, P_CRG, CRG_REC) &&
              put_fill("DEFAULT.PIM", NULL, 0, P_PIM, PIM_BYTES) &&
              put_fill("CREW.PIM", NULL, 0, P_CREW_PIM, CREW_PIM_BYTES) &&
              put_text("CAPLOG.LOG", 'L', LOG_L);
    for (int i = 0; ok && i < 6; i++) {
        ok = put_fill(rols[i], NULL, 0, P_ROL + i, ROL_BYTES);
    }
    if (opcrew_one) {
        size_t n = fill(count1, 2, P_OPCREW, REC);
        put16(fbuf + 2 + 0x0A, 20);
        put16(fbuf + 2 + 0x08, 15);
        ok = ok && put(cur, "OPCREW.CRW", fbuf, n);
        g_world.enemy_crew_hp[0] = 3;
    } else {
        ok = ok && put(cur, "OPCREW.CRW", count0, 2);
    }
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    d->combat_state = 2;
    d->enemy_present = 0;
    d->docking = 0;
    d->story_stage = 0;
    d->story_arg = 0;
    d->story_trigger = 0;
    d->enemy_obj.speed = 7;
    d->travel_song = 2;
    g->ship.type = SHIP_TYPE;
    g->enemy.type = ENEMY_TYPE;
    g->enemy.picture = 0;
    g->flags = 0x81;
    g->enemy_tactic = 3;
    g->log_depth = 0;
    for (int i = 0; i < 10; i++) {
        g->crew_hp[i] = (int16_t)(i == 0 ? 4 : 30);
    }
    // [DR-1.0.1 #340] board_result_apply's inputs in the snapshot (CP_340 D-6).
    for (int k = 0; k < 3; k++) {
        g->crew_hp[10 + k] = (int16_t)(70 + k);
    }
    memset(g->ship.slots, 0, sizeof g->ship.slots);
    memset(g->weapon_timers, 0, sizeof g->weapon_timers);
    g->ship.helm = 9;
    g->ship.party = 0x00010002u;
    g->ship.unknown_196 = 0;
    g->ship.crew_min = 2;
    g->ship.maneuver_base = 2;
    g->speed_penalty = 1;
    g->maneuver_penalty = 0;
    memset(g_party.crew_positions, 0, sizeof g_party.crew_positions);
    return ok;
}

#ifdef SPACE_HANDOFF_EXITS

// ---------------------------------------------------- suite handoff_exit: one process for each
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

// HX-1 (TA-1.0.1.11 AD-4; GD-1.0.1 RL-22): E2 whose snapshot is not written, no landing:
// error_exit(4Dh) (space.ends' X-7 moved: CP_339 D-7).
UTEST(handoff_exit, HX_1_snapshot_fails)
{
    (void)utest_result;
    if (!begin_in(false) || !e2_game("hx1", false)) {
        exit(97);
    }
    persist_test_fail_at(1, 1);
    mark("HX-1");
    board_enemy_ship();
    fatal_returned();
}

// HX-2 (TA-1.0.1.11 AD-4; GD-1.0.1 RL-4): mode 2 with the panel set and no snapshot: FATAL_PORT
// "apply_start_mode" (space.start's X-2 moved: CP_339 D-7).
UTEST(handoff_exit, HX_2_no_snapshot)
{
    (void)utest_result;
    if (!begin_in(false) || !places("hx2")) {
        exit(97);
    }
    panel_travel();
    g_sf3.start_mode = 2;
    mark("HX-2");
    apply_start_mode();
    fatal_returned();
}

#else

// ------------------------------------------------------------------------------ the checks

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's installation");   \
        }                                                                                          \
    } while (0)

// The log exactly want's n entries (the whole log on stderr if not).
static bool log_is(char (*log)[LOG_NAME], size_t log_n, const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log[i], want[i]) == 0;
    }
    if (!ok) {
        fprintf(stderr, "log (%zu), want %zu:\n", log_n, n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %s\n", log[i]);
        }
    }
    return ok;
}

// [DR-1.0.1 #343] STUBS_ARE went with mode 4's last stubs (CP_343 D-9).

// fn in a landing (test_cleanup.c's run_landed): true when it ended there.
static bool run_landed(void (*fn)(void))
{
    jmp_buf landing;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        proc_begin_dispatch(NULL);
        return true;
    }
    fn();
    proc_begin_dispatch(NULL);
    return false;
}

// The landing's request MODULE_OTC with our type 3, the enemy's 99 and refusal, nothing else set,
// no fatal (TA-1.0.1.11 §4.2).
static bool otc_request_is(uint8_t refusal)
{
    const ModuleRequest *next = proc_next();
    bool ok = next != NULL && next->module == MODULE_OTC && next->otc_our_type == SHIP_TYPE &&
              next->otc_enemy_type == ENEMY_TYPE && next->otc_refusal == refusal &&
              next->sf3_start_mode == 0 && next->exit_code == 0 && proc_last_fatal() == NULL;
    if (!ok) {
        fprintf(stderr, "the landing's request is not MODULE_OTC {3, 99, %u}\n", (unsigned)refusal);
    }
    return ok;
}

// The landing's fatal kind, code and what (NULL: none).
static bool fatal_is(FatalKind kind, unsigned code, const char *what)
{
    const ProcFatal *f = proc_last_fatal();
    bool ok = f != NULL && f->kind == kind && f->code == code &&
              (what == NULL || strcmp(f->what, what) == 0);
    if (!ok) {
        fprintf(stderr, "the fatal is not {%d, %X, %s}\n", (int)kind, code,
                what != NULL ? what : "");
    }
    return ok;
}

static bool entry_present(void) { return files_access("temp.gsf", 0) == 0; }

// dir/rel's bytes (host's block, NULL when absent), *n their count.
static uint8_t *load(const char *dir, const char *rel, size_t *n)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    *n = 0;
    return host_load_file(path, n);
}

// The current game's rel against want's n bytes.
static bool bytes_are(const char *rel, const uint8_t *want, size_t n)
{
    size_t got_n = 0;
    uint8_t *got = load(cur, rel, &got_n);
    bool ok = got != NULL && got_n == n && memcmp(got, want, n) == 0;
    if (!ok) {
        size_t at = 0;
        while (got != NULL && at < n && at < got_n && got[at] == want[at]) {
            at++;
        }
        fprintf(stderr, "%s: %zu bytes, want %zu; first difference at %zu\n", rel, got_n, n, at);
    }
    host_free(got);
    return ok;
}

// The current game's rel as head's hn bytes, then n bytes of pattern p.
static bool fill_is(const char *rel, const uint8_t *head, size_t hn, int p, size_t n)
{
    size_t total = fill(head, hn, p, n);
    return bytes_are(rel, fbuf, total);
}

static bool text_is(const char *rel, const char *want)
{
    return bytes_are(rel, (const uint8_t *)want, strlen(want));
}

static bool cur_has(const char *rel)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", cur, rel);
    return host_path_kind(path, NULL) == HOST_PATH_FILE;
}

// The current game's record 0 hp in OPCREW.CRW (-999 when it cannot be read).
static int opcrew_hp0(void)
{
    size_t n = 0;
    uint8_t *b = load(cur, "OPCREW.CRW", &n);
    int hp = -999;
    if (b != NULL && n >= 2 + 0x0A) {
        hp = (int16_t)(uint16_t)(b[2 + 0x08] | b[2 + 0x09] << 8);
    }
    host_free(b);
    return hp;
}

// --------------------------------------------------------------------- E2, the OTC step, E3

// The snapshot's World and party as written at E2 (persist_save_read of the entry).
static World snap_world;
static PARTY snap_party;

static bool snap_keep(void)
{
    char name[PERSIST_NAME_SIZE] = "temp.gsf";
    PersistLoad load;
    if (!persist_save_read(name, &g_world, &load)) {
        fprintf(stderr, "the snapshot does not read\n");
        return false;
    }
    snap_world = load.world;
    snap_party = load.party;
    persist_load_free(&load);
    return true;
}

// E2 landing on MODULE_OTC {3, 99, r} (r 100 with flags bit 1, HO-1's rows, else 0), then the
// snapshot kept.
static bool e2_step(void)
{
    uint8_t refusal = (g_world.game.flags & 0x02) != 0 ? 100 : 0;
    return run_landed(board_enemy_ship) && otc_request_is(refusal) && snap_keep();
}

static uint8_t filler[WORLD_GSF_SIZE > PARTY_SIZE ? WORLD_GSF_SIZE : PARTY_SIZE];

// [DR-1.0.1 #340] The OTC step's crew files (the head comment; CP_340 D-6): DEFAULT.CRW, BOARD.CRW
// (officers, then sailors) and OPCREW.CRW (count 1, or 0 with otc_enemy_dead), as written.
enum { OTC_CRW_RECORDS = 3, OTC_SAILORS = 2 };
static uint8_t otc_crw[2 + OTC_CRW_RECORDS * REC];
static uint8_t otc_board[(10 + OTC_SAILORS) * REC];
static uint8_t otc_op[2 + 2 * REC];
static bool otc_enemy_dead;
static const int16_t otc_officer_hp[10] = {0, 4, 5, 6, 7, 8, 9, 10, 11, 12};

static void rec_pattern(uint8_t *b, int p)
{
    for (size_t i = 0; i < REC; i++) {
        b[i] = pat(p, i);
    }
}

static void otc_files_make(void)
{
    static const int16_t hp[OTC_CRW_RECORDS] = {6, 0, 3};
    static const int16_t hp_max[OTC_CRW_RECORDS] = {0, 4, 9};
    put16(otc_crw, OTC_CRW_RECORDS);
    for (int r = 0; r < OTC_CRW_RECORDS; r++) {
        uint8_t *b = otc_crw + 2 + (size_t)r * REC;
        rec_pattern(b, P_OTC_CRW + r);
        put16(b, 101 + r);
        put16(b + OFF_HP, hp[r]);
        put16(b + OFF_HP_MAX, hp_max[r]);
    }
    static const int16_t sailor_hp[OTC_SAILORS] = {4, 2};
    for (int i = 0; i < 10 + OTC_SAILORS; i++) {
        uint8_t *b = otc_board + (size_t)i * REC;
        rec_pattern(b, i < 10 ? P_BOARD + i : P_BOARD_SAILOR + i);
        put16(b + OFF_HP, i < 10 ? otc_officer_hp[i] : sailor_hp[i - 10]);
        b[OFF_SPELL_LOCK] = 1;
        b[OFF_AI] = 1;
    }
    put16(otc_op, otc_enemy_dead ? 0 : 1);
    rec_pattern(otc_op + 2, P_OTC_PURGED);
    put16(otc_op + 2 + OFF_HP, 5);
    rec_pattern(otc_op + 2 + REC, P_OTC_PURGED + 1);
}

// The OTC step (the head comment).
static bool otc_step(void)
{
    modules_reset();
    FilesPlaces p = {sav, cur};
    files_set_places(&p);
    bool sandbox = game_dir() != NULL;
    if (sandbox && !sandbox_set()) {
        return false;
    }
    screen_set(!sandbox);
    if (sandbox) {
        sysmenu_load();
        if (g_panel_last_button == NULL || g_sf3.nspace_buttons == NULL ||
            g_sf3.combat_buttons == NULL) {
            return false;
        }
        g_panel_last_button->next = g_sf3.nspace_buttons;
    }
    FILEOBJ *f = file_open("board.crw", "w");
    if (f == NULL) {
        return false;
    }
    // [DR-1.0.1 #340] OTC's crew files (CP_340 D-6); difficulty 1 for board_result_apply.
    otc_files_make();
    bool ok = file_write(f, otc_board, sizeof otc_board) == sizeof otc_board;
    file_close(f);
    ok = ok && put(cur, "DEFAULT.CRW", otc_crw, sizeof otc_crw) &&
         put_fill("DEFAULT.PIM", NULL, 0, P_OTC_PIM, PIM_BYTES) &&
         put_fill("CREW.PIM", NULL, 0, P_OTC_CREW_PIM, CREW_PIM_BYTES) &&
         put(cur, "OPCREW.CRW", otc_op, sizeof otc_op) && put_text("DEFAULT.CRG", 'J', 7) &&
         put_text("CAPLOG.LOG", 'J', 9);
    for (int i = 0; ok && i < 6; i++) {
        ok = put_text(rols[i], 'J', 5);
    }
    memset(filler, 0xA5, sizeof filler);
    world_gsf_read(filler, &g_world);
    world_party_read(filler, &g_party);
    g_prefs.difficulty = 1;
    return ok;
}

// E3 at mode, the log empty: true when it returned. [maintenance #389] [DR-1.0.1 #342] Mode 4's
// loot saves the op area into save_op_buffer: a mem_alloc'd 22,000-byte block, SF3's screen
// set-up's stand-in (CP_342 D-8).
static bool e3_step(int16_t mode)
{
    ev_n = 0;
    if (mode == 4) {
        g_sf3.save_op_buffer = mem_alloc("e3 op", 22000);
        if (g_sf3.save_op_buffer == NULL) {
            return false;
        }
    }
    g_sf3.start_mode = mode;
    return !run_landed(apply_start_mode);
}

// E2, the OTC step, E3 at mode.
static bool handoff(int16_t mode) { return e2_step() && otc_step() && e3_step(mode); }

// The World's .GSF bytes the snapshot's, with E3's own writes: the four places apply_start_mode
// clears, helm_idle's helm_frame (the saved frame_count) and combat_panel_setup's heading dot
// (E1h, 1Eh); the party's the snapshot's. [DR-1.0.1 #340] board_result_apply's writes are masked
// (crew_hp, the enemy table, the ship's crew, maneuver and speed, reverse_speed_max; the
// officers, crew_alive and the split): HO-6 asserts them by literals (CP_340 D-6, R-4).
static bool snapshot_loaded(void)
{
    static World want;
    static uint8_t got_b[WORLD_GSF_SIZE];
    static uint8_t want_b[WORLD_GSF_SIZE];
    static uint8_t got_p[PARTY_SIZE];
    static uint8_t want_p[PARTY_SIZE];
    want = snap_world;
    want.dgroup.dust_shift = 0;
    want.dgroup.turn_input = 0;
    want.dgroup.speed_input = 0;
    want.dgroup.gui_event_pending = 0;
    want.game.helm_frame = want.dgroup.frame_count;
    want.heading_dot.x = 0xE1;
    want.heading_dot.y = 0x1E;
    memcpy(want.game.crew_hp, g_world.game.crew_hp, sizeof want.game.crew_hp);
    memcpy(want.enemy_crew_hp, g_world.enemy_crew_hp, sizeof want.enemy_crew_hp);
    want.game.ship.crew = g_world.game.ship.crew;
    want.game.ship.maneuver = g_world.game.ship.maneuver;
    want.game.ship.speed = g_world.game.ship.speed;
    want.dgroup.reverse_speed_max = g_world.dgroup.reverse_speed_max;
    world_gsf_write(&want, want_b);
    world_gsf_write(&g_world, got_b);
    bool ok = true;
    for (size_t i = 0; i < WORLD_GSF_SIZE && ok; i++) {
        if (got_b[i] != want_b[i]) {
            fprintf(stderr, "the World's .GSF byte %zX is %02X, expected %02X\n", i, got_b[i],
                    want_b[i]);
            ok = false;
        }
    }
    static PARTY want_party;
    want_party = snap_party;
    memcpy(want_party.crew, g_party.crew, sizeof want_party.crew);
    want_party.crew_alive = g_party.crew_alive;
    want_party.gunners_needed = g_party.gunners_needed;
    want_party.gunners = g_party.gunners;
    want_party.spare_crew = g_party.spare_crew;
    want_party.sailing_crew = g_party.sailing_crew;
    world_party_write(&want_party, want_p);
    world_party_write(&g_party, got_p);
    if (memcmp(got_p, want_p, PARTY_SIZE) != 0) {
        fprintf(stderr, "the party is not the snapshot's\n");
        ok = false;
    }
    return ok;
}

// [DR-1.0.1 #340] want: fight with before's GD:PD-3 fields at CHR.md's offsets; an officer also
// before's item_ids, a sailor hp_max 0 where before's is 0 (space.board's merge_want).
static void merge_want(uint8_t *want, const uint8_t *fight, const uint8_t *before, bool officer)
{
    memcpy(want, fight, REC);
    want[OFF_SPELL_LOCK] = before[OFF_SPELL_LOCK];
    want[OFF_AI] = before[OFF_AI];
    want[OFF_AC] = before[OFF_AC];
    memcpy(want + OFF_SAVE, before + OFF_SAVE, 5);
    memcpy(want + OFF_THAC0, before + OFF_THAC0, 2);
    if (officer) {
        memcpy(want + OFF_ITEM_IDS, before + OFF_ITEM_IDS, 32);
    } else if (before[OFF_HP_MAX] == 0 && before[OFF_HP_MAX + 1] == 0) {
        want[OFF_HP_MAX] = 0;
        want[OFF_HP_MAX + 1] = 0;
    }
}

// The current game after E3: OTC's DEFAULT.CRW, DEFAULT.PIM, CREW.PIM and purged OPCREW.CRW; the
// snapshot's DEFAULT.CRG, six ROL and CAPLOG.LOG (log, its text). [DR-1.0.1 #340] DEFAULT.CRW
// with r0 and r2 merged with their sailors, r1 and the count word kept (CP_340 D-6).
static bool restored(const char *log)
{
    static uint8_t want_crw[sizeof otc_crw];
    memcpy(want_crw, otc_crw, sizeof otc_crw);
    merge_want(want_crw + 2, otc_board + 10 * REC, otc_crw + 2, false);
    merge_want(want_crw + 2 + 2 * REC, otc_board + 11 * REC, otc_crw + 2 + 2 * REC, false);
    bool ok = bytes_are("DEFAULT.CRW", want_crw, sizeof want_crw);
    ok = fill_is("DEFAULT.PIM", NULL, 0, P_OTC_PIM, PIM_BYTES) && ok;
    ok = fill_is("CREW.PIM", NULL, 0, P_OTC_CREW_PIM, CREW_PIM_BYTES) && ok;
    ok = bytes_are("OPCREW.CRW", otc_op, sizeof otc_op) && ok;
    ok = fill_is("DEFAULT.CRG", count1, 2, P_CRG, CRG_REC) && ok;
    for (int i = 0; i < 6; i++) {
        ok = fill_is(rols[i], NULL, 0, P_ROL + i, ROL_BYTES) && ok;
    }
    return text_is("CAPLOG.LOG", log) && ok;
}

static const char *const log_ell = "LLLLLLLLLLLLLLLL";

// --------------------------------------------------------------------------- HO: E2's rows

// HO-1 (TA-1.0.1.11 §4.2, AD-3; CP_339 C-1): E2 with flags 00h, 02h, FDh, FFh lands on MODULE_OTC
// {3, 99, r}, r 0, 100, 0, 100; combat_state 1; the first officer lowered to 4, the second kept at
// 11; DEFAULT.PTY written; the snapshot entry present; no stub name; g_rand's seed kept.
UTEST(handoff, HO_1_request)
{
    static const uint8_t flags[4] = {0x00, 0x02, 0xFD, 0xFF};
    static const uint8_t refusal[4] = {0, 100, 0, 100};
    for (size_t i = 0; i < COUNT(flags); i++) {
        ASSERT_TRUE(begin_in(false));
        ASSERT_TRUE(e2_game("ho1", false));
        g_world.game.flags = flags[i];
        EXPECT_TRUE(run_landed(board_enemy_ship));
        EXPECT_TRUE(otc_request_is(refusal[i]));
        EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
        EXPECT_EQ(N(4), N(g_party.crew[0].hp));
        EXPECT_EQ(N(11), N(g_party.crew[1].hp));
        EXPECT_TRUE(cur_has("DEFAULT.PTY"));
        EXPECT_TRUE(entry_present());
        EXPECT_EQ(N(SEED), N(g_rand.seed));
    }
}

// HO-2's probe: a shutdown handler registered at set-up; its first call's view.
typedef struct ProbeSeen {
    bool called;
    uint8_t suspended;
    bool panel_cut;
    bool tmp_present;
    size_t live;
    bool pty;
    int opcrew_hp;
} ProbeSeen;

static ProbeSeen probe_seen;

static void probe(void)
{
    if (probe_seen.called) {
        return;
    }
    probe_seen.called = true;
    probe_seen.suspended = g_timer_suspended;
    probe_seen.panel_cut = b_panel.next == NULL;
    probe_seen.tmp_present = files_access("caplog.tmp", 0) == 0;
    probe_seen.live = mem_test_live();
    probe_seen.pty = cur_has("DEFAULT.PTY");
    probe_seen.opcrew_hp = opcrew_hp0();
}

// HO-2 (TA-1.0.1.11 §4.2, AD-3; CP_339 C-1): the teardown's order. At the handlers' pass: the timer
// suspended (1), the panel's next NULL (sysmenu_free), CAPLOG.TMP with the boarded line gone and
// g_save_buffer and save_op_buffer freed (wildspace_screen_shutdown), DEFAULT.PTY and OPCREW.CRW's
// write-back (hp 3) already written.
UTEST(handoff, HO_2_teardown)
{
    ASSERT_TRUE(begin_in(false));
    ASSERT_TRUE(e2_game("ho2", true));
    g_sf3.save_op_buffer = mem_alloc("ho2 op", 64);
    ASSERT_TRUE(g_save_buffer != NULL && g_sf3.save_op_buffer != NULL);
    // [DR-1.0.1 #355] live - 2 counts g_save_buffer and save_op_buffer; FIXTURE_FREED the rest.
    size_t live = mem_test_live() - FIXTURE_FREED;
    memset(&probe_seen, 0, sizeof probe_seen);
    shutdown_register(probe, "probe");
    EXPECT_TRUE(run_landed(board_enemy_ship));
    EXPECT_TRUE(otc_request_is(0));
    ASSERT_TRUE(probe_seen.called);
    EXPECT_EQ(N(1), N(probe_seen.suspended));
    EXPECT_TRUE(probe_seen.panel_cut);
    EXPECT_FALSE(probe_seen.tmp_present);
    EXPECT_EQ(N(live - 2), N(probe_seen.live));
    EXPECT_TRUE(probe_seen.pty);
    EXPECT_EQ(N(3), N(probe_seen.opcrew_hp));
}

// HO-3 (GD-1.0.1 AC-8; space.disk's BX-2): E2's "PREPARING FOR COMBAT..." up, showing the box drawn
// alone (REF), then gone, before the landing; the entry absent at its coming, present at its going.
UTEST(handoff, HO_3_box)
{
    static uint8_t ref[SCREEN];
    ASSERT_TRUE(begin_in(false));
    ASSERT_TRUE(e2_game("ho3", false));
    gui_status_box("PREPARING FOR COMBAT...", 0x20, -0x46, 0);
    memcpy(ref, tgt->bits, SCREEN);
    gui_status_box(NULL, 0x20, 0, 0);
    ASSERT_TRUE(g_gui_status_layer == NULL);
    bx_on = true;
    EXPECT_TRUE(run_landed(board_enemy_ship));
    bx_on = false;
    EXPECT_TRUE(otc_request_is(0));
    ASSERT_EQ(2, bx_n);
    EXPECT_TRUE(bx_log[0].up);
    EXPECT_FALSE(bx_log[0].entry);
    EXPECT_FALSE(bx_log[1].up);
    EXPECT_TRUE(bx_log[1].entry);
    EXPECT_EQ(0, memcmp(bx_up_px, ref, SCREEN));
}

// HO-4 (TA-1.0.1.11 AD-4; GD-1.0.1 PD-4, RL-22): an open entry (log_depth 1, CAPLOG.TMP "T") and a
// snapshot that is not written: the landing's fatal is error_exit(4Dh), no MODULE_OTC. The officers
// unlowered, no DEFAULT.PTY, DEFAULT.CRW and OPCREW.CRW as they were, the timer not suspended for
// the exec; the entry already moved to CAPLOG.LOG with the boarded line.
UTEST(handoff, HO_4_snapshot_fails)
{
    ASSERT_TRUE(begin_in(false));
    ASSERT_TRUE(e2_game("ho4", true));
    FILEOBJ *f = file_open("caplog.tmp", "w");
    ASSERT_TRUE(f != NULL);
    (void)file_write(f, "T", 1);
    file_close(f);
    g_world.game.log_depth = 1;
    size_t opn = 0;
    uint8_t *op = load(cur, "OPCREW.CRW", &opn);
    ASSERT_TRUE(op != NULL);
    persist_test_fail_at(1, 1);
    EXPECT_TRUE(run_landed(board_enemy_ship));
    EXPECT_TRUE(fatal_is(FATAL_ERROR_CODE, 0x4D, NULL));
    const ModuleRequest *next = proc_next();
    EXPECT_TRUE(next == NULL || next->module != MODULE_OTC);
    EXPECT_EQ(N(10), N(g_party.crew[0].hp));
    EXPECT_FALSE(cur_has("DEFAULT.PTY"));
    EXPECT_TRUE(bytes_are("DEFAULT.CRW", count0, 2));
    EXPECT_TRUE(bytes_are("OPCREW.CRW", op, opn));
    EXPECT_NE(N(1), N(g_timer_suspended));
    EXPECT_TRUE(text_is("CAPLOG.LOG", "LLLLLLLLLLLLLLLLT Boarded enemy ship!"));
    host_free(op);
}

// HO-5 (GD-1.0.1 AC-21): story stage 6 with an argument, the enemy's hull 1 of 10, no trigger: the
// first call hails and returns (the line in 07h, the trigger set, enemy_tactic 6), the second
// lands on MODULE_OTC.
UTEST(handoff, HO_5_hail_then_board)
{
    ASSERT_TRUE(begin_in(false));
    ASSERT_TRUE(e2_game("ho5", false));
    g_world.dgroup.story_stage = 6;
    g_world.dgroup.story_arg = 1;
    g_world.game.enemy.hull = 1;
    g_world.game.enemy.hull_max = 10;
    EXPECT_FALSE(run_landed(board_enemy_ship));
    static const char *const hail[1] = {"line 07: THEY ARE HAILING US."};
    EXPECT_TRUE(log_is(ev_log, ev_n, hail, 1));
    EXPECT_EQ(N(1), N(g_world.dgroup.story_trigger));
    EXPECT_EQ(N(6), N(g_world.game.enemy_tactic));
    EXPECT_FALSE(entry_present());
    EXPECT_TRUE(run_landed(board_enemy_ship));
    EXPECT_TRUE(otc_request_is(0));
}

// ------------------------------------------------------------------------- HO: E3's rows

// [DR-1.0.1 #343] The whole loot is ported: mode 4 logs no stub; its two lists are answered with
// ESC, its gold box with Enter, its asks with ESC (CP_343 D-9).

// [DR-1.0.1 #343] Every ask after the first (the TAKE ask) one of the items' "YOU FIND A ".
static bool item_asks(void)
{
    bool ok = true;
    for (int i = 1; i < ask_n && i < LOG_MAX; i++) {
        ok = ok && strncmp(ask_log[i], "YOU FIND A ", 11) == 0;
    }
    return ok;
}

// [DR-1.0.1 #342] The loot's inputs in E2's game (CP_342 D-8): no helm to offer, a hold with room.
static void loot_inputs(void)
{
    g_world.game.enemy.helm = 0;
    g_world.game.ship.cargo_capacity = 100;
}

// HO-6 (S) (TA-1.0.1.11 §4.3, AD-5, AD-6; GD-1.0.1 PD-6, PD-95, AC-15): E2, the OTC step, mode 2:
// the World and the party the snapshot's with E3's writes, its combat branch run (the panel chained
// to the combat buttons); no stub, no requester; the entry gone; OTC's files kept, the snapshot's
// restored; enemy_tactic, flags, speed and travel_song as saved. [DR-1.0.1 #340] board_result_apply
// (TA-1.0.1.11 §4.4; GD-1.0.1 PD-3, PD-5; CP_340 D-6): each officer the merge of BOARD.CRW's
// record with the snapshot's; crew_hp[0..9] the fight's, [10] and [12] r0's and r2's sailors' (4,
// 2), [11] r1's from the snapshot (71); DEFAULT.CRW as restored() expects; crew_alive 11 (officers
// 1-9, both sailors), the split on crew_min 2 (gunners 0, sailing 2, spare 9, ship.crew 11); helm 9
// less 1 gives speed 4, reverse 2; maneuver_base 2; the enemy table 5, then 0.
UTEST(handoff, HO_6_mode_2)
{
    SANDBOX_CASE();
    ASSERT_TRUE(begin_in(true));
    ASSERT_TRUE(e2_game("ho6", false));
    ASSERT_TRUE(handoff(2));
    EXPECT_FALSE(req_opened);
    EXPECT_TRUE(snapshot_loaded());
    EXPECT_TRUE(g_panel_last_button != NULL && g_panel_last_button->next == g_sf3.combat_buttons);
    EXPECT_FALSE(entry_present());
    EXPECT_TRUE(restored(log_ell));
    EXPECT_EQ(N(3), N(g_world.game.enemy_tactic));
    EXPECT_EQ(N(0x81), N(g_world.game.flags));
    EXPECT_EQ(N(7), N(g_world.dgroup.enemy_obj.speed));
    EXPECT_EQ(N(2), N(g_world.dgroup.travel_song));
    EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
    // [DR-1.0.1 #340] board_result_apply's writes (CP_340 D-6).
    uint8_t snap_rec[REC];
    uint8_t got_rec[REC];
    uint8_t want_rec[REC];
    for (int i = 0; i < 10; i++) {
        world_character_write(&snap_party.crew[i], snap_rec);
        merge_want(want_rec, otc_board + (size_t)i * REC, snap_rec, true);
        world_character_write(&g_party.crew[i], got_rec);
        EXPECT_EQ(0, memcmp(got_rec, want_rec, REC));
        EXPECT_EQ(N(otc_officer_hp[i]), N(g_world.game.crew_hp[i]));
    }
    EXPECT_EQ(N(4), N(g_world.game.crew_hp[10]));
    EXPECT_EQ(N(71), N(snap_world.game.crew_hp[11]));
    EXPECT_EQ(N(71), N(g_world.game.crew_hp[11]));
    EXPECT_EQ(N(2), N(g_world.game.crew_hp[12]));
    EXPECT_EQ(N(11), N(g_party.crew_alive));
    EXPECT_EQ(N(0), N(g_party.gunners_needed));
    EXPECT_EQ(N(0), N(g_party.gunners));
    EXPECT_EQ(N(2), N(g_party.sailing_crew));
    EXPECT_EQ(N(9), N(g_party.spare_crew));
    EXPECT_EQ(N(11), N(g_world.game.ship.crew));
    EXPECT_EQ(N(4), N(g_world.game.ship.speed));
    EXPECT_EQ(N(2), N(g_world.game.ship.maneuver));
    EXPECT_EQ(N(2), N(g_world.dgroup.reverse_speed_max));
    EXPECT_EQ(N(5), N(g_world.enemy_crew_hp[0]));
    for (int k = 1; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[k]));
    }
}

// HO-7 (S) (TA-1.0.1.11 §4.3; CP_339 C-2): mode 4 with saved enemy_tactic 0, speed 7, travel_song
// 2, flags 81h: [DR-1.0.1 #340] loot_enemy_ship's stub alone (board_result_apply ported, an enemy
// alive); enemy_tactic 6, speed 0, travel_song 1 (set after the load), flags 81h. [DR-1.0.1 #342]
// The real loot (CP_342 D-8): the first ask TAKE with E2's two pictures (both 0), answered no; the
// images reloaded in combat ([8] loaded). [DR-1.0.1 #343] No stub; the two lists seen, the gold's
// box seen, every later ask an item's (CP_343 D-9).
UTEST(handoff, HO_7_mode_4)
{
    SANDBOX_CASE();
    ASSERT_TRUE(begin_in(true));
    ASSERT_TRUE(e2_game("ho7", false));
    g_world.game.enemy_tactic = 0;
    loot_inputs(); // [DR-1.0.1 #342]
    ASSERT_TRUE(handoff(4));
    EXPECT_FALSE(req_opened);
    EXPECT_EQ(N(6), N(g_world.game.enemy_tactic));
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.speed));
    EXPECT_EQ(N(1), N(g_world.dgroup.travel_song));
    EXPECT_EQ(N(0x81), N(g_world.game.flags));
    // [DR-1.0.1 #342] The loot's ask and reload (CP_342 D-8).
    EXPECT_TRUE(ask_n >= 1);
    EXPECT_STREQ("You have a GALLEON, they have a GALLEON, TAKE THEIRS?", ask_text);
    // [DR-1.0.1 #351] The speed 0 before the loot (CP_339 C-2's order): the world steps, the
    // enemy's move among them, may run while the first ask is up.
    EXPECT_EQ(N(0), N(ask_speed));
    EXPECT_TRUE(g_sf3.enemy_ship_images[8] != NULL);
    // [DR-1.0.1 #343] The lists, the gold's box and the items' asks (CP_343 D-9).
    EXPECT_EQ(N(2), N(list_s.n));
    EXPECT_TRUE(msg_s.n >= 1);
    EXPECT_TRUE(item_asks());
}

// HO-8 (S) (CP_339 C-2): mode 4 with saved travel_song 3, then 1: kept. [DR-1.0.1 #343] No stub;
// the two lists seen (CP_343 D-9).
UTEST(handoff, HO_8_mode_4_songs)
{
    SANDBOX_CASE();
    static const uint8_t songs[2] = {3, 1};
    for (size_t i = 0; i < COUNT(songs); i++) {
        ASSERT_TRUE(begin_in(true));
        ASSERT_TRUE(e2_game("ho8", false));
        g_world.dgroup.travel_song = songs[i];
        loot_inputs(); // [DR-1.0.1 #342]
        ASSERT_TRUE(handoff(4));
        EXPECT_EQ(N(2), N(list_s.n));
        EXPECT_EQ(N(songs[i]), N(g_world.dgroup.travel_song));
    }
}

// HO-9 (S) (TA-1.0.1.11 §4.3, AD-7; GD-1.0.1 PD-1): modes 5-9 (9 last), saved flags 81h (02h for
// mode 9), speed 7, travel_song 2: [DR-1.0.1 #340] no stub (no outcome_*, no requester);
// enemy_tactic 4, flags 83h (mode 9: 02h); speed 7, travel_song 2 and combat_state 1 kept (no
// combat_disengage).
UTEST(handoff, HO_9_modes_5_to_9)
{
    SANDBOX_CASE();
    for (int16_t mode = 5; mode <= 9; mode++) {
        ASSERT_TRUE(begin_in(true));
        ASSERT_TRUE(e2_game("ho9", false));
        g_world.game.flags = (uint8_t)(mode == 9 ? 0x02 : 0x81);
        ASSERT_TRUE(handoff(mode));
        EXPECT_FALSE(req_opened);
        EXPECT_EQ(N(4), N(g_world.game.enemy_tactic));
        EXPECT_EQ(N(mode == 9 ? 0x02 : 0x83), N(g_world.game.flags));
        EXPECT_EQ(N(7), N(g_world.dgroup.enemy_obj.speed));
        EXPECT_EQ(N(2), N(g_world.dgroup.travel_song));
        EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
    }
}

// HO-10 (CP_339 §4 boundaries): the branch's neighbour, mode 3 with an entry present and no
// DEFAULT.NAM: no branch, no stub name, the entry kept.
UTEST(handoff, HO_10_mode_3)
{
    ASSERT_TRUE(begin_in(false));
    ASSERT_TRUE(places("ho10"));
    panel_travel();
    FILEOBJ *f = file_open("temp.gsf", "w");
    ASSERT_TRUE(f != NULL);
    (void)file_write(f, "SNAP", 4);
    file_close(f);
    ASSERT_TRUE(entry_present());
    EXPECT_TRUE(e3_step(3));
    EXPECT_FALSE(req_opened);
    EXPECT_TRUE(entry_present());
}

// HO-11 (TA-1.0.1.11 AD-4; GD-1.0.1 RL-4): mode 2, then 5, with no entry and the panel set: the
// landing's fatal FATAL_PORT "apply_start_mode"; no stub name; g_world as it was but for
// gui_event_pending, set before the load.
UTEST(handoff, HO_11_no_snapshot)
{
    static const int16_t modes[2] = {2, 5};
    static World before;
    for (size_t i = 0; i < COUNT(modes); i++) {
        ASSERT_TRUE(begin_in(false));
        ASSERT_TRUE(places("ho11"));
        panel_travel();
        memcpy(&before, &g_world, sizeof before);
        before.dgroup.gui_event_pending = 1;
        EXPECT_FALSE(e3_step(modes[i]));
        EXPECT_TRUE(fatal_is(FATAL_PORT, 0, "apply_start_mode"));
        EXPECT_EQ(0, memcmp(&before, &g_world, sizeof before));
    }
}

// HO-12 (S) (GD-1.0.1 PD-7, AC-22): a save named TEMP (C:\SPELLJAM\TEMP.gsf) made first; E2, the
// OTC step, E3 mode 2; then load_game of the same path: TEMP_save.sav byte for byte as saved; the
// World and the party as saved; the full split (DEFAULT.CRW, DEFAULT.PIM and CREW.PIM E2's again).
UTEST(handoff, HO_12_player_temp)
{
    SANDBOX_CASE();
    static World saved_world;
    static PARTY saved_party;
    static uint8_t a[WORLD_GSF_SIZE];
    static uint8_t b[WORLD_GSF_SIZE];
    static uint8_t pa[PARTY_SIZE];
    static uint8_t pb[PARTY_SIZE];
    ASSERT_TRUE(begin_in(true));
    ASSERT_TRUE(e2_game("ho12", false));
    char name[PERSIST_NAME_SIZE] = "C:\\SPELLJAM\\TEMP.gsf";
    ASSERT_EQ(N(0), N(save_game(name)));
    saved_world = g_world;
    saved_party = g_party;
    size_t n0 = 0;
    uint8_t *file0 = load(sav, "TEMP_save.sav", &n0);
    ASSERT_TRUE(file0 != NULL);
    EXPECT_TRUE(handoff(2));
    snprintf(name, sizeof name, "%s", "C:\\SPELLJAM\\TEMP.gsf");
    EXPECT_EQ(N(0), N(load_game(name)));
    size_t n1 = 0;
    uint8_t *file1 = load(sav, "TEMP_save.sav", &n1);
    EXPECT_TRUE(file1 != NULL && n1 == n0 && memcmp(file0, file1, n0) == 0);
    host_free(file0);
    host_free(file1);
    world_gsf_write(&saved_world, a);
    world_gsf_write(&g_world, b);
    EXPECT_EQ(0, memcmp(a, b, WORLD_GSF_SIZE));
    world_party_write(&saved_party, pa);
    world_party_write(&g_party, pb);
    EXPECT_EQ(0, memcmp(pa, pb, PARTY_SIZE));
    EXPECT_TRUE(bytes_are("DEFAULT.CRW", count0, 2));
    EXPECT_TRUE(fill_is("DEFAULT.PIM", NULL, 0, P_PIM, PIM_BYTES));
    EXPECT_TRUE(fill_is("CREW.PIM", NULL, 0, P_CREW_PIM, CREW_PIM_BYTES));
}

// HO-13's listing: the names (upper-cased) of a folder's files.
typedef struct Names {
    char name[8][64];
    int n;
} Names;

static bool name_visit(const char *name, HostPathKind kind, void *ctx)
{
    Names *ns = ctx;
    if (kind == HOST_PATH_FILE && ns->n < 8) {
        size_t i = 0;
        for (; name[i] != '\0' && i < 63; i++) {
            char c = name[i];
            ns->name[ns->n][i] = (char)(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
        }
        ns->name[ns->n][i] = '\0';
        ns->n++;
    }
    return true;
}

// The store exported into SCRATCH/<case>/<leaf>, which then holds the one file want.
static bool export_is(const char *leaf, const char *want)
{
    char dir[PATH_LEN + 32];
    snprintf(dir, sizeof dir, "%s/%s", root, leaf);
    Names ns;
    memset(&ns, 0, sizeof ns);
    bool ok = host_remove_tree(dir) && files_handoff_export(dir) &&
              host_list_folder(dir, name_visit, &ns) && ns.n == 1 && strcmp(ns.name[0], want) == 0;
    if (!ok) {
        fprintf(stderr, "%s: %d files, the first %s; want %s alone\n", leaf, ns.n,
                ns.n > 0 ? ns.name[0] : "-", want);
    }
    return ok;
}

// No TEMP*, BOARD.CRW, TTEMP.CRW or CAPLOG.TMP in the case's current and save folders (AC-8).
static bool folders_clean(void)
{
    const char *const dirs[2] = {cur, sav};
    bool ok = true;
    for (int d = 0; d < 2; d++) {
        Names ns;
        memset(&ns, 0, sizeof ns);
        ok = host_list_folder(dirs[d], name_visit, &ns) && ok;
        for (int i = 0; i < ns.n; i++) {
            const char *nm = ns.name[i];
            if (strncmp(nm, "TEMP", 4) == 0 || strcmp(nm, "BOARD.CRW") == 0 ||
                strcmp(nm, "TTEMP.CRW") == 0 || strcmp(nm, "CAPLOG.TMP") == 0) {
                fprintf(stderr, "%s holds %s\n", dirs[d], nm);
                ok = false;
            }
        }
    }
    return ok;
}

// HO-13 (S) (TA-1.0.1.11 AD-5; GD-1.0.1 AC-8): HO-6 with the store exported after E2 (TEMP_SAVE.SAV
// alone) and after E3 (BOARD.CRW alone); at both, the case's folders hold no hand-off file.
UTEST(handoff, HO_13_store)
{
    SANDBOX_CASE();
    ASSERT_TRUE(begin_in(true));
    ASSERT_TRUE(e2_game("ho13", false));
    ASSERT_TRUE(e2_step());
    EXPECT_TRUE(export_is("ex2", "TEMP_SAVE.SAV"));
    EXPECT_TRUE(folders_clean());
    ASSERT_TRUE(otc_step());
    ASSERT_TRUE(e3_step(2));
    EXPECT_TRUE(export_is("ex3", "BOARD.CRW"));
    EXPECT_TRUE(folders_clean());
}

// HO-14 (S) (GD-1.0.1 PD-4, AC-18): an entry begun with "A" before E2, the OTC step, E3 mode 2,
// then "B" and the entry ended: CAPLOG.LOG's last line the entry's date, "A", " Boarded enemy
// ship!", "B" and the newline, as one line.
UTEST(handoff, HO_14_entry_across)
{
    SANDBOX_CASE();
    ASSERT_TRUE(begin_in(true));
    ASSERT_TRUE(e2_game("ho14", false));
    caplog_entry_begin(&g_world);
    ASSERT_TRUE(append_seen);
    char date[LOG_NAME];
    snprintf(date, sizeof date, "%s", first_append);
    ASSERT_GT(N(strlen(date)), N(0));
    char a[] = "A";
    caplog_append(a);
    ASSERT_TRUE(handoff(2));
    char b[] = "B";
    caplog_append(b);
    caplog_entry_end(&g_world);
    char want[LOG_L + LOG_NAME + 64];
    snprintf(want, sizeof want, "%s%sA Boarded enemy ship!B\n", log_ell, date);
    EXPECT_TRUE(text_is("CAPLOG.LOG", want));
    EXPECT_EQ(N(0), N(g_world.game.log_depth));
}

// [DR-1.0.1 #340] HO-15 (S) (TA-1.0.1.11 §4.3, §4.4; GD-1.0.1 PD-1, PD-2; CP_340 D-6): mode 5 with
// OPCREW.CRW purged to count 0: board_result_apply's tactic 6, speed 0 and travel_song 1, then the
// mode's tactic 4 and flags 83h; no stub.
UTEST(handoff, HO_15_mode_5_no_enemy)
{
    SANDBOX_CASE();
    ASSERT_TRUE(begin_in(true));
    ASSERT_TRUE(e2_game("ho15", false));
    otc_enemy_dead = true;
    bool ok = handoff(5);
    otc_enemy_dead = false;
    ASSERT_TRUE(ok);
    EXPECT_EQ(N(4), N(g_world.game.enemy_tactic));
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.speed));
    EXPECT_EQ(N(1), N(g_world.dgroup.travel_song));
    EXPECT_EQ(N(0x83), N(g_world.game.flags));
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr,
                "test_space_handoff: run with SDL_VIDEO_DRIVER=dummy, so that no real message box "
                "opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
