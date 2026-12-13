// [DR-1.0.1 #27] [DR-1.0.1 #34] [DR-1.0.1 #37] [DR-1.0.1 #42] [DR-1.0.1 #46] [DR-1.0.1 #57] Public
// header of module app: main, start-up, the dispatcher loop and the replay mode (TA-1.0.1 §3;
// TA-1.0.1.1 §4.2, §4.9). #34 declares app_main; #37 the start and stop and the dispatcher (AD-7);
// #42 completes the start. #46: the replay mode, built only with SJPORT_REPLAY, is private to app
// (replay.h); the tests reach it through app/app_test.h. #57: app_start's files_reset.
// [DR-1.0.1 #323] A debug build's SJPORT_START parse, app_start_env (TA-1.0.1.10 AD-16).
#ifndef SJ_APP_APP_H
#define SJ_APP_APP_H

#include "engine/proc/proc.h"

#include <stdbool.h>
#include <stdint.h>

// [DR-1.0.1 #37] The module entries the dispatcher calls (TA-1.0.1.1 §4.2, AD-1): app hands them
// in, so engine/proc names no game module.
typedef struct ModuleEntries {
    void (*sj)(void);
    void (*sf3)(int16_t start_mode);
    void (*otc)(uint8_t our_type, uint8_t enemy_type, uint8_t refusal);
} ModuleEntries;

// The port's main, run by host_run_main with UTF-8 arguments; returns the process exit code.
int app_main(int argc, char **argv);

// [DR-1.0.1 #37] [DR-1.0.1 #42] [DR-1.0.1 #53] [DR-1.0.1 #57] [DR-1.0.1 #75] Starts the host
// (headless: SDL's dummy drivers), adds the per-module resets of engine/input, engine/tick,
// engine/draw, engine/util, engine/files and engine/mem in that order, subscribes the replay's
// recorder to the domain events, and makes proc_quit the quit handler (a window close as
// Ctrl+Shift+Esc); false when SDL cannot start, with nothing added. [DR-1.0.1 #374] Its last reset
// is audio_reset, and audio_stop is the audio stop each switch runs (TA-1.0.1.12 §4.2).
bool app_start(bool headless);

// [DR-1.0.1 #37] Stops the host.
void app_stop(void);

// [DR-1.0.1 #37] Runs modules from first on, each next one as the last ended it (proc_exec,
// proc_exit, an entry that returns), until MODULE_QUIT; returns its exit code (1 after a fatal).
int app_dispatch(const ModuleRequest *first, const ModuleEntries *entries);

#ifndef NDEBUG
// [DR-1.0.1 #323] TA-1.0.1.10 AD-16; coding plan CP_323 D-2: SJPORT_START's value, debug builds
// only. NULL (unset): true, *first left. "OTC <our> <enemy> <refusal>" (fields separated by runs of
// spaces and tabs, leading and trailing ones allowed; the numbers decimal digits, 0 to 255): *first
// becomes that MODULE_OTC request, true. Anything else, the empty value included: false, *first
// left.
bool app_start_env(const char *value, ModuleRequest *first);
#endif

#endif
