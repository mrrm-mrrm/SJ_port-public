// [DR-1.0.1 #38] input.keyboard (TA-1.0.1.1 §4.3, §8; coding plan CP_38 §4): the keyboard path
// through engine/input as game code sees it. Keys are host events pushed into host's queue (in
// virtual time host queues nothing else), taken by input_pump inside kbd_poll and input_get; the
// records are read back with input_get. Expected values are literals from TA-1.0.1.1 §4.3's table
// and SJ_decomp src/common/input.c, written out here, never computed from input_bios.c; the
// observed records are SJ_decomp traces/p206/keys/decoded.txt's (checked by
// tmp/oracle/cp38/check_observed.py against the OBSERVED block below).
//
// The BIOS keyboard state lives for the process, so each case starts it with
// input_test_bios_init (CP_38 R-6); virtual time restarts per case. Focus gains are pushed host
// events too (CP_38 D-16: host queues SDL's own only outside virtual time).
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "host/host.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

enum {
    LSHIFT = 0x2A,
    RSHIFT = 0x36,
    CTRL = 0x1D,
    ALT = 0x38,
    CAPS = 0x3A,
    NUM = 0x45,
    SCROLL = 0x46,
    ESC = 0x01,
    KEY_A = 0x1E,
    KEY_Z = 0x2C,
    F1 = 0x3B,
    UP = 0x48,
    LEFT = 0x4B,
    RIGHT = 0x4D,
    DOWN = 0x50,
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------------ helpers

// The eighth member, locks, is a focus gain's only (CP_38 D-14).
static void push_key(int scan, bool e0, bool down)
{
    HostInput in = {HOST_KEY, (uint8_t)scan, e0, down, 0, 0, 0, 0};
    host_push_input(&in);
}

static void make(int scan) { push_key(scan, false, true); }
static void brk(int scan) { push_key(scan, false, false); }
static void make_e0(int scan) { push_key(scan, true, true); }
static void brk_e0(int scan) { push_key(scan, true, false); }

static void tap(int scan)
{
    make(scan);
    brk(scan);
}

static void push_button(int which, bool down, int x, int y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, (uint8_t)which, (int16_t)x, (int16_t)y, 0};
    host_push_input(&in);
}

// A focus gain as host queues it, with these lock flags (CP_38 D-14).
static void gain(uint8_t locks)
{
    HostInput in = {HOST_FOCUS_GAINED, 0, false, false, 0, 0, 0, locks};
    host_push_input(&in);
}

// Host up in virtual time (lock flags 20h, SDL's input dropped) with its queue empty; the BIOS
// state as first created with these flags; engine/input's program image with the ring empty and
// the clock at 0; the mouse where SJ's main puts it (15, 180).
static bool start_with(uint8_t flags)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_test_observe(NULL, NULL);
    input_test_bios_init(flags);
    input_reset();
    input_init();
    input_clock_reset();
    g_mouse_x = 15;
    g_mouse_y = 180;
    return true;
}

static bool start(void) { return start_with(0x20); }

enum { MAX_READ = 64 };
static INPUT_EVENT got[MAX_READ];

// Every queued record (input_get until 0); the count may exceed MAX_READ.
static int read_all(void)
{
    int n = 0;
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
        if (n < MAX_READ) {
            got[n] = ev;
        }
        n++;
    }
    return n;
}

typedef struct Want {
    int type;
    uint16_t code;
    int scan;
    uint16_t shift;
} Want;

// The queued records are exactly the wanted ones, in order (type, code, scan, shift).
static void expect_records(int *utest_result, const char *what, const Want *want, int count)
{
    int n = read_all();
    char msg[200];
    snprintf(msg, sizeof msg, "%s: %d records, %d wanted", what, n, count);
    EXPECT_EQ_MSG(n, count, msg);
    for (int i = 0; i < n && i < count && i < MAX_READ; i++) {
        const INPUT_EVENT *ev = &got[i];
        bool same = ev->type == want[i].type && (uint16_t)ev->code == want[i].code &&
                    ev->scan == want[i].scan && (uint16_t)ev->shift == want[i].shift;
        snprintf(msg, sizeof msg,
                 "%s: record %d is {%d, %04X, %02X, %04X}, wanted {%d, %04X, %02X, %04X}", what, i,
                 ev->type, (uint16_t)ev->code, ev->scan, (uint16_t)ev->shift, want[i].type,
                 want[i].code, want[i].scan, want[i].shift);
        EXPECT_TRUE_MSG(same, msg);
    }
}

#define EXPECT_RECORDS(what, ...)                                                                  \
    do {                                                                                           \
        const Want want_[] = {__VA_ARGS__};                                                        \
        expect_records(utest_result, (what), want_, (int)(sizeof want_ / sizeof want_[0]));        \
    } while (0)
#define EXPECT_NO_RECORD(what) expect_records(utest_result, (what), NULL, 0)

// A key record of kbd_poll: {6, code, scan, shift}.
#define KEY(code, scan, shift) {6, (code), (scan), (shift)}
// A direction event: {type, 0, 0, 0}.
#define DIR(type) {(type), 0, 0, 0}

// ----------------------------------------------------------------------- the observed records

// SJ_decomp traces/p206/keys/decoded.txt, the block after "key left": rec 0-6 after key right,
// key z and key left in DOSBox-X (SJ_decomp docs/platform/input.md "Observed at run time"). The
// times are the original's off-by-one clock (not kept: TA-1.0.1.1 §4.3) and are not compared.
// OBSERVED BEGIN
typedef struct ObservedRecord {
    int16_t x, y, shift, scan, code, type;
} ObservedRecord;
static const struct {
    const char *name;
    uint8_t scan;
} observed_keys[3] = {{"right", 0x4D}, {"z", 0x2C}, {"left", 0x4B}};
static const ObservedRecord observed[7] = {
    {15, 180, 0x0000, 0x4D, -77, 6}, {15, 180, 0x0000, 0x00, 0, 9},
    {15, 180, 0x0000, 0x00, 0, 12},  {15, 180, 0x0220, 0x2C, 122, 6},
    {15, 180, 0x0000, 0x4B, -75, 6}, {15, 180, 0x0000, 0x00, 0, 8},
    {15, 180, 0x0000, 0x00, 0, 12},
};
// OBSERVED END

UTEST(keyboard, observed)
{
    ASSERT_TRUE(start());
    // The scenario's keys as the title menu took them: each key's events read before the next.
    make(observed_keys[0].scan);
    kbd_poll();
    read_all();
    brk(observed_keys[0].scan);
    make(observed_keys[1].scan);
    kbd_poll();
    read_all();
    brk(observed_keys[1].scan);
    make(observed_keys[2].scan);
    brk(observed_keys[2].scan);
    kbd_poll();
    read_all();
    for (int i = 0; i < 7; i++) {
        const INPUT_EVENT *ev = &g_input_queue[i];
        const ObservedRecord *o = &observed[i];
        char msg[200];
        snprintf(msg, sizeof msg,
                 "rec %d is {%d, %d, %04X, %02X, %d, %d}, observed {%d, %d, %04X, %02X, %d, %d}", i,
                 ev->x, ev->y, (uint16_t)ev->shift, ev->scan, ev->code, ev->type, o->x, o->y,
                 (uint16_t)o->shift, o->scan, o->code, o->type);
        EXPECT_TRUE_MSG(ev->x == o->x && ev->y == o->y && ev->shift == o->shift &&
                            ev->scan == o->scan && ev->code == o->code && ev->type == o->type,
                        msg);
    }
    EXPECT_EQ(g_input_tail, 7);
    EXPECT_EQ(g_input_head, 7);
    EXPECT_EQ(g_input_count, 0);
}

// ---------------------------------------------------------------------------------- the table

// One row of TA-1.0.1.1 §4.3's table as kbd_poll's record codes (0: no key): Plain, Shift, Ctrl,
// Alt with every lock off; Plain and Shift with Caps and Num Lock on. Alt with a keypad digit
// gives its record at the Alt break.
typedef struct TableRow {
    uint8_t scan;
    uint16_t plain, shift, ctrl, alt, caps_plain, caps_shift;
} TableRow;

static const TableRow table[] = {
    // Esc 01h ("Esc, Backspace, Tab, Enter, Space" row).
    {0x01, 0x001B, 0x001B, 0x001B, 0, 0x001B, 0x001B},
    // Digits 02h-0Bh: 1...0, !@#$%^&*(), Ctrl 2 AH 03h and 6 1Eh, Alt AH 78h-81h (-AH below 80h,
    // 256 - AH from 80h).
    {0x02, 0x0031, 0x0021, 0, 0xFF88, 0x0031, 0x0021},
    {0x03, 0x0032, 0x0040, 0xFFFD, 0xFF87, 0x0032, 0x0040},
    {0x04, 0x0033, 0x0023, 0, 0xFF86, 0x0033, 0x0023},
    {0x05, 0x0034, 0x0024, 0, 0xFF85, 0x0034, 0x0024},
    {0x06, 0x0035, 0x0025, 0, 0xFF84, 0x0035, 0x0025},
    {0x07, 0x0036, 0x005E, 0x001E, 0xFF83, 0x0036, 0x005E},
    {0x08, 0x0037, 0x0026, 0, 0xFF82, 0x0037, 0x0026},
    {0x09, 0x0038, 0x002A, 0, 0xFF81, 0x0038, 0x002A},
    {0x0A, 0x0039, 0x0028, 0, 0x0080, 0x0039, 0x0028},
    {0x0B, 0x0030, 0x0029, 0, 0x007F, 0x0030, 0x0029},
    // - 0Ch, = 0Dh: Ctrl 1Fh and -, Alt AH 82h, 83h.
    {0x0C, 0x002D, 0x005F, 0x001F, 0x007E, 0x002D, 0x005F},
    {0x0D, 0x003D, 0x002B, 0, 0x007D, 0x003D, 0x002B},
    // Backspace 0Eh, Tab 0Fh (Shift Tab AH 0Fh).
    {0x0E, 0x0008, 0x0008, 0x007F, 0, 0x0008, 0x0008},
    {0x0F, 0x0009, 0xFFF1, 0, 0, 0x0009, 0xFFF1},
    // Letters 10h-19h: Ctrl 01h-1Ah, Alt AH = code; Caps Lock swaps Plain and Shift.
    {0x10, 0x0071, 0x0051, 0x0011, 0xFFF0, 0x0051, 0x0071},
    {0x11, 0x0077, 0x0057, 0x0017, 0xFFEF, 0x0057, 0x0077},
    {0x12, 0x0065, 0x0045, 0x0005, 0xFFEE, 0x0045, 0x0065},
    {0x13, 0x0072, 0x0052, 0x0012, 0xFFED, 0x0052, 0x0072},
    {0x14, 0x0074, 0x0054, 0x0014, 0xFFEC, 0x0054, 0x0074},
    {0x15, 0x0079, 0x0059, 0x0019, 0xFFEB, 0x0059, 0x0079},
    {0x16, 0x0075, 0x0055, 0x0015, 0xFFEA, 0x0055, 0x0075},
    {0x17, 0x0069, 0x0049, 0x0009, 0xFFE9, 0x0049, 0x0069},
    {0x18, 0x006F, 0x004F, 0x000F, 0xFFE8, 0x004F, 0x006F},
    {0x19, 0x0070, 0x0050, 0x0010, 0xFFE7, 0x0050, 0x0070},
    // [ 1Ah, ] 1Bh: Ctrl 1Bh, 1Dh.
    {0x1A, 0x005B, 0x007B, 0x001B, 0, 0x005B, 0x007B},
    {0x1B, 0x005D, 0x007D, 0x001D, 0, 0x005D, 0x007D},
    // Enter 1Ch: Ctrl 0Ah.
    {0x1C, 0x000D, 0x000D, 0x000A, 0, 0x000D, 0x000D},
    // Letters 1Eh-26h.
    {0x1E, 0x0061, 0x0041, 0x0001, 0xFFE2, 0x0041, 0x0061},
    {0x1F, 0x0073, 0x0053, 0x0013, 0xFFE1, 0x0053, 0x0073},
    {0x20, 0x0064, 0x0044, 0x0004, 0xFFE0, 0x0044, 0x0064},
    {0x21, 0x0066, 0x0046, 0x0006, 0xFFDF, 0x0046, 0x0066},
    {0x22, 0x0067, 0x0047, 0x0007, 0xFFDE, 0x0047, 0x0067},
    {0x23, 0x0068, 0x0048, 0x0008, 0xFFDD, 0x0048, 0x0068},
    {0x24, 0x006A, 0x004A, 0x000A, 0xFFDC, 0x004A, 0x006A},
    {0x25, 0x006B, 0x004B, 0x000B, 0xFFDB, 0x004B, 0x006B},
    {0x26, 0x006C, 0x004C, 0x000C, 0xFFDA, 0x004C, 0x006C},
    // ; 27h, ' 28h, ` 29h: : " ~, Ctrl and Alt none.
    {0x27, 0x003B, 0x003A, 0, 0, 0x003B, 0x003A},
    {0x28, 0x0027, 0x0022, 0, 0, 0x0027, 0x0022},
    {0x29, 0x0060, 0x007E, 0, 0, 0x0060, 0x007E},
    // \ 2Bh: |, Ctrl 1Ch.
    {0x2B, 0x005C, 0x007C, 0x001C, 0, 0x005C, 0x007C},
    // Letters 2Ch-32h.
    {0x2C, 0x007A, 0x005A, 0x001A, 0xFFD4, 0x005A, 0x007A},
    {0x2D, 0x0078, 0x0058, 0x0018, 0xFFD3, 0x0058, 0x0078},
    {0x2E, 0x0063, 0x0043, 0x0003, 0xFFD2, 0x0043, 0x0063},
    {0x2F, 0x0076, 0x0056, 0x0016, 0xFFD1, 0x0056, 0x0076},
    {0x30, 0x0062, 0x0042, 0x0002, 0xFFD0, 0x0042, 0x0062},
    {0x31, 0x006E, 0x004E, 0x000E, 0xFFCF, 0x004E, 0x006E},
    {0x32, 0x006D, 0x004D, 0x000D, 0xFFCE, 0x004D, 0x006D},
    // , 33h, . 34h, / 35h: < > ?.
    {0x33, 0x002C, 0x003C, 0, 0, 0x002C, 0x003C},
    {0x34, 0x002E, 0x003E, 0, 0, 0x002E, 0x003E},
    {0x35, 0x002F, 0x003F, 0, 0, 0x002F, 0x003F},
    // Keypad * 37h.
    {0x37, 0x002A, 0x002A, 0, 0, 0x002A, 0x002A},
    // Space 39h: 20h in every column.
    {0x39, 0x0020, 0x0020, 0x0020, 0x0020, 0x0020, 0x0020},
    // F1-F10 3Bh-44h: AH 3Bh-44h, Shift 54h-5Dh, Ctrl 5Eh-67h, Alt 68h-71h.
    {0x3B, 0xFFC5, 0xFFAC, 0xFFA2, 0xFF98, 0xFFC5, 0xFFAC},
    {0x3C, 0xFFC4, 0xFFAB, 0xFFA1, 0xFF97, 0xFFC4, 0xFFAB},
    {0x3D, 0xFFC3, 0xFFAA, 0xFFA0, 0xFF96, 0xFFC3, 0xFFAA},
    {0x3E, 0xFFC2, 0xFFA9, 0xFF9F, 0xFF95, 0xFFC2, 0xFFA9},
    {0x3F, 0xFFC1, 0xFFA8, 0xFF9E, 0xFF94, 0xFFC1, 0xFFA8},
    {0x40, 0xFFC0, 0xFFA7, 0xFF9D, 0xFF93, 0xFFC0, 0xFFA7},
    {0x41, 0xFFBF, 0xFFA6, 0xFF9C, 0xFF92, 0xFFBF, 0xFFA6},
    {0x42, 0xFFBE, 0xFFA5, 0xFF9B, 0xFF91, 0xFFBE, 0xFFA5},
    {0x43, 0xFFBD, 0xFFA4, 0xFF9A, 0xFF90, 0xFFBD, 0xFFA4},
    {0x44, 0xFFBC, 0xFFA3, 0xFF99, 0xFF8F, 0xFFBC, 0xFFA3},
    // Keypad 47h-53h: locks off is navigation (AH = code; 4Ah -, 4Eh +, 4Ch none), Shift numeric
    // (7 8 9 - 4 5 6 + 1 2 3 0 .); Num Lock on the reverse. Ctrl Home 77h, PgUp 84h, Left 73h,
    // Right 74h, End 75h, PgDn 76h; Alt the digit at the Alt break (0, -, +, .: none).
    {0x47, 0xFFB9, 0x0037, 0xFF89, 0x0007, 0x0037, 0xFFB9},
    {0x48, 0xFFB8, 0x0038, 0, 0x0008, 0x0038, 0xFFB8},
    {0x49, 0xFFB7, 0x0039, 0x007C, 0x0009, 0x0039, 0xFFB7},
    {0x4A, 0x002D, 0x002D, 0, 0, 0x002D, 0x002D},
    {0x4B, 0xFFB5, 0x0034, 0xFF8D, 0x0004, 0x0034, 0xFFB5},
    {0x4C, 0, 0x0035, 0, 0x0005, 0x0035, 0},
    {0x4D, 0xFFB3, 0x0036, 0xFF8C, 0x0006, 0x0036, 0xFFB3},
    {0x4E, 0x002B, 0x002B, 0, 0, 0x002B, 0x002B},
    {0x4F, 0xFFB1, 0x0031, 0xFF8B, 0x0001, 0x0031, 0xFFB1},
    {0x50, 0xFFB0, 0x0032, 0, 0x0002, 0x0032, 0xFFB0},
    {0x51, 0xFFAF, 0x0033, 0xFF8A, 0x0003, 0x0033, 0xFFAF},
    {0x52, 0xFFAE, 0x0030, 0, 0, 0x0030, 0xFFAE},
    {0x53, 0xFFAD, 0x002E, 0, 0, 0x002E, 0xFFAD},
    // 56h (the ISO key, unlisted: R-1), F11 57h, F12 58h: no key.
    {0x56, 0, 0, 0, 0, 0, 0},
    {0x57, 0, 0, 0, 0, 0, 0},
    {0x58, 0, 0, 0, 0, 0, 0},
};

// One cell: the BIOS state with flags, the modifier (0: none) and the key down, a poll, both
// released, a poll. The record, if any, comes at the first poll with the key's make as its scan,
// or (at_break) at the second with the Alt break B8h as its scan.
static void cell(int *utest_result, const char *what, uint8_t flags, int modifier, bool e0,
                 uint8_t scan, uint16_t want, bool at_break)
{
    input_test_bios_init(flags);
    input_flush();
    if (modifier != 0) {
        make(modifier);
    }
    push_key(scan, e0, true);
    kbd_poll();
    int first = read_all();
    INPUT_EVENT a = got[0];
    push_key(scan, e0, false);
    if (modifier != 0) {
        brk(modifier);
    }
    kbd_poll();
    int second = read_all();
    INPUT_EVENT b = got[0];
    int want_first = want != 0 && !at_break ? 1 : 0;
    int want_second = want != 0 && at_break ? 1 : 0;
    char msg[160];
    snprintf(msg, sizeof msg, "%s %s%02X: %d records at the key, %d at the release (%04X wanted)",
             what, e0 ? "E0 " : "", scan, first, second, want);
    EXPECT_TRUE_MSG(first == want_first && second == want_second, msg);
    if (first == 1 && want_first == 1) {
        snprintf(msg, sizeof msg, "%s %s%02X: {%d, %04X, %02X}, wanted {6, %04X, %02X}", what,
                 e0 ? "E0 " : "", scan, a.type, (uint16_t)a.code, a.scan, want, scan);
        EXPECT_TRUE_MSG(a.type == 6 && (uint16_t)a.code == want && a.scan == scan, msg);
    }
    if (second == 1 && want_second == 1) {
        snprintf(msg, sizeof msg,
                 "%s %02X at the Alt break: {%d, %04X, %02X}, wanted {6, %04X, B8}", what, scan,
                 b.type, (uint16_t)b.code, b.scan, want);
        EXPECT_TRUE_MSG(b.type == 6 && (uint16_t)b.code == want && b.scan == 0xB8, msg);
    }
}

UTEST(keyboard, table)
{
    ASSERT_TRUE(start());
    const int rows = (int)(sizeof table / sizeof table[0]);
    ASSERT_EQ(rows, 79);
    // Passthrough, so 48h, 4Bh, 4Dh and 50h reach the BIOS as keypad keys.
    ASSERT_EQ(kbd_set_passthrough(7), 7);
    for (int i = 0; i < rows; i++) {
        const TableRow *r = &table[i];
        bool keypad = r->scan >= 0x47 && r->scan <= 0x53;
        cell(utest_result, "Plain", 0x00, 0, false, r->scan, r->plain, false);
        cell(utest_result, "Shift", 0x00, LSHIFT, false, r->scan, r->shift, false);
        cell(utest_result, "Ctrl", 0x00, CTRL, false, r->scan, r->ctrl, false);
        cell(utest_result, "Alt", 0x00, ALT, false, r->scan, r->alt, keypad);
        cell(utest_result, "Caps+Num Plain", 0x60, 0, false, r->scan, r->caps_plain, false);
        cell(utest_result, "Caps+Num Shift", 0x60, LSHIFT, false, r->scan, r->caps_shift, false);
    }
    kbd_set_passthrough(0);
}

// The grey keys and the keypad's Enter and / with E0, under passthrough (D-5).
typedef struct E0Row {
    uint8_t scan;
    uint16_t plain, shift, ctrl; /* Alt: none */
} E0Row;

static const E0Row table_e0[] = {
    // Keypad Enter and /: the Enter and / rows' word of the same column.
    {0x1C, 0x000D, 0x000D, 0x000A},
    {0x35, 0x002F, 0x003F, 0},
    // Grey keys: AH = code under Plain and Shift whatever Num Lock; the keypad rows' Ctrl word.
    {0x47, 0xFFB9, 0xFFB9, 0xFF89},
    {0x48, 0xFFB8, 0xFFB8, 0},
    {0x49, 0xFFB7, 0xFFB7, 0x007C},
    {0x4B, 0xFFB5, 0xFFB5, 0xFF8D},
    {0x4D, 0xFFB3, 0xFFB3, 0xFF8C},
    {0x4F, 0xFFB1, 0xFFB1, 0xFF8B},
    {0x50, 0xFFB0, 0xFFB0, 0},
    {0x51, 0xFFAF, 0xFFAF, 0xFF8A},
    {0x52, 0xFFAE, 0xFFAE, 0},
    {0x53, 0xFFAD, 0xFFAD, 0},
    // The Windows and application keys: no key.
    {0x5B, 0, 0, 0},
    {0x5C, 0, 0, 0},
    {0x5D, 0, 0, 0},
};

UTEST(keyboard, table_e0)
{
    ASSERT_TRUE(start());
    const int rows = (int)(sizeof table_e0 / sizeof table_e0[0]);
    ASSERT_EQ(rows, 15);
    ASSERT_EQ(kbd_set_passthrough(7), 7);
    static const uint8_t locks[2] = {0x00, 0x20};
    for (int l = 0; l < 2; l++) {
        for (int i = 0; i < rows; i++) {
            const E0Row *r = &table_e0[i];
            const char *num = locks[l] != 0 ? "Num Plain" : "Plain";
            cell(utest_result, num, locks[l], 0, true, r->scan, r->plain, false);
            cell(utest_result, "Shift", locks[l], LSHIFT, true, r->scan, r->shift, false);
            cell(utest_result, "Ctrl", locks[l], CTRL, true, r->scan, r->ctrl, false);
            cell(utest_result, "Alt", locks[l], ALT, true, r->scan, 0, false);
        }
    }
    kbd_set_passthrough(0);
}

// ------------------------------------------------------------------------------- modifiers

UTEST(keyboard, priority)
{
    // Alt over Ctrl over Shift; the right-hand keys give the same columns, with E0 dropped
    // (passthrough 0) or kept (7).
    for (int pass = 0; pass < 2; pass++) {
        ASSERT_TRUE(start());
        kbd_set_passthrough(pass == 0 ? 0 : 7);
        make(CTRL);
        make(LSHIFT);
        tap(KEY_A);
        kbd_poll();
        brk(LSHIFT);
        brk(CTRL);
        make(ALT);
        make(CTRL);
        tap(KEY_A);
        kbd_poll();
        brk(CTRL);
        brk(ALT);
        make(ALT);
        make(LSHIFT);
        tap(F1);
        kbd_poll();
        brk(LSHIFT);
        brk(ALT);
        EXPECT_RECORDS("left-hand", KEY(0x0001, KEY_A | 0x80, 0x0226),
                       KEY(0xFFE2, KEY_A | 0x80, 0x022C), KEY(0xFF98, F1 | 0x80, 0x022A));

        make(RSHIFT);
        tap(KEY_A);
        kbd_poll();
        brk(RSHIFT);
        make_e0(CTRL);
        tap(KEY_A);
        kbd_poll();
        brk_e0(CTRL);
        make_e0(ALT);
        tap(F1);
        kbd_poll();
        brk_e0(ALT);
        EXPECT_RECORDS("right-hand", KEY(0x0041, KEY_A | 0x80, 0x0221),
                       KEY(0x0001, KEY_A | 0x80, 0x0224), KEY(0xFF98, F1 | 0x80, 0x0228));
        EXPECT_EQ(input_test_bios_flags(), 0x20);
    }
    kbd_set_passthrough(0);
}

UTEST(keyboard, held)
{
    ASSERT_TRUE(start_with(0x00));
    // Without passthrough both Ctrls are 1Dh, as the BIOS saw them: the right one's break clears
    // the bit while the left is still down.
    make(CTRL);
    make_e0(CTRL);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x04);
    brk_e0(CTRL);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x00);
    brk(CTRL);
    input_pump();
    // With passthrough they are two keys.
    kbd_set_passthrough(7);
    make(CTRL);
    make_e0(CTRL);
    brk_e0(CTRL);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x04);
    brk(CTRL);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x00);
    kbd_set_passthrough(0);
    // Each modifier's bit.
    static const struct {
        int scan;
        bool e0;
        uint8_t bit;
    } mods[] = {{RSHIFT, false, 0x01}, {LSHIFT, false, 0x02}, {CTRL, false, 0x04},
                {CTRL, true, 0x04},    {ALT, false, 0x08},    {ALT, true, 0x08}};
    for (size_t i = 0; i < sizeof mods / sizeof mods[0]; i++) {
        push_key(mods[i].scan, mods[i].e0, true);
        input_pump();
        char msg[48];
        snprintf(msg, sizeof msg, "modifier %s%02X", mods[i].e0 ? "E0 " : "", mods[i].scan);
        EXPECT_EQ_MSG(input_test_bios_flags(), mods[i].bit, msg);
        push_key(mods[i].scan, mods[i].e0, false);
        input_pump();
        EXPECT_EQ_MSG(input_test_bios_flags(), 0x00, msg);
    }
    make(RSHIFT);
    make(LSHIFT);
    make(CTRL);
    make(ALT);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x0F);
    brk(RSHIFT);
    brk(LSHIFT);
    brk(CTRL);
    brk(ALT);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x00);
    EXPECT_NO_RECORD("modifiers alone");
}

UTEST(keyboard, locks)
{
    ASSERT_TRUE(start_with(0x00));
    // Caps, Num and Scroll Lock toggle on the make, not on its repeats or its break. Each repeat
    // and the break get a pump and a check of their own, so a toggle on any single one of them
    // shows (two repeats in one pump would toggle twice and hide it).
    static const struct {
        int scan;
        uint8_t bit;
    } locks[3] = {{CAPS, 0x40}, {NUM, 0x20}, {SCROLL, 0x10}};
    for (int i = 0; i < 3; i++) {
        char msg[48];
        snprintf(msg, sizeof msg, "lock %02X make", locks[i].scan);
        make(locks[i].scan);
        input_pump();
        EXPECT_EQ_MSG(input_test_bios_flags(), locks[i].bit, msg);
        for (int r = 1; r <= 2; r++) {
            snprintf(msg, sizeof msg, "lock %02X repeat %d", locks[i].scan, r);
            make(locks[i].scan);
            input_pump();
            EXPECT_EQ_MSG(input_test_bios_flags(), locks[i].bit, msg);
        }
        snprintf(msg, sizeof msg, "lock %02X break", locks[i].scan);
        brk(locks[i].scan);
        input_pump();
        EXPECT_EQ_MSG(input_test_bios_flags(), locks[i].bit, msg);
        snprintf(msg, sizeof msg, "lock %02X tap", locks[i].scan);
        tap(locks[i].scan);
        input_pump();
        EXPECT_EQ_MSG(input_test_bios_flags(), 0x00, msg);
    }
    // Insert (52h, Num Lock off) toggles 80h and gives AH 52h; its repeat gives the key again
    // without a toggle; as 0 (Num Lock on) it gives 0 and toggles nothing (R-1).
    make(0x52);
    kbd_poll();
    EXPECT_EQ(input_test_bios_flags(), 0x80);
    make(0x52);
    kbd_poll();
    brk(0x52);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x80);
    tap(NUM);
    tap(0x52);
    kbd_poll();
    EXPECT_EQ(input_test_bios_flags(), 0xA0);
    EXPECT_RECORDS("Insert, its repeat, 0", KEY(0xFFAE, 0x52, 0x0280), KEY(0xFFAE, 0x52, 0x0280),
                   KEY(0x0030, 0xD2, 0x02A0));
    // Ctrl+Num Lock (Pause) and Ctrl+Scroll Lock (Break): no key, no toggle, the buffer kept.
    tap(KEY_A);
    make(CTRL);
    tap(NUM);
    tap(SCROLL);
    brk(CTRL);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0xA0);
    kbd_poll();
    kbd_poll();
    EXPECT_RECORDS("a kept", KEY(0x0061, 0x9D, 0x02A0));
}

// -------------------------------------------------------------------------------- the arrows

UTEST(keyboard, arrows)
{
    for (int grey = 0; grey < 2; grey++) {
        ASSERT_TRUE(start());
        bool e0 = grey != 0;
        const char *what = e0 ? "grey" : "keypad";
        push_key(RIGHT, e0, true);
        EXPECT_RECORDS(what, KEY(0xFFB3, RIGHT, 0), DIR(9));
        // Repeats change nothing and are hidden from the BIOS while g_gui_state is 0.
        push_key(RIGHT, e0, true);
        push_key(RIGHT, e0, true);
        push_key(RIGHT, e0, true);
        kbd_poll();
        EXPECT_NO_RECORD(what);
        push_key(RIGHT, e0, false);
        EXPECT_RECORDS(what, DIR(12));
        push_key(RIGHT, e0, false);
        kbd_poll();
        EXPECT_NO_RECORD(what);
        // Left then right: the newer wins the axis; either break releases it once.
        push_key(LEFT, e0, true);
        push_key(RIGHT, e0, true);
        EXPECT_RECORDS(what, KEY(0xFFB5, LEFT, 0), DIR(8), KEY(0xFFB3, RIGHT, 0), DIR(9));
        push_key(LEFT, e0, false);
        EXPECT_RECORDS(what, DIR(12));
        push_key(RIGHT, e0, false);
        kbd_poll();
        EXPECT_NO_RECORD(what);
        // Up and down share the vertical axis.
        push_key(UP, e0, true);
        push_key(DOWN, e0, true);
        push_key(UP, e0, false);
        push_key(DOWN, e0, false);
        kbd_poll();
        EXPECT_RECORDS(what, KEY(0xFFB8, UP, 0), DIR(10), KEY(0xFFB0, DOWN, 0), DIR(11), DIR(13));
    }

    // A slot that a kbd_poll record left with shift 0220h keeps it in the arrow's key event once
    // the ring wraps (kbd_isr writes no shift there); the direction event writes 0.
    ASSERT_TRUE(start());
    tap(0x10);
    tap(0x11);
    kbd_poll();
    kbd_poll();
    EXPECT_RECORDS("q, w", KEY(0x0071, 0x91, 0x0220), KEY(0x0077, 0x91, 0x0220));
    for (int i = 0; i < 48; i++) {
        push_button(0, (i % 2) == 0, 1, 1);
    }
    ASSERT_EQ(read_all(), 48);
    ASSERT_EQ(g_input_head, 0);
    make(RIGHT);
    EXPECT_RECORDS("right in a used slot", KEY(0xFFB3, RIGHT, 0x0220), DIR(9));
    brk(RIGHT);
    EXPECT_RECORDS("right's break", DIR(12));
}

UTEST(keyboard, gui_state)
{
    ASSERT_TRUE(start());
    // While g_gui_state is nonzero, an arrow's repeat goes to the BIOS (E0 dropped).
    g_gui_state = 1;
    make_e0(UP);
    make_e0(UP);
    kbd_poll();
    EXPECT_RECORDS("up, its repeat", KEY(0xFFB8, UP, 0), DIR(10), KEY(0x0038, UP, 0x0220));
    tap(NUM);
    make_e0(UP);
    kbd_poll();
    EXPECT_RECORDS("repeat, Num Lock off", KEY(0xFFB8, UP, 0x0200));
    brk_e0(UP);
    EXPECT_RECORDS("break", DIR(13));
    g_gui_state = 0;
}

UTEST(keyboard, passthrough)
{
    ASSERT_TRUE(start());
    EXPECT_EQ(kbd_set_passthrough(7), 7);
    EXPECT_EQ(kbd_set_passthrough(-1), 7);
    // Keypad 6 (Num Lock on) is the BIOS's: no direction event.
    make(RIGHT);
    kbd_poll();
    brk(RIGHT);
    EXPECT_RECORDS("keypad 6", KEY(0x0036, RIGHT, 0x0220));
    // The grey Right: AH 4Dh, each repeat a key.
    make_e0(RIGHT);
    kbd_poll();
    make_e0(RIGHT);
    kbd_poll();
    make_e0(RIGHT);
    kbd_poll();
    brk_e0(RIGHT);
    EXPECT_RECORDS("grey Right", KEY(0xFFB3, RIGHT, 0x0220), KEY(0xFFB3, RIGHT, 0x0220),
                   KEY(0xFFB3, RIGHT, 0x0220));
    // The grey Home whatever Num Lock; without passthrough the keypad's 7.
    make_e0(0x47);
    kbd_poll();
    brk_e0(0x47);
    tap(NUM);
    make_e0(0x47);
    kbd_poll();
    brk_e0(0x47);
    tap(NUM);
    kbd_set_passthrough(0);
    make_e0(0x47);
    kbd_poll();
    brk_e0(0x47);
    kbd_set_passthrough(7);
    EXPECT_RECORDS("grey Home", KEY(0xFFB9, 0x47, 0x0220), KEY(0xFFB9, 0x47, 0x0200),
                   KEY(0x0037, 0x47, 0x0220));
    // Keypad Enter and / as Enter and /.
    make_e0(0x1C);
    kbd_poll();
    brk_e0(0x1C);
    make(CTRL);
    make_e0(0x1C);
    kbd_poll();
    brk_e0(0x1C);
    brk(CTRL);
    make_e0(0x35);
    kbd_poll();
    brk_e0(0x35);
    make(LSHIFT);
    make_e0(0x35);
    kbd_poll();
    brk_e0(0x35);
    brk(LSHIFT);
    make(CTRL);
    make_e0(0x35);
    kbd_poll();
    brk_e0(0x35);
    brk(CTRL);
    EXPECT_RECORDS("keypad Enter and /", KEY(0x000D, 0x1C, 0x0220), KEY(0x000A, 0x1C, 0x0224),
                   KEY(0x002F, 0x35, 0x0220), KEY(0x003F, 0x35, 0x0222));
    // Alt with a grey key, the Windows and application keys: no key.
    make(ALT);
    make_e0(0x47);
    kbd_poll();
    brk_e0(0x47);
    brk(ALT);
    for (int scan = 0x5B; scan <= 0x5D; scan++) {
        make_e0(scan);
        kbd_poll();
        brk_e0(scan);
    }
    kbd_poll();
    EXPECT_NO_RECORD("Alt + grey Home, E0 5Bh-5Dh");
    EXPECT_EQ(kbd_set_passthrough(0), 0);
    EXPECT_EQ(kbd_set_passthrough(-1), 0);
}

// ------------------------------------------------------------------------------- the buffer

UTEST(keyboard, buffer_15)
{
    ASSERT_TRUE(start());
    static const uint8_t keys[16] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
                                     0x18, 0x19, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23};
    static const uint16_t codes[15] = {'q', 'w', 'e', 'r', 't', 'y', 'u', 'i',
                                       'o', 'p', 'a', 's', 'd', 'f', 'g'};
    for (int i = 0; i < 16; i++) {
        tap(keys[i]);
    }
    for (int i = 0; i < 16; i++) {
        kbd_poll();
    }
    int n = read_all();
    ASSERT_EQ(n, 15);
    for (int i = 0; i < 15; i++) {
        char msg[32];
        snprintf(msg, sizeof msg, "key %d", i);
        EXPECT_EQ_MSG((uint16_t)got[i].code, codes[i], msg);
    }
    kbd_poll();
    EXPECT_NO_RECORD("the 16th");
}

UTEST(keyboard, alt_keypad)
{
    ASSERT_TRUE(start());
    // Alt + 1, 3, 7: 137 at the Alt break.
    make(ALT);
    tap(0x4F);
    tap(0x51);
    tap(0x47);
    kbd_poll();
    brk(ALT);
    kbd_poll();
    EXPECT_RECORDS("Alt 137", KEY(0x0089, 0xB8, 0x0220));
    // Passthrough (the arrows are digits): 2, 5, 6 is 256, which is 0 mod 256: no key; 3, 0, 0 is
    // 300 mod 256 = 2Ch; Alt alone then gives nothing.
    kbd_set_passthrough(7);
    make(ALT);
    tap(0x50);
    tap(0x4C);
    tap(0x4D);
    brk(ALT);
    kbd_poll();
    EXPECT_NO_RECORD("Alt 256");
    make(ALT);
    tap(0x51);
    tap(0x52);
    tap(0x52);
    brk(ALT);
    kbd_poll();
    EXPECT_RECORDS("Alt 300", KEY(0x002C, 0xB8, 0x0220));
    tap(ALT);
    kbd_poll();
    EXPECT_NO_RECORD("Alt alone");
    kbd_set_passthrough(0);
    // Without passthrough keypad 8 is the up arrow: its events, and the digits around it.
    make(ALT);
    tap(0x4F);
    tap(UP);
    tap(0x4F);
    brk(ALT);
    kbd_poll();
    EXPECT_RECORDS("Alt 1, up, 1", KEY(0xFFB8, UP, 0), DIR(10), DIR(13), KEY(0x000B, 0xB8, 0x0220));
}

UTEST(keyboard, ah_80)
{
    // kbd_poll's code for AL 0 and AH 80h or more: 256 - AH, as -((int)word >> 8) on a 16-bit int.
    ASSERT_TRUE(start_with(0x00));
    static const int keys[4] = {0x0A, 0x0B, 0x0C, 0x0D};
    for (int i = 0; i < 4; i++) {
        make(ALT);
        tap(keys[i]);
        kbd_poll();
        brk(ALT);
    }
    make(CTRL);
    tap(0x49);
    kbd_poll();
    brk(CTRL);
    EXPECT_RECORDS("Alt 9, 0, -, =; Ctrl+PgUp", KEY(0x0080, 0x8A, 0x0208),
                   KEY(0x007F, 0x8B, 0x0208), KEY(0x007E, 0x8C, 0x0208), KEY(0x007D, 0x8D, 0x0208),
                   KEY(0x007C, 0xC9, 0x0204));
}

UTEST(keyboard, ctrl_shift_esc)
{
    // game_poll's exit: an ESC key event with Ctrl and a Shift down (T-2.3 reads it).
    ASSERT_TRUE(start());
    make(CTRL);
    make(LSHIFT);
    make(ESC);
    kbd_poll();
    int n = read_all();
    ASSERT_EQ(n, 1);
    EXPECT_EQ(got[0].x, 15);
    EXPECT_EQ(got[0].y, 180);
    EXPECT_EQ(got[0].type, 6);
    EXPECT_EQ(got[0].code, 0x1B);
    EXPECT_EQ(got[0].scan, 0x01);
    EXPECT_EQ(got[0].shift, 0x0226);
    brk(ESC);
    brk(LSHIFT);
    make(RSHIFT);
    make(ESC);
    kbd_poll();
    brk(ESC);
    brk(RSHIFT);
    brk(CTRL);
    EXPECT_RECORDS("with right Shift", KEY(0x001B, ESC, 0x0225));
}

UTEST(keyboard, no_effect)
{
    // AD-18: Ctrl+Alt+Del, F11, F12 and 56h give no key and change nothing.
    ASSERT_TRUE(start());
    make(CTRL);
    make(ALT);
    tap(0x53);
    make_e0(0x53);
    kbd_poll();
    brk_e0(0x53);
    brk(ALT);
    brk(CTRL);
    tap(0x57);
    tap(0x58);
    tap(0x56);
    kbd_poll();
    EXPECT_NO_RECORD("Ctrl+Alt+Del, F11, F12, 56h");
    EXPECT_EQ(input_test_bios_flags(), 0x20);
    EXPECT_EQ(g_input_head, 0);
    tap(KEY_A);
    kbd_poll();
    EXPECT_RECORDS("a after them", KEY(0x0061, 0x9E, 0x0220));
}

UTEST(keyboard, scan_last_byte)
{
    // scan is the last byte the keyboard sent when kbd_poll ran: here z's break.
    ASSERT_TRUE(start());
    tap(KEY_Z);
    kbd_poll();
    EXPECT_RECORDS("z", KEY(0x007A, 0xAC, 0x0220));
}

UTEST(keyboard, shift_at_poll)
{
    // The key as the BIOS took it, the flags as they are when kbd_poll runs.
    ASSERT_TRUE(start());
    make(LSHIFT);
    make(KEY_A);
    brk(LSHIFT);
    brk(KEY_A);
    kbd_poll();
    EXPECT_RECORDS("A", KEY(0x0041, 0x9E, 0x0220));
}

UTEST(keyboard, process_state)
{
    // The BIOS state is the machine's: Caps Lock and a buffered key survive input_reset;
    // input_flush empties the buffer.
    ASSERT_TRUE(start());
    tap(CAPS);
    tap(KEY_A);
    input_pump();
    input_reset();
    EXPECT_EQ(input_test_bios_flags(), 0x60);
    g_mouse_x = 15;
    g_mouse_y = 180;
    kbd_poll();
    EXPECT_RECORDS("A after the reset", KEY(0x0041, 0x9E, 0x0260));
    tap(KEY_Z);
    input_flush();
    kbd_poll();
    EXPECT_NO_RECORD("after the flush");
}

// ------------------------------------------------------------------------ the focus gain (D-15)

// TA-1.0.1.1 §4.3 (amended 2026-11-03): a focus gain sets Scroll, Num and Caps
// Lock to its locks and changes nothing else: Insert, the held keys (bits 0-3), the buffer, the
// Alt value and the last byte stay, and no record is queued.
UTEST(keyboard, focus_resync)
{
    ASSERT_TRUE(start());
    gain(0x60);
    kbd_poll();
    EXPECT_EQ(input_test_bios_flags(), 0x60);
    EXPECT_NO_RECORD("the gain alone");
    make(KEY_A);
    kbd_poll();
    brk(KEY_A);
    EXPECT_RECORDS("a under the new Caps Lock", KEY(0x0041, KEY_A, 0x0260));

    // Insert and the held modifiers are the model's own; only bits 4-6 come from the gain.
    ASSERT_TRUE(start_with(0x00));
    make(0x52);
    brk(0x52);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x80);
    gain(0x20);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0xA0);
    make(LSHIFT);
    make(CTRL);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0xA6);
    gain(0x40);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0xC6);
    brk(LSHIFT);
    brk(CTRL);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0xC0);
    gain(0xFF);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0xF0);

    // In its place among the keys, all taken in one pump: Caps Lock before the gain is overwritten
    // by it; Caps Lock after it toggles from the gain's state.
    ASSERT_TRUE(start());
    make(CAPS);
    brk(CAPS);
    gain(0x20);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x20);
    gain(0x60);
    make(CAPS);
    brk(CAPS);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x20);

    // A lock key held across the gain stays held: its next make is a repeat and toggles nothing.
    ASSERT_TRUE(start());
    make(CAPS);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x60);
    gain(0x20);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x20);
    make(CAPS);
    input_pump();
    EXPECT_EQ(input_test_bios_flags(), 0x20);
    brk(CAPS);

    // The buffered word and the last byte stay; the shift word is the flags at poll time.
    ASSERT_TRUE(start());
    make(KEY_Z);
    brk(KEY_Z);
    gain(0x60);
    kbd_poll();
    EXPECT_RECORDS("z buffered before the gain", KEY(0x007A, KEY_Z | 0x80, 0x0260));

    // The Alt-keypad value stays: 1, the gain, 3 gives 13.
    ASSERT_TRUE(start());
    make(ALT);
    tap(0x4F);
    gain(0x20);
    tap(0x51);
    brk(ALT);
    kbd_poll();
    EXPECT_RECORDS("Alt 1, gain, 3", KEY(0x000D, ALT | 0x80, 0x0220));
}

UTEST_MAIN()

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
