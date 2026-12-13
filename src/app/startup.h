// [DR-1.0.1 #59] [DR-1.0.1 #62] [DR-1.0.1 #60] Public header of module app's start-up, for
// app_main and the tests (TA-1.0.1.2 §4.5.1, GD-1.0.1 FL-1). #59 (coding plan CP_59 D-1 to D-10)
// declares app_first_start, TA-1.0.1.2 §4.5.2's first start; #62 (coding plan CP_62 D-6) states its
// retry; #60 (coding plan CP_60 D-3 to D-8) adds the rest of §4.5.1: the start-up's places and
// functions and FL-1 itself. Main thread only (TA-1.0.1.2 §7).
#ifndef SJ_APP_STARTUP_H
#define SJ_APP_STARTUP_H

#include <stdbool.h>
#include <stddef.h>

// [DR-1.0.1 #60] The start-up's places and functions (TA-1.0.1.2 §4.5.1, AD-11): app_startup_env
// gives the real ones; the tests give fakes, so FL-1 runs on fake installations in scratch.
typedef struct AppStartupEnv {
    const char *data_folder; /* holds save\, current\ and installation.txt (TA-1.0.1 §4.3) */
    bool (*find_gog)(char *out, size_t size);                         /* NULL: no lookup */
    bool (*choose_folder)(const char *title, char *out, size_t size); /* false: cancelled */
    void (*message)(const char *text);                                /* NULL: no message */
} AppStartupEnv;

// [DR-1.0.1 #60] FL-1's three ends (TA-1.0.1.2 AD-10): READY shows the window and runs the game,
// CANCELLED ends with exit code 0, FAILED with 1.
typedef enum AppStartupResult {
    APP_STARTUP_READY,
    APP_STARTUP_CANCELLED,
    APP_STARTUP_FAILED
} AppStartupResult;

// [DR-1.0.1 #60] The real places and functions (TA-1.0.1.2 §4.5.1, AD-11, AD-17; coding plan
// CP_60 D-3). choose_folder is host_choose_folder and message host_message_box. In builds without
// NDEBUG, a non-empty SJPORT_PLACES (host_getenv) is the data folder, its trailing '\' and '/'
// dropped (one character at least kept), and find_gog is NULL. Otherwise the data folder is
// host_program_folder() followed by SJ_port_data, and find_gog is win32_gog_path on Windows and
// NULL elsewhere. The data folder's string is start-up's own, kept for the process and replaced
// by the next call. False, with *env unchanged, for NULL env, no program folder (without the
// override) and a failed allocation (logged). It creates nothing, reads no file and never calls
// find_gog.
bool app_startup_env(AppStartupEnv *env);

// [DR-1.0.1 #60] GD-1.0.1 FL-1 over env (TA-1.0.1.2 §4.5.1, AD-10, AD-17; TA-1.0.1 §5; coding plan
// CP_60 D-4 to D-8); <data> is env->data_folder and paths are joined with the host's separator.
// 1. <data>\installation.txt, when host_load_file reads it, is the remembered folder: its text up
//    to the first NUL, a trailing run of CR and LF dropped; an empty result is none. A remembered
//    folder goes to step 3.
// 2. Otherwise find_gog (NULL, false or "": none) fills a 4096-byte buffer; a folder found goes to
//    step 3, none to step 4 with no message.
// 3. content_check: a pass goes to step 5; a failure shows the check's message (the folder checked
//    with "is not a complete Spelljammer installation." or, when it cannot be listed, "cannot be
//    read."; "Missing: <names>." and "Unreadable: <names>." over the first ten problems in the
//    manifest's order, each line only when one of its names is among them, " and <n> more" after
//    the last name shown; "Choose the GOG folder of Spelljammer or its GAME\SPELLJAM folder.";
//    lines joined by '\n') and goes to step 4. A failed folder never goes back to step 2.
// 4. choose_folder titled "Choose the Spelljammer folder: the GOG folder or its GAME\SPELLJAM
//    folder" (a 4096-byte buffer): false, or a NULL choose_folder, returns CANCELLED; a folder
//    goes to step 3. Only a pass or a cancel ends the loop.
// 5. content_set_installation(the check's game_dir) (its failure is logged); then
//    app_first_start(<data>\save, <data>\current) when <data>\save is not a folder, else
//    app_first_start(NULL, <data>\current) when <data>\current is not a folder. A failure shows
//    "Spelljammer cannot create <the folder it reports>.\nThe next start tries again." and returns
//    FAILED.
// 6. files_set_places({<data>\save, <data>\current}); when nothing was remembered or the game
//    directory differs (bytes) from the remembered folder, host_save_file writes it alone, with no
//    line end, to <data>\installation.txt (a failed write is logged and ignored); READY.
// Messages go only through env->message. Nothing is created before step 5, so a cancelled start
// leaves no data folder (AD-17). NULL env or a NULL data_folder returns FAILED, logged, with no
// function called. A failed allocation skips its message (logged) or, for a path, returns FAILED.
AppStartupResult app_startup(const AppStartupEnv *env);

// [DR-1.0.1 #62]
// The first start (TA-1.0.1.2 §4.5.2, AD-9, AD-17, AD-18; TA-1.0.1 §4.3, AD-10; GD-1.0.1 RL-18,
// RL-19, FL-1 step 4), over the installation content_set_installation set. save_folder and
// current_folder are the final places of the save folder and the current game, each used without
// its trailing '\' or '/'; the staging folders are <place>.new beside them. Precondition:
// save_folder is not a folder (T-3.2 calls only then). save_folder NULL is the current game alone,
// which skips every save-folder part: <save>.new is never removed, made or renamed. Steps:
// 1. <current>.new, then <save>.new, are removed when an earlier start left them.
// 2. The installation is listed once (content_list's order). <current>.new is made (its parents
//    too, so the data folder appears here) and receives each root file of TA-1.0.1 §4.3 rule 2's
//    current-game set, then each ART\<shop stock file> whose name no root file holds.
// 3. <save>.new is made empty: nothing is copied into it, no save, DEFAULT.NAM or TORIL_FN.* of
//    the installation ([DR-1.0.1 #182] TA-1.0.1.7 §4.8, GD-1.0.1 RL-19).
// 4. <current> is removed (whatever it is) and <current>.new renamed to it; then <save>.new is
//    renamed to <save>.
// Each copy reads with content_load and writes a new file with host_save_file under its name and
// folders ASCII upper-cased (ART dropped for the stock files); names are tested ASCII upper-cased,
// never read so. Retry: a removal or rename of steps 1, 4 and 5 that host refuses is made again
// after a sleep of 100 ms (host_sleep_until_ns from host_time_ns read after the refused call), up
// to ten calls in all, and the tenth call's result stands; the makes and copies are never retried.
// The sleep is host's wait: once host is up it processes window events, so a close request met in
// it ends the port (proc_quit) mid-start, and the next start, again a first start or again without
// a current game, removes what was left (step 1) or replaces it (step 4) (TA-1.0.1.2 AD-18). On
// the first failure the steps stop, and <current>.new, <save>.new and, once step 4's first rename
// is done, <current> are removed (a failed removal, retried as above, is logged and ignored).
// The result is then false with *failed the caller's own pointer to the final place of the
// folder the failed step was making: save_folder for the removal of <save>.new, step 3 and the
// last rename, current_folder for everything else (a failed listing included). A NULL
// current_folder, or a place that is empty without its trailing separators (current_folder's
// checked first), is false with nothing touched and *failed that argument. True when both folders
// (or the current game alone) are in place; *failed is then NULL. failed may be NULL. No state is
// kept between calls but the test countdown of app/startup_test.h, which sjport never arms, so a
// call after a failure starts again.
bool app_first_start(const char *save_folder, const char *current_folder, const char **failed);

#endif
