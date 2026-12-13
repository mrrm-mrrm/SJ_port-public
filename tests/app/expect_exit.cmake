# [DR-1.0.1 #27] [DR-1.0.1 #37] [DR-1.0.1 #60] Runs a program and fails unless its exit code equals
# the expected one: CTest alone cannot tell an exit code of 1 from a crash (coding plan CP_27 S7).
# #37 adds the program's arguments and checks of its stderr (literal substrings), which is printed
# on a mismatch (coding plan CP_37 S4). #60 (coding plan CP_60 D-11) makes STDERR_HAS and
# STDERR_LACKS lists and adds a data folder set up before the run and paths checked after it, for
# sjport's start-up (TA-1.0.1.2 §4.5.1, §8, AD-11); every option is optional and the earlier forms
# run as before. [DR-1.0.1 #108] INSTALL_ENV appends a replay's --install from a variable read at
# ctest time (TA-1.0.1.4 AD-13; coding plan CP_108 D-10). [DR-1.0.1 #352] An argument before -P that
# does not start with -D stops the script before it runs anything: CMake itself ignores one in
# silence, so a list whose ";" the registration split would lose its later texts (coding plan
# CP_352 S1).
# Usage: cmake -DPROGRAM=<path> -DEXPECTED=<code> [-DARGS=<arg>[;<arg>...]]
#              [-DSTDERR_HAS=<text>[;<text>...]] [-DSTDERR_LACKS=<text>[;<text>...]]
#              [-DPLACES=<dir>] [-DINSTALLATION=<path> | -DINSTALLATION_ENV=<variable>]
#              [-DFILES=<path>[;<path>...]] [-DFOLDERS=<path>[;<path>...]]
#              [-DABSENT=<path>[;<path>...]] [-DINSTALL_ENV=<variable>] -P expect_exit.cmake
#   PLACES            <dir> is removed, then the program runs with SJPORT_PLACES=<dir>
#   INSTALLATION      <dir> is made and <dir>/installation.txt holds <path>, with no line end
#   INSTALLATION_ENV  the same with the variable's value; when it is unset or empty, the script
#                     prints "SKIPPED: <variable> is not set" and runs nothing (the test's
#                     SKIP_REGULAR_EXPRESSION)
#   FILES             each path is made a file holding "x" before the run, its folders made
#   FOLDERS, ABSENT   after the run, each path must be a folder, or must not exist
#   INSTALL_ENV       --install <the variable's value> appended to ARGS (a replay's options go in
#                     any order); when it is unset or empty, "SKIPPED: <variable> is not set" and
#                     nothing runs
cmake_minimum_required(VERSION 3.25)

# [DR-1.0.1 #352] No stray argument (CP_352 S1).
math(EXPR last_arg "${CMAKE_ARGC} - 1")
foreach(i RANGE 1 ${last_arg})
    if("${CMAKE_ARGV${i}}" STREQUAL "-P")
        break()
    endif()
    if(NOT "${CMAKE_ARGV${i}}" MATCHES "^-D")
        message(FATAL_ERROR "expect_exit.cmake: stray argument '${CMAKE_ARGV${i}}'.")
    endif()
endforeach()

if(NOT DEFINED PROGRAM OR NOT DEFINED EXPECTED)
    message(FATAL_ERROR "expect_exit.cmake: PROGRAM and EXPECTED are required.")
endif()
if(NOT EXISTS "${PROGRAM}")
    message(FATAL_ERROR "expect_exit.cmake: ${PROGRAM} does not exist.")
endif()

# [DR-1.0.1 #108] A replay's installation from the environment (CP_108 D-10).
if(DEFINED INSTALL_ENV)
    if(NOT DEFINED ENV{${INSTALL_ENV}} OR "$ENV{${INSTALL_ENV}}" STREQUAL "")
        message(STATUS "SKIPPED: ${INSTALL_ENV} is not set")
        return()
    endif()
    list(APPEND ARGS --install "$ENV{${INSTALL_ENV}}")
endif()

# [DR-1.0.1 #60] The data folder and what the run starts from (D-11).
set(installation "")
if(DEFINED INSTALLATION_ENV)
    if(NOT DEFINED ENV{${INSTALLATION_ENV}} OR "$ENV{${INSTALLATION_ENV}}" STREQUAL "")
        message(STATUS "SKIPPED: ${INSTALLATION_ENV} is not set")
        return()
    endif()
    set(installation "$ENV{${INSTALLATION_ENV}}")
elseif(DEFINED INSTALLATION)
    set(installation "${INSTALLATION}")
endif()
if(NOT installation STREQUAL "" AND NOT DEFINED PLACES)
    message(FATAL_ERROR "expect_exit.cmake: INSTALLATION and INSTALLATION_ENV need PLACES.")
endif()
if(DEFINED PLACES)
    file(REMOVE_RECURSE "${PLACES}")
    if(EXISTS "${PLACES}")
        message(FATAL_ERROR "expect_exit.cmake: cannot remove ${PLACES}.")
    endif()
    set(ENV{SJPORT_PLACES} "${PLACES}")
    if(NOT installation STREQUAL "")
        file(MAKE_DIRECTORY "${PLACES}")
        file(WRITE "${PLACES}/installation.txt" "${installation}")
    endif()
endif()
foreach(path IN LISTS FILES)
    cmake_path(GET path PARENT_PATH parent)
    file(MAKE_DIRECTORY "${parent}")
    file(WRITE "${path}" "x")
endforeach()

# A crash or a timeout yields a text instead of a number, which never equals EXPECTED. stdout goes
# to CTest's output as before; stderr is kept for the checks.
execute_process(COMMAND "${PROGRAM}" ${ARGS}
    RESULT_VARIABLE result
    ERROR_VARIABLE stderr_text
    TIMEOUT 25)

set(problems "")
if(NOT "${result}" STREQUAL "${EXPECTED}")
    string(APPEND problems "\n  ended with '${result}'; expected exit code ${EXPECTED}")
endif()
foreach(text IN LISTS STDERR_HAS)
    string(FIND "${stderr_text}" "${text}" at)
    if(at EQUAL -1)
        string(APPEND problems "\n  stderr lacks '${text}'")
    endif()
endforeach()
foreach(text IN LISTS STDERR_LACKS)
    string(FIND "${stderr_text}" "${text}" at)
    if(NOT at EQUAL -1)
        string(APPEND problems "\n  stderr holds '${text}'")
    endif()
endforeach()
# [DR-1.0.1 #60] What the run left (D-11).
foreach(path IN LISTS FOLDERS)
    if(NOT IS_DIRECTORY "${path}")
        string(APPEND problems "\n  ${path} is not a folder")
    endif()
endforeach()
foreach(path IN LISTS ABSENT)
    if(EXISTS "${path}")
        string(APPEND problems "\n  ${path} exists")
    endif()
endforeach()
if(NOT problems STREQUAL "")
    message(FATAL_ERROR "${PROGRAM} ${ARGS}:${problems}\n--- stderr ---\n${stderr_text}--- end ---")
endif()
message(STATUS "${PROGRAM} exited with ${result}, as expected.")
