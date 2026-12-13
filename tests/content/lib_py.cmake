# [DR-1.0.1 #54] content.lib's fixture content.lib_extract (TA-1.0.1.2 §8; coding plan CP_54
# D-10): with SJPORT_GAME_DIR set at ctest time, runs SJ_decomp's tools/fmt/lib.py on it,
#   <PYTHON> -B <SJ_DECOMP>/tools/fmt/lib.py $ENV{SJPORT_GAME_DIR} --out <OUT> --raw
# so content.lib's lib_sandbox suite compares every LIB entry with <OUT>/<STEM>/<NNN>.bin. -B and
# --out keep every write out of SJ_decomp. Without SJPORT_GAME_DIR it does nothing and passes
# (lib_sandbox then skips); with it, a missing Python or lib.py, or a failing lib.py, fails it.
# Run as: cmake -DPYTHON=<python or empty> -DSJ_DECOMP=<dir> -DOUT=<dir> -P lib_py.cmake
if(NOT DEFINED ENV{SJPORT_GAME_DIR} OR "$ENV{SJPORT_GAME_DIR}" STREQUAL "")
    message(STATUS "content.lib_extract: SJPORT_GAME_DIR is not set; nothing extracted "
        "(content.lib's lib_sandbox suite skips).")
    return()
endif()
# [maintenance #391] No SJ_decomp beside the source (the public snapshot): as without the variable.
if(DEFINED REFERENCE AND NOT REFERENCE)
    message(STATUS "content.lib_extract: SJ_decomp is not beside the source; nothing extracted (its readers skip).")
    return()
endif()
if(NOT PYTHON)
    message(FATAL_ERROR "content.lib_extract: configure found no Python 3 interpreter "
        "(find_package(Python3 COMPONENTS Interpreter)).")
endif()
set(lib_py "${SJ_DECOMP}/tools/fmt/lib.py")
if(NOT EXISTS "${lib_py}")
    message(FATAL_ERROR "content.lib_extract: ${lib_py} not found (SJ_decomp beside SJ_port).")
endif()
file(REMOVE_RECURSE "${OUT}")
file(MAKE_DIRECTORY "${OUT}")
execute_process(
    COMMAND "${PYTHON}" -B "${lib_py}" "$ENV{SJPORT_GAME_DIR}" --out "${OUT}" --raw
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "content.lib_extract: lib.py exited ${result}\n${output}\n${errors}")
endif()
message(STATUS "content.lib_extract: lib.py extracted into ${OUT}\n${output}")
