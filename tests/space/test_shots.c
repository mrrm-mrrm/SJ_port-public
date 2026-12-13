// [DR-1.0.1 #164] [DR-1.0.1 #229] space.shots (TA-1.0.1.6 §4.6, §8, §10, AD-8; GD-1.0.1 RL-1, §13;
// coding plan CP_164 §4): game/space's shot_impacts_update (SJ_decomp src/sf3/CODE_0FC6.c and SF3's
// disassembly, linear 23E6E-24797; docs/game/sf3-combat.md "Shot impacts", "Quirks").
//
// [DR-1.0.1 #229] With space_pos_within ported (TA-1.0.1.8 §4.4, §6 C6, §8, §13; GD-1.0.1 PD-69,
// AC-32; coding plan CP_229 §4 S7, F-7) the test reaches what a touch does: the hits by our slot's
// and the enemy's slot's mode, the flash, the lines, the draws, and TA-1.0.1.6 AD-8 (h)'s five
// faults (G-1 to G-5), each now shown on both sides (the exits build). CP_164's rows SH-1 to SH-3
// become TS-1 to TS-3: what reaches the touch is now seen by its effects, not by the stub's calls.
//
// Every case starts from begin: the program image of the modules shot_impacts_update reaches, the
// identity font and a 320 x 200 target current (textwin_print) ([maintenance #389] no hook), an
// event observer logging each EV_TEXT_LINE as "line: <text>" with its colour and
// counting every domain event, then g_world every byte 5Ah but the 45 speeds 0; both ships width
// 40 and length 80 (radius 60), the enemy at in-cell (0, 0) and our ship at (20000, 0) (every
// other record at x 5A5A5A5Ah, far from both); g_prefs difficulty 0 and sound 1; g_rand's seed
// SEED. A row sets its records, then row_start copies g_world and g_party as what it expects; after
// the run the row writes its expected changes into them and the whole World and PARTY are
// compared, so every field it does not name is asserted unchanged; the lines are compared in order
// and the draws counted (the stream after exactly that many draws). Each damage die is 1d1 plus a
// bonus, so its value is known and it is one draw; the rolls' values come from the test's own
// Borland generator (draw_at), and a row's seed is searched for by its rolls (a row whose seed is
// not found fails). Nothing expected is computed by src/.
//
// Built a second time with SPACE_SHOTS_EXITS as test_space_shots_exits, whose shots_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it.
//
// [DR-1.0.1 #375] SH-1-SH-4 (TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14; coding plan CP_375
// §4): the call hook's record, set by begin, holds every call Mel reports. shot_impacts_update
// plays sound 5 once for our shots' hits on a ship (none at the citadel) and once for the enemy's
// hits on us (none for a deflected shot), with the effects on and only then (HI-6, HI-8-HI-11,
// SH_2_SH_4_sounds).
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
#include "engine/draw/draw.h"
#include "engine/events/events.h"
#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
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

enum {
    W = 320,
    H = 200,
    SEED = 0x0BADF00D,
    SHOTS = 10,
    SMALL_ARMS = 25,
    LOG_MAX = 16,
    LOG_NAME = 80,
    SHIP_X = 20000,
    RADIUS = 60
};

// SH-1's neighbours: the record right past each loop's last is another array's (WorldDgroup's
// order, save.py's DGROUP_IMAGE): our shots' is effects[0], the small arms' enemy_small_arms[0],
// the enemy shots' unknown_875e.
_Static_assert(offsetof(WorldDgroup, effects) ==
                   offsetof(WorldDgroup, shots) + sizeof(SPACE_OBJECT) * SHOTS,
               "effects right after shots");
_Static_assert(offsetof(WorldDgroup, enemy_small_arms) ==
                   offsetof(WorldDgroup, small_arms) + sizeof(SMALL_ARMS_SHOT) * SMALL_ARMS,
               "enemy_small_arms right after small_arms");
_Static_assert(offsetof(WorldDgroup, unknown_875e) ==
                   offsetof(WorldDgroup, enemy_shots) + sizeof(SPACE_OBJECT) * SHOTS,
               "unknown_875e right after enemy_shots");

// ------------------------------------------------------------------------- the log, the start

static char log_names[LOG_MAX][LOG_NAME];
static int log_colors[LOG_MAX];
static size_t log_n;
#ifndef SPACE_SHOTS_EXITS
static size_t events_n; // the exits build reads no count
#endif

static void log_add(const char *text, int color)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
        log_colors[log_n] = color;
    }
    log_n++;
}

// The observer: every domain event counted; each printed line logged with its colour.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
#ifndef SPACE_SHOTS_EXITS
    events_n++;
#endif
    if (ev->kind != EV_TEXT_LINE || ev->text == NULL) {
        return;
    }
    char line[LOG_NAME];
    snprintf(line, sizeof line, "line: %s", ev->text);
    log_add(line, g_gfx_color & 0xFF);
}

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

#ifndef SPACE_SHOTS_EXITS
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

// The program image, the font and target, the observer set, then the base above. [maintenance #389]
static void begin(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    tick_reset();
    draw_reset();
    mem_reset();
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    if (f_one == NULL) {
        f_one = font_make(6, 4);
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
#ifndef SPACE_SHOTS_EXITS
    events_n = 0;
#endif
    memset(&g_world, 0x5A, sizeof g_world);
    WorldDgroup *d = &g_world.dgroup;
    for (int i = 0; i < SHOTS; i++) {
        d->shots[i].speed = 0;
        d->enemy_shots[i].speed = 0;
    }
    for (int i = 0; i < SMALL_ARMS; i++) {
        d->small_arms[i].speed = 0;
    }
    SF3_GAME *g = &g_world.game;
    g->enemy.width = 40;
    g->enemy.length = 80;
    g->ship.width = 40;
    g->ship.length = 80;
    d->enemy_obj.pos.x = 0;
    d->enemy_obj.pos.y = 0;
    d->ship_obj.pos.x = SHIP_X;
    d->ship_obj.pos.y = 0;
    g_prefs.difficulty = 0;
    g_prefs.sound = 1;
    g_rand.seed = SEED;
    rec_start(); // [DR-1.0.1 #375] the record cleared and the hook set
}

// Borland's generator, the test's own: the seed after n draws, the i-th draw (1-based), its roll
// of k (r x k / 8000h).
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

// The first seed from 1 whose roll at draw i1 of k1 is in [lo1, hi1] and at i2 of k2 in [lo2,
// hi2] (i2 0: no second condition); 0 when none below the bound.
static uint32_t seed_for(int i1, int32_t k1, int32_t lo1, int32_t hi1, int i2, int32_t k2,
                         int32_t lo2, int32_t hi2)
{
    for (uint32_t s = 1; s < 20000000u; s++) {
        int32_t a = roll_at(s, i1, k1);
        if (a < lo1 || a > hi1) {
            continue;
        }
        if (i2 != 0) {
            int32_t b = roll_at(s, i2, k2);
            if (b < lo2 || b > hi2) {
                continue;
            }
        }
        return s;
    }
    return 0;
}

// Our shot i flying at the enemy's in-cell position + (dx, 0), fired by weapon w.
static SPACE_OBJECT *ours_at(int i, int32_t dx, int16_t w)
{
    SPACE_OBJECT *o = &g_world.dgroup.shots[i];
    o->pos.x = dx;
    o->pos.y = 0;
    o->speed = 16;
    o->unknown_24 = w;
    return o;
}

// The enemy's shot i flying at our ship's position + (dx, 0), fired by its weapon w, not deflected.
static SPACE_OBJECT *theirs_at(int i, int32_t dx, int16_t w)
{
    SPACE_OBJECT *o = &g_world.dgroup.enemy_shots[i];
    o->pos.x = SHIP_X + dx;
    o->pos.y = 0;
    o->speed = 16;
    o->unknown_24 = w;
    o->active = 0;
    return o;
}

// A weapon whose damage die is 1d1 + bonus (value bonus + 1, one draw), not a netting weapon.
static void dice_set(DICE *dice, uint8_t bonus)
{
    dice->sides = 1;
    dice->count = 1;
    dice->bonus = bonus;
}

static void weapon_set(ITEM *it, uint8_t bonus_sm, uint8_t bonus_l)
{
    dice_set(&it->damage_sm, bonus_sm);
    dice_set(&it->damage_l, bonus_l);
    it->use = 0;
}

#ifndef SPACE_SHOTS_EXITS

// The run: the logs cleared, then shot_impacts_update.
static void run(void)
{
    log_n = 0;
    events_n = 0;
    shot_impacts_update();
}

// Our small arm i flying at the enemy + (dx, 0).
static SMALL_ARMS_SHOT *arms_at(int i, int32_t dx)
{
    SMALL_ARMS_SHOT *a = &g_world.dgroup.small_arms[i];
    a->pos.x = dx;
    a->pos.y = 0;
    a->speed = 12;
    return a;
}

// ------------------------------------------------------------------------- the expectations

static World want_w;
static PARTY want_p;

// What the row expects starts as the globals now.
static void row_start(void)
{
    memcpy(&want_w, &g_world, sizeof want_w);
    memcpy(&want_p, &g_party, sizeof want_p);
}

static bool bytes_same(const void *got, const void *exp, size_t n, const char *what)
{
    const unsigned char *a = (const unsigned char *)got;
    const unsigned char *b = (const unsigned char *)exp;
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "%s differs at +%04zX: %02X, want %02X\n", what, i, a[i], b[i]);
            return false;
        }
    }
    return true;
}

// The row's end: the World and PARTY as want_w and want_p, the stream after draws draws, the log
// exactly the n lines of lines with colours colors (no stub), and no other event.
static void row_end(int *utest_result, int draws, const char *const *lines, const int *colors,
                    size_t n)
{
    EXPECT_TRUE(bytes_same(&g_world, &want_w, sizeof want_w, "g_world"));
    EXPECT_TRUE(bytes_same(&g_party, &want_p, sizeof want_p, "g_party"));
    EXPECT_EQ(N(seed_after(SEED, draws)), N(g_rand.seed));
    ASSERT_EQ(N(n), N(log_n));
    for (size_t i = 0; i < n && i < LOG_MAX; i++) {
        EXPECT_STREQ(lines[i], log_names[i]);
        EXPECT_EQ(N(colors[i]), N(log_colors[i]));
    }
    EXPECT_EQ(N(n), N(events_n));
}

#define END_QUIET(draws) row_end(utest_result, (draws), NULL, NULL, 0)

static const char *const citadel_line[1] = {"line: WEAPONS HAVE NO AFFECT ON THE CITADEL!"};
static const int citadel_color[1] = {0x0E};

// The flash our hit draws into effects[n] from the stream at draw first (mirror, then the alt
// within 750, x and y): want_w's effects[n] a copy of the enemy with size 2000, kind 4, frame 0,
// active 1 and the rolls; returns the draws it took.
static int want_flash(int n, uint32_t seed, int first, bool near)
{
    SPACE_OBJECT *fx = &want_w.dgroup.effects[n];
    memcpy(fx, &want_w.dgroup.enemy_obj, sizeof *fx);
    fx->size = 2000;
    fx->kind = 4;
    fx->frame = 0;
    fx->active = 1;
    int i = first;
    fx->unknown_24 = (int16_t)roll_at(seed, i++, 2);
    if (near) {
        fx->alt = (int16_t)(fx->alt + roll_at(seed, i++, 10) - 5);
    }
    fx->pos.x = fx->pos.x + (int16_t)roll_at(seed, i++, RADIUS) - RADIUS / 2;
    fx->pos.y = fx->pos.y + (int16_t)roll_at(seed, i++, RADIUS) - RADIUS / 2;
    return i - first;
}

// ------------------------------------------------------------------------- TS: the touch

// TS-1 (SH-1): nothing flying, each loop's neighbour past its end flying at that loop's target
// (effects[0] and enemy_small_arms[0] at the enemy, unknown_875e's record at our ship with its
// 5Ah speed): nothing changed, no draw, no event (a loop past its end would touch).
UTEST(shots, TS_1_none)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->effects[0].pos.x = 0;
    d->effects[0].pos.y = 0;
    d->effects[0].speed = 16;
    d->effects[0].unknown_24 = 0;
    d->enemy_small_arms[0].pos.x = 0;
    d->enemy_small_arms[0].pos.y = 0;
    d->enemy_small_arms[0].speed = 12;
    SPACE_OBJECT neighbour;
    memcpy(&neighbour, d->unknown_875e, sizeof neighbour);
    neighbour.pos.x = SHIP_X;
    neighbour.pos.y = 0;
    memcpy(d->unknown_875e, &neighbour, sizeof neighbour);
    row_start();
    run();
    END_QUIET(0);
}

// TS-2 (SH-2): each side's first and last flying just outside its target (dx 62, the radius + 2):
// nothing changed.
UTEST(shots, TS_2_away)
{
    begin();
    ours_at(0, 62, 0);
    ours_at(9, -62, 0);
    arms_at(0, 62);
    arms_at(24, -62);
    theirs_at(0, 62, 0);
    theirs_at(9, -62, 0);
    row_start();
    run();
    END_QUIET(0);
}

// TS-3 (SH-3): at its target with speeds -1, 1, 7FFFh, 8000h: our shot 5 against the citadel
// (kind 6) stopped with the citadel's line in 0Eh once; small arm 12 stopped; the enemy's shot 5
// deflected (active 1) stopped, enemy_tactic_time the frame count, hailed 0. Speed 0: nothing.
UTEST(shots, TS_3_speeds)
{
    static const int16_t speeds[5] = {-1, 1, 0x7FFF, (int16_t)-0x8000, 0};
    for (size_t s = 0; s < COUNT(speeds); s++) {
        begin();
        WorldDgroup *d = &g_world.dgroup;
        d->enemy_obj.kind = 6;
        ours_at(5, 0, 0)->speed = speeds[s];
        arms_at(12, 0)->speed = speeds[s];
        SPACE_OBJECT *t = theirs_at(5, 0, 0);
        t->speed = speeds[s];
        t->active = 1;
        g_world.dgroup.frame_count = 0x01020304;
        row_start();
        run();
        if (speeds[s] == 0) {
            END_QUIET(0);
            continue;
        }
        want_w.dgroup.shots[5].speed = 0;
        want_w.dgroup.small_arms[12].speed = 0;
        want_w.dgroup.enemy_shots[5].speed = 0;
        want_w.game.enemy_tactic_time = 0x01020304;
        want_w.game.hailed = 0;
        row_end(utest_result, 0, citadel_line, citadel_color, 1);
    }
}

// TS-4: the radius r1 = (width + length) / 2: 59 at difficulty 0 becomes 60 (dx 61 touches the
// citadel, 62 not), at difficulty 1 stays 59 (dx 60, 61); 60 stays 60; a negative one at
// difficulty 0 becomes 60. Our ship's r3 60 for the enemy's deflected shot: dx 61 stops it, 62 not.
UTEST(shots, TS_4_radius)
{
    static const struct {
        int16_t width, length, difficulty;
        int32_t in, out;
    } rows[4] = {
        {40, 78, 0, 61, 62}, {40, 78, 1, 60, 61}, {40, 80, 0, 61, 62}, {-200, 0, 0, 61, 62}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        for (int k = 0; k < 2; k++) {
            begin();
            g_world.game.enemy.width = rows[r].width;
            g_world.game.enemy.length = rows[r].length;
            g_prefs.difficulty = rows[r].difficulty;
            g_world.dgroup.enemy_obj.kind = 6;
            ours_at(3, k == 0 ? rows[r].in : -rows[r].out, 0);
            row_start();
            run();
            if (k == 0) {
                want_w.dgroup.shots[3].speed = 0;
                row_end(utest_result, 0, citadel_line, citadel_color, 1);
            } else {
                END_QUIET(0);
            }
        }
    }
    for (int k = 0; k < 2; k++) {
        begin();
        SPACE_OBJECT *t = theirs_at(4, k == 0 ? -61 : 62, 0);
        t->active = 1;
        row_start();
        run();
        if (k == 0) {
            want_w.dgroup.enemy_shots[4].speed = 0;
            want_w.game.enemy_tactic_time = (int32_t)0x5A5A5A5A;
            want_w.game.hailed = 0;
        }
        END_QUIET(0);
    }
}

// ------------------------------------------------------------------------- HI: our hits

// Our hit's base: our shot 2 at the enemy fired by weapon w (1d1 + bonus: d bonus + 1), our slot
// w's mode, effect_next n.
static void our_hit(int16_t w, uint8_t bonus, uint8_t mode, int16_t n)
{
    ours_at(2, 0, w);
    weapon_set(&g_world.game.weapons[w], bonus, 0);
    g_world.game.ship.slots[w].mode = mode;
    g_world.dgroup.effect_next = n;
}

// The enemy hull hit by d on want_w.
static void want_enemy_hull(int16_t d)
{
    SF3_GAME *g = &want_w.game;
    g->enemy.hull = (int16_t)(g->enemy.hull - d);
    g->hits_dealt[0] = (uint8_t)(g->hits_dealt[0] + 1);
    g->damage_dealt[0] = (int16_t)(g->damage_dealt[0] + d);
}

// HI-1: our shot on a ship, mode 0, effect_next 9, enemy_dist 749 / 750: the flash in effects[9]
// (the alt rolled within 750: 4 draws, else 3), effect_next 0, the shot stopped, the hull - 5, the
// damage die the last draw.
UTEST(shots, HI_1_flash)
{
    static const int32_t dists[2] = {749, 750};
    for (size_t r = 0; r < COUNT(dists); r++) {
        begin();
        our_hit(4, 4, 0, 9);
        g_world.dgroup.enemy_dist = dists[r];
        row_start();
        run();
        int n = want_flash(9, SEED, 1, r == 0);
        want_w.dgroup.effect_next = 0;
        want_w.dgroup.shots[2].speed = 0;
        want_enemy_hull(5);
        END_QUIET(n + 1);
    }
}

// HI-2: the netting: a netting weapon (use 20h) with d 3 against options 08h kept; d 4 cleared
// with "ENEMY NETTING DESTROYED!" in 7; d 4 against options 0 nothing more.
UTEST(shots, HI_2_netting)
{
    static const struct {
        uint8_t bonus, options;
        bool cut;
    } rows[3] = {{2, 0x08, false}, {3, 0x08, true}, {3, 0, false}};
    static const char *const line[1] = {"line: ENEMY NETTING DESTROYED!"};
    static const int color[1] = {7};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        our_hit(1, rows[r].bonus, 0, 0);
        g_world.game.weapons[1].use = 0x20;
        g_world.game.enemy.options = rows[r].options;
        row_start();
        run();
        int n = want_flash(0, SEED, 1, false);
        want_w.dgroup.effect_next = 1;
        want_w.dgroup.shots[2].speed = 0;
        want_enemy_hull((int16_t)(rows[r].bonus + 1));
        if (rows[r].cut) {
            want_w.game.enemy.options = 0;
            row_end(utest_result, n + 1, line, color, 1);
        } else {
            END_QUIET(n + 1);
        }
    }
}

// HI-3: mode 1 with enemy_crew_count 100: a d20 of 14 (draw 5) hits the crew: d2 = 1d1 + 6 off
// enemy_crew_hp[k], k the 7th draw's roll of 100, hits_dealt[1] and damage_dealt[1]; the shot
// deflected (active 1) still hits (GD §13); a d20 of 15 hits the hull.
UTEST(shots, HI_3_crew)
{
    for (int k = 0; k < 2; k++) {
        uint32_t seed = seed_for(5, 20, 14 + k, 14 + k, 0, 0, 0, 0);
        ASSERT_NE(N(0), N(seed));
        begin();
        g_rand.seed = seed;
        our_hit(6, 2, 1, 3);
        g_world.dgroup.shots[2].active = 1;
        g_world.game.weapons[6].damage_l.bonus = 6;
        g_world.enemy_crew.enemy_crew_count = 100;
        row_start();
        run();
        want_flash(3, seed, 1, false);
        want_w.dgroup.effect_next = 4;
        want_w.dgroup.shots[2].speed = 0;
        int draws = 5;
        if (k == 0) {
            int32_t at = roll_at(seed, 7, 100);
            want_w.enemy_crew_hp[at] = (int16_t)(want_w.enemy_crew_hp[at] - 7);
            want_w.game.hits_dealt[1] = (uint8_t)(want_w.game.hits_dealt[1] + 1);
            want_w.game.damage_dealt[1] = (int16_t)(want_w.game.damage_dealt[1] + 7);
            draws = 7;
        } else {
            want_enemy_hull(3);
        }
        EXPECT_TRUE(bytes_same(&g_world, &want_w, sizeof want_w, "g_world"));
        EXPECT_EQ(N(seed_after(seed, draws)), N(g_rand.seed));
        EXPECT_EQ(N(0), N(events_n));
    }
}

// HI-4: mode 2: only damage_dealt[2] + d and hits_dealt[2] + 1; mode 4: the flash and the die,
// nothing more.
UTEST(shots, HI_4_rigging_and_other)
{
    for (int k = 0; k < 2; k++) {
        begin();
        our_hit(0, 5, k == 0 ? 2 : 4, 0);
        row_start();
        run();
        int n = want_flash(0, SEED, 1, false);
        want_w.dgroup.effect_next = 1;
        want_w.dgroup.shots[2].speed = 0;
        if (k == 0) {
            want_w.game.damage_dealt[2] = (int16_t)(want_w.game.damage_dealt[2] + 6);
            want_w.game.hits_dealt[2] = (uint8_t)(want_w.game.hits_dealt[2] + 1);
        }
        END_QUIET(n + 1);
    }
}

// HI-5: mode 3 with only the enemy's slot 9 holding an item (durability dur, charges 5): v = dur -
// d 1 kept; 0 charges 0; -2 dur charges 0, the item kept; -2 dur - 1 charges 0, the slot's item and
// the weapon's id 0; no slot with an item: only the counters. hits_dealt[3] and damage_dealt[3]
// every time.
UTEST(shots, HI_5_weapons)
{
    static const struct {
        uint8_t dur, bonus;
        bool slot, charges_gone, destroyed;
    } rows[5] = {{5, 3, true, false, false},
                 {4, 3, true, true, false},
                 {2, 5, true, true, false},
                 {2, 6, true, true, true},
                 {2, 6, false, false, false}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        our_hit(8, rows[r].bonus, 3, 0);
        SF3_GAME *g = &g_world.game;
        for (int j = 0; j < 10; j++) {
            g->enemy.slots[j].item = 0;
        }
        if (rows[r].slot) {
            g->enemy.slots[9].item = 7;
        }
        g->enemy_weapons[9].durability = rows[r].dur;
        g->enemy_weapons[9].charges = 5;
        g->enemy_weapons[9].id = 5;
        row_start();
        run();
        int n = want_flash(0, SEED, 1, false);
        want_w.dgroup.effect_next = 1;
        want_w.dgroup.shots[2].speed = 0;
        int16_t d = (int16_t)(rows[r].bonus + 1);
        if (rows[r].charges_gone) {
            want_w.game.enemy_weapons[9].charges = 0;
        }
        if (rows[r].destroyed) {
            want_w.game.enemy.slots[9].item = 0;
            want_w.game.enemy_weapons[9].id = 0;
        }
        want_w.game.hits_dealt[3] = (uint8_t)(want_w.game.hits_dealt[3] + 1);
        want_w.game.damage_dealt[3] = (int16_t)(want_w.game.damage_dealt[3] + d);
        END_QUIET(n + 1);
    }
}

// HI-6: two citadel touches (shots 1 and 6): one line; then on a ship our shots 0 and 9 (weapons
// 2 and 7, d 3 and 8, mode 0) from effect_next 0: effects 0 then 1 in order, both damages, the
// last shot reached; effect_next 2.
UTEST(shots, HI_6_two)
{
    begin();
    g_world.dgroup.enemy_obj.kind = 6;
    ours_at(1, 0, 0);
    ours_at(6, 0, 0);
    row_start();
    run();
    want_w.dgroup.shots[1].speed = 0;
    want_w.dgroup.shots[6].speed = 0;
    row_end(utest_result, 0, citadel_line, citadel_color, 1);
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] SH-1: the citadel, no sound

    begin();
    ours_at(0, 0, 2);
    ours_at(9, 0, 7);
    weapon_set(&g_world.game.weapons[2], 2, 0);
    weapon_set(&g_world.game.weapons[7], 7, 0);
    g_world.game.ship.slots[2].mode = 0;
    g_world.game.ship.slots[7].mode = 0;
    g_world.dgroup.effect_next = 0;
    row_start();
    run();
    int n = want_flash(0, SEED, 1, false);
    int m = want_flash(1, SEED, n + 2, false);
    want_w.dgroup.effect_next = 2;
    want_w.dgroup.shots[0].speed = 0;
    want_w.dgroup.shots[9].speed = 0;
    want_enemy_hull(3);
    want_enemy_hull(8);
    END_QUIET(n + m + 2);
    EXPECT_STREQ("sound 5", rec_text()); // [DR-1.0.1 #375] SH-1: two hits, one sound
}

// HI-7: small arms 0 and 24 at dx 61 (the enemy's radius 60 + 1, no minimum) stopped, at 62 flying.
UTEST(shots, HI_7_small_arms)
{
    begin();
    arms_at(0, 61);
    arms_at(24, -61);
    row_start();
    run();
    want_w.dgroup.small_arms[0].speed = 0;
    want_w.dgroup.small_arms[24].speed = 0;
    END_QUIET(0);
    begin();
    g_world.game.enemy.width = 30; // r 55: the minimum is the shots' only
    arms_at(0, 57);
    arms_at(24, -56);
    row_start();
    run();
    want_w.dgroup.small_arms[24].speed = 0;
    END_QUIET(0);
}

// ------------------------------------------------------------------------- HI: the enemy's hits

// The enemy's hit's base: its shot 6 at our ship fired by its weapon w; our weapons[w]'s small die
// 1d1 + bonus (the die it rolls, GD §13), the enemy's own small die 1d1 + 9 (unused) and large die
// 1d1 + bonus_l; its slot w's mode; frame_count 77.
static void their_hit(int16_t w, uint8_t bonus, uint8_t bonus_l, uint8_t mode)
{
    theirs_at(6, 0, w);
    weapon_set(&g_world.game.weapons[w], bonus, 0);
    weapon_set(&g_world.game.enemy_weapons[w], 9, bonus_l);
    g_world.game.enemy.slots[w].mode = mode;
    g_world.dgroup.frame_count = 77;
}

// Every enemy hit's common part on want_w: the shot stopped, enemy_tactic_time the frame, hailed 0.
static void want_their_touch(void)
{
    want_w.dgroup.enemy_shots[6].speed = 0;
    want_w.game.enemy_tactic_time = 77;
    want_w.game.hailed = 0;
}

static void want_own_hull(int16_t d)
{
    SF3_GAME *g = &want_w.game;
    g->ship.hull = (int16_t)(g->ship.hull - d);
    g->hits_taken[0] = (uint8_t)(g->hits_taken[0] + 1);
    g->damage_taken[0] = (int16_t)(g->damage_taken[0] + d);
}

// HI-8 (GD §13): the enemy's shot, mode 0: our hull less OUR weapon's d (5), not its own (10).
UTEST(shots, HI_8_their_hull)
{
    begin();
    their_hit(3, 4, 0, 0);
    row_start();
    run();
    want_their_touch();
    want_own_hull(5);
    END_QUIET(1);
    EXPECT_STREQ("sound 5", rec_text()); // [DR-1.0.1 #375] SH-2
}

// HI-9: mode 1 with encounter_crew 10: a d20 of 14 (draw 2) hits the crew: d2 = 1d1 + 3 off k's
// hit points, k the 4th draw's roll of 10: officers_alive k + 1 (an officer) lowers
// party.crew[k].hp and crew_hp[k], officers_alive k only crew_hp[k]; hits_dealt[1] (GD §13: not
// hits_taken) and damage_taken[1]; a d20 of 15 hits the hull.
UTEST(shots, HI_9_their_crew)
{
    uint32_t seed = seed_for(2, 20, 14, 14, 0, 0, 0, 0);
    ASSERT_NE(N(0), N(seed));
    int32_t k = roll_at(seed, 4, 10);
    for (int officer = 0; officer < 2; officer++) {
        begin();
        g_rand.seed = seed;
        their_hit(5, 1, 3, 1);
        g_party.encounter_crew = 10;
        g_party.officers_alive = (int16_t)(officer == 1 ? k + 1 : k);
        g_party.crew[k].hp = 30;
        row_start();
        run();
        want_their_touch();
        if (officer == 1) {
            want_p.crew[k].hp = 26;
        }
        want_w.game.crew_hp[k] = (int16_t)(want_w.game.crew_hp[k] - 4);
        want_w.game.hits_dealt[1] = (uint8_t)(want_w.game.hits_dealt[1] + 1);
        want_w.game.damage_taken[1] = (int16_t)(want_w.game.damage_taken[1] + 4);
        EXPECT_TRUE(bytes_same(&g_world, &want_w, sizeof want_w, "g_world"));
        EXPECT_TRUE(bytes_same(&g_party, &want_p, sizeof want_p, "g_party"));
        EXPECT_EQ(N(seed_after(seed, 4)), N(g_rand.seed));
        EXPECT_STREQ("sound 5", rec_text()); // [DR-1.0.1 #375] SH-2
    }
    uint32_t seed15 = seed_for(2, 20, 15, 15, 0, 0, 0, 0);
    ASSERT_NE(N(0), N(seed15));
    begin();
    g_rand.seed = seed15;
    their_hit(5, 1, 3, 1);
    g_party.encounter_crew = 10;
    row_start();
    run();
    want_their_touch();
    want_own_hull(2);
    EXPECT_TRUE(bytes_same(&g_world, &want_w, sizeof want_w, "g_world"));
    EXPECT_EQ(N(seed_after(seed15, 2)), N(g_rand.seed));
    EXPECT_STREQ("sound 5", rec_text()); // [DR-1.0.1 #375] SH-2
}

// HI-10: mode 2: a d100 of 69 (draw 2) hits the rigging (damage_taken[2], hits_taken[2]), of 70 the
// hull. Mode 3: our first weapon with an id (4: durability 10, charges 3) hit by d 13: v -3 below 1
// charges 0, below -2 x the ENEMY weapon 4's durability 1 (our own -20 would not: GD §13) its
// slot's item and id 0, weapon_count - 1; hits_taken[3], damage_taken[3]; with no weapon the hull.
UTEST(shots, HI_10_their_rigging_and_weapons)
{
    for (int k = 0; k < 2; k++) {
        uint32_t seed = seed_for(2, 100, 69 + k, 69 + k, 0, 0, 0, 0);
        ASSERT_NE(N(0), N(seed));
        begin();
        g_rand.seed = seed;
        their_hit(2, 4, 0, 2);
        row_start();
        run();
        want_their_touch();
        if (k == 0) {
            want_w.game.damage_taken[2] = (int16_t)(want_w.game.damage_taken[2] + 5);
            want_w.game.hits_taken[2] = (uint8_t)(want_w.game.hits_taken[2] + 1);
        } else {
            want_own_hull(5);
        }
        EXPECT_TRUE(bytes_same(&g_world, &want_w, sizeof want_w, "g_world"));
        EXPECT_EQ(N(seed_after(seed, 2)), N(g_rand.seed));
        EXPECT_STREQ("sound 5", rec_text()); // [DR-1.0.1 #375] SH-2
    }
    for (int k = 0; k < 2; k++) {
        begin();
        their_hit(2, 12, 0, 3);
        SF3_GAME *g = &g_world.game;
        for (int j = 0; j < 10; j++) {
            g->weapons[j].id = 0;
        }
        if (k == 0) {
            g->weapons[4].id = 7;
            g->weapons[4].durability = 10;
            g->weapons[4].charges = 3;
            g->enemy_weapons[4].durability = 1;
        }
        row_start();
        run();
        want_their_touch();
        if (k == 0) {
            want_w.game.weapons[4].charges = 0;
            want_w.game.weapons[4].id = 0;
            want_w.game.ship.slots[4].item = 0;
            want_w.game.weapon_count = (uint8_t)(want_w.game.weapon_count - 1);
            want_w.game.hits_taken[3] = (uint8_t)(want_w.game.hits_taken[3] + 1);
            want_w.game.damage_taken[3] = (int16_t)(want_w.game.damage_taken[3] + 13);
        } else {
            want_own_hull(13);
        }
        END_QUIET(1);
        EXPECT_STREQ("sound 5", rec_text()); // [DR-1.0.1 #375] SH-2
    }
}

// HI-11 (GD:PD-69, GD:AC-32): our crew hit with enemy_crew_count 144 at k 143 (the 7th draw):
// enemy_crew_hp[143] lowered, the game block's weapons[0] (where the original's 120-word table
// ended) kept; k 119 and 120 lowered within the table.
UTEST(shots, HI_11_full_crew)
{
    static const int32_t ks[3] = {143, 119, 120};
    for (size_t r = 0; r < COUNT(ks); r++) {
        uint32_t seed = seed_for(5, 20, 0, 14, 7, 144, ks[r], ks[r]);
        ASSERT_NE(N(0), N(seed));
        begin();
        g_rand.seed = seed;
        our_hit(6, 2, 1, 0);
        g_world.game.weapons[6].damage_l.bonus = 6;
        g_world.enemy_crew.enemy_crew_count = 144;
        row_start();
        run();
        want_flash(0, seed, 1, false);
        want_w.dgroup.effect_next = 1;
        want_w.dgroup.shots[2].speed = 0;
        want_w.enemy_crew_hp[ks[r]] = (int16_t)(want_w.enemy_crew_hp[ks[r]] - 7);
        want_w.game.hits_dealt[1] = (uint8_t)(want_w.game.hits_dealt[1] + 1);
        want_w.game.damage_dealt[1] = (int16_t)(want_w.game.damage_dealt[1] + 7);
        EXPECT_TRUE(bytes_same(&g_world.game.weapons[0], &want_w.game.weapons[0],
                               sizeof want_w.game.weapons[0], "weapons[0]"));
        EXPECT_TRUE(bytes_same(&g_world, &want_w, sizeof want_w, "g_world"));
        EXPECT_EQ(N(seed_after(seed, 7)), N(g_rand.seed));
        EXPECT_STREQ("sound 5", rec_text()); // [DR-1.0.1 #375] SH-1: our hit
    }
}

// [DR-1.0.1 #375] SH-2-SH-4 (CP_375 §4), the effects on unless said: two of the enemy's shots on us
// sound 5 once; a deflected one alone none; one of ours on the enemy and one of theirs on us in one
// call sound 5 twice, each loop its own; the same with the effects off none.
UTEST(shots, SH_2_SH_4_sounds)
{
    begin();
    their_hit(3, 4, 0, 0);
    theirs_at(7, 0, 3);
    run();
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_shots[7].speed));
    EXPECT_STREQ("sound 5", rec_text());
    begin();
    their_hit(3, 4, 0, 0);
    g_world.dgroup.enemy_shots[6].active = 1;
    run();
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_shots[6].speed));
    EXPECT_STREQ("", rec_text());
    for (int sound = 1; sound >= 0; sound--) {
        begin();
        ours_at(0, 0, 2);
        weapon_set(&g_world.game.weapons[2], 2, 0);
        g_world.game.ship.slots[2].mode = 0;
        g_world.dgroup.effect_next = 0;
        their_hit(3, 4, 0, 0);
        g_prefs.sound = (uint8_t)sound;
        run();
        EXPECT_EQ(N(0), N(g_world.dgroup.shots[0].speed));
        EXPECT_EQ(N(0), N(g_world.dgroup.enemy_shots[6].speed));
        EXPECT_STREQ(sound != 0 ? "sound 5 sound 5" : "", rec_text());
    }
}

#else

// ---------------------------------------------------- suite shots_exit: one process for each case

// The marker proves the case ran to this point, whatever the exit code says.
static void mark(const char *id)
{
    fprintf(stderr, "%s ok\n", id);
    fflush(stderr);
}

// The run that must have been fatal.
static void fatal_run(const char *id)
{
    shutdown_init();
    mark(id);
    shot_impacts_update();
    fprintf(stderr, "returned\n");
    fflush(stderr);
    exit(99);
}

// SX-1, SX-2 (G-1): effect_next 10 and -1 at our hit.
UTEST(shots_exit, X_1_effect_10)
{
    (void)utest_result;
    begin();
    ours_at(0, 0, 0);
    g_world.dgroup.effect_next = 10;
    fatal_run("X-1");
}

UTEST(shots_exit, X_2_effect_minus_1)
{
    (void)utest_result;
    begin();
    ours_at(0, 0, 0);
    g_world.dgroup.effect_next = -1;
    fatal_run("X-2");
}

// SX-3 (G-2): our shot's weapon 10.
UTEST(shots_exit, X_3_our_weapon_10)
{
    (void)utest_result;
    begin();
    ours_at(0, 0, 10);
    g_world.dgroup.effect_next = 0;
    fatal_run("X-3");
}

// SX-4 (G-3): the enemy crew index 144 or more (enemy_crew_count 200; the 7th draw's roll).
UTEST(shots_exit, X_4_enemy_crew_144)
{
    (void)utest_result;
    uint32_t seed = seed_for(5, 20, 0, 14, 7, 200, 144, 199);
    if (seed == 0) {
        exit(98);
    }
    begin();
    g_rand.seed = seed;
    ours_at(0, 0, 1);
    weapon_set(&g_world.game.weapons[1], 0, 0);
    g_world.game.ship.slots[1].mode = 1;
    g_world.dgroup.effect_next = 0;
    g_world.enemy_crew.enemy_crew_count = 200;
    fatal_run("X-4");
}

// SX-5 (G-4): the enemy shot's weapon 10.
UTEST(shots_exit, X_5_their_weapon_10)
{
    (void)utest_result;
    begin();
    theirs_at(0, 0, 10);
    fatal_run("X-5");
}

// SX-6 (G-5): our crew index 120 or more (encounter_crew 200, no officer; the 4th draw's roll).
UTEST(shots_exit, X_6_crew_120)
{
    (void)utest_result;
    uint32_t seed = seed_for(2, 20, 0, 14, 4, 200, 120, 199);
    if (seed == 0) {
        exit(98);
    }
    begin();
    g_rand.seed = seed;
    theirs_at(0, 0, 1);
    weapon_set(&g_world.game.weapons[1], 0, 0);
    weapon_set(&g_world.game.enemy_weapons[1], 0, 0);
    g_world.game.enemy.slots[1].mode = 1;
    g_party.encounter_crew = 200;
    g_party.officers_alive = 0;
    fatal_run("X-6");
}

// SX-7 (G-5): an officer at k 10 with officers_alive 11 (encounter_crew 20; the 4th draw's roll).
UTEST(shots_exit, X_7_officer_10)
{
    (void)utest_result;
    uint32_t seed = seed_for(2, 20, 0, 14, 4, 20, 10, 10);
    if (seed == 0) {
        exit(98);
    }
    begin();
    g_rand.seed = seed;
    theirs_at(0, 0, 1);
    weapon_set(&g_world.game.weapons[1], 0, 0);
    weapon_set(&g_world.game.enemy_weapons[1], 0, 0);
    g_world.game.enemy.slots[1].mode = 1;
    g_party.encounter_crew = 20;
    g_party.officers_alive = 11;
    fatal_run("X-7");
}

// SX-8 (G-4): the enemy shot's weapon -1.
UTEST(shots_exit, X_8_their_weapon_minus_1)
{
    (void)utest_result;
    begin();
    theirs_at(0, 0, -1);
    fatal_run("X-8");
}

#endif

UTEST_STATE();

// The fatal paths would show a box: SDL's dummy video driver keeps it on stderr, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_shots: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
