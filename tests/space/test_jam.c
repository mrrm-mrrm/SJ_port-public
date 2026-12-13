// [DR-1.0.1 #160] [DR-1.0.1 #163] [DR-1.0.1 #233] space.jam (TA-1.0.1.6 §4.6, §8, §12 seam 3, AD-6,
// AD-8; GD-1.0.1 RL-1, RL-4, PD-67; coding plan CP_160 §4): game/space's spelljamming and the
// course autopilot, spelljam_set_mode, spelljam_start, ship_turn_to_course, ship_move_update and
// course_steer_update (SJ_decomp src/sf3/CODE_0BC5.c, CODE_0FC6.c and SF3's disassembly;
// docs/game/sf3-combat.md "Flight modes and the clock", "Spelljamming", "Movement", "The course
// autopilot", "Quirks"; CP_160 C-1 to C-6's readings written in as literals, from the plan's model
// of the disassembly).
//
// Every case starts from the program image of every module the five touch (begin), in virtual
// time on a fixed clock, with the identity font (advance 4) for every font and a 320 x 200 target
// current. One log holds, in call order, "line: <text>" for each EV_TEXT_LINE with the colour it
// was drawn in, and "box: <text>" for each EV_MESSAGE_BOX ([maintenance #389] no hook). The base
// state (CP_160 §4): a helmsman, the captain "KARA", sun_dist 5000, no planet, debris or enemy, the
// sound on, game.ship.speed 7, the ship at the origin heading 0, the clock's rate preset
// 7FFFh/7FFFh, every streak's and dust's active preset nonzero and distinct, a crafted panel button
// whose next is NULL. A row builds the World it expects from the one it starts with and compares
// the whole of it, so the fields it does not name are asserted unchanged; no row draws (the seed
// kept). Rows whose button_panel_redraw loads OPSF.MSH read SJPORT_GAME_DIR's sandbox and skip
// without it.
//
// Built a second time with SPACE_JAM_EXITS as test_space_jam_exits, whose jam_exit cases end the
// process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #163] view_frame_draw is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_163 D-5): it
// leaves no name. The base gives the frame strip crafted raw images (view_frame_images [0]-[4]:
// 2 x 1 to 6 x 1 in 27h-2Bh), and an observer, run before each stub's name, each line and each
// box and once after spelljam_start (jam_start), logs "strip" when clearvw's pixel at (2Ch, 0)
// shows ("strip bowvw" with bowvw beside it) and clears the row: spelljam_start's redraw is
// clearvw alone, spelljamming being set. The ETA before the redraw and the mission's day after it
// no longer show (SS-5: CP_163 R-3).
//
// [DR-1.0.1 #228] helm_faster, helm_turn_to_course and course_align_to_waypoint are ported
// (TA-1.0.1.8 §4.4, §10 T-3.1; coding plan CP_228 §4 JAM): they leave no name, and the hook loses
// their actions. The rows assert their effects in the World they expect, as literals from CP_228
// F-1 to F-8 on the base (a helmsman, frame_count and every frame 0, turn_rate 1, maneuver 0):
// helm_faster changes nothing at elapsed 0; the turn to a course d = 0 - course turns to starboard
// (heading 1, rate 2) for 1-1FFh, to port (3FFh, rate 2) for 200h-3F2h, and idles (helm_idle) at
// 0; the align puts the ship at its quadrant's edge (cells (0, -25000) north, (-25000, 0) east), x
// and y 0, aligned + 1, last 25000, the sys along the travel the waypoint's.
//
// [DR-1.0.1 #233] combat_disengage and enemy_destroyed_update are ported (TA-1.0.1.8 §4.4, §8, §10
// T-3.6; coding plan CP_233 §4): space.jam is a scratch test now. SS-8's disengage rows run on a
// current game of their own (SCRATCH/ss8/current, a DEFAULT.CRW of count 0) and read the line
// "DISENGAGING KARA." in 14h and combat_state 0 in the name's place; MU-8 (GD-1.0.1 PD-67) ends a
// wreck under a ram order on a crafted installation (SCRATCH/mu8/game: OPSF.MSH) and reads the
// stale order that the next ship_move_update clears.
//
// [DR-1.0.1 #375] JM-1-JM-3 (TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14; coding plan CP_375
// §4): the call hook's record, set by begin, holds every call Mel reports. spelljam_set_mode plays
// sound 6 from normal flight to any nonzero mode, before the range test, with the effects on and
// only then (SM-1-SM-3, JM_3_sound).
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

enum { W = 320, H = 200, SEED = 0x2468ACE1 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 32, LOG_NAME = 160, NO_COLOR = -1 };

static char log_names[LOG_MAX][LOG_NAME];
static int log_colors[LOG_MAX];
static size_t log_n;

static void log_add(const char *text, int color)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
        log_colors[log_n] = color;
    }
    log_n++;
}

// [DR-1.0.1 #163] The strip's observer (below; CP_163 D-5).
static void observe(void);

// The subscriber: each printed line with its colour, each message box.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->text == NULL) {
        return;
    }
    char line[LOG_NAME];
    observe(); // [DR-1.0.1 #163]
    if (ev->kind == EV_TEXT_LINE) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_add(line, g_gfx_color & 0xFF);
    } else if (ev->kind == EV_MESSAGE_BOX) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line, NO_COLOR);
    }
}

// ------------------------------------------------------------------------------ the start

static FONT *f_one;
static DRAWBUF *tgt; // [DR-1.0.1 #163]

// [DR-1.0.1 #163] The strip's crafted images (2 x 1 to 6 x 1 in 27h-2Bh), their colours and
// columns (CP_163 C-8, D-5).
enum {
    C_BOWVW = 0x27,
    C_CLEARVW = 0x2B,
    CLEARVW_X = 0x2C,
    BOWVW_X = 0x41,
    STRIP_END = 0x45,
    RAW_STRIP = 9 + 6
};
static uint8_t raw_strip[5][RAW_STRIP];

static void strip_images_set(void)
{
    for (int i = 0; i < 5; i++) {
        uint8_t *img = raw_strip[i];
        memset(img, 0, RAW_STRIP);
        img[4] = (uint8_t)(2 + i);
        img[6] = 1;
        memset(img + 9, C_BOWVW + i, (size_t)(2 + i));
        g_sf3.view_frame_images[i] = img;
    }
}

// [DR-1.0.1 #163] The strip as the log's entry: clearvw's pixel, "strip bowvw" with bowvw's
// beside it; then row 0 cleared (CP_163 D-5).
static void observe(void)
{
    uint8_t *row = tgt->bits;
    if (row[CLEARVW_X] != C_CLEARVW) {
        return;
    }
    log_add(row[BOWVW_X] == C_BOWVW ? "strip bowvw" : "strip", NO_COLOR);
    memset(row + CLEARVW_X, 0, STRIP_END - CLEARVW_X);
}

// The identity font (gui.controls) for every font: a glyph's rows are its character's code. An
// advance of 4 keeps SS-2's 68-character line within textwin_print's 300 px.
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

// The crafted buttons: the panel's last button (group 63h), the combat and the travel panels' one
// each; the screen's chain starts at the panel's button.
static GADGET b_panel, b_combat, b_nspace;
static GUI_BUTTON b_panel_rec, b_combat_rec, b_nspace_rec;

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
    button_make(&b_panel, &b_panel_rec, 0x30, 200, 0x63, 'A');
    button_make(&b_combat, &b_combat_rec, 0x40, 230, 0x62, 'X');
    button_make(&b_nspace, &b_nspace_rec, 0x41, 260, 0x64, 'Y');
    g_screen_buttons = &b_panel;
    g_panel_last_button = &b_panel;
    g_sf3.combat_buttons = &b_combat;
    g_sf3.nspace_buttons = &b_nspace;
}

// The base state (CP_160 §4).
static void base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    d->sun_dist = 5000;
    d->clock_steps = 0x7FFF;
    d->clock_seconds = 0x7FFF;
    for (int i = 0; i < 20; i++) {
        d->jam_streaks[i].active = (int16_t)(100 + i);
        d->jam_streaks[i].dx = (int16_t)(200 + i);
    }
    for (int i = 0; i < 30; i++) {
        d->space_dust[i].active = (int16_t)(300 + i);
        d->space_dust[i].x = (int16_t)(400 + i);
    }
    g_world.game.ship.speed = 7;
    g_party.crew_positions[2] = 1;
    memcpy(g_party.crew[0].name, "KARA", 5);
    g_prefs.sound = 1;
    buttons_set();
    g_rand.seed = SEED;
    strip_images_set(); // [DR-1.0.1 #163]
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

#ifndef SPACE_JAM_EXITS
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

// Every module the five touch at its program image, in virtual time at 0 on the fixed clock, the
// identity font, a 320 x 200 target current, the log empty, the base state. [maintenance #389]
static void begin(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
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
        f_one = font_make(6, 4);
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
    base();
    rec_start(); // [DR-1.0.1 #375] the record cleared and the hook set
}

#ifndef SPACE_JAM_EXITS

// ------------------------------------------------------------------------------ the checks

static World want;
static World tw, tw_want;

// [DR-1.0.1 #163] spelljam_start, then the observer once more (CP_163 D-5).
static void jam_start(void)
{
    spelljam_start();
    observe();
}

// want = g_world as it is now; the row then writes what it expects into want.
static void want_now(void) { memcpy(&want, &g_world, sizeof want); }

// got equals exp; the first differing byte's offset on stderr if not.
static bool world_same(const World *got, const World *exp, const char *id)
{
    const unsigned char *a = (const unsigned char *)got;
    const unsigned char *b = (const unsigned char *)exp;
    for (size_t i = 0; i < sizeof *got; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "%s: World differs at +%04zX: %02X, want %02X\n", id, i, a[i], b[i]);
            return false;
        }
    }
    return true;
}

#define WORLD_IS(id) EXPECT_TRUE(world_same(&g_world, &want, (id)))

// [DR-1.0.1 #228] Here since the hook no longer compares names (CP_228 §4 JAM).
static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

static void log_dump(void)
{
    fprintf(stderr, "the log (%zu entries):\n", log_n);
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "  %zu %s (%d)\n", i, log_names[i], log_colors[i]);
    }
}

// The log equal to want's n entries; the log on stderr if not.
static bool log_is(const char *const *w, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = is(log_names[i], w[i]);
    }
    if (!ok) {
        fprintf(stderr, "want %zu entries:\n", n);
        for (size_t i = 0; i < n; i++) {
            fprintf(stderr, "  %zu %s\n", i, w[i]);
        }
        log_dump();
    }
    return ok;
}

#define LOG_IS(w) log_is((w), COUNT(w))
#define LOG_EMPTY() EXPECT_TRUE(log_is(NULL, 0))
#define SEED_KEPT() EXPECT_EQ(N(SEED), N(g_rand.seed))

// The calls of name.
static int log_count(const char *name)
{
    int c = 0;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        c += is(log_names[i], name) ? 1 : 0;
    }
    return c;
}

// The index of the first entry name, or log_n.
static size_t log_find(const char *name)
{
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        if (is(log_names[i], name)) {
            return i;
        }
    }
    return log_n;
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

// The clock's rates by mode (sf3-combat.md "Flight modes and the clock"; CP_150) and the speeds of
// modes 1-4 (CP_160 C-1), as literals.
static const int16_t clock_steps_of[5] = {19, 23, 19, 1, 1};
static const int32_t clock_seconds_of[5] = {1, 1, 13, 270, 3240};
static const int16_t speed_of[5] = {0, 15, 250, 2, 24};

// want's ship in mode 1-4: spelljamming, its speed, its clock.
static void want_mode(int16_t mode)
{
    want.dgroup.ship_obj.spelljamming = mode;
    want.dgroup.ship_obj.speed = speed_of[mode];
    want.dgroup.clock_steps = clock_steps_of[mode];
    want.dgroup.clock_seconds = clock_seconds_of[mode];
}

// want's ship in mode 1-4 chosen by the autopilot: jam_mode too.
static void want_jam(uint8_t mode)
{
    want.dgroup.jam_mode = mode;
    want_mode((int16_t)mode);
}

// want's ship put in normal flight: the clock 19/1, spelljamming 0, the 20 streaks' active 0, the
// speed as given.
static void want_normal(int16_t speed)
{
    want.dgroup.ship_obj.spelljamming = 0;
    want.dgroup.ship_obj.speed = speed;
    want.dgroup.clock_steps = 19;
    want.dgroup.clock_seconds = 1;
    for (int i = 0; i < 20; i++) {
        want.dgroup.jam_streaks[i].active = 0;
    }
}

// ------------------------------------------------------------------- SM: spelljam_set_mode

// SM-1: from normal flight (speed 7): modes 1-4 set spelljamming, the speed and the clock; the
// streaks stay.
UTEST(jam, SM_1_modes)
{
    for (int16_t mode = 1; mode <= 4; mode++) {
        begin();
        g_world.dgroup.ship_obj.speed = 7;
        g_prefs.sound = 1; // [DR-1.0.1 #375]
        want_now();
        spelljam_set_mode(mode);
        EXPECT_STREQ("sound 6", rec_text()); // [DR-1.0.1 #375] JM-1
        want_mode(mode);
        WORLD_IS("SM-1");
        LOG_EMPTY();
        SEED_KEPT();
    }
}

// SM-2: mode 0 from mode 3 takes game.ship.speed's byte sign-extended (7; 85h is -123); from
// normal flight the speed stays (99); each the clock 19/1, spelljamming 0, the 20 streaks' active
// 0 ([0] and [19] included), their other fields kept.
UTEST(jam, SM_2_normal)
{
    static const struct {
        int16_t from;
        uint8_t byte;
        int16_t speed, want;
    } rows[3] = {{3, 7, 2, 7}, {3, 0x85, 2, -123}, {0, 7, 99, 99}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.ship_obj.spelljamming = rows[i].from;
        g_world.dgroup.ship_obj.speed = rows[i].speed;
        g_world.game.ship.speed = rows[i].byte;
        g_prefs.sound = 1; // [DR-1.0.1 #375]
        want_now();
        spelljam_set_mode(0);
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] JM-1, JM-2: mode 0, no sound
        want_normal(rows[i].want);
        WORLD_IS("SM-2");
        EXPECT_EQ(N(0), N(g_world.dgroup.jam_streaks[19].active));
        EXPECT_EQ(N(219), N(g_world.dgroup.jam_streaks[19].dx));
        LOG_EMPTY();
        SEED_KEPT();
    }
}

// SM-3: mode 2 (speed 250, the clock preset): 5, -1, 7FFFh and -8000h change nothing.
UTEST(jam, SM_3_out_of_range)
{
    static const int16_t modes[4] = {5, -1, 0x7FFF, -0x8000};
    for (size_t i = 0; i < COUNT(modes); i++) {
        begin();
        g_world.dgroup.ship_obj.spelljamming = 2;
        g_world.dgroup.ship_obj.speed = 250;
        g_prefs.sound = 1; // [DR-1.0.1 #375]
        want_now();
        spelljam_set_mode(modes[i]);
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] JM-2: not from normal flight
        WORLD_IS("SM-3");
        LOG_EMPTY();
    }
}

// [DR-1.0.1 #375] JM-2, JM-3 (CP_375 §4): the effects on. From mode 2 to 3: none. From normal
// flight to 5 and -1: sound 6 each, before the range test, which changes nothing else. From normal
// flight to 1 with the effects off: none.
UTEST(jam, JM_3_sound)
{
    begin();
    g_world.dgroup.ship_obj.spelljamming = 2;
    g_prefs.sound = 1;
    spelljam_set_mode(3);
    EXPECT_EQ(N(3), N(g_world.dgroup.ship_obj.spelljamming));
    EXPECT_STREQ("", rec_text());
    static const int16_t modes[2] = {5, -1};
    for (size_t i = 0; i < COUNT(modes); i++) {
        begin();
        g_prefs.sound = 1;
        spelljam_set_mode(modes[i]);
        EXPECT_EQ(N(0), N(g_world.dgroup.ship_obj.spelljamming));
        EXPECT_STREQ("sound 6", rec_text());
    }
    begin();
    g_prefs.sound = 0;
    spelljam_set_mode(1);
    EXPECT_EQ(N(1), N(g_world.dgroup.ship_obj.spelljamming));
    EXPECT_STREQ("", rec_text());
}

// ------------------------------------------------------------------ TC: ship_turn_to_course

// TC-1: on tw with g_world every byte 5Ah: (heading, course) to the new heading; tw otherwise and
// g_world unchanged.
UTEST(jam, TC_1_turn)
{
    static const struct {
        int16_t heading;
        uint16_t course;
        int16_t want;
    } rows[12] = {{10, 4, 9},        {11, 4, 7},        {4, 10, 8},          {0, 1, 4},
                  {0x204, 4, 0x200}, {0x205, 4, 0x209}, {1, 0x3FE, 0},       {0, 0x3FE, 0x3FF},
                  {0x3FE, 0, 2},     {7, 7, 6},         {0x7FFF, 0x8000, 3}, {0, 0x800, 0x3FF}};
    begin();
    memset(&g_world, 0x5A, sizeof g_world);
    want_now();
    for (size_t i = 0; i < COUNT(rows); i++) {
        memset(&tw, 0, sizeof tw);
        tw.dgroup.ship_obj.heading = rows[i].heading;
        tw.dgroup.course_heading = rows[i].course;
        memcpy(&tw_want, &tw, sizeof tw_want);
        ship_turn_to_course(&tw);
        tw_want.dgroup.ship_obj.heading = rows[i].want;
        EXPECT_TRUE(world_same(&tw, &tw_want, "TC-1"));
        EXPECT_EQ(N(rows[i].want), N(tw.dgroup.ship_obj.heading));
    }
    WORLD_IS("TC-1 g_world");
    LOG_EMPTY();
}

// ------------------------------------------------------------------- MU: ship_move_update

// MU-1: without both a course and the autopilot, and no ram order: only the mode 0 move (speed 3
// stepped as 4 at heading 100h: x 10 to 14).
UTEST(jam, MU_1_no_course)
{
    static const uint8_t rows[3][2] = {{0, 0}, {0, 1}, {1, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->route_legs = rows[i][0];
        d->autopilot = rows[i][1];
        d->jam_mode = 1;
        d->ship_obj.speed = 3;
        d->ship_obj.heading = 0x100;
        d->ship_obj.pos.x = 10;
        want_now();
        ship_move_update();
        want.dgroup.ship_obj.pos.x = 14;
        WORLD_IS("MU-1");
        LOG_EMPTY();
        SEED_KEPT();
    }
}

// A course with the autopilot at heading on course.
static void mu_course(int16_t heading, uint16_t course, uint8_t jam_mode, int16_t mode,
                      int16_t speed)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->autopilot = 1;
    d->ship_obj.heading = heading;
    d->course_heading = course;
    d->jam_mode = jam_mode;
    d->ship_obj.spelljamming = mode;
    d->ship_obj.speed = speed;
}

// MU-2: on course the jam mode is set and spelljamming takes it: jam_mode 1 from mode 4 (speed
// 15, 23/1, the cells moved: cell_y 15); 0 from 4 (game.ship.speed's 5, 19/1, the streaks
// cleared, y 6); 5 from 1 (spelljamming 5, nothing else, no step); heading 100h on course 100h
// (cell_x 15); course 500h is off course at 16 bits (normal flight, the turn: heading FFh).
UTEST(jam, MU_2_on_course)
{
    mu_course(0, 0, 1, 4, 0);
    want_now();
    ship_move_update();
    want_mode(1);
    want.dgroup.ship_obj.pos.cell_y = 15;
    WORLD_IS("MU-2 a");
    LOG_EMPTY();

    mu_course(0, 0, 0, 4, 24);
    g_world.game.ship.speed = 5;
    want_now();
    ship_move_update();
    want_normal(5);
    want.dgroup.ship_obj.pos.y = 6;
    WORLD_IS("MU-2 b");

    mu_course(0, 0, 5, 1, 15);
    want_now();
    ship_move_update();
    want.dgroup.ship_obj.spelljamming = 5;
    WORLD_IS("MU-2 c");

    mu_course(0x100, 0x100, 1, 4, 0);
    want_now();
    ship_move_update();
    want_mode(1);
    want.dgroup.ship_obj.pos.cell_x = 15;
    WORLD_IS("MU-2 d");

    mu_course(0x100, 0x500, 1, 4, 24);
    want_now();
    ship_move_update();
    want_normal(0);
    want.dgroup.ship_obj.heading = 0xFF;
    WORLD_IS("MU-2 e");
    LOG_EMPTY();
    SEED_KEPT();
}

// MU-3: off course: normal flight (game.ship.speed's 9 taken, then 0), the turn, no move: course
// 100h from heading 0 turns to starboard (4); course 4 from heading 10 to port (9).
UTEST(jam, MU_3_off_course)
{
    mu_course(0, 0x100, 4, 4, 24);
    g_world.game.ship.speed = 9;
    want_now();
    ship_move_update();
    want_normal(0);
    want.dgroup.ship_obj.heading = 4;
    WORLD_IS("MU-3 a");

    mu_course(10, 4, 4, 0, 0);
    want_now();
    ship_move_update();
    want_normal(0);
    want.dgroup.ship_obj.heading = 9;
    WORLD_IS("MU-3 b");
    LOG_EMPTY();
    SEED_KEPT();
}

// A ram order (no course) at the enemy offset (dx, dy) in our cell, the course course.
// [DR-1.0.1 #228] The turn rate the row expects starts at the base's 1.
static int want_rate;

static void mu_ram(int32_t dx, int32_t dy, uint16_t course)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    g_world.game.ram_order = 1;
    d->course_heading = course;
    d->enemy_obj.pos.x = dx;
    d->enemy_obj.pos.y = dy;
    want_rate = 1;
}

// [DR-1.0.1 #228] The turn a ram row's helm_turn_to_course makes (CP_228 §4 JAM): none (no call
// or the dead band's helm_idle on the base's frame 0 and rate 1), starboard or port.
enum { RAM_NONE, RAM_RIGHT, RAM_LEFT };

// One ram row: the course after and the turn to it. [DR-1.0.1 #228] helm_faster changes nothing at
// elapsed 0; the turn's ramp from heading 0 at rate 1 gives heading 1 (starboard) or 3FFh (port)
// and rate 2; nothing is logged.
static void ram_check(const char *id, uint16_t course, int turn, int *utest_result)
{
    want.dgroup.course_heading = course;
    if (turn == RAM_RIGHT) {
        want.dgroup.ship_obj.heading = 1;
        want_rate = 2;
    } else if (turn == RAM_LEFT) {
        want.dgroup.ship_obj.heading = 0x3FF;
        want_rate = 2;
    }
    WORLD_IS(id);
    EXPECT_EQ(N(want_rate), N(g_sf3.turn_rate));
    LOG_EMPTY();
    SEED_KEPT();
}

// MU-4: the bearing to the enemy (C-3) from course 0: east 100h, north 0 (no turn), south 200h,
// west 300h, south-east 180h; nearer than 400 the offsets doubled once: (2, 3) 63h (undoubled
// 77h), (-2, 3) 39Dh; (104, 387) at 400 not doubled (2Bh; doubled 2Ah), (53, 396) at 399 doubled
// (15h; undoubled 16h). [DR-1.0.1 #228] The turn by d = 0 - course: 1-1FFh starboard, 200h-3F2h
// port (CP_228 F-6).
UTEST(jam, MU_4_ram_bearing)
{
    static const struct {
        int32_t dx, dy;
        uint16_t course;
        int turn;
    } rows[9] = {
        {1000, 0, 0x100, RAM_RIGHT}, {0, 1000, 0, RAM_NONE},          {0, -1000, 0x200, RAM_LEFT},
        {-1000, 0, 0x300, RAM_LEFT}, {1000, -1000, 0x180, RAM_RIGHT}, {2, 3, 0x63, RAM_RIGHT},
        {-2, 3, 0x39D, RAM_LEFT},    {104, 387, 0x2B, RAM_RIGHT},     {53, 396, 0x15, RAM_RIGHT}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        mu_ram(rows[i].dx, rows[i].dy, 0);
        want_now();
        ship_move_update();
        ram_check("MU-4", rows[i].course, rows[i].turn, utest_result);
    }
}

// MU-5: ram_aim_offset added (F0h at west: 3F0h; FFh at north-west: 7Fh); the enemy one cell
// east at x 0 lies west (the 50000 quirk: 300h); more than 5 off turns (courses FBh and 105h
// kept, FAh and 106h to 100h); 3FEh against 0 counts 3FEh at 16 bits, not 2: a turn.
// [DR-1.0.1 #228] e presets frame_count 5, speed_frame 5 (helm_faster still idle) and turn_rate
// 4: the new course 0 is d 0, so helm_idle shows (helm_frame 5, rate 1).
UTEST(jam, MU_5_ram_offset_and_slack)
{
    mu_ram(-1000, 0, 0);
    g_world.game.ram_aim_offset = 0xF0;
    want_now();
    ship_move_update();
    ram_check("MU-5 a", 0x3F0, RAM_LEFT, utest_result);

    mu_ram(-1000, 1000, 0);
    g_world.game.ram_aim_offset = 0xFF;
    want_now();
    ship_move_update();
    ram_check("MU-5 b", 0x7F, RAM_RIGHT, utest_result);

    mu_ram(0, 0, 0);
    g_world.dgroup.enemy_obj.pos.cell_x = 1;
    want_now();
    ship_move_update();
    ram_check("MU-5 c", 0x300, RAM_LEFT, utest_result);

    static const struct {
        uint16_t course, want;
        int turn;
    } rows[4] = {{0xFB, 0xFB, RAM_NONE},
                 {0xFA, 0x100, RAM_RIGHT},
                 {0x105, 0x105, RAM_NONE},
                 {0x106, 0x100, RAM_RIGHT}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        mu_ram(1000, 0, rows[i].course);
        want_now();
        ship_move_update();
        ram_check("MU-5 d", rows[i].want, rows[i].turn, utest_result);
    }

    mu_ram(0, 1000, 0x3FE);
    g_world.dgroup.frame_count = 5;
    g_world.game.speed_frame = 5;
    g_sf3.turn_rate = 4;
    want_now();
    ship_move_update();
    want.game.helm_frame = 5;
    ram_check("MU-5 e", 0, RAM_NONE, utest_result);
}

// MU-6: the order: helm_faster before the move and the course set before helm_turn_to_course; a
// course with the autopilot takes the course branch (no helm_faster) even with a ram order.
// [DR-1.0.1 #228] a: heading 100h with the enemy east at frame_count 5: helm_faster's change is due
// (elapsed 5 above class 0's 4: speed 1, speed_frame 5) before the move (x + 2); course 100h is
// set before the turn, whose d 0 gives helm_idle (helm_frame 5).
UTEST(jam, MU_6_order)
{
    mu_ram(1000, 0, 0);
    g_world.dgroup.route_legs = 1;
    g_world.dgroup.ship_obj.heading = 0x100;
    g_world.dgroup.frame_count = 5;
    want_now();
    ship_move_update();
    want.dgroup.ship_obj.speed = 1;
    want.game.speed_frame = 5;
    want.dgroup.ship_obj.pos.x = 2;
    want.game.helm_frame = 5;
    ram_check("MU-6 a", 0x100, RAM_NONE, utest_result);

    mu_ram(1000, 0, 0);
    g_world.dgroup.route_legs = 1;
    g_world.dgroup.autopilot = 1;
    want_now();
    ship_move_update();
    want_normal(0);
    WORLD_IS("MU-6 b");
    LOG_EMPTY();
}

// [DR-1.0.1 #160] MU-7 (GD-1.0.1 PD-67; #160 cycle 2, in place of the exits build's X-3 and X-4): a
// ram distance of 0 after the doubling clears the order and steers nothing; the move still runs
// (speed 3 at heading 100h: x + 4), course, heading, speed and ram_aim_offset kept, helm_faster the
// only call. Rows: the wreck's point with no enemy present (the stale order the review found); the
// enemy's system square 65536 east (the squares wrap to 0, doubled too); a SHEAR order (2), which
// shares the field. The next step plays on without the order: no call, x + 4 again. At (1, 0) the
// distance is 1, doubled 2: the order stays and steers (100h). [DR-1.0.1 #228] helm_faster changes
// nothing at elapsed 0 and logs nothing (CP_228 §4 JAM).
UTEST(jam, MU_7_ram_distance_zero)
{
    static const struct {
        uint8_t order;
        int32_t sys_x;
    } rows[3] = {{1, 0}, {1, 65536}, {2, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        mu_ram(0, 0, 0x80);
        WorldDgroup *d = &g_world.dgroup;
        g_world.game.ram_order = rows[i].order;
        g_world.game.ram_aim_offset = 0xF0;
        d->enemy_obj.pos.sys_x = rows[i].sys_x;
        d->ship_obj.speed = 3;
        d->ship_obj.heading = 0x100;
        EXPECT_EQ(N(0), N(d->enemy_present));
        want_now();
        ship_move_update();
        want.game.ram_order = 0;
        want.dgroup.ship_obj.pos.x = 4;
        WORLD_IS("MU-7 cleared");
        LOG_EMPTY();
        ship_move_update();
        want.dgroup.ship_obj.pos.x = 8;
        WORLD_IS("MU-7 next step");
        LOG_EMPTY();
        SEED_KEPT();
    }

    mu_ram(1, 0, 0);
    want_now();
    ship_move_update();
    ram_check("MU-7 distance 1", 0x100, RAM_RIGHT, utest_result);
}

// [DR-1.0.1 #233] SS-8's and MU-8's current game (below).
static bool jam_current(const char *leaf);

// [DR-1.0.1 #233] MU-8's crafted installation (CP_233 §4 MU-8): SCRATCH/mu8/game with OPSF.MSH a
// raw 1 x 1 image, for the panel's redraw at the wreck's end.
static bool mu8_installation(void)
{
    char dir[1024];
    snprintf(dir, sizeof dir, "%s/mu8/game", SJPORT_TEST_SCRATCH);
    char path[1100];
    snprintf(path, sizeof path, "%s/OPSF.MSH", dir);
    static const uint8_t opsf[10] = {0, 0, 0, 0, 1, 0, 1, 0, 0, 0x55};
    files_reset();
    return host_remove_tree(dir) && host_make_dirs(dir) &&
           host_save_file(path, opsf, sizeof opsf) && content_set_installation(dir);
}

// [DR-1.0.1 #233] MU-8 (GD-1.0.1 PD-67, TA-1.0.1.8 §8, §13; CP_233 §4 MU-8): the stale order
// GD-1.0.1 PD-67 meets. A ram order (1, then a shear's 2) stands with the enemy's point on ours as
// the wreck ends (enemy_destroyed 36): the fight ends (combat_state 0, the count 0, the travel
// panel chained) with the order and the enemy's point kept; then ship_move_update clears the order
// and steers nothing, the ship moved as MU-7's (speed 3 at heading 100h: x + 4).
UTEST(jam, MU_8_wreck_stale_order)
{
    static const uint8_t orders[2] = {1, 2};
    for (size_t i = 0; i < COUNT(orders); i++) {
        mu_ram(0, 0, 0x80);
        ASSERT_TRUE(mu8_installation());
        ASSERT_TRUE(jam_current("mu8"));
        WorldDgroup *d = &g_world.dgroup;
        g_world.game.ram_order = orders[i];
        d->combat_state = 1;
        d->enemy_destroyed = 36;
        b_panel.next = &b_combat;
        SPACE_POS point = d->enemy_obj.pos;
        enemy_destroyed_update();
        EXPECT_EQ(N(orders[i]), N(g_world.game.ram_order));
        EXPECT_EQ(0, memcmp(&point, &d->enemy_obj.pos, sizeof point));
        EXPECT_EQ(N(0), N(d->combat_state));
        EXPECT_EQ(N(0), N(d->enemy_destroyed));
        EXPECT_EQ(N(0), N(d->enemy_present));
        EXPECT_TRUE(b_panel.next == &b_nspace);
        d->ship_obj.speed = 3;
        d->ship_obj.heading = 0x100;
        g_world.game.ram_aim_offset = 0xF0;
        log_n = 0;
        want_now();
        ship_move_update();
        want.game.ram_order = 0;
        want.dgroup.ship_obj.pos.x = 4;
        WORLD_IS("MU-8 cleared");
        LOG_EMPTY();
        SEED_KEPT();
    }
}

// ---------------------------------------------------------------- CS: course_steer_update

// CS-1: no course: nothing changes.
UTEST(jam, CS_1_no_course)
{
    begin();
    g_world.dgroup.course_last_dist = 1234;
    g_world.dgroup.sun_dist = 0;
    g_world.dgroup.route_leg = 7;
    want_now();
    course_steer_update();
    WORLD_IS("CS-1");
    LOG_EMPTY();
}

// A course of one leg, the autopilot on, mode 4 at speed 24, the ship at sys (sx, sy) heading h,
// route[0]'s x, y and cells preset 11-14.
static void cs_begin(int32_t sx, int32_t sy, int16_t h)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->autopilot = 1;
    d->ship_obj.spelljamming = 4;
    d->ship_obj.speed = 24;
    d->ship_obj.pos.sys_x = sx;
    d->ship_obj.pos.sys_y = sy;
    d->ship_obj.heading = h;
    d->route[0] = (SPACE_POS){11, 12, 13, 14, 0, 0};
}

// The steer's results in want: the course, the message, the last distance.
static void want_steer(uint16_t course, uint8_t message, int32_t last)
{
    want.dgroup.course_heading = course;
    want.dgroup.course_message = message;
    want.dgroup.course_last_dist = last;
}

// [DR-1.0.1 #228] want's ship aligned by course_align_to_waypoint at the north edge of the
// waypoint's square (CP_228 F-8; the course 0 kept): x, y and cell_x 0, cell_y -25000, sys_x the
// waypoint's, aligned + 1 (the steer then measures from there).
static void want_aligned_north(int32_t sys_x)
{
    SPACE_POS *pos = &want.dgroup.ship_obj.pos;
    pos->x = 0;
    pos->y = 0;
    pos->cell_x = 0;
    pos->cell_y = -25000;
    pos->sys_x = sys_x;
    want.dgroup.course_aligned = (uint8_t)(want.dgroup.course_aligned + 1u);
}

// CS-2: the sun's detour below 305 (sun 300, speed 24, mode 4): route[0] our sys + 2 x 300 along
// heading + 7Fh (the sun to port: x' below 0) or + 381h (x' 0 and up), its x, y and cells 0,
// two legs, nav 3, last -100, then steered to it; at 304 too; not at 305, 10004h or detoured
// already; at -1 a point 2 units off, which the near branch then aligns to; on leg 1 route[0] is
// written but route[1] steered to. [DR-1.0.1 #228] The align is real (CP_228 F-8, course 0:
// north): the far rows' align (dy 0 within the speed) puts the ship on the waypoint's sys_x 0
// (route[1]'s 100 on leg 1), measured again: 0 (mode 3) or 5000 (mode 4); the near row's on 98
// with the cells 25000 off (mode 2); the align's last 25000 keeps the course (no steer).
UTEST(jam, CS_2_detour)
{
    static const struct {
        int32_t sx, sy, heading, sun, detoured, leg, detour, r0x, r0y, course, message, last, align,
            mode, ship_x, ship_y;
    } rows[11] = {
        {100, 0, 0, 300, 0, 0, true, 521, 426, 0x7F, 1, 598, false, 4, 100, 0},
        {-100, 0, 0, 300, 0, 0, true, -522, 426, 0x381, 1, 599, false, 4, -100, 0},
        {0, 100, 0, 300, 0, 0, true, -422, 526, 0x381, 1, 599, false, 4, 0, 100},
        {1, 100, 0, 300, 0, 0, true, 422, 526, 0x7F, 1, 598, false, 4, 1, 100},
        {0, 100, 0x100, 300, 0, 0, true, 426, 521, 0x81, 1, 598, false, 4, 0, 100},
        {100, 0, 0, 304, 0, 0, true, 527, 432, 0x7F, 1, 607, false, 4, 100, 0},
        {100, 0, 0, 305, 0, 0, false, 0, 0, 0, 0, 0, true, 3, 0, 0},
        {100, 0, 0, -1, 0, 0, true, 98, -2, 0, 0, 25000, true, 2, 98, -2},
        {100, 0, 0, 0x10004, 0, 0, false, 0, 0, 0, 0, 0, true, 3, 0, 0},
        {100, 0, 0, 300, 1, 0, false, 0, 0, 0, 0, 0, true, 3, 0, 0},
        {100, 0, 0, 300, 0, 1, true, 521, 426, 0, 0, 5000, true, 4, 100, 0},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        cs_begin(rows[i].sx, rows[i].sy, (int16_t)rows[i].heading);
        WorldDgroup *d = &g_world.dgroup;
        d->sun_dist = rows[i].sun;
        d->sun_detour = (uint8_t)rows[i].detoured;
        d->route_leg = (uint8_t)rows[i].leg;
        d->course_last_dist = -100;
        if (rows[i].leg == 1) {
            d->route[1] = (SPACE_POS){0, 0, 0, 0, 100, 5000};
        }
        want_now();
        course_steer_update();
        if (rows[i].detour) {
            want.dgroup.route[0] = (SPACE_POS){0, 0, 0, 0, rows[i].r0x, rows[i].r0y};
            want.dgroup.route_legs = 2;
            want.dgroup.sun_detour = 1;
            want.dgroup.nav_message = 3;
        }
        if (rows[i].align) {
            want_aligned_north(rows[i].ship_x);
        }
        want.dgroup.ship_obj.pos.sys_y = rows[i].ship_y;
        want_jam((uint8_t)rows[i].mode);
        want_steer((uint16_t)rows[i].course, (uint8_t)rows[i].message, rows[i].last);
        WORLD_IS("CS-2");
        EXPECT_EQ(N(rows[i].align ? 1 : 0), N(g_world.dgroup.course_aligned));
        LOG_EMPTY();
        SEED_KEPT();
    }
}

// CS-3: within 10 system units the cells decide (exact sys: cells 6999 mode 1, 7000 mode 2, with
// no align); (3, 4) and (9, 0) aligned there, the ship's sys set; 10 is far (aligned 1: mode 3);
// 65536 east wraps its square to 0: aligned there. The last distance 7000 keeps the course.
// [DR-1.0.1 #228] The align is real (CP_228 F-8): course 123h is east, so the cells are left at
// (-25000, 0), 25000 off (mode 2), the course 100h with the message + 1 (degrees 90 against 102),
// x and y 0, aligned 1, last 25000.
UTEST(jam, CS_3_near)
{
    static const struct {
        int32_t sx, cx;
        int32_t sy;
        uint8_t aligned;
        bool align;
        uint8_t mode;
        int32_t last;
    } rows[6] = {{0, 6999, 0, 0, false, 1, 6999}, {0, 7000, 0, 0, false, 2, 7000},
                 {3, 0, 4, 0, true, 2, 25000},    {9, 0, 0, 0, true, 2, 25000},
                 {10, 0, 0, 1, false, 3, 10},     {65536, 0, 0, 0, true, 2, 25000}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        cs_begin(0, 0, 0);
        WorldDgroup *d = &g_world.dgroup;
        d->route[0] = (SPACE_POS){0, 0, rows[i].cx, 0, rows[i].sx, rows[i].sy};
        d->course_aligned = rows[i].aligned;
        d->course_last_dist = 7000;
        d->course_heading = 0x123;
        want_now();
        course_steer_update();
        want_jam(rows[i].mode);
        want.dgroup.course_last_dist = rows[i].last;
        if (rows[i].align) {
            SPACE_POS *pos = &want.dgroup.ship_obj.pos;
            pos->x = 0;
            pos->y = 0;
            pos->cell_x = -25000;
            pos->cell_y = 0;
            pos->sys_x = rows[i].sx;
            pos->sys_y = rows[i].sy;
            want.dgroup.course_aligned = 1;
            want.dgroup.course_heading = 0x100;
            want.dgroup.course_message = 1;
        }
        WORLD_IS("CS-3");
        LOG_EMPTY();
    }
}

// CS-4: far, not aligned, speed 24 (before the mode): an axis' Borland labs below the speed aligns
// (23 yes, 24 no, either axis); aligned 1 never; speed -2 never; 80000000h's labs stays negative
// and aligns; 49 mode 3, 50 mode 4. [DR-1.0.1 #228] The align is real (CP_228 F-8, course 0:
// north): the ship goes to the waypoint's sys_x, cells (0, -25000), and is measured again: dy alone
// (100: mode 4; 23: mode 3), the align's last 25000 keeping the course 0 (no steer). The old
// "moved" row goes: every align now moves the ship.
UTEST(jam, CS_4_far)
{
    static const struct {
        int32_t rx, ry, aligned, speed, align, mode, course, message, last;
    } rows[9] = {
        {23, 100, 0, 24, true, 4, 0, 0, 100},        {24, 100, 0, 24, false, 4, 0x26, 1, 102},
        {100, 23, 0, 24, true, 3, 0, 0, 23},         {100, 24, 0, 24, false, 4, 0xDA, 1, 102},
        {23, 100, 1, 24, false, 4, 0x25, 1, 102},    {0, 100, 0, -2, false, 4, 0, 0, 100},
        {INT32_MIN, 100, 0, 24, true, 4, 0, 0, 100}, {49, 0, 1, 24, false, 3, 0x100, 1, 49},
        {50, 0, 1, 24, false, 4, 0x100, 1, 50},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        cs_begin(0, 0, 0);
        WorldDgroup *d = &g_world.dgroup;
        d->route[0] = (SPACE_POS){0, 0, 0, 0, rows[i].rx, rows[i].ry};
        d->course_aligned = (uint8_t)rows[i].aligned;
        d->course_last_dist = -100;
        d->ship_obj.speed = (int16_t)rows[i].speed;
        want_now();
        course_steer_update();
        if (rows[i].align) {
            want_aligned_north(rows[i].rx);
        }
        want_jam((uint8_t)rows[i].mode);
        want_steer((uint16_t)rows[i].course, (uint8_t)rows[i].message, rows[i].last);
        WORLD_IS("CS-4");
        LOG_EMPTY();
    }
}

// CS-5: the steer (far rows aligned 1): d 100 against last 97 steers, 98 does not, 7FFFFFFFh + 2
// wraps and steers; cells (1, 1) doubled 9 times to 400 (80h: one doubling gives 100h); cells
// (0, 0) take 400 (0, no division by 0); the message + 1 when the degrees change (course 2 is 0
// degrees as 0 is, 3 is 1; FFh wraps to 0); the bearings east, south, west, south-west (last 141).
UTEST(jam, CS_5_steer)
{
    static const struct {
        int32_t rx, ry, cx, cy, last, course, message, want_course, want_message, want_last, mode;
    } rows[12] = {
        {0, 100, 0, 0, 97, 0x80, 0, 0, 1, 100, 4},
        {0, 100, 0, 0, 98, 0x80, 0, 0x80, 0, 100, 4},
        {0, 100, 0, 0, 0x7FFFFFFF, 0x80, 0, 0, 1, 100, 4},
        {0, 0, 1, 1, -100, 0, 0, 0x80, 1, 1, 1},
        {0, 0, 0, 0, -100, 0x80, 0, 0, 1, 0, 1},
        {0, 100, 0, 0, -100, 2, 0, 0, 0, 100, 4},
        {0, 100, 0, 0, -100, 3, 0, 0, 1, 100, 4},
        {0, 100, 0, 0, -100, 3, 0xFF, 0, 0, 100, 4},
        {100, 0, 0, 0, -100, 0, 0, 0x100, 1, 100, 4},
        {0, -100, 0, 0, -100, 0, 0, 0x200, 1, 100, 4},
        {-100, 0, 0, 0, -100, 0, 0, 0x300, 1, 100, 4},
        {-100, -100, 0, 0, -100, 0, 0, 0x280, 1, 141, 4},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        cs_begin(0, 0, 0);
        WorldDgroup *d = &g_world.dgroup;
        d->route[0] = (SPACE_POS){0, 0, rows[i].cx, rows[i].cy, rows[i].rx, rows[i].ry};
        d->course_aligned = 1;
        d->course_last_dist = rows[i].last;
        d->course_heading = (uint16_t)rows[i].course;
        d->course_message = (uint8_t)rows[i].message;
        want_now();
        course_steer_update();
        want_jam((uint8_t)rows[i].mode);
        want_steer((uint16_t)rows[i].want_course, (uint8_t)rows[i].want_message, rows[i].want_last);
        WORLD_IS("CS-5");
        LOG_EMPTY();
    }
}

// ---------------------------------------------------------------------- SS: spelljam_start

// SS-1: no helmsman: the box, nothing else (collision 7 kept: no test), with or without a course.
UTEST(jam, SS_1_no_helmsman)
{
    for (uint8_t legs = 0; legs <= 1; legs++) {
        begin();
        g_party.crew_positions[2] = 0;
        g_world.dgroup.route_legs = legs;
        g_world.game.collision = 7;
        g_world.dgroup.ship_obj.view = 0x300;
        queue(6, 0x0D);
        want_now();
        jam_start();
        WORLD_IS("SS-1");
        static const char *const w[1] = {"box: CAN'T SPELLJAM WITHOUT A HELMSMAN."};
        EXPECT_TRUE(LOG_IS(w));
        SEED_KEPT();
    }
}

// SS-2: too close (5000, 1100): a planet at the ship, the enemy at 4999, a debris of size 1101 at
// 2499 (the range halved: 2500; its active set); the line in 14h, collision 0, nothing else; a
// 26-byte name without its NUL printed whole.
UTEST(jam, SS_2_too_close)
{
    static const char *const lines[4] = {
        "line: SORRY KARA, TOO CLOSE TO A PLANET TO SPELLJAM.",
        "line: SORRY KARA, TOO CLOSE TO A SHIP TO SPELLJAM.",
        "line: SORRY KARA, TOO CLOSE TO AN ASTEROID TO SPELLJAM.",
        "line: SORRY ABCDEFGHIJKLMNOPQRSTUVWXYZ, TOO CLOSE TO A PLANET TO SPELLJAM."};
    for (uint8_t legs = 0; legs <= 1; legs++) {
        for (size_t i = 0; i < COUNT(lines); i++) {
            begin();
            WorldDgroup *d = &g_world.dgroup;
            d->route_legs = legs;
            d->ship_obj.view = 0x300;
            d->autopilot = 1;
            if (i == 0 || i == 3) {
                d->planet_count = 1;
            } else if (i == 1) {
                d->enemy_present = 1;
                d->enemy_obj.pos.x = 4999;
            } else {
                d->debris_max = 1;
                d->debris[0].view = 1;
                d->debris[0].speed = 1;
                d->debris[0].size = 1101;
                d->debris[0].pos.x = 2499;
            }
            if (i == 3) {
                memcpy(g_party.crew[0].name, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 26);
            }
            want_now();
            jam_start();
            if (i == 2) {
                want.dgroup.debris[0].active = 1;
            }
            WORLD_IS("SS-2");
            EXPECT_TRUE(log_is(&lines[i], 1));
            EXPECT_EQ(N(0x14), N(log_colors[0]));
            SEED_KEPT();
        }
    }
}

// SS-3: without a course: the view 0, the 30 dust' active 0 ([0] and [29]), a field left (1 and 2
// to 3, 0 kept), the autopilot off, mode 4 (24, 1/3240); the course fields and the ETA kept; no
// stub reached.
UTEST(jam, SS_3_manual)
{
    static const uint8_t fields[3] = {0, 1, 2};
    for (size_t i = 0; i < COUNT(fields); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->ship_obj.view = 0x300;
        d->in_asteroid_field = fields[i];
        d->autopilot = (uint8_t)(i == 2 ? 1 : 0);
        d->course_message = 9;
        d->course_aligned = 1;
        d->sun_detour = 1;
        d->course_last_dist = 5000;
        d->course_heading = 0x123;
        g_world.game.eta_days = 5;
        g_world.game.eta_hours = 6;
        want_now();
        jam_start();
        want.dgroup.ship_obj.view = 0;
        for (int k = 0; k < 30; k++) {
            want.dgroup.space_dust[k].active = 0;
        }
        want.dgroup.in_asteroid_field = (uint8_t)(fields[i] != 0 ? 3 : 0);
        want.dgroup.autopilot = 0;
        want_mode(4);
        WORLD_IS("SS-3");
        EXPECT_EQ(N(0), N(g_world.dgroup.space_dust[29].active));
        EXPECT_EQ(N(429), N(g_world.dgroup.space_dust[29].x));
        LOG_EMPTY();
        SEED_KEPT();
    }
}

// SS-4: the mission's day forced when active, without flags bit 0 and state bit 3, on both
// branches.
UTEST(jam, SS_4_mission)
{
    static const struct {
        uint8_t active, flags, state, forced;
    } rows[6] = {{1, 0, 0, 1}, {0, 0, 0, 0}, {1, 1, 0, 0},
                 {1, 2, 0, 1}, {1, 0, 8, 0}, {1, 0, 7, 1}};
    for (uint8_t legs = 0; legs <= 1; legs++) {
        for (size_t i = 0; i < COUNT(rows); i++) {
            begin();
            WorldDgroup *d = &g_world.dgroup;
            d->route_legs = legs;
            d->route[0].sys_x = 1000;
            d->route[0].sys_y = 1000;
            MISSION *m = &g_world.game.mission;
            m->active = rows[i].active;
            m->flags = rows[i].flags;
            m->state = rows[i].state;
            jam_start();
            EXPECT_EQ(N(rows[i].forced), N(d->day_update_forced));
        }
    }
}

// SS-5: with a course to (1000, 1000): message 2 then the steer's + 1 (3), not aligned, no detour,
// the autopilot on, mode 4, the course 80h, last 1414, jam_mode 4, the ETA (1, 22) before
// view_frame_draw, the mission's day after it. [DR-1.0.1 #163] The redraw the strip, clearvw alone
// (spelljamming); the ETA's and the day's order to it no longer show (CP_163 R-3).
UTEST(jam, SS_5_course)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->route[0] = (SPACE_POS){0, 0, 0, 0, 1000, 1000};
    d->course_message = 9;
    d->course_aligned = 1;
    d->sun_detour = 1;
    d->course_last_dist = 5000;
    d->ship_obj.view = 0x300;
    g_world.game.mission.active = 1;
    want_now();
    jam_start();
    want.dgroup.ship_obj.view = 0;
    for (int k = 0; k < 30; k++) {
        want.dgroup.space_dust[k].active = 0;
    }
    want.dgroup.course_aligned = 0;
    want.dgroup.sun_detour = 0;
    want.dgroup.autopilot = 1;
    want_jam(4);
    want_steer(0x80, 3, 1414);
    want.game.eta_days = 1;
    want.game.eta_hours = 22;
    want.dgroup.day_update_forced = 1;
    WORLD_IS("SS-5");
    static const char *const w[1] = {"strip"};
    EXPECT_TRUE(LOG_IS(w));
    SEED_KEPT();
}

// SS-6: the steer runs after mode 4 (speed 24 at the align: (23, 100) aligns, ETA (0, 3)); the
// ETA reads route[0] after a detour (521, 426: (0, 19)) and on leg 1 ((1000, 1000): (1, 22), the
// course to route[1]). [DR-1.0.1 #228] The align is real (CP_228 F-8): at speed 24 the ship is
// put on sys_x 23 with cells (0, -25000), aligned 1 (at 7 neither axis would align); its course
// stays 0. Row 3's route[1] is (9000, 9000), within the speed on no axis: the course 80h, last
// 12727.
UTEST(jam, SS_6_order)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->ship_obj.speed = 7;
    d->route_legs = 1;
    d->route[0] = (SPACE_POS){0, 0, 0, 0, 23, 100};
    jam_start();
    EXPECT_EQ(N(23), N(d->ship_obj.pos.sys_x));
    EXPECT_EQ(N(0), N(d->ship_obj.pos.cell_x));
    EXPECT_EQ(N(-25000), N(d->ship_obj.pos.cell_y));
    EXPECT_EQ(N(1), N(d->course_aligned));
    EXPECT_EQ(N(0), N(d->course_heading));
    EXPECT_EQ(N(0), N(g_world.game.eta_days));
    EXPECT_EQ(N(3), N(g_world.game.eta_hours));
    static const char *const w[1] = {"strip"}; // [DR-1.0.1 #163] [DR-1.0.1 #228]
    EXPECT_TRUE(LOG_IS(w));

    begin();
    d->route_legs = 1;
    d->sun_dist = 300;
    d->ship_obj.pos.sys_x = 100;
    d->route[0] = (SPACE_POS){0, 0, 0, 0, 5000, 5000};
    jam_start();
    EXPECT_EQ(N(521), N(d->route[0].sys_x));
    EXPECT_EQ(N(426), N(d->route[0].sys_y));
    EXPECT_EQ(N(2), N(d->route_legs));
    EXPECT_EQ(N(0x7F), N(d->course_heading));
    EXPECT_EQ(N(0), N(g_world.game.eta_days));
    EXPECT_EQ(N(19), N(g_world.game.eta_hours));

    begin();
    d->route_legs = 2;
    d->route_leg = 1;
    d->route[0] = (SPACE_POS){0, 0, 0, 0, 1000, 1000};
    d->route[1] = (SPACE_POS){0, 0, 0, 0, 9000, 9000};
    jam_start();
    EXPECT_EQ(N(0), N(d->course_aligned));
    EXPECT_EQ(N(0x80), N(d->course_heading));
    EXPECT_EQ(N(12727), N(d->course_last_dist));
    EXPECT_EQ(N(1), N(g_world.game.eta_days));
    EXPECT_EQ(N(22), N(g_world.game.eta_hours));
}

// SS-7: the ETA by the offset from route[0]: 27 one hour, 26 none, 640 23 hours, 641 a day;
// (300, 400) by dist_approx's 475: 17 hours; 524288 east wraps the 32-bit shift: (-818, -19).
// [DR-1.0.1 #228] The rows with an axis within the speed (the first four, dy 0) preset course 100h,
// so the real align (east: sys_y set) keeps their x offset and the ETA (CP_228 F-8).
UTEST(jam, SS_7_eta)
{
    static const struct {
        int32_t dx, dy;
        int16_t days, hours;
    } rows[6] = {{27, 0, 0, 1},  {26, 0, 0, 0},     {640, 0, 0, 23},
                 {641, 0, 1, 0}, {300, 400, 0, 17}, {524288, 1000, -818, -19}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->route_legs = 1;
        d->route[0] = (SPACE_POS){0, 0, 0, 0, -rows[i].dx, -rows[i].dy};
        if (rows[i].dy == 0) {
            d->course_heading = 0x100;
        }
        jam_start();
        EXPECT_EQ(N(rows[i].days), N(g_world.game.eta_days));
        EXPECT_EQ(N(rows[i].hours), N(g_world.game.eta_hours));
    }
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// The sandbox's files for button_panel_redraw's OPSF.MSH.
static bool sandbox(void)
{
    files_reset();
    files_set_places(NULL);
    return content_set_installation(game_dir());
}

// [DR-1.0.1 #233] A current game SCRATCH/<leaf>/current holding a DEFAULT.CRW of count 0, which
// combat_disengage's and the wreck's store and the reload open (CP_233 §4 SS-8, MU-8).
static bool jam_current(const char *leaf)
{
    static char dir[1024];
    snprintf(dir, sizeof dir, "%s/%s/current", SJPORT_TEST_SCRATCH, leaf);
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

// SS-8 (sandbox: button_panel_redraw loads OPSF.MSH): without a course and the combat panel
// shown: the travel panel chained, the dispatcher reset, combat_disengage last; in combat with the
// travel panel shown: nothing; with a course in combat: the same, combat_disengage before
// view_frame_draw; out of combat: nothing. [DR-1.0.1 #233] combat_disengage is ported (CP_233 §4
// SS-8): on jam_current's DEFAULT.CRW of count 0 its line "DISENGAGING KARA." in 14h stands in its
// name's place, and combat_state is 0.
UTEST(jam, SS_8_disengage)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's OPSF.MSH");
    }
    begin();
    ASSERT_TRUE(sandbox());
    ASSERT_TRUE(jam_current("ss8")); // [DR-1.0.1 #233]
    b_panel.next = &b_combat;
    g_gui_active = &b_panel;
    g_gui_state = 4;
    jam_start();
    EXPECT_TRUE(b_panel.next == &b_nspace);
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(N(0), N(g_gui_state));
    static const char *const w1[1] = {"line: DISENGAGING KARA."}; // [DR-1.0.1 #233]
    EXPECT_TRUE(LOG_IS(w1));
    EXPECT_EQ(N(0x14), N(log_colors[0]));
    EXPECT_EQ(N(0), N(g_world.dgroup.combat_state));
    EXPECT_EQ(N(4), N(g_world.dgroup.ship_obj.spelljamming));

    begin();
    ASSERT_TRUE(sandbox());
    g_world.dgroup.combat_state = 1;
    b_panel.next = &b_nspace;
    jam_start();
    EXPECT_TRUE(b_panel.next == &b_nspace);
    LOG_EMPTY();

    begin();
    ASSERT_TRUE(sandbox());
    ASSERT_TRUE(jam_current("ss8")); // [DR-1.0.1 #233]
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->route[0] = (SPACE_POS){0, 0, 0, 0, 1000, 1000};
    d->combat_state = 1;
    b_panel.next = &b_combat;
    g_gui_active = &b_panel;
    g_gui_state = 4;
    jam_start();
    EXPECT_TRUE(b_panel.next == &b_nspace);
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(N(0), N(g_gui_state));
    // [DR-1.0.1 #163] [DR-1.0.1 #233] The disengage's line in its name's place (CP_233 §4 SS-8).
    static const char *const w2[2] = {"line: DISENGAGING KARA.", "strip"};
    EXPECT_TRUE(LOG_IS(w2));
    EXPECT_EQ(N(0x14), N(log_colors[0]));
    EXPECT_EQ(N(0), N(d->combat_state));

    begin();
    ASSERT_TRUE(sandbox());
    d->route_legs = 1;
    d->route[0] = (SPACE_POS){0, 0, 0, 0, 1000, 1000};
    b_panel.next = &b_combat;
    jam_start();
    EXPECT_TRUE(b_panel.next == &b_combat);
    EXPECT_EQ(N(0), N(log_count("line: DISENGAGING KARA."))); // [DR-1.0.1 #233]
    EXPECT_EQ(N(log_n - 1), N(log_find("strip")));            // [DR-1.0.1 #163]
}

// [DR-1.0.1 #171] SS-10 (sandbox, as SS-8): with a course in combat and the combat panel shown,
// the travel button, shown with an image label, is drawn (CP_160 C-6: the buttons first, then
// the reset): its rectangle at (260, 150), 20 x 16, painted EEh before, is drawn over (the audit's
// DEL-0addd1b4 leaves it); view_frame_draw's strip is on row 0, away from it.
// [DR-1.0.1 #233] The disengage is real: its current game is jam_current's (CP_233 §4 SS-8).
static bool ss10_drawn(void)
{
    for (int y = 150; y < 166; y++) {
        for (int x = 260; x < 280; x++) {
            if (tgt->bits[y * W + x] != 0xEE) {
                return true;
            }
        }
    }
    return false;
}

UTEST(jam, SS_10_course_buttons_drawn)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's OPSF.MSH");
    }
    begin();
    ASSERT_TRUE(sandbox());
    ASSERT_TRUE(jam_current("ss10")); // [DR-1.0.1 #233] the real disengage's DEFAULT.CRW
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->route[0] = (SPACE_POS){0, 0, 0, 0, 1000, 1000};
    d->combat_state = 1;
    b_panel.next = &b_combat;
    for (int y = 150; y < 166; y++) {
        memset(tgt->bits + y * W + 260, 0xEE, 20);
    }
    ASSERT_FALSE(ss10_drawn());
    // Shown, its label a raw 2 x 2 image of 77h (the crafted buttons are hidden: flags 80h).
    static uint8_t label[9 + 4] = {0, 0, 0, 0, 2, 0, 2, 0, 0, 0x77, 0x77, 0x77, 0x77};
    b_nspace.flags = 0;
    b_nspace_rec.label = label;
    jam_start();
    EXPECT_TRUE(b_panel.next == &b_nspace);
    EXPECT_TRUE(ss10_drawn());
}

// SS-9: with a course out of combat the panel is not read: NULL runs.
UTEST(jam, SS_9_course_no_panel)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->route_legs = 1;
    d->route[0] = (SPACE_POS){0, 0, 0, 0, 1000, 1000};
    g_panel_last_button = NULL;
    jam_start();
    EXPECT_EQ(N(4), N(d->ship_obj.spelljamming));
    EXPECT_EQ(N(1), N(d->autopilot));
    static const char *const w[1] = {"strip"}; // [DR-1.0.1 #163]
    EXPECT_TRUE(LOG_IS(w));
}

#else

// ---------------------------------------------------- suite jam_exit: one process for each case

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

// X-1: spelljam_start without a course and no panel button.
UTEST(jam_exit, X_1_manual_no_panel)
{
    (void)utest_result;
    exit_begin();
    g_panel_last_button = NULL;
    mark("X-1");
    spelljam_start();
    fatal_returned();
}

// X-2: spelljam_start with a course in combat and no panel button.
UTEST(jam_exit, X_2_course_combat_no_panel)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.route_legs = 1;
    g_world.dgroup.combat_state = 1;
    g_panel_last_button = NULL;
    mark("X-2");
    spelljam_start();
    fatal_returned();
}

// X-3 and X-4 (a ram distance of 0) are space.jam's MU-7 since GD-1.0.1 PD-67 (#160 cycle 2).

// A course at leg.
static void exit_leg(const char *id, uint8_t leg)
{
    exit_begin();
    g_world.dgroup.route_legs = 1;
    g_world.dgroup.route_leg = leg;
    mark(id);
    course_steer_update();
    fatal_returned();
}

// X-5: course_steer_update at leg 2.
UTEST(jam_exit, X_5_leg_2)
{
    (void)utest_result;
    exit_leg("X-5", 2);
}

// X-6: course_steer_update at leg FFh (the original's signed index -1).
UTEST(jam_exit, X_6_leg_ff)
{
    (void)utest_result;
    exit_leg("X-6", 0xFF);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_jam: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
