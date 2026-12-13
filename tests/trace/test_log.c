// [DR-1.0.1 #34] trace.log (TA-1.0.1.1 §4.7, AD-10; coding plan CP_34 §4): SJ_LOG evaluates its
// arguments only without NDEBUG, and trace_log takes lines longer than its buffer.
#include "engine/trace/trace.h"

#include <string.h>

#include "utest.h"

UTEST(log, macro_follows_ndebug)
{
    int n = 0;
    SJ_LOG("trace.log: n %d", ++n);
#ifndef NDEBUG
    ASSERT_EQ(n, 1);
#else
    ASSERT_EQ(n, 0);
#endif
}

UTEST(log, long_line_returns)
{
    // Longer than trace_log's 1,024-byte buffer: an overrun would trip ASan.
    static char line[3001];
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    memset(line, 'x', 3000);
    line[3000] = '\0';
    ASSERT_EQ((int)strlen(line), 3000);
    trace_log("%s", line);
    trace_log("trace.log: %d %s", 7, "ok");
}

UTEST_MAIN()
