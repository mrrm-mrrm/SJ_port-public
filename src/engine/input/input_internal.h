// [DR-1.0.1 #38] Private to engine/input (not in its HEADERS): what input.c, input_bios.c and
// input_test.c share (coding plan CP_38 D-1, S2). The BIOS keyboard state lives for the process
// (TA-1.0.1.1 §4.3): created at its first use with the host's lock flags, then changed by the
// bytes the BIOS step is given and, for Scroll, Num and Caps Lock, by each focus gain (D-15).
#ifndef SJ_ENGINE_INPUT_INPUT_INTERNAL_H
#define SJ_ENGINE_INPUT_INPUT_INTERNAL_H

#include "engine/input/input_test.h"

#include <stdbool.h>
#include <stdint.h>

// Creates the BIOS state if this is its first use in the process (D-4).
void input_bios_ensure(void);

// The BIOS state as first created, with these lock and Insert flags (flags & F0h): nothing held,
// the buffer empty, the Alt value 0, the last byte 0.
void input_bios_init(uint8_t flags);

// The BIOS's INT 9 for one byte (scan, | 80h for a break), e0 only under passthrough: the shift
// and lock flags, held keys, the Alt-keypad value, one word into the 15-word buffer (D-4, D-5).
void input_bios_step(uint8_t byte, bool e0);

// A focus gain (CP_38 D-15): Scroll, Num and Caps Lock become locks & 70h; Insert,
// the held keys (so bits 0-3), the buffer, the Alt value and the last byte stay. The state is
// created first if this is its first use.
void input_bios_set_locks(uint8_t locks);

// Removes the oldest word of the buffer (AH << 8 | AL); false when it is empty.
bool input_bios_pop(uint16_t *word);

// Empties the buffer.
void input_bios_clear(void);

#ifdef SJPORT_REPLAY
// [DR-1.0.1 #201] The words in the buffer (0-15), for input_flush's hook (CP_201 D-9).
uint16_t input_bios_count(void);
#endif

// The BIOS flag byte: bit 0 right Shift, 1 left Shift, 2 Ctrl, 3 Alt (held), 4 Scroll, 5 Num,
// 6 Caps Lock, 7 Insert (toggled).
uint8_t input_bios_flags(void);

// The "port 60h" byte: the last key byte the keyboard delivered, kbd_poll's scan (D-3).
uint8_t input_bios_last_byte(void);
void input_bios_set_last_byte(uint8_t byte);

// The test observer (engine/input/input_test.h): called with each event input_pump takes, before
// the model; NULL when none.
extern InputTestObserver input_observer;
extern void *input_observer_ctx;

#endif
