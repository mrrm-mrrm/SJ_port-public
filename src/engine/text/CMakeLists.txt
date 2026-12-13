# [DR-1.0.1 #27] [DR-1.0.1 #77] [DR-1.0.1 #78] Module engine/text: text output (TA-1.0.1 §3).
# #77 (TA-1.0.1.3 §3, §4.12; coding plan CP_77 D-12), #78 (CP_78 D-5): §3's edges; host is
# text_test.c's. text_test.h and text_test.c are the tests' and the probe's alone: no game code
# includes the header, so sjport links none of its object.
sjport_add_module(engine/text HEADERS text.h text_test.h SOURCES text.c text_test.c
    DEPS engine/draw engine/files engine/events engine/proc engine/trace host)
