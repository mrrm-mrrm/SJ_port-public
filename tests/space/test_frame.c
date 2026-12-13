// [DR-1.0.1 #152] [DR-1.0.1 #159] [DR-1.0.1 #160] [DR-1.0.1 #161] [DR-1.0.1 #163] [DR-1.0.1 #164]
// [DR-1.0.1 #165] [DR-1.0.1 #167] [DR-1.0.1 #221] [DR-1.0.1 #225] [DR-1.0.1 #229]
// [DR-1.0.1 #230] [DR-1.0.1 #231] [DR-1.0.1 #232] [DR-1.0.1 #233] [DR-1.0.1 #235]
// [DR-1.0.1 #345] space.frame
// (TA-1.0.1.6 §4.1,
// §4.3, §4.6, §8, AD-5, AD-8; GD-1.0.1 PD-19, RL-1, RL-4; coding plan CP_152 §4): game/space's
// wildspace_view_frame (SJ_decomp src/sf3/CODE_04E5.c and SF3's disassembly;
// docs/game/sf3-travel.md "The view: wildspace_view_frame", "Quirks"; docs/game/sf3-crew.md "The
// button panels"; docs/platform/input.md, the key codes).
//
// Every case starts from the program image of every module the frame touches (begin), in virtual
// time on a fixed clock, with the identity font for every font and a 320 x 200 target current
// without an erase buffer, then space_calendar_init. One log holds, in call order, "line: <text>"
// for each EV_TEXT_LINE with the colour it was drawn in, and "box: <text>" for each
// EV_MESSAGE_BOX; consecutive repeats collapse to "name*N" ([maintenance #389] no hook). The base
// state (CP_152 §4): two planets, spawn_chance 0, sun_dist 1000, hull and hull_max 100, the captain
// "CAPT" with bridge position 5 filled, a crafted chain of four buttons of groups 63h, 62h, 64h,
// 65h (hotkeys A-D) as the screen's buttons with the first as the panel's last, crafted combat and
// travel buttons, the seed SEED. Every case checks the stream by the test's own Borland generator.
// The expected values are the docs' and the disassembly's literals (fix_asin's 0, 85 and 256 at 0,
// 2048 and 4096 from src/common/fixmath.c); nothing expected is computed by src/.
//
// Built a second time with SPACE_FRAME_EXITS as test_space_frame_exits, whose frame_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #153] travel_day_update and asteroid_field_enter are ported (TA-1.0.1.6 §4.6, §10;
// coding plan CP_153 D-7): neither leaves a name, and the day's update is idle wherever
// encounter_day is the day, as in the base. The expected lists drop travel_day_update; CA-1 proves
// CALENDAR_DAY's place by the update's effect (a new day with the story's certain encounter: its
// encounter_start between combat_arcs_update and the stars, the sky's pixel read there), and AS-1
// keeps encounter_day at the day and reads the real field's start in place of its name.
//
// [DR-1.0.1 #159] ship_collision_test and ship_leave_planet are ported (TA-1.0.1.6 §4.6, §10;
// coding plan CP_159 D-13): neither leaves a name. The base puts the enemy one system square away
// (sys_x 1) and the planets in squares of their own (30000 + i, 30000), so nothing collides; CO-1
// and OR-1 make their collisions by geometry, and DK-1 and DK-2 read the leave's effect.
//
// [DR-1.0.1 #160] spelljam_set_mode is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_160 D-10): it
// leaves no name, so SH-2 reads the sphere's stop from the clock it sets (19/1 from 7FFFh) and
// the streaks it clears, and its order before the line from the clock the line's subscriber sees.
//
// [DR-1.0.1 #161] crew_advance_levels and crew_heal_travel_days are ported (TA-1.0.1.6 §4.6, §10;
// coding plan CP_161 §4): neither leaves a name, so DK-1 docks on a current game of its own in the
// test's scratch folder and reads their effects at the redraw before them and at the orbit menu
// after them, and DK-2 reads travel_days kept.
//
// [DR-1.0.1 #162] The seven projection functions are ported (TA-1.0.1.6 §4.6, §10; coding plan
// CP_162 D-7, D-8): none leaves a name, so the hook no longer acts at them and the base is
// geometry: our ship at sys (1000, 0) heading 0 (the sun 1000 away, beside it: not drawn, sun_dist
// 1000; the enemy at sys (1, 0) gives the arcs 3, 4 and 256), the planets of indices 0-7 in their
// own squares, and crafted 1 x 1 raw images of one colour per table in the sun's, the shots', the
// effects', the debris' and the enemy's tables (the enemy's mem_alloc blocks, which docking frees;
// the planets' none). The rows that read the projections' distances put the objects there: the sun
// by our ship's sys, the shots, debris, effects and enemy in our ship's cell ahead or behind. FV-1
// and FV-2 are GD:PD-19's 33-sprite frame; DR-1, FD-1-FD-3, PL-2, EN-2 and the exits X-8-X-10 the
// draws, the image guards and the planets' loop CP_152 R-1 left.
//
// [DR-1.0.1 #163] The view's particles, view_frame_draw, speed_text and status_panel_draw are
// ported (TA-1.0.1.6 §4.6, §10; coding plan CP_163 D-5): none leaves a name, so the base gives
// crafted raw images to the frame strip (view_frame_images [0]-[4]: 2 x 1 to 6 x 1 in 27h-2Bh)
// and the panel (status_panel_image 3 x 2 in 2Ch, status_panel_image2 3 x 1 in 2Dh), and an
// observer turns their effects into the log's entries, run before each stub's name, each line and
// each box, and once after the frame (frame_run): "panel" when g_sprintf_buf has come to begin
// "LOCATION: " (the panel's last line), then "strip" when clearvw's pixel at (2Ch, 0) shows, with
// the direction frame found beside it ("strip bowvw", "strip starvw", "strip sternvw", "strip
// portvw"), the strip's row then cleared. Two strips with nothing observed between show as one
// (GU-3's row D). The dust's updates show as the shift's decay (25 to 5), the dust and the streaks
// as their pixels (DS-1), the bounce as two turned headings (CO-1), the spawns as the filled slots
// and their draws (SP-1, AS-1, AS-2, OR-1). Record 0 right after the planets' loop no longer shows
// (PL-1, PL-2: the next stub comes after the debris clear it). The new rows VF, PA and the exits
// X-11-X-15 are view_frame_draw's and status_panel_draw's own.
//
// [DR-1.0.1 #164] shot_impacts_update is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_164 D-5):
// with no shot flying it calls nothing, so the lists drop its name (P, PC); a flying record shows
// as one space_pos_within, its touch test (stub: no touch), at the impacts' place (OR-2's shot 3,
// FV-1's and FV-2's 20). Where a row needs an observation between a redraw's strip and the panel,
// or a call right after the bounce, it flies small arms 24 (anchor, PA: GU-3, KY-1, KY-2; CO-1's
// rows without a collision).
//
// [DR-1.0.1 #165] sysmenu_run, planet_orbit_menu and planet_images_free are ported (TA-1.0.1.6
// §4.6, §10; coding plan CP_165 D-7): none leaves a name, so each anchor moves to an effect. The
// panel's group runs the real sysmenu_run, which redraws the panel (OPSF.MSH): GU-3's row A becomes
// the sandbox case GU-6 (the first control's id 1, DISK, whose disk_menu stub is the anchor; the
// two save buffers; the nine enemy images freed), GU-4 a sandbox case on the same anchor. The
// docking's real orbit menu loads DOCK<n>.BTN: DK-1 and ST-2's docking row (now ST-4) run on the
// sandbox with quit_to_dos 1, which opens and closes the menu, and DK-1's reads at the menu move to
// its line "CAPT, now orbiting KARPRI.". G-1 reads the planet image's free by a shutdown probe.
//
// [DR-1.0.1 #345] game_over is ported (TA-1.0.1.11 §4.6; coding plan CP_345 D-4): its request to
// SJ ends the frame in place of a fatal, so G-1-G-6 leave the exits build for the main build's
// sandbox section (the fonts, NEBULA1.PCX and the pictures it loads): each starts with g_begin
// (begin, empty shutdown slots, the sandbox the installation, video_init(3)) and runs
// wildspace_view_frame in a landing, the request asserted; G-1's probe sets a flag, G-5 and G-6
// read "line: SHIP BADLY DAMAGED!" in the log.
//
// [DR-1.0.1 #167] view_shake is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_167 D-7, D-8): it
// leaves no name, so HT-1 and OR-1 give it two blocks of EEh (shake_buffers) and the observer logs
// "shake" when save_op's byte 20,881, the memset's first tail byte, has become 0. begin installs a
// time observer that calls a row's callback; the VS rows read each presented screen through it
// (the picture shifted 3 pixels right and down, or the picture), and the exits X-16-X-20 are the
// shake's FATAL_PORT guards.
//
// [DR-1.0.1 #192] disk_menu is ported (TA-1.0.1.7 §4.6; coding plan CP_192 §4): it leaves no name,
// so GU-4 and GU-6 anchor on the real DISK menu through a time callback (disk_seen) that, at its
// first sight of a control of id 20 after the first crafted control (DISK chained), runs the
// observer, logs "disk", keeps the pending flag and pushes the row's key (L or ESC).
//
// [DR-1.0.1 #221] The captain's log is ported (TA-1.0.1.8 §4.5, §10; coding plan CP_221 FR-0 to
// FR-3): it leaves no name, so the subscriber logs its events after an observation, "log begin",
// "log end" and "log: <text>" for each append, and the field's end (AS-2, AS-3, OR-1) writes its
// entry on a current game of its own (log_place: SCRATCH/log, fresh, no CAPLOG.TMP entry), whose
// CAPLOG.LOG the rows read.
//
// [DR-1.0.1 #225] encounter_start is ported (TA-1.0.1.8 §5, §10; coding plan CP_225 §4 EA-F): it
// leaves no name, so ST-1, ST-3, CA-1, AS-1's hit and OR-1 run the real encounter on the sandbox
// (SJPORT_GAME_DIR; skipped without it; enc_fixture): SCRATCH/enc the current game with the
// sandbox's DEFAULT.CRW, .PTY and .PIM, CAPLOG.TMP fresh, the installation the sandbox's; the
// base's crafted panel and combat buttons and frame strip stay, our ship's and the enemy's icon 0
// are crafted raw images. A time observer's anchor, the first present that finds the status box's
// layer with combat_state 0, logs "encounter", records there what the hook recorded at
// encounter_start (story_trigger, the view's corner) and the seed, and mutes the log (the strip it
// draws among it) until the box is gone; the log's ": Encountered a " append is flagged even then.
// After the anchor the frame goes on in combat (combat_state 1), so a row's list then takes the
// frame's combat path, C8's stubs among it, as the frame's own combat rows give it.
//
// [DR-1.0.1 #229] The fight's step, drawers and panel are ported (TA-1.0.1.8 §4.4, §8, §10 T-3.2;
// coding plan CP_229 §4 FR): weapons_reload_update, small_arms_draw, enemy_small_arms_draw,
// enemy_debris_collide, combat_panel_draw and space_pos_within leave no name. The base gives the
// enemy hull and hull_max 100 (the panel's divisor) and images_set crafts the 23 combat icons (raw
// 1 x 1 in 60h-7Fh). The observer logs "combat panel" when the panel's first box has turned pixel
// (131h, 2Ah) 94h (nothing else draws 94h there: the sandbox's RADAR.MSH has 95h), then clears
// it: in combat the lists become
// {"combat panel", "combat_ai_update"} (PC, PE, CA_TAIL). The anchor where small arms 24's touch
// test was is our shot 0 at the enemy's in-cell x, y against the citadel (kind 6): its line
// "WEAPONS HAVE NO AFFECT ON THE CITADEL!" in 0Eh is the impacts' place (PA). The reloads, the
// debris' removal and the drawers show by their effects (CB-1, CB-2, EN-1, EF-1, CO-1); the 20
// shots of FV-1 and FV-2 by still flying (none touches); FT-1 and FT-2 are GD:PD-75's fought frame
// (enemy_sprite_top) and its reader, combat_tick's enemy small arms (TA-1.0.1.8 AD-19).
//
// [DR-1.0.1 #230] fire_weapons is ported (TA-1.0.1.8 §4.4, §10 T-3.3; coding plan CP_230 §4 FR):
// it leaves no name. With no weapon ready its line "SORRY, CAP'N, NO WEAPONS READY." in 14h takes
// the name's place, and its fight start draws once (hostility 0 below 66): FW-1 reads the start's
// effects, OR-2 the line and one more draw.
//
// [DR-1.0.1 #231] combat_ai_update and enemy_fire_weapons are ported (TA-1.0.1.8 §4.4, §10 T-3.4;
// coding plan CP_231 §4 FR): the AI leaves no name, so every combat list drops "combat_ai_update"
// (PE, PC, CA_TAIL, PN-3, OR-1, OR-2). The base gains the AI's quiet state: one sailor of ours
// alive and counted (crew_hp[10] 10, crew_alive 1; the officers' slots stay 0 for the docking rows'
// levels) and one of theirs (enemy_crew_count and enemy_crew_alive 1, enemy_crew_hp[0] 10), so the
// real AI neither recounts, draws nor prints (ratio 100, morale 0). The encounter rows' anchor,
// when the encounter's box closes, puts the enemy out of the fight (tactic 6, no intent), and
// enc_fixture counts the sandbox's crew (its 30 sailors) into crew_alive, which enc_done asserts
// kept. CB-2 puts the enemy at 1000, beyond its small arms' reach. AI-F1 is the AI's own row: a
// talking enemy at 999 hails in 07h right after the combat panel.
//
// [DR-1.0.1 #232] ship_collision_resolve, air_mix_grappled, debris_hit_ship and
// ship_critical_damage are ported (TA-1.0.1.8 §4.4, §10 T-3.5; coding plan CP_232 §4 FR): none
// leaves a name. CO-1's ENEMY_AT row is a crash read by its lines (the shake, the lookout's air
// lines, the crit's, the crash's in 04h), the hulls and the bounce; DEBRIS_AT by the debris' line,
// the hull and the piece's view; both rows get the shake's blocks. BD-1 and BD-2 take seeds whose
// crit roll is 1 (the enemy's hull - 5) and 6 (our hull - 10, its line before "SHIP BADLY
// DAMAGED!"). OR-1 has the debris' line in the debris' place and its hit in the field's entry; its
// crit (effect 0 from the encounter's draws, a death the AI's recount turns into the officers'
// lines) leaves the order with ours badly damaged before, BD-2 keeping that order.
//
// [DR-1.0.1 #233] enemy_destroyed_update and combat_disengage are ported (TA-1.0.1.8 §4.4, §10
// T-3.6; coding plan CP_233 §4 FR): neither leaves a name. EN-1's and EF-1's destroyed rows take
// the wreck's frame 2 on a crafted image [0] (the frame counted, nothing else drawn there); PN-3
// gives the disengage a current game (SCRATCH/pn3/current, a DEFAULT.CRW of count 0) and reads its
// line, its log and combat_state 0.
//
// [DR-1.0.1 #235] combat_button_press and nspace_button_press are ported (TA-1.0.1.8 §4.6, §10
// T-4.1; coding plan CP_235 §4 GU-3): neither leaves a name, so GU-3's rows read their effects.
// Row B's control (group 62h) takes SHEAR's id 16h with no rigging left: its line in 14h between
// the redraws' strips, the second the bow view's (SHEAR clears the pending flag before it), and
// enemy_tactic_time the frame count; row C's (64h) the travel panel's stop, 16h: the autopilot off
// and the clock 19/1 from 7FFFh (SH-2's reading of spelljam_set_mode(0)); the new row B2 keeps id
// 31h, outside the combat panel's span: nothing but the dispatcher's reset.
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

enum { W = 320, H = 200, SEED = 0x2468ACE1 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 96, LOG_NAME = 160, NO_COLOR = -1 };

static char log_names[LOG_MAX][LOG_NAME];
static int log_reps[LOG_MAX];
static int log_colors[LOG_MAX];
static size_t log_n;

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

// [DR-1.0.1 #225] The log's mute while the encounter's box stands (below; CP_225 EA-F).
static bool enc_muted(void);

// Appends text with its colour; a repeat of the last entry counts there.
static void log_push(const char *text, int color)
{
    if (enc_muted()) { // [DR-1.0.1 #225]
        return;
    }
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

// [maintenance #389] What the observers do at named calls, and what they saw (CP_152 §4). [DR-1.0.1
// #162] Record 0 at the sun's first warning line (SU-1). [DR-1.0.1 #163] The panel's flag at the
// box, the lines and the orbit menu; the bounced pair's heading at the first stub (CO-1); the
// observer's panel state.
typedef struct Hook {
    bool warn_seen;
    VIEW_SPRITE r0_at_warn;
    uint8_t pending_at_disk; // [DR-1.0.1 #165] [DR-1.0.1 #192] at the DISK menu's open
    int16_t trigger_at_encounter;
    bool day_seen;
    uint8_t pixel_at_day;
    uint8_t suspended_at_box;
    int16_t steps_at_reached; // [DR-1.0.1 #160]
    // [DR-1.0.1 #161] DK-1: at planet_orbit_menu (CP_161 §4; [DR-1.0.1 #163] the reads at the
    // first redraw dropped: CP_163 D-5; [DR-1.0.1 #165] at its line: CP_165 D-7).
    bool dk;
    bool menu_seen;
    int16_t travel_at_menu, captain_hp_at_menu, officers_hp_at_menu, pty_hp_at_menu;
    int16_t sailor_hp_at_menu;
    bool dead_kept_at_menu;
    // [DR-1.0.1 #163] CP_163 D-5.
    uint8_t redraw_at_box, redraw_at_menu;
    int redraw_at_line;
    bool co;
    int16_t heading_at_first;
    bool first_seen;
    bool panel_seen;
} Hook;

static Hook hk;
static DRAWBUF *tgt;

// [DR-1.0.1 #167] The shake's two blocks as wildspace_screen_init allocates them, EEh until written
// (CP_167 D-7), and save_op's first byte past the view's 157 x 133 copy, which the memset zeroes.
enum { SHAKE_SAVE = 24000, SHAKE_OP = 22000, SHAKE_TAIL = 157 * 133 };
static uint8_t shake_save[SHAKE_SAVE], shake_op[SHAKE_OP];

static void shake_buffers(void)
{
    memset(shake_save, 0xEE, sizeof shake_save);
    memset(shake_op, 0xEE, sizeof shake_op);
    g_save_buffer = shake_save;
    g_sf3.save_op_buffer = shake_op;
}

// [DR-1.0.1 #167] The time observer's per-row callback (NULL: none).
static void (*time_cb)(void);

// [DR-1.0.1 #225] The encounter's anchor (below; CP_225 EA-F).
static void enc_anchor(void);

static void time_seen(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    enc_anchor(); // [DR-1.0.1 #225]
    if (time_cb != NULL) {
        time_cb();
    }
}

#ifndef SPACE_FRAME_EXITS
// A pattern in a record (SU-1; the exits build reads none).
static void sprite_fill(VIEW_SPRITE *sp)
{
    sp->x = 0x1111;
    sp->w = 0x2222;
    sp->h = 0x3333;
    sp->y = 0x4444;
    sp->mode = 0x5555;
    sp->dist = 0x66666666;
    sp->image = NULL;
}

// The pattern but for dist.
static bool sprite_filled_but(const VIEW_SPRITE *sp, int32_t dist)
{
    return sp->x == 0x1111 && sp->w == 0x2222 && sp->h == 0x3333 && sp->y == 0x4444 &&
           sp->mode == 0x5555 && sp->dist == dist && sp->image == NULL;
}
#endif

// [DR-1.0.1 #161] DK-1's reads at planet_orbit_menu (dk.c below; a no-op in the exits build;
// [DR-1.0.1 #165] at the menu's line: CP_165 D-7).
static void dk_at_menu(void);

// [DR-1.0.1 #163] The crafted strip's and panel's colours and places (CP_163 C-8, C-10).
enum {
    C_BOWVW = 0x27,
    C_PORTVW = 0x28,
    C_STERNVW = 0x29,
    C_STARVW = 0x2A,
    C_CLEARVW = 0x2B,
    C_PANEL = 0x2C,
    C_PANEL2 = 0x2D,
    CLEARVW_X = 0x2C,
    BOWVW_X = 0x41,
    STARVW_X = 0x31,
    STERNVW_X = 0x3D,
    PORTVW_X = 0x3E,
    STRIP_END = 0x45
};

// [DR-1.0.1 #163] CP_163 D-5: the panel's and the strip's effects as the log's entries (the header
// paragraph #163). The panel: g_sprintf_buf come to begin "LOCATION: " since the last observation
// (the buffer left as it is). The strip: clearvw's pixel, the direction frame by its pixel past
// clearvw (starvw at 32h, sternvw at 3Dh, portvw at 3Eh, bowvw at 41h), then row 0 cleared.
static void observe(void)
{
    if (enc_muted()) { // [DR-1.0.1 #225] the encounter's strip, drawn under its box
        memset(tgt->bits + CLEARVW_X, 0, STRIP_END - CLEARVW_X);
        return;
    }
    // [DR-1.0.1 #167] The shake: save_op's tail byte zeroed (CP_167 D-7).
    if (g_sf3.save_op_buffer == shake_op && shake_op[SHAKE_TAIL] == 0) {
        log_push("shake", NO_COLOR);
        shake_op[SHAKE_TAIL] = 0xEE;
    }
    bool panel = strncmp(g_sprintf_buf, "LOCATION: ", 10) == 0;
    if (panel && !hk.panel_seen) {
        log_push("panel", NO_COLOR);
    }
    hk.panel_seen = panel;
    // [DR-1.0.1 #229] The combat panel: its first box's last pixel (131h, 2Ah) in 94h (CP_229 §4
    // FR; RADAR.MSH, which combat_panel_setup draws, has 95h there and 94h at (123h, 25h)).
    if (tgt->bits[0x2A * W + 0x131] == 0x94) {
        log_push("combat panel", NO_COLOR);
        tgt->bits[0x2A * W + 0x131] = 0;
    }
    uint8_t *row = tgt->bits;
    if (row[CLEARVW_X] != C_CLEARVW) {
        return;
    }
    const char *text = "strip";
    if (row[BOWVW_X] == C_BOWVW) {
        text = "strip bowvw";
    } else if (row[STARVW_X + 1] == C_STARVW) {
        text = "strip starvw";
    } else if (row[STERNVW_X] == C_STERNVW) {
        text = "strip sternvw";
    } else if (row[PORTVW_X] == C_PORTVW) {
        text = "strip portvw";
    }
    log_push(text, NO_COLOR);
    memset(row + CLEARVW_X, 0, STRIP_END - CLEARVW_X);
}

// [DR-1.0.1 #163] [DR-1.0.1 #229] CO-1: debris 0's heading at the frame's first stub or, since
// space_pos_within is ported, its first printed line (the anchor's: CP_229 §4 FR).
static void co_first(void)
{
    if (hk.co && !hk.first_seen) {
        hk.first_seen = true;
        hk.heading_at_first = g_world.dgroup.debris[0].heading;
    }
}

// [DR-1.0.1 #225] The encounter's anchor (CP_225 EA-F): armed by enc_fixture, seen at the first
// present that finds the status box's layer with combat_state 0.
typedef struct EncSeen {
    bool armed, seen, muted, logged;
    bool quieted; // [DR-1.0.1 #231]
    uint32_t seed;
} EncSeen;
static EncSeen enc;

// [DR-1.0.1 #231] The crew the AI counts after the sandbox's encounter (CP_231 §4 FR): the 30
// sailors of the sandbox's DEFAULT.CRW (hp 10-21), the officers' slots 0 there.
enum { ENC_CREW_ALIVE = 30 };

static void enc_anchor(void)
{
    // The box gone (its closing present): the strip the encounter drew under it cleared.
    if (enc.muted && g_gui_status_layer == NULL) {
        enc.muted = false;
        memset(tgt->bits + CLEARVW_X, 0, STRIP_END - CLEARVW_X);
        // [DR-1.0.1 #231] The encounter built: the enemy out of the fight with no intent, so the
        // real AI neither steers into range nor draws (CP_231 §4 FR).
        g_world.game.enemy_tactic = 6;
        g_world.game.enemy_intent = 0;
        enc.quieted = true;
    }
    if (!enc.armed || enc.seen || g_gui_status_layer == NULL || g_world.dgroup.combat_state != 0) {
        return;
    }
    observe();
    log_push("encounter", NO_COLOR);
    hk.trigger_at_encounter = g_world.dgroup.story_trigger;
    // [DR-1.0.1 #153] The view's corner at the call: CA-1's sky fill (CP_153 D-7).
    hk.day_seen = true;
    hk.pixel_at_day = tgt->bits[7 * W + 8];
    enc.seen = true;
    enc.muted = true;
    enc.seed = g_rand.seed;
}

// True while the encounter's box stands after the anchor.
static bool enc_muted(void)
{
    if (enc.muted && g_gui_status_layer == NULL) {
        enc.muted = false;
    }
    return enc.muted;
}

// The subscriber: each printed line with its colour, each message box; [DR-1.0.1 #221] the log's
// events (CP_221 FR-0).
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_LOG_BEGIN || ev->kind == EV_LOG_END) { // [DR-1.0.1 #221]
        observe();
        log_push(ev->kind == EV_LOG_BEGIN ? "log begin" : "log end", NO_COLOR);
        return;
    }
    if (ev->kind == EV_LOG_APPEND && ev->text != NULL &&
        strncmp(ev->text, ": Encountered a ", 16) == 0) { // [DR-1.0.1 #225]
        enc.logged = true;
    }
    if (ev->kind == EV_LOG_APPEND) { // [DR-1.0.1 #221]
        observe();
        snprintf(line, sizeof line, "log: %s", ev->text != NULL ? ev->text : "(NULL)");
        log_push(line, NO_COLOR);
        return;
    }
    if (ev->text == NULL) {
        return;
    }
    observe(); // [DR-1.0.1 #163]
    if (ev->kind == EV_TEXT_LINE) {
        co_first();                                    // [DR-1.0.1 #229]
        hk.redraw_at_line = g_sf3.status_panel_redraw; // [DR-1.0.1 #163]
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_push(line, g_gfx_color & 0xFF);
        // [DR-1.0.1 #165] DK-1's reads at the orbit menu's line (CP_165 D-7).
        if (hk.dk && is(ev->text, "CAPT, now orbiting KARPRI.")) {
            hk.redraw_at_menu = g_sf3.status_panel_redraw; // [DR-1.0.1 #163]
            dk_at_menu();
        }
        // [DR-1.0.1 #160] The clock's rate at the sphere's stop line (SH-2; CP_160 D-10).
        if (is(ev->text, "WE HAVE REACHED THE CRYSTAL SPHERE!")) {
            hk.steps_at_reached = g_world.dgroup.clock_steps;
        }
        // [DR-1.0.1 #162] Record 0 right after the sun's projection (SU-1; CP_162 §4).
        if (is(ev->text, "APPROACHING THE SUN.")) {
            hk.warn_seen = true;
            hk.r0_at_warn = g_sf3.view_sprites[0];
        }
    } else if (ev->kind == EV_MESSAGE_BOX) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_push(line, NO_COLOR);
        hk.suspended_at_box = g_timer_suspended;
        hk.redraw_at_box = g_sf3.status_panel_redraw; // [DR-1.0.1 #163]
    }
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

// The crafted buttons: four of groups 63h, 62h, 64h, 65h with hotkeys A-D, hidden and enabled, and
// the combat and travel panels' one each.
static GADGET b_ctl[4], b_combat, b_nspace;
static GUI_BUTTON b_rec[4], b_combat_rec, b_nspace_rec;

static void button_make(GADGET *g, GUI_BUTTON *rec, int16_t id, int16_t x, int16_t group,
                        int16_t hotkey)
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
    rec->hotkey = hotkey;
    rec->group = group;
}

static void buttons_set(void)
{
    static const int16_t groups[4] = {0x63, 0x62, 0x64, 0x65};
    for (int i = 0; i < 4; i++) {
        button_make(&b_ctl[i], &b_rec[i], (int16_t)(0x30 + i), (int16_t)(200 + 25 * i), groups[i],
                    (int16_t)('A' + i));
        b_ctl[i].next = i < 3 ? &b_ctl[i + 1] : NULL;
    }
    button_make(&b_combat, &b_combat_rec, 0x40, 200, 0x62, 'X');
    button_make(&b_nspace, &b_nspace_rec, 0x41, 230, 0x64, 'Y');
    g_screen_buttons = &b_ctl[0];
    g_panel_last_button = &b_ctl[0];
    g_sf3.combat_buttons = &b_combat;
    g_sf3.nspace_buttons = &b_nspace;
}

// [DR-1.0.1 #162] The crafted images (CP_162 D-7): raw 1 x 1 (MSH.md's header, then the pixel), one
// colour per table: the sun's 21h, our shots' (shot_images 0-8) 22h, the enemy's shots' (9-17) 23h,
// the effects' 24h, the debris' 25h, the enemy's 26h.
enum {
    C_SUN = 0x21,
    C_SHOT = 0x22,
    C_ENEMY_SHOT = 0x23,
    C_EFFECT = 0x24,
    C_DEBRIS = 0x25,
    C_ENEMY = 0x26,
    RAW_1X1 = 10
};

static uint8_t raw_sun[5][RAW_1X1], raw_shot[18][RAW_1X1], raw_effect[5][RAW_1X1],
    raw_debris[5][RAW_1X1];

// [DR-1.0.1 #163] The strip's five (2 x 1 to 6 x 1 in 27h-2Bh) and the panel's two (3 x 2 in 2Ch,
// 3 x 1 in 2Dh), raw (CP_163 D-5).
enum { RAW_STRIP = 9 + 6, RAW_PANEL = 9 + 6 };
static uint8_t raw_strip[5][RAW_STRIP], raw_panel[RAW_PANEL], raw_panel2[RAW_PANEL];
// [DR-1.0.1 #229] The 23 combat icons, raw 1 x 1 (CP_229 §4 FR).
static uint8_t raw_icons[23][10];

// A raw image of w x h in img's room: the header, then w x h pixels of colour c.
static uint8_t *raw_make(uint8_t *img, uint16_t w, uint16_t h, uint8_t c)
{
    memset(img, 0, 9);
    img[4] = (uint8_t)w;
    img[5] = (uint8_t)(w >> 8);
    img[6] = (uint8_t)h;
    img[7] = (uint8_t)(h >> 8);
    memset(img + 9, c, (size_t)w * h);
    return img;
}

// [DR-1.0.1 #162] A packed image of w x h pixels of colour c (test_msh.c's comb encoder, copied:
// the symbols c and the end symbol 256, c coded 0 and the end 10, LSB first), in img's room.
static uint8_t *packed_make(uint8_t *img, size_t room, uint16_t w, uint16_t h, uint8_t c)
{
    size_t n = (size_t)w * h;
    size_t code_len = (n + 2 + 7) / 8;
    size_t payload = 6 + 2 * 4 + code_len;
    if (9 + payload > room) {
        exit(98);
    }
    memset(img, 0, 9 + payload);
    img[0] = (uint8_t)payload;
    img[1] = (uint8_t)(payload >> 8);
    img[4] = (uint8_t)w;
    img[5] = (uint8_t)(w >> 8);
    img[6] = (uint8_t)h;
    img[7] = (uint8_t)(h >> 8);
    img[8] = 8;
    uint8_t *p = img + 9;
    p[4] = 2; // two nodes: (~c, 1), (~256, ~256)
    int16_t tree[4] = {(int16_t)~c, 1, (int16_t)~256, (int16_t)~256};
    for (int i = 0; i < 4; i++) {
        p[6 + i * 2] = (uint8_t)tree[i];
        p[7 + i * 2] = (uint8_t)((uint16_t)tree[i] >> 8);
    }
    uint8_t *code = p + 14;
    code[n / 8] = (uint8_t)(code[n / 8] | (1u << (n % 8))); // the end: one 1 after n zeros
    return img;
}

// The tables' images; the enemy's in mem_alloc blocks.
static void images_set(void)
{
    for (int i = 0; i < 5; i++) {
        g_sf3.sun_images[i] = raw_make(raw_sun[i], 1, 1, C_SUN);
        g_sf3.effect_images[i] = raw_make(raw_effect[i], 1, 1, C_EFFECT);
        g_sf3.debris_images[i] = raw_make(raw_debris[i], 1, 1, C_DEBRIS);
    }
    for (int i = 0; i < 18; i++) {
        g_sf3.shot_images[i] = raw_make(raw_shot[i], 1, 1, i < 9 ? C_SHOT : C_ENEMY_SHOT);
    }
    for (int i = 0; i < 9; i++) {
        uint8_t *b = mem_alloc("enemy", RAW_1X1);
        if (b == NULL) {
            exit(98);
        }
        g_sf3.enemy_ship_images[i] = raw_make(b, 1, 1, C_ENEMY);
    }
    // [DR-1.0.1 #163] The strip and the panel (CP_163 D-5).
    for (int i = 0; i < 5; i++) {
        g_sf3.view_frame_images[i] =
            raw_make(raw_strip[i], (uint16_t)(2 + i), 1, (uint8_t)(C_BOWVW + i));
    }
    g_sf3.status_panel_image = raw_make(raw_panel, 3, 2, C_PANEL);
    g_sf3.status_panel_image2 = raw_make(raw_panel2, 3, 1, C_PANEL2);
    // [DR-1.0.1 #229] The combat icons (CP_229 §4 FR): ready 60h-64h, loading 65h, broken 66h,
    // the enemy's 70h-77h, ours 78h-7Fh.
    for (int i = 0; i < 5; i++) {
        g_sf3.icon_weapon_ready[i] = raw_make(raw_icons[i], 1, 1, (uint8_t)(0x60 + i));
    }
    g_sf3.icon_weapon_loading = raw_make(raw_icons[5], 1, 1, 0x65);
    g_sf3.icon_weapon_broken = raw_make(raw_icons[6], 1, 1, 0x66);
    for (int i = 0; i < 8; i++) {
        g_sf3.icon_enemy_ship[i] = raw_make(raw_icons[7 + i], 1, 1, (uint8_t)(0x70 + i));
        g_sf3.icon_own_ship[i] = raw_make(raw_icons[15 + i], 1, 1, (uint8_t)(0x78 + i));
    }
}

// The base state (CP_152 §4).
static void base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SHIP *ship = &g_world.game.ship;
    d->planet_count = 2;
    d->spawn_chance = 0;
    d->sun_dist = 1000;
    // [DR-1.0.1 #159] Nothing at the ship (CP_159 D-13).
    d->enemy_obj.pos.sys_x = 1;
    for (int i = 0; i < 8; i++) {
        d->planets[i].pos.sys_x = 30000 + i;
        d->planets[i].pos.sys_y = 30000;
        d->planets[i].index = (int16_t)i; // [DR-1.0.1 #162]
    }
    // [DR-1.0.1 #162] Our ship at sys (1000, 0), the images (CP_162 D-7).
    d->ship_obj.pos.sys_x = 1000;
    images_set();
    // The view's rectangle as wildspace_screen_init sets it: the sprites' clip.
    g_view_rect.x1 = 8;
    g_view_rect.y1 = 7;
    g_view_rect.x2 = 0xA7;
    g_view_rect.y2 = 0x8E;
    ship->hull = 100;
    ship->hull_max = 100;
    // [DR-1.0.1 #229] The enemy's hull, the panel's divisor (CP_229 §4 FR).
    g_world.game.enemy.hull = 100;
    g_world.game.enemy.hull_max = 100;
    // [DR-1.0.1 #231] The AI's quiet state (CP_231 §4 FR): one of ours and one of theirs alive,
    // counted, so the real AI neither recounts, draws nor prints (ratio 100, morale 0). Ours is
    // the first sailor's slot, crew_hp[10]: the officers' slots stay 0 (the docking rows' levels
    // take the officers' hit points from crew_hp).
    g_world.game.crew_hp[10] = 10;
    g_party.crew_alive = 1;
    g_world.enemy_crew.enemy_crew_count = 1;
    g_world.enemy_crew.enemy_crew_alive = 1;
    g_world.enemy_crew_hp[0] = 10;
    memcpy(g_party.crew[0].name, "CAPT", 5);
    g_party.crew_positions[5] = 1;
    buttons_set();
    g_rand.seed = SEED;
    memset(&hk, 0, sizeof hk);
    g_sprintf_buf[0] = 0; // [DR-1.0.1 #163] no panel line left by an earlier case
}

// Every module the frame touches at its program image, in virtual time at 0 on the fixed clock,
// the identity font, a 320 x 200 target current, the log empty, SF3's
// subscriptions, the base state. [maintenance #389]
static void begin(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    time_cb = NULL;              // [DR-1.0.1 #167]
    memset(&enc, 0, sizeof enc); // [DR-1.0.1 #225]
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
    mem_reset();
    mem_test_fail_alloc(0);
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    if (f_one == NULL) {
        f_one = font_make(6, 5);
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    drawbuf_select(tgt);
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    events_subscribe(on_event, NULL);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    space_calendar_init();
    base();
}

#ifdef SPACE_FRAME_EXITS
// [DR-1.0.1 #161] The exits build docks nowhere.
static void dk_at_menu(void) {}
#endif

#ifndef SPACE_FRAME_EXITS

// [DR-1.0.1 #161] DK-1's current game (below), which every docking out of combat needs now.
static bool dk_current(void);

// [DR-1.0.1 #165] The sandbox (below) and the real menus' start on it (CP_165 D-7): the
// installation SJPORT_GAME_DIR, which the panel's redraw and DOCK<n>.BTN read.
static const char *game_dir(void);
static bool menus_sandbox(bool current);

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// ------------------------------------------------------------------------------ the checks

// The seed after n draws from s, by Borland's generator; the i-th draw's value (1-based).
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

static uint32_t seed_after(uint32_t s, int n)
{
    for (int i = 0; i < n; i++) {
        s = lcg(s);
    }
    return s;
}

static int32_t roll_at(uint32_t seed, int i, int32_t k)
{
    int32_t v = (int32_t)((seed_after(seed, i) >> 16) & 0x7FFF);
    return v * k / 0x8000;
}

#define DRAWS(n) EXPECT_EQ(N(seed_after(SEED, (n))), N(g_rand.seed))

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

// The index of the first entry whose text (a repeat's name) is text, or log_n.
static size_t log_find(const char *text)
{
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        if (is(log_names[i], text)) {
            return i;
        }
    }
    return log_n;
}

// The calls of name, repeats included.
static int log_count(const char *name)
{
    int c = 0;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        c += is(log_names[i], name) ? log_reps[i] : 0;
    }
    return c;
}

// The colour of the line "line: <text>", or NO_COLOR when it was not printed.
static int line_color(const char *text)
{
    char want[LOG_NAME];
    snprintf(want, sizeof want, "line: %s", text);
    size_t i = log_find(want);
    return i < log_n && i < LOG_MAX ? log_colors[i] : NO_COLOR;
}

// The number of printed lines.
static int lines(void)
{
    int c = 0;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        c += strncmp(log_names[i], "line: ", 6) == 0 ? log_reps[i] : 0;
    }
    return c;
}

// want: head's h names, then base's b, then tail's t; the count in *n.
static const char **cat3(const char **out, size_t cap, size_t *n, const char *const *head, size_t h,
                         const char *const *mid, size_t m, const char *const *tail, size_t t)
{
    size_t k = 0;
    for (size_t i = 0; i < h && k < cap; i++) {
        out[k++] = head[i];
    }
    for (size_t i = 0; i < m && k < cap; i++) {
        out[k++] = mid[i];
    }
    for (size_t i = 0; i < t && k < cap; i++) {
        out[k++] = tail[i];
    }
    *n = k;
    return out;
}

// P: the base frame's log (CP_152 §4; [DR-1.0.1 #153] without travel_day_update, CP_153 D-7;
// [DR-1.0.1 #159] without ship_collision_test, CP_159 D-13; [DR-1.0.1 #162] without
// combat_arcs_update, the stars, the sun and the planets, CP_162 §4; [DR-1.0.1 #163] without the
// dust and the bounce, the panel as the observer's entry, CP_163 D-5; [DR-1.0.1 #164] without
// shot_impacts_update, which with no shot flying calls nothing, CP_164 D-5).
static const char *const P[1] = {"panel"};

// [DR-1.0.1 #163] The frame, then the observer once more (CP_163 D-5).
static void frame_run(void)
{
    wildspace_view_frame();
    observe();
}

// [DR-1.0.1 #162] The base's arcs: the enemy at sys (1, 0) west of our ship (CP_162 C-8).
static void arcs_base(World *w)
{
    w->game.fire_arc = 3;
    w->game.enemy_fire_arc = 4;
    w->game.enemy_bearing = 256;
}

// head's names, then P.
static bool log_is_head_p(const char *const *head, size_t h)
{
    const char *want[LOG_MAX];
    size_t n = 0;
    cat3(want, COUNT(want), &n, head, h, P, COUNT(P), NULL, 0);
    return log_is(want, n);
}

// [DR-1.0.1 #164] PA: P with the anchor (CP_164 D-5): small arms 24 flying (anchor), whose touch
// test is then the impacts' one stub call out of combat, an observation between a redraw's strip
// and the panel; nothing else out of combat reads the small arms, and the touch's 0 changes
// nothing. [DR-1.0.1 #229] space_pos_within is ported (CP_229 §4 FR): the anchor is our shot 0 at
// the enemy's in-cell x, y, speed 1, against the citadel (kind 6), whose line in 0Eh is the
// impacts' place; the touch stops the shot and draws nothing.
static const char *const PA[2] = {"line: WEAPONS HAVE NO AFFECT ON THE CITADEL!", "panel"};

static void anchor(void)
{
    WorldDgroup *d = &g_world.dgroup;
    d->shots[0].pos.x = d->enemy_obj.pos.x;
    d->shots[0].pos.y = d->enemy_obj.pos.y;
    d->shots[0].speed = 1;
    d->enemy_obj.kind = 6;
}

// head's names, then PA.
static bool log_is_head_pa(const char *const *head, size_t h)
{
    const char *want[LOG_MAX];
    size_t n = 0;
    cat3(want, COUNT(want), &n, head, h, PA, COUNT(PA), NULL, 0);
    return log_is(want, n);
}

// P, then tail's names.
static bool log_is_p_tail(const char *const *tail, size_t t)
{
    const char *want[LOG_MAX];
    size_t n = 0;
    cat3(want, COUNT(want), &n, NULL, 0, P, COUNT(P), tail, t);
    return log_is(want, n);
}

// An event of type and code into the ring, as the input module queues one.
static void queue(int16_t type, int16_t code)
{
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    ev.type = type;
    ev.code = code;
    g_input_queue[g_input_head] = ev;
    g_input_head = (int16_t)((g_input_head + 1) % 50);
    g_input_count++;
}

// The frame's event: type and code in g_wild_event.
static void event(int16_t type, int16_t code)
{
    g_world.dgroup.wild_event.type = type;
    g_world.dgroup.wild_event.code = code;
}

static uint8_t px(int x, int y) { return tgt->bits[y * W + x]; }

// [DR-1.0.1 #162] An object of our ship's square and cell at (x, y), altitude alt (CP_162 D-7).
static void place(SPACE_OBJECT *o, int32_t x, int32_t y, int16_t alt)
{
    o->pos = g_world.dgroup.ship_obj.pos;
    o->pos.x = x;
    o->pos.y = y;
    o->alt = alt;
}

// [DR-1.0.1 #225] The encounter fixture (CP_225 §4 EA-F): our ship's and the enemy's icon 0 (2 x 2
// in 5Ch and 5Dh, raw).
enum { ENC_RAW = 9 + 4 };
static uint8_t enc_icons[2][ENC_RAW];

static uint8_t *enc_icon(uint8_t *img, uint8_t c)
{
    memset(img, 0, 9);
    img[4] = 2;
    img[6] = 2;
    memset(img + 9, c, 4);
    return img;
}

// After begin: dir (fresh unless keep) the current game with the sandbox's DEFAULT.CRW, .PTY and
// .PIM, CAPLOG.TMP fresh, the sandbox the installation, the icons, the unpack buffer, the anchor
// armed.
static bool enc_fixture_in(const char *cur, bool keep)
{
    files_reset();
    if ((!keep && (!host_remove_tree(cur) || !host_make_dirs(cur))) ||
        !content_set_installation(game_dir())) {
        return false;
    }
    static const char *const names[3] = {"DEFAULT.CRW", "DEFAULT.PTY", "DEFAULT.PIM"};
    for (int i = 0; i < 3; i++) {
        char path[1100];
        snprintf(path, sizeof path, "%s/%s", game_dir(), names[i]);
        size_t n = 0;
        void *b = host_load_file(path, &n);
        snprintf(path, sizeof path, "%s/%s", cur, names[i]);
        bool ok = b != NULL && host_save_file(path, b, n);
        host_free(b);
        if (!ok) {
            return false;
        }
    }
    FilesPlaces places = {NULL, cur};
    files_set_places(&places);
    (void)files_unlink("caplog.tmp");
    g_sf3.icon_own_ship[0] = enc_icon(enc_icons[0], 0x5C);
    g_sf3.icon_enemy_ship[0] = enc_icon(enc_icons[1], 0x5D);
    // The enemy's views are the sandbox's packed images from the encounter on: the unpack buffer
    // the frame's sprites go through.
    shutdown_init();
    decomp_buffer_init();
    enc.armed = true;
    // [DR-1.0.1 #231] The sandbox's crew counted, so the AI's recount finds crew_alive (CP_231 §4
    // FR; enc_done asserts it kept).
    g_party.crew_alive = ENC_CREW_ALIVE;
    return true;
}

// enc_fixture_in on SCRATCH/enc.
static bool enc_fixture(void)
{
    static char cur[1024];
    snprintf(cur, sizeof cur, "%s/enc", SJPORT_TEST_SCRATCH);
    return enc_fixture_in(cur, false);
}

// The encounter finished: seen at the seed's draw n, combat_state 1, its log line.
static bool enc_done(uint32_t seed, int n)
{
    // [DR-1.0.1 #231] The AI quieted after the encounter and our crew's recount equal to
    // crew_alive (CP_231 §4 FR).
    bool ok = enc.seen && enc.seed == seed_after(seed, n) && enc.logged &&
              g_world.dgroup.combat_state == 1 && enc.quieted &&
              g_party.crew_alive == ENC_CREW_ALIVE;
    if (!ok) {
        fprintf(stderr,
                "the encounter: seen %d, seed %lX, logged %d, combat %d, quieted %d, "
                "alive %d\n",
                enc.seen, (unsigned long)enc.seed, enc.logged, g_world.dgroup.combat_state,
                enc.quieted, g_party.crew_alive);
    }
    return ok;
}

// The combat frame's log once an encounter has placed the enemy (CB's PC with the enemy's
// debris test, as OR-2 has it in combat with the enemy present).
// [DR-1.0.1 #229] The panel's token and combat_ai_update (CP_229 §4 FR). [DR-1.0.1 #231] The AI
// leaves no name (CP_231 §4 FR).
static const char *const PE[1] = {"combat panel"};

// "encounter", then PE.
static bool log_is_encounter_pe(void)
{
    const char *want[LOG_MAX];
    size_t n = 0;
    static const char *const head[1] = {"encounter"};
    cat3(want, COUNT(want), &n, head, 1, PE, COUNT(PE), NULL, 0);
    return log_is(want, n);
}

// ------------------------------------------------------------------ BS, ST: the base and the story

// BS-1: the base frame: P, the World ([DR-1.0.1 #162] but the arcs) and the party unchanged, one
// draw.
UTEST(frame, BS_1_base)
{
    begin();
    static World before;
    static PARTY party_before;
    memcpy(&before, &g_world, sizeof before);
    memcpy(&party_before, &g_party, sizeof party_before);
    frame_run();
    EXPECT_TRUE(LOG_IS(P));
    arcs_base(&before);
    EXPECT_EQ(0, memcmp(&before, &g_world, sizeof before));
    EXPECT_EQ(0, memcmp(&party_before, &g_party, sizeof party_before));
    DRAWS(1);
}

// ST-1: stage 7 with its argument, count 5 and the trigger: encounter_start first (the trigger
// still 1 at it), count 6, trigger 0. [DR-1.0.1 #225] On the sandbox, the real encounter (CP_225
// EA-F): its anchor first, at the seed (no draw before it), the trigger 1 there; then the frame in
// combat (PE).
UTEST(frame, ST_1_stage_7)
{
    SANDBOX_CASE();
    begin();
    ASSERT_TRUE(enc_fixture());
    WorldDgroup *d = &g_world.dgroup;
    d->story_stage = 7;
    d->story_arg = 1;
    d->story_count = 5;
    d->story_trigger = 1;
    hk.trigger_at_encounter = -1;
    frame_run();
    EXPECT_TRUE(log_is_encounter_pe());
    EXPECT_TRUE(enc_done(SEED, 0));
    EXPECT_EQ(N(1), N(hk.trigger_at_encounter));
    EXPECT_EQ(N(6), N(d->story_count));
    EXPECT_EQ(N(0), N(d->story_trigger));
}

// ST-2: stage 7 short of one condition each (count 6, no argument, no trigger, in combat), and
// stage 8: no encounter_start, the count and trigger kept. [DR-1.0.1 #165] The docking row is ST-4
// (CP_165 D-7).
UTEST(frame, ST_2_stage_7_conditions)
{
    static const struct {
        int16_t stage, arg, count, trigger;
        uint8_t combat;
    } rows[5] = {
        {7, 1, 6, 1, 0}, {7, 0, 5, 1, 0}, {7, 1, 5, 0, 0}, {7, 1, 5, 1, 1}, {8, 1, 5, 1, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->story_stage = rows[i].stage;
        d->story_arg = rows[i].arg;
        d->story_count = rows[i].count;
        d->story_trigger = rows[i].trigger;
        d->combat_state = rows[i].combat;
        frame_run();
        EXPECT_EQ(0, log_count("encounter")); // [DR-1.0.1 #225]
        EXPECT_EQ(N(rows[i].count), N(d->story_count));
        EXPECT_EQ(N(rows[i].trigger), N(d->story_trigger));
    }
}

// [DR-1.0.1 #165] ST-4 (sandbox: the real orbit menu, CP_165 D-7): ST-2's docking row, stage 7
// docking: no encounter_start, the count and trigger kept; the menu opened and closed
// (quit_to_dos 1: its line).
UTEST(frame, ST_4_stage_7_docking)
{
    SANDBOX_CASE();
    begin();
    // [DR-1.0.1 #161] The levels and healing read the crew file (CP_161 §4).
    ASSERT_TRUE(dk_current());
    ASSERT_TRUE(menus_sandbox(true));
    b_ctl[0].id = 0x30;
    WorldDgroup *d = &g_world.dgroup;
    d->story_stage = 7;
    d->story_arg = 1;
    d->story_count = 5;
    d->story_trigger = 1;
    d->docking = 1;
    memcpy(d->planets[0].name, "ANADIA", 7);
    g_sf3.quit_to_dos = 1;
    frame_run();
    EXPECT_EQ(0, log_count("encounter")); // [DR-1.0.1 #225]
    EXPECT_EQ(N(5), N(d->story_count));
    EXPECT_EQ(N(1), N(d->story_trigger));
    EXPECT_EQ(N(0x14), N(line_color("CAPT, now orbiting ANADIA.")));
}

// ST-3: stage 9 with the trigger: the trigger 0 at encounter_start; in combat none. [DR-1.0.1 #225]
// On the sandbox, the real encounter (CP_225 EA-F): its anchor first, at the seed, the trigger 0
// there; then the frame in combat (PE). The combat row is ST-3b, without files.
UTEST(frame, ST_3_stage_9)
{
    SANDBOX_CASE();
    begin();
    ASSERT_TRUE(enc_fixture());
    WorldDgroup *d = &g_world.dgroup;
    d->story_stage = 9;
    d->story_trigger = 1;
    hk.trigger_at_encounter = -1;
    frame_run();
    EXPECT_TRUE(log_is_encounter_pe());
    EXPECT_TRUE(enc_done(SEED, 0));
    EXPECT_EQ(N(0), N(hk.trigger_at_encounter));
    EXPECT_EQ(N(0), N(d->story_trigger));
}

// [DR-1.0.1 #225] ST-3b: ST-3's combat row (CP_225 EA-F): stage 9 with the trigger in combat: no
// encounter, the trigger kept.
UTEST(frame, ST_3b_stage_9_combat)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->story_stage = 9;
    d->story_trigger = 1;
    d->combat_state = 1;
    frame_run();
    EXPECT_EQ(0, log_count("encounter"));
    EXPECT_EQ(N(1), N(d->story_trigger));
}

// -------------------------------------------------------------------- GU, KY, FW: the GUI event

// GU-1: no event pending and no GUI state: a type-6 V is not read: P only, no line.
UTEST(frame, GU_1_not_pending)
{
    begin();
    event(6, 'V');
    frame_run();
    EXPECT_TRUE(LOG_IS(P));
    EXPECT_EQ(0, lines());
    DRAWS(1);
}

// GU-2: V, v pending, and V with GUI state 4 (bit 1 clear) but nothing pending: "VERSION 1.1" in
// colour 7 first, then P; the pending flag 0.
UTEST(frame, GU_2_version)
{
    static const struct {
        uint8_t pending;
        uint16_t state;
        int16_t code;
    } rows[3] = {{1, 0, 'V'}, {1, 0, 'v'}, {0, 4, 'V'}};
    static const char *const head[1] = {"line: VERSION 1.1"};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.gui_event_pending = rows[i].pending;
        g_gui_state = rows[i].state;
        event(6, rows[i].code);
        frame_run();
        EXPECT_TRUE(log_is_head_p(head, 1));
        EXPECT_EQ(N(7), N(line_color("VERSION 1.1")));
        EXPECT_EQ(N(0), N(g_world.dgroup.gui_event_pending));
        DRAWS(1);
    }
}

// GU-3: a pending hotkey of each group: the redraw, the group's handler, the redraw, then P; group
// 65h has none. The flag 0 after. [DR-1.0.1 #163] Each redraw the strip, clearvw alone (the event
// pending); group 65h's two show as one (CP_163 D-5). [DR-1.0.1 #164] With the anchor (PA) between
// the last strip and the panel (CP_164 D-5). [DR-1.0.1 #165] Group 63h's row is GU-6 (CP_165 D-7).
// [DR-1.0.1 #235] The handlers are ported (CP_235 §4 GU-3): row B's id 16h (SHEAR) with
// rigging_hits_dealt 2 prints its refusal between the strips and sets enemy_tactic_time to the
// frame count (12345h, not 777); SHEAR clears the pending flag before the second redraw, whose
// strip is then the bow view's ("strip bowvw"); row C's id 16h (the travel panel's stop) with the
// autopilot on and the clock 7FFFh turns the autopilot off and the clock 19/1, its two strips
// showing as one; row B2's id 31h changes nothing; row D as before.
UTEST(frame, GU_3_groups)
{
    enum { ROW_B, ROW_B2, ROW_C, ROW_D };
    static const struct {
        int16_t key;
        int16_t id; // [DR-1.0.1 #235] the control's id, 0 to keep the base's
    } rows[4] = {{'B', 0x16}, {'B', 0}, {'C', 0x16}, {'D', 0}};
    static const char *const shear[3] = {"strip", "line: THEY HAVEN'T ANY RIGGING LEFT TO SHEAR!",
                                         "strip bowvw"};
    static const char *const one[1] = {"strip"};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        SF3_GAME *g = &g_world.game;
        size_t ctl = rows[i].key == 'B' ? 1 : (rows[i].key == 'C' ? 2 : 3);
        if (rows[i].id != 0) {
            b_ctl[ctl].id = rows[i].id;
        }
        g->rigging_hits_dealt = 2;
        g->enemy_tactic_time = 777;
        d->frame_count = 0x12345;
        d->autopilot = 1;
        d->clock_steps = 0x7FFF;
        d->clock_seconds = 0x7FFF;
        d->gui_event_pending = 1;
        event(6, rows[i].key);
        anchor(); // [DR-1.0.1 #164]
        frame_run();
        if (i == ROW_B) {
            EXPECT_TRUE(log_is_head_pa(shear, 3));
            EXPECT_EQ(N(0x14), N(line_color("THEY HAVEN'T ANY RIGGING LEFT TO SHEAR!")));
            EXPECT_EQ(N(0x12345), N(g->enemy_tactic_time));
        } else {
            EXPECT_TRUE(log_is_head_pa(one, 1));
            EXPECT_EQ(N(777), N(g->enemy_tactic_time));
        }
        EXPECT_EQ(N(i == ROW_C ? 0 : 1), N(d->autopilot));
        EXPECT_EQ(N(i == ROW_C ? 19 : 0x7FFF), N(d->clock_steps));
        EXPECT_EQ(N(i == ROW_C ? 1 : 0x7FFF), N(d->clock_seconds));
        EXPECT_EQ(N(0), N(d->gui_event_pending));
        DRAWS(1);
    }
}

// [DR-1.0.1 #192] The real DISK menu's anchor (CP_192 §4): at the first sight of a control of id
// 20 after b_ctl[0] (DISK chained), the observer, "disk", the pending flag kept, disk_key's make
// and break pushed.
static uint8_t disk_key;
static bool disk_opened;

static void disk_seen(void)
{
    if (disk_opened || b_ctl[0].next == NULL || b_ctl[0].next->id != 20) {
        return;
    }
    disk_opened = true;
    observe();
    log_push("disk", NO_COLOR);
    hk.pending_at_disk = g_world.dgroup.gui_event_pending;
    HostInput make = {HOST_KEY, disk_key, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, disk_key, false, false, 0, 0, 0, 0};
    (void)host_push_input(&make);
    (void)host_push_input(&brk);
}

// The DISK menu's anchor armed with its key (L or ESC).
static void disk_arm(uint8_t scan)
{
    disk_key = scan;
    disk_opened = false;
    time_cb = disk_seen;
}

// GU-4 (sandbox; [DR-1.0.1 #165] the real sysmenu_run's DISK as the anchor: CP_165 D-7):
// sysmenu_run leaves a start mode: the frame ends there, the flag still 1, no draw.
// [DR-1.0.1 #192] The real DISK menu's LOAD (L) sets start mode 1 (CP_192 §4).
UTEST(frame, GU_4_start_mode)
{
    SANDBOX_CASE();
    begin();
    ASSERT_TRUE(menus_sandbox(false));
    g_world.dgroup.gui_event_pending = 1;
    event(6, 'A');
    disk_arm(0x26); // [DR-1.0.1 #192] L
    hk.pending_at_disk = 9;
    frame_run();
    time_cb = NULL;
    // [DR-1.0.1 #163] [DR-1.0.1 #165] [DR-1.0.1 #192]
    static const char *const want[2] = {"strip", "disk"};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(1), N(g_sf3.start_mode));
    EXPECT_EQ(N(1), N(hk.pending_at_disk));
    EXPECT_EQ(N(1), N(g_world.dgroup.gui_event_pending));
    DRAWS(0);
}

// [DR-1.0.1 #165] GU-6 (sandbox: GU-3's row A, CP_165 D-7): group 63h's DISK (id 1) runs the real
// sysmenu_run: the redraw, disk_menu with the flag still 1, the redraw, then PA; the flag 0 after,
// the base's nine enemy images freed and NULL (not docking). [DR-1.0.1 #192] The real DISK menu,
// left by ESC (CP_192 §4).
UTEST(frame, GU_6_sysmenu)
{
    SANDBOX_CASE();
    begin();
    ASSERT_TRUE(menus_sandbox(false));
    ASSERT_TRUE(g_sf3.enemy_ship_images[8] != NULL);
    size_t live = mem_test_live();
    g_world.dgroup.gui_event_pending = 1;
    event(6, 'A');
    hk.pending_at_disk = 9;
    disk_arm(0x01); // [DR-1.0.1 #192] ESC
    anchor();
    frame_run();
    time_cb = NULL;
    static const char *const head[3] = {"strip", "disk", "strip"}; // [DR-1.0.1 #192]
    EXPECT_TRUE(log_is_head_pa(head, 3));
    EXPECT_EQ(N(1), N(hk.pending_at_disk));
    EXPECT_EQ(N(0), N(g_world.dgroup.gui_event_pending));
    for (int i = 0; i < 9; i++) {
        EXPECT_TRUE(g_sf3.enemy_ship_images[i] == NULL);
    }
    EXPECT_EQ(N(live - 9), N(mem_test_live()));
    DRAWS(1);
}

static GADGET g_slider_ctl;
static GUI_SLIDER g_slider_rec;

// GU-5: a slider holding the mouse (g_gui_state 2 after the dispatch): it reports, but no handler
// and no redraw run: P only.
UTEST(frame, GU_5_slider_holds)
{
    begin();
    memset(&g_slider_ctl, 0, sizeof g_slider_ctl);
    memset(&g_slider_rec, 0, sizeof g_slider_rec);
    g_slider_ctl.id = 0x50;
    g_slider_ctl.type = 2;
    g_slider_ctl.x = 100;
    g_slider_ctl.y = 100;
    g_slider_ctl.w = 40;
    g_slider_ctl.h = 6;
    g_slider_ctl.state = 1;
    g_slider_ctl.data = &g_slider_rec;
    g_slider_rec.max = 38;
    g_slider_rec.knob_end = 10;
    g_gui_state = 2;
    g_gui_active = &g_slider_ctl;
    frame_run();
    EXPECT_TRUE(LOG_IS(P));
    EXPECT_EQ(N(2), N(g_gui_state));
    DRAWS(1);
}

// KY-1: F6 pending, view 300h, dust 0 and 29 active: view 0, both inactive, 20 dust updates, the
// redraw, then P. [DR-1.0.1 #163] The updates by the shift's decay from 25 to 5, the redraw the
// strip with bowvw (CP_163 D-5). [DR-1.0.1 #164] With the anchor (PA) after it (CP_164 D-5).
UTEST(frame, KY_1_f6)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->gui_event_pending = 1;
    d->ship_obj.view = 0x300;
    d->space_dust[0].active = 1;
    d->space_dust[29].active = 1;
    d->dust_shift = 25;
    event(6, -0x40);
    anchor(); // [DR-1.0.1 #164]
    frame_run();
    static const char *const head[1] = {"strip bowvw"};
    EXPECT_TRUE(log_is_head_pa(head, 1));
    EXPECT_EQ(N(5), N(d->dust_shift));
    EXPECT_EQ(N(0), N(d->ship_obj.view));
    EXPECT_EQ(N(0), N(d->space_dust[0].active));
    EXPECT_EQ(N(0), N(d->space_dust[29].active));
    DRAWS(1);
}

// KY-2: F7 300h, F8 100h, each with the redraw; F9 200h with KY-1's dust and updates.
// [DR-1.0.1 #163] The redraws portvw, starvw and sternvw; the shift 25 kept, or 5 after F9's.
// [DR-1.0.1 #164] With the anchor (PA) after each (CP_164 D-5).
UTEST(frame, KY_2_f7_f8_f9)
{
    static const struct {
        int16_t code, view;
        bool dust;
        const char *strip;
    } rows[3] = {{-0x41, 0x300, false, "strip portvw"},
                 {-0x42, 0x100, false, "strip starvw"},
                 {-0x43, 0x200, true, "strip sternvw"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->gui_event_pending = 1;
        d->ship_obj.view = 0x55;
        d->space_dust[29].active = 1;
        d->dust_shift = 25;
        event(6, rows[i].code);
        anchor(); // [DR-1.0.1 #164]
        frame_run();
        EXPECT_EQ(N(rows[i].view), N(d->ship_obj.view));
        const char *head[1] = {rows[i].strip};
        EXPECT_TRUE(log_is_head_pa(head, 1));
        EXPECT_EQ(N(rows[i].dust ? 5 : 25), N(d->dust_shift));
        if (rows[i].dust) {
            EXPECT_EQ(N(0), N(d->space_dust[29].active));
        } else {
            EXPECT_EQ(N(1), N(d->space_dust[29].active));
        }
    }
}

// KY-3: the neighbours: F5, F10, W, a press (type 3) of F6's code, F6 while spelljamming: the view
// and the dust unchanged, no stub before the frame's first. [DR-1.0.1 #163] P alone (no strip),
// the shift 25 kept (no update: CP_163 D-5).
UTEST(frame, KY_3_neighbours)
{
    static const struct {
        int16_t type, code, jamming;
    } rows[5] = {{6, -0x3F, 0}, {6, -0x44, 0}, {6, 'W', 0}, {3, -0x40, 0}, {6, -0x40, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->gui_event_pending = 1;
        d->ship_obj.view = 0x300;
        d->ship_obj.spelljamming = rows[i].jamming;
        d->space_dust[29].active = 1;
        d->dust_shift = 25;
        event(rows[i].type, rows[i].code);
        frame_run();
        EXPECT_TRUE(LOG_IS(P));
        EXPECT_EQ(N(25), N(d->dust_shift));
        EXPECT_EQ(N(0x300), N(d->ship_obj.view));
        EXPECT_EQ(N(1), N(d->space_dust[29].active));
    }
}

// KY-4: Space while spelljamming: with a course and a jam mode fast travel; without either, or not
// spelljamming, none.
UTEST(frame, KY_4_space)
{
    static const struct {
        int16_t jamming;
        uint8_t legs, jam, want;
    } rows[4] = {{1, 1, 1, 1}, {1, 0, 1, 0}, {1, 1, 0, 0}, {0, 1, 1, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->gui_event_pending = 1;
        d->ship_obj.spelljamming = rows[i].jamming;
        d->route_legs = rows[i].legs;
        d->jam_mode = rows[i].jam;
        event(6, ' ');
        frame_run();
        EXPECT_EQ(N(rows[i].want), N(d->fast_travel));
    }
}

// FW-1: event types 0Eh and 10h fire before the frame's first stub; 0Dh and 0Fh do not.
// [DR-1.0.1 #230] fire_weapons is ported (CP_230 §4 FR): a firing row's head is its line in 14h
// (no weapon ready), and the fight's start shows: hostility 66 + the frame's first draw by 30,
// fight_started 1, the combat song, enemy_tactic_time the frame count; the others start nothing.
UTEST(frame, FW_1_fire)
{
    static const struct {
        int16_t type;
        bool fires;
    } rows[4] = {{0x0E, true}, {0x10, true}, {0x0D, false}, {0x0F, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        event(rows[i].type, 0);
        frame_run();
        SF3_GAME *game = &g_world.game;
        if (rows[i].fires) {
            static const char *const head[1] = {"line: SORRY, CAP'N, NO WEAPONS READY."};
            EXPECT_TRUE(log_is_head_p(head, 1));
            EXPECT_EQ(N(0x14), N(line_color("SORRY, CAP'N, NO WEAPONS READY.")));
            EXPECT_EQ(N(66 + roll_at(SEED, 1, 30)), N(game->hostility));
            EXPECT_EQ(N(1), N(game->fight_started));
            EXPECT_EQ(N(2), N(g_world.dgroup.travel_song));
            EXPECT_EQ(N(g_world.dgroup.frame_count), N(game->enemy_tactic_time));
        } else {
            EXPECT_TRUE(LOG_IS(P));
            EXPECT_EQ(N(0), N(game->hostility));
            EXPECT_EQ(N(0), N(game->fight_started));
        }
    }
}

// ------------------------------------------------------------------ CB, SP, BA: before the view

// The combat frame's log with no object in view (CP_152 §4's P in combat; [DR-1.0.1 #153] without
// travel_day_update, CP_153 D-7; [DR-1.0.1 #159] without ship_collision_test, CP_159 D-13;
// [DR-1.0.1 #162] without combat_arcs_update, the stars, the sun and the planets, CP_162 §4).
// [DR-1.0.1 #163] Without the dust and the bounce (CP_163 D-5). [DR-1.0.1 #164] Without
// shot_impacts_update (CP_164 D-5).
// [DR-1.0.1 #229] The panel's token and combat_ai_update (CP_229 §4 FR). [DR-1.0.1 #231] The AI
// leaves no name (CP_231 §4 FR).
static const char *const PC[1] = {"combat panel"};

// [DR-1.0.1 #229] Our weapon 0 and the enemy's weapon 9 with an id and charges, fired at 0:00 with
// reload 0 and timer 0: overdue at any later second (CP_229 §4 FR CB-1, CB-2).
static void reload_set(void)
{
    SF3_GAME *game = &g_world.game;
    game->weapons[0].id = 1;
    game->weapons[0].charges = 1;
    game->enemy_weapons[9].id = 1;
    game->enemy_weapons[9].charges = 1;
}

// CB-1: in combat both reloads after combat_arcs_update; our small arms re-armed at 3 s.
// [DR-1.0.1 #229] The reloads by their effect: our weapon 0 and the enemy's 9 ready (CP_229 §4).
UTEST(frame, CB_1_reload)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    reload_set();
    d->combat_state = 1;
    d->minute = 5;
    d->second = 13;
    game->small_arms_minute = 5;
    game->small_arms_second = 10;
    game->enemy_small_arms_minute = 5;
    game->enemy_small_arms_second = 11;
    frame_run();
    EXPECT_TRUE(LOG_IS(PC));
    EXPECT_EQ(N(1), N(game->small_arms_ready));
    EXPECT_EQ(N(0), N(game->enemy_small_arms_ready));
    EXPECT_EQ(N(0x80), N(game->weapons[0].flags)); // [DR-1.0.1 #229]
    EXPECT_EQ(N(0x80), N(game->enemy_weapons[9].flags));
    DRAWS(1);
}

// CB-2: 2 s keeps them; ready stays; minute 600 against 0 wraps negative in 16 bits; the enemy's
// the same; out of combat no reload and the flags unchanged. [DR-1.0.1 #229] The reloads by their
// effect: our weapon 0 and the enemy's 9 ready in combat (but at minute 600: the 16-bit wrap),
// neither out of it (CP_229 §4).
UTEST(frame, CB_2_small_arms)
{
    static const struct {
        int16_t minute;
        int32_t second;
        uint8_t sa_minute, sa_second, ready, combat, want;
    } rows[5] = {{5, 12, 5, 10, 0, 1, 0},
                 {5, 12, 5, 10, 1, 1, 1},
                 {600, 13, 0, 10, 0, 1, 0},
                 {5, 13, 5, 10, 0, 0, 0},
                 {5, 14, 5, 10, 0, 1, 1}};
    for (size_t side = 0; side < 2; side++) {
        for (size_t i = 0; i < COUNT(rows); i++) {
            begin();
            WorldDgroup *d = &g_world.dgroup;
            SF3_GAME *game = &g_world.game;
            d->combat_state = rows[i].combat;
            d->minute = rows[i].minute;
            d->second = rows[i].second;
            uint8_t *ready = side == 0 ? &game->small_arms_ready : &game->enemy_small_arms_ready;
            if (side == 0) {
                game->small_arms_minute = rows[i].sa_minute;
                game->small_arms_second = rows[i].sa_second;
                game->enemy_small_arms_ready = 1;
            } else {
                game->enemy_small_arms_minute = rows[i].sa_minute;
                game->enemy_small_arms_second = rows[i].sa_second;
                game->small_arms_ready = 1;
            }
            *ready = rows[i].ready;
            reload_set(); // [DR-1.0.1 #229]
            // [DR-1.0.1 #231] The enemy at 1000, beyond its small arms' reach, so the real AI's
            // volley leaves their ready byte (CP_231 §4 FR).
            d->enemy_dist = 1000;
            frame_run();
            EXPECT_EQ(N(rows[i].want), N(*ready));
            // Minute 600 wraps the reload's elapsed negative too (CP_229 F-2): not ready.
            uint16_t flags = rows[i].combat != 0 && rows[i].minute != 600 ? 0x80 : 0;
            EXPECT_EQ(N(flags), N(game->weapons[0].flags));
            EXPECT_EQ(N(flags), N(game->enemy_weapons[9].flags));
        }
    }
}

// [DR-1.0.1 #231] AI-F1 (CP_231 §4 FR): the real AI in a combat frame, the enemy talking (tactic 2)
// at 999, not yet hailed: its hail "THEY ARE HAILING US." in 07h right after the combat panel's
// token, hailed 1, the frame's one draw.
UTEST(frame, AI_F1_hail)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->combat_state = 1;
    d->enemy_dist = 999;
    g_world.game.enemy_tactic = 2;
    frame_run();
    static const char *const want[2] = {"combat panel", "line: THEY ARE HAILING US."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(0x07), N(line_color("THEY ARE HAILING US.")));
    EXPECT_EQ(N(1), N(g_world.game.hailed));
    DRAWS(1);
}

// SP-1: debris spawning: in a field one draw and a spawn; spelljamming none; out of jam mode a
// roll of 4 under the chance 5 two draws and a spawn, a roll of 5 one draw and none. The spawn
// comes after combat_arcs_update. [DR-1.0.1 #163] By the spawn's effect (CP_163 D-5): debris_max 4,
// slot 0 filled with the spawn's 5 draws (6 and 7 in all), at 3000 + the distance roll in the
// field and 5000 + it outside, straight ahead (turn 0, heading 0) and moved once along the
// heading 200h of a seed whose heading roll is 20: y = the distance - (speed + 1).
UTEST(frame, SP_1_spawn)
{
    // The seeds: the field's heading roll (draw 5) 20; the far spawn's chance roll (draw 1) 4 and
    // heading roll (draw 6) 20; the chance roll 5.
    uint32_t seed_field = 1;
    while (roll_at(seed_field, 5, 40) != 20) {
        seed_field++;
    }
    uint32_t seed4 = 1;
    while (roll_at(seed4, 1, 100) != 4 || roll_at(seed4, 6, 40) != 20) {
        seed4++;
    }
    uint32_t seed5 = 1;
    while (roll_at(seed5, 1, 100) != 5) {
        seed5++;
    }
    static const struct {
        uint8_t field, jam;
        int which, draws, dist_at;
        int32_t base;
        bool spawn;
    } rows[4] = {{1, 0, 0, 6, 1, 3000, true},
                 {0, 1, 0, 0, 0, 0, false},
                 {0, 0, 4, 7, 2, 5000, true},
                 {0, 0, 5, 1, 0, 0, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->in_asteroid_field = rows[i].field;
        d->jam_mode = rows[i].jam;
        d->spawn_chance = 5;
        d->debris_max = 4;
        uint32_t seed = rows[i].which == 4 ? seed4 : rows[i].which == 5 ? seed5 : seed_field;
        g_rand.seed = seed;
        g_world.game.asteroid_duration = 0x7FFFFFFF;
        frame_run();
        EXPECT_EQ(N(seed_after(seed, rows[i].draws)), N(g_rand.seed));
        const SPACE_OBJECT *o = &d->debris[0];
        EXPECT_EQ(N(rows[i].spawn ? 1 : 0), N(o->view));
        if (rows[i].spawn) {
            int32_t dist = rows[i].base + roll_at(seed, rows[i].dist_at, 1000);
            int32_t speed = 8 + roll_at(seed, rows[i].dist_at + 5, 20);
            EXPECT_EQ(N(0x200), N(o->heading));
            EXPECT_EQ(N(speed), N(o->speed));
            EXPECT_EQ(N(0), N(o->pos.x));
            EXPECT_EQ(N(dist - (speed + 1)), N(o->pos.y));
            EXPECT_EQ(N(1), N(o->kind));
        }
        EXPECT_EQ(N(0), N(d->debris[1].view));
    }
}

// BA-1: the button animations: on, an MDA-labelled button's animation steps (frame 1 to 2); off,
// it stays.
static uint8_t ba_data[64];
static MDA_ANIM ba_anim;

UTEST(frame, BA_1_anims)
{
    for (int on = 1; on >= 0; on--) {
        begin();
        memset(ba_data, 0, sizeof ba_data);
        ba_data[8] = 5;
        ba_data[0x10] = 0x30;
        ba_data[0x30] = 0xFF;
        memset(&ba_anim, 0, sizeof ba_anim);
        ba_anim.data = ba_data;
        ba_anim.frame = 1;
        b_ctl[3].flags = 0xC0;
        b_rec[3].label = &ba_anim;
        g_prefs.button_anims = (uint8_t)on;
        frame_run();
        EXPECT_EQ(N(on != 0 ? 2 : 1), N(ba_anim.frame));
        EXPECT_TRUE(LOG_IS(P));
    }
}

// -------------------------------------------------------------- SK, CA, SR: the sky and the stars

// The sky's fill at the view's two corners, from sun_dist at (x, y) with the heading; the target
// filled with EEh first.
static void sky_case(int32_t sun_dist, int32_t x, int32_t y, int16_t heading)
{
    begin();
    memset(tgt->bits, 0xEE, (size_t)W * H);
    WorldDgroup *d = &g_world.dgroup;
    d->sun_dist = sun_dist;
    d->ship_obj.pos.sys_x = x;
    d->ship_obj.pos.sys_y = y;
    d->ship_obj.heading = heading;
    frame_run();
}

#define SKY_IS(c)                                                                                  \
    do {                                                                                           \
        EXPECT_EQ(N(c), N(px(8, 7)));                                                              \
        EXPECT_EQ(N(c), N(px(0xA7, 0x8E)));                                                        \
    } while (0)

// SK-1: below 28000, and negative, colour 0; 28000 at (0, 30000) heading 0: 31.
UTEST(frame, SK_1_near)
{
    sky_case(27999, 0, 30000, 0);
    SKY_IS(0);
    sky_case(-1, 0, 30000, 0);
    SKY_IS(0);
    sky_case(28000, 0, 30000, 0);
    SKY_IS(31);
    EXPECT_TRUE(LOG_IS(P));
}

// SK-2: the step of 875: 28874 still 31, 28875 30.
UTEST(frame, SK_2_step)
{
    sky_case(28874, 0, 30000, 0);
    SKY_IS(31);
    sky_case(28875, 0, 30000, 0);
    SKY_IS(30);
}

// SK-3: at (0, -30000) the angle is 200h, m 200h adds 8: 35000 (q 8) gives 31, 34999 (q 7) 32,
// above 31: 0.
UTEST(frame, SK_3_limit)
{
    sky_case(35000, 0, -30000, 0);
    SKY_IS(31);
    sky_case(34999, 0, -30000, 0);
    SKY_IS(0);
}

// SK-4: q 10 at 36750: (30000, 0) heading 0, a 256: 25; (-30000, 0) heading 1023, a 768, m 255:
// 24; (15000, -25981) heading 0, a 427: 27.
UTEST(frame, SK_4_quadrants)
{
    sky_case(36750, 30000, 0, 0);
    SKY_IS(25);
    sky_case(36750, -30000, 0, 1023);
    SKY_IS(24);
    sky_case(36750, 15000, -25981, 0);
    SKY_IS(27);
}

// SK-5: the fill's edges: the pixels just outside the view untouched.
UTEST(frame, SK_5_edges)
{
    sky_case(28000, 0, 30000, 0);
    SKY_IS(31);
    EXPECT_EQ(N(0xEE), N(px(7, 7)));
    EXPECT_EQ(N(0xEE), N(px(0xA8, 0x8E)));
    EXPECT_EQ(N(0xEE), N(px(8, 6)));
    EXPECT_EQ(N(0xEE), N(px(8, 0x8F)));
}

// [DR-1.0.1 #153] CA-1's new day: day 1 against encounter_day 0, asteroid_day 1 (no asteroid
// roll), story stage 1 with story_arg 20 (19 days: the day's chance 100), the view's corner EEh.
static void ca_day(void)
{
    WorldDgroup *d = &g_world.dgroup;
    d->day = 1;
    g_world.game.encounter_day = 0;
    g_world.game.asteroid_day = 1;
    d->story_stage = 1;
    d->story_arg = 20;
    memset(tgt->bits, 0xEE, (size_t)W * H);
    hk.trigger_at_encounter = -1;
}

// CA-1: CALENDAR_DAY's run after the sky's fill, before the stars, read by travel_day_update's
// effect ([DR-1.0.1 #153] CP_153 D-7): its encounter_start right after combat_arcs_update, the
// fill's 0 at the corner and story_trigger 1 at it, encounter_day 1, one draw more than BS-1. CA-2:
// without the subscription none of that. [DR-1.0.1 #225] On the sandbox, the real encounter
// (CP_225 EA-F): its anchor first, at the frame's spawn roll and the day's roll (2 draws), with the
// fill's 0 and the trigger 1 there; the frame then goes on in combat after its combat timers, so
// without the reloads (CA_TAIL). CA-2 is its own case, without files.
// [DR-1.0.1 #229] The panel's token and combat_ai_update (CP_229 §4 FR). [DR-1.0.1 #231] The AI
// leaves no name (CP_231 §4 FR).
static const char *const CA_TAIL[1] = {"combat panel"};

UTEST(frame, CA_1_calendar)
{
    SANDBOX_CASE();
    begin();
    ASSERT_TRUE(enc_fixture());
    ca_day();
    frame_run();
    const char *want[LOG_MAX];
    size_t n = 0;
    static const char *const head[1] = {"encounter"};
    cat3(want, COUNT(want), &n, head, 1, CA_TAIL, COUNT(CA_TAIL), NULL, 0);
    EXPECT_TRUE(log_is(want, n));
    EXPECT_TRUE(enc_done(SEED, 2));
    EXPECT_TRUE(hk.day_seen);
    EXPECT_EQ(N(0), N(hk.pixel_at_day));
    EXPECT_EQ(N(1), N(hk.trigger_at_encounter));
    EXPECT_EQ(N(1), N(g_world.game.encounter_day));
}

// [DR-1.0.1 #225] CA-2: CA-1's day without the subscription: none of that (CP_225 EA-F).
UTEST(frame, CA_2_no_calendar)
{
    begin();
    tick_reset();
    ca_day();
    frame_run();
    EXPECT_TRUE(LOG_IS(P));
    EXPECT_FALSE(hk.day_seen);
    EXPECT_EQ(N(0), N(g_world.dgroup.story_trigger));
    EXPECT_EQ(N(0), N(g_world.game.encounter_day));
    DRAWS(1);
}

// SR-1: the stars at heading + view & 3FFh (3F0h + 100h: F0h) from the first to the 100th, the
// heading restored. [DR-1.0.1 #162] By their pixels (CP_162 §4): stars 0 and 99 in our ship's
// cell at (995, 98), straight ahead only at F0h, drawn at column 88 of rows 17 and 27 in their
// colours; star 50 at (-98, 995), ahead only at 3F0h, not drawn (row 37 keeps the sky's 0).
UTEST(frame, SR_1_stars)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->ship_obj.heading = 0x3F0;
    d->ship_obj.view = 0x100;
    static const struct {
        int i;
        int32_t x, y;
        int16_t row, color;
    } stars[3] = {{0, 995, 98, 10, 0x31}, {99, 995, 98, 20, 0x32}, {50, -98, 995, 30, 0x33}};
    for (size_t k = 0; k < COUNT(stars); k++) {
        SPACE_STAR *s = &d->stars[stars[k].i];
        s->pos = d->ship_obj.pos;
        s->pos.x = stars[k].x;
        s->pos.y = stars[k].y;
        s->y = stars[k].row;
        s->color = stars[k].color;
    }
    frame_run();
    EXPECT_EQ(N(0x31), N(px(88, 17)));
    EXPECT_EQ(N(0x32), N(px(88, 27)));
    EXPECT_EQ(N(0), N(px(88, 37)));
    EXPECT_EQ(N(0x3F0), N(d->ship_obj.heading));
}

// ------------------------------------------------------------------ SU, PL, DS: the sun and
// planets

// SU-1: the sun projects into record 0 as it is (no clear before it); sun_dist its distance.
// [DR-1.0.1 #162] Our ship at sys (289, 0): the sun beside it (not drawn) leaves the pattern but
// its distance 289, read at the first warning's line (CP_162 §4).
UTEST(frame, SU_1_sun)
{
    begin();
    sprite_fill(&g_sf3.view_sprites[0]);
    g_world.dgroup.ship_obj.pos.sys_x = 289;
    frame_run();
    ASSERT_TRUE(hk.warn_seen);
    EXPECT_TRUE(sprite_filled_but(&hk.r0_at_warn, 289));
    EXPECT_EQ(N(289), N(g_world.dgroup.sun_dist));
}

// SU-2: the warnings by record 0's distance: the state, the distance, the state after and the
// line (colour 4, right after the sun's projection). [DR-1.0.1 #162] The distance is our ship's
// sys_x (the sun beside it); 65535 is isqrt_long's largest (CP_162 §4).
UTEST(frame, SU_2_warnings)
{
    static const struct {
        int32_t state, dist, want, line;
    } rows[14] = {{0, 291, 0, 0}, {0, 290, 0, 0}, {0, 289, 2, 1},   {2, 200, 2, 0}, {2, 199, 4, 2},
                  {4, 100, 4, 0}, {4, 99, 6, 3},  {6, 50, 6, 0},    {1, 0, 1, 0},   {3, 0, 3, 0},
                  {7, 0, 7, 0},   {2, 291, 0, 0}, {2, 65535, 0, 0}, {5, 10, 5, 0}};
    static const char *const text[4] = {NULL, "APPROACHING THE SUN.",
                                        "THE SHIP IS GETTING VERY HOT.",
                                        "PARTS OF THE SHIP ARE CHARRING FROM THE SUN'S HEAT!"};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.sun_warning = (uint8_t)rows[i].state;
        g_party.crew_positions[5] = 0; // 65535 is past the sphere's 33000: no line of its
        g_world.dgroup.ship_obj.pos.sys_x = rows[i].dist;
        frame_run();
        EXPECT_EQ(N(rows[i].want), N(g_world.dgroup.sun_warning));
        EXPECT_EQ(N(rows[i].line != 0 ? 1 : 0), N(lines()));
        if (rows[i].line != 0) {
            char want[LOG_NAME];
            snprintf(want, sizeof want, "line: %s", text[rows[i].line]);
            EXPECT_EQ(N(4), N(line_color(text[rows[i].line])));
            // [DR-1.0.1 #162] The first entry: nothing before the sun leaves a name.
            EXPECT_EQ(N(0), N(log_find(want)));
        }
    }
}

// PL-1: planet counts 0, 1, 3: one projection each, record 0 zero at each. [DR-1.0.1 #162] By
// the effect (CP_162 §4): every planet's image in a mem_alloc block, the planets in other squares:
// the first count images freed, the rest kept. [DR-1.0.1 #163] Record 0 after the loop no longer
// shows: the dust leaves no name (CP_163 D-5).
UTEST(frame, PL_1_planets)
{
    static const uint8_t counts[3] = {0, 1, 3};
    for (size_t i = 0; i < COUNT(counts); i++) {
        begin();
        for (int k = 0; k < 8; k++) {
            g_sf3.planet_images[k] = mem_alloc("planet", 16);
            ASSERT_TRUE(g_sf3.planet_images[k] != NULL);
        }
        g_world.dgroup.planet_count = counts[i];
        frame_run();
        for (int k = 0; k < 8; k++) {
            EXPECT_EQ(N(k < counts[i] ? 1 : 0), N(g_sf3.planet_images[k] == NULL));
        }
        for (int k = counts[i]; k < 8; k++) {
            mem_free_wrapper(g_sf3.planet_images[k], NULL);
        }
    }
}

// PL-2: [DR-1.0.1 #162] the loop's stop (CP_152 R-1, CP_162 D-8): our ship at cell (1000, -1000)
// of planets 0 and 1's square (both at (-1000, 1000), size 330, scale 210): planet 0's 1 x 1 image
// is beyond the view (sx -100, w 0), planet 1's 4096 x 1 drawn (w 210: row 75 from column 8 to 92
// in 41h); planet 2, in another square with its image, is not reached (kept). [DR-1.0.1 #163]
// Record 0 after the loop no longer shows (CP_163 D-5).
static uint8_t raw_planet0[RAW_1X1], raw_planet1[9 + 4096];

UTEST(frame, PL_2_planet_stop)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->ship_obj.pos.cell_x = 1000;
    d->ship_obj.pos.cell_y = -1000;
    d->planet_count = 3;
    for (int k = 0; k < 2; k++) {
        d->planets[k].pos.sys_x = 1000;
        d->planets[k].pos.sys_y = 0;
        d->planets[k].unknown_24 = 1;
    }
    g_sf3.planet_images[0] = raw_make(raw_planet0, 1, 1, 0x40);
    g_sf3.planet_images[1] = raw_make(raw_planet1, 4096, 1, 0x41);
    uint8_t *kept = mem_alloc("planet2", 16);
    ASSERT_TRUE(kept != NULL);
    g_sf3.planet_images[2] = kept;
    memset(tgt->bits, 0xEE, (size_t)W * H);
    frame_run();
    EXPECT_TRUE(g_sf3.planet_images[2] == kept);
    EXPECT_EQ(N(0x41), N(px(8, 75)));
    EXPECT_EQ(N(0x41), N(px(92, 75)));
    EXPECT_EQ(N(0), N(px(93, 75)));
    EXPECT_EQ(N(0), N(px(50, 74)));
    mem_free_wrapper(kept, NULL);
}

// DS-1: not spelljamming the dust; spelljamming with a speed the streaks; at speed 0 neither.
// [DR-1.0.1 #163] By their pixels (CP_163 D-5): dust 0 at (10, 20) in 36h, at (67, 54) on the sky;
// streak 0 at (-20, -20), length 0, in 37h, at (68, 95).
UTEST(frame, DS_1_dust)
{
    static const struct {
        int16_t jamming;
        uint8_t speed;
        bool dust, streaks;
    } rows[3] = {{0, 2, true, false}, {1, 2, false, true}, {1, 0, false, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->ship_obj.spelljamming = rows[i].jamming;
        d->last_speed = rows[i].speed;
        d->space_dust[0].active = 7;
        d->space_dust[0].x = 10;
        d->space_dust[0].y = 20;
        d->space_dust[0].color = 0x36;
        d->jam_streaks[0].active = 7;
        d->jam_streaks[0].x = -20;
        d->jam_streaks[0].y = -20;
        d->jam_streaks[0].color = 0x37;
        frame_run();
        EXPECT_EQ(N(rows[i].dust ? 0x36 : 0), N(px(0x57 + 10, 0x4A - 20)));
        EXPECT_EQ(N(rows[i].streaks ? 0x37 : 0), N(px(0x58 - 20, 0x4B + 20)));
    }
}

// --------------------------------------------------------- SH, DB, EN, EF: the objects near by

// SH-1: in combat the shots by index, ours then the enemy's. [DR-1.0.1 #162] By geometry (CP_162
// §4): our [9] ahead at 1000 (shot_dist[9] 1000, record 0 ours); the enemy's [9] ahead at 1100;
// [0] of both ahead (ours at 1000 frame 0 into record 0, theirs at 1200 frame 1 into record 1,
// each from its frame's nine images); a shot behind (dist written only when visible: 77 kept) and
// one in another cell (not projected): 77 kept.
UTEST(frame, SH_1_shots)
{
    enum { OURS9, THEIRS9, BOTH0, BEHIND, CELL };
    for (int row = OURS9; row <= CELL; row++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->combat_state = 1;
        d->shot_dist[0] = 77;
        d->shot_dist[9] = 77;
        d->enemy_shot_dist[0] = 77;
        d->enemy_shot_dist[9] = 77;
        if (row == OURS9) {
            d->shots[9].speed = 1;
            place(&d->shots[9], 0, 1000, 0);
        } else if (row == THEIRS9) {
            d->enemy_shots[9].speed = 1;
            place(&d->enemy_shots[9], 0, 1100, 0);
        } else if (row == BOTH0) {
            d->shots[0].speed = 1;
            place(&d->shots[0], 0, 1000, 0);
            d->enemy_shots[0].speed = 1;
            d->enemy_shots[0].frame = 1;
            place(&d->enemy_shots[0], 0, 1200, 0);
        } else if (row == BEHIND) {
            d->shots[9].speed = 1;
            place(&d->shots[9], 0, -1000, 0);
        } else {
            d->shots[9].speed = 1;
            place(&d->shots[9], 0, 1000, 0);
            d->shots[9].pos.cell_x = 2;
        }
        frame_run();
        EXPECT_EQ(N(row == BOTH0 ? 1000 : 77), N(d->shot_dist[0]));
        EXPECT_EQ(N(row == OURS9 ? 1000 : 77), N(d->shot_dist[9]));
        EXPECT_EQ(N(row == BOTH0 ? 1200 : 77), N(d->enemy_shot_dist[0]));
        EXPECT_EQ(N(row == THEIRS9 ? 1100 : 77), N(d->enemy_shot_dist[9]));
        if (row == BOTH0) {
            EXPECT_EQ(N(1000), N(g_sf3.view_sprites[0].dist));
            EXPECT_TRUE(g_sf3.view_sprites[0].image == g_sf3.shot_images[8]);
            EXPECT_EQ(N(1200), N(g_sf3.view_sprites[1].dist));
            EXPECT_TRUE(g_sf3.view_sprites[1].image == g_sf3.shot_images[17]);
        }
    }
}

// DB-1: debris 0 and 11 in view: record 0's distance at each decides, 5000 kept, 5001 out.
// [DR-1.0.1 #162] Both behind our ship in its cell (projected, not drawn: record 0 holds each
// one's own distance; CP_162 §4).
UTEST(frame, DB_1_debris)
{
    static const struct {
        int32_t first, last;
        int16_t want0, want11;
    } rows[2] = {{5000, 5001, 1, 0}, {5001, 5000, 0, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->debris[0].view = 1;
        d->debris[11].view = 1;
        place(&d->debris[0], 0, -rows[i].first, 0);
        place(&d->debris[11], 0, -rows[i].last, 0);
        frame_run();
        EXPECT_EQ(N(rows[i].want0), N(d->debris[0].view));
        EXPECT_EQ(N(rows[i].want11), N(d->debris[11].view));
    }
}

// DB-2: one debris. [DR-1.0.1 #162] Behind at 65535 (isqrt_long's largest) out; in a cell 2 away
// (not projected: record 0 cleared, 0) kept; not in view, nothing (CP_162 §4).
UTEST(frame, DB_2_debris_long)
{
    static const struct {
        int16_t view;
        int32_t y, cell_x;
        int16_t want;
    } rows[3] = {{1, -65535, 0, 0}, {1, -9999, 2, 1}, {0, -9999, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        SPACE_OBJECT *o = &g_world.dgroup.debris[3];
        o->view = rows[i].view;
        place(o, 0, rows[i].y, 0);
        o->pos.cell_x = rows[i].cell_x;
        frame_run();
        EXPECT_EQ(N(rows[i].want), N(o->view));
    }
}

// [DR-1.0.1 #233] The wreck's crafted image [0] (EN-1, EF-1: CP_233 §4 FR).
static uint8_t wreck_img[RAW_1X1];

// EN-1: the enemy present: its projection after the debris', its distance kept although not
// visible; absent: none, the distance kept; destroyed: enemy_destroyed_update in its place.
// [DR-1.0.1 #162] The enemy behind our ship at 7001 in its cell (CP_162 §4). [DR-1.0.1 #229]
// enemy_debris_collide by its effect (CP_229 §4 FR): with the enemy behind at 3000, debris 3
// (size 5) 100 farther in its cell (3100: within the frame's 5000, kept in view) removed, no draw
// beyond the frame's one; the enemy absent, kept.
UTEST(frame, EN_1_enemy)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->enemy_present = 1;
    place(&d->enemy_obj, 0, -7001, 0);
    frame_run();
    // [DR-1.0.1 #153] Without travel_day_update (CP_153 D-7); [DR-1.0.1 #159] without
    // ship_collision_test (CP_159 D-13); [DR-1.0.1 #162] without the projections (CP_162 §4).
    // [DR-1.0.1 #163] Without the dust and the bounce (CP_163 D-5). [DR-1.0.1 #164] Without
    // shot_impacts_update (CP_164 D-5).
    // [DR-1.0.1 #229] Without enemy_debris_collide's name: its effect below (CP_229 §4 FR).
    EXPECT_TRUE(LOG_IS(P));
    EXPECT_EQ(N(7001), N(d->enemy_dist));
    for (uint8_t present = 0; present < 2; present++) { // [DR-1.0.1 #229]
        begin();
        d->enemy_present = present;
        place(&d->enemy_obj, 0, -3000, 0);
        d->debris_max = 4;
        place(&d->debris[3], 0, -3100, 0);
        d->debris[3].view = 1;
        d->debris[3].speed = 1;
        d->debris[3].size = 5;
        frame_run();
        EXPECT_TRUE(LOG_IS(P));
        EXPECT_EQ(N(present), N(d->debris[3].speed == 0));
        EXPECT_EQ(N(present != 0 ? 0 : 1), N(d->debris[3].view));
        DRAWS(1);
    }
    begin();
    d->enemy_dist = 123;
    place(&d->enemy_obj, 0, -7001, 0);
    frame_run();
    EXPECT_EQ(N(123), N(d->enemy_dist));
    // [DR-1.0.1 #233] The wreck's frame 2 on a crafted image [0] (CP_233 §4 FR): no name, the
    // frame counted (3), the distance kept.
    begin();
    d->enemy_present = 1;
    d->enemy_destroyed = 2;
    g_sf3.enemy_ship_images[0] = raw_make(wreck_img, 1, 1, C_ENEMY);
    d->enemy_dist = 123;
    place(&d->enemy_obj, 0, -7001, 0);
    frame_run();
    EXPECT_EQ(N(0), N(log_count("enemy_destroyed_update")));
    EXPECT_EQ(N(3), N(d->enemy_destroyed));
    EXPECT_EQ(N(123), N(d->enemy_dist));
    g_sf3.enemy_ship_images[0] = NULL;
}

// EF-1: in combat the effects [2] and [9] after the enemy, then the small arms; none active only
// the small arms; the enemy destroyed neither. [DR-1.0.1 #162] The effects ahead (frame 4: image
// 0), [2] at 1000 (row 75) and [9] at 2000 altitude 10 (row 85), drawn at column 88 in 24h
// (CP_162 §4). [DR-1.0.1 #229] The small arms by their pixels (CP_229 §4 FR): our small arm 0 in
// 31h and the enemy's 0 in 32h, both at effects [2]'s place (in-cell (0, 1000), row 10: pixel (88,
// 75)): the enemy's colour there, so the small arms after the effects and ours first.
UTEST(frame, EF_1_effects)
{
    static const struct {
        bool active;
        uint8_t destroyed;
        int arms;
    } rows[3] = {{true, 0, 1}, {false, 0, 1}, {true, 2, 0}}; // [DR-1.0.1 #233] frame 2
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->combat_state = 1;
        d->enemy_present = 1;
        d->enemy_destroyed = rows[i].destroyed;
        // [DR-1.0.1 #233] The wreck's frame 2 draws the crafted [0] (CP_233 §4 FR).
        g_sf3.enemy_ship_images[0] = raw_make(wreck_img, 1, 1, C_ENEMY);
        d->effects[2].kind = 4;
        d->effects[2].frame = 4;
        place(&d->effects[2], 0, 1000, 0);
        d->effects[9].kind = 4;
        d->effects[9].frame = 4;
        place(&d->effects[9], 0, 2000, 10);
        if (rows[i].active) {
            d->effects[2].active = 1;
            d->effects[9].active = 1;
        }
        // [DR-1.0.1 #229] The two small arms (CP_229 §4 FR).
        SMALL_ARMS_SHOT *arms[2] = {&d->small_arms[0], &d->enemy_small_arms[0]};
        for (int k = 0; k < 2; k++) {
            arms[k]->pos = d->ship_obj.pos;
            arms[k]->pos.y = 1000;
            arms[k]->speed = 1;
            arms[k]->y = 10;
            arms[k]->color = (int16_t)(0x31 + k);
        }
        frame_run();
        bool drawn = rows[i].active && rows[i].destroyed == 0;
        EXPECT_EQ(N(rows[i].arms != 0 ? 0x32 : drawn ? C_EFFECT : 0), N(px(88, 75)));
        EXPECT_EQ(N(drawn ? C_EFFECT : 0), N(px(88, 85)));
        g_sf3.enemy_ship_images[0] = NULL; // [DR-1.0.1 #233]
    }
}

// [DR-1.0.1 #162] FV-1 (GD:PD-19, GD:AC-30; TA-1.0.1.6 AD-5; CP_162 §4): in combat our ship at sys
// (300, -1000) heading 0 (the sun 1044 ahead: 7 x 7 at (55, 72), drawn); in its cell ahead the 10
// shots (frame 0, speed 1), the 10 enemy shots (frame 1), the 12 debris (frame 0, in view) and the
// enemy (present), size 0, at y = 1000 + 100 k, altitude k (k 0-32 in that order): 33 records with
// images, each drawn as one pixel at column 88, row 75 + k, in its table's colour; shot_dist,
// enemy_shot_dist and enemy_dist their distances; enemy_sprite_top 107 (record 0, then our shot 0,
// 1 high, last drawn before it); the icons' and the shots' table pointers, g_ship_offsets (entry
// 0 zero, the rest sentinels) and g_ship_yoffsets unchanged. FV-2: the same without the enemy, 32
// drawn.
static void fv_case(bool enemy)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->combat_state = 1;
    d->ship_obj.pos.sys_x = 300;
    d->ship_obj.pos.sys_y = -1000;
    d->planet_count = 0;
    int k = 0;
    for (int i = 0; i < 10; i++, k++) {
        d->shots[i].speed = 1;
        place(&d->shots[i], 0, 1000 + 100 * k, (int16_t)k);
    }
    for (int i = 0; i < 10; i++, k++) {
        d->enemy_shots[i].speed = 1;
        d->enemy_shots[i].frame = 1;
        place(&d->enemy_shots[i], 0, 1000 + 100 * k, (int16_t)k);
    }
    for (int i = 0; i < 12; i++, k++) {
        d->debris[i].kind = 1;
        d->debris[i].view = 1;
        place(&d->debris[i], 0, 1000 + 100 * k, (int16_t)k);
    }
    d->enemy_present = enemy ? 1 : 0;
    place(&d->enemy_obj, 0, 1000 + 100 * k, (int16_t)k);
    d->enemy_dist = 99;
    for (int b = 1; b < 16; b++) {
        g_ship_offsets[b].dx = 0x55;
        g_ship_offsets[b].dy = 0x55;
        g_ship_yoffsets[b] = 0x55;
    }
    memset(tgt->bits, 0xEE, (size_t)W * H);
}

static bool fv_tables_kept(const Sf3SceneState *before)
{
    bool ok =
        memcmp(before->icon_weapon_ready, g_sf3.icon_weapon_ready,
               sizeof g_sf3.icon_weapon_ready) == 0 &&
        memcmp(before->icon_enemy_ship, g_sf3.icon_enemy_ship, sizeof g_sf3.icon_enemy_ship) == 0 &&
        memcmp(before->icon_own_ship, g_sf3.icon_own_ship, sizeof g_sf3.icon_own_ship) == 0 &&
        memcmp(before->shot_images, g_sf3.shot_images, sizeof g_sf3.shot_images) == 0;
    ok = ok && g_ship_offsets[0].dx == 0 && g_ship_offsets[0].dy == 0 && g_ship_yoffsets[0] == 0;
    for (int b = 1; b < 16; b++) {
        ok = ok && g_ship_offsets[b].dx == 0x55 && g_ship_offsets[b].dy == 0x55 &&
             g_ship_yoffsets[b] == 0x55;
    }
    return ok;
}

UTEST(frame, FV_1_33_sprites)
{
    fv_case(true);
    static Sf3SceneState before;
    memcpy(&before, &g_sf3, sizeof before);
    frame_run();
    WorldDgroup *d = &g_world.dgroup;
    for (int k = 0; k < 33; k++) {
        int want = k < 10 ? C_SHOT : k < 20 ? C_ENEMY_SHOT : k < 32 ? C_DEBRIS : C_ENEMY;
        EXPECT_EQ(N(want), N(px(88, 75 + k)));
        EXPECT_TRUE(g_sf3.view_sprites[k].image != NULL);
    }
    EXPECT_EQ(N(0), N(px(88, 108)));
    EXPECT_EQ(N(C_SUN), N(px(55, 72)));
    EXPECT_EQ(N(C_SUN), N(px(61, 77)));
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(1000 + 100 * i), N(d->shot_dist[i]));
        EXPECT_EQ(N(2000 + 100 * i), N(d->enemy_shot_dist[i]));
    }
    EXPECT_EQ(N(4200), N(d->enemy_dist));
    EXPECT_EQ(N(107), N(d->enemy_sprite_top));
    EXPECT_TRUE(fv_tables_kept(&before));
    // [DR-1.0.1 #164] shot_impacts_update's touch test once per flying shot, ours and the enemy's
    // (CP_164 D-5). [DR-1.0.1 #229] By its effect (CP_229 §4 FR): none touches, all 20 still
    // flying; the combat panel drawn (GD:PD-19 in a fought frame).
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(1), N(d->shots[i].speed));
        EXPECT_EQ(N(1), N(d->enemy_shots[i].speed));
    }
    EXPECT_EQ(N(1), N(log_count("combat panel")));
}

UTEST(frame, FV_2_32_sprites)
{
    fv_case(false);
    static Sf3SceneState before;
    memcpy(&before, &g_sf3, sizeof before);
    frame_run();
    for (int k = 0; k < 32; k++) {
        int want = k < 10 ? C_SHOT : k < 20 ? C_ENEMY_SHOT : C_DEBRIS;
        EXPECT_EQ(N(want), N(px(88, 75 + k)));
    }
    EXPECT_EQ(N(0), N(px(88, 107)));
    EXPECT_EQ(N(99), N(g_world.dgroup.enemy_dist));
    EXPECT_TRUE(fv_tables_kept(&before));
    // [DR-1.0.1 #164] CP_164 D-5; [DR-1.0.1 #229] none touches: all 20 still flying (CP_229 §4).
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(1), N(g_world.dgroup.shots[i].speed));
        EXPECT_EQ(N(1), N(g_world.dgroup.enemy_shots[i].speed));
    }
}

// [DR-1.0.1 #162] DR-1 (CP_152 R-1): the enemy and debris 0 on one pixel (88, 75): the nearer drawn
// last, its colour; then the distances swapped.
UTEST(frame, DR_1_far_to_near)
{
    static const struct {
        int32_t debris, enemy;
        int want;
    } rows[2] = {{1000, 2000, C_DEBRIS}, {2000, 1000, C_ENEMY}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->debris[0].kind = 1;
        d->debris[0].view = 1;
        place(&d->debris[0], 0, rows[i].debris, 0);
        d->enemy_present = 1;
        place(&d->enemy_obj, 0, rows[i].enemy, 0);
        frame_run();
        EXPECT_EQ(N(rows[i].want), N(px(88, 75)));
    }
}

// [DR-1.0.1 #162] EN-2 (CP_152 Q-1's placeholder, D-6): the enemy alone visible (1 x 10 images,
// size 4552: 1 x 10 at altitude 3, y 10) with the sun drawn into record 0 first: the enemy takes
// record 0, enemy_sprite_top 44h - 10 / 2 + 10 = 73.
static uint8_t raw_tall[9][9 + 10];

UTEST(frame, EN_2_sprite_top)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->ship_obj.pos.sys_x = 300;
    d->ship_obj.pos.sys_y = -1000;
    for (int i = 0; i < 9; i++) {
        mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
        g_sf3.enemy_ship_images[i] = raw_make(raw_tall[i], 1, 10, C_ENEMY);
    }
    d->enemy_present = 1;
    d->enemy_obj.size = 4552;
    place(&d->enemy_obj, 0, 1000, 3);
    frame_run();
    EXPECT_EQ(N(C_SUN), N(px(55, 72)));
    EXPECT_EQ(N(10), N(g_sf3.view_sprites[0].h));
    EXPECT_EQ(N(73), N(d->enemy_sprite_top));
}

// [DR-1.0.1 #229] FT-1 (GD:PD-75, GD:AC-31; TA-1.0.1.8 §8; CP_229 §4 FR): a fought frame (combat
// state 1) with neither sun nor planet drawn (the base's geometry), our shot 0 ahead at 1000 (size
// 0, 1 high, altitude 3: y 10) and the enemy farther at 2000 (EN-2's 1 x 10 images, size 4552,
// altitude 3: y 10): enemy_sprite_top 44h - 1 / 2 + 10 = 78 from record 0, which shot 0 holds (the
// enemy's own record would give 44h - 10 / 2 + 10 = 73); the combat panel drawn. Twice from the
// same start: the same 78 and the same stream.
static void ft_case(void)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->combat_state = 1;
    for (int i = 0; i < 9; i++) {
        mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
        g_sf3.enemy_ship_images[i] = raw_make(raw_tall[i], 1, 10, C_ENEMY);
    }
    d->shots[0].speed = 1;
    place(&d->shots[0], 0, 1000, 3);
    d->enemy_present = 1;
    d->enemy_obj.size = 4552;
    place(&d->enemy_obj, 0, 2000, 3);
}

UTEST(frame, FT_1_sprite_top_fought)
{
    uint32_t seeds[2] = {0, 0};
    for (int run = 0; run < 2; run++) {
        ft_case();
        frame_run();
        WorldDgroup *d = &g_world.dgroup;
        EXPECT_EQ(N(0), N(px(55, 72))); // no sun
        EXPECT_EQ(N(1), N(g_sf3.view_sprites[0].h));
        EXPECT_EQ(N(78), N(d->enemy_sprite_top));
        EXPECT_EQ(N(1), N(log_count("combat panel")));
        seeds[run] = g_rand.seed;
    }
    EXPECT_EQ(N(seeds[0]), N(seeds[1]));
    DRAWS(1);
}

// [DR-1.0.1 #229] FT-2 (TA-1.0.1.8 AD-19, GD:PD-75's reader; CP_229 §4 FR): after FT-1's frame,
// combat_tick on the globals with the enemy's small arms 0 at y 76 and 5 at 78, moving: 77 and 78
// (below enemy_sprite_top 78 + 1, at it kept).
UTEST(frame, FT_2_sprite_top_reader)
{
    ft_case();
    frame_run();
    WorldDgroup *d = &g_world.dgroup;
    ASSERT_EQ(N(78), N(d->enemy_sprite_top));
    SMALL_ARMS_SHOT *a0 = &d->enemy_small_arms[0];
    SMALL_ARMS_SHOT *a5 = &d->enemy_small_arms[5];
    a0->speed = 1;
    a0->y = 76;
    a5->speed = 1;
    a5->y = 78;
    combat_tick(&g_world, &g_sf3, &g_rand);
    EXPECT_EQ(N(77), N(a0->y));
    EXPECT_EQ(N(78), N(a5->y));
}

// [DR-1.0.1 #162] FD-1 (CP_152 R-1): the sun's block: FV-1's ship, sun image 4 of 2 x 1 (30h left,
// 31h right), its 7 x 7 record drawn at (55, 72) unmirrored (mode 1) in rows 72-77 (the scaler's
// dst_h - 1 rows when stretching: TA-1.0.1.3's gfx_blit_scaled): the left column 30h, the right
// 31h, the pixels beside it the sky's.
static uint8_t raw_sun2[9 + 2];

UTEST(frame, FD_1_sun_block)
{
    begin();
    g_world.dgroup.ship_obj.pos.sys_x = 300;
    g_world.dgroup.ship_obj.pos.sys_y = -1000;
    g_sf3.sun_images[4] = raw_make(raw_sun2, 2, 1, 0x30);
    raw_sun2[10] = 0x31;
    frame_run();
    EXPECT_EQ(N(0x30), N(px(55, 72)));
    EXPECT_EQ(N(0x30), N(px(55, 77)));
    EXPECT_EQ(N(0x31), N(px(61, 72)));
    EXPECT_EQ(N(0x31), N(px(61, 77)));
    EXPECT_EQ(N(0), N(px(54, 72)));
    EXPECT_EQ(N(0), N(px(62, 72)));
    EXPECT_EQ(N(0), N(px(55, 71)));
    EXPECT_EQ(N(0), N(px(55, 78)));
}

static uint8_t packed_sun[64];

// [DR-1.0.1 #162] FD-2: with decomp_buffer_init, a packed 2 x 2 sun image of 34h with id 0: the id
// g_unpack_last_id + 1, written at +2 and taken by g_unpack_buf_id, the unpacked pixels drawn 7 x 7
// at (55, 72). FD-3: its id equal to the buffer's: no unpack, the buffer's sentinel 77h drawn.
UTEST(frame, FD_2_packed_sun)
{
    begin();
    shutdown_init();
    decomp_buffer_init();
    ASSERT_TRUE(g_unpack_buf != NULL);
    g_world.dgroup.ship_obj.pos.sys_x = 300;
    g_world.dgroup.ship_obj.pos.sys_y = -1000;
    g_sf3.sun_images[4] = packed_make(packed_sun, sizeof packed_sun, 2, 2, 0x34);
    g_unpack_last_id = 6;
    frame_run();
    EXPECT_EQ(N(7), N(packed_sun[2] | (packed_sun[3] << 8)));
    EXPECT_EQ(N(7), N(g_unpack_last_id));
    EXPECT_EQ(N(7), N(g_unpack_buf_id));
    EXPECT_EQ(N(0x34), N(px(55, 72)));
    EXPECT_EQ(N(0x34), N(px(61, 77)));
}

UTEST(frame, FD_3_packed_same_id)
{
    begin();
    shutdown_init();
    decomp_buffer_init();
    ASSERT_TRUE(g_unpack_buf != NULL);
    g_world.dgroup.ship_obj.pos.sys_x = 300;
    g_world.dgroup.ship_obj.pos.sys_y = -1000;
    g_sf3.sun_images[4] = packed_make(packed_sun, sizeof packed_sun, 2, 2, 0x34);
    packed_sun[2] = 5;
    g_unpack_buf_id = 5;
    memset(g_unpack_buf, 0x77, 4);
    frame_run();
    EXPECT_EQ(N(5), N(g_unpack_buf_id));
    EXPECT_EQ(N(0x77), N(px(55, 72)));
    EXPECT_EQ(N(0x77), N(px(61, 77)));
}

// [DR-1.0.1 #159] A debris that collides at the ship (CP_159 C-7): view 1, speed 1, size 1101 in
// the ship's square and cell, debris_max past it.
static void debris_at_ship(int i)
{
    WorldDgroup *d = &g_world.dgroup;
    d->debris[i].pos = d->ship_obj.pos;
    d->debris[i].view = 1;
    d->debris[i].speed = 1;
    d->debris[i].size = 1101;
    d->debris_max = (uint8_t)(i + 1);
}

// CO-1: the collisions: the enemy present adds enemy_debris_collide after debris_bounce_update;
// [DR-1.0.1 #159] by geometry (CP_159 D-13): the enemy at the ship resolves (1), a debris at it
// hits (2), a planet at it (3) and nothing near neither; collision 0 after each, a preset 9
// cleared. [DR-1.0.1 #163] The bounce by its effect (CP_163 D-5): debris 0 (active, size 0) and
// 1 (moving), 10 apart behind our ship, debris 0's heading 100h turned (2 draws) at the frame's
// first stub, which is the call after the bounce (enemy_debris_collide, debris_hit_ship, else
// shot_impacts_update); the debris at the ship is debris 2. [DR-1.0.1 #164] shot_impacts_update
// calls no stub itself (CP_164 D-5): the rows without a collision fly small arms 24, whose touch
// test, space_pos_within, is then that call. [DR-1.0.1 #229] enemy_debris_collide leaves no name
// (CP_229 §4 FR): ENEMY_AWAY removes debris 3 at the enemy (size 1101) with the enemy's hull less
// 1 + the 4th draw's roll of 2 (after the frame's draw and the bounce's 2-3), and anchors, as the
// rows without a collision, on the anchor's line (the first observation).
// [DR-1.0.1 #232] ship_collision_resolve and debris_hit_ship leave no name (CP_232 §4 FR): both
// rows get the shake's blocks and their first observation is their first line. ENEMY_AT is crash
// A (tonnages 61/40, the enemy's hull 10 of 10, tactic 6, ship.crew 1, enemy crew 10-30): the
// shake, the lookout's two air lines, the crit's effect from the 4th draw (6: hull - 10 and its
// line in 04h, draw-free), then "...TAKEN 10 DAMAGE!" in 04h; our hull 80, the enemy's 5 (not below
// half: no second crit), the enemy bounced back 165 (heading 200h, arcs 0). DEBRIS_AT: the
// debris' line in 0Eh, our hull less 1 + the 4th draw's roll of 2, debris 2's view 0 with its
// speed.
UTEST(frame, CO_1_collisions)
{
    enum { ENEMY_AWAY, ENEMY_AT, DEBRIS_AT, PLANET_AT, NOTHING };
    static const struct {
        int setup;
        const char *call;
        size_t after;
    } rows[5] = {{ENEMY_AWAY, NULL, 1},
                 {ENEMY_AT, "line: CAP'N! WE'VE CRASHED! AND TAKEN 10 DAMAGE!", 5},
                 {DEBRIS_AT, "line: CAP'N! WE'VE BEEN HIT BY SPACE DEBRIS!", 1},
                 {PLANET_AT, NULL, 1},
                 {NOTHING, NULL, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        g_world.game.collision = 9;
        shake_buffers(); // [DR-1.0.1 #232]
        if (rows[i].setup == ENEMY_AWAY || rows[i].setup == ENEMY_AT) {
            d->enemy_present = 1;
        }
        // [DR-1.0.1 #163] The bounced pair (CP_163 D-5).
        d->debris_max = 2;
        for (int k = 0; k < 2; k++) {
            place(&d->debris[k], 10 * k, -100, 0);
            d->debris[k].view = 1;
            d->debris[k].speed = 1;
            d->debris[k].heading = 0x100;
        }
        d->debris[0].active = 1;
        hk.co = true;
        if (rows[i].setup == ENEMY_AT) {
            d->enemy_obj.pos = d->ship_obj.pos; // [DR-1.0.1 #162] our ship's sys (1000, 0)
            // [DR-1.0.1 #232] Crash A (CP_232 §4 FR).
            SF3_GAME *g = &g_world.game;
            g->ship.tonnage = 61;
            g->enemy.tonnage = 40;
            g->enemy.hull = 10;
            g->enemy.hull_max = 10;
            g->enemy_tactic = 6;
            g->ship.crew = 1;
            g->enemy.crew_min = 10;
            g->enemy.crew_max = 30;
        } else if (rows[i].setup == DEBRIS_AT) {
            debris_at_ship(2);
        } else if (rows[i].setup == PLANET_AT) {
            d->planets[1].pos = d->ship_obj.pos;
            // [DR-1.0.1 #162] Its image in place: nothing to load in our square (CP_162 C-6).
            g_sf3.planet_images[1] = raw_make(raw_planet0, 1, 1, 0x40);
        }
        if (rows[i].setup == ENEMY_AWAY) { // [DR-1.0.1 #229]
            d->debris_max = 4;
            d->debris[3].pos = d->enemy_obj.pos;
            d->debris[3].view = 1;
            d->debris[3].speed = 1;
            d->debris[3].size = 1101;
        }
        if (rows[i].call == NULL) {
            anchor(); // [DR-1.0.1 #164] [DR-1.0.1 #229]
        }
        frame_run();
        ASSERT_TRUE(hk.first_seen);
        EXPECT_EQ(N(0x100 + 45 + roll_at(SEED, 2, 45)), N(hk.heading_at_first));
        if (rows[i].call != NULL) {
            EXPECT_EQ(N(rows[i].after - 1), N(log_find(rows[i].call)));
        } else {
            // [DR-1.0.1 #164] [DR-1.0.1 #229]
            EXPECT_EQ(N(0), N(log_find("line: WEAPONS HAVE NO AFFECT ON THE CITADEL!")));
        }
        if (rows[i].setup == ENEMY_AWAY) { // [DR-1.0.1 #229]
            EXPECT_EQ(N(0), N(d->debris[3].speed));
            EXPECT_EQ(N(0), N(d->debris[3].view));
            EXPECT_EQ(N(100 - 1 - roll_at(SEED, 4, 2)), N(g_world.game.enemy.hull));
        }
        // [DR-1.0.1 #232] The ported four leave no name; their effects (CP_232 §4 FR).
        EXPECT_EQ(0, log_count("ship_collision_resolve") + log_count("debris_hit_ship") +
                         log_count("air_mix_grappled") + log_count("ship_critical_damage"));
        if (rows[i].setup == ENEMY_AT) {
            ASSERT_EQ(N(6), N(roll_at(SEED, 4, 10)));
            static const char *const head[5] = {
                "shake", "line: OUR AIR HAS MIXED WITH THE ENEMIES AIR!",
                "line: CAPT, WE HAVE ENOUGH FOR 0 MONTHS, AND 1 DAYS OF GOOD AIR.",
                "line: WE'VE TAKEN 10 DAMAGE!", "line: CAP'N! WE'VE CRASHED! AND TAKEN 10 DAMAGE!"};
            for (size_t k = 0; k < COUNT(head); k++) {
                EXPECT_EQ(N(k), N(log_find(head[k])));
            }
            EXPECT_EQ(N(4), N(line_color("CAP'N! WE'VE CRASHED! AND TAKEN 10 DAMAGE!")));
            EXPECT_EQ(N(4), N(line_color("WE'VE TAKEN 10 DAMAGE!")));
            EXPECT_EQ(N(80), N(g_world.game.ship.hull));
            EXPECT_EQ(N(5), N(g_world.game.enemy.hull));
            EXPECT_EQ(N(d->ship_obj.pos.y - 165), N(d->enemy_obj.pos.y));
            EXPECT_EQ(N(0), N(d->enemy_obj.speed));
        } else if (rows[i].setup == DEBRIS_AT) {
            EXPECT_EQ(N(0x0E), N(line_color("CAP'N! WE'VE BEEN HIT BY SPACE DEBRIS!")));
            EXPECT_EQ(N(1), N(log_find("shake")));
            EXPECT_EQ(N(100 - 1 - roll_at(SEED, 4, 2)), N(g_world.game.ship.hull));
            EXPECT_EQ(N(0), N(d->debris[2].view));
            EXPECT_EQ(N(1), N(d->debris[2].speed));
        }
        EXPECT_EQ(N(0), N(g_world.game.collision));
    }
}

// ------------------------------------------------------------------ HD, HT, BD: the reports

static void dealt_set(const int16_t *damage, const uint8_t *hits)
{
    for (int i = 0; i < 4; i++) {
        g_world.game.damage_dealt[i] = damage[i];
        g_world.game.hits_dealt[i] = hits[i];
    }
}

static const int16_t hd_damage[4] = {5, 0, 12, 7};
static const uint8_t hd_hits[4] = {1, 0, 3, 2};

// HD-1: our hits: the hull's line, the rigging's (colour 7) with the enemy's speed - 1, a weapon's
// with "TIMES"; damage and hits 0.
UTEST(frame, HD_1_dealt)
{
    begin();
    dealt_set(hd_damage, hd_hits);
    g_world.game.enemy.speed = 4;
    frame_run();
    static const char *const mid[3] = {"line: CAPT, WE HIT THE HULL FOR 5 DAMAGE!",
                                       "line: DAMAGED THE ENEMIES RIGGING.",
                                       "line: CAPT, WE HIT A WEAPON 2 TIMES FOR 7 DAMAGE!"};
    const char *want[16];
    size_t n = 0;
    cat3(want, COUNT(want), &n, NULL, 0, mid, 3, P, 1); // [DR-1.0.1 #164] CP_164 D-5
    EXPECT_TRUE(log_is(want, n));
    EXPECT_EQ(N(0x14), N(line_color("CAPT, WE HIT THE HULL FOR 5 DAMAGE!")));
    EXPECT_EQ(N(7), N(line_color("DAMAGED THE ENEMIES RIGGING.")));
    EXPECT_EQ(N(0x14), N(line_color("CAPT, WE HIT A WEAPON 2 TIMES FOR 7 DAMAGE!")));
    EXPECT_EQ(N(3), N(g_world.game.enemy.speed));
    EXPECT_EQ(N(1), N(g_world.game.rigging_hits_dealt));
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(N(0), N(g_world.game.damage_dealt[i]));
        EXPECT_EQ(N(0), N(g_world.game.hits_dealt[i]));
    }
    DRAWS(1);
}

// HD-2: the rigging at 9 stays, no line; at 10 with count 1 the count 2 and the speed - 1; with
// count 2 kept and the speed kept, the line; at speed 0 the count + 1, the speed 0; the hull at -3
// with 2 hits.
UTEST(frame, HD_2_rigging)
{
    static const struct {
        int16_t rig, hull;
        uint8_t count, speed, hull_hits, want_count, want_speed;
        int16_t want_rig;
        int lines;
    } rows[5] = {{9, 0, 0, 4, 0, 0, 4, 9, 0},
                 {10, 0, 1, 4, 0, 2, 3, 0, 1},
                 {10, 0, 2, 4, 0, 2, 4, 0, 1},
                 {10, 0, 0, 0, 0, 1, 0, 0, 1},
                 {0, -3, 0, 4, 2, 0, 4, 0, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        SF3_GAME *game = &g_world.game;
        game->damage_dealt[2] = rows[i].rig;
        game->hits_dealt[2] = 3;
        game->damage_dealt[0] = rows[i].hull;
        game->hits_dealt[0] = rows[i].hull_hits;
        game->rigging_hits_dealt = rows[i].count;
        game->enemy.speed = rows[i].speed;
        frame_run();
        EXPECT_EQ(N(rows[i].want_rig), N(game->damage_dealt[2]));
        EXPECT_EQ(N(rows[i].want_count), N(game->rigging_hits_dealt));
        EXPECT_EQ(N(rows[i].want_speed), N(game->enemy.speed));
        EXPECT_EQ(N(0), N(game->hits_dealt[2]));
        EXPECT_EQ(N(rows[i].lines), N(lines()));
        if (rows[i].hull != 0) {
            EXPECT_EQ(N(0x14), N(line_color("CAPT, WE HIT THE HULL 2 TIMES FOR -3 DAMAGE!")));
        }
    }
}

// HT-1: the hits taken: the shake before their lines (colour 0Eh), our speed - 1; without a hull
// hit no shake.
UTEST(frame, HT_1_taken)
{
    begin();
    SF3_GAME *game = &g_world.game;
    for (int i = 0; i < 4; i++) {
        game->damage_taken[i] = hd_damage[i];
        game->hits_taken[i] = hd_hits[i];
    }
    game->ship.speed = 4;
    shake_buffers(); // [DR-1.0.1 #167] CP_167 D-8
    frame_run();
    static const char *const mid[4] = {"shake", "line: CAPT, THE HULL HAS BEEN HIT FOR 5 DAMAGE!",
                                       "line: OUR RIGGINGS BEEN DAMAGED!",
                                       "line: CAPT, A WEAPON HAS BEEN HIT 2 TIMES FOR 7 DAMAGE!"};
    const char *want[16];
    size_t n = 0;
    cat3(want, COUNT(want), &n, NULL, 0, mid, 4, P, 1); // [DR-1.0.1 #164] CP_164 D-5
    EXPECT_TRUE(log_is(want, n));
    EXPECT_EQ(N(0x0E), N(line_color("CAPT, THE HULL HAS BEEN HIT FOR 5 DAMAGE!")));
    EXPECT_EQ(N(0x0E), N(line_color("OUR RIGGINGS BEEN DAMAGED!")));
    EXPECT_EQ(N(0x0E), N(line_color("CAPT, A WEAPON HAS BEEN HIT 2 TIMES FOR 7 DAMAGE!")));
    EXPECT_EQ(N(3), N(game->ship.speed));
    EXPECT_EQ(N(1), N(game->rigging_hits_taken));
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(N(0), N(game->damage_taken[i]));
        EXPECT_EQ(N(0), N(game->hits_taken[i]));
    }
    begin();
    game->damage_taken[0] = 5;
    shake_buffers(); // [DR-1.0.1 #167] CP_167 D-8
    frame_run();
    EXPECT_EQ(0, log_count("shake"));
    EXPECT_EQ(N(0x0E), N(line_color("CAPT, THE HULL HAS BEEN HIT FOR 5 DAMAGE!")));
}

// [DR-1.0.1 #167] The VS rows (CP_167 §4, D-7): the picture p, the shake's rectangle, and what the
// callback saw on each presented screen: S (r shifted 3 right and down, its strips and the rest p),
// P (p everywhere) or other; an episode is a change into S.
static uint8_t vs_p(int x, int y) { return (uint8_t)((7 * x + 13 * y) & 0xFF); }

typedef struct Vs {
    int x1, y1, x2, y2;
    int calls, episodes, others;
    bool in_s;
    int corner; // VS-4: the screen at (x2, y2) during an episode, -1 before one
} Vs;
static Vs vs;

static int vs_classify(const uint8_t *scr)
{
    bool s_ok = true;
    bool p_ok = true;
    for (int y = 0; y < H && (s_ok || p_ok); y++) {
        for (int x = 0; x < W; x++) {
            uint8_t got = scr[y * W + x];
            uint8_t want_s = vs_p(x, y);
            if (x >= vs.x1 + 3 && x <= vs.x2 && y >= vs.y1 + 3 && y <= vs.y2) {
                want_s = vs_p(x - 3, y - 3);
            }
            s_ok = s_ok && got == want_s;
            p_ok = p_ok && got == vs_p(x, y);
        }
    }
    return s_ok ? 1 : p_ok ? 0 : -1;
}

static void vs_seen(void)
{
    vs.calls++;
    int c = vs_classify(host_screen());
    if (c < 0) {
        vs.others++;
    }
    if (c == 1 && !vs.in_s) {
        vs.episodes++;
        vs.corner = host_screen()[vs.y2 * W + vs.x2];
    }
    vs.in_s = c == 1;
}

// begin, the target p presented whole, the two blocks of EEh, the callback on.
static void vs_begin(int x1, int y1, int x2, int y2)
{
    begin();
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            tgt->bits[y * W + x] = vs_p(x, y);
        }
    }
    drawbuf_present_full();
    shake_buffers();
    memset(&vs, 0, sizeof vs);
    vs.x1 = x1;
    vs.y1 = y1;
    vs.x2 = x2;
    vs.y2 = y2;
    vs.corner = -1;
    time_cb = vs_seen;
}

// The screen and the target p after the call.
static bool vs_all_p(void)
{
    const uint8_t *scr = host_screen();
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            if (scr[y * W + x] != vs_p(x, y) || tgt->bits[y * W + x] != vs_p(x, y)) {
                fprintf(stderr, "(%d, %d): screen %02X target %02X, want %02X\n", x, y,
                        scr[y * W + x], tgt->bits[y * W + x], vs_p(x, y));
                return false;
            }
        }
    }
    return true;
}

// buf[0 ..) holds p's rows of (x1, y1)-(x2, y2), then zero up to zero_end, then EEh up to size.
static bool vs_buf(const char *what, const uint8_t *buf, size_t size, int x1, int y1, int x2,
                   int y2, size_t zero_end)
{
    size_t i = 0;
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++, i++) {
            if (buf[i] != vs_p(x, y)) {
                fprintf(stderr, "%s[%zu] %02X, want p(%d, %d) %02X\n", what, i, buf[i], x, y,
                        vs_p(x, y));
                return false;
            }
        }
    }
    for (; i < size; i++) {
        uint8_t want = i < zero_end ? 0 : 0xEE;
        if (buf[i] != want) {
            fprintf(stderr, "%s[%zu] %02X, want %02X\n", what, i, buf[i], want);
            return false;
        }
    }
    return true;
}

// The row's call, its ticks; the episodes, nothing else seen, the picture back.
static uint32_t vs_ticks;
static void vs_call(int16_t times)
{
    uint32_t t0 = bios_ticks();
    view_shake(times, (int16_t)vs.x1, (int16_t)vs.y1, (int16_t)vs.x2, (int16_t)vs.y2);
    time_cb = NULL;
    vs_ticks = bios_ticks() - t0;
}

// VS-1: the view's call, twice.
UTEST(frame, VS_1_view)
{
    vs_begin(8, 7, 0xA7, 0x8E);
    vs_call(2);
    EXPECT_EQ(N(2), N(vs.episodes));
    EXPECT_EQ(N(0), N(vs.others));
    EXPECT_TRUE(vs_all_p());
    EXPECT_TRUE(vs_buf("save", shake_save, SHAKE_SAVE, 8, 7, 0xA7, 0x8E, 0));
    EXPECT_TRUE(vs_buf("op", shake_op, SHAKE_OP, 8, 7, 0xA4, 0x8B, 21760));
    EXPECT_GE(N(vs_ticks), N(2));
    EXPECT_EQ(N(0), N(log_n)); // no stub, no line
}

// VS-2: times 0 and -1 save and zero, show and wait nothing.
UTEST(frame, VS_2_no_pass)
{
    static const int16_t times[2] = {0, -1};
    for (int k = 0; k < 2; k++) {
        vs_begin(8, 7, 0xA7, 0x8E);
        vs_call(times[k]);
        EXPECT_EQ(N(0), N(vs.calls));
        EXPECT_EQ(N(0), N(vs_ticks));
        EXPECT_TRUE(vs_all_p());
        EXPECT_TRUE(vs_buf("save", shake_save, SHAKE_SAVE, 8, 7, 0xA7, 0x8E, 0));
        EXPECT_TRUE(vs_buf("op", shake_op, SHAKE_OP, 8, 7, 0xA4, 0x8B, 21760));
    }
}

// VS-3: one pass and four.
UTEST(frame, VS_3_passes)
{
    static const int16_t times[2] = {1, 4};
    for (int k = 0; k < 2; k++) {
        vs_begin(8, 7, 0xA7, 0x8E);
        vs_call(times[k]);
        EXPECT_EQ(N(times[k]), N(vs.episodes));
        EXPECT_EQ(N(0), N(vs.others));
        EXPECT_GE(N(vs_ticks), N(times[k]));
        EXPECT_TRUE(vs_all_p());
    }
}

// VS-4: the smallest area, 4 x 4.
UTEST(frame, VS_4_smallest)
{
    vs_begin(20, 30, 23, 33);
    vs_call(1);
    EXPECT_EQ(N(1), N(vs.episodes));
    EXPECT_EQ(N(0), N(vs.others));
    EXPECT_EQ(N(vs_p(20, 30)), N(vs.corner));
    EXPECT_TRUE(vs_all_p());
    EXPECT_TRUE(vs_buf("save", shake_save, SHAKE_SAVE, 20, 30, 23, 33, 0));
    EXPECT_TRUE(vs_buf("op", shake_op, SHAKE_OP, 20, 30, 20, 30, 16));
}

// VS-5: the largest area, 22,000 bytes.
UTEST(frame, VS_5_largest)
{
    vs_begin(0, 0, 199, 109);
    vs_call(1);
    EXPECT_EQ(N(1), N(vs.episodes));
    EXPECT_EQ(N(0), N(vs.others));
    EXPECT_TRUE(vs_all_p());
    EXPECT_TRUE(vs_buf("save", shake_save, SHAKE_SAVE, 0, 0, 199, 109, 0));
    EXPECT_TRUE(vs_buf("op", shake_op, SHAKE_OP, 0, 0, 196, 106, 22000));
}

// The badly-damaged rows: hull, hull_max, the flag before, whether it fires.
typedef struct BdRow {
    int16_t hull, max;
    uint8_t flag;
    bool fires;
} BdRow;

static const BdRow bd_rows[7] = {{14, 30, 0, true},  {15, 30, 0, false},  {14, 31, 0, true},
                                 {15, 31, 0, false}, {-17, -31, 0, true}, {-16, -31, 0, false},
                                 {14, 30, 1, false}};

// [DR-1.0.1 #232] The first seed from 1 whose 2nd draw's d10 (the crit's roll after the frame's
// draw) is want (CP_232 §4 FR).
static uint32_t bd_seed(int32_t want)
{
    for (uint32_t s = 1; s < 1000000u; s++) {
        if (roll_at(s, 2, 10) == want) {
            return s;
        }
    }
    return 0;
}

// BD-1: the enemy below half its hull_max (>> 1, arithmetic): one draw and the critical damage,
// the flag set. [DR-1.0.1 #232] ship_critical_damage leaves no name (CP_232 §4 FR): a seed whose
// crit roll is 1 shows it as the enemy's hull less 5, no line.
UTEST(frame, BD_1_enemy)
{
    uint32_t seed = bd_seed(1);
    ASSERT_NE(N(0), N(seed));
    for (size_t i = 0; i < COUNT(bd_rows); i++) {
        begin();
        g_rand.seed = seed;
        SF3_GAME *game = &g_world.game;
        game->enemy.hull = bd_rows[i].hull;
        game->enemy.hull_max = bd_rows[i].max;
        game->enemy_badly_damaged = bd_rows[i].flag;
        frame_run();
        EXPECT_EQ(N(bd_rows[i].hull - (bd_rows[i].fires ? 5 : 0)), N(game->enemy.hull));
        EXPECT_EQ(N(bd_rows[i].fires || bd_rows[i].flag != 0 ? 1 : 0),
                  N(game->enemy_badly_damaged));
        EXPECT_EQ(N(seed_after(seed, bd_rows[i].fires ? 2 : 1)), N(g_rand.seed));
        EXPECT_EQ(0, lines());
    }
}

// BD-2: ours the same with "SHIP BADLY DAMAGED!" (colour 4) after the call; the rows with a hull
// below 1 end in game_over (G-5, G-6; [DR-1.0.1 #345] in the main build since #345). [DR-1.0.1
// #232] A seed whose crit roll is 6 shows the call as our hull less 10 and "WE'VE TAKEN 10 DAMAGE!"
// in 04h right before the line (CP_232 §4 FR).
UTEST(frame, BD_2_ours)
{
    uint32_t seed = bd_seed(6);
    ASSERT_NE(N(0), N(seed));
    for (size_t i = 0; i < COUNT(bd_rows); i++) {
        if (bd_rows[i].hull < 1) {
            continue;
        }
        begin();
        g_rand.seed = seed;
        SF3_GAME *game = &g_world.game;
        game->ship.hull = bd_rows[i].hull;
        game->ship.hull_max = bd_rows[i].max;
        game->badly_damaged = bd_rows[i].flag;
        frame_run();
        EXPECT_EQ(N(bd_rows[i].hull - (bd_rows[i].fires ? 10 : 0)), N(game->ship.hull));
        EXPECT_EQ(N(bd_rows[i].fires || bd_rows[i].flag != 0 ? 1 : 0), N(game->badly_damaged));
        EXPECT_EQ(N(seed_after(seed, bd_rows[i].fires ? 2 : 1)), N(g_rand.seed));
        if (bd_rows[i].fires) {
            EXPECT_EQ(N(log_find("line: WE'VE TAKEN 10 DAMAGE!") + 1),
                      N(log_find("line: SHIP BADLY DAMAGED!")));
            EXPECT_EQ(N(4), N(line_color("WE'VE TAKEN 10 DAMAGE!")));
            EXPECT_EQ(N(4), N(line_color("SHIP BADLY DAMAGED!")));
            EXPECT_EQ(2, lines());
        } else {
            EXPECT_EQ(0, lines());
        }
    }
}

// ------------------------------------------------------------- AI, CM: the air and the course

// AI-1: fouled: the box with the clock suspended at it and resumed after (Enter closes it); no
// air: the line (colour 4); none: nothing; the message 0 after. [DR-1.0.1 #163] The panel after
// both: its flag still 1 at the box and at the line (CP_163 D-5).
UTEST(frame, AI_1_air)
{
    begin();
    g_world.dgroup.air_message = 1;
    queue(6, 0x0D);
    frame_run();
    EXPECT_EQ(N(log_find("panel")), N(log_find("box: CAPT, THE SHIPS AIR IS FOULED.") + 1));
    EXPECT_EQ(N(1), N(hk.redraw_at_box));
    EXPECT_EQ(N(1), N(hk.suspended_at_box));
    EXPECT_EQ(N(0), N(g_timer_suspended));
    EXPECT_EQ(N(0), N(g_world.dgroup.air_message));
    begin();
    g_world.dgroup.air_message = 3;
    frame_run();
    EXPECT_EQ(N(4), N(line_color("CAPT, THE SHIP HAS NO AIR! ARRRGH...")));
    EXPECT_EQ(N(log_find("panel")), N(log_find("line: CAPT, THE SHIP HAS NO AIR! ARRRGH...") + 1));
    EXPECT_EQ(N(1), N(hk.redraw_at_line));
    EXPECT_EQ(N(0), N(g_world.dgroup.air_message));
    begin();
    frame_run();
    EXPECT_EQ(0, lines());
    EXPECT_TRUE(LOG_IS(P));
}

// CM-1: course message 1: the heading in degrees, truncating: 256 gives 89, 0 gives 0, 1023 359.
UTEST(frame, CM_1_adjust)
{
    static const struct {
        uint16_t heading;
        const char *text;
    } rows[3] = {{256, "ADJUSTING COURSE TO 89"},
                 {0, "ADJUSTING COURSE TO 0"},
                 {1023, "ADJUSTING COURSE TO 359"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.course_message = 1;
        g_world.dgroup.course_heading = rows[i].heading;
        frame_run();
        EXPECT_EQ(N(0x14), N(line_color(rows[i].text)));
        EXPECT_EQ(N(1), N(lines()));
        EXPECT_EQ(N(0), N(g_world.dgroup.course_message));
    }
}

// CM-2: course message 2 (and 255): the setting line, then the ETA by days, hours or neither, the
// plural at 2 or more; the message 0 after.
UTEST(frame, CM_2_setting)
{
    static const struct {
        uint8_t message;
        int16_t days, hours;
        const char *eta;
    } rows[7] = {{2, 0, 0, "WE SHOULD BE THERE IN LESS THAN A HOUR."},
                 {2, 0, 1, "WE SHOULD BE THERE IN ABOUT 1 HOUR."},
                 {2, 0, 2, "WE SHOULD BE THERE IN ABOUT 2 HOURS."},
                 {2, 1, 5, "WE SHOULD BE THERE IN ABOUT 1 DAY."},
                 {2, 3, 0, "WE SHOULD BE THERE IN ABOUT 3 DAYS."},
                 {2, -1, 0, "WE SHOULD BE THERE IN ABOUT -1 DAY."},
                 {255, 0, 0, "WE SHOULD BE THERE IN LESS THAN A HOUR."}};
    static const char setting[] = "AYE, AYE! CAP'N, SETTING COURSE FOR TORIL, 179 DEG.";
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->course_message = rows[i].message;
        d->course_heading = 512;
        memcpy(d->destination_name, "TORIL", 6);
        g_world.game.eta_days = rows[i].days;
        g_world.game.eta_hours = rows[i].hours;
        frame_run();
        char want_set[LOG_NAME];
        char want_eta[LOG_NAME];
        snprintf(want_set, sizeof want_set, "line: %s", setting);
        snprintf(want_eta, sizeof want_eta, "line: %s", rows[i].eta);
        const char *mid[2] = {want_set, want_eta};
        const char *want[16];
        size_t n = 0;
        cat3(want, COUNT(want), &n, NULL, 0, mid, 2, P, 1); // [DR-1.0.1 #164] CP_164 D-5
        EXPECT_TRUE(log_is(want, n));
        EXPECT_EQ(N(0x14), N(line_color(setting)));
        EXPECT_EQ(N(0x14), N(line_color(rows[i].eta)));
        EXPECT_EQ(N(0), N(d->course_message));
    }
}

// CM-3: a destination of 90 'A's without a NUL: the line carries the 90 and no byte past them.
UTEST(frame, CM_3_long_destination)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->course_message = 2;
    d->course_heading = 512;
    memset(d->destination_name, 'A', sizeof d->destination_name);
    d->route_legs = 0x42;
    frame_run();
    char want[LOG_NAME];
    char as[91];
    memset(as, 'A', 90);
    as[90] = '\0';
    snprintf(want, sizeof want, "line: %s, 179 DEG.", as);
    EXPECT_LT(N(log_find(want)), N(log_n));
    EXPECT_LT(N(log_find("line: AYE, AYE! CAP'N, SETTING COURSE FOR")), N(log_n));
}

// ---------------------------------------------------------- PN, SH, NV: the panel and messages

// PN-1: out of combat the status panel; in combat the combat panel and its AI, last.
// [DR-1.0.1 #163] The panel's picture at (8, 1Eh): status_panel_image at (179, 34), the second
// image at (179, 70) and status_panel_redraw 0 after the frame; in combat neither, the flag 1
// (CP_163 D-5).
UTEST(frame, PN_1_panels)
{
    begin();
    frame_run();
    EXPECT_EQ(N(log_n - 1), N(log_find("panel")));
    EXPECT_EQ(N(C_PANEL), N(px(179, 34)));
    EXPECT_EQ(N(C_PANEL2), N(px(179, 70)));
    EXPECT_EQ(N(0), N(g_sf3.status_panel_redraw));
    begin();
    g_world.dgroup.combat_state = 1;
    frame_run();
    EXPECT_TRUE(LOG_IS(PC));
    EXPECT_EQ(N(0), N(px(179, 34)));
    EXPECT_EQ(N(0), N(px(179, 70)));
    EXPECT_EQ(N(1), N(g_sf3.status_panel_redraw));
}

// PN-2: in combat no disengage at 7000, at 7001 without the combat panel shown, or with the high
// word -1.
UTEST(frame, PN_2_no_disengage)
{
    static const struct {
        int32_t dist;
        bool shown;
    } rows[3] = {{7000, true}, {7001, false}, {-57344, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.combat_state = 1;
        g_world.dgroup.enemy_dist = rows[i].dist;
        if (rows[i].shown) {
            b_ctl[0].next = &b_combat;
        }
        frame_run();
        EXPECT_EQ(0, log_count("combat_disengage"));
        EXPECT_TRUE(b_ctl[0].next == (rows[i].shown ? &b_combat : &b_ctl[1]));
    }
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// [DR-1.0.1 #233] PN-3's current game (CP_233 §4 FR): SCRATCH/pn3/current with a DEFAULT.CRW of
// count 0, which the disengage's store and reload open.
static bool pn3_current(void)
{
    static char dir[1024];
    snprintf(dir, sizeof dir, "%s/pn3/current", SJPORT_TEST_SCRATCH);
    char path[1100];
    snprintf(path, sizeof path, "%s/DEFAULT.CRW", dir);
    static const uint8_t zero[2] = {0, 0};
    if (!host_remove_tree(dir) || !host_make_dirs(dir) || !host_save_file(path, zero, 2)) {
        return false;
    }
    FilesPlaces places = {NULL, dir};
    files_set_places(&places);
    return true;
}

// [DR-1.0.1 #233] PN-3's log (CP_233 §4 FR): the disengage's line in 14h, " Disenaged.", the
// summary of the base (our hull against an encounter_hull of 0: light damage; the crew line's 9:
// CP_221 F-1; the enemy's hull at its hull_max: no damage), then caplog_entry_end's event.
static const char *const pn3_log[6] = {"line: DISENGAGING CAPT.",
                                       "log:  Disenaged.",
                                       "log:  Ship sustained light damage.",
                                       "log:  9 crew lost in the battle.",
                                       "log:  No damage to the enemy ship.",
                                       "log end"};

// PN-3 (sandbox: button_panel_redraw loads OPSF.MSH): in combat beyond 7000 (7001, 65536) with
// the combat panel shown: the travel panel chained, the dispatcher reset, combat_disengage last.
// [DR-1.0.1 #233] combat_disengage is ported (CP_233 §4 FR): its line, its log's appends and "log
// end" end the log in place of its name, combat_state 0.
UTEST(frame, PN_3_disengage)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's OPSF.MSH");
    }
    static const int32_t rows[2] = {7001, 65536};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        files_reset();
        files_set_places(NULL);
        ASSERT_TRUE(content_set_installation(game_dir()));
        ASSERT_TRUE(pn3_current()); // [DR-1.0.1 #233]
        g_world.dgroup.combat_state = 1;
        g_world.dgroup.enemy_dist = rows[i];
        b_ctl[0].next = &b_combat;
        g_gui_active = &b_ctl[1];
        g_gui_state = 4;
        frame_run();
        EXPECT_TRUE(b_ctl[0].next == &b_nspace);
        EXPECT_TRUE(g_gui_active == NULL);
        EXPECT_EQ(N(0), N(g_gui_state));
        // [DR-1.0.1 #231] The quiet AI leaves no name before it (CP_231 §4 FR). [DR-1.0.1 #233]
        // combat_disengage's log alone (CP_233 §4 FR).
        EXPECT_TRUE(LOG_IS(pn3_log));
        EXPECT_EQ(N(0x14), N(line_color("DISENGAGING CAPT.")));
        EXPECT_EQ(N(0), N(g_world.dgroup.combat_state));
    }
}

// SH-2: the crystal sphere by the new distance: state, distance, bridge position 5, the state
// after, the line (1 approaching, 2 reached) and the stop. [DR-1.0.1 #160] The stop's
// spelljam_set_mode(0) read from its effects (CP_160 D-10): the clock 19/1 from 7FFFh, streak
// [19] cleared, the clock already 19 at the reached line; else both kept.
UTEST(frame, SH_2_sphere)
{
    static const struct {
        int32_t state, dist, position, want, line;
    } rows[8] = {{1, 31999, 1, 0, 0}, {0, 32000, 1, 0, 0}, {0, 33000, 1, 0, 0},
                 {0, 33001, 1, 1, 1}, {0, 33001, 0, 1, 0}, {1, 35000, 1, 1, 0},
                 {1, 35001, 1, 2, 2}, {2, 40000, 1, 2, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->sphere_warning = (uint8_t)rows[i].state;
        d->ship_obj.speed = 7;
        d->clock_steps = 0x7FFF;
        d->clock_seconds = 0x7FFF;
        d->jam_streaks[19].active = 1;
        g_party.crew_positions[5] = (uint8_t)rows[i].position;
        d->ship_obj.pos.sys_x = rows[i].dist; // [DR-1.0.1 #162] the sun beside our ship
        frame_run();
        EXPECT_EQ(N(rows[i].want), N(d->sphere_warning));
        EXPECT_EQ(N(rows[i].line != 0 ? 1 : 0), N(lines()));
        if (rows[i].line == 1) {
            EXPECT_EQ(N(0x14), N(line_color("APROACHING THE CRYSTAL SPHERE!")));
        }
        bool reached = rows[i].state == 1 && rows[i].want == 2;
        EXPECT_EQ(N(reached ? 19 : 0x7FFF), N(d->clock_steps));
        EXPECT_EQ(N(reached ? 1 : 0x7FFF), N(d->clock_seconds));
        EXPECT_EQ(N(reached ? 0 : 1), N(d->jam_streaks[19].active));
        EXPECT_EQ(N(reached ? 0 : 7), N(d->ship_obj.speed));
        if (rows[i].line == 2) {
            EXPECT_EQ(N(0x14), N(line_color("WE HAVE REACHED THE CRYSTAL SPHERE!")));
            EXPECT_EQ(N(19), N(hk.steps_at_reached));
        }
    }
}

// NV-1: the navigation messages 1-5 (4 in colour 0Eh, the rest 14h; 2 sets "NONE" over the
// destination's first 5 bytes), 6 the redraw, 7 and 255 nothing; 0 after each. [DR-1.0.1 #163]
// The line after the panel, its flag 0 at it; the redraw the strip with bowvw (CP_163 D-5).
UTEST(frame, NV_1_nav)
{
    static const struct {
        const char *text;
        int color, message;
    } rows[8] = {{"REACHED END OF FIRST LEG OF TRIP.", 0x14, 1},
                 {"REACHED DESTINATION.", 0x14, 2},
                 {"ADJUSTING COURSE TO AVOID THE SUN.", 0x14, 3},
                 {"HELM NOT RESPONDING.", 0x0E, 4},
                 {"CAN'T MOVE! STILL GRAPPLED!", 0x14, 5},
                 {NULL, 0, 6},
                 {NULL, 0, 7},
                 {NULL, 0, 255}};
    static const char *const redraw[1] = {"strip bowvw"};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->nav_message = (uint8_t)rows[i].message;
        memset(d->destination_name, 'X', sizeof d->destination_name);
        frame_run();
        EXPECT_EQ(N(0), N(d->nav_message));
        if (rows[i].text != NULL) {
            EXPECT_EQ(N(rows[i].color), N(line_color(rows[i].text)));
            EXPECT_EQ(N(log_n - 1), N(log_find("panel") + 1));
            EXPECT_EQ(N(0), N(hk.redraw_at_line));
        } else if (rows[i].message == 6) {
            EXPECT_TRUE(log_is_p_tail(redraw, 1));
        } else {
            EXPECT_TRUE(LOG_IS(P));
        }
        if (rows[i].message == 2) {
            EXPECT_EQ(0, memcmp(d->destination_name, "NONE", 5));
            EXPECT_EQ(N('X'), N(d->destination_name[5]));
            EXPECT_EQ(N('X'), N(d->destination_name[89]));
        } else {
            EXPECT_EQ(N('X'), N(d->destination_name[0]));
        }
    }
}

// ------------------------------------------------------------- AS, DK, HL: after the update

// AS-1: out of a field, a new day rolls per day passed: days 3 to 5 with both rolls 15 or more two
// draws; the first under 15 one draw and the field; the same day none; 8000h against 0 (|d|
// stays negative) none; asteroid_day takes the day. [DR-1.0.1 #153] encounter_day is the day in
// every row (the day's update idle), and the hit row reads the real asteroid_field_enter (CP_153
// D-7): P, then its line in colour 4, debris_spawn*6 and encounter_start exactly when the 10th
// draw's roll by 100 is below 5; in_asteroid_field 2, spawn_chance 99, debris_max 12, the clock
// copied; 8 draws more. [DR-1.0.1 #163] The six spawns by their slots 0-5 (6 left free) and their
// 5 draws each (CP_163 D-5): 38 draws more, the encounter's roll the 40th draw.
UTEST(frame, AS_1_days)
{
    uint32_t seed_hit = 1;
    while (roll_at(seed_hit, 2, 1000) >= 15) {
        seed_hit++;
    }
    uint32_t seed_miss = 1;
    while (roll_at(seed_miss, 2, 1000) < 15 || roll_at(seed_miss, 3, 1000) < 15) {
        seed_miss++;
    }
    static const struct {
        int16_t asteroid_day, day;
        bool hit;
        int draws, enters;
    } rows[4] = {
        {3, 5, false, 3, 0}, {3, 5, true, 40, 1}, {5, 5, false, 1, 0}, {-32768, 0, false, 1, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        uint32_t seed = rows[i].hit ? seed_hit : seed_miss;
        g_rand.seed = seed;
        WorldDgroup *d = &g_world.dgroup;
        g_world.game.asteroid_day = rows[i].asteroid_day;
        d->day = rows[i].day;
        g_world.game.encounter_day = rows[i].day;
        d->hour = 6;
        d->minute = 7;
        d->second = 8;
        // [DR-1.0.1 #225] The field's encounter is the real one, on the sandbox (CP_225 EA-F).
        bool met = rows[i].enters != 0 && roll_at(seed, 40, 100) < 5;
        if (met) {
            SANDBOX_CASE();
            ASSERT_TRUE(enc_fixture());
        }
        frame_run();
        if (met) {
            EXPECT_TRUE(enc_done(seed, rows[i].draws));
        } else {
            EXPECT_EQ(N(seed_after(seed, rows[i].draws)), N(g_rand.seed));
        }
        EXPECT_EQ(N(rows[i].enters != 0 ? 2 : 0), N(d->in_asteroid_field));
        EXPECT_EQ(N(rows[i].day), N(g_world.game.asteroid_day));
        if (rows[i].enters != 0) {
            static const char *const tail[2] = {"line: ASTEROID FIELD AHEAD!", "encounter"};
            EXPECT_TRUE(log_is_p_tail(tail, met ? 2 : 1));
            for (int k = 0; k < 7; k++) {
                EXPECT_EQ(N(k < 6 ? 1 : 0), N(d->debris[k].view));
            }
            EXPECT_EQ(4, line_color("ASTEROID FIELD AHEAD!"));
            EXPECT_EQ(N(99), N(d->spawn_chance));
            EXPECT_EQ(N(12), N(d->debris_max));
            EXPECT_EQ(N(6), N(g_world.game.asteroid_hour));
            EXPECT_EQ(N(7), N(g_world.game.asteroid_minute));
            EXPECT_EQ(N(8), N(g_world.game.asteroid_second));
        } else {
            EXPECT_TRUE(LOG_IS(P));
        }
    }
}

// [DR-1.0.1 #221] The log's current game (CP_221 FR-0): SCRATCH/log, fresh, as the current game
// (the save folder unset), no CAPLOG.TMP entry (hand-off entries outlive a reset).
static char log_dir[1024];

static bool log_place(void)
{
    snprintf(log_dir, sizeof log_dir, "%s/log", SJPORT_TEST_SCRATCH);
    if (!host_remove_tree(log_dir) || !host_make_dirs(log_dir)) {
        return false;
    }
    FilesPlaces places = {NULL, log_dir};
    files_set_places(&places);
    (void)files_unlink("caplog.tmp");
    return true;
}

// [DR-1.0.1 #221] The log's CAPLOG.LOG equal to want (NULL: no file), and no CAPLOG.TMP entry.
static bool log_file_is(const char *want)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/CAPLOG.LOG", log_dir);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    bool ok =
        want == NULL ? got == NULL : got != NULL && n == strlen(want) && memcmp(got, want, n) == 0;
    if (!ok) {
        fprintf(stderr, "CAPLOG.LOG: %s'%.*s', want '%s'\n", got == NULL ? "missing " : "",
                got != NULL ? (int)n : 0, got != NULL ? (const char *)got : "",
                want != NULL ? want : "(none)");
    }
    host_free(got);
    return ok && files_access("caplog.tmp", 0) != 0;
}

// [DR-1.0.1 #221] The log entries whose text begins "log: ", repeats included.
static int log_appends(void)
{
    int c = 0;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        c += strncmp(log_names[i], "log: ", 5) == 0 ? log_reps[i] : 0;
    }
    return c;
}

// AS-2: in a field of 10 s: 10 s passed nothing; 11 by the seconds, an hour, leave (debris_max 4,
// spawn_chance 5, the line, the log's entry); 600 minutes wrap negative in 16 bits: nothing.
// [DR-1.0.1 #163] The field's spawn by slot 0 filled and its 5 draws; g_sprintf_buf at the log's
// entry as the panel left it (CP_163 D-5). [DR-1.0.1 #221] The real log's entry: the date, the
// begin, the frame's text, the line end, the end; CAPLOG.LOG that text, depth 0 (CP_221 FR-1).
UTEST(frame, AS_2_field_end)
{
    static const struct {
        int16_t hour, minute;
        int32_t second;
        bool leaves;
    } rows[4] = {{0, 0, 10, false}, {0, 0, 11, true}, {1, 0, 0, true}, {0, 600, 0, false}};
    static const char *const tail[6] = {"line: LEAVING ASTEROID FIELD.",
                                        "log: 1st of JAN, 1992",
                                        "log begin",
                                        "log: : Encountered asteroid field, no damage to ship.",
                                        "log: \n",
                                        "log end"};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        ASSERT_TRUE(log_place()); // [DR-1.0.1 #221]
        WorldDgroup *d = &g_world.dgroup;
        SF3_GAME *game = &g_world.game;
        d->in_asteroid_field = 1;
        d->debris_max = 9;
        game->asteroid_duration = 10;
        d->hour = rows[i].hour;
        d->minute = rows[i].minute;
        d->second = rows[i].second;
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "%s", "SENTINEL");
        frame_run();
        EXPECT_EQ(N(seed_after(SEED, 6)), N(g_rand.seed));
        EXPECT_EQ(N(1), N(d->debris[0].view));
        EXPECT_EQ(N(rows[i].leaves ? 0 : 1), N(d->in_asteroid_field));
        EXPECT_EQ(N(rows[i].leaves ? 4 : 9), N(d->debris_max));
        EXPECT_EQ(N(rows[i].leaves ? 5 : 0), N(d->spawn_chance));
        if (rows[i].leaves) {
            const char *want[20];
            size_t n = 0;
            cat3(want, COUNT(want), &n, P, COUNT(P), tail, COUNT(tail), NULL, 0);
            EXPECT_TRUE(log_is(want, n));
            EXPECT_EQ(N(0x14), N(line_color("LEAVING ASTEROID FIELD.")));
            // [DR-1.0.1 #221] CP_221 FR-1.
            EXPECT_TRUE(
                log_file_is("1st of JAN, 1992: Encountered asteroid field, no damage to ship.\n"));
            EXPECT_EQ(N(0), N(g_world.game.log_depth));
        } else {
            EXPECT_EQ(0, log_count("log begin")); // [DR-1.0.1 #221]
            EXPECT_TRUE(log_file_is(NULL));
        }
    }
}

// AS-3: leaving with 3 hits: the hits' entry in g_sprintf_buf at caplog_append; with none, the
// buffer untouched; spelljamming or in combat spawn_chance 0; bridge position 5 empty no line.
// [DR-1.0.1 #163] Untouched: as the panel left it, or SENTINEL in combat (no panel: CP_163 D-5).
// [DR-1.0.1 #221] The real log: one append of the frame's text among the three (the date, the
// text, the line end), and CAPLOG.LOG the date, that text and the line end (CP_221 FR-2).
UTEST(frame, AS_3_field_log)
{
    static const struct {
        uint8_t hits, position, combat;
        int16_t jamming, chance;
        int lines;
    } rows[5] = {{3, 1, 0, 0, 5, 1},
                 {0, 1, 0, 0, 5, 1},
                 {0, 1, 0, 1, 0, 1},
                 {0, 1, 1, 0, 0, 1},
                 {0, 0, 0, 0, 5, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        ASSERT_TRUE(log_place()); // [DR-1.0.1 #221]
        WorldDgroup *d = &g_world.dgroup;
        d->in_asteroid_field = 1;
        d->asteroid_hits = rows[i].hits;
        d->ship_obj.spelljamming = rows[i].jamming;
        d->combat_state = rows[i].combat;
        d->second = 1;
        g_party.crew_positions[5] = rows[i].position;
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "%s", "SENTINEL");
        frame_run();
        EXPECT_EQ(N(rows[i].chance), N(d->spawn_chance));
        EXPECT_EQ(N(0), N(d->asteroid_hits));
        EXPECT_EQ(N(rows[i].lines), N(line_color("LEAVING ASTEROID FIELD.") == 0x14 ? 1 : 0));
        // [DR-1.0.1 #221] CP_221 FR-2.
        const char *text = rows[i].hits != 0 ? ": Encountered asteroid field, took 3 hits."
                                             : ": Encountered asteroid field, no damage to ship.";
        char entry_text[LOG_NAME];
        snprintf(entry_text, sizeof entry_text, "log: %s", text);
        EXPECT_EQ(N(1), N(log_count(entry_text)));
        EXPECT_EQ(N(3), N(log_appends()));
        char file[LOG_NAME];
        snprintf(file, sizeof file, "1st of JAN, 1992%s\n", text);
        EXPECT_TRUE(log_file_is(file));
    }
}

// [DR-1.0.1 #159] The leave's effect (CP_159 C-8): the ship at planet 3's sys, cells (0, -72) (its
// heading 0 turned and back), x, y 0, speed 0, mode 0, route_legs 0.
static bool left_planet_3(void)
{
    const WorldDgroup *d = &g_world.dgroup;
    const SPACE_OBJECT *ship = &d->ship_obj;
    bool ok = ship->pos.x == 0 && ship->pos.y == 0 && ship->pos.cell_x == 0 &&
              ship->pos.cell_y == -72 && ship->pos.sys_x == 30003 && ship->pos.sys_y == 30000 &&
              ship->heading == 0 && ship->speed == 0 && ship->spelljamming == 0 &&
              d->route_legs == 0;
    if (!ok) {
        fprintf(stderr,
                "the ship (%ld, %ld, %ld, %ld, %ld, %ld) heading %d speed %d mode %d legs %u\n",
                (long)ship->pos.x, (long)ship->pos.y, (long)ship->pos.cell_x,
                (long)ship->pos.cell_y, (long)ship->pos.sys_x, (long)ship->pos.sys_y, ship->heading,
                ship->speed, ship->spelljamming, d->route_legs);
    }
    return ok;
}

// [DR-1.0.1 #161] DK-1's current game (CP_161 §4): SCRATCH/dk1, whose DEFAULT.CRW holds a fighter
// at level 1 (hp 3 of 9) and a -10 record; space.frame is a scratch test from #161.
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

static char dk_dir[1024];
static uint8_t dk_crw[2 + 2 * CHARACTER_SIZE];

// The current game's file name (host's block), its size in *n.
static uint8_t *dk_load(const char *name, size_t *n)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", dk_dir, name);
    return host_load_file(path, n);
}

static bool dk_current(void)
{
    snprintf(dk_dir, sizeof dk_dir, "%s/dk1", SJPORT_TEST_SCRATCH);
    if (!host_remove_tree(dk_dir) || !host_make_dirs(dk_dir)) {
        return false;
    }
    CHARACTER c;
    memset(&c, 0, sizeof c);
    c.class_bits = 4;
    c.level = 1;
    c.hp = 3;
    c.hp_max = 9;
    c.abilities[3] = 10;
    memset(dk_crw, 0, sizeof dk_crw);
    dk_crw[0] = 2;
    world_character_write(&c, dk_crw + 2);
    c.hp = -10;
    world_character_write(&c, dk_crw + 2 + CHARACTER_SIZE);
    char path[1100];
    snprintf(path, sizeof path, "%s/DEFAULT.CRW", dk_dir);
    if (!host_save_file(path, dk_crw, sizeof dk_crw)) {
        return false;
    }
    files_reset();
    FilesPlaces places = {NULL, dk_dir};
    files_set_places(&places);
    return true;
}

// [DR-1.0.1 #165] The sandbox's start for the real menus (CP_165 D-7): the installation (with
// dk_current's folder as the current game when current), the two save buffers, the first control
// (group 63h, hotkey A) DISK's id 1.
static uint8_t gu_save_sf[24000], gu_save_op[22000];

static bool menus_sandbox(bool current)
{
    files_reset();
    FilesPlaces places = {NULL, dk_dir};
    files_set_places(current ? &places : NULL);
    if (!content_set_installation(game_dir())) {
        return false;
    }
    g_save_buffer = gu_save_sf;
    g_sf3.save_op_buffer = gu_save_op;
    b_ctl[0].id = 1;
    return true;
}

// At planet_orbit_menu, after the levels and the healing: the travel days, the captain's hp, the
// other officers' hp summed, DEFAULT.PTY's captain hp (written by the levels, before the healing),
// the crew file's sailor and its -10 record.
static void dk_at_menu(void)
{
    hk.menu_seen = true;
    hk.travel_at_menu = g_world.game.travel_days;
    hk.captain_hp_at_menu = g_party.crew[0].hp;
    int16_t sum = 0;
    for (int i = 1; i < 10; i++) {
        sum = (int16_t)(sum + (g_party.crew[i].hp < 0 ? -g_party.crew[i].hp : g_party.crew[i].hp));
    }
    hk.officers_hp_at_menu = sum;
    size_t n = 0;
    uint8_t *pty = dk_load("DEFAULT.PTY", &n);
    if (pty != NULL && n == PARTY_SIZE) {
        static PARTY p;
        world_party_read(pty, &p);
        hk.pty_hp_at_menu = p.crew[0].hp;
    } else {
        hk.pty_hp_at_menu = 0x7777;
    }
    host_free(pty);
    uint8_t *crw = dk_load("DEFAULT.CRW", &n);
    if (crw != NULL && n == sizeof dk_crw) {
        CHARACTER c;
        world_character_read(crw + 2, &c);
        hk.sailor_hp_at_menu = c.hp;
        hk.dead_kept_at_menu =
            memcmp(crw + 2 + CHARACTER_SIZE, dk_crw + 2 + CHARACTER_SIZE, CHARACTER_SIZE) == 0;
    } else {
        hk.sailor_hp_at_menu = 0x7777;
    }
    host_free(crw);
}

// DK-1: docking out of combat: the enemy images freed, the debris and dust cleared, the clock at
// mode 0's rate, the redraw, the levels, the healing, the orbit menu, then the leave and the
// redraw; the panel's second image due, docking 0. [DR-1.0.1 #161] The levels and the healing
// leave no name (CP_161 §4): the captain (a fighter at level 1, xp 0, hp_max 10, crew_hp 4) takes
// 4 from crew_hp and nobody rises (no box, no draw beside the frame's one), DEFAULT.PTY is written
// with 4, then the 3 travel days bring him to 7 and the crew file's sailor from 3 to 6, the -10
// record kept; the other officers' hp 0 (crew_hp 0; their hp_max 0). [DR-1.0.1 #163] The redraws
// the strip (clearvw alone while docking, bowvw after the leave), the panel's flag 0 at the menu
// (the panel drawn) and 1 after it; the reads at the first redraw go (CP_163 D-5).
// [DR-1.0.1 #165] The real orbit menu on the sandbox with quit_to_dos 1 (CP_165 D-7): its line
// "CAPT, now orbiting KARPRI." in the menu's place, the reads there; after, the panel's chain
// back (b_ctl[1]) and DOCK3 freed (the live blocks the base's less nine).
UTEST(frame, DK_1_docking)
{
    SANDBOX_CASE();
    begin();
    ASSERT_TRUE(dk_current());
    ASSERT_TRUE(menus_sandbox(true));
    b_ctl[0].id = 0x30;
    WorldDgroup *d = &g_world.dgroup;
    d->docking = 1;
    d->dock_planet = 3;
    memcpy(d->planets[3].name, "KARPRI", 7);
    g_sf3.quit_to_dos = 1;
    d->debris[11].view = 1;
    d->space_dust[29].active = 1;
    // [DR-1.0.1 #162] The base's nine mem_alloc blocks (CP_162 D-7).
    ASSERT_TRUE(g_sf3.enemy_ship_images[0] != NULL);
    ASSERT_TRUE(g_sf3.enemy_ship_images[8] != NULL);
    size_t live = mem_test_live();
    // [DR-1.0.1 #159] The ship the leave puts out (CP_159 D-13).
    d->ship_obj.speed = 5;
    d->route_legs = 1;
    CHARACTER *capt = &g_party.crew[0];
    capt->class_bits = 4;
    capt->level = 1;
    capt->hp = 50;
    capt->hp_max = 10;
    capt->abilities[3] = 10;
    for (int i = 1; i < 10; i++) {
        g_party.crew[i].hp = (int16_t)(20 + i);
    }
    g_world.game.crew_hp[0] = 4;
    g_world.game.travel_days = 3;
    hk.dk = true;
    frame_run();
    for (int i = 0; i < 9; i++) {
        EXPECT_TRUE(g_sf3.enemy_ship_images[i] == NULL);
    }
    EXPECT_EQ(N(live - 9), N(mem_test_live()));
    EXPECT_EQ(N(0), N(d->debris[11].view));
    EXPECT_EQ(N(0), N(d->space_dust[29].active));
    EXPECT_EQ(N(0x13), N(d->clock_steps));
    EXPECT_EQ(N(1), N(d->clock_seconds));
    EXPECT_EQ(N(1), N(g_sf3.status_panel_redraw));
    EXPECT_EQ(N(0), N(d->docking));
    // [DR-1.0.1 #165] The whole log: the menu's line formats g_sprintf_buf before the first
    // observation after the panel, which therefore shows only as its flag 0 at the line
    // (redraw_at_menu below; CP_165 D-7).
    static const char *const want[3] = {"strip", "line: CAPT, now orbiting KARPRI.", "strip bowvw"};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_TRUE(left_planet_3());
    EXPECT_TRUE(b_ctl[0].next == &b_ctl[1]); // [DR-1.0.1 #165]
    ASSERT_TRUE(hk.menu_seen);
    EXPECT_EQ(N(0), N(hk.redraw_at_menu));
    EXPECT_EQ(N(0), N(hk.travel_at_menu));
    EXPECT_EQ(N(7), N(hk.captain_hp_at_menu));
    EXPECT_EQ(N(0), N(hk.officers_hp_at_menu));
    EXPECT_EQ(N(4), N(hk.pty_hp_at_menu));
    EXPECT_EQ(N(6), N(hk.sailor_hp_at_menu));
    EXPECT_TRUE(hk.dead_kept_at_menu);
    bool box = false;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        box = box || strncmp(log_names[i], "box: ", 5) == 0;
    }
    EXPECT_FALSE(box);
    // The frame's spawn roll alone: the levels draw nothing.
    DRAWS(1);
}

// DK-2: docking in combat: the leave and the redraw only; [DR-1.0.1 #161] neither the levels nor
// the healing: travel_days kept (CP_161 §4).
UTEST(frame, DK_2_docking_combat)
{
    begin();
    g_world.dgroup.docking = 1;
    g_world.dgroup.combat_state = 1;
    // [DR-1.0.1 #159] The ship the leave puts out (CP_159 D-13).
    g_world.dgroup.dock_planet = 3;
    g_world.dgroup.ship_obj.speed = 5;
    g_world.dgroup.route_legs = 1;
    g_world.game.travel_days = 3;
    frame_run();
    static const char *const tail[1] = {"strip bowvw"}; // [DR-1.0.1 #163]
    const char *want[20];
    size_t n = 0;
    cat3(want, COUNT(want), &n, PC, COUNT(PC), tail, 1, NULL, 0);
    EXPECT_TRUE(log_is(want, n));
    EXPECT_EQ(N(0), N(g_world.dgroup.docking));
    EXPECT_EQ(N(3), N(g_world.game.travel_days));
    EXPECT_TRUE(left_planet_3());
}
// HL-1: a hull of 1 returns.
UTEST(frame, HL_1_hull)
{
    begin();
    g_world.game.ship.hull = 1;
    g_world.game.ship.hull_max = 2;
    frame_run();
    EXPECT_TRUE(LOG_IS(P));
}

// ---------------------------------------------------------------------- OR: the order of calls

// OR-1: stage 9's encounter, F8 pending, a field ending (its spawn), the sun's first warning, a
// debris and the enemy, debris hitting, HD-1's reports, a hull hit, ours badly damaged, no air, a
// course, the first leg: the whole order. [DR-1.0.1 #163] The ten by their effects (CP_163 D-5):
// F8's redraw the strip with starvw before the sun's line, the field's spawn into slot 0 (its 5
// draws), the panel before the first leg's line. [DR-1.0.1 #221] The log's five entries in place
// of the three stub names, on the log's current game (CP_221 FR-3). [DR-1.0.1 #225] On the
// sandbox, the real encounter, the log's current game holding its files (CP_225 EA-F).
UTEST(frame, OR_1_order)
{
    SANDBOX_CASE();
    begin();
    ASSERT_TRUE(log_place());                   // [DR-1.0.1 #221]
    ASSERT_TRUE(enc_fixture_in(log_dir, true)); // [DR-1.0.1 #225]
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    d->story_stage = 9;
    d->story_trigger = 1;
    d->gui_event_pending = 1;
    event(6, -0x42);
    d->in_asteroid_field = 1;
    d->second = 1;
    d->ship_obj.pos.sys_x = 289; // [DR-1.0.1 #162] the sun 289 away, beside our ship
    d->debris[5].view = 1;
    d->enemy_present = 1;
    // [DR-1.0.1 #159] Debris 5 at the ship: collision 2 by geometry (CP_159 D-13).
    debris_at_ship(5);
    dealt_set(hd_damage, hd_hits);
    game->enemy.speed = 4;
    game->damage_taken[0] = 4;
    game->hits_taken[0] = 1;
    game->ship.hull = 40;
    d->air_message = 3;
    d->course_message = 1;
    d->nav_message = 1;
    shake_buffers(); // [DR-1.0.1 #167] CP_167 D-8
    // [DR-1.0.1 #232] Ours badly damaged before (CP_232 §4 FR's fallback): the encounter's draws
    // give this frame's crit effect 0, whose death the AI's recount turns into the officers'
    // lines, so the crit and "SHIP BADLY DAMAGED!" leave the order here and BD-2 keeps them.
    game->badly_damaged = 1;
    frame_run();
    // [DR-1.0.1 #153] Without travel_day_update (CP_153 D-7); [DR-1.0.1 #159] without
    // ship_collision_test (CP_159 D-13); [DR-1.0.1 #162] without the projections (CP_162 §4);
    // [DR-1.0.1 #164] without shot_impacts_update, no shot flying (CP_164 D-5).
    // [DR-1.0.1 #221] The log's five entries last (CP_221 FR-3). [DR-1.0.1 #225] The real
    // encounter first (CP_225 EA-F): the frame then in combat (the reloads, the small arms, the
    // combat panel and the AI in place of the status panel), HD-1's reports gone with the dealt
    // counters the encounter resets (CP_225 F-11), and the field's entry nested in the
    // encounter's open one (no date, no line end: CAPLOG.TMP holds both, CAPLOG.LOG none).
    // [DR-1.0.1 #229] The six ported leave no name: the combat panel's token before
    // combat_ai_update (CP_229 §4 FR).
    // [DR-1.0.1 #231] The AI leaves no name (CP_231 §4 FR).
    // [DR-1.0.1 #232] debris_hit_ship leaves its line before the shake, and its hit makes the
    // field's entry "took 1 hits." (CP_232 §4 FR).
    static const char *const want[14] = {
        "encounter",
        "strip starvw",
        "line: APPROACHING THE SUN.",
        "line: CAP'N! WE'VE BEEN HIT BY SPACE DEBRIS!", // [DR-1.0.1 #232]
        "shake",                                        // [DR-1.0.1 #167]
        "line: CAPT, THE HULL HAS BEEN HIT FOR 4 DAMAGE!",
        "line: CAPT, THE SHIP HAS NO AIR! ARRRGH...",
        "line: ADJUSTING COURSE TO 0",
        "combat panel",
        "line: REACHED END OF FIRST LEG OF TRIP.",
        "line: LEAVING ASTEROID FIELD.",
        "log begin",
        "log: : Encountered asteroid field, took 1 hits.", // [DR-1.0.1 #232]
        "log end",
    };
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_TRUE(enc_done(SEED, 0));
    EXPECT_EQ(N(1), N(game->log_depth));
    char path[1100];
    snprintf(path, sizeof path, "%s/CAPLOG.LOG", log_dir);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    EXPECT_TRUE(got == NULL);
    host_free(got);
    FILEOBJ *f = file_open("caplog.tmp", "r");
    ASSERT_TRUE(f != NULL);
    char tmp[200];
    memset(tmp, 0, sizeof tmp);
    (void)file_read(f, tmp, sizeof tmp - 1);
    file_close(f);
    static const char head[] = "1st of JAN, 1992: Encountered a ";
    static const char tail[] = "!: Encountered asteroid field, took 1 hits."; // [DR-1.0.1 #232]
    size_t len = strlen(tmp);
    EXPECT_EQ(0, strncmp(tmp, head, sizeof head - 1));
    EXPECT_TRUE(len > sizeof tail && strcmp(tmp + len - (sizeof tail - 1), tail) == 0);
    EXPECT_EQ(N(0x100), N(d->ship_obj.view));
    EXPECT_EQ(N(1), N(d->debris[0].view));
}

// OR-2: in combat a fire event, a field, a shot, an effect, the enemy and docking. [DR-1.0.1 #229]
// Shot 3 at the enemy's in-cell position touches the citadel (kind 6): its line in the impacts'
// place, then the combat panel's token (CP_229 §4 FR).
UTEST(frame, OR_2_combat_order)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->combat_state = 1;
    event(0x0E, 0);
    d->in_asteroid_field = 1;
    g_world.game.asteroid_duration = 1000;
    d->shots[3].speed = 1;
    d->enemy_obj.kind = 6; // [DR-1.0.1 #229]
    d->effects[4].active = 1;
    d->enemy_present = 1;
    d->docking = 1;
    frame_run();
    // [DR-1.0.1 #153] Without travel_day_update (CP_153 D-7); [DR-1.0.1 #159] without
    // ship_collision_test and ship_leave_planet (CP_159 D-13); [DR-1.0.1 #162] without the
    // projections (CP_162 §4).
    // [DR-1.0.1 #163] The field's spawn finds no slot (debris_max 0); the redraw after the leave
    // the strip with bowvw (CP_163 D-5). [DR-1.0.1 #164] Shot 3's touch test in the impacts' place
    // (CP_164 D-5).
    // [DR-1.0.1 #229] The six ported leave no name (CP_229 §4 FR).
    // [DR-1.0.1 #230] fire_weapons' line in its place, its start's draw first (CP_230 §4 FR).
    // [DR-1.0.1 #231] The AI leaves no name (CP_231 §4 FR).
    static const char *const want[4] = {"line: SORRY, CAP'N, NO WEAPONS READY.",
                                        "line: WEAPONS HAVE NO AFFECT ON THE CITADEL!",
                                        "combat panel", "strip bowvw"};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(0x0E), N(line_color("WEAPONS HAVE NO AFFECT ON THE CITADEL!")));
    EXPECT_EQ(N(0), N(d->shots[3].speed));
    DRAWS(2);
}

// ------------------------------------------------- [DR-1.0.1 #163] VF: view_frame_draw

// The strip's expected row 0 (CP_163 C-8): blank, clearvw (6 x 1 in 2Bh) at 2Ch, then the image
// of index dir (-1 none) at its column.
static void strip_ref(uint8_t *row, int dir)
{
    static const int x[4] = {BOWVW_X, PORTVW_X, STERNVW_X, STARVW_X};
    memset(row, 0, W);
    memset(row + CLEARVW_X, C_CLEARVW, 6);
    if (dir >= 0) {
        memset(row + x[dir], C_BOWVW + dir, (size_t)(2 + dir));
    }
}

// Row 0 blank, then view_frame_draw; row 0 equal to strip_ref(dir).
static bool strip_is(int dir)
{
    uint8_t want[W];
    strip_ref(want, dir);
    bool ok = memcmp(want, tgt->bits, W) == 0;
    if (!ok) {
        fprintf(stderr, "row 0:");
        for (int x = CLEARVW_X; x < STRIP_END; x++) {
            fprintf(stderr, " %02X", tgt->bits[x]);
        }
        fprintf(stderr, "\n");
    }
    return ok;
}

static void strip_draw(void)
{
    memset(tgt->bits, 0, W);
    view_frame_draw();
}

// VF-1: views 0, 100h, 200h, 300h: clearvw at (2Ch, 0), then bowvw at 41h, starvw at 31h, sternvw
// at 3Dh, portvw at 3Eh; 1, FFh, 101h, 1FFh, 201h, 2FFh, 301h and FFFFh clearvw only.
UTEST(frame, VF_1_views)
{
    static const struct {
        int16_t view;
        int dir;
    } rows[12] = {{0, 0},      {0x100, 3},  {0x200, 2},  {0x300, 1},  {1, -1},     {0xFF, -1},
                  {0x101, -1}, {0x1FF, -1}, {0x201, -1}, {0x2FF, -1}, {0x301, -1}, {-1, -1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.ship_obj.view = rows[i].view;
        strip_draw();
        EXPECT_TRUE(strip_is(rows[i].dir));
        EXPECT_EQ(N(0), N(log_n));
    }
}

// VF-2: docking, spelljamming or an event pending, each alone at view 0: clearvw only; all 0:
// bowvw.
UTEST(frame, VF_2_conditions)
{
    static const struct {
        uint8_t docking, pending;
        int16_t jamming;
        int dir;
    } rows[4] = {{1, 0, 0, -1}, {0, 0, 1, -1}, {0, 1, 0, -1}, {0, 0, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->docking = rows[i].docking;
        d->ship_obj.spelljamming = rows[i].jamming;
        d->gui_event_pending = rows[i].pending;
        strip_draw();
        EXPECT_TRUE(strip_is(rows[i].dir));
    }
}

// VF-3: saving on before, 0 after; on a target with an erase buffer no erase record.
UTEST(frame, VF_3_saving)
{
    begin();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *t = drawbuf_create(W, H, 0, 50, 1024, 10, &pos, &margin);
    ASSERT_TRUE(t != NULL);
    drawbuf_select(t);
    g_drawbuf_erase_enabled = 1;
    view_frame_draw();
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
    EXPECT_EQ(N(0), N(t->n_erase));
    EXPECT_EQ(N(C_CLEARVW), N(t->bits[CLEARVW_X]));
    EXPECT_EQ(N(C_BOWVW), N(t->bits[BOWVW_X]));
    drawbuf_select(tgt);
}

// VF-4: docking with images 0-3 NULL, and view 100h with image 0 NULL: drawn, no fatal (the
// images it does not draw are not read).
UTEST(frame, VF_4_unread_null)
{
    begin();
    for (int i = 0; i < 4; i++) {
        g_sf3.view_frame_images[i] = NULL;
    }
    g_world.dgroup.docking = 1;
    strip_draw();
    EXPECT_TRUE(strip_is(-1));
    begin();
    g_sf3.view_frame_images[0] = NULL;
    g_world.dgroup.ship_obj.view = 0x100;
    strip_draw();
    EXPECT_TRUE(strip_is(3));
}

// --------------------------------------------- [DR-1.0.1 #163] PA: status_panel_draw

static DRAWBUF *ref;

// PA's expected picture (as navmap's sp_ref: CP_163 §4): ref holds t's picture before the call
// (t current again: drawbuf_create makes the new buffer current);
// the engine's own drawers put the image at (x + ABh, y + 4), with image2 the second at
// (x + ABh, y + 28h), then the four lines in colour 10h shadowed at (x + B1h, y + 0Ah),
// (x + FAh, y + 0Ah), (x + B1h, y + 15h), (x + B1h, y + 20h).
static void pa_ref_begin(DRAWBUF *t)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
    if (ref == NULL) {
        exit(98);
    }
    memcpy(ref->bits, t->bits, (size_t)W * H);
    drawbuf_select(t);
}

static void pa_ref_end(DRAWBUF *t, int16_t x, int16_t y, bool image2, const char *speed,
                       const char *heading, const char *dest, const char *loc)
{
    drawbuf_select(ref);
    uint16_t saving = g_drawbuf_erase_enabled;
    msh_draw(raw_panel, (int16_t)(x + 0xAB), (int16_t)(y + 4));
    if (image2) {
        msh_draw(raw_panel2, (int16_t)(x + 0xAB), (int16_t)(y + 0x28));
    }
    static char line[256];
    snprintf(line, sizeof line, "SPEED: %s", speed);
    text_draw_shadowed((int16_t)(x + 0xB1), (int16_t)(y + 0x0A), 0x10, line);
    snprintf(line, sizeof line, "HEADING: %s", heading);
    text_draw_shadowed((int16_t)(x + 0xFA), (int16_t)(y + 0x0A), 0x10, line);
    snprintf(line, sizeof line, "DESTINATION: %s", dest);
    text_draw_shadowed((int16_t)(x + 0xB1), (int16_t)(y + 0x15), 0x10, line);
    snprintf(line, sizeof line, "LOCATION: %s", loc);
    text_draw_shadowed((int16_t)(x + 0xB1), (int16_t)(y + 0x20), 0x10, line);
    g_drawbuf_erase_enabled = saving;
    drawbuf_select(t);
}

static bool pa_same(const char *id, const DRAWBUF *t)
{
    for (size_t i = 0; i < (size_t)W * H; i++) {
        if (t->bits[i] != ref->bits[i]) {
            fprintf(stderr, "%s: first difference at (%zu, %zu): %02X, want %02X\n", id, i % W,
                    i / W, t->bits[i], ref->bits[i]);
            return false;
        }
    }
    return true;
}

// One panel at (x, y) on tgt, its reference taken first; the picture compared.
static bool pa_run(const char *id, int16_t x, int16_t y, bool image2, const char *speed,
                   const char *heading, const char *dest, const char *loc)
{
    pa_ref_begin(tgt);
    status_panel_draw(x, y);
    pa_ref_end(tgt, x, y, image2, speed, heading, dest, loc);
    return pa_same(id, tgt);
}

// PA-1: at (8, 1Eh) with the second image due, on a target with an erase buffer: the image at
// (179, 34), the second at (179, 70), the flag 0, saving 1 after, no erase record, the four lines
// at (185, 40), (258, 40), (185, 51), (185, 62); g_sprintf_buf "LOCATION: WILDSPACE"; no draw, no
// stub.
UTEST(frame, PA_1_panel)
{
    begin();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *t = drawbuf_create(W, H, 0, 50, 1024, 10, &pos, &margin);
    ASSERT_TRUE(t != NULL);
    drawbuf_select(t);
    g_sf3.status_panel_redraw = 1;
    g_drawbuf_erase_enabled = 7;
    pa_ref_begin(t);
    status_panel_draw(8, 0x1E);
    EXPECT_EQ(N(0), N(t->n_erase));
    EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
    EXPECT_EQ(N(0), N(g_sf3.status_panel_redraw));
    EXPECT_EQ(N(C_PANEL), N(t->bits[34 * W + 179]));
    EXPECT_EQ(N(C_PANEL), N(t->bits[35 * W + 181]));
    EXPECT_EQ(N(C_PANEL2), N(t->bits[70 * W + 179]));
    EXPECT_EQ(N(C_PANEL2), N(t->bits[70 * W + 181]));
    EXPECT_STREQ("LOCATION: WILDSPACE", g_sprintf_buf);
    pa_ref_end(t, 8, 0x1E, true, "0", "0", "", "WILDSPACE");
    EXPECT_TRUE(pa_same("PA-1", t));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(0);
    drawbuf_select(tgt);
}

// PA-2: the second image not due: not drawn, the flag 0 kept; the places follow (20, 50).
UTEST(frame, PA_2_place)
{
    begin();
    g_sf3.status_panel_redraw = 0;
    EXPECT_TRUE(pa_run("PA-2", 20, 50, false, "0", "0", "", "WILDSPACE"));
    EXPECT_EQ(N(C_PANEL), N(px(191, 54)));
    EXPECT_EQ(N(0), N(px(191, 90)));
    EXPECT_EQ(N(0), N(g_sf3.status_panel_redraw));
}

// PA-3: the heading's degrees, the word zero-extended << 12 / 11651: 2, 3, 3FFh, 400h, -1, -32768
// give 0, 1, 359, 359, 23039, 11519.
UTEST(frame, PA_3_heading)
{
    static const struct {
        int16_t heading;
        const char *text;
    } rows[6] = {{2, "0"},       {3, "1"},      {0x3FF, "359"},
                 {0x400, "359"}, {-1, "23039"}, {-32768, "11519"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_sf3.status_panel_redraw = 0;
        g_world.dgroup.ship_obj.heading = rows[i].heading;
        EXPECT_TRUE(pa_run("PA-3", 8, 0x1E, false, "0", rows[i].text, "", "WILDSPACE"));
    }
}

// PA-4: docking at planets 0 and 7: their names; not docking with dock_planet 8: WILDSPACE; a name
// of 20 'Y's and a destination of 90 'X's with no NUL and a nonzero byte after each: whole and no
// further.
UTEST(frame, PA_4_location)
{
    static const struct {
        uint8_t docking, planet;
        const char *want;
    } rows[3] = {
        {1, 0, "LOCATION: ANADIA"}, {1, 7, "LOCATION: H'CATHA"}, {0, 8, "LOCATION: WILDSPACE"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        memcpy(d->planets[0].name, "ANADIA", 7);
        memcpy(d->planets[7].name, "H'CATHA", 8);
        d->docking = rows[i].docking;
        d->dock_planet = rows[i].planet;
        status_panel_draw(8, 0x1E);
        EXPECT_STREQ(rows[i].want, g_sprintf_buf);
    }
    begin();
    g_sf3.status_panel_redraw = 0;
    WorldDgroup *d = &g_world.dgroup;
    memset(d->planets[0].name, 'Y', sizeof d->planets[0].name);
    d->planets[1].pos.x = 0x41414141;
    memset(d->destination_name, 'X', sizeof d->destination_name);
    d->route_legs = 1;
    d->docking = 1;
    d->dock_planet = 0;
    char y20[21];
    memset(y20, 'Y', 20);
    y20[20] = '\0';
    char x90[91];
    memset(x90, 'X', 90);
    x90[90] = '\0';
    EXPECT_TRUE(pa_run("PA-4", 8, 0x1E, false, "0", "0", x90, y20));
    char want[64];
    snprintf(want, sizeof want, "LOCATION: %s", y20);
    EXPECT_STREQ(want, g_sprintf_buf);
}

// PA-5: spelljamming: "SPEED: SPELLJAM"; speed -1: "SPEED: -1".
UTEST(frame, PA_5_speed)
{
    begin();
    g_sf3.status_panel_redraw = 0;
    g_world.dgroup.ship_obj.spelljamming = 1;
    g_world.dgroup.ship_obj.speed = 7;
    EXPECT_TRUE(pa_run("PA-5", 8, 0x1E, false, "SPELLJAM", "0", "", "WILDSPACE"));
    begin();
    g_sf3.status_panel_redraw = 0;
    g_world.dgroup.ship_obj.speed = -1;
    EXPECT_TRUE(pa_run("PA-5", 8, 0x1E, false, "-1", "0", "", "WILDSPACE"));
}

// PA-6: status_panel_image2 NULL while it is not due: drawn, no fatal.
UTEST(frame, PA_6_image2_unread)
{
    begin();
    g_sf3.status_panel_redraw = 0;
    g_sf3.status_panel_image2 = NULL;
    EXPECT_TRUE(pa_run("PA-6", 8, 0x1E, false, "0", "0", "", "WILDSPACE"));
}

// ------------------------------------------------ [DR-1.0.1 #345] G: the endings (sandbox)

// [DR-1.0.1 #345] fn in a landing (test_ai.c's run_landed): true when it ended there with *code.
static bool run_landed(void (*fn)(void), int *code)
{
    jmp_buf landing;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        proc_begin_dispatch(NULL);
        *code = proc_next()->exit_code;
        return true;
    }
    fn();
    proc_begin_dispatch(NULL);
    return false;
}

// [DR-1.0.1 #345] The G rows' start (CP_345 D-4): begin, empty shutdown slots, the sandbox the
// installation (the fonts, NEBULA1.PCX and the pictures game_over loads), a video mode (begin sets
// none: CP_345 R-5).
static bool g_begin(void)
{
    begin();
    shutdown_init();
    files_reset();
    files_set_places(NULL);
    if (!content_set_installation(game_dir())) {
        return false;
    }
    video_init(3);
    return true;
}

// [DR-1.0.1 #345] The frame in a landing: game_over's request (CP_345 D-4), MODULE_SJ, exit 0, no
// fatal.
static bool game_over_requested(void)
{
    int code = -1;
    if (!run_landed(wildspace_view_frame, &code) || code != 0) {
        fprintf(stderr, "not landed (code %d)\n", code);
        return false;
    }
    return proc_next()->module == MODULE_SJ && proc_last_fatal() == NULL;
}

// [DR-1.0.1 #165] G-1's shutdown probe: planet image 0 freed by then (CP_165 D-7); [DR-1.0.1 #345]
// a flag the case asserts (CP_345 D-4).
static bool g1_freed;

static void g1_probe(void) { g1_freed = g1_freed || g_sf3.planet_images[0] == NULL; }

// G-1: the sun's last warning at 49: the planet images freed, then game_over(4). [DR-1.0.1 #165]
// The real planet_images_free (CP_165 D-7): one planet with a loaded image, which the probe sees
// freed at game_over's shutdown pass. [DR-1.0.1 #345] The request (CP_345 D-4).
UTEST(frame, G_1_sun)
{
    SANDBOX_CASE();
    ASSERT_TRUE(g_begin());
    g_world.dgroup.planet_count = 1;
    g_sf3.planet_images[0] = mem_alloc("planet", 16);
    ASSERT_TRUE(g_sf3.planet_images[0] != NULL);
    g1_freed = false;
    shutdown_register(g1_probe, "probe");
    g_world.dgroup.sun_warning = 6;
    g_world.dgroup.ship_obj.pos.sys_x = 49; // [DR-1.0.1 #162] the sun 49 away
    EXPECT_TRUE(game_over_requested());
    EXPECT_TRUE(g1_freed);
}

// G-2: air message 2: game_over(1). [DR-1.0.1 #345] The request (CP_345 D-4).
UTEST(frame, G_2_air_deadly)
{
    SANDBOX_CASE();
    ASSERT_TRUE(g_begin());
    g_world.dgroup.air_message = 2;
    EXPECT_TRUE(game_over_requested());
}

// G-3: our hull at 0: game_over(0). [DR-1.0.1 #345] The request (CP_345 D-4).
UTEST(frame, G_3_hull_0)
{
    SANDBOX_CASE();
    ASSERT_TRUE(g_begin());
    g_world.game.ship.hull = 0;
    EXPECT_TRUE(game_over_requested());
}

// G-4: our hull at -1. [DR-1.0.1 #345] The request (CP_345 D-4).
UTEST(frame, G_4_hull_negative)
{
    SANDBOX_CASE();
    ASSERT_TRUE(g_begin());
    g_world.game.ship.hull = -1;
    EXPECT_TRUE(game_over_requested());
}

// G-5: BD-2's hull -17 of -31: badly damaged (>> 1 is -16), then game_over(0). [DR-1.0.1 #232]
// The branch by its line "SHIP BADLY DAMAGED!" (CP_232 §4 FR). [DR-1.0.1 #345] The request, the
// line in the log (CP_345 D-4).
UTEST(frame, G_5_badly_negative)
{
    SANDBOX_CASE();
    ASSERT_TRUE(g_begin());
    g_world.game.ship.hull = -17;
    g_world.game.ship.hull_max = -31;
    EXPECT_TRUE(game_over_requested());
    EXPECT_TRUE(log_find("line: SHIP BADLY DAMAGED!") < log_n);
}

// G-6: BD-2's hull -16 of -31: not badly damaged, then game_over(0). [DR-1.0.1 #232] No "SHIP
// BADLY DAMAGED!" (CP_232 §4 FR). [DR-1.0.1 #345] The request, the line not in the log (CP_345
// D-4).
UTEST(frame, G_6_not_badly_negative)
{
    SANDBOX_CASE();
    ASSERT_TRUE(g_begin());
    g_world.game.ship.hull = -16;
    g_world.game.ship.hull_max = -31;
    EXPECT_TRUE(game_over_requested());
    EXPECT_EQ(N(log_n), N(log_find("line: SHIP BADLY DAMAGED!")));
}

#else

// ---------------------------------------------------- suite frame_exit: one process for each case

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

// The fatal rows' start: begin, empty shutdown slots. [maintenance #389]
static void exit_begin(void)
{
    begin();
    shutdown_init();
}

// X-1: an event pending without screen buttons.
UTEST(frame_exit, X_1_no_buttons)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.gui_event_pending = 1;
    g_screen_buttons = NULL;
    mark("X-1");
    wildspace_view_frame();
    fatal_returned();
}

// X-2: the ship at the sun with the sky lit (r 0).
UTEST(frame_exit, X_2_at_sun)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.sun_dist = 28000;
    g_world.dgroup.ship_obj.pos.sys_x = 0; // [DR-1.0.1 #162] at the sun
    mark("X-2");
    wildspace_view_frame();
    fatal_returned();
}

// X-3: in combat our shot of frame 2.
UTEST(frame_exit, X_3_shot_frame_2)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.shots[0].speed = 1;
    g_world.dgroup.shots[0].frame = 2;
    mark("X-3");
    wildspace_view_frame();
    fatal_returned();
}

// X-4: in combat the enemy's shot of frame -1.
UTEST(frame_exit, X_4_enemy_shot_frame)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.enemy_shots[0].speed = 1;
    g_world.dgroup.enemy_shots[0].frame = -1;
    mark("X-4");
    wildspace_view_frame();
    fatal_returned();
}

// X-5: air message 4.
UTEST(frame_exit, X_5_air_4)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.air_message = 4;
    mark("X-5");
    wildspace_view_frame();
    fatal_returned();
}

// X-6: PN-3's disengage without a panel button.
UTEST(frame_exit, X_6_no_panel)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.enemy_dist = 7001;
    g_panel_last_button = NULL;
    mark("X-6");
    wildspace_view_frame();
    fatal_returned();
}

// X-7: a planet count of 9, past g_planets.
UTEST(frame_exit, X_7_planets_9)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.planet_count = 9;
    mark("X-7");
    wildspace_view_frame();
    fatal_returned();
}

// [DR-1.0.1 #162] X-8 (CP_152 R-1, CP_162 D-8): FV-1's sun, its size choosing image 4, NULL.
UTEST(frame_exit, X_8_sun_image_null)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.ship_obj.pos.sys_x = 300;
    g_world.dgroup.ship_obj.pos.sys_y = -1000;
    g_sf3.sun_images[4] = NULL;
    mark("X-8");
    wildspace_view_frame();
    fatal_returned();
}

// [DR-1.0.1 #162] X-9: the sun's image 4 packed, 200 x 71, larger than the 14000-byte buffer.
static uint8_t packed_big[9 + 6 + 8 + 2000];

UTEST(frame_exit, X_9_packed_too_big)
{
    (void)utest_result;
    exit_begin();
    decomp_buffer_init();
    g_world.dgroup.ship_obj.pos.sys_x = 300;
    g_world.dgroup.ship_obj.pos.sys_y = -1000;
    g_sf3.sun_images[4] = packed_make(packed_big, sizeof packed_big, 200, 71, 0x34);
    mark("X-9");
    wildspace_view_frame();
    fatal_returned();
}

// [DR-1.0.1 #162] X-10: the sun's image 4 packed (2 x 2) with no g_unpack_buf.
static uint8_t packed_small[64];

UTEST(frame_exit, X_10_packed_no_buffer)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.ship_obj.pos.sys_x = 300;
    g_world.dgroup.ship_obj.pos.sys_y = -1000;
    g_sf3.sun_images[4] = packed_make(packed_small, sizeof packed_small, 2, 2, 0x34);
    mark("X-10");
    wildspace_view_frame();
    fatal_returned();
}

// [DR-1.0.1 #163] X-11: clearvw NULL (CP_163 C-11).
UTEST(frame_exit, X_11_clearvw_null)
{
    (void)utest_result;
    exit_begin();
    g_sf3.view_frame_images[4] = NULL;
    mark("X-11");
    view_frame_draw();
    fatal_returned();
}

// [DR-1.0.1 #163] X-12: view 100h with starvw ([3]) NULL.
UTEST(frame_exit, X_12_starvw_null)
{
    (void)utest_result;
    exit_begin();
    g_sf3.view_frame_images[3] = NULL;
    g_world.dgroup.ship_obj.view = 0x100;
    mark("X-12");
    view_frame_draw();
    fatal_returned();
}

// [DR-1.0.1 #163] X-13: status_panel_image NULL.
UTEST(frame_exit, X_13_panel_null)
{
    (void)utest_result;
    exit_begin();
    g_sf3.status_panel_image = NULL;
    mark("X-13");
    status_panel_draw(8, 0x1E);
    fatal_returned();
}

// [DR-1.0.1 #163] X-14: status_panel_image2 NULL with the second image due.
UTEST(frame_exit, X_14_panel2_null)
{
    (void)utest_result;
    exit_begin();
    g_sf3.status_panel_image2 = NULL;
    g_sf3.status_panel_redraw = 1;
    mark("X-14");
    status_panel_draw(8, 0x1E);
    fatal_returned();
}

// [DR-1.0.1 #163] X-15: docking at planet 8, past the 8.
UTEST(frame_exit, X_15_dock_planet_8)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.docking = 1;
    g_world.dgroup.dock_planet = 8;
    mark("X-15");
    status_panel_draw(8, 0x1E);
    fatal_returned();
}

// [DR-1.0.1 #167] X-16-X-20: view_shake's guards (CP_167 C-5).
UTEST(frame_exit, X_16_save_null)
{
    (void)utest_result;
    exit_begin();
    shake_buffers();
    g_save_buffer = NULL;
    mark("X-16");
    view_shake(2, 8, 7, 0xA7, 0x8E);
    fatal_returned();
}

UTEST(frame_exit, X_17_op_null)
{
    (void)utest_result;
    exit_begin();
    shake_buffers();
    g_sf3.save_op_buffer = NULL;
    mark("X-17");
    view_shake(2, 8, 7, 0xA7, 0x8E);
    fatal_returned();
}

UTEST(frame_exit, X_18_width_3)
{
    (void)utest_result;
    exit_begin();
    shake_buffers();
    mark("X-18");
    view_shake(2, 8, 7, 10, 0x8E);
    fatal_returned();
}

UTEST(frame_exit, X_19_height_3)
{
    (void)utest_result;
    exit_begin();
    shake_buffers();
    mark("X-19");
    view_shake(2, 8, 7, 0xA7, 9);
    fatal_returned();
}

UTEST(frame_exit, X_20_area_22001)
{
    (void)utest_result;
    exit_begin();
    shake_buffers();
    mark("X-20");
    view_shake(1, 0, 0, 448, 48);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_frame: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
