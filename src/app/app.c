// [DR-1.0.1 #27] [DR-1.0.1 #34] [DR-1.0.1 #37] [DR-1.0.1 #42] [DR-1.0.1 #45] [DR-1.0.1 #46]
// [DR-1.0.1 #53] [DR-1.0.1 #57] [DR-1.0.1 #60] [DR-1.0.1 #75] [DR-1.0.1 #77] [DR-1.0.1 #79]
// [DR-1.0.1 #84] [DR-1.0.1 #96] [DR-1.0.1 #106] [DR-1.0.1 #126] [DR-1.0.1 #131] [DR-1.0.1 #300]
// [DR-1.0.1 #323] [DR-1.0.1 #374]
// Module app (TA-1.0.1 §3; TA-1.0.1.1 §4.2). #126 gives app_start game/world's world_reset
// right before shared_reset (TA-1.0.1.5 §4.6; coding plan CP_126 D-6); #131 game/space's
// space_reset right after title_reset (TA-1.0.1.5 §4.6; coding plan CP_131 D-7); #300
// game/deck's deck_reset right after space_reset (TA-1.0.1.10 §4.2; coding plan CP_300 D-7). #77
// gives app_start engine/text's text_reset (TA-1.0.1.3 §4.11; coding plan CP_77 D-9) and #79
// engine/anim's anim_reset after it (coding plan CP_79 D-8); #84 gives it C1's pause hook,
// gui_pause_box (TA-1.0.1.3 §4.11; coding plan CP_84 D-16); #96 game/shared's shared_reset after
// gui_reset (TA-1.0.1.4 §4.9; coding plan CP_96 D-2); #106 game/title's title_reset right after
// shared_reset (TA-1.0.1.4 §4.9; coding plan CP_106 D-6).
// #37 gives app_main its normal path: the host, the window, the dispatcher from
// MODULE_SJ; #42 gives app_start C1's resets and the quit handler; #45 gives app_dispatch its
// trace_begin_run (coding plan CP_45 D-8); #46 gives app_main the replay mode's command line and
// app_dispatch the replay's switch, both with SJPORT_REPLAY (TA-1.0.1.1 §4.9; coding plan CP_46 S4,
// D-6); #53 gives app_start engine/mem's mem_reset (TA-1.0.1.2 §4, AD-16; coding plan CP_53 D-7);
// #57 engine/files' files_reset before it (coding plan CP_57 D-13); #60 gives app_main C2's
// start-up before the window (TA-1.0.1.2 §4.5.1, AD-10; coding plan CP_60 D-7); #75 gives app_start
// the replay's subscriber to the domain events (TA-1.0.1.3 §4.5; coding plan CP_75 D-4, D-5).
// #323 gives a debug build's app_main SJPORT_START, OTC as the first module (TA-1.0.1.10 AD-16;
// coding plan CP_323 D-2-D-4). #374 gives app_start audio's reset and the audio stop (TA-1.0.1.12
// §6 C1; coding plan CP_374 D-13).
#include "app/app.h"
#include "app/startup.h"
#include "startup_internal.h"

// [DR-1.0.1 #374]
#include "audio/audio.h"
// [DR-1.0.1 #79]
#include "engine/anim/anim.h"
#include "engine/draw/draw.h"
// [DR-1.0.1 #75]
#include "engine/events/events.h"
#include "engine/files/files.h"
// [DR-1.0.1 #82]
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
// [DR-1.0.1 #77]
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/deck/deck.h"
// [DR-1.0.1 #96]
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/title/title.h"
// [DR-1.0.1 #126]
#include "game/world/world.h"
#include "host/host.h"

// [DR-1.0.1 #46] The replay mode's private header (coding plan CP_46 D-1).
#ifdef SJPORT_REPLAY
#include "replay.h"
#endif

#include <setjmp.h>
#include <stddef.h>
// [DR-1.0.1 #323] SJPORT_START's message (CP_323 D-3) and its parse (D-2).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #75] The replay's subscriber to the domain events (TA-1.0.1.3 §4.5; CP_75 D-4): each
// event a row of events.tsv under its kind's name. trace_event copies the text at once and records
// only inside a run of an open session (TA-1.0.1.1 §4.7), so every build subscribes it, with no
// #ifdef. A value outside the five takes no row: a handler only observes (TA-1.0.1 §4.9).
static void app_event_to_trace(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    const char *name;
    switch (ev->kind) {
    case EV_TEXT_LINE:
        name = "text_line";
        break;
    case EV_MESSAGE_BOX:
        name = "message_box";
        break;
    case EV_LOG_BEGIN:
        name = "log_begin";
        break;
    case EV_LOG_APPEND:
        name = "log_append";
        break;
    case EV_LOG_END:
        name = "log_end";
        break;
    default:
        return;
    }
    trace_event(name, ev->text);
}

// [DR-1.0.1 #37] [DR-1.0.1 #42] [DR-1.0.1 #53] [DR-1.0.1 #57] [DR-1.0.1 #75] [DR-1.0.1 #77]
// [DR-1.0.1 #79] [DR-1.0.1 #84] [DR-1.0.1 #96] [DR-1.0.1 #106] [DR-1.0.1 #126] [DR-1.0.1 #131]
// [DR-1.0.1 #300] [DR-1.0.1 #374]
// TA-1.0.1.1 §4.2 app_start; CP_42 D-2 (AD-1): the host, then C1's resets in that section's order,
// then proc_quit as the quit handler, so a window close ends the run as Ctrl+Shift+Esc does
// (GD:RL-12). C2's resets follow C1's four in TA-1.0.1.2 §4's order, files_reset then mem_reset
// (AD-16; CP_53 D-7, CP_57 D-13): the open objects go before the blocks, and the game modules'
// resets of their scene state come after them (U§4.7), game/world's (#126: TA-1.0.1.5 §4.6; CP_126
// D-6), then game/shared's and game/title's (TA-1.0.1.4 §4.9; CP_106 D-6), then game/space's
// (#131: TA-1.0.1.5 §4.6; CP_131 D-7), then game/deck's (#300: TA-1.0.1.10 §4.2; CP_300 D-7), then
// audio's, with audio_stop as the audio stop (#374: TA-1.0.1.12 §6 C1; CP_374 D-13).
// proc_add_reset adds a hook once and events_subscribe a pair once, so a repeated start adds
// nothing (CP_75 D-5). #84 (CP_84 D-16): F10's pause box is gui_pause_box from here on, set between
// the subscription and the quit handler; a test or a probe mode that sets a stand-in afterwards
// overrides it. When the host cannot start, nothing is added and the caller ends the process.
bool app_start(bool headless)
{
    if (!host_init(headless)) {
        return false;
    }
    proc_add_reset(input_reset);
    proc_add_reset(tick_reset);
    proc_add_reset(draw_reset);
    proc_add_reset(util_reset);
    proc_add_reset(files_reset);
    proc_add_reset(mem_reset);
    // [DR-1.0.1 #77] TA-1.0.1.3 §4.11; CP_77 D-9: after mem_reset, as it only drops pointers.
    proc_add_reset(text_reset);
    // [DR-1.0.1 #79] TA-1.0.1.3 §4.7, §4.11; CP_79 D-8: right after text_reset.
    proc_add_reset(anim_reset);
    // [DR-1.0.1 #82] TA-1.0.1.3 §4.10, §4.11; CP_82 D-13: right after anim_reset.
    proc_add_reset(gui_reset);
    // [DR-1.0.1 #126] TA-1.0.1.5 §4.6; CP_126 D-6: game/world's right before game/shared's.
    proc_add_reset(world_reset);
    // [DR-1.0.1 #96] [DR-1.0.1 #126] TA-1.0.1.4 §4.9; CP_96 D-2: the game modules' resets after
    // C3's, game/shared's right after game/world's.
    proc_add_reset(shared_reset);
    // [DR-1.0.1 #106] TA-1.0.1.4 §4.9; CP_106 D-6: game/title's right after game/shared's.
    proc_add_reset(title_reset);
    // [DR-1.0.1 #131] TA-1.0.1.5 §4.6; CP_131 D-7: game/space's right after game/title's.
    proc_add_reset(space_reset);
    // [DR-1.0.1 #300] TA-1.0.1.10 §4.2; CP_300 D-7: game/deck's right after game/space's.
    proc_add_reset(deck_reset);
    // [DR-1.0.1 #374] TA-1.0.1.12 §6 C1, GD-1.0.1 RL-9; CP_374 D-13: audio's reset last, right
    // after game/deck's, and the dispatcher's audio stop (seam 4).
    proc_add_reset(audio_reset);
    proc_set_audio_stop(audio_stop);
    events_subscribe(app_event_to_trace, NULL);
    // [DR-1.0.1 #84] TA-1.0.1.3 §4.11; CP_84 D-16: C1's pause hook.
    tick_set_pause_box(gui_pause_box);
    host_set_quit_handler(proc_quit);
    return true;
}

// [DR-1.0.1 #37] CP_37 D-11.
void app_stop(void) { host_shutdown(); }

// [DR-1.0.1 #37] Whether entries holds the request's entry (CP_37 D-10).
static bool app_entry_present(const ModuleRequest *request, const ModuleEntries *entries)
{
    switch (request->module) {
    case MODULE_SJ:
        return entries->sj != NULL;
    case MODULE_SF3:
        return entries->sf3 != NULL;
    case MODULE_OTC:
        return entries->otc != NULL;
    default:
        return false;
    }
}

// [DR-1.0.1 #37] The entry with the request's parameters (TA-1.0.1 §4.2).
static void app_call_entry(const ModuleRequest *request, const ModuleEntries *entries)
{
    switch (request->module) {
    case MODULE_SJ:
        entries->sj();
        break;
    case MODULE_SF3:
        entries->sf3(request->sf3_start_mode);
        break;
    case MODULE_OTC:
        entries->otc(request->otc_our_type, request->otc_enemy_type, request->otc_refusal);
        break;
    default:
        break;
    }
}

// [DR-1.0.1 #45] The module's name in the trace files: trace_map.py's exe names (TA-1.0.1.1 §4.7,
// clarified 2026-11-04; CP_45 D-4, D-8). Only the three entries' ids reach it.
static const char *app_module_name(ModuleId module)
{
    switch (module) {
    case MODULE_SJ:
        return "SJ";
    case MODULE_SF3:
        return "SF3";
    case MODULE_OTC:
        return "OTC";
    default:
        return "";
    }
}

// [DR-1.0.1 #37] [DR-1.0.1 #45] [DR-1.0.1 #46] TA-1.0.1.1 §4.2 app_dispatch; CP_37 D-10. The
// landing is this frame: request and, with SJPORT_REPLAY, entered are the only locals written after
// setjmp, and they are volatile, so their values after a longjmp are defined (C17 7.13.2.1p3). #45:
// each module request, the first included, starts a trace run after the resets and before the entry
// (CP_45 D-8). #46: from the second module request on, the replay's switch comes before the resets,
// its sync included, so tick_reset starts from the synced time; outside a replay it does nothing
// (TA-1.0.1.1 §4.9; CP_46 D-6).
int app_dispatch(const ModuleRequest *first, const ModuleEntries *entries)
{
    jmp_buf landing;
    const ModuleRequest *volatile request = first;
#ifdef SJPORT_REPLAY
    volatile bool entered = false;
#endif
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        request = proc_next();
    }
    if (request == NULL || (int)request->module < (int)MODULE_SJ ||
        (int)request->module > (int)MODULE_QUIT) {
        proc_fatal(FATAL_PORT, 0, "app_dispatch");
    }
    if (request->module == MODULE_QUIT) {
        proc_run_resets();
        host_log("app_dispatch: quit %d", request->exit_code);
        proc_begin_dispatch(NULL);
        return request->exit_code;
    }
    if (entries == NULL || !app_entry_present(request, entries)) {
        proc_fatal(FATAL_PORT, 0, "app_dispatch");
    }
#ifdef SJPORT_REPLAY
    if (entered) {
        replay_switch(request);
    }
#endif
    proc_run_resets();
    trace_begin_run(app_module_name(request->module));
#ifdef SJPORT_REPLAY
    entered = true;
#endif
    app_call_entry(request, entries);
    proc_exit(0);
}

#ifndef NDEBUG
// [DR-1.0.1 #323] TA-1.0.1.10 AD-16; CP_323 D-2: C1§4.9's field separators, a space or a tab.
static bool app_start_blank(char c) { return c == ' ' || c == '\t'; }

// [DR-1.0.1 #323] CP_323 D-2: one numeric field of SJPORT_START, as C1§4.9's start OTC fields:
// decimal digits only (no sign, leading zeros allowed), 0 to 255, the bound checked at each digit
// so a long field cannot wrap.
static bool app_start_number(const char *field, size_t len, uint8_t *out)
{
    unsigned value = 0;
    for (size_t i = 0; i < len; i++) {
        char c = field[i];
        if (c < '0' || c > '9') {
            return false;
        }
        value = value * 10u + (unsigned)(c - '0');
        if (value > 255u) {
            return false;
        }
    }
    *out = (uint8_t)value;
    return true;
}

// [DR-1.0.1 #323] TA-1.0.1.10 AD-16; CP_323 D-2. Port-only: no original function. Exactly four
// fields separated by runs of spaces and tabs (leading and trailing ones allowed), the first
// exactly OTC, the others app_start_number's; the empty value is malformed.
bool app_start_env(const char *value, ModuleRequest *first)
{
    if (value == NULL) {
        return true;
    }
    const char *field[4] = {NULL, NULL, NULL, NULL};
    size_t len[4] = {0, 0, 0, 0};
    size_t n = 0;
    const char *p = value;
    for (;;) {
        while (app_start_blank(*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if (n == 4) {
            return false;
        }
        field[n] = p;
        while (*p != '\0' && !app_start_blank(*p)) {
            p++;
        }
        len[n] = (size_t)(p - field[n]);
        n++;
    }
    if (n != 4 || len[0] != 3 || memcmp(field[0], "OTC", 3) != 0) {
        return false;
    }
    uint8_t number[3] = {0, 0, 0};
    for (size_t i = 0; i < 3; i++) {
        if (!app_start_number(field[i + 1], len[i + 1], &number[i])) {
            return false;
        }
    }
    *first = (ModuleRequest){.module = MODULE_OTC,
                             .otc_our_type = number[0],
                             .otc_enemy_type = number[1],
                             .otc_refusal = number[2]};
    return true;
}
#endif

// [DR-1.0.1 #34] [DR-1.0.1 #37] [DR-1.0.1 #46] [DR-1.0.1 #60] [DR-1.0.1 #323] TA-1.0.1.1 §4.2
// app_main, CP_37 D-11: without SJPORT_REPLAY the arguments are ignored; with it, any argument
// makes the run a replay (§4.9, clarified 2026-11-04: a full replay command line, else the problem
// and the usage on stderr and exit code 3; CP_46 S4), and none the normal path. #60 (TA-1.0.1.2
// §4.5.1, AD-10; CP_60 D-7): C2's start-up goes before the window, which stays hidden until READY:
// no places, the creation message for SJ_port_data and exit 1; a cancel, exit 0; a failure, exit 1.
// #323 (TA-1.0.1.10 AD-16; CP_323 D-3, D-4): in a debug build the normal path reads SJPORT_START
// before app_start, so a replay never reads it; "OTC <our> <enemy> <refusal>" makes the first
// request MODULE_OTC after the start-up and the window, any other value is a message on stderr and
// exit code 3 before the host starts, and unset leaves the path unchanged. A release build has no
// such path.
int app_main(int argc, char **argv)
{
    static const ModuleEntries entries = {sj_main, sf3_main, otc_main};
#ifdef SJPORT_REPLAY
    if (argc > 1) {
        return replay_main(argc, argv, &entries);
    }
#else
    (void)argc;
    (void)argv;
#endif
    // [DR-1.0.1 #323] CP_323 D-3.
    ModuleRequest first = {.module = MODULE_SJ};
#ifndef NDEBUG
    // AD-16: as a malformed replay script (C1§4.9).
    enum { APP_EXIT_START_ENV = 3 };
    const char *start = host_getenv("SJPORT_START");
    if (!app_start_env(start, &first)) {
        // Straight to stderr, as replay.c's usage: the host has not started, and it is no log line.
        // The analyzer asks for Annex K's fprintf_s, which is not portable C (TA-1.0.1 AD-24).
        // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
        fprintf(stderr, "SJPORT_START '%s': expected OTC <our> <enemy> <refusal>, each 0 to 255\n",
                start);
        fflush(stderr);
        return APP_EXIT_START_ENV;
    }
#endif
    if (!app_start(false)) {
        return 1;
    }
    AppStartupEnv env;
    if (!app_startup_env(&env)) {
        char *text = app_startup_creation_text("the folder SJ_port_data beside sjport.exe");
        if (text != NULL) {
            host_message_box(text);
        }
        free(text);
        app_stop();
        return 1;
    }
    AppStartupResult started = app_startup(&env);
    if (started != APP_STARTUP_READY) {
        app_stop();
        return started == APP_STARTUP_CANCELLED ? 0 : 1;
    }
    host_show_window();
#ifndef NDEBUG
    // [DR-1.0.1 #323] CP_323 D-3.
    if (first.module == MODULE_OTC) {
        SJ_LOG("app_main: first request OTC %u %u %u (SJPORT_START)", (unsigned)first.otc_our_type,
               (unsigned)first.otc_enemy_type, (unsigned)first.otc_refusal);
    }
#endif
    int code = app_dispatch(&first, &entries);
    app_stop();
    return code;
}
