# [DR-1.0.1 #27] Module app and the executable sjport (TA-1.0.1 §3, AD-4; §10 T-1.1).
# app depends on every module; sjport belongs to app, so it links sj_app and app's edges.
set(app_deps
    game/title game/space game/deck game/shared game/world persist audio
    ${SJPORT_ENGINE_MODULES} host)
if(WIN32)
    list(APPEND app_deps host/win32)
endif()
# [DR-1.0.1 #46] [DR-1.0.1 #59] [DR-1.0.1 #62] The replay mode and its test support exist only with
# SJPORT_REPLAY (TA-1.0.1 §4.11, AD-4: msvc-debug); replay.h and replay_script.h stay private
# (coding plan CP_46 D-1, D-11). #59: the start-up's public header startup.h and its startup.c are
# in every preset (TA-1.0.1.2 §4.5.1; coding plan CP_59 D-1). #62: the first start's test support,
# the public startup_test.h and its own object startup_test.c, which sjport does not link, is in
# every preset too, since app.first_start runs in all three; startup_internal.h stays private
# (TA-1.0.1.2 §4.5.2 Test support; coding plan CP_62 D-3, S3).
set(app_headers app.h startup.h startup_test.h)
set(app_sources app.c startup.c startup_test.c)
if(SJPORT_REPLAY)
    list(APPEND app_headers app_test.h)
    list(APPEND app_sources replay.c replay_script.c app_test.c)
endif()
sjport_add_module(app HEADERS ${app_headers} SOURCES ${app_sources} DEPS ${app_deps})

# [DR-1.0.1 #34] TA-1.0.1.1 AD-10: a console program in Debug, so the debug log shows, and a
# Windows-subsystem program in Release, so a player sees no console; the C main stays the entry
# point (mainCRTStartup) in both.
add_executable(sjport main.c)
sjport_target_defaults(sjport)
set_target_properties(sjport PROPERTIES WIN32_EXECUTABLE "$<CONFIG:Release>")
target_link_options(sjport PRIVATE "$<$<CONFIG:Release>:/ENTRY:mainCRTStartup>")
list(TRANSFORM app_deps REPLACE "/" "_")
list(TRANSFORM app_deps PREPEND "sj_")
target_link_libraries(sjport PRIVATE sj_app ${app_deps})
