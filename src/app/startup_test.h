// [DR-1.0.1 #62] Test support of app's first start (TA-1.0.1.2 §4.5.2 Test support; coding plan
// CP_62 D-3, D-4; the pattern of engine/mem/mem_test.h): a public header for the unit tests only;
// game code never includes it. sjport calls none of it, so it links none of startup_test.c.
#ifndef SJ_APP_STARTUP_TEST_H
#define SJ_APP_STARTUP_TEST_H

// From the n-th host file operation of app_first_start from now (1: the next), count operations
// in a row return false without reaching host. The operations counted are app_first_start's calls
// of host_remove_tree, host_make_dirs, host_save_file and host_rename: every call, a retry's calls
// and step 5's removals included; content_* and the arguments check are not counted. The countdown
// spans calls of app_first_start (a call that makes fewer operations leaves the rest to the next)
// and app_first_start never resets it; once the count is spent it is disarmed. (0, 0), or any n or
// count below 1, clears it: no operation fails.
void app_startup_test_fail(int n, int count);

#endif
