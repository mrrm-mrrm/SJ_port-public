// [DR-1.0.1 #45] Test support of module engine/trace (TA-1.0.1.1 §4.7 Test support, clarified
// 2026-11-04; coding plan CP_45 D-6; the pattern of engine/draw/draw_test.h): a public header for
// the unit tests only; game code never includes it. sjport calls none of it, so it links none of
// trace_test.c.
#ifndef SJ_ENGINE_TRACE_TRACE_TEST_H
#define SJ_ENGINE_TRACE_TRACE_TEST_H

// engine/trace's n-th allocation from now fails (1: the next); 0, or a negative n: none fails.
void trace_test_fail_alloc(int n);

#endif
