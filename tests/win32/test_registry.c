// [DR-1.0.1 #60] win32.registry (TA-1.0.1.2 §4.3, §8, AD-11; TA-1.0.1 AD-11, AD-25; coding plan
// CP_60 §4, D-2, D-10): win32_registry_string on a key every Windows has, in the 32-bit view. No
// case calls the game's lookup or names its key (TA-1.0.1.2 AD-11), and nothing is written to the
// registry. Built and run on Windows only (tests/CMakeLists.txt).

// getenv is the C library's; MSVC's CRT asks for _dupenv_s, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "host/win32/win32.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define CURRENT_VERSION "SOFTWARE\\Microsoft\\Windows\\CurrentVersion"
#define PROGRAM_FILES "ProgramFilesDir"

// The 32-bit view's ProgramFilesDir is the 32-bit programs' folder, which a 64-bit process sees
// as %ProgramFiles(x86)%; the 64-bit view's is %ProgramW6432%. Different values prove the view.
UTEST(registry, program_files_32_bit_view)
{
    const char *x86 = getenv("ProgramFiles(x86)");
    const char *w6432 = getenv("ProgramW6432");
    ASSERT_TRUE(x86 != NULL);
    ASSERT_TRUE(w6432 != NULL);
    ASSERT_GT(strlen(x86), (size_t)0);
    ASSERT_GT(strlen(w6432), (size_t)0);
    ASSERT_STRNE(x86, w6432);

    char out[1024] = "unchanged";
    ASSERT_TRUE(win32_registry_string(CURRENT_VERSION, PROGRAM_FILES, out, sizeof out));
    ASSERT_GT(strlen(out), (size_t)0);
    EXPECT_STREQ(x86, out);
    EXPECT_STRNE(w6432, out);
}

// A missing key and a missing value give false with out emptied.
UTEST(registry, missing)
{
    char out[256] = "unchanged";
    EXPECT_FALSE(
        win32_registry_string("SOFTWARE\\SJ_port_no_such_key", PROGRAM_FILES, out, sizeof out));
    EXPECT_STREQ("", out);
    snprintf(out, sizeof out, "unchanged");
    EXPECT_FALSE(win32_registry_string(CURRENT_VERSION, "SJ_port_no_such_value", out, sizeof out));
    EXPECT_STREQ("", out);
}

// The value never truncates: exactly its length plus the terminator fits, one byte less fails.
UTEST(registry, size)
{
    const char *x86 = getenv("ProgramFiles(x86)");
    ASSERT_TRUE(x86 != NULL);
    size_t n = strlen(x86);
    ASSERT_GT(n, (size_t)0);
    ASSERT_LT(n, (size_t)1024);

    char out[1024];
    memset(out, 'x', sizeof out);
    EXPECT_FALSE(win32_registry_string(CURRENT_VERSION, PROGRAM_FILES, out, n));
    EXPECT_STREQ("", out);
    memset(out, 'x', sizeof out);
    EXPECT_TRUE(win32_registry_string(CURRENT_VERSION, PROGRAM_FILES, out, n + 1));
    EXPECT_STREQ(x86, out);
}

// NULL arguments, size 0 and a name that is no valid UTF-8 give false.
UTEST(registry, arguments)
{
    char out[64] = "unchanged";
    EXPECT_FALSE(win32_registry_string(NULL, PROGRAM_FILES, out, sizeof out));
    EXPECT_STREQ("", out);
    snprintf(out, sizeof out, "unchanged");
    EXPECT_FALSE(win32_registry_string(CURRENT_VERSION, NULL, out, sizeof out));
    EXPECT_STREQ("", out);
    EXPECT_FALSE(win32_registry_string(CURRENT_VERSION, PROGRAM_FILES, NULL, 64));
    snprintf(out, sizeof out, "abc");
    EXPECT_FALSE(win32_registry_string(CURRENT_VERSION, PROGRAM_FILES, out, 0));
    EXPECT_STREQ("abc", out); // size 0: nothing written
    snprintf(out, sizeof out, "unchanged");
    EXPECT_FALSE(win32_registry_string(CURRENT_VERSION,
                                       "Program\xFF"
                                       "FilesDir",
                                       out, sizeof out));
    EXPECT_STREQ("", out);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
