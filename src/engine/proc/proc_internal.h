// [DR-1.0.1 #42] Private to engine/proc (not in its HEADERS): what proc.c and proc_test.c share
// (coding plan CP_42 D-3; the pattern of engine/draw/draw_internal.h).
#ifndef SJ_ENGINE_PROC_PROC_INTERNAL_H
#define SJ_ENGINE_PROC_PROC_INTERNAL_H

#include "engine/proc/proc.h"

#include <stddef.h>

// The resets in the order proc_add_reset added them, and their number in *count; NULL when none
// was added.
const ProcHook *proc_reset_list(size_t *count);

#endif
