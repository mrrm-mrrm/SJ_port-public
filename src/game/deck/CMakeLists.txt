# [DR-1.0.1 #27] [maintenance #389] Module game/deck: OTC: the boarding fight (TA-1.0.1 §3).
# [DR-1.0.1 #300] #300 adds deck_test.h, deck_stubs.c and deck_test.c (TA-1.0.1.10 §4.1, §4.12;
# coding plan CP_300 D-6); deck_test.c is its own object, which sjport does not link.
# [DR-1.0.1 #302] #302 adds otc_main.c, otc_setup.c and otc_map.c, the set-up (TA-1.0.1.10 §4.1;
# coding plan CP_302 D-9).
# [DR-1.0.1 #306] #306 adds otc_panel.c, the panel and the messages (TA-1.0.1.10 §4.5; coding plan
# CP_306 D-10).
# [DR-1.0.1 #308] #308 adds otc_move.c, movement and the members' records (TA-1.0.1.10 §4.6, AD-9;
# coding plan CP_308 D-10).
# [DR-1.0.1 #309] #309 adds otc_turn.c, the turn and the loop (TA-1.0.1.10 §4.6; coding plan
# CP_309 D-10).
# [DR-1.0.1 #310] #310 adds otc_round.c, the round's end (TA-1.0.1.10 §4.6; coding plan CP_310
# D-10).
# [DR-1.0.1 #312] #312 adds otc_target.c and otc_items.c, the targeting (TA-1.0.1.10 §4.7; coding
# plan CP_312 D-9).
# [DR-1.0.1 #313] #313 adds otc_hit.c, the hit and damage roll (TA-1.0.1.10 §4.7; coding plan
# CP_313 D-11).
# [DR-1.0.1 #314] #314 adds otc_actions.c, the other actions and the saves (TA-1.0.1.10 §4.7;
# coding plan CP_314 D-14).
# [DR-1.0.1 #316] #316 adds otc_figures.c, otc_lines.c and otc_bolts.c, the figures' damage, the
# line stepper and the spells' animations (TA-1.0.1.10 §4.8; coding plan CP_316 D-12).
# [DR-1.0.1 #317] #317 adds otc_effects.c, otc_choose.c and otc_cast.c, the effects, the choosers
# and casting (TA-1.0.1.10 §4.8; coding plan CP_317 D-12).
# [DR-1.0.1 #319] #319 adds otc_ai_move.c, the computer's movement (TA-1.0.1.10 §4.9; coding plan
# CP_319 D-10).
# [DR-1.0.1 #320] #320 adds otc_ai.c, the computer's choice, action and turn (TA-1.0.1.10 §4.9;
# coding plan CP_320 D-10).
# [DR-1.0.1 #321] #321 adds otc_parley.c, the parley (TA-1.0.1.10 §4.10; coding plan CP_321 D-5).
# [maintenance #389] #389 removes deck_test.h, deck_stubs.c and deck_test.c with deck_unported and
# its hook: no stub is left (TA-1.0.1.10 §4.12; coding plan CP_389 D-1).
sjport_add_module(game/deck HEADERS deck.h SOURCES deck.c
    otc_main.c otc_setup.c otc_map.c otc_panel.c otc_move.c otc_turn.c otc_round.c otc_target.c
    otc_items.c otc_hit.c otc_actions.c otc_figures.c otc_lines.c otc_bolts.c otc_effects.c
    otc_choose.c otc_cast.c otc_ai_move.c otc_ai.c otc_parley.c
    DEPS game/shared game/world persist audio ${SJPORT_ENGINE_MODULES})
