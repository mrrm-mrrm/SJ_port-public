// [DR-1.0.1 #278] space.jobs (TA-1.0.1.9 §4.1, §4.7, §4.11, §8, AD-4, AD-10, AD-12, AD-17;
// GD-1.0.1 RL-1, RL-8, PD-76, PD-82, PD-87, AC-32, §13; coding plan CP_278 §4): game/space's cargo
// jobs, warehouse_action, the rule functions cargo_job_generate and cargo_job_load,
// cargo_job_manifest, cargo_job_draw and cargo_job_deliver (SJ_decomp src/sf3/OVL31.c and SF3's
// disassembly; docs/game/sf3-ports.md "Cargo jobs"; CP_278 F-1 to F-8's readings written in as
// literals).
//
// Every case builds SCRATCH/<case>/: a fake installation game/ART holding a synthetic CARGO.CRG of
// 60 records (record r: id and item r, amount 4000, price 1000, kind 2, name "J<r>", container
// "C<r>"; a row overrides the records it names), a save folder and a current game with a zeroed
// DEFAULT.PIM and no DEFAULT.CRG unless the row writes one; lib_init(3)'s engine (panel cases only)
// in virtual time with the identity font on a 320 x 200 target with SF3's draw buffer (10 records)
// and a pattern. The captain's gold 1000, prestige 0; the World: docking 1, dock planet 3 (no job
// planet), dock port button 0, the planets' names "P<k>"; the ship's capacity 100 tons, its
// weapons_items the World's weapons, every slot empty; g_rand at SEED. A row that needs given draws
// takes the first 16-bit state (scanned from 1 on a copy of a BorlandRand) whose scaled draws are
// its values, asserted found; every row asserts the draws made, the log ("box: <text>" and stub
// names), the blocks freed and no erase record. The rule rows run on a World, a PARTY and a stream
// of their own and assert g_world, g_party and g_rand untouched. The panel cases (MF-1, MF-2,
// WA-2b, WA-3, WA-4, WA-5b) copy the sandbox's MANIFEST.BTN, OPSF.MSH and the files sysmenu_load
// opens from SJPORT_GAME_DIR and skip without it; a manifest snapshot is compared over (B0h,
// 17h)-(13Ch, 8Dh) with a reference drawn by F-4's calls from literal texts.
//
// Built a second time with SPACE_JOBS_EXITS as test_space_jobs_exits, whose jobs_exit cases end the
// process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker "<ID>
// ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to run
// without SDL's dummy video driver, which keeps every fatal's box on stderr.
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

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum {
    W = 320,
    H = 200,
    CAT_N = 60,
    PIM_BYTES = 10 * 16 * ITEM_SIZE,
    SAVE_SF = 24000,
    SAVE_OP = 22000,
    HOLD_MOST = 0x7FFF
};
// g_rand's state in every case.
static const uint32_t SEED = 0x2468ACE1u;

// ------------------------------------------------------------------------------ the fixture

typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char art[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
} Fixture;

static Fixture fx;

static void join(char out[PATH_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_LEN, "%s/%s", dir, rel);
}

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    return host_save_file(path, data, n);
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// The catalog: record r with id and item r, quantity 1, amount 4000, price 1000, kind 2, "J<r>",
// "C<r>".
static CARGO cat[CAT_N];

static CARGO cat_rec(int r)
{
    CARGO c;
    memset(&c, 0, sizeof c);
    c.id = (int16_t)r;
    c.item = (int16_t)r;
    c.quantity = 1;
    c.amount = 4000;
    c.price = 1000;
    c.kind = 2;
    snprintf(c.name, sizeof c.name, "J%d", r);
    snprintf(c.container, sizeof c.container, "C%d", r);
    return c;
}

static void cat_default(void)
{
    for (int r = 0; r < CAT_N; r++) {
        cat[r] = cat_rec(r);
    }
}

// CARGO.CRG written from the catalog.
static bool cat_put(void)
{
    static uint8_t crg[CAT_N * CARGO_SIZE];
    for (int r = 0; r < CAT_N; r++) {
        world_cargo_write(&cat[r], crg + (size_t)r * CARGO_SIZE);
    }
    return put(fx.art, "CARGO.CRG", crg, sizeof crg);
}

// The sandbox's files a panel needs, copied into the fake installation.
static bool sandbox_copy(const char *dir)
{
    static const char *const names[] = {
        "MANIFEST.BTN", "OPSF.MSH",   "STANDARD.BTN", "NSPACE.BTN", "COMBAT.BTN", "DISK.MSH",
        "SHOWSHIP.MSH", "SHOWUS.MSH", "DOCK.MSH",     "PREFS.MSH",  "GO.MSH",     "UP.MSH",
        "STOP.MSH",     "LEFT.MSH",   "DOWN.MSH",     "RIGHT.MSH",  "FIRE.MSH",   "RAM.MSH",
        "SHEAR.MSH",    "SWEAP.MSH",  "GRAPPLE.MSH",  "NEGOT.MSH",  "GUIUP.MSH",  "GUIDOWN.MSH",
        "TINY.FNT",     "NORMAL.FNT", "LARGE.FNT"};
    for (size_t i = 0; i < COUNT(names); i++) {
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/ART/%s", dir, names[i]);
        size_t n = 0;
        uint8_t *b = host_load_file(path, &n);
        if (b == NULL) {
            fprintf(stderr, "sandbox: no %s\n", names[i]);
            return false;
        }
        bool ok = put(fx.art, names[i], b, n);
        host_free(b);
        if (!ok) {
            return false;
        }
    }
    return true;
}

// The log: stub names and "box: <text>" for each EV_MESSAGE_BOX.
enum { LOG_MAX = 32, LOG_NAME = 160 };
static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

static void log_push(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        char line[LOG_NAME];
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_push(line);
    }
}

// ------------------------------------------------------------------------------ timed input

// Inputs are timed acts at 100-ms steps from the call's first observation of time: keys, mouse
// buttons, snapshots of the picture and calls.
#define STEP(k) ((uint64_t)(k) * 100000000ULL)

// Set-1 make codes of the keys the cases press.
enum { K_ESC = 0x01, K_ENTER = 0x1C, K_X = 0x2D, K_Y = 0x15 };

typedef enum { ACT_PUSH, ACT_SNAP, ACT_CALL } ActKind;

typedef struct Act {
    uint64_t at;
    ActKind kind;
    HostInput in;
    int slot;
    void (*fn)(void);
    bool done;
} Act;

enum { ACTS = 64, SNAPS = 2 };
static Act acts[ACTS];
static int acts_n;
static bool opened;
static uint64_t open_at;
#ifndef SPACE_JOBS_EXITS
// The last time the observer saw: after a call, about when it returned.
static uint64_t now_ns;
#endif
static DRAWBUF *tgt;
static uint8_t snaps[SNAPS][W * H];
static bool snap_taken[SNAPS];

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
#ifndef SPACE_JOBS_EXITS
    now_ns = now;
#endif
    if (!opened) {
        opened = true;
        open_at = now;
    }
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || now < open_at + a->at) {
            continue;
        }
        switch (a->kind) {
        case ACT_PUSH:
            a->done = host_push_input(&a->in);
            break;
        case ACT_SNAP:
            memcpy(snaps[a->slot], tgt->bits, sizeof snaps[0]);
            snap_taken[a->slot] = true;
            a->done = true;
            break;
        case ACT_CALL:
            a->fn();
            a->done = true;
            break;
        }
    }
}

static Act *act_new(int step, ActKind kind)
{
    if (acts_n >= ACTS) {
        exit(98);
    }
    Act *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = STEP(step);
    a->kind = kind;
    return a;
}

static void at_key(int step, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    act_new(step, ACT_PUSH)->in = make;
    act_new(step, ACT_PUSH)->in = brk;
}

#ifndef SPACE_JOBS_EXITS
// A mouse button (0 left, 1 right) pressed and released at (x, y).
static void at_click(int step, uint8_t which, int16_t x, int16_t y)
{
    HostInput down = {HOST_MOUSE_BUTTON, 0, false, true, which, x, y, 0};
    HostInput up = {HOST_MOUSE_BUTTON, 0, false, false, which, x, y, 0};
    act_new(step, ACT_PUSH)->in = down;
    act_new(step, ACT_PUSH)->in = up;
}

static void at_snap(int step, int slot)
{
    snap_taken[slot] = false;
    act_new(step, ACT_SNAP)->slot = slot;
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

// The pattern under everything.
static void fill_pattern(DRAWBUF *b)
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

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};
static uint8_t save_sf[SAVE_SF], save_op[SAVE_OP];
#ifndef SPACE_JOBS_EXITS
static size_t live_before;
#endif

// Every module at its image in virtual time on the fixed clock, the subscriber set
// with an empty log. [maintenance #389]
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
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    acts_n = 0;
    opened = false;
    events_subscribe(on_event, NULL);
    return true;
}

// The case's folders from nothing, the catalog, DEFAULT.PIM; with panel the sandbox's files from
// dir, lib_init(3) and sysmenu_load's panel (its next NULL); the target with the pattern, the
// identity font, the colours 11h/22h/33h, the save buffers, the officers, the World's fields.
static bool jobs_begin(const char *leaf, const char *dir)
{
    if (!engine_start()) {
        return false;
    }
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    join(fx.game, fx.root, "game");
    join(fx.art, fx.game, "ART");
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.art) || !host_make_dirs(fx.save) ||
        !host_make_dirs(fx.current)) {
        return false;
    }
    if (dir != NULL && !sandbox_copy(dir)) {
        return false;
    }
    cat_default();
    if (!cat_put() || !content_set_installation(fx.game)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    static uint8_t pim[PIM_BYTES];
    if (!put(fx.current, "DEFAULT.PIM", pim, sizeof pim)) {
        return false;
    }
    if (dir != NULL) {
        lib_init(3);
        shutdown_init();
    }
    fonts_identity();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    fill_pattern(tgt);
    g_gui_color_light = 0x11;
    g_gui_color_face = 0x22;
    g_gui_color_dark = 0x33;
    if (dir != NULL) {
        sysmenu_load();
        if (g_panel_last_button == NULL) {
            return false;
        }
        g_panel_last_button->next = NULL;
    }
    memset(save_sf, 0xEE, sizeof save_sf);
    memset(save_op, 0xEE, sizeof save_op);
    g_save_buffer = save_sf;
    g_sf3.save_op_buffer = save_op;
    for (int i = 0; i < 10; i++) {
        CHARACTER *c = &g_party.crew[i];
        memset(c->name, 0, sizeof c->name);
        snprintf(c->name, sizeof c->name, "MEMBER%d", i);
        c->gold = i == 0 ? 1000 : 2000 + i;
        c->prestige = 0;
    }
    g_world.dgroup.docking = 1;
    g_world.dgroup.dock_planet = 3;
    g_world.dgroup.dock_port_button = 0;
    g_world.dgroup.week_updated = 0;
    for (int k = 0; k < 8; k++) {
        memset(g_world.dgroup.planets[k].name, 0, sizeof g_world.dgroup.planets[k].name);
        snprintf(g_world.dgroup.planets[k].name, sizeof g_world.dgroup.planets[k].name, "P%d", k);
    }
    SHIP *ship = &g_world.game.ship;
    ship->cargo_capacity = 100;
    ship->cargo_load = 0;
    ship->weapons_items = g_world.game.weapons;
    memset(ship->slots, 0, sizeof ship->slots);
    memset(&g_world.game.cargo_job, 0, sizeof g_world.game.cargo_job);
    g_rand.seed = SEED;
    log_n = 0;
    acts_n = 0;
    opened = false;
    memset(snap_taken, 0, sizeof snap_taken);
#ifndef SPACE_JOBS_EXITS
    live_before = mem_test_live();
#endif
    return true;
}

#ifndef SPACE_JOBS_EXITS

// Record r of the catalog at amount and price, written again.
static bool cat_set(int r, uint16_t amount, int32_t price)
{
    cat[r].amount = amount;
    cat[r].price = price;
    return cat_put();
}

#define PLAIN_CASE(leaf) ASSERT_TRUE(jobs_begin((leaf), NULL))

#define PANEL_CASE(leaf)                                                                           \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(jobs_begin((leaf), game_dir()));                                               \
    } while (0)

// ------------------------------------------------------------------------------ the draws

// The stream's step and value as brand_rand's (Borland's rand: the state x 015A4E35h + 1, the
// value the high word's low 15 bits), inline so that the scan below records no trace.
static int lcg_scaled(uint32_t *state, int span)
{
    *state = *state * 0x015A4E35u + 1u;
    return (int)((int32_t)((*state >> 16) & 0x7FFFu) * span / 0x8000);
}

// A draw scaled by span (r x span / 8000h, truncating) that equals value, or with upto not 0 lies
// in value..upto.
typedef struct Want {
    int span;
    int value;
    int upto;
} Want;

// The first 32-bit state from 1 whose scaled draws are want's; 0 when none is.
static uint32_t seed_for(const Want *want, size_t n)
{
    for (uint32_t s = 1; s != 0; s++) {
        uint32_t r = s;
        bool ok = true;
        for (size_t i = 0; ok && i < n; i++) {
            int v = lcg_scaled(&r, want[i].span);
            ok = want[i].upto == 0 ? v == want[i].value : v >= want[i].value && v <= want[i].upto;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

// The stream at state after k draws.
static uint32_t advanced(uint32_t state, int k)
{
    BorlandRand r = {state};
    for (int i = 0; i < k; i++) {
        (void)brand_rand(&r);
    }
    return r.seed;
}

// g_rand set to the first state whose draws are want's (asserted found by the caller: 0 none).
static uint32_t g_rand_for(const Want *want, size_t n)
{
    uint32_t s = seed_for(want, n);
    g_rand.seed = s;
    return s;
}

// ------------------------------------------------------------------------------ the checks

// The log equal to want's n entries; both on stderr if not.
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0;
    }
    if (!ok) {
        for (size_t i = 0; i < n; i++) {
            fprintf(stderr, "want %zu: %s\n", i, want[i]);
        }
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "log %zu: %s\n", i, log_names[i]);
        }
    }
    return ok;
}

#define LOG_IS(want) log_is((want), COUNT(want))

static bool log_one(const char *entry) { return log_is(&entry, 1); }

// The job equal to the expected one: fee, n lines of ids and amounts (the rest 0), active, planet,
// port; the fields on stderr if not.
static bool job_is(const CARGO_JOB *got, int32_t fee, const int16_t *ids, const uint16_t *amounts,
                   int n, uint8_t active, uint8_t planet, uint8_t port)
{
    CARGO_JOB want;
    memset(&want, 0, sizeof want);
    want.fee = fee;
    for (int i = 0; i < n; i++) {
        want.cargo_ids[i] = ids[i];
        want.amounts[i] = amounts[i];
    }
    want.active = active;
    want.planet = planet;
    want.port = port;
    bool ok = memcmp(&want, got, sizeof want) == 0;
    if (!ok) {
        fprintf(stderr, "job: fee %ld (want %ld) active %d (%d) planet %d (%d) port %d (%d)\n",
                (long)got->fee, (long)fee, got->active, active, got->planet, planet, got->port,
                port);
        for (int i = 0; i < 8; i++) {
            fprintf(stderr, "  line %d: %d x %u (want %d x %u)\n", i, got->cargo_ids[i],
                    (unsigned)got->amounts[i], want.cargo_ids[i], (unsigned)want.amounts[i]);
        }
    }
    return ok;
}

static bool job_zero(const CARGO_JOB *got) { return job_is(got, 0, NULL, NULL, 0, 0, 0, 0); }

// A hold record: id, amount, price 1000, kind 1, name "H<id>".
static CARGO hrec(int16_t id, uint16_t amount)
{
    CARGO c;
    memset(&c, 0, sizeof c);
    c.id = id;
    c.item = id;
    c.quantity = 1;
    c.amount = amount;
    c.price = 1000;
    c.kind = 1;
    snprintf(c.name, sizeof c.name, "H%d", id);
    return c;
}

// DEFAULT.CRG in the current game: word, then n records.
static bool hold_put(uint16_t word, const CARGO *recs, int n)
{
    size_t size = 2 + (size_t)n * CARGO_SIZE;
    uint8_t *b = malloc(size);
    if (b == NULL) {
        return false;
    }
    b[0] = (uint8_t)(word & 0xFFu);
    b[1] = (uint8_t)(word >> 8);
    for (int k = 0; k < n; k++) {
        world_cargo_write(&recs[k], b + 2 + (size_t)k * CARGO_SIZE);
    }
    bool ok = put(fx.current, "DEFAULT.CRG", b, size);
    free(b);
    return ok;
}

static uint8_t *hold_load(size_t *n)
{
    char path[PATH_LEN];
    join(path, fx.current, "DEFAULT.CRG");
    return host_load_file(path, n);
}

static bool hold_absent(void)
{
    size_t n = 0;
    uint8_t *b = hold_load(&n);
    host_free(b);
    if (b != NULL) {
        fprintf(stderr, "DEFAULT.CRG: %zu bytes, expected none\n", n);
    }
    return b == NULL;
}

// DEFAULT.CRG holding word and the n records, byte for byte; the first difference on stderr.
static bool hold_is(uint16_t word, const CARGO *recs, int n)
{
    size_t got_n = 0;
    uint8_t *got = hold_load(&got_n);
    size_t want_n = 2 + (size_t)n * CARGO_SIZE;
    bool ok = got != NULL && got_n == want_n && got[0] == (uint8_t)(word & 0xFFu) &&
              got[1] == (uint8_t)(word >> 8);
    if (!ok) {
        fprintf(stderr, "DEFAULT.CRG: %zu bytes (want %zu), word %02X%02X (want %04X)\n", got_n,
                want_n, got != NULL && got_n > 1 ? got[1] : 0u,
                got != NULL && got_n > 0 ? got[0] : 0u, (unsigned)word);
    }
    for (int k = 0; ok && k < n; k++) {
        uint8_t rec[CARGO_SIZE];
        world_cargo_write(&recs[k], rec);
        if (memcmp(got + 2 + (size_t)k * CARGO_SIZE, rec, CARGO_SIZE) != 0) {
            CARGO c;
            world_cargo_read(got + 2 + (size_t)k * CARGO_SIZE, &c);
            fprintf(stderr, "DEFAULT.CRG record %d: id %d amount %u (want id %d amount %u)\n", k,
                    c.id, (unsigned)c.amount, recs[k].id, (unsigned)recs[k].amount);
            ok = false;
        }
    }
    host_free(got);
    return ok;
}

// The catalog's record r at amount (a line as the job's load appends it).
static CARGO cat_at(int r, uint16_t amount)
{
    CARGO c = cat[r];
    c.amount = amount;
    return c;
}

// What every call ends with: no erase record, the blocks freed, the keyboard back, the input
// drained.
static void end_check(int *utest_result)
{
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
    HostInput in;
    while (host_next_input(&in)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
}

#define END_CHECK() end_check(utest_result)

// Before a timed call: the input drained, the schedule restarting at its first observation, the
// log empty, the blocks counted; ESC at steps 90-93 ends a call still waiting there.
static void prepare(void)
{
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
    for (int i = 90; i < 94; i++) {
        at_key(i, K_ESC);
    }
    opened = false;
    log_n = 0;
    live_before = mem_test_live();
}

// After a call: the acts dropped.
static void done(void) { acts_n = 0; }

// ============================================================================== GN: generate

// The rule rows' World, party and stream: copies of g_world and g_party with the row's capacity
// (tons), cargo_load 77 and prestige; the dock planet as given.
static World tw;
static PARTY tp;
static World w_before;
static PARTY p_before;

static void gn_setup(int16_t capacity, int8_t prestige, uint8_t dock)
{
    memcpy(&tw, &g_world, sizeof tw);
    tw.game.ship.cargo_capacity = capacity;
    tw.game.ship.cargo_load = 77;
    tw.game.ship.weapons_items = tw.game.weapons;
    tw.dgroup.dock_planet = dock;
    memcpy(&tp, &g_party, sizeof tp);
    tp.crew[0].prestige = prestige;
}

// cargo_job_generate on tw, tp and a stream at seed (asserted found): the stream after draws
// draws, g_world, g_party and g_rand untouched, no block left, the log empty.
static void gn_run(int *utest_result, uint32_t seed, int draws)
{
    ASSERT_NE(N(0), N(seed));
    memcpy(&w_before, &g_world, sizeof w_before);
    memcpy(&p_before, &g_party, sizeof p_before);
    BorlandRand r = {seed};
    size_t live = mem_test_live();
    cargo_job_generate(&tw, &tp, &r);
    EXPECT_EQ(N(advanced(seed, draws)), N(r.seed));
    EXPECT_EQ(0, memcmp(&w_before, &g_world, sizeof w_before));
    EXPECT_EQ(0, memcmp(&p_before, &g_party, sizeof p_before));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(0), N(log_n));
}

#define GN_RUN(want, draws) gn_run(utest_result, seed_for((want), COUNT(want)), (draws))

// GN-1, GN-8 (F-2; TA:§4.11): prestige 0, free 10 tons, no hold: the planet, the port and the id
// drawn (planet 1, port 1, id 5; 3 draws); the job {fee 1000, line 5 x 4000, active 1, planet 1,
// port 1}; tw's cargo_load 0 (ship_cargo_space_free's), its other fields as they were; g_world,
// g_party and g_rand untouched (GN-8).
UTEST(jobs, GN_1_one_line)
{
    PLAIN_CASE("gn1");
    gn_setup(10, 0, 3);
    tw.game.cargo_job.fee = 777;
    tw.game.cargo_job.cargo_ids[7] = 9;
    static World expect;
    memcpy(&expect, &tw, sizeof expect);
    static const Want want[3] = {{5, 1, 0}, {2, 1, 0}, {55, 4, 0}};
    GN_RUN(want, 3);
    static const int16_t ids[1] = {5};
    static const uint16_t amounts[1] = {4000};
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, ids, amounts, 1, 1, 1, 1));
    EXPECT_EQ(N(0), N(tw.game.ship.cargo_load));
    expect.game.ship.cargo_load = 0;
    expect.game.cargo_job = tw.game.cargo_job;
    EXPECT_EQ(0, memcmp(&expect, &tw, sizeof expect));
    EXPECT_TRUE(hold_absent());
}

// GN-2 (F-2): the planet drawn until it differs from the dock: dock 2 with planet 2 twice, then
// planet 1 and port 1 (4 draws before the id); dock 3 with planet 6 (its one port: a draw of span
// 1, port 0), planet 5, planet 0.
UTEST(jobs, GN_2_planets)
{
    PLAIN_CASE("gn2");
    static const int16_t ids[1] = {1};
    static const uint16_t amounts[1] = {4000};
    gn_setup(10, 0, 2);
    static const Want a[5] = {{5, 2, 0}, {5, 2, 0}, {5, 1, 0}, {2, 1, 0}, {55, 0, 0}};
    GN_RUN(a, 5);
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, ids, amounts, 1, 1, 1, 1));
    static const struct {
        int index;
        uint8_t planet;
    } rows[3] = {{4, 6}, {3, 5}, {0, 0}};
    for (int i = 0; i < 3; i++) {
        gn_setup(10, 0, 3);
        Want b[3] = {{5, rows[i].index, 0}, {1, 0, 0}, {55, 0, 0}};
        GN_RUN(b, 3);
        EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, ids, amounts, 1, 1, rows[i].planet, 0));
    }
}

// GN-3 (F-2): the lines from prestige / 32 (planet 2, its one port, ids 7, 10, 13 in turn; a
// negative prestige's limit is below the price 1000, so each id takes a keeping retry draw, 0-20):
// 31 and -31 one line without a draw; 32 and -32 one line after a draw; 64 with a draw of 1 two
// lines; 96 and 127 with 2 three lines; -64 with a draw of 0 one line, of -1 no line (no id drawn,
// the fee 1000, the ids 0); -128 with -3 no line.
UTEST(jobs, GN_3_lines)
{
    PLAIN_CASE("gn3");
    static const struct {
        int8_t prestige;
        int q;
        int value;
        int lines;
    } rows[] = {{31, 0, 0, 1},    {-31, 0, 0, 1},   {32, 1, 0, 1},  {-32, -1, 0, 1},
                {64, 2, 1, 2},    {96, 3, 2, 3},    {127, 3, 2, 3}, {-64, -2, 0, 1},
                {-64, -2, -1, 0}, {-128, -4, -3, 0}};
    static const int16_t all_ids[3] = {7, 10, 13};
    static const uint16_t amounts[3] = {4000, 4000, 4000};
    for (size_t i = 0; i < COUNT(rows); i++) {
        gn_setup(100, rows[i].prestige, 3);
        Want want[12];
        size_t n = 0;
        want[n++] = (Want){5, 2, 0};
        want[n++] = (Want){1, 0, 0};
        if (rows[i].q != 0) {
            want[n++] = (Want){rows[i].q, rows[i].value, 0};
        }
        for (int k = 0; k < rows[i].lines; k++) {
            want[n++] = (Want){55, all_ids[k] - 1, 0};
            if (rows[i].prestige < 0) {
                want[n++] = (Want){100, 0, 20};
            }
        }
        gn_run(utest_result, seed_for(want, n), (int)n);
        EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, all_ids, amounts, rows[i].lines, 1, 2, 0));
    }
}

// GN-4 (F-2): the price limit prestige x 1000 + 1000, signed: prestige 2 (3000) keeps record 9 at
// 3000 without a retry draw; record 10 at 3001 kept by a retry draw of 20; with 21 drawn again: 9.
// Prestige -1 (limit 0) keeps record 11 at -5 (signed; its amount the low word of -800,000).
UTEST(jobs, GN_4_limit)
{
    PLAIN_CASE("gn4");
    ASSERT_TRUE(cat_set(9, 4000, 3000) && cat_set(10, 4000, 3001) && cat_set(11, 4000, -5));
    static const int16_t nine[1] = {9};
    static const uint16_t nine_amount[1] = {1333};
    gn_setup(100, 2, 3);
    static const Want a[3] = {{5, 2, 0}, {1, 0, 0}, {55, 8, 0}};
    GN_RUN(a, 3);
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, nine, nine_amount, 1, 1, 2, 0));
    gn_setup(100, 2, 3);
    static const Want b[4] = {{5, 2, 0}, {1, 0, 0}, {55, 9, 0}, {100, 20, 0}};
    GN_RUN(b, 4);
    static const int16_t ten[1] = {10};
    static const uint16_t ten_amount[1] = {1332};
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, ten, ten_amount, 1, 1, 2, 0));
    gn_setup(100, 2, 3);
    static const Want c[5] = {{5, 2, 0}, {1, 0, 0}, {55, 9, 0}, {100, 21, 0}, {55, 8, 0}};
    GN_RUN(c, 5);
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, nine, nine_amount, 1, 1, 2, 0));
    gn_setup(100, -1, 3);
    static const Want d[3] = {{5, 2, 0}, {1, 0, 0}, {55, 10, 0}};
    GN_RUN(d, 3);
    static const int16_t eleven[1] = {11};
    static const uint16_t eleven_amount[1] = {51968};
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, eleven, eleven_amount, 1, 1, 2, 0));
}

// GN-5 (F-2): a line's amount: priced 10,000 the low word of 4,000,000 / price, 400; 10,001 the
// record's own, 3000; 1, -1 and 7: 2304, 63,232 and 47,140 (low words).
UTEST(jobs, GN_5_amounts)
{
    PLAIN_CASE("gn5");
    static const struct {
        uint16_t amount;
        int32_t price;
        uint16_t want;
    } rows[5] = {{4000, 10000, 400},
                 {3000, 10001, 3000},
                 {4000, 1, 2304},
                 {4000, -1, 63232},
                 {4000, 7, 47140}};
    static const int16_t ids[1] = {5};
    for (int i = 0; i < 5; i++) {
        ASSERT_TRUE(cat_set(5, rows[i].amount, rows[i].price));
        gn_setup(100, 10, 3);
        static const Want want[3] = {{5, 2, 0}, {1, 0, 0}, {55, 4, 0}};
        GN_RUN(want, 3);
        uint16_t amounts[1] = {rows[i].want};
        EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, ids, amounts, 1, 1, 2, 0));
    }
}

// GN-6 (F-2; GD §13): the hold's free space, prestige 96 (3 lines drawn): free 1 ton and a line of
// 5000 (price 800): one line, overfilling; free 0 and free -1 ton: no line, no id drawn, the fee
// 1000 (the empty job); free 2 tons of 4000-lines: two, no third id draw; free 1 ton with line 1
// priced -1: its amount F700h, a signed word, raises the free space by 2304: all three lines.
UTEST(jobs, GN_6_free_space)
{
    PLAIN_CASE("gn6");
    ASSERT_TRUE(cat_set(5, 4000, 800));
    static const int16_t ids[3] = {5, 7, 9};
    static const uint16_t five_k[1] = {5000};
    gn_setup(1, 96, 3);
    static const Want a[4] = {{5, 2, 0}, {1, 0, 0}, {3, 2, 0}, {55, 4, 0}};
    GN_RUN(a, 4);
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, ids, five_k, 1, 1, 2, 0));
    static const int16_t empty_tons[2] = {0, -1};
    for (int i = 0; i < 2; i++) {
        gn_setup(empty_tons[i], 96, 3);
        static const Want b[3] = {{5, 2, 0}, {1, 0, 0}, {3, 2, 0}};
        GN_RUN(b, 3);
        EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, NULL, NULL, 0, 1, 2, 0));
    }
    static const int16_t two_ids[2] = {7, 9};
    static const uint16_t two_amounts[2] = {4000, 4000};
    gn_setup(2, 96, 3);
    static const Want c[5] = {{5, 2, 0}, {1, 0, 0}, {3, 2, 0}, {55, 6, 0}, {55, 8, 0}};
    GN_RUN(c, 5);
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, two_ids, two_amounts, 2, 1, 2, 0));
    ASSERT_TRUE(cat_set(5, 4000, -1));
    gn_setup(1, 96, 3);
    static const Want d[6] = {{5, 2, 0}, {1, 0, 0}, {3, 2, 0}, {55, 4, 0}, {55, 6, 0}, {55, 8, 0}};
    GN_RUN(d, 6);
    static const uint16_t three_amounts[3] = {63232, 4000, 4000};
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, ids, three_amounts, 3, 1, 2, 0));
}

// GN-7 (F-2): the values and the fee. Three lines of record (40,000, 10,000): the fee 30,000 (the
// record's amount; the lines' 400 would give 1000). One line of (10,000, 4000), (9,999, 4000),
// (10,011, 4000): 1000, 1000, 1001. Prestige 127 (limit 128,000; each dear id a keeping retry draw,
// 0-20), 3 lines of (4000, 1,000,000): two kept, the total 2,000,000 past the stop, no third id
// draw, the fee 200,000; (4001, 1,000,000): one line (1,000,250), the fee 100,025; (4000, 2^31 -
// 1): one line, the fee 1000 (the product wraps); one line of (4000, 999,999) at prestige 10: the
// value -48,577 (the small path's product wraps), the fee 1000.
UTEST(jobs, GN_7_values)
{
    PLAIN_CASE("gn7");
    static const int16_t fives[3] = {5, 5, 5};
    ASSERT_TRUE(cat_set(5, 40000, 10000));
    gn_setup(100, 96, 3);
    static const Want a[6] = {{5, 2, 0}, {1, 0, 0}, {3, 2, 0}, {55, 4, 0}, {55, 4, 0}, {55, 4, 0}};
    GN_RUN(a, 6);
    static const uint16_t a_amounts[3] = {400, 400, 400};
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 30000, fives, a_amounts, 3, 1, 2, 0));
    static const struct {
        uint16_t amount;
        int32_t fee;
    } one[3] = {{10000, 1000}, {9999, 1000}, {10011, 1001}};
    static const uint16_t thousand[1] = {1000};
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(cat_set(5, one[i].amount, 4000));
        gn_setup(100, 10, 3);
        static const Want b[3] = {{5, 2, 0}, {1, 0, 0}, {55, 4, 0}};
        GN_RUN(b, 3);
        EXPECT_TRUE(job_is(&tw.game.cargo_job, one[i].fee, fives, thousand, 1, 1, 2, 0));
    }
    ASSERT_TRUE(cat_set(5, 4000, 1000000));
    gn_setup(100, 127, 3);
    static const Want c[7] = {{5, 2, 0},    {1, 0, 0},  {3, 2, 0},   {55, 4, 0},
                              {100, 0, 20}, {55, 4, 0}, {100, 0, 20}};
    GN_RUN(c, 7);
    static const uint16_t c_amounts[2] = {4000, 4000};
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 200000, fives, c_amounts, 2, 1, 2, 0));
    static const Want d[5] = {{5, 2, 0}, {1, 0, 0}, {3, 2, 0}, {55, 4, 0}, {100, 0, 20}};
    ASSERT_TRUE(cat_set(5, 4001, 1000000));
    gn_setup(100, 127, 3);
    GN_RUN(d, 5);
    static const uint16_t d_amounts[1] = {4001};
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 100025, fives, d_amounts, 1, 1, 2, 0));
    ASSERT_TRUE(cat_set(5, 4000, 2147483647));
    gn_setup(100, 127, 3);
    GN_RUN(d, 5);
    static const uint16_t e_amounts[1] = {4000};
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, fives, e_amounts, 1, 1, 2, 0));
    ASSERT_TRUE(cat_set(5, 4000, 999999));
    gn_setup(100, 10, 3);
    static const Want f[4] = {{5, 2, 0}, {1, 0, 0}, {55, 4, 0}, {100, 0, 20}};
    GN_RUN(f, 4);
    EXPECT_TRUE(job_is(&tw.game.cargo_job, 1000, fives, e_amounts, 1, 1, 2, 0));
}

// ============================================================================== LD: load

// cargo_job_load on tw with the job's n lines: tw unchanged, g_world, g_party and g_rand untouched,
// no block left, no box (LD-6 in every row).
static void ld_run(int *utest_result, const int16_t *ids, const uint16_t *amounts, int n)
{
    gn_setup(100, 0, 3);
    for (int i = 0; i < n; i++) {
        tw.game.cargo_job.cargo_ids[i] = ids[i];
        tw.game.cargo_job.amounts[i] = amounts[i];
    }
    tw.game.cargo_job.active = 1;
    static World expect;
    memcpy(&expect, &tw, sizeof expect);
    memcpy(&w_before, &g_world, sizeof w_before);
    memcpy(&p_before, &g_party, sizeof p_before);
    size_t live = mem_test_live();
    cargo_job_load(&tw);
    EXPECT_EQ(0, memcmp(&expect, &tw, sizeof expect));
    EXPECT_EQ(0, memcmp(&w_before, &g_world, sizeof w_before));
    EXPECT_EQ(0, memcmp(&p_before, &g_party, sizeof p_before));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(0), N(log_n));
}

// LD-1, LD-6 (F-5; GD §13): ids 5, 7, 5 at 1234, 40,000, 7 into no DEFAULT.CRG: the catalog's
// records 5, 7, 5 at those amounts; cargo_load unchanged (77), the job unchanged.
UTEST(jobs, LD_1_lines)
{
    PLAIN_CASE("ld1");
    static const int16_t ids[3] = {5, 7, 5};
    static const uint16_t amounts[3] = {1234, 40000, 7};
    ld_run(utest_result, ids, amounts, 3);
    CARGO want[3] = {cat_at(5, 1234), cat_at(7, 40000), cat_at(5, 7)};
    EXPECT_TRUE(hold_is(3, want, 3));
    EXPECT_EQ(N(77), N(tw.game.ship.cargo_load));
}

// LD-2 (F-5): eight lines, ids 1-8 at 100-800: eight records, the eighth last.
UTEST(jobs, LD_2_eight)
{
    PLAIN_CASE("ld2");
    int16_t ids[8];
    uint16_t amounts[8];
    CARGO want[8];
    for (int i = 0; i < 8; i++) {
        ids[i] = (int16_t)(i + 1);
        amounts[i] = (uint16_t)(100 * (i + 1));
        want[i] = cat_at(i + 1, amounts[i]);
    }
    ld_run(utest_result, ids, amounts, 8);
    EXPECT_TRUE(hold_is(8, want, 8));
}

// LD-3 (F-5): ids {5, 0, 7}: record 5 alone; {0, 5}: nothing, no file made.
UTEST(jobs, LD_3_zero_id)
{
    PLAIN_CASE("ld3");
    static const int16_t a[3] = {5, 0, 7};
    static const uint16_t amounts[3] = {11, 22, 33};
    ld_run(utest_result, a, amounts, 3);
    CARGO want[1] = {cat_at(5, 11)};
    EXPECT_TRUE(hold_is(1, want, 1));
    PLAIN_CASE("ld3b");
    static const int16_t b[2] = {0, 5};
    ld_run(utest_result, b, amounts, 2);
    EXPECT_TRUE(hold_absent());
}

// LD-4 (F-5, F-7 (d)): ids 300 (past the catalog), 5, 301: a zeroed record at 11 (the record never
// read), record 5 at 22, record 5's bytes again at 33 (the one record kept).
UTEST(jobs, LD_4_kept_record)
{
    PLAIN_CASE("ld4");
    static const int16_t ids[3] = {300, 5, 301};
    static const uint16_t amounts[3] = {11, 22, 33};
    ld_run(utest_result, ids, amounts, 3);
    CARGO zero;
    memset(&zero, 0, sizeof zero);
    zero.amount = 11;
    CARGO want[3] = {zero, cat_at(5, 22), cat_at(5, 33)};
    EXPECT_TRUE(hold_is(3, want, 3));
}

// The image of 32,767 hold records (record k: id 100 + k % 50, amount 1 + k % 3000, name "R").
static uint8_t *big_img;

static bool big_put(uint16_t word, int n)
{
    if (big_img == NULL) {
        big_img = malloc(2 + (size_t)HOLD_MOST * CARGO_SIZE);
        if (big_img == NULL) {
            return false;
        }
        for (int k = 0; k < HOLD_MOST; k++) {
            CARGO c = hrec((int16_t)(100 + k % 50), (uint16_t)(1 + k % 3000));
            world_cargo_write(&c, big_img + 2 + (size_t)k * CARGO_SIZE);
        }
    }
    big_img[0] = (uint8_t)(word & 0xFFu);
    big_img[1] = (uint8_t)(word >> 8);
    return put(fx.current, "DEFAULT.CRG", big_img, 2 + (size_t)n * CARGO_SIZE);
}

// DEFAULT.CRG: word, the image's first n records, then the k extra.
static bool big_is(uint16_t word, int n, const CARGO *extra, int k)
{
    size_t got_n = 0;
    uint8_t *got = hold_load(&got_n);
    size_t want_n = 2 + (size_t)(n + k) * CARGO_SIZE;
    bool ok = got != NULL && got_n == want_n && got[0] == (uint8_t)(word & 0xFFu) &&
              got[1] == (uint8_t)(word >> 8) &&
              memcmp(got + 2, big_img + 2, (size_t)n * CARGO_SIZE) == 0;
    for (int j = 0; ok && j < k; j++) {
        uint8_t rec[CARGO_SIZE];
        world_cargo_write(&extra[j], rec);
        ok = memcmp(got + 2 + (size_t)(n + j) * CARGO_SIZE, rec, CARGO_SIZE) == 0;
    }
    if (!ok) {
        fprintf(stderr, "DEFAULT.CRG: %zu bytes (want %zu) or its records differ\n", got_n, want_n);
    }
    host_free(got);
    return ok;
}

// LD-5 (GD:PD-82, GD:AC-32; TA:§4.7): two lines (5 at 1, 7 at 2) into holds of 32,765, 32,766 and
// 32,767 lines: both, the first only, none appended; the file byte for byte; no box, no gold moved.
UTEST(jobs, LD_5_full_hold)
{
    PLAIN_CASE("ld5");
    static const int16_t ids[2] = {5, 7};
    static const uint16_t amounts[2] = {1, 2};
    CARGO lines[2] = {cat_at(5, 1), cat_at(7, 2)};
    for (int k = 0; k < 3; k++) {
        int n = HOLD_MOST - 2 + k;
        ASSERT_TRUE(big_put((uint16_t)n, n));
        ld_run(utest_result, ids, amounts, 2);
        EXPECT_TRUE(big_is(HOLD_MOST, n, lines, 2 - k));
        EXPECT_EQ(N(1000), N(g_party.crew[0].gold));
    }
}

// ============================================================================== DL: deliver

// The World's job: n lines, fee, active, at the dock (planet 3, port 0) unless set otherwise.
static void job_put(const int16_t *ids, const uint16_t *amounts, int n, int32_t fee)
{
    CARGO_JOB *j = &g_world.game.cargo_job;
    memset(j, 0, sizeof *j);
    for (int i = 0; i < n; i++) {
        j->cargo_ids[i] = ids[i];
        j->amounts[i] = amounts[i];
    }
    j->fee = fee;
    j->active = 1;
    j->planet = g_world.dgroup.dock_planet;
    j->port = g_world.dgroup.dock_port_button;
}

// One delivery with Enter at steps 1 to boxes.
static void deliver(int boxes)
{
    prepare();
    for (int i = 1; i <= boxes; i++) {
        at_key(i, K_ENTER);
    }
    cargo_job_deliver();
    done();
}

// DL-1 (F-6): the job's planet 2 at dock planet 1: "YOU'RE ON THE WRONG PLANET BUDDY.";
// DEFAULT.CRG, the job, the gold and the prestige unchanged; no draw.
UTEST(jobs, DL_1_wrong_planet)
{
    PLAIN_CASE("dl1");
    CARGO h[1] = {hrec(5, 100)};
    ASSERT_TRUE(hold_put(1, h, 1));
    static const int16_t ids[1] = {5};
    static const uint16_t amounts[1] = {100};
    g_world.dgroup.dock_planet = 1;
    job_put(ids, amounts, 1, 2500);
    g_world.game.cargo_job.planet = 2;
    CARGO_JOB before = g_world.game.cargo_job;
    deliver(1);
    EXPECT_TRUE(log_one("box: YOU'RE ON THE WRONG PLANET BUDDY."));
    EXPECT_TRUE(hold_is(1, h, 1));
    EXPECT_EQ(0, memcmp(&before, &g_world.game.cargo_job, sizeof before));
    EXPECT_EQ(N(1000), N(g_party.crew[0].gold));
    EXPECT_EQ(N(0), N(g_party.crew[0].prestige));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    END_CHECK();
}

// DL-2 (F-6): the job's port 1 at dock port button 0: "THIS CARGO IS FOR THE OTHER PORT.", nothing
// changed; at button 1 it proceeds: no line, paid the fee 1000.
UTEST(jobs, DL_2_other_port)
{
    PLAIN_CASE("dl2");
    job_put(NULL, NULL, 0, 1000);
    g_world.game.cargo_job.port = 1;
    CARGO_JOB before = g_world.game.cargo_job;
    deliver(1);
    EXPECT_TRUE(log_one("box: THIS CARGO IS FOR THE OTHER PORT."));
    EXPECT_EQ(0, memcmp(&before, &g_world.game.cargo_job, sizeof before));
    EXPECT_EQ(N(1000), N(g_party.crew[0].gold));
    EXPECT_TRUE(hold_absent());
    g_world.dgroup.dock_port_button = 1;
    deliver(1);
    EXPECT_TRUE(log_one("box: YOU ARE PAID 1000 GP."));
    EXPECT_EQ(N(2000), N(g_party.crew[0].gold));
    EXPECT_TRUE(job_zero(&g_world.game.cargo_job));
    EXPECT_TRUE(hold_is(0, NULL, 0));
    END_CHECK();
}

// DL-3 (F-6): hold [G(9, 5000), L(5, 1234), M(7, 40000)], lines (5, 1234), (7, 40000), fee 2500,
// prestige 10: "YOU ARE PAID 2500 GP.", gold 3500, prestige 12, the job zeroed, the hold [G],
// cargo_load 1; no draw.
static void dl3_setup(void)
{
    CARGO h[3] = {hrec(9, 5000), hrec(5, 1234), hrec(7, 40000)};
    if (!hold_put(3, h, 3)) {
        exit(98);
    }
    static const int16_t ids[2] = {5, 7};
    static const uint16_t amounts[2] = {1234, 40000};
    job_put(ids, amounts, 2, 2500);
    g_party.crew[0].prestige = 10;
}

static void dl3_check(int *utest_result)
{
    EXPECT_TRUE(log_one("box: YOU ARE PAID 2500 GP."));
    EXPECT_EQ(N(3500), N(g_party.crew[0].gold));
    EXPECT_EQ(N(12), N(g_party.crew[0].prestige));
    EXPECT_TRUE(job_zero(&g_world.game.cargo_job));
    CARGO g[1] = {hrec(9, 5000)};
    EXPECT_TRUE(hold_is(1, g, 1));
    EXPECT_EQ(N(1), N(g_world.game.ship.cargo_load));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
}

UTEST(jobs, DL_3_paid)
{
    PLAIN_CASE("dl3");
    dl3_setup();
    deliver(1);
    dl3_check(utest_result);
    END_CHECK();
}

// DL-4 (F-6): hold [A(5, 100), B(5, 2000)], line (5, 1500), fee 5000: A, the first of id 5,
// emptied, B untouched, the missing value 1000 (record 5's whole value). Luck 19: paid 5000,
// prestige 3; luck 20: prestige -1, "SOME OF THE CARGO IS MISSING!", "YOU ARE PAID 4000 GP.". The
// hold [B].
UTEST(jobs, DL_4_luck)
{
    static const int luck[2] = {19, 20};
    for (int i = 0; i < 2; i++) {
        PLAIN_CASE(i == 0 ? "dl4a" : "dl4b");
        CARGO h[2] = {hrec(5, 100), hrec(5, 2000)};
        ASSERT_TRUE(hold_put(2, h, 2));
        static const int16_t ids[1] = {5};
        static const uint16_t amounts[1] = {1500};
        job_put(ids, amounts, 1, 5000);
        Want want[1] = {{100, luck[i], 0}};
        uint32_t s = g_rand_for(want, 1);
        ASSERT_NE(N(0), N(s));
        deliver(2);
        if (i == 0) {
            EXPECT_TRUE(log_one("box: YOU ARE PAID 5000 GP."));
            EXPECT_EQ(N(6000), N(g_party.crew[0].gold));
            EXPECT_EQ(N(3), N(g_party.crew[0].prestige));
        } else {
            static const char *const want_log[2] = {"box: SOME OF THE CARGO IS MISSING!",
                                                    "box: YOU ARE PAID 4000 GP."};
            EXPECT_TRUE(LOG_IS(want_log));
            EXPECT_EQ(N(5000), N(g_party.crew[0].gold));
            EXPECT_EQ(N(-1), N(g_party.crew[0].prestige));
        }
        CARGO b[1] = {hrec(5, 2000)};
        EXPECT_TRUE(hold_is(1, b, 1));
        EXPECT_EQ(N(advanced(s, 1)), N(g_rand.seed));
        END_CHECK();
    }
}

// DL-5 (F-6): no record of the line's id (5 at 1000; missing 1000): the fee 1000, no draw, the
// missing branch: prestige -1, "YOU ARE PAID 0 GP."; the fee 1001: a luck draw (50): "YOU ARE PAID
// 1 GP.". The hold [G(9, 5000)] as it was.
UTEST(jobs, DL_5_no_record)
{
    static const int32_t fees[2] = {1000, 1001};
    for (int i = 0; i < 2; i++) {
        PLAIN_CASE(i == 0 ? "dl5a" : "dl5b");
        CARGO h[1] = {hrec(9, 5000)};
        ASSERT_TRUE(hold_put(1, h, 1));
        static const int16_t ids[1] = {5};
        static const uint16_t amounts[1] = {1000};
        job_put(ids, amounts, 1, fees[i]);
        uint32_t s = 0;
        if (i == 1) {
            static const Want want[1] = {{100, 50, 0}};
            s = g_rand_for(want, 1);
            ASSERT_NE(N(0), N(s));
        }
        deliver(2);
        const char *want_log[2] = {"box: SOME OF THE CARGO IS MISSING!",
                                   i == 0 ? "box: YOU ARE PAID 0 GP." : "box: YOU ARE PAID 1 GP."};
        EXPECT_TRUE(LOG_IS(want_log));
        EXPECT_EQ(N(1000 + i), N(g_party.crew[0].gold));
        EXPECT_EQ(N(-1), N(g_party.crew[0].prestige));
        EXPECT_TRUE(hold_is(1, h, 1));
        EXPECT_EQ(N(i == 0 ? SEED : advanced(s, 1)), N(g_rand.seed));
        EXPECT_TRUE(job_zero(&g_world.game.cargo_job));
        END_CHECK();
    }
}

// DL-6 (F-6; GD §13): missing 3000 (record 6 priced 3000), fee 1000: gold 2000: "YOU ARE FINED 2000
// GP.", gold 0, the hold [G]; gold 1999: gold 0, the hold saved empty, "YOU ARE FINED 32 GP, AND
// THE REST OF YOU'RE CARGO IS TAKEN."; no draw.
UTEST(jobs, DL_6_fines)
{
    static const int32_t gold[2] = {2000, 1999};
    for (int i = 0; i < 2; i++) {
        PLAIN_CASE(i == 0 ? "dl6a" : "dl6b");
        ASSERT_TRUE(cat_set(6, 4000, 3000));
        CARGO h[1] = {hrec(9, 5000)};
        ASSERT_TRUE(hold_put(1, h, 1));
        static const int16_t ids[1] = {6};
        static const uint16_t amounts[1] = {1000};
        job_put(ids, amounts, 1, 1000);
        g_party.crew[0].gold = gold[i];
        deliver(2);
        const char *want_log[2] = {
            "box: SOME OF THE CARGO IS MISSING!",
            i == 0 ? "box: YOU ARE FINED 2000 GP."
                   : "box: YOU ARE FINED 32 GP, AND THE REST OF YOU'RE CARGO IS TAKEN."};
        EXPECT_TRUE(LOG_IS(want_log));
        EXPECT_EQ(N(0), N(g_party.crew[0].gold));
        EXPECT_EQ(N(-1), N(g_party.crew[0].prestige));
        if (i == 0) {
            EXPECT_TRUE(hold_is(1, h, 1));
            EXPECT_EQ(N(1), N(g_world.game.ship.cargo_load));
        } else {
            EXPECT_TRUE(hold_is(0, NULL, 0));
            EXPECT_EQ(N(0), N(g_world.game.ship.cargo_load));
        }
        EXPECT_EQ(N(SEED), N(g_rand.seed));
        END_CHECK();
    }
}

// DL-7 (F-6; GD §13): the prestige as a byte. Paid with no line: 97 and fee 2500 gives 99; 98 and
// 2500 99 (capped); 105 and 0 99 (lowered); 127 and 2499 -128 (wraps). The missing branch at -120,
// missing 100,000 (record 8 of (40,000, 10,000)), fee 1000, gold 1,000,000: 125 (wraps), "YOU ARE
// FINED 99000 GP.".
UTEST(jobs, DL_7_prestige)
{
    static const struct {
        int8_t prestige;
        int32_t fee;
        int8_t want;
    } rows[4] = {{97, 2500, 99}, {98, 2500, 99}, {105, 0, 99}, {127, 2499, -128}};
    for (int i = 0; i < 4; i++) {
        PLAIN_CASE("dl7");
        job_put(NULL, NULL, 0, rows[i].fee);
        g_party.crew[0].prestige = rows[i].prestige;
        deliver(1);
        char line[64];
        snprintf(line, sizeof line, "box: YOU ARE PAID %ld GP.", (long)rows[i].fee);
        EXPECT_TRUE(log_one(line));
        EXPECT_EQ(N(rows[i].want), N(g_party.crew[0].prestige));
        END_CHECK();
    }
    PLAIN_CASE("dl7e");
    ASSERT_TRUE(cat_set(8, 40000, 10000));
    static const int16_t ids[1] = {8};
    static const uint16_t amounts[1] = {1};
    job_put(ids, amounts, 1, 1000);
    g_party.crew[0].prestige = -120;
    g_party.crew[0].gold = 1000000;
    deliver(2);
    static const char *const want_log[2] = {"box: SOME OF THE CARGO IS MISSING!",
                                            "box: YOU ARE FINED 99000 GP."};
    EXPECT_TRUE(LOG_IS(want_log));
    EXPECT_EQ(N(125), N(g_party.crew[0].prestige));
    EXPECT_EQ(N(901000), N(g_party.crew[0].gold));
    END_CHECK();
}

// DL-8 (F-6): missing 999 (record 5 priced 999), fee 1000: a luck draw of 19 pays 1000 (prestige
// 1); 20: "SOME OF THE CARGO IS MISSING!", paid 1 (prestige -1).
UTEST(jobs, DL_8_luck_bound)
{
    static const int luck[2] = {19, 20};
    for (int i = 0; i < 2; i++) {
        PLAIN_CASE(i == 0 ? "dl8a" : "dl8b");
        ASSERT_TRUE(cat_set(5, 4000, 999));
        static const int16_t ids[1] = {5};
        static const uint16_t amounts[1] = {1000};
        job_put(ids, amounts, 1, 1000);
        Want want[1] = {{100, luck[i], 0}};
        uint32_t s = g_rand_for(want, 1);
        ASSERT_NE(N(0), N(s));
        deliver(2);
        if (i == 0) {
            EXPECT_TRUE(log_one("box: YOU ARE PAID 1000 GP."));
            EXPECT_EQ(N(2000), N(g_party.crew[0].gold));
            EXPECT_EQ(N(1), N(g_party.crew[0].prestige));
        } else {
            static const char *const want_log[2] = {"box: SOME OF THE CARGO IS MISSING!",
                                                    "box: YOU ARE PAID 1 GP."};
            EXPECT_TRUE(LOG_IS(want_log));
            EXPECT_EQ(N(1001), N(g_party.crew[0].gold));
            EXPECT_EQ(N(-1), N(g_party.crew[0].prestige));
        }
        EXPECT_EQ(N(advanced(s, 1)), N(g_rand.seed));
        END_CHECK();
    }
}

// DL-9's hold: each 0 a record of its own job line (id 20 + k at 1000 + k, emptied by the line's
// whole amount), each other value v a record outside the job (id 40 + k at v); delivered, paid in
// full (fee 2500); then the hold the records at kept (original indices), lines emptied.
static void dl9_run(int *utest_result, const int *values, int n, const int *kept, int k)
{
    PLAIN_CASE("dl9");
    CARGO h[8];
    CARGO after[8];
    int16_t ids[8];
    uint16_t amounts[8];
    int lines = 0;
    for (int i = 0; i < n; i++) {
        if (values[i] == 0) {
            h[i] = hrec((int16_t)(20 + i), (uint16_t)(1000 + i));
            ids[lines] = (int16_t)(20 + i);
            amounts[lines] = (uint16_t)(1000 + i);
            lines++;
            after[i] = h[i];
            after[i].amount = 0;
        } else {
            h[i] = hrec((int16_t)(40 + i), (uint16_t)values[i]);
            after[i] = h[i];
        }
    }
    ASSERT_TRUE(hold_put((uint16_t)n, h, n));
    job_put(ids, amounts, lines, 2500);
    deliver(1);
    EXPECT_TRUE(log_one("box: YOU ARE PAID 2500 GP."));
    CARGO want[8];
    for (int j = 0; j < k; j++) {
        want[j] = after[kept[j]];
    }
    EXPECT_TRUE(hold_is((uint16_t)k, want, k));
    END_CHECK();
}

// DL-9 (GD:PD-87, GD:AC-32; TA:§4.7, AD-17; F-6): the removal by the holds' amounts after the lines
// (each kept record by its original place). The kept steps, the original's: [5, 0] [5]; [0, 5] [5]
// (the move at si = count - 2 with the last line holding cargo); [0, 0, 0] []; [5, 0, 0, 7] [5, 0,
// 7] and [0, 0, 5] [0, 5] (the record moved into si left untested). GD:PD-87 past the lines left:
// [5, 0, 0] [5] (the last line left emptied: lowered, as the original's); [0, 5, 0] [5] (that line
// holding cargo: nothing dropped; the original's []); [0, 5, 0, 0] [5] (both in one removal); [5,
// 0, 7, 0] [5, 7] (the original's [5]); [0, 0, 5, 0] [0, 5] (the last step's test; the original's
// [0]).
UTEST(jobs, DL_9_removal)
{
    static const int a[2] = {5, 0};
    static const int a_kept[1] = {0};
    dl9_run(utest_result, a, 2, a_kept, 1);
    static const int b[2] = {0, 5};
    static const int b_kept[1] = {1};
    dl9_run(utest_result, b, 2, b_kept, 1);
    static const int c[3] = {0, 0, 0};
    dl9_run(utest_result, c, 3, NULL, 0);
    static const int d[4] = {5, 0, 0, 7};
    static const int d_kept[3] = {0, 2, 3};
    dl9_run(utest_result, d, 4, d_kept, 3);
    static const int e[3] = {0, 0, 5};
    static const int e_kept[2] = {1, 2};
    dl9_run(utest_result, e, 3, e_kept, 2);
    static const int f[3] = {5, 0, 0};
    static const int f_kept[1] = {0};
    dl9_run(utest_result, f, 3, f_kept, 1);
    static const int g[3] = {0, 5, 0};
    static const int g_kept[1] = {1};
    dl9_run(utest_result, g, 3, g_kept, 1);
    static const int h[4] = {0, 5, 0, 0};
    static const int h_kept[1] = {1};
    dl9_run(utest_result, h, 4, h_kept, 1);
    static const int i[4] = {5, 0, 7, 0};
    static const int i_kept[2] = {0, 2};
    dl9_run(utest_result, i, 4, i_kept, 2);
    static const int j[4] = {0, 0, 5, 0};
    static const int j_kept[2] = {1, 2};
    dl9_run(utest_result, j, 4, j_kept, 2);
}

// DL-10 (GD:PD-76; TA:§4.7): a hold of 800 records (record k id 1000 + k at 100 + k), lines
// matching records 750 and 790 exactly: both found past 704 and removed at full width, 798 records
// in order.
UTEST(jobs, DL_10_past_704)
{
    PLAIN_CASE("dl10");
    enum { BIG = 800 };
    static CARGO h[BIG];
    static CARGO want[BIG];
    int w = 0;
    for (int k = 0; k < BIG; k++) {
        h[k] = hrec((int16_t)(1000 + k), (uint16_t)(100 + k));
        if (k != 750 && k != 790) {
            want[w++] = h[k];
        }
    }
    ASSERT_TRUE(hold_put(BIG, h, BIG));
    static const int16_t ids[2] = {1750, 1790};
    static const uint16_t amounts[2] = {850, 890};
    job_put(ids, amounts, 2, 2500);
    deliver(1);
    EXPECT_TRUE(log_one("box: YOU ARE PAID 2500 GP."));
    EXPECT_EQ(N(798), N(w));
    EXPECT_TRUE(hold_is(798, want, w));
    END_CHECK();
}

// DL-11 (F-6, F-7 (d)): no DEFAULT.CRG: the line missing, saved with the count 0; a count word of
// 8000h (no record): the line missing, saved with that word alone.
UTEST(jobs, DL_11_empty_holds)
{
    for (int i = 0; i < 2; i++) {
        PLAIN_CASE(i == 0 ? "dl11a" : "dl11b");
        if (i == 1) {
            ASSERT_TRUE(hold_put(0x8000, NULL, 0));
        }
        static const int16_t ids[1] = {5};
        static const uint16_t amounts[1] = {1000};
        job_put(ids, amounts, 1, 1000);
        deliver(2);
        static const char *const want_log[2] = {"box: SOME OF THE CARGO IS MISSING!",
                                                "box: YOU ARE PAID 0 GP."};
        EXPECT_TRUE(LOG_IS(want_log));
        EXPECT_TRUE(hold_is(i == 0 ? 0 : 0x8000, NULL, 0));
        END_CHECK();
    }
}

// DL-12 (F-6): two lines of id 5 (1000, 2000) on [L1(5, 1000), L2(5, 2000)]: line 2 meets L1, the
// first record of the id, again: "SOME OF THE CARGO IS MISSING!"; the hold [L2].
UTEST(jobs, DL_12_first_record)
{
    PLAIN_CASE("dl12");
    CARGO h[2] = {hrec(5, 1000), hrec(5, 2000)};
    ASSERT_TRUE(hold_put(2, h, 2));
    static const int16_t ids[2] = {5, 5};
    static const uint16_t amounts[2] = {1000, 2000};
    job_put(ids, amounts, 2, 1000);
    deliver(2);
    static const char *const want_log[2] = {"box: SOME OF THE CARGO IS MISSING!",
                                            "box: YOU ARE PAID 0 GP."};
    EXPECT_TRUE(LOG_IS(want_log));
    EXPECT_TRUE(hold_is(1, &h[1], 1));
    END_CHECK();
}

// DL-13 (GD:AC-32's route, GD:PD-87): job 1 of lines (21, 1000), (22, 2000) loaded by
// cargo_job_load on an empty hold, a bought line (40, 3000) appended after them, delivered at the
// job's planet and port: the hold [22 at 0, 40] (the kept skip); job 2 of (23, 500) loaded and
// delivered: [40] (the original's []); both paid in full.
UTEST(jobs, DL_13_two_jobs)
{
    PLAIN_CASE("dl13");
    static const int16_t ids1[2] = {21, 22};
    static const uint16_t amounts1[2] = {1000, 2000};
    job_put(ids1, amounts1, 2, 2500);
    cargo_job_load(&g_world);
    CARGO bought = hrec(40, 3000);
    cargo_file_append(&bought, "default.crg");
    deliver(1);
    EXPECT_TRUE(log_one("box: YOU ARE PAID 2500 GP."));
    CARGO after1[2] = {cat_at(22, 0), bought};
    EXPECT_TRUE(hold_is(2, after1, 2));
    static const int16_t ids2[1] = {23};
    static const uint16_t amounts2[1] = {500};
    job_put(ids2, amounts2, 1, 2500);
    cargo_job_load(&g_world);
    deliver(1);
    EXPECT_TRUE(log_one("box: YOU ARE PAID 2500 GP."));
    EXPECT_TRUE(hold_is(1, &bought, 1));
    EXPECT_EQ(N(6000), N(g_party.crew[0].gold));
    END_CHECK();
}

// [DR-1.0.1 #288] DL-14 (F-6): the walk stops after the eighth line. Eight lines: (5, 1505) on
// A(5, 1500), 5 short (missing 1000, record 5's whole value), then (21 + k, 1) each on its own
// record (21 + k, 1); fee 5000, luck 20: "SOME OF THE CARGO IS MISSING!", "YOU ARE PAID 4000 GP.",
// gold 5000 (the audit's DROP-8759ca6b walks a ninth line, the 5 left of line 0 read as id 5:
// missing 2000, paid 3000).
UTEST(jobs, DL_14_eight_lines)
{
    PLAIN_CASE("dl14");
    CARGO h[8];
    int16_t ids[8];
    uint16_t amounts[8];
    h[0] = hrec(5, 1500);
    ids[0] = 5;
    amounts[0] = 1505;
    for (int k = 1; k < 8; k++) {
        h[k] = hrec((int16_t)(20 + k), 1);
        ids[k] = (int16_t)(20 + k);
        amounts[k] = 1;
    }
    ASSERT_TRUE(hold_put(8, h, 8));
    job_put(ids, amounts, 8, 5000);
    Want want[1] = {{100, 20, 0}};
    uint32_t s = g_rand_for(want, 1);
    ASSERT_NE(N(0), N(s));
    deliver(2);
    static const char *const want_log[2] = {"box: SOME OF THE CARGO IS MISSING!",
                                            "box: YOU ARE PAID 4000 GP."};
    EXPECT_TRUE(LOG_IS(want_log));
    EXPECT_EQ(N(5000), N(g_party.crew[0].gold));
    EXPECT_EQ(N(advanced(s, 1)), N(g_rand.seed));
    END_CHECK();
}

// [DR-1.0.1 #288] DL-15 (F-6; the zeroed record): no DEFAULT.CRG, one line of id 100 (past the
// fixture's 60 records: nothing read) at 500, fee 1000: the missing value the zeroed record's, 0,
// so paid in full, "YOU ARE PAID 1000 GP.", gold 2000, no draw (the audit's CONST-74d73a17 fills
// the record with FFh first: a missing value, the missing branch).
UTEST(jobs, DL_15_past_records)
{
    PLAIN_CASE("dl15");
    static const int16_t ids[1] = {100};
    static const uint16_t amounts[1] = {500};
    job_put(ids, amounts, 1, 1000);
    deliver(1);
    EXPECT_TRUE(log_one("box: YOU ARE PAID 1000 GP."));
    EXPECT_EQ(N(2000), N(g_party.crew[0].gold));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    END_CHECK();
}

// The missing value 3000 against the fee 1000 and the gold 5000 (TA:§4.7, F-6): no draw, prestige
// -1, "SOME OF THE CARGO IS MISSING!", "YOU ARE FINED 2000 GP.", gold 3000, the job zeroed.
static void dl_fined_2000(int *utest_result)
{
    static const char *const want_log[2] = {"box: SOME OF THE CARGO IS MISSING!",
                                            "box: YOU ARE FINED 2000 GP."};
    EXPECT_TRUE(LOG_IS(want_log));
    EXPECT_EQ(N(3000), N(g_party.crew[0].gold));
    EXPECT_EQ(N(-1), N(g_party.crew[0].prestige));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_TRUE(job_zero(&g_world.game.cargo_job));
}

// [DR-1.0.1 #288] DL-16 (F-6; TA:§4.7 "the value of CARGO.CRG record id"): the short line's own
// record. Hold [A(5, 1000), B(6, 500)], lines (5, 1000) given in full and (6, 1000) short, record
// 6 priced 3000 (value 3000; record 5's 1000), fee 1000, gold 5000: fined 2000; both records
// emptied, the hold saved empty (the audit's OFF-7b944ba5 reads line 0's record 5: missing 1000,
// "YOU ARE PAID 0 GP.").
UTEST(jobs, DL_16_short_line_record)
{
    PLAIN_CASE("dl16");
    ASSERT_TRUE(cat_set(6, 4000, 3000));
    CARGO h[2] = {hrec(5, 1000), hrec(6, 500)};
    ASSERT_TRUE(hold_put(2, h, 2));
    static const int16_t ids[2] = {5, 6};
    static const uint16_t amounts[2] = {1000, 1000};
    job_put(ids, amounts, 2, 1000);
    g_party.crew[0].gold = 5000;
    deliver(2);
    dl_fined_2000(utest_result);
    EXPECT_TRUE(hold_is(0, NULL, 0));
    END_CHECK();
}

// [DR-1.0.1 #288] DL-17 (F-6; TA:§4.7 "for each line while its id is not 0 (at most 8)"): every
// line walked. Eight lines: (20, 1) seven times on the hold's A(20, 7), each given in full (the
// first record of the id), and (27, 1) with no record of its id: missing record 27's value 3000
// (priced 3000), fee 1000, gold 5000: fined 2000; A emptied, the hold saved empty (the audit's
// OFF-ec0a652c zeroes line 7's id with line 0's amount, so line 7 is not walked: missing 0, "YOU
// ARE PAID 1000 GP.").
UTEST(jobs, DL_17_line_seven)
{
    PLAIN_CASE("dl17");
    ASSERT_TRUE(cat_set(27, 4000, 3000));
    CARGO h[1] = {hrec(20, 7)};
    ASSERT_TRUE(hold_put(1, h, 1));
    int16_t ids[8];
    uint16_t amounts[8];
    for (int k = 0; k < 8; k++) {
        ids[k] = (int16_t)(k < 7 ? 20 : 27);
        amounts[k] = 1;
    }
    job_put(ids, amounts, 8, 1000);
    g_party.crew[0].gold = 5000;
    deliver(2);
    dl_fined_2000(utest_result);
    EXPECT_TRUE(hold_is(0, NULL, 0));
    END_CHECK();
}

// ============================================================================== MF: the manifest

// The job's texts drawn on the current buffer from (x, y) as F-3's places and colours give them.
static void ref_texts(int16_t x, int16_t y, const char *planet, const char *port, const char *fee,
                      const char *const *lines, int n)
{
    text_draw_shadowed((int16_t)(x + 5), (int16_t)(y + 0x10), 0x20, "DESTINATION:");
    text_draw_shadowed((int16_t)(x + 0x3E), (int16_t)(y + 0x10), 0x0F, planet);
    text_draw_shadowed((int16_t)(x + 0x3E), (int16_t)(y + 0x18), 0x0F, port);
    text_draw_shadowed((int16_t)(x + 5), (int16_t)(y + 0x20), 0x20, "FEE:");
    text_draw_shadowed((int16_t)(x + 0x1B), (int16_t)(y + 0x20), 0x0F, fee);
    for (int i = 0; i < n; i++) {
        text_draw_shadowed((int16_t)(x + 5), (int16_t)(y + 0x28 + 8 * i), 0x0F, lines[i]);
    }
}

static DRAWBUF *ref;

static bool ref_make(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    if (ref == NULL) {
        return false;
    }
    fill_pattern(ref);
    return true;
}

static void ref_drop(void)
{
    if (ref != NULL) {
        drawbuf_free(ref);
        ref = NULL;
    }
}

// got's rectangle equal to ref's, the first difference on stderr.
static bool region_eq(const uint8_t *got, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (got[y * W + x] != ref->bits[y * W + x]) {
                fprintf(stderr, "(%d, %d) is %02Xh, want %02Xh\n", x, y, got[y * W + x],
                        ref->bits[y * W + x]);
                return false;
            }
        }
    }
    return true;
}

// cargo_job_draw(B0h, 17h) of g_world's job on the target equal, over the whole picture, to the
// reference of the literal texts; the eighth row's band changed from the pattern when rows > 7.
static void draw_case(int *utest_result, const char *planet, const char *port, const char *fee,
                      const char *const *lines, int n)
{
    fill_pattern(tgt);
    cargo_job_draw(0xB0, 0x17);
    ASSERT_TRUE(ref_make());
    drawbuf_select(ref);
    ref_texts(0xB0, 0x17, planet, port, fee, lines, n);
    drawbuf_select(tgt);
    EXPECT_TRUE(region_eq(tgt->bits, 0, 0, W - 1, H - 1));
    if (n > 7) {
        DRAWBUF *pat = ref;
        fill_pattern(pat);
        EXPECT_FALSE(region_eq(tgt->bits, 0xB5, 0x77, 0x13F, 0x7E));
    }
    ref_drop();
}

// MF-3 (F-3): eight lines at 0, 399, 400, 3999, 4000, 7276, 7277 and 65,535: "0 LBS", "399 LBS",
// "0.1 TONS", "0.9 TONS", "1.0 TONS", "1.8 TONS", "1.-8 TONS" (the tenth a signed word), "16.3
// TONS"; the eighth at y 77h. The planet P1, the port ATHENAR, the fee 7.
UTEST(jobs, MF_3_amounts)
{
    PLAIN_CASE("mf3");
    static const uint16_t amounts[8] = {0, 399, 400, 3999, 4000, 7276, 7277, 65535};
    int16_t ids[8];
    for (int i = 0; i < 8; i++) {
        ids[i] = (int16_t)(i + 1);
    }
    job_put(ids, amounts, 8, 7);
    g_world.game.cargo_job.planet = 1;
    g_world.game.cargo_job.port = 1;
    static const char *const lines[8] = {"J1  0 LBS",     "J2  399 LBS",  "J3  0.1 TONS",
                                         "J4  0.9 TONS",  "J5  1.0 TONS", "J6  1.8 TONS",
                                         "J7  1.-8 TONS", "J8  16.3 TONS"};
    draw_case(utest_result, "P1", "ATHENAR", "7", lines, 8);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
}

// MF-4 (F-3; the table 3F6C): (planet, port) (2, 0) WATERDEEP, (0, 1) "" (UMBERGUARD's NUL), (7, 0)
// THE SPINDLE, (7, 1) "", (0, 2) HISSTA (index 2); ids {5, 7, 0, 9}: two lines drawn.
UTEST(jobs, MF_4_ports)
{
    PLAIN_CASE("mf4");
    static const struct {
        uint8_t planet, port;
        const char *name;
    } rows[5] = {
        {2, 0, "WATERDEEP"}, {0, 1, ""}, {7, 0, "THE SPINDLE"}, {7, 1, ""}, {0, 2, "HISSTA"}};
    static const int16_t ids[4] = {5, 7, 0, 9};
    static const uint16_t amounts[4] = {4000, 2000, 100, 300};
    static const char *const lines[2] = {"J5  1.0 TONS", "J7  0.5 TONS"};
    for (int i = 0; i < 5; i++) {
        job_put(ids, amounts, 4, 12345);
        g_world.game.cargo_job.planet = rows[i].planet;
        g_world.game.cargo_job.port = rows[i].port;
        char planet[8];
        snprintf(planet, sizeof planet, "P%d", rows[i].planet);
        draw_case(utest_result, planet, rows[i].name, "12345", lines, 2);
    }
    EXPECT_EQ(N(0), N(log_n));
}

// The open manifest on ref: the panel redrawn, the raised panel, MANIFEST's controls coloured 20h
// and moved by (B0h, 17h), the texts.
static bool ref_open(const char *planet, const char *port, const char *fee,
                     const char *const *lines, int n)
{
    if (!ref_make()) {
        return false;
    }
    drawbuf_select(ref);
    button_panel_redraw();
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = 0xB2;
    panel.y = 0x19;
    panel.w = 0x87;
    panel.h = 0x74;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
    GADGET *list = btn_load("manifest");
    for (GADGET *g = list; g != NULL; g = g->next) {
        ((GUI_BUTTON *)g->data)->color = 0x20;
        g->x = (int16_t)(g->x + 0xB0);
        g->y = (int16_t)(g->y + 0x17);
    }
    gui_draw_controls(list);
    gui_controls_free(list);
    ref_texts(0xB0, 0x17, planet, port, fee, lines, n);
    drawbuf_select(tgt);
    return true;
}

// A chain of MANIFEST's controls moved to (C0h, 30h): the chain after the panel's last button.
static GADGET *chain_make(void)
{
    GADGET *chain = btn_load("manifest");
    for (GADGET *g = chain; g != NULL; g = g->next) {
        g->x = 0xC0;
        g->y = 0x30;
    }
    return chain;
}

// The closed manifest on ref: the panel redrawn and a chain_make chain redrawn.
static bool ref_closed(void)
{
    if (!ref_make()) {
        return false;
    }
    drawbuf_select(ref);
    button_panel_redraw();
    GADGET *chain = chain_make();
    gui_redraw_buttons(chain);
    gui_controls_free(chain);
    drawbuf_select(tgt);
    return true;
}

// MF-1's job: planet 1 port 1, fee 12,345, lines 5 (8000), 7 (2000), 9 (300).
static void mf_job(void)
{
    static const int16_t ids[3] = {5, 7, 9};
    static const uint16_t amounts[3] = {8000, 2000, 300};
    job_put(ids, amounts, 3, 12345);
    g_world.game.cargo_job.planet = 1;
    g_world.game.cargo_job.port = 1;
}

static const char *const mf_lines[3] = {"J5  2.0 TONS", "J7  0.5 TONS", "J9  300 LBS"};

// MF-1 (F-4): the job's manifest open (a snapshot at step 1) equal to the reference over (B0h,
// 17h)- (13Ch, 8Dh) ("P1", "ATHENAR", "12345", the three lines); X at step 2 closes it: the area
// then the panel and the chain after g_panel_last_button redrawn, MANIFEST freed, the cursor shown
// as before, the job and the stream untouched, no stub reached.
UTEST(jobs, MF_1_open_close)
{
    PANEL_CASE("mf1");
    mf_job();
    GADGET *chain = chain_make();
    ASSERT_TRUE(chain != NULL);
    g_panel_last_button->next = chain;
    CARGO_JOB before = g_world.game.cargo_job;
    int16_t hidden = g_mouse_hide_count;
    prepare();
    at_snap(1, 0);
    at_key(2, K_X);
    cargo_job_manifest();
    done();
    EXPECT_TRUE(now_ns >= open_at + STEP(2) && now_ns < open_at + STEP(3));
    ASSERT_TRUE(snap_taken[0]);
    ASSERT_TRUE(ref_open("P1", "ATHENAR", "12345", mf_lines, 3));
    EXPECT_TRUE(region_eq(snaps[0], 0xB0, 0x17, 0x13C, 0x8D));
    ref_drop();
    ASSERT_TRUE(ref_closed());
    EXPECT_TRUE(region_eq(tgt->bits, 0xB0, 0x17, 0x13C, 0x8D));
    ref_drop();
    EXPECT_EQ(N(hidden), N(g_mouse_hide_count));
    EXPECT_EQ(0, memcmp(&before, &g_world.game.cargo_job, sizeof before));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_EQ(N(0), N(log_n));
    END_CHECK();
    g_panel_last_button->next = NULL;
    gui_controls_free(chain);
}

// [DR-1.0.1 #288] MF-5 (F-3, F-4): the drawn record is zeroed once: one line, id 100 (past the
// fixture's 60 CARGO.CRG records, so nothing read) at 300: the line "  300 LBS", an empty name (the
// audit's CONST-ecff6fb9 and CONST-eaf31eea fill the record with FFh or 01h first: a name with no
// NUL, FATAL_PORT); X at step 2.
UTEST(jobs, MF_5_past_records)
{
    PANEL_CASE("mf5");
    static const int16_t ids[1] = {100};
    static const uint16_t amounts[1] = {300};
    job_put(ids, amounts, 1, 12345);
    g_world.game.cargo_job.planet = 1;
    g_world.game.cargo_job.port = 1;
    prepare();
    at_snap(1, 0);
    at_key(2, K_X);
    cargo_job_manifest();
    done();
    ASSERT_TRUE(snap_taken[0]);
    static const char *const lines[1] = {"  300 LBS"};
    ASSERT_TRUE(ref_open("P1", "ATHENAR", "12345", lines, 1));
    EXPECT_TRUE(region_eq(snaps[0], 0xB0, 0x17, 0x13C, 0x8D));
    ref_drop();
    EXPECT_EQ(N(0), N(log_n));
    END_CHECK();
}

// MF-2 (F-4): MF-1's manifest closed by a click on EXIT (its centre (51 + 20, 104 + 6) moved by
// (B0h, 17h)), by ESC and by a right release at step 2, each returning before step 3; a 'Y' at step
// 2 leaves it open until X at step 4.
UTEST(jobs, MF_2_closings)
{
    PANEL_CASE("mf2");
    mf_job();
    for (int i = 0; i < 4; i++) {
        prepare();
        int closes = 2;
        if (i == 0) {
            at_click(2, 0, 51 + 20 + 0xB0, 104 + 6 + 0x17);
        } else if (i == 1) {
            at_key(2, K_ESC);
        } else if (i == 2) {
            at_click(2, 1, 0xD0, 0x50);
        } else {
            at_key(2, K_Y);
            at_key(4, K_X);
            closes = 4;
        }
        cargo_job_manifest();
        done();
        EXPECT_TRUE(now_ns >= open_at + STEP(closes) && now_ns < open_at + STEP(closes + 1));
        EXPECT_EQ(N(0), N(log_n));
        END_CHECK();
    }
}

// ============================================================================== WA: the warehouse

// One warehouse call with Enter at steps 1 to boxes.
static void wa(int16_t action, int boxes)
{
    prepare();
    for (int i = 1; i <= boxes; i++) {
        at_key(i, K_ENTER);
    }
    warehouse_action(action, 4);
    done();
}

// WA-1 (F-1): actions 0, 6 and -1: nothing. 1 at a header-only WRH4.INV (sells 40h): "STORE OUT OF
// STOCK"; 2 there with an empty hold: "YOU HAVE NOTHING I WISH TO BUY." (SELL leaves the keyboard
// with the BIOS, as its own rows say); 3 and 4 without a job: "NO CURRENT DELIVERY." each; 5 with
// one: "YOU HAVEN'T DELIVERED YOUR CURRENT CARGO.". No draw.
UTEST(jobs, WA_1_actions)
{
    PLAIN_CASE("wa1");
    static const uint8_t hdr[6] = {0, 0, 0, 0, 0x40, 0};
    ASSERT_TRUE(put(fx.current, "WRH4.INV", hdr, sizeof hdr));
    static const int16_t none[3] = {0, 6, -1};
    for (int i = 0; i < 3; i++) {
        wa(none[i], 0);
        EXPECT_EQ(N(0), N(log_n));
        END_CHECK();
    }
    wa(1, 1);
    EXPECT_TRUE(log_one("box: STORE OUT OF STOCK"));
    END_CHECK();
    wa(2, 1);
    EXPECT_TRUE(log_one("box: YOU HAVE NOTHING I WISH TO BUY."));
    EXPECT_EQ(N(7), N(kbd_set_passthrough(-1)));
    (void)kbd_set_passthrough(0);
    END_CHECK();
    wa(3, 1);
    EXPECT_TRUE(log_one("box: NO CURRENT DELIVERY."));
    wa(4, 1);
    EXPECT_TRUE(log_one("box: NO CURRENT DELIVERY."));
    EXPECT_TRUE(hold_absent());
    g_world.game.cargo_job.active = 1;
    CARGO_JOB before = g_world.game.cargo_job;
    wa(5, 1);
    EXPECT_TRUE(log_one("box: YOU HAVEN'T DELIVERED YOUR CURRENT CARGO."));
    EXPECT_EQ(0, memcmp(&before, &g_world.game.cargo_job, sizeof before));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    END_CHECK();
}

// WA-2's rows: (cargo_jobs, prestige) and the chance: 36, -1: 7 (6 raised); 37, -1: 7; 0, 19: 7;
// 0, 20: 15; 0, 59: 15; 0, 60: 40; 0, 79: 40; 0, 80: 50; 200, 127: 250.
static const struct {
    uint8_t jobs;
    int8_t prestige;
    int chance;
} wa2_rows[9] = {{36, -1, 7}, {37, -1, 7}, {0, 19, 7},  {0, 20, 15},    {0, 59, 15},
                 {0, 60, 40}, {0, 79, 40}, {0, 80, 50}, {200, 127, 250}};

// WA-2a (F-1): each row's d100 at its chance (the last none: 99 is below 250): "NO JOBS AVAILABLE
// NOW.", one draw, the job and the ledger unchanged.
UTEST(jobs, WA_2a_no_job)
{
    PLAIN_CASE("wa2a");
    for (int i = 0; i < 8; i++) {
        g_sf3.port_ledger.cargo_jobs = wa2_rows[i].jobs;
        g_party.crew[0].prestige = wa2_rows[i].prestige;
        Want want[1] = {{100, wa2_rows[i].chance, 0}};
        uint32_t s = g_rand_for(want, 1);
        ASSERT_NE(N(0), N(s));
        ROL ledger = g_sf3.port_ledger;
        wa(5, 1);
        EXPECT_TRUE(log_one("box: NO JOBS AVAILABLE NOW."));
        EXPECT_EQ(N(advanced(s, 1)), N(g_rand.seed));
        EXPECT_TRUE(job_zero(&g_world.game.cargo_job));
        EXPECT_EQ(0, memcmp(&ledger, &g_sf3.port_ledger, sizeof ledger));
        EXPECT_TRUE(hold_absent());
        END_CHECK();
    }
}

// An offer: d100 at chance - 1, X at step 1 on the manifest, then answer (Enter OK, ESC NO) at
// step 2.
static void offer(int *utest_result, int chance, uint8_t answer)
{
    Want want[1] = {{100, chance - 1 > 99 ? 99 : chance - 1, 0}};
    uint32_t s = g_rand_for(want, 1);
    ASSERT_NE(N(0), N(s));
    prepare();
    at_key(1, K_X);
    at_key(2, answer);
    warehouse_action(5, 4);
    done();
    EXPECT_NE(N(advanced(s, 1)), N(g_rand.seed));
    EXPECT_EQ(N(0), N(log_n));
}

// WA-2b, WA-3 (F-1, F-2, F-5): each row's d100 at chance - 1 (the last 99): offered, OK: the job
// active, its lines in the hold (by id and amount, in order), the ledger unchanged.
UTEST(jobs, WA_2b_offered)
{
    PANEL_CASE("wa2b");
    for (int i = 0; i < 9; i++) {
        g_sf3.port_ledger.cargo_jobs = wa2_rows[i].jobs;
        g_party.crew[0].prestige = wa2_rows[i].prestige;
        memset(&g_world.game.cargo_job, 0, sizeof g_world.game.cargo_job);
        (void)files_unlink("default.crg");
        ASSERT_TRUE(hold_absent());
        ROL ledger = g_sf3.port_ledger;
        offer(utest_result, wa2_rows[i].chance, K_ENTER);
        const CARGO_JOB *job = &g_world.game.cargo_job;
        EXPECT_EQ(N(1), N(job->active));
        int n = 0;
        CARGO want[8];
        while (n < 8 && job->cargo_ids[n] != 0) {
            want[n] = cat_at(job->cargo_ids[n], job->amounts[n]);
            n++;
        }
        EXPECT_TRUE(n > 0);
        EXPECT_TRUE(hold_is((uint16_t)n, want, n));
        EXPECT_EQ(0, memcmp(&ledger, &g_sf3.port_ledger, sizeof ledger));
        END_CHECK();
    }
}

// WA-4 (F-1): offered, NO, at cargo_jobs 19 (prestige 0: chance 19), 20, 21 and 255: the job
// zeroed, cargo_jobs 0, 0, 1 and 235, no hold written.
UTEST(jobs, WA_4_refused)
{
    PANEL_CASE("wa4");
    static const struct {
        uint8_t jobs, after;
    } rows[4] = {{19, 0}, {20, 0}, {21, 1}, {255, 235}};
    for (int i = 0; i < 4; i++) {
        g_sf3.port_ledger.cargo_jobs = rows[i].jobs;
        offer(utest_result, rows[i].jobs, K_ESC);
        EXPECT_TRUE(job_zero(&g_world.game.cargo_job));
        EXPECT_EQ(N(rows[i].after), N(g_sf3.port_ledger.cargo_jobs));
        EXPECT_TRUE(hold_absent());
        END_CHECK();
    }
}

// WA-5a (F-1): action 4 at the job's planet and port: DL-3's result.
UTEST(jobs, WA_5a_deliver)
{
    PLAIN_CASE("wa5a");
    dl3_setup();
    wa(4, 1);
    dl3_check(utest_result);
    END_CHECK();
}

// WA-5b (F-1): action 3 with a job: the manifest, closed by X at step 1; nothing else.
UTEST(jobs, WA_5b_manifest)
{
    PANEL_CASE("wa5b");
    mf_job();
    CARGO_JOB before = g_world.game.cargo_job;
    prepare();
    at_key(1, K_X);
    warehouse_action(3, 4);
    done();
    EXPECT_TRUE(now_ns >= open_at + STEP(1) && now_ns < open_at + STEP(2));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(0, memcmp(&before, &g_world.game.cargo_job, sizeof before));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    END_CHECK();
}

#endif // SPACE_JOBS_EXITS

// ============================================================================== exit paths

#ifdef SPACE_JOBS_EXITS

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

static void plain_exit_begin(const char *leaf)
{
    if (!jobs_begin(leaf, NULL)) {
        exit(98);
    }
    shutdown_init();
}

// X-1 (F-7 (b)): every record priced 0: the first line's draw divides into 4,000,000.
UTEST(jobs_exit, X_1_price_0)
{
    (void)utest_result;
    plain_exit_begin("x1");
    for (int r = 0; r < CAT_N; r++) {
        cat[r].price = 0;
    }
    if (!cat_put()) {
        exit(98);
    }
    mark("X-1");
    cargo_job_generate(&g_world, &g_party, &g_rand);
    fatal_returned();
}

// X-2 (F-7 (c)): the job's planet 8, past the World's 8.
UTEST(jobs_exit, X_2_planet_8)
{
    (void)utest_result;
    plain_exit_begin("x2");
    g_world.game.cargo_job.planet = 8;
    mark("X-2");
    cargo_job_draw(0xB0, 0x17);
    fatal_returned();
}

// X-3 (F-7 (c)): planet 7, port 2: the name index 16.
UTEST(jobs_exit, X_3_port_index_16)
{
    (void)utest_result;
    plain_exit_begin("x3");
    g_world.game.cargo_job.planet = 7;
    g_world.game.cargo_job.port = 2;
    mark("X-3");
    cargo_job_draw(0xB0, 0x17);
    fatal_returned();
}

// X-4 (F-7 (c)): a line's record whose name has no NUL in its 31 bytes.
UTEST(jobs_exit, X_4_name_no_nul)
{
    (void)utest_result;
    plain_exit_begin("x4");
    memset(cat[5].name, 'N', sizeof cat[5].name);
    if (!cat_put()) {
        exit(98);
    }
    g_world.game.cargo_job.cargo_ids[0] = 5;
    g_world.game.cargo_job.amounts[0] = 4000;
    mark("X-4");
    cargo_job_draw(0xB0, 0x17);
    fatal_returned();
}

// X-5 (F-7 (a); test_port.c's X-11): an empty MANIFEST.BTN, whose one bare control has no record,
// beside a plain OPSF.MSH.
UTEST(jobs_exit, X_5_manifest_bare)
{
    (void)utest_result;
    plain_exit_begin("x5");
    static uint8_t opsf[9 + 150 * 143];
    memset(opsf, 0, sizeof opsf);
    opsf[4] = 150;
    opsf[6] = 143;
    for (int i = 0; i < 150 * 143; i++) {
        opsf[9 + i] = (uint8_t)(0x40 + i % 64);
    }
    if (!put(fx.art, "OPSF.MSH", opsf, sizeof opsf) || !put(fx.art, "MANIFEST.BTN", opsf, 0) ||
        !content_set_installation(fx.game)) {
        exit(98);
    }
    mark("X-5");
    cargo_job_manifest();
    fatal_returned();
}

// X-6 (F-7 (a); sandbox): the sandbox's MANIFEST.BTN with no panel button, ESC at step 1: the close
// reads g_panel_last_button.
UTEST(jobs_exit, X_6_no_panel_at_close)
{
    (void)utest_result;
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!jobs_begin("x6", game_dir())) {
        exit(98);
    }
    shutdown_init();
    g_panel_last_button = NULL;
    at_key(1, K_ESC);
    mark("X-6");
    cargo_job_manifest();
    fatal_returned();
}

#endif // SPACE_JOBS_EXITS

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_jobs: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
