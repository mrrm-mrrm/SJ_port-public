// [DR-1.0.1 #27] [DR-1.0.1 #53] Module engine/mem: the game's allocator (TA-1.0.1 §3; TA-1.0.1.2
// §4.1, AD-2, AD-13, AD-16; coding plan CP_53 D-1, D-3 to D-5, D-9). Each block is one calloc of a
// header and the data; the headers link the live blocks into one list, most recent first, which
// mem_free walks to tell a live block from any other pointer and mem_reset frees. Everything runs
// on the main thread (TA-1.0.1.2 §7), so there is no lock. The layer is platform, so no function
// here traces (TA-1.0.1 §4.1). The original: SJ_decomp src/common/mem.c over Borland's far heap
// (docs/analysis/rtl.md "Far heap"). The #27 anchor's check of AD-1's standard stays.
#include "engine/mem/mem.h"
#include "mem_internal.h"

#include "engine/trace/trace.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #53] D-3: a header and any 32-bit size fit in size_t, so calloc's size never wraps (a
// run-time test would always be false on x64).
_Static_assert(SIZE_MAX - sizeof(MemHeader) >= UINT32_MAX, "CP_53 D-3: the whole 32-bit size");

// [DR-1.0.1 #53] D-1, D-2.
MemHeader *mem_live_head;
int mem_fail_countdown;

// [DR-1.0.1 #53] D-1: a block's data, right after its header.
static void *mem_data(MemHeader *header) { return header + 1; }

// [DR-1.0.1 #53] D-3: NULL for a size of 0 (farmalloc), before the test countdown, which counts
// only allocations; then one zeroed block of the header and the whole size (AD-13 (b); calloc's
// zeros are the original's memset), put at the head of the live list.
// Original: SJ mem_alloc (CODE_0AB4:0055)
void *mem_alloc(const char *name, uint32_t size)
{
    (void)name;
    if (size == 0) {
        return NULL;
    }
    if (mem_fail_countdown > 0) {
        mem_fail_countdown--;
        if (mem_fail_countdown == 0) {
            return NULL;
        }
    }
    MemHeader *header = calloc(1, sizeof(MemHeader) + (size_t)size);
    if (header == NULL) {
        return NULL;
    }
    header->next = mem_live_head;
    mem_live_head = header;
    return mem_data(header);
}

// [DR-1.0.1 #53] D-4: NULL does nothing (farfree). A listed block is unlinked and freed, and
// nothing is kept under name (AD-2). Any other pointer is compared by == only, never read, and left
// as it is (AD-13 (c)).
// Original: SJ mem_free (CODE_0AB4:008F)
void mem_free(void *block, const char *name)
{
    (void)name;
    if (block == NULL) {
        return;
    }
    for (MemHeader **link = &mem_live_head; *link != NULL; link = &(*link)->next) {
        MemHeader *header = *link;
        if (mem_data(header) == block) {
            *link = header->next;
            free(header);
            return;
        }
    }
    SJ_LOG("mem_free: %p is not a live block", block);
}

// [DR-1.0.1 #53] D-4.
// Original: SJ mem_free_wrapper (CODE_0AB4:00FA)
void mem_free_wrapper(void *block, const char *name) { mem_free(block, name); }

// [DR-1.0.1 #53] D-5 (AD-16): every listed block freed and the list emptied; the test countdown
// stays. Port-only: the original's blocks went with its program image.
void mem_reset(void)
{
    MemHeader *header = mem_live_head;
    mem_live_head = NULL;
    while (header != NULL) {
        MemHeader *next = header->next;
        free(header);
        header = next;
    }
}
