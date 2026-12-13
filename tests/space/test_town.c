// [DR-1.0.1 #270] space.town (TA-1.0.1.9 §4.1, §4.4, §4.11, §8, AD-4, AD-5, AD-10, AD-12; GD-1.0.1
// RL-1, RL-4, RL-5, PD-48, AC-32, §13; coding plan CP_270 §4): game/space's bank, temple and hall,
// bank_action, temple_action, the rule function governor_invitation, governor_audience and
// hall_action (SJ_decomp src/sf3/OVL27.c and SF3's disassembly; docs/game/sf3-ports.md; CP_270 F-1
// to F-17's readings written in as literals).
//
// GI-1 is plain: every module's image, no file, no time. Every other case is a sandbox case: it
// makes SJPORT_GAME_DIR the installation and skips without it, and runs lib_init(3)'s engine in
// virtual time with the identity font, a 320 x 200 target with SF3's draw buffer (10 records)
// current, sysmenu_load's panel, the two save buffers, a pattern palette in the DAC, docking 1,
// story stage 1, and a fresh current game SCRATCH/<case> holding DEFAULT.CRG of one record (the
// assets' floor, 1000); the ledger has no tax, loan or deposit and today's dates; the officers 0-9
// are MEMBER<i> with distinct hit points, gold, experience and levels, fighters without
// conditions; crew_hp's 120 words are 5A5Ah. Input is timed from the call's first observation
// (at_key, typed, pick, at_call); the briefings are answered by an Enter at every step while
// pressing (PS-12's). The log holds the stub names, "box: <text>" for each EV_MESSAGE_BOX and
// "line: <text>" for each EV_TEXT_LINE; a subscriber can act at a box's event. Each case compares
// the World, the party and the scene state with copies changed by what the row expects, and ends
// with no erase record, the blocks freed and the stream drawn as the row says.
//
// Built a second time with SPACE_TOWN_EXITS as test_space_town_exits, whose town_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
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

// The World's date in every case.
enum { YEAR = 5, DAY = 100 };

// Set-1 make codes of the keys the cases press; the arrows are extended.
enum { SC_ESC = 0x01, SC_ENTER = 0x1C, SC_C = 0x2E, SC_MINUS = 0x0C, SC_DOWN = 0x50 };

// 100 ms between timed actions: several frames, so each event is read in a frame of its own.
static const uint64_t STEP = 100000000u;

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 128, LOG_NAME = 160 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

static void log_push(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

// What the subscriber does at a box's event: the case's function, called after the entry is
// logged.
static const char *box_at;
static void (*box_fn)(void);

// [DR-1.0.1 #288] The boxes not centred: every box of the town is moved by (0, 0), which puts its
// OK button at (144, 100), the bounds its open's reset leaves at the event (gui_box_open);
// town_end expects none (the audit's box offsets of town_marque, town_bank_deposit, town_reward).
#ifndef SPACE_TOWN_EXITS
enum { BOX_OK_X = 144, BOX_OK_Y = 100 };
static int box_off;
#endif

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->text == NULL) {
        return;
    }
    char line[LOG_NAME];
    if (ev->kind == EV_MESSAGE_BOX) {
#ifndef SPACE_TOWN_EXITS
        if (g_gui_bounds_x1 != BOX_OK_X || g_gui_bounds_y1 != BOX_OK_Y) {
            box_off++;
        }
#endif
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_push(line);
        if (box_fn != NULL && box_at != NULL && is(line, box_at)) {
            box_fn();
        }
    } else if (ev->kind == EV_TEXT_LINE) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_push(line);
    }
}

#ifndef SPACE_TOWN_EXITS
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

// The log one box (text without "box: ") or, for NULL, empty.
static bool log_box(const char *text)
{
    if (text == NULL) {
        return log_is(NULL, 0);
    }
    char line[LOG_NAME];
    snprintf(line, sizeof line, "box: %s", text);
    const char *want[1] = {line};
    return log_is(want, 1);
}

// The log holds no stub name and no box: only the briefing's lines.
static bool log_lines_only(void)
{
    bool ok = log_n > 0;
    for (size_t i = 0; ok && i < log_n && i < LOG_MAX; i++) {
        ok = strncmp(log_names[i], "line: ", 6) == 0;
    }
    if (!ok) {
        log_dump();
    }
    return ok;
}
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

// The briefings: an Enter at every step while pressing.
static bool pressing;
static uint64_t next_press;

static void push_key(uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    (void)host_push_input(&make);
    (void)host_push_input(&brk);
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!opened) {
        opened = true;
        open_at = now;
    }
    if (pressing && now >= next_press) {
        push_key(SC_ENTER);
        next_press = now + STEP;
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

#ifndef SPACE_TOWN_EXITS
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

// A key's make and break at the step; extended for the arrows.
static void at_key_ext(int step, uint8_t scan, bool extended)
{
    HostInput make = {HOST_KEY, scan, extended, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, extended, false, 0, 0, 0, 0};
    at_input((uint64_t)step * STEP, make);
    at_input((uint64_t)step * STEP, brk);
}

static void at_key(int step, uint8_t scan) { at_key_ext(step, scan, false); }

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

// The crew picker's row (crew[row]) from step: Down row times, then Enter (test_crewmenu.c's): the
// step after.
static int pick(int step, int row)
{
    for (int i = 0; i < row; i++) {
        at_key_ext(step + i, SC_DOWN, true);
    }
    at_key(step + row, SC_ENTER);
    return step + row + 1;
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

// g_sprintf_buf as a timed call saw it (a box's prompt or prefill while it is open).
enum { SEEN_MAX = 4 };
static char seen[SEEN_MAX][256];
static int seen_n;
static void see_buf(void)
{
    if (seen_n < SEEN_MAX) {
        snprintf(seen[seen_n++], sizeof seen[0], "%s", g_sprintf_buf);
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
    pressing = false;
    next_press = 0;
    box_at = NULL;
    box_fn = NULL;
    events_subscribe(on_event, NULL);
    g_rand.seed = SEED;
    g_world.dgroup.year = YEAR;
    g_world.dgroup.day = DAY;
    return true;
}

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

#ifndef SPACE_TOWN_EXITS
static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static uint8_t save_sf[SAVE_SF], save_op[SAVE_OP];
static char cur_dir[1024];
static size_t live_before;

// The sandbox start (test_port.c's): lib_init(3)'s engine, the identity font, the target with its
// pattern, the panel, the two buffers, a pattern palette in the DAC, docking 1, stage 1, and
// SCRATCH/<leaf> fresh as the current game with DEFAULT.CRG of one record (4000 of id 1 at price
// 100: the assets' floor, 1000). Then the town's state: the ledger without tax, loan or deposit,
// dated today; the officers MEMBER0-MEMBER9, distinct, fighters without conditions, the captain's
// gold 1000; crew_hp 5A5Ah words.
static bool town_begin(const char *leaf)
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
    for (int i = 0; i < 768; i++) {
        g_palette[i] = (uint8_t)((i * 37 + 11) & 0x3F);
    }
    video_set_palette(g_palette);
    g_world.dgroup.docking = 1;
    g_world.dgroup.story_stage = 1;
    snprintf(cur_dir, sizeof cur_dir, "%s/%s", SJPORT_TEST_SCRATCH, leaf);
    if (!host_remove_tree(cur_dir) || !host_make_dirs(cur_dir)) {
        return false;
    }
    FilesPlaces places = {NULL, cur_dir};
    files_set_places(&places);
    CARGO hold;
    memset(&hold, 0, sizeof hold);
    hold.id = 1;
    hold.amount = 4000;
    hold.price = 100;
    cargo_file_save(&hold, "default.crg", 1);
    ROL *l = &g_sf3.port_ledger;
    memset(l, 0, sizeof *l);
    l->month_year = YEAR;
    l->week_year = YEAR;
    l->month_day = DAY;
    l->week_day = DAY;
    for (int i = 0; i < 10; i++) {
        CHARACTER *c = &g_party.crew[i];
        memset(c->name, 0, sizeof c->name);
        snprintf(c->name, sizeof c->name, "MEMBER%d", i);
        c->hp = (int16_t)(10 + i);
        c->hp_max = (int16_t)(30 + i);
        c->hp_copy = (int16_t)(50 + i);
        c->gold = i == 0 ? 1000 : 2000 + i;
        c->xp = 100 + i;
        c->xp_copy = 100 + i;
        c->class_bits = 4;
        c->level = (uint8_t)(1 + i);
        for (int a = 0; a < 6; a++) {
            c->abilities[a] = (uint8_t)(10 + a);
            c->abilities2[a] = (uint8_t)(10 + a);
            c->abilities3[a] = (uint8_t)(10 + a);
        }
        memset(c->conditions, 0, sizeof c->conditions);
    }
    g_party.sailor_count = 0;
    for (size_t k = 0; k < COUNT(g_world.game.crew_hp); k++) {
        g_world.game.crew_hp[k] = 0x5A5A;
    }
    g_rand.seed = SEED;
    log_n = 0;
    opened = false; // the schedule starts at the call's first observation
    seen_n = 0;
    live_before = mem_test_live();
    return true;
}

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// ------------------------------------------------------------------------------ the checks

// The state a row expects: copies taken before the call (want_take) and changed by the row.
static World w_world;
static PARTY w_party;
static Sf3SceneState w_sf3;

static void want_take(void)
{
    memcpy(&w_world, &g_world, sizeof w_world);
    memcpy(&w_party, &g_party, sizeof w_party);
    memcpy(&w_sf3, &g_sf3, sizeof w_sf3);
}

// The World, the party and the scene state equal the copies; the differing parts on stderr.
static bool want_is(void)
{
    bool world = memcmp(&w_world, &g_world, sizeof w_world) == 0;
    bool party = memcmp(&w_party, &g_party, sizeof w_party) == 0;
    bool sf3 = memcmp(&w_sf3, &g_sf3, sizeof w_sf3) == 0;
    if (!world) {
        fprintf(stderr, "the World differs\n");
    }
    if (!party) {
        for (int i = 0; i < 10; i++) {
            const CHARACTER *a = &w_party.crew[i];
            const CHARACTER *b = &g_party.crew[i];
            if (memcmp(a, b, sizeof *a) != 0) {
                fprintf(stderr,
                        "crew[%d]: hp %d/%d max %d/%d copy %d/%d gold %ld/%ld xp %ld/%ld "
                        "level %d/%d prestige %d/%d\n",
                        i, a->hp, b->hp, a->hp_max, b->hp_max, a->hp_copy, b->hp_copy,
                        (long)a->gold, (long)b->gold, (long)a->xp, (long)b->xp, a->level, b->level,
                        a->prestige, b->prestige);
            }
        }
        fprintf(stderr, "the party differs\n");
    }
    if (!sf3) {
        const ROL *a = &w_sf3.port_ledger;
        const ROL *b = &g_sf3.port_ledger;
        fprintf(stderr,
                "the scene state differs: loan %ld/%ld deposit %ld/%ld owed %ld/%ld months %d/%d "
                "marque %d/%d bonus %d/%d\n",
                (long)a->loan, (long)b->loan, (long)a->deposit, (long)b->deposit,
                (long)a->taxes_owed, (long)b->taxes_owed, a->loan_months, b->loan_months, a->marque,
                b->marque, a->sailor_dice.bonus, b->sailor_dice.bonus);
    }
    return world && party && sf3;
}

// DEFAULT.PTY in the current game equal to the party's codec bytes.
static bool pty_is_party(void)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/DEFAULT.PTY", cur_dir);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    if (got == NULL) {
        fprintf(stderr, "%s: no file\n", path);
        return false;
    }
    static uint8_t rec[PARTY_SIZE];
    world_party_write(&g_party, rec);
    bool ok = n == PARTY_SIZE && memcmp(got, rec, PARTY_SIZE) == 0;
    if (!ok) {
        fprintf(stderr, "%s: %zu bytes, not the party's\n", path, n);
    }
    host_free(got);
    return ok;
}

static bool pty_absent(void)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/DEFAULT.PTY", cur_dir);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    host_free(got);
    return got == NULL;
}

// DEFAULT.CRG's count word in the current game, -1 without the file.
static int crg_count(void)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/DEFAULT.CRG", cur_dir);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    int count = got != NULL && n >= 2 ? (int16_t)(got[0] | got[1] << 8) : -1;
    host_free(got);
    return count;
}

// What every sandbox case ends with: no erase record, the blocks freed, draws drawn from the
// stream, the leftover input drained.
static void town_end(int *utest_result, int draws)
{
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_EQ(N(0), N(box_off)); // [DR-1.0.1 #288]
    box_off = 0;
    BorlandRand r = {SEED};
    for (int i = 0; i < draws; i++) {
        (void)brand_rand(&r);
    }
    EXPECT_EQ(N(r.seed), N(g_rand.seed));
    HostInput in;
    while (host_next_input(&in)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
}

#define TOWN_END(draws) town_end(utest_result, (draws))

// The temple's end (TM-8): w_world's crew_hp[0..9] the expected officers' hp (crew_hp[10..] kept),
// then the state as expected and DEFAULT.PTY the party's.
static bool temple_is(void)
{
    for (int i = 0; i < 10; i++) {
        w_world.game.crew_hp[i] = w_party.crew[i].hp;
    }
    bool ok = want_is();
    bool hp = g_world.game.crew_hp[10] == 0x5A5A && g_world.game.crew_hp[119] == 0x5A5A;
    for (int i = 0; i < 10; i++) {
        hp = hp && g_world.game.crew_hp[i] == g_party.crew[i].hp;
    }
    return ok && hp && pty_is_party();
}

// ============================================================================== BK: the bank

// One bank call with the safety keys.
static void bank(int16_t action, int16_t esc)
{
    safety_keys();
    bank_action(action, esc);
}

// BK-1 (F-1): a loan of 1, -1 or 10000h (the high word only): "YOU OWE %ld ON YOUR LOAN." alone,
// nothing else.
UTEST(town, BK_1_owe)
{
    SANDBOX_CASE();
    static const struct {
        int32_t loan;
        const char *box;
    } rows[3] = {{1, "YOU OWE 1 ON YOUR LOAN."},
                 {-1, "YOU OWE -1 ON YOUR LOAN."},
                 {0x10000, "YOU OWE 65536 ON YOUR LOAN."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("bk1"));
        g_sf3.port_ledger.loan = rows[i].loan;
        want_take();
        at_key(1, SC_ENTER);
        bank(1, 1);
        EXPECT_TRUE(log_box(rows[i].box));
        EXPECT_TRUE(want_is());
        TOWN_END(0);
    }
}

// BK-2 (F-1): the floor hold's limit 66 (1000 / 15) prefilled; a hold of value V (the test's
// ship_assets_value), V not a multiple of 15: V / 15 truncated. ESC with esc 0 leaves the prefill
// in g_sprintf_buf and changes nothing.
UTEST(town, BK_2_limit)
{
    SANDBOX_CASE();
    ASSERT_TRUE(town_begin("bk2"));
    want_take();
    at_key(1, SC_ESC);
    bank(1, 0);
    EXPECT_STREQ("66", g_sprintf_buf);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(want_is());
    TOWN_END(0);

    ASSERT_TRUE(town_begin("bk2b"));
    int32_t v = 0;
    for (int32_t price = 60000; price < 60015; price++) {
        CARGO c;
        memset(&c, 0, sizeof c);
        c.id = 2;
        c.amount = 4000;
        c.price = price;
        cargo_file_save(&c, "default.crg", 1);
        v = ship_assets_value(&g_world);
        if (v % 15 != 0) {
            break;
        }
    }
    ASSERT_GT(N(v), N(1000));
    ASSERT_NE(N(0), N(v % 15));
    char want[16];
    snprintf(want, sizeof want, "%ld", (long)(v / 15));
    live_before = mem_test_live();
    want_take();
    at_key(1, SC_ESC);
    bank(1, 0);
    EXPECT_STREQ(want, g_sprintf_buf);
    EXPECT_TRUE(want_is());
    TOWN_END(0);
}

// BK-3 (F-1; TA:§4.1, AD-5): limit 66, loan_months 5, the month's date (Y-1, 3): typed 67 the
// refusal, nothing else; 66 the loan, months 0, the date today, gold 1066 and its box; 1 loan 1; 0
// and -5 nothing; CANCEL nothing; the untouched box's ESC with esc 0 nothing, with 1 and -1 the
// prefilled 66.
UTEST(town, BK_3_loan)
{
    SANDBOX_CASE();
    static const struct {
        const char *text; // NULL: the key alone
        uint8_t key;
        int16_t esc;
        int32_t loan;
        const char *box;
    } rows[9] = {{"67", 0, 1, 0, "SORRY, WE CAN'T LOAN YOU THAT MUCH."},
                 {"66", 0, 1, 66, "YOU NOW HAVE A LOAN OF 66 GP."},
                 {"1", 0, 1, 1, "YOU NOW HAVE A LOAN OF 1 GP."},
                 {"0", 0, 1, 0, NULL},
                 {"-5", 0, 1, 0, NULL},
                 {NULL, SC_C, 1, 0, NULL},
                 {NULL, SC_ESC, 0, 0, NULL},
                 {NULL, SC_ESC, 1, 66, "YOU NOW HAVE A LOAN OF 66 GP."},
                 {NULL, SC_ESC, -1, 66, "YOU NOW HAVE A LOAN OF 66 GP."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("bk3"));
        ROL *l = &g_sf3.port_ledger;
        l->loan_months = 5;
        l->month_year = YEAR - 1;
        l->month_day = 3;
        want_take();
        int step = 1;
        if (rows[i].text != NULL) {
            step = typed(1, rows[i].text);
        } else {
            at_key(step++, rows[i].key);
        }
        at_key(step, SC_ENTER);
        bank(1, rows[i].esc);
        if (rows[i].loan != 0) {
            w_sf3.port_ledger.loan = rows[i].loan;
            w_sf3.port_ledger.loan_months = 0;
            w_sf3.port_ledger.month_year = YEAR;
            w_sf3.port_ledger.month_day = DAY;
            w_party.crew[0].gold = 1000 + rows[i].loan;
        }
        if (!log_box(rows[i].box) || !want_is()) {
            fprintf(stderr, "BK-3: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }
}

// BK-4 (F-2): no loan: gold 0 "YOU HAVE NO MONEY TO DEPOSIT."; gold -5 with the untouched box's
// ESC (esc 1): -5 is 0 or less, nothing; gold 1000: ESC esc 0 nothing, esc 1 all deposited; typed
// 1001 the refusal, 1000 all, 1 one, 0 nothing.
UTEST(town, BK_4_deposit)
{
    SANDBOX_CASE();
    static const struct {
        int32_t gold;
        const char *text;
        int16_t esc;
        int32_t moved;
        const char *box;
    } rows[8] = {{0, NULL, 1, 0, "YOU HAVE NO MONEY TO DEPOSIT."},
                 {-5, NULL, 1, 0, NULL},
                 {1000, NULL, 0, 0, NULL},
                 {1000, NULL, 1, 1000, "YOU DEPOSIT 1000 GOLD."},
                 {1000, "1001", 1, 0, "YOU DO NOT HAVE THAT MUCH GOLD."},
                 {1000, "1000", 1, 1000, "YOU DEPOSIT 1000 GOLD."},
                 {1000, "1", 1, 1, "YOU DEPOSIT 1 GOLD."},
                 {1000, "0", 1, 0, NULL}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("bk4"));
        g_party.crew[0].gold = rows[i].gold;
        want_take();
        int step = 1;
        if (rows[i].gold != 0) {
            if (rows[i].text != NULL) {
                step = typed(1, rows[i].text);
            } else {
                at_key(step++, SC_ESC);
            }
        }
        at_key(step, SC_ENTER);
        bank(2, rows[i].esc);
        w_party.crew[0].gold = rows[i].gold - rows[i].moved;
        w_sf3.port_ledger.deposit = rows[i].moved;
        if (!log_box(rows[i].box) || !want_is()) {
            fprintf(stderr, "BK-4: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }
}

// BK-5 (F-2; GD:RL-1): loan 300, months 5, gold 1000: NO, OK then CANCEL, OK and ESC with esc 0,
// OK and typed 1001 (the refusal) or 0: each falls into the deposit box (prefill "1000", ESC esc 0:
// nothing); OK and typed 400 pays the 300 (capped), loan and months 0, "YOUR NOW OWE 0 GP.", no
// deposit box; 100 leaves a loan of 200, months kept, and 1 a loan of 299 ([DR-1.0.1 #288]); OK
// and ESC esc 1 pays the prefilled 300. The
// payment's prefill: the smaller of the gold and the loan: 300 with gold 1000, 200 with gold 200,
// 300 with gold 300.
UTEST(town, BK_5_payment)
{
    SANDBOX_CASE();
    static const struct {
        const char *text;
        const char *box;
        int32_t paid;
        int16_t esc;
        uint8_t confirm;
        uint8_t key;
        bool deposit_box;
        // [DR-1.0.1 #288]
    } rows[9] = {{NULL, NULL, 0, 0, SC_ESC, 0, true},
                 {NULL, NULL, 0, 0, SC_ENTER, SC_C, true},
                 {NULL, NULL, 0, 0, SC_ENTER, SC_ESC, true},
                 {"1001", "YOU DO NOT HAVE THAT MUCH GOLD.", 0, 0, SC_ENTER, 0, true},
                 {"0", NULL, 0, 0, SC_ENTER, 0, true},
                 {"400", "YOUR NOW OWE 0 GP.", 300, 0, SC_ENTER, 0, false},
                 {"100", "YOUR NOW OWE 200 GP.", 100, 0, SC_ENTER, 0, false},
                 {NULL, "YOUR NOW OWE 0 GP.", 300, 1, SC_ENTER, SC_ESC, false},
                 // [DR-1.0.1 #288] the payment's boundary above 0: 1 is paid, no deposit box
                 // (the audit's CONST-274e1dba falls into the deposit box)
                 {"1", "YOUR NOW OWE 299 GP.", 1, 0, SC_ENTER, 0, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("bk5"));
        ROL *l = &g_sf3.port_ledger;
        l->loan = 300;
        l->loan_months = 5;
        want_take();
        at_key(1, rows[i].confirm);
        int step = 2;
        if (rows[i].confirm == SC_ENTER) {
            at_call(2, see_buf); // the payment box open: its prefill
            step = 3;
            if (rows[i].text != NULL) {
                step = typed(step, rows[i].text);
            } else {
                at_key(step++, rows[i].key);
            }
            if (rows[i].box != NULL) {
                at_key(step++, SC_ENTER);
            }
        }
        if (rows[i].deposit_box) {
            at_key(step, SC_ESC);
        }
        bank(2, rows[i].esc);
        w_party.crew[0].gold = 1000 - rows[i].paid;
        w_sf3.port_ledger.loan = 300 - rows[i].paid;
        if (rows[i].paid == 300) {
            w_sf3.port_ledger.loan_months = 0;
        }
        bool ok = log_box(rows[i].box) && want_is();
        if (rows[i].deposit_box) {
            ok = ok && is(g_sprintf_buf, "1000");
        } else {
            char text[32];
            snprintf(text, sizeof text, "YOUR NOW OWE %ld GP.", (long)(300 - rows[i].paid));
            ok = ok && is(g_sprintf_buf, text);
        }
        if (rows[i].confirm == SC_ENTER) {
            ok = ok && seen_n >= 1 && is(seen[0], "300");
        }
        if (!ok) {
            fprintf(stderr, "BK-5: row %zu, g_sprintf_buf \"%s\"\n", i, g_sprintf_buf);
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }

    static const int32_t golds[2] = {200, 300};
    for (size_t i = 0; i < COUNT(golds); i++) {
        ASSERT_TRUE(town_begin("bk5b"));
        g_sf3.port_ledger.loan = 300;
        g_party.crew[0].gold = golds[i];
        want_take();
        at_key(1, SC_ENTER);
        at_call(2, see_buf);
        at_key(3, SC_ESC); // the payment box: esc 0
        at_key(4, SC_ESC); // the deposit box: esc 0
        bank(2, 0);
        char text[16];
        snprintf(text, sizeof text, "%ld", (long)golds[i]);
        ASSERT_GE(seen_n, 1);
        EXPECT_STREQ(text, seen[0]);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(want_is());
        TOWN_END(0);
    }
}

// BK-6 (F-3): deposit 0 "YOU HAVE NO MONEY IN THE BANK."; deposit 500: typed 501 the refusal, 500
// all (gold 1500, its box), 0 and -1 nothing; ESC esc 0 nothing, esc 1 all.
UTEST(town, BK_6_withdraw)
{
    SANDBOX_CASE();
    static const struct {
        int32_t deposit;
        const char *text;
        int16_t esc;
        int32_t moved;
        const char *box;
    } rows[7] = {{0, NULL, 1, 0, "YOU HAVE NO MONEY IN THE BANK."},
                 {500, "501", 1, 0, "YOU DO NOT HAVE THAT MUCH IN THE BANK."},
                 {500, "500", 1, 500, "YOU WITHDRAW 500 GOLD."},
                 {500, "0", 1, 0, NULL},
                 {500, "-1", 1, 0, NULL},
                 {500, NULL, 0, 0, NULL},
                 {500, NULL, 1, 500, "YOU WITHDRAW 500 GOLD."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("bk6"));
        g_sf3.port_ledger.deposit = rows[i].deposit;
        want_take();
        int step = 1;
        if (rows[i].deposit != 0) {
            if (rows[i].text != NULL) {
                step = typed(1, rows[i].text);
            } else {
                at_key(step++, SC_ESC);
            }
        }
        at_key(step, SC_ENTER);
        bank(3, rows[i].esc);
        w_party.crew[0].gold = 1000 + rows[i].moved;
        w_sf3.port_ledger.deposit = rows[i].deposit - rows[i].moved;
        if (!log_box(rows[i].box) || !want_is()) {
            fprintf(stderr, "BK-6: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }
}

// BK-7 (F-1 to F-3): actions 0 and 4: nothing at all, no box opened; gold 7FFFFFFFh withdrawing 1
// wraps to -2147483648.
UTEST(town, BK_7_other_wrap)
{
    SANDBOX_CASE();
    static const int16_t actions[2] = {0, 4};
    for (size_t i = 0; i < COUNT(actions); i++) {
        ASSERT_TRUE(town_begin("bk7"));
        g_sf3.port_ledger.loan = 5;
        g_sf3.port_ledger.deposit = 5;
        want_take();
        bank_action(actions[i], 1);
        EXPECT_FALSE(opened);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(want_is());
        TOWN_END(0);
    }
    ASSERT_TRUE(town_begin("bk7b"));
    g_party.crew[0].gold = 0x7FFFFFFF;
    g_sf3.port_ledger.deposit = 1;
    want_take();
    int step = typed(1, "1");
    at_key(step, SC_ENTER);
    bank(3, 1);
    w_party.crew[0].gold = INT32_MIN;
    w_sf3.port_ledger.deposit = 0;
    EXPECT_TRUE(log_box("YOU WITHDRAW 1 GOLD."));
    EXPECT_TRUE(want_is());
    TOWN_END(0);
}

// ============================================================================ TM: the temple

static void temple(int16_t action, int16_t esc)
{
    safety_keys();
    temple_action(action, esc);
}

// TM-1 (F-4; GD:RL-1, §13): BLESS with OK: gold 100 paid (0) and blessed; 99 and -1 too poor;
// 10000h blessed (65436); NO nothing. Only the captain's gold and the end change.
UTEST(town, TM_1_bless)
{
    SANDBOX_CASE();
    static const struct {
        int32_t gold;
        uint8_t confirm;
        int32_t after;
        const char *box;
    } rows[5] = {{100, SC_ENTER, 0, "MEMBER0, YOUR SHIP AND CREW ARE BLESSED."},
                 {99, SC_ENTER, 99, "MEMBER0, YOU CANNOT AFFORD A BLESSING."},
                 {-1, SC_ENTER, -1, "MEMBER0, YOU CANNOT AFFORD A BLESSING."},
                 {0x10000, SC_ENTER, 65436, "MEMBER0, YOUR SHIP AND CREW ARE BLESSED."},
                 {100, SC_ESC, 100, NULL}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("tm1"));
        g_party.crew[0].gold = rows[i].gold;
        want_take();
        at_key(1, rows[i].confirm);
        at_key(2, SC_ENTER);
        temple(1, 1);
        w_party.crew[0].gold = rows[i].after;
        if (!log_box(rows[i].box) || !temple_is()) {
            fprintf(stderr, "TM-1: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }
}

// TM-2 (F-5): HEAL: the picker's ESC: the end alone; member 1 at hp_max "NOT INJURED"; hp_max - 1
// the box (its prompt seen); hp -10 "DEAD", -9 the box; gold 9 "CANNOT AFFORD OUR SERVICES", 10
// the box. Each box closed by ESC with esc 0: nothing.
UTEST(town, TM_2_heal_tests)
{
    SANDBOX_CASE();
    ASSERT_TRUE(town_begin("tm2"));
    want_take();
    at_key(1, SC_ESC);
    temple(2, 1);
    EXPECT_TRUE(log_box(NULL));
    EXPECT_TRUE(temple_is());
    TOWN_END(0);

    static const struct {
        int16_t hp, hp_max;
        int32_t gold;
        const char *box;
        const char *prompt;
    } rows[6] = {{31, 31, 2001, "MEMBER1, YOU ARE NOT INJURED.", NULL},
                 {30, 31, 2001, NULL, "ENTER POINTS TO HEAL. (NEED 1  AFFORD 200)"},
                 {-10, 31, 2001, "MEMBER1, YOU ARE DEAD!", NULL},
                 {-9, 31, 2001, NULL, "ENTER POINTS TO HEAL. (NEED 40  AFFORD 200)"},
                 {11, 31, 9, "MEMBER1, YOU CANNOT AFFORD OUR SERVICES.", NULL},
                 {11, 31, 10, NULL, "ENTER POINTS TO HEAL. (NEED 20  AFFORD 1)"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("tm2b"));
        CHARACTER *c = &g_party.crew[1];
        c->hp = rows[i].hp;
        c->hp_max = rows[i].hp_max;
        c->gold = rows[i].gold;
        want_take();
        int step = pick(1, 1);
        if (rows[i].box != NULL) {
            at_key(step, SC_ENTER);
        } else {
            at_call(step, see_buf);
            at_key(step + 1, SC_ESC);
        }
        temple(2, 0);
        bool ok = log_box(rows[i].box) && temple_is();
        if (rows[i].prompt != NULL) {
            ok = ok && seen_n == 1 && is(seen[0], rows[i].prompt);
        }
        if (!ok) {
            fprintf(stderr, "TM-2: row %zu, seen \"%s\"\n", i, seen_n > 0 ? seen[0] : "");
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }
}

// One HEAL of member 3 (hp, hp_max, gold) answered by text (NULL: the untouched box's ESC) with
// esc, expecting hp and gold after.
static bool heal_row(int16_t hp, int16_t hp_max, int32_t gold, const char *text, int16_t esc,
                     int16_t hp_after, int32_t gold_after, const char *prompt)
{
    if (!town_begin("tm3")) {
        return false;
    }
    CHARACTER *c = &g_party.crew[3];
    c->hp = hp;
    c->hp_max = hp_max;
    c->gold = gold;
    want_take();
    int step = pick(1, 3);
    at_call(step, see_buf);
    if (text != NULL) {
        typed(step + 1, text);
    } else {
        at_key(step + 1, SC_ESC);
    }
    temple(2, esc);
    w_party.crew[3].hp = hp_after;
    w_party.crew[3].gold = gold_after;
    bool ok = log_box(NULL) && temple_is();
    if (prompt != NULL) {
        ok = ok && seen_n == 1 && is(seen[0], prompt);
    }
    if (!ok) {
        fprintf(stderr, "heal (%d, %d, %ld, %s, %d)\n", hp, hp_max, (long)gold,
                text != NULL ? text : "ESC", esc);
    }
    return ok;
}

// TM-3 (F-5; GD:RL-1, §13): member 3, hp 5 of 20, gold 1000: the prompt "(NEED 15  AFFORD 100)";
// ESC esc 1 heals the prefilled 15 (gold 850); ESC esc 0 nothing; typed 30 heals to 20 and charges
// the 30 points (gold 700); 150 is capped at the 100 afforded (gold 0); 0 and -3 nothing; gold 100
// (afford 10): the prefill 10; gold 150 (need = afford): the prefill 15.
UTEST(town, TM_3_heal)
{
    SANDBOX_CASE();
    EXPECT_TRUE(
        heal_row(5, 20, 1000, NULL, 1, 20, 850, "ENTER POINTS TO HEAL. (NEED 15  AFFORD 100)"));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(5, 20, 1000, NULL, 0, 5, 1000, NULL));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(5, 20, 1000, "30", 1, 20, 700, NULL));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(5, 20, 1000, "150", 1, 20, 0, NULL));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(5, 20, 1000, "0", 1, 5, 1000, NULL));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(5, 20, 1000, "-3", 1, 5, 1000, NULL));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(5, 20, 100, NULL, 1, 15, 0, "ENTER POINTS TO HEAL. (NEED 15  AFFORD 10)"));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(5, 20, 150, NULL, 1, 20, 0, "ENTER POINTS TO HEAL. (NEED 15  AFFORD 15)"));
    TOWN_END(0);
}

// TM-4 (F-5, F-17): the amount is the text's low word: 65536 nothing, 65541 and -65531 heal 5; hp
// 100 of 200 with 400000 gold and 32767 typed: hp wraps to -32669, gold 72330; hp 12 above its
// hp_max 10: the need -2 prefilled, so the untouched ESC (esc 1) does nothing, and 5 typed sets hp
// to 10 and charges 50.
UTEST(town, TM_4_heal_wraps)
{
    SANDBOX_CASE();
    EXPECT_TRUE(heal_row(5, 20, 1000, "65536", 1, 5, 1000, NULL));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(5, 20, 1000, "65541", 1, 10, 950, NULL));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(5, 20, 1000, "-65531", 1, 10, 950, NULL));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(100, 200, 400000, "32767", 1, -32669, 72330, NULL));
    TOWN_END(0);
    EXPECT_TRUE(
        heal_row(12, 10, 1000, NULL, 1, 12, 1000, "ENTER POINTS TO HEAL. (NEED -2  AFFORD 100)"));
    TOWN_END(0);
    EXPECT_TRUE(heal_row(12, 10, 1000, "5", 1, 10, 950, NULL));
    TOWN_END(0);
}

// One cure of member 2 by action with the member's condition code (0: none) and gold, the
// confirm answered by confirm; the box expected, then whether cured and the gold after.
static bool cure_row(int16_t action, uint8_t code, int32_t gold, uint8_t confirm, const char *box,
                     bool cured, int32_t gold_after, const char *prompt)
{
    if (!town_begin("tm5")) {
        return false;
    }
    CHARACTER *c = &g_party.crew[2];
    c->gold = gold;
    c->conditions[4].code = code;
    c->conditions[4].duration = 9;
    want_take();
    int step = pick(1, 2);
    at_call(step, see_buf);
    at_key(step + 1, box != NULL ? SC_ENTER : confirm);
    temple(action, 1);
    w_party.crew[2].gold = gold_after;
    if (cured) {
        w_party.crew[2].conditions[4].code = 0;
    }
    bool ok = log_box(box) && temple_is();
    if (prompt != NULL) {
        ok = ok && seen_n == 1 && is(seen[0], prompt);
    }
    if (!ok) {
        fprintf(stderr, "cure (%d, %d, %ld)\n", action, code, (long)gold);
    }
    return ok;
}

// TM-5 (F-6, C-2): member 2 DISEASED: action 3 with OK cured for 500; actions 4, 5 and 6 "IS NOT"
// with each cure's name; gold 499 too poor, 500 paid to 0; NO nothing. Members poisoned (4),
// paralysed (22h) and petrified (3) cured by actions 4, 5 and 6 at 1000, 750 and 3000.
UTEST(town, TM_5_cures)
{
    SANDBOX_CASE();
    EXPECT_TRUE(cure_row(3, 5, 2002, SC_ENTER, NULL, true, 1502, "MEMBER2, PAY 500 FOR CURE?"));
    TOWN_END(0);
    EXPECT_TRUE(cure_row(4, 5, 2002, SC_ENTER, "MEMBER2 IS NOT POISONED.", false, 2002, NULL));
    TOWN_END(0);
    EXPECT_TRUE(cure_row(5, 5, 2002, SC_ENTER, "MEMBER2 IS NOT PARALYSED.", false, 2002, NULL));
    TOWN_END(0);
    EXPECT_TRUE(cure_row(6, 5, 2002, SC_ENTER, "MEMBER2 IS NOT PETRAFIED.", false, 2002, NULL));
    TOWN_END(0);
    EXPECT_TRUE(
        cure_row(3, 5, 499, SC_ENTER, "MEMBER2, CANNOT AFFORD TO BE CURED.", false, 499, NULL));
    TOWN_END(0);
    EXPECT_TRUE(cure_row(3, 5, 500, SC_ENTER, NULL, true, 0, NULL));
    TOWN_END(0);
    EXPECT_TRUE(cure_row(3, 5, 2002, SC_ESC, NULL, false, 2002, NULL));
    TOWN_END(0);
    EXPECT_TRUE(cure_row(4, 4, 2002, SC_ENTER, NULL, true, 1002, "MEMBER2, PAY 1000 FOR CURE?"));
    TOWN_END(0);
    EXPECT_TRUE(cure_row(5, 0x22, 2002, SC_ENTER, NULL, true, 1252, "MEMBER2, PAY 750 FOR CURE?"));
    TOWN_END(0);
    EXPECT_TRUE(cure_row(6, 3, 3002, SC_ENTER, NULL, true, 2, "MEMBER2, PAY 3000 FOR CURE?"));
    TOWN_END(0);
}

// TM-6 (F-7): RESTORE member 4 (a fighter): xp = xp_copy "NOT BEEN DRAINED"; xp_copy above xp
// (by the high word: FFFFh to 10000h; signed: -1 to 0) costs L x 10000, L the test's
// level_for_experience of xp_copy: a gold of cost - 1 too poor; cost: OK pays to 0, hp_max =
// hp_copy, level L, xp = xp_copy; NO nothing.
UTEST(town, TM_6_restore)
{
    SANDBOX_CASE();
    static const struct {
        int32_t xp, xp_copy;
        int32_t gold_less; // the gold under the cost
        uint8_t confirm;
        bool drained, restored;
    } rows[5] = {{0x10000, 0x10000, 0, SC_ENTER, false, false},
                 {0xFFFF, 0x10000, 1, SC_ENTER, true, false},
                 {0xFFFF, 0x10000, 0, SC_ENTER, true, true},
                 {-1, 0, 0, SC_ENTER, true, true},
                 {0xFFFF, 0x10000, 0, SC_ESC, true, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("tm6"));
        CHARACTER *c = &g_party.crew[4];
        c->xp = rows[i].xp;
        c->xp_copy = rows[i].xp_copy;
        int16_t level = level_for_experience(4, rows[i].xp_copy);
        int32_t cost = (int32_t)level * 10000;
        ASSERT_NE(N(c->level), N(level));
        c->gold = cost - rows[i].gold_less;
        want_take();
        int step = pick(1, 4);
        const char *box = NULL;
        if (!rows[i].drained) {
            box = "MEMBER4, YOU HAVE NOT BEEN DRAINED.";
            at_key(step, SC_ENTER);
        } else if (rows[i].gold_less != 0) {
            box = "MEMBER4, YOU CANNOT AFFORD TO BE RESTORED.";
            at_key(step, SC_ENTER);
        } else {
            at_call(step, see_buf);
            at_key(step + 1, rows[i].confirm);
        }
        temple(7, 1);
        if (rows[i].restored) {
            CHARACTER *w = &w_party.crew[4];
            w->gold = 0;
            w->hp_max = w->hp_copy;
            w->level = (uint8_t)level;
            w->xp = w->xp_copy;
        }
        bool ok = log_box(box) && temple_is();
        if (rows[i].drained && rows[i].gold_less == 0) {
            char prompt[64];
            snprintf(prompt, sizeof prompt, "MEMBER4, PAY %ld GOLD TO BE RESTORED?", (long)cost);
            ok = ok && seen_n == 1 && is(seen[0], prompt);
        }
        if (!ok) {
            fprintf(stderr, "TM-6: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }
}

// TM-7 (F-8; GD:RL-1, §13): RAISE member 5 (level 3): hp -9 "NOT DEAD"; hp -10: gold 2999 too
// poor; 3000 paid: CON 2 raised (hp 1, CON 1 in all three copies), CON 1 and 0 dust (hp and hp_max
// -10, hp_copy 0); NO nothing.
UTEST(town, TM_7_raise)
{
    SANDBOX_CASE();
    static const struct {
        const char *box;
        int32_t gold;
        int outcome; // 0 nothing, 1 raised, 2 dust
        int16_t hp;
        uint8_t con, confirm;
    } rows[6] = {{"MEMBER5, YOU ARE NOT DEAD.", 3000, 0, -9, 2, SC_ENTER},
                 {"MEMBER5, YOU CANNOT AFFORD TO BE RAISED.", 2999, 0, -10, 2, SC_ENTER},
                 {"MEMBER5, YOU ARE RAISED!", 3000, 1, -10, 2, SC_ENTER},
                 {"MEMBER5, YOU TURN TO DUST!", 3000, 2, -10, 1, SC_ENTER},
                 {"MEMBER5, YOU TURN TO DUST!", 3000, 2, -10, 0, SC_ENTER},
                 {NULL, 3000, 0, -10, 2, SC_ESC}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("tm7"));
        CHARACTER *c = &g_party.crew[5];
        c->hp = rows[i].hp;
        c->level = 3;
        c->gold = rows[i].gold;
        c->abilities3[3] = rows[i].con;
        c->abilities2[3] = 7;
        c->abilities[3] = 8;
        want_take();
        int step = pick(1, 5);
        if (rows[i].outcome == 0 && rows[i].box != NULL) {
            at_key(step, SC_ENTER);
        } else {
            at_call(step, see_buf);
            at_key(step + 1, rows[i].confirm);
            at_key(step + 2, SC_ENTER);
        }
        temple(8, 1);
        CHARACTER *w = &w_party.crew[5];
        if (rows[i].outcome != 0) {
            w->gold = 0;
        }
        if (rows[i].outcome == 1) {
            w->hp = 1;
            w->abilities3[3] = 1;
            w->abilities2[3] = 1;
            w->abilities[3] = 1;
        } else if (rows[i].outcome == 2) {
            w->hp = -10;
            w->hp_max = -10;
            w->hp_copy = 0;
        }
        bool ok = log_box(rows[i].box) && temple_is();
        if (rows[i].outcome != 0 || rows[i].box == NULL) {
            ok = ok && seen_n == 1 && is(seen[0], "MEMBER5, PAY 3000 GOLD TO BE RAISED?");
        }
        if (!ok) {
            fprintf(stderr, "TM-7: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }
}

// TM-8 (F-4): actions 0 and 9: no picker, no box; crew_hp[0..9] the officers' distinct hp,
// crew_hp[10] kept; DEFAULT.PTY the party's (absent before).
UTEST(town, TM_8_end)
{
    SANDBOX_CASE();
    static const int16_t actions[2] = {0, 9};
    for (size_t i = 0; i < COUNT(actions); i++) {
        ASSERT_TRUE(town_begin("tm8"));
        ASSERT_TRUE(pty_absent());
        want_take();
        temple_action(actions[i], 1);
        EXPECT_FALSE(opened);
        EXPECT_TRUE(log_box(NULL));
        EXPECT_TRUE(temple_is());
        EXPECT_EQ(N(19), N(g_world.game.crew_hp[9]));
        TOWN_END(0);
    }
}

// ============================================================================== HL: the hall

static void hall(int16_t action, MDA_ANIM *anim, int16_t esc)
{
    safety_keys();
    hall_action(action, anim, esc);
}

// HL-1 (F-11; TA:§4.1, AD-5): PAY TAXES with the hall's number 4: debt 100, gold 1000, the
// untouched box's ESC pays the prefilled 100 (the thanks); with esc 0 the confiscation (gold 0,
// DEFAULT.CRG emptied, the debt kept); debt 3000 (prefill 1000, 33 %) confiscated; no debt "YOU
// OWE NO TAXES.".
UTEST(town, HL_1_taxes)
{
    SANDBOX_CASE();
    static const struct {
        int32_t debt;
        int16_t esc;
        const char *box;
        int32_t debt_after, gold_after;
        int crg;
    } rows[4] = {{100, 4, "THANK YOU FOR PAYING YOUR TAXES.", 0, 900, 1},
                 {100, 0, "YOUR GOLD AND CARGO ARE CONFISCATED FOR TAXES OWING!", 100, 0, 0},
                 {3000, 4, "YOUR GOLD AND CARGO ARE CONFISCATED FOR TAXES OWING!", 3000, 0, 0},
                 {0, 4, "YOU OWE NO TAXES.", 0, 1000, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("hl1"));
        g_sf3.port_ledger.taxes_owed = rows[i].debt;
        int step = 1;
        if (rows[i].debt != 0) {
            at_key(step++, SC_ESC);
        }
        at_key(step, SC_ENTER);
        hall(1, NULL, rows[i].esc);
        EXPECT_TRUE(log_box(rows[i].box));
        EXPECT_EQ(N(rows[i].debt_after), N(g_sf3.port_ledger.taxes_owed));
        EXPECT_EQ(N(rows[i].gold_after), N(g_party.crew[0].gold));
        EXPECT_EQ(rows[i].crg, crg_count());
        TOWN_END(0);
    }
}

// HL-3, HL-4 (F-11, C-2; GD:RL-4): actions 3 and 6 reach mission_offer's stub once each, nothing
// else; actions 0 and 7 nothing: no box, the state kept. [DR-1.0.1 #283] Past the stub (CP_283 §4
// HL-3): with no mission and the ledger's jobs 0, actions 3 and 6 show "NO JOBS AVAILABLE." once
// each (Enter at step 1), the state kept and no draw; the modes the offer reads are space.mission's
// MO-9 (CP_270 R-2).
UTEST(town, HL_3_4_missions_other)
{
    SANDBOX_CASE();
    static const struct {
        int16_t action;
        const char *box;
    } rows[4] = {{3, "NO JOBS AVAILABLE."}, {6, "NO JOBS AVAILABLE."}, {0, NULL}, {7, NULL}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("hl3"));
        g_world.dgroup.dock_planet = 6;
        g_world.dgroup.story_stage = 2;
        g_world.game.mission.reward = 5;
        g_world.game.mission.state = 8;
        g_sf3.port_ledger.taxes_owed = 9;
        g_sf3.port_ledger.jobs = 0; // [DR-1.0.1 #283]
        want_take();
        if (rows[i].box != NULL) {
            at_key(1, SC_ENTER); // [DR-1.0.1 #283] the box
        }
        hall(rows[i].action, NULL, 1);                // [DR-1.0.1 #283] the safety keys
        EXPECT_EQ(N(rows[i].box != NULL), N(opened)); // [DR-1.0.1 #283]
        EXPECT_TRUE(log_box(rows[i].box));
        EXPECT_TRUE(want_is());
        TOWN_END(0);
    }
}

// ============================================================== GI, GA: the governor's audience

// GI-1 (F-9; TA:§4.11): a World of its own at planets 5, 6, 7 x stages 1-5: 7 only at (6, 2) and
// (6, 4); g_world at (6, 2) with w at (5, 2): 0; w at (6, 4) with g_world at (0, 0): 7. Nothing is
// written.
static World gi_w;
static World gi_before;

UTEST(town, GI_1_invitation)
{
    plain_begin();
    memset(&gi_w, 0x5A, sizeof gi_w);
    for (uint8_t planet = 5; planet <= 7; planet++) {
        for (int16_t stage = 1; stage <= 5; stage++) {
            gi_w.dgroup.dock_planet = planet;
            gi_w.dgroup.story_stage = stage;
            memcpy(&gi_before, &gi_w, sizeof gi_before);
            int16_t want = planet == 6 && (stage == 2 || stage == 4) ? 7 : 0;
            EXPECT_EQ(N(want), N(governor_invitation(&gi_w)));
            EXPECT_EQ(0, memcmp(&gi_before, &gi_w, sizeof gi_w));
        }
    }
    g_world.dgroup.dock_planet = 6;
    g_world.dgroup.story_stage = 2;
    gi_w.dgroup.dock_planet = 5;
    gi_w.dgroup.story_stage = 2;
    EXPECT_EQ(N(0), N(governor_invitation(&gi_w)));
    g_world.dgroup.dock_planet = 0;
    g_world.dgroup.story_stage = 0;
    gi_w.dgroup.dock_planet = 6;
    gi_w.dgroup.story_stage = 4;
    EXPECT_EQ(N(7), N(governor_invitation(&gi_w)));
    EXPECT_EQ(N(0), N(log_n));
}

// A used slot of distinct values.
static void slot_used(int k)
{
    MAP_POI *p = &g_world.game.pois[k];
    p->pos.x = 100 + k;
    p->pos.y = 200 + k;
    p->pos.cell_x = 300 + k;
    p->pos.cell_y = 400 + k;
    p->pos.sys_x = 500 + k;
    p->pos.sys_y = 600 + k;
    snprintf(p->name, sizeof p->name, "SLOT%d", k);
}

// The expected slot k as the audience writes it: (sys_x, sys_y), cells and place 0, the name's
// size bytes.
static void slot_want(int k, int32_t sys_x, int32_t sys_y, const char *name, size_t size)
{
    MAP_POI *p = &w_world.game.pois[k];
    p->pos.x = 0;
    p->pos.y = 0;
    p->pos.cell_x = 0;
    p->pos.cell_y = 0;
    p->pos.sys_x = sys_x;
    p->pos.sys_y = sys_y;
    memcpy(p->name, name, size);
}

static MDA_ANIM *ga_anim;

// The audience's start: the town, the hall's animation (HAL6.MDA) at frame 5 (freed by ga_end, so
// the blocks are counted before it), docked at planet 6.
static bool ga_begin(const char *leaf, int16_t stage)
{
    if (!town_begin(leaf)) {
        return false;
    }
    ga_anim = mda_load("hal6", 8, 7);
    if (ga_anim == NULL) {
        return false;
    }
    ga_anim->frame = 5;
    WorldDgroup *d = &g_world.dgroup;
    d->dock_planet = 6;
    d->story_stage = stage;
    d->story_arg = 3;
    d->story_trigger = 5;
    return true;
}

// The audience run, an Enter pressed at every step until it returns; the leftovers drained.
static void ga_run(void (*call)(void))
{
    pressing = true;
    call();
    pressing = false;
}

static void ga_audience(void) { governor_audience(ga_anim); }
static void ga_hall(void) { hall_action(2, ga_anim, 1); }

// The audience's end: the animation freed (the blocks then as before it).
static void ga_end(int *utest_result)
{
    mda_free(ga_anim);
    ga_anim = NULL;
    EXPECT_EQ(N(0), N(tgt->n_erase));
    town_end(utest_result, 0);
}

#define GA_END() ga_end(utest_result)

// GA-1 (F-10; GD:RL-1, §13): stage 2, trigger 5, slot 0 free (sys_x 0, the rest set, an old
// 19-byte name), slots 1-14 used: briefing 2's lines, stage 3, story_arg 0, trigger 5, slot 0 at
// sys (10745, -2456) with cells and place 0, "DWARVEN CITADEL" with name bytes 16-19 kept, the
// animation restarted (frame 1), slots 1-14 kept. HL-2 (F-11): the same through hall_action 2 at
// planet 6.
UTEST(town, GA_1_citadel)
{
    SANDBOX_CASE();
    for (int through_hall = 0; through_hall < 2; through_hall++) {
        ASSERT_TRUE(ga_begin("ga1", 2));
        for (int k = 0; k < 15; k++) {
            slot_used(k);
        }
        g_world.game.pois[0].pos.sys_x = 0;
        memcpy(g_world.game.pois[0].name, "ABCDEFGHIJKLMNOPQRS", 20);
        want_take();
        ga_run(through_hall != 0 ? ga_hall : ga_audience);
        w_world.dgroup.story_stage = 3;
        w_world.dgroup.story_arg = 0;
        slot_want(0, 10745, -2456, "DWARVEN CITADEL", 16);
        EXPECT_TRUE(log_lines_only());
        EXPECT_STREQ("miss2", g_sprintf_buf);
        EXPECT_EQ(N(1), N(ga_anim->frame));
        EXPECT_EQ(0, memcmp("DWARVEN CITADEL\0QRS", g_world.game.pois[0].name, 20));
        EXPECT_TRUE(want_is());
        GA_END();
    }
}

// HL-2 (F-11): planet 5 at stage 2: "YOU DO NOT HAVE AN INVITATION.", the stage kept.
UTEST(town, HL_2_no_invitation)
{
    SANDBOX_CASE();
    ASSERT_TRUE(ga_begin("hl2", 2));
    g_world.dgroup.dock_planet = 5;
    want_take();
    at_key(1, SC_ENTER);
    hall(2, ga_anim, 1);
    EXPECT_TRUE(log_box("YOU DO NOT HAVE AN INVITATION."));
    EXPECT_EQ(N(5), N(ga_anim->frame));
    EXPECT_TRUE(want_is());
    GA_END();
}

// GA-2 (F-10): stage 4: briefing 4, stage 5, story_arg and trigger 0, "NEOGI MEETING" at sys
// (312, 10617) in the free slot 0, frame 1.
UTEST(town, GA_2_neogi)
{
    SANDBOX_CASE();
    ASSERT_TRUE(ga_begin("ga2", 4));
    want_take();
    ga_run(ga_audience);
    w_world.dgroup.story_stage = 5;
    w_world.dgroup.story_arg = 0;
    w_world.dgroup.story_trigger = 0;
    slot_want(0, 312, 10617, "NEOGI MEETING", 14);
    EXPECT_TRUE(log_lines_only());
    EXPECT_STREQ("miss4", g_sprintf_buf);
    EXPECT_EQ(N(1), N(ga_anim->frame));
    EXPECT_TRUE(want_is());
    GA_END();
}

// GA-3 (F-10): stages 1, 3 and 5: nothing: no briefing, frame 5, the state kept.
UTEST(town, GA_3_other_stages)
{
    SANDBOX_CASE();
    static const int16_t stages[3] = {1, 3, 5};
    for (size_t i = 0; i < COUNT(stages); i++) {
        ASSERT_TRUE(ga_begin("ga3", stages[i]));
        want_take();
        governor_audience(ga_anim);
        EXPECT_FALSE(opened);
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_EQ(N(5), N(ga_anim->frame));
        EXPECT_TRUE(want_is());
        GA_END();
    }
}

// GA-4 (F-10; CP_167 C-4): the walk at stage 4: slots 0-2 used, slot 3 free by sys_x or by sys_y:
// slot 3; slot 3's sys_x 10000h (the high word only: used), slot 4 free: slot 4; all 15 used: slot
// 14 overwritten, 0-13 kept; slot 14 alone free: slot 14.
UTEST(town, GA_4_walk)
{
    SANDBOX_CASE();
    static const struct {
        int used;      // slots 0..used-1 used
        int free_slot; // the slot made free (-1: none)
        int by;        // 0 sys_x, 1 sys_y
        bool high;     // slot 3's sys_x 10000h, slot 4 free
        int want;
    } rows[5] = {{15, 3, 0, false, 3},
                 {15, 3, 1, false, 3},
                 {15, 4, 0, true, 4},
                 {15, -1, 0, false, 14},
                 {15, 14, 0, false, 14}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(ga_begin("ga4", 4));
        for (int k = 0; k < rows[i].used; k++) {
            slot_used(k);
        }
        if (rows[i].high) {
            g_world.game.pois[3].pos.sys_x = 0x10000;
        }
        if (rows[i].free_slot >= 0) {
            MAP_POI *p = &g_world.game.pois[rows[i].free_slot];
            if (rows[i].by == 0) {
                p->pos.sys_x = 0;
            } else {
                p->pos.sys_y = 0;
            }
        }
        want_take();
        ga_run(ga_audience);
        w_world.dgroup.story_stage = 5;
        w_world.dgroup.story_arg = 0;
        w_world.dgroup.story_trigger = 0;
        slot_want(rows[i].want, 312, 10617, "NEOGI MEETING", 14);
        if (!want_is()) {
            fprintf(stderr, "GA-4: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        GA_END();
    }
}

// ======================================================================== CR: COLLECT REWARD

// A reward ready at the dock (planet 3, port 1): reward, active, state 8, mission.prestige; the
// captain's prestige 10.
static MISSION *cr_begin(const char *leaf, int32_t reward, uint8_t active, int16_t prestige)
{
    if (!town_begin(leaf)) {
        return NULL;
    }
    g_world.dgroup.dock_planet = 3;
    g_world.dgroup.dock_port_button = 1;
    MISSION *m = &g_world.game.mission;
    m->reward = reward;
    m->active = active;
    m->state = 8;
    m->pay_planet = 3;
    m->pay_port = 1;
    m->prestige = prestige;
    g_party.crew[0].prestige = 10;
    for (int i = 0; i < 36; i++) {
        m->done[i] = (uint8_t)(i % 3 == 0 ? 1 : 0); // some marked, so the draws avoid them
    }
    return m;
}

// The expected state after the reward: a reference week_mission_pick on copies (the stream's
// draws returned), then the gold, xp, reward, mark, active and prestige.
static int cr_want(int32_t gold, int32_t xp, int8_t prestige)
{
    static World rw;
    static Sf3SceneState rs;
    memcpy(&rw, &g_world, sizeof rw);
    memcpy(&rs, &g_sf3, sizeof rs);
    BorlandRand rr = g_rand;
    week_mission_pick(&rw, &rs, &rr);
    want_take();
    memcpy(w_world.game.mission.done, rw.game.mission.done, sizeof rw.game.mission.done);
    w_sf3.port_ledger.sailor_dice.bonus = rs.port_ledger.sailor_dice.bonus;
    MISSION *m = &w_world.game.mission;
    m->done[m->active - 1] = 7;
    m->active = 0;
    m->reward = 0;
    w_party.crew[0].gold = gold;
    w_party.crew[0].xp = xp;
    w_party.crew[0].prestige = prestige;
    BorlandRand r = {SEED};
    int draws = 0;
    while (r.seed != rr.seed && draws < 64) {
        (void)brand_rand(&r);
        draws++;
    }
    return draws;
}

// CR-1 (F-12): reward 0 with state 8 "HAVEN'T EARNED"; 10000h (the high word) passes to the next
// test; reward 1 with state 7 "HAVEN'T EARNED"; pay_planet not the dock's "WRONG PLANET"; pay_port
// not the button "OTHER PORT,"; nothing else, no draw.
UTEST(town, CR_1_refusals)
{
    SANDBOX_CASE();
    static const struct {
        int32_t reward;
        uint8_t state, pay_planet, pay_port;
        const char *box;
    } rows[5] = {{0, 8, 3, 1, "YOU HAVEN'T EARNED ANY REWARDS."},
                 {0x10000, 8, 4, 1, "THIS IS THE WRONG PLANET FOR THE REWARD."},
                 {1, 7, 3, 1, "YOU HAVEN'T EARNED ANY REWARDS."},
                 {1, 8, 2, 1, "THIS IS THE WRONG PLANET FOR THE REWARD."},
                 {1, 8, 3, 0, "THIS REWARD CAN BE PAYED AT THE OTHER PORT,"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        MISSION *m = cr_begin("cr1", rows[i].reward, 5, 3);
        ASSERT_TRUE(m != NULL);
        m->state = rows[i].state;
        m->pay_planet = rows[i].pay_planet;
        m->pay_port = rows[i].pay_port;
        want_take();
        at_key(1, SC_ENTER);
        hall(4, NULL, 1);
        if (!log_box(rows[i].box) || !want_is()) {
            fprintf(stderr, "CR-1: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }
}

// CR-2's observation at the box's event: the state between the mark and the prestige.
static int32_t cr_gold, cr_xp, cr_reward;
static uint8_t cr_done4, cr_done5, cr_active;
static int8_t cr_prestige;
static bool cr_seen;
static void cr_record(void)
{
    const MISSION *m = &g_world.game.mission;
    cr_gold = g_party.crew[0].gold;
    cr_xp = g_party.crew[0].xp;
    cr_reward = m->reward;
    cr_done4 = m->done[4];
    cr_done5 = m->done[5];
    cr_active = m->active;
    cr_prestige = g_party.crew[0].prestige;
    cr_seen = true;
}

// CR-2 (F-12; GD:PD-48): reward 2500, active 5, gold 1000, xp 500, prestige 10, mission.prestige
// 3: the week's pick as a reference on copies; at the box gold 3500, xp 3000, reward 0, done[4] 7,
// done[5] kept, active 0, prestige still 10; after, prestige 15.
UTEST(town, CR_2_reward)
{
    SANDBOX_CASE();
    MISSION *m = cr_begin("cr2", 2500, 5, 3);
    ASSERT_TRUE(m != NULL);
    g_party.crew[0].xp = 500;
    g_party.crew[0].prestige = 10;
    m->done[5] = 0;
    m->done[4] = 0;
    int draws = cr_want(3500, 3000, 15);
    ASSERT_GE(draws, 1);
    cr_seen = false;
    box_at = "box: WE GLADLY PAY YOU 2500 GOLD, FOR A JOB WELL DONE";
    box_fn = cr_record;
    at_key(1, SC_ENTER);
    hall(4, NULL, 1);
    EXPECT_TRUE(log_box("WE GLADLY PAY YOU 2500 GOLD, FOR A JOB WELL DONE"));
    ASSERT_TRUE(cr_seen);
    EXPECT_EQ(N(3500), N(cr_gold));
    EXPECT_EQ(N(3000), N(cr_xp));
    EXPECT_EQ(N(0), N(cr_reward));
    EXPECT_EQ(N(7), N(cr_done4));
    EXPECT_EQ(N(0), N(cr_done5));
    EXPECT_EQ(N(0), N(cr_active));
    EXPECT_EQ(N(10), N(cr_prestige));
    EXPECT_TRUE(want_is());
    TOWN_END(draws);
}

// CR-3 (F-12, F-14; GD:PD-48, AC-32): active 1 marks done[0], done[1] kept; active 36 (pay_planet
// 2, docked there) marks done[35], pay_planet kept at 2 (the original's mark went there). Then,
// with the mark at r = active - 1 = the stream's first index for SEED, week_mission_pick on SEED
// draws again: the bonus is not r.
UTEST(town, CR_3_marks)
{
    SANDBOX_CASE();
    static const uint8_t actives[2] = {1, 36};
    for (size_t i = 0; i < COUNT(actives); i++) {
        MISSION *m = cr_begin("cr3", 100, actives[i], 0);
        ASSERT_TRUE(m != NULL);
        if (actives[i] == 36) {
            g_world.dgroup.dock_planet = 2;
            m->pay_planet = 2;
        }
        m->done[actives[i] - 1] = 0;
        if (actives[i] < 36) {
            m->done[actives[i]] = 0;
        }
        int draws = cr_want(1100, 200, 12);
        at_key(1, SC_ENTER);
        hall(4, NULL, 1);
        EXPECT_EQ(N(7), N(g_world.game.mission.done[actives[i] - 1]));
        if (actives[i] < 36) {
            EXPECT_EQ(N(0), N(g_world.game.mission.done[actives[i]]));
        } else {
            EXPECT_EQ(N(2), N(g_world.game.mission.pay_planet));
        }
        EXPECT_TRUE(want_is());
        TOWN_END(draws);
    }

    BorlandRand r = {SEED};
    int16_t first = (int16_t)((int32_t)brand_rand(&r) * 36 / 0x8000);
    MISSION *m = cr_begin("cr3b", 100, (uint8_t)(first + 1), 0);
    ASSERT_TRUE(m != NULL);
    memset(m->done, 0, sizeof m->done);
    at_key(1, SC_ENTER);
    hall(4, NULL, 1);
    EXPECT_EQ(N(7), N(m->done[first]));
    g_rand.seed = SEED;
    week_mission_pick(&g_world, &g_sf3, &g_rand);
    EXPECT_NE(N(first), N(g_sf3.port_ledger.sailor_dice.bonus));
    BorlandRand one = {SEED};
    (void)brand_rand(&one);
    EXPECT_NE(N(one.seed), N(g_rand.seed)); // a second draw at least
    g_rand.seed = SEED;
    TOWN_END(0);
}

// CR-4 (F-12, F-17): the prestige + 2 + mission.prestige's low byte, at most 110 (signed byte):
// 100 + 8 and + 9: 110; 99 + 9: 110; 100 + 30: -124 (the byte wraps); 10 - 5: 7; 10 + 0103h: 15.
UTEST(town, CR_4_prestige)
{
    SANDBOX_CASE();
    static const struct {
        int8_t prestige;
        int16_t pt;
        int8_t want;
    } rows[6] = {{100, 8, 110},   {100, 9, 110}, {99, 9, 110},
                 {100, 30, -124}, {10, -5, 7},   {10, 0x0103, 15}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        MISSION *m = cr_begin("cr4", 100, 5, rows[i].pt);
        ASSERT_TRUE(m != NULL);
        g_party.crew[0].prestige = rows[i].prestige;
        at_key(1, SC_ENTER);
        hall(4, NULL, 1);
        if (g_party.crew[0].prestige != rows[i].want) {
            fprintf(stderr, "CR-4: row %zu: %d\n", i, g_party.crew[0].prestige);
            EXPECT_TRUE(false);
        }
        g_rand.seed = SEED;
        TOWN_END(0);
    }
}

// ======================================================================= MQ: the letter of marque

// MQ-1 (F-13): a letter held: "YOU ALREADY HAVE ONE SIR." for gender 0, "MADAME." for 1.
// MQ-2: prestige 100 "WE ARE LOOKING FOR MORE EXPERIENCED CAPTAINS."; 101 on to the price (10000
// with no tax), above the 1000 gold: "YOU CANNOT AFFORD A LETTER OF MARK.".
UTEST(town, MQ_1_2_held_prestige)
{
    SANDBOX_CASE();
    static const struct {
        uint8_t marque, gender;
        int8_t prestige;
        const char *box;
    } rows[4] = {{1, 0, 105, "YOU ALREADY HAVE ONE SIR."},
                 {1, 1, 105, "YOU ALREADY HAVE ONE MADAME."},
                 {0, 0, 100, "WE ARE LOOKING FOR MORE EXPERIENCED CAPTAINS."},
                 {0, 0, 101, "YOU CANNOT AFFORD A LETTER OF MARK."}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("mq1"));
        g_sf3.port_ledger.marque = rows[i].marque;
        g_party.crew[0].gender = rows[i].gender;
        g_party.crew[0].prestige = rows[i].prestige;
        want_take();
        at_key(1, SC_ENTER);
        hall(5, NULL, 1);
        if (!log_box(rows[i].box) || !want_is()) {
            fprintf(stderr, "MQ-1/2: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }
}

// MQ-3 (F-13): taxes air 200, moorage 6, cargo 3: the price 12090; gold 12089 too poor; 12090:
// "A LETTER IS 12090 GP, BUY IT?", OK: marque 1, gold 0; NO nothing. MQ-4 (F-17): moorage and air
// 30000 each: the 16-bit sum -5536, the price -45360: with no gold, OK: marque 1, gold 45360.
UTEST(town, MQ_3_4_price)
{
    SANDBOX_CASE();
    static const struct {
        const char *box;
        const char *prompt;
        int32_t gold, gold_after;
        int16_t air, moorage, cargo;
        uint8_t confirm;
        bool bought;
    } rows[4] = {
        {"YOU CANNOT AFFORD A LETTER OF MARK.", NULL, 12089, 12089, 200, 6, 3, SC_ENTER, false},
        {NULL, "A LETTER IS 12090 GP, BUY IT?", 12090, 0, 200, 6, 3, SC_ENTER, true},
        {NULL, "A LETTER IS 12090 GP, BUY IT?", 12090, 12090, 200, 6, 3, SC_ESC, false},
        {NULL, "A LETTER IS -45360 GP, BUY IT?", 0, 45360, 30000, 30000, 0, SC_ENTER, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(town_begin("mq3"));
        ROL *l = &g_sf3.port_ledger;
        l->air_tax = rows[i].air;
        l->moorage_tax = rows[i].moorage;
        l->cargo_tax = rows[i].cargo;
        g_party.crew[0].prestige = 101;
        g_party.crew[0].gold = rows[i].gold;
        want_take();
        if (rows[i].box != NULL) {
            at_key(1, SC_ENTER);
        } else {
            at_call(1, see_buf);
            at_key(2, rows[i].confirm);
        }
        hall(5, NULL, 1);
        if (rows[i].bought) {
            w_sf3.port_ledger.marque = 1;
        }
        w_party.crew[0].gold = rows[i].gold_after;
        bool ok = log_box(rows[i].box) && want_is();
        if (rows[i].prompt != NULL) {
            ok = ok && seen_n == 1 && is(seen[0], rows[i].prompt);
        }
        if (!ok) {
            fprintf(stderr, "MQ-3/4: row %zu\n", i);
            EXPECT_TRUE(false);
        }
        TOWN_END(0);
    }
}

#else

// ----------------------------------------------- suite town_exit: one process for each case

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

// A reward ready at the dock (planet 0, button 0) with active a: hall_action 4 reaches the mark.
static void exit_reward(uint8_t active)
{
    plain_begin();
    shutdown_init();
    MISSION *m = &g_world.game.mission;
    m->reward = 1;
    m->state = 8;
    m->active = active;
}

// X-1 (F-14; TA-1.0.1.8 AD-17 (c)): active 0: FATAL_PORT "hall_action" before the mark.
UTEST(town_exit, X_1_active_0)
{
    (void)utest_result;
    exit_reward(0);
    mark("X-1");
    hall_action(4, NULL, 1);
    fatal_returned();
}

// X-2: active 37, past done's 36.
UTEST(town_exit, X_2_active_37)
{
    (void)utest_result;
    exit_reward(37);
    mark("X-2");
    hall_action(4, NULL, 1);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_town: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
