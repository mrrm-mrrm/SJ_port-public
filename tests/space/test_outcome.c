// [DR-1.0.1 #346] space.outcome (TA-1.0.1.11 §4.7, §8, AD-7, AD-12, AD-13; GD-1.0.1 RL-1, RL-4,
// RL-8, PD-1, PD-81, §13; coding plan CP_346 §4): game/space's OVL08 four, outcome_cargo_taken,
// outcome_enemy_surrender_cargo, outcome_enemy_surrender_gold and outcome_player_surrender, on
// fixed streams (SJ_decomp src/sf3/OVL08.c; SF3's disassembly linear 56950-56B60; CP_346 F-1 to
// F-10's readings written in as literals).
//
// The harness (space.loot's, trimmed): the modules at their program image in virtual time on a
// fixed clock; the identity font (height 6, advance 4) for every font; GUI colours 11h/22h/33h; a
// 320 x 200 target with update records and an erase buffer, filled with a pattern; the time
// observer presses Enter at every step, which answers each box and each page's MORE and OK
// (GD:PD-41), and while a row asks for it, snapshots the target before a press when it differs from
// the last snapshot (a page's picture). The subscriber logs "box: <text>" and "log: <text>".
// Fixture O: crew[0..3]'s gold 10h, 10000h, 7, 20009h and crew[4..9]'s distinct; enemy_gold
// 1FFF0h; DEFAULT.CRG two records (prices 5 and 9, amounts 70 and 50), OP.CRG one (price 3, amount
// 20); our ship's tonnage 30 and helm 9. A page's reference is gui_message_paged(literal, 20h, 0,
// 0) on the same base picture under the same keys.
//
// The (S) rows need the sandbox (SJPORT_GAME_DIR: game_over's fonts and pictures; skipped without
// it): its installation and video_init(3); each runs the call in a landing, where game_over's
// request to SJ is caught (test_ai.c's run_landed). main refuses to run without SDL's dummy video
// driver.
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
#include "persist/persist_test.h"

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

enum { W = 320, H = 200, SEED = 0x2468ACE1, LIGHT = 0x11, FACE = 0x22, DARK = 0x33, OFFICERS = 10 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 16, LOG_NAME = 200 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;
// [DR-1.0.1 #351] The last message box's OK button: the dispatcher's bounds, which a closed box
// leaves. A box offset by (dx, dy) has it at (144 + dx, 100 + dy).
static int box_x, box_y;

static void log_add(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->text == NULL) {
        return;
    }
    if (ev->kind == EV_MESSAGE_BOX) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line);
        box_x = g_gui_bounds_x1; // [DR-1.0.1 #351]
        box_y = g_gui_bounds_y1;
    } else if (ev->kind == EV_LOG_APPEND) {
        snprintf(line, sizeof line, "log: %s", ev->text);
        log_add(line);
    }
}

// The log as the row expects it, line for line.
static bool log_is(const char *row, const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0;
    }
    if (!ok) {
        fprintf(stderr, "%s: the log (%zu lines, want %zu):\n", row, log_n, n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %s\n", log_names[i]);
        }
    }
    return ok;
}

// ------------------------------------------------------------------------- the time observer

static DRAWBUF *tgt;

#define MS 1000000ULL
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

enum { K_ENTER = 0x1C, SNAPS = 3 };

static uint64_t next_press;
static uint8_t snaps[SNAPS][W * H];
static int snap_n, snap_max;
// PS-2: enemy_gold and the helm at the first snapshot.
static int32_t snap_gold;
static int snap_helm;

static void key_push(uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    (void)host_push_input(&make);
    (void)host_push_input(&brk);
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (now < next_press) {
        return;
    }
    if (snap_n < snap_max && g_drawbuf_current == tgt &&
        (snap_n == 0 || memcmp(snaps[snap_n - 1], tgt->bits, (size_t)W * H) != 0)) {
        if (snap_n == 0) {
            snap_gold = g_world.enemy_crew.enemy_gold;
            snap_helm = g_world.game.ship.helm;
        }
        memcpy(snaps[snap_n], tgt->bits, (size_t)W * H);
        snap_n++;
    }
    key_push(K_ENTER);
    next_press = now + STEP(1);
}

// ------------------------------------------------------------------------------ the start

static FONT *f_four;

// The identity font (gui.controls): a glyph's rows are its character's code, the space blank.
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
        for (int r = 0; r < height && i > 0; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

static void fill_spat(DRAWBUF *b)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = (uint8_t)((x * 7 + y * 13) & 0xFF);
        }
    }
    for (int i = 0; i < b->n_update; i++) {
        b->update[i].flag = 0;
    }
}

static bool engine_start(void)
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
    tick_set_pause_box(NULL);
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
    persist_test_fail_at(0, 0);
    events_subscribe(on_event, NULL);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    box_x = -1; // [DR-1.0.1 #351]
    box_y = -1;
    next_press = 0;
    snap_n = 0;
    snap_max = 0;
    return true;
}

static bool screen_ready(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    fill_spat(tgt);
    if (f_four == NULL) {
        f_four = font_make(6, 4);
    }
    g_font = f_four;
    g_font_tiny = f_four;
    g_font_normal = f_four;
    g_font_large = f_four;
    g_gui_color_light = LIGHT;
    g_gui_color_face = FACE;
    g_gui_color_dark = DARK;
    return true;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static char cur[PATH_LEN], sav[PATH_LEN];

// SCRATCH/<leaf>/current (and save) fresh as the current game.
static bool place(const char *leaf)
{
    char root[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(cur, sizeof cur, "%s/current", root);
    snprintf(sav, sizeof sav, "%s/save", root);
    if (!host_remove_tree(root) || !host_make_dirs(cur) || !host_make_dirs(sav)) {
        return false;
    }
    FilesPlaces p = {.save_folder = sav, .current_folder = cur};
    files_set_places(&p);
    return true;
}

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

// ------------------------------------------------------------------------------ the holds

// A cargo record: patterned from k, then price, amount and name.
static CARGO cargo_make(int k, int32_t price, uint16_t amount, const char *name)
{
    uint8_t b[CARGO_SIZE];
    for (size_t i = 0; i < CARGO_SIZE; i++) {
        b[i] = (uint8_t)(k * 17 + (int)i * 3 + 5);
    }
    CARGO c;
    world_cargo_read(b, &c);
    c.id = (int16_t)k;
    c.price = price;
    c.amount = amount;
    memset(c.name, 0, sizeof c.name);
    snprintf(c.name, sizeof c.name, "%s", name);
    return c;
}

// A cargo file's bytes into buf: the count word, then the records; its length.
static uint8_t want_buf[2 + 4 * CARGO_SIZE];

static size_t crg_bytes(const CARGO *recs, int n)
{
    put16(want_buf, n);
    for (int i = 0; i < n; i++) {
        world_cargo_write(&recs[i], want_buf + 2 + (size_t)i * CARGO_SIZE);
    }
    return 2 + (size_t)n * CARGO_SIZE;
}

static bool crg_put(const char *file, const CARGO *recs, int n)
{
    size_t len = crg_bytes(recs, n);
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", cur, file);
    return host_save_file(path, want_buf, len);
}

// The file in the current game byte for byte as recs.
static bool crg_is(const char *row, const char *file, const CARGO *recs, int n)
{
    size_t want = crg_bytes(recs, n);
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", cur, file);
    size_t len = 0;
    uint8_t *got = host_load_file(path, &len);
    bool ok = got != NULL && len == want && memcmp(got, want_buf, want) == 0;
    host_free(got);
    if (!ok) {
        fprintf(stderr, "%s: %s is not the expected file (%zu bytes, want %zu)\n", row, file, len,
                want);
    }
    return ok;
}

// Fixture O's records: ours A (price 5, 70) and B (price 9, 50); the enemy's C (price 3, 20).
static CARGO rec_a, rec_b, rec_c;

static const int32_t officers_gold[OFFICERS] = {0x10,   0x10000, 7,      0x20009, 0x4444,
                                                0x5555, 0x6666,  0x7777, 0x8888,  0x9999};

static bool fixture_o(void)
{
    for (int i = 0; i < OFFICERS; i++) {
        g_party.crew[i].gold = officers_gold[i];
    }
    g_world.enemy_crew.enemy_gold = 0x1FFF0;
    g_world.game.ship.tonnage = 30;
    g_world.game.ship.helm = 9;
    rec_a = cargo_make(1, 5, 70, "OURS5");
    rec_b = cargo_make(2, 9, 50, "OURS9");
    rec_c = cargo_make(3, 3, 20, "THEIRS3");
    const CARGO ours[2] = {rec_a, rec_b};
    return crg_put("DEFAULT.CRG", ours, 2) && crg_put("OP.CRG", &rec_c, 1);
}

// A row from nothing: the modules, the sandbox when asked, the screen, the places, CAPLOG.TMP gone,
// the seed, fixture O.
static bool begin(const char *leaf, bool sandbox)
{
    if (!engine_start() || !screen_ready() || !place(leaf)) {
        return false;
    }
    if (sandbox) {
        if (!content_set_installation(game_dir())) {
            return false;
        }
        video_init(3);
        drawbuf_select(tgt);
    }
    (void)files_unlink("caplog.tmp");
    g_rand.seed = SEED;
    return fixture_o();
}

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// ------------------------------------------------------------------------------ the streams

typedef struct Dr {
    int32_t lo, hi;
} Dr;

// The first seed from 1 whose first n d100s meet d; 0 when none below 2^27.
static uint32_t seed_for(const Dr *d, int n)
{
    for (uint32_t s = 1; s < 0x8000000u; s++) {
        BorlandRand r = {s};
        bool ok = true;
        for (int i = 0; ok && i < n; i++) {
            int32_t v = (int32_t)brand_rand(&r) * 100 / 0x8000;
            ok = v >= d[i].lo && v <= d[i].hi;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

static uint32_t after(uint32_t seed, int n)
{
    BorlandRand r = {seed};
    for (int i = 0; i < n; i++) {
        (void)brand_rand(&r);
    }
    return r.seed;
}

// ------------------------------------------------------------------------------ the pages

static const char rescue_text[] =
    "YOUR HELM IS TAKEN! YOU AND YOUR CREW ALL EXPECT TO DIE IN THE LONELY BLACKNESS OF SPACE WHEN "
    "YOU ARE RESCUED BY THE ELVEN NAVY! THEY GIVE YOU A HELM.";
static const char die_text[] =
    "YOUR HELM IS TAKEN! YOU AND YOUR CREW ALL DIE IN THE LONELY BLACKNESS OF SPACE.";

// The reference pages of text on the current picture (the target back to it after).
static uint8_t base_pic[W * H];
static uint8_t ref_pics[SNAPS][W * H];
static int ref_n;

static void paged_ref(const char *text, int max)
{
    memcpy(base_pic, tgt->bits, sizeof base_pic);
    snap_n = 0;
    snap_max = max;
    gui_message_paged(text, 0x20, 0, 0);
    ref_n = snap_n;
    memcpy(ref_pics, snaps, sizeof ref_pics);
    memcpy(tgt->bits, base_pic, sizeof base_pic);
    snap_n = 0;
    snap_max = max;
}

static bool pages_match(const char *row, int want)
{
    bool ok = ref_n == want && snap_n == want;
    for (int i = 0; ok && i < want; i++) {
        ok = memcmp(ref_pics[i], snaps[i], (size_t)W * H) == 0;
    }
    if (!ok) {
        fprintf(stderr, "%s: pages %d, reference %d, want %d (or a picture differs)\n", row, snap_n,
                ref_n, want);
    }
    return ok;
}

// fn in a landing (test_ai.c's run_landed): true when it ended there with *code.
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

// game_over's request: MODULE_SJ, exit 0, no fatal.
static bool game_over_requested(void (*fn)(void))
{
    int code = -1;
    if (!run_landed(fn, &code) || code != 0) {
        fprintf(stderr, "not landed (code %d)\n", code);
        return false;
    }
    return proc_next()->module == MODULE_SJ && proc_last_fatal() == NULL;
}

// The fixture's officers 0..3 paid and 4..9 kept.
static void officers_paid(int *fails)
{
    for (int i = 0; i < OFFICERS; i++) {
        if (g_party.crew[i].gold != (i < 4 ? 0 : officers_gold[i])) {
            fprintf(stderr, "crew[%d].gold %ld\n", i, (long)g_party.crew[i].gold);
            (*fails)++;
        }
    }
}

static bool holds_untouched(const char *row)
{
    const CARGO ours[2] = {rec_a, rec_b};
    return crg_is(row, "DEFAULT.CRG", ours, 2) && crg_is(row, "OP.CRG", &rec_c, 1);
}

// O's transfer to OP: OP's record, then B, then A; DEFAULT.CRG empty (GD:PD-81).
static bool holds_to_op(const char *row)
{
    const CARGO op[3] = {rec_c, rec_b, rec_a};
    return crg_is(row, "OP.CRG", op, 3) && crg_is(row, "DEFAULT.CRG", NULL, 0);
}

// =============================================================== CT: outcome_cargo_taken

UTEST(outcome, CT_1_cargo_taken)
{
    ASSERT_TRUE(begin("ct1", false));
    int16_t n_erase = tgt->n_erase;
    outcome_cargo_taken();
    static const char *const want[2] = {"box: YOUR GOLD AND CARGO ARE TAKEN.",
                                        "log:  ENEMY FORCED US TO SURRENDER."};
    EXPECT_TRUE(log_is("CT-1", want, 2));
    // [DR-1.0.1 #351] The box centred (offset 0, 0).
    EXPECT_EQ(N(144), N(box_x));
    EXPECT_EQ(N(100), N(box_y));
    EXPECT_EQ(N(0x50010), N(g_world.enemy_crew.enemy_gold));
    int fails = 0;
    officers_paid(&fails);
    EXPECT_EQ(N(0), N(fails));
    EXPECT_TRUE(holds_to_op("CT-1"));
    EXPECT_EQ(N(9), N(g_world.game.ship.helm));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
}

UTEST(outcome, CT_2_sign_bit)
{
    ASSERT_TRUE(begin("ct2", false));
    g_world.enemy_crew.enemy_gold = 0x7FFFFFF0;
    g_party.crew[0].gold = 0x20;
    g_party.crew[1].gold = 0;
    g_party.crew[2].gold = 0;
    g_party.crew[3].gold = 0;
    outcome_cargo_taken();
    EXPECT_EQ(N(-2147483632LL), N(g_world.enemy_crew.enemy_gold)); // 80000010h
    EXPECT_EQ(N(SEED), N(g_rand.seed));
}

// ====================================================== ES: outcome_enemy_surrender_cargo

UTEST(outcome, ES_1_surrender_cargo)
{
    ASSERT_TRUE(begin("es1", false));
    int16_t n_erase = tgt->n_erase;
    outcome_enemy_surrender_cargo();
    static const char *const want[2] = {"box: YOU RECIEVE %ld GP AND CARGO.",
                                        "log:  ENEMY SURRENDERED."};
    EXPECT_TRUE(log_is("ES-1", want, 2));
    // [DR-1.0.1 #351] The box centred (offset 0, 0).
    EXPECT_EQ(N(144), N(box_x));
    EXPECT_EQ(N(100), N(box_y));
    EXPECT_EQ(N(0x20000), N(g_party.crew[0].gold));
    EXPECT_EQ(N(0), N(g_world.enemy_crew.enemy_gold));
    for (int i = 1; i < OFFICERS; i++) {
        EXPECT_EQ(N(officers_gold[i]), N(g_party.crew[i].gold));
    }
    const CARGO def[3] = {rec_a, rec_b, rec_c};
    EXPECT_TRUE(crg_is("ES-1", "DEFAULT.CRG", def, 3));
    EXPECT_TRUE(crg_is("ES-1", "OP.CRG", NULL, 0));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
}

// ======================================================= EG: outcome_enemy_surrender_gold

UTEST(outcome, EG_1_surrender_gold)
{
    ASSERT_TRUE(begin("eg1", false));
    int16_t n_erase = tgt->n_erase;
    g_world.enemy_crew.enemy_gold = 0x12345;
    outcome_enemy_surrender_gold();
    static const char *const want[2] = {"box: YOU RECIEVE 74565 GP.", "log:  ENEMY SURRENDERED."};
    EXPECT_TRUE(log_is("EG-1", want, 2));
    // [DR-1.0.1 #351] The box centred (offset 0, 0).
    EXPECT_EQ(N(144), N(box_x));
    EXPECT_EQ(N(100), N(box_y));
    EXPECT_EQ(N(0x12355), N(g_party.crew[0].gold));
    EXPECT_EQ(N(0), N(g_world.enemy_crew.enemy_gold));
    EXPECT_TRUE(holds_untouched("EG-1"));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_EQ(N(n_erase), N(tgt->n_erase));
}

UTEST(outcome, EG_2_negative)
{
    ASSERT_TRUE(begin("eg2", false));
    g_world.enemy_crew.enemy_gold = -5;
    g_party.crew[0].gold = 3;
    outcome_enemy_surrender_gold();
    static const char *const want[2] = {"box: YOU RECIEVE -5 GP.", "log:  ENEMY SURRENDERED."};
    EXPECT_TRUE(log_is("EG-2", want, 2));
    EXPECT_EQ(N(-2), N(g_party.crew[0].gold));
}

// =========================================================== PS: outcome_player_surrender

// PS-1: a first d100 of 10 and of 59: outcome_cargo_taken, 1 draw.
UTEST(outcome, PS_1_cargo_taken)
{
    static const int ds[2] = {10, 59};
    for (size_t i = 0; i < COUNT(ds); i++) {
        Dr d[1] = {{ds[i], ds[i]}};
        uint32_t seed = seed_for(d, 1);
        ASSERT_NE(N(0), N(seed));
        ASSERT_TRUE(begin("ps1", false));
        int16_t n_erase = tgt->n_erase;
        g_rand.seed = seed;
        outcome_player_surrender();
        static const char *const want[2] = {"box: YOUR GOLD AND CARGO ARE TAKEN.",
                                            "log:  ENEMY FORCED US TO SURRENDER."};
        EXPECT_TRUE(log_is("PS-1", want, 2));
        EXPECT_EQ(N(0x50010), N(g_world.enemy_crew.enemy_gold));
        int fails = 0;
        officers_paid(&fails);
        EXPECT_EQ(N(0), N(fails));
        EXPECT_TRUE(holds_to_op("PS-1"));
        EXPECT_EQ(N(9), N(g_world.game.ship.helm));
        EXPECT_EQ(N(after(seed, 1)), N(g_rand.seed));
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    }
}

// PS-2: d100s 60 and 50, then 99 and 99: rescued, the page after the gold and cargo moved.
UTEST(outcome, PS_2_rescued)
{
    static const int ds[2][2] = {{60, 50}, {99, 99}};
    for (size_t i = 0; i < COUNT(ds); i++) {
        Dr d[2] = {{ds[i][0], ds[i][0]}, {ds[i][1], ds[i][1]}};
        uint32_t seed = seed_for(d, 2);
        ASSERT_NE(N(0), N(seed));
        ASSERT_TRUE(begin("ps2", false));
        int16_t n_erase = tgt->n_erase;
        paged_ref(rescue_text, 3);
        g_rand.seed = seed;
        snap_gold = 0;
        snap_helm = 0;
        outcome_player_surrender();
        snap_max = 0;
        EXPECT_TRUE(pages_match("PS-2", 2));
        EXPECT_EQ(N(0x50010), N(snap_gold));
        EXPECT_EQ(N(9), N(snap_helm));
        EXPECT_EQ(N(3), N(g_world.game.ship.helm));
        EXPECT_EQ(N(0x50010), N(g_world.enemy_crew.enemy_gold));
        int fails = 0;
        officers_paid(&fails);
        EXPECT_EQ(N(0), N(fails));
        EXPECT_TRUE(holds_to_op("PS-2"));
        static const char *const want[2] = {"log:  ENEMY FORCED US TO SURRENDER.",
                                            "log:  STRANDED BY ENEMY AND RESCUED BY NAVY."};
        EXPECT_TRUE(log_is("PS-2", want, 2));
        EXPECT_EQ(N(after(seed, 2)), N(g_rand.seed));
        EXPECT_EQ(N(n_erase), N(tgt->n_erase));
    }
}

// PS-3: d100s 60 and 50; tonnage 59, 60 and -1 (FFFFh): the helm 3, 9, 3 (signed, F-5).
UTEST(outcome, PS_3_tonnage)
{
    static const struct {
        int16_t tonnage;
        int helm;
    } rows[3] = {{59, 3}, {60, 9}, {-1, 3}};
    Dr d[2] = {{60, 60}, {50, 50}};
    uint32_t seed = seed_for(d, 2);
    ASSERT_NE(N(0), N(seed));
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(begin("ps3", false));
        g_world.game.ship.tonnage = rows[i].tonnage;
        g_rand.seed = seed;
        outcome_player_surrender();
        EXPECT_EQ(N(rows[i].helm), N(g_world.game.ship.helm));
    }
}

// PS-4 (S): a first d100 of 9 and of 0: enslaved, then game_over's request; nothing moved.
UTEST(outcome, PS_4_enslaved)
{
    SANDBOX_CASE();
    static const int ds[2] = {9, 0};
    for (size_t i = 0; i < COUNT(ds); i++) {
        Dr d[1] = {{ds[i], ds[i]}};
        uint32_t seed = seed_for(d, 1);
        ASSERT_NE(N(0), N(seed));
        ASSERT_TRUE(begin("ps4", true));
        g_rand.seed = seed;
        EXPECT_TRUE(game_over_requested(outcome_player_surrender));
        static const char *const want[1] = {"box: YOU AND YOUR CREW ARE ENSLAVED."};
        EXPECT_TRUE(log_is("PS-4", want, 1));
        // [DR-1.0.1 #351] The box centred (offset 0, 0).
        EXPECT_EQ(N(144), N(box_x));
        EXPECT_EQ(N(100), N(box_y));
        EXPECT_EQ(N(after(seed, 1)), N(g_rand.seed));
        EXPECT_EQ(N(0x1FFF0), N(g_world.enemy_crew.enemy_gold));
        for (int k = 0; k < OFFICERS; k++) {
            EXPECT_EQ(N(officers_gold[k]), N(g_party.crew[k].gold));
        }
        EXPECT_TRUE(holds_untouched("PS-4"));
        EXPECT_EQ(N(9), N(g_world.game.ship.helm));
    }
}

// PS-5 (S): d100s 60 and 49, then 60 and 0: the die text's one page, then game_over's request.
UTEST(outcome, PS_5_die)
{
    SANDBOX_CASE();
    static const int ds[2][2] = {{60, 49}, {60, 0}};
    for (size_t i = 0; i < COUNT(ds); i++) {
        Dr d[2] = {{ds[i][0], ds[i][0]}, {ds[i][1], ds[i][1]}};
        uint32_t seed = seed_for(d, 2);
        ASSERT_NE(N(0), N(seed));
        ASSERT_TRUE(begin("ps5", true));
        paged_ref(die_text, 1);
        g_rand.seed = seed;
        EXPECT_TRUE(game_over_requested(outcome_player_surrender));
        snap_max = 0;
        EXPECT_TRUE(pages_match("PS-5", 1));
        EXPECT_TRUE(log_is("PS-5", NULL, 0));
        EXPECT_EQ(N(after(seed, 2)), N(g_rand.seed));
        EXPECT_EQ(N(0x1FFF0), N(g_world.enemy_crew.enemy_gold));
        for (int k = 0; k < OFFICERS; k++) {
            EXPECT_EQ(N(officers_gold[k]), N(g_party.crew[k].gold));
        }
        EXPECT_TRUE(holds_untouched("PS-5"));
        EXPECT_EQ(N(9), N(g_world.game.ship.helm));
    }
}

#ifdef SJPORT_TRACE

// TR-1: the followed functions' names in call order.
static char trace_names[1024];

static void trace_hook(const char *function)
{
    static const char *const followed[9] = {"outcome_cargo_taken",
                                            "outcome_enemy_surrender_cargo",
                                            "outcome_enemy_surrender_gold",
                                            "outcome_player_surrender",
                                            "gui_message_box",
                                            "gui_message_paged",
                                            "cargo_transfer",
                                            "caplog_append",
                                            "game_over"};
    for (size_t i = 0; i < COUNT(followed); i++) {
        if (strcmp(function, followed[i]) == 0) {
            size_t len = strlen(trace_names);
            snprintf(trace_names + len, sizeof trace_names - len, "%s%s", len == 0 ? "" : " ",
                     function);
            return;
        }
    }
}

static void traced(const char *leaf, void (*fn)(void), uint32_t seed)
{
    if (!begin(leaf, false)) {
        return;
    }
    if (seed != 0) {
        g_rand.seed = seed;
    }
    trace_names[0] = '\0';
    trace_set_entry_hook(trace_hook);
    fn();
    trace_set_entry_hook(NULL);
}

UTEST(outcome, TR_1_order)
{
    traced("tr1", outcome_cargo_taken, 0);
    EXPECT_STREQ("outcome_cargo_taken gui_message_box cargo_transfer caplog_append", trace_names);
    traced("tr1", outcome_enemy_surrender_cargo, 0);
    EXPECT_STREQ("outcome_enemy_surrender_cargo gui_message_box cargo_transfer caplog_append",
                 trace_names);
    traced("tr1", outcome_enemy_surrender_gold, 0);
    EXPECT_STREQ("outcome_enemy_surrender_gold gui_message_box caplog_append", trace_names);
    Dr d1[1] = {{10, 10}};
    uint32_t s1 = seed_for(d1, 1);
    ASSERT_NE(N(0), N(s1));
    traced("tr1", outcome_player_surrender, s1);
    EXPECT_STREQ("outcome_player_surrender outcome_cargo_taken gui_message_box cargo_transfer "
                 "caplog_append",
                 trace_names);
    Dr d2[2] = {{60, 60}, {50, 50}};
    uint32_t s2 = seed_for(d2, 2);
    ASSERT_NE(N(0), N(s2));
    traced("tr1", outcome_player_surrender, s2);
    EXPECT_STREQ("outcome_player_surrender cargo_transfer gui_message_paged caplog_append "
                 "caplog_append",
                 trace_names);
}

#endif

UTEST_STATE();

// A real box waits for OK: the tests need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_outcome: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
