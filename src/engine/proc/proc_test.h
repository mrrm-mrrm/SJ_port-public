// [DR-1.0.1 #42] Test support of module engine/proc (TA-1.0.1.1 §4.2 Test support; coding plan
// CP_42 D-3; the pattern of engine/draw/draw_test.h): a public header for the unit tests and the
// probe only; game code never includes it. It reads the reset list, since C1's four resets touch
// disjoint state and so no state shows the order app_start adds them in. sjport calls none of it,
// so it links none of proc_test.c.
#ifndef SJ_ENGINE_PROC_PROC_TEST_H
#define SJ_ENGINE_PROC_PROC_TEST_H

#include "engine/proc/proc.h"

#include <stddef.h>

// Copies the resets in their order into out, at most max of them (out may be NULL when max is 0),
// and returns how many there are.
size_t proc_test_resets(ProcHook *out, size_t max);

#endif
