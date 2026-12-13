// [DR-1.0.1 #38] Test support of module engine/input (coding plan CP_38 D-11; the pattern of
// host/host_test.h, CP_35 D-12): a public header for the unit tests and the probe only; game code
// never includes it. It shows each host event the model takes (pulled delivery hides them
// otherwise) and sets the process-lifetime BIOS keyboard state, so test cases and the probe's
// --auto checks start from a known state whatever the desk's keyboard. sjport calls none of it,
// so it links none of input_test.c.
#ifndef SJ_ENGINE_INPUT_INPUT_TEST_H
#define SJ_ENGINE_INPUT_INPUT_TEST_H

#include "host/host.h"

#include <stdint.h>

// Called by input_pump with each event it takes from host, before the model takes it. It must not
// call engine/input.
typedef void (*InputTestObserver)(const HostInput *in, void *ctx);

// Sets the observer and its context; NULL stops it.
void input_test_observe(InputTestObserver observer, void *ctx);

// The BIOS keyboard state as first created, with flags & F0h (Scroll, Num, Caps Lock, Insert):
// nothing held, the buffer empty, the Alt-keypad value 0, the last byte 0.
void input_test_bios_init(uint8_t flags);

// The BIOS flag byte (created from host_lock_flags at its first use, as input_pump does).
uint8_t input_test_bios_flags(void);

#endif
