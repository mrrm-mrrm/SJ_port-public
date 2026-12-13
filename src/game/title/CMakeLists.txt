# [DR-1.0.1 #27] [DR-1.0.1 #106] [DR-1.0.1 #107] [DR-1.0.1 #108] Module game/title: SJ: intro, title
# menu, captain creation (TA-1.0.1 §3). #106 adds the title sequence (TA-1.0.1.4 §4.8, AD-1; coding
# plan CP_106 D-7); #107 captain creation (captain.c: TA-1.0.1.4 §4.8, AD-1; coding plan CP_107
# D-7); #108 the menu and the credits (title_menu.c: TA-1.0.1.4 §4.8, AD-1; coding plan CP_108 D-4).
sjport_add_module(game/title HEADERS title.h SOURCES title.c title_sequence.c captain.c
    title_menu.c DEPS game/shared game/world persist audio ${SJPORT_ENGINE_MODULES})
