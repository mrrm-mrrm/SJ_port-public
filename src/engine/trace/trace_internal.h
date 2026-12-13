// [DR-1.0.1 #45] Private to engine/trace (not in its HEADERS): what trace.c and trace_test.c share
// (coding plan CP_45 D-1, D-6).
#ifndef SJ_ENGINE_TRACE_TRACE_INTERNAL_H
#define SJ_ENGINE_TRACE_TRACE_INTERNAL_H

// The test countdown (trace_test_fail_alloc): 0, no failure; n, the n-th allocation from now
// fails. Every malloc and realloc of engine/trace counts.
extern int trace_fail_countdown;

#endif
