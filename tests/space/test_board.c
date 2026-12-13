// [DR-1.0.1 #340] space.board (TA-1.0.1.11 §4.4, §8, AD-6, AD-8, AD-12; GD-1.0.1 PD-2, PD-3, PD-5,
// PD-6, PD-95, RL-1, RL-4, RL-8, RL-22, AC-16, AC-17, AC-19, AC-20; coding plan CP_340 §4, D-5):
// board_member_merge field by field and board_result_apply on fixed crews and a fixed stream
// (SJ_decomp src/sf3/OVL32.c 110-255, SF3's disassembly linear 72350-726EA;
// docs/game/sf3-outcomes.md "Back from the boarding", "Quirks"), and the chain through OTC's
// write-back and the snapshot's restore.
//
// Every case starts from every module's program image, in virtual time on a fixed clock, with
// g_rand's seed fixed and difficulty 1 ([maintenance #389] no hook);
// BOARD.CRW in the hand-off store, the other files in the case's current game (SCRATCH/<case>).
// Fixture B: the party's officers ids 1-10, hp 20 + i, SF3's GD:PD-3 values (spell_lock 0, ai 0,
// ac_bonus 8, save_bonus 1-5, thac0 17 + i, item_ids 200 + 16i + j) over a pattern, crew_alive 30,
// the split's sentinels 1111h-4444h, positions 0 and 5 filled; BOARD.CRW's officers OTC's values
// (spell_lock 1, ai 1, ac_bonus 3, save_bonus {0, 0, 0, 0, 2}, thac0 20 - i, item_ids 300 + 16i +
// j, xp 1000 + i) over other patterns, hp 0, 1, -3, then 5 + i; DEFAULT.CRW count 4 over six
// records r0-r5 of hp 0, 6, -5, 1, 9, -9 (hp_max 3, 0, 3, 6, 8, 3); BOARD.CRW's sailors for r1, r3
// and r4 of hp 4, 0, 7 (hp_max 12, 13, 10); crew_hp[0..9] 50 + i and [10..119] 100 + i; OPCREW.CRW
// count 1 at hp 5; the ship helm 9, party nonzero, speed_penalty 2, crew_min 1, maneuver_base 2,
// slots 0 (item 5, crew 2), 3 (item 0, crew 9) and 9 (item -1, crew 3); enemy_tactic 3, the enemy's
// speed 7, travel_song 2, the enemy table 7777h; CREW.PIM a pattern.
//
// Expected records are the fixture's bytes patched by the test at CHR.md's offsets (hp_max +0A,
// item_ids +62, thac0 +82, ac_bonus +171, save_bonus +17B, spell_lock +188, ai +205); the stream's
// values come from the test's own Borland model; nothing expected is computed by src/.
//
// Built a second time with SPACE_BOARD_EXITS as test_space_board_exits with its own scratch folder,
// whose board_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake. Each
// case writes its marker "<ID> ok" to stderr before its call, and "returned" and exit 99 after it.
// main refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #375] BR-1 (TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14; coding plan CP_375 §4):
// the call hook's record, set by modules_reset, holds every call Mel reports. board_result_apply
// stops the music when no enemy is alive and the song is the combat song 2, and only then
// (BR_8_no_enemy).
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// [DR-1.0.1 #375]
#include "audio/audio.h"
#include "audio/audio_test.h"
#include "engine/anim/anim.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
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
#include "game/deck/deck.h"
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

enum {
    REC = 0x20C,
    SEED = 0x2468ACE1,
    // CHR.md's offsets the merge reads, and the record's id, hp and xp.
    OFF_ID = 0x00,
    OFF_HP = 0x08,
    OFF_HP_MAX = 0x0A,
    OFF_XP = 0x1E,
    OFF_ITEM_IDS = 0x62,
    OFF_THAC0 = 0x82,
    OFF_AC = 0x171,
    OFF_SAVE = 0x17B,
    OFF_SPELL_LOCK = 0x188,
    OFF_AI = 0x205,
    // The fixtures' patterns.
    P_BEFORE = 10,
    P_FIGHT = 30,
    P_CRW = 50,
    P_SAILOR = 170,
    P_OP = 190,
    P_CREW_PIM = 7,
    // The files' room: DEFAULT.CRW up to 120 records and a tail, BOARD.CRW 10 officers and 8
    // sailors, OPCREW.CRW 146 records.
    CRW_MAX = 2 + 120 * REC + 128,
    SAILORS_MAX = 8,
    OP_MAX = 2 + 146 * REC,
    CREW_PIM_BYTES = 3 * 16 * ITEM_SIZE
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the start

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

#ifndef SPACE_BOARD_EXITS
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

// Every module at its image, virtual time at 0, Mel's call hook with an empty record. [maintenance
// #389]
static void modules_reset(void)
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
    mem_reset();
    mem_test_fail_alloc(0);
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    deck_reset();
    util_reset();
    shutdown_init();
    persist_test_fail_at(0, 0);
    rec_start(); // [DR-1.0.1 #375]
}

static char root[PATH_LEN];
static char cur[PATH_LEN];
static char sav[PATH_LEN];

// SCRATCH/<leaf>/current and save fresh, the places set.
static bool places(const char *leaf)
{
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

// A case from nothing: the modules, no BOARD.CRW in the store, the places, the seed, difficulty 1.
static bool begin(const char *leaf)
{
    modules_reset();
    (void)files_unlink("board.crw");
    (void)files_unlink("temp.gsf");
    if (!places(leaf)) {
        return false;
    }
    g_rand.seed = SEED;
    g_prefs.difficulty = 1;
    return true;
}

// ------------------------------------------------------------------------------ the bytes

// Pattern p's byte i: two patterns differ at every byte.
static uint8_t pat(int p, size_t i)
{
    return (uint8_t)((p * 53 + (int)(i * 7) + (int)(i >> 8) * 13 + 1) & 0xFF);
}

static void rec_pattern(uint8_t *b, int p)
{
    for (size_t i = 0; i < REC; i++) {
        b[i] = pat(p, i);
    }
}

static void put16(uint8_t *b, size_t at, int v)
{
    b[at] = (uint8_t)(v & 0xFF);
    b[at + 1] = (uint8_t)((v >> 8) & 0xFF);
}

static void put32(uint8_t *b, size_t at, int32_t v)
{
    uint32_t u = (uint32_t)v;
    for (int k = 0; k < 4; k++) {
        b[at + (size_t)k] = (uint8_t)(u >> (8 * k));
    }
}

// The current game's rel (n bytes).
static bool put_cur(const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", cur, rel);
    return host_save_file(path, data, n);
}

// The hand-off store's BOARD.CRW (n bytes).
static bool put_board(const uint8_t *data, size_t n)
{
    FILEOBJ *f = file_open("board.crw", "w");
    if (f == NULL) {
        return false;
    }
    bool ok = file_write(f, data, (uint32_t)n) == n;
    file_close(f);
    return ok;
}

// ------------------------------------------------------------------------------ fixture B

static uint8_t before_rec[10][REC];
static uint8_t fight_rec[10][REC];
static uint8_t crw[CRW_MAX];
static size_t crw_n;
static int crw_records;
static uint8_t sailor_rec[SAILORS_MAX][REC];
static int sailor_n;
static uint8_t op[OP_MAX];
static size_t op_n;
static uint8_t crew_pim[CREW_PIM_BYTES];

static const int16_t officer_hp[10] = {0, 1, -3, 8, 9, 10, 11, 12, 13, 14};

// The party's officers (before_rec, from the struct back through the codec), the split's
// sentinels, positions 0 and 5; BOARD.CRW's officers (fight_rec).
static void officers_b(void)
{
    for (int i = 0; i < 10; i++) {
        uint8_t *b = before_rec[i];
        rec_pattern(b, P_BEFORE + i);
        put16(b, OFF_ID, i + 1);
        put16(b, OFF_HP, 20 + i);
        b[OFF_SPELL_LOCK] = 0;
        b[OFF_AI] = 0;
        b[OFF_AC] = 8;
        for (int k = 0; k < 5; k++) {
            b[OFF_SAVE + k] = (uint8_t)(k + 1);
        }
        put16(b, OFF_THAC0, 17 + i);
        for (int j = 0; j < 16; j++) {
            put16(b, OFF_ITEM_IDS + 2 * (size_t)j, 200 + 16 * i + j);
        }
        world_character_read(b, &g_party.crew[i]);
        world_character_write(&g_party.crew[i], b);

        uint8_t *f = fight_rec[i];
        rec_pattern(f, P_FIGHT + i);
        put16(f, OFF_ID, i + 1);
        put16(f, OFF_HP, officer_hp[i]);
        put32(f, OFF_XP, 1000 + i);
        f[OFF_SPELL_LOCK] = 1;
        f[OFF_AI] = 1;
        f[OFF_AC] = 3;
        memset(f + OFF_SAVE, 0, 5);
        f[OFF_SAVE + 4] = 2;
        put16(f, OFF_THAC0, 20 - i);
        for (int j = 0; j < 16; j++) {
            put16(f, OFF_ITEM_IDS + 2 * (size_t)j, 300 + 16 * i + j);
        }
    }
    g_party.crew_alive = 30;
    g_party.gunners_needed = 0x1111;
    g_party.gunners = 0x2222;
    g_party.spare_crew = 0x3333;
    g_party.sailing_crew = 0x4444;
    memset(g_party.crew_positions, 0, sizeof g_party.crew_positions);
    g_party.crew_positions[0] = 1;
    g_party.crew_positions[5] = 6;
}

// DEFAULT.CRW: the count word, then records added in order, then a tail.
static void crw_begin(int word)
{
    put16(crw, 0, word);
    crw_n = 2;
    crw_records = 0;
}

static void crw_add(int hp, int hp_max)
{
    uint8_t *b = crw + crw_n;
    rec_pattern(b, P_CRW + crw_records);
    put16(b, OFF_ID, 100 + crw_records);
    put16(b, OFF_HP, hp);
    put16(b, OFF_HP_MAX, hp_max);
    crw_n += REC;
    crw_records++;
}

// BOARD.CRW's next sailor.
static void sailor_add(int hp, int hp_max)
{
    uint8_t *b = sailor_rec[sailor_n];
    rec_pattern(b, P_SAILOR + sailor_n);
    put16(b, OFF_HP, hp);
    put16(b, OFF_HP_MAX, hp_max);
    b[OFF_AI] = 1;
    sailor_n++;
}

// OPCREW.CRW: the count word, then records of hp.
static void op_begin(int word)
{
    put16(op, 0, word);
    op_n = 2;
}

static void op_add(int hp)
{
    uint8_t *b = op + op_n;
    rec_pattern(b, P_OP + (int)((op_n - 2) / REC % 50));
    put16(b, OFF_HP, hp);
    put16(b, OFF_HP_MAX, 20);
    op_n += REC;
}

static const int16_t crw_hp_b[6] = {0, 6, -5, 1, 9, -9};
static const int16_t crw_hp_max_b[6] = {3, 0, 3, 6, 8, 3};

// The World's part of fixture B.
static void world_b(void)
{
    SF3_GAME *g = &g_world.game;
    WorldDgroup *d = &g_world.dgroup;
    for (int i = 0; i < 120; i++) {
        g->crew_hp[i] = (int16_t)(i < 10 ? 50 + i : 100 + i);
    }
    SHIP *s = &g->ship;
    s->helm = 9;
    s->party = 0x00010002u;
    s->unknown_196 = 0;
    s->crew_min = 1;
    s->maneuver_base = 2;
    s->maneuver = 0x33;
    s->speed = 0x44;
    s->crew = 0x55;
    memset(s->slots, 0, sizeof s->slots);
    s->slots[0].item = 5;
    s->slots[0].crew = 2;
    s->slots[3].item = 0;
    s->slots[3].crew = 9;
    s->slots[9].item = -1;
    s->slots[9].crew = 3;
    g->speed_penalty = 2;
    g->maneuver_penalty = 0;
    g->enemy_tactic = 3;
    d->enemy_obj.speed = 7;
    d->travel_song = 2;
    d->reverse_speed_max = 0x66;
    for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        g_world.enemy_crew_hp[k] = 0x7777;
    }
}

// Fixture B in memory (the files are put by files_put).
static void fix_b(void)
{
    officers_b();
    crw_begin(4);
    for (int r = 0; r < 6; r++) {
        crw_add(crw_hp_b[r], crw_hp_max_b[r]);
    }
    sailor_n = 0;
    sailor_add(4, 12);
    sailor_add(0, 13);
    sailor_add(7, 10);
    op_begin(1);
    op_add(5);
    for (size_t i = 0; i < sizeof crew_pim; i++) {
        crew_pim[i] = pat(P_CREW_PIM, i);
    }
    world_b();
}

// The files of the fixture: BOARD.CRW (officers, then sailors), DEFAULT.CRW, OPCREW.CRW and
// CREW.PIM, each unless its flag says it is missing.
static bool files_put(bool board, bool default_crw, bool opcrew)
{
    static uint8_t board_bytes[(10 + SAILORS_MAX) * REC];
    size_t n = 0;
    for (int i = 0; i < 10; i++, n += REC) {
        memcpy(board_bytes + n, fight_rec[i], REC);
    }
    for (int k = 0; k < sailor_n; k++, n += REC) {
        memcpy(board_bytes + n, sailor_rec[k], REC);
    }
    bool ok = !board || put_board(board_bytes, n);
    ok = ok && (!default_crw || put_cur("DEFAULT.CRW", crw, crw_n));
    ok = ok && (!opcrew || put_cur("OPCREW.CRW", op, op_n));
    return ok && put_cur("CREW.PIM", crew_pim, sizeof crew_pim);
}

#ifdef SPACE_BOARD_EXITS

// --------------------------------------------------------- suite board_exit: one process each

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

// BX-1 (GD-1.0.1 RL-22): no BOARD.CRW: error_exit(2Ch).
UTEST(board_exit, BX_1_no_board)
{
    (void)utest_result;
    if (!begin("bx1")) {
        exit(97);
    }
    fix_b();
    if (!files_put(false, true, true)) {
        exit(97);
    }
    mark("BX-1");
    board_result_apply();
    fatal_returned();
}

// BX-2 (GD-1.0.1 RL-22): no DEFAULT.CRW: error_exit(3Ch).
UTEST(board_exit, BX_2_no_default_crw)
{
    (void)utest_result;
    if (!begin("bx2")) {
        exit(97);
    }
    fix_b();
    if (!files_put(true, false, true)) {
        exit(97);
    }
    mark("BX-2");
    board_result_apply();
    fatal_returned();
}

// BX-3 (GD-1.0.1 RL-22): no OPCREW.CRW: error_exit(79h).
UTEST(board_exit, BX_3_no_opcrew)
{
    (void)utest_result;
    if (!begin("bx3")) {
        exit(97);
    }
    fix_b();
    if (!files_put(true, true, false)) {
        exit(97);
    }
    mark("BX-3");
    board_result_apply();
    fatal_returned();
}

// BX-4 (TA-1.0.1.11 AD-8, AD-12; GD-1.0.1 RL-4): BR-11 (b), a sailor for slot 120: FATAL_PORT.
UTEST(board_exit, BX_4_slot_120)
{
    (void)utest_result;
    if (!begin("bx4")) {
        exit(97);
    }
    fix_b();
    crw_begin(111);
    for (int r = 0; r < 111; r++) {
        crw_add(r >= 109 ? 5 : 0, 5);
    }
    sailor_n = 0;
    sailor_add(4, 12);
    sailor_add(6, 12);
    if (!files_put(true, true, true)) {
        exit(97);
    }
    mark("BX-4");
    board_result_apply();
    fatal_returned();
}

#else

// ------------------------------------------------------------------------------ the checks

static int16_t get16(const uint8_t *b, size_t at)
{
    return (int16_t)(uint16_t)(b[at] | b[at + 1] << 8);
}

// want: fight with before's GD:PD-3 fields at CHR.md's offsets; an officer also before's item_ids,
// a sailor hp_max 0 where before's is 0.
static void merge_want(uint8_t *want, const uint8_t *fight, const uint8_t *before, bool officer)
{
    memcpy(want, fight, REC);
    want[OFF_SPELL_LOCK] = before[OFF_SPELL_LOCK];
    want[OFF_AI] = before[OFF_AI];
    want[OFF_AC] = before[OFF_AC];
    memcpy(want + OFF_SAVE, before + OFF_SAVE, 5);
    memcpy(want + OFF_THAC0, before + OFF_THAC0, 2);
    if (officer) {
        memcpy(want + OFF_ITEM_IDS, before + OFF_ITEM_IDS, 32);
    } else if (get16(before, OFF_HP_MAX) == 0) {
        put16(want, OFF_HP_MAX, 0);
    }
}

// a and b's n bytes the same; the first difference on stderr if not.
static bool same(const char *what, const uint8_t *a, const uint8_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "%s: byte %zX is %02X, expected %02X\n", what, i, a[i], b[i]);
            return false;
        }
    }
    return true;
}

// A CHARACTER's bytes against want's.
static bool char_is(const char *what, const CHARACTER *c, const uint8_t *want)
{
    uint8_t got[REC];
    world_character_write(c, got);
    return same(what, got, want, REC);
}

// The current game's rel (host's block, NULL when absent), *n its count.
static uint8_t *load(const char *rel, size_t *n)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", cur, rel);
    *n = 0;
    return host_load_file(path, n);
}

static uint8_t got_crw[CRW_MAX];
static size_t got_crw_n;

// DEFAULT.CRW as it now is, into got_crw.
static bool crw_load(void)
{
    size_t n = 0;
    uint8_t *b = load("DEFAULT.CRW", &n);
    bool ok = b != NULL && n <= sizeof got_crw;
    if (ok) {
        memcpy(got_crw, b, n);
        got_crw_n = n;
    }
    host_free(b);
    return ok;
}

// got_crw's record r against want.
static bool crw_rec_is(int r, const uint8_t *want)
{
    char what[32];
    snprintf(what, sizeof what, "DEFAULT.CRW r%d", r);
    size_t at = 2 + (size_t)r * REC;
    return got_crw_n >= at + REC && same(what, got_crw + at, want, REC);
}

// got_crw's record r unchanged.
static bool crw_rec_kept(int r) { return crw_rec_is(r, crw + 2 + (size_t)r * REC); }

// got_crw's record r the merge of sailor k with the record as written.
static bool crw_rec_merged(int r, int k)
{
    uint8_t want[REC];
    merge_want(want, sailor_rec[k], crw + 2 + (size_t)r * REC, false);
    return crw_rec_is(r, want);
}

// Officer i the merge of BOARD.CRW's record with the party's.
static bool officer_merged(int i)
{
    uint8_t want[REC];
    merge_want(want, fight_rec[i], before_rec[i], true);
    char what[32];
    snprintf(what, sizeof what, "officer %d", i);
    return char_is(what, &g_party.crew[i], want);
}

// fn in a landing (test_cleanup.c's run_landed): true when it ended there.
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

// The landing's fatal kind, code and what (NULL: any).
static bool fatal_is(FatalKind kind, unsigned code, const char *what)
{
    const ProcFatal *f = proc_last_fatal();
    bool ok = f != NULL && f->kind == kind && f->code == code &&
              (what == NULL || strcmp(f->what, what) == 0);
    if (!ok) {
        fprintf(stderr, "the fatal is not {%d, %X, %s}\n", (int)kind, code,
                what != NULL ? what : "");
    }
    return ok;
}

// board_result_apply run to its end: no landing, no fatal. [maintenance #389]
static bool applied(void)
{
    bool landed = run_landed(board_result_apply);
    bool ok = !landed && proc_last_fatal() == NULL;
    if (!ok) {
        fprintf(stderr, "landed %d\n", (int)landed);
    }
    return ok;
}

// Borland's stream (s * 015A4E35h + 1, the draw (s >> 16) & 7FFFh).
static int16_t m_draw(uint32_t *s)
{
    *s = *s * 0x015A4E35u + 1u;
    return (int16_t)((*s >> 16) & 0x7FFF);
}

static bool cur_has(const char *rel)
{
    char path[PATH_LEN + 32];
    snprintf(path, sizeof path, "%s/%s", cur, rel);
    return host_path_kind(path, NULL) == HOST_PATH_FILE;
}

// ------------------------------------------------------------------ MG: board_member_merge

static uint8_t mg_a[REC];
static uint8_t mg_b[REC];

// Pattern A (hp_max 1234h) and pattern B (every byte different; hp_max as given).
static void mg_set(CHARACTER *a, CHARACTER *b, int b_hp_max)
{
    rec_pattern(mg_a, 61);
    put16(mg_a, OFF_HP_MAX, 0x1234);
    rec_pattern(mg_b, 62);
    put16(mg_b, OFF_HP_MAX, b_hp_max);
    world_character_read(mg_a, a);
    world_character_read(mg_b, b);
}

// MG-1 (GD-1.0.1 PD-3, AC-17): an officer: out is A with B's thac0, item_ids, ac_bonus,
// save_bonus, spell_lock and ai; hp_max A's though B's is 0.
UTEST(board, MG_1_officer)
{
    CHARACTER a;
    CHARACTER b;
    CHARACTER out;
    mg_set(&a, &b, 0);
    memset(&out, 0xCC, sizeof out);
    board_member_merge(&out, &a, &b, true);
    uint8_t want[REC];
    memcpy(want, mg_a, REC);
    memcpy(want + OFF_THAC0, mg_b + OFF_THAC0, 2);
    memcpy(want + OFF_ITEM_IDS, mg_b + OFF_ITEM_IDS, 32);
    want[OFF_AC] = mg_b[OFF_AC];
    memcpy(want + OFF_SAVE, mg_b + OFF_SAVE, 5);
    want[OFF_SPELL_LOCK] = mg_b[OFF_SPELL_LOCK];
    want[OFF_AI] = mg_b[OFF_AI];
    EXPECT_TRUE(char_is("MG-1", &out, want));
    EXPECT_EQ(N(0x1234), N(out.hp_max));
    EXPECT_EQ(N(b.thac0), N(out.thac0));
    EXPECT_NE(N(a.thac0), N(out.thac0));
}

// MG-2 (GD-1.0.1 PD-3): MG-1 as a sailor: item_ids A's, hp_max 0.
UTEST(board, MG_2_sailor)
{
    CHARACTER a;
    CHARACTER b;
    CHARACTER out;
    mg_set(&a, &b, 0);
    board_member_merge(&out, &a, &b, false);
    uint8_t want[REC];
    memcpy(want, mg_a, REC);
    memcpy(want + OFF_THAC0, mg_b + OFF_THAC0, 2);
    want[OFF_AC] = mg_b[OFF_AC];
    memcpy(want + OFF_SAVE, mg_b + OFF_SAVE, 5);
    want[OFF_SPELL_LOCK] = mg_b[OFF_SPELL_LOCK];
    want[OFF_AI] = mg_b[OFF_AI];
    put16(want, OFF_HP_MAX, 0);
    EXPECT_TRUE(char_is("MG-2", &out, want));
    EXPECT_EQ(N(0), N(out.hp_max));
    EXPECT_EQ(N(a.item_ids[15]), N(out.item_ids[15]));
}

// MG-3 (GD-1.0.1 PD-3): a sailor whose B has hp_max 1: hp_max A's.
UTEST(board, MG_3_sailor_hp_max_1)
{
    CHARACTER a;
    CHARACTER b;
    CHARACTER out;
    mg_set(&a, &b, 1);
    board_member_merge(&out, &a, &b, false);
    EXPECT_EQ(N(0x1234), N(out.hp_max));
}

// MG-4: out aliasing before (MG-1) and fight (MG-2): the same bytes.
UTEST(board, MG_4_aliases)
{
    CHARACTER a;
    CHARACTER b;
    CHARACTER want1;
    CHARACTER want2;
    mg_set(&a, &b, 0);
    board_member_merge(&want1, &a, &b, true);
    board_member_merge(&want2, &a, &b, false);
    uint8_t w1[REC];
    uint8_t w2[REC];
    world_character_write(&want1, w1);
    world_character_write(&want2, w2);
    CHARACTER x = b;
    board_member_merge(&x, &a, &x, true);
    EXPECT_TRUE(char_is("MG-4 before", &x, w1));
    CHARACTER y = a;
    board_member_merge(&y, &y, &b, false);
    EXPECT_TRUE(char_is("MG-4 fight", &y, w2));
}

// ------------------------------------------------------------------ BR: board_result_apply

// BR-1 (GD-1.0.1 PD-5, AC-19; TA-1.0.1.11 AD-8): r1, r3 and r4 (the last, past the count word) each
// the merge of their own sailor and record; r0, r2, r5, the count word and the length unchanged;
// crew_hp[11] 4, [13] 0, [14] 7, the others kept; CREW.PIM untouched.
UTEST(board, BR_1_sailors)
{
    ASSERT_TRUE(begin("br1"));
    fix_b();
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    ASSERT_TRUE(crw_load());
    EXPECT_EQ(N(crw_n), N(got_crw_n));
    EXPECT_EQ(N(4), N(get16(got_crw, 0)));
    EXPECT_TRUE(crw_rec_kept(0));
    EXPECT_TRUE(crw_rec_merged(1, 0));
    EXPECT_TRUE(crw_rec_kept(2));
    EXPECT_TRUE(crw_rec_merged(3, 1));
    EXPECT_TRUE(crw_rec_merged(4, 2));
    EXPECT_TRUE(crw_rec_kept(5));
    const int16_t *hp = g_world.game.crew_hp;
    EXPECT_EQ(N(110), N(hp[10]));
    EXPECT_EQ(N(4), N(hp[11]));
    EXPECT_EQ(N(112), N(hp[12]));
    EXPECT_EQ(N(0), N(hp[13]));
    EXPECT_EQ(N(7), N(hp[14]));
    for (int i = 15; i < 120; i++) {
        EXPECT_EQ(N(100 + i), N(hp[i]));
    }
    size_t n = 0;
    uint8_t *pim = load("CREW.PIM", &n);
    EXPECT_TRUE(pim != NULL && n == sizeof crew_pim && same("CREW.PIM", pim, crew_pim, n));
    host_free(pim);
}

// BR-2 (GD-1.0.1 PD-3, AC-17): each officer 0-9 (9 last) the merge of BOARD.CRW's record with the
// party's; crew_hp[0..9] the fight's hp; crew_alive 10 (officers 1 and 3-9; sailors s1 and s4).
UTEST(board, BR_2_officers)
{
    ASSERT_TRUE(begin("br2"));
    fix_b();
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    for (int i = 0; i < 10; i++) {
        EXPECT_TRUE(officer_merged(i));
        EXPECT_EQ(N(officer_hp[i]), N(g_world.game.crew_hp[i]));
    }
    EXPECT_EQ(N(0), N(g_party.crew[0].hp));
    EXPECT_EQ(N(-3), N(g_party.crew[2].hp));
    EXPECT_EQ(N(17 + 9), N(g_party.crew[9].thac0));
    EXPECT_EQ(N(10), N(g_party.crew_alive));
}

// BR-3 (GD-1.0.1 RL-1): DEFAULT.PTY, read back, holds the merged officers, crew_alive 10 and the
// split's sentinels; g_party's split the new one (spare 8: gunners 5, sailing 1, spare 2;
// gunners_needed 5), ship.crew 8.
UTEST(board, BR_3_pty_before_split)
{
    ASSERT_TRUE(begin("br3"));
    fix_b();
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    size_t n = 0;
    uint8_t *b = load("DEFAULT.PTY", &n);
    ASSERT_TRUE(b != NULL);
    ASSERT_EQ(N(PARTY_SIZE), N(n));
    static PARTY p;
    world_party_read(b, &p);
    host_free(b);
    for (int i = 0; i < 10; i++) {
        uint8_t want[REC];
        merge_want(want, fight_rec[i], before_rec[i], true);
        EXPECT_TRUE(char_is("DEFAULT.PTY officer", &p.crew[i], want));
    }
    EXPECT_EQ(N(10), N(p.crew_alive));
    EXPECT_EQ(N(0x1111), N(p.gunners_needed));
    EXPECT_EQ(N(0x2222), N(p.gunners));
    EXPECT_EQ(N(0x3333), N(p.spare_crew));
    EXPECT_EQ(N(0x4444), N(p.sailing_crew));
    EXPECT_EQ(N(5), N(g_party.gunners_needed));
    EXPECT_EQ(N(5), N(g_party.gunners));
    EXPECT_EQ(N(1), N(g_party.sailing_crew));
    EXPECT_EQ(N(2), N(g_party.spare_crew));
    EXPECT_EQ(N(8), N(g_world.game.ship.crew));
}

// BR-4's row: slot 0's crew and crew_min on fixture B, then the split's four and ship.crew.
typedef struct SplitRow {
    int16_t slot0_crew;
    uint8_t crew_min;
    int16_t gunners, sailing, spare;
    uint8_t ship_crew;
} SplitRow;

// BR-4 (CP_340 F-2): fixture B (crew_alive 10, positions 0 and 5: spare 8), needed against spare
// (9 and 7), crew_min against what is left (2 against 1, 1 and 3 against 2); gunners_needed 5 for
// B (slot 9 with item -1 counted, slot 3 with item 0 not).
UTEST(board, BR_4_split)
{
    static const SplitRow rows[5] = {
        {2, 1, 5, 1, 2, 8}, // B itself
        {6, 1, 8, 0, 0, 8}, // (a) needed 9
        {4, 2, 7, 1, 0, 8}, // (b) needed 7, crew_min 2
        {3, 1, 6, 1, 1, 8}, // (c) needed 6, crew_min 1
        {3, 3, 6, 2, 0, 8}, // (d) needed 6, crew_min 3
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(begin("br4"));
        fix_b();
        g_world.game.ship.slots[0].crew = rows[i].slot0_crew;
        g_world.game.ship.crew_min = rows[i].crew_min;
        ASSERT_TRUE(files_put(true, true, true));
        ASSERT_TRUE(applied());
        EXPECT_EQ(N(10), N(g_party.crew_alive));
        EXPECT_EQ(N(rows[i].slot0_crew + 3), N(g_party.gunners_needed));
        EXPECT_EQ(N(rows[i].gunners), N(g_party.gunners));
        EXPECT_EQ(N(rows[i].sailing), N(g_party.sailing_crew));
        EXPECT_EQ(N(rows[i].spare), N(g_party.spare_crew));
        EXPECT_EQ(N(rows[i].ship_crew), N(g_world.game.ship.crew));
    }
}

// BR-4 (e): positions 0-5 filled and crew_alive 4 (only officers 6-9 alive, no sailor): spare -2,
// gunners -2, spare 0, sailing 0, ship.crew FEh.
UTEST(board, BR_4e_negative_spare)
{
    ASSERT_TRUE(begin("br4e"));
    fix_b();
    for (int i = 0; i < 6; i++) {
        put16(fight_rec[i], OFF_HP, 0);
        g_party.crew_positions[i] = (uint8_t)(i + 1);
    }
    crw_begin(0);
    sailor_n = 0;
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    EXPECT_EQ(N(4), N(g_party.crew_alive));
    EXPECT_EQ(N(5), N(g_party.gunners_needed));
    EXPECT_EQ(N(-2), N(g_party.gunners));
    EXPECT_EQ(N(0), N(g_party.spare_crew));
    EXPECT_EQ(N(0), N(g_party.sailing_crew));
    EXPECT_EQ(N(0xFE), N(g_world.game.ship.crew));
}

// BR-5 (GD-1.0.1 PD-2, AC-16): OPCREW.CRW of count 5 at hp 6, 0, -2, 1, 9 purged by C10's
// crew_file_purge_dead; the table pre-filled 7777h: entries 0-2 6, 1, 9 and 3-143 0 (143
// asserted); tactic, the enemy's speed and the song kept.
UTEST(board, BR_5_purged)
{
    ASSERT_TRUE(begin("br5"));
    fix_b();
    op_begin(5);
    static const int16_t hps[5] = {6, 0, -2, 1, 9};
    for (int k = 0; k < 5; k++) {
        op_add(hps[k]);
    }
    ASSERT_TRUE(files_put(true, true, true));
    char name[] = "opcrew.crw";
    crew_file_purge_dead(name);
    size_t n = 0;
    uint8_t *b = load("OPCREW.CRW", &n);
    ASSERT_TRUE(b != NULL);
    EXPECT_EQ(N(2 + 3 * REC), N(n));
    host_free(b);
    ASSERT_TRUE(applied());
    EXPECT_EQ(N(6), N(g_world.enemy_crew_hp[0]));
    EXPECT_EQ(N(1), N(g_world.enemy_crew_hp[1]));
    EXPECT_EQ(N(9), N(g_world.enemy_crew_hp[2]));
    for (int k = 3; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[k]));
    }
    EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[143]));
    EXPECT_EQ(N(3), N(g_world.game.enemy_tactic));
    EXPECT_EQ(N(7), N(g_world.dgroup.enemy_obj.speed));
    EXPECT_EQ(N(2), N(g_world.dgroup.travel_song));
}

// BR-6 (GD-1.0.1 PD-69): count 144, record k at hp k + 1: entry k k + 1, up to 143's 144.
UTEST(board, BR_6_144)
{
    ASSERT_TRUE(begin("br6"));
    fix_b();
    op_begin(144);
    for (int k = 0; k < 144; k++) {
        op_add(k + 1);
    }
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        EXPECT_EQ(N(k + 1), N(g_world.enemy_crew_hp[k]));
    }
    EXPECT_EQ(N(144), N(g_world.enemy_crew_hp[143]));
}

// BR-7 (TA-1.0.1.11 AD-12; GD-1.0.1 RL-4): count 145: FATAL_PORT "board_result_apply", entries
// 0-143 filled.
UTEST(board, BR_7_145)
{
    ASSERT_TRUE(begin("br7"));
    fix_b();
    op_begin(145);
    for (int k = 0; k < 145; k++) {
        op_add(k + 1);
    }
    ASSERT_TRUE(files_put(true, true, true));
    EXPECT_TRUE(run_landed(board_result_apply));
    EXPECT_TRUE(fatal_is(FATAL_PORT, 0, "board_result_apply"));
    for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        EXPECT_EQ(N(k + 1), N(g_world.enemy_crew_hp[k]));
    }
}

// BR-8's row: OPCREW.CRW's count word and record hp (none: -1000), the song before, then the
// tactic, the enemy's speed and the song after.
typedef struct EnemyRow {
    int word;
    int hp;
    uint8_t song;
    uint8_t tactic;
    int16_t speed;
    uint8_t song_after;
} EnemyRow;

// BR-8: no enemy alive (count 1 at hp 0 with songs 2, 3, 1; count 0; count FFFFh before a living
// record): tactic 6, the enemy's speed 0, song 2 becomes 1, 3 and 1 kept, the table 0; count 1 at
// hp 1: tactic 3, speed 7, song 2 kept.
UTEST(board, BR_8_no_enemy)
{
    static const EnemyRow rows[6] = {
        {1, 0, 2, 6, 0, 1}, {1, 0, 3, 6, 0, 3},     {1, 0, 1, 6, 0, 1},
        {1, 1, 2, 3, 7, 2}, {0, -1000, 2, 6, 0, 1}, {0xFFFF, 5, 2, 6, 0, 1},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(begin("br8"));
        fix_b();
        op_begin(rows[i].word);
        if (rows[i].hp != -1000) {
            op_add(rows[i].hp);
        }
        g_world.dgroup.travel_song = rows[i].song;
        ASSERT_TRUE(files_put(true, true, true));
        g_rec_n = 0; // [DR-1.0.1 #375]
        ASSERT_TRUE(applied());
        // [DR-1.0.1 #375] BR-1: the music stops when song 2 becomes 1, and only then.
        EXPECT_STREQ(rows[i].song != rows[i].song_after ? "stop" : "", rec_text());
        EXPECT_EQ(N(rows[i].tactic), N(g_world.game.enemy_tactic));
        EXPECT_EQ(N(rows[i].speed), N(g_world.dgroup.enemy_obj.speed));
        EXPECT_EQ(N(rows[i].song_after), N(g_world.dgroup.travel_song));
        if (rows[i].word != 1) {
            for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
                EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[k]));
            }
        } else {
            EXPECT_EQ(N(rows[i].hp), N(g_world.enemy_crew_hp[0]));
        }
    }
}

// BR-9's row: difficulty, helm, the helmsman's level, speed_penalty, maneuver_penalty; then the
// speed, the maneuver (-1: not asserted) and reverse_speed_max.
typedef struct ShipRow {
    int16_t difficulty;
    uint8_t helm;
    uint8_t level;
    uint8_t penalty;
    int8_t maneuver_penalty;
    uint8_t speed;
    int maneuver;
    int16_t reverse;
} ShipRow;

// BR-9 (CP_340 F-6, F-7): helm 9 (speed 5) less penalty 2 and 4 gives 3 and 1, reverse 2 and 1,
// the seed unchanged; EASY on helm 2 at levels 14 and 18 (speed 7 raised to 8, 9 kept), maneuver
// 0; difficulty 1 on helm 2 at level 14: speed 7, maneuver_base 2 + the penalty's -1 = 1.
UTEST(board, BR_9_ship)
{
    static const ShipRow rows[5] = {
        {1, 9, 0, 2, 0, 3, -1, 2},  {1, 9, 0, 4, 0, 1, -1, 1},  {0, 2, 14, 0, -1, 8, 0, 2},
        {0, 2, 18, 0, -1, 9, 0, 2}, {1, 2, 14, 0, -1, 7, 1, 2},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(begin("br9"));
        fix_b();
        g_prefs.difficulty = rows[i].difficulty;
        g_world.game.ship.helm = rows[i].helm;
        g_party.position_level[2] = rows[i].level;
        g_world.game.speed_penalty = rows[i].penalty;
        g_world.game.maneuver_penalty = rows[i].maneuver_penalty;
        ASSERT_TRUE(files_put(true, true, true));
        ASSERT_TRUE(applied());
        EXPECT_EQ(N(rows[i].speed), N(g_world.game.ship.speed));
        if (rows[i].maneuver >= 0) {
            EXPECT_EQ(N(rows[i].maneuver), N(g_world.game.ship.maneuver));
        }
        EXPECT_EQ(N(rows[i].reverse), N(g_world.dgroup.reverse_speed_max));
        EXPECT_EQ(N(SEED), N(g_rand.seed));
    }
}

// BR-9: helm 6 (3 + a draw of 4) less penalty 2 from the same seed: the speed from the model's
// first draw, the seed one step on.
UTEST(board, BR_9_helm_6)
{
    ASSERT_TRUE(begin("br9h6"));
    fix_b();
    g_world.game.ship.helm = 6;
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    uint32_t m = SEED;
    int16_t r = m_draw(&m);
    int16_t speed = (int16_t)(3 + (int32_t)r * 4 / 0x8000 - 2);
    EXPECT_EQ(N(speed), N(g_world.game.ship.speed));
    EXPECT_EQ(N(speed > 2 ? 2 : speed), N(g_world.dgroup.reverse_speed_max));
    EXPECT_EQ(N(m), N(g_rand.seed));
}

// BR-10 (GD-1.0.1 RL-22): no BOARD.CRW: 2Ch with crew_alive still 30; no DEFAULT.CRW: 3Ch with the
// officers already merged; no OPCREW.CRW: 79h with DEFAULT.PTY written and the split done.
UTEST(board, BR_10_error_codes)
{
    ASSERT_TRUE(begin("br10a"));
    fix_b();
    ASSERT_TRUE(files_put(false, true, true));
    EXPECT_TRUE(run_landed(board_result_apply));
    EXPECT_TRUE(fatal_is(FATAL_ERROR_CODE, 0x2C, NULL));
    EXPECT_EQ(N(30), N(g_party.crew_alive));

    ASSERT_TRUE(begin("br10b"));
    fix_b();
    ASSERT_TRUE(files_put(true, false, true));
    EXPECT_TRUE(run_landed(board_result_apply));
    EXPECT_TRUE(fatal_is(FATAL_ERROR_CODE, 0x3C, NULL));
    for (int i = 0; i < 10; i++) {
        EXPECT_TRUE(officer_merged(i));
    }
    EXPECT_FALSE(cur_has("DEFAULT.PTY"));

    ASSERT_TRUE(begin("br10c"));
    fix_b();
    ASSERT_TRUE(files_put(true, true, false));
    EXPECT_TRUE(run_landed(board_result_apply));
    EXPECT_TRUE(fatal_is(FATAL_ERROR_CODE, 0x79, NULL));
    EXPECT_TRUE(cur_has("DEFAULT.PTY"));
    EXPECT_EQ(N(5), N(g_party.gunners));
    EXPECT_EQ(N(2), N(g_party.spare_crew));
    EXPECT_EQ(N(0x7777), N(g_world.enemy_crew_hp[0]));
}

// BR-11 (TA-1.0.1.11 AD-8, AD-12; GD-1.0.1 RL-4): (a) a 4th sailor with no record left: FATAL_PORT
// after r1, r3 and r4 are written; (b) 111 records, r109 and r110 alive with a sailor each:
// FATAL_PORT after r109 is written and crew_hp[119] set, r110 unchanged; (c) r110 downed and one
// sailor: no fatal, crew_hp[119] set.
UTEST(board, BR_11_no_room)
{
    ASSERT_TRUE(begin("br11a"));
    fix_b();
    sailor_add(3, 12);
    ASSERT_TRUE(files_put(true, true, true));
    EXPECT_TRUE(run_landed(board_result_apply));
    EXPECT_TRUE(fatal_is(FATAL_PORT, 0, "board_result_apply"));
    ASSERT_TRUE(crw_load());
    EXPECT_TRUE(crw_rec_merged(1, 0));
    EXPECT_TRUE(crw_rec_merged(3, 1));
    EXPECT_TRUE(crw_rec_merged(4, 2));

    for (int c = 0; c < 2; c++) {
        ASSERT_TRUE(begin(c == 0 ? "br11b" : "br11c"));
        fix_b();
        crw_begin(111);
        for (int r = 0; r < 111; r++) {
            crw_add(r == 109 || (r == 110 && c == 0) ? 5 : 0, 5);
        }
        sailor_n = 0;
        sailor_add(4, 12);
        if (c == 0) {
            sailor_add(6, 12);
        }
        ASSERT_TRUE(files_put(true, true, true));
        bool landed = run_landed(board_result_apply);
        if (c == 0) {
            EXPECT_TRUE(landed);
            EXPECT_TRUE(fatal_is(FATAL_PORT, 0, "board_result_apply"));
        } else {
            EXPECT_FALSE(landed);
            EXPECT_TRUE(proc_last_fatal() == NULL);
        }
        EXPECT_EQ(N(4), N(g_world.game.crew_hp[119]));
        ASSERT_TRUE(crw_load());
        EXPECT_EQ(N(crw_n), N(got_crw_n));
        EXPECT_TRUE(crw_rec_merged(109, 0));
        EXPECT_TRUE(crw_rec_kept(110));
        EXPECT_TRUE(crw_rec_kept(108));
    }
}

// BR-12 (GD-1.0.1 PD-5): BOARD.CRW with s1's and s3's sailors only: r1 and r3 merged, r4 unchanged,
// crew_hp[14] still 114; no fatal; crew_alive 9.
UTEST(board, BR_12_board_ends_first)
{
    ASSERT_TRUE(begin("br12"));
    fix_b();
    sailor_n = 2;
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    ASSERT_TRUE(crw_load());
    EXPECT_TRUE(crw_rec_merged(1, 0));
    EXPECT_TRUE(crw_rec_merged(3, 1));
    EXPECT_TRUE(crw_rec_kept(4));
    EXPECT_EQ(N(114), N(g_world.game.crew_hp[14]));
    EXPECT_EQ(N(9), N(g_party.crew_alive));
}

// DEFAULT.CRW's tail: n bytes of a pattern after the records.
static void crw_tail(size_t n)
{
    for (size_t i = 0; i < n; i++) {
        crw[crw_n + i] = pat(P_CRW + 99, i);
    }
    crw_n += n;
}

// BR-13: fixture B with 100 bytes after r5: the walk ends at the partial record, which stays with
// the length; BR-1's records hold.
UTEST(board, BR_13_partial_record)
{
    ASSERT_TRUE(begin("br13"));
    fix_b();
    crw_tail(100);
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    ASSERT_TRUE(crw_load());
    EXPECT_EQ(N(crw_n), N(got_crw_n));
    size_t tail = 2 + 6 * (size_t)REC;
    EXPECT_TRUE(got_crw_n == crw_n && same("tail", got_crw + tail, crw + tail, 100));
    EXPECT_TRUE(crw_rec_merged(1, 0));
    EXPECT_TRUE(crw_rec_merged(3, 1));
    EXPECT_TRUE(crw_rec_merged(4, 2));
    EXPECT_TRUE(crw_rec_kept(5));
    EXPECT_EQ(N(7), N(g_world.game.crew_hp[14]));
}

// BR-14: DEFAULT.CRW the count word alone, BOARD.CRW the officers alone: no sailor, no fatal;
// crew_hp[10..119] kept, crew_alive 8.
UTEST(board, BR_14_no_sailors)
{
    ASSERT_TRUE(begin("br14"));
    fix_b();
    crw_begin(0);
    sailor_n = 0;
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    ASSERT_TRUE(crw_load());
    EXPECT_EQ(N(2), N(got_crw_n));
    for (int i = 10; i < 120; i++) {
        EXPECT_EQ(N(100 + i), N(g_world.game.crew_hp[i]));
    }
    EXPECT_EQ(N(8), N(g_party.crew_alive));
}

// [DR-1.0.1 #351] BR-15 (CP_340 F-1): the sailors' hp 1, 0 and 7: the one at 1 is counted
// (crew_alive 10: the officers' 8 and two), the one at 0 not.
UTEST(board, BR_15_sailor_hp_1)
{
    ASSERT_TRUE(begin("br15"));
    fix_b();
    sailor_n = 0;
    sailor_add(1, 12);
    sailor_add(0, 13);
    sailor_add(7, 10);
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    EXPECT_EQ(N(10), N(g_party.crew_alive));
    EXPECT_EQ(N(1), N(g_world.game.crew_hp[11]));
}

// [DR-1.0.1 #351] BR-16 (CP_340 F-4; the record buffer starts zeroed): a BOARD.CRW of one zero
// byte: every officer's read is short and gives hp 0: crew_hp[0..9] 0, each officer's hp 0, none
// alive, no sailor matched.
UTEST(board, BR_16_short_board)
{
    ASSERT_TRUE(begin("br16"));
    fix_b();
    ASSERT_TRUE(files_put(false, true, true));
    static const uint8_t zero[1] = {0};
    ASSERT_TRUE(put_board(zero, sizeof zero));
    ASSERT_TRUE(applied());
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(0), N(g_world.game.crew_hp[i]));
        EXPECT_EQ(N(0), N(g_party.crew[i].hp));
    }
    EXPECT_EQ(N(0), N(g_party.crew_alive));
    EXPECT_EQ(N(111), N(g_world.game.crew_hp[11]));
}

// [DR-1.0.1 #351] BR-17 (CP_340 F-3; the count word starts at 0): an empty OPCREW.CRW: no record,
// the table all 0, no enemy alive: tactic 6 and the enemy's speed 0. BOARD.CRW's last sailor, which
// the shared record buffer still holds, has hp 7.
UTEST(board, BR_17_empty_opcrew)
{
    ASSERT_TRUE(begin("br17"));
    fix_b();
    ASSERT_TRUE(files_put(true, true, false));
    ASSERT_TRUE(put_cur("OPCREW.CRW", "", 0));
    ASSERT_TRUE(applied());
    for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[k]));
    }
    EXPECT_EQ(N(6), N(g_world.game.enemy_tactic));
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.speed));
}

// [DR-1.0.1 #351] BR-18 (CP_340 F-2): the split reads the 6 positions and the 10 slots alone: with
// the thac0 before the positions 9 and the 14 bytes before the slots a filled slot of crew 5,
// fixture B's split stays BR-4's (spare 8, needed 5: gunners 5, sailing 1, spare 2).
UTEST(board, BR_18_split_bounds)
{
    ASSERT_TRUE(begin("br18"));
    fix_b();
    g_party.position_thac0[5] = 9;
    SHIP *s = &g_world.game.ship;
    size_t before = sizeof s->unknown_0c + 2 * sizeof(int16_t) - sizeof(SHIP_SLOT);
    s->unknown_0c[before] = 1;
    s->unknown_0c[before + 8] = 5;
    ASSERT_TRUE(files_put(true, true, true));
    ASSERT_TRUE(applied());
    EXPECT_EQ(N(5), N(g_party.gunners_needed));
    EXPECT_EQ(N(5), N(g_party.gunners));
    EXPECT_EQ(N(1), N(g_party.sailing_crew));
    EXPECT_EQ(N(2), N(g_party.spare_crew));
}

// [DR-1.0.1 #351] BR-19 (CP_340 F-3, D-3): an OPCREW.CRW of the count's low byte alone, 2: the
// word's other byte stays 0, so two records, both reads empty: entries 0 and 1 the hp the record
// buffer still holds (BOARD.CRW's last sailor's, 7), the rest 0; enemies alive: tactic and speed
// kept.
UTEST(board, BR_19_one_byte_opcrew)
{
    ASSERT_TRUE(begin("br19"));
    fix_b();
    ASSERT_TRUE(files_put(true, true, false));
    static const uint8_t two[1] = {2};
    ASSERT_TRUE(put_cur("OPCREW.CRW", two, sizeof two));
    ASSERT_TRUE(applied());
    for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        EXPECT_EQ(N(k < 2 ? 7 : 0), N(g_world.enemy_crew_hp[k]));
    }
    EXPECT_EQ(N(3), N(g_world.game.enemy_tactic));
    EXPECT_EQ(N(7), N(g_world.dgroup.enemy_obj.speed));
}

// ------------------------------------------------------- BC: through OTC's write-back and back

enum {
    // An ITEM's fields the write-back copies (ITEM.md): flags, id, charges, quantity.
    OFF_FLAGS = 0x26,
    OFF_ITEM_ID = 0x28,
    OFF_CHARGES = 0x40,
    OFF_Q = 0x41,
    PIM_SLOTS = 16,
    BLOCK = PIM_SLOTS * ITEM_SIZE,
    ITEM_FLAGS = 0x0103,
    READIED = 0x40,
    SAVE_BYTES = 24000
};

static FONT *f_one;
static uint8_t save_block[SAVE_BYTES];
static uint8_t bc_pim[10 * BLOCK];
static uint8_t bc_crew_pim[6 * BLOCK];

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

// The fonts, a 320 x 200 target, the colours and g_save_buffer, for the snapshot's status boxes.
static bool screen_set(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 4);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *t = drawbuf_create(320, 200, 0, 0x39, 0x400, 10, &pos, &margin);
    if (t == NULL) {
        return false;
    }
    drawbuf_select(t);
    gui_set_colors(0xB0, 0xB5, 0xBA);
    g_mouse_present = 0;
    g_save_buffer = save_block;
    return true;
}

// A .PIM item: every byte a pattern of seed, then id, flags 0103h, quantity q and charges c.
static void pim_item(uint8_t *p, unsigned seed, int16_t id, int8_t q, uint8_t c)
{
    for (int k = 0; k < ITEM_SIZE; k++) {
        p[k] = (uint8_t)(seed * 37u + (unsigned)k * 7u + 1u);
    }
    put16(p, OFF_FLAGS, ITEM_FLAGS);
    put16(p, OFF_ITEM_ID, id);
    p[OFF_CHARGES] = c;
    p[OFF_Q] = (uint8_t)q;
}

static uint8_t *pim_at(uint8_t *pim, int block, int slot)
{
    return pim + ((size_t)block * PIM_SLOTS + (size_t)slot) * ITEM_SIZE;
}

// A crew member for board_crew_build: a warrior of level 1 (test_cleanup.c's chr), hp and id.
static void bc_member(CHARACTER *c, int16_t id, int16_t hp)
{
    memset(c, 0, sizeof *c);
    c->id = id;
    c->hp = hp;
    c->hp_max = hp > 0 ? hp : 5;
    c->level = 1;
    c->class_bits = 4;
    c->icon = 20;
    snprintf(c->name, sizeof c->name, "M%d", id);
}

static const int16_t bc_crw_hp[6] = {0, 6, 0, 3, 9, 0};
static const int16_t bc_ids0[16] = {59, 0, 60, 61};

// BC-1's current game and World: the party's officers (SF3's GD:PD-3 values; officer 0's item_ids
// those of DEFAULT.PIM's block 0), DEFAULT.CRW of count 6 (r1, r3 and r4 living), DEFAULT.PIM's
// officer 0 slots 0 (id 59, q 3, charges 5), 2 (arrows 60, q 10) and 3 (arrows 61, q 4), CREW.PIM's
// six blocks, DEFAULT.CRG of count 0, the six ROL, OPCREW.CRW of count 3 at hp 4, 0, 2; no fight
// (the snapshot loads without an installation).
static bool bc_game(void)
{
    for (int i = 0; i < 10; i++) {
        CHARACTER *o = &g_party.crew[i];
        bc_member(o, (int16_t)(i + 1), (int16_t)(5 + i));
        o->spell_lock = 0;
        o->ai = 0;
        o->ac_bonus = 8;
        for (int k = 0; k < 5; k++) {
            o->save_bonus[k] = (uint8_t)(k + 1);
        }
        o->thac0 = (int16_t)(17 + i);
        if (i == 0) {
            memcpy(o->item_ids, bc_ids0, sizeof bc_ids0);
        }
    }
    g_party.crew_alive = 13;
    g_party.sailor_count = 6;
    static uint8_t b[2 + 6 * REC];
    put16(b, 0, 6);
    for (int r = 0; r < 6; r++) {
        CHARACTER c;
        bc_member(&c, (int16_t)(101 + r), bc_crw_hp[r]);
        world_character_write(&c, b + 2 + (size_t)r * REC);
    }
    bool ok = put_cur("DEFAULT.CRW", b, sizeof b);
    for (int k = 0; k < 10 * PIM_SLOTS; k++) {
        pim_item(bc_pim + (size_t)k * ITEM_SIZE, (unsigned)k, 0, 0, 0);
    }
    pim_item(pim_at(bc_pim, 0, 0), 0, 59, 3, 5);
    pim_item(pim_at(bc_pim, 0, 2), 2, 60, 10, 0);
    pim_item(pim_at(bc_pim, 0, 3), 3, 61, 4, 0);
    for (int k = 0; k < 6 * PIM_SLOTS; k++) {
        pim_item(bc_crew_pim + (size_t)k * ITEM_SIZE, 0x500u + (unsigned)k, 0, 0, 0);
    }
    for (int blk = 0; blk < 6; blk++) {
        pim_item(pim_at(bc_crew_pim, blk, 0), 0x600u + (unsigned)blk, (int16_t)(120 + blk),
                 (int8_t)(5 + blk), 3);
    }
    static const uint8_t zero[2] = {0, 0};
    static const char *const rols[6] = {"PORT10.ROL", "PORT20.ROL", "PORT21.ROL",
                                        "PORT30.ROL", "PORT60.ROL", "PORT70.ROL"};
    ok = ok && put_cur("DEFAULT.PIM", bc_pim, sizeof bc_pim) &&
         put_cur("CREW.PIM", bc_crew_pim, sizeof bc_crew_pim) &&
         put_cur("DEFAULT.CRG", zero, sizeof zero);
    for (int i = 0; ok && i < 6; i++) {
        ok = put_cur(rols[i], zero, sizeof zero);
    }
    static const int16_t op_hp[3] = {4, 0, 2};
    op_begin(3);
    for (int k = 0; k < 3; k++) {
        op_add(op_hp[k]);
    }
    ok = ok && put_cur("OPCREW.CRW", op, op_n);
    world_b();
    g_world.dgroup.combat_state = 0;
    g_world.dgroup.enemy_present = 0;
    return ok;
}

// BOARD.CRW in the store, read whole into b (at most n bytes); its length.
static size_t board_get(uint8_t *b, size_t n)
{
    FILEOBJ *f = file_open("board.crw", "r");
    if (f == NULL) {
        return 0;
    }
    size_t got = file_read(f, b, (uint32_t)n);
    file_close(f);
    return got;
}

// OTC's fight on BOARD.CRW (WB-1's stand-ins): officer 0 hp 2, xp 5000, ac_bonus 3, save_bonus[4]
// 2; the sailors of r1, r3 and r4 hp 2, 0 and 7.
static bool bc_fight_board(void)
{
    static uint8_t b[13 * REC];
    if (board_get(b, sizeof b) != sizeof b) {
        return false;
    }
    put16(b, OFF_HP, 2);
    put32(b, OFF_XP, 5000);
    b[OFF_AC] = 3;
    b[OFF_SAVE + 4] = 2;
    static const int16_t hp[3] = {2, 0, 7};
    for (int k = 0; k < 3; k++) {
        put16(b + (size_t)(10 + k) * REC, OFF_HP, hp[k]);
    }
    return put_board(b, sizeof b);
}

static int8_t m_refill(uint32_t *s) { return (int8_t)((int32_t)m_draw(s) * 5 / 0x8000 + 15); }

static void bc_free(OtcState *s)
{
    item_lists_free(s->crew_items, s->crew_count);
    mem_free(s->sailor_index, NULL);
    s->crew_items = NULL;
    s->sailor_index = NULL;
}

// BC-1 (GD-1.0.1 PD-3, PD-5, PD-6, PD-95, AC-20; TA-1.0.1.11 AD-6): a current game, its snapshot
// (save_game "temp") and DEFAULT.PTY; C10's board_crew_build on locals and a fixed stream; the
// fight's changes (officer 0's arrows at r1 - 5, the charges 5 - 2, slot 0 READIED, slot 3's id 0
// by a DROP; BOARD.CRW's); combat_items_write_back and OPCREW.CRW purged; the party clobbered,
// load_game("temp.gsf"), board_result_apply, then board_crew_build again. DEFAULT.PIM as the
// write-back left it (arrows r1 - 5, below 15; charges 3; 40h; slot 3's id 0); CREW.PIM as the
// write-back left it; officer 0's GD:PD-3 fields the snapshot's, the dropped id included in
// item_ids, his hp and xp the fight's; each sailor in his own record, with his record's ai; the
// enemy table the survivors; the second build refills the arrows to the model's next draw.
UTEST(board, BC_1_chain)
{
    ASSERT_TRUE(begin("bc1"));
    ASSERT_TRUE(screen_set());
    ASSERT_TRUE(bc_game());
    char name[16] = "temp";
    ASSERT_EQ(N(0), N(save_game(name)));
    party_write(&g_party, "default.pty");
    static PARTY snap;
    snap = g_party;

    static PARTY lp;
    static OtcState ls;
    BorlandRand rng = {SEED};
    memset(&lp, 0, sizeof lp);
    memset(&ls, 0, sizeof ls);
    board_crew_build(&lp, &ls, &rng);
    uint32_t m = SEED;
    int8_t r1 = m_refill(&m);
    (void)m_refill(&m);
    ASSERT_EQ(N(13), N(ls.crew_count));
    ASSERT_EQ(N(60), N(ls.crew_items[0][1].id));
    ASSERT_EQ(N(r1), N(ls.crew_items[0][1].quantity));
    ASSERT_EQ(N(61), N(ls.crew_items[0][2].id));
    ls.crew_items[0][1].quantity = (int8_t)(r1 - 5);
    ls.crew_items[0][0].charges = 3;
    ls.crew_items[0][0].flags |= READIED;
    ls.crew_items[0][2].id = 0;
    ASSERT_TRUE(bc_fight_board());
    combat_items_write_back(&ls);
    bc_free(&ls);
    char opname[] = "opcrew.crw";
    crew_file_purge_dead(opname);
    size_t pim_n = 0;
    uint8_t *pim_wb = load("DEFAULT.PIM", &pim_n);
    size_t crew_n = 0;
    uint8_t *crew_wb = load("CREW.PIM", &crew_n);
    ASSERT_TRUE(pim_wb != NULL && crew_wb != NULL);

    memset(&g_party, 0xA5, sizeof g_party);
    char snapshot[16] = "temp.gsf";
    EXPECT_EQ(N(0), N(load_game(snapshot)));
    EXPECT_TRUE(applied());

    size_t n = 0;
    uint8_t *pim = load("DEFAULT.PIM", &n);
    EXPECT_TRUE(pim != NULL && n == pim_n && same("DEFAULT.PIM", pim, pim_wb, n));
    if (pim != NULL && n == sizeof bc_pim) {
        int8_t arrows = (int8_t)pim_at(pim, 0, 2)[OFF_Q];
        EXPECT_EQ(N(r1 - 5), N(arrows));
        EXPECT_LT(N(arrows), N(15));
        EXPECT_EQ(N(3), N(pim_at(pim, 0, 0)[OFF_CHARGES]));
        EXPECT_EQ(N(ITEM_FLAGS | READIED), N(get16(pim_at(pim, 0, 0), OFF_FLAGS)));
        EXPECT_EQ(N(0), N(get16(pim_at(pim, 0, 3), OFF_ITEM_ID)));
    }
    host_free(pim);
    uint8_t *crew_pim_now = load("CREW.PIM", &n);
    EXPECT_TRUE(crew_pim_now != NULL && n == crew_n && same("CREW.PIM", crew_pim_now, crew_wb, n));
    host_free(crew_pim_now);
    host_free(pim_wb);
    host_free(crew_wb);

    const CHARACTER *o = &g_party.crew[0];
    EXPECT_EQ(N(0), N(o->spell_lock));
    EXPECT_EQ(N(0), N(o->ai));
    EXPECT_EQ(N(8), N(o->ac_bonus));
    for (int k = 0; k < 5; k++) {
        EXPECT_EQ(N(k + 1), N(o->save_bonus[k]));
    }
    EXPECT_EQ(N(17), N(o->thac0));
    for (int j = 0; j < 16; j++) {
        EXPECT_EQ(N(bc_ids0[j]), N(o->item_ids[j]));
    }
    EXPECT_EQ(N(2), N(o->hp));
    EXPECT_EQ(N(5000), N(o->xp));
    EXPECT_EQ(N(snap.crew[9].thac0), N(g_party.crew[9].thac0));

    ASSERT_TRUE(crw_load());
    EXPECT_EQ(N(6), N(get16(got_crw, 0)));
    static const int16_t hp_after[6] = {0, 2, 0, 0, 7, 0};
    for (int r = 0; r < 6; r++) {
        CHARACTER c;
        world_character_read(got_crw + 2 + (size_t)r * REC, &c);
        EXPECT_EQ(N(101 + r), N(c.id));
        EXPECT_EQ(N(hp_after[r]), N(c.hp));
        EXPECT_EQ(N(0), N(c.ai));
    }
    EXPECT_EQ(N(2), N(g_world.game.crew_hp[11]));
    EXPECT_EQ(N(0), N(g_world.game.crew_hp[13]));
    EXPECT_EQ(N(7), N(g_world.game.crew_hp[14]));
    EXPECT_EQ(N(4), N(g_world.enemy_crew_hp[0]));
    EXPECT_EQ(N(2), N(g_world.enemy_crew_hp[1]));
    EXPECT_EQ(N(0), N(g_world.enemy_crew_hp[2]));

    memset(&lp, 0, sizeof lp);
    memset(&ls, 0, sizeof ls);
    board_crew_build(&lp, &ls, &rng);
    int8_t r3 = m_refill(&m);
    EXPECT_EQ(N(60), N(ls.crew_items[0][1].id));
    EXPECT_EQ(N(r3), N(ls.crew_items[0][1].quantity));
    EXPECT_GE(N(r3), N(15));
    EXPECT_LE(N(r3), N(19));
    EXPECT_EQ(N(m), N(rng.seed));
    bc_free(&ls);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr,
                "test_space_board: run with SDL_VIDEO_DRIVER=dummy, so that no real message "
                "box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
