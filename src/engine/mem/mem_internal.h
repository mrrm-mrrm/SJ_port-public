// [DR-1.0.1 #53] Private to engine/mem (not in its HEADERS): what mem.c and mem_test.c share
// (coding plan CP_53 D-1, D-2; the pattern of engine/draw/draw_internal.h).
#ifndef SJ_ENGINE_MEM_MEM_INTERNAL_H
#define SJ_ENGINE_MEM_MEM_INTERNAL_H

// A block's header, right before the data mem_alloc returns: the live list's link. The union with
// the most aligned fundamental types makes the header's size a multiple of the strictest
// fundamental alignment, so the data after it keeps the alignment calloc gives. MSVC's C library
// has no max_align_t in C (only <cstddef> for C++), so the union names those types itself.
typedef union MemHeader {
    union MemHeader *next;
    long double align_ld;
    long long align_ll;
    void *align_p;
    void (*align_fn)(void);
} MemHeader;

// The live blocks, most recent first; NULL when there is none.
extern MemHeader *mem_live_head;

// The test countdown (mem_test_fail_alloc): 0, no failure; n > 0, the n-th allocation of a nonzero
// size from now fails.
extern int mem_fail_countdown;

#endif
