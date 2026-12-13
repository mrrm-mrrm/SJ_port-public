// [DR-1.0.1 #27] [DR-1.0.1 #41] [DR-1.0.1 #45] [DR-1.0.1 #74] [DR-1.0.1 #107] Public header of
// module engine/util: Borland's rand, srand, time and qsort (TA-1.0.1.1 §4.6; TA-1.0.1 §3, §4.5),
// beside brand.h's stream and DOS time. brand.h holds §4.6's traced forms (brand_rand_traced,
// brand_srand_traced and their macros under SJPORT_TRACE). #74 adds TA-1.0.1.3 §4.4's maths, dice
// and XOR decoders (util_maths.c); #107 Borland's strupr (TA-1.0.1.4 §4.9, AD-11).
#ifndef SJ_ENGINE_UTIL_UTIL_H
#define SJ_ENGINE_UTIL_UTIL_H

#include <stdint.h>

#include "engine/util/brand.h"

// [DR-1.0.1 #41] The process's stream; util_reset sets its seed to 1 (TA-1.0.1 §4.5).
extern BorlandRand g_rand;

// [DR-1.0.1 #41] time(): host_local_time, then dos_time; the value also goes to *timer when timer
// is not NULL. Each call reads host's clock.
int32_t brand_time(int32_t *timer);

// [DR-1.0.1 #41] qsort's comparator: its result is tested as a signed 16-bit value.
typedef int16_t (*BrandCompare)(const void *a, const void *b);

// [DR-1.0.1 #41] Borland's qsort: nelem elements of width bytes from base, in its order of equal
// elements (GD-1.0.1 RL-5); width 0 does nothing.
void brand_qsort(void *base, uint16_t nelem, uint16_t width, BrandCompare fcmp);

// [DR-1.0.1 #74] TA-1.0.1.3 §4.4's block as written (coding plan CP_74 D-1): fixed point (angles in
// 1024ths of a circle, values in 4.12), the integer square root, the distance estimate, dice on a
// caller's stream (AD-7), the XOR decoders and str_trim_right, in util_maths.c; g_sprintf_buf, the
// games' shared formatting buffer, in util.c.
typedef struct DICE {
    uint8_t sides, count, bonus;
} DICE;
extern const int16_t *const g_sin_table, *const g_asin_table,
                                             *const g_tan_table; /* 257, 513, 513 */
int16_t fix_sin(int16_t angle);
int16_t fix_cos(int16_t angle);
int16_t fix_mul(int16_t a, int16_t b);
int16_t fix_asin(uint16_t x);
uint32_t isqrt_long(uint32_t n);
int32_t dist_approx(int32_t a, int32_t b);
int16_t dice_roll(BorlandRand *rng, const DICE *dice);
char *xor_decode_record(char *rec);
char *xor_decode_text(char *buf, int16_t len);
char *str_trim_right(char *s);
extern char g_sprintf_buf[256];

// [DR-1.0.1 #107] Borland's strupr in the C locale: a-z upper-cased up to the NUL, every other
// byte (80h-FFh included) kept; returns s (TA-1.0.1.4 §4.9, AD-11).
char *brand_strupr(char *s);

// [DR-1.0.1 #41] [DR-1.0.1 #74] The program image of engine/util: g_rand's seed 1 (TA-1.0.1.1
// §4.2's resets) and g_sprintf_buf's 256 zero bytes (TA-1.0.1.3 §4.11).
void util_reset(void);

#endif
