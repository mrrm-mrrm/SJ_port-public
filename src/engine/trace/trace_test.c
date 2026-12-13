// [DR-1.0.1 #45] engine/trace's test support (engine/trace/trace_test.h; coding plan CP_45 D-6):
// its own object file, which sjport never references, so it links none of it. Port-only code.
#include "engine/trace/trace_test.h"
#include "trace_internal.h"

void trace_test_fail_alloc(int n) { trace_fail_countdown = n > 0 ? n : 0; }
