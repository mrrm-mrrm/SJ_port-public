// [DR-1.0.1 #35] host.scancodes (TA-1.0.1.1 §8; coding plan CP_35 §4): host's SDL_Scancode table
// of set-1 make codes and E0 flags (§4.1 Input events, CP_35 D-6). Oracle: SJ_decomp
// tools/dosbox_ctl.py's SCANCODES for the 77 keys both name; the 103 rows of the whole table are
// the inverse of SDL 3.4.18's windows_scancode_table over the IBM enhanced keyboard's keys
// (src/events/scancodes_windows.h). V3's script checks both literals against those sources.
#include "host/host_test.h"

#include <stdio.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// {SCANCODES name, SDL_Scancode name, its value, SCANCODES' code}. The arrows and the six
// navigation keys map from SDL's grey keys, whose make code SCANCODES gives as DOSBox-X injects
// it, without E0.
typedef struct OracleRow {
    const char *name;
    const char *sdl_name;
    int sdl;
    uint8_t code;
} OracleRow;

static const OracleRow oracle_rows[] = {
    {"esc", "ESCAPE", 41, 0x01},
    {"1", "1", 30, 0x02},
    {"2", "2", 31, 0x03},
    {"3", "3", 32, 0x04},
    {"4", "4", 33, 0x05},
    {"5", "5", 34, 0x06},
    {"6", "6", 35, 0x07},
    {"7", "7", 36, 0x08},
    {"8", "8", 37, 0x09},
    {"9", "9", 38, 0x0A},
    {"0", "0", 39, 0x0B},
    {"-", "MINUS", 45, 0x0C},
    {"=", "EQUALS", 46, 0x0D},
    {"backspace", "BACKSPACE", 42, 0x0E},
    {"tab", "TAB", 43, 0x0F},
    {"q", "Q", 20, 0x10},
    {"w", "W", 26, 0x11},
    {"e", "E", 8, 0x12},
    {"r", "R", 21, 0x13},
    {"t", "T", 23, 0x14},
    {"y", "Y", 28, 0x15},
    {"u", "U", 24, 0x16},
    {"i", "I", 12, 0x17},
    {"o", "O", 18, 0x18},
    {"p", "P", 19, 0x19},
    {"[", "LEFTBRACKET", 47, 0x1A},
    {"]", "RIGHTBRACKET", 48, 0x1B},
    {"enter", "RETURN", 40, 0x1C},
    {"ctrl", "LCTRL", 224, 0x1D},
    {"a", "A", 4, 0x1E},
    {"s", "S", 22, 0x1F},
    {"d", "D", 7, 0x20},
    {"f", "F", 9, 0x21},
    {"g", "G", 10, 0x22},
    {"h", "H", 11, 0x23},
    {"j", "J", 13, 0x24},
    {"k", "K", 14, 0x25},
    {"l", "L", 15, 0x26},
    {";", "SEMICOLON", 51, 0x27},
    {"'", "APOSTROPHE", 52, 0x28},
    {"`", "GRAVE", 53, 0x29},
    {"lshift", "LSHIFT", 225, 0x2A},
    {"\\", "BACKSLASH", 49, 0x2B},
    {"z", "Z", 29, 0x2C},
    {"x", "X", 27, 0x2D},
    {"c", "C", 6, 0x2E},
    {"v", "V", 25, 0x2F},
    {"b", "B", 5, 0x30},
    {"n", "N", 17, 0x31},
    {"m", "M", 16, 0x32},
    {",", "COMMA", 54, 0x33},
    {".", "PERIOD", 55, 0x34},
    {"/", "SLASH", 56, 0x35},
    {"rshift", "RSHIFT", 229, 0x36},
    {"alt", "LALT", 226, 0x38},
    {"space", "SPACE", 44, 0x39},
    {"capslock", "CAPSLOCK", 57, 0x3A},
    {"f1", "F1", 58, 0x3B},
    {"f2", "F2", 59, 0x3C},
    {"f3", "F3", 60, 0x3D},
    {"f4", "F4", 61, 0x3E},
    {"f5", "F5", 62, 0x3F},
    {"f6", "F6", 63, 0x40},
    {"f7", "F7", 64, 0x41},
    {"f8", "F8", 65, 0x42},
    {"f9", "F9", 66, 0x43},
    {"f10", "F10", 67, 0x44},
    {"home", "HOME", 74, 0x47},
    {"up", "UP", 82, 0x48},
    {"pgup", "PAGEUP", 75, 0x49},
    {"left", "LEFT", 80, 0x4B},
    {"right", "RIGHT", 79, 0x4D},
    {"end", "END", 77, 0x4F},
    {"down", "DOWN", 81, 0x50},
    {"pgdn", "PAGEDOWN", 78, 0x51},
    {"ins", "INSERT", 73, 0x52},
    {"del", "DELETE", 76, 0x53},
};

UTEST(scancodes, oracle)
{
    int count = (int)(sizeof oracle_rows / sizeof oracle_rows[0]);
    ASSERT_EQ(count, 77);
    for (int i = 0; i < count; i++) {
        const OracleRow *row = &oracle_rows[i];
        char msg[64];
        snprintf(msg, sizeof msg, "%s (SDL_SCANCODE_%s %d)", row->name, row->sdl_name, row->sdl);
        uint8_t scan = 0;
        bool extended = false;
        ASSERT_TRUE_MSG(host_scancode_set1(row->sdl, &scan, &extended), msg);
        EXPECT_EQ_MSG((int)scan, (int)row->code, msg);
    }
}

// {SDL_Scancode name, its value, set-1 code, E0}: every key host queues.
typedef struct TableRow {
    const char *sdl_name;
    int sdl;
    uint8_t code;
    bool e0;
} TableRow;

static const TableRow table_rows[] = {
    {"ESCAPE", 41, 0x01, false},
    {"1", 30, 0x02, false},
    {"2", 31, 0x03, false},
    {"3", 32, 0x04, false},
    {"4", 33, 0x05, false},
    {"5", 34, 0x06, false},
    {"6", 35, 0x07, false},
    {"7", 36, 0x08, false},
    {"8", 37, 0x09, false},
    {"9", 38, 0x0A, false},
    {"0", 39, 0x0B, false},
    {"MINUS", 45, 0x0C, false},
    {"EQUALS", 46, 0x0D, false},
    {"BACKSPACE", 42, 0x0E, false},
    {"TAB", 43, 0x0F, false},
    {"Q", 20, 0x10, false},
    {"W", 26, 0x11, false},
    {"E", 8, 0x12, false},
    {"R", 21, 0x13, false},
    {"T", 23, 0x14, false},
    {"Y", 28, 0x15, false},
    {"U", 24, 0x16, false},
    {"I", 12, 0x17, false},
    {"O", 18, 0x18, false},
    {"P", 19, 0x19, false},
    {"LEFTBRACKET", 47, 0x1A, false},
    {"RIGHTBRACKET", 48, 0x1B, false},
    {"RETURN", 40, 0x1C, false},
    {"LCTRL", 224, 0x1D, false},
    {"A", 4, 0x1E, false},
    {"S", 22, 0x1F, false},
    {"D", 7, 0x20, false},
    {"F", 9, 0x21, false},
    {"G", 10, 0x22, false},
    {"H", 11, 0x23, false},
    {"J", 13, 0x24, false},
    {"K", 14, 0x25, false},
    {"L", 15, 0x26, false},
    {"SEMICOLON", 51, 0x27, false},
    {"APOSTROPHE", 52, 0x28, false},
    {"GRAVE", 53, 0x29, false},
    {"LSHIFT", 225, 0x2A, false},
    {"BACKSLASH", 49, 0x2B, false},
    {"Z", 29, 0x2C, false},
    {"X", 27, 0x2D, false},
    {"C", 6, 0x2E, false},
    {"V", 25, 0x2F, false},
    {"B", 5, 0x30, false},
    {"N", 17, 0x31, false},
    {"M", 16, 0x32, false},
    {"COMMA", 54, 0x33, false},
    {"PERIOD", 55, 0x34, false},
    {"SLASH", 56, 0x35, false},
    {"RSHIFT", 229, 0x36, false},
    {"KP_MULTIPLY", 85, 0x37, false},
    {"LALT", 226, 0x38, false},
    {"SPACE", 44, 0x39, false},
    {"CAPSLOCK", 57, 0x3A, false},
    {"F1", 58, 0x3B, false},
    {"F2", 59, 0x3C, false},
    {"F3", 60, 0x3D, false},
    {"F4", 61, 0x3E, false},
    {"F5", 62, 0x3F, false},
    {"F6", 63, 0x40, false},
    {"F7", 64, 0x41, false},
    {"F8", 65, 0x42, false},
    {"F9", 66, 0x43, false},
    {"F10", 67, 0x44, false},
    {"NUMLOCKCLEAR", 83, 0x45, false},
    {"SCROLLLOCK", 71, 0x46, false},
    {"KP_7", 95, 0x47, false},
    {"KP_8", 96, 0x48, false},
    {"KP_9", 97, 0x49, false},
    {"KP_MINUS", 86, 0x4A, false},
    {"KP_4", 92, 0x4B, false},
    {"KP_5", 93, 0x4C, false},
    {"KP_6", 94, 0x4D, false},
    {"KP_PLUS", 87, 0x4E, false},
    {"KP_1", 89, 0x4F, false},
    {"KP_2", 90, 0x50, false},
    {"KP_3", 91, 0x51, false},
    {"KP_0", 98, 0x52, false},
    {"KP_PERIOD", 99, 0x53, false},
    {"NONUSBACKSLASH", 100, 0x56, false},
    {"F11", 68, 0x57, false},
    {"F12", 69, 0x58, false},
    {"KP_ENTER", 88, 0x1C, true},
    {"RCTRL", 228, 0x1D, true},
    {"KP_DIVIDE", 84, 0x35, true},
    {"RALT", 230, 0x38, true},
    {"HOME", 74, 0x47, true},
    {"UP", 82, 0x48, true},
    {"PAGEUP", 75, 0x49, true},
    {"LEFT", 80, 0x4B, true},
    {"RIGHT", 79, 0x4D, true},
    {"END", 77, 0x4F, true},
    {"DOWN", 81, 0x50, true},
    {"PAGEDOWN", 78, 0x51, true},
    {"INSERT", 73, 0x52, true},
    {"DELETE", 76, 0x53, true},
    {"LGUI", 227, 0x5B, true},
    {"RGUI", 231, 0x5C, true},
    {"APPLICATION", 101, 0x5D, true},
};

static const TableRow *table_row(int sdl)
{
    for (size_t i = 0; i < sizeof table_rows / sizeof table_rows[0]; i++) {
        if (table_rows[i].sdl == sdl) {
            return &table_rows[i];
        }
    }
    return NULL;
}

UTEST(scancodes, table)
{
    int rows = (int)(sizeof table_rows / sizeof table_rows[0]);
    ASSERT_EQ(rows, 103);

    // Exactly the rows map, each to its code and flag; SDL_SCANCODE_COUNT is 512.
    int mapped = 0;
    for (int sdl = 0; sdl < 512; sdl++) {
        char msg[64];
        snprintf(msg, sizeof msg, "SDL scancode %d", sdl);
        uint8_t scan = 0;
        bool extended = false;
        bool queued = host_scancode_set1(sdl, &scan, &extended);
        const TableRow *row = table_row(sdl);
        EXPECT_EQ_MSG(queued, row != NULL, msg);
        if (queued && row != NULL) {
            mapped++;
            EXPECT_EQ_MSG((int)scan, (int)row->code, msg);
            EXPECT_EQ_MSG(extended, row->e0, msg);
        }
    }
    EXPECT_EQ(mapped, 103);
    EXPECT_FALSE(host_scancode_set1(-1, NULL, NULL));
    EXPECT_FALSE(host_scancode_set1(512, NULL, NULL));

    // The E0 rows are the 17 grey keys, keypad Enter and /, right Ctrl and Alt, the Windows and
    // application keys; no (code, E0) pair twice.
    static const uint8_t e0_codes[] = {0x1C, 0x1D, 0x35, 0x38, 0x47, 0x48, 0x49, 0x4B, 0x4D,
                                       0x4F, 0x50, 0x51, 0x52, 0x53, 0x5B, 0x5C, 0x5D};
    int e0 = 0;
    bool seen[2][256];
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < rows; i++) {
        const TableRow *row = &table_rows[i];
        EXPECT_FALSE_MSG(seen[row->e0][row->code], row->sdl_name);
        seen[row->e0][row->code] = true;
        if (row->e0) {
            e0++;
            EXPECT_TRUE_MSG(memchr(e0_codes, row->code, sizeof e0_codes) != NULL, row->sdl_name);
        } else {
            // Without E0: 01h-53h and 56h-58h.
            EXPECT_TRUE_MSG((row->code >= 0x01 && row->code <= 0x53) ||
                                (row->code >= 0x56 && row->code <= 0x58),
                            row->sdl_name);
        }
    }
    EXPECT_EQ(e0, 17);

    // Not queued: Pause, Print Screen, SysReq, F13, NONUSHASH, keypad =, Mute.
    static const int dropped[] = {72, 70, 154, 104, 50, 103, 127};
    for (size_t i = 0; i < sizeof dropped / sizeof dropped[0]; i++) {
        char msg[32];
        snprintf(msg, sizeof msg, "SDL scancode %d", dropped[i]);
        EXPECT_FALSE_MSG(host_scancode_set1(dropped[i], NULL, NULL), msg);
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
