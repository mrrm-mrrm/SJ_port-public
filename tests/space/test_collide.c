// [DR-1.0.1 #229] [DR-1.0.1 #232] [DR-1.0.1 #233] space.collide (TA-1.0.1.8 §4.1, §4.4, §8, AD-4,
// AD-17; GD-1.0.1 RL-8, Q-15; coding plan CP_229 §4): game/space's enemy_debris_collide (SJ_decomp
// src/sf3/CODE_0BC5.c and SF3's disassembly, linear 1C6E0-1C88B; docs/game/sf3-combat.md
// "Collisions"; CP_229 F-4's reading written in as literals).
//
// Every case starts from begin: the program image of the modules the function reaches
// ([maintenance #389] no hook), then the base (CP_229 §4): the enemy at sys (3, 4), cells
// (5, 6), in-cell (100, 100), hull 50; debris_max 12, every piece at rest; g_rand's seed SEED. Each
// row runs on a local World and stream copied from the globals (locals), which stay unchanged
// (TA-1.0.1.8 AD-4: marks_kept); the draws are counted on the local stream by the test's own
// Borland generator (GD:RL-8), and the hull's loss is 1 + (r x 2) / 8000h of the row's draws.
// Nothing expected is computed by src/. The range and the size are the frame's (140, 1100).
//
// Built a second time with SPACE_COLLIDE_EXITS as test_space_collide_exits, whose collide_exit case
// ends the process; CTest runs it through tests/app/expect_exit.cmake. It writes its marker "<ID>
// ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to run
// without SDL's dummy video driver, which keeps the fatal's box on stderr. TRC-1 and TRC-2 exist
// only under SJPORT_TRACE and write their session into SCRATCH/trc.
//
// [DR-1.0.1 #232] T-3.5's four (TA-1.0.1.8 §4.4, §4.6, §8, §12 seam 3, AD-17, AD-18, AD-21, AD-22;
// GD-1.0.1 RL-1, RL-8, PD-76-PD-79, AC-30, §13 "Ship combat"; coding plan CP_232 §4; CP_232 F-1 to
// F-12's readings written in as literals): ship_collision_resolve, air_mix_grappled,
// debris_hit_ship and ship_critical_damage, on the globals. begin is now space.combat's harness:
// virtual time with an observer, every module's image, the identity fonts, a 320 x 200 target
// (the view's rectangle 8-A7h x 7-8Eh painted 40h + ((x + y) & 1Fh), the rest EEh), the subscriber
// logging "line XX: <text>" with the hex colour each line is drawn in, and view_shake's
// two blocks of EEh (shook: save_op's first 157 bytes the view's row 7 and its bytes up to 21,760
// zeroed, the rest EEh). The collisions' base (cbase, CP_232 §4) adds: both ships in one cell (sys
// (5, 6), cells (3, 4)), ours at in-cell (0, 0) heading 0 mode 0, the enemy at (0, 100) mode 0,
// enemy_present 1, speeds 0, tonnages 60/40, hulls 100, ship.crew 30, enemy crew 10-30, airs 100/50
// qualities 0/1, tactic 6, hostility 70, enemy_level 10, positions {1, 2, 3, 4, 5, 0}, the
// officers' ids 1-10 and hp 30 + i, officers_alive 2, encounter_crew 4, crew_hp[i] 200 + i,
// enemy_crew_hp[i] 500 + i, enemy_crew_count 5, minute 123h, second 10045h, the captain "CAPT", no
// planet, no debris. The expected values are literals or the test's own draws (roll_at); the seeds
// come from seed_for over the test's generator (a row whose seed is not found fails); each row
// checks the stream after exactly its draws. CR-5's confirm box (which emits no event) is seen and
// answered by the time observer: at its first text pixel in 20h it logs "box" and from then pushes
// the row's key (Enter OK, ESC) at every tenth observation. CD-3's DEFAULT.CRG lies in
// SCRATCH/<case>/current (files_set_places). TRC-3 and TRC-4 exist only under SJPORT_TRACE; X-2 to
// X-13 are the exits build's AD-17 cases (CP_232 F-7, F-9, F-12).
//
// [DR-1.0.1 #233] enemy_destroyed_update, the wreck (TA-1.0.1.8 §4.4, §8, AD-7, AD-17, AD-18;
// GD-1.0.1 PD-53, AC-32, RL-1; coding plan CP_233 §4; CP_233 F-4, F-9 as literals): WR-1 draws
// crafted raw images of BREAK<i>'s sizes ((5 + i) x (3 + i) in 70h + i) at the tick's point (58h,
// 4Bh); WR-2 loads them from a crafted installation (SCRATCH/wr2/game) and WR-3 ends the fight on
// a crafted panel, a current game (SCRATCH/wr3/current: DEFAULT.CRW) and the log's events, which
// the subscriber logs while log_events is set. X-14 to X-17 are the exits build's (CP_233 F-9),
// X-16 and X-17 on current games in its own scratch folder.
//
// [DR-1.0.1 #375] CL-1-CL-7 (TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14; coding plan CP_375
// §4): the call hook's record, set by begin, holds every call Mel reports. collide_sound's four
// sites with the effects on and off: the bounce's sound 2 unless a shear (CR-2, CR-4, CR-7, CR-10,
// CR-12, CR-13), the crash's sound 3 with no order (CR-2, CR-13), the debris' sound 1 (DH-1), the
// wreck's sound 2 at its first frame with the music stopped and song 6 played whatever the
// effects (WR-2, CL_7_wreck_frames); no call at the wreck's other frames (WR-1, WR-3).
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
#include "engine/content/content.h" // [DR-1.0.1 #233]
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

#ifndef SPACE_COLLIDE_EXITS
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH
#define PATH_LEN 1024
#endif

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum { SEED = 0x13579BDF, RANGE = 140, MIN_SIZE = 1100, EX = 100, EY = 100, HULL = 50 };

// [DR-1.0.1 #232] The target, its clear and the view's rectangle (CP_232 §4).
enum { W = 320, H = 200, CLEAR = 0xEE, VX1 = 8, VY1 = 7, VX2 = 0xA7, VY2 = 0x8E, BOX_TEXT = 0x20 };

// [DR-1.0.1 #232] view_shake's blocks as wildspace_screen_init allocates them; the view's area
// A0h x 88h (the memset's bytes) and its copy's row (157 bytes).
enum { SHAKE_SAVE = 24000, SHAKE_OP = 22000, SHAKE_AREA = 160 * 136, SHAKE_ROW = 157 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 24, LOG_NAME = 160 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

static void log_add(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

// [DR-1.0.1 #233] The log's events logged ("log: <text>", "log end") while a wreck row sets it.
static bool log_events;

// [DR-1.0.1 #232] The subscriber: each printed line with its colour (hex), each box's text.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (log_events && ev->kind == EV_LOG_APPEND && ev->text != NULL) { // [DR-1.0.1 #233]
        snprintf(line, sizeof line, "log: %s", ev->text);
        log_add(line);
    } else if (log_events && ev->kind == EV_LOG_END) { // [DR-1.0.1 #233]
        log_add("log end");
    } else if (ev->kind == EV_TEXT_LINE && ev->text != NULL) {
        snprintf(line, sizeof line, "line %02X: %s", (unsigned)(g_gfx_color & 0xFF), ev->text);
        log_add(line);
    } else if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line);
    }
}

// ------------------------------------------------------------------------------ the start

static FONT *f_one;
static DRAWBUF *tgt;

// [DR-1.0.1 #232] The identity font (gui.controls) for every font: a glyph's rows are its code.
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

// [DR-1.0.1 #232] The view's pattern (never 20h, the box's text).
static uint8_t view_p(int x, int y) { return (uint8_t)(0x40 + ((x + y) & 0x1F)); }

static uint8_t shake_save[SHAKE_SAVE], shake_op[SHAKE_OP];

// [DR-1.0.1 #232] The shake's blocks EEh again.
static void shake_arm(void)
{
    memset(shake_save, 0xEE, sizeof shake_save);
    memset(shake_op, 0xEE, sizeof shake_op);
    g_save_buffer = shake_save;
    g_sf3.save_op_buffer = shake_op;
}

// [DR-1.0.1 #232] The confirm box's observer (CR-5): armed with the key to push.
static uint8_t box_key;
static bool box_seen;
static int box_obs;

static void time_seen(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    if (box_key == 0) {
        return;
    }
    if (!box_seen) {
        bool text = false;
        for (size_t i = 0; i < (size_t)W * H && !text; i++) {
            text = tgt->bits[i] == BOX_TEXT;
        }
        if (!text) {
            return;
        }
        box_seen = true;
        log_add("box");
    }
    if (box_obs++ % 10 == 0) {
        HostInput in = {HOST_KEY, box_key, false, true, 0, 0, 0, 0};
        (void)host_push_input(&in);
        in.down = false;
        (void)host_push_input(&in);
    }
}

// The base (CP_229 §4).
static void base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SPACE_POS *e = &d->enemy_obj.pos;
    e->sys_x = 3;
    e->sys_y = 4;
    e->cell_x = 5;
    e->cell_y = 6;
    e->x = EX;
    e->y = EY;
    g_world.game.enemy.hull = HULL;
    d->debris_max = 12;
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

#ifndef SPACE_COLLIDE_EXITS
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

// [DR-1.0.1 #232] Every module at its image, virtual time with the observer, no places, the
// identity fonts, the painted target current, the subscriber with an empty log, the
// shake's blocks, then CP_229's base. [maintenance #389]
static void begin(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    box_key = 0;
    box_seen = false;
    box_obs = 0;
    log_events = false; // [DR-1.0.1 #233]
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
    for (int y = VY1; y <= VY2; y++) {
        for (int x = VX1; x <= VX2; x++) {
            tgt->bits[y * W + x] = view_p(x, y);
        }
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    events_subscribe(on_event, NULL);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    shake_arm();
    base();
    rec_start(); // [DR-1.0.1 #375] the record cleared and the hook set
}

// [DR-1.0.1 #232] The collisions' base (the head comment; CP_232 §4).
static void cbase(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    SPACE_POS ours = {0, 0, 3, 4, 5, 6};
    SPACE_POS theirs = {0, 100, 3, 4, 5, 6};
    memset(&d->ship_obj, 0, sizeof d->ship_obj);
    memset(&d->enemy_obj, 0, sizeof d->enemy_obj);
    d->ship_obj.pos = ours;
    d->enemy_obj.pos = theirs;
    d->enemy_present = 1;
    d->debris_max = 0;
    d->planet_count = 0;
    d->minute = 0x123;
    d->second = 0x10045;
    g->ship.tonnage = 60;
    g->enemy.tonnage = 40;
    g->ship.hull = 100;
    g->enemy.hull = 100;
    g->ship.crew = 30;
    g->enemy.crew_min = 10;
    g->enemy.crew_max = 30;
    g->ship.air = 100;
    g->enemy.air = 50;
    g->ship.air_quality = 0;
    g->enemy.air_quality = 1;
    g->enemy_tactic = 6;
    g->hostility = 70;
    g_world.enemy_crew.enemy_level = 10;
    static const uint8_t positions[6] = {1, 2, 3, 4, 5, 0};
    memcpy(g_party.crew_positions, positions, sizeof positions);
    for (int i = 0; i < 10; i++) {
        g_party.crew[i].id = (int16_t)(i + 1);
        g_party.crew[i].hp = (int16_t)(30 + i);
    }
    memcpy(g_party.crew[0].name, "CAPT", 5);
    g_party.officers_alive = 2;
    g_party.encounter_crew = 4;
    for (int i = 0; i < 120; i++) {
        g->crew_hp[i] = (int16_t)(200 + i);
    }
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        g_world.enemy_crew_hp[i] = (int16_t)(500 + i);
    }
    g_world.enemy_crew.enemy_crew_count = 5;
    g_rand.seed = SEED;
}

// ------------------------------------------------------------ [DR-1.0.1 #233] the wreck's start

// [DR-1.0.1 #233] The wreck's point (the tick's) and a current game SCRATCH/<leaf>/current
// holding DEFAULT.CRW: one record of hp 15, hp_max 20 when one, else count 0 (CP_233 §4).
enum { WRECK_X = 0x58, WRECK_Y = 0x4B, CREW_REC = 0x20C };

static char wreck_dir[1024];

static bool wreck_current(const char *scratch, const char *leaf, bool crw, bool one)
{
    snprintf(wreck_dir, sizeof wreck_dir, "%s/%s/current", scratch, leaf);
    if (!host_remove_tree(wreck_dir) || !host_make_dirs(wreck_dir)) {
        return false;
    }
    if (crw) {
        static uint8_t b[2 + CREW_REC];
        memset(b, 0, sizeof b);
        b[0] = one ? 1 : 0;
        b[2 + 8] = 15;
        b[2 + 0x0A] = 20;
        char path[1100];
        snprintf(path, sizeof path, "%s/DEFAULT.CRW", wreck_dir);
        if (!host_save_file(path, b, one ? sizeof b : 2)) {
            return false;
        }
    }
    FilesPlaces places = {NULL, wreck_dir};
    files_set_places(&places);
    return true;
}

// ------------------------------------------------------------------------------ the generator

// Borland's generator, the test's own: the seed after n draws, the i-th draw (1-based).
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

// [DR-1.0.1 #232] A roll a seed must give: draw i by k within lo to hi.
typedef struct Roll {
    int i;
    int32_t k, lo, hi;
} Roll;

// [DR-1.0.1 #232] The first seed from 1 whose draws give every roll (want in rising i); 0 when
// none below the bound.
static uint32_t seed_for(const Roll *want, size_t n)
{
    for (uint32_t s = 1; s < 200000000u; s++) {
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

#ifndef SPACE_COLLIDE_EXITS

// A piece of debris i of the World w moving and in view in the enemy's cell at in-cell offset (dx,
// dy) from it, of size size.
static SPACE_OBJECT *piece(World *w, int i, int32_t dx, int32_t dy, int16_t size)
{
    SPACE_OBJECT *p = &w->dgroup.debris[i];
    memset(p, 0, sizeof *p);
    p->pos = w->dgroup.enemy_obj.pos;
    p->pos.x = EX + dx;
    p->pos.y = EY + dy;
    p->speed = 9;
    p->view = 1;
    p->size = size;
    return p;
}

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

static int loss_at(uint32_t seed, int i) { return 1 + draw_at(seed, i) * 2 / 0x8000; }

// [DR-1.0.1 #232] The i-th draw's roll of k (r x k / 8000h, C's truncating division).
static int32_t roll_at(uint32_t seed, int i, int32_t k) { return draw_at(seed, i) * k / 0x8000; }

// The first seed from 1 whose first draw is below 4000h (high false) or not (high true).
static uint32_t seed_high(bool high)
{
    for (uint32_t s = 1; s < 1000000u; s++) {
        if ((draw_at(s, 1) >= 0x4000) == high) {
            return s;
        }
    }
    return 0;
}

// The local World and stream, the globals' marks (TA-1.0.1.8 AD-4).
static World tw;
static BorlandRand trng;
static World mark_w;
static Sf3SceneState mark_s;
static uint32_t mark_seed;

static void locals(void)
{
    memcpy(&tw, &g_world, sizeof tw);
    trng = g_rand;
    memcpy(&mark_w, &g_world, sizeof mark_w);
    memcpy(&mark_s, &g_sf3, sizeof mark_s);
    mark_seed = g_rand.seed;
}

static bool marks_kept(void)
{
    bool ok = memcmp(&mark_w, &g_world, sizeof mark_w) == 0 &&
              memcmp(&mark_s, &g_sf3, sizeof mark_s) == 0 && mark_seed == g_rand.seed && log_n == 0;
    if (!ok) {
        fprintf(stderr, "the globals changed or a stub was reached (log %zu)\n", log_n);
    }
    return ok;
}

static void run(int32_t range) { enemy_debris_collide(&tw, range, MIN_SIZE, &trng); }

static bool removed(const SPACE_OBJECT *p) { return p->speed == 0 && p->view == 0; }

static bool kept(const SPACE_OBJECT *p) { return p->speed == 9 && p->view == 1; }

// DC-1 (GD:RL-8): piece 2 at dx 139: size 1101 with a draw below 4000h removed, hull - 1, one
// draw; with one at or above 4000h hull - 2; size 1100 and -1 removed without a draw.
UTEST(collide, DC_1_size)
{
    static const struct {
        bool high;
        int16_t size;
        int loss, draws;
    } rows[4] = {{false, 1101, 1, 1}, {true, 1101, 2, 1}, {false, 1100, 0, 0}, {false, -1, 0, 0}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        uint32_t seed = seed_high(rows[r].high);
        ASSERT_NE(N(0), N(seed));
        g_rand.seed = seed;
        locals();
        SPACE_OBJECT *p = piece(&tw, 2, 139, 0, rows[r].size);
        run(RANGE);
        EXPECT_TRUE(removed(p));
        EXPECT_EQ(N(rows[r].size), N(p->size));
        EXPECT_EQ(N(HULL - rows[r].loss), N(tw.game.enemy.hull));
        EXPECT_EQ(N(seed_after(seed, rows[r].draws)), N(trng.seed));
        EXPECT_TRUE(marks_kept()); // DC-6
    }
}

// DC-2: dx 139 removed, 140 kept (range 140, signed below); range 70000 removes every in-cell piece
// (dx 139, (-24000, -24000), 20000 along y); range -1 none.
UTEST(collide, DC_2_range)
{
    static const struct {
        int32_t dx;
        bool gone;
    } rows[2] = {{139, true}, {140, false}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        locals();
        SPACE_OBJECT *p = piece(&tw, 0, rows[r].dx, 0, 5);
        SPACE_OBJECT *q = piece(&tw, 1, 0, -rows[r].dx, 5);
        run(RANGE);
        EXPECT_TRUE(rows[r].gone ? removed(p) : kept(p));
        EXPECT_TRUE(rows[r].gone ? removed(q) : kept(q));
        EXPECT_EQ(N(SEED), N(trng.seed));
    }
    static const int32_t ranges[2] = {70000, -1};
    for (size_t r = 0; r < COUNT(ranges); r++) {
        begin();
        locals();
        SPACE_OBJECT *a = piece(&tw, 0, 139, 0, 5);
        SPACE_OBJECT *b = piece(&tw, 5, -24000, -24000, 5);
        SPACE_OBJECT *c = piece(&tw, 11, 0, 20000, 5);
        SPACE_OBJECT *z = piece(&tw, 7, 0, 0, 5);
        run(ranges[r]);
        bool all = ranges[r] > 0;
        EXPECT_TRUE(all ? removed(a) : kept(a));
        EXPECT_TRUE(all ? removed(b) : kept(b));
        EXPECT_TRUE(all ? removed(c) : kept(c));
        EXPECT_TRUE(all ? removed(z) : kept(z));
        EXPECT_EQ(N(HULL), N(tw.game.enemy.hull));
    }
}

// DC-3: a piece of size 1101 at the enemy's in-cell position: speed 0 kept; view 0 kept; sys_x,
// sys_y, cell_x and cell_y each off by 1 and by 10000h kept; no draw, the hull kept.
UTEST(collide, DC_3_guards)
{
    for (int k = 0; k < 10; k++) {
        begin();
        locals();
        SPACE_OBJECT *p = piece(&tw, 4, 0, 0, 1101);
        int32_t off = k % 2 == 0 ? 1 : 0x10000;
        switch (k / 2) {
        case 0:
            p->pos.sys_x += off;
            break;
        case 1:
            p->pos.sys_y += off;
            break;
        case 2:
            p->pos.cell_x += off;
            break;
        case 3:
            p->pos.cell_y += off;
            break;
        default:
            if (k == 8) {
                p->speed = 0;
            } else {
                p->view = 0;
            }
            break;
        }
        int16_t speed = p->speed;
        int16_t view = p->view;
        run(RANGE);
        EXPECT_EQ(N(speed), N(p->speed));
        EXPECT_EQ(N(view), N(p->view));
        EXPECT_EQ(N(HULL), N(tw.game.enemy.hull));
        EXPECT_EQ(N(SEED), N(trng.seed));
    }
}

// DC-4: debris_max 0: nothing (piece 0 in range kept); 3: pieces 0 and 2 (size 1101, in range)
// removed with the hull's loss from the two draws in order, piece 1 out of range kept, piece 3 in
// range kept (past the walk); 12: piece 11 in range removed.
UTEST(collide, DC_4_walk)
{
    begin();
    locals();
    tw.dgroup.debris_max = 0;
    SPACE_OBJECT *p0 = piece(&tw, 0, 0, 0, 1101);
    run(RANGE);
    EXPECT_TRUE(kept(p0));
    EXPECT_EQ(N(SEED), N(trng.seed));

    begin();
    locals();
    tw.dgroup.debris_max = 3;
    p0 = piece(&tw, 0, 10, 0, 1101);
    SPACE_OBJECT *p1 = piece(&tw, 1, 500, 0, 1101);
    SPACE_OBJECT *p2 = piece(&tw, 2, 0, 20, 1101);
    SPACE_OBJECT *p3 = piece(&tw, 3, 0, 0, 1101);
    run(RANGE);
    EXPECT_TRUE(removed(p0));
    EXPECT_TRUE(kept(p1));
    EXPECT_TRUE(removed(p2));
    EXPECT_TRUE(kept(p3));
    EXPECT_EQ(N(HULL - loss_at(SEED, 1) - loss_at(SEED, 2)), N(tw.game.enemy.hull));
    EXPECT_EQ(N(seed_after(SEED, 2)), N(trng.seed));

    begin();
    locals();
    tw.dgroup.debris_max = 12;
    SPACE_OBJECT *p11 = piece(&tw, 11, 0, 0, 5);
    run(RANGE);
    EXPECT_TRUE(removed(p11));
    EXPECT_TRUE(marks_kept());
}

// DC-5: dx = dy = 50000: the 32-bit squares' sum wraps (705032704: distance 26552), within 30000:
// removed; at range 26552 kept, 26553 removed.
UTEST(collide, DC_5_wrap)
{
    static const struct {
        int32_t range;
        bool gone;
    } rows[3] = {{30000, true}, {26552, false}, {26553, true}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        locals();
        SPACE_OBJECT *p = piece(&tw, 6, 50000, 50000, 5);
        run(rows[r].range);
        EXPECT_TRUE(rows[r].gone ? removed(p) : kept(p));
    }
}

// ====================================================================== [DR-1.0.1 #232] T-3.5

// The log exactly want's n entries in order (the whole log on stderr if not).
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0;
    }
    if (!ok) {
        fprintf(stderr, "want %zu entries:\n", n);
        for (size_t i = 0; i < n; i++) {
            fprintf(stderr, "  %s\n", want[i]);
        }
        fprintf(stderr, "log (%zu):\n", log_n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %s\n", log_names[i]);
        }
    }
    return ok;
}

#define LOG_IS(...)                                                                                \
    do {                                                                                           \
        const char *const want_[] = {__VA_ARGS__};                                                 \
        EXPECT_TRUE(log_is(want_, COUNT(want_)));                                                  \
    } while (0)
#define LOG_EMPTY() EXPECT_TRUE(log_is(NULL, 0))
#define DRAWS(from, n) EXPECT_EQ(N(seed_after((from), (n))), N(g_rand.seed))

// A formatted line in one of eight rotating buffers.
static const char *lf(const char *fmt, int v)
{
    static char ring[8][LOG_NAME];
    static int at;
    char *b = ring[at++ % 8];
    snprintf(b, LOG_NAME, fmt, v);
    return b;
}

#define L_RAMMED "line 14: CAP'N! WE'VE RAMMED THEM!"
#define L_GRAPPLED "line 14: GRAPPLED!!"
#define L_SHEARED "line 14: SHEARED THEM! CAP'N!"
#define L_THEY_RAMMED "line 0E: CAP'N! THEY'VE RAMMED US!"
#define L_THEY_SHEARED "line 0E: THEY SHEARED US! CAP'N!"
#define L_AIR_MIXED "line 14: OUR AIR HAS MIXED WITH THE ENEMIES AIR!"
#define L_HULL5 "line 0E: THE HULLS TAKEN 5 DAMAGE."
#define L_HULL10 "line 04: WE'VE TAKEN 10 DAMAGE!"
#define L_KILLED "line 0E: CREW MEMBER KILLED!"
#define L_HELMSMAN "line 0E: HELMSMAN BADLY HURT!"
#define L_CARGO "line 07: CARGO DAMAGED."
#define L_WEAPON "line 04: WEAPON DAMAGED!"
#define L_RIGGING "line 0E: RIGGING DAMAGED."
#define L_AFIRE "line 04: THE SHIP IS AFIRE!"
#define L_ENEMY_AFIRE "line 04: THE ENEMY SHIP IS AFIRE!"
#define L_SPEED "line 0E: SHIPS SPEED REDUCED!"
#define L_DEBRIS "line 0E: CAP'N! WE'VE BEEN HIT BY SPACE DEBRIS!"
#define F_TAKES "line 14: ENEMY SHIP TAKES %d DAMAGE!"
#define F_TOOK "line 0E: WE TOOK %d DAMAGE!"
#define F_CRASHED "line 04: CAP'N! WE'VE CRASHED! AND TAKEN %d DAMAGE!"

// True when view_shake ran on the view (save_op: the view's row 7 less 3 columns, then zeroes to
// the area's 21,760 bytes, EEh after).
static bool shook(void)
{
    for (int x = 0; x < SHAKE_ROW; x++) {
        if (shake_op[x] != view_p(VX1 + x, VY1)) {
            fprintf(stderr, "save_op[%d] %02X\n", x, shake_op[x]);
            return false;
        }
    }
    return shake_op[SHAKE_AREA - 1] == 0 && shake_op[SHAKE_AREA] == 0xEE;
}

// ship_collision_resolve on seed, the log emptied and the shake's blocks EEh first.
static void resolve(uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    shake_arm();
    ship_collision_resolve();
}

// ship_critical_damage(roll, enemy) on seed, the log emptied first.
static void crit(uint32_t seed, int16_t roll, int16_t enemy)
{
    g_rand.seed = seed;
    log_n = 0;
    ship_critical_damage(roll, enemy);
}

// air_mix_grappled, the log emptied first.
static void mix(void)
{
    log_n = 0;
    air_mix_grappled();
}

static World want_w;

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

static PARTY want_p;

static void party_now(void) { memcpy(&want_p, &g_party, sizeof want_p); }

static bool party_is(const char *row)
{
    bool ok = memcmp(&want_p, &g_party, sizeof want_p) == 0;
    if (!ok) {
        fprintf(stderr, "%s: the party differs\n", row);
    }
    return ok;
}

// ------------------------------------------------------------------- ship_collision_resolve

// CR-1 (CP_232 F-1): the ram speeds by the arcs, seen through both rams' damage (6 x ours, 4 x
// the enemy's): o 3, e 5 at (1, 1) 8, (1, 2) 2, (2, 1) 1 (-2), (0, 0) their own; o 5 e 5 at (1, 2)
// 0 (kept); o 6 e 5 at (1, 2) 1 (-1). Both crits draw-free; the boarding's d100 99 (none).
UTEST(collide, CR_1_speeds)
{
    static const Roll want[3] = {{1, 10, 4, 4}, {2, 10, 4, 4}, {3, 100, 99, 99}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    static const struct {
        int16_t o, e;
        uint8_t fa, efa;
        int vo, ve;
    } rows[6] = {{3, 5, 1, 1, 8, 8}, {3, 5, 1, 2, 2, 2}, {3, 5, 2, 1, 1, 1},
                 {3, 5, 0, 0, 3, 5}, {5, 5, 1, 2, 0, 0}, {6, 5, 1, 2, 1, 1}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        cbase();
        WorldDgroup *d = &g_world.dgroup;
        SF3_GAME *g = &g_world.game;
        d->ship_obj.speed = rows[r].o;
        d->enemy_obj.speed = rows[r].e;
        g->fire_arc = rows[r].fa;
        g->enemy_fire_arc = rows[r].efa;
        g->ram_order = 1;
        g->enemy_intent = 1;
        resolve(seed);
        EXPECT_EQ(N(100 - 6 * rows[r].vo), N(g->enemy.hull));
        EXPECT_EQ(N(100 - 4 * rows[r].ve), N(g->ship.hull));
        LOG_IS(L_RAMMED, lf(F_TAKES, 6 * rows[r].vo), L_THEY_RAMMED, lf(F_TOOK, 4 * rows[r].ve));
        DRAWS(seed, rows[r].ve != 0 ? 3 : 2);
        EXPECT_EQ(N(0), N(g->ram_order));
        EXPECT_EQ(N(0), N(g->enemy_intent));
        EXPECT_TRUE(shook());
    }
}

// CR-2 (CP_232 F-2, F-12): the bounce, no order (then the crash: our hull 0, the enemy's 50, one
// draw-free crit): fire_arc 1 with our heading 0 to (0, -65), with 300h to (130, 0), the heading
// kept; fire_arc 2 the enemy (heading 200h) to (0, 165); both speeds 0, enemy_helm 0 (from 7),
// collision 0, the other ship kept. Our mode 4 with the enemy at (0, 200): sys_y - 8, in-cell (0,
// 0); mode 5 apart: one round, nothing moved, the function ends.
UTEST(collide, CR_2_bounce)
{
    static const Roll want[1] = {{1, 10, 4, 4}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    static const struct {
        uint8_t fa;
        int16_t heading, enemy_heading, mode;
        int32_t enemy_y;
        SPACE_POS ours, theirs;
    } rows[5] = {
        {1, 0, 0, 0, 100, {0, -65, 3, 4, 5, 6}, {0, 100, 3, 4, 5, 6}},
        {1, 0x300, 0, 0, 100, {130, 0, 3, 4, 5, 6}, {0, 100, 3, 4, 5, 6}},
        {2, 0, 0x200, 0, 100, {0, 0, 3, 4, 5, 6}, {0, 165, 3, 4, 5, 6}},
        {1, 0, 0, 4, 200, {0, 0, 3, 4, 5, -2}, {0, 200, 3, 4, 5, 6}},
        {1, 0, 0, 5, 200, {0, 0, 3, 4, 5, 6}, {0, 200, 3, 4, 5, 6}},
    };
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        cbase();
        WorldDgroup *d = &g_world.dgroup;
        SF3_GAME *g = &g_world.game;
        g->fire_arc = rows[r].fa;
        d->ship_obj.heading = rows[r].heading;
        d->ship_obj.spelljamming = rows[r].mode;
        d->enemy_obj.heading = rows[r].enemy_heading;
        d->enemy_obj.pos.y = rows[r].enemy_y;
        d->ship_obj.speed = 2;
        d->enemy_obj.speed = 3;
        g->enemy_helm = 7;
        g->collision = 9;
        g_prefs.sound = 1; // [DR-1.0.1 #375]
        resolve(seed);
        EXPECT_STREQ("sound 2 sound 3", rec_text()); // [DR-1.0.1 #375] CL-4: bounce, crash
        EXPECT_EQ(0, memcmp(&rows[r].ours, &d->ship_obj.pos, sizeof(SPACE_POS)));
        EXPECT_EQ(0, memcmp(&rows[r].theirs, &d->enemy_obj.pos, sizeof(SPACE_POS)));
        EXPECT_EQ(N(rows[r].heading), N(d->ship_obj.heading));
        EXPECT_EQ(N(rows[r].enemy_heading), N(d->enemy_obj.heading));
        EXPECT_EQ(N(0), N(d->ship_obj.speed));
        EXPECT_EQ(N(0), N(d->enemy_obj.speed));
        EXPECT_EQ(N(0), N(g->enemy_helm));
        EXPECT_EQ(N(0), N(g->collision));
        EXPECT_EQ(N(0), N(g->ship.hull));
        EXPECT_EQ(N(50), N(g->enemy.hull));
        LOG_IS(lf(F_CRASHED, 100));
        DRAWS(seed, 1);
        EXPECT_TRUE(shook());
    }
}

// CR-3 (CP_232 F-2): a slide ended by a later finding: our shear with speed 3 heading 0 and a
// planet at our square and cells: two moves (in-cell y 8), collision 3; enemy.speed 3 to 2; the
// line, rigging_hits_dealt 1; no draw.
UTEST(collide, CR_3_slide_planet)
{
    begin();
    cbase();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    d->planet_count = 1;
    d->planets[0].pos = d->ship_obj.pos;
    d->ship_obj.speed = 3;
    g->enemy.speed = 3;
    g->ram_order = 2;
    resolve(SEED);
    EXPECT_EQ(N(0), N(d->ship_obj.pos.x));
    EXPECT_EQ(N(8), N(d->ship_obj.pos.y));
    EXPECT_EQ(N(3), N(g->collision));
    EXPECT_EQ(N(3), N(d->ship_obj.speed));
    EXPECT_EQ(N(2), N(g->enemy.speed));
    EXPECT_EQ(N(1), N(g->rigging_hits_dealt));
    LOG_IS(L_SHEARED);
    DRAWS(SEED, 0);
}

// CR-4 (CP_232 F-3): our ram at speed 3 (arcs 0) by ram type: 0, 1, 2 damage 18 and the d10's
// effect 1 on the enemy (77), type 2 its d100 (99: none); 3 no damage and no draw, "GRAPPLED!!",
// also looted; 4 the damage and "GRAPPLED!!" once; 4 looted the damage alone.
UTEST(collide, CR_4_ram_types)
{
    static const Roll want[2] = {{1, 10, 1, 1}, {2, 100, 99, 99}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    static const struct {
        int hull, draws;
        uint8_t type, flags;
        bool grappled;
    } rows[7] = {{77, 1, 0, 0, false}, {77, 1, 1, 0, false}, {77, 2, 2, 0, false},
                 {100, 0, 3, 0, true}, {77, 1, 4, 0, true},  {77, 1, 4, 1, false},
                 {100, 0, 3, 1, true}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g_world.dgroup.ship_obj.speed = 3;
        g->ship.ram_type = rows[r].type;
        g->flags = rows[r].flags;
        g->ram_order = 1;
        g_prefs.sound = (uint8_t)(r % 2 == 0); // [DR-1.0.1 #375]
        resolve(seed);
        EXPECT_STREQ(r % 2 == 0 ? "sound 2" : "", rec_text()); // [DR-1.0.1 #375] CL-1
        EXPECT_EQ(N(rows[r].hull), N(g->enemy.hull));
        EXPECT_EQ(N(rows[r].grappled ? 2 : 0), N(g_world.dgroup.combat_state));
        if (rows[r].type == 3) {
            LOG_IS(L_RAMMED, L_GRAPPLED);
        } else if (rows[r].grappled) {
            LOG_IS(L_RAMMED, lf(F_TAKES, 18), L_GRAPPLED);
        } else {
            LOG_IS(L_RAMMED, lf(F_TAKES, 18));
        }
        DRAWS(seed, rows[r].draws);
    }
}

// CR-5 (CP_232 F-3): our boarding (type 2): enemy tonnage 4 (q 0) no d100; 5 (q 1): d100 1 no box,
// d100 0 the box, ESC kept, Enter "GRAPPLED!!" and combat_state 2; looted no d100.
UTEST(collide, CR_5_boarding)
{
    static const struct {
        int16_t tons;
        uint8_t flags, key;
        int32_t d100;
        int draws;
        bool box, boarded;
    } rows[5] = {{4, 0, 0, 0, 1, false, false},
                 {5, 0, 0, 1, 2, false, false},
                 {5, 0, 0x01, 0, 2, true, false},
                 {5, 0, 0x1C, 0, 2, true, true},
                 {5, 1, 0, 0, 1, false, false}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        Roll want[2] = {{1, 10, 1, 1}, {2, 100, rows[r].d100, rows[r].d100}};
        uint32_t seed = seed_for(want, 2);
        ASSERT_NE(N(0), N(seed));
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g_world.dgroup.ship_obj.speed = 3;
        g->enemy.tonnage = rows[r].tons;
        g->ship.ram_type = 2;
        g->flags = rows[r].flags;
        g->ram_order = 1;
        box_key = (uint8_t)(rows[r].key != 0 ? rows[r].key : 0x01);
        resolve(seed);
        box_key = 0;
        EXPECT_EQ(N(rows[r].box ? 1 : 0), N(box_seen ? 1 : 0));
        EXPECT_EQ(N(rows[r].boarded ? 2 : 0), N(g_world.dgroup.combat_state));
        EXPECT_EQ(N(77), N(g->enemy.hull));
        if (rows[r].boarded) {
            LOG_IS(L_RAMMED, lf(F_TAKES, 18), "box", L_GRAPPLED);
        } else if (rows[r].box) {
            LOG_IS(L_RAMMED, lf(F_TAKES, 18), "box");
        } else {
            LOG_IS(L_RAMMED, lf(F_TAKES, 18));
        }
        DRAWS(seed, rows[r].draws);
    }
}

// CR-6 (CP_232 F-3): the ram's start (type 3: no damage, no crit): tactic 6 kept, no draw;
// tactic 3 with hostility 65 tactic 0, 66 + d30, fight_started; hostility 66 kept, no draw; the
// song (0) never set.
UTEST(collide, CR_6_start)
{
    static const struct {
        uint8_t tactic;
        int16_t hostility;
        int draws;
    } rows[3] = {{6, 10, 0}, {3, 65, 1}, {3, 66, 0}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g->enemy_tactic = rows[r].tactic;
        g->hostility = rows[r].hostility;
        g->ship.ram_type = 3;
        g->ram_order = 1;
        g_world.dgroup.travel_song = 0;
        resolve(SEED);
        bool started = rows[r].tactic != 6;
        EXPECT_EQ(N(started ? 0 : 6), N(g->enemy_tactic));
        EXPECT_EQ(N(rows[r].draws != 0 ? 66 + roll_at(SEED, 1, 30) : rows[r].hostility),
                  N(g->hostility));
        EXPECT_EQ(N(started ? 1 : 0), N(g->fight_started));
        EXPECT_EQ(N(0), N(g_world.dgroup.travel_song));
        LOG_IS(L_RAMMED, L_GRAPPLED);
        DRAWS(SEED, rows[r].draws);
    }
}

// CR-7 (CP_232 F-3): our shear: enemy.speed 3 with its object at 5: 2 and 2; at 1: 2 and 1 kept;
// enemy.speed 0 kept, its object 0; rigging_hits_dealt FFh wraps to 0; the line; no draw.
UTEST(collide, CR_7_our_shear)
{
    static const struct {
        uint8_t speed;
        int16_t obj;
        uint8_t dealt;
        uint8_t speed_after;
        int16_t obj_after;
        uint8_t dealt_after;
    } rows[4] = {{3, 5, 0, 2, 2, 1}, {3, 1, 0, 2, 1, 1}, {0, 5, 0, 0, 0, 1}, {3, 5, 0xFF, 2, 2, 0}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g->enemy.speed = rows[r].speed;
        g_world.dgroup.enemy_obj.speed = rows[r].obj;
        g->rigging_hits_dealt = rows[r].dealt;
        g->ram_order = 2;
        g_prefs.sound = 1; // [DR-1.0.1 #375]
        resolve(SEED);
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] CL-2: a shear, no sound
        EXPECT_EQ(N(rows[r].speed_after), N(g->enemy.speed));
        EXPECT_EQ(N(rows[r].obj_after), N(g_world.dgroup.enemy_obj.speed));
        EXPECT_EQ(N(rows[r].dealt_after), N(g->rigging_hits_dealt));
        LOG_IS(L_SHEARED);
        DRAWS(SEED, 0);
    }
}

// CR-8 (CP_232 F-4): the ram back: type 0, an intent of 1 already, tactic 6: no draw for it (the
// crash or the enemy's ram); type 1 with level 10: d100 59 rams back, 60 not (the crash: its d30
// and crit).
UTEST(collide, CR_8_ram_back)
{
    static const struct {
        uint8_t type, intent, tactic;
        int32_t d100;
        bool rams;
        int draws;
    } rows[5] = {{0, 0, 0, -1, false, 2},
                 {1, 1, 0, -1, true, 1},
                 {1, 0, 6, -1, false, 1},
                 {1, 0, 0, 59, true, 2},
                 {1, 0, 0, 60, false, 3}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        Roll want[3];
        size_t n = 0;
        if (rows[r].d100 >= 0) {
            want[n++] = (Roll){1, 100, rows[r].d100, rows[r].d100};
        }
        int crit_at = rows[r].draws; // the crit's d10 is the row's last draw
        want[n++] = (Roll){crit_at, 10, 4, 4};
        uint32_t seed = seed_for(want, n);
        ASSERT_NE(N(0), N(seed));
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g->enemy.ram_type = rows[r].type;
        g->enemy_intent = rows[r].intent;
        g->enemy_tactic = rows[r].tactic;
        resolve(seed);
        if (rows[r].rams) {
            LOG_IS(L_THEY_RAMMED, lf(F_TOOK, 0));
        } else {
            LOG_IS(lf(F_CRASHED, 100));
        }
        DRAWS(seed, rows[r].draws);
        EXPECT_EQ(N(0), N(g->enemy_intent));
    }
}

// CR-9 (CP_232 F-4): the enemy's grapple (intent 3): "GRAPPLED!!", combat_state 2, enemy_fired 0;
// looted nothing; no draw. [DR-1.0.1 #252] Our speed 2 and the enemy's 3 at the bounce: both 0
// after it, an intent leaving no crash to stop them again (CP_232 F-2; the audit's DEL-488238f1).
UTEST(collide, CR_9_enemy_grapple)
{
    for (int looted = 0; looted < 2; looted++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g->enemy_intent = 3;
        g->enemy_fired = 1;
        g->flags = (uint8_t)looted;
        g_world.dgroup.ship_obj.speed = 2;
        g_world.dgroup.enemy_obj.speed = 3;
        resolve(SEED);
        EXPECT_EQ(N(0), N(g_world.dgroup.ship_obj.speed));
        EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.speed));
        if (looted == 0) {
            LOG_IS(L_GRAPPLED);
        } else {
            LOG_EMPTY();
        }
        EXPECT_EQ(N(looted == 0 ? 2 : 0), N(g_world.dgroup.combat_state));
        EXPECT_EQ(N(looted == 0 ? 0 : 1), N(g->enemy_fired));
        DRAWS(SEED, 0);
    }
}

// CR-10, CR-11 (CP_232 F-4; GD §13: the damage as the boarding's percentage): the enemy's ram at
// speed 5 (arcs 0): its lines in 0Eh, enemy_fired 0, damage 20, the crit's effect 6 on us (hull
// 70); type 1 boards on a d100 of 19, not 20; type 2 with our tonnage 19 no d100, with 20 a d100
// of 0 boards, 1 not; type 3 no damage, no draw, "GRAPPLED!!"; type 4 boarding twice "GRAPPLED!!".
UTEST(collide, CR_10_enemy_ram)
{
    static const struct {
        uint8_t type;
        int16_t tons;
        int32_t d100;
        bool boards;
        int draws;
    } rows[6] = {{1, 60, 19, true, 2}, {1, 60, 20, false, 2}, {2, 19, -1, false, 1},
                 {2, 20, 0, true, 2},  {2, 20, 1, false, 2},  {4, 60, 19, true, 2}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        Roll want[2] = {{1, 10, 6, 6}, {2, 100, rows[r].d100, rows[r].d100}};
        uint32_t seed = seed_for(want, rows[r].d100 >= 0 ? 2 : 1);
        ASSERT_NE(N(0), N(seed));
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g_world.dgroup.enemy_obj.speed = 5;
        g->ship.tonnage = rows[r].tons;
        g->enemy.ram_type = rows[r].type;
        g->enemy_intent = 1;
        g->enemy_fired = 1;
        g_prefs.sound = 1; // [DR-1.0.1 #375]
        resolve(seed);
        EXPECT_STREQ("sound 2", rec_text()); // [DR-1.0.1 #375] CL-3: their ram, the bounce
        EXPECT_EQ(N(70), N(g->ship.hull));
        EXPECT_EQ(N(0), N(g->enemy_fired));
        if (rows[r].type == 4) {
            LOG_IS(L_THEY_RAMMED, lf(F_TOOK, 20), L_HULL10, L_GRAPPLED, L_GRAPPLED);
        } else if (rows[r].boards) {
            LOG_IS(L_THEY_RAMMED, lf(F_TOOK, 20), L_HULL10, L_GRAPPLED);
        } else {
            LOG_IS(L_THEY_RAMMED, lf(F_TOOK, 20), L_HULL10);
        }
        EXPECT_EQ(N(rows[r].boards ? 2 : 0), N(g_world.dgroup.combat_state));
        DRAWS(seed, rows[r].draws);
    }
    begin();
    cbase();
    SF3_GAME *g = &g_world.game;
    g_world.dgroup.enemy_obj.speed = 5;
    g->enemy.ram_type = 3;
    g->enemy_intent = 1;
    resolve(SEED);
    EXPECT_EQ(N(100), N(g->ship.hull));
    LOG_IS(L_THEY_RAMMED, L_GRAPPLED);
    EXPECT_EQ(N(2), N(g_world.dgroup.combat_state));
    DRAWS(SEED, 0);
}

// CR-12 (CP_232 F-4): the enemy's shear with rigging_hits_taken 1: ship.speed 3 to 2, our object 4
// to 2, the line in 0Eh, 2; with 2 nothing; no draw. [DR-1.0.1 #252] ship.speed 1 to 0 and 0 kept,
// our object 4 to 0 each time (the byte less 1 only when not 0: the audit's CONST-ad59010a).
UTEST(collide, CR_12_enemy_shear)
{
    static const uint8_t low[2] = {1, 0};
    for (size_t i = 0; i < COUNT(low); i++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g->ship.speed = low[i];
        g_world.dgroup.ship_obj.speed = 4;
        g->rigging_hits_taken = 1;
        g->enemy_intent = 2;
        g_prefs.sound = 1; // [DR-1.0.1 #375]
        resolve(SEED);
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] CL-2: their shear, no sound
        EXPECT_EQ(N(0), N(g->ship.speed));
        EXPECT_EQ(N(0), N(g_world.dgroup.ship_obj.speed));
        EXPECT_EQ(N(2), N(g->rigging_hits_taken));
        LOG_IS(L_THEY_SHEARED);
    }
    for (uint8_t taken = 1; taken <= 2; taken++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g->ship.speed = 3;
        g_world.dgroup.ship_obj.speed = 4;
        g->rigging_hits_taken = taken;
        g->enemy_intent = 2;
        resolve(SEED);
        bool cut = taken == 1;
        EXPECT_EQ(N(cut ? 2 : 3), N(g->ship.speed));
        EXPECT_EQ(N(cut ? 2 : 4), N(g_world.dgroup.ship_obj.speed));
        EXPECT_EQ(N(2), N(g->rigging_hits_taken));
        if (cut) {
            LOG_IS(L_THEY_SHEARED);
        } else {
            LOG_EMPTY();
        }
        DRAWS(SEED, 0);
    }
}

// CR-13 (CP_232 F-5): the crash, the crits draw-free and the loop's d20s 5 or more. A (61/60):
// the enemy's hull 0, 1, 2, 7: ours less 1, 1, 2, 7, the enemy's SAR 1, the loop at 0 and 1 (n 4),
// else n the floored hull. B (59/60): our hull -4, 1, 2, 9: the enemy's less it (no floor), ours
// SAR 1, the loop at -4 and 1 (n 4), else n our hull SAR 1. C (60/60), our hull 40, the first
// crit's effect 1 on us: ours (40 - 5) SAR 1 = 17, the enemy's 50, n 20. Tactic 6: hostility 90
// kept, no draw; tactic 3: 90 + d30, tactic 0; fight_started kept.
UTEST(collide, CR_13_crash)
{
    static const struct {
        int16_t ours_t, theirs_t, ours_h, theirs_h;
        int16_t ours_after, theirs_after;
        int n;
        bool loop;
    } rows[8] = {{61, 60, 100, 0, 99, 0, 4, true},    {61, 60, 100, 1, 99, 0, 4, true},
                 {61, 60, 100, 2, 98, 1, 2, false},   {61, 60, 100, 7, 93, 3, 7, false},
                 {59, 60, -4, 100, -2, 104, 4, true}, {59, 60, 1, 100, 0, 99, 4, true},
                 {59, 60, 2, 100, 1, 98, 1, false},   {59, 60, 9, 100, 4, 91, 4, false}};
    static const Roll want[5] = {
        {1, 10, 4, 4}, {2, 20, 5, 19}, {3, 20, 5, 19}, {4, 20, 5, 19}, {5, 20, 5, 19}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g->ship.tonnage = rows[r].ours_t;
        g->enemy.tonnage = rows[r].theirs_t;
        g->ship.hull = rows[r].ours_h;
        g->enemy.hull = rows[r].theirs_h;
        g->hostility = 90;
        party_now();
        g_prefs.sound = (uint8_t)(r % 2 == 0); // [DR-1.0.1 #375]
        resolve(seed);
        EXPECT_STREQ(r % 2 == 0 ? "sound 2 sound 3" : "", rec_text()); // [DR-1.0.1 #375] CL-4
        EXPECT_EQ(N(rows[r].ours_after), N(g->ship.hull));
        EXPECT_EQ(N(rows[r].theirs_after), N(g->enemy.hull));
        LOG_IS(lf(F_CRASHED, rows[r].n));
        DRAWS(seed, rows[r].loop ? 5 : 1);
        EXPECT_EQ(N(90), N(g->hostility));
        EXPECT_EQ(N(6), N(g->enemy_tactic));
        EXPECT_EQ(N(0), N(g->fight_started));
        EXPECT_EQ(N(203), N(g->crew_hp[3]));
        EXPECT_TRUE(party_is("CR-13"));
        EXPECT_TRUE(shook());
    }
    // C: two crits, the first effect 1 on us.
    static const Roll c_want[2] = {{1, 10, 1, 1}, {2, 10, 4, 4}};
    uint32_t c_seed = SEED_OF(c_want);
    ASSERT_NE(N(0), N(c_seed));
    begin();
    cbase();
    SF3_GAME *g = &g_world.game;
    g->enemy.tonnage = 60;
    g->ship.hull = 40;
    resolve(c_seed);
    EXPECT_EQ(N(17), N(g->ship.hull));
    EXPECT_EQ(N(50), N(g->enemy.hull));
    LOG_IS(L_HULL5, lf(F_CRASHED, 20));
    DRAWS(c_seed, 2);
    // Tactic 3: the d30 first, then the crit.
    static const Roll t_want[1] = {{2, 10, 4, 4}};
    uint32_t t_seed = SEED_OF(t_want);
    ASSERT_NE(N(0), N(t_seed));
    begin();
    cbase();
    g->enemy_tactic = 3;
    g->hostility = 90;
    g->enemy.hull = 7;
    resolve(t_seed);
    EXPECT_EQ(N(90 + roll_at(t_seed, 1, 30)), N(g->hostility));
    EXPECT_EQ(N(0), N(g->enemy_tactic));
    EXPECT_EQ(N(0), N(g->fight_started));
    EXPECT_EQ(N(93), N(g->ship.hull));
    LOG_IS(lf(F_CRASHED, 7));
    DRAWS(t_seed, 2);
}

// CR-14 (CP_232 F-5; GD §13): the crash's loop on our crew (crash A, the enemy's hull 1):
// encounter_crew 3 with d20s 4, 5, 4: members 0 and 2 lose 6d10 (crew_hp only), member 1 and 3
// kept, n 3; encounter_crew 0: no loop draw, n 0; encounter_crew 120 (the table's last) runs
// through.
UTEST(collide, CR_14_crew_loop)
{
    static const Roll want[4] = {{1, 10, 4, 4}, {2, 20, 4, 4}, {9, 20, 5, 5}, {10, 20, 4, 4}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    cbase();
    SF3_GAME *g = &g_world.game;
    g->enemy.hull = 1;
    g_party.encounter_crew = 3;
    party_now();
    resolve(seed);
    int lost0 = 0;
    int lost2 = 0;
    for (int i = 0; i < 6; i++) {
        lost0 += roll_at(seed, 3 + i, 10) + 1;
        lost2 += roll_at(seed, 11 + i, 10) + 1;
    }
    EXPECT_GT(N(lost0), N(5));
    EXPECT_EQ(N(200 - lost0), N(g->crew_hp[0]));
    EXPECT_EQ(N(201), N(g->crew_hp[1]));
    EXPECT_EQ(N(202 - lost2), N(g->crew_hp[2]));
    EXPECT_EQ(N(203), N(g->crew_hp[3]));
    EXPECT_TRUE(party_is("CR-14"));
    LOG_IS(lf(F_CRASHED, 3));
    DRAWS(seed, 16);

    static const Roll z_want[1] = {{1, 10, 4, 4}};
    uint32_t z_seed = SEED_OF(z_want);
    ASSERT_NE(N(0), N(z_seed));
    begin();
    cbase();
    g->enemy.hull = 1;
    g_party.encounter_crew = 0;
    resolve(z_seed);
    LOG_IS(lf(F_CRASHED, 0));
    DRAWS(z_seed, 1);
    EXPECT_EQ(N(200), N(g->crew_hp[0]));

    begin();
    cbase();
    g->enemy.hull = 1;
    g_party.encounter_crew = 120;
    resolve(z_seed);
    LOG_IS(lf(F_CRASHED, 120));
}

// CR-15 (CP_232 F-2-F-4): the order: the lookout's two air lines, our ram (speed 3: 18), then the
// enemy's ram back (type 1, tactic 0, d100 0) and ram (speed 0: 0); intent and order 0.
UTEST(collide, CR_15_order)
{
    static const Roll want[3] = {{1, 10, 4, 4}, {2, 100, 0, 0}, {3, 10, 4, 4}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    cbase();
    SF3_GAME *g = &g_world.game;
    g_party.crew_positions[5] = 6;
    g_world.dgroup.ship_obj.speed = 3;
    g->ram_order = 1;
    g->enemy.ram_type = 1;
    g->enemy_tactic = 0;
    resolve(seed);
    LOG_IS(L_AIR_MIXED, "line 14: CAPT, WE HAVE ENOUGH FOR 3 MONTHS, AND 0 DAYS OF GOOD AIR.",
           L_RAMMED, lf(F_TAKES, 18), L_THEY_RAMMED, lf(F_TOOK, 0));
    DRAWS(seed, 3);
    EXPECT_EQ(N(0), N(g->ram_order));
    EXPECT_EQ(N(0), N(g->enemy_intent));
    EXPECT_EQ(N(1), N(g->fight_started));
}

// BR-1 (GD:PD-77; CP_232 D-10): the lookout 6, ship.crew 0 against 1: (i) the base: ours 90 good,
// the enemy's 120 fouled, "... 3 MONTHS, AND 0 DAYS OF GOOD AIR."; (ii) airs 1/1 with our quality
// 1: shares 1 floored to 2: ours 1 good, the enemy's 2 fouled, "... 0 MONTHS, AND 1 DAYS OF GOOD
// AIR."; crew 0 and 1 give the same World, lines and colours; no draw, no fatal.
UTEST(collide, BR_1_air_no_crew)
{
    for (int v = 0; v < 2; v++) {
        World after[2];
        for (uint8_t crew = 0; crew < 2; crew++) {
            begin();
            cbase();
            SF3_GAME *g = &g_world.game;
            g_party.crew_positions[5] = 6;
            g->ship.crew = crew;
            if (v == 1) {
                g->ship.air = 1;
                g->enemy.air = 1;
                g->ship.air_quality = 1;
            }
            mix();
            EXPECT_EQ(N(v == 0 ? 90 : 1), N(g->ship.air));
            EXPECT_EQ(N(0), N(g->ship.air_quality));
            EXPECT_EQ(N(v == 0 ? 120 : 2), N(g->enemy.air));
            EXPECT_EQ(N(1), N(g->enemy.air_quality));
            if (v == 0) {
                LOG_IS(L_AIR_MIXED,
                       "line 14: CAPT, WE HAVE ENOUGH FOR 3 MONTHS, AND 0 DAYS OF GOOD AIR.");
            } else {
                LOG_IS(L_AIR_MIXED,
                       "line 14: CAPT, WE HAVE ENOUGH FOR 0 MONTHS, AND 1 DAYS OF GOOD AIR.");
            }
            DRAWS(SEED, 0);
            g->ship.crew = 0;
            memcpy(&after[crew], &g_world, sizeof(World));
        }
        EXPECT_EQ(0, memcmp(&after[0], &after[1], sizeof(World)));
    }
}

// BR-2 (GD:PD-78; CP_232 D-10): effect 2 for each ship with encounter_crew 0 and 2: one draw,
// both tables, the party and the rest unchanged, no line; with 3 (the first index below 2, the
// second 2): two draws, entry 2 -10, the rest kept, "CREW MEMBER KILLED!" in 0Eh for ours only.
UTEST(collide, BR_2_crew_two)
{
    static const Roll want[2] = {{1, 3, 0, 1}, {2, 3, 2, 2}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    for (int16_t e = 0; e < 2; e++) {
        static const int16_t counts[3] = {0, 2, 3};
        for (size_t c = 0; c < COUNT(counts); c++) {
            begin();
            cbase();
            g_party.encounter_crew = counts[c];
            want_now();
            party_now();
            crit(seed, 2, e);
            if (counts[c] < 3) {
                EXPECT_TRUE(world_is("BR-2"));
                LOG_EMPTY();
                DRAWS(seed, 1);
            } else {
                if (e == 0) {
                    want_w.game.crew_hp[2] = -10;
                    LOG_IS(L_KILLED);
                } else {
                    want_w.enemy_crew_hp[2] = -10;
                    LOG_EMPTY();
                }
                EXPECT_TRUE(world_is("BR-2"));
                DRAWS(seed, 2);
            }
            EXPECT_TRUE(party_is("BR-2"));
        }
    }
}

// BR-3 (GD:PD-79; CP_232 D-10): a shear (ram_order 2, then enemy_intent 2) with fire_arc 1,
// collision preset 9, enemy.speed and ship.speed 3. Speeds (0, 0): nothing moved, collision 9 kept
// (no test), the shake, the air mixed (90 good, 120 fouled), our shear (enemy.speed 2,
// rigging_hits_dealt 1) or theirs (ship.speed 2, rigging_hits_taken 1) with its line; both orders
// 0; no draw. (3, 0): ours to (0, 264), the enemy kept, our speed 3 under the order, 2 under the
// intent; (0, 2) the enemy (heading 200h) to (0, -164), its speed 2 kept, ours kept. Each (0, 0)
// row then calls again on the unmoved ships (the enemy's hull 7): the bounce (ours to (0, -65)),
// crash A (our hull 93, the enemy's 3, a draw-free crit), its line in 04h, one draw.
UTEST(collide, BR_3_shear_stopped)
{
    static const Roll want[1] = {{1, 10, 4, 4}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    for (int intent = 0; intent < 2; intent++) {
        static const struct {
            int16_t o, e;
            SPACE_POS ours, theirs;
        } rows[3] = {{0, 0, {0, 0, 3, 4, 5, 6}, {0, 100, 3, 4, 5, 6}},
                     {3, 0, {0, 264, 3, 4, 5, 6}, {0, 100, 3, 4, 5, 6}},
                     {0, 2, {0, 0, 3, 4, 5, 6}, {0, -164, 3, 4, 5, 6}}};
        for (size_t r = 0; r < COUNT(rows); r++) {
            begin();
            cbase();
            WorldDgroup *d = &g_world.dgroup;
            SF3_GAME *g = &g_world.game;
            g->fire_arc = 1;
            g->collision = 9;
            g->enemy.speed = 3;
            g->ship.speed = 3;
            d->ship_obj.speed = rows[r].o;
            d->enemy_obj.speed = rows[r].e;
            d->enemy_obj.heading = 0x200;
            if (intent == 0) {
                g->ram_order = 2;
            } else {
                g->enemy_intent = 2;
            }
            resolve(seed);
            EXPECT_EQ(0, memcmp(&rows[r].ours, &d->ship_obj.pos, sizeof(SPACE_POS)));
            EXPECT_EQ(0, memcmp(&rows[r].theirs, &d->enemy_obj.pos, sizeof(SPACE_POS)));
            EXPECT_EQ(N(r == 0 ? 9 : 0), N(g->collision));
            EXPECT_TRUE(shook());
            EXPECT_EQ(N(90), N(g->ship.air));
            EXPECT_EQ(N(120), N(g->enemy.air));
            if (intent == 0) {
                LOG_IS(L_SHEARED);
                EXPECT_EQ(N(2), N(g->enemy.speed));
                EXPECT_EQ(N(1), N(g->rigging_hits_dealt));
                EXPECT_EQ(N(rows[r].o), N(d->ship_obj.speed));
            } else {
                LOG_IS(L_THEY_SHEARED);
                EXPECT_EQ(N(2), N(g->ship.speed));
                EXPECT_EQ(N(1), N(g->rigging_hits_taken));
                EXPECT_EQ(N(rows[r].o != 0 ? 2 : 0), N(d->ship_obj.speed));
            }
            EXPECT_EQ(N(rows[r].e), N(d->enemy_obj.speed));
            EXPECT_EQ(N(0), N(g->ram_order));
            EXPECT_EQ(N(0), N(g->enemy_intent));
            DRAWS(seed, 0);
            if (r != 0) {
                continue;
            }
            g->enemy.hull = 7;
            g->enemy_helm = 5;
            resolve(seed);
            SPACE_POS bounced = {0, -65, 3, 4, 5, 6};
            EXPECT_EQ(0, memcmp(&bounced, &d->ship_obj.pos, sizeof(SPACE_POS)));
            EXPECT_EQ(N(0), N(d->ship_obj.heading));
            EXPECT_EQ(N(0), N(d->ship_obj.speed));
            EXPECT_EQ(N(0), N(d->enemy_obj.speed));
            EXPECT_EQ(N(0), N(g->enemy_helm));
            EXPECT_EQ(N(93), N(g->ship.hull));
            EXPECT_EQ(N(3), N(g->enemy.hull));
            LOG_IS(lf(F_CRASHED, 7));
            DRAWS(seed, 1);
        }
    }
}

// --------------------------------------------------------------------------- air_mix_grappled

// AM-1 (CP_232 F-7): our quality 0: pool 300, ours 90 good, the enemy's 120 fouled; 1: pool 150,
// 45 good and 60 fouled; the enemy's quality 0 with ours 1: as 1 (ours tested twice).
UTEST(collide, AM_1_pool)
{
    static const struct {
        uint8_t ours_q, theirs_q;
        int16_t ours, theirs;
    } rows[3] = {{0, 1, 90, 120}, {1, 1, 45, 60}, {1, 0, 45, 60}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g->ship.air_quality = rows[r].ours_q;
        g->enemy.air_quality = rows[r].theirs_q;
        mix();
        EXPECT_EQ(N(rows[r].ours), N(g->ship.air));
        EXPECT_EQ(N(0), N(g->ship.air_quality));
        EXPECT_EQ(N(rows[r].theirs), N(g->enemy.air));
        EXPECT_EQ(N(1), N(g->enemy.air_quality));
        LOG_EMPTY();
    }
}

// The air of our quality 1 with the pool a + e: our and the enemy's air and quality.
static void am_row(int16_t a, int16_t e, int16_t oa, uint8_t oq, int16_t ea, uint8_t eq)
{
    begin();
    cbase();
    SF3_GAME *g = &g_world.game;
    g->ship.air = a;
    g->enemy.air = e;
    g->ship.air_quality = 1;
    mix();
    if (g->ship.air != oa || g->ship.air_quality != oq || g->enemy.air != ea ||
        g->enemy.air_quality != eq) {
        fprintf(stderr, "air %d/%d: ours %d q%d, theirs %d q%d\n", a, e, g->ship.air,
                g->ship.air_quality, g->enemy.air, g->enemy.air_quality);
    }
}

#define AM_IS(oa, oq, ea, eq)                                                                      \
    do {                                                                                           \
        EXPECT_EQ(N(oa), N(g_world.game.ship.air));                                                \
        EXPECT_EQ(N(oq), N(g_world.game.ship.air_quality));                                        \
        EXPECT_EQ(N(ea), N(g_world.game.enemy.air));                                               \
        EXPECT_EQ(N(eq), N(g_world.game.enemy.air_quality));                                       \
    } while (0)

// AM-2 (CP_232 F-7): pct 60 with our quality 1: pool 50, our share 30 = the need (crew 30) fouled;
// 52, 31 good (15); pool 320, the enemy's share 128 = its need fouled; 321, 129 good (64).
UTEST(collide, AM_2_needs)
{
    am_row(50, 0, 30, 1, 20, 1);
    AM_IS(30, 1, 20, 1);
    am_row(52, 0, 15, 0, 21, 1);
    AM_IS(15, 0, 21, 1);
    am_row(320, 0, 96, 0, 128, 1);
    AM_IS(96, 0, 128, 1);
    am_row(321, 0, 96, 0, 64, 0);
    AM_IS(96, 0, 64, 0);
}

// AM-3 (CP_232 F-7): pool 3: our share 1 floored to 2, the enemy's 3 - 1 = 2 (from the unfloored
// share); pool 4: 2 and 2 kept; all fouled.
UTEST(collide, AM_3_floors)
{
    am_row(3, 0, 2, 1, 2, 1);
    AM_IS(2, 1, 2, 1);
    am_row(4, 0, 2, 1, 2, 1);
    AM_IS(2, 1, 2, 1);
}

// AM-4 (CP_232 F-7): our tonnage 1 (pct 2), pool 2500 (our share 50): crew 106 a need of 106
// (fouled 50), crew 107 a need of 1 (good 25).
UTEST(collide, AM_4_need_one)
{
    for (int c = 0; c < 2; c++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g->ship.tonnage = 1;
        g->ship.crew = (uint8_t)(106 + c);
        g->ship.air = 2500;
        g->enemy.air = 0;
        g->ship.air_quality = 1;
        mix();
        EXPECT_EQ(N(c == 0 ? 50 : 25), N(g->ship.air));
        EXPECT_EQ(N(c == 0 ? 1 : 0), N(g->ship.air_quality));
    }
}

// AM-5 (CP_232 F-7): pool 1000, pct 60: our share's product cut to 16 bits, -55, floored to 2
// fouled; the enemy's 1055, 527 good.
UTEST(collide, AM_5_cut)
{
    am_row(1000, 0, 2, 1, 527, 0);
    AM_IS(2, 1, 527, 0);
}

// AM-6 (CP_232 F-7): the lookout 0: no line; 6: the mixed line, then the captain's 26 bytes
// (no NUL) and 1 month 15 days (air 45) or 3 and 0 (air 90) of good air, in 14h; wider than 300
// px, textwin_print splits it once at its last fitting space (TA-1.0.1.3's rule).
UTEST(collide, AM_6_lines)
{
    static const char name26[27] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    for (int k = 0; k < 3; k++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g_party.crew_positions[5] = (uint8_t)(k == 0 ? 0 : 6);
        memcpy(g_party.crew[0].name, name26, 26);
        if (k == 2) {
            g->ship.air_quality = 1;
        }
        mix();
        if (k == 0) {
            LOG_EMPTY();
        } else if (k == 1) {
            LOG_IS(L_AIR_MIXED,
                   "line 14: ABCDEFGHIJKLMNOPQRSTUVWXYZ, WE HAVE ENOUGH FOR 3 MONTHS, AND 0 DAYS "
                   "OF GOOD",
                   "line 14: AIR.");
        } else {
            LOG_IS(L_AIR_MIXED,
                   "line 14: ABCDEFGHIJKLMNOPQRSTUVWXYZ, WE HAVE ENOUGH FOR 1 MONTHS, AND 15 DAYS "
                   "OF",
                   "line 14: GOOD AIR.");
        }
    }
}

// AM-7 (CP_232 F-7): the enemy's tonnage 511: its need 1635 (share 270 fouled); 512: << 6 wraps,
// -1638, any share good (135). Our share 30 = our need, fouled.
UTEST(collide, AM_7_wrap)
{
    for (int k = 0; k < 2; k++) {
        begin();
        cbase();
        SF3_GAME *g = &g_world.game;
        g->enemy.tonnage = (int16_t)(511 + k);
        mix();
        AM_IS(30, 1, k == 0 ? 270 : 135, k == 0 ? 1 : 0);
    }
}

// ---------------------------------------------------------------------------- debris_hit_ship

// DH-1 (CP_232 F-6): collision_debris 2 and 11, a draw below 4000h and at or above it,
// asteroid_hits FFh: the line in 0Eh, our hull - 1 or - 2, asteroid_hits 0, the shake, that
// piece's view 0 with its speed kept, the other pieces kept; one draw.
UTEST(collide, DH_1_debris)
{
    static const uint8_t pieces[2] = {2, 11};
    for (size_t p = 0; p < COUNT(pieces); p++) {
        for (int high = 0; high < 2; high++) {
            uint32_t seed = seed_high(high != 0);
            ASSERT_NE(N(0), N(seed));
            begin();
            cbase();
            WorldDgroup *d = &g_world.dgroup;
            for (int i = 0; i < 12; i++) {
                d->debris[i].view = 1;
                d->debris[i].speed = (int16_t)(10 + i);
            }
            g_world.game.collision_debris = pieces[p];
            d->asteroid_hits = 0xFF;
            want_now();
            want_w.game.ship.hull = (int16_t)(high != 0 ? 98 : 99);
            want_w.dgroup.asteroid_hits = 0;
            want_w.dgroup.debris[pieces[p]].view = 0;
            g_rand.seed = seed;
            log_n = 0;
            shake_arm();
            g_prefs.sound = (uint8_t)(1 - high); // [DR-1.0.1 #375]
            debris_hit_ship();
            EXPECT_TRUE(world_is("DH-1"));
            EXPECT_STREQ(high == 0 ? "sound 1" : "", rec_text()); // [DR-1.0.1 #375] CL-5
            LOG_IS(L_DEBRIS);
            EXPECT_TRUE(shook());
            DRAWS(seed, 1);
        }
    }
}

// ----------------------------------------------------------------------- ship_critical_damage

// CD-0 (CP_232 F-8): roll 10 and -1 nothing, no draw; 9 (ours, the helmsman not found) position 2
// 0 without a line; 0 (ours) one draw, crew_hp at the drawn index -10.
UTEST(collide, CD_0_rolls)
{
    static const int16_t none[2] = {10, -1};
    for (size_t r = 0; r < COUNT(none); r++) {
        for (int16_t e = 0; e < 2; e++) {
            begin();
            cbase();
            want_now();
            party_now();
            crit(SEED, none[r], e);
            EXPECT_TRUE(world_is("CD-0"));
            EXPECT_TRUE(party_is("CD-0"));
            LOG_EMPTY();
            DRAWS(SEED, 0);
        }
    }
    begin();
    cbase();
    crit(SEED, 9, 0);
    EXPECT_EQ(N(0), N(g_party.crew_positions[2]));
    LOG_EMPTY();
    DRAWS(SEED, 0);
    begin();
    cbase();
    crit(SEED, 0, 0);
    EXPECT_EQ(N(-10), N(g_world.game.crew_hp[roll_at(SEED, 1, 4)]));
    DRAWS(SEED, 1);
}

// CD-1 (CP_232 F-8): effect 0. Ours (encounter_crew 4, officers_alive 2): i 1 the officer's hp
// - 50 and crew_hp[1] -10; i 2 and 3 crew_hp alone. The enemy's (count 5, tactic 0): i 0 and 4
// enemy_crew_hp[i] -10; i 1 also tactic 6. One draw, no line.
UTEST(collide, CD_1_crew)
{
    static const int ours[3] = {1, 2, 3};
    for (size_t r = 0; r < COUNT(ours); r++) {
        Roll want[1] = {{1, 4, ours[r], ours[r]}};
        uint32_t seed = seed_for(want, 1);
        ASSERT_NE(N(0), N(seed));
        begin();
        cbase();
        want_now();
        party_now();
        want_w.game.crew_hp[ours[r]] = -10;
        if (ours[r] == 1) {
            want_p.crew[1].hp = (int16_t)(31 - 50);
        }
        crit(seed, 0, 0);
        EXPECT_TRUE(world_is("CD-1"));
        EXPECT_TRUE(party_is("CD-1"));
        LOG_EMPTY();
        DRAWS(seed, 1);
    }
    static const int theirs[3] = {0, 1, 4};
    for (size_t r = 0; r < COUNT(theirs); r++) {
        Roll want[1] = {{1, 5, theirs[r], theirs[r]}};
        uint32_t seed = seed_for(want, 1);
        ASSERT_NE(N(0), N(seed));
        begin();
        cbase();
        g_world.game.enemy_tactic = 0;
        want_now();
        want_w.enemy_crew_hp[theirs[r]] = -10;
        if (theirs[r] == 1) {
            want_w.game.enemy_tactic = 6;
        }
        crit(seed, 0, 1);
        EXPECT_TRUE(world_is("CD-1"));
        LOG_EMPTY();
        DRAWS(seed, 1);
    }
}

// CD-2 (CP_232 F-8; GD §13): effect 2 with encounter_crew 5, officers_alive 5: draws 1, 0, 3:
// three draws, crew_hp[3] -10, the party kept, "CREW MEMBER KILLED!" in 0Eh; a first 2: one draw;
// the enemy's (its count 2) a draw of 4 from our count: enemy_crew_hp[4] -10, no line.
UTEST(collide, CD_2_sailor)
{
    static const Roll three[3] = {{1, 5, 1, 1}, {2, 5, 0, 0}, {3, 5, 3, 3}};
    uint32_t seed = SEED_OF(three);
    ASSERT_NE(N(0), N(seed));
    begin();
    cbase();
    g_party.encounter_crew = 5;
    g_party.officers_alive = 5;
    want_now();
    party_now();
    want_w.game.crew_hp[3] = -10;
    crit(seed, 2, 0);
    EXPECT_TRUE(world_is("CD-2"));
    EXPECT_TRUE(party_is("CD-2"));
    LOG_IS(L_KILLED);
    DRAWS(seed, 3);

    static const Roll two[1] = {{1, 5, 2, 2}};
    seed = SEED_OF(two);
    ASSERT_NE(N(0), N(seed));
    begin();
    cbase();
    g_party.encounter_crew = 5;
    crit(seed, 2, 0);
    EXPECT_EQ(N(-10), N(g_world.game.crew_hp[2]));
    LOG_IS(L_KILLED);
    DRAWS(seed, 1);

    static const Roll four[1] = {{1, 5, 4, 4}};
    seed = SEED_OF(four);
    ASSERT_NE(N(0), N(seed));
    begin();
    cbase();
    g_party.encounter_crew = 5;
    g_world.enemy_crew.enemy_crew_count = 2;
    want_now();
    want_w.enemy_crew_hp[4] = -10;
    crit(seed, 2, 1);
    EXPECT_TRUE(world_is("CD-2"));
    LOG_EMPTY();
    DRAWS(seed, 1);
}

// CD-3's records: record i encoded from distinct values.
static void cargo_rec(int i, uint8_t *out)
{
    CARGO c;
    memset(&c, 0, sizeof c);
    c.id = (int16_t)(1000 + i);
    c.item = (int16_t)(i * 3);
    c.quantity = (uint16_t)(7 * i + 1);
    c.amount = (uint16_t)(i ^ 0x5A5A);
    c.price = 100000 + i;
    snprintf(c.name, sizeof c.name, "CARGO %d", i);
    c.kind = (uint8_t)i;
    world_cargo_write(&c, out);
}

static char cur[PATH_LEN];
static char sav[PATH_LEN];

// SCRATCH/<leaf>/current fresh as the current game, with DEFAULT.CRG of count n and records 0 to
// n - 1 when n is not negative (none for -1).
static bool cargo_place(const char *leaf, int n)
{
    char root[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(cur, sizeof cur, "%s/current", root);
    snprintf(sav, sizeof sav, "%s/save", root);
    if (!host_remove_tree(root) || !host_make_dirs(cur) || !host_make_dirs(sav)) {
        return false;
    }
    static FilesPlaces p;
    p.save_folder = sav;
    p.current_folder = cur;
    files_set_places(&p);
    if (n < 0) {
        return true;
    }
    size_t size = 2 + (size_t)n * CARGO_SIZE;
    uint8_t *b = calloc(size, 1);
    if (b == NULL) {
        return false;
    }
    b[0] = (uint8_t)(n & 0xFF);
    b[1] = (uint8_t)(n >> 8);
    for (int i = 0; i < n; i++) {
        cargo_rec(i, b + 2 + (size_t)i * CARGO_SIZE);
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRG", cur);
    bool ok = host_save_file(path, b, size);
    free(b);
    return ok;
}

// DEFAULT.CRG holds count n - 1 and records 0 to n - 1 but k.
static bool cargo_lost(int n, int k)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRG", cur);
    size_t size = 0;
    uint8_t *got = host_load_file(path, &size);
    if (got == NULL) {
        fprintf(stderr, "no DEFAULT.CRG\n");
        return false;
    }
    bool ok = size == 2 + (size_t)(n - 1) * CARGO_SIZE && got[0] == (uint8_t)((n - 1) & 0xFF) &&
              got[1] == (uint8_t)((n - 1) >> 8);
    uint8_t rec[CARGO_SIZE];
    for (int i = 0, j = 0; ok && i < n; i++) {
        if (i == k) {
            continue;
        }
        cargo_rec(i, rec);
        ok = memcmp(rec, got + 2 + (size_t)j * CARGO_SIZE, CARGO_SIZE) == 0;
        if (!ok) {
            fprintf(stderr, "record %d not at %d\n", i, j);
        }
        j++;
    }
    host_free(got);
    return ok;
}

// CD-3 (CP_232 F-8, F-10; GD:PD-76, AD-21): effect 3 ours with a d100 of 79: n 3 with k 0, 1, 2:
// record k lost, the later ones moved down, count 2, "CARGO DAMAGED." in 07h, two draws; n 0 and no
// file: nothing more after the d100 (no k draw, no line); n 352 with k 0: record 351 at 350.
// [DR-1.0.1 #248] n 706 with k 0 and k 704 (CP_248 CD-3): C4's load takes every record now, so the
// hold past 704 lines loses record k and moves the rest at full width (705 records saved).
UTEST(collide, CD_3_cargo)
{
    static const struct {
        int n, k;
    } rows[6] = {{3, 0}, {3, 1}, {3, 2}, {352, 0}, {706, 0}, {706, 704}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        Roll want[2] = {{1, 100, 79, 79}, {2, rows[r].n, rows[r].k, rows[r].k}};
        uint32_t seed = seed_for(want, 2);
        ASSERT_NE(N(0), N(seed));
        begin();
        cbase();
        char leaf[32];
        snprintf(leaf, sizeof leaf, "cd3_%zu", r);
        ASSERT_TRUE(cargo_place(leaf, rows[r].n));
        want_now();
        party_now();
        crit(seed, 3, 0);
        EXPECT_TRUE(cargo_lost(rows[r].n, rows[r].k));
        EXPECT_TRUE(world_is("CD-3"));
        EXPECT_TRUE(party_is("CD-3"));
        LOG_IS(L_CARGO);
        DRAWS(seed, 2);
    }
    static const Roll d79[1] = {{1, 100, 79, 79}};
    uint32_t seed = SEED_OF(d79);
    ASSERT_NE(N(0), N(seed));
    for (int n = -1; n <= 0; n++) {
        begin();
        cbase();
        ASSERT_TRUE(cargo_place(n < 0 ? "cd3_none" : "cd3_zero", n));
        want_now();
        crit(seed, 3, 0);
        EXPECT_TRUE(world_is("CD-3"));
        LOG_EMPTY();
        DRAWS(seed, 1);
    }
}

// CD-4 (CP_232 F-8): effect 3 with a d100 of 80: the helmsman (position 2's id 3) at officer 2 of
// 3: hp - 50, spell_lock 1, position 0, "HELMSMAN BADLY HURT!"; at index 3 of 3 (id 4): only
// position 0 and the line. The enemy's: d100 79 nothing; 80 enemy_crew_hp[1] -10, tactic 6.
UTEST(collide, CD_4_helmsman)
{
    static const Roll d80[1] = {{1, 100, 80, 80}};
    uint32_t seed = SEED_OF(d80);
    ASSERT_NE(N(0), N(seed));
    for (int at = 2; at <= 3; at++) {
        begin();
        cbase();
        g_party.officers_alive = 3;
        g_party.crew_positions[2] = (uint8_t)(at + 1);
        want_now();
        party_now();
        want_p.crew_positions[2] = 0;
        if (at == 2) {
            want_p.crew[2].hp = (int16_t)(32 - 50);
            want_p.crew[2].spell_lock = 1;
        }
        crit(seed, 3, 0);
        EXPECT_TRUE(world_is("CD-4"));
        EXPECT_TRUE(party_is("CD-4"));
        LOG_IS(L_HELMSMAN);
        DRAWS(seed, 1);
    }
    for (int k = 0; k < 2; k++) {
        Roll want[1] = {{1, 100, 79 + k, 79 + k}};
        uint32_t s = seed_for(want, 1);
        ASSERT_NE(N(0), N(s));
        begin();
        cbase();
        g_world.game.enemy_tactic = 0;
        want_now();
        if (k == 1) {
            want_w.enemy_crew_hp[1] = -10;
            want_w.game.enemy_tactic = 6;
        }
        crit(s, 3, 1);
        EXPECT_TRUE(world_is("CD-4"));
        LOG_EMPTY();
        DRAWS(s, 1);
    }
}

// CD-5 (CP_232 F-8; GD §13): effect 5. Ours: maneuver 3 penalty 2: 2 and 3, "RIGGING DAMAGED."; 2
// 2 and FFh 0 (signed) refused: a d10 (4: nothing). The enemy's likewise without a line, its
// penalty read signed (3 against FFh: 2, 0). A chain: refused to 8, refused (speed 2 = penalty 2),
// to 6: hull - 10 and its line after two draws.
UTEST(collide, CD_5_rigging)
{
    static const Roll reroll[1] = {{1, 10, 4, 4}};
    uint32_t seed = SEED_OF(reroll);
    ASSERT_NE(N(0), N(seed));
    static const struct {
        uint8_t maneuver, penalty;
        bool cut;
    } rows[4] = {{3, 2, true}, {2, 2, false}, {0xFF, 0, false}, {3, 0xFF, true}};
    for (int16_t e = 0; e < 2; e++) {
        for (size_t r = 0; r < COUNT(rows); r++) {
            if (e == 0 && r == 3) {
                continue;
            }
            begin();
            cbase();
            SF3_GAME *g = &g_world.game;
            if (e == 0) {
                g->ship.maneuver = rows[r].maneuver;
                g->maneuver_penalty = (int8_t)(rows[r].penalty == 0xFF ? -1 : rows[r].penalty);
            } else {
                g->enemy.maneuver = rows[r].maneuver;
                g->enemy_maneuver_penalty = rows[r].penalty;
            }
            want_now();
            if (rows[r].cut) {
                if (e == 0) {
                    want_w.game.ship.maneuver = (uint8_t)(rows[r].maneuver - 1);
                    want_w.game.maneuver_penalty = (int8_t)(rows[r].penalty + 1);
                } else {
                    want_w.game.enemy.maneuver = (uint8_t)(rows[r].maneuver - 1);
                    want_w.game.enemy_maneuver_penalty = (uint8_t)(rows[r].penalty + 1);
                }
            }
            crit(seed, 5, e);
            EXPECT_TRUE(world_is("CD-5"));
            if (rows[r].cut && e == 0) {
                LOG_IS(L_RIGGING);
            } else {
                LOG_EMPTY();
            }
            DRAWS(seed, rows[r].cut ? 0 : 1);
        }
    }
    static const Roll chain[2] = {{1, 10, 8, 8}, {2, 10, 6, 6}};
    seed = SEED_OF(chain);
    ASSERT_NE(N(0), N(seed));
    begin();
    cbase();
    SF3_GAME *g = &g_world.game;
    g->ship.maneuver = 2;
    g->maneuver_penalty = 2;
    g->ship.speed = 2;
    g->speed_penalty = 2;
    crit(seed, 5, 0);
    EXPECT_EQ(N(90), N(g->ship.hull));
    EXPECT_EQ(N(2), N(g->ship.maneuver));
    EXPECT_EQ(N(2), N(g->ship.speed));
    LOG_IS(L_HULL10);
    DRAWS(seed, 2);
}

// CD-6 (CP_232 F-8): effect 4: slots 0-1 empty and 2 held: weapons[2] charges 0; only 9:
// weapons[9]; none: nothing; ours "WEAPON DAMAGED!" in 04h, the enemy's no line. Effect 6: hull -
// 10, ours "WE'VE TAKEN 10 DAMAGE!" in 04h. Effect 1: hull - 5, ours its line in 0Eh. No draw.
UTEST(collide, CD_6_weapons_hull)
{
    static const int held[3] = {2, 9, -1};
    for (int16_t e = 0; e < 2; e++) {
        for (size_t r = 0; r < COUNT(held); r++) {
            begin();
            cbase();
            SF3_GAME *g = &g_world.game;
            SHIP *ship = e == 0 ? &g->ship : &g->enemy;
            ITEM *weapons = e == 0 ? g->weapons : g->enemy_weapons;
            for (int i = 0; i < 10; i++) {
                weapons[i].charges = 9;
            }
            if (held[r] >= 0) {
                ship->slots[held[r]].item = 5;
                ship->slots[9].item = 6;
            }
            want_now();
            if (held[r] >= 0) {
                (e == 0 ? want_w.game.weapons : want_w.game.enemy_weapons)[held[r]].charges = 0;
            }
            crit(SEED, 4, e);
            EXPECT_TRUE(world_is("CD-6"));
            if (held[r] >= 0 && e == 0) {
                LOG_IS(L_WEAPON);
            } else {
                LOG_EMPTY();
            }
            DRAWS(SEED, 0);
        }
        for (int k = 0; k < 2; k++) {
            int16_t effect = (int16_t)(k == 0 ? 1 : 6);
            begin();
            cbase();
            want_now();
            if (e == 0) {
                want_w.game.ship.hull = (int16_t)(effect == 1 ? 95 : 90);
            } else {
                want_w.game.enemy.hull = (int16_t)(effect == 1 ? 95 : 90);
            }
            crit(SEED, effect, e);
            EXPECT_TRUE(world_is("CD-6"));
            if (e == 0 && effect == 1) {
                LOG_IS(L_HULL5);
            } else if (e == 0) {
                LOG_IS(L_HULL10);
            } else {
                LOG_EMPTY();
            }
            DRAWS(SEED, 0);
        }
    }
}

// CD-7 (CP_232 F-8): effect 7: ours fire 1 + d6, fire_minute 23h, fire_second 45h, "THE SHIP IS
// AFIRE!"; the enemy's enemy_fire and its time, "THE ENEMY SHIP IS AFIRE!"; both 04h; one draw.
UTEST(collide, CD_7_fire)
{
    for (int16_t e = 0; e < 2; e++) {
        begin();
        cbase();
        want_now();
        int8_t fire = (int8_t)(1 + roll_at(SEED, 1, 6));
        if (e == 0) {
            want_w.game.fire = fire;
            want_w.dgroup.fire_minute = 0x23;
            want_w.dgroup.fire_second = 0x45;
        } else {
            want_w.game.enemy_fire = fire;
            want_w.dgroup.enemy_fire_minute = 0x23;
            want_w.dgroup.enemy_fire_second = 0x45;
        }
        crit(SEED, 7, e);
        EXPECT_TRUE(world_is("CD-7"));
        if (e == 0) {
            LOG_IS(L_AFIRE);
        } else {
            LOG_IS(L_ENEMY_AFIRE);
        }
        DRAWS(SEED, 1);
    }
}

// CD-8 (CP_232 F-8): effect 8: speed 3 penalty 1: 2 and 2, "SHIPS SPEED REDUCED!"; 2 2 refused (a
// d10 of 4: nothing); 0 3: FFh and 4; FFh FFh (signed -1 against 255): FEh and 0. The enemy's
// likewise without a line.
UTEST(collide, CD_8_speed)
{
    static const Roll reroll[1] = {{1, 10, 4, 4}};
    uint32_t seed = SEED_OF(reroll);
    ASSERT_NE(N(0), N(seed));
    static const struct {
        uint8_t speed, penalty, speed_after, penalty_after;
        bool cut;
    } rows[4] = {{3, 1, 2, 2, true},
                 {2, 2, 2, 2, false},
                 {0, 3, 0xFF, 4, true},
                 {0xFF, 0xFF, 0xFE, 0, true}};
    for (int16_t e = 0; e < 2; e++) {
        for (size_t r = 0; r < COUNT(rows); r++) {
            begin();
            cbase();
            SF3_GAME *g = &g_world.game;
            (e == 0 ? &g->ship : &g->enemy)->speed = rows[r].speed;
            *(e == 0 ? &g->speed_penalty : &g->enemy_speed_penalty) = rows[r].penalty;
            want_now();
            (e == 0 ? &want_w.game.ship : &want_w.game.enemy)->speed = rows[r].speed_after;
            *(e == 0 ? &want_w.game.speed_penalty : &want_w.game.enemy_speed_penalty) =
                rows[r].penalty_after;
            crit(seed, 8, e);
            EXPECT_TRUE(world_is("CD-8"));
            if (rows[r].cut && e == 0) {
                LOG_IS(L_SPEED);
            } else {
                LOG_EMPTY();
            }
            DRAWS(seed, rows[r].cut ? 0 : 1);
        }
    }
}

// CD-9 (CP_232 F-8): effect 9: the helmsman found (officers_alive 2, position 2's id 2: officer
// 1): hp - 50, spell_lock 1, the line, position 0; not found (id 3): position 0, no line. The
// enemy's: tactic 6, enemy_crew_hp[1] -10. No draw.
UTEST(collide, CD_9_helmsman)
{
    for (int found = 0; found < 2; found++) {
        begin();
        cbase();
        g_party.crew_positions[2] = (uint8_t)(found != 0 ? 2 : 3);
        want_now();
        party_now();
        want_p.crew_positions[2] = 0;
        if (found != 0) {
            want_p.crew[1].hp = (int16_t)(31 - 50);
            want_p.crew[1].spell_lock = 1;
        }
        crit(SEED, 9, 0);
        EXPECT_TRUE(world_is("CD-9"));
        EXPECT_TRUE(party_is("CD-9"));
        if (found != 0) {
            LOG_IS(L_HELMSMAN);
        } else {
            LOG_EMPTY();
        }
        DRAWS(SEED, 0);
    }
    begin();
    cbase();
    g_world.game.enemy_tactic = 0;
    want_now();
    want_w.game.enemy_tactic = 6;
    want_w.enemy_crew_hp[1] = -10;
    crit(SEED, 9, 1);
    EXPECT_TRUE(world_is("CD-9"));
    LOG_EMPTY();
    DRAWS(SEED, 0);
}

// ------------------------------------------------------- [DR-1.0.1 #233] enemy_destroyed_update

// [DR-1.0.1 #233] The wreck's crafted images, BREAK<i>'s sizes (5 + i) x (3 + i) in 70h + i, raw.
static uint8_t wreck_img[9][9 + 13 * 11];

static size_t wreck_raw(uint8_t *b, int i)
{
    int w = 5 + i;
    int h = 3 + i;
    memset(b, 0, 9);
    b[4] = (uint8_t)w;
    b[6] = (uint8_t)h;
    memset(b + 9, 0x70 + i, (size_t)w * (size_t)h);
    return 9 + (size_t)w * (size_t)h;
}

// [DR-1.0.1 #233] Image k drawn whole at (58h - w / 2, 4Bh - h / 2) in its colour, the pixels
// left of it and above it the view's own.
static bool wreck_drawn(int k)
{
    int w = 5 + k;
    int h = 3 + k;
    int x0 = WRECK_X - w / 2;
    int y0 = WRECK_Y - h / 2;
    bool ok = tgt->bits[y0 * W + x0 - 1] == view_p(x0 - 1, y0) &&
              tgt->bits[(y0 - 1) * W + x0] == view_p(x0, y0 - 1);
    for (int y = y0; ok && y < y0 + h; y++) {
        for (int x = x0; ok && x < x0 + w; x++) {
            ok = tgt->bits[y * W + x] == 0x70 + k;
        }
    }
    if (!ok) {
        fprintf(stderr, "image %d not drawn at (%d, %d)\n", k, x0, y0);
    }
    return ok;
}

// [DR-1.0.1 #233] The view's rectangle as begin painted it.
static bool view_kept(void)
{
    for (int y = VY1; y <= VY2; y++) {
        for (int x = VX1; x <= VX2; x++) {
            if (tgt->bits[y * W + x] != view_p(x, y)) {
                fprintf(stderr, "view drawn at (%d, %d)\n", x, y);
                return false;
            }
        }
    }
    return true;
}

// [DR-1.0.1 #233] The wreck at frame d: the point, the crafted images, saving on, in combat.
static void wreck_base(uint8_t d)
{
    WorldDgroup *dg = &g_world.dgroup;
    dg->enemy_wreck_x = WRECK_X;
    dg->enemy_wreck_y = WRECK_Y;
    dg->enemy_destroyed = d;
    dg->combat_state = 1;
    for (int i = 0; i < 9; i++) {
        (void)wreck_raw(wreck_img[i], i);
        g_sf3.enemy_ship_images[i] = wreck_img[i];
    }
    g_drawbuf_erase_enabled = 1;
}

// [DR-1.0.1 #233] WR-1 (CP_233 F-4; GD-1.0.1 RL-1): frames 0, 2, 3, 4 and 35 draw image d / 4 (0,
// 0, 0, 1, 8) centred on the wreck's point with saving left off, and count the frame; no line, no
// load, no stub, combat_state kept, the stream kept.
UTEST(collide, WR_1_frames)
{
    static const struct {
        uint8_t d;
        int k;
    } rows[5] = {{0, 0}, {2, 0}, {3, 0}, {4, 1}, {35, 8}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        wreck_base(rows[i].d);
        g_prefs.sound = 1; // [DR-1.0.1 #375]
        enemy_destroyed_update();
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] CL-7: not frame 1, no call
        EXPECT_TRUE(wreck_drawn(rows[i].k));
        EXPECT_EQ(N(rows[i].d + 1), N(g_world.dgroup.enemy_destroyed));
        EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
        for (int k = 0; k < 9; k++) {
            EXPECT_TRUE(g_sf3.enemy_ship_images[k] == wreck_img[k]);
        }
        EXPECT_EQ(N(SEED), N(g_rand.seed));
    }
}

// [DR-1.0.1 #233] The crafted installation SCRATCH/<leaf>/game: OPSF.MSH 1 x 1 in 55h and
// BREAK0-8.MSH (wreck_raw's), whose bytes stay in break_files.
static uint8_t break_files[9][9 + 13 * 11];
static size_t break_sizes[9];

static bool wreck_installation(const char *leaf)
{
    char dir[1024];
    snprintf(dir, sizeof dir, "%s/%s/game", SCRATCH, leaf);
    if (!host_remove_tree(dir) || !host_make_dirs(dir)) {
        return false;
    }
    char path[1100];
    static const uint8_t opsf[10] = {0, 0, 0, 0, 1, 0, 1, 0, 0, 0x55};
    snprintf(path, sizeof path, "%s/OPSF.MSH", dir);
    bool ok = host_save_file(path, opsf, sizeof opsf);
    for (int i = 0; ok && i < 9; i++) {
        break_sizes[i] = wreck_raw(break_files[i], i);
        snprintf(path, sizeof path, "%s/BREAK%d.MSH", dir, i);
        ok = host_save_file(path, break_files[i], break_sizes[i]);
    }
    return ok && content_set_installation(dir);
}

// [DR-1.0.1 #233] WR-2 (CP_233 F-4): frame 1 with images [0-8] mem_alloc's blocks but [3] NULL: the
// eight freed, BREAK0-8 loaded in their place (each its file's bytes), "ENEMY SHIP DESTROYED,
// KARA." in 14h, the ten shots of each side stopped and the small arms kept, the enemy gone, song
// 6, BREAK0 drawn, the frame 2.
UTEST(collide, WR_2_start)
{
    begin();
    ASSERT_TRUE(wreck_installation("wr2"));
    wreck_base(1);
    memcpy(g_party.crew[0].name, "KARA", 5);
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = i == 3 ? NULL : mem_alloc("img", 16);
    }
    WorldDgroup *d = &g_world.dgroup;
    for (int i = 0; i < 10; i++) {
        d->shots[i].speed = 5;
        d->enemy_shots[i].speed = 5;
    }
    d->small_arms[0].speed = 12;
    d->enemy_small_arms[9].speed = 12;
    d->enemy_present = 1;
    d->travel_song = 2;
    size_t live = mem_test_live();
    enemy_destroyed_update();
    EXPECT_EQ(N(live - 8 + 9), N(mem_test_live()));
    for (int i = 0; i < 9; i++) {
        ASSERT_TRUE(g_sf3.enemy_ship_images[i] != NULL);
        EXPECT_EQ(0, memcmp(g_sf3.enemy_ship_images[i], break_files[i], break_sizes[i]));
    }
    static const char *const want[1] = {"line 14: ENEMY SHIP DESTROYED, KARA."};
    EXPECT_TRUE(log_is(want, 1));
    EXPECT_EQ(N(0), N(d->shots[0].speed));
    EXPECT_EQ(N(0), N(d->shots[9].speed));
    EXPECT_EQ(N(0), N(d->enemy_shots[9].speed));
    EXPECT_EQ(N(12), N(d->small_arms[0].speed));
    EXPECT_EQ(N(12), N(d->enemy_small_arms[9].speed));
    EXPECT_EQ(N(0), N(d->enemy_present));
    EXPECT_EQ(N(6), N(d->travel_song));
    EXPECT_STREQ("stop play 6", rec_text()); // [DR-1.0.1 #375] CL-6: the effects off
    EXPECT_TRUE(wreck_drawn(0));
    EXPECT_EQ(N(2), N(d->enemy_destroyed));
}

// [DR-1.0.1 #375] CL-6, CL-7 (CP_375 §4): frames 1 to 35 with the effects on: at frame 1 sound 2,
// the music stopped and song 6, once; no call at the frames after it.
UTEST(collide, CL_7_wreck_frames)
{
    begin();
    ASSERT_TRUE(wreck_installation("cl7"));
    wreck_base(1);
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = mem_alloc("img", 16);
    }
    g_world.dgroup.travel_song = 2;
    g_prefs.sound = 1;
    enemy_destroyed_update();
    EXPECT_STREQ("sound 2 stop play 6", rec_text());
    for (int f = 2; f < 36; f++) {
        ASSERT_EQ(N(f), N(g_world.dgroup.enemy_destroyed));
        enemy_destroyed_update();
    }
    EXPECT_EQ(N(36), N(g_world.dgroup.enemy_destroyed));
    EXPECT_STREQ("sound 2 stop play 6", rec_text());
}

// [DR-1.0.1 #233] WR-3 (CP_233 F-4; GD-1.0.1 PD-53, AC-32; TA-1.0.1.8 AD-7): frames 36, 37 and 39
// end the fight: the store first (DEFAULT.CRW's record 0 takes crew_hp[10]'s 4), combat_state and
// the count 0, the images freed (NULL), the travel buttons after the panel, the dispatcher reset,
// the travel button drawn (shown, its label 2 x 2 in 77h); " Destroyed enemy ship!", the summary
// (no damage to our ship, no crew lost; the enemy's hull 0: no line), "log end"; the enemy's hull
// 0; nothing drawn in the view. Story stage 7 with 5 encounters: the trigger; with 6: stage 9, the
// argument 0, the trigger 1, the count 0; stage 6: nothing.
UTEST(collide, WR_3_end)
{
    static const struct {
        uint8_t d;
        int16_t stage, count;
        int16_t stage_after, trigger, count_after, arg;
    } rows[3] = {{36, 7, 5, 7, 1, 5, 3}, {37, 7, 6, 9, 1, 0, 0}, {39, 6, 0, 6, 0, 0, 3}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        ASSERT_TRUE(wreck_installation("wr3"));
        ASSERT_TRUE(wreck_current(SCRATCH, "wr3", true, true));
        wreck_base(rows[i].d);
        for (int k = 0; k < 9; k++) {
            g_sf3.enemy_ship_images[k] = k == 5 ? NULL : mem_alloc("img", 16);
        }
        WorldDgroup *d = &g_world.dgroup;
        SF3_GAME *g = &g_world.game;
        d->story_stage = rows[i].stage;
        d->story_count = rows[i].count;
        d->story_arg = 3;
        g->crew_hp[10] = 4;
        g->ship.hull = 50;
        g->ship.hull_max = 100;
        g->encounter_hull = 50;
        g->enemy.hull = -5;
        g->enemy.hull_max = 40;
        g_party.crew_alive = 9;
        g_party.encounter_crew = 9;
        static GADGET panel, nspace, combat;
        static GUI_BUTTON nspace_rec;
        static uint8_t label[9 + 4] = {0, 0, 0, 0, 2, 0, 2, 0, 0, 0x77, 0x77, 0x77, 0x77};
        memset(&panel, 0, sizeof panel);
        memset(&combat, 0, sizeof combat);
        memset(&nspace, 0, sizeof nspace);
        memset(&nspace_rec, 0, sizeof nspace_rec);
        panel.flags = 0x80;
        combat.flags = 0x80;
        nspace.id = 0x41;
        nspace.type = 1;
        nspace.x = 260;
        nspace.y = 150;
        nspace.w = 20;
        nspace.h = 16;
        nspace.data = &nspace_rec;
        nspace_rec.label = label;
        panel.next = &combat;
        g_screen_buttons = &panel;
        g_panel_last_button = &panel;
        g_sf3.nspace_buttons = &nspace;
        g_sf3.combat_buttons = &combat;
        g_gui_active = &combat;
        g_gui_state = 4;
        for (int y = 150; y < 166; y++) {
            memset(tgt->bits + y * W + 260, 0xEE, 20);
        }
        log_events = true;
        g_prefs.sound = 1; // [DR-1.0.1 #375]
        enemy_destroyed_update();
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] CL-7: the end, no call
        size_t n = 0;
        char path[1100];
        snprintf(path, sizeof path, "%s/DEFAULT.CRW", wreck_dir);
        uint8_t *crw = host_load_file(path, &n);
        EXPECT_TRUE(crw != NULL && n == 2 + CREW_REC && crw[2 + 8] == 4 && crw[2 + 9] == 0);
        host_free(crw);
        EXPECT_EQ(N(0), N(d->combat_state));
        EXPECT_EQ(N(0), N(d->enemy_destroyed));
        for (int k = 0; k < 9; k++) {
            EXPECT_TRUE(g_sf3.enemy_ship_images[k] == NULL);
        }
        EXPECT_TRUE(panel.next == &nspace);
        EXPECT_TRUE(g_gui_active == NULL);
        EXPECT_EQ(N(0), N(g_gui_state));
        bool drawn = false;
        for (int y = 150; y < 166 && !drawn; y++) {
            for (int x = 260; x < 280 && !drawn; x++) {
                drawn = tgt->bits[y * W + x] != 0xEE;
            }
        }
        EXPECT_TRUE(drawn);
        static const char *const want[4] = {"log:  Destroyed enemy ship!",
                                            "log:  No damage to the ship.", "log:  No crew lost.",
                                            "log end"};
        EXPECT_TRUE(log_is(want, 4));
        EXPECT_EQ(N(0), N(g->enemy.hull));
        EXPECT_TRUE(view_kept());
        EXPECT_EQ(N(rows[i].stage_after), N(d->story_stage));
        EXPECT_EQ(N(rows[i].trigger), N(d->story_trigger));
        EXPECT_EQ(N(rows[i].count_after), N(d->story_count));
        EXPECT_EQ(N(rows[i].arg), N(d->story_arg));
        EXPECT_EQ(N(SEED), N(g_rand.seed));
    }
}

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

// TRC-1, TRC-2 (REQ-1.0.1 NFR-2; GD:RL-8): one call removing piece 2 (size 1101) on g_rand:
// functions.tsv enemy_debris_collide one call; rand.tsv exactly one draw, named by it.
UTEST(collide, TRC_1_2_trace)
{
    begin();
    piece(&g_world, 2, 0, 0, 1101);
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/trc", SCRATCH);
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_remove_tree(root) && host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    enemy_debris_collide(&g_world, RANGE, MIN_SIZE, &g_rand);
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    char head[96];
    snprintf(head, sizeof head, "\n0\tSF3\tenemy_debris_collide\t");
    const char *at = strstr(text, head);
    ASSERT_TRUE(at != NULL);
    long calls = 0;
    long rank = 0;
    EXPECT_EQ(2, sscanf(at + strlen(head), "%ld\t%ld", &calls, &rank));
    EXPECT_EQ(N(1), N(calls));
    host_free(text);
    char wanted[256];
    size_t len = (size_t)snprintf(
        wanted, sizeof wanted, "run\tkind\tfunction\tvalue\n0\tdraw\tenemy_debris_collide\t%ld\n",
        (long)draw_at(SEED, 1));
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

// [DR-1.0.1 #232] A traced session of call in SCRATCH/<leaf>; its functions.tsv and rand.tsv
// texts (host blocks).
static bool traced(const char *leaf, void (*call)(void), char **functions, char **rand_tsv)
{
    char root[PATH_LEN];
    char dir[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(dir, sizeof dir, "%s/trace", root);
    if (!host_remove_tree(root) || !host_make_dirs(dir)) {
        return false;
    }
    trace_enable(dir);
    trace_begin_run("SF3");
    call();
    if (!trace_finish()) {
        return false;
    }
    char path[PATH_LEN];
    size_t size = 0;
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    *functions = host_load_file(path, &size);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    *rand_tsv = host_load_file(path, &size);
    return *functions != NULL && *rand_tsv != NULL;
}

static void trc3_call(void) { ship_collision_resolve(); }

static void trc4_call(void) { debris_hit_ship(); }

// TRC-3 (REQ-1.0.1 NFR-2; GD:RL-8; CP_232 D-8): our ram (type 1), the crit's effect 7 on the enemy:
// functions.tsv ship_collision_resolve before view_shake before air_mix_grappled before
// ship_critical_damage, one call each; rand.tsv exactly the resolve's d10 and the crit's d6.
UTEST(collide, TRC_3_resolve)
{
    static const Roll want[1] = {{1, 10, 7, 7}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    begin();
    cbase();
    g_world.game.ship.ram_type = 1;
    g_world.game.ram_order = 1;
    g_rand.seed = seed;
    char *functions = NULL;
    char *rand_tsv = NULL;
    ASSERT_TRUE(traced("trc3", trc3_call, &functions, &rand_tsv));
    static const char *const order[4] = {"ship_collision_resolve", "view_shake", "air_mix_grappled",
                                         "ship_critical_damage"};
    long prev = 0;
    for (int i = 0; i < 4; i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(functions, order[i], &calls, &rank));
        EXPECT_EQ(N(1), N(calls));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    char wanted[256];
    snprintf(wanted, sizeof wanted,
             "run\tkind\tfunction\tvalue\n0\tdraw\tship_collision_resolve\t%ld\n"
             "0\tdraw\tship_critical_damage\t%ld\n",
             (long)draw_at(seed, 1), (long)draw_at(seed, 2));
    EXPECT_STREQ(wanted, rand_tsv);
    host_free(functions);
    host_free(rand_tsv);
}

// TRC-4 (GD:RL-8): one debris hit: rand.tsv exactly one draw, named debris_hit_ship.
UTEST(collide, TRC_4_debris)
{
    begin();
    cbase();
    g_world.dgroup.debris[0].view = 1;
    char *functions = NULL;
    char *rand_tsv = NULL;
    ASSERT_TRUE(traced("trc4", trc4_call, &functions, &rand_tsv));
    char wanted[256];
    snprintf(wanted, sizeof wanted, "run\tkind\tfunction\tvalue\n0\tdraw\tdebris_hit_ship\t%ld\n",
             (long)draw_at(SEED, 1));
    EXPECT_STREQ(wanted, rand_tsv);
    host_free(functions);
    host_free(rand_tsv);
}

#endif

#else

// ------------------------------------------------ suite collide_exit: one process for the case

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

// DX-1 (TA-1.0.1.8 AD-17 (c)): debris_max 13 with pieces 0-11 at rest: the walk reaches index 12.
UTEST(collide_exit, X_1_max_13)
{
    (void)utest_result;
    begin();
    shutdown_init();
    g_world.dgroup.debris_max = 13;
    mark("X-1");
    enemy_debris_collide(&g_world, RANGE, MIN_SIZE, &g_rand);
    fatal_returned();
}

// [DR-1.0.1 #232] The rows' start: begin, the collisions' base, empty shutdown slots.
static void exit_begin(void)
{
    begin();
    cbase();
    shutdown_init();
}

// [DR-1.0.1 #232] The seed of want or exit 98.
static uint32_t exit_seed(const Roll *want, size_t n)
{
    uint32_t s = seed_for(want, n);
    if (s == 0) {
        exit(98);
    }
    return s;
}

// X-2 (CP_232 F-9): the crash's loop with encounter_crew 121 reaches index 120 (crash A, the
// enemy's hull 1, a draw-free crit).
UTEST(collide_exit, X_2_crash_loop_121)
{
    (void)utest_result;
    static const Roll want[1] = {{1, 10, 4, 4}};
    exit_begin();
    g_world.game.enemy.hull = 1;
    g_party.encounter_crew = 121;
    g_rand.seed = exit_seed(want, 1);
    mark("X-2");
    ship_collision_resolve();
    fatal_returned();
}

// X-3 (CP_232 F-9): collision_debris 12.
UTEST(collide_exit, X_3_debris_12)
{
    (void)utest_result;
    exit_begin();
    g_world.game.collision_debris = 12;
    mark("X-3");
    debris_hit_ship();
    fatal_returned();
}

// X-4 (CP_232 F-7, AD-17 (b)): the enemy's crew half-sum 0 (1 + 0).
UTEST(collide_exit, X_4_half_sum_0)
{
    (void)utest_result;
    exit_begin();
    g_world.game.enemy.crew_min = 1;
    g_world.game.enemy.crew_max = 0;
    mark("X-4");
    air_mix_grappled();
    fatal_returned();
}

// X-5 (CP_232 F-7, AD-17 (b)): both tonnages' sum 0 (10 and -10).
UTEST(collide_exit, X_5_tonnage_sum_0)
{
    (void)utest_result;
    exit_begin();
    g_world.game.ship.tonnage = 10;
    g_world.game.enemy.tonnage = -10;
    mark("X-5");
    air_mix_grappled();
    fatal_returned();
}

// X-6 (CP_232 F-9): effect 0 ours at index 120 (encounter_crew 121).
UTEST(collide_exit, X_6_effect0_120)
{
    (void)utest_result;
    static const Roll want[1] = {{1, 121, 120, 120}};
    exit_begin();
    g_party.encounter_crew = 121;
    g_rand.seed = exit_seed(want, 1);
    mark("X-6");
    ship_critical_damage(0, 0);
    fatal_returned();
}

// X-7 (CP_232 F-9): effect 0 ours at officer 10 (officers_alive 11, encounter_crew 11).
UTEST(collide_exit, X_7_effect0_officer_10)
{
    (void)utest_result;
    static const Roll want[1] = {{1, 11, 10, 10}};
    exit_begin();
    g_party.encounter_crew = 11;
    g_party.officers_alive = 11;
    g_rand.seed = exit_seed(want, 1);
    mark("X-7");
    ship_critical_damage(0, 0);
    fatal_returned();
}

// X-8 (CP_232 F-9): effect 0 the enemy's at index 144 (enemy_crew_count 145).
UTEST(collide_exit, X_8_effect0_enemy_144)
{
    (void)utest_result;
    static const Roll want[1] = {{1, 145, 144, 144}};
    exit_begin();
    g_world.enemy_crew.enemy_crew_count = 145;
    g_rand.seed = exit_seed(want, 1);
    mark("X-8");
    ship_critical_damage(0, 1);
    fatal_returned();
}

// X-9 (CP_232 F-9): effect 2 ours at index 120 (encounter_crew 121).
UTEST(collide_exit, X_9_effect2_120)
{
    (void)utest_result;
    static const Roll want[1] = {{1, 121, 120, 120}};
    exit_begin();
    g_party.encounter_crew = 121;
    g_rand.seed = exit_seed(want, 1);
    mark("X-9");
    ship_critical_damage(2, 0);
    fatal_returned();
}

// X-10 (CP_232 F-9): effect 2 the enemy's at index 144 (encounter_crew 145).
UTEST(collide_exit, X_10_effect2_enemy_144)
{
    (void)utest_result;
    static const Roll want[1] = {{1, 145, 144, 144}};
    exit_begin();
    g_party.encounter_crew = 145;
    g_rand.seed = exit_seed(want, 1);
    mark("X-10");
    ship_critical_damage(2, 1);
    fatal_returned();
}

// X-11 (CP_232 F-9): effect 3's walk (d100 80) reaching officer 10 (officers_alive 11, no id
// matching position 2).
UTEST(collide_exit, X_11_walk3_10)
{
    (void)utest_result;
    static const Roll want[1] = {{1, 100, 80, 80}};
    exit_begin();
    g_party.officers_alive = 11;
    g_party.crew_positions[2] = 99;
    g_rand.seed = exit_seed(want, 1);
    mark("X-11");
    ship_critical_damage(3, 0);
    fatal_returned();
}

// X-12 (CP_232 F-9): effect 9's walk reaching officer 10.
UTEST(collide_exit, X_12_walk9_10)
{
    (void)utest_result;
    exit_begin();
    g_party.officers_alive = 11;
    g_party.crew_positions[2] = 99;
    mark("X-12");
    ship_critical_damage(9, 0);
    fatal_returned();
}

// X-13 (CP_232 F-12, AD-17 (e)): the bounce of our ship in mode 5 while touching: a round that
// leaves it where it was with collision 1.
UTEST(collide_exit, X_13_unmoved_round)
{
    (void)utest_result;
    exit_begin();
    g_world.game.fire_arc = 1;
    g_world.dgroup.ship_obj.spelljamming = 5;
    mark("X-13");
    ship_collision_resolve();
    fatal_returned();
}

// [DR-1.0.1 #233] The wreck's exits (CP_233 F-9; TA-1.0.1.8 AD-17 (a), (c); GD-1.0.1 PD-53): their
// current games in the exits build's scratch folder.
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the exits build's scratch folder (tests/CMakeLists.txt)"
#endif

// [DR-1.0.1 #233] X-14: frame 40 (k 10) before any step.
UTEST(collide_exit, X_14_frame_40)
{
    (void)utest_result;
    begin();
    g_world.dgroup.enemy_destroyed = 40;
    mark("X-14");
    enemy_destroyed_update();
    fatal_returned();
}

// [DR-1.0.1 #233] X-15: frame 8 with image [2] NULL, before its header is read.
UTEST(collide_exit, X_15_image_null)
{
    (void)utest_result;
    begin();
    static uint8_t img[10] = {0, 0, 0, 0, 1, 0, 1, 0, 0, 0x70};
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = i == 2 ? NULL : img;
    }
    g_world.dgroup.enemy_destroyed = 8;
    mark("X-15");
    enemy_destroyed_update();
    fatal_returned();
}

// [DR-1.0.1 #233] X-16: frame 36 with no panel, after the store (DEFAULT.CRW of count 0), before
// the redraw.
UTEST(collide_exit, X_16_no_panel)
{
    (void)utest_result;
    begin();
    if (!wreck_current(SJPORT_TEST_SCRATCH, "x16", true, false)) {
        exit(97);
    }
    g_world.dgroup.enemy_destroyed = 36;
    mark("X-16");
    enemy_destroyed_update();
    fatal_returned();
}

// [DR-1.0.1 #233] X-17: frame 36 without DEFAULT.CRW: the store's error_exit(816h).
UTEST(collide_exit, X_17_no_crw)
{
    (void)utest_result;
    begin();
    if (!wreck_current(SJPORT_TEST_SCRATCH, "x17", false, false)) {
        exit(97);
    }
    g_world.dgroup.enemy_destroyed = 36;
    mark("X-17");
    enemy_destroyed_update();
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal path needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_collide: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
