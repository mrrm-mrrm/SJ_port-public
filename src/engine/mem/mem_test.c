// [DR-1.0.1 #53] engine/mem's test support (engine/mem/mem_test.h; coding plan CP_53 D-2): its own
// object file, which sjport never references, so it links none of it. Port-only code.
#include "engine/mem/mem_test.h"
#include "mem_internal.h"

#include <stddef.h>

size_t mem_test_live(void)
{
    size_t count = 0;
    for (const MemHeader *header = mem_live_head; header != NULL; header = header->next) {
        count++;
    }
    return count;
}

void mem_test_fail_alloc(int n) { mem_fail_countdown = n > 0 ? n : 0; }
