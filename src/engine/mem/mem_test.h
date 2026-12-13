// [DR-1.0.1 #53] Test support of module engine/mem (TA-1.0.1.2 §4.1 Test support; coding plan
// CP_53 D-2; the pattern of engine/draw/draw_test.h): a public header for the unit tests only;
// game code never includes it. sjport calls none of it, so it links none of mem_test.c.
#ifndef SJ_ENGINE_MEM_MEM_TEST_H
#define SJ_ENGINE_MEM_MEM_TEST_H

#include <stddef.h>

// The live blocks: those mem_alloc gave that neither mem_free nor mem_reset has freed, counted on
// the live list itself.
size_t mem_test_live(void);

// The n-th allocation from now fails (1: the next); 0 or less: none fails. Only calls with a
// nonzero size count: a size of 0 gives NULL by the rule and allocates nothing. mem_reset leaves
// the countdown as it is.
void mem_test_fail_alloc(int n);

#endif
