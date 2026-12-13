// [DR-1.0.1 #46] Private to module app (not in its HEADERS): the replay mode (TA-1.0.1.1 §4.9,
// clarified 2026-11-04; TA-1.0.1 §4.11, AD-19; coding plan CP_46 D-1). Built only with
// SJPORT_REPLAY; app_main and app_dispatch call it, the tests through app/app_test.h.
#ifndef SJ_APP_REPLAY_H
#define SJ_APP_REPLAY_H

#include "app/app.h"

// The replay command line from argv[1] on: the arguments, the script, the run with entries, the
// finish. Returns the exit code: 0 at end, the module's at quit, 1 after a fatal or when the host
// cannot start, 3 for a setup error (the problem on stderr first).
int replay_main(int argc, char **argv, const ModuleEntries *entries);

// app_dispatch's call from its second module request on, before the resets: records the switch and
// moves virtual time forward to its sync tick. Nothing while no replay is active.
void replay_switch(const ModuleRequest *request);

// What the last replay_main wrote to stderr for a setup error or a failed replay.json, at most
// 4,095 bytes; cleared at each start.
const char *replay_last_error(void);

#endif
