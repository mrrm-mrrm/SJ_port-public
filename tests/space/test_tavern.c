// [DR-1.0.1 #281] space.tavern (TA-1.0.1.9 §4.1, §4.9, §4.11, §8, AD-4, AD-5, AD-8, AD-9, AD-10,
// AD-12; GD-1.0.1 RL-1, RL-5, RL-8, PD-44, PD-68, AC-32, §13; coding plan CP_281 §4): game/space's
// tavern, tavern_action, tavern_rumor_pick_index, tavern_rumor_read, recruit_chance, tavern_recruit
// and crew_sailors_change (SJ_decomp src/sf3/OVL36.c and SF3's disassembly; docs/game/sf3-ports.md
// "The tavern"; CP_281 F-1 to F-12's readings written in as literals).
//
// RP and RC are plain: every module's image, no file, no time; each runs on a World, a party and a
// stream of its own, the globals filled with 5Ah and asserted unchanged. Every other case is a
// sandbox case: it makes SJPORT_GAME_DIR the installation and skips without it, and runs
// lib_init(3)'s engine in virtual time with the identity font, a 320 x 200 target with SF3's draw
// buffer (10 records) current, sysmenu_load's panel, the two save buffers, docking 1, story stage
// 1, and a fresh current game SCRATCH/<case> holding DEFAULT.PTY (the party), DEFAULT.PIM (officer
// i's bytes i x 10h + j), DEFAULT.CRW (record k named "S<k>" with its hit points; by default S0-S3
// at 5, -10, -3 and 7) and CREW.PIM (sailor k's block j filled with k x 10h + j + 1). The party:
// the captain male, level 8, prestige 10, gold 1000; officers 1-9 MEMBER<i> with 5 hit points, race
// i % 3, alignment 10 + i and item ids i + j; avg_level 7; crew_alive 20. The ledger: rumors 0,
// sailors and officers 30, sailor_dice 2d6+9. Our ship: crew_max 100, crew_min 5, its party, helm
// 2, the helmsman's level 16 (speed 8); NORMAL. A row's draws come from a seed found for them
// (seed_for, asserted found); where a draw follows char_roll's variable draws, the row makes it
// certain (a chance of 100 or more, or the full ship's box) and computes its values on a reference
// stream advanced by the same calls (ref_sailors, ref_recruit). Input is timed from the call's
// first observation (at_key, typed, at_call); the log holds the stub names and "box: <text>" for
// each EV_MESSAGE_BOX; the confirm and input boxes' texts are read from g_sprintf_buf by a timed
// call. A rumour's page is compared with a reference run of gui_message_paged under the same keys
// (paged_ref). Each case ends with no erase record, the blocks freed and the stream as expected.
//
// Built a second time with SPACE_TAVERN_EXITS as test_space_tavern_exits, whose tavern_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it; without
// SJPORT_GAME_DIR it prints "SKIPPED:" and exits 0. main refuses to run without SDL's dummy video
// driver, which keeps every fatal's box on stderr.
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

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

enum { W = 320, H = 200, SEED = 0x2468ACE1, SAVE_SF = 24000, SAVE_OP = 22000 };

// The record sizes: a character, an item block, a member's 16 blocks.
enum {
    REC = 0x20C,
    ITEM_BLOCK = 0x88,
    BLOCKS = 0x880,
    REC_HP = 8,
    REC_NAME = 0x12C,
    REC_IDS = 0x62
};

// Set-1 make codes of the keys the cases press.
enum { SC_ESC = 0x01, SC_ENTER = 0x1C, SC_C = 0x2E, SC_MINUS = 0x0C };

// 100 ms between timed actions: several frames, so each event is read in a frame of its own.
static const uint64_t STEP = 100000000u;

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 128, LOG_NAME = 200 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

static void log_push(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

// [DR-1.0.1 #288] The boxes not centred: every box of the tavern is moved by (0, 0), which puts its
// OK button at (144, 100), the bounds its open's reset leaves at the event (gui_box_open);
// tavern_end expects none (the audit's box offsets of tavern_action).
#ifndef SPACE_TAVERN_EXITS
enum { BOX_OK_X = 144, BOX_OK_Y = 100 };
static int box_off;
#endif

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->text == NULL || ev->kind != EV_MESSAGE_BOX) {
        return;
    }
#ifndef SPACE_TAVERN_EXITS
    if (g_gui_bounds_x1 != BOX_OK_X || g_gui_bounds_y1 != BOX_OK_Y) {
        box_off++;
    }
#endif
    char line[LOG_NAME];
    snprintf(line, sizeof line, "box: %s", ev->text);
    log_push(line);
}

#ifndef SPACE_TAVERN_EXITS
static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

static void log_dump(void)
{
    fprintf(stderr, "the log (%zu entries):\n", log_n);
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "  %zu %s\n", i, log_names[i]);
    }
}

// The log equal to want's n entries; the log on stderr if not.
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = is(log_names[i], want[i]);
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

#define BOX_FULL "box: YOUR SHIP CAN NOT HOLD MORE CREW."
#define BOX_NONE "box: YOU GET NO OFFERS."
#define BOX_NOTHING "box: YOU HEAR NOTHING OF INTEREST."
#endif

// ------------------------------------------------------------------------------ timed input

typedef struct Act {
    uint64_t at;
    void (*fn)(void);
    HostInput in;
    bool push;
    bool done;
} Act;

static Act acts[96];
static int acts_n;
static bool opened;
static uint64_t open_at;
static DRAWBUF *tgt;

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!opened) {
        opened = true;
        open_at = now;
    }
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

#ifndef SPACE_TAVERN_EXITS
// Set-1 make codes of the digits and the minus (test_shipmenu.c's).
static uint8_t digit_scan(char c)
{
    if (c == '-') {
        return SC_MINUS;
    }
    return c == '0' ? 0x0B : (uint8_t)(0x02 + (c - '1'));
}

// s typed from step, one character a step, then Enter (the edit's end) and Enter (OK): the step
// after them (test_port.c's).
static int typed(int step, const char *s)
{
    for (const char *p = s; *p != '\0'; p++) {
        at_key(step++, digit_scan(*p));
    }
    at_key(step++, SC_ENTER);
    at_key(step++, SC_ENTER);
    return step;
}

// A call at the step.
static void at_call(int step, void (*fn)(void))
{
    Act *a = act_new((uint64_t)step * STEP);
    a->fn = fn;
}

// ESC at steps 40-43: a function still waiting there ends (a hang becomes a failed check).
static void safety_keys(void)
{
    for (int i = 40; i < 44; i++) {
        at_key(i, SC_ESC);
    }
}

// g_sprintf_buf as a timed call saw it (a box's prompt while it is open).
enum { SEEN_MAX = 4 };
static char seen[SEEN_MAX][256];
static int seen_n;
static void see_buf(void)
{
    if (seen_n < SEEN_MAX) {
        snprintf(seen[seen_n++], sizeof seen[0], "%s", g_sprintf_buf);
    }
}

// The target's picture as a timed call saw it (a rumour's page while it is open).
enum { PICS_MAX = 2 };
static uint8_t pics[PICS_MAX][W * H];
static int pics_n;
static void see_pic(void)
{
    if (pics_n < PICS_MAX) {
        memcpy(pics[pics_n++], tgt->bits, (size_t)W * H);
    }
}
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

// Every module at its program image, in virtual time at 0 on the fixed clock with the observer,
// the log empty, the schedule empty, g_rand seeded. [maintenance #389]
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
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    acts_n = 0;
    opened = false;
    events_subscribe(on_event, NULL);
    g_rand.seed = SEED;
    return true;
}

#ifndef SPACE_TAVERN_EXITS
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
#endif

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static uint8_t save_sf[SAVE_SF], save_op[SAVE_OP];
static char cur_dir[1024];
#ifndef SPACE_TAVERN_EXITS
static size_t live_before; // the blocks before the run (the exits build reads none)
#endif

// A current game's file from bytes.
static bool cur_put(const char *name, const uint8_t *bytes, size_t n)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", cur_dir, name);
    return host_save_file(path, bytes, n);
}

// The record bytes crw_put writes for sailor k: zeros, "S<k>" at +12Ch, hp at +8.
static void crw_record(int k, int16_t hp, uint8_t *rec)
{
    memset(rec, 0, REC);
    rec[REC_HP] = (uint8_t)hp;
    rec[REC_HP + 1] = (uint8_t)((uint16_t)hp >> 8);
    snprintf((char *)rec + REC_NAME, 26, "S%d", k);
}

// DEFAULT.CRW: the count word, n records of crw_record with hps[k] (NULL: 1 each), then extra bytes
// of a cut record.
static bool crw_put(uint16_t word, const int16_t *hps, int n, int extra)
{
    size_t size = 2 + (size_t)REC * (size_t)n + (size_t)extra;
    uint8_t *b = calloc(size + 1, 1);
    if (b == NULL) {
        return false;
    }
    b[0] = (uint8_t)word;
    b[1] = (uint8_t)(word >> 8);
    for (int k = 0; k < n; k++) {
        crw_record(k, hps != NULL ? hps[k] : 1, b + 2 + (size_t)k * REC);
    }
    bool ok = cur_put("DEFAULT.CRW", b, size);
    free(b);
    return ok;
}

// The block byte of sailor k's block j in the fixture's CREW.PIM.
static uint8_t pim_byte(int k, int j) { return (uint8_t)(k * 0x10 + j + 1); }

// CREW.PIM of n sailors (sailor k's block j filled with k x 10h + j + 1), cut to size bytes when
// size is below n x 880h.
static bool crew_pim_put(int n, size_t size)
{
    size_t full = (size_t)n * BLOCKS;
    uint8_t *b = calloc(full + 1, 1);
    if (b == NULL) {
        return false;
    }
    for (int k = 0; k < n; k++) {
        for (int j = 0; j < 16; j++) {
            memset(b + (size_t)k * BLOCKS + (size_t)j * ITEM_BLOCK, pim_byte(k, j), ITEM_BLOCK);
        }
    }
    bool ok = cur_put("CREW.PIM", b, size < full ? size : full);
    free(b);
    return ok;
}

// DEFAULT.PIM of the ten officers, officer i's byte j (i x 10h + j).
static uint8_t officer_pim[10 * BLOCKS];
static bool pim_put(void)
{
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < BLOCKS; j++) {
            officer_pim[i * BLOCKS + j] = (uint8_t)(i * 0x10 + j);
        }
    }
    return cur_put("DEFAULT.PIM", officer_pim, sizeof officer_pim);
}

static const int16_t fx_hps[4] = {5, -10, -3, 7};

// The sandbox start (test_town.c's) and the tavern's state (the file's header).
static bool tavern_begin(const char *leaf)
{
    if (!start() || !content_set_installation(game_dir())) {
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
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            tgt->bits[y * W + x] = (uint8_t)((x * 7 + y * 13) & 0xFF);
        }
    }
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
    sysmenu_load();
    if (g_panel_last_button == NULL) {
        return false;
    }
    memset(save_sf, 0xEE, sizeof save_sf);
    memset(save_op, 0xEE, sizeof save_op);
    g_save_buffer = save_sf;
    g_sf3.save_op_buffer = save_op;
    g_world.dgroup.docking = 1;
    g_world.dgroup.story_stage = 1;
    g_world.dgroup.year = 5;
    g_world.dgroup.day = 100;
    snprintf(cur_dir, sizeof cur_dir, "%s/%s", SJPORT_TEST_SCRATCH, leaf);
    if (!host_remove_tree(cur_dir) || !host_make_dirs(cur_dir)) {
        return false;
    }
    FilesPlaces places = {NULL, cur_dir};
    files_set_places(&places);
    PARTY *p = &g_party;
    for (int i = 0; i < 10; i++) {
        CHARACTER *c = &p->crew[i];
        memset(c->name, 0, sizeof c->name);
        snprintf(c->name, sizeof c->name, "MEMBER%d", i);
        c->id = (int16_t)(i + 1);
        c->hp = i == 0 ? 20 : 5;
        c->hp_max = 30;
        c->class_bits = 4;
        c->level = (uint8_t)(i == 0 ? 8 : i);
        c->race = (uint8_t)(i % 3);
        c->alignment = (uint8_t)(10 + i);
        c->ac_bonus = 3;
        for (int a = 0; a < 6; a++) {
            c->abilities[a] = (uint8_t)(10 + a);
        }
        for (int j = 0; j < 16; j++) {
            c->item_ids[j] = (int16_t)(i == 0 ? 0 : i + j);
        }
    }
    p->crew[0].gender = 0;
    p->crew[0].prestige = 10;
    p->crew[0].gold = 1000;
    p->avg_level = 7;
    p->crew_alive = 20;
    p->sailor_count = 4;
    ROL *l = &g_sf3.port_ledger;
    memset(l, 0, sizeof *l);
    l->sailors = 30;
    l->officers = 30;
    l->sailor_dice.sides = 6;
    l->sailor_dice.count = 2;
    l->sailor_dice.bonus = 9;
    SHIP *ship = &g_world.game.ship;
    ship->crew_max = 100;
    ship->crew_min = 5;
    ship->party = 1;
    ship->helm = 2;
    ship->maneuver_base = 3;
    p->position_level[2] = 16;
    g_prefs.difficulty = 1;
    for (size_t k = 0; k < COUNT(g_world.game.crew_hp); k++) {
        g_world.game.crew_hp[k] = 0x5A5A;
    }
    party_write(p, "default.pty");
    if (!pim_put() || !crw_put(4, fx_hps, 4, 0) || !crew_pim_put(4, (size_t)4 * BLOCKS)) {
        return false;
    }
    g_rand.seed = SEED;
    log_n = 0;
    opened = false; // the schedule starts at the call's first observation
    acts_n = 0;
#ifndef SPACE_TAVERN_EXITS
    seen_n = 0;
    pics_n = 0;
    live_before = mem_test_live();
#endif
    return true;
}

#ifndef SPACE_TAVERN_EXITS

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// ------------------------------------------------------------------------------ the streams

// One draw's want: scaled by k (r x k / 8000h; 0 the raw r) within lo..hi.
typedef struct Dr {
    int32_t k, lo, hi;
} Dr;

// The first seed from 1 whose first n draws meet d; 0 when none below 2^27.
static uint32_t seed_for(const Dr *d, int n)
{
    for (uint32_t s = 1; s < 0x8000000u; s++) {
        BorlandRand r = {s};
        bool ok = true;
        for (int i = 0; ok && i < n; i++) {
            int32_t v = brand_rand(&r);
            if (d[i].k != 0) {
                v = v * d[i].k / 0x8000;
            }
            ok = v >= d[i].lo && v <= d[i].hi;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

// r advanced by n draws.
static void skip(BorlandRand *r, int n)
{
    for (int i = 0; i < n; i++) {
        (void)brand_rand(r);
    }
}

// The d100 of a draw.
static int16_t d100(BorlandRand *r) { return (int16_t)((int32_t)brand_rand(r) * 100 / 0x8000); }

// MONSTERS.CHR's record 1 as crew_sailors_change takes it (F-3).
static CHARACTER sailor_base(void)
{
    CHARACTER ch;
    memset(&ch, 0, sizeof ch);
    monster_read(0, &ch);
    ch.level = 1;
    ch.icon = 13;
    return ch;
}

// F-3's new sailors on r: count of them after survivors kept, each from the previous one's bytes,
// with the captain's level; their records into out (count x 20Ch bytes, NULL: none kept).
static void ref_sailors(BorlandRand *r, int16_t survivors, int16_t count, uint8_t capt_level,
                        uint8_t *out)
{
    CHARACTER ch = sailor_base();
    for (int16_t i = 0; i < count; i++) {
        ch.gender = d100(r) >= 90 ? 1 : 0;
        ch.level = (uint8_t)(capt_level / 3);
        if (ch.level == 0) {
            ch.level = 1;
        }
        snprintf(ch.name, sizeof ch.name, "CREW %d", survivors + i);
        char_roll(&ch, r);
        if (out != NULL) {
            world_character_write(&ch, out + (size_t)i * REC);
        }
    }
}

// F-6's recruit for slot on r (after the offer's d100) from before, the party before the call.
static CHARACTER ref_recruit(BorlandRand *r, const PARTY *before, int slot)
{
    static const char *const male[10] = {"",
                                         "HOMER ILLIAD",
                                         "SCOPES MOSEY",
                                         "MORACK KLIK",
                                         "GREVLIN DORV",
                                         "PETER THE BRAVE",
                                         "MARKUS BELVIN",
                                         "ELDRAN WHITEGLOVE",
                                         "GRIMM FORMIST",
                                         "SWIFTY NOBELLS"};
    static const char *const female[10] = {"",
                                           "CAROLINE CLOVERLEAF",
                                           "LILAC THE SWIFT",
                                           "MAURINE THE MERRY",
                                           "TISH YULDIRWICK",
                                           "DANIELLE GOSHKIN",
                                           "HOLLY GREEN",
                                           "ANITA COULREN",
                                           "KAYLA THE SWIFT",
                                           "MADAME GOLDTOUCH"};
    static const uint8_t classes[10] = {1, 1, 1, 0x20, 0x20, 0x20, 4, 4, 4, 0x40};
    static const uint8_t icons[10] = {7, 7, 7, 10, 10, 10, 9, 9, 9, 11};
    const CHARACTER *capt = &before->crew[0];
    CHARACTER rec = before->crew[slot];
    rec.ac_bonus = 0;
    const char *name = capt->gender == 0 ? male[slot] : female[slot];
    memcpy(rec.name, name, strlen(name) + 1);
    rec.gender = capt->gender;
    rec.class_bits = classes[slot];
    rec.icon = icons[slot];
    memset(rec.item_ids, 0, sizeof rec.item_ids);
    int span = capt->level - 2;
    span = span > 9 ? 9 : span < 2 ? 2 : span;
    rec.level = (uint8_t)((int32_t)span * brand_rand(r) / 0x8000 + 2);
    char_roll(&rec, r);
    rec.alignment = before->crew[slot].alignment;
    return rec;
}

// ------------------------------------------------------------------------------ the checks

// The current game's name, its bytes (host_free) and length; NULL without it.
static uint8_t *cur_load(const char *name, size_t *n)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", cur_dir, name);
    *n = 0;
    return host_load_file(path, n);
}

// The current game's name equal to want's n bytes; the first difference on stderr.
static bool file_is(const char *name, const uint8_t *want, size_t n)
{
    size_t got_n = 0;
    uint8_t *got = cur_load(name, &got_n);
    bool ok = got != NULL && got_n == n && memcmp(got, want, n) == 0;
    if (!ok) {
        size_t at = 0;
        while (got != NULL && at < n && at < got_n && got[at] == want[at]) {
            at++;
        }
        fprintf(stderr, "%s: %zu bytes, want %zu; first difference at %zu\n", name, got_n, n, at);
    }
    host_free(got);
    return ok;
}

static bool file_absent(const char *name)
{
    size_t n = 0;
    uint8_t *got = cur_load(name, &n);
    host_free(got);
    return got == NULL;
}

// The installation's ART\ITEMS.ITM, loaded once.
static uint8_t *items_itm;
static size_t items_n;
static bool items_load(void)
{
    if (items_itm == NULL) {
        char path[1100];
        snprintf(path, sizeof path, "%s/ART/ITEMS.ITM", game_dir());
        items_itm = host_load_file(path, &items_n);
    }
    return items_itm != NULL && items_n >= ITEM_BLOCK;
}

// F-4's block for id: ITEMS.ITM's record at (id x 88h)'s low word when whole, else zeros.
static void item_block(int16_t id, uint8_t *out)
{
    size_t at = (uint16_t)((uint32_t)(uint16_t)id * ITEM_BLOCK);
    if (at + ITEM_BLOCK <= items_n) {
        memcpy(out, items_itm + at, ITEM_BLOCK);
    } else {
        memset(out, 0, ITEM_BLOCK);
    }
}

// A growing byte list for the expected files.
typedef struct Bytes {
    uint8_t *b;
    size_t n, cap;
} Bytes;

static void put(Bytes *x, const void *src, size_t n)
{
    if (x->n + n > x->cap) {
        size_t cap = (x->n + n) * 2 + 64;
        uint8_t *b = realloc(x->b, cap);
        if (b == NULL) {
            exit(98);
        }
        x->b = b;
        x->cap = cap;
    }
    memcpy(x->b + x->n, src, n);
    x->n += n;
}

static void put_word(Bytes *x, int16_t v)
{
    uint8_t w[2] = {(uint8_t)v, (uint8_t)((uint16_t)v >> 8)};
    put(x, w, 2);
}

// The fixture sailor k's 16 blocks (from a full CREW.PIM).
static void put_kept_blocks(Bytes *x, int k)
{
    uint8_t blk[ITEM_BLOCK];
    for (int j = 0; j < 16; j++) {
        memset(blk, pim_byte(k, j), ITEM_BLOCK);
        put(x, blk, ITEM_BLOCK);
    }
}

// A new sailor's 16 blocks by the ids of his record (rec: 20Ch bytes).
static void put_new_blocks(Bytes *x, const uint8_t *rec)
{
    uint8_t blk[ITEM_BLOCK];
    for (int j = 0; j < 16; j++) {
        int16_t id = (int16_t)(rec[REC_IDS + 2 * j] | rec[REC_IDS + 2 * j + 1] << 8);
        item_block(id, blk);
        put(x, blk, ITEM_BLOCK);
    }
}

// What every sandbox case ends with: no erase record, the blocks freed, the stream at seed, the
// leftover input drained.
static void tavern_end(int *utest_result, uint32_t seed)
{
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_EQ(N(seed), N(g_rand.seed));
    EXPECT_EQ(N(0), N(box_off)); // [DR-1.0.1 #288]
    box_off = 0;
    HostInput in;
    while (host_next_input(&in)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
}

#define TAVERN_END(seed) tavern_end(utest_result, (seed))

// The party's DEFAULT.PTY bytes for p.
static bool pty_is(const PARTY *p)
{
    static uint8_t rec[PARTY_SIZE];
    world_party_write(p, rec);
    return file_is("DEFAULT.PTY", rec, PARTY_SIZE);
}

// A character's bytes equal.
static bool char_is(const CHARACTER *a, const CHARACTER *b)
{
    static uint8_t ra[REC], rb[REC];
    world_character_write(a, ra);
    world_character_write(b, rb);
    bool ok = memcmp(ra, rb, REC) == 0;
    if (!ok) {
        fprintf(stderr, "the character differs: name %s/%s level %d/%d hp %d/%d xp %ld/%ld\n",
                a->name, b->name, a->level, b->level, a->hp, b->hp, (long)a->xp, (long)b->xp);
    }
    return ok;
}

// ============================================================ RP: tavern_rumor_pick_index

static World rp_world;
static PARTY rp_party;
static uint8_t fill_world[sizeof(World)];

// The globals filled with 5Ah, for RP and RC.
static void globals_5a(void)
{
    memset(&g_world, 0x5A, sizeof g_world);
    memset(&g_party, 0x5A, sizeof g_party);
    memset(&g_rand, 0x5A, sizeof g_rand);
    memset(fill_world, 0x5A, sizeof fill_world);
}

static bool globals_kept(void)
{
    uint8_t party[sizeof(PARTY)];
    memset(party, 0x5A, sizeof party);
    BorlandRand r;
    memset(&r, 0x5A, sizeof r);
    return memcmp(&g_world, fill_world, sizeof g_world) == 0 &&
           memcmp(&g_party, party, sizeof party) == 0 && g_rand.seed == r.seed;
}

// RP-1 (F-1): a d100 of 9 with rumor_next 0, 8, 9, 10 and FFh: the byte returned, next 1, 9, 0, 11
// and 0; one draw. RP-3: on a World and a stream of their own, the globals kept.
UTEST(tavern, RP_1_3_sequential)
{
    plain_begin();
    static const Dr d[1] = {{100, 9, 9}};
    uint32_t seed = seed_for(d, 1);
    ASSERT_NE(N(0), N(seed));
    static const uint8_t next[5][2] = {{0, 1}, {8, 9}, {9, 0}, {10, 11}, {0xFF, 0}};
    globals_5a();
    for (size_t i = 0; i < COUNT(next); i++) {
        memset(&rp_world, 0, sizeof rp_world);
        rp_world.game.rumor_next = next[i][0];
        BorlandRand r = {seed};
        int16_t got = tavern_rumor_pick_index(&rp_world, &r);
        EXPECT_EQ(N(next[i][0]), N(got));
        EXPECT_EQ(N(next[i][1]), N(rp_world.game.rumor_next));
        BorlandRand want = {seed};
        skip(&want, 1);
        EXPECT_EQ(N(want.seed), N(r.seed));
    }
    EXPECT_TRUE(globals_kept());
}

// RP-2 (F-1): a d100 of 10 then r giving 0 and 69 of 70: 10 and 79, rumor_next kept; two draws.
UTEST(tavern, RP_2_random)
{
    plain_begin();
    static const Dr lo[2] = {{100, 10, 10}, {70, 0, 0}};
    static const Dr hi[2] = {{100, 10, 10}, {70, 69, 69}};
    uint32_t seeds[2] = {seed_for(lo, 2), seed_for(hi, 2)};
    static const int16_t want[2] = {10, 79};
    globals_5a();
    for (int i = 0; i < 2; i++) {
        ASSERT_NE(N(0), N(seeds[i]));
        memset(&rp_world, 0, sizeof rp_world);
        rp_world.game.rumor_next = 5;
        BorlandRand r = {seeds[i]};
        EXPECT_EQ(N(want[i]), N(tavern_rumor_pick_index(&rp_world, &r)));
        EXPECT_EQ(N(5), N(rp_world.game.rumor_next));
        BorlandRand w = {seeds[i]};
        skip(&w, 2);
        EXPECT_EQ(N(w.seed), N(r.seed));
    }
    EXPECT_TRUE(globals_kept());
}

// ============================================================ RC: recruit_chance

// RC-1 (F-5): base 30 at the prestige bands' edges. RC-2: the floor at 5; base 255 at 79 is 455.
// RC-3: on a party of its own, the globals kept.
UTEST(tavern, RC_1_3_chance)
{
    plain_begin();
    globals_5a();
    static const int8_t prestige[13] = {-128, -1, 0, 18, 19, 38, 39, 58, 59, 78, 79, 127, 100};
    static const int16_t want[13] = {5, 5, 30, 30, 50, 50, 80, 80, 130, 130, 230, 230, 230};
    for (size_t i = 0; i < COUNT(prestige); i++) {
        memset(&rp_party, 0, sizeof rp_party);
        rp_party.crew[0].prestige = prestige[i];
        EXPECT_EQ(N(want[i]), N(recruit_chance(&rp_party, 30)));
    }
    rp_party.crew[0].prestige = 0;
    static const int16_t bases[4] = {0, 4, 5, 6};
    static const int16_t floors[4] = {5, 5, 5, 6};
    for (size_t i = 0; i < COUNT(bases); i++) {
        EXPECT_EQ(N(floors[i]), N(recruit_chance(&rp_party, bases[i])));
    }
    rp_party.crew[0].prestige = 79;
    EXPECT_EQ(N(455), N(recruit_chance(&rp_party, 255)));
    rp_party.crew[0].prestige = -1;
    EXPECT_EQ(N(5), N(recruit_chance(&rp_party, 54)));
    EXPECT_EQ(N(6), N(recruit_chance(&rp_party, 56)));
    EXPECT_TRUE(globals_kept());
}

// ============================================================ RR: tavern_rumor_read

// A scratch installation root/ART with the files given (name, bytes, n) made current.
static char inst_root[1024];
static bool inst_make(const char *leaf)
{
    snprintf(inst_root, sizeof inst_root, "%s/inst_%s", SJPORT_TEST_SCRATCH, leaf);
    char art[1100];
    snprintf(art, sizeof art, "%s/ART", inst_root);
    return host_remove_tree(inst_root) && host_make_dirs(art);
}

static bool inst_put(const char *name, const uint8_t *b, size_t n)
{
    char path[1200];
    snprintf(path, sizeof path, "%s/ART/%s", inst_root, name);
    return host_save_file(path, b, n);
}

// A RUM file of 80 encoded records, record i the text fn gives, padded with spaces.
static bool rum_put(const char *name, void (*fn)(int i, char *rec))
{
    static uint8_t b[80 * 256];
    for (int i = 0; i < 80; i++) {
        char rec[256];
        memset(rec, ' ', sizeof rec);
        fn(i, rec);
        xor_decode_record(rec);
        memcpy(b + i * 256, rec, 256);
    }
    return inst_put(name, b, sizeof b);
}

static const char *rum_tag;
static void rum_named(int i, char *rec)
{
    char text[32];
    int n = snprintf(text, sizeof text, "%s %d", rum_tag, i);
    memcpy(rec, text, (size_t)n);
}

static void rum_full(int i, char *rec) { memset(rec, 'A' + i % 26, 256); }

static void rum_spaces(int i, char *rec)
{
    memset(rec, 'B', 253);
    (void)i;
}

static void rum_nul(int i, char *rec)
{
    memset(rec, 'C', 256);
    rec[10] = '\0';
    (void)i;
}

// RR-1 (F-2): a scratch installation of R3T.RUM and R6F.RUM (record i "R<n><X> <i>"): (1, 0, buf,
// 3) "R3T 0" from "r3t.rum", (0, 79, buf, 6) "R6F 79" from "r6f.rum"; buf returned. RR-2: records
// of 256 non-space bytes (256 characters, the NUL at 256), of 253 and 3 spaces (trimmed), with a
// NUL at 10 (10 characters).
UTEST(tavern, RR_1_2_crafted)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tavern_begin("rr1"));
    ASSERT_TRUE(inst_make("rr1"));
    rum_tag = "R3T";
    ASSERT_TRUE(rum_put("R3T.RUM", rum_named));
    rum_tag = "R6F";
    ASSERT_TRUE(rum_put("R6F.RUM", rum_named));
    ASSERT_TRUE(rum_put("R1T.RUM", rum_full));
    ASSERT_TRUE(rum_put("R2T.RUM", rum_spaces));
    ASSERT_TRUE(rum_put("R4T.RUM", rum_nul));
    ASSERT_TRUE(content_set_installation(inst_root));
    static char buf[258];
    memset(buf, 0x77, sizeof buf);
    EXPECT_TRUE(tavern_rumor_read(1, 0, buf, 3) == buf);
    EXPECT_STREQ("R3T 0", buf);
    EXPECT_STREQ("r3t.rum", g_sprintf_buf);
    EXPECT_TRUE(tavern_rumor_read(0, 79, buf, 6) == buf);
    EXPECT_STREQ("R6F 79", buf);
    EXPECT_STREQ("r6f.rum", g_sprintf_buf);
    EXPECT_TRUE(tavern_rumor_read(7, 1, buf, 1) == buf);
    EXPECT_EQ(N(256), N(strlen(buf)));
    EXPECT_EQ('B', buf[0]);
    EXPECT_EQ('B', buf[255]);
    EXPECT_TRUE(tavern_rumor_read(1, 2, buf, 2) == buf);
    EXPECT_EQ(N(253), N(strlen(buf)));
    EXPECT_TRUE(tavern_rumor_read(1, 3, buf, 4) == buf);
    EXPECT_EQ(N(10), N(strlen(buf)));
    EXPECT_EQ(N(0x77), N((uint8_t)buf[257]));
    ASSERT_TRUE(content_set_installation(game_dir()));
    TAVERN_END(SEED);
}

// RR-3 (F-2; TEXT.md): the shipped R1T record 2 is "BEHOLDER SHIPS WERE BATTLING NEAR KARPRI LAST
// YEAR."; R5F record 5 equals rumor_read(0, 5) (TEXT2.RUM: every tavern's rumours the parley's).
UTEST(tavern, RR_3_shipped)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tavern_begin("rr3"));
    static char buf[258], ref[258];
    tavern_rumor_read(1, 2, buf, 1);
    EXPECT_STREQ("BEHOLDER SHIPS WERE BATTLING NEAR KARPRI LAST YEAR.", buf);
    tavern_rumor_read(0, 5, buf, 5);
    rumor_read(0, 5, ref);
    EXPECT_GT(N(strlen(ref)), N(0));
    EXPECT_STREQ(ref, buf);
    TAVERN_END(SEED);
}

// ============================================================ CS: crew_sailors_change

// The seed giving CS-1's genders: d100 89 for the first new sailor and 90 for the second, after
// the first's char_roll.
static uint32_t cs1_seed(uint8_t capt_level)
{
    CHARACTER base = sailor_base();
    for (uint32_t s = 1; s < 0x1000000u; s++) {
        BorlandRand r = {s};
        if (d100(&r) != 89) {
            continue;
        }
        CHARACTER ch = base;
        ch.level = (uint8_t)(capt_level / 3);
        char_roll(&ch, &r);
        if (d100(&r) == 90) {
            return s;
        }
    }
    return 0;
}

// The fixture's survivor records S0, S2, S3 (k) into x.
static void put_survivor(Bytes *x, int k)
{
    uint8_t rec[REC];
    crw_record(k, fx_hps[k], rec);
    put(x, rec, REC);
}

// CS-1 (GD:PD-44 at a hire; F-3, F-4, D-5): [S0 5, S1 -10, S2 -3, S3 7], count 2, d100s 89 and 90:
// DEFAULT.CRW [S0, S2, S3, N1, N2] (N the reference's: genders 0 and 1, "CREW 3" and "CREW 4",
// level 8 / 3 = 2, icon 13); CREW.PIM S0's, S2's and S3's own blocks, then each new one's by his
// record's ids (MONSTERS.CHR's 35, 32, 47, 60, 37, then zeros: ITEMS.ITM's records 35, 32, 47, 60,
// 37 and 0); sailor_count 5; DEFAULT.PTY the party at its write (the split after it); no TEMP.CRW;
// the stream the reference's.
UTEST(tavern, CS_1_hire)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tavern_begin("cs1"));
    ASSERT_TRUE(items_load());
    uint32_t seed = cs1_seed(8);
    ASSERT_NE(N(0), N(seed));
    g_rand.seed = seed;
    static PARTY before;
    memcpy(&before, &g_party, sizeof before);
    crew_sailors_change(&g_world, &g_party, 2, &g_rand);
    BorlandRand r = {seed};
    static uint8_t fresh[2 * REC];
    ref_sailors(&r, 3, 2, 8, fresh);
    CHARACTER n1;
    CHARACTER n2;
    world_character_read(fresh, &n1);
    world_character_read(fresh + REC, &n2);
    EXPECT_EQ(N(0), N(n1.gender));
    EXPECT_EQ(N(1), N(n2.gender));
    EXPECT_STREQ("CREW 3", n1.name);
    EXPECT_STREQ("CREW 4", n2.name);
    EXPECT_EQ(N(13), N(n1.icon));
    EXPECT_EQ(N(35), N(n1.item_ids[0]));
    EXPECT_EQ(N(37), N(n2.item_ids[4]));
    EXPECT_EQ(N(0), N(n2.item_ids[15]));
    Bytes crw = {NULL, 0, 0};
    put_word(&crw, 5);
    put_survivor(&crw, 0);
    put_survivor(&crw, 2);
    put_survivor(&crw, 3);
    put(&crw, fresh, 2 * REC);
    EXPECT_TRUE(file_is("DEFAULT.CRW", crw.b, crw.n));
    Bytes pim = {NULL, 0, 0};
    put_kept_blocks(&pim, 0);
    put_kept_blocks(&pim, 2);
    put_kept_blocks(&pim, 3);
    put_new_blocks(&pim, fresh);
    put_new_blocks(&pim, fresh + REC);
    EXPECT_TRUE(file_is("CREW.PIM", pim.b, pim.n));
    free(crw.b);
    free(pim.b);
    EXPECT_EQ(N(5), N(g_party.sailor_count));
    before.sailor_count = 5;
    EXPECT_TRUE(pty_is(&before));
    EXPECT_TRUE(file_absent("TEMP.CRW"));
    TAVERN_END(r.seed);
}

// CS-2 (GD:PD-44 at a leave; D-5): CS-1's files, count -1: [S0, S2] with their own blocks; -2:
// [S0]; 0: [S0, S2, S3]; no draw.
UTEST(tavern, CS_2_leave)
{
    SANDBOX_CASE();
    static const struct {
        int16_t count;
        int kept;
    } rows[3] = {{-1, 2}, {-2, 1}, {0, 3}};
    static const int order[3] = {0, 2, 3};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("cs2"));
        crew_sailors_change(&g_world, &g_party, rows[i].count, &g_rand);
        Bytes crw = {NULL, 0, 0};
        Bytes pim = {NULL, 0, 0};
        put_word(&crw, (int16_t)rows[i].kept);
        for (int k = 0; k < rows[i].kept; k++) {
            put_survivor(&crw, order[k]);
            put_kept_blocks(&pim, order[k]);
        }
        EXPECT_TRUE(file_is("DEFAULT.CRW", crw.b, crw.n));
        EXPECT_TRUE(file_is("CREW.PIM", pim.b, pim.n));
        EXPECT_EQ(N(rows[i].kept), N(g_party.sailor_count));
        free(crw.b);
        free(pim.b);
        TAVERN_END(SEED);
    }
}

// CS-3 (F-3): the captain's level 2, 3, 5, 6 and 255: the new sailor's level before char_roll 1, 1,
// 1, 2 and 85 (byte / 3, 0 made 1): his record the reference's of that level.
UTEST(tavern, CS_3_levels)
{
    SANDBOX_CASE();
    static const uint8_t levels[5] = {2, 3, 5, 6, 255};
    for (size_t i = 0; i < COUNT(levels); i++) {
        ASSERT_TRUE(tavern_begin("cs3"));
        g_party.crew[0].level = levels[i];
        crew_sailors_change(&g_world, &g_party, 1, &g_rand);
        BorlandRand r = {SEED};
        uint8_t fresh[REC];
        ref_sailors(&r, 3, 1, levels[i], fresh);
        size_t n = 0;
        uint8_t *got = cur_load("DEFAULT.CRW", &n);
        ASSERT_TRUE(got != NULL);
        ASSERT_EQ(N(2 + 4 * REC), N(n));
        EXPECT_EQ(0, memcmp(got + 2 + 3 * REC, fresh, REC));
        host_free(got);
        TAVERN_END(r.seed);
    }
}

// CS-4 (GD:PD-44; D-5): count 0 with CREW.PIM of 3 x 880h + 88h + 40 bytes: S0's and S2's blocks,
// S3's (old 3) first block kept, the second and the rest zeros; without CREW.PIM every kept block
// zeros.
UTEST(tavern, CS_4_short_pim)
{
    SANDBOX_CASE();
    for (int row = 0; row < 2; row++) {
        ASSERT_TRUE(tavern_begin("cs4"));
        if (row == 0) {
            ASSERT_TRUE(crew_pim_put(4, (size_t)3 * BLOCKS + ITEM_BLOCK + 40));
        } else {
            ASSERT_EQ(N(0), N(files_unlink("crew.pim")));
        }
        crew_sailors_change(&g_world, &g_party, 0, &g_rand);
        Bytes pim = {NULL, 0, 0};
        uint8_t zero[BLOCKS];
        memset(zero, 0, sizeof zero);
        if (row == 0) {
            put_kept_blocks(&pim, 0);
            put_kept_blocks(&pim, 2);
            uint8_t blk[ITEM_BLOCK];
            memset(blk, pim_byte(3, 0), ITEM_BLOCK);
            put(&pim, blk, ITEM_BLOCK);
            put(&pim, zero, BLOCKS - ITEM_BLOCK);
        } else {
            put(&pim, zero, BLOCKS);
            put(&pim, zero, BLOCKS);
            put(&pim, zero, BLOCKS);
        }
        EXPECT_TRUE(file_is("CREW.PIM", pim.b, pim.n));
        free(pim.b);
        TAVERN_END(SEED);
    }
}

// CS-5 (GD §13: the count below 0; F-4): [S0 1, S1 1], count -5: the word FFFDh alone, sailor_count
// -3, CREW.PIM empty, crew_alive -3 + the positions, gunners -3, spare 0, sailing 0, the ship's
// crew 253.
UTEST(tavern, CS_5_negative)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tavern_begin("cs5"));
    ASSERT_TRUE(crw_put(2, NULL, 2, 0));
    g_party.crew_positions[0] = 1;
    g_party.crew_positions[3] = 1;
    crew_sailors_change(&g_world, &g_party, -5, &g_rand);
    static const uint8_t word[2] = {0xFD, 0xFF};
    EXPECT_TRUE(file_is("DEFAULT.CRW", word, 2));
    EXPECT_TRUE(file_is("CREW.PIM", word, 0));
    EXPECT_EQ(N(-3), N(g_party.sailor_count));
    EXPECT_EQ(N(-1), N(g_party.crew_alive));
    EXPECT_EQ(N(-3), N(g_party.gunners));
    EXPECT_EQ(N(0), N(g_party.spare_crew));
    EXPECT_EQ(N(0), N(g_party.sailing_crew));
    EXPECT_EQ(N(0), N(g_party.gunners_needed));
    EXPECT_EQ(N(253), N(g_world.game.ship.crew));
    TAVERN_END(SEED);
}

// CS-6 (F-4's split): positions [1, 0, 2, 0, 0, 3]; slots 0, 5 and 9 installed with crew 2, 3 and
// 4, slot 1 empty with 7 (needed 9); count 0 over new living sailors: 20: alive 23, gunners 9,
// spare 6, sailing 5, crew 20; 9: 9, 0, 0; 8: 8, 0, 0; crew_min 11 and 12 at 20: sailing 11, spare
// 0; slot 9 alone: needed 4; 300 with needed 0 and crew_min 0: crew 44 (300's low byte).
UTEST(tavern, CS_6_split)
{
    SANDBOX_CASE();
    static const struct {
        int n;
        uint8_t crew_min;
        bool slot9_only, none;
        int16_t alive, needed, gunners, spare, sailing;
        uint8_t crew;
    } rows[7] = {
        {20, 5, false, false, 23, 9, 9, 6, 5, 20},   {9, 5, false, false, 12, 9, 9, 0, 0, 9},
        {8, 5, false, false, 11, 9, 8, 0, 0, 8},     {20, 11, false, false, 23, 9, 9, 0, 11, 20},
        {20, 12, false, false, 23, 9, 9, 0, 11, 20}, {20, 5, true, false, 23, 4, 4, 11, 5, 20},
        {300, 0, false, true, 303, 0, 0, 300, 0, 44}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("cs6"));
        ASSERT_TRUE(crw_put((uint16_t)rows[i].n, NULL, rows[i].n, 0));
        static const uint8_t positions[6] = {1, 0, 2, 0, 0, 3};
        memcpy(g_party.crew_positions, positions, sizeof positions);
        SHIP *ship = &g_world.game.ship;
        ship->crew_min = rows[i].crew_min;
        if (!rows[i].none) {
            if (!rows[i].slot9_only) {
                ship->slots[0].item = 1;
                ship->slots[0].crew = 2;
                ship->slots[5].item = 2;
                ship->slots[5].crew = 3;
            }
            ship->slots[1].item = 0;
            ship->slots[1].crew = 7;
            ship->slots[9].item = 3;
            ship->slots[9].crew = 4;
        }
        crew_sailors_change(&g_world, &g_party, 0, &g_rand);
        bool ok = g_party.crew_alive == rows[i].alive && g_party.gunners_needed == rows[i].needed &&
                  g_party.gunners == rows[i].gunners && g_party.spare_crew == rows[i].spare &&
                  g_party.sailing_crew == rows[i].sailing && ship->crew == rows[i].crew &&
                  g_party.sailor_count == rows[i].n;
        if (!ok) {
            fprintf(stderr,
                    "CS-6 row %zu: alive %d needed %d gunners %d spare %d sailing %d crew %d\n", i,
                    g_party.crew_alive, g_party.gunners_needed, g_party.gunners, g_party.spare_crew,
                    g_party.sailing_crew, ship->crew);
        }
        EXPECT_TRUE(ok);
        TAVERN_END(SEED);
    }
}

// CS-7 (F-10 (d), C-6: the short-read rule): count 0 over CW-14's files (count 1 over hp -9; 1 over
// -10; 4 over -9, -10, 1, -9; 2 over them; 5 over them and 100 bytes; 0; FFFFh), a 0-byte and a
// 1-byte file: sailor_count 1, 0, 3, 1, 3, 0, 0, 0 and 0, each 110 less the room space_sailor_room
// gives those files (CW-14's 109, 110, 107, 109, 107, 110, 110); the 100 bytes neither counted nor
// written.
UTEST(tavern, CS_7_short_reads)
{
    SANDBOX_CASE();
    static const int16_t four[4] = {-9, -10, 1, -9};
    static const int16_t nine[1] = {-9};
    static const int16_t ten[1] = {-10};
    static const struct {
        const int16_t *hps;
        int n, extra, size; // size >= 0: a raw file of that many bytes
        uint16_t word;
        int16_t want;
    } rows[9] = {{nine, 1, 0, -1, 1, 1},      {ten, 1, 0, -1, 1, 0},    {four, 4, 0, -1, 4, 3},
                 {four, 4, 0, -1, 2, 1},      {four, 4, 100, -1, 5, 3}, {four, 0, 0, -1, 0, 0},
                 {four, 4, 0, -1, 0xFFFF, 0}, {NULL, 0, 0, 0, 0, 0},    {NULL, 0, 0, 1, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("cs7"));
        if (rows[i].size >= 0) {
            static const uint8_t one[1] = {5};
            ASSERT_TRUE(cur_put("DEFAULT.CRW", one, (size_t)rows[i].size));
        } else {
            ASSERT_TRUE(crw_put(rows[i].word, rows[i].hps, rows[i].n, rows[i].extra));
        }
        crew_sailors_change(&g_world, &g_party, 0, &g_rand);
        EXPECT_EQ(N(rows[i].want), N(g_party.sailor_count));
        size_t n = 0;
        uint8_t *got = cur_load("DEFAULT.CRW", &n);
        EXPECT_EQ(N(2 + (size_t)rows[i].want * REC), N(n));
        host_free(got);
        TAVERN_END(SEED);
    }
}

// CS-8 (GD:PD-68, C-6): 108 records (100 at 1, 5 at -9, 3 at -10), count 5: 110 records, the 3
// dead dropped, the downed kept in their order, the 5 new after them.
UTEST(tavern, CS_8_cap)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tavern_begin("cs8"));
    static int16_t hps[108];
    for (int k = 0; k < 108; k++) {
        hps[k] = k < 100 ? 1 : k < 105 ? -9 : -10;
    }
    ASSERT_TRUE(crw_put(108, hps, 108, 0));
    crew_sailors_change(&g_world, &g_party, 5, &g_rand);
    EXPECT_EQ(N(110), N(g_party.sailor_count));
    size_t n = 0;
    uint8_t *got = cur_load("DEFAULT.CRW", &n);
    ASSERT_TRUE(got != NULL);
    EXPECT_EQ(N(2 + 110 * REC), N(n));
    uint8_t rec[REC];
    crw_record(104, -9, rec);
    EXPECT_EQ(0, memcmp(got + 2 + 104 * REC, rec, REC));
    BorlandRand r = {SEED};
    static uint8_t fresh[5 * REC];
    ref_sailors(&r, 105, 5, 8, fresh);
    EXPECT_EQ(0, memcmp(got + 2 + 105 * REC, fresh, sizeof fresh));
    host_free(got);
    TAVERN_END(r.seed);
}

// [DR-1.0.1 #288] CS-12 (F-4): 125 records at 1, count 5: 130 sailors, the count word 130 (82h,
// 00h: the audit's CONST-217c7901 shifts the high byte by 7, 0182h).
UTEST(tavern, CS_12_count_word)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tavern_begin("cs12"));
    static int16_t hps[125];
    for (int k = 0; k < 125; k++) {
        hps[k] = 1;
    }
    ASSERT_TRUE(crw_put(125, hps, 125, 0));
    crew_sailors_change(&g_world, &g_party, 5, &g_rand);
    EXPECT_EQ(N(130), N(g_party.sailor_count));
    size_t n = 0;
    uint8_t *got = cur_load("DEFAULT.CRW", &n);
    ASSERT_TRUE(got != NULL);
    EXPECT_EQ(N(2 + 130 * REC), N(n));
    EXPECT_EQ(N(0x82), N(got[0]));
    EXPECT_EQ(N(0), N(got[1]));
    host_free(got);
    BorlandRand r = {SEED};
    static uint8_t fresh[5 * REC];
    ref_sailors(&r, 125, 5, 8, fresh);
    TAVERN_END(r.seed);
}

// CS-9 (F-4, D-5): a scratch installation of ITEMS.ITM and a MONSTERS.CHR whose record 1 names ids
// 211, 212, 0, 1, ..., 13; count 1: the new sailor's blocks ITEMS.ITM's record 211, a zeroed block
// (212 past the end), records 0, 1, ..., 13.
UTEST(tavern, CS_9_ids)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tavern_begin("cs9"));
    ASSERT_TRUE(items_load());
    ASSERT_EQ(N(212 * ITEM_BLOCK), N(items_n));
    char path[1100];
    snprintf(path, sizeof path, "%s/ART/MONSTERS.CHR", game_dir());
    size_t mon_n = 0;
    uint8_t *mon = host_load_file(path, &mon_n);
    ASSERT_TRUE(mon != NULL && mon_n >= 2 * REC);
    for (int j = 0; j < 16; j++) {
        int16_t id = (int16_t)(j == 0 ? 211 : j == 1 ? 212 : j - 2);
        mon[REC + REC_IDS + 2 * j] = (uint8_t)id;
        mon[REC + REC_IDS + 2 * j + 1] = (uint8_t)(id >> 8);
    }
    ASSERT_TRUE(inst_make("cs9"));
    ASSERT_TRUE(inst_put("MONSTERS.CHR", mon, mon_n));
    ASSERT_TRUE(inst_put("ITEMS.ITM", items_itm, items_n));
    host_free(mon);
    ASSERT_TRUE(content_set_installation(inst_root));
    crew_sailors_change(&g_world, &g_party, 1, &g_rand);
    size_t n = 0;
    uint8_t *got = cur_load("CREW.PIM", &n);
    ASSERT_TRUE(got != NULL);
    ASSERT_EQ(N(4 * BLOCKS), N(n));
    const uint8_t *fresh = got + 3 * BLOCKS;
    EXPECT_EQ(0, memcmp(fresh, items_itm + 211 * ITEM_BLOCK, ITEM_BLOCK));
    uint8_t zero[ITEM_BLOCK];
    memset(zero, 0, sizeof zero);
    EXPECT_EQ(0, memcmp(fresh + ITEM_BLOCK, zero, ITEM_BLOCK));
    for (int j = 2; j < 16; j++) {
        EXPECT_EQ(0, memcmp(fresh + j * ITEM_BLOCK, items_itm + (j - 2) * ITEM_BLOCK, ITEM_BLOCK));
    }
    host_free(got);
    ASSERT_TRUE(content_set_installation(game_dir()));
    BorlandRand r = {SEED};
    ref_sailors(&r, 3, 1, 8, NULL);
    TAVERN_END(r.seed);
}

// CS-10 (TA:§4.11, AD-4): CS-1's hire on a World, a party and a stream of their own: g_world,
// g_party and g_rand (5Ah) unchanged; DEFAULT.PTY the own party's at its write.
static World cs10_world;
static PARTY cs10_party;

UTEST(tavern, CS_10_own_state)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tavern_begin("cs10"));
    memcpy(&cs10_world, &g_world, sizeof cs10_world);
    memcpy(&cs10_party, &g_party, sizeof cs10_party);
    static PARTY before;
    memcpy(&before, &g_party, sizeof before);
    globals_5a();
    BorlandRand r = {SEED};
    crew_sailors_change(&cs10_world, &cs10_party, 2, &r);
    EXPECT_TRUE(globals_kept());
    EXPECT_EQ(N(5), N(cs10_party.sailor_count));
    before.sailor_count = 5;
    EXPECT_TRUE(pty_is(&before));
    BorlandRand want = {SEED};
    ref_sailors(&want, 3, 2, 8, NULL);
    EXPECT_EQ(N(want.seed), N(r.seed));
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
}

// CS-11 (GD:PD-44 after the wages): crew_wages_pay with CS-1's files, sailor_count 4, days 30
// (wages 16), typed 12: "1 OF YOUR CREW LEAVES FOR LACK OF PAY."; [S0, S2] with their own blocks.
UTEST(tavern, CS_11_wages)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tavern_begin("cs11"));
    g_world.game.wages_year = 5;
    g_world.game.wages_day = 70;
    int step = typed(1, "12");
    at_key(step, SC_ENTER);
    safety_keys();
    EXPECT_EQ(N(1), N(crew_wages_pay()));
    static const char *const want[1] = {"box: 1 OF YOUR CREW LEAVES FOR LACK OF PAY."};
    EXPECT_TRUE(LOG_IS(want));
    Bytes crw = {NULL, 0, 0};
    Bytes pim = {NULL, 0, 0};
    put_word(&crw, 2);
    put_survivor(&crw, 0);
    put_survivor(&crw, 2);
    put_kept_blocks(&pim, 0);
    put_kept_blocks(&pim, 2);
    EXPECT_TRUE(file_is("DEFAULT.CRW", crw.b, crw.n));
    EXPECT_TRUE(file_is("CREW.PIM", pim.b, pim.n));
    free(crw.b);
    free(pim.b);
    TAVERN_END(SEED);
}

// ============================================================ TR: tavern_recruit

// One call of tavern_recruit(esc) with the safety keys.
static void recruit(int16_t esc)
{
    safety_keys();
    tavern_recruit(esc);
}

// TR-1 (F-6, F-8): officers 1-9 living (slot 9 at -9), the sailors' d100 30: no officer draw, "YOU
// GET NO OFFERS."; one draw.
UTEST(tavern, TR_1_no_offers)
{
    SANDBOX_CASE();
    static const Dr d[1] = {{100, 30, 30}};
    uint32_t seed = seed_for(d, 1);
    ASSERT_NE(N(0), N(seed));
    ASSERT_TRUE(tavern_begin("tr1"));
    g_party.crew[9].hp = -9;
    g_rand.seed = seed;
    at_key(1, SC_ENTER);
    recruit(3);
    static const char *const want[1] = {BOX_NONE};
    EXPECT_TRUE(LOG_IS(want));
    BorlandRand r = {seed};
    skip(&r, 1);
    TAVERN_END(r.seed);
}

// TR-2, TR-3 (F-6): slot 4 at -10, the full ship (crew_alive 116: the sailors draw nothing). The
// officer's d100 29: the offer "A <l> LEVEL MAGE OFFERS TO JOIN YOUR CREW." in g_sprintf_buf at the
// box, refused (ESC): officers 30 to 20, the full ship's box alone, the party, DEFAULT.PTY and
// DEFAULT.PIM as they were; d100 30: no offer, officers 30, both boxes. Officers 11 (chance 11) and
// 10 (chance 10) with a d100 of 5: 1 and 10.
UTEST(tavern, TR_2_3_offer_refused)
{
    SANDBOX_CASE();
    static const struct {
        uint8_t officers, after;
        int16_t d;
        bool offer;
    } rows[4] = {{30, 20, 29, true}, {30, 30, 30, false}, {11, 1, 5, true}, {10, 10, 5, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        Dr d[1] = {{100, rows[i].d, rows[i].d}};
        uint32_t seed = seed_for(d, 1);
        ASSERT_NE(N(0), N(seed));
        ASSERT_TRUE(tavern_begin("tr2"));
        g_party.crew[4].hp = -10;
        g_party.crew_alive = 116;
        g_sf3.port_ledger.officers = rows[i].officers;
        party_write(&g_party, "default.pty");
        static PARTY before;
        memcpy(&before, &g_party, sizeof before);
        g_rand.seed = seed;
        BorlandRand r = {seed};
        skip(&r, 1);
        if (rows[i].offer) {
            (void)ref_recruit(&r, &before, 4);
            at_call(1, see_buf);
            at_key(2, SC_ESC);
            at_key(3, SC_ENTER);
        } else {
            at_key(1, SC_ENTER);
            at_key(2, SC_ENTER);
        }
        recruit(3);
        if (rows[i].offer) {
            static const char *const want[1] = {BOX_FULL};
            EXPECT_TRUE(LOG_IS(want));
            ASSERT_EQ(N(1), N(seen_n));
            BorlandRand rl = {seed};
            skip(&rl, 1);
            CHARACTER rec = ref_recruit(&rl, &before, 4);
            char text[80];
            snprintf(text, sizeof text, "A %d LEVEL MAGE OFFERS TO JOIN YOUR CREW.", rec.level);
            EXPECT_STREQ(text, seen[0]);
        } else {
            static const char *const want[2] = {BOX_FULL, BOX_NONE};
            EXPECT_TRUE(LOG_IS(want));
        }
        EXPECT_EQ(N(rows[i].after), N(g_sf3.port_ledger.officers));
        EXPECT_EQ(0, memcmp(&before.crew[4], &g_party.crew[4], sizeof before.crew[4]));
        EXPECT_TRUE(pty_is(&before));
        EXPECT_TRUE(file_is("DEFAULT.PIM", officer_pim, sizeof officer_pim));
        TAVERN_END(r.seed);
    }
}

// TR-4 (F-6, F-8; GD:RL-1, §13): slot 4 at -10 accepted (Enter), the full ship, the captain male
// and female, EASY and NORMAL: crew[4] the reference's ("GREVLIN DORV" / "TISH YULDIRWICK", id 5,
// the captain's gender, class 20h, icon 0Ah, ac_bonus 0, no ids, the dead's race and alignment);
// avg_level (7 + level) / 2; DEFAULT.PTY the party at its write; DEFAULT.PIM slot 4's 16 blocks
// ITEMS.ITM's record 0, the rest as they were; crew_hp[4] its hit points; the ship updated once
// (EASY: speed 8 at least, maneuver 0; NORMAL: the reference's), reverse_speed_max 2.
static World tr4_world;
static PARTY tr4_party;

UTEST(tavern, TR_4_accepted)
{
    SANDBOX_CASE();
    ASSERT_TRUE(items_load());
    static const Dr d[1] = {{100, 0, 9}};
    uint32_t seed = seed_for(d, 1);
    ASSERT_NE(N(0), N(seed));
    for (int row = 0; row < 4; row++) {
        uint8_t gender = (uint8_t)(row & 1);
        int16_t diff = (int16_t)(row >> 1 ? 1 : 0);
        ASSERT_TRUE(tavern_begin("tr4"));
        g_party.crew[4].hp = -10;
        g_party.crew[0].gender = gender;
        g_party.crew_alive = 116;
        g_prefs.difficulty = diff;
        g_party.position_level[2] = 14; // speed 7
        g_world.game.ship.speed = 99;
        g_world.game.ship.maneuver = 99;
        static PARTY before;
        memcpy(&before, &g_party, sizeof before);
        g_rand.seed = seed;
        at_key(1, SC_ENTER);
        at_key(2, SC_ENTER);
        recruit(3);
        static const char *const want[1] = {BOX_FULL};
        EXPECT_TRUE(LOG_IS(want));
        BorlandRand r = {seed};
        skip(&r, 1);
        CHARACTER rec = ref_recruit(&r, &before, 4);
        EXPECT_STREQ(gender == 0 ? "GREVLIN DORV" : "TISH YULDIRWICK", rec.name);
        rec.id = 5;
        EXPECT_TRUE(char_is(&rec, &g_party.crew[4]));
        EXPECT_EQ(N(gender), N(g_party.crew[4].gender));
        EXPECT_EQ(N(0x20), N(g_party.crew[4].class_bits));
        EXPECT_EQ(N(10), N(g_party.crew[4].icon));
        EXPECT_EQ(N(0), N(g_party.crew[4].ac_bonus));
        EXPECT_EQ(N(1), N(g_party.crew[4].race));
        EXPECT_EQ(N(14), N(g_party.crew[4].alignment));
        EXPECT_EQ(N((7 + rec.level) / 2), N(g_party.avg_level));
        // DEFAULT.PTY is written before the ship's update, which changes no party field.
        EXPECT_TRUE(pty_is(&g_party));
        static uint8_t pim[sizeof officer_pim];
        memcpy(pim, officer_pim, sizeof pim);
        for (int j = 0; j < 16; j++) {
            memcpy(pim + 4 * BLOCKS + j * ITEM_BLOCK, items_itm, ITEM_BLOCK);
        }
        EXPECT_TRUE(file_is("DEFAULT.PIM", pim, sizeof pim));
        EXPECT_EQ(N(rec.hp), N(g_world.game.crew_hp[4]));
        EXPECT_EQ(N(0x5A5A), N(g_world.game.crew_hp[5]));
        memcpy(&tr4_world, &g_world, sizeof tr4_world);
        memcpy(&tr4_party, &g_party, sizeof tr4_party);
        SHIP *ref = &tr4_world.game.ship;
        BorlandRand rr = r;
        ship_speed_update(&tr4_party, ref, 0, &rr);
        ship_crew_update(&tr4_world, &tr4_party, ref, 0);
        EXPECT_EQ(N(diff == 0 ? 8 : 7), N(g_world.game.ship.speed));
        EXPECT_EQ(N(diff == 0 ? 0 : ref->maneuver), N(g_world.game.ship.maneuver));
        EXPECT_EQ(N(2), N(g_world.dgroup.reverse_speed_max));
        TAVERN_END(r.seed);
    }
}

// TR-5 (F-6): dead 2 and 7: slot 2 offered and taken (cleric 1, icon 7, "SCOPES MOSEY"); dead 9
// alone: thief 40h, icon 0Bh, "SWIFTY NOBELLS". [DR-1.0.1 #288] The captain dead with 9: slot 9
// still, the walk starting at slot 1 (the audit's CONST-8bc78399 starts at 0, the captain's).
// [DR-1.0.1 #288] The dead's record with id 55h: the hired one's id slot + 1 all the same (F-6:
// "the record into the slot with id slot + 1"), every other officer's record as it was (the
// audit's OFF-2458b49c writes the id into slot + 1, the dead's 55h kept).
static PARTY tr5_before;

UTEST(tavern, TR_5_slots)
{
    SANDBOX_CASE();
    static const Dr d[1] = {{100, 0, 9}};
    uint32_t seed = seed_for(d, 1);
    ASSERT_NE(N(0), N(seed));
    static const struct {
        int dead[2];
        int slot;
        uint8_t cls, icon;
        const char *name;
    } rows[3] = {{{2, 7}, 2, 1, 7, "SCOPES MOSEY"},
                 {{9, 9}, 9, 0x40, 11, "SWIFTY NOBELLS"},
                 {{0, 9}, 9, 0x40, 11, "SWIFTY NOBELLS"}}; // [DR-1.0.1 #288] the third
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("tr5"));
        g_party.crew[rows[i].dead[0]].hp = -10;
        g_party.crew[rows[i].dead[1]].hp = -12;
        g_party.crew_alive = 116;
        g_party.crew[rows[i].slot].id = 0x55;             // [DR-1.0.1 #288]
        memcpy(&tr5_before, &g_party, sizeof tr5_before); // [DR-1.0.1 #288]
        g_rand.seed = seed;
        at_key(1, SC_ENTER);
        at_key(2, SC_ENTER);
        recruit(3);
        const CHARACTER *c = &g_party.crew[rows[i].slot];
        EXPECT_STREQ(rows[i].name, c->name);
        EXPECT_EQ(N(rows[i].cls), N(c->class_bits));
        EXPECT_EQ(N(rows[i].icon), N(c->icon));
        EXPECT_EQ(N(rows[i].slot + 1), N(c->id));
        if (rows[i].slot == 2) {
            EXPECT_EQ(N(-12), N(g_party.crew[7].hp));
        }
        // [DR-1.0.1 #288]
        for (int k = 0; k < 10; k++) {
            if (k != rows[i].slot) {
                EXPECT_EQ(0, memcmp(&tr5_before.crew[k], &g_party.crew[k], sizeof g_party.crew[k]));
            }
        }
        HostInput in;
        while (host_next_input(&in)) {
        }
    }
}

// TR-6 (F-6): the captain's level 0, 3, 4, 11 and 12 with the level's draw at 32767: L 2, 2, 2, 9
// and 9, so levels 3, 3, 3, 10 and 10 in the offer's text; at 11 the draw 0: level 2. avg_level 255
// with a level 10 recruit accepted: 132.
UTEST(tavern, TR_6_levels)
{
    SANDBOX_CASE();
    static const Dr top[2] = {{100, 0, 9}, {0, 32767, 32767}};
    static const Dr bottom[2] = {{100, 0, 9}, {0, 0, 0}};
    uint32_t s_top = seed_for(top, 2);
    uint32_t s_bottom = seed_for(bottom, 2);
    ASSERT_NE(N(0), N(s_top));
    ASSERT_NE(N(0), N(s_bottom));
    static const struct {
        uint8_t capt;
        bool top;
        int level;
    } rows[6] = {{0, true, 3},   {3, true, 3},   {4, true, 3},
                 {11, true, 10}, {12, true, 10}, {11, false, 2}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("tr6"));
        g_party.crew[4].hp = -10;
        g_party.crew_alive = 116;
        g_party.crew[0].level = rows[i].capt;
        g_rand.seed = rows[i].top ? s_top : s_bottom;
        at_call(1, see_buf);
        at_key(2, SC_ESC);
        at_key(3, SC_ENTER);
        recruit(3);
        char text[80];
        snprintf(text, sizeof text, "A %d LEVEL MAGE OFFERS TO JOIN YOUR CREW.", rows[i].level);
        ASSERT_EQ(N(1), N(seen_n));
        EXPECT_STREQ(text, seen[0]);
        HostInput in;
        while (host_next_input(&in)) {
        }
    }
    ASSERT_TRUE(tavern_begin("tr6b"));
    g_party.crew[4].hp = -10;
    g_party.crew_alive = 116;
    g_party.crew[0].level = 12;
    g_party.avg_level = 255;
    g_rand.seed = s_top;
    at_key(1, SC_ENTER);
    at_key(2, SC_ENTER);
    recruit(3);
    EXPECT_EQ(N(10), N(g_party.crew[4].level));
    EXPECT_EQ(N(132), N(g_party.avg_level));
}

// TR-7 (F-7): crew_alive 115: the sailors' d100 drawn (30: no offer), "NO OFFERS"; 116: the full
// ship's box and "NO OFFERS", no draw; crew_max 10 (limit 15) with crew_alive 15 / 16 likewise.
UTEST(tavern, TR_7_full)
{
    SANDBOX_CASE();
    static const Dr d[1] = {{100, 30, 99}};
    uint32_t seed = seed_for(d, 1);
    ASSERT_NE(N(0), N(seed));
    static const struct {
        uint8_t crew_max;
        int16_t alive;
        bool full;
    } rows[4] = {{100, 115, false}, {100, 116, true}, {10, 15, false}, {10, 16, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("tr7"));
        g_world.game.ship.crew_max = rows[i].crew_max;
        g_party.crew_alive = rows[i].alive;
        g_rand.seed = seed;
        at_key(1, SC_ENTER);
        at_key(2, SC_ENTER);
        recruit(3);
        if (rows[i].full) {
            static const char *const want[2] = {BOX_FULL, BOX_NONE};
            EXPECT_TRUE(LOG_IS(want));
        } else {
            static const char *const want[1] = {BOX_NONE};
            EXPECT_TRUE(LOG_IS(want));
        }
        BorlandRand r = {seed};
        skip(&r, rows[i].full ? 0 : 1);
        TAVERN_END(r.seed);
    }
}

// The offer's text for n sailors.
static void offer_text(int n, char *out, size_t size)
{
    snprintf(out, size, "%d SAILORS OFFER TO JOIN YOUR CREW.", n);
}

// TR-8 (F-7): the sailors' d100 29 with dice 3 and 5: "8 SAILORS OFFER ...", refused; 30: "NO
// OFFERS"; sailors 130 at prestige 19 (chance 150): 8, 131 (151): 16; the dice's bonus 9 after
// (rolled at 0); three draws.
UTEST(tavern, TR_8_dice)
{
    SANDBOX_CASE();
    static const struct {
        int16_t d;
        uint8_t sailors;
        int8_t prestige;
        int n; // 0: no offer
    } rows[4] = {{29, 30, 10, 8}, {30, 30, 10, 0}, {50, 130, 19, 8}, {50, 131, 19, 16}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        Dr d[3] = {{100, rows[i].d, rows[i].d}, {6, 2, 2}, {6, 4, 4}};
        uint32_t seed = seed_for(d, 3);
        ASSERT_NE(N(0), N(seed));
        ASSERT_TRUE(tavern_begin("tr8"));
        g_sf3.port_ledger.sailors = rows[i].sailors;
        g_party.crew[0].prestige = rows[i].prestige;
        g_rand.seed = seed;
        at_call(1, see_buf);
        at_key(2, SC_ESC);
        recruit(3);
        BorlandRand r = {seed};
        if (rows[i].n != 0) {
            char text[64];
            offer_text(rows[i].n, text, sizeof text);
            ASSERT_EQ(N(1), N(seen_n));
            EXPECT_STREQ(text, seen[0]);
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_EQ(N(rows[i].sailors - 10), N(g_sf3.port_ledger.sailors));
            skip(&r, 3);
        } else {
            static const char *const want[1] = {BOX_NONE};
            EXPECT_TRUE(LOG_IS(want));
            skip(&r, 1);
        }
        EXPECT_EQ(N(9), N(g_sf3.port_ledger.sailor_dice.bonus));
        TAVERN_END(r.seed);
    }
}

// The seed of an offer of n = 8 sailors (d100 0-9, dice 3 and 5).
static uint32_t eight_seed(void)
{
    static const Dr d[3] = {{100, 0, 9}, {6, 2, 2}, {6, 4, 4}};
    return seed_for(d, 3);
}

// TR-9 (F-7): n 8: crew_alive 109 (117) offered, 110 (118) "NO OFFERS"; crew_max 20 (limit 30): 22
// (30) offered, 23 (31) "NO OFFERS".
UTEST(tavern, TR_9_room_on_board)
{
    SANDBOX_CASE();
    uint32_t seed = eight_seed();
    ASSERT_NE(N(0), N(seed));
    static const struct {
        uint8_t crew_max;
        int16_t alive;
        bool offered;
    } rows[4] = {{100, 109, true}, {100, 110, false}, {20, 22, true}, {20, 23, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("tr9"));
        g_world.game.ship.crew_max = rows[i].crew_max;
        g_party.crew_alive = rows[i].alive;
        g_rand.seed = seed;
        at_call(1, see_buf);
        at_key(2, SC_ESC);
        recruit(3);
        if (rows[i].offered) {
            EXPECT_EQ(N(0), N(log_n));
            ASSERT_EQ(N(1), N(seen_n));
            EXPECT_STREQ("8 SAILORS OFFER TO JOIN YOUR CREW.", seen[0]);
        } else {
            static const char *const want[1] = {BOX_NONE};
            EXPECT_TRUE(LOG_IS(want));
        }
        BorlandRand r = {seed};
        skip(&r, 3);
        TAVERN_END(r.seed);
    }
}

// TR-10 (F-7): the offer refused (ESC at the confirm); sailors 30, 10 and 11 (d100 5): 20, 10, 1;
// nothing more.
UTEST(tavern, TR_10_refused)
{
    SANDBOX_CASE();
    static const Dr d[3] = {{100, 5, 5}, {6, 2, 2}, {6, 4, 4}};
    uint32_t seed = seed_for(d, 3);
    ASSERT_NE(N(0), N(seed));
    static const uint8_t sailors[3][2] = {{30, 20}, {10, 10}, {11, 1}};
    for (size_t i = 0; i < COUNT(sailors); i++) {
        ASSERT_TRUE(tavern_begin("tr10"));
        g_sf3.port_ledger.sailors = sailors[i][0];
        g_rand.seed = seed;
        at_call(1, see_buf);
        at_key(2, SC_ESC);
        recruit(3);
        EXPECT_EQ(N(0), N(log_n));
        ASSERT_EQ(N(1), N(seen_n));
        EXPECT_STREQ("8 SAILORS OFFER TO JOIN YOUR CREW.", seen[0]);
        EXPECT_EQ(N(sailors[i][1]), N(g_sf3.port_ledger.sailors));
        EXPECT_EQ(N(4), N(g_party.sailor_count));
        BorlandRand r = {seed};
        skip(&r, 3);
        TAVERN_END(r.seed);
    }
}

// A hire's run: the confirm's yes at step 1, the HOW MANY prompt seen at step 2, then text typed
// (NULL: the untouched box's ESC at step 3); the full ship's sailors after.
static void hire_keys(const char *text)
{
    at_key(1, SC_ENTER);
    at_call(2, see_buf);
    if (text != NULL) {
        (void)typed(3, text);
    } else {
        at_key(3, SC_ESC);
    }
}

// The hire's outcome: k hired (0: nobody) over survivors kept with the sailors' ledger 0, the
// stream the offer's three draws and the joined sailors'.
static bool hired_is(int16_t survivors, int16_t k, uint32_t seed, uint32_t *end)
{
    BorlandRand r = {seed};
    skip(&r, 3);
    bool ok = true;
    if (k > 0) {
        ref_sailors(&r, survivors, k, 8, NULL);
        ok = g_party.sailor_count == survivors + k && g_sf3.port_ledger.sailors == 0;
    } else {
        ok = g_sf3.port_ledger.sailors == 20;
    }
    if (!ok) {
        fprintf(stderr, "sailor_count %d sailors %d; want %d hired\n", g_party.sailor_count,
                g_sf3.port_ledger.sailors, k);
    }
    *end = r.seed;
    return ok;
}

// TR-11 (GD:PD-68, GD:AC-32; D-6): n 8, gold 1000; DEFAULT.CRW empty (room 110): "(MAX 8)", 8 hired
// and 9 nobody; CS-8's 108 (room 5): "(MAX 5)", 5 hired (110 records) and 6 nobody (the files as
// they were); 110 living (room 0): "(MAX 0)", 1 nobody; 111 (room -1): "(MAX -1)", 1 nobody.
UTEST(tavern, TR_11_room)
{
    SANDBOX_CASE();
    uint32_t seed = eight_seed();
    ASSERT_NE(N(0), N(seed));
    static int16_t hps108[108];
    for (int k = 0; k < 108; k++) {
        hps108[k] = k < 100 ? 1 : k < 105 ? -9 : -10;
    }
    static const struct {
        const char *typed, *max;
        int file; // 0 empty, 1 the 108, 2 110 living, 3 111 living
        int16_t survivors, k;
    } rows[6] = {{"8", "8", 0, 0, 8},   {"9", "8", 0, 0, 0},   {"5", "5", 1, 105, 5},
                 {"6", "5", 1, 105, 0}, {"1", "0", 2, 110, 0}, {"1", "-1", 3, 111, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("tr11"));
        switch (rows[i].file) {
        case 0:
            ASSERT_TRUE(crw_put(0, NULL, 0, 0));
            break;
        case 1:
            ASSERT_TRUE(crw_put(108, hps108, 108, 0));
            break;
        default:
            ASSERT_TRUE(crw_put((uint16_t)(108 + rows[i].file), NULL, 108 + rows[i].file, 0));
            break;
        }
        size_t before_n = 0;
        uint8_t *before = cur_load("DEFAULT.CRW", &before_n);
        ASSERT_TRUE(before != NULL);
        g_rand.seed = seed;
        hire_keys(rows[i].typed);
        recruit(3);
        char prompt[64];
        snprintf(prompt, sizeof prompt, "HOW MANY DO YOU HIRE (MAX %s)", rows[i].max);
        ASSERT_EQ(N(1), N(seen_n));
        EXPECT_STREQ(prompt, seen[0]);
        uint32_t end = 0;
        if (rows[i].k > 0) {
            EXPECT_TRUE(hired_is(rows[i].survivors, rows[i].k, seed, &end));
            size_t n = 0;
            uint8_t *got = cur_load("DEFAULT.CRW", &n);
            EXPECT_EQ(N(2 + (size_t)(rows[i].survivors + rows[i].k) * REC), N(n));
            host_free(got);
        } else {
            EXPECT_TRUE(hired_is(0, 0, seed, &end));
            EXPECT_EQ(N(4), N(g_party.sailor_count));
            EXPECT_TRUE(file_is("DEFAULT.CRW", before, before_n));
        }
        host_free(before);
        EXPECT_EQ(N(0), N(log_n));
        TAVERN_END(end);
    }
}

// TR-12 (F-7, D-6): room 110 (DEFAULT.CRW empty), n 8: gold 19 (g4 4) "(MAX 4)", 4 hired, 5
// nobody; -7 (g4 -1) "(MAX -1)"; -8 (g4 -2) "(MAX -2)" with the untouched box's ESC: nobody;
// 200000: "(MAX 8)". The gold is never paid.
UTEST(tavern, TR_12_gold)
{
    SANDBOX_CASE();
    uint32_t seed = eight_seed();
    ASSERT_NE(N(0), N(seed));
    static const struct {
        const char *typed, *max;
        int32_t gold;
        int16_t k;
    } rows[5] = {{"4", "4", 19, 4},
                 {"5", "4", 19, 0},
                 {"1", "-1", -7, 0},
                 {NULL, "-2", -8, 0},
                 {"8", "8", 200000, 8}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("tr12"));
        ASSERT_TRUE(crw_put(0, NULL, 0, 0));
        g_party.crew[0].gold = rows[i].gold;
        g_rand.seed = seed;
        hire_keys(rows[i].typed);
        recruit(3);
        char prompt[64];
        snprintf(prompt, sizeof prompt, "HOW MANY DO YOU HIRE (MAX %s)", rows[i].max);
        ASSERT_EQ(N(1), N(seen_n));
        EXPECT_STREQ(prompt, seen[0]);
        uint32_t end = 0;
        EXPECT_TRUE(hired_is(0, rows[i].k, seed, &end));
        EXPECT_EQ(N(rows[i].gold), N(g_party.crew[0].gold));
        TAVERN_END(end);
    }
}

// TR-13 (F-7): typed "0", "-1" and "65541": nobody, nobody, 5 hired (atol's low word).
// [DR-1.0.1 #281] Cycle 2: typed "1": 1 hired, the k 0/1 boundary of the hire's k > 0 test.
UTEST(tavern, TR_13_typed)
{
    SANDBOX_CASE();
    uint32_t seed = eight_seed();
    ASSERT_NE(N(0), N(seed));
    static const struct {
        const char *typed;
        int16_t k;
    } rows[4] = {{"0", 0}, {"-1", 0}, {"65541", 5}, {"1", 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("tr13"));
        g_rand.seed = seed;
        hire_keys(rows[i].typed);
        recruit(3);
        uint32_t end = 0;
        EXPECT_TRUE(hired_is(3, rows[i].k, seed, &end));
        TAVERN_END(end);
    }
}

// TR-14 (GD:RL-5, TA:§4.1, AD-5; D-6): the untouched HOW MANY box's ESC: tavern_recruit(3) hires
// the prefilled 8; (0) nobody (CANCEL); tavern_action(3, 6) 8. After an accepted officer (slot 4,
// the sailors' chance 130: certain) tavern_recruit(0)'s ESC is the original's 16: n hired, n the
// reference's dice after the recruit's char_roll.
UTEST(tavern, TR_14_esc)
{
    SANDBOX_CASE();
    uint32_t seed = eight_seed();
    ASSERT_NE(N(0), N(seed));
    static const struct {
        bool action;
        int16_t esc, k;
    } rows[3] = {{false, 3, 8}, {false, 0, 0}, {true, 6, 8}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("tr14"));
        g_rand.seed = seed;
        hire_keys(NULL);
        safety_keys();
        if (rows[i].action) {
            tavern_action(3, rows[i].esc);
        } else {
            tavern_recruit(rows[i].esc);
        }
        uint32_t end = 0;
        EXPECT_TRUE(hired_is(3, rows[i].k, seed, &end));
        TAVERN_END(end);
    }
    static const Dr d[1] = {{100, 0, 9}};
    uint32_t officer = seed_for(d, 1);
    ASSERT_NE(N(0), N(officer));
    ASSERT_TRUE(tavern_begin("tr14b"));
    g_party.crew[4].hp = -10;
    g_sf3.port_ledger.sailors = 130;
    static PARTY before;
    memcpy(&before, &g_party, sizeof before);
    g_rand.seed = officer;
    at_key(1, SC_ENTER); // the officer's yes
    at_key(2, SC_ENTER); // the sailors' yes
    at_key(3, SC_ESC);   // the untouched HOW MANY
    recruit(0);
    BorlandRand r = {officer};
    skip(&r, 1);
    (void)ref_recruit(&r, &before, 4);
    skip(&r, 1);
    DICE dice = {6, 2, 0};
    int16_t n = dice_roll(&r, &dice);
    ASSERT_GT(N(n), N(1));
    EXPECT_EQ(N(3 + n), N(g_party.sailor_count));
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.sailors));
    EXPECT_EQ(N(5), N(g_party.crew[4].id));
    ref_sailors(&r, 3, n, 8, NULL);
    TAVERN_END(r.seed);
}

static void tr15_fill(void)
{
    if (!crw_put(110, NULL, 110, 0)) {
        exit(98);
    }
}

// TR-15 (GD:PD-68; D-6): the room is read after the confirm: DEFAULT.CRW empty, 110 living written
// at step 1 (while the confirm is open): "(MAX 0)", typed 1: nobody.
UTEST(tavern, TR_15_room_after_confirm)
{
    SANDBOX_CASE();
    uint32_t seed = eight_seed();
    ASSERT_NE(N(0), N(seed));
    ASSERT_TRUE(tavern_begin("tr15"));
    ASSERT_TRUE(crw_put(0, NULL, 0, 0));
    g_rand.seed = seed;
    at_call(1, tr15_fill);
    at_key(2, SC_ENTER);
    at_call(3, see_buf);
    (void)typed(4, "1");
    recruit(3);
    ASSERT_EQ(N(1), N(seen_n));
    EXPECT_STREQ("HOW MANY DO YOU HIRE (MAX 0)", seen[0]);
    uint32_t end = 0;
    EXPECT_TRUE(hired_is(0, 0, seed, &end));
    TAVERN_END(end);
}

// TR-16 (F-7, F-8; GD §13: free hiring): 5 of 8 hired, EASY with the helmsman's level 14 (speed 7)
// and NORMAL: sailors 0, DEFAULT.CRW the 3 kept and ref_sailors(5)'s, the gold kept, EASY speed 8
// and maneuver 0, NORMAL the reference's after the split; reverse_speed_max 2; the stream the
// offer's draws then the 5's.
static World tr16_world;
static PARTY tr16_party;

UTEST(tavern, TR_16_hire)
{
    SANDBOX_CASE();
    uint32_t seed = eight_seed();
    ASSERT_NE(N(0), N(seed));
    for (int16_t diff = 0; diff < 2; diff++) {
        ASSERT_TRUE(tavern_begin("tr16"));
        g_prefs.difficulty = diff;
        g_party.position_level[2] = 14;
        g_world.game.ship.speed = 99;
        g_world.game.ship.maneuver = 99;
        g_rand.seed = seed;
        hire_keys("5");
        recruit(3);
        uint32_t end = 0;
        EXPECT_TRUE(hired_is(3, 5, seed, &end));
        EXPECT_EQ(N(1000), N(g_party.crew[0].gold));
        BorlandRand r = {seed};
        skip(&r, 3);
        static uint8_t fresh[5 * REC];
        ref_sailors(&r, 3, 5, 8, fresh);
        Bytes crw = {NULL, 0, 0};
        put_word(&crw, 8);
        put_survivor(&crw, 0);
        put_survivor(&crw, 2);
        put_survivor(&crw, 3);
        put(&crw, fresh, sizeof fresh);
        EXPECT_TRUE(file_is("DEFAULT.CRW", crw.b, crw.n));
        free(crw.b);
        memcpy(&tr16_world, &g_world, sizeof tr16_world);
        memcpy(&tr16_party, &g_party, sizeof tr16_party);
        SHIP *ref = &tr16_world.game.ship;
        BorlandRand rr = r;
        ship_speed_update(&tr16_party, ref, 0, &rr);
        ship_crew_update(&tr16_world, &tr16_party, ref, 0);
        EXPECT_EQ(N(diff == 0 ? 8 : 7), N(g_world.game.ship.speed));
        EXPECT_EQ(N(diff == 0 ? 0 : ref->maneuver), N(g_world.game.ship.maneuver));
        EXPECT_EQ(N(2), N(g_world.dgroup.reverse_speed_max));
        EXPECT_EQ(N(8), N(g_party.crew_alive));
        TAVERN_END(end);
    }
}

// TR-17 (F-8): an officer accepted and 2 sailors hired in one call: both, one ship update (the
// speed 7 made 8 at EASY once; no "NO OFFERS").
UTEST(tavern, TR_17_both)
{
    SANDBOX_CASE();
    static const Dr d[1] = {{100, 0, 9}};
    uint32_t seed = seed_for(d, 1);
    ASSERT_NE(N(0), N(seed));
    ASSERT_TRUE(tavern_begin("tr17"));
    g_party.crew[4].hp = -10;
    g_sf3.port_ledger.sailors = 130;
    g_prefs.difficulty = 0;
    g_party.position_level[2] = 14;
    static PARTY before;
    memcpy(&before, &g_party, sizeof before);
    g_rand.seed = seed;
    at_key(1, SC_ENTER);
    at_key(2, SC_ENTER);
    (void)typed(3, "2");
    recruit(3);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(5), N(g_party.crew[4].id));
    EXPECT_EQ(N(5), N(g_party.sailor_count));
    EXPECT_EQ(N(8), N(g_world.game.ship.speed));
    EXPECT_EQ(N(0), N(g_world.game.ship.maneuver));
    BorlandRand r = {seed};
    skip(&r, 1);
    (void)ref_recruit(&r, &before, 4);
    skip(&r, 3);
    ref_sailors(&r, 3, 2, 8, NULL);
    TAVERN_END(r.seed);
}

// ============================================================ TA: tavern_action

// A rumour page's reference: base under gui_message_paged(text) with see_pic at steps 1 and 3 and
// Enter at 2 and 4, into pics[]; the target back to base after.
static uint8_t base_pic[W * H];
static void paged_ref(const char *text)
{
    memcpy(tgt->bits, base_pic, sizeof base_pic);
    acts_n = 0;
    opened = false;
    pics_n = 0;
    at_call(1, see_pic);
    at_key(2, SC_ENTER);
    at_call(3, see_pic);
    at_key(4, SC_ENTER);
    safety_keys();
    gui_message_paged(text, 0x20, 0, 0);
    memcpy(tgt->bits, base_pic, sizeof base_pic);
}

// TA-1 (F-9): number 3, rumors 30: a d100 of 29 gives a rumour (a random index i), the true file
// with a d100 of 69, the false with 70: the page's picture the reference's of TEXT1's / TEXT2's
// record i (the tavern's files their byte copies); a d100 of 30: "YOU HEAR NOTHING OF INTEREST.".
// The rumours spent: 30, 21 and 20 to 10, 1 and 0.
// [DR-1.0.1 #281] Cycle 2: a rumour's file is the building's: g_sprintf_buf "r3t.rum" (69) or
// "r3f.rum" (70) after the call, so tavern_action passes its number through (the R<n>?.RUM are
// byte copies, which the page alone cannot tell apart).
UTEST(tavern, TA_1_rumour)
{
    SANDBOX_CASE();
    static const struct {
        int16_t d, truth;
        uint8_t rumors, after;
    } rows[5] = {
        {29, 69, 30, 10}, {29, 70, 30, 10}, {30, 0, 30, 10}, {29, 69, 21, 1}, {20, 0, 20, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        bool rumour = rows[i].d < rows[i].rumors;
        Dr d[4] = {{100, rows[i].d, rows[i].d},
                   {100, 10, 99},
                   {70, 0, 69},
                   {100, rows[i].truth, rows[i].truth}};
        uint32_t seed = seed_for(d, rumour ? 4 : 1);
        ASSERT_NE(N(0), N(seed));
        ASSERT_TRUE(tavern_begin("ta1"));
        g_sf3.port_ledger.rumors = rows[i].rumors;
        memcpy(base_pic, tgt->bits, sizeof base_pic);
        g_rand.seed = seed;
        at_call(1, see_pic);
        at_key(2, SC_ENTER);
        at_key(3, SC_ENTER);
        safety_keys();
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "%s", "none");
        tavern_action(1, 3);
        BorlandRand r = {seed};
        if (rumour) {
            EXPECT_STREQ(rows[i].truth < 70 ? "r3t.rum" : "r3f.rum", g_sprintf_buf);
            EXPECT_EQ(N(0), N(log_n));
            ASSERT_EQ(N(1), N(pics_n));
            static uint8_t got[W * H];
            memcpy(got, pics[0], sizeof got);
            skip(&r, 2);
            int16_t index = (int16_t)((int32_t)brand_rand(&r) * 70 / 0x8000 + 10);
            skip(&r, 1);
            static char text[258];
            rumor_read(rows[i].truth < 70 ? 1 : 0, index, text);
            ASSERT_GT(N(strlen(text)), N(0));
            paged_ref(text);
            ASSERT_GE(N(pics_n), N(1));
            EXPECT_EQ(0, memcmp(got, pics[0], sizeof got));
            EXPECT_NE(0, memcmp(got, base_pic, sizeof got));
        } else {
            static const char *const want[1] = {BOX_NOTHING};
            EXPECT_TRUE(LOG_IS(want));
            skip(&r, 1);
        }
        EXPECT_EQ(N(rows[i].after), N(g_sf3.port_ledger.rumors));
        TAVERN_END(r.seed);
    }
}

// [DR-1.0.1 #288] TA-7 (F-9, F-10 (d); AD-10): number 3, rumors 30, rumor_next 100: a d100 of 29
// gives a rumour, the sequential draw (below 10) index 100, past R3T's 80 records, the true file
// (69): nothing read, so the page is the reference's of the zeroed buffer decoded (the audit's
// CONST-936f6a7e fills it with 01h first).
UTEST(tavern, TA_7_past_records)
{
    SANDBOX_CASE();
    Dr d[3] = {{100, 29, 29}, {100, 0, 9}, {100, 69, 69}};
    uint32_t seed = seed_for(d, 3);
    ASSERT_NE(N(0), N(seed));
    ASSERT_TRUE(tavern_begin("ta7"));
    g_sf3.port_ledger.rumors = 30;
    g_world.game.rumor_next = 100;
    memcpy(base_pic, tgt->bits, sizeof base_pic);
    g_rand.seed = seed;
    at_call(1, see_pic);
    at_key(2, SC_ENTER);
    at_key(3, SC_ENTER);
    safety_keys();
    tavern_action(1, 3);
    EXPECT_EQ(N(0), N(log_n));
    ASSERT_EQ(N(1), N(pics_n));
    static uint8_t got[W * H];
    memcpy(got, pics[0], sizeof got);
    static char text[258];
    memset(text, 0, sizeof text);
    (void)xor_decode_record(text);
    text[256] = '\0';
    (void)str_trim_right(text);
    ASSERT_GT(N(strlen(text)), N(0));
    paged_ref(text);
    ASSERT_GE(N(pics_n), N(1));
    EXPECT_EQ(0, memcmp(got, pics[0], sizeof got));
    EXPECT_EQ(N(101), N(g_world.game.rumor_next));
    BorlandRand r = {seed};
    skip(&r, 3);
    TAVERN_END(r.seed);
}

// TA-2 (F-9, F-12): the shipped R1T record 50 (157 characters): two pages, each the reference's
// picture, Enter (MORE) and Enter (OK).
UTEST(tavern, TA_2_two_pages)
{
    SANDBOX_CASE();
    static const Dr d[4] = {{100, 0, 29}, {100, 10, 99}, {70, 40, 40}, {100, 0, 69}};
    uint32_t seed = seed_for(d, 4);
    ASSERT_NE(N(0), N(seed));
    ASSERT_TRUE(tavern_begin("ta2"));
    g_sf3.port_ledger.rumors = 30;
    memcpy(base_pic, tgt->bits, sizeof base_pic);
    g_rand.seed = seed;
    at_call(1, see_pic);
    at_key(2, SC_ENTER);
    at_call(3, see_pic);
    at_key(4, SC_ENTER);
    safety_keys();
    tavern_action(1, 1);
    ASSERT_EQ(N(2), N(pics_n));
    static uint8_t got[2][W * H];
    memcpy(got, pics, sizeof got);
    static char text[258];
    tavern_rumor_read(1, 50, text, 1);
    EXPECT_EQ(N(157), N(strlen(text)));
    paged_ref(text);
    ASSERT_EQ(N(2), N(pics_n));
    EXPECT_EQ(0, memcmp(got[0], pics[0], sizeof got[0]));
    EXPECT_EQ(0, memcmp(got[1], pics[1], sizeof got[1]));
    EXPECT_NE(0, memcmp(got[0], got[1], sizeof got[0]));
    BorlandRand r = {seed};
    skip(&r, 4);
    TAVERN_END(r.seed);
}

// TA-3 (F-9): action 2: mission_offer's stub; no draw. [DR-1.0.1 #283] Past the stub (CP_283 §4
// TA-3): with no mission and the ledger's jobs 0, "NO JOBS AVAILABLE." (Enter at step 1); with an
// active mission the cancel box's ESC (step 1) leaves at once: no box, the mission kept, jobs 0.
// No draw.
UTEST(tavern, TA_3_work)
{
    SANDBOX_CASE();
    ASSERT_TRUE(tavern_begin("ta3"));
    g_sf3.port_ledger.jobs = 0; // [DR-1.0.1 #283]
    at_key(1, SC_ENTER);
    safety_keys();
    tavern_action(2, 4);
    static const char *const want[1] = {"box: NO JOBS AVAILABLE."};
    EXPECT_TRUE(LOG_IS(want));
    TAVERN_END(SEED);
    // [DR-1.0.1 #283] An active mission: the cancel box's ESC.
    ASSERT_TRUE(tavern_begin("ta3"));
    g_world.game.mission.active = 1;
    g_world.game.mission.reward = 777;
    g_sf3.port_ledger.jobs = 0;
    at_key(1, SC_ESC);
    safety_keys();
    tavern_action(2, 4);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(1), N(g_world.game.mission.active));
    EXPECT_EQ(N(777), N(g_world.game.mission.reward));
    EXPECT_EQ(N(0), N(g_sf3.port_ledger.jobs));
    TAVERN_END(SEED);
}

// TA-4 (F-9): BUY A DRINK refused (ESC): nothing; yes with gold 0: "YOU ARE FLAT BROKE.", 0; 1:
// "YOU BUY A NICE ALE.", 0; -1: -2; 10000h: FFFFh; no draw.
UTEST(tavern, TA_4_ale)
{
    SANDBOX_CASE();
    static const struct {
        uint8_t key;
        int32_t gold, after;
        const char *box;
    } rows[5] = {{SC_ESC, 50, 50, NULL},
                 {SC_ENTER, 0, 0, "box: YOU ARE FLAT BROKE."},
                 {SC_ENTER, 1, 0, "box: YOU BUY A NICE ALE."},
                 {SC_ENTER, -1, -2, "box: YOU BUY A NICE ALE."},
                 {SC_ENTER, 0x10000, 0xFFFF, "box: YOU BUY A NICE ALE."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(tavern_begin("ta4"));
        g_party.crew[0].gold = rows[i].gold;
        at_key(1, rows[i].key);
        at_key(2, SC_ENTER);
        safety_keys();
        tavern_action(4, 1);
        if (rows[i].box != NULL) {
            const char *want[1] = {rows[i].box};
            EXPECT_TRUE(log_is(want, 1));
        } else {
            EXPECT_EQ(N(0), N(log_n));
        }
        EXPECT_EQ(N(rows[i].after), N(g_party.crew[0].gold));
        TAVERN_END(SEED);
    }
}

// TA-5 (F-9): BUY A ROUND at the draw's ends ("(20GP)" for r 0, "(49GP)" for 29 of 30); refused:
// one draw; at 20: gold 19 "YOU CANNOT AFFORD TO BUY A ROUND.", -30 likewise; gold 20 paid (0),
// rumors and sailors 99 to 109 (100 kept), "YOU BUY A ROUND OF DRINKS."; the rumour's d100 19: a
// page and the rumours spent (109 to 89), 20: none, the rumours kept.
// [DR-1.0.1 #281] Cycle 2: the page's file is the building's: g_sprintf_buf "r2t.rum" or
// "r2f.rum" by the fifth draw's d100 (below 70 true).
UTEST(tavern, TA_5_round)
{
    SANDBOX_CASE();
    static const struct {
        int32_t span; // the price's draw: 0 or 29
        uint8_t key;
        int32_t gold, after;
        uint8_t ledger, ledger_after;
        int16_t rumour; // -1: no fourth draw
        const char *box;
    } rows[7] = {{0, SC_ESC, 20, 20, 50, 50, -1, NULL},
                 {29, SC_ESC, 20, 20, 50, 50, -1, NULL},
                 {0, SC_ENTER, 19, 19, 50, 50, -1, "box: YOU CANNOT AFFORD TO BUY A ROUND."},
                 {0, SC_ENTER, -30, -30, 50, 50, -1, "box: YOU CANNOT AFFORD TO BUY A ROUND."},
                 {0, SC_ENTER, 20, 0, 99, 109, 20, "box: YOU BUY A ROUND OF DRINKS."},
                 {0, SC_ENTER, 20, 0, 100, 100, 20, "box: YOU BUY A ROUND OF DRINKS."},
                 {0, SC_ENTER, 20, 0, 99, 89, 19, "box: YOU BUY A ROUND OF DRINKS."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        bool paid = rows[i].after != rows[i].gold;
        bool page = paid && rows[i].rumour < 20;
        Dr d[5] = {{30, rows[i].span, rows[i].span},
                   {100, rows[i].rumour, rows[i].rumour},
                   {100, 10, 99},
                   {70, 0, 69},
                   {100, 0, 99}};
        uint32_t seed = seed_for(d, page ? 5 : paid ? 2 : 1);
        ASSERT_NE(N(0), N(seed));
        ASSERT_TRUE(tavern_begin("ta5"));
        g_party.crew[0].gold = rows[i].gold;
        g_sf3.port_ledger.rumors = rows[i].ledger;
        g_sf3.port_ledger.sailors = rows[i].ledger;
        memcpy(base_pic, tgt->bits, sizeof base_pic);
        g_rand.seed = seed;
        at_call(1, see_buf);
        at_key(2, rows[i].key);
        at_key(3, SC_ENTER);
        at_call(4, see_pic);
        at_key(5, SC_ENTER);
        safety_keys();
        tavern_action(5, 2);
        char prompt[32];
        snprintf(prompt, sizeof prompt, "BUY A ROUND? (%dGP)", 20 + (int)rows[i].span);
        ASSERT_EQ(N(1), N(seen_n));
        EXPECT_STREQ(prompt, seen[0]);
        if (rows[i].box != NULL) {
            const char *want[1] = {rows[i].box};
            EXPECT_TRUE(log_is(want, 1));
        } else {
            EXPECT_EQ(N(0), N(log_n));
        }
        EXPECT_EQ(N(rows[i].after), N(g_party.crew[0].gold));
        EXPECT_EQ(N(rows[i].ledger_after), N(g_sf3.port_ledger.rumors));
        uint8_t sailors = rows[i].ledger;
        if (paid && sailors < 100) {
            sailors = (uint8_t)(sailors + 10);
        }
        EXPECT_EQ(N(sailors), N(g_sf3.port_ledger.sailors));
        EXPECT_EQ(N(page ? 1 : 0), N(pics_n));
        BorlandRand r = {seed};
        if (page) {
            EXPECT_NE(0, memcmp(pics[0], base_pic, sizeof base_pic));
            skip(&r, 4);
            int32_t truth = (int32_t)brand_rand(&r) * 100 / 0x8000;
            EXPECT_STREQ(truth < 70 ? "r2t.rum" : "r2f.rum", g_sprintf_buf);
        } else {
            skip(&r, paid ? 2 : 1);
        }
        TAVERN_END(r.seed);
    }
}

// TA-6 (F-9): actions 0, 6 and -1: nothing, no draw.
UTEST(tavern, TA_6_other)
{
    SANDBOX_CASE();
    static const int16_t actions[3] = {0, 6, -1};
    for (size_t i = 0; i < COUNT(actions); i++) {
        ASSERT_TRUE(tavern_begin("ta6"));
        int32_t gold = g_party.crew[0].gold;
        tavern_action(actions[i], 1);
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_FALSE(opened);
        EXPECT_EQ(N(gold), N(g_party.crew[0].gold));
        TAVERN_END(SEED);
    }
}

#else

// ----------------------------------------------- suite tavern_exit: one process for each case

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

// The sandbox start, or the skip's message and exit 0 without SJPORT_GAME_DIR.
static void sandbox_or_skip(const char *leaf)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!tavern_begin(leaf)) {
        exit(98);
    }
    shutdown_init();
}

// X-1 (F-3, D-8): crew_sailors_change without DEFAULT.CRW: error_exit(5Fh).
UTEST(tavern_exit, X_1_no_crw)
{
    (void)utest_result;
    sandbox_or_skip("x1");
    if (files_unlink("default.crw") != 0) {
        exit(98);
    }
    mark("X-1");
    crew_sailors_change(&g_world, &g_party, 1, &g_rand);
    fatal_returned();
}

// X-2 (F-6, D-8): an accepted officer (slot 4, d100 0 at the first draw found) without DEFAULT.PIM:
// error_exit(18Eh).
UTEST(tavern_exit, X_2_no_pim)
{
    (void)utest_result;
    sandbox_or_skip("x2");
    if (files_unlink("default.pim") != 0) {
        exit(98);
    }
    uint32_t seed = 0;
    for (uint32_t s = 1; s < 0x100000u && seed == 0; s++) {
        BorlandRand r = {s};
        if ((int32_t)brand_rand(&r) * 100 / 0x8000 < 10) {
            seed = s;
        }
    }
    g_party.crew[4].hp = -10;
    g_rand.seed = seed;
    at_key(1, SC_ENTER);
    mark("X-2");
    tavern_recruit(3);
    fatal_returned();
}

// X-3 (F-10 (a), D-8): a folder named CREW.PIM: crew_sailors_change(0)'s "w" open fails:
// FATAL_PORT "crew_sailors_change".
UTEST(tavern_exit, X_3_pim_folder)
{
    (void)utest_result;
    sandbox_or_skip("x3");
    char path[1100];
    snprintf(path, sizeof path, "%s/CREW.PIM", cur_dir);
    if (!host_remove_tree(path) || !host_make_dirs(path)) {
        exit(98);
    }
    mark("X-3");
    crew_sailors_change(&g_world, &g_party, 0, &g_rand);
    fatal_returned();
}

// X-4 (D-5, R-4): the "crew keep" block refused (the call's first allocation): FATAL_PORT
// "crew_sailors_change".
UTEST(tavern_exit, X_4_keep_refused)
{
    (void)utest_result;
    sandbox_or_skip("x4");
    mem_test_fail_alloc(1);
    mark("X-4");
    crew_sailors_change(&g_world, &g_party, 0, &g_rand);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_tavern: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
