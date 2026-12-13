// [DR-1.0.1 #42] engine/proc's test support (engine/proc/proc_test.h; coding plan CP_42 D-3): its
// own object file, which sjport never references, so it links none of it. Port-only code.
#include "engine/proc/proc_test.h"
#include "proc_internal.h"

size_t proc_test_resets(ProcHook *out, size_t max)
{
    size_t count = 0;
    const ProcHook *list = proc_reset_list(&count);
    for (size_t i = 0; i < count && i < max; i++) {
        out[i] = list[i];
    }
    return count;
}
