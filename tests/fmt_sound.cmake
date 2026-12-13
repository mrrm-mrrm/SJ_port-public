# [DR-1.0.1 #370] The sound files' oracle's fixture tools.fmt_sound_dump (TA-1.0.1.12 §4.10; coding
# plan CP_370 S3, D-3), tests/fmt_records.cmake's with its names: with SJPORT_GAME_DIR set at ctest
# time, runs
#   <PYTHON> -B <REPO>/tools/fmt_sound.py $ENV{SJPORT_GAME_DIR} --out <OUT>
# so the audio tests compare with the decoders' lines under <OUT>. The tool imports SJ_decomp's
# decoders with bytecode writing off and writes only under <OUT>. Without SJPORT_GAME_DIR it does
# nothing and passes (the cases that read the dump skip); with it, a missing Python or tool, a
# failing tool or a dump without index.tsv fails it.
# Run as: cmake -DPYTHON=<python or empty> -DREPO=<SJ_port> -DOUT=<dir> -P fmt_sound.cmake
if(NOT DEFINED ENV{SJPORT_GAME_DIR} OR "$ENV{SJPORT_GAME_DIR}" STREQUAL "")
    message(STATUS "tools.fmt_sound_dump: SJPORT_GAME_DIR is not set; nothing dumped "
        "(the audio tests that read the dump skip).")
    return()
endif()
# [maintenance #391] No SJ_decomp beside the source (the public snapshot): as without the variable.
if(DEFINED REFERENCE AND NOT REFERENCE)
    message(STATUS "tools.fmt_sound_dump: SJ_decomp is not beside the source; nothing dumped (its readers skip).")
    return()
endif()
if(NOT PYTHON)
    message(FATAL_ERROR "tools.fmt_sound_dump: configure found no Python 3 interpreter "
        "(find_package(Python3 COMPONENTS Interpreter)).")
endif()
set(tool "${REPO}/tools/fmt_sound.py")
if(NOT EXISTS "${tool}")
    message(FATAL_ERROR "tools.fmt_sound_dump: ${tool} not found.")
endif()
file(REMOVE_RECURSE "${OUT}")
execute_process(
    COMMAND "${PYTHON}" -B "${tool}" "$ENV{SJPORT_GAME_DIR}" --out "${OUT}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "tools.fmt_sound_dump: fmt_sound.py exited ${result}\n${output}\n${errors}")
endif()
if(NOT EXISTS "${OUT}/index.tsv")
    message(FATAL_ERROR "tools.fmt_sound_dump: the tool wrote no ${OUT}/index.tsv\n${output}\n${errors}")
endif()
message(STATUS "tools.fmt_sound_dump: dumped into ${OUT}\n${output}")
