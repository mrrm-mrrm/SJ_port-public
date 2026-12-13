// [DR-1.0.1 #46] Test support of module app (coding plan CP_46 D-9): its own object, so sjport,
// which calls none of it, links none of it. Built only with SJPORT_REPLAY.
#include "app/app_test.h"

#include "replay.h"

int app_test_replay_main(int argc, char **argv, const ModuleEntries *entries)
{
    return replay_main(argc, argv, entries);
}

const char *app_test_replay_error(void) { return replay_last_error(); }
