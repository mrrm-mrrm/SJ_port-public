# [DR-1.0.1 #27] Module engine/input: the input ring (TA-1.0.1 §3).
# [DR-1.0.1 #38] The ring, the keyboard path and the mouse (input.c), the BIOS keyboard and its
# table (input_bios.c), the private input_internal.h; input_test.h is public for the tests and the
# probe, and input_test.c its own object, which sjport does not link (coding plan CP_38 D-1, S6).
# It links host only (TA-1.0.1.1 §3, AD-1).
sjport_add_module(engine/input
    HEADERS input.h input_test.h
    SOURCES input.c input_bios.c input_test.c
    DEPS host)
