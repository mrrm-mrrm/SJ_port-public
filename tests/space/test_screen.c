// [DR-1.0.1 #146] [DR-1.0.1 #159] [DR-1.0.1 #161] [DR-1.0.1 #163] [DR-1.0.1 #191] [DR-1.0.1 #231]
// [DR-1.0.1 #233] [DR-1.0.1 #339]
// space.screen
// (TA-1.0.1.6 §4.3,
// §4.4, §4.5, §8;
// GD-1.0.1 RL-4, RL-10; coding plan CP_146 §4): game/space's SF3 entry sf3_main, game_run,
// game_loop, space_calendar_init and the wildspace screen's set-up and teardown (SJ_decomp
// src/sf3/CODE_04D4.c, CODE_04E5.c, CODE_0BC5.c, OVL17.c, OVL37.c; docs/game/sf3-travel.md "Flow",
// docs/game/sf3-encounters.md "The screen and a new game").
//
// Every case starts from the program image of every module the functions touch, with the hook
// ([maintenance #389] the anchor's handler alone) logging FRAME and acting there (it records state,
// sets quit_to_dos, arms an allocation failure, hides the mouse, queues a key). The "sandbox" cases
// make SJPORT_GAME_DIR the installation and skip without it; their expected images, palette and
// buttons are the sandbox's own files, read by the test. The cases run in virtual time with a fixed
// clock (one tick per loop pass), but SM-1 and SM-2, which run sf3_main whole: host has no mouse in
// virtual time, and their checks read the cursor, so they run first, in real time, and read
// brand_time around the call (virtual time is one-way for the process).
//
// Built a second time with SPACE_SCREEN_EXITS as test_space_screen_exits, whose screen_exit cases
// end the process on crafted installations in its scratch folder (no game file); CTest runs each
// through tests/app/expect_exit.cmake and matches its stderr. main refuses to run without SDL's
// dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #147] game_new (TA-1.0.1.6 §4.5, AD-3; GD-1.0.1 RL-8, RL-10; coding plan CP_147 §4):
// the GN cases run it on a crafted installation and current game in the scratch folder, GN-8 on
// the sandbox against P4.11's S1.GSF (SJ_DECOMP_DIR). game_new now runs inside every set-up, so
// its 14 stubs join the callers' logs, and their actions move to anchors past it (CP_147 D-6).
//
// [DR-1.0.1 #148] apply_start_mode is ported (TA-1.0.1.6 §4.4, §10; coding plan CP_148 D-8): the
// callers' logs now show its own stubs, view_frame_draw (the first on every mode's path: the start
// mode at the call is read there) and helm_idle (its last); game_loop's cases set a crafted panel,
// which apply_start_mode reads, and TRC-1 gains its row.
//
// [DR-1.0.1 #150] The clock and the air are ported (TA-1.0.1.6 §4.3, §4.6, §10; coding plan CP_150
// D-8): game_new's stubs are 11; GN-3 and GN-8 check the values clock_set_rate, game_clock_tick and
// air_replenish give, CI-1, CI-2 and SM-1 read air_daily_update's effect in place of its name, and
// TRC-1 gains the three rows game_new reaches.
//
// [DR-1.0.1 #151] The tick is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_151 D-5): the real
// wildspace_tick that the set-up installs leaves no stub name, so its cases read its effects. SI-6
// and SD-1 read the count and the event, GR-1 reads the first tick's state at the first frame, SM-1
// and SM-2 set the enemy destroyed at the set-up's ship_speed_update (a step then runs only the
// silent music, whatever number of ticks real time gives) and read the count, and TRC-1 gains its
// row; space.tick owns the step.
//
// [DR-1.0.1 #152] The frame is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_152 D-8): the real
// wildspace_view_frame leaves no name, so its first stub on every path, combat_arcs_update, is the
// anchor where its name was (the quit, log_find, the extras), and the logs show its stubs in its
// place (frame_names), view_draw_star's 100 a frame counted in stars_n. SM-1, SM-2 and GR-1 set
// spawn_chance 0 at the set-up's second ship_speed_update (no debris_spawn whatever the seed); GR-1
// reads its first-frame state at the anchor, past screen_update_begin. game_loop's cases (and
// GL-6) draw into a 320 x 200 buffer, give the ship a hull of 1 (else the frame ends in
// game_over(0)) and the sun's record a distance of 1000 at view_project_sun (no warning, no text).
// TRC-1 gains the frame's row and its draws.
//
// [DR-1.0.1 #153] Travel by days is ported (TA-1.0.1.6 §4.3, §4.6, §10; coding plan CP_153 D-7):
// the real travel_day_update leaves no name and is idle wherever encounter_day is the day, so the
// frame's names lose it, CI-1, CI-2, SM-1 and SM-2 read its effect (a forced day cleared), GL-4's
// skip runs the real travel_skip_to_destination on a crafted course and reads its effect, and TRC-1
// gains travel_day_update's row.
//
// [DR-1.0.1 #159] Positions, movement and the planets are ported (TA-1.0.1.6 §4.6, §10; coding
// plan CP_159 D-13): game_new's eight planet_orbit_advance, apply_start_mode's helm_idle and the
// frame's ship_collision_test leave no name, so game_new's stubs are 3 and its anchor is
// crew_census (after the stars' 300 draws: SM-1's seed is 300 draws past a time's low word), SM-1
// reads the tick count at apply_start_mode's view_frame_draw, GN-3 reads the planets game_new
// moves, GN-8 compares the planets' 608 bytes with S1.GSF's, and TRC-1 gains the four rows.
//
// [DR-1.0.1 #161] The crew and the ship are ported (TA-1.0.1.6 §4.6, §10; coding plan CP_161 §4,
// D-9): game_new and the set-up call no stub, so their logs are empty and the actions anchored
// there move to the first frame (SM-1, SM-2, GR-1) or before the call (SO-1, X-4, X-5). Every case
// that runs game_new has a current game whose DEFAULT.CRW holds 8 living sailors (crew_current;
// else the census's AD-8 fatals); SI-7, SI-8 and GN-6 run the real speed and maneuver rules on a
// DEFAULT.PTY's helmsman, GN-3 reads the census's crew_alive in the air, GN-8 compares the ship,
// the census's fields and the party with P4.11's S1 from s0_captain's party, X-7 fails the census's
// block, and TRC-1 gains the four functions' rows.
//
// [DR-1.0.1 #162] The view's projection is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_162 §4):
// combat_arcs_update, the stars, the sun and the planets leave no name, so the frame's first
// remaining stub, space_dust_draw, is the anchor (FRAME) and frame_names loses them and the
// planets' parameter. The first frame's spawn roll (the draw after game_new's 300, against
// game_new's spawn_chance 5) now comes before the anchor: SM-1, SM-2 and GR-1 expect debris_spawn
// first when it is below 5, and the seed at the anchor 301 draws on, 302 with the spawn's.
// game_loop's cases put the ship at sys (1000, 0) (the sun 1000 away: no warning, no text) in
// place of the hook's sun distance. TRC-1 gains the projection's rows.
//
// [DR-1.0.1 #163] The view's particles, view_frame_draw, speed_text and status_panel_draw are
// ported (TA-1.0.1.6 §4.6, §10; coding plan CP_163 D-5): none leaves a name, so the frame's first
// remaining stub out of combat, shot_impacts_update, is the anchor (FRAME), frame_names keeps the
// stubs that remain, and the steps leave no name to skip. The first frame's spawn shows as debris
// 0 in view at the anchor (game_new's debris_max 4), the seed there 301 draws on, 307 with the
// spawn's distance and its 5. apply_start_mode at mode 3 calls no stub now: SM-1 reads its run
// after the first frame from helm_idle's helm_frame (a sentinel set at the anchor); the tick after
// it no longer shows (CP_163 R-3). game_loop's cases (and GL-6) give crafted frame and panel
// images; GL-1 reads apply_start_mode's single run from its strip (absent at the first anchor,
// drawn at the second), GL-2's mode 1 the mode at load_game_dialog. TRC-1 gains the ten's rows.
//
// [DR-1.0.1 #164] shot_impacts_update is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_164 D-5):
// with no shot flying it calls nothing, so the anchor (FRAME) is its touch test, space_pos_within,
// of small arms 24, which a test update subscribed to CALENDAR_DAY flies at every frame's run
// before the impacts (anchor_update, by hook_on for every case that quits at FRAME), whatever
// game_new or a load left; nothing else out of combat reads the small arms, and the touch test's
// 0 changes nothing and draws nothing (SM-1's seeds stay). frame_names gives space_pos_within in
// the name's place, and TRC-1 gains shot_impacts_update's row.
//
// [DR-1.0.1 #191] load_game_dialog is the real dialog (TA-1.0.1.7 §4.6, §13; coding plan CP_191
// §4): GL-2 keeps start mode 0; GL-2b runs mode 1 on the sandbox (lib_init(3), the requester's
// FILEREQ.BTN; skipped without it), an observer of virtual time noting the mode at the requester's
// open and answering it a step later. [DR-1.0.1 #204] The answer is ESC; it arrives at the first
// pass that reaches a multiple of 20 (TA-1.0.1.1 §4.4, AD-19; coding plan CP_204 D-4).
//
// [DR-1.0.1 #229] The fight's step, drawers and panel and space_pos_within are ported (TA-1.0.1.8
// §4.4, §10 T-3.2; coding plan CP_229 §4 SC): none leaves a name. The anchor (FRAME) becomes the
// impacts' citadel line, "WEAPONS HAVE NO AFFECT ON THE CITADEL!": anchor_update puts our shot 0 at
// the enemy's in-cell x, y, speed 1, and the enemy's kind 6 at every CALENDAR_DAY run, and an
// event observer does the hook's FRAME duty at that line (the log entry, the quit count, the
// extra). The touch draws nothing (the seeds stay). frame_names drops the six names: in combat
// only combat_ai_update stays; GL-3's combat frame gets crafted combat icons and both hull_maxes
// (the panel's divisors) with the enemy's hull; TRC-1 gains space_pos_within's and the line's rows.
//
// [DR-1.0.1 #231] combat_ai_update and enemy_fire_weapons are ported (TA-1.0.1.8 §4.4, §10 T-3.4;
// coding plan CP_231 §4 SC): the AI leaves no name, so frame_names drops it, and GL-3's combat
// frame gets the AI's quiet state (one of ours and one of theirs alive and counted: no recount, no
// draw, no line).
//
// [DR-1.0.1 #233] board_enemy_ship and enemy_destroyed_update are ported (TA-1.0.1.8 §4.4, §4.8,
// §10 T-3.6; coding plan CP_233 §4 SC): frame_names drops the update's name, and GL-3, GL-3b and
// GL-4 board for real on a crafted current game (gl_board_game: the snapshot's files, DEFAULT.CRW
// and OPCREW.CRW of count 0), quitting at the exec's stub name (C8's).
//
// [DR-1.0.1 #339] The boarding ends in C11's exec to OTC (TA-1.0.1.11 §4.2; coding plan CP_339
// §4): gl_run_in runs game_loop in a landing (tests/deck/test_cleanup.c's run_landed), and GL-3,
// GL-3b and GL-4 read the landing's MODULE_OTC request where they quit at the stub's name; the
// loop's last tick no longer comes.
//
// [DR-1.0.1 #375] SS-1 (TA-1.0.1.12 §4.10, §10 T-3.3; coding plan CP_375 §4, R-3): the call
// hook's record, set by start, holds every call Mel reports. wildspace_screen_init plays the
// travel song with music on and only then; on the sandbox Mel started by lib_init(3) plays its
// ST2_GR1.XMI, read in place.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): only the hook's registrations and the include go; hook stays as
// the anchor's handler, which anchor_seen calls with FRAME. The paragraphs above that name the hook
// or a stub describe the file before #389.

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
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/world/world.h"
#include "host/host.h"

#include <setjmp.h>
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

enum { W = 320, H = 200, SCREEN = W * H };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the hook's log

// [DR-1.0.1 #229] LOG_NAME holds the anchor's line, 44 characters (CP_229 §4 SC).
enum { LOG_MAX = 256, LOG_NAME = 64 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;
static const char *quit_name;
static int quit_n, quit_seen;
// [DR-1.0.1 #152] [DR-1.0.1 #162] view_draw_star's count went with its stub (CP_162 §4).
static void (*extra)(const char *name);

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

// Appends name; a runaway loop ends at the log's end.
static void log_add(const char *name)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", name);
        log_n++;
    }
    if (log_n >= LOG_MAX) {
        g_sf3.quit_to_dos = 1;
    }
}

// [maintenance #389] The anchor's handler (anchor_seen calls it with FRAME): the name logged (and
// on stderr, which an exit case's STDERR_LACKS reads), quit_to_dos set at the quit_n-th call of
// quit_name, then the case's action.
static void hook(const char *name)
{
    log_add(name);
    fprintf(stderr, "hook: %s\n", name);
    if (quit_name != NULL && is(name, quit_name) && ++quit_seen == quit_n) {
        g_sf3.quit_to_dos = 1;
    }
    if (extra != NULL) {
        extra(name);
    }
}

// [DR-1.0.1 #152] [DR-1.0.1 #162] [DR-1.0.1 #163] The anchor: the real frame's first remaining
// stub on every path out of combat (CP_152 D-8, CP_162 §4, CP_163 D-5). [DR-1.0.1 #164] The
// impacts' touch test of anchor_update's small arms 24 (CP_164 D-5). [DR-1.0.1 #229] The impacts'
// citadel line of anchor_update's shot 0, seen by anchor_seen (CP_229 §4 SC).
static const char *const FRAME = "line: WEAPONS HAVE NO AFFECT ON THE CITADEL!";

// [DR-1.0.1 #164] The anchor's shot (CP_164 D-5): small arms 24 flying, set again at every
// CALENDAR_DAY run, which every frame makes before the impacts (TA-1.0.1.6 §4.6). [DR-1.0.1 #229]
// Our shot 0 at the enemy's in-cell x, y, speed 1, against the citadel (kind 6) (CP_229 §4 SC).
static void anchor_update(void)
{
    WorldDgroup *d = &g_world.dgroup;
    d->shots[0].pos.x = d->enemy_obj.pos.x;
    d->shots[0].pos.y = d->enemy_obj.pos.y;
    d->shots[0].speed = 1;
    d->enemy_obj.kind = 6;
}

// [DR-1.0.1 #229] The anchor's observer (CP_229 §4 SC): the citadel line does the hook's FRAME
// duty (the log entry, the quit count, the extra).
static void anchor_seen(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_TEXT_LINE && ev->text != NULL &&
        is(ev->text, "WEAPONS HAVE NO AFFECT ON THE CITADEL!")) {
        hook(FRAME);
    }
}

// The hook set with an empty log, quitting at the n-th call of quit (NULL: never), acting with fn.
// [DR-1.0.1 #164] Quitting at the anchor, anchor_update subscribed to CALENDAR_DAY (CP_164 D-5).
// [DR-1.0.1 #229] And anchor_seen to the domain events (CP_229 §4 SC).
static void hook_on(const char *quit, int n, void (*fn)(const char *name))
{
    events_subscribe(anchor_seen, NULL);
    if (quit != NULL && is(quit, FRAME)) {
        tick_calendar_subscribe(CALENDAR_DAY, anchor_update);
    }
    log_n = 0;
    quit_name = quit;
    quit_n = n;
    quit_seen = 0;
    extra = fn;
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

#ifndef SPACE_SCREEN_EXITS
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

// Every module the functions touch at its program image, the hook cleared; virtual time at 0 with
// the fixed clock unless real is asked (and the process is still in real time).
static bool start(bool virtual_time)
{
    if (!host_init(true)) {
        return false;
    }
    if (virtual_time) {
        host_use_virtual_time(&clock_1993, NULL, NULL);
    }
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
    // [DR-1.0.1 #147] files_reset keeps the places: no current game unless a case sets one.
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
    log_n = 0;
    quit_name = NULL;
    extra = NULL;
    // [DR-1.0.1 #375] No case inherits a started Mel (CP_375 D-2, R-1); the record cleared and the
    // hook set.
    audio_reset();
    rec_start();
    return true;
}

// ------------------------------------------------------------- crafted installations (GN, X)

// [DR-1.0.1 #147] Hoisted out of the exits build for the GN cases: the folders, the writers and
// the set-up (CP_147 S4).
typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char current[PATH_LEN];
} Fixture;

static Fixture fx;

static bool put_in(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

static bool put(const char *rel, const void *data, size_t n)
{
    return put_in(fx.game, rel, data, n);
}

// SHIPS.SHI: record 0 zero, record 1 *one, both by world_ship_write.
static bool ships_file(const SHIP *one)
{
    static const SHIP zero = {0};
    static uint8_t b[2 * SHIP_SIZE];
    world_ship_write(&zero, b);
    world_ship_write(one, b + SHIP_SIZE);
    return put("SHIPS.SHI", b, sizeof b);
}

// OFFSET.DAT (64 bytes) and YOFFSET.DAT (32), zero: records 0 and 1, which ship_load(-1) reads.
static bool offsets_files(void)
{
    static const uint8_t zero[64] = {0};
    return put("OFFSET.DAT", zero, 64) && put("YOFFSET.DAT", zero, 32);
}

// A case's installation, rebuilt from nothing (SCRATCH/<leaf>/game; current/ named, not made).
static bool exit_setup(const char *leaf)
{
    if (!start(true)) {
        return false;
    }
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    snprintf(fx.game, sizeof fx.game, "%s/game", fx.root);
    snprintf(fx.current, sizeof fx.current, "%s/current", fx.root);
    return host_remove_tree(fx.root) && host_make_dirs(fx.game);
}

// [DR-1.0.1 #161] DEFAULT.CRW of 8 living fighters at level 1 (hp 11-18) in dir: someone alive for
// the census, which every game_new runs (CP_161 §4, D-9).
static bool crew_file(const char *dir)
{
    static uint8_t b[2 + 8 * CHARACTER_SIZE];
    memset(b, 0, sizeof b);
    b[0] = 8;
    for (int i = 0; i < 8; i++) {
        CHARACTER c;
        memset(&c, 0, sizeof c);
        c.class_bits = 4;
        c.level = 1;
        c.hp = (int16_t)(11 + i);
        c.hp_max = c.hp;
        c.abilities[3] = 10;
        world_character_write(&c, b + 2 + (size_t)i * CHARACTER_SIZE);
    }
    return put_in(dir, "DEFAULT.CRW", b, sizeof b);
}

// [DR-1.0.1 #161] The current game's folder crew_current made.
static char crew_dir[PATH_LEN];

// [DR-1.0.1 #161] SCRATCH/<leaf>/current made afresh with crew_file's DEFAULT.CRW and no party
// file (the party stays cleared), the current game.
static bool crew_current(const char *leaf)
{
    snprintf(crew_dir, sizeof crew_dir, "%s/%s/current", SCRATCH, leaf);
    if (!host_remove_tree(crew_dir) || !host_make_dirs(crew_dir) || !crew_file(crew_dir)) {
        return false;
    }
    FilesPlaces places = {NULL, crew_dir};
    files_set_places(&places);
    return true;
}

#ifdef SPACE_SCREEN_EXITS

// ------------------------------------------------------------------- crafted installations (X)

// A file being built.
static uint8_t fb[4096];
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

// A type-1 control with a text label (test_menu.c's layout: the GADGET with flags 0Bh, the 36-byte
// record, the label).
static void b_button(uint16_t id, uint16_t x, const char *label)
{
    b16(id);
    b16(1);
    b16(x);
    b16(2);
    b16(25);
    b16(20);
    b16(1);
    b16(0x0B);
    b16(5);
    b32(0);
    b32(0);
    for (int i = 0; i < 4; i++) {
        b16(id);
    }
    b16('D');
    b16(99);
    b32(0);
    b16(0x21);
    b16(0);
    b16(0x10);
    b16(0);
    b16(1);
    b16(0);
    b16(0);
    b16(0);
    b32(0);
    size_t n = strlen(label);
    b16((uint16_t)n);
    for (size_t i = 0; i < n; i++) {
        b8((uint8_t)label[i]);
    }
}

// A type-2 control (test_menu.c's): its GADGET, then the 12-byte slider record.
static void b_slider(uint16_t id)
{
    b16(id);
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

// STANDARD.BTN of count controls, the slider_at-th (1-based; 0: none) a slider; count 0 is empty.
static bool standard_file(int count, int slider_at)
{
    fb_n = 0;
    for (int i = 1; i <= count; i++) {
        if (i == slider_at) {
            b_slider((uint16_t)i);
        } else {
            b_button((uint16_t)i, (uint16_t)(150 + 28 * i), "^B");
        }
    }
    return put("STANDARD.BTN", fb, fb_n);
}

// A 320 x 200 PCX (test_menu.c's): every pixel a literal below C0h, its palette all 20.
static bool pcx_file(const char *name)
{
    enum { PCX_HEADER = 0x80, PAL = 768 };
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
    for (int i = 0; i < SCREEN; i++) {
        b[PCX_HEADER + i] = (uint8_t)(0x40 + (i & 0x3F));
    }
    memset(b + PCX_HEADER + SCREEN, 20 << 2, PAL);
    return put(name, b, sizeof b);
}

// ------------------------------------------------------------------------ exit paths (CTest)

// Each case ends the process in its call: CTest checks the exit code 1 and the stderr
// (tests/CMakeLists.txt). 99 means the exit did not come; 98 a broken fixture.

static void sysmenu_case(const char *leaf, int count, int slider_at)
{
    if (!exit_setup(leaf) || !standard_file(count, slider_at) ||
        !content_set_installation(fx.game)) {
        exit(98);
    }
    sysmenu_load();
}

// X-1: STANDARD.BTN of four buttons: no fifth.
UTEST(screen_exit, X_1_four_buttons)
{
    (void)utest_result;
    sysmenu_case("x1", 4, 0);
    exit(99);
}

// X-2: five controls, the third a slider.
UTEST(screen_exit, X_2_slider_third)
{
    (void)utest_result;
    sysmenu_case("x2", 5, 3);
    exit(99);
}

// X-3: an empty STANDARD.BTN: one bare GADGET.
UTEST(screen_exit, X_3_empty)
{
    (void)utest_result;
    sysmenu_case("x3", 0, 0);
    exit(99);
}

// [DR-1.0.1 #161] The set-up's allocations up to and with the census's block, the last before
// g_save_buffer's (CP_161 §4): game_new calls no stub now, so the failure is armed before the call
// by its count.
enum { SET_UP_ALLOCS = 2 };

// The set-up up to its save buffers on a synthetic SF.PCX and a zero SHIPS.SHI, OFFSET.DAT and
// YOFFSET.DAT (game_new's), [DR-1.0.1 #161] with crew_current's DEFAULT.CRW, the n-th allocation
// from the call failing.
static void buffer_case(const char *leaf, int n)
{
    static const SHIP zero = {0};
    if (!exit_setup(leaf) || !pcx_file("SF.PCX") || !ships_file(&zero) || !offsets_files() ||
        !content_set_installation(fx.game) || !crew_current(leaf)) {
        exit(98);
    }
    video_init(3);
    hook_on(NULL, 0, NULL);
    mem_test_fail_alloc(n);
    wildspace_screen_init();
}

// X-4: g_save_buffer's allocation fails.
UTEST(screen_exit, X_4_save_sf)
{
    (void)utest_result;
    buffer_case("x4", SET_UP_ALLOCS + 1);
    exit(99);
}

// X-5: g_sf3.save_op_buffer's allocation fails.
UTEST(screen_exit, X_5_save_op)
{
    (void)utest_result;
    buffer_case("x5", SET_UP_ALLOCS + 2);
    exit(99);
}

// [DR-1.0.1 #161] X-7: the census's items block fails: its error_exit(30h) (CP_161 §4).
UTEST(screen_exit, X_7_census_block)
{
    (void)utest_result;
    buffer_case("x7", SET_UP_ALLOCS);
    exit(99);
}

// X-6: sysmenu_free without a panel.
UTEST(screen_exit, X_6_no_panel)
{
    (void)utest_result;
    if (!start(true)) {
        exit(98);
    }
    gui_reset();
    sysmenu_free();
    exit(99);
}

#else

// ------------------------------------------------------------------------------------ helpers

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// The sandbox's ART\<name> (host's block, freed with host_free), its size in *n; NULL when absent.
static uint8_t *art(const char *name, size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/%s", game_dir(), name);
    return host_load_file(path, n);
}

// The sandbox as installation; [DR-1.0.1 #161] crew_current's current game (CP_161 §4).
static bool sandbox(bool virtual_time)
{
    return start(virtual_time) && content_set_installation(game_dir()) && crew_current("sandbox");
}

// The sandbox in virtual time with lib_init(3)'s engine and an empty registry.
static bool sandbox_lib(void)
{
    if (!sandbox(true)) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    return true;
}

// [DR-1.0.1 #164] FRAME, the anchor, is defined with hook_on (CP_164 D-5).

// The log, less skip's entries (NULL: none), equal to want's n names; the log on stderr if not.
static bool log_is(const char *skip, const char *const *want, size_t n)
{
    size_t k = 0;
    bool ok = true;
    for (size_t i = 0; i < log_n; i++) {
        if (skip != NULL && is(log_names[i], skip)) {
            continue;
        }
        if (k >= n || !is(log_names[i], want[k])) {
            ok = false;
            break;
        }
        k++;
    }
    if (ok && k != n) {
        ok = false;
    }
    if (!ok) {
        fprintf(stderr, "the log (%zu entries):\n", log_n);
        for (size_t i = 0; i < log_n; i++) {
            fprintf(stderr, "  %zu %s\n", i, log_names[i]);
        }
    }
    return ok;
}

// [DR-1.0.1 #161] As log_is, less the steps' debris_drift_update and space_dust_update before the
// first frame, of which real time gives any number now that the enemy is destroyed only there
// (CP_161 §4, R-2). [DR-1.0.1 #163] The steps leave no name now: log_is itself (CP_163 D-5).
static bool log_is_after_steps(const char *const *want, size_t n) { return log_is(NULL, want, n); }

// [DR-1.0.1 #163] log_find went with its last readers, the spawn's and the redraw's names
// (CP_163 D-5).

// [DR-1.0.1 #161] TRC-1 alone counts now (CP_161 §4). [DR-1.0.1 #163] Not even it: the spawn shows
// as debris 0 in view (CP_163 D-5).

// [DR-1.0.1 #147] [DR-1.0.1 #161] nth, the n-th call of a stub, went with the set-up's stubs
// (CP_161 §4).

// [DR-1.0.1 #147] [DR-1.0.1 #150] [DR-1.0.1 #159] [DR-1.0.1 #161] game_new's stubs, which every
// set-up's log started with, are gone with the crew's (CP_161 §4, D-9): game_new and the set-up
// log nothing.

// [DR-1.0.1 #152] Appends the real frame's stubs with nothing in view to out at *k (CP_152 D-8):
// in combat the two reloads, the dust, with the enemy destroyed its update, in combat (the enemy
// not destroyed) the small arms, the collisions and impacts, then the status panel or in combat the
// combat panel and its AI. [DR-1.0.1 #153] The real travel_day_update leaves no name, so the
// calendar's parameter goes (CP_153 D-7). [DR-1.0.1 #162] Nor do combat_arcs_update, the sun and
// the planets, so the planets' parameter goes (CP_162 §4). [DR-1.0.1 #163] Nor do the dust, the
// bounce and the status panel (CP_163 D-5).
// [DR-1.0.1 #229] Nor do the reloads, the small arms, the debris' test, the touch test and the
// combat panel: the anchor's line in the touch's place (CP_229 §4 SC). [DR-1.0.1 #233] Nor does
// enemy_destroyed_update (CP_233 §4 SC).
static void frame_names(const char **out, size_t cap, size_t *k, bool destroyed, bool combat)
{
    const char *names[40];
    size_t n = 0;
    (void)destroyed; // [DR-1.0.1 #233]
    // [DR-1.0.1 #159] ship_collision_test is ported (CP_159 D-13). [DR-1.0.1 #164] The impacts'
    // touch test of the anchor's shot (CP_164 D-5); [DR-1.0.1 #229] its line (CP_229 §4 SC).
    names[n++] = FRAME;
    // [DR-1.0.1 #231] The AI leaves no name in combat (CP_231 §4 SC).
    (void)combat;
    for (size_t i = 0; i < n && *k < cap; i++) {
        out[(*k)++] = names[i];
    }
}

// [DR-1.0.1 #152] Appends the n names of more to out at *k.
static void names_add(const char **out, size_t cap, size_t *k, const char *const *more, size_t n)
{
    for (size_t i = 0; i < n && *k < cap; i++) {
        out[(*k)++] = more[i];
    }
}

// CAPLOG.TMP in the hand-off store, as the captain's log leaves it.
static bool caplog_write(void)
{
    FILEOBJ *f = file_open("caplog.tmp", "w");
    if (f == NULL) {
        return false;
    }
    bool ok = file_write(f, "LOG", 3) == 3;
    file_close(f);
    return ok && files_access("caplog.tmp", 0) == 0;
}

static bool caplog_absent(void) { return files_access("caplog.tmp", 0) != 0; }

// The pattern P.
static uint8_t pat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

// A 320 x 200 buffer filled with P, current.
static DRAWBUF *buffer_p(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *b = drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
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

// The last travel button's rectangle (NSPACE.BTN id 19h: SJ_decomp tools/fmt/btn.py -v).
enum { B19_X = 259, B19_Y = 120, B19_W = 20, B19_H = 16 };

// --------------------------------------------------------------------- CI: the subscriptions

// [DR-1.0.1 #171] The time of the last tick logged (GL-7).
static uint64_t tick_last_ns;

static void tick_log(void)
{
    log_add("tick");
    tick_last_ns = host_time_ns(); // [DR-1.0.1 #171]
}

// [DR-1.0.1 #150] CALENDAR_MINUTE's run as air_daily_update's effect: from the air's date (0, 0) to
// day 2, the air 50 less 2 and the date stored, no stub (CP_150 D-8).
static void ci_minute(int *utest_result)
{
    g_world.dgroup.day = 2;
    g_world.game.ship.air = 50;
    log_n = 0;
    tick_calendar_run(CALENDAR_MINUTE);
    EXPECT_EQ(N(48), N(g_world.game.ship.air));
    EXPECT_EQ(N(2), N(g_world.game.air_day));
    EXPECT_EQ(N(0), N(log_n));
}

// [DR-1.0.1 #153] CALENDAR_DAY's run as travel_day_update's effect: a forced day on the day it was
// last updated (encounter_day the day) cleared, no stub, no draw (CP_153 D-7).
static void ci_day(int *utest_result)
{
    g_world.game.encounter_day = g_world.dgroup.day;
    g_world.dgroup.day_update_forced = 1;
    const uint32_t seed = g_rand.seed;
    log_n = 0;
    tick_calendar_run(CALENDAR_DAY);
    EXPECT_EQ(N(0), N(g_world.dgroup.day_update_forced));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(seed), N(g_rand.seed));
}

// CI-1: one subscriber a list, each run calling exactly its update.
UTEST(screen, CI_1_subscriptions)
{
    ASSERT_TRUE(start(false));
    hook_on(NULL, 0, NULL);
    space_calendar_init();
    ci_minute(utest_result);
    ci_day(utest_result);
}

// CI-2: twice: an update already in its list adds nothing ([DR-1.0.1 #150] [DR-1.0.1 #153] for
// either update a second call would find the stored date; tick.calendar's CAL-2 owns the repeat
// rule).
UTEST(screen, CI_2_twice)
{
    ASSERT_TRUE(start(false));
    hook_on(NULL, 0, NULL);
    space_calendar_init();
    space_calendar_init();
    ci_minute(utest_result);
    ci_day(utest_result);
}

// ------------------------------------------------- SM: sf3_main whole, in real time (first)

typedef struct SmSeen {
    bool frame_seen;
    int16_t mouse_x, mouse_y;
    uint32_t seed;
    int32_t time_at_frame;
    DrawTestCursor cursor;
    uint16_t unpack_size;
    const uint8_t *cursor_image;
    bool cursor_is_file;
    size_t live_at_frame;
    int16_t mode_at_frame;
    uint32_t count_at_frame;
    // [DR-1.0.1 #153] day_update_forced after the probe's CALENDAR_DAY run (CP_153 D-7).
    uint8_t forced_after;
    // [DR-1.0.1 #163] Debris 0 in view at the anchor: the first frame spawned (CP_163 D-5).
    bool spawned;
} SmSeen;

static SmSeen sm;

// [DR-1.0.1 #161] At the first frame, game_new and the set-up calling no stub now (CP_161 §4, R-2):
// the state sf3_main set, CALENDAR_DAY run ([DR-1.0.1 #150] the minute's update leaves no name,
// CP_150 D-8), the enemy destroyed, so that a later step runs only the silent music ([DR-1.0.1
// #151] CP_151 D-5), and no spawn ([DR-1.0.1 #152] no debris_spawn whatever the seed, CP_152 D-8),
// the live blocks and the tick count; the start mode at apply_start_mode ([DR-1.0.1 #148] its
// view_frame_draw, CP_148 D-8) and at the frame; the count at apply_start_mode's view_frame_draw
// ([DR-1.0.1 #159] its last stub now). [DR-1.0.1 #153] The real travel_day_update leaves no name:
// the run sets day_update_forced 1 before it and reads it after (0: the subscription came first;
// CP_153 D-7). [DR-1.0.1 #163] The anchor is past the spawn, which shows as debris 0 in view; the
// helm's frame a sentinel there, which apply_start_mode's helm_idle replaces (CP_163 D-5).
static void sm_extra(const char *name)
{
    if (is(name, FRAME) && !sm.frame_seen) {
        sm.frame_seen = true;
        sm.mode_at_frame = g_sf3.start_mode;
        sm.live_at_frame = mem_test_live();
        sm.count_at_frame = g_world.dgroup.wild_tick_count;
        sm.mouse_x = g_mouse_x;
        sm.mouse_y = g_mouse_y;
        sm.seed = g_rand.seed;
        sm.time_at_frame = brand_time(NULL);
        draw_test_cursor(&sm.cursor);
        sm.unpack_size = g_unpack_buf_size;
        sm.cursor_image = g_sf3.mouse_cursor_image;
        size_t n = 0;
        uint8_t *mou2 = art("MOU2.MSH", &n);
        sm.cursor_is_file =
            mou2 != NULL && sm.cursor_image != NULL && memcmp(sm.cursor_image, mou2, n) == 0;
        host_free(mou2);
        g_world.dgroup.day_update_forced = 1;
        tick_calendar_run(CALENDAR_DAY);
        sm.forced_after = g_world.dgroup.day_update_forced;
        g_world.dgroup.enemy_destroyed = 1;
        g_world.dgroup.spawn_chance = 0;
        sm.spawned = g_world.dgroup.debris[0].view != 0;
        g_world.game.helm_frame = 0xFFFFFFFFu;
    }
}

// sf3_main(mode) on the sandbox in real time, quitting at the first frame: the time before it in
// *t0.
static bool sm_run(int16_t mode, int32_t *t0)
{
    if (!sandbox(false)) {
        return false;
    }
    memset(&sm, 0, sizeof sm);
    sm.forced_after = 0xFF;
    sm.mode_at_frame = -1;
    hook_on(FRAME, 1, sm_extra);
    *t0 = brand_time(NULL);
    sf3_main(mode);
    return true;
}

static uint32_t ref_after(uint16_t seed, int n);

// [DR-1.0.1 #159] game_new's draws: the 100 stars' three each (CP_159 D-13), [DR-1.0.1 #161] the
// only draws before the first frame (the set-up's ship_speed_update reads the sandbox ship's helm,
// a step draws nothing: CP_161 §4).
enum { SM_DRAWS = 300 };

// [DR-1.0.1 #162] The first frame's spawn roll on the stream s: the draw after s, by 100, below
// game_new's spawn_chance 5 (CP_162 §4).
static bool spawn_roll(uint32_t s)
{
    s = s * 0x015A4E35u + 1u;
    return (int32_t)((s >> 16) & 0x7FFFu) * 100 / 0x8000 < 5;
}

// Whether the seed is the stream SM_DRAWS draws past the low word of a time from t0 to t1, then
// [DR-1.0.1 #162] the frame's spawn roll and, when it spawned (the log's debris_spawn), its spread
// (CP_162 §4); [DR-1.0.1 #163] and the spawn's own 5 (debris 0 in view: CP_163 D-5).
static bool seed_from(uint32_t seed, int32_t t0, int32_t t1, bool spawned)
{
    for (int32_t t = t0; t <= t1; t++) {
        bool spawn = spawn_roll(ref_after((uint16_t)t, SM_DRAWS));
        if (spawn == spawned && seed == ref_after((uint16_t)t, SM_DRAWS + (spawn ? 7 : 1))) {
            return true;
        }
    }
    fprintf(stderr, "seed %u is no stream of %ld..%ld\n", (unsigned)seed, (long)t0, (long)t1);
    return false;
}

// [DR-1.0.1 #147] [DR-1.0.1 #148] [DR-1.0.1 #150] [DR-1.0.1 #152] [DR-1.0.1 #161] sf3_main's stubs
// to the first frame (CP_147 §4 SM-1, SM-2; CP_150 D-8): [DR-1.0.1 #161] none from game_new and the
// set-up (CP_161 §4), and the steps' before the frame skipped (log_is_after_steps); then the
// frame's, with the calendar, game_new's 8 planets and the enemy destroyed (CP_152 D-8); then
// apply_start_mode's, its record absent (no save folder) (CP_148 D-8). [DR-1.0.1 #153] The run's
// travel_day_update leaves no name (CP_153 D-7). [DR-1.0.1 #159] Nor do game_new's
// planet_orbit_advance and apply_start_mode's helm_idle (CP_159 D-13). [DR-1.0.1 #163] Nor do
// the spawn and apply_start_mode's view_frame_draw; the enemy destroyed at the anchor, past the
// frame's test of it: the frame's names alone (CP_163 D-5).
static size_t sm_want(const char **out, size_t cap)
{
    size_t k = 0;
    frame_names(out, cap, &k, false, false);
    return k;
}

// SM-1: sf3_main(3): the order of the stubs, the start-up's state ([DR-1.0.1 #161] read at the
// first frame), the start mode applied once after the first frame, the cursor freed at the end.
UTEST(screen, SM_1_entry)
{
    SANDBOX_CASE();
    int32_t t0 = 0;
    ASSERT_TRUE(sm_run(3, &t0));
    const char *want[64];
    size_t wanted = sm_want(want, COUNT(want));
    EXPECT_TRUE(log_is_after_steps(want, wanted));
    // [DR-1.0.1 #151] A tick before the first frame, read as the count (CP_151 D-5).
    ASSERT_TRUE(sm.frame_seen);
    bool spawned = sm.spawned;
    EXPECT_GE(N(sm.count_at_frame), N(1));
    // [DR-1.0.1 #163] apply_start_mode after the first frame: its helm_idle took the frame count
    // over the anchor's sentinel (CP_163 D-5; the tick after it no longer shows: R-3).
    EXPECT_EQ(N(g_world.dgroup.frame_count), N(g_world.game.helm_frame));
    // [DR-1.0.1 #153] The subscription before the frame: the forced day cleared (CP_153 D-7).
    EXPECT_EQ(N(0), N(sm.forced_after));
    EXPECT_EQ(N(150), N(sm.mouse_x));
    EXPECT_EQ(N(100), N(sm.mouse_y));
    EXPECT_TRUE(seed_from(sm.seed, t0, sm.time_at_frame, spawned));
    size_t n = 0;
    uint8_t *mou2 = art("MOU2.MSH", &n);
    ASSERT_TRUE(mou2 != NULL);
    ASSERT_TRUE(n > 9);
    ASSERT_TRUE(sm.cursor_image != NULL);
    EXPECT_EQ(N(mou2[4] | mou2[5] << 8), N(sm.cursor.width));
    EXPECT_EQ(N(mou2[6] | mou2[7] << 8), N(sm.cursor.height));
    EXPECT_TRUE(sm.cursor.bits == sm.cursor_image + 9);
    EXPECT_TRUE(sm.cursor_is_file);
    host_free(mou2);
    EXPECT_EQ(N(14000), N(sm.unpack_size));
    // The start mode, then the cursor freed.
    EXPECT_EQ(N(3), N(sm.mode_at_frame));
    EXPECT_EQ(N(0), N(g_sf3.start_mode));
    EXPECT_EQ(N(sm.live_at_frame - 1), N(mem_test_live()));
}

// SM-2: sf3_main(0): no apply_start_mode ([DR-1.0.1 #148] neither of its stubs).
UTEST(screen, SM_2_mode_0)
{
    SANDBOX_CASE();
    int32_t t0 = 0;
    ASSERT_TRUE(sm_run(0, &t0));
    // [DR-1.0.1 #151] [DR-1.0.1 #152] [DR-1.0.1 #161] The frame's (CP_152 D-8), the steps' before
    // it skipped (CP_161 §4).
    const char *want[64];
    size_t n = sm_want(want, COUNT(want));
    EXPECT_TRUE(log_is_after_steps(want, n));
    // [DR-1.0.1 #162] [DR-1.0.1 #163] The spawn as the seed's roll gives it (CP_162 §4, CP_163
    // D-5).
    EXPECT_TRUE(seed_from(sm.seed, t0, sm.time_at_frame, sm.spawned));
    // [DR-1.0.1 #153] CP_153 D-7.
    ASSERT_TRUE(sm.frame_seen);
    EXPECT_EQ(N(0), N(sm.forced_after));
    EXPECT_GE(N(sm.count_at_frame), N(1));
    EXPECT_EQ(N(0), N(sm.mode_at_frame));
    // [DR-1.0.1 #163] No apply_start_mode: the anchor's sentinel kept (CP_163 D-5).
    EXPECT_EQ(N(0xFFFFFFFFu), N(g_world.game.helm_frame));
    EXPECT_EQ(N(0), N(g_sf3.start_mode));
}

// ------------------------------------------------------------------- virtual time from here on

// --------------------------------------------------------------------------- GR: game_run

typedef struct GrSeen {
    bool frame_seen, screen_same;
    bool spawned; // [DR-1.0.1 #163] debris 0 in view at the anchor
    int16_t hide_at_frame;
    uint32_t count_at_frame;
} GrSeen;

static GrSeen gr;

// At the first frame ([DR-1.0.1 #151] the real tick leaves no name; nothing between it and the
// frame changes either, CP_151 D-5) the hide count, button 19h's rectangle of the screen against
// the target there and the tick count; [DR-1.0.1 #152] [DR-1.0.1 #161] no spawn from there (CP_152
// D-8; at the frame now, game_new and the set-up calling no stub: CP_161 §4).
static void gr_extra(const char *name)
{
    if (is(name, FRAME) && !gr.frame_seen) {
        gr.frame_seen = true;
        g_world.dgroup.spawn_chance = 0;
        gr.spawned = g_world.dgroup.debris[0].view != 0; // [DR-1.0.1 #163]
        gr.hide_at_frame = g_mouse_hide_count;
        gr.count_at_frame = g_world.dgroup.wild_tick_count;
        gr.screen_same = true;
        for (int y = B19_Y; y < B19_Y + B19_H; y++) {
            for (int x = B19_X; x < B19_X + B19_W; x++) {
                uint8_t t = g_sf3.wild_drawbuf->bits[y * W + x];
                gr.screen_same = gr.screen_same && g_screen[y * W + x] == t;
            }
        }
    }
}

// GR-1: game_run: the screen set up, the mouse shown once ([DR-1.0.1 #161] the hide count 2
// before, 1 at the frame), the buttons presented before the loop.
UTEST(screen, GR_1_game_run)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 2;
    g_mouse_x = 10;
    g_mouse_y = 190;
    memset(&gr, 0, sizeof gr);
    // [DR-1.0.1 #162] The stream before game_new's 300 draws and the frame's spawn roll (CP_162
    // §4).
    uint32_t start = g_rand.seed;
    hook_on(FRAME, 1, gr_extra);
    game_run();
    ASSERT_TRUE(gr.frame_seen);
    EXPECT_GE(N(gr.count_at_frame), N(1));
    EXPECT_EQ(N(1), N(gr.hide_at_frame));
    EXPECT_TRUE(gr.screen_same);
    // [DR-1.0.1 #150] [DR-1.0.1 #152] [DR-1.0.1 #161] The frame's alone, without the calendar
    // (game_run alone), with game_new's 8 planets (CP_150 D-8, CP_152 D-8; game_new and the set-up
    // log nothing: CP_161 §4).
    const char *want[48];
    size_t n = 0;
    uint32_t s300 = start;
    for (int i = 0; i < SM_DRAWS; i++) {
        s300 = s300 * 0x015A4E35u + 1u;
    }
    // [DR-1.0.1 #163] The spawn by debris 0 in view at the anchor (CP_163 D-5).
    EXPECT_EQ(N(spawn_roll(s300) ? 1 : 0), N(gr.spawned ? 1 : 0));
    frame_names(want, COUNT(want), &n, false, false);
    // [DR-1.0.1 #151] No step's stub (CP_151 D-5).
    EXPECT_TRUE(log_is(NULL, want, n));
}

// ---------------------------------------------------------------------------- GL: game_loop

// [DR-1.0.1 #163] The mode at load_game_dialog; the frame's target, and at each anchor whether
// apply_start_mode's strip (clearvw's pixel at (2Ch, 0)) is drawn there (CP_163 D-5).
// [DR-1.0.1 #191] The mode at the real requester's open (CP_191 §4).
static int16_t gl_mode_at_dialog;
static DRAWBUF *gl_buf;
static bool gl_strip[2];
static int gl_anchors;

// [DR-1.0.1 #191] GL-2b's observer of virtual time (CP_191 D-8): at its first sight of
// kbd_set_passthrough(-1) == 7, the requester's open, the start mode. [DR-1.0.1 #204] A step
// (100 ms) later ESC's make and break (CP_191 §4's plan); it arrives at the first pass that reaches
// a multiple of 20 (TA-1.0.1.1 §4.4, AD-19).
static bool gl_req_opened, gl_req_esc;
// [DR-1.0.1 #339] Whether game_loop ended in gl_run_in's landing (CP_339 §4).
static bool gl_landed;
static uint64_t gl_req_at;
static uint8_t gl_save_block[24000];

static void gl_time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!gl_req_opened && kbd_set_passthrough(-1) == 7) {
        gl_req_opened = true;
        gl_req_at = now;
        gl_mode_at_dialog = g_sf3.start_mode;
    }
    if (gl_req_opened && !gl_req_esc && now >= gl_req_at + 100000000ULL) {
        // [DR-1.0.1 #204] ESC (scan 01h), as space.start's time_seen.
        HostInput make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
        HostInput brk = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
        gl_req_esc = host_push_input(&make) && host_push_input(&brk);
    }
}

enum { GL_C_STRIP = 0x2B, GL_C_PANEL = 0x2C, GL_CLEARVW_X = 0x2C, GL_RAW = 9 + 6 };
static uint8_t gl_strip_img[5][GL_RAW], gl_panel_img[2][GL_RAW];

// [DR-1.0.1 #163] The identity font (gui.controls) for every font, which the panel's lines need:
// a glyph's rows are its character's code.
static FONT *gl_font;

static FONT *gl_font_make(void)
{
    enum { HEIGHT = 6, ADVANCE = 5 };
    uint8_t *b = calloc(98 + (size_t)96 * HEIGHT, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = HEIGHT;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = ADVANCE - 1;
        for (int r = 0; r < HEIGHT; r++) {
            b[98 + (size_t)i * HEIGHT + (size_t)r] =
                (uint8_t)(r < HEIGHT / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

// [DR-1.0.1 #163] The crafted strip (2 x 1 to 6 x 1 in 27h-2Bh) and panel (3 x 1 in 2Ch, 2Dh), the
// identity font.
static void gl_images_set(void)
{
    if (gl_font == NULL) {
        gl_font = gl_font_make();
    }
    g_font = gl_font;
    g_font_tiny = gl_font;
    g_font_normal = gl_font;
    g_font_large = gl_font;
    for (int i = 0; i < 7; i++) {
        uint8_t *img = i < 5 ? gl_strip_img[i] : gl_panel_img[i - 5];
        int w = i < 5 ? 2 + i : 3;
        memset(img, 0, GL_RAW);
        img[4] = (uint8_t)w;
        img[6] = 1;
        memset(img + 9, i < 5 ? 0x27 + i : GL_C_PANEL + (i - 5), (size_t)w);
        if (i < 5) {
            g_sf3.view_frame_images[i] = img;
        }
    }
    g_sf3.status_panel_image = gl_panel_img[0];
    g_sf3.status_panel_image2 = gl_panel_img[1];
}

// [DR-1.0.1 #229] GL-3's combat frame (CP_229 §4 SC): the 23 combat icons, raw 1 x 1 (ready
// 60h-64h, loading 65h, broken 66h, the enemy's 70h-77h, ours 78h-7Fh), and both hull_maxes 1,
// the panel's divisors, the enemy's hull 1 as ours (neither badly damaged: hull_max SAR 1 is 0).
static uint8_t gl_icons[23][10];

static void gl_combat_set(void)
{
    for (int i = 0; i < 23; i++) {
        uint8_t *img = gl_icons[i];
        memset(img, 0, 9);
        img[4] = 1;
        img[6] = 1;
        img[9] = (uint8_t)(i < 7 ? 0x60 + i : 0x70 + (i - 7));
    }
    for (int i = 0; i < 5; i++) {
        g_sf3.icon_weapon_ready[i] = gl_icons[i];
    }
    g_sf3.icon_weapon_loading = gl_icons[5];
    g_sf3.icon_weapon_broken = gl_icons[6];
    for (int i = 0; i < 8; i++) {
        g_sf3.icon_enemy_ship[i] = gl_icons[7 + i];
        g_sf3.icon_own_ship[i] = gl_icons[15 + i];
    }
    g_world.game.ship.hull_max = 1;
    g_world.game.enemy.hull = 1;
    g_world.game.enemy.hull_max = 1;
    // [DR-1.0.1 #231] The AI's quiet state (CP_231 §4 SC).
    g_world.game.crew_hp[10] = 10;
    g_party.crew_alive = 1;
    g_world.enemy_crew.enemy_crew_count = 1;
    g_world.enemy_crew.enemy_crew_alive = 1;
    g_world.enemy_crew_hp[0] = 10;
}

// [DR-1.0.1 #148] The start mode at apply_start_mode's view_frame_draw (CP_148 D-8). [DR-1.0.1
// #162] The sun's distance of 1000 is the ship's sys (1000, 0) now (gl_run, GL-6; CP_162 §4).
// [DR-1.0.1 #163] The mode at load_game_dialog, the strip at each anchor (CP_163 D-5).
// [DR-1.0.1 #191] The mode is gl_time_seen's now.
static void gl_extra(const char *name)
{
    if (is(name, FRAME) && gl_buf != NULL && gl_anchors < 2) {
        gl_strip[gl_anchors++] = gl_buf->bits[GL_CLEARVW_X] == GL_C_STRIP;
    }
}

// [DR-1.0.1 #148] The crafted panel apply_start_mode reads: the screen's buttons and the panel's
// last, chained to crafted travel buttons, crafted combat buttons beside them (CP_148 D-8).
static GADGET gl_panel, gl_nspace, gl_combat;

static void gl_panel_set(void)
{
    memset(&gl_panel, 0, sizeof gl_panel);
    memset(&gl_nspace, 0, sizeof gl_nspace);
    memset(&gl_combat, 0, sizeof gl_combat);
    gl_panel.next = &gl_nspace;
    g_screen_buttons = &gl_panel;
    g_panel_last_button = &gl_panel;
    g_sf3.nspace_buttons = &gl_nspace;
    g_sf3.combat_buttons = &gl_combat;
}

// [DR-1.0.1 #153] The real travel_skip_to_destination's course (CP_153 D-7): one leg to sys (300,
// -400), eta 0 (one step), the air 50 (no refill), asteroid_day 1 (the next frame rolls no asteroid
// day), and the first seed from 1 whose first two draws miss whatever reads them: by 100 at 20 or
// more (the day's chance with no planet, at the sun) and by 1000 at 15 or more. game_loop's cases
// make no subscriptions, so the step's lists run nothing and its one draw is the asteroid roll
// ([DR-1.0.1 #164] but anchor_update, which draws nothing: CP_164 D-5).
static void gl_skip_set(void)
{
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->route[0].sys_x = 300;
    d->route[0].sys_y = -400;
    g_world.game.ship.air = 50;
    g_world.game.asteroid_day = 1;
    for (uint32_t s = 1;; s++) {
        uint32_t a = s * 0x015A4E35u + 1u;
        uint32_t b = a * 0x015A4E35u + 1u;
        int32_t ra = (int32_t)((a >> 16) & 0x7FFF);
        int32_t rb = (int32_t)((b >> 16) & 0x7FFF);
        if (ra * 100 / 0x8000 >= 20 && ra * 1000 / 0x8000 >= 15 && rb * 1000 / 0x8000 >= 15) {
            g_rand.seed = s;
            break;
        }
    }
}

// [DR-1.0.1 #162] A raw 1 x 1 image for the sun's table: GL-4's skip leaves the sun in view
// (CP_162 §4).
static uint8_t gl_sun[10] = {0, 0, 0, 0, 1, 0, 1, 0, 0, 0x21};

// [DR-1.0.1 #233] The boarding's current game (CP_233 §4 SC): gl_run_in makes SCRATCH/<gl_board>/
// current, when gl_board names one, with what board_enemy_ship's snapshot (save_game's .SFI) and
// write-backs open: DEFAULT.CRW, OPCREW.CRW and DEFAULT.CRG of count 0, DEFAULT.PIM and CREW.PIM
// empty, the six PORT<n>.ROL empty; gl_board_ok tells it was made. gl_pre, when set, runs after
// the combat state is set. Both are cleared after each run.
static const char *gl_board;
static bool gl_board_ok;
static void (*gl_pre)(void);

static bool gl_board_game(const char *leaf)
{
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/%s/current", SCRATCH, leaf);
    if (!host_remove_tree(dir) || !host_make_dirs(dir)) {
        return false;
    }
    static const uint8_t zero[2] = {0, 0};
    static const char *const counted[3] = {"DEFAULT.CRW", "OPCREW.CRW", "DEFAULT.CRG"};
    static const char *const empty[8] = {"DEFAULT.PIM", "CREW.PIM",   "PORT10.ROL", "PORT20.ROL",
                                         "PORT21.ROL",  "PORT30.ROL", "PORT60.ROL", "PORT70.ROL"};
    for (int i = 0; i < 3; i++) {
        if (!put_in(dir, counted[i], zero, sizeof zero)) {
            return false;
        }
    }
    for (int i = 0; i < 8; i++) {
        if (!put_in(dir, empty[i], zero, 0)) {
            return false;
        }
    }
    FilesPlaces places = {NULL, dir};
    files_set_places(&places);
    return true;
}

// game_loop alone in virtual time with the test's tick handler, quitting at the n-th quit.
// [DR-1.0.1 #191] sandbox: SJPORT_GAME_DIR the installation, gl_time_seen observing, lib_init(3),
// g_save_buffer a static block, for the real requester (CP_191 §4).
static bool gl_run_in(int16_t mode, uint8_t combat, uint8_t fast, const char *quit, int n,
                      bool sandbox)
{
    if (!start(true)) {
        return false;
    }
    gl_req_opened = false;
    gl_req_esc = false;
    if (sandbox) {
        if (!content_set_installation(game_dir())) {
            return false;
        }
        host_use_virtual_time(&clock_1993, gl_time_seen, NULL);
        lib_init(3);
        shutdown_init();
        memset(gl_save_block, 0xEE, sizeof gl_save_block);
        g_save_buffer = gl_save_block;
    }
    gl_panel_set();
    gl_images_set(); // [DR-1.0.1 #163]
    // [DR-1.0.1 #152] The frame's target and a hull above 0 (CP_152 D-8); [DR-1.0.1 #162] the ship
    // 1000 from the sun (CP_162 §4).
    gl_buf = buffer_p();
    g_world.game.ship.hull = 1;
    g_world.dgroup.ship_obj.pos.sys_x = 1000;
    for (int i = 0; i < 5; i++) {
        g_sf3.sun_images[i] = gl_sun;
    }
    timer_set_tick_handler(tick_log);
    g_sf3.start_mode = mode;
    g_world.dgroup.combat_state = combat;
    if (combat == 1) {
        gl_combat_set(); // [DR-1.0.1 #229]
    }
    g_world.dgroup.fast_travel = fast;
    if (fast != 0) {
        gl_skip_set();
    }
    // [DR-1.0.1 #233] The boarding's current game and the case's state (CP_233 §4 SC).
    gl_board_ok = gl_board != NULL && gl_board_game(gl_board);
    if (gl_pre != NULL) {
        gl_pre();
    }
    gl_board = NULL;
    gl_pre = NULL;
    gl_mode_at_dialog = -1;
    gl_strip[0] = gl_strip[1] = false;
    gl_anchors = 0;
    hook_on(quit, n, gl_extra);
    // [DR-1.0.1 #339] game_loop in a landing: a boarding ends in the exec (CP_339 §4).
    jmp_buf landing;
    gl_landed = false;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        gl_landed = true;
    } else {
        game_loop();
    }
    proc_begin_dispatch(NULL);
    return true;
}

// [DR-1.0.1 #339] The loop ended in the landing with the request MODULE_OTC and no fatal
// (CP_339 §4).
static bool gl_otc(void)
{
    const ModuleRequest *next = proc_next();
    bool ok = gl_landed && next != NULL && next->module == MODULE_OTC && proc_last_fatal() == NULL;
    if (!ok) {
        fprintf(stderr, "game_loop did not land on MODULE_OTC (landed %d)\n", gl_landed);
    }
    return ok;
}

static bool gl_run(int16_t mode, uint8_t combat, uint8_t fast, const char *quit, int n)
{
    return gl_run_in(mode, combat, fast, quit, n, false);
}

// GL-1: the exact interleaving: a tick before every frame, the start mode once after the first
// ([DR-1.0.1 #148] its two stubs: no save folder, so no record).
// [DR-1.0.1 #152] want: n frames (in combat or not), each after a tick and the first followed by
// the n_after names of after, then the last tick (CP_152 D-8).
static size_t gl_want(const char **out, size_t cap, int frames, bool combat,
                      const char *const *after, size_t n_after)
{
    static const char *const tick[1] = {"tick"};
    size_t k = 0;
    for (int f = 0; f < frames; f++) {
        names_add(out, cap, &k, tick, 1);
        frame_names(out, cap, &k, false, combat);
        if (f == 0) {
            names_add(out, cap, &k, after, n_after);
        }
    }
    names_add(out, cap, &k, tick, 1);
    return k;
}

// [DR-1.0.1 #163] apply_start_mode's single run by its strip: absent at the first anchor, drawn at
// the second; mode 3 leaves no name (CP_163 D-5).
UTEST(screen, GL_1_interleaving)
{
    ASSERT_TRUE(gl_run(3, 0, 0, FRAME, 2));
    const char *want[64];
    size_t n = gl_want(want, COUNT(want), 2, false, NULL, 0);
    EXPECT_TRUE(log_is(NULL, want, n));
    ASSERT_EQ(2, gl_anchors);
    EXPECT_FALSE(gl_strip[0]);
    EXPECT_TRUE(gl_strip[1]);
    EXPECT_EQ(N(0), N(g_sf3.start_mode));
}

// GL-2: start mode 0: none; 1: exactly one, after the first frame ([DR-1.0.1 #148] the requester's
// stub, then the redraw's two). [DR-1.0.1 #191] Mode 1 is GL-2b's (CP_191 §4).
UTEST(screen, GL_2_start_mode)
{
    ASSERT_TRUE(gl_run(0, 0, 0, FRAME, 2));
    const char *want[64];
    size_t n = gl_want(want, COUNT(want), 2, false, NULL, 0);
    EXPECT_TRUE(log_is(NULL, want, n));
    EXPECT_EQ(N(-1), N(gl_mode_at_dialog));
    EXPECT_FALSE(gl_strip[1]); // [DR-1.0.1 #163] no redraw
}

// [DR-1.0.1 #191] GL-2b (sandbox): start mode 1 reaches the real requester once, after the first
// frame, with the mode still 1; [DR-1.0.1 #204] ESC there (CP_204 D-4) leaves no name, the timer
// suspended in it drops its ticks, and the redraw's strip shows at the second anchor (CP_191 §4).
UTEST(screen, GL_2b_start_mode_requester)
{
    SANDBOX_CASE();
    ASSERT_TRUE(gl_run_in(1, 0, 0, FRAME, 2, true));
    const char *want[64];
    size_t n = gl_want(want, COUNT(want), 2, false, NULL, 0);
    EXPECT_TRUE(log_is(NULL, want, n));
    EXPECT_TRUE(gl_req_opened);
    EXPECT_EQ(N(1), N(gl_mode_at_dialog));
    EXPECT_FALSE(gl_strip[0]);
    EXPECT_TRUE(gl_strip[1]);
    EXPECT_EQ(N(0), N(g_sf3.start_mode));
}

// GL-3: combat_state 1: frames; 2: board_enemy_ship in place of each frame. [DR-1.0.1 #233] The
// real boarding on gl_board_game's current game, quitting at its exec's name: a tick, the name, the
// last tick, combat_state 1 (CP_233 §4 SC). [DR-1.0.1 #339] Now a tick, then the landing on
// MODULE_OTC (CP_339 §4).
UTEST(screen, GL_3_combat)
{
    ASSERT_TRUE(gl_run(0, 1, 0, FRAME, 1));
    const char *want[64];
    size_t n = gl_want(want, COUNT(want), 1, true, NULL, 0);
    EXPECT_TRUE(log_is(NULL, want, n));
    gl_board = "gl3";
    ASSERT_TRUE(gl_run(0, 2, 0, NULL, 0)); // [DR-1.0.1 #339]
    ASSERT_TRUE(gl_board_ok);
    static const char *const board[1] = {"tick"};
    EXPECT_TRUE(log_is(NULL, board, COUNT(board)));
    EXPECT_TRUE(gl_otc());
    EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
}

// [DR-1.0.1 #233] GL-3b (CP_233 §4 SC): combat_state 2 at story stage 6 with an argument, the
// enemy's hull 1 of 10 and no trigger: the first boarding hails (combat_state kept 2, the trigger
// set), the next boards: a tick, a tick, the exec's name, the last tick. [DR-1.0.1 #339] Now two
// ticks, then the landing on MODULE_OTC (CP_339 §4).
static void gl3b_pre(void)
{
    WorldDgroup *d = &g_world.dgroup;
    d->story_stage = 6;
    d->story_arg = 1;
    d->story_trigger = 0;
    g_world.game.enemy.hull = 1;
    g_world.game.enemy.hull_max = 10;
}

UTEST(screen, GL_3b_hail_then_board)
{
    gl_board = "gl3b";
    gl_pre = gl3b_pre;
    ASSERT_TRUE(gl_run(0, 2, 0, NULL, 0)); // [DR-1.0.1 #339]
    ASSERT_TRUE(gl_board_ok);
    static const char *const board[2] = {"tick", "tick"};
    EXPECT_TRUE(log_is(NULL, board, COUNT(board)));
    EXPECT_TRUE(gl_otc());
    EXPECT_EQ(N(1), N(g_world.dgroup.story_trigger));
    EXPECT_EQ(N(6), N(g_world.game.enemy_tactic));
    EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
}

// GL-4: fast_travel 0: the frame; 1: the skip; 1 in combat 2: the boarding. [DR-1.0.1 #153] The
// real skip leaves no name (CP_153 D-7): a tick, the skip, then a tick and the frame, where the
// case quits, and the last tick; fast_travel 0, day 1, the ship at the course's (300, -400).
UTEST(screen, GL_4_fast_travel)
{
    ASSERT_TRUE(gl_run(0, 0, 0, FRAME, 1));
    const char *want[64];
    size_t n = gl_want(want, COUNT(want), 1, false, NULL, 0);
    EXPECT_TRUE(log_is(NULL, want, n));
    ASSERT_TRUE(gl_run(0, 0, 1, FRAME, 1));
    static const char *const tick[1] = {"tick"};
    size_t k = 0;
    names_add(want, COUNT(want), &k, tick, 1);
    k += gl_want(want + k, COUNT(want) - k, 1, false, NULL, 0);
    EXPECT_TRUE(log_is(NULL, want, k));
    EXPECT_EQ(N(0), N(g_world.dgroup.fast_travel));
    EXPECT_EQ(N(1), N(g_world.dgroup.day));
    EXPECT_EQ(N(300), N(g_world.dgroup.ship_obj.pos.sys_x));
    EXPECT_EQ(N(-400), N(g_world.dgroup.ship_obj.pos.sys_y));
    // [DR-1.0.1 #233] The real boarding (CP_233 §4 SC; GL-3's). [DR-1.0.1 #339] Its landing.
    gl_board = "gl4";
    ASSERT_TRUE(gl_run(0, 2, 1, NULL, 0));
    ASSERT_TRUE(gl_board_ok);
    static const char *const board[1] = {"tick"};
    EXPECT_TRUE(log_is(NULL, board, COUNT(board)));
    EXPECT_TRUE(gl_otc());
    EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
}

// GL-5: quit_to_dos 1 or -1 before the loop: one tick, nothing after it.
UTEST(screen, GL_5_quit_first)
{
    static const int16_t quits[2] = {1, -1};
    for (size_t i = 0; i < COUNT(quits); i++) {
        ASSERT_TRUE(start(true));
        timer_set_tick_handler(tick_log);
        g_sf3.start_mode = 3;
        g_sf3.quit_to_dos = quits[i];
        hook_on(NULL, 0, NULL);
        game_loop();
        static const char *const want[1] = {"tick"};
        EXPECT_TRUE(log_is(NULL, want, COUNT(want)));
    }
}

// [DR-1.0.1 #171] GL-7: each pass polls until a tick has run and then runs its frame at once
// (TA-1.0.1.6 §4.4, the original's do-while on g_timer_ticked): the frame's CALENDAR_DAY run, its
// first timed step, comes at the time of the tick before it, for the first and the second frame
// (the audit's NEG-64adaa4a and CONST-1cab7b7c poll again after the tick, which sleeps to the next
// tick's boundary first).
enum { GL7_FRAMES = 2 };
static uint64_t gl7_day_ns[GL7_FRAMES], gl7_tick_ns[GL7_FRAMES];
static int gl7_days;

static void gl7_day(void)
{
    if (gl7_days < GL7_FRAMES) {
        gl7_day_ns[gl7_days] = host_time_ns();
        gl7_tick_ns[gl7_days] = tick_last_ns;
    }
    gl7_days++;
}

UTEST(screen, GL_7_frame_after_tick)
{
    ASSERT_TRUE(start(true));
    gl_panel_set();
    gl_images_set();
    gl_buf = buffer_p();
    g_world.game.ship.hull = 1;
    g_world.dgroup.ship_obj.pos.sys_x = 1000;
    for (int i = 0; i < 5; i++) {
        g_sf3.sun_images[i] = gl_sun;
    }
    timer_set_tick_handler(tick_log);
    tick_last_ns = UINT64_MAX;
    gl7_days = 0;
    gl_mode_at_dialog = -1;
    gl_strip[0] = gl_strip[1] = false;
    gl_anchors = 0;
    hook_on(FRAME, GL7_FRAMES, gl_extra);
    tick_calendar_subscribe(CALENDAR_DAY, gl7_day);
    game_loop();
    ASSERT_EQ(GL7_FRAMES, gl7_days);
    for (int f = 0; f < GL7_FRAMES; f++) {
        EXPECT_NE(N(UINT64_MAX), N(gl7_tick_ns[f]));
        EXPECT_EQ(N(gl7_tick_ns[f]), N(gl7_day_ns[f]));
    }
}

// GL-6: a pass erases the drawn cursor first.
UTEST(screen, GL_6_cursor_erased)
{
    ASSERT_TRUE(start(true));
    DRAWBUF *b = buffer_p();
    drawbuf_select(b);
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 1;
    g_mouse_x = 100;
    g_mouse_y = 100;
    mouse_show();
    DrawTestCursor c;
    draw_test_cursor(&c);
    ASSERT_EQ(N(1), N(c.save_valid));
    timer_set_tick_handler(tick_log);
    gl_images_set(); // [DR-1.0.1 #163]
    gl_buf = NULL;
    // [DR-1.0.1 #152] A hull above 0 and [DR-1.0.1 #162] the ship 1000 from the sun (CP_152 D-8,
    // CP_162 §4).
    g_world.game.ship.hull = 1;
    g_world.dgroup.ship_obj.pos.sys_x = 1000;
    hook_on(FRAME, 1, gl_extra);
    game_loop();
    draw_test_cursor(&c);
    EXPECT_EQ(N(0), N(c.save_valid));
}

// ------------------------------------------------------------------ SI: wildspace_screen_init

static uint8_t sentinel[4];

typedef struct SiCounts {
    size_t live;
    int draw;
} SiCounts;

// The sandbox with lib_init's engine, the hook acting with fn, the counts before the set-up in
// *before, then wildspace_screen_init.
static bool si_run(void (*fn)(const char *name), SiCounts *before)
{
    if (!sandbox_lib()) {
        return false;
    }
    hook_on(NULL, 0, fn);
    if (before != NULL) {
        before->live = mem_test_live();
        before->draw = draw_test_live_blocks();
    }
    wildspace_screen_init();
    return true;
}

// SI-1: the draw buffer: current, 320 x 200, 57 update rectangles, at (0, 0) with no margin; its
// erase stack's 10 records and 1,024 bytes read from what it saves (DRAWBUF.n_erase counts the
// records in use).
UTEST(screen, SI_1_drawbuf)
{
    SANDBOX_CASE();
    ASSERT_TRUE(si_run(NULL, NULL));
    DRAWBUF *b = g_sf3.wild_drawbuf;
    ASSERT_TRUE(b != NULL);
    EXPECT_TRUE(g_drawbuf_current == b);
    EXPECT_EQ(N(W), N(b->width));
    EXPECT_EQ(N(H), N(b->height));
    EXPECT_EQ(N(57), N(b->n_update));
    // The erase stack: 10 records (an 11th is not saved) and 1,024 bytes (1,025 are not saved).
    ASSERT_TRUE(b->erase_buf != NULL);
    EXPECT_EQ(N(0), N(b->n_erase));
    g_drawbuf_erase_enabled = 7;
    for (int16_t i = 0; i < 11; i++) {
        RECT r = {i, 0, i, 0};
        drawbuf_erase_save(&r);
    }
    EXPECT_EQ(N(10), N(b->n_erase));
    drawbuf_erase_restore();
    RECT r1024 = {0, 0, 31, 31};
    drawbuf_erase_save(&r1024);
    EXPECT_EQ(N(1), N(b->n_erase));
    drawbuf_erase_restore();
    RECT r1025 = {0, 0, 40, 24};
    drawbuf_erase_save(&r1025);
    EXPECT_EQ(N(0), N(b->n_erase));
    EXPECT_EQ(N(0), N(b->pos.x));
    EXPECT_EQ(N(0), N(b->pos.y));
    EXPECT_EQ(N(0), N(b->margin.x));
    EXPECT_EQ(N(0), N(b->margin.y));
}

// SI-2: SF.PCX's palette.
UTEST(screen, SI_2_picture)
{
    SANDBOX_CASE();
    ASSERT_TRUE(si_run(NULL, NULL));
    size_t n = 0;
    uint8_t *pcx = art("SF.PCX", &n);
    ASSERT_TRUE(pcx != NULL);
    ASSERT_TRUE(n > 768);
    bool same = true;
    for (size_t i = 0; i < 768; i++) {
        same = same && g_palette[i] == (uint8_t)(pcx[n - 768 + i] >> 2);
    }
    EXPECT_TRUE(same);
    host_free(pcx);
}

// [DR-1.0.1 #171] SI-10: SF.PCX is presented twice, by pcx_show and by the drawbuf_present_full
// after it (TA-1.0.1.6 §4.5, the original's order). In virtual time from 0 the set-up waits for
// three retraces and nothing else: pcx_show's video_set_palette and drawbuf_present_full, then its
// own drawbuf_present_full; it ends at the third, 3 x 10^9 / 70 ns (tick_wait_retrace's
// boundaries), the presented screen the draw buffer's picture (the audit's DEL-c93c1813 ends at
// the second).
UTEST(screen, SI_10_presented)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    hook_on(NULL, 0, NULL);
    ASSERT_EQ(N(0), N(host_time_ns()));
    wildspace_screen_init();
    uint64_t t1 = host_time_ns();
    DRAWBUF *b = g_sf3.wild_drawbuf;
    ASSERT_TRUE(b != NULL);
    EXPECT_EQ(0, memcmp(g_screen, b->bits, (size_t)SCREEN));
    EXPECT_EQ(N(3000000000ull / 70u), N(t1));
}

// SI-3: the two save buffers, zero-filled, of their sizes (ASan catches a shorter block).
UTEST(screen, SI_3_buffers)
{
    SANDBOX_CASE();
    ASSERT_TRUE(si_run(NULL, NULL));
    ASSERT_TRUE(g_save_buffer != NULL);
    ASSERT_TRUE(g_sf3.save_op_buffer != NULL);
    EXPECT_TRUE(g_save_buffer != g_sf3.save_op_buffer);
    bool zero = true;
    for (size_t i = 0; i < 24000; i++) {
        zero = zero && g_save_buffer[i] == 0;
    }
    for (size_t i = 0; i < 22000; i++) {
        zero = zero && g_sf3.save_op_buffer[i] == 0;
    }
    EXPECT_TRUE(zero);
}

// An image slot and its file's name.
typedef struct Slot {
    uint8_t *img;
    char name[16];
} Slot;

static Slot slots[63];
static size_t slot_n;

static void slot_add(uint8_t *img, const char *name)
{
    if (slot_n < COUNT(slots)) {
        slots[slot_n].img = img;
        snprintf(slots[slot_n].name, sizeof slots[slot_n].name, "%s.MSH", name);
    }
    slot_n++;
}

static void slots_numbered(uint8_t *const *table, int count, const char *stem)
{
    for (int i = 0; i < count; i++) {
        char name[16];
        snprintf(name, sizeof name, "%s%d", stem, i);
        slot_add(table[i], name);
    }
}

// Whether the image holds its file's bytes.
static bool slot_is_file(const Slot *s)
{
    size_t n = 0;
    uint8_t *want = art(s->name, &n);
    if (want == NULL || s->img == NULL) {
        fprintf(stderr, "%s: %s\n", s->name, want == NULL ? "no file" : "no image");
        host_free(want);
        return false;
    }
    bool ok = memcmp(s->img, want, n) == 0;
    if (!ok) {
        fprintf(stderr, "%s: the image is not the file\n", s->name);
    }
    host_free(want);
    return ok;
}

// SI-4: each of the 63 slots its own file's bytes, all distinct; the enemy ships and planets NULL.
UTEST(screen, SI_4_images)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    g_sf3.enemy_ship_images[0] = sentinel;
    g_sf3.enemy_ship_images[8] = sentinel;
    g_sf3.planet_images[0] = sentinel;
    g_sf3.planet_images[7] = sentinel;
    hook_on(NULL, 0, NULL);
    wildspace_screen_init();
    const Sf3SceneState *s = &g_sf3;
    slot_n = 0;
    static const char *const frames[5] = {"BOWVW", "PORTVW", "STERNVW", "STARVW", "CLEARVW"};
    for (int i = 0; i < 5; i++) {
        slot_add(s->view_frame_images[i], frames[i]);
    }
    slots_numbered(s->effect_images, 5, "EXP");
    slots_numbered(s->sun_images, 5, "SUN");
    slots_numbered(s->icon_own_ship, 8, "WA");
    slots_numbered(s->icon_enemy_ship, 8, "GA");
    slot_add(s->icon_weapon_broken, "WRED");
    slots_numbered(s->icon_weapon_ready, 5, "WG");
    slot_add(s->icon_weapon_loading, "WWHITE");
    slots_numbered(s->shot_images, 9, "SW0S");
    slots_numbered(s->shot_images + 9, 9, "SW1S");
    slot_add(s->status_panel_image, "NAVSTAT");
    slot_add(s->status_panel_image2, "NAVROPE");
    slots_numbered(s->debris_images, 5, "DEBRI");
    ASSERT_EQ(N(63), N(slot_n));
    for (size_t i = 0; i < slot_n; i++) {
        EXPECT_TRUE(slot_is_file(&slots[i]));
    }
    // The last slot of each table and the debris (GD:RL-10) by name.
    EXPECT_TRUE(s->view_frame_images[4] == slots[4].img && is(slots[4].name, "CLEARVW.MSH"));
    EXPECT_TRUE(is(slots[9].name, "EXP4.MSH") && is(slots[14].name, "SUN4.MSH"));
    EXPECT_TRUE(is(slots[22].name, "WA7.MSH") && is(slots[30].name, "GA7.MSH"));
    EXPECT_TRUE(is(slots[36].name, "WG4.MSH") && is(slots[38].name, "SW0S0.MSH"));
    EXPECT_TRUE(s->shot_images[9] == slots[47].img && is(slots[47].name, "SW1S0.MSH"));
    EXPECT_TRUE(s->shot_images[17] == slots[55].img && is(slots[55].name, "SW1S8.MSH"));
    EXPECT_TRUE(is(slots[58].name, "DEBRI0.MSH") && is(slots[62].name, "DEBRI4.MSH"));
    bool distinct = true;
    for (size_t i = 0; i < slot_n; i++) {
        for (size_t j = i + 1; j < slot_n; j++) {
            distinct = distinct && slots[i].img != slots[j].img;
        }
    }
    EXPECT_TRUE(distinct);
    for (int i = 0; i < 9; i++) {
        EXPECT_TRUE(s->enemy_ship_images[i] == NULL);
    }
    for (int i = 0; i < 8; i++) {
        EXPECT_TRUE(s->planet_images[i] == NULL);
    }
}

// SI-5: the blocks: the 63 images and two buffers (OPSF freed, no game block); the draw buffer is
// engine/draw's.
UTEST(screen, SI_5_blocks)
{
    SANDBOX_CASE();
    SiCounts before;
    ASSERT_TRUE(si_run(NULL, &before));
    EXPECT_EQ(N(before.live + 65), N(mem_test_live()));
    EXPECT_GT(N(draw_test_live_blocks()), N(before.draw));
}

// SI-6: the tick handler installed (the clock restarted at 1), Ctrl+S's hotkey, quit_to_dos 0.
UTEST(screen, SI_6_handlers)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    g_timer_ticks = 500;
    g_sf3.quit_to_dos = 1;
    g_prefs.music = 0;
    hook_on(NULL, 0, NULL);
    wildspace_screen_init();
    EXPECT_EQ(N(1), N(g_timer_ticks));
    EXPECT_EQ(N(1), N(g_hotkey_count));
    EXPECT_EQ(N(0x13), N(g_hotkeys[0]));
    g_hotkeys_hit = 1;
    hotkeys_call_handler();
    EXPECT_EQ(N(1), N(g_prefs.music));
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
    // [DR-1.0.1 #151] The installed tick's effect: the count + 1, the event's type cleared, no stub
    // (CP_151 D-5).
    g_world.dgroup.wild_event.type = 9;
    log_n = 0;
    game_poll();
    EXPECT_EQ(N(1), N(g_world.dgroup.wild_tick_count));
    EXPECT_EQ(N(0), N(g_world.dgroup.wild_event.type));
    EXPECT_EQ(N(0), N(log_n));
}

// [DR-1.0.1 #161] The real rules (CP_161 §4): DEFAULT.PTY's helmsman (bridge position 2 filled, id
// 3) at the row's level, the officers dead; PREFS.DAT the row's difficulty, which the set-up reads
// after game_new's prefs_load, g_prefs at entry the other one (game_new's).
typedef struct SpeedRow {
    int16_t difficulty;
    uint8_t level;
    uint8_t want_maneuver, want_speed;
    int16_t want_reverse;
} SpeedRow;

static void speed_rows(const SpeedRow *rows, size_t n, int *utest_result)
{
    for (size_t i = 0; i < n; i++) {
        ASSERT_TRUE(sandbox_lib());
        static PARTY party;
        memset(&party, 0, sizeof party);
        party.crew_positions[2] = 3;
        party.position_level[2] = rows[i].level;
        static uint8_t pty[PARTY_SIZE];
        world_party_write(&party, pty);
        PREFS prefs;
        memset(&prefs, 0, sizeof prefs);
        prefs.difficulty = rows[i].difficulty;
        uint8_t pb[PREFS_SIZE];
        world_prefs_write(&prefs, pb);
        ASSERT_TRUE(put_in(crew_dir, "DEFAULT.PTY", pty, sizeof pty));
        ASSERT_TRUE(put_in(crew_dir, "PREFS.DAT", pb, sizeof pb));
        g_prefs.difficulty = (int16_t)(rows[i].difficulty == 0 ? 1 : 0);
        g_world.dgroup.reverse_speed_max = 0x55;
        hook_on(NULL, 0, NULL);
        wildspace_screen_init();
        EXPECT_EQ(N(rows[i].want_maneuver), N(g_world.game.ship.maneuver));
        EXPECT_EQ(N(rows[i].want_speed), N(g_world.game.ship.speed));
        EXPECT_EQ(N(rows[i].want_reverse), N(g_world.dgroup.reverse_speed_max));
        EXPECT_TRUE(log_is(NULL, NULL, 0));
    }
}

// SI-7: EASY: the maneuver 0, a speed below 8 raised to 8. [DR-1.0.1 #161] The sandbox ship's helm
// 3 gives the level / 3 (21: 7, 24: 8, 27: 9); its sailing crew below a quarter of crew_min gives
// maneuver_base + 3, capped at 5, which EASY zeroes (CP_161 §4; the signed FFh row went: the rules
// give 0-127 only, R-2).
UTEST(screen, SI_7_easy)
{
    SANDBOX_CASE();
    static const SpeedRow rows[3] = {{0, 21, 0, 8, 2}, {0, 24, 0, 8, 2}, {0, 27, 0, 9, 2}};
    speed_rows(rows, COUNT(rows), utest_result);
}

// SI-8: not EASY: the rules' maneuver (5) and speed (level / 3: 7, 3, 2, 1); the reverse limit the
// speed below 3 (signed), else 2. [DR-1.0.1 #161] The signed FEh row went (CP_161 §4, R-2).
UTEST(screen, SI_8_not_easy)
{
    SANDBOX_CASE();
    static const SpeedRow rows[4] = {
        {1, 21, 5, 7, 2}, {1, 9, 5, 3, 2}, {1, 6, 5, 2, 2}, {1, 3, 5, 1, 1}};
    speed_rows(rows, COUNT(rows), utest_result);
}

// [DR-1.0.1 #375] SS-1 (CP_375 §4, R-3): the current game's PREFS.DAT with music on: the travel
// song game_new sets, 1, which plays (the sandbox's ST2_GR1.XMI); music off: none. game_new sets
// both the song and g_prefs (prefs_load) before the play, so the case sets them through the file.
UTEST(screen, SS_1_travel_song)
{
    SANDBOX_CASE();
    for (int music = 1; music >= 0; music--) {
        ASSERT_TRUE(sandbox_lib());
        const uint8_t prefs[8] = {(uint8_t)music, 0, 0, 0, 0, 0, 0, 0};
        ASSERT_TRUE(put_in(crew_dir, "PREFS.DAT", prefs, sizeof prefs));
        hook_on(NULL, 0, NULL);
        g_rec_n = 0;
        wildspace_screen_init();
        EXPECT_EQ(N(music), N(g_prefs.music));
        EXPECT_EQ(N(1), N(g_world.dgroup.travel_song));
        EXPECT_STREQ(music != 0 ? "play 1" : "", rec_text());
        EXPECT_EQ(N(music), N(mel_music_is_playing()));
        audio_reset();
        shutdown_init();
    }
}

// SI-9: the set-up's stubs in order: [DR-1.0.1 #161] none, game_new's and the rules' ported
// (CP_161 §4).
UTEST(screen, SI_9_order)
{
    SANDBOX_CASE();
    ASSERT_TRUE(si_run(NULL, NULL));
    EXPECT_TRUE(log_is(NULL, NULL, 0));
}

// --------------------------------------------------------------------------- SL: sysmenu_load

static bool sl_run(void)
{
    if (!sandbox_lib()) {
        return false;
    }
    sysmenu_load();
    return true;
}

static int chain_length(const GADGET *g)
{
    int n = 0;
    for (; g != NULL; g = g->next) {
        n++;
    }
    return n;
}

// SL-1: the panel: ids 1-5 with F1-F5, the fifth its last, chained to the travel buttons.
UTEST(screen, SL_1_panel)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sl_run());
    GADGET *g = g_screen_buttons;
    for (int i = 0; i < 5; i++) {
        ASSERT_TRUE(g != NULL);
        ASSERT_TRUE(g->data != NULL);
        EXPECT_EQ(N(i + 1), N(g->id));
        EXPECT_EQ(N(-0x3B - i), N(((GUI_BUTTON *)g->data)->hotkey));
        if (i < 4) {
            g = g->next;
        }
    }
    EXPECT_TRUE(g_panel_last_button == g);
    ASSERT_TRUE(g_panel_last_button != NULL);
    EXPECT_EQ(N(5), N(g_panel_last_button->id));
    ASSERT_TRUE(g_sf3.nspace_buttons != NULL);
    EXPECT_TRUE(g_panel_last_button->next == g_sf3.nspace_buttons);
    EXPECT_EQ(N(0x14), N(g_sf3.nspace_buttons->id));
}

// Whether chain is fresh with its auto-repeat ids' state | 20h & ~4, every flags & ~8.
static bool chain_is(const GADGET *chain, const GADGET *fresh, bool (*repeats)(int16_t id),
                     int want_n)
{
    bool ok = chain_length(chain) == want_n && chain_length(fresh) == want_n;
    for (; ok && chain != NULL; chain = chain->next, fresh = fresh->next) {
        uint16_t state =
            repeats(chain->id) ? (uint16_t)((fresh->state | 0x20u) & ~4u) : fresh->state;
        ok = chain->id == fresh->id && chain->state == state &&
             chain->flags == (uint16_t)(fresh->flags & ~8u) && (fresh->flags & 8u) != 0;
        if (!ok) {
            fprintf(stderr, "control %d: state %X flags %X, loaded %X %X\n", chain->id,
                    chain->state, chain->flags, fresh->state, fresh->flags);
        }
    }
    return ok;
}

static bool travel_repeats(int16_t id) { return id != 0x14 && id != 0x16; }

static bool combat_repeats(int16_t id) { return id == 0x18 || id > 0x1C; }

static const GADGET *chain_at(const GADGET *g, int16_t id)
{
    for (; g != NULL; g = g->next) {
        if (g->id == id) {
            return g;
        }
    }
    return NULL;
}

// SL-2: the travel buttons: all but 14h and 16h auto-repeat; every flags bit 3 cleared.
UTEST(screen, SL_2_travel)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sl_run());
    GADGET *fresh = btn_load("nspace");
    EXPECT_TRUE(chain_is(g_sf3.nspace_buttons, fresh, travel_repeats, 6));
    // Both sides of the id tests and the last control, by id.
    const GADGET *f19 = chain_at(fresh, 0x19);
    const GADGET *g19 = chain_at(g_sf3.nspace_buttons, 0x19);
    ASSERT_TRUE(f19 != NULL && g19 != NULL);
    EXPECT_TRUE((f19->state & 4u) != 0);
    EXPECT_EQ(N((f19->state | 0x20u) & ~4u), N(g19->state));
    EXPECT_EQ(N(0), N(g19->flags & 8u));
    static const int16_t ids[4] = {0x14, 0x15, 0x16, 0x17};
    for (size_t i = 0; i < COUNT(ids); i++) {
        const GADGET *f = chain_at(fresh, ids[i]);
        const GADGET *g = chain_at(g_sf3.nspace_buttons, ids[i]);
        ASSERT_TRUE(f != NULL && g != NULL);
        uint16_t want = travel_repeats(ids[i]) ? (uint16_t)((f->state | 0x20u) & ~4u) : f->state;
        EXPECT_EQ(N(want), N(g->state));
    }
    gui_controls_free(fresh);
}

// SL-3: the combat buttons: 18h and those above 1Ch auto-repeat; every flags bit 3 cleared; the
// chain ends.
UTEST(screen, SL_3_combat)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sl_run());
    GADGET *fresh = btn_load("combat");
    EXPECT_TRUE(chain_is(g_sf3.combat_buttons, fresh, combat_repeats, 12));
    static const int16_t on[4] = {0x18, 0x1D, 0x1E, 0x1F};
    static const int16_t off[8] = {0x14, 0x15, 0x16, 0x17, 0x19, 0x1A, 0x1B, 0x1C};
    for (size_t i = 0; i < COUNT(on); i++) {
        const GADGET *g = chain_at(g_sf3.combat_buttons, on[i]);
        ASSERT_TRUE(g != NULL);
        EXPECT_EQ(N(0x20), N(g->state & 0x24u));
    }
    for (size_t i = 0; i < COUNT(off); i++) {
        const GADGET *g = chain_at(g_sf3.combat_buttons, off[i]);
        const GADGET *f = chain_at(fresh, off[i]);
        ASSERT_TRUE(g != NULL && f != NULL);
        EXPECT_EQ(N(f->state), N(g->state));
    }
    const GADGET *last = chain_at(g_sf3.combat_buttons, 0x1F);
    ASSERT_TRUE(last != NULL);
    EXPECT_TRUE(last->next == NULL);
    gui_controls_free(fresh);
}

static GADGET dummy_active;

// SL-4: the dispatcher reset with the screen's buttons.
UTEST(screen, SL_4_dispatcher)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    g_gui_active = &dummy_active;
    g_gui_state = 3;
    g_gui_default_id = 7;
    sysmenu_load();
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(N(0), N(g_gui_state));
    EXPECT_EQ(N(-1), N(g_gui_default_id));
}

// ---------------------------------------------------------------------- SB: screen_buttons_show

static void redraw_bits_clear(void)
{
    for (GADGET *g = g_screen_buttons; g != NULL; g = g->next) {
        g->flags = (uint16_t)(g->flags & 0xFFFEu);
    }
}

// SB-1: every control of the chain, the travel buttons included, drawn as gui_redraw_buttons
// draws it.
UTEST(screen, SB_1_show)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sl_run());
    static uint8_t shown[SCREEN];
    redraw_bits_clear();
    DRAWBUF *tgt = buffer_p();
    drawbuf_select(tgt);
    screen_buttons_show();
    memcpy(shown, tgt->bits, SCREEN);
    redraw_bits_clear();
    DRAWBUF *ref = buffer_p();
    drawbuf_select(ref);
    gui_redraw_buttons(g_screen_buttons);
    EXPECT_EQ(0, memcmp(shown, ref->bits, SCREEN));
    bool drawn = false;
    for (int y = B19_Y; y < B19_Y + B19_H; y++) {
        for (int x = B19_X; x < B19_X + B19_W; x++) {
            drawn = drawn || ref->bits[y * W + x] != pat(x, y);
        }
    }
    EXPECT_TRUE(drawn);
}

// ------------------------------------------------------------------ SO: wildspace_screen_open

// SO-1: the set-up, the buttons, the input flushed: [DR-1.0.1 #161] a key queued before the call
// (the set-up calls no stub to queue it at; the clock's resume is no longer observable there:
// CP_161 §4, R-2).
UTEST(screen, SO_1_open)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    hook_on(NULL, 0, NULL);
    HostInput in;
    memset(&in, 0, sizeof in);
    in.kind = HOST_KEY;
    in.scan = 0x1E;
    in.down = true;
    (void)host_push_input(&in);
    (void)kbd_poll();
    ASSERT_EQ(N(1), N(g_input_count));
    wildspace_screen_open();
    EXPECT_EQ(N(0), N(g_input_count));
    ASSERT_TRUE(g_screen_buttons != NULL);
    EXPECT_EQ(N(1), N(g_screen_buttons->id));
    ASSERT_TRUE(g_panel_last_button != NULL);
    EXPECT_EQ(N(5), N(g_panel_last_button->id));
    EXPECT_TRUE(g_panel_last_button->next == g_sf3.nspace_buttons);
}

// ---------------------------------------------------------------------- SD: the teardown

// SD-1: everything the set-up made and the cases' blocks in the enemy ships' and planets' first
// and last slots freed, CAPLOG.TMP deleted, the mouse hidden, the tick stopped, "sf" unregistered.
UTEST(screen, SD_1_shutdown)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 1;
    size_t live = mem_test_live();
    int draw = draw_test_live_blocks();
    hook_on(NULL, 0, NULL);
    wildspace_screen_init();
    g_sf3.enemy_ship_images[0] = mem_alloc("t", 16);
    g_sf3.enemy_ship_images[8] = mem_alloc("t", 16);
    g_sf3.planet_images[0] = mem_alloc("t", 16);
    g_sf3.planet_images[7] = mem_alloc("t", 16);
    ASSERT_TRUE(caplog_write());
    ASSERT_EQ(N(live + 69), N(mem_test_live()));
    wildspace_screen_shutdown();
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(draw), N(draw_test_live_blocks()));
    EXPECT_TRUE(caplog_absent());
    EXPECT_EQ(N(2), N(g_mouse_hide_count));
    // [DR-1.0.1 #151] The tick stopped: the count kept (CP_151 D-5).
    g_world.dgroup.wild_tick_count = 5;
    log_n = 0;
    game_poll();
    EXPECT_EQ(N(5), N(g_world.dgroup.wild_tick_count));
    EXPECT_EQ(N(0), N(log_n));
    g_save_buffer = mem_alloc("t", 16);
    size_t after = mem_test_live();
    shutdown_run_all();
    EXPECT_EQ(N(after), N(mem_test_live()));
    EXPECT_EQ(N(2), N(g_mouse_hide_count));
}

// SD-2: the panel images and the debris freed and NULL before, no CAPLOG.TMP.
UTEST(screen, SD_2_nulls)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    size_t live = mem_test_live();
    int draw = draw_test_live_blocks();
    hook_on(NULL, 0, NULL);
    wildspace_screen_init();
    mem_free(g_sf3.status_panel_image, NULL);
    mem_free(g_sf3.status_panel_image2, NULL);
    g_sf3.status_panel_image = NULL;
    g_sf3.status_panel_image2 = NULL;
    for (int i = 0; i < 5; i++) {
        mem_free(g_sf3.debris_images[i], NULL);
        g_sf3.debris_images[i] = NULL;
    }
    ASSERT_TRUE(caplog_absent());
    wildspace_screen_shutdown();
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(draw), N(draw_test_live_blocks()));
}

// [DR-1.0.1 #171] SD-3: each debris image's own NULL test decides its free (TA-1.0.1.6 §4.5; the
// audit's OFF-4cad2169, which tests the one before): debris 0, 2 and 4 freed and NULL before, 1
// and 3 still loaded: all freed.
UTEST(screen, SD_3_debris_gaps)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    size_t live = mem_test_live();
    hook_on(NULL, 0, NULL);
    wildspace_screen_init();
    for (int i = 0; i < 5; i += 2) {
        mem_free(g_sf3.debris_images[i], NULL);
        g_sf3.debris_images[i] = NULL;
    }
    ASSERT_TRUE(g_sf3.debris_images[1] != NULL && g_sf3.debris_images[3] != NULL);
    wildspace_screen_shutdown();
    EXPECT_EQ(N(live), N(mem_test_live()));
}

// SF-1: sysmenu_free: the three chains freed, "sysmenu" unregistered.
UTEST(screen, SF_1_sysmenu_free)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    size_t live = mem_test_live();
    sysmenu_load();
    ASSERT_GT(N(mem_test_live()), N(live));
    sysmenu_free();
    EXPECT_EQ(N(live), N(mem_test_live()));
    // A new panel, which a second sysmenu_free would free.
    g_screen_buttons = btn_load("standard");
    g_panel_last_button = g_screen_buttons;
    g_sf3.nspace_buttons = NULL;
    g_sf3.combat_buttons = NULL;
    size_t after = mem_test_live();
    ASSERT_GT(N(after), N(live));
    shutdown_run_all();
    EXPECT_EQ(N(after), N(mem_test_live()));
}

// SH-1: both handlers run by the registry after the set-up, once.
UTEST(screen, SH_1_handlers)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_lib());
    size_t live = mem_test_live();
    int draw = draw_test_live_blocks();
    hook_on(NULL, 0, NULL);
    wildspace_screen_open();
    ASSERT_TRUE(caplog_write());
    shutdown_run_all();
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(draw), N(draw_test_live_blocks()));
    EXPECT_TRUE(caplog_absent());
    g_save_buffer = mem_alloc("t", 16);
    size_t after = mem_test_live();
    shutdown_run_all();
    EXPECT_EQ(N(after), N(mem_test_live()));
}

// --------------------------------------------------------------------------- GN: game_new

// [DR-1.0.1 #147] CP_147 §4's GN cases: game_new alone on the GN installation (SCRATCH/gn: a
// SHIPS.SHI whose record 1 is the case's, ITEMS.ITM's 11 records, zero offsets) and current game
// (the case's DEFAULT.PTY and PREFS.DAT), g_rand seeded 1234h; GN-8 on the sandbox against
// P4.11's S1.GSF, the save made at once after PLAY GAME.

#ifndef SJ_DECOMP_DIR
#error "SJ_DECOMP_DIR names SJ_decomp's folder (tests/CMakeLists.txt)"
#endif

enum { GN_SEED = 0x1234, S1_SEED = 55544, GN_DRAWS = 300, GN_HULL = 77 };

// Borland's step on a copy of the stream (the test draws nothing from g_rand).
static int16_t ref_rand(uint32_t *seed)
{
    *seed = *seed * 0x015A4E35u + 1u;
    return (int16_t)((*seed >> 16) & 0x7FFFu);
}

// The stream of seed after n draws.
static uint32_t ref_after(uint16_t seed, int n)
{
    uint32_t s = seed;
    for (int i = 0; i < n; i++) {
        (void)ref_rand(&s);
    }
    return s;
}

static int16_t gn_slots[10];
static PARTY gn_party;
static PREFS gn_prefs;
// [DR-1.0.1 #161] The GN ship's helm and maneuver (ship_load's maneuver_base), which the real
// rules read (CP_161 §4).
static uint8_t gn_helm, gn_maneuver;
// [DR-1.0.1 #171] Slot 0's crew in the GN ship's file (GN-9); 0 elsewhere.
static int16_t gn_slot0_crew;

// The default case: slots {1, 2, 0, ...}, a zero party but crew[9]'s id, zero prefs; [DR-1.0.1
// #161] helm 0, maneuver 4.
static void gn_defaults(void)
{
    static const int16_t two_slots[10] = {1, 2, 0, 0, 0, 0, 0, 0, 0, 0};
    memcpy(gn_slots, two_slots, sizeof gn_slots);
    memset(&gn_party, 0, sizeof gn_party);
    gn_party.crew[9].id = 0x0999;
    memset(&gn_prefs, 0, sizeof gn_prefs);
    gn_helm = 0;
    gn_maneuver = 4;
    gn_slot0_crew = 0; // [DR-1.0.1 #171]
}

// The GN installation and current game from gn_slots, gn_party and gn_prefs, [DR-1.0.1 #161] with
// crew_file's DEFAULT.CRW (CP_161 §4), g_rand seeded 1234h, the logging hook set acting with fn.
static bool gn_setup(void (*fn)(const char *name))
{
    if (!exit_setup("gn") || !host_make_dirs(fx.current)) {
        return false;
    }
    SHIP one;
    memset(&one, 0, sizeof one);
    snprintf(one.name, sizeof one.name, "%s", "GN SHIP");
    one.hull_max = GN_HULL;
    one.maneuver = gn_maneuver;
    one.cargo_load = 9;
    one.party = 0x11223344u;
    one.weapons = 0x55667788u;
    // [DR-1.0.1 #150] The air air_replenish replaces (CP_150 §4 GN setup).
    one.tonnage = 40;
    one.air = 777;
    one.air_quality = 2;
    one.helm = gn_helm;
    for (int i = 0; i < 10; i++) {
        one.slots[i].item = gn_slots[i];
    }
    one.slots[0].crew = gn_slot0_crew; // [DR-1.0.1 #171]
    static uint8_t items[11 * ITEM_SIZE];
    for (int k = 0; k < 11; k++) {
        ITEM it;
        memset(&it, 0, sizeof it);
        it.id = (int16_t)(40 + k);
        it.charges = 7;
        world_item_write(&it, items + k * ITEM_SIZE);
    }
    static uint8_t pty[PARTY_SIZE];
    world_party_write(&gn_party, pty);
    uint8_t prefs[PREFS_SIZE];
    world_prefs_write(&gn_prefs, prefs);
    if (!ships_file(&one) || !offsets_files() || !put("ITEMS.ITM", items, sizeof items) ||
        !put_in(fx.current, "DEFAULT.PTY", pty, sizeof pty) ||
        !put_in(fx.current, "PREFS.DAT", prefs, sizeof prefs) || !crew_file(fx.current) ||
        !content_set_installation(fx.game)) {
        return false;
    }
    FilesPlaces places = {NULL, fx.current};
    files_set_places(&places);
    brand_srand(&g_rand, GN_SEED);
    hook_on(NULL, 0, fn);
    return true;
}

// The 8 planets as the original assigns them.
typedef struct GnPlanet {
    int32_t orbit;
    int16_t angle, period, unit, u24, color;
    const char *name;
} GnPlanet;

static const GnPlanet gn_planets[8] = {
    {0x140, 500, 42, 1, 2, 2, "ANADIA"},   {0x280, 300, 6, 2, 7, 10, "COLIAR"},
    {0x500, 350, 9, 2, 5, 9, "TORIL"},     {0x780, 900, 15, 2, 4, 3, "KARPRI"},
    {0xA00, 200, 2, 3, 6, 11, "CHANDOS"},  {0x1900, 600, 10, 3, 5, 10, "GLYTH"},
    {0x1E00, 100, 30, 3, 1, 10, "GARDEN"}, {0x2800, 0, 59, 3, 3, 1, "H'CATHA"}};

// [DR-1.0.1 #159] Each planet's sys after game_new's planet_orbit_advance(i, 1): LDIV(orbit x
// fix_sin / fix_cos(angle + 1), 1000h), truncating (CP_159 C-4, D-13).
static const int32_t gn_planet_sys[8][2] = {{21, -319},    {615, -174}, {1068, -704},
                                            {-1315, 1398}, {2415, 847}, {-3323, -5468},
                                            {4460, 6251},  {62, 10240}};

// GN-1: the World's values: the ship's object at TORIL, the 8 planets, "None", the song, the
// speed frame, the view rectangle, the sprite top, GD:RL-10's spawn chance and debris, the debris,
// the small arms, the GUI's colours, the ship from record 1 with AD-3's far pointers.
UTEST(screen, GN_1_world)
{
    gn_defaults();
    ASSERT_TRUE(gn_setup(NULL));
    game_new();
    const WorldDgroup *d = &g_world.dgroup;
    const SF3_GAME *game = &g_world.game;
    const SPACE_OBJECT *o = &d->ship_obj;
    EXPECT_EQ(N(0), N(o->pos.x));
    EXPECT_EQ(N(0), N(o->pos.y));
    EXPECT_EQ(N(0), N(o->pos.cell_x));
    EXPECT_EQ(N(-200), N(o->pos.cell_y));
    EXPECT_EQ(N(1068), N(o->pos.sys_x));
    EXPECT_EQ(N(-704), N(o->pos.sys_y));
    EXPECT_EQ(N(0), N(o->speed));
    EXPECT_EQ(N(0x200), N(o->heading));
    EXPECT_EQ(N(0), N(o->spelljamming));
    EXPECT_EQ(N(0), N(o->alt));
    EXPECT_EQ(N(2000), N(o->size));
    EXPECT_EQ(N(0), N(o->view));
    EXPECT_EQ(N(0), N(o->kind));
    EXPECT_EQ(N(0), N(o->active));
    EXPECT_EQ(N(8), N(d->planet_count));
    for (int p = 0; p < 8; p++) {
        const PLANET *pl = &d->planets[p];
        const GnPlanet *w = &gn_planets[p];
        EXPECT_EQ(N(p), N(pl->index));
        EXPECT_EQ(N(w->orbit), N(pl->orbit));
        // [DR-1.0.1 #159] One orbit step each, the orbit date the clock's (CP_159 D-13).
        EXPECT_EQ(N(w->angle + 1), N(pl->angle));
        EXPECT_EQ(N(w->period), N(pl->period));
        EXPECT_EQ(N(w->unit), N(pl->period_unit));
        EXPECT_EQ(N(w->u24), N(pl->unknown_24));
        EXPECT_EQ(N(w->color), N(pl->color));
        EXPECT_EQ(N(gn_planet_sys[p][0]), N(pl->pos.sys_x));
        EXPECT_EQ(N(gn_planet_sys[p][1]), N(pl->pos.sys_y));
        EXPECT_EQ(N(1), N(pl->orbit_frame));
        char name[20];
        memset(name, 0, sizeof name);
        memcpy(name, w->name, strlen(w->name));
        EXPECT_EQ(0, memcmp(name, pl->name, sizeof name));
    }
    EXPECT_STREQ("H'CATHA", d->planets[7].name);
    char dest[90];
    memset(dest, 0, sizeof dest);
    memcpy(dest, "None", 4);
    EXPECT_EQ(0, memcmp(dest, d->destination_name, sizeof dest));
    EXPECT_EQ(N(1), N(d->travel_song));
    EXPECT_EQ(N(100000), N(game->speed_frame));
    EXPECT_EQ(N(8), N(g_view_rect.x1));
    EXPECT_EQ(N(7), N(g_view_rect.y1));
    EXPECT_EQ(N(0xA7), N(g_view_rect.x2));
    EXPECT_EQ(N(0x8E), N(g_view_rect.y2));
    EXPECT_EQ(N(0x44), N(d->enemy_sprite_top));
    EXPECT_EQ(N(5), N(d->spawn_chance));
    EXPECT_EQ(N(4), N(d->debris_max));
    EXPECT_EQ(N(1), N(d->debris[0].kind));
    EXPECT_EQ(N(0), N(d->debris[0].view));
    EXPECT_EQ(N(1), N(d->debris[11].kind));
    EXPECT_EQ(N(0), N(d->debris[11].view));
    EXPECT_EQ(N(1), N(game->small_arms_ready));
    EXPECT_EQ(N(1), N(game->enemy_small_arms_ready));
    EXPECT_EQ(N(0x24), N(g_gui_color_light));
    EXPECT_EQ(N(0x27), N(g_gui_color_face));
    EXPECT_EQ(N(0x3E), N(g_gui_color_dark));
    const SHIP *ship = &game->ship;
    EXPECT_EQ(N(5), N(ship->cargo_load));
    EXPECT_EQ(N(GN_HULL), N(ship->hull));
    EXPECT_STREQ("GN SHIP", ship->name);
    EXPECT_EQ(N(0x36E28B43u), N(ship->party));
    EXPECT_EQ(N(0x68A003D6u), N(ship->weapons));
    EXPECT_TRUE(ship->weapons_items == game->weapons);
    EXPECT_EQ(N(2), N(game->weapon_count));
    EXPECT_EQ(N(41), N(game->weapons[0].id));
    EXPECT_EQ(N(42), N(game->weapons[1].id));
}

// GN-2: dgroup and game zeroed before the values, the owners OWNER_NONE; heading_dot,
// nav_blink_tick and enemy_crew kept. [DR-1.0.1 #173] The enemy crew table zeroed, all 144 entries
// (TA-1.0.1.6 §4.5; CP_173 §4).
UTEST(screen, GN_2_zeroed)
{
    gn_defaults();
    ASSERT_TRUE(gn_setup(NULL));
    memset(&g_world.dgroup, 0xA5, sizeof g_world.dgroup);
    memset(&g_world.game, 0xA5, sizeof g_world.game);
    for (int i = 0; i < 6; i++) {
        g_world.owners.port[i] = (uint16_t)(0x5A00 + i);
        for (int j = 0; j < 10; j++) {
            g_world.owners.building[i][j] = (uint16_t)(0x6000 + i * 10 + j);
        }
    }
    g_world.heading_dot.x = 0x1111;
    g_world.heading_dot.y = 0x2222;
    g_world.nav_blink_tick = 0x33334444u;
    g_world.enemy_crew.enemy_save_part[0] = 0x55;
    g_world.enemy_crew.enemy_crew_count = 0x0666;
    g_world.enemy_crew.enemy_gold = 0x7777;
    g_world.enemy_crew.unknown_6ad7 = 0x88;
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) { // [DR-1.0.1 #173]
        g_world.enemy_crew_hp[i] = (int16_t)(0x7000 + i);
    }
    game_new();
    const WorldDgroup *d = &g_world.dgroup;
    const SF3_GAME *game = &g_world.game;
    const INPUT_EVENT *e = &d->wild_event;
    EXPECT_EQ(N(0), N(e->x | e->y | e->sec | e->ms | e->shift | e->scan | e->code | e->type));
    EXPECT_EQ(N(0), N(d->story_stage));
    EXPECT_EQ(N(0), N(d->year));
    EXPECT_EQ(N(0), N(d->route[1].sys_y));
    EXPECT_EQ(N(0), N(d->combat_state));
    EXPECT_EQ(N(0), N(d->fast_travel));
    EXPECT_EQ(N(0), N(game->eta_hours));
    EXPECT_EQ(N(0), N(game->crew_hp[119]));
    EXPECT_EQ(N(0), N(game->enemy.hull_max));
    EXPECT_EQ(N(0), N(game->mission.chance));
    EXPECT_EQ(N(0), N(game->enemy_avg_level));
    EXPECT_TRUE(game->enemy.weapons_items == NULL);
    EXPECT_EQ(N(OWNER_NONE), N(g_world.owners.port[0]));
    EXPECT_EQ(N(OWNER_NONE), N(g_world.owners.port[5]));
    EXPECT_EQ(N(OWNER_NONE), N(g_world.owners.building[0][0]));
    EXPECT_EQ(N(OWNER_NONE), N(g_world.owners.building[5][9]));
    EXPECT_EQ(N(0x1111), N(g_world.heading_dot.x));
    EXPECT_EQ(N(0x2222), N(g_world.heading_dot.y));
    EXPECT_EQ(N(0x33334444u), N(g_world.nav_blink_tick));
    EXPECT_EQ(N(0x55), N(g_world.enemy_crew.enemy_save_part[0]));
    EXPECT_EQ(N(0x0666), N(g_world.enemy_crew.enemy_crew_count));
    EXPECT_EQ(N(0x7777), N(g_world.enemy_crew.enemy_gold));
    EXPECT_EQ(N(0x88), N(g_world.enemy_crew.unknown_6ad7));
    // [DR-1.0.1 #173]
    EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[0]));
    EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[119]));
    EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[120]));
    EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[143]));
    int nonzero = 0;
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        nonzero += g_world.enemy_crew_hp[i] != 0;
    }
    EXPECT_EQ(N(0), N(nonzero));
}

// GN-3: [DR-1.0.1 #161] no stub, and the values read after game_new, game_new's callees all
// ported (CP_161 §4). [DR-1.0.1 #150] Mode 0's rate and one tick (frame 1, no second), so the
// wages date 0; the air 40 x 106 / 8 = 530 and good from the census's crew_alive 8 (crew_file's
// sailors) (CP_150 D-8). [DR-1.0.1 #159] The planets advanced once each (CP_159 C-4, D-13): 0
// (orbit 320) at angle 501, sys (21, -319), 7 (10240) at 1, (62, 10240), their orbit date the
// clock's, frame 1.
UTEST(screen, GN_3_order)
{
    gn_defaults();
    gn_party.unknown_00 = 0x4321;
    ASSERT_TRUE(gn_setup(NULL));
    g_world.dgroup.travel_song = 9;
    game_new();
    EXPECT_TRUE(log_is(NULL, NULL, 0));
    const WorldDgroup *d = &g_world.dgroup;
    char dest[8];
    memcpy(dest, d->destination_name, sizeof dest);
    dest[7] = '\0';
    EXPECT_STREQ("None", dest);
    EXPECT_EQ(N(0), N(g_world.game.wages_year));
    EXPECT_EQ(N(0), N(g_world.game.wages_day));
    EXPECT_EQ(N(19), N(d->clock_steps));
    EXPECT_EQ(N(1), N(d->clock_seconds));
    EXPECT_EQ(N(1), N(d->frame_count));
    EXPECT_EQ(N(0), N(d->second));
    EXPECT_EQ(N(501), N(d->planets[0].angle));
    EXPECT_EQ(N(21), N(d->planets[0].pos.sys_x));
    EXPECT_EQ(N(-319), N(d->planets[0].pos.sys_y));
    EXPECT_EQ(N(1), N(d->planets[0].orbit_frame));
    EXPECT_EQ(N(1), N(d->planets[7].angle));
    EXPECT_EQ(N(62), N(d->planets[7].pos.sys_x));
    EXPECT_EQ(N(10240), N(d->planets[7].pos.sys_y));
    EXPECT_EQ(N(1), N(d->planets[7].orbit_frame));
    EXPECT_EQ(N(0x0999), N(g_party.crew[9].id));
    EXPECT_EQ(N(0), N(g_party.unknown_00));
    EXPECT_EQ(N(2), N(g_world.game.weapon_count));
    EXPECT_EQ(N(8), N(g_party.crew_alive));
    EXPECT_EQ(N(530), N(g_world.game.ship.air));
    EXPECT_EQ(N(0), N(g_world.game.ship.air_quality));
    EXPECT_EQ(N(100), N(d->stars[99].pos.x));
    EXPECT_GE(N(d->stars[99].color), N(0x10));
    EXPECT_EQ(N(ref_after(GN_SEED, GN_DRAWS)), N(g_rand.seed));
}

// GN-4: the empty bridge positions 0, 2 and 5 take crew[i]'s THAC0, level and id (low bytes); 1,
// 3 and 4 (21h, FFh, 01h) keep the file's; nothing past position 5 is written.
UTEST(screen, GN_4_bridge)
{
    gn_defaults();
    gn_party.unknown_00 = 0x1234;
    for (int i = 0; i < 10; i++) {
        gn_party.crew[i].id = (int16_t)(0x0100 + 11 + i);
        gn_party.crew[i].thac0 = (int16_t)(0x0100 + 20 - i);
        gn_party.crew[i].level = (uint8_t)(3 + i);
    }
    static const uint8_t positions[6] = {0, 0x21, 0, 0xFF, 0x01, 0};
    for (int i = 0; i < 6; i++) {
        gn_party.crew_positions[i] = positions[i];
        gn_party.position_level[i] = (uint8_t)(0xC0 + i);
        gn_party.position_thac0[i] = (uint8_t)(0xD0 + i);
    }
    gn_party.avg_level = 0;
    ASSERT_TRUE(gn_setup(NULL));
    game_new();
    EXPECT_EQ(N(0), N(g_party.unknown_00));
    for (int i = 0; i < 6; i++) {
        if (positions[i] == 0) {
            EXPECT_EQ(N(0x14 - i), N(g_party.position_thac0[i]));
            EXPECT_EQ(N(3 + i), N(g_party.position_level[i]));
            EXPECT_EQ(N(0x0B + i), N(g_party.crew_positions[i]));
        } else {
            EXPECT_EQ(N(0xD0 + i), N(g_party.position_thac0[i]));
            EXPECT_EQ(N(0xC0 + i), N(g_party.position_level[i]));
            EXPECT_EQ(N(positions[i]), N(g_party.crew_positions[i]));
        }
    }
    EXPECT_EQ(N(0x0B + 5), N(g_party.crew_positions[5]));
    EXPECT_EQ(N(0), N(g_party.avg_level));
    for (int i = 6; i < 10; i++) {
        EXPECT_EQ(N(0x0100 + 11 + i), N(g_party.crew[i].id));
        EXPECT_EQ(N(0x0100 + 20 - i), N(g_party.crew[i].thac0));
        EXPECT_EQ(N(3 + i), N(g_party.crew[i].level));
    }
}

// GN-5: the leading weapons with an id are counted, each one's charges 1: (a) up to the empty
// fourth slot, the fifth untouched; (b) all ten.
UTEST(screen, GN_5_weapons)
{
    gn_defaults();
    static const int16_t gap[10] = {1, 2, 3, 0, 4, 0, 0, 0, 0, 0};
    memcpy(gn_slots, gap, sizeof gn_slots);
    ASSERT_TRUE(gn_setup(NULL));
    game_new();
    const SF3_GAME *game = &g_world.game;
    EXPECT_EQ(N(3), N(game->weapon_count));
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(N(41 + i), N(game->weapons[i].id));
        EXPECT_EQ(N(1), N(game->weapons[i].charges));
    }
    EXPECT_EQ(N(0), N(game->weapons[3].id));
    EXPECT_EQ(N(44), N(game->weapons[4].id));
    EXPECT_EQ(N(7), N(game->weapons[4].charges));

    gn_defaults();
    for (int i = 0; i < 10; i++) {
        gn_slots[i] = (int16_t)(i + 1);
    }
    ASSERT_TRUE(gn_setup(NULL));
    game_new();
    EXPECT_EQ(N(10), N(game->weapon_count));
    EXPECT_EQ(N(50), N(game->weapons[9].id));
    EXPECT_EQ(N(1), N(game->weapons[9].charges));
}

// GN-6: the speed and maneuver rules on the difficulty at entry (EASY: a speed below 8, signed,
// raised to 8; the maneuver 0), the reverse limit the speed below 3 (signed), else 2; then g_prefs
// PREFS.DAT's, whose difficulty is the other one. [DR-1.0.1 #161] The real rules (CP_161 §4): the
// GN ship's helm 2 gives the helmsman's level / 2 (DEFAULT.PTY: bridge position 2 filled at the
// row's level), its crew_min 0 the maneuver_base 3 (ship_load's, from the file's maneuver) (the
// signed FFh and FEh rows went: the rules give 0-127 only, R-2).
UTEST(screen, GN_6_rules)
{
    static const struct {
        int16_t entry;
        uint8_t level, want_speed, want_maneuver;
        int16_t want_reverse;
    } rows[7] = {{0, 14, 8, 0, 2}, {0, 16, 8, 0, 2}, {0, 18, 9, 0, 2}, {1, 14, 7, 3, 2},
                 {1, 6, 3, 3, 2},  {1, 4, 2, 3, 2},  {1, 2, 1, 3, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        gn_defaults();
        gn_helm = 2;
        gn_maneuver = 3;
        gn_party.crew_positions[2] = 3;
        gn_party.position_level[2] = rows[i].level;
        gn_prefs.music = 1;
        gn_prefs.sound = 0;
        gn_prefs.button_anims = 1;
        gn_prefs.hp_bars = 1;
        gn_prefs.difficulty = (int16_t)(rows[i].entry == 0 ? 1 : 0);
        gn_prefs.combat_delay = 3;
        ASSERT_TRUE(gn_setup(NULL));
        g_prefs.difficulty = rows[i].entry;
        game_new();
        EXPECT_EQ(N(rows[i].want_speed), N(g_world.game.ship.speed));
        EXPECT_EQ(N(rows[i].want_maneuver), N(g_world.game.ship.maneuver));
        EXPECT_EQ(N(rows[i].want_reverse), N(g_world.dgroup.reverse_speed_max));
        EXPECT_EQ(N(1), N(g_prefs.music));
        EXPECT_EQ(N(0), N(g_prefs.sound));
        EXPECT_EQ(N(1), N(g_prefs.button_anims));
        EXPECT_EQ(N(1), N(g_prefs.hp_bars));
        EXPECT_EQ(N(gn_prefs.difficulty), N(g_prefs.difficulty));
        EXPECT_EQ(N(3), N(g_prefs.combat_delay));
    }
}

// [DR-1.0.1 #171] GN-9: game_new's ship_crew_update(0) after the census (TA-1.0.1.6 §4.5; the
// audit's DEL-5f202210): slot 0's weapon (item 1) needs 10 crew, the census gives the 8 sailors
// as gunners (no officer alive, no position filled, crew_min 0), so the shortfall of 2 takes two
// rounds from slot 0: its timer 2 + 2 = 4 (sf3_crew.c's TIMER_SHORT), slot 1's (no crew) 0.
UTEST(screen, GN_9_weapon_timers)
{
    gn_defaults();
    gn_slot0_crew = 10;
    bool set = gn_setup(NULL);
    gn_slot0_crew = 0;
    ASSERT_TRUE(set);
    game_new();
    EXPECT_EQ(N(8), N(g_party.gunners));
    EXPECT_EQ(N(4), N(g_world.game.weapon_timers[0]));
    EXPECT_EQ(N(0), N(g_world.game.weapon_timers[1]));
}

// GN-7: the 100 stars from seed 1234h, each equal to a reference of Borland's stream, the port's
// fix_sin and fix_cos and GD:RL-8's formula (a signed division truncating toward zero); the
// stream 300 draws on.
UTEST(screen, GN_7_stars)
{
    gn_defaults();
    ASSERT_TRUE(gn_setup(NULL));
    game_new();
    uint32_t s = GN_SEED;
    int bad = 0;
    int negative = 0;
    for (int i = 0; i < 100; i++) {
        const SPACE_STAR *st = &g_world.dgroup.stars[i];
        int16_t r = ref_rand(&s);
        int16_t angle = (int16_t)(((int32_t)r << 10) / 0x8000);
        int32_t sx = (int32_t)fix_sin(angle) * 24999 / 0x1000;
        int32_t sy = (int32_t)fix_cos(angle) * 24999 / 0x1000;
        int16_t y = (int16_t)((int32_t)ref_rand(&s) * 0x88 / 0x8000);
        int16_t color = (int16_t)(((int32_t)ref_rand(&s) << 4) / 0x8000 + 0x10);
        negative += sx < 0 ? 1 : 0;
        bool ok = st->pos.x == 100 && st->pos.y == 1000 && st->pos.cell_x == 0 &&
                  st->pos.cell_y == 0 && st->pos.sys_x == sx && st->pos.sys_y == sy && st->y == y &&
                  st->color == color;
        if (!ok) {
            bad++;
            fprintf(stderr, "star %d: sys %ld %ld y %d colour %d, want %ld %ld %d %d\n", i,
                    (long)st->pos.sys_x, (long)st->pos.sys_y, st->y, st->color, (long)sx, (long)sy,
                    y, color);
        }
        if (i == 99) {
            EXPECT_EQ(N(sx), N(st->pos.sys_x));
            EXPECT_EQ(N(color), N(st->color));
        }
    }
    EXPECT_EQ(N(0), N(bad));
    EXPECT_GT(N(negative), N(0));
    EXPECT_EQ(N(s), N(g_rand.seed));
}

// The bytes a[off, off + n) equal b's; the first difference on stderr if not.
static bool same_bytes(const uint8_t *a, const uint8_t *b, size_t off, size_t n, const char *what)
{
    for (size_t i = 0; i < n; i++) {
        if (a[off + i] != b[off + i]) {
            fprintf(stderr, "%s: +%zX is %02X, S1.GSF %02X\n", what, off + i, a[off + i],
                    b[off + i]);
            return false;
        }
    }
    return true;
}

// The .GSF offsets GN-8 compares (SJ_decomp docs/formats/GSF.md; TA-1.0.1.5 §4.2).
enum {
    GSF_SHIP_OBJ = 0x92,
    GSF_PLANETS = 0xEA,
    GSF_STARS = 0x55A,
    GSF_DESTINATION = 0x1FC0,
    GSF_GAME = 0x203F,
    GSF_SHIP = GSF_GAME + 0x54,
    GSF_WEAPONS = GSF_GAME + 0x3D2
};

// [DR-1.0.1 #161] The file from (host's block) saved into dir under name; false when either fails.
static bool copy_in(const char *from, const char *dir, const char *name)
{
    size_t n = 0;
    uint8_t *b = host_load_file(from, &n);
    bool ok = b != NULL && put_in(dir, name, b, n);
    host_free(b);
    return ok;
}

// GN-8: the sandbox's new game on seed 55544, with no DEFAULT.NAM and difficulty 0 at entry, as
// P4.11's S1.GSF: the stars, the ship's object, "None", the weapons, the planets' fixed fields and
// the World's values; the stream 300 draws on. [DR-1.0.1 #159] The planets whole, their 608 bytes
// after game_new's eight planet_orbit_advance (CP_159 D-13). [DR-1.0.1 #150] The ship's air (+06);
// the air's date and the rate S1's; then S1's 994 further ticks give its clock (CP_150 C-5, D-8).
// [DR-1.0.1 #161] The current game is s0_captain's DEFAULT.PTY, the party S1 was made from, with
// the sandbox's DEFAULT.CRW, DEFAULT.PIM (S1's) and PREFS.DAT; the real census and rules give the
// ship whole (its crew 40, maneuver 0, speed 8), the crew hit-point table (+1F2-+3D1), the weapon
// timers (+1362-+136B), the archers (+139E) and crew_attack, crew_damage and crew_ac
// (+13A9-+13AB) as S1.GSF's, and the party as S1.PTY whole (CP_161 §4).
UTEST(screen, GN_8_s1)
{
    SANDBOX_CASE();
    size_t n = 0;
    uint8_t *s1 = host_load_file(SJ_DECOMP_DIR "/traces/p411/s1/S1.GSF", &n);
    if (s1 == NULL) {
        UTEST_SKIP("SJ_decomp's traces/p411/s1/S1.GSF is missing: the case needs P4.11's save");
    }
    ASSERT_EQ(N(WORLD_GSF_SIZE), N(n));
    size_t pty_n = 0;
    uint8_t *pty = host_load_file(SJ_DECOMP_DIR "/traces/p411/s1/S1.PTY", &pty_n);
    if (pty == NULL) {
        host_free(s1);
        UTEST_SKIP("SJ_decomp's traces/p411/s1/S1.PTY is missing: the case needs P4.11's party");
    }
    ASSERT_EQ(N(PARTY_SIZE), N(pty_n));
    ASSERT_TRUE(sandbox(true));
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/gn8/current", SCRATCH);
    ASSERT_TRUE(host_remove_tree(dir));
    ASSERT_TRUE(host_make_dirs(dir));
    ASSERT_TRUE(copy_in(SJ_DECOMP_DIR "/traces/p411/s0_captain/DEFAULT.PTY", dir, "DEFAULT.PTY"));
    static const char *const files[3] = {"DEFAULT.CRW", "DEFAULT.PIM", "PREFS.DAT"};
    for (size_t i = 0; i < COUNT(files); i++) {
        char from[PATH_LEN];
        snprintf(from, sizeof from, "%s/%s", game_dir(), files[i]);
        ASSERT_TRUE(copy_in(from, dir, files[i]));
    }
    FilesPlaces places = {NULL, dir};
    files_set_places(&places);
    g_prefs.difficulty = 0;
    brand_srand(&g_rand, S1_SEED);
    hook_on(NULL, 0, NULL);
    game_new();
    EXPECT_TRUE(log_is(NULL, NULL, 0));
    static uint8_t out[WORLD_GSF_SIZE];
    world_gsf_write(&g_world, out);
    EXPECT_TRUE(same_bytes(out, s1, GSF_STARS, 100 * 28, "stars"));
    EXPECT_TRUE(same_bytes(out, s1, GSF_SHIP_OBJ, 44, "ship_obj"));
    EXPECT_TRUE(same_bytes(out, s1, GSF_DESTINATION, 90, "destination_name"));
    EXPECT_TRUE(same_bytes(out, s1, GSF_SHIP, SHIP_SIZE, "ship"));
    EXPECT_TRUE(same_bytes(out, s1, GSF_WEAPONS, 10 * ITEM_SIZE, "weapons"));
    EXPECT_TRUE(same_bytes(out, s1, GSF_PLANETS, 8 * 0x4C, "planets"));
    EXPECT_TRUE(same_bytes(out, s1, GSF_GAME + 0x1F2, 0x3D2 - 0x1F2, "crew_hp"));
    EXPECT_TRUE(same_bytes(out, s1, GSF_GAME + 0x1362, 10, "weapon_timers"));
    EXPECT_TRUE(same_bytes(out, s1, GSF_GAME + 0x139E, 1, "archers"));
    EXPECT_TRUE(same_bytes(out, s1, GSF_GAME + 0x13A9, 3, "crew_attack"));
    EXPECT_EQ(N(40), N(g_world.game.ship.crew));
    EXPECT_EQ(N(42), N(g_world.game.crew_hp[0]));
    EXPECT_EQ(N(19), N(g_world.game.crew_hp[39]));
    static uint8_t party[PARTY_SIZE];
    world_party_write(&g_party, party);
    EXPECT_TRUE(same_bytes(party, pty, 0, PARTY_SIZE, "party"));
    host_free(pty);
    static World want;
    world_gsf_read(s1, &want);
    const WorldDgroup *d = &g_world.dgroup;
    const WorldDgroup *w = &want.dgroup;
    EXPECT_EQ(N(w->travel_song), N(d->travel_song));
    EXPECT_EQ(N(w->planet_count), N(d->planet_count));
    EXPECT_EQ(N(w->debris_max), N(d->debris_max));
    EXPECT_EQ(N(w->spawn_chance), N(d->spawn_chance));
    EXPECT_EQ(N(w->enemy_sprite_top), N(d->enemy_sprite_top));
    EXPECT_EQ(N(w->reverse_speed_max), N(d->reverse_speed_max));
    for (int i = 0; i < 12; i++) {
        EXPECT_EQ(N(w->debris[i].kind), N(d->debris[i].kind));
    }
    const SF3_GAME *ga = &g_world.game;
    const SF3_GAME *gb = &want.game;
    EXPECT_EQ(N(gb->wages_year), N(ga->wages_year));
    EXPECT_EQ(N(gb->wages_day), N(ga->wages_day));
    EXPECT_EQ(N(gb->speed_frame), N(ga->speed_frame));
    EXPECT_EQ(N(gb->weapon_count), N(ga->weapon_count));
    EXPECT_EQ(N(gb->small_arms_ready), N(ga->small_arms_ready));
    EXPECT_EQ(N(gb->enemy_small_arms_ready), N(ga->enemy_small_arms_ready));
    EXPECT_EQ(N(ref_after(S1_SEED, GN_DRAWS)), N(g_rand.seed));
    // [DR-1.0.1 #150] The air's date and the rate, then the clock after S1's further ticks.
    EXPECT_EQ(N(gb->air_year), N(ga->air_year));
    EXPECT_EQ(N(gb->air_day), N(ga->air_day));
    EXPECT_EQ(N(w->clock_steps), N(d->clock_steps));
    EXPECT_EQ(N(w->clock_seconds), N(d->clock_seconds));
    EXPECT_EQ(N(1), N(d->frame_count));
    for (int i = 0; i < 994; i++) {
        game_clock_tick();
    }
    EXPECT_EQ(N(w->frame_count), N(d->frame_count));
    EXPECT_EQ(N(w->second), N(d->second));
    EXPECT_EQ(N(w->minute), N(d->minute));
    EXPECT_EQ(N(w->hour), N(d->hour));
    EXPECT_EQ(N(w->day), N(d->day));
    EXPECT_EQ(N(w->year), N(d->year));
    EXPECT_EQ(N(995), N(d->frame_count));
    EXPECT_EQ(N(52), N(d->second));
    host_free(s1);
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

// TRC-1: SM-1 then the registry's handlers, traced: the ten originals once each in the original's
// order, the port-only space_calendar_init with no row; the seed drawn by sf3_main, then
// ([DR-1.0.1 #147] CP_147 §4) exactly game_new's 300 draws and no other. [DR-1.0.1 #148]
// apply_start_mode's row between game_loop and sysmenu_free: eleven (CP_148 D-8). [DR-1.0.1 #150]
// clock_set_rate, game_clock_tick and air_replenish between game_new and sysmenu_load: fourteen; no
// air_daily_update row, since game_new's tick carries nothing (CP_150 D-8). [DR-1.0.1 #151]
// wildspace_tick's row between game_loop and apply_start_mode, its calls the count of ticks, 1-5,
// so that no step runs and game_clock_tick keeps its one call: fifteen (CP_151 D-5). [DR-1.0.1
// #152] wildspace_view_frame's row between wildspace_tick and apply_start_mode, one call: sixteen;
// its draw rows one, or two when the log shows debris_spawn (CP_152 D-8). [DR-1.0.1 #153]
// travel_day_update's row between wildspace_view_frame and apply_start_mode, one call (the frame's
// CALENDAR_DAY), no draw row of it (encounter_day is the day): seventeen (CP_153 D-7). [DR-1.0.1
// #159] planet_orbit_advance (8 calls) between game_clock_tick and air_replenish, the frame's
// ship_collision_test (1) and its ship_at_planet (8) between travel_day_update and
// apply_start_mode, and apply_start_mode's helm_idle (1) before sysmenu_free: twenty-one (CP_159
// D-13). [DR-1.0.1 #161] crew_census (1) and its char_update_thac0 (crew_current's 8 sailors)
// between planet_orbit_advance and air_replenish, then ship_speed_update and ship_crew_update (2
// each: game_new's and the set-up's, the sandbox ship's helm drawing nothing) before sysmenu_load:
// twenty-five (CP_161 §4). [DR-1.0.1 #162] combat_arcs_update (1) between wildspace_view_frame and
// travel_day_update, then view_draw_star (100), view_project_sun (1), view_project_object (2: the
// sun and TORIL, in the ship's square) and view_project_planet (8) before ship_collision_test:
// thirty (CP_162 §4). [DR-1.0.1 #163] The quit lets the frame run on past the anchor:
// space_dust_draw (1) after view_project_planet, debris_bounce_update, status_panel_draw and
// speed_text (1 each) after ship_at_planet, and view_frame_draw (1) between apply_start_mode and
// helm_idle: thirty-five; when the run spawned (debris 0 in view at the anchor), debris_spawn's
// row and space_object_move's after combat_arcs_update, view_project_nearby's and
// view_sort_insert's after space_dust_draw (view_project_object 3), and debris_spawn's 5 draw rows
// beside the frame's 2 (CP_163 D-5). [DR-1.0.1 #164] shot_impacts_update (1) between
// debris_bounce_update and status_panel_draw: thirty-six; anchor_update and space_pos_within have
// no row (CP_164 D-5). [DR-1.0.1 #229] space_pos_within's row (1, the anchor's shot) after
// shot_impacts_update, then the line's textwin_print and textwin_print_line (2 each: the line and
// apply_start_mode's clear of the text window): thirty-nine (CP_229 §4 SC).
static bool trc_spawned;

static void trc_extra(const char *name)
{
    if (is(name, FRAME)) {
        trc_spawned = g_world.dgroup.debris[0].view != 0;
    }
}

UTEST(screen_trace, TRC_1_functions)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox(true));
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trc1/trace", SCRATCH);
    ASSERT_TRUE(host_remove_tree(dir));
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    trc_spawned = false;
    hook_on(FRAME, 1, trc_extra);
    sf3_main(3);
    shutdown_run_all();
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[43] = {"sf3_main",
                                          "game_run",
                                          "wildspace_screen_open",
                                          "wildspace_screen_init",
                                          "game_new",
                                          "clock_set_rate",
                                          "game_clock_tick",
                                          "planet_orbit_advance",
                                          "crew_census",
                                          "char_update_thac0",
                                          "air_replenish",
                                          "ship_speed_update",
                                          "ship_crew_update",
                                          "sysmenu_load",
                                          "screen_buttons_show",
                                          "game_loop",
                                          "wildspace_tick",
                                          "wildspace_view_frame",
                                          "combat_arcs_update",
                                          "debris_spawn",
                                          "space_object_move",
                                          "travel_day_update",
                                          "view_draw_star",
                                          "view_project_sun",
                                          "view_project_object",
                                          "view_project_planet",
                                          "space_dust_draw",
                                          "view_project_nearby",
                                          "view_sort_insert",
                                          "ship_collision_test",
                                          "ship_at_planet",
                                          "debris_bounce_update",
                                          "shot_impacts_update",
                                          "space_pos_within",   // [DR-1.0.1 #229]
                                          "textwin_print",      // [DR-1.0.1 #229]
                                          "textwin_print_line", // [DR-1.0.1 #229]
                                          "status_panel_draw",
                                          "speed_text",
                                          "apply_start_mode",
                                          "view_frame_draw",
                                          "helm_idle",
                                          "sysmenu_free",
                                          "wildspace_screen_shutdown"};
    long prev = 0;
    for (size_t i = 0; i < COUNT(order); i++) {
        long calls = 0;
        long rank = 0;
        // [DR-1.0.1 #163] The spawn's rows only when the run spawned (CP_163 D-5).
        bool spawn_row = is(order[i], "debris_spawn") || is(order[i], "space_object_move") ||
                         is(order[i], "view_project_nearby") || is(order[i], "view_sort_insert");
        if (spawn_row && !trc_spawned) {
            EXPECT_FALSE(trace_row(text, order[i], &calls, &rank));
            continue;
        }
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        if (is(order[i], "wildspace_tick")) {
            EXPECT_EQ(N(g_world.dgroup.wild_tick_count), N(calls));
            EXPECT_GE(N(calls), N(1));
            EXPECT_LE(N(calls), N(5));
        } else if (is(order[i], "planet_orbit_advance") || is(order[i], "ship_at_planet") ||
                   is(order[i], "char_update_thac0") || is(order[i], "view_project_planet")) {
            // [DR-1.0.1 #161] The census's 8 sailors (CP_161 §4); [DR-1.0.1 #162]
            // view_project_planet once for each of game_new's 8 planets (CP_162 §4).
            EXPECT_EQ(N(8), N(calls));
        } else if (is(order[i], "view_draw_star")) {
            // [DR-1.0.1 #162] The 100 stars (CP_162 §4).
            EXPECT_EQ(N(100), N(calls));
        } else if (is(order[i], "view_project_object")) {
            // [DR-1.0.1 #162] The sun and TORIL in the ship's square (CP_162 §4); [DR-1.0.1 #163]
            // and the spawned debris (CP_163 D-5).
            EXPECT_EQ(N(trc_spawned ? 3 : 2), N(calls));
        } else if (is(order[i], "ship_speed_update") || is(order[i], "ship_crew_update") ||
                   is(order[i], "textwin_print") || is(order[i], "textwin_print_line")) {
            // [DR-1.0.1 #161] game_new's and the set-up's (CP_161 §4); [DR-1.0.1 #229] the
            // anchor's line and apply_start_mode's clear (CP_229 §4 SC).
            EXPECT_EQ(N(2), N(calls));
        } else {
            EXPECT_EQ(N(1), N(calls));
        }
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    long calls = 0;
    long rank = 0;
    EXPECT_FALSE(trace_row(text, "space_calendar_init", &calls, &rank));
    EXPECT_FALSE(trace_row(text, "air_daily_update", &calls, &rank));
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(strstr(text, "0\tseed\tsf3_main\t") != NULL);
    // Line by line: after the seed row, 300 rows of game_new's draws; [DR-1.0.1 #152] the frame's;
    // no other draw row.
    static const char seed_row[] = "0\tseed\tsf3_main\t";
    static const char draw_new[] = "0\tdraw\tgame_new\t";
    static const char draw_frame[] = "0\tdraw\twildspace_view_frame\t";
    static const char draw_spawn[] = "0\tdraw\tdebris_spawn\t"; // [DR-1.0.1 #163]
    bool seeded = false;
    long draws_new = 0;
    long draws_frame = 0;
    long draws_spawn = 0;
    long others = 0;
    for (const char *line = text; line != NULL && *line != '\0';) {
        const char *end = strchr(line, '\n');
        const char *draw = strstr(line, "\tdraw\t");
        if (strncmp(line, seed_row, sizeof seed_row - 1) == 0) {
            seeded = true;
        } else if (strncmp(line, draw_new, sizeof draw_new - 1) == 0 && seeded) {
            draws_new++;
        } else if (strncmp(line, draw_frame, sizeof draw_frame - 1) == 0 && seeded) {
            draws_frame++;
        } else if (strncmp(line, draw_spawn, sizeof draw_spawn - 1) == 0 && seeded) {
            draws_spawn++;
        } else if (draw != NULL && (end == NULL || draw < end)) {
            others++;
        }
        line = end != NULL ? end + 1 : NULL;
    }
    EXPECT_TRUE(seeded);
    EXPECT_EQ(N(300), N(draws_new));
    EXPECT_EQ(N(trc_spawned ? 2 : 1), N(draws_frame));
    EXPECT_EQ(N(trc_spawned ? 5 : 0), N(draws_spawn));
    EXPECT_EQ(N(0), N(others));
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
        fprintf(stderr, "test_space_screen: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
