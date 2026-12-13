// [DR-1.0.1 #27] [DR-1.0.1 #34] [DR-1.0.1 #45] Public header of module engine/trace: SJ_TRACE_FN
// and the function trace (TA-1.0.1 §3, §4.11), and the logging macro every module may use
// (TA-1.0.1.1 §4.7, AD-10, AD-16). #34 gives SJ_LOG and trace_log; #45 the rest of §4.7's block as
// written, with the session, run, byte and failure rules §4.7 clarifies (coding plan CP_45 D-1 to
// D-6). Recording happens only in a replay, which calls trace_enable and trace_finish.
// [DR-1.0.1 #201] presents.tsv, trace_present, trace_shot and the entry hook, with SJPORT_TRACE
// only (coding plan CP_201 D-1, D-2, D-4).
// [DR-1.0.1 #377] music.tsv and trace_music, in every build (TA-1.0.1.12 §4.8; CP_377 D-1).
#ifndef SJ_ENGINE_TRACE_TRACE_H
#define SJ_ENGINE_TRACE_TRACE_H

#include <stdbool.h>
#include <stdint.h>

// [DR-1.0.1 #45] A function's trace site: index is 0 until its first recorded call, then its name's
// slot + 1 for the rest of the process.
typedef struct TraceSite {
    int32_t index;
} TraceSite;

// [DR-1.0.1 #45] The first statement of every game-logic function (TA-1.0.1 §4.1): one static site
// per function, so a call costs an index lookup (AD-16). Nothing unless the build defines
// SJPORT_TRACE.
#ifdef SJPORT_TRACE
#define SJ_TRACE_FN()                                                                              \
    do {                                                                                           \
        static TraceSite sj_trace_site_;                                                           \
        trace_fn(&sj_trace_site_, __func__);                                                       \
    } while (0)
#else
#define SJ_TRACE_FN() ((void)0)
#endif

// [DR-1.0.1 #34] Under NDEBUG the arguments vanish: a value computed only for SJ_LOG is then an
// unused variable.
#ifndef NDEBUG
#define SJ_LOG(...) trace_log(__VA_ARGS__)
#else
#define SJ_LOG(...) ((void)0)
#endif

// [DR-1.0.1 #45] Counts one call of the function name at site. A NULL site, or a call outside a
// run of an open session, does nothing (site->index stays as it is). At the site's first recorded
// call its name (NULL as "") is looked up once among the names the process has recorded, so sites
// with one name share one row of functions.tsv. name is kept by pointer: it must live as long as
// the process (__func__, a literal). [DR-1.0.1 #201] With SJPORT_TRACE and an entry hook set, a
// non-NULL site then calls the hook with name, recording or not.
void trace_fn(TraceSite *site, const char *name);

// [DR-1.0.1 #34] A printf-style debug log line through host_log; nothing under NDEBUG.
void trace_log(const char *fmt, ...);

// [DR-1.0.1 #45] Opens a session that writes its files into out_dir (the replay's --out), before
// its first run. NULL does nothing. Any open session is dropped first: its rows are freed and
// nothing is written. out_dir is copied.
void trace_enable(const char *out_dir);

// [DR-1.0.1 #45] Starts the session's next run (0 for the first), after closing the current one
// into functions.tsv's rows. module ("SJ", "SF3", "OTC": app_dispatch) is kept by pointer for the
// run. Nothing without an open session, or after an allocation failed in it.
void trace_begin_run(const char *module);

// [DR-1.0.1 #45] A row of rand.tsv inside a run: a seed row (brand_srand) when seed is true, else a
// draw row (brand_rand), with the drawing function's name and the value. Nothing outside a run.
void trace_draw(const char *function, bool seed, int32_t value);

// [DR-1.0.1 #45] A row of events.tsv inside a run (C3's subscriber, TA-1.0.1 §4.9). Nothing
// outside a run.
void trace_event(const char *kind, const char *text);

// [DR-1.0.1 #377] A row of music.tsv inside a run (TA-1.0.1.12 §4.8; coding plan CP_377 D-1), in
// every build: the run, kind as a text field (NULL empty), then number, tick, status, data1 and
// data2, each in decimal when it is 0 or more and an empty field when it is negative. Nothing
// outside a run.
void trace_music(const char *kind, int number, int tick, int status, int data1, int data2);

// [DR-1.0.1 #45] Closes the session: its open run closed, then functions.tsv, rand.tsv and
// events.tsv written whole into out_dir (all three attempted; no folder created), and everything
// the session held freed. True only when all three were written; false without an open session
// (nothing written) and after an allocation failed in the session (nothing written).
// [DR-1.0.1 #201] With SJPORT_TRACE, presents.tsv is the fourth file: four paths, four writes, true
// only when all four were written. [DR-1.0.1 #377] music.tsv is written in every build: four files,
// five with SJPORT_TRACE, all attempted, true only when all were written.
bool trace_finish(void);

// [DR-1.0.1 #201] TA-1.0.1.1 §4.7 as amended 2026-11-28 (#199, #201): only with SJPORT_TRACE.
#ifdef SJPORT_TRACE
// A rect row of presents.tsv inside a run: a rectangle engine/draw copied to g_screen, already cut
// to the screen (x, y, w, h as given; the name empty). Nothing outside a run.
void trace_present(int16_t x, int16_t y, int16_t w, int16_t h);

// A shot row of presents.tsv inside a run: the replay took the shot name (escaped as every text
// field; NULL empty), the four numbers empty. Nothing outside a run (a shot before the first
// entry).
void trace_shot(const char *name);

// The replay's wait line (TA-1.0.1.1 §4.9): trace_fn calls hook with the function's name at every
// SJ_TRACE_FN, inside a session or not, after counting the call. NULL clears it. Kept for the
// process: no session touches it.
void trace_set_entry_hook(void (*hook)(const char *function));
#endif

#endif
