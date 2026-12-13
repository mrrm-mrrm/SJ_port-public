// [DR-1.0.1 #282] space.mission (TA-1.0.1.9 §4.1, §4.10, §4.11, §8, AD-4, AD-10, AD-12; GD-1.0.1
// RL-1, RL-4, §13; coding plan CP_282 §4): game/space's mission texts, story_load_text,
// mission_text_build, scroll_text_page and mission_text_show (SJ_decomp src/sf3/OVL35.c and SF3's
// disassembly; docs/game/sf3-missions.md "The text", "Quirks"; CP_282 F-1 to F-9's readings written
// in as literals). T-6.3 adds the offer's cases.
// [DR-1.0.1 #283] T-6.3's (coding plan CP_283 §4; TA-1.0.1.9 §4.10, §4.11, §8; GD-1.0.1 RL-4,
// RL-8, PD-55, AC-32): TV, SD, PP, RC and TR run story_tag_value, sys_travel_days,
// mission_planet_pick, mission_reward_compute and story_read_tags as SL's rows, on tw, a PARTY and
// a stream of their own (g_world 5Ah unchanged, g_rand at SEED), RC on the positions ship (0, 0),
// planet k at (k x 26,667, 0); TR reads crafted libraries B and E, TR-1 the sandbox's. MO runs
// mission_offer (MO-9 through tavern_action and hall_action) on the sandbox (MS's start), a
// current game SCRATCH/<case>/cur, the World docked at (2, 0), prestige 30, jobs 2, difficulty 1,
// the save buffer EEh and g_unpack_buf its own 15,000 bytes; MO-9, MO-11 and MO-12 switch the
// installation to lib D with the sandbox's OPSF.MSH and SCROLL.MSH. A call during the scroll notes
// the mission and the buffers; the scroll's ESC, then the answer one step later. Expected values
// follow from a reference stream on the seed (ref_draw, ref_pick, ref_port: CP_283 F-2, F-3, F-6
// written out); a seed with given draws is found from 1 upward. X-16-X-28 are the fatal paths.
//
// SP rows are plain: every module's image, no file; a 320 x 200 target with the pattern, the
// identity font (advance 4: 26 characters reach 104 px; SP-8 and X-12 advance 8) for every font,
// a raw 8 x 8 test MSH as the scroll at (10, 20); each page is compared over the whole picture
// with a reference holding msh_draw and, in 2Fh, each literal line at (x + 6 + indent[i], y + 4 +
// 8i). SL and MB rows run on a World of their own (planets ANADIA ... H'CATHA, reward 12345, pay
// (2, 0)) with g_world filled with 5Ah and asserted unchanged, on a scratch installation
// SCRATCH/<case>/game holding lib A, a crafted STORY.LIB at its root (entries e0-e8 of the plan and
// the exits' e9-e15), or (SL-9) the sandbox's; dst is an 1,800-byte buffer filled with 'Z' (SL) or
// zeroed (MB). MS rows make SJPORT_GAME_DIR the installation and skip without it: lib_init(3)'s
// engine in virtual time with the identity font, the target with SF3's draw buffer (10 records),
// sysmenu_load's panel and a chain (one button CHAIN at (20h, 90h)) after g_panel_last_button,
// g_unpack_buf a 22,000-byte buffer, the cursor hidden (count 1), g_world's mission with reward
// 12345, planet 5, planet2 6, pay (2, 0); keys, clicks and snapshots at 100-ms steps from the
// call's first observation of time; each page compared over the whole picture with a reference of
// button_panel_redraw, the scroll, mission_text_build and scroll_text_page's pages on a buffer of
// its own. Each MS case ends with the live blocks before + 1 (More's label: CP_282 F-5), no erase
// record, the stream unchanged, no stub logged, the hide count as before.
//
// Built a second time with SPACE_MISSION_EXITS as test_space_mission_exits, whose mission_exit
// cases end the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its
// marker "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it; a sandbox
// case without SJPORT_GAME_DIR prints "SKIPPED:" and exits 0. main refuses to run without SDL's
// dummy video driver, which keeps every fatal's box on stderr.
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

enum { W = 320, H = 200, BLOCK = 1800, BIG_UNPACK = 22000, SCROLL_X = 0xB0, SCROLL_Y = 0x17 };
// g_rand's state in every case.
static const uint32_t SEED = 0x2468ACE1u;

// The World's planet names (the shipped game's).
static const char *const planet_names[8] = {"ANADIA",  "COLIAR", "TORIL",  "KARPRI",
                                            "CHANDOS", "GLYTH",  "GARDEN", "H'CATHA"};

// ------------------------------------------------------------------------------ the log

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
// buttons and snapshots of the picture.
#define STEP(k) ((uint64_t)(k) * 100000000ULL)

// Set-1 make codes of the keys the cases press.
enum { K_ESC = 0x01, K_ENTER = 0x1C, K_M = 0x32, K_SHIFT = 0x2A };

// [DR-1.0.1 #283] ACT_CALL: a function called at its step (CP_283 §4, MO-10).
typedef enum { ACT_PUSH, ACT_SNAP, ACT_CALL } ActKind;

typedef struct Act {
    uint64_t at;
    ActKind kind;
    HostInput in;
    int slot;
    void (*fn)(void);
    bool done;
} Act;

enum { ACTS = 64, SNAPS = 4 };
static Act acts[ACTS];
static int acts_n;
static bool opened;
static uint64_t open_at;
#ifndef SPACE_MISSION_EXITS
// The last time the observer saw: after a call, about when it returned.
static uint64_t now_ns;
#endif
static DRAWBUF *tgt;
static uint8_t snaps[SNAPS][W * H];
static bool snap_taken[SNAPS];

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
#ifndef SPACE_MISSION_EXITS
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
        if (a->kind == ACT_PUSH) {
            a->done = host_push_input(&a->in);
        } else if (a->kind == ACT_CALL) { // [DR-1.0.1 #283]
            a->done = true;
            a->fn();
        } else {
            memcpy(snaps[a->slot], tgt->bits, sizeof snaps[0]);
            snap_taken[a->slot] = true;
            a->done = true;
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

static void at_scan(int step, uint8_t scan, bool down)
{
    HostInput in = {HOST_KEY, scan, false, down, 0, 0, 0, 0};
    act_new(step, ACT_PUSH)->in = in;
}

static void at_key(int step, uint8_t scan)
{
    at_scan(step, scan, true);
    at_scan(step, scan, false);
}

#ifndef SPACE_MISSION_EXITS
// A key with Shift held (the upper case).
static void at_shift_key(int step, uint8_t scan)
{
    at_scan(step, K_SHIFT, true);
    at_key(step, scan);
    at_scan(step, K_SHIFT, false);
}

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

// [DR-1.0.1 #283] fn called at the step.
static void at_call(int step, void (*fn)(void)) { act_new(step, ACT_CALL)->fn = fn; }
#endif

// ------------------------------------------------------------------------------ the starts

static FONT *f_four, *f_eight;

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

// Every font the identity font of advance 4, or 8.
static void fonts_set(bool eight)
{
    if (f_four == NULL) {
        f_four = font_make(6, 4);
        f_eight = font_make(6, 8);
    }
    FONT *f = eight ? f_eight : f_four;
    g_font = f;
    g_font_tiny = f;
    g_font_normal = f;
    g_font_large = f;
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
#ifndef SPACE_MISSION_EXITS
static uint8_t save_sf[24000];
static size_t live_before; // the blocks before the run (the exits build reads none)
#endif

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// Every module at its image in virtual time on the fixed clock, the subscriber set
// with an empty log, g_rand seeded. [maintenance #389]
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
    memset(snap_taken, 0, sizeof snap_taken);
    events_subscribe(on_event, NULL);
    g_rand.seed = SEED;
    return true;
}

// The target current with the pattern (erase records: 0 plain, 10 with SF3's buffer).
static bool target_make(bool erase)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt =
        drawbuf_create(W, H, 0, 0x39, erase ? 0x400 : 0, (int16_t)(erase ? 10 : 0), &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    fill_pattern(tgt);
    g_gui_color_light = 0x11;
    g_gui_color_face = 0x22;
    g_gui_color_dark = 0x33;
    return true;
}

// ------------------------------------------------------------------------------ lib A

// A scratch installation SCRATCH/<leaf>/game with its ART folder.
static char inst_root[PATH_LEN];

static bool inst_make(const char *leaf)
{
    snprintf(inst_root, sizeof inst_root, "%s/%s/game", SCRATCH, leaf);
    char art[PATH_LEN + 8];
    snprintf(art, sizeof art, "%s/ART", inst_root);
    return host_remove_tree(inst_root) && host_make_dirs(art);
}

// Lib A: a table of 16 entries, each an offset to a length word and its bytes.
enum { LIB_ENTRIES = 16 };
static uint8_t lib_buf[20000];
static size_t lib_n;

static void lib_offset(int k)
{
    uint32_t off = (uint32_t)lib_n;
    for (int b = 0; b < 4; b++) {
        lib_buf[k * 4 + b] = (uint8_t)(off >> (8 * b));
    }
}

static void lib_put_word(uint16_t word)
{
    lib_buf[lib_n++] = (uint8_t)word;
    lib_buf[lib_n++] = (uint8_t)(word >> 8);
}

// Entry k: head, n times c, tail; its length word their total.
static void lib_run(int k, const char *head, char c, size_t n, const char *tail)
{
    lib_offset(k);
    size_t a = strlen(head);
    size_t t = strlen(tail);
    lib_put_word((uint16_t)(a + n + t));
    memcpy(lib_buf + lib_n, head, a);
    lib_n += a;
    memset(lib_buf + lib_n, c, n);
    lib_n += n;
    memcpy(lib_buf + lib_n, tail, t);
    lib_n += t;
}

static void lib_text(int k, const char *text) { lib_run(k, text, 'Z', 0, ""); }

// Entry k: a length word alone.
static void lib_word(int k, uint16_t word)
{
    lib_offset(k);
    lib_put_word(word);
}

// Lib A (CP_282 §4): e0-e8 the rows', e9-e15 the exits'.
static bool lib_a_put(void)
{
    memset(lib_buf, 0, sizeof lib_buf);
    lib_n = 4 * LIB_ENTRIES;
    lib_text(0, "0\n~PA1~\n@AB\nC ~REWARD~/~PLANETA~/~PLANETB~/~PLANET~ @ END\n");
    lib_text(1, "0@~PLANETA~ ~Q~");
    lib_text(2, "0@~R~~RX~~XXXXXXA~~XXXXXXB~");
    lib_text(3, "");
    lib_run(4, "", 'A', 1798, "");
    lib_run(5, "0@", 'C', 1797, "");
    lib_run(6, "0@~R", 'X', 254, "~");
    lib_run(7, "0@", 'B', 1792, "~R~");
    lib_run(8, "0@", 'D', 1718, "");
    lib_word(9, 1800);
    lib_word(10, 0xFFFF);
    lib_run(11, "", 'A', 1799, "");
    lib_run(12, "@", 'X', 1794, "~ABC");
    lib_run(13, "0@~R", 'X', 255, "~");
    lib_run(14, "0@", 'B', 1793, "~R~");
    lib_run(15, "0@", 'D', 1719, "");
    char path[PATH_LEN + 16];
    snprintf(path, sizeof path, "%s/STORY.LIB", inst_root);
    return host_save_file(path, lib_buf, lib_n);
}

// ------------------------------------------------------------------------------ the rule rows

static World tw;
static char dst[BLOCK];
static uint8_t world_5a[sizeof(World)];

// tw's base: the planets' names, reward 12345, pay (2, 0), story 0.
static void tw_base(void)
{
    memset(&tw, 0, sizeof tw);
    for (int k = 0; k < 8; k++) {
        snprintf(tw.dgroup.planets[k].name, sizeof tw.dgroup.planets[k].name, "%s",
                 planet_names[k]);
    }
    MISSION *m = &tw.game.mission;
    m->reward = 12345;
    m->pay_planet = 2;
    m->pay_port = 0;
}

// The rule rows' start: the engine, lib A's installation (or the sandbox's), g_world 5Ah, tw's
// base, dst 'Z', the blocks counted.
static bool rule_begin(const char *leaf, bool sandbox)
{
    if (!engine_start()) {
        return false;
    }
    if (sandbox) {
        if (!content_set_installation(game_dir())) {
            return false;
        }
    } else if (!inst_make(leaf) || !lib_a_put() || !content_set_installation(inst_root)) {
        return false;
    }
    memset(&g_world, 0x5A, sizeof g_world);
    memset(world_5a, 0x5A, sizeof world_5a);
    tw_base();
    memset(dst, 'Z', sizeof dst);
#ifndef SPACE_MISSION_EXITS
    live_before = mem_test_live();
#endif
    return true;
}

#ifndef SPACE_MISSION_EXITS

#define RULE_CASE(leaf) ASSERT_TRUE(rule_begin((leaf), false))

#define SANDBOX_CHECK()                                                                            \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// What every rule row ends with: g_world untouched, the blocks freed, no stub, the stream.
static void rule_end(int *utest_result)
{
    EXPECT_EQ(0, memcmp(&g_world, world_5a, sizeof g_world));
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
}

#define RULE_END() rule_end(utest_result)

// story_load_text of tw's entry story into dst ('Z').
static void load(int16_t story)
{
    memset(dst, 'Z', sizeof dst);
    tw.game.mission.story = story;
    story_load_text(&tw, dst, &tw.game.mission);
}

// dst holding want, then 'Z' (the bytes never written).
static bool dst_is(const char *want)
{
    size_t n = strlen(want);
    bool ok = memcmp(dst, want, n) == 0 && (n >= BLOCK || dst[n] == 'Z');
    if (!ok) {
        fprintf(stderr, "want \"%s\", got \"%.*s\"\n", want, (int)(n + 8 < BLOCK ? n + 8 : n), dst);
    }
    return ok;
}

// dst all 'Z' from i.
static bool z_from(size_t i)
{
    for (; i < BLOCK; i++) {
        if (dst[i] != 'Z') {
            return false;
        }
    }
    return true;
}

// dst's bytes [i, i + n) all c.
static bool run_of(size_t i, size_t n, char c)
{
    for (size_t k = i; k < i + n; k++) {
        if (dst[k] != c) {
            return false;
        }
    }
    return true;
}

// ============================================================================== SL: the story

// SL-1, SL-10 (F-1; GD §13): e0 with planet 1, planet2 2: "AB C 12345/COLIAR/TORIL/TORIL @ END "
// (the LFs, the last too, spaces; the tag before '@' skipped; the second '@' copied; ~PLANETB~ and
// ~PLANET~ planet2's), 'Z' after it; g_sprintf_buf "TORIL"; g_world untouched.
UTEST(mission, SL_1_10_tags)
{
    RULE_CASE("sl1");
    tw.game.mission.planet = 1;
    tw.game.mission.planet2 = 2;
    load(0);
    EXPECT_TRUE(dst_is("AB C 12345/COLIAR/TORIL/TORIL @ END "));
    EXPECT_STREQ("TORIL", g_sprintf_buf);
    RULE_END();
}

// SL-2 (F-1): e1 "0@~PLANETA~ ~Q~": the short tag reads the byte the name's copy left at [6]:
// planet 7, planet2 0 "H'CATHA H'CATHA"; planet 0, planet2 7 "ANADIA H'CATHA"; planet 2, planet2 0
// "TORIL TORIL" (strcpy's copy leaves PLANETA's 'A' at [6]).
UTEST(mission, SL_2_short_tag)
{
    RULE_CASE("sl2");
    tw.game.mission.planet = 7;
    tw.game.mission.planet2 = 0;
    load(1);
    EXPECT_TRUE(dst_is("H'CATHA H'CATHA"));
    tw.game.mission.planet = 0;
    tw.game.mission.planet2 = 7;
    load(1);
    EXPECT_TRUE(dst_is("ANADIA H'CATHA"));
    tw.game.mission.planet = 2;
    tw.game.mission.planet2 = 0;
    load(1);
    EXPECT_TRUE(dst_is("TORIL TORIL"));
    RULE_END();
}

// SL-3 (F-1; R-1: the 32-bit push): e2 at planet 5, planet2 6 and rewards -5, 70000, 2147483647.
UTEST(mission, SL_3_rewards)
{
    RULE_CASE("sl3");
    tw.game.mission.planet = 5;
    tw.game.mission.planet2 = 6;
    static const int32_t rewards[3] = {-5, 70000, 2147483647};
    static const char *const want[3] = {"-5-5GLYTHGARDEN", "7000070000GLYTHGARDEN",
                                        "21474836472147483647GLYTHGARDEN"};
    for (int i = 0; i < 3; i++) {
        tw.game.mission.reward = rewards[i];
        load(2);
        EXPECT_TRUE(dst_is(want[i]));
    }
    RULE_END();
}

// SL-4 (F-1, D-2): the entry is the parameter's (story 2), the values w's (reward -5, planets 5
// and 6; w's story 0): "-5-5GLYTHGARDEN".
UTEST(mission, SL_4_parameter)
{
    RULE_CASE("sl4");
    MISSION pm;
    memset(&pm, 0, sizeof pm);
    pm.story = 2;
    pm.reward = 999;
    pm.planet = 7;
    pm.planet2 = 7;
    tw.game.mission.story = 0;
    tw.game.mission.reward = -5;
    tw.game.mission.planet = 5;
    tw.game.mission.planet2 = 6;
    memset(dst, 'Z', sizeof dst);
    story_load_text(&tw, dst, &pm);
    EXPECT_TRUE(dst_is("-5-5GLYTHGARDEN"));
    RULE_END();
}

// SL-5 (F-1, F-8 (c)): e3 (length 0) writes nothing; e4 (1,798 bytes, no '@': the step past its
// terminator reads index 1,799, zero) nothing; e5 (1,799 bytes) its 1,797 'C's.
UTEST(mission, SL_5_lengths)
{
    RULE_CASE("sl5");
    load(3);
    EXPECT_TRUE(z_from(0));
    load(4);
    EXPECT_TRUE(z_from(0));
    load(5);
    EXPECT_TRUE(run_of(0, 1797, 'C'));
    EXPECT_TRUE(z_from(1797));
    RULE_END();
}

// SL-6 (F-1, F-8 (c)): e6, a tag of 255 characters ("R" and 254 'X'): "12345".
UTEST(mission, SL_6_tag_255)
{
    RULE_CASE("sl6");
    load(6);
    EXPECT_TRUE(dst_is("12345"));
    RULE_END();
}

// SL-7 (F-1, F-8 (c)): e7 at reward 12345678: 1,792 'B's and the eight digits, 1,800 characters,
// dst[1799] '8', nothing written past (ASan).
UTEST(mission, SL_7_full)
{
    RULE_CASE("sl7");
    tw.game.mission.reward = 12345678;
    load(7);
    EXPECT_TRUE(run_of(0, 1792, 'B'));
    EXPECT_EQ(0, memcmp(dst + 1792, "12345678", 8));
    EXPECT_EQ('8', dst[1799]);
    RULE_END();
}

// SL-8 (F-1, F-8 (c), (d)): e2 at planet 7 and planet2 7 (the last): H'CATHA twice; at planet 6
// and planet2 6 with planet 6's name 20 'Q's without a NUL and planet 7's 'R's: 20 'Q's twice, no
// 'R'.
UTEST(mission, SL_8_last_planet)
{
    RULE_CASE("sl8");
    tw.game.mission.planet = 7;
    tw.game.mission.planet2 = 7;
    load(2);
    EXPECT_TRUE(dst_is("1234512345H'CATHAH'CATHA"));
    memset(tw.dgroup.planets[6].name, 'Q', sizeof tw.dgroup.planets[6].name);
    memset(tw.dgroup.planets[7].name, 'R', sizeof tw.dgroup.planets[7].name);
    tw.game.mission.planet = 6;
    tw.game.mission.planet2 = 6;
    load(2);
    EXPECT_TRUE(dst_is("1234512345QQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQ"));
    RULE_END();
}

// SL-9 (F-1, F-9; GD §13; sandbox): the shipped entry 23 at planet 4, planet2 3 names CHANDOS and
// KARPRI; 24 KARPRI and not CHANDOS (~PLANET~ planet2's, kept); entries 0-35 at planet 5, planet2 6
// leave no '~', '@' or LF, within the block; entry 0 gives 256 characters.
UTEST(mission, SL_9_shipped)
{
    SANDBOX_CHECK();
    ASSERT_TRUE(rule_begin("sl9", true));
    tw.game.mission.planet = 4;
    tw.game.mission.planet2 = 3;
    memset(dst, 0, sizeof dst);
    tw.game.mission.story = 23;
    story_load_text(&tw, dst, &tw.game.mission);
    EXPECT_TRUE(strstr(dst, "CHANDOS") != NULL);
    EXPECT_TRUE(strstr(dst, "KARPRI") != NULL);
    memset(dst, 0, sizeof dst);
    tw.game.mission.story = 24;
    story_load_text(&tw, dst, &tw.game.mission);
    EXPECT_TRUE(strstr(dst, "KARPRI") != NULL);
    EXPECT_TRUE(strstr(dst, "CHANDOS") == NULL);
    tw.game.mission.planet = 5;
    tw.game.mission.planet2 = 6;
    for (int16_t e = 0; e < 36; e++) {
        memset(dst, 0, sizeof dst);
        tw.game.mission.story = e;
        story_load_text(&tw, dst, &tw.game.mission);
        size_t n = strnlen(dst, sizeof dst);
        EXPECT_GT(N(n), N(0));
        EXPECT_LT(N(n), N(BLOCK));
        EXPECT_TRUE(memchr(dst, '~', n) == NULL);
        EXPECT_TRUE(memchr(dst, '@', n) == NULL);
        EXPECT_TRUE(memchr(dst, '\n', n) == NULL);
        if (e == 0) {
            EXPECT_EQ(N(256), N(n));
        }
    }
    RULE_END();
}

// ============================================================================== MB: the build

static const char *const mb_paid = " YOU WILL BE PAID 12345 GP UPON COMPLETION OF THIS MISSION AT ";

// mission_text_build of tw (story 3: empty) into dst zeroed, returning dst.
static bool build(void)
{
    memset(dst, 0, sizeof dst);
    return mission_text_build(&tw, dst) == dst;
}

// dst equal to paid + port + " ON " + planet + ".".
static bool built_is(const char *paid, const char *port, const char *planet)
{
    char want[256];
    snprintf(want, sizeof want, "%s%s ON %s.", paid, port, planet);
    bool ok = strcmp(dst, want) == 0;
    if (!ok) {
        fprintf(stderr, "want \"%s\", got \"%s\"\n", want, dst);
    }
    return ok;
}

// MB-1, MB-6 (F-2): e3, reward 12345, pay (2, 0): " YOU WILL BE PAID 12345 GP UPON COMPLETION OF
// THIS MISSION AT WATERDEEP ON TORIL."; dst returned; g_sprintf_buf the pay's text; g_world
// untouched.
UTEST(mission, MB_1_6_text)
{
    RULE_CASE("mb1");
    tw.game.mission.story = 3;
    EXPECT_TRUE(build());
    EXPECT_TRUE(built_is(mb_paid, "WATERDEEP", "TORIL"));
    EXPECT_STREQ("12345 GP UPON COMPLETION OF THIS MISSION AT ", g_sprintf_buf);
    RULE_END();
}

// MB-2 (F-2; the table 47E0, HISSSTA and MINGABWE as spelled): each pay place's port and planet;
// the empty names "AT  ON", the last index 15 (7, 1).
UTEST(mission, MB_2_places)
{
    RULE_CASE("mb2");
    tw.game.mission.story = 3;
    static const struct {
        uint8_t planet, port;
        const char *name;
    } rows[9] = {{0, 0, "UMBERGUARD"},
                 {1, 0, "HISSSTA"},
                 {1, 1, "ATHENAR"},
                 {5, 0, "MINGABWE"},
                 {6, 0, "CLIVE'S DEN"},
                 {7, 0, "THE SPINDLE"},
                 {0, 1, ""},
                 {3, 0, ""},
                 {7, 1, ""}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        tw.game.mission.pay_planet = rows[i].planet;
        tw.game.mission.pay_port = rows[i].port;
        EXPECT_TRUE(build());
        EXPECT_TRUE(built_is(mb_paid, rows[i].name, planet_names[rows[i].planet]));
    }
    RULE_END();
}

// MB-3 (F-2; R-1): rewards 70000 and -1 (32-bit).
UTEST(mission, MB_3_rewards)
{
    RULE_CASE("mb3");
    tw.game.mission.story = 3;
    tw.game.mission.reward = 70000;
    EXPECT_TRUE(build());
    EXPECT_TRUE(built_is(" YOU WILL BE PAID 70000 GP UPON COMPLETION OF THIS MISSION AT ",
                         "WATERDEEP", "TORIL"));
    tw.game.mission.reward = -1;
    EXPECT_TRUE(build());
    EXPECT_TRUE(built_is(" YOU WILL BE PAID -1 GP UPON COMPLETION OF THIS MISSION AT ", "WATERDEEP",
                         "TORIL"));
    RULE_END();
}

// MB-4 (F-2, F-8 (c)): e8, a story of 1,718: the text built to 1,799 characters, dst[1799] NUL.
UTEST(mission, MB_4_longest)
{
    RULE_CASE("mb4");
    tw.game.mission.story = 8;
    EXPECT_TRUE(build());
    EXPECT_EQ(N(1799), N(strnlen(dst, sizeof dst)));
    EXPECT_EQ('\0', dst[1799]);
    EXPECT_TRUE(run_of(0, 1718, 'D'));
    EXPECT_STREQ(
        " YOU WILL BE PAID 12345 GP UPON COMPLETION OF THIS MISSION AT WATERDEEP ON TORIL.",
        dst + 1718);
    RULE_END();
}

// MB-5 (F-2, F-8 (d)): pay (6, 0) with planet 6's name 20 'Q's without a NUL and planet 7's 'R's:
// the 20 'Q's, then ".".
UTEST(mission, MB_5_name_20)
{
    RULE_CASE("mb5");
    tw.game.mission.story = 3;
    tw.game.mission.pay_planet = 6;
    memset(tw.dgroup.planets[6].name, 'Q', sizeof tw.dgroup.planets[6].name);
    memset(tw.dgroup.planets[7].name, 'R', sizeof tw.dgroup.planets[7].name);
    EXPECT_TRUE(build());
    EXPECT_TRUE(built_is(mb_paid, "CLIVE'S DEN", "QQQQQQQQQQQQQQQQQQQQ"));
    RULE_END();
}

// ============================================================================== SP: the page

// The scroll's indents (the table 4820) as the test reads them.
static const uint8_t indents[11] = {10, 3, 1, 0, 4, 10, 14, 18, 19, 20, 21};

// A raw 8 x 8 test MSH.
static uint8_t sp_img[9 + 64];

static void sp_img_make(void)
{
    memset(sp_img, 0, sizeof sp_img);
    sp_img[4] = 8;
    sp_img[6] = 8;
    for (int i = 0; i < 64; i++) {
        sp_img[9 + i] = (uint8_t)(0x40 + i);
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
    drawbuf_select(tgt);
    return true;
}

static void ref_drop(void)
{
    if (ref != NULL) {
        drawbuf_free(ref);
        ref = NULL;
    }
    drawbuf_select(tgt);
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

static bool sp_begin(bool eight)
{
    if (!engine_start() || !target_make(false)) {
        return false;
    }
    fonts_set(eight);
    sp_img_make();
    live_before = mem_test_live();
    return true;
}

#define SP_CASE(eight) ASSERT_TRUE(sp_begin(eight))

// The page buffer (zeroed past the text) and its copy.
static char page[512], page_was[512];

// scroll_text_page of input at (x, y): the text unchanged, the result page + rest (rest < 0: NULL),
// the picture equal to the scroll and the n literal lines.
static void sp_run(int *utest_result, const char *input, int16_t x, int16_t y,
                   const char *const *lines, int n, int rest)
{
    memset(page, 0, sizeof page);
    snprintf(page, sizeof page, "%s", input);
    memcpy(page_was, page, sizeof page);
    fill_pattern(tgt);
    char *got = scroll_text_page(page, x, y, sp_img);
    EXPECT_EQ(0, memcmp(page, page_was, sizeof page));
    if (rest < 0) {
        EXPECT_TRUE(got == NULL);
    } else {
        EXPECT_TRUE(got == page + rest);
    }
    ASSERT_TRUE(ref_make());
    drawbuf_select(ref);
    msh_draw(sp_img, x, y);
    gfx_set_color(0x2F);
    for (int i = 0; i < n; i++) {
        text_move_to((int16_t)(x + 6 + indents[i]), (int16_t)(y + 4 + 8 * i));
        text_draw(lines[i]);
    }
    drawbuf_select(tgt);
    EXPECT_TRUE(region_eq(tgt->bits, 0, 0, W - 1, H - 1));
    ref_drop();
    EXPECT_EQ(N(live_before), N(mem_test_live()));
    EXPECT_EQ(N(0), N(log_n));
}

#define SP_RUN(input, x, y, lines, rest)                                                           \
    sp_run(utest_result, (input), (x), (y), (lines), (int)COUNT(lines), (rest))

// n times c into a static string of its own slot.
static char reps[16][512];
static int reps_n;
static const char *rep(const char *a, size_t n, char c, const char *tail)
{
    char *s = reps[reps_n++ % 16];
    size_t k = strlen(a);
    memcpy(s, a, k);
    memset(s + k, c, n);
    snprintf(s + k + n, sizeof reps[0] - k - n, "%s", tail);
    return s;
}

// SP-1, SP-7 (F-3): "A" x 26 (104 px) one line and NULL; "A" x 27: the 16 steps meet no space,
// "A" x 10, the 11th lost, then "A" x 16 and NULL.
UTEST(mission, SP_1_no_space)
{
    SP_CASE(false);
    const char *const one[1] = {rep("", 26, 'A', "")};
    SP_RUN(rep("", 26, 'A', ""), 10, 20, one, -1);
    const char *const two[2] = {rep("", 10, 'A', ""), rep("", 16, 'A', "")};
    SP_RUN(rep("", 27, 'A', ""), 10, 20, two, -1);
}

// SP-2, SP-7 (F-3): "A" x 26 + " B": "A" x 26, "B"; "A" x 25 + " " + "B" x 5: "A" x 25, "BBBBB"
// (the 26th character's 104 px); the first also at (B0h, 17h).
UTEST(mission, SP_2_widths)
{
    SP_CASE(false);
    const char *const a[2] = {rep("", 26, 'A', ""), "B"};
    SP_RUN(rep("", 26, 'A', " B"), 10, 20, a, -1);
    SP_RUN(rep("", 26, 'A', " B"), SCROLL_X, SCROLL_Y, a, -1);
    const char *const b[2] = {rep("", 25, 'A', ""), "BBBBB"};
    SP_RUN(rep("", 25, 'A', " BBBBB"), 10, 20, b, -1);
}

// SP-3 (F-3): "A" x 10 + " " + "B" x 20: the 16th step's space, "A" x 10 and "B" x 20; "A" x 9 +
// " " + "B" x 21: the 16 steps end on the B at 10, which is lost: "A" x 9 + " ", "B" x 20.
UTEST(mission, SP_3_backup)
{
    SP_CASE(false);
    const char *const a[2] = {rep("", 10, 'A', ""), rep("", 20, 'B', "")};
    SP_RUN(rep(rep("", 10, 'A', " "), 20, 'B', ""), 10, 20, a, -1);
    const char *const b[2] = {rep("", 9, 'A', " "), rep("", 20, 'B', "")};
    SP_RUN(rep(rep("", 9, 'A', " "), 21, 'B', ""), 10, 20, b, -1);
}

// SP-4 (F-3): 12 words of 25 characters (word i of 'a' + i), single spaces: 11 lines, each at its
// indent and row (the 11th at indent 21, y + 84), the rest at word 12; 11 words: NULL after
// line 11.
UTEST(mission, SP_4_eleven_lines)
{
    SP_CASE(false);
    static char text[400];
    const char *lines[11];
    size_t k = 0;
    for (int i = 0; i < 12; i++) {
        if (i > 0) {
            text[k++] = ' ';
        }
        memset(text + k, 'a' + i, 25);
        k += 25;
    }
    text[k] = '\0';
    for (int i = 0; i < 11; i++) {
        lines[i] = rep("", 25, (char)('a' + i), "");
    }
    sp_run(utest_result, text, 10, 20, lines, 11, 11 * 26);
    text[11 * 26 - 1] = '\0';
    sp_run(utest_result, text, 10, 20, lines, 11, -1);
}

// SP-5 (F-3): a NULL text: the scroll alone, NULL.
UTEST(mission, SP_5_null)
{
    SP_CASE(false);
    fill_pattern(tgt);
    EXPECT_TRUE(scroll_text_page(NULL, 10, 20, sp_img) == NULL);
    ASSERT_TRUE(ref_make());
    drawbuf_select(ref);
    msh_draw(sp_img, 10, 20);
    drawbuf_select(tgt);
    EXPECT_TRUE(region_eq(tgt->bits, 0, 0, W - 1, H - 1));
    ref_drop();
}

// SP-6 (F-3): "A" x 26 + "  B": "A" x 26, then " B" (the second space kept).
UTEST(mission, SP_6_two_spaces)
{
    SP_CASE(false);
    const char *const a[2] = {rep("", 26, 'A', ""), " B"};
    SP_RUN(rep("", 26, 'A', "  B"), 10, 20, a, -1);
}

// SP-8 (F-3, F-8 (c), R-2): advance 8 (13 characters reach 104 px), " " + "A" x 20: line 0 "" (the
// back-up to the page's first character, a space), lines 1-10 each "A" x 20 from index 1 (the
// back-up again to index 0: the line from before its start, kept), text + 1 returned.
UTEST(mission, SP_8_first_character)
{
    SP_CASE(true);
    const char *const lines[11] = {"",
                                   rep("", 20, 'A', ""),
                                   rep("", 20, 'A', ""),
                                   rep("", 20, 'A', ""),
                                   rep("", 20, 'A', ""),
                                   rep("", 20, 'A', ""),
                                   rep("", 20, 'A', ""),
                                   rep("", 20, 'A', ""),
                                   rep("", 20, 'A', ""),
                                   rep("", 20, 'A', ""),
                                   rep("", 20, 'A', "")};
    SP_RUN(rep(" ", 20, 'A', ""), 10, 20, lines, 1);
}

// ============================================================================== MS: the scroll

static uint8_t big_unpack[BIG_UNPACK];
static uint8_t *keep_unpack;
static uint16_t keep_unpack_size;
static GADGET *chain;
static int16_t hidden_before;

// g_unpack_buf on the 22,000-byte buffer (the callers' protocol, C3:AD-4), or back.
static void unpack_big(bool on)
{
    g_unpack_buf_id = 0;
    g_unpack_last_id = 0;
    if (on) {
        keep_unpack = g_unpack_buf;
        keep_unpack_size = g_unpack_buf_size;
        g_unpack_buf = big_unpack;
        g_unpack_buf_size = BIG_UNPACK;
    } else {
        g_unpack_buf = keep_unpack;
        g_unpack_buf_size = keep_unpack_size;
    }
}

// The sandbox start (the header's) with g_world's mission on story.
static bool ms_begin(int16_t story)
{
    if (!engine_start() || !content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    if (!target_make(true)) {
        return false;
    }
    fonts_set(false);
    sysmenu_load();
    if (g_panel_last_button == NULL) {
        return false;
    }
    chain = gui_button_create(0x30, 7, 0x20, 0x90, 0x30, 0x0C, 'Q', "CHAIN");
    g_panel_last_button->next = chain;
    g_save_buffer = save_sf;
    for (int k = 0; k < 8; k++) {
        memset(g_world.dgroup.planets[k].name, 0, sizeof g_world.dgroup.planets[k].name);
        snprintf(g_world.dgroup.planets[k].name, sizeof g_world.dgroup.planets[k].name, "%s",
                 planet_names[k]);
    }
    MISSION *m = &g_world.game.mission;
    m->active = 1;
    m->story = story;
    m->reward = 12345;
    m->planet = 5;
    m->planet2 = 6;
    m->pay_planet = 2;
    m->pay_port = 0;
    g_mouse_hide_count = 1;
    hidden_before = g_mouse_hide_count;
    unpack_big(true);
    g_rand.seed = SEED;
    return true;
}

#define MS_CASE(story)                                                                             \
    do {                                                                                           \
        SANDBOX_CHECK();                                                                           \
        ASSERT_TRUE(ms_begin(story));                                                              \
    } while (0)

// Before a timed call: the input drained, the picture the pattern, the schedule restarting at its
// first observation, the log empty, the blocks counted; ESC at steps 90-93 ends a call still
// waiting there.
static void prepare(void)
{
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
    acts_n = 0;
    for (int i = 90; i < 94; i++) {
        at_key(i, K_ESC);
    }
    fill_pattern(tgt);
    opened = false;
    log_n = 0;
    memset(snap_taken, 0, sizeof snap_taken);
    live_before = mem_test_live();
}

// The reference after pages (1, 2, ...) of g_world's text, closed or not: the pattern, the panel
// redrawn, the scroll drawn, the pages as mission_text_show draws them; closed, the panel and the
// chain redrawn.
static bool ref_pages(int pages, bool closed)
{
    if (!ref_make()) {
        return false;
    }
    drawbuf_select(ref);
    button_panel_redraw();
    uint8_t *scroll = msh_load("scroll");
    if (scroll == NULL) {
        return false;
    }
    msh_draw(scroll, SCROLL_X, SCROLL_Y);
    static char block[BLOCK];
    memset(block, 0, sizeof block);
    (void)mission_text_build(&g_world, block);
    char *rest = block;
    for (int i = 0; i < pages && rest != NULL; i++) {
        rest = scroll_text_page(rest, SCROLL_X, SCROLL_Y, scroll);
    }
    if (closed) {
        button_panel_redraw();
        gui_redraw_buttons(chain);
    }
    mem_free(scroll, NULL);
    drawbuf_select(tgt);
    return true;
}

// A snapshot equal to the reference of pages.
static bool snap_is(int slot, int pages)
{
    if (!snap_taken[slot] || !ref_pages(pages, false)) {
        return false;
    }
    bool ok = region_eq(snaps[slot], 0, 0, W - 1, H - 1);
    ref_drop();
    return ok;
}

// The picture after the close equal to the reference of pages, closed.
static bool closed_is(int pages)
{
    if (!ref_pages(pages, true)) {
        return false;
    }
    bool ok = region_eq(tgt->bits, 0, 0, W - 1, H - 1);
    ref_drop();
    return ok;
}

// The call returned at step k (before step k + 1).
static bool closed_at(int k)
{
    return now_ns >= open_at + STEP(k) && now_ns < open_at + STEP(k + 1);
}

// What every MS call ends with (the header's), the acts dropped.
static void ms_end(int *utest_result)
{
    acts_n = 0;
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before + 1), N(mem_test_live()));
    EXPECT_EQ(N(SEED), N(g_rand.seed));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(hidden_before), N(g_mouse_hide_count));
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
}

#define MS_END() ms_end(utest_result)

// The case's end: the chain unhooked and freed, the unpack buffer back.
static void ms_drop(void)
{
    g_panel_last_button->next = NULL;
    gui_controls_free(chain);
    chain = NULL;
    unpack_big(false);
}

// MS-1 (F-4, F-5): entry 15 (one page): the snapshot at step 1 equal to page 1 (More not drawn);
// M at step 2 closes it before step 3: the panel and the chain redrawn, the story block and the
// scroll freed, More's label kept (F-5).
UTEST(mission, MS_1_one_page)
{
    MS_CASE(15);
    prepare();
    at_snap(1, 0);
    at_shift_key(2, K_M);
    mission_text_show();
    EXPECT_TRUE(closed_at(2));
    EXPECT_TRUE(snap_is(0, 1));
    EXPECT_TRUE(closed_is(1));
    MS_END();
    ms_drop();
}

// MS-2 (F-4): entry 8 (three pages): snapshots at 1, 3 and 5 equal pages 1-3; M at 2, 4 and 6, the
// third closing before step 7.
UTEST(mission, MS_2_three_pages)
{
    MS_CASE(8);
    prepare();
    at_snap(1, 0);
    at_shift_key(2, K_M);
    at_snap(3, 1);
    at_shift_key(4, K_M);
    at_snap(5, 2);
    at_shift_key(6, K_M);
    mission_text_show();
    EXPECT_TRUE(closed_at(6));
    EXPECT_TRUE(snap_is(0, 1));
    EXPECT_TRUE(snap_is(1, 2));
    EXPECT_TRUE(snap_is(2, 3));
    EXPECT_NE(0, memcmp(snaps[0], snaps[1], sizeof snaps[0]));
    EXPECT_NE(0, memcmp(snaps[1], snaps[2], sizeof snaps[0]));
    EXPECT_TRUE(closed_is(3));
    MS_END();
    ms_drop();
}

// MS-3 (F-4, F-5; gui_button_key): entry 8: 'm' at 2 (page 2), Enter at 4 (nothing), a click on
// More (F0h, 7Bh) at 6 (page 3), a click at (100, 50) at 8 (nothing), ESC at 10; snapshots at 3, 5,
// 7, 9: pages 2, 2, 3, 3; closed before step 11.
UTEST(mission, MS_3_keys_and_clicks)
{
    MS_CASE(8);
    prepare();
    at_key(2, K_M);
    at_snap(3, 0);
    at_key(4, K_ENTER);
    at_snap(5, 1);
    at_click(6, 0, 0xF0, 0x7B);
    at_snap(7, 2);
    at_click(8, 0, 100, 50);
    at_snap(9, 3);
    at_key(10, K_ESC);
    mission_text_show();
    EXPECT_TRUE(closed_at(10));
    EXPECT_TRUE(snap_is(0, 2));
    EXPECT_TRUE(snap_is(1, 2));
    EXPECT_TRUE(snap_is(2, 3));
    EXPECT_TRUE(snap_is(3, 3));
    EXPECT_TRUE(closed_is(3));
    MS_END();
    ms_drop();
}

// MS-4 (F-4): entry 8: ESC at step 2, then a right release at step 2: each closes before step 3,
// with no page 2.
UTEST(mission, MS_4_esc_and_right)
{
    for (int i = 0; i < 2; i++) {
        MS_CASE(8);
        prepare();
        if (i == 0) {
            at_key(2, K_ESC);
        } else {
            at_click(2, 1, 0xD0, 0x50);
        }
        mission_text_show();
        EXPECT_TRUE(closed_at(2));
        EXPECT_TRUE(closed_is(1));
        MS_END();
        ms_drop();
    }
}

#endif // SPACE_MISSION_EXITS

// ============================================================================== [DR-1.0.1 #283]
// T-6.3

// CP_283 §4's fixtures, shared by both builds: libraries B-E, the positions, the offer's start.

// The library in lib_buf saved as inst_root's STORY.LIB.
static bool lib_save(void)
{
    char path[PATH_LEN + 16];
    snprintf(path, sizeof path, "%s/STORY.LIB", inst_root);
    return host_save_file(path, lib_buf, lib_n);
}

// A library of entries entries: lib_buf zeroed, the table's room kept.
static void lib_begin(int entries)
{
    memset(lib_buf, 0, sizeof lib_buf);
    lib_n = (size_t)4 * (size_t)entries;
}

// Lib B (CP_283 §4): b0-b15, b15 the file's last (11 bytes after its type).
static bool lib_b_put(void)
{
    lib_begin(16);
    lib_text(0, "5@~PA1~");
    lib_text(1, "6@");
    lib_text(2, "X@");
    lib_text(3, "0~NQ7~~MA1~~TA1~~SZ3~~PQ4~~PS4~~OA1~~QA1~~\xC1"
                "A1~@");
    lib_text(4, "0~PT4~~PR3~~PA2~~PB1~~RB-5~~RW70000~~RX9~@");
    lib_text(5, "1~PA1~~PA2~@");
    lib_text(6, "0~PT000000005~~PA261~@");
    lib_run(7, "0", 'X', 249, "@");
    lib_run(8, "0", 'X', 250, "@");
    lib_text(9, "0~PT0000000005~@");
    lib_text(10, "2~PA8~@T");
    lib_text(11, "1~PB8~@T");
    lib_text(12, "0~PA8~@T");
    lib_text(13, "0~PA8~~PR0~@T");
    lib_text(14, "0@");
    lib_text(15, "0XXXXXXXXXXX");
    return lib_save();
}

// Lib D (CP_283 §4), or lib C (d35 with NP2 too): d0-d4 the tag rewards, d5-d34 port missions,
// all with NP2; d35 a type 6 entry.
static bool lib_d_put(bool c)
{
    lib_begin(36);
    lib_text(0, "4~NP2~~RW1999~@T");
    lib_text(1, "4~NP2~~RW2001~@T");
    lib_text(2, "4~NP2~~RW1~~RB1999~@T");
    lib_text(3, "4~NP2~~RW-1~@T");
    lib_text(4, "4~NP2~~RW65536~@T");
    for (int k = 5; k < 35; k++) {
        lib_text(k, "0~NP2~@T");
    }
    lib_text(35, c ? "6~NP2~@A SHIP." : "6@A SHIP.");
    return lib_save();
}

#ifndef SPACE_MISSION_EXITS
// Lib E (CP_283 §4): 401 bytes, [400] 10h; at 16 and 272 a length word and an entry.
static bool lib_e_put(void)
{
    memset(lib_buf, 0, sizeof lib_buf);
    static const char e16[] = "0~PA4~@";
    static const char e272[] = "0~PA3~@";
    lib_buf[16] = (uint8_t)(sizeof e16 - 1);
    memcpy(lib_buf + 18, e16, sizeof e16 - 1);
    lib_buf[272] = (uint8_t)(sizeof e272 - 1);
    memcpy(lib_buf + 274, e272, sizeof e272 - 1);
    lib_buf[400] = 0x10;
    lib_n = 401;
    return lib_save();
}

static bool lib_d(void) { return lib_d_put(false); }
static bool lib_e(void) { return lib_e_put(); }
#endif

static bool lib_b(void) { return lib_b_put(); }
#ifdef SPACE_MISSION_EXITS
static bool lib_c(void) { return lib_d_put(true); }
#endif

// The rule start (rule_begin's) on the library put writes.
static bool rule_begin_lib(const char *leaf, bool (*put)(void))
{
    if (!engine_start() || !inst_make(leaf) || !put() || !content_set_installation(inst_root)) {
        return false;
    }
    memset(&g_world, 0x5A, sizeof g_world);
    memset(world_5a, 0x5A, sizeof world_5a);
    tw_base();
    memset(dst, 'Z', sizeof dst);
#ifndef SPACE_MISSION_EXITS
    live_before = mem_test_live();
#endif
    return true;
}

// The positions (CP_283 §4): the ship at (0, 0), planet k at (k x 26,667, 0): days 0, 41, 83,
// 125, 166, 208, 250 and 291.
static void space_put(World *w)
{
    w->dgroup.ship_obj.pos.sys_x = 0;
    w->dgroup.ship_obj.pos.sys_y = 0;
    for (int k = 0; k < 8; k++) {
        w->dgroup.planets[k].pos.sys_x = (int32_t)k * 26667;
        w->dgroup.planets[k].pos.sys_y = 0;
    }
}

// The current game of the offer's cases, SCRATCH/<leaf>/cur (TEMP1.SF's place).
static char mo_cur[PATH_LEN];

static bool mo_cur_make(const char *leaf)
{
    snprintf(mo_cur, sizeof mo_cur, "%s/%s/cur", SCRATCH, leaf);
    if (!host_remove_tree(mo_cur) || !host_make_dirs(mo_cur)) {
        return false;
    }
    FilesPlaces places = {NULL, mo_cur};
    files_set_places(&places);
    return true;
}

// The offer's World (CP_283 §4): the names and positions, docked at (2, 0), prestige 30, jobs 2,
// difficulty 1.
static void mo_world(void)
{
    for (int k = 0; k < 8; k++) {
        memset(g_world.dgroup.planets[k].name, 0, sizeof g_world.dgroup.planets[k].name);
        snprintf(g_world.dgroup.planets[k].name, sizeof g_world.dgroup.planets[k].name, "%s",
                 planet_names[k]);
    }
    space_put(&g_world);
    g_world.dgroup.dock_planet = 2;
    g_world.dgroup.dock_port_button = 0;
    g_party.crew[0].prestige = 30;
    g_sf3.port_ledger.jobs = 2;
    g_prefs.difficulty = 1;
}

#ifndef SPACE_MISSION_EXITS

// ------------------------------------------------------------------- the reference stream

// The literals of CP_283 F-1 to F-6 (C-2's tables, the positions' days).
static const uint8_t pick_planets[5] = {0, 1, 2, 5, 6};
static const uint8_t ports_of[8] = {1, 2, 1, 0, 0, 1, 1, 0};
static const int32_t ship_pay[12] = {3500,  4000, 7000, 5000, 1500, 8000,
                                     20000, 5000, 3000, 1500, 0,    1500};
static const int32_t planet_pay[8] = {600, 500, 700, 0, 0, 800, 900, 0};
static const int32_t days_of[8] = {0, 41, 83, 125, 166, 208, 250, 291};

// A draw of r scaled by span: (r x span) / 8000h.
static int16_t ref_draw(BorlandRand *r, int32_t span)
{
    return (int16_t)((int32_t)brand_rand(r) * span / 0x8000);
}

// The pick on r (F-3): a planet of the five until it is not the dock, except made the dock.
static int16_t ref_pick(BorlandRand *r, int16_t dock, int16_t except)
{
    int16_t p;
    do {
        p = pick_planets[ref_draw(r, 5)];
        if (except != 0xFF && p == except) {
            p = dock;
        }
    } while (p == dock);
    return p;
}

// A port of planet on r: a draw of its ports, none for none.
static uint8_t ref_port(BorlandRand *r, int16_t planet)
{
    return ports_of[planet] != 0 ? (uint8_t)ref_draw(r, ports_of[planet]) : 0;
}

static void ref_skip(BorlandRand *r, int n)
{
    for (int i = 0; i < n; i++) {
        (void)brand_rand(r);
    }
}

static int32_t floor_at(int32_t v, int32_t m) { return v < m ? m : v; }

// A draw's bounds (test_tavern.c's): span 0 the raw value.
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

// ============================================================================== TV: the value

// TV-1-3 (F-4): "AB~CD", "~X", "ABC~DEF~" into a dst of 'Z': "AB", "", "ABC"; the result src + 3,
// + 1, + 4; the byte past the NUL 'Z'.
UTEST(mission, TV_1_3_tag_value)
{
    RULE_CASE("tv");
    static const struct {
        const char *src, *want;
        size_t past;
    } rows[3] = {{"AB~CD", "AB", 3}, {"~X", "", 1}, {"ABC~DEF~", "ABC", 4}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char src[16];
        char out[16];
        snprintf(src, sizeof src, "%s", rows[i].src);
        memset(out, 'Z', sizeof out);
        char *end = story_tag_value(src, out);
        EXPECT_STREQ(rows[i].want, out);
        EXPECT_TRUE(end == src + rows[i].past);
        EXPECT_EQ('Z', out[strlen(rows[i].want) + 1]);
    }
    RULE_END();
}

// ============================================================================== SD: the days

// SD-1 (F-1): (0, 0, 0, 0) 0; deltas (640, 0) 23 hours: 0, (641, 0) 24 hours: 1.
UTEST(mission, SD_1_hours)
{
    RULE_CASE("sd1");
    EXPECT_EQ(N(0), N(sys_travel_days(0, 0, 0, 0)));
    EXPECT_EQ(N(0), N(sys_travel_days(640, 0, 0, 0)));
    EXPECT_EQ(N(1), N(sys_travel_days(641, 0, 0, 0)));
    RULE_END();
}

// SD-2 (F-1): 26,667 either way and on either axis 41; (5000, 0, 0, 3000) 8 (5,750: the smaller
// component's fourth).
UTEST(mission, SD_2_planets)
{
    RULE_CASE("sd2");
    EXPECT_EQ(N(41), N(sys_travel_days(26667, 0, 0, 0)));
    EXPECT_EQ(N(41), N(sys_travel_days(0, 0, 26667, 0)));
    EXPECT_EQ(N(41), N(sys_travel_days(0, 26667, 0, 0)));
    EXPECT_EQ(N(8), N(sys_travel_days(5000, 0, 0, 3000)));
    RULE_END();
}

// SD-3 (F-1): d 524,287 819; 524,288 -819 (the shift's wrap).
UTEST(mission, SD_3_shift_wrap)
{
    RULE_CASE("sd3");
    EXPECT_EQ(N(819), N(sys_travel_days(524287, 0, 0, 0)));
    EXPECT_EQ(N(-819), N(sys_travel_days(524288, 0, 0, 0)));
    RULE_END();
}

// ============================================================================== PP: the pick

// One pick on tw at dock with except from seed: the planet; *draws the stream's count.
static int16_t pick_on(uint32_t seed, uint8_t dock, int16_t except, int *draws)
{
    tw.dgroup.dock_planet = dock;
    BorlandRand rng = {seed};
    int16_t p = mission_planet_pick(&tw, except, &rng);
    BorlandRand r = {seed};
    *draws = 0;
    while (r.seed != rng.seed && *draws < 100) {
        (void)brand_rand(&r);
        (*draws)++;
    }
    return p;
}

// PP-1 (F-3): dock 3, except FFh: first indices 0-4 give 0, 1, 2, 5, 6 (the last 6), one draw each.
UTEST(mission, PP_1_each)
{
    RULE_CASE("pp1");
    static const int16_t want[5] = {0, 1, 2, 5, 6};
    for (int i = 0; i < 5; i++) {
        Dr d[1] = {{5, i, i}};
        uint32_t seed = seed_for(d, 1);
        ASSERT_NE(N(0), N(seed));
        int draws = 0;
        EXPECT_EQ(N(want[i]), N(pick_on(seed, 3, 0xFF, &draws)));
        EXPECT_EQ(N(1), N(draws));
    }
    RULE_END();
}

// PP-2 (F-3): dock 0, except FFh: indices 0 (the dock), 2: planet 2, two draws.
UTEST(mission, PP_2_redraw)
{
    RULE_CASE("pp2");
    Dr d[2] = {{5, 0, 0}, {5, 2, 2}};
    uint32_t seed = seed_for(d, 2);
    ASSERT_NE(N(0), N(seed));
    int draws = 0;
    EXPECT_EQ(N(2), N(pick_on(seed, 0, 0xFF, &draws)));
    EXPECT_EQ(N(2), N(draws));
    RULE_END();
}

// PP-3 (F-3): dock 0, except 5: indices 3 (5, made the dock), 0 (the dock), 4: planet 6, three
// draws.
UTEST(mission, PP_3_except)
{
    RULE_CASE("pp3");
    Dr d[3] = {{5, 3, 3}, {5, 0, 0}, {5, 4, 4}};
    uint32_t seed = seed_for(d, 3);
    ASSERT_NE(N(0), N(seed));
    int draws = 0;
    EXPECT_EQ(N(6), N(pick_on(seed, 0, 5, &draws)));
    EXPECT_EQ(N(3), N(draws));
    RULE_END();
}

// PP-4 (F-3): dock 0, index 3: except FFh and except 6 both give 5, one draw.
UTEST(mission, PP_4_other_except)
{
    RULE_CASE("pp4");
    Dr d[1] = {{5, 3, 3}};
    uint32_t seed = seed_for(d, 1);
    ASSERT_NE(N(0), N(seed));
    int draws = 0;
    EXPECT_EQ(N(5), N(pick_on(seed, 0, 0xFF, &draws)));
    EXPECT_EQ(N(1), N(draws));
    EXPECT_EQ(N(5), N(pick_on(seed, 0, 6, &draws)));
    EXPECT_EQ(N(1), N(draws));
    RULE_END();
}

// ============================================================================== TR: the tags

// A record's expected fields: the type (-1: none), NP, PA, PB, PR, S, PT (-1: FFh), RB, RW.
typedef struct TagsWant {
    int type, np, pa, pb, pr, s, pt;
    int32_t rb, rw;
} TagsWant;

// The 13 fields equal to w's (the type's bytes, FFh for -1), each difference on stderr.
static bool tags_are(const STORY_TAGS *t, const TagsWant *w)
{
    const int pm = w->type == 0 ? 7 : 0;
    const int dl = w->type == 1 ? 7 : 0;
    const int sm = w->type >= 2 && w->type <= 5 ? 1 : 0;
    const int kind = sm != 0 ? w->type - 2 : 0xFF;
    const struct {
        const char *name;
        long got, want;
    } f[13] = {{"reward_bonus", (long)t->reward_bonus, (long)w->rb},
               {"reward", (long)t->reward, (long)w->rw},
               {"port_mission", t->port_mission, pm},
               {"delivery", t->delivery, dl},
               {"ship_mission", t->ship_mission, sm},
               {"port_ship_kind", t->port_ship_kind, 0},
               {"planet_a", t->planet_a, w->pa < 0 ? 0xFF : w->pa},
               {"planet_b", t->planet_b, w->pb < 0 ? 0xFF : w->pb},
               {"port", t->port, w->pr < 0 ? 0xFF : w->pr},
               {"not_planet", t->not_planet, w->np < 0 ? 0xFF : w->np},
               {"ship_type", t->ship_type, w->s < 0 ? 0xFF : w->s},
               {"ship_kind", t->ship_kind, kind},
               {"prestige", t->prestige, w->pt < 0 ? 0 : w->pt}};
    bool ok = true;
    for (int i = 0; i < 13; i++) {
        if (f[i].got != f[i].want) {
            fprintf(stderr, "%s: got %ld, want %ld\n", f[i].name, f[i].got, f[i].want);
            ok = false;
        }
    }
    return ok;
}

// The entry's tags into a record of 5Ah.
static STORY_TAGS tags_of(int16_t index)
{
    STORY_TAGS t;
    memset(&t, 0x5A, sizeof t);
    story_read_tags(&t, index);
    return t;
}

// TR-1 (F-5, F-10; sandbox): the shipped entries 0-35, each record 5Ah first: the 13 fields as
// F-10's table (tmp/plan283/story_tags.txt), entry 35's (PA 1, kind 3) last.
UTEST(mission, TR_1_shipped)
{
    SANDBOX_CHECK();
    ASSERT_TRUE(rule_begin("tr1", true));
    enum { X = -1 };
    static const TagsWant want[36] = {
        {0, X, X, X, X, X, X, 0, 0},     {0, X, X, X, X, X, X, 0, 0},
        {0, X, X, X, X, X, X, 0, 0},     {0, 0, 0, X, X, X, X, 0, 0},
        {0, X, X, X, X, X, X, 0, 0},     {0, 5, X, X, X, X, X, 0, 0},
        {0, 1, 1, X, X, X, X, 5000, 0},  {0, 6, 6, X, X, X, X, 0, 0},
        {0, 2, 2, X, X, X, X, 0, 0},     {0, X, X, X, X, X, X, 0, 0},
        {0, 1, 1, X, 1, X, X, 0, 0},     {0, 1, 1, X, 1, X, X, 0, 0},
        {0, 0, 0, X, X, X, X, 0, 0},     {0, 1, 1, X, 0, X, X, 0, 0},
        {0, 2, 2, X, X, X, X, -1000, 0}, {0, 5, 5, X, X, X, X, 0, 0},
        {0, X, X, X, X, X, X, 0, 0},     {0, X, X, X, X, X, X, 0, 0},
        {0, X, X, X, X, X, X, 0, 0},     {0, X, X, X, X, X, X, 0, 0},
        {1, 0, 0, 5, X, X, X, 0, 0},     {1, X, 5, 2, X, X, X, 0, 0},
        {1, X, 0, 6, X, X, X, 0, 0},     {1, X, X, X, X, X, X, 0, 0},
        {2, X, X, X, X, X, X, 0, 0},     {2, X, 0, X, X, X, X, 0, 0},
        {5, X, X, X, X, X, X, 0, 0},     {2, X, 4, X, X, X, X, 0, 0},
        {4, X, 5, X, X, 1, 5, 0, 500},   {2, X, 1, X, X, X, X, 0, 0},
        {4, X, X, X, X, 1, X, 0, 0},     {4, X, X, X, X, 1, X, 2000, 0},
        {2, X, 2, X, X, X, X, 0, 0},     {4, X, X, X, X, 1, X, 0, 0},
        {3, X, X, X, X, X, X, 0, 0},     {5, X, 1, X, X, X, X, 0, 0}};
    for (int16_t e = 0; e < 36; e++) {
        STORY_TAGS t = tags_of(e);
        if (!tags_are(&t, &want[e])) {
            fprintf(stderr, "entry %d\n", e);
            EXPECT_TRUE(false);
        }
    }
    RULE_END();
}

// TR-2 (F-5): b0 ship 1, kind 3, PA FFh (its tag after '@'); b1 (type 6) all defaults; b2 (type
// 'X': atol 0) port_mission 7.
UTEST(mission, TR_2_types)
{
    ASSERT_TRUE(rule_begin_lib("tr2", lib_b));
    enum { X = -1 };
    static const TagsWant want[3] = {
        {5, X, X, X, X, X, X, 0, 0}, {X, X, X, X, X, X, X, 0, 0}, {0, X, X, X, X, X, X, 0, 0}};
    for (int16_t e = 0; e < 3; e++) {
        STORY_TAGS t = tags_of(e);
        EXPECT_TRUE(tags_are(&t, &want[e]));
    }
    RULE_END();
}

// TR-3 (F-5): b3: NQ 7 (N takes any second letter), SZ 3; M, T, O, Q, PQ, PS and C1h nothing.
UTEST(mission, TR_3_letters)
{
    ASSERT_TRUE(rule_begin_lib("tr3", lib_b));
    enum { X = -1 };
    static const TagsWant want = {0, 7, X, X, X, 3, X, 0, 0};
    STORY_TAGS t = tags_of(3);
    EXPECT_TRUE(tags_are(&t, &want));
    RULE_END();
}

// TR-4 (F-5): b4: PT 4, PR 3, PA 2, PB 1, RB -5, RW 70000 (32-bit); RX nothing.
UTEST(mission, TR_4_every_tag)
{
    ASSERT_TRUE(rule_begin_lib("tr4", lib_b));
    static const TagsWant want = {0, -1, 2, 1, 3, -1, 4, -5, 70000};
    STORY_TAGS t = tags_of(4);
    EXPECT_TRUE(tags_are(&t, &want));
    RULE_END();
}

// TR-5, TR-6 (F-5): b5 delivery 7, PA 2 (the later tag wins); b6 PT 5 (a value of 9 characters),
// PA 5 (261's low byte).
UTEST(mission, TR_5_6_later_and_bytes)
{
    ASSERT_TRUE(rule_begin_lib("tr5", lib_b));
    enum { X = -1 };
    static const TagsWant w5 = {1, X, 2, X, X, X, X, 0, 0};
    static const TagsWant w6 = {0, X, 5, X, X, X, 5, 0, 0};
    STORY_TAGS t = tags_of(5);
    EXPECT_TRUE(tags_are(&t, &w5));
    t = tags_of(6);
    EXPECT_TRUE(tags_are(&t, &w6));
    RULE_END();
}

// TR-7 (F-8 (c)): b7, '@' at index 249 of the window: the defaults, no fatal.
UTEST(mission, TR_7_at_249)
{
    ASSERT_TRUE(rule_begin_lib("tr7", lib_b));
    static const TagsWant want = {0, -1, -1, -1, -1, -1, -1, 0, 0};
    STORY_TAGS t = tags_of(7);
    EXPECT_TRUE(tags_are(&t, &want));
    RULE_END();
}

// TR-8 (F-5): b0 with g_sprintf_buf A5h first: [0..249] the file's 250 bytes after b0's type,
// [250..255] still A5h.
UTEST(mission, TR_8_window)
{
    ASSERT_TRUE(rule_begin_lib("tr8", lib_b));
    memset(g_sprintf_buf, 0xA5, sizeof g_sprintf_buf);
    (void)tags_of(0);
    size_t off = (size_t)lib_buf[0] | (size_t)lib_buf[1] << 8;
    ASSERT_LT(N(off + 3 + 250), N(lib_n));
    EXPECT_EQ(0, memcmp(g_sprintf_buf, lib_buf + off + 3, 250));
    for (size_t i = 250; i < sizeof g_sprintf_buf; i++) {
        EXPECT_EQ(N(0xA5), N((uint8_t)g_sprintf_buf[i]));
    }
    RULE_END();
}

// TR-9 (F-5, F-8 (d)): lib E, index 100: the table read gives one byte, 10h, over index x 4's
// 190h: offset 110h, PA 3 (a zeroed offset, 10h, would give PA 4).
UTEST(mission, TR_9_short_offset)
{
    ASSERT_TRUE(rule_begin_lib("tr9", lib_e));
    STORY_TAGS t = tags_of(100);
    EXPECT_EQ(N(3), N(t.planet_a));
    EXPECT_EQ(N(7), N(t.port_mission));
    RULE_END();
}

// ============================================================================== RC: the reward

static PARTY tp;

// The reward's start: tw with the positions, tp's captain at prestige, difficulty 1, a mission
// of active 5 and ship type 10 (a ship, reward 0).
static void rc_base(int8_t prestige)
{
    tw_base();
    space_put(&tw);
    memset(&tp, 0, sizeof tp);
    tp.crew[0].prestige = prestige;
    g_prefs.difficulty = 1;
    MISSION *m = &tw.game.mission;
    m->active = 5;
    m->flags = 0;
    m->ship_type = 10;
}

// The reward on tw, tp and a stream of seed; *rng the stream after.
static int32_t rc_run(uint32_t seed, int32_t bonus, BorlandRand *rng)
{
    rng->seed = seed;
    return mission_reward_compute(&tw, &tp, bonus, rng);
}

// RC-1 (F-2): ship type 10, active 5; prestige 30, 0, -1, -3, -4: the chance 20, 10, 10, 9, 9 +
// the draw (idiv truncates: -4 gives 9, not 8); story 4; the reward the chance x 50, at least
// 1000; one draw.
UTEST(mission, RC_1_chance)
{
    RULE_CASE("rc1");
    static const struct {
        int8_t prestige;
        int base;
    } rows[5] = {{30, 20}, {0, 10}, {-1, 10}, {-3, 9}, {-4, 9}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        rc_base(rows[i].prestige);
        BorlandRand rng;
        int32_t got = rc_run(SEED, 0, &rng);
        BorlandRand r = {SEED};
        int chance = rows[i].base + ref_draw(&r, 30);
        EXPECT_EQ(N(chance), N(tw.game.mission.chance));
        EXPECT_EQ(N(4), N(tw.game.mission.story));
        EXPECT_EQ(N(floor_at(chance * 50, 1000)), N(got));
        EXPECT_EQ(N(r.seed), N(rng.seed));
    }
    RULE_END();
}

// RC-2 (F-2): difficulty 0, 1, 2, 3: -10, 0, +10, 0.
UTEST(mission, RC_2_difficulty)
{
    RULE_CASE("rc2");
    static const int adds[4] = {-10, 0, 10, 0};
    for (int16_t d = 0; d < 4; d++) {
        rc_base(30);
        g_prefs.difficulty = d;
        BorlandRand rng;
        (void)rc_run(SEED, 0, &rng);
        BorlandRand r = {SEED};
        int chance = 20 + ref_draw(&r, 30) + adds[d];
        EXPECT_EQ(N(chance), N(tw.game.mission.chance));
    }
    g_prefs.difficulty = 1;
    RULE_END();
}

// RC-3 (F-2; GD §13: the chance in a byte): prestige -90 at difficulty 0, active 0: the byte ECh +
// the draw - 10 (E2h + d), the reward at least 11,300; story -1.
UTEST(mission, RC_3_byte)
{
    RULE_CASE("rc3");
    rc_base(-90);
    g_prefs.difficulty = 0;
    tw.game.mission.active = 0;
    BorlandRand rng;
    int32_t got = rc_run(SEED, 0, &rng);
    BorlandRand r = {SEED};
    int chance = 0xE2 + ref_draw(&r, 30);
    EXPECT_EQ(N(chance), N(tw.game.mission.chance));
    EXPECT_GE(N(got), N(11300));
    EXPECT_EQ(N(chance * 50), N(got));
    EXPECT_EQ(N(-1), N(tw.game.mission.story));
    g_prefs.difficulty = 1;
    RULE_END();
}

// RC-4 (F-2): a ship, ship type FFh drawn (r x 8) / 8000h after the chance, stored, plus its
// entry (two draws); 0, 6, 10, 11 plus 3500, 20000, 0, 1500 (one draw).
UTEST(mission, RC_4_ship_types)
{
    RULE_CASE("rc4");
    static const int16_t types[5] = {0xFF, 0, 6, 10, 11};
    for (int i = 0; i < 5; i++) {
        rc_base(30);
        tw.game.mission.ship_type = types[i];
        BorlandRand rng;
        int32_t got = rc_run(SEED, 0, &rng);
        BorlandRand r = {SEED};
        int chance = 20 + ref_draw(&r, 30);
        int16_t type = types[i] == 0xFF ? ref_draw(&r, 8) : types[i];
        EXPECT_EQ(N(type), N(tw.game.mission.ship_type));
        EXPECT_EQ(N(floor_at(chance * 50 + ship_pay[type], 1000)), N(got));
        EXPECT_EQ(N(r.seed), N(rng.seed));
    }
    RULE_END();
}

// RC-5 (F-2): a port mission (flags 1), ship type 3; planet 5, 7, 0: ship type FFh; + 500 +
// 20,800 + 800, + 500 + 29,100 + 0, + 500 + 0 + 600; one draw.
UTEST(mission, RC_5_port)
{
    RULE_CASE("rc5");
    static const struct {
        int8_t planet;
        int32_t add;
    } rows[3] = {{5, 500 + 20800 + 800}, {7, 500 + 29100}, {0, 500 + 600}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        rc_base(30);
        tw.game.mission.flags = 1;
        tw.game.mission.ship_type = 3;
        tw.game.mission.planet = rows[i].planet;
        BorlandRand rng;
        int32_t got = rc_run(SEED, 0, &rng);
        BorlandRand r = {SEED};
        int chance = 20 + ref_draw(&r, 30);
        EXPECT_EQ(N(0xFF), N(tw.game.mission.ship_type));
        EXPECT_EQ(N(chance * 50 + rows[i].add), N(got));
        EXPECT_EQ(N(r.seed), N(rng.seed));
    }
    RULE_END();
}

// RC-6 (F-2; GD §13: the delivery's leg from the pick-up planet): flags 5, planet 2, planet2 6:
// + 500 + 8,300 + 700 + 0 + 700 + 2,250.
UTEST(mission, RC_6_delivery)
{
    RULE_CASE("rc6");
    rc_base(30);
    tw.game.mission.flags = 5;
    tw.game.mission.planet = 2;
    tw.game.mission.planet2 = 6;
    BorlandRand rng;
    int32_t got = rc_run(SEED, 0, &rng);
    BorlandRand r = {SEED};
    int chance = 20 + ref_draw(&r, 30);
    EXPECT_EQ(N(chance * 50 + 500 + 8300 + 700 + 0 + 700 + 2250), N(got));
    EXPECT_EQ(N(r.seed), N(rng.seed));
    RULE_END();
}

// RC-7 (F-2): ship type 10 (0), the bonus making the sum 999, 1000, 1001, -10^6 and one past
// 2^31 - 1: 1000, 1000, 1001, 1000, 1000.
UTEST(mission, RC_7_floor)
{
    RULE_CASE("rc7");
    BorlandRand r = {SEED};
    int32_t base = (20 + ref_draw(&r, 30)) * 50;
    static const int32_t sums[4] = {999, 1000, 1001, -1000000};
    static const int32_t want[4] = {1000, 1000, 1001, 1000};
    for (int i = 0; i < 4; i++) {
        rc_base(30);
        BorlandRand rng;
        EXPECT_EQ(N(want[i]), N(rc_run(SEED, sums[i] - base, &rng)));
    }
    rc_base(30);
    BorlandRand rng;
    EXPECT_EQ(N(1000), N(rc_run(SEED, INT32_MAX - base + 1, &rng)));
    RULE_END();
}

// ============================================================================== MO: the offer

static uint8_t mo_unpack[15000];

// The offer's sandbox start (CP_283 §4): MS's start without the chain, a current game, the
// offer's World, the save buffer EEh, g_unpack_buf its own 15,000 bytes (ids 3 and 4), the cursor
// hidden once, g_rand at SEED.
static bool mo_begin(const char *leaf)
{
    if (!engine_start() || !content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    if (!target_make(true)) {
        return false;
    }
    fonts_set(false);
    sysmenu_load();
    if (g_panel_last_button == NULL || !mo_cur_make(leaf)) {
        return false;
    }
    memset(save_sf, 0xEE, sizeof save_sf);
    g_save_buffer = save_sf;
    mo_world();
    g_unpack_buf = mo_unpack;
    g_unpack_buf_size = sizeof mo_unpack;
    g_unpack_buf_id = 3;
    g_unpack_last_id = 4;
    g_mouse_hide_count = 1;
    hidden_before = g_mouse_hide_count;
    g_rand.seed = SEED;
    return true;
}

#define MO_CASE(leaf)                                                                              \
    do {                                                                                           \
        SANDBOX_CHECK();                                                                           \
        ASSERT_TRUE(mo_begin(leaf));                                                               \
    } while (0)

// A copy of the sandbox's ART file into inst_root's ART.
static bool art_copy(const char *name)
{
    char from[PATH_LEN + 32];
    char to[PATH_LEN + 32];
    snprintf(from, sizeof from, "%s/ART/%s", game_dir(), name);
    snprintf(to, sizeof to, "%s/ART/%s", inst_root, name);
    size_t n = 0;
    void *b = host_load_file(from, &n);
    if (b == NULL) {
        return false;
    }
    bool ok = host_save_file(to, b, n);
    host_free(b);
    return ok;
}

// After mo_begin: the installation one of the library put writes and copies of the sandbox's
// OPSF.MSH and SCROLL.MSH.
static bool mo_lib(const char *leaf, bool (*put)(void))
{
    return inst_make(leaf) && put() && art_copy("OPSF.MSH") && art_copy("SCROLL.MSH") &&
           content_set_installation(inst_root);
}

static bool temp_exists(void) { return files_access("temp1.sf", 0) == 0; }

// What a call saw during the scroll: the mission and the unpack buffer, TEMP1.SF.
static MISSION seen_m;
static bool seen_ok, seen_temp;
static uint8_t *seen_buf;
static uint16_t seen_size, seen_id, seen_last;

static void mo_note(void)
{
    memcpy(&seen_m, &g_world.game.mission, sizeof seen_m);
    seen_ok = true;
    seen_buf = g_unpack_buf;
    seen_size = g_unpack_buf_size;
    seen_id = g_unpack_buf_id;
    seen_last = g_unpack_last_id;
    seen_temp = temp_exists();
}

// Before an offer: the input drained, the schedule restarting at its first observation, ESC at
// steps 90-93, the log empty, the note cleared, the blocks counted.
static void mo_prepare(void)
{
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
    acts_n = 0;
    for (int i = 90; i < 94; i++) {
        at_key(i, K_ESC);
    }
    opened = false;
    log_n = 0;
    seen_ok = false;
    live_before = mem_test_live();
}

// An offer's keys (CP_283 §4): the cancel box's Enter at 1 when there is one, then the note and
// the scroll's ESC, the answer (Enter: accept, ESC: refuse) one step later.
static void mo_keys(bool cancel, bool accept)
{
    mo_prepare();
    int step = 1;
    if (cancel) {
        at_key(step++, K_ENTER);
    }
    at_call(step, mo_note);
    at_key(step, K_ESC);
    at_key(step + 1, accept ? K_ENTER : K_ESC);
}

// What every offer ends with: the stream after want_rng's draws, jobs, no erase record, the blocks
// + scrolls (More's label each), the hide count, no TEMP1.SF, the save buffer EEh; after a scroll
// g_unpack_buf back with 14,000 bytes and ids 0 (the scroll on g_save_buffer's 22,000 with
// TEMP1.SF), else as mo_begin left it.
static void mo_end(int *utest_result, const BorlandRand *want_rng, int scrolls, int jobs)
{
    acts_n = 0;
    EXPECT_EQ(N(want_rng->seed), N(g_rand.seed));
    EXPECT_EQ(N(jobs), N(g_sf3.port_ledger.jobs));
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(live_before + (size_t)scrolls), N(mem_test_live()));
    EXPECT_EQ(N(hidden_before), N(g_mouse_hide_count));
    EXPECT_FALSE(temp_exists());
    size_t ee = 0;
    for (size_t i = 0; i < sizeof save_sf; i++) {
        ee += save_sf[i] == 0xEE ? 1u : 0u;
    }
    EXPECT_EQ(N(sizeof save_sf), N(ee));
    EXPECT_TRUE(g_save_buffer == save_sf);
    EXPECT_TRUE(g_unpack_buf == mo_unpack);
    if (scrolls != 0) {
        EXPECT_TRUE(seen_ok);
        EXPECT_TRUE(seen_buf == save_sf);
        EXPECT_EQ(N(22000), N(seen_size));
        EXPECT_TRUE(seen_temp);
        EXPECT_EQ(N(14000), N(g_unpack_buf_size));
        EXPECT_EQ(N(0), N(g_unpack_buf_id));
        EXPECT_EQ(N(0), N(g_unpack_last_id));
    } else {
        EXPECT_EQ(N(15000), N(g_unpack_buf_size));
        EXPECT_EQ(N(3), N(g_unpack_buf_id));
        EXPECT_EQ(N(4), N(g_unpack_last_id));
    }
    HostInput in;
    while (host_next_input(&in)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
}

#define MO_END(ref, scrolls, jobs) mo_end(utest_result, (ref), (scrolls), (jobs))

// got equal to want, byte for byte; the named fields on stderr if not.
static bool mission_is(const MISSION *got, const MISSION *want)
{
    if (memcmp(got, want, sizeof *got) == 0) {
        return true;
    }
    const MISSION *m[2] = {got, want};
    for (int i = 0; i < 2; i++) {
        fprintf(stderr,
                "%s: active %u story %d flags %02X state %u planet %d port %u planet2 %u port2 %u "
                "pay (%u, %u) ship_type %d prestige %d chance %u reward %ld\n",
                i == 0 ? "got " : "want", m[i]->active, m[i]->story, m[i]->flags, m[i]->state,
                m[i]->planet, m[i]->port, m[i]->planet2, m[i]->port2, m[i]->pay_planet,
                m[i]->pay_port, m[i]->ship_type, m[i]->prestige, m[i]->chance, (long)m[i]->reward);
    }
    return false;
}

// A port mission's record (flags A3h, F-6): paid at its planet and port, ship type FFh, the
// reward the chance's, 500, the days' and the planet's.
static MISSION want_port(int active, int16_t planet, uint8_t port, int chance)
{
    MISSION m;
    memset(&m, 0, sizeof m);
    m.active = (uint8_t)active;
    m.story = (int16_t)(active - 1);
    m.flags = 0xA3;
    m.planet = (int8_t)planet;
    m.port = port;
    m.pay_planet = (uint8_t)planet;
    m.pay_port = port;
    m.ship_type = 0xFF;
    m.chance = (uint8_t)chance;
    m.reward = floor_at(chance * 50 + 500 + days_of[planet] * 100 + planet_pay[planet], 1000);
    return m;
}

// A delivery's record (flags 27h): paid at the delivery planet; the leg from the pick-up planet
// (0 days) and its reward twice, 2,250.
static MISSION want_delivery(int active, int16_t planet, uint8_t port, int16_t planet2,
                             uint8_t port2, int chance)
{
    MISSION m;
    memset(&m, 0, sizeof m);
    m.active = (uint8_t)active;
    m.story = (int16_t)(active - 1);
    m.flags = 0x27;
    m.planet = (int8_t)planet;
    m.port = port;
    m.planet2 = (uint8_t)planet2;
    m.port2 = port2;
    m.pay_planet = (uint8_t)planet2;
    m.pay_port = port2;
    m.ship_type = 0xFF;
    m.chance = (uint8_t)chance;
    m.reward =
        floor_at(chance * 50 + 500 + days_of[planet] * 100 + 2 * planet_pay[planet] + 2250, 1000);
    return m;
}

// A ship mission's record (GD:PD-55: its planet stored, planet2 0): paid at the dock (2, 0); the
// reward the chance's and the ship type's, + bonus, at least 1000.
static MISSION want_ship(int active, uint8_t flags, int16_t planet, uint8_t port, int16_t type,
                         int16_t prestige, int chance, int32_t bonus)
{
    MISSION m;
    memset(&m, 0, sizeof m);
    m.active = (uint8_t)active;
    m.story = (int16_t)(active - 1);
    m.flags = flags;
    m.planet = (int8_t)planet;
    m.port = port;
    m.pay_planet = 2;
    m.pay_port = 0;
    m.ship_type = type;
    m.prestige = prestige;
    m.chance = (uint8_t)chance;
    m.reward = floor_at(chance * 50 + ship_pay[type] + bonus, 1000);
    return m;
}

static bool mission_zero(void)
{
    MISSION z;
    memset(&z, 0, sizeof z);
    return mission_is(&g_world.game.mission, &z);
}

// MO-1 (F-6): no mission, jobs 0: "NO JOBS AVAILABLE." alone (Enter at 1); no push, no draw, the
// mission and the buffers as they were.
UTEST(mission, MO_1_no_jobs)
{
    MO_CASE("mo1");
    g_sf3.port_ledger.jobs = 0;
    g_world.game.mission.reward = 4321;
    mo_prepare();
    at_key(1, K_ENTER);
    mission_offer(0);
    static const char *const want = "box: NO JOBS AVAILABLE.";
    EXPECT_EQ(N(1), N(log_n));
    EXPECT_STREQ(want, log_names[0]);
    EXPECT_EQ(N(4321), N(g_world.game.mission.reward));
    BorlandRand r = {SEED};
    MO_END(&r, 0, 0);
}

// MO-2 (F-6; GD §13: the job a refusal costs): active 7, reward 999: (a) the cancel box's ESC:
// nothing; (b) Enter with jobs 0: the box, the mission kept; (c) Enter with jobs 2 on entry 15,
// refused: the mission all 0, jobs 1, two draws (the port's and the chance's).
UTEST(mission, MO_2_cancel_box)
{
    for (int c = 0; c < 3; c++) {
        MO_CASE("mo2");
        MISSION *m = &g_world.game.mission;
        m->active = 7;
        m->reward = 999;
        g_sf3.port_ledger.sailor_dice.bonus = 15;
        BorlandRand r = {SEED};
        if (c == 0) {
            mo_prepare();
            at_key(1, K_ESC);
            mission_offer(0);
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_EQ(N(7), N(m->active));
            EXPECT_EQ(N(999), N(m->reward));
            MO_END(&r, 0, 2);
        } else if (c == 1) {
            g_sf3.port_ledger.jobs = 0;
            mo_prepare();
            at_key(1, K_ENTER);
            at_key(2, K_ENTER);
            mission_offer(0);
            EXPECT_EQ(N(1), N(log_n));
            EXPECT_STREQ("box: NO JOBS AVAILABLE.", log_names[0]);
            EXPECT_EQ(N(7), N(m->active));
            EXPECT_EQ(N(999), N(m->reward));
            MO_END(&r, 0, 0);
        } else {
            mo_keys(true, false);
            mission_offer(0);
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_TRUE(mission_zero());
            ref_skip(&r, 2);
            MO_END(&r, 1, 1);
        }
    }
}

// MO-3 (F-6; GD §13: the marks every offer clears): entry 15 (PA5, NP5), done[3] 7, accepted:
// active 16, story 15, flags A3h, planet 5, port 0 (a draw), pay (5, 0), ship type FFh, the reward
// chance x 50 + 22,100, done[] 0; the bonus the third draw's (week_mission_pick).
UTEST(mission, MO_3_port_mission)
{
    MO_CASE("mo3");
    g_sf3.port_ledger.sailor_dice.bonus = 15;
    g_world.game.mission.done[3] = 7;
    mo_keys(false, true);
    mission_offer(0);
    BorlandRand r = {SEED};
    uint8_t port = ref_port(&r, 5);
    int chance = 20 + ref_draw(&r, 30);
    int16_t bonus = ref_draw(&r, 36);
    EXPECT_EQ(N(0), N(port));
    MISSION want = want_port(16, 5, 0, chance);
    EXPECT_EQ(N(chance * 50 + 22100), N(want.reward));
    EXPECT_TRUE(mission_is(&seen_m, &want));
    EXPECT_TRUE(mission_is(&g_world.game.mission, &want));
    EXPECT_EQ(N(bonus), N(g_sf3.port_ledger.sailor_dice.bonus));
    EXPECT_EQ(N(0), N(log_n));
    MO_END(&r, 1, 1);
}

// MO-4 (F-6): entry 13 (PR0): port 0 by the tag, no port draw; entry 10 (PR1): port 1, pay (1, 1);
// entry 0 (no tag): the planet the pick's, the port by its table. Refused.
UTEST(mission, MO_4_ports)
{
    static const uint8_t entries[3] = {13, 10, 0};
    for (int i = 0; i < 3; i++) {
        MO_CASE("mo4");
        g_sf3.port_ledger.sailor_dice.bonus = entries[i];
        mo_keys(false, false);
        mission_offer(0);
        BorlandRand r = {SEED};
        int16_t planet = 1;
        uint8_t port = entries[i] == 10 ? 1 : 0;
        if (entries[i] == 0) {
            planet = ref_pick(&r, 2, 0xFF);
            port = ref_port(&r, planet);
        }
        int chance = 20 + ref_draw(&r, 30);
        MISSION want = want_port(entries[i] + 1, planet, port, chance);
        EXPECT_TRUE(mission_is(&seen_m, &want));
        EXPECT_TRUE(mission_zero());
        MO_END(&r, 1, 1);
    }
}

// MO-5 (F-6; GD §13): entry 20 (PA0, PB5): flags 27h, (0, 0), planet2 5, port2 a draw, pay (5,
// 0), the reward chance x 50 + 3,950; entry 23 (no tag): planet2 the pick's, neither the planet nor
// the dock's 2. Refused. [DR-1.0.1 #288] A third row: entry 23 on the first seed whose picks give
// planet2 1 (two ports) and its port draw 1: port2 and the pay's port 1 (the audit's DEL-990ad788
// leaves port2 0).
static uint32_t mo5_seed(void)
{
    for (uint32_t s = 1; s < 0x8000000u; s++) {
        BorlandRand r = {s};
        int16_t planet = ref_pick(&r, 2, 0xFF);
        (void)ref_port(&r, planet);
        int16_t planet2 = ref_pick(&r, 2, planet);
        if (planet2 == 1 && ref_port(&r, planet2) == 1) {
            return s;
        }
    }
    return 0;
}

UTEST(mission, MO_5_delivery)
{
    // [DR-1.0.1 #288]
    for (int i = 0; i < 3; i++) {
        MO_CASE("mo5");
        // [DR-1.0.1 #288]
        uint32_t seed = SEED;
        if (i == 2) { // [DR-1.0.1 #288]
            seed = mo5_seed();
            ASSERT_NE(N(0), N(seed));
            g_rand.seed = seed;
        }
        g_sf3.port_ledger.sailor_dice.bonus = i == 0 ? 20 : 23;
        mo_keys(false, false);
        mission_offer(0);
        // [DR-1.0.1 #288]
        BorlandRand r = {seed};
        int16_t planet = i == 0 ? 0 : ref_pick(&r, 2, 0xFF);
        uint8_t port = ref_port(&r, planet);
        int16_t planet2 = i == 0 ? 5 : ref_pick(&r, 2, planet);
        uint8_t port2 = ref_port(&r, planet2);
        int chance = 20 + ref_draw(&r, 30);
        MISSION want = want_delivery(i == 0 ? 21 : 24, planet, port, planet2, port2, chance);
        if (i == 0) {
            EXPECT_EQ(N(chance * 50 + 3950), N(want.reward));
        }
        if (i == 2) { // [DR-1.0.1 #288]
            EXPECT_EQ(N(1), N(planet2));
            EXPECT_EQ(N(1), N(port2));
        }
        EXPECT_NE(N(planet), N(planet2));
        EXPECT_NE(N(2), N(planet2));
        EXPECT_TRUE(mission_is(&seen_m, &want));
        MO_END(&r, 1, 1);
    }
}

// MO-6 (F-6, F-7; GD:PD-55, AC-32): ship entries 27 (PA4), 24, 28 (PA5, RW500, PT5, SH1), 31
// (RB2000, SH1), 34, 26, accepted: the kind draw made and replaced, flags 10h, 10h, 40h, 40h, 20h,
// 80h; the planet PA or the pick's stored, planet2 0, pay (2, 0); 28 prestige 5, ship type 1, the
// reward 2000; 31 chance x 50 + 6,000; the text names CHANDOS (27) and ANADIA for ~PLANET~
// (planet2 0, 24); every other field and the draws as the original's.
UTEST(mission, MO_6_ship_planet)
{
    static const struct {
        uint8_t entry, flags;
        int16_t pa, type, prestige;
        int32_t rb, rw;
        const char *name;
    } rows[6] = {{27, 0x10, 4, -1, 0, 0, 0, "CHANDOS"}, {24, 0x10, -1, -1, 0, 0, 0, "ANADIA"},
                 {28, 0x40, 5, 1, 5, 0, 500, NULL},     {31, 0x40, -1, 1, 0, 2000, 0, NULL},
                 {34, 0x20, -1, -1, 0, 0, 0, NULL},     {26, 0x80, -1, -1, 0, 0, 0, NULL}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        MO_CASE("mo6");
        g_sf3.port_ledger.sailor_dice.bonus = rows[i].entry;
        mo_keys(false, true);
        mission_offer(0);
        BorlandRand r = {SEED};
        (void)ref_draw(&r, 4);
        int16_t planet = rows[i].pa >= 0 ? rows[i].pa : ref_pick(&r, 2, 0xFF);
        uint8_t port = ref_port(&r, planet);
        int chance = 20 + ref_draw(&r, 30);
        int16_t type = rows[i].type >= 0 ? rows[i].type : ref_draw(&r, 8);
        MISSION want = want_ship(rows[i].entry + 1, rows[i].flags, planet, port, type,
                                 rows[i].prestige, chance, rows[i].rb);
        if (rows[i].rw != 0) {
            want.reward = floor_at(rows[i].rw + rows[i].rb, 2000);
            EXPECT_EQ(N(2000), N(want.reward));
        }
        if (rows[i].entry == 31) {
            EXPECT_EQ(N(chance * 50 + 6000), N(want.reward));
        }
        (void)ref_draw(&r, 36);
        EXPECT_TRUE(mission_is(&seen_m, &want));
        EXPECT_TRUE(mission_is(&g_world.game.mission, &want));
        if (rows[i].name != NULL) {
            static char text[BLOCK];
            memset(text, 0, sizeof text);
            (void)mission_text_build(&g_world, text);
            EXPECT_TRUE(strstr(text, rows[i].name) != NULL);
        }
        MO_END(&r, 1, 1);
    }
}

// MO-7 (F-6): docked at planet 5 with bonus 5 (entry 5: NP5): the picks 15 (NP5 again) and 13: the
// last read's tags (13: PA1, PR0), active 14. Accepted.
UTEST(mission, MO_7_not_planet)
{
    Dr d[2] = {{36, 15, 15}, {36, 13, 13}};
    uint32_t seed = seed_for(d, 2);
    MO_CASE("mo7");
    ASSERT_NE(N(0), N(seed));
    g_world.dgroup.dock_planet = 5;
    g_sf3.port_ledger.sailor_dice.bonus = 5;
    g_rand.seed = seed;
    mo_keys(false, true);
    mission_offer(0);
    BorlandRand r = {seed};
    ref_skip(&r, 2);
    int chance = 20 + ref_draw(&r, 30);
    MISSION want = want_port(14, 1, 0, chance);
    EXPECT_TRUE(mission_is(&seen_m, &want));
    (void)ref_draw(&r, 36);
    MO_END(&r, 1, 1);
}

// MO-8 (F-6): bonus 0 and 35: active 1 and 36 without a pick; 36 and FFh: a pick first (13 on the
// seed), active its + 1. Refused.
UTEST(mission, MO_8_active_bounds)
{
    static const uint8_t bonuses[4] = {0, 35, 36, 0xFF};
    Dr d[1] = {{36, 13, 13}};
    uint32_t seed13 = seed_for(d, 1);
    for (int i = 0; i < 4; i++) {
        MO_CASE("mo8");
        ASSERT_NE(N(0), N(seed13));
        uint32_t seed = bonuses[i] >= 36 ? seed13 : SEED;
        g_rand.seed = seed;
        g_sf3.port_ledger.sailor_dice.bonus = bonuses[i];
        mo_keys(false, false);
        mission_offer(0);
        BorlandRand r = {seed};
        MISSION want;
        if (bonuses[i] == 0) {
            int16_t planet = ref_pick(&r, 2, 0xFF);
            uint8_t port = ref_port(&r, planet);
            want = want_port(1, planet, port, 20 + ref_draw(&r, 30));
        } else if (bonuses[i] == 35) {
            (void)ref_draw(&r, 4);
            uint8_t port = ref_port(&r, 1);
            int chance = 20 + ref_draw(&r, 30);
            want = want_ship(36, 0x80, 1, port, ref_draw(&r, 8), 0, chance, 0);
        } else {
            EXPECT_EQ(N(13), N(ref_draw(&r, 36)));
            want = want_port(14, 1, 0, 20 + ref_draw(&r, 30));
        }
        EXPECT_TRUE(mission_is(&seen_m, &want));
        MO_END(&r, 1, 1);
    }
}

// MO-9 (F-6; GD:RL-4, §13 "Designed but never run": modes 1 and 2 as code): lib D, docked at 0,
// bonus 35 (d35, type 6: the kind drawn): tavern_action(2, 1), hall_action(3, NULL, 1) and
// hall_action(6, NULL, 1) on a first draw at 6000h or more give flags 80h, 80h, 40h; below 2000h
// 10h each. Refused.
UTEST(mission, MO_9_modes)
{
    Dr hi[1] = {{0, 0x6000, 0x7FFF}};
    Dr lo[1] = {{0, 0, 0x1FFF}};
    const uint32_t seeds[2] = {seed_for(hi, 1), seed_for(lo, 1)};
    static const uint8_t want_flags[2][3] = {{0x80, 0x80, 0x40}, {0x10, 0x10, 0x10}};
    for (int s = 0; s < 2; s++) {
        for (int call = 0; call < 3; call++) {
            MO_CASE("mo9");
            ASSERT_NE(N(0), N(seeds[s]));
            ASSERT_TRUE(mo_lib("mo9", lib_d));
            g_world.dgroup.dock_planet = 0;
            g_sf3.port_ledger.sailor_dice.bonus = 35;
            g_rand.seed = seeds[s];
            mo_keys(false, false);
            if (call == 0) {
                tavern_action(2, 1);
            } else {
                hall_action((int16_t)(call == 1 ? 3 : 6), NULL, 1);
            }
            ASSERT_TRUE(seen_ok);
            EXPECT_EQ(N(want_flags[s][call]), N(seen_m.flags));
            BorlandRand r = {seeds[s]};
            (void)brand_rand(&r);
            int16_t planet = ref_pick(&r, 0, 0xFF);
            (void)ref_port(&r, planet);
            ref_skip(&r, 2);
            EXPECT_EQ(N(planet), N(seen_m.planet));
            EXPECT_EQ(N(0), N(log_n));
            MO_END(&r, 1, 1);
        }
    }
}

// MO-10 (F-6; C3:AD-4): entry 15, a call during the scroll: g_unpack_buf g_save_buffer with
// 22,000 bytes, TEMP1.SF present, the ids 1 and 1 (the first given out after the swap's 0, 3 and 4
// before: CM-7's); after: the pointer back, 14,000 (from 15,000), the ids 0.
UTEST(mission, MO_10_buffers)
{
    MO_CASE("mo10");
    g_sf3.port_ledger.sailor_dice.bonus = 15;
    mo_keys(false, false);
    mission_offer(0);
    ASSERT_TRUE(seen_ok);
    EXPECT_TRUE(seen_buf == g_save_buffer);
    EXPECT_EQ(N(22000), N(seen_size));
    EXPECT_TRUE(seen_temp);
    EXPECT_EQ(N(1), N(seen_id));
    EXPECT_EQ(N(1), N(seen_last));
    EXPECT_TRUE(g_unpack_buf == mo_unpack);
    EXPECT_EQ(N(14000), N(g_unpack_buf_size));
    BorlandRand r = {SEED};
    ref_skip(&r, 2);
    MO_END(&r, 1, 1);
}

// MO-11 (F-6): lib D, docked at 0, bonus 0-4 (RW 1999, 2001, 1 with RB 1999, -1, 65536): the
// reward 2000, 2001, 2000, 2000, 65,536. Refused.
UTEST(mission, MO_11_tag_reward)
{
    static const int32_t want[5] = {2000, 2001, 2000, 2000, 65536};
    for (uint8_t b = 0; b < 5; b++) {
        MO_CASE("mo11");
        ASSERT_TRUE(mo_lib("mo11", lib_d));
        g_world.dgroup.dock_planet = 0;
        g_sf3.port_ledger.sailor_dice.bonus = b;
        mo_keys(false, false);
        mission_offer(0);
        ASSERT_TRUE(seen_ok);
        EXPECT_EQ(N(want[b]), N(seen_m.reward));
        EXPECT_EQ(N(0x40), N(seen_m.flags));
        BorlandRand r = {SEED};
        (void)ref_draw(&r, 4);
        int16_t planet = ref_pick(&r, 0, 0xFF);
        (void)ref_port(&r, planet);
        ref_skip(&r, 2);
        MO_END(&r, 1, 1);
    }
}

// MO-12 (F-6, F-8 (e)): lib D, docked at 2, bonus 0: the not_planet loop ends on d35 (at most 35
// entries counted), no fatal; active 36, the kind's flag. Refused.
UTEST(mission, MO_12_loop_ends)
{
    MO_CASE("mo12");
    ASSERT_TRUE(mo_lib("mo12", lib_d));
    g_sf3.port_ledger.sailor_dice.bonus = 0;
    mo_keys(false, false);
    mission_offer(0);
    BorlandRand r = {SEED};
    int picks = 0;
    while (ref_draw(&r, 36) != 35) {
        picks++;
    }
    int16_t kind = ref_draw(&r, 4);
    int16_t planet = ref_pick(&r, 2, 0xFF);
    uint8_t port = ref_port(&r, planet);
    int chance = 20 + ref_draw(&r, 30);
    int16_t type = ref_draw(&r, 8);
    MISSION want = want_ship(36, (uint8_t)(0x10 << kind), planet, port, type, 0, chance, 0);
    fprintf(stderr, "MO-12: %d picks before 35\n", picks);
    EXPECT_TRUE(mission_is(&seen_m, &want));
    MO_END(&r, 1, 1);
}

// ============================================================================== [DR-1.0.1 #288]
// Crafted libraries for the audit's survivors (CP_288 §4).

// A library cut inside entry 1's offset: 6 bytes, entry 0's offset 02h 00h '@' 'A' (the bytes at
// 0 also a length word 2 and "@A"), entry 1's two bytes 0.
static bool lib_cut_put(void)
{
    static const uint8_t cut[6] = {2, 0, '@', 'A', 0, 0};
    memcpy(lib_buf, cut, sizeof cut);
    lib_n = sizeof cut;
    return lib_save();
}

// A library of 65,541 bytes: entry 0 at 10000h (a length word 3, "0@E"), entry 1 at 8 (a length
// word 4, "@A@B").
static uint8_t lib_far[0x10000 + 5];

static bool lib_far_put(void)
{
    memset(lib_far, 0, sizeof lib_far);
    static const uint8_t table[8] = {0x00, 0x00, 0x01, 0x00, 0x08, 0x00, 0x00, 0x00};
    memcpy(lib_far, table, sizeof table);
    static const uint8_t e1[6] = {4, 0, '@', 'A', '@', 'B'};
    memcpy(lib_far + 8, e1, sizeof e1);
    static const uint8_t e0[5] = {3, 0, '0', '@', 'E'};
    memcpy(lib_far + 0x10000, e0, sizeof e0);
    char path[PATH_LEN + 16];
    snprintf(path, sizeof path, "%s/STORY.LIB", inst_root);
    return host_save_file(path, lib_far, sizeof lib_far);
}

// SL-11 (F-1, F-8 (d)): the offset as the file gives it. The cut library's entry 1: its offset's
// two bytes read, the two past the file's end 0 (F-8 (d)): offset 0, so the length word 2 and "@A"
// at 0: "A" (the audit's CONST-4afd88be starts byte 2 at FFh: an offset past the file, nothing
// read, nothing written). The far library's entry 0 at 10000h: "E" (CONST-dc691223 takes byte 3
// for byte 2: offset 0, its length word 0, nothing written); its entry 1, "@A@B", copied from past
// the first '@': "A@B" (CONST-7bce31ae searches from index 1: "B").
UTEST(mission, SL_11_offsets)
{
    ASSERT_TRUE(rule_begin_lib("sl11a", lib_cut_put));
    load(1);
    EXPECT_TRUE(dst_is("A"));
    RULE_END();
    ASSERT_TRUE(rule_begin_lib("sl11b", lib_far_put));
    load(0);
    EXPECT_TRUE(dst_is("E"));
    load(1);
    EXPECT_TRUE(dst_is("A@B"));
    RULE_END();
}

// Lib F: f0 a port mission at planet 3, f1 a delivery from planet 0 to planet 3; planet 3 has no
// port (the original's table at 4831h: 1, 2, 1, 0, 0, 1, 1, 0).
static bool lib_f_put(void)
{
    lib_begin(2);
    lib_text(0, "0~PA3~@T");
    lib_text(1, "1~PA0~~PB3~@T");
    return lib_save();
}

// MO-13 (F-6; TA:§4.10): a planet without ports takes port 0 with no draw. Lib F, docked at (2, 0),
// refused: bonus 0 (f0): planet 3, port 0, pay (3, 0), the chance's draw alone (the audit's
// CONST-6620a454 stores port FFh); bonus 1 (f1): the pick-up planet 0 and its port's draw, planet2
// 3 and port2 0 with no draw, pay (3, 0) (CONST-2d64ea61 draws over 0 ports, CONST-ed4475fc stores
// port2 1).
UTEST(mission, MO_13_no_ports)
{
    ASSERT_EQ(N(0), N(ports_of[3]));
    for (uint8_t b = 0; b < 2; b++) {
        MO_CASE("mo13");
        ASSERT_TRUE(mo_lib("mo13", lib_f_put));
        g_sf3.port_ledger.sailor_dice.bonus = b;
        mo_keys(false, false);
        mission_offer(0);
        BorlandRand r = {SEED};
        MISSION want;
        if (b == 0) {
            int chance = 20 + ref_draw(&r, 30);
            want = want_port(1, 3, 0, chance);
        } else {
            uint8_t port = ref_port(&r, 0);
            int chance = 20 + ref_draw(&r, 30);
            want = want_delivery(2, 0, port, 3, 0, chance);
        }
        EXPECT_TRUE(mission_is(&seen_m, &want));
        EXPECT_TRUE(mission_zero());
        MO_END(&r, 1, 1);
    }
}

#endif // SPACE_MISSION_EXITS

// ============================================================================== exit paths

#ifdef SPACE_MISSION_EXITS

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

// The rule start on lib A, the shutdown handlers set.
static void rule_exit_begin(const char *leaf)
{
    if (!rule_begin(leaf, false)) {
        exit(98);
    }
    shutdown_init();
}

// story_load_text of lib A's entry story, the fatal expected.
static void load_exit(const char *id, int16_t story)
{
    mark(id);
    tw.game.mission.story = story;
    story_load_text(&tw, dst, &tw.game.mission);
    fatal_returned();
}

// X-1 (F-8 (c)): a length word of 1,800.
UTEST(mission_exit, X_1_length_1800)
{
    (void)utest_result;
    rule_exit_begin("x1");
    load_exit("X-1", 9);
}

// X-2 (F-8 (c)): a length word of FFFFh.
UTEST(mission_exit, X_2_length_ffff)
{
    (void)utest_result;
    rule_exit_begin("x2");
    load_exit("X-2", 10);
}

// X-3 (F-8 (c)): 1,799 bytes without '@': the step past the terminator reads index 1,800.
UTEST(mission_exit, X_3_no_at_1799)
{
    (void)utest_result;
    rule_exit_begin("x3");
    load_exit("X-3", 11);
}

// X-4 (F-8 (c)): a tag opened at 1,795 of 1,799, unclosed: its scan reads index 1,800.
UTEST(mission_exit, X_4_tag_unclosed)
{
    (void)utest_result;
    rule_exit_begin("x4");
    load_exit("X-4", 12);
}

// X-5 (F-8 (c)): a tag of 256 characters: its NUL past g_sprintf_buf.
UTEST(mission_exit, X_5_tag_256)
{
    (void)utest_result;
    rule_exit_begin("x5");
    load_exit("X-5", 13);
}

// X-6 (F-8 (c)): e0's ~PLANETA~ at planet 8.
UTEST(mission_exit, X_6_planeta_8)
{
    (void)utest_result;
    rule_exit_begin("x6");
    tw.game.mission.planet = 8;
    load_exit("X-6", 0);
}

// X-7 (F-8 (c)): e0's ~PLANETB~ at planet2 8.
UTEST(mission_exit, X_7_planetb_8)
{
    (void)utest_result;
    rule_exit_begin("x7");
    tw.game.mission.planet2 = 8;
    load_exit("X-7", 0);
}

// X-8 (F-8 (c)): e7 with 1,793 'B's at reward 12345678: the write at dst index 1,800.
UTEST(mission_exit, X_8_dst_1801)
{
    (void)utest_result;
    rule_exit_begin("x8");
    tw.game.mission.reward = 12345678;
    load_exit("X-8", 14);
}

// mission_text_build of tw on story into dst zeroed, the fatal expected.
static void build_exit(const char *id, int16_t story)
{
    memset(dst, 0, sizeof dst);
    tw.game.mission.story = story;
    mark(id);
    (void)mission_text_build(&tw, dst);
    fatal_returned();
}

// X-9 (F-8 (c)): e7 at reward 12345678 fills the block: no NUL before the first append.
UTEST(mission_exit, X_9_build_no_nul)
{
    (void)utest_result;
    rule_exit_begin("x9");
    tw.game.mission.reward = 12345678;
    build_exit("X-9", 7);
}

// X-10 (F-8 (c)): a story of 1,719 'D's: the build's NUL at index 1,800.
UTEST(mission_exit, X_10_build_1800)
{
    (void)utest_result;
    rule_exit_begin("x10");
    build_exit("X-10", 15);
}

// X-11 (F-8 (c)): pay (0, 16): the port name index 16.
UTEST(mission_exit, X_11_port_index_16)
{
    (void)utest_result;
    rule_exit_begin("x11");
    tw.game.mission.pay_planet = 0;
    tw.game.mission.pay_port = 16;
    build_exit("X-11", 3);
}

// X-12 (F-8 (c), R-2): advance 8, "A" x 14 + " B": the back-up below the page's first character.
UTEST(mission_exit, X_12_backup_below)
{
    (void)utest_result;
    if (!engine_start() || !target_make(false)) {
        exit(98);
    }
    shutdown_init();
    fonts_set(true);
    static uint8_t img[9 + 64];
    img[4] = 8;
    img[6] = 8;
    static char text[32] = "AAAAAAAAAAAAAA B";
    mark("X-12");
    (void)scroll_text_page(text, 10, 20, img);
    fatal_returned();
}

// The sandbox start of the scroll's exits (MS's without the chain), or the skip's exit 0.
static void ms_exit_begin(void)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!engine_start() || !content_set_installation(game_dir())) {
        exit(98);
    }
    lib_init(3);
    shutdown_init();
    if (!target_make(true)) {
        exit(98);
    }
    fonts_set(false);
    sysmenu_load();
    if (g_panel_last_button == NULL) {
        exit(98);
    }
    g_panel_last_button->next = NULL;
    g_world.game.mission.active = 1;
    g_world.game.mission.story = 15;
    g_world.game.mission.pay_planet = 2;
    g_unpack_buf_id = 0;
    g_unpack_last_id = 0;
    static uint8_t big[BIG_UNPACK];
    g_unpack_buf = big;
    g_unpack_buf_size = BIG_UNPACK;
}

// X-13 (F-8 (a)): no panel button, ESC at step 1: the close reads g_panel_last_button.
UTEST(mission_exit, X_13_no_panel_at_close)
{
    (void)utest_result;
    ms_exit_begin();
    g_panel_last_button = NULL;
    at_key(1, K_ESC);
    mark("X-13");
    mission_text_show();
    fatal_returned();
}

// X-14 (F-1): the "stryb t" block refused (the call's first allocation): error_exit(139h).
UTEST(mission_exit, X_14_stryb_refused)
{
    (void)utest_result;
    rule_exit_begin("x14");
    mem_test_fail_alloc(1);
    load_exit("X-14", 0);
}

// X-15 (F-4): the "story" block refused, the third allocation (button_panel_redraw's OPSF.MSH and
// the scroll's load before it): error_exit(251h).
UTEST(mission_exit, X_15_story_refused)
{
    (void)utest_result;
    ms_exit_begin();
    mem_test_fail_alloc(3);
    mark("X-15");
    mission_text_show();
    fatal_returned();
}

// [DR-1.0.1 #283] T-6.3's exits (CP_283 §4, D-11).

// story_read_tags of the entry, the fatal expected.
static void tags_exit(const char *id, int16_t index)
{
    STORY_TAGS t;
    mark(id);
    story_read_tags(&t, index);
    fatal_returned();
}

// X-16 (F-8 (c); TA-1.0.1.9 §4.10, GD:RL-4: story entry 36): the sandbox's entry 36, the file's
// last: 11 bytes and no '@' in them.
UTEST(mission_exit, X_16_entry_36)
{
    (void)utest_result;
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!rule_begin("x16", true)) {
        exit(98);
    }
    shutdown_init();
    tags_exit("X-16", 36);
}

// X-17 (F-8 (c)): b8, '@' at index 250: past the window.
UTEST(mission_exit, X_17_at_250)
{
    (void)utest_result;
    if (!rule_begin_lib("x17", lib_b)) {
        exit(98);
    }
    shutdown_init();
    tags_exit("X-17", 8);
}

// X-18 (F-8 (c)): b9, a value of 10 characters: its NUL past the 10-byte local.
UTEST(mission_exit, X_18_value_10)
{
    (void)utest_result;
    if (!rule_begin_lib("x18", lib_b)) {
        exit(98);
    }
    shutdown_init();
    tags_exit("X-18", 9);
}

// X-19 (F-8 (c), R-2): b15, the file's last (11 bytes after its type), g_sprintf_buf '@' first:
// the scan reaches index 11, past the bytes read, where the stale '@' lies.
UTEST(mission_exit, X_19_window_11)
{
    (void)utest_result;
    if (!rule_begin_lib("x19", lib_b)) {
        exit(98);
    }
    shutdown_init();
    memset(g_sprintf_buf, '@', sizeof g_sprintf_buf);
    tags_exit("X-19", 15);
}

// The reward on tw (positions, a party of prestige 30) with the mission's flags, ship type and
// planet, the fatal expected.
static void reward_exit(const char *id, uint8_t flags, int16_t ship_type, int8_t planet)
{
    if (!rule_begin_lib(id, lib_b)) {
        exit(98);
    }
    shutdown_init();
    space_put(&tw);
    static PARTY party;
    party.crew[0].prestige = 30;
    tw.game.mission.active = 5;
    tw.game.mission.flags = flags;
    tw.game.mission.ship_type = ship_type;
    tw.game.mission.planet = planet;
    BorlandRand rng = {SEED};
    mark(id);
    (void)mission_reward_compute(&tw, &party, 0, &rng);
    fatal_returned();
}

// X-20, X-21 (F-8 (c)): a ship's type 12, -1 (FFFFh: no draw).
UTEST(mission_exit, X_20_ship_type_12)
{
    (void)utest_result;
    reward_exit("X-20", 0, 12, 0);
}

UTEST(mission_exit, X_21_ship_type_minus_1)
{
    (void)utest_result;
    reward_exit("X-21", 0, -1, 0);
}

// X-22, X-23 (F-8 (c)): a port mission's planet 8, -1 (FFh: the unported sys_x branch).
UTEST(mission_exit, X_22_planet_8)
{
    (void)utest_result;
    reward_exit("X-22", 1, 3, 8);
}

UTEST(mission_exit, X_23_planet_minus_1)
{
    (void)utest_result;
    reward_exit("X-23", 1, 3, -1);
}

// The offer on the library put writes (no sandbox): a current game, the offer's World docked at
// (2, 0), the ledger's bonus, the fatal expected before any box.
static void offer_exit(const char *id, bool (*put)(void), uint8_t bonus)
{
    if (!engine_start() || !inst_make(id) || !put() || !content_set_installation(inst_root) ||
        !mo_cur_make(id)) {
        exit(98);
    }
    shutdown_init();
    mo_world();
    g_sf3.port_ledger.sailor_dice.bonus = bonus;
    mark(id);
    mission_offer(0);
    fatal_returned();
}

// X-24-X-26 (F-8 (c)): b10 a ship's PA 8, b11 a delivery's PB 8, b12 a port mission's PA 8: the
// ports read past the table.
UTEST(mission_exit, X_24_ship_pa_8)
{
    (void)utest_result;
    offer_exit("X-24", lib_b, 10);
}

UTEST(mission_exit, X_25_delivery_pb_8)
{
    (void)utest_result;
    offer_exit("X-25", lib_b, 11);
}

UTEST(mission_exit, X_26_port_pa_8)
{
    (void)utest_result;
    offer_exit("X-26", lib_b, 12);
}

// X-27 (F-8 (c)): b13, PA 8 with PR 0: no ports read, planet 8 stored; the reward's.
UTEST(mission_exit, X_27_port_pr_planet_8)
{
    (void)utest_result;
    offer_exit("X-27", lib_b, 13);
}

// X-28 (F-8 (e)): lib C, every entry with NP2, docked at 2: the loop has read all 36.
UTEST(mission_exit, X_28_loop_every_entry)
{
    (void)utest_result;
    offer_exit("X-28", lib_c, 0);
}

#endif // SPACE_MISSION_EXITS

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_mission: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
