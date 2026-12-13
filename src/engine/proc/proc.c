// [DR-1.0.1 #27] [DR-1.0.1 #37] [DR-1.0.1 #42] Module engine/proc: the module switch, the shutdown
// registry, the per-module resets and fatal exits (TA-1.0.1 §4.2, §4.10; TA-1.0.1.1 §4.2, AD-7,
// AD-8; coding plan CP_37 D-2 to D-9), and from #42 the reset list for its test support (CP_42
// D-3). Everything runs on the main thread (TA-1.0.1 §7).
#include "engine/proc/proc.h"
#include "proc_internal.h"

#include "host/host.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #37] The registry: the original's ten slots (g_shutdown_handlers, g_shutdown_names).
enum { PROC_SLOTS = 10 };

typedef struct ProcSlot {
    void (*handler)(void);
    const char *name; // kept, never read (as the original's)
} ProcSlot;

static ProcSlot proc_slots[PROC_SLOTS];

// [DR-1.0.1 #37] CP_37 D-3: the resets in the order added, and the audio stop.
static ProcHook *proc_resets;
static size_t proc_reset_count;
static size_t proc_reset_capacity;
static ProcHook proc_audio_stop;

// [DR-1.0.1 #37] CP_37 D-4, D-6, D-7: the dispatch's landing and last request, the fatal record,
// the quit mark and the depth of handler calls ("while handlers run"). proc_fatal_raised is a
// fatal of this dispatch (outside one: since the last ended), which the record outlives.
static jmp_buf *proc_landing;
static ModuleRequest proc_request;
static ProcFatal proc_fatal_record;
static bool proc_fatal_recorded;
static bool proc_fatal_raised;
static bool proc_quit_marked;
static int proc_handler_depth;

// --------------------------------------------------------------------------------- the registry

// [DR-1.0.1 #37] The atexit hook (shutdown_atexit) is dropped: every exit goes through proc_exit
// (TA-1.0.1.1 §2 rows X2, C1).
// Original: SJ shutdown_init (CODE_0986:000F)
void shutdown_init(void)
{
    for (int i = 0; i < PROC_SLOTS; i++) {
        proc_slots[i].handler = NULL;
        proc_slots[i].name = NULL;
    }
}

// [DR-1.0.1 #37] The first free slot; nothing when all ten are held.
// Original: SJ shutdown_register (CODE_0986:0050)
void shutdown_register(void (*handler)(void), const char *name)
{
    if (handler == NULL) {
        return;
    }
    for (int i = 0; i < PROC_SLOTS; i++) {
        if (proc_slots[i].handler == NULL) {
            proc_slots[i].handler = handler;
            proc_slots[i].name = name;
            return;
        }
    }
}

// [DR-1.0.1 #37] The first slot holding the handler, compared on the handler only (the original's
// name argument is never read, so U§4.2's form drops it).
// Original: SJ shutdown_unregister (CODE_0986:0096)
void shutdown_unregister(void (*handler)(void))
{
    if (handler == NULL) {
        return;
    }
    for (int i = 0; i < PROC_SLOTS; i++) {
        if (proc_slots[i].handler == handler) {
            proc_slots[i].handler = NULL;
            proc_slots[i].name = NULL;
            return;
        }
    }
}

// [DR-1.0.1 #37] CP_37 D-2, D-6: slot 9 down to 0, each slot read when the pass reaches it (no
// snapshot), so a handler that clears or fills a lower slot changes the rest of this pass, one
// that fills a higher slot only the next, as in the original's loop. The depth spans every call.
static void proc_pass(void)
{
    for (int i = PROC_SLOTS - 1; i >= 0; i--) {
        void (*handler)(void) = proc_slots[i].handler;
        if (handler != NULL) {
            proc_handler_depth++;
            handler();
            proc_handler_depth--;
        }
    }
}

// [DR-1.0.1 #37] One pass; the outermost pass's end acts on a quit marked during it (TA-1.0.1.1
// §4.2 While handlers run; CP_37 D-6).
// Original: SJ shutdown_run_all (CODE_0986:00E0)
void shutdown_run_all(void)
{
    proc_pass();
    if (proc_handler_depth == 0 && proc_quit_marked) {
        proc_quit_marked = false;
        proc_exit(2);
    }
}

// [DR-1.0.1 #37] TA-1.0.1.1 §4.8, AD-7: lib_init registers it where the original registers a
// platform handler; it must do nothing (the platform handlers have no counterpart: U§4.2 step 1).
// No port executable folds it with another empty function (/OPT:NOICF, cmake/SjportModule.cmake).
void proc_placeholder_handler(void) {}

// ----------------------------------------------------------------------- resets and audio stop

// [DR-1.0.1 #37] CP_37 D-3: a repeated app_start adds nothing twice.
void proc_add_reset(ProcHook reset)
{
    if (reset == NULL) {
        return;
    }
    for (size_t i = 0; i < proc_reset_count; i++) {
        if (proc_resets[i] == reset) {
            return;
        }
    }
    if (proc_reset_count == proc_reset_capacity) {
        size_t capacity = proc_reset_capacity == 0 ? 8 : proc_reset_capacity * 2;
        ProcHook *grown = realloc(proc_resets, capacity * sizeof *grown);
        if (grown == NULL) {
            proc_fatal(FATAL_PORT, 0, "proc_add_reset");
        }
        proc_resets = grown;
        proc_reset_capacity = capacity;
    }
    proc_resets[proc_reset_count++] = reset;
}

// [DR-1.0.1 #37] U§4.2 steps 3 and 4 in one pass.
void proc_run_resets(void)
{
    for (size_t i = 0; i < proc_reset_count; i++) {
        proc_resets[i]();
    }
}

// [DR-1.0.1 #37] U§4.2 step 2's stop, set by C12.
void proc_set_audio_stop(ProcHook stop) { proc_audio_stop = stop; }

// [DR-1.0.1 #42] CP_42 D-3: the list as proc_add_reset keeps it, for proc_test_resets
// (proc_internal.h).
const ProcHook *proc_reset_list(size_t *count)
{
    *count = proc_reset_count;
    return proc_resets;
}

// ------------------------------------------------------------------------------ the dispatcher

// [DR-1.0.1 #37] CP_37 D-4: per-dispatch state; the slots, resets and audio stop are process
// state. Ending a dispatch keeps the fatal record for the replay's replay.json (T-3.2), while the
// next fatal is a first one (TA-1.0.1.1 §4.2: a second fatal "in the same dispatch").
void proc_begin_dispatch(jmp_buf *landing)
{
    proc_landing = landing;
    proc_fatal_raised = false;
    if (landing != NULL) {
        proc_fatal_recorded = false;
        proc_fatal_record = (ProcFatal){FATAL_ERROR_CODE, 0, {0}};
        proc_quit_marked = false;
        proc_handler_depth = 0;
    }
}

// [DR-1.0.1 #37] What app_dispatch reads after a jump, and the fatal of the current or last
// dispatch.
const ModuleRequest *proc_next(void) { return &proc_request; }

const ProcFatal *proc_last_fatal(void) { return proc_fatal_recorded ? &proc_fatal_record : NULL; }

// --------------------------------------------------------------------------------- exit paths

// [DR-1.0.1 #37] TA-1.0.1.1 §4.2 steps (2) and (3): the audio stop, then the request stored and
// the jump to the landing; without a dispatcher (a MODULE_QUIT request only) host down and exit.
static _Noreturn void proc_finish(const ModuleRequest *request)
{
    proc_handler_depth = 0;
    if (proc_audio_stop != NULL) {
        proc_audio_stop();
    }
    proc_request = *request;
    if (proc_landing != NULL) {
        longjmp(*proc_landing, 1);
    }
    host_shutdown();
    exit(request->exit_code);
}

// [DR-1.0.1 #37] Step (1): a pass, then the ten slots cleared (the original's second pass in
// _cexit after the exec site's own shutdown_run_all). A quit marked meanwhile makes the request
// {MODULE_QUIT, 2}, unless a fatal of this dispatch stands (its code stays 1: CP_37 D-6).
static _Noreturn void proc_leave(const ModuleRequest *next)
{
    // A copy: the handlers may free what next points into.
    ModuleRequest request = *next;
    proc_pass();
    shutdown_init();
    if (proc_quit_marked) {
        proc_quit_marked = false;
        if (!proc_fatal_raised) {
            request = (ModuleRequest){.module = MODULE_QUIT, .exit_code = 2};
        }
    }
    proc_finish(&request);
}

// [DR-1.0.1 #37] TA-1.0.1 §4.2 (E1-E5); CP_37 D-5.
_Noreturn void proc_exec(const ModuleRequest *next)
{
    if (proc_handler_depth > 0 || next == NULL || proc_landing == NULL) {
        proc_fatal(FATAL_PORT, 0, "proc_exec");
    }
    if (next->module == MODULE_QUIT) {
        proc_exit(next->exit_code);
    }
    proc_leave(next);
}

// [DR-1.0.1 #37] TA-1.0.1 §4.2 (X1-X3); CP_37 D-5.
_Noreturn void proc_exit(int code)
{
    if (proc_handler_depth > 0) {
        proc_fatal(FATAL_PORT, 0, "proc_exit");
    }
    ModuleRequest quit = {.module = MODULE_QUIT, .exit_code = code};
    proc_leave(&quit);
}

// [DR-1.0.1 #37] TA-1.0.1.1 §4.2 While handlers run; CP_37 D-6.
void proc_quit(void)
{
    if (proc_handler_depth > 0) {
        proc_quit_marked = true;
        return;
    }
    proc_exit(2);
}

// [DR-1.0.1 #37] CP_37 D-7.
_Noreturn void proc_terminate(int code)
{
    host_shutdown();
    exit(code);
}

// ---------------------------------------------------------------------------------- fatal exits

// [DR-1.0.1 #37] For proc_fatal's debug log.
static const char *proc_kind_name(FatalKind kind)
{
    switch (kind) {
    case FATAL_ERROR_CODE:
        return "FATAL_ERROR_CODE";
    case FATAL_FILE:
        return "FATAL_FILE";
    case FATAL_PORT:
        return "FATAL_PORT";
    }
    return "unknown";
}

// [DR-1.0.1 #37] TA-1.0.1.1 §4.2's texts (AD-8; CP_37 D-8, D-9).
void proc_fatal_text(const ProcFatal *fatal, char *out, size_t size)
{
    if (out == NULL || size == 0) {
        return;
    }
    out[0] = '\0';
    if (fatal == NULL) {
        return;
    }
    // The analyzer asks for Annex K's snprintf_s, which is not portable C (TA-1.0.1 AD-24).
    // NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    switch (fatal->kind) {
    case FATAL_ERROR_CODE: {
        // The original prints its 16-bit int with %d: the recorded code's low 16 bits as a signed
        // value, wrapped explicitly (error_exit(-1) shows -1; TA-1.0.1 §4.1 Integers).
        long value = (long)(fatal->code & 0xFFFFu);
        if (value >= 0x8000L) {
            value -= 0x10000L;
        }
        snprintf(out, size, "Sorry an error occured.\nError code %ld.", value);
        break;
    }
    case FATAL_FILE:
        snprintf(out, size, "Cannot read the game file %s.", fatal->what);
        break;
    default:
        snprintf(out, size, "Internal error: %s.", fatal->what);
        break;
    }
    // NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
}

// [DR-1.0.1 #37] TA-1.0.1 §4.10, TA-1.0.1.1 §4.2; CP_37 D-7. The debug log names the fatal but not
// the box's text, so a test matching the text on stderr proves the box's own fallback. A second
// fatal is one of the same dispatch or, outside a dispatch, since the last one ended.
_Noreturn void proc_fatal(FatalKind kind, unsigned code, const char *what)
{
    if (proc_fatal_raised) {
        proc_terminate(1);
    }
    proc_fatal_raised = true;
    proc_fatal_recorded = true;
    proc_fatal_record.kind = kind;
    proc_fatal_record.code = code;
    size_t n = 0;
    if (what != NULL) {
        for (; n < sizeof proc_fatal_record.what - 1 && what[n] != '\0'; n++) {
            proc_fatal_record.what[n] = what[n];
        }
    }
    proc_fatal_record.what[n] = '\0';
    host_log("proc_fatal: %s, code %u, what '%s'", proc_kind_name(kind), code,
             proc_fatal_record.what);
    char text[160];
    proc_fatal_text(&proc_fatal_record, text, sizeof text);
    host_message_box(text);
    if (proc_handler_depth > 0) {
        // From step (2): the remaining slots are not called and all ten are cleared, so no
        // handler is re-entered.
        proc_quit_marked = false;
        shutdown_init();
        ModuleRequest quit = {.module = MODULE_QUIT, .exit_code = 1};
        proc_finish(&quit);
    }
    proc_exit(1);
}

// [DR-1.0.1 #37] Row E2 (TA-1.0.1 §4.10): the code as the original's g_error_code kept it.
// Original: SJ error_exit (CODE_09C8:0008)
_Noreturn void error_exit(int16_t code) { proc_fatal(FATAL_ERROR_CODE, (uint16_t)code, NULL); }
