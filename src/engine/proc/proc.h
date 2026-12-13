// [DR-1.0.1 #27] [DR-1.0.1 #37] Public header of module engine/proc: the module switch, the
// shutdown registry, the per-module resets and fatal exits (TA-1.0.1 §3, §4.2, §4.10; TA-1.0.1.1
// §4.2, AD-7). The module entries are declared in their modules' headers (game/title, game/space,
// game/deck), so engine/proc names no game module (TA-1.0.1.1 AD-1).
#ifndef SJ_ENGINE_PROC_PROC_H
#define SJ_ENGINE_PROC_PROC_H

#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>

// [DR-1.0.1 #37] TA-1.0.1 §4.2: GD §5's state model; E1-E5 and X1-X3 are those of
// SJ:exe-flow.md "The chain".
typedef enum { MODULE_SJ, MODULE_SF3, MODULE_OTC, MODULE_QUIT } ModuleId;

typedef struct ModuleRequest {
    ModuleId module;
    int16_t sf3_start_mode; /* MODULE_SF3: 3 from SJ, 2 and 4-9 from OTC */
    uint8_t otc_our_type;   /* MODULE_OTC: argv[2] */
    uint8_t otc_enemy_type; /* argv[3]; 99 the citadel */
    uint8_t otc_refusal;    /* argv[4]: 0 or 100 */
    int exit_code;          /* MODULE_QUIT: the process's exit code */
} ModuleRequest;

// Where the original calls execl (E1-E5): the handlers (slot 9 down to 0, then the ten slots
// cleared), the audio stop, then the dispatcher runs the next module. A NULL request, no
// dispatcher, or a call while handlers run is proc_fatal(FATAL_PORT, 0, "proc_exec"); a
// MODULE_QUIT request is proc_exit(exit_code).
_Noreturn void proc_exec(const ModuleRequest *next);

// X1-X3, the window closed, Ctrl+Shift+Esc (2): as proc_exec, the dispatcher then returning the
// code. Without a dispatcher: the handlers, the audio stop, host_shutdown, exit(code). A call
// while handlers run is proc_fatal(FATAL_PORT, 0, "proc_exit").
_Noreturn void proc_exit(int code);

// The original's ten slots (src/common/shutdown.c): the lowest free slot takes the handler and its
// name (kept, never read); nothing when all ten are held or the handler is NULL.
void shutdown_register(void (*handler)(void), const char *name);

// Clears the lowest slot holding the handler; nothing when none does or the handler is NULL.
void shutdown_unregister(void (*handler)(void));

// [DR-1.0.1 #37] TA-1.0.1 §4.10.
typedef enum { FATAL_ERROR_CODE, FATAL_FILE, FATAL_PORT } FatalKind;

// Records the fatal, shows GD:FL-8's box (its text on stderr under SDL's dummy driver), then
// proc_exit(1); raised while handlers run, the remaining slots are not called and all ten are
// cleared. A second fatal in one dispatch (outside a dispatch: since the last one ended) is
// proc_terminate(1), with no box.
_Noreturn void proc_fatal(FatalKind kind, unsigned code, const char *what);

// [DR-1.0.1 #37] TA-1.0.1.1 §4.2's additions.
typedef void (*ProcHook)(void);

// Appends a per-module reset; NULL and a hook already added are ignored.
void proc_add_reset(ProcHook reset);

// Every reset, in the order added.
void proc_run_resets(void);

// U§4.2 step 2's audio stop (C12); NULL clears it.
void proc_set_audio_stop(ProcHook stop);

// With a landing, starts a dispatch: proc_exec and proc_exit land there; the fatal record, the
// quit mark and the handlers' state are cleared (the slots, resets and audio stop kept). NULL ends
// the dispatch: the fatal record stays readable, and the next fatal is a first one.
void proc_begin_dispatch(jmp_buf *landing);

// The request that ended the last module (proc's own copy).
const ModuleRequest *proc_next(void);

// The quit handler: proc_exit(2); while handlers run, a mark that ends the pass with
// proc_exit(2), or turns the exit in progress into proc_exit(2) unless a fatal stands.
void proc_quit(void);

// At once: no handler, no audio stop, host_shutdown, exit(code).
_Noreturn void proc_terminate(int code);

// Row E2: proc_fatal(FATAL_ERROR_CODE, (uint16_t)code, NULL).
_Noreturn void error_exit(int16_t code);

// Clears the ten slots (lib_init).
void shutdown_init(void);

// Calls the held slots from 9 down to 0, each read when the pass reaches it; they stay registered.
void shutdown_run_all(void);

// Does nothing: holds a platform handler's slot (TA-1.0.1.1 §4.8). Its address is its identity.
void proc_placeholder_handler(void);

typedef struct ProcFatal {
    FatalKind kind;
    unsigned code;
    char what[64];
} ProcFatal;

// The last fatal recorded since the current or last dispatch started; NULL when none.
const ProcFatal *proc_last_fatal(void);

// The box's text of a fatal (TA-1.0.1.1 §4.2), NUL-terminated and truncated to size.
void proc_fatal_text(const ProcFatal *fatal, char *out, size_t size);

#endif
