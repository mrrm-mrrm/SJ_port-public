// [DR-1.0.1 #46] Test support of module app (TA-1.0.1.1 §4.9 Test support, clarified 2026-11-04;
// coding plan CP_46 D-9; the pattern of engine/draw/draw_test.h): a public header for the unit
// tests only, listed in app's HEADERS only with SJPORT_REPLAY; game code never includes it. The
// tests run the replay with fake module entries and read what it wrote to stderr. sjport calls none
// of it, so it links none of app_test.c.
#ifndef SJ_APP_APP_TEST_H
#define SJ_APP_APP_TEST_H

#include "app/app.h"

// The replay command line from argv[1] on, run with entries in place of the game's: replay_main's
// exit code (0 at end, the module's at quit, 1 after a fatal, 3 for a setup error).
int app_test_replay_main(int argc, char **argv, const ModuleEntries *entries);

// What the last replay wrote to stderr for a setup error or a failed replay.json: cleared at each
// start, at most 4,095 bytes kept, NUL-terminated.
const char *app_test_replay_error(void);

#endif
