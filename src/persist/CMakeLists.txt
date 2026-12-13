# [DR-1.0.1 #27] Module persist: the original-format and own-format save codecs, the load choice
# (TA-1.0.1 §3, §4.8).
# [DR-1.0.1 #128] The original codec's files in persist_original.c (TA-1.0.1.5 §4.3, AD-1; coding
# plan CP_128 D-7), which replaces #27's anchor persist.c.
# [DR-1.0.1 #129] The all-or-nothing writer in persist_write.c, its test support persist_test.h
# public for the tests and persist_test.c its own object, which sjport does not link (TA-1.0.1.5
# §4.4, §4.6, AD-1; coding plan CP_129 D-6, D-9).
# [DR-1.0.1 #183] The save's one file in persist_file.c (TA-1.0.1.7 §4.3, AD-1, AD-5; coding plan
# CP_183 S5): game/world and libc only, no new DEPS.
sjport_add_module(persist HEADERS persist.h persist_test.h
    SOURCES persist_original.c persist_write.c persist_test.c persist_file.c
    DEPS game/world ${SJPORT_ENGINE_MODULES})
