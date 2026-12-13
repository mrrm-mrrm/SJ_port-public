// [DR-1.0.1 #45] trace.files (TA-1.0.1.1 §4.6, §4.7, §8; TA-1.0.1 §4.1, §4.11; coding plan CP_45
// §4): the trace files' bytes, sessions, runs, ranks and counts, the failure path, the traced forms
// of brand_rand and brand_srand, SJ_TRACE_FN, engine/tick's three game-layer functions and
// app_dispatch's runs. Each case writes under its own SCRATCH/<case> folder and compares whole
// files with literal expected bytes; large files are composed here with the test's own snprintf and
// escaping, never by trace.c. The probes call trace_fn directly with static sites, so they record
// in every preset; only macro, traced_forms, tick_functions and dispatch_runs depend on
// SJPORT_TRACE, each with its expectation for both forms. Cases run in file order, before_enable
// first and dispatch_runs last (its reset hook stays registered), and each also passes alone
// (TESTING §Principles: no dependence on test order). In expected rows, \t is the tab byte.
// [DR-1.0.1 #201] presents.tsv (the fourth file, its header alone in every older case) and the
// entry hook, under SJPORT_TRACE (coding plan CP_201 §4 rows PT-1 to PT-5, EH-1 to EH-5).
// [DR-1.0.1 #377] music.tsv in every build (TA-1.0.1.12 §4.8; coding plan CP_377 §4 rows TF-1 to
// TF-6): its header alone wherever the other files are written, its rows, its write failure and
// its place in the allocation failure path.

// main's getenv is the C library's; MSVC's CRT asks for _dupenv_s instead, which is not portable C
// (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// brand.h first and alone: under SJPORT_TRACE it must define the traced forms' macros by itself
// (TA-1.0.1.1 §4.6, clarified 2026-11-04; CP_45 S0 (a)).
#include "engine/util/brand.h"
#if defined(SJPORT_TRACE) && !defined(brand_rand)
#error "brand.h must define brand_rand's traced form under SJPORT_TRACE (TA-1.0.1.1 §4.6)"
#endif

#include "app/app.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/trace/trace_test.h"
#include "engine/util/util.h"
#include "host/host.h"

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

// The header lines (TA-1.0.1.1 §4.7, clarified 2026-11-04).
#define H_FUNCTIONS "run\tmodule\tfunction\tcalls\tfirst\n"
#define H_RAND "run\tkind\tfunction\tvalue\n"
#define H_EVENTS "run\tkind\ttext\n"
// [DR-1.0.1 #201] presents.tsv's header (TA-1.0.1.1 §4.7 as amended 2026-11-28), written only with
// SJPORT_TRACE.
#define H_PRESENTS "run\tkind\tx\ty\tw\th\tname\n"
// [DR-1.0.1 #377] music.tsv's header (TA-1.0.1.12 §4.8), written in every build.
#define H_MUSIC "run\tkind\tnumber\ttick\tstatus\tdata1\tdata2\n"

// ------------------------------------------------------------------------------------ helpers

// SCRATCH/<name>, created; out on success, NULL otherwise.
static const char *case_dir(char *out, size_t size, const char *name)
{
    snprintf(out, size, "%s/%s", SCRATCH, name);
    return host_make_dirs(out) ? out : NULL;
}

// <dir>/<name> exists and holds exactly len bytes of expected; otherwise both are printed.
static bool file_equals(const char *dir, const char *name, const char *expected, size_t len)
{
    char path[600];
    snprintf(path, sizeof path, "%s/%s", dir, name);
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
                    expected);
        }
    }
    host_free(data);
    return same;
}

static bool file_is(const char *dir, const char *name, const char *expected)
{
    return file_equals(dir, name, expected, strlen(expected));
}

static bool file_exists(const char *dir, const char *name)
{
    char path[600];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    host_free(data);
    return data != NULL;
}

// The three files are exactly these. [DR-1.0.1 #201] With SJPORT_TRACE presents.tsv is exactly
// presents too; without it, absent. [DR-1.0.1 #377] music.tsv is exactly music, in every build.
static bool files_are_music(const char *dir, const char *functions, const char *rand_rows,
                            const char *events, const char *music, const char *presents)
{
    bool f = file_is(dir, "functions.tsv", functions);
    bool r = file_is(dir, "rand.tsv", rand_rows);
    bool e = file_is(dir, "events.tsv", events);
    bool m = file_is(dir, "music.tsv", music); // [DR-1.0.1 #377]
#ifdef SJPORT_TRACE
    bool p = file_is(dir, "presents.tsv", presents);
#else
    (void)presents;
    bool p = !file_exists(dir, "presents.tsv");
#endif
    return f && r && e && m && p;
}

// [DR-1.0.1 #377] The cases that write no music row: music.tsv its header alone (TF-1).
static bool files_are4(const char *dir, const char *functions, const char *rand_rows,
                       const char *events, const char *presents)
{
    return files_are_music(dir, functions, rand_rows, events, H_MUSIC, presents);
}

// [DR-1.0.1 #201] The cases that write no presents row: presents.tsv its header alone.
static bool files_are(const char *dir, const char *functions, const char *rand_rows,
                      const char *events)
{
    return files_are4(dir, functions, rand_rows, events, H_PRESENTS);
}

static bool no_files(const char *dir)
{
    return !file_exists(dir, "functions.tsv") && !file_exists(dir, "rand.tsv") &&
           !file_exists(dir, "events.tsv") && !file_exists(dir, "presents.tsv") && // #201
           !file_exists(dir, "music.tsv");                                         // #377
}

// Two files hold the same bytes (both present).
static bool same_file(const char *dir_a, const char *dir_b, const char *name)
{
    char a[600];
    char b[600];
    snprintf(a, sizeof a, "%s/%s", dir_a, name);
    snprintf(b, sizeof b, "%s/%s", dir_b, name);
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

// A growing text the test composes its expected files in.
typedef struct Text {
    char *bytes;
    size_t len, cap;
} Text;

static void text_add(Text *t, const char *s, size_t n)
{
    if (t->len + n + 1 > t->cap) {
        size_t cap = t->cap > 0 ? t->cap : 4096;
        while (t->len + n + 1 > cap) {
            cap *= 2;
        }
        char *p = realloc(t->bytes, cap);
        if (p == NULL) {
            abort();
        }
        t->bytes = p;
        t->cap = cap;
    }
    memcpy(t->bytes + t->len, s, n);
    t->len += n;
    t->bytes[t->len] = '\0';
}

static void text_free(Text *t)
{
    free(t->bytes);
    t->bytes = NULL;
    t->len = t->cap = 0;
}

// The test's own escaping of a text field (TA-1.0.1.1 §4.7's bytes), written independently of
// trace.c: out holds at least 4 * strlen(s) + 1 bytes. Returns the length.
static size_t test_escape(char *out, const char *s)
{
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p != 0; p++) {
        switch (*p) {
        case '\\':
            out[n++] = '\\';
            out[n++] = '\\';
            break;
        case '\t':
            out[n++] = '\\';
            out[n++] = 't';
            break;
        case '\n':
            out[n++] = '\\';
            out[n++] = 'n';
            break;
        case '\r':
            out[n++] = '\\';
            out[n++] = 'r';
            break;
        default:
            if (*p >= 0x20 && *p < 0x7F) {
                out[n++] = (char)*p;
            } else {
                n += (size_t)snprintf(out + n, 5, "\\x%02X", (unsigned)*p);
            }
            break;
        }
    }
    out[n] = '\0';
    return n;
}

// --------------------------------------------------------------------------- 1. before_enable

static TraceSite s_early, s_late;

UTEST(files, before_enable)
{
    ASSERT_TRUE(host_init(true));
    // The process starts unrecorded: nothing before a session counts, registers or opens one.
    trace_fn(&s_early, "early");
    trace_draw("x", false, 1);
    trace_event("k", "t");
    trace_begin_run("SJ");
    trace_begin_run("SJ");
    trace_begin_run("SJ");
    trace_enable(NULL);
    trace_begin_run("SJ");
    trace_fn(&s_early, "early");
    ASSERT_FALSE(trace_finish());
    ASSERT_EQ(s_early.index, 0);

    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "before") != NULL);
    trace_enable(dir);
    trace_begin_run("SJ");
    trace_fn(&s_late, "late");
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(files_are(dir, H_FUNCTIONS "0\tSJ\tlate\t1\t1\n", H_RAND, H_EVENTS));
    EXPECT_EQ(s_early.index, 0);
    EXPECT_NE(s_late.index, 0);
}

// --------------------------------------------------------------------------- 2. empty_session

UTEST(files, empty_session)
{
    char dir[512];
    // A session with no run, and one with an empty run: the three headers alone.
    ASSERT_TRUE(case_dir(dir, sizeof dir, "empty_a") != NULL);
    trace_enable(dir);
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(files_are(dir, H_FUNCTIONS, H_RAND, H_EVENTS));
    ASSERT_TRUE(case_dir(dir, sizeof dir, "empty_b") != NULL);
    trace_enable(dir);
    trace_begin_run("SJ");
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(files_are(dir, H_FUNCTIONS, H_RAND, H_EVENTS));
}

// -------------------------------------------------------------------------- 3. ranks_and_runs

static TraceSite s_pre, s_a1, s_a2, s_b, s_c, s_d;

// The order of the names in seq (n calls) by a key: 0 first call, 1 name, 2 count (most first,
// then first call), 3 last call (earliest first). out gets the distinct names' letters.
static void order_by(const char *seq, int n, int key, char *out)
{
    char names[8] = {0};
    int count[8] = {0}, first[8] = {0}, last[8] = {0};
    int distinct = 0;
    for (int i = 0; i < n; i++) {
        int k = 0;
        while (k < distinct && names[k] != seq[i]) {
            k++;
        }
        if (k == distinct) {
            names[distinct++] = seq[i];
            first[k] = i;
        }
        count[k]++;
        last[k] = i;
    }
    int idx[8];
    for (int i = 0; i < distinct; i++) {
        idx[i] = i;
    }
    for (int i = 0; i < distinct; i++) {
        for (int j = i + 1; j < distinct; j++) {
            int a = idx[i];
            int b = idx[j];
            bool swap = key == 0   ? first[b] < first[a]
                        : key == 1 ? names[b] < names[a]
                        : key == 2
                            ? count[b] > count[a] || (count[b] == count[a] && first[b] < first[a])
                            : last[b] < last[a];
            if (swap) {
                idx[i] = b;
                idx[j] = a;
            }
        }
    }
    for (int i = 0; i < distinct; i++) {
        out[i] = names[idx[i]];
    }
    out[distinct] = '\0';
}

UTEST(files, ranks_and_runs)
{
    // The inputs are not trivial: run 0's order of first calls differs from the orders by name, by
    // count and by last call.
    static const char seq0[] = "cbbabac";
    char by_first[8];
    char by_name[8];
    char by_count[8];
    char by_last[8];
    order_by(seq0, 7, 0, by_first);
    order_by(seq0, 7, 1, by_name);
    order_by(seq0, 7, 2, by_count);
    order_by(seq0, 7, 3, by_last);
    ASSERT_STREQ(by_first, "cba");
    ASSERT_STRNE(by_name, by_first);
    ASSERT_STRNE(by_count, by_first);
    ASSERT_STRNE(by_last, by_first);
    ASSERT_EQ(by_count[0], 'b');
    ASSERT_STREQ(by_last, "bac");

    // s_a2's name is an array of its own, so the two names differ by pointer in every build (a
    // compiler may pool two equal literals): the lookup must compare the bytes.
    static char a_copy[] = "a";

    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "ranks") != NULL);
    trace_enable(dir);
    trace_fn(&s_pre, "pre"); // before the first run: dropped
    trace_begin_run("SJ");
    trace_fn(&s_c, "c");
    trace_fn(&s_b, "b");
    trace_fn(&s_b, "b");
    trace_fn(&s_a1, "a");
    trace_fn(&s_b, "b");
    trace_fn(&s_a2, a_copy); // a second site with the same name, at another address
    trace_fn(&s_c, "c");
    trace_fn(NULL, "ghost");
    trace_begin_run("SF3");
    trace_fn(&s_a1, "a");
    trace_fn(&s_c, "c");
    trace_begin_run("OTC"); // no call
    trace_begin_run("SJ");
    trace_fn(&s_d, "d");
    ASSERT_TRUE(trace_finish());
    static const char expected[] = H_FUNCTIONS "0\tSJ\tc\t2\t1\n"
                                               "0\tSJ\tb\t3\t2\n"
                                               "0\tSJ\ta\t2\t3\n"
                                               "1\tSF3\ta\t1\t1\n"
                                               "1\tSF3\tc\t1\t2\n"
                                               "3\tSJ\td\t1\t1\n";
    ASSERT_GT(strlen(expected), strlen(H_FUNCTIONS));
    EXPECT_TRUE(files_are(dir, expected, H_RAND, H_EVENTS));
    EXPECT_EQ(s_pre.index, 0);
    EXPECT_NE(s_a1.index, 0);
    EXPECT_EQ(s_a1.index, s_a2.index);
}

// ---------------------------------------------------------------------------------- 4. golden

typedef struct GoldenFn {
    const char *name;
    uint32_t calls;
} GoldenFn;

typedef struct GoldenRun {
    const char *module;
    GoldenFn fns[12];
} GoldenRun;

// The first 12 game-layer functions of each program run of SJ_decomp's traced grapple_loot, in
// order of first execution, with their calls: trace_map.py functions traces/p701/grapple_loot,
// layer game in work/trace_map/functions.tsv (tmp/oracle/cp45/golden_from_trace_map.py; checked
// against the live output by tmp/oracle/cp45/check_trace.py). The runs are SF3, OTC, SF3#2.
// ORACLE BEGIN golden_grapple_loot
static const GoldenRun golden_runs[3] = {
    {"SF3",
     {
         {"wildspace_view_frame", 71u},
         {"small_arms_draw", 69u},
         {"enemy_small_arms_draw", 69u},
         {"ship_collision_test", 71u},
         {"space_pos_common_frame", 7312u},
         {"isqrt_long", 353u},
         {"ship_at_planet", 6568u},
         {"debris_bounce_update", 71u},
         {"enemy_debris_collide", 70u},
         {"shot_impacts_update", 71u},
         {"combat_panel_draw", 70u},
         {"text_draw_shadowed", 4u},
     }},
    {"OTC",
     {
         {"main", 1u},
         {"decomp_buffer_init", 1u},
         {"list_init", 3u},
         {"list_insert", 1u},
         {"font_load", 3u},
         {"list_is_last", 42u},
         {"list_remove", 66u},
         {"gui_init", 1u},
         {"msh_load", 31u},
         {"combat_init", 1u},
         {"gui_set_colors", 223u},
         {"pcx_show", 1u},
     }},
    {"SF3",
     {
         {"main", 1u},
         {"decomp_buffer_init", 1u},
         {"list_init", 3u},
         {"list_insert", 1u},
         {"font_load", 3u},
         {"list_is_last", 136u},
         {"gui_init", 1u},
         {"msh_load", 113u},
         {"game_run", 1u},
         {"wildspace_screen_open", 1u},
         {"wildspace_screen_init", 1u},
         {"pcx_show", 1u},
     }},
};
// ORACLE END

// One static site per distinct name, shared by every run.
static TraceSite golden_sites[36];
static const char *golden_site_names[36];

static TraceSite *golden_site(const char *name)
{
    for (int i = 0; i < 36; i++) {
        if (golden_site_names[i] == NULL) {
            golden_site_names[i] = name;
            return &golden_sites[i];
        }
        if (strcmp(golden_site_names[i], name) == 0) {
            return &golden_sites[i];
        }
    }
    return NULL;
}

// The golden schedule into dir: per run each function once in the block's order, then its
// remaining calls in reverse order.
static bool golden_session(const char *dir)
{
    trace_enable(dir);
    for (int r = 0; r < 3; r++) {
        trace_begin_run(golden_runs[r].module);
        for (int i = 0; i < 12; i++) {
            trace_fn(golden_site(golden_runs[r].fns[i].name), golden_runs[r].fns[i].name);
        }
        for (int i = 11; i >= 0; i--) {
            for (uint32_t c = 1; c < golden_runs[r].fns[i].calls; c++) {
                trace_fn(golden_site(golden_runs[r].fns[i].name), golden_runs[r].fns[i].name);
            }
        }
    }
    return trace_finish();
}

UTEST(files, golden)
{
    static Text expected; // static: an early ASSERT return leaks nothing
    text_free(&expected);
    text_add(&expected, H_FUNCTIONS, strlen(H_FUNCTIONS));
    int rows = 0;
    for (int r = 0; r < 3; r++) {
        for (int i = 0; i < 12; i++) {
            const GoldenFn *fn = &golden_runs[r].fns[i];
            ASSERT_TRUE(fn->name != NULL && fn->name[0] != '\0');
            ASSERT_GE(fn->calls, 1u);
            char row[128];
            int n = snprintf(row, sizeof row, "%d\t%s\t%s\t%u\t%d\n", r, golden_runs[r].module,
                             fn->name, (unsigned)fn->calls, i + 1);
            ASSERT_GT(n, 0);
            text_add(&expected, row, (size_t)n);
            rows++;
        }
    }
    ASSERT_EQ(rows, 36);

    char dir[512];
    char dir2[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "golden") != NULL);
    ASSERT_TRUE(case_dir(dir2, sizeof dir2, "golden2") != NULL);
    ASSERT_TRUE(golden_session(dir));
    ASSERT_TRUE(golden_session(dir2));
    EXPECT_TRUE(file_equals(dir, "functions.tsv", expected.bytes, expected.len));
    EXPECT_TRUE(file_is(dir, "rand.tsv", H_RAND));
    EXPECT_TRUE(file_is(dir, "events.tsv", H_EVENTS));
    // Two sessions of one schedule write identical files (TA-1.0.1.1 §7).
    EXPECT_TRUE(same_file(dir, dir2, "functions.tsv"));
    EXPECT_TRUE(same_file(dir, dir2, "rand.tsv"));
    EXPECT_TRUE(same_file(dir, dir2, "events.tsv"));
    text_free(&expected);
}

// ------------------------------------------------------------------------------- 5. rand_rows

UTEST(files, rand_rows)
{
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "rand") != NULL);
    trace_enable(dir);
    trace_draw("x", false, 1); // before the first run: dropped
    trace_begin_run("SJ");
    trace_draw("srand_site", true, 17600);
    trace_draw("roll", false, 0);
    trace_draw("roll", false, 32767);
    trace_draw(NULL, false, -1);
    trace_draw("big", true, 65535);
    trace_draw("max", false, INT32_MAX);
    trace_draw("min", false, INT32_MIN);
    trace_begin_run("SF3");
    trace_draw("roll", false, 128);
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(files_are(dir, H_FUNCTIONS,
                          H_RAND "0\tseed\tsrand_site\t17600\n"
                                 "0\tdraw\troll\t0\n"
                                 "0\tdraw\troll\t32767\n"
                                 "0\tdraw\t\t-1\n"
                                 "0\tseed\tbig\t65535\n"
                                 "0\tdraw\tmax\t2147483647\n"
                                 "0\tdraw\tmin\t-2147483648\n"
                                 "1\tdraw\troll\t128\n",
                          H_EVENTS));
}

// ------------------------------------------------------------------------- 6. events_escaping

static TraceSite s_e, s_fg, s_null_name, s_empty_name, s_after_null;

UTEST(files, events_escaping)
{
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "events") != NULL);
    trace_enable(dir);
    trace_event("early", "dropped"); // before the first run: dropped
    trace_begin_run(NULL);           // a run whose module is empty
    trace_fn(&s_e, "e_fn");
    trace_fn(&s_fg, "f\tg");
    // A NULL name is the empty name: an empty field, one row with a site named "", and a later new
    // name is still looked up.
    trace_fn(&s_null_name, NULL);
    trace_fn(&s_empty_name, "");
    trace_fn(&s_after_null, "after_null");
    trace_event("text_line", "a\tb\nc\rd\\e\x07\x7F\x80\xFF~ z");
    trace_event(NULL, NULL);
    trace_event("k\\x", "");
    trace_draw("r\n", false, 5);
    ASSERT_TRUE(trace_finish());
    EXPECT_NE(s_null_name.index, 0);
    EXPECT_EQ(s_empty_name.index, s_null_name.index);
    EXPECT_TRUE(files_are(dir,
                          H_FUNCTIONS "0\t\te_fn\t1\t1\n"
                                      "0\t\tf\\tg\t1\t2\n"
                                      "0\t\t\t2\t3\n"
                                      "0\t\tafter_null\t1\t4\n",
                          H_RAND "0\tdraw\tr\\n\t5\n",
                          H_EVENTS "0\ttext_line\ta\\tb\\nc\\rd\\\\e\\x07\\x7F\\x80\\xFF~ z\n"
                                   "0\t\t\n"
                                   "0\tk\\\\x\t\n"));
}

// ------------------------------------------------------- 6b. [DR-1.0.1 #377] music.tsv's rows

UTEST(files, music_rows)
{
    // TF-2: each field 0 or more in decimal and negative as empty, at every place in turn, the
    // extremes, a NULL kind and one with every escape, over two runs.
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "music_rows") != NULL);
    trace_enable(dir);
    trace_begin_run("SJ");
    trace_music("play", 0, -1, -1, -1, -1);
    trace_music("event", 1, 2, 3, 4, 5);
    trace_music("neg", -1, 0, 0, 0, 0);
    trace_music("neg", 0, -1, 0, 0, 0);
    trace_music("neg", 0, 0, -1, 0, 0);
    trace_music("neg", 0, 0, 0, -1, 0);
    trace_music("neg", 0, 0, 0, 0, -1);
    trace_music("max", INT32_MAX, INT32_MAX, INT32_MAX, INT32_MAX, INT32_MAX);
    trace_music("min", INT32_MIN, INT32_MIN, INT32_MIN, INT32_MIN, INT32_MIN);
    trace_music(NULL, 7, 7, 7, 7, 7);
    trace_music("a\tb\\c\n", 0, 0, 0, 0, 0);
    trace_begin_run("SF3");
    trace_music("stop", 19, 2400, -1, -1, -1);
    ASSERT_TRUE(trace_finish());
    static const char expected[] = H_MUSIC "0\tplay\t0\t\t\t\t\n"
                                           "0\tevent\t1\t2\t3\t4\t5\n"
                                           "0\tneg\t\t0\t0\t0\t0\n"
                                           "0\tneg\t0\t\t0\t0\t0\n"
                                           "0\tneg\t0\t0\t\t0\t0\n"
                                           "0\tneg\t0\t0\t0\t\t0\n"
                                           "0\tneg\t0\t0\t0\t0\t\n"
                                           "0\tmax\t2147483647\t2147483647\t2147483647\t"
                                           "2147483647\t2147483647\n"
                                           "0\tmin\t\t\t\t\t\n"
                                           "0\t\t7\t7\t7\t7\t7\n"
                                           "0\ta\\tb\\\\c\\n\t0\t0\t0\t0\t0\n"
                                           "1\tstop\t19\t2400\t\t\t\n";
    ASSERT_GT(strlen(expected), strlen(H_MUSIC));
    EXPECT_TRUE(files_are_music(dir, H_FUNCTIONS, H_RAND, H_EVENTS, expected, H_PRESENTS));
}

UTEST(files, music_outside_runs)
{
    // TF-3: no row before trace_enable, between it and the first run, or after trace_finish; the
    // next session's file is its header alone.
    char dir[512];
    char dir2[512];
    trace_music("before", 1, 1, 1, 1, 1);
    ASSERT_TRUE(case_dir(dir, sizeof dir, "music_outside") != NULL);
    ASSERT_TRUE(case_dir(dir2, sizeof dir2, "music_outside2") != NULL);
    trace_enable(dir);
    trace_music("no_run", 2, 2, 2, 2, 2);
    ASSERT_TRUE(trace_finish());
    trace_music("after", 3, 3, 3, 3, 3);
    ASSERT_FALSE(trace_finish());
    EXPECT_TRUE(files_are(dir, H_FUNCTIONS, H_RAND, H_EVENTS));
    trace_enable(dir2);
    trace_begin_run("SJ");
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(files_are(dir2, H_FUNCTIONS, H_RAND, H_EVENTS));
}

// ----------------------------------------------------------------------- 7. session_lifecycle

static TraceSite s_lf, s_lf_copy, s_lg, s_lh;

UTEST(files, session_lifecycle)
{
    char life_a[512];
    char life_x[512];
    char life_b[512];
    char life_c[512];
    ASSERT_TRUE(case_dir(life_a, sizeof life_a, "life_a") != NULL);
    ASSERT_TRUE(case_dir(life_x, sizeof life_x, "life_x") != NULL);
    ASSERT_TRUE(case_dir(life_b, sizeof life_b, "life_b") != NULL);
    ASSERT_TRUE(case_dir(life_c, sizeof life_c, "life_c") != NULL);

    // out_dir is copied: the caller's buffer changes after trace_enable. trace_enable(NULL) leaves
    // the open session as it is: f's second call counts.
    char out[512];
    snprintf(out, sizeof out, "%s", life_a);
    trace_enable(out);
    snprintf(out, sizeof out, "%s", life_x);
    trace_begin_run("SJ");
    trace_fn(&s_lf, "f");
    trace_enable(NULL);
    trace_fn(&s_lf, "f");
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(files_are(life_a, H_FUNCTIONS "0\tSJ\tf\t2\t1\n", H_RAND, H_EVENTS));
    EXPECT_TRUE(no_files(life_x));

    // After the finish nothing records, and a second finish writes nothing.
    trace_fn(&s_lf, "f");
    static const char marker[] = "marker";
    char path[600];
    snprintf(path, sizeof path, "%s/functions.tsv", life_a);
    ASSERT_TRUE(host_save_file(path, marker, strlen(marker)));
    EXPECT_FALSE(trace_finish());
    EXPECT_TRUE(file_is(life_a, "functions.tsv", marker));

    // A re-enable drops the open session unwritten, its run's counts included.
    trace_enable(life_b);
    trace_begin_run("SJ");
    trace_fn(&s_lg, "g");
    trace_fn(&s_lg, "g");
    trace_enable(life_c);
    EXPECT_TRUE(no_files(life_b));

    // Numbering restarts, and g, called in the dropped run, counts afresh. The registry is kept: f,
    // registered in life_a's session, keeps its slot, and a new site with a copy of the name finds
    // it (a cleared registry would give that site a new slot).
    static char f_copy[] = "f";
    trace_begin_run("SF3");
    trace_fn(&s_lh, "h");
    trace_fn(&s_lf, "f");
    trace_fn(&s_lf_copy, f_copy);
    trace_fn(&s_lg, "g");
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(files_are(life_c,
                          H_FUNCTIONS "0\tSF3\th\t1\t1\n"
                                      "0\tSF3\tf\t2\t2\n"
                                      "0\tSF3\tg\t1\t3\n",
                          H_RAND, H_EVENTS));
    EXPECT_NE(s_lf.index, 0);
    EXPECT_EQ(s_lf_copy.index, s_lf.index);
    EXPECT_NE(s_lh.index, s_lf.index);

    // An absent out_dir: false, and no folder is created.
    char nowhere[512];
    snprintf(nowhere, sizeof nowhere, "%s/nowhere/deeper", SCRATCH);
    trace_enable(nowhere);
    trace_begin_run("SJ");
    trace_fn(&s_lf, "f");
    EXPECT_FALSE(trace_finish());
    snprintf(path, sizeof path, "%s/nowhere/probe.txt", SCRATCH);
    EXPECT_FALSE(host_save_file(path, "x", 1));
}

// ------------------------------------------------------------------------- 8. one_write_fails

static TraceSite s_ow;

UTEST(files, one_write_fails)
{
    // A folder takes functions.tsv's name, so that write fails. rand.tsv and events.tsv hold stale
    // bytes, which the finish must replace: all three are attempted, and the result is false.
    // [DR-1.0.1 #377] TF-4: music.tsv too.
    char dir[512];
    char path[600];
    static const char stale[] = "stale";
    ASSERT_TRUE(case_dir(dir, sizeof dir, "one_fails") != NULL);
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    ASSERT_TRUE(host_make_dirs(path));
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    ASSERT_TRUE(host_save_file(path, stale, strlen(stale)));
    snprintf(path, sizeof path, "%s/events.tsv", dir);
    ASSERT_TRUE(host_save_file(path, stale, strlen(stale)));
    snprintf(path, sizeof path, "%s/music.tsv", dir); // [DR-1.0.1 #377]
    ASSERT_TRUE(host_save_file(path, stale, strlen(stale)));
    ASSERT_FALSE(file_exists(dir, "functions.tsv"));
    ASSERT_TRUE(file_is(dir, "rand.tsv", stale));
    ASSERT_TRUE(file_is(dir, "events.tsv", stale));
    ASSERT_TRUE(file_is(dir, "music.tsv", stale));

    trace_enable(dir);
    trace_begin_run("SJ");
    trace_fn(&s_ow, "ow_fn");
    trace_draw("ow_draw", false, 7);
    trace_event("ow_kind", "ow_text");
    trace_music("ow_music", 1, 2, -1, -1, -1); // [DR-1.0.1 #377]
    EXPECT_FALSE(trace_finish());
    EXPECT_FALSE(file_exists(dir, "functions.tsv"));
    EXPECT_TRUE(file_is(dir, "rand.tsv", H_RAND "0\tdraw\tow_draw\t7\n"));
    EXPECT_TRUE(file_is(dir, "events.tsv", H_EVENTS "0\tow_kind\tow_text\n"));
    EXPECT_TRUE(file_is(dir, "music.tsv", H_MUSIC "0\tow_music\t1\t2\t\t\t\n")); // #377
#ifdef SJPORT_TRACE
    EXPECT_TRUE(file_is(dir, "presents.tsv", H_PRESENTS)); // [DR-1.0.1 #201] PT-3: written too
#endif
}

static TraceSite s_mw;

// [DR-1.0.1 #377] TF-5, in every build: a folder takes music.tsv's name: false, the others written.
UTEST(files, music_write_fails)
{
    char dir[512];
    char path[600];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "music_fails") != NULL);
    snprintf(path, sizeof path, "%s/music.tsv", dir);
    ASSERT_TRUE(host_make_dirs(path));
    ASSERT_FALSE(file_exists(dir, "music.tsv"));
    trace_enable(dir);
    trace_begin_run("SJ");
    trace_fn(&s_mw, "mw_fn");
    trace_music("play", 3, -1, -1, -1, -1);
    EXPECT_FALSE(trace_finish());
    EXPECT_FALSE(file_exists(dir, "music.tsv"));
    EXPECT_TRUE(file_is(dir, "functions.tsv", H_FUNCTIONS "0\tSJ\tmw_fn\t1\t1\n"));
    EXPECT_TRUE(file_is(dir, "rand.tsv", H_RAND));
    EXPECT_TRUE(file_is(dir, "events.tsv", H_EVENTS));
#ifdef SJPORT_TRACE
    EXPECT_TRUE(file_is(dir, "presents.tsv", H_PRESENTS));
#else
    EXPECT_FALSE(file_exists(dir, "presents.tsv"));
#endif
}

#ifdef SJPORT_TRACE
static TraceSite s_pw;

// [DR-1.0.1 #201] PT-3: a folder takes presents.tsv's name: false, the other three written.
UTEST(files, presents_write_fails)
{
    char dir[512];
    char path[600];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "presents_fails") != NULL);
    snprintf(path, sizeof path, "%s/presents.tsv", dir);
    ASSERT_TRUE(host_make_dirs(path));
    ASSERT_FALSE(file_exists(dir, "presents.tsv"));
    trace_enable(dir);
    trace_begin_run("SJ");
    trace_fn(&s_pw, "pw_fn");
    trace_present(1, 2, 3, 4);
    EXPECT_FALSE(trace_finish());
    EXPECT_FALSE(file_exists(dir, "presents.tsv"));
    EXPECT_TRUE(file_is(dir, "functions.tsv", H_FUNCTIONS "0\tSJ\tpw_fn\t1\t1\n"));
    EXPECT_TRUE(file_is(dir, "rand.tsv", H_RAND));
    EXPECT_TRUE(file_is(dir, "events.tsv", H_EVENTS));
}
#endif

// ------------------------------------------------------------------------------ 9. fail_alloc

enum { FA_SITES = 600, FA_DRAWS = 10000, FA_EVENTS = 3000, FA_MAX = 48 };
// [DR-1.0.1 #201] PT-4: presents.tsv's rows in the workload, past its initial capacity.
enum { FA_RECTS = 4000, FA_SHOTS = 500 };
// [DR-1.0.1 #377] TF-6: music.tsv's event rows, past twice its initial capacity.
enum { FA_MUSIC = 6000 };
static TraceSite fa_sites[FA_SITES];
static char fa_names[FA_SITES][8];
static const char fa_text40[] = "0123456789abcdefghijABCDEFGHIJ0123456789";

// A workload past every initial capacity of the text buffers and the order list; the registry
// passes its own once.
static void fa_workload(void)
{
    trace_begin_run("SJ");
    for (int i = 0; i < FA_SITES; i++) {
        trace_fn(&fa_sites[i], fa_names[i]);
    }
    for (int i = 0; i < FA_DRAWS; i++) {
        trace_draw("fa_draw", i % 3 == 0, i);
    }
    for (int i = 0; i < FA_EVENTS; i++) {
        trace_event("fa_ev", fa_text40);
    }
    for (int i = 0; i < FA_MUSIC; i++) { // [DR-1.0.1 #377]
        trace_music("event", i % 20, i, 128 + i % 128, i % 128, i % 100);
    }
#ifdef SJPORT_TRACE
    for (int i = 0; i < FA_RECTS; i++) {
        trace_present((int16_t)(i % 320), (int16_t)(i % 200), (int16_t)(i % 7), (int16_t)-i);
    }
    for (int i = 0; i < FA_SHOTS; i++) {
        trace_shot(fa_text40);
    }
#endif
}

// The workload's three files, composed here: functions, rand, events. [DR-1.0.1 #201] And
// presents (its header alone without SJPORT_TRACE, never compared there). [DR-1.0.1 #377] And
// music, the fifth text.
static void fa_compose(Text expected[5])
{
    static const char *const headers[5] = {H_FUNCTIONS, H_RAND, H_EVENTS, H_PRESENTS, H_MUSIC};
    for (int f = 0; f < 5; f++) {
        text_free(&expected[f]);
        text_add(&expected[f], headers[f], strlen(headers[f]));
    }
    char row[96];
    for (int i = 0; i < FA_SITES; i++) {
        int n = snprintf(row, sizeof row, "0\tSJ\t%s\t1\t%d\n", fa_names[i], i + 1);
        text_add(&expected[0], row, (size_t)n);
    }
    for (int i = 0; i < FA_DRAWS; i++) {
        int n = snprintf(row, sizeof row, "0\t%s\tfa_draw\t%d\n", i % 3 == 0 ? "seed" : "draw", i);
        text_add(&expected[1], row, (size_t)n);
    }
    for (int i = 0; i < FA_EVENTS; i++) {
        int n = snprintf(row, sizeof row, "0\tfa_ev\t%s\n", fa_text40);
        text_add(&expected[2], row, (size_t)n);
    }
    for (int i = 0; i < FA_MUSIC; i++) { // [DR-1.0.1 #377]
        int n = snprintf(row, sizeof row, "0\tevent\t%d\t%d\t%d\t%d\t%d\n", i % 20, i,
                         128 + i % 128, i % 128, i % 100);
        text_add(&expected[4], row, (size_t)n);
    }
#ifdef SJPORT_TRACE
    for (int i = 0; i < FA_RECTS; i++) {
        int n =
            snprintf(row, sizeof row, "0\trect\t%d\t%d\t%d\t%d\t\n", i % 320, i % 200, i % 7, -i);
        text_add(&expected[3], row, (size_t)n);
    }
    for (int i = 0; i < FA_SHOTS; i++) {
        int n = snprintf(row, sizeof row, "0\tshot\t\t\t\t\t%s\n", fa_text40);
        text_add(&expected[3], row, (size_t)n);
    }
#endif
}

UTEST(files, fail_alloc)
{
    for (int i = 0; i < FA_SITES; i++) {
        snprintf(fa_names[i], sizeof fa_names[i], "fa%03d", i);
    }
    // The expected files cross the initial capacities (CP_45 D-6: 256 entries, 64 KiB) twice over.
    static Text expected[5]; // static: an early ASSERT return leaks nothing; [DR-1.0.1 #377] 5
    fa_compose(expected);
    ASSERT_GT(expected[4].len, (size_t)(2 * 64 * 1024)); // [DR-1.0.1 #377]
#ifdef SJPORT_TRACE
    ASSERT_GT(expected[3].len, (size_t)(64 * 1024)); // [DR-1.0.1 #201]
#endif
    ASSERT_GT(FA_SITES, 2 * 256);
    ASSERT_GT(expected[0].len, strlen(H_FUNCTIONS));
    ASSERT_GT(expected[1].len, (size_t)(2 * 64 * 1024));
    ASSERT_GT(expected[2].len, (size_t)(2 * 64 * 1024));

    bool ok[FA_MAX + 1] = {false};
    char dirs[FA_MAX + 1][512];
    for (int n = 1; n <= FA_MAX; n++) {
        char name[16];
        snprintf(name, sizeof name, "fail_%d", n);
        ASSERT_TRUE(case_dir(dirs[n], sizeof dirs[n], name) != NULL);
        trace_test_fail_alloc(n);
        trace_enable(dirs[n]);
        fa_workload();
        ok[n] = trace_finish();
        trace_test_fail_alloc(0);
    }
    // The last run succeeded: a failed session never blocks the next one.
    ASSERT_TRUE(ok[FA_MAX]);
    // false, with no file, below some n0; true from n0 on, with exactly the expected files: a
    // failed session leaves no count behind in the next one.
    int n0 = 0;
    for (int n = 1; n <= FA_MAX; n++) {
        if (ok[n] && n0 == 0) {
            n0 = n;
        }
        if (n0 == 0) {
            EXPECT_TRUE(no_files(dirs[n]));
        } else {
            EXPECT_TRUE(ok[n]);
            EXPECT_TRUE(files_are_music(dirs[n], expected[0].bytes, expected[1].bytes,
                                        expected[2].bytes, expected[4].bytes,
                                        expected[3].bytes)); // [DR-1.0.1 #377]
        }
    }
    EXPECT_GE(n0, 8);
    for (int f = 0; f < 5; f++) {
        text_free(&expected[f]);
    }
}

// ------------------------------------------------------------------------------- 10. capacity

enum { CAP_SITES = 5000, CAP_DRAWS = 200000, CAP_EVENTS = 5000, CAP_TEXT = 300 };
static TraceSite cap_sites[CAP_SITES];
static char cap_names[CAP_SITES][64];

static void cap_event_text(int i, unsigned char *text)
{
    for (int j = 0; j < CAP_TEXT; j++) {
        text[j] = (unsigned char)(1 + (i * 7 + j) % 255);
    }
    text[CAP_TEXT] = 0;
}

UTEST(files, capacity)
{
    for (int i = 0; i < CAP_SITES; i++) {
        snprintf(cap_names[i], sizeof cap_names[i],
                 "capacity_function_with_a_long_name_for_growth_%04d", i);
    }
    // The expected files, composed here.
    static Text functions; // static: an early ASSERT return leaks nothing
    text_free(&functions);
    text_add(&functions, H_FUNCTIONS, strlen(H_FUNCTIONS));
    for (int i = 0; i < CAP_SITES; i++) {
        char row[128];
        int n = snprintf(row, sizeof row, "0\tSJ\t%s\t%d\t%d\n", cap_names[i], i % 7 + 1, i + 1);
        text_add(&functions, row, (size_t)n);
    }
    size_t rand_size = strlen(H_RAND);
    char rand_first[64] = "";
    char rand_last[64] = "";
    for (int i = 0; i < CAP_DRAWS; i++) {
        char row[64];
        int n = snprintf(row, sizeof row, "0\t%s\tcap_draw\t%d\n", i % 5 == 0 ? "seed" : "draw",
                         i - 100000);
        rand_size += (size_t)n;
        if (i == 0) {
            snprintf(rand_first, sizeof rand_first, "%s", row);
        }
        snprintf(rand_last, sizeof rand_last, "%s", row);
    }
    size_t events_size = strlen(H_EVENTS);
    static char event_first[1300];
    static char event_last[1300];
    for (int i = 0; i < CAP_EVENTS; i++) {
        unsigned char text[CAP_TEXT + 1];
        char escaped[4 * CAP_TEXT + 1];
        char row[1300];
        cap_event_text(i, text);
        test_escape(escaped, (const char *)text);
        int n = snprintf(row, sizeof row, "0\tcap_ev\t%s\n", escaped);
        events_size += (size_t)n;
        if (i == 0) {
            snprintf(event_first, sizeof event_first, "%s", row);
        }
        snprintf(event_last, sizeof event_last, "%s", row);
    }
    // Past four times every initial capacity (CP_45 D-6: 256 entries, 64 KiB).
    ASSERT_GT(CAP_SITES, 4 * 256);
    ASSERT_GT(functions.len, (size_t)(4 * 64 * 1024));
    ASSERT_GT(rand_size, (size_t)(4 * 64 * 1024));
    ASSERT_GT(events_size, (size_t)(4 * 64 * 1024));

    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "capacity") != NULL);
    trace_enable(dir);
    trace_begin_run("SJ");
    for (int i = 0; i < CAP_SITES; i++) {
        trace_fn(&cap_sites[i], cap_names[i]);
    }
    for (int i = 0; i < CAP_SITES; i++) {
        for (int c = 0; c < i % 7; c++) {
            trace_fn(&cap_sites[i], cap_names[i]);
        }
    }
    for (int i = 0; i < CAP_DRAWS; i++) {
        trace_draw("cap_draw", i % 5 == 0, i - 100000);
    }
    for (int i = 0; i < CAP_EVENTS; i++) {
        unsigned char text[CAP_TEXT + 1];
        cap_event_text(i, text);
        trace_event("cap_ev", (const char *)text);
    }
    ASSERT_TRUE(trace_finish());

    EXPECT_TRUE(file_equals(dir, "functions.tsv", functions.bytes, functions.len));
    text_free(&functions);
    char path[600];
    size_t size = 0;
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    char *data = host_load_file(path, &size);
    ASSERT_TRUE(data != NULL);
    EXPECT_EQ(size, rand_size);
    size_t first_at = strlen(H_RAND);
    size_t first_len = strlen(rand_first);
    size_t last_len = strlen(rand_last);
    EXPECT_TRUE(size == rand_size && memcmp(data, H_RAND, first_at) == 0 &&
                memcmp(data + first_at, rand_first, first_len) == 0 &&
                memcmp(data + size - last_len, rand_last, last_len) == 0);
    host_free(data);
    snprintf(path, sizeof path, "%s/events.tsv", dir);
    data = host_load_file(path, &size);
    ASSERT_TRUE(data != NULL);
    EXPECT_EQ(size, events_size);
    first_at = strlen(H_EVENTS);
    first_len = strlen(event_first);
    last_len = strlen(event_last);
    EXPECT_TRUE(size == events_size && memcmp(data, H_EVENTS, first_at) == 0 &&
                memcmp(data + first_at, event_first, first_len) == 0 &&
                memcmp(data + size - last_len, event_last, last_len) == 0);
    host_free(data);
}

// ------------------------------------------------------- 10b. [DR-1.0.1 #201] presents.tsv, hook

#ifdef SJPORT_TRACE
// TA-1.0.1.1 §4.7 as amended 2026-11-28 (#199, #201; coding plan CP_201 D-2, D-4, §4 rows PT-1 to
// PT-5 and EH-1 to EH-5). Trace builds only: without SJPORT_TRACE nothing of it exists.

UTEST(files, presents_rows)
{
    // PT-1: rect and shot rows in call order over two runs, the numbers' extremes, a shot name with
    // every escape, NULL and empty names.
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "presents_rows") != NULL);
    trace_enable(dir);
    trace_begin_run("SJ");
    trace_present(0, 0, 320, 200);
    trace_shot("a\tb\\c\xFF");
    trace_begin_run("SF3");
    trace_present(-32768, 32767, 1, 0);
    trace_shot(NULL);
    trace_shot("");
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(files_are4(dir, H_FUNCTIONS, H_RAND, H_EVENTS,
                           H_PRESENTS "0\trect\t0\t0\t320\t200\t\n"
                                      "0\tshot\t\t\t\t\ta\\tb\\\\c\\xFF\n"
                                      "1\trect\t-32768\t32767\t1\t0\t\n"
                                      "1\tshot\t\t\t\t\t\n"
                                      "1\tshot\t\t\t\t\t\n"));
}

UTEST(files, presents_outside_runs)
{
    // PT-2: no row before trace_enable, between it and the first run, or after trace_finish.
    char dir[512];
    trace_present(1, 1, 1, 1);
    trace_shot("before");
    ASSERT_TRUE(case_dir(dir, sizeof dir, "presents_outside") != NULL);
    trace_enable(dir);
    trace_present(2, 2, 2, 2);
    trace_shot("no_run");
    ASSERT_TRUE(trace_finish());
    trace_present(3, 3, 3, 3);
    trace_shot("after");
    ASSERT_FALSE(trace_finish());
    EXPECT_TRUE(files_are4(dir, H_FUNCTIONS, H_RAND, H_EVENTS, H_PRESENTS));
}

UTEST(files, presents_capacity)
{
    // PT-5: rect rows past four times the initial 64 KiB, whole, the last row asserted.
    enum { ROWS = 20000 };
    static Text expected; // static: an early ASSERT return leaks nothing
    text_free(&expected);
    text_add(&expected, H_PRESENTS, strlen(H_PRESENTS));
    char last[64] = "";
    for (int i = 0; i < ROWS; i++) {
        char row[64];
        int n = snprintf(row, sizeof row, "0\trect\t%d\t%d\t%d\t%d\t\n", -i, i, i % 321, 30000 - i);
        text_add(&expected, row, (size_t)n);
        snprintf(last, sizeof last, "%s", row);
    }
    ASSERT_GT(expected.len, (size_t)(4 * 64 * 1024));
    ASSERT_STREQ(last, "0\trect\t-19999\t19999\t97\t10001\t\n");
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "presents_capacity") != NULL);
    trace_enable(dir);
    trace_begin_run("SJ");
    for (int i = 0; i < ROWS; i++) {
        trace_present((int16_t)-i, (int16_t)i, (int16_t)(i % 321), (int16_t)(30000 - i));
    }
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(file_equals(dir, "presents.tsv", expected.bytes, expected.len));
    text_free(&expected);
}

// The hook's log: the names it was given, in order.
enum { EH_MAX = 8 };
static const char *eh_names[EH_MAX];
static int eh_calls;
static bool eh_finish_first; // EH-3: the first call ends the session

static void eh_hook(const char *function)
{
    if (eh_calls < EH_MAX) {
        eh_names[eh_calls] = function;
    }
    eh_calls++;
    if (eh_finish_first && eh_calls == 1) {
        (void)trace_finish();
    }
}

static void eh_reset(void)
{
    eh_calls = 0;
    eh_finish_first = false;
    for (int i = 0; i < EH_MAX; i++) {
        eh_names[i] = NULL;
    }
    trace_set_entry_hook(eh_hook);
}

static TraceSite s_eh_a, s_eh_b, s_eh_c, s_eh_d;

UTEST(files, hook_no_session)
{
    // EH-1: the hook is called outside any session, in call order.
    eh_reset();
    trace_fn(&s_eh_a, "eh_a");
    trace_fn(&s_eh_b, "eh_b");
    trace_set_entry_hook(NULL);
    ASSERT_EQ(eh_calls, 2);
    EXPECT_STREQ(eh_names[0], "eh_a");
    EXPECT_STREQ(eh_names[1], "eh_b");
}

UTEST(files, hook_in_run_and_failed)
{
    // EH-2: in a run each call reaches the hook and counts as without it; in a failed session the
    // hook is still called.
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "hook_run") != NULL);
    eh_reset();
    trace_enable(dir);
    trace_begin_run("SJ");
    trace_fn(&s_eh_c, "eh_c");
    trace_fn(&s_eh_d, "eh_d");
    trace_fn(&s_eh_c, "eh_c");
    ASSERT_TRUE(trace_finish());
    ASSERT_EQ(eh_calls, 3);
    EXPECT_STREQ(eh_names[2], "eh_c");
    EXPECT_TRUE(
        files_are(dir, H_FUNCTIONS "0\tSJ\teh_c\t2\t1\n0\tSJ\teh_d\t1\t2\n", H_RAND, H_EVENTS));
    ASSERT_TRUE(case_dir(dir, sizeof dir, "hook_failed") != NULL);
    trace_test_fail_alloc(1);
    trace_enable(dir); // the out_dir copy fails: the session has failed
    trace_test_fail_alloc(0);
    trace_begin_run("SJ");
    trace_fn(&s_eh_d, "eh_d");
    EXPECT_FALSE(trace_finish());
    trace_set_entry_hook(NULL);
    ASSERT_EQ(eh_calls, 4);
    EXPECT_STREQ(eh_names[3], "eh_d");
    EXPECT_TRUE(no_files(dir));
}

static TraceSite s_eh_caller;

UTEST(files, hook_finishes)
{
    // EH-3: a hook that ends the session at its first call: the entered function was counted.
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "hook_finishes") != NULL);
    eh_reset();
    eh_finish_first = true;
    trace_enable(dir);
    trace_begin_run("SJ");
    trace_fn(&s_eh_caller, "eh_caller");
    trace_set_entry_hook(NULL);
    ASSERT_EQ(eh_calls, 1);
    EXPECT_FALSE(trace_finish()); // already closed by the hook
    EXPECT_TRUE(files_are(dir, H_FUNCTIONS "0\tSJ\teh_caller\t1\t1\n", H_RAND, H_EVENTS));
}

UTEST(files, hook_null_and_cleared)
{
    // EH-4: a NULL site reaches no hook; a cleared hook is not called.
    eh_reset();
    trace_fn(NULL, "x");
    EXPECT_EQ(eh_calls, 0);
    trace_fn(&s_eh_a, "eh_a");
    EXPECT_EQ(eh_calls, 1);
    trace_set_entry_hook(NULL);
    trace_fn(&s_eh_a, "eh_a");
    EXPECT_EQ(eh_calls, 1);
}

static void eh_macro(void) { SJ_TRACE_FN(); }

UTEST(files, hook_macro)
{
    // EH-5: SJ_TRACE_FN gives the hook its function's __func__.
    eh_reset();
    eh_macro();
    trace_set_entry_hook(NULL);
    ASSERT_EQ(eh_calls, 1);
    EXPECT_STREQ(eh_names[0], "eh_macro");
}
#endif

// ---------------------------------------------------------------------------------- 11. macro

static int traced_probe_calls;

static void traced_probe(void)
{
    SJ_TRACE_FN();
    traced_probe_calls++;
}

static void traced_other(void)
{
    SJ_TRACE_FN();
    traced_probe();
}

UTEST(files, macro)
{
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "macro") != NULL);
    trace_enable(dir);
    trace_begin_run("SJ");
    traced_other();
    traced_probe();
    traced_probe();
    ASSERT_TRUE(trace_finish());
    ASSERT_EQ(traced_probe_calls, 3);
#ifdef SJPORT_TRACE
    EXPECT_TRUE(files_are(dir,
                          H_FUNCTIONS "0\tSJ\ttraced_other\t1\t1\n"
                                      "0\tSJ\ttraced_probe\t3\t2\n",
                          H_RAND, H_EVENTS));
#else
    // Without SJPORT_TRACE the macro costs nothing observable.
    EXPECT_TRUE(files_are(dir, H_FUNCTIONS, H_RAND, H_EVENTS));
#endif
}

// --------------------------------------------------------------------------- 12. traced_forms

static int16_t roller(BorlandRand *r) { return brand_rand(r); }

static void seeder(BorlandRand *r, uint16_t s) { brand_srand(r, s); }

// The first draws after srand(44C0h), from util.brand's srand vector (CP_41 §4, checked there
// against the static model and P0).
// ORACLE BEGIN srand_draws
static const int16_t srand_draws[3] = {128, 5813, 21195};
// ORACLE END

UTEST(files, traced_forms)
{
    enum { PAIRED = 1000 };
    static int16_t first5[5];
    static int16_t values[PAIRED];
    static int16_t last3[3];
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "forms") != NULL);
    trace_enable(dir);
    trace_begin_run("SJ");
    g_rand.seed = 777u;
    BorlandRand a = {0xDEADBEEFu};
    BorlandRand b = {0xDEADBEEFu};
    for (int i = 0; i < 5; i++) {
        int16_t va = roller(&a);
        int16_t vb = (brand_rand)(&b);
        ASSERT_EQ(va, vb);
        ASSERT_EQ(a.seed, b.seed);
        first5[i] = va;
    }
    // The traced srand keeps nothing of the high word.
    ASSERT_NE(a.seed >> 16, 0u);
    seeder(&a, 0x44C0u);
    (brand_srand)(&b, 0x44C0u);
    ASSERT_EQ(a.seed, 0x44C0u);
    ASSERT_EQ(b.seed, 0x44C0u);
    for (int i = 0; i < PAIRED; i++) {
        int16_t va = roller(&a);
        int16_t vb = (brand_rand)(&b);
        ASSERT_EQ(va, vb);
        values[i] = va;
    }
    EXPECT_EQ(values[0], srand_draws[0]);
    EXPECT_EQ(values[1], srand_draws[1]);
    EXPECT_EQ(values[2], srand_draws[2]);
    // A seed of 8000h or more: the row holds the 16-bit seed as it is, 65535 (a main seeds with
    // brand_time's low word, which has its top bit set half the time).
    seeder(&a, 0xFFFFu);
    (brand_srand)(&b, 0xFFFFu);
    ASSERT_EQ(a.seed, 0xFFFFu);
    ASSERT_EQ(b.seed, 0xFFFFu);
    for (int i = 0; i < 3; i++) {
        int16_t va = roller(&a);
        int16_t vb = (brand_rand)(&b);
        ASSERT_EQ(va, vb);
        last3[i] = va;
    }
    EXPECT_EQ(g_rand.seed, 777u);
    ASSERT_TRUE(trace_finish());

    static Text expected; // static: an early ASSERT return leaks nothing
    text_free(&expected);
    text_add(&expected, H_RAND, strlen(H_RAND));
#ifdef SJPORT_TRACE
    char row[64];
    for (int i = 0; i < 5; i++) {
        int n = snprintf(row, sizeof row, "0\tdraw\troller\t%d\n", first5[i]);
        text_add(&expected, row, (size_t)n);
    }
    static const char seed_44c0[] = "0\tseed\tseeder\t17600\n";
    text_add(&expected, seed_44c0, strlen(seed_44c0));
    for (int i = 0; i < PAIRED; i++) {
        int n = snprintf(row, sizeof row, "0\tdraw\troller\t%d\n", values[i]);
        text_add(&expected, row, (size_t)n);
    }
    static const char seed_ffff[] = "0\tseed\tseeder\t65535\n";
    text_add(&expected, seed_ffff, strlen(seed_ffff));
    for (int i = 0; i < 3; i++) {
        int n = snprintf(row, sizeof row, "0\tdraw\troller\t%d\n", last3[i]);
        text_add(&expected, row, (size_t)n);
    }
    ASSERT_GT(expected.len, (size_t)(1000 * 16));
#else
    (void)first5;
    (void)last3;
#endif
    EXPECT_TRUE(file_equals(dir, "rand.tsv", expected.bytes, expected.len));
    EXPECT_TRUE(file_is(dir, "functions.tsv", H_FUNCTIONS));
    EXPECT_TRUE(file_is(dir, "events.tsv", H_EVENTS));
    text_free(&expected);
}

// ------------------------------------------------------------------------- 13. tick_functions

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};
enum { KEY_TYPE = 6, F10_CODE = -0x44, HOT_CODE = 0x6B };

static TraceSite s_tick, s_pause, s_hot;
static uint32_t tick_calls;

static void tick_probe(void)
{
    tick_calls++;
    trace_fn(&s_tick, "tick_probe");
}

static void pause_probe(char *text, int16_t color, int16_t dx, int16_t dy)
{
    (void)text;
    (void)color;
    (void)dx;
    (void)dy;
    trace_fn(&s_pause, "pause_probe");
}

static void hot_probe(void) { trace_fn(&s_hot, "hot_probe"); }

static void put_record(int slot, int16_t type, int16_t code, uint16_t shift)
{
    INPUT_EVENT *ev = &g_input_queue[slot];
    memset(ev, 0, sizeof *ev);
    ev->type = type;
    ev->code = code;
    ev->shift = (int16_t)shift;
}

// Host up in virtual time from 0 with its queue empty, the BIOS state with Num Lock, engine/input's
// image and an empty ring, no shutdown handler, the pause probe, engine/tick's image (as
// tick.service's start()).
static bool start_virtual(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_test_observe(NULL, NULL);
    input_test_bios_init(0x20);
    input_reset();
    input_init();
    shutdown_init();
    tick_set_pause_box(pause_probe);
    tick_reset();
    return true;
}

UTEST(files, tick_functions)
{
    ASSERT_TRUE(start_virtual());
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "tick") != NULL);
    trace_enable(dir);
    trace_begin_run("SJ");
    hotkeys_set(NULL, -1, NULL);
    hotkeys_call_handler(); // no handler
    timer_set_tick_handler(tick_probe);
    static const int16_t keys[1] = {HOT_CODE};
    hotkeys_set(hot_probe, 1, keys);
    host_advance_to_ns(host_time_ns() + 25 * MS);
    put_record(9, KEY_TYPE, F10_CODE, 0);
    put_record(10, KEY_TYPE, HOT_CODE, 0);
    game_poll();
    ASSERT_TRUE(trace_finish());
    tick_set_pause_box(NULL);
    // 25 ms after the handler's restart at 1: two boundaries, three ticks to catch up.
    ASSERT_EQ(tick_calls, 3u);
#ifdef SJPORT_TRACE
    EXPECT_TRUE(files_are(dir,
                          H_FUNCTIONS "0\tSJ\thotkeys_set\t2\t1\n"
                                      "0\tSJ\thotkeys_call_handler\t2\t2\n"
                                      "0\tSJ\tgame_poll\t1\t3\n"
                                      "0\tSJ\ttick_probe\t3\t4\n"
                                      "0\tSJ\tpause_probe\t1\t5\n"
                                      "0\tSJ\thot_probe\t1\t6\n",
                          H_RAND, H_EVENTS));
#else
    EXPECT_TRUE(files_are(dir,
                          H_FUNCTIONS "0\tSJ\ttick_probe\t3\t1\n"
                                      "0\tSJ\tpause_probe\t1\t2\n"
                                      "0\tSJ\thot_probe\t1\t3\n",
                          H_RAND, H_EVENTS));
#endif
}

// -------------------------------------------------------------------------- 14. dispatch_runs

static TraceSite s_sj, s_sf3, s_reset, s_after;

static void reset_probe(void) { trace_fn(&s_reset, "reset_probe"); }

static void sj_e(void)
{
    trace_fn(&s_sj, "sj_probe");
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

static void sf3_e(int16_t start_mode)
{
    (void)start_mode;
    trace_fn(&s_sf3, "sf3_probe");
    ModuleRequest next = {.module = MODULE_OTC, .otc_our_type = 1, .otc_enemy_type = 6};
    proc_exec(&next);
}

// Ctrl+Shift+Esc in the ring, then game_poll: proc_exit(2).
static void otc_e(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    (void)our_type;
    (void)enemy_type;
    (void)refusal;
    put_record(3, KEY_TYPE, 0x1B, 7);
    game_poll();
}

UTEST(files, dispatch_runs)
{
    ASSERT_TRUE(app_start(true));
    host_use_virtual_time(&clock_1993, NULL, NULL);
    shutdown_init();
    proc_add_reset(reset_probe);
    char dir[512];
    ASSERT_TRUE(case_dir(dir, sizeof dir, "dispatch") != NULL);
    trace_enable(dir);
    static const ModuleEntries entries = {sj_e, sf3_e, otc_e};
    static const ModuleRequest first = {.module = MODULE_SJ};
    ASSERT_EQ(app_dispatch(&first, &entries), 2);
    trace_fn(&s_after, "after_probe");
    ASSERT_TRUE(trace_finish());
    // The first dispatch's reset falls before run 0; util_reset records no seed.
#ifdef SJPORT_TRACE
    EXPECT_TRUE(files_are(dir,
                          H_FUNCTIONS "0\tSJ\tsj_probe\t1\t1\n"
                                      "0\tSJ\treset_probe\t1\t2\n"
                                      "1\tSF3\tsf3_probe\t1\t1\n"
                                      "1\tSF3\treset_probe\t1\t2\n"
                                      "2\tOTC\tgame_poll\t1\t1\n"
                                      "2\tOTC\treset_probe\t1\t2\n"
                                      "2\tOTC\tafter_probe\t1\t3\n",
                          H_RAND, H_EVENTS));
#else
    EXPECT_TRUE(files_are(dir,
                          H_FUNCTIONS "0\tSJ\tsj_probe\t1\t1\n"
                                      "0\tSJ\treset_probe\t1\t2\n"
                                      "1\tSF3\tsf3_probe\t1\t1\n"
                                      "1\tSF3\treset_probe\t1\t2\n"
                                      "2\tOTC\treset_probe\t1\t1\n"
                                      "2\tOTC\tafter_probe\t1\t2\n",
                          H_RAND, H_EVENTS));
#endif
}

UTEST_STATE();

// app_dispatch's fatal paths show a box: SDL's dummy video driver keeps its text on stderr, which
// CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_trace_files: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
