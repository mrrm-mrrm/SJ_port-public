# [DR-1.0.1 #27] Root build of SJ_port: TA-1.0.1 AD-1 to AD-5, §3; coding plan CP_27 S1.
cmake_minimum_required(VERSION 3.25)
project(SJ_port LANGUAGES C)

# Every runtime output (sjport.exe, SDL3.dll, nukedopl3.dll, test executables) goes to one folder,
# set before SDL is added, so tests find SDL3.dll without a PATH change (AD-3: SDL3.dll beside
# sjport.exe). [DR-1.0.1 #368] nukedopl3.dll too (TA-1.0.1.12 AD-15).
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

option(SJPORT_ASAN "AddressSanitizer on port targets (clang-cl only: TA-1.0.1 AD-4)" OFF)
option(SJPORT_UBSAN "UndefinedBehaviorSanitizer on port targets (clang-cl, with SJPORT_ASAN)" OFF)
option(SJPORT_REPLAY "Build the replay mode (TA-1.0.1 §4.11; code arrives with C1)" OFF)
option(SJPORT_TRACE "Build SJ_TRACE_FN tracing (TA-1.0.1 §4.11; code arrives with C1)" OFF)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(SjportModule)
sjport_configure_sanitizers()

# SDL3 (zlib), fetched from its pinned release tag's source archive and checked by hash
# (AD-3). SYSTEM: SDL's headers reach port code as system includes (AD-2).
include(FetchContent)
FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.18/SDL3-3.4.18.tar.gz
    URL_HASH SHA256=9c75cf16330322c217dedd2e0609f1124f1b54b8633e763467b4684d0f4334a3
    SYSTEM)
set(SDL_SHARED ON)
set(SDL_STATIC OFF)
set(SDL_TEST_LIBRARY OFF)
set(SDL_TESTS OFF)
set(SDL_EXAMPLES OFF)
set(SDL_INSTALL OFF)
FetchContent_MakeAvailable(SDL3)

add_subdirectory(third_party/utest)
# [DR-1.0.1 #368] Nuked-OPL3 (LGPL-2.1-or-later), vendored and built as nukedopl3.dll beside
# sjport.exe (TA-1.0.1 AD-6; TA-1.0.1.12 AD-15).
add_subdirectory(third_party/nuked-opl3)
add_subdirectory(src)
sjport_check_module_graph()

enable_testing()
add_subdirectory(tests)
