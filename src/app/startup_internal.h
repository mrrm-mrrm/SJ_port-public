// [DR-1.0.1 #62] [DR-1.0.1 #60] Private to app's start-up (not in app's HEADERS): what startup.c
// and startup_test.c share (TA-1.0.1.2 §4.5.2 Test support; coding plan CP_62 D-3; the pattern of
// engine/mem/mem_internal.h). The counters are defined in startup.c, so sjport, which never
// references startup_test.c, links none of it. #60: the creation message's builder, which startup.c
// and app.c share (TA-1.0.1.2 AD-10; coding plan CP_60 D-5, D-7).
#ifndef SJ_APP_STARTUP_INTERNAL_H
#define SJ_APP_STARTUP_INTERNAL_H

// The test countdown (app_startup_test_fail): 0 when disarmed; k >= 1, the k-th host file
// operation of app_first_start from now is the first to fail.
extern int app_startup_fail_next;

// How many operations fail in a row once that one is reached (>= 1 while armed).
extern int app_startup_fail_left;

// [DR-1.0.1 #60] AD-10's creation message naming what (NULL: "?"): "Spelljammer cannot create
// <what>.\nThe next start tries again.", in a malloc'ed string the caller frees; NULL for a failed
// allocation (logged). app_startup names the folder app_first_start reports, app_main the folder
// SJ_port_data beside sjport.exe.
char *app_startup_creation_text(const char *what);

#endif
