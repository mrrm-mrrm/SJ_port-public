// [DR-1.0.1 #46] Private to module app (not in its HEADERS): the replay script and its parser
// (TA-1.0.1.1 §4.9, clarified 2026-11-04; TA-1.0.1 §4.11; coding plan CP_46 D-1, D-3). It parses a
// buffer with no SDL and no host call; the types it fills are engine/proc's and host's. Built only
// with SJPORT_REPLAY. Port-only code: no original function.
// [DR-1.0.1 #201] The frames and wait lines (TA-1.0.1.1 §4.9 as amended 2026-11-28; coding plan
// CP_201 D-6).
#ifndef SJ_APP_REPLAY_SCRIPT_H
#define SJ_APP_REPLAY_SCRIPT_H

#include "engine/proc/proc.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// A name of a shot or collect: 1 to 64 bytes.
enum { REPLAY_NAME_MAX = 64 };

// The at and end lines.
typedef enum ReplayLineKind {
    REPLAY_KEY,     /* the make, then the break */
    REPLAY_KEYDOWN, /* the make */
    REPLAY_KEYUP,   /* the break */
    REPLAY_SHOT,
    REPLAY_COLLECT,
    REPLAY_END
} ReplayLineKind;

typedef struct ReplayLine {
    ReplayLineKind kind;
    uint32_t tick;
    uint8_t scan;                   /* the keys: the set-1 make code, 01h-53h */
    char name[REPLAY_NAME_MAX + 1]; /* shot and collect: NUL-terminated */
} ReplayLine;

// sync <n> <tick>.
typedef struct ReplaySync {
    uint32_t n;
    uint32_t tick;
} ReplaySync;

// [DR-1.0.1 #201] A wait's function: 1 to 64 of A-Z a-z 0-9 _.
enum { REPLAY_FUNCTION_MAX = 64 };

// [DR-1.0.1 #201] wait <n> <function> <tick> (TA-1.0.1.1 §4.9, amended for #199; CP_201 D-6).
typedef struct ReplayWait {
    uint32_t n;
    char function[REPLAY_FUNCTION_MAX + 1]; /* NUL-terminated */
    uint32_t tick;
} ReplayWait;

typedef struct ReplayScript {
    ModuleRequest start; /* the first module and its parameters */
    HostDateTime clock;  /* the clock line, else 08:00:00 06-01-1993 */
    ReplayLine *lines;   /* the at and end lines in file order: ticks never decrease */
    size_t line_count;
    ReplaySync *syncs; /* n from 1 and rising */
    size_t sync_count;
    size_t shot_count;    /* the shot lines among lines */
    size_t collect_count; /* the collect lines among lines */
    uint8_t frames;       /* [DR-1.0.1 #201] the frames line's n, else 1 */
    ReplayWait *waits;    /* [DR-1.0.1 #201] n rising */
    size_t wait_count;
} ReplayScript;

// What a script breaks; CP_46 D-3's messages (replay_script_message).
typedef enum ReplayScriptProblem {
    REPLAY_SCRIPT_OK,
    REPLAY_SCRIPT_NO_MEMORY, /* line 0 */
    REPLAY_SCRIPT_NO_START,  /* line 0: no command at all */
    REPLAY_SCRIPT_START_FIRST,
    REPLAY_SCRIPT_START_FORM,
    REPLAY_SCRIPT_CLOCK_PLACE,
    REPLAY_SCRIPT_CLOCK_FORM,
    REPLAY_SCRIPT_UNKNOWN_COMMAND, /* field: the word */
    REPLAY_SCRIPT_AT_FORM,
    REPLAY_SCRIPT_KEY_CODE,  /* field: <K> */
    REPLAY_SCRIPT_NAME,      /* field: the name */
    REPLAY_SCRIPT_RESERVED,  /* field: the name */
    REPLAY_SCRIPT_DUPLICATE, /* field: the name */
    REPLAY_SCRIPT_TICKS,
    REPLAY_SCRIPT_SYNC_FORM,
    REPLAY_SCRIPT_END_FORM,
    REPLAY_SCRIPT_END_LAST,
    REPLAY_SCRIPT_FRAMES_FORM,   /* [DR-1.0.1 #201] */
    REPLAY_SCRIPT_FRAMES_PLACE,  /* [DR-1.0.1 #201] */
    REPLAY_SCRIPT_WAIT_FORM,     /* [DR-1.0.1 #201] */
    REPLAY_SCRIPT_WAIT_FUNCTION, /* [DR-1.0.1 #201] field: the function */
    REPLAY_SCRIPT_WAIT_TRACE     /* [DR-1.0.1 #201] only without SJPORT_TRACE */
} ReplayScriptProblem;

typedef struct ReplayScriptError {
    ReplayScriptProblem problem;
    size_t line;       /* from 1, blank and comment lines counted; 0 when none applies */
    const char *field; /* into the parsed buffer, or NULL */
    size_t field_len;
} ReplayScriptError;

// Parses size bytes of text (any bytes, NUL included). True with *out filled (free it with
// replay_script_free); false with *err set and *out empty.
bool replay_script_parse(const char *text, size_t size, ReplayScript *out, ReplayScriptError *err);

// Frees what a parse allocated and empties the script; NULL does nothing.
void replay_script_free(ReplayScript *script);

// A problem's message is *before, then the error's field (when the problem names one), then *after.
void replay_script_message(ReplayScriptProblem problem, const char **before, const char **after);

#endif
