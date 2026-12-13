# [DR-1.0.1 #27] [DR-1.0.1 #96] [DR-1.0.1 #98] Tests of T-1.1, registered with CTest (coding plan
# CP_27 S7).
# [DR-1.0.1 #368] nukedopl3.dll's own test: it links the DLL and includes opl3.h (coding plan
# CP_368 S6, D-7; TA-1.0.1.12 §10 T-1.1).
sjport_add_test(NAME audio.nuked SOURCES audio/test_nuked.c LINKS nukedopl3)

# [DR-1.0.1 #37] Smoke tests of sjport (TA-1.0.1 §10 T-1.1). expect_exit.cmake checks the exact
# exit code, which CTest alone cannot tell from a crash.
set(expect_exit "${CMAKE_CURRENT_SOURCE_DIR}/app/expect_exit.cmake")

# [DR-1.0.1 #34] Tests that write files do so under <build>/tests/scratch/<name>/, which
# tests.scratch_clean empties before them (coding plan CP_34 S8).
set(test_scratch "${CMAKE_CURRENT_BINARY_DIR}/scratch")
add_test(NAME tests.scratch_clean COMMAND "${CMAKE_COMMAND}" -E rm -rf "${test_scratch}")
set_tests_properties(tests.scratch_clean PROPERTIES FIXTURES_SETUP test_scratch)
# [maintenance #391] The reference repository SJ_decomp beside the source. The oracle fixtures
# (content.lib_extract, tools.fmt_*_dump, the first-start and SF3 drivers, tools.round_trip_check)
# run its tools or read its scenarios and traces. The public snapshot (documents/process/RELEASING.md)
# has no SJ_decomp: there REFERENCE is OFF, they run as without SJPORT_GAME_DIR, write nothing, and
# their readers skip. The development repository (it has documents/) must have it, so that a wrong
# path never turns into skips.
cmake_path(SET sj_decomp NORMALIZE "${PROJECT_SOURCE_DIR}/../SJ_decomp")
set(sj_reference ON)
if(NOT IS_DIRECTORY "${sj_decomp}/tools")
    if(IS_DIRECTORY "${PROJECT_SOURCE_DIR}/documents")
        message(FATAL_ERROR "SJ_decomp not found at ${sj_decomp}: the development repository's "
            "oracle tests need it beside SJ_port.")
    endif()
    set(sj_reference OFF)
    message(STATUS "SJ_decomp is not beside the source: its oracle fixtures write nothing and "
        "the tests that read them skip.")
endif()
# [DR-1.0.1 #70] Where tools.fmt_pictures_dump writes (below); set here because picture tests
# registered above the content block read it (coding plan CP_70 D-8).
set(fmt_pictures_out "${test_scratch}/fmt_pictures")
# [DR-1.0.1 #94] Where tools.fmt_records_dump writes (below), for the same reason (coding plan CP_94 D-9).
set(fmt_records_out "${test_scratch}/fmt_records")
# [DR-1.0.1 #370] Where tools.fmt_sound_dump writes (below), for the same reason (coding plan
# CP_370 S3).
set(fmt_sound_out "${test_scratch}/fmt_sound")

# [DR-1.0.1 #60] Every CTest that can reach host_choose_folder or sjport's start-up runs headless
# (TA-1.0.1.2 AD-11; coding plan CP_60 D-10): SDL's dummy video driver, under which host shows no
# dialog, and SDL_FILE_DIALOG_DRIVER, set to anything, under which SDL 3.4.18's Windows folder
# dialog fails at once without opening, so not even a broken dummy guard can open one on the
# desktop. sjport's data folder beside it must never appear (TA-1.0.1.2 AD-11, AD-17).
set(headless_env "SDL_VIDEO_DRIVER=dummy;SDL_FILE_DIALOG_DRIVER=none")
set(sjport_data_beside "$<TARGET_FILE_DIR:sjport>/SJ_port_data")

# [DR-1.0.1 #37] [DR-1.0.1 #60] [DR-1.0.1 #108] Replaced #27's app.sjport_starts_sdl (TA-1.0.1.1 §8;
# coding plan CP_37 S4). #60 (TA-1.0.1.2 §4.5.1, §6, §8, AD-11; coding plan CP_60 D-11): start-up
# runs first, so these cases run in the debug presets, where SJPORT_PLACES names a data folder in
# scratch. The first case names a missing folder: the check's message on stderr, the dialog shown
# nowhere under the dummy driver (its guard's log line), a cancel, exit 0, the window never shown
# and nothing created. The second, app_main's exit 1 after the creation message, makes the save
# folder's place a file (its installation.txt names SJ_decomp's sandbox, SJPORT_GAME_DIR, read at
# ctest time; skipped without it); AD-18's ten refused renames take about a second. #108
# (TA-1.0.1.4 AD-13; coding plan CP_108 D-5): app.sjport_reaches_sj_main and its first-start checks
# are gone, since a run without the replay mode now waits at the title, which only a kill would
# end; the whole path is app.sjport_reaches_sf3_main's (the replay block below) and the sj-run
# skill's run c.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(smoke "${test_scratch}/sjport_cancel")
    add_test(NAME app.sjport_reaches_sj_main_cancel
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport>" -DEXPECTED=0
            "-DPLACES=${smoke}/data" "-DINSTALLATION=${smoke}/no_such_folder"
            "-DSTDERR_HAS=cannot be read.;host_choose_folder: no dialog under the dummy driver"
            "-DSTDERR_LACKS=Internal error;host_show_window"
            "-DABSENT=${smoke}/data/save;${smoke}/data/current;${smoke}/data/save.new;${smoke}/data/current.new;${sjport_data_beside}"
            -P "${expect_exit}")
    set(smoke "${test_scratch}/sjport_create_fail/data")
    add_test(NAME app.sjport_reaches_sj_main_create_fail
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport>" -DEXPECTED=1
            "-DPLACES=${smoke}" -DINSTALLATION_ENV=SJPORT_GAME_DIR "-DFILES=${smoke}/save"
            "-DSTDERR_HAS=Spelljammer cannot create"
            "-DSTDERR_LACKS=Internal error;host_show_window"
            "-DABSENT=${smoke}/current;${smoke}/save.new;${smoke}/current.new;${sjport_data_beside}"
            -P "${expect_exit}")
    set_tests_properties(app.sjport_reaches_sj_main_cancel
        app.sjport_reaches_sj_main_create_fail PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "${headless_env}"
        FIXTURES_REQUIRED test_scratch)
    set_tests_properties(app.sjport_reaches_sj_main_create_fail
        PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED:")
    # [DR-1.0.1 #323] The normal path, whatever a developer's SJPORT_START (CP_323 D-5).
    set_tests_properties(app.sjport_reaches_sj_main_cancel app.sjport_reaches_sj_main_create_fail
        PROPERTIES ENVIRONMENT_MODIFICATION "SJPORT_START=unset:")
endif()
# [DR-1.0.1 #37] [DR-1.0.1 #60] SDL cannot start: exit 1 with no box (TA-1.0.1.1 §4.2 app_main),
# before start-up, so nothing appears beside sjport (TA-1.0.1.2 AD-11; coding plan CP_60 D-11).
add_test(NAME app.sjport_reports_sdl_failure
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport>" -DEXPECTED=1
        "-DSTDERR_LACKS=Internal error" "-DABSENT=${sjport_data_beside}" -P "${expect_exit}")
set_tests_properties(app.sjport_reports_sdl_failure PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=nosuchdriver;SDL_FILE_DIALOG_DRIVER=none"
    ENVIRONMENT_MODIFICATION "SJPORT_START=unset:") # [DR-1.0.1 #323] CP_323 D-5
# [DR-1.0.1 #352] expect_exit.cmake refuses an argument that no -D carries, such as the second text
# of a list whose ";" the registration split (coding plan CP_352 S1). The program is never run.
add_test(NAME app.expect_exit_stray_argument
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=${CMAKE_COMMAND}" -DARGS=--version -DEXPECTED=0
        "-DSTDERR_LACKS=hook:" "second text" -P "${expect_exit}")
set_tests_properties(app.expect_exit_stray_argument PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "stray argument 'second text'")
# [DR-1.0.1 #323] A release build has no SJPORT_START path (TA-1.0.1.10 AD-16; coding plan CP_323
# D-4, D-5): the malformed value that gives a debug build exit 3 changes nothing, so SDL's failure
# ends the run with exit 1, with no message and nothing beside sjport.
if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_test(NAME app.start_env_release_ignores
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport>" -DEXPECTED=1
            "-DSTDERR_LACKS=SJPORT_START" "-DABSENT=${sjport_data_beside}" -P "${expect_exit}")
    set_tests_properties(app.start_env_release_ignores PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SJPORT_START=OTC 1 1 256;SDL_VIDEO_DRIVER=nosuchdriver;SDL_FILE_DIALOG_DRIVER=none")
endif()

# [DR-1.0.1 #34] sjport_add_test with the test's scratch folder as SJPORT_TEST_SCRATCH.
function(sjport_add_scratch_test name scratch_name)
    sjport_add_test(NAME ${name} ${ARGN})
    string(REPLACE "." "_" target "test_${name}")
    target_compile_definitions(${target} PRIVATE
        "SJPORT_TEST_SCRATCH=\"${test_scratch}/${scratch_name}\"")
    set_tests_properties(${name} PROPERTIES FIXTURES_REQUIRED test_scratch)
endfunction()

# [DR-1.0.1 #34] host and engine/trace (TA-1.0.1.1 §8).
sjport_add_scratch_test(host.picture host_picture SOURCES host/test_picture.c LINKS sj_host)
sjport_add_scratch_test(host.box_files host_box_files
    SOURCES host/test_box_files.c LINKS sj_host)
# [DR-1.0.1 #60] Its box.choose_folder_dummy case reaches host_choose_folder (coding plan CP_60
# D-10).
set_tests_properties(host.box_files PROPERTIES ENVIRONMENT "${headless_env}")
sjport_add_test(NAME trace.log SOURCES trace/test_log.c LINKS sj_engine_trace)

# [DR-1.0.1 #35] host's time and input events (TA-1.0.1.1 §8; coding plan CP_35 S7).
sjport_add_test(NAME host.clock SOURCES host/test_clock.c LINKS sj_host)
sjport_add_test(NAME host.scancodes SOURCES host/test_scancodes.c LINKS sj_host)
sjport_add_test(NAME host.input SOURCES host/test_input.c LINKS sj_host)

# [DR-1.0.1 #369] host's audio device (TA-1.0.1.12 §4.3, §8; coding plan CP_369 D-11): one
# executable, registered by hand as app.startup is, run as two CTests by suite. host.audio runs on
# SDL's dummy audio driver, whose request SDL_AUDIO_DEVICE_SAMPLE_FRAMES fixes at 2,500 frames;
# host.audio_no_driver names a driver that does not exist. The test's main refuses to run without
# a dummy video driver and one of the two audio drivers. A run of no case fails each.
add_executable(test_host_audio host/test_audio.c)
sjport_target_defaults(test_host_audio)
target_link_libraries(test_host_audio PRIVATE utest sj_host)
add_test(NAME host.audio COMMAND test_host_audio "--filter=audio.*")
add_test(NAME host.audio_no_driver COMMAND test_host_audio "--filter=audio_no_driver.*")
set_tests_properties(host.audio host.audio_no_driver PROPERTIES
    TIMEOUT 30
    FAIL_REGULAR_EXPRESSION "Running 0 test cases")
set_tests_properties(host.audio PROPERTIES ENVIRONMENT
    "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_AUDIO_DEVICE_SAMPLE_FRAMES=2500")
set_tests_properties(host.audio_no_driver PROPERTIES ENVIRONMENT
    "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=nosuchdriver")
# [DR-1.0.1 #381] host.audio_no_video: host_init's drivers against a video driver that does not
# exist (coding plan CP_381 §4).
add_test(NAME host.audio_no_video COMMAND test_host_audio "--filter=audio_no_video.*")
set_tests_properties(host.audio_no_video PROPERTIES
    TIMEOUT 30
    FAIL_REGULAR_EXPRESSION "Running 0 test cases"
    ENVIRONMENT "SDL_VIDEO_DRIVER=nosuchdriver;SDL_AUDIO_DRIVER=dummy")

# [DR-1.0.1 #38] engine/input's ring and keyboard model (TA-1.0.1.1 §4.3, §8; coding plan CP_38
# S7). Both run host headless in virtual time.
sjport_add_test(NAME input.keyboard SOURCES input/test_keyboard.c LINKS sj_engine_input sj_host)
sjport_add_test(NAME input.ring SOURCES input/test_ring.c LINKS sj_engine_input sj_host)

# [DR-1.0.1 #39] engine/tick's clocks and tick service in virtual time (TA-1.0.1.1 §4.4, §8; coding
# plan CP_39 S4). The default pause box's fatal shows a box: SDL's dummy driver keeps its text on
# stderr, and the test's main refuses to run without it, as proc.switch's.
sjport_add_test(NAME tick.service SOURCES tick/test_service.c
    LINKS sj_engine_tick sj_engine_input sj_engine_proc sj_host)
set_tests_properties(tick.service PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
# [DR-1.0.1 #143] engine/tick's calendar lists (TA-1.0.1.6 §4.3, §8; coding plan CP_143 §4), in
# events.bus's style: the plain build's cases each start from tick_reset's empty lists; a second
# build of the same source with CALENDAR_EXITS runs each fatal row in its own process, one CTest
# tick.calendar_<case> through expect_exit.cmake. The capacity and period boundaries are split
# across the two builds (the plain one accepts the 8th and periods 0 and 1, the exits one rejects
# the 9th, 2 and -1), so neither build can be dropped alone. A fatal shows a box: SDL's dummy
# driver keeps its text on stderr, and the tests' main refuses to run without it. Every case
# writes its marker "<ID> ok" (the ID is the case's first two parts) before its fatal call, and
# "returned" after it.
set(tick_calendar_links sj_engine_tick sj_engine_input sj_engine_proc sj_host)
sjport_add_test(NAME tick.calendar SOURCES tick/test_calendar.c LINKS ${tick_calendar_links})
set_tests_properties(tick.calendar PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_tick_calendar_exits tick/test_calendar.c)
sjport_target_defaults(test_tick_calendar_exits)
target_compile_definitions(test_tick_calendar_exits PRIVATE CALENDAR_EXITS)
target_link_libraries(test_tick_calendar_exits PRIVATE utest ${tick_calendar_links})
function(sjport_add_calendar_exit case fn)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME tick.calendar_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_tick_calendar_exits>"
            "-DARGS=--filter=calendar_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fn}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(tick.calendar_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_calendar_exit(X_1_ninth_minute tick_calendar_subscribe)
sjport_add_calendar_exit(X_2_ninth_day tick_calendar_subscribe)
sjport_add_calendar_exit(X_3_period_past_the_last tick_calendar_subscribe)
sjport_add_calendar_exit(X_4_negative_period tick_calendar_subscribe)
sjport_add_calendar_exit(X_5_bad_period_null tick_calendar_subscribe)
sjport_add_calendar_exit(X_6_run_past_the_last tick_calendar_run)
sjport_add_calendar_exit(X_7_run_negative tick_calendar_run)

# [DR-1.0.1 #40] engine/draw's video module, draw buffers and software cursor in virtual time
# (TA-1.0.1.1 §4.5, §8; coding plan CP_40 S6). host_init(true) is headless and nothing here shows a
# box.
# [DR-1.0.1 #201] draw.video and draw.drawbuf are scratch tests linking engine/trace, since their
# trace cases write presents.tsv under SJPORT_TRACE (coding plan CP_201 D-12), as draw.clip.
set(draw_links sj_engine_draw sj_engine_tick sj_engine_input sj_host)
sjport_add_scratch_test(draw.video draw_video SOURCES draw/test_video.c
    LINKS ${draw_links} sj_engine_trace)
sjport_add_scratch_test(draw.drawbuf draw_drawbuf SOURCES draw/test_drawbuf.c
    LINKS ${draw_links} sj_engine_trace)
sjport_add_test(NAME draw.cursor SOURCES draw/test_cursor.c LINKS ${draw_links})

# [DR-1.0.1 #68] engine/draw's primitives, layers and line clippers (TA-1.0.1.3 §4.2, §4.3, §8;
# coding plan CP_68 §4, S6): deterministic, host headless. draw.clip is a scratch test, since its
# trace case writes its files. The exit build, a second build of draw.primitives' source with
# PRIMITIVES_EXITS, ends the process through error_exit, each case one CTest through
# expect_exit.cmake, as files.layer's exits.
set(draw_primitive_links ${draw_links} sj_engine_mem sj_engine_proc sj_engine_trace)
sjport_add_test(NAME draw.primitives SOURCES draw/test_primitives.c
    LINKS ${draw_primitive_links})
sjport_add_scratch_test(draw.clip draw_clip SOURCES draw/test_clip.c
    LINKS ${draw_primitive_links})
# [DR-1.0.1 #69] The four scalers and their clipping front end (TA-1.0.1.3 §4.2, §8; CP_69 §4). The
# model sweeps take longer than the default 30 s under the sanitizer preset (CP_69 §4, R-4).
# [ai-tooling #209] 240 s: 31-46 s alone under the sanitizer preset, 82 s under ctest -j4 (#207).
sjport_add_test(NAME draw.scalers SOURCES draw/test_scalers.c LINKS ${draw_primitive_links})
set_tests_properties(draw.scalers PROPERTIES TIMEOUT 240)
# [DR-1.0.1 #71] The MSH images and the decompression buffer (TA-1.0.1.3 §4.3, §8; coding plan
# CP_71 D-11): deterministic, host headless, against the pictures' oracle (T-1.3's fixture); its
# dump cases skip without SJPORT_GAME_DIR. A second build with MSH_EXITS ends the process through
# error_exit, one CTest through expect_exit.cmake, as draw.primitives_*.
sjport_add_scratch_test(draw.msh draw_msh SOURCES draw/test_msh.c
    LINKS ${draw_primitive_links} sj_engine_files sj_engine_content)
target_compile_definitions(test_draw_msh PRIVATE "FMT_PICTURES_OUT=\"${fmt_pictures_out}\"")
set_tests_properties(draw.msh PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED "test_scratch;fmt_pictures")
add_executable(test_draw_msh_exits draw/test_msh.c)
sjport_target_defaults(test_draw_msh_exits)
target_compile_definitions(test_draw_msh_exits PRIVATE MSH_EXITS)
target_link_libraries(test_draw_msh_exits PRIVATE
    utest ${draw_primitive_links} sj_engine_files sj_engine_content)
add_test(NAME draw.msh_decomp_no_memory
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_draw_msh_exits>"
        "-DARGS=--filter=msh_exit.EXI_1_decomp_no_memory" -DEXPECTED=1
        "-DSTDERR_HAS=Error code 152." -P "${expect_exit}")
set_tests_properties(draw.msh_decomp_no_memory PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
# [DR-1.0.1 #72] [DR-1.0.1 #87] The PCX pictures (TA-1.0.1.3 §4.3, §8, AD-12 (q); coding plans
# CP_72 D-6, CP_87 D-6): as draw.msh; each case of the exit build is one CTest draw.pcx_<case>.
sjport_add_scratch_test(draw.pcx draw_pcx SOURCES draw/test_pcx.c
    LINKS ${draw_primitive_links} sj_engine_files sj_engine_content)
target_compile_definitions(test_draw_pcx PRIVATE "FMT_PICTURES_OUT=\"${fmt_pictures_out}\"")
set_tests_properties(draw.pcx PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED "test_scratch;fmt_pictures")
add_executable(test_draw_pcx_exits draw/test_pcx.c)
sjport_target_defaults(test_draw_pcx_exits)
target_compile_definitions(test_draw_pcx_exits PRIVATE PCX_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/draw_pcx_exits\"")
target_link_libraries(test_draw_pcx_exits PRIVATE
    utest ${draw_primitive_links} sj_engine_files sj_engine_content)
function(sjport_add_pcx_exit case)
    add_test(NAME draw.pcx_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_draw_pcx_exits>"
            "-DARGS=--filter=pcx_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(draw.pcx_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_pcx_exit(show_missing "-DSTDERR_HAS=Error code 2673.")
sjport_add_pcx_exit(draw_missing "-DSTDERR_HAS=Error code 2791.")
sjport_add_pcx_exit(show_no_memory "-DSTDERR_HAS=Error code 2679.")
sjport_add_pcx_exit(draw_no_memory "-DSTDERR_HAS=Error code 2797.")
sjport_add_pcx_exit(show_empty "-DSTDERR_HAS=Error code 2679.")
sjport_add_pcx_exit(draw_empty "-DSTDERR_HAS=Error code 2797.")
sjport_add_pcx_exit(show_manifest_missing "-DSTDERR_HAS=Cannot read the game file MTITLE.PCX."
    "-DSTDERR_LACKS=Error code")
# [DR-1.0.1 #144] X-M: mpl_load's manifest name missing from the installation.
sjport_add_pcx_exit(mpl_manifest_missing "-DSTDERR_HAS=Cannot read the game file NAVWIN.MPL."
    "-DSTDERR_LACKS=Error code")
sjport_add_pcx_exit(show_short "-DSTDERR_HAS=Internal error: pcx_show."
    "-DSTDERR_LACKS=Error code")
sjport_add_pcx_exit(draw_short "-DSTDERR_HAS=Internal error: pcx_draw."
    "-DSTDERR_LACKS=Error code")
sjport_add_pcx_exit(draw_short_one "-DSTDERR_HAS=Internal error: pcx_draw."
    "-DSTDERR_LACKS=Error code")
sjport_add_pcx_exit(draw_768_short "-DSTDERR_HAS=Internal error: pcx_decode."
    "-DSTDERR_LACKS=Error code")
sjport_add_pcx_exit(decode_header_short "-DSTDERR_HAS=Internal error: pcx_decode."
    "-DSTDERR_LACKS=Error code")
sjport_add_pcx_exit(decode_stream_short "-DSTDERR_HAS=Internal error: pcx_decode."
    "-DSTDERR_LACKS=Error code")
sjport_add_pcx_exit(decode_value_short "-DSTDERR_HAS=Internal error: pcx_decode."
    "-DSTDERR_LACKS=Error code")
# [DR-1.0.1 #77] The fonts and text output (TA-1.0.1.3 §4.6, §8; coding plan CP_77 S6): as draw.pcx,
# its dump cases skip without SJPORT_GAME_DIR; each case of the exit build is one CTest
# text.fonts_<case>.
sjport_add_scratch_test(text.fonts text_fonts SOURCES text/test_fonts.c
    LINKS sj_engine_text ${draw_primitive_links} sj_engine_files sj_engine_content)
target_compile_definitions(test_text_fonts PRIVATE "FMT_PICTURES_OUT=\"${fmt_pictures_out}\"")
set_tests_properties(text.fonts PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED "test_scratch;fmt_pictures")
# [DR-1.0.1 #78] The text window (TA-1.0.1.3 §4.6, AD-12 (g), §8; coding plan CP_78 §4).
sjport_add_scratch_test(text.window text_window SOURCES text/test_window.c
    LINKS sj_engine_text sj_engine_events ${draw_primitive_links} sj_engine_files
        sj_engine_content)
set_tests_properties(text.window PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED test_scratch)
add_executable(test_text_fonts_exits text/test_fonts.c)
sjport_target_defaults(test_text_fonts_exits)
target_compile_definitions(test_text_fonts_exits PRIVATE TEXT_FONTS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/text_fonts_exits\"")
target_link_libraries(test_text_fonts_exits PRIVATE
    utest sj_engine_text ${draw_primitive_links} sj_engine_files sj_engine_content)
function(sjport_add_fonts_exit case)
    add_test(NAME text.fonts_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_text_fonts_exits>"
            "-DARGS=--filter=fonts_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(text.fonts_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_fonts_exit(load_manifest_missing "-DSTDERR_HAS=Cannot read the game file NORMAL.FNT."
    "-DSTDERR_LACKS=Error code")
sjport_add_fonts_exit(load_empty "-DSTDERR_HAS=Error code 2333.")
sjport_add_fonts_exit(load_no_memory "-DSTDERR_HAS=Error code 2333.")
sjport_add_fonts_exit(font_index_minus_one "-DSTDERR_HAS=Internal error: text_font.")
sjport_add_fonts_exit(font_index_three "-DSTDERR_HAS=Internal error: text_font.")
# [DR-1.0.1 #79] The MDA player (TA-1.0.1.3 §4.7, §8; coding plan CP_79 S5): as text.fonts, its dump
# cases skip without SJPORT_GAME_DIR, its 2,285 comparisons read a file each under the sanitizers,
# hence 120 s; each case of the exit build is one CTest anim.mda_<case>.
sjport_add_scratch_test(anim.mda anim_mda SOURCES anim/test_mda.c
    LINKS sj_engine_anim ${draw_primitive_links} sj_engine_files sj_engine_content)
target_compile_definitions(test_anim_mda PRIVATE "FMT_PICTURES_OUT=\"${fmt_pictures_out}\"")
set_tests_properties(anim.mda PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED "test_scratch;fmt_pictures")
add_executable(test_anim_mda_exits anim/test_mda.c)
sjport_target_defaults(test_anim_mda_exits)
target_compile_definitions(test_anim_mda_exits PRIVATE ANIM_MDA_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/anim_mda_exits\"")
target_link_libraries(test_anim_mda_exits PRIVATE
    utest sj_engine_anim ${draw_primitive_links} sj_engine_files sj_engine_content)
function(sjport_add_mda_exit case)
    add_test(NAME anim.mda_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_anim_mda_exits>"
            "-DARGS=--filter=mda_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(anim.mda_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_mda_exit(LOD_8_load_no_memory "-DSTDERR_HAS=Error code 2333.")
sjport_add_mda_exit(LOD_9_load_empty "-DSTDERR_HAS=Error code 2333.")
sjport_add_mda_exit(LOD_10_load_manifest_missing
    "-DSTDERR_HAS=Cannot read the game file SPHERE.MDA." "-DSTDERR_LACKS=Error code")
# [DR-1.0.1 #80] The BDA player (TA-1.0.1.3 §4.7, §8; coding plan CP_80 S4): as anim.mda; its dump
# cases skip without SJPORT_GAME_DIR, a play per case compares its frames; each case of the exit
# build is one CTest anim.bda_<case>.
sjport_add_scratch_test(anim.bda anim_bda SOURCES anim/test_bda.c
    LINKS sj_engine_anim ${draw_primitive_links} sj_engine_files sj_engine_content sj_engine_util)
target_compile_definitions(test_anim_bda PRIVATE "FMT_PICTURES_OUT=\"${fmt_pictures_out}\"")
set_tests_properties(anim.bda PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED "test_scratch;fmt_pictures")
add_executable(test_anim_bda_exits anim/test_bda.c)
sjport_target_defaults(test_anim_bda_exits)
target_compile_definitions(test_anim_bda_exits PRIVATE ANIM_BDA_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/anim_bda_exits\"")
target_link_libraries(test_anim_bda_exits PRIVATE
    utest sj_engine_anim ${draw_primitive_links} sj_engine_files sj_engine_content sj_engine_util)
# STDERR_HAS is one argument, so a list of texts reaches expect_exit.cmake whole.
function(sjport_add_bda_exit case stderr_has)
    add_test(NAME anim.bda_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_anim_bda_exits>"
            "-DARGS=--filter=bda_exit.${case}" -DEXPECTED=1 "-DSTDERR_HAS=${stderr_has}" ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(anim.bda_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_bda_exit(NAM_4_length_4 "Error code 127.;name=.abc")
sjport_add_bda_exit(NAM_5_dot_at_len_3 "Error code 127.;name=ab.cd")
sjport_add_bda_exit(NAM_6_dot_at_len_5 "Error code 127.;name=x.abcd")
sjport_add_bda_exit(NAM_7_long_name "Error code 127.")
sjport_add_bda_exit(NAM_8_missing "Error code 127.")
sjport_add_bda_exit(NAM_9_manifest_missing "Cannot read the game file INTRO.BDA."
    "-DSTDERR_LACKS=Error code")
sjport_add_bda_exit(KF_8_key_type "Error code 144.")
sjport_add_bda_exit(KF_9_key_type_word "Error code 144.")
sjport_add_bda_exit(KF_10_no_memory "Internal error: bda_play")
sjport_add_bda_exit(FRM_15_word_3_first "Error code 207.")
sjport_add_bda_exit(FRM_16_word_3_later "Error code 207.")
# [DR-1.0.1 #82] The GUI's controls (TA-1.0.1.3 §4.8, §8; coding plan CP_82 S5): gui.btn reads the
# pictures' oracle's btn/*.json (skipped without SJPORT_GAME_DIR, as anim.mda), gui.controls draws;
# each case of the exit builds is one CTest gui.btn_<case> or gui.controls_<case>.
set(gui_test_links sj_engine_gui sj_engine_text sj_engine_anim ${draw_primitive_links}
    sj_engine_files sj_engine_content)
sjport_add_scratch_test(gui.btn gui_btn SOURCES gui/test_btn.c LINKS ${gui_test_links})
target_compile_definitions(test_gui_btn PRIVATE "FMT_PICTURES_OUT=\"${fmt_pictures_out}\"")
set_tests_properties(gui.btn PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED "test_scratch;fmt_pictures")
sjport_add_scratch_test(gui.controls gui_controls SOURCES gui/test_controls.c LINKS ${gui_test_links})
set_tests_properties(gui.controls PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_gui_btn_exits gui/test_btn.c)
sjport_target_defaults(test_gui_btn_exits)
target_compile_definitions(test_gui_btn_exits PRIVATE GUI_BTN_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/gui_btn_exits\"")
target_link_libraries(test_gui_btn_exits PRIVATE utest ${gui_test_links})
add_executable(test_gui_controls_exits gui/test_controls.c)
sjport_target_defaults(test_gui_controls_exits)
target_compile_definitions(test_gui_controls_exits PRIVATE GUI_CONTROLS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/gui_controls_exits\"")
target_link_libraries(test_gui_controls_exits PRIVATE utest ${gui_test_links})
# One exit-build case as one CTest; the extra options name the expected stderr.
function(sjport_add_gui_exit test_name target suite case stderr_has)
    add_test(NAME ${test_name}_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:${target}>"
            "-DARGS=--filter=${suite}.${case}" -DEXPECTED=1 "-DSTDERR_HAS=${stderr_has}" ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(${test_name}_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit ALC_6_no_dia_struct "Error code 77.")
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit ALC_7_no_dia_subgadget "Error code 68.")
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit RDG_9_type_0 "Error code 329.")
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit RDG_9_type_5 "Error code 329.")
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit RDG_9_type_FFFF "Error code 329.")
# [DR-1.0.1 #82] RDG-9's high byte: a type of 0101h is not a button (added case, cycle 3).
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit RDG_9_type_0101 "Error code 329.")
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit RDG_17_length_8000 "Error code 279.")
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit RDG_17_length_FFFF "Error code 279.")
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit RDG_17_length_FFFD "Error code 279.")
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit RDG_18_no_sys_text "Error code 279.")
foreach(n 1 2 3 4)
    sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit RDG_19_no_record_type_${n}
        "Internal error: gui_control_read")
endforeach()
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit BTL_12_manifest_missing
    "Cannot read the game file PLAY.BTN." "-DSTDERR_LACKS=Error code")
sjport_add_gui_exit(gui.btn test_gui_btn_exits btn_exit BTL_13_no_memory_first_gadget
    "Error code 77.")
sjport_add_gui_exit(gui.controls test_gui_controls_exits controls_exit LBL_7_font_3
    "Internal error: text_font.")
sjport_add_gui_exit(gui.controls test_gui_controls_exits controls_exit LBL_7_font_minus_one
    "Internal error: text_font.")
sjport_add_gui_exit(gui.controls test_gui_controls_exits controls_exit LDR_7_font_3
    "Internal error: text_font.")
sjport_add_gui_exit(gui.controls test_gui_controls_exits controls_exit CRE_7_no_sys_butt
    "Internal error: gui_button_create")
sjport_add_gui_exit(gui.controls test_gui_controls_exits controls_exit SET_7_no_change_str
    "Internal error: gui_button_set_label")
# [DR-1.0.1 #83] The dispatcher and the handlers (TA-1.0.1.3 §4.9, §8; coding plan CP_83 S4):
# gui.dispatch runs in virtual time with pushed host events; each case of the exit build, AD-12
# (o)'s divisions by zero, is one CTest gui.dispatch_<case>. CP_82's INP-20 exits went with S5.
sjport_add_scratch_test(gui.dispatch gui_dispatch SOURCES gui/test_dispatch.c LINKS ${gui_test_links})
set_tests_properties(gui.dispatch PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_gui_dispatch_exits gui/test_dispatch.c)
sjport_target_defaults(test_gui_dispatch_exits)
target_compile_definitions(test_gui_dispatch_exits PRIVATE GUI_DISPATCH_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/gui_dispatch_exits\"")
target_link_libraries(test_gui_dispatch_exits PRIVATE utest ${gui_test_links})
sjport_add_gui_exit(gui.dispatch test_gui_dispatch_exits dispatch_exit X_1_scale_page_0
    "Internal error: gui_slider_scale_init")
sjport_add_gui_exit(gui.dispatch test_gui_dispatch_exits dispatch_exit X_2_scale_max_0
    "Internal error: gui_slider_scale_init")
sjport_add_gui_exit(gui.dispatch test_gui_dispatch_exits dispatch_exit X_3_sync_factor_0
    "Internal error: gui_slider_sync")
sjport_add_gui_exit(gui.dispatch test_gui_dispatch_exits dispatch_exit X_4_scroll_factor_0
    "Internal error: gui_slider_scroll_list")
sjport_add_gui_exit(gui.dispatch test_gui_dispatch_exits dispatch_exit X_5_scroll_page_0
    "Internal error: gui_slider_scroll_list")
add_executable(test_draw_primitives_exits draw/test_primitives.c)
sjport_target_defaults(test_draw_primitives_exits)
target_compile_definitions(test_draw_primitives_exits PRIVATE PRIMITIVES_EXITS)
target_link_libraries(test_draw_primitives_exits PRIVATE utest ${draw_primitive_links})
function(sjport_add_primitives_exit case expected)
    add_test(NAME draw.primitives_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_draw_primitives_exits>"
            "-DARGS=--filter=primitives_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(draw.primitives_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_primitives_exit(layer_no_record 1 "-DSTDERR_HAS=Error code 327.")
sjport_add_primitives_exit(layer_no_buffer 1 "-DSTDERR_HAS=Error code 331.")
sjport_add_primitives_exit(layer_empty 1 "-DSTDERR_HAS=Error code 331.")
sjport_add_primitives_exit(layer_empty_height 1 "-DSTDERR_HAS=Error code 331.")
sjport_add_primitives_exit(layer_both_negative 1 "-DSTDERR_HAS=Error code 331.")

# [DR-1.0.1 #41] engine/util's Borland rand, srand, time and qsort (TA-1.0.1.1 §4.6, §8; coding
# plan CP_41 S5). It uses host's virtual time only: no window, no box.
sjport_add_test(NAME util.brand SOURCES util/test_brand.c LINKS sj_engine_util sj_host)

# [DR-1.0.1 #74] engine/util's maths, dice, XOR decoders and trim (TA-1.0.1.3 §4.4, §8; coding plan
# CP_74 D-11). Its trace cases call host_init(true) and write under the scratch folder; 60 s for the
# sweeps under SJ_TRACE_FN (CP_74 R-3).
sjport_add_scratch_test(util.maths util_maths SOURCES util/test_maths.c
    LINKS sj_engine_util sj_engine_trace sj_host)
set_tests_properties(util.maths PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

# [DR-1.0.1 #75] engine/events' subscribers and emission, app's adapter and its subscription
# (TA-1.0.1.3 §4.5, §8, AD-10; coding plan CP_75 D-6, D-8). The table lives for the process, so a
# second build of the same source with BUS_EXITS runs each of its cases in its own process, one
# CTest events.bus_<case> through expect_exit.cmake. A ninth subscriber's fatal shows a box: SDL's
# dummy driver keeps its text on stderr, and the tests' main refuses to run without it. Every case
# writes its marker "<ID> ok" (the ID is the case's first two parts), so a filter that runs no case
# fails; a fatal row also requires the box's text and lacks "returned".
sjport_add_test(NAME events.bus SOURCES events/test_bus.c LINKS sj_engine_events)
set_tests_properties(events.bus PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_events_bus_exits events/test_bus.c)
sjport_target_defaults(test_events_bus_exits)
target_compile_definitions(test_events_bus_exits PRIVATE BUS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/events_bus_exits\"")
target_link_libraries(test_events_bus_exits PRIVATE
    utest sj_app sj_engine_events sj_engine_trace sj_engine_proc sj_host)
function(sjport_add_bus_exit case expected)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    set(has "${id} ok")
    if(expected EQUAL 1)
        list(APPEND has "Internal error: events_subscribe.")
        set(lacks "returned")
    else()
        set(lacks "Internal error")
    endif()
    add_test(NAME events.bus_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_events_bus_exits>"
            "-DARGS=--filter=bus_exit.${case}" -DEXPECTED=${expected}
            "-DSTDERR_HAS=${has}" "-DSTDERR_LACKS=${lacks}" -P "${expect_exit}")
    set_tests_properties(events.bus_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_bus_exit(SUB_6_first_slot 0)
sjport_add_bus_exit(SUB_7_eighth_fits 0)
sjport_add_bus_exit(SUB_8_ninth_new_pair 1)
sjport_add_bus_exit(SUB_9_ninth_held_fn 1)
sjport_add_bus_exit(SUB_10_ninth_held_ctx 1)
sjport_add_bus_exit(SUB_11_full_duplicate_of_first 0)
sjport_add_bus_exit(SUB_12_full_duplicate_of_last 0)
sjport_add_bus_exit(SUB_13_duplicates_take_no_slot 1)
sjport_add_bus_exit(SUB_14_fn_null_takes_no_slot 0)
sjport_add_bus_exit(EMT_1_empty_table 0)
sjport_add_bus_exit(ADP_1_each_kinds_name 0)
sjport_add_bus_exit(ADP_2_kind_outside_the_five 0)
sjport_add_bus_exit(ADP_3_null_and_empty_text 0)
sjport_add_bus_exit(ADP_4_text_passed_unchanged 0)
sjport_add_bus_exit(ADP_5_text_valid_only_during_call 0)
sjport_add_bus_exit(ADP_6_outside_a_run 0)
sjport_add_bus_exit(ADP_7_app_start_twice 0)
sjport_add_bus_exit(ADP_8_capacity_with_the_adapter 1)
sjport_add_bus_exit(ADP_9_resets_and_switches 0)

# [DR-1.0.1 #53] engine/mem's blocks, the live record and the injected failure (TA-1.0.1.2 §4.1,
# §8; coding plan CP_53 S4). No host start, no window, no box, no scratch.
sjport_add_test(NAME mem.blocks SOURCES mem/test_blocks.c LINKS sj_engine_mem)

# [DR-1.0.1 #54] engine/content's manifest, check, registry and LIB entries (TA-1.0.1.2 §4.2, §8;
# coding plan CP_54 S4-S6, D-10, D-11). Cases that need the game read SJPORT_GAME_DIR, SJ_decomp's
# sandbox, at ctest time and skip without it. content.check builds fake installations of 669+
# files per case in its scratch folder, hence 60 s. content.lib's fixture content.lib_extract runs
# SJ_decomp's tools/fmt/lib.py on SJPORT_GAME_DIR through lib_py.cmake, since the variable is set
# at ctest time, not at configure time; SJ_decomp sits beside SJ_port, as port_scenario.py and
# check_no_game_files.py expect. Python is found here first; without it the fixture fails only
# when SJPORT_GAME_DIR is set.
sjport_add_test(NAME content.manifest SOURCES content/test_manifest.c LINKS sj_engine_content)
sjport_add_scratch_test(content.check content_check
    SOURCES content/test_check.c LINKS sj_engine_content sj_host)
set_tests_properties(content.check PROPERTIES TIMEOUT 60)
find_package(Python3 COMPONENTS Interpreter)
set(content_lib_py_out "${test_scratch}/content_lib/lib_py")
add_test(NAME content.lib_extract
    COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}" "-DSJ_DECOMP=${sj_decomp}"
        "-DOUT=${content_lib_py_out}" "-DREFERENCE=${sj_reference}" -P "${CMAKE_CURRENT_SOURCE_DIR}/content/lib_py.cmake")
set_tests_properties(content.lib_extract PROPERTIES
    TIMEOUT 60
    FIXTURES_REQUIRED test_scratch
    FIXTURES_SETUP content_lib)
sjport_add_scratch_test(content.lib content_lib
    SOURCES content/test_lib.c LINKS sj_engine_content sj_host)
target_compile_definitions(test_content_lib PRIVATE
    "CONTENT_LIB_PY_OUT=\"${content_lib_py_out}\"")
set_tests_properties(content.lib PROPERTIES FIXTURES_REQUIRED "test_scratch;content_lib")

# [DR-1.0.1 #70] The pictures' oracle (TA-1.0.1.3 §4.12; coding plan CP_70 S4, D-8): dumps every
# file of the six picture formats from SJPORT_GAME_DIR, set at ctest time, through
# tests/fmt_pictures.cmake. Its readers, the picture tests of T-1.4, T-1.5, T-3.1, T-3.3, T-3.4 and
# T-4.1, add the fixture fmt_pictures to their FIXTURES_REQUIRED and pass ${fmt_pictures_out} as their
# own compile definition FMT_PICTURES_OUT. Without the variable it writes nothing and those skip.
add_test(NAME tools.fmt_pictures_dump
    COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}" "-DREPO=${PROJECT_SOURCE_DIR}"
        "-DOUT=${fmt_pictures_out}" "-DREFERENCE=${sj_reference}" -P "${CMAKE_CURRENT_SOURCE_DIR}/fmt_pictures.cmake")
set_tests_properties(tools.fmt_pictures_dump PROPERTIES
    TIMEOUT 120
    FIXTURES_REQUIRED test_scratch
    FIXTURES_SETUP fmt_pictures)
# [DR-1.0.1 #94] The records' oracle (TA-1.0.1.4 §4.9; coding plan CP_94 S4, D-9): dumps the record
# files from SJPORT_GAME_DIR, set at ctest time, as one row per leaf field through
# tests/fmt_records.cmake. Its readers, T-1.2's world.records and T-1.3's shared.records, add the
# fixture fmt_records to their FIXTURES_REQUIRED and pass ${fmt_records_out} as their own compile
# definition FMT_RECORDS_OUT. Without the variable it writes nothing and those skip.
add_test(NAME tools.fmt_records_dump
    COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}" "-DREPO=${PROJECT_SOURCE_DIR}"
        "-DOUT=${fmt_records_out}" "-DREFERENCE=${sj_reference}" -P "${CMAKE_CURRENT_SOURCE_DIR}/fmt_records.cmake")
set_tests_properties(tools.fmt_records_dump PROPERTIES
    TIMEOUT 120
    FIXTURES_REQUIRED test_scratch
    FIXTURES_SETUP fmt_records)
# [DR-1.0.1 #370] The sound files' oracle (TA-1.0.1.12 §4.10, §8; coding plan CP_370 S3, D-3, D-11):
# dumps the songs, the timbre library and the samples from SJPORT_GAME_DIR, set at ctest time,
# through tests/fmt_sound.cmake. Its readers add the fixture fmt_sound to their FIXTURES_REQUIRED and
# pass ${fmt_sound_out} as their own compile definition FMT_SOUND_OUT. Without the variable it writes
# nothing and those skip. audio.xmi, audio.gtl and audio.voc test the three readers: the built-file
# suites always run, the _dump suites read the dump and the installation. The readers' header is
# audio's private one, so each test gets src/audio as its own include directory (CP_370 D-4).
add_test(NAME tools.fmt_sound_dump
    COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}" "-DREPO=${PROJECT_SOURCE_DIR}"
        "-DOUT=${fmt_sound_out}" "-DREFERENCE=${sj_reference}" -P "${CMAKE_CURRENT_SOURCE_DIR}/fmt_sound.cmake")
set_tests_properties(tools.fmt_sound_dump PROPERTIES
    TIMEOUT 120
    FIXTURES_REQUIRED test_scratch
    FIXTURES_SETUP fmt_sound)
foreach(reader xmi gtl voc)
    sjport_add_test(NAME audio.${reader} SOURCES audio/test_${reader}.c LINKS sj_audio)
    target_include_directories(test_audio_${reader} PRIVATE "${PROJECT_SOURCE_DIR}/src/audio")
    target_compile_definitions(test_audio_${reader} PRIVATE "FMT_SOUND_OUT=\"${fmt_sound_out}\"")
    set_tests_properties(audio.${reader} PROPERTIES
        TIMEOUT 60
        FIXTURES_REQUIRED "test_scratch;fmt_sound")
endforeach()
# [DR-1.0.1 #371] audio.seq tests the sequencer as the readers are tested: suite seq on built songs,
# suite seq_dump against the dump and the installation (TA-1.0.1.12 §4.5, §8; coding plan CP_371 S5).
sjport_add_test(NAME audio.seq SOURCES audio/test_seq.c LINKS sj_audio)
target_include_directories(test_audio_seq PRIVATE "${PROJECT_SOURCE_DIR}/src/audio")
target_compile_definitions(test_audio_seq PRIVATE "FMT_SOUND_OUT=\"${fmt_sound_out}\"")
set_tests_properties(audio.seq PROPERTIES
    TIMEOUT 60
    FIXTURES_REQUIRED "test_scratch;fmt_sound")
# [DR-1.0.1 #372] audio.opl tests the OPL synth through its register sink as audio.seq is
# registered: suite opl on a built library, suite opl_dump against the dump and the installation
# (TA-1.0.1.12 §4.6, §8; coding plan CP_372 S5).
sjport_add_test(NAME audio.opl SOURCES audio/test_opl.c LINKS sj_audio)
target_include_directories(test_audio_opl PRIVATE "${PROJECT_SOURCE_DIR}/src/audio")
target_compile_definitions(test_audio_opl PRIVATE "FMT_SOUND_OUT=\"${fmt_sound_out}\"")
set_tests_properties(audio.opl PROPERTIES
    TIMEOUT 60
    FIXTURES_REQUIRED "test_scratch;fmt_sound")
# [DR-1.0.1 #373] audio.mixer tests the effect channel, the mix and the 120-Hz service as audio.opl
# is registered: suite mixer on a test synth, built songs and built samples, suite mixer_dump
# against the dump and the installation (TA-1.0.1.12 §4.7, §8; coding plan CP_373 S5).
sjport_add_test(NAME audio.mixer SOURCES audio/test_mixer.c LINKS sj_audio)
target_include_directories(test_audio_mixer PRIVATE "${PROJECT_SOURCE_DIR}/src/audio")
target_compile_definitions(test_audio_mixer PRIVATE "FMT_SOUND_OUT=\"${fmt_sound_out}\"")
set_tests_properties(audio.mixer PROPERTIES
    TIMEOUT 60
    FIXTURES_REQUIRED "test_scratch;fmt_sound")
# [DR-1.0.1 #374] audio.mel tests Mel's six calls, their states and life, audio_stop, audio_reset,
# audio_sync and the call hook (TA-1.0.1.12 §4.2, §8; coding plan CP_374 S7, D-14). One executable,
# registered by hand as test_host_audio is, run as one CTest per suite: virtual time is one-way per
# process, so the real-time suites run apart. audio.mel_install reads the dump and the installation
# (skipped without SJPORT_GAME_DIR); audio.mel_device opens SDL's dummy audio device; audio.mel_log
# (debug builds: SJ_LOG) checks the skip lines through expect_exit.cmake. The test's main refuses to
# run without a dummy video driver, since a fatal's box waits for OK. A run of no case fails each.
# [DR-1.0.1 #377] The cases open trace sessions for music.tsv's rows: engine/trace joins the links
# (TA-1.0.1.12 §4.8; coding plan CP_377 S6).
set(audio_mel_links utest sj_audio sj_host sj_engine_content sj_engine_proc sj_engine_trace)
add_executable(test_audio_mel audio/test_mel.c)
sjport_target_defaults(test_audio_mel)
target_include_directories(test_audio_mel PRIVATE "${PROJECT_SOURCE_DIR}/src/audio")
target_compile_definitions(test_audio_mel PRIVATE "FMT_SOUND_OUT=\"${fmt_sound_out}\""
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/audio_mel\"")
target_link_libraries(test_audio_mel PRIVATE ${audio_mel_links})
# [DR-1.0.1 #381] audio.mel_writers: audio_test.h's writers (coding plan CP_381 §4).
foreach(suite mel mel_silent mel_install mel_device mel_writers)
    add_test(NAME audio.${suite} COMMAND test_audio_mel "--filter=${suite}.*")
    set_tests_properties(audio.${suite} PROPERTIES
        TIMEOUT 60
        FAIL_REGULAR_EXPRESSION "Running 0 test cases"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endforeach()
set_tests_properties(audio.mel_install PROPERTIES FIXTURES_REQUIRED "test_scratch;fmt_sound")
set_tests_properties(audio.mel_device PROPERTIES ENVIRONMENT
    "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_AUDIO_DEVICE_SAMPLE_FRAMES=2500")
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_test(NAME audio.mel_log
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_audio_mel>"
            "-DARGS=--filter=mel_log.*" -DEXPECTED=0
            "-DSTDERR_HAS=mel_music_play: ST10_GR1.XMI missing, skipped;mel_sound_play: 9.VOC missing, skipped;mel_sound_play: 13.VOC has 24001 bytes, above 24000, skipped"
            -P "${expect_exit}")
    set_tests_properties(audio.mel_log PROPERTIES
        TIMEOUT 60
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endif()
# The exits build: each case ends in proc_fatal with sound_shutdown registered, so the fatal's pass
# brings Mel down; one CTest audio.mel_exit_<case> each checks exit 1, the case's marker and the
# box's text, never "returned".
add_executable(test_audio_mel_exits audio/test_mel.c)
sjport_target_defaults(test_audio_mel_exits)
target_include_directories(test_audio_mel_exits PRIVATE "${PROJECT_SOURCE_DIR}/src/audio")
target_compile_definitions(test_audio_mel_exits PRIVATE AUDIO_MEL_EXITS
    "FMT_SOUND_OUT=\"${fmt_sound_out}\""
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/audio_mel_exits\"")
target_link_libraries(test_audio_mel_exits PRIVATE ${audio_mel_links})
function(sjport_add_mel_exit case id name)
    add_test(NAME audio.mel_exit_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_audio_mel_exits>"
            "-DARGS=--filter=mel_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Cannot read the game file ${name}.${ARGN}"
            "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(audio.mel_exit_${case} PROPERTIES
        TIMEOUT 60
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_mel_exit(X_1_song_refused X-1 ST1_GR1.XMI ";hook: play 0")
sjport_add_mel_exit(X_2_song_19_refused X-2 ST20_GR1.XMI)
sjport_add_mel_exit(X_3_song_unreadable X-3 ST1_GR1.XMI)
sjport_add_mel_exit(X_4_no_library X-4 STDPATCH.AD)
sjport_add_mel_exit(X_5_library_refused X-5 STDPATCH.AD)
sjport_add_mel_exit(X_6_timbre_missing X-6 STDPATCH.AD)
sjport_add_mel_exit(X_7_library_at_each_start X-7 STDPATCH.AD)
sjport_add_mel_exit(X_8_sample_refused X-8 12.VOC)
sjport_add_mel_exit(X_9_sample_unreadable X-9 7.VOC)
# [DR-1.0.1 #95] game/world's record types and codecs (TA-1.0.1.4 §4.2, §8; coding plan CP_95 D-8):
# the table and model suites always run; records_dump reads the records' oracle above and the game
# files of SJPORT_GAME_DIR, set at ctest time, and skips without it. No scratch folder, no SDL.
# [DR-1.0.1 #126] TA-1.0.1.5 AD-1 (coding plan CP_126 D-5): world.h includes engine/input's and
# engine/draw's headers, and game/world's DEPS are PRIVATE, so the test links both; nothing here
# calls into them, so it still runs without SDL.
sjport_add_test(NAME world.records SOURCES world/test_records.c
    LINKS sj_game_world sj_engine_util sj_engine_input sj_engine_draw)
target_compile_definitions(test_world_records PRIVATE "FMT_RECORDS_OUT=\"${fmt_records_out}\"")
set_tests_properties(world.records PROPERTIES
    TIMEOUT 60
    FIXTURES_REQUIRED "test_scratch;fmt_records")
# [DR-1.0.1 #128] persist's original codec files (TA-1.0.1.5 §4.3, §8, AD-10; coding plan CP_128
# D-8): the codec suite on scratch save folders and current games always runs; its oracle cases
# read SJ_decomp's runs traces/p411 and traces/p704 (SJ_DECOMP_DIR, the sj_decomp path above) and
# SJPORT_GAME_DIR's saves, set at ctest time, and skip without them. The error exits show a box,
# so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The cases
# that end the process are a second build of the same source with PERSIST_CODEC_EXITS and its own
# scratch folder, each case one CTest persist.codec_<case> through expect_exit.cmake.
set(persist_codec_links sj_persist sj_game_world sj_engine_files sj_engine_content sj_engine_mem
    sj_engine_proc sj_engine_util sj_engine_trace sj_host sj_engine_input sj_engine_draw)
sjport_add_scratch_test(persist.codec persist_codec SOURCES persist/test_codec.c
    LINKS ${persist_codec_links})
target_compile_definitions(test_persist_codec PRIVATE "SJ_DECOMP_DIR=\"${sj_decomp}\"")
set_tests_properties(persist.codec PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_persist_codec_exits persist/test_codec.c)
sjport_target_defaults(test_persist_codec_exits)
target_compile_definitions(test_persist_codec_exits PRIVATE PERSIST_CODEC_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/persist_codec_exits\""
    "SJ_DECOMP_DIR=\"${sj_decomp}\"")
target_link_libraries(test_persist_codec_exits PRIVATE utest ${persist_codec_links})
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_persist_codec_exit case expected)
    add_test(NAME persist.codec_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_persist_codec_exits>"
            "-DARGS=--filter=codec_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(persist.codec_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_persist_codec_exit(X_1_build_crw_missing 1 "-DSTDERR_HAS=Error code 128.")
sjport_add_persist_codec_exit(X_2_build_crg_missing 1 "-DSTDERR_HAS=Error code 170.")
sjport_add_persist_codec_exit(X_3_build_pim_missing 1 "-DSTDERR_HAS=Error code 184.")
sjport_add_persist_codec_exit(X_4_build_crew_pim_missing 1 "-DSTDERR_HAS=Error code 199.")
sjport_add_persist_codec_exit(X_5_build_port70_missing 1 "-DSTDERR_HAS=Error code 218.")
sjport_add_persist_codec_exit(X_6_split_crw 1 "-DSTDERR_HAS=Error code 391.")
sjport_add_persist_codec_exit(X_7_split_opcrew 1 "-DSTDERR_HAS=Error code 412.")
sjport_add_persist_codec_exit(X_8_split_crg 1 "-DSTDERR_HAS=Error code 426.")
sjport_add_persist_codec_exit(X_9_split_pim 1 "-DSTDERR_HAS=Error code 446.")
sjport_add_persist_codec_exit(X_10_split_crew_pim 1 "-DSTDERR_HAS=Error code 461.")
sjport_add_persist_codec_exit(X_11_split_port70 1 "-DSTDERR_HAS=Error code 484.")
sjport_add_persist_codec_exit(X_12_split_caplog 1 "-DSTDERR_HAS=Error code 497.")
# [DR-1.0.1 #129] persist's all-or-nothing writer (TA-1.0.1.5 §4.4, §4.6, §8; coding plan CP_129
# D-10): persist.commit on scratch save folders, against the test's own model of the commit. A
# save in the current game or the installation is a FATAL_PORT box, so SDL's dummy driver keeps it
# on stderr and the test's main refuses to run without it; those cases are a second build of the
# same source with PERSIST_COMMIT_EXITS and its own scratch folder, each case one CTest
# persist.commit_<case> through expect_exit.cmake.
sjport_add_scratch_test(persist.commit persist_commit SOURCES persist/test_commit.c
    LINKS ${persist_codec_links})
set_tests_properties(persist.commit PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_persist_commit_exits persist/test_commit.c)
sjport_target_defaults(test_persist_commit_exits)
target_compile_definitions(test_persist_commit_exits PRIVATE PERSIST_COMMIT_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/persist_commit_exits\"")
target_link_libraries(test_persist_commit_exits PRIVATE utest ${persist_codec_links})
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_persist_commit_exit case expected)
    add_test(NAME persist.commit_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_persist_commit_exits>"
            "-DARGS=--filter=commit_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(persist.commit_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_persist_commit_exit(X_1_current 1
    "-DSTDERR_HAS=Internal error: persist_write_all DEFAULT.CRW.")
sjport_add_persist_commit_exit(X_2_installation 1
    "-DSTDERR_HAS=Internal error: persist_write_all ITEMS.ITM.")
# [DR-1.0.1 #183] persist's save file (TA-1.0.1.7 §4.3, §8, AD-5; coding plan CP_183 §4): CRC-32,
# build and sections against the test's own model of the file, in memory; its sandbox case reads
# SJPORT_GAME_DIR's saves, set at ctest time, and skips without it. No scratch folder and no box.
sjport_add_test(NAME persist.file SOURCES persist/test_file.c LINKS ${persist_codec_links})
set_tests_properties(persist.file PROPERTIES TIMEOUT 60)
# [DR-1.0.1 #96] game/shared's record readers and shared state (TA-1.0.1.4 §4.3, §8; coding plan
# CP_96 D-11, D-13): the records suite on scratch installations and current games always runs;
# records_dump reads the records' oracle above and SJPORT_GAME_DIR's files, set at ctest time, and
# skips without it; records_trace exists only under SJPORT_TRACE. Their fatal paths show a box, so
# SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The cases
# that end the process are a second build of the same source with SHARED_RECORDS_EXITS and its own
# scratch folder, each case one CTest shared.records_<case> through expect_exit.cmake.
# [DR-1.0.1 #126] engine/input and engine/draw for world.h (TA-1.0.1.5 AD-1; CP_126 D-5).
set(shared_records_links sj_game_shared sj_game_world sj_engine_files sj_engine_content
    sj_engine_mem sj_engine_proc sj_engine_util sj_engine_trace sj_host sj_engine_input
    sj_engine_draw)
sjport_add_scratch_test(shared.records shared_records SOURCES shared/test_records.c
    LINKS ${shared_records_links})
target_compile_definitions(test_shared_records PRIVATE "FMT_RECORDS_OUT=\"${fmt_records_out}\"")
set_tests_properties(shared.records PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED "test_scratch;fmt_records")
add_executable(test_shared_records_exits shared/test_records.c)
sjport_target_defaults(test_shared_records_exits)
target_compile_definitions(test_shared_records_exits PRIVATE SHARED_RECORDS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/shared_records_exits\""
    "FMT_RECORDS_OUT=\"${fmt_records_out}\"")
target_link_libraries(test_shared_records_exits PRIVATE utest ${shared_records_links})
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_records_exit case expected)
    add_test(NAME shared.records_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_shared_records_exits>"
            "-DARGS=--filter=records_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(shared.records_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_records_exit(X_1_pop_without_push 1 "-DSTDERR_HAS=Error code 94.")
sjport_add_records_exit(X_2_push_no_memory 1 "-DSTDERR_HAS=Internal error: save_buffer_push.")
# [DR-1.0.1 #215] X_3, X_4 and X_6 (353, 704 and -1 records) load now (TA-1.0.1.4 AD-9 (c)):
# records.LOAD_6-LOAD_8. [DR-1.0.1 #248] X_5 (705 records) loads too (AD-9 (c) as amended,
# GD:PD-76): records.LOAD_9.
sjport_add_records_exit(X_7_load_no_memory 1 "-DSTDERR_HAS=Error code 237.")
sjport_add_records_exit(X_8_crew_items_read_missing 1 "-DSTDERR_HAS=Error code 645.")
sjport_add_records_exit(X_9_crew_items_write_missing 1 "-DSTDERR_HAS=Error code 669.")
sjport_add_records_exit(X_10_rol_read_missing 1 "-DSTDERR_HAS=Error code 718.")
sjport_add_records_exit(X_11_rol_write_unresolved 1 "-DSTDERR_HAS=Error code 736.")
sjport_add_records_exit(X_12_prt_151_bytes 1 "-DSTDERR_HAS=Internal error: port_file_load.")
sjport_add_records_exit(X_13_offsets_missing 1
    "-DSTDERR_HAS=Cannot read the game file OFFSET.DAT." "-DSTDERR_LACKS=Error code")
sjport_add_records_exit(X_14_yoffsets_missing 1
    "-DSTDERR_HAS=Cannot read the game file YOFFSET.DAT." "-DSTDERR_LACKS=Error code")
sjport_add_records_exit(X_15_items_missing 1
    "-DSTDERR_HAS=Cannot read the game file ITEMS.ITM." "-DSTDERR_LACKS=Error code")
# [DR-1.0.1 #98] game/shared's character rules, names and rolls (TA-1.0.1.4 §4.4, §8, AD-9 (a),
# (h); coding plan CP_98 D-7, D-8): the rules suite always runs; rules_sandbox reads
# SJPORT_GAME_DIR's DEFAULT.PTY, .PIM and .CRW, set at ctest time, and skips without it;
# rules_trace exists only under SJPORT_TRACE and writes under the scratch folder; 60 s for the
# rows' seed searches. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and
# the test's main refuses to run without it. The cases that end the process are a second build of
# the same source with SHARED_RULES_EXITS and its own scratch folder, each case one CTest
# shared.rules_<case> through expect_exit.cmake.
sjport_add_scratch_test(shared.rules shared_rules SOURCES shared/test_rules.c
    LINKS ${shared_records_links})
set_tests_properties(shared.rules PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_shared_rules_exits shared/test_rules.c)
sjport_target_defaults(test_shared_rules_exits)
target_compile_definitions(test_shared_rules_exits PRIVATE SHARED_RULES_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/shared_rules_exits\"")
target_link_libraries(test_shared_rules_exits PRIVATE utest ${shared_records_links})
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_rules_exit case expected)
    add_test(NAME shared.rules_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_shared_rules_exits>"
            "-DARGS=--filter=rules_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(shared.rules_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
foreach(case X_1_lfe_class_0 X_2_lfe_class_2 X_3_lfe_class_11h X_4_lfe_class_41h
        X_5_lfe_class_80h X_6_lfe_class_minus_1 X_7_char_roll_class_0)
    sjport_add_rules_exit(${case} 1 "-DSTDERR_HAS=Internal error: level_for_experience.")
endforeach()
foreach(case X_8_thac0_fighter_21 X_9_thac0_cleric_21 X_10_thac0_thief_25 X_11_thac0_thief_96
        X_12_thac0_mage_70 X_13_thac0_class_FFh_255)
    sjport_add_rules_exit(${case} 1 "-DSTDERR_HAS=Internal error: char_update_thac0.")
endforeach()

# [DR-1.0.1 #56] host's file access and engine/files' resolution (TA-1.0.1.2 §4.3, §4.4.1, §8;
# coding plan CP_56 S7, D-7). host.files works in its scratch folder and reads one variable CTest
# sets, which holds a space and an '=' (the helper sets only the fixture); its program_folder case
# compares host_program_folder with the test program's path, a plain string for the presets'
# single-config Ninja trees, and stats that file alone beside it (TA-1.0.1.2 AD-11). files.resolve
# touches no disk; it links engine/content for the manifest sweep's header.
sjport_add_scratch_test(host.files host_files SOURCES host/test_files.c LINKS sj_host)
set_tests_properties(host.files PROPERTIES ENVIRONMENT "SJPORT_TEST_HOST_GETENV=a b=c")
target_compile_definitions(test_host_files PRIVATE
    "SJPORT_TEST_PROGRAM=\"${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/test_host_files${CMAKE_EXECUTABLE_SUFFIX}\"")
sjport_add_test(NAME files.resolve SOURCES files/test_resolve.c
    LINKS sj_engine_files sj_engine_content)

# [DR-1.0.1 #60] host/win32's registry read in the 32-bit view, on a key every Windows has; no case
# reads the game's key (TA-1.0.1.2 §4.3, §8, AD-11; coding plan CP_60 D-10).
if(WIN32)
    sjport_add_test(NAME win32.registry SOURCES win32/test_registry.c LINKS sj_host_win32)
endif()

# [DR-1.0.1 #57] engine/files' stores, file layer, DOS calls and hand-off store (TA-1.0.1.2
# §4.4.2-§4.4.5, §8; coding plan CP_57 S8). files.layer builds fake installations, save folders and
# current games under its scratch folder and never reads the sandbox, the registry or the GOG
# folder (TA-1.0.1.2 AD-11). Its fatal paths show a box, so SDL's dummy driver keeps it on stderr
# and the test's main refuses to run without it. The cases that end the process (the FATAL_FILE and
# FATAL_PORT exits and error_exit(0x91D)) are a second build of the same source with
# FILES_LAYER_EXITS and its own scratch folder, each case one CTest files.layer_<case> through
# expect_exit.cmake, as proc.switch's exits.
set(files_layer_links sj_engine_files sj_engine_content sj_engine_mem sj_engine_proc sj_host)
sjport_add_scratch_test(files.layer files_layer SOURCES files/test_layer.c
    LINKS ${files_layer_links})
set_tests_properties(files.layer PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_files_layer_exits files/test_layer.c)
sjport_target_defaults(test_files_layer_exits)
target_compile_definitions(test_files_layer_exits PRIVATE FILES_LAYER_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/files_layer_exits\"")
target_link_libraries(test_files_layer_exits PRIVATE utest ${files_layer_links})
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_files_exit case expected)
    add_test(NAME files.layer_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_files_layer_exits>"
            "-DARGS=--filter=layer_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(files.layer_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_files_exit(fatal_removed 1 "-DSTDERR_HAS=Cannot read the game file ITEMS.ITM.")
sjport_add_files_exit(fatal_optional_held 1 "-DSTDERR_HAS=Cannot read the game file 1.VOC.")
sjport_add_files_exit(fatal_stock_missing 1 "-DSTDERR_HAS=Cannot read the game file STR6.INV.")
sjport_add_files_exit(fatal_stock_read 1 "-DSTDERR_HAS=Cannot read the game file STR6.INV.")
sjport_add_files_exit(port_open_w 1 "-DSTDERR_HAS=Internal error: file_open ITEMS.ITM.")
sjport_add_files_exit(port_write 1 "-DSTDERR_HAS=Internal error: file_write ITEMS.ITM.")
sjport_add_files_exit(port_unlink 1 "-DSTDERR_HAS=Internal error: files_unlink ITEMS.ITM.")
sjport_add_files_exit(port_rename_from 1 "-DSTDERR_HAS=Internal error: files_rename ITEMS.ITM.")
sjport_add_files_exit(port_rename_to 1 "-DSTDERR_HAS=Internal error: files_rename OFFSET.DAT.")
sjport_add_files_exit(port_whence 1 "-DSTDERR_HAS=Internal error: file_seek S1.GSF.")
sjport_add_files_exit(port_access 1 "-DSTDERR_HAS=Internal error: files_access S1.GSF.")
sjport_add_files_exit(load_no_memory 1 "-DSTDERR_HAS=Error code 2333.")

# [DR-1.0.1 #186] engine/files' directory calls of row F2 (TA-1.0.1.7 §4.2, §8; coding plan CP_186
# S6). files.find builds save folders, current games and installations under its scratch folder and
# never reads the sandbox, the registry or the GOG folder (TA-1.0.1.2 AD-11). An unexpected fatal
# shows a box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without
# it.
sjport_add_scratch_test(files.find files_find SOURCES files/test_find.c
    LINKS sj_engine_files sj_engine_content sj_engine_mem sj_engine_proc sj_host)
set_tests_properties(files.find PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

# [DR-1.0.1 #59] [DR-1.0.1 #62] app's first start (TA-1.0.1.2 §4.5.2, §8; coding plan CP_59 S5,
# D-11, D-12). app.first_start builds fake installations under its scratch folder and never reads
# the sandbox, the registry or the GOG folder; its data folders are <case>/data, never SJ_port_data
# (TA-1.0.1.2 AD-11). It shows no box, and runs headless all the same. app.first_start_sandbox
# compares the first start over SJPORT_GAME_DIR, SJ_decomp's sandbox, with the driver's sandbox,
# which its fixture app.first_start_driver prepares through first_start_driver.cmake
# (tools/port_scenario.py intro --no-run), since the variable is set at ctest time; it reuses the
# content block's Python, sj_decomp and test_scratch. Without SJPORT_GAME_DIR the fixture does
# nothing and the comparison skips. #62 (coding plan CP_62 S6, D-7, D-8): app.first_start runs in
# real time, and the retries its held cases run out sleep about 10 s in all, hence 120 s; the
# retry's waits are read in virtual time by app.first_start_waits, the same source built again
# with FIRST_START_WAITS and its own scratch folder, whose suite first_start_waits CTest runs alone
# in its own process (virtual time is one-way per process); a run of no case fails it.
sjport_add_scratch_test(app.first_start app_first_start SOURCES app/test_first_start.c
    LINKS sj_app sj_engine_files sj_engine_content sj_host)
set_tests_properties(app.first_start PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_app_first_start_waits app/test_first_start.c)
sjport_target_defaults(test_app_first_start_waits)
target_compile_definitions(test_app_first_start_waits PRIVATE FIRST_START_WAITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/app_first_start_waits\"")
target_link_libraries(test_app_first_start_waits PRIVATE
    utest sj_app sj_engine_files sj_engine_content sj_host)
add_test(NAME app.first_start_waits
    COMMAND test_app_first_start_waits "--filter=first_start_waits.*")
set_tests_properties(app.first_start_waits PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED test_scratch
    FAIL_REGULAR_EXPRESSION "Running 0 test cases")
set(first_start_driver_out "${test_scratch}/app_first_start_driver")
add_test(NAME app.first_start_driver
    COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}" "-DREPO=${PROJECT_SOURCE_DIR}"
        "-DSJ_DECOMP=${sj_decomp}" "-DOUT=${first_start_driver_out}"
        "-DREFERENCE=${sj_reference}" -P "${CMAKE_CURRENT_SOURCE_DIR}/app/first_start_driver.cmake")
set_tests_properties(app.first_start_driver PROPERTIES
    TIMEOUT 120
    FIXTURES_REQUIRED test_scratch
    FIXTURES_SETUP first_start_driver)
sjport_add_scratch_test(app.first_start_sandbox app_first_start_sandbox
    SOURCES app/test_first_start_sandbox.c LINKS sj_app sj_engine_content sj_host)
target_compile_definitions(test_app_first_start_sandbox PRIVATE
    "FIRST_START_DRIVER_OUT=\"${first_start_driver_out}/port/sandbox\"")
set_tests_properties(app.first_start_sandbox PROPERTIES
    TIMEOUT 60
    FIXTURES_REQUIRED "test_scratch;first_start_driver")

# [DR-1.0.1 #60] app's start-up (TA-1.0.1.2 §4.5.1, §8, AD-10, AD-11, AD-17; coding plan CP_60 §4,
# D-10, R-8): one executable, registered by hand as app.first_start_waits is, run as three CTests
# by suite. app.startup runs FL-1 with fake functions on fake installations under its scratch
# folder (never the sandbox, the registry or the GOG folder; its data folders are <case>/data);
# its failing cases wait out AD-18's retry in real time, hence 120 s. app.startup_env_places and
# app.startup_env_default read app_startup_env's places with SJPORT_PLACES set to a scratch folder
# with a trailing '/', and unset. host/win32 is linked on Windows for win32_gog_path's address,
# which no case calls. A run of no case fails each.
add_executable(test_app_startup app/test_startup.c)
sjport_target_defaults(test_app_startup)
target_compile_definitions(test_app_startup PRIVATE
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/app_startup\"")
set(app_startup_links sj_app sj_engine_files sj_engine_content sj_host)
if(WIN32)
    list(APPEND app_startup_links sj_host_win32)
endif()
target_link_libraries(test_app_startup PRIVATE utest ${app_startup_links})
add_test(NAME app.startup COMMAND test_app_startup "--filter=startup.*")
add_test(NAME app.startup_env_places COMMAND test_app_startup "--filter=startup_env_places.*")
add_test(NAME app.startup_env_default COMMAND test_app_startup "--filter=startup_env_default.*")
set_tests_properties(app.startup app.startup_env_places app.startup_env_default PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "${headless_env}"
    FIXTURES_REQUIRED test_scratch
    FAIL_REGULAR_EXPRESSION "Running 0 test cases")
set_tests_properties(app.startup PROPERTIES TIMEOUT 120)
set_tests_properties(app.startup_env_places PROPERTIES
    ENVIRONMENT "${headless_env};SJPORT_PLACES=${test_scratch}/app_startup_env/places/")
set_tests_properties(app.startup_env_default PROPERTIES
    ENVIRONMENT_MODIFICATION "SJPORT_PLACES=unset:")

# [DR-1.0.1 #37] [DR-1.0.1 #42] [DR-1.0.1 #53] [DR-1.0.1 #57] engine/proc and app's dispatcher
# (TA-1.0.1.1 §4.2, §8; coding plan CP_37 S4). SDL's dummy driver keeps every fatal's box on
# stderr, so no real box can block a run; the test's main refuses to run without it. #42 (coding
# plan CP_42 D-8) adds lib_init's module and the modules whose program image the switch restores,
# for their headers, and 60 s: a kept g_paused shows only as a hang (CP_39 R-3). #53 (coding plan
# CP_53 S4) adds engine/mem, whose blocks the switch frees, for mem.h and mem_test.h; the exits
# build shares the list. #57 (coding plan CP_57 S8) adds engine/files for files_reset's header.
# [DR-1.0.1 #77] engine/text and engine/content, and a scratch folder in both builds, since the
# file compiles the same cases in both: start_case writes the synthetic fonts there and makes it
# the installation, so every lib_init finds them (TA-1.0.1.3 AD-13; coding plan CP_77 D-11, S7).
# [DR-1.0.1 #79] engine/anim, whose g_mda_dirty_rect and anim_reset the image covers (CP_79 S6).
# [DR-1.0.1 #82] engine/gui, whose bounds and gui_reset the image covers (CP_82 S6).
# [DR-1.0.1 #96] game/world, since shared.h includes world.h, which a target sees only when it
# links the module (TA-1.0.1 AD-7; coding plan CP_96 D-12).
set(proc_switch_links sj_app sj_engine_proc sj_host sj_game_title sj_game_space sj_game_deck
    sj_game_shared sj_engine_input sj_engine_tick sj_engine_draw sj_engine_util sj_engine_mem
    sj_engine_files sj_audio sj_engine_text sj_engine_content sj_engine_anim sj_engine_gui
    sj_engine_trace sj_game_world)
sjport_add_scratch_test(proc.switch proc_switch SOURCES proc/test_switch.c
    LINKS ${proc_switch_links})
set_tests_properties(proc.switch PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

# [DR-1.0.1 #323] SJPORT_START in debug builds (TA-1.0.1.10 §8, AD-16; coding plan CP_323 §4, D-5,
# P-5): app.start_env runs app_start_env on fixed strings (SE-1-SE-10); it exists only in debug
# builds, and app.c brings every module, so it links proc.switch's list. The process rows go through
# expect_exit.cmake with the value in CTest's ENVIRONMENT. _malformed: the message and exit 3 before
# the host starts, under a driver with which a check after app_start would give 1, and nothing made.
# _our_type and _enemy_type tell the two map fields apart on a first start of the sandbox
# (SJPORT_GAME_DIR, read at ctest time; skipped without it): combat_init opens our map first,
# dng<our-1>.oml, so type 12 there is Error code 447 (no DNG11.OML), and type 12 as the enemy's is
# FATAL_PORT combat_init (AD-12 (a)); with no OPCREW.CRW both end at once. The replay and the
# release rows (below, in their blocks) show that a replay and a release build ignore the variable;
# the normal path's own tests run with it unset (ENVIRONMENT_MODIFICATION), so a developer's value
# cannot leak in.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    sjport_add_test(NAME app.start_env SOURCES app/test_start_env.c LINKS ${proc_switch_links})
    set_tests_properties(app.start_env PROPERTIES FAIL_REGULAR_EXPRESSION "Running 0 test cases")
    set(start_env "${test_scratch}/start_env_malformed/data")
    add_test(NAME app.start_env_malformed
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport>" -DEXPECTED=3
            "-DPLACES=${start_env}"
            "-DSTDERR_HAS=SJPORT_START 'OTC 1 1 256': expected OTC <our> <enemy> <refusal>, each 0 to 255"
            "-DSTDERR_LACKS=host_init"
            "-DABSENT=${start_env};${sjport_data_beside}"
            -P "${expect_exit}")
    set_tests_properties(app.start_env_malformed PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SJPORT_START=OTC 1 1 256;SDL_VIDEO_DRIVER=nosuchdriver;SDL_FILE_DIALOG_DRIVER=none"
        FIXTURES_REQUIRED test_scratch)
    set(start_env "${test_scratch}/start_env_our_type/data")
    add_test(NAME app.start_env_our_type
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport>" -DEXPECTED=1
            "-DPLACES=${start_env}" -DINSTALLATION_ENV=SJPORT_GAME_DIR
            "-DSTDERR_HAS=app_startup: ready;host_show_window;app_main: first request OTC 12 1 0 (SJPORT_START);Error code 447."
            "-DSTDERR_LACKS=Internal error"
            -P "${expect_exit}")
    set_tests_properties(app.start_env_our_type PROPERTIES
        ENVIRONMENT "${headless_env};SJPORT_START=OTC 12 1 0")
    set(start_env "${test_scratch}/start_env_enemy_type/data")
    add_test(NAME app.start_env_enemy_type
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport>" -DEXPECTED=1
            "-DPLACES=${start_env}" -DINSTALLATION_ENV=SJPORT_GAME_DIR
            "-DSTDERR_HAS=app_startup: ready;host_show_window;app_main: first request OTC 1 12 0 (SJPORT_START);Internal error: combat_init."
            "-DSTDERR_LACKS=Error code"
            -P "${expect_exit}")
    set_tests_properties(app.start_env_enemy_type PROPERTIES
        ENVIRONMENT "${headless_env};SJPORT_START=OTC 1 12 0")
    set_tests_properties(app.start_env_our_type app.start_env_enemy_type PROPERTIES
        TIMEOUT 30
        FIXTURES_REQUIRED test_scratch
        SKIP_REGULAR_EXPRESSION "SKIPPED:")
endif()

# [DR-1.0.1 #84] The dialogs and screens (TA-1.0.1.3 §4.10, §8; coding plan CP_84 S5): gui.dialogs
# runs in virtual time with pushed host events; it links app (proc.switch's list) for app_start's
# pause hook (HK-1) and engine/events for its subscriber. [DR-1.0.1 #144] The exits build's one
# case, briefing_show's FATAL_PORT for a 2-byte file, is the process CTest
# gui.dialogs_X_1_briefing_two_bytes.
sjport_add_scratch_test(gui.dialogs gui_dialogs SOURCES gui/test_dialogs.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(gui.dialogs PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_gui_dialogs_exits gui/test_dialogs.c)
sjport_target_defaults(test_gui_dialogs_exits)
target_compile_definitions(test_gui_dialogs_exits PRIVATE GUI_DIALOGS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/gui_dialogs_exits\"")
target_link_libraries(test_gui_dialogs_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
sjport_add_gui_exit(gui.dialogs test_gui_dialogs_exits dialogs_exit X_1_briefing_two_bytes
    "Internal error: briefing_show.")

# [DR-1.0.1 #99] game/shared's sheet text, spell names and crew picker (TA-1.0.1.4 §4.5, §8, AD-8,
# AD-9 (f), (i); coding plan CP_99 D-7, D-8): the sheet suite always runs on scratch installations
# of synthetic test data in virtual time; sheet_sandbox reads SJPORT_GAME_DIR's spell lists, set at
# ctest time, and skips without it; sheet_trace exists only under SJPORT_TRACE. It links
# proc.switch's list for the screen modules. The fatal paths show a box, so SDL's dummy driver
# keeps it on stderr and the test's main refuses to run without it. The cases that end the process
# are a second build of the same source with SHARED_SHEET_EXITS and its own scratch folder, each
# case one CTest shared.sheet_<case> through expect_exit.cmake.
sjport_add_scratch_test(shared.sheet shared_sheet SOURCES shared/test_sheet.c
    LINKS ${proc_switch_links})
set_tests_properties(shared.sheet PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_shared_sheet_exits shared/test_sheet.c)
sjport_target_defaults(test_shared_sheet_exits)
target_compile_definitions(test_shared_sheet_exits PRIVATE SHARED_SHEET_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/shared_sheet_exits\"")
target_link_libraries(test_shared_sheet_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_sheet_exit case expected)
    add_test(NAME shared.sheet_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_shared_sheet_exits>"
            "-DARGS=--filter=sheet_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(shared.sheet_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
foreach(case X_1_mage_lf_only X_2_mage_34_chars X_3_last_line_without_crlf
        X_4_cleric_last_lf_only)
    sjport_add_sheet_exit(${case} 1 "-DSTDERR_HAS=Internal error: spell_names_load.")
endforeach()
sjport_add_sheet_exit(X_5_mage_33_chars 1 "-DSTDERR_HAS=Error code 419.")
sjport_add_sheet_exit(X_6_mage_68_lines 1 "-DSTDERR_HAS=Error code 419.")
sjport_add_sheet_exit(X_7_cleric_36_lines 1 "-DSTDERR_HAS=Error code 440.")
sjport_add_sheet_exit(X_8_mage_alloc 1 "-DSTDERR_HAS=Error code 416.")
sjport_add_sheet_exit(X_9_cleric_alloc 1 "-DSTDERR_HAS=Error code 437.")
sjport_add_sheet_exit(X_10_no_muspells 1
    "-DSTDERR_HAS=Cannot read the game file MUSPELLS.DAT." "-DSTDERR_LACKS=Error code")
sjport_add_sheet_exit(X_11_no_clspells 1
    "-DSTDERR_HAS=Cannot read the game file CLSPELLS.DAT." "-DSTDERR_LACKS=Error code")
sjport_add_sheet_exit(X_12_row_1_alloc 1 "-DSTDERR_HAS=Error code 684.")
sjport_add_sheet_exit(X_13_row_10_alloc 1 "-DSTDERR_HAS=Error code 684.")
foreach(case X_14_race_6 X_15_race_255 X_16_name_without_nul)
    sjport_add_sheet_exit(${case} 1 "-DSTDERR_HAS=Internal error: char_sheet_draw.")
endforeach()

# [DR-1.0.1 #100] game/shared's inventory screen and readying rules (TA-1.0.1.4 §4.6, §8, AD-7,
# AD-9 (j); coding plan CP_100 D-6, D-7): the inventory suite always runs on scratch installations
# and current games of synthetic test data in virtual time, its message boxes seen through
# engine/events; inventory_sandbox reads SJPORT_GAME_DIR's ITMLOOK.BTN and DEFAULT.PIM, set at
# ctest time, and skips without it; inventory_trace exists only under SJPORT_TRACE. It links
# proc.switch's list for the screen modules. The fatal paths show a box, so SDL's dummy driver keeps
# it on stderr and the test's main refuses to run without it. The cases that end the process are a
# second build of the same source with SHARED_INVENTORY_EXITS and its own scratch folder, each case
# one CTest shared.inventory_<case> through expect_exit.cmake.
sjport_add_scratch_test(shared.inventory shared_inventory SOURCES shared/test_inventory.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(shared.inventory PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_shared_inventory_exits shared/test_inventory.c)
sjport_target_defaults(test_shared_inventory_exits)
target_compile_definitions(test_shared_inventory_exits PRIVATE SHARED_INVENTORY_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/shared_inventory_exits\"")
target_link_libraries(test_shared_inventory_exits PRIVATE utest ${proc_switch_links}
    sj_engine_events)
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_inventory_exit case expected)
    add_test(NAME shared.inventory_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_shared_inventory_exits>"
            "-DARGS=--filter=inventory_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(shared.inventory_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
foreach(case X_1_first_row_alloc X_2_third_row_alloc)
    sjport_add_inventory_exit(${case} 1 "-DSTDERR_HAS=Error code 258.")
endforeach()
sjport_add_inventory_exit(X_3_give_block 1 "-DSTDERR_HAS=Error code 873.")
foreach(case X_4_split_block X_5_emptied_block X_6_generic_without_nul
        X_7_identified_without_nul X_8_drop_32_chars X_9_full_member_name X_10_btn_empty
        X_11_btn_slider)
    sjport_add_inventory_exit(${case} 1 "-DSTDERR_HAS=Internal error: inventory_screen.")
endforeach()
sjport_add_inventory_exit(X_12_type_17 1 "-DSTDERR_HAS=Internal error: item_can_ready.")
sjport_add_inventory_exit(X_13_no_pim 1 "-DSTDERR_HAS=Error code 645.")

# [DR-1.0.1 #101] game/shared's spell and identification screens and the sheet dialog (TA-1.0.1.4
# §4.5, §8, AD-9 (k); GD-1.0.1 PD-65; coding plan CP_101 D-8, D-9): the spells suite always runs
# on scratch installations and current games of synthetic test data in virtual time, its message
# boxes seen through engine/events; spells_sandbox reads SJPORT_GAME_DIR's .BTN files, spell lists,
# DEFAULT.PTY and DEFAULT.PIM, set at ctest time, and skips without it; spells_trace exists only
# under SJPORT_TRACE. It links proc.switch's list for the screen modules. The fatal paths show a
# box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The
# cases that end the process are a second build of the same source with SHARED_SPELLS_EXITS and its
# own scratch folder, each case one CTest shared.spells_<case> through expect_exit.cmake.
sjport_add_scratch_test(shared.spells shared_spells SOURCES shared/test_spells.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(shared.spells PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_shared_spells_exits shared/test_spells.c)
sjport_target_defaults(test_shared_spells_exits)
target_compile_definitions(test_shared_spells_exits PRIVATE SHARED_SPELLS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/shared_spells_exits\"")
target_link_libraries(test_shared_spells_exits PRIVATE utest ${proc_switch_links}
    sj_engine_events)
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_spells_exit case expected)
    add_test(NAME shared.spells_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_shared_spells_exits>"
            "-DARGS=--filter=spells_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(shared.spells_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_spells_exit(X_1_sheet_items 1 "-DSTDERR_HAS=Error code 482.")
sjport_add_spells_exit(X_2_identify_items 1 "-DSTDERR_HAS=Error code 161.")
sjport_add_spells_exit(X_3_memorized_line 1 "-DSTDERR_HAS=Error code 490.")
sjport_add_spells_exit(X_4_studyable_line 1 "-DSTDERR_HAS=Error code 601.")
foreach(case X_5_memorized_title X_6_memorized_header X_9_memorized_35
        X_13_memorized_level_239)
    sjport_add_spells_exit(${case} 1 "-DSTDERR_HAS=Internal error: spell_list_memorized.")
endforeach()
sjport_add_spells_exit(X_7_studyable_blank 1 "-DSTDERR_HAS=Internal error: spell_list_studyable.")
foreach(case X_8_identify_row X_16_identified_without_nul X_17_member_without_nul
        X_18_itemget_empty)
    sjport_add_spells_exit(${case} 1 "-DSTDERR_HAS=Internal error: item_identify_screen.")
endforeach()
foreach(case X_10_study_add_35 X_14_study_add_level_32 X_15_study_summary_22 X_20_splbook_empty)
    sjport_add_spells_exit(${case} 1 "-DSTDERR_HAS=Internal error: spell_study_screen.")
endforeach()
sjport_add_spells_exit(X_11_heal_level_12 1 "-DSTDERR_HAS=Internal error: spell_heal_all.")
sjport_add_spells_exit(X_12_wisdom_20 1 "-DSTDERR_HAS=Internal error: spell_wisdom_bonus.")
sjport_add_spells_exit(X_19_showc_empty 1 "-DSTDERR_HAS=Internal error: char_sheet_screen.")
sjport_add_spells_exit(X_21_spllook_empty 1 "-DSTDERR_HAS=Internal error: spell_cast_screen.")
sjport_add_spells_exit(X_22_no_pim 1 "-DSTDERR_HAS=Error code 645.")

# [DR-1.0.1 #103] game/shared's preferences and Ctrl+S's handler (TA-1.0.1.4 §4.7, §8, AD-9 (l);
# coding plan CP_103 D-9, D-10): the prefs suite always runs on scratch installations and current
# games of synthetic test data in virtual time; prefs_sandbox reads SJPORT_GAME_DIR's .BTN files and
# PREFS.DAT, set at ctest time, and skips without it; prefs_trace exists only under SJPORT_TRACE. It
# links proc.switch's list for the screen modules. The fatal paths show a box, so SDL's dummy
# driver keeps it on stderr and the test's main refuses to run without it. The cases that end the
# process are a second build of the same source with SHARED_PREFS_EXITS and its own scratch folder,
# each case one CTest shared.prefs_<case> through expect_exit.cmake.
sjport_add_scratch_test(shared.prefs shared_prefs SOURCES shared/test_prefs.c
    LINKS ${proc_switch_links})
set_tests_properties(shared.prefs PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_shared_prefs_exits shared/test_prefs.c)
sjport_target_defaults(test_shared_prefs_exits)
target_compile_definitions(test_shared_prefs_exits PRIVATE SHARED_PREFS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/shared_prefs_exits\"")
target_link_libraries(test_shared_prefs_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_prefs_exit case expected)
    add_test(NAME shared.prefs_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_shared_prefs_exits>"
            "-DARGS=--filter=prefs_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(shared.prefs_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_prefs_exit(X_1_save_fails 1 "-DSTDERR_HAS=Error code 55.")
foreach(case X_2_difficulty_3 X_3_difficulty_minus_1 X_4_difficulty_id_18)
    sjport_add_prefs_exit(${case} 1 "-DSTDERR_HAS=Internal error: prefs_difficulty_screen.")
endforeach()
sjport_add_prefs_exit(X_5_no_last_button 1 "-DSTDERR_HAS=Internal error: prefs_screen.")

# [DR-1.0.1 #104] game/shared's picture scroller (TA-1.0.1.4 §4.7, §8, AD-9 (m); coding plan
# CP_104 D-7, D-8): the scroller suite always runs on scratch installations and save folders of
# synthetic test data in virtual time, every frame checked against the test's own model;
# scroller_sandbox reads SJPORT_GAME_DIR's pictures and NEBULA1.PCX, set at ctest time, and skips
# without it; scroller_trace exists only under SJPORT_TRACE. It links proc.switch's list for the
# screen modules. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the
# test's main refuses to run without it. The cases that end the process are a second build of the
# same source with SHARED_SCROLLER_EXITS and its own scratch folder, each case one CTest
# shared.scroller_<case> through expect_exit.cmake.
sjport_add_scratch_test(shared.scroller shared_scroller SOURCES shared/test_scroller.c
    LINKS ${proc_switch_links})
set_tests_properties(shared.scroller PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_shared_scroller_exits shared/test_scroller.c)
sjport_target_defaults(test_shared_scroller_exits)
target_compile_definitions(test_shared_scroller_exits PRIVATE SHARED_SCROLLER_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/shared_scroller_exits\"")
target_link_libraries(test_shared_scroller_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_scroller_exit case expected)
    add_test(NAME shared.scroller_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_shared_scroller_exits>"
            "-DARGS=--filter=scroller_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(shared.scroller_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_scroller_exit(X_1_opal 1 "-DSTDERR_HAS=Error code 129.")
sjport_add_scroller_exit(X_2_opal2 1 "-DSTDERR_HAS=Error code 133.")
sjport_add_scroller_exit(X_3_name_90 1 "-DSTDERR_HAS=Internal error: scroller_run.")

# [DR-1.0.1 #345] game/shared's game_over (TA-1.0.1.11 §4.6, §8, AD-11, AD-12; coding plan CP_345
# D-3): the game_over suite always runs on scratch installations of synthetic test data in virtual
# time, each call caught in a landing; game_over_sandbox reads SJPORT_GAME_DIR's endings, set at
# ctest time, and skips without it; game_over_trace exists only under SJPORT_TRACE. It links
# proc.switch's list for the screen modules. The fatal paths show a box, so SDL's dummy driver
# keeps it on stderr and the test's main refuses to run without it. The cases that end the process
# are a second build of the same source with SHARED_GAME_OVER_EXITS and its own scratch folder,
# each case one CTest shared.game_over_<case> through expect_exit.cmake.
sjport_add_scratch_test(shared.game_over shared_game_over SOURCES shared/test_game_over.c
    LINKS ${proc_switch_links})
set_tests_properties(shared.game_over PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_shared_game_over_exits shared/test_game_over.c)
sjport_target_defaults(test_shared_game_over_exits)
target_compile_definitions(test_shared_game_over_exits PRIVATE SHARED_GAME_OVER_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/shared_game_over_exits\"")
target_link_libraries(test_shared_game_over_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit 1, its marker and the fatal on stderr, never "returned".
function(sjport_add_game_over_exit case id)
    add_test(NAME shared.game_over_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_shared_game_over_exits>"
            "-DARGS=--filter=game_over_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: game_over." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(shared.game_over_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_game_over_exit(X_1_reason_6 X-1)
sjport_add_game_over_exit(X_2_reason_minus_1 X-2)

# [DR-1.0.1 #106] game/title's state and title sequence (TA-1.0.1.4 §4.8, §8, AD-9 (n); coding plan
# CP_106 D-8, D-9): the sequence suite always runs on scratch installations of synthetic test data
# in virtual time, every frame checked against the test's own model; sequence_sandbox reads
# SJPORT_GAME_DIR's title files, set at ctest time, and skips without it; sequence_trace exists
# only under SJPORT_TRACE. It links proc.switch's list for the screen modules. 300 s: three whole
# runs of about 1,500 frames each, the sandbox's and the traced one (CP_106 R-10). The fatal paths
# show a box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without
# it. The cases that end the process are a second build of the same source with
# TITLE_SEQUENCE_EXITS and its own scratch folder, each case one CTest title.sequence_<case>
# through expect_exit.cmake.
sjport_add_scratch_test(title.sequence title_sequence SOURCES title/test_sequence.c
    LINKS ${proc_switch_links})
set_tests_properties(title.sequence PROPERTIES
    TIMEOUT 300
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_title_sequence_exits title/test_sequence.c)
sjport_target_defaults(test_title_sequence_exits)
target_compile_definitions(test_title_sequence_exits PRIVATE TITLE_SEQUENCE_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/title_sequence_exits\"")
target_link_libraries(test_title_sequence_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_sequence_exit case expected)
    add_test(NAME title.sequence_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_title_sequence_exits>"
            "-DARGS=--filter=sequence_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(title.sequence_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_sequence_exit(X_1_no_pirate 1 "-DSTDERR_HAS=Cannot read the game file PIRATE.MSH."
    "-DSTDERR_LACKS=Error code")
sjport_add_sequence_exit(X_2_no_copyr 1 "-DSTDERR_HAS=Cannot read the game file COPYR.MSH."
    "-DSTDERR_LACKS=Error code")
sjport_add_sequence_exit(X_3_no_flash_player 1 "-DSTDERR_HAS=Internal error: title_sequence.")

# [DR-1.0.1 #107] game/title's captain creation (TA-1.0.1.4 §4.8, §8, AD-5, AD-9 (a), (o), AD-11;
# coding plan CP_107 D-8, D-9): the captain suite always runs on scratch installations of synthetic
# test data in virtual time, its files against the test's own model and its screens against REF;
# captain_sandbox reads SJPORT_GAME_DIR as the installation, set at ctest time, and skips without
# it; captain_trace exists only under SJPORT_TRACE. It links proc.switch's list for the screen
# modules. 120 s for its whole creations (CP_107 R-5). The fatal paths show a box, so SDL's dummy
# driver keeps it on stderr and the test's main refuses to run without it. The cases that end the
# process are a second build of the same source with TITLE_CAPTAIN_EXITS and its own scratch
# folder, each case one CTest title.captain_<case> through expect_exit.cmake.
sjport_add_scratch_test(title.captain title_captain SOURCES title/test_captain.c
    LINKS ${proc_switch_links})
set_tests_properties(title.captain PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_title_captain_exits title/test_captain.c)
sjport_target_defaults(test_title_captain_exits)
target_compile_definitions(test_title_captain_exits PRIVATE TITLE_CAPTAIN_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/title_captain_exits\"")
target_link_libraries(test_title_captain_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_captain_exit case expected)
    add_test(NAME title.captain_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_title_captain_exits>"
            "-DARGS=--filter=captain_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(title.captain_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_captain_exit(X_1_class_0 1 "-DSTDERR_HAS=Internal error: class_index.")
sjport_add_captain_exit(X_2_class_2 1 "-DSTDERR_HAS=Internal error: class_index.")
sjport_add_captain_exit(X_3_class_11 1 "-DSTDERR_HAS=Internal error: class_index.")
sjport_add_captain_exit(X_4_class_41 1 "-DSTDERR_HAS=Internal error: class_index.")
sjport_add_captain_exit(X_5_class_80 1 "-DSTDERR_HAS=Internal error: class_index.")
sjport_add_captain_exit(X_6_class_minus_1 1 "-DSTDERR_HAS=Internal error: class_index.")
sjport_add_captain_exit(X_7_no_port20 1 "-DSTDERR_HAS=Error code 1125.")
sjport_add_captain_exit(X_8_crw_folder 1 "-DSTDERR_HAS=Error code 1140.")
sjport_add_captain_exit(X_9_pim_folder 1 "-DSTDERR_HAS=Error code 1189.")
sjport_add_captain_exit(X_10_crg_folder 1 "-DSTDERR_HAS=Error code 59.")
sjport_add_captain_exit(X_11_name_without_nul 1 "-DSTDERR_HAS=Internal error: captain_create.")

# [DR-1.0.1 #108] game/title's menu, credits and sj_main (TA-1.0.1.4 §4.8, §8, AD-6, AD-9 (p),
# AD-13; coding plan CP_108 D-8, D-11): the menu suite always runs on scratch installations of
# synthetic test data in virtual time, its draws and files against the test's own model and its
# screens against REF; menu_sandbox reads SJPORT_GAME_DIR as the installation, set at ctest time,
# and skips without it; menu_trace exists only under SJPORT_TRACE. It links proc.switch's list for
# the screen modules and engine/events for the message box's event. 300 s for its creations,
# sj_main runs and idle credits in virtual time: about 140 s alone in either debug preset (CP_108
# R-5), with room for a loaded machine. The fatal paths show a box, so SDL's
# dummy driver keeps it on stderr and the test's main refuses to run without it. The cases that
# end the process are a second build of the same source with TITLE_MENU_EXITS and its own scratch
# folder, each case one CTest title.menu_<case> through expect_exit.cmake.
sjport_add_scratch_test(title.menu title_menu SOURCES title/test_menu.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(title.menu PROPERTIES
    TIMEOUT 300
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_title_menu_exits title/test_menu.c)
sjport_target_defaults(test_title_menu_exits)
target_compile_definitions(test_title_menu_exits PRIVATE TITLE_MENU_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/title_menu_exits\"")
target_link_libraries(test_title_menu_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_menu_exit case expected)
    add_test(NAME title.menu_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_title_menu_exits>"
            "-DARGS=--filter=menu_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(title.menu_${case} PROPERTIES
        TIMEOUT 60
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_menu_exit(X_1_opal 1 "-DSTDERR_HAS=Error code 114.")
sjport_add_menu_exit(X_2_opal2 1 "-DSTDERR_HAS=Error code 117.")
sjport_add_menu_exit(X_3_unpack 1 "-DSTDERR_HAS=Error code 1301.")
sjport_add_menu_exit(X_4_sj_main_sphere 1 "-DSTDERR_HAS=Internal error: sj_main.")
sjport_add_menu_exit(X_5_reload_sphere 1 "-DSTDERR_HAS=Internal error: title_menu_on_button.")
sjport_add_menu_exit(X_6_slider_first 1 "-DSTDERR_HAS=Internal error: title_menu.")

# [DR-1.0.1 #131] game/space's save_game and load_game (TA-1.0.1.5 §4.5, §8, AD-2, AD-8, AD-10;
# coding plan CP_131 D-9, D-10): the disk suite always runs on scratch save folders and current
# games, its real-time cases first and its status-box cases last in virtual time; TRC_1 exists only
# under SJPORT_TRACE. It links proc.switch's list for the screen modules and persist for the test
# support. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the test's main
# refuses to run without it. The cases that end the process are a second build of the same source
# with SPACE_DISK_EXITS and its own scratch folder, each case one CTest space.disk_<case> through
# expect_exit.cmake, which checks the files the exit must not have written.
# [DR-1.0.1 #226] The branches' installation rows read SJPORT_GAME_DIR at ctest time and skip
# without it (coding plan CP_226 §4).
sjport_add_scratch_test(space.disk space_disk SOURCES space/test_disk.c
    LINKS ${proc_switch_links} sj_persist)
set_tests_properties(space.disk PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_disk_exits space/test_disk.c)
sjport_target_defaults(test_space_disk_exits)
target_compile_definitions(test_space_disk_exits PRIVATE SPACE_DISK_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_disk_exits\"")
target_link_libraries(test_space_disk_exits PRIVATE utest ${proc_switch_links} sj_persist)
# One case of the exits build: exit code, stderr and absent files through expect_exit.cmake (ARGN:
# its options).
function(sjport_add_disk_exit case expected)
    add_test(NAME space.disk_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_disk_exits>"
            "-DARGS=--filter=disk_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(space.disk_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
set(space_disk_exits "${test_scratch}/space_disk_exits")
# [DR-1.0.1 #226] load_game's combat branch (TA-1.0.1.8 §4.8, AD-17; coding plan CP_226 §4): X-1
# its error_exit(158h) after combat_panel_setup, whose dot the shutdown probe prints, X-2 no panel's
# FATAL_PORT; both on SJPORT_GAME_DIR's installation, skipped without it ("SKIPPED:", exit 0). They
# replace C5's marks' X_1_load_enemy, X_2_load_combat and X_3_load_enemy_first.
sjport_add_disk_exit(X_1_combat_picture_200 1
    "-DSTDERR_HAS=X-1 ok$<SEMICOLON>dot 225 30$<SEMICOLON>Error code 344."
    "-DSTDERR_LACKS=returned" "-DABSENT=${space_disk_exits}/x1/current/CAPLOG.LOG")
sjport_add_disk_exit(X_2_combat_no_panel 1
    "-DSTDERR_HAS=X-2 ok$<SEMICOLON>Internal error: load_game."
    "-DSTDERR_LACKS=Error code$<SEMICOLON>returned"
    "-DABSENT=${space_disk_exits}/x2/current/CAPLOG.LOG")
set_tests_properties(space.disk_X_1_combat_picture_200 space.disk_X_2_combat_no_panel PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIPPED:")
sjport_add_disk_exit(X_4_save_crw_missing 1 "-DSTDERR_HAS=Error code 128."
    "-DABSENT=${space_disk_exits}/x4/save/DEFAULT.NAM$<SEMICOLON>${space_disk_exits}/x4/save/S1_save.sav")
# [DR-1.0.1 #132] The save round trip (TA-1.0.1.5 §8, AD-9, AD-11; GD-1.0.1 AC-25, PD-13; coding
# plan CP_132 D-7): space.round_trip loads each original save that holds no enemy into an empty
# scratch current game and saves it under another name, the sandbox's S1-S7 (SJPORT_GAME_DIR, set at
# ctest time) and P7.04's six (SJ_decomp's traces/p704, SJ_DECOMP_DIR), each skipped without its
# source; the status boxes draw, so SDL's dummy driver keeps any fatal's box on stderr and the
# test's main refuses to run without it. tools.round_trip_check, after it through the fixture
# round_trip, runs SJ_decomp's save.py --check on every file it wrote (TA-1.0.1 Q-7's placeholder)
# through tests/round_trip_check.cmake, which prints SKIPPED: when neither source is present.
# [DR-1.0.1 #226] It also loads and saves P7.01's at_otc snapshot, a save with an enemy in combat,
# on SJPORT_GAME_DIR's installation (AT_OTC, AT_OTC_ECHP; SJ_decomp's traces/p701), whose save
# tools.round_trip_check compares with the snapshot under save.py --diff (coding plan CP_226 §4).
sjport_add_scratch_test(space.round_trip space_round_trip SOURCES space/test_round_trip.c
    LINKS ${proc_switch_links} sj_persist)
target_compile_definitions(test_space_round_trip PRIVATE "SJ_DECOMP_DIR=\"${sj_decomp}\"")
set_tests_properties(space.round_trip PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_SETUP round_trip)
add_test(NAME tools.round_trip_check
    COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}" "-DSJ_DECOMP=${sj_decomp}"
        "-DSCRATCH=${test_scratch}/space_round_trip"
        "-DREFERENCE=${sj_reference}" -P "${CMAKE_CURRENT_SOURCE_DIR}/round_trip_check.cmake")
set_tests_properties(tools.round_trip_check PROPERTIES
    TIMEOUT 120
    FIXTURES_REQUIRED "test_scratch;round_trip"
    SKIP_REGULAR_EXPRESSION "SKIPPED:")
# [DR-1.0.1 #188] [DR-1.0.1 #189] game/space's file requester: its checks, listing and drives
# (TA-1.0.1.7 §4.5, §8, AD-9; coding plan CP_188 §4): space.filereq runs the checks on exact heap
# copies and the listing on scratch save folders, rebuilt per case as files.find's; TRC_1 exists
# only under SJPORT_TRACE. It links proc.switch's list for the headers' modules. The fatal paths show a box,
# so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The cases
# that end the process are a second build of the same source with SPACE_FILEREQ_EXITS and its own
# scratch folder, each case one CTest space.filereq_<case> through expect_exit.cmake.
# [DR-1.0.1 #189] filereq_run's run cases (coding plan CP_189 §4) join the suite: they read
# SJPORT_GAME_DIR's FILEREQ.BTN and skip without it, run in virtual time with the boxes' events
# (both builds link sj_engine_events) and take longer (TIMEOUT 120); X-6 is an exits case.
sjport_add_scratch_test(space.filereq space_filereq SOURCES space/test_filereq.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.filereq PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_filereq_exits space/test_filereq.c)
sjport_target_defaults(test_space_filereq_exits)
target_compile_definitions(test_space_filereq_exits PRIVATE SPACE_FILEREQ_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_filereq_exits\"")
target_link_libraries(test_space_filereq_exits PRIVATE utest ${proc_switch_links}
    sj_engine_events)
# One case of the exits build: exit code and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_filereq_exit case expected)
    add_test(NAME space.filereq_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_filereq_exits>"
            "-DARGS=--filter=filereq_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(space.filereq_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_filereq_exit(X_1_first_file 1 "-DSTDERR_HAS=Internal error: filereq_list_dir.")
sjport_add_filereq_exit(X_2_second_file 1 "-DSTDERR_HAS=Error code 362.")
sjport_add_filereq_exit(X_3_first_directory 1 "-DSTDERR_HAS=Internal error: filereq_list_dir.")
sjport_add_filereq_exit(X_4_second_directory 1 "-DSTDERR_HAS=Error code 395.")
sjport_add_filereq_exit(X_5_loop_first_directory 1 "-DSTDERR_HAS=Error code 395.")
# [DR-1.0.1 #189] X-6 (CP_189 D-14): its own add_test, since the function's ${ARGN} would split
# the two texts of STDERR_HAS into two command arguments.
add_test(NAME space.filereq_X_6_no_filereq_btn
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_filereq_exits>"
        "-DARGS=--filter=filereq_exit.X_6_no_filereq_btn" -DEXPECTED=1
        "-DSTDERR_HAS=X-6 ok;Cannot read the game file FILEREQ.BTN." "-DSTDERR_LACKS=returned"
        -P "${expect_exit}")
set_tests_properties(space.filereq_X_6_no_filereq_btn PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED test_scratch)
# [DR-1.0.1 #191] game/space's SAVE GAME and LOAD GAME dialogs (TA-1.0.1.7 §4.6, §8, AD-8, AD-9;
# coding plan CP_191 §4): space.dialogs runs save_game_dialog and load_game_dialog through the real
# requester on SJPORT_GAME_DIR's installation (read at ctest time; each case skipped without it) in
# virtual time, on scratch save folders and current games; TRC_1 exists only under SJPORT_TRACE. It
# links proc.switch's list for the screen modules, persist for the saves' files and the test
# support, and engine/events for the boxes' events. The fatal paths show a box, so SDL's dummy driver
# keeps it on stderr and the test's main refuses to run without it. The cases that end the process
# are a second build of the same source with SPACE_DIALOGS_EXITS and its own scratch folder, each
# its own CTest space.dialogs_<case> through expect_exit.cmake (the marker and the error in one
# STDERR_HAS list: CP_189 D-14's form), skipped without the installation.
sjport_add_scratch_test(space.dialogs space_dialogs SOURCES space/test_dialogs.c
    LINKS ${proc_switch_links} sj_persist sj_engine_events)
set_tests_properties(space.dialogs PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_dialogs_exits space/test_dialogs.c)
sjport_target_defaults(test_space_dialogs_exits)
target_compile_definitions(test_space_dialogs_exits PRIVATE SPACE_DIALOGS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_dialogs_exits\"")
target_link_libraries(test_space_dialogs_exits PRIVATE utest ${proc_switch_links} sj_persist
    sj_engine_events)
add_test(NAME space.dialogs_X_1_caplog
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_dialogs_exits>"
        "-DARGS=--filter=dialogs_exit.X_1_caplog" -DEXPECTED=1
        "-DSTDERR_HAS=X-1 ok;Error code 556." "-DSTDERR_LACKS=returned"
        -P "${expect_exit}")
# [DR-1.0.1 #225] X-2 runs the real combat_panel_setup, whose dot its shutdown probe prints, and no
# stub (coding plan CP_225 DL-3).
add_test(NAME space.dialogs_X_2_picture_200
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_dialogs_exits>"
        "-DARGS=--filter=dialogs_exit.X_2_picture_200" -DEXPECTED=1
        "-DSTDERR_HAS=X-2 ok;dot 225 30;Error code 639." "-DSTDERR_LACKS=returned"
        -P "${expect_exit}")
add_test(NAME space.dialogs_X_3_no_panel
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_dialogs_exits>"
        "-DARGS=--filter=dialogs_exit.X_3_no_panel" -DEXPECTED=1
        "-DSTDERR_HAS=X-3 ok;Internal error: load_game_dialog." "-DSTDERR_LACKS=returned"
        -P "${expect_exit}")
set_tests_properties(space.dialogs_X_1_caplog space.dialogs_X_2_picture_200
    space.dialogs_X_3_no_panel PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED test_scratch
    SKIP_REGULAR_EXPRESSION "SKIPPED:")
# [DR-1.0.1 #192] game/space's DISK menu (TA-1.0.1.7 §4.6, §8, AD-8, AD-9; coding plan CP_192 §4):
# space.diskmenu runs disk_menu through its own input on SJPORT_GAME_DIR's installation (each case
# skipped without it) in virtual time, the SAVE cases through the real dialog and requester on
# scratch save folders and current games; TRC_1 exists only under SJPORT_TRACE. It links as
# space.dialogs. The cases that end the process are a second build of the same source with
# SPACE_DISKMENU_EXITS and its own scratch folder, each its own CTest space.diskmenu_<case> through
# expect_exit.cmake (the marker and the error in one STDERR_HAS list); X-1 is skipped without the
# installation, X-2 needs none.
sjport_add_scratch_test(space.diskmenu space_diskmenu SOURCES space/test_diskmenu.c
    LINKS ${proc_switch_links} sj_persist sj_engine_events)
set_tests_properties(space.diskmenu PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_diskmenu_exits space/test_diskmenu.c)
sjport_target_defaults(test_space_diskmenu_exits)
target_compile_definitions(test_space_diskmenu_exits PRIVATE SPACE_DISKMENU_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_diskmenu_exits\"")
target_link_libraries(test_space_diskmenu_exits PRIVATE utest ${proc_switch_links} sj_persist
    sj_engine_events)
add_test(NAME space.diskmenu_X_1_no_panel
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_diskmenu_exits>"
        "-DARGS=--filter=diskmenu_exit.X_1_no_panel" -DEXPECTED=1
        "-DSTDERR_HAS=X-1 ok;Internal error: disk_menu." "-DSTDERR_LACKS=returned"
        -P "${expect_exit}")
add_test(NAME space.diskmenu_X_2_no_disk_btn
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_diskmenu_exits>"
        "-DARGS=--filter=diskmenu_exit.X_2_no_disk_btn" -DEXPECTED=1
        "-DSTDERR_HAS=X-2 ok;Cannot read the game file DISK.BTN."
        "-DSTDERR_LACKS=Error code 662.;returned"
        -P "${expect_exit}")
set_tests_properties(space.diskmenu_X_1_no_panel space.diskmenu_X_2_no_disk_btn PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED test_scratch
    SKIP_REGULAR_EXPRESSION "SKIPPED:")
# [DR-1.0.1 #194] The first start, PLAY GAME's last save and the saves' names (TA-1.0.1.7 §8; coding
# plan CP_194 §4): app.saves runs app_startup's first and later starts, SF3's current game, start
# modes 3 and 1, the real dialogs and requester and captain_create together on SJPORT_GAME_DIR's
# installation (each case skipped without it) in virtual time, under scratch data folders. It
# links as space.dialogs (proc.switch's list holds app and its edges). No case ends the process,
# so there is no exits build; main refuses to run without SDL's dummy video driver. 120 s: its 13
# app_startup calls took 6 s in msvc-debug and 15 s in clang-cl-asan-ubsan (CP_194 R-3).
sjport_add_scratch_test(app.saves app_saves SOURCES app/test_saves.c
    LINKS ${proc_switch_links} sj_persist sj_engine_events)
set_tests_properties(app.saves PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "${headless_env}")

# [DR-1.0.1 #142] game/space's scene state and stubs (TA-1.0.1.6 §4.2, §4.8, §4.9, §8; coding plan
# CP_142 §4): space.state checks space_reset's image, with no files. It links proc.switch's list
# for the headers' modules. The test's main refuses to run without SDL's dummy driver.
# [DR-1.0.1 #345] #345 removes the exits build with game_over's stub (CP_345 D-5).
# [maintenance #389] #389 removes space_unported and its hook: no stub was left to check (coding
# plan CP_389 D-1).
sjport_add_test(NAME space.state SOURCES space/test_state.c LINKS ${proc_switch_links})
set_tests_properties(space.state PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

# [DR-1.0.1 #300] game/deck's scene state and stubs (TA-1.0.1.10 §4.2, §4.12, §8; coding plan
# CP_300 §4, D-10): deck.state checks deck_reset's image and the types, with no files, built as
# space.state is. [maintenance #389] Until #389 it also checked every stub under the test hook,
# and the cases that ended the process were a second build with DECK_STATE_EXITS, each one CTest
# deck.state_<case> through expect_exit.cmake. T-7.3 moves
# X-1 to X-3 with their stubs, T-2.1 X-4 with otc_main's (IP-1.0.1.10 §1; CP_300 R-5).
# [DR-1.0.1 #302] X-4 goes with otc_main's stub (coding plan CP_302 D-10). [DR-1.0.1 #303] ST-2
# calls the 171 stubs T-2.2 leaves (coding plan CP_303 D-7). [DR-1.0.1 #305] ST-2 calls the 153
# stubs T-3.1 leaves (coding plan CP_305 §4). [DR-1.0.1 #306] ST-2 calls the 142 stubs T-3.2 leaves
# (coding plan CP_306 §4). [DR-1.0.1 #308] ST-2 calls the 119 stubs T-4.1 leaves (coding plan
# CP_308 §4). [DR-1.0.1 #309] ST-2 calls the 110 stubs T-4.2 leaves (coding plan CP_309 §4).
# [DR-1.0.1 #310] ST-2 calls the 99 stubs T-4.3 leaves (coding plan CP_310 §4).
# [DR-1.0.1 #313] ST-2 calls the 58 stubs T-5.2 leaves (coding plan CP_313 §4).
# [DR-1.0.1 #314] ST-2 calls the 48 stubs T-5.3 leaves (coding plan CP_314 §4).
# [DR-1.0.1 #316] ST-2 calls the 32 stubs T-6.1 leaves (coding plan CP_316 §4).
# [DR-1.0.1 #321] T-7.3 ports the last stubs: ST-2, ST-3, X-1 and X-3 call deck_unported itself, and
# X-2, a valued stub's, goes (coding plan CP_321 D-6). [maintenance #389] deck_unported goes with
# its hook, and with it ST-2, ST-3, the exits build and its X-1 and X-3 (coding plan CP_389 D-2 (f),
# D-9).
sjport_add_test(NAME deck.state SOURCES deck/test_state.c LINKS ${proc_switch_links})
set_tests_properties(deck.state PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

# [DR-1.0.1 #302] game/deck's set-up (TA-1.0.1.10 §4.1, §4.3, §4.11, §8, AD-12; coding plan CP_302
# [maintenance #389] §4, D-11): deck.setup runs otc_main, combat_init and the functions it calls in virtual time on
# scratch installations, current games and the hand-off store, its sandbox cases
# on SJPORT_GAME_DIR (read at ctest time; each skipped without it). It links proc.switch's list for
# the screen modules. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the
# test's main refuses to run without it. The cases that end the process are a second build of the
# same source with DECK_SETUP_EXITS and its own scratch folder, each case one CTest
# deck.setup_<case> through expect_exit.cmake; each writes "<ID> ok" before its call and "returned"
# after it, and the sandbox's print "SKIPPED:" without SJPORT_GAME_DIR. [DR-1.0.1 #309] otc_main and
# combat_init run the ported roll and combat_loop's first turn (coding plan CP_309 §4).
sjport_add_scratch_test(deck.setup deck_setup SOURCES deck/test_setup.c
    LINKS ${proc_switch_links})
set_tests_properties(deck.setup PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
# OM-1 in real time in a process of its own: virtual time, one-way for the process, has no mouse.
add_test(NAME deck.setup_OM_1 COMMAND test_deck_setup --filter=setup.OM_1_main)
set_tests_properties(deck.setup_OM_1 PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;DECK_SETUP_REAL_TIME=1"
    FIXTURES_REQUIRED test_scratch)
add_executable(test_deck_setup_exits deck/test_setup.c)
sjport_target_defaults(test_deck_setup_exits)
target_compile_definitions(test_deck_setup_exits PRIVATE DECK_SETUP_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_setup_exits\"")
target_link_libraries(test_deck_setup_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_setup_exit case)
    add_test(NAME deck.setup_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_setup_exits>"
            "-DARGS=--filter=setup_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.setup_${case} PROPERTIES
        TIMEOUT 60
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch
        SKIP_REGULAR_EXPRESSION "SKIPPED:")
endfunction()
# [DR-1.0.1 #326] The rows' texts joined with $<SEMICOLON>: a plain ";" split them through ARGN.
sjport_add_deck_setup_exit(X_1_enemy_map "-DSTDERR_HAS=X-1 ok$<SEMICOLON>Internal error: combat_init."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_2_our_map "-DSTDERR_HAS=X-2 ok$<SEMICOLON>Error code 447."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_3_oparly "-DSTDERR_HAS=X-3 ok$<SEMICOLON>Cannot read the game file OPARLY.BTN."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_4_our_ipc "-DSTDERR_HAS=X-4 ok$<SEMICOLON>Error code 337."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_5_no_board "-DSTDERR_HAS=X-5 ok$<SEMICOLON>Error code 341."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_6_enemy_ipc "-DSTDERR_HAS=X-6 ok$<SEMICOLON>Error code 424."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_7_no_opcrew "-DSTDERR_HAS=X-7 ok$<SEMICOLON>Error code 430."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_8_walker_ipc "-DSTDERR_HAS=X-8 ok$<SEMICOLON>Error code 521."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_9_icons_full
    "-DSTDERR_HAS=X-9 ok$<SEMICOLON>Internal error: crew_icons_collect." "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_10_icon_48 "-DSTDERR_HAS=X-10 ok$<SEMICOLON>Internal error: icon_lib_load."
    "-DSTDERR_LACKS=returned")
# [DR-1.0.1 #326] icon_lib_load's count past 48 (X-19).
sjport_add_deck_setup_exit(X_19_count_49 "-DSTDERR_HAS=X-19 ok$<SEMICOLON>Internal error: icon_lib_load."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_11_block_plus_one
    "-DSTDERR_HAS=X-11 ok$<SEMICOLON>Internal error: icon_lib_load." "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_12_size_past_entries
    "-DSTDERR_HAS=X-12 ok$<SEMICOLON>Internal error: figure_size_from_icon." "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_13_figures_past_max
    "-DSTDERR_HAS=X-13 ok$<SEMICOLON>Internal error: combat_place_figures." "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_14_icon_48
    "-DSTDERR_HAS=X-14 ok$<SEMICOLON>Internal error: combat_place_figures." "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_15_unused_slot
    "-DSTDERR_HAS=X-15 ok$<SEMICOLON>Internal error: oml_random_open_cell." "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_16_crew_items
    "-DSTDERR_HAS=X-16 ok$<SEMICOLON>Internal error: board_crew_build." "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_17_sailor_index
    "-DSTDERR_HAS=X-17 ok$<SEMICOLON>Internal error: board_crew_build." "-DSTDERR_LACKS=returned")
sjport_add_deck_setup_exit(X_18_enemy_items
    "-DSTDERR_HAS=X-18 ok$<SEMICOLON>Internal error: enemy_items_load." "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #303] game/deck's clean-up and exec (TA-1.0.1.10 §4.3, §4.11, §8, AD-7, AD-8, AD-12,
# AD-15; coding plan CP_303 §4, D-7): deck.cleanup runs combat_items_write_back,
# [maintenance #389] crew_file_purge_dead, combat_cleanup and otc_main's end in virtual time on
# scratch current games and the hand-off store, its sandbox cases on SJPORT_GAME_DIR (read at ctest
# time; each skipped without it), built and run as deck.setup. The cases that end the process are a
# second build with DECK_CLEANUP_EXITS, each case one CTest deck.cleanup_<case> through
# expect_exit.cmake; each writes "<ID> ok" before its call and "returned" after it. [DR-1.0.1 #309]
# The EM cases act in combat_loop's first turn (coding plan CP_309 §4).
sjport_add_scratch_test(deck.cleanup deck_cleanup SOURCES deck/test_cleanup.c
    LINKS ${proc_switch_links})
set_tests_properties(deck.cleanup PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_cleanup_exits deck/test_cleanup.c)
sjport_target_defaults(test_deck_cleanup_exits)
target_compile_definitions(test_deck_cleanup_exits PRIVATE DECK_CLEANUP_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_cleanup_exits\"")
target_link_libraries(test_deck_cleanup_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_cleanup_exit case)
    add_test(NAME deck.cleanup_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_cleanup_exits>"
            "-DARGS=--filter=cleanup_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.cleanup_${case} PROPERTIES
        TIMEOUT 60
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch
        SKIP_REGULAR_EXPRESSION "SKIPPED:")
endfunction()
# [DR-1.0.1 #326] The rows' texts joined with $<SEMICOLON>: a plain ";" split them through ARGN.
sjport_add_deck_cleanup_exit(X_1_default_pim "-DSTDERR_HAS=X-1 ok$<SEMICOLON>Error code 448."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_cleanup_exit(X_2_crew_pim "-DSTDERR_HAS=X-2 ok$<SEMICOLON>Error code 472."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_cleanup_exit(X_3_opcrew "-DSTDERR_HAS=X-3 ok$<SEMICOLON>Error code 155."
    "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #302] game/deck's level reader (TA-1.0.1.10 §4.4, §8, AD-12; coding plan CP_302 §4,
# D-11): deck.map runs oml_level_read and oml_level_free on the test's own DNG*.OML files and, its
# sandbox cases, on SJPORT_GAME_DIR's (skipped without it), as deck.setup is built and run; the
# cases that end the process are DECK_MAP_EXITS's, each one CTest deck.map_<case>. [DR-1.0.1 #305]
# T-3.1's cases (coding plan CP_305 §4): the cell accessor, the view, the animations, the tick
# handler, the visibility and the drawing on the test's grids and synthetic libraries and on the
# sandbox's DNG0.OML, S1C1.IPC and DRESS0.LIB; MX-7 to MX-17 their exits (AD-12 (c), (e)).
# [DR-1.0.1 #376] MT-4 writes songs and the timbre library of its own into its scratch folder and
# plays them in virtual time (coding plan CP_376 D-2, D-8).
sjport_add_scratch_test(deck.map deck_map SOURCES deck/test_map.c LINKS ${proc_switch_links})
set_tests_properties(deck.map PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_map_exits deck/test_map.c)
sjport_target_defaults(test_deck_map_exits)
target_compile_definitions(test_deck_map_exits PRIVATE DECK_MAP_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_map_exits\"")
target_link_libraries(test_deck_map_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_map_exit case)
    add_test(NAME deck.map_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_map_exits>"
            "-DARGS=--filter=map_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.map_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# [DR-1.0.1 #326] The rows' texts joined with $<SEMICOLON>: a plain ";" split them through ARGN.
sjport_add_deck_map_exit(MX_1_unused_slot "-DSTDERR_HAS=MX-1 ok$<SEMICOLON>Internal error: oml_level_read."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_2_slot_256 "-DSTDERR_HAS=MX-2 ok$<SEMICOLON>Internal error: oml_level_read."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_3_cells_past_ffff
    "-DSTDERR_HAS=MX-3 ok$<SEMICOLON>Internal error: oml_level_read." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_4_cells "-DSTDERR_HAS=MX-4 ok$<SEMICOLON>Error code 498."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_5_danims "-DSTDERR_HAS=MX-5 ok$<SEMICOLON>Error code 518."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_6_dressings "-DSTDERR_HAS=MX-6 ok$<SEMICOLON>Error code 537."
    "-DSTDERR_LACKS=returned")
# [DR-1.0.1 #305] T-3.1's exits (coding plan CP_305 §4). [DR-1.0.1 #326] Texts joined.
sjport_add_deck_map_exit(MX_7_index_below
    "-DSTDERR_HAS=MX-7 ok$<SEMICOLON>Internal error: deck_oml_cell." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_8_index_past
    "-DSTDERR_HAS=MX-8 ok$<SEMICOLON>Internal error: deck_oml_cell." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_9_tiles_at_0
    "-DSTDERR_HAS=MX-9 ok$<SEMICOLON>Internal error: map_draw_tiles." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_10_danim_51
    "-DSTDERR_HAS=MX-10 ok$<SEMICOLON>Internal error: combat_anims_step." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_11_dress_unused
    "-DSTDERR_HAS=MX-11 ok$<SEMICOLON>Internal error: map_draw_dressings." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_12_tnm_unused
    "-DSTDERR_HAS=MX-12 ok$<SEMICOLON>Internal error: map_draw_danims." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_13_tnm_frame
    "-DSTDERR_HAS=MX-13 ok$<SEMICOLON>Internal error: map_draw_danims." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_14_center_rows
    "-DSTDERR_HAS=MX-14 ok$<SEMICOLON>Internal error: combat_view_center." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_15_center_cols
    "-DSTDERR_HAS=MX-15 ok$<SEMICOLON>Internal error: combat_view_center." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_16_follow_rows
    "-DSTDERR_HAS=MX-16 ok$<SEMICOLON>Internal error: combat_view_follow." "-DSTDERR_LACKS=returned")
sjport_add_deck_map_exit(MX_17_follow_cols
    "-DSTDERR_HAS=MX-17 ok$<SEMICOLON>Internal error: combat_view_follow." "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #306] game/deck's panel and messages (TA-1.0.1.10 §4.5, §4.11, §8, AD-11, AD-12,
# AD-13; coding plan CP_306 §4): deck.panel runs T-3.2's functions in virtual time on a target, a
# level, a font and scratch files (OPOH.MSH, BOARD.CRW) of its own, boxes answered by timed ring
# records, linking engine/events for the message box's event, as deck.map is built and run; the
# cases that end the process are DECK_PANEL_EXITS's, each one CTest deck.panel_<case>.
sjport_add_scratch_test(deck.panel deck_panel SOURCES deck/test_panel.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.panel PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_panel_exits deck/test_panel.c)
sjport_target_defaults(test_deck_panel_exits)
target_compile_definitions(test_deck_panel_exits PRIVATE DECK_PANEL_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_panel_exits\"")
target_link_libraries(test_deck_panel_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_panel_exit case)
    add_test(NAME deck.panel_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_panel_exits>"
            "-DARGS=--filter=panel_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.panel_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# [DR-1.0.1 #326] The rows' texts joined with $<SEMICOLON>: a plain ";" split them through ARGN.
sjport_add_deck_panel_exit(PX_1_no_space
    "-DSTDERR_HAS=PX-1 ok$<SEMICOLON>Internal error: combat_message." "-DSTDERR_LACKS=returned")
sjport_add_deck_panel_exit(PX_2_hp_max_0
    "-DSTDERR_HAS=PX-2 ok$<SEMICOLON>Internal error: combat_status_draw." "-DSTDERR_LACKS=returned")
sjport_add_deck_panel_exit(PX_3_race_7
    "-DSTDERR_HAS=PX-3 ok$<SEMICOLON>Internal error: combat_status_draw." "-DSTDERR_LACKS=returned")
sjport_add_deck_panel_exit(PX_4_name
    "-DSTDERR_HAS=PX-4 ok$<SEMICOLON>Internal error: combat_status_draw." "-DSTDERR_LACKS=returned")
sjport_add_deck_panel_exit(PX_5_enemy_name
    "-DSTDERR_HAS=PX-5 ok$<SEMICOLON>Internal error: enemy_figure_info." "-DSTDERR_LACKS=returned")
sjport_add_deck_panel_exit(PX_6_squad_hp_max_0
    "-DSTDERR_HAS=PX-6 ok$<SEMICOLON>Internal error: squad_status_screen." "-DSTDERR_LACKS=returned")
sjport_add_deck_panel_exit(PX_7_squad_name
    "-DSTDERR_HAS=PX-7 ok$<SEMICOLON>Internal error: squad_status_screen." "-DSTDERR_LACKS=returned")
sjport_add_deck_panel_exit(PX_8_report_name
    "-DSTDERR_HAS=PX-8 ok$<SEMICOLON>Internal error: spell_result_report." "-DSTDERR_LACKS=returned")
sjport_add_deck_panel_exit(PX_9_width_0
    "-DSTDERR_HAS=PX-9 ok$<SEMICOLON>Internal error: combat_click_to_key." "-DSTDERR_LACKS=returned")
sjport_add_deck_panel_exit(PX_10_door_cell
    "-DSTDERR_HAS=PX-10 ok$<SEMICOLON>Internal error: door_locked_dialog." "-DSTDERR_LACKS=returned")
sjport_add_deck_panel_exit(PX_11_no_opoh
    "-DSTDERR_HAS=PX-11 ok$<SEMICOLON>Cannot read the game file OPOH.MSH." "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #308] game/deck's movement and the members' records (TA-1.0.1.10 §4.1, §4.2, §4.6,
# §4.11, §8, AD-9, AD-12; coding plan CP_308 §4): deck.move runs T-4.1's functions on a level, crew
# files (BOARD.CRW, OPCREW.CRW) and deck maps (DNG0.OML, DNG1.OML) of its own, the locked door's
# box answered by timed ring records, linking engine/events as deck.panel; the cases that end the
# process are DECK_MOVE_EXITS's, each one CTest deck.move_<case>.
sjport_add_scratch_test(deck.move deck_move SOURCES deck/test_move.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.move PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_move_exits deck/test_move.c)
sjport_target_defaults(test_deck_move_exits)
target_compile_definitions(test_deck_move_exits PRIVATE DECK_MOVE_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_move_exits\"")
target_link_libraries(test_deck_move_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_move_exit case)
    add_test(NAME deck.move_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_move_exits>"
            "-DARGS=--filter=move_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.move_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# [DR-1.0.1 #326] The rows' texts joined with $<SEMICOLON>: a plain ";" split them through ARGN.
sjport_add_deck_move_exit(DMX_1_get_char
    "-DSTDERR_HAS=DMX-1 ok$<SEMICOLON>Internal error: figure_member_read." "-DSTDERR_LACKS=returned")
sjport_add_deck_move_exit(DMX_2_curr_char
    "-DSTDERR_HAS=DMX-2 ok$<SEMICOLON>Internal error: combat_active_read." "-DSTDERR_LACKS=returned")
sjport_add_deck_move_exit(DMX_3_no_board
    "-DSTDERR_HAS=DMX-3 ok$<SEMICOLON>Error code 1631." "-DSTDERR_LACKS=returned")
sjport_add_deck_move_exit(DMX_4_step_s
    "-DSTDERR_HAS=DMX-4 ok$<SEMICOLON>Internal error: figure_step_check_s." "-DSTDERR_LACKS=returned")
sjport_add_deck_move_exit(DMX_5_adjacent
    "-DSTDERR_HAS=DMX-5 ok$<SEMICOLON>Internal error: combat_enemy_adjacent." "-DSTDERR_LACKS=returned")
sjport_add_deck_move_exit(DMX_6_cell_enter
    "-DSTDERR_HAS=DMX-6 ok$<SEMICOLON>Internal error: figure_cell_enter." "-DSTDERR_LACKS=returned")
sjport_add_deck_move_exit(DMX_7_stairs
    "-DSTDERR_HAS=DMX-7 ok$<SEMICOLON>Internal error: oml_level_read." "-DSTDERR_LACKS=returned")
# [DR-1.0.1 #313] combat_turn_begin's name guard over the ported combat_weapon_get (coding plan
# CP_313 §4; CP_308 R-2). [DR-1.0.1 #326] Texts joined.
sjport_add_deck_move_exit(DMX_8_weapon_name
    "-DSTDERR_HAS=DMX-8 ok$<SEMICOLON>Internal error: combat_turn_begin." "-DSTDERR_LACKS=returned")
sjport_add_deck_move_exit(DMX_9_weapon_generic_name
    "-DSTDERR_HAS=DMX-9 ok$<SEMICOLON>Internal error: combat_turn_begin." "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #309] game/deck's turn and loop (TA-1.0.1.10 §4.1, §4.6, §4.11, §8, AD-4, AD-12, AD-13;
# coding plan CP_309 §4): deck.turn runs T-4.2's nine functions on a level, crew files (BOARD.CRW,
# OPCREW.CRW) and buttons of its own, in virtual time with combat_tick_handler, the keys and the
# boxes' answers put as timed ring records, linking engine/events as deck.move; the cases that end
# the process are DECK_TURN_EXITS's, each one CTest deck.turn_<case>. [DR-1.0.1 #313] T-5.2 added
# the poison gas's rows and its name's exit (CP_309 Appendix A; CP_313 §4). [DR-1.0.1 #314] T-5.3's
# real ATTACK and saves: the target panel's chain, the gas's saves by the test's model, DG-8 (CP_314
# §4).
sjport_add_scratch_test(deck.turn deck_turn SOURCES deck/test_turn.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.turn PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_turn_exits deck/test_turn.c)
sjport_target_defaults(test_deck_turn_exits)
target_compile_definitions(test_deck_turn_exits PRIVATE DECK_TURN_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_turn_exits\"")
target_link_libraries(test_deck_turn_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_turn_exit case)
    add_test(NAME deck.turn_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_turn_exits>"
            "-DARGS=--filter=turn_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.turn_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# [DR-1.0.1 #326] The rows' texts joined with $<SEMICOLON>: a plain ";" split them through ARGN.
sjport_add_deck_turn_exit(DTX_1_roll_count
    "-DSTDERR_HAS=DTX-1 ok$<SEMICOLON>Internal error: combat_initiative_roll." "-DSTDERR_LACKS=returned")
sjport_add_deck_turn_exit(DTX_2_cell_pos_20
    "-DSTDERR_HAS=DTX-2 ok$<SEMICOLON>Internal error: combat_cell_effects." "-DSTDERR_LACKS=returned")
sjport_add_deck_turn_exit(DTX_3_cell_pos_minus_1
    "-DSTDERR_HAS=DTX-3 ok$<SEMICOLON>Internal error: combat_cell_effects." "-DSTDERR_LACKS=returned")
sjport_add_deck_turn_exit(DTX_4_figure_20
    "-DSTDERR_HAS=DTX-4 ok$<SEMICOLON>Internal error: combat_turn_next." "-DSTDERR_LACKS=returned")
sjport_add_deck_turn_exit(DTX_5_stumble_north
    "-DSTDERR_HAS=DTX-5 ok$<SEMICOLON>Internal error: combat_confused_move." "-DSTDERR_LACKS=returned")
sjport_add_deck_turn_exit(DTX_6_turn_name
    "-DSTDERR_HAS=DTX-6 ok$<SEMICOLON>Internal error: combat_turn_next." "-DSTDERR_LACKS=returned")
sjport_add_deck_turn_exit(DTX_7_guard_name
    "-DSTDERR_HAS=DTX-7 ok$<SEMICOLON>Internal error: combat_guards_react." "-DSTDERR_LACKS=returned")
sjport_add_deck_turn_exit(DTX_8_loop_name
    "-DSTDERR_HAS=DTX-8 ok$<SEMICOLON>Internal error: combat_loop." "-DSTDERR_LACKS=returned")
# [DR-1.0.1 #313] CP_309 Appendix A's gas name (CP_313 §4). [DR-1.0.1 #326] Texts joined.
sjport_add_deck_turn_exit(DG_6_gas_name
    "-DSTDERR_HAS=DG-6 ok$<SEMICOLON>Internal error: combat_cell_effects." "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #310] game/deck's round's end (TA-1.0.1.10 §4.1, §4.2, §4.6, §4.11, §8, AD-4, AD-12,
# AD-13, AD-17; coding plan CP_310 §4): deck.round runs T-4.3's eleven functions on a level, crew
# files (BOARD.CRW, OPCREW.CRW), buttons and preference button files of its own, in virtual time
# with combat_tick_handler, the keys, clicks and the boxes' answers put as timed ring records,
# linking engine/events for the boxes' events as deck.turn; the cases that end the process are
# DECK_ROUND_EXITS's, each one CTest deck.round_<case>. [DR-1.0.1 #313] T-5.2 extended it at
# char_combat_ac_update and DEFEND (CP_310 B-1, Appendix A; CP_313 §4). [DR-1.0.1 #314] T-5.3's
# real panel actions: the target panel's chain, QUICK's box and the walk's aid (CP_314 §4).
# [DR-1.0.1 #321] T-7.3's real parley handlers past combat_negotiate in DR-15 (CP_321 D-7).
sjport_add_scratch_test(deck.round deck_round SOURCES deck/test_round.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.round PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_round_exits deck/test_round.c)
sjport_target_defaults(test_deck_round_exits)
target_compile_definitions(test_deck_round_exits PRIVATE DECK_ROUND_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_round_exits\"")
target_link_libraries(test_deck_round_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_round_exit case)
    add_test(NAME deck.round_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_round_exits>"
            "-DARGS=--filter=round_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.round_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# [DR-1.0.1 #326] The rows' texts joined with $<SEMICOLON>: a plain ";" split them through ARGN.
sjport_add_deck_round_exit(DRX_1_wis_21
    "-DSTDERR_HAS=DRX-1 ok$<SEMICOLON>Internal error: crew_file_round_update." "-DSTDERR_LACKS=returned")
sjport_add_deck_round_exit(DRX_2_defend_name
    "-DSTDERR_HAS=DRX-2 ok$<SEMICOLON>Internal error: combat_main_button." "-DSTDERR_LACKS=returned")
sjport_add_deck_round_exit(DRX_3_guard_name
    "-DSTDERR_HAS=DRX-3 ok$<SEMICOLON>Internal error: combat_main_button." "-DSTDERR_LACKS=returned")
sjport_add_deck_round_exit(DRX_4_guard_figure_20
    "-DSTDERR_HAS=DRX-4 ok$<SEMICOLON>Internal error: combat_main_button." "-DSTDERR_LACKS=returned")
sjport_add_deck_round_exit(DRX_5_cell_minus_13
    "-DSTDERR_HAS=DRX-5 ok$<SEMICOLON>Internal error: combat_disengage_roll." "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #312] game/deck's targeting (TA-1.0.1.10 §4.1, §4.2, §4.7, §4.11, §8, AD-4, AD-12,
# AD-13; GD-1.0.1 PD-64; coding plan CP_312 §4): deck.target runs T-5.1's twenty-five on a level,
# crew files, the target panel's buttons (TARGET.BTN's ten and two more of its group) and local
# states of its own, in virtual time with combat_tick_handler, the keys, clicks and the boxes'
# answers put as timed ring records, linking engine/events for the boxes' events as deck.round; the
# cases that end the process are DECK_TARGET_EXITS's, each one CTest deck.target_<case>.
# [DR-1.0.1 #316] T-6.1 extended it at the line of sight, the search, the choice and the report
# on real lines, with a synthetic SPELLANM.LIB and a tick observer (CP_312 Appendix A; CP_316 §4).
sjport_add_scratch_test(deck.target deck_target SOURCES deck/test_target.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.target PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_target_exits deck/test_target.c)
sjport_target_defaults(test_deck_target_exits)
target_compile_definitions(test_deck_target_exits PRIVATE DECK_TARGET_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_target_exits\"")
target_link_libraries(test_deck_target_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_target_exit case)
    add_test(NAME deck.target_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_target_exits>"
            "-DARGS=--filter=target_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.target_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# [DR-1.0.1 #326] The rows' texts joined with $<SEMICOLON>: a plain ";" split them through ARGN.
sjport_add_deck_target_exit(TGX_1_step_s_row_12
    "-DSTDERR_HAS=TGX-1 ok$<SEMICOLON>Internal error: target_step_ok_s." "-DSTDERR_LACKS=returned")
sjport_add_deck_target_exit(TGX_2_sight_width_0
    "-DSTDERR_HAS=TGX-2 ok$<SEMICOLON>Internal error: combat_line_of_sight." "-DSTDERR_LACKS=returned")
sjport_add_deck_target_exit(TGX_3_click_width_0
    "-DSTDERR_HAS=TGX-3 ok$<SEMICOLON>Internal error: target_click_to_cell." "-DSTDERR_LACKS=returned")
sjport_add_deck_target_exit(TGX_4_race_7
    "-DSTDERR_HAS=TGX-4 ok$<SEMICOLON>Internal error: target_info_draw." "-DSTDERR_LACKS=returned")
sjport_add_deck_target_exit(TGX_5_panel_name
    "-DSTDERR_HAS=TGX-5 ok$<SEMICOLON>Internal error: target_info_draw." "-DSTDERR_LACKS=returned")
sjport_add_deck_target_exit(TGX_6_attacker_name
    "-DSTDERR_HAS=TGX-6 ok$<SEMICOLON>Internal error: attack_result_report." "-DSTDERR_LACKS=returned")
sjport_add_deck_target_exit(TGX_7_target_name
    "-DSTDERR_HAS=TGX-7 ok$<SEMICOLON>Internal error: attack_result_report." "-DSTDERR_LACKS=returned")
sjport_add_deck_target_exit(TGX_8_order_pos_20
    "-DSTDERR_HAS=TGX-8 ok$<SEMICOLON>Internal error: target_figure_at." "-DSTDERR_LACKS=returned")
sjport_add_deck_target_exit(TGX_9_figure_20
    "-DSTDERR_HAS=TGX-9 ok$<SEMICOLON>Internal error: target_figure_present." "-DSTDERR_LACKS=returned")
sjport_add_deck_target_exit(TGX_10_search_figure_20
    "-DSTDERR_HAS=TGX-10 ok$<SEMICOLON>Internal error: target_search." "-DSTDERR_LACKS=returned")
sjport_add_deck_target_exit(TGX_11_search_row_minus_1
    "-DSTDERR_HAS=TGX-11 ok$<SEMICOLON>Internal error: target_search." "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #313] game/deck's weapon, defence, conditions and map effects (TA-1.0.1.10 §4.1, §4.7,
# §4.11, §8, AD-4, AD-12; coding plan CP_313 §4): deck.items runs T-5.2's twelve of OVL15 on
# deck.round's scene, a scratch ITEMS.ITM and local states of its own, in virtual time with
# combat_tick_handler, the boxes' answers put as timed ring records, linking engine/events for the
# boxes' events as deck.round; the cases that end the process are DECK_ITEMS_EXITS's, each one CTest
# deck.items_<case>.
sjport_add_scratch_test(deck.items deck_items SOURCES deck/test_items.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.items PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_items_exits deck/test_items.c)
sjport_target_defaults(test_deck_items_exits)
target_compile_definitions(test_deck_items_exits PRIVATE DECK_ITEMS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_items_exits\"")
target_link_libraries(test_deck_items_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_items_exit case)
    add_test(NAME deck.items_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_items_exits>"
            "-DARGS=--filter=items_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.items_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# [DR-1.0.1 #326] The rows' texts joined with $<SEMICOLON>: a plain ";" split them through ARGN.
sjport_add_deck_items_exit(ITX_1_grow_fails
    "-DSTDERR_HAS=ITX-1 ok$<SEMICOLON>Error code 1074." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_2_add_full
    "-DSTDERR_HAS=ITX-2 ok$<SEMICOLON>Internal error: combat_effect_add." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_3_add_size
    "-DSTDERR_HAS=ITX-3 ok$<SEMICOLON>Internal error: combat_effect_add." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_4_at_count
    "-DSTDERR_HAS=ITX-4 ok$<SEMICOLON>Internal error: combat_effect_at." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_5_remove_null
    "-DSTDERR_HAS=ITX-5 ok$<SEMICOLON>Internal error: combat_effect_remove." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_6_no_members
    "-DSTDERR_HAS=ITX-6 ok$<SEMICOLON>Internal error: figure_target_member." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_7_lists_null
    "-DSTDERR_HAS=ITX-7 ok$<SEMICOLON>Internal error: combat_weapon_get." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_8_first_count
    "-DSTDERR_HAS=ITX-8 ok$<SEMICOLON>Internal error: combat_weapon_get." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_9_attack_count
    "-DSTDERR_HAS=ITX-9 ok$<SEMICOLON>Internal error: combat_weapon_get." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_10_claw_slot
    "-DSTDERR_HAS=ITX-10 ok$<SEMICOLON>Internal error: natural_attack_item." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_11_defend_pos
    "-DSTDERR_HAS=ITX-11 ok$<SEMICOLON>Internal error: combat_defend." "-DSTDERR_LACKS=returned")
sjport_add_deck_items_exit(ITX_12_defend_figure
    "-DSTDERR_HAS=ITX-12 ok$<SEMICOLON>Internal error: combat_defend." "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #313] game/deck's strength bonuses, level drain and hit roll (TA-1.0.1.10 §4.1, §4.7,
# §4.11, §8, AD-4, AD-12; GD-1.0.1 PD-30, PD-31; coding plan CP_313 §4): deck.attack runs T-5.2's
# four of OVL21 on deck.round's scene from fixed seeds, linking engine/events as deck.round; the
# cases that end the process are DECK_ATTACK_EXITS's, each one CTest deck.attack_<case>. T-5.3 may
# extend it at char_save_number (CP_313 Appendix A). [DR-1.0.1 #314] It did: AR-1, AR-2 and AT-14's
# stream on the real saves (CP_314 §4).
sjport_add_scratch_test(deck.attack deck_attack SOURCES deck/test_attack.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.attack PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_attack_exits deck/test_attack.c)
sjport_target_defaults(test_deck_attack_exits)
target_compile_definitions(test_deck_attack_exits PRIVATE DECK_ATTACK_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_attack_exits\"")
target_link_libraries(test_deck_attack_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_attack_exit case)
    add_test(NAME deck.attack_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_attack_exits>"
            "-DARGS=--filter=attack_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.attack_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# [DR-1.0.1 #326] The rows' texts joined with $<SEMICOLON>: a plain ";" split them through ARGN.
sjport_add_deck_attack_exit(ATX_1_hit_str_26
    "-DSTDERR_HAS=ATX-1 ok$<SEMICOLON>Internal error: str_hit_bonus." "-DSTDERR_LACKS=returned")
sjport_add_deck_attack_exit(ATX_2_damage_str_26
    "-DSTDERR_HAS=ATX-2 ok$<SEMICOLON>Internal error: str_damage_bonus." "-DSTDERR_LACKS=returned")
sjport_add_deck_attack_exit(ATX_3_drain_con_21
    "-DSTDERR_HAS=ATX-3 ok$<SEMICOLON>Internal error: char_level_drain." "-DSTDERR_LACKS=returned")
sjport_add_deck_attack_exit(ATX_4_drain_level_13
    "-DSTDERR_HAS=ATX-4 ok$<SEMICOLON>Internal error: char_level_drain." "-DSTDERR_LACKS=returned")
sjport_add_deck_attack_exit(ATX_5_drain_name
    "-DSTDERR_HAS=ATX-5 ok$<SEMICOLON>Internal error: char_level_drain." "-DSTDERR_LACKS=returned")
sjport_add_deck_attack_exit(ATX_6_slot_3
    "-DSTDERR_HAS=ATX-6 ok$<SEMICOLON>Internal error: attack_resolve." "-DSTDERR_LACKS=returned")
sjport_add_deck_attack_exit(ATX_7_weaker_name
    "-DSTDERR_HAS=ATX-7 ok$<SEMICOLON>Internal error: attack_resolve." "-DSTDERR_LACKS=returned")
sjport_add_deck_attack_exit(ATX_8_bounce_name
    "-DSTDERR_HAS=ATX-8 ok$<SEMICOLON>Internal error: attack_resolve." "-DSTDERR_LACKS=returned")
sjport_add_deck_attack_exit(ATX_9_order_pos
    "-DSTDERR_HAS=ATX-9 ok$<SEMICOLON>Internal error: attack_resolve." "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #314] game/deck's other actions and saves (TA-1.0.1.10 §4.1, §4.2, §4.6, §4.7, §4.11,
# §8, AD-4, AD-9, AD-12, AD-13, AD-18; GD-1.0.1 PD-27, PD-39, PD-58, PD-59, PD-89, PD-90; coding plan
# CP_314 §4): deck.actions runs T-5.3's ten of OVL10 on deck.round's scene, the target panel's
# buttons, SHOWC.BTN and ITMLOOK.BTN, a scratch ITEMS.ITM and DEFAULT.PIM, in virtual time with
# combat_tick_handler, the keys and the boxes' answers put as timed ring records, linking
# engine/events for the boxes' events as deck.round; the cases that end the process are
# DECK_ACTIONS_EXITS's, each one CTest deck.actions_<case>.
sjport_add_scratch_test(deck.actions deck_actions SOURCES deck/test_actions.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.actions PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_actions_exits deck/test_actions.c)
sjport_target_defaults(test_deck_actions_exits)
target_compile_definitions(test_deck_actions_exits PRIVATE DECK_ACTIONS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_actions_exits\"")
target_link_libraries(test_deck_actions_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_deck_actions_exit case)
    add_test(NAME deck.actions_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_actions_exits>"
            "-DARGS=--filter=actions_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(deck.actions_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# [DR-1.0.1 #326] Each row's texts joined with $<SEMICOLON>: a plain ";" split them through ARGN and
# only the marker was checked. ACX-6 and ACX-14 reach the guard of the function that reads the
# same name first (attack_resolve's bounce text, target_info_draw's panel).
sjport_add_deck_actions_exit(ACX_1_attack_count_4
    "-DSTDERR_HAS=ACX-1 ok$<SEMICOLON>Internal error: combat_attack_member." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_2_slowed_name
    "-DSTDERR_HAS=ACX-2 ok$<SEMICOLON>Internal error: combat_attack_member." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_3_blast_name
    "-DSTDERR_HAS=ACX-3 ok$<SEMICOLON>Internal error: combat_attack_member." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_4_paralysed_name
    "-DSTDERR_HAS=ACX-4 ok$<SEMICOLON>Internal error: combat_attack_member." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_5_attack_order_pos
    "-DSTDERR_HAS=ACX-5 ok$<SEMICOLON>Internal error: combat_attack." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_6_killed_name
    "-DSTDERR_HAS=ACX-6 ok$<SEMICOLON>Internal error: attack_resolve." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_7_turn_index_211
    "-DSTDERR_HAS=ACX-7 ok$<SEMICOLON>Internal error: turn_undead." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_8_turn_order_pos
    "-DSTDERR_HAS=ACX-8 ok$<SEMICOLON>Internal error: turn_undead." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_9_lay_order_pos
    "-DSTDERR_HAS=ACX-9 ok$<SEMICOLON>Internal error: combat_heal." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_10_base_category_5
    "-DSTDERR_HAS=ACX-10 ok$<SEMICOLON>Internal error: save_number_base." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_11_base_category_minus_1
    "-DSTDERR_HAS=ACX-11 ok$<SEMICOLON>Internal error: save_number_base." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_12_base_group_4
    "-DSTDERR_HAS=ACX-12 ok$<SEMICOLON>Internal error: save_number_base." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_13_save_category_5
    "-DSTDERR_HAS=ACX-13 ok$<SEMICOLON>Internal error: save_number_base." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_14_quick_name
    "-DSTDERR_HAS=ACX-14 ok$<SEMICOLON>Internal error: target_info_draw."
    "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_15_view_no_pim
    "-DSTDERR_HAS=ACX-15 ok$<SEMICOLON>Error code 879." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_16_view_lists_null
    "-DSTDERR_HAS=ACX-16 ok$<SEMICOLON>Internal error: combat_view_control." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_17_view_order_pos
    "-DSTDERR_HAS=ACX-17 ok$<SEMICOLON>Internal error: combat_view_control." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_18_fails_name
    "-DSTDERR_HAS=ACX-18 ok$<SEMICOLON>Internal error: item_use." "-DSTDERR_LACKS=returned")
sjport_add_deck_actions_exit(ACX_19_fails_generic
    "-DSTDERR_HAS=ACX-19 ok$<SEMICOLON>Internal error: item_use." "-DSTDERR_LACKS=returned")
# [DR-1.0.1 #317] ACX-20 dropped: the real chooser never returns 0 without a slot (CP_317 R-4).
# [DR-1.0.1 #326] Texts joined.
sjport_add_deck_actions_exit(ACX_21_use_order_pos
    "-DSTDERR_HAS=ACX-21 ok$<SEMICOLON>Internal error: item_use." "-DSTDERR_LACKS=returned")

# [DR-1.0.1 #316] game/deck's figures, lines, bolts, cones and explosions (TA-1.0.1.10 §4.1, §4.2,
# §4.8, §4.11, §8, AD-4, AD-11, AD-12, AD-13, AD-19; GD-1.0.1 RL-6, PD-15, PD-90, PD-91; coding plan
# CP_316 §4): deck.lines runs the 16-bit line stepper against its model; deck.figures runs OVL07,
# OVL19, OVL22 and OVL23 on deck.actions' scene cut down, with a synthetic SPELLANM.LIB and
# ICESTRM.MSH, in virtual time with a tick observer in combat_tick_handler's place, linking
# engine/events for the boxes' events as deck.round; the cases that end the process are
# DECK_FIGURES_EXITS's, each one CTest deck.figures_<case>.
sjport_add_test(NAME deck.lines SOURCES deck/test_lines.c LINKS ${proc_switch_links})
sjport_add_scratch_test(deck.figures deck_figures SOURCES deck/test_figures.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.figures PROPERTIES
    TIMEOUT 300
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_figures_exits deck/test_figures.c)
sjport_target_defaults(test_deck_figures_exits)
target_compile_definitions(test_deck_figures_exits PRIVATE DECK_FIGURES_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_figures_exits\"")
target_link_libraries(test_deck_figures_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_deck_figures_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME deck.figures_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_figures_exits>"
            "-DARGS=--filter=figures_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(deck.figures_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_deck_figures_exit(FGX_1_add_null "Error code 400.")
sjport_add_deck_figures_exit(FGX_2_remove_null "Error code 435.")
sjport_add_deck_figures_exit(FGX_3_healed_name "Internal error: figure_hp_adjust.")
sjport_add_deck_figures_exit(FGX_4_unaffected_name "Internal error: figure_hp_adjust.")
sjport_add_deck_figures_exit(FGX_5_killed_name "Internal error: figure_hp_adjust.")
sjport_add_deck_figures_exit(FGX_6_damaged_name "Internal error: figure_hp_adjust.")
sjport_add_deck_figures_exit(FGX_7_projectile_width_0 "Internal error: projectile_anim_play.")
sjport_add_deck_figures_exit(FGX_8_segment_width_0 "Internal error: lightning_segment_draw.")
sjport_add_deck_figures_exit(FGX_9_bolt_width_0 "Internal error: lightning_bolt.")
sjport_add_deck_figures_exit(FGX_10_bolt_boxed "Internal error: lightning_bolt.")
sjport_add_deck_figures_exit(FGX_11_bolt_corner "Internal error: lightning_bolt.")
sjport_add_deck_figures_exit(FGX_12_bounce_side "Internal error: lightning_bounce.")
sjport_add_deck_figures_exit(FGX_13_spacing_0 "Internal error: explosion_draw.")
sjport_add_deck_figures_exit(FGX_14_ring_k_0 "Internal error: explosion_draw.")
sjport_add_deck_figures_exit(FGX_15_blast_step_0 "Internal error: explosion_anim_play.")
sjport_add_deck_figures_exit(FGX_16_blast_width_0 "Internal error: explosion_anim_play.")
sjport_add_deck_figures_exit(FGX_17_trail_width_0 "Internal error: cone_trail_draw.")
sjport_add_deck_figures_exit(FGX_18_cone_width_0 "Internal error: cone_of_cold.")
sjport_add_deck_figures_exit(FGX_19_cone_alloc "Error code 111.")
sjport_add_deck_figures_exit(FGX_20_cone_no_icestrm "Cannot read the game file ICESTRM.MSH.")
sjport_add_deck_figures_exit(FGX_21_cone_list_full "Internal error: cone_of_cold.")
sjport_add_deck_figures_exit(FGX_22_cone_cell "Internal error: cone_of_cold.")

# [DR-1.0.1 #317] game/deck's effects, choosers and casting (TA-1.0.1.10 §4.1, §4.2, §4.7, §4.8,
# §4.11, AD-4, AD-9, AD-12, AD-19, AD-20; GD-1.0.1 PD-17, PD-28, PD-29, PD-39, PD-59, PD-63; coding
# plan CP_317 §4): deck.effects runs OVL09's spell_effect_apply and OVL18's item_effects_apply,
# deck.cast OVL13's choosers and OVL17's spell_read, spiritual_hammer_strike and combat_cast_spell,
# each on deck.actions' scene with synthetic SPELLANM.LIB, ICESTRM, FIREBALL and PRAYSTRM.MSH,
# scratch MUSPELL.ITM and CLERICSP.ITM, ITEMGET.BTN and SPELLGET.BTN and the spell lists, in virtual
# time with a tick observer, linking engine/events for the boxes' events; the cases that end the
# process are DECK_EFFECTS_EXITS's and DECK_CAST_EXITS's, each one CTest.
foreach(suite effects cast)
    string(TOUPPER "${suite}" suite_upper)
    sjport_add_scratch_test(deck.${suite} deck_${suite} SOURCES deck/test_${suite}.c
        LINKS ${proc_switch_links} sj_engine_events)
    set_tests_properties(deck.${suite} PROPERTIES
        TIMEOUT 300
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
    add_executable(test_deck_${suite}_exits deck/test_${suite}.c)
    sjport_target_defaults(test_deck_${suite}_exits)
    target_compile_definitions(test_deck_${suite}_exits PRIVATE DECK_${suite_upper}_EXITS
        "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_${suite}_exits\"")
    target_link_libraries(test_deck_${suite}_exits PRIVATE utest ${proc_switch_links}
        sj_engine_events)
endforeach()
# One case of an exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_deck_spell_exit suite case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME deck.${suite}_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_${suite}_exits>"
            "-DARGS=--filter=${suite}_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(deck.${suite}_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_deck_spell_exit(effects EFX_1_cure_light_count_0 "Internal error: item_effects_apply.")
sjport_add_deck_spell_exit(effects EFX_2_cure_serious_count_0 "Internal error: item_effects_apply.")
sjport_add_deck_spell_exit(effects EFX_3_cure_critical_count_0 "Internal error: item_effects_apply.")
sjport_add_deck_spell_exit(effects EFX_4_potion_count_0 "Internal error: item_effects_apply.")
sjport_add_deck_spell_exit(effects EFX_5_cause_light_count_0 "Internal error: item_effects_apply.")
sjport_add_deck_spell_exit(effects EFX_6_cause_serious_count_0 "Internal error: item_effects_apply.")
sjport_add_deck_spell_exit(effects EFX_7_cause_critical_count_0 "Internal error: item_effects_apply.")
sjport_add_deck_spell_exit(effects EFX_8_charm_target_null "Internal error: spell_effect_apply.")
sjport_add_deck_spell_exit(effects EFX_9_haste_figure_null "Internal error: item_effects_apply.")
# [DR-1.0.1 #326] The mutation audit's NULL guards.
sjport_add_deck_spell_exit(effects EFX_10_confusion_figure_null "Internal error: item_effects_apply.")
sjport_add_deck_spell_exit(effects EFX_11_fear_target_null "Internal error: item_effects_apply.")
sjport_add_deck_spell_exit(effects EFX_12_sleep_figure_null "Internal error: spell_effect_apply.")
sjport_add_deck_spell_exit(effects EFX_13_prot_missiles_figure_null
    "Internal error: spell_effect_apply.")
sjport_add_deck_spell_exit(cast CHX_1_use_itm_alloc "Internal error: combat_item_choose.")

# [DR-1.0.1 #319] game/deck's computer movement (TA-1.0.1.10 §4.1, §4.2, §4.9, §4.11, AD-12, AD-21;
# GD-1.0.1 PD-33, PD-92, PD-93; coding plan CP_319 §4, D-12): deck.ai_move runs OVL26's goals,
# paths, steps, facing and casting on a 40 x 40 or 16 x 16 level of exactly its cells (so that
# AddressSanitizer sees a read outside it) with deck.target's synthetic SPELLANM.LIB and a
# PRAYSTRM.MSH, in virtual time with a tick observer; the cases that end the process are
# DECK_AI_MOVE_EXITS's, each one CTest deck.ai_move_<case>.
sjport_add_scratch_test(deck.ai_move deck_ai_move SOURCES deck/test_ai_move.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.ai_move PROPERTIES
    TIMEOUT 300
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_ai_move_exits deck/test_ai_move.c)
sjport_target_defaults(test_deck_ai_move_exits)
target_compile_definitions(test_deck_ai_move_exits PRIVATE DECK_AI_MOVE_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_ai_move_exits\"")
target_link_libraries(test_deck_ai_move_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_deck_ai_move_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME deck.ai_move_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_ai_move_exits>"
            "-DARGS=--filter=ai_move_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(deck.ai_move_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_deck_ai_move_exit(AMX_1_scatter_side_0 "Internal error: ai_goal_scatter.")
sjport_add_deck_ai_move_exit(AMX_2_scatter_side_5 "Internal error: ai_goal_scatter.")
sjport_add_deck_ai_move_exit(AMX_3_cleric_38 "Internal error: ai_spell_cast.")
sjport_add_deck_ai_move_exit(AMX_4_mage_70 "Internal error: ai_spell_cast.")
sjport_add_deck_ai_move_exit(AMX_5_index_minus_1 "Internal error: ai_spell_cast.")
sjport_add_deck_ai_move_exit(AMX_6_active_name "Internal error: ai_spell_cast.")
sjport_add_deck_ai_move_exit(AMX_7_spell_name "Internal error: ai_spell_cast.")
sjport_add_deck_ai_move_exit(AMX_8_path_code_8 "Error code 93.")

# [DR-1.0.1 #320] game/deck's computer choice, action and turn (TA-1.0.1.10 §4.1, §4.2, §4.9,
# §4.11, AD-10, AD-12, AD-21, AD-22; GD-1.0.1 RL-5, RL-6, PD-15, PD-18, PD-92; coding plan CP_320
# §4, D-12): deck.ai runs OVL24's weapon and spell choice, the decision, the action and the turn's
# states on deck.ai_move's 40 x 40 level with a scratch ITEMS.ITM, MUSPELL.ITM and CLERICSP.ITM and
# the item blocks, in virtual time with a tick observer and on pinned counters; the cases that end
# the process are DECK_AI_EXITS's, each one CTest deck.ai_<case>.
sjport_add_scratch_test(deck.ai deck_ai SOURCES deck/test_ai.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.ai PROPERTIES
    TIMEOUT 300
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_ai_exits deck/test_ai.c)
sjport_target_defaults(test_deck_ai_exits)
target_compile_definitions(test_deck_ai_exits PRIVATE DECK_AI_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/deck_ai_exits\"")
target_link_libraries(test_deck_ai_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_deck_ai_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME deck.ai_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_ai_exits>"
            "-DARGS=--filter=ai_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(deck.ai_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_deck_ai_exit(AIX_1_attack_count_4 "Internal error: ai_weapon_choose.")
sjport_add_deck_ai_exit(AIX_2_enemy_items_null "Internal error: ai_weapon_choose.")
sjport_add_deck_ai_exit(AIX_3_first_at_count "Internal error: ai_weapon_choose.")
sjport_add_deck_ai_exit(AIX_4_cloud_name "Internal error: ai_turn.")
sjport_add_deck_ai_exit(AIX_5_flee_name "Internal error: ai_turn.")
sjport_add_deck_ai_exit(AIX_6_state_7 "Error code 819.")
sjport_add_deck_ai_exit(AIX_7_order_pos "Internal error: ai_action_run.")
sjport_add_deck_ai_exit(AIX_8_effects_null "Internal error: combat_effect_at.")

# [DR-1.0.1 #321] game/deck's parley (TA-1.0.1.10 §4.1, §4.2, §4.10, §4.11, §8, AD-4, AD-12, AD-13;
# GD-1.0.1 RL-1, RL-8, PD-16, AC-30, §13; coding plan CP_321 §4, D-9): deck.parley runs OVL20's five
# handlers on fixed streams with each box answered by a timed key, in virtual time with a time
# observer, and combat_strength_ratio on local states, with no files, linking engine/events for the
# message boxes' events; the cases that end the process are DECK_PARLEY_EXITS's, each one CTest
# deck.parley_<case>.
sjport_add_test(NAME deck.parley SOURCES deck/test_parley.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(deck.parley PROPERTIES
    TIMEOUT 300
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_deck_parley_exits deck/test_parley.c)
sjport_target_defaults(test_deck_parley_exits)
target_compile_definitions(test_deck_parley_exits PRIVATE DECK_PARLEY_EXITS)
target_link_libraries(test_deck_parley_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_deck_parley_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME deck.parley_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_deck_parley_exits>"
            "-DARGS=--filter=parley_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(deck.parley_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_deck_parley_exit(PX_1_ratio_8192_by_minus_1 "Internal error: combat_strength_ratio.")
sjport_add_deck_parley_exit(PX_2_ratio_minus_1_by_24576 "Internal error: combat_strength_ratio.")

# [DR-1.0.1 #221] game/space's captain's log (TA-1.0.1.8 §4.5, §8, AD-6, AD-17; coding plan CP_221
# §4): space.caplog runs caplog_date_text, caplog_entry_begin, caplog_append, caplog_entry_end and
# caplog_encounter_summary on a World and a PARTY of their own, each case on a current game of its
# own in its scratch folder (CAPLOG.LOG) and the hand-off store (CAPLOG.TMP). It links
# proc.switch's list for the headers' modules and engine/events for the log's events. The fatal
# paths show a box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run
# without it. The cases that end the process are a second build of the same source with
# SPACE_CAPLOG_EXITS and its own scratch folder, each case one CTest space.caplog_<case> through
# expect_exit.cmake; each writes its marker "<ID> ok" before its fatal call and "returned" after
# it.
sjport_add_scratch_test(space.caplog space_caplog SOURCES space/test_caplog.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.caplog PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_caplog_exits space/test_caplog.c)
sjport_target_defaults(test_space_caplog_exits)
target_compile_definitions(test_space_caplog_exits PRIVATE SPACE_CAPLOG_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_caplog_exits\"")
target_link_libraries(test_space_caplog_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_caplog_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.caplog_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_caplog_exits>"
            "-DARGS=--filter=caplog_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.caplog_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_caplog_exit(X_1_day_minus_1 "Internal error: caplog_date_text.")
sjport_add_caplog_exit(X_2_day_366 "Internal error: caplog_date_text.")
sjport_add_caplog_exit(X_3_log_folder "Error code 280.")
sjport_add_caplog_exit(X_4_ship_max_0 "Internal error: caplog_encounter_summary.")
sjport_add_caplog_exit(X_5_enemy_max_0 "Internal error: caplog_encounter_summary.")

# [DR-1.0.1 #223] game/space's enemy rolls (TA-1.0.1.8 §4.3, §4.4, §8, AD-4, AD-17; coding plan
# CP_223 §4): space.enemy runs enemy_personality_roll, enemy_ship_roll, enemy_helm_roll,
# enemy_ship_options_roll, enemy_cargo_add and enemy_cargo_generate on a World, scene state, SHIP
# and stream of their own, each case on an installation with a synthetic CARGO.CRG and a current
# game (OP.CRG) of its own in its scratch folder; its SB-1 reads SJPORT_GAME_DIR's CARGO.CRG and
# skips without it. It links proc.switch's list for the headers' modules. The fatal paths show a
# box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The
# cases that end the process are a second build of the same source with SPACE_ENEMY_EXITS and its
# own scratch folder, each case one CTest space.enemy_X_<n>_<case> through expect_exit.cmake; each
# writes its marker "<ID> ok" before its fatal call and "returned" after it.
sjport_add_scratch_test(space.enemy space_enemy SOURCES space/test_enemy.c
    LINKS ${proc_switch_links})
set_tests_properties(space.enemy PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_enemy_exits space/test_enemy.c)
sjport_target_defaults(test_space_enemy_exits)
target_compile_definitions(test_space_enemy_exits PRIVATE SPACE_ENEMY_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_enemy_exits\"")
target_link_libraries(test_space_enemy_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_enemy_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.enemy_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_enemy_exits>"
            "-DARGS=--filter=enemy_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.enemy_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_enemy_exit(X_1_walk_9 "Internal error: enemy_personality_roll.")
sjport_add_enemy_exit(X_2_ship_12 "Internal error: enemy_ship_roll.")
sjport_add_enemy_exit(X_3_ship_minus_1 "Internal error: enemy_ship_roll.")
sjport_add_enemy_exit(X_4_add_count_0 "Internal error: enemy_cargo_add.")
sjport_add_enemy_exit(X_5_add_market_6 "Internal error: enemy_cargo_add.")
sjport_add_enemy_exit(X_6_generate_12 "Internal error: enemy_cargo_generate.")
sjport_add_enemy_exit(X_7_generate_minus_1 "Internal error: enemy_cargo_generate.")
sjport_add_enemy_exit(X_8_folder_cargo "Error code 148.")
sjport_add_enemy_exit(X_9_folder_empty "Error code 227.")

# [DR-1.0.1 #224] game/space's enemy crew (TA-1.0.1.8 §4.3, §8, AD-4, AD-8, AD-17; coding plan
# CP_224 §4): space.enemy_crew runs enemy_crew_generate and its six crew builders on a World and a
# stream of their own, each case on an installation with a synthetic MINENC.MNC and MONSTERS.CHR
# and a current game (OPCREW.CRW) of its own in its scratch folder; its SB-1 reads
# SJPORT_GAME_DIR's MINENC.MNC and MONSTERS.CHR and skips without them. It links proc.switch's list
# for the headers' modules. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and
# the test's main refuses to run without it; its timeout leaves room for the model's seed searches
# and 144-member crews on a loaded machine. The cases that end the process are a second build of the
# same source with SPACE_ENEMY_CREW_EXITS and its own scratch folder, each case one CTest
# space.enemy_crew_X_<n>_<case> through expect_exit.cmake; each writes its marker "<ID> ok" before
# its fatal call and "returned" after it.
sjport_add_scratch_test(space.enemy_crew space_enemy_crew SOURCES space/test_enemy_crew.c
    LINKS ${proc_switch_links})
set_tests_properties(space.enemy_crew PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_enemy_crew_exits space/test_enemy_crew.c)
sjport_target_defaults(test_space_enemy_crew_exits)
target_compile_definitions(test_space_enemy_crew_exits PRIVATE SPACE_ENEMY_CREW_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_enemy_crew_exits\"")
target_link_libraries(test_space_enemy_crew_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_enemy_crew_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.enemy_crew_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_enemy_crew_exits>"
            "-DARGS=--filter=enemy_crew_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.enemy_crew_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_enemy_crew_exit(X_1_opcrew_folder "Error code 487.")
sjport_add_enemy_crew_exit(X_2_kind_13 "Error code 615.")
sjport_add_enemy_crew_exit(X_3_kind_30 "Internal error: enemy_crew_generate.")
sjport_add_enemy_crew_exit(X_4_count_0 "Internal error: enemy_crew_generate.")
sjport_add_enemy_crew_exit(X_5_no_mnc "Cannot read the game file MINENC.MNC.")
sjport_add_enemy_crew_exit(X_6_humans_145 "Internal error: enemy_crew_humans.")
sjport_add_enemy_crew_exit(X_7_humanoids_145 "Internal error: enemy_crew_humanoids.")
sjport_add_enemy_crew_exit(X_8_lizardmen_145 "Internal error: enemy_crew_lizardmen.")
sjport_add_enemy_crew_exit(X_9_illithids_145 "Internal error: enemy_crew_illithids.")
sjport_add_enemy_crew_exit(X_10_neogi_145 "Internal error: enemy_crew_neogi.")
sjport_add_enemy_crew_exit(X_11_undead_145 "Internal error: enemy_crew_undead.")

# [DR-1.0.1 #225] game/space's encounter start (TA-1.0.1.8 §4.1, §4.3, §4.4, §8, AD-4, AD-9, AD-17,
# AD-18; coding plan CP_225 §4): space.encounter runs citadel_ship_load, encounter_generate,
# combat_crew_hp_load, encounter_start and combat_panel_setup in virtual time on a synthetic
# installation and a current game of its own in its scratch folder (CAPLOG.TMP in the hand-off
# store); its RL5-1 and SB-1 read SJPORT_GAME_DIR's installation and skip without it; TRC_1 and
# TRC_2 exist only under SJPORT_TRACE. It links as space.caplog (proc.switch's list for the screen
# modules, engine/events for the lines and the log's events). The fatal paths show a box, so SDL's
# dummy driver keeps it on stderr and the test's main refuses to run without it; its timeout leaves
# room for the seed searches and the two-pass rows. The cases that end the process are a second
# build of the same source with SPACE_ENCOUNTER_EXITS and its own scratch folder, each case one
# CTest space.encounter_X_<n>_<case> through expect_exit.cmake; each writes its marker "<ID> ok"
# before its fatal call and "returned" after it.
sjport_add_scratch_test(space.encounter space_encounter SOURCES space/test_encounter.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.encounter PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_encounter_exits space/test_encounter.c)
sjport_target_defaults(test_space_encounter_exits)
target_compile_definitions(test_space_encounter_exits PRIVATE SPACE_ENCOUNTER_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_encounter_exits\"")
target_link_libraries(test_space_encounter_exits PRIVATE utest ${proc_switch_links}
    sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after
# (an optional third argument: a text that must not come either).
function(sjport_add_encounter_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    set(lacks "returned")
    if(ARGC GREATER 2)
        set(lacks "returned;${ARGV2}")
    endif()
    add_test(NAME space.encounter_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_encounter_exits>"
            "-DARGS=--filter=encounter_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=${lacks}" -P "${expect_exit}")
    set_tests_properties(space.encounter_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_encounter_exit(X_1_count_111 "Internal error: combat_crew_hp_load.")
sjport_add_encounter_exit(X_2_no_crw "Error code 565.")
sjport_add_encounter_exit(X_3_crew_half_0 "Internal error: encounter_generate.")
sjport_add_encounter_exit(X_4_picture_12 "Internal error: encounter_generate.")
sjport_add_encounter_exit(X_5_enemy_picture_200 "Error code 182.")
sjport_add_encounter_exit(X_6_no_citadel "Cannot read the game file CITADEL.MSH." "Error code 100.")
sjport_add_encounter_exit(X_7_no_panel "Internal error: encounter_start.")
sjport_add_encounter_exit(X_8_own_icon "Internal error: combat_panel_setup.")
sjport_add_encounter_exit(X_9_enemy_icon "Internal error: combat_panel_setup.")
sjport_add_encounter_exit(X_10_no_radar "Cannot read the game file RADAR.MSH." "Error code 142.")
# [DR-1.0.1 #247] X-11: captain_add_item's block refused (CP_247 §4).
sjport_add_encounter_exit(X_11_add_item_block "Error code 49.")

# [DR-1.0.1 #228] game/space's helm (TA-1.0.1.8 §4.1, §4.2, §4.4, §8, AD-4, AD-17; coding plan
# CP_228 §4): space.helm runs helm_turn_right, helm_slower, helm_turn_left, helm_faster,
# helm_turn_to_course, the enemy's five, course_align_to_waypoint and jam_mode_auto_select in
# virtual time with no files; TRC_1 and TRC_2 exist only under SJPORT_TRACE and write their session
# into the test's scratch folder. It links proc.switch's list for the screen modules and
# engine/events for the printed lines. The fatal paths show a box, so SDL's dummy driver keeps it
# on stderr and the test's main refuses to run without it; its timeout leaves room for the seed
# searches. The cases that end the process are a second build of the same source with
# SPACE_HELM_EXITS, each case one CTest space.helm_X_<n>_<case> through expect_exit.cmake; each
# writes its marker "<ID> ok" before its fatal call and "returned" after it.
sjport_add_scratch_test(space.helm space_helm SOURCES space/test_helm.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.helm PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_helm_exits space/test_helm.c)
sjport_target_defaults(test_space_helm_exits)
target_compile_definitions(test_space_helm_exits PRIVATE SPACE_HELM_EXITS)
target_link_libraries(test_space_helm_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal on stderr, nothing after.
function(sjport_add_helm_exit case fatal)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.helm_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_helm_exits>"
            "-DARGS=--filter=helm_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fatal}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.helm_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_helm_exit(X_1_faster_maneuver_6 helm_faster)
sjport_add_helm_exit(X_2_slower_maneuver_6 helm_slower)
sjport_add_helm_exit(X_3_left_maneuver_6 helm_turn_left)
sjport_add_helm_exit(X_4_right_maneuver_6 helm_turn_right)
sjport_add_helm_exit(X_5_right_maneuver_ff helm_turn_right)
sjport_add_helm_exit(X_6_course_maneuver_6 helm_turn_to_course)
sjport_add_helm_exit(X_7_enemy_faster_maneuver_6 enemy_helm_faster)
sjport_add_helm_exit(X_8_enemy_slower_maneuver_6 enemy_helm_slower)
sjport_add_helm_exit(X_9_enemy_left_maneuver_6 enemy_helm_turn_left)
sjport_add_helm_exit(X_10_enemy_right_maneuver_6 enemy_helm_turn_right)
sjport_add_helm_exit(X_11_planets_9 jam_mode_auto_select)
sjport_add_helm_exit(X_12_align_leg_2 course_align_to_waypoint)
sjport_add_helm_exit(X_13_align_leg_ff course_align_to_waypoint)

# [DR-1.0.1 #229] game/space's fight step, drawers and panel (TA-1.0.1.8 §4.1, §4.4, §8, AD-4,
# AD-17, AD-18, AD-19; coding plan CP_229 §4): space.combat runs combat_tick,
# weapons_reload_update, space_pos_within, small_arms_draw, enemy_small_arms_draw and
# combat_panel_draw in virtual time; its PD_8 case reads the sandbox's icons on SJPORT_GAME_DIR
# (read at ctest time; skipped without it) and TRC_1 exists only under SJPORT_TRACE and writes its
# session into the test's scratch folder. It links proc.switch's list for the screen modules and
# engine/events. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the
# test's main refuses to run without it. The cases that end the process are a second build of the
# same source with SPACE_COMBAT_EXITS, each case one CTest space.combat_X_<n>_<case> through
# expect_exit.cmake; each writes its marker "<ID> ok" before its fatal call and "returned" after.
sjport_add_scratch_test(space.combat space_combat SOURCES space/test_combat.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.combat PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_combat_exits space/test_combat.c)
sjport_target_defaults(test_space_combat_exits)
target_compile_definitions(test_space_combat_exits PRIVATE SPACE_COMBAT_EXITS)
target_link_libraries(test_space_combat_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal on stderr, nothing after.
function(sjport_add_combat_exit case fatal)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.combat_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_combat_exits>"
            "-DARGS=--filter=combat_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fatal}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.combat_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_combat_exit(X_1_own_hull_max_0 combat_panel_draw)
sjport_add_combat_exit(X_2_enemy_hull_max_0 combat_panel_draw)
sjport_add_combat_exit(X_3_null_broken combat_panel_draw)
sjport_add_combat_exit(X_4_null_loading combat_panel_draw)
sjport_add_combat_exit(X_5_null_ready_3 combat_panel_draw)
sjport_add_combat_exit(X_6_blink_5 combat_panel_draw)
sjport_add_combat_exit(X_7_null_enemy_icon combat_panel_draw)
sjport_add_combat_exit(X_8_null_own_icon combat_panel_draw)
# [DR-1.0.1 #230] fire_weapons' small-arms hit index outside the enemy crew table (TA-1.0.1.8
# AD-17 (c); coding plan CP_230 §4 X-9, X-10).
sjport_add_combat_exit(X_9_arms_index_144 fire_weapons)
sjport_add_combat_exit(X_10_arms_index_neg fire_weapons)
# [DR-1.0.1 #231] enemy_fire_weapons' small-arms hit index outside crew_hp's 120 words (TA-1.0.1.8
# AD-17 (c); coding plan CP_231 §4 X-11, X-12).
sjport_add_combat_exit(X_11_enemy_arms_index_120 enemy_fire_weapons)
sjport_add_combat_exit(X_12_enemy_arms_index_neg enemy_fire_weapons)

# [DR-1.0.1 #231] game/space's AI (TA-1.0.1.8 §4.1, §4.4, §4.7, §8, AD-5, AD-7, AD-14, AD-17;
# coding plan CP_231 §4): space.ai runs combat_ai_update_decide on local records, combat_ai_update
# on the globals in virtual time and space_sailors_hp_store on crafted crew files in its scratch
# folder; FN_1 and FN_2 run the finale on SJPORT_GAME_DIR's installation and sandbox files (read at
# ctest time; skipped without it) and TRC_3 exists only under SJPORT_TRACE. It links proc.switch's
# list for the screen modules, persist for the finale's save and the test support, and
# engine/events for the lines and boxes. The fatal paths show a box, so SDL's dummy driver keeps it
# on stderr and the test's main refuses to run without it; its timeout leaves room for the seed
# searches and the sanitizer build. The cases that end the process are a second build of the same
# source with SPACE_AI_EXITS and its own scratch folder, each case one CTest space.ai_X_<n>_<case>
# through expect_exit.cmake; each writes its marker "<ID> ok" before its fatal call and "returned"
# after it.
sjport_add_scratch_test(space.ai space_ai SOURCES space/test_ai.c
    LINKS ${proc_switch_links} sj_persist sj_engine_events)
set_tests_properties(space.ai PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_ai_exits space/test_ai.c)
sjport_target_defaults(test_space_ai_exits)
target_compile_definitions(test_space_ai_exits PRIVATE SPACE_AI_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_ai_exits\"")
target_link_libraries(test_space_ai_exits PRIVATE utest ${proc_switch_links} sj_persist
    sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_ai_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.ai_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_ai_exits>"
            "-DARGS=--filter=ai_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.ai_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_ai_exit(X_1_count_11 "Internal error: combat_ai_update_decide.")
sjport_add_ai_exit(X_2_enemy_alive_0 "Internal error: combat_ai_update_decide.")
sjport_add_ai_exit(X_3_crew_alive_0 "Internal error: combat_ai_update.")
sjport_add_ai_exit(X_4_hull_max_0 "Internal error: combat_ai_update.")
sjport_add_ai_exit(X_5_enemy_count_145 "Internal error: combat_ai_update.")
sjport_add_ai_exit(X_6_position_11 "Internal error: combat_ai_update.")
sjport_add_ai_exit(X_7_stray_no_nul "Internal error: combat_ai_update.")
sjport_add_ai_exit(X_8_store_111 "Internal error: space_sailors_hp_store.")
sjport_add_ai_exit(X_9_no_crw "Error code 2070.")
sjport_add_ai_exit(X_10_weapon_count_11 "Internal error: combat_ai_update_decide.")

# [DR-1.0.1 #229] game/space's debris against the enemy (TA-1.0.1.8 §4.4, §8, AD-4, AD-17; coding
# plan CP_229 §4): space.collide runs enemy_debris_collide on local Worlds with no files; TRC_1_2
# exists only under SJPORT_TRACE and writes its session into the test's scratch folder. Its fatal
# shows a box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without
# it. The case that ends the process is a second build with SPACE_COLLIDE_EXITS, one CTest
# space.collide_X_<n>_<case> through expect_exit.cmake.
# [DR-1.0.1 #232] T-3.5's four (TA-1.0.1.8 §4.4, §8, AD-17, AD-21, AD-22; coding plan CP_232 §4):
# space.collide also runs ship_collision_resolve, air_mix_grappled, debris_hit_ship and
# ship_critical_damage on the globals in virtual time, CD_3's DEFAULT.CRG in its scratch folder and
# TRC_3, TRC_4 under SJPORT_TRACE; both builds link engine/events for the lines. Each exit case
# names the function whose FATAL_PORT it expects (X-1 enemy_debris_collide).
# [DR-1.0.1 #233] T-3.6's wreck (TA-1.0.1.8 §4.4, §8, AD-7, AD-17; coding plan CP_233 §4):
# space.collide also runs enemy_destroyed_update, WR_2 and WR_3 on a crafted installation and
# current game in its scratch folder; the exits build has a scratch folder of its own for X_16 and
# X_17, X_17 checked by its error code's text.
sjport_add_scratch_test(space.collide space_collide SOURCES space/test_collide.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.collide PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_collide_exits space/test_collide.c)
sjport_target_defaults(test_space_collide_exits)
# [DR-1.0.1 #233] The exits build's scratch folder: X-16's and X-17's current games (coding plan
# CP_233 §4).
target_compile_definitions(test_space_collide_exits PRIVATE SPACE_COLLIDE_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_collide_exits\"")
target_link_libraries(test_space_collide_exits PRIVATE utest ${proc_switch_links}
    sj_engine_events)
# [DR-1.0.1 #233] sjport_add_collide_exit_text: one case whose stderr holds text after the marker
# (X-17's error code); sjport_add_collide_exit names the function of its FATAL_PORT.
function(sjport_add_collide_exit_text case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.collide_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_collide_exits>"
            "-DARGS=--filter=collide_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.collide_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
function(sjport_add_collide_exit case fn)
    sjport_add_collide_exit_text(${case} "Internal error: ${fn}.")
endfunction()
sjport_add_collide_exit(X_1_max_13 enemy_debris_collide)
# [DR-1.0.1 #232] CP_232 F-7, F-9, F-12 (TA-1.0.1.8 AD-17 (b), (c), (e)).
sjport_add_collide_exit(X_2_crash_loop_121 ship_collision_resolve)
sjport_add_collide_exit(X_3_debris_12 debris_hit_ship)
sjport_add_collide_exit(X_4_half_sum_0 air_mix_grappled)
sjport_add_collide_exit(X_5_tonnage_sum_0 air_mix_grappled)
sjport_add_collide_exit(X_6_effect0_120 ship_critical_damage)
sjport_add_collide_exit(X_7_effect0_officer_10 ship_critical_damage)
sjport_add_collide_exit(X_8_effect0_enemy_144 ship_critical_damage)
sjport_add_collide_exit(X_9_effect2_120 ship_critical_damage)
sjport_add_collide_exit(X_10_effect2_enemy_144 ship_critical_damage)
sjport_add_collide_exit(X_11_walk3_10 ship_critical_damage)
sjport_add_collide_exit(X_12_walk9_10 ship_critical_damage)
sjport_add_collide_exit(X_13_unmoved_round ship_collision_resolve)
# [DR-1.0.1 #233] The wreck's (coding plan CP_233 F-9; TA-1.0.1.8 AD-17 (a), (c); GD-1.0.1 PD-53).
sjport_add_collide_exit(X_14_frame_40 enemy_destroyed_update)
sjport_add_collide_exit(X_15_image_null enemy_destroyed_update)
sjport_add_collide_exit(X_16_no_panel enemy_destroyed_update)
sjport_add_collide_exit_text(X_17_no_crw "Error code 2070.")

# [DR-1.0.1 #233] game/space's ends of a fight (TA-1.0.1.8 §4.4, §4.8, §8, AD-4, AD-7, AD-9, AD-15,
# AD-17, AD-23; coding plan CP_233 §4): space.ends runs encounter_award_captain and
# crew_hp_reload_split on local Worlds, combat_disengage, the wreck's end and board_enemy_ship up
# to its exec on the globals in virtual time, each case on a current game and a crafted
# installation of its own in its scratch folder; TRC_1 exists only under SJPORT_TRACE. It links
# proc.switch's list for the screen modules, persist for the boarding's snapshot and engine/events
# for the lines and the log's events. The fatal paths show a box, so SDL's dummy driver keeps it on
# stderr and the test's main refuses to run without it. The cases that end the process are a second
# build of the same source with SPACE_ENDS_EXITS and its own scratch folder, each case one CTest
# space.ends_X_<n>_<case> through expect_exit.cmake; each writes its marker "<ID> ok" before its
# fatal call and "returned" after it.
sjport_add_scratch_test(space.ends space_ends SOURCES space/test_ends.c
    LINKS ${proc_switch_links} sj_persist sj_engine_events)
set_tests_properties(space.ends PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_ends_exits space/test_ends.c)
sjport_target_defaults(test_space_ends_exits)
target_compile_definitions(test_space_ends_exits PRIVATE SPACE_ENDS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_ends_exits\"")
target_link_libraries(test_space_ends_exits PRIVATE utest ${proc_switch_links} sj_persist
    sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_ends_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.ends_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_ends_exits>"
            "-DARGS=--filter=ends_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.ends_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_ends_exit(X_1_reload_111 "Internal error: crew_hp_reload_split.")
sjport_add_ends_exit(X_2_reload_no_crw "Error code 788.")
sjport_add_ends_exit(X_3_board_no_crw "Error code 128.")
sjport_add_ends_exit(X_4_board_no_opcrew "Error code 2098.")
sjport_add_ends_exit(X_5_opcrew_145 "Internal error: board_enemy_ship.")
sjport_add_ends_exit(X_6_caplog_folder "Error code 556.")
# [DR-1.0.1 #339] X_7_board_exec, the exec's stub, moved to space.handoff as HX_1 (coding plan
# CP_339 D-7).
sjport_add_ends_exit(X_8_disengage_no_crw "Error code 2070.")

# [DR-1.0.1 #339] game/space's hand-offs to OTC and back (TA-1.0.1.11 §4.2, §4.3, §8, AD-3 to AD-7;
# coding plan CP_339 §4): space.handoff runs board_enemy_ship to its exec (E2) in a landing, the
# [maintenance #389] OTC step's files and apply_start_mode's branch (E3), on a crafted current game and
# panel in its scratch folder, in virtual time; its (S) cases run on SJPORT_GAME_DIR's installation
# (read at ctest time; each skipped without it). It links proc.switch's list for the screen
# modules, persist for the snapshot and engine/events for the lines and the log's events. The fatal
# paths show a box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run
# without it. The cases that end the process are a second build of the same source with
# SPACE_HANDOFF_EXITS and its own scratch folder, each case one CTest space.handoff_HX_<n>_<case>
# through expect_exit.cmake; each writes its marker "<ID> ok" before its fatal call and "returned"
# after it. HX_1 and HX_2 replace space.ends' X_7_board_exec and space.start's X_2_handoff.
sjport_add_scratch_test(space.handoff space_handoff SOURCES space/test_handoff.c
    LINKS ${proc_switch_links} sj_persist sj_engine_events)
set_tests_properties(space.handoff PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_handoff_exits space/test_handoff.c)
sjport_target_defaults(test_space_handoff_exits)
target_compile_definitions(test_space_handoff_exits PRIVATE SPACE_HANDOFF_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_handoff_exits\"")
target_link_libraries(test_space_handoff_exits PRIVATE utest ${proc_switch_links} sj_persist
    sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after;
# a case skipped without the sandbox passes.
function(sjport_add_handoff_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.handoff_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_handoff_exits>"
            "-DARGS=--filter=handoff_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.handoff_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        SKIP_REGULAR_EXPRESSION "SKIPPED:"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_handoff_exit(HX_1_snapshot_fails "Error code 77.")
sjport_add_handoff_exit(HX_2_no_snapshot "Internal error: apply_start_mode.")

# [DR-1.0.1 #340] game/space's board_result_apply and board_member_merge (TA-1.0.1.11 §4.4, §8,
# AD-6, AD-8, AD-12; coding plan CP_340 §4, D-5): space.board runs the merge on its own records and
# board_result_apply on fixed crews and a fixed stream, with BOARD.CRW in the hand-off store and the
# other files in its scratch folder's current game, in virtual time, and the chain through C10's
# board_crew_build, combat_items_write_back and crew_file_purge_dead and the snapshot's restore. It
# links proc.switch's list for the deck and screen modules, persist for the snapshot and
# engine/events. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the
# test's main refuses to run without it. The cases that end the process are a second build of the
# same source with SPACE_BOARD_EXITS and its own scratch folder, each case one CTest
# space.board_BX_<n>_<case> through expect_exit.cmake; each writes its marker "<ID> ok" before its
# fatal call and "returned" after it.
sjport_add_scratch_test(space.board space_board SOURCES space/test_board.c
    LINKS ${proc_switch_links} sj_persist sj_engine_events)
set_tests_properties(space.board PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_board_exits space/test_board.c)
sjport_target_defaults(test_space_board_exits)
target_compile_definitions(test_space_board_exits PRIVATE SPACE_BOARD_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_board_exits\"")
target_link_libraries(test_space_board_exits PRIVATE utest ${proc_switch_links} sj_persist
    sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_board_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.board_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_board_exits>"
            "-DARGS=--filter=board_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.board_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_board_exit(BX_1_no_board "Error code 44.")
sjport_add_board_exit(BX_2_no_default_crw "Error code 60.")
sjport_add_board_exit(BX_3_no_opcrew "Error code 121.")
sjport_add_board_exit(BX_4_slot_120 "Internal error: board_result_apply.")

# [DR-1.0.1 #342] game/space's loot_enemy_ship, loot_take_ship and loot_helm_offer (TA-1.0.1.11
# §4.5, §8, AD-9, AD-12, AD-13; coding plan CP_342 §4, D-7): space.loot runs the three on fixed
# [maintenance #389] ships, crews and a fixed stream in virtual time, the confirm boxes answered by its observer; the
# (S) rows need SJPORT_GAME_DIR's installation. It links
# proc.switch's list for the screen modules, persist and engine/events. The fatal paths show a box,
# so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The cases
# that end the process are a second build of the same source with SPACE_LOOT_EXITS and its own
# scratch folder, each case one CTest space.loot_LX_<n>_<case> through expect_exit.cmake; each
# writes its marker "<ID> ok" before its fatal call and "returned" after it, and a sandbox case
# without SJPORT_GAME_DIR prints "SKIPPED:" and exits 0.
sjport_add_scratch_test(space.loot space_loot SOURCES space/test_loot.c
    LINKS ${proc_switch_links} sj_persist sj_engine_events)
set_tests_properties(space.loot PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_loot_exits space/test_loot.c)
sjport_target_defaults(test_space_loot_exits)
target_compile_definitions(test_space_loot_exits PRIVATE SPACE_LOOT_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_loot_exits\"")
target_link_libraries(test_space_loot_exits PRIVATE utest ${proc_switch_links} sj_persist
    sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_loot_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.loot_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_loot_exits>"
            "-DARGS=--filter=loot_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.loot_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        SKIP_REGULAR_EXPRESSION "SKIPPED:"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_loot_exit(LX_1_our_helm_14 "Internal error: loot_helm_offer.")
sjport_add_loot_exit(LX_2_enemy_picture_12 "Internal error: loot_take_ship.")
sjport_add_loot_exit(LX_3_our_picture_12 "Internal error: loot_take_ship.")
sjport_add_loot_exit(LX_4_no_op_buffer "Internal error: loot_enemy_ship.")
sjport_add_loot_exit(LX_5_ts_weapon "Error code 912.")
sjport_add_loot_exit(LX_6_t_weapon "Error code 917.")
sjport_add_loot_exit(LX_7_no_shp "Error code 1139.")
sjport_add_loot_exit(LX_8_name_without_nul "Internal error: loot_enemy_ship.")
# [DR-1.0.1 #343] LX-9-LX-22: loot_weapons_pick, loot_cargo_pick and loot_gold_and_items (coding
# plan CP_343 §4, D-8).
sjport_add_loot_exit(LX_9_weapon_row "Error code 254.")
sjport_add_loot_exit(LX_10_none_row "Error code 266.")
sjport_add_loot_exit(LX_11_no_last_button "Internal error: loot_weapons_pick.")
sjport_add_loot_exit(LX_12_none_crg "Error code 521.")
sjport_add_loot_exit(LX_13_none_nm "Internal error: loot_cargo_pick.")
sjport_add_loot_exit(LX_14_name_without_nul "Internal error: loot_cargo_pick.")
sjport_add_loot_exit(LX_15_count_ffff "Internal error: loot_cargo_pick.")
sjport_add_loot_exit(LX_16_no_last_button "Internal error: loot_cargo_pick.")
sjport_add_loot_exit(LX_17_no_pim "Error code 818.")
sjport_add_loot_exit(LX_18_generic_without_nul "Internal error: loot_gold_and_items.")
sjport_add_loot_exit(LX_19_empty_swget "Internal error: loot_weapons_pick.")
sjport_add_loot_exit(LX_20_crg_row "Internal error: loot_cargo_pick.")
sjport_add_loot_exit(LX_21_selct "Internal error: loot_cargo_pick.")
sjport_add_loot_exit(LX_22_nm "Internal error: loot_cargo_pick.")
# [DR-1.0.1 #351] LX-23: an empty hold's marks refused.
sjport_add_loot_exit(LX_23_none_slct "Internal error: loot_cargo_pick.")
# [DR-1.0.1 #346] space.outcome (TA-1.0.1.11 §4.7, §8, AD-7, AD-12, AD-13; coding plan CP_346 §4,
# D-5): OVL08's four on fixed streams in virtual time, the boxes and pages answered by the observer;
# the (S) rows catch game_over's request in a landing and need SJPORT_GAME_DIR (skipped without
# it). No exits build: OVL08 has no fatal of its own.
sjport_add_scratch_test(space.outcome space_outcome SOURCES space/test_outcome.c
    LINKS ${proc_switch_links} sj_persist sj_engine_events)
set_tests_properties(space.outcome PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

# [DR-1.0.1 #235] game/space's button presses and rumour pick (TA-1.0.1.8 §4.1, §4.4, §4.6, §8,
# AD-4, AD-17, AD-18; coding plan CP_235 §4): space.panels runs combat_button_press and
# nspace_button_press on the globals in virtual time and rumor_pick_index on local records; TRC_1
# exists only under SJPORT_TRACE and writes its session into the test's scratch folder. It links
# proc.switch's list for the screen modules and engine/events for the lines. The fatal paths show a
# box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The
# case that ends the process is a second build of the same source with SPACE_PANELS_EXITS, one CTest
# space.panels_X_<n>_<case> through expect_exit.cmake; it writes its marker "<ID> ok" before its
# fatal call and "returned" after it.
sjport_add_scratch_test(space.panels space_panels SOURCES space/test_panels.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.panels PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_panels_exits space/test_panels.c)
sjport_target_defaults(test_space_panels_exits)
target_compile_definitions(test_space_panels_exits PRIVATE SPACE_PANELS_EXITS)
target_link_libraries(test_space_panels_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal of fn on stderr, nothing after.
function(sjport_add_panels_exit case fn)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.panels_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_panels_exits>"
            "-DARGS=--filter=panels_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fn}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.panels_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_panels_exit(X_1_tonnage_0 combat_button_press)

# [DR-1.0.1 #236] game/space's SELECT WEAPONS (TA-1.0.1.8 §4.1, §4.6, §8, AD-17, AD-18; coding plan
# CP_236 §4): space.assign runs weapons_select_dialog on the globals in virtual time with timed
# input on SJPORT_GAME_DIR (read at ctest time; each case skipped without it); TRC_1 exists only
# under SJPORT_TRACE and writes its session into the test's scratch folder. It links proc.switch's
# list for the screen modules and engine/events for the lines and boxes. The fatal paths show a
# box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The
# cases that end the process are a second build of the same source with SPACE_ASSIGN_EXITS (no
# installation), each case one CTest space.assign_X_<n>_<case> through expect_exit.cmake; each
# writes its marker "<ID> ok" before its fatal call and "returned" after it. [DR-1.0.1 #237]
# T-4.3 adds ASSIGN CREW's cases (crew_assign_draw_counts, crew_assign_dialog; CP_237 §4) and TRC_2.
sjport_add_scratch_test(space.assign space_assign SOURCES space/test_assign.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.assign PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_assign_exits space/test_assign.c)
sjport_target_defaults(test_space_assign_exits)
# [DR-1.0.1 #237] X-6 writes its installation into the exits build's scratch folder (CP_237 §3).
target_compile_definitions(test_space_assign_exits PRIVATE SPACE_ASSIGN_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_assign_exits\"")
target_link_libraries(test_space_assign_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal of fn on stderr, nothing after.
function(sjport_add_assign_exit case fn)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.assign_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_assign_exits>"
            "-DARGS=--filter=assign_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fn}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.assign_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_assign_exit(X_1_no_op_buffer weapons_select_dialog)
sjport_add_assign_exit(X_2_first_block weapons_select_dialog)
sjport_add_assign_exit(X_3_small_arms_block weapons_select_dialog)
sjport_add_assign_exit(X_4_mode_5 weapons_select_dialog)
sjport_add_assign_exit(X_5_name_31 weapons_select_dialog)
# [DR-1.0.1 #237] ASSIGN CREW's two (CP_237 §4): X-6 on a scratch installation, X-7 on
# SJPORT_GAME_DIR (without it "SKIPPED:" and exit 0).
sjport_add_assign_exit(X_6_setcrew_bare crew_assign_dialog)
set_tests_properties(space.assign_X_6_setcrew_bare PROPERTIES FIXTURES_REQUIRED test_scratch)
sjport_add_assign_exit(X_7_no_panel_at_close crew_assign_dialog)
set_tests_properties(space.assign_X_7_no_panel_at_close PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIPPED:")

# [DR-1.0.1 #238] game/space's SHIP menu (TA-1.0.1.8 §4.1, §4.6, §8, AD-17, AD-18; coding plan
# CP_238 §4): space.shipmenu runs ship_menu, ship_specs_screen, ship_specs_draw_main,
# ship_specs_draw_more, weapon_status_screen and weapon_info_show on the globals in virtual time
# with timed input on SJPORT_GAME_DIR (read at ctest time; each screen case skipped without it, the
# draw cases need no file); TRC_1 exists only under SJPORT_TRACE and writes its session into the
# test's scratch folder. It links proc.switch's list for the screen modules and engine/events for
# the boxes; the fatal paths show a box, so SDL's dummy driver keeps it on stderr. The cases that
# end the process are a second build of the same source with SPACE_SHIPMENU_EXITS, each case one
# CTest space.shipmenu_X_<n>_<case> through expect_exit.cmake: its marker "<ID> ok" before the fatal
# call and the fatal's text on stderr, "returned" lacking; X-2 and X-3 write a scratch installation,
# the sandbox's cases print "SKIPPED:" and exit 0 without SJPORT_GAME_DIR.
# [DR-1.0.1 #239] It also runs REPAIR and the cargo's helpers (coding plan CP_239 §4): current games
# and crafted installations in its scratch folder, AV-1 on SJPORT_GAME_DIR's CARGO.CRG; TRC_2 under
# SJPORT_TRACE; X-26 and X-27 are the exits build's, without places.
# [DR-1.0.1 #248] It also runs CARGO STATUS (coding plan CP_248 §4): current games in its scratch
# folder, up to 32,767 lines; TRC_3 under SJPORT_TRACE; X-28 to X-38 are the exits build's.
# [DR-1.0.1 #259] SPLIT's limit (CP_259 §4): CL-1 and CL-2 each place a 3 MB DEFAULT.CRG (32,000
# and 32,767 lines) and leave in full, freeing every row block.
sjport_add_scratch_test(space.shipmenu space_shipmenu SOURCES space/test_shipmenu.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.shipmenu PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_shipmenu_exits space/test_shipmenu.c)
sjport_target_defaults(test_space_shipmenu_exits)
target_compile_definitions(test_space_shipmenu_exits PRIVATE SPACE_SHIPMENU_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_shipmenu_exits\"")
target_link_libraries(test_space_shipmenu_exits PRIVATE utest ${proc_switch_links}
    sj_engine_events)
# One case of the exits build: exit code 1, the marker and text on stderr, nothing after.
function(sjport_add_shipmenu_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.shipmenu_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_shipmenu_exits>"
            "-DARGS=--filter=shipmenu_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.shipmenu_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
# The sandbox's cases: skipped without SJPORT_GAME_DIR.
function(sjport_add_shipmenu_sandbox_exit case text)
    sjport_add_shipmenu_exit(${case} "${text}")
    set_tests_properties(space.shipmenu_${case} PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED:")
endfunction()
sjport_add_shipmenu_sandbox_exit(X_1_no_panel "Internal error: ship_menu.")
sjport_add_shipmenu_exit(X_2_showshp_bare "Internal error: ship_specs_screen.")
sjport_add_shipmenu_exit(X_3_swlook_bare "Internal error: weapon_status_screen.")
set_tests_properties(space.shipmenu_X_2_showshp_bare space.shipmenu_X_3_swlook_bare PROPERTIES
    FIXTURES_REQUIRED test_scratch)
sjport_add_shipmenu_sandbox_exit(X_4_specs_no_panel "Internal error: ship_specs_screen.")
sjport_add_shipmenu_sandbox_exit(X_5_status_no_panel "Internal error: weapon_status_screen.")
sjport_add_shipmenu_sandbox_exit(X_6_no_save_buffer "Internal error: ship_specs_screen.")
foreach(case X_7_crew_max_0 X_8_hull_max_0 X_9_alive_0 X_10_no_party_crew_0_1 X_11_tonnage_0
        X_12_picture_12 X_13_quality_4 X_14_helm_14 X_15_ram_5 X_16_landing_4 X_17_name_31)
    sjport_add_shipmenu_exit(${case} "Internal error: ship_specs_draw_main.")
endforeach()
sjport_add_shipmenu_exit(X_18_material_6 "Internal error: ship_specs_draw_more.")
sjport_add_shipmenu_exit(X_19_no_weapons_items "Internal error: ship_specs_draw_more.")
sjport_add_shipmenu_exit(X_20_weapon_name_31 "Internal error: weapon_info_show.")
sjport_add_shipmenu_sandbox_exit(X_21_picture_10 "Error code 780.")
sjport_add_shipmenu_sandbox_exit(X_22_row_block "Error code 212.")
sjport_add_shipmenu_sandbox_exit(X_23_none_block "Error code 224.")
sjport_add_shipmenu_sandbox_exit(X_24_image_null "Internal error: ship_specs_screen.")
sjport_add_shipmenu_sandbox_exit(X_25_image_oversized "Internal error: ship_specs_screen.")
# [DR-1.0.1 #239] CP_239 F-8 (a), (c).
sjport_add_shipmenu_exit(X_26_space_free_no_items "Internal error: ship_cargo_space_free.")
sjport_add_shipmenu_exit(X_27_helm_14 "Internal error: ship_assets_value.")
# [DR-1.0.1 #248] CARGO STATUS (coding plan CP_248 §4, F-9, F-12): X-28 writes a scratch
# installation and a current game; the others are the sandbox's, each with its current game in the
# exits build's scratch folder.
sjport_add_shipmenu_exit(X_28_lookcrg_bare "Internal error: cargo_status_screen.")
foreach(case X_29_no_cargo_no_panel X_30_close_no_panel X_31_name_31 X_32_row_32
        X_33_no_weapons_items X_37_split_row_block X_38_drop_negative)
    sjport_add_shipmenu_sandbox_exit(${case} "Internal error: cargo_status_screen.")
endforeach()
sjport_add_shipmenu_sandbox_exit(X_34_pointers_block "Error code 500.")
sjport_add_shipmenu_sandbox_exit(X_35_row_block "Error code 507.")
sjport_add_shipmenu_sandbox_exit(X_36_split_block "Error code 752.")
set_tests_properties(space.shipmenu_X_28_lookcrg_bare space.shipmenu_X_29_no_cargo_no_panel
    space.shipmenu_X_30_close_no_panel space.shipmenu_X_31_name_31 space.shipmenu_X_32_row_32
    space.shipmenu_X_33_no_weapons_items space.shipmenu_X_34_pointers_block
    space.shipmenu_X_35_row_block space.shipmenu_X_36_split_block
    space.shipmenu_X_37_split_row_block space.shipmenu_X_38_drop_negative
    PROPERTIES FIXTURES_REQUIRED test_scratch)
# [DR-1.0.1 #259] X-39 left with SPLIT's copy guard (GD:PD-82, AD-25: SPLIT stops at 32,000 lines).

# [DR-1.0.1 #240] game/space's captain's log screen (TA-1.0.1.8 §4.1, §4.6, §8, AD-12, AD-17,
# AD-18; coding plan CP_240 §4): space.log runs log_screen, log_entry_show and log_print on the
# globals in virtual time with timed input, CAPLOG.LOG written per case into a current game in its
# scratch folder; the screen cases make SJPORT_GAME_DIR (read at ctest time) the installation and
# skip without it, the LE and LP cases need none; TRC_1 exists only under SJPORT_TRACE. It links
# proc.switch's list for the screen modules and engine/events for the boxes and the text window's
# lines; the fatal paths show a box, so SDL's dummy driver keeps it on stderr. The cases that end the
# process are a second build of the same source with SPACE_LOG_EXITS, each case one CTest
# space.log_X_<n>_<case> through expect_exit.cmake: its marker "<ID> ok" before the fatal call and
# the fatal's text on stderr, "returned" lacking; X-2, the sandbox's, prints "SKIPPED:" and exits 0
# without SJPORT_GAME_DIR; every case writes its current game into the scratch folder.
sjport_add_scratch_test(space.log space_log SOURCES space/test_log.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.log PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_log_exits space/test_log.c)
sjport_target_defaults(test_space_log_exits)
target_compile_definitions(test_space_log_exits PRIVATE SPACE_LOG_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_log_exits\"")
target_link_libraries(test_space_log_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and text on stderr, nothing after.
function(sjport_add_log_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.log_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_log_exits>"
            "-DARGS=--filter=log_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.log_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# The sandbox's cases: skipped without SJPORT_GAME_DIR.
function(sjport_add_log_sandbox_exit case text)
    sjport_add_log_exit(${case} "${text}")
    set_tests_properties(space.log_${case} PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED:")
endfunction()
sjport_add_log_exit(X_1_log_bare "Internal error: log_screen.")
sjport_add_log_sandbox_exit(X_2_no_panel "Internal error: log_screen.")
sjport_add_log_exit(X_3_first_line_empty "Internal error: log_screen.")
foreach(case X_4_len_0 X_5_len_2001 X_6_first_piece X_7_later_piece)
    sjport_add_log_exit(${case} "Internal error: log_entry_show.")
endforeach()
sjport_add_log_exit(X_8_buffer "Error code 191.")
sjport_add_log_exit(X_9_date_block "Error code 200.")

# [DR-1.0.1 #241] game/space's CREW menu and bridge crew (TA-1.0.1.8 §4.1, §4.4, §4.6, §8, AD-4,
# AD-17, AD-18; coding plan CP_241 §4): space.crewmenu runs crew_menu, bridge_crew_screen,
# bridge_position_assign and position_holder_name on the globals in virtual time with timed input,
# each screen case with a current game in its scratch folder; the screen cases make SJPORT_GAME_DIR
# (read at ctest time) the installation and skip without it, the PH cases need none; TRC_1 exists
# only under SJPORT_TRACE. It links proc.switch's list for the screen modules and engine/events for
# the boxes; the fatal paths show a box, so SDL's dummy driver keeps it on stderr. The cases that
# end the process are a second build of the same source with SPACE_CREWMENU_EXITS, each case one
# CTest space.crewmenu_X_<n>_<case> through expect_exit.cmake: its marker "<ID> ok" before the fatal
# call and the fatal's text on stderr, "returned" lacking; X-1 and X-3, the sandbox's, print
# "SKIPPED:" and exit 0 without SJPORT_GAME_DIR.
sjport_add_scratch_test(space.crewmenu space_crewmenu SOURCES space/test_crewmenu.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.crewmenu PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_crewmenu_exits space/test_crewmenu.c)
sjport_target_defaults(test_space_crewmenu_exits)
target_compile_definitions(test_space_crewmenu_exits PRIVATE SPACE_CREWMENU_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_crewmenu_exits\"")
target_link_libraries(test_space_crewmenu_exits PRIVATE utest ${proc_switch_links}
    sj_engine_events)
# One case of the exits build: exit code 1, the marker and text on stderr, nothing after.
function(sjport_add_crewmenu_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.crewmenu_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_crewmenu_exits>"
            "-DARGS=--filter=crewmenu_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.crewmenu_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_crewmenu_exit(X_1_no_panel "Internal error: crew_menu.")
sjport_add_crewmenu_exit(X_2_row_block "Error code 177.")
sjport_add_crewmenu_exit(X_3_picture_200 "Error code 440.")
set_tests_properties(space.crewmenu_X_1_no_panel space.crewmenu_X_3_picture_200 PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIPPED:")
sjport_add_crewmenu_exit(X_4_holder_6 "Internal error: position_holder_name.")
sjport_add_crewmenu_exit(X_5_holder_minus_1 "Internal error: position_holder_name.")
sjport_add_crewmenu_exit(X_6_assign_6 "Internal error: bridge_position_assign.")
sjport_add_crewmenu_exit(X_7_assign_minus_1 "Internal error: bridge_position_assign.")

# [DR-1.0.1 #243] game/space's HAIL and the opening of the parley (TA-1.0.1.8 §4.1, §4.7, §8,
# AD-7, AD-10, AD-14, AD-17, AD-18; coding plan CP_243 §4): space.parley runs parley_run,
# parley_say, parley_choices_show and parley_reply on the globals in virtual time with timed input,
# each case with a current game in its scratch folder; the panel's and the finale's cases make
# SJPORT_GAME_DIR (read at ctest time) the installation and skip without it, the plain cases need
# none; TRC_1 exists only under SJPORT_TRACE. It links proc.switch's list for the screen modules,
# persist for the finale's save and its test support, and engine/events for the lines and boxes;
# the fatal paths show a box, so SDL's dummy driver keeps it on stderr. The cases that end the
# process are a second build of the same source with SPACE_PARLEY_EXITS, each case one CTest
# space.parley_X_<n>_<case> through expect_exit.cmake: its marker "<ID> ok" before the fatal call
# and the fatal's text on stderr, "returned" lacking; X-12, the sandbox's, prints "SKIPPED:" and
# exits 0 without SJPORT_GAME_DIR. [DR-1.0.1 #244] #244 adds the talk's and the trade's cases
# (coding plan CP_244 §4, D-5), TRC_2 under SJPORT_TRACE, and X-13, parley_talk_reply's kidding
# rumour above 240 characters.
sjport_add_scratch_test(space.parley space_parley SOURCES space/test_parley.c
    LINKS ${proc_switch_links} sj_persist sj_engine_events)
set_tests_properties(space.parley PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_parley_exits space/test_parley.c)
sjport_target_defaults(test_space_parley_exits)
target_compile_definitions(test_space_parley_exits PRIVATE SPACE_PARLEY_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_parley_exits\"")
target_link_libraries(test_space_parley_exits PRIVATE utest ${proc_switch_links} sj_persist
    sj_engine_events)
# One case of the exits build: exit code 1, the marker and text on stderr, nothing after.
function(sjport_add_parley_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.parley_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_parley_exits>"
            "-DARGS=--filter=parley_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.parley_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
foreach(case X_1_menu_3 X_2_menu_6 X_3_menu_8 X_4_menu_minus_1 X_5_mode_6 X_6_chain_4
        X_7_chain_3)
    sjport_add_parley_exit(${case} "Internal error: parley_choices_show.")
endforeach()
sjport_add_parley_exit(X_8_line_110 "Internal error: parley_say.")
sjport_add_parley_exit(X_9_no_opcrew "Error code 448.")
sjport_add_parley_exit(X_10_no_save_buffer "Internal error: parley_run.")
sjport_add_parley_exit(X_11_no_op_buffer "Internal error: parley_run.")
sjport_add_parley_exit(X_12_picture_200 "Error code 1035.")
set_tests_properties(space.parley_X_12_picture_200 PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED:")
sjport_add_parley_exit(X_13_kidding_241 "Internal error: parley_talk_reply.") # [DR-1.0.1 #244]

# [DR-1.0.1 #150] game/space's clock and air (TA-1.0.1.6 §4.3, §4.6, §8, AD-3, AD-6, AD-8; coding
# plan CP_150 §4): space.clock runs clock_set_rate, game_clock_tick, air_replenish and
# air_daily_update with no files and no time. It links proc.switch's list for the headers' modules.
# The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the test's main refuses
# to run without it. The cases that end the process are a second build of the same source with
# SPACE_CLOCK_EXITS, each case one CTest space.clock_<case> through expect_exit.cmake; each writes
# its marker "<ID> ok" before its fatal call and "returned" after it.
sjport_add_test(NAME space.clock SOURCES space/test_clock.c LINKS ${proc_switch_links})
set_tests_properties(space.clock PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_clock_exits space/test_clock.c)
sjport_target_defaults(test_space_clock_exits)
target_compile_definitions(test_space_clock_exits PRIVATE SPACE_CLOCK_EXITS)
target_link_libraries(test_space_clock_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code 1, the marker and the fatal of fn on stderr, nothing after.
function(sjport_add_clock_exit case fn)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.clock_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_clock_exits>"
            "-DARGS=--filter=clock_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fn}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.clock_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_clock_exit(X_1_mode_negative clock_set_rate)
sjport_add_clock_exit(X_2_mode_five clock_set_rate)
sjport_add_clock_exit(X_3_steps_zero game_clock_tick)
sjport_add_clock_exit(X_4_no_party_no_crew air_replenish)

# [DR-1.0.1 #151] game/space's tick (TA-1.0.1.6 §4.6, §8, AD-6, AD-8; coding plan CP_151 §4):
# [maintenance #389] space.tick runs wildspace_tick in virtual time, with no files ([DR-1.0.1 #167]
# but the story's current game in its scratch folder: coding plan CP_167 D-8; [DR-1.0.1 #375] and
# the song and library TK_8 writes there: coding plan CP_375 D-8). It links
# proc.switch's list for the screen modules and engine/events for the printed lines. The fatal paths show a box, so SDL's dummy driver
# keeps it on stderr and the test's main refuses to run without it. The cases that end the process
# are a second build of the same source with SPACE_TICK_EXITS, each case one CTest
# space.tick_<case> through expect_exit.cmake; each writes its marker "<ID> ok" before its fatal
# call and "returned" after it.
sjport_add_scratch_test(space.tick space_tick SOURCES space/test_tick.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.tick PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_tick_exits space/test_tick.c)
sjport_target_defaults(test_space_tick_exits)
target_compile_definitions(test_space_tick_exits PRIVATE SPACE_TICK_EXITS)
target_link_libraries(test_space_tick_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and wildspace_tick's fatal on stderr,
# nothing after.
function(sjport_add_tick_exit case)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.tick_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_tick_exits>"
            "-DARGS=--filter=tick_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: wildspace_tick." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.tick_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_tick_exit(X_1_leg_2)
sjport_add_tick_exit(X_2_leg_ff)
sjport_add_tick_exit(X_3_no_active)
sjport_add_tick_exit(X_4_slider)
sjport_add_tick_exit(X_5_no_record)

# [DR-1.0.1 #152] game/space's frame (TA-1.0.1.6 §4.6, §8, AD-5, AD-8; coding plan CP_152 §4):
# [maintenance #389] space.frame runs wildspace_view_frame in virtual time, its PN-3 case on
# SJPORT_GAME_DIR's OPSF.MSH (read at ctest time; skipped without it). It links proc.switch's list
# for the screen modules and engine/events for the printed lines. The fatal paths show a box, so
# SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The cases
# that end the process are a second build of the same source with SPACE_FRAME_EXITS, each case one
# CTest space.frame_<case> through expect_exit.cmake; each writes its marker "<ID> ok" before its
# fatal call and "returned" after it.
# [DR-1.0.1 #161] A scratch test from #161: DK-1 docks on a current game of its own (coding plan
# CP_161 §4).
# [DR-1.0.1 #345] game_over is ported: G-1-G-6 leave the exits build for the main build's sandbox
# cases, which catch its request to SJ in a landing (coding plan CP_345 D-4).
sjport_add_scratch_test(space.frame space_frame SOURCES space/test_frame.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.frame PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_frame_exits space/test_frame.c)
sjport_target_defaults(test_space_frame_exits)
target_compile_definitions(test_space_frame_exits PRIVATE SPACE_FRAME_EXITS)
target_link_libraries(test_space_frame_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal on stderr, nothing after; an
# optional third argument a further text stderr has, a fourth one it lacks.
function(sjport_add_frame_exit case fatal)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    set(has "${id} ok;Internal error: ${fatal}.")
    set(lacks "returned")
    if(ARGC GREATER 2 AND NOT "${ARGV2}" STREQUAL "")
        list(APPEND has "${ARGV2}")
    endif()
    if(ARGC GREATER 3)
        list(APPEND lacks "${ARGV3}")
    endif()
    add_test(NAME space.frame_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_frame_exits>"
            "-DARGS=--filter=frame_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${has}" "-DSTDERR_LACKS=${lacks}" -P "${expect_exit}")
    set_tests_properties(space.frame_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_frame_exit(X_1_no_buttons wildspace_view_frame)
sjport_add_frame_exit(X_2_at_sun wildspace_view_frame)
sjport_add_frame_exit(X_3_shot_frame_2 wildspace_view_frame)
sjport_add_frame_exit(X_4_enemy_shot_frame wildspace_view_frame)
sjport_add_frame_exit(X_5_air_4 wildspace_view_frame)
sjport_add_frame_exit(X_6_no_panel wildspace_view_frame)
sjport_add_frame_exit(X_7_planets_9 wildspace_view_frame)
# [DR-1.0.1 #162] The sun's image guards (coding plan CP_162 D-8): NULL, packed past the buffer,
# packed without one.
sjport_add_frame_exit(X_8_sun_image_null wildspace_view_frame)
sjport_add_frame_exit(X_9_packed_too_big wildspace_view_frame)
sjport_add_frame_exit(X_10_packed_no_buffer wildspace_view_frame)
# [DR-1.0.1 #163] view_frame_draw's and status_panel_draw's image and planet guards (coding plan
# CP_163 C-11).
sjport_add_frame_exit(X_11_clearvw_null view_frame_draw)
sjport_add_frame_exit(X_12_starvw_null view_frame_draw)
sjport_add_frame_exit(X_13_panel_null status_panel_draw)
sjport_add_frame_exit(X_14_panel2_null status_panel_draw)
sjport_add_frame_exit(X_15_dock_planet_8 status_panel_draw)
# [DR-1.0.1 #167] view_shake's guards (coding plan CP_167 C-5).
sjport_add_frame_exit(X_16_save_null view_shake)
sjport_add_frame_exit(X_17_op_null view_shake)
sjport_add_frame_exit(X_18_width_3 view_shake)
sjport_add_frame_exit(X_19_height_3 view_shake)
sjport_add_frame_exit(X_20_area_22001 view_shake)

# [DR-1.0.1 #153] game/space's travel by days (TA-1.0.1.6 §4.3, §4.6, §8, AD-8; coding plan CP_153
# §4): space.travel runs travel_day_update, asteroid_field_enter and travel_skip_to_destination
# [maintenance #389] in virtual time, with no files. It links proc.switch's list for the screen
# modules and engine/events for the printed lines. The fatal paths show a box, so SDL's dummy
# driver keeps it on stderr and the test's main refuses to run without it. The cases that end the
# process are a second build of the same source with SPACE_TRAVEL_EXITS, each case one CTest
# space.travel_<case> through expect_exit.cmake; each writes its marker "<ID> ok" before its fatal
# call and "returned" after it. [DR-1.0.1 #225] A scratch test from #225: the rows that reach
# encounter_start run the real encounter on SJPORT_GAME_DIR's installation (read at ctest time;
# skipped without it) with a current game of their own (coding plan CP_225 §4 EA-T).
sjport_add_scratch_test(space.travel space_travel SOURCES space/test_travel.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.travel PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_travel_exits space/test_travel.c)
sjport_target_defaults(test_space_travel_exits)
target_compile_definitions(test_space_travel_exits PRIVATE SPACE_TRAVEL_EXITS)
target_link_libraries(test_space_travel_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal on stderr, nothing after.
function(sjport_add_travel_exit case fatal)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.travel_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_travel_exits>"
            "-DARGS=--filter=travel_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fatal}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.travel_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
# X-1 (route_legs 0) is reachable and kept (GD:RL-1): space.travel's SK-11 since #153's review.
sjport_add_travel_exit(X_2_legs_3 travel_skip_to_destination)
sjport_add_travel_exit(X_3_planets_9 travel_day_update)

# [DR-1.0.1 #155] [DR-1.0.1 #156] game/space's NAVIGATE menu and map (TA-1.0.1.6 §4.6, §4.7, §8,
# AD-8, AD-9; coding plans CP_155 §4, CP_156 §4): space.navmap runs nav_menu, navmap_screen,
# navmap_default_scale, navmap_cycle_palette, navmap_blink_ship and #156's navmap_draw_planet,
# navmap_draw_pois, navmap_draw_planets, navmap_draw_selection, navmap_hotspots_create and
# [maintenance #389] nav_status_panel_draw in virtual time, its screen cases
# on SJPORT_GAME_DIR (read at ctest time; each skipped without it). It links proc.switch's list for
# the screen modules and engine/events for the printed lines and boxes. The fatal paths show a box,
# so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The cases
# that end the process are a second build of the same source with SPACE_NAVMAP_EXITS, each case one
# CTest space.navmap_<case> through expect_exit.cmake; each writes its marker "<ID> ok" before its
# fatal call and "returned" after it; a sandbox case without SJPORT_GAME_DIR prints "SKIPPED:",
# which the skip expression takes.
sjport_add_test(NAME space.navmap SOURCES space/test_navmap.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.navmap PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_navmap_exits space/test_navmap.c)
sjport_target_defaults(test_space_navmap_exits)
target_compile_definitions(test_space_navmap_exits PRIVATE SPACE_NAVMAP_EXITS)
target_link_libraries(test_space_navmap_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal on stderr, nothing after; an
# optional third argument a further text stderr has.
function(sjport_add_navmap_exit case fatal)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    set(has "${id} ok;Internal error: ${fatal}.")
    if(ARGC GREATER 2)
        list(APPEND has "${ARGV2}")
    endif()
    add_test(NAME space.navmap_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_navmap_exits>"
            "-DARGS=--filter=navmap_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${has}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.navmap_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        SKIP_REGULAR_EXPRESSION "SKIPPED:")
endfunction()
sjport_add_navmap_exit(X_1_menu_no_panel nav_menu)
sjport_add_navmap_exit(X_2_map_no_panel navmap_screen)
sjport_add_navmap_exit(X_3_blink_4 navmap_blink_ship)
sjport_add_navmap_exit(X_4_blink_minus_4 navmap_blink_ship)
sjport_add_navmap_exit(X_5_poi_hotspot_15 navmap_screen)
sjport_add_navmap_exit(X_6_planet_hotspot_8 navmap_screen)
sjport_add_navmap_exit(X_7_planet_hotspot_minus_1 navmap_screen)
sjport_add_navmap_exit(X_8_walk_none navmap_screen)
# [DR-1.0.1 #156] The six drawers' reads outside their tables (coding plan CP_156 C-7): no file.
sjport_add_navmap_exit(X_9_planet_scale_3 navmap_draw_planet)
sjport_add_navmap_exit(X_10_planet_scale_minus_1 navmap_draw_planet)
sjport_add_navmap_exit(X_11_planets_end_9 navmap_draw_planets)
sjport_add_navmap_exit(X_12_planets_first_minus_1 navmap_draw_planets)
sjport_add_navmap_exit(X_13_selection_scale_5 navmap_draw_selection)
sjport_add_navmap_exit(X_14_selection_planet_minus_2 navmap_draw_selection)
sjport_add_navmap_exit(X_15_selection_planet_8 navmap_draw_selection)
sjport_add_navmap_exit(X_16_selection_poi_15 navmap_draw_selection)
sjport_add_navmap_exit(X_17_selection_poi_minus_2 navmap_draw_selection)
sjport_add_navmap_exit(X_18_hotspots_scale_5 navmap_hotspots_create)
sjport_add_navmap_exit(X_19_hotspots_scale_minus_1 navmap_hotspots_create)
sjport_add_navmap_exit(X_20_panel_no_image nav_status_panel_draw)
sjport_add_navmap_exit(X_21_panel_dock_8 nav_status_panel_draw)
# [DR-1.0.1 #159] A planet's period of 0 in the map's planets' loop, before the panel's test: the
# original's error_exit(3FCh) (coding plan CP_159 D-14; the issue's decision on R-1).
add_test(NAME space.navmap_X_22_map_no_panel_period_0
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_navmap_exits>"
        "-DARGS=--filter=navmap_exit.X_22_map_no_panel_period_0" -DEXPECTED=1
        "-DSTDERR_HAS=X-22 ok;Error code 1020." "-DSTDERR_LACKS=returned;Internal error"
        -P "${expect_exit}")
set_tests_properties(space.navmap_X_22_map_no_panel_period_0 PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

# [DR-1.0.1 #165] game/space's panel menus and orbit (TA-1.0.1.6 §4.3, §4.6, §8, AD-8; coding plan
# [maintenance #389] CP_165 §4): space.menus runs sysmenu_run, planet_orbit_menu and planet_images_free in virtual
# time, its screen cases on SJPORT_GAME_DIR (read at ctest time; each skipped
# without it). It links proc.switch's list for the screen modules and engine/events for the printed
# lines and boxes. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the
# test's main refuses to run without it. The cases that end the process are a second build of the
# same source with SPACE_MENUS_EXITS, each case one CTest space.menus_<case> through
# expect_exit.cmake; each writes its marker "<ID> ok" before its fatal call and "returned" after
# it; a sandbox case without SJPORT_GAME_DIR prints "SKIPPED:", which the skip expression takes.
# [DR-1.0.1 #221] A scratch test from #221: the orbit's cases dock on a current game of their own,
# where a port's log entry writes CAPLOG.LOG (coding plan CP_221 §4, MN-0).
sjport_add_scratch_test(space.menus space_menus SOURCES space/test_menus.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.menus PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_menus_exits space/test_menus.c)
sjport_target_defaults(test_space_menus_exits)
target_compile_definitions(test_space_menus_exits PRIVATE SPACE_MENUS_EXITS)
target_link_libraries(test_space_menus_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal on stderr, nothing after.
function(sjport_add_menus_exit case fatal)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.menus_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_menus_exits>"
            "-DARGS=--filter=menus_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fatal}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.menus_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        SKIP_REGULAR_EXPRESSION "SKIPPED:")
endfunction()
sjport_add_menus_exit(X_1_no_panel sysmenu_run)
sjport_add_menus_exit(X_2_no_save_buffer sysmenu_run)
sjport_add_menus_exit(X_3_no_op_buffer sysmenu_run)
sjport_add_menus_exit(X_4_planet_8 planet_orbit_menu)
sjport_add_menus_exit(X_5_planet_minus_1 planet_orbit_menu)
sjport_add_menus_exit(X_6_orbit_no_panel planet_orbit_menu)
sjport_add_menus_exit(X_7_count_9 planet_images_free)
# X-8 (sandbox): SHP200S0 is no file of the installation, so msh_load gives NULL and the reload
# ends in the original's error_exit(105h), not a file fatal (coding plan CP_165 R-3).
add_test(NAME space.menus_X_8_picture_200
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_menus_exits>"
        "-DARGS=--filter=menus_exit.X_8_picture_200" -DEXPECTED=1
        "-DSTDERR_HAS=X-8 ok;Error code 261." "-DSTDERR_LACKS=returned;Internal error"
        -P "${expect_exit}")
set_tests_properties(space.menus_X_8_picture_200 PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    SKIP_REGULAR_EXPRESSION "SKIPPED:")

# [DR-1.0.1 #267] game/space's port (TA-1.0.1.9 §4.1, §4.3, §4.11, §8, AD-4, AD-5, AD-10, AD-12;
# coding plan CP_267 §4): space.port runs port_screen, building_screen, building_action,
# [maintenance #389] port_ledger_update, week_mission_pick, mission_port_check, pal_cycle_load and pal_cycle_step in
# virtual time; the rule functions and the plain cases need no file, the screens'
# cases make SJPORT_GAME_DIR (read at ctest time) the installation, each with a current game in its
# scratch folder, and skip without it. It links proc.switch's list for the screen modules and
# engine/events for the boxes and lines. The fatal paths show a box, so SDL's dummy driver keeps it
# on stderr and the test's main refuses to run without it. The cases that end the process are a
# second build of the same source with SPACE_PORT_EXITS, each case one CTest space.port_<case>
# through expect_exit.cmake: its marker "<ID> ok" before the fatal call and the fatal's text on
# stderr, "returned" lacking; a sandbox case prints "SKIPPED:" and exits 0 without SJPORT_GAME_DIR.
sjport_add_scratch_test(space.port space_port SOURCES space/test_port.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.port PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_port_exits space/test_port.c)
sjport_target_defaults(test_space_port_exits)
target_compile_definitions(test_space_port_exits PRIVATE SPACE_PORT_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_port_exits\"")
target_link_libraries(test_space_port_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and text on stderr, nothing after.
function(sjport_add_port_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.port_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_port_exits>"
            "-DARGS=--filter=port_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.port_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch
        SKIP_REGULAR_EXPRESSION "SKIPPED:")
endfunction()
sjport_add_port_exit(X_1_action_type_0 "Error code 521.")
sjport_add_port_exit(X_2_action_type_8 "Error code 521.")
sjport_add_port_exit(X_3_screen_type_8 "Internal error: building_screen.")
sjport_add_port_exit(X_4_screen_type_minus_1 "Internal error: building_screen.")
sjport_add_port_exit(X_5_cycle_backwards "Internal error: pal_cycle_step.")
sjport_add_port_exit(X_6_port_no_panel "Internal error: port_screen.")
sjport_add_port_exit(X_7_building_no_panel "Internal error: building_screen.")
sjport_add_port_exit(X_8_building_anim "Internal error: building_screen.")
sjport_add_port_exit(X_9_port_anim "Internal error: port_screen.")
sjport_add_port_exit(X_10_action_type_minus_1 "Error code 521.")
# [DR-1.0.1 #268] X-11: the TAXES box's bare MANIFEST control (coding plan CP_268 F-11).
sjport_add_port_exit(X_11_manifest_bare "Internal error: taxes_assess.")
# [DR-1.0.1 #281] X-12: the wages' join without DEFAULT.CRW, crew_sailors_change's error_exit(5Fh)
# (coding plan CP_281 §4, D-12).
sjport_add_port_exit(X_12_join_no_crw "Error code 95.")

# [DR-1.0.1 #270] game/space's bank, temple and hall (TA-1.0.1.9 §4.1, §4.4, §4.11, §8, AD-4,
# AD-5, AD-10, AD-12; coding plan CP_270 §4, D-10): space.town runs bank_action, temple_action,
# [maintenance #389] governor_invitation, governor_audience and hall_action in virtual time; GI-1
# needs no file, every other case makes SJPORT_GAME_DIR (read at ctest time) the installation with
# a current game in its scratch folder and skips without it. It links proc.switch's list for the
# screen modules and engine/events for the boxes and lines. The fatal paths show a box, so SDL's
# dummy driver keeps it on stderr and the test's main refuses to run without it. The cases that end
# the process are a second build of the same source with SPACE_TOWN_EXITS, each case one CTest
# space.town_<case> through expect_exit.cmake: its marker "<ID> ok" before the fatal call and the
# fatal's text on stderr, "returned" lacking.
sjport_add_scratch_test(space.town space_town SOURCES space/test_town.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.town PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_town_exits space/test_town.c)
sjport_target_defaults(test_space_town_exits)
target_compile_definitions(test_space_town_exits PRIVATE SPACE_TOWN_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_town_exits\"")
target_link_libraries(test_space_town_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and text on stderr, nothing after.
function(sjport_add_town_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.town_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_town_exits>"
            "-DARGS=--filter=town_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.town_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_town_exit(X_1_active_0 "Internal error: hall_action.")
sjport_add_town_exit(X_2_active_37 "Internal error: hall_action.")

# [DR-1.0.1 #272] game/space's stock files and restock (TA-1.0.1.9 §4.1, §4.5, §4.11, §6 C2, §8,
# AD-4, AD-7, AD-10, AD-12; coding plan CP_272 §4, D-10): space.shop runs inv_header_read,
# inv_item_read, inv_item_write, inv_stock_update, inv_restock, inv_stock_add and
# list_name_strip_count on stock files of a current game in its scratch folder, with a fake
# installation's synthetic CARGO.CRG; RS-8 makes SJPORT_GAME_DIR (read at ctest time) the
# installation and skips without it. It links proc.switch's list for the headers' modules and
# engine/events. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the
# test's main refuses to run without it. The cases that end the process are a second build of the
# same source with SPACE_SHOP_EXITS and its own scratch folder, each case one CTest
# space.shop_<case> through expect_exit.cmake: its marker "<ID> ok" before the fatal call and the
# fatal's text on stderr, "returned" lacking.
# [DR-1.0.1 #273] BUY (coding plan CP_273 §4, D-11): space.shop also runs store_action, shop_buy and
# shop_buy_items in virtual time on a fake installation's synthetic CARGO.CRG and ITEMS.ITM; the
# panel cases, GD:PD-85's empty list's among them, copy the sandbox's panel files from
# SJPORT_GAME_DIR (read at ctest time) and skip without it. X-6 to X-13 are BUY's exits.
# [DR-1.0.1 #274] The cargo purchase (coding plan CP_274 §4, D-13): space.shop also runs
# shop_buy_cargo, ship_weapon_install, ship_slot_template_read and ship_hull_replace on a fake
# installation's synthetic SHIPW.SWD, SHIPS.SHI, OFFSET.DAT and YOFFSET.DAT, and GD:PD-82's refusal
# on holds of 32,766 and 32,767 lines; BUY's cargo cases go past shop_buy_cargo's stub. X-14 to
# X-17 are the purchase's exits.
# [DR-1.0.1 #275] SELL (coding plan CP_275 §4, D-17): space.shop also runs shop_sell,
# sell_list_add_items and shop_sell_apply on a SELL catalog of 90 records, with lists past 50,
# 567 and 32,767 entries (GD:PD-83); SE-1b reads msvc-debug's CRT debug heap and skips elsewhere.
# X-18 to X-29 are SELL's exits.
sjport_add_scratch_test(space.shop space_shop SOURCES space/test_shop.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.shop PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_shop_exits space/test_shop.c)
sjport_target_defaults(test_space_shop_exits)
target_compile_definitions(test_space_shop_exits PRIVATE SPACE_SHOP_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_shop_exits\"")
target_link_libraries(test_space_shop_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_shop_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.shop_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_shop_exits>"
            "-DARGS=--filter=shop_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.shop_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_shop_exit(X_1_update_past_the_end "Internal error: inv_stock_update.")
sjport_add_shop_exit(X_2_update_minus_1 "Internal error: inv_stock_update.")
sjport_add_shop_exit(X_3_strip_no_x "Internal error: list_name_strip_count.")
sjport_add_shop_exit(X_4_strip_80 "Internal error: list_name_strip_count.")
sjport_add_shop_exit(X_5_strip_fe "Internal error: list_name_strip_count.")
# [DR-1.0.1 #273] BUY's exits (coding plan CP_273 §4, F-13).
sjport_add_shop_exit(X_6_no_stock_file "Error code 490.")
sjport_add_shop_exit(X_7_name_block "Internal error: shop_buy.")
sjport_add_shop_exit(X_8_port_slot_6 "Internal error: shop_buy.")
sjport_add_shop_exit(X_9_buystuff_bare "Internal error: shop_buy.")
sjport_add_shop_exit(X_10_item_name "Internal error: shop_buy.")
sjport_add_shop_exit(X_10_cargo_name "Internal error: shop_buy.")
sjport_add_shop_exit(X_11_buy_member_10 "Internal error: shop_buy.")
sjport_add_shop_exit(X_12_items_member_minus_1 "Internal error: shop_buy_items.")
sjport_add_shop_exit(X_13_items_block "Error code 316.")
# [DR-1.0.1 #274] The cargo purchase's exits (coding plan CP_274 §4, F-6).
sjport_add_shop_exit(X_14_cargo_member_10 "Internal error: shop_buy_cargo.")
sjport_add_shop_exit(X_15_install_slot_10 "Internal error: ship_weapon_install.")
sjport_add_shop_exit(X_15_install_slot_minus_1 "Internal error: ship_weapon_install.")
sjport_add_shop_exit(X_16_template_id_49 "Internal error: ship_slot_template_read.")
sjport_add_shop_exit(X_17_hull_name_no_nul "Internal error: ship_hull_replace.")
# [DR-1.0.1 #275]
sjport_add_shop_exit(X_18_add_items_slot_6 "Internal error: sell_list_add_items.")
sjport_add_shop_exit(X_19_add_items_block "Internal error: sell_list_add_items.")
sjport_add_shop_exit(X_20_add_items_name "Internal error: sell_list_add_items.")
sjport_add_shop_exit(X_20_add_items_generic "Internal error: sell_list_add_items.")
sjport_add_shop_exit(X_21_apply_member_10 "Internal error: shop_sell_apply.")
sjport_add_shop_exit(X_21_apply_member_minus_1 "Internal error: shop_sell_apply.")
sjport_add_shop_exit(X_22_apply_item_slot_16 "Internal error: shop_sell_apply.")
sjport_add_shop_exit(X_22_apply_weapon_slot_10 "Internal error: shop_sell_apply.")
sjport_add_shop_exit(X_22_apply_hold_slot_count "Internal error: shop_sell_apply.")
sjport_add_shop_exit(X_23_sell_no_stock_file "Error code 354.")
sjport_add_shop_exit(X_24_sell_items_block "Error code 347.")
sjport_add_shop_exit(X_25_sell_picture_12 "Internal error: shop_sell.")
sjport_add_shop_exit(X_26_sell_port_slot_6 "Internal error: shop_sell.")
sjport_add_shop_exit(X_27_sell_hold_name "Internal error: shop_sell.")
sjport_add_shop_exit(X_28_sell_name_block "Internal error: shop_sell.")
sjport_add_shop_exit(X_28_sell_array "Internal error: shop_sell.")
sjport_add_shop_exit(X_29_sell_buystuff_bare "Internal error: shop_sell.")

# [DR-1.0.1 #276] game/space's shipyard (TA-1.0.1.9 §4.1, §4.6, §8, AD-5, AD-10, AD-12, AD-16;
# GD:PD-38, GD:PD-86; coding plan CP_276 §4, D-12): space.drydock runs drydock_action,
# drydock_repair_weapons, drydock_modify_hull and drydock_hull_material_select in virtual time on a
# current game in its scratch folder, with SJPORT_GAME_DIR (read at ctest time) as the installation;
# every case skips without it. It links proc.switch's list for the screen modules and engine/events
# for the boxes. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the
# test's main refuses to run without it. The cases that end the process are a second build of the
# same source with SPACE_DRYDOCK_EXITS, each case one CTest space.drydock_<case> through
# expect_exit.cmake: its marker "<ID> ok" before the fatal call and the fatal's text on stderr,
# "returned" lacking.
sjport_add_scratch_test(space.drydock space_drydock SOURCES space/test_drydock.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.drydock PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_drydock_exits space/test_drydock.c)
sjport_target_defaults(test_space_drydock_exits)
target_compile_definitions(test_space_drydock_exits PRIVATE SPACE_DRYDOCK_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_drydock_exits\"")
target_link_libraries(test_space_drydock_exits PRIVATE utest ${proc_switch_links}
    sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_drydock_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.drydock_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_drydock_exits>"
            "-DARGS=--filter=drydock_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.drydock_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_drydock_exit(X_1_row_block "Internal error: drydock_repair_weapons.")
sjport_add_drydock_exit(X_2_name_no_nul "Internal error: drydock_repair_weapons.")
sjport_add_drydock_exit(X_3_ship_name_no_nul "Internal error: drydock_action.")

# [DR-1.0.1 #278] game/space's cargo jobs (TA-1.0.1.9 §4.1, §4.7, §4.11, §8, AD-4, AD-10, AD-12,
# AD-17; GD:PD-76, GD:PD-82, GD:PD-87; coding plan CP_278 §4, D-11): space.jobs runs
# warehouse_action, cargo_job_generate, cargo_job_manifest, cargo_job_draw, cargo_job_load and
# cargo_job_deliver in virtual time on a fake installation's synthetic CARGO.CRG in its scratch
# folder, with holds of up to 32,767 lines (GD:PD-82) and 800 (GD:PD-76); the panel cases copy
# SJPORT_GAME_DIR's (read at ctest time) MANIFEST.BTN and panel files and skip without it. It links
# proc.switch's list for the screen modules and engine/events for the boxes. The fatal paths show a
# box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The
# cases that end the process are a second build of the same source with SPACE_JOBS_EXITS, each case
# one CTest space.jobs_<case> through expect_exit.cmake: its marker "<ID> ok" before the fatal call
# and the fatal's text on stderr, "returned" lacking; X-6 needs the sandbox and skips without it.
sjport_add_scratch_test(space.jobs space_jobs SOURCES space/test_jobs.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.jobs PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    SKIP_REGULAR_EXPRESSION "SKIPPED:")
add_executable(test_space_jobs_exits space/test_jobs.c)
sjport_target_defaults(test_space_jobs_exits)
target_compile_definitions(test_space_jobs_exits PRIVATE SPACE_JOBS_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_jobs_exits\"")
target_link_libraries(test_space_jobs_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_jobs_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.jobs_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_jobs_exits>"
            "-DARGS=--filter=jobs_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.jobs_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch
        SKIP_REGULAR_EXPRESSION "SKIPPED:")
endfunction()
sjport_add_jobs_exit(X_1_price_0 "Internal error: cargo_job_generate.")
sjport_add_jobs_exit(X_2_planet_8 "Internal error: cargo_job_draw.")
sjport_add_jobs_exit(X_3_port_index_16 "Internal error: cargo_job_draw.")
sjport_add_jobs_exit(X_4_name_no_nul "Internal error: cargo_job_draw.")
sjport_add_jobs_exit(X_5_manifest_bare "Internal error: cargo_job_manifest.")
sjport_add_jobs_exit(X_6_no_panel_at_close "Internal error: cargo_job_manifest.")

# [DR-1.0.1 #279] game/space's trade (TA-1.0.1.9 §4.1, §4.8, §8, AD-6, AD-10, AD-12; GD:PD-37,
# GD:PD-76, GD:PD-81, GD:PD-82; coding plan CP_279 §4, D-11): space.trade runs trade_screen,
# trade_say, trade_sell and trade_buy in virtual time on DEFAULT.CRG and OP.CRG written into a
# current game in its scratch folder, with holds of up to 32,767 lines (GD:PD-82) and 800
# (GD:PD-76); no installation. It links proc.switch's list for the screen modules and engine/events
# for the boxes. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the test's
# main refuses to run without it. The cases that end the process are a second build of the same
# source with SPACE_TRADE_EXITS, each case one CTest space.trade_<case> through expect_exit.cmake:
# its marker "<ID> ok" before the fatal call and the fatal's text on stderr, "returned" lacking.
sjport_add_scratch_test(space.trade space_trade SOURCES space/test_trade.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.trade PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    SKIP_REGULAR_EXPRESSION "SKIPPED:")
add_executable(test_space_trade_exits space/test_trade.c)
sjport_target_defaults(test_space_trade_exits)
target_compile_definitions(test_space_trade_exits PRIVATE SPACE_TRADE_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_trade_exits\"")
target_link_libraries(test_space_trade_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_trade_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.trade_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_trade_exits>"
            "-DARGS=--filter=trade_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.trade_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_trade_exit(X_1_say_110 "Internal error: trade_say.")
sjport_add_trade_exit(X_2_screen_chain_2 "Internal error: trade_screen.")
sjport_add_trade_exit(X_3_screen_chain_1 "Internal error: trade_screen.")
sjport_add_trade_exit(X_4_sell_chain_3 "Internal error: trade_sell.")
sjport_add_trade_exit(X_5_sell_market_6 "Internal error: trade_sell.")
sjport_add_trade_exit(X_6_sell_name_no_nul "Internal error: trade_sell.")
sjport_add_trade_exit(X_7_sell_index_minus_1 "Internal error: trade_sell.")
sjport_add_trade_exit(X_8_sell_count_8000 "Internal error: trade_sell.")
sjport_add_trade_exit(X_9_buy_chain_3 "Internal error: trade_buy.")
sjport_add_trade_exit(X_10_buy_market_6 "Internal error: trade_buy.")
sjport_add_trade_exit(X_11_buy_name_no_nul "Internal error: trade_buy.")
sjport_add_trade_exit(X_12_buy_index_minus_1 "Internal error: trade_buy.")
sjport_add_trade_exit(X_13_buy_count_8000 "Internal error: trade_buy.")

# [DR-1.0.1 #281] game/space's tavern (TA-1.0.1.9 §4.1, §4.9, §4.11, §8, AD-4, AD-5, AD-8, AD-9,
# AD-10, AD-12; GD:PD-44, GD:PD-68; coding plan CP_281 §4, D-12): space.tavern runs tavern_action,
# tavern_rumor_pick_index, tavern_rumor_read, recruit_chance, tavern_recruit and crew_sailors_change
# in virtual time; RP and RC need no file, every other case makes SJPORT_GAME_DIR (read at ctest
# time) the installation with a current game in its scratch folder and skips without it. It links
# proc.switch's list for the screen modules and engine/events for the boxes. The fatal paths show a
# box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The
# cases that end the process are a second build of the same source with SPACE_TAVERN_EXITS, each
# case one CTest space.tavern_<case> through expect_exit.cmake: its marker "<ID> ok" before the
# fatal call and the fatal's text on stderr, "returned" lacking; a case prints "SKIPPED:" and exits
# 0 without SJPORT_GAME_DIR.
sjport_add_scratch_test(space.tavern space_tavern SOURCES space/test_tavern.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.tavern PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_tavern_exits space/test_tavern.c)
sjport_target_defaults(test_space_tavern_exits)
target_compile_definitions(test_space_tavern_exits PRIVATE SPACE_TAVERN_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_tavern_exits\"")
target_link_libraries(test_space_tavern_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_tavern_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.tavern_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_tavern_exits>"
            "-DARGS=--filter=tavern_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.tavern_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch
        SKIP_REGULAR_EXPRESSION "SKIPPED:")
endfunction()
sjport_add_tavern_exit(X_1_no_crw "Error code 95.")
sjport_add_tavern_exit(X_2_no_pim "Error code 398.")
sjport_add_tavern_exit(X_3_pim_folder "Internal error: crew_sailors_change.")
sjport_add_tavern_exit(X_4_keep_refused "Internal error: crew_sailors_change.")

# [DR-1.0.1 #282] game/space's mission texts (TA-1.0.1.9 §4.1, §4.10, §4.11, §8, AD-4, AD-10,
# AD-12; coding plan CP_282 §4, D-10): space.mission runs story_load_text, mission_text_build,
# scroll_text_page and mission_text_show in virtual time; SP needs no file, SL and MB read a crafted
# STORY.LIB of a scratch installation, and SL-9 and MS make SJPORT_GAME_DIR (read at ctest time)
# the installation and skip without it. It links proc.switch's list for the screen modules and
# engine/events for the boxes. The fatal paths show a box, so SDL's dummy driver keeps it on stderr
# and the test's main refuses to run without it. The cases that end the process are a second build
# of the same source with SPACE_MISSION_EXITS, each case one CTest space.mission_<case> through
# expect_exit.cmake: its marker "<ID> ok" before the fatal call and the fatal's text on stderr,
# "returned" lacking; X-13 and X-15 print "SKIPPED:" and exit 0 without SJPORT_GAME_DIR.
sjport_add_scratch_test(space.mission space_mission SOURCES space/test_mission.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.mission PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_mission_exits space/test_mission.c)
sjport_target_defaults(test_space_mission_exits)
target_compile_definitions(test_space_mission_exits PRIVATE SPACE_MISSION_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_mission_exits\"")
target_link_libraries(test_space_mission_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_mission_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.mission_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_mission_exits>"
            "-DARGS=--filter=mission_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.mission_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch
        SKIP_REGULAR_EXPRESSION "SKIPPED:")
endfunction()
sjport_add_mission_exit(X_1_length_1800 "Internal error: story_load_text.")
sjport_add_mission_exit(X_2_length_ffff "Internal error: story_load_text.")
sjport_add_mission_exit(X_3_no_at_1799 "Internal error: story_load_text.")
sjport_add_mission_exit(X_4_tag_unclosed "Internal error: story_load_text.")
sjport_add_mission_exit(X_5_tag_256 "Internal error: story_load_text.")
sjport_add_mission_exit(X_6_planeta_8 "Internal error: story_load_text.")
sjport_add_mission_exit(X_7_planetb_8 "Internal error: story_load_text.")
sjport_add_mission_exit(X_8_dst_1801 "Internal error: story_load_text.")
sjport_add_mission_exit(X_9_build_no_nul "Internal error: mission_text_build.")
sjport_add_mission_exit(X_10_build_1800 "Internal error: mission_text_build.")
sjport_add_mission_exit(X_11_port_index_16 "Internal error: mission_text_build.")
sjport_add_mission_exit(X_12_backup_below "Internal error: scroll_text_page.")
sjport_add_mission_exit(X_13_no_panel_at_close "Internal error: mission_text_show.")
sjport_add_mission_exit(X_14_stryb_refused "Error code 313.")
sjport_add_mission_exit(X_15_story_refused "Error code 593.")
# [DR-1.0.1 #283] T-6.3's exits (coding plan CP_283 §4, D-11): the tags' window and value
# (TA-1.0.1.9 §4.10's story entry 36, GD:RL-4, by the sandbox's entry 36 in X-16), the reward's
# tables, the offer's ports reads and its not_planet loop (X-24-X-28 on crafted libraries and a
# current game of their own). X-16 skips without SJPORT_GAME_DIR.
sjport_add_mission_exit(X_16_entry_36 "Internal error: story_read_tags.")
sjport_add_mission_exit(X_17_at_250 "Internal error: story_read_tags.")
sjport_add_mission_exit(X_18_value_10 "Internal error: story_read_tags.")
sjport_add_mission_exit(X_19_window_11 "Internal error: story_read_tags.")
sjport_add_mission_exit(X_20_ship_type_12 "Internal error: mission_reward_compute.")
sjport_add_mission_exit(X_21_ship_type_minus_1 "Internal error: mission_reward_compute.")
sjport_add_mission_exit(X_22_planet_8 "Internal error: mission_reward_compute.")
sjport_add_mission_exit(X_23_planet_minus_1 "Internal error: mission_reward_compute.")
sjport_add_mission_exit(X_24_ship_pa_8 "Internal error: mission_offer.")
sjport_add_mission_exit(X_25_delivery_pb_8 "Internal error: mission_offer.")
sjport_add_mission_exit(X_26_port_pa_8 "Internal error: mission_offer.")
sjport_add_mission_exit(X_27_port_pr_planet_8 "Internal error: mission_reward_compute.")
sjport_add_mission_exit(X_28_loop_every_entry "Internal error: mission_offer.")

# [DR-1.0.1 #157] game/space's courses and navigation error (TA-1.0.1.6 §4.6, §4.7, §8, AD-6, AD-8;
# coding plan CP_157 §4, D-8): space.nav runs course_set_to_planet, course_set_to_poi and
# course_apply_nav_error on a World, a PARTY, a scene state and a stream of its own, with no files
# and no time; [DR-1.0.1 #167] the stage-5 cases (coding plan CP_167 D-6) run captain_has_sceptre and
# story_stage5_arrive on current games in its scratch folder, SA-2-SA-4 the real briefing on
# SJPORT_GAME_DIR (read at ctest time; skipped without it) in virtual time, so it is a scratch test
# with engine/events and a longer timeout. It links proc.switch's list for the headers' modules.
# The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the test's main refuses
# to run without it. The cases that end the process are a second build of the same source with
# SPACE_NAV_EXITS, each case one CTest space.nav_<case> through expect_exit.cmake; each writes its
# marker "<ID> ok" before its fatal call and "returned" after it.
sjport_add_scratch_test(space.nav space_nav SOURCES space/test_nav.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.nav PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    SKIP_REGULAR_EXPRESSION "SKIPPED:")
add_executable(test_space_nav_exits space/test_nav.c)
sjport_target_defaults(test_space_nav_exits)
target_compile_definitions(test_space_nav_exits PRIVATE SPACE_NAV_EXITS)
target_link_libraries(test_space_nav_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal on stderr, nothing after;
# [DR-1.0.1 #167] an optional third argument is a text in place of the Internal error line, which
# stderr then lacks (coding plan CP_167 D-6).
function(sjport_add_nav_exit case fatal)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    set(has "${id} ok;Internal error: ${fatal}.")
    set(lacks "returned")
    if(ARGC GREATER 2)
        set(has "${id} ok;${ARGV2}")
        list(APPEND lacks "Internal error")
    endif()
    add_test(NAME space.nav_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_nav_exits>"
            "-DARGS=--filter=nav_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${has}" "-DSTDERR_LACKS=${lacks}" -P "${expect_exit}")
    set_tests_properties(space.nav_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_nav_exit(X_1_planet_8 course_set_to_planet)
sjport_add_nav_exit(X_2_planet_minus_2 course_set_to_planet)
sjport_add_nav_exit(X_3_poi_15 course_set_to_poi)
sjport_add_nav_exit(X_4_poi_minus_2 course_set_to_poi)
# [DR-1.0.1 #167] captain_has_sceptre's refused block: the original's error_exit(3Bh).
sjport_add_nav_exit(X_5_sceptre_block captain_has_sceptre "Error code 59.")

# [DR-1.0.1 #159] game/space's positions, movement and the planets (TA-1.0.1.6 §4.6, §8, AD-6,
# AD-8; coding plan CP_159 §4, D-14): space.move runs space_pos_common_frame, space_object_move,
# planet_orbit_steps_due, planet_orbit_advance, ship_at_planet, planet_in_jam_path,
# ship_collision_test, ship_leave_planet and helm_idle on a World and a scene state of its own, with
# no files and no time. It links proc.switch's list for the headers' modules. The fatal paths show a
# box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The
# cases that end the process are a second build of the same source with SPACE_MOVE_EXITS, each case
# one CTest space.move_<case> through expect_exit.cmake; each writes its marker "<ID> ok" before its
# fatal call and "returned" after it.
sjport_add_test(NAME space.move SOURCES space/test_move.c LINKS ${proc_switch_links})
set_tests_properties(space.move PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_move_exits space/test_move.c)
sjport_target_defaults(test_space_move_exits)
target_compile_definitions(test_space_move_exits PRIVATE SPACE_MOVE_EXITS)
target_link_libraries(test_space_move_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code 1, the marker and the box's text on stderr, nothing after.
function(sjport_add_move_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.move_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_move_exits>"
            "-DARGS=--filter=move_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.move_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
# A period of 0 keeps the original's error_exit(3FCh) (TA-1.0.1.6 §4.1, §4.6; the issue's decision
# on CP_159 R-1); the others are GD:RL-4's fatals (AD-8).
sjport_add_move_exit(X_1_period_0 "Error code 1020.")
sjport_add_move_exit(X_2_unit_0 "Internal error: planet_orbit_steps_due.")
sjport_add_move_exit(X_3_unit_4 "Internal error: planet_orbit_steps_due.")
sjport_add_move_exit(X_4_due_planet_minus_1 "Internal error: planet_orbit_steps_due.")
sjport_add_move_exit(X_5_due_planet_8 "Internal error: planet_orbit_steps_due.")
sjport_add_move_exit(X_6_advance_planet_8 "Internal error: planet_orbit_advance.")
sjport_add_move_exit(X_7_at_divisor_0 "Internal error: ship_at_planet.")
sjport_add_move_exit(X_8_at_planet_8 "Internal error: ship_at_planet.")
sjport_add_move_exit(X_9_jam_planet_8 "Internal error: planet_in_jam_path.")
sjport_add_move_exit(X_10_leave_planet_8 "Internal error: ship_leave_planet.")
sjport_add_move_exit(X_11_debris_13 "Internal error: ship_collision_test.")
sjport_add_move_exit(X_12_planets_9 "Internal error: ship_at_planet.")

# [DR-1.0.1 #160] game/space's spelljamming and the course autopilot (TA-1.0.1.6 §4.6, §8, AD-6,
# AD-8; GD-1.0.1 PD-67; coding plan CP_160 §4, D-11): space.jam runs spelljam_set_mode, spelljam_start,
# [maintenance #389] ship_turn_to_course, ship_move_update and course_steer_update in virtual
# time, its SS-8 case on SJPORT_GAME_DIR's OPSF.MSH (read at ctest time; skipped without it). It
# links proc.switch's list for the screen modules and engine/events for the printed lines and
# boxes. The fatal paths show a box, so SDL's dummy driver keeps it on stderr and the test's main
# refuses to run without it. The cases that end the process are a second build of the same source
# with SPACE_JAM_EXITS, each case one CTest space.jam_<case> through expect_exit.cmake; each writes
# its marker "<ID> ok" before its fatal call and "returned" after it.
# [DR-1.0.1 #233] A scratch test from #233: SS-8's and MU-8's current games and MU-8's crafted
# installation (coding plan CP_233 §4).
sjport_add_scratch_test(space.jam space_jam SOURCES space/test_jam.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.jam PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_jam_exits space/test_jam.c)
sjport_target_defaults(test_space_jam_exits)
target_compile_definitions(test_space_jam_exits PRIVATE SPACE_JAM_EXITS)
target_link_libraries(test_space_jam_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal on stderr, nothing after.
function(sjport_add_jam_exit case fatal)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.jam_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_jam_exits>"
            "-DARGS=--filter=jam_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fatal}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.jam_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_jam_exit(X_1_manual_no_panel spelljam_start)
sjport_add_jam_exit(X_2_course_combat_no_panel spelljam_start)
# X-3 and X-4 (a ram distance of 0) are space.jam's MU-7: GD-1.0.1 PD-67 (#160 cycle 2).
sjport_add_jam_exit(X_5_leg_2 course_steer_update)
sjport_add_jam_exit(X_6_leg_ff course_steer_update)

# [DR-1.0.1 #161] game/space's crew and ship (TA-1.0.1.6 §4.6, §8, AD-6, AD-8; GD-1.0.1 RL-5, PD-68;
# coding plan CP_161 §4): space.crew runs crew_census, ship_crew_update, ship_speed_update,
# [maintenance #389] crew_heal_travel_days, char_level_up and crew_advance_levels in virtual time,
# each case on a current game of its own in its scratch folder. It links proc.switch's list for the
# screen modules and engine/events for the boxes. The fatal paths show a box, so SDL's dummy driver
# keeps it on stderr and the test's main refuses to run without it. The cases that end the process
# are a second build of the same source with SPACE_CREW_EXITS and its own scratch folder, each case
# one CTest space.crew_<case> through expect_exit.cmake; each writes its marker "<ID> ok" before its
# fatal call and "returned" after it.
sjport_add_scratch_test(space.crew space_crew SOURCES space/test_crew.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.crew PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_crew_exits space/test_crew.c)
sjport_target_defaults(test_space_crew_exits)
target_compile_definitions(test_space_crew_exits PRIVATE SPACE_CREW_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_crew_exits\"")
target_link_libraries(test_space_crew_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1, the marker and the fatal's text on stderr, nothing after.
function(sjport_add_crew_exit case text)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.crew_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_crew_exits>"
            "-DARGS=--filter=crew_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;${text}" "-DSTDERR_LACKS=returned" -P "${expect_exit}")
    set_tests_properties(space.crew_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_crew_exit(X_1_census_no_crw "Internal error: crew_census.")
sjport_add_crew_exit(X_2_census_nobody "Internal error: crew_census.")
sjport_add_crew_exit(X_3_census_block "Error code 48.")
sjport_add_crew_exit(X_4_census_111 "Internal error: crew_census.")
sjport_add_crew_exit(X_5_heal_no_crw "Internal error: crew_heal_travel_days.")
sjport_add_crew_exit(X_6_advance_no_crw "Internal error: crew_advance_levels.")
# [DR-1.0.1 #171] X-11: the census's open fatal with an officer alive (CP_171 §4).
sjport_add_crew_exit(X_11_census_no_crw_alive "Internal error: crew_census.")
sjport_add_crew_exit(X_7_class_3 "Internal error: level_for_experience.")
sjport_add_crew_exit(X_8_class_0 "Internal error: level_for_experience.")
sjport_add_crew_exit(X_9_con_20 "Internal error: char_level_up.")
sjport_add_crew_exit(X_10_con_ff "Internal error: char_level_up.")
# [DR-1.0.1 #247] X-12: mage_learn_level_spells at level 12 (CP_247 §4).
sjport_add_crew_exit(X_12_spells_level_12 "Internal error: mage_learn_level_spells.")

# [DR-1.0.1 #162] game/space's view projection (TA-1.0.1.6 §4.6, §8, AD-6, AD-8; GD-1.0.1 PD-67;
# coding plan CP_162 §4): space.view runs view_project_object, view_project_nearby,
# view_project_sun, view_project_planet, view_sort_insert, view_draw_star and combat_arcs_update on
# a World of its own and a 320 x 200 target, its VP-3 case on SJPORT_GAME_DIR's PLANET2.MSH (read
# at ctest time; skipped without it). It links proc.switch's list for the headers' modules. The
# fatal paths show a box, so SDL's dummy driver keeps it on stderr and the test's main refuses to
# run without it. The cases that end the process are a second build of the same source with
# SPACE_VIEW_EXITS, each case one CTest space.view_<case> through expect_exit.cmake; each writes its
# marker "<ID> ok" before its fatal call and "returned" after it.
sjport_add_test(NAME space.view SOURCES space/test_view.c LINKS ${proc_switch_links})
set_tests_properties(space.view PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_view_exits space/test_view.c)
sjport_target_defaults(test_space_view_exits)
target_compile_definitions(test_space_view_exits PRIVATE SPACE_VIEW_EXITS)
target_link_libraries(test_space_view_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code 1, the marker and the fatal on stderr, nothing after.
function(sjport_add_view_exit case fatal)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.view_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_view_exits>"
            "-DARGS=--filter=view_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fatal}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.view_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_view_exit(X_1_image_null view_project_object)
sjport_add_view_exit(X_2_effect_frame_9 view_project_object)
sjport_add_view_exit(X_3_debris_frame_10 view_project_object)
sjport_add_view_exit(X_4_planet_frame_8 view_project_object)
sjport_add_view_exit(X_5_width_0 view_project_object)
sjport_add_view_exit(X_6_height_0 view_project_object)
sjport_add_view_exit(X_7_planet_index_8 view_project_planet)
sjport_add_view_exit(X_8_planet_size_9 view_project_planet)
sjport_add_view_exit(X_9_order_full view_sort_insert)
sjport_add_view_exit(X_10_entry_33 view_sort_insert)
# A distance of 0 in combat_arcs_update is space.view's AR-6: GD-1.0.1 PD-67 (owner answer, #162).

# [DR-1.0.1 #163] game/space's particles (TA-1.0.1.6 §4.6, §8, AD-6, AD-8; coding plan CP_163 §4):
# space.particles runs space_dust_update, space_dust_draw, jam_streaks_update, jam_streaks_draw,
# debris_spawn, debris_drift_update, debris_bounce_update and speed_text on a World of its own and
# a 320 x 200 target, with no files. It links proc.switch's list for the headers' modules. The
# fatal paths show a box, so SDL's dummy driver keeps it on stderr and the test's main refuses to
# run without it. The cases that end the process are a second build of the same source with
# SPACE_PARTICLES_EXITS, each case one CTest space.particles_<case> through expect_exit.cmake; each
# writes its marker "<ID> ok" before its fatal call and "returned" after it.
sjport_add_test(NAME space.particles SOURCES space/test_particles.c LINKS ${proc_switch_links})
set_tests_properties(space.particles PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_particles_exits space/test_particles.c)
sjport_target_defaults(test_space_particles_exits)
target_compile_definitions(test_space_particles_exits PRIVATE SPACE_PARTICLES_EXITS)
target_link_libraries(test_space_particles_exits PRIVATE utest ${proc_switch_links})
# One case of the exits build: exit code 1, the marker and the fatal on stderr, nothing after.
function(sjport_add_particles_exit case fatal)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.particles_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_particles_exits>"
            "-DARGS=--filter=particles_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: ${fatal}." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.particles_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_particles_exit(X_1_spawn_walk_12 debris_spawn)
sjport_add_particles_exit(X_2_bounce_max_13 debris_bounce_update)

# [DR-1.0.1 #164] game/space's shot impacts (TA-1.0.1.6 §4.6, §8, AD-8; coding plan CP_164 §4):
# [maintenance #389] space.shots runs shot_impacts_update on a crafted World, with no files: what
# reaches the touch test, whose stub returns 0 (C8 extends it to the hits). It links proc.switch's
# list for the headers' modules and engine/events for its observer; SDL's dummy driver keeps a
# fatal's box on stderr and the test's main refuses to run without it. No exits build: no fault is
# reachable behind the stub (CP_164 D-4). [DR-1.0.1 #229] With space_pos_within ported the test
# reaches the hits (coding plan CP_229 §4 S7; TIMEOUT 60 for its seed searches), and the faults
# behind the touch are a second build of the same source with SPACE_SHOTS_EXITS, each case one
# CTest space.shots_X_<n>_<case> through expect_exit.cmake; each writes its marker "<ID> ok" before
# its fatal call and "returned" after it.
sjport_add_test(NAME space.shots SOURCES space/test_shots.c
    LINKS ${proc_switch_links} sj_engine_events)
set_tests_properties(space.shots PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_shots_exits space/test_shots.c)
sjport_target_defaults(test_space_shots_exits)
target_compile_definitions(test_space_shots_exits PRIVATE SPACE_SHOTS_EXITS)
target_link_libraries(test_space_shots_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
function(sjport_add_shots_exit case)
    string(REGEX REPLACE "^([A-Z]+)_([0-9]+)_.*$" "\\1-\\2" id "${case}")
    add_test(NAME space.shots_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_shots_exits>"
            "-DARGS=--filter=shots_exit.${case}" -DEXPECTED=1
            "-DSTDERR_HAS=${id} ok;Internal error: shot_impacts_update." "-DSTDERR_LACKS=returned"
            -P "${expect_exit}")
    set_tests_properties(space.shots_${case} PROPERTIES
        TIMEOUT 60
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_shots_exit(X_1_effect_10)
sjport_add_shots_exit(X_2_effect_minus_1)
sjport_add_shots_exit(X_3_our_weapon_10)
sjport_add_shots_exit(X_4_enemy_crew_144)
sjport_add_shots_exit(X_5_their_weapon_10)
sjport_add_shots_exit(X_6_crew_120)
sjport_add_shots_exit(X_7_officer_10)
sjport_add_shots_exit(X_8_their_weapon_minus_1)

# [DR-1.0.1 #146] game/space's SF3 entry, loop and screen set-up (TA-1.0.1.6 §4.3-§4.5, §8; coding
# plan CP_146 §4): space.screen runs sf3_main, game_run, game_loop, the set-up and the teardown
# [maintenance #389] with the anchor's handler, its sandbox cases on SJPORT_GAME_DIR (read at ctest time; each skipped
# without it), SM-1 and SM-2 first in real time and the rest in virtual time; TRC_1 exists only
# under SJPORT_TRACE. It links proc.switch's list for the screen modules. The fatal paths show a
# box, so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it. The
# cases that end the process are a second build of the same source with SPACE_SCREEN_EXITS and its
# own scratch folder of crafted installations, each case one CTest space.screen_<case> through
# expect_exit.cmake.
# [DR-1.0.1 #229] engine/events for the anchor's observer (coding plan CP_229 §4 SC).
sjport_add_scratch_test(space.screen space_screen SOURCES space/test_screen.c
    LINKS ${proc_switch_links} sj_engine_events)
# [DR-1.0.1 #147] GN-8 reads P4.11's S1.GSF from SJ_decomp's traces/p411 (SJ_DECOMP_DIR, the
# sj_decomp path above; coding plan CP_147 §4), skipped without it.
target_compile_definitions(test_space_screen PRIVATE "SJ_DECOMP_DIR=\"${sj_decomp}\"")
set_tests_properties(space.screen PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_screen_exits space/test_screen.c)
sjport_target_defaults(test_space_screen_exits)
target_compile_definitions(test_space_screen_exits PRIVATE SPACE_SCREEN_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_screen_exits\"")
target_link_libraries(test_space_screen_exits PRIVATE utest ${proc_switch_links} sj_engine_events)
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_screen_exit case)
    add_test(NAME space.screen_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_screen_exits>"
            "-DARGS=--filter=screen_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(space.screen_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
sjport_add_screen_exit(X_1_four_buttons "-DSTDERR_HAS=Internal error: sysmenu_load.")
sjport_add_screen_exit(X_2_slider_third "-DSTDERR_HAS=Internal error: sysmenu_load.")
sjport_add_screen_exit(X_3_empty "-DSTDERR_HAS=Internal error: sysmenu_load.")
# [DR-1.0.1 #147] [DR-1.0.1 #161] X-4 and X-5 run game_new on a crafted SHIPS.SHI, OFFSET.DAT and
# YOFFSET.DAT (coding plan CP_147 §4) and, from #161, a current game's DEFAULT.CRW; the failure is
# armed before the call by the allocations' count, game_new reaching no anchor (no hook line:
# [maintenance #389] test_screen.c's hook prints one for the anchor alone), the
# census's block not failing (coding plan CP_161 §4). X-7 fails that block: its error_exit(30h).
# [DR-1.0.1 #352] $<SEMICOLON> keeps a list one argument through the helper's ARGN (CP_352 S2).
sjport_add_screen_exit(X_4_save_sf
    "-DSTDERR_HAS=Internal error: wildspace_screen_init."
    "-DSTDERR_LACKS=hook:$<SEMICOLON>Error code 48.")
sjport_add_screen_exit(X_5_save_op
    "-DSTDERR_HAS=Internal error: wildspace_screen_init."
    "-DSTDERR_LACKS=hook:$<SEMICOLON>Error code 48.")
sjport_add_screen_exit(X_6_no_panel "-DSTDERR_HAS=Internal error: sysmenu_free.")
sjport_add_screen_exit(X_7_census_block "-DSTDERR_HAS=Error code 48."
    "-DSTDERR_LACKS=hook:$<SEMICOLON>Internal error")

# [DR-1.0.1 #148] game/space's start modes (TA-1.0.1.6 §4.4, §8, AD-7, AD-8; coding plan CP_148
# [maintenance #389] §4): space.start runs apply_start_mode in virtual time on scratch save
# folders and current games, its sandbox cases on SJPORT_GAME_DIR's S1 and S3 (read at ctest time;
# each skipped without it). It links proc.switch's list for the screen modules and persist. The
# fatal paths show a box, so SDL's dummy driver keeps it on stderr and the test's main refuses to
# run without it. The cases that end the process are a second build of the same source with
# SPACE_START_EXITS and its own scratch folder, each case one CTest space.start_<case> through
# expect_exit.cmake.
sjport_add_scratch_test(space.start space_start SOURCES space/test_start.c
    LINKS ${proc_switch_links} sj_persist)
set_tests_properties(space.start PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
add_executable(test_space_start_exits space/test_start.c)
sjport_target_defaults(test_space_start_exits)
target_compile_definitions(test_space_start_exits PRIVATE SPACE_START_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/space_start_exits\"")
target_link_libraries(test_space_start_exits PRIVATE utest ${proc_switch_links} sj_persist)
# One case of the exits build: exit code 1 and stderr through expect_exit.cmake (ARGN: its options).
function(sjport_add_start_exit case)
    add_test(NAME space.start_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_space_start_exits>"
            "-DARGS=--filter=start_exit.${case}" -DEXPECTED=1 ${ARGN} -P "${expect_exit}")
    set_tests_properties(space.start_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED test_scratch)
endfunction()
# [DR-1.0.1 #191] X-1's installation is an empty scratch folder: the real requester's FILEREQ.BTN
# fatal shows if the panel's fatal does not come first (coding plan CP_191 §4).
sjport_add_start_exit(X_1_no_panel "-DSTDERR_HAS=Internal error: apply_start_mode."
    "-DSTDERR_LACKS=FILEREQ.BTN")
# [DR-1.0.1 #339] X_2_handoff, C11's stub, moved to space.handoff as HX_2 (coding plan CP_339 D-7).

# [DR-1.0.1 #45] engine/trace's files, the traced forms, engine/tick's SJ_TRACE_FN and
# app_dispatch's runs (TA-1.0.1.1 §4.6, §4.7, §8; coding plan CP_45 S5). Its cases write under the
# scratch folder; dispatch_runs runs the dispatcher, whose fatal paths show a box, so SDL's dummy
# driver keeps it on stderr and the test's main refuses to run without it. 60 s for the capacity
# and allocation-failure workloads.
sjport_add_scratch_test(trace.files trace_files SOURCES trace/test_files.c
    LINKS sj_app sj_engine_trace sj_engine_util sj_engine_tick sj_engine_input sj_engine_proc
        sj_host)
set_tests_properties(trace.files PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

# [DR-1.0.1 #46] The replay mode (TA-1.0.1.1 §4.9, §8; coding plan CP_46 §4, S6), built only with
# SJPORT_REPLAY. app.replay runs its cases in process with fake entries; its fatal paths show a box,
# so SDL's dummy driver keeps it on stderr and the test's main refuses to run without it; 120 s for
# its many replays. The same executable, with --replay first, is the replay program of the process
# tests: an end terminates, two runs compare, and the BIOS state must be first used by the replay
# (#38's note), so those need fresh processes. Each run goes through expect_exit.cmake, each check
# through check_replay.cmake; the expected bytes are CMake and C literals, since core.autocrlf would
# turn committed text files CRLF.
if(SJPORT_REPLAY)
    # [DR-1.0.1 #61] [DR-1.0.1 #75] [DR-1.0.1 #84] The stores' cases use the file layer
    # (TA-1.0.1.2 §4.5.3; coding plan CP_61 S5); the domain events' cases engine/events' header
    # (coding plan CP_75 D-8); REP-6 engine/gui's gui_message_box and the headers gui.h includes,
    # engine/anim and engine/draw (coding plan CP_84 S6).
    sjport_add_scratch_test(app.replay app_replay SOURCES app/test_replay.c
        LINKS sj_app sj_engine_input sj_engine_tick sj_engine_proc sj_engine_trace
            sj_engine_util sj_engine_files sj_engine_content sj_engine_events sj_host
            sj_engine_text sj_engine_gui sj_engine_anim sj_engine_draw # [DR-1.0.1 #78] CP_78 REP-5
            sj_persist sj_game_world # [DR-1.0.1 #184] the saves' cases build and read save files
            sj_audio) # [DR-1.0.1 #377] the det entries' OTC 2 writes and plays a built song
    set_tests_properties(app.replay PROPERTIES
        TIMEOUT 120
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

    set(check_replay "${CMAKE_CURRENT_SOURCE_DIR}/app/check_replay.cmake")
    set(replay_data "${CMAKE_CURRENT_SOURCE_DIR}/app/replay_data")
    # One replay run: <program> --replay tests/app/<script> --install unused --data replay_data
    # --out <scratch>/<out>, its exit code and stderr checked; ARGN: more expect_exit.cmake options.
    function(sjport_add_replay_run name program script out expected)
        set(args --replay "${CMAKE_CURRENT_SOURCE_DIR}/app/${script}" --install unused
            --data "${replay_data}" --out "${test_scratch}/${out}")
        add_test(NAME ${name}
            COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=${program}" "-DARGS=${args}"
                -DEXPECTED=${expected} ${ARGN} -P "${expect_exit}")
        set_tests_properties(${name} PROPERTIES
            TIMEOUT 60
            ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
            FIXTURES_REQUIRED test_scratch)
    endfunction()
    # One check of check_replay.cmake after the runs of fixture.
    function(sjport_add_replay_check name case fixture)
        add_test(NAME ${name}
            COMMAND "${CMAKE_COMMAND}" -DCASE=${case} -DTRACE=${SJPORT_TRACE}
                "-DDATA=${replay_data}" ${ARGN} -P "${check_replay}")
        set_tests_properties(${name} PROPERTIES
            TIMEOUT 30
            FIXTURES_REQUIRED ${fixture})
    endfunction()

    # Two runs of one script write identical files (GD:AC-31's mechanism; TA-1.0.1.1 §7).
    set(det_program "$<TARGET_FILE:test_app_replay>")
    sjport_add_replay_run(app.replay_det_a "${det_program}" replay_det.txt replay_det_a 0)
    sjport_add_replay_run(app.replay_det_b "${det_program}" replay_det.txt replay_det_b 0)
    set_tests_properties(app.replay_det_a app.replay_det_b PROPERTIES
        FIXTURES_SETUP replay_det)
    sjport_add_replay_check(app.replay_det_check det replay_det
        "-DA=${test_scratch}/replay_det_a" "-DB=${test_scratch}/replay_det_b")

    # end at tick 0: the finish before the first entry.
    sjport_add_replay_run(app.replay_end_zero "${det_program}" replay_end0.txt replay_end_zero 0)
    set_tests_properties(app.replay_end_zero PROPERTIES FIXTURES_SETUP replay_end_zero)
    sjport_add_replay_check(app.replay_end_zero_check end_zero replay_end_zero
        "-DA=${test_scratch}/replay_end_zero")

    # A second fatal is proc_terminate(1): no finish, no replay.json, no trace file.
    sjport_add_replay_run(app.replay_second_fatal "${det_program}" replay_second_fatal.txt
        replay_second_fatal 1 "-DSTDERR_HAS=Internal error: first."
        "-DSTDERR_LACKS=Internal error: second.")
    set_tests_properties(app.replay_second_fatal PROPERTIES FIXTURES_SETUP replay_second_fatal)
    sjport_add_replay_check(app.replay_second_fatal_check second_fatal replay_second_fatal
        "-DA=${test_scratch}/replay_second_fatal")

    # [DR-1.0.1 #377] The det entries' OTC with our type 2 plays a built song from port time 0 and
    # waits with no Mel call until end 5: music.tsv's event and end rows come from the finish's last
    # sync (TA-1.0.1.12 §5 step 5; coding plan CP_377 D-10, RP-1).
    sjport_add_replay_run(app.replay_music "${det_program}" replay_music.txt replay_music 0)
    set_tests_properties(app.replay_music PROPERTIES FIXTURES_SETUP replay_music)
    sjport_add_replay_check(app.replay_music_check music replay_music
        "-DA=${test_scratch}/replay_music")

    # The real sjport: its SF3 stub's fatal at tick 0, twice, with identical outputs. [DR-1.0.1
    # #108] It starts SF3, as sj_main is SJ's entry now (TA-1.0.1.4 AD-13; coding plan CP_108 D-5).
    # [DR-1.0.1 #146] It starts OTC, whose stub remains until C10: sf3_main is SF3's entry now and
    # starts with lib_init, which a run without an installation cannot pass (coding plan CP_146
    # D-9). [DR-1.0.1 #302] otc_main is OTC's real entry now: without an installation its
    # lib_init(3) stops at the first font; the runs keep their names, the only run of the real
    # otc_main through the real dispatcher (coding plan CP_302 D-10, R-9).
    sjport_add_replay_run(app.sjport_replay_stub_a "$<TARGET_FILE:sjport>" replay_stub.txt
        replay_stub_a 1 "-DSTDERR_HAS=Cannot read the game file TINY.FNT.")
    sjport_add_replay_run(app.sjport_replay_stub_b "$<TARGET_FILE:sjport>" replay_stub.txt
        replay_stub_b 1 "-DSTDERR_HAS=Cannot read the game file TINY.FNT.")
    set_tests_properties(app.sjport_replay_stub_a app.sjport_replay_stub_b PROPERTIES
        FIXTURES_SETUP replay_stub)
    sjport_add_replay_check(app.sjport_replay_stub_check stub replay_stub
        "-DA=${test_scratch}/replay_stub_a" "-DB=${test_scratch}/replay_stub_b")
    # [DR-1.0.1 #323] A replay never reads SJPORT_START (TA-1.0.1.10 AD-16; coding plan CP_323 D-3,
    # D-5): with a malformed value, which the normal path would end with exit 3, the stub run ends as
    # before.
    sjport_add_replay_run(app.start_env_replay_ignores "$<TARGET_FILE:sjport>" replay_stub.txt
        replay_start_env 1 "-DSTDERR_HAS=Cannot read the game file TINY.FNT."
        "-DSTDERR_LACKS=SJPORT_START")
    set_tests_properties(app.start_env_replay_ignores PROPERTIES
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SJPORT_START=x")

    # [DR-1.0.1 #108] app.sjport_reaches_sf3_main (TA-1.0.1.4 AD-13; coding plan CP_108 D-6, D-7,
    # D-9, D-10): the real sjport from SJ's entry in replay mode, on replay_sf3_main.txt (Space in
    # the intro and the sequence, P at the title), ending in SF3's stub with exit 1: SJ's whole path
    # up to E1, with GD:PD-8's missing prompt. A replay runs no first start and no game file is
    # committed, so its --install is SJPORT_GAME_DIR (read at ctest time; skipped without it) and
    # its --data the sandbox the fixture app.sjport_sf3_main_driver prepares from it in its own
    # scratch folder, as app.first_start_driver does; the fixture requires the sandbox's
    # DEFAULT.PTY in current/, without which PLAY GAME stops at "YOU MUST CREATE A CAPTAIN".
    # [DR-1.0.1 #146] TA-1.0.1.6 §8's first form (coding plan CP_146 §4 AR): SF3 now starts and
    # ends at the first stub on its path, never at sf3_main's. [DR-1.0.1 #147] With game_new
    # ported (coding plan CP_147 §4 AR), that is game_new's first callee, clock_set_rate.
    # [DR-1.0.1 #150] With the clock and the air ported (coding plan CP_150 §4 AR), SF3's path
    # ends at game_new's first remaining stub, planet_orbit_advance. [DR-1.0.1 #159] With the
    # planets ported (coding plan CP_159 D-14), game_new's first remaining stub is crew_census.
    # [DR-1.0.1 #161] With the crew ported (coding plan CP_161 §4), game_new and the set-up call no
    # stub: SF3's path ends at the first frame's first stub, combat_arcs_update. [DR-1.0.1 #162] With
    # the projection ported (coding plan CP_162 §4), the first frame's first remaining stub is
    # space_dust_draw (the replay's first spawn roll misses: no debris_spawn). [DR-1.0.1 #163] With
    # the particles, the frame strip and the panel ported (coding plan CP_163 §4), it is
    # shot_impacts_update. [DR-1.0.1 #164] With the shot impacts ported, PLAY GAME's path reaches no
    # stub: TA-1.0.1.6 §8's second form (coding plan CP_164 D-6). The replay takes the bow view
    # and ends with Ctrl+Shift+Esc, the window close's exit 2 (TA-1.0.1.1 §4.2, the replay having no
    # close command); stderr alone cannot show that SF3 ran, so the fixture sjport_reaches_sf3_main
    # feeds app.sjport_reaches_sf3_main_check (check_replay.cmake's case sf3_main: replay.json's
    # finish, switch and shots, and the SF3 run's functions).
    set(sf3_main_driver_out "${test_scratch}/app_sjport_sf3_main_driver")
    add_test(NAME app.sjport_sf3_main_driver
        COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}" "-DREPO=${PROJECT_SOURCE_DIR}"
            "-DSJ_DECOMP=${sj_decomp}" "-DOUT=${sf3_main_driver_out}"
            -DNAME=app.sjport_sf3_main_driver -DREQUIRE=current/DEFAULT.PTY
            "-DREFERENCE=${sj_reference}" -P "${CMAKE_CURRENT_SOURCE_DIR}/app/first_start_driver.cmake")
    set_tests_properties(app.sjport_sf3_main_driver PROPERTIES
        TIMEOUT 120
        FIXTURES_REQUIRED test_scratch
        FIXTURES_SETUP sjport_sf3_main_driver)
    set(args --replay "${CMAKE_CURRENT_SOURCE_DIR}/app/replay_sf3_main.txt"
        --data "${sf3_main_driver_out}/port/sandbox"
        --out "${test_scratch}/sjport_reaches_sf3_main")
    add_test(NAME app.sjport_reaches_sf3_main
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport>" "-DARGS=${args}"
            -DINSTALL_ENV=SJPORT_GAME_DIR -DEXPECTED=2
            "-DSTDERR_HAS=host_show_window: client at;app_dispatch: quit 2"
            "-DSTDERR_LACKS=Cannot read the game file;Internal error;proc_fatal"
            -P "${expect_exit}")
    set_tests_properties(app.sjport_reaches_sf3_main PROPERTIES
        TIMEOUT 60
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
        FIXTURES_REQUIRED "test_scratch;sjport_sf3_main_driver"
        FIXTURES_SETUP sjport_reaches_sf3_main
        SKIP_REGULAR_EXPRESSION "SKIPPED:")
    sjport_add_replay_check(app.sjport_reaches_sf3_main_check sf3_main sjport_reaches_sf3_main
        "-DA=${test_scratch}/sjport_reaches_sf3_main" -DINSTALL_ENV=SJPORT_GAME_DIR)
    set_tests_properties(app.sjport_reaches_sf3_main_check PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIPPED:")

    # Any other argument: the problem and the usage, exit code 3, before the host starts.
    add_test(NAME app.sjport_replay_usage
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport>" -DARGS=--bogus -DEXPECTED=3
            "-DSTDERR_HAS=usage: sjport --replay" "-DSTDERR_LACKS=Internal error"
            -P "${expect_exit}")
    set_tests_properties(app.sjport_replay_usage PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
else()
    # [DR-1.0.1 #46] [DR-1.0.1 #60] Without SJPORT_REPLAY the arguments are ignored (TA-1.0.1.1
    # §4.2 app_main). #60 (TA-1.0.1.2 §6, §8, AD-11; coding plan CP_60 D-11): SDL cannot start, so
    # the run ends in app_start with exit 1, before start-up, which in msvc-release would read the
    # machine's GOG installation and create SJ_port_data beside sjport: neither usage nor a fatal
    # on stderr, and nothing beside sjport.
    add_test(NAME app.sjport_ignores_arguments
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport>" "-DARGS=--replay;x;--bogus"
            -DEXPECTED=1 "-DSTDERR_LACKS=usage:;Internal error" "-DABSENT=${sjport_data_beside}"
            -P "${expect_exit}")
    set_tests_properties(app.sjport_ignores_arguments PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=nosuchdriver;SDL_FILE_DIALOG_DRIVER=none"
        ENVIRONMENT_MODIFICATION "SJPORT_START=unset:") # [DR-1.0.1 #323] CP_323 D-5
endif()

# [DR-1.0.1 #37] The exit paths end the process inside a case: a second build of the same source
# with its switch_exit suite, each case one CTest through expect_exit.cmake (CP_37 R-6).
add_executable(test_proc_switch_exits proc/test_switch.c)
sjport_target_defaults(test_proc_switch_exits)
# [DR-1.0.1 #77] Its own scratch folder (coding plan CP_77 D-11).
target_compile_definitions(test_proc_switch_exits PRIVATE PROC_SWITCH_EXITS
    "SJPORT_TEST_SCRATCH=\"${test_scratch}/proc_switch_exits\"")
target_link_libraries(test_proc_switch_exits PRIVATE utest ${proc_switch_links})
function(sjport_add_switch_exit case expected)
    add_test(NAME proc.switch_${case}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:test_proc_switch_exits>"
            "-DARGS=--filter=switch_exit.${case}" -DEXPECTED=${expected} ${ARGN}
            -P "${expect_exit}")
    set_tests_properties(proc.switch_${case} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
endfunction()
sjport_add_switch_exit(second_fatal 1
    "-DSTDERR_HAS=Internal error: first." "-DSTDERR_LACKS=Cannot read the game file")
sjport_add_switch_exit(exit_no_dispatcher 3 "-DSTDERR_HAS=handler ran")
sjport_add_switch_exit(exec_no_dispatcher 1 "-DSTDERR_HAS=Internal error: proc_exec.")
sjport_add_switch_exit(terminate 4 "-DSTDERR_LACKS=handler ran")
sjport_add_switch_exit(fatal_after_dispatch 1
    "-DSTDERR_HAS=Internal error: later." "-DSTDERR_LACKS=Cannot read the game file")
sjport_add_switch_exit(quit_after_dispatch 2)

# [DR-1.0.1 #34] [DR-1.0.1 #35] [DR-1.0.1 #37] [DR-1.0.1 #38] [DR-1.0.1 #39] [DR-1.0.1 #40]
# [DR-1.0.1 #42] [DR-1.0.1 #43] [DR-1.0.1 #84] sjport_probe: C1's runtime-check program, never
# shipped (TA-1.0.1.1 §4.11, AD-17); a console program in every preset; one source per mode. From #37 its modes run as
# its SJ entry through app_start and app_dispatch, so it links app and engine/proc beside host; from
# #38 its input mode reads the ring through engine/input; from #39 its clock mode runs engine/tick;
# from #40 its fade mode and input's picture and cursor run engine/draw; from #42 its modules mode
# calls game/shared's lib_init and reads engine/util's stream. From #43 every verdict goes through
# probe.c's one path and exit rule, probe.tsv starts with the env rows and ends with
# "<mode> exit <code>", and SJPORT_PROBE_FAIL injects a fail (coding plan CP_43 D-2-D-4). No CTest
# judges clock's or fade's wall-time bands, which are runtime checks (coding plans CP_39 S5, CP_40
# S7); probe.fail_fade runs fade only for an injected fail, whose exit code does not depend on them.
# [DR-1.0.1 #84] The gui mode (TA-1.0.1.3 §4.12; coding plan CP_84 S8): probe_gui.c, engine/gui,
# engine/anim and engine/files.
# [DR-1.0.1 #379] The sound mode (TA-1.0.1.12 §4.10; coding plan CP_379 S4): probe_sound.c and
# audio, linked by name since the mode calls Mel itself.
add_executable(sjport_probe
    probe/probe.c probe/probe_input.c probe/probe_clock.c probe/probe_fade.c
    probe/probe_modules.c probe/probe_gui.c probe/probe_sound.c)
sjport_target_defaults(sjport_probe)
# [DR-1.0.1 #77] engine/text's synthetic fonts and engine/content's installation for the modules
# mode's lib_init (TA-1.0.1.3 AD-13; coding plan CP_77 D-11, S8).
# [DR-1.0.1 #96] game/world for shared.h's include of world.h (coding plan CP_96 D-12).
target_link_libraries(sjport_probe PRIVATE
    sj_app sj_game_shared sj_engine_draw sj_engine_tick sj_engine_proc sj_engine_input
    sj_engine_util sj_engine_text sj_engine_content sj_host sj_engine_gui sj_engine_anim
    sj_engine_files sj_game_world)
# [DR-1.0.1 #379] Mel's calls for the sound mode (CP_379 S4).
target_link_libraries(sjport_probe PRIVATE sj_audio)

# [DR-1.0.1 #84] The gui mode without SJPORT_GAME_DIR: the usage error before anything starts,
# exit 2, no probe.tsv (TA-1.0.1.3 §4.12; coding plan CP_84 PRB-1).
add_test(NAME probe.gui_needs_game_dir
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport_probe>"
        "-DARGS=gui;--out;${test_scratch}/probe_gui" -DEXPECTED=2
        "-DSTDERR_HAS=gui needs SJPORT_GAME_DIR" "-DABSENT=${test_scratch}/probe_gui/probe.tsv"
        -P "${expect_exit}")
set_tests_properties(probe.gui_needs_game_dir PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    ENVIRONMENT_MODIFICATION "SJPORT_GAME_DIR=unset:"
    FIXTURES_REQUIRED test_scratch)

# [DR-1.0.1 #379] The sound mode without SJPORT_GAME_DIR: as gui's, exit 2, no probe.tsv (coding
# plan CP_379 D-1, PS-1).
add_test(NAME probe.sound_needs_game_dir
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport_probe>"
        "-DARGS=sound;--out;${test_scratch}/probe_sound_no_game" -DEXPECTED=2
        "-DSTDERR_HAS=sound needs SJPORT_GAME_DIR"
        "-DABSENT=${test_scratch}/probe_sound_no_game/probe.tsv" -P "${expect_exit}")
set_tests_properties(probe.sound_needs_game_dir PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    ENVIRONMENT_MODIFICATION "SJPORT_GAME_DIR=unset:"
    FIXTURES_REQUIRED test_scratch)

# [DR-1.0.1 #379] The sound mode with SDL_AUDIO_DRIVER naming no driver (GD:AC-12's last clause;
# coding plan CP_379 D-9, PS-2, PS-3): on a scratch installation of the four files it checks (their
# bytes never read, Mel being silent; one name in lower case, as lookups ignore case), Mel silent,
# the song's time skipped, both effects called, every call returned, no fatal, exit 0 in seconds.
# It names its own driver, so it stays out of the #374 dummy list below.
set(probe_sound_game "${test_scratch}/probe_sound_game")
add_test(NAME probe.sound_silent
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport_probe>"
        "-DARGS=sound;--out;${test_scratch}/probe_sound_silent" -DEXPECTED=0
        "-DFILES=${probe_sound_game}/st6_gr1.xmi;${probe_sound_game}/STDPATCH.AD;${probe_sound_game}/6.VOC;${probe_sound_game}/4.VOC"
        "-DSTDERR_LACKS=proc_fatal;Internal error;Cannot read" -P "${expect_exit}")
set_tests_properties(probe.sound_silent PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=nosuchdriver;SJPORT_GAME_DIR=${probe_sound_game}"
    FIXTURES_REQUIRED test_scratch
    FIXTURES_SETUP probe_sound_silent)
add_test(NAME probe.sound_silent_output
    COMMAND "${CMAKE_COMMAND}" -E cat "${test_scratch}/probe_sound_silent/probe.tsv")
set_tests_properties(probe.sound_silent_output PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION
        "check\tinstallation\tpass[^\n]*\n.*sound\tdevice\tsilent\r?\n.*check\tsong_time\tskip[^\n]*\n.*check\tphases\tskip[^\n]*\n.*sound\teffect\t6 [^\n]*\n.*sound\teffect\t4 [^\n]*\n.*check\tsilent\tpass[^\n]*\n.*sound\tend\tdone\r?\n.*sound\texit\t0"
    FAIL_REGULAR_EXPRESSION "\tfail"
    FIXTURES_REQUIRED probe_sound_silent)

# [DR-1.0.1 #379] The sound mode on an installation that lacks 4.VOC, the last file it checks: the
# installation check fails naming it alone, Mel never starts, exit 1 (coding plan CP_379 D-2,
# PS-4). Its own scratch folder, the first three files in it.
set(probe_sound_partial "${test_scratch}/probe_sound_partial")
add_test(NAME probe.sound_installation
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport_probe>"
        "-DARGS=sound;--out;${test_scratch}/probe_sound_installation" -DEXPECTED=1
        "-DFILES=${probe_sound_partial}/ST6_GR1.XMI;${probe_sound_partial}/STDPATCH.AD;${probe_sound_partial}/6.VOC"
        "-DSTDERR_LACKS=proc_fatal;Internal error" -P "${expect_exit}")
set_tests_properties(probe.sound_installation PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SJPORT_GAME_DIR=${probe_sound_partial}"
    FIXTURES_REQUIRED test_scratch
    FIXTURES_SETUP probe_sound_installation)
add_test(NAME probe.sound_installation_output
    COMMAND "${CMAKE_COMMAND}" -E cat "${test_scratch}/probe_sound_installation/probe.tsv")
set_tests_properties(probe.sound_installation_output PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "check\tinstallation\tfail missing: 4\\.VOC\r?\n.*sound\texit\t1"
    FAIL_REGULAR_EXPRESSION "sound\tdevice"
    FIXTURES_REQUIRED probe_sound_installation)

# [DR-1.0.1 #34] The window mode headless for 70 palette steps. The non-ASCII --out folder exists
# only if host_run_main passed UTF-8 arguments through to host_make_dirs (TA-1.0.1.1 §4.1
# Process).
set(probe_out "${test_scratch}/probe_λ")
add_test(NAME probe.window_runs
    COMMAND sjport_probe window --frames 70 --out "${probe_out}")
set_tests_properties(probe.window_runs PROPERTIES
    TIMEOUT 30
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED test_scratch
    FIXTURES_SETUP probe_window)
add_test(NAME probe.window_output COMMAND "${CMAKE_COMMAND}" -E cat "${probe_out}/probe.tsv")
set_tests_properties(probe.window_output PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "end\tframes"
    FIXTURES_REQUIRED probe_window)
# [DR-1.0.1 #43] The env rows right after the header, in order, as the dummy driver gives them
# (its display's name is SDL's number for it), and the exit row (coding plan CP_43 D-2, D-4, §4).
add_test(NAME probe.env_output COMMAND "${CMAKE_COMMAND}" -E cat "${probe_out}/probe.tsv")
set_tests_properties(probe.env_output PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION
        "mode\tkey\tvalue\r?\nenv\tdriver\tdummy\r?\nenv\trenderer\tsoftware\r?\nenv\tdisplay\t1024x768 [^\r\n]+\r?\nenv\trefresh\tunknown\r?\nenv\tcores\t[1-9][0-9]*\r?\nwindow\tstart"
    FIXTURES_REQUIRED probe_window)
add_test(NAME probe.window_exit_output
    COMMAND "${CMAKE_COMMAND}" -E cat "${probe_out}/probe.tsv")
set_tests_properties(probe.window_exit_output PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "window\texit\t0"
    FIXTURES_REQUIRED probe_window)

# [DR-1.0.1 #35] The input mode's scripted checks, headless (maximize and restore skip under the
# dummy driver); its probe.tsv must end closed with no failed check (coding plan CP_35 §4).
add_test(NAME probe.input_auto
    COMMAND sjport_probe input --auto --out "${test_scratch}/probe_input")
set_tests_properties(probe.input_auto PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED test_scratch
    FIXTURES_SETUP probe_input)
add_test(NAME probe.input_output
    COMMAND "${CMAKE_COMMAND}" -E cat "${test_scratch}/probe_input/probe.tsv")
set_tests_properties(probe.input_output PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "end\tclosed"
    FAIL_REGULAR_EXPRESSION "\tfail"
    FIXTURES_REQUIRED probe_input)
# [DR-1.0.1 #38] The ring checks ran: the last one (ring_focus) passed, so a run without them
# fails (coding plan CP_38 S7, A4); probe.input_output fails any of them.
add_test(NAME probe.input_ring_output
    COMMAND "${CMAKE_COMMAND}" -E cat "${test_scratch}/probe_input/probe.tsv")
set_tests_properties(probe.input_ring_output PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "check\tring_focus\tpass"
    FIXTURES_REQUIRED probe_input)
# [DR-1.0.1 #40] The drawn cursor's check ran and passed, so a run without it fails (coding plan
# CP_40 S8); probe.input_output fails any failed check.
add_test(NAME probe.input_cursor_output
    COMMAND "${CMAKE_COMMAND}" -E cat "${test_scratch}/probe_input/probe.tsv")
set_tests_properties(probe.input_cursor_output PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "check\tcursor\tpass"
    FIXTURES_REQUIRED probe_input)

# [DR-1.0.1 #42] The modules mode headless for four entries: A, B, A, B through three switches, each
# entry's checks of the program image, the kept screen and DAC, the mode set and lib_init's slots;
# its probe.tsv must end its four entries with no failed check (coding plan CP_42 §4).
add_test(NAME probe.modules_runs
    COMMAND sjport_probe modules --frames 4 --out "${test_scratch}/probe_modules")
set_tests_properties(probe.modules_runs PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy"
    FIXTURES_REQUIRED test_scratch
    FIXTURES_SETUP probe_modules)
add_test(NAME probe.modules_output
    COMMAND "${CMAKE_COMMAND}" -E cat "${test_scratch}/probe_modules/probe.tsv")
set_tests_properties(probe.modules_output PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "modules\tend\t4 entries"
    FAIL_REGULAR_EXPRESSION "\tfail"
    FIXTURES_REQUIRED probe_modules)

# [DR-1.0.1 #43] probe.h's pure rules: the exit rule and the rate verdict (coding plan CP_43 §4).
# [DR-1.0.1 #379] And the sound mode's song, driver and phases rules (coding plan CP_379 D-7, PR).
sjport_add_test(NAME probe.rules SOURCES probe/test_rules.c)

# [DR-1.0.1 #43] One injected fail per mode (SJPORT_PROBE_FAIL, coding plan CP_43 D-3, §4): the run
# ends as usual and exits 1 through the exit rule, its exit row says so, and no other verdict
# fails. Each run goes through expect_exit.cmake (ARGN: the probe's arguments before --out), each
# probe.tsv through a cat with one PASS and some FAIL expressions (ARGN).
function(sjport_add_probe_fail name verdict expected)
    set(args ${ARGN} --out "${test_scratch}/probe_fail_${name}")
    add_test(NAME probe.fail_${name}
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:sjport_probe>" "-DARGS=${args}"
            -DEXPECTED=${expected} -P "${expect_exit}")
    set_tests_properties(probe.fail_${name} PROPERTIES
        TIMEOUT 60
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SJPORT_PROBE_FAIL=${verdict}"
        FIXTURES_REQUIRED test_scratch
        FIXTURES_SETUP probe_fail_${name})
endfunction()
function(sjport_add_probe_fail_output name pass)
    add_test(NAME probe.fail_${name}_output
        COMMAND "${CMAKE_COMMAND}" -E cat "${test_scratch}/probe_fail_${name}/probe.tsv")
    set_tests_properties(probe.fail_${name}_output PROPERTIES
        TIMEOUT 30
        PASS_REGULAR_EXPRESSION "${pass}"
        FAIL_REGULAR_EXPRESSION "${ARGN}"
        FIXTURES_REQUIRED probe_fail_${name})
endfunction()
# input --auto: keys alone fails, not ring_keys (exact names) nor any other check.
sjport_add_probe_fail(input_auto keys 1 input --auto)
sjport_add_probe_fail_output(input_auto "check\tkeys\tfail[^\n]*\\(injected\\)"
    "ring_keys\tfail" "check\tbuttons\tfail" "input\texit\t0")
# Interactive input: its geometry row is a verdict now.
sjport_add_probe_fail(input geometry 1 input --frames 3)
sjport_add_probe_fail_output(input "input\tgeometry\tfail" "input\texit\t0")
# modules: both entries' slots fail, the run still ends its entries, and image stays a pass.
sjport_add_probe_fail(modules slots 1 modules --frames 2)
sjport_add_probe_fail_output(modules "modules\tend\t2 entries" "check\timage\tfail"
    "modules\texit\t0")
# fade: the injected mode_set stands whatever the wall-time bands give.
sjport_add_probe_fail(fade mode_set 1 fade)
sjport_add_probe_fail_output(fade "check\tmode_set\tfail" "fade\texit\t0")
# A name no verdict has injects nothing.
sjport_add_probe_fail(none nosuchcheck 0 modules --frames 2)

# [DR-1.0.1 #374] Every CTest that runs sjport or sjport_probe opens audio on SDL's dummy driver, so
# no test plays the game's music through the machine's device (TA-1.0.1.12 §8; coding plan CP_374
# S7, D-14). A name not registered in this build type is passed over. A later CTest that runs either
# program joins the list.
foreach(name app.sjport_reaches_sj_main_cancel app.sjport_reaches_sj_main_create_fail
        app.sjport_reports_sdl_failure app.start_env_malformed app.start_env_our_type
        app.start_env_enemy_type app.start_env_release_ignores app.start_env_replay_ignores
        app.sjport_replay_stub_a app.sjport_replay_stub_b app.sjport_sf3_main_driver
        app.sjport_reaches_sf3_main app.sjport_reaches_sf3_main_check app.sjport_replay_usage
        app.sjport_ignores_arguments probe.gui_needs_game_dir probe.window_runs probe.input_auto
        probe.modules_runs probe.fail_input_auto probe.fail_input probe.fail_modules
        probe.fail_fade probe.fail_none
        # [DR-1.0.1 #379] probe.sound_silent names nosuchdriver itself (CP_379 D-9).
        probe.sound_needs_game_dir probe.sound_installation)
    if(TEST ${name})
        set_property(TEST ${name} APPEND PROPERTY ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")
    endif()
endforeach()

# [maintenance #391] Without SJ_decomp (sj_reference OFF: the public snapshot) the oracle fixtures
# write nothing, and the tests that read them skip only when SJPORT_GAME_DIR is unset: so it is
# unset for every test that requires one of those fixtures.
if(NOT sj_reference)
    get_property(sj_all_tests DIRECTORY PROPERTY TESTS)
    foreach(t IN LISTS sj_all_tests)
        get_test_property(${t} FIXTURES_REQUIRED required)
        if(required MATCHES "(^|;)(content_lib|first_start_driver|fmt_pictures|fmt_records|fmt_sound|sjport_sf3_main_driver)(;|$)")
            set_property(TEST ${t} APPEND PROPERTY ENVIRONMENT_MODIFICATION "SJPORT_GAME_DIR=unset:")
        endif()
    endforeach()
endif()
