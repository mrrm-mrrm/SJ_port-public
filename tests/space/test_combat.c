// [DR-1.0.1 #229] space.combat (TA-1.0.1.8 §4.1, §4.4, §8, §12 seam 3, AD-4, AD-17, AD-18, AD-19;
// GD-1.0.1 RL-1, RL-8, PD-75, Q-15, §13 "Ship combat"; coding plan CP_229 §4): game/space's
// combat_tick, weapons_reload_update, space_pos_within, small_arms_draw, enemy_small_arms_draw and
// combat_panel_draw (SJ_decomp src/sf3/CODE_04E5.c, CODE_0FC6.c and SF3's disassembly;
// docs/game/sf3-travel.md "Combat (the resident part)"; docs/game/sf3-combat.md "Drawing the
// fight", "weapons_reload_update", "Quirks"; CP_229 F-1 to F-8's readings written in as literals).
//
// Every case starts from the program image of every module the six touch (begin), in virtual time
// on a fixed clock, with the identity font (advance 4) for every font and a 320 x 200 target with a
// 1,024-byte erase buffer of 10 records current ([maintenance #389] no hook).
// The 23 combat icons are crafted raw 1 x 1 images of distinct colours. The base (CP_229 §4): our
// ship and the enemy in one cell at in-cell (0, 0), heading 0, view 0; both hulls and hull_maxes
// 100; g_rand's seed SEED.
//
// The rule functions (combat_tick, weapons_reload_update, space_pos_within) run on a local World,
// scene state and stream copied from the globals (locals), which must stay unchanged with an empty
// log (TA-1.0.1.8 AD-4: marks_kept); the draws are counted on the local stream (GD:RL-8:
// seed_after). The drawers and the panel run on the globals (§12 seam 3) and are read from the
// target's pixels, the target cleared to EEh first. Every expected value is a literal from CP_229's
// findings or the docs; nothing expected is computed by src/ (the panel's two numbers are compared
// with text_draw_shadowed's own rendering of the literal text, engine/text's).
//
// Built a second time with SPACE_COMBAT_EXITS as test_space_combat_exits, whose combat_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr. TRC-1 exists only
// under SJPORT_TRACE and writes its session into SCRATCH/trc1; PD-8 reads the sandbox's icons
// (SJPORT_GAME_DIR; skipped without it).
//
// [DR-1.0.1 #230] Our orders, fire_weapons and grapple_enemy (TA-1.0.1.8 §4.4, §12 seam 3, AD-17;
// GD-1.0.1 RL-1, RL-8, PD-69, §13 "Ship combat"; coding plan CP_230 §4; CP_230 F-1 to F-11's
// readings written in as literals): both run on the globals. The log also holds, in call order,
// "line: <text>" for each EV_TEXT_LINE with the colour it was drawn in and "box: <text>" for each
// EV_MESSAGE_BOX (the subscriber begin adds); none of #229's cases prints, so their empty log
// holds. The orders' base (orders_base, CP_230 §4) sets the two ships, the clock, the slots, the
// crews and the enemy crew table; a ready weapon is ready(i). Every expected value is a literal or
// a draw of the test's own Borland generator at the index CP_230 F-11 gives (roll_at); the seeds
// come from seed_for over that generator (a row whose seed is not found fails); each row checks
// the stream after exactly its draws. GR-1 answers the looted box through a time observer that
// counts its text pixels in 20h and pushes ESC (tests/gui/test_dialogs.c MB-1's way). TRC-2 exists
// only under SJPORT_TRACE (SCRATCH/trc2); X-9 and X-10 are the exits build's AD-17 cases.
//
// [DR-1.0.1 #231] The enemy's volley, enemy_fire_weapons (TA-1.0.1.8 §4.4, §12 seam 3, AD-17;
// GD-1.0.1 RL-1, RL-8, §13 "Ship combat"; coding plan CP_231 §4 EF; CP_231 F-12, F-13, F-15's
// readings written in as literals), on the globals: ef_base adds to orders_base the enemy's slots
// (lob 30h + i at (-(10 + i), 20 + i)), its fire arc 2 and bearing 0, our gunnery 3, crew_ac 4 and
// speed 2, enemy_crew_attack 12, encounter_crew 10 and crew_hp[i] 5 + i; a ready enemy weapon is
// enemy_ready(i). The expected values are literals or the test's own draws at F-15's indices
// (roll_at); X-11 and X-12 are the exits build's AD-17 (c) cases.
//
// [DR-1.0.1 #375] CB-1-CB-5 (TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14; coding plan CP_375
// §4): the call hook's record, set by begin, holds every call Mel reports. The fight's start stops
// the music unless the combat song plays already (FW-1, GR-1, GR-2); fire_weapons' sound 4 once
// per volley with the effects on (CB_2_fire_sound); grapple_enemy's sound 3 past the refusals with
// the effects on (GR-3).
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

#if !defined(SPACE_COMBAT_EXITS) && defined(SJPORT_TRACE)
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH
#define PATH_LEN 1024
#endif

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum { W = 320, H = 200, SEED = 0x2468ACE1, CLEAR = 0xEE };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 16, LOG_NAME = 160, NO_COLOR = -1 };

static char log_names[LOG_MAX][LOG_NAME];
static int log_colors[LOG_MAX]; // [DR-1.0.1 #230]
static size_t log_n;

// [DR-1.0.1 #230] An entry with its colour (NO_COLOR for a name or a box).
static void log_add(const char *text, int color)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
        log_colors[log_n] = color;
    }
    log_n++;
}

// [DR-1.0.1 #230] The subscriber: each printed line with its colour, each box's text.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_TEXT_LINE && ev->text != NULL) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_add(line, g_gfx_color & 0xFF);
    } else if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line, NO_COLOR);
    }
}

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

// The crafted icons: a raw MSH of w x h pixels of colour c (MSH.md "Layout": the payload size 0,
// width at +4, height at +6, the pixels from +9).
enum {
    C_READY = 0x60,   // ready[i] 60h + i
    C_LOADING = 0x65, // the loading icon
    C_BROKEN = 0x66,  // the broken icon
    C_ENEMY = 0x70,   // the enemy's icon k 70h + k
    C_OWN = 0x78      // our icon k 78h + k
};

static uint8_t raw_ready[5][10], raw_loading[10], raw_broken[10], raw_enemy[8][10], raw_own[8][10];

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

static void icons_set(void)
{
    for (int i = 0; i < 5; i++) {
        g_sf3.icon_weapon_ready[i] = raw_make(raw_ready[i], 1, 1, (uint8_t)(C_READY + i));
    }
    g_sf3.icon_weapon_loading = raw_make(raw_loading, 1, 1, C_LOADING);
    g_sf3.icon_weapon_broken = raw_make(raw_broken, 1, 1, C_BROKEN);
    for (int i = 0; i < 8; i++) {
        g_sf3.icon_enemy_ship[i] = raw_make(raw_enemy[i], 1, 1, (uint8_t)(C_ENEMY + i));
        g_sf3.icon_own_ship[i] = raw_make(raw_own[i], 1, 1, (uint8_t)(C_OWN + i));
    }
}

// The base (CP_229 §4): both ships at in-cell (0, 0) of one cell, heading 0, view 0; the hulls.
static void base(void)
{
    SF3_GAME *g = &g_world.game;
    g->ship.hull = 100;
    g->ship.hull_max = 100;
    g->enemy.hull = 100;
    g->enemy.hull_max = 100;
    icons_set();
    g_rand.seed = SEED;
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

#ifndef SPACE_COMBAT_EXITS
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

// Every module the six touch at its program image, in virtual time at 0 on the fixed clock, the
// identity font, the target current (cleared to EEh), the log empty, the base. [maintenance #389]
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
    tgt = drawbuf_create(W, H, 0, 50, 1024, 10, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    drawbuf_select(tgt);
    memset(tgt->bits, CLEAR, (size_t)W * H);
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    events_subscribe(on_event, NULL); // [DR-1.0.1 #230]
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    base();
    rec_start(); // [DR-1.0.1 #375] the record cleared and the hook set
}

// ------------------------------------------------------------------------------ the generator

// Borland's generator, the test's own. [DR-1.0.1 #230] Its step and seed_for above the exits
// build's split, for X-9 and X-10.
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

// [DR-1.0.1 #230] A roll a seed must give: draw i by k within lo to hi.
typedef struct Roll {
    int i;
    int32_t k, lo, hi;
} Roll;

// [DR-1.0.1 #230] The first seed from 1 whose draws give every roll (want in rising i), each
// candidate's draws walked once (CP_230 R-3); 0 when none below the bound.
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

// [DR-1.0.1 #230] The orders' base (CP_230 §4): our ship at in-cell (1000, -2000), cells (3, 4),
// squares (5, 6), heading 0, view 0; the enemy in the same cell at (1200, -2000), speed 2, kind 0;
// enemy_dist 600; hostility 70, enemy_tactic 0, the combat song; frame_count 12345h, minute 13Bh,
// second 10087h; slot i lob 30h + i at (-(10 + i), 20 + i), group 0, mode 0; fire_arc 2; the
// enemy's gunnery 3, enemy_crew_ac 4, options 0; spare crew 3, crew_attack 12; 10 enemy crew,
// enemy_crew_hp[i] 5 + i, enemy_crew_damage 6, crew_damage 9; view_last_yoffset 40; 100 and 60
// tons (need 6).
static void orders_base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    SPACE_POS ours = {1000, -2000, 3, 4, 5, 6};
    SPACE_POS theirs = {1200, -2000, 3, 4, 5, 6};
    d->ship_obj.pos = ours;
    d->ship_obj.heading = 0;
    d->ship_obj.view = 0;
    d->enemy_obj.pos = theirs;
    d->enemy_obj.speed = 2;
    d->enemy_obj.kind = 0;
    d->enemy_dist = 600;
    g->hostility = 70;
    g->enemy_tactic = 0;
    d->travel_song = 2;
    d->frame_count = 0x12345;
    d->minute = 0x13B;
    d->second = 0x10087;
    for (int i = 0; i < 10; i++) {
        SHIP_SLOT *s = &g->ship.slots[i];
        s->lob = (int16_t)(0x30 + i);
        s->x = (int16_t)-(10 + i);
        s->y = (int16_t)(20 + i);
        s->group = 0;
        s->mode = 0;
    }
    g->fire_arc = 2;
    g->enemy.gunnery = 3;
    g->enemy_crew_ac = 4;
    g->enemy.options = 0;
    g_party.spare_crew = 3;
    g->crew_attack = 12;
    g_world.enemy_crew.enemy_crew_count = 10;
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        g_world.enemy_crew_hp[i] = (int16_t)(5 + i);
    }
    g->enemy_crew_damage = 6;
    g->crew_damage = 9;
    d->view_last_yoffset = 40;
    g->ship.tonnage = 100;
    g->enemy.tonnage = 60;
}

// [DR-1.0.1 #230] The small arms due: ready and switched on (no fire, no ram order, the base's
// enemy within 1000).
static void arms_due(void)
{
    g_world.game.small_arms_ready = 1;
    g_world.game.small_arms_on = 1;
}

// [DR-1.0.1 #231] The enemy's volley's base (CP_231 §4 EF): orders_base's ships, clock and
// distance 600; the enemy's slot i lob 30h + i at (-(10 + i), 20 + i), group 0, mode 0;
// enemy_fire_arc 2, enemy_bearing 0; our gunnery 3, crew_ac 4, options 0, our speed 2;
// enemy_crew_attack 12; encounter_crew 10 and crew_hp[i] 5 + i; our spare crew 3 (orders_base's);
// the enemy's small arms not ready.
static void ef_base(void)
{
    orders_base();
    SF3_GAME *g = &g_world.game;
    for (int i = 0; i < 10; i++) {
        SHIP_SLOT *s = &g->enemy.slots[i];
        s->lob = (int16_t)(0x30 + i);
        s->x = (int16_t)-(10 + i);
        s->y = (int16_t)(20 + i);
        s->group = 0;
        s->mode = 0;
    }
    g->enemy_fire_arc = 2;
    g->enemy_bearing = 0;
    g->ship.gunnery = 3;
    g->crew_ac = 4;
    g->ship.options = 0;
    g_world.dgroup.ship_obj.speed = 2;
    g->enemy_crew_attack = 12;
    g_party.encounter_crew = 10;
    for (int i = 0; i < 120; i++) {
        g->crew_hp[i] = (int16_t)(5 + i);
    }
}

#ifndef SPACE_COMBAT_EXITS

// The seed after n draws. [DR-1.0.1 #230] The i-th draw (1-based) and its roll of k (r x k /
// 8000h, C's truncating division).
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

// [DR-1.0.1 #230] Weapon i ready (CP_230 §4): id i + 1, charges 1, flags C0h, ship_hit 12, ranges
// 400, 800, 1200.
static ITEM *ready(int i)
{
    ITEM *it = &g_world.game.weapons[i];
    it->id = (int16_t)(i + 1);
    it->charges = 1;
    it->flags = 0xC0;
    it->ship_hit = 12;
    it->range[0] = 400;
    it->range[1] = 800;
    it->range[2] = 1200;
    return it;
}

// ------------------------------------------------------------------------------ the locals

// The rule functions' World, scene state and stream, and the globals' marks (TA-1.0.1.8 AD-4).
static World tw;
static Sf3SceneState ts;
static BorlandRand trng;
static World mark_w;
static Sf3SceneState mark_s;
static uint32_t mark_seed;

// The locals copied from the globals, which are marked; the log emptied.
static void locals(void)
{
    memcpy(&tw, &g_world, sizeof tw);
    memcpy(&ts, &g_sf3, sizeof ts);
    trng = g_rand;
    memcpy(&mark_w, &g_world, sizeof mark_w);
    memcpy(&mark_s, &g_sf3, sizeof mark_s);
    mark_seed = g_rand.seed;
    log_n = 0;
}

// The globals as locals() marked them, the log empty (no stub reached).
static bool marks_kept(void)
{
    bool ok = memcmp(&mark_w, &g_world, sizeof mark_w) == 0 &&
              memcmp(&mark_s, &g_sf3, sizeof mark_s) == 0 && mark_seed == g_rand.seed && log_n == 0;
    if (!ok) {
        fprintf(stderr, "the globals changed or a stub was reached (log %zu)\n", log_n);
    }
    return ok;
}

static void tick_locals(void) { combat_tick(&tw, &ts, &trng); }

// ------------------------------------------------------------------------------ the pixels

static uint8_t px(int x, int y) { return tgt->bits[y * W + x]; }

// The pixels of the target that are not EEh.
static int drawn_count(void)
{
    int n = 0;
    for (size_t i = 0; i < (size_t)W * H; i++) {
        n += tgt->bits[i] != CLEAR ? 1 : 0;
    }
    return n;
}

// ===================================================================================== combat_tick

// CT-1's shot: speed sp, heading 0, normal flight (spelljamming 0), at in-cell (0, 0).
static void shot_set(SPACE_OBJECT *o, int16_t sp)
{
    memset(o, 0, sizeof *o);
    o->speed = sp;
}

// CT-1: our shots 0 and 9 and the enemy's 0 and 9 (speeds 16, 17, 18, 19) at each distance: 4700
// moved (y + speed + 1), 4701 stopped with the pos kept, -1 moved, 10000h (high word 1) stopped,
// -10000h moved; at distance 0 a shot at rest is not moved. The neighbours past each loop's end,
// effects[0] (flying) and unknown_875e, kept.
UTEST(combat, CT_1_shots)
{
    static const struct {
        int32_t dist;
        bool moved;
    } rows[5] = {{4700, true}, {4701, false}, {-1, true}, {0x10000, false}, {-0x10000, true}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        locals();
        WorldDgroup *d = &tw.dgroup;
        shot_set(&d->shots[0], 16);
        shot_set(&d->shots[9], 17);
        shot_set(&d->enemy_shots[0], 18);
        shot_set(&d->enemy_shots[9], 19);
        d->shot_dist[0] = rows[r].dist;
        d->shot_dist[9] = rows[r].dist;
        d->enemy_shot_dist[0] = rows[r].dist;
        d->enemy_shot_dist[9] = rows[r].dist;
        shot_set(&d->effects[0], 20);
        memset(d->unknown_875e, 0x5A, sizeof d->unknown_875e);
        tick_locals();
        SPACE_OBJECT *all[4] = {&d->shots[0], &d->shots[9], &d->enemy_shots[0], &d->enemy_shots[9]};
        for (int i = 0; i < 4; i++) {
            int16_t sp = (int16_t)(16 + i);
            EXPECT_EQ(N(rows[r].moved ? sp : 0), N(all[i]->speed));
            EXPECT_EQ(N(rows[r].moved ? sp + 1 : 0), N(all[i]->pos.y));
            EXPECT_EQ(N(0), N(all[i]->pos.x));
        }
        EXPECT_EQ(N(20), N(d->effects[0].speed));
        EXPECT_EQ(N(0), N(d->effects[0].pos.y));
        for (size_t k = 0; k < sizeof d->unknown_875e; k++) {
            EXPECT_EQ(N(0x5A), N(d->unknown_875e[k]));
        }
        EXPECT_EQ(N(SEED), N(trng.seed));
        EXPECT_TRUE(marks_kept()); // CT-9
    }
    begin();
    locals();
    tw.dgroup.shots[0].pos.y = 5;
    tw.dgroup.enemy_shots[9].pos.y = 6;
    tick_locals();
    EXPECT_EQ(N(5), N(tw.dgroup.shots[0].pos.y));
    EXPECT_EQ(N(6), N(tw.dgroup.enemy_shots[9].pos.y));
}

// CT-2's small arm: speed sp, heading 0, normal flight, at in-cell (0, 0), its y.
static void arms_set(SMALL_ARMS_SHOT *a, int16_t sp, int16_t y)
{
    memset(a, 0, sizeof *a);
    a->speed = sp;
    a->y = y;
}

// CT-2 (GD:PD-75's reader, TA-1.0.1.8 AD-19): the enemy's small arms 0 and 24 moving (speeds 5,
// 6) with enemy_sprite_top 50: y 48, 49, 50, 51 become 49, 50, 50, 51, each moved (pos.y speed +
// 1); y -8000h with the top -1 becomes -7FFFh; one at rest at 45 untouched; four steps from 47 give
// 48, 49, 50, 50.
UTEST(combat, CT_2_enemy_arms)
{
    static const struct {
        int16_t y, want;
    } rows[4] = {{48, 49}, {49, 50}, {50, 50}, {51, 51}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        locals();
        WorldDgroup *d = &tw.dgroup;
        d->enemy_sprite_top = 50;
        arms_set(&d->enemy_small_arms[0], 5, rows[r].y);
        arms_set(&d->enemy_small_arms[24], 6, rows[r].y);
        tick_locals();
        EXPECT_EQ(N(rows[r].want), N(d->enemy_small_arms[0].y));
        EXPECT_EQ(N(rows[r].want), N(d->enemy_small_arms[24].y));
        EXPECT_EQ(N(6), N(d->enemy_small_arms[0].pos.y));
        EXPECT_EQ(N(7), N(d->enemy_small_arms[24].pos.y));
        EXPECT_EQ(N(5), N(d->enemy_small_arms[0].speed));
        EXPECT_TRUE(marks_kept());
    }
    begin();
    locals();
    tw.dgroup.enemy_sprite_top = -1;
    arms_set(&tw.dgroup.enemy_small_arms[24], 5, (int16_t)-0x8000);
    tick_locals();
    EXPECT_EQ(N(-0x7FFF), N(tw.dgroup.enemy_small_arms[24].y));
    begin();
    locals();
    tw.dgroup.enemy_sprite_top = 50;
    arms_set(&tw.dgroup.enemy_small_arms[0], 0, 45);
    tick_locals();
    EXPECT_EQ(N(45), N(tw.dgroup.enemy_small_arms[0].y));
    EXPECT_EQ(N(0), N(tw.dgroup.enemy_small_arms[0].pos.y));
    begin();
    locals();
    tw.dgroup.enemy_sprite_top = 50;
    arms_set(&tw.dgroup.enemy_small_arms[0], 5, 47);
    static const int16_t steps[4] = {48, 49, 50, 50};
    for (int i = 0; i < 4; i++) {
        tick_locals();
        EXPECT_EQ(N(steps[i]), N(tw.dgroup.enemy_small_arms[0].y));
    }
    EXPECT_EQ(N(24), N(tw.dgroup.enemy_small_arms[0].pos.y));
}

// CT-3: our small arms 0 and 24 (speeds 5, 6) with y_end 30 and y - y_end 0, 1, 2, 3, -1: y 30,
// 30, 30, 31, 27; the enemy's [0] moving (speed 7, y at the top 0) moved exactly once.
UTEST(combat, CT_3_our_arms)
{
    static const struct {
        int16_t off, want;
    } rows[5] = {{0, 30}, {1, 30}, {2, 30}, {3, 31}, {-1, 27}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        locals();
        WorldDgroup *d = &tw.dgroup;
        arms_set(&d->small_arms[0], 5, (int16_t)(30 + rows[r].off));
        arms_set(&d->small_arms[24], 6, (int16_t)(30 + rows[r].off));
        d->small_arms[0].y_end = 30;
        d->small_arms[24].y_end = 30;
        arms_set(&d->enemy_small_arms[0], 7, 0);
        tick_locals();
        EXPECT_EQ(N(rows[r].want), N(d->small_arms[0].y));
        EXPECT_EQ(N(rows[r].want), N(d->small_arms[24].y));
        EXPECT_EQ(N(6), N(d->small_arms[0].pos.y));
        EXPECT_EQ(N(7), N(d->small_arms[24].pos.y));
        EXPECT_EQ(N(30), N(d->small_arms[24].y_end));
        EXPECT_EQ(N(8), N(d->enemy_small_arms[0].pos.y));
        EXPECT_TRUE(marks_kept());
    }
}

// CT-4: effects 0 and 9 active at frames 8 and 7 (and 7 and 8), effect 5 inactive at 8, the
// enemy's shot 0 (past the loop) active at 8: frame_count 10000h (even) keeps all; 10001h (odd)
// takes 8 to 9 (inactive) and 7 to 8 (active); the inactive and the neighbour kept.
UTEST(combat, CT_4_effects)
{
    static const uint32_t frames[2] = {0x10000, 0x10001};
    static const int16_t first[2] = {8, 7};
    for (size_t f = 0; f < COUNT(frames); f++) {
        for (size_t k = 0; k < COUNT(first); k++) {
            begin();
            locals();
            WorldDgroup *d = &tw.dgroup;
            d->frame_count = frames[f];
            int16_t f0 = first[k];
            int16_t f9 = (int16_t)(15 - f0);
            d->effects[0].active = 1;
            d->effects[0].frame = f0;
            d->effects[9].active = 1;
            d->effects[9].frame = f9;
            d->effects[5].frame = 8;
            d->enemy_shots[0].active = 1;
            d->enemy_shots[0].frame = 8;
            tick_locals();
            bool odd = f == 1;
            EXPECT_EQ(N(odd ? f0 + 1 : f0), N(d->effects[0].frame));
            EXPECT_EQ(N(odd && f0 == 8 ? 0 : 1), N(d->effects[0].active));
            EXPECT_EQ(N(odd ? f9 + 1 : f9), N(d->effects[9].frame));
            EXPECT_EQ(N(odd && f9 == 8 ? 0 : 1), N(d->effects[9].active));
            EXPECT_EQ(N(8), N(d->effects[5].frame));
            EXPECT_EQ(N(0), N(d->effects[5].active));
            EXPECT_EQ(N(8), N(d->enemy_shots[0].frame));
            EXPECT_EQ(N(1), N(d->enemy_shots[0].active));
            EXPECT_TRUE(marks_kept());
        }
    }
}

// The enemy's fire burning (fire) at minute 5, second 1001Eh (low word 30), its last burn at
// minute fmin, second fsec, the enemy's spare crew spare.
static void fire_set(int8_t fire, int16_t minute, uint8_t fmin, uint8_t fsec, int16_t spare)
{
    tw.game.enemy_fire = fire;
    tw.dgroup.minute = minute;
    tw.dgroup.second = 0x1001E;
    tw.dgroup.enemy_fire_minute = fmin;
    tw.dgroup.enemy_fire_second = fsec;
    tw.enemy_crew.enemy_spare_crew = spare;
}

// CT-5: fire 3, spare 1, minute 5, second 1001Eh: the last burn at 5:19 (elapsed 11) burns: the
// burn's time 5:1Eh, the fire 4, hull 96, then the fire 3; at 5:20 (10) nothing; fire 0 nothing;
// minute 0 against 59 nothing; minute 600 against 0 (36,000 wraps negative) nothing.
UTEST(combat, CT_5_fire_time)
{
    begin();
    locals();
    fire_set(3, 5, 5, 19, 1);
    tick_locals();
    EXPECT_EQ(N(5), N(tw.dgroup.enemy_fire_minute));
    EXPECT_EQ(N(0x1E), N(tw.dgroup.enemy_fire_second));
    EXPECT_EQ(N(96), N(tw.game.enemy.hull));
    EXPECT_EQ(N(3), N(tw.game.enemy_fire));
    EXPECT_TRUE(marks_kept()); // CT-9
    static const struct {
        int8_t fire;
        int16_t minute;
        uint8_t fmin, fsec;
    } rows[4] = {{3, 5, 5, 20}, {0, 5, 5, 19}, {3, 0, 59, 19}, {3, 600, 0, 19}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        locals();
        fire_set(rows[r].fire, rows[r].minute, rows[r].fmin, rows[r].fsec, 1);
        tick_locals();
        EXPECT_EQ(N(rows[r].fmin), N(tw.dgroup.enemy_fire_minute));
        EXPECT_EQ(N(rows[r].fsec), N(tw.dgroup.enemy_fire_second));
        EXPECT_EQ(N(100), N(tw.game.enemy.hull));
        EXPECT_EQ(N(rows[r].fire), N(tw.game.enemy_fire));
        EXPECT_TRUE(marks_kept());
    }
}

// CT-6: the burn (elapsed 11) with spare 2, 10, 103h: the fire 4, then 2, 0 (below 0), 1 (the low
// byte 3); hull 96 each; fire 7Fh with spare 0: 80h (-128), hull + 128, the fire 0.
UTEST(combat, CT_6_fire_fought)
{
    static const struct {
        int16_t spare;
        int8_t want;
    } rows[3] = {{2, 2}, {10, 0}, {0x103, 1}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        locals();
        fire_set(3, 5, 5, 19, rows[r].spare);
        tick_locals();
        EXPECT_EQ(N(rows[r].want), N(tw.game.enemy_fire));
        EXPECT_EQ(N(96), N(tw.game.enemy.hull));
    }
    begin();
    locals();
    fire_set(0x7F, 5, 5, 19, 0);
    tick_locals();
    EXPECT_EQ(N(228), N(tw.game.enemy.hull));
    EXPECT_EQ(N(0), N(tw.game.enemy_fire));
    EXPECT_TRUE(marks_kept());
}

// The helm's presets (CP_228 §4's): frame_count 1000, enemy_helm_frame 999 (a turn ramps),
// enemy_speed_frame 990 (10 frames: above class 0's 4, a speed change due), the enemy at speed 2
// (cap 5) heading 100h, enemy_turn_rate 2, no lines.
static void helm_set(int16_t order)
{
    WorldDgroup *d = &tw.dgroup;
    SF3_GAME *g = &tw.game;
    g->enemy_helm = order;
    d->frame_count = 1000;
    g->enemy_helm_frame = 999;
    g->enemy_speed_frame = 990;
    d->enemy_obj.speed = 2;
    d->enemy_obj.heading = 0x100;
    g->enemy.speed = 5;
    ts.enemy_turn_rate = 2;
}

// CT-7: enemy_helm -50h slower (speed 1, enemy_speed_frame 1000), -4Dh to starboard (heading
// 102h, rate 3), -4Bh to port (FEh, rate 3), -48h faster (speed 3, enemy_speed_frame 1000); 0,
// -4Fh, -4Eh, -4Ch, -4Ah, -49h, -47h and -51h idle: enemy_helm_frame 1000, enemy_turn_rate 1,
// speed and heading kept. No draw.
UTEST(combat, CT_7_helm)
{
    static const struct {
        uint32_t speed_frame, helm_frame;
        int16_t order;
        int16_t speed, heading;
        uint8_t rate;
    } rows[12] = {
        {1000, 999, -0x50, 1, 0x100, 2}, {990, 999, -0x4D, 2, 0x102, 3},
        {990, 999, -0x4B, 2, 0xFE, 3},   {1000, 999, -0x48, 3, 0x100, 2},
        {990, 1000, 0, 2, 0x100, 1},     {990, 1000, -0x4F, 2, 0x100, 1},
        {990, 1000, -0x4E, 2, 0x100, 1}, {990, 1000, -0x4C, 2, 0x100, 1},
        {990, 1000, -0x4A, 2, 0x100, 1}, {990, 1000, -0x49, 2, 0x100, 1},
        {990, 1000, -0x47, 2, 0x100, 1}, {990, 1000, -0x51, 2, 0x100, 1},
    };
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        locals();
        helm_set(rows[r].order);
        tick_locals();
        EXPECT_EQ(N(rows[r].speed), N(tw.dgroup.enemy_obj.speed));
        EXPECT_EQ(N(rows[r].heading), N(tw.dgroup.enemy_obj.heading));
        EXPECT_EQ(N(rows[r].speed_frame), N(tw.game.enemy_speed_frame));
        EXPECT_EQ(N(rows[r].helm_frame), N(tw.game.enemy_helm_frame));
        EXPECT_EQ(N(rows[r].rate), N(ts.enemy_turn_rate));
        EXPECT_EQ(N(SEED), N(trng.seed));
        EXPECT_TRUE(marks_kept()); // CT-9
    }
}

// CT-8 (GD:RL-8): -48h with our lines held (enemy_grapple_lines 1, grapple_lines 6 of the 6 the
// 60-ton enemy needs), the enemy's spare 2 and a cut target of 20 (enemy_crew_attack 30, our
// gunnery 0): two d20s on the local stream, none cutting, the speed kept; g_rand untouched.
UTEST(combat, CT_8_helm_draws)
{
    begin();
    locals();
    helm_set(-0x48);
    tw.game.ship.tonnage = 100;
    tw.game.enemy.tonnage = 60;
    tw.game.enemy_grapple_lines = 1;
    tw.game.grapple_lines = 6;
    tw.enemy_crew.enemy_spare_crew = 2;
    tw.game.enemy_crew_attack = 30;
    tw.game.ship.gunnery = 0;
    tick_locals();
    EXPECT_EQ(N(seed_after(SEED, 2)), N(trng.seed));
    EXPECT_EQ(N(6), N(tw.game.grapple_lines));
    EXPECT_EQ(N(2), N(tw.dgroup.enemy_obj.speed));
    EXPECT_TRUE(marks_kept());
}

// ========================================================================== weapons_reload_update

// A weapon with an id and charges, reload rel, fired at fmin:fsec; its timer t.
static void weapon_set(ITEM *it, uint8_t *timer, uint8_t rel, uint8_t t, int8_t fmin, int8_t fsec)
{
    memset(it, 0, sizeof *it);
    it->id = 7;
    it->charges = 1;
    it->reload = rel;
    it->fired_min = fmin;
    it->fired_sec = fsec;
    *timer = t;
}

static void reload_locals(void)
{
    weapons_reload_update(&tw, tw.game.weapons, tw.game.weapon_timers);
}

// RL-1: the clock 10:30; weapon 0 reload 5 timer 2 (wait 7), weapon 9 reload 6 timer 3 (wait 9):
// elapsed equal to the wait kept, one more ready (flags 80h); id 0 and charges 0 skipped even long
// overdue; flags 41h becomes C1h; bit 7 already set kept.
UTEST(combat, RL_1_ready)
{
    static const struct {
        int8_t sec0, sec9;
        uint16_t flags;
    } rows[2] = {{23, 21, 0}, {22, 20, 0x80}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        locals();
        SF3_GAME *g = &tw.game;
        tw.dgroup.minute = 10;
        tw.dgroup.second = 30;
        weapon_set(&g->weapons[0], &g->weapon_timers[0], 5, 2, 10, rows[r].sec0);
        weapon_set(&g->weapons[9], &g->weapon_timers[9], 6, 3, 10, rows[r].sec9);
        reload_locals();
        EXPECT_EQ(N(rows[r].flags), N(g->weapons[0].flags));
        EXPECT_EQ(N(rows[r].flags), N(g->weapons[9].flags));
        EXPECT_TRUE(marks_kept());
    }
    begin();
    locals();
    SF3_GAME *g = &tw.game;
    tw.dgroup.minute = 10;
    tw.dgroup.second = 30;
    weapon_set(&g->weapons[1], &g->weapon_timers[1], 0, 0, 0, 0);
    g->weapons[1].id = 0;
    weapon_set(&g->weapons[2], &g->weapon_timers[2], 0, 0, 0, 0);
    g->weapons[2].charges = 0;
    weapon_set(&g->weapons[3], &g->weapon_timers[3], 0, 0, 0, 0);
    g->weapons[3].flags = 0x41;
    weapon_set(&g->weapons[4], &g->weapon_timers[4], 5, 2, 10, 23);
    g->weapons[4].flags = 0x80;
    reload_locals();
    EXPECT_EQ(N(0), N(g->weapons[1].flags));
    EXPECT_EQ(N(0), N(g->weapons[2].flags));
    EXPECT_EQ(N(0xC1), N(g->weapons[3].flags));
    EXPECT_EQ(N(0x80), N(g->weapons[4].flags));
}

// One weapon's reload at the clock minute:second: its flags after.
static uint16_t reload_one(uint8_t rel, uint8_t t, int8_t fmin, int8_t fsec, int16_t minute,
                           int32_t second)
{
    begin();
    locals();
    SF3_GAME *g = &tw.game;
    tw.dgroup.minute = minute;
    tw.dgroup.second = second;
    weapon_set(&g->weapons[0], &g->weapon_timers[0], rel, t, fmin, fsec);
    reload_locals();
    return g->weapons[0].flags;
}

// RL-2 (the signed bytes): reload FFh (-1), timer 0, elapsed 0: ready; reload 0, timer 80h (-128):
// elapsed -128 kept, -127 ready; fired_sec F6h (-10) at second 0: elapsed 10 (wait 9 ready, 10
// kept).
UTEST(combat, RL_2_signed)
{
    EXPECT_EQ(N(0x80), N(reload_one(0xFF, 0, 10, 30, 10, 30)));
    EXPECT_EQ(N(0), N(reload_one(0, 0x80, 10, 68, 9, 0)));
    EXPECT_EQ(N(0x80), N(reload_one(0, 0x80, 10, 67, 9, 0)));
    EXPECT_EQ(N(0x80), N(reload_one(9, 0, 10, -10, 10, 0)));
    EXPECT_EQ(N(0), N(reload_one(10, 0, 10, -10, 10, 0)));
    EXPECT_TRUE(marks_kept());
}

// RL-3 (GD:RL-1, the hour ignored): wait 7, fired at 58:00: at 2:00 of the next hour not ready;
// at 58:07 kept, 58:08 ready; at 59:00 ready; second 10003h at 58 (the low word 3) kept.
UTEST(combat, RL_3_hour)
{
    EXPECT_EQ(N(0), N(reload_one(5, 2, 58, 0, 2, 0)));
    EXPECT_EQ(N(0), N(reload_one(5, 2, 58, 0, 58, 7)));
    EXPECT_EQ(N(0x80), N(reload_one(5, 2, 58, 0, 58, 8)));
    EXPECT_EQ(N(0x80), N(reload_one(5, 2, 58, 0, 59, 0)));
    EXPECT_EQ(N(0), N(reload_one(5, 2, 58, 0, 58, 0x10003)));
}

// RL-4: minute 600, fired at 0:00: 36,000 wraps negative, not ready.
UTEST(combat, RL_4_wrap)
{
    EXPECT_EQ(N(0), N(reload_one(5, 2, 0, 0, 600, 0)));
    EXPECT_EQ(N(0x80), N(reload_one(5, 2, 0, 0, 500, 0)));
}

// RL-5 (AD-4): ten weapons of a local array with an 11th after them, all fired at 10:00 with
// reload 3, the clock 10:30 (elapsed 30): with timers 26 (wait 29) the ten ready, the 11th
// untouched; the 10th's own timer 27 (wait 30) keeps it.
UTEST(combat, RL_5_ten)
{
    begin();
    locals();
    ITEM items[11];
    uint8_t timers[11];
    tw.dgroup.minute = 10;
    tw.dgroup.second = 30;
    for (int i = 0; i < 11; i++) {
        weapon_set(&items[i], &timers[i], 3, 26, 10, 0);
    }
    weapons_reload_update(&tw, items, timers);
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(0x80), N(items[i].flags));
    }
    EXPECT_EQ(N(0), N(items[10].flags));
    timers[9] = 27;
    items[9].flags = 0;
    weapons_reload_update(&tw, items, timers);
    EXPECT_EQ(N(0), N(items[9].flags));
    EXPECT_EQ(N(0x80), N(items[8].flags));
    EXPECT_TRUE(marks_kept());
}

// =============================================================================== space_pos_within

static int16_t within(int32_t px, int32_t py, int32_t cx, int32_t cy, int16_t radius)
{
    SPACE_POS p = {px, py, 0, 0, 0, 0};
    SPACE_POS c = {cx, cy, 0, 0, 0, 0};
    return space_pos_within(&p, &c, radius);
}

// PW-1: centre (1000, -1000), radius 10 (r 12): x 988 out, 989 in, 1011 in, 1012 out; y -1012
// out, -1011 in, -989 in, -988 out; a corner in only strictly inside both.
UTEST(combat, PW_1_bounds)
{
    begin();
    EXPECT_EQ(N(0), N(within(988, -1000, 1000, -1000, 10)));
    EXPECT_EQ(N(1), N(within(989, -1000, 1000, -1000, 10)));
    EXPECT_EQ(N(1), N(within(1011, -1000, 1000, -1000, 10)));
    EXPECT_EQ(N(0), N(within(1012, -1000, 1000, -1000, 10)));
    EXPECT_EQ(N(0), N(within(1000, -1012, 1000, -1000, 10)));
    EXPECT_EQ(N(1), N(within(1000, -1011, 1000, -1000, 10)));
    EXPECT_EQ(N(1), N(within(1000, -989, 1000, -1000, 10)));
    EXPECT_EQ(N(0), N(within(1000, -988, 1000, -1000, 10)));
    EXPECT_EQ(N(1), N(within(989, -1011, 1000, -1000, 10)));
    EXPECT_EQ(N(0), N(within(988, -1011, 1000, -1000, 10)));
    EXPECT_EQ(N(0), N(within(989, -1012, 1000, -1000, 10)));
}

// PW-2 (GD §13 "Shots touch across cells"): another cell and system square at the same x, y: 1.
UTEST(combat, PW_2_cells)
{
    begin();
    SPACE_POS p = {5, 6, 1, -2, 3, 4};
    SPACE_POS c = {5, 6, 9, 9, 8, 8};
    EXPECT_EQ(N(1), N(space_pos_within(&p, &c, 0)));
}

// PW-3: radius -2 at the centre (r 0): 0; radius 7FFEh (r -8000h): 0; centre x 7FFFFFF0h, radius
// 20, px 7FFFFFF0h (the upper bound wraps negative): 0; px = cx - 10000h (the high word): 0.
UTEST(combat, PW_3_wraps)
{
    begin();
    EXPECT_EQ(N(0), N(within(1000, 1000, 1000, 1000, -2)));
    EXPECT_EQ(N(1), N(within(1000, 1000, 1000, 1000, -1)));
    EXPECT_EQ(N(0), N(within(1000, 1000, 1000, 1000, 0x7FFE)));
    EXPECT_EQ(N(1), N(within(1000, 1000, 1000, 1000, 0x7FFD)));
    EXPECT_EQ(N(0), N(within(0x7FFFFFF0, 0, 0x7FFFFFF0, 0, 20)));
    EXPECT_EQ(N(1), N(within(0x7FFFFFF0, 0, 0x7FFFFFF0, 0, 10)));
    EXPECT_EQ(N(0), N(within(1000 - 0x10000, 1000, 1000, 1000, 10)));
}

// PW-4 (AD-4): exactly 1 or 0, nothing written, the globals and the stream untouched.
UTEST(combat, PW_4_pure)
{
    begin();
    locals();
    SPACE_POS p = {5, 6, 1, 2, 3, 4};
    SPACE_POS c = {5, 6, 1, 2, 3, 4};
    SPACE_POS p0 = p;
    SPACE_POS c0 = c;
    EXPECT_EQ(N(1), N(space_pos_within(&p, &c, 3)));
    p.x = 100;
    p0.x = 100;
    EXPECT_EQ(N(0), N(space_pos_within(&p, &c, 3)));
    EXPECT_EQ(0, memcmp(&p, &p0, sizeof p));
    EXPECT_EQ(0, memcmp(&c, &c0, sizeof c));
    EXPECT_TRUE(marks_kept());
}

// ===================================================================================== the drawers

// A small arm of ours (enemy false) or the enemy's at index i: in-cell (x, y), speed 3, colour,
// its row y.
static SMALL_ARMS_SHOT *arm_at(bool enemy, int i, int32_t x, int32_t y, int16_t color, int16_t row)
{
    WorldDgroup *d = &g_world.dgroup;
    SMALL_ARMS_SHOT *a = enemy ? &d->enemy_small_arms[i] : &d->small_arms[i];
    memset(a, 0, sizeof *a);
    a->pos.x = x;
    a->pos.y = y;
    a->speed = 3;
    a->color = color;
    a->y = row;
    return a;
}

// SA-1: each drawer on its own array, the other's empty: shot 0 at (0, 500) in 21h on row 10 and
// shot 24 at (40, 500) in 22h on row 12 drawn at (88, 75) and (96, 77); the other drawer nothing.
UTEST(combat, SA_1_twins)
{
    for (int side = 0; side < 2; side++) {
        bool enemy = side == 1;
        begin();
        arm_at(enemy, 0, 0, 500, 0x21, 10);
        arm_at(enemy, 24, 40, 500, 0x22, 12);
        if (enemy) {
            small_arms_draw();
        } else {
            enemy_small_arms_draw();
        }
        EXPECT_EQ(N(0), N(drawn_count()));
        if (enemy) {
            enemy_small_arms_draw();
        } else {
            small_arms_draw();
        }
        EXPECT_EQ(N(2), N(drawn_count()));
        EXPECT_EQ(N(0x21), N(px(88, 75)));
        EXPECT_EQ(N(0x22), N(px(96, 77)));
        EXPECT_EQ(N(0), N(log_n));
    }
}

// The one pixel a drawer drew: its column (-1 none) for row y + 41h.
static int drawn_column(int row)
{
    int col = -1;
    for (int x = 0; x < W; x++) {
        if (px(x, row + 0x41) != CLEAR) {
            col = x;
        }
    }
    return drawn_count() == (col < 0 ? 0 : 1) ? col : -2;
}

// SA-2: at distance 1000 the speed is kept, at 1001 it becomes 0; drawn either way (column 88).
UTEST(combat, SA_2_range)
{
    static const struct {
        int32_t y;
        int16_t speed;
    } rows[2] = {{1000, 3}, {1001, 0}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        for (int side = 0; side < 2; side++) {
            begin();
            SMALL_ARMS_SHOT *a = arm_at(side == 1, 5, 0, rows[r].y, 0x23, 20);
            if (side == 1) {
                enemy_small_arms_draw();
            } else {
                small_arms_draw();
            }
            EXPECT_EQ(N(rows[r].speed), N(a->speed));
            EXPECT_EQ(N(88), N(drawn_column(20)));
        }
    }
}

// One of our small arms at (x, y) drawn: the column or -1.
static int column_of(int32_t x, int32_t y)
{
    begin();
    arm_at(false, 7, x, y, 0x24, 30);
    small_arms_draw();
    return drawn_column(30);
}

// SA-3: behind (0, -500) nothing; Z 0 at (500, 0) nothing; (0, 100) pushed (x 21: Z 2100) drawn at
// 88; (1, 5) pushed to x 81 (Z 405, X 81) drawn at 108.
UTEST(combat, SA_3_push)
{
    EXPECT_EQ(N(-1), N(column_of(0, -500)));
    EXPECT_EQ(N(-1), N(column_of(500, 0)));
    EXPECT_EQ(N(88), N(column_of(0, 100)));
    EXPECT_EQ(N(108), N(column_of(1, 5)));
    EXPECT_EQ(N(88), N(column_of(0, 1)));
}

// SA-4: Z 500 with X -405, -400, 395, 400: columns 7, 8, 167, 168, only 8 and 167 drawn.
UTEST(combat, SA_4_columns)
{
    EXPECT_EQ(N(-1), N(column_of(-405, 500)));
    EXPECT_EQ(N(8), N(column_of(-400, 500)));
    EXPECT_EQ(N(167), N(column_of(395, 500)));
    EXPECT_EQ(N(-1), N(column_of(400, 500)));
}

// SA-5: heading 380h, view 0 (a = 80h): the shot at (-1, 3) gives X 1, Z 3 (each product shifted
// apart), pushed by 131: column 121 (138 if the products were summed before the shift).
UTEST(combat, SA_5_products)
{
    begin();
    g_world.dgroup.ship_obj.heading = 0x380;
    arm_at(false, 0, -1, 3, 0x25, 40);
    small_arms_draw();
    EXPECT_EQ(N(121), N(drawn_column(40)));
    begin();
    g_world.dgroup.ship_obj.heading = 0x300;
    g_world.dgroup.ship_obj.view = 0x80;
    arm_at(true, 0, -1, 3, 0x25, 40);
    enemy_small_arms_draw();
    EXPECT_EQ(N(121), N(drawn_column(40)));
}

// SA-6: X 655, Z 1 (no push; the column would wrap to 52): not drawn (Z at most 165). The depth
// test's own boundary is not reachable with a column in view (CP_229 R-3: unpushed, Z near 165
// needs |X| of 365 or more, columns beyond A7h); Z 0 to 165 unpushed at X 400 none.
UTEST(combat, SA_6_depth)
{
    EXPECT_EQ(N(-1), N(column_of(655, 1)));
    EXPECT_EQ(N(-1), N(column_of(400, 165)));
}

// ===================================================================================== the panel

enum { BOX_COLOR = 0x94, TEXT_COLOR = 0xC0 };

// The region (x1, y1)-(x2, y2) as combat_panel_draw left it equals the box (bx1, by1)-(bx2, by2)
// filled in 94h on EEh with text shadowed at (tx, ty) in C0h (engine/text's rendering of the
// literal); the region is redrawn so for the comparison.
static bool region_is(int x1, int y1, int x2, int y2, RECT box, int16_t tx, int16_t ty,
                      const char *text)
{
    static uint8_t got[W * H];
    for (int y = y1; y <= y2; y++) {
        memcpy(got + y * W + x1, tgt->bits + y * W + x1, (size_t)(x2 - x1 + 1));
        memset(tgt->bits + y * W + x1, CLEAR, (size_t)(x2 - x1 + 1));
    }
    gfx_set_color(BOX_COLOR);
    gfx_fill_rect(&box);
    text_draw_shadowed(tx, ty, TEXT_COLOR, text);
    bool ok = true;
    for (int y = y1; ok && y <= y2; y++) {
        ok = memcmp(got + y * W + x1, tgt->bits + y * W + x1, (size_t)(x2 - x1 + 1)) == 0;
        if (!ok) {
            fprintf(stderr, "\"%s\": row %d differs\n", text, y);
        }
    }
    return ok;
}

// PD-1: speed 7, heading 0, 100h, 200h, 3FFh: both boxes 94h; "7" at (125h, 26h) and "0", "89",
// "179", "359" at (10Ch, 35h) in C0h; status_panel_redraw 1 (from 0); both boxes and the bars'
// area (110h, 3Bh)-(132h, 4Ah) marked dirty.
UTEST(combat, PD_1_numbers)
{
    static const struct {
        int16_t heading;
        const char *text;
    } rows[4] = {{0, "0"}, {0x100, "89"}, {0x200, "179"}, {0x3FF, "359"}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        g_sf3.status_panel_redraw = 0;
        g_world.dgroup.ship_obj.speed = 7;
        g_world.dgroup.ship_obj.heading = rows[r].heading;
        for (int i = 0; i < tgt->n_update; i++) {
            tgt->update[i].flag = 0;
        }
        combat_panel_draw();
        EXPECT_EQ(N(1), N(g_sf3.status_panel_redraw));
        EXPECT_EQ(N(BOX_COLOR), N(px(0x131, 0x2A)));
        EXPECT_EQ(N(BOX_COLOR), N(px(0x10A, 0x34)));
        EXPECT_EQ(N(BOX_COLOR), N(px(0x12F, 0x3B)));
        bool box1 = false;
        bool box2 = false;
        bool bars = false;
        for (int i = 0; i < tgt->n_update; i++) {
            const RECT *u = &tgt->update[i].r;
            if (tgt->update[i].flag == 0) {
                continue;
            }
            box1 = box1 || (u->x1 == 0x123 && u->y1 == 0x25 && u->x2 == 0x131 && u->y2 == 0x2A);
            box2 = box2 || (u->x1 == 0x10A && u->y1 == 0x34 && u->x2 == 0x12F && u->y2 == 0x3C);
            bars = bars || (u->x1 == 0x110 && u->y1 == 0x3B && u->x2 == 0x132 && u->y2 == 0x4A);
        }
        EXPECT_TRUE(box1);
        EXPECT_TRUE(box2);
        EXPECT_TRUE(bars);
        RECT speed_box = {0x123, 0x25, 0x131, 0x2A};
        EXPECT_TRUE(region_is(0x118, 0x20, 0x13F, 0x2F, speed_box, 0x125, 0x26, "7"));
        RECT heading_box = {0x10A, 0x34, 0x12F, 0x3C};
        EXPECT_TRUE(region_is(0x100, 0x30, 0x13F, 0x3B, heading_box, 0x10C, 0x35, rows[r].text));
    }
}

// A hull bar on row y as drawn: the fill's length from x 275 in colour (0 when 275 has the face
// colour: no fill).
static int bar_run(int y, uint8_t *color)
{
    *color = px(275, y);
    if (*color == (uint8_t)g_gui_color_face) {
        return 0;
    }
    int n = 0;
    while (275 + n < W && px(275 + n, y) == *color) {
        n++;
    }
    return n;
}

// PD-2: hull 50, 49, 0, -1, 3, 7, 200 of 100 and 20000 of 30000, ours (row 3Dh) and then the
// enemy's (43h): v 15 (green 2: 14 pixels 275-288), 14 (red 4: 13), 0, -1 and 0 (no fill), 2 (red:
// 1), 60 (green, to the target's edge: 45), -15 (the 32-bit wrap: no fill). The other bar at 100
// of 100 (v 30, green: 29). [DR-1.0.1 #252] LXRSH's sign: 7 of 9, a quotient 95,573 (odd,
// positive): v 23, green, 22 pixels; 17,477 of 1, hull x 30 << 12 wrapping to -2,147,393,536: v
// -524,266 (FFF80016h), red, the fill its low word 22: 21 pixels (the audit's CONST-293fbc40,
// MASK-0052dc5c, CONST-7df0f8d7: the fill for an odd positive, none for a negative, or bit 0).
UTEST(combat, PD_2_hull_bars)
{
    static const struct {
        int16_t hull, max;
        int run;
        uint8_t color;
    } rows[10] = {{50, 100, 14, 2}, {49, 100, 13, 4}, {0, 100, 0, 0},    {-1, 100, 0, 0},
                  {3, 100, 0, 0},   {7, 100, 1, 4},   {200, 100, 45, 2}, {20000, 30000, 0, 0},
                  {7, 9, 22, 2},    {17477, 1, 21, 4}};
    for (int side = 0; side < 2; side++) {
        for (size_t r = 0; r < COUNT(rows); r++) {
            begin();
            SHIP *ship = side == 0 ? &g_world.game.ship : &g_world.game.enemy;
            ship->hull = rows[r].hull;
            ship->hull_max = rows[r].max;
            combat_panel_draw();
            uint8_t c = 0;
            int run = bar_run(side == 0 ? 0x3D : 0x43, &c);
            EXPECT_EQ(N(rows[r].run), N(run));
            if (rows[r].run > 0) {
                EXPECT_EQ(N(rows[r].color), N(c));
            }
            run = bar_run(side == 0 ? 0x43 : 0x3D, &c);
            EXPECT_EQ(N(29), N(run));
            EXPECT_EQ(N(2), N(c));
        }
    }
}

// PD-3: the blink: weapon_blink_frame equal to frame_count kept; different and even kept;
// different in the high word only (10001h against 20001h) and odd: stored, the blink 0 to 1; the
// blink 4 on such a frame back to 0.
UTEST(combat, PD_3_blink)
{
    static const struct {
        int32_t blink_frame;
        uint32_t frame;
        uint8_t blink;
        int32_t want_frame;
        uint8_t want_blink;
    } rows[4] = {{0x20001, 0x20001, 0, 0x20001, 0},
                 {0x20001, 0x20002, 0, 0x20001, 0},
                 {0x10001, 0x20001, 0, 0x20001, 1},
                 {0x10001, 0x20001, 4, 0x20001, 0}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        g_sf3.weapon_blink_frame = rows[r].blink_frame;
        g_world.dgroup.frame_count = rows[r].frame;
        g_world.game.weapon_blink = rows[r].blink;
        combat_panel_draw();
        EXPECT_EQ(N(rows[r].want_frame), N(g_sf3.weapon_blink_frame));
        EXPECT_EQ(N(rows[r].want_blink), N(g_world.game.weapon_blink));
    }
}

// A weapon slot with id, charges and flags.
static void slot_set(int i, int16_t id, uint8_t charges, uint16_t flags)
{
    ITEM *it = &g_world.game.weapons[i];
    it->id = id;
    it->charges = charges;
    it->flags = flags;
}

// PD-4: weapons 0 broken (charges 0), 4 loading (bit 6 only), 5 loading (bit 7 only), 9 ready
// (both) with blink 3, 1 without an id (ready otherwise): the icons at (10Ch, 48h), (124h, 48h),
// (10Ch, 52h), (124h, 52h); nothing at (112h, 48h); no save-under record from them (the two of
// the radar and our icon only); saving 1 after.
UTEST(combat, PD_4_weapons)
{
    begin();
    slot_set(0, 5, 0, 0xC0);
    slot_set(1, 0, 1, 0xC0);
    slot_set(4, 5, 1, 0x40);
    slot_set(5, 5, 1, 0x80);
    slot_set(9, 5, 1, 0xC0);
    g_world.game.weapon_blink = 3;
    combat_panel_draw();
    EXPECT_EQ(N(C_BROKEN), N(px(0x10C, 0x48)));
    EXPECT_EQ(N(C_LOADING), N(px(0x124, 0x48)));
    EXPECT_EQ(N(C_LOADING), N(px(0x10C, 0x52)));
    EXPECT_EQ(N(C_READY + 3), N(px(0x124, 0x52)));
    EXPECT_EQ(N(CLEAR), N(px(0x112, 0x48)));
    EXPECT_EQ(N(2), N(tgt->n_erase));
    EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
}

// The radar's enemy at in-cell (x, y), heading h, in system square sys_x: the panel drawn.
static void radar_run(int32_t x, int32_t y, int16_t h, int32_t sys_x)
{
    begin();
    WorldDgroup *d = &g_world.dgroup;
    d->enemy_obj.pos.x = x;
    d->enemy_obj.pos.y = y;
    d->enemy_obj.heading = h;
    d->enemy_obj.pos.sys_x = sys_x;
    combat_panel_draw();
}

// PD-5: the enemy at (1230, -1600): icon 0 at (229, 71); at (-124, 0): x 218 (truncating; 217 by
// flooring); at (3999, 0) drawn at (251, 61), at (4000, 0) not; in another system square at
// (1230, -1600) drawn (the cells not compared); headings 3C0h, 3BFh, 40h, 3Fh: icons 0, 7, 1, 0.
UTEST(combat, PD_5_radar)
{
    radar_run(1230, -1600, 0, 0);
    EXPECT_EQ(N(C_ENEMY), N(px(229, 71)));
    radar_run(-124, 0, 0, 0);
    EXPECT_EQ(N(C_ENEMY), N(px(218, 61)));
    EXPECT_EQ(N(CLEAR), N(px(217, 61)));
    radar_run(3999, 0, 0, 0);
    EXPECT_EQ(N(C_ENEMY), N(px(251, 61)));
    radar_run(4000, 0, 0, 0);
    EXPECT_EQ(N(CLEAR), N(px(251, 61)));
    EXPECT_EQ(N(1), N(tgt->n_erase));
    radar_run(1230, -1600, 0, 5);
    EXPECT_EQ(N(C_ENEMY), N(px(229, 71)));
    static const struct {
        int16_t h;
        int k;
    } rows[4] = {{0x3C0, 0}, {0x3BF, 7}, {0x40, 1}, {0x3F, 0}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        radar_run(1230, -1600, rows[r].h, 0);
        EXPECT_EQ(N(C_ENEMY + rows[r].k), N(px(229, 71)));
    }
}

// PD-6: the old dot (100, 10) cleared in colour 0 at (100, 43); headings 0, 100h, 200h: the new
// dot in colour 2 at (221, 37), (254, 64), (221, 91), heading_dot (221, 4), (254, 31), (221, 58);
// headings 1E0h, 1DFh, 3E0h, 3DFh: our icon 4, 3, 0, 7 at (DBh, 3Dh). [DR-1.0.1 #252] The old
// dot's pixel among the marked rectangles.
UTEST(combat, PD_6_dot_and_icon)
{
    static const struct {
        int16_t h;
        int x, y;
    } rows[3] = {{0, 221, 4}, {0x100, 254, 31}, {0x200, 221, 58}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        g_world.dgroup.enemy_obj.pos.x = 30000; // the radar's icon off
        g_world.heading_dot.x = 100;
        g_world.heading_dot.y = 10;
        g_world.dgroup.ship_obj.heading = rows[r].h;
        for (int i = 0; i < tgt->n_update; i++) {
            tgt->update[i].flag = 0;
        }
        combat_panel_draw();
        EXPECT_EQ(N(0), N(px(100, 43)));
        EXPECT_EQ(N(2), N(px(rows[r].x, rows[r].y + 0x21)));
        // [DR-1.0.1 #252] The old dot's pixel marked (the audit's DEL-681aa52b).
        bool old_marked = false;
        for (int i = 0; i < tgt->n_update; i++) {
            const RECT *u = &tgt->update[i].r;
            old_marked = old_marked || (tgt->update[i].flag != 0 && u->x1 <= 100 && u->x2 >= 100 &&
                                        u->y1 <= 43 && u->y2 >= 43);
        }
        EXPECT_TRUE(old_marked);
        EXPECT_EQ(N(rows[r].x), N(g_world.heading_dot.x));
        EXPECT_EQ(N(rows[r].y), N(g_world.heading_dot.y));
    }
    static const struct {
        int16_t h;
        int k;
    } icons[4] = {{0x1E0, 4}, {0x1DF, 3}, {0x3E0, 0}, {0x3DF, 7}};
    for (size_t r = 0; r < COUNT(icons); r++) {
        begin();
        g_world.dgroup.enemy_obj.pos.x = 30000;
        g_world.dgroup.ship_obj.heading = icons[r].h;
        combat_panel_draw();
        EXPECT_EQ(N(C_OWN + icons[r].k), N(px(0xDB, 0x3D)));
    }
}

// PD-7 (TA-1.0.1.8 AD-18): one save-under record in place (an icon drawn with saving on): the
// enemy within 4000 adds two (the radar's and our icon), beyond adds one; saving 1 after.
UTEST(combat, PD_7_records)
{
    static const struct {
        int32_t x;
        int added;
    } rows[2] = {{100, 2}, {5000, 1}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        g_drawbuf_erase_enabled = 1;
        msh_draw(g_sf3.icon_own_ship[1], 10, 10);
        ASSERT_EQ(N(1), N(tgt->n_erase));
        g_world.dgroup.enemy_obj.pos.x = rows[r].x;
        combat_panel_draw();
        EXPECT_EQ(N(1 + rows[r].added), N(tgt->n_erase));
        EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
    }
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// PD-8 (TA-1.0.1.8 AD-18; sandbox): the sixteen icons the radar and our icon draw, WA0-WA7 and
// GA0-GA7, each at most 36 bytes (width x height), so the frame's three records stay within 716
// of the 1,024 bytes with C6's 644.
UTEST(combat, PD_8_icon_sizes)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's WA and GA icons");
    }
    begin();
    files_reset();
    files_set_places(NULL);
    ASSERT_TRUE(content_set_installation(game_dir()));
    static const char *const stems[2] = {"wa", "ga"};
    for (int s = 0; s < 2; s++) {
        for (int i = 0; i < 8; i++) {
            char name[8];
            snprintf(name, sizeof name, "%s%d", stems[s], i);
            uint8_t *img = msh_load(name);
            ASSERT_TRUE(img != NULL);
            int w = img[4] | (img[5] << 8);
            int h = img[6] | (img[7] << 8);
            EXPECT_GT(N(w), N(0));
            EXPECT_GT(N(h), N(0));
            EXPECT_LE(N(w * h), N(36));
            mem_free_wrapper(img, NULL);
        }
    }
}

// ======================================================================= [DR-1.0.1 #230] the
// orders

static World want_w;

// The World now, as the row's expectation to edit.
static void want_now(void) { memcpy(&want_w, &g_world, sizeof want_w); }

// The World as want_w has it, byte for byte (the first difference on stderr).
static bool world_is(const char *row)
{
    const uint8_t *a = (const uint8_t *)&want_w;
    const uint8_t *b = (const uint8_t *)&g_world;
    for (size_t i = 0; i < sizeof want_w; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "%s: the World differs at byte %zu (want %02X, got %02X)\n", row, i,
                    a[i], b[i]);
            return false;
        }
    }
    return true;
}

// The log exactly want's n entries in order, each line in 14h (the whole log on stderr if not).
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0 &&
             (strncmp(want[i], "line: ", 6) != 0 || log_colors[i] == 0x14);
    }
    if (!ok) {
        fprintf(stderr, "log (%zu):\n", log_n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %s [%d]\n", log_names[i], log_colors[i]);
        }
    }
    return ok;
}

#define LOG_IS(w) log_is((w), COUNT(w))
#define SEED_OF(w) seed_for((w), COUNT(w))
#define DRAWS(from, n) EXPECT_EQ(N(seed_after((from), (n))), N(g_rand.seed))

static const char L_SORRY[] = "line: SORRY, CAP'N, NO WEAPONS READY.";
static const char L_AWAY[] = "line: WEAPONS AWAY, CAP'N.";
static const char L_ONE[] = "line: ONE SMALL ARMS AWAY, CAP'N.";
static const char L_HIT1[] = "line: 1 ENEMY CREW HIT BY SMALL ARMS.";
static const char L_NO_CREW[] = "line: NO CREW AVAILABLE TO GRAPPLE.";
static const char L_BUSY[] = "line: CREW BUSY PUTTING OUT FIRE!";
static const char L_FAR[] = "line: TOO FAR AWAY TO GRAPPLE, CAP'N.";
static const char L_GRAPPLED[] = "line: GRAPPLED!!";
static const char L_FAILED[] = "line: GRAPPLING ATTEMPT FAILED, CAP'N.";

// FIRE on seed, the log emptied first.
static void fire_run(uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    fire_weapons();
}

// GRAPPLE on seed, the log emptied first.
static void grapple_run(uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    grapple_enemy();
}

// The want's start of the fight without a draw (hostility kept): tactic 0, the combat song,
// fight_started.
static void want_started(void)
{
    want_w.game.enemy_tactic = 0;
    want_w.dgroup.travel_song = 2;
    want_w.game.fight_started = 1;
}

// ========================================================================== fire_weapons

// FW-1 (CP_230 F-1): no weapon. Tactic 6: only enemy_tactic_time 12345h, the line, no draw; tactics
// 5 and 7 with the song 0 and hostility 65: tactic 0, song 2, hostility 66 + roll(1, 30),
// fight_started, one draw; hostility 66 kept, no draw.
UTEST(combat, FW_1_start)
{
    static const char *const sorry[1] = {L_SORRY};
    begin();
    orders_base();
    g_world.game.enemy_tactic = 6;
    g_world.game.hostility = 10;
    g_world.dgroup.travel_song = 0;
    want_now();
    want_w.game.enemy_tactic_time = 0x12345;
    fire_run(SEED);
    EXPECT_TRUE(world_is("FW-1 tactic 6"));
    EXPECT_TRUE(LOG_IS(sorry));
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] CB-1: no start, no stop
    DRAWS(SEED, 0);
    static const uint8_t tactics[2] = {5, 7};
    for (size_t t = 0; t < COUNT(tactics); t++) {
        begin();
        orders_base();
        g_world.game.enemy_tactic = tactics[t];
        g_world.game.hostility = 65;
        g_world.dgroup.travel_song = 0;
        want_now();
        want_started();
        want_w.game.hostility = (int16_t)(66 + roll_at(SEED, 1, 30));
        want_w.game.enemy_tactic_time = 0x12345;
        fire_run(SEED);
        EXPECT_TRUE(world_is("FW-1 start"));
        EXPECT_TRUE(LOG_IS(sorry));
        EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375] CB-1: from song 0
        DRAWS(SEED, 1);
    }
    // [DR-1.0.1 #375] CB-1: tactic 5 with the combat song already: the start, no stop.
    begin();
    orders_base();
    g_world.game.enemy_tactic = 5;
    fire_run(SEED);
    EXPECT_EQ(N(1), N(g_world.game.fight_started));
    EXPECT_EQ(N(2), N(g_world.dgroup.travel_song));
    EXPECT_STREQ("", rec_text());
    begin();
    orders_base();
    g_world.game.hostility = 66;
    want_now();
    want_started();
    want_w.game.enemy_tactic_time = 0x12345;
    fire_run(SEED);
    EXPECT_TRUE(world_is("FW-1 66"));
    EXPECT_TRUE(LOG_IS(sorry));
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] CB-1: song 2, no stop
    DRAWS(SEED, 0);
}

// [DR-1.0.1 #375] CB-2, CB-3 (CP_375 §4): song 2. Weapons 0 and 1 ready with the effects on: one
// sound 4 for the volley; off: none. No weapon ready with the effects on: none.
UTEST(combat, CB_2_fire_sound)
{
    static const uint8_t sound[2] = {1, 0};
    static const char *const calls[2] = {"sound 4", ""};
    for (int s = 0; s < 2; s++) {
        begin();
        orders_base();
        ready(0);
        ready(1);
        g_prefs.sound = sound[s];
        fire_run(SEED);
        EXPECT_EQ(N(16), N(g_world.dgroup.shots[1].speed));
        EXPECT_STREQ(calls[s], rec_text());
    }
    begin();
    orders_base();
    g_prefs.sound = 1;
    fire_run(SEED);
    static const char *const sorry[1] = {L_SORRY};
    EXPECT_TRUE(LOG_IS(sorry));
    EXPECT_STREQ("", rec_text());
}

// FW-2 (CP_230 F-2): weapons 0-9 ready but for a fault: 1 group 1, 2 group 3 (arc 2), 3 id 0, 4
// charges 0, 5 flags 80h, 6 40h, 7 140h; 0 group 0, 8 and 9 group 2 fire into shots 0, 1, 2 (their
// slots' lobs), the others' flags and fire times kept. Three hits.
UTEST(combat, FW_2_walk)
{
    static const Roll hits[3] = {{1, 20, 5, 19}, {2, 20, 5, 19}, {3, 20, 5, 19}};
    uint32_t seed = SEED_OF(hits);
    ASSERT_NE(N(0), N(seed));
    begin();
    orders_base();
    SF3_GAME *g = &g_world.game;
    for (int i = 0; i < 10; i++) {
        ready(i);
        g->weapons[i].fired_sec = 7;
        g->weapons[i].fired_min = 8;
    }
    g->ship.slots[1].group = 1;
    g->ship.slots[2].group = 3;
    g->weapons[3].id = 0;
    g->weapons[4].charges = 0;
    g->weapons[5].flags = 0x80;
    g->weapons[6].flags = 0x40;
    g->weapons[7].flags = 0x140;
    g->ship.slots[8].group = 2;
    g->ship.slots[9].group = 2;
    fire_run(seed);
    WorldDgroup *d = &g_world.dgroup;
    static const int16_t by[3] = {0, 8, 9};
    for (int j = 0; j < 3; j++) {
        EXPECT_EQ(N(16), N(d->shots[j].speed));
        EXPECT_EQ(N(by[j]), N(d->shots[j].unknown_24));
        EXPECT_EQ(N(0x30 + j), N(d->shots[j].frame));
        ITEM *it = &g->weapons[by[j]];
        EXPECT_EQ(N(0x40), N(it->flags));
        EXPECT_EQ(N(-121), N(it->fired_sec));
        EXPECT_EQ(N(0x3B), N(it->fired_min));
    }
    for (int j = 3; j < 10; j++) {
        EXPECT_EQ(N(0), N(d->shots[j].speed));
    }
    static const uint16_t kept[7] = {0xC0, 0xC0, 0xC0, 0xC0, 0x80, 0x40, 0x140};
    for (int i = 1; i <= 7; i++) {
        EXPECT_EQ(N(kept[i - 1]), N(g->weapons[i].flags));
        EXPECT_EQ(N(7), N(g->weapons[i].fired_sec));
        EXPECT_EQ(N(8), N(g->weapons[i].fired_min));
    }
    static const char *const away[1] = {L_AWAY};
    EXPECT_TRUE(LOG_IS(away));
    DRAWS(seed, 3);
}

// A flying shot i: speed 4, heading 0, at in-cell (0, y).
static void flying(int i, int32_t y)
{
    SPACE_OBJECT *o = &g_world.dgroup.shots[i];
    o->speed = 4;
    o->heading = 0;
    o->pos.y = y;
}

// FW-3 (CP_230 F-2, F-5): weapon 5 alone, a hit. Shots 0, 1 flying, 2 free: into shot 2 (slot 2),
// unmoved, resting shot 5 not moved; all ten flying: into shot 5 (dist 99 to 0), moved a step (y +
// 17); only shot 9 free: into shot 9 (slot 9), unmoved, flying shot 5 moved a step (y + 5).
UTEST(combat, FW_3_free_slot)
{
    static const Roll hit[1] = {{1, 20, 5, 19}};
    uint32_t seed = SEED_OF(hit);
    ASSERT_NE(N(0), N(seed));
    WorldDgroup *d = &g_world.dgroup;
    begin();
    orders_base();
    ready(5);
    flying(0, 0);
    flying(1, 0);
    d->shots[5].pos.x = 7;
    d->shots[5].pos.y = 7;
    fire_run(seed);
    EXPECT_EQ(N(988), N(d->shots[2].pos.x));
    EXPECT_EQ(N(-1978), N(d->shots[2].pos.y));
    EXPECT_EQ(N(5), N(d->shots[2].unknown_24));
    EXPECT_EQ(N(0x32), N(d->shots[2].frame));
    EXPECT_EQ(N(7), N(d->shots[5].pos.x));
    EXPECT_EQ(N(7), N(d->shots[5].pos.y));
    EXPECT_EQ(N(0), N(d->shots[0].pos.y));
    EXPECT_EQ(N(0), N(d->shots[1].pos.y));
    DRAWS(seed, 1);
    begin();
    orders_base();
    ready(5);
    for (int i = 0; i < 10; i++) {
        flying(i, 0);
    }
    d->shot_dist[5] = 99;
    fire_run(seed);
    EXPECT_EQ(N(0), N(d->shot_dist[5]));
    EXPECT_EQ(N(985), N(d->shots[5].pos.x));
    EXPECT_EQ(N(-1958), N(d->shots[5].pos.y));
    EXPECT_EQ(N(16), N(d->shots[5].speed));
    EXPECT_EQ(N(0), N(d->shots[4].pos.y));
    EXPECT_EQ(N(0), N(d->shots[6].pos.y));
    DRAWS(seed, 1);
    begin();
    orders_base();
    ready(5);
    for (int i = 0; i < 9; i++) {
        flying(i, 0);
    }
    fire_run(seed);
    EXPECT_EQ(N(981), N(d->shots[9].pos.x));
    EXPECT_EQ(N(-1971), N(d->shots[9].pos.y));
    EXPECT_EQ(N(5), N(d->shots[9].unknown_24));
    EXPECT_EQ(N(0x39), N(d->shots[9].frame));
    EXPECT_EQ(N(5), N(d->shots[5].pos.y));
    EXPECT_EQ(N(4), N(d->shots[5].speed));
    DRAWS(seed, 1);
}

// FW-4 (CP_230 F-3; GD §13): weapon 3 into shot 0 (j 0, i 3), a hit; slot 0 at (-40, 25); shot 0
// preset (dist 1234, spelljamming 3, alt 9, view 300h, active 1); our heading 380h, view 300h: shot
// 0 exactly F-3's record from slot 0 (heading 680h unmasked, frame 30h, unknown_24 3, active 0),
// not moved; shot 3 untouched; the weapon's bookkeeping; the start without a draw.
UTEST(combat, FW_4_record)
{
    static const Roll hit[1] = {{1, 20, 5, 18}};
    uint32_t seed = SEED_OF(hit);
    ASSERT_NE(N(0), N(seed));
    begin();
    orders_base();
    WorldDgroup *d = &g_world.dgroup;
    ready(3);
    g_world.game.ship.slots[0].x = -40;
    g_world.game.ship.slots[0].y = 25;
    d->shot_dist[0] = 1234;
    d->shots[0].spelljamming = 3;
    d->shots[0].alt = 9;
    d->shots[0].view = 0x300;
    d->shots[0].active = 1;
    d->ship_obj.heading = 0x380;
    d->ship_obj.view = 0x300;
    want_now();
    SPACE_OBJECT *w0 = &want_w.dgroup.shots[0];
    w0->pos = d->ship_obj.pos;
    w0->pos.x = 960;
    w0->pos.y = -1975;
    w0->spelljamming = 0;
    w0->unknown_20 = 2;
    w0->alt = 0;
    w0->view = 0;
    w0->size = 1400;
    w0->kind = 5;
    w0->frame = 0x30;
    w0->heading = 0x680;
    w0->speed = 16;
    w0->unknown_24 = 3;
    w0->active = 0;
    want_w.dgroup.shot_dist[0] = 0;
    want_w.game.weapons[3].flags = 0x40;
    want_w.game.weapons[3].fired_sec = -121;
    want_w.game.weapons[3].fired_min = 0x3B;
    want_w.game.fight_started = 1;
    want_w.game.enemy_tactic_time = 0x12345;
    fire_run(seed);
    EXPECT_TRUE(world_is("FW-4"));
    static const char *const away[1] = {L_AWAY};
    EXPECT_TRUE(LOG_IS(away));
    DRAWS(seed, 1);
}

// FW-5: weapon 0 into shot 0 (j = i), a hit, heading 0: moved once (y + 17).
UTEST(combat, FW_5_moved)
{
    static const Roll hit[1] = {{1, 20, 5, 19}};
    uint32_t seed = SEED_OF(hit);
    ASSERT_NE(N(0), N(seed));
    begin();
    orders_base();
    ready(0);
    fire_run(seed);
    EXPECT_EQ(N(990), N(g_world.dgroup.shots[0].pos.x));
    EXPECT_EQ(N(-1963), N(g_world.dgroup.shots[0].pos.y));
    EXPECT_EQ(N(0), N(g_world.dgroup.shots[0].active));
    DRAWS(seed, 1);
}

// FW-6 (CP_230 F-5, GD:RL-1): shot 0 flying (speed 4, heading 0), weapon 0 ready: the new shot in
// 1, unmoved (slot 1's place); shot 0, the weapon's index, one step on (y + 5).
UTEST(combat, FW_6_moved_by_weapon)
{
    static const Roll hit[1] = {{1, 20, 5, 19}};
    uint32_t seed = SEED_OF(hit);
    ASSERT_NE(N(0), N(seed));
    begin();
    orders_base();
    ready(0);
    flying(0, -2000);
    fire_run(seed);
    WorldDgroup *d = &g_world.dgroup;
    EXPECT_EQ(N(989), N(d->shots[1].pos.x));
    EXPECT_EQ(N(-1979), N(d->shots[1].pos.y));
    EXPECT_EQ(N(0), N(d->shots[1].unknown_24));
    EXPECT_EQ(N(-1995), N(d->shots[0].pos.y));
    EXPECT_EQ(N(4), N(d->shots[0].speed));
    DRAWS(seed, 1);
}

// One shot of weapon 3 into shot 0 (active preset 1) on d20 r: active after; the draws checked
// (a miss 3, a hit 1).
static int fw_shot(int16_t r, bool hit, const char *row)
{
    Roll want[1] = {{1, 20, r, r}};
    uint32_t seed = seed_for(want, 1);
    if (seed == 0) {
        fprintf(stderr, "%s: no seed\n", row);
        return -1;
    }
    g_world.dgroup.shots[0].active = 1;
    fire_run(seed);
    bool ok = g_rand.seed == seed_after(seed, hit ? 1 : 3);
    if (!ok) {
        fprintf(stderr, "%s: the draws differ\n", row);
        return -1;
    }
    return g_world.dgroup.shots[0].active;
}

// FW-7 (CP_230 F-4, F-5): the hit number N by mode (slot 0's), distance, netting, ship_hit and the
// enemy's speed; each row at d20 N - 1 a miss (active kept 1) and N a hit (active 0); N <= 0: 0
// misses, 1 hits.
UTEST(combat, FW_7_hit_number)
{
    static const struct {
        int32_t mode, dist, options, ship_hit, enemy_speed, n;
    } rows[22] = {
        {0, 600, 0, 12, 2, 5},    {1, 600, 0, 12, 2, 6},   {1, 600, 8, 12, 2, 9},
        {1, 600, 0x10, 12, 2, 6}, {0, 1201, 0, 12, 2, 10}, {1, 1201, 0, 12, 2, 16},
        {0, 1200, 0, 12, 2, 6},   {0, 801, 0, 12, 2, 6},   {1, 801, 0, 12, 2, 8},
        {0, 800, 0, 12, 2, 5},    {0, 399, 0, 12, 2, 3},   {0, 400, 0, 12, 2, 5},
        {0, 199, 0, 12, 2, 0},    {0, 199, 0, 12, 0, -3},  {0, 199, 0, 12, -1, 0},
        {0, 200, 0, 12, 2, 3},    {3, 600, 0, 12, 2, 15},  {3, 600, 0, 6, 2, 9},
        {3, 600, 0, 4, 2, 7},     {3, 600, 0, 3, 2, 7},    {2, 600, 0, 12, 2, 5},
        {4, 600, 0, 12, 2, 5},
    };
    for (size_t r = 0; r < COUNT(rows); r++) {
        for (int k = 0; k < 2; k++) {
            begin();
            orders_base();
            ready(3)->ship_hit = (int8_t)rows[r].ship_hit;
            g_world.game.ship.slots[0].mode = (uint8_t)rows[r].mode;
            g_world.dgroup.enemy_dist = rows[r].dist;
            g_world.game.enemy.options = (uint8_t)rows[r].options;
            g_world.dgroup.enemy_obj.speed = (int16_t)rows[r].enemy_speed;
            int16_t n = (int16_t)rows[r].n;
            int16_t d20 = (int16_t)(n <= 0 ? k : n - 1 + k);
            char row[64];
            snprintf(row, sizeof row, "FW-7 row %zu d20 %d", r, d20);
            EXPECT_EQ(N(k == 0 ? 1 : 0), N(fw_shot(d20, k == 1, row)));
        }
    }
}

// FW-8 (CP_230 F-4): exactness, each row's d20 pair (miss, hit).
UTEST(combat, FW_8_exact)
{
    static const int16_t pairs[7][2] = {{5, 6},   {9, 10}, {9, 10}, {4, 5},
                                        {18, 19}, {0, 1},  {18, 19}};
    for (int r = 0; r < 7; r++) {
        for (int k = 0; k < 2; k++) {
            begin();
            orders_base();
            ITEM *it = ready(3);
            SF3_GAME *g = &g_world.game;
            switch (r) {
            case 0: // slot 0's mode 1, slot 3's 0: j's mode, N 6 (not 5)
                g->ship.slots[0].mode = 1;
                break;
            case 1: // dist 10000h + 600: beyond range[2], N 10
                g_world.dgroup.enemy_dist = 0x10000 + 600;
                break;
            case 2: // ranges -5, -3, -1 at dist 0 (sign-extended): N 10
                it->range[0] = -5;
                it->range[1] = -3;
                it->range[2] = -1;
                g_world.dgroup.enemy_dist = 0;
                break;
            case 3: // range[0] -3 at dist -2, ranges 100, 200: the shift gives -2: N 5
                it->range[0] = -3;
                it->range[1] = 100;
                it->range[2] = 200;
                g_world.dgroup.enemy_dist = -2;
                break;
            case 4: // gunnery F0h unsigned: N 244
                g->enemy.gunnery = 0xF0;
                break;
            case 5: // enemy_crew_ac FBh signed, mode 1: N -3
                g->enemy_crew_ac = -5;
                g->ship.slots[0].mode = 1;
                break;
            default: // ship_hit 32: N 25
                it->ship_hit = 32;
                break;
            }
            char row[64];
            snprintf(row, sizeof row, "FW-8 row %d", r);
            EXPECT_EQ(N(k == 0 ? 1 : 0), N(fw_shot(pairs[r][k], k == 1, row)));
        }
    }
}

// FW-9 (CP_230 F-5): a miss with the side roll 49 (minus) and 50 (plus), our heading 10 (weapon 3
// into shot 0): (10 -/+ (35 + roll(2, 40))) & 3FFh; active kept.
UTEST(combat, FW_9_miss_turn)
{
    static const int32_t sides[2] = {49, 50};
    for (int s = 0; s < 2; s++) {
        Roll want[2] = {{1, 20, 0, 0}, {3, 100, sides[s], sides[s]}};
        uint32_t seed = seed_for(want, 2);
        ASSERT_NE(N(0), N(seed));
        begin();
        orders_base();
        ready(3);
        g_world.dgroup.ship_obj.heading = 10;
        g_world.dgroup.shots[0].active = 1;
        fire_run(seed);
        int32_t turn = 35 + roll_at(seed, 2, 40);
        int32_t h = s == 0 ? 10 - turn : 10 + turn;
        EXPECT_EQ(N(h & 0x3FF), N(g_world.dgroup.shots[0].heading));
        EXPECT_EQ(N(1), N(g_world.dgroup.shots[0].active));
        DRAWS(seed, 3);
    }
}

// FW-10 (CP_230 F-5): weapon 3 with flags C1h, a hit and a miss: flags 41h, fired_sec -121 (87h),
// fired_min 3Bh; weapon 4 (loading) untouched.
UTEST(combat, FW_10_bookkeeping)
{
    static const int32_t d20s[2] = {10, 0};
    for (int k = 0; k < 2; k++) {
        Roll want[1] = {{1, 20, d20s[k], d20s[k]}};
        uint32_t seed = seed_for(want, 1);
        ASSERT_NE(N(0), N(seed));
        begin();
        orders_base();
        ready(3)->flags = 0xC1;
        ITEM *w4 = ready(4);
        w4->flags = 0x40;
        w4->fired_sec = 7;
        w4->fired_min = 8;
        fire_run(seed);
        ITEM *w3 = &g_world.game.weapons[3];
        EXPECT_EQ(N(0x41), N(w3->flags));
        EXPECT_EQ(N(-121), N(w3->fired_sec));
        EXPECT_EQ(N(0x3B), N(w3->fired_min));
        EXPECT_EQ(N(0x40), N(w4->flags));
        EXPECT_EQ(N(7), N(w4->fired_sec));
        EXPECT_EQ(N(8), N(w4->fired_min));
        DRAWS(seed, k == 0 ? 1 : 3);
    }
}

// FW-11 (CP_230 F-6): the gate with one spare member against the citadel (three draws), the arms'
// clock preset 11h:22h. Each of ready, fire, on, ram_order and the distance off and on.
UTEST(combat, FW_11_gate)
{
    enum { F_READY, F_FIRE, F_ON, F_RAM, F_DIST };
    static const struct {
        int field;
        int32_t value;
        bool on;
    } rows[13] = {{F_READY, 0, false},     {F_READY, 1, true},    {F_FIRE, 1, false},
                  {F_FIRE, -1, false},     {F_FIRE, 0, true},     {F_ON, 0, false},
                  {F_ON, 1, true},         {F_RAM, 1, false},     {F_RAM, 2, false},
                  {F_RAM, 0, true},        {F_DIST, 1000, false}, {F_DIST, 999, true},
                  {F_DIST, 0x10005, false}};
    for (size_t r = 0; r <= COUNT(rows); r++) {
        begin();
        orders_base();
        arms_due();
        SF3_GAME *g = &g_world.game;
        WorldDgroup *d = &g_world.dgroup;
        g_party.spare_crew = 1;
        d->enemy_obj.kind = 6;
        g->small_arms_minute = 0x11;
        g->small_arms_second = 0x22;
        bool on = true;
        if (r == COUNT(rows)) {
            d->enemy_dist = -1; // the last row: dist -1 on
        } else {
            on = rows[r].on;
            int32_t v = rows[r].value;
            switch (rows[r].field) {
            case F_READY:
                g->small_arms_ready = (uint8_t)v;
                break;
            case F_FIRE:
                g->fire = (int8_t)v;
                break;
            case F_ON:
                g->small_arms_on = (uint8_t)v;
                break;
            case F_RAM:
                g->ram_order = (uint8_t)v;
                break;
            default:
                d->enemy_dist = v;
                break;
            }
        }
        uint8_t ready_before = g->small_arms_ready;
        fire_run(SEED);
        EXPECT_EQ(N(on ? 12 : 0), N(d->small_arms[0].speed));
        EXPECT_EQ(N(on ? 0 : ready_before), N(g->small_arms_ready));
        EXPECT_EQ(N(on ? 0x3B : 0x11), N(g->small_arms_minute));
        EXPECT_EQ(N(on ? 0x87 : 0x22), N(g->small_arms_second));
        static const char *const one[1] = {L_ONE};
        static const char *const sorry[1] = {L_SORRY};
        EXPECT_TRUE(on ? LOG_IS(one) : LOG_IS(sorry));
        DRAWS(SEED, on ? 3 : 0);
    }
}

// FW-12 (CP_230 F-7): spare 0: no arm, the clock still stored; spare 3 with arm 1 flying: arms 0
// and 2 (arm 2 from draws 4-6); spare 24, 25, 26 against the citadel: 24, 25, 25 placed, arm 24's
// record from draws 73-75.
UTEST(combat, FW_12_volley)
{
    WorldDgroup *d = &g_world.dgroup;
    begin();
    orders_base();
    arms_due();
    g_party.spare_crew = 0;
    fire_run(SEED);
    EXPECT_EQ(N(0), N(d->small_arms[0].speed));
    EXPECT_EQ(N(0), N(g_world.game.small_arms_ready));
    EXPECT_EQ(N(0x3B), N(g_world.game.small_arms_minute));
    EXPECT_EQ(N(0x87), N(g_world.game.small_arms_second));
    static const char *const sorry[1] = {L_SORRY};
    EXPECT_TRUE(LOG_IS(sorry));
    DRAWS(SEED, 0);
    begin();
    orders_base();
    arms_due();
    d->enemy_obj.kind = 6;
    d->small_arms[1].speed = 5;
    d->small_arms[1].pos.x = 77;
    fire_run(SEED);
    EXPECT_EQ(N(12), N(d->small_arms[0].speed));
    EXPECT_EQ(N(5), N(d->small_arms[1].speed));
    EXPECT_EQ(N(77), N(d->small_arms[1].pos.x));
    EXPECT_EQ(N(12), N(d->small_arms[2].speed));
    EXPECT_EQ(N(1000 + roll_at(SEED, 4, 20) - 10), N(d->small_arms[2].pos.x));
    EXPECT_EQ(N(-2000 + roll_at(SEED, 5, 20) - 10), N(d->small_arms[2].pos.y));
    EXPECT_EQ(N(16 + roll_at(SEED, 6, 16)), N(d->small_arms[2].color));
    static const char *const two[1] = {"line: 2 SMALL ARMS AWAY, Cap'n"};
    EXPECT_TRUE(LOG_IS(two));
    DRAWS(SEED, 6);
    static const int16_t spares[3] = {24, 25, 26};
    for (int s = 0; s < 3; s++) {
        begin();
        orders_base();
        arms_due();
        d->enemy_obj.kind = 6;
        g_party.spare_crew = spares[s];
        fire_run(SEED);
        int placed = s == 0 ? 24 : 25;
        for (int i = 0; i < 25; i++) {
            EXPECT_EQ(N(i < placed ? 12 : 0), N(d->small_arms[i].speed));
        }
        if (placed == 25) {
            EXPECT_EQ(N(1000 + roll_at(SEED, 73, 20) - 10), N(d->small_arms[24].pos.x));
            EXPECT_EQ(N(-2000 + roll_at(SEED, 74, 20) - 10), N(d->small_arms[24].pos.y));
            EXPECT_EQ(N(16 + roll_at(SEED, 75, 16)), N(d->small_arms[24].color));
        }
        char line[64];
        snprintf(line, sizeof line, "line: %d SMALL ARMS AWAY, Cap'n", placed);
        const char *want[1] = {line};
        EXPECT_TRUE(log_is(want, 1));
        DRAWS(SEED, placed * 3);
    }
}

// FW-13 (CP_230 F-7): an arm's record: our x -5, heading 380h, view 300h, arm 0 preset
// spelljamming 3; view_last_yoffset 44, 45, 46, -3 give y_end 44, 45, 45, -3.
UTEST(combat, FW_13_arm_record)
{
    static const int16_t offs[4][2] = {{44, 44}, {45, 45}, {46, 45}, {-3, -3}};
    for (int r = 0; r < 4; r++) {
        begin();
        orders_base();
        arms_due();
        WorldDgroup *d = &g_world.dgroup;
        g_party.spare_crew = 1;
        d->enemy_obj.kind = 6;
        d->ship_obj.pos.x = -5;
        d->ship_obj.heading = 0x380;
        d->ship_obj.view = 0x300;
        d->view_last_yoffset = offs[r][0];
        d->small_arms[0].spelljamming = 3;
        fire_run(SEED);
        SMALL_ARMS_SHOT *a = &d->small_arms[0];
        EXPECT_EQ(N(-5 + roll_at(SEED, 1, 20) - 10), N(a->pos.x));
        EXPECT_EQ(N(-2000 + roll_at(SEED, 2, 20) - 10), N(a->pos.y));
        EXPECT_EQ(N(3), N(a->pos.cell_x));
        EXPECT_EQ(N(4), N(a->pos.cell_y));
        EXPECT_EQ(N(5), N(a->pos.sys_x));
        EXPECT_EQ(N(6), N(a->pos.sys_y));
        EXPECT_EQ(N(16 + roll_at(SEED, 3, 16)), N(a->color));
        EXPECT_EQ(N(12), N(a->speed));
        EXPECT_EQ(N(0), N(a->spelljamming));
        EXPECT_EQ(N(0x280), N(a->heading));
        EXPECT_EQ(N(0x44), N(a->y));
        EXPECT_EQ(N(offs[r][1]), N(a->y_end));
        DRAWS(SEED, 3);
    }
}

// FW-14 (CP_230 F-8; GD §13: inverted): one member against a ship, its d20 at draw 4; n from attack
// and the AC: 12/2 n 8 (7 misses, 8 and 19 hit), 5/2 (-3: n 2), 8/2 (0: n 2), 9/2 (1: n 2), 10/2
// (2: n 4), 30/0 (20: n 40, 18 misses, 19 hits). A hit on a living member: 6 draws and the line.
UTEST(combat, FW_14_arms_hit)
{
    static const struct {
        int8_t attack, ac;
        int16_t d20;
        bool hit;
    } rows[13] = {{12, 2, 7, false}, {12, 2, 8, true},  {12, 2, 19, true}, {5, 2, 1, false},
                  {5, 2, 2, true},   {8, 2, 1, false},  {8, 2, 2, true},   {9, 2, 1, false},
                  {9, 2, 2, true},   {10, 2, 3, false}, {10, 2, 4, true},  {30, 0, 18, false},
                  {30, 0, 19, true}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        Roll want[1] = {{4, 20, rows[r].d20, rows[r].d20}};
        uint32_t seed = seed_for(want, 1);
        ASSERT_NE(N(0), N(seed));
        begin();
        orders_base();
        arms_due();
        g_party.spare_crew = 1;
        g_world.game.crew_attack = rows[r].attack;
        g_world.game.enemy_crew_ac = rows[r].ac;
        fire_run(seed);
        static const char *const hit[2] = {L_ONE, L_HIT1};
        static const char *const miss[1] = {L_ONE};
        EXPECT_TRUE(rows[r].hit ? LOG_IS(hit) : LOG_IS(miss));
        DRAWS(seed, rows[r].hit ? 6 : 4);
    }
}

// FW-15 (CP_230 F-8; GD §13, GD:PD-69): the target k (draw 5) and the damage (draw 6), one member
// hitting (attack 12, AC 2). Count 1 (k 0): hp 1 loses 1 + roll(6, 6), counted; hp 0 and -1
// nothing; enemy_crew_damage 2 (crew_damage 9) 1 + roll(6, 2); FEh with draw 6 >= 4000h: 0 (the
// byte signed), counted. Count 144 with k 143: only enemy_crew_hp[143] changed.
UTEST(combat, FW_15_arms_target)
{
    static const struct {
        int16_t hp;
        uint8_t damage;
        bool alive_roll;
    } rows[4] = {{1, 6, true}, {0, 6, false}, {-1, 6, false}, {50, 2, true}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        Roll want[1] = {{4, 20, 8, 19}};
        uint32_t seed = seed_for(want, 1);
        ASSERT_NE(N(0), N(seed));
        begin();
        orders_base();
        arms_due();
        g_party.spare_crew = 1;
        g_world.game.enemy_crew_ac = 2;
        g_world.enemy_crew.enemy_crew_count = 1;
        g_world.enemy_crew_hp[0] = rows[r].hp;
        g_world.game.enemy_crew_damage = rows[r].damage;
        fire_run(seed);
        int32_t want_hp =
            rows[r].alive_roll ? rows[r].hp - (1 + roll_at(seed, 6, rows[r].damage)) : rows[r].hp;
        EXPECT_EQ(N(want_hp), N(g_world.enemy_crew_hp[0]));
        EXPECT_EQ(N(6), N(g_world.enemy_crew_hp[1]));
        static const char *const hit[2] = {L_ONE, L_HIT1};
        static const char *const dead[1] = {L_ONE};
        EXPECT_TRUE(rows[r].alive_roll ? LOG_IS(hit) : LOG_IS(dead));
        DRAWS(seed, rows[r].alive_roll ? 6 : 5);
    }
    static const Roll neg[2] = {{4, 20, 8, 19}, {6, -2, -1, -1}};
    uint32_t seed = SEED_OF(neg);
    ASSERT_NE(N(0), N(seed));
    begin();
    orders_base();
    arms_due();
    g_party.spare_crew = 1;
    g_world.game.enemy_crew_ac = 2;
    g_world.enemy_crew.enemy_crew_count = 1;
    g_world.enemy_crew_hp[0] = 50;
    g_world.game.enemy_crew_damage = 0xFE;
    fire_run(seed);
    EXPECT_EQ(N(50), N(g_world.enemy_crew_hp[0]));
    static const char *const hit[2] = {L_ONE, L_HIT1};
    EXPECT_TRUE(LOG_IS(hit));
    DRAWS(seed, 6);
    static const Roll last[2] = {{4, 20, 8, 19}, {5, 144, 143, 143}};
    seed = SEED_OF(last);
    ASSERT_NE(N(0), N(seed));
    begin();
    orders_base();
    arms_due();
    g_party.spare_crew = 1;
    g_world.game.enemy_crew_ac = 2;
    g_world.enemy_crew.enemy_crew_count = 144;
    fire_run(seed);
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        int32_t want_hp = i == 143 ? 148 - (1 + roll_at(seed, 6, 6)) : 5 + i;
        EXPECT_EQ(N(want_hp), N(g_world.enemy_crew_hp[i]));
    }
    DRAWS(seed, 6);
}

// FW-16 (CP_230 F-9): the lines, all in 14h: arm 1; arms 2 missing (8 draws); 25; an arm and a
// weapon; hits 1 and 3 (hp 100: every target alive); a weapon only; the citadel with 2 arms (no
// hit roll: 6 draws).
UTEST(combat, FW_16_lines)
{
    enum { R_ONE, R_TWO_MISS, R_25, R_ARM_WEAPON, R_HITS1, R_HITS3, R_WEAPON, R_CITADEL, R_N };
    for (int r = 0; r < R_N; r++) {
        Roll want[3] = {{0, 1, 0, 0}, {0, 1, 0, 0}, {0, 1, 0, 0}};
        size_t nw = 0;
        int draws = 0;
        begin();
        orders_base();
        arms_due();
        g_party.spare_crew = 1;
        g_world.game.enemy_crew_ac = 2;
        for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
            g_world.enemy_crew_hp[i] = 100;
        }
        const char *lines[2] = {NULL, NULL};
        size_t nl = 0;
        switch (r) {
        case R_ONE:
            g_world.dgroup.enemy_obj.kind = 6;
            lines[nl++] = L_ONE;
            draws = 3;
            break;
        case R_TWO_MISS:
            g_party.spare_crew = 2;
            want[nw++] = (Roll){4, 20, 0, 7};
            want[nw++] = (Roll){8, 20, 0, 7};
            lines[nl++] = "line: 2 SMALL ARMS AWAY, Cap'n";
            draws = 8;
            break;
        case R_25:
            g_party.spare_crew = 25;
            g_world.dgroup.enemy_obj.kind = 6;
            lines[nl++] = "line: 25 SMALL ARMS AWAY, Cap'n";
            draws = 75;
            break;
        case R_ARM_WEAPON:
            ready(0);
            g_world.dgroup.enemy_obj.kind = 6;
            want[nw++] = (Roll){1, 20, 5, 19};
            lines[nl++] = L_ONE;
            lines[nl++] = L_AWAY;
            draws = 4;
            break;
        case R_HITS1:
            want[nw++] = (Roll){4, 20, 8, 19};
            lines[nl++] = L_ONE;
            lines[nl++] = L_HIT1;
            draws = 6;
            break;
        case R_HITS3:
            g_party.spare_crew = 3;
            want[nw++] = (Roll){4, 20, 8, 19};
            want[nw++] = (Roll){10, 20, 8, 19};
            want[nw++] = (Roll){16, 20, 8, 19};
            lines[nl++] = "line: 3 SMALL ARMS AWAY, Cap'n";
            lines[nl++] = "line: 3 ENEMY CREW HIT BY SMALL ARMS.";
            draws = 18;
            break;
        case R_WEAPON:
            g_world.game.small_arms_ready = 0;
            ready(0);
            want[nw++] = (Roll){1, 20, 5, 19};
            lines[nl++] = L_AWAY;
            draws = 1;
            break;
        default:
            g_party.spare_crew = 2;
            g_world.dgroup.enemy_obj.kind = 6;
            lines[nl++] = "line: 2 SMALL ARMS AWAY, Cap'n";
            draws = 6;
            break;
        }
        uint32_t seed = nw == 0 ? (uint32_t)SEED : seed_for(want, nw);
        ASSERT_NE(N(0), N(seed));
        fire_run(seed);
        EXPECT_TRUE(log_is(lines, nl));
        DRAWS(seed, draws);
    }
}

// FW-17 (CP_230 F-11): a volley: weapon 0 hits (draw 1), weapon 1 misses (2; turn 3, side 4); arm 0
// (5-7) hits (8) member k (9) for 1 + roll(10, 6); arm 1 (11-13) misses (14): 14 draws, each value
// at its index.
UTEST(combat, FW_17_draws)
{
    static const Roll want[4] = {{1, 20, 5, 19}, {2, 20, 1, 4}, {8, 20, 8, 19}, {14, 20, 0, 7}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    orders_base();
    arms_due();
    WorldDgroup *d = &g_world.dgroup;
    g_party.spare_crew = 2;
    g_world.game.enemy_crew_ac = 2;
    ready(0);
    ready(1);
    d->shots[0].active = 1;
    d->shots[1].active = 1;
    fire_run(seed);
    EXPECT_EQ(N(0), N(d->shots[0].active));
    EXPECT_EQ(N(1), N(d->shots[1].active));
    int32_t turn = 35 + roll_at(seed, 3, 40);
    int32_t h = roll_at(seed, 4, 100) < 50 ? -turn : turn;
    EXPECT_EQ(N(h & 0x3FF), N(d->shots[1].heading));
    EXPECT_EQ(N(1000 + roll_at(seed, 5, 20) - 10), N(d->small_arms[0].pos.x));
    EXPECT_EQ(N(-2000 + roll_at(seed, 6, 20) - 10), N(d->small_arms[0].pos.y));
    EXPECT_EQ(N(16 + roll_at(seed, 7, 16)), N(d->small_arms[0].color));
    int32_t k = roll_at(seed, 9, 10);
    EXPECT_EQ(N(5 + k - (1 + roll_at(seed, 10, 6))), N(g_world.enemy_crew_hp[k]));
    EXPECT_EQ(N(1000 + roll_at(seed, 11, 20) - 10), N(d->small_arms[1].pos.x));
    EXPECT_EQ(N(-2000 + roll_at(seed, 12, 20) - 10), N(d->small_arms[1].pos.y));
    EXPECT_EQ(N(16 + roll_at(seed, 13, 16)), N(d->small_arms[1].color));
    static const char *const lines[3] = {"line: 2 SMALL ARMS AWAY, Cap'n", L_AWAY, L_HIT1};
    EXPECT_TRUE(LOG_IS(lines));
    DRAWS(seed, 14);
}

// ================================================================ [DR-1.0.1 #231]
// enemy_fire_weapons

// The enemy's weapon i ready (CP_231 §4 EF): id i + 1, charges 1, flags C0h, ship_hit 12, ranges
// 400, 800, 1200.
static ITEM *enemy_ready(int i)
{
    ITEM *it = &g_world.game.enemy_weapons[i];
    it->id = (int16_t)(i + 1);
    it->charges = 1;
    it->flags = 0xC0;
    it->ship_hit = 12;
    it->range[0] = 400;
    it->range[1] = 800;
    it->range[2] = 1200;
    return it;
}

// The volley on seed, the log emptied first.
static void enemy_fire_run(uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    enemy_fire_weapons();
}

// EF-1 (CP_231 F-12): weapons 0-9 ready but for a fault: 1 group 2 (the arc), 2 group 3, 3 id 0, 4
// charges 0, 5 flags 80h, 6 40h, 7 140h; 0, 1, 8 and 9 fire into shots 0-3, each frame the firing
// weapon's own slot's lob (38h for weapon 8 in shot 2), unknown_24 the weapon; enemy_fired 1; the
// others' flags kept; four hits. None ready: enemy_fired kept 0, no draw.
UTEST(combat, EF_1_walk)
{
    static const Roll hits[4] = {{1, 20, 5, 19}, {2, 20, 5, 19}, {3, 20, 5, 19}, {4, 20, 5, 19}};
    uint32_t seed = SEED_OF(hits);
    ASSERT_NE(N(0), N(seed));
    begin();
    ef_base();
    SF3_GAME *g = &g_world.game;
    for (int i = 0; i < 10; i++) {
        enemy_ready(i);
    }
    g->enemy.slots[1].group = 2;
    g->enemy.slots[2].group = 3;
    g->enemy_weapons[3].id = 0;
    g->enemy_weapons[4].charges = 0;
    g->enemy_weapons[5].flags = 0x80;
    g->enemy_weapons[6].flags = 0x40;
    g->enemy_weapons[7].flags = 0x140;
    enemy_fire_run(seed);
    WorldDgroup *d = &g_world.dgroup;
    static const int16_t by[4] = {0, 1, 8, 9};
    for (int j = 0; j < 4; j++) {
        EXPECT_EQ(N(16), N(d->enemy_shots[j].speed));
        EXPECT_EQ(N(by[j]), N(d->enemy_shots[j].unknown_24));
        EXPECT_EQ(N(0x30 + by[j]), N(d->enemy_shots[j].frame));
        EXPECT_EQ(N(0x40), N(g->enemy_weapons[by[j]].flags));
    }
    for (int j = 4; j < 10; j++) {
        EXPECT_EQ(N(0), N(d->enemy_shots[j].speed));
    }
    static const uint16_t kept[6] = {0xC0, 0xC0, 0xC0, 0x80, 0x40, 0x140};
    for (int i = 2; i <= 7; i++) {
        EXPECT_EQ(N(kept[i - 2]), N(g->enemy_weapons[i].flags));
    }
    EXPECT_EQ(N(1), N(g->enemy_fired));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(seed, 4);
    begin();
    ef_base();
    enemy_fire_run(SEED);
    EXPECT_EQ(N(0), N(g_world.game.enemy_fired));
    DRAWS(SEED, 0);
}

// A flying enemy shot i: speed 4, heading 0, at in-cell (0, 0).
static void enemy_flying(int i)
{
    SPACE_OBJECT *o = &g_world.dgroup.enemy_shots[i];
    o->speed = 4;
    o->heading = 0;
    o->pos.y = 0;
}

// EF-2 (CP_231 F-12; GD:RL-1): weapon 5 alone, a hit, bearing 0. Shots 0 and 1 flying: into shot
// 2 (slot 2: the enemy's (1200, -2000) + (-12, 22)), moved a step (y + 17), resting shot 5 and the
// flying 0 and 1 not; all ten flying: into shot 5 (its distance 99 to 0), moved; only shot 9 free:
// into 9, moved, flying shot 5 not (unlike ours).
UTEST(combat, EF_2_moved_placed)
{
    static const Roll hit[1] = {{1, 20, 5, 19}};
    uint32_t seed = SEED_OF(hit);
    ASSERT_NE(N(0), N(seed));
    WorldDgroup *d = &g_world.dgroup;
    begin();
    ef_base();
    enemy_ready(5);
    enemy_flying(0);
    enemy_flying(1);
    d->enemy_shots[5].pos.x = 7;
    d->enemy_shots[5].pos.y = 7;
    enemy_fire_run(seed);
    EXPECT_EQ(N(1188), N(d->enemy_shots[2].pos.x));
    EXPECT_EQ(N(-1961), N(d->enemy_shots[2].pos.y));
    EXPECT_EQ(N(5), N(d->enemy_shots[2].unknown_24));
    EXPECT_EQ(N(0x35), N(d->enemy_shots[2].frame));
    EXPECT_EQ(N(7), N(d->enemy_shots[5].pos.y));
    EXPECT_EQ(N(0), N(d->enemy_shots[0].pos.y));
    EXPECT_EQ(N(0), N(d->enemy_shots[1].pos.y));
    DRAWS(seed, 1);
    begin();
    ef_base();
    enemy_ready(5);
    for (int i = 0; i < 10; i++) {
        enemy_flying(i);
    }
    d->enemy_shot_dist[5] = 99;
    enemy_fire_run(seed);
    EXPECT_EQ(N(0), N(d->enemy_shot_dist[5]));
    EXPECT_EQ(N(1185), N(d->enemy_shots[5].pos.x));
    EXPECT_EQ(N(-1958), N(d->enemy_shots[5].pos.y));
    EXPECT_EQ(N(0), N(d->enemy_shots[4].pos.y));
    EXPECT_EQ(N(0), N(d->enemy_shots[6].pos.y));
    begin();
    ef_base();
    enemy_ready(5);
    for (int i = 0; i < 9; i++) {
        enemy_flying(i);
    }
    enemy_fire_run(seed);
    EXPECT_EQ(N(1181), N(d->enemy_shots[9].pos.x));
    EXPECT_EQ(N(-1954), N(d->enemy_shots[9].pos.y));
    EXPECT_EQ(N(5), N(d->enemy_shots[9].unknown_24));
    EXPECT_EQ(N(0), N(d->enemy_shots[5].pos.y));
    EXPECT_EQ(N(4), N(d->enemy_shots[5].speed));
}

// EF-3 (CP_231 F-12): weapon 3 into shot 0 (a hit): slot 0 at (-40, 25), slot 3's lob 33h; bearing
// 5FFh: heading 5FFh (unmasked), frame 33h, speed 16, size 1400, kind 5, +20h 2, unknown_24 3, the
// enemy's cells and squares, spelljamming, alt and view 0 (preset 3, 9, 300h), active 0. Bearing 0:
// (1160, -1975) moved to y -1958.
UTEST(combat, EF_3_record)
{
    static const Roll hit[1] = {{1, 20, 5, 19}};
    uint32_t seed = SEED_OF(hit);
    ASSERT_NE(N(0), N(seed));
    for (int r = 0; r < 2; r++) {
        begin();
        ef_base();
        WorldDgroup *d = &g_world.dgroup;
        SF3_GAME *g = &g_world.game;
        enemy_ready(3);
        g->enemy.slots[0].x = -40;
        g->enemy.slots[0].y = 25;
        g->enemy.slots[0].lob = 0x77;
        g->enemy.slots[3].lob = 0x33;
        g->enemy_bearing = (int16_t)(r == 0 ? 0x5FF : 0);
        SPACE_OBJECT *s = &d->enemy_shots[0];
        s->spelljamming = 3;
        s->alt = 9;
        s->view = 0x300;
        s->active = 1;
        enemy_fire_run(seed);
        EXPECT_EQ(N(r == 0 ? 0x5FF : 0), N(s->heading));
        EXPECT_EQ(N(0x33), N(s->frame));
        EXPECT_EQ(N(16), N(s->speed));
        EXPECT_EQ(N(1400), N(s->size));
        EXPECT_EQ(N(5), N(s->kind));
        EXPECT_EQ(N(2), N(s->unknown_20));
        EXPECT_EQ(N(3), N(s->unknown_24));
        EXPECT_EQ(N(3), N(s->pos.cell_x));
        EXPECT_EQ(N(4), N(s->pos.cell_y));
        EXPECT_EQ(N(5), N(s->pos.sys_x));
        EXPECT_EQ(N(6), N(s->pos.sys_y));
        EXPECT_EQ(N(0), N(s->spelljamming));
        EXPECT_EQ(N(0), N(s->alt));
        EXPECT_EQ(N(0), N(s->view));
        EXPECT_EQ(N(0), N(s->active));
        if (r == 1) {
            EXPECT_EQ(N(1160), N(s->pos.x));
            EXPECT_EQ(N(-1958), N(s->pos.y));
        }
        DRAWS(seed, 1);
    }
}

// One shot of the enemy's weapon 3 into shot 0 (active preset 1) on d20 r: active after; the draws
// checked (a miss 3, a hit 1).
static int ef_shot(int16_t r, bool hit, const char *row)
{
    Roll want[1] = {{1, 20, r, r}};
    uint32_t seed = seed_for(want, 1);
    if (seed == 0) {
        fprintf(stderr, "%s: no seed\n", row);
        return -1;
    }
    g_world.dgroup.enemy_shots[0].active = 1;
    enemy_fire_run(seed);
    if (g_rand.seed != seed_after(seed, hit ? 1 : 3)) {
        fprintf(stderr, "%s: the draws differ\n", row);
        return -1;
    }
    return g_world.dgroup.enemy_shots[0].active;
}

// EF-4 (CP_231 F-12; CP_230 F-4's rule against our ship): the number N by slot 0's mode, distance,
// our netting (options 08h), our crew_ac, ship_hit and our speed in the close band (the enemy's
// 0 there changes nothing); each row at d20 N - 1 a miss (active kept) and N a hit; N <= 0: 0
// misses, 1 hits.
UTEST(combat, EF_4_hit_number)
{
    static const struct {
        int32_t mode, dist, options, ship_hit, our_speed, enemy_speed, crew_ac, n;
    } rows[24] = {
        {0, 600, 0, 12, 2, 2, 4, 5},   {1, 600, 0, 12, 2, 2, 4, 6},
        {1, 600, 8, 12, 2, 2, 4, 9},   {1, 600, 0x10, 12, 2, 2, 4, 6},
        {1, 600, 0, 12, 2, 2, -5, -3}, {0, 1201, 0, 12, 2, 2, 4, 10},
        {1, 1201, 0, 12, 2, 2, 4, 16}, {0, 1200, 0, 12, 2, 2, 4, 6},
        {0, 801, 0, 12, 2, 2, 4, 6},   {1, 801, 0, 12, 2, 2, 4, 8},
        {0, 800, 0, 12, 2, 2, 4, 5},   {0, 399, 0, 12, 2, 2, 4, 3},
        {0, 400, 0, 12, 2, 2, 4, 5},   {0, 199, 0, 12, 2, 2, 4, 0},
        {0, 199, 0, 12, 0, 2, 4, -3},  {0, 199, 0, 12, -1, 2, 4, 0},
        {0, 199, 0, 12, 2, 0, 4, 0},   {0, 200, 0, 12, 2, 2, 4, 3},
        {3, 600, 0, 12, 2, 2, 4, 15},  {3, 600, 0, 6, 2, 2, 4, 9},
        {3, 600, 0, 4, 2, 2, 4, 7},    {3, 600, 0, 3, 2, 2, 4, 7},
        {2, 600, 0, 12, 2, 2, 4, 5},   {4, 600, 0, 12, 2, 2, 4, 5},
    };
    for (size_t r = 0; r < COUNT(rows); r++) {
        for (int k = 0; k < 2; k++) {
            begin();
            ef_base();
            enemy_ready(3)->ship_hit = (int8_t)rows[r].ship_hit;
            SF3_GAME *g = &g_world.game;
            g->enemy.slots[0].mode = (uint8_t)rows[r].mode;
            g_world.dgroup.enemy_dist = rows[r].dist;
            g->ship.options = (uint8_t)rows[r].options;
            g_world.dgroup.ship_obj.speed = (int16_t)rows[r].our_speed;
            g_world.dgroup.enemy_obj.speed = (int16_t)rows[r].enemy_speed;
            g->crew_ac = (int8_t)rows[r].crew_ac;
            int16_t n = (int16_t)rows[r].n;
            int16_t d20 = (int16_t)(n <= 0 ? k : n - 1 + k);
            char row[64];
            snprintf(row, sizeof row, "EF-4 row %zu d20 %d", r, d20);
            EXPECT_EQ(N(k == 0 ? 1 : 0), N(ef_shot(d20, k == 1, row)));
        }
    }
}

// EF-5, EF-6 (CP_231 F-12): a miss (d20 0) turns the heading by 35 + roll(2, 40): side 49 (draw 3)
// minus, 50 plus, & 3FFh, active kept; the bookkeeping: flags C1h to 41h, fired_sec -121, fired_min
// 3Bh, enemy_fired 1.
UTEST(combat, EF_5_miss_bookkeeping)
{
    static const int32_t sides[2] = {49, 50};
    for (int r = 0; r < 2; r++) {
        Roll want[2] = {{1, 20, 0, 0}, {3, 100, sides[r], sides[r]}};
        uint32_t seed = seed_for(want, 2);
        ASSERT_NE(N(0), N(seed));
        begin();
        ef_base();
        ITEM *it = enemy_ready(0);
        it->flags = 0xC1;
        it->fired_sec = 7;
        it->fired_min = 8;
        g_world.dgroup.enemy_shots[0].active = 1;
        enemy_fire_run(seed);
        int32_t turn = 35 + roll_at(seed, 2, 40);
        int32_t h = r == 0 ? -turn : turn;
        EXPECT_EQ(N(h & 0x3FF), N(g_world.dgroup.enemy_shots[0].heading));
        EXPECT_EQ(N(1), N(g_world.dgroup.enemy_shots[0].active));
        EXPECT_EQ(N(0x41), N(it->flags));
        EXPECT_EQ(N(-121), N(it->fired_sec));
        EXPECT_EQ(N(0x3B), N(it->fired_min));
        EXPECT_EQ(N(1), N(g_world.game.enemy_fired));
        DRAWS(seed, 3);
    }
}

// EF-7 (CP_231 F-13): the small arms' gate (our spare crew 0: no arm, no draw): enemy_fire 1 and
// -1 shut, 0 open; ready 0 shut; intent 1 shut; at 1000 shut, 999 open; 10000h + 5 shut, -1 open.
// Open: ready 0, the clock's minute 3Bh and second 87h stored.
UTEST(combat, EF_7_gate)
{
    static const struct {
        int32_t fire, ready, intent, dist, open;
    } rows[9] = {{1, 1, 0, 600, 0}, {-1, 1, 0, 600, 0},    {0, 1, 0, 600, 1},
                 {0, 0, 0, 600, 0}, {0, 1, 1, 600, 0},     {0, 1, 0, 1000, 0},
                 {0, 1, 0, 999, 1}, {0, 1, 0, 0x10005, 0}, {0, 1, 0, -1, 1}};
    for (int r = 0; r < 9; r++) {
        begin();
        ef_base();
        SF3_GAME *g = &g_world.game;
        g_party.spare_crew = 0;
        bool open = rows[r].open != 0;
        g->enemy_fire = (int8_t)rows[r].fire;
        g->enemy_small_arms_ready = (uint8_t)rows[r].ready;
        g->enemy_intent = (uint8_t)rows[r].intent;
        g_world.dgroup.enemy_dist = rows[r].dist;
        uint8_t ready = g->enemy_small_arms_ready;
        enemy_fire_run(SEED);
        EXPECT_EQ(N(open ? 0 : ready), N(g->enemy_small_arms_ready));
        EXPECT_EQ(N(open ? 0x3B : 0), N(g->enemy_small_arms_minute));
        EXPECT_EQ(N(open ? 0x87 : 0), N(g->enemy_small_arms_second));
        DRAWS(SEED, 0);
    }
}

// EF-8 (CP_231 F-13): one enemy arm per spare crew member of ours whose own small arm rests: 3 with
// our arm 1 flying (the enemy's spare crew 0) places 0 and 2; 25 places 25; 26 places 25.
UTEST(combat, EF_8_volley)
{
    static const int16_t spares[3] = {3, 25, 26};
    for (int s = 0; s < 3; s++) {
        begin();
        ef_base();
        WorldDgroup *d = &g_world.dgroup;
        g_world.game.enemy_small_arms_ready = 1;
        g_world.enemy_crew.enemy_spare_crew = 0;
        g_party.spare_crew = spares[s];
        if (s == 0) {
            d->small_arms[1].speed = 5;
        }
        enemy_fire_run(SEED);
        for (int i = 0; i < 25; i++) {
            bool placed = s == 0 ? (i == 0 || i == 2) : true;
            EXPECT_EQ(N(placed ? 12 : 0), N(d->enemy_small_arms[i].speed));
        }
    }
}

// EF-9 (CP_231 F-13): an enemy arm's record (spare 1): x, y the enemy's + roll(1 and 2, 20) - 10,
// its cells and squares, colour 16 + roll(3, 16), speed 12, y 0, heading enemy_bearing 7FFh &
// 3FFh; spelljamming 5 and y_end 7 kept.
UTEST(combat, EF_9_arm_record)
{
    begin();
    ef_base();
    g_world.game.enemy_small_arms_ready = 1;
    g_world.game.enemy_bearing = 0x7FF;
    g_party.spare_crew = 1;
    SMALL_ARMS_SHOT *a = &g_world.dgroup.enemy_small_arms[0];
    a->spelljamming = 5;
    a->y_end = 7;
    a->y = 9;
    enemy_fire_run(SEED);
    EXPECT_EQ(N(1200 + roll_at(SEED, 1, 20) - 10), N(a->pos.x));
    EXPECT_EQ(N(-2000 + roll_at(SEED, 2, 20) - 10), N(a->pos.y));
    EXPECT_EQ(N(3), N(a->pos.cell_x));
    EXPECT_EQ(N(4), N(a->pos.cell_y));
    EXPECT_EQ(N(5), N(a->pos.sys_x));
    EXPECT_EQ(N(6), N(a->pos.sys_y));
    EXPECT_EQ(N(16 + roll_at(SEED, 3, 16)), N(a->color));
    EXPECT_EQ(N(12), N(a->speed));
    EXPECT_EQ(N(0), N(a->y));
    EXPECT_EQ(N(0x3FF), N(a->heading));
    EXPECT_EQ(N(5), N(a->spelljamming));
    EXPECT_EQ(N(7), N(a->y_end));
}

// EF-10, EF-11 (CP_231 F-13): one arm (spare 1), its d20 at draw 4: attack 12, AC 2 (n 8): 7
// misses, 8 and 19 hit; attack 5 (n 2): 1 misses, 2 hits. A hit's member k (draw 5) by
// encounter_crew 1 (k 0): hp 1 dies ("1 CREW KILLED BY SMALL ARMS." in 04h, 6 draws), hp 7 lives
// (no line), hp 0 and -1 no damage draw (5 draws). encounter_crew 120 with roll 119: only
// crew_hp[119] changed. Two arms killing members 0 and 1 (encounter_crew 2): "2 CREW KILLED BY
// SMALL ARMS.".
UTEST(combat, EF_10_arms_hits)
{
    static const struct {
        int8_t attack;
        int16_t d20;
        bool hit;
    } rows[5] = {{12, 7, false}, {12, 8, true}, {12, 19, true}, {5, 1, false}, {5, 2, true}};
    for (int r = 0; r < 5; r++) {
        Roll want[1] = {{4, 20, rows[r].d20, rows[r].d20}};
        uint32_t seed = seed_for(want, 1);
        ASSERT_NE(N(0), N(seed));
        begin();
        ef_base();
        g_world.game.enemy_small_arms_ready = 1;
        g_party.spare_crew = 1;
        g_world.game.enemy_crew_attack = rows[r].attack;
        g_world.game.crew_ac = 2;
        g_party.encounter_crew = 1;
        g_world.game.crew_hp[0] = 0;
        enemy_fire_run(seed);
        EXPECT_EQ(N(0), N(log_n));
        DRAWS(seed, rows[r].hit ? 5 : 4);
    }
    static const int16_t hps[4] = {1, 7, 0, -1};
    for (int r = 0; r < 4; r++) {
        Roll want[1] = {{4, 20, 8, 19}};
        uint32_t seed = seed_for(want, 1);
        ASSERT_NE(N(0), N(seed));
        begin();
        ef_base();
        g_world.game.enemy_small_arms_ready = 1;
        g_party.spare_crew = 1;
        g_world.game.crew_ac = 2;
        g_party.encounter_crew = 1;
        g_world.game.crew_hp[0] = hps[r];
        enemy_fire_run(seed);
        bool damaged = hps[r] > 0;
        int32_t want_hp = damaged ? hps[r] - (1 + roll_at(seed, 6, 6)) : hps[r];
        EXPECT_EQ(N(want_hp), N(g_world.game.crew_hp[0]));
        EXPECT_EQ(N(6), N(g_world.game.crew_hp[1]));
        if (r == 0) {
            ASSERT_EQ(N(1), N(log_n));
            EXPECT_STREQ("line: 1 CREW KILLED BY SMALL ARMS.", log_names[0]);
            EXPECT_EQ(N(0x04), N(log_colors[0]));
        } else {
            EXPECT_EQ(N(0), N(log_n));
        }
        DRAWS(seed, damaged ? 6 : 5);
    }
    static const Roll last[2] = {{4, 20, 8, 19}, {5, 120, 119, 119}};
    uint32_t seed = SEED_OF(last);
    ASSERT_NE(N(0), N(seed));
    begin();
    ef_base();
    g_world.game.enemy_small_arms_ready = 1;
    g_party.spare_crew = 1;
    g_world.game.crew_ac = 2;
    g_party.encounter_crew = 120;
    enemy_fire_run(seed);
    for (int i = 0; i < 120; i++) {
        int32_t want_hp = i == 119 ? 124 - (1 + roll_at(seed, 6, 6)) : 5 + i;
        EXPECT_EQ(N(want_hp), N(g_world.game.crew_hp[i]));
    }
    static const Roll two[4] = {{4, 20, 8, 19}, {5, 2, 0, 0}, {10, 20, 8, 19}, {11, 2, 1, 1}};
    seed = SEED_OF(two);
    ASSERT_NE(N(0), N(seed));
    begin();
    ef_base();
    g_world.game.enemy_small_arms_ready = 1;
    g_party.spare_crew = 2;
    g_world.game.crew_ac = 2;
    g_party.encounter_crew = 2;
    g_world.game.crew_hp[0] = 1;
    g_world.game.crew_hp[1] = 1;
    enemy_fire_run(seed);
    ASSERT_EQ(N(1), N(log_n));
    EXPECT_STREQ("line: 2 CREW KILLED BY SMALL ARMS.", log_names[0]);
    EXPECT_EQ(N(0x04), N(log_colors[0]));
    DRAWS(seed, 12);
}

// EF-12 (CP_231 F-15): a volley: weapon 0 hits (draw 1), weapon 1 misses (2; turn 3, side 4); arm 0
// (5-7) hits (8) member k (9) for 1 + roll(10, 6); arm 1 (11-13) misses (14): 14 draws, each value
// at its index.
UTEST(combat, EF_12_draws)
{
    static const Roll want[4] = {{1, 20, 5, 19}, {2, 20, 1, 4}, {8, 20, 8, 19}, {14, 20, 0, 7}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    ef_base();
    WorldDgroup *d = &g_world.dgroup;
    g_world.game.enemy_small_arms_ready = 1;
    g_party.spare_crew = 2;
    g_world.game.crew_ac = 2;
    enemy_ready(0);
    enemy_ready(1);
    d->enemy_shots[0].active = 1;
    d->enemy_shots[1].active = 1;
    enemy_fire_run(seed);
    EXPECT_EQ(N(0), N(d->enemy_shots[0].active));
    EXPECT_EQ(N(1), N(d->enemy_shots[1].active));
    int32_t turn = 35 + roll_at(seed, 3, 40);
    int32_t h = roll_at(seed, 4, 100) < 50 ? -turn : turn;
    EXPECT_EQ(N(h & 0x3FF), N(d->enemy_shots[1].heading));
    EXPECT_EQ(N(1200 + roll_at(seed, 5, 20) - 10), N(d->enemy_small_arms[0].pos.x));
    EXPECT_EQ(N(-2000 + roll_at(seed, 6, 20) - 10), N(d->enemy_small_arms[0].pos.y));
    EXPECT_EQ(N(16 + roll_at(seed, 7, 16)), N(d->enemy_small_arms[0].color));
    int32_t k = roll_at(seed, 9, 10);
    EXPECT_EQ(N(5 + k - (1 + roll_at(seed, 10, 6))), N(g_world.game.crew_hp[k]));
    EXPECT_EQ(N(1200 + roll_at(seed, 11, 20) - 10), N(d->enemy_small_arms[1].pos.x));
    EXPECT_EQ(N(-2000 + roll_at(seed, 12, 20) - 10), N(d->enemy_small_arms[1].pos.y));
    EXPECT_EQ(N(16 + roll_at(seed, 13, 16)), N(d->enemy_small_arms[1].color));
    EXPECT_EQ(N(0), N(log_n));
    DRAWS(seed, 14);
}

// ========================================================================= grapple_enemy

// GR-1's time observer: at the first observation with the box's text pixels (20h) on the target
// (or after 1000 without, so the case cannot hang), their count and ESC pushed.
static int gr1_pixels;
static int gr1_seen_n;
static bool gr1_pushed;

static void gr1_seen(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    if (gr1_pushed) {
        return;
    }
    gr1_seen_n++;
    int c = 0;
    for (size_t i = 0; i < (size_t)W * H; i++) {
        c += tgt->bits[i] == 0x20 ? 1 : 0;
    }
    if (c > 0 || gr1_seen_n > 1000) {
        gr1_pixels = c;
        HostInput in = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
        gr1_pushed = host_push_input(&in);
        in.down = false;
        (void)host_push_input(&in);
    }
}

// GR-1 (CP_230 F-10): flags 1 and FFh: the box "ALREADY LOOTED THAT SHIP." with its text in 20h,
// the crafted one-button screen list's bounds (10, 20)-(40, 60) from the dispatcher's reset; no
// start (tactic 5, hostility 10, the song 0 kept), the lines kept, no draw. FEh: not looted (the
// start's draw, then the refusal).
UTEST(combat, GR_1_looted)
{
    static GADGET one = {1, 1, 10, 20, 30, 40, 0, 0, 0, NULL, NULL};
    static const uint8_t flags[2] = {1, 0xFF};
    for (int f = 0; f < 2; f++) {
        begin();
        orders_base();
        SF3_GAME *g = &g_world.game;
        g->flags = flags[f];
        g->enemy_tactic = 5;
        g->hostility = 10;
        g->grapple_lines = 3;
        g_world.dgroup.travel_song = 0;
        g_screen_buttons = &one;
        gr1_pixels = 0;
        gr1_seen_n = 0;
        gr1_pushed = false;
        host_use_virtual_time(&clock_1993, gr1_seen, NULL);
        tick_reset();
        want_now();
        grapple_run(SEED);
        host_use_virtual_time(&clock_1993, NULL, NULL);
        EXPECT_TRUE(gr1_pushed);
        EXPECT_GT(N(gr1_pixels), N(0));
        EXPECT_TRUE(world_is("GR-1"));
        static const char *const box[1] = {"box: ALREADY LOOTED THAT SHIP."};
        EXPECT_TRUE(LOG_IS(box));
        EXPECT_EQ(N(10), N(g_gui_bounds_x1));
        EXPECT_EQ(N(20), N(g_gui_bounds_y1));
        EXPECT_EQ(N(40), N(g_gui_bounds_x2));
        EXPECT_EQ(N(60), N(g_gui_bounds_y2));
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] CB-4: looted, no start
        DRAWS(SEED, 0);
    }
    begin();
    orders_base();
    g_world.game.flags = 0xFE;
    g_world.game.hostility = 10;
    g_party.spare_crew = 0;
    grapple_run(SEED);
    EXPECT_EQ(N(1), N(g_world.game.fight_started));
    static const char *const no_crew[1] = {L_NO_CREW};
    EXPECT_TRUE(LOG_IS(no_crew));
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] CB-4: the start from song 2, no stop
    DRAWS(SEED, 1);
}

// GR-2 (CP_230 F-1, F-10): the start as FW-1's rows, with enemy_tactic_time preset 777 kept in
// each (spare 0: the refusal after the start).
UTEST(combat, GR_2_start)
{
    static const struct {
        uint8_t tactic;
        int16_t hostility;
        bool starts;
        int draws;
    } rows[4] = {{6, 10, false, 0}, {5, 65, true, 1}, {7, 65, true, 1}, {0, 66, true, 0}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        orders_base();
        SF3_GAME *g = &g_world.game;
        g->enemy_tactic = rows[r].tactic;
        g->hostility = rows[r].hostility;
        g->enemy_tactic_time = 777;
        g_world.dgroup.travel_song = 0;
        g_party.spare_crew = 0;
        want_now();
        if (rows[r].starts) {
            want_started();
            if (rows[r].draws == 1) {
                want_w.game.hostility = (int16_t)(66 + roll_at(SEED, 1, 30));
            }
        }
        grapple_run(SEED);
        EXPECT_TRUE(world_is("GR-2"));
        EXPECT_EQ(N(777), N(g->enemy_tactic_time));
        static const char *const no_crew[1] = {L_NO_CREW};
        EXPECT_TRUE(LOG_IS(no_crew));
        EXPECT_STREQ(rows[r].starts ? "stop" : "", rec_text()); // [DR-1.0.1 #375] CB-4: song 0
        DRAWS(SEED, rows[r].draws);
    }
    // [DR-1.0.1 #375] CB-4: tactic 5 with the combat song already: the start, no stop.
    begin();
    orders_base();
    g_world.game.enemy_tactic = 5;
    g_party.spare_crew = 0;
    grapple_run(SEED);
    EXPECT_EQ(N(1), N(g_world.game.fight_started));
    EXPECT_STREQ("", rec_text());
}

// GR-3 (CP_230 F-10) [DR-1.0.1 #375] with the effects on (CB-5): the refusals (no d20) and the
// range: in-cell dx 224 grapples, 225 is too far; (150, 150) d 212 grapples, (160, 160) d 226 not;
// the enemy one cell east placed 100 from us in the common frame (x -15536 - 1100: the 50000
// quirk), its in-cell difference far beyond 225, grapples; ours at (-23170, -23170), the enemy at
// (23171, 23171): the wrapped sum 9266, d 96, grapples. A grappling row holds the need's six lines
// already (three d20s).
UTEST(combat, GR_3_refusals_range)
{
    static const struct {
        int16_t spare;
        int8_t fire;
        const char *line;
    } refusals[4] = {{0, 0, L_NO_CREW}, {0, 1, L_BUSY}, {3, 1, L_BUSY}, {3, -1, L_BUSY}};
    for (size_t r = 0; r < COUNT(refusals); r++) {
        begin();
        orders_base();
        g_party.spare_crew = refusals[r].spare;
        g_world.game.fire = refusals[r].fire;
        g_prefs.sound = 1; // [DR-1.0.1 #375] CB-5
        want_now();
        want_w.game.fight_started = 1;
        grapple_run(SEED);
        EXPECT_TRUE(world_is("GR-3 refusal"));
        const char *want[1] = {refusals[r].line};
        EXPECT_TRUE(log_is(want, 1));
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] CB-5: a refusal, no sound
        DRAWS(SEED, 0);
    }
    static const struct {
        int32_t ox, oy, ex, ey, ecell_x;
        bool grapples;
    } rows[6] = {{1000, -2000, 1224, -2000, 3, true},   {1000, -2000, 1225, -2000, 3, false},
                 {1000, -2000, 1150, -1850, 3, true},   {1000, -2000, 1160, -1840, 3, false},
                 {1000, -2000, -16636, -2000, 4, true}, {-23170, -23170, 23171, 23171, 3, true}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        orders_base();
        WorldDgroup *d = &g_world.dgroup;
        d->ship_obj.pos.x = rows[r].ox;
        d->ship_obj.pos.y = rows[r].oy;
        d->enemy_obj.pos.x = rows[r].ex;
        d->enemy_obj.pos.y = rows[r].ey;
        d->enemy_obj.pos.cell_x = rows[r].ecell_x;
        g_world.game.grapple_lines = 6;
        g_prefs.sound = 1; // [DR-1.0.1 #375] CB-5
        grapple_run(SEED);
        const char *want[1] = {rows[r].grapples ? L_GRAPPLED : L_FAR};
        EXPECT_TRUE(log_is(want, 1));
        EXPECT_STREQ("sound 3", rec_text()); // [DR-1.0.1 #375] CB-5: in range or too far
        DRAWS(SEED, rows[r].grapples ? 3 : 0);
    }
    // [DR-1.0.1 #375] CB-5: in range with the effects off: no sound.
    begin();
    orders_base();
    g_world.game.grapple_lines = 6;
    grapple_run(SEED);
    static const char *const grappled[1] = {L_GRAPPLED};
    EXPECT_TRUE(LOG_IS(grappled));
    EXPECT_STREQ("", rec_text());
}

// GR-4 (CP_230 F-10): the target 12 - (10 - 3) = 5 and the need. Rows: the need by tonnages (100/60
// and 60/100: 6, 75/75: 7) with one member missing (0 lines); 9/9 (need 0) grapples with no line;
// d20 4 / 5 (0 / 1 line); three members yes/no/yes (2); only the last (1); lines 4 + 1 (5 of 6:
// failed) and 5 + 1 (6: grappled, both ships stopped, intent and ram order 0); 255 + 1 (0).
UTEST(combat, GR_4_lines)
{
    static const struct {
        int16_t tons_ours, tons_theirs, spare;
        uint8_t lines_before;
        int32_t d20_lo[3], d20_hi[3];
        int lines_after, need;
    } rows[10] = {
        {100, 60, 1, 0, {0, 0, 0}, {4, 0, 0}, 0, 6},
        {60, 100, 1, 0, {0, 0, 0}, {4, 0, 0}, 0, 6},
        {75, 75, 1, 0, {0, 0, 0}, {4, 0, 0}, 0, 7},
        {9, 9, 1, 0, {0, 0, 0}, {4, 0, 0}, 0, 0},
        {100, 60, 1, 0, {4, 0, 0}, {4, 0, 0}, 0, 6},
        {100, 60, 1, 0, {5, 0, 0}, {5, 0, 0}, 1, 6},
        {100, 60, 3, 0, {5, 0, 5}, {19, 4, 19}, 2, 6},
        {100, 60, 3, 0, {0, 0, 5}, {4, 4, 19}, 1, 6},
        {100, 60, 1, 4, {5, 0, 0}, {19, 0, 0}, 5, 6},
        {100, 60, 1, 255, {5, 0, 0}, {19, 0, 0}, 0, 6},
    };
    for (size_t r = 0; r <= COUNT(rows); r++) {
        bool grapple_row = r == COUNT(rows);
        size_t ri = grapple_row ? 8 : r;
        Roll want[3];
        size_t nw = (size_t)rows[ri].spare;
        for (size_t j = 0; j < nw; j++) {
            want[j] = (Roll){(int)j + 1, 20, rows[ri].d20_lo[j], rows[ri].d20_hi[j]};
        }
        uint32_t seed = seed_for(want, nw);
        ASSERT_NE(N(0), N(seed));
        begin();
        orders_base();
        SF3_GAME *g = &g_world.game;
        WorldDgroup *d = &g_world.dgroup;
        g->ship.tonnage = rows[ri].tons_ours;
        g->enemy.tonnage = rows[ri].tons_theirs;
        g_party.spare_crew = rows[ri].spare;
        g->grapple_lines = (uint8_t)(grapple_row ? 5 : rows[ri].lines_before);
        g->enemy_intent = 1;
        g->ram_order = 1;
        d->ship_obj.speed = 3;
        want_now();
        int lines_after = grapple_row ? 6 : rows[ri].lines_after;
        bool grappled = lines_after >= rows[ri].need;
        want_w.game.fight_started = 1;
        want_w.game.grapple_lines = (uint8_t)lines_after;
        if (grappled) {
            want_w.dgroup.combat_state = 2;
            want_w.dgroup.enemy_obj.speed = 0;
            want_w.dgroup.ship_obj.speed = 0;
            want_w.game.enemy_intent = 0;
            want_w.game.ram_order = 0;
        }
        grapple_run(seed);
        char row[32];
        snprintf(row, sizeof row, "GR-4 row %zu", r);
        EXPECT_TRUE(world_is(row));
        char only[64];
        snprintf(only, sizeof only, "line: ONLY %d OF %d LINES GRAPPLED.", lines_after,
                 rows[ri].need);
        const char *failed[2] = {L_FAILED, only};
        static const char *const ok[1] = {L_GRAPPLED};
        EXPECT_TRUE(grappled ? LOG_IS(ok) : log_is(failed, 2));
        DRAWS(seed, (int)nw);
    }
}

// GR-5 (CP_230 F-10): gunnery F0h (target 242, the byte unsigned): d20 19 adds no line.
UTEST(combat, GR_5_gunnery)
{
    static const Roll want[1] = {{1, 20, 19, 19}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    orders_base();
    g_world.game.enemy.gunnery = 0xF0;
    g_party.spare_crew = 1;
    grapple_run(seed);
    EXPECT_EQ(N(0), N(g_world.game.grapple_lines));
    static const char *const failed[2] = {L_FAILED, "line: ONLY 0 OF 6 LINES GRAPPLED."};
    EXPECT_TRUE(LOG_IS(failed));
    DRAWS(seed, 1);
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

// TRC-1 (REQ-1.0.1 NFR-2; GD:Q-15): a session of the six once each: functions.tsv one call each,
// the ranks rising in the call order (SJ_TRACE_FN first in each); combat_tick moving one shot with
// helm 0: combat_tick before space_object_move before enemy_helm_idle.
UTEST(combat, TRC_1_functions)
{
    begin();
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/trc1", SCRATCH);
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_remove_tree(root) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    World *w = &g_world;
    w->dgroup.shots[0].speed = 4;
    combat_tick(w, &g_sf3, &g_rand);
    weapons_reload_update(w, w->game.weapons, w->game.weapon_timers);
    SPACE_POS a = {0};
    (void)space_pos_within(&a, &a, 1);
    small_arms_draw();
    enemy_small_arms_draw();
    combat_panel_draw();
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[6] = {"combat_tick",           "weapons_reload_update",
                                         "space_pos_within",      "small_arms_draw",
                                         "enemy_small_arms_draw", "combat_panel_draw"};
    long prev = 0;
    for (int i = 0; i < 6; i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_EQ(N(1), N(calls));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    long calls = 0;
    long r_tick = 0;
    long r_move = 0;
    long r_idle = 0;
    EXPECT_TRUE(trace_row(text, "combat_tick", &calls, &r_tick));
    EXPECT_TRUE(trace_row(text, "space_object_move", &calls, &r_move));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "enemy_helm_idle", &calls, &r_idle));
    EXPECT_LT(N(r_tick), N(r_move));
    EXPECT_LT(N(r_move), N(r_idle));
    host_free(text);
}

// [DR-1.0.1 #230] TRC-2 (REQ-1.0.1 NFR-2; GD:Q-15, RL-8): a session of one hit (weapon 0 into shot
// 0), then a grapple with spare 2: functions.tsv one call each, fire_weapons ranked before
// space_object_move and grapple_enemy before space_pos_common_frame (SJ_TRACE_FN first); rand.tsv
// exactly the three draws, named fire_weapons, grapple_enemy, grapple_enemy, with their values.
UTEST(combat, TRC_2_orders)
{
    static const Roll hit[1] = {{1, 20, 5, 19}};
    uint32_t seed = SEED_OF(hit);
    ASSERT_NE(N(0), N(seed));
    begin();
    orders_base();
    ready(0);
    g_party.spare_crew = 2;
    char wanted[512];
    size_t len = (size_t)snprintf(wanted, sizeof wanted, "run\tkind\tfunction\tvalue\n");
    static const char *const names[3] = {"fire_weapons", "grapple_enemy", "grapple_enemy"};
    for (int i = 1; i <= 3; i++) {
        len += (size_t)snprintf(wanted + len, sizeof wanted - len, "0\tdraw\t%s\t%ld\n",
                                names[i - 1], (long)draw_at(seed, i));
    }
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/trc2", SCRATCH);
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_remove_tree(root) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    g_rand.seed = seed;
    fire_weapons();
    grapple_enemy();
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    long calls = 0;
    long r_fire = 0;
    long r_move = 0;
    long r_grapple = 0;
    long r_frame = 0;
    EXPECT_TRUE(trace_row(text, "fire_weapons", &calls, &r_fire));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "space_object_move", &calls, &r_move));
    EXPECT_TRUE(trace_row(text, "grapple_enemy", &calls, &r_grapple));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "space_pos_common_frame", &calls, &r_frame));
    EXPECT_LT(N(r_fire), N(r_move));
    EXPECT_LT(N(r_grapple), N(r_frame));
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

// ------------------------------------------------- suite combat_exit: one process for each case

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

// CX-1, CX-2 (TA-1.0.1.8 AD-17 (b)): our hull_max 0, the enemy's 0.
UTEST(combat_exit, X_1_own_hull_max_0)
{
    (void)utest_result;
    exit_begin();
    g_world.game.ship.hull_max = 0;
    mark("X-1");
    combat_panel_draw();
    fatal_returned();
}

UTEST(combat_exit, X_2_enemy_hull_max_0)
{
    (void)utest_result;
    exit_begin();
    g_world.game.enemy.hull_max = 0;
    mark("X-2");
    combat_panel_draw();
    fatal_returned();
}

// CX-3 to CX-5 (AD-17 (a)): a NULL broken, loading and ready[3] icon at weapon 0's draw.
UTEST(combat_exit, X_3_null_broken)
{
    (void)utest_result;
    exit_begin();
    g_world.game.weapons[0].id = 1;
    g_sf3.icon_weapon_broken = NULL;
    mark("X-3");
    combat_panel_draw();
    fatal_returned();
}

UTEST(combat_exit, X_4_null_loading)
{
    (void)utest_result;
    exit_begin();
    g_world.game.weapons[0].id = 1;
    g_world.game.weapons[0].charges = 1;
    g_sf3.icon_weapon_loading = NULL;
    mark("X-4");
    combat_panel_draw();
    fatal_returned();
}

UTEST(combat_exit, X_5_null_ready_3)
{
    (void)utest_result;
    exit_begin();
    g_world.game.weapons[0].id = 1;
    g_world.game.weapons[0].charges = 1;
    g_world.game.weapons[0].flags = 0xC0;
    g_world.game.weapon_blink = 3;
    g_sf3.icon_weapon_ready[3] = NULL;
    mark("X-5");
    combat_panel_draw();
    fatal_returned();
}

// CX-6 (AD-17 (c)): weapon_blink 5 at a ready weapon's read (the blink frame equal: no advance).
UTEST(combat_exit, X_6_blink_5)
{
    (void)utest_result;
    exit_begin();
    g_world.game.weapons[0].id = 1;
    g_world.game.weapons[0].charges = 1;
    g_world.game.weapons[0].flags = 0xC0;
    g_world.game.weapon_blink = 5;
    mark("X-6");
    combat_panel_draw();
    fatal_returned();
}

// CX-7, CX-8 (AD-17 (a)): a NULL enemy icon 0 within 4000 (the base's enemy at our position), a
// NULL own icon 0 (heading 0).
UTEST(combat_exit, X_7_null_enemy_icon)
{
    (void)utest_result;
    exit_begin();
    g_sf3.icon_enemy_ship[0] = NULL;
    mark("X-7");
    combat_panel_draw();
    fatal_returned();
}

UTEST(combat_exit, X_8_null_own_icon)
{
    (void)utest_result;
    exit_begin();
    g_sf3.icon_own_ship[0] = NULL;
    mark("X-8");
    combat_panel_draw();
    fatal_returned();
}

// [DR-1.0.1 #230] X-9, X-10 (AD-17 (c); CP_230 F-8): one member hitting (attack 0, AC 0: n 2; its
// d20 at draw 4 at least 2), the target at draw 5 outside the World's 144 entries: count 145 with
// the roll 144, count -2 with the roll -1.
static void arms_exit(const char *id, int16_t count, int32_t k)
{
    Roll want[2] = {{4, 20, 2, 19}, {5, count, k, k}};
    uint32_t seed = seed_for(want, 2);
    if (seed == 0) {
        fprintf(stderr, "%s: no seed\n", id);
        exit(97);
    }
    exit_begin();
    orders_base();
    arms_due();
    g_party.spare_crew = 1;
    g_world.game.crew_attack = 0;
    g_world.game.enemy_crew_ac = 0;
    g_world.enemy_crew.enemy_crew_count = count;
    g_rand.seed = seed;
    mark(id);
    fire_weapons();
    fatal_returned();
}

UTEST(combat_exit, X_9_arms_index_144)
{
    (void)utest_result;
    arms_exit("X-9", 145, 144);
}

UTEST(combat_exit, X_10_arms_index_neg)
{
    (void)utest_result;
    arms_exit("X-10", -2, -1);
}

// [DR-1.0.1 #231] X-11, X-12 (AD-17 (c); CP_231 F-13, CP_164 G-5): one enemy arm hitting (attack 0,
// AC 0: n 2; its d20 at draw 4 at least 2), the member at draw 5 outside crew_hp's 120 words:
// encounter_crew 121 with the roll 120, -2 with the roll -1.
static void enemy_arms_exit(const char *id, int16_t count, int32_t k)
{
    Roll want[2] = {{4, 20, 2, 19}, {5, count, k, k}};
    uint32_t seed = seed_for(want, 2);
    if (seed == 0) {
        fprintf(stderr, "%s: no seed\n", id);
        exit(97);
    }
    exit_begin();
    ef_base();
    g_world.game.enemy_small_arms_ready = 1;
    g_party.spare_crew = 1;
    g_world.game.enemy_crew_attack = 0;
    g_world.game.crew_ac = 0;
    g_party.encounter_crew = count;
    g_rand.seed = seed;
    mark(id);
    enemy_fire_weapons();
    fatal_returned();
}

UTEST(combat_exit, X_11_enemy_arms_index_120)
{
    (void)utest_result;
    enemy_arms_exit("X-11", 121, 120);
}

UTEST(combat_exit, X_12_enemy_arms_index_neg)
{
    (void)utest_result;
    enemy_arms_exit("X-12", -2, -1);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_combat: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
