# [DR-1.0.1 #27] [DR-1.0.1 #95] [DR-1.0.1 #126] Module game/world: record types and their codecs,
# the World, entity ids, owners (TA-1.0.1 §3, §4.7). #95 (TA-1.0.1.4 §3, AD-1; coding plan CP_95
# D-4): the records' codecs use engine/util (world.h includes util.h for DICE). #126 (TA-1.0.1.5
# AD-1; coding plan CP_126 D-5): the World adds engine/input and engine/draw for INPUT_EVENT and
# POINT. DEPS are PRIVATE, so each dependant of game/world lists all three in its own DEPS, as
# every one does (${SJPORT_ENGINE_MODULES}), and each test that includes world.h links them.
sjport_add_module(game/world HEADERS world.h SOURCES world.c
    DEPS engine/util engine/input engine/draw)
