# [DR-1.0.1 #27] [DR-1.0.1 #41] [DR-1.0.1 #45] [DR-1.0.1 #74] Module engine/util: Borland's rand,
# srand, time and qsort (TA-1.0.1.1 §4.6; TA-1.0.1 §3, §4.5); #74's fixed point, distances, dice and
# XOR decoders in util_maths.c (TA-1.0.1.3 §4.4). host's local time; engine/trace, §3's edge, for
# the traced forms' trace_draw and SJ_TRACE_FN (coding plan CP_41 D-7, CP_45 D-9, CP_74 S4).
sjport_add_module(engine/util HEADERS util.h brand.h SOURCES util.c util_maths.c
    DEPS host engine/trace)
