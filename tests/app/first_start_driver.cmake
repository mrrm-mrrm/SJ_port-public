# [DR-1.0.1 #59] [DR-1.0.1 #108] app.first_start_sandbox's fixture app.first_start_driver
# (TA-1.0.1.2 §8; TA-1.0.1.1 §4.10 step 4; coding plan CP_59 D-12): with SJPORT_GAME_DIR set at
# ctest time, runs the driver's --no-run on SJ_decomp's intro scenario,
#   <PYTHON> -B <REPO>/tools/port_scenario.py <SJ_DECOMP>/tools/scenarios/intro.txt --no-run
#       --install $ENV{SJPORT_GAME_DIR} --out <OUT>/port --orig <OUT>/no_orig
# so app.first_start_sandbox compares the first start with <OUT>/port/sandbox/save and current.
# --no-run runs neither the port nor the original, the GOG folder is only checked by path, and
# -B with the driver's own bytecode switch keeps every write out of SJ_decomp (TA-1.0.1.1 §4.10);
# <OUT>/no_orig does not exist, so a stale tmp/oracle/intro/orig cannot turn into a setup error.
# Without SJPORT_GAME_DIR it does nothing and passes (matches_driver then skips); with it, a missing
# Python, driver or scenario, a failing driver or a missing store folder fails it.
# #108 (TA-1.0.1.4 AD-13; coding plan CP_108 D-9): NAME names the fixture in the messages
# (default app.first_start_driver), and each REQUIRE path, under <OUT>/port/sandbox, must be a file
# after the driver (app.sjport_sf3_main_driver requires current/DEFAULT.PTY).
# Run as: cmake -DPYTHON=<python or empty> -DREPO=<SJ_port> -DSJ_DECOMP=<dir> -DOUT=<dir>
#     [-DNAME=<test name>] [-DREQUIRE=<path>[;<path>...]] -P first_start_driver.cmake
# [DR-1.0.1 #108]
if(NOT DEFINED NAME OR NAME STREQUAL "")
    set(NAME app.first_start_driver)
endif()
if(NOT DEFINED ENV{SJPORT_GAME_DIR} OR "$ENV{SJPORT_GAME_DIR}" STREQUAL "")
    message(STATUS "${NAME}: SJPORT_GAME_DIR is not set; nothing prepared "
        "(its readers skip).")
    return()
endif()
# [maintenance #391] No SJ_decomp beside the source (the public snapshot): as without the variable.
if(DEFINED REFERENCE AND NOT REFERENCE)
    message(STATUS "${NAME}: SJ_decomp is not beside the source; nothing prepared (its readers skip).")
    return()
endif()
if(NOT PYTHON)
    message(FATAL_ERROR "${NAME}: configure found no Python 3 interpreter "
        "(find_package(Python3 COMPONENTS Interpreter)).")
endif()
set(driver "${REPO}/tools/port_scenario.py")
set(scenario "${SJ_DECOMP}/tools/scenarios/intro.txt")
foreach(needed IN ITEMS "${driver}" "${scenario}")
    if(NOT EXISTS "${needed}")
        message(FATAL_ERROR "${NAME}: ${needed} not found (SJ_decomp beside SJ_port).")
    endif()
endforeach()
file(REMOVE_RECURSE "${OUT}")
execute_process(
    COMMAND "${PYTHON}" -B "${driver}" "${scenario}" --no-run --install "$ENV{SJPORT_GAME_DIR}"
        --out "${OUT}/port" --orig "${OUT}/no_orig"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "${NAME}: port_scenario.py exited ${result}\n${output}\n${errors}")
endif()
foreach(store IN ITEMS save current)
    if(NOT IS_DIRECTORY "${OUT}/port/sandbox/${store}")
        message(FATAL_ERROR "${NAME}: the driver made no ${OUT}/port/sandbox/${store}\n"
            "${output}\n${errors}")
    endif()
endforeach()
# [DR-1.0.1 #108] The files the fixture's reader needs (CP_108 D-9).
foreach(required IN LISTS REQUIRE)
    if(NOT EXISTS "${OUT}/port/sandbox/${required}" OR IS_DIRECTORY "${OUT}/port/sandbox/${required}")
        message(FATAL_ERROR "${NAME}: ${OUT}/port/sandbox/${required} is not a file\n"
            "${output}\n${errors}")
    endif()
endforeach()
message(STATUS "${NAME}: the driver's sandbox is in ${OUT}/port/sandbox\n${output}")
