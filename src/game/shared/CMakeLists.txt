# [DR-1.0.1 #27] [DR-1.0.1 #96] [DR-1.0.1 #98] [DR-1.0.1 #100] [DR-1.0.1 #101] [DR-1.0.1 #103]
# [DR-1.0.1 #104] [DR-1.0.1 #142]
# Module game/shared: characters, inventory, preferences, scroller, game over, record readers
# (TA-1.0.1 §3). #96 adds the record readers' records.c (TA-1.0.1.4 AD-1; coding plan CP_96
# D-1); its private shared_internal.h is not a public header. #98 adds the name helpers, rules and
# rolls, one file per original module (char_sheet.c, char_stats.c, char_roll.c: TA-1.0.1.4 §4.4,
# AD-1; coding plan CP_98 D-1). #100 adds the inventory screen and the readying rules (inventory.c:
# TA-1.0.1.4 §4.6, AD-1; CP_100 D-1). #101 adds the spell and identification screens (spells.c:
# TA-1.0.1.4 §4.5, AD-1; CP_101 D-1). #103 adds the preferences and Ctrl+S's handler (prefs.c:
# TA-1.0.1.4 §4.7, AD-1; CP_103 D-1). #104 adds the picture scroller (scroller.c: TA-1.0.1.4 §4.7,
# AD-1) and its test support: shared_test.h is public for the tests only, shared_test.c its own
# object, which sjport does not link (TA-1.0.1.4 §4.9; CP_104 D-1). #142 adds game_over's stub
# (game_over.c: TA-1.0.1.6 §4.8; coding plan CP_142 D-8).
sjport_add_module(game/shared HEADERS shared.h shared_test.h
    SOURCES shared.c records.c char_sheet.c char_stats.c char_roll.c inventory.c spells.c
    prefs.c scroller.c shared_test.c game_over.c
    DEPS game/world audio ${SJPORT_ENGINE_MODULES})
