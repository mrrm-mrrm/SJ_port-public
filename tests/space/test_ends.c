// [DR-1.0.1 #233] [DR-1.0.1 #339] space.ends (TA-1.0.1.8 §4.1, §4.4, §4.8, §8, §10 T-3.6, AD-4,
// AD-7, AD-9, AD-15, AD-17, AD-23; GD-1.0.1 RL-1, RL-22, PD-4, PD-53, PD-68, PD-80, AC-32, Q-15;
// coding plan CP_233 §4): game/space's encounter_award_captain, crew_hp_reload_split,
// combat_disengage and board_enemy_ship up to its exec (SJ_decomp src/sf3/CODE_09FC.c, CODE_0BC5.c,
// OVL01.c and SF3's disassembly; docs/game/sf3-navigation.md "Combat instruments, rest, rewards",
// docs/game/sf3-disk.md "The crew split after disengaging", docs/game/sf3-combat.md "Spelljamming",
// "Quirks"; CP_233 F-1 to F-11's readings written in as literals). The wreck's own rows are
// space.collide's.
//
// AW and RS run the two rule functions on static local World and PARTY copies (TA-1.0.1.8 AD-4),
// RS with its crew file in SCRATCH/<case>/current. DG, WD, BD and TRC run on the globals from
// begin: every module's program image, virtual time on a fixed clock, the identity font (advance
// 4) for every font, a 320 x 200 target current, the subscriber logging "line XX: <text>" with the
// hex colour each line is drawn in, "box: <text>", "log begin", "log: <text>" and "log end"
// ([maintenance #389] no hook). The party (party_base): the captain "KARA" NUL-ended,
// officers ids 1-10 with hp 10-19, crew_alive 30, bridge positions {1, 2, 0, 4, 0, 6}. The crew
// files come from crw_make (byte j of record i (31i + 7j + 1) mod 256, then hp_max and hp at +0Ah
// and +08h); the boarding's current game (ends_game) holds what its snapshot's .SFI opens:
// DEFAULT.CRG of count 0, DEFAULT.PIM and CREW.PIM empty, the six PORT<n>.ROL empty, CAPLOG.LOG
// sixteen 'L'. The crafted installation (SCRATCH/<case>/game) holds OPSF.MSH and BREAK0-8.MSH as
// raw images. The snapshot (temp.gsf, a hand-off entry) is read back through the file layer by
// persist_save_read. Expected values are literals from CP_233 §1 or the row; nothing expected is
// computed by src/; no row draws (g_rand's seed kept, CP_233 F-10). TRC-1 exists only under
// SJPORT_TRACE.
//
// Built a second time with SPACE_ENDS_EXITS as test_space_ends_exits with its own scratch folder,
// whose ends_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake. Each
// case writes its marker "<ID> ok" to stderr before its fatal call, and "returned" and exit 99
// after it. main refuses to run without SDL's dummy video driver, which keeps every fatal's box on
// stderr.
//
// [DR-1.0.1 #339] board_enemy_ship ends in C11's exec to OTC (TA-1.0.1.11 §4.2, §8; coding plan
// CP_339 §4): bd_game gains the crafted panel (sysmenu_free's), ship type 3 and enemy type 99, and
// each boarding runs in a landing (tests/deck/test_cleanup.c's run_landed), where the request
// MODULE_OTC {3, 99, 0} is read through proc_next in place of the stub's name; the hail rows
// return without one. X-7 moves to space.handoff (HX-1).
//
// [DR-1.0.1 #375] DG-1 (TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14; coding plan CP_375 §4):
// the call hook's record, set by begin, holds every call Mel reports. combat_disengage stops the
// music when the song is the combat song 2, and only then (DG_1_disengage).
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

enum { W = 320, H = 200, SEED = 0x2468ACE1, REC = 0x20C, RECS = 144, LOG_L = 16 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 32, LOG_NAME = 200 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

static void log_add(const char *text)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
    }
    log_n++;
}

// The subscriber: each line with its colour (hex), each box's text, the log's events.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_LOG_BEGIN) {
        log_add("log begin");
    } else if (ev->kind == EV_LOG_END) {
        log_add("log end");
    } else if (ev->kind == EV_LOG_APPEND) {
        snprintf(line, sizeof line, "log: %s", ev->text != NULL ? ev->text : "(NULL)");
        log_add(line);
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

// The party (the head comment).
static void party_base(PARTY *p)
{
    memcpy(p->crew[0].name, "KARA", 5);
    for (int i = 0; i < 10; i++) {
        p->crew[i].id = (int16_t)(i + 1);
        p->crew[i].hp = (int16_t)(10 + i);
    }
    p->crew_alive = 30;
    static const uint8_t positions[6] = {1, 2, 0, 4, 0, 6};
    memcpy(p->crew_positions, positions, sizeof positions);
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

#ifndef SPACE_ENDS_EXITS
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

// Every module at its image, virtual time at 0, no places, the identity font, the target current,
// the subscriber with an empty log, the party. [maintenance #389]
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
    files_reset();
    files_set_places(NULL);
    // The hand-off store's named entries outlive files_reset: the log's and the snapshot's go.
    (void)files_unlink("caplog.tmp");
    (void)files_unlink("temp.gsf");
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
    if (f_one == NULL) {
        f_one = font_make(6, 4);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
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
    g_rand.seed = SEED;
    party_base(&g_party);
    rec_start(); // [DR-1.0.1 #375]
}

// ------------------------------------------------------------------------------ the files

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

static char cur[PATH_LEN];
static char sav[PATH_LEN];

// SCRATCH/<leaf>/current and save fresh, the places set.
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

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

// A crafted crew file in b of n records (count word cw): byte j of record i (31i + 7j + 1) mod
// 256, then hp_max0 + i at +0Ah and hp0 + i at +08h; its length.
static size_t crw_make(uint8_t *b, int cw, int n, int hp_max0, int hp0)
{
    put16(b, cw);
    for (int i = 0; i < n; i++) {
        uint8_t *r = &b[2 + (size_t)i * REC];
        for (int j = 0; j < REC; j++) {
            r[j] = (uint8_t)((31 * i + 7 * j + 1) & 0xFF);
        }
        put16(r + 0x0A, hp_max0 + i);
        put16(r + 0x08, hp0 + i);
    }
    return 2 + (size_t)n * REC;
}

// Two crew files' room: up to 144 records each.
static uint8_t crw_a[2 + (RECS + 1) * REC];
static uint8_t crw_b[2 + (RECS + 1) * REC];

// The boarding's current game (the head comment), on places' folders.
static bool ends_game(void)
{
    static const uint8_t zero[2] = {0, 0};
    static const char *const empty[8] = {"DEFAULT.PIM", "CREW.PIM",   "PORT10.ROL", "PORT20.ROL",
                                         "PORT21.ROL",  "PORT30.ROL", "PORT60.ROL", "PORT70.ROL"};
    uint8_t ell[LOG_L];
    memset(ell, 'L', sizeof ell);
    bool ok = put(cur, "DEFAULT.CRG", zero, 2) && put(cur, "CAPLOG.LOG", ell, sizeof ell);
    for (int i = 0; ok && i < 8; i++) {
        ok = put(cur, empty[i], zero, 0);
    }
    return ok;
}

// CAPLOG.TMP in the hand-off store holding text.
static bool tmp_put(const char *text)
{
    FILEOBJ *f = file_open("caplog.tmp", "w");
    if (f == NULL) {
        return false;
    }
    size_t n = strlen(text);
    bool ok = file_write(f, text, (uint16_t)n) == n;
    file_close(f);
    return ok;
}

#ifndef SPACE_ENDS_EXITS

// dir/rel's bytes (host's block, NULL when absent), *n their count.
static uint8_t *load(const char *dir, const char *rel, size_t *n)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    *n = 0;
    return host_load_file(path, n);
}

// The current game's rel against want (n bytes; an empty file may load as NULL).
static bool file_is(const char *rel, const uint8_t *want, size_t n)
{
    size_t got_n = 0;
    uint8_t *got = load(cur, rel, &got_n);
    bool ok = (got != NULL || n == 0) && got_n == n && (n == 0 || memcmp(got, want, n) == 0);
    if (!ok) {
        size_t at = 0;
        while (got != NULL && at < n && at < got_n && got[at] == want[at]) {
            at++;
        }
        fprintf(stderr, "%s: %zu bytes, want %zu; first difference at %zu\n", rel, got_n, n, at);
    }
    host_free(got);
    return ok;
}

static bool absent(const char *rel)
{
    size_t n = 0;
    uint8_t *b = load(cur, rel, &n);
    host_free(b);
    return b == NULL;
}

// The hand-off store's CAPLOG.TMP into buf (NUL-ended), false when it is absent.
static bool tmp_text(char *buf, size_t size)
{
    FILEOBJ *f = file_open("caplog.tmp", "r");
    if (f == NULL) {
        return false;
    }
    uint16_t n = file_read(f, buf, (uint16_t)(size - 1));
    buf[n] = '\0';
    file_close(f);
    return true;
}

// The current game's CAPLOG.LOG as text equal to want.
static bool log_file_is(const char *want)
{
    return file_is("CAPLOG.LOG", (const uint8_t *)want, strlen(want));
}

static int16_t get16(const uint8_t *p)
{
    uint16_t v = (uint16_t)(p[0] | (p[1] << 8));
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// The log exactly want's n entries (the whole log on stderr if not).
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0;
    }
    if (!ok) {
        fprintf(stderr, "log (%zu), want %zu:\n", log_n, n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %s\n", log_names[i]);
        }
    }
    return ok;
}

#define LOG_IS(want) log_is((want), COUNT(want))
#define SEED_KEPT() EXPECT_EQ(N(SEED), N(g_rand.seed))

// [DR-1.0.1 #339] fn in a landing (test_cleanup.c's run_landed): true when it ended there.
static bool run_landed(void (*fn)(void))
{
    jmp_buf landing;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        proc_begin_dispatch(NULL);
        return true;
    }
    fn();
    proc_begin_dispatch(NULL);
    return false;
}

// [DR-1.0.1 #339] The landing's request E2's: MODULE_OTC with our type 3, the enemy's 99 and the
// refusal, nothing else set, no fatal (TA-1.0.1.11 §4.2).
static bool otc_request_is(uint8_t refusal)
{
    const ModuleRequest *next = proc_next();
    bool ok = next != NULL && next->module == MODULE_OTC && next->otc_our_type == 3 &&
              next->otc_enemy_type == 99 && next->otc_refusal == refusal &&
              next->sf3_start_mode == 0 && next->exit_code == 0 && proc_last_fatal() == NULL;
    if (!ok) {
        fprintf(stderr, "the landing's request is not MODULE_OTC {3, 99, %u}\n", (unsigned)refusal);
    }
    return ok;
}

// [DR-1.0.1 #339] A boarding in a landing that lands with E2's request {3, 99, 0}.
#define BOARD_LANDS()                                                                              \
    do {                                                                                           \
        EXPECT_TRUE(run_landed(board_enemy_ship));                                                 \
        EXPECT_TRUE(otc_request_is(0));                                                            \
    } while (0)

// ------------------------------------------------------- AW: encounter_award_captain (AD-4)

static World aw;
static PARTY ap;

// The award's local base: xp 100000, prestige 0.
static void aw_base(void)
{
    memset(&aw, 0, sizeof aw);
    memset(&ap, 0, sizeof ap);
    ap.crew[0].xp = 100000;
}

// Outcome 0 at hostility h with morale m, the enemy's hull hull and ship type t.
static void aw0(int16_t h, int16_t m, int16_t hull, uint8_t t)
{
    aw.game.hostility_start = h;
    aw.game.enemy_morale = m;
    aw.game.enemy.hull = hull;
    aw.dgroup.enemy_ship_type = t;
    encounter_award_captain(&aw, &ap, 0);
}

// AW-1 (CP_233 F-1): outcome 0 against a hostile start (70), morale 30, hull 7: 1400 + 42 + 5000;
// prestige + 2, + 1 for types 4 and 7.
UTEST(ends, AW_1_hostile)
{
    static const int8_t prestige[6] = {2, 3, 2, 2, 3, 2};
    for (uint8_t t = 3; t <= 8; t++) {
        aw_base();
        aw0(70, 30, 7, t);
        EXPECT_EQ(N(106442), N(ap.crew[0].xp));
        EXPECT_EQ(N(prestige[t - 3]), N(ap.crew[0].prestige));
    }
}

// AW-2 (CP_233 F-1): the mission's encounter: state 41h | 8, prestige + 1, xp + 1000, the flag 0;
// without it nothing of the mission.
UTEST(ends, AW_2_mission)
{
    aw_base();
    aw.game.mission_encounter = 1;
    aw.game.mission.state = 0x41;
    aw0(70, 30, 7, 3);
    EXPECT_EQ(N(0x49), N(aw.game.mission.state));
    EXPECT_EQ(N(0), N(aw.game.mission_encounter));
    EXPECT_EQ(N(107442), N(ap.crew[0].xp));
    EXPECT_EQ(N(3), N(ap.crew[0].prestige));
    aw_base();
    aw.game.mission.state = 0x41;
    aw0(70, 30, 7, 3);
    EXPECT_EQ(N(0x41), N(aw.game.mission.state));
    EXPECT_EQ(N(106442), N(ap.crew[0].xp));
    EXPECT_EQ(N(2), N(ap.crew[0].prestige));
}

// AW-3 (CP_233 F-1): hostility 65 takes the other branch (hull x 10 + morale x 2, floored at 0;
// prestige - 1, or + 3 for type 4); 66 the hostile one.
UTEST(ends, AW_3_line)
{
    aw_base();
    aw0(65, 30, 7, 3);
    EXPECT_EQ(N(100130), N(ap.crew[0].xp));
    EXPECT_EQ(N(-1), N(ap.crew[0].prestige));
    aw_base();
    aw0(65, 30, 7, 4);
    EXPECT_EQ(N(100130), N(ap.crew[0].xp));
    EXPECT_EQ(N(3), N(ap.crew[0].prestige));
    aw_base();
    aw0(66, 30, 7, 3);
    EXPECT_EQ(N(106442), N(ap.crew[0].xp));
    static const struct {
        int16_t hull, morale;
        int32_t gain;
    } rows[5] = {{7, 30, 130}, {-1, 4, 0}, {0, 0, 0}, {1, -4, 2}, {7000, 100, 70200}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        aw_base();
        aw0(65, rows[i].morale, rows[i].hull, 3);
        EXPECT_EQ(N(100000 + rows[i].gain), N(ap.crew[0].xp));
    }
}

// AW-4 (CP_233 F-1): the hostile branch's morale term: 9 (tenth 0), 10, 0, -10; hull -1 (floored
// at 0); hull and morale 32767 (the product's low 32 bits: -5898080 / 100).
UTEST(ends, AW_4_morale)
{
    static const struct {
        int16_t hull, morale;
        int32_t gain;
    } rows[6] = {{7, 9, 6400},   {7, 10, 6414},  {7, 0, 6400},
                 {7, -10, 6400}, {-1, 30, 5000}, {32767, 32767, 6499420}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        aw_base();
        aw0(66, rows[i].morale, rows[i].hull, 3);
        EXPECT_EQ(N(100000 + rows[i].gain), N(ap.crew[0].xp));
    }
}

// AW-5 (CP_233 F-1): outcome 1: xp + 2000, the prestige kept.
UTEST(ends, AW_5_disengaged)
{
    aw_base();
    ap.crew[0].prestige = 7;
    encounter_award_captain(&aw, &ap, 1);
    EXPECT_EQ(N(102000), N(ap.crew[0].xp));
    EXPECT_EQ(N(7), N(ap.crew[0].prestige));
}

// AW-6 (CP_233 F-1): outcome 2: 500 + morale floored at 10, + 1000; prestige + 1.
UTEST(ends, AW_6_outcome_2)
{
    static const struct {
        int16_t morale;
        int32_t gain;
    } rows[5] = {{30, 1530}, {-491, 1010}, {-490, 1010}, {-489, 1011}, {-32768, 1010}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        aw_base();
        aw.game.enemy_morale = rows[i].morale;
        encounter_award_captain(&aw, &ap, 2);
        EXPECT_EQ(N(100000 + rows[i].gain), N(ap.crew[0].xp));
        EXPECT_EQ(N(1), N(ap.crew[0].prestige));
    }
}

// AW-7 (CP_233 F-1): outcome 3: v = morale + (ship hull - enemy hull, 16-bit); xp - v above 0;
// prestige - 2.
UTEST(ends, AW_7_outcome_3)
{
    static const struct {
        int16_t morale, ours, theirs;
        int32_t loss;
    } rows[4] = {{5, 20, 30, 0}, {10, 20, 30, 0}, {11, 20, 30, 1}, {0, 30000, -30000, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        aw_base();
        aw.game.enemy_morale = rows[i].morale;
        aw.game.ship.hull = rows[i].ours;
        aw.game.enemy.hull = rows[i].theirs;
        encounter_award_captain(&aw, &ap, 3);
        EXPECT_EQ(N(100000 - rows[i].loss), N(ap.crew[0].xp));
        EXPECT_EQ(N(-2), N(ap.crew[0].prestige));
    }
}

// AW-8 (CP_233 F-1): the clamp to -110..110 after every outcome, on the 8-bit prestige; outcomes 4
// and FFFFh change nothing but the clamp.
UTEST(ends, AW_8_clamp)
{
    static const struct {
        int8_t from;
        int16_t outcome;
        uint8_t type;
        int8_t want;
    } rows[5] = {{107, 0, 4, 110},
                 {108, 0, 4, 110},
                 {-108, 3, 0, -110},
                 {-109, 3, 0, -110},
                 {127, 0, 3, -110}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        aw_base();
        ap.crew[0].prestige = rows[i].from;
        aw.game.hostility_start = 66;
        aw.dgroup.enemy_ship_type = rows[i].type;
        encounter_award_captain(&aw, &ap, rows[i].outcome);
        EXPECT_EQ(N(rows[i].want), N(ap.crew[0].prestige));
    }
    static const int16_t outcomes[2] = {4, -1};
    static const int8_t from[3] = {120, -120, 50};
    static const int8_t want[3] = {110, -110, 50};
    for (int o = 0; o < 2; o++) {
        for (int i = 0; i < 3; i++) {
            aw_base();
            ap.crew[0].prestige = from[i];
            encounter_award_captain(&aw, &ap, outcomes[o]);
            EXPECT_EQ(N(100000), N(ap.crew[0].xp));
            EXPECT_EQ(N(want[i]), N(ap.crew[0].prestige));
        }
    }
}

// AW-9 (TA-1.0.1.8 AD-4): the rule function reads and writes only its parameters: g_world and
// g_party unchanged (whole copies), no event, no stub, the stream kept.
UTEST(ends, AW_9_rule)
{
    begin();
    g_world.game.hostility_start = 70;
    g_world.game.enemy.hull = 9;
    static World gw;
    static PARTY gp;
    memcpy(&gw, &g_world, sizeof gw);
    memcpy(&gp, &g_party, sizeof gp);
    for (int16_t o = 0; o < 5; o++) {
        aw_base();
        aw.game.mission_encounter = 1;
        aw.game.enemy_morale = 50;
        encounter_award_captain(&aw, &ap, o);
    }
    EXPECT_EQ(0, memcmp(&gw, &g_world, sizeof gw));
    EXPECT_EQ(0, memcmp(&gp, &g_party, sizeof gp));
    EXPECT_EQ(N(0), N(log_n));
    SEED_KEPT();
}

// --------------------------------------------------------- RS: crew_hp_reload_split (AD-4)

static World rw;
static PARTY rp;

// The reload's local base: the party, crew_hp[10..13] 99.
static void rs_base(void)
{
    memset(&rw, 0, sizeof rw);
    memset(&rp, 0, sizeof rp);
    party_base(&rp);
    for (int i = 10; i < 14; i++) {
        rw.game.crew_hp[i] = 99;
    }
}

// The slots' crew: slot i with an item when item[i], crew crew[i].
static void slots_set(const int16_t *crew, const bool *item)
{
    for (int i = 0; i < 10; i++) {
        rw.game.ship.slots[i].item = item[i] ? (int16_t)(100 + i) : 0;
        rw.game.ship.slots[i].crew = crew[i];
    }
}

// RS-1 (CP_233 F-3): three records hp 15, -3, 0 (hp_max 20): crew_hp[10..12] those, [13] kept; the
// file byte for byte; needed 3 + 4 + 5 (slot 1 has no item), sailors 26: gunners 12, sailing 10
// (crew_min), spare 4, ship.crew 26.
UTEST(ends, RS_1_reload_split)
{
    begin();
    ASSERT_TRUE(places("rs1"));
    rs_base();
    size_t n = crw_make(crw_a, 3, 3, 20, 15);
    put16(&crw_a[2 + REC + 0x08], -3);
    put16(&crw_a[2 + 2 * REC + 0x08], 0);
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw_a, n));
    static const int16_t crew[10] = {3, 7, 4, 0, 0, 0, 0, 0, 0, 5};
    static const bool item[10] = {true,  false, true,  false, false,
                                  false, false, false, false, true};
    slots_set(crew, item);
    rw.game.ship.crew_min = 10;
    crew_hp_reload_split(&rw, &rp);
    EXPECT_EQ(N(15), N(rw.game.crew_hp[10]));
    EXPECT_EQ(N(-3), N(rw.game.crew_hp[11]));
    EXPECT_EQ(N(0), N(rw.game.crew_hp[12]));
    EXPECT_EQ(N(99), N(rw.game.crew_hp[13]));
    EXPECT_TRUE(file_is("DEFAULT.CRW", crw_a, n));
    EXPECT_EQ(N(12), N(rp.gunners_needed));
    EXPECT_EQ(N(12), N(rp.gunners));
    EXPECT_EQ(N(10), N(rp.sailing_crew));
    EXPECT_EQ(N(4), N(rp.spare_crew));
    EXPECT_EQ(N(26), N(rw.game.ship.crew));
    EXPECT_EQ(N(30), N(rp.crew_alive));
}

// The split alone on an empty crew file: sailors 26 (crew_alive 30, four positions), needed in
// slot 0, crew_min cm.
static void rs_split(int16_t needed, uint8_t cm)
{
    static const int16_t none[10] = {0};
    static const bool item[10] = {true};
    int16_t crew[10];
    memcpy(crew, none, sizeof crew);
    crew[0] = needed;
    slots_set(crew, item);
    rw.game.ship.crew_min = cm;
    crew_hp_reload_split(&rw, &rp);
}

// RS-2 (CP_233 F-3): sailors 26 against needed 25 / 26 / 27; the spare 4 against crew_min 3 / 4 /
// 5; crew_min 255 takes the spare.
UTEST(ends, RS_2_boundaries)
{
    begin();
    ASSERT_TRUE(places("rs2"));
    static const uint8_t zero[2] = {0, 0};
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", zero, 2));
    static const struct {
        int16_t needed;
        uint8_t cm;
        int16_t gunners, sailing, spare;
    } rows[7] = {{25, 0, 25, 0, 1}, {26, 0, 26, 0, 0}, {27, 0, 26, 0, 0},  {22, 3, 22, 3, 1},
                 {22, 4, 22, 4, 0}, {22, 5, 22, 4, 0}, {22, 255, 22, 4, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        rs_base();
        rs_split(rows[i].needed, rows[i].cm);
        EXPECT_EQ(N(rows[i].needed), N(rp.gunners_needed));
        EXPECT_EQ(N(rows[i].gunners), N(rp.gunners));
        EXPECT_EQ(N(rows[i].sailing), N(rp.sailing_crew));
        EXPECT_EQ(N(rows[i].spare), N(rp.spare_crew));
        EXPECT_EQ(N(rows[i].gunners + rows[i].sailing + rows[i].spare), N(rw.game.ship.crew));
    }
}

// RS-3 (CP_233 F-3): crew_alive 2 with four positions: sailors -2, needed 0: gunners -2, spare 0,
// sailing 0, ship.crew FEh; crew_alive 304 without positions, needed 100, crew_min 200: ship.crew
// the low byte of 304 (30h).
UTEST(ends, RS_3_widths)
{
    begin();
    ASSERT_TRUE(places("rs3"));
    static const uint8_t zero[2] = {0, 0};
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", zero, 2));
    rs_base();
    rp.crew_alive = 2;
    rs_split(0, 10);
    EXPECT_EQ(N(-2), N(rp.gunners));
    EXPECT_EQ(N(0), N(rp.spare_crew));
    EXPECT_EQ(N(0), N(rp.sailing_crew));
    EXPECT_EQ(N(0xFE), N(rw.game.ship.crew));
    rs_base();
    rp.crew_alive = 304;
    memset(rp.crew_positions, 0, sizeof rp.crew_positions);
    rs_split(100, 200);
    EXPECT_EQ(N(100), N(rp.gunners));
    EXPECT_EQ(N(200), N(rp.sailing_crew));
    EXPECT_EQ(N(4), N(rp.spare_crew));
    EXPECT_EQ(N(0x30), N(rw.game.ship.crew));
}

// RS-4 (CP_233 F-3, F-8): counts 0 and -1 and an empty file: crew_hp untouched, the file kept, the
// split still made (needed 5).
UTEST(ends, RS_4_nothing)
{
    for (int r = 0; r < 3; r++) {
        begin();
        ASSERT_TRUE(places("rs4"));
        size_t n = crw_make(crw_a, r == 0 ? 0 : -1, 2, 20, 15);
        if (r == 2) {
            n = 0;
        }
        ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw_a, n));
        rs_base();
        rs_split(5, 0);
        EXPECT_EQ(N(99), N(rw.game.crew_hp[10]));
        EXPECT_TRUE(file_is("DEFAULT.CRW", crw_a, n));
        EXPECT_EQ(N(5), N(rp.gunners));
        EXPECT_EQ(N(21), N(rp.spare_crew));
    }
}

// RS-5 (CP_233 F-3, F-8): count 3 with two records: crew_hp[12] record 1's hp (16); record 2 is
// record 1's bytes; the file 2 + 3 x 20Ch.
UTEST(ends, RS_5_short)
{
    begin();
    ASSERT_TRUE(places("rs5"));
    size_t n = crw_make(crw_a, 3, 2, 20, 15);
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw_a, n));
    rs_base();
    crew_hp_reload_split(&rw, &rp);
    EXPECT_EQ(N(15), N(rw.game.crew_hp[10]));
    EXPECT_EQ(N(16), N(rw.game.crew_hp[11]));
    EXPECT_EQ(N(16), N(rw.game.crew_hp[12]));
    memcpy(&crw_a[2 + 2 * REC], &crw_a[2 + REC], REC);
    EXPECT_TRUE(file_is("DEFAULT.CRW", crw_a, 2 + 3 * REC));
}

// RS-6 (GD-1.0.1 PD-68, TA-1.0.1.8 AD-9; CP_233 F-3): count 110 (hp 1-110): crew_hp[118] 109,
// [119] 110, the last slot; the file kept.
UTEST(ends, RS_6_last)
{
    begin();
    ASSERT_TRUE(places("rs6"));
    size_t n = crw_make(crw_a, 110, 110, 500, 1);
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw_a, n));
    rs_base();
    crew_hp_reload_split(&rw, &rp);
    EXPECT_EQ(N(109), N(rw.game.crew_hp[118]));
    EXPECT_EQ(N(110), N(rw.game.crew_hp[119]));
    EXPECT_EQ(N(1), N(rw.game.crew_hp[10]));
    EXPECT_TRUE(file_is("DEFAULT.CRW", crw_a, n));
}

// RS-7 (TA-1.0.1.8 AD-4): the rule function on locals: g_world and g_party unchanged, no event.
UTEST(ends, RS_7_rule)
{
    begin();
    ASSERT_TRUE(places("rs7"));
    size_t n = crw_make(crw_a, 3, 3, 20, 15);
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw_a, n));
    g_world.game.crew_hp[10] = 77;
    static World gw;
    static PARTY gp;
    memcpy(&gw, &g_world, sizeof gw);
    memcpy(&gp, &g_party, sizeof gp);
    rs_base();
    rs_split(5, 3);
    EXPECT_EQ(N(15), N(rw.game.crew_hp[10]));
    EXPECT_EQ(0, memcmp(&gw, &g_world, sizeof gw));
    EXPECT_EQ(0, memcmp(&gp, &g_party, sizeof gp));
    EXPECT_EQ(N(0), N(log_n));
    SEED_KEPT();
}

// ------------------------------------------------------------- DG: combat_disengage (globals)

// The fight without damage or loss: hulls kept, crews counted.
static void no_damage(void)
{
    SF3_GAME *g = &g_world.game;
    g->ship.hull = 50;
    g->ship.hull_max = 100;
    g->encounter_hull = 50;
    g->enemy.hull = 40;
    g->enemy.hull_max = 40;
    g_party.encounter_crew = 30;
}

// DG-2's DEFAULT.CRW: hp 15, 16, 17, every hp_max 20; crew_hp[10..12] 4, 20, -3.
static size_t dg2_crew(void)
{
    size_t n = crw_make(crw_a, 3, 3, 20, 15);
    for (int i = 0; i < 3; i++) {
        put16(&crw_a[2 + (size_t)i * REC + 0x0A], 20);
    }
    g_world.game.crew_hp[10] = 4;
    g_world.game.crew_hp[11] = 20;
    g_world.game.crew_hp[12] = -3;
    return n;
}

// Record i's hp in the current game's DEFAULT.CRW (-999 when not there).
static int16_t crw_hp(const char *rel, int i)
{
    size_t n = 0;
    uint8_t *b = load(cur, rel, &n);
    int16_t hp =
        b != NULL && n >= 2 + (size_t)(i + 1) * REC ? get16(b + 2 + (size_t)i * REC + 8) : -999;
    host_free(b);
    return hp;
}

// The enemy's nine images: mem_alloc's blocks but [4] NULL.
static void images_set(void)
{
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = i == 4 ? NULL : mem_alloc("img", 16);
    }
}

// DG-1 (CP_233 F-2): stage 6 (row 0) / 7 (row 1), song 2 / 3, the shots and the small arms moving,
// the images [0-8] with [4] NULL, penalties 3 and -2, the enemy present of kind 5, an open log
// entry (log_depth 1, CAPLOG.TMP "T"), no damage, no loss. The trigger 0 / 1; xp + 2000; song 1 /
// 3; the line in 14h, " Disenaged." (the typo kept), the summary's three, its "\n" and "log end";
// combat_state 0; the shots and the first ten small arms of each side stopped, [10] and [24]
// moving; the eight images freed, all NULL; the penalties 0; the enemy gone; CAPLOG.LOG L + T + the
// entry, CAPLOG.TMP removed.
UTEST(ends, DG_1_disengage)
{
    for (int r = 0; r < 2; r++) {
        begin();
        ASSERT_TRUE(places("dg1"));
        static const uint8_t zero[2] = {0, 0};
        ASSERT_TRUE(put(cur, "DEFAULT.CRW", zero, 2));
        ASSERT_TRUE(ends_game());
        ASSERT_TRUE(tmp_put("T"));
        WorldDgroup *d = &g_world.dgroup;
        SF3_GAME *g = &g_world.game;
        no_damage();
        d->story_stage = r == 0 ? 6 : 7;
        d->travel_song = r == 0 ? 2 : 3;
        d->combat_state = 1;
        for (int i = 0; i < 10; i++) {
            d->shots[i].speed = 5;
            d->enemy_shots[i].speed = 5;
        }
        for (int i = 0; i < 25; i++) {
            d->small_arms[i].speed = 12;
            d->enemy_small_arms[i].speed = 12;
        }
        images_set();
        size_t live = mem_test_live();
        g->speed_penalty = 3;
        g->maneuver_penalty = -2;
        d->enemy_present = 1;
        d->enemy_obj.kind = 5;
        g->log_depth = 1;
        g_party.crew[0].xp = 500;
        g_rec_n = 0; // [DR-1.0.1 #375]
        combat_disengage();
        // [DR-1.0.1 #375] DG-1: the music stops from the combat song 2, and only from it.
        EXPECT_STREQ(r == 0 ? "stop" : "", rec_text());
        EXPECT_EQ(N(r), N(d->story_trigger));
        EXPECT_EQ(N(2500), N(g_party.crew[0].xp));
        EXPECT_EQ(N(r == 0 ? 1 : 3), N(d->travel_song));
        static const char *const want[7] = {"line 14: DISENGAGING KARA.",
                                            "log:  Disenaged.",
                                            "log:  No damage to the ship.",
                                            "log:  No crew lost.",
                                            "log:  No damage to the enemy ship.",
                                            "log: \n",
                                            "log end"};
        EXPECT_TRUE(LOG_IS(want));
        EXPECT_EQ(N(0), N(d->combat_state));
        EXPECT_EQ(N(0), N(d->shots[0].speed));
        EXPECT_EQ(N(0), N(d->shots[9].speed));
        EXPECT_EQ(N(0), N(d->enemy_shots[9].speed));
        EXPECT_EQ(N(0), N(d->small_arms[0].speed));
        EXPECT_EQ(N(0), N(d->small_arms[9].speed));
        EXPECT_EQ(N(0), N(d->enemy_small_arms[9].speed));
        EXPECT_EQ(N(12), N(d->small_arms[10].speed));
        EXPECT_EQ(N(12), N(d->small_arms[24].speed));
        EXPECT_EQ(N(12), N(d->enemy_small_arms[10].speed));
        EXPECT_EQ(N(12), N(d->enemy_small_arms[24].speed));
        for (int i = 0; i < 9; i++) {
            EXPECT_TRUE(g_sf3.enemy_ship_images[i] == NULL);
        }
        EXPECT_EQ(N(live - 8), N(mem_test_live()));
        EXPECT_EQ(N(0), N(g->speed_penalty));
        EXPECT_EQ(N(0), N(g->maneuver_penalty));
        EXPECT_EQ(N(0), N(d->enemy_present));
        EXPECT_EQ(N(0), N(d->enemy_obj.kind));
        EXPECT_EQ(N(0), N(g->log_depth));
        EXPECT_TRUE(log_file_is("LLLLLLLLLLLLLLLLT Disenaged. No damage to the ship. No crew lost."
                                " No damage to the enemy ship.\n"));
        EXPECT_NE(N(0), N(files_access("caplog.tmp", 0)));
        SEED_KEPT();
    }
}

// DG-2 (GD-1.0.1 PD-53, AC-32; TA-1.0.1.8 AD-7; CP_233 D-6): the sailors' records take the fight's
// hit points before the reload: 4, 16 (20 is not below 20), -3, where the original reloads 15, 16,
// 17; crew_hp[10..12] those; crew_alive 30 kept and the split from it (26 sailors, nothing needed);
// then the next encounter's combat_crew_hp_load loads 4, 16, -3.
UTEST(ends, DG_2_store_then_reload)
{
    begin();
    ASSERT_TRUE(places("dg2"));
    size_t n = dg2_crew();
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw_a, n));
    ASSERT_TRUE(ends_game());
    no_damage();
    combat_disengage();
    EXPECT_EQ(N(4), N(crw_hp("DEFAULT.CRW", 0)));
    EXPECT_EQ(N(16), N(crw_hp("DEFAULT.CRW", 1)));
    EXPECT_EQ(N(-3), N(crw_hp("DEFAULT.CRW", 2)));
    EXPECT_EQ(N(4), N(g_world.game.crew_hp[10]));
    EXPECT_EQ(N(16), N(g_world.game.crew_hp[11]));
    EXPECT_EQ(N(-3), N(g_world.game.crew_hp[12]));
    EXPECT_EQ(N(30), N(g_party.crew_alive));
    EXPECT_EQ(N(0), N(g_party.gunners_needed));
    EXPECT_EQ(N(26), N(g_party.spare_crew));
    EXPECT_EQ(N(26), N(g_world.game.ship.crew));
    g_world.game.crew_hp[10] = 99;
    g_world.game.crew_hp[11] = 99;
    g_world.game.crew_hp[12] = 99;
    combat_crew_hp_load(&g_world, &g_party);
    EXPECT_EQ(N(4), N(g_world.game.crew_hp[10]));
    EXPECT_EQ(N(16), N(g_world.game.crew_hp[11]));
    EXPECT_EQ(N(-3), N(g_world.game.crew_hp[12]));
}

// DG-3 (CP_152 D-5): the captain's 26 bytes without a NUL: the line holds the 26, then ".".
UTEST(ends, DG_3_captain_26)
{
    begin();
    ASSERT_TRUE(places("dg3"));
    static const uint8_t zero[2] = {0, 0};
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", zero, 2));
    ASSERT_TRUE(ends_game());
    no_damage();
    memcpy(g_party.crew[0].name, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 26);
    combat_disengage();
    ASSERT_GE(N(log_n), N(1));
    EXPECT_STREQ("line 14: DISENGAGING ABCDEFGHIJKLMNOPQRSTUVWXYZ.", log_names[0]);
}

// ------------------------------------------------------------------- WD: the wreck's end

// The crafted panel: the screen's chain starts at the panel's last button, the travel and combat
// buttons beside it (test_jam.c's).
static GADGET b_panel, b_combat, b_nspace;
static GUI_BUTTON b_panel_rec, b_combat_rec, b_nspace_rec;

static void button_make(GADGET *g, GUI_BUTTON *rec, int16_t id, int16_t x, int16_t group)
{
    memset(g, 0, sizeof *g);
    memset(rec, 0, sizeof *rec);
    g->id = id;
    g->type = 1;
    g->x = x;
    g->y = 150;
    g->w = 20;
    g->h = 16;
    g->flags = 0x80;
    g->state = 0x01;
    g->data = rec;
    rec->group = group;
}

static void buttons_set(void)
{
    button_make(&b_panel, &b_panel_rec, 0x30, 200, 0x63);
    button_make(&b_combat, &b_combat_rec, 0x40, 230, 0x62);
    button_make(&b_nspace, &b_nspace_rec, 0x41, 260, 0x64);
    g_screen_buttons = &b_panel;
    g_panel_last_button = &b_panel;
    b_panel.next = &b_combat;
    g_sf3.combat_buttons = &b_combat;
    g_sf3.nspace_buttons = &b_nspace;
}

// A raw image of w x h in colour c, MSH.md's header first, into b; its length.
static size_t raw_msh(uint8_t *b, int w, int h, uint8_t c)
{
    memset(b, 0, 9);
    b[4] = (uint8_t)w;
    b[6] = (uint8_t)h;
    memset(b + 9, c, (size_t)w * (size_t)h);
    return 9 + (size_t)w * (size_t)h;
}

// The crafted installation SCRATCH/<leaf>/game: OPSF.MSH 1 x 1 in 55h, BREAK<i>.MSH (5 + i) x
// (3 + i) in 70h + i.
static bool installation(const char *leaf)
{
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/%s/game", SCRATCH, leaf);
    if (!host_remove_tree(dir) || !host_make_dirs(dir)) {
        return false;
    }
    uint8_t b[9 + 16 * 16];
    bool ok = put(dir, "OPSF.MSH", b, raw_msh(b, 1, 1, 0x55));
    for (int i = 0; ok && i < 9; i++) {
        char name[16];
        snprintf(name, sizeof name, "BREAK%d.MSH", i);
        ok = put(dir, name, b, raw_msh(b, 5 + i, 3 + i, (uint8_t)(0x70 + i)));
    }
    return ok && content_set_installation(dir);
}

// WD-1 (GD-1.0.1 PD-53, AC-32; TA-1.0.1.8 AD-7; CP_233 D-8): the wreck's end (enemy_destroyed 36)
// on DG-2's records and table stores the fight's hit points: records 4, 16, -3; the next
// encounter's combat_crew_hp_load gives 4, 16, -3.
UTEST(ends, WD_1_wreck_store)
{
    begin();
    ASSERT_TRUE(places("wd1"));
    ASSERT_TRUE(installation("wd1"));
    size_t n = dg2_crew();
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw_a, n));
    ASSERT_TRUE(ends_game());
    no_damage();
    buttons_set();
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.enemy_destroyed = 36;
    enemy_destroyed_update();
    EXPECT_EQ(N(0), N(g_world.dgroup.combat_state));
    EXPECT_EQ(N(4), N(crw_hp("DEFAULT.CRW", 0)));
    EXPECT_EQ(N(16), N(crw_hp("DEFAULT.CRW", 1)));
    EXPECT_EQ(N(-3), N(crw_hp("DEFAULT.CRW", 2)));
    combat_crew_hp_load(&g_world, &g_party);
    EXPECT_EQ(N(4), N(g_world.game.crew_hp[10]));
    EXPECT_EQ(N(16), N(g_world.game.crew_hp[11]));
    EXPECT_EQ(N(-3), N(g_world.game.crew_hp[12]));
}

// ------------------------------------------------------------ BD: board_enemy_ship (globals)

// A boarding's current game: ends_game, DEFAULT.CRW and OPCREW.CRW of count 0, combat_state 2.
// [DR-1.0.1 #339] The crafted panel, our ship type 3 and the enemy's 99 (CP_339 §4).
static bool bd_game(const char *leaf)
{
    static const uint8_t zero[2] = {0, 0};
    if (!places(leaf) || !ends_game() || !put(cur, "DEFAULT.CRW", zero, 2) ||
        !put(cur, "OPCREW.CRW", zero, 2)) {
        return false;
    }
    g_world.dgroup.combat_state = 2;
    buttons_set();
    g_world.game.ship.type = 3;
    g_world.game.enemy.type = 99;
    return true;
}

// The hail's state: story stage s, argument a, hull h of m, trigger t, the enemy moving.
static void hail_set(int16_t s, int16_t a, int16_t h, int16_t m, int16_t t)
{
    WorldDgroup *d = &g_world.dgroup;
    d->story_stage = s;
    d->story_arg = a;
    d->story_trigger = t;
    g_world.game.enemy.hull = h;
    g_world.game.enemy.hull_max = m;
    d->enemy_obj.speed = 5;
}

// BD-1 (CP_233 F-5): the hail at stage 6 with an argument below half the hull and no trigger:
// speed 0, tactic 6, hailed, the line in 07h, the trigger set, combat_state 2 kept, no stub, no
// file written; each other row boards to the exec. Half is hull_max / 2 truncating: 101 hails at
// 49, boards at 50; -3 hails at -2, boards at -1. [DR-1.0.1 #339] A hail returns without a landing,
// a boarding lands with E2's request.
UTEST(ends, BD_1_hail)
{
    static const struct {
        int16_t stage, arg, hull, max, trigger;
        bool hail;
    } rows[10] = {{6, 1, 49, 100, 0, true},  {5, 1, 49, 100, 0, false}, {7, 1, 49, 100, 0, false},
                  {6, 0, 49, 100, 0, false}, {6, 1, 50, 100, 0, false}, {6, 1, 49, 100, 1, false},
                  {6, 1, 49, 101, 0, true},  {6, 1, 50, 101, 0, false}, {6, 1, -2, -3, 0, true},
                  {6, 1, -1, -3, 0, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        ASSERT_TRUE(bd_game("bd1"));
        hail_set(rows[i].stage, rows[i].arg, rows[i].hull, rows[i].max, rows[i].trigger);
        bool landed = run_landed(board_enemy_ship);
        EXPECT_EQ(!rows[i].hail, landed);
        if (rows[i].hail) {
            static const char *const want[1] = {"line 07: THEY ARE HAILING US."};
            EXPECT_TRUE(LOG_IS(want));
            EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.speed));
            EXPECT_EQ(N(6), N(g_world.game.enemy_tactic));
            EXPECT_EQ(N(1), N(g_world.game.hailed));
            EXPECT_EQ(N(1), N(g_world.dgroup.story_trigger));
            EXPECT_EQ(N(2), N(g_world.dgroup.combat_state));
            EXPECT_TRUE(absent("DEFAULT.PTY"));
            EXPECT_NE(N(0), N(files_access("temp.gsf", 0)));
        } else {
            EXPECT_TRUE(otc_request_is(0));
            EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
            EXPECT_EQ(N(5), N(g_world.dgroup.enemy_obj.speed));
            EXPECT_EQ(N(rows[i].trigger), N(g_world.dgroup.story_trigger));
        }
        SEED_KEPT();
    }
}

// The snapshot (the hand-off entry temp.gsf) read back: its World and party.
static PersistLoad snap;

static bool snap_read(void)
{
    char name[PERSIST_NAME_SIZE] = "temp.gsf";
    return persist_save_read(name, &g_world, &snap);
}

// The snapshot's captain's log: its CAPLOG.LOG bytes equal to want.
static bool snap_log_is(const char *want)
{
    size_t n = strlen(want);
    const uint8_t *at = snap.sfi + snap.parts.caplog + 4;
    bool ok = snap.parts.caplog_size == n && memcmp(at, want, n) == 0;
    if (!ok) {
        fprintf(stderr, "snapshot log: %u bytes, want %zu\n", (unsigned)snap.parts.caplog_size, n);
    }
    return ok;
}

// BD-2 (CP_233 F-5, F-7, F-8; GD-1.0.1 PD-53, AC-32; TA-1.0.1.8 §4.8): the boarding with no open
// log entry. The line, combat_state 1, the snapshot (combat_state 1, officer 0's hp 10 before the
// lowering); the officers lowered to crew_hp[i] where it is below (signed): 5 for 10, 11 kept for
// 12, equal kept, 3 for 19; DEFAULT.PTY the lowered party; DEFAULT.CRW 4, 16, -3 (the store);
// OPCREW.CRW hp 18, 19, 20 (hp_max 20, 21, 22) against enemy_crew_hp -4, 21 (equal), 21 (one below,
// above the hp): -4, 19, 21, every other byte kept; [DR-1.0.1 #339] the landing's request last.
UTEST(ends, BD_2_board)
{
    begin();
    ASSERT_TRUE(bd_game("bd2"));
    size_t dn = dg2_crew();
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", crw_a, dn));
    size_t on = crw_make(crw_b, 3, 3, 20, 18);
    ASSERT_TRUE(put(cur, "OPCREW.CRW", crw_b, on));
    static const int16_t officers[10] = {5, 12, 12, 13, 14, 15, 16, 17, 18, 3};
    for (int i = 0; i < 10; i++) {
        g_world.game.crew_hp[i] = officers[i];
    }
    g_world.enemy_crew_hp[0] = -4;
    g_world.enemy_crew_hp[1] = 21;
    g_world.enemy_crew_hp[2] = 21;
    BOARD_LANDS();
    ASSERT_GE(N(log_n), N(1));
    EXPECT_STREQ("log:  Boarded enemy ship!", log_names[0]);
    EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
    ASSERT_TRUE(snap_read());
    EXPECT_EQ(N(1), N(snap.world.dgroup.combat_state));
    EXPECT_EQ(N(10), N(snap.party.crew[0].hp));
    persist_load_free(&snap);
    static const int16_t lowered[10] = {5, 11, 12, 13, 14, 15, 16, 17, 18, 3};
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(lowered[i]), N(g_party.crew[i].hp));
    }
    static uint8_t pty[PARTY_SIZE];
    world_party_write(&g_party, pty);
    EXPECT_TRUE(file_is("DEFAULT.PTY", pty, PARTY_SIZE));
    EXPECT_EQ(N(4), N(crw_hp("DEFAULT.CRW", 0)));
    EXPECT_EQ(N(16), N(crw_hp("DEFAULT.CRW", 1)));
    EXPECT_EQ(N(-3), N(crw_hp("DEFAULT.CRW", 2)));
    put16(&crw_b[2 + 0x08], -4);
    put16(&crw_b[2 + 2 * REC + 0x08], 21);
    EXPECT_TRUE(file_is("OPCREW.CRW", crw_b, on));
}

// BD-3 (GD-1.0.1 PD-4, TA-1.0.1.8 AD-15; CP_233 F-7): an open entry (log_depth 1, CAPLOG.TMP "T")
// moves before the snapshot: CAPLOG.LOG L + T + the boarding's line, CAPLOG.TMP removed, log_depth
// 1 kept, the snapshot's log the same; with log_depth 0 nothing moves: CAPLOG.LOG L, CAPLOG.TMP T +
// the line, the snapshot's log L.
UTEST(ends, BD_3_log_moved)
{
    for (int r = 0; r < 2; r++) {
        begin();
        ASSERT_TRUE(bd_game("bd3"));
        ASSERT_TRUE(tmp_put("T"));
        g_world.game.log_depth = (int16_t)(r == 0 ? 1 : 0);
        BOARD_LANDS();
        ASSERT_TRUE(snap_read());
        char tmp[64];
        if (r == 0) {
            const char *moved = "LLLLLLLLLLLLLLLLT Boarded enemy ship!";
            EXPECT_TRUE(log_file_is(moved));
            EXPECT_FALSE(tmp_text(tmp, sizeof tmp));
            EXPECT_EQ(N(1), N(g_world.game.log_depth));
            EXPECT_TRUE(snap_log_is(moved));
        } else {
            // [DR-1.0.1 #339] The exec's wildspace_screen_shutdown deletes CAPLOG.TMP: the entry
            // that was not open is lost with it, as the original's (TA-1.0.1.11 AD-3).
            EXPECT_TRUE(log_file_is("LLLLLLLLLLLLLLLL"));
            EXPECT_FALSE(tmp_text(tmp, sizeof tmp));
            EXPECT_EQ(N(0), N(g_world.game.log_depth));
            EXPECT_TRUE(snap_log_is("LLLLLLLLLLLLLLLL"));
        }
        persist_load_free(&snap);
    }
}

// BD-4 (CP_233 F-5, F-8): OPCREW.CRW counts 0 and -1 and an empty file: nothing written; count 3
// with two records: record 2 is record 1's bytes with hp enemy_crew_hp[2] (below record 1's
// hp_max 21), the file grown to 2 + 3 x 20Ch.
UTEST(ends, BD_4_opcrew_short)
{
    for (int r = 0; r < 3; r++) {
        begin();
        ASSERT_TRUE(bd_game("bd4"));
        size_t n = crw_make(crw_b, r == 0 ? 0 : -1, 2, 20, 18);
        if (r == 2) {
            n = 0;
        }
        ASSERT_TRUE(put(cur, "OPCREW.CRW", crw_b, n));
        g_world.enemy_crew_hp[0] = 1;
        BOARD_LANDS();
        EXPECT_TRUE(file_is("OPCREW.CRW", crw_b, n));
    }
    begin();
    ASSERT_TRUE(bd_game("bd4"));
    size_t n = crw_make(crw_b, 3, 2, 20, 18);
    ASSERT_TRUE(put(cur, "OPCREW.CRW", crw_b, n));
    g_world.enemy_crew_hp[0] = 100;
    g_world.enemy_crew_hp[1] = 100;
    g_world.enemy_crew_hp[2] = 7;
    BOARD_LANDS();
    memcpy(&crw_b[2 + 2 * REC], &crw_b[2 + REC], REC);
    put16(&crw_b[2 + 2 * REC + 0x08], 7);
    EXPECT_TRUE(file_is("OPCREW.CRW", crw_b, 2 + 3 * REC));
}

// BD-5 (GD-1.0.1 PD-80, AC-32; TA-1.0.1.8 AD-23, §10 T-3.6): OPCREW.CRW of 144 records (GD-1.0.1
// PD-69's most), record i hp 900 + i, hp_max 1000 + i, and records 0's and 17's words at +1F2h
// 7FFFh (where the original's tests for records 126 and 143 read, so its writes would land at
// +1F0h); enemy_crew_hp[i] = 3i - 200. Every record's hp word holds its own member's value
// (records 125, 126, 143: 175, 178, 229); every other byte equals the input, records 0's and 17's
// +1F0h-1F3h among them; the length 2 + 144 x 20Ch.
UTEST(ends, BD_5_own_place_each)
{
    begin();
    ASSERT_TRUE(bd_game("bd5"));
    size_t n = crw_make(crw_b, RECS, RECS, 1000, 900);
    put16(&crw_b[2 + 0x1F2], 0x7FFF);
    put16(&crw_b[2 + 17 * REC + 0x1F2], 0x7FFF);
    ASSERT_TRUE(put(cur, "OPCREW.CRW", crw_b, n));
    for (int i = 0; i < RECS; i++) {
        g_world.enemy_crew_hp[i] = (int16_t)(3 * i - 200);
    }
    BOARD_LANDS();
    EXPECT_EQ(N(175), N(crw_hp("OPCREW.CRW", 125)));
    EXPECT_EQ(N(178), N(crw_hp("OPCREW.CRW", 126)));
    EXPECT_EQ(N(229), N(crw_hp("OPCREW.CRW", 143)));
    for (int i = 0; i < RECS; i++) {
        put16(&crw_b[2 + (size_t)i * REC + 0x08], 3 * i - 200);
    }
    EXPECT_TRUE(file_is("OPCREW.CRW", crw_b, 2 + (size_t)RECS * REC));
}

// [DR-1.0.1 #252] BD-6 (CP_233 F-7): each officer is lowered against its own hp: hp 5, 20, 3 with
// crew_hp 5, 8, 6 give 5, 8 (below 20) and 3 (6 is not below 3), officers 3-9 equal and kept
// (the audit's OFF-c6e85509: officer i against officer i - 1's hp gives 20 and 6).
UTEST(ends, BD_6_own_officer)
{
    begin();
    ASSERT_TRUE(bd_game("bd6"));
    static const int16_t hp[3] = {5, 20, 3};
    static const int16_t crew_hp[3] = {5, 8, 6};
    for (int i = 0; i < 10; i++) {
        g_party.crew[i].hp = i < 3 ? hp[i] : (int16_t)(30 + i);
        g_world.game.crew_hp[i] = i < 3 ? crew_hp[i] : (int16_t)(30 + i);
    }
    BOARD_LANDS();
    EXPECT_EQ(N(5), N(g_party.crew[0].hp));
    EXPECT_EQ(N(8), N(g_party.crew[1].hp));
    EXPECT_EQ(N(3), N(g_party.crew[2].hp));
    EXPECT_EQ(N(39), N(g_party.crew[9].hp));
}

// [DR-1.0.1 #252] SS-1 (TA-1.0.1.8 §4.4; CP_231 F-14): DEFAULT.CRW shorter than its count word
// reads it from a word set to 0, and the first record's buffer starts zeroed: one byte 01h is count
// 1, whose record 0 (nothing read, hp_max 0, crew_hp[10] 0 not below it) is written as 20Ch zeros
// at 2; the count word 01 00 alone the same, the file 2 + 20Ch bytes, every byte after the word 0
// (the audit's CONST-7a2a1cec: a word's high byte FFh is a negative count, nothing written;
// CONST-e7511986: the buffer's first byte FFh).
UTEST(ends, SS_1_short_crew_file)
{
    static const uint8_t one[1] = {1};
    static const uint8_t word[2] = {1, 0};
    for (int r = 0; r < 2; r++) {
        begin();
        ASSERT_TRUE(places(r == 0 ? "ss1a" : "ss1b"));
        ASSERT_TRUE(put(cur, "DEFAULT.CRW", r == 0 ? one : word, r == 0 ? 1 : 2));
        g_world.game.crew_hp[10] = 0;
        space_sailors_hp_store(&g_world);
        size_t n = 0;
        uint8_t *got = load(cur, "DEFAULT.CRW", &n);
        ASSERT_TRUE(got != NULL);
        EXPECT_EQ(N(2 + REC), N(n));
        EXPECT_EQ(N(1), N(got[0]));
        int nonzero = 0;
        for (size_t j = 2; j < n; j++) {
            nonzero += got[j] != 0 ? 1 : 0;
        }
        EXPECT_EQ(0, nonzero);
        host_free(got);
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

// fn traced into SCRATCH/<leaf>/trace: functions.tsv's and rand.tsv's text (host blocks).
static bool traced(const char *leaf, void (*fn)(void), char **functions, char **rand_tsv)
{
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/%s/trace", SCRATCH, leaf);
    if (!host_remove_tree(dir) || !host_make_dirs(dir)) {
        return false;
    }
    trace_enable(dir);
    trace_begin_run("SF3");
    fn();
    if (!trace_finish()) {
        return false;
    }
    char path[PATH_LEN + 32];
    size_t n = 0;
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    *functions = host_load_file(path, &n);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    *rand_tsv = host_load_file(path, &n);
    return *functions != NULL && *rand_tsv != NULL;
}

// [DR-1.0.1 #339] The boarding in a landing, for the trace (it ends in the exec).
static void board_landed(void) { (void)run_landed(board_enemy_ship); }

// Whether the names' first calls come in that order (each present).
static bool ranks_rise(const char *text, const char *const *names, size_t n)
{
    long prev = -1;
    for (size_t i = 0; i < n; i++) {
        long calls = 0;
        long rank = 0;
        if (!trace_row(text, names[i], &calls, &rank) || rank <= prev) {
            fprintf(stderr, "%s: out of order or absent\n", names[i]);
            return false;
        }
        prev = rank;
    }
    return true;
}

// TRC-1 (REQ-1.0.1 NFR-2; GD-1.0.1 Q-15, RL-8; CP_233 D-10): a disengage, then a boarding, each
// traced: combat_disengage before encounter_award_captain, caplog_append, caplog_encounter_summary
// and crew_hp_reload_split; board_enemy_ship before caplog_append and save_game; no
// space_sailors_hp_store row (port-only), no draw (rand.tsv its header alone).
UTEST(ends, TRC_1_trace)
{
    begin();
    ASSERT_TRUE(places("trc1"));
    static const uint8_t zero[2] = {0, 0};
    ASSERT_TRUE(put(cur, "DEFAULT.CRW", zero, 2));
    ASSERT_TRUE(ends_game());
    no_damage();
    char *functions = NULL;
    char *rand_tsv = NULL;
    ASSERT_TRUE(traced("trc1a", combat_disengage, &functions, &rand_tsv));
    static const char *const dis[5] = {"combat_disengage", "encounter_award_captain",
                                       "caplog_append", "caplog_encounter_summary",
                                       "crew_hp_reload_split"};
    EXPECT_TRUE(ranks_rise(functions, dis, COUNT(dis)));
    long calls = 0;
    long rank = 0;
    EXPECT_FALSE(trace_row(functions, "space_sailors_hp_store", &calls, &rank));
    EXPECT_STREQ("run\tkind\tfunction\tvalue\n", rand_tsv);
    host_free(functions);
    host_free(rand_tsv);
    begin();
    ASSERT_TRUE(bd_game("trc1"));
    ASSERT_TRUE(traced("trc1b", board_landed, &functions, &rand_tsv)); // [DR-1.0.1 #339]
    static const char *const bd[3] = {"board_enemy_ship", "caplog_append", "save_game"};
    EXPECT_TRUE(ranks_rise(functions, bd, COUNT(bd)));
    EXPECT_FALSE(trace_row(functions, "space_sailors_hp_store", &calls, &rank));
    EXPECT_STREQ("run\tkind\tfunction\tvalue\n", rand_tsv);
    host_free(functions);
    host_free(rand_tsv);
}

#endif

#else

// ---------------------------------------------------- suite ends_exit: one process for each case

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

// A boarding's current game for an exit case (combat_state 2), or exit 97.
static void exit_board_game(const char *leaf)
{
    static const uint8_t zero[2] = {0, 0};
    if (!places(leaf) || !ends_game() || !put(cur, "DEFAULT.CRW", zero, 2) ||
        !put(cur, "OPCREW.CRW", zero, 2)) {
        exit(97);
    }
    g_world.dgroup.combat_state = 2;
}

// X-1 (GD-1.0.1 PD-68, TA-1.0.1.8 AD-9; CP_233 F-9): a reload count of 111 reaches slot 120.
UTEST(ends_exit, X_1_reload_111)
{
    (void)utest_result;
    begin();
    if (!places("x1") || !put(cur, "DEFAULT.CRW", crw_a, crw_make(crw_a, 111, 111, 20, 15))) {
        exit(97);
    }
    mark("X-1");
    crew_hp_reload_split(&g_world, &g_party);
    fatal_returned();
}

// X-2 (GD-1.0.1 RL-22; CP_233 F-3): the reload without DEFAULT.CRW: error_exit(314h).
UTEST(ends_exit, X_2_reload_no_crw)
{
    (void)utest_result;
    begin();
    if (!places("x2")) {
        exit(97);
    }
    mark("X-2");
    crew_hp_reload_split(&g_world, &g_party);
    fatal_returned();
}

// X-3 (CP_233 F-5; plan deviation): the boarding without DEFAULT.CRW ends at the snapshot's .SFI
// build, error_exit(80h), which precedes the store's 816h in the original's order too.
UTEST(ends_exit, X_3_board_no_crw)
{
    (void)utest_result;
    begin();
    exit_board_game("x3");
    if (!host_remove_tree(cur) || !host_make_dirs(cur) || !ends_game() ||
        !put(cur, "OPCREW.CRW", "\0\0", 2)) {
        exit(97);
    }
    mark("X-3");
    board_enemy_ship();
    fatal_returned();
}

// X-4 (GD-1.0.1 RL-22; CP_233 F-5): the boarding without OPCREW.CRW: error_exit(832h).
UTEST(ends_exit, X_4_board_no_opcrew)
{
    (void)utest_result;
    begin();
    exit_board_game("x4");
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/OPCREW.CRW", cur);
    if (remove(path) != 0) {
        exit(97);
    }
    mark("X-4");
    board_enemy_ship();
    fatal_returned();
}

// X-5 (GD-1.0.1 PD-69, TA-1.0.1.8 AD-17 (c); CP_233 F-9): an OPCREW.CRW count of 145 reaches the
// table's index 144.
UTEST(ends_exit, X_5_opcrew_145)
{
    (void)utest_result;
    begin();
    exit_board_game("x5");
    if (!put(cur, "OPCREW.CRW", crw_b, crw_make(crw_b, 145, RECS, 20, 15))) {
        exit(97);
    }
    mark("X-5");
    board_enemy_ship();
    fatal_returned();
}

// X-6 (GD-1.0.1 PD-4, RL-22; CP_233 F-7): an open entry with CAPLOG.LOG a folder: the move's
// error_exit(22Ch), save_game_dialog's code.
UTEST(ends_exit, X_6_caplog_folder)
{
    (void)utest_result;
    begin();
    exit_board_game("x6");
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/CAPLOG.LOG", cur);
    if (remove(path) != 0 || !host_make_dirs(path) || !tmp_put("T")) {
        exit(97);
    }
    g_world.game.log_depth = 1;
    mark("X-6");
    board_enemy_ship();
    fatal_returned();
}

// [DR-1.0.1 #339] X-7, the exec's stub, goes with it: space.handoff's HX-1 ends a boarding
// (CP_339 D-7).

// X-8 (GD-1.0.1 PD-53, RL-22; CP_233 F-11): the disengage without DEFAULT.CRW: the store's
// error_exit(816h) before the reload's 314h.
UTEST(ends_exit, X_8_disengage_no_crw)
{
    (void)utest_result;
    begin();
    if (!places("x8")) {
        exit(97);
    }
    mark("X-8");
    combat_disengage();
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
                "test_space_ends: run with SDL_VIDEO_DRIVER=dummy, so that no real message box "
                "opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
