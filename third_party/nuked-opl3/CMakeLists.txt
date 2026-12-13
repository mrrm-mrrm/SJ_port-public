# [DR-1.0.1 #368] Nuked-OPL3 1.8 (LGPL-2.1-or-later: LICENSE beside it), vendored unchanged from
# https://github.com/nukeykt/Nuked-OPL3 at commit 765ec962e473aeb767e4cba74ffdc8f588ffbfe8
# (2026-08-24), blobs LICENSE 8000a6faacf471c537530805ab29523c7732e11a,
# opl3.c 4847022d53d5905702a45bef188102197601b7d9, opl3.h 4abc29fc6e0ce6733efac346929c78de01c7deb1.
# Unchanged; the port adds only this file and nukedopl3.def (TA-1.0.1.12 AD-15; TA-1.0.1 AD-6).
# Built as nukedopl3.dll beside sjport.exe, with upstream's own flags: no port defaults, so no
# /W4 /WX, C standard, sanitizer or /OPT:NOICF (TA-1.0.1 AD-2).

# Optimized in every preset: the emulator's speed decides whether a debug build's sound keeps up.
# CMake reads this variable per directory, so no port target changes; the runtime library and the
# debug-information format stay the preset's (one CRT per process, a PDB for the DLL). The other
# configurations' flags are optimized already. target_compile_options(/O2) is refused by cl
# beside the Debug flags' /RTC1 (D8016).
set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_RELEASE}")

# The .def among the sources reaches the linker as /DEF: and exports the three functions the port
# calls; the import library stays in this build folder, the DLL goes to bin/.
add_library(nukedopl3 SHARED opl3.c nukedopl3.def)

# opl3.h reaches a consumer as a system include, outside its /W4 /WX (as utest.h does).
target_include_directories(nukedopl3 SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")

# The licence text ships beside the DLL; configure runs again when LICENSE changes.
configure_file(LICENSE "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/nukedopl3-LICENSE.txt" COPYONLY)
