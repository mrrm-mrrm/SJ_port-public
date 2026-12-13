// [DR-1.0.1 #129] Test support of module persist (TA-1.0.1.5 §4.6; coding plan CP_129 D-4, D-6;
// the pattern of engine/mem/mem_test.h): a public header for the unit tests only; game code never
// includes it. sjport calls none of it, so it links none of persist_test.c.
#ifndef SJ_PERSIST_PERSIST_TEST_H
#define SJ_PERSIST_PERSIST_TEST_H

#include <stdint.h>

// The next persist_write_all's failures. Its calls are numbered from 1: each open 'w', each
// file_write, each rename, each removal and each backup's whole read. n 0 or less, or count 0:
// none fails. count > 0: calls n to n + count - 1 fail. count < 0 (a full disk): from call n on,
// each open 'w' and each write fails until -count have failed; every other call succeeds. A failed
// call makes no file-layer call and returns what the host's failure would. The setting serves the
// next persist_write_all only, which takes and clears it at its start.
void persist_test_fail_at(int16_t n, int16_t count);

// How many calls of the last persist_write_all failed without persist_test_fail_at.
int16_t persist_test_refused(void);

#endif
