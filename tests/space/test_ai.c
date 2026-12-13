// [DR-1.0.1 #231] space.ai (TA-1.0.1.8 §4.1, §4.4, §4.7, §8, §12 seams 3 and 8, AD-5, AD-7, AD-14,
// AD-17; GD-1.0.1 RL-1, RL-4, RL-5, RL-8, RL-19, PD-13, PD-25, PD-53, AC-32, Q-15, §13 "Ship
// combat"; coding plan CP_231 §4): game/space's combat_ai_update with the port-only
// combat_ai_update_decide (the AI seam), and the port-only space_sailors_hp_store (SJ_decomp
// src/sf3/CODE_04E5.c, CODE_0BC5.c and SF3's disassembly; docs/game/sf3-travel.md "Combat (the
// resident part)", docs/game/sf3-outcomes.md story stage 9; CP_231 F-1 to F-15's readings written
// in as literals). enemy_fire_weapons' own rows are space.combat's.
//
// DC: the decision runs on static local World, PARTY and scene state copies (dc_reset's base: the
// enemy at rest in front of us, heading 0, bearing 0, speed 5, personality 5, ten crew a side,
// hulls 100 of 100, frame and clock 0) with a local stream; decide() runs it twice on the same seed
// into decisions pre-filled A5h and 5Ah (every field written: both equal) and checks the view's
// three records byte-equal after (DC-13 in every row). The steering mode is read through the helm
// (mode_seen): over 64 headings the helm and speed match exactly one mode of the test's own model
// of F-2's table (the model below; nothing expected is computed by src/).
//
// AU, FN: combat_ai_update on the globals from begin's program image of every module it touches,
// in virtual time on a fixed clock, the identity font and a 320 x 200 target; the log holds "line:
// <text>" with the colour drawn and "box: <text>". au_base is the quiet fight: ten of ours alive
// and counted (crew_hp[10-19]), ten of theirs (enemy_crew_hp[0-9]), our ship's party nonzero with
// helm 3 (no speed draw), the enemy's helm 3 and level 3, hulls 100 of 100, personality 5, tactic 0
// at 5000 (out of range). The seeds come from seed_for over the test's own Borland generator and
// each row checks the stream after exactly its draws.
//
// SS: space_sailors_hp_store on crafted crew files in SCRATCH/<case>/current (byte j of record i is
// (31i + 7j + 1) mod 256 before hp and hp_max are set). FN-1 and FN-2 run the finale on
// SJPORT_GAME_DIR (the installation, the sandbox's current-game files copied into
// SCRATCH/<case>/current, a save folder SCRATCH/<case>/save) and skip without it; game_over(5)'s
// request to SJ is caught in-process by run_landed (tests/gui/test_dialogs.c's way; [DR-1.0.1 #345]
// the real ending since #345, CP_345 D-4). FN-2's "SAVE FAILED." box is answered by ESC from a time
// observer once its event came. TRC-3 exists only under SJPORT_TRACE.
//
// Built a second time with SPACE_AI_EXITS as test_space_ai_exits with its own scratch folder, whose
// ai_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake. Each case
// writes its marker "<ID> ok" to stderr before its fatal call and "returned" after it. main refuses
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
#include "engine/trace/trace.h"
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

enum { W = 320, H = 200, SEED = 0x2468ACE1, SAVE_BYTES = 24000, REC = 0x20C };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 16, LOG_NAME = 200, NO_COLOR = -1 };

static char log_names[LOG_MAX][LOG_NAME];
static int log_colors[LOG_MAX];
static size_t log_n;
static bool box_failed_seen; // FN-2: the "SAVE FAILED." box's event came
static bool box_armed;       // FN-2: the observer answers the box
static bool box_hailed;      // the hail's line came
static bool box_answered;

static void log_add(const char *text, int color)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
        log_colors[log_n] = color;
    }
    log_n++;
}

// The subscriber: each printed line with its colour, each box's text.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_TEXT_LINE && ev->text != NULL) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_add(line, g_gfx_color & 0xFF);
        if (strcmp(ev->text, "THEY ARE HAILING US.") == 0) {
            box_hailed = true;
        }
    } else if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line, NO_COLOR);
        if (strcmp(ev->text, "SAVE FAILED.") == 0) {
            box_failed_seen = true;
        }
    }
}

// The time observer: armed by FN-2 (box_armed), from the hail's line on ESC at every 20th
// observation until the box's event, which comes at its close (the box may flush what came
// before it waits).
static int box_seen_n;

static void time_seen(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    if (box_armed && box_hailed && !box_failed_seen && box_seen_n++ % 20 == 0) {
        HostInput in = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
        box_answered = host_push_input(&in) || box_answered;
        in.down = false;
        (void)host_push_input(&in);
    }
}

#ifndef SPACE_AI_EXITS
// The log exactly want's n entries in order, a "line:" entry in its colour colors[i] (the whole
// log on stderr if not).
static bool log_is(const char *const *want, const int *colors, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0 &&
             (strncmp(want[i], "line: ", 6) != 0 || log_colors[i] == colors[i]);
    }
    if (!ok) {
        fprintf(stderr, "log (%zu):\n", log_n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %s [%d]\n", log_names[i], log_colors[i]);
        }
    }
    return ok;
}
#endif

// ------------------------------------------------------------------------------ the start

static FONT *f_one;
static DRAWBUF *tgt;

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

// Every module at its program image, virtual time at 0 with the observer, no places, the identity
// font, the target current, the subscriber with an empty log. [maintenance #389]
static void begin(void)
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
    fonts_identity();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, 1024, 10, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    drawbuf_select(tgt);
    gui_set_colors(0xB0, 0xB5, 0xBA);
    events_subscribe(on_event, NULL);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    box_failed_seen = false;
    box_answered = false;
    box_armed = false;
    box_hailed = false;
    box_seen_n = 0;
    g_rand.seed = SEED;
}

// The quiet fight (the head comment).
static void au_base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    d->enemy_dist = 5000;
    d->enemy_obj.speed = 5;
    g->ship.hull = 100;
    g->ship.hull_max = 100;
    g->enemy.hull = 100;
    g->enemy.hull_max = 100;
    g->ship.party = 1;
    g->ship.helm = 3;
    g->enemy.party = 1;
    g->enemy.helm = 3;
    g->enemy_type = 5;
    g_world.enemy_crew.enemy_level = 3;
    for (int i = 0; i < 10; i++) {
        g->crew_hp[10 + i] = 10;
        g_world.enemy_crew_hp[i] = 10;
        snprintf(g_party.crew[i].name, sizeof g_party.crew[i].name, "OFFICER%d", i);
    }
    g_party.crew_alive = 10;
    g_world.enemy_crew.enemy_crew_count = 10;
    g_world.enemy_crew.enemy_crew_alive = 10;
}

#ifndef SPACE_AI_EXITS
static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}
#endif

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

#ifndef SPACE_AI_EXITS
// dir/rel's bytes (host's block, NULL when absent), *n their count.
static uint8_t *load(const char *dir, const char *rel, size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    *n = 0;
    return host_load_file(path, n);
}
#endif

static char cur[PATH_LEN];
static char sav[PATH_LEN];

// SCRATCH/<leaf>/current (and save) fresh, the places set.
static bool places(const char *leaf)
{
    char root[PATH_LEN];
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

// A crafted crew file of n records (count word cw): byte j of record i (31i + 7j + 1) mod 256,
// then hp_max[i] and hp[i] at +0Ah and +08h.
static uint8_t crw[2 + 112 * REC];
static size_t crw_len;

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

#ifndef SPACE_AI_EXITS
static int16_t get16(const uint8_t *p)
{
    uint16_t v = (uint16_t)(p[0] | (p[1] << 8));
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}
#endif

static void crw_make(int cw, int n, int hp_max0, int hp0)
{
    put16(crw, cw);
    for (int i = 0; i < n; i++) {
        uint8_t *r = &crw[2 + (size_t)i * REC];
        for (int j = 0; j < REC; j++) {
            r[j] = (uint8_t)((31 * i + 7 * j + 1) & 0xFF);
        }
        put16(r + 0x0A, hp_max0 + i);
        put16(r + 0x08, hp0 + i);
    }
    crw_len = 2 + (size_t)n * REC;
}

#ifndef SPACE_AI_EXITS

// ------------------------------------------------------------------------------ the generator

// Borland's generator, the test's own: the seed after n draws, the i-th draw (1-based) and its
// roll of k (r x k / 8000h, C's truncating division).
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

static uint32_t seed_after(uint32_t s, int n)
{
    for (int i = 0; i < n; i++) {
        s = lcg(s);
    }
    return s;
}

static int32_t draw_at(uint32_t seed, int i)
{
    return (int32_t)((seed_after(seed, i) >> 16) & 0x7FFF);
}

static int32_t roll_at(uint32_t seed, int i, int32_t k) { return draw_at(seed, i) * k / 0x8000; }

// A roll a seed must give: draw i by k within lo to hi.
typedef struct Roll {
    int i;
    int32_t k, lo, hi;
} Roll;

// The first seed from 1 whose draws give every roll (want in rising i); 0 when none below the
// bound.
static uint32_t seed_for(const Roll *want, size_t n)
{
    for (uint32_t s = 1; s < 100000000u; s++) {
        uint32_t x = s;
        int at = 0;
        bool ok = true;
        for (size_t j = 0; ok && j < n; j++) {
            while (at < want[j].i) {
                x = lcg(x);
                at++;
            }
            int32_t r = (int32_t)((x >> 16) & 0x7FFF) * want[j].k / 0x8000;
            ok = r >= want[j].lo && r <= want[j].hi;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

#define SEED_OF(w) seed_for((w), COUNT(w))
#define DRAWS(from, n) EXPECT_EQ(N(seed_after((from), (n))), N(g_rand.seed))

// ------------------------------------------------------------------------- DC: the decision

static World dw, dw0;
static PARTY dp, dp0;
static Sf3SceneState ds, ds0;
static CombatAiUpdateDecision dout;
static uint32_t dseed_end;

// The decision's base (the head comment).
static void dc_reset(void)
{
    memset(&dw, 0, sizeof dw);
    memset(&dp, 0, sizeof dp);
    memset(&ds, 0, sizeof ds);
    dw.dgroup.enemy_obj.speed = 5;
    dw.game.enemy_type = 5;
    dw.game.ship.hull = 100;
    dw.game.ship.hull_max = 100;
    dw.enemy_crew.enemy_crew_alive = 10;
    dw.enemy_crew.enemy_level = 1;
    dp.crew_alive = 10;
}

static bool same_decision(const CombatAiUpdateDecision *a, const CombatAiUpdateDecision *b)
{
    return a->enemy_tactic == b->enemy_tactic && a->enemy_tactic_time == b->enemy_tactic_time &&
           a->ai_weave_side == b->ai_weave_side && a->ai_weave_time == b->ai_weave_time &&
           a->enemy_helm == b->enemy_helm && a->enemy_speed == b->enemy_speed &&
           a->in_range == b->in_range && memcmp(a->slot_mode, b->slot_mode, 10) == 0 &&
           a->enemy_weave == b->enemy_weave;
}

// DC-13: the decision on the locals and seed, twice (out pre-filled A5h, then 5Ah): the same
// decision and draws, the view's records unchanged. dout and dseed_end the result.
static bool decide(uint32_t seed)
{
    memcpy(&dw0, &dw, sizeof dw);
    memcpy(&dp0, &dp, sizeof dp);
    memcpy(&ds0, &ds, sizeof ds);
    CombatAiUpdateView v = {&dw, &dp, &ds};
    CombatAiUpdateDecision a;
    CombatAiUpdateDecision b;
    memset(&a, 0xA5, sizeof a);
    memset(&b, 0x5A, sizeof b);
    BorlandRand r = {seed};
    combat_ai_update_decide(&v, &r, &a);
    uint32_t end = r.seed;
    r.seed = seed;
    combat_ai_update_decide(&v, &r, &b);
    bool ok = same_decision(&a, &b) && r.seed == end && memcmp(&dw0, &dw, sizeof dw) == 0 &&
              memcmp(&dp0, &dp, sizeof dp) == 0 && memcmp(&ds0, &ds, sizeof ds) == 0;
    if (!ok) {
        fprintf(stderr, "DC-13: the decision differs or the view changed\n");
    }
    dout = a;
    dseed_end = end;
    return ok;
}

// The test's own F-2 (CP_231 F-2): the 16-bit wraps, the window, the helm order.
static int16_t t16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int16_t t_abs(int16_t v) { return v < 0 ? t16(-(int32_t)v) : v; }

static int16_t t_helm(int16_t h)
{
    if (t_abs(h) <= 20) {
        return -0x48;
    }
    if (h < 0) {
        h = t16(h + 0x400);
    }
    return h > 0x200 ? -0x4D : -0x4B;
}

static int16_t t_wrap(int16_t h)
{
    while (t_abs(h) > 0x400) {
        h = t16(h < 0 ? h + 0x400 : h - 0x400);
    }
    return h;
}

// The helm and speed of mode m for the locals' headings, side, weave and intent.
static void t_model(int m, int16_t *helm, int16_t *speed)
{
    int16_t eh = dw.dgroup.enemy_obj.heading;
    int16_t b = dw.game.enemy_bearing;
    uint8_t side = ds.ai_weave_side;
    *speed = dw.dgroup.enemy_obj.speed;
    switch (m) {
    case 0:
        *helm = t_helm(t16(eh - b));
        break;
    case 1:
        *helm = t_helm(t_wrap(t16(eh - t16(b + 0x200))));
        break;
    case 2:
        *helm = t_helm(t_wrap(t16(eh - t16(b + (side != 0 ? 0x100 : 0x301)))));
        break;
    case 3:
        if (*speed > 0) {
            *helm = -0x50;
        } else {
            *helm = 0;
            *speed = 0;
        }
        break;
    case 4:
        *helm = 0;
        break;
    case 5:
        *helm = t_helm(t_wrap(t16(eh - t16(b + (side != 0 ? 0x24B : 0x1B5)))));
        break;
    case 6: {
        int16_t h = t16(eh - t16(b + (side != 0 ? 0x4B : 0x3B5)));
        if (dw.game.enemy_intent != 0 && dw.game.enemy_weave != 0) {
            h = t16(h + dw.game.enemy_weave);
        }
        *helm = t_helm(t_wrap(h));
        break;
    }
    default:
        *helm = t_helm(t16(eh - dw.dgroup.ship_obj.heading));
        break;
    }
}

// The steering mode the decision took: over 64 enemy headings (0 to 3F0h) the one mode whose model
// gives every helm and speed; -1 when none, -2 when more than one fits, -3 when a decision failed.
static int mode_seen(void)
{
    bool fits[8];
    for (int m = 0; m < 8; m++) {
        fits[m] = true;
    }
    dw.dgroup.ship_obj.heading = 0x123;
    for (int k = 0; k < 64; k++) {
        dw.dgroup.enemy_obj.heading = (int16_t)(k * 0x10);
        if (!decide(SEED)) {
            return -3;
        }
        for (int m = 0; m < 8; m++) {
            int16_t helm = 0;
            int16_t speed = 0;
            t_model(m, &helm, &speed);
            fits[m] = fits[m] && helm == dout.enemy_helm && speed == dout.enemy_speed;
        }
    }
    int found = -1;
    for (int m = 0; m < 8; m++) {
        if (fits[m]) {
            found = found == -1 ? m : -2;
        }
    }
    return found;
}

// DC-1 (CP_231 F-1): an intent with the enemy beyond 1700 makes tactic 7 an attack (0); at 1700
// it stays 7.
UTEST(ai, DC_1_intent_tactic)
{
    static const int32_t dist[2] = {1701, 1700};
    static const uint8_t want[2] = {0, 7};
    for (int r = 0; r < 2; r++) {
        dc_reset();
        dw.game.enemy_intent = 1;
        dw.game.enemy_tactic = 7;
        dw.dgroup.enemy_dist = dist[r];
        ASSERT_TRUE(decide(SEED));
        EXPECT_EQ(N(want[r]), N(dout.enemy_tactic));
    }
}

// DC-2 (CP_231 F-1): no intent, the mode by tactic, distance, fight_started and personality.
UTEST(ai, DC_2_modes_by_tactic)
{
    static const struct {
        int32_t tactic, dist, started, pers, m;
    } rows[] = {
        {0, 701, 0, 5, 0}, {0, 701, 1, 5, 6},    {0, 700, 0, 4, 7}, {0, 651, 0, 4, 7},
        {0, 700, 0, 3, 2}, {0, 651, 0, 3, 2},    {0, 650, 0, 4, 5}, {1, 701, 0, 5, 0},
        {1, 651, 0, 5, 2}, {1, 650, 0, 5, 5},    {2, 701, 0, 5, 0}, {2, 500, 0, 5, 3},
        {2, 499, 0, 5, 1}, {3, 701, 0, 5, 0},    {3, 500, 0, 5, 3}, {3, 499, 0, 5, 1},
        {4, 600, 0, 5, 1}, {5, 600, 0, 5, 4},    {6, 600, 0, 5, 4}, {7, 600, 0, 5, 5},
        {8, 600, 0, 5, 4}, {0xFF, 600, 0, 5, 4},
    };
    for (size_t r = 0; r < COUNT(rows); r++) {
        dc_reset();
        dw.game.enemy_tactic = (uint8_t)rows[r].tactic;
        dw.dgroup.enemy_dist = rows[r].dist;
        dw.game.fight_started = (uint8_t)rows[r].started;
        dw.game.enemy_type = (uint8_t)rows[r].pers;
        dw.game.enemy_weave = 9; // not added without an intent
        int m = mode_seen();
        if (m != rows[r].m) {
            fprintf(stderr, "DC-2 row %zu: mode %d\n", r, m);
        }
        EXPECT_EQ(N(rows[r].m), N(m));
    }
}

// DC-3 (CP_231 F-1): an intent: within 350 with a weave the weave (6), else toward (0).
UTEST(ai, DC_3_intent_modes)
{
    static const struct {
        int32_t dist;
        uint8_t weave;
        int m;
    } rows[3] = {{349, 3, 6}, {350, 3, 0}, {349, 0, 0}};
    for (int r = 0; r < 3; r++) {
        dc_reset();
        dw.game.enemy_intent = 2;
        dw.dgroup.enemy_dist = rows[r].dist;
        dw.game.enemy_weave = rows[r].weave;
        EXPECT_EQ(N(rows[r].m), N(mode_seen()));
    }
}

// DC-4 (CP_231 F-1): the tactic's age: 2160 frames kept; 2161 and 10000h: tactic 4, mode 1, the
// time now; tactic 6 at 5000 kept; a time ahead of frame_count becomes frame_count.
UTEST(ai, DC_4_tactic_time)
{
    static const struct {
        uint8_t tactic;
        uint32_t frame, time;
        uint8_t want_tactic;
        uint32_t want_time;
        int m;
    } rows[5] = {
        {2, 100000, 100000 - 2160, 2, 100000 - 2160, 0},
        {2, 100000, 100000 - 2161, 4, 100000, 1},
        {2, 0x20000, 0x10000, 4, 0x20000, 1},
        {6, 100000, 95000, 6, 95000, 4},
        {2, 100000, 100001, 2, 100000, 0},
    };
    for (int r = 0; r < 5; r++) {
        dc_reset();
        dw.game.enemy_tactic = rows[r].tactic;
        dw.dgroup.enemy_dist = 800;
        dw.dgroup.frame_count = rows[r].frame;
        dw.game.enemy_tactic_time = (int32_t)rows[r].time;
        EXPECT_EQ(N(rows[r].m), N(mode_seen()));
        EXPECT_EQ(N(rows[r].want_tactic), N(dout.enemy_tactic));
        EXPECT_EQ(N(rows[r].want_time), N(dout.enemy_tactic_time));
    }
}

// DC-5 (CP_231 F-1): the weave's side: 5 seconds either way kept; 6 either way turned with the
// time the second; time 80000000h at second 0 (labs stays negative) kept.
UTEST(ai, DC_5_weave_side)
{
    static const struct {
        int32_t second, time;
        uint8_t side, want_side;
        int32_t want_time;
    } rows[5] = {{105, 100, 1, 1, 100},
                 {95, 100, 1, 1, 100},
                 {106, 100, 1, 0, 106},
                 {94, 100, 0, 1, 94},
                 {0, (int32_t)0x80000000u, 1, 1, (int32_t)0x80000000u}};
    for (int r = 0; r < 5; r++) {
        dc_reset();
        dw.dgroup.second = rows[r].second;
        ds.ai_weave_time = rows[r].time;
        ds.ai_weave_side = rows[r].side;
        ASSERT_TRUE(decide(SEED));
        EXPECT_EQ(N(rows[r].want_side), N(dout.ai_weave_side));
        EXPECT_EQ(N(rows[r].want_time), N(dout.ai_weave_time));
    }
}

// One helm: the locals' enemy heading eh, bearing b, side, weave, intent and tactic at dist.
static int16_t helm_of(uint8_t tactic, uint8_t intent, int32_t dist, int16_t eh, int16_t b,
                       uint8_t side, uint8_t weave, uint8_t started)
{
    dc_reset();
    dw.game.enemy_tactic = tactic;
    dw.game.enemy_intent = intent;
    dw.dgroup.enemy_dist = dist;
    dw.dgroup.enemy_obj.heading = eh;
    dw.game.enemy_bearing = b;
    ds.ai_weave_side = side;
    dw.game.enemy_weave = weave;
    dw.game.fight_started = started;
    dw.dgroup.ship_obj.heading = 0x123;
    if (!decide(SEED)) {
        return 0x7777;
    }
    return dout.enemy_helm;
}

// DC-6 (CP_231 F-2): the helm's edges by mode. Mode 0 (an intent at 1000) on heading - bearing
// (bearing 100h): 20, -20 hold; 21 port; -21 starboard; 200h port, 201h starboard. Mode 1 (tactic
// 4): h 400h starboard, 401h (one pass to 1) hold, 900h (two passes to 100h) port. Modes 2, 5, 6
// hold at their offsets on each side (and the other side's heading off them); mode 6's weave 30
// added with an intent (port), not without one (hold). Mode 7 against our heading 123h. -8000h
// stays -8000h (hold) in modes 0 and 1.
UTEST(ai, DC_6_helm)
{
    static const struct {
        int32_t tactic, intent, dist, eh, b, side, weave, started, helm;
    } rows[] = {
        {0, 1, 1000, 0x100 + 20, 0x100, 0, 0, 0, -0x48},
        {0, 1, 1000, 0x100 - 20, 0x100, 0, 0, 0, -0x48},
        {0, 1, 1000, 0x100 + 21, 0x100, 0, 0, 0, -0x4B},
        {0, 1, 1000, 0x100 - 21, 0x100, 0, 0, 0, -0x4D},
        {0, 1, 1000, 0x300, 0x100, 0, 0, 0, -0x4B},
        {0, 1, 1000, 0x301, 0x100, 0, 0, 0, -0x4D},
        {4, 0, 1000, 0x600, 0, 0, 0, 0, -0x4D},
        {4, 0, 1000, 0x601, 0, 0, 0, 0, -0x48},
        {4, 0, 1000, 0xB00, 0, 0, 0, 0, -0x4B},
        {1, 0, 651, 0x301, 0, 0, 0, 0, -0x48},
        {1, 0, 651, 0x100, 0, 1, 0, 0, -0x48},
        {1, 0, 651, 0x301, 0, 1, 0, 0, -0x4D},
        {1, 0, 650, 0x1B5, 0, 0, 0, 0, -0x48},
        {1, 0, 650, 0x24B, 0, 1, 0, 0, -0x48},
        {1, 0, 650, 0x24B, 0, 0, 0, 0, -0x4B},
        {0, 0, 701, 0x3B5, 0, 0, 30, 1, -0x48},
        {0, 0, 701, 0x4B, 0, 1, 30, 1, -0x48},
        {0, 1, 349, 0x3B5, 0, 0, 30, 0, -0x4B},
        {0, 0, 700, 0x123, 0, 0, 0, 0, 0x7777},
        {0, 1, 1000, -0x8000, 0, 0, 0, 0, -0x48},
        {4, 0, 1000, -0x8000 + 0x200, 0, 0, 0, 0, -0x48},
    };
    for (size_t r = 0; r < COUNT(rows); r++) {
        if (rows[r].helm == 0x7777) {
            // Mode 7 (personality 4 at 700): our heading 123h; the enemy's 123h holds, 123h + 21
            // turns to port.
            dc_reset();
            dw.game.enemy_type = 4;
            dw.dgroup.enemy_dist = 700;
            dw.dgroup.ship_obj.heading = 0x123;
            dw.dgroup.enemy_obj.heading = 0x123;
            ASSERT_TRUE(decide(SEED));
            EXPECT_EQ(N(-0x48), N(dout.enemy_helm));
            dw.dgroup.enemy_obj.heading = 0x123 + 21;
            ASSERT_TRUE(decide(SEED));
            EXPECT_EQ(N(-0x4B), N(dout.enemy_helm));
            continue;
        }
        int16_t h = helm_of((uint8_t)rows[r].tactic, (uint8_t)rows[r].intent, rows[r].dist,
                            t16(rows[r].eh), t16(rows[r].b), (uint8_t)rows[r].side,
                            (uint8_t)rows[r].weave, (uint8_t)rows[r].started);
        if (h != rows[r].helm) {
            fprintf(stderr, "DC-6 row %zu: helm %d\n", r, h);
        }
        EXPECT_EQ(N(rows[r].helm), N(h));
    }
}

// DC-7 (CP_231 F-2): mode 3 (tactic 2 at 600): speed 1 -50h, the speed kept; 0 and -1 helm 0 and
// speed 0; mode 4 (tactic 5) helm 0, speed -3 kept.
UTEST(ai, DC_7_stop)
{
    static const struct {
        uint8_t tactic;
        int16_t speed, helm, want_speed;
    } rows[4] = {{2, 1, -0x50, 1}, {2, 0, 0, 0}, {2, -1, 0, 0}, {5, -3, 0, -3}};
    for (int r = 0; r < 4; r++) {
        dc_reset();
        dw.game.enemy_tactic = rows[r].tactic;
        dw.dgroup.enemy_dist = 600;
        dw.dgroup.enemy_obj.speed = rows[r].speed;
        ASSERT_TRUE(decide(SEED));
        EXPECT_EQ(N(rows[r].helm), N(dout.enemy_helm));
        EXPECT_EQ(N(rows[r].want_speed), N(dout.enemy_speed));
    }
}

// DC-8 (CP_231 F-3): in range: tactic 0 and 7 within 3000, 1 within 675; 2 at 0 not.
UTEST(ai, DC_8_in_range)
{
    static const struct {
        int32_t tactic, dist, in;
    } rows[7] = {{0, 2999, 1}, {0, 3000, 0}, {1, 674, 1}, {1, 675, 0},
                 {7, 2999, 1}, {7, 3000, 0}, {2, 0, 0}};
    for (int r = 0; r < 7; r++) {
        dc_reset();
        dw.game.enemy_tactic = (uint8_t)rows[r].tactic;
        dw.dgroup.enemy_dist = rows[r].dist;
        for (int i = 0; i < 10; i++) {
            dw.game.enemy.slots[i].mode = 7;
        }
        dw.game.enemy_weave = 7;
        ASSERT_TRUE(decide(SEED));
        EXPECT_EQ(N(rows[r].in), N(dout.in_range));
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(N(rows[r].in != 0 ? 0 : 7), N(dout.slot_mode[i]));
        }
        EXPECT_EQ(N(7), N(dout.enemy_weave));
    }
}

// The decision in range (tactic 0 at dist) for personality pers, the slots' modes preset 7.
static void in_range_set(uint8_t pers, int32_t dist)
{
    dc_reset();
    dw.game.enemy_type = pers;
    dw.dgroup.enemy_dist = dist;
    for (int i = 0; i < 10; i++) {
        dw.game.enemy.slots[i].mode = 7;
    }
    dw.game.enemy_weave = 7;
}

// DC-9 (CP_231 F-3, F-4): personality 2, n 3: range[0] of weapon 3 dist + 1 targets (all ten 0,
// then slots 0-2 by the d100, draw 1), dist does not (no target roll: the d20 is draw 1); n 10
// reads pois[0].name[4..5] ("ABCDEF": 4645h, in range at 2999; zeros: not); c counts our charged
// weapons up to weapon_count (personality 4: only weapon 3 of 4 charged, e 0: modes 3).
UTEST(ai, DC_9_range_word)
{
    static const Roll want[2] = {{1, 100, 0, 69}, {2, 20, 0, 8}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    for (int r = 0; r < 2; r++) {
        in_range_set(2, 1000);
        dw.game.enemy_weapon_count = 3;
        dw.game.enemy_weapons[3].range[0] = (int16_t)(r == 0 ? 1001 : 1000);
        ASSERT_TRUE(decide(seed));
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(N(r == 0 && i < 3 ? 3 : 0), N(dout.slot_mode[i]));
        }
        EXPECT_EQ(N(seed_after(seed, r == 0 ? 2 : 1)), N(dseed_end));
    }
    for (int r = 0; r < 2; r++) {
        in_range_set(2, 2999);
        dw.game.enemy_weapon_count = 10;
        memcpy(dw.game.pois[0].name, r == 0 ? "ABCDEF" : "ABCD\0\0", 7);
        ASSERT_TRUE(decide(seed));
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(N(r == 0 ? 3 : 0), N(dout.slot_mode[i]));
        }
        EXPECT_EQ(N(seed_after(seed, r == 0 ? 2 : 1)), N(dseed_end));
    }
    in_range_set(4, 1000);
    dw.game.weapon_count = 4;
    dw.game.weapons[3].charges = 1;
    dw.game.enemy_weapon_count = 2;
    dw.game.enemy_weapons[2].range[0] = 2000;
    dw.enemy_crew.enemy_crew_alive = 10;
    ASSERT_TRUE(decide(SEED));
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(i < 2 ? 3 : 0), N(dout.slot_mode[i]));
    }
    EXPECT_EQ(N(SEED), N(dseed_end));
    dw.game.weapon_count = 3;
    ASSERT_TRUE(decide(SEED));
    EXPECT_EQ(N(0), N(dout.slot_mode[0]));
}

// One personality-2 decision in range (n 3, range 2000 at 1000) with our crew, the enemy's, c (our
// charged weapons), our hull, level and gunnery.
static void p2_set(int16_t ours, int16_t theirs, int c, int16_t hull, uint8_t level,
                   uint8_t gunnery)
{
    in_range_set(2, 1000);
    dw.game.enemy_weapon_count = 3;
    dw.game.enemy_weapons[3].range[0] = 2000;
    dp.crew_alive = ours;
    dw.enemy_crew.enemy_crew_alive = theirs;
    dw.game.weapon_count = 1;
    dw.game.weapons[0].charges = (uint8_t)c;
    dw.game.ship.hull = hull;
    dw.enemy_crew.enemy_level = level;
    dw.game.ship.gunnery = gunnery;
}

// DC-10 (CP_231 F-4): the crew ratio 111 with no charged weapon and our hull 99 of 100 targets the
// crew on slots 0-2 (no target roll); 110, c 1 and hull 100 roll: d100 69 the weapons, 70 the hull;
// t = 20 - 2 x 3 - (10 - 4) = 8: d20 8 no weave (0), 9 the weave, a roll of 1023 giving FFh.
UTEST(ai, DC_10_targets)
{
    static const Roll quiet[1] = {{1, 20, 0, 8}};
    uint32_t s0 = SEED_OF(quiet);
    ASSERT_NE(N(0), N(s0));
    p2_set(111, 100, 0, 99, 3, 4);
    ASSERT_TRUE(decide(s0));
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(i < 3 ? 1 : 0), N(dout.slot_mode[i]));
    }
    EXPECT_EQ(N(0), N(dout.enemy_weave));
    EXPECT_EQ(N(seed_after(s0, 1)), N(dseed_end));
    static const struct {
        int16_t ours;
        int c;
        int16_t hull;
        int32_t d100;
        uint8_t mode;
    } rows[4] = {
        {110, 0, 99, 69, 3}, {111, 1, 99, 70, 2}, {111, 0, 100, 69, 3}, {110, 0, 99, 70, 2}};
    for (int r = 0; r < 4; r++) {
        Roll want[2] = {{1, 100, rows[r].d100, rows[r].d100}, {2, 20, 0, 8}};
        uint32_t seed = seed_for(want, 2);
        ASSERT_NE(N(0), N(seed));
        p2_set(rows[r].ours, 100, rows[r].c, rows[r].hull, 3, 4);
        ASSERT_TRUE(decide(seed));
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(N(i < 3 ? rows[r].mode : 0), N(dout.slot_mode[i]));
        }
        EXPECT_EQ(N(seed_after(seed, 2)), N(dseed_end));
    }
    static const Roll weave[3] = {{1, 100, 0, 99}, {2, 20, 9, 9}, {3, 1024, 1023, 1023}};
    uint32_t seed = SEED_OF(weave);
    ASSERT_NE(N(0), N(seed));
    p2_set(110, 100, 0, 99, 3, 4);
    ASSERT_TRUE(decide(seed));
    EXPECT_EQ(N(0xFF), N(dout.enemy_weave));
    EXPECT_EQ(N(seed_after(seed, 3)), N(dseed_end));
    static const Roll mid[3] = {{1, 100, 0, 99}, {2, 20, 9, 19}, {3, 1024, 0, 1023}};
    seed = SEED_OF(mid);
    ASSERT_NE(N(0), N(seed));
    ASSERT_TRUE(decide(seed));
    EXPECT_EQ(N(roll_at(seed, 3, 1024) & 0xFF), N(dout.enemy_weave));
    static const Roll edge[2] = {{1, 100, 0, 99}, {2, 20, 8, 8}};
    seed = SEED_OF(edge);
    ASSERT_NE(N(0), N(seed));
    ASSERT_TRUE(decide(seed));
    EXPECT_EQ(N(0), N(dout.enemy_weave));
    EXPECT_EQ(N(seed_after(seed, 2)), N(dseed_end));
}

// DC-11 (CP_231 F-4): personality 4 in range (n 3, range 2000 at 1000): the enemy 9 against our 10:
// d100 79 the crew (1), 80 then c 2 > e 1: the weapons (3); the enemy 10: c 2, e 1 the weapons, c 1
// e 1 and c 0 none (0); no draw then.
UTEST(ai, DC_11_personality_4)
{
    static const struct {
        int16_t theirs;
        int c, e;
        int32_t d100;
        uint8_t mode;
        int draws;
    } rows[5] = {{9, 2, 1, 79, 1, 1},
                 {9, 2, 1, 80, 3, 1},
                 {10, 2, 1, -1, 3, 0},
                 {10, 1, 1, -1, 0, 0},
                 {10, 0, 0, -1, 0, 0}};
    for (int r = 0; r < 5; r++) {
        uint32_t seed = SEED;
        if (rows[r].d100 >= 0) {
            Roll want[1] = {{1, 100, rows[r].d100, rows[r].d100}};
            seed = seed_for(want, 1);
            ASSERT_NE(N(0), N(seed));
        }
        in_range_set(4, 1000);
        dw.game.enemy_weapon_count = 3;
        dw.game.enemy_weapons[3].range[0] = 2000;
        dw.enemy_crew.enemy_crew_alive = rows[r].theirs;
        dw.game.weapon_count = 2;
        for (int i = 0; i < rows[r].c; i++) {
            dw.game.weapons[i].charges = 1;
        }
        for (int i = 0; i < rows[r].e; i++) {
            dw.game.enemy_weapons[i].charges = 1;
        }
        ASSERT_TRUE(decide(seed));
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(N(i < 3 ? rows[r].mode : 0), N(dout.slot_mode[i]));
        }
        EXPECT_EQ(N(7), N(dout.enemy_weave));
        EXPECT_EQ(N(seed_after(seed, rows[r].draws)), N(dseed_end));
    }
}

// DC-12 (CP_231 F-4): personalities 1, 5 and 11 in range: the ten modes 0, the weave kept, no draw.
UTEST(ai, DC_12_no_targets)
{
    static const uint8_t pers[3] = {1, 5, 11};
    for (int r = 0; r < 3; r++) {
        in_range_set(pers[r], 1000);
        dw.game.enemy_weapon_count = 3;
        dw.game.enemy_weapons[3].range[0] = 2000;
        ASSERT_TRUE(decide(SEED));
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(N(0), N(dout.slot_mode[i]));
        }
        EXPECT_EQ(N(7), N(dout.enemy_weave));
        EXPECT_EQ(N(SEED), N(dseed_end));
    }
}

// ----------------------------------------------------------------- AU: combat_ai_update

static World want_w;
static PARTY want_p;
static Sf3SceneState want_s;

static void want_now(void)
{
    memcpy(&want_w, &g_world, sizeof want_w);
    memcpy(&want_p, &g_party, sizeof want_p);
    memcpy(&want_s, &g_sf3, sizeof want_s);
}

// The World, the party and the scene state as the wants have them (the first difference on
// stderr).
static bool state_is(const char *row)
{
    const struct {
        const char *what;
        const void *a, *b;
        size_t n;
    } parts[3] = {{"World", &want_w, &g_world, sizeof want_w},
                  {"party", &want_p, &g_party, sizeof want_p},
                  {"scene", &want_s, &g_sf3, sizeof want_s}};
    for (int k = 0; k < 3; k++) {
        const uint8_t *a = parts[k].a;
        const uint8_t *b = parts[k].b;
        for (size_t i = 0; i < parts[k].n; i++) {
            if (a[i] != b[i]) {
                fprintf(stderr, "%s: the %s differs at byte %zu (want %02X, got %02X)\n", row,
                        parts[k].what, i, a[i], b[i]);
                return false;
            }
        }
    }
    return true;
}

static void ai_run(uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    combat_ai_update();
}

// AU-1 (CP_231 D-4): the stores. Out of range (tactic 0 at 5000): the helm -48h (mode 0), the
// morale 0, the modes and weave preset 7 kept, nothing else, no draw. In range (DC-10's row on the
// globals): the slots' modes 3 on 0-2, 0 on 3-9, the weave 0, two draws. Mode 3 (tactic 2 at 600)
// with the enemy at -1: its speed 0.
UTEST(ai, AU_1_stores)
{
    begin();
    au_base();
    for (int i = 0; i < 10; i++) {
        g_world.game.enemy.slots[i].mode = 7;
    }
    g_world.game.enemy_weave = 7;
    g_world.game.enemy_morale = 99;
    want_now();
    want_w.game.enemy_helm = -0x48;
    want_w.game.enemy_morale = 0;
    ai_run(SEED);
    EXPECT_TRUE(state_is("AU-1 out"));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(SEED, 0);
    static const Roll want[2] = {{1, 100, 0, 69}, {2, 20, 0, 8}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    au_base();
    SF3_GAME *g = &g_world.game;
    g->enemy_type = 2;
    g_world.dgroup.enemy_dist = 1000;
    g->enemy_weapon_count = 3;
    g->enemy_weapons[3].range[0] = 2000;
    g->ship.gunnery = 4;
    for (int i = 0; i < 10; i++) {
        g->enemy.slots[i].mode = 7;
    }
    g->enemy_weave = 7;
    want_now();
    want_w.game.enemy_helm = -0x48;
    for (int i = 0; i < 10; i++) {
        want_w.game.enemy.slots[i].mode = (uint8_t)(i < 3 ? 3 : 0);
    }
    want_w.game.enemy_weave = 0;
    ai_run(seed);
    EXPECT_TRUE(state_is("AU-1 in"));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(seed, 2);
    begin();
    au_base();
    g_world.game.enemy_tactic = 2;
    g_world.dgroup.enemy_dist = 600;
    g_world.dgroup.enemy_obj.speed = -1;
    ai_run(SEED);
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.speed));
    EXPECT_EQ(N(0), N(g_world.game.enemy_helm));
}

// AU-2's fight: personality 2 in range at 1000 (n 1, range 2000), our gunnery 0 and level 1 (t 8),
// the enemy's weapon 0 ready at slot 0 (ship_hit 12, ranges 400, 800, 1200: mode 3's number 13),
// a ramming ship (ram_type 1).
static void au2_set(void)
{
    au_base();
    SF3_GAME *g = &g_world.game;
    g->enemy_type = 2;
    g_world.dgroup.enemy_dist = 1000;
    g_world.enemy_crew.enemy_level = 1;
    g->enemy_weapon_count = 1;
    g->enemy_weapons[1].range[0] = 2000;
    ITEM *it = &g->enemy_weapons[0];
    it->id = 1;
    it->charges = 1;
    it->flags = 0xC0;
    it->ship_hit = 12;
    it->range[0] = 400;
    it->range[1] = 800;
    it->range[2] = 1200;
    g->enemy.ram_type = 1;
}

// AU-2 (CP_231 F-5, F-15): the decision (d100 below 70: modes 3; d20 at most 8: no weave), then the
// volley (enemy shot 0 placed, its d20 at least 13 a hit), then the intent's d100 below 80 (ram:
// intent 1); the draws in that order. A d20 of 12 misses (2 more draws, the intent's at 6).
UTEST(ai, AU_2_fire_then_intent)
{
    static const Roll want[4] = {{1, 100, 0, 69}, {2, 20, 0, 8}, {3, 20, 13, 13}, {4, 100, 0, 79}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    au2_set();
    ai_run(seed);
    WorldDgroup *d = &g_world.dgroup;
    EXPECT_EQ(N(3), N(g_world.game.enemy.slots[0].mode));
    EXPECT_EQ(N(16), N(d->enemy_shots[0].speed));
    EXPECT_EQ(N(0), N(d->enemy_shots[0].unknown_24));
    EXPECT_EQ(N(0), N(d->enemy_shots[0].active));
    EXPECT_EQ(N(1), N(g_world.game.enemy_fired));
    EXPECT_EQ(N(1), N(g_world.game.enemy_intent));
    DRAWS(seed, 4);
    static const Roll miss[5] = {
        {1, 100, 0, 69}, {2, 20, 0, 8}, {3, 20, 12, 12}, {4, 40, 0, 39}, {6, 100, 80, 99}};
    seed = SEED_OF(miss);
    ASSERT_NE(N(0), N(seed));
    begin();
    au2_set();
    d->enemy_shots[0].active = 1;
    ai_run(seed);
    EXPECT_EQ(N(1), N(d->enemy_shots[0].active));
    EXPECT_EQ(N(0), N(g_world.game.enemy_intent));
    DRAWS(seed, 6);
}

// AU-3 (CP_231 F-5): after the volley the tactic 1 (at 600, in range) becomes 0; 7 (at 2000) stays;
// tactic 1 at 700 (out of range) stays 1, no volley (enemy_fired 0).
UTEST(ai, AU_3_tactic_after)
{
    static const struct {
        uint8_t tactic;
        int32_t dist;
        uint8_t want, fired;
    } rows[3] = {{1, 600, 0, 1}, {7, 2000, 7, 1}, {1, 700, 1, 0}};
    for (int r = 0; r < 3; r++) {
        begin();
        au_base();
        SF3_GAME *g = &g_world.game;
        g->enemy_tactic = rows[r].tactic;
        g_world.dgroup.enemy_dist = rows[r].dist;
        g->enemy_weapons[0].id = 1;
        g->enemy_weapons[0].charges = 1;
        g->enemy_weapons[0].flags = 0xC0;
        g->enemy_weapons[0].ship_hit = 30;
        Roll want[1] = {{1, 20, 1, 19}};
        uint32_t seed = seed_for(want, 1);
        ASSERT_NE(N(0), N(seed));
        ai_run(seed);
        EXPECT_EQ(N(rows[r].want), N(g->enemy_tactic));
        EXPECT_EQ(N(rows[r].fired), N(g->enemy_fired));
    }
}

// AU-4 (CP_231 F-5): the intent in range (tactic 0 at dist, personality 5). Ram (ram_type 1): the
// enemy 10 against our 10 at 626 rolls (79: 1, 80: none); 9 against 10 none, no draw; at 625 none.
// No ram: our maneuver FFh (-1) below its 0: shear at 626 (79: 2), none at 625; equal maneuvers:
// the ratio 121 (enemy 121, ours 100) rolls 74: grapple (3), 75 none; 120 no draw.
UTEST(ai, AU_4_intent)
{
    static const struct {
        int32_t ram, our_man, theirs, ours, dist, d100, intent, draws;
    } rows[10] = {
        {1, 0, 10, 10, 626, 79, 1, 1},    {1, 0, 10, 10, 626, 80, 0, 1},
        {1, 0, 9, 10, 626, -1, 0, 0},     {1, 0, 10, 10, 625, -1, 0, 0},
        {0, 0xFF, 10, 10, 626, 79, 2, 1}, {0, 0xFF, 10, 10, 625, -1, 0, 0},
        {0, 0, 121, 100, 626, 74, 3, 1},  {0, 0, 121, 100, 626, 75, 0, 1},
        {0, 0, 120, 100, 626, -1, 0, 0},  {0, 0, 99, 100, 626, -1, 0, 0},
    };
    for (int r = 0; r < 10; r++) {
        uint32_t seed = SEED;
        if (rows[r].d100 >= 0) {
            Roll want[1] = {{1, 100, rows[r].d100, rows[r].d100}};
            seed = seed_for(want, 1);
            ASSERT_NE(N(0), N(seed));
        }
        begin();
        au_base();
        SF3_GAME *g = &g_world.game;
        g->enemy.ram_type = (uint8_t)rows[r].ram;
        g->ship.maneuver = (uint8_t)rows[r].our_man;
        g_world.dgroup.enemy_dist = rows[r].dist;
        g_world.enemy_crew.enemy_crew_alive = (int16_t)rows[r].theirs;
        g_world.enemy_crew.enemy_crew_count = 10;
        for (int i = 0; i < 10; i++) {
            g_world.enemy_crew_hp[i] = 0;
            g->crew_hp[10 + i] = 0;
        }
        // The counts kept: the recounts find what the row sets (no hp above 1 but the row's).
        g_party.crew_alive = (int16_t)rows[r].ours;
        g_world.enemy_crew.enemy_crew_count = (int16_t)rows[r].theirs;
        for (int i = 0; i < rows[r].theirs && i < 144; i++) {
            g_world.enemy_crew_hp[i] = 10;
        }
        for (int i = 0; i < rows[r].ours && i < 110; i++) {
            g->crew_hp[10 + i] = 10;
        }
        ai_run(seed);
        if (g->enemy_intent != rows[r].intent) {
            fprintf(stderr, "AU-4 row %d: intent %d\n", r, g->enemy_intent);
        }
        EXPECT_EQ(N(rows[r].intent), N(g->enemy_intent));
        DRAWS(seed, rows[r].draws);
    }
}

// AU-5 (CP_231 F-6): crew_hp[0-9] 100 + i into the officers' hp (crew[9] 109 seen); the count
// unchanged: no line, the split kept, no draw.
UTEST(ai, AU_5_officers_hp)
{
    begin();
    au_base();
    for (int i = 0; i < 10; i++) {
        g_world.game.crew_hp[i] = (int16_t)(100 + i);
        g_world.game.crew_hp[10 + i] = 0;
    }
    g_party.spare_crew = 77;
    g_party.gunners = 78;
    want_now();
    for (int i = 0; i < 10; i++) {
        want_p.crew[i].hp = (int16_t)(100 + i);
    }
    want_w.game.enemy_helm = -0x48;
    want_w.game.enemy_morale = 0;
    ai_run(SEED);
    EXPECT_TRUE(state_is("AU-5"));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(SEED, 0);
}

// AU-6 (CP_231 F-6): the count of crew_hp above 1: hp 1 not, 2 yes, crew_hp[119] yes.
UTEST(ai, AU_6_count)
{
    begin();
    au_base();
    SF3_GAME *g = &g_world.game;
    for (int i = 0; i < 10; i++) {
        g->crew_hp[10 + i] = 0;
    }
    for (int i = 0; i < 6; i++) {
        g_party.crew_positions[i] = (uint8_t)(i + 1);
        g->crew_hp[i] = 10;
    }
    g->crew_hp[10] = 1;
    g->crew_hp[11] = 2;
    g->crew_hp[119] = 3;
    g_party.crew_alive = 99;
    ai_run(SEED);
    EXPECT_EQ(N(8), N(g_party.crew_alive));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(SEED, 0);
}

// AU-7's crew: positions {1, 2, 3, 0, 5, 6}; officers' hp 0, 1, -2, -, 5, 1 (crew_hp[0-5]); five
// sailors of 10 (the count 6 against 99: the recount); jam_streaks[1]'s x and y give the empty
// holder's word.
static void au7_set(int16_t x, int16_t y)
{
    au_base();
    SF3_GAME *g = &g_world.game;
    static const uint8_t pos[6] = {1, 2, 3, 0, 5, 6};
    static const int16_t hp[6] = {0, 1, -2, 0, 5, 1};
    for (int i = 0; i < 6; i++) {
        g_party.crew_positions[i] = pos[i];
        g->crew_hp[i] = hp[i];
    }
    for (int i = 0; i < 10; i++) {
        g->crew_hp[10 + i] = (int16_t)(i < 5 ? 10 : 0);
    }
    g_party.crew_alive = 99;
    g_world.dgroup.jam_streaks[1].x = x;
    g_world.dgroup.jam_streaks[1].y = y;
}

// AU-7 (CP_231 F-6, F-7): the deaths and promotions. Word 0: the captain dead, OFFICER1 promoted
// (positions 0 and 1 then 0: positions[0] = positions[0]), the empty 1ST MATE dead, the HELMSMAN
// dead (the empty position 3's word 0: no promotion), the empty 2nd HELMSMAN dead; officers 2 (4,
// 5). Word FFFFh (-1) the same. Word 1 (x 100h): no empty position dies; the HELMSMAN's promotion
// of position 3's empty holder copies position 4's id into 2 (positions[2i]), its name the stray
// bytes:
// "" with zero routes, "A" from route[0].cell_y 4100h, and to destination_name "XY" through the
// routes' 41h-44h bytes; officers 3.
UTEST(ai, AU_7_promotions)
{
    static const char *const word0[5] = {
        "line: THE CAPTAIN IS DEAD!", "line: PROMOTING OFFICER1 TO CAPTAIN.",
        "line: THE 1ST MATE IS DEAD!", "line: THE HELMSMAN IS DEAD!",
        "line: THE 2nd HELMSMAN IS DEAD!"};
    static const int word0_c[5] = {0x0E, 0x07, 0x0E, 0x0E, 0x0E};
    static const int16_t xs[2] = {0, (int16_t)-0x100};
    static const int16_t ys[2] = {0, 0x12FF};
    for (int r = 0; r < 2; r++) {
        begin();
        au7_set(xs[r], ys[r]);
        ai_run(SEED);
        EXPECT_TRUE(log_is(word0, word0_c, 5));
        static const uint8_t after[6] = {0, 0, 0, 0, 5, 6};
        EXPECT_EQ(0, memcmp(after, g_party.crew_positions, 6));
        EXPECT_EQ(N(4), N(g_party.spare_crew + g_party.gunners + g_party.sailing_crew));
        DRAWS(SEED, 0);
    }
    char long_name[64];
    snprintf(long_name, sizeof long_name, "AAABBBBCCCC%sXY", "DDDDDDDDDDDDDDDDDDDDDDDD");
    ASSERT_EQ(N(37), N(strlen(long_name)));
    for (int r = 0; r < 3; r++) {
        begin();
        au7_set(0x100, 0);
        WorldDgroup *d = &g_world.dgroup;
        const char *name = "";
        if (r == 1) {
            d->route[0].cell_y = 0x4100;
            name = "A";
        } else if (r == 2) {
            d->route[0].cell_y = 0x41414141;
            d->route[0].sys_x = 0x42424242;
            d->route[0].sys_y = 0x43434343;
            SPACE_POS dd = {0x44444444, 0x44444444, 0x44444444, 0x44444444, 0x44444444, 0x44444444};
            d->route[1] = dd;
            memcpy(d->destination_name, "XY", 3);
            name = long_name;
        }
        ai_run(SEED);
        char promo[LOG_NAME];
        snprintf(promo, sizeof promo, "line: PROMOTING %s TO HELMSMAN.", name);
        const char *want[4] = {"line: THE CAPTAIN IS DEAD!", "line: PROMOTING OFFICER1 TO CAPTAIN.",
                               "line: THE HELMSMAN IS DEAD!", promo};
        static const int want_c[4] = {0x0E, 0x07, 0x0E, 0x07};
        EXPECT_TRUE(log_is(want, want_c, 4));
        static const uint8_t after[6] = {0, 0, 5, 0, 5, 6};
        EXPECT_EQ(0, memcmp(after, g_party.crew_positions, 6));
        EXPECT_EQ(N(3), N(g_party.spare_crew + g_party.gunners + g_party.sailing_crew));
    }
}

// AU-8's crew: six officers alive (positions 1-6, crew_hp[0-5] 10) and s sailors (crew_hp[10..]),
// the count against 99 (the recount), gunners_needed and crew_min.
static void au8_set(int s, int16_t needed, uint8_t crew_min)
{
    au_base();
    SF3_GAME *g = &g_world.game;
    for (int i = 0; i < 6; i++) {
        g_party.crew_positions[i] = (uint8_t)(i + 1);
        g->crew_hp[i] = 10;
    }
    for (int i = 0; i < 110; i++) {
        g->crew_hp[10 + i] = (int16_t)(i < s ? 10 : 0);
    }
    g_party.crew_alive = 99;
    g_party.gunners_needed = needed;
    g->ship.crew_min = crew_min;
    g->ship.maneuver_base = 2;
    g_party.position_level[2] = 9;
    g_prefs.difficulty = 1;
}

// AU-8 (CP_231 F-8): the split. 18 sailors with 18 needed: gunners 18, spare and sailing 0 (crew
// 18); 19 needed: gunners 18; 5 sailors, none needed: crew_min 5 sailing 5 spare 0, 6 sailing 5, 4
// sailing 4 spare 1. EASY: helmsman level 21 (speed 7) 8, 24 (8) 8, and maneuver 0; not EASY
// (level 9: 3) 3, maneuver 2 + 3 (sailing 0 below crew_min / 4). reverse_speed_max for speeds 1,
// 2, 3: 1, 2, 2. (The ship's crew byte is the low byte of a sum of at most 120, and the speed byte
// is never negative after ship_speed_update, so CP_231 AU-8's 300 and FFh rows cannot be formed.)
UTEST(ai, AU_8_split)
{
    static const struct {
        int s;
        int16_t needed;
        uint8_t crew_min;
        int16_t gunners, sailing, spare;
    } rows[5] = {{18, 18, 5, 18, 0, 0},
                 {18, 19, 5, 18, 0, 0},
                 {5, 0, 5, 0, 5, 0},
                 {5, 0, 6, 0, 5, 0},
                 {5, 0, 4, 0, 4, 1}};
    for (int r = 0; r < 5; r++) {
        begin();
        au8_set(rows[r].s, rows[r].needed, rows[r].crew_min);
        ai_run(SEED);
        EXPECT_EQ(N(rows[r].gunners), N(g_party.gunners));
        EXPECT_EQ(N(rows[r].sailing), N(g_party.sailing_crew));
        EXPECT_EQ(N(rows[r].spare), N(g_party.spare_crew));
        EXPECT_EQ(N(rows[r].gunners + rows[r].sailing + rows[r].spare), N(g_world.game.ship.crew));
        EXPECT_EQ(N(6 + rows[r].s), N(g_party.crew_alive));
        DRAWS(SEED, 0);
    }
    static const struct {
        int16_t difficulty;
        uint8_t level;
        uint8_t speed, maneuver;
    } easy[3] = {{0, 21, 8, 0}, {0, 24, 8, 0}, {1, 9, 3, 5}};
    for (int r = 0; r < 3; r++) {
        begin();
        au8_set(5, 0, 30);
        g_prefs.difficulty = easy[r].difficulty;
        g_party.position_level[2] = easy[r].level;
        ai_run(SEED);
        EXPECT_EQ(N(easy[r].speed), N(g_world.game.ship.speed));
        EXPECT_EQ(N(easy[r].maneuver), N(g_world.game.ship.maneuver));
    }
    static const uint8_t levels[3] = {3, 6, 9};
    static const int16_t rev[3] = {1, 2, 2};
    for (int r = 0; r < 3; r++) {
        begin();
        au8_set(5, 0, 5);
        g_party.position_level[2] = levels[r];
        g_world.dgroup.reverse_speed_max = 77;
        ai_run(SEED);
        EXPECT_EQ(N(rev[r]), N(g_world.dgroup.reverse_speed_max));
    }
}

// AU-9's enemy: count 10 of hp 10, alive 10, spare 10, sailing 4, gunners 6, crew_min 8, base 4,
// level 3 (speed 1 by helm 3), party 1.
static void au9_set(void)
{
    au_base();
    WorldEnemyCrew *ec = &g_world.enemy_crew;
    ec->enemy_spare_crew = 10;
    ec->enemy_sailing_crew = 4;
    ec->enemy_gunners = 6;
    g_world.game.enemy.crew_min = 8;
    g_world.game.enemy.maneuver_base = 4;
    g_world.game.enemy_tactic = 5; // out of range, no flee
}

// AU-9 (CP_231 F-9): the enemy's recount: hp 1 not, 2 yes, the entry at count - 1 yes, at count not
// (k 2 of count 5: losses 8 off spare 10); none alive: tactic 6, hostility 0, alive 0, the rest
// kept (no speed update, no morale); unchanged: nothing (party kept); losses 3 of spare 5 leave 2;
// 7 (spare 5, sailing 4) spare 0, sailing 2; 12 (gunners 6) gunners 3, the timers rebuilt; -2 spare
// 7. The timers: slots 0, 1, 9 of crews 2, 1, 3 against gunners 2 {60, 60, 0..., 2}; slot 0 of 7
// against 0: 10 (five passes). The maneuver by sailing against crew_min 8: 1 + 3, 2 + 2, 4 + 1, 7 +
// 1, 8 + 0, -1 + 3 (floor 0), capped at 5; the copies; helm 6 at level 9: one speed draw.
UTEST(ai, AU_9_enemy_crew)
{
    begin();
    au9_set();
    WorldEnemyCrew *ec = &g_world.enemy_crew;
    SF3_GAME *g = &g_world.game;
    ec->enemy_crew_count = 5;
    static const int16_t hp[6] = {1, 2, 0, 0, 7, 9};
    for (int i = 0; i < 10; i++) {
        g_world.enemy_crew_hp[i] = (int16_t)(i < 6 ? hp[i] : 10);
    }
    ai_run(SEED);
    EXPECT_EQ(N(2), N(ec->enemy_crew_alive));
    EXPECT_EQ(N(2), N(ec->enemy_spare_crew));
    EXPECT_EQ(N(0), N(g->enemy.party));
    EXPECT_EQ(N(1), N(g->enemy.speed));
    EXPECT_EQ(N(1), N(g->enemy_speed));
    DRAWS(SEED, 0);
    begin();
    au9_set();
    for (int i = 0; i < 10; i++) {
        g_world.enemy_crew_hp[i] = (int16_t)(i % 2);
    }
    g->hostility = 50;
    g->enemy_morale = 33;
    want_now();
    want_w.game.enemy_tactic = 6;
    want_w.game.hostility = 0;
    want_w.enemy_crew.enemy_crew_alive = 0;
    want_w.game.enemy_helm = 0;
    ai_run(SEED);
    EXPECT_TRUE(state_is("AU-9 none"));
    DRAWS(SEED, 0);
    begin();
    au9_set();
    want_now();
    want_w.game.enemy_helm = 0;
    want_w.game.enemy_morale = 0;
    ai_run(SEED);
    EXPECT_TRUE(state_is("AU-9 kept"));
    static const struct {
        int16_t alive_before, spare, sailing, gunners;
        int16_t w_spare, w_sailing, w_gunners;
        bool timers;
    } loss[4] = {{13, 5, 4, 6, 2, 4, 6, false},
                 {17, 5, 4, 6, 0, 2, 6, false},
                 {22, 5, 4, 6, 0, 0, 3, true},
                 {8, 5, 4, 6, 7, 4, 6, false}};
    for (int r = 0; r < 4; r++) {
        begin();
        au9_set();
        ec->enemy_crew_alive = loss[r].alive_before;
        ec->enemy_spare_crew = loss[r].spare;
        ec->enemy_sailing_crew = loss[r].sailing;
        ec->enemy_gunners = loss[r].gunners;
        for (int i = 0; i < 10; i++) {
            g->enemy_weapon_timers[i] = 99;
        }
        ai_run(SEED);
        EXPECT_EQ(N(10), N(ec->enemy_crew_alive));
        EXPECT_EQ(N(loss[r].w_spare), N(ec->enemy_spare_crew));
        EXPECT_EQ(N(loss[r].w_sailing), N(ec->enemy_sailing_crew));
        EXPECT_EQ(N(loss[r].w_gunners), N(ec->enemy_gunners));
        EXPECT_EQ(N(loss[r].timers ? 0 : 99), N(g->enemy_weapon_timers[0]));
    }
    static const struct {
        int16_t gunners;
        int16_t crew[3];
        uint8_t want[10];
    } tim[2] = {{2, {2, 1, 3}, {60, 60, 0, 0, 0, 0, 0, 0, 0, 2}},
                {0, {7, 0, 0}, {10, 0, 0, 0, 0, 0, 0, 0, 0, 0}}};
    for (int r = 0; r < 2; r++) {
        begin();
        au9_set();
        ec->enemy_crew_alive = 11;
        ec->enemy_spare_crew = 0;
        ec->enemy_sailing_crew = 0;
        ec->enemy_gunners = (int16_t)(tim[r].gunners + 1);
        static const int at[3] = {0, 1, 9};
        for (int k = 0; k < 3; k++) {
            g->enemy.slots[at[k]].item = (int16_t)(k + 1);
            g->enemy.slots[at[k]].crew = tim[r].crew[k];
        }
        g->enemy.slots[5].crew = 4; // no item: not counted
        ai_run(SEED);
        EXPECT_EQ(N(tim[r].gunners), N(ec->enemy_gunners));
        EXPECT_EQ(0, memcmp(tim[r].want, g->enemy_weapon_timers, 10));
    }
    static const int16_t sails[6] = {1, 2, 4, 7, 8, -1};
    static const uint8_t mans[6] = {7, 6, 5, 5, 4, 7};
    for (int r = 0; r < 6; r++) {
        begin();
        au9_set();
        g->enemy.maneuver_base = (uint8_t)(r == 4 ? 4 : 0);
        ec->enemy_crew_alive = 11;
        ec->enemy_spare_crew = 1;
        ec->enemy_sailing_crew = sails[r];
        ai_run(SEED);
        uint8_t want = (uint8_t)(r == 4 ? 4 : mans[r] - 4);
        EXPECT_EQ(N(want), N(g->enemy.maneuver));
        EXPECT_EQ(N(want), N(g->enemy_maneuver));
    }
    begin();
    au9_set();
    ec->enemy_crew_alive = 11;
    ec->enemy_spare_crew = 1;
    ec->enemy_sailing_crew = 1;
    g->enemy.maneuver_base = 4;
    ai_run(SEED);
    EXPECT_EQ(N(5), N(g->enemy.maneuver));
    begin();
    au9_set();
    ec->enemy_crew_alive = 11;
    g->enemy.helm = 6;
    ec->enemy_level = 9;
    ai_run(SEED);
    EXPECT_EQ(N(3 + roll_at(SEED, 1, 4)), N(g->enemy.speed));
    DRAWS(SEED, 1);
}

// AU-10's morale M and the hull's percentage P: the hulls equal (P of 100 on both sides), the crews
// equal, the levels and attacks 0, enemy_crew_ac M against crew_ac 0.
static void au10_set(uint8_t pers, uint8_t tactic, int8_t m, int16_t p)
{
    au_base();
    SF3_GAME *g = &g_world.game;
    g->enemy_type = pers;
    g->enemy_tactic = tactic;
    g->enemy.hull = p;
    g->ship.hull = p;
    g->enemy_crew_ac = m;
}

// AU-10 (CP_231 F-10): the morale from distinct terms (hulls 150 - 100, crews 7 - 3, levels 80h
// (-128) - 10, attacks 2 x (9 - 4), ACs 3 - 8: -79); the percentage's 16-bit cut (400 of 1000:
// -25, which flees personality 0). The flee test at both sides of both thresholds for personalities
// 0, 1, 2, 3, 4 and 11, tactic 1 too; tactic 2 tests nothing; personalities 5-10 never flee.
UTEST(ai, AU_10_morale_flee)
{
    begin();
    au_base();
    SF3_GAME *g = &g_world.game;
    g->enemy.hull = 150;
    g->enemy.hull_max = 1000;
    g_world.enemy_crew.enemy_crew_count = 7;
    g_world.enemy_crew.enemy_crew_alive = 7;
    for (int i = 0; i < 10; i++) {
        g->crew_hp[10 + i] = (int16_t)(i < 3 ? 10 : 0);
    }
    g_party.crew_alive = 3;
    g->enemy_avg_level = 0x80;
    g_party.avg_level = 10;
    g->enemy_crew_attack = 9;
    g->crew_attack = 4;
    g->enemy_crew_ac = 3;
    g->crew_ac = 8;
    ai_run(SEED);
    EXPECT_EQ(N(-79), N(g->enemy_morale));
    EXPECT_EQ(N(0), N(g->enemy_tactic));
    begin();
    au10_set(0, 0, 0, 400);
    g_world.game.enemy.hull_max = 1000;
    ai_run(SEED);
    EXPECT_EQ(N(7), N(g_world.game.enemy_tactic));
    static const struct {
        int32_t pers, tactic, m, p, want;
    } rows[] = {
        {0, 0, -10, 50, 0}, {0, 0, -11, 50, 7},  {0, 0, -10, 49, 7}, {1, 0, -10, 50, 0},
        {1, 0, -11, 50, 7}, {1, 0, -10, 49, 7},  {2, 0, -40, 5, 0},  {2, 0, -41, 5, 7},
        {2, 0, -40, 4, 7},  {3, 0, -10, 45, 0},  {3, 0, -11, 45, 7}, {3, 0, -10, 44, 7},
        {4, 0, -20, 35, 0}, {4, 0, -21, 35, 7},  {4, 0, -20, 34, 7}, {11, 0, 10, 60, 0},
        {11, 0, 9, 60, 7},  {11, 0, 10, 59, 7},  {0, 1, -11, 50, 7}, {0, 2, -128, 0, 2},
        {5, 0, -128, 0, 0}, {6, 0, -128, 0, 0},  {7, 0, -128, 0, 0}, {8, 0, -128, 0, 0},
        {9, 0, -128, 0, 0}, {10, 0, -128, 0, 0},
    };
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        au10_set((uint8_t)rows[r].pers, (uint8_t)rows[r].tactic, (int8_t)rows[r].m,
                 (int16_t)rows[r].p);
        g_world.dgroup.enemy_dist = 5000;
        ai_run(SEED);
        EXPECT_EQ(N(rows[r].m), N(g_world.game.enemy_morale));
        if (g_world.game.enemy_tactic != rows[r].want) {
            fprintf(stderr, "AU-10 row %zu: tactic %d\n", r, g_world.game.enemy_tactic);
        }
        EXPECT_EQ(N(rows[r].want), N(g_world.game.enemy_tactic));
    }
}

// AU-11 (CP_231 F-10): the hail: tactic 2 and 3 at 999, not hailed: hailed, "THEY ARE HAILING US."
// in 07h; at 1000, hailed already, tactics 1 and 4: nothing; story stage 8: no finale.
UTEST(ai, AU_11_hail)
{
    static const struct {
        uint8_t tactic;
        int32_t dist;
        uint8_t hailed, line;
    } rows[6] = {{2, 999, 0, 1}, {3, 999, 0, 1}, {2, 1000, 0, 0},
                 {3, 999, 1, 0}, {1, 999, 0, 0}, {4, 999, 0, 0}};
    static const char *const hail[1] = {"line: THEY ARE HAILING US."};
    static const int hail_c[1] = {0x07};
    for (int r = 0; r < 6; r++) {
        begin();
        au_base();
        g_world.dgroup.story_stage = 8;
        g_world.game.enemy_tactic = rows[r].tactic;
        g_world.dgroup.enemy_dist = rows[r].dist;
        g_world.game.hailed = rows[r].hailed;
        ai_run(SEED);
        EXPECT_EQ(N(rows[r].line != 0 ? 1 : rows[r].hailed), N(g_world.game.hailed));
        EXPECT_TRUE(rows[r].line != 0 ? log_is(hail, hail_c, 1) : log_n == 0);
        EXPECT_EQ(N(8), N(g_world.dgroup.story_stage));
    }
}

// ----------------------------------------------------------- SS: space_sailors_hp_store

// The current game's DEFAULT.CRW against want (n bytes).
static bool crw_is(const uint8_t *want, size_t n)
{
    size_t got_n = 0;
    uint8_t *got = load(cur, "DEFAULT.CRW", &got_n);
    // An empty file may load as NULL: its size 0 is then the evidence.
    bool ok = (got != NULL || n == 0) && got_n == n && (n == 0 || memcmp(got, want, n) == 0);
    if (!ok) {
        fprintf(stderr, "DEFAULT.CRW: %zu bytes, want %zu\n", got_n, n);
    }
    host_free(got);
    return ok;
}

// SS-1 (CP_231 F-14): three records of hp_max 20 + i and hp 15 + i; crew_hp[10-12] 19, 21, -3: hp
// 19 (below 20), 16 kept (21 not below 21), -3; every other byte and the length kept; the World
// unchanged.
UTEST(ai, SS_1_store)
{
    begin();
    ASSERT_TRUE(places("ss1"));
    crw_make(3, 3, 20, 15);
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw, crw_len));
    g_world.game.crew_hp[10] = 19;
    g_world.game.crew_hp[11] = 21;
    g_world.game.crew_hp[12] = -3;
    static World before;
    memcpy(&before, &g_world, sizeof before);
    space_sailors_hp_store(&g_world);
    put16(&crw[2 + 0x08], 19);
    put16(&crw[2 + 2 * REC + 0x08], -3);
    EXPECT_TRUE(crw_is(crw, crw_len));
    EXPECT_EQ(0, memcmp(&before, &g_world, sizeof before));
    EXPECT_EQ(N(0), N(log_n));
}

// SS-2 (CP_231 F-14): counts 0 and -1 and an empty file: nothing written, the bytes kept.
UTEST(ai, SS_2_nothing)
{
    for (int r = 0; r < 3; r++) {
        begin();
        ASSERT_TRUE(places("ss2"));
        crw_make(r == 0 ? 0 : -1, 2, 20, 15);
        size_t n = r == 2 ? 0 : crw_len;
        ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw, n));
        g_world.game.crew_hp[10] = 1;
        space_sailors_hp_store(&g_world);
        EXPECT_TRUE(crw_is(crw, n));
    }
}

// SS-3 (CP_231 F-14): count 3 with two records: record 2 is record 1's bytes as stored, its hp
// crew_hp[12] (below record 1's hp_max 21); the file 2 + 3 x 20Ch.
UTEST(ai, SS_3_short)
{
    begin();
    ASSERT_TRUE(places("ss3"));
    crw_make(3, 2, 20, 15);
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw, crw_len));
    g_world.game.crew_hp[10] = 30;
    g_world.game.crew_hp[11] = 30;
    g_world.game.crew_hp[12] = 4;
    space_sailors_hp_store(&g_world);
    memcpy(&crw[2 + 2 * REC], &crw[2 + REC], REC);
    put16(&crw[2 + 2 * REC + 0x08], 4);
    EXPECT_TRUE(crw_is(crw, 2 + 3 * REC));
}

// SS-4 (CP_231 F-14): count 110, crew_hp[119] 1: record 109's hp 1, record 108's kept.
UTEST(ai, SS_4_last)
{
    begin();
    ASSERT_TRUE(places("ss4"));
    crw_make(110, 110, 50, 40);
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw, crw_len));
    for (int i = 10; i < 120; i++) {
        g_world.game.crew_hp[i] = 500;
    }
    g_world.game.crew_hp[119] = 1;
    space_sailors_hp_store(&g_world);
    put16(&crw[2 + 109 * REC + 0x08], 1);
    EXPECT_TRUE(crw_is(crw, crw_len));
}

// ------------------------------------------------------------------------- FN: the finale

static uint8_t save_block[SAVE_BYTES];

// The finale's engine (space.dialogs' run_engine): the places, the sandbox the installation,
// lib_init(3), the identity fonts, the target, g_save_buffer; the sandbox's current-game files.
static bool fn_engine(const char *leaf)
{
    begin();
    if (!places(leaf) || !content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    fonts_identity();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    g_save_buffer = save_block;
    static const char *const names[12] = {
        "DEFAULT.CRW", "DEFAULT.PTY", "DEFAULT.PIM", "DEFAULT.CRG", "CREW.PIM",   "PORT10.ROL",
        "PORT20.ROL",  "PORT21.ROL",  "PORT30.ROL",  "PORT60.ROL",  "PORT70.ROL", "CAPLOG.LOG"};
    for (int i = 0; i < 12; i++) {
        size_t n = 0;
        uint8_t *b = load(game_dir(), names[i], &n);
        bool ok = b != NULL && put(cur, names[i], b, n);
        host_free(b);
        if (!ok) {
            return false;
        }
    }
    return true;
}

// The hail at story stage stage (tactic 2 at 999) on the quiet fight; crew_hp[10-12] 5, 6, 7.
static void fn_set(int16_t stage)
{
    au_base();
    g_world.dgroup.story_stage = stage;
    g_world.game.enemy_tactic = 2;
    g_world.dgroup.enemy_dist = 999;
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.enemy_present = 1;
    g_world.dgroup.ship_obj.speed = 9;
    g_world.game.crew_hp[10] = 5;
    g_world.game.crew_hp[11] = 6;
    g_world.game.crew_hp[12] = 7;
}

static void fn_ai(void) { combat_ai_update(); }

// fn in a landing (test_service.c's run_landed): true when it ended there with *code.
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

// [DR-1.0.1 #345] game_over's request (CP_345 D-4): landed with MODULE_SJ, exit 0, no fatal.
static bool game_over_requested(void)
{
    int code = -1;
    if (!run_landed(fn_ai, &code) || code != 0) {
        fprintf(stderr, "not landed (code %d)\n", code);
        return false;
    }
    return proc_next()->module == MODULE_SJ && proc_last_fatal() == NULL;
}

// Record i's hp in the current game's DEFAULT.CRW.
static int16_t crw_hp(int i)
{
    size_t n = 0;
    uint8_t *b = load(cur, "DEFAULT.CRW", &n);
    int16_t hp = b != NULL && n >= 2 + (size_t)(i + 1) * REC ? get16(b + 2 + i * REC + 8) : -999;
    host_free(b);
    return hp;
}

// FN-1 (sandbox; CP_231 F-11; GD:PD-53, AC-32, RL-19, PD-13): story stage 9's hail: the line, then
// the finale: [DR-1.0.1 #345] game_over's request to SJ (CP_345 D-4); stage 10; combat_state and
// enemy_present 1; our ship stopped out of orbit; DEFAULT.CRW's records 0-2 hp 5, 6, 7 (the
// sandbox's 12, 13, 13 lowered); TORIL_FN_save.sav saved; DEFAULT.NAM "toril_fn" and 52 zeros;
// g_sprintf_buf "finale.bda" ([DR-1.0.1 #345] bda_play's, over the save's "toril_fn"). Then the
// records scribbled and load_game("toril_fn.gsf"): 0, combat_state and enemy_present 0 as saved,
// the records the stored ones again. [DR-1.0.1 #345] Before the load the identity fonts and
// fn_engine's target again: game_over loaded the sandbox's fonts and freed its own buffer, so no
// buffer is current.
UTEST(ai, FN_1_finale)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: FN-1 needs SJ_decomp's sandbox");
    }
    ASSERT_TRUE(fn_engine("fn1"));
    ASSERT_EQ(N(12), N(crw_hp(0)));
    fn_set(9);
    log_n = 0;
    EXPECT_TRUE(game_over_requested()); // [DR-1.0.1 #345]
    WorldDgroup *d = &g_world.dgroup;
    EXPECT_EQ(N(10), N(d->story_stage));
    EXPECT_EQ(N(1), N(d->combat_state));
    EXPECT_EQ(N(1), N(d->enemy_present));
    EXPECT_EQ(N(0), N(d->ship_obj.speed));
    EXPECT_EQ(N(5), N(crw_hp(0)));
    EXPECT_EQ(N(6), N(crw_hp(1)));
    EXPECT_EQ(N(7), N(crw_hp(2)));
    EXPECT_EQ(N(10), N(crw_hp(3)));
    size_t n = 0;
    uint8_t *sv = load(sav, "TORIL_FN_save.sav", &n);
    EXPECT_TRUE(sv != NULL && n > 0);
    host_free(sv);
    uint8_t *nam = load(sav, "DEFAULT.NAM", &n);
    ASSERT_TRUE(nam != NULL);
    uint8_t want[PERSIST_NAM_SIZE] = {0};
    memcpy(want, "toril_fn", 8);
    EXPECT_EQ(N(PERSIST_NAM_SIZE), N(n));
    EXPECT_EQ(0, memcmp(want, nam, PERSIST_NAM_SIZE));
    host_free(nam);
    // [DR-1.0.1 #345] game_over(5)'s bda_play wrote its file's name over the save's "toril_fn"
    // (anim.c's "%s.bda"), which DEFAULT.NAM shows above (CP_345 D-4).
    EXPECT_STREQ("finale.bda", g_sprintf_buf);
    EXPECT_TRUE(log_n >= 1 && strcmp(log_names[0], "line: THEY ARE HAILING US.") == 0);
    // [DR-1.0.1 #345] The identity fonts and a target again (CP_345 D-4).
    fonts_identity();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    ASSERT_TRUE(tgt != NULL);
    drawbuf_select(tgt);
    uint8_t *crw_b = load(cur, "DEFAULT.CRW", &n);
    ASSERT_TRUE(crw_b != NULL && n > 2 + 3 * REC);
    for (int i = 0; i < 3; i++) {
        put16(crw_b + 2 + i * REC + 8, 99);
    }
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw_b, n));
    host_free(crw_b);
    char name[PERSIST_NAME_SIZE] = "toril_fn.gsf";
    EXPECT_EQ(N(0), N(load_game(name)));
    EXPECT_EQ(N(0), N(d->combat_state));
    EXPECT_EQ(N(0), N(d->enemy_present));
    EXPECT_EQ(N(5), N(crw_hp(0)));
    EXPECT_EQ(N(6), N(crw_hp(1)));
    EXPECT_EQ(N(7), N(crw_hp(2)));
}

// FN-2 (sandbox; CP_231 F-11; GD:PD-25, TA-1.0.1.8 AD-14): the save fails (persist's first call):
// the box "SAVE FAILED." answered; DEFAULT.NAM (preset) unchanged, no TORIL_FN_save.sav; the store
// done; the flags 1; game_over ([DR-1.0.1 #345] its request).
UTEST(ai, FN_2_save_failed)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: FN-2 needs SJ_decomp's sandbox");
    }
    ASSERT_TRUE(fn_engine("fn2"));
    uint8_t preset[PERSIST_NAM_SIZE];
    memset(preset, 0xA5, sizeof preset);
    memcpy(preset, "C:\\SPELLJAM\\S1", 15);
    ASSERT_TRUE(put(sav, "DEFAULT.NAM", preset, sizeof preset));
    fn_set(9);
    persist_test_fail_at(1, 1);
    box_armed = true;
    log_n = 0;
    EXPECT_TRUE(game_over_requested()); // [DR-1.0.1 #345]
    EXPECT_TRUE(box_answered);
    EXPECT_TRUE(box_failed_seen);
    bool boxed = false;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        boxed = boxed || strcmp(log_names[i], "box: SAVE FAILED.") == 0;
    }
    EXPECT_TRUE(boxed);
    size_t n = 0;
    uint8_t *nam = load(sav, "DEFAULT.NAM", &n);
    EXPECT_TRUE(nam != NULL && n == sizeof preset && memcmp(nam, preset, n) == 0);
    host_free(nam);
    uint8_t *sv = load(sav, "TORIL_FN_save.sav", &n);
    EXPECT_TRUE(sv == NULL);
    host_free(sv);
    EXPECT_EQ(N(5), N(crw_hp(0)));
    EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
    EXPECT_EQ(N(1), N(g_world.dgroup.enemy_present));
    EXPECT_EQ(N(10), N(g_world.dgroup.story_stage));
}

// FN-3 (CP_231 F-10): the hail at stages 8 and 10: the line, no store (DEFAULT.CRW unchanged), no
// save, the stage kept.
UTEST(ai, FN_3_no_finale)
{
    static const int16_t stages[2] = {8, 10};
    for (int r = 0; r < 2; r++) {
        begin();
        ASSERT_TRUE(places("fn3"));
        crw_make(3, 3, 20, 15);
        ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw, crw_len));
        fn_set(stages[r]);
        ai_run(SEED);
        EXPECT_TRUE(crw_is(crw, crw_len));
        size_t n = 0;
        uint8_t *sv = load(sav, "TORIL_FN_save.sav", &n);
        EXPECT_TRUE(sv == NULL);
        host_free(sv);
        EXPECT_EQ(N(stages[r]), N(g_world.dgroup.story_stage));
        static const char *const hail[1] = {"line: THEY ARE HAILING US."};
        static const int hail_c[1] = {0x07};
        EXPECT_TRUE(log_is(hail, hail_c, 1));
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

// TRC-3 (REQ-1.0.1 NFR-2; GD:Q-15, RL-8; CP_231 R-5): AU-2's row with a recount (six officers and
// ten sailors alive against 9, which the intent compares first): functions.tsv combat_ai_update
// before enemy_fire_weapons before ship_speed_update, neither port-only name; rand.tsv the four
// draws named combat_ai_update_decide twice, enemy_fire_weapons, then combat_ai_update, with their
// values.
UTEST(ai, TRC_3_functions)
{
    static const Roll want[4] = {{1, 100, 0, 69}, {2, 20, 0, 8}, {3, 20, 13, 13}, {4, 100, 0, 79}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    au2_set();
    for (int i = 0; i < 6; i++) {
        g_party.crew_positions[i] = (uint8_t)(i + 1);
        g_world.game.crew_hp[i] = 10;
    }
    g_party.crew_alive = 9;
    char wanted[512];
    size_t len = (size_t)snprintf(wanted, sizeof wanted, "run\tkind\tfunction\tvalue\n");
    static const char *const names[4] = {"combat_ai_update_decide", "combat_ai_update_decide",
                                         "enemy_fire_weapons", "combat_ai_update"};
    for (int i = 1; i <= 4; i++) {
        len += (size_t)snprintf(wanted + len, sizeof wanted - len, "0\tdraw\t%s\t%ld\n",
                                names[i - 1], (long)draw_at(seed, i));
    }
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/trc3", SCRATCH);
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_remove_tree(root) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    g_rand.seed = seed;
    combat_ai_update();
    ASSERT_TRUE(trace_finish());
    EXPECT_EQ(N(16), N(g_party.crew_alive));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    long calls = 0;
    long r_ai = 0;
    long r_fire = 0;
    long r_speed = 0;
    EXPECT_TRUE(trace_row(text, "combat_ai_update", &calls, &r_ai));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "enemy_fire_weapons", &calls, &r_fire));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "ship_speed_update", &calls, &r_speed));
    EXPECT_LT(N(r_ai), N(r_fire));
    EXPECT_LT(N(r_fire), N(r_speed));
    EXPECT_FALSE(trace_row(text, "combat_ai_update_decide", &calls, &r_ai));
    EXPECT_FALSE(trace_row(text, "space_sailors_hp_store", &calls, &r_ai));
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    bool same = size == len && memcmp(text, wanted, len) == 0;
    if (!same) {
        fprintf(stderr, "--- got\n%.*s--- expected\n%s---\n", (int)size, text, wanted);
    }
    EXPECT_TRUE(same);
    host_free(text);
}

#endif

#else

// ----------------------------------------------------- suite ai_exit: one process for each case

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

// The decision in range (tactic 0 at 1000) on the quiet fight.
static void exit_in_range(void)
{
    begin();
    au_base();
    g_world.dgroup.enemy_dist = 1000;
}

// X-1 (TA-1.0.1.8 AD-17 (c); CP_231 F-3): enemy_weapon_count 11 in range.
UTEST(ai_exit, X_1_count_11)
{
    (void)utest_result;
    exit_in_range();
    g_world.game.enemy_weapon_count = 11;
    mark("X-1");
    combat_ai_update();
    fatal_returned();
}

// X-2 (AD-17 (b); CP_231 F-4): personality 2 within R with no enemy crew alive at the ratio.
UTEST(ai_exit, X_2_enemy_alive_0)
{
    (void)utest_result;
    exit_in_range();
    g_world.game.enemy_type = 2;
    g_world.game.enemy_weapon_count = 1;
    g_world.game.enemy_weapons[1].range[0] = 2000;
    g_world.enemy_crew.enemy_crew_alive = 0;
    mark("X-2");
    combat_ai_update();
    fatal_returned();
}

// X-3 (AD-17 (b); CP_231 F-5): in range, no ram, the maneuvers equal, our crew 0 at the ratio.
UTEST(ai_exit, X_3_crew_alive_0)
{
    (void)utest_result;
    exit_in_range();
    g_party.crew_alive = 0;
    mark("X-3");
    combat_ai_update();
    fatal_returned();
}

// X-4 (AD-17 (b); CP_231 F-10): the enemy's hull_max 0 at the percentage.
UTEST(ai_exit, X_4_hull_max_0)
{
    (void)utest_result;
    begin();
    au_base();
    g_world.game.enemy.hull_max = 0;
    mark("X-4");
    combat_ai_update();
    fatal_returned();
}

// X-5 (GD:PD-69; CP_231 F-9): an enemy crew count of 145.
UTEST(ai_exit, X_5_enemy_count_145)
{
    (void)utest_result;
    begin();
    au_base();
    g_world.enemy_crew.enemy_crew_count = 145;
    mark("X-5");
    combat_ai_update();
    fatal_returned();
}

// X-6 (AD-17 (c); CP_231 F-7): the recount reaching position id 11.
UTEST(ai_exit, X_6_position_11)
{
    (void)utest_result;
    begin();
    au_base();
    g_party.crew_alive = 99;
    g_party.crew_positions[0] = 11;
    mark("X-6");
    combat_ai_update();
    fatal_returned();
}

// X-7 (AD-17 (c); CP_231 F-7): the empty position 1's name (word 1: alive) promoted with no NUL in
// the stray bytes to destination_name's end.
UTEST(ai_exit, X_7_stray_no_nul)
{
    (void)utest_result;
    begin();
    au_base();
    g_party.crew_alive = 99;
    g_party.crew_positions[0] = 1;
    g_party.crew_positions[1] = 0;
    g_world.game.crew_hp[0] = 0;
    g_world.dgroup.jam_streaks[1].x = 0x100;
    WorldDgroup *d = &g_world.dgroup;
    SPACE_POS full = {0x41414141, 0x41414141, 0x41414141, 0x41414141, 0x41414141, 0x41414141};
    d->route[0] = full;
    d->route[1] = full;
    memset(d->destination_name, 'Z', sizeof d->destination_name);
    mark("X-7");
    combat_ai_update();
    fatal_returned();
}

// X-8 (GD:PD-68; CP_231 F-14): a count of 111 reaches slot 120.
UTEST(ai_exit, X_8_store_111)
{
    (void)utest_result;
    begin();
    if (!places("x8")) {
        exit(97);
    }
    crw_make(111, 111, 20, 15);
    if (!put(cur, "DEFAULT.CRW", crw, crw_len)) {
        exit(97);
    }
    mark("X-8");
    space_sailors_hp_store(&g_world);
    fatal_returned();
}

// X-9 (CP_231 F-14): no DEFAULT.CRW: error_exit(816h).
UTEST(ai_exit, X_9_no_crw)
{
    (void)utest_result;
    begin();
    if (!places("x9")) {
        exit(97);
    }
    mark("X-9");
    space_sailors_hp_store(&g_world);
    fatal_returned();
}

// X-10 (AD-17 (c); CP_231 F-3): weapon_count 11 in range.
UTEST(ai_exit, X_10_weapon_count_11)
{
    (void)utest_result;
    exit_in_range();
    g_world.game.weapon_count = 11;
    mark("X-10");
    combat_ai_update();
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr,
                "test_space_ai: run with SDL_VIDEO_DRIVER=dummy, so that no real message box "
                "opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
