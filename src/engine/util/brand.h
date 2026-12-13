// [DR-1.0.1 #41] [DR-1.0.1 #45] Public header of module engine/util for game code: Borland's random
// stream and DOS time, TA-1.0.1 §4.5's block as written (TA-1.0.1.1 §4.6; coding plan CP_41 D-1).
// It needs <stdint.h> only. The pointers are never NULL: every caller passes &g_rand or a local.
// #45 adds TA-1.0.1.1 §4.6's traced forms after brand_srand's and brand_rand's declarations, so
// every file that can call them gets the macros (clarified 2026-11-04; coding plan CP_45 D-7).
#ifndef SJ_ENGINE_UTIL_BRAND_H
#define SJ_ENGINE_UTIL_BRAND_H

#include <stdint.h>

// A local date and time as DOS's getdate and gettime give it.
typedef struct DosDateTime {
    uint16_t year;
    uint8_t month, day, hour, minute, second, hundredths;
} DosDateTime;

// One stream of Borland's generator: g_rand_seed, initially 1.
typedef struct BorlandRand {
    uint32_t seed;
} BorlandRand;

// srand: the seed becomes the 16-bit value (its high word 0).
void brand_srand(BorlandRand *r, uint16_t seed);

// rand: seed = seed * 0x015A4E35 + 1; returns (seed >> 16) & 0x7FFF. Reads and writes only *r.
int16_t brand_rand(BorlandRand *r);

// [DR-1.0.1 #45] TA-1.0.1.1 §4.6's traced forms (AD-16): in trace builds a call of brand_rand or
// brand_srand does the plain operation on r, then records a draw or seed row of rand.tsv under the
// caller's __func__. util.c defines the plain functions under parenthesized names.
#ifdef SJPORT_TRACE
int16_t brand_rand_traced(BorlandRand *r, const char *caller);
void brand_srand_traced(BorlandRand *r, uint16_t seed, const char *caller);
#define brand_rand(r) brand_rand_traced((r), __func__)
#define brand_srand(r, s) brand_srand_traced((r), (s), __func__)
#endif

// time()'s conversion: dostounix with timezone 18000 and Borland's daylight rule (no TZ); the
// hundredths are ignored. Every input gives a defined result (TA-1.0.1.1 AD-18 (h)).
uint32_t dos_time(const DosDateTime *local);

#endif
