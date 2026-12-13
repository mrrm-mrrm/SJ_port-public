// [ai-tooling #85] [ai-tooling #110] tools/mutate.py's pre-main hook, linked into every mutant,
// baseline and control it builds and never into the port. A mutant may assert, abort, pass a bad
// parameter to the C runtime or crash; on the owner's desktop none of these may open a window.
// Before main runs, the hook sends the debug runtime's reports (assert, error, warning) to stderr,
// keeps abort() from writing its message box or calling Windows Error Reporting, and sets the
// process error mode so that a crash or a missing file shows no dialog. Under the release runtime
// (/MD, the sanitizer preset) the _CrtSet* calls compile to nothing.
//
// It also makes stdout unbuffered, so a test's lines reach the pipe as they are printed and
// tools/mutate.py can stop a test at its first failing case. MSVC has no line buffering (_IOLBF is
// full buffering), stdout to a pipe is otherwise fully buffered, and before main no output has
// happened; the UCRT writes each printf of an unbuffered stream in one call.
//
// The hook is a pointer in the C runtime's initializer section .CRT$XIU, which the runtime calls
// before main. cl keeps it because the object is linked directly; clang-cl drops an unreferenced
// static even in an allocated section, so the pointer is marked used. tools/mutate.py proves the
// hook ran: a probe linked with it starts with error mode 8003h, asserts to stderr and prints its
// stdout line before its stderr marker; a probe without it does none of these.
#include <crtdbg.h>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

static int __cdecl mutate_nodialog(void)
{
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    setvbuf(stdout, NULL, _IONBF, 0); // [ai-tooling #110]
    return 0;
}

#pragma section(".CRT$XIU", long, read)
#if defined(__clang__)
__attribute__((used))
#endif
__declspec(allocate(".CRT$XIU")) static int(__cdecl *const mutate_nodialog_ptr)(void) =
    mutate_nodialog;
