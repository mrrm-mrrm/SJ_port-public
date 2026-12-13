// [DR-1.0.1 #153] [DR-1.0.1 #160] [DR-1.0.1 #163] [DR-1.0.1 #225] space.travel (TA-1.0.1.6 §4.1,
// §4.3, §4.6, §8, AD-2, AD-8; GD-1.0.1 RL-1, RL-4, RL-10, §13 "Travel, time and air"; coding plan
// CP_153 §4): game/space's travel_day_update, asteroid_field_enter and travel_skip_to_destination
// (SJ_decomp src/sf3/CODE_04E5.c and SF3's disassembly; docs/game/sf3-travel.md "Travel by days",
// "Quirks"; tools/scenarios/p704_travel and its saves P704TA.GSF and P704TB.GSF, decoded by
// tools/fmt/save.py, as literals in SK-1).
//
// Every case starts from the program image of every module the three touch (begin), in virtual
// time on a fixed clock, with the identity font for every font and a 320 x 200 target current, then
// space_calendar_init. One log holds, in call order, "line: <text>" for each EV_TEXT_LINE with the
// colour it was drawn in; consecutive repeats collapse to "name*N" ([maintenance #389] no hook).
// The recorders day_rec and minute_rec, subscribed after SF3's updates when a case asks, record
// (day, encounter_day) and (day, year, air) at each run. The base state: two planets, no planet
// image, sun_dist 5000, difficulty 1, no mission (planet2 9), story stage 0, one day passed
// (encounter_day 4, day 5), the crew's identify_used 1-10, bridge position 5 filled, the seed SEED.
// Every case checks the stream by the test's own Borland generator, its seeds found by the rolls it
// names. The expected values are the docs', the disassembly's and the saves' literals; nothing
// expected is computed by src/.
//
// Built a second time with SPACE_TRAVEL_EXITS as test_space_travel_exits, whose travel_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #160] spelljam_set_mode is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_160 D-10): it
// leaves no name, and AF-4 reads its normal flight from the speed, the clock and the streaks; the
// ship is then no longer spelljamming, so the field's spelljamming branch (CP_153 R-1) is not run.
//
// [DR-1.0.1 #163] debris_spawn and view_frame_draw are ported (TA-1.0.1.6 §4.6, §10; coding plan
// CP_163 D-5, D-8): neither leaves a name. The base gives the frame strip crafted raw images
// (view_frame_images [0]-[4]: 2 x 1 to 6 x 1 in 27h-2Bh), and an observer, run before each stub's
// name and each line and once after the call, logs "strip" (clearvw's pixel at (2Ch, 0)) with the
// direction frame drawn beside it ("strip bowvw") and clears the row. The field's six spawns show
// as their slots and their draws (5 each, after each distance roll: the encounter's roll the 38th
// draw), and debris 0's place by a seed whose heading roll is 20 (heading 200h): straight ahead at
// the distance less the move, speed + 1 (CP_153 R-1's spawns made visible).
//
// [DR-1.0.1 #225] encounter_start is ported (TA-1.0.1.8 §5, §10; coding plan CP_225 §4 EA-T): it
// leaves no name, so every row that reaches it runs the real encounter on the sandbox
// (SJPORT_GAME_DIR; skipped without it; enc_fixture): SCRATCH/enc the current game with the
// sandbox's DEFAULT.CRW, .PTY and .PIM, CAPLOG.TMP fresh, the panel and the combat buttons of
// sysmenu_load, our ship's and the enemy's icon 0 crafted raw images. A time observer's anchor,
// the first present that finds the status box's layer with combat_state 0, logs "encounter",
// counts it, records there what the hook recorded at encounter_start (encounter_day, travel_days,
// story_trigger, mission_encounter) and the seed, and mutes the log (the strip it draws among it)
// until the box is gone; the log's ": Encountered a " append is flagged even then. A row's stream
// check moves to the anchor's seed (ANCHOR_DRAWS: the encounter's draws come after), and the
// encounter sets combat_state 1 itself (the hook's combat flag goes) and resets our ship's x, y
// to 0 (SK-4, SK-6, SK-11: sf3-encounters.md step 8).
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook function goes; the log stays with its other writers. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/content/content.h" // [DR-1.0.1 #225]
#include "engine/files/files.h"     // [DR-1.0.1 #225]
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/events/events.h"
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

enum { LOG_MAX = 64, LOG_NAME = 96, NO_COLOR = -1, REC_MAX = 8 };

static char log_names[LOG_MAX][LOG_NAME];
static int log_reps[LOG_MAX];
static int log_colors[LOG_MAX];
static size_t log_n;

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

// Appends text with its colour; a repeat of the last entry counts there.
// [DR-1.0.1 #225] The log's mute while the encounter's box stands (below; CP_225 EA-T).
static bool enc_muted(void);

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

// [maintenance #389] What the anchor records at the encounter; the recorders' rows.
// [DR-1.0.1 #225] The encounter's anchor (time_seen) records and counts in place of the hook, its
// seed and the log's mute with it (CP_225 EA-T).
typedef struct Hook {
    bool armed, muted, logged;
    uint32_t anchor_seed;
    int encounters;
    int16_t encounter_day, travel_days, story_trigger;
    uint8_t mission_encounter;
    size_t n_day, n_minute;
    int16_t day_rec[REC_MAX][2];
    int16_t minute_rec[REC_MAX][3];
} Hook;

static Hook hk;

// [DR-1.0.1 #163] The strip's observer (below; CP_163 D-5).
static void observe(void);

// The subscriber: each printed line with its colour.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_LOG_APPEND && ev->text != NULL &&
        strncmp(ev->text, ": Encountered a ", 16) == 0) { // [DR-1.0.1 #225]
        hk.logged = true;
    }
    if (ev->text == NULL || ev->kind != EV_TEXT_LINE) {
        return;
    }
    char line[LOG_NAME];
    observe(); // [DR-1.0.1 #163]
    snprintf(line, sizeof line, "line: %s", ev->text);
    log_push(line, g_gfx_color & 0xFF);
}

// ------------------------------------------------------------------------------ the start

static FONT *f_one;
static DRAWBUF *tgt;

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
    if (enc_muted()) { // [DR-1.0.1 #225] the encounter's strip, drawn under its box
        memset(row + CLEARVW_X, 0, STRIP_END - CLEARVW_X);
        return;
    }
    if (row[CLEARVW_X] != C_CLEARVW) {
        return;
    }
    log_push(row[BOWVW_X] == C_BOWVW ? "strip bowvw" : "strip", NO_COLOR);
    memset(row + CLEARVW_X, 0, STRIP_END - CLEARVW_X);
}

// [DR-1.0.1 #225] The encounter's anchor (CP_225 EA-T): once armed, the first present that finds
// the status box's layer with combat_state 0: "encounter" logged and counted, the hook's former
// reads and the seed, the log muted.
static void time_seen(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    // The box gone (its closing present): the strip the encounter drew under it cleared.
    if (hk.muted && g_gui_status_layer == NULL) {
        hk.muted = false;
        memset(tgt->bits + CLEARVW_X, 0, STRIP_END - CLEARVW_X);
    }
    if (!hk.armed || hk.muted || hk.encounters != 0 || g_gui_status_layer == NULL ||
        g_world.dgroup.combat_state != 0) {
        return;
    }
    log_push("encounter", NO_COLOR);
    hk.encounters++;
    hk.encounter_day = g_world.game.encounter_day;
    hk.travel_days = g_world.game.travel_days;
    hk.story_trigger = g_world.dgroup.story_trigger;
    hk.mission_encounter = g_world.game.mission_encounter;
    hk.anchor_seed = g_rand.seed;
    hk.muted = true;
}

// [DR-1.0.1 #225] True while the encounter's box stands after the anchor.
static bool enc_muted(void)
{
    if (hk.muted && g_gui_status_layer == NULL) {
        hk.muted = false;
    }
    return hk.muted;
}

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

// The base state (CP_153 §4).
static void base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    d->planet_count = 2;
    d->sun_dist = 5000;
    g_prefs.difficulty = 1;
    g_world.game.mission.planet2 = 9;
    g_world.game.encounter_day = 4;
    d->day = 5;
    for (int i = 0; i < 10; i++) {
        g_party.crew[i].identify_used = (int16_t)(i + 1);
    }
    g_party.crew_positions[5] = 1;
    g_rand.seed = SEED;
    memset(&hk, 0, sizeof hk);
    strip_images_set(); // [DR-1.0.1 #163]
}

// Every module the three touch at its program image, in virtual time at 0 on the fixed clock, the
// identity font, a 320 x 200 target current, the log empty, SF3's subscriptions,
// the base state. [maintenance #389]
static void begin(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL); // [DR-1.0.1 #225]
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

#ifndef SPACE_TRAVEL_EXITS

// The recorders, subscribed after SF3's updates (rec_on).
static void day_rec(void)
{
    if (hk.n_day < REC_MAX) {
        hk.day_rec[hk.n_day][0] = g_world.dgroup.day;
        hk.day_rec[hk.n_day][1] = g_world.game.encounter_day;
    }
    hk.n_day++;
}

static void minute_rec(void)
{
    if (hk.n_minute < REC_MAX) {
        hk.minute_rec[hk.n_minute][0] = g_world.dgroup.day;
        hk.minute_rec[hk.n_minute][1] = g_world.dgroup.year;
        hk.minute_rec[hk.n_minute][2] = g_world.game.ship.air;
    }
    hk.n_minute++;
}

// A position's six fields.
static void pos_set(SPACE_POS *p, int32_t x, int32_t y, int32_t cx, int32_t cy, int32_t sx,
                    int32_t sy)
{
    p->x = x;
    p->y = y;
    p->cell_x = cx;
    p->cell_y = cy;
    p->sys_x = sx;
    p->sys_y = sy;
}

// ------------------------------------------------------------------------------ the checks

// The seed after n draws from s, by Borland's generator; the i-th draw's roll by k (1-based).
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

// A roll the found seed must give: draw i (1-based) by k within lo to hi.
typedef struct Roll {
    int i;
    int32_t k, lo, hi;
} Roll;

// The first seed from 1 whose draws give every roll; 0 when none below the bound.
static uint32_t seed_for(const Roll *want, size_t n)
{
    for (uint32_t s = 1; s < 50000000u; s++) {
        bool ok = true;
        for (size_t j = 0; ok && j < n; j++) {
            int32_t r = roll_at(s, want[j].i, want[j].k);
            ok = r >= want[j].lo && r <= want[j].hi;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

#define SEED_FOR(want) seed_for((want), COUNT(want))
#define DRAWS(from, n) EXPECT_EQ(N(seed_after((from), (n))), N(g_rand.seed))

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
        fprintf(stderr, "the log (%zu entries):\n", log_n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %zu %s (%d)\n", i, entry(i, buf, sizeof buf), log_colors[i]);
        }
    }
    return ok;
}

#define LOG_IS(want) log_is((want), COUNT(want))

// [DR-1.0.1 #225] The encounter fixture (CP_225 §4 EA-T).
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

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

// After begin: the sandbox the installation, SCRATCH/enc the current game with its DEFAULT.CRW,
// .PTY and .PIM, CAPLOG.TMP fresh, the panel (sysmenu_load), the icons, the anchor armed.
static bool enc_fixture(void)
{
    static char cur[1024];
    snprintf(cur, sizeof cur, "%s/enc", SJPORT_TEST_SCRATCH);
    if (!host_remove_tree(cur) || !host_make_dirs(cur) || !content_set_installation(game_dir())) {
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
    sysmenu_load();
    if (g_panel_last_button == NULL || g_sf3.combat_buttons == NULL) {
        return false;
    }
    g_sf3.icon_own_ship[0] = enc_icon(enc_icons[0], 0x5C);
    g_sf3.icon_enemy_ship[0] = enc_icon(enc_icons[1], 0x5D);
    hk.armed = true;
    return true;
}

// A row that reaches encounter_start: skipped without the sandbox, the fixture after begin.
#define SANDBOX_ROW()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the row runs the real encounter");             \
        }                                                                                          \
    } while (0)

// The encounter finished: one anchor, at seed's n-th draw; combat_state 1, its log line.
#define ANCHOR_DRAWS(from, n)                                                                      \
    do {                                                                                           \
        EXPECT_EQ(1, hk.encounters);                                                               \
        EXPECT_EQ(N(seed_after((from), (n))), N(hk.anchor_seed));                                  \
        EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));                                           \
        EXPECT_TRUE(hk.logged);                                                                    \
    } while (0)

// The colour of the line "line: <text>", or NO_COLOR when it was not printed.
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

// The World and the party as they were.
static World w_before;
static PARTY p_before;

static void snapshot(void)
{
    memcpy(&w_before, &g_world, sizeof w_before);
    memcpy(&p_before, &g_party, sizeof p_before);
}

static bool unchanged(void)
{
    return memcmp(&w_before, &g_world, sizeof w_before) == 0 &&
           memcmp(&p_before, &g_party, sizeof p_before) == 0;
}

static uint8_t image_byte;

// One day (the base's), the seed giving draw 1 the roll r by 100: the encounter_starts that came,
// -1 when the run took other than one draw. setup shapes the case after begin. [DR-1.0.1 #225]
// On the encounter fixture; a hit's draw counted to the anchor (CP_225 EA-T).
static int day_hits(void (*setup)(void), int32_t r)
{
    Roll want[1] = {{1, 100, r, r}};
    uint32_t seed = SEED_FOR(want);
    if (seed == 0) {
        return -1;
    }
    begin();
    if (!enc_fixture()) { // [DR-1.0.1 #225]
        return -1;
    }
    setup();
    g_rand.seed = seed;
    travel_day_update();
    // [DR-1.0.1 #225] A hit's one draw at the encounter's anchor (CP_225 EA-T).
    uint32_t at = hk.encounters != 0 ? hk.anchor_seed : g_rand.seed;
    return at == seed_after(seed, 1) ? hk.encounters : -1;
}

// The day's chance is c: a roll of c - 1 hits, c misses (each one draw: no mission roll).
static bool chance_is(void (*setup)(void), int32_t c)
{
    int hit = day_hits(setup, c - 1);
    int miss = day_hits(setup, c);
    if (hit != 1 || miss != 0) {
        fprintf(stderr, "chance %ld: at %ld %d encounters, at %ld %d\n", (long)c, (long)(c - 1),
                hit, (long)c, miss);
    }
    return hit == 1 && miss == 0;
}

// ------------------------------------------------------------------ TD: travel_day_update

// TD-1: the same day with forced 0, a new day in combat, a new day docking: nothing changes, no
// draw; the base: all 10 identify_used 0 (crew[9] too), encounter_day 5, travel_days 1, one draw.
UTEST(travel, TD_1_runs)
{
    static const struct {
        int16_t enc;
        uint8_t combat, docking;
    } idle[3] = {{5, 0, 0}, {4, 1, 0}, {4, 0, 1}};
    for (size_t i = 0; i < COUNT(idle); i++) {
        begin();
        g_world.game.encounter_day = idle[i].enc;
        g_world.dgroup.combat_state = idle[i].combat;
        g_world.dgroup.docking = idle[i].docking;
        snapshot();
        travel_day_update();
        EXPECT_TRUE(unchanged());
        EXPECT_EQ(N(0), N(log_n));
        DRAWS(SEED, 0);
    }
    Roll want[1] = {{1, 100, 15, 99}};
    uint32_t seed = SEED_FOR(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    g_rand.seed = seed;
    travel_day_update();
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(0), N(g_party.crew[i].identify_used));
    }
    EXPECT_EQ(N(5), N(g_world.game.encounter_day));
    EXPECT_EQ(N(1), N(g_world.game.travel_days));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(seed, 1);
}

// TD-2: forced 1 on the same day 3: forced 0, identify_used 0, travel_days + 0 (the quirk: never
// + 1), no draw.
UTEST(travel, TD_2_forced)
{
    begin();
    g_world.dgroup.day_update_forced = 1;
    g_world.dgroup.day = 3;
    g_world.game.encounter_day = 3;
    g_world.game.travel_days = 40;
    travel_day_update();
    EXPECT_EQ(N(0), N(g_world.dgroup.day_update_forced));
    EXPECT_EQ(N(0), N(g_party.crew[0].identify_used));
    EXPECT_EQ(N(0), N(g_party.crew[9].identify_used));
    EXPECT_EQ(N(40), N(g_world.game.travel_days));
    EXPECT_EQ(N(3), N(g_world.game.encounter_day));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(SEED, 0);
}

// TD-3: |delta| both ways (7 / 4, 4 / 7: 3 days, three misses); 365 / 0 with chance 5 (EASY):
// + 365, the draws to the first hit and one encounter_start; -8000h / 0: + -8000h, no draw.
UTEST(travel, TD_3_days)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    Roll miss3[3] = {{1, 100, 15, 99}, {2, 100, 15, 99}, {3, 100, 15, 99}};
    uint32_t seed = SEED_FOR(miss3);
    ASSERT_NE(N(0), N(seed));
    static const int16_t pairs[2][2] = {{7, 4}, {4, 7}};
    for (size_t i = 0; i < COUNT(pairs); i++) {
        begin();
        g_rand.seed = seed;
        g_world.game.encounter_day = pairs[i][0];
        g_world.dgroup.day = pairs[i][1];
        travel_day_update();
        EXPECT_EQ(N(3), N(g_world.game.travel_days));
        EXPECT_EQ(N(pairs[i][1]), N(g_world.game.encounter_day));
        EXPECT_EQ(0, hk.encounters);
        DRAWS(seed, 3);
    }
    int first = 0;
    for (int i = 1; i <= 365 && first == 0; i++) {
        first = roll_at(SEED, i, 100) < 5 ? i : 0;
    }
    ASSERT_GT(first, 0);
    begin();
    ASSERT_TRUE(enc_fixture());
    g_prefs.difficulty = 0;
    g_world.game.encounter_day = 365;
    g_world.dgroup.day = 0;
    travel_day_update();
    // [DR-1.0.1 #225] 365 at the anchor; the encounter's healing uses them up (CP_225 EA-T).
    EXPECT_EQ(N(365), N(hk.travel_days));
    EXPECT_EQ(N(0), N(g_world.game.travel_days));
    EXPECT_EQ(N(0), N(hk.encounter_day));
    ANCHOR_DRAWS(SEED, first);
    begin();
    g_world.game.encounter_day = -32768;
    g_world.dgroup.day = 0;
    travel_day_update();
    EXPECT_EQ(N(-32768), N(g_world.game.travel_days));
    EXPECT_EQ(N(0), N(g_world.game.encounter_day));
    EXPECT_EQ(0, hk.encounters);
    DRAWS(SEED, 0);
}

// TD-4: chance 15, 3 days with rolls 15, 15, 14: encounter_start after 3 draws; the same seed with
// 2 days: none, 2 draws; 1 day of roll 15: none; of 14: one.
UTEST(travel, TD_4_day_rolls)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    Roll want[3] = {{1, 100, 15, 15}, {2, 100, 15, 15}, {3, 100, 14, 14}};
    uint32_t seed = SEED_FOR(want);
    ASSERT_NE(N(0), N(seed));
    static const struct {
        int16_t enc;
        int draws, encounters;
    } rows[2] = {{2, 3, 1}, {3, 2, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        ASSERT_TRUE(enc_fixture());
        g_rand.seed = seed;
        g_world.game.encounter_day = rows[i].enc;
        travel_day_update();
        EXPECT_EQ(rows[i].encounters, hk.encounters);
        if (rows[i].encounters != 0) {
            ANCHOR_DRAWS(seed, rows[i].draws);
        } else {
            DRAWS(seed, rows[i].draws);
        }
    }
    Roll r15[1] = {{1, 100, 15, 15}};
    Roll r14[1] = {{1, 100, 14, 14}};
    uint32_t s15 = SEED_FOR(r15);
    uint32_t s14 = SEED_FOR(r14);
    begin();
    g_rand.seed = s15;
    travel_day_update();
    EXPECT_EQ(0, hk.encounters);
    DRAWS(s15, 1);
    begin();
    ASSERT_TRUE(enc_fixture());
    g_rand.seed = s14;
    travel_day_update();
    ANCHOR_DRAWS(s14, 1);
}

// TD-5's cases: the walk, the sun and the difficulty.
static void td5_image1(void) { g_sf3.planet_images[1] = &image_byte; }
static void td5_image2(void) { g_sf3.planet_images[2] = &image_byte; }
static void td5_images01(void)
{
    g_sf3.planet_images[0] = &image_byte;
    g_sf3.planet_images[1] = &image_byte;
    g_world.game.mission.active = 1;
    g_world.game.mission.flags = 1;
    g_world.game.mission.planet = 1;
    g_world.game.mission.chance = 7;
}
static void td5_sun_2199(void) { g_world.dgroup.sun_dist = 2199; }
static void td5_sun_2200(void) { g_world.dgroup.sun_dist = 2200; }
static void td5_sun_neg(void) { g_world.dgroup.sun_dist = -1; }
static void td5_sun_high(void) { g_world.dgroup.sun_dist = 0x10064; }
static void td5_easy(void) { g_prefs.difficulty = 0; }
static void td5_hard(void) { g_prefs.difficulty = 2; }

// TD-5: image[1]: 30 (29 hits, 30 misses); image[2] only, past planet_count 2: 15; images [0] and
// [1] with the mission at planet 1 (flags 1): 30, no + chance; sun_dist 2199: 20; 2200: 15; -1:
// 20; 10064h: 15; EASY: 5; HARD: 25.
UTEST(travel, TD_5_chances)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    EXPECT_TRUE(chance_is(td5_image1, 30));
    EXPECT_TRUE(chance_is(td5_image2, 15));
    EXPECT_TRUE(chance_is(td5_images01, 30));
    EXPECT_TRUE(chance_is(td5_sun_2199, 20));
    EXPECT_TRUE(chance_is(td5_sun_2200, 15));
    EXPECT_TRUE(chance_is(td5_sun_neg, 20));
    EXPECT_TRUE(chance_is(td5_sun_high, 15));
    EXPECT_TRUE(chance_is(td5_easy, 5));
    EXPECT_TRUE(chance_is(td5_hard, 25));
}

// TD-6's cases: the mission's planets (active, flags 1, chance 7).
static void td6_mission(int8_t planet, uint8_t planet2, uint8_t active)
{
    MISSION *m = &g_world.game.mission;
    m->active = active;
    m->flags = 1;
    m->chance = 7;
    m->planet = planet;
    m->planet2 = planet2;
}
static void td6_planet0(void)
{
    g_sf3.planet_images[0] = &image_byte;
    td6_mission(0, 9, 1);
}
static void td6_planet2_0(void)
{
    g_sf3.planet_images[0] = &image_byte;
    td6_mission(9, 0, 1);
}
static void td6_inactive(void)
{
    g_sf3.planet_images[0] = &image_byte;
    td6_mission(0, 9, 0);
}
static void td6_walk_end(void) { td6_mission(2, 9, 1); }

// TD-6: image[0] with the mission's planet 0: 37; its planet2 0: 37; inactive: 30; no image and
// the planet 2, the walk's end: 22.
UTEST(travel, TD_6_mission_chance)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    EXPECT_TRUE(chance_is(td6_planet0, 37));
    EXPECT_TRUE(chance_is(td6_planet2_0, 37));
    EXPECT_TRUE(chance_is(td6_inactive, 30));
    EXPECT_TRUE(chance_is(td6_walk_end, 22));
}

// TD-7's mission: active, flags 0, state 40h, chance 7, planet2 0.
static void td7_mission(int8_t planet)
{
    MISSION *m = &g_world.game.mission;
    m->active = 1;
    m->flags = 0;
    m->state = 0x40;
    m->chance = 7;
    m->planet2 = 0;
    m->planet = planet;
}

// One TD-7 row: whether the mission's encounter came, the encounter, the draws ([DR-1.0.1 #225]
// to the encounter's anchor when one came: CP_225 EA-T).
static void td7_check(int *utest_result, bool met, int encounters, uint32_t seed, int draws)
{
    EXPECT_EQ(N(met ? 1 : 0), N(g_world.game.mission_encounter));
    EXPECT_EQ(N(met ? 0x41 : 0x40), N(g_world.game.mission.state));
    EXPECT_EQ(encounters, hk.encounters);
    if (encounters != 0) {
        ANCHOR_DRAWS(seed, draws);
    } else {
        DRAWS(seed, draws);
    }
}

// TD-7: planet -1 at the ship's sys (70000, -5): + 99 (roll 99 hits), mission_encounter 1, state
// 41h, one draw; sys_x + 65536, sys_y + 1: neither; planet 1 with image[1]: + 99 + 7 (roll 99
// hits); planet 5 with a first roll 14: two draws and + 99 (99 hits); 15: none; flags 1, state 8:
// no mission draw.
UTEST(travel, TD_7_mission_encounter)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    Roll r99[1] = {{1, 100, 99, 99}};
    uint32_t s99 = SEED_FOR(r99);
    ASSERT_NE(N(0), N(s99));
    static const struct {
        int32_t dx, dy;
        bool met;
    } sys[3] = {{0, 0, true}, {65536, 0, false}, {0, 1, false}};
    for (size_t i = 0; i < COUNT(sys); i++) {
        begin();
        ASSERT_TRUE(enc_fixture());
        g_rand.seed = s99;
        td7_mission(-1);
        g_world.game.mission.sys_x = 70000;
        g_world.game.mission.sys_y = -5;
        g_world.dgroup.ship_obj.pos.sys_x = 70000 + sys[i].dx;
        g_world.dgroup.ship_obj.pos.sys_y = -5 + sys[i].dy;
        travel_day_update();
        td7_check(utest_result, sys[i].met, sys[i].met ? 1 : 0, s99, 1);
        if (sys[i].met) {
            EXPECT_EQ(N(1), N(hk.mission_encounter));
        }
    }
    begin();
    ASSERT_TRUE(enc_fixture());
    g_rand.seed = s99;
    td7_mission(1);
    g_sf3.planet_images[1] = &image_byte;
    travel_day_update();
    td7_check(utest_result, true, 1, s99, 1);
    // planet 5: the 15 % roll, then the day's.
    Roll hit[2] = {{1, 100, 14, 14}, {2, 100, 99, 99}};
    Roll miss[2] = {{1, 100, 15, 15}, {2, 100, 99, 99}};
    uint32_t s_hit = SEED_FOR(hit);
    uint32_t s_miss = SEED_FOR(miss);
    ASSERT_NE(N(0), N(s_hit));
    ASSERT_NE(N(0), N(s_miss));
    begin();
    ASSERT_TRUE(enc_fixture());
    g_rand.seed = s_hit;
    td7_mission(5);
    travel_day_update();
    td7_check(utest_result, true, 1, s_hit, 2);
    begin();
    ASSERT_TRUE(enc_fixture());
    g_rand.seed = s_miss;
    td7_mission(5);
    travel_day_update();
    td7_check(utest_result, false, 0, s_miss, 2);
    // flags 1, state 8: no mission draw (the first roll, 14, is the day's: a hit).
    begin();
    ASSERT_TRUE(enc_fixture());
    g_rand.seed = s_hit;
    td7_mission(5);
    g_world.game.mission.flags = 1;
    travel_day_update();
    EXPECT_EQ(N(0), N(g_world.game.mission_encounter));
    EXPECT_EQ(N(0x40), N(g_world.game.mission.state));
    ANCHOR_DRAWS(s_hit, 1);
    begin();
    ASSERT_TRUE(enc_fixture());
    g_rand.seed = s_hit;
    td7_mission(5);
    g_world.game.mission.state = 0x48;
    travel_day_update();
    EXPECT_EQ(N(0), N(g_world.game.mission_encounter));
    EXPECT_EQ(N(0x48), N(g_world.game.mission.state));
    ANCHOR_DRAWS(s_hit, 1);
}

// TD-8: stage 1: story_arg 21 on day 5 (16 days): roll 99 hits, story_trigger 1; 20 (15): misses,
// trigger 0; -11 (16): hits; stage 2 with 21: misses; stage 1 with -8000h on day 0 (|d| stays
// negative), encounter_day 1: misses.
UTEST(travel, TD_8_story)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    Roll r99[1] = {{1, 100, 99, 99}};
    uint32_t s99 = SEED_FOR(r99);
    ASSERT_NE(N(0), N(s99));
    static const struct {
        int16_t stage, arg, day, enc;
        bool hits;
    } rows[5] = {{1, 21, 5, 4, true},
                 {1, 20, 5, 4, false},
                 {1, -11, 5, 4, true},
                 {2, 21, 5, 4, false},
                 {1, -32768, 0, 1, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        ASSERT_TRUE(enc_fixture());
        g_rand.seed = s99;
        g_world.dgroup.story_stage = rows[i].stage;
        g_world.dgroup.story_arg = rows[i].arg;
        g_world.dgroup.day = rows[i].day;
        g_world.game.encounter_day = rows[i].enc;
        travel_day_update();
        EXPECT_EQ(rows[i].hits ? 1 : 0, hk.encounters);
        EXPECT_EQ(N(rows[i].hits ? 1 : 0), N(g_world.dgroup.story_trigger));
        if (rows[i].hits) {
            EXPECT_EQ(N(1), N(hk.story_trigger));
            ANCHOR_DRAWS(s99, 1);
        } else {
            DRAWS(s99, 1);
        }
    }
}

// TD-9: 3 days, the first roll hits: one draw, one encounter_start; at it encounter_day is the day
// and travel_days + 3.
UTEST(travel, TD_9_encounter_state)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    Roll r0[1] = {{1, 100, 0, 0}};
    uint32_t seed = SEED_FOR(r0);
    ASSERT_NE(N(0), N(seed));
    begin();
    ASSERT_TRUE(enc_fixture());
    g_rand.seed = seed;
    g_world.game.encounter_day = 2;
    g_world.game.travel_days = 10;
    travel_day_update();
    static const char *const want[1] = {"encounter"};
    EXPECT_TRUE(LOG_IS(want));
    EXPECT_EQ(N(5), N(hk.encounter_day));
    EXPECT_EQ(N(13), N(hk.travel_days));
    ANCHOR_DRAWS(seed, 1);
}

// ------------------------------------------------------------------ AF: asteroid_field_enter

// AF-1: docking: nothing changes, no draw, no line.
UTEST(travel, AF_1_docking)
{
    begin();
    g_world.dgroup.docking = 1;
    snapshot();
    asteroid_field_enter();
    EXPECT_TRUE(unchanged());
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(SEED, 0);
}

// [DR-1.0.1 #163] The field's six spawns (CP_163 D-5): slots first to first + 5 filled, the one
// after free; debris first's place from its distance roll (draw at, 5000-9999) and speed roll
// (draw at + 5) when its heading roll gave 200h: x 0, y the distance less the speed + 1.
static bool spawns_are(uint32_t seed, int first, int at)
{
    const WorldDgroup *d = &g_world.dgroup;
    bool ok = true;
    for (int k = first; k < first + 6; k++) {
        ok = ok && d->debris[k].view == 1 && d->debris[k].kind == 1;
    }
    ok = ok && (first + 6 >= 12 || d->debris[first + 6].view == 0);
    const SPACE_OBJECT *o = &d->debris[first];
    int32_t dist = 5000 + roll_at(seed, at, 5000);
    int32_t speed = 8 + roll_at(seed, at + 5, 20);
    bool placed =
        o->heading == 0x200 && o->speed == speed && o->pos.x == 0 && o->pos.y == dist - (speed + 1);
    if (!ok || !placed) {
        fprintf(stderr,
                "spawns from %d: slots %s, debris %d heading %d speed %d at (%ld, %ld), "
                "want speed %ld at (0, %ld)\n",
                first, ok ? "ok" : "wrong", first, o->heading, o->speed, (long)o->pos.x,
                (long)o->pos.y, (long)speed, (long)(dist - (speed + 1)));
    }
    return ok && placed;
}

// The clock AF-2 copies.
static void af_clock(void)
{
    WorldDgroup *d = &g_world.dgroup;
    d->day = 7;
    d->hour = 3;
    d->minute = 59;
    d->second = 70000;
}

// AF-2: the clock (day 7, 3:59, 70000 s); duration roll 0 and the 8th roll 4: spawn_chance 99,
// debris_max 12, in_asteroid_field 2, the date copied, duration 5, the line (4), debris_spawn*6,
// encounter_start; duration roll 14 and the 8th 5: 19, no encounter_start; 8 draws each.
// [DR-1.0.1 #163] The spawns by slots 0-5 and their draws: the encounter's roll the 38th, 38
// draws; debris 0 placed by its heading roll (draw 6) 20 (CP_163 D-5, D-8).
UTEST(travel, AF_2_field)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    static const struct {
        int32_t first, eighth;
        int32_t duration;
        bool encounter;
    } rows[2] = {{0, 4, 5, true}, {14, 5, 19, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        Roll want[3] = {{1, 15, rows[i].first, rows[i].first},
                        {6, 40, 20, 20},
                        {38, 100, rows[i].eighth, rows[i].eighth}};
        uint32_t seed = SEED_FOR(want);
        ASSERT_NE(N(0), N(seed));
        begin();
        ASSERT_TRUE(enc_fixture());
        af_clock();
        g_rand.seed = seed;
        asteroid_field_enter();
        WorldDgroup *d = &g_world.dgroup;
        SF3_GAME *game = &g_world.game;
        EXPECT_EQ(N(99), N(d->spawn_chance));
        EXPECT_EQ(N(12), N(d->debris_max));
        EXPECT_EQ(N(2), N(d->in_asteroid_field));
        EXPECT_EQ(N(7), N(game->asteroid_day));
        EXPECT_EQ(N(3), N(game->asteroid_hour));
        EXPECT_EQ(N(59), N(game->asteroid_minute));
        EXPECT_EQ(N(70000), N(game->asteroid_second));
        EXPECT_EQ(N(rows[i].duration), N(game->asteroid_duration));
        observe();
        if (rows[i].encounter) {
            static const char *const hit[2] = {"line: ASTEROID FIELD AHEAD!", "encounter"};
            EXPECT_TRUE(LOG_IS(hit));
        } else {
            static const char *const none[1] = {"line: ASTEROID FIELD AHEAD!"};
            EXPECT_TRUE(LOG_IS(none));
        }
        EXPECT_EQ(4, line_color("ASTEROID FIELD AHEAD!"));
        EXPECT_TRUE(spawns_are(seed, 0, 2));
        if (rows[i].encounter) {
            ANCHOR_DRAWS(seed, 38);
        } else {
            DRAWS(seed, 38);
        }
    }
}

// AF-3: bridge position 5 empty: no line, the rest as AF-2's first row.
UTEST(travel, AF_3_no_lookout)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    Roll want[3] = {{1, 15, 0, 0}, {6, 40, 20, 20}, {38, 100, 4, 4}};
    uint32_t seed = SEED_FOR(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    ASSERT_TRUE(enc_fixture());
    af_clock();
    g_party.crew_positions[5] = 0;
    g_rand.seed = seed;
    asteroid_field_enter();
    observe();
    static const char *const want_log[1] = {"encounter"}; // [DR-1.0.1 #163] [DR-1.0.1 #225]
    EXPECT_TRUE(LOG_IS(want_log));
    EXPECT_EQ(N(2), N(g_world.dgroup.in_asteroid_field));
    EXPECT_EQ(N(5), N(g_world.game.asteroid_duration));
    EXPECT_TRUE(spawns_are(seed, 0, 2));
    ANCHOR_DRAWS(seed, 38);
}

// AF-4 ([DR-1.0.1 #160] with spelljam_set_mode ported, CP_153 R-1, CP_160 D-10): spelljamming in
// mode 1 at speed 24 (game.ship.speed 7), autopilot 1, debris [0] and [11] in view, streak [19]
// active: autopilot 0, normal flight (speed 7, the clock 19/1, streak [19] cleared), then
// view_frame_draw; no longer spelljamming, the views are kept and the six debris spawn at
// 5000-9999 (the original's spelljamming branch is unreachable, as in the shipped game); the
// encounter's roll, the 8th draw, misses (5 or more). [DR-1.0.1 #163] The redraw the strip with
// bowvw (spelljamming 0 at the draw); the spawns into slots 1-6 (0 and 11 in view), the
// encounter's roll the 38th draw (CP_163 D-5).
UTEST(travel, AF_4_spelljamming)
{
    Roll want[2] = {{6, 40, 20, 20}, {38, 100, 5, 99}};
    uint32_t seed = SEED_FOR(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->ship_obj.spelljamming = 1;
    d->ship_obj.speed = 24;
    g_world.game.ship.speed = 7;
    d->clock_steps = 0x7FFF;
    d->clock_seconds = 0x7FFF;
    d->jam_streaks[19].active = 1;
    d->autopilot = 1;
    d->debris[0].view = 1;
    d->debris[11].view = 1;
    g_rand.seed = seed;
    asteroid_field_enter();
    observe();
    static const char *const want_log[2] = {"line: ASTEROID FIELD AHEAD!", "strip bowvw"};
    EXPECT_TRUE(LOG_IS(want_log));
    EXPECT_TRUE(spawns_are(seed, 1, 2));
    EXPECT_EQ(N(0), N(d->autopilot));
    EXPECT_EQ(N(0), N(d->ship_obj.spelljamming));
    EXPECT_EQ(N(7), N(d->ship_obj.speed));
    EXPECT_EQ(N(19), N(d->clock_steps));
    EXPECT_EQ(N(1), N(d->clock_seconds));
    EXPECT_EQ(N(0), N(d->jam_streaks[19].active));
    EXPECT_EQ(N(1), N(d->debris[0].view));
    EXPECT_EQ(N(1), N(d->debris[11].view));
    EXPECT_EQ(N(2), N(d->in_asteroid_field));
    DRAWS(seed, 38);
}

// ------------------------------------------------------------- SK: travel_skip_to_destination

// The skip's base (SK-2): the ship at (1, 2, 3, 4, 100, 100), one leg to (11, 22, 333, 444, 1001,
// -2001), eta 3 days, day 10 with encounter_day 10, air 50 dated (0, 10), fast_travel 1.
static void skip_base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    pos_set(&d->ship_obj.pos, 1, 2, 3, 4, 100, 100);
    pos_set(&d->route[0], 11, 22, 333, 444, 1001, -2001);
    d->route_legs = 1;
    game->eta_days = 3;
    d->day = 10;
    game->encounter_day = 10;
    game->ship.air = 50;
    game->air_day = 10;
    game->air_year = 0;
    d->fast_travel = 1;
}

static bool pos_is(const SPACE_POS *p, int32_t x, int32_t y, int32_t cx, int32_t cy, int32_t sx,
                   int32_t sy)
{
    bool ok = p->x == x && p->y == y && p->cell_x == cx && p->cell_y == cy && p->sys_x == sx &&
              p->sys_y == sy;
    if (!ok) {
        fprintf(stderr, "pos (%ld, %ld, %ld, %ld, %ld, %ld), want (%ld, %ld, %ld, %ld, %ld, %ld)\n",
                (long)p->x, (long)p->y, (long)p->cell_x, (long)p->cell_y, (long)p->sys_x,
                (long)p->sys_y, (long)x, (long)y, (long)cx, (long)cy, (long)sx, (long)sy);
    }
    return ok;
}

// A seed whose first n steps miss: day rolls by 100 at 15 or more, asteroid rolls by 1000 at 15
// or more, alternating from draw 1 (each step's day passes one day).
static uint32_t seed_misses(int steps)
{
    Roll want[8];
    size_t n = 0;
    for (int s = 0; s < steps && n + 2 <= COUNT(want); s++) {
        want[n++] = (Roll){2 * s + 1, 100, 15, 99};
        want[n++] = (Roll){2 * s + 2, 1000, 15, 999};
    }
    return seed_for(want, n);
}

// SK-1: p704_travel to COLIAR (CP_153 C-5; P704TA.GSF before, P704TB.GSF and .expect after), the
// rolls missing: day 1, encounter_day 1, travel_days 1, the air dated day 1 at 105, the ship at the
// waypoint's six fields, fast_travel 0, two draws, no stub.
UTEST(travel, SK_1_coliar)
{
    // The day's chance is 20 here (sun_dist 1279, no image loaded).
    Roll want[2] = {{1, 100, 20, 99}, {2, 1000, 15, 999}};
    uint32_t seed = SEED_FOR(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    pos_set(&d->ship_obj.pos, 0, 0, 0, -200, 1068, -704);
    pos_set(&d->route[0], 0, 0, 0, 0, 615, -174);
    pos_set(&d->route[1], 0, 0, 0, 0, 615, -174);
    d->route_legs = 1;
    d->planet_count = 8;
    d->sun_dist = 1279;
    d->day = 0;
    d->year = 0;
    game->encounter_day = 0;
    game->travel_days = 0;
    game->eta_days = 1;
    game->ship.air = 106;
    game->air_day = 0;
    game->air_year = 0;
    d->fast_travel = 1;
    g_rand.seed = seed;
    travel_skip_to_destination();
    EXPECT_EQ(N(1), N(d->day));
    EXPECT_EQ(N(0), N(d->year));
    EXPECT_EQ(N(1), N(game->encounter_day));
    EXPECT_EQ(N(1), N(game->travel_days));
    EXPECT_EQ(N(1), N(game->air_day));
    EXPECT_EQ(N(105), N(game->ship.air));
    EXPECT_TRUE(pos_is(&d->ship_obj.pos, 0, 0, 0, 0, 615, -174));
    EXPECT_EQ(N(0), N(d->fast_travel));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(seed, 2);
}

// SK-2: three steps of (300, -700): day 13, travel_days 3, air 47, the ship on route[0], 6 draws.
UTEST(travel, SK_2_three_days)
{
    uint32_t seed = seed_misses(3);
    ASSERT_NE(N(0), N(seed));
    begin();
    skip_base();
    g_rand.seed = seed;
    travel_skip_to_destination();
    EXPECT_EQ(N(13), N(g_world.dgroup.day));
    EXPECT_EQ(N(3), N(g_world.game.travel_days));
    EXPECT_EQ(N(47), N(g_world.game.ship.air));
    EXPECT_TRUE(pos_is(&g_world.dgroup.ship_obj.pos, 11, 22, 333, 444, 1001, -2001));
    EXPECT_EQ(N(0), N(g_world.dgroup.fast_travel));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(seed, 6);
}

// SK-3: step 2's asteroid roll 14: (700, -1300) (delta -700 by truncation; floor gives -701), the
// cells and x/y kept, day 12, in_asteroid_field 2, the field's stubs, fast_travel 0; 4 + 8 draws.
// [DR-1.0.1 #163] The spawns by slots 0-5 and their draws: 4 + 38, the encounter's roll the 42nd;
// debris 0 at the ship's x, y (1, 2) plus its place, by its heading roll (draw 10) 20 (CP_163 D-5).
UTEST(travel, SK_3_asteroid_stop)
{
    Roll want[6] = {{1, 100, 15, 99},  {2, 1000, 15, 999}, {3, 100, 15, 99},
                    {4, 1000, 14, 14}, {10, 40, 20, 20},   {42, 100, 5, 99}};
    uint32_t seed = SEED_FOR(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    skip_base();
    g_rand.seed = seed;
    travel_skip_to_destination();
    WorldDgroup *d = &g_world.dgroup;
    EXPECT_TRUE(pos_is(&d->ship_obj.pos, 1, 2, 3, 4, 700, -1300));
    EXPECT_EQ(N(12), N(d->day));
    EXPECT_EQ(N(2), N(d->in_asteroid_field));
    EXPECT_EQ(N(12), N(g_world.game.asteroid_day));
    EXPECT_EQ(N(0), N(d->fast_travel));
    EXPECT_EQ(N(0), N(d->docking));
    observe();
    static const char *const want_log[1] = {"line: ASTEROID FIELD AHEAD!"}; // [DR-1.0.1 #163]
    EXPECT_TRUE(LOG_IS(want_log));
    // The ship at (1, 2) of its cell: debris 0 placed from there.
    d->debris[0].pos.x -= 1;
    d->debris[0].pos.y -= 2;
    EXPECT_TRUE(spawns_are(seed, 0, 6));
    DRAWS(seed, 42);
}

// SK-4: step 1's day roll hits and the encounter starts combat: (400, -600), day 11, one draw (no
// asteroid roll), no snap. [DR-1.0.1 #225] The real encounter: our x, y 0 (CP_225 EA-T).
UTEST(travel, SK_4_combat_stop)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    Roll want[1] = {{1, 100, 0, 14}};
    uint32_t seed = SEED_FOR(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    ASSERT_TRUE(enc_fixture());
    skip_base();
    g_rand.seed = seed;
    travel_skip_to_destination();
    EXPECT_TRUE(pos_is(&g_world.dgroup.ship_obj.pos, 0, 0, 3, 4, 400, -600));
    EXPECT_EQ(N(11), N(g_world.dgroup.day));
    EXPECT_EQ(N(0), N(g_world.dgroup.fast_travel));
    static const char *const want_log[1] = {"encounter"};
    EXPECT_TRUE(LOG_IS(want_log));
    ANCHOR_DRAWS(seed, 1);
}

// SK-5: eta 0: one step and the snap; -1: nothing moves, the day kept, no draw, fast_travel 0.
UTEST(travel, SK_5_eta)
{
    uint32_t seed = seed_misses(1);
    ASSERT_NE(N(0), N(seed));
    begin();
    skip_base();
    g_world.game.eta_days = 0;
    g_rand.seed = seed;
    travel_skip_to_destination();
    EXPECT_TRUE(pos_is(&g_world.dgroup.ship_obj.pos, 11, 22, 333, 444, 1001, -2001));
    EXPECT_EQ(N(11), N(g_world.dgroup.day));
    DRAWS(seed, 2);
    begin();
    skip_base();
    g_world.game.eta_days = -1;
    travel_skip_to_destination();
    EXPECT_TRUE(pos_is(&g_world.dgroup.ship_obj.pos, 1, 2, 3, 4, 100, 100));
    EXPECT_EQ(N(10), N(g_world.dgroup.day));
    EXPECT_EQ(N(0), N(g_world.dgroup.fast_travel));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(SEED, 0);
}

// SK-6: two legs to route[1] (55, 66, 777, 888, -3000, 4000): complete, the ship on route[1];
// step 1 in combat: (-933, 1400) (delta -1033 by truncation, 1300). [DR-1.0.1 #225] The real
// encounter: our x, y 0 (CP_225 EA-T).
UTEST(travel, SK_6_second_leg)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    uint32_t seed = seed_misses(3);
    ASSERT_NE(N(0), N(seed));
    begin();
    skip_base();
    g_world.dgroup.route_legs = 2;
    pos_set(&g_world.dgroup.route[1], 55, 66, 777, 888, -3000, 4000);
    g_rand.seed = seed;
    travel_skip_to_destination();
    EXPECT_TRUE(pos_is(&g_world.dgroup.ship_obj.pos, 55, 66, 777, 888, -3000, 4000));
    DRAWS(seed, 6);
    Roll want[1] = {{1, 100, 0, 14}};
    uint32_t s_hit = SEED_FOR(want);
    ASSERT_NE(N(0), N(s_hit));
    begin();
    ASSERT_TRUE(enc_fixture());
    skip_base();
    g_world.dgroup.route_legs = 2;
    pos_set(&g_world.dgroup.route[1], 55, 66, 777, 888, -3000, 4000);
    g_rand.seed = s_hit;
    travel_skip_to_destination();
    EXPECT_TRUE(pos_is(&g_world.dgroup.ship_obj.pos, 0, 0, 3, 4, -933, 1400));
    ANCHOR_DRAWS(s_hit, 1);
}

// The recorders subscribed after SF3's updates.
static void rec_on(void)
{
    tick_calendar_subscribe(CALENDAR_DAY, day_rec);
    tick_calendar_subscribe(CALENDAR_MINUTE, minute_rec);
}

// SK-7: from day 365 of year 4 (encounter_day 365, the air dated (4, 365), 50), two steps: the day
// runs see (366, 366) and (1, 1), the minute runs (0, 5, 50) and (1, 5, 49); travel_days 366 with
// step 2's draws to the first hit and one encounter_start. From day 364 one step: (365, 365), year
// 4. [DR-1.0.1 #225] The real encounter's combat stops the skip before step 2's asteroid roll: the
// anchor at the first hit (CP_225 EA-T).
UTEST(travel, SK_7_year)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    // Step 1: a day roll that misses and an asteroid roll that misses; step 2: 365 days rolled to
    // the first hit, then an asteroid roll that misses.
    uint32_t seed = 0;
    int first = 0;
    for (uint32_t s = 1; s < 1000000u && seed == 0; s++) {
        if (roll_at(s, 1, 100) < 15 || roll_at(s, 2, 1000) < 15) {
            continue;
        }
        int f = 0;
        for (int i = 3; i < 3 + 365 && f == 0; i++) {
            f = roll_at(s, i, 100) < 15 ? i : 0;
        }
        if (f > 3 && roll_at(s, f + 1, 1000) >= 15) {
            seed = s;
            first = f;
        }
    }
    ASSERT_NE(N(0), N(seed));
    begin();
    ASSERT_TRUE(enc_fixture());
    rec_on();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    skip_base();
    d->day = 365;
    d->year = 4;
    game->encounter_day = 365;
    game->air_day = 365;
    game->air_year = 4;
    game->eta_days = 2;
    g_rand.seed = seed;
    travel_skip_to_destination();
    ASSERT_EQ(N(2), N(hk.n_day));
    EXPECT_EQ(N(366), N(hk.day_rec[0][0]));
    EXPECT_EQ(N(366), N(hk.day_rec[0][1]));
    EXPECT_EQ(N(1), N(hk.day_rec[1][0]));
    EXPECT_EQ(N(1), N(hk.day_rec[1][1]));
    ASSERT_EQ(N(2), N(hk.n_minute));
    EXPECT_EQ(N(0), N(hk.minute_rec[0][0]));
    EXPECT_EQ(N(5), N(hk.minute_rec[0][1]));
    EXPECT_EQ(N(50), N(hk.minute_rec[0][2]));
    EXPECT_EQ(N(1), N(hk.minute_rec[1][0]));
    EXPECT_EQ(N(5), N(hk.minute_rec[1][1]));
    EXPECT_EQ(N(49), N(hk.minute_rec[1][2]));
    // [DR-1.0.1 #225] 366 at the anchor; the encounter's healing uses them up (CP_225 EA-T).
    EXPECT_EQ(N(366), N(hk.travel_days));
    EXPECT_EQ(N(0), N(game->travel_days));
    EXPECT_EQ(N(1), N(d->day));
    EXPECT_EQ(N(5), N(d->year));
    ANCHOR_DRAWS(seed, first);
    uint32_t s1 = seed_misses(1);
    ASSERT_NE(N(0), N(s1));
    begin();
    rec_on();
    skip_base();
    d->day = 364;
    d->year = 4;
    game->encounter_day = 364;
    game->air_day = 364;
    game->air_year = 4;
    game->eta_days = 1;
    g_rand.seed = s1;
    travel_skip_to_destination();
    ASSERT_EQ(N(1), N(hk.n_day));
    EXPECT_EQ(N(365), N(hk.day_rec[0][0]));
    EXPECT_EQ(N(365), N(hk.day_rec[0][1]));
    EXPECT_EQ(N(365), N(d->day));
    EXPECT_EQ(N(4), N(d->year));
}

// SK-8: in a field, docking, route[0]'s cells (50, 10014h): the snap 100 short, (-50, FFB0h),
// docking 0; out of a field: (50, 10014h), docking kept (the day's update idle while docking: one
// asteroid roll a step).
UTEST(travel, SK_8_field_snap)
{
    Roll want[1] = {{1, 1000, 15, 999}};
    uint32_t seed = SEED_FOR(want);
    ASSERT_NE(N(0), N(seed));
    static const struct {
        uint8_t field;
        int32_t cx, cy;
        uint8_t docking;
    } rows[2] = {{1, -50, 0xFFB0, 0}, {0, 50, 0x10014, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        skip_base();
        WorldDgroup *d = &g_world.dgroup;
        g_world.game.eta_days = 1;
        d->in_asteroid_field = rows[i].field;
        d->docking = 1;
        d->route[0].cell_x = 50;
        d->route[0].cell_y = 0x10014;
        g_rand.seed = seed;
        travel_skip_to_destination();
        EXPECT_TRUE(pos_is(&d->ship_obj.pos, 11, 22, rows[i].cx, rows[i].cy, 1001, -2001));
        EXPECT_EQ(N(rows[i].docking), N(d->docking));
        DRAWS(seed, 1);
    }
}

// SK-9: the lists emptied after begin, two steps: encounter_day and the air unchanged (no direct
// call of either update), the day + 2, two asteroid rolls.
UTEST(travel, SK_9_lists_only)
{
    Roll want[2] = {{1, 1000, 15, 999}, {2, 1000, 15, 999}};
    uint32_t seed = SEED_FOR(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    tick_reset();
    skip_base();
    g_world.game.eta_days = 2;
    g_rand.seed = seed;
    travel_skip_to_destination();
    EXPECT_EQ(N(12), N(g_world.dgroup.day));
    EXPECT_EQ(N(10), N(g_world.game.encounter_day));
    EXPECT_EQ(N(50), N(g_world.game.ship.air));
    EXPECT_EQ(N(10), N(g_world.game.air_day));
    EXPECT_TRUE(pos_is(&g_world.dgroup.ship_obj.pos, 11, 22, 333, 444, 1001, -2001));
    DRAWS(seed, 2);
}

// SK-10: 80000000h over -1 (route[0].sys_x 40000000h, the ship -40000000h, eta -1): nothing moves,
// no sanitizer report (the quotient wraps: CP_153 R-3).
UTEST(travel, SK_10_divide_wrap)
{
    begin();
    skip_base();
    WorldDgroup *d = &g_world.dgroup;
    d->route[0].sys_x = 0x40000000;
    d->ship_obj.pos.sys_x = -0x40000000;
    g_world.game.eta_days = -1;
    travel_skip_to_destination();
    EXPECT_TRUE(pos_is(&d->ship_obj.pos, 1, 2, 3, 4, -0x40000000, 100));
    EXPECT_EQ(N(10), N(d->day));
    EXPECT_EQ(N(0), N(d->fast_travel));
    DRAWS(SEED, 0);
}

// [DR-1.0.1 #153] SK-11's base (cycle 2, review finding 1; GD:RL-1): SK-2's with route_legs 0, both
// route entries elsewhere, eta 2. The original reads g_route[-1], the 24 bytes before g_route
// (DGROUP:8A5C-8A73), as little-endian halves: jam_streaks[19]'s dx 11h | dy 22h, len 33h | color
// FFFEh, year 4 | day, hour 3 | minute 5, second 700, frame_count -1300. Its active, x and y lie
// before those bytes.
static void sk11_base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    skip_base();
    d->route_legs = 0;
    pos_set(&d->route[0], 9, 9, 9, 9, 9, 9);
    pos_set(&d->route[1], 8, 8, 8, 8, 8, 8);
    JAM_STREAK *s = &d->jam_streaks[19];
    s->active = 0x7777;
    s->x = 0x5555;
    s->y = 0x6666;
    s->dx = 0x11;
    s->dy = 0x22;
    s->len = 0x33;
    s->color = -2;
    d->year = 4;
    g_world.game.air_year = 4; // the air dated today, as skip_base's
    d->hour = 3;
    d->minute = 5;
    d->second = 700;
    d->frame_count = 0xFFFFFAECu; // -1300
    g_world.game.eta_days = 2;
}

// SK-11: route_legs 0 steps towards, and snaps onto, route[-1]: with the rolls missing, two steps
// of (300, -700) and the ship at (220011h, FFFE0033h, year 4 | day 12, 50003h, 700, -1300), the
// cell_x read after the steps; docking 1 (the day's update idle: one asteroid roll a step) out of a
// field: the same, docking kept; in a field: the cells 100 short, docking 0; step 1's encounter in
// combat: (400, -600), no snap. [DR-1.0.1 #225] The real encounter: our x, y 0 (CP_225 EA-T).
UTEST(travel, SK_11_legs_0)
{
    SANDBOX_ROW(); // [DR-1.0.1 #225]
    const int32_t x = 0x220011;
    const int32_t y = -131021;     // FFFE0033h
    const int32_t cx = 0x000C0004; // year 4, day 12
    const int32_t cy = 0x00050003; // hour 3, minute 5
    uint32_t seed = seed_misses(2);
    ASSERT_NE(N(0), N(seed));
    begin();
    sk11_base();
    WorldDgroup *d = &g_world.dgroup;
    g_rand.seed = seed;
    travel_skip_to_destination();
    EXPECT_TRUE(pos_is(&d->ship_obj.pos, x, y, cx, cy, 700, -1300));
    EXPECT_EQ(N(12), N(d->day));
    EXPECT_EQ(N(2), N(g_world.game.travel_days));
    EXPECT_EQ(N(0), N(d->route_legs));
    EXPECT_EQ(N(0), N(d->fast_travel));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(seed, 4);

    Roll want[2] = {{1, 1000, 15, 999}, {2, 1000, 15, 999}};
    uint32_t s_dock = SEED_FOR(want);
    ASSERT_NE(N(0), N(s_dock));
    static const struct {
        uint8_t field;
        int32_t short_by;
        uint8_t docking;
    } rows[2] = {{0, 0, 1}, {1, 100, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        sk11_base();
        d->docking = 1;
        d->in_asteroid_field = rows[i].field;
        g_rand.seed = s_dock;
        travel_skip_to_destination();
        EXPECT_TRUE(pos_is(&d->ship_obj.pos, x, y, cx - rows[i].short_by, cy - rows[i].short_by,
                           700, -1300));
        EXPECT_EQ(N(rows[i].docking), N(d->docking));
        EXPECT_EQ(N(10), N(g_world.game.encounter_day));
        DRAWS(s_dock, 2);
    }

    Roll hit[1] = {{1, 100, 0, 14}};
    uint32_t s_hit = SEED_FOR(hit);
    ASSERT_NE(N(0), N(s_hit));
    begin();
    ASSERT_TRUE(enc_fixture());
    sk11_base();
    g_rand.seed = s_hit;
    travel_skip_to_destination();
    EXPECT_TRUE(pos_is(&d->ship_obj.pos, 0, 0, 3, 4, 400, -600));
    EXPECT_EQ(N(11), N(d->day));
    static const char *const want_log[1] = {"encounter"};
    EXPECT_TRUE(LOG_IS(want_log));
    ANCHOR_DRAWS(s_hit, 1);
}

#else

// ---------------------------------------------------- suite travel_exit: one process for each case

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

// The fatal rows' start: begin, empty shutdown slots.
static void exit_begin(void)
{
    begin();
    shutdown_init();
}

// X-1 (route_legs 0) is reachable and kept: SK-11 above (#153 cycle 2).

// X-2: three course legs, past g_route.
UTEST(travel_exit, X_2_legs_3)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.route_legs = 3;
    mark("X-2");
    travel_skip_to_destination();
    fatal_returned();
}

// X-3: a planet count of 9 with no image on a new day: the walk past the 8 images.
UTEST(travel_exit, X_3_planets_9)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.planet_count = 9;
    mark("X-3");
    travel_day_update();
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_travel: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
