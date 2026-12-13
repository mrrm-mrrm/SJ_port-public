// [DR-1.0.1 #62] app's first-start test support (app/startup_test.h; TA-1.0.1.2 §4.5.2 Test
// support; coding plan CP_62 D-3): its own object file, which sjport never references, so it links
// none of it. The counters it sets are startup.c's (startup_internal.h). Port-only code.
#include "app/startup_test.h"
#include "startup_internal.h"

#include <stdbool.h>

void app_startup_test_fail(int n, int count)
{
    bool armed = n >= 1 && count >= 1;
    app_startup_fail_next = armed ? n : 0;
    app_startup_fail_left = armed ? count : 0;
}
