// [DR-1.0.1 #221] space.caplog (TA-1.0.1.8 §4.5, §8, AD-6, AD-17; TA-1.0.1 §4.3, §4.9; GD-1.0.1
// RL-1, RL-4, RL-5; coding plan CP_221 §4): game/space's captain's log, caplog_date_text,
// caplog_entry_begin, caplog_append, caplog_entry_end and caplog_encounter_summary (SJ_decomp
// src/sf3/CODE_0BC5.c and SF3's disassembly; docs/game/sf3-combat.md "The captain's log",
// "Quirks"; docs/formats/GSF.md, CAPLOG's run text; traces/p704/p704_caplog with
// tools/scenarios/p704_caplog.expect; CP_221 F-1 to F-6's readings written in as literals).
//
// Every case starts from the program images of engine/files, game/world and engine/util (begin),
// with SCRATCH/<leaf> the current game, fresh, and no CAPLOG.TMP entry in the hand-off store (its
// entries outlive files_reset). The five run on a local World and PARTY; every case asserts g_world
// and g_party unchanged. One subscriber records each event's kind, a copy of its text (NULL kept
// apart), the local World's log_depth and CAPLOG.TMP's length (-1 without the entry) at the event,
// which show it comes after the call's own effect. The expected values are literals; nothing
// expected is computed by src/.
//
// Built a second time with SPACE_CAPLOG_EXITS as test_space_caplog_exits, whose caplog_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/events/events.h"
#include "engine/files/files.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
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

// ------------------------------------------------------------------------------ the events

enum { SEEN_MAX = 32, SEEN_TEXT = 512 };

// One event as the subscriber saw it.
typedef struct Seen {
    DomainEventKind kind;
    bool has_text;
    char text[SEEN_TEXT];
    int16_t depth;
    long tmp;
} Seen;

static Seen seen[SEEN_MAX];
static size_t seen_n;

// The local World and PARTY the five run on; the globals' marks.
static World tw;
static PARTY tp;
static World mark_world;
static PARTY mark_party;

// CAPLOG.TMP's length, -1 without the entry.
static long tmp_length(void)
{
    FILEOBJ *f = file_open("caplog.tmp", "r");
    if (f == NULL) {
        return -1;
    }
    long n = (long)files_open_length(f);
    file_close(f);
    return n;
}

// The subscriber: every event with its text, the local depth and CAPLOG.TMP's length.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (seen_n < SEEN_MAX) {
        Seen *s = &seen[seen_n];
        memset(s, 0, sizeof *s);
        s->kind = ev->kind;
        s->has_text = ev->text != NULL;
        if (ev->text != NULL) {
            snprintf(s->text, sizeof s->text, "%s", ev->text);
        }
        s->depth = tw.game.log_depth;
        s->tmp = tmp_length();
    }
    seen_n++;
}

// ------------------------------------------------------------------------------ the start

static char cur[PATH_LEN];

// The three modules at their program image, SCRATCH/<leaf> the current game, fresh, no CAPLOG.TMP
// entry, the local World and PARTY zero, the events cleared, the globals marked.
static void begin(const char *leaf)
{
    if (!host_init(true)) {
        exit(98);
    }
    files_reset();
    world_reset();
    util_reset();
    snprintf(cur, sizeof cur, "%s/%s", SCRATCH, leaf);
    if (!host_remove_tree(cur) || !host_make_dirs(cur)) {
        exit(98);
    }
    FilesPlaces places = {NULL, cur};
    files_set_places(&places);
    (void)files_unlink("caplog.tmp");
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    events_subscribe(on_event, NULL);
    memset(seen, 0, sizeof seen);
    seen_n = 0;
    memcpy(&mark_world, &g_world, sizeof mark_world);
    memcpy(&mark_party, &g_party, sizeof mark_party);
}

// ------------------------------------------------------------------------------ the files

// The current game's file name's host path in path (PATH_LEN bytes).
static void cur_path(char *path, const char *name) { snprintf(path, PATH_LEN, "%s/%s", cur, name); }

// CAPLOG.TMP written with data's n bytes; true when the entry then exists.
static bool tmp_put(const void *data, size_t n)
{
    FILEOBJ *f = file_open("caplog.tmp", "w");
    bool ok = f != NULL && file_write(f, data, (uint32_t)n) == n;
    file_close(f);
    return ok && files_access("caplog.tmp", 0) == 0;
}

#ifndef SPACE_CAPLOG_EXITS

// The i-th event: kind, text (NULL: none), depth and CAPLOG.TMP's length; stderr if not.
static bool seen_is(size_t i, DomainEventKind kind, const char *text, int16_t depth, long tmp)
{
    if (i >= seen_n || i >= SEEN_MAX) {
        fprintf(stderr, "event %zu missing (%zu seen)\n", i, seen_n);
        return false;
    }
    const Seen *s = &seen[i];
    bool ok = s->kind == kind && s->has_text == (text != NULL) &&
              (text == NULL || strcmp(s->text, text) == 0) && s->depth == depth && s->tmp == tmp;
    if (!ok) {
        fprintf(stderr, "event %zu: kind %d text %s'%s' depth %d tmp %ld; want %d %s'%s' %d %ld\n",
                i, (int)s->kind, s->has_text ? "" : "NULL ", s->text, (int)s->depth, s->tmp,
                (int)kind, text != NULL ? "" : "NULL ", text != NULL ? text : "", (int)depth, tmp);
    }
    return ok;
}

// The texts of the EV_LOG_APPEND events, in order; their count.
static size_t appends(const char **out, size_t cap)
{
    size_t k = 0;
    for (size_t i = 0; i < seen_n && i < SEEN_MAX; i++) {
        if (seen[i].kind == EV_LOG_APPEND && k < cap) {
            out[k++] = seen[i].text;
        }
    }
    return k;
}

// g_world and g_party as begin left them.
static bool globals_kept(void)
{
    return memcmp(&mark_world, &g_world, sizeof mark_world) == 0 &&
           memcmp(&mark_party, &g_party, sizeof mark_party) == 0;
}

// CAPLOG.TMP equal to want's n bytes.
static bool tmp_is(const void *want, size_t n)
{
    FILEOBJ *f = file_open("caplog.tmp", "r");
    if (f == NULL) {
        fprintf(stderr, "CAPLOG.TMP: no entry\n");
        return false;
    }
    static uint8_t got[2048];
    uint32_t len = files_open_length(f);
    uint16_t got_n = len <= sizeof got ? file_read(f, got, len) : 0;
    file_close(f);
    bool ok = len == n && got_n == n && memcmp(got, want, n) == 0;
    if (!ok) {
        fprintf(stderr, "CAPLOG.TMP: %lu bytes, want %zu\n", (unsigned long)len, n);
    }
    return ok;
}

static bool no_tmp(void) { return files_access("caplog.tmp", 0) != 0; }

// The current game's CAPLOG.LOG equal to want's n bytes.
static bool log_is(const void *want, size_t n)
{
    char path[PATH_LEN];
    cur_path(path, "CAPLOG.LOG");
    size_t got_n = 0;
    uint8_t *got = host_load_file(path, &got_n);
    if (got == NULL) {
        fprintf(stderr, "CAPLOG.LOG: missing\n");
        return false;
    }
    bool ok = got_n == n && memcmp(got, want, n) == 0;
    if (!ok) {
        fprintf(stderr, "CAPLOG.LOG: %zu bytes '%.*s', want %zu\n", got_n, (int)got_n, (char *)got,
                n);
    }
    host_free(got);
    return ok;
}

static bool no_log(void)
{
    char path[PATH_LEN];
    cur_path(path, "CAPLOG.LOG");
    return host_path_kind(path, NULL) == HOST_PATH_NONE;
}

static bool log_put(const void *data, size_t n)
{
    char path[PATH_LEN];
    cur_path(path, "CAPLOG.LOG");
    return host_save_file(path, data, n);
}

// ------------------------------------------------------------------------------ DT: the date

// DT-1: the date's rows: the day-0 branch, the search's ends (30/31, 61/62, 335/336, 365), the
// suffix's "1st", "nd" through 3 ("3nd") and "th" from 4, the year's 16-bit wrap and a negative
// year; buf returned, the byte after the NUL untouched, tw unchanged, no event.
UTEST(caplog, DT_1_rows)
{
    static const struct {
        int16_t day, year;
        const char *want;
    } rows[15] = {{0, 0, "1st of JAN, 1992"},      {1, 0, "2nd of JAN, 1992"},
                  {2, 0, "3nd of JAN, 1992"},      {3, 0, "4th of JAN, 1992"},
                  {20, 0, "21th of JAN, 1992"},    {30, 0, "31th of JAN, 1992"},
                  {31, 0, "2nd of FEB, 1992"},     {61, 0, "32th of FEB, 1992"},
                  {62, 0, "2nd of MARCH, 1992"},   {335, 0, "32th of NOV, 1992"},
                  {336, 0, "2nd of DEC, 1992"},    {365, 0, "31th of DEC, 1992"},
                  {100, 5, "10th of APRIL, 1997"}, {91, 30776, "31th of MARCH, -32768"},
                  {0, -1, "1st of JAN, 1991"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("dt1");
        tw.dgroup.day = rows[i].day;
        tw.dgroup.year = rows[i].year;
        World before;
        memcpy(&before, &tw, sizeof before);
        char b[32];
        memset(b, 'Z', sizeof b);
        char *r = caplog_date_text(&tw, b);
        EXPECT_TRUE(r == b);
        EXPECT_STREQ(rows[i].want, b);
        size_t len = strlen(rows[i].want);
        EXPECT_EQ(N('Z'), N(b[len + 1]));
        EXPECT_EQ(0, memcmp(&before, &tw, sizeof before));
        EXPECT_EQ(N(0), N(seen_n));
        EXPECT_TRUE(globals_kept());
    }
    EXPECT_EQ(N(21), N(strlen(rows[13].want))); // the longest text
}

// DT-2: every month: the day after the months before it is "2nd" (the first day of a month shows
// as the day after the last's), and the days through it are its days + 1 ("31th", "32th").
UTEST(caplog, DT_2_months)
{
    static const char *const names[12] = {"JAN",  "FEB", "MARCH", "APRIL", "MAY", "JUNE",
                                          "JULY", "AUG", "SEPT",  "OCT",   "NOV", "DEC"};
    static const int16_t through[13] = {0, 30, 61, 91, 122, 152, 183, 213, 244, 274, 304, 335, 365};
    for (int m = 0; m < 12; m++) {
        begin("dt2");
        char b[32];
        char want[32];
        tw.dgroup.day = (int16_t)(through[m] + 1);
        snprintf(want, sizeof want, "2nd of %s, 1992", names[m]);
        EXPECT_STREQ(want, caplog_date_text(&tw, b));
        tw.dgroup.day = through[m + 1];
        snprintf(want, sizeof want, "%dth of %s, 1992", through[m + 1] - through[m] + 1, names[m]);
        EXPECT_STREQ(want, caplog_date_text(&tw, b));
        EXPECT_TRUE(globals_kept());
    }
    begin("dt2");
    char b[32];
    tw.dgroup.day = 365;
    EXPECT_STREQ("31th of DEC, 1992", caplog_date_text(&tw, b)); // DEC last
}

// ------------------------------------------------------------------------------ EB: the begin

// EB-1: depth 0 on day 30: the date appended (17 bytes), depth 1, g_sprintf_buf the date; APPEND
// the date at depth 0 with the entry written, then BEGIN at depth 1; no LOG.
UTEST(caplog, EB_1_depth_0)
{
    begin("eb1");
    tw.dgroup.day = 30;
    caplog_entry_begin(&tw);
    EXPECT_TRUE(tmp_is("31th of JAN, 1992", 17));
    EXPECT_EQ(N(1), N(tw.game.log_depth));
    EXPECT_STREQ("31th of JAN, 1992", g_sprintf_buf);
    EXPECT_EQ(N(2), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_APPEND, "31th of JAN, 1992", 0, 17));
    EXPECT_TRUE(seen_is(1, EV_LOG_BEGIN, NULL, 1, 17));
    EXPECT_TRUE(no_log());
    EXPECT_TRUE(globals_kept());
}

// EB-2: depth 1: no date, the entry and the buffer kept, depth 2; BEGIN alone.
UTEST(caplog, EB_2_depth_1)
{
    begin("eb2");
    ASSERT_TRUE(tmp_put("X", 1));
    tw.game.log_depth = 1;
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "%s", "SENTINEL");
    caplog_entry_begin(&tw);
    EXPECT_TRUE(tmp_is("X", 1));
    EXPECT_EQ(N(2), N(tw.game.log_depth));
    EXPECT_STREQ("SENTINEL", g_sprintf_buf);
    EXPECT_EQ(N(1), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_BEGIN, NULL, 2, 1));
    EXPECT_TRUE(globals_kept());
}

// EB-3, EB-4: depth -1 becomes 0 and 32767 wraps to -32768, neither writing a date.
UTEST(caplog, EB_3_EB_4_negative_and_wrap)
{
    static const int16_t from[2] = {-1, 32767};
    static const int16_t to[2] = {0, -32768};
    for (int i = 0; i < 2; i++) {
        begin("eb3");
        tw.game.log_depth = from[i];
        caplog_entry_begin(&tw);
        EXPECT_EQ(N(to[i]), N(tw.game.log_depth));
        EXPECT_TRUE(no_tmp());
        EXPECT_EQ(N(1), N(seen_n));
        EXPECT_TRUE(seen_is(0, EV_LOG_BEGIN, NULL, to[i], -1));
        EXPECT_TRUE(no_log());
        EXPECT_TRUE(globals_kept());
    }
}

// ------------------------------------------------------------------------------ AP: the append

// AP-1: without CAPLOG.TMP the append creates the hand-off entry (rule 3: no host file in the
// current game), no LOG; APPEND with the text once the entry holds it.
UTEST(caplog, AP_1_create)
{
    begin("ap1");
    char text[] = "ABC";
    caplog_append(text);
    EXPECT_EQ(N(0), N(files_access("caplog.tmp", 0)));
    EXPECT_TRUE(tmp_is("ABC", 3));
    char path[PATH_LEN];
    cur_path(path, "CAPLOG.TMP");
    EXPECT_EQ(N(HOST_PATH_NONE), N(host_path_kind(path, NULL)));
    EXPECT_TRUE(no_log());
    EXPECT_EQ(N(1), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_APPEND, "ABC", 0, 3));
    EXPECT_TRUE(globals_kept());
}

// AP-2: at the end of an existing entry.
UTEST(caplog, AP_2_at_end)
{
    begin("ap2");
    ASSERT_TRUE(tmp_put("12345", 5));
    char text[] = "ab";
    caplog_append(text);
    EXPECT_TRUE(tmp_is("12345ab", 7));
    EXPECT_EQ(N(1), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_APPEND, "ab", 0, 7));
    EXPECT_TRUE(globals_kept());
}

// AP-3: the empty text creates an entry of 0 bytes.
UTEST(caplog, AP_3_empty)
{
    begin("ap3");
    char text[] = "";
    caplog_append(text);
    EXPECT_EQ(N(0), N(files_access("caplog.tmp", 0)));
    EXPECT_TRUE(tmp_is("", 0));
    EXPECT_EQ(N(1), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_APPEND, "", 0, 0));
}

// AP-4: two appends in order, each its own event.
UTEST(caplog, AP_4_two)
{
    begin("ap4");
    char one[] = "one";
    char two[] = "two";
    caplog_append(one);
    caplog_append(two);
    EXPECT_TRUE(tmp_is("onetwo", 6));
    EXPECT_EQ(N(2), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_APPEND, "one", 0, 3));
    EXPECT_TRUE(seen_is(1, EV_LOG_APPEND, "two", 0, 6));
}

// ------------------------------------------------------------------------------ EE: the end

// EE-1: depth 0: nothing changes but the event.
UTEST(caplog, EE_1_depth_0)
{
    begin("ee1");
    ASSERT_TRUE(tmp_put("T", 1));
    caplog_entry_end(&tw);
    EXPECT_TRUE(tmp_is("T", 1));
    EXPECT_EQ(N(0), N(tw.game.log_depth));
    EXPECT_TRUE(no_log());
    EXPECT_EQ(N(1), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_END, NULL, 0, 1));
    EXPECT_TRUE(globals_kept());
}

// EE-2: depth 2 becomes 1, nothing moved.
UTEST(caplog, EE_2_depth_2)
{
    begin("ee2");
    ASSERT_TRUE(tmp_put("T", 1));
    tw.game.log_depth = 2;
    caplog_entry_end(&tw);
    EXPECT_EQ(N(1), N(tw.game.log_depth));
    EXPECT_TRUE(tmp_is("T", 1));
    EXPECT_TRUE(no_log());
    EXPECT_EQ(N(1), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_END, NULL, 1, 1));
}

// EE-3: depth -1 becomes -2 and -32768 wraps to 32767; the entry kept, no LOG.
UTEST(caplog, EE_3_negative_and_wrap)
{
    static const int16_t from[2] = {-1, -32768};
    static const int16_t to[2] = {-2, 32767};
    for (int i = 0; i < 2; i++) {
        begin("ee3");
        ASSERT_TRUE(tmp_put("T", 1));
        tw.game.log_depth = from[i];
        caplog_entry_end(&tw);
        EXPECT_EQ(N(to[i]), N(tw.game.log_depth));
        EXPECT_TRUE(tmp_is("T", 1));
        EXPECT_TRUE(no_log());
        EXPECT_EQ(N(1), N(seen_n));
        EXPECT_TRUE(seen_is(0, EV_LOG_END, NULL, to[i], 1));
    }
}

// EE-4: depth 1 without a LOG: "\n" appended, CAPLOG.LOG created on disk in the current game
// (rule 2) with the entry, the entry gone, depth 0; APPEND "\n", then END after the move.
UTEST(caplog, EE_4_create_log)
{
    begin("ee4");
    ASSERT_TRUE(tmp_put("T1", 2));
    tw.game.log_depth = 1;
    caplog_entry_end(&tw);
    EXPECT_TRUE(log_is("T1\n", 3));
    EXPECT_TRUE(no_tmp());
    EXPECT_EQ(N(0), N(tw.game.log_depth));
    EXPECT_EQ(N(2), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_APPEND, "\n", 0, 3));
    EXPECT_TRUE(seen_is(1, EV_LOG_END, NULL, 0, -1));
    EXPECT_TRUE(globals_kept());
}

// EE-5: depth 1 with a LOG "OLD\n" and an entry of 450 bytes: appended after it (455 bytes) in
// chunks of 200, 200 and 51 through g_sprintf_buf, whose first 51 bytes are the last chunk's and
// the rest the second chunk's.
UTEST(caplog, EE_5_chunks)
{
    begin("ee5");
    static uint8_t b[451];
    for (int i = 0; i < 450; i++) {
        b[i] = (uint8_t)(1 + i % 251);
    }
    b[450] = '\n';
    ASSERT_TRUE(log_put("OLD\n", 4));
    ASSERT_TRUE(tmp_put(b, 450));
    tw.game.log_depth = 1;
    caplog_entry_end(&tw);
    static uint8_t want[455];
    memcpy(want, "OLD\n", 4);
    memcpy(want + 4, b, 451);
    EXPECT_TRUE(log_is(want, sizeof want));
    EXPECT_TRUE(no_tmp());
    EXPECT_EQ(0, memcmp(g_sprintf_buf, b + 400, 51));
    EXPECT_EQ(0, memcmp(g_sprintf_buf + 51, b + 251, 149));
}

// ------------------------------------------------------------------------------ ES: the summary

// ES's base: depth 1, CAPLOG.TMP "D", no LOG, our encounter_hull, hull and hull_max 100, the
// crew 7 at the encounter and alive, the enemy's hull and hull_max 100.
static void es_base(const char *leaf)
{
    begin(leaf);
    if (!tmp_put("D", 1)) {
        exit(98);
    }
    tw.game.log_depth = 1;
    tw.game.encounter_hull = 100;
    tw.game.ship.hull = 100;
    tw.game.ship.hull_max = 100;
    tp.encounter_crew = 7;
    tp.crew_alive = 7;
    tw.game.enemy.hull = 100;
    tw.game.enemy.hull_max = 100;
}

// The summary on tw and tp: only log_depth changes in tw (to depth), nothing in tp or the globals.
static bool es_run(int16_t depth)
{
    World before_w;
    PARTY before_p;
    memcpy(&before_w, &tw, sizeof before_w);
    memcpy(&before_p, &tp, sizeof before_p);
    caplog_encounter_summary(&tw, &tp);
    before_w.game.log_depth = depth;
    bool ok = memcmp(&before_w, &tw, sizeof before_w) == 0 &&
              memcmp(&before_p, &tp, sizeof before_p) == 0 && globals_kept();
    if (!ok) {
        fprintf(stderr, "the summary changed more than log_depth\n");
    }
    return ok;
}

static const char *const SHIP_NONE = " No damage to the ship.";
static const char *const SHIP_HEAVY = " Ship sustained heavy damage.";
static const char *const SHIP_SOME = " Ship sustained some damage.";
static const char *const SHIP_LIGHT = " Ship sustained light damage.";
static const char *const CREW_NONE = " No crew lost.";
static const char *const CREW_LOST = " 9 crew lost in the battle.";
static const char *const ENEMY_NONE = " No damage to the enemy ship.";
static const char *const ENEMY_HEAVY = " Enemy ship sustained heavy damage.";
static const char *const ENEMY_SOME = " Enemy ship sustained some damage.";
static const char *const ENEMY_LIGHT = " Enemy ship sustained light damage.";

// ES-1: our line: no damage, the thresholds 30/31 and 50/51, the truncation (46 x 100 / 150 =
// 30.7), a hull above the encounter's (-10), the 16-bit product (40000 wraps: -25536 / 400 = -63),
// and hull_max 0 at no damage (no division).
UTEST(caplog, ES_1_ship)
{
    static const struct {
        int16_t encounter, hull, max;
        const char *const *want;
    } rows[11] = {
        {100, 100, 100, &SHIP_NONE},  {100, 99, 100, &SHIP_LIGHT}, {100, 70, 100, &SHIP_LIGHT},
        {100, 69, 100, &SHIP_SOME},   {100, 50, 100, &SHIP_SOME},  {100, 49, 100, &SHIP_HEAVY},
        {150, 104, 150, &SHIP_LIGHT}, {150, 103, 150, &SHIP_SOME}, {100, 110, 100, &SHIP_LIGHT},
        {400, 0, 400, &SHIP_LIGHT},   {0, 0, 0, &SHIP_NONE}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        es_base("es1");
        tw.game.encounter_hull = rows[i].encounter;
        tw.game.ship.hull = rows[i].hull;
        tw.game.ship.hull_max = rows[i].max;
        EXPECT_TRUE(es_run(0));
        const char *a[8];
        size_t n = appends(a, COUNT(a));
        ASSERT_EQ(N(4), N(n));
        EXPECT_STREQ(*rows[i].want, a[0]);
    }
}

// ES-2: the crew: equal " No crew lost."; one fewer, one more and three fewer the line with 9 (F-1:
// not 1 or 3).
UTEST(caplog, ES_2_crew)
{
    static const int16_t alive[4] = {7, 6, 8, 4};
    for (size_t i = 0; i < COUNT(alive); i++) {
        es_base("es2");
        tp.crew_alive = alive[i];
        EXPECT_TRUE(es_run(0));
        const char *a[8];
        size_t n = appends(a, COUNT(a));
        ASSERT_EQ(N(4), N(n));
        EXPECT_STREQ(i == 0 ? CREW_NONE : CREW_LOST, a[1]);
    }
}

// ES-3: the enemy: full; 0 (no line); the thresholds 49/50 and 59/60; truncation (7400 / 150 =
// 49.3); the citadel's 16-bit product (199900 wraps to 3292: 3292 / 2000 = 1, heavy, F-2); a
// negative hull; hull_max 0 at a full hull (no division).
UTEST(caplog, ES_3_enemy)
{
    static const struct {
        int16_t hull, max;
        const char *const *want; // NULL: no line
    } rows[13] = {{100, 100, &ENEMY_NONE},    {0, 100, NULL},
                  {1, 100, &ENEMY_HEAVY},     {49, 100, &ENEMY_HEAVY},
                  {50, 100, &ENEMY_SOME},     {59, 100, &ENEMY_SOME},
                  {60, 100, &ENEMY_LIGHT},    {99, 100, &ENEMY_LIGHT},
                  {74, 150, &ENEMY_HEAVY},    {75, 150, &ENEMY_SOME},
                  {1999, 2000, &ENEMY_HEAVY}, {-5, 100, &ENEMY_HEAVY},
                  {0, 0, &ENEMY_NONE}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        es_base("es3");
        tw.game.enemy.hull = rows[i].hull;
        tw.game.enemy.hull_max = rows[i].max;
        EXPECT_TRUE(es_run(0));
        const char *a[8];
        size_t n = appends(a, COUNT(a));
        ASSERT_EQ(N(rows[i].want != NULL ? 4 : 3), N(n));
        EXPECT_STREQ(rows[i].want != NULL ? *rows[i].want : "\n", a[2]);
    }
}

// ES-4: a whole summary at depth 1: the three lines, the line end, then END; the LOG "D" and the
// entry; the entry gone; depth 0; tw changed in log_depth alone.
UTEST(caplog, ES_4_whole)
{
    es_base("es4");
    tw.game.ship.hull = 80;
    tp.crew_alive = 5;
    tw.game.enemy.hull = 55;
    EXPECT_TRUE(es_run(0));
    EXPECT_EQ(N(5), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_APPEND, SHIP_LIGHT, 1, 30));
    EXPECT_TRUE(seen_is(1, EV_LOG_APPEND, CREW_LOST, 1, 57));
    EXPECT_TRUE(seen_is(2, EV_LOG_APPEND, ENEMY_SOME, 1, 91));
    EXPECT_TRUE(seen_is(3, EV_LOG_APPEND, "\n", 0, 92));
    EXPECT_TRUE(seen_is(4, EV_LOG_END, NULL, 0, -1));
    static const char want[] = "D Ship sustained light damage. 9 crew lost in the battle. Enemy "
                               "ship sustained some damage.\n";
    EXPECT_TRUE(log_is(want, sizeof want - 1));
    EXPECT_EQ(N(92), N(sizeof want - 1));
    EXPECT_TRUE(no_tmp());
    EXPECT_EQ(N(0), N(tw.game.log_depth));
}

// ES-5: ES-4 at depth 2: the lines stay in the entry, no LOG, depth 1.
UTEST(caplog, ES_5_nested)
{
    es_base("es5");
    tw.game.log_depth = 2;
    tw.game.ship.hull = 80;
    tp.crew_alive = 5;
    tw.game.enemy.hull = 55;
    EXPECT_TRUE(es_run(1));
    static const char want[] = "D Ship sustained light damage. 9 crew lost in the battle. Enemy "
                               "ship sustained some damage.";
    EXPECT_TRUE(tmp_is(want, sizeof want - 1));
    EXPECT_TRUE(no_log());
    EXPECT_EQ(N(4), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_APPEND, SHIP_LIGHT, 2, 30));
    EXPECT_TRUE(seen_is(1, EV_LOG_APPEND, CREW_LOST, 2, 57));
    EXPECT_TRUE(seen_is(2, EV_LOG_APPEND, ENEMY_SOME, 2, 91));
    EXPECT_TRUE(seen_is(3, EV_LOG_END, NULL, 1, 91));
}

// ------------------------------------------------------------------------------ EV: the entries

// EV-1: a nested entry on day 0: the events in the calls' order, each after its effect.
UTEST(caplog, EV_1_nested_entry)
{
    begin("ev1");
    char a[] = "A";
    char b[] = "B";
    caplog_entry_begin(&tw);
    caplog_append(a);
    caplog_entry_begin(&tw);
    caplog_append(b);
    caplog_entry_end(&tw);
    caplog_entry_end(&tw);
    EXPECT_EQ(N(8), N(seen_n));
    EXPECT_TRUE(seen_is(0, EV_LOG_APPEND, "1st of JAN, 1992", 0, 16));
    EXPECT_TRUE(seen_is(1, EV_LOG_BEGIN, NULL, 1, 16));
    EXPECT_TRUE(seen_is(2, EV_LOG_APPEND, "A", 1, 17));
    EXPECT_TRUE(seen_is(3, EV_LOG_BEGIN, NULL, 2, 17));
    EXPECT_TRUE(seen_is(4, EV_LOG_APPEND, "B", 2, 18));
    EXPECT_TRUE(seen_is(5, EV_LOG_END, NULL, 1, 18));
    EXPECT_TRUE(seen_is(6, EV_LOG_APPEND, "\n", 0, 19));
    EXPECT_TRUE(seen_is(7, EV_LOG_END, NULL, 0, -1));
    EXPECT_TRUE(log_is("1st of JAN, 1992AB\n", 19));
    EXPECT_TRUE(globals_kept());
}

// One docking entry, as planet_orbit_menu writes it, on day.
static void docked_entry(int16_t day)
{
    char text[] = ": DOCKED AT TORIL.";
    tw.dgroup.day = day;
    caplog_entry_begin(&tw);
    caplog_append(text);
    caplog_entry_end(&tw);
}

// EV-2: the p704_caplog run's entry on day 30, byte for byte (36 bytes; the oracle's file,
// compared again by the coding plan's V3).
UTEST(caplog, EV_2_p704)
{
    begin("p704");
    docked_entry(30);
    EXPECT_TRUE(log_is("31th of JAN, 1992: DOCKED AT TORIL.\n", 36));
    EXPECT_TRUE(no_tmp());
}

// EV-3: a day-0 entry (GSF.md's run, 35 bytes), then EV-2's, appended to the same LOG.
UTEST(caplog, EV_3_two_entries)
{
    begin("ev3");
    docked_entry(0);
    docked_entry(30);
    EXPECT_TRUE(log_is("1st of JAN, 1992: DOCKED AT TORIL.\n"
                       "31th of JAN, 1992: DOCKED AT TORIL.\n",
                       71));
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

// TRC-1: a begin at depth 0, then the summary on ES-4's row: caplog_entry_begin 1,
// caplog_date_text 1, caplog_append 5 (the date, the three lines, the line end),
// caplog_encounter_summary 1, caplog_entry_end 1, ranked in that order (SJ_TRACE_FN first in each).
UTEST(caplog, TRC_1_functions)
{
    begin("trc1");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_remove_tree(dir));
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    caplog_entry_begin(&tw);
    tw.game.encounter_hull = 100;
    tw.game.ship.hull = 80;
    tw.game.ship.hull_max = 100;
    tp.encounter_crew = 7;
    tp.crew_alive = 5;
    tw.game.enemy.hull = 55;
    tw.game.enemy.hull_max = 100;
    caplog_encounter_summary(&tw, &tp);
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[5] = {"caplog_entry_begin", "caplog_date_text", "caplog_append",
                                         "caplog_encounter_summary", "caplog_entry_end"};
    static const long calls_want[5] = {1, 1, 5, 1, 1};
    long prev = 0;
    for (int i = 0; i < 5; i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_EQ(N(calls_want[i]), N(calls));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    host_free(text);
    EXPECT_TRUE(log_is("1st of JAN, 1992 Ship sustained light damage. 9 crew lost in the battle. "
                       "Enemy ship sustained some damage.\n",
                       107));
}

#endif

#else

// ---------------------------------------------------- suite caplog_exit: one process for each case

// Each case ends the process in its call: CTest checks the exit code 1, the marker and the fatal
// on stderr and no "returned" (tests/CMakeLists.txt). 98 means a broken fixture.

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// X-1, X-2: the date with day -1 (the name's read before JAN) and 366 (the search's read past
// DEC): FATAL_PORT before the read (AD-17 (c), F-3).
static void date_case(const char *id, int16_t day)
{
    begin("x1");
    tw.dgroup.day = day;
    char b[32];
    marker(id);
    (void)caplog_date_text(&tw, b);
    returned();
}

UTEST(caplog_exit, X_1_day_minus_1)
{
    (void)utest_result;
    date_case("X-1", -1);
}

UTEST(caplog_exit, X_2_day_366)
{
    (void)utest_result;
    date_case("X-2", 366);
}

// X-3: the end at depth 1 with a folder CAPLOG.LOG in the current game: neither open gives an
// object, the original's error_exit(118h).
UTEST(caplog_exit, X_3_log_folder)
{
    (void)utest_result;
    begin("x3");
    char path[PATH_LEN];
    cur_path(path, "CAPLOG.LOG");
    if (!host_make_dirs(path) || !tmp_put("T", 1)) {
        exit(98);
    }
    tw.game.log_depth = 1;
    marker("X-3");
    caplog_entry_end(&tw);
    returned();
}

// X-4: our hull_max 0 with a hull (5) other than the encounter's (9): FATAL_PORT before the
// division (AD-17 (b), F-4).
UTEST(caplog_exit, X_4_ship_max_0)
{
    (void)utest_result;
    begin("x4");
    tw.game.log_depth = 1;
    tw.game.encounter_hull = 9;
    tw.game.ship.hull = 5;
    tw.game.ship.hull_max = 0;
    marker("X-4");
    caplog_encounter_summary(&tw, &tp);
    returned();
}

// X-5: the enemy's hull_max 0 with a hull of 7: the same.
UTEST(caplog_exit, X_5_enemy_max_0)
{
    (void)utest_result;
    begin("x5");
    tw.game.log_depth = 1;
    tw.game.enemy.hull = 7;
    tw.game.enemy.hull_max = 0;
    marker("X-5");
    caplog_encounter_summary(&tw, &tp);
    returned();
}

#endif

UTEST_STATE();

int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "space.caplog needs SDL_VIDEO_DRIVER=dummy\n");
        return 2;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
