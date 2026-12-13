# [DR-1.0.1 #46] Checks what the replay's process tests wrote (TA-1.0.1.1 §4.9, clarified
# 2026-11-04, §7 Determinism; coding plan CP_46 §4 Process CTests). The expected bytes are CMake
# literals built with ${TAB} and ${LF}, never committed text files, which core.autocrlf would turn
# CRLF. TRACE is SJPORT_TRACE: without it the replay writes no trace file.
# Usage: cmake -DCASE=det|end_zero|second_fatal|stub|sf3_main|music -DA=<out> [-DB=<out>]
#              [-DDATA=<data>] -DTRACE=<ON|OFF> -P check_replay.cmake
# [DR-1.0.1 #164] sf3_main: app.sjport_reaches_sf3_main's run in TA-1.0.1.6 §8's second form
# (coding plan CP_164 D-6): replay.json's finish, switch and shots, and with TRACE the SF3 run's
# functions on PLAY GAME's path to the bow view. [DR-1.0.1 #164] INSTALL_ENV: when that variable
# is unset or empty, "SKIPPED: <variable> is not set" and nothing is checked, as the run it checks
# skipped (expect_exit.cmake's INSTALL_ENV; the test's SKIP_REGULAR_EXPRESSION).
# [DR-1.0.1 #201] presents.tsv, the fourth trace file, and replay.json's waits and flushes
# (TA-1.0.1.1 §4.7, §4.9 as amended 2026-11-28; coding plan CP_201 §4 rows PC-1 to PC-3).
# [DR-1.0.1 #377] music.tsv, the fifth trace file (TA-1.0.1.12 §4.8; coding plan CP_377 RP-1,
# RP-2): its header alone in det, end_zero and stub, a play row in sf3_main (the title's song), and
# case music: app.replay_music's rows, written by the finish's last sync.
cmake_minimum_required(VERSION 3.25)

if(NOT DEFINED CASE OR NOT DEFINED A OR NOT DEFINED TRACE)
    message(FATAL_ERROR "check_replay.cmake: CASE, A and TRACE are required.")
endif()
if(DEFINED INSTALL_ENV)
    if(NOT DEFINED ENV{${INSTALL_ENV}} OR "$ENV{${INSTALL_ENV}}" STREQUAL "")
        message(STATUS "SKIPPED: ${INSTALL_ENV} is not set")
        return()
    endif()
endif()

string(ASCII 9 TAB)
string(ASCII 10 LF)

# [DR-1.0.1 #108] [DR-1.0.1 #146] stub_json names otc_main: replay_stub.txt starts OTC, whose stub
# remains until C10 (TA-1.0.1.6 §10; coding plan CP_146 D-9; it started SF3 from CP_108 D-5); a
# start is no switch, draws nothing and adds no trace row. [DR-1.0.1 #302] otc_main is OTC's real
# entry now (coding plan CP_302 D-10, R-9): with --install unused its lib_init(3) stops at the first
# font, a FATAL_FILE; otc_main's and lib_init's calls and video_init's present are its trace rows.
# ORACLE BEGIN: tmp/oracle/cp46/check_goldens.py recomputes every literal of this block from
# TA-1.0.1.1 §4.4's bios_ticks() and 10-ms boundaries, §4.9's m, the det clock's time() (dos_time,
# timezone 18000, the US daylight rule) and Borland's rand (CP_46 §5 V3).
set(det_json [=[{"end":"end","tick":70,"exit_code":0,"fatal":null,"switches":[{"n":1,"module":"SF3","tick":20,"sync":40},{"n":2,"module":"OTC","tick":55,"sync":50},{"n":3,"module":"SJ","tick":65,"sync":70}],"waits":[],"flushes":[],"shots":[{"name":"t0","tick":0,"ok":true},{"name":"sj_drawn","tick":10,"ok":true},{"name":"late","tick":40,"ok":true},{"name":"at_sync","tick":40,"ok":true},{"name":"otc","tick":60,"ok":true},{"name":"final","tick":70,"ok":true}],"collects":[{"name":"mid","tick":10,"ok":true},{"name":"after","tick":70,"ok":true}]}]=])
set(det_events
    "0${TAB}first${TAB}6 007A 2C 0220 t0"
    "0${TAB}key${TAB}6 0041 1E 0222 t4"
    "1${TAB}sf3${TAB}mode 7 t40 ns 2198000000 ticks 0"
    "1${TAB}key${TAB}6 0020 B9 0220 t45"
    "2${TAB}otc${TAB}1 99 100 t55 ns 3030000000 ticks 0")
set(det_rand
    "0${TAB}seed${TAB}det_sj${TAB}57399"
    "0${TAB}draw${TAB}det_sj${TAB}20181"
    "0${TAB}draw${TAB}det_sj${TAB}7966"
    "0${TAB}draw${TAB}det_sj${TAB}32659"
    "1${TAB}draw${TAB}det_sf3${TAB}346")
set(det_functions
    "0${TAB}SJ${TAB}det_sj${TAB}1${TAB}1"
    "1${TAB}SF3${TAB}det_sf3${TAB}1${TAB}1"
    "2${TAB}OTC${TAB}det_otc${TAB}1${TAB}1")
set(end_zero_json [=[{"end":"end","tick":0,"exit_code":0,"fatal":null,"switches":[],"waits":[],"flushes":[],"shots":[{"name":"s0","tick":0,"ok":true}],"collects":[{"name":"after","tick":0,"ok":true}]}]=])
set(stub_json [=[{"end":"fatal","tick":0,"exit_code":1,"fatal":{"kind":"file","code":0,"what":"TINY.FNT"},"switches":[],"waits":[],"flushes":[],"shots":[{"name":"s0","tick":0,"ok":true}],"collects":[{"name":"after","tick":0,"ok":true}]}]=])
# ORACLE END
# [DR-1.0.1 #377] RP-1 (CP_377 D-10): end 5 is handled at 280 ms (test_replay.c's AT_TICK5_MS);
# the finish's sync runs the 33 services due, so song 0 of end tick 32 writes its event and its end.
set(music_json [=[{"end":"end","tick":5,"exit_code":0,"fatal":null,"switches":[],"waits":[],"flushes":[],"shots":[],"collects":[{"name":"after","tick":5,"ok":true}]}]=])
set(music_rows
    "0${TAB}play${TAB}0${TAB}${TAB}${TAB}${TAB}"
    "0${TAB}event${TAB}0${TAB}0${TAB}192${TAB}0${TAB}0"
    "0${TAB}end${TAB}0${TAB}32${TAB}${TAB}${TAB}")
set(music_events "0${TAB}music${TAB}ns 0")

set(h_functions "run${TAB}module${TAB}function${TAB}calls${TAB}first")
# [DR-1.0.1 #302] The stub case's rows (coding plan CP_302 D-10): the real otc_main, then lib_init's
# traced steps up to the first font's fatal (decomp_buffer_init, font_load, decomp_buffer_free), and
# lib_init's video_init.
set(stub_functions
    "0${TAB}OTC${TAB}otc_main${TAB}1${TAB}1"
    "0${TAB}OTC${TAB}decomp_buffer_init${TAB}1${TAB}2"
    "0${TAB}OTC${TAB}font_load${TAB}1${TAB}3"
    "0${TAB}OTC${TAB}decomp_buffer_free${TAB}1${TAB}4")
set(stub_presents "0${TAB}rect${TAB}0${TAB}0${TAB}320${TAB}200${TAB}")
set(h_rand "run${TAB}kind${TAB}function${TAB}value")
set(h_events "run${TAB}kind${TAB}text")
set(h_presents "run${TAB}kind${TAB}x${TAB}y${TAB}w${TAB}h${TAB}name") # [DR-1.0.1 #201]
set(h_music "run${TAB}kind${TAB}number${TAB}tick${TAB}status${TAB}data1${TAB}data2") # #377
# [DR-1.0.1 #201] PC-1: the det run's shot rows; t0, handled before the first entry, has none, and
# late and at_sync are handled in switch 1's move, before SF3's run. No det entry draws through
# engine/draw, so no rect row.
set(det_presents
    "0${TAB}shot${TAB}${TAB}${TAB}${TAB}${TAB}sj_drawn"
    "0${TAB}shot${TAB}${TAB}${TAB}${TAB}${TAB}late"
    "0${TAB}shot${TAB}${TAB}${TAB}${TAB}${TAB}at_sync"
    "2${TAB}shot${TAB}${TAB}${TAB}${TAB}${TAB}otc"
    "2${TAB}shot${TAB}${TAB}${TAB}${TAB}${TAB}final")

# A problem found; all are reported at the end.
function(problem text)
    set_property(GLOBAL APPEND_STRING PROPERTY replay_problems "
  ${text}")
endfunction()

# The rows, each ended by LF.
function(rows_text out)
    set(text "")
    foreach(row IN LISTS ARGN)
        string(APPEND text "${row}${LF}")
    endforeach()
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

# <path> is a file holding exactly expected.
function(expect_text path expected)
    if(NOT EXISTS "${path}" OR IS_DIRECTORY "${path}")
        problem("${path} is missing")
        return()
    endif()
    file(READ "${path}" got)
    if(NOT "${got}" STREQUAL "${expected}")
        problem("${path} differs
--- got
${got}--- expected
${expected}---")
    endif()
endfunction()

# <path> is a file of size bytes.
function(expect_size path size)
    if(NOT EXISTS "${path}" OR IS_DIRECTORY "${path}")
        problem("${path} is missing")
        return()
    endif()
    file(SIZE "${path}" got)
    if(NOT got EQUAL size)
        problem("${path}: ${got} bytes, expected ${size}")
    endif()
endfunction()

# <path> holds only zero bytes, at least one.
function(expect_zero path)
    if(NOT EXISTS "${path}" OR IS_DIRECTORY "${path}")
        problem("${path} is missing")
        return()
    endif()
    file(READ "${path}" got HEX)
    string(REPLACE "0" "" nonzero "${got}")
    if(got STREQUAL "" OR NOT nonzero STREQUAL "")
        problem("${path} is not all zero")
    endif()
endfunction()

# The SHA-256 of a file, or "missing".
function(hash_of path out)
    set(hash "missing")
    if(EXISTS "${path}" AND NOT IS_DIRECTORY "${path}")
        file(SHA256 "${path}" hash)
    endif()
    set(${out} "${hash}" PARENT_SCOPE)
endfunction()

# Two files exist and hold the same bytes (same TRUE) or different bytes (same FALSE).
function(expect_same a b same)
    hash_of("${a}" hash_a)
    hash_of("${b}" hash_b)
    if(hash_a STREQUAL "missing" OR hash_b STREQUAL "missing")
        problem("${a} or ${b} is missing")
    elseif(same AND NOT hash_a STREQUAL hash_b)
        problem("${a} and ${b} differ")
    elseif(NOT same AND hash_a STREQUAL hash_b)
        problem("${a} and ${b} are the same")
    endif()
endfunction()

# The files under dir, relative and sorted.
function(files_under dir out)
    file(GLOB_RECURSE found LIST_DIRECTORIES false RELATIVE "${dir}" "${dir}/*")
    list(SORT found)
    set(${out} "${found}" PARENT_SCOPE)
endfunction()

# dir holds exactly the listed files.
function(expect_files dir)
    set(wanted ${ARGN})
    list(SORT wanted)
    files_under("${dir}" present)
    if(NOT "${present}" STREQUAL "${wanted}")
        problem("${dir} holds [${present}], expected [${wanted}]")
    endif()
endfunction()

# Two trees hold the same files with the same bytes.
function(expect_same_trees a b)
    files_under("${a}" in_a)
    files_under("${b}" in_b)
    if(NOT "${in_a}" STREQUAL "${in_b}")
        problem("${a} holds [${in_a}], ${b} holds [${in_b}]")
    endif()
    foreach(rel IN LISTS in_a)
        expect_same("${a}/${rel}" "${b}/${rel}" TRUE)
    endforeach()
endfunction()

# The four trace files ([DR-1.0.1 #201] presents.tsv the fourth): each header, then the rows of the
# named lists. [DR-1.0.1 #377] music.tsv the fifth, its rows the fifth list.
function(expect_traces dir functions_rows rand_rows events_rows presents_rows music_rows)
    rows_text(want_functions "${h_functions}" ${${functions_rows}})
    rows_text(want_rand "${h_rand}" ${${rand_rows}})
    rows_text(want_events "${h_events}" ${${events_rows}})
    rows_text(want_presents "${h_presents}" ${${presents_rows}})
    rows_text(want_music "${h_music}" ${${music_rows}}) # [DR-1.0.1 #377]
    expect_text("${dir}/functions.tsv" "${want_functions}")
    expect_text("${dir}/rand.tsv" "${want_rand}")
    expect_text("${dir}/events.tsv" "${want_events}")
    expect_text("${dir}/presents.tsv" "${want_presents}")
    expect_text("${dir}/music.tsv" "${want_music}") # [DR-1.0.1 #377]
endfunction()

set(trace_files "")
if(TRACE)
    # [DR-1.0.1 #201] presents.tsv; [DR-1.0.1 #377] music.tsv.
    set(trace_files functions.tsv rand.tsv events.tsv presents.tsv music.tsv)
endif()
set(no_rows "")
# [DR-1.0.1 #61] Each collect also exports the hand-off store: replay_data/handoff/replayh.txt under
# its upper-cased entry name (TA-1.0.1.2 §4.5.3; coding plan CP_61 D-11).
set(collected
    collect/after/current/replay_current.txt
    collect/after/handoff/REPLAYH.TXT
    collect/after/save/replay_save.txt
    collect/after/save/sub/replay_nested.txt)

if(CASE STREQUAL "det")
    set(det_files replay.json ${trace_files} ${collected}
        collect/mid/current/replay_current.txt
        collect/mid/handoff/REPLAYH.TXT
        collect/mid/save/replay_save.txt
        collect/mid/save/sub/replay_nested.txt)
    foreach(shot t0 sj_drawn late at_sync otc final)
        list(APPEND det_files shots/${shot}.png shots/${shot}.idx shots/${shot}.pal)
    endforeach()
    list(LENGTH det_files count)
    # [DR-1.0.1 #61] 28 and the two exported hand-off files; [DR-1.0.1 #201] and presents.tsv;
    # [DR-1.0.1 #377] and music.tsv.
    if(TRACE AND NOT count EQUAL 32)
        problem("the det list holds ${count} files, not 32")
    endif()
    expect_files("${A}" ${det_files})
    expect_same_trees("${A}" "${B}")
    foreach(shot t0 sj_drawn late at_sync otc final)
        expect_size("${A}/shots/${shot}.idx" 64000)
        expect_size("${A}/shots/${shot}.pal" 768)
    endforeach()
    expect_zero("${A}/shots/t0.idx")
    expect_zero("${A}/shots/t0.pal")
    foreach(ext png idx pal)
        expect_same("${A}/shots/late.${ext}" "${A}/shots/at_sync.${ext}" TRUE)
        expect_same("${A}/shots/otc.${ext}" "${A}/shots/final.${ext}" TRUE)
    endforeach()
    expect_same("${A}/shots/late.idx" "${A}/shots/sj_drawn.idx" FALSE)
    expect_same("${A}/shots/otc.idx" "${A}/shots/at_sync.idx" FALSE)
    foreach(name mid after)
        expect_same("${A}/collect/${name}/save/replay_save.txt"
            "${DATA}/save/replay_save.txt" TRUE)
        expect_same("${A}/collect/${name}/save/sub/replay_nested.txt"
            "${DATA}/save/sub/replay_nested.txt" TRUE)
        expect_same("${A}/collect/${name}/current/replay_current.txt"
            "${DATA}/current/replay_current.txt" TRUE)
        # [DR-1.0.1 #61]
        expect_same("${A}/collect/${name}/handoff/REPLAYH.TXT"
            "${DATA}/handoff/replayh.txt" TRUE)
    endforeach()
    expect_text("${A}/replay.json" "${det_json}${LF}")
    if(TRACE)
        expect_traces("${A}" det_functions det_rand det_events det_presents no_rows) # #377
    endif()
elseif(CASE STREQUAL "end_zero")
    expect_files("${A}" replay.json ${trace_files} ${collected}
        shots/s0.png shots/s0.idx shots/s0.pal)
    # [DR-1.0.1 #61]
    expect_same("${A}/collect/after/handoff/REPLAYH.TXT" "${DATA}/handoff/replayh.txt" TRUE)
    expect_text("${A}/replay.json" "${end_zero_json}${LF}")
    if(TRACE)
        expect_traces("${A}" no_rows no_rows no_rows no_rows no_rows) # [DR-1.0.1 #377]
    endif()
elseif(CASE STREQUAL "second_fatal")
    # proc_terminate(1): no finish, so no file at all (the folders were made at the start).
    if(NOT IS_DIRECTORY "${A}")
        problem("${A} was not made")
    endif()
    expect_files("${A}")
elseif(CASE STREQUAL "stub")
    expect_files("${A}" replay.json ${trace_files} ${collected}
        shots/s0.png shots/s0.idx shots/s0.pal)
    expect_same_trees("${A}" "${B}")
    # [DR-1.0.1 #61]
    expect_same("${A}/collect/after/handoff/REPLAYH.TXT" "${DATA}/handoff/replayh.txt" TRUE)
    expect_text("${A}/replay.json" "${stub_json}${LF}")
    if(TRACE)
        # [DR-1.0.1 #302] CP_302 D-10: otc_main's call and video_init's present, nothing drawn from
        # the stream and no event.
        expect_traces("${A}" stub_functions no_rows no_rows stub_presents no_rows) # #377
    endif()
elseif(CASE STREQUAL "sf3_main")
    # [DR-1.0.1 #164] The replay ended by Ctrl+Shift+Esc (exit 2, no fatal) after SF3 started once
    # and both shots were taken; its finish at or after the keys' tick 248 (CP_164 D-6, AR-2).
    set(json_path "${A}/replay.json")
    if(NOT EXISTS "${json_path}")
        problem("${json_path} is missing")
    else()
        file(READ "${json_path}" json)
        string(JSON end_kind ERROR_VARIABLE err GET "${json}" end)
        string(JSON exit_code ERROR_VARIABLE err GET "${json}" exit_code)
        string(JSON fatal_type ERROR_VARIABLE err TYPE "${json}" fatal)
        string(JSON end_tick ERROR_VARIABLE err GET "${json}" tick)
        if(NOT end_kind STREQUAL "quit" OR NOT exit_code EQUAL 2 OR NOT fatal_type STREQUAL "NULL")
            problem("replay.json ends '${end_kind}' with exit ${exit_code} and fatal ${fatal_type}, expected quit, 2 and null")
        endif()
        if(NOT end_tick GREATER_EQUAL 248)
            problem("replay.json ends at tick ${end_tick}, before the keys' 248")
        endif()
        string(JSON switches ERROR_VARIABLE err LENGTH "${json}" switches)
        string(JSON switch_n ERROR_VARIABLE err GET "${json}" switches 0 n)
        string(JSON switch_module ERROR_VARIABLE err GET "${json}" switches 0 module)
        if(NOT switches EQUAL 1 OR NOT switch_n EQUAL 1 OR NOT switch_module STREQUAL "SF3")
            problem("replay.json's switches: ${switches}, the first ${switch_n} ${switch_module}; expected one, 1 SF3")
        endif()
        string(JSON shots ERROR_VARIABLE err LENGTH "${json}" shots)
        set(shot_names "")
        if(shots GREATER 0)
            math(EXPR last "${shots} - 1")
            foreach(i RANGE ${last})
                string(JSON name ERROR_VARIABLE err GET "${json}" shots ${i} name)
                string(JSON ok ERROR_VARIABLE err GET "${json}" shots ${i} ok)
                if(NOT ok)
                    problem("shot ${name} not ok")
                endif()
                list(APPEND shot_names "${name}")
            endforeach()
        endif()
        if(NOT "${shot_names}" STREQUAL "title_menu;bow_view")
            problem("replay.json's shots [${shot_names}], expected [title_menu;bow_view]")
        endif()
        # [DR-1.0.1 #201] PC-3: no wait line, so waits is empty; flushes is an array.
        string(JSON waits_type ERROR_VARIABLE err TYPE "${json}" waits)
        string(JSON waits ERROR_VARIABLE err LENGTH "${json}" waits)
        string(JSON flushes_type ERROR_VARIABLE err TYPE "${json}" flushes)
        if(NOT waits_type STREQUAL "ARRAY" OR NOT waits EQUAL 0 OR NOT flushes_type STREQUAL "ARRAY")
            problem("replay.json's waits ${waits_type} of ${waits} and flushes ${flushes_type}, expected an empty array and an array")
        endif()
    endif()
    foreach(shot title_menu bow_view)
        expect_size("${A}/shots/${shot}.idx" 64000)
        expect_size("${A}/shots/${shot}.pal" 768)
    endforeach()
    if(TRACE)
        # The SF3 run's rows: run 1, module SF3. Each named function once at least; apply_start_mode
        # (start mode 3) first called before load_game, which it calls (TA-1.0.1.4 §6, TA-1.0.1.5
        # §6's C6 lines on PLAY GAME's path).
        set(fn_path "${A}/functions.tsv")
        if(NOT EXISTS "${fn_path}")
            problem("${fn_path} is missing")
        else()
            file(STRINGS "${fn_path}" fn_rows)
            foreach(fn sf3_main game_new wildspace_screen_init wildspace_view_frame
                    shot_impacts_update apply_start_mode load_game view_frame_draw)
                set(first_${fn} "")
                foreach(row IN LISTS fn_rows)
                    if(row MATCHES "^1${TAB}SF3${TAB}${fn}${TAB}([0-9]+)${TAB}([0-9]+)$")
                        set(first_${fn} "${CMAKE_MATCH_2}")
                    endif()
                endforeach()
                if(first_${fn} STREQUAL "")
                    problem("functions.tsv's SF3 run lacks ${fn}")
                endif()
            endforeach()
            if(NOT first_apply_start_mode STREQUAL "" AND NOT first_load_game STREQUAL ""
                    AND NOT first_apply_start_mode LESS first_load_game)
                problem("apply_start_mode first at ${first_apply_start_mode}, not before load_game's ${first_load_game}")
            endif()
        endif()
        # [DR-1.0.1 #201] PC-3: presents.tsv's first row is lib_init's video_init; title_menu's shot
        # row (run 0) comes before bow_view's (run 1), with a run-1 rect row between them.
        set(pr_path "${A}/presents.tsv")
        if(NOT EXISTS "${pr_path}")
            problem("${pr_path} is missing")
        else()
            file(STRINGS "${pr_path}" pr_rows)
            list(LENGTH pr_rows pr_count)
            set(pr_first "")
            if(pr_count GREATER 1)
                list(GET pr_rows 1 pr_first)
            endif()
            if(NOT pr_first STREQUAL "0${TAB}rect${TAB}0${TAB}0${TAB}320${TAB}200${TAB}")
                problem("presents.tsv's first row is '${pr_first}', expected video_init's whole screen")
            endif()
            set(pr_state "title")
            foreach(row IN LISTS pr_rows)
                if(pr_state STREQUAL "title" AND row MATCHES "^0${TAB}shot(${TAB})+title_menu$")
                    set(pr_state "sf3")
                elseif(pr_state STREQUAL "sf3" AND row MATCHES "^1${TAB}rect${TAB}")
                    set(pr_state "drawn")
                elseif(pr_state STREQUAL "drawn" AND row MATCHES "^1${TAB}shot(${TAB})+bow_view$")
                    set(pr_state "done")
                endif()
            endforeach()
            if(NOT pr_state STREQUAL "done")
                problem("presents.tsv: title_menu (run 0), a run-1 rect row and bow_view (run 1) not in that order (reached ${pr_state})")
            endif()
        endif()
        # [DR-1.0.1 #377] RP-2: music.tsv's header, and a play row of run 0 (the title's song).
        set(mu_path "${A}/music.tsv")
        if(NOT EXISTS "${mu_path}")
            problem("${mu_path} is missing")
        else()
            file(STRINGS "${mu_path}" mu_rows)
            list(LENGTH mu_rows mu_count)
            set(mu_header "")
            if(mu_count GREATER 0)
                list(GET mu_rows 0 mu_header)
            endif()
            if(NOT mu_header STREQUAL h_music)
                problem("music.tsv's header is '${mu_header}'")
            endif()
            set(mu_play FALSE)
            foreach(row IN LISTS mu_rows)
                if(row MATCHES "^0${TAB}play${TAB}[0-9]+${TAB}${TAB}${TAB}${TAB}$")
                    set(mu_play TRUE)
                endif()
            endforeach()
            if(NOT mu_play)
                problem("music.tsv has no play row in run 0 (the title's song)")
            endif()
        endif()
    endif()
elseif(CASE STREQUAL "music")
    # [DR-1.0.1 #377] RP-1 (CP_377 D-10): replay.json, and with TRACE music.tsv's rows exactly and
    # events.tsv's premise row (the play at port time 0).
    expect_text("${A}/replay.json" "${music_json}${LF}")
    if(TRACE)
        rows_text(want_music "${h_music}" ${music_rows})
        rows_text(want_events "${h_events}" ${music_events})
        expect_text("${A}/music.tsv" "${want_music}")
        expect_text("${A}/events.tsv" "${want_events}")
    endif()
else()
    message(FATAL_ERROR "check_replay.cmake: unknown CASE ${CASE}.")
endif()

get_property(problems GLOBAL PROPERTY replay_problems)
if(NOT "${problems}" STREQUAL "")
    message(FATAL_ERROR "check_replay.cmake ${CASE}:${problems}")
endif()
message(STATUS "check_replay.cmake ${CASE}: as expected.")
