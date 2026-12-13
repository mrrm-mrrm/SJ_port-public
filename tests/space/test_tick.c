// [DR-1.0.1 #151] [DR-1.0.1 #159] [DR-1.0.1 #160] [DR-1.0.1 #163] [DR-1.0.1 #167] [DR-1.0.1 #225]
// [DR-1.0.1 #228] [DR-1.0.1 #229] [DR-1.0.1 #233] space.tick
// (TA-1.0.1.6 §4.6, §8,
// §10, §12 seam 3,
// AD-6, AD-8; GD-1.0.1 RL-1, RL-4, RL-8; coding plan CP_151 §4): game/space's wildspace_tick
// (SJ_decomp src/sf3/CODE_04E5.c; docs/game/sf3-travel.md "Timing", "The tick: wildspace_tick",
// "Quirks"; docs/platform/input.md "Event types"; docs/platform/gui.md, the button record's group;
// docs/game/sf3-crew.md, the panels' ids; docs/game/sf3-ports.md, sf3-navigation.md,
// sf3-outcomes.md, the story places). No files but TK-3's song and library ([DR-1.0.1 #375]).
//
// Every case starts from the program image of every module the step touches (begin), in virtual
// time on a fixed clock, with the identity font for every font and a 320 x 200 target current for
// textwin_print; one log holds, in call order, each EV_TEXT_LINE as "line: <text>" ([maintenance
// #389] no hook). The base state (CP_151 §4): clock_steps 7FFFh, so a step's clock adds no second
// unless a case sets it; two planets; no music; spawn_chance 9; the ship of 40 tons with AD-3's
// party, air 5, hull 100; 20 crew alive; ship_obj.speed 0105h; the clock at minute 3, second 21,
// the fire's at 3:10. step() runs one tick at count 5, so the step runs. Every case checks the
// stream untouched (GD:RL-8: the tick draws only through its callees). The expected values are the
// docs' literals; nothing expected is computed by src/.
//
// Built a second time with SPACE_TICK_EXITS as test_space_tick_exits, whose tick_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #159] With T-5.1's nine ported (coding plan CP_159 D-13), helm_idle,
// planet_orbit_steps_due, planet_orbit_advance, ship_at_planet, planet_in_jam_path,
// space_object_move and ship_leave_planet leave no name in the log: the base gives the 8 planets
// unit 3, period i + 1, an orbit of 20000, the clock's date as their orbit date and sys (20000 + i,
// 20000), so no step is due and no ship is at a planet, and turn_rate 7; the rows read the helm's,
// the planets', the enemy's and the docking's effects from the state instead.
//
// [DR-1.0.1 #160] With T-5.2's five ported (coding plan CP_160 D-10), spelljam_set_mode,
// ship_move_update and course_steer_update leave no name in the log: the base sets sun_dist 5000
// (no detour unless asked) and P loses the move, whose effect p_effects reads instead (the ship at
// speed 105h stepped as 106h: y 262); the arrival and docking rows read normal flight from the
// clock (19/1 from 7FFFh) and streak [19] cleared, SP-1 the clock at the story's stub; CO-1, HE-2,
// EN-2 and OR-2 read the autopilot's and the ram order's effects (CP_160 C-4, C-5).
//
// [DR-1.0.1 #163] With the particles ported (coding plan CP_163 D-5), debris_drift_update,
// space_dust_update and jam_streaks_update leave no name: P is empty. The base adds dust_shift 5,
// dust_outward 0 and debris 0 in view at speed 9 (sys (7, 0), apart from everything), and
// p_effects reads the drift and the dust there (the shift 4, dust_outward 1 for the forward
// speed, debris 0's y 10); the spelljamming rows with a speed give the 20 streaks active (dx 1:
// moved, no draw) and read streaks 0 and 19 at jam_mode_auto_select and story_stage5_arrive. The
// stream stays untouched everywhere (last_speed 0 at the dust: no start). The step's drift before
// the dust no longer shows (no shared state: CP_163 R-3).
//
// [DR-1.0.1 #167] story_stage5_arrive is ported (TA-1.0.1.6 §4.7, §10; coding plan CP_167 D-8): it
// leaves no name, so story_at makes SCRATCH/story the current game with a zero DEFAULT.PIM (no
// sceptre) and stage 5's arrival shows as its encounter_start, where the hook reads the streaks,
// the clock and story_count (1 there, 0 after). SP-2 reads the stage and story_count kept.
//
// [DR-1.0.1 #225] encounter_start is ported (TA-1.0.1.8 §5, §10; coding plan CP_225 §4 EA-K): it
// leaves no name, so SP-1's encounter stages and OR-2 run the real encounter on the sandbox
// (SJPORT_GAME_DIR; skipped without it): story_at's current game gains the sandbox's DEFAULT.CRW
// and .PTY, CAPLOG.TMP comes fresh, the panel and the combat buttons are sysmenu_load's, our ship's
// and the enemy's icon 0 and the frame strip crafted raw images. A time observer's anchor, the
// first present that finds the status box's layer with combat_state 0, logs "encounter", reads
// there what the hook read at encounter_start (the clock's steps, story_count, the streaks, the
// course) and the seed (SEED: the step draws nothing before it), and mutes the log until the box
// is gone; the log's ": Encountered a " append is flagged even then. The rows assert the encounter
// finished (combat_state 1, the flag); the stream after it is the encounter's. SP-1's stage 7 row
// is SP-1b, without files. The citadel's log line at stage 3 sets story_arg 0 and story_trigger 1
// (sf3-encounters.md "Encounters").
//
// [DR-1.0.1 #228] The helm is ported (TA-1.0.1.8 §4.4, §10 T-3.1; coding plan CP_228 §4 TICK):
// helm_turn_left, helm_turn_right, helm_faster, helm_slower, helm_turn_to_course,
// jam_mode_auto_select and course_align_to_waypoint leave no name, and the hook no longer reads
// the streaks at jam_mode_auto_select (the anchor keeps its own). The base has no helmsman, so our
// helm refuses (nav_message 4) unless a row calls helmsman(): a helmsman, speed_frame FFFFFFF0h (a
// change due at the step's frame 1) and game.ship.speed 100. The rows read the helm's effects as
// literals from CP_228 F-1 to F-8: at frame 1 from helm_frame 0 and the base's rate 7 a turn is the
// ramp's (heading 7 or 3F9h, rate 8); faster takes the speed 105h + 1 to the cap 100, slower to
// 260, each with speed_frame 1; jam_mode_auto_select picks mode 4 (the base's planets 25000 off).
//
// [DR-1.0.1 #229] combat_tick is ported (TA-1.0.1.8 §4.4, §10 T-3.2; coding plan CP_229 §4 TK): it
// leaves no name. In combat the step's enemy helm shows instead: enemy_helm 0 is
// enemy_helm_idle, so enemy_helm_frame becomes the step's frame_count (1) and enemy_turn_rate 1
// from the 7 enemy_idle_ready sets (CP_229 F-1). PL-2's third row orders faster with a change due
// and no lines: the enemy's speed 2 becomes 3 before the enemy's move (y + 4: speed 3 stepped as
// 4 at heading 0), so the helm precedes the move. The order against the planets shows in no
// state (the sweep's functions comparison has it).
//
// [DR-1.0.1 #233] encounter_award_captain is ported (TA-1.0.1.8 §4.4, §10 T-3.6; coding plan
// CP_233 §4 TK): it leaves no name. DS-1, DS-2 and OR-1 read its outcome 0 instead: the base's
// hostility_start 0, enemy hull 0 and enemy_morale 7 give xp + 14 and prestige + 2 - 3.
//
// [DR-1.0.1 #375] TK-1-TK-4 of coding plan CP_375 §4 (TA-1.0.1.12 §4.10, §10 T-3.3, AD-14): the
// call hook's record, set by begin, holds every call Mel reports. TK_4_music and TK_5 read the
// step's travel song with music on when none plays (Mel down); TK_8_music_playing its playing
// branch in virtual time on a song of its own written into SCRATCH/tk8 (12 ticks: ended a second
// later; the wrap only where none plays); DS-1 and DS-2 the enemy-destroyed stop. begin brings Mel
// down, so no case inherits a started Mel.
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
#include "engine/content/content.h" // [DR-1.0.1 #225]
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

#ifndef SPACE_TICK_EXITS
// [DR-1.0.1 #167] The scratch folder of story_at's current game (CP_167 D-8).
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH
#endif

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

// AD-3's far pointer of the party, as game_new stores it.
#define PARTY_FAR 0x36E28B43u

enum { W = 320, H = 200, SEED = 0x2468ACE1 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 64, LOG_NAME = 48 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

// [DR-1.0.1 #225] The log's mute while the encounter's box stands (below; CP_225 EA-K).
static bool enc_muted(const DomainEvent *ev);

static void log_add(const char *text)
{
    if (enc_muted(NULL)) { // [DR-1.0.1 #225]
        return;
    }
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

#ifndef SPACE_TICK_EXITS
// What the hail's line saw: the tactic and the hailed flag at its print (HA-1 reads them).
static uint8_t line_tactic, line_hailed;
// [DR-1.0.1 #160] The clock's steps at the story's stub (SP-1; CP_160 D-10): [DR-1.0.1 #225]
// the encounter's anchor's (enc.steps; CP_225 EA-K).
// [DR-1.0.1 #163] Streaks 0's and 19's x at [DR-1.0.1 #167] encounter_start (CP_163 D-5, CP_167
// D-8; [DR-1.0.1 #225] the encounter's anchor: CP_225 EA-K; [DR-1.0.1 #228] no longer at
// jam_mode_auto_select, which is ported); -99 when it did not run.
static int16_t streak0_at, streak19_at;
// [DR-1.0.1 #167] story_count at encounter_start (CP_167 D-8): [DR-1.0.1 #225] the anchor's
// (enc.count; CP_225 EA-K).
#endif

// The subscriber: each printed line logged as "line: <text>".
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (enc_muted(ev)) { // [DR-1.0.1 #225]
        return;
    }
    if (ev->kind != EV_TEXT_LINE || ev->text == NULL) {
        return;
    }
    char line[LOG_NAME];
    snprintf(line, sizeof line, "line: %s", ev->text);
    log_add(line);
#ifndef SPACE_TICK_EXITS
    line_tactic = g_world.game.enemy_tactic;
    line_hailed = g_world.game.hailed;
#endif
}

// [DR-1.0.1 #225] The encounter fixture (CP_225 §4 EA-K): the anchor's reads, the crafted icons
// (2 x 2 in 5Ch and 5Dh) and frame strip (2 x 1 to 6 x 1 in 27h-2Bh), raw.
typedef struct EncSeen {
    bool armed, seen, muted, logged;
    int16_t steps, count;
    uint16_t course;
    uint32_t seed;
} EncSeen;
static EncSeen enc;
#ifndef SPACE_TICK_EXITS
enum { ENC_RAW = 9 + 8 };
static uint8_t enc_icons[2][ENC_RAW], enc_strip[5][ENC_RAW];

static uint8_t *enc_raw(uint8_t *img, uint16_t w, uint16_t h, uint8_t c)
{
    memset(img, 0, 9);
    img[4] = (uint8_t)w;
    img[6] = (uint8_t)h;
    memset(img + 9, c, (size_t)w * h);
    return img;
}
#endif

// The time observer: the anchor (once, armed): "encounter", the reads, the seed, the mute.
static void time_seen(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    if (!enc.armed || enc.seen || g_gui_status_layer == NULL || g_world.dgroup.combat_state != 0) {
        return;
    }
    log_add("encounter");
    enc.seen = true;
    enc.muted = true;
    enc.steps = g_world.dgroup.clock_steps;
    enc.count = g_world.dgroup.story_count;
    enc.course = g_world.dgroup.course_heading;
    enc.seed = g_rand.seed;
#ifndef SPACE_TICK_EXITS
    streak0_at = g_world.dgroup.jam_streaks[0].x;
    streak19_at = g_world.dgroup.jam_streaks[19].x;
#endif
}

// The log's ": Encountered a " append flagged (ev NULL: none); true while the encounter's box
// stands after the anchor.
static bool enc_muted(const DomainEvent *ev)
{
    if (ev != NULL && ev->kind == EV_LOG_APPEND && ev->text != NULL &&
        strncmp(ev->text, ": Encountered a ", 16) == 0) {
        enc.logged = true;
    }
    if (enc.muted && g_gui_status_layer == NULL) {
        enc.muted = false;
    }
    return enc.muted;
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

// The base state (CP_151 §4).
static void base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SHIP *ship = &g_world.game.ship;
    d->clock_steps = 0x7FFF;
    d->planet_count = 2;
    d->spawn_chance = 9;
    d->ship_obj.speed = 0x0105;
    d->minute = 3;
    d->second = 21;
    d->fire_minute = 3;
    d->fire_second = 10;
    d->air_message = 9;
    ship->tonnage = 40;
    ship->party = PARTY_FAR;
    ship->air = 5;
    ship->hull = 100;
    g_party.crew_alive = 20;
    g_prefs.music = 0;
    g_timer_ticked = 0;
    g_rand.seed = SEED;
    // [DR-1.0.1 #159] The planets, none due, none at the ship; the helm's rate (CP_159 D-13).
    for (int i = 0; i < 8; i++) {
        PLANET *p = &d->planets[i];
        p->period_unit = 3;
        p->period = (int16_t)(i + 1);
        p->orbit = 20000;
        p->orbit_minute = 3;
        p->pos.sys_x = 20000 + i;
        p->pos.sys_y = 20000;
    }
    g_sf3.turn_rate = 7;
    // [DR-1.0.1 #160] The sun far: no course detours unless a row asks (CP_160 D-10).
    d->sun_dist = 5000;
    // [DR-1.0.1 #163] The drift's and the dust's state (CP_163 D-5).
    d->dust_shift = 5;
    g_sf3.dust_outward = 0;
    d->debris[0].view = 1;
    d->debris[0].speed = 9;
    d->debris[0].pos.sys_x = 7;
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

#ifndef SPACE_TICK_EXITS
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

// Every module the step touches at its program image, in virtual time at 0 on the fixed clock,
// the identity font, a 320 x 200 target current, the log empty, the base state. [maintenance #389]
static void begin(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL); // [DR-1.0.1 #225]
    memset(&enc, 0, sizeof enc);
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
    DRAWBUF *b = drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
    if (b == NULL) {
        exit(98);
    }
    drawbuf_select(b);
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    events_subscribe(on_event, NULL);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
#ifndef SPACE_TICK_EXITS
    line_tactic = 0;
    line_hailed = 0;
    streak0_at = -99;
    streak19_at = -99;
#endif
    base();
    audio_reset(); // [DR-1.0.1 #375] Mel down (CP_375 D-2), the record cleared and the hook set
    rec_start();
}

// One tick at count 5: the step runs.
static void step(void)
{
    g_world.dgroup.wild_tick_count = 5;
    wildspace_tick();
}

#ifndef SPACE_TICK_EXITS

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

// ------------------------------------------------------------------------------ the checks

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

// The log equal to want's n entries; the log on stderr if not.
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = is(log_names[i], want[i]);
    }
    if (!ok) {
        fprintf(stderr, "the log (%zu entries), want %zu:\n", log_n, n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %zu %s\n", i, log_names[i]);
        }
    }
    return ok;
}

static size_t log_count(const char *name)
{
    size_t c = 0;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        c += is(log_names[i], name) ? 1u : 0u;
    }
    return c;
}

#define LOG_IS(want) log_is((want), COUNT(want))
#define SEED_KEPT() EXPECT_EQ(N(SEED), N(g_rand.seed))

// P: the base step's log ([DR-1.0.1 #159] the nine ported leave none: CP_159 D-13; [DR-1.0.1 #160]
// nor ship_move_update: CP_160 D-10; [DR-1.0.1 #163] nor the drift and the dust: empty, CP_163
// D-5).
#define LOG_IS_P() log_is(NULL, 0)

// P's effects: one clock step, last_speed the speed's low byte, spawn_chance 5; [DR-1.0.1 #160]
// the ship's move (speed 105h stepped as 106h at heading 0: x 0, y 262; CP_160 D-10);
// [DR-1.0.1 #163] the drift (debris 0 at speed 9: y 10) and the dust (the shift 5 to 4, outward
// for the forward speed; CP_163 D-5).
static void p_effects(int *utest_result)
{
    EXPECT_EQ(N(1), N(g_world.dgroup.frame_count));
    EXPECT_EQ(N(0), N(g_world.dgroup.ship_obj.pos.x));
    EXPECT_EQ(N(262), N(g_world.dgroup.ship_obj.pos.y));
    EXPECT_EQ(N(5), N(g_world.dgroup.last_speed));
    EXPECT_EQ(N(5), N(g_world.dgroup.spawn_chance));
    EXPECT_EQ(N(10), N(g_world.dgroup.debris[0].pos.y));
    EXPECT_EQ(N(4), N(g_world.dgroup.dust_shift));
    EXPECT_EQ(N(1), N(g_sf3.dust_outward));
}

// [DR-1.0.1 #163] The 20 streaks active, still in view, dx 1 (CP_163 D-5).
static void streaks_moving(void)
{
    for (int i = 0; i < 20; i++) {
        JAM_STREAK *st = &g_world.dgroup.jam_streaks[i];
        st->active = 1;
        st->x = (int16_t)(i - 10);
        st->dx = 1;
    }
}

// want: head's h names (the helm), then P ([DR-1.0.1 #159] whole: helm_idle is ported;
// [DR-1.0.1 #163] P empty).
static size_t want_helm(const char **want, const char *const *head, size_t h)
{
    size_t k = 0;
    for (size_t i = 0; i < h; i++) {
        want[k++] = head[i];
    }
    return k;
}

// [DR-1.0.1 #159] helm_idle's effects (CP_159 C-9): idle, helm_frame the step's frame_count (1)
// and turn_rate 1; else both as the base left them (0 and 7).
static bool helm_is(bool idle)
{
    uint32_t frame = g_world.game.helm_frame;
    uint8_t rate = g_sf3.turn_rate;
    bool ok = idle ? frame == g_world.dgroup.frame_count && frame == 1 && rate == 1
                   : frame == 0 && rate == 7;
    if (!ok) {
        fprintf(stderr, "helm_frame %lu, turn_rate %u, want %s\n", (unsigned long)frame, rate,
                idle ? "1, 1" : "0, 7");
    }
    return ok;
}

// [DR-1.0.1 #228] A helmsman on the bridge, a speed change due at the step's frame 1 (speed_frame
// FFFFFFF0h: 17 frames, above class 0's 4) and the cap 100 (CP_228 §4 TICK).
static void helmsman(void)
{
    g_party.crew_positions[2] = 1;
    g_world.game.speed_frame = 0xFFFFFFF0u;
    g_world.game.ship.speed = 100;
}

// [DR-1.0.1 #228] Our helm's calls in a helmsman() row (CP_228 F-1, F-3).
enum { FX_NONE = 0, FX_RIGHT = 1, FX_LEFT = 2, FX_FASTER = 4, FX_SLOWER = 8 };

// [DR-1.0.1 #228] The helm's effects at the step's frame 1 from helm_frame 0 and rate 7 (CP_228
// §4 TICK): a turn's ramp, heading 7 (right) or 3F9h (left), rate 8; faster speed 100 (105h + 1
// capped), slower 260, each speed_frame 1; else heading 0, speed 105h, speed_frame FFFFFFF0h, and
// rate 7 with helm_frame 0, or helm_idle's 1 and 1 when idle. No refusal (nav_message 0).
static bool helm_fx(unsigned fx, bool idle)
{
    const SPACE_OBJECT *ship = &g_world.dgroup.ship_obj;
    int heading = (fx & FX_RIGHT) != 0 ? 7 : (fx & FX_LEFT) != 0 ? 0x3F9 : 0;
    unsigned rate = idle ? 1u : (fx & (FX_RIGHT | FX_LEFT)) != 0 ? 8u : 7u;
    uint32_t frame = idle ? 1u : 0u;
    int speed = (fx & FX_FASTER) != 0 ? 100 : (fx & FX_SLOWER) != 0 ? 260 : 261;
    uint32_t sframe = (fx & (FX_FASTER | FX_SLOWER)) != 0 ? 1u : 0xFFFFFFF0u;
    bool ok = ship->heading == heading && g_sf3.turn_rate == rate &&
              g_world.game.helm_frame == frame && ship->speed == speed &&
              g_world.game.speed_frame == sframe && g_world.dgroup.nav_message == 0;
    if (!ok) {
        fprintf(stderr,
                "heading %d rate %u helm_frame %lu speed %d speed_frame %lX nav %u, want %d %u "
                "%lu %d %lX 0\n",
                ship->heading, g_sf3.turn_rate, (unsigned long)g_world.game.helm_frame, ship->speed,
                (unsigned long)g_world.game.speed_frame, g_world.dgroup.nav_message, heading, rate,
                (unsigned long)frame, speed, (unsigned long)sframe);
    }
    return ok;
}

// ---------------------------------------------------------------- TK: the count and the gates

// TK-1: a non-step tick: the count + 1, the event's type cleared, nothing else.
UTEST(tick, TK_1_count)
{
    begin();
    g_world.dgroup.wild_tick_count = 0;
    g_world.dgroup.wild_event.type = 9;
    wildspace_tick();
    EXPECT_EQ(N(1), N(g_world.dgroup.wild_tick_count));
    EXPECT_EQ(N(0), N(g_world.dgroup.wild_event.type));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(0), N(g_world.dgroup.frame_count));
    EXPECT_EQ(N(9), N(g_world.dgroup.spawn_chance));
    SEED_KEPT();
}

// TK-2: every 6th tick: 4 to 5 none, 5 to 6 the step, 6 to 7 none.
UTEST(tick, TK_2_every_sixth)
{
    static const struct {
        uint32_t count;
        bool runs;
    } rows[3] = {{4, false}, {5, true}, {6, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.wild_tick_count = rows[i].count;
        wildspace_tick();
        EXPECT_EQ(N(rows[i].count + 1), N(g_world.dgroup.wild_tick_count));
        if (rows[i].runs) {
            EXPECT_TRUE(LOG_IS_P());
            p_effects(utest_result);
        } else {
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_EQ(N(0), N(g_world.dgroup.frame_count));
        }
        SEED_KEPT();
    }
}

// TK-3: the 32-bit wrap and the signed modulo: FFFFFFFFh to 0 runs; 80000000h (-2^31) does not;
// 80000002h (-2147483646, a multiple of 6) runs; FFFFFFFCh (-4) does not.
UTEST(tick, TK_3_signed_count)
{
    static const struct {
        uint32_t count, after;
        bool runs;
    } rows[4] = {{0xFFFFFFFFu, 0, true},
                 {0x7FFFFFFFu, 0x80000000u, false},
                 {0x80000001u, 0x80000002u, true},
                 {0xFFFFFFFBu, 0xFFFFFFFCu, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.wild_tick_count = rows[i].count;
        wildspace_tick();
        EXPECT_EQ(N(rows[i].after), N(g_world.dgroup.wild_tick_count));
        EXPECT_EQ(N(0), N(log_n)); // [DR-1.0.1 #163] P empty
        EXPECT_EQ(N(rows[i].runs ? 1 : 0), N(g_world.dgroup.frame_count));
    }
}

// TK-4: the music (no song plays: [DR-1.0.1 #375] Mel down): song 6 wraps to 1 with the music on;
// 5 and 7 kept; with the music off, or on a non-step tick, 6 kept. [DR-1.0.1 #375] CP_375 TK-1: the
// step plays the travel song (after the wrap) with the music on, else none.
UTEST(tick, TK_4_music)
{
    static const struct {
        uint8_t music, song;
        uint32_t count;
        uint8_t want;
    } rows[5] = {{1, 6, 5, 1}, {1, 5, 5, 5}, {1, 7, 5, 7}, {0, 6, 5, 6}, {1, 6, 0, 6}};
    static const char *const calls[5] = {"play 1", "play 5", "play 7", "", ""}; // [DR-1.0.1 #375]
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_prefs.music = rows[i].music;
        g_world.dgroup.travel_song = rows[i].song;
        g_world.dgroup.wild_tick_count = rows[i].count;
        wildspace_tick();
        EXPECT_EQ(N(rows[i].want), N(g_world.dgroup.travel_song));
        EXPECT_EQ(N(0), N(log_n)); // [DR-1.0.1 #163] P empty
        EXPECT_STREQ(calls[i], rec_text());
    }
}

// TK-5: the enemy destroyed: the music only; the event stays queued.
UTEST(tick, TK_5_enemy_destroyed)
{
    begin();
    g_world.dgroup.enemy_destroyed = 1;
    g_prefs.music = 1;
    g_world.dgroup.travel_song = 6;
    queue(8, 0);
    step();
    EXPECT_EQ(N(1), N(g_world.dgroup.travel_song));
    EXPECT_STREQ("play 1", rec_text()); // [DR-1.0.1 #375] CP_375 TK-2
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(0), N(g_world.dgroup.frame_count));
    EXPECT_EQ(N(1), N(g_input_count));
    EXPECT_EQ(N(0), N(g_timer_ticked));
    EXPECT_EQ(N(9), N(g_world.dgroup.spawn_chance));
    SEED_KEPT();
}

// [DR-1.0.1 #375] CP_375 TK-3 (§4, D-2): music on, travel_song 6, song 1 playing (12 ticks of the
// case's own in SCRATCH/tk8): the step plays none and keeps 6, the wrap only where none plays; a
// second later, the song ended, the step at count 11 wraps to 1 and plays it, which plays again.
UTEST(tick, TK_8_music_playing)
{
    begin();
    static const uint8_t lib[2][2] = {{0, 0}, {1, 0}};
    static const char dir[] = SCRATCH "/tk8";
    ASSERT_TRUE(host_remove_tree(dir) && host_make_dirs(dir));
    ASSERT_TRUE(audio_test_write_song(dir, 1, 12, lib, 2));
    ASSERT_TRUE(audio_test_write_library(dir, lib, 2));
    ASSERT_TRUE(content_set_installation(dir));
    sound_init();
    mel_music_play(1);
    ASSERT_EQ(N(1), N(mel_music_is_playing()));
    g_rec_n = 0;
    g_prefs.music = 1;
    g_world.dgroup.travel_song = 6;
    step();
    EXPECT_STREQ("", rec_text());
    EXPECT_EQ(N(6), N(g_world.dgroup.travel_song));
    host_advance_to_ns(host_time_ns() + 1000000000ULL);
    ASSERT_EQ(N(0), N(mel_music_is_playing()));
    g_world.dgroup.wild_tick_count = 11;
    wildspace_tick();
    EXPECT_STREQ("play 1", rec_text());
    EXPECT_EQ(N(1), N(g_world.dgroup.travel_song));
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_reset();
}

// TK-6: a GUI event pending: the frame requested, nothing else; the event stays queued.
UTEST(tick, TK_6_gui_pending)
{
    begin();
    g_world.dgroup.gui_event_pending = 1;
    queue(8, 0);
    step();
    EXPECT_EQ(N(1), N(g_timer_ticked));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(0), N(g_world.dgroup.frame_count));
    EXPECT_EQ(N(1), N(g_input_count));
    EXPECT_EQ(N(0), N(g_world.dgroup.turn_input));
    SEED_KEPT();
}

// TK-7: docking: the clock and the planets only (2, 0, 3 planets); the event stays queued.
// [DR-1.0.1 #159] Day 6: planets 0-5 are due (6, 3, 2, 1, 1, 1 steps); the counted ones advance,
// at their orbit of 20000 (CP_159 C-4), the others keep angle 0 and their sys.
UTEST(tick, TK_7_docking)
{
    static const uint8_t counts[3] = {2, 0, 3};
    static const int16_t angles[3] = {6, 3, 2};
    static const int32_t sys[3][2] = {{737, 19985}, {366, 19995}, {244, 20000}};
    for (size_t i = 0; i < COUNT(counts); i++) {
        begin();
        g_world.dgroup.docking = 1;
        g_world.dgroup.planet_count = counts[i];
        g_world.dgroup.day = 6;
        queue(8, 0);
        step();
        EXPECT_EQ(N(1), N(g_world.dgroup.frame_count));
        EXPECT_EQ(N(0), N(log_n));
        for (size_t k = 0; k < 4; k++) {
            const PLANET *p = &g_world.dgroup.planets[k];
            bool moved = k < counts[i];
            EXPECT_EQ(N(moved ? angles[k] : 0), N(p->angle));
            EXPECT_EQ(N(moved ? sys[k][0] : 20000 + (int32_t)k), N(p->pos.sys_x));
            EXPECT_EQ(N(moved ? sys[k][1] : 20000), N(p->pos.sys_y));
            EXPECT_EQ(N(moved ? 6 : 0), N(p->orbit_day));
        }
        EXPECT_EQ(N(1), N(g_input_count));
        EXPECT_EQ(N(9), N(g_world.dgroup.spawn_chance));
        EXPECT_EQ(N(0), N(g_timer_ticked));
        EXPECT_EQ(N(1), N(g_world.dgroup.docking));
        SEED_KEPT();
    }
}

// ------------------------------------------------------------------------------ IN: the input

// IN-1: no event, no GUI state: the frame not requested, P.
UTEST(tick, IN_1_nothing)
{
    begin();
    step();
    EXPECT_EQ(N(0), N(g_timer_ticked));
    EXPECT_TRUE(LOG_IS_P());
    p_effects(utest_result);
    EXPECT_TRUE(helm_is(true));
    SEED_KEPT();
}

// IN-2: the arrow direction events set the inputs, which steer. [DR-1.0.1 #228] With helmsman(),
// by the helm's effects (CP_228 §4 TICK); the log stays empty.
UTEST(tick, IN_2_arrow_events)
{
    static const struct {
        int16_t type;
        int8_t turn0, speed0, turn, speed;
        unsigned fx;
    } rows[8] = {
        {8, 0, 0, -3, 0, FX_LEFT},
        {9, 0, 0, 3, 0, FX_RIGHT},
        {12, 3, 0, 0, 0, FX_NONE},
        {10, 0, 0, 0, -3, FX_FASTER},
        {11, 0, 0, 0, 3, FX_SLOWER},
        {13, 0, 3, 0, 0, FX_NONE},
        {10, 3, 0, 3, -3, FX_RIGHT | FX_FASTER},
        {8, 0, -3, -3, -3, FX_LEFT | FX_FASTER},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        helmsman();
        g_world.dgroup.turn_input = rows[i].turn0;
        g_world.dgroup.speed_input = rows[i].speed0;
        queue(rows[i].type, 0);
        step();
        EXPECT_EQ(N(rows[i].turn), N(g_world.dgroup.turn_input));
        EXPECT_EQ(N(rows[i].speed), N(g_world.dgroup.speed_input));
        EXPECT_EQ(N(1), N(g_timer_ticked));
        EXPECT_EQ(N(0), N(g_world.dgroup.gui_event_pending));
        EXPECT_TRUE(log_is(NULL, 0));
        EXPECT_TRUE(helm_fx(rows[i].fx, rows[i].fx == FX_NONE));
        EXPECT_EQ(N(0), N(g_input_count));
        SEED_KEPT();
    }
}

// IN-3: a key goes to the GUI unless it is one of the four arrows.
UTEST(tick, IN_3_keys)
{
    static const struct {
        int16_t code;
        bool gui;
    } rows[6] = {{0x41, true},   {-0x4C, true},  {-0x4B, false},
                 {-0x4D, false}, {-0x48, false}, {-0x50, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        queue(6, rows[i].code);
        step();
        EXPECT_EQ(N(1), N(g_timer_ticked));
        EXPECT_EQ(N(1), N(g_world.dgroup.frame_count));
        if (rows[i].gui) {
            EXPECT_EQ(N(1), N(g_world.dgroup.gui_event_pending));
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_EQ(N(9), N(g_world.dgroup.spawn_chance));
        } else {
            EXPECT_EQ(N(0), N(g_world.dgroup.gui_event_pending));
            EXPECT_TRUE(LOG_IS_P());
            p_effects(utest_result);
        }
        SEED_KEPT();
    }
}

// IN-4: of the mouse buttons only a left press (type 3) goes to the GUI.
UTEST(tick, IN_4_buttons)
{
    static const int16_t types[4] = {3, 2, 4, 5};
    for (size_t i = 0; i < COUNT(types); i++) {
        begin();
        queue(types[i], 1);
        step();
        EXPECT_EQ(N(1), N(g_timer_ticked));
        if (i == 0) {
            EXPECT_EQ(N(1), N(g_world.dgroup.gui_event_pending));
            EXPECT_EQ(N(0), N(log_n));
        } else {
            EXPECT_EQ(N(0), N(g_world.dgroup.gui_event_pending));
            EXPECT_TRUE(LOG_IS_P());
        }
        SEED_KEPT();
    }
}

static GADGET t_btn;
static GUI_BUTTON t_rec;

// A button with id in group as the control that holds the mouse (g_gui_state 2).
static void hold_button(int16_t group, int16_t id)
{
    memset(&t_btn, 0, sizeof t_btn);
    memset(&t_rec, 0, sizeof t_rec);
    t_btn.id = id;
    t_btn.type = 1;
    t_btn.data = &t_rec;
    t_rec.group = group;
    g_gui_active = &t_btn;
    g_gui_state = 2;
}

// IN-5: a GUI state without an event: the frame requested; bit 1 (a control holds the mouse)
// keeps helm_idle away.
UTEST(tick, IN_5_gui_state)
{
    static const uint16_t states[2] = {1, 4};
    for (size_t i = 0; i < COUNT(states); i++) {
        begin();
        g_gui_state = states[i];
        step();
        EXPECT_EQ(N(1), N(g_timer_ticked));
        EXPECT_TRUE(LOG_IS_P());
        SEED_KEPT();
    }
    begin();
    hold_button(0x62, 0x17);
    step();
    EXPECT_EQ(N(1), N(g_timer_ticked));
    const char *want[16];
    size_t n = want_helm(want, NULL, 0);
    EXPECT_TRUE(log_is(want, n));
    p_effects(utest_result);
    EXPECT_TRUE(helm_is(false));
    SEED_KEPT();
}

// The helm rows of GU: id, the helm's call ([DR-1.0.1 #228] by its effects, FX_NONE for none).
typedef struct HelmRow {
    int16_t id;
    unsigned fx;
} HelmRow;

// [DR-1.0.1 #228] With helmsman(); the log stays empty and the held control keeps helm_idle away
// (CP_228 §4 TICK).
static void helm_rows(int16_t group, const HelmRow *rows, size_t n, int *utest_result)
{
    for (size_t i = 0; i < n; i++) {
        begin();
        helmsman();
        hold_button(group, rows[i].id);
        queue(8, 0);
        step();
        EXPECT_TRUE(log_is(NULL, 0));
        EXPECT_EQ(N(0), N(g_world.dgroup.turn_input));
        EXPECT_EQ(N(1), N(g_timer_ticked));
        EXPECT_TRUE(helm_fx(rows[i].fx, false));
        EXPECT_EQ(N(0), N(g_world.dgroup.gui_event_pending));
        SEED_KEPT();
    }
}

// GU-1: the combat panel's group 62h: 18h faster, 1Dh left, 1Eh slower, 1Fh right; the
// neighbours none; the queued arrow event not taken as an arrow.
UTEST(tick, GU_1_combat_panel)
{
    static const HelmRow rows[8] = {{0x18, FX_FASTER}, {0x1D, FX_LEFT}, {0x1E, FX_SLOWER},
                                    {0x1F, FX_RIGHT},  {0x17, FX_NONE}, {0x19, FX_NONE},
                                    {0x1C, FX_NONE},   {0x20, FX_NONE}};
    helm_rows(0x62, rows, COUNT(rows), utest_result);
}

// GU-2: any other group, the travel panel's ids: 15h faster, 17h left, 18h slower, 19h right.
UTEST(tick, GU_2_travel_panel)
{
    static const HelmRow rows[7] = {{0x15, FX_FASTER}, {0x17, FX_LEFT}, {0x18, FX_SLOWER},
                                    {0x19, FX_RIGHT},  {0x14, FX_NONE}, {0x16, FX_NONE},
                                    {0x1A, FX_NONE}};
    helm_rows(0x61, rows, COUNT(rows), utest_result);
    helm_rows(0x63, rows, COUNT(rows), utest_result);
}

// -------------------------------------------------------------------------------- HE: the helm

// HE-1: the inputs' signs: turn 1 right, -1 left; speed -1 faster, 1 slower; both. [DR-1.0.1 #228]
// With helmsman(), by the helm's effects (CP_228 §4 TICK); the log stays empty.
UTEST(tick, HE_1_inputs)
{
    static const struct {
        int8_t turn, speed;
        unsigned fx;
    } rows[5] = {{1, 0, FX_RIGHT},
                 {-1, 0, FX_LEFT},
                 {0, -1, FX_FASTER},
                 {0, 1, FX_SLOWER},
                 {1, 1, FX_RIGHT | FX_SLOWER}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        helmsman();
        g_world.dgroup.turn_input = rows[i].turn;
        g_world.dgroup.speed_input = rows[i].speed;
        step();
        EXPECT_TRUE(log_is(NULL, 0));
        EXPECT_TRUE(helm_fx(rows[i].fx, false));
        EXPECT_EQ(N(0), N(g_timer_ticked));
        SEED_KEPT();
    }
}

// HE-2: a ram order turns to the course in helm_idle's place, and after a turn; [DR-1.0.1 #160]
// then the move rams: the enemy 1000 east, helm_faster and the course 100h with its turn.
// [DR-1.0.1 #228] With helmsman(), by the effects (CP_228 F-1, F-3, F-5, F-6): the tick's turn to
// course 0 is d 0, helm_idle (helm_frame 1, rate 1); the move's helm_faster takes speed 100 and
// speed_frame 1, and the turn to 100h (d 300h) is the starboard ramp from the idle's rate: heading
// 1, rate 2. After a turn: helm_turn_left (heading 3F9h, rate 8) breaks the ram order off
// ("BREAKING OFF RAM ATTEMPT, KARA.", ram_order 0), so neither the tick's turn to the course nor
// the move's ram follows: course 0, speed 105h, speed_frame and helm_frame kept.
UTEST(tick, HE_2_ram_order)
{
    begin();
    helmsman();
    g_world.game.ram_order = 1;
    g_world.dgroup.enemy_obj.pos.x = 1000;
    step();
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_EQ(N(1), N(g_world.game.helm_frame));
    EXPECT_EQ(N(1), N(g_world.dgroup.ship_obj.heading));
    EXPECT_EQ(N(2), N(g_sf3.turn_rate));
    EXPECT_EQ(N(100), N(g_world.dgroup.ship_obj.speed));
    EXPECT_EQ(N(1), N(g_world.game.speed_frame));
    EXPECT_EQ(N(0x100), N(g_world.dgroup.course_heading));
    EXPECT_EQ(N(1), N(g_world.game.ram_order));
    SEED_KEPT();
    begin();
    helmsman();
    memcpy(g_party.crew[0].name, "KARA", 5);
    g_world.game.ram_order = 1;
    g_world.dgroup.enemy_obj.pos.x = 1000;
    g_world.dgroup.turn_input = -1;
    step();
    static const char *const want[1] = {"line: BREAKING OFF RAM ATTEMPT, KARA."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(0), N(g_world.game.ram_order));
    EXPECT_EQ(N(0x3F9), N(g_world.dgroup.ship_obj.heading));
    EXPECT_EQ(N(8), N(g_sf3.turn_rate));
    EXPECT_EQ(N(0), N(g_world.game.helm_frame));
    EXPECT_EQ(N(0x105), N(g_world.dgroup.ship_obj.speed));
    EXPECT_EQ(N(0xFFFFFFF0u), N(g_world.game.speed_frame));
    EXPECT_EQ(N(0), N(g_world.dgroup.course_heading));
    SEED_KEPT();
}

// ------------------------------------------------------------------- PL: the planets, combat

// [DR-1.0.1 #159] PL-1's planets: 0 at orbit 1280, angle 350, 3 minutes due (unit 1, period 1);
// 1 at 640, angle 300, 2 hours due (unit 2, period 1); 2 a day due (unit 3, period 1) but past
// planet_count 2.
static void planets_due(void)
{
    PLANET *p = g_world.dgroup.planets;
    p[0].orbit = 1280;
    p[0].angle = 350;
    p[0].period_unit = 1;
    p[0].period = 1;
    p[0].orbit_minute = 0;
    p[1].orbit = 640;
    p[1].angle = 300;
    p[1].period_unit = 2;
    p[1].period = 1;
    p[1].orbit_hour = -2;
    p[2].period = 1;
    p[2].orbit_day = -1;
}

// PL-1's planets' angles and sys: moved (CP_159 C-3, C-4: 353 at (1060, -717), 302 at (614,
// -178), their orbit date the clock's) or not.
static void planets_moved(bool moved, int *utest_result)
{
    const PLANET *p = g_world.dgroup.planets;
    EXPECT_EQ(N(moved ? 353 : 350), N(p[0].angle));
    EXPECT_EQ(N(moved ? 1060 : 20000), N(p[0].pos.sys_x));
    EXPECT_EQ(N(moved ? -717 : 20000), N(p[0].pos.sys_y));
    EXPECT_EQ(N(moved ? 3 : 0), N(p[0].orbit_minute));
    EXPECT_EQ(N(moved ? 302 : 300), N(p[1].angle));
    EXPECT_EQ(N(moved ? 614 : 20001), N(p[1].pos.sys_x));
    EXPECT_EQ(N(moved ? -178 : 20000), N(p[1].pos.sys_y));
    EXPECT_EQ(N(moved ? 0 : -2), N(p[1].orbit_hour));
    EXPECT_EQ(N(0), N(p[2].angle));
    EXPECT_EQ(N(20002), N(p[2].pos.sys_x));
    EXPECT_EQ(N(-1), N(p[2].orbit_day));
}

// PL-1: the planets move only without spelljamming and without a course; every counted planet,
// by its own unit (CP_159 D-13).
UTEST(tick, PL_1_planets)
{
    begin();
    planets_due();
    g_world.dgroup.ship_obj.spelljamming = 1;
    step();
    planets_moved(false, utest_result);
    begin();
    planets_due();
    g_world.dgroup.route_legs = 1;
    g_world.dgroup.route[0].sys_x = 1;
    step();
    planets_moved(false, utest_result);
    EXPECT_EQ(N(1), N(g_world.dgroup.route_legs));
    begin();
    planets_due();
    step();
    planets_moved(true, utest_result);
    EXPECT_TRUE(LOG_IS_P());
    EXPECT_EQ(N(0), N(g_world.dgroup.docking));
    SEED_KEPT();
}

// [DR-1.0.1 #229] The enemy helm's idle made visible: enemy_turn_rate 7 (CP_229 §4 TK).
static void enemy_idle_ready(void) { g_sf3.enemy_turn_rate = 7; }

// [DR-1.0.1 #229] enemy_helm_idle's effects (CP_229 F-1; CP_228 F-1): idle, enemy_helm_frame the
// step's frame_count (1) and enemy_turn_rate 1; else both as enemy_idle_ready left them (0, 7).
static bool enemy_idle_is(bool idle)
{
    uint32_t frame = g_world.game.enemy_helm_frame;
    uint8_t rate = g_sf3.enemy_turn_rate;
    bool ok = idle ? frame == g_world.dgroup.frame_count && frame == 1 && rate == 1
                   : frame == 0 && rate == 7;
    if (!ok) {
        fprintf(stderr, "enemy_helm_frame %lu, enemy_turn_rate %u, want %s\n", (unsigned long)frame,
                rate, idle ? "1, 1" : "0, 7");
    }
    return ok;
}

// PL-2: combat_tick in combat (state 1) only, after the planets, before the debris.
// [DR-1.0.1 #229] combat_tick leaves no name: its enemy_helm_idle shows in state 1 only; the
// enemy's faster order (enemy_helm -48h) with a change due (enemy_speed_frame FFFFFFF0h: 17 frames
// above class 0's 4) and no lines takes the enemy's speed 2 to 3 (cap 5), and the enemy's move then
// steps it as 4 (y 4): the helm before the move (CP_229 §4 TK).
UTEST(tick, PL_2_combat)
{
    begin();
    enemy_idle_ready();
    g_world.dgroup.combat_state = 1;
    g_world.game.enemy.hull = 30;
    step();
    EXPECT_TRUE(LOG_IS_P());
    EXPECT_TRUE(enemy_idle_is(true));
    EXPECT_EQ(N(0), N(g_world.dgroup.spawn_chance));
    SEED_KEPT();
    static const uint8_t states[2] = {0, 2};
    for (size_t i = 0; i < COUNT(states); i++) {
        begin();
        enemy_idle_ready();
        g_world.dgroup.combat_state = states[i];
        step();
        EXPECT_TRUE(enemy_idle_is(false));
        EXPECT_TRUE(LOG_IS_P());
        SEED_KEPT();
    }
    begin();
    enemy_idle_ready();
    WorldDgroup *d = &g_world.dgroup;
    d->combat_state = 1;
    d->enemy_present = 1;
    d->enemy_obj.speed = 2;
    d->enemy_obj.heading = 0;
    g_world.game.enemy.hull = 30;
    g_world.game.enemy.speed = 5;
    g_world.game.enemy_helm = -0x48;
    g_world.game.enemy_speed_frame = 0xFFFFFFF0u;
    step();
    EXPECT_EQ(N(3), N(d->enemy_obj.speed));
    EXPECT_EQ(N(4), N(d->enemy_obj.pos.y));
    EXPECT_EQ(N(0), N(d->enemy_obj.pos.x));
    EXPECT_EQ(N(1), N(g_world.game.enemy_speed_frame));
    EXPECT_TRUE(enemy_idle_is(false));
    SEED_KEPT();
}

// --------------------------------------------------------------------------------- FI: the fire

// A fire of fire with spare spare crew.
static void fire_set(int8_t fire, int16_t spare)
{
    g_world.game.fire = fire;
    g_party.spare_crew = spare;
}

// The fire, hull, air and fire clock.
static bool fire_is(int8_t fire, int16_t hull, int16_t air, uint8_t fire_minute,
                    uint8_t fire_second)
{
    const SF3_GAME *g = &g_world.game;
    const WorldDgroup *d = &g_world.dgroup;
    bool ok = g->fire == fire && g->ship.hull == hull && g->ship.air == air &&
              d->fire_minute == fire_minute && d->fire_second == fire_second;
    if (!ok) {
        fprintf(stderr, "fire %d hull %d air %d at %u:%u, want %d %d %d %u:%u\n", g->fire,
                g->ship.hull, g->ship.air, d->fire_minute, d->fire_second, fire, hull, air,
                fire_minute, fire_second);
    }
    return ok;
}

// FI-1: no fire: nothing, at the base clock's due 11 seconds.
UTEST(tick, FI_1_no_fire)
{
    begin();
    step();
    EXPECT_TRUE(fire_is(0, 100, 5, 3, 10));
    EXPECT_TRUE(LOG_IS_P());
    SEED_KEPT();
}

// FI-2: more than 10 seconds: 10 nothing; 11 burns: fire 3, hull 97, less one put out, air 4.
UTEST(tick, FI_2_ten_seconds)
{
    begin();
    fire_set(2, 1);
    g_world.dgroup.second = 20;
    step();
    EXPECT_TRUE(fire_is(2, 100, 5, 3, 10));
    begin();
    fire_set(2, 1);
    step();
    EXPECT_TRUE(fire_is(2, 97, 4, 3, 21));
    EXPECT_TRUE(LOG_IS_P());
    SEED_KEPT();
}

// FI-3: the step's clock first: second 20 plus the clock's 1 burns.
UTEST(tick, FI_3_clock_first)
{
    begin();
    fire_set(2, 1);
    g_world.dgroup.second = 20;
    g_world.dgroup.clock_steps = 1;
    g_world.dgroup.clock_seconds = 1;
    step();
    EXPECT_EQ(N(21), N(g_world.dgroup.second));
    EXPECT_TRUE(fire_is(2, 97, 4, 3, 21));
    SEED_KEPT();
}

// FI-4: the difference in 16 bits: -3570 nothing; 36011 is -29525, nothing; 18011 burns, the
// minute's byte stored (300 is 44).
UTEST(tick, FI_4_sixteen_bits)
{
    begin();
    fire_set(2, 1);
    g_world.dgroup.minute = 0;
    g_world.dgroup.fire_minute = 60;
    g_world.dgroup.second = 30;
    g_world.dgroup.fire_second = 0;
    step();
    EXPECT_TRUE(fire_is(2, 100, 5, 60, 0));
    begin();
    fire_set(2, 1);
    g_world.dgroup.minute = 600;
    g_world.dgroup.fire_minute = 0;
    step();
    EXPECT_TRUE(fire_is(2, 100, 5, 0, 10));
    begin();
    fire_set(2, 1);
    g_world.dgroup.minute = 300;
    g_world.dgroup.fire_minute = 0;
    step();
    EXPECT_TRUE(fire_is(2, 97, 4, 44, 21));
    SEED_KEPT();
}

// FI-5: put out below 0 only; the int8 wrap; the spare crew's low byte, signed.
UTEST(tick, FI_5_put_out)
{
    static const struct {
        int8_t fire;
        int16_t spare;
        int8_t want_fire;
        int16_t want_hull, want_air;
        bool line;
    } rows[5] = {{1, 2, 0, 98, 4, false},
                 {1, 3, 0, 98, 5, true},
                 {127, 0, 0, 228, 5, true},
                 {2, 0x0101, 2, 97, 4, false},
                 {1, 0x00C8, 58, 98, 4, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        fire_set(rows[i].fire, rows[i].spare);
        step();
        EXPECT_TRUE(fire_is(rows[i].want_fire, rows[i].want_hull, rows[i].want_air, 3, 21));
        EXPECT_EQ(N(rows[i].line ? 1 : 0), N(log_count("line: FIRE EXTINGUISHED.")));
        EXPECT_EQ(N(rows[i].line ? 1 : 0), N(log_n)); // [DR-1.0.1 #163]
        SEED_KEPT();
    }
    // The line between the planets and the debris, after which the step goes on.
    begin();
    fire_set(1, 3);
    step();
    static const char *const want[1] = {"line: FIRE EXTINGUISHED."}; // [DR-1.0.1 #163]
    EXPECT_TRUE(LOG_IS(want));
    // [DR-1.0.1 #160] The move's effect (CP_160 D-10).
    EXPECT_EQ(N(262), N(g_world.dgroup.ship_obj.pos.y));
}

// FI-6: the air while it burns: 2 to 1; at 0 by quality: good and fouled refill (40 x 106 / 20),
// the date the clock's; deadly gives none; none (air 0) goes on to -1, the message kept.
UTEST(tick, FI_6_air)
{
    static const struct {
        int16_t air;
        uint8_t quality;
        int16_t want_air;
        uint8_t want_quality, want_message;
        int16_t want_day;
    } rows[5] = {{2, 0, 1, 0, 9, 0},
                 {1, 0, 212, 1, 1, 77},
                 {1, 1, 212, 2, 2, 77},
                 {1, 2, 0, 3, 3, 0},
                 {0, 3, -1, 3, 9, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        fire_set(2, 1);
        g_world.dgroup.year = 4;
        g_world.dgroup.day = 77;
        g_world.game.ship.air = rows[i].air;
        g_world.game.ship.air_quality = rows[i].quality;
        step();
        const SF3_GAME *g = &g_world.game;
        EXPECT_EQ(N(rows[i].want_air), N(g->ship.air));
        EXPECT_EQ(N(rows[i].want_quality), N(g->ship.air_quality));
        EXPECT_EQ(N(rows[i].want_message), N(g_world.dgroup.air_message));
        EXPECT_EQ(N(rows[i].want_day), N(g->air_day));
        EXPECT_EQ(N(rows[i].want_day != 0 ? 4 : 0), N(g->air_year));
        EXPECT_TRUE(LOG_IS_P());
        SEED_KEPT();
    }
}

// -------------------------------------------------------------------- EN: the enemy, the view

// EN-1: the enemy object moves when present ([DR-1.0.1 #159] one space_object_move: speed 3
// stepped as 4 at heading 100h, x 10 to 14; CP_159 C-2); absent it stays.
UTEST(tick, EN_1_enemy_object)
{
    begin();
    g_world.dgroup.enemy_present = 1;
    g_world.dgroup.enemy_obj.speed = 3;
    g_world.dgroup.enemy_obj.heading = 0x100;
    g_world.dgroup.enemy_obj.pos.x = 10;
    fire_set(1, 3);
    step();
    static const char *const want[1] = {"line: FIRE EXTINGUISHED."}; // [DR-1.0.1 #163]
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(14), N(g_world.dgroup.enemy_obj.pos.x));
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.pos.y));
    EXPECT_EQ(N(3), N(g_world.dgroup.enemy_obj.speed));
    SEED_KEPT();
    begin();
    g_world.dgroup.enemy_obj.speed = 3;
    g_world.dgroup.enemy_obj.heading = 0x100;
    g_world.dgroup.enemy_obj.pos.x = 10;
    step();
    EXPECT_EQ(N(10), N(g_world.dgroup.enemy_obj.pos.x));
    SEED_KEPT();
}

// EN-2: spelljamming: the streaks while moving, neither debris nor dust; at speed 0 neither.
// [DR-1.0.1 #163] By their effects (CP_163 D-5): the 20 active streaks moved (streaks 0 and 19 at
// x -9 and 10) by jam_mode_auto_select; debris 0 and the shift kept; at speed 0 the streaks kept.
// [DR-1.0.1 #228] jam_mode_auto_select is ported (CP_228 F-7): the base's planets 25000 off pick
// mode 4 (jam_mode 4, speed 24, the clock 1/3240, last_speed 24); the streaks read after the step.
UTEST(tick, EN_2_streaks)
{
    begin();
    g_world.dgroup.ship_obj.spelljamming = 1;
    g_world.dgroup.last_speed = 4;
    streaks_moving();
    step();
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_EQ(N(-9), N(g_world.dgroup.jam_streaks[0].x));
    EXPECT_EQ(N(10), N(g_world.dgroup.jam_streaks[19].x));
    EXPECT_EQ(N(4), N(g_world.dgroup.jam_mode));
    EXPECT_EQ(N(4), N(g_world.dgroup.ship_obj.spelljamming));
    EXPECT_EQ(N(24), N(g_world.dgroup.ship_obj.speed));
    EXPECT_EQ(N(1), N(g_world.dgroup.clock_steps));
    EXPECT_EQ(N(3240), N(g_world.dgroup.clock_seconds));
    EXPECT_EQ(N(24), N(g_world.dgroup.last_speed));
    EXPECT_EQ(N(0), N(g_world.dgroup.debris[0].pos.y));
    EXPECT_EQ(N(5), N(g_world.dgroup.dust_shift));
    EXPECT_EQ(N(0), N(g_world.dgroup.spawn_chance));
    SEED_KEPT();
    begin();
    g_world.dgroup.ship_obj.spelljamming = 1;
    streaks_moving();
    step();
    EXPECT_EQ(N(-10), N(g_world.dgroup.jam_streaks[0].x));
    EXPECT_EQ(N(9), N(g_world.dgroup.jam_streaks[19].x));
    EXPECT_EQ(N(0), N(g_world.dgroup.debris[0].pos.y));
    EXPECT_EQ(N(5), N(g_world.dgroup.dust_shift));
    SEED_KEPT();
}

// --------------------------------------------------------------------------------- HA: the hail

// Stage 6's hail set: arg, trigger, the enemy's hull and maximum.
static void hail_set(int16_t stage, int16_t arg, int16_t trigger, int16_t hull, int16_t max)
{
    g_world.dgroup.story_stage = stage;
    g_world.dgroup.story_arg = arg;
    g_world.dgroup.story_trigger = trigger;
    g_world.game.enemy.hull = hull;
    g_world.game.enemy.hull_max = max;
    g_world.dgroup.enemy_obj.speed = 7;
}

// HA-1: below half the hull: the line after its effects (speed 0, tactic 6, hailed), trigger 1.
UTEST(tick, HA_1_hail)
{
    begin();
    hail_set(6, 1, 0, 14, 30);
    step();
    static const char *const want[1] = {"line: THEY ARE HAILING US."}; // [DR-1.0.1 #163]
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.speed));
    EXPECT_EQ(N(6), N(g_world.game.enemy_tactic));
    EXPECT_EQ(N(1), N(g_world.game.hailed));
    EXPECT_EQ(N(1), N(g_world.dgroup.story_trigger));
    EXPECT_EQ(N(6), N(line_tactic));
    EXPECT_EQ(N(1), N(line_hailed));
    SEED_KEPT();
}

// HA-2: the half signed and truncating toward zero; the arg, the trigger and the stage.
UTEST(tick, HA_2_conditions)
{
    static const struct {
        int16_t stage, arg, trigger, hull, max;
        bool hail;
    } rows[10] = {{6, 1, 0, 15, 30, false},  {6, 1, 0, 15, 31, false},   {6, 1, 0, 14, 31, true},
                  {6, 1, 0, -16, -31, true}, {6, 1, 0, -15, -31, false}, {6, 0, 0, 14, 30, false},
                  {6, 1, 1, 14, 30, false},  {5, 1, 0, 14, 30, false},   {7, 1, 0, 14, 30, false},
                  {6, 1, 0, 30, 30, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        hail_set(rows[i].stage, rows[i].arg, rows[i].trigger, rows[i].hull, rows[i].max);
        step();
        EXPECT_EQ(N(rows[i].hail ? 1 : 0), N(log_count("line: THEY ARE HAILING US.")));
        EXPECT_EQ(N(rows[i].hail ? 0 : 7), N(g_world.dgroup.enemy_obj.speed));
        EXPECT_EQ(N(rows[i].hail ? 6 : 0), N(g_world.game.enemy_tactic));
        EXPECT_EQ(N(rows[i].hail ? 1 : 0), N(g_world.game.hailed));
        EXPECT_EQ(N(rows[i].hail ? 1 : rows[i].trigger), N(g_world.dgroup.story_trigger));
        SEED_KEPT();
    }
}

// ---------------------------------------------------------------------- DS: the enemy destroyed

// DS-1: in combat at hull 0: song 1, destroyed, the wreck at the view's centre, the view 0, the
// award after the dust; the step goes on. [DR-1.0.1 #233] The award is ported (CP_233 §4 TK): its
// effect in place of its name, outcome 0 below hostility 66 with enemy_morale 7 (hull 0 x 10 + 7 x
// 2): xp + 14, prestige + 2 - 3.
UTEST(tick, DS_1_destroyed)
{
    begin();
    enemy_idle_ready();            // [DR-1.0.1 #229]
    g_world.game.enemy_morale = 7; // [DR-1.0.1 #233]
    g_party.crew[0].xp = 1000;
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.travel_song = 3;
    g_world.dgroup.ship_obj.view = 0x200;
    step();
    WorldDgroup *d = &g_world.dgroup;
    EXPECT_EQ(N(1), N(d->travel_song));
    EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375] CP_375 TK-4: from song 3 (music off)
    EXPECT_EQ(N(1), N(d->enemy_destroyed));
    EXPECT_EQ(N(0x58), N(d->enemy_wreck_x));
    EXPECT_EQ(N(0x4B), N(d->enemy_wreck_y));
    EXPECT_EQ(N(0), N(d->ship_obj.view));
    // [DR-1.0.1 #163] Without the drift and the dust (CP_163 D-5). [DR-1.0.1 #229] combat_tick
    // leaves no name: its enemy_helm_idle (CP_229 §4 TK). [DR-1.0.1 #233] Nor the award: its
    // effect (CP_233 §4 TK).
    EXPECT_TRUE(LOG_IS_P());
    EXPECT_EQ(N(1014), N(g_party.crew[0].xp));
    EXPECT_EQ(N(-1), N(g_party.crew[0].prestige));
    EXPECT_TRUE(enemy_idle_is(true));
    // [DR-1.0.1 #160] The step goes on to the move (CP_160 D-10).
    EXPECT_EQ(N(262), N(d->ship_obj.pos.y));
    EXPECT_EQ(N(0), N(d->spawn_chance));
    SEED_KEPT();
}

// DS-2: hull 1 none; out of combat none; song 1 kept. [DR-1.0.1 #375] No stop in any row. [DR-1.0.1
// #233] The award by its effect (CP_233 §4 TK): enemy_morale 7, xp + 14 once on the destroyed row,
// never otherwise.
UTEST(tick, DS_2_conditions)
{
    static const struct {
        uint8_t combat;
        int16_t hull;
        uint8_t song;
        bool destroyed;
    } rows[3] = {{1, 1, 3, false}, {0, 0, 3, false}, {1, 0, 1, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.combat_state = rows[i].combat;
        g_world.game.enemy.hull = rows[i].hull;
        g_world.dgroup.travel_song = rows[i].song;
        g_world.dgroup.ship_obj.view = 0x200;
        g_world.game.enemy_morale = 7; // [DR-1.0.1 #233]
        step();
        WorldDgroup *d = &g_world.dgroup;
        EXPECT_EQ(N(rows[i].destroyed ? 1 : 0), N(d->enemy_destroyed));
        EXPECT_EQ(N(rows[i].destroyed ? 1 : 3), N(d->travel_song));
        EXPECT_EQ(N(rows[i].destroyed ? 0 : 0x200), N(d->ship_obj.view));
        EXPECT_EQ(N(rows[i].destroyed ? 14 : 0), N(g_party.crew[0].xp)); // [DR-1.0.1 #233]
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] CP_375 TK-4: no stop (song 1 kept)
        SEED_KEPT();
    }
}

// ------------------------------------------------------------------------ DK, CO: docking, course

// [DR-1.0.1 #159] DK-1's course: one leg far away, the autopilot on, the destination named.
static void dock_course(void)
{
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->route[0].sys_x = 500;
    d->autopilot = 1;
    snprintf(d->destination_name, sizeof d->destination_name, "%s", "TORIL");
}

// DK-1 (CP_159 D-13): a hit on planet 1 of 2 docks it: after the debris and dust (spelljamming,
// none: no streaks at last_speed 0), spelljam_set_mode, speed 0, the leave at
// planet 1's sys to cells (0, -72) (heading 0 kept), the course ended by the leave and the
// course step skipped; spelljamming, planet 1's cells far (500) but the ship 10 cells behind cell
// (0, 0) of its square: docked by the jump's path, the course dropped ("None", autopilot 0); a
// planet at the ship at index planet_count: nothing. [DR-1.0.1 #160] spelljam_set_mode(0) read
// from its effects: the clock 19/1, streak [19] cleared (CP_160 D-10); spelljamming, an empty log.
UTEST(tick, DK_1_docking_test)
{
    for (int jam = 0; jam <= 1; jam++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        dock_course();
        d->planets[1].pos = (SPACE_POS){0, 0, 0, jam != 0 ? 500 : 0, 7, 8};
        d->ship_obj.pos = (SPACE_POS){3, 4, 0, jam != 0 ? -10 : 0, 7, 8};
        d->ship_obj.spelljamming = (int16_t)jam;
        d->jam_streaks[19].active = 1;
        step();
        EXPECT_TRUE(jam != 0 ? log_is(NULL, 0) : LOG_IS_P());
        EXPECT_EQ(N(19), N(d->clock_steps));
        EXPECT_EQ(N(1), N(d->clock_seconds));
        EXPECT_EQ(N(0), N(d->jam_streaks[19].active));
        EXPECT_EQ(N(1), N(d->docking));
        EXPECT_EQ(N(1), N(d->dock_planet));
        const SPACE_OBJECT *ship = &d->ship_obj;
        EXPECT_EQ(N(0), N(ship->pos.x));
        EXPECT_EQ(N(0), N(ship->pos.y));
        EXPECT_EQ(N(0), N(ship->pos.cell_x));
        EXPECT_EQ(N(-72), N(ship->pos.cell_y));
        EXPECT_EQ(N(7), N(ship->pos.sys_x));
        EXPECT_EQ(N(8), N(ship->pos.sys_y));
        EXPECT_EQ(N(0), N(ship->speed));
        EXPECT_EQ(N(0), N(ship->heading));
        EXPECT_EQ(N(0), N(ship->spelljamming));
        EXPECT_EQ(N(0), N(d->route_legs));
        EXPECT_EQ(N(jam != 0 ? 0 : 1), N(d->autopilot));
        EXPECT_STREQ(jam != 0 ? "None" : "TORIL", d->destination_name);
        EXPECT_EQ(N(0), N(d->last_speed));
        EXPECT_EQ(N(9), N(d->spawn_chance));
        EXPECT_EQ(N(0), N(d->nav_message));
        SEED_KEPT();
    }
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->planets[2].pos = d->ship_obj.pos;
    step();
    EXPECT_TRUE(LOG_IS_P());
    EXPECT_EQ(N(0), N(d->docking));
    EXPECT_EQ(N(0x0105), N(d->ship_obj.speed));
    SEED_KEPT();
}

// CO-1: spelljamming steers after the docking test: without a course or the autopilot
// jam_mode_auto_select, then the move. [DR-1.0.1 #160] With both course_steer_update (CP_160 C-5,
// D-10): route[0] 1000 east aligns (an axis within the speed), jam_mode 4, the course 100h, last
// 1000; then the move, off course, turns: normal flight (19/1, speed 0) and heading 4.
// [DR-1.0.1 #228] Both ported (CP_228 F-7, F-8): jam_mode_auto_select picks mode 4 (the planets
// 25000 off: speed 24, the clock 1/3240), so the move is in system squares (sys_y 24, cell_y 0).
// The course row presets course 100h, so the east align keeps it (message 0): aligned 1, x and y
// 0, cells (-25000, 0), sys_y the waypoint's 0.
UTEST(tick, CO_1_course)
{
    static const struct {
        uint8_t legs, autopilot;
    } rows[2] = {{0, 1}, {1, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.ship_obj.spelljamming = 1;
        g_world.dgroup.route_legs = rows[i].legs;
        g_world.dgroup.autopilot = rows[i].autopilot;
        g_world.dgroup.route[0].sys_x = 1;
        step();
        EXPECT_TRUE(log_is(NULL, 0));
        EXPECT_EQ(N(4), N(g_world.dgroup.jam_mode));
        EXPECT_EQ(N(4), N(g_world.dgroup.ship_obj.spelljamming));
        EXPECT_EQ(N(24), N(g_world.dgroup.ship_obj.speed));
        EXPECT_EQ(N(1), N(g_world.dgroup.clock_steps));
        EXPECT_EQ(N(3240), N(g_world.dgroup.clock_seconds));
        EXPECT_EQ(N(24), N(g_world.dgroup.ship_obj.pos.sys_y));
        EXPECT_EQ(N(0), N(g_world.dgroup.ship_obj.pos.cell_y));
        EXPECT_EQ(N(0), N(g_world.dgroup.nav_message));
        SEED_KEPT();
    }
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->ship_obj.spelljamming = 1;
    d->route_legs = 1;
    d->autopilot = 1;
    d->route[0].sys_x = 1000;
    d->course_heading = 0x100;
    step();
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_EQ(N(4), N(d->jam_mode));
    EXPECT_EQ(N(0x100), N(d->course_heading));
    EXPECT_EQ(N(0), N(d->course_message));
    EXPECT_EQ(N(1), N(d->course_aligned));
    EXPECT_EQ(N(0), N(d->ship_obj.pos.x));
    EXPECT_EQ(N(0), N(d->ship_obj.pos.y));
    EXPECT_EQ(N(-25000), N(d->ship_obj.pos.cell_x));
    EXPECT_EQ(N(0), N(d->ship_obj.pos.cell_y));
    EXPECT_EQ(N(0), N(d->ship_obj.pos.sys_x));
    EXPECT_EQ(N(0), N(d->ship_obj.pos.sys_y));
    EXPECT_EQ(N(1000), N(d->course_last_dist));
    EXPECT_EQ(N(4), N(d->ship_obj.heading));
    EXPECT_EQ(N(0), N(d->ship_obj.speed));
    EXPECT_EQ(N(0), N(d->ship_obj.spelljamming));
    EXPECT_EQ(N(19), N(d->clock_steps));
    EXPECT_EQ(N(1), N(d->clock_seconds));
    EXPECT_EQ(N(0), N(d->nav_message));
    SEED_KEPT();
}

// ------------------------------------------------------------------------------ AR: the arrival

// The ship and route[leg] at system square (sx, sy), cell (5000, 6000), speed 9.
static void at_waypoint(size_t leg, int32_t sx, int32_t sy)
{
    WorldDgroup *d = &g_world.dgroup;
    SPACE_POS p = {0, 0, 5000, 6000, sx, sy};
    d->ship_obj.pos = p;
    d->route[leg] = p;
    d->ship_obj.speed = 9;
}

// AR-1: no course: nothing.
UTEST(tick, AR_1_no_course)
{
    begin();
    at_waypoint(0, 100, 200);
    step();
    EXPECT_EQ(N(0), N(g_world.dgroup.nav_message));
    EXPECT_EQ(N(9), N(g_world.dgroup.ship_obj.speed));
    EXPECT_EQ(N(9), N(g_world.dgroup.last_speed));
    EXPECT_TRUE(LOG_IS_P());
    SEED_KEPT();
}

// AR-2: the last leg: the course ends (message 2), the jump stops, speed 0; [DR-1.0.1 #160] normal
// flight read from the clock (19/1) and streak [19] cleared (CP_160 D-10).
UTEST(tick, AR_2_last_leg)
{
    begin();
    at_waypoint(0, 100, 200);
    g_world.dgroup.route_legs = 1;
    g_world.dgroup.jam_streaks[19].active = 1;
    step();
    WorldDgroup *d = &g_world.dgroup;
    EXPECT_EQ(N(0), N(d->route_legs));
    EXPECT_EQ(N(2), N(d->nav_message));
    EXPECT_EQ(N(0), N(d->ship_obj.speed));
    EXPECT_EQ(N(0), N(d->last_speed));
    EXPECT_TRUE(LOG_IS_P());
    EXPECT_EQ(N(19), N(d->clock_steps));
    EXPECT_EQ(N(1), N(d->clock_seconds));
    EXPECT_EQ(N(0), N(d->jam_streaks[19].active));
    SEED_KEPT();
}

// AR-3: the first of two legs: leg 1, message 1, the course's alignment reset; the course kept.
UTEST(tick, AR_3_first_leg)
{
    begin();
    at_waypoint(0, 100, 200);
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 2;
    d->course_aligned = 1;
    step();
    EXPECT_EQ(N(1), N(d->route_leg));
    EXPECT_EQ(N(1), N(d->nav_message));
    EXPECT_EQ(N(0), N(d->course_aligned));
    EXPECT_EQ(N(-100), N(d->course_last_dist));
    EXPECT_EQ(N(2), N(d->route_legs));
    EXPECT_EQ(N(9), N(d->ship_obj.speed));
    // [DR-1.0.1 #160] No spelljam_set_mode: the clock's rate kept (CP_160 D-10).
    EXPECT_EQ(N(0x7FFF), N(d->clock_steps));
    SEED_KEPT();
}

// AR-4: the second of two legs reads route[1]: arrives at it (message 2, speed 0, the course
// ended); route[0]'s place does not count on leg 1.
UTEST(tick, AR_4_second_leg)
{
    begin();
    at_waypoint(1, 100, 200);
    WorldDgroup *d = &g_world.dgroup;
    d->route[0].sys_x = 101;
    d->route_legs = 2;
    d->route_leg = 1;
    step();
    EXPECT_EQ(N(2), N(d->nav_message));
    // [DR-1.0.1 #160] spelljam_set_mode(0)'s clock (CP_160 D-10).
    EXPECT_EQ(N(19), N(d->clock_steps));
    EXPECT_EQ(N(0), N(d->ship_obj.speed));
    EXPECT_EQ(N(0), N(d->route_legs));
    SEED_KEPT();
    begin();
    at_waypoint(0, 100, 200);
    d->route[1] = d->route[0];
    d->route[1].sys_x = 101;
    d->route_legs = 2;
    d->route_leg = 1;
    step();
    EXPECT_EQ(N(0), N(d->nav_message));
    EXPECT_EQ(N(2), N(d->route_legs));
    EXPECT_EQ(N(9), N(d->ship_obj.speed));
    SEED_KEPT();
}

// AR-5: the system square exact; the cell within 15 either way (Borland's labs), -2^31 passing;
// an arrival snaps the cell to the waypoint's.
UTEST(tick, AR_5_range)
{
    static const struct {
        int32_t dsx, dsy, dcx, dcy;
        bool arrives;
    } rows[10] = {{1, 0, 0, 0, false},  {0, 1, 0, 0, false},  {0, 0, 15, 0, true},
                  {0, 0, 16, 0, false}, {0, 0, -15, 0, true}, {0, 0, -16, 0, false},
                  {0, 0, 0, 15, true},  {0, 0, 0, 16, false}, {0, 0, 0, -15, true},
                  {0, 0, 0, -16, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        at_waypoint(0, 100, 200);
        WorldDgroup *d = &g_world.dgroup;
        d->route_legs = 1;
        d->ship_obj.pos.sys_x += rows[i].dsx;
        d->ship_obj.pos.sys_y += rows[i].dsy;
        d->ship_obj.pos.cell_x += rows[i].dcx;
        d->ship_obj.pos.cell_y += rows[i].dcy;
        step();
        EXPECT_EQ(N(rows[i].arrives ? 2 : 0), N(d->nav_message));
        EXPECT_EQ(N(rows[i].arrives ? 5000 : 5000 + rows[i].dcx), N(d->ship_obj.pos.cell_x));
        EXPECT_EQ(N(rows[i].arrives ? 6000 : 6000 + rows[i].dcy), N(d->ship_obj.pos.cell_y));
        SEED_KEPT();
    }
    begin();
    at_waypoint(0, 100, 200);
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->ship_obj.pos.cell_x = 0x7FFFFFFF;
    d->route[0].cell_x = -1;
    step();
    EXPECT_EQ(N(2), N(d->nav_message));
    EXPECT_EQ(N(-1), N(d->ship_obj.pos.cell_x));
    SEED_KEPT();
}

// AR-6: no course with leg 2: nothing, no fatal.
UTEST(tick, AR_6_no_course_leg_2)
{
    begin();
    at_waypoint(0, 100, 200);
    g_world.dgroup.route_leg = 2;
    step();
    EXPECT_EQ(N(0), N(g_world.dgroup.nav_message));
    EXPECT_TRUE(LOG_IS_P());
    SEED_KEPT();
}

// ---------------------------------------------------------------------------- SP: the story

// [DR-1.0.1 #167] SCRATCH/story the current game, its DEFAULT.PIM the 10 officers' 16 items, zero
// (no sceptre: CP_167 D-8).
static char story_dir[1024]; // [DR-1.0.1 #225]

static void story_current(void)
{
    char *cur = story_dir;
    static const uint8_t zero[10 * 16 * ITEM_SIZE] = {0};
    char path[1100];
    snprintf(cur, sizeof story_dir, "%s/story", SCRATCH);
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", cur);
    if (!host_remove_tree(cur) || !host_make_dirs(cur) ||
        !host_save_file(path, zero, sizeof zero)) {
        exit(98);
    }
    FilesPlaces places = {NULL, cur};
    files_set_places(&places);
}

// The last leg's arrival at (sx, sy) in stage, trigger 5; [DR-1.0.1 #167] on story_current.
static void story_at(int16_t stage, int32_t sx, int32_t sy)
{
    story_current();
    at_waypoint(0, sx, sy);
    g_world.dgroup.route_legs = 1;
    g_world.dgroup.story_stage = stage;
    g_world.dgroup.story_trigger = 5;
}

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

// [DR-1.0.1 #225] The sandbox's file name copied into story_dir.
static bool enc_copy(const char *name)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", game_dir(), name);
    size_t n = 0;
    void *b = host_load_file(path, &n);
    snprintf(path, sizeof path, "%s/%s", story_dir, name);
    bool ok = b != NULL && host_save_file(path, b, n);
    host_free(b);
    return ok;
}

// [DR-1.0.1 #225] On story_current: the sandbox the installation, the crew and the party,
// CAPLOG.TMP fresh, the panel (sysmenu_load), the icons and the strip, the anchor armed (CP_225
// EA-K).
static bool enc_fixture(void)
{
    if (!content_set_installation(game_dir()) || !enc_copy("DEFAULT.CRW") ||
        !enc_copy("DEFAULT.PTY")) {
        return false;
    }
    (void)files_unlink("caplog.tmp");
    sysmenu_load();
    if (g_panel_last_button == NULL || g_sf3.combat_buttons == NULL) {
        return false;
    }
    g_sf3.icon_own_ship[0] = enc_raw(enc_icons[0], 2, 2, 0x5C);
    g_sf3.icon_enemy_ship[0] = enc_raw(enc_icons[1], 2, 2, 0x5D);
    for (int i = 0; i < 5; i++) {
        g_sf3.view_frame_images[i] =
            enc_raw(enc_strip[i], (uint16_t)(2 + i), 1, (uint8_t)(0x27 + i));
    }
    memset(&enc, 0, sizeof enc);
    enc.armed = true;
    return true;
}

// [DR-1.0.1 #225] The encounter finished: the anchor seen at SEED, combat_state 1, the log's line.
static bool enc_done(void)
{
    bool ok = enc.seen && enc.seed == SEED && g_world.dgroup.combat_state == 1 && enc.logged;
    if (!ok) {
        fprintf(stderr, "the encounter: seen %d, seed %lX, combat %d, logged %d\n", enc.seen,
                (unsigned long)enc.seed, g_world.dgroup.combat_state, enc.logged);
    }
    return ok;
}

// SP-1: each stage's place: stage 3 and 6 an encounter, 5 story_stage5_arrive ([DR-1.0.1 #167]
// without the sceptre: its encounter, story_count 1 there and 0 after, the stage kept);
// [DR-1.0.1 #160] after spelljam_set_mode(0), whose clock (19) the story's stub sees (CP_160 D-10).
// [DR-1.0.1 #225] On the sandbox, the real encounter: "encounter" the log, the clock's 19 and
// story_count at its anchor; stage 3's citadel line sets story_arg 0 and story_trigger 1 (CP_225
// EA-K); stage 7 is SP-1b.
UTEST(tick, SP_1_places)
{
    SANDBOX_CASE();
    static const struct {
        int32_t x, y;
        int16_t stage, trigger0, trigger, arg;
    } rows[3] = {{10745, -2456, 3, 5, 1, 0}, {312, 10617, 5, 5, 5, 0}, {411, 277, 6, 1, 0, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        story_at(rows[i].stage, rows[i].x, rows[i].y);
        ASSERT_TRUE(enc_fixture());
        g_world.dgroup.story_trigger = rows[i].trigger0;
        step();
        WorldDgroup *d = &g_world.dgroup;
        EXPECT_EQ(N(2), N(d->nav_message));
        EXPECT_EQ(N(rows[i].arg), N(d->story_arg));
        EXPECT_EQ(N(rows[i].trigger), N(d->story_trigger));
        static const char *const want[1] = {"encounter"};
        EXPECT_TRUE(log_is(want, 1));
        EXPECT_TRUE(enc_done());
        EXPECT_EQ(N(19), N(enc.steps));
        EXPECT_EQ(N(19), N(d->clock_steps));
        if (rows[i].stage == 5) { // [DR-1.0.1 #167] CP_167 D-8
            EXPECT_EQ(N(1), N(enc.count));
            EXPECT_EQ(N(0), N(d->story_count));
            EXPECT_EQ(N(5), N(d->story_stage));
        }
    }
}

// [DR-1.0.1 #225] SP-1b: SP-1's stage 7 row, without files: armed, no encounter (CP_225 EA-K).
UTEST(tick, SP_1b_stage_7)
{
    begin();
    story_at(7, -4834, -7925);
    step();
    WorldDgroup *d = &g_world.dgroup;
    EXPECT_EQ(N(2), N(d->nav_message));
    EXPECT_EQ(N(1), N(d->story_arg));
    EXPECT_EQ(N(1), N(d->story_trigger));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(19), N(d->clock_steps));
    SEED_KEPT();
}

// SP-2: one coordinate off, combat or the enemy kind 6 at stage 3, another stage at stage 3's
// place, a first leg or a second of two legs at a place: no story effect.
UTEST(tick, SP_2_no_story)
{
    static const struct {
        int16_t stage;
        int32_t x, y;
    } places[4] = {{3, 10745, -2456}, {5, 312, 10617}, {6, 411, 277}, {7, -4834, -7925}};
    for (size_t i = 0; i < 4 * 2 + 5; i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        if (i < 8) {
            size_t p = i / 2;
            int32_t dx = i % 2 == 0 ? 1 : 0;
            story_at(places[p].stage, places[p].x + dx, places[p].y + (1 - dx));
        } else if (i == 8) {
            story_at(3, 10745, -2456);
            d->combat_state = 1;
            g_world.game.enemy.hull = 30;
        } else if (i == 9) {
            story_at(3, 10745, -2456);
            d->enemy_obj.kind = 6;
        } else if (i == 10) {
            story_at(4, 10745, -2456);
        } else if (i == 11) {
            story_at(3, 10745, -2456);
            d->route_legs = 2;
        } else {
            story_at(6, 411, 277);
            d->route[1] = d->route[0];
            d->route_legs = 2;
            d->route_leg = 1;
        }
        int16_t stage = d->story_stage; // [DR-1.0.1 #167]
        int16_t count = d->story_count; // [DR-1.0.1 #167]
        step();
        EXPECT_NE(N(0), N(d->nav_message));
        EXPECT_EQ(N(0), N(d->story_arg));
        EXPECT_EQ(N(5), N(d->story_trigger));
        EXPECT_EQ(N(0), N(log_count("encounter"))); // [DR-1.0.1 #225]
        EXPECT_EQ(N(stage), N(d->story_stage));     // [DR-1.0.1 #167] CP_167 D-8
        EXPECT_EQ(N(count), N(d->story_count));     // [DR-1.0.1 #167]
        SEED_KEPT();
    }
}

// --------------------------------------------------------------------------- MV: the move

// MV-1: spawn_chance 0 in combat and while spelljamming; last_speed the speed's low byte.
UTEST(tick, MV_1_move)
{
    begin();
    g_world.dgroup.combat_state = 1;
    g_world.game.enemy.hull = 30;
    step();
    EXPECT_EQ(N(0), N(g_world.dgroup.spawn_chance));
    begin();
    g_world.dgroup.ship_obj.spelljamming = 1;
    step();
    EXPECT_EQ(N(0), N(g_world.dgroup.spawn_chance));
    begin();
    step();
    EXPECT_EQ(N(5), N(g_world.dgroup.last_speed));
    EXPECT_EQ(N(5), N(g_world.dgroup.spawn_chance));
    begin();
    g_world.dgroup.ship_obj.speed = -2;
    step();
    EXPECT_EQ(N(0xFE), N(g_world.dgroup.last_speed));
    SEED_KEPT();
}

// ---------------------------------------------------------------------- OR: the order of calls

// OR-1: travelling in combat, everything at once: the helm, the planets, combat, the fire, the
// enemy, the debris and dust, the hail, the destruction, the docking test, the move.
// [DR-1.0.1 #228] The helm is ported (CP_228 F-5): without a helmsman both its calls refuse
// (nav_message 4), heading and speed kept. [DR-1.0.1 #233] The award by its effect (CP_233 §4 TK):
// enemy_morale 7, xp + 14, prestige - 1.
UTEST(tick, OR_1_combat_order)
{
    begin();
    enemy_idle_ready();            // [DR-1.0.1 #229]
    g_world.game.enemy_morale = 7; // [DR-1.0.1 #233]
    queue(8, 0);
    WorldDgroup *d = &g_world.dgroup;
    d->speed_input = 3;
    d->combat_state = 1;
    fire_set(2, 1);
    d->enemy_present = 1;
    hail_set(6, 1, 0, 0, 30);
    step();
    // [DR-1.0.1 #163] Without the drift and the dust (CP_163 D-5).
    // [DR-1.0.1 #229] combat_tick leaves no name: its enemy_helm_idle (CP_229 §4 TK).
    // [DR-1.0.1 #233] The award's effect in place of its name (CP_233 §4 TK).
    static const char *const want[1] = {"line: THEY ARE HAILING US."};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(14), N(g_party.crew[0].xp));
    EXPECT_EQ(N(-1), N(g_party.crew[0].prestige));
    EXPECT_TRUE(enemy_idle_is(true));
    EXPECT_EQ(N(4), N(d->nav_message));
    EXPECT_EQ(N(0), N(d->ship_obj.heading));
    EXPECT_EQ(N(0x105), N(d->ship_obj.speed));
    // [DR-1.0.1 #160] The move (CP_160 D-10).
    EXPECT_EQ(N(262), N(d->ship_obj.pos.y));
    EXPECT_EQ(N(97), N(g_world.game.ship.hull));
    EXPECT_EQ(N(1), N(d->enemy_destroyed));
    EXPECT_EQ(N(0), N(d->spawn_chance));
    SEED_KEPT();
}

// OR-2: spelljamming on a ram order to stage 5's place: the turn, the fire out, the enemy, the
// streaks, the docking test with the jump's path, the course, the arrival, the story, the move.
// [DR-1.0.1 #163] The streaks moved by the story's stub (CP_163 D-5).
// [DR-1.0.1 #160] The course step leaves no name (at the waypoint: mode 1), the arrival's normal
// flight shows in the clock (19/1), and the move, the course now ended, rams: helm_faster and the
// enemy's bearing from the ship's system square (205h) with its turn (CP_160 C-4, C-5, D-10).
// [DR-1.0.1 #225] On the sandbox, the real encounter (CP_225 EA-K): the streaks, the clock and the
// course read at its anchor; encounter_start clears ram_order with the combat fields (CP_225
// F-11), so the move after it rams no more: no helm_faster, the course as at the anchor.
// [DR-1.0.1 #228] helm_turn_to_course is ported (CP_228 F-6): with heading and course 0 its dead
// band is helm_idle (helm_frame the step's 1, rate 1), which the encounter leaves alone.
UTEST(tick, OR_2_jam_order)
{
    SANDBOX_CASE();
    begin();
    story_at(5, 312, 10617);
    ASSERT_TRUE(enc_fixture());
    WorldDgroup *d = &g_world.dgroup;
    d->ship_obj.spelljamming = 1;
    d->autopilot = 1;
    d->last_speed = 4;
    d->enemy_present = 1;
    g_world.game.ram_order = 1;
    fire_set(1, 3);
    streaks_moving();
    step();
    EXPECT_TRUE(enc_done());
    static const char *const want[2] = {"line: FIRE EXTINGUISHED.", "encounter"};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(1), N(g_world.game.helm_frame));
    EXPECT_EQ(N(1), N(g_sf3.turn_rate));
    EXPECT_EQ(N(0), N(g_world.game.ram_order));
    EXPECT_EQ(N(-9), N(streak0_at));
    EXPECT_EQ(N(10), N(streak19_at));
    EXPECT_EQ(N(2), N(d->nav_message));
    EXPECT_EQ(N(enc.course), N(d->course_heading));
    EXPECT_EQ(N(19), N(d->clock_steps));
    EXPECT_EQ(N(1), N(d->clock_seconds));
    EXPECT_EQ(N(19), N(enc.steps));
}

#else

// ---------------------------------------------------- suite tick_exit: one process for each case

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

// A course of one leg at leg.
static void exit_route(uint8_t leg)
{
    exit_begin();
    g_world.dgroup.route_legs = 1;
    g_world.dgroup.route_leg = leg;
}

// X-1: a course at leg 2.
UTEST(tick_exit, X_1_leg_2)
{
    (void)utest_result;
    exit_route(2);
    mark("X-1");
    step();
    fatal_returned();
}

// X-2: a course at leg FFh (the original's signed index -1).
UTEST(tick_exit, X_2_leg_ff)
{
    (void)utest_result;
    exit_route(0xFF);
    mark("X-2");
    step();
    fatal_returned();
}

static GADGET x_ctl;
static GUI_SLIDER x_slider;

// X-3: a control holds the mouse, but none is active.
UTEST(tick_exit, X_3_no_active)
{
    (void)utest_result;
    exit_begin();
    g_gui_state = 2;
    g_gui_active = NULL;
    mark("X-3");
    step();
    fatal_returned();
}

// X-4: the active control is a slider.
UTEST(tick_exit, X_4_slider)
{
    (void)utest_result;
    exit_begin();
    memset(&x_ctl, 0, sizeof x_ctl);
    x_ctl.id = 0x18;
    x_ctl.type = 2;
    x_ctl.data = &x_slider;
    g_gui_state = 2;
    g_gui_active = &x_ctl;
    mark("X-4");
    step();
    fatal_returned();
}

// X-5: the active control is a button without its record.
UTEST(tick_exit, X_5_no_record)
{
    (void)utest_result;
    exit_begin();
    memset(&x_ctl, 0, sizeof x_ctl);
    x_ctl.id = 0x18;
    x_ctl.type = 1;
    x_ctl.data = NULL;
    g_gui_state = 2;
    g_gui_active = &x_ctl;
    mark("X-5");
    step();
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_tick: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
