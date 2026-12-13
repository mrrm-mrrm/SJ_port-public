// [DR-1.0.1 #27] [DR-1.0.1 #34] [DR-1.0.1 #45] Module engine/trace (TA-1.0.1.1 §4.7, AD-10,
// AD-16). #34 gives trace_log; #45 SJ_TRACE_FN's sites and the trace files with the rules §4.7
// clarifies (coding plan CP_45 D-1 to D-6): the session and its runs, the process's name registry,
// the run's order of first calls, the three text buffers with their exact bytes, trace_finish and
// the allocation failure path. Port-only code: the original has no trace.
// [DR-1.0.1 #201] TA-1.0.1.1 §4.7 as amended 2026-11-28 (#199, #201; coding plan CP_201 D-1, D-2,
// D-4): presents.tsv as the fourth file with its rect and shot rows, and the replay's entry hook,
// both only with SJPORT_TRACE.
// [DR-1.0.1 #377] TA-1.0.1.12 §4.8 (coding plan CP_377 D-1): music.tsv and its rows, in every
// build, written and failing with the other files.
#include "engine/trace/trace.h"
#include "trace_internal.h"

#include "host/host.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #34] host has no va_list form, so the line is formatted here, into a local buffer:
// longer lines are cut (debug-only output).
void trace_log(const char *fmt, ...)
{
#ifndef NDEBUG
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    // Bounded by sizeof line; the analyzer asks for Annex K's vsnprintf_s, which is not portable C
    // (TA-1.0.1 AD-24).
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    int n = vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (n < 0) {
        return;
    }
    host_log("%s", line);
#else
    (void)fmt;
#endif
}

// [DR-1.0.1 #45] Every buffer call below is bounded; the analyzer asks for Annex K's _s functions,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #45] D-6: the initial capacities, each doubled as it fills: entries of the registry
// and of the order list, bytes of each text buffer.
#define TRACE_SLOTS_INITIAL ((size_t)256)
#define TRACE_ORDER_INITIAL ((size_t)256)
#define TRACE_TEXT_INITIAL ((size_t)64 * 1024)

// [DR-1.0.1 #45] D-3: one recorded name. calls and first are the current run's (first: the 1-based
// rank of its first call, 0 while not called in the run).
typedef struct TraceSlot {
    const char *name;
    uint64_t calls;
    int32_t first;
} TraceSlot;

// [DR-1.0.1 #45] D-6: a growing text buffer; len bytes used of cap.
typedef struct TraceText {
    char *bytes;
    size_t len, cap;
} TraceText;

// [DR-1.0.1 #45] D-4: the three files, their names in out_dir and their header lines.
// [DR-1.0.1 #201] D-1, D-2: presents.tsv the fourth, only with SJPORT_TRACE.
// [DR-1.0.1 #377] CP_377 D-1: music.tsv after events.tsv, in every build.
enum {
    TRACE_FUNCTIONS,
    TRACE_RAND,
    TRACE_EVENTS,
    TRACE_MUSIC, // [DR-1.0.1 #377]
#ifdef SJPORT_TRACE
    TRACE_PRESENTS,
#endif
    TRACE_FILES
};
static const char *const trace_file_names[TRACE_FILES] = {
    "functions.tsv", "rand.tsv", "events.tsv", "music.tsv",
#ifdef SJPORT_TRACE
    "presents.tsv",
#endif
};
static const char *const trace_headers[TRACE_FILES] = {
    "run\tmodule\tfunction\tcalls\tfirst\n",
    "run\tkind\tfunction\tvalue\n",
    "run\tkind\ttext\n",
    "run\tkind\tnumber\ttick\tstatus\tdata1\tdata2\n", // [DR-1.0.1 #377]
#ifdef SJPORT_TRACE
    "run\tkind\tx\ty\tw\th\tname\n",
#endif
};

// [DR-1.0.1 #45] D-6: the test countdown (engine/trace/trace_test.h).
int trace_fail_countdown;

// [DR-1.0.1 #45] D-2, D-3: the registry of names, for the whole process (sites are static and keep
// their slot + 1).
static TraceSlot *trace_slots;
static size_t trace_slot_count, trace_slot_cap;

// [DR-1.0.1 #45] D-2: the session. trace_run is -1 until its first trace_begin_run; trace_module
// is the run's module, by pointer; trace_order holds the run's slots in order of first call.
static bool trace_open, trace_failed;
static int32_t trace_run = -1;
static const char *trace_module;
static char *trace_out_dir;
static int32_t *trace_order;
static size_t trace_order_count, trace_order_cap;
static TraceText trace_texts[TRACE_FILES];

#ifdef SJPORT_TRACE
// [DR-1.0.1 #201] D-4: the replay's entry hook, kept for the process (no session touches it).
static void (*trace_entry_hook)(const char *function);
#endif

// ---------------------------------------------------------------------------------- memory

// [DR-1.0.1 #45] D-6: the one growth helper. Returns block grown to hold at least need elements of
// elem bytes, its capacity starting at initial and doubling, with *cap updated; block itself when
// it already holds them. NULL, with block and *cap unchanged, when the memory cannot be had. Each
// realloc (a malloc when block is NULL) counts the test countdown down, and the one it reaches
// fails. need is never 0, so NULL means a failure.
static void *trace_grow(void *block, size_t *cap, size_t need, size_t initial, size_t elem)
{
    if (need <= *cap) {
        return block;
    }
    size_t n = *cap > 0 ? *cap : initial;
    while (n < need) {
        if (n > SIZE_MAX / 2) {
            return NULL;
        }
        n *= 2;
    }
    if (n > SIZE_MAX / elem) {
        return NULL;
    }
    if (trace_fail_countdown > 0) {
        trace_fail_countdown--;
        if (trace_fail_countdown == 0) {
            return NULL;
        }
    }
    void *p = realloc(block, n * elem);
    if (p != NULL) {
        *cap = n;
    }
    return p;
}

// [DR-1.0.1 #45] D-6: an exact-size block of n bytes (the out_dir copy, the paths), or NULL.
static char *trace_alloc_exact(size_t n)
{
    size_t cap = 0;
    return trace_grow(NULL, &cap, n, n, 1);
}

// ---------------------------------------------------------------------------- the text bytes

// [DR-1.0.1 #45] D-6: room for n more bytes in t; false, with the session failed, when it cannot
// be had.
static bool trace_room(TraceText *t, size_t n)
{
    if (trace_failed) {
        return false;
    }
    char *p = n <= SIZE_MAX - t->len
                  ? trace_grow(t->bytes, &t->cap, t->len + n, TRACE_TEXT_INITIAL, 1)
                  : NULL;
    if (p == NULL) {
        trace_failed = true;
        return false;
    }
    t->bytes = p;
    return true;
}

// [DR-1.0.1 #45] n bytes as they are.
static void trace_put(TraceText *t, const char *s, size_t n)
{
    if (trace_room(t, n)) {
        memcpy(t->bytes + t->len, s, n);
        t->len += n;
    }
}

static void trace_put_char(TraceText *t, char c) { trace_put(t, &c, 1); }

// [DR-1.0.1 #45] D-4: a decimal integer, unpadded, '-' before a negative one. The magnitude is
// formed in unsigned arithmetic, so INT64_MIN's needs no signed negation.
static void trace_put_u64(TraceText *t, uint64_t v)
{
    char digits[20];
    size_t n = 0;
    do {
        digits[sizeof digits - 1 - n] = (char)('0' + (int)(v % 10u));
        v /= 10u;
        n++;
    } while (v != 0u);
    trace_put(t, digits + sizeof digits - n, n);
}

static void trace_put_i64(TraceText *t, int64_t v)
{
    if (v < 0) {
        trace_put_char(t, '-');
        trace_put_u64(t, (uint64_t)0 - (uint64_t)v);
    } else {
        trace_put_u64(t, (uint64_t)v);
    }
}

// [DR-1.0.1 #45] D-4: a text field. NULL is empty; bytes 20h-7Eh other than '\' as they are; '\',
// tab, LF and CR as \\, \t, \n and \r; every other byte, read as unsigned char, as \x and two
// upper-case hex digits. At most four bytes per byte, so the room is taken once.
static void trace_put_text(TraceText *t, const char *s)
{
    if (s == NULL || trace_failed) {
        return;
    }
    size_t n = strlen(s);
    if (n > SIZE_MAX / 4u) {
        trace_failed = true;
        return;
    }
    if (!trace_room(t, 4u * n)) {
        return;
    }
    static const char hex[] = "0123456789ABCDEF";
    char *out = t->bytes + t->len;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 0x20u && c <= 0x7Eu && c != '\\') {
            *out++ = (char)c;
            continue;
        }
        *out++ = '\\';
        switch (c) {
        case '\\':
            *out++ = '\\';
            break;
        case '\t':
            *out++ = 't';
            break;
        case '\n':
            *out++ = 'n';
            break;
        case '\r':
            *out++ = 'r';
            break;
        default:
            *out++ = 'x';
            *out++ = hex[c >> 4];
            *out++ = hex[c & 0x0Fu];
            break;
        }
    }
    t->len = (size_t)(out - t->bytes);
}

// ------------------------------------------------------------------------------- the session

// [DR-1.0.1 #45] D-2: inside a run of an open session that has not failed.
static bool trace_recording(void) { return trace_open && !trace_failed && trace_run >= 0; }

// [DR-1.0.1 #45] D-3: the run's slots back to "not called" and the order list empty.
static void trace_clear_order(void)
{
    for (size_t i = 0; i < trace_order_count; i++) {
        trace_slots[trace_order[i]].calls = 0;
        trace_slots[trace_order[i]].first = 0;
    }
    trace_order_count = 0;
}

// [DR-1.0.1 #45] D-3: closes the run: a functions.tsv row `run module name calls first` per
// function it called, in order of first call (so by first ascending), then its counts cleared. A
// run with no call writes no row.
static void trace_close_run(void)
{
    TraceText *t = &trace_texts[TRACE_FUNCTIONS];
    for (size_t i = 0; i < trace_order_count; i++) {
        const TraceSlot *s = &trace_slots[trace_order[i]];
        trace_put_i64(t, trace_run);
        trace_put_char(t, '\t');
        trace_put_text(t, trace_module);
        trace_put_char(t, '\t');
        trace_put_text(t, s->name);
        trace_put_char(t, '\t');
        trace_put_u64(t, s->calls);
        trace_put_char(t, '\t');
        trace_put_i64(t, s->first);
        trace_put_char(t, '\n');
    }
    trace_clear_order();
}

// [DR-1.0.1 #45] D-2, D-5: frees everything the session holds and closes it, writing nothing. The
// registry and the sites' indices stay.
static void trace_drop_session(void)
{
    trace_clear_order();
    free(trace_order);
    trace_order = NULL;
    trace_order_cap = 0;
    for (int f = 0; f < TRACE_FILES; f++) {
        free(trace_texts[f].bytes);
        trace_texts[f].bytes = NULL;
        trace_texts[f].len = 0;
        trace_texts[f].cap = 0;
    }
    free(trace_out_dir);
    trace_out_dir = NULL;
    trace_open = false;
    trace_failed = false;
    trace_run = -1;
    trace_module = NULL;
}

// [DR-1.0.1 #45] D-3: name's slot (NULL as ""), looked up with strcmp or appended; -1 when the
// registry cannot grow.
static int32_t trace_slot_of(const char *name)
{
    const char *key = name != NULL ? name : "";
    for (size_t i = 0; i < trace_slot_count; i++) {
        if (strcmp(trace_slots[i].name, key) == 0) {
            return (int32_t)i;
        }
    }
    if (trace_slot_count >= (size_t)INT32_MAX - 1u) {
        return -1;
    }
    TraceSlot *p = trace_grow(trace_slots, &trace_slot_cap, trace_slot_count + 1,
                              TRACE_SLOTS_INITIAL, sizeof *p);
    if (p == NULL) {
        return -1;
    }
    trace_slots = p;
    trace_slots[trace_slot_count].name = key;
    trace_slots[trace_slot_count].calls = 0;
    trace_slots[trace_slot_count].first = 0;
    return (int32_t)trace_slot_count++;
}

// [DR-1.0.1 #45] D-2: a session before its first run, its headers in place; a failed allocation
// fails it.
void trace_enable(const char *out_dir)
{
    if (out_dir == NULL) {
        return;
    }
    trace_drop_session();
    trace_open = true;
    size_t n = strlen(out_dir) + 1;
    trace_out_dir = trace_alloc_exact(n);
    if (trace_out_dir == NULL) {
        trace_failed = true;
        return;
    }
    memcpy(trace_out_dir, out_dir, n);
    for (int f = 0; f < TRACE_FILES; f++) {
        trace_put(&trace_texts[f], trace_headers[f], strlen(trace_headers[f]));
    }
}

// [DR-1.0.1 #45] D-2: the current run closed, the next started (run + 1) with its module.
void trace_begin_run(const char *module)
{
    if (!trace_open || trace_failed) {
        return;
    }
    trace_close_run();
    trace_run++;
    trace_module = module;
}

// [DR-1.0.1 #45] D-3: at the site's first recorded call its slot (index stays 0 when the registry
// cannot grow, and the session fails); at the slot's first call in the run, the next rank; then
// one more call. [DR-1.0.1 #201] D-4: trace_fn's counting, its early returns kept here so that a
// failure still reaches the hook.
static void trace_count(TraceSite *site, const char *name)
{
    if (!trace_recording()) {
        return;
    }
    if (site->index <= 0) {
        int32_t slot = trace_slot_of(name);
        if (slot < 0) {
            trace_failed = true;
            return;
        }
        site->index = slot + 1;
    }
    int32_t slot = site->index - 1;
    TraceSlot *s = &trace_slots[slot];
    if (s->first == 0) {
        int32_t *p = trace_grow(trace_order, &trace_order_cap, trace_order_count + 1,
                                TRACE_ORDER_INITIAL, sizeof *p);
        if (p == NULL) {
            trace_failed = true;
            return;
        }
        trace_order = p;
        trace_order[trace_order_count++] = slot;
        s->first = (int32_t)trace_order_count;
    }
    s->calls++;
}

// [DR-1.0.1 #45] [DR-1.0.1 #201] D-4: a NULL site does nothing at all; otherwise the call counted
// when recording, then, with SJPORT_TRACE and a hook set, the hook called with name, so a hook that
// finishes the session leaves the entered function counted.
void trace_fn(TraceSite *site, const char *name)
{
    if (site == NULL) {
        return;
    }
    trace_count(site, name);
#ifdef SJPORT_TRACE
    if (trace_entry_hook != NULL) {
        trace_entry_hook(name);
    }
#endif
}

// [DR-1.0.1 #45] D-4: `run seed|draw function value` in call order.
void trace_draw(const char *function, bool seed, int32_t value)
{
    if (!trace_recording()) {
        return;
    }
    TraceText *t = &trace_texts[TRACE_RAND];
    trace_put_i64(t, trace_run);
    trace_put_char(t, '\t');
    trace_put_text(t, seed ? "seed" : "draw");
    trace_put_char(t, '\t');
    trace_put_text(t, function);
    trace_put_char(t, '\t');
    trace_put_i64(t, value);
    trace_put_char(t, '\n');
}

// [DR-1.0.1 #45] D-4: `run kind text` in call order.
void trace_event(const char *kind, const char *text)
{
    if (!trace_recording()) {
        return;
    }
    TraceText *t = &trace_texts[TRACE_EVENTS];
    trace_put_i64(t, trace_run);
    trace_put_char(t, '\t');
    trace_put_text(t, kind);
    trace_put_char(t, '\t');
    trace_put_text(t, text);
    trace_put_char(t, '\n');
}

// [DR-1.0.1 #377] CP_377 D-1: `run kind number tick status data1 data2` in call order, inside a
// run; a negative number is an empty field (-1 and INT_MIN alike).
void trace_music(const char *kind, int number, int tick, int status, int data1, int data2)
{
    if (!trace_recording()) {
        return;
    }
    TraceText *t = &trace_texts[TRACE_MUSIC];
    trace_put_i64(t, trace_run);
    trace_put_char(t, '\t');
    trace_put_text(t, kind);
    const int numbers[5] = {number, tick, status, data1, data2};
    for (int i = 0; i < 5; i++) {
        trace_put_char(t, '\t');
        if (numbers[i] >= 0) {
            trace_put_i64(t, numbers[i]);
        }
    }
    trace_put_char(t, '\n');
}

#ifdef SJPORT_TRACE
// [DR-1.0.1 #201] D-2: `run rect x y w h ` (the name empty) in call order, inside a run.
void trace_present(int16_t x, int16_t y, int16_t w, int16_t h)
{
    if (!trace_recording()) {
        return;
    }
    TraceText *t = &trace_texts[TRACE_PRESENTS];
    trace_put_i64(t, trace_run);
    trace_put_char(t, '\t');
    trace_put_text(t, "rect");
    const int16_t numbers[4] = {x, y, w, h};
    for (int i = 0; i < 4; i++) {
        trace_put_char(t, '\t');
        trace_put_i64(t, numbers[i]);
    }
    trace_put(t, "\t\n", 2);
}

// [DR-1.0.1 #201] D-2: `run shot     name` (the four numbers empty) in call order, inside a run; a
// shot before the first entry writes none.
void trace_shot(const char *name)
{
    if (!trace_recording()) {
        return;
    }
    TraceText *t = &trace_texts[TRACE_PRESENTS];
    trace_put_i64(t, trace_run);
    trace_put_char(t, '\t');
    trace_put_text(t, "shot");
    trace_put(t, "\t\t\t\t\t", 5);
    trace_put_text(t, name);
    trace_put_char(t, '\n');
}

// [DR-1.0.1 #201] D-4.
void trace_set_entry_hook(void (*hook)(const char *function)) { trace_entry_hook = hook; }
#endif

// [DR-1.0.1 #45] D-5: the open run closed and the three paths built before any file is written;
// then each file written whole (all three attempted); then everything freed. A failed session
// writes nothing. [DR-1.0.1 #201] D-2: TRACE_FILES paths and writes (four with SJPORT_TRACE).
// [DR-1.0.1 #377] CP_377 D-1: music.tsv among them, so four, five with SJPORT_TRACE.
bool trace_finish(void)
{
    if (!trace_open) {
        return false;
    }
    char *paths[TRACE_FILES] = {NULL};
    bool ok = !trace_failed;
    if (ok) {
        trace_close_run();
        ok = !trace_failed;
    }
    for (int f = 0; ok && f < TRACE_FILES; f++) {
        size_t dir = strlen(trace_out_dir);
        size_t name = strlen(trace_file_names[f]);
        paths[f] = trace_alloc_exact(dir + 1 + name + 1);
        if (paths[f] == NULL) {
            ok = false;
            break;
        }
        memcpy(paths[f], trace_out_dir, dir);
        paths[f][dir] = '/';
        memcpy(paths[f] + dir + 1, trace_file_names[f], name + 1);
    }
    if (ok) {
        for (int f = 0; f < TRACE_FILES; f++) {
            ok = host_save_file(paths[f], trace_texts[f].bytes, trace_texts[f].len) && ok;
        }
    }
    for (int f = 0; f < TRACE_FILES; f++) {
        free(paths[f]);
    }
    trace_drop_session();
    return ok;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
