// [DR-1.0.1 #46] app.replay (TA-1.0.1.1 §4.9, clarified 2026-11-04, §8; TA-1.0.1 §4.11; coding plan
// CP_46 §4): the replay mode in process, with fake module entries: the command line, the script's
// rules and messages, the run order, the observer (keys, shots, collects), the switch with its
// sync, the finishes and replay.json's bytes. Each case writes its script under SCRATCH/<case>/,
// makes its data folders, runs app_test_replay_main and compares whole files with literal bytes.
// Every case sets the process state it checks (the slots, the BIOS keyboard state, the screen and
// the DAC), so each passes alone and in file order; each pressed key is released. The same
// executable is CTest's replay program for the process tests: with --replay as its first argument
// main runs the replay with the det entries (CP_46 D-10), whose outputs
// tests/app/check_replay.cmake checks.
//
// [DR-1.0.1 #61] (TA-1.0.1.2 §4.5.3, AD-12, §8; coding plan CP_61 §4) The stores: the fake
// installation and each store's own bytes, the hand-off import and its failure, each collect's
// handoff/. The hand-off store lives for the process, so fresh() unnames the entries the cases make
// (D-10). The hold is the C library's append open, as in content.check (Windows only).
//
// [DR-1.0.1 #75] (TA-1.0.1.3 §4.5, §8, AD-10; coding plan CP_75 §4, D-7) The domain events: a fake
// entry's events_emit reaches events.tsv through app_start's subscriber.
//
// [DR-1.0.1 #84] (TA-1.0.1.3 §4.5, §4.10, §8; coding plan CP_84 REP-6, D-20) gui_message_box, the
// real emitter, closed by the script's ESC: its message_box row in events.tsv.
//
// [DR-1.0.1 #184] (TA-1.0.1.7 §4.8, §8; coding plan CP_184 §4 RP-1 to RP-10) The saves' passes:
// the original's saves taken in as the port's files, collected back as their three files, and the
// take-in's setup errors. The stores' cases use names that are no save's part (S1.DAT, BOARD.CRW,
// TTEMP.CRW), since a lone save file is now a setup error.
//
// [DR-1.0.1 #201] (TA-1.0.1.1 §4.7, §4.9 as amended 2026-11-28; coding plan CP_201 §4) The frames
// and wait lines, presents.tsv's rows, and replay.json's waits and flushes, which every literal
// now holds.
//
// [DR-1.0.1 #377] (TA-1.0.1.12 §4.8, §5 step 5; coding plan CP_377 D-10, RP-1) The det entries'
// OTC with our type 2 plays a built song from port time 0 and waits with no Mel call, so only the
// finish's last sync writes its event and end rows (app.replay_music, tests/app/replay_music.txt).

// main's getenv is the C library's; MSVC's CRT asks for _dupenv_s instead, which is not portable C
// (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "app/app.h"
#include "app/app_test.h"
// [DR-1.0.1 #377]
#include "audio/audio.h"
#include "audio/audio_test.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h" // [DR-1.0.1 #201]
// [DR-1.0.1 #75]
#include "engine/events/events.h"
#include "engine/input/input.h"
#include "engine/files/files.h"
// [DR-1.0.1 #84]
#include "engine/gui/gui.h"
#include "engine/input/input_test.h"
#include "engine/proc/proc.h"
// [DR-1.0.1 #78]
#include "engine/text/text.h"
#include "engine/text/text_test.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/world/world.h"
#include "host/host.h"
#include "persist/persist.h"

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

#define MS 1000000ULL
#define SCREEN_BYTES 64000
#define DAC_BYTES 768
#define USAGE "usage: sjport --replay <script> --install <dir> --data <dir> --out <dir>\n"

// ORACLE BEGIN: tmp/oracle/cp46/check_goldens.py recomputes every value of this block from
// TA-1.0.1.1 §4.4's bios_ticks() = floor(floor(T / 1 ms) * 1193182 / 65536000), its 10-ms
// boundaries, and §4.9's m = ceil(tick * 65536000 / 1193182) (CP_46 §5 V3).
#define AT_TICK1_MS 60             /* the first 10-ms boundary at which bios_ticks() >= 1 */
#define AT_TICK2_MS 110            /* ... >= 2 */
#define AT_TICK3_MS 170            /* ... >= 3 */
#define AT_TICK4_MS 220            /* ... >= 4 */
#define AT_TICK5_MS 280            /* ... >= 5 */
#define AT_TICK15_MS 830           /* ... >= 15 */
#define AT_TICK20_MS 1100          /* ... >= 20 */
#define AT_TICK45_FROM_M40_MS 2480 /* ... >= 45, from M40_MS on */
#define AT_TICK55_FROM_M40_MS 3030 /* ... >= 55, from M40_MS on */
#define AT_TICK60_MS 3300          /* ... >= 60 */
#define AT_TICK65_MS 3580          /* ... >= 65 */
#define M40_MS 2198                /* m(40) */
#define M50_MS 2747                /* m(50) */
#define M70_MS 3845                /* m(70) */
#define MMAX_MS 235902801623ULL    /* m(4,294,967,295) */
#define TICK_MAX 4294967295u
#define SYNC_JSON                                                                                  \
    "{\"end\":\"quit\",\"tick\":55,\"exit_code\":4,\"fatal\":null,\"switches\":[{\"n\":1,"         \
    "\"module\":\"SF3\",\"tick\":20,\"sync\":40},{\"n\":2,\"module\":\"OTC\",\"tick\":55,"         \
    "\"sync\":50}],\"waits\":[],\"flushes\":[],\"shots\":[{\"name\":\"late\",\"tick\":40,\"ok\":"  \
    "true},{\"name\":\"at_sync\","                                                                 \
    "\"tick\":40,\"ok\":true}],\"collects\":[{\"name\":\"after\",\"tick\":55,\"ok\":true}]}\n"
#define MAX_JSON                                                                                   \
    "{\"end\":\"quit\",\"tick\":4294967295,\"exit_code\":0,\"fatal\":null,\"switches\":[{\"n\":1," \
    "\"module\":\"SF3\",\"tick\":0,\"sync\":4294967295}],\"waits\":[],\"flushes\":[],\"shots\":[]" \
    ",\"collects\":[{\"name\":"                                                                    \
    "\"after\",\"tick\":4294967295,\"ok\":true}]}\n"
#define GAP_JSON                                                                                   \
    "{\"end\":\"quit\",\"tick\":70,\"exit_code\":2,\"fatal\":null,\"switches\":[{\"n\":1,"         \
    "\"module\":\"SF3\",\"tick\":20,\"sync\":40},{\"n\":2,\"module\":\"OTC\",\"tick\":45,"         \
    "\"sync\":null},{\"n\":3,\"module\":\"SJ\",\"tick\":50,\"sync\":70}],\"waits\":[],"            \
    "\"flushes\":[],\"shots\":[],"                                                                 \
    "\"collects\":[{\"name\":\"after\",\"tick\":70,\"ok\":true}]}\n"
// ORACLE END

#ifdef SJPORT_TRACE
#define H_FUNCTIONS "run\tmodule\tfunction\tcalls\tfirst\n"
#define H_RAND "run\tkind\tfunction\tvalue\n"
#define H_EVENTS "run\tkind\ttext\n"
#endif

// ------------------------------------------------------------------------------------ helpers

// A case's folder SCRATCH/<name>, its script, data and out paths.
typedef struct Case {
    char dir[400];
    char script[480];
    char data[480];
    char out[480];
} Case;

// The case's folder and data/save, data/current as asked; out is not made.
static bool case_init(Case *c, const char *name, bool save, bool current)
{
    snprintf(c->dir, sizeof c->dir, "%s/%s", SCRATCH, name);
    snprintf(c->script, sizeof c->script, "%s/replay.txt", c->dir);
    snprintf(c->data, sizeof c->data, "%s/data", c->dir);
    snprintf(c->out, sizeof c->out, "%s/out", c->dir);
    char path[600];
    if (!host_make_dirs(c->dir)) {
        return false;
    }
    snprintf(path, sizeof path, "%s/save", c->data);
    if (save && !host_make_dirs(path)) {
        return false;
    }
    snprintf(path, sizeof path, "%s/current", c->data);
    return !current || host_make_dirs(path);
}

static const char *in(char *out, size_t size, const char *dir, const char *rel)
{
    snprintf(out, size, "%s/%s", dir, rel);
    return out;
}

static bool write_text(const char *path, const char *text)
{
    return host_save_file(path, text, strlen(text));
}

// [DR-1.0.1 #61] The case's script written, then the replay with the full command line and the
// given --install.
static int run_install(Case *c, const char *script, char *install, const ModuleEntries *entries)
{
    if (script != NULL && !write_text(c->script, script)) {
        return -1000;
    }
    char *argv[] = {"sjport", "--replay", c->script, "--install", install,
                    "--data", c->data,    "--out",   c->out,      NULL};
    return app_test_replay_main(9, argv, entries);
}

// The replay with C1's --install unused.
static int run(Case *c, const char *script, const ModuleEntries *entries)
{
    return run_install(c, script, "unused", entries);
}

// <path> exists and holds exactly len bytes of expected; otherwise what differs is printed.
static bool file_equals(const char *path, const void *expected, size_t len)
{
    size_t size = 0;
    char *data = host_load_file(path, &size);
    if (data == NULL) {
        fprintf(stderr, "%s: missing\n", path);
        return false;
    }
    bool same = size == len && memcmp(data, expected, len) == 0;
    if (!same) {
        fprintf(stderr, "%s: %zu bytes, expected %zu\n", path, size, len);
        if (size < 4096 && len < 4096) {
            fprintf(stderr, "--- got\n%.*s--- expected\n%.*s---\n", (int)size, data, (int)len,
                    (const char *)expected);
        }
    }
    host_free(data);
    return same;
}

static bool file_is(const char *path, const char *text)
{
    return file_equals(path, text, strlen(text));
}

static bool file_exists(const char *path)
{
    size_t size = 0;
    char *data = host_load_file(path, &size);
    host_free(data);
    return data != NULL;
}

static size_t file_size(const char *path)
{
    size_t size = 0;
    char *data = host_load_file(path, &size);
    host_free(data);
    return data != NULL ? size : (size_t)-1;
}

// Two files exist and hold the same bytes.
static bool files_same(const char *a, const char *b)
{
    size_t size_a = 0;
    size_t size_b = 0;
    char *data_a = host_load_file(a, &size_a);
    char *data_b = host_load_file(b, &size_b);
    bool same =
        data_a != NULL && data_b != NULL && size_a == size_b && memcmp(data_a, data_b, size_a) == 0;
    host_free(data_a);
    host_free(data_b);
    return same;
}

// A folder exists: host_copy_tree copies only from a folder, and creates nothing when the source
// is missing.
static bool folder_exists(const char *path)
{
    char probe[600];
    snprintf(probe, sizeof probe, "%s/folder_probe", SCRATCH);
    return host_copy_tree(path, probe);
}

// <dir>/<rel> holds exactly text.
static bool out_is(const Case *c, const char *rel, const char *text)
{
    char path[600];
    return file_is(in(path, sizeof path, c->out, rel), text);
}

static bool out_exists(const Case *c, const char *rel)
{
    char path[600];
    return file_exists(in(path, sizeof path, c->out, rel));
}

// ---------------------------------------------------------------------- pictures and palettes

// Asymmetric patterns: x, y and x*y terms with per-pattern factors, so no transposition or offset
// maps one onto another.
enum { PATTERNS = 8 };
static uint8_t g_patterns[PATTERNS][SCREEN_BYTES];
static uint8_t g_dacs[PATTERNS][DAC_BYTES];

static void patterns_init(void)
{
    for (uint32_t k = 0; k < PATTERNS; k++) {
        for (uint32_t i = 0; i < SCREEN_BYTES; i++) {
            uint32_t x = i % 320u;
            uint32_t y = i / 320u;
            g_patterns[k][i] =
                (uint8_t)((x * (3u + 2u * k) + y * y * (k + 1u) + (x * y >> 3) + 17u * k) & 0xFFu);
        }
        for (uint32_t i = 0; i < DAC_BYTES; i++) {
            g_dacs[k][i] = (uint8_t)((i * (5u + k) + (i * i >> 4) + 11u * k) & 0x3Fu);
        }
    }
}

static bool patterns_differ(void)
{
    for (int a = 0; a < PATTERNS; a++) {
        for (int b = a + 1; b < PATTERNS; b++) {
            if (memcmp(g_patterns[a], g_patterns[b], SCREEN_BYTES) == 0 ||
                memcmp(g_dacs[a], g_dacs[b], DAC_BYTES) == 0) {
                return false;
            }
        }
    }
    return true;
}

static void show(int pattern, int palette)
{
    host_present(g_patterns[pattern]);
    host_set_dac(0, 256, g_dacs[palette]);
}

// <out>/shots/<name>.idx and .pal are this pattern and palette.
static bool shot_is(const Case *c, const char *name, int pattern, int palette)
{
    char path[600];
    char rel[100];
    snprintf(rel, sizeof rel, "shots/%s.idx", name);
    bool idx = file_equals(in(path, sizeof path, c->out, rel), g_patterns[pattern], SCREEN_BYTES);
    snprintf(rel, sizeof rel, "shots/%s.pal", name);
    bool pal = file_equals(in(path, sizeof path, c->out, rel), g_dacs[palette], DAC_BYTES);
    return idx && pal;
}

// ------------------------------------------------------------------------------ entries' state

static struct {
    int calls;             /* entries entered */
    ModuleRequest request; /* the last entry's module and parameters */
    HostDateTime local;    /* host_local_time at the entry */
    uint64_t ns[4];
    uint32_t bios[4];
    uint16_t ticks[4];
    INPUT_EVENT ev[8];
    int ev_count;
    uint64_t ev_ns; /* host_time_ns at the first record */
    int exit_code;  /* the entry's proc_exit */
    char data[480]; /* the case's data folder */
} t;

// Host events as input_pump takes them (input_test_observe).
typedef struct Seen {
    uint8_t scan;
    bool extended;
    bool down;
    uint64_t ns;
} Seen;
static Seen g_seen[300];
static size_t g_seen_count;
static size_t g_seen_total;

static void see(const HostInput *in_event, void *ctx)
{
    (void)ctx;
    g_seen_total++;
    if (in_event->kind == HOST_KEY && g_seen_count < sizeof g_seen / sizeof g_seen[0]) {
        g_seen[g_seen_count++] =
            (Seen){in_event->scan, in_event->extended, in_event->down, host_time_ns()};
    }
}

// The process state a case sets: no handler in the slots, the entries' record and the observer
// cleared, the BIOS keyboard state as first created with Num Lock (a replay's: TA-1.0.1.1 §4.3).
static void fresh(void)
{
    shutdown_init();
    memset(&t, 0, sizeof t);
    g_seen_count = 0;
    g_seen_total = 0;
    input_test_observe(NULL, NULL);
    input_test_bios_init(0x20);
    // [DR-1.0.1 #61] CP_61 D-10: the entries the cases import or create; -1 for a missing one.
    // [DR-1.0.1 #184] TTEMP.CRW too (CP_184 D-13).
    static const char *const handoff_names[] = {"TEMP.GSF", "TEMP.PTY", "TEMP1.SF", "BOARD.CRW",
                                                "TTEMP.CRW"};
    for (size_t i = 0; i < sizeof handoff_names / sizeof handoff_names[0]; i++) {
        (void)files_unlink(handoff_names[i]);
    }
}

// Waits a 10-ms boundary at a time, one kbd_poll after each, until bios_ticks() >= tick.
static void poll_until(uint32_t tick)
{
    while (bios_ticks() < tick) {
        tick_sleep_next_tick();
        kbd_poll();
    }
}

// Every ring record into t.ev, with the time of the first.
static void take_records(void)
{
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
        if (t.ev_count == 0) {
            t.ev_ns = host_time_ns();
        }
        if (t.ev_count < (int)(sizeof t.ev / sizeof t.ev[0])) {
            t.ev[t.ev_count] = ev;
        }
        t.ev_count++;
    }
}

// Records the entry, then proc_exit(t.exit_code).
static void quit_sj(void)
{
    t.calls++;
    t.request = (ModuleRequest){.module = MODULE_SJ};
    proc_exit(t.exit_code);
}

static const ModuleEntries quit_entries = {quit_sj, NULL, NULL};

// ------------------------------------------------------------------------------ 1. arguments

UTEST(replay, arguments)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "arguments", true, true));
    ASSERT_TRUE(write_text(c.script, "start SJ\n"));
    char *s = c.script;
    char *d = c.data;
    char *o = c.out;
    struct {
        char *argv[12];
        const char *line;
    } rows[] = {
        {{"sjport", "--replay", s, "--install", "i", "--data", d, "--out", o, "--verbose"},
         "replay: unknown argument --verbose\n"},
        {{"sjport", "--replay", s, "extra", "--install", "i", "--data", d, "--out", o},
         "replay: unknown argument extra\n"},
        {{"sjport", "--replay", s, "--install", "i", "--data", d, "--out"},
         "replay: --out needs a value\n"},
        {{"sjport", "--replay", s, "--install", "i", "--out", o, "--data", d, "--out", o},
         "replay: --out given twice\n"},
        {{"sjport", "--install", "i", "--data", d, "--out", o}, "replay: --replay is missing\n"},
        {{"sjport", "--replay", s, "--data", d, "--out", o}, "replay: --install is missing\n"},
        {{"sjport", "--replay", s, "--install", "i", "--out", o}, "replay: --data is missing\n"},
        {{"sjport", "--replay", s, "--install", "i", "--data", d}, "replay: --out is missing\n"},
        {{"sjport", "--replay", "", "--install", "i", "--data", d, "--out", o},
         "replay: --replay is empty\n"},
        {{"sjport", "--replay", s, "--install", "", "--data", d, "--out", o},
         "replay: --install is empty\n"},
        {{"sjport", "--replay", s, "--install", "i", "--data", "", "--out", o},
         "replay: --data is empty\n"},
        // N2 (#45's note): an empty --out would put the trace files at the drive's root.
        {{"sjport", "--replay", s, "--install", "i", "--data", d, "--out", ""},
         "replay: --out is empty\n"},
        // Two problems each: the first problem met is reported, and the missing options in
        // TA-1.0.1.1 §4.9's order.
        {{"sjport", "--data", d}, "replay: --replay is missing\n"},
        {{"sjport", "--replay", "", "--bogus"}, "replay: --replay is empty\n"},
        {{"sjport", "--bogus", "--replay", ""}, "replay: unknown argument --bogus\n"},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        int argc = 0;
        while (rows[i].argv[argc] != NULL) {
            argc++;
        }
        char expected[700];
        snprintf(expected, sizeof expected, "%s" USAGE, rows[i].line);
        char row[16];
        snprintf(row, sizeof row, "row %zu", i);
        ASSERT_GT(strlen(rows[i].line), (size_t)0);
        EXPECT_EQ_MSG(app_test_replay_main(argc, rows[i].argv, &quit_entries), 3, row);
        EXPECT_STREQ_MSG(app_test_replay_error(), expected, row);
        EXPECT_EQ_MSG(t.calls, 0, row);
        EXPECT_FALSE_MSG(folder_exists(c.out), row);
    }
}

// --------------------------------------------------------------------------- 2. script_errors

#define AT_FORM                                                                                    \
    "expected at <tick> key|keydown|keyup <K>, at <tick> shot <name> or at <tick> collect <name>"
#define CLOCK_FORM "expected clock HH:MM:SS MM-DD-YYYY, a real time and date from 1980 to 2099"
#define START_FORM "expected start SJ, start SF3 <mode> or start OTC <our> <enemy> <refusal>"
#define KEY_CODE(k) "key code " k " must be two hex digits from 01 to 53"
#define NAME_RULE(n) "name " n " must be 1 to 64 of A-Z a-z 0-9 _ . - and not . or .."
#define SYNC_FORM "expected sync <n> <tick>, n from 1 and rising"
#define NAME64 "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-"

UTEST(replay, script_errors)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "script_errors", true, true));
    ASSERT_EQ(strlen(NAME64), (size_t)64);
    struct {
        const char *script;
        const char *suffix; /* after "replay: <script>" */
    } rows[] = {
        {"", ": no start line"},
        {"# only a comment\n\n  # and another\n", ": no start line"},
        {"clock 08:00:00 06-01-1993\nstart SJ\n", ":1: start must be the first command"},
        {"start SJ\nstart SJ\n", ":2: start must be the first command"},
        {"start\n", ":1: " START_FORM},
        {"start XX\n", ":1: " START_FORM},
        {"start sj\n", ":1: " START_FORM},
        {"start SJ 1\n", ":1: " START_FORM},
        {"start SF3\n", ":1: " START_FORM},
        {"start SF3 32768\n", ":1: " START_FORM},
        {"start SF3 -32769\n", ":1: " START_FORM},
        {"start SF3 3x\n", ":1: " START_FORM},
        {"start SF3 +3\n", ":1: " START_FORM},
        {"start OTC 1 2\n", ":1: " START_FORM},
        {"start OTC 256 0 0\n", ":1: " START_FORM},
        {"start OTC -1 0 0\n", ":1: " START_FORM},
        {"start OTC 1 2 3 4\n", ":1: " START_FORM},
        {"start SJ\nat 1 shot a\nclock 08:00:00 06-01-1993\n",
         ":3: clock must come right after start"},
        {"start SJ\nclock 08:00:00 06-01-1993\nclock 08:00:00 06-01-1993\n",
         ":3: clock must come right after start"},
        {"start SJ\nclock 24:00:00 06-01-1993\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:60:00 06-01-1993\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:60 06-01-1993\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 1:00:00 06-01-1993\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:00 00-01-1993\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:00 13-01-1993\n", ":2: " CLOCK_FORM},
        // Day 00.
        {"start SJ\nclock 12:00:00 06-00-1993\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:00 04-31-1993\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:00 02-29-1993\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:00 12-31-1979\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:00 01-01-2100\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:00 31-12-1993\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:00 06/01/1993\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:00\n", ":2: " CLOCK_FORM},
        {"start SJ\nclock 12:00:00 06-01-1993 x\n", ":2: " CLOCK_FORM},
        {"start SJ\njump 5\n", ":2: unknown command jump"},
        {"start SJ\nat\n", ":2: " AT_FORM},
        {"start SJ\nat 5\n", ":2: " AT_FORM},
        {"start SJ\nat x key 2C\n", ":2: " AT_FORM},
        {"start SJ\nat -1 key 2C\n", ":2: " AT_FORM},
        {"start SJ\nat +1 key 2C\n", ":2: " AT_FORM},
        {"start SJ\nat 4294967296 key 2C\n", ":2: " AT_FORM},
        {"start SJ\nat 5 press 2C\n", ":2: " AT_FORM},
        {"start SJ\nat 5 key 2C 2D\n", ":2: " AT_FORM},
        {"start SJ\nat 5 shot\n", ":2: " AT_FORM},
        {"start SJ\nat 5 shot a b\n", ":2: " AT_FORM},
        {"start SJ\nat 5 key 00\n", ":2: " KEY_CODE("00")},
        {"start SJ\nat 5 keydown 54\n", ":2: " KEY_CODE("54")},
        {"start SJ\nat 5 keyup FF\n", ":2: " KEY_CODE("FF")},
        {"start SJ\nat 5 key 1\n", ":2: " KEY_CODE("1")},
        {"start SJ\nat 5 key 2C3\n", ":2: " KEY_CODE("2C3")},
        {"start SJ\nat 5 key 0x\n", ":2: " KEY_CODE("0x")},
        {"start SJ\nat 5 key G1\n", ":2: " KEY_CODE("G1")},
        {"start SJ\nat 5 shot " NAME64 "x\n", ":2: " NAME_RULE(NAME64 "x")},
        {"start SJ\nat 5 shot a/b\n", ":2: " NAME_RULE("a/b")},
        {"start SJ\nat 5 collect a:b\n", ":2: " NAME_RULE("a:b")},
        {"start SJ\nat 5 shot .\n", ":2: " NAME_RULE(".")},
        {"start SJ\nat 5 collect ..\n", ":2: " NAME_RULE("..")},
        {"start SJ\nat 5 shot x\xE9"
         "y\n",
         ":2: " NAME_RULE("x\xE9"
                          "y")},
        {"start SJ\nat 5 collect after\n", ":2: collect after is reserved"},
        {"start SJ\nat 5 collect AFTER\n", ":2: collect AFTER is reserved"},
        {"start SJ\nat 5 collect before\n", ":2: collect before is reserved"},
        {"start SJ\nat 5 collect Shots\n", ":2: collect Shots is reserved"},
        {"start SJ\nat 5 collect mid\nat 6 collect mid\n", ":3: collect mid given twice"},
        {"start SJ\nat 5 collect mid\nat 6 collect MID\n", ":3: collect MID given twice"},
        {"start SJ\nat 5 shot a\nat 4 shot b\n", ":3: ticks must not decrease"},
        {"start SJ\nsync 1 5\nat 4 shot b\n", ":3: ticks must not decrease"},
        {"start SJ\nat 5 shot a\nend 4\n", ":3: ticks must not decrease"},
        {"start SJ\nat 5 shot a\nsync 1 4\n", ":3: ticks must not decrease"},
        {"start SJ\nsync 0 5\n", ":2: " SYNC_FORM},
        {"start SJ\nsync 1\n", ":2: " SYNC_FORM},
        {"start SJ\nsync a 5\n", ":2: " SYNC_FORM},
        {"start SJ\nsync 1 5\nsync 1 6\n", ":3: " SYNC_FORM},
        {"start SJ\nsync 2 5\nsync 1 6\n", ":3: " SYNC_FORM},
        {"start SJ\nsync 4294967296 5\n", ":2: " SYNC_FORM},
        {"start SJ\nend\n", ":2: expected end <tick>"},
        {"start SJ\nend x\n", ":2: expected end <tick>"},
        {"start SJ\nend 5 6\n", ":2: expected end <tick>"},
        {"start SJ\nend 5\nat 6 shot a\n", ":3: end must be the last command"},
        {"start SJ\nend 5\nend 6\n", ":3: end must be the last command"},
        // Lines are numbered with the comment and the blank line.
        {"start SJ\n# a comment\n\nat x shot a\n", ":4: " AT_FORM},
        // CRLF: the CR before each LF is dropped, so the field is 54 alone.
        {"start SJ\r\nat 5 key 54\r\n", ":2: " KEY_CODE("54")},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        char row[16];
        snprintf(row, sizeof row, "row %zu", i);
        char expected[700];
        snprintf(expected, sizeof expected, "replay: %s%s\n", c.script, rows[i].suffix);
        EXPECT_EQ_MSG(run(&c, rows[i].script, &quit_entries), 3, row);
        EXPECT_STREQ_MSG(app_test_replay_error(), expected, row);
        EXPECT_EQ_MSG(t.calls, 0, row);
        EXPECT_FALSE_MSG(folder_exists(c.out), row);
    }
    // A script that cannot be read.
    snprintf(c.script, sizeof c.script, "%s/no_such_script.txt", c.dir);
    char expected[700];
    snprintf(expected, sizeof expected, "replay: cannot read the script %s\n", c.script);
    EXPECT_EQ(run(&c, NULL, &quit_entries), 3);
    EXPECT_STREQ(app_test_replay_error(), expected);
    EXPECT_EQ(t.calls, 0);
    EXPECT_FALSE(folder_exists(c.out));
}

// -------------------------------------------------------------------------- 3. accepts_values

static void values_sj(void)
{
    t.calls++;
    t.request = (ModuleRequest){.module = MODULE_SJ};
    host_local_time(&t.local);
    proc_exit(0);
}

static void values_sf3(int16_t start_mode)
{
    t.calls++;
    t.request = (ModuleRequest){.module = MODULE_SF3, .sf3_start_mode = start_mode};
    host_local_time(&t.local);
    proc_exit(0);
}

static void values_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    t.calls++;
    t.request = (ModuleRequest){.module = MODULE_OTC,
                                .otc_our_type = our_type,
                                .otc_enemy_type = enemy_type,
                                .otc_refusal = refusal};
    host_local_time(&t.local);
    proc_exit(0);
}

UTEST(replay, accepts_values)
{
    static const ModuleEntries entries = {values_sj, values_sf3, values_otc};
    struct {
        const char *script;
        ModuleRequest request;
        HostDateTime local;
    } rows[] = {
        {"start SJ\n", {.module = MODULE_SJ}, {1993, 6, 1, 8, 0, 0, 0}},
        {"start SF3 -32768\n",
         {.module = MODULE_SF3, .sf3_start_mode = -32768},
         {1993, 6, 1, 8, 0, 0, 0}},
        {"start SF3 32767\n",
         {.module = MODULE_SF3, .sf3_start_mode = 32767},
         {1993, 6, 1, 8, 0, 0, 0}},
        {"start OTC 0 0 0\n", {.module = MODULE_OTC}, {1993, 6, 1, 8, 0, 0, 0}},
        {"start OTC 255 255 255\n",
         {.module = MODULE_OTC, .otc_our_type = 255, .otc_enemy_type = 255, .otc_refusal = 255},
         {1993, 6, 1, 8, 0, 0, 0}},
        {"start SJ\nclock 23:59:59 02-29-1992\n",
         {.module = MODULE_SJ},
         {1992, 2, 29, 23, 59, 59, 0}},
        {"start SJ\nclock 00:00:00 01-01-1980\n", {.module = MODULE_SJ}, {1980, 1, 1, 0, 0, 0, 0}},
        {"start SJ\nclock 23:59:59 12-31-2099\n",
         {.module = MODULE_SJ},
         {2099, 12, 31, 23, 59, 59, 0}},
        {"start SJ\nclock 00:00:00 02-29-2000\n", {.module = MODULE_SJ}, {2000, 2, 29, 0, 0, 0, 0}},
        // The last line ends in a CR and no LF: the CR before the end is dropped, so the last
        // field is 3.
        {"start OTC 1 2 3\r",
         {.module = MODULE_OTC, .otc_our_type = 1, .otc_enemy_type = 2, .otc_refusal = 3},
         {1993, 6, 1, 8, 0, 0, 0}},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        fresh();
        char row[16];
        snprintf(row, sizeof row, "row %zu", i);
        char name[40];
        snprintf(name, sizeof name, "accepts_values/%zu", i);
        Case c;
        ASSERT_TRUE(case_init(&c, name, true, true));
        // A local time no row expects, so that a row whose entry did not run fails.
        t.local = (HostDateTime){7, 7, 7, 7, 7, 7, 7};
        EXPECT_EQ_MSG(run(&c, rows[i].script, &entries), 0, row);
        EXPECT_EQ_MSG(t.calls, 1, row);
        EXPECT_EQ_MSG((int)t.request.module, (int)rows[i].request.module, row);
        EXPECT_EQ_MSG(t.request.sf3_start_mode, rows[i].request.sf3_start_mode, row);
        EXPECT_EQ_MSG(t.request.otc_our_type, rows[i].request.otc_our_type, row);
        EXPECT_EQ_MSG(t.request.otc_enemy_type, rows[i].request.otc_enemy_type, row);
        EXPECT_EQ_MSG(t.request.otc_refusal, rows[i].request.otc_refusal, row);
        EXPECT_EQ_MSG(t.local.year, rows[i].local.year, row);
        EXPECT_EQ_MSG(t.local.month, rows[i].local.month, row);
        EXPECT_EQ_MSG(t.local.day, rows[i].local.day, row);
        EXPECT_EQ_MSG(t.local.hour, rows[i].local.hour, row);
        EXPECT_EQ_MSG(t.local.minute, rows[i].local.minute, row);
        EXPECT_EQ_MSG(t.local.second, rows[i].local.second, row);
        EXPECT_EQ_MSG(t.local.hundredths, rows[i].local.hundredths, row);
    }
}

// -------------------------------------------------------------------------- 4. accepts_layout

static void layout_sj(void)
{
    t.calls++;
    poll_until(5);
    proc_exit(0);
}

UTEST(replay, accepts_layout)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "accepts_layout", true, true));
    static const ModuleEntries entries = {layout_sj, NULL, NULL};
    // CRLF ends, a comment, blank lines, leading blanks, tabs between fields, lower-case hex, the
    // longest name, a name starting with '.', gaps in sync's n, the padded largest tick and a last
    // line without LF.
    static const char script[] = "# a replay\r\n"
                                 "\r\n"
                                 "  start\tSJ\r\n"
                                 "\t \r\n"
                                 "   at 1 key 01\r\n"
                                 "at\t2\tkey\t53\r\n"
                                 "at 3 key 2c\r\n"
                                 "at 3 shot " NAME64 "\r\n"
                                 "at 3 shot .x\r\n"
                                 "sync 1 5\r\n"
                                 "sync 3 9\r\n"
                                 "at 00000000004294967295 shot x\r\n"
                                 "end 4294967295";
    input_test_observe(see, NULL);
    EXPECT_EQ(run(&c, script, &entries), 0);
    input_test_observe(NULL, NULL);
    EXPECT_EQ(t.calls, 1);
    static const uint8_t scans[] = {0x01, 0x53, 0x2C};
    ASSERT_EQ(g_seen_count, (size_t)6);
    for (size_t i = 0; i < 6; i++) {
        EXPECT_EQ(g_seen[i].scan, scans[i / 2]);
        EXPECT_EQ(g_seen[i].down, i % 2 == 0);
        EXPECT_FALSE(g_seen[i].extended);
    }
    char path[600];
    EXPECT_EQ(file_size(in(path, sizeof path, c.out, "shots/" NAME64 ".idx")),
              (size_t)SCREEN_BYTES);
    EXPECT_EQ(file_size(in(path, sizeof path, c.out, "shots/.x.pal")), (size_t)DAC_BYTES);
    EXPECT_TRUE(out_exists(&c, "shots/" NAME64 ".png"));
    EXPECT_TRUE(out_exists(&c, "shots/.x.png"));
    EXPECT_FALSE(out_exists(&c, "shots/x.png"));
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":5,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[{\"name\":\"" NAME64
               "\",\"tick\":3,\"ok\":true},{\"name\":"
               "\".x\",\"tick\":3,\"ok\":true}],\"collects\":[{\"name\":\"after\","
               "\"tick\":5,\"ok\":true}]}\n"));
}

// ----------------------------------------------------------------------- 5. tick0_before_entry

static void tick0_sj(void)
{
    t.calls++;
    t.ns[0] = host_time_ns();
    kbd_poll();
    take_records();
    show(1, 1);
    // The keyup at tick 1 releases the key.
    poll_until(1);
    proc_exit(0);
}

UTEST(replay, tick0_before_entry)
{
    fresh();
    patterns_init();
    ASSERT_TRUE(patterns_differ());
    Case c;
    ASSERT_TRUE(case_init(&c, "tick0_before_entry", true, true));
    static const ModuleEntries entries = {tick0_sj, NULL, NULL};
    show(0, 0);
    t.ns[0] = 12345;
    EXPECT_EQ(run(&c, "start SJ\nat 0 keydown 2C\nat 0 shot z0\nat 0 collect c0\nat 1 keyup 2C\n",
                  &entries),
              0);
    EXPECT_EQ(t.calls, 1);
    EXPECT_EQ(t.ns[0], (uint64_t)0);
    ASSERT_EQ(t.ev_count, 1);
    EXPECT_EQ(t.ev[0].type, 6);
    EXPECT_EQ(t.ev[0].code, 0x007A);
    EXPECT_EQ(t.ev[0].scan, 0x2C);
    EXPECT_EQ(t.ev[0].shift, 0x0220);
    EXPECT_TRUE(shot_is(&c, "z0", 0, 0));
    char path[600];
    EXPECT_TRUE(folder_exists(in(path, sizeof path, c.out, "collect/c0/save")));
    EXPECT_TRUE(folder_exists(in(path, sizeof path, c.out, "collect/c0/current")));
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":1,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[{\"name\":\"z0\",\"tick\":0,\"ok\":true}],"
               "\"collects\":[{"
               "\"name\":\"c0\",\"tick\":0,\"ok\":true},{\"name\":\"after\",\"tick\":1,"
               "\"ok\":true}]}\n"));
}

// --------------------------------------------------------------------------- 6. observer_order

static void order_sj(void)
{
    t.calls++;
    while (bios_ticks() < 4) {
        tick_sleep_next_tick();
        kbd_poll();
        take_records();
    }
    proc_exit(0);
}

UTEST(replay, observer_order)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "observer_order", true, true));
    static const ModuleEntries entries = {order_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\nat 2 keydown 2A\nat 2 keydown 1E\nat 2 keyup 1E\nat 2 keyup 2A\n",
                  &entries),
              0);
    EXPECT_EQ(t.calls, 1);
    // Script order: 'A' under Shift, the last byte the Shift's break, the flags with Shift up.
    ASSERT_EQ(t.ev_count, 1);
    EXPECT_EQ(t.ev[0].type, 6);
    EXPECT_EQ(t.ev[0].code, 0x0041);
    EXPECT_EQ(t.ev[0].scan, 0xAA);
    EXPECT_EQ(t.ev[0].shift, 0x0220);
    EXPECT_EQ(t.ev_ns, (uint64_t)AT_TICK2_MS * MS);
}

// ------------------------------------------------------------------------------ 7. key_events

static void keys_sj(void)
{
    t.calls++;
    poll_until(5);
    proc_exit(t.exit_code);
}

UTEST(replay, key_events)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "key_events", true, true));
    static const ModuleEntries entries = {keys_sj, NULL, NULL};
    input_test_observe(see, NULL);
    EXPECT_EQ(
        run(&c, "start SJ\nat 1 key 53\nat 2 keydown 01\nat 3 keyup 01\nat 4 key 2C\n", &entries),
        0);
    input_test_observe(NULL, NULL);
    static const Seen expected[] = {
        {0x53, false, true, AT_TICK1_MS * MS}, {0x53, false, false, AT_TICK1_MS * MS},
        {0x01, false, true, AT_TICK2_MS * MS}, {0x01, false, false, AT_TICK3_MS * MS},
        {0x2C, false, true, AT_TICK4_MS * MS}, {0x2C, false, false, AT_TICK4_MS * MS},
    };
    ASSERT_EQ(g_seen_count, sizeof expected / sizeof expected[0]);
    for (size_t i = 0; i < g_seen_count; i++) {
        EXPECT_EQ(g_seen[i].scan, expected[i].scan);
        EXPECT_EQ(g_seen[i].extended, expected[i].extended);
        EXPECT_EQ(g_seen[i].down, expected[i].down);
        EXPECT_EQ(g_seen[i].ns, expected[i].ns);
    }
}

static void full_sj(void)
{
    t.calls++;
    poll_until(1);
    proc_exit(5);
}

UTEST(replay, key_queue_full)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "key_queue_full", true, true));
    static const ModuleEntries entries = {full_sj, NULL, NULL};
    // 129 key lines at tick 1: 258 pushes into the 256 events host's queue holds.
    static char script[16 + 129 * 13];
    size_t at = (size_t)snprintf(script, sizeof script, "start SJ\n");
    for (int i = 0; i < 129; i++) {
        at += (size_t)snprintf(script + at, sizeof script - at, "at 1 key 1E\n");
    }
    ASSERT_LT(at, sizeof script - 1);
    input_test_observe(see, NULL);
    EXPECT_EQ(run(&c, script, &entries), 5);
    input_test_observe(NULL, NULL);
    EXPECT_EQ(g_seen_total, (size_t)256);
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":1,\"exit_code\":5,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"after\","
               "\"tick\":1,\"ok\":true}]}"
               "\n"));
}

// ----------------------------------------------------------------------------------- 8. shots

static void shots_sj(void)
{
    t.calls++;
    show(1, 1);
    poll_until(6);
    host_present(g_patterns[2]);
    poll_until(7);
    host_set_dac(0, 256, g_dacs[3]);
    poll_until(9);
    proc_exit(0);
}

UTEST(replay, shots)
{
    fresh();
    patterns_init();
    ASSERT_TRUE(patterns_differ());
    Case c;
    ASSERT_TRUE(case_init(&c, "shots", true, true));
    static const ModuleEntries entries = {shots_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\nat 4 shot s4\nat 4 shot again\nat 8 shot s8\nat 8 shot again\n",
                  &entries),
              0);
    EXPECT_TRUE(shot_is(&c, "s4", 1, 1));
    EXPECT_TRUE(shot_is(&c, "s8", 2, 3));
    EXPECT_TRUE(shot_is(&c, "again", 2, 3));
    // Each PNG as host_save_shot writes the same screen and DAC.
    char path[600];
    char ref[600];
    show(1, 1);
    ASSERT_TRUE(host_save_shot(in(ref, sizeof ref, c.dir, "ref4.png")));
    EXPECT_TRUE(files_same(in(path, sizeof path, c.out, "shots/s4.png"), ref));
    show(2, 3);
    ASSERT_TRUE(host_save_shot(in(ref, sizeof ref, c.dir, "ref8.png")));
    EXPECT_TRUE(files_same(in(path, sizeof path, c.out, "shots/s8.png"), ref));
    EXPECT_TRUE(files_same(in(path, sizeof path, c.out, "shots/again.png"), ref));
    EXPECT_FALSE(files_same(in(path, sizeof path, c.out, "shots/s4.png"), ref));
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":9,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[{\"name\":\"s4\",\"tick\":4,\"ok\":true},{"
               "\"name\":\"again\","
               "\"tick\":4,\"ok\":true},{\"name\":\"s8\",\"tick\":8,\"ok\":true},{\"name\":"
               "\"again\",\"tick\":8,\"ok\":true}],\"collects\":[{\"name\":\"after\","
               "\"tick\":9,\"ok\":true}]}\n"));
}

// --------------------------------------------------------------------------- 9. shot_failures

static void two_ticks_sj(void)
{
    t.calls++;
    poll_until(2);
    proc_exit(0);
}

UTEST(replay, shot_failures)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "shot_failures", true, true));
    static const ModuleEntries entries = {two_ticks_sj, NULL, NULL};
    char path[600];
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.out, "shots/bad.png")));
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.out, "shots/bad2.pal")));
    // bad3 fails on its .idx alone.
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.out, "shots/bad3.idx")));
    EXPECT_EQ(run(&c, "start SJ\nat 1 shot bad\nat 1 shot bad2\nat 1 shot bad3\nat 1 shot good\n",
                  &entries),
              0);
    // Every file is attempted.
    EXPECT_EQ(file_size(in(path, sizeof path, c.out, "shots/bad.idx")), (size_t)SCREEN_BYTES);
    EXPECT_EQ(file_size(in(path, sizeof path, c.out, "shots/bad.pal")), (size_t)DAC_BYTES);
    EXPECT_TRUE(out_exists(&c, "shots/bad2.png"));
    EXPECT_EQ(file_size(in(path, sizeof path, c.out, "shots/bad2.idx")), (size_t)SCREEN_BYTES);
    EXPECT_TRUE(out_exists(&c, "shots/bad3.png"));
    EXPECT_EQ(file_size(in(path, sizeof path, c.out, "shots/bad3.pal")), (size_t)DAC_BYTES);
    EXPECT_TRUE(out_exists(&c, "shots/good.png"));
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":2,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[{\"name\":\"bad\",\"tick\":1,\"ok\":false},{"
               "\"name\":\"bad2\","
               "\"tick\":1,\"ok\":false},{\"name\":\"bad3\",\"tick\":1,\"ok\":false},{\"name\":"
               "\"good\",\"tick\":1,\"ok\":true}],\"collects\":[{\"name\":\"after\",\"tick\":2,"
               "\"ok\":true}]}\n"));
}

// -------------------------------------------------------------------------------- 10. collects

static void collects_sj(void)
{
    t.calls++;
    poll_until(3);
    char path[600];
    write_text(in(path, sizeof path, t.data, "current/C"), "two");
    poll_until(6);
    proc_exit(0);
}

UTEST(replay, collects)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "collects", true, true));
    static const ModuleEntries entries = {collects_sj, NULL, NULL};
    char path[600];
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.data, "save/sub")));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "save/A"), "one"));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "save/sub/B"), "bee"));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "current/C"), "one"));
    snprintf(t.data, sizeof t.data, "%s", c.data);
    EXPECT_EQ(run(&c, "start SJ\nat 1 collect c1\nat 5 collect c5\n", &entries), 0);
    EXPECT_TRUE(out_is(&c, "collect/c1/save/A", "one"));
    EXPECT_TRUE(out_is(&c, "collect/c1/save/sub/B", "bee"));
    EXPECT_TRUE(out_is(&c, "collect/c1/current/C", "one"));
    EXPECT_TRUE(out_is(&c, "collect/c5/save/sub/B", "bee"));
    EXPECT_TRUE(out_is(&c, "collect/c5/current/C", "two"));
    EXPECT_TRUE(out_is(&c, "collect/after/save/A", "one"));
    EXPECT_TRUE(out_is(&c, "collect/after/current/C", "two"));
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":6,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"c1\",\"tick\":1,"
               "\"ok\":true},{"
               "\"name\":\"c5\",\"tick\":5,\"ok\":true},{\"name\":\"after\",\"tick\":6,"
               "\"ok\":true}]}\n"));
}

// ------------------------------------------------------------------------ 11. collect_failures

UTEST(replay, collect_failures)
{
    static const ModuleEntries entries = {two_ticks_sj, NULL, NULL};
    static const char json[] =
        "{\"end\":\"quit\",\"tick\":2,\"exit_code\":0,\"fatal\":null,\"switches\":[],\"waits\":[],"
        "\"flushes\":[],\"shots\":[],"
        "\"collects\":[{\"name\":\"c1\",\"tick\":1,\"ok\":false},{\"name\":\"after\",\"tick\":2,"
        "\"ok\":false}]}\n";
    char path[600];
    // (a) No current/: the save half is copied, the collect fails.
    fresh();
    Case a;
    ASSERT_TRUE(case_init(&a, "collect_failures/a", true, false));
    ASSERT_TRUE(write_text(in(path, sizeof path, a.data, "save/A"), "one"));
    EXPECT_EQ(run(&a, "start SJ\nat 1 collect c1\n", &entries), 0);
    EXPECT_TRUE(out_is(&a, "collect/c1/save/A", "one"));
    EXPECT_TRUE(out_is(&a, "replay.json", json));
    // (b) No save/: the current half is copied, the collect fails.
    fresh();
    Case b;
    ASSERT_TRUE(case_init(&b, "collect_failures/b", false, true));
    ASSERT_TRUE(write_text(in(path, sizeof path, b.data, "current/C"), "one"));
    EXPECT_EQ(run(&b, "start SJ\nat 1 collect c1\n", &entries), 0);
    EXPECT_TRUE(out_is(&b, "collect/c1/current/C", "one"));
    EXPECT_TRUE(out_is(&b, "replay.json", json));
}

// -------------------------------------------------------------------------- 12. sync_switches

static void sync_sj(void)
{
    SJ_TRACE_FN();
    t.calls++;
    show(4, 4);
    bool shown = false;
    while (bios_ticks() < 20) {
        tick_sleep_next_tick();
        kbd_poll();
        if (!shown && bios_ticks() >= 15) {
            host_present(g_patterns[5]);
            shown = true;
        }
    }
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

static void sync_sf3(int16_t start_mode)
{
    SJ_TRACE_FN();
    (void)start_mode;
    t.calls++;
    t.bios[1] = bios_ticks();
    t.ns[1] = host_time_ns();
    tick_update();
    t.ticks[1] = g_timer_ticks;
    host_present(g_patterns[6]);
    poll_until(55);
    ModuleRequest next = {.module = MODULE_OTC, .otc_our_type = 1, .otc_enemy_type = 2};
    proc_exec(&next);
}

static void sync_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    SJ_TRACE_FN();
    (void)our_type;
    (void)enemy_type;
    (void)refusal;
    t.calls++;
    t.bios[2] = bios_ticks();
    t.ns[2] = host_time_ns();
    tick_update();
    t.ticks[2] = g_timer_ticks;
    proc_exit(4);
}

UTEST(replay, sync_switches)
{
    fresh();
    patterns_init();
    ASSERT_TRUE(patterns_differ());
    Case c;
    ASSERT_TRUE(case_init(&c, "sync_switches", true, true));
    static const ModuleEntries entries = {sync_sj, sync_sf3, sync_otc};
    t.ticks[1] = t.ticks[2] = 0xFFFF;
    EXPECT_EQ(run(&c,
                  "start SJ\nat 25 shot late\nsync 1 40\nat 40 shot at_sync\nsync 2 50\n"
                  "sync 3 999\n",
                  &entries),
              4);
    EXPECT_EQ(t.calls, 3);
    // Switch 1 moved time to m(40); switch 2's sync (50) was behind.
    EXPECT_EQ(t.bios[1], (uint32_t)40);
    EXPECT_EQ(t.ns[1], (uint64_t)M40_MS * MS);
    EXPECT_EQ(t.ticks[1], (uint16_t)0);
    EXPECT_EQ(t.bios[2], (uint32_t)55);
    EXPECT_EQ(t.ns[2], (uint64_t)AT_TICK55_FROM_M40_MS * MS);
    EXPECT_EQ(t.ticks[2], (uint16_t)0);
    EXPECT_TRUE(shot_is(&c, "late", 5, 4));
    EXPECT_TRUE(shot_is(&c, "at_sync", 5, 4));
    EXPECT_TRUE(out_is(&c, "replay.json", SYNC_JSON));
#ifdef SJPORT_TRACE
    EXPECT_TRUE(out_is(&c, "functions.tsv",
                       H_FUNCTIONS "0\tSJ\tsync_sj\t1\t1\n"
                                   "1\tSF3\tsync_sf3\t1\t1\n"
                                   "2\tOTC\tsync_otc\t1\t1\n"));
    EXPECT_TRUE(out_is(&c, "rand.tsv", H_RAND));
    EXPECT_TRUE(out_is(&c, "events.tsv", H_EVENTS));
#endif
}

// ------------------------------------------------------------------------------- 13. sync_max

static void max_sj(void)
{
    t.calls++;
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

static void max_sf3(int16_t start_mode)
{
    (void)start_mode;
    t.calls++;
    t.bios[1] = bios_ticks();
    t.ns[1] = host_time_ns();
    proc_exit(0);
}

UTEST(replay, sync_max)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "sync_max", true, true));
    static const ModuleEntries entries = {max_sj, max_sf3, NULL};
    EXPECT_EQ(run(&c, "start SJ\nsync 1 4294967295\n", &entries), 0);
    EXPECT_EQ(t.calls, 2);
    EXPECT_EQ(t.bios[1], (uint32_t)TICK_MAX);
    EXPECT_EQ(t.ns[1], (uint64_t)MMAX_MS * MS);
    EXPECT_TRUE(out_is(&c, "replay.json", MAX_JSON));
}

// ------------------------------------------------------------------------------ 13b. sync_gap

// Entered twice: first it execs SF3 at tick 20; at switch 3 it records its time and quits 2.
static void gap_sj(void)
{
    t.calls++;
    if (t.calls > 1) {
        t.bios[3] = bios_ticks();
        t.ns[3] = host_time_ns();
        proc_exit(2);
    }
    poll_until(20);
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

// Records its start, polls to tick 45, records the time it leaves at, execs OTC.
static void gap_sf3(int16_t start_mode)
{
    (void)start_mode;
    t.calls++;
    t.bios[1] = bios_ticks();
    t.ns[1] = host_time_ns();
    poll_until(45);
    t.bios[0] = bios_ticks();
    t.ns[0] = host_time_ns();
    ModuleRequest next = {.module = MODULE_OTC, .otc_our_type = 1, .otc_enemy_type = 2};
    proc_exec(&next);
}

static void gap_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    (void)our_type;
    (void)enemy_type;
    (void)refusal;
    t.calls++;
    t.bios[2] = bios_ticks();
    t.ns[2] = host_time_ns();
    poll_until(50);
    ModuleRequest next = {.module = MODULE_SJ};
    proc_exec(&next);
}

UTEST(replay, sync_gap)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "sync_gap", true, true));
    static const ModuleEntries entries = {gap_sj, gap_sf3, gap_otc};
    // Three switches, a sync for the first and the third only: switch n takes sync n, never the
    // next sync line.
    EXPECT_EQ(run(&c, "start SJ\nsync 1 40\nsync 3 70\n", &entries), 2);
    EXPECT_EQ(t.calls, 4);
    // Switch 1 moved time to m(40).
    EXPECT_EQ(t.bios[1], (uint32_t)40);
    EXPECT_EQ(t.ns[1], (uint64_t)M40_MS * MS);
    // Switch 2 has no sync: OTC starts when SF3 left it, at tick 45, not at sync 3's tick.
    EXPECT_EQ(t.bios[0], (uint32_t)45);
    EXPECT_EQ(t.ns[0], (uint64_t)AT_TICK45_FROM_M40_MS * MS);
    EXPECT_EQ(t.bios[2], t.bios[0]);
    EXPECT_EQ(t.ns[2], t.ns[0]);
    // Switch 3 moved time to m(70).
    EXPECT_EQ(t.bios[3], (uint32_t)70);
    EXPECT_EQ(t.ns[3], (uint64_t)M70_MS * MS);
    EXPECT_TRUE(out_is(&c, "replay.json", GAP_JSON));
}

// ----------------------------------------------------------------------------- 14. finish_quit

static void quit7_sj(void)
{
    t.calls++;
    poll_until(5);
    t.ns[0] = host_time_ns();
    proc_exit(7);
}

UTEST(replay, finish_quit)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "finish_quit", true, true));
    static const ModuleEntries entries = {quit7_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\nat 2 shot s2\nat 50 shot never\n", &entries), 7);
    EXPECT_EQ(t.ns[0], (uint64_t)AT_TICK5_MS * MS);
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":5,\"exit_code\":7,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[{\"name\":\"s2\",\"tick\":2,\"ok\":true}],"
               "\"collects\":[{"
               "\"name\":\"after\",\"tick\":5,\"ok\":true}]}\n"));
    EXPECT_TRUE(out_exists(&c, "shots/s2.png"));
    EXPECT_FALSE(out_exists(&c, "shots/never.png"));
    EXPECT_FALSE(out_exists(&c, "shots/never.idx"));
    EXPECT_FALSE(out_exists(&c, "shots/never.pal"));
    char path[600];
    EXPECT_TRUE(folder_exists(in(path, sizeof path, c.out, "collect/after/save")));
    EXPECT_TRUE(folder_exists(in(path, sizeof path, c.out, "collect/after/current")));
#ifdef SJPORT_TRACE
    EXPECT_TRUE(out_is(&c, "functions.tsv", H_FUNCTIONS));
    EXPECT_TRUE(out_is(&c, "rand.tsv", H_RAND));
    EXPECT_TRUE(out_is(&c, "events.tsv", H_EVENTS));
#endif
    // A negative exit code keeps its sign.
    fresh();
    Case n;
    ASSERT_TRUE(case_init(&n, "finish_quit/negative", true, true));
    t.exit_code = -1;
    EXPECT_EQ(run(&n, "start SJ\n", &quit_entries), -1);
    EXPECT_EQ(t.calls, 1);
    EXPECT_TRUE(
        out_is(&n, "replay.json",
               "{\"end\":\"quit\",\"tick\":0,\"exit_code\":-1,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"after\","
               "\"tick\":0,\"ok\":true}]}\n"));
}

// ---------------------------------------------------------------------------- 15. finish_fatal

static void fatal_file_sj(void)
{
    t.calls++;
    proc_fatal(FATAL_FILE, 0, "Q\"B\\S\t\x01\x7F\x80\xFF~ z");
}

static void fatal_code_sj(void)
{
    t.calls++;
    error_exit(-2);
}

UTEST(replay, finish_fatal)
{
    static void (*const sj[2])(void) = {fatal_file_sj, fatal_code_sj};
    const char *json[3] = {
        "{\"end\":\"fatal\",\"tick\":0,\"exit_code\":1,\"fatal\":{\"kind\":\"file\",\"code\":0,"
        "\"what\":\"Q\\\"B\\\\S\\u0009\\u0001\\u007F\\u0080\\u00FF~ z\"},\"switches\":[],"
        "\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"after\",\"tick\":0,"
        "\"ok\":true}]}\n",
        "{\"end\":\"fatal\",\"tick\":0,\"exit_code\":1,\"fatal\":{\"kind\":\"error_code\","
        "\"code\":65534,\"what\":\"\"},\"switches\":[],\"waits\":[],\"flushes\":[],\"shots\":[],"
        "\"collects\":[{\"name\":"
        "\"after\",\"tick\":0,\"ok\":true}]}\n",
        "{\"end\":\"fatal\",\"tick\":0,\"exit_code\":1,\"fatal\":{\"kind\":\"port\",\"code\":0,"
        "\"what\":\"app_dispatch\"},\"switches\":[],\"waits\":[],\"flushes\":[],\"shots\":[],"
        "\"collects\":[{\"name\":"
        "\"after\",\"tick\":0,\"ok\":true}]}\n",
    };
    for (int i = 0; i < 3; i++) {
        fresh();
        char row[16];
        snprintf(row, sizeof row, "row %d", i);
        char name[40];
        snprintf(name, sizeof name, "finish_fatal/%d", i);
        Case c;
        ASSERT_TRUE(case_init(&c, name, true, true));
        // Row 2: an SF3 start with no SF3 entry is app_dispatch's fatal, before any entry.
        ModuleEntries entries = {i < 2 ? sj[i] : quit_sj, NULL, NULL};
        const char *script = i < 2 ? "start SJ\n" : "start SF3 3\n";
        EXPECT_EQ_MSG(run(&c, script, &entries), 1, row);
        EXPECT_EQ_MSG(t.calls, i < 2 ? 1 : 0, row);
        EXPECT_TRUE_MSG(out_is(&c, "replay.json", json[i]), row);
    }
}

// ------------------------------------------------------------------- 16. trace_failure_ignored

UTEST(replay, trace_failure_ignored)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "trace_failure_ignored", true, true));
    char path[600];
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.out, "functions.tsv")));
    t.exit_code = 6;
    EXPECT_EQ(run(&c, "start SJ\n", &quit_entries), 6);
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":0,\"exit_code\":6,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"after\","
               "\"tick\":0,\"ok\":true}]}"
               "\n"));
    EXPECT_STREQ(app_test_replay_error(), "");
}

// ---------------------------------------------------------------------------- 17. json_failure

UTEST(replay, json_failure)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "json_failure", true, true));
    char path[600];
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.out, "replay.json")));
    t.exit_code = 7;
    EXPECT_EQ(run(&c, "start SJ\n", &quit_entries), 7);
    EXPECT_EQ(t.calls, 1);
    char expected[700];
    snprintf(expected, sizeof expected, "replay: cannot write %s/replay.json\n", c.out);
    EXPECT_STREQ(app_test_replay_error(), expected);
}

// ----------------------------------------------------------------------------- 18. out_errors

UTEST(replay, out_errors)
{
    char path[600];
    char expected[700];
    // (a) --out is a file.
    fresh();
    Case a;
    ASSERT_TRUE(case_init(&a, "out_errors/a", true, true));
    ASSERT_TRUE(write_text(a.out, "a file"));
    EXPECT_EQ(run(&a, "start SJ\n", &quit_entries), 3);
    snprintf(expected, sizeof expected, "replay: cannot create the folder %s\n", a.out);
    EXPECT_STREQ(app_test_replay_error(), expected);
    EXPECT_EQ(t.calls, 0);
    // (b) <out>/shots is a file.
    fresh();
    Case b;
    ASSERT_TRUE(case_init(&b, "out_errors/b", true, true));
    ASSERT_TRUE(host_make_dirs(b.out));
    ASSERT_TRUE(write_text(in(path, sizeof path, b.out, "shots"), "a file"));
    EXPECT_EQ(run(&b, "start SJ\n", &quit_entries), 3);
    snprintf(expected, sizeof expected, "replay: cannot create the folder %s/shots\n", b.out);
    EXPECT_STREQ(app_test_replay_error(), expected);
    EXPECT_EQ(t.calls, 0);
    // (c) <out>/collect is a file.
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "out_errors/c", true, true));
    ASSERT_TRUE(host_make_dirs(c.out));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.out, "collect"), "a file"));
    EXPECT_EQ(run(&c, "start SJ\n", &quit_entries), 3);
    snprintf(expected, sizeof expected, "replay: cannot create the folder %s/collect\n", c.out);
    EXPECT_STREQ(app_test_replay_error(), expected);
    EXPECT_EQ(t.calls, 0);
}

// ---------------------------------------------------------------------- 19. inert_after_replay

static void inert_sj(void)
{
    t.calls++;
    t.bios[0] = bios_ticks();
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

static void inert_sf3(int16_t start_mode)
{
    (void)start_mode;
    t.calls++;
    t.bios[1] = bios_ticks();
    proc_exit(0);
}

UTEST(replay, inert_after_replay)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "inert_after_replay", true, true));
    static const ModuleEntries replay_entries = {keys_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\nat 50 shot later\nsync 1 900\n", &replay_entries), 0);
    char path[600];
    in(path, sizeof path, c.out, "replay.json");
    ASSERT_TRUE(file_exists(path));
    ASSERT_TRUE(write_text(path, "marker"));
    // The replay's observer is still host's: time passes tick 50, then a plain dispatch switches.
    host_sleep_until_ns((uint64_t)AT_TICK60_MS * MS);
    ASSERT_EQ(bios_ticks(), (uint32_t)60);
    ASSERT_TRUE(app_start(true));
    static const ModuleEntries entries = {inert_sj, inert_sf3, NULL};
    static const ModuleRequest first = {.module = MODULE_SJ};
    t.calls = 0;
    EXPECT_EQ(app_dispatch(&first, &entries), 0);
    app_stop();
    EXPECT_EQ(t.calls, 2);
    EXPECT_EQ(t.bios[0], (uint32_t)60);
    EXPECT_EQ(t.bios[1], t.bios[0]);
    EXPECT_FALSE(out_exists(&c, "shots/later.png"));
    EXPECT_FALSE(out_exists(&c, "shots/later.idx"));
    EXPECT_TRUE(file_is(path, "marker"));
}

// ------------------------------------------------------------ 20. the stores [DR-1.0.1 #61]

// [DR-1.0.1 #61] What a folder holds: the count, and whether every entry is a file.
typedef struct FolderCount {
    int entries;
    int files;
} FolderCount;

static bool count_entry(const char *name, HostPathKind kind, void *ctx)
{
    (void)name;
    FolderCount *count = ctx;
    count->entries++;
    count->files += kind == HOST_PATH_FILE ? 1 : 0;
    return true;
}

// [DR-1.0.1 #61] <path> is a folder holding exactly entries files.
static bool folder_holds(const char *path, int entries)
{
    if (host_path_kind(path, NULL) != HOST_PATH_FOLDER) {
        fprintf(stderr, "%s: no folder\n", path);
        return false;
    }
    FolderCount count = {0, 0};
    if (!host_list_folder(path, count_entry, &count)) {
        fprintf(stderr, "%s: cannot be listed\n", path);
        return false;
    }
    if (count.entries != entries || count.files != entries) {
        fprintf(stderr, "%s: %d entries, %d files, expected %d\n", path, count.entries, count.files,
                entries);
        return false;
    }
    return true;
}

// [DR-1.0.1 #61] The entry that opens a required manifest name and never returns from it.
static void open_items_sj(void)
{
    t.calls++;
    (void)file_open("ITEMS.ITM", "r");
    t.calls += 100; // never reached: the open is proc_fatal
    proc_exit(0);
}

// [DR-1.0.1 #61] AD-12: an --install that cannot be listed leaves an installation without files:
// not a setup error, and the first manifest open is FATAL_FILE.
UTEST(replay, install_unlisted)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "install_unlisted", true, true));
    static const ModuleEntries entries = {open_items_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\n", &entries), 1);
    EXPECT_EQ(t.calls, 1);
    EXPECT_STREQ(app_test_replay_error(), "");
    EXPECT_TRUE(out_is(&c, "replay.json",
                       "{\"end\":\"fatal\",\"tick\":0,\"exit_code\":1,\"fatal\":{\"kind\":\"file\","
                       "\"code\":0,\"what\":\"ITEMS.ITM\"},\"switches\":[],\"waits\":[],"
                       "\"flushes\":[],\"shots\":[],"
                       "\"collects\":[{\"name\":\"after\",\"tick\":0,\"ok\":true}]}\n"));
}

// [DR-1.0.1 #61] The names stores_sj reads, each from its own store, and the bytes each source
// holds.
static const struct {
    const char *name;
    const char *rel; /* under the case's folder */
    const char *bytes;
} g_store_reads[] = {
    {"ITEMS.ITM", "game/ITEMS.ITM", "installation items"},
    {"DEFAULT.PTY", "data/current/DEFAULT.PTY", "current default party"},
    {"ART\\STR6.INV", "data/current/STR6.INV", "current shop stock"},
    {"C:\\SPELLJAM\\S1.DAT", "data/save/S1.DAT", "save folder s1"}, // [DR-1.0.1 #184]
    {"DEFAULT.NAM", "data/save/DEFAULT.NAM", "save folder names"},
    {"TTEMP.CRW", "data/handoff/TTEMP.CRW", "imported ttemp crw"}, // [DR-1.0.1 #184]
    {"TEMP1.SF", "data/handoff/temp1.sf", "imported lower-case sf"},
};
enum { STORE_READS = sizeof g_store_reads / sizeof g_store_reads[0] };
static char g_store_read[STORE_READS][48];

// [DR-1.0.1 #61] One whole read into out, terminated; "<no file>" when the open fails.
static void read_name(const char *name, char *out, size_t size)
{
    FILEOBJ *f = file_open(name, "r");
    if (f == NULL) {
        snprintf(out, size, "<no file>");
        return;
    }
    uint16_t got = file_read(f, out, (uint32_t)(size - 1));
    out[got] = '\0';
    file_close(f);
}

// [DR-1.0.1 #61]
static void write_name(const char *name, const char *text)
{
    FILEOBJ *f = file_open(name, "w");
    if (f != NULL) {
        (void)file_write(f, text, (uint32_t)strlen(text));
        file_close(f);
    }
}

// [DR-1.0.1 #61]
static void stores_sj(void)
{
    t.calls++;
    for (int i = 0; i < STORE_READS; i++) {
        read_name(g_store_reads[i].name, g_store_read[i], sizeof g_store_read[i]);
    }
    poll_until(1);
    write_name("DEFAULT.CRW", "written crew");
    write_name("C:\\SPELLJAM\\S2.DAT", "written save"); // [DR-1.0.1 #184]
    write_name("BOARD.CRW", "written party");
    proc_exit(0);
}

// [DR-1.0.1 #61]
UTEST(replay, stores)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "stores", true, true));
    char path[600];
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.dir, "game")));
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.data, "handoff")));
    ASSERT_GT((int)STORE_READS, 0);
    for (int i = 0; i < STORE_READS; i++) {
        ASSERT_TRUE(
            write_text(in(path, sizeof path, c.dir, g_store_reads[i].rel), g_store_reads[i].bytes));
    }
    char game[600];
    in(game, sizeof game, c.dir, "game");
    static const ModuleEntries entries = {stores_sj, NULL, NULL};
    EXPECT_EQ(run_install(&c, "start SJ\n", game, &entries), 0);
    EXPECT_STREQ(app_test_replay_error(), "");
    EXPECT_EQ(t.calls, 1);
    for (int i = 0; i < STORE_READS; i++) {
        EXPECT_STREQ_MSG(g_store_read[i], g_store_reads[i].bytes, g_store_reads[i].name);
    }
    EXPECT_TRUE(out_is(&c, "collect/after/current/DEFAULT.CRW", "written crew"));
    EXPECT_TRUE(out_is(&c, "collect/after/save/S2.DAT", "written save"));
    EXPECT_TRUE(out_is(&c, "collect/after/handoff/BOARD.CRW", "written party"));
    EXPECT_TRUE(out_is(&c, "collect/after/handoff/TTEMP.CRW", "imported ttemp crw"));
    EXPECT_TRUE(out_is(&c, "collect/after/handoff/TEMP1.SF", "imported lower-case sf"));
    EXPECT_TRUE(folder_holds(in(path, sizeof path, c.out, "collect/after/handoff"), 3));
    // The fake installation is as it was; the replay is no first start (no FL-1).
    EXPECT_TRUE(file_is(in(path, sizeof path, c.dir, "game/ITEMS.ITM"), "installation items"));
    EXPECT_TRUE(folder_holds(in(path, sizeof path, c.dir, "game"), 1));
    EXPECT_FALSE(file_exists(in(path, sizeof path, c.data, "installation.txt")));
    EXPECT_EQ((int)host_path_kind(in(path, sizeof path, c.data, "save.new"), NULL),
              (int)HOST_PATH_NONE);
    EXPECT_EQ((int)host_path_kind(in(path, sizeof path, c.data, "current.new"), NULL),
              (int)HOST_PATH_NONE);
}

// [DR-1.0.1 #61]
UTEST(replay, handoff_import_failure)
{
#ifndef _WIN32
    UTEST_SKIP("held files need Windows' sharing rules");
#endif
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "handoff_import_failure", true, true));
    char path[600];
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.data, "handoff")));
    // [DR-1.0.1 #184] BOARD.CRW and TTEMP.CRW: a lone TEMP.GSF is the take-in's setup error.
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "handoff/BOARD.CRW"), "held"));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "handoff/TTEMP.CRW"), "readable"));
    in(path, sizeof path, c.data, "handoff/BOARD.CRW");
    // Nothing returns while the file is held: the results are asserted after the close.
    FILE *held = fopen(path, "ab");
    ASSERT_TRUE(held != NULL);
    size_t size = 0;
    char *blocked = host_load_file(path, &size);
    bool hold_works = blocked == NULL;
    host_free(blocked);
    int code = run(&c, "start SJ\n", &quit_entries);
    fclose(held);
    ASSERT_TRUE(hold_works);
    EXPECT_EQ(code, 3);
    char expected[700];
    snprintf(expected, sizeof expected, "replay: cannot read %s/handoff\n", c.data);
    EXPECT_STREQ(app_test_replay_error(), expected);
    EXPECT_EQ(t.calls, 0);
    EXPECT_FALSE(out_exists(&c, "replay.json"));
    // All or nothing: a replay without a handoff folder finds the store empty, TTEMP.CRW included.
    Case b;
    ASSERT_TRUE(case_init(&b, "handoff_import_failure/b", true, true));
    EXPECT_EQ(run(&b, "start SJ\n", &quit_entries), 0);
    EXPECT_EQ(t.calls, 1);
    EXPECT_TRUE(folder_holds(in(path, sizeof path, b.out, "collect/after/handoff"), 0));
}

// [DR-1.0.1 #61] A file at <data>/handoff is not the folder: skipped, and no error.
UTEST(replay, handoff_not_folder)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "handoff_not_folder", true, true));
    char path[600];
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "handoff"), "a file"));
    EXPECT_EQ(run(&c, "start SJ\n", &quit_entries), 0);
    EXPECT_EQ(t.calls, 1);
    EXPECT_STREQ(app_test_replay_error(), "");
    EXPECT_TRUE(folder_holds(in(path, sizeof path, c.out, "collect/after/handoff"), 0));
}

// [DR-1.0.1 #61]
static void board_sj(void)
{
    t.calls++;
    poll_until(1);
    write_name("BOARD.CRW", "boarded");
    poll_until(3);
    t.exit_code = files_unlink("TTEMP.CRW"); // [DR-1.0.1 #184]
    poll_until(4);
    proc_exit(0);
}

// [DR-1.0.1 #61]
UTEST(replay, collect_handoff)
{
    char path[600];
    // An empty store: the folder appears all the same, and the collect is ok.
    fresh();
    Case a;
    ASSERT_TRUE(case_init(&a, "collect_handoff/a", true, true));
    static const ModuleEntries two_ticks = {two_ticks_sj, NULL, NULL};
    EXPECT_EQ(run(&a, "start SJ\nat 1 collect c1\n", &two_ticks), 0);
    EXPECT_TRUE(folder_holds(in(path, sizeof path, a.out, "collect/c1/handoff"), 0));
    EXPECT_TRUE(folder_holds(in(path, sizeof path, a.out, "collect/after/handoff"), 0));
    EXPECT_TRUE(
        out_is(&a, "replay.json",
               "{\"end\":\"quit\",\"tick\":2,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"c1\",\"tick\":1,"
               "\"ok\":true},{"
               "\"name\":\"after\",\"tick\":2,\"ok\":true}]}\n"));
    // An import, a created entry and an unnamed one: each collect holds the store of its moment.
    fresh();
    Case b;
    ASSERT_TRUE(case_init(&b, "collect_handoff/b", true, true));
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, b.data, "handoff")));
    ASSERT_TRUE(write_text(in(path, sizeof path, b.data, "handoff/TTEMP.CRW"), "imported"));
    static const ModuleEntries board = {board_sj, NULL, NULL};
    t.exit_code = -5;
    EXPECT_EQ(run(&b, "start SJ\nat 2 collect c1\n", &board), 0);
    EXPECT_EQ(t.exit_code, 0); // files_unlink's result: the entry was there
    EXPECT_TRUE(folder_holds(in(path, sizeof path, b.out, "collect/c1/handoff"), 2));
    EXPECT_TRUE(out_is(&b, "collect/c1/handoff/TTEMP.CRW", "imported"));
    EXPECT_TRUE(out_is(&b, "collect/c1/handoff/BOARD.CRW", "boarded"));
    EXPECT_TRUE(folder_holds(in(path, sizeof path, b.out, "collect/after/handoff"), 1));
    EXPECT_TRUE(out_is(&b, "collect/after/handoff/BOARD.CRW", "boarded"));
    EXPECT_FALSE(out_exists(&b, "collect/after/handoff/TTEMP.CRW"));
}

// [DR-1.0.1 #61]
UTEST(replay, collect_handoff_failure)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "collect_handoff_failure", true, true));
    char path[600];
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "save/A"), "one"));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "current/C"), "two"));
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.out, "collect/c1")));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.out, "collect/c1/handoff"), "a file"));
    static const ModuleEntries entries = {two_ticks_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\nat 1 collect c1\n", &entries), 0);
    // The other two parts are still copied; only this collect fails.
    EXPECT_TRUE(out_is(&c, "collect/c1/save/A", "one"));
    EXPECT_TRUE(out_is(&c, "collect/c1/current/C", "two"));
    EXPECT_TRUE(out_is(&c, "collect/c1/handoff", "a file"));
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":2,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"c1\",\"tick\":1,"
               "\"ok\":false},{"
               "\"name\":\"after\",\"tick\":2,\"ok\":true}]}\n"));
}

// ------------------------------------------------- 20b. the saves' passes [DR-1.0.1 #184]

// [DR-1.0.1 #184] TA-1.0.1.7 §4.8 (coding plan CP_184 §4 RP-1 to RP-9, D-9 to D-11): the take-in of
// the original's saves before the first entry and the collects' giving out of the port's files.

// A synthetic save's .SFI: counts 0/0/0, the party's 160 items, the six .ROLs and a log length of
// 0.
enum { SV_SFI = 6 + 160 * ITEM_SIZE + 6 * ROL_SIZE + 4 };

typedef struct SvSave {
    uint8_t *b[3];
    size_t n[3];
} SvSave;

static const char *const sv_exts[3] = {".GSF", ".PTY", ".SFI"};

// The save of seed: byte j of part k is (31 seed + 7 k + 13 j) mod 256, the .PTY's sailor_count 0,
// the .SFI's first six bytes (the counts) and last four (the log length) 0.
static void sv_make(SvSave *s, int seed, size_t gsf_n, size_t sfi_n)
{
    const size_t n[3] = {gsf_n, PARTY_SIZE, sfi_n};
    for (int k = 0; k < 3; k++) {
        s->n[k] = n[k];
        s->b[k] = malloc(n[k]);
        for (size_t j = 0; s->b[k] != NULL && j < n[k]; j++) {
            s->b[k][j] = (uint8_t)(31u * (unsigned)seed + 7u * (unsigned)k + 13u * j);
        }
    }
    if (s->b[1] != NULL) {
        s->b[1][0x10] = 0;
        s->b[1][0x11] = 0;
    }
    if (s->b[2] != NULL && sfi_n >= 10) {
        memset(s->b[2], 0, 6);
        memset(s->b[2] + sfi_n - 4, 0, 4);
    }
}

static void sv_free(SvSave *s)
{
    for (int k = 0; k < 3; k++) {
        free(s->b[k]);
        s->b[k] = NULL;
    }
}

static bool sv_ok(const SvSave *s) { return s->b[0] != NULL && s->b[1] != NULL && s->b[2] != NULL; }

// dir/rel[k] written with part k, for each k whose rel is not NULL.
static bool sv_put(const char *dir, const char *const rel[3], const SvSave *s)
{
    char path[700];
    for (int k = 0; k < 3; k++) {
        if (rel[k] != NULL &&
            !host_save_file(in(path, sizeof path, dir, rel[k]), s->b[k], s->n[k])) {
            return false;
        }
    }
    return true;
}

// dir/<name>.GSF, .PTY and .SFI hold s's three parts byte for byte.
static bool sv_out_is(const char *dir, const char *name, const SvSave *s)
{
    bool ok = true;
    for (int k = 0; k < 3; k++) {
        char rel[64];
        char path[700];
        snprintf(rel, sizeof rel, "%s%s", name, sv_exts[k]);
        ok = file_equals(in(path, sizeof path, dir, rel), s->b[k], s->n[k]) && ok;
    }
    return ok;
}

// What the entries see: the saves they read and their results.
static SvSave g_sv[5];
static bool g_sv_read[3];

// The save the namespace reads at dos, read whole: a file whose sections are s's parts and whose
// owners are all OWNER_NONE, [DR-1.0.1 #173] its ECHP's 24 entries 0 (a scratch table prefilled
// nonzero; CP_173 §4).
static bool sv_echp_zero(const int16_t *crew)
{
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        if (crew[i] != (i < WORLD_GSF_ENEMY_CREW_HP ? (int16_t)0x5A5A : 0)) {
            return false;
        }
    }
    return true;
}

static bool sv_read_is(const char *dos, const SvSave *s)
{
    FILEOBJ *f = file_open(dos, "r");
    uint32_t n = files_open_length(f);
    uint8_t *b = f != NULL ? malloc(n > 0 ? n : 1u) : NULL;
    uint32_t done = 0;
    while (b != NULL && done < n) {
        uint32_t want = n - done < 0xFFFFu ? n - done : 0xFFFFu;
        uint16_t got = file_read(f, b + done, want);
        if (got == 0) {
            break;
        }
        done += got;
    }
    file_close(f);
    PersistSections sec;
    memset(&sec, 0, sizeof sec);
    WorldOwners owners;
    memset(&owners, 0xFF, sizeof owners);
    WorldOwners none;
    memset(&none, 0, sizeof none);
    int16_t crew[WORLD_ENEMY_CREW_HP_SLOTS]; // [DR-1.0.1 #173]
    memset(crew, 0x5A, sizeof crew);
    bool ok = b != NULL && done == n && persist_file_sections(b, n, &sec, &owners, crew) &&
              memcmp(&owners, &none, sizeof none) == 0 && sv_echp_zero(crew);
    const uint8_t *spans[3] = {sec.gsf, sec.pty, sec.sfi};
    const uint32_t sizes[3] = {sec.gsf_size, sec.pty_size, sec.sfi_size};
    for (int k = 0; ok && k < 3; k++) {
        ok = sizes[k] == s->n[k] && memcmp(spans[k], s->b[k], s->n[k]) == 0;
    }
    free(b);
    return ok;
}

// RP-1's entry: the three saves read through the namespace.
static void sv_reads_sj(void)
{
    t.calls++;
    g_sv_read[0] = sv_read_is("C:\\SPELLJAM\\S1.GSF", &g_sv[0]);
    g_sv_read[1] = sv_read_is("C:\\SPELLJAM\\GAMES\\S2.GSF", &g_sv[1]);
    g_sv_read[2] = sv_read_is("TEMP.GSF", &g_sv[3]);
    proc_exit(0);
}

static bool data_has(const Case *c, const char *rel)
{
    char path[700];
    return host_path_kind(in(path, sizeof path, c->data, rel), NULL) == HOST_PATH_FILE;
}

// RP-1: saves at the root, in a folder (any letter case) and in handoff taken in, read by the
// entry, and collected back as their three files byte for byte; every other file kept.
UTEST(replay, RP_1_take_in_and_collect)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "rp1", true, true));
    char path[700];
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.data, "save/GAMES")));
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.data, "handoff")));
    for (int i = 0; i < 4; i++) {
        sv_make(&g_sv[i], i + 1, WORLD_GSF_SIZE, SV_SFI);
        ASSERT_TRUE(sv_ok(&g_sv[i]));
    }
    static const char *const s1[3] = {"save/S1.GSF", "save/S1.PTY", "save/S1.SFI"};
    static const char *const s2[3] = {"save/GAMES/s2.gsf", "save/GAMES/S2.Pty",
                                      "save/GAMES/s2.SFI"};
    static const char *const a[3] = {"save/A.GSF", "save/A.PTY", "save/A.SFI"};
    static const char *const temp[3] = {"handoff/TEMP.GSF", "handoff/TEMP.PTY", "handoff/TEMP.SFI"};
    ASSERT_TRUE(sv_put(c.data, s1, &g_sv[0]) && sv_put(c.data, s2, &g_sv[1]) &&
                sv_put(c.data, a, &g_sv[2]) && sv_put(c.data, temp, &g_sv[3]));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "save/DEFAULT.NAM"), "record"));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "save/X.DAT"), "x"));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "handoff/BOARD.CRW"), "board"));
    memset(g_sv_read, 0, sizeof g_sv_read);
    static const ModuleEntries entries = {sv_reads_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\n", &entries), 0);
    EXPECT_STREQ(app_test_replay_error(), "");
    EXPECT_EQ(t.calls, 1);
    EXPECT_TRUE(g_sv_read[0]);
    EXPECT_TRUE(g_sv_read[1]);
    EXPECT_TRUE(g_sv_read[2]);
    // The data folder: each save's one file, the other files, no source left.
    EXPECT_TRUE(data_has(&c, "save/S1_save.sav"));
    EXPECT_TRUE(data_has(&c, "save/GAMES/S2_save.sav"));
    EXPECT_TRUE(data_has(&c, "save/A_save.sav"));
    EXPECT_TRUE(data_has(&c, "handoff/TEMP_save.sav"));
    EXPECT_TRUE(file_is(in(path, sizeof path, c.data, "save/DEFAULT.NAM"), "record"));
    EXPECT_TRUE(file_is(in(path, sizeof path, c.data, "save/X.DAT"), "x"));
    EXPECT_TRUE(file_is(in(path, sizeof path, c.data, "handoff/BOARD.CRW"), "board"));
    for (int k = 0; k < 3; k++) {
        EXPECT_FALSE(data_has(&c, s1[k]));
        EXPECT_FALSE(data_has(&c, s2[k]));
        EXPECT_FALSE(data_has(&c, a[k]));
        EXPECT_FALSE(data_has(&c, temp[k]));
    }
    // The collect: the three files of each, upper case, and no port file.
    char dir[700];
    EXPECT_TRUE(sv_out_is(in(dir, sizeof dir, c.out, "collect/after/save"), "S1", &g_sv[0]));
    EXPECT_TRUE(sv_out_is(in(dir, sizeof dir, c.out, "collect/after/save/GAMES"), "S2", &g_sv[1]));
    EXPECT_TRUE(sv_out_is(in(dir, sizeof dir, c.out, "collect/after/save"), "A", &g_sv[2]));
    EXPECT_TRUE(sv_out_is(in(dir, sizeof dir, c.out, "collect/after/handoff"), "TEMP", &g_sv[3]));
    EXPECT_TRUE(out_is(&c, "collect/after/save/DEFAULT.NAM", "record"));
    EXPECT_TRUE(out_is(&c, "collect/after/save/X.DAT", "x"));
    EXPECT_TRUE(out_is(&c, "collect/after/handoff/BOARD.CRW", "board"));
    EXPECT_FALSE(out_exists(&c, "collect/after/save/S1_save.sav"));
    EXPECT_FALSE(out_exists(&c, "collect/after/save/GAMES/S2_save.sav"));
    EXPECT_FALSE(out_exists(&c, "collect/after/handoff/TEMP_SAVE.SAV"));
    EXPECT_TRUE(folder_holds(in(path, sizeof path, c.out, "collect/after/handoff"), 4));
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":0,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"after\","
               "\"tick\":0,\"ok\":true}]}\n"));
    for (int i = 0; i < 4; i++) {
        sv_free(&g_sv[i]);
    }
}

// RP-2: two saves in one folder and one in each of two sub-folders, all taken in and collected;
// the last listed of each folder's included.
UTEST(replay, RP_2_walk)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "rp2", true, true));
    char path[700];
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.data, "save/D1")));
    ASSERT_TRUE(host_make_dirs(in(path, sizeof path, c.data, "save/D2")));
    static const char *const names[4] = {"B", "C", "D1/D", "D2/E"};
    for (int i = 0; i < 4; i++) {
        sv_make(&g_sv[i], 10 + i, WORLD_GSF_SIZE, SV_SFI);
        ASSERT_TRUE(sv_ok(&g_sv[i]));
        char rel[3][32];
        const char *rels[3];
        for (int k = 0; k < 3; k++) {
            snprintf(rel[k], sizeof rel[k], "save/%s%s", names[i], sv_exts[k]);
            rels[k] = rel[k];
        }
        ASSERT_TRUE(sv_put(c.data, rels, &g_sv[i]));
    }
    EXPECT_EQ(run(&c, "start SJ\n", &quit_entries), 0);
    EXPECT_STREQ(app_test_replay_error(), "");
    EXPECT_TRUE(data_has(&c, "save/B_save.sav") && data_has(&c, "save/C_save.sav"));
    EXPECT_TRUE(data_has(&c, "save/D1/D_save.sav") && data_has(&c, "save/D2/E_save.sav"));
    char dir[700];
    in(dir, sizeof dir, c.out, "collect/after/save");
    EXPECT_TRUE(sv_out_is(dir, "B", &g_sv[0]));
    EXPECT_TRUE(sv_out_is(dir, "C", &g_sv[1]));
    EXPECT_TRUE(sv_out_is(dir, "D1/D", &g_sv[2]));
    EXPECT_TRUE(sv_out_is(dir, "D2/E", &g_sv[3]));
    EXPECT_FALSE(out_exists(&c, "collect/after/save/D2/E_save.sav"));
    EXPECT_FALSE(out_exists(&c, "collect/after/save/C_save.sav"));
    for (int i = 0; i < 4; i++) {
        sv_free(&g_sv[i]);
    }
}

// RP-3's entry: a port file written as C:\SPELLJAM\NEW.GSF, owners set, [DR-1.0.1 #173] the enemy
// crew table's entries 120-143 distinct and nonzero (ECHP is not given out).
static void sv_write_sj(void)
{
    int16_t crew[WORLD_ENEMY_CREW_HP_SLOTS];
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        crew[i] = (int16_t)(0x1300 + i);
    }
    t.calls++;
    PersistSections in_s = {g_sv[4].b[0],           g_sv[4].b[1],           g_sv[4].b[2],
                            (uint32_t)g_sv[4].n[0], (uint32_t)g_sv[4].n[1], (uint32_t)g_sv[4].n[2]};
    WorldOwners owners;
    memset(&owners, 0, sizeof owners);
    owners.port[3] = 0x0505;
    uint32_t n = 0;
    uint8_t *file = persist_file_build(&in_s, &owners, crew, &n);
    FILEOBJ *f = file != NULL ? file_open("C:\\SPELLJAM\\NEW.GSF", "w") : NULL;
    for (uint32_t done = 0; f != NULL && done < n;) {
        uint32_t want = n - done < 0xFFFFu ? n - done : 0xFFFFu;
        if (file_write(f, file + done, want) != want) {
            break;
        }
        done += want;
    }
    file_close(f);
    free(file);
    proc_exit(0);
}

// RP-3: a port file the run wrote is collected as the original's three files.
UTEST(replay, RP_3_written_save)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "rp3", true, true));
    sv_make(&g_sv[4], 20, WORLD_GSF_SIZE, SV_SFI);
    ASSERT_TRUE(sv_ok(&g_sv[4]));
    static const ModuleEntries entries = {sv_write_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\n", &entries), 0);
    EXPECT_TRUE(data_has(&c, "save/NEW_save.sav"));
    char dir[700];
    EXPECT_TRUE(sv_out_is(in(dir, sizeof dir, c.out, "collect/after/save"), "NEW", &g_sv[4]));
    EXPECT_FALSE(out_exists(&c, "collect/after/save/NEW_save.sav"));
    sv_free(&g_sv[4]);
}

// A setup error of the take-in: exit 3, its line, no entry run, no replay.json.
static bool sv_refused(const char *leaf, const char *const rels[3], size_t gsf_n, size_t sfi_n,
                       const char *what, const char *where)
{
    fresh();
    Case c;
    if (!case_init(&c, leaf, true, true)) {
        return false;
    }
    char path[700];
    host_make_dirs(in(path, sizeof path, c.data, "handoff"));
    SvSave s;
    sv_make(&s, 30, gsf_n, sfi_n);
    bool ok = sv_ok(&s) && sv_put(c.data, rels, &s);
    sv_free(&s);
    if (!ok) {
        return false;
    }
    int code = run(&c, "start SJ\n", &quit_entries);
    char expected[800];
    snprintf(expected, sizeof expected, "replay: %s %s/%s\n", what, c.data, where);
    ok = code == 3 && strcmp(app_test_replay_error(), expected) == 0 && t.calls == 0 &&
         !out_exists(&c, "replay.json");
    if (!ok) {
        fprintf(stderr, "%s: exit %d, \"%s\"; expected 3, \"%s\"\n", leaf, code,
                app_test_replay_error(), expected);
    }
    return ok;
}

// RP-4: a save that lacks one of its three files.
UTEST(replay, RP_4_incomplete)
{
    static const char *const gsf[3] = {"save/S1.GSF", NULL, NULL};
    static const char *const pty[3] = {NULL, "save/S1.PTY", NULL};
    static const char *const two[3] = {"save/S1.GSF", "save/S1.PTY", NULL};
    EXPECT_TRUE(sv_refused("rp4a", gsf, WORLD_GSF_SIZE, SV_SFI, "incomplete save", "save/S1"));
    EXPECT_TRUE(sv_refused("rp4b", pty, WORLD_GSF_SIZE, SV_SFI, "incomplete save", "save/S1"));
    EXPECT_TRUE(sv_refused("rp4c", two, WORLD_GSF_SIZE, SV_SFI, "incomplete save", "save/S1"));
}

// RP-5: a save the build refuses: the .SFI one byte short, the .GSF of 13,328 bytes.
UTEST(replay, RP_5_unreadable)
{
    static const char *const all[3] = {"save/S1.GSF", "save/S1.PTY", "save/S1.SFI"};
    EXPECT_TRUE(sv_refused("rp5a", all, WORLD_GSF_SIZE, SV_SFI - 1, "unreadable save", "save/S1"));
    EXPECT_TRUE(sv_refused("rp5b", all, WORLD_GSF_SIZE - 1, SV_SFI, "unreadable save", "save/S1"));
}

// RP-6: a lone TEMP.GSF in handoff.
UTEST(replay, RP_6_handoff_incomplete)
{
    static const char *const lone[3] = {"handoff/TEMP.GSF", NULL, NULL};
    EXPECT_TRUE(sv_refused("rp6", lone, WORLD_GSF_SIZE, SV_SFI, "incomplete save", "handoff/TEMP"));
}

// RP-7's entry: junk written as JUNK.GSF before the collect.
static void sv_junk_sj(void)
{
    t.calls++;
    write_name("JUNK.GSF", "junk");
    poll_until(2);
    proc_exit(0);
}

// RP-7: a port file that cannot be read stays under its own name, and the collect is not ok.
UTEST(replay, RP_7_unreadable_collect)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "rp7", true, true));
    static const ModuleEntries entries = {sv_junk_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\nat 1 collect c1\n", &entries), 0);
    EXPECT_TRUE(out_is(&c, "collect/c1/save/JUNK_save.sav", "junk"));
    EXPECT_FALSE(out_exists(&c, "collect/c1/save/JUNK.GSF"));
    EXPECT_TRUE(out_is(&c, "collect/after/save/JUNK_save.sav", "junk"));
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":2,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"c1\",\"tick\":1,"
               "\"ok\":false},{"
               "\"name\":\"after\",\"tick\":2,\"ok\":false}]}\n"));
}

// RP-8: a .GSF without a name and a _save.sav without one are no saves to either pass.
UTEST(replay, RP_8_no_name)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "rp8", true, true));
    char path[700];
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "save/.GSF"), "no base"));
    ASSERT_TRUE(write_text(in(path, sizeof path, c.data, "save/_save.sav"), "no name"));
    EXPECT_EQ(run(&c, "start SJ\n", &quit_entries), 0);
    EXPECT_STREQ(app_test_replay_error(), "");
    EXPECT_TRUE(file_is(in(path, sizeof path, c.data, "save/.GSF"), "no base"));
    EXPECT_TRUE(file_is(in(path, sizeof path, c.data, "save/_save.sav"), "no name"));
    EXPECT_TRUE(out_is(&c, "collect/after/save/.GSF", "no base"));
    EXPECT_TRUE(out_is(&c, "collect/after/save/_save.sav", "no name"));
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":0,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"after\","
               "\"tick\":0,\"ok\":true}]}\n"));
}

// RP-9: no <data>/save: nothing to take in, and the run goes on.
UTEST(replay, RP_9_no_save_folder)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "rp9", false, true));
    EXPECT_EQ(run(&c, "start SJ\n", &quit_entries), 0);
    EXPECT_STREQ(app_test_replay_error(), "");
    EXPECT_EQ(t.calls, 1);
}

// ------------------------------------------------------- 21. domain events [DR-1.0.1 #75]

#ifdef SJPORT_TRACE

// [DR-1.0.1 #75]
#define QUIT_JSON                                                                                  \
    "{\"end\":\"quit\",\"tick\":0,\"exit_code\":0,\"fatal\":null,\"switches\":[],\"waits\":[],"    \
    "\"flushes\":[],\"shots\":[],"                                                                 \
    "\"collects\":[{\"name\":\"after\",\"tick\":0,\"ok\":true}]}\n"

// [DR-1.0.1 #75] F-ENT: one event from a fake entry.
static void emit_event(DomainEventKind kind, const char *text)
{
    DomainEvent ev = {kind, text};
    events_emit(&ev);
}

// [DR-1.0.1 #75]
static void kinds_sj(void)
{
    t.calls++;
    emit_event(EV_TEXT_LINE, "a line");
    emit_event(EV_MESSAGE_BOX, "a box");
    emit_event(EV_LOG_BEGIN, "a begin");
    emit_event(EV_LOG_APPEND, "an append");
    emit_event(EV_LOG_END, "an end");
    proc_exit(0);
}

// [DR-1.0.1 #75] The DoD bullet: each kind reaches events.tsv under its name.
UTEST(replay, REP_1_each_kind)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "REP_1_each_kind", true, true));
    static const ModuleEntries entries = {kinds_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\n", &entries), 0);
    EXPECT_EQ(t.calls, 1);
    EXPECT_TRUE(out_is(&c, "events.tsv",
                       H_EVENTS "0\ttext_line\ta line\n"
                                "0\tmessage_box\ta box\n"
                                "0\tlog_begin\ta begin\n"
                                "0\tlog_append\tan append\n"
                                "0\tlog_end\tan end\n"));
    EXPECT_TRUE(out_is(&c, "replay.json", QUIT_JSON));
}

// [DR-1.0.1 #78] CP_78 REP-5: the window's lines on AD-13's fonts; no draw target, every write
// guarded.
static void window_sj(void)
{
    t.calls++;
    static char a_line[] = "a line";
    static char b_line[] = "b line";
    if (font_load("normal.fnt") == NULL) {
        proc_exit(3);
    }
    textwin_print(a_line, 15);
    textwin_print(NULL, 6);
    textwin_print(b_line, 15);
    proc_exit(0);
}

// [DR-1.0.1 #78] CP_78 REP-5: text_line rows from the real emitter; the clear adds none.
UTEST(replay, REP_5_text_window_lines)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "REP_5_text_window_lines", true, true));
    char game[600];
    ASSERT_TRUE(text_test_write_fonts(in(game, sizeof game, c.dir, "game")));
    static const ModuleEntries entries = {window_sj, NULL, NULL};
    EXPECT_EQ(run_install(&c, "start SJ\n", game, &entries), 0);
    EXPECT_STREQ(app_test_replay_error(), "");
    EXPECT_EQ(t.calls, 1);
    EXPECT_TRUE(out_is(&c, "events.tsv",
                       H_EVENTS "0\ttext_line\ta line\n"
                                "0\ttext_line\tb line\n"));
    EXPECT_TRUE(out_is(&c, "replay.json", QUIT_JSON));
}

// [DR-1.0.1 #84] CP_84 REP-6: the box on AD-13's fonts, no draw target (every write guarded,
// AD-12 (a)), closed by the script's ESC at tick 1. The font is also the labels' (font 1, as
// lib_init's g_font_normal).
static void box_sj(void)
{
    t.calls++;
    g_font_normal = font_load("normal.fnt");
    if (g_font_normal == NULL) {
        proc_exit(3);
    }
    gui_message_box("a box", 15, 0, 0);
    proc_exit(0);
}

// [DR-1.0.1 #84] CP_84 REP-6: the message_box row from the real emitter; the ESC read in the box's
// first pass after tick 1 (57 ms), the close's present at 71 ms, still tick 1.
UTEST(replay, REP_6_message_box)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "REP_6_message_box", true, true));
    char game[600];
    ASSERT_TRUE(text_test_write_fonts(in(game, sizeof game, c.dir, "game")));
    static const ModuleEntries entries = {box_sj, NULL, NULL};
    EXPECT_EQ(run_install(&c, "start SJ\nat 1 key 01\n", game, &entries), 0);
    EXPECT_STREQ(app_test_replay_error(), "");
    EXPECT_EQ(t.calls, 1);
    EXPECT_TRUE(out_is(&c, "events.tsv", H_EVENTS "0\tmessage_box\ta box\n"));
    EXPECT_TRUE(out_is(&c, "replay.json",
                       "{\"end\":\"quit\",\"tick\":1,\"exit_code\":0,\"fatal\":null,"
                       "\"switches\":[],\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{"
                       "\"name\":\"after\","
                       "\"tick\":1,\"ok\":true}]}\n"));
}

// [DR-1.0.1 #75]
static void runs_sj(void)
{
    t.calls++;
    emit_event(EV_TEXT_LINE, "sj");
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

// [DR-1.0.1 #75]
static void runs_sf3(int16_t start_mode)
{
    (void)start_mode;
    t.calls++;
    emit_event(EV_TEXT_LINE, "sf3");
    ModuleRequest next = {.module = MODULE_OTC, .otc_our_type = 1, .otc_enemy_type = 2};
    proc_exec(&next);
}

// [DR-1.0.1 #75]
static void runs_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    (void)our_type;
    (void)enemy_type;
    (void)refusal;
    t.calls++;
    emit_event(EV_TEXT_LINE, "otc");
    proc_exit(0);
}

// [DR-1.0.1 #75]
UTEST(replay, REP_2_run_numbers_across_switches)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "REP_2_run_numbers", true, true));
    static const ModuleEntries entries = {runs_sj, runs_sf3, runs_otc};
    EXPECT_EQ(run(&c, "start SJ\n", &entries), 0);
    EXPECT_EQ(t.calls, 3);
    EXPECT_TRUE(out_is(&c, "events.tsv",
                       H_EVENTS "0\ttext_line\tsj\n"
                                "1\ttext_line\tsf3\n"
                                "2\ttext_line\totc\n"));
}

// [DR-1.0.1 #75]
static void one_event_sj(void)
{
    t.calls++;
    emit_event(EV_TEXT_LINE, "only");
    proc_exit(0);
}

// [DR-1.0.1 #75] Each replay runs app_start in this process: the second adds no subscriber.
UTEST(replay, REP_3_app_start_repeat)
{
    static const ModuleEntries entries = {one_event_sj, NULL, NULL};
    static const char tsv[] = H_EVENTS "0\ttext_line\tonly\n";
    fresh();
    Case a;
    ASSERT_TRUE(case_init(&a, "REP_3_app_start_repeat/a", true, true));
    EXPECT_EQ(run(&a, "start SJ\n", &entries), 0);
    EXPECT_EQ(t.calls, 1);
    EXPECT_TRUE(out_is(&a, "events.tsv", tsv));
    fresh();
    Case b;
    ASSERT_TRUE(case_init(&b, "REP_3_app_start_repeat/b", true, true));
    EXPECT_EQ(run(&b, "start SJ\n", &entries), 0);
    EXPECT_EQ(t.calls, 1);
    EXPECT_TRUE(out_is(&b, "events.tsv", tsv));
    char path_a[600];
    char path_b[600];
    EXPECT_TRUE(files_same(in(path_a, sizeof path_a, a.out, "events.tsv"),
                           in(path_b, sizeof path_b, b.out, "events.tsv")));
}

// [DR-1.0.1 #75]
static void event_fatal_sj(void)
{
    t.calls++;
    emit_event(EV_MESSAGE_BOX, "before the fatal");
    proc_fatal(FATAL_PORT, 0, "x");
}

// [DR-1.0.1 #75]
UTEST(replay, REP_4_emit_then_fatal)
{
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "REP_4_emit_then_fatal", true, true));
    static const ModuleEntries entries = {event_fatal_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\n", &entries), 1);
    EXPECT_EQ(t.calls, 1);
    EXPECT_TRUE(out_is(&c, "events.tsv", H_EVENTS "0\tmessage_box\tbefore the fatal\n"));
    EXPECT_TRUE(out_is(
        &c, "replay.json",
        "{\"end\":\"fatal\",\"tick\":0,\"exit_code\":1,\"fatal\":{\"kind\":\"port\",\"code\":0,"
        "\"what\":\"x\"},\"switches\":[],\"waits\":[],\"flushes\":[],\"shots\":[],\"collects\":[{"
        "\"name\":\"after\","
        "\"tick\":0,\"ok\":true}]}\n"));
}

#endif

// ------------------------------------- 22. [DR-1.0.1 #201] frames, wait, presents and flushes

// TA-1.0.1.1 §4.7, §4.9 as amended 2026-11-28 (#199, #201; coding plan CP_201 D-5 to D-10, §4 rows
// PS-1 to PS-10, FR-1 to FR-4, PR-1, WT-1 to WT-6, FL-1 to FL-4). The goldens: a present waits for
// n retrace boundaries, floor(k * 10^9 / 70) ns (§4.4); m(tick) = ceil(tick * 65536000 / 1193182)
// ms (§4.9): m(6) = 330, m(30) = 1648.
#define RETRACE1_NS 14285714ULL
#define RETRACE2_NS 28571428ULL
#define RETRACE3_NS 42857142ULL
#define RETRACE6_NS 85714285ULL
#define M6_MS 330
#define M30_MS 1648
#define FRAMES_FORM "expected frames <n>, n from 1 to 255"
#define FRAMES_PLACE "frames must come once, right after start and its clock"
#define WAIT_FORM "expected wait <n> <function> <tick>, n rising"
#define WAIT_FUNCTION(f) "function " f " must be 1 to 64 of A-Z a-z 0-9 _"
#define FN64 "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789__"

#ifdef SJPORT_TRACE
UTEST(replay, frames_wait_errors)
{
    // PS-1, PS-3, PS-4, PS-6 to PS-10: each problem with its line.
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "frames_wait_errors", true, true));
    ASSERT_EQ(strlen(FN64), (size_t)64);
    struct {
        const char *script;
        const char *suffix; /* after "replay: <script>" */
    } rows[] = {
        {"start SJ\nframes 0\n", ":2: " FRAMES_FORM},
        {"start SJ\nframes 256\n", ":2: " FRAMES_FORM},
        {"start SJ\nframes x\n", ":2: " FRAMES_FORM},
        {"start SJ\nframes -1\n", ":2: " FRAMES_FORM},
        {"start SJ\nframes\n", ":2: " FRAMES_FORM},
        {"start SJ\nframes 1 2\n", ":2: " FRAMES_FORM},
        {"start SJ\nat 1 shot a\nframes 2\n", ":3: " FRAMES_PLACE},
        {"start SJ\nframes 2\nframes 2\n", ":3: " FRAMES_PLACE},
        {"start SJ\nclock 08:00:00 06-01-1993\nframes 2\nframes 2\n", ":4: " FRAMES_PLACE},
        {"start SJ\nframes 2\nclock 08:00:00 06-01-1993\n",
         ":3: clock must come right after start"},
        {"frames 2\nstart SJ\n", ":1: start must be the first command"},
        {"start SJ\nwait 0 f\n", ":2: " WAIT_FORM},
        {"start SJ\nwait 0 f 5 6\n", ":2: " WAIT_FORM},
        {"start SJ\nwait x f 5\n", ":2: " WAIT_FORM},
        {"start SJ\nwait 4294967296 f 5\n", ":2: " WAIT_FORM},
        {"start SJ\nwait 0 f 4294967296\n", ":2: " WAIT_FORM},
        {"start SJ\nwait 0 " FN64 "x 5\n", ":2: " WAIT_FUNCTION(FN64 "x")},
        {"start SJ\nwait 0 a.b 5\n", ":2: " WAIT_FUNCTION("a.b")},
        {"start SJ\nwait 0 a-b 5\n", ":2: " WAIT_FUNCTION("a-b")},
        {"start SJ\nwait 1 f 5\nwait 1 g 6\n", ":3: " WAIT_FORM},
        {"start SJ\nwait 2 f 5\nwait 1 g 6\n", ":3: " WAIT_FORM},
        {"start SJ\nat 5 shot a\nwait 0 f 4\n", ":3: ticks must not decrease"},
        {"start SJ\nwait 0 f 5\nat 4 shot a\n", ":3: ticks must not decrease"},
        {"start SJ\nwait 0 f 5\nsync 1 4\n", ":3: ticks must not decrease"},
        {"start SJ\nwait 0 f 5\nend 4\n", ":3: ticks must not decrease"},
        {"start SJ\nend 5\nwait 0 f 6\n", ":3: end must be the last command"},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        char row[16];
        snprintf(row, sizeof row, "row %zu", i);
        char expected[700];
        snprintf(expected, sizeof expected, "replay: %s%s\n", c.script, rows[i].suffix);
        EXPECT_EQ_MSG(run(&c, rows[i].script, &quit_entries), 3, row);
        EXPECT_STREQ_MSG(app_test_replay_error(), expected, row);
        EXPECT_EQ_MSG(t.calls, 0, row);
        EXPECT_FALSE_MSG(folder_exists(c.out), row);
    }
}

UTEST(replay, frames_wait_accepted)
{
    // PS-2, PS-5, PS-7, PS-8, PS-9: accepted lines; the entry runs and quits.
    static const char *const scripts[] = {
        "start SJ\nframes 1\n",
        "start SJ\nframes 255\n",
        "start SJ\nframes 007\n",
        "start SJ\nclock 08:00:00 06-01-1993\nframes 2\nat 1 shot a\n",
        "start SJ\nwait 0 f 5\n",
        "start SJ\nwait 4294967295 f 4294967295\n",
        "start SJ\nwait 0 " FN64 " 5\n",
        "start SJ\nwait 1 f 5\nwait 2 g 6\n",
        "start SJ\nat 5 shot a\nwait 0 f 5\n",
    };
    for (size_t i = 0; i < sizeof scripts / sizeof scripts[0]; i++) {
        fresh();
        char row[16];
        snprintf(row, sizeof row, "row %zu", i);
        char name[48];
        snprintf(name, sizeof name, "frames_wait_accepted/%zu", i);
        Case c;
        ASSERT_TRUE(case_init(&c, name, true, true));
        EXPECT_EQ_MSG(run(&c, scripts[i], &quit_entries), 0, row);
        EXPECT_STREQ_MSG(app_test_replay_error(), "", row);
        EXPECT_EQ_MSG(t.calls, 1, row);
    }
}
#endif

// A 320 x 200 buffer at (0, 0) created and presented (create marked the whole area); t.ns[k] the
// time after the present.
static void fr_present(int k)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    (void)drawbuf_create(320, 200, 0, 50, 0, 0, &pos, &margin);
    drawbuf_present();
    t.ns[k] = host_time_ns();
}

static uint32_t fr_poll_to; // the entry then polls to this tick (0: none)

static void fr_sj(void)
{
    t.calls++;
    fr_present(0);
    poll_until(fr_poll_to);
    proc_exit(0);
}

UTEST(replay, frames_present)
{
    // FR-1, FR-2, FR-4: one present waits for the script's n retraces; a replay without frames
    // after one with it is back at one.
    static const ModuleEntries entries = {fr_sj, NULL, NULL};
    static const struct {
        const char *script;
        uint64_t ns;
    } rows[] = {
        {"start SJ\n", RETRACE1_NS},           {"start SJ\nframes 1\n", RETRACE1_NS},
        {"start SJ\nframes 2\n", RETRACE2_NS}, {"start SJ\nframes 3\n", RETRACE3_NS},
        {"start SJ\n", RETRACE1_NS},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        fresh();
        fr_poll_to = 0;
        char row[16];
        snprintf(row, sizeof row, "row %zu", i);
        char name[40];
        snprintf(name, sizeof name, "frames_present/%zu", i);
        Case c;
        ASSERT_TRUE(case_init(&c, name, true, true));
        EXPECT_EQ_MSG(run(&c, rows[i].script, &entries), 0, row);
        EXPECT_EQ_MSG(t.calls, 1, row);
        EXPECT_EQ_MSG(t.ns[0], rows[i].ns, row);
    }
}

static void fr3_sj(void)
{
    t.calls++;
    fr_present(0);
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

static void fr3_sf3(int16_t start_mode)
{
    (void)start_mode;
    t.calls++;
    fr_present(1);
    proc_exit(0);
}

UTEST(replay, frames_kept_across_switch)
{
    // FR-3: n stays 3 in SF3's run: its present ends at the sixth boundary.
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "frames_kept_across_switch", true, true));
    static const ModuleEntries entries = {fr3_sj, fr3_sf3, NULL};
    EXPECT_EQ(run(&c, "start SJ\nframes 3\n", &entries), 0);
    EXPECT_EQ(t.calls, 2);
    EXPECT_EQ(t.ns[0], RETRACE3_NS);
    EXPECT_EQ(t.ns[1], RETRACE6_NS);
}

#ifdef SJPORT_TRACE
UTEST(replay, presents_rows)
{
    // PR-1: the entry's present is a rect row; t0, handled before the first entry, has no row; s2
    // has its shot row in run 0.
    fresh();
    fr_poll_to = 3;
    Case c;
    ASSERT_TRUE(case_init(&c, "presents_rows", true, true));
    static const ModuleEntries entries = {fr_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\nat 0 shot t0\nat 2 shot s2\n", &entries), 0);
    fr_poll_to = 0;
    EXPECT_EQ(t.calls, 1);
    EXPECT_TRUE(out_exists(&c, "shots/t0.idx"));
    EXPECT_TRUE(out_is(&c, "presents.tsv",
                       "run\tkind\tx\ty\tw\th\tname\n"
                       "0\trect\t0\t0\t320\t200\t\n"
                       "0\tshot\t\t\t\t\ts2\n"));
}

// The wait lines' target functions: each a game-layer function's first statement.
static void wt_target(void) { SJ_TRACE_FN(); }
static void wt_other(void) { SJ_TRACE_FN(); }
static void wt_targe(void) { SJ_TRACE_FN(); }
static void wt_target2(void) { SJ_TRACE_FN(); }
static void wt_a(void) { SJ_TRACE_FN(); }
static void wt_b(void) { SJ_TRACE_FN(); }

static void wt1_sj(void)
{
    t.calls++;
    poll_until(5);
    wt_other();
    wt_target();
    t.bios[0] = bios_ticks();
    t.ns[0] = host_time_ns();
    wt_target();
    t.bios[1] = bios_ticks();
    proc_exit(0);
}

UTEST(replay, wait_taken)
{
    // WT-1: taken at its function's first entry only, forward, the observer run (mid's tick 30).
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "wait_taken", true, true));
    static const ModuleEntries entries = {wt1_sj, NULL, NULL};
    EXPECT_EQ(run(&c, "start SJ\nat 20 shot mid\nwait 0 wt_target 30\n", &entries), 0);
    EXPECT_EQ(t.calls, 1);
    EXPECT_EQ(t.bios[0], 30u);
    EXPECT_EQ(t.ns[0], (uint64_t)M30_MS * MS);
    EXPECT_EQ(t.bios[1], 30u);
    EXPECT_TRUE(
        out_is(&c, "replay.json",
               "{\"end\":\"quit\",\"tick\":30,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
               "\"waits\":[{\"n\":0,\"function\":\"wt_target\",\"tick\":5,\"to\":30}],"
               "\"flushes\":[],\"shots\":[{\"name\":\"mid\",\"tick\":30,\"ok\":true}],"
               "\"collects\":[{\"name\":\"after\",\"tick\":30,\"ok\":true}]}\n"));
}

static void wt2_sj(void)
{
    t.calls++;
    poll_until(5);
    wt_target();
    t.bios[0] = bios_ticks();
    t.ns[0] = host_time_ns();
    proc_exit(0);
}

UTEST(replay, wait_forward_only)
{
    // WT-2: entered at 5: to 5 and to 3 leave time; to 6 moves it to m(6). Each recorded.
    static const ModuleEntries entries = {wt2_sj, NULL, NULL};
    static const struct {
        uint32_t to;
        uint32_t bios;
        uint64_t ms;
    } rows[] = {{5, 5, AT_TICK5_MS}, {6, 6, M6_MS}, {3, 5, AT_TICK5_MS}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        fresh();
        char row[16];
        snprintf(row, sizeof row, "row %zu", i);
        char name[40];
        snprintf(name, sizeof name, "wait_forward_only/%zu", i);
        Case c;
        ASSERT_TRUE(case_init(&c, name, true, true));
        char script[64];
        snprintf(script, sizeof script, "start SJ\nwait 0 wt_target %u\n", (unsigned)rows[i].to);
        EXPECT_EQ_MSG(run(&c, script, &entries), 0, row);
        EXPECT_EQ_MSG(t.bios[0], rows[i].bios, row);
        EXPECT_EQ_MSG(t.ns[0], rows[i].ms * MS, row);
        char json[400];
        snprintf(json, sizeof json,
                 "{\"end\":\"quit\",\"tick\":%u,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
                 "\"waits\":[{\"n\":0,\"function\":\"wt_target\",\"tick\":5,\"to\":%u}],"
                 "\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"after\",\"tick\":%u,"
                 "\"ok\":true}]}\n",
                 (unsigned)rows[i].bios, (unsigned)rows[i].to, (unsigned)rows[i].bios);
        EXPECT_TRUE_MSG(out_is(&c, "replay.json", json), row);
    }
}

static void wt3_sj(void)
{
    t.calls++;
    wt_b();
    wt_a();
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

static void wt3_sf3(int16_t start_mode)
{
    (void)start_mode;
    t.calls++;
    wt_b();
    ModuleRequest next = {.module = MODULE_OTC};
    proc_exec(&next);
}

static void wt3_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    (void)our_type;
    (void)enemy_type;
    (void)refusal;
    t.calls++;
    wt_a();
    wt_b();
    proc_exit(0);
}

UTEST(replay, wait_runs)
{
    // WT-3: each wait in the run after its switch n: run 0 takes wt_a, run 1 none, run 2 wt_b.
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "wait_runs", true, true));
    static const ModuleEntries entries = {wt3_sj, wt3_sf3, wt3_otc};
    EXPECT_EQ(run(&c, "start SJ\nwait 0 wt_a 10\nwait 2 wt_b 50\n", &entries), 0);
    EXPECT_EQ(t.calls, 3);
    EXPECT_TRUE(out_is(
        &c, "replay.json",
        "{\"end\":\"quit\",\"tick\":50,\"exit_code\":0,\"fatal\":null,\"switches\":[{\"n\":1,"
        "\"module\":\"SF3\",\"tick\":10,\"sync\":null},{\"n\":2,\"module\":\"OTC\",\"tick\":10,"
        "\"sync\":null}],\"waits\":[{\"n\":0,\"function\":\"wt_a\",\"tick\":0,\"to\":10},{\"n\":2,"
        "\"function\":\"wt_b\",\"tick\":10,\"to\":50}],\"flushes\":[],\"shots\":[],\"collects\":[{"
        "\"name\":\"after\",\"tick\":50,\"ok\":true}]}\n"));
}

static void wt4_sj(void)
{
    t.calls++;
    wt_targe();
    wt_target2();
    t.ns[0] = host_time_ns();
    proc_exit(0);
}

static void wt5_sj(void)
{
    t.calls++;
    wt_target();
    t.ns[0] = host_time_ns();
    proc_exit(0);
}

UTEST(replay, wait_not_taken)
{
    // WT-4: names that only start or end like the function's; WT-5: a wait for a later run.
    static const ModuleEntries prefix_entries = {wt4_sj, NULL, NULL};
    static const ModuleEntries later_entries = {wt5_sj, NULL, NULL};
    static const char json[] =
        "{\"end\":\"quit\",\"tick\":0,\"exit_code\":0,\"fatal\":null,\"switches\":[],\"waits\":[],"
        "\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"after\",\"tick\":0,\"ok\":true}]}\n";
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "wait_not_taken/prefix", true, true));
    t.ns[0] = 12345;
    EXPECT_EQ(run(&c, "start SJ\nwait 0 wt_target 30\n", &prefix_entries), 0);
    EXPECT_EQ(t.calls, 1);
    EXPECT_EQ(t.ns[0], 0u);
    EXPECT_TRUE(out_is(&c, "replay.json", json));
    fresh();
    ASSERT_TRUE(case_init(&c, "wait_not_taken/later", true, true));
    t.ns[0] = 12345;
    EXPECT_EQ(run(&c, "start SJ\nwait 1 wt_target 30\n", &later_entries), 0);
    EXPECT_EQ(t.calls, 1);
    EXPECT_EQ(t.ns[0], 0u);
    EXPECT_TRUE(out_is(&c, "replay.json", json));
}

enum { WT6_WAITS = 17 };

// Runs 0-16 alternate SJ and SF3, each entering wt_target; the 17th run quits.
static void wt6_next(void)
{
    t.calls++;
    wt_target();
    if (t.calls >= WT6_WAITS) {
        proc_exit(0);
    }
    ModuleRequest next = {.module = t.calls % 2 == 1 ? MODULE_SF3 : MODULE_SJ, .sf3_start_mode = 3};
    proc_exec(&next);
}

static void wt6_sj(void) { wt6_next(); }

static void wt6_sf3(int16_t start_mode)
{
    (void)start_mode;
    wt6_next();
}

UTEST(replay, wait_many)
{
    // WT-6: 17 wait lines (the parser's growth past 16), one per run over 16 switches.
    fresh();
    Case c;
    ASSERT_TRUE(case_init(&c, "wait_many", true, true));
    static const ModuleEntries entries = {wt6_sj, wt6_sf3, NULL};
    static char script[2048];
    static char json[8192];
    size_t s = (size_t)snprintf(script, sizeof script, "start SJ\n");
    for (int k = 0; k < WT6_WAITS; k++) {
        s += (size_t)snprintf(script + s, sizeof script - s, "wait %d wt_target %d\n", k,
                              10 * (k + 1));
    }
    // Switch n at tick 10n (wait n-1 moved time there); wait k entered at 10k, to 10(k + 1).
    size_t j = (size_t)snprintf(json, sizeof json,
                                "{\"end\":\"quit\",\"tick\":170,\"exit_code\":0,\"fatal\":null,"
                                "\"switches\":[");
    for (int n = 1; n < WT6_WAITS; n++) {
        j += (size_t)snprintf(json + j, sizeof json - j,
                              "%s{\"n\":%d,\"module\":\"%s\",\"tick\":%d,\"sync\":null}",
                              n > 1 ? "," : "", n, n % 2 == 1 ? "SF3" : "SJ", 10 * n);
    }
    j += (size_t)snprintf(json + j, sizeof json - j, "],\"waits\":[");
    for (int k = 0; k < WT6_WAITS; k++) {
        j += (size_t)snprintf(json + j, sizeof json - j,
                              "%s{\"n\":%d,\"function\":\"wt_target\",\"tick\":%d,\"to\":%d}",
                              k > 0 ? "," : "", k, 10 * k, 10 * (k + 1));
    }
    j += (size_t)snprintf(json + j, sizeof json - j,
                          "],\"flushes\":[],\"shots\":[],\"collects\":[{\"name\":\"after\","
                          "\"tick\":170,\"ok\":true}]}\n");
    ASSERT_LT(j, sizeof json);
    ASSERT_TRUE(strstr(json, "{\"n\":16,\"function\":\"wt_target\",\"tick\":160,\"to\":170}") !=
                NULL);
    EXPECT_EQ(run(&c, script, &entries), 0);
    EXPECT_EQ(t.calls, WT6_WAITS);
    EXPECT_TRUE(out_is(&c, "replay.json", json));
}
#endif

static int fl_mode; // which flush entry runs

static void fl_sj(void)
{
    t.calls++;
    switch (fl_mode) {
    case 1: // FL-1: the key polled into the ring, flushed, then a flush with nothing
        poll_until(4);
        input_flush();
        input_flush();
        break;
    case 2: // FL-2: no kbd_poll: the flush's own pump finds the key
        while (bios_ticks() < 8) {
            tick_sleep_next_tick();
        }
        input_flush();
        break;
    case 3: { // FL-3: one read, one consumed, one lost
        poll_until(14);
        INPUT_EVENT ev;
        t.ev_count = input_get(&ev);
        t.exit_code = input_find_event(1, 6, 'b');
        input_flush();
        break;
    }
    default: // FL-4: nine keys, each polled, then flushed
        for (uint32_t k = 1; k <= 9; k++) {
            poll_until(k);
            input_flush();
        }
        break;
    }
    proc_exit(0);
}

UTEST(replay, flushes)
{
    // FL-1 to FL-4: each flush that removed keys, with its tick and count; the records grow past 8.
    static const ModuleEntries entries = {fl_sj, NULL, NULL};
    static const struct {
        int mode;
        uint32_t end;
        const char *script;
        const char *flushes;
    } rows[] = {
        {1, 4, "start SJ\nat 2 key 1E\n", "{\"tick\":4,\"keys\":1}"},
        {2, 8, "start SJ\nat 6 key 1E\n", "{\"tick\":8,\"keys\":1}"},
        {3, 14, "start SJ\nat 10 key 1E\nat 11 key 30\nat 12 key 2E\n", "{\"tick\":14,\"keys\":1}"},
        {4, 9,
         "start SJ\nat 1 key 1E\nat 2 key 1E\nat 3 key 1E\nat 4 key 1E\nat 5 key 1E\nat 6 key 1E\n"
         "at 7 key 1E\nat 8 key 1E\nat 9 key 1E\n",
         "{\"tick\":1,\"keys\":1},{\"tick\":2,\"keys\":1},{\"tick\":3,\"keys\":1},{\"tick\":4,"
         "\"keys\":1},{\"tick\":5,\"keys\":1},{\"tick\":6,\"keys\":1},{\"tick\":7,\"keys\":1},{"
         "\"tick\":8,\"keys\":1},{\"tick\":9,\"keys\":1}"},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        fresh();
        fl_mode = rows[i].mode;
        char row[16];
        snprintf(row, sizeof row, "row %zu", i);
        char name[40];
        snprintf(name, sizeof name, "flushes/%zu", i);
        Case c;
        ASSERT_TRUE(case_init(&c, name, true, true));
        EXPECT_EQ_MSG(run(&c, rows[i].script, &entries), 0, row);
        EXPECT_EQ_MSG(t.calls, 1, row);
        char json[600];
        snprintf(json, sizeof json,
                 "{\"end\":\"quit\",\"tick\":%u,\"exit_code\":0,\"fatal\":null,\"switches\":[],"
                 "\"waits\":[],\"flushes\":[%s],\"shots\":[],\"collects\":[{\"name\":\"after\","
                 "\"tick\":%u,\"ok\":true}]}\n",
                 (unsigned)rows[i].end, rows[i].flushes, (unsigned)rows[i].end);
        EXPECT_TRUE_MSG(out_is(&c, "replay.json", json), row);
    }
    fl_mode = 0;
}

// ------------------------------------------------------------- the replay program (CP_46 D-10)

// A ring record as an events.tsv row: "<type> <code> <scan> <shift> t<bios>".
static void det_event(const char *kind, const INPUT_EVENT *ev)
{
    char text[64];
    snprintf(text, sizeof text, "%d %04X %02X %04X t%lu", ev->type, (unsigned)(uint16_t)ev->code,
             (unsigned)(uint8_t)ev->scan, (unsigned)(uint16_t)ev->shift,
             (unsigned long)bios_ticks());
    trace_event(kind, text);
}

// One wait to the next 10-ms boundary, kbd_poll, every ring record as a key row; until tick.
static void det_poll_until(uint32_t tick)
{
    while (bios_ticks() < tick) {
        tick_sleep_next_tick();
        kbd_poll();
        INPUT_EVENT ev;
        while (input_get(&ev) != 0) {
            det_event("key", &ev);
        }
    }
}

static void det_sj(void)
{
    SJ_TRACE_FN();
    INPUT_EVENT ev;
    kbd_poll();
    input_get(&ev);
    det_event("first", &ev);
    brand_srand(&g_rand, (uint16_t)brand_time(NULL));
    for (int i = 0; i < 3; i++) {
        (void)brand_rand(&g_rand);
    }
    show(1, 1);
    det_poll_until(15);
    host_present(g_patterns[2]);
    det_poll_until(20);
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 7};
    proc_exec(&next);
}

static void det_sf3(int16_t start_mode)
{
    SJ_TRACE_FN();
    tick_update();
    char text[96];
    snprintf(text, sizeof text, "mode %d t%lu ns %llu ticks %u", start_mode,
             (unsigned long)bios_ticks(), (unsigned long long)host_time_ns(),
             (unsigned)g_timer_ticks);
    trace_event("sf3", text);
    (void)brand_rand(&g_rand);
    host_present(g_patterns[3]);
    det_poll_until(55);
    ModuleRequest next = {
        .module = MODULE_OTC, .otc_our_type = 1, .otc_enemy_type = 99, .otc_refusal = 100};
    proc_exec(&next);
}

// The second fatal: a handler that raises one while the first's exit runs the slots.
static void det_second_fatal(void) { proc_fatal(FATAL_PORT, 0, "second"); }

// [DR-1.0.1 #377] CP_377 D-10: SCRATCH/replay_music_install with the library {0, 0}, {1, 0} and
// song 0 of end tick 32 made the installation; the events row `music ns <port time>` (the play's
// premise: port time 0); Mel started and song 0 played; then waits with no Mel call until the
// script's end 5 (280 ms: 33 services, so tick 32 is the largest end tick that gets its row).
static void det_music(void)
{
    static const uint8_t lib[2][2] = {{0, 0}, {1, 0}};
    char dir[600];
    snprintf(dir, sizeof dir, "%s/replay_music_install", SCRATCH);
    if (!audio_test_write_library(dir, lib, 2) || !audio_test_write_song(dir, 0, 32, lib, 2) ||
        !content_set_installation(dir)) {
        proc_fatal(FATAL_PORT, 0, "det_music");
    }
    char text[64];
    snprintf(text, sizeof text, "ns %llu", (unsigned long long)host_time_ns());
    trace_event("music", text);
    sound_init();
    mel_music_play(0);
    det_poll_until(50);
    proc_exit(0);
}

static void det_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    SJ_TRACE_FN();
    if (our_type == 0) {
        shutdown_register(det_second_fatal, "second");
        proc_fatal(FATAL_PORT, 0, "first");
    }
    if (our_type == 2) {
        det_music(); // [DR-1.0.1 #377] D-10
    }
    tick_update();
    char text[96];
    snprintf(text, sizeof text, "%u %u %u t%lu ns %llu ticks %u", (unsigned)our_type,
             (unsigned)enemy_type, (unsigned)refusal, (unsigned long)bios_ticks(),
             (unsigned long long)host_time_ns(), (unsigned)g_timer_ticks);
    trace_event("otc", text);
    host_present(g_patterns[4]);
    det_poll_until(65);
    ModuleRequest next = {.module = MODULE_SJ};
    proc_exec(&next);
}

UTEST_STATE();

// With --replay first: the replay program of CTest's app.replay_* process tests, run with the det
// entries. Otherwise the cases: app_dispatch's fatal paths show a box, which SDL's dummy video
// driver keeps on stderr, so main refuses to run without it (CTest sets it).
int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--replay") == 0) {
        patterns_init();
        static const ModuleEntries det = {det_sj, det_sf3, det_otc};
        return app_test_replay_main(argc, argv, &det);
    }
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_app_replay: run with SDL_VIDEO_DRIVER=dummy, so that no real message "
                        "box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, (const char *const *)argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
