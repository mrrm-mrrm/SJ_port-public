// [DR-1.0.1 #129] persist's test support (persist/persist_test.h; TA-1.0.1.5 §4.6; coding plan
// CP_129 D-6): its own object file, which sjport never references, so it links none of it.
// Port-only code.
#include "persist/persist_test.h"
#include "persist_internal.h"

#include <stdint.h>

void persist_test_fail_at(int16_t n, int16_t count)
{
    persist_fail_at = n > 0 ? n : 0;
    persist_fail_count = count;
}

int16_t persist_test_refused(void) { return persist_refused; }
