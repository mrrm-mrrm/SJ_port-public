# [DR-1.0.1 #27] [DR-1.0.1 #131] [DR-1.0.1 #142] [DR-1.0.1 #146] [DR-1.0.1 #148] [DR-1.0.1 #150]
# [DR-1.0.1 #151] [DR-1.0.1 #152] [maintenance #389] Module game/space:
# SF3: wildspace, travel, encounters, ship combat, ports, saving and loading (TA-1.0.1 §3). #131
# adds sf3_disk.c, save_game and load_game (TA-1.0.1.5 §4.5, AD-1; coding plan CP_131 D-8). #142
# adds space_stubs.c, the stubs of C6's and the later slices' functions with space_unported, and the
# test support: space_test.h is public for the tests only, space_test.c its own object, which
# sjport does not link; the private space_internal.h is not a public header (TA-1.0.1.6 §4.2, §4.8,
# §4.9, AD-1; coding plan CP_142 D-9). #146 adds sf3_screen.c, the screen's set-up and teardown
# (TA-1.0.1.6 §4.5, AD-1; coding plan CP_146 S5). #148 adds sf3_start.c, the start modes
# (TA-1.0.1.6 §4.4, AD-1; coding plan CP_148 D-7). #150 adds sf3_clock.c, the clock and the air
# (TA-1.0.1.6 §4.3, §4.6, AD-1; coding plan CP_150 D-6). #151 adds sf3_tick.c, the tick
# (TA-1.0.1.6 §4.6, AD-1; coding plan CP_151 D-4). #152 adds sf3_frame.c, the frame (TA-1.0.1.6
# §4.6, AD-1; coding plan CP_152 D-7). [DR-1.0.1 #153] adds sf3_travel.c, travel by days
# (TA-1.0.1.6 §4.3, §4.6, AD-1; coding plan CP_153 D-5). [DR-1.0.1 #155] adds sf3_nav.c and
# sf3_navmap.c, the NAVIGATE menu and the map (TA-1.0.1.6 §4.6, §4.7, AD-1; coding plan CP_155 D-7).
# [DR-1.0.1 #159] adds sf3_move.c, positions, movement and the planets (TA-1.0.1.6 §4.6, AD-1;
# coding plan CP_159 D-11). [DR-1.0.1 #160] adds sf3_jam.c, spelljamming and the course autopilot
# (TA-1.0.1.6 §4.6, AD-1; coding plan CP_160 D-7). [DR-1.0.1 #161] adds sf3_crew.c, the crew and
# the ship (TA-1.0.1.6 §4.6, AD-1; coding plan CP_161 D-8). [DR-1.0.1 #162] adds sf3_view.c, the
# view's projection (TA-1.0.1.6 §4.6, AD-1; coding plan CP_162 D-6). [DR-1.0.1 #163] adds
# sf3_particles.c, the view's dust, streaks and debris (TA-1.0.1.6 §4.6, AD-1; coding plan CP_163
# D-4). [DR-1.0.1 #165] adds sf3_menus.c, the panel's menus and the orbit (TA-1.0.1.6 §4.3, §4.6,
# AD-1; coding plan CP_165 D-5). [DR-1.0.1 #188] adds sf3_filereq.c, the file requester
# (TA-1.0.1.7 §4.5, AD-1; coding plan CP_188 D-1). [DR-1.0.1 #221] adds sf3_caplog.c, the
# captain's log (TA-1.0.1.8 §4.5, AD-1; coding plan CP_221 D-7). [DR-1.0.1 #223] adds sf3_enemy.c,
# the enemy's personality, ship, helm, options and cargo (TA-1.0.1.8 §4.3, AD-1; coding plan CP_223
# D-9). [DR-1.0.1 #224] adds sf3_enemy_crew.c, the enemy's crew (TA-1.0.1.8 §4.3, AD-1; coding
# plan CP_224 D-10). [DR-1.0.1 #225] adds sf3_encounter.c, an encounter's start, and sf3_panels.c,
# the combat panels (TA-1.0.1.8 §4.3, §4.4, AD-1; coding plan CP_225 D-8). [DR-1.0.1 #228] adds
# sf3_helm.c, the helm (TA-1.0.1.8 §4.4, AD-1; coding plan CP_228 D-9). [DR-1.0.1 #229] adds
# sf3_collide.c, the collisions, and sf3_combat.c, the fight's step and drawers (TA-1.0.1.8 §4.4,
# AD-1; coding plan CP_229 D-6). [DR-1.0.1 #231] adds sf3_ends.c, the fight's ends (TA-1.0.1.8 §4.4,
# AD-1; coding plan CP_231 D-7). [DR-1.0.1 #236] adds sf3_assign.c, OVL34's two dialogs, SELECT
# WEAPONS first (TA-1.0.1.8 §4.6, AD-1; coding plan CP_236 D-6). [DR-1.0.1 #238] adds
# sf3_shipmenu.c, OVL20's SHIP menu (TA-1.0.1.8 §4.6, AD-1; coding plan CP_238 D-6).
# [DR-1.0.1 #240] adds sf3_log.c, OVL18's captain's log screen (TA-1.0.1.8 §4.6, AD-1; coding
# plan CP_240 D-5). [DR-1.0.1 #241] adds sf3_crewmenu.c, OVL12's CREW menu and bridge crew
# (TA-1.0.1.8 §4.6, AD-1; coding plan CP_241 D-4). [DR-1.0.1 #243] adds sf3_parley.c, OVL24's
# HAIL and the opening of the parley (TA-1.0.1.8 §4.7, AD-1; coding plan CP_243 D-5).
# [DR-1.0.1 #244] adds sf3_tribute.c, OVL33's talk reply, its haggles later (TA-1.0.1.8 §4.7, AD-1;
# coding plan CP_244 D-4). [DR-1.0.1 #248] adds sf3_cargo.c, OVL18's CARGO STATUS (TA-1.0.1.8 §4.6,
# AD-1, AD-21; coding plan CP_248 D-3). [DR-1.0.1 #267] adds sf3_port.c, OVL06's port and building
# screens and ledger and CODE_196B's palette cycling (TA-1.0.1.9 §4.3, AD-1; coding plan CP_267
# D-11). [DR-1.0.1 #270] adds sf3_town.c, OVL27's bank, temple and hall (TA-1.0.1.9 §4.4, AD-1;
# coding plan CP_270 D-10). [DR-1.0.1 #272] adds sf3_shop.c, OVL28's and OVL29's stock files and
# restock first (TA-1.0.1.9 §4.5, AD-1; coding plan CP_272 D-10). [DR-1.0.1 #276] adds
# sf3_drydock.c, OVL30's shipyard (TA-1.0.1.9 §4.6, AD-1; coding plan CP_276 D-12).
# [DR-1.0.1 #278] adds sf3_jobs.c, OVL31's cargo jobs (TA-1.0.1.9 §4.7, AD-1; coding plan CP_278
# D-11). [DR-1.0.1 #279] adds sf3_trade.c, OVL07's trade (TA-1.0.1.9 §4.8, AD-1; coding plan CP_279
# D-11). [DR-1.0.1 #281] adds sf3_tavern.c, OVL36's tavern (TA-1.0.1.9 §4.9, AD-1; coding plan
# CP_281 D-12). [DR-1.0.1 #282] adds sf3_mission.c, OVL35's missions, the texts first (TA-1.0.1.9
# §4.10, AD-1; coding plan CP_282 D-10). [DR-1.0.1 #340] adds sf3_board.c, the fight's results
# back in SF3 (TA-1.0.1.11 §4.1, §4.4, AD-1; coding plan CP_340 D-4). [DR-1.0.1 #342] adds
# sf3_loot.c, OVL32's loot: its frame, the ship and the helm (TA-1.0.1.11 §4.1, §4.5, AD-1; coding
# plan CP_342 D-6). [DR-1.0.1 #346] adds sf3_outcome.c, OVL08's four outcomes, which nothing
# calls (TA-1.0.1.11 §4.1, §4.7, AD-1, AD-7; coding plan CP_346 D-4).
# #389 removes space_stubs.c, space_test.h and space_test.c with space_unported and its hook: no
# stub is left (TA-1.0.1.6 §4.8, §4.9; coding plan CP_389 D-1).
sjport_add_module(game/space HEADERS space.h
    SOURCES space.c sf3_assign.c sf3_board.c sf3_caplog.c sf3_cargo.c sf3_clock.c sf3_collide.c sf3_combat.c
    sf3_crew.c
    sf3_crewmenu.c sf3_disk.c sf3_drydock.c
    sf3_encounter.c sf3_ends.c sf3_enemy.c
    sf3_enemy_crew.c sf3_filereq.c sf3_frame.c sf3_helm.c sf3_jam.c sf3_jobs.c sf3_log.c sf3_loot.c
    sf3_menus.c
    sf3_mission.c sf3_move.c
    sf3_nav.c sf3_navmap.c sf3_outcome.c sf3_panels.c sf3_parley.c sf3_particles.c sf3_port.c sf3_screen.c
    sf3_shipmenu.c sf3_shop.c sf3_start.c
    sf3_tavern.c sf3_tick.c sf3_town.c sf3_trade.c sf3_travel.c sf3_tribute.c sf3_view.c
    DEPS game/shared game/world persist audio ${SJPORT_ENGINE_MODULES})
