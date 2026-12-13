// [DR-1.0.1 #27] [DR-1.0.1 #60] Module host/win32: the GOG registry lookup, the only Windows-only
// code (TA-1.0.1 §3, AD-11, AD-25; TA-1.0.1.2 §4.3). #27 made it an anchor proving the public
// header self-contained and AD-1's standard; #60 gives win32_registry_string and win32_gog_path
// (coding plan CP_60 D-2). Port-only code, no original function: Windows' registry API.
#include "host/win32/win32.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #60] D-2, coding plan CP_60 R-9: the 32-bit view's flag needs Windows 10's API set
// (winreg.h defines it for _WIN32_WINNT >= _WIN32_WINNT_WINTHRESHOLD, the SDK's default), never
// the older KEY_WOW64_32KEY form in its place without a decision.
#ifndef RRF_SUBKEY_WOW6432KEY
#error                                                                                             \
    "RRF_SUBKEY_WOW6432KEY is undefined: _WIN32_WINNT is below Windows 10 (coding plan CP_60 R-9)"
#endif

// [DR-1.0.1 #60] D-2: the game's key and value under HKEY_LOCAL_MACHINE (TA-1.0.1.2 §4.3, TA-1.0.1
// AD-11).
#define WIN32_GOG_SUBKEY "SOFTWARE\\GOG.com\\Games\\1582445378"
#define WIN32_GOG_VALUE "path"

// [DR-1.0.1 #60] D-2: a malloc'ed UTF-16 copy of a UTF-8 string; NULL for invalid UTF-8 or a failed
// allocation.
static wchar_t *win32_wide(const char *utf8)
{
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, NULL, 0);
    if (n <= 0) {
        return NULL;
    }
    wchar_t *wide = malloc((size_t)n * sizeof *wide);
    if (wide != NULL &&
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, wide, n) != n) {
        free(wide);
        wide = NULL;
    }
    return wide;
}

// [DR-1.0.1 #60] D-2: the NUL-terminated wide string as UTF-8 into out, only when it fits whole.
static bool win32_narrow(const wchar_t *wide, char *out, size_t size)
{
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, NULL, 0, NULL, NULL);
    if (n <= 0 || (size_t)n > size) {
        return false;
    }
    return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, out, n, NULL, NULL) == n;
}

// [DR-1.0.1 #60] D-2: RegGetValueW once for the size, then into a buffer of that size; with
// RRF_RT_REG_SZ it gives a NUL-terminated string of that many bytes, the NUL counted. A value that
// grew between the two calls fails (ERROR_MORE_DATA).
bool win32_registry_string(const char *subkey, const char *value, char *out, size_t size)
{
    if (out != NULL && size > 0) {
        out[0] = '\0';
    }
    if (subkey == NULL || value == NULL || out == NULL || size == 0) {
        return false;
    }
    const DWORD flags = RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY;
    wchar_t *wide_key = win32_wide(subkey);
    wchar_t *wide_value = win32_wide(value);
    wchar_t *data = NULL;
    bool ok = false;
    DWORD bytes = 0;
    if (wide_key != NULL && wide_value != NULL &&
        RegGetValueW(HKEY_LOCAL_MACHINE, wide_key, wide_value, flags, NULL, NULL, &bytes) ==
            ERROR_SUCCESS &&
        bytes >= sizeof(wchar_t)) {
        data = malloc(bytes);
    }
    if (data != NULL &&
        RegGetValueW(HKEY_LOCAL_MACHINE, wide_key, wide_value, flags, NULL, data, &bytes) ==
            ERROR_SUCCESS &&
        bytes >= sizeof(wchar_t)) {
        ok = win32_narrow(data, out, size);
    }
    if (!ok) {
        out[0] = '\0';
    }
    free(data);
    free(wide_value);
    free(wide_key);
    return ok;
}

// [DR-1.0.1 #60] D-2 (TA-1.0.1.2 AD-11: no test or agent run calls it).
bool win32_gog_path(char *out, size_t size)
{
    return win32_registry_string(WIN32_GOG_SUBKEY, WIN32_GOG_VALUE, out, size);
}
