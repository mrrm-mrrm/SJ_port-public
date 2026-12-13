// [DR-1.0.1 #27] [DR-1.0.1 #60] Public header of module host/win32: the registry lookup, the only
// Windows-only code (TA-1.0.1 §3, AD-11, AD-25). #60 gives its two functions (TA-1.0.1.2 §4.3;
// coding plan CP_60 D-2). Built and linked only on Windows (src/CMakeLists.txt).
#ifndef SJ_HOST_WIN32_WIN32_H
#define SJ_HOST_WIN32_WIN32_H

#include <stdbool.h>
#include <stddef.h>

// [DR-1.0.1 #60] Reads the REG_SZ value named value of HKEY_LOCAL_MACHINE\<subkey> in the 32-bit
// view of the registry (RRF_SUBKEY_WOW6432KEY), subkey and value given as UTF-8, and writes it to
// out as UTF-8 when it fits in size bytes, its terminator included. False, with out "" when out is
// not NULL and size > 0, for a NULL argument, size 0, a name that is no valid UTF-8, a missing key
// or value, a value of another type, a value that is no valid UTF-16, a failed allocation and a
// value of size bytes or more (never truncated). No SDL, no other Windows call (TA-1.0.1 AD-25).
bool win32_registry_string(const char *subkey, const char *value, char *out, size_t size);

// [DR-1.0.1 #60] win32_registry_string on GOG's key of the game, SOFTWARE\GOG.com\Games\1582445378,
// value path: the GOG folder, where the GOG installer and GOG Galaxy put the game (TA-1.0.1 AD-11;
// GD-1.0.1 FL-1 step 1). No test or agent run calls it (TA-1.0.1.2 AD-11).
bool win32_gog_path(char *out, size_t size);

#endif
