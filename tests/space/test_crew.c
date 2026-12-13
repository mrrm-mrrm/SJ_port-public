// [DR-1.0.1 #161] space.crew (TA-1.0.1.6 §4.6, §8, AD-3, AD-6, AD-8; GD-1.0.1 RL-1, RL-4, RL-5,
// PD-68; coding plan CP_161 §4): game/space's crew and ship, crew_census, ship_crew_update,
// ship_speed_update, crew_heal_travel_days, char_level_up and crew_advance_levels (SJ_decomp
// src/sf3/OVL26.c, CODE_0BC5.c, CODE_09FC.c, OVL00.c and SF3's disassembly; docs/game/sf3-ports.md
// "The crew census", docs/game/sf3-combat.md "The crew and the ship", docs/game/sf3-encounters.md
// "Levels on docking"; CP_161 C-1 to C-7's readings written in as literals, from the plan's model
// of the disassembly).
//
// Every case starts from the program image of every module the six touch (begin), in virtual time
// on a fixed clock, with the identity font for every font and a 320 x 200 target current, and a
// current game of its own in the scratch folder (no file unless the case writes it: DEFAULT.CRW,
// DEFAULT.PIM, DEFAULT.PTY through the world codecs). One log holds, in call order, [maintenance
// #389] "box: <text>" for each EV_MESSAGE_BOX ([DR-1.0.1 #247] the hook's record at
// mage_learn_level_spells goes with its stub: CP_247 §4). The rule functions run on a local World,
// PARTY, SHIP and stream, and each such row asserts g_world, g_party and g_rand unchanged. A
// member's expected THAC0 and AC are C4's char_update_thac0 and char_update_ac on a copy; the
// stream is checked by the test's own Borland generator.
//
// Built a second time with SPACE_CREW_EXITS as test_space_crew_exits, whose crew_exit cases end the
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

enum { W = 320, H = 200, SEED = 0x1234, CLS_F = 4, CLS_P = 8, CLS_R = 0x10 };
enum { CLS_C = 1, CLS_M = 0x20, CLS_T = 0x40, REC = CHARACTER_SIZE };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 32, LOG_NAME = 160 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

// [DR-1.0.1 #247] Only log_is reads it now, which the exits build has none of (CP_247 §4).
#ifndef SPACE_CREW_EXITS
static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }
#endif

static void log_add(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

// The subscriber: each message box.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->text != NULL && ev->kind == EV_MESSAGE_BOX) {
        char line[LOG_NAME];
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line);
    }
}

// ------------------------------------------------------------------------------ the start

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

static char cur[PATH_LEN];

// Every module the six touch at its program image, in virtual time at 0 on the fixed clock, the
// identity font, a 320 x 200 target current, the log empty, the stream at SEED,
// and SCRATCH/<leaf> the current game, empty. [maintenance #389]
static void begin(const char *leaf)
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
    files_reset();
    mem_reset();
    mem_test_fail_alloc(0);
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
    snprintf(cur, sizeof cur, "%s/%s", SCRATCH, leaf);
    if (!host_remove_tree(cur) || !host_make_dirs(cur)) {
        exit(98);
    }
    FilesPlaces places = {NULL, cur};
    files_set_places(&places);
    g_rand.seed = SEED;
}

// ------------------------------------------------------------------------------ the files

static bool put(const char *name, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", cur, name);
    return host_save_file(path, data, n);
}

enum { CRW_MAX = 240 };
static uint8_t crw_buf[2 + CRW_MAX * REC + 128];
static size_t crw_n;

// DEFAULT.CRW: the count word, the n records, then tail_n bytes of 0ABh (a partial record).
static bool crw_write(uint16_t count, const CHARACTER *recs, int n, size_t tail_n)
{
    if (n > CRW_MAX || tail_n > 128) {
        return false;
    }
    crw_buf[0] = (uint8_t)(count & 0xFF);
    crw_buf[1] = (uint8_t)(count >> 8);
    for (int i = 0; i < n; i++) {
        world_character_write(&recs[i], crw_buf + 2 + (size_t)i * REC);
    }
    crw_n = 2 + (size_t)n * REC;
    memset(crw_buf + crw_n, 0xAB, tail_n);
    crw_n += tail_n;
    return put("DEFAULT.CRW", crw_buf, crw_n);
}

// A member: class, level, hp (hp_max too), CON 10, the name "M<n>".
static void mk(CHARACTER *c, uint8_t cls, uint8_t level, int16_t hp)
{
    memset(c, 0, sizeof *c);
    c->class_bits = cls;
    c->level = level;
    c->hp = hp;
    c->hp_max = hp;
    c->abilities[3] = 10;
    c->thac0 = 0x77;
    memcpy(c->name, "MEMBER", 7);
}

#ifndef SPACE_CREW_EXITS

// The current game's file name (host's block, freed with host_free), its size in *n.
static uint8_t *load(const char *name, size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", cur, name);
    return host_load_file(path, n);
}

// DEFAULT.PIM: the 10 officers' 16 items, zero.
static bool pim_write(void)
{
    static const uint8_t zero[10 * 16 * ITEM_SIZE] = {0};
    return put("DEFAULT.PIM", zero, sizeof zero);
}

// The two members' codec bytes equal.
static bool char_same(const CHARACTER *a, const CHARACTER *b)
{
    static uint8_t x[REC], y[REC];
    world_character_write(a, x);
    world_character_write(b, y);
    for (size_t i = 0; i < REC; i++) {
        if (x[i] != y[i]) {
            fprintf(stderr, "member differs at +%03zX: %02X, want %02X\n", i, x[i], y[i]);
            return false;
        }
    }
    return true;
}

// The draws from seed from to seed to (-1: none found within 100000).
static int draws(uint32_t from, uint32_t to)
{
    for (int n = 0; n < 100000; n++) {
        if (from == to) {
            return n;
        }
        from = from * 0x015A4E35u + 1u;
    }
    return -1;
}

// An event of type and code into the ring, as the input module queues one: a box's key.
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

// ------------------------------------------------------------------------------ the checks

static World tw, g_world_before;
static PARTY tp, g_party_before;
static uint32_t g_seed_before;
// False once a rule function of ss or lu changed a global; each SS and LU case checks it last.
static bool kept;

// The globals as they are now; globals_kept checks them after a rule function.
static void globals_mark(void)
{
    memcpy(&g_world_before, &g_world, sizeof g_world);
    memcpy(&g_party_before, &g_party, sizeof g_party);
    g_seed_before = g_rand.seed;
}

static bool globals_kept(void)
{
    return memcmp(&g_world_before, &g_world, sizeof g_world) == 0 &&
           memcmp(&g_party_before, &g_party, sizeof g_party) == 0 && g_seed_before == g_rand.seed;
}

static void log_dump(void)
{
    fprintf(stderr, "the log (%zu entries):\n", log_n);
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "  %zu %s\n", i, log_names[i]);
    }
}

static bool log_is(const char *const *w, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = is(log_names[i], w[i]);
    }
    if (!ok) {
        log_dump();
    }
    return ok;
}

// The local World and party zero, then crew_census on them with the globals checked.
static void census_run(int *utest_result)
{
    globals_mark();
    crew_census(&tw, &tp);
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------------- CC: crew_census

// CC-1: officers hp {5, 0, -1, 1, 0, ..., 7} (classes 4, 20h, 40h; DEFAULT.PIM's items zero),
// bows 28 (no), 29 (officer 0), 34 (officer 9, slot 15), 35 (no), 30 on a dead officer (no);
// sailors 12 (a bow 31), 0 (a bow 30: no), -5, 1 (28 and 35: no), then 100 bytes: officers_alive
// 3, crew_alive 5 (hp 1 alive on both sides), the ten officers' hp then 12 and 1, archers 3,
// crew_attack and crew_ac the 16-bit sums / 5, crew_damage 8, sailor_chain 0, the living
// officers' AC and THAC0 C4's, the dead ones untouched, the file unchanged.
UTEST(crew, CC_1_census)
{
    begin("cc1");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    static const int16_t hp[10] = {5, 0, -1, 1, 0, 0, 0, 0, 0, 7};
    for (int i = 0; i < 10; i++) {
        mk(&tp.crew[i], CLS_F, 1, hp[i]);
    }
    tp.crew[3].class_bits = CLS_M;
    tp.crew[9].class_bits = CLS_T;
    tp.crew[0].item_ids[0] = 28;
    tp.crew[0].item_ids[1] = 29;
    tp.crew[9].item_ids[15] = 34;
    tp.crew[3].item_ids[2] = 35;
    tp.crew[1].item_ids[0] = 30;
    tp.crew[2].item_ids[0] = 30;
    CHARACTER s[4];
    mk(&s[0], CLS_F, 1, 12);
    s[0].item_ids[15] = 31;
    s[0].ac_bonus = -2;
    mk(&s[1], CLS_F, 1, 0);
    s[1].item_ids[0] = 30;
    mk(&s[2], CLS_C, 1, -5);
    mk(&s[3], CLS_T, 2, 1);
    s[3].ac_bonus = 3;
    s[3].item_ids[0] = 28;
    s[3].item_ids[15] = 35;
    ASSERT_TRUE(pim_write());
    ASSERT_TRUE(crw_write(4, s, 4, 100));
    size_t before_n = 0;
    uint8_t *before = load("DEFAULT.CRW", &before_n);
    ASSERT_TRUE(before != NULL);
    tw.game.crew_damage = 0x77;
    tw.game.archers = 0x50;
    tw.game.crew_hp[12] = 0x5555;
    tp.sailor_chain = 0x12345678u;
    // The expected members and sums: C4's rules on copies.
    static ITEM none[16];
    CHARACTER want[10];
    int16_t thac0 = 0;
    int16_t ac = 0;
    for (int i = 0; i < 10; i++) {
        want[i] = tp.crew[i];
        if (hp[i] > 0) {
            char_update_ac(&want[i], none);
            char_update_thac0(&want[i]);
            thac0 = (int16_t)(thac0 + want[i].thac0);
            ac = (int16_t)(ac + want[i].ac_bonus);
        }
    }
    for (int i = 0; i < 4; i += 3) {
        CHARACTER c = s[i];
        char_update_thac0(&c);
        thac0 = (int16_t)(thac0 + c.thac0);
        ac = (int16_t)(ac + c.ac_bonus);
    }
    census_run(utest_result);
    EXPECT_EQ(N(3), N(tp.officers_alive));
    EXPECT_EQ(N(5), N(tp.crew_alive));
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(hp[i]), N(tw.game.crew_hp[i]));
        EXPECT_TRUE(char_same(&tp.crew[i], &want[i]));
    }
    EXPECT_EQ(N(0x77), N(tp.crew[1].thac0));
    EXPECT_EQ(N(12), N(tw.game.crew_hp[10]));
    EXPECT_EQ(N(1), N(tw.game.crew_hp[11]));
    EXPECT_EQ(N(0x5555), N(tw.game.crew_hp[12]));
    EXPECT_EQ(N(3), N(tw.game.archers));
    EXPECT_EQ(N(8), N(tw.game.crew_damage));
    EXPECT_EQ(N(thac0 / 5), N(tw.game.crew_attack));
    EXPECT_EQ(N(ac / 5), N(tw.game.crew_ac));
    EXPECT_EQ(N(0), N(tp.sailor_chain));
    // No position, slot or crew_min: all spare.
    EXPECT_EQ(N(5), N(tp.spare_crew));
    EXPECT_EQ(N(0), N(tp.gunners));
    EXPECT_EQ(N(0), N(tp.sailing_crew));
    EXPECT_EQ(N(5), N(tw.game.ship.crew));
    size_t after_n = 0;
    uint8_t *after = load("DEFAULT.CRW", &after_n);
    ASSERT_TRUE(after != NULL);
    EXPECT_EQ(N(before_n), N(after_n));
    EXPECT_EQ(0, memcmp(before, after, before_n));
    host_free(before);
    host_free(after);
    EXPECT_TRUE(log_is(NULL, 0));
}

// CC-1b: the officers dead, sailors' ac_bonus -2, -2, -3: crew_ac -2 (-7 / 3 truncated toward
// zero; -3 were it floored), crew_attack the THAC0 sum / 3.
UTEST(crew, CC_1b_truncation)
{
    begin("cc1b");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    CHARACTER s[3];
    static const int8_t acs[3] = {-2, -2, -3};
    int16_t thac0 = 0;
    for (int i = 0; i < 3; i++) {
        mk(&s[i], CLS_F, (uint8_t)(1 + i), 4);
        s[i].ac_bonus = acs[i];
        CHARACTER c = s[i];
        char_update_thac0(&c);
        thac0 = (int16_t)(thac0 + c.thac0);
    }
    ASSERT_TRUE(crw_write(3, s, 3, 0));
    census_run(utest_result);
    EXPECT_EQ(N(-2), N(tw.game.crew_ac));
    EXPECT_EQ(N(thac0 / 3), N(tw.game.crew_attack));
    EXPECT_EQ(N(0), N(tp.officers_alive));
    EXPECT_EQ(N(3), N(tp.crew_alive));
}

// CC-2: the split. 10 alive (sailors), the weapons {1, 2, 0, ..., 9 at slot 9} with crew {2, 1, 5,
// ..., 3 at 9} (needed 6: slot 2's crew uninstalled), positions filled by the row.
UTEST(crew, CC_2_split)
{
    static const struct {
        int alive, filled;
        uint8_t crew_min;
        int16_t gunners, sailing, spare;
        uint8_t crew;
    } rows[6] = {{10, 3, 1, 6, 1, 0, 7},     // needed = spare - 1
                 {10, 5, 1, 5, 0, 0, 5},     // needed = spare + 1
                 {10, 4, 1, 6, 0, 0, 6},     // needed = spare: either branch
                 {10, 3, 2, 6, 1, 0, 7},     // crew_min = spare + 1
                 {10, 3, 0, 6, 0, 1, 7},     // crew_min = spare - 1
                 {2, 4, 1, -2, 0, 0, 0xFE}}; // a negative spare: crew FEh
    static const uint8_t positions[6] = {1, 0xFF, 0x22, 4, 9, 7};
    for (size_t r = 0; r < COUNT(rows); r++) {
        begin("cc2");
        memset(&tw, 0, sizeof tw);
        memset(&tp, 0, sizeof tp);
        static CHARACTER s[10];
        for (int i = 0; i < rows[r].alive; i++) {
            mk(&s[i], CLS_F, 1, 3);
        }
        ASSERT_TRUE(crw_write(0, s, rows[r].alive, 0));
        for (int i = 0; i < rows[r].filled; i++) {
            tp.crew_positions[5 - i] = positions[i];
        }
        static const int16_t items[10] = {1, 2, 0, 0, 0, 0, 0, 0, 0, 9};
        static const int16_t crews[10] = {2, 1, 5, 0, 0, 0, 0, 0, 0, 3};
        for (int i = 0; i < 10; i++) {
            tw.game.ship.slots[i].item = items[i];
            tw.game.ship.slots[i].crew = crews[i];
        }
        tw.game.ship.crew_min = rows[r].crew_min;
        census_run(utest_result);
        EXPECT_EQ(N(6), N(tp.gunners_needed));
        EXPECT_EQ(N(rows[r].gunners), N(tp.gunners));
        EXPECT_EQ(N(rows[r].sailing), N(tp.sailing_crew));
        EXPECT_EQ(N(rows[r].spare), N(tp.spare_crew));
        EXPECT_EQ(N(rows[r].crew), N(tw.game.ship.crew));
        EXPECT_EQ(N(rows[r].alive), N(tp.crew_alive));
    }
}

// CC-3: 17 sailors with 16 bows each (ids 29-34): 272 archers, the byte 16.
UTEST(crew, CC_3_archers_wrap)
{
    begin("cc3");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    static CHARACTER s[17];
    for (int i = 0; i < 17; i++) {
        mk(&s[i], CLS_F, 1, 2);
        for (int j = 0; j < 16; j++) {
            s[i].item_ids[j] = (int16_t)(29 + (i + j) % 6);
        }
    }
    ASSERT_TRUE(crw_write(17, s, 17, 0));
    census_run(utest_result);
    EXPECT_EQ(N(16), N(tw.game.archers));
}

// CC-4: 110 living sailors (hp 1000 + k) and a dead one among them, the officers dead: the table's
// last word is the 110th's, enemy_crew_hp untouched (GD-1.0.1 PD-68). [DR-1.0.1 #173] The enemy
// crew table is World's (CP_173 §4), and the block's word after crew_hp is weapons[0]'s first
// effect, where an overrun would now land: all three sentinels unchanged.
UTEST(crew, CC_4_full_table)
{
    begin("cc4");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    static CHARACTER s[111];
    for (int i = 0, k = 0; i < 111; i++) {
        if (i == 50) {
            mk(&s[i], CLS_F, 1, 0);
        } else {
            mk(&s[i], CLS_F, 1, (int16_t)(1000 + k));
            k++;
        }
    }
    ASSERT_TRUE(crw_write(111, s, 111, 0));
    tw.enemy_crew_hp[0] = 0x7777; // [DR-1.0.1 #173]
    tw.enemy_crew_hp[1] = 0x6666;
    tw.game.weapons[0].effects[0].unknown_0[0] = 0x55;
    tw.game.weapons[0].effects[0].unknown_0[1] = 0x44;
    census_run(utest_result);
    EXPECT_EQ(N(110), N(tp.crew_alive));
    for (int k = 0; k < 110; k++) {
        EXPECT_EQ(N(1000 + k), N(tw.game.crew_hp[10 + k]));
    }
    EXPECT_EQ(N(1109), N(tw.game.crew_hp[119]));
    EXPECT_EQ(N(0x7777), N(tw.enemy_crew_hp[0]));
    EXPECT_EQ(N(0x6666), N(tw.enemy_crew_hp[1]));
    EXPECT_EQ(N(0x55), N(tw.game.weapons[0].effects[0].unknown_0[0]));
    EXPECT_EQ(N(0x44), N(tw.game.weapons[0].effects[0].unknown_0[1]));
}

// CC-5: the count word 1 with 2 records: both read (the original never reads it).
UTEST(crew, CC_5_count_word)
{
    begin("cc5");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    CHARACTER s[2];
    mk(&s[0], CLS_F, 1, 5);
    mk(&s[1], CLS_F, 1, 6);
    ASSERT_TRUE(crw_write(1, s, 2, 0));
    census_run(utest_result);
    EXPECT_EQ(N(2), N(tp.crew_alive));
    EXPECT_EQ(N(6), N(tw.game.crew_hp[11]));
}

// CC-6: exactly one alive, no fatal (AD-8 (b)'s count 1 side). (a) the officers dead, one sailor
// at hp 1 (L3, ac_bonus -4): crew_alive 1, crew_attack its THAC0, crew_ac -4, crew_hp[10] 1, the
// next word untouched. (b) officer 4 alone at hp 1, the file's one sailor dead: officers_alive 1,
// crew_alive 1, the sums C4's on a copy, crew_hp[4] 1, crew_hp[10] untouched.
UTEST(crew, CC_6_one_alive)
{
    begin("cc6a");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    CHARACTER s[1];
    mk(&s[0], CLS_F, 3, 1);
    s[0].ac_bonus = -4;
    ASSERT_TRUE(crw_write(1, s, 1, 0));
    CHARACTER c = s[0];
    char_update_thac0(&c);
    tw.game.crew_hp[11] = 0x5555;
    census_run(utest_result);
    EXPECT_EQ(N(0), N(tp.officers_alive));
    EXPECT_EQ(N(1), N(tp.crew_alive));
    EXPECT_EQ(N((int8_t)c.thac0), N(tw.game.crew_attack));
    EXPECT_EQ(N(-4), N(tw.game.crew_ac));
    EXPECT_EQ(N(1), N(tw.game.crew_hp[10]));
    EXPECT_EQ(N(0x5555), N(tw.game.crew_hp[11]));
    EXPECT_TRUE(log_is(NULL, 0));

    begin("cc6b");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    for (int i = 0; i < 10; i++) {
        mk(&tp.crew[i], CLS_F, 1, 0);
    }
    tp.crew[4].hp = 1;
    mk(&s[0], CLS_F, 1, 0);
    ASSERT_TRUE(pim_write());
    ASSERT_TRUE(crw_write(1, s, 1, 0));
    static ITEM none[16];
    CHARACTER want = tp.crew[4];
    char_update_ac(&want, none);
    char_update_thac0(&want);
    tw.game.crew_hp[10] = 0x5555;
    census_run(utest_result);
    EXPECT_EQ(N(1), N(tp.officers_alive));
    EXPECT_EQ(N(1), N(tp.crew_alive));
    EXPECT_TRUE(char_same(&tp.crew[4], &want));
    EXPECT_EQ(N((int8_t)want.thac0), N(tw.game.crew_attack));
    EXPECT_EQ(N(want.ac_bonus), N(tw.game.crew_ac));
    EXPECT_EQ(N(1), N(tw.game.crew_hp[4]));
    EXPECT_EQ(N(0x5555), N(tw.game.crew_hp[10]));
    EXPECT_TRUE(log_is(NULL, 0));
}

// [DR-1.0.1 #171] CC-7: a living officer's 16 items alone are walked for bows and his AC comes
// from char_update_ac (TA-1.0.1.6 §4.6, CP_161 C-1): officer 0 alive with a bow id (30) in
// resistance, the field just before item_ids, and none in his items, his stored ac_bonus 9
// against the computed one: archers 0 (the audit's CONST-e7c8400d walks from -1), ac_bonus and
// crew_ac char_update_ac's (DEL-4a008193 keeps 9).
UTEST(crew, CC_7_items_and_ac)
{
    begin("cc7");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    for (int i = 0; i < 10; i++) {
        mk(&tp.crew[i], CLS_F, 1, 0);
    }
    tp.crew[0].hp = 3;
    tp.crew[0].resistance = 30;
    tp.crew[0].ac_bonus = 9;
    ASSERT_TRUE(pim_write());
    ASSERT_TRUE(crw_write(0, NULL, 0, 0));
    static ITEM none[16];
    CHARACTER want = tp.crew[0];
    char_update_ac(&want, none);
    char_update_thac0(&want);
    ASSERT_NE(N(9), N(want.ac_bonus));
    census_run(utest_result);
    EXPECT_EQ(N(1), N(tp.crew_alive));
    EXPECT_EQ(N(0), N(tw.game.archers));
    EXPECT_EQ(N(want.ac_bonus), N(tp.crew[0].ac_bonus));
    EXPECT_EQ(N(want.ac_bonus), N(tw.game.crew_ac));
}

// [DR-1.0.1 #171] CC-8: the gunners needed sum the ten slots alone: no slot installed, and the
// bytes right past slots[9] read as an 11th slot would give it item 1 (unknown_162) and crew 7
// (party's high word at +16A): gunners_needed 0 (the audit's CMP-1f4131f6 reads slots[10]: 7).
UTEST(crew, CC_8_ten_slots)
{
    begin("cc8");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    CHARACTER s[1];
    mk(&s[0], CLS_F, 1, 4);
    ASSERT_TRUE(crw_write(1, s, 1, 0));
    tw.game.ship.unknown_162[0] = 1;
    tw.game.ship.party = 0x00070000u;
    census_run(utest_result);
    EXPECT_EQ(N(1), N(tp.crew_alive));
    EXPECT_EQ(N(0), N(tp.gunners_needed));
    EXPECT_EQ(N(0), N(tp.gunners));
    EXPECT_EQ(N(1), N(tp.spare_crew));
}

// ------------------------------------------------------------------- SC: ship_crew_update

static SHIP ts;

static void sc_base(void)
{
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    memset(&ts, 0, sizeof ts);
    ts.party = 0x36E28B43u;
    ts.crew_min = 20;
}

static void sc_run(int16_t penalty, int *utest_result)
{
    globals_mark();
    ship_crew_update(&tw, &tp, &ts, penalty);
    EXPECT_TRUE(globals_kept());
}

// SC-1: crew_min 20, base 1, penalty 0: sailing 4, 5, 9, 10, 19, 20 give 4, 3, 3, 2, 2, 1.
UTEST(crew, SC_1_sailing)
{
    begin("sc1");
    static const int16_t sailing[6] = {4, 5, 9, 10, 19, 20};
    static const uint8_t want[6] = {4, 3, 3, 2, 2, 1};
    for (size_t i = 0; i < COUNT(sailing); i++) {
        sc_base();
        ts.maneuver_base = 1;
        tp.sailing_crew = sailing[i];
        sc_run(0, utest_result);
        EXPECT_EQ(N(want[i]), N(ts.maneuver));
    }
}

// SC-2: sailing 20: base 2 with penalty 3, 4, -1; base FEh with 3 (8-bit wrap); base 7Fh with 3:
// 82h kept (a signed compare with 5).
UTEST(crew, SC_2_penalty)
{
    begin("sc2");
    static const struct {
        uint8_t base;
        int16_t penalty;
        uint8_t want;
    } rows[5] = {{2, 3, 5}, {2, 4, 5}, {2, -1, 1}, {0xFE, 3, 1}, {0x7F, 3, 0x82}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        sc_base();
        ts.maneuver_base = rows[i].base;
        tp.sailing_crew = 20;
        sc_run(rows[i].penalty, utest_result);
        EXPECT_EQ(N(rows[i].want), N(ts.maneuver));
    }
}

// SC-3: unknown_196 1 or party 0 keep the maneuver (33h); party 00010000h or 0000FFFFh compute it.
UTEST(crew, SC_3_readers)
{
    begin("sc3");
    static const struct {
        uint8_t u196;
        uint32_t party;
        uint8_t want;
    } rows[4] = {{1, 0x36E28B43u, 0x33}, {0, 0, 0x33}, {0, 0x00010000u, 1}, {0, 0x0000FFFFu, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        sc_base();
        ts.maneuver = 0x33;
        ts.maneuver_base = 1;
        ts.unknown_196 = rows[i].u196;
        ts.party = rows[i].party;
        tp.sailing_crew = 20;
        sc_run(0, utest_result);
        EXPECT_EQ(N(rows[i].want), N(ts.maneuver));
    }
}

// SC-4: w's weapon timers (preset 1-10) from w's slots {1, 2, 0, 3, ..., 4 at 9} with crew {2, 1,
// 5, 3, ..., 1} (total 7) and the gunners; the passed ship's other slots never read.
UTEST(crew, SC_4_timers)
{
    begin("sc4");
    static const struct {
        int16_t gunners;
        uint8_t want[10];
    } rows[5] = {{7, {0}},
                 {6, {2, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
                 {5, {2, 60, 0, 0, 0, 0, 0, 0, 0, 0}},
                 {4, {2, 60, 0, 2, 0, 0, 0, 0, 0, 0}},
                 {0, {60, 60, 0, 60, 0, 0, 0, 0, 0, 60}}};
    static const int16_t items[10] = {1, 2, 0, 3, 0, 0, 0, 0, 0, 4};
    static const int16_t crews[10] = {2, 1, 5, 3, 0, 0, 0, 0, 0, 1};
    for (size_t r = 0; r < COUNT(rows); r++) {
        sc_base();
        ts.unknown_196 = 1;
        for (int i = 0; i < 10; i++) {
            tw.game.weapon_timers[i] = (uint8_t)(1 + i);
            tw.game.ship.slots[i].item = items[i];
            tw.game.ship.slots[i].crew = crews[i];
            ts.slots[i].item = 7;
            ts.slots[i].crew = 9;
        }
        tp.gunners = rows[r].gunners;
        sc_run(0, utest_result);
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(N(rows[r].want[i]), N(tw.game.weapon_timers[i]));
        }
    }
}

// SC-5: one weapon of crew 8 and no gunner: 6 rounds, timer 12 (not 60); crew 0101h and 256
// gunners: the word sums 257, the byte counts 1, timer 60.
UTEST(crew, SC_5_rounds_and_bytes)
{
    begin("sc5");
    sc_base();
    ts.unknown_196 = 1;
    tw.game.ship.slots[4].item = 1;
    tw.game.ship.slots[4].crew = 8;
    sc_run(0, utest_result);
    EXPECT_EQ(N(12), N(tw.game.weapon_timers[4]));
    sc_base();
    ts.unknown_196 = 1;
    tw.game.ship.slots[0].item = 1;
    tw.game.ship.slots[0].crew = 0x0101;
    tp.gunners = 256;
    sc_run(0, utest_result);
    EXPECT_EQ(N(60), N(tw.game.weapon_timers[0]));
}

// ------------------------------------------------------------------- SS: ship_speed_update

static BorlandRand trng;

// The speed for party's helmsman's level, the ship's party, helm and penalty, the stream at seed;
// the draws in *n.
static uint8_t ss(uint32_t party, uint8_t helm, uint8_t level, int16_t penalty, uint32_t seed,
                  int *n)
{
    memset(&tp, 0, sizeof tp);
    memset(&ts, 0, sizeof ts);
    ts.party = party;
    ts.helm = helm;
    ts.speed = 0x99;
    tp.position_level[2] = level;
    trng.seed = seed;
    globals_mark();
    ship_speed_update(&tp, &ts, penalty, &trng);
    kept = kept && globals_kept();
    *n = draws(seed, trng.seed);
    return ts.speed;
}

enum { OURS = 0x36E28B43 };

// SS-1: our ship by the helmsman's level: helm 0; 1, 3, 5, 7, 11 at 2, 3, 6, 255; 2, 4 at 1, 2,
// 5, 255; 9; 10; 12: no draw.
UTEST(crew, SS_1_helms)
{
    begin("ss1");
    kept = true;
    int n = 0;
    EXPECT_EQ(N(0), N(ss(OURS, 0, 9, 0, SEED, &n)));
    EXPECT_EQ(N(0), N(n));
    static const uint8_t thirds[5] = {1, 3, 5, 7, 11};
    static const uint8_t l3[4] = {2, 3, 6, 255};
    static const uint8_t w3[4] = {1, 1, 2, 85};
    for (size_t h = 0; h < COUNT(thirds); h++) {
        for (size_t i = 0; i < COUNT(l3); i++) {
            EXPECT_EQ(N(w3[i]), N(ss(OURS, thirds[h], l3[i], 0, SEED, &n)));
            EXPECT_EQ(N(0), N(n));
        }
    }
    static const uint8_t halves[2] = {2, 4};
    static const uint8_t l2[4] = {1, 2, 5, 255};
    static const uint8_t w2[4] = {1, 1, 2, 127};
    for (size_t h = 0; h < COUNT(halves); h++) {
        for (size_t i = 0; i < COUNT(l2); i++) {
            EXPECT_EQ(N(w2[i]), N(ss(OURS, halves[h], l2[i], 0, SEED, &n)));
            EXPECT_EQ(N(0), N(n));
        }
    }
    EXPECT_EQ(N(5), N(ss(OURS, 9, 30, 0, SEED, &n)));
    EXPECT_EQ(N(2), N(ss(OURS, 10, 30, 0, SEED, &n)));
    EXPECT_EQ(N(5), N(ss(OURS, 12, 30, 0, SEED, &n)));
    EXPECT_EQ(N(0), N(n));
    EXPECT_TRUE(kept);
}

// SS-2: the drawn helms 6, 8, 13, 14, B5h, FFh at seeds 1234h (r 8151) and 93 (r 32206): one draw.
UTEST(crew, SS_2_drawn)
{
    begin("ss2");
    kept = true;
    static const uint8_t helms[6] = {6, 8, 13, 14, 0xB5, 0xFF};
    static const uint8_t low[6] = {3, 2, 3, 1, 1, 1};
    static const uint8_t high[6] = {6, 5, 6, 3, 3, 3};
    for (size_t i = 0; i < COUNT(helms); i++) {
        int n = 0;
        EXPECT_EQ(N(low[i]), N(ss(OURS, helms[i], 9, 0, 0x1234, &n)));
        EXPECT_EQ(N(1), N(n));
        EXPECT_EQ(N(high[i]), N(ss(OURS, helms[i], 9, 0, 93, &n)));
        EXPECT_EQ(N(1), N(n));
    }
    EXPECT_TRUE(kept);
}

// SS-3: the penalty's low byte: helm 9 less 3, 5, 6, FFFEh: 2, 0, 0 (-1), 7; helm 2 at 255 less
// FFh: 0 (80h is negative).
UTEST(crew, SS_3_penalty)
{
    begin("ss3");
    kept = true;
    int n = 0;
    static const int16_t pens[4] = {3, 5, 6, -2};
    static const uint8_t want[4] = {2, 0, 0, 7};
    for (size_t i = 0; i < COUNT(pens); i++) {
        EXPECT_EQ(N(want[i]), N(ss(OURS, 9, 1, pens[i], SEED, &n)));
    }
    EXPECT_EQ(N(0), N(ss(OURS, 2, 255, 0xFF, SEED, &n)));
    EXPECT_TRUE(kept);
}

// SS-4: a ship whose party is 0: the penalty 1001h (helm 2), 1009h, 7FFFh (helm 1) carries the
// level, no draw; 1000h, FFFFh and 5 draw it (two draws); seed 1685 (q 80, r 30174: 10) with helm
// 2 and penalty 0 and 3, seed 2443 (q 81, r 30544: 18) likewise, seed 1685 with helm 1.
UTEST(crew, SS_4_enemy)
{
    begin("ss4");
    kept = true;
    int n = 0;
    EXPECT_EQ(N(1), N(ss(0, 2, 99, 0x1001, SEED, &n)));
    EXPECT_EQ(N(0), N(n));
    EXPECT_EQ(N(3), N(ss(0, 1, 99, 0x1009, SEED, &n)));
    EXPECT_EQ(N(85), N(ss(0, 1, 99, 0x7FFF, SEED, &n)));
    EXPECT_EQ(N(0), N(n));
    EXPECT_EQ(N(2), N(ss(0, 1, 99, 0x1000, 0x1234, &n)));
    EXPECT_EQ(N(2), N(n));
    EXPECT_EQ(N(3), N(ss(0, 1, 99, -1, 0x1234, &n)));
    EXPECT_EQ(N(0), N(ss(0, 1, 99, 5, 0x1234, &n)));
    EXPECT_EQ(N(5), N(ss(0, 2, 99, 0, 1685, &n)));
    EXPECT_EQ(N(2), N(n));
    EXPECT_EQ(N(2), N(ss(0, 2, 99, 3, 1685, &n)));
    EXPECT_EQ(N(9), N(ss(0, 2, 99, 0, 2443, &n)));
    EXPECT_EQ(N(6), N(ss(0, 2, 99, 3, 2443, &n)));
    EXPECT_EQ(N(3), N(ss(0, 1, 99, 0, 1685, &n)));
    EXPECT_TRUE(kept);
}

// ------------------------------------------------------------------- HL: crew_heal_travel_days

// A member's conditions and identify_used set (to see them cleared or kept).
static void marks(CHARACTER *c)
{
    c->conditions[0].code = 5;
    c->conditions[9].code = 1;
    c->conditions[9].duration = 2;
    c->identify_used = 7;
}

static void heal_run(int *utest_result)
{
    globals_mark();
    crew_heal_travel_days(&tw, &tp);
    EXPECT_TRUE(globals_kept());
}

// HL-1: the officers, days 3: -10 kept whole; -9 to -6, 5/7 to 7, 5/10 to 8, officer 9's 2/9 to 5,
// the others 0/0 stay 0, each healed one's conditions and identify_used 0; days 0 brings 12/10 to
// 10.
UTEST(crew, HL_1_officers)
{
    begin("hl1");
    CHARACTER s[1];
    mk(&s[0], CLS_F, 1, 1);
    ASSERT_TRUE(crw_write(1, s, 1, 0));
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    static const int16_t hp[10] = {-10, -9, 5, 5, 0, 0, 0, 0, 0, 2};
    static const int16_t max[10] = {5, 5, 7, 10, 0, 0, 0, 0, 0, 9};
    static const int16_t want[10] = {-10, -6, 7, 8, 0, 0, 0, 0, 0, 5};
    for (int i = 0; i < 10; i++) {
        mk(&tp.crew[i], CLS_F, 1, hp[i]);
        tp.crew[i].hp_max = max[i];
        marks(&tp.crew[i]);
    }
    CHARACTER dead = tp.crew[0];
    tw.game.travel_days = 3;
    heal_run(utest_result);
    EXPECT_TRUE(char_same(&tp.crew[0], &dead));
    for (int i = 1; i < 10; i++) {
        EXPECT_EQ(N(want[i]), N(tp.crew[i].hp));
        EXPECT_EQ(N(0), N(tp.crew[i].identify_used));
        EXPECT_EQ(N(0), N(tp.crew[i].conditions[0].code));
        EXPECT_EQ(N(0), N(tp.crew[i].conditions[9].code | tp.crew[i].conditions[9].duration));
    }
    EXPECT_EQ(N(0), N(tw.game.travel_days));
    memset(&tp, 0, sizeof tp);
    mk(&tp.crew[4], CLS_F, 1, 12);
    tp.crew[4].hp_max = 10;
    tw.game.travel_days = 0;
    heal_run(utest_result);
    EXPECT_EQ(N(10), N(tp.crew[4].hp));
}

// HL-2: the crew file, days 3: -10 (byte-identical), -9, 4/5, the last 1/9, each with identify_used
// 7 and conditions; a partial record after: -6, 5, 4, the conditions cleared, identify_used kept,
// the count word and the partial bytes kept, travel_days 0; days -2 brings 4/9 to 2.
UTEST(crew, HL_2_sailors)
{
    begin("hl2");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    CHARACTER s[4];
    static const int16_t hp[4] = {-10, -9, 4, 1};
    static const int16_t max[4] = {5, 5, 5, 9};
    static const int16_t want[4] = {-10, -6, 5, 4};
    for (int i = 0; i < 4; i++) {
        mk(&s[i], CLS_F, 1, hp[i]);
        s[i].hp_max = max[i];
        marks(&s[i]);
    }
    ASSERT_TRUE(crw_write(0x4321, s, 4, 100));
    tw.game.travel_days = 3;
    heal_run(utest_result);
    EXPECT_EQ(N(0), N(tw.game.travel_days));
    size_t n = 0;
    uint8_t *f = load("DEFAULT.CRW", &n);
    ASSERT_TRUE(f != NULL);
    ASSERT_EQ(N(2 + 4 * REC + 100), N(n));
    EXPECT_EQ(N(0x21), N(f[0]));
    EXPECT_EQ(N(0x43), N(f[1]));
    EXPECT_EQ(0, memcmp(f + 2, crw_buf + 2, REC));
    for (int i = 0; i < 4; i++) {
        CHARACTER c;
        world_character_read(f + 2 + (size_t)i * REC, &c);
        CHARACTER w = s[i];
        if (i > 0) {
            w.hp = want[i];
            memset(w.conditions, 0, sizeof w.conditions);
        }
        EXPECT_TRUE(char_same(&c, &w));
        EXPECT_EQ(N(7), N(c.identify_used));
    }
    bool tail = true;
    for (size_t i = 2 + 4 * REC; i < n; i++) {
        tail = tail && f[i] == 0xAB;
    }
    EXPECT_TRUE(tail);
    host_free(f);
    mk(&s[0], CLS_F, 1, 4);
    s[0].hp_max = 9;
    ASSERT_TRUE(crw_write(1, s, 1, 0));
    tw.game.travel_days = -2;
    heal_run(utest_result);
    f = load("DEFAULT.CRW", &n);
    ASSERT_TRUE(f != NULL);
    ASSERT_EQ(N(2 + REC), N(n));
    CHARACTER c;
    world_character_read(f + 2, &c);
    EXPECT_EQ(N(2), N(c.hp));
    host_free(f);
}

// ------------------------------------------- SU, ML: spell_is_unlearnable, mage_learn_level_spells

// [DR-1.0.1 #247] The test's own model of SF3 mage_learn_level_spells (CP_247 F-2, §4), independent
// of src/: its own copies of the three tables (SF3.bin 1042, 1051, 2BFC), the Borland step, a spell
// level's picks (an unlearnable pick drawn again, uncounted), three picks at most.
static const uint8_t m_unlearnable[14] = {1, 2, 9, 15, 16, 28, 29, 30, 33, 48, 50, 60, 65, 67};
static const uint8_t m_per_level[12] = {0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 5};
static const uint8_t m_ranges[10] = {0, 19, 19, 35, 35, 50, 50, 63, 63, 69};
static uint32_t m_seed;

static int32_t m_rand(void)
{
    m_seed = m_seed * 0x015A4E35u + 1u;
    return (int32_t)((m_seed >> 16) & 0x7FFFu);
}

static bool m_is_unlearnable(int32_t spell)
{
    for (size_t i = 0; i < COUNT(m_unlearnable); i++) {
        if (m_unlearnable[i] == spell) {
            return true;
        }
    }
    return false;
}

static void m_learn(uint8_t level, uint8_t *book)
{
    for (int i = 0; i < m_per_level[level]; i++) {
        int32_t lo = m_ranges[2 * i];
        int32_t hi = m_ranges[2 * i + 1];
        bool learned = false;
        for (int tries = 0; tries < 3 && !learned; tries++) {
            int32_t spell = 0;
            do {
                spell = lo + (hi - lo) * m_rand() / 0x8000;
            } while (m_is_unlearnable(spell));
            if ((book[spell / 8] & (1u << (spell % 8))) == 0) {
                book[spell / 8] = (uint8_t)(book[spell / 8] | (1u << (spell % 8)));
                learned = true;
            }
        }
    }
}

// The spell's bit set in c's book.
static void book_set(CHARACTER *c, int spell)
{
    c->mage_spellbook[spell / 8] = (uint8_t)(c->mage_spellbook[spell / 8] | (1u << (spell % 8)));
}

// The spells c's book holds, ascending, into out (at most max); their count.
static int book_list(const CHARACTER *c, int *out, int max)
{
    int n = 0;
    for (int s = 0; s < 72; s++) {
        if ((c->mage_spellbook[s / 8] >> (s % 8) & 1) != 0) {
            if (n < max) {
                out[n] = s;
            }
            n++;
        }
    }
    return n;
}

static Sf3SceneState sf3_before;

// mage_learn_level_spells on c on a local stream at seed: the draws in *n; the globals (g_sf3
// too) and every byte of c but mage_spellbook kept; the book also checked against the model.
static void ml(CHARACTER *c, uint32_t seed, int *n, int *utest_result)
{
    CHARACTER want = *c;
    m_seed = seed;
    m_learn(want.level, want.mage_spellbook);
    CHARACTER before = *c;
    trng.seed = seed;
    globals_mark();
    memcpy(&sf3_before, &g_sf3, sizeof sf3_before);
    mage_learn_level_spells(c, &trng);
    EXPECT_TRUE(globals_kept());
    EXPECT_EQ(0, memcmp(&sf3_before, &g_sf3, sizeof sf3_before));
    *n = draws(seed, trng.seed);
    EXPECT_EQ(N(m_seed), N(trng.seed));
    memcpy(before.mage_spellbook, c->mage_spellbook, sizeof before.mage_spellbook);
    EXPECT_TRUE(char_same(c, &before));
    EXPECT_EQ(0, memcmp(want.mage_spellbook, c->mage_spellbook, sizeof want.mage_spellbook));
}

// c's book is exactly the k spells of want.
static bool book_is(const CHARACTER *c, const int *want, int k)
{
    int got[72];
    int n = book_list(c, got, 72);
    bool ok = n == k;
    for (int i = 0; ok && i < k; i++) {
        ok = got[i] == want[i];
    }
    if (!ok) {
        fprintf(stderr, "book:");
        for (int i = 0; i < n && i < 72; i++) {
            fprintf(stderr, " %d", got[i]);
        }
        fprintf(stderr, "\n");
    }
    return ok;
}

// [DR-1.0.1 #247] SU-1 (CP_247 F-1): the 14 give themselves (1 the first, 67 the last); 0, each
// unlisted neighbour, -1, -32768, 257 (a byte of 1 above 255) and 32767 give 0; no draw, no global.
UTEST(crew, SU_1_unlearnable)
{
    begin("su1");
    globals_mark();
    for (size_t i = 0; i < COUNT(m_unlearnable); i++) {
        EXPECT_EQ(N(m_unlearnable[i]), N(spell_is_unlearnable(m_unlearnable[i])));
    }
    static const int16_t none[] = {0,  3,  8,  10, 14, 17, 27, 31,     32,  34,    47,  49,
                                   51, 59, 61, 64, 66, 68, -1, -32768, 257, 32767, 258, 69};
    for (size_t i = 0; i < COUNT(none); i++) {
        EXPECT_EQ(N(0), N(spell_is_unlearnable(none[i])));
    }
    EXPECT_TRUE(globals_kept());
    EXPECT_TRUE(log_is(NULL, 0));
}

// [DR-1.0.1 #247] ML-1, ML-5 (CP_247 §4): an empty book at seed 2468h, levels 0-11: the spell
// levels 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 5, one new spell in each range below the count and none
// above; at 11 spells 12, 27, 38, 54, 66 in 8 draws (3 redraws).
UTEST(crew, ML_1_levels)
{
    begin("ml1");
    static const int spells[5] = {12, 27, 38, 54, 66};
    static const int count[12] = {0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 5};
    static const int ndraws[12] = {0, 2, 2, 3, 3, 5, 5, 6, 6, 8, 8, 8};
    for (uint8_t lv = 0; lv < 12; lv++) {
        CHARACTER c;
        mk(&c, CLS_M, lv, 5);
        int n = -1;
        ml(&c, 0x2468, &n, utest_result);
        EXPECT_EQ(N(ndraws[lv]), N(n));
        EXPECT_TRUE(book_is(&c, spells, count[lv]));
    }
    EXPECT_TRUE(log_is(NULL, 0));
}

// [DR-1.0.1 #247] ML-2: level 1 at 2468h: 9 drawn (unlearnable, no bit), then 12 learned; 2 draws.
UTEST(crew, ML_2_redraw)
{
    begin("ml2");
    CHARACTER c;
    mk(&c, CLS_M, 1, 5);
    int n = -1;
    ml(&c, 0x2468, &n, utest_result);
    EXPECT_EQ(N(2), N(n));
    static const int want[1] = {12};
    EXPECT_TRUE(book_is(&c, want, 1));
}

// [DR-1.0.1 #247] ML-3 (GD-1.0.1 §13): range 0's 14 learnable spells known but 12, level 1: at 60
// 12 at the first pick (1 draw); at 5 1 redrawn, 18 known, 12 (3 draws, no third pick); at 2 0
// known, 18 known, 12 at the third (3); at 1 0, 0, 6 known: nothing (3). All 14 known at 2468h:
// 9 redrawn, 12, 10 known, 16 redrawn, 3 known: the book unchanged, 5 draws.
UTEST(crew, ML_3_tries)
{
    begin("ml3");
    CHARACTER full;
    mk(&full, CLS_M, 1, 5);
    for (int s = 0; s < 19; s++) {
        if (!m_is_unlearnable(s)) {
            book_set(&full, s);
        }
    }
    CHARACTER but12 = full;
    but12.mage_spellbook[1] = (uint8_t)(but12.mage_spellbook[1] & ~(1u << 4));
    static const struct {
        uint32_t seed;
        int draws;
        bool learned;
    } rows[4] = {{60, 1, true}, {5, 3, true}, {2, 3, true}, {1, 3, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        CHARACTER c = but12;
        int n = -1;
        ml(&c, rows[i].seed, &n, utest_result);
        EXPECT_EQ(N(rows[i].draws), N(n));
        const CHARACTER *w = rows[i].learned ? &full : &but12;
        EXPECT_EQ(0, memcmp(w->mage_spellbook, c.mage_spellbook, sizeof c.mage_spellbook));
    }
    CHARACTER c = full;
    int n = -1;
    ml(&c, 0x2468, &n, utest_result);
    EXPECT_EQ(N(5), N(n));
    EXPECT_EQ(0, memcmp(full.mage_spellbook, c.mage_spellbook, sizeof c.mage_spellbook));
}

// [DR-1.0.1 #247] ML-4: the byte and the bit: level 1 at 1 / 35 / 40 gives spell 0 (byte 0 bit 0)
// / 7 (byte 0 bit 7) / 8 (byte 1 bit 0), 1 draw each; level 9 at 2 / 1 / 5 gives [0, 34, 44, 59,
// 63] / [0, 19, 40, 54, 64] / [18, 32, 44, 58, 68] in 6 / 6 / 10 draws; a book holding spell 1 at
// 35 gives byte 0 82h (an OR, not a store).
UTEST(crew, ML_4_bytes)
{
    begin("ml4");
    static const struct {
        uint32_t seed;
        int byte;
        uint8_t value;
    } ones[3] = {{1, 0, 0x01}, {35, 0, 0x80}, {40, 1, 0x01}};
    for (size_t i = 0; i < COUNT(ones); i++) {
        CHARACTER c;
        mk(&c, CLS_M, 1, 5);
        int n = -1;
        ml(&c, ones[i].seed, &n, utest_result);
        EXPECT_EQ(N(1), N(n));
        EXPECT_EQ(N(ones[i].value), N(c.mage_spellbook[ones[i].byte]));
    }
    static const struct {
        uint32_t seed;
        int draws;
        int spells[5];
    } nines[3] = {
        {2, 6, {0, 34, 44, 59, 63}}, {1, 6, {0, 19, 40, 54, 64}}, {5, 10, {18, 32, 44, 58, 68}}};
    for (size_t i = 0; i < COUNT(nines); i++) {
        CHARACTER c;
        mk(&c, CLS_M, 9, 5);
        int n = -1;
        ml(&c, nines[i].seed, &n, utest_result);
        EXPECT_EQ(N(nines[i].draws), N(n));
        EXPECT_TRUE(book_is(&c, nines[i].spells, 5));
    }
    CHARACTER c;
    mk(&c, CLS_M, 1, 5);
    c.mage_spellbook[0] = 0x02;
    int n = -1;
    ml(&c, 35, &n, utest_result);
    EXPECT_EQ(N(0x82), N(c.mage_spellbook[0]));
}

// ------------------------------------------------------------------- LU: char_level_up

// The level-up of c on a local stream at seed: the result, the draws in *n, the globals kept.
static int16_t lu(CHARACTER *c, uint32_t seed, int *n)
{
    trng.seed = seed;
    globals_mark();
    int16_t r = char_level_up(c, &trng);
    kept = kept && globals_kept();
    *n = draws(seed, trng.seed);
    return r;
}

// want: c risen to level with hp_max and hp_copy, xp and xp_copy, its THAC0 C4's.
static CHARACTER risen(const CHARACTER *c, uint8_t level, int16_t hp_max, int16_t hp_copy,
                       int32_t xp, int32_t xp_copy)
{
    CHARACTER w = *c;
    w.level = level;
    w.hp_max = hp_max;
    w.hp_copy = hp_copy;
    w.xp = xp;
    w.xp_copy = xp_copy;
    char_update_thac0(&w);
    return w;
}

// A member for the level rows: class, level, xp, hp_max (hp_copy the same), CON.
static CHARACTER lu_mk(uint8_t cls, uint8_t level, int32_t xp, int16_t hp_max, uint8_t con)
{
    CHARACTER c;
    mk(&c, cls, level, 3);
    c.xp = xp;
    c.hp_max = hp_max;
    c.hp_copy = hp_max;
    c.abilities[3] = con;
    return c;
}

// LU-1: the caps: a fighter at 11 and a cleric at 10 rise no more (no draw, unchanged); a fighter
// at 10 with 1000000 xp (CON 12) rises to 11, 80 to 83, xp cut to 875296 after 2347 draws; a
// cleric at 9 with 450000 (CON 16) rises to 10, 40 to 44, hp_copy 1 to 44, one draw.
UTEST(crew, LU_1_caps)
{
    begin("lu1");
    kept = true;
    int n = 0;
    CHARACTER c = lu_mk(CLS_F, 11, 2000000, 80, 12);
    CHARACTER w = c;
    EXPECT_EQ(N(0), N(lu(&c, SEED, &n)));
    EXPECT_EQ(N(0), N(n));
    EXPECT_TRUE(char_same(&c, &w));
    c = lu_mk(CLS_C, 10, 900000, 40, 12);
    w = c;
    EXPECT_EQ(N(0), N(lu(&c, SEED, &n)));
    EXPECT_EQ(N(0), N(n));
    EXPECT_TRUE(char_same(&c, &w));
    c = lu_mk(CLS_F, 10, 1000000, 80, 12);
    w = risen(&c, 11, 83, 83, 875296, 875296);
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_EQ(N(2347), N(n));
    EXPECT_TRUE(char_same(&c, &w));
    c = lu_mk(CLS_C, 9, 450000, 40, 16);
    c.hp_copy = 1;
    c.xp_copy = 450000;
    w = risen(&c, 10, 44, 44, 450000, 450000);
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_EQ(N(1), N(n));
    EXPECT_TRUE(char_same(&c, &w));
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_TRUE(kept);
}

// LU-2: xp one short of level 2 (1999): 0, no draw; a fighter at 2 with 4000 (level 3 exactly):
// 3, + 3, xp kept.
UTEST(crew, LU_2_threshold)
{
    begin("lu2");
    kept = true;
    int n = 0;
    CHARACTER c = lu_mk(CLS_F, 1, 1999, 10, 10);
    CHARACTER w = c;
    EXPECT_EQ(N(0), N(lu(&c, SEED, &n)));
    EXPECT_EQ(N(0), N(n));
    EXPECT_TRUE(char_same(&c, &w));
    c = lu_mk(CLS_F, 2, 4000, 10, 10);
    w = risen(&c, 3, 13, 13, 4000, 4000);
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_TRUE(char_same(&c, &w));
    EXPECT_TRUE(kept);
}

// LU-3: the die by class at seed 93 (r 32206) and 1234h (r 8151), CON 10: fighter, paladin and
// ranger d10, cleric d8, mage d4, thief d6. [DR-1.0.1 #247] The mage's spell after the die (CP_247
// LU-3): spell 7 at 93, 6 at 1234h, 2 draws, no hook entry.
UTEST(crew, LU_3_dice)
{
    begin("lu3");
    kept = true;
    static const struct {
        uint8_t cls;
        int32_t xp;
        int16_t at93, at1234;
        uint8_t spell93, spell1234;
    } rows[6] = {{CLS_F, 2000, 10, 3, 0, 0}, {CLS_P, 2250, 10, 3, 0, 0}, {CLS_R, 2250, 10, 3, 0, 0},
                 {CLS_C, 1500, 8, 2, 0, 0},  {CLS_M, 2500, 4, 1, 7, 6},  {CLS_T, 1250, 6, 2, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        static const uint32_t seeds[2] = {93, 0x1234};
        for (int s = 0; s < 2; s++) {
            log_n = 0;
            int n = 0;
            CHARACTER c = lu_mk(rows[i].cls, 1, rows[i].xp, 10, 10);
            int16_t gain = s == 0 ? rows[i].at93 : rows[i].at1234;
            CHARACTER w =
                risen(&c, 2, (int16_t)(10 + gain), (int16_t)(10 + gain), rows[i].xp, rows[i].xp);
            // [DR-1.0.1 #247]
            if (rows[i].cls == CLS_M) {
                book_set(&w, s == 0 ? rows[i].spell93 : rows[i].spell1234);
            }
            EXPECT_EQ(N(1), N(lu(&c, seeds[s], &n)));
            EXPECT_EQ(N(rows[i].cls == CLS_M ? 2 : 1), N(n));
            EXPECT_TRUE(char_same(&c, &w));
            EXPECT_TRUE(log_is(NULL, 0));
        }
    }
    EXPECT_TRUE(kept);
}

// LU-4: CON (GD-1.0.1 RL-5): a fighter at seed 93 (d10 10) with CON 15, 16, 17, 18, 19 gains 11,
// 12, 13 (+1 above 16), 21, 31; at 1234h a mage CON 18 at 3 (8 to 19), a paladin CON 19 at 2 (15
// to 39), a ranger CON 18 at 4 (30 to 44); a thief CON 1 (4 to 3, hp_copy 4 kept); CON 0 the roll.
// [DR-1.0.1 #247] The mage learns spells 6 and 23 in 3 draws (CP_247 LU-4).
UTEST(crew, LU_4_con)
{
    begin("lu4");
    kept = true;
    int n = 0;
    static const uint8_t cons[5] = {15, 16, 17, 18, 19};
    static const int16_t gains[5] = {11, 12, 13, 21, 31};
    for (size_t i = 0; i < COUNT(cons); i++) {
        CHARACTER c = lu_mk(CLS_F, 1, 2000, 10, cons[i]);
        CHARACTER w = risen(&c, 2, (int16_t)(10 + gains[i]), (int16_t)(10 + gains[i]), 2000, 2000);
        EXPECT_EQ(N(1), N(lu(&c, 93, &n)));
        EXPECT_TRUE(char_same(&c, &w));
    }
    CHARACTER c = lu_mk(CLS_M, 3, 10000, 8, 18);
    c.xp_copy = 20000;
    CHARACTER w = risen(&c, 4, 19, 19, 10000, 20000);
    book_set(&w, 6);
    book_set(&w, 23);
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_EQ(N(3), N(n));
    EXPECT_TRUE(char_same(&c, &w));
    c = lu_mk(CLS_P, 2, 4500, 15, 19);
    w = risen(&c, 3, 39, 39, 4500, 4500);
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_TRUE(char_same(&c, &w));
    c = lu_mk(CLS_R, 4, 18000, 30, 18);
    w = risen(&c, 5, 44, 44, 18000, 18000);
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_TRUE(char_same(&c, &w));
    c = lu_mk(CLS_T, 1, 1250, 4, 1);
    c.xp_copy = 1249;
    w = risen(&c, 2, 3, 4, 1250, 1250);
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_TRUE(char_same(&c, &w));
    c = lu_mk(CLS_F, 1, 2000, 10, 0);
    w = risen(&c, 2, 13, 13, 2000, 2000);
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_TRUE(char_same(&c, &w));
    EXPECT_TRUE(kept);
}

// LU-5: the xp cut and the copies at 1234h: a fighter at 1 with 4000 (CON 10, hp_max 10, hp_copy
// 20, xp_copy 0) rises to 2, 13, hp_copy 20 kept, xp (2108 + 4716) / 2 = 3412 after 3 and 6 steps,
// 10 draws; one with 2000 (CON 17, 10, hp_copy 3) keeps 2000, 16, hp_copy 16, xp_copy 2000 (equal)
// and 9999 (kept), one draw.
UTEST(crew, LU_5_cut)
{
    begin("lu5");
    kept = true;
    int n = 0;
    CHARACTER c = lu_mk(CLS_F, 1, 4000, 10, 10);
    c.hp_copy = 20;
    CHARACTER w = risen(&c, 2, 13, 20, 3412, 3412);
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_EQ(N(10), N(n));
    EXPECT_TRUE(char_same(&c, &w));
    static const int32_t copies[2] = {2000, 9999};
    for (int i = 0; i < 2; i++) {
        c = lu_mk(CLS_F, 1, 2000, 10, 17);
        c.hp_copy = 3;
        c.xp_copy = copies[i];
        w = risen(&c, 2, 16, 16, 2000, copies[i]);
        EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
        EXPECT_EQ(N(1), N(n));
        EXPECT_TRUE(char_same(&c, &w));
    }
    EXPECT_TRUE(kept);
}

// LU-6: the current hit points stay and the THAC0 is C4's at the new level (a priest's table,
// which improves from 3 to 4).
UTEST(crew, LU_6_thac0_hp)
{
    begin("lu6");
    kept = true;
    int n = 0;
    CHARACTER c = lu_mk(CLS_C, 3, 6000, 20, 10);
    c.hp = 5;
    CHARACTER at4 = c;
    at4.level = 4;
    char_update_thac0(&at4);
    CHARACTER at3 = c;
    char_update_thac0(&at3);
    ASSERT_NE(N(at3.thac0), N(at4.thac0));
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_EQ(N(5), N(c.hp));
    EXPECT_EQ(N(at4.thac0), N(c.thac0));
    EXPECT_TRUE(kept);
}

// [DR-1.0.1 #247] LU-7 (CP_247 §4): a mage at 1 with 6000 xp (CON 10, hp_max 10) at 1234h rises
// to 2: the d4, then its spell, then the cut's steps, as the test's model draws them with C4's
// level_for_experience; the stream ends where the model's does.
UTEST(crew, LU_7_mage_cut)
{
    begin("lu7");
    kept = true;
    CHARACTER c = lu_mk(CLS_M, 1, 6000, 10, 10);
    ASSERT_TRUE(level_for_experience(CLS_M, 6000) > 2);
    CHARACTER w = c;
    m_seed = 0x1234;
    int32_t die = 4 * m_rand() / 0x8000 + 1;
    w.level = 2;
    m_learn(2, w.mage_spellbook);
    int32_t sums[2] = {0, 0};
    for (int k = 0; k < 2; k++) {
        while (level_for_experience(CLS_M, sums[k]) < 2 + k) {
            sums[k] += 500 * m_rand() / 0x8000 + 500;
        }
    }
    int32_t xp = (sums[0] + sums[1]) / 2;
    ASSERT_NE(N(6000), N(xp));
    CHARACTER want = risen(&w, 2, (int16_t)(10 + die), (int16_t)(10 + die), xp, xp);
    int n = 0;
    EXPECT_EQ(N(1), N(lu(&c, 0x1234, &n)));
    EXPECT_EQ(N(draws(0x1234, m_seed)), N(n));
    EXPECT_TRUE(char_same(&c, &want));
    int spells[72];
    EXPECT_EQ(N(1), N(book_list(&c, spells, 72)));
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_TRUE(kept);
}

// ------------------------------------------------------------------- AL: crew_advance_levels

// The officers fighters at 1 (xp 0, CON 10) with crew_hp hp[i], named "OFFICER<i>".
static void officers(const int16_t *hp)
{
    for (int i = 0; i < 10; i++) {
        mk(&g_party.crew[i], CLS_F, 1, 50);
        snprintf(g_party.crew[i].name, sizeof g_party.crew[i].name, "OFFICER%d", i);
        g_world.game.crew_hp[i] = hp[i];
    }
}

// DEFAULT.PTY equals world_party_write(&g_party).
static bool pty_is_party(void)
{
    size_t n = 0;
    uint8_t *f = load("DEFAULT.PTY", &n);
    static uint8_t want[PARTY_SIZE];
    world_party_write(&g_party, want);
    bool ok = f != NULL && n == PARTY_SIZE && memcmp(f, want, PARTY_SIZE) == 0;
    host_free(f);
    return ok;
}

// AL-1: the sailors at 1234h: [0] dead (L1, 4000) untouched, no draw; [1] (L1, 4000) to L2, + 3, xp
// 3412 (draws 1-10); [2] (L1, 0) not due; the last [3] (L2, 4099) to L3, + 10 (draw 11: 31706), no
// cut; [0] and [2] byte-identical; one box; the pool 34 + 40 = 74: the captain + 37, officers 1-9 +
// 18; the officers dead (crew_hp 0): no call; DEFAULT.PTY written.
UTEST(crew, AL_1_sailors)
{
    begin("al1");
    static const int16_t hp[10] = {0};
    officers(hp);
    for (int i = 0; i < 10; i++) {
        g_party.crew[i].xp = 1000 + i;
    }
    CHARACTER s[4];
    mk(&s[0], CLS_F, 1, 0);
    s[0].xp = 4000;
    mk(&s[1], CLS_F, 1, 1);
    s[1].xp = 4000;
    mk(&s[2], CLS_F, 1, 5);
    mk(&s[3], CLS_F, 2, 2);
    s[3].xp = 4099;
    ASSERT_TRUE(crw_write(4, s, 4, 0));
    queue(6, 0x0D);
    crew_advance_levels();
    static const char *const boxes[1] = {"box: 2 CREW GAIN A LEVEL."};
    EXPECT_TRUE(log_is(boxes, 1));
    EXPECT_EQ(N(11), N(draws(SEED, g_rand.seed)));
    size_t n = 0;
    uint8_t *f = load("DEFAULT.CRW", &n);
    ASSERT_TRUE(f != NULL);
    ASSERT_EQ(N(2 + 4 * REC), N(n));
    EXPECT_EQ(0, memcmp(f + 2, crw_buf + 2, REC));
    EXPECT_EQ(0, memcmp(f + 2 + 2 * REC, crw_buf + 2 + 2 * REC, REC));
    CHARACTER c;
    world_character_read(f + 2 + REC, &c);
    CHARACTER w = risen(&s[1], 2, 4, 4, 3412, 3412);
    EXPECT_TRUE(char_same(&c, &w));
    world_character_read(f + 2 + 3 * REC, &c);
    w = risen(&s[3], 3, 12, 12, 4099, 4099);
    EXPECT_TRUE(char_same(&c, &w));
    host_free(f);
    EXPECT_EQ(N(1000 + 37), N(g_party.crew[0].xp));
    for (int i = 1; i < 10; i++) {
        EXPECT_EQ(N(1000 + i + 18), N(g_party.crew[i].xp));
        EXPECT_EQ(N(0), N(g_party.crew[i].hp));
        EXPECT_EQ(N(1), N(g_party.crew[i].level));
    }
    EXPECT_TRUE(pty_is_party());
}

// AL-2: one sailor (L1, 2399) to L2: the pool 23: the captain + 11, officers + 5 (both truncated).
UTEST(crew, AL_2_pool)
{
    begin("al2");
    static const int16_t hp[10] = {0};
    officers(hp);
    CHARACTER s[1];
    mk(&s[0], CLS_F, 1, 4);
    s[0].xp = 2399;
    ASSERT_TRUE(crw_write(1, s, 1, 0));
    queue(6, 0x0D);
    crew_advance_levels();
    EXPECT_EQ(N(11), N(g_party.crew[0].xp));
    EXPECT_EQ(N(5), N(g_party.crew[1].xp));
    EXPECT_EQ(N(5), N(g_party.crew[9].xp));
    static const char *const boxes[1] = {"box: 1 CREW GAIN A LEVEL."};
    EXPECT_TRUE(log_is(boxes, 1));
}

// AL-3: the officers' hit points from crew_hp {6, 0, 4, 0, ..., 1}: the dead stay 0 with no call;
// the captain (xp 2000) and officer 9 (xp 2000, hp 1: alive) rise, officer 2 (xp 0) not; the boxes
// name them, 26 bytes without a NUL, the captain's first and officer 9's last; DEFAULT.PTY the
// party.
UTEST(crew, AL_3_officers)
{
    begin("al3");
    static const int16_t hp[10] = {6, 0, 4, 0, 0, 0, 0, 0, 0, 1};
    officers(hp);
    memcpy(g_party.crew[0].name, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 26);
    memcpy(g_party.crew[9].name, "ZYXWVUTSRQPONMLKJIHGFEDCBA", 26);
    g_party.crew[0].xp = 2000;
    g_party.crew[9].xp = 2000;
    ASSERT_TRUE(crw_write(0, NULL, 0, 0));
    queue(6, 0x0D);
    queue(6, 0x0D);
    crew_advance_levels();
    static const char *const boxes[2] = {"box: ABCDEFGHIJKLMNOPQRSTUVWXYZ, YOU GAIN A LEVEL!",
                                         "box: ZYXWVUTSRQPONMLKJIHGFEDCBA, GAINS A LEVEL!"};
    EXPECT_TRUE(log_is(boxes, 2));
    EXPECT_EQ(N(2), N(draws(SEED, g_rand.seed)));
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(hp[i]), N(g_party.crew[i].hp));
    }
    EXPECT_EQ(N(2), N(g_party.crew[0].level));
    EXPECT_EQ(N(53), N(g_party.crew[0].hp_max));
    EXPECT_EQ(N(1), N(g_party.crew[2].level));
    EXPECT_EQ(N(2), N(g_party.crew[9].level));
    EXPECT_EQ(N(54), N(g_party.crew[9].hp_max));
    EXPECT_TRUE(pty_is_party());
}

// AL-5: nobody due: no box, the xp kept, no draw; DEFAULT.CRW's record rewritten as it was.
UTEST(crew, AL_5_nobody)
{
    begin("al5");
    static const int16_t hp[10] = {5, 5, 5, 5, 5, 5, 5, 5, 5, 5};
    officers(hp);
    CHARACTER s[1];
    mk(&s[0], CLS_F, 1, 3);
    ASSERT_TRUE(crw_write(1, s, 1, 0));
    crew_advance_levels();
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(0), N(g_party.crew[i].xp));
    }
    EXPECT_TRUE(pty_is_party());
}

// [DR-1.0.1 #171] AL-7: only an officer whose hit points are above 0 can rise (TA-1.0.1.6 §4.6):
// officer 4 dead at 0 with xp 2000 (AL-3's rising xp): no box, no draw, level 1 (the audit's
// CMP-cce20e70 and CONST-eaac5fe0 take 0 as alive). An Enter is queued so that a wrong box ends.
UTEST(crew, AL_7_dead_at_zero)
{
    begin("al7");
    static const int16_t hp[10] = {0};
    officers(hp);
    g_party.crew[4].xp = 2000;
    ASSERT_TRUE(crw_write(0, NULL, 0, 0));
    queue(6, 0x0D);
    crew_advance_levels();
    EXPECT_TRUE(log_is(NULL, 0));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_EQ(N(1), N(g_party.crew[4].level));
    EXPECT_EQ(N(0), N(g_party.crew[4].hp));
    EXPECT_TRUE(pty_is_party());
}

// [DR-1.0.1 #171] AL-8: the officers' level box is centred, unmoved: the captain (xp 2000, alive)
// rises, and at the first wait of his box the dispatcher's bounds are its OK button at (144, 100),
// C3 gui_box_open's (159 - half + dx) + half - 0Fh and (99 - 16h + dy) + 17h for dx = dy = 0 (the
// audit's CONST-58ee1521); the observer then presses Enter (at its third call: CP_171 §4).
static int16_t al8_bounds[2];
static bool al8_pushed;
static int al8_calls;

static void al8_seen(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    // The first wait is the box's own present, before its dispatcher reset; the third is the
    // box's frame.
    if (al8_pushed || ++al8_calls < 3) {
        return;
    }
    al8_pushed = true;
    al8_bounds[0] = g_gui_bounds_x1;
    al8_bounds[1] = g_gui_bounds_y1;
    HostInput make = {HOST_KEY, 0x1C, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, 0x1C, false, false, 0, 0, 0, 0};
    (void)host_push_input(&make);
    (void)host_push_input(&brk);
}

UTEST(crew, AL_8_box_centred)
{
    begin("al8");
    static const int16_t hp[10] = {6};
    officers(hp);
    g_party.crew[0].xp = 2000;
    ASSERT_TRUE(crw_write(0, NULL, 0, 0));
    al8_pushed = false;
    al8_calls = 0;
    al8_bounds[0] = al8_bounds[1] = -1;
    host_use_virtual_time(&clock_1993, al8_seen, NULL);
    crew_advance_levels();
    host_use_virtual_time(&clock_1993, NULL, NULL);
    ASSERT_TRUE(al8_pushed);
    EXPECT_EQ(N(1), N(log_n));
    EXPECT_EQ(N(2), N(g_party.crew[0].level));
    EXPECT_EQ(N(144), N(al8_bounds[0]));
    EXPECT_EQ(N(100), N(al8_bounds[1]));
}

// AL-6: GD-1.0.1 RL-1, §13: the captain and the helmsman (officer 2) rise, the bridge's levels and
// THAC0 stay, and ship_speed_update after gives the old speed.
UTEST(crew, AL_6_bridge_kept)
{
    begin("al6");
    static const int16_t hp[10] = {7, 0, 7, 0, 0, 0, 0, 0, 0, 0};
    officers(hp);
    g_party.crew[0].xp = 2000;
    g_party.crew[2].xp = 2000;
    static const uint8_t ids[6] = {1, 0, 3, 0, 0, 0};
    for (int i = 0; i < 6; i++) {
        g_party.crew_positions[i] = ids[i];
        g_party.position_level[i] = 1;
        g_party.position_thac0[i] = 20;
    }
    g_party.position_level[2] = 6;
    ASSERT_TRUE(crw_write(0, NULL, 0, 0));
    queue(6, 0x0D);
    queue(6, 0x0D);
    crew_advance_levels();
    EXPECT_EQ(N(2), N(g_party.crew[0].level));
    EXPECT_EQ(N(2), N(g_party.crew[2].level));
    EXPECT_EQ(N(6), N(g_party.position_level[2]));
    EXPECT_EQ(N(1), N(g_party.position_level[0]));
    EXPECT_EQ(N(20), N(g_party.position_thac0[0]));
    EXPECT_EQ(N(20), N(g_party.position_thac0[2]));
    SHIP *ship = &g_world.game.ship;
    ship->party = OURS;
    ship->helm = 1;
    ship_speed_update(&g_party, ship, 0, &g_rand);
    EXPECT_EQ(N(2), N(ship->speed));
}

// [DR-1.0.1 #247] AL-9 (GD-1.0.1 RL-5, TA-1.0.1 §13 Table A; CP_247 §4): crew_advance_levels at
// 1234h with sailor 0 a fighter CON 18 (L1, 2000, hp_max 10), sailor 1 a mage CON 19 (L1, 2500,
// 10), the captain a mage CON 18 (xp 2500, hp 50) and officer 1 a fighter CON 19 (xp 1989, hp 50):
// the sailors to 24 (d10 3 + 10 + 1) and 32 (d4 2 + 20, spell 5); the pool 45: the captain 2522
// to L2, 63 (d4 3 + 10, spell 11), officer 1 2000 to L2, 80 (d10 9 + 20 + 1); 6 draws; three
// boxes; DEFAULT.CRW and DEFAULT.PTY hold them.
UTEST(crew, AL_9_con_18_19)
{
    begin("al9");
    static const int16_t hp[10] = {50, 50};
    officers(hp);
    g_party.crew[0].class_bits = CLS_M;
    g_party.crew[0].abilities[3] = 18;
    g_party.crew[0].xp = 2500;
    g_party.crew[1].abilities[3] = 19;
    g_party.crew[1].xp = 1989;
    CHARACTER s[2];
    mk(&s[0], CLS_F, 1, 10);
    s[0].abilities[3] = 18;
    s[0].xp = 2000;
    mk(&s[1], CLS_M, 1, 10);
    s[1].abilities[3] = 19;
    s[1].xp = 2500;
    ASSERT_TRUE(crw_write(2, s, 2, 0));
    queue(6, 0x0D);
    queue(6, 0x0D);
    queue(6, 0x0D);
    crew_advance_levels();
    static const char *const boxes[3] = {"box: 2 CREW GAIN A LEVEL.",
                                         "box: OFFICER0, YOU GAIN A LEVEL!",
                                         "box: OFFICER1, GAINS A LEVEL!"};
    EXPECT_TRUE(log_is(boxes, 3));
    EXPECT_EQ(N(6), N(draws(SEED, g_rand.seed)));
    size_t n = 0;
    uint8_t *f = load("DEFAULT.CRW", &n);
    ASSERT_TRUE(f != NULL);
    ASSERT_EQ(N(2 + 2 * REC), N(n));
    CHARACTER c;
    world_character_read(f + 2, &c);
    CHARACTER w = risen(&s[0], 2, 24, 24, 2000, 2000);
    EXPECT_TRUE(char_same(&c, &w));
    world_character_read(f + 2 + REC, &c);
    w = risen(&s[1], 2, 32, 32, 2500, 2500);
    book_set(&w, 5);
    EXPECT_TRUE(char_same(&c, &w));
    host_free(f);
    const CHARACTER *cap = &g_party.crew[0];
    EXPECT_EQ(N(2), N(cap->level));
    EXPECT_EQ(N(2522), N(cap->xp));
    EXPECT_EQ(N(63), N(cap->hp_max));
    static const int cap_spells[1] = {11};
    EXPECT_TRUE(book_is(cap, cap_spells, 1));
    const CHARACTER *o1 = &g_party.crew[1];
    EXPECT_EQ(N(2), N(o1->level));
    EXPECT_EQ(N(2000), N(o1->xp));
    EXPECT_EQ(N(80), N(o1->hp_max));
    EXPECT_TRUE(book_is(o1, NULL, 0));
    EXPECT_TRUE(pty_is_party());
}

#else

// ---------------------------------------------------- suite crew_exit: one process for each case

// Each case ends the process in its call: CTest checks the exit code 1, the marker and the fatal
// on stderr and no "returned" (tests/CMakeLists.txt). 98 means a broken fixture.

static World xw;
static PARTY xp;

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// X-1: the census without DEFAULT.CRW.
UTEST(crew_exit, X_1_census_no_crw)
{
    (void)utest_result;
    begin("x1");
    marker("X-1");
    crew_census(&xw, &xp);
    returned();
}

// X-2: the census with nobody alive (an officer at 0, a sailor at -1).
UTEST(crew_exit, X_2_census_nobody)
{
    (void)utest_result;
    begin("x2");
    CHARACTER s[1];
    mk(&s[0], CLS_F, 1, -1);
    if (!crw_write(1, s, 1, 0)) {
        exit(98);
    }
    marker("X-2");
    crew_census(&xw, &xp);
    returned();
}

// X-3: the census's items block refused: error_exit(30h).
UTEST(crew_exit, X_3_census_block)
{
    (void)utest_result;
    begin("x3");
    mem_test_fail_alloc(1);
    marker("X-3");
    crew_census(&xw, &xp);
    returned();
}

// X-4: a 111th living sailor (GD-1.0.1 PD-68).
UTEST(crew_exit, X_4_census_111)
{
    (void)utest_result;
    begin("x4");
    static CHARACTER s[111];
    for (int i = 0; i < 111; i++) {
        mk(&s[i], CLS_F, 1, 1);
    }
    if (!crw_write(111, s, 111, 0)) {
        exit(98);
    }
    marker("X-4");
    crew_census(&xw, &xp);
    returned();
}

// X-5: the healing without DEFAULT.CRW.
UTEST(crew_exit, X_5_heal_no_crw)
{
    (void)utest_result;
    begin("x5");
    marker("X-5");
    crew_heal_travel_days(&xw, &xp);
    returned();
}

// X-6: the levels without DEFAULT.CRW.
UTEST(crew_exit, X_6_advance_no_crw)
{
    (void)utest_result;
    begin("x6");
    marker("X-6");
    crew_advance_levels();
    returned();
}

// X-7, X-8: a class outside the six (3, 0): level_for_experience's fatal before any write.
static void class_case(const char *id, uint8_t cls)
{
    begin("x7");
    CHARACTER c;
    mk(&c, cls, 1, 5);
    c.xp = 5000;
    marker(id);
    (void)char_level_up(&c, &g_rand);
    returned();
}

UTEST(crew_exit, X_7_class_3)
{
    (void)utest_result;
    class_case("X-7", 3);
}

UTEST(crew_exit, X_8_class_0)
{
    (void)utest_result;
    class_case("X-8", 0);
}

// X-9, X-10: CON 20 and FFh, past g_con_hp_bonus (TA-1.0.1.6 AD-8 (e)).
static void con_case(const char *id, uint8_t con)
{
    begin("x9");
    CHARACTER c;
    mk(&c, CLS_F, 1, 5);
    c.xp = 2000;
    c.abilities[3] = con;
    marker(id);
    (void)char_level_up(&c, &g_rand);
    returned();
}

UTEST(crew_exit, X_9_con_20)
{
    (void)utest_result;
    con_case("X-9", 20);
}

UTEST(crew_exit, X_10_con_ff)
{
    (void)utest_result;
    con_case("X-10", 0xFF);
}

// [DR-1.0.1 #171] X-11: the census without DEFAULT.CRW and an officer alive: the open's own
// FATAL_PORT (the audit's DEL-4223b73d; X-1's officers are all dead, so the count's fatal after
// gave the same text).
UTEST(crew_exit, X_11_census_no_crw_alive)
{
    (void)utest_result;
    begin("x11");
    static const uint8_t pim[10 * 16 * ITEM_SIZE] = {0};
    if (!put("DEFAULT.PIM", pim, sizeof pim)) {
        exit(98);
    }
    memset(&xp, 0, sizeof xp);
    mk(&xp.crew[0], CLS_F, 1, 5);
    marker("X-11");
    crew_census(&xw, &xp);
    returned();
}

// [DR-1.0.1 #247] X-12: mage_learn_level_spells at level 12, past g_spells_per_level: FATAL_PORT
// before the read and any draw (TA-1.0.1.8 AD-17 (c); CP_247 F-5).
UTEST(crew_exit, X_12_spells_level_12)
{
    (void)utest_result;
    begin("x12");
    CHARACTER c;
    mk(&c, CLS_M, 12, 5);
    marker("X-12");
    mage_learn_level_spells(&c, &g_rand);
    returned();
}

#endif

UTEST_STATE();

// SDL's dummy video driver keeps every fatal's box on stderr (tests/CMakeLists.txt sets it).
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "space.crew needs SDL_VIDEO_DRIVER=dummy\n");
        return 2;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
