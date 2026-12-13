# [DR-1.0.1 #27] Module host: SDL3 and the C library (TA-1.0.1 §3). The only module that links
# SDL3, PRIVATE, so <SDL3/...> resolves nowhere else (AD-3, §3).
# [DR-1.0.1 #34] Split into process and window, picture, and files (coding plan CP_34 S3); only
# host.h is public, so host_internal.h stays private.
# [DR-1.0.1 #35] Time and events in their own sources; host_test.h is public for the tests and
# the probe, and host_test.c its own object, which sjport does not link (coding plan CP_35 S6).
# [DR-1.0.1 #369] host_audio.c is the audio device (TA-1.0.1.12 §4.3; coding plan CP_369 S7).
sjport_add_module(host
    HEADERS host.h host_test.h
    SOURCES host.c host_picture.c host_files.c host_time.c host_events.c host_test.c host_audio.c)
target_link_libraries(sj_host PRIVATE SDL3::SDL3)
