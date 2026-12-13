// [DR-1.0.1 #27] [DR-1.0.1 #53] Public header of module engine/mem: the game's allocator (TA-1.0.1
// §3; TA-1.0.1.2 §4.1). #53 gives it row M1's mem_alloc, mem_free and mem_free_wrapper over the C
// library's heap (row M2; VMEM and its cache, rows M3 and M4, are dropped: AD-2) and the port-only
// mem_reset (coding plan CP_53 D-3 to D-5). The tests reach the live blocks and an injected failure
// through engine/mem/mem_test.h.
#ifndef SJ_ENGINE_MEM_MEM_H
#define SJ_ENGINE_MEM_MEM_H

#include <stdint.h>

// [DR-1.0.1 #53] A zero-filled block of the whole 32-bit size (TA-1.0.1.2 AD-13 (b)), recorded as
// live; NULL for a size of 0 (the original's farmalloc) or when it cannot be had, which the
// callers check (error_exit). name is not used; the original's third argument, always 0, is
// dropped.
void *mem_alloc(const char *name, uint32_t size);

// [DR-1.0.1 #53] Frees a live block; NULL does nothing (farfree). Any other pointer is left as it
// is and logged in debug builds (TA-1.0.1.2 AD-13 (c)). name is ignored: nothing is kept under it
// (AD-2).
void mem_free(void *block, const char *name);

// [DR-1.0.1 #53] mem_free(block, name).
void mem_free_wrapper(void *block, const char *name);

// [DR-1.0.1 #53] Frees every live block (TA-1.0.1.2 AD-16): app_start adds it to the resets, which
// app_dispatch runs before each module's entry and at MODULE_QUIT. So no engine module's process
// state may come from mem_alloc: every switch and the quit free it (TA-1.0.1.2 §4.1).
void mem_reset(void);

#endif
