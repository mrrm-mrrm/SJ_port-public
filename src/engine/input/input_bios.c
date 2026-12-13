// [DR-1.0.1 #38] engine/input's BIOS keyboard (TA-1.0.1.1 §4.3 "BIOS translation", AD-4; coding
// plan CP_38 D-4, D-5, D-15): the AT BIOS's INT 9 as INT 16h AH=00h returns its keys, US layout,
// over the bytes the keyboard path hands it, its lock bits set again at each focus gain. The
// original chained to the machine's BIOS, which is not in SJ_decomp: this is the TA's table, not a
// port of game code. The state lives for the process, as the BIOS data area did across the three
// programs.
#include "input_internal.h"

#include "host/host.h"

#include <stdbool.h>
#include <stdint.h>

enum {
    BIOS_BUFFER = 15, /* the AT BIOS's 16-word ring keeps 15 keys */
    BIOS_ROWS = 0x59, /* bytes 00h-58h; the rest have no row */
    BIOS_SHIFT_RIGHT = 0x01,
    BIOS_SHIFT_LEFT = 0x02,
    BIOS_CTRL = 0x04,
    BIOS_ALT = 0x08,
    BIOS_SCROLL = 0x10,
    BIOS_NUM = 0x20,
    BIOS_CAPS = 0x40,
    BIOS_INSERT = 0x80,
    BIOS_TOGGLES = 0xF0,
};

typedef enum BiosClass { BIOS_NONE, BIOS_OTHER, BIOS_LETTER, BIOS_KEYPAD } BiosClass;

// One row of the table: the words (AH << 8 | AL; 0 = no key) of the Plain, Shift, Ctrl and Alt
// columns. Keypad rows hold the navigation word in plain, the numeric word in shift, the Ctrl word
// in ctrl, and nothing in alt (digits accumulate).
typedef struct BiosRow {
    uint8_t cls;
    uint16_t plain, shift, ctrl, alt;
} BiosRow;

#define K(ah, al) ((uint16_t)(((ah) << 8) | (al)))
#define OTHER(p, s, c, a) {BIOS_OTHER, (p), (s), (c), (a)}
// A letter with code `code` and lower-case character c: upper case under Shift, 01h-1Ah under
// Ctrl, AH = code under Alt; Caps Lock swaps Plain and Shift.
#define LETTER(code, c)                                                                            \
    {BIOS_LETTER, K(code, c), K(code, (c) - 0x20), K(code, (c) - 0x60), K(code, 0)}
// F1-F10: AH 3Bh-44h, Shift 54h-5Dh, Ctrl 5Eh-67h, Alt 68h-71h.
#define FKEY(code) OTHER(K(code, 0), K((code) + 0x19, 0), K((code) + 0x23, 0), K((code) + 0x2D, 0))
#define KEYPAD(nav, num, ctrl) {BIOS_KEYPAD, (nav), (num), (ctrl), 0}

static const BiosRow bios_rows[BIOS_ROWS] = {
    // Esc 01h, Backspace 0Eh, Tab 0Fh, Enter 1Ch, Space 39h: 1Bh, 08h, 09h, 0Dh, 20h; Shift Tab
    // AH 0Fh; Ctrl 1Bh, 7Fh, -, 0Ah, 20h; Alt only Space.
    [0x01] = OTHER(K(0x01, 0x1B), K(0x01, 0x1B), K(0x01, 0x1B), 0),
    // Digits 02h-0Bh: 1...0, !@#$%^&*(); Ctrl 2 AH 03h, 6 1Eh, others -; Alt AH 78h-81h.
    [0x02] = OTHER(K(0x02, '1'), K(0x02, '!'), 0, K(0x78, 0)),
    [0x03] = OTHER(K(0x03, '2'), K(0x03, '@'), K(0x03, 0), K(0x79, 0)),
    [0x04] = OTHER(K(0x04, '3'), K(0x04, '#'), 0, K(0x7A, 0)),
    [0x05] = OTHER(K(0x05, '4'), K(0x05, '$'), 0, K(0x7B, 0)),
    [0x06] = OTHER(K(0x06, '5'), K(0x06, '%'), 0, K(0x7C, 0)),
    [0x07] = OTHER(K(0x07, '6'), K(0x07, '^'), K(0x07, 0x1E), K(0x7D, 0)),
    [0x08] = OTHER(K(0x08, '7'), K(0x08, '&'), 0, K(0x7E, 0)),
    [0x09] = OTHER(K(0x09, '8'), K(0x09, '*'), 0, K(0x7F, 0)),
    [0x0A] = OTHER(K(0x0A, '9'), K(0x0A, '('), 0, K(0x80, 0)),
    [0x0B] = OTHER(K(0x0B, '0'), K(0x0B, ')'), 0, K(0x81, 0)),
    // - 0Ch, = 0Dh: - =, _ +, Ctrl 1Fh and -, Alt AH 82h, 83h.
    [0x0C] = OTHER(K(0x0C, '-'), K(0x0C, '_'), K(0x0C, 0x1F), K(0x82, 0)),
    [0x0D] = OTHER(K(0x0D, '='), K(0x0D, '+'), 0, K(0x83, 0)),
    // Backspace, Tab (Esc's row).
    [0x0E] = OTHER(K(0x0E, 0x08), K(0x0E, 0x08), K(0x0E, 0x7F), 0),
    [0x0F] = OTHER(K(0x0F, 0x09), K(0x0F, 0), 0, 0),
    // Letters 10h-19h.
    [0x10] = LETTER(0x10, 'q'),
    [0x11] = LETTER(0x11, 'w'),
    [0x12] = LETTER(0x12, 'e'),
    [0x13] = LETTER(0x13, 'r'),
    [0x14] = LETTER(0x14, 't'),
    [0x15] = LETTER(0x15, 'y'),
    [0x16] = LETTER(0x16, 'u'),
    [0x17] = LETTER(0x17, 'i'),
    [0x18] = LETTER(0x18, 'o'),
    [0x19] = LETTER(0x19, 'p'),
    // [ 1Ah, ] 1Bh, \ 2Bh: [ ] \, { } |, Ctrl 1Bh 1Dh 1Ch, Alt -.
    [0x1A] = OTHER(K(0x1A, '['), K(0x1A, '{'), K(0x1A, 0x1B), 0),
    [0x1B] = OTHER(K(0x1B, ']'), K(0x1B, '}'), K(0x1B, 0x1D), 0),
    // Enter (Esc's row).
    [0x1C] = OTHER(K(0x1C, 0x0D), K(0x1C, 0x0D), K(0x1C, 0x0A), 0),
    // Letters 1Eh-26h.
    [0x1E] = LETTER(0x1E, 'a'),
    [0x1F] = LETTER(0x1F, 's'),
    [0x20] = LETTER(0x20, 'd'),
    [0x21] = LETTER(0x21, 'f'),
    [0x22] = LETTER(0x22, 'g'),
    [0x23] = LETTER(0x23, 'h'),
    [0x24] = LETTER(0x24, 'j'),
    [0x25] = LETTER(0x25, 'k'),
    [0x26] = LETTER(0x26, 'l'),
    // ; 27h, ' 28h, ` 29h, , 33h, . 34h, / 35h: the character, : " ~ < > ?, Ctrl and Alt -.
    [0x27] = OTHER(K(0x27, ';'), K(0x27, ':'), 0, 0),
    [0x28] = OTHER(K(0x28, '\''), K(0x28, '"'), 0, 0),
    [0x29] = OTHER(K(0x29, '`'), K(0x29, '~'), 0, 0),
    // \ ([ 1Ah's row).
    [0x2B] = OTHER(K(0x2B, '\\'), K(0x2B, '|'), K(0x2B, 0x1C), 0),
    // Letters 2Ch-32h.
    [0x2C] = LETTER(0x2C, 'z'),
    [0x2D] = LETTER(0x2D, 'x'),
    [0x2E] = LETTER(0x2E, 'c'),
    [0x2F] = LETTER(0x2F, 'v'),
    [0x30] = LETTER(0x30, 'b'),
    [0x31] = LETTER(0x31, 'n'),
    [0x32] = LETTER(0x32, 'm'),
    // , . / (; 27h's row).
    [0x33] = OTHER(K(0x33, ','), K(0x33, '<'), 0, 0),
    [0x34] = OTHER(K(0x34, '.'), K(0x34, '>'), 0, 0),
    [0x35] = OTHER(K(0x35, '/'), K(0x35, '?'), 0, 0),
    // Keypad * 37h: *, *, -, -.
    [0x37] = OTHER(K(0x37, '*'), K(0x37, '*'), 0, 0),
    // Space (Esc's row).
    [0x39] = OTHER(K(0x39, ' '), K(0x39, ' '), K(0x39, ' '), K(0x39, ' ')),
    // F1-F10 3Bh-44h.
    [0x3B] = FKEY(0x3B),
    [0x3C] = FKEY(0x3C),
    [0x3D] = FKEY(0x3D),
    [0x3E] = FKEY(0x3E),
    [0x3F] = FKEY(0x3F),
    [0x40] = FKEY(0x40),
    [0x41] = FKEY(0x41),
    [0x42] = FKEY(0x42),
    [0x43] = FKEY(0x43),
    [0x44] = FKEY(0x44),
    // Keypad 47h-53h: navigation AH = code (4Ah -, 4Eh +, 4Ch -); numeric 7 8 9 - 4 5 6 + 1 2 3
    // 0 .; Ctrl Home 77h, PgUp 84h, Left 73h, Right 74h, End 75h, PgDn 76h, others -.
    [0x47] = KEYPAD(K(0x47, 0), K(0x47, '7'), K(0x77, 0)),
    [0x48] = KEYPAD(K(0x48, 0), K(0x48, '8'), 0),
    [0x49] = KEYPAD(K(0x49, 0), K(0x49, '9'), K(0x84, 0)),
    [0x4A] = KEYPAD(K(0x4A, '-'), K(0x4A, '-'), 0),
    [0x4B] = KEYPAD(K(0x4B, 0), K(0x4B, '4'), K(0x73, 0)),
    [0x4C] = KEYPAD(0, K(0x4C, '5'), 0),
    [0x4D] = KEYPAD(K(0x4D, 0), K(0x4D, '6'), K(0x74, 0)),
    [0x4E] = KEYPAD(K(0x4E, '+'), K(0x4E, '+'), 0),
    [0x4F] = KEYPAD(K(0x4F, 0), K(0x4F, '1'), K(0x75, 0)),
    [0x50] = KEYPAD(K(0x50, 0), K(0x50, '2'), 0),
    [0x51] = KEYPAD(K(0x51, 0), K(0x51, '3'), K(0x76, 0)),
    [0x52] = KEYPAD(K(0x52, 0), K(0x52, '0'), 0),
    [0x53] = KEYPAD(K(0x53, 0), K(0x53, '.'), 0),
    // 1Dh, 2Ah, 36h, 38h, 3Ah, 45h, 46h (shifts and locks), 54h-58h (56h unlisted, F11, F12):
    // no row.
};

// The digit of keypad 47h-53h under Alt; -1 for -, + and . (R-1: no key).
static const int8_t bios_keypad_digit[13] = {7, 8, 9, -1, 4, 5, 6, -1, 1, 2, 3, 0, -1};

typedef struct BiosState {
    bool created;
    uint8_t toggles;  /* BIOS_TOGGLES bits */
    uint8_t held[32]; /* one bit per byte as the step sees it, | 80h with E0 */
    uint16_t buffer[BIOS_BUFFER];
    int head, count;
    uint8_t alt_value; /* Alt + keypad digits, mod 256 */
    uint8_t last_byte; /* port 60h */
} BiosState;

static BiosState bios;

static bool bios_held(unsigned index) { return (bios.held[index / 8] & (1u << (index % 8))) != 0; }

void input_bios_init(uint8_t flags)
{
    bios = (BiosState){0};
    bios.toggles = (uint8_t)(flags & BIOS_TOGGLES);
    bios.created = true;
}

// D-4: Scroll, Num and Caps Lock as the host has them at the first use in the process.
void input_bios_ensure(void)
{
    if (!bios.created) {
        input_bios_init(host_lock_flags());
    }
}

// D-15 (TA-1.0.1.1 §4.3, amended 2026-11-03): the lock bits follow the keyboard's lights at each
// focus gain; Insert and the held keys are the model's own. A lock key held across the gain stays
// held, so its repeats still toggle nothing.
void input_bios_set_locks(uint8_t locks)
{
    input_bios_ensure();
    bios.toggles =
        (uint8_t)((bios.toggles & BIOS_INSERT) | (locks & (BIOS_SCROLL | BIOS_NUM | BIOS_CAPS)));
}

// D-4: bits 0-3 from the keys held, both sides of Ctrl and Alt (with E0 only under passthrough).
uint8_t input_bios_flags(void)
{
    uint8_t flags = bios.toggles;
    if (bios_held(0x36)) {
        flags |= BIOS_SHIFT_RIGHT;
    }
    if (bios_held(0x2A)) {
        flags |= BIOS_SHIFT_LEFT;
    }
    if (bios_held(0x1D) || bios_held(0x80 | 0x1D)) {
        flags |= BIOS_CTRL;
    }
    if (bios_held(0x38) || bios_held(0x80 | 0x38)) {
        flags |= BIOS_ALT;
    }
    return flags;
}

uint8_t input_bios_last_byte(void) { return bios.last_byte; }

void input_bios_set_last_byte(uint8_t byte) { bios.last_byte = byte; }

// A 16th word is dropped.
static void bios_push(uint16_t word)
{
    if (word == 0 || bios.count >= BIOS_BUFFER) {
        return;
    }
    bios.buffer[(bios.head + bios.count) % BIOS_BUFFER] = word;
    bios.count++;
}

bool input_bios_pop(uint16_t *word)
{
    if (bios.count == 0) {
        return false;
    }
    *word = bios.buffer[bios.head];
    bios.head = (bios.head + 1) % BIOS_BUFFER;
    bios.count--;
    return true;
}

void input_bios_clear(void)
{
    bios.head = 0;
    bios.count = 0;
}

#ifdef SJPORT_REPLAY
// [DR-1.0.1 #201] CP_201 D-9: the words input_flush is about to drop.
uint16_t input_bios_count(void) { return (uint16_t)bios.count; }
#endif

// D-5: the word of a make with E0 (passthrough only): keypad Enter and / as the Enter and / rows'
// word of the same column; the grey keys AH = code under Plain and Shift whatever Num Lock, the
// keypad rows' Ctrl word under Ctrl, nothing under Alt; any other E0 byte nothing.
static uint16_t bios_word_e0(uint8_t code, uint8_t flags)
{
    bool alt = (flags & BIOS_ALT) != 0;
    bool ctrl = (flags & BIOS_CTRL) != 0;
    bool shift = (flags & (BIOS_SHIFT_LEFT | BIOS_SHIFT_RIGHT)) != 0;
    if (code == 0x1C || code == 0x35) {
        const BiosRow *row = &bios_rows[code];
        return alt ? row->alt : ctrl ? row->ctrl : shift ? row->shift : row->plain;
    }
    if (code >= 0x47 && code <= 0x53) {
        return alt ? 0 : ctrl ? bios_rows[code].ctrl : K(code, 0);
    }
    return 0;
}

// D-5: the word of a make without E0. Column: Alt over Ctrl over Shift over Plain; letters swap
// Plain and Shift under Caps Lock; keypad 47h-53h is numeric when Num Lock differs from Shift, and
// under Alt its digits accumulate instead of giving a word.
static uint16_t bios_word(uint8_t code, uint8_t flags)
{
    if (code >= BIOS_ROWS) {
        return 0;
    }
    const BiosRow *row = &bios_rows[code];
    bool alt = (flags & BIOS_ALT) != 0;
    bool ctrl = (flags & BIOS_CTRL) != 0;
    bool shift = (flags & (BIOS_SHIFT_LEFT | BIOS_SHIFT_RIGHT)) != 0;
    switch (row->cls) {
    case BIOS_LETTER: {
        if (alt || ctrl) {
            return alt ? row->alt : row->ctrl;
        }
        bool caps = (flags & BIOS_CAPS) != 0;
        return shift != caps ? row->shift : row->plain;
    }
    case BIOS_KEYPAD: {
        if (alt) {
            int digit = bios_keypad_digit[code - 0x47];
            if (digit >= 0) {
                bios.alt_value = (uint8_t)((bios.alt_value * 10 + digit) % 256);
            }
            return 0;
        }
        if (ctrl) {
            return row->ctrl;
        }
        bool num = (flags & BIOS_NUM) != 0;
        return num != shift ? row->shift : row->plain;
    }
    case BIOS_OTHER:
        return alt ? row->alt : ctrl ? row->ctrl : shift ? row->shift : row->plain;
    default:
        return 0;
    }
}

void input_bios_step(uint8_t byte, bool e0)
{
    input_bios_ensure();
    uint8_t code = (uint8_t)(byte & 0x7F);
    unsigned index = code | (e0 ? 0x80u : 0u);
    uint8_t bit = (uint8_t)(1u << (index % 8));
    if ((byte & 0x80) != 0) {
        bios.held[index / 8] &= (uint8_t)~bit;
        // An Alt break (either side) queues the Alt-keypad value as AL, AH 0, when nonzero.
        if (code == 0x38) {
            bios_push(bios.alt_value);
            bios.alt_value = 0;
        }
        return;
    }
    bool repeat = (bios.held[index / 8] & bit) != 0;
    bios.held[index / 8] |= bit;
    uint8_t flags = input_bios_flags();
    bool ctrl = (flags & BIOS_CTRL) != 0;
    if (code == 0x1D || code == 0x38 || (!e0 && (code == 0x2A || code == 0x36))) {
        return; // shifts: held only
    }
    if (!e0 && code == 0x3A) {
        if (!repeat) {
            bios.toggles ^= BIOS_CAPS;
        }
        return;
    }
    if (!e0 && (code == 0x45 || code == 0x46)) {
        // Ctrl+Num Lock (Pause) and Ctrl+Scroll Lock (Break): no key, no effect (AD-18).
        if (!repeat && !ctrl) {
            bios.toggles ^= code == 0x45 ? BIOS_NUM : BIOS_SCROLL;
        }
        return;
    }
    uint16_t word = e0 ? bios_word_e0(code, flags) : bios_word(code, flags);
    // R-1: Insert toggles only as Insert's own key (AH 52h, AL 0), not as 0 or under Ctrl or Alt.
    if (word == K(0x52, 0) && !repeat) {
        bios.toggles ^= BIOS_INSERT;
    }
    bios_push(word);
}
