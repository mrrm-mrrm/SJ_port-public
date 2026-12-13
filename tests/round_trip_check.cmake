# [DR-1.0.1 #132] tools.round_trip_check (TA-1.0.1.5 §8, AD-11; TA-1.0.1 Q-7's placeholder; GD-1.0.1
# AC-25, PD-13; coding plan CP_132 D-6): after space.round_trip, through the fixture it sets up,
# runs SJ_decomp's checker on every file the port wrote:
#   <PYTHON> -B <SJ_DECOMP>/tools/fmt/save.py --check <case>/out/RT.GSF RT.PTY RT.SFI
#       <case>/save/DEFAULT.NAM <case>/current
# [DR-1.0.1 #184] The save RT is the port's one file save/RT_save.sav, whose three sections
# space.round_trip writes out as out/RT.GSF, RT.PTY and RT.SFI (TA-1.0.1.7 §8; coding plan CP_184).
# per case under <SCRATCH>, each exiting 0 with "15 file(s), 0 error(s)" (the save's four files and
# the eleven state files of its current game). The cases expected are the ones space.round_trip
# runs: the sandbox's S1-S7 with SJPORT_GAME_DIR set at ctest time, P7.04's six with SJ_decomp's
# traces/p704; with neither, it prints SKIPPED: and passes before running anything. -B keeps
# SJ_decomp free of __pycache__.
# [DR-1.0.1 #226] AT_OTC (P7.01's at_otc snapshot, a save with an enemy in combat: TA-1.0.1.8 §8;
# coding plan CP_226 §4 RC-1), with SJPORT_GAME_DIR set and SJ_decomp's
# traces/p701/grapple_loot/at_otc present, is checked the same way and then compared field by field
# with the snapshot's own .GSF (GD-1.0.1 AC-25):
#   <PYTHON> -B <SJ_DECOMP>/tools/fmt/save.py --diff <at_otc>/TEMP.GSF <case>/out/RT.GSF
# must print exactly the original's load-and-save's twelve fields (CP_226 F-6), then
# "12 field(s) differ". AT_OTC_ECHP is not listed.
# Run as: cmake -DPYTHON=<python or empty> -DSJ_DECOMP=<dir> -DSCRATCH=<space.round_trip's scratch>
#   -P round_trip_check.cmake

# The two lists of tests/space/test_round_trip.c's table (its SANDBOX and P7 rows).
set(sandbox_cases S1 S2 S3 S4 S5 S6 S7)
set(p704_cases P704BA P704BB P704CA P704CB P704TA P704TB)
# [DR-1.0.1 #226] The enemy's case, its snapshot and the twelve lines of its diff (CP_226 F-6).
set(at_otc "${SJ_DECOMP}/traces/p701/grapple_loot/at_otc")
set(at_otc_diff
    "fields.game.enemy.slots[0].item: 0 -> 55"
    "fields.game.enemy.slots[1].item: 0 -> 55"
    "fields.game.enemy.slots[2].item: 0 -> 52"
    "fields.game.enemy.maneuver_base: 3 -> 5"
    "fields.game.enemy.party: '0000:0000' -> '46ff:00cf'"
    "fields.game.enemy.air_quality: 3 -> 0"
    "fields.game.enemy.helm: 0 -> 4"
    "fields.game.enemy_weapons[0].flags: 128 -> 64"
    "fields.game.enemy_weapons[1].flags: 128 -> 64"
    "fields.game.enemy_weapons[2].flags: 128 -> 64"
    "fields.heading_dot.x: 191 -> 225"
    "fields.heading_dot.y: 43 -> 30"
    "12 field(s) differ")

set(cases "")
# [maintenance #391] No SJ_decomp beside the source (the public snapshot): save.py is not there.
if(DEFINED REFERENCE AND NOT REFERENCE)
    message(STATUS "SKIPPED: tools.round_trip_check: SJ_decomp is not beside the source.")
    return()
endif()
if(DEFINED ENV{SJPORT_GAME_DIR} AND NOT "$ENV{SJPORT_GAME_DIR}" STREQUAL "")
    list(APPEND cases ${sandbox_cases})
    if(IS_DIRECTORY "${at_otc}") # [DR-1.0.1 #226]
        list(APPEND cases AT_OTC)
    else()
        message(STATUS "tools.round_trip_check: ${at_otc} is missing; AT_OTC is not checked.")
    endif()
else()
    message(STATUS "tools.round_trip_check: SJPORT_GAME_DIR is not set; the sandbox's saves "
        "S1-S7 are not checked.")
endif()
if(IS_DIRECTORY "${SJ_DECOMP}/traces/p704")
    list(APPEND cases ${p704_cases})
else()
    message(STATUS "tools.round_trip_check: ${SJ_DECOMP}/traces/p704 is missing; P7.04's saves "
        "are not checked.")
endif()
if(NOT cases)
    message(STATUS "SKIPPED: tools.round_trip_check: neither SJPORT_GAME_DIR nor "
        "${SJ_DECOMP}/traces/p704 is present, so space.round_trip ran no case.")
    return()
endif()

if(NOT PYTHON)
    message(FATAL_ERROR "tools.round_trip_check: configure found no Python 3 interpreter "
        "(find_package(Python3 COMPONENTS Interpreter)).")
endif()
set(tool "${SJ_DECOMP}/tools/fmt/save.py")
if(NOT EXISTS "${tool}")
    message(FATAL_ERROR "tools.round_trip_check: ${tool} not found.")
endif()

set(summary "")
foreach(case IN LISTS cases)
    set(dir "${SCRATCH}/${case}")
    set(files "${dir}/out/RT.GSF" "${dir}/out/RT.PTY" "${dir}/out/RT.SFI"
        "${dir}/save/DEFAULT.NAM")
    foreach(file IN LISTS files)
        if(NOT EXISTS "${file}" OR IS_DIRECTORY "${file}")
            message(FATAL_ERROR "tools.round_trip_check: ${case}: ${file} is missing "
                "(space.round_trip wrote no such file).")
        endif()
    endforeach()
    if(NOT IS_DIRECTORY "${dir}/current")
        message(FATAL_ERROR "tools.round_trip_check: ${case}: ${dir}/current is missing.")
    endif()
    execute_process(
        COMMAND "${PYTHON}" -B "${tool}" --check ${files} "${dir}/current"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "tools.round_trip_check: ${case}: save.py exited ${result}\n"
            "${output}\n${errors}")
    endif()
    if(NOT output MATCHES "(^|\n)15 file\\(s\\), 0 error\\(s\\)(\r?\n|$)")
        message(FATAL_ERROR "tools.round_trip_check: ${case}: save.py did not check 15 files "
            "without an error\n${output}\n${errors}")
    endif()
    message("${output}")
    # [DR-1.0.1 #226] AT_OTC: the save's .GSF against the snapshot's, line for line (CRLF stripped).
    if(case STREQUAL "AT_OTC")
        execute_process(
            COMMAND "${PYTHON}" -B "${tool}" --diff "${at_otc}/TEMP.GSF" "${dir}/out/RT.GSF"
            RESULT_VARIABLE result
            OUTPUT_VARIABLE output
            ERROR_VARIABLE errors)
        string(REPLACE "\r" "" diff "${output}")
        string(REGEX REPLACE "\n$" "" diff "${diff}")
        string(REPLACE "\n" ";" diff "${diff}")
        if(NOT result EQUAL 0 OR NOT diff STREQUAL "${at_otc_diff}")
            message(FATAL_ERROR "tools.round_trip_check: AT_OTC: save.py --diff exited ${result} "
                "and did not print the twelve fields of the original's load and save\n"
                "${output}\n${errors}")
        endif()
        message("${output}")
    endif()
    string(APPEND summary "${case}: passed\n")
endforeach()
list(LENGTH cases n)
message(STATUS "tools.round_trip_check: ${n} case(s) checked\n${summary}")
