# [DR-1.0.1 #27] [DR-1.0.1 #82] [DR-1.0.1 #83] [DR-1.0.1 #84] Module engine/gui: the GUI (TA-1.0.1
# §3, §4.13). #82 (TA-1.0.1.3 §3; coding plan CP_82 D-14): what gui.c uses; #83 (CP_83 D-15) adds
# engine/tick for the dispatcher's waits and BIOS ticks; #84 (CP_84 D-17) adds engine/util
# (g_sprintf_buf, xor_decode_text) and engine/events (EV_MESSAGE_BOX): exactly §3's eleven.
sjport_add_module(engine/gui HEADERS gui.h SOURCES gui.c
    DEPS engine/text engine/anim engine/draw engine/input engine/files engine/mem engine/proc
        engine/trace engine/tick engine/util engine/events)
