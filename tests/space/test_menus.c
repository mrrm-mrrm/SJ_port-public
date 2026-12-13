// [DR-1.0.1 #165] [DR-1.0.1 #192] [DR-1.0.1 #221] [DR-1.0.1 #238] [DR-1.0.1 #241] [DR-1.0.1 #265]
// [DR-1.0.1 #267]
// space.menus (TA-1.0.1.6 §4.3, §4.6, §8, AD-8; GD-1.0.1 RL-1,
// RL-4; coding plan CP_165 §4): game/space's panel menus and orbit, sysmenu_run, planet_orbit_menu
// and the rule function planet_images_free (SJ_decomp src/sf3/OVL37.c, OVL00.c and SF3's
// disassembly; docs/game/sf3-crew.md "The button panels", docs/game/sf3-encounters.md "In orbit:
// planet_orbit_menu"; CP_165 C-1 to C-5's readings written in as literals; the panels' ids are
// tools/fmt/btn.py's).
//
// The plain cases (PF) need no file: the program image of every module, a 320 x 200 target current,
// a World and a scene state of their own. The screen cases (SR, OM) make SJPORT_GAME_DIR the
// installation and skip without it; they run lib_init(3)'s engine in virtual time with the identity
// font (advance 4, so that every line fits the text window) for every font, a 320 x 200 target with
// SF3's draw buffer (57 rectangles, a 1,024-byte erase buffer, 10 records) current, the panel of
// sysmenu_load (STANDARD with F1-F5 as its hotkeys, NSPACE chained), g_save_buffer and
// save_op_buffer static blocks of 24,000 and 22,000 bytes of EEh, the nine enemy images mem_alloc
// blocks, a pattern palette in the DAC, the 8 planets ANADIA ... H'CATHA, the captain "CAPT", ship
// type 0 with helm 1; the orbit's cases dock (docking 1, as the frame leaves it). The expected
// pictures are drawn by the test with the engine's drawers from the sandbox's own files; the
// images' bytes are read by the test. Input is timed: host events are pushed by the virtual-time
// observer at 100-ms steps after a menu opens (a chain other than NSPACE after the panel), and the
// observer also records each new chain after the panel and what a row names.
//
// One log holds, in call order ([maintenance #389] no hook), "line: <text>" for each
// EV_TEXT_LINE with its colour and "box: <text>" for each EV_MESSAGE_BOX; consecutive repeats
// collapse to "name*N". Every case checks the stream unchanged (none draws) and the screen cases
// the blocks they allocate freed.
//
// Built a second time with SPACE_MENUS_EXITS as test_space_menus_exits, whose menus_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it; a sandbox case
// without SJPORT_GAME_DIR prints "SKIPPED: SJPORT_GAME_DIR is not set" and exits 0. main refuses
// to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #192] SR-2's and SR-4's DISK cases run the real DISK menu of sf3_disk.c, left by ESC
// (coding plan CP_192 §4).
//
// [DR-1.0.1 #221] The captain's log is ported (TA-1.0.1.8 §4.5, §10; coding plan CP_221 MN-0,
// MN-1): it leaves no name, so the subscriber logs its events, "log begin", "log end" and "log:
// <text>" for each append, and the orbit's cases dock on a current game of their own
// (SCRATCH/orbit, fresh, no CAPLOG.TMP entry), where a port's entry writes CAPLOG.LOG.
//
// [DR-1.0.1 #238] ship_menu is ported (TA-1.0.1.8 §4.6, §10 T-4.4; coding plan CP_238 D-9, MN-1 to
// MN-4): SR-1, SR-6's third block, SR-8, SR-9 and SR-10 run button 3 and observe at crew_menu's
// stub, with the same state at the call; SR-2's button 2, SR-4's F2 and OM-6's F2 run the real SHIP
// menu, left by ESC; SR-11 runs a box and a panel button from it.
//
// [DR-1.0.1 #241] crew_menu is ported (TA-1.0.1.8 §4.6, §10 T-4.8; coding plan CP_241 D-6, MN-1 to
// MN-9): no menu stub is left, so SR-1, SR-5, SR-6's third block, SR-8, SR-9 and SR-10 run button 3
// into the real CREW menu (STAT, 5 controls, first id 20) and act there by timed calls, leaving it
// by ESC; SR-10's sprite and cursor are drawn by a CALENDAR_MINUTE subscriber, which sysmenu_run's
// heal step runs after crew_menu returns; SR-2's button 3 and SR-11 see STAT; SR-12 runs F2 from
// the CREW menu into the SHIP menu.
//
// [DR-1.0.1 #265] port_screen takes the orbit's esc_result (TA-1.0.1.9 §4.1, AD-5; coding plan
// CP_265 OM-17, D-6, D-7) ([maintenance #389] the hook's read at each port_screen gone with its
// getter); OM-17 runs each path of planet_orbit_menu's value, OM-4 its two ports.
//
// [DR-1.0.1 #267] port_screen is ported (TA-1.0.1.9 §4.3, §10; coding plan CP_267 §4 "space.menus",
// R-1): the orbit's current game holds PORT20.ROL and PORT21.ROL (a debt of 1, the World's dates:
// no weekly or monthly update, no draw) and crew_wages_pay's stub returns 1, so a real port runs
// taxes_pay, taxes_assess, its screen, and leaves by the ESC each case gives two steps after the
// port's key. The hook observes at taxes_pay what it observed at port_screen (taxes_pay's stub
// stores the esc_result port_screen passes on); OM-4's day change moves to crew_wages_pay, after
// the ledger's update; port 24 has no PRT, so it runs nothing.
//
// [DR-1.0.1 #268] taxes_pay, taxes_assess and crew_wages_pay are ported (TA-1.0.1.9 §4.1, §4.3,
// §8; coding plan CP_268 §4 "space.menus", R-1): orbit_begin gives the captain 1000 gold and no
// sailors, so a real port's arrival box (debt 1) and its result box take ESC and Enter, and its
// leave ESC pays no wages; the later steps move two on. The observations made at taxes_pay's stub
// move to the subscriber at the arrival's result box ("THANK YOU FOR PAYING YOUR TAXES." or the
// confiscation's), inside taxes_pay before taxes_assess, the boxes closed; OM-4's day change is a
// timed call inside port 21's screen; OM-17 shows each orbit value by its effect: a nonzero value
// pays the prefilled 1, a 0 confiscates.
//
// [DR-1.0.1 #375] OM-1 of coding plan CP_375 §4 (TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14,
// D-4 c): the call hook's record, set by start, holds every call Mel reports, and the hook's port
// observation keeps its length. OM-4 runs with music off and on: orbit_port stops the music before
// port_screen and after it with music on and only then.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook function goes; the log stays with its other writers. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// [DR-1.0.1 #375]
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

// The view and the op area sysmenu_run saves (CP_165 C-1), their buffers' bytes.
enum {
    VX1 = 8,
    VY1 = 7,
    VW = 160,
    VH = 136,
    OX1 = 0xAB,
    OY1 = 4,
    OW = 149,
    OH = 143,
    SAVE_SF = 24000,
    SAVE_OP = 22000
};

// Set-1 make codes of the keys the cases press.
enum {
    SC_ESC = 0x01,
    SC_ENTER = 0x1C,
    SC_A = 0x1E,
    SC_L = 0x26,
    SC_R = 0x13,
    SC_Y = 0x15,
    SC_Z = 0x2C,
    SC_F1 = 0x3B,
    SC_F2 = 0x3C,
    SC_F5 = 0x3F,
    // [DR-1.0.1 #238] SHIP.BTN's M and the panel's F3 (SR-11).
    SC_M = 0x32,
    SC_F3 = 0x3D,
    // [DR-1.0.1 #265] DOCK1.BTN's H (OM-17).
    SC_H = 0x23
};

#ifndef SPACE_MENUS_EXITS
// 100 ms between timed actions: several frames, so each event is read in a frame of its own (the
// exits build times nothing).
static const uint64_t STEP = 100000000u;
#endif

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

static DRAWBUF *tgt;
static uint8_t save_sf[SAVE_SF], save_op[SAVE_OP];
static GADGET *prev_next; // the panel's next before the call (NSPACE)

// [maintenance #389] What the observers do at named calls, and what they saw.
typedef struct Hook {
    // What it does.
    // [DR-1.0.1 #241] Set by timed calls inside the real CREW menu (CP_241 D-6).
    int16_t heal_at_crew; // SR-5: g_heal_days set in the CREW menu
    bool rechain_at_port; // OM-4: the panel's next NSPACE at port_screen
    bool planet2_at_port; // OM-8: planet image 2 loaded at port_screen
    // What it saw.
    bool cursor_drawn; // [DR-1.0.1 #171] SR-10: the cursor changed the picture
    bool crew_seen;
    uint8_t pic[W * H]; // SR-1: the picture in the CREW menu
    GADGET *next_at_crew, *saved_at_crew;
    int len_at_crew;    // [DR-1.0.1 #241] SR-1: the chain's length after the panel there
    int16_t id_at_crew; // [DR-1.0.1 #241] SR-1: its first control's id, read there
    bool bufs_at_crew;  // SR-1: both buffers hold their area row by row, the rest EEh
    // [DR-1.0.1 #221] OM-4: g_world's day set at the first port ([DR-1.0.1 #267] its wages).
    // [DR-1.0.1 #268] A timed call inside the port's screen sets it (om4_day).
    int ports;
    uint8_t song_at_port[REC], button_at_port[REC];
    uint8_t slot_at_port[REC]; // [DR-1.0.1 #247] OM-4: dock_port_slot at port_screen
    int rec_at_port[REC];      // [DR-1.0.1 #375] OM-4: g_rec_n there
    // [DR-1.0.1 #265] OM-4, OM-17: port_screen's esc_result at each call; OM-17b: the first port
    // sets tonnage 310 and 1 living crew, so its refill gives air -32676. [DR-1.0.1 #268] Each
    // port's arrival paid (the thanks) or confiscated, in place of the esc_result; OM-17b's first
    // port also gives back 1000 gold (CP_268 §4).
    bool paid_at_port[REC];
    bool air_low_at_port;
    int airs;
    GADGET *next_at_air[REC];
    int16_t id_at_air[REC];
    int len_at_air[REC];
    bool orbit_seen;
    uint8_t *images_at_orbit[8]; // OM-8: the planet images at the orbit's line
} Hook;

static Hook hk;

// The sandbox's pattern.
static uint8_t spat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

// Both buffers hold the view's 160 x 136 and the op area's 149 x 143 spat pixels row by row, and
// EEh past them. [DR-1.0.1 #241] SR-1's timed call reads it, which the exits build has none of.
#ifndef SPACE_MENUS_EXITS
static bool bufs_hold_spat(void)
{
    for (int y = 0; y < VH; y++) {
        for (int x = 0; x < VW; x++) {
            if (save_sf[y * VW + x] != spat(VX1 + x, VY1 + y)) {
                return false;
            }
        }
    }
    for (int i = VW * VH; i < SAVE_SF; i++) {
        if (save_sf[i] != 0xEE) {
            return false;
        }
    }
    for (int y = 0; y < OH; y++) {
        for (int x = 0; x < OW; x++) {
            if (save_op[y * OW + x] != spat(OX1 + x, OY1 + y)) {
                return false;
            }
        }
    }
    for (int i = OW * OH; i < SAVE_OP; i++) {
        if (save_op[i] != 0xEE) {
            return false;
        }
    }
    return true;
}
#endif

// A block for an image slot.
static uint8_t *block(void)
{
    uint8_t *b = mem_alloc("image", 16);
    if (b == NULL) {
        exit(98);
    }
    return b;
}

// [DR-1.0.1 #171] What the hook saw of the text window at the last port_screen (OM-15; the exits
// build has no OM-15).
#ifndef SPACE_MENUS_EXITS
static int16_t om15_line, om15_last;
// [DR-1.0.1 #252] OM-18: the picture at the first port_screen.
static uint8_t om18_pic[W * H];
#endif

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

#ifndef SPACE_MENUS_EXITS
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

// [DR-1.0.1 #268] The arrival's result boxes (CP_268 §4).
static const char box_thanks[] = "THANK YOU FOR PAYING YOUR TAXES.";
static const char box_confiscated[] = "YOUR GOLD AND CARGO ARE CONFISCATED FOR TAXES OWING!";

// [DR-1.0.1 #267] [DR-1.0.1 #268] At the arrival's result box, inside taxes_pay before
// taxes_assess (CP_268 §4; at taxes_pay's stub until #268: CP_267 §4).
static void port_seen(const char *text)
{
    bool paid = is(text, box_thanks);
    if (!paid && !is(text, box_confiscated)) {
        return;
    }
    // [DR-1.0.1 #171] The text window's state at the port (OM-15).
#ifndef SPACE_MENUS_EXITS
    om15_line = g_textwin_line;
    om15_last = g_textwin_last_line;
    if (hk.ports == 0) {
        memcpy(om18_pic, tgt->bits, sizeof om18_pic);
    }
#endif
    if (hk.ports < REC) {
        hk.song_at_port[hk.ports] = g_world.dgroup.travel_song;
        hk.button_at_port[hk.ports] = g_world.dgroup.dock_port_button;
        hk.slot_at_port[hk.ports] = g_world.dgroup.dock_port_slot; // [DR-1.0.1 #247]
        hk.paid_at_port[hk.ports] = paid;                          // [DR-1.0.1 #268]
        hk.rec_at_port[hk.ports] = g_rec_n;                        // [DR-1.0.1 #375]
    }
    // [DR-1.0.1 #265] OM-17b; [DR-1.0.1 #268] the confiscated gold given back.
    if (hk.ports == 0 && hk.air_low_at_port) {
        g_world.game.ship.tonnage = 310;
        g_party.crew_alive = 1;
        g_party.crew[0].gold = 1000;
    }
    // [DR-1.0.1 #221] OM-4's second entry on another day (CP_221 MN-1): [DR-1.0.1 #268] set by a
    // timed call inside the port's screen (om4_day).
    hk.ports++;
    if (hk.rechain_at_port) {
        g_panel_last_button->next = prev_next;
    }
    if (hk.planet2_at_port) {
        g_sf3.planet_images[2] = block();
    }
}

static int chain_len(const GADGET *g);

// The subscriber: each printed line with its colour, each message box; the orbit's line and the
// air's line record what OM-4 and OM-8 read there. [DR-1.0.1 #221] The log's events (CP_221 MN-0).
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_LOG_BEGIN || ev->kind == EV_LOG_END) { // [DR-1.0.1 #221]
        log_push(ev->kind == EV_LOG_BEGIN ? "log begin" : "log end", NO_COLOR);
        return;
    }
    if (ev->kind == EV_LOG_APPEND) { // [DR-1.0.1 #221]
        snprintf(line, sizeof line, "log: %s", ev->text != NULL ? ev->text : "(NULL)");
        log_push(line, NO_COLOR);
        return;
    }
    if (ev->text == NULL) {
        return;
    }
    if (ev->kind == EV_TEXT_LINE) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_push(line, g_gfx_color & 0xFF);
        if (strncmp(ev->text, "CAPT, AIR REPLENISHED.", 22) == 0) {
            if (hk.airs < REC) {
                GADGET *next = g_panel_last_button != NULL ? g_panel_last_button->next : NULL;
                hk.next_at_air[hk.airs] = next;
                hk.id_at_air[hk.airs] = next != NULL ? next->id : -1;
                hk.len_at_air[hk.airs] = chain_len(next);
            }
            hk.airs++;
        } else if (strstr(ev->text, ", now orbiting ") != NULL) {
            hk.orbit_seen = true;
            memcpy(hk.images_at_orbit, g_sf3.planet_images, sizeof hk.images_at_orbit);
        }
    } else if (ev->kind == EV_MESSAGE_BOX) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_push(line, NO_COLOR);
        port_seen(ev->text); // [DR-1.0.1 #268]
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
#ifndef SPACE_MENUS_EXITS
static uint64_t now_ns; // the last call's time: when a run returned (the exits build reads none)
#endif
static bool (*open_fn)(void);

// The chains the observer saw after the panel, each when it changed: its first control, that
// control's id and the length, read when seen (a chain is freed later).
typedef struct Chain {
    GADGET *first;
    int16_t id, id2; // the first and the second control's
    int len;
} Chain;
static Chain chains[REC];
static int chains_n;
static uint8_t open_pic[W * H]; // the picture at the first observation after the open
static bool scramble;           // OM-1: the palette and the DAC changed at the open

static int chain_len(const GADGET *g)
{
    int n = 0;
    for (; g != NULL; g = g->next) {
        n++;
    }
    return n;
}

static void chain_record(void)
{
    GADGET *first = g_panel_last_button != NULL ? g_panel_last_button->next : NULL;
    int len = chain_len(first);
    // [DR-1.0.1 #268] Past REC chains nothing is compared (the arrival's boxes add changes).
    if (chains_n > 0 && chains_n <= REC && chains[chains_n - 1].first == first &&
        chains[chains_n - 1].len == len) {
        return;
    }
    if (chains_n < REC) {
        chains[chains_n].first = first;
        chains[chains_n].id = first != NULL ? first->id : -1;
        chains[chains_n].id2 = first != NULL && first->next != NULL ? first->next->id : -1;
        chains[chains_n].len = len;
    }
    chains_n++;
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
#ifndef SPACE_MENUS_EXITS
    now_ns = now;
#endif
    if (!opened && open_fn != NULL && open_fn()) {
        opened = true;
        open_at = now;
        memcpy(open_pic, tgt->bits, sizeof open_pic);
        if (scramble) {
            uint8_t pal[768];
            for (int i = 0; i < 768; i++) {
                pal[i] = (uint8_t)((i * 5 + 1) & 0x3F);
            }
            video_set_palette(pal);
        }
    }
    if (!opened) {
        return;
    }
    chain_record();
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

#ifndef SPACE_MENUS_EXITS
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

// A call at the step.
static void at_call(int step, void (*fn)(void))
{
    Act *a = act_new((uint64_t)step * STEP);
    a->fn = fn;
}

// [DR-1.0.1 #268] A real port from the step (CP_268 §4): ESC at its arrival box (a nonzero value
// pays the prefilled 1), Enter at the thanks, ESC at the port (no sailors: no wages box).
static void port_keys(int step)
{
    at_key(step, SC_ESC);
    at_key(step + 1, SC_ENTER);
    at_key(step + 2, SC_ESC);
}

// A menu is open once the panel's next is neither NULL nor the chain it found.
static bool menu_open(void)
{
    return g_panel_last_button != NULL && g_panel_last_button->next != NULL &&
           g_panel_last_button->next != prev_next;
}

// Open from the first observation (a box over the panel).
static bool open_always(void) { return true; }
#endif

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
        f_one = font_make(6, 4);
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
    prev_next = NULL;
    chains_n = 0;
    scramble = false;
    events_subscribe(on_event, NULL);
    // [DR-1.0.1 #267] [DR-1.0.1 #268] The wages' stub result is gone (CP_268 D-5).
    g_rand.seed = SEED;
    rec_start(); // [DR-1.0.1 #375] the record cleared and the hook set
    return true;
}

// The plain start: a 320 x 200 target current without an erase buffer, the identity font.
static void plain_begin(void)
{
    if (!start()) {
        exit(98);
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    fonts_identity();
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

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
static uint8_t pal_saved[768];
#ifndef SPACE_MENUS_EXITS
static size_t live_before; // the blocks before the run (the exits build reads none)
#endif

// The sandbox start (CP_165 D-6): lib_init(3)'s engine, the identity font, ref and the target, the
// panel of sysmenu_load, the two buffers, the nine enemy images, the palette in the DAC, the
// planets, the captain, the ship.
static bool sandbox_begin(void)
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
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (ref == NULL || tgt == NULL) {
        return false;
    }
    fill_spat(tgt);
    sysmenu_load();
    prev_next = g_panel_last_button->next;
    memset(save_sf, 0xEE, sizeof save_sf);
    memset(save_op, 0xEE, sizeof save_op);
    g_save_buffer = save_sf;
    g_sf3.save_op_buffer = save_op;
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = block();
    }
    for (int i = 0; i < 768; i++) {
        g_palette[i] = (uint8_t)((i * 37 + 11) & 0x3F);
    }
    video_set_palette(g_palette);
    memcpy(pal_saved, g_palette, sizeof pal_saved);
    WorldDgroup *d = &g_world.dgroup;
    d->planet_count = 8;
    for (int i = 0; i < 8; i++) {
        snprintf(d->planets[i].name, sizeof d->planets[i].name, "%s", planet_names[i]);
    }
    memcpy(g_party.crew[0].name, "CAPT", 5);
    g_world.game.ship.type = 0;
    g_world.game.ship.helm = 1;
    g_rand.seed = SEED;
    log_n = 0;
#ifndef SPACE_MENUS_EXITS
    live_before = mem_test_live();
#endif
    return true;
}

#ifndef SPACE_MENUS_EXITS

// [DR-1.0.1 #221] The orbit's current game (CP_221 MN-0): start's files_reset already ran.
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
static char orbit_dir[1024];

// The orbit's start: the sandbox, docking; [DR-1.0.1 #221] SCRATCH/orbit, fresh, the current game,
// and no CAPLOG.TMP entry (hand-off entries outlive a reset).
static bool orbit_begin(void)
{
    if (!sandbox_begin()) {
        return false;
    }
    g_world.dgroup.docking = 1;
    snprintf(orbit_dir, sizeof orbit_dir, "%s/orbit", SJPORT_TEST_SCRATCH);
    if (!host_remove_tree(orbit_dir) || !host_make_dirs(orbit_dir)) {
        return false;
    }
    FilesPlaces places = {NULL, orbit_dir};
    files_set_places(&places);
    (void)files_unlink("caplog.tmp");
    // [DR-1.0.1 #267] The two ports' ledgers: a debt of 1, the World's dates; the wages paid
    // (CP_267 §4).
    ROL rol;
    memset(&rol, 0, sizeof rol);
    rol.taxes_owed = 1;
    rol.week_year = rol.month_year = g_world.dgroup.year;
    rol.week_day = rol.month_day = g_world.dgroup.day;
    rol_file_write(&rol, "port20.rol");
    rol_file_write(&rol, "port21.rol");
    // [DR-1.0.1 #268] The captain's 1000 gold and no sailors in place of the wages' stub result
    // (CP_268 §4).
    g_party.crew[0].gold = 1000;
    g_party.sailor_count = 0;
    return true;
}

// A group-100 (or 99) control of id and hotkey appended at the chain's end.
static int16_t append_id, append_key, append_group;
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
    rec->group = append_group;
    rec->hotkey = append_key;
    last->next = g;
}

// The menus run with the schedule, open once a chain other than NSPACE is after the panel.
static void sysmenu_go(int16_t button)
{
    open_fn = menu_open;
    sysmenu_run(button);
}

static void orbit_go(int16_t planet)
{
    open_fn = menu_open;
    planet_orbit_menu(planet);
}

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// ------------------------------------------------------------------------------ the checks

static void at_mouse(uint64_t at, uint8_t button, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, button, x, y, 0};
    at_input(at, in);
}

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

// The first differing pixel of two pictures' rows y0..y1-1 on stderr; true when they are equal.
static bool rows_equal(const char *what, const uint8_t *got, const uint8_t *want, int y0, int y1)
{
    for (int i = y0 * W; i < y1 * W; i++) {
        if (got[i] != want[i]) {
            fprintf(stderr, "%s: (%d, %d) is %02Xh, want %02Xh\n", what, i % W, i / W, got[i],
                    want[i]);
            return false;
        }
    }
    return true;
}

static bool pictures_equal(const char *what, const uint8_t *got, const uint8_t *want)
{
    return rows_equal(what, got, want, 0, H);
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

// The rectangle (x, y, w, h) of ref back to spat.
static void ref_spat(int x0, int y0, int w, int h)
{
    for (int y = y0; y < y0 + h; y++) {
        for (int x = x0; x < x0 + w; x++) {
            ref->bits[y * W + x] = spat(x, y);
        }
    }
}

// The index of the first recorded chain of len controls (first id 20, a panel's) at or after
// from, or -1.
static int chain_find_len(int len, int from)
{
    for (int i = from; i < chains_n && i < REC; i++) {
        if (chains[i].first != NULL && chains[i].first != prev_next && chains[i].len == len &&
            chains[i].id == 20) {
            return i;
        }
    }
    return -1;
}

// The image file ART/<name>.MSH of the sandbox equal to the block's first bytes.
static bool image_is(const uint8_t *img, const char *name)
{
    if (img == NULL) {
        return false;
    }
    char path[1024];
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

// What every screen case ends with: the stream unchanged; every image block left freed (the
// case checks its count first).
static void sandbox_end(int *utest_result)
{
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    for (int i = 0; i < 9; i++) {
        mem_free(g_sf3.enemy_ship_images[i], NULL);
        g_sf3.enemy_ship_images[i] = NULL;
    }
    for (int i = 0; i < 8; i++) {
        mem_free(g_sf3.planet_images[i], NULL);
        g_sf3.planet_images[i] = NULL;
    }
}

#define SANDBOX_END() sandbox_end(utest_result)

// The nine enemy images all NULL.
static bool enemy_none(void)
{
    for (int i = 0; i < 9; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------- SR: sysmenu_run

// [DR-1.0.1 #241] Timed calls inside the real CREW menu (CP_241 D-6): what SR-1 observes there
// (the picture, the chain after the panel and its length, the saved chain, both buffers); SR-5's
// heal days; SR-6's two image blocks.
static void crew_observe(void)
{
    hk.crew_seen = true;
    memcpy(hk.pic, tgt->bits, sizeof hk.pic);
    hk.next_at_crew = g_panel_last_button->next;
    hk.len_at_crew = chain_len(hk.next_at_crew);
    hk.id_at_crew = hk.next_at_crew != NULL ? hk.next_at_crew->id : -1;
    hk.saved_at_crew = g_sf3.panel_saved_chain;
    hk.bufs_at_crew = bufs_hold_spat();
}

static void crew_heal(void) { g_heal_days = hk.heal_at_crew; }

static void crew_load(void)
{
    g_sf3.enemy_ship_images[0] = block();
    g_sf3.enemy_ship_images[8] = block();
}

// SR-1: button 3 with saving preset 7: [DR-1.0.1 #241] in the real CREW menu (a timed call, then
// ESC: CP_241 MN-1) STAT after the panel (5 controls, first id 20), NSPACE kept, the view and the
// op area in their buffers row by row, the picture the panel redrawn over the spat with STAT drawn;
// after: no stub, NSPACE back, the panel's redraw outside the two areas (both restored), saving 1,
// the nine images freed and NULL.
UTEST(menus, SR_1_areas)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    g_drawbuf_erase_enabled = 7;
    at_call(0, crew_observe); // [DR-1.0.1 #241]
    at_key(1, SC_ESC);
    sysmenu_go(3); // [DR-1.0.1 #238]
    EXPECT_TRUE(log_is(NULL, 0));
    ASSERT_TRUE(hk.crew_seen);
    ASSERT_TRUE(hk.next_at_crew != NULL);
    EXPECT_EQ(N(20), N(hk.id_at_crew));
    EXPECT_EQ(N(5), N(hk.len_at_crew));
    EXPECT_TRUE(hk.saved_at_crew == prev_next);
    EXPECT_TRUE(hk.bufs_at_crew);
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
    EXPECT_TRUE(enemy_none());
    EXPECT_EQ(N(live_before - 9), N(mem_test_live()));
    static uint8_t after[W * H];
    memcpy(after, tgt->bits, sizeof after);
    fill_spat(ref);
    ref_panel(NULL);
    ref_chain("stat"); // [DR-1.0.1 #241]
    EXPECT_TRUE(pictures_equal("in the CREW menu", hk.pic, ref->bits));
    fill_spat(ref);
    ref_panel(prev_next);
    ref_spat(OX1, OY1, OW, OH);
    ref_spat(VX1, VY1, VW, VH);
    EXPECT_TRUE(pictures_equal("after", after, ref->bits));
    // The panel's redraw shows outside the two areas (column AAh, the buttons' row 2).
    fill_spat(ref);
    EXPECT_NE(0, memcmp(after, ref->bits, sizeof after));
    SANDBOX_END();
}

// [DR-1.0.1 #171] The dispatcher left reset on the screen's chain as it now is: a second reset
// changes none of its state (the audit's DEL-9c7ff522, DEL-a69e693f leave an earlier reset's
// bounds or a dispatch's default id).
static bool reset_kept(void)
{
    int16_t b[4] = {g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2, g_gui_bounds_y2};
    GADGET *active = g_gui_active;
    uint16_t state = g_gui_state;
    int16_t def = g_gui_default_id;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    bool ok = b[0] == g_gui_bounds_x1 && b[1] == g_gui_bounds_y1 && b[2] == g_gui_bounds_x2 &&
              b[3] == g_gui_bounds_y2 && active == NULL && state == 0 && def == -1;
    if (!ok) {
        fprintf(stderr, "dispatcher: bounds (%d, %d, %d, %d) active %p state %u default %d\n", b[0],
                b[1], b[2], b[3], (void *)active, (unsigned)state, def);
    }
    return ok;
}

// [DR-1.0.1 #171] SR-8: SR-1's run ([DR-1.0.1 #238] button 3; [DR-1.0.1 #241] the CREW menu left
// by ESC) ends with the dispatcher reset on the panel with NSPACE back after it (TA-1.0.1.6 §4.6,
// CP_165 C-1).
UTEST(menus, SR_8_reset_after)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    at_key(1, SC_ESC); // [DR-1.0.1 #241]
    sysmenu_go(3);     // [DR-1.0.1 #238]
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_TRUE(reset_kept());
    SANDBOX_END();
}

// [DR-1.0.1 #171] SR-9: the animations started after both areas are restored (TA-1.0.1.6 §4.6,
// CP_165 C-1): a hidden MDA-labelled button put first in the screen's chain (OM-13's), its label
// test_mda.c's F-A (3 x 2, key frame rows 1 2 3 and 7 7 7) at (C0h, 40h) inside the op area: after
// SR-1's run ([DR-1.0.1 #238] button 3; [DR-1.0.1 #241] the CREW menu left by ESC) its key frame is
// there over the restored spat (the audit's DEL-06c24d3e leaves the spat the op area's restore put
// back over the panel redraw's start).
static const uint8_t sr9_fa[46] = {
    'T',  'W',  'D',  'L',  3,    0,    2,    0,    4,    0,    5,    0,    0x1C, 0,    0,    0,
    0x21, 0,    0,    0,    0x27, 0,    0,    0,    0x28, 0,    0,    0,    0x01, 0x02, 0x03, 0xC3,
    0x07, 0x03, 0x00, 0x00, 0x01, 0x11, 0xFF, 0xFF, 0x02, 0x01, 0x01, 0x01, 0x44, 0xFF};
static uint8_t sr9_data[sizeof sr9_fa];
static MDA_ANIM sr9_anim;
static GADGET sr9_ctl;
static GUI_BUTTON sr9_rec;

UTEST(menus, SR_9_anims_after_restore)
{
    SANDBOX_CASE();
    enum { AX = 0xC0, AY = 0x40 };
    _Static_assert(AX >= OX1 && AX + 3 <= OX1 + OW && AY >= OY1 && AY + 2 <= OY1 + OH,
                   "SR-9's frame lies inside the op area");
    ASSERT_TRUE(sandbox_begin());
    memcpy(sr9_data, sr9_fa, sizeof sr9_data);
    memset(&sr9_anim, 0, sizeof sr9_anim);
    sr9_anim.data = sr9_data;
    sr9_anim.x = AX;
    sr9_anim.y = AY;
    memset(&sr9_ctl, 0, sizeof sr9_ctl);
    memset(&sr9_rec, 0, sizeof sr9_rec);
    sr9_ctl.id = 0x7E;
    sr9_ctl.type = 1;
    sr9_ctl.flags = 0xC0;
    sr9_ctl.data = &sr9_rec;
    sr9_rec.label = &sr9_anim;
    sr9_rec.group = 0x63;
    sr9_ctl.next = g_screen_buttons;
    g_screen_buttons = &sr9_ctl;
    at_key(1, SC_ESC); // [DR-1.0.1 #241]
    sysmenu_go(3);     // [DR-1.0.1 #238]
    g_screen_buttons = sr9_ctl.next;
    static const uint8_t key[2][3] = {{1, 2, 3}, {7, 7, 7}};
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 3; x++) {
            EXPECT_NE(N(key[y][x]), N(spat(AX + x, AY + y))); // the restore alone leaves another
            EXPECT_EQ(N(key[y][x]), N(tgt->bits[(AY + y) * W + AX + x]));
        }
    }
    SANDBOX_END();
}

// [DR-1.0.1 #171] SR-10: the closing erases a drawn cursor before the panel's redraw restores the
// erase records (TA-1.0.1.6 §4.6; the original's mouse_cursor_erase before the rechain): [DR-1.0.1
// #241] a CALENDAR_MINUTE subscriber, run by sysmenu_run's heal step after the CREW menu returns
// (heal days 1 set in the menu, then ESC: CP_241 MN-7), draws a sprite with its erase record and
// the arrow over it, outside both areas and the panel; after SR-1's run (button 3) the sprite's
// rectangle is the spat its record kept. The audit's DEL-a4796bac leaves the erase to
// button_panel_redraw, after its restore, so the cursor's save-under puts the sprite back there.
static void sr10_draw(void)
{
    // A sprite at (0, B4h)-(7, BBh) drawn with saving on (its erase record keeps the spat under
    // it), then the arrow shown at (0, B4h) over it and hidden again without an erase (its
    // save-under keeps the sprite).
    hk.crew_seen = true;
    RECT r = {0, 0xB4, 7, 0xBB};
    g_drawbuf_erase_enabled = 1;
    drawbuf_erase_save(&r);
    for (int y = r.y1; y <= r.y2; y++) {
        memset(tgt->bits + y * W + r.x1, 0x5A, (size_t)(r.x2 - r.x1 + 1));
    }
    static uint8_t before[W * H];
    memcpy(before, tgt->bits, sizeof before);
    g_mouse_present = 0xFFFFu;
    g_mouse_hide_count = 0;
    g_mouse_activity = 1;
    g_mouse_x = 0;
    g_mouse_y = 0xB4;
    mouse_cursor_draw();
    g_mouse_hide_count = 1;
    hk.cursor_drawn = memcmp(before, tgt->bits, sizeof before) != 0;
}

UTEST(menus, SR_10_cursor_erased_first)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    tick_calendar_subscribe(CALENDAR_MINUTE, sr10_draw); // [DR-1.0.1 #241]
    hk.heal_at_crew = 1;
    at_call(1, crew_heal);
    at_key(2, SC_ESC);
    sysmenu_go(3); // [DR-1.0.1 #238]
    g_mouse_present = 0;
    g_mouse_hide_count = 0;
    g_mouse_activity = 0;
    ASSERT_TRUE(hk.crew_seen);
    EXPECT_TRUE(hk.cursor_drawn);
    for (int y = 0xB4; y <= 0xBB; y++) {
        for (int x = 0; x <= 7; x++) {
            if (tgt->bits[y * W + x] != spat(x, y)) {
                fprintf(stderr, "(%d, %d) is %02Xh, want %02Xh\n", x, y, tgt->bits[y * W + x],
                        spat(x, y));
                ASSERT_TRUE(false);
            }
        }
    }
    SANDBOX_END();
}

// SR-2: buttons 0, 1 (ESC), 3, 4 (ESC), 5 (ESC) and 6: nothing, DISK (5 controls) chained,
// [DR-1.0.1 #241] STAT (5 controls, the real CREW menu, ESC: CP_241 MN-2), NAV (4 controls)
// chained, PREF (8) chained, nothing; each ends with NSPACE after the panel. [DR-1.0.1 #192] Button
// 1 runs the real DISK menu, no stub name (CP_192 §4). [DR-1.0.1 #238] Button 2 runs the real SHIP
// menu (7 controls), left by ESC, no stub name (CP_238 MN-1).
UTEST(menus, SR_2_buttons)
{
    SANDBOX_CASE();
    static const struct {
        const char *stub;
        int chain;
        int16_t button;
    } rows[7] = {{NULL, 0, 0}, {NULL, 5, 1}, {NULL, 5, 3}, // [DR-1.0.1 #192] [DR-1.0.1 #241]
                 {NULL, 4, 4}, {NULL, 8, 5}, {NULL, 0, 6}, {NULL, 7, 2}}; // [DR-1.0.1 #238]
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin());
        at_key(1, SC_ESC);
        sysmenu_go(rows[i].button);
        if (rows[i].stub != NULL) {
            const char *want[1] = {rows[i].stub};
            EXPECT_TRUE(log_is(want, 1));
        } else {
            EXPECT_TRUE(log_is(NULL, 0));
        }
        if (rows[i].chain != 0) {
            EXPECT_GE(chain_find_len(rows[i].chain, 0), 0);
        } else {
            EXPECT_FALSE(opened);
        }
        EXPECT_TRUE(g_panel_last_button->next == prev_next);
        EXPECT_EQ(N(live_before - 9), N(mem_test_live()));
        SANDBOX_END();
    }
}

// SR-3: docking, buttons 1 and 4 (Enter closes the box): the box, no disk_menu, NAV never chained;
// the nine images kept.
UTEST(menus, SR_3_docked)
{
    SANDBOX_CASE();
    static const struct {
        int16_t button;
        const char *box;
    } rows[2] = {{1, "box: MAY NOT SAVE/LOAD WHEN DOCKED."},
                 {4, "box: MAY NOT NAVIGATE WHEN DOCKED."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin());
        g_world.dgroup.docking = 1;
        at_key(1, SC_ENTER);
        open_fn = open_always;
        sysmenu_run(rows[i].button);
        const char *want[1] = {rows[i].box};
        EXPECT_TRUE(log_is(want, 1));
        EXPECT_LT(chain_find_len(4, 0), 0);
        EXPECT_TRUE(g_panel_last_button->next == prev_next);
        EXPECT_TRUE(g_sf3.enemy_ship_images[8] != NULL);
        EXPECT_EQ(N(live_before), N(mem_test_live()));
        SANDBOX_END();
    }
}

// SR-4: button 4, and in NAV: F1 runs DISK, F2 ship_menu, F5 PREF after NAV closed (then ESC in
// DISK or PREF); an appended group-99 control of id 6 (Z) ends the loop at 6: nothing, no PREF.
// [DR-1.0.1 #192] F1 runs the real DISK menu: no stub name, DISK (5 controls) chained after NAV;
// F2 and F5 chain no DISK (CP_192 §4). [DR-1.0.1 #238] F2 runs the real SHIP menu: no stub name,
// SHIP (7 controls, first id 20) chained after NAV, left by the ESC; F1 and F5 chain no SHIP
// (CP_238 MN-2).
UTEST(menus, SR_4_chain)
{
    SANDBOX_CASE();
    static const struct {
        uint8_t scan;
        const char *stub;
        bool pref;
        bool disk; // [DR-1.0.1 #192]
        bool ship; // [DR-1.0.1 #238]
    } rows[3] = {{SC_F1, NULL, false, true, false},
                 {SC_F2, NULL, false, false, true}, // [DR-1.0.1 #238]
                 {SC_F5, NULL, true, false, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin());
        at_key(1, rows[i].scan);
        at_key(3, SC_ESC);
        sysmenu_go(4);
        if (rows[i].stub != NULL) {
            const char *want[1] = {rows[i].stub};
            EXPECT_TRUE(log_is(want, 1));
        } else {
            EXPECT_TRUE(log_is(NULL, 0));
        }
        int nav = chain_find_len(4, 0);
        EXPECT_GE(nav, 0);
        if (rows[i].pref) {
            EXPECT_GT(chain_find_len(8, 0), nav);
        } else {
            EXPECT_LT(chain_find_len(8, 0), 0);
        }
        // [DR-1.0.1 #192] DISK after NAV, or never chained (CP_192 §4).
        if (rows[i].disk) {
            EXPECT_GT(chain_find_len(5, 0), nav);
        } else {
            EXPECT_LT(chain_find_len(5, 0), 0);
        }
        // [DR-1.0.1 #238] SHIP after NAV, or never chained (CP_238 MN-2).
        if (rows[i].ship) {
            EXPECT_GT(chain_find_len(7, 0), nav);
        } else {
            EXPECT_LT(chain_find_len(7, 0), 0);
        }
        EXPECT_TRUE(g_panel_last_button->next == prev_next);
        SANDBOX_END();
    }
    ASSERT_TRUE(sandbox_begin());
    append_id = 6;
    append_key = 'Z';
    append_group = 99;
    at_call(0, chain_append);
    at_key(1, SC_Z);
    at_key(3, SC_ESC);
    sysmenu_go(4);
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_LT(chain_find_len(8, 0), 0);
    EXPECT_LT(N(now_ns), N(open_at + 3 * STEP));
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_EQ(N(live_before - 9), N(mem_test_live()));
    SANDBOX_END();
}

// [DR-1.0.1 #238] SR-11 (CP_238 MN-4): button 2 opens the real SHIP menu; M without a cargo job
// shows the box (Enter closes it) and the menu stays; F3 leaves it with 3, so crew_menu runs next
// ([DR-1.0.1 #241] the real CREW menu, left by ESC: CP_241 MN-8). The log: the box alone; SHIP (7
// controls) then STAT (5) seen, NSPACE back, the blocks as SR-1's.
UTEST(menus, SR_11_ship_menu)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    at_key(1, SC_M);
    at_key(2, SC_ENTER);
    at_key(3, SC_F3);
    at_key(4, SC_ESC); // [DR-1.0.1 #241]
    sysmenu_go(2);
    static const char *const want[1] = {"box: NO CURRENT DELIVERY."};
    EXPECT_TRUE(LOG_IS(want));
    int ship = chain_find_len(7, 0);
    EXPECT_GE(ship, 0);
    EXPECT_GT(chain_find_len(5, ship + 1), ship); // [DR-1.0.1 #241] STAT after SHIP
    EXPECT_GE(N(now_ns), N(open_at + 3 * STEP));
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_EQ(N(live_before - 9), N(mem_test_live()));
    SANDBOX_END();
}

// [DR-1.0.1 #241] SR-12 (CP_241 MN-9): button 3 opens the real CREW menu; F2 leaves it with 2, so
// the SHIP menu runs next, and its ESC ends the loop: no log, STAT (5 controls) then SHIP (7) seen,
// NSPACE back, the blocks as SR-1's.
UTEST(menus, SR_12_crew_to_ship)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    at_key(1, SC_F2);
    at_key(3, SC_ESC);
    sysmenu_go(3);
    EXPECT_TRUE(log_is(NULL, 0));
    int stat = chain_find_len(5, 0);
    EXPECT_GE(stat, 0);
    EXPECT_GT(chain_find_len(7, stat + 1), stat);
    EXPECT_GE(N(now_ns), N(open_at + 3 * STEP));
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_EQ(N(live_before - 9), N(mem_test_live()));
    SANDBOX_END();
}

// SR-5's probe on CALENDAR_MINUTE: the day and the year it sees, its runs.
static int probe_n;
static int16_t probe_day, probe_year;
static void probe(void)
{
    probe_n++;
    probe_day = g_world.dgroup.day;
    probe_year = g_world.dgroup.year;
}

// SR-5: button 3, the heal days set in the CREW menu ([DR-1.0.1 #241] a timed call, then ESC:
// CP_241 MN-3), the officers' hp 11-20, crew_hp 7777h: heal 0
// nothing (no run); heal 2 at day 100: crew_hp[0..9] 11-20, [10] kept, day 102, one run, heal 0;
// 364 + 1: 365, the year kept; 365 + 1: the run sees 366, then day 1 and the year + 1; 7FFFh + 1:
// -32768, no carry; with space_calendar_init the air less the days since its date.
UTEST(menus, SR_5_heal_days)
{
    SANDBOX_CASE();
    static const struct {
        int16_t heal, day, want_day, run_day, year_add;
        int runs;
    } rows[5] = {{0, 100, 100, 0, 0, 0},
                 {2, 100, 102, 102, 0, 1},
                 {1, 364, 365, 365, 0, 1},
                 {1, 365, 1, 366, 1, 1},
                 {1, 0x7FFF, -32768, -32768, 0, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin());
        WorldDgroup *d = &g_world.dgroup;
        for (int k = 0; k < 10; k++) {
            g_party.crew[k].hp = (int16_t)(11 + k);
        }
        for (int k = 0; k < 120; k++) {
            g_world.game.crew_hp[k] = 0x7777;
        }
        d->day = rows[i].day;
        d->year = 1360;
        probe_n = 0;
        tick_calendar_subscribe(CALENDAR_MINUTE, probe);
        hk.heal_at_crew = rows[i].heal;
        at_call(1, crew_heal); // [DR-1.0.1 #241]
        at_key(2, SC_ESC);
        sysmenu_go(3);
        EXPECT_TRUE(log_is(NULL, 0));
        EXPECT_EQ(N(rows[i].runs), N(probe_n));
        EXPECT_EQ(N(rows[i].want_day), N(d->day));
        EXPECT_EQ(N(1360 + rows[i].year_add), N(d->year));
        EXPECT_EQ(N(0), N(g_heal_days));
        if (rows[i].runs != 0) {
            EXPECT_EQ(N(rows[i].run_day), N(probe_day));
            EXPECT_EQ(N(1360), N(probe_year));
            EXPECT_EQ(N(11), N(g_world.game.crew_hp[0]));
            EXPECT_EQ(N(20), N(g_world.game.crew_hp[9]));
        } else {
            EXPECT_EQ(N(0x7777), N(g_world.game.crew_hp[0]));
            EXPECT_EQ(N(0x7777), N(g_world.game.crew_hp[9]));
        }
        EXPECT_EQ(N(0x7777), N(g_world.game.crew_hp[10]));
        SANDBOX_END();
    }
    ASSERT_TRUE(sandbox_begin());
    WorldDgroup *d = &g_world.dgroup;
    d->day = 100;
    d->year = 1360;
    g_world.game.air_day = 100;
    g_world.game.air_year = 1360;
    g_world.game.ship.air = 50;
    space_calendar_init();
    hk.heal_at_crew = 2;
    at_call(1, crew_heal); // [DR-1.0.1 #241]
    at_key(2, SC_ESC);
    sysmenu_go(3);
    EXPECT_EQ(N(48), N(g_world.game.ship.air));
    EXPECT_EQ(N(102), N(g_world.game.air_day));
    SANDBOX_END();
}

// SR-6: the enemy's images: docking 0 with [4] NULL the other eight freed; in combat (1) not
// docking, picture 0, 11 and 'b' reload SHP0S0-S8, SHP11S0-S8 or CITADEL alone; the hook's two
// blocks loaded in the CREW menu ([DR-1.0.1 #238] button 3; [DR-1.0.1 #241] a timed call, then
// ESC: CP_241 MN-4) freed before the reload; combat 0 and 2 none
// loaded; combat 1 docking 1 nothing freed or loaded.
UTEST(menus, SR_6_images)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin());
    mem_free(g_sf3.enemy_ship_images[4], NULL);
    g_sf3.enemy_ship_images[4] = NULL;
    size_t live = mem_test_live();
    sysmenu_go(0);
    EXPECT_TRUE(enemy_none());
    EXPECT_EQ(N(live - 8), N(mem_test_live()));
    SANDBOX_END();

    static const uint8_t pictures[3] = {0, 11, 'b'};
    for (size_t i = 0; i < COUNT(pictures); i++) {
        ASSERT_TRUE(sandbox_begin());
        g_world.dgroup.combat_state = 1;
        g_world.game.enemy.picture = pictures[i];
        sysmenu_go(0);
        if (pictures[i] == 'b') {
            EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[0], "CITADEL"));
            for (int k = 1; k < 9; k++) {
                EXPECT_TRUE(g_sf3.enemy_ship_images[k] == NULL);
            }
            EXPECT_EQ(N(live_before - 8), N(mem_test_live()));
        } else {
            for (int k = 0; k < 9; k++) {
                char name[16];
                snprintf(name, sizeof name, "SHP%dS%d", pictures[i], k);
                EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[k], name));
            }
            EXPECT_EQ(N(live_before), N(mem_test_live()));
        }
        SANDBOX_END();
    }

    ASSERT_TRUE(sandbox_begin());
    g_world.dgroup.combat_state = 1;
    at_call(1, crew_load); // [DR-1.0.1 #241]
    at_key(2, SC_ESC);
    sysmenu_go(3); // [DR-1.0.1 #238]
    EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[0], "SHP0S0"));
    EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[8], "SHP0S8"));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END();

    static const uint8_t states[2] = {0, 2};
    for (size_t i = 0; i < COUNT(states); i++) {
        ASSERT_TRUE(sandbox_begin());
        g_world.dgroup.combat_state = states[i];
        sysmenu_go(0);
        EXPECT_TRUE(enemy_none());
        EXPECT_EQ(N(live_before - 9), N(mem_test_live()));
        SANDBOX_END();
    }

    ASSERT_TRUE(sandbox_begin());
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.docking = 1;
    uint8_t *kept[9];
    memcpy(kept, g_sf3.enemy_ship_images, sizeof kept);
    sysmenu_go(0);
    EXPECT_EQ(0, memcmp(kept, g_sf3.enemy_ship_images, sizeof kept));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END();
}

// A pushed key read back: polled into the ring and taken (a key's code is nonzero).
static bool key_read(void)
{
    for (int k = 0; k < 4; k++) {
        kbd_poll();
        INPUT_EVENT ev;
        memset(&ev, 0, sizeof ev);
        if (input_get(&ev) != 0) {
            return ev.code != 0;
        }
    }
    return false;
}

// SR-7: g_video_dac_param 3: a key pushed before the call still read after, no wait; 4 and FFFFh
// (unsigned): the key gone, the clock at least 6 BIOS ticks on.
UTEST(menus, SR_7_flush)
{
    SANDBOX_CASE();
    static const struct {
        int16_t param;
        bool flushed;
    } rows[3] = {{3, false}, {4, true}, {-1, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(sandbox_begin());
        g_video_dac_param = rows[i].param;
        HostInput make = {HOST_KEY, SC_A, false, true, 0, 0, 0, 0};
        ASSERT_TRUE(host_push_input(&make));
        uint32_t t0 = bios_ticks();
        sysmenu_go(0);
        uint32_t ticks = bios_ticks() - t0;
        if (rows[i].flushed) {
            EXPECT_GE(N(ticks), N(6));
            EXPECT_FALSE(key_read());
        } else {
            EXPECT_LT(N(ticks), N(3));
            EXPECT_TRUE(key_read());
        }
        SANDBOX_END();
    }
}

// ------------------------------------------------------------------- OM: planet_orbit_menu

// OM-1: planet 3, L at step 1: first the line "CAPT, now orbiting KARPRI." in 14h; at the open
// DOCK3 (20, 21) chained and drawn after the panel; after: NSPACE back, DOCK3 freed, the view 0,
// the palette and the DAC as before (changed at the open), saving 1, no stub.
UTEST(menus, OM_1_open_leave)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    g_drawbuf_erase_enabled = 7;
    scramble = true;
    at_key(1, SC_L);
    orbit_go(3);
    ASSERT_GT(N(log_n), N(0));
    EXPECT_STREQ("line: CAPT, now orbiting KARPRI.", log_names[0]);
    EXPECT_EQ(N(0x14), N(log_colors[0]));
    EXPECT_EQ(N(1), N(log_n));
    int dock = chain_find_len(2, 0);
    ASSERT_GE(dock, 0);
    EXPECT_EQ(N(21), N(chains[dock].id2));
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_EQ(0, memcmp(g_palette, pal_saved, sizeof pal_saved));
    EXPECT_EQ(0, memcmp(host_dac(), pal_saved, sizeof pal_saved));
    EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
    bool view0 = true;
    for (int y = VY1; y < VY1 + VH; y++) {
        for (int x = VX1; x < VX1 + VW; x++) {
            view0 = view0 && tgt->bits[y * W + x] == 0;
        }
    }
    EXPECT_TRUE(view0);
    EXPECT_GE(N(now_ns), N(open_at + STEP));
    fill_spat(ref);
    ref_panel(NULL);
    ref_chain("dock3");
    EXPECT_TRUE(rows_equal("at the open", open_pic, ref->bits, 0, 150));
    SANDBOX_END();
}

// [DR-1.0.1 #171] OM-10: the captain's name at its full width, without a NUL, all in the line
// (CP_152 D-5's copy NUL-ended after the field: the audit's OFF-b20cf590 cuts its last
// character); OM-1's L leaves; the dispatcher left reset on the panel and NSPACE (DEL-a69e693f).
UTEST(menus, OM_10_full_name)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    char name[sizeof g_party.crew[0].name + 1];
    for (size_t i = 0; i < sizeof g_party.crew[0].name; i++) {
        name[i] = (char)('A' + i % 26);
    }
    name[sizeof g_party.crew[0].name] = '\0';
    memcpy(g_party.crew[0].name, name, sizeof g_party.crew[0].name);
    at_key(1, SC_L);
    orbit_go(3);
    char line[LOG_NAME];
    snprintf(line, sizeof line, "line: %s, now orbiting KARPRI.", name);
    ASSERT_GT(N(log_n), N(0));
    EXPECT_STREQ(line, log_names[0]);
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_TRUE(reset_kept());
    SANDBOX_END();
}

// [DR-1.0.1 #171] OM-11: LEAVE ORBIT by the mouse: a left press and release over DOCK3's id 21
// (its rectangle read from DOCK3.BTN) leave at the release; the mouse's events carry code 1, which
// the frame's dispatcher test takes like any other code (the audit's CONST-08fdbc3c skips code 1:
// the menu stays until the ESC at step 4).
UTEST(menus, OM_11_mouse_leave)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    GADGET *dock = btn_load("dock3");
    ASSERT_TRUE(dock != NULL);
    int16_t x = -1;
    int16_t y = -1;
    for (GADGET *g = dock; g != NULL; g = g->next) {
        if (g->id == 21) {
            x = (int16_t)(g->x + g->w / 2);
            y = (int16_t)(g->y + g->h / 2);
        }
    }
    gui_controls_free(dock);
    ASSERT_GE(N(x), N(0));
    live_before = mem_test_live();
    at_mouse(STEP, 0, true, x, y);
    at_mouse(STEP + STEP / 2, 0, false, x, y);
    at_key(4, SC_ESC);
    orbit_go(3);
    EXPECT_LT(N(now_ns), N(open_at + 4 * STEP));
    EXPECT_EQ(N(1), N(log_n));
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    SANDBOX_END();
}

// [DR-1.0.1 #252] OM-20: OM-11's mouse leave with the dispatcher's bounds left by the caller at
// (0, 0)-(0, 0): the orbit resets the dispatcher on the screen's chain with DOCK after it, so the
// press over DOCK3's id 21 lies inside the bounds and the menu leaves at the release (the audit's
// DEL-31918f65 keeps the caller's bounds: the press is outside them, the menu stays until ESC).
UTEST(menus, OM_20_entry_bounds)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    GADGET *dock = btn_load("dock3");
    ASSERT_TRUE(dock != NULL);
    int16_t x = -1;
    int16_t y = -1;
    for (GADGET *g = dock; g != NULL; g = g->next) {
        if (g->id == 21) {
            x = (int16_t)(g->x + g->w / 2);
            y = (int16_t)(g->y + g->h / 2);
        }
    }
    gui_controls_free(dock);
    ASSERT_GE(N(x), N(1));
    live_before = mem_test_live();
    g_gui_bounds_x1 = g_gui_bounds_y1 = g_gui_bounds_x2 = g_gui_bounds_y2 = 0;
    at_mouse(STEP, 0, true, x, y);
    at_mouse(STEP + STEP / 2, 0, false, x, y);
    at_key(4, SC_ESC);
    orbit_go(3);
    EXPECT_LT(N(now_ns), N(open_at + 4 * STEP));
    EXPECT_EQ(N(1), N(log_n));
    SANDBOX_END();
}

// [DR-1.0.1 #171] OM-13: the button animations each frame with g_prefs.button_anims on
// (TA-1.0.1.6 §4.6): a hidden MDA-labelled button put first in the screen's chain (test_navmap.c's
// BA-1), its 250-frame animation empty with delay 0: one step after the open its frame is past 1
// on, still 1 off (the audit's EQ-92e95864, CONST-213f200a).
static uint8_t om13_data[0x401];
static MDA_ANIM om13_anim;
static GADGET om13_ctl;
static GUI_BUTTON om13_rec;
static int16_t om13_frame;

static void om13_record(void) { om13_frame = om13_anim.frame; }

UTEST(menus, OM_13_anims)
{
    SANDBOX_CASE();
    for (int on = 1; on >= 0; on--) {
        ASSERT_TRUE(orbit_begin());
        memset(om13_data, 0, sizeof om13_data);
        om13_data[8] = 250;
        for (int f = 0; f < 250; f++) {
            om13_data[0x0C + 4 * f + 1] = 0x04; // 400h: the end-frame byte
        }
        om13_data[0x400] = 0xFF;
        memset(&om13_anim, 0, sizeof om13_anim);
        om13_anim.data = om13_data;
        om13_anim.frame = 1;
        memset(&om13_ctl, 0, sizeof om13_ctl);
        memset(&om13_rec, 0, sizeof om13_rec);
        om13_ctl.id = 0x7E;
        om13_ctl.type = 1;
        om13_ctl.flags = 0xC0;
        om13_ctl.data = &om13_rec;
        om13_rec.label = &om13_anim;
        om13_rec.group = 0x63;
        om13_ctl.next = g_screen_buttons;
        g_screen_buttons = &om13_ctl;
        g_prefs.button_anims = (uint8_t)on;
        om13_frame = -1;
        at_call(1, om13_record);
        at_key(2, SC_ESC);
        orbit_go(3);
        g_screen_buttons = om13_ctl.next;
        ASSERT_GE(N(om13_frame), N(1));
        if (on != 0) {
            EXPECT_GT(N(om13_frame), N(1));
        } else {
            EXPECT_EQ(N(1), N(om13_frame));
        }
        SANDBOX_END();
    }
}

// [DR-1.0.1 #171] OM-14: leaving redraws the panel and then the chain it found (TA-1.0.1.6 §4.6,
// CP_165 C-4): after L the rows above the text window are the spat with the panel and NSPACE
// drawn (ref_panel) and the view cleared to 0 (the audit's DEL-25547b77 leaves DOCK3's buttons,
// DEL-497270f2 the panel without NSPACE).
UTEST(menus, OM_14_left_picture)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    at_key(1, SC_L);
    orbit_go(3);
    fill_spat(ref);
    ref_panel(prev_next);
    for (int y = VY1; y < VY1 + VH; y++) {
        memset(ref->bits + y * W + VX1, 0, VW);
    }
    EXPECT_TRUE(rows_equal("after", tgt->bits, ref->bits, 0, 150));
    SANDBOX_END();
}

// [DR-1.0.1 #171] OM-15: a port clears the text window to its line 6 before the port's screen
// (TA-1.0.1.6 §4.6, CP_165 C-2): at port_screen the window's line is 0 and its last line 6, after
// the orbit's own line (the audit's DEL-39a468d0 leaves them as that line set them).
UTEST(menus, OM_15_port_window)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    g_world.game.ship.tonnage = 39; // OM-4's ship: the air refill after the port
    g_world.game.ship.party = 1;
    g_party.crew_alive = 70;
    om15_line = om15_last = -1;
    at_key(1, SC_A);
    port_keys(3); // [DR-1.0.1 #267] [DR-1.0.1 #268] the port's
    at_key(7, SC_ESC);
    orbit_go(1);
    ASSERT_EQ(1, hk.ports);
    EXPECT_EQ(N(0), N(om15_line));
    EXPECT_EQ(N(6), N(om15_last));
    SANDBOX_END();
}

// [DR-1.0.1 #252] OM-18: a port's steps around its screen (TA-1.0.1.6 §4.6, CP_165 C-2): at
// port_screen each of DOCK1's rectangles is the bare panel (the panel's redraw before the log's
// entry paints opsf over DOCK and draws the chain up to the panel: the audit's DEL-25058379 leaves
// DOCK's buttons there, as OM-16's ref_chain draws them); one step after A (OM-15's planet 1 and
// ship), the orbit still open, the dispatcher is reset (default id -1, no active control, state 0:
// DEL-91bc8534 leaves A's dispatch's default id) and the frame's update has presented the screen
// (DOCK1's rectangles of g_screen the target's, DOCK drawn again after the port: DEL-5cc462da
// presents nothing).
static bool om18_reset;
static bool om18_bounds; // [DR-1.0.1 #288]
static uint8_t om18_screen[W * H], om18_target[W * H];
static void om18_record(void)
{
    om18_reset = g_gui_default_id == -1 && g_gui_active == NULL && g_gui_state == 0;
    // [DR-1.0.1 #288] The bounds against the chain's (the panel's and DOCK1's), then put back.
    int16_t b[4] = {g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2, g_gui_bounds_y2};
    gui_list_bounds(g_screen_buttons);
    om18_bounds = b[0] == g_gui_bounds_x1 && b[1] == g_gui_bounds_y1 && b[2] == g_gui_bounds_x2 &&
                  b[3] == g_gui_bounds_y2;
    g_gui_bounds_x1 = b[0];
    g_gui_bounds_y1 = b[1];
    g_gui_bounds_x2 = b[2];
    g_gui_bounds_y2 = b[3];
    memcpy(om18_screen, g_screen, sizeof om18_screen);
    memcpy(om18_target, tgt->bits, sizeof om18_target);
}

UTEST(menus, OM_18_port_steps)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    g_world.game.ship.tonnage = 39;
    g_world.game.ship.party = 1;
    g_party.crew_alive = 70;
    enum { RECTS = 8 };
    int16_t rx[RECTS], ry[RECTS], rw[RECTS], rh[RECTS];
    int n = 0;
    GADGET *dock = btn_load("dock1");
    ASSERT_TRUE(dock != NULL);
    for (GADGET *g = dock; g != NULL && n < RECTS; g = g->next, n++) {
        rx[n] = g->x;
        ry[n] = g->y;
        rw[n] = g->w;
        rh[n] = g->h;
    }
    gui_controls_free(dock);
    ASSERT_EQ(4, n);
    live_before = mem_test_live();
    om18_reset = false;
    om18_bounds = false; // [DR-1.0.1 #288]
    memset(om18_screen, 0, sizeof om18_screen);
    memset(om18_target, 0xFF, sizeof om18_target);
    memset(om18_pic, 0, sizeof om18_pic);
    at_key(1, SC_A);
    port_keys(3); // [DR-1.0.1 #267] [DR-1.0.1 #268] the port's
    at_call(6, om18_record);
    at_key(7, SC_ESC);
    orbit_go(1);
    ASSERT_EQ(1, hk.ports);
    EXPECT_TRUE(om18_reset);
    // [DR-1.0.1 #288] The orbit's reset after the port took DOCK1's bounds (the audit's
    // DEL-91bc8534 keeps the port's end's, with the port's buttons).
    EXPECT_TRUE(om18_bounds);
    static uint8_t bare[W * H];
    fill_spat(ref);
    ref_panel(NULL);
    memcpy(bare, ref->bits, sizeof bare);
    ref_chain("dock1");
    int differs = 0;
    int wrong = 0;
    int unpresented = 0;
    for (int i = 0; i < n; i++) {
        for (int y = ry[i]; y < ry[i] + rh[i] && y < H; y++) {
            for (int x = rx[i]; x < rx[i] + rw[i] && x < W; x++) {
                int at = y * W + x;
                differs += ref->bits[at] != bare[at];
                wrong += om18_pic[at] != bare[at];
                unpresented += om18_screen[at] != om18_target[at];
            }
        }
    }
    EXPECT_GT(differs, 0);
    EXPECT_EQ(0, wrong);
    EXPECT_EQ(0, unpresented);
    SANDBOX_END();
}

// [DR-1.0.1 #252] OM-19: the planet's name at its full width, without a NUL, all in the line and
// no more (the copy NUL-ended after the field: the audit's DEL-7c372ec0 leaves the byte after it
// unset).
UTEST(menus, OM_19_full_planet_name)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    enum { NAME = sizeof g_world.dgroup.planets[0].name };
    char name[NAME + 1];
    for (size_t i = 0; i < NAME; i++) {
        name[i] = (char)('A' + i % 26);
    }
    name[NAME] = '\0';
    memcpy(g_world.dgroup.planets[3].name, name, NAME);
    char captain[sizeof g_party.crew[0].name + 1];
    memcpy(captain, g_party.crew[0].name, sizeof g_party.crew[0].name);
    captain[sizeof g_party.crew[0].name] = '\0';
    at_key(1, SC_L);
    orbit_go(3);
    char line[LOG_NAME];
    snprintf(line, sizeof line, "line: %s, now orbiting %s.", captain, name);
    ASSERT_GT(N(log_n), N(0));
    EXPECT_STREQ(line, log_names[0]);
    SANDBOX_END();
}

// [DR-1.0.1 #171] OM-16: a port draws DOCK again after its screen (TA-1.0.1.6 §4.6, CP_165 C-2):
// the port's panel redraw cuts the chain after the panel and paints opsf over DOCK's buttons, so
// one step after A (OM-15's planet 1 and ship), the orbit still open, each of DOCK1's rectangles
// (read from DOCK1.BTN) is DOCK1's button over the panel (ref_panel, ref_chain), not the bare
// panel (the audit's DEL-766a8c83 leaves the bare panel there).
static uint8_t om16_pic[W * H];
static void om16_record(void) { memcpy(om16_pic, tgt->bits, sizeof om16_pic); }

UTEST(menus, OM_16_dock_after_port)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    enum { RECTS = 8 };
    int16_t rx[RECTS], ry[RECTS], rw[RECTS], rh[RECTS];
    int n = 0;
    GADGET *dock = btn_load("dock1");
    ASSERT_TRUE(dock != NULL);
    for (GADGET *g = dock; g != NULL && n < RECTS; g = g->next, n++) {
        rx[n] = g->x;
        ry[n] = g->y;
        rw[n] = g->w;
        rh[n] = g->h;
    }
    gui_controls_free(dock);
    ASSERT_EQ(4, n); // H, A, R, L (OM-4)
    live_before = mem_test_live();
    g_world.game.ship.tonnage = 39;
    g_world.game.ship.party = 1;
    g_party.crew_alive = 70;
    memset(om16_pic, 0, sizeof om16_pic);
    at_key(1, SC_A);
    port_keys(3); // [DR-1.0.1 #267] [DR-1.0.1 #268] the port's
    at_call(6, om16_record);
    at_key(7, SC_ESC);
    orbit_go(1);
    ASSERT_EQ(1, hk.ports);
    static uint8_t bare[W * H];
    fill_spat(ref);
    ref_panel(NULL);
    memcpy(bare, ref->bits, sizeof bare);
    ref_chain("dock1");
    int differs = 0;
    for (int i = 0; i < n; i++) {
        for (int y = ry[i]; y < ry[i] + rh[i] && y < H; y++) {
            for (int x = rx[i]; x < rx[i] + rw[i] && x < W; x++) {
                int at = y * W + x;
                differs += ref->bits[at] != bare[at];
                if (om16_pic[at] != ref->bits[at]) {
                    fprintf(stderr, "DOCK1 %d: (%d, %d) is %02Xh, want %02Xh\n", i, x, y,
                            om16_pic[at], ref->bits[at]);
                    ASSERT_TRUE(false);
                }
            }
        }
    }
    EXPECT_GT(differs, 0); // DOCK1's buttons are not the panel's pixels
    SANDBOX_END();
}

// [DR-1.0.1 #171] OM-12: the refusals' boxes are centred, unmoved: while each is open the
// dispatcher's bounds are its OK button at (144, 100), C3 gui_box_open's (159 - half + dx) + half -
// 0Fh and (99 - 16h + dy) + 17h for dx = dy = 0 (the audit's CONST-8c6b4504, -fac180e1, -9abf96a8).
static int16_t om12_bounds[2];
static void om12_record(void)
{
    om12_bounds[0] = g_gui_bounds_x1;
    om12_bounds[1] = g_gui_bounds_y1;
}

UTEST(menus, OM_12_refusal_box_centred)
{
    SANDBOX_CASE();
    static const uint8_t types[2] = {0xFF, 0xFE};
    for (size_t i = 0; i < COUNT(types); i++) {
        ASSERT_TRUE(orbit_begin());
        g_world.game.ship.type = types[i];
        g_world.game.ship.helm = 0;
        om12_bounds[0] = om12_bounds[1] = -1;
        at_key(1, SC_L);
        at_call(2, om12_record);
        at_key(2, SC_ENTER);
        at_key(4, SC_ESC);
        orbit_go(3);
        EXPECT_EQ(N(2), N(log_n));
        EXPECT_EQ(N(144), N(om12_bounds[0]));
        EXPECT_EQ(N(100), N(om12_bounds[1]));
        SANDBOX_END();
    }
}

// OM-2: L without a ship (type FFh), and with type FEh and helm 0: the box, the menu still open
// until the ESC.
UTEST(menus, OM_2_leave_refused)
{
    SANDBOX_CASE();
    static const struct {
        uint8_t type, helm;
        const char *box;
    } rows[2] = {{0xFF, 1, "box: YOU DON'T HAVE A SHIP!"},
                 {0xFE, 0, "box: YOUR SHIP HAS NO HELM!"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(orbit_begin());
        g_world.game.ship.type = rows[i].type;
        g_world.game.ship.helm = rows[i].helm;
        at_key(1, SC_L);
        at_key(2, SC_ENTER);
        at_key(4, SC_ESC);
        orbit_go(3);
        const char *want[2] = {"line: CAPT, now orbiting KARPRI.", rows[i].box};
        EXPECT_TRUE(log_is(want, 2));
        EXPECT_GE(N(now_ns), N(open_at + 4 * STEP));
        EXPECT_TRUE(g_panel_last_button->next == prev_next);
        EXPECT_EQ(N(live_before), N(mem_test_live()));
        SANDBOX_END();
    }
}

// OM-3: R with tonnage 39, 40, 310 for 70, 70 and 1 living crew (air 59, 60 and the 16-bit
// -32676): 1 month and 29 days, 2 and 0, -1089 and -6, in 14h; without a ship the box.
UTEST(menus, OM_3_air)
{
    SANDBOX_CASE();
    static const struct {
        int16_t tonnage, crew;
        const char *line;
    } rows[3] = {{39, 70, "CAPT, AIR REPLENISHED. WE HAVE ENOUGH FOR 1 MONTHS, AND 29 DAYS."},
                 {40, 70, "CAPT, AIR REPLENISHED. WE HAVE ENOUGH FOR 2 MONTHS, AND 0 DAYS."},
                 {310, 1, "CAPT, AIR REPLENISHED. WE HAVE ENOUGH FOR -1089 MONTHS, AND -6 DAYS."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(orbit_begin());
        g_world.game.ship.tonnage = rows[i].tonnage;
        g_world.game.ship.party = 1;
        g_party.crew_alive = rows[i].crew;
        at_key(1, SC_R);
        at_key(3, SC_ESC);
        orbit_go(3);
        char line[LOG_NAME];
        snprintf(line, sizeof line, "line: %s", rows[i].line);
        const char *want[2] = {"line: CAPT, now orbiting KARPRI.", line};
        EXPECT_TRUE(log_is(want, 2));
        EXPECT_EQ(N(0x14), N(line_color(rows[i].line)));
        SANDBOX_END();
    }
    ASSERT_TRUE(orbit_begin());
    g_world.game.ship.type = 0xFF;
    at_key(1, SC_R);
    at_key(2, SC_ENTER);
    at_key(4, SC_ESC);
    orbit_go(3);
    static const char *const want[2] = {"line: CAPT, now orbiting KARPRI.",
                                        "box: YOU DON'T HAVE A SHIP!"};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_GE(N(now_ns), N(open_at + 4 * STEP));
    SANDBOX_END();
}

static void om4_append(void)
{
    append_group = 100;
    append_id = 24;
    append_key = 'Y';
    chain_append();
    append_id = 25;
    append_key = 'Z';
    chain_append();
}

// OM-4: planet 1 (DOCK1: H 20, A 21, R 22, L 23; 2 ports from 20): A (k -1) the port: the log's
// entry ": DOCKED AT COLIAR.", the button 1 and slot 0 (the stub's), song 4 at port_screen and 1
// after, DOCK1 chained again after the hook re-chained NSPACE, then the air line; R (k 0) the air
// line alone; appended group-100 ids 24 (k 2: the port with button 4) and 25 (k 3: nothing); ESC.
// [DR-1.0.1 #221] The real log (CP_221 MN-1): each port's entry, the date, the begin, the text,
// then after the port the line end and the end; the hook sets day 31 at the first port, so the
// second entry is dated "2nd of FEB, 1992"; CAPLOG.LOG the two entries, the second appended.
// [DR-1.0.1 #247] port_slot_index is ported (CP_247 OM-4): the log's 15 entries without it; the
// slot at each port_screen 2 (port 21) and 0 (port 24, absent).
// [DR-1.0.1 #267] port_screen is ported (CP_267 §4): port 21's screen runs taxes_pay, taxes_assess
// and, at its ESC (step 3), crew_wages_pay, where the hook sets day 31; port 24 has no PRT, so the
// observations at taxes_pay are port 21's alone; the later steps move two on.
// [DR-1.0.1 #268] The three are ported (CP_268 §4): port 21's arrival box (ESC at step 3: the
// entry's 30 pays) and its thanks (Enter at 4), day 31 by a timed call in its screen (step 5), its
// leave (ESC at 6); the thanks in the log in place of the three names; the later steps three on.
// [DR-1.0.1 #375] CP_375 OM-1 (D-4 c): run with music off, then on: no call at all; then at port
// 21's observation inside port_screen one stop, and after the run four, two for each port (21
// and 24); the rest the same either way.
static void om4_day(void) { g_world.dgroup.day = 31; }

static void om4_run(int *utest_result, uint8_t music)
{
    ASSERT_TRUE(orbit_begin());
    g_prefs.music = music; // [DR-1.0.1 #375] and the set-up's lib_init's init left out
    g_rec_n = 0;
    g_world.game.ship.tonnage = 39;
    g_world.game.ship.party = 1;
    g_party.crew_alive = 70;
    hk.rechain_at_port = true;
    at_key(1, SC_A);
    at_key(3, SC_ESC); // [DR-1.0.1 #267] [DR-1.0.1 #268] the port's: its box, its thanks
    at_key(4, SC_ENTER);
    at_call(5, om4_day); // [DR-1.0.1 #221] [DR-1.0.1 #268]
    at_key(6, SC_ESC);
    at_key(8, SC_R);
    at_call(9, om4_append);
    at_key(10, SC_Y);
    at_key(12, SC_Z);
    at_key(14, SC_ESC);
    orbit_go(1);
    // [DR-1.0.1 #221] The log's events in place of the three stub names (CP_221 MN-1).
    // [DR-1.0.1 #247] 15 without port_slot_index. [DR-1.0.1 #267] Port 21's screen in place of
    // port_screen's stub, port 24's (no PRT) nothing: 16 (CP_267 §4). [DR-1.0.1 #268] Its thanks
    // in place of the three names: 14 (CP_268 §4).
    static const char *const want[14] = {
        "line: CAPT, now orbiting COLIAR.",
        "log: 1st of JAN, 1992",
        "log begin",
        "log: : DOCKED AT COLIAR.",
        "box: THANK YOU FOR PAYING YOUR TAXES.",
        "log: \n",
        "log end",
        "line: CAPT, AIR REPLENISHED. WE HAVE ENOUGH FOR 1 MONTHS, AND 29 DAYS.*2",
        "log: 2nd of FEB, 1992",
        "log begin",
        "log: : DOCKED AT COLIAR.",
        "log: \n",
        "log end",
        "line: CAPT, AIR REPLENISHED. WE HAVE ENOUGH FOR 1 MONTHS, AND 29 DAYS."};
    EXPECT_TRUE(LOG_IS(want));
    // [DR-1.0.1 #221] Two distinct entries in CAPLOG.LOG, the second appended; no CAPLOG.TMP.
    {
        static const char log_want[] = "1st of JAN, 1992: DOCKED AT COLIAR.\n"
                                       "2nd of FEB, 1992: DOCKED AT COLIAR.\n";
        char path[1100];
        snprintf(path, sizeof path, "%s/CAPLOG.LOG", orbit_dir);
        size_t n = 0;
        uint8_t *got = host_load_file(path, &n);
        ASSERT_TRUE(got != NULL);
        EXPECT_EQ(N(sizeof log_want - 1), N(n));
        EXPECT_TRUE(n == sizeof log_want - 1 && memcmp(got, log_want, n) == 0);
        host_free(got);
        EXPECT_NE(N(0), N(files_access("caplog.tmp", 0)));
        EXPECT_EQ(N(0), N(g_world.game.log_depth));
    }
    // [DR-1.0.1 #267] One port reaches taxes_pay; port 24's observations go (CP_267 §4).
    ASSERT_EQ(1, hk.ports);
    EXPECT_EQ(N(4), N(hk.song_at_port[0]));
    EXPECT_EQ(N(1), N(hk.button_at_port[0]));
    // [DR-1.0.1 #247]
    EXPECT_EQ(N(2), N(hk.slot_at_port[0]));
    // [DR-1.0.1 #265] The entry's 30 at the first port (CP_265 OM-4): [DR-1.0.1 #268] its effect,
    // the prefilled 1 paid (CP_268 §4).
    EXPECT_TRUE(hk.paid_at_port[0]);
    EXPECT_EQ(N(999), N(g_party.crew[0].gold));
    EXPECT_EQ(N(1), N(g_world.dgroup.travel_song));
    EXPECT_EQ(N(0), N(g_world.dgroup.dock_port_slot));
    ASSERT_EQ(3, hk.airs);
    static const int lens[3] = {4, 4, 6}; // DOCK1's four, then with the two appended
    for (int i = 0; i < 3; i++) {
        EXPECT_TRUE(hk.next_at_air[i] != NULL && hk.next_at_air[i] != prev_next);
        EXPECT_EQ(N(20), N(hk.id_at_air[i]));
        EXPECT_EQ(N(lens[i]), N(hk.len_at_air[i]));
    }
    EXPECT_GE(N(now_ns), N(open_at + 14 * STEP)); // [DR-1.0.1 #267] [DR-1.0.1 #268]
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    // [DR-1.0.1 #375] CP_375 OM-1.
    EXPECT_STREQ(music != 0 ? "stop" : "", rec_slice(0, hk.rec_at_port[0]));
    EXPECT_STREQ(music != 0 ? "stop stop stop stop" : "", rec_text());
    SANDBOX_END();
}

UTEST(menus, OM_4_ports)
{
    SANDBOX_CASE();
    om4_run(utest_result, 0);
    om4_run(utest_result, 1); // [DR-1.0.1 #375]
}

// [DR-1.0.1 #265] OM-17a (CP_265): planet 1, OM-4's ship (tonnage 39, party 1, 70 living crew):
// A, then ESC: one port_screen, its esc_result the entry's 30 (wildspace_view_frame's dust loop;
// not 29 or 31). [DR-1.0.1 #268] Its effect (CP_268 §4): the arrival box's ESC pays the prefilled
// 1 (a 0 would confiscate), gold 999.
UTEST(menus, OM_17a_entry_value)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    g_world.game.ship.tonnage = 39;
    g_world.game.ship.party = 1;
    g_party.crew_alive = 70;
    at_key(1, SC_A);
    port_keys(3); // [DR-1.0.1 #267] [DR-1.0.1 #268] the port's
    at_key(7, SC_ESC);
    orbit_go(1);
    ASSERT_EQ(1, hk.ports);
    EXPECT_TRUE(hk.paid_at_port[0]); // [DR-1.0.1 #268]
    EXPECT_EQ(N(999), N(g_party.crew[0].gold));
    SANDBOX_END();
}

// [DR-1.0.1 #265] OM-17b (CP_265): tonnage 40, 70 living crew (air 60): R (2 months), then A,
// whose hook sets tonnage 310 and 1 living crew, so its refill gives air -32676, then H, then ESC:
// two ports, 2 (REPLENISH's months), then -1089 (the refill's months, air / 30 signed; an unsigned
// division gives 1095): the last write reaches the call.
// [DR-1.0.1 #268] Each value by its effect (CP_268 §4): tonnage 10 (air 15: 0 months), so A's
// arrival box's ESC gives 0 and confiscates (its box, Enter), the debt kept shows the TAXES box
// (ESC), then the port's ESC; at the confiscation's box the subscriber sets tonnage 310, 1 living
// crew and gold 1000, so H's arrival gets the refill's -1089 and pays (ESC, Enter, ESC).
UTEST(menus, OM_17b_air_values)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    g_world.game.ship.tonnage = 10;
    g_world.game.ship.party = 1;
    g_party.crew_alive = 70;
    hk.air_low_at_port = true;
    at_key(1, SC_R);
    at_key(3, SC_A);
    at_key(5, SC_ESC); // [DR-1.0.1 #268] the arrival's 0: confiscated
    at_key(6, SC_ENTER);
    at_key(7, SC_ESC); // the TAXES box
    at_key(8, SC_ESC); // the port's
    at_key(10, SC_H);
    port_keys(12);
    at_key(16, SC_ESC);
    orbit_go(1);
    ASSERT_EQ(2, hk.ports);
    EXPECT_FALSE(hk.paid_at_port[0]);
    EXPECT_TRUE(hk.paid_at_port[1]);
    EXPECT_EQ(N(999), N(g_party.crew[0].gold));
    EXPECT_EQ(N(-32676), N(g_world.game.ship.air));
    EXPECT_EQ(N(1), N(hk.button_at_port[0])); // A: DOCK1's second port button
    EXPECT_EQ(N(0), N(hk.button_at_port[1])); // H: its first
    SANDBOX_END();
}

// [DR-1.0.1 #265] OM-17c (CP_265): no ship (type FFh, OM-3's): R and its box, L and its box; then
// a timed call gives OM-4's ship back (a port's refill reaches air_replenish, which has no ship
// type FFh), and A and ESC: the refusals write nothing, so the port gets the entry's 30.
// [DR-1.0.1 #268] Its effect: the prefilled 1 paid (CP_268 §4).
static void om17c_ship(void)
{
    g_world.game.ship.type = 0;
    g_world.game.ship.tonnage = 39;
    g_world.game.ship.party = 1;
    g_party.crew_alive = 70;
}

UTEST(menus, OM_17c_refusals_keep)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    g_world.game.ship.type = 0xFF;
    at_key(1, SC_R);
    at_key(2, SC_ENTER);
    at_key(4, SC_L);
    at_key(5, SC_ENTER);
    at_call(7, om17c_ship);
    at_key(8, SC_A);
    port_keys(10); // [DR-1.0.1 #267] [DR-1.0.1 #268] the port's
    at_key(14, SC_ESC);
    orbit_go(1);
    int boxes = 0;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        boxes += is(log_names[i], "box: YOU DON'T HAVE A SHIP!") ? log_reps[i] : 0;
    }
    EXPECT_EQ(2, boxes);
    ASSERT_EQ(1, hk.ports);
    EXPECT_TRUE(hk.paid_at_port[0]); // [DR-1.0.1 #268]
    EXPECT_EQ(N(999), N(g_party.crew[0].gold));
    SANDBOX_END();
}

// [DR-1.0.1 #247] SL-1 (CP_247 F-3): port_slot_index of the six ports 10, 20, 21, 30, 60, 70 is
// 0-5; of 0, the neighbours, 80, 127, -1 and -128 (bytes FFh and 80h, unsigned) 0; the state and
// the stream kept, no hook entry.
UTEST(menus, SL_1_port_slot)
{
    static World w_before;
    static PARTY p_before;
    static Sf3SceneState s_before;
    log_n = 0;
    memcpy(&w_before, &g_world, sizeof w_before);
    memcpy(&p_before, &g_party, sizeof p_before);
    memcpy(&s_before, &g_sf3, sizeof s_before);
    const uint32_t seed = g_rand.seed;
    static const int8_t ports[6] = {10, 20, 21, 30, 60, 70};
    for (int i = 0; i < 6; i++) {
        EXPECT_EQ(N(i), N(port_slot_index(ports[i])));
    }
    static const int8_t none[] = {0, 9, 11, 19, 22, 24, 31, 59, 61, 69, 71, 80, 127, -1, -128};
    for (size_t i = 0; i < sizeof none; i++) {
        EXPECT_EQ(N(0), N(port_slot_index(none[i])));
    }
    EXPECT_EQ(0, memcmp(&w_before, &g_world, sizeof w_before));
    EXPECT_EQ(0, memcmp(&p_before, &g_party, sizeof p_before));
    EXPECT_EQ(0, memcmp(&s_before, &g_sf3, sizeof s_before));
    EXPECT_EQ(N(seed), N(g_rand.seed));
    EXPECT_EQ(N(0), N(log_n));
}

static void om5_state(void)
{
    g_gui_state = 2;
    GADGET *g = g_panel_last_button->next;
    g_gui_active = g != NULL ? g->next : NULL; // DOCK3's LEAVE ORBIT (21)
}

// OM-5: ESC and a right release leave (without a ship too); Z stays until the ESC; g_gui_state 2
// with LEAVE ORBIT active and no event leaves in that frame; neither stays until the ESC.
UTEST(menus, OM_5_closing)
{
    SANDBOX_CASE();
    for (int row = 0; row < 2; row++) {
        ASSERT_TRUE(orbit_begin());
        g_world.game.ship.type = 0xFF;
        if (row == 0) {
            at_key(1, SC_ESC);
        } else {
            at_mouse(STEP, 1, false, 10, 10);
        }
        at_key(4, SC_ESC);
        orbit_go(3);
        EXPECT_LT(N(now_ns), N(open_at + 4 * STEP));
        EXPECT_EQ(N(1), N(log_n));
        EXPECT_TRUE(g_panel_last_button->next == prev_next);
        SANDBOX_END();
    }
    ASSERT_TRUE(orbit_begin());
    at_key(1, SC_Z);
    at_key(3, SC_ESC);
    orbit_go(3);
    EXPECT_GE(N(now_ns), N(open_at + 3 * STEP));
    EXPECT_EQ(N(1), N(log_n));
    SANDBOX_END();

    ASSERT_TRUE(orbit_begin());
    at_call(0, om5_state);
    at_key(3, SC_ESC);
    orbit_go(3);
    EXPECT_LT(N(now_ns), N(open_at + STEP));
    SANDBOX_END();

    ASSERT_TRUE(orbit_begin());
    at_key(3, SC_ESC);
    orbit_go(3);
    EXPECT_GE(N(now_ns), N(open_at + 3 * STEP));
    SANDBOX_END();
}

// OM-6's records: the chain after the panel after each nested sysmenu_run, its first id and
// length.
static GADGET *om6_next[2];
static int16_t om6_id[2];
static int om6_len[2];
static void om6_record(int i)
{
    om6_next[i] = g_panel_last_button->next;
    om6_id[i] = om6_next[i] != NULL ? om6_next[i]->id : -1;
    om6_len[i] = chain_len(om6_next[i]);
}
static void om6_first(void) { om6_record(0); }
static void om6_second(void) { om6_record(1); }

// OM-6: F1 in orbit (docked): the box; F2: ship_menu ([DR-1.0.1 #238] the real SHIP menu, left by
// ESC at a step of its own: CP_238 MN-3); DOCK3 after the panel again after each (the nested
// restore); then L leaves.
UTEST(menus, OM_6_nested)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    om6_next[0] = NULL;
    om6_next[1] = NULL;
    at_key(1, SC_F1);
    at_key(2, SC_ENTER);
    at_call(3, om6_first);
    at_key(4, SC_F2);
    at_key(5, SC_ESC); // [DR-1.0.1 #238]
    at_call(6, om6_second);
    at_key(7, SC_L);
    at_key(9, SC_ESC);
    orbit_go(3);
    static const char *const want[2] = {"line: CAPT, now orbiting KARPRI.",
                                        "box: MAY NOT SAVE/LOAD WHEN DOCKED."};
    EXPECT_TRUE(LOG_IS(want));
    for (int i = 0; i < 2; i++) {
        EXPECT_TRUE(om6_next[i] != NULL && om6_next[i] != prev_next);
        EXPECT_EQ(N(20), N(om6_id[i]));
        EXPECT_EQ(N(2), N(om6_len[i]));
    }
    EXPECT_LT(N(now_ns), N(open_at + 9 * STEP)); // [DR-1.0.1 #238]
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END();
}

// OM-7: quit_to_dos 1: opened and closed with no pass (a key pushed before the call still unread);
// 0 with L: OM-1's leave.
UTEST(menus, OM_7_quit)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    g_sf3.quit_to_dos = 1;
    HostInput make = {HOST_KEY, SC_A, false, true, 0, 0, 0, 0};
    ASSERT_TRUE(host_push_input(&make));
    orbit_go(3);
    static const char *const want[1] = {"line: CAPT, now orbiting KARPRI."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_TRUE(key_read());
    EXPECT_TRUE(g_panel_last_button->next == prev_next);
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    SANDBOX_END();

    ASSERT_TRUE(orbit_begin());
    at_key(1, SC_L);
    at_key(3, SC_ESC);
    orbit_go(3);
    EXPECT_LT(N(now_ns), N(open_at + 3 * STEP));
    EXPECT_GE(N(now_ns), N(open_at + STEP));
    SANDBOX_END();
}

// OM-8: planet images [0] and [7] loaded: freed at the entry (before the line); [2] loaded at
// port_screen kept after (planet_images_free(1)).
UTEST(menus, OM_8_planet_images)
{
    SANDBOX_CASE();
    ASSERT_TRUE(orbit_begin());
    g_sf3.planet_images[0] = block();
    g_sf3.planet_images[7] = block();
    size_t live = mem_test_live();
    g_world.game.ship.tonnage = 39;
    g_world.game.ship.party = 1;
    g_party.crew_alive = 70;
    hk.planet2_at_port = true;
    at_key(1, SC_A);
    port_keys(3); // [DR-1.0.1 #267] [DR-1.0.1 #268] the port's
    at_key(7, SC_ESC);
    orbit_go(1);
    ASSERT_TRUE(hk.orbit_seen);
    EXPECT_TRUE(hk.images_at_orbit[0] == NULL);
    EXPECT_TRUE(hk.images_at_orbit[7] == NULL);
    EXPECT_EQ(N(1), N(hk.ports));
    EXPECT_TRUE(g_sf3.planet_images[2] != NULL);
    EXPECT_TRUE(g_sf3.planet_images[0] == NULL);
    EXPECT_EQ(N(live - 2 + 1), N(mem_test_live()));
    SANDBOX_END();
}

// OM-9: planets 0 and 7, L (DOCK0's 22, DOCK7's 21): DOCK0's three and DOCK7's two opened; each
// left.
UTEST(menus, OM_9_bounds)
{
    SANDBOX_CASE();
    static const struct {
        int16_t planet;
        int len;
        const char *line;
    } rows[2] = {{0, 3, "line: CAPT, now orbiting ANADIA."},
                 {7, 2, "line: CAPT, now orbiting H'CATHA."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(orbit_begin());
        at_key(1, SC_L);
        at_key(3, SC_ESC);
        orbit_go(rows[i].planet);
        const char *want[1] = {rows[i].line};
        EXPECT_TRUE(log_is(want, 1));
        EXPECT_GE(chain_find_len(rows[i].len, 0), 0);
        EXPECT_LT(N(now_ns), N(open_at + 3 * STEP));
        EXPECT_TRUE(g_panel_last_button->next == prev_next);
        EXPECT_EQ(N(live_before), N(mem_test_live()));
        SANDBOX_END();
    }
}

// ------------------------------------------------------------- PF: planet_images_free

static World pf_w;
static Sf3SceneState pf_s;
static size_t pf_live; // the blocks after the plain start

// PF's start: the plain start, a local World and scene state, the globals' slots a sentinel each.
static void pf_begin(uint8_t count)
{
    plain_begin();
    pf_live = mem_test_live();
    memset(&pf_w, 0, sizeof pf_w);
    memset(&pf_s, 0, sizeof pf_s);
    pf_w.dgroup.planet_count = count;
    g_world.dgroup.planet_count = 8;
    for (int i = 0; i < 8; i++) {
        g_sf3.planet_images[i] = block();
    }
}

static void pf_end(int *utest_result)
{
    for (int i = 0; i < 8; i++) {
        EXPECT_TRUE(g_sf3.planet_images[i] != NULL);
        mem_free(g_sf3.planet_images[i], NULL);
        g_sf3.planet_images[i] = NULL;
        mem_free(pf_s.planet_images[i], NULL);
        pf_s.planet_images[i] = NULL;
    }
    EXPECT_EQ(N(pf_live), N(mem_test_live()));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
}

// PF-1: count 3, [0], [2], [3] loaded, [1] NULL, keep 0: [0] and [2] freed and NULL, [3] kept, the
// globals untouched.
UTEST(menus, PF_1_walk)
{
    pf_begin(3);
    pf_s.planet_images[0] = block();
    pf_s.planet_images[2] = block();
    pf_s.planet_images[3] = block();
    uint8_t *three = pf_s.planet_images[3];
    size_t live = mem_test_live();
    planet_images_free(&pf_w, &pf_s, 0);
    EXPECT_TRUE(pf_s.planet_images[0] == NULL);
    EXPECT_TRUE(pf_s.planet_images[1] == NULL);
    EXPECT_TRUE(pf_s.planet_images[2] == NULL);
    EXPECT_TRUE(pf_s.planet_images[3] == three);
    EXPECT_EQ(N(live - 2), N(mem_test_live()));
    pf_end(utest_result);
}

// PF-2: keep 1 and -1: nothing freed.
UTEST(menus, PF_2_keep)
{
    static const int16_t keeps[2] = {1, -1};
    for (size_t i = 0; i < COUNT(keeps); i++) {
        pf_begin(8);
        pf_s.planet_images[0] = block();
        pf_s.planet_images[7] = block();
        size_t live = mem_test_live();
        planet_images_free(&pf_w, &pf_s, keeps[i]);
        EXPECT_TRUE(pf_s.planet_images[0] != NULL);
        EXPECT_TRUE(pf_s.planet_images[7] != NULL);
        EXPECT_EQ(N(live), N(mem_test_live()));
        pf_end(utest_result);
    }
}

// PF-3: count 0: nothing; count 8 with all eight: all freed, [7] the last.
UTEST(menus, PF_3_counts)
{
    pf_begin(0);
    pf_s.planet_images[0] = block();
    size_t live = mem_test_live();
    planet_images_free(&pf_w, &pf_s, 0);
    EXPECT_TRUE(pf_s.planet_images[0] != NULL);
    EXPECT_EQ(N(live), N(mem_test_live()));
    pf_end(utest_result);

    pf_begin(8);
    for (int i = 0; i < 8; i++) {
        pf_s.planet_images[i] = block();
    }
    live = mem_test_live();
    planet_images_free(&pf_w, &pf_s, 0);
    for (int i = 0; i < 8; i++) {
        EXPECT_TRUE(pf_s.planet_images[i] == NULL);
    }
    EXPECT_EQ(N(live - 8), N(mem_test_live()));
    pf_end(utest_result);
}

#else

// ------------------------------------------------- suite menus_exit: one process for each case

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

// The plain exits' panel: one crafted control as the panel's last.
static GADGET x_panel;

static void plain_exit_begin(void)
{
    plain_begin();
    shutdown_init();
    memset(&x_panel, 0, sizeof x_panel);
    g_panel_last_button = &x_panel;
    g_screen_buttons = &x_panel;
    memset(save_sf, 0xEE, sizeof save_sf);
    memset(save_op, 0xEE, sizeof save_op);
    g_save_buffer = save_sf;
    g_sf3.save_op_buffer = save_op;
}

// X-1: sysmenu_run without a panel.
UTEST(menus_exit, X_1_no_panel)
{
    (void)utest_result;
    plain_exit_begin();
    g_panel_last_button = NULL;
    mark("X-1");
    sysmenu_run(0);
    fatal_returned();
}

// X-2: sysmenu_run without g_save_buffer.
UTEST(menus_exit, X_2_no_save_buffer)
{
    (void)utest_result;
    plain_exit_begin();
    g_save_buffer = NULL;
    mark("X-2");
    sysmenu_run(0);
    fatal_returned();
}

// X-3: sysmenu_run without save_op_buffer.
UTEST(menus_exit, X_3_no_op_buffer)
{
    (void)utest_result;
    plain_exit_begin();
    g_sf3.save_op_buffer = NULL;
    mark("X-3");
    sysmenu_run(0);
    fatal_returned();
}

// X-4: planet_orbit_menu(8).
UTEST(menus_exit, X_4_planet_8)
{
    (void)utest_result;
    plain_exit_begin();
    mark("X-4");
    planet_orbit_menu(8);
    fatal_returned();
}

// X-5: planet_orbit_menu(-1).
UTEST(menus_exit, X_5_planet_minus_1)
{
    (void)utest_result;
    plain_exit_begin();
    mark("X-5");
    planet_orbit_menu(-1);
    fatal_returned();
}

// X-6: planet_orbit_menu(3) without a panel (after the line and the palette's copy).
UTEST(menus_exit, X_6_orbit_no_panel)
{
    (void)utest_result;
    plain_exit_begin();
    g_panel_last_button = NULL;
    mark("X-6");
    planet_orbit_menu(3);
    fatal_returned();
}

// X-7: planet_images_free with a planet count of 9.
UTEST(menus_exit, X_7_count_9)
{
    (void)utest_result;
    plain_exit_begin();
    static World w;
    static Sf3SceneState s;
    w.dgroup.planet_count = 9;
    mark("X-7");
    planet_images_free(&w, &s, 0);
    fatal_returned();
}

// X-8 (sandbox): in combat, picture 200: SHP200S0 is no file, the original's error_exit(105h).
UTEST(menus_exit, X_8_picture_200)
{
    (void)utest_result;
    sandbox_or_skip();
    g_world.dgroup.combat_state = 1;
    g_world.game.enemy.picture = 200;
    mark("X-8");
    sysmenu_run(0);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_menus: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
