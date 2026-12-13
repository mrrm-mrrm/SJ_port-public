# [DR-1.0.1 #27] Module audio: Mel's game-facing calls, sequencer, synth and effects
# (TA-1.0.1 §3, §4.12). T-1.1 gave the six calls as stubs.
# [DR-1.0.1 #370] The three readers join SOURCES (TA-1.0.1.12 §4.4; coding plan CP_370 S8); their
# audio_internal.h stays private: HEADERS is audio.h alone.
# [DR-1.0.1 #371] The sequencer seq.c joins them (TA-1.0.1.12 §4.5; coding plan CP_371 S3).
# [DR-1.0.1 #372] The OPL synth opl.c joins them (TA-1.0.1.12 §4.6; coding plan CP_372 S3).
# [DR-1.0.1 #373] The mixer mixer.c joins them (TA-1.0.1.12 §4.7; coding plan CP_373 S3).
# [DR-1.0.1 #374] mel.c gives the six calls Mel's states (TA-1.0.1.12 §4.2). The test support,
# the public audio_test.h with its own object audio_test.c, is the tests' and the probe's alone:
# sjport calls none of it, so it links none of audio_test.c, as engine/text's text_test.c
# (TA-1.0.1.12 §4.10; coding plan CP_374 S5, D-12).
sjport_add_module(audio HEADERS audio.h audio_test.h
    SOURCES mel.c xmi.c gtl.c voc.c seq.c opl.c mixer.c audio_test.c
    DEPS ${SJPORT_ENGINE_MODULES} host)
# [DR-1.0.1 #368] The emulator, nukedopl3.dll, PRIVATE as host links SDL3: opl3.h resolves only in
# audio's sources, and an executable imports the DLL once audio calls it (TA-1.0.1 AD-6, §3;
# TA-1.0.1.12 AD-15).
target_link_libraries(sj_audio PRIVATE nukedopl3)
