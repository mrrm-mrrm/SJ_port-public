// [DR-1.0.1 #75] events.bus (TA-1.0.1 §4.9; TA-1.0.1.3 §4.5, §8, AD-10; coding plan CP_75 §4, D-6):
// the subscriber table, the emission, app's adapter and its subscription. The table is process
// state with no reset, so a test owns its process's table. This source is two builds:
// - events.bus (suite bus, plain): every case first calls bus_fixture(), which subscribes the same
//   five pairs in the same order. Re-subscribing is the duplicate rule, so the table stays five
//   whatever the case order or filter, and five stays under the capacity.
// - test_events_bus_exits (BUS_EXITS, suite bus_exit): each case is its own process, so its table
//   starts empty, and one CTest events.bus_<case> through tests/app/expect_exit.cmake. Every
//   capacity row lives here. A filter that names no case exits 0, so every case writes the marker
//   "<ID> ok" to stderr and its CTest requires it; a fatal row writes it before the fatal call,
//   and "returned" and exit 99 after it.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/events/events.h"

#ifdef BUS_EXITS
#include "app/app.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "host/host.h"
#endif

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

// ---------------------------------------------------------------------------- F-LOG: the record

enum { LOG_ROWS = 64, TEXT_BYTES = 48 };

typedef struct Row {
    void *ctx;
    DomainEventKind kind;
    char handler;
    bool text_null;
    char text[TEXT_BYTES];
} Row;

static Row g_log[LOG_ROWS];
static size_t g_log_count;

static void log_reset(void) { g_log_count = 0; }

// One row; the text is copied here, during the call. Rows past the capacity are only counted, so
// a case's row count still fails.
static void log_add(char handler, const DomainEvent *ev, void *ctx)
{
    size_t i = g_log_count++;
    if (i >= LOG_ROWS) {
        return;
    }
    g_log[i].handler = handler;
    g_log[i].ctx = ctx;
    g_log[i].kind = ev->kind;
    g_log[i].text_null = ev->text == NULL;
    snprintf(g_log[i].text, sizeof g_log[i].text, "%s", ev->text != NULL ? ev->text : "");
}

static void h_a(const DomainEvent *ev, void *ctx) { log_add('a', ev, ctx); }

static void h_b(const DomainEvent *ev, void *ctx) { log_add('b', ev, ctx); }

// text NULL expects a NULL text.
static bool row_is(size_t i, char handler, const void *ctx, DomainEventKind kind, const char *text)
{
    const Row *r = &g_log[i];
    bool same = r->handler == handler && r->ctx == ctx && r->kind == kind &&
                r->text_null == (text == NULL) && (text == NULL || strcmp(r->text, text) == 0);
    if (!same) {
        fprintf(stderr, "row %zu: handler %c ctx %p kind %d text '%s' (null %d)\n", i, r->handler,
                r->ctx, (int)r->kind, r->text, (int)r->text_null);
    }
    return same;
}

static void emit(DomainEventKind kind, const char *text)
{
    DomainEvent ev = {kind, text};
    events_emit(&ev);
}

#ifndef BUS_EXITS

// ---------------------------------------------------------------------- F-FIX: suite bus's table

static void h_c(const DomainEvent *ev, void *ctx) { log_add('c', ev, ctx); }

static char c1;
static char c2;

static const struct {
    DomainEventHandler fn;
    char handler;
    void *ctx;
} LOG5[5] = {{h_a, 'a', &c1}, {h_b, 'b', &c2}, {h_a, 'a', &c2}, {h_b, 'b', &c1}, {h_c, 'c', NULL}};

// The same five pairs in the same order: after the first case, every call is five duplicates.
static void bus_fixture(void)
{
    for (size_t i = 0; i < 5; i++) {
        events_subscribe(LOG5[i].fn, LOG5[i].ctx);
    }
    log_reset();
}

// Rows base to base + 4 are LOG5 with this kind and text.
static bool log5_at(size_t base, DomainEventKind kind, const char *text)
{
    bool same = true;
    for (size_t i = 0; i < 5; i++) {
        same = row_is(base + i, LOG5[i].handler, LOG5[i].ctx, kind, text) && same;
    }
    return same;
}

// The rows of one (handler, ctx) pair.
static int count_of(char handler, const void *ctx)
{
    int n = 0;
    for (size_t i = 0; i < g_log_count && i < LOG_ROWS; i++) {
        n += g_log[i].handler == handler && g_log[i].ctx == ctx ? 1 : 0;
    }
    return n;
}

// ------------------------------------------------------------------------------- DomainEvent

UTEST(bus, DEC_1_kind_values)
{
    bus_fixture();
    EXPECT_EQ((int)EV_TEXT_LINE, 0);
    EXPECT_EQ((int)EV_MESSAGE_BOX, 1);
    EXPECT_EQ((int)EV_LOG_BEGIN, 2);
    EXPECT_EQ((int)EV_LOG_APPEND, 3);
    EXPECT_EQ((int)EV_LOG_END, 4);
}

// --------------------------------------------------------------------------- events_subscribe

UTEST(bus, SUB_1_duplicate_keeps_its_slot)
{
    bus_fixture();
    for (size_t i = 5; i-- > 0;) {
        events_subscribe(LOG5[i].fn, LOG5[i].ctx);
    }
    emit(EV_TEXT_LINE, "x");
    ASSERT_EQ(g_log_count, (size_t)5);
    EXPECT_TRUE(log5_at(0, EV_TEXT_LINE, "x"));
}

UTEST(bus, SUB_2_same_fn_other_ctx)
{
    bus_fixture();
    emit(EV_TEXT_LINE, "x");
    ASSERT_EQ(g_log_count, (size_t)5);
    EXPECT_EQ(count_of('a', &c1), 1);
    EXPECT_EQ(count_of('a', &c2), 1);
}

UTEST(bus, SUB_3_same_ctx_other_fn)
{
    bus_fixture();
    emit(EV_TEXT_LINE, "x");
    ASSERT_EQ(g_log_count, (size_t)5);
    EXPECT_EQ(count_of('a', &c2), 1);
    EXPECT_EQ(count_of('b', &c2), 1);
}

UTEST(bus, SUB_4_ctx_null_is_a_value)
{
    bus_fixture();
    events_subscribe(h_c, NULL);
    emit(EV_TEXT_LINE, "x");
    ASSERT_EQ(g_log_count, (size_t)5);
    EXPECT_EQ(count_of('c', NULL), 1);
    EXPECT_TRUE(row_is(4, 'c', NULL, EV_TEXT_LINE, "x"));
}

UTEST(bus, SUB_5_fn_null_ignored)
{
    bus_fixture();
    events_subscribe(NULL, &c1);
    events_subscribe(NULL, NULL);
    emit(EV_TEXT_LINE, "x");
    ASSERT_EQ(g_log_count, (size_t)5);
    EXPECT_TRUE(log5_at(0, EV_TEXT_LINE, "x"));
}

// ------------------------------------------------------------------------------- events_emit

UTEST(bus, EMT_2_subscription_order)
{
    bus_fixture();
    emit(EV_MESSAGE_BOX, "order");
    ASSERT_EQ(g_log_count, (size_t)5);
    EXPECT_TRUE(log5_at(0, EV_MESSAGE_BOX, "order"));
}

UTEST(bus, EMT_3_once_per_emit)
{
    bus_fixture();
    emit(EV_TEXT_LINE, "one");
    emit(EV_TEXT_LINE, "two");
    ASSERT_EQ(g_log_count, (size_t)10);
    EXPECT_TRUE(log5_at(0, EV_TEXT_LINE, "one"));
    EXPECT_TRUE(log5_at(5, EV_TEXT_LINE, "two"));
}

UTEST(bus, EMT_4_every_kind)
{
    bus_fixture();
    static const DomainEventKind kinds[5] = {EV_TEXT_LINE, EV_MESSAGE_BOX, EV_LOG_BEGIN,
                                             EV_LOG_APPEND, EV_LOG_END};
    for (size_t k = 0; k < 5; k++) {
        log_reset();
        emit(kinds[k], "k");
        ASSERT_EQ(g_log_count, (size_t)5);
        EXPECT_TRUE(log5_at(0, kinds[k], "k"));
    }
}

UTEST(bus, EMT_5_null_and_empty_text)
{
    bus_fixture();
    emit(EV_TEXT_LINE, NULL);
    ASSERT_EQ(g_log_count, (size_t)5);
    EXPECT_TRUE(log5_at(0, EV_TEXT_LINE, NULL));
    log_reset();
    emit(EV_TEXT_LINE, "");
    ASSERT_EQ(g_log_count, (size_t)5);
    EXPECT_TRUE(log5_at(0, EV_TEXT_LINE, ""));
}

// A bus that kept the pointer would read freed memory on the second emit: ASan's report.
UTEST(bus, EMT_6_text_valid_only_during_call)
{
    bus_fixture();
    char *first = malloc(6);
    ASSERT_TRUE(first != NULL);
    memcpy(first, "first", 6);
    emit(EV_TEXT_LINE, first);
    free(first);
    char *second = malloc(7);
    ASSERT_TRUE(second != NULL);
    memcpy(second, "second", 7);
    emit(EV_TEXT_LINE, second);
    free(second);
    ASSERT_EQ(g_log_count, (size_t)10);
    EXPECT_TRUE(log5_at(0, EV_TEXT_LINE, "first"));
    EXPECT_TRUE(log5_at(5, EV_TEXT_LINE, "second"));
}

UTEST(bus, EMT_7_ev_not_kept)
{
    bus_fixture();
    DomainEvent ev = {EV_LOG_BEGIN, "begin"};
    events_emit(&ev);
    ev.kind = EV_LOG_END;
    ev.text = "end";
    events_emit(&ev);
    ASSERT_EQ(g_log_count, (size_t)10);
    EXPECT_TRUE(log5_at(0, EV_LOG_BEGIN, "begin"));
    EXPECT_TRUE(log5_at(5, EV_LOG_END, "end"));
}

UTEST(bus, EMT_8_ev_not_written)
{
    bus_fixture();
    static const char text[] = "kept";
    DomainEvent ev = {EV_LOG_APPEND, text};
    events_emit(&ev);
    ASSERT_EQ(g_log_count, (size_t)5);
    EXPECT_EQ((int)ev.kind, (int)EV_LOG_APPEND);
    EXPECT_TRUE(ev.text == text);
    EXPECT_STREQ(text, "kept");
}

UTEST(bus, EMT_9_ev_null)
{
    bus_fixture();
    events_emit(NULL);
    EXPECT_EQ(g_log_count, (size_t)0);
}

#else

// ----------------------------------------------------- suite bus_exit: one process for each case

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

// F-MARK. The marker proves the case ran to this point, whatever the exit code says.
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

// The fatal rows' host: a fatal's text reaches stderr through host's fallback under the dummy
// driver. 98 means a broken fixture.
static void exit_begin(void)
{
    if (!host_init(true)) {
        exit(98);
    }
}

// F-FILL.
static char g_ctx[9];

static void fill(int n)
{
    for (int i = 0; i < n; i++) {
        events_subscribe(h_a, &g_ctx[i]);
    }
}

// One emit from row base on: exactly n more rows, row i with &g_ctx[i], in order.
static bool once_at(size_t base, int n)
{
    emit(EV_TEXT_LINE, "x");
    if (g_log_count != base + (size_t)n) {
        fprintf(stderr, "%zu rows, expected %zu\n", g_log_count, base + (size_t)n);
        return false;
    }
    bool same = true;
    for (int i = 0; i < n; i++) {
        same = row_is(base + (size_t)i, 'a', &g_ctx[i], EV_TEXT_LINE, "x") && same;
    }
    return same;
}

static bool once(int n)
{
    log_reset();
    return once_at(0, n);
}

// --------------------------------------------------------------------------- events_subscribe

UTEST(bus_exit, SUB_6_first_slot)
{
    fill(1);
    ASSERT_TRUE(once(1));
    mark("SUB-6");
}

UTEST(bus_exit, SUB_7_eighth_fits)
{
    fill(8);
    ASSERT_TRUE(once(8));
    ASSERT_TRUE(once_at(8, 8));
    mark("SUB-7");
}

UTEST(bus_exit, SUB_8_ninth_new_pair)
{
    exit_begin();
    fill(8);
    ASSERT_TRUE(once(8));
    mark("SUB-8");
    events_subscribe(h_b, &g_ctx[8]);
    fatal_returned();
}

UTEST(bus_exit, SUB_9_ninth_held_fn)
{
    (void)utest_result;
    exit_begin();
    fill(8);
    mark("SUB-9");
    events_subscribe(h_a, &g_ctx[8]);
    fatal_returned();
}

UTEST(bus_exit, SUB_10_ninth_held_ctx)
{
    (void)utest_result;
    exit_begin();
    fill(8);
    mark("SUB-10");
    events_subscribe(h_b, &g_ctx[0]);
    fatal_returned();
}

UTEST(bus_exit, SUB_11_full_duplicate_of_first)
{
    fill(8);
    events_subscribe(h_a, &g_ctx[0]);
    ASSERT_TRUE(once(8));
    mark("SUB-11");
}

UTEST(bus_exit, SUB_12_full_duplicate_of_last)
{
    fill(8);
    events_subscribe(h_a, &g_ctx[7]);
    ASSERT_TRUE(once(8));
    mark("SUB-12");
}

UTEST(bus_exit, SUB_13_duplicates_take_no_slot)
{
    exit_begin();
    fill(7);
    events_subscribe(h_a, &g_ctx[0]);
    events_subscribe(h_a, &g_ctx[6]);
    events_subscribe(h_a, &g_ctx[7]);
    ASSERT_TRUE(once(8));
    mark("SUB-13");
    events_subscribe(h_b, &g_ctx[8]);
    fatal_returned();
}

UTEST(bus_exit, SUB_14_fn_null_takes_no_slot)
{
    fill(7);
    events_subscribe(NULL, &g_ctx[0]);
    events_subscribe(h_a, &g_ctx[7]);
    events_subscribe(NULL, &g_ctx[0]);
    ASSERT_TRUE(once(8));
    mark("SUB-14");
}

// ------------------------------------------------------------------------------- events_emit

UTEST(bus_exit, EMT_1_empty_table)
{
    emit(EV_TEXT_LINE, "x");
    emit(EV_MESSAGE_BOX, "x");
    emit(EV_LOG_BEGIN, "x");
    emit(EV_LOG_APPEND, "x");
    emit(EV_LOG_END, "x");
    EXPECT_EQ(g_log_count, (size_t)0);
    mark("EMT-1");
}

// ------------------------------------------------------------- F-TSV: the adapter and app_start

#define TSV_HEADER "run\tkind\ttext\n"

static char g_dir[600];

// app_start and the case's folder; the session is the case's to open.
static void adp_start(const char *leaf)
{
    if (!app_start(true)) {
        exit(98);
    }
    snprintf(g_dir, sizeof g_dir, "%s/%s", SCRATCH, leaf);
    if (!host_make_dirs(g_dir)) {
        exit(98);
    }
}

// app_start, the folder and a session inside its first run.
static void tsv_begin(const char *leaf)
{
    adp_start(leaf);
    trace_enable(g_dir);
    trace_begin_run("SJ");
}

// events.tsv is the header and exactly these rows.
static bool tsv_is(const char *rows)
{
    char path[700];
    char expected[1024];
    snprintf(path, sizeof path, "%s/events.tsv", g_dir);
    snprintf(expected, sizeof expected, TSV_HEADER "%s", rows);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    if (data == NULL) {
        fprintf(stderr, "%s: missing\n", path);
        return false;
    }
    bool same = size == strlen(expected) && memcmp(data, expected, size) == 0;
    if (!same) {
        fprintf(stderr, "--- got\n%.*s--- expected\n%s---\n", (int)size, data, expected);
    }
    host_free(data);
    return same;
}

static bool tsv_finish_is(const char *rows) { return trace_finish() && tsv_is(rows); }

UTEST(bus_exit, ADP_1_each_kinds_name)
{
    tsv_begin("ADP_1");
    emit(EV_TEXT_LINE, "first");
    emit(EV_MESSAGE_BOX, "second");
    emit(EV_LOG_BEGIN, "third");
    emit(EV_LOG_APPEND, "fourth");
    emit(EV_LOG_END, "fifth");
    ASSERT_TRUE(tsv_finish_is("0\ttext_line\tfirst\n"
                              "0\tmessage_box\tsecond\n"
                              "0\tlog_begin\tthird\n"
                              "0\tlog_append\tfourth\n"
                              "0\tlog_end\tfifth\n"));
    app_stop();
    mark("ADP-1");
}

UTEST(bus_exit, ADP_2_kind_outside_the_five)
{
    tsv_begin("ADP_2");
    // Out of range on purpose: the adapter's default.
    // NOLINTBEGIN(clang-analyzer-optin.core.EnumCastOutOfRange)
    emit(EV_LOG_END, "last valid");
    emit((DomainEventKind)5, "five");
    emit((DomainEventKind)-1, "minus one");
    emit(EV_TEXT_LINE, "first valid");
    // NOLINTEND(clang-analyzer-optin.core.EnumCastOutOfRange)
    ASSERT_TRUE(tsv_finish_is("0\tlog_end\tlast valid\n"
                              "0\ttext_line\tfirst valid\n"));
    app_stop();
    mark("ADP-2");
}

UTEST(bus_exit, ADP_3_null_and_empty_text)
{
    tsv_begin("ADP_3");
    emit(EV_LOG_END, NULL);
    emit(EV_TEXT_LINE, "");
    ASSERT_TRUE(tsv_finish_is("0\tlog_end\t\n"
                              "0\ttext_line\t\n"));
    app_stop();
    mark("ADP-3");
}

UTEST(bus_exit, ADP_4_text_passed_unchanged)
{
    tsv_begin("ADP_4");
    emit(EV_MESSAGE_BOX, "a\tb\nc\rd\\e\x7F\x80\xFF");
    ASSERT_TRUE(tsv_finish_is("0\tmessage_box\ta\\tb\\nc\\rd\\\\e\\x7F\\x80\\xFF\n"));
    app_stop();
    mark("ADP-4");
}

UTEST(bus_exit, ADP_5_text_valid_only_during_call)
{
    tsv_begin("ADP_5");
    char *text = malloc(6);
    ASSERT_TRUE(text != NULL);
    memcpy(text, "heap!", 6);
    emit(EV_TEXT_LINE, text);
    free(text);
    ASSERT_TRUE(tsv_finish_is("0\ttext_line\theap!\n"));
    app_stop();
    mark("ADP-5");
}

UTEST(bus_exit, ADP_6_outside_a_run)
{
    adp_start("ADP_6");
    emit(EV_TEXT_LINE, "before the session");
    trace_enable(g_dir);
    emit(EV_TEXT_LINE, "before the run");
    trace_begin_run("SJ");
    emit(EV_TEXT_LINE, "inside");
    ASSERT_TRUE(trace_finish());
    emit(EV_TEXT_LINE, "after the session");
    ASSERT_FALSE(trace_finish());
    ASSERT_TRUE(tsv_is("0\ttext_line\tinside\n"));
    app_stop();
    mark("ADP-6");
}

UTEST(bus_exit, ADP_7_app_start_twice)
{
    adp_start("ADP_7");
    app_stop();
    ASSERT_TRUE(app_start(true));
    trace_enable(g_dir);
    trace_begin_run("SJ");
    emit(EV_TEXT_LINE, "once");
    ASSERT_TRUE(tsv_finish_is("0\ttext_line\tonce\n"));
    app_stop();
    mark("ADP-7");
}

UTEST(bus_exit, ADP_8_capacity_with_the_adapter)
{
    (void)utest_result;
    if (!app_start(true)) {
        exit(98);
    }
    fill(7);
    mark("ADP-8");
    events_subscribe(h_a, &g_ctx[7]);
    fatal_returned();
}

static void adp9_sj(void)
{
    emit(EV_TEXT_LINE, "sj");
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

static void adp9_sf3(int16_t start_mode)
{
    (void)start_mode;
    emit(EV_TEXT_LINE, "sf3");
    ModuleRequest next = {.module = MODULE_OTC};
    proc_exec(&next);
}

static void adp9_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    (void)our_type;
    (void)enemy_type;
    (void)refusal;
    emit(EV_TEXT_LINE, "otc");
    proc_exit(0);
}

UTEST(bus_exit, ADP_9_resets_and_switches)
{
    adp_start("ADP_9");
    events_subscribe(h_a, &g_ctx[0]);
    trace_enable(g_dir);
    log_reset();
    static const ModuleEntries entries = {adp9_sj, adp9_sf3, adp9_otc};
    static const ModuleRequest first = {.module = MODULE_SJ};
    ASSERT_EQ(app_dispatch(&first, &entries), 0);
    ASSERT_TRUE(tsv_finish_is("0\ttext_line\tsj\n"
                              "1\ttext_line\tsf3\n"
                              "2\ttext_line\totc\n"));
    ASSERT_EQ(g_log_count, (size_t)3);
    EXPECT_TRUE(row_is(0, 'a', &g_ctx[0], EV_TEXT_LINE, "sj"));
    EXPECT_TRUE(row_is(1, 'a', &g_ctx[0], EV_TEXT_LINE, "sf3"));
    EXPECT_TRUE(row_is(2, 'a', &g_ctx[0], EV_TEXT_LINE, "otc"));
    app_stop();
    mark("ADP-9");
}

#endif

UTEST_STATE();

// A broken bus's fatal shows a box, which SDL's dummy video driver keeps on stderr: main refuses
// to run without it (CTest sets it).
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_events_bus: run with SDL_VIDEO_DRIVER=dummy, so that no real message "
                        "box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
