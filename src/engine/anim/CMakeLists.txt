# [DR-1.0.1 #27] [DR-1.0.1 #79] [DR-1.0.1 #80] Module engine/anim: animation (TA-1.0.1 §3). The eight
# edges of TA-1.0.1.3 §3 (coding plan CP_79 D-9, CP_80 D-9): the MDA player's five, and the BDA
# player's engine/input, engine/proc and engine/util.
sjport_add_module(engine/anim HEADERS anim.h SOURCES anim.c
    DEPS engine/draw engine/tick engine/input engine/files engine/mem engine/proc engine/util
        engine/trace)
