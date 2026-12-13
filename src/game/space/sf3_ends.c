// [DR-1.0.1 #231] game/space: the fight's ends (TA-1.0.1.8 §4.4, §4.7, AD-1, AD-7, AD-9; GD-1.0.1
// PD-53, PD-68, AC-32; IP-1.0.1.8 T-3.4; coding plan CP_231 D-7, F-14): space_sailors_hp_store, the
// port-only store of the sailors' hit points into DEFAULT.CRW, a rule function on a caller's World
// (TA-1.0.1.8 §4.4's table, row w). It is board_enemy_ship's own loop (SJ_decomp
// src/sf3/CODE_0BC5.c, SF3's disassembly linear 1F47A-1F545), which the finale is the first to
// call; T-3.6 adds the fight's other ends here. Port-only: no trace.
// [DR-1.0.1 #233] T-3.6's four (TA-1.0.1.8 §4.4, §4.8, AD-4, AD-7, AD-9, AD-15, AD-17, AD-18,
// AD-23; GD-1.0.1 RL-1, RL-22, PD-4, PD-53, PD-68, PD-80, AC-32; IP-1.0.1.8 T-3.6; coding plan
// CP_233 D-4 to D-7, D-10, D-12): encounter_award_captain and crew_hp_reload_split, rule functions
// on a caller's World and party (§4.4's table), combat_disengage and board_enemy_ship up to its
// exec, with the strings only they read. SF3's disassembly (linear 19FFC-1A288 with the jump table
// at 1A289, 1CA5E-1CB6E, 1F2EC-1F6BE, 4E4BA-4E68E); src/sf3/CODE_09FC.c, CODE_0BC5.c, OVL01.c;
// docs/game/sf3-combat.md "Spelljamming", "Quirks", docs/game/sf3-disk.md "The crew split after
// disengaging", docs/game/sf3-navigation.md "Combat instruments, rest, rewards". None draws an
// image (TA-1.0.1 AD-18): the lines are text, save_game's box C3's layer.
// [DR-1.0.1 #339] board_enemy_ship's exec to OTC (TA-1.0.1.11 §4.2, AD-3, AD-4; GD-1.0.1 FL-3,
// RL-9, RL-22; IP-1.0.1.11 T-1.1; coding plan CP_339 D-5, C-1): the snapshot's check, the
// teardown and the request in place of C8's inline stub and its locals for the command tail.
#include "game/space/space.h"
#include "space_internal.h"

// [DR-1.0.1 #233] The sounds' and music's stubs, the text lines, the image frees, the trace and
// g_sprintf_buf (CP_233 D-4 to D-7).
#include "audio/audio.h"
// [DR-1.0.1 #339] video_shutdown and g_timer_suspended for the exec (CP_339 D-5).
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #233] Every buffer call below is bounded; the analyzer asks for Annex K's _s functions,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// board_enemy_ship's name of the crew file (GLOBALS.tsv; SF3.bin); T-3.6's board_enemy_ship reads
// it too.
SPACE_STRING(str_board_default_crw, 12, "default.crw"); /* 0C37 */

// [DR-1.0.1 #233] The strings the four read (GLOBALS.tsv; SF3.bin), this file their only reader
// (CP_233 D-5 to D-7): combat_disengage's two, board_enemy_ship's, OVL01's two for the reload. "0"
// (0C29) is 0C27's tail, and board's "%d" (0801) str_log_date_fmt's (sf3_caplog.c) + 0Ch: a string
// of the value each label names (space_internal.h's "Not tables" rule). The mode "r" (0818) and
// "temp.gsf" (0A9C) are space_internal.h's. [DR-1.0.1 #339] The exec's "%d" (0801) and "100" (0C27,
// its tail "0" 0C29) go with the command tail: the request carries the numbers (TA-1.0.1.11 AD-3;
// CP_339 D-5).
SPACE_STRING(str_disengaging_fmt, 16, "DISENGAGING %s.");       /* 0829 */
SPACE_STRING(str_log_disengaged, 12, " Disenaged.");            /* 0839 */
SPACE_STRING(str_board_hailing_us, 21, "THEY ARE HAILING US."); /* 0BFD */
SPACE_STRING(str_log_boarded, 21, " Boarded enemy ship!");      /* 0C12 */
SPACE_STRING(str_board_default_pty, 12, "default.pty");         /* 0C2B */
SPACE_STRING(str_opcrew_crw, 11, "opcrew.crw");                 /* 0C43 */
SPACE_STRING(str_reload_default_crw, 12, "default.crw");        /* 1209 */
SPACE_STRING(str_reload_mode_r, 2, "r");                        /* 1215 */

// The file's count word and records (CHR.md: a record is a CHARACTER, hp at +08h, hp_max at +0Ah);
// the officers' 10 slots of crew_hp before the sailors'; the original's code for a missing file.
enum {
    COUNT_WORD = 2,
    CREW_RECORD = 0x20C,
    RECORD_HP_AT = 0x08,
    RECORD_HP_MAX_AT = 0x0A,
    SAILORS_FIRST = 10,
    CREW_HP_SLOTS = 120,
    ERROR_CRW = 0x816
};

_Static_assert(CREW_RECORD == CHARACTER_SIZE, "CHR.md");
_Static_assert(sizeof g_world.game.crew_hp / sizeof g_world.game.crew_hp[0] == CREW_HP_SLOTS,
               "01F2");

// [DR-1.0.1 #233] The award (CP_233 F-1): the outcomes 0-3; the hostility's line 65; the morale's
// tenths; the experience's terms (200 and 10 a hull point, 2 a morale point, 500 + morale with its
// floor 10, the loops' sums 5000, 2000 and 1000, the mission's 1000) and the percent; the mission's
// state bit 3; the ship types 4 and 7; the prestige's bounds +-110.
enum {
    OUTCOME_DESTROYED = 0,
    OUTCOME_DISENGAGED = 1,
    OUTCOME_2 = 2,
    OUTCOME_3 = 3,
    HOSTILITY_LINE = 65,
    MORALE_TENTH = 10,
    XP_HULL_HOSTILE = 200,
    XP_HULL = 10,
    XP_MORALE = 2,
    XP_BASE_2 = 500,
    XP_FLOOR_2 = 10,
    XP_LOOP_HOSTILE = 5000,
    XP_LOOP_DISENGAGED = 2000,
    XP_LOOP_2 = 1000,
    XP_MISSION = 1000,
    PERCENT = 100,
    MISSION_STATE_DONE = 8,
    TYPE_4 = 4,
    TYPE_7 = 7,
    PRESTIGE_MAX = 110
};

// [DR-1.0.1 #233] The reload's code, its bridge's six positions and the ship's ten slots (CP_233
// F-3); combat_disengage's and board_enemy_ship's (CP_233 F-2, F-5): story stages 6 and 7, the
// combat song 2 and the travel song 1, the lines' colours 14h and 07h, the shots and the first ten
// small arms, the nine images, the enemy's hail tactic 6, the officers, the enemy crew table's 144
// (GD-1.0.1 PD-69), the open log's code (save_game_dialog's), OPCREW.CRW's, the refusal's flags bit
// 1. [DR-1.0.1 #339] The locals' room goes; the refusal 100 (0C27's number), the exec's timer value
// and the snapshot's code 4Dh (TA-1.0.1.11 AD-3, AD-4; CP_339 D-5).
enum {
    ERROR_RELOAD_CRW = 0x314,
    POSITIONS = 6,
    SLOTS = 10,
    STAGE_HAIL = 6,
    STAGE_7 = 7,
    SONG_COMBAT = 2,
    SONG_TRAVEL = 1,
    COLOR_LINE = 0x14,
    COLOR_HAIL = 0x07,
    SHOTS_AND_ARMS = 10,
    ENEMY_IMAGES = 9,
    TACTIC_HAILING = 6,
    OFFICERS = 10,
    ENEMY_CREW_SLOTS = WORLD_ENEMY_CREW_HP_SLOTS,
    ERROR_CAPLOG = 0x22C,
    ERROR_OPCREW = 0x832,
    FLAG_NO_PARLEY = 0x02,
    REFUSAL_NO_PARLEY = 100,
    TIMER_EXEC = 1,
    ERROR_SNAPSHOT = 0x4D
};

_Static_assert(sizeof g_party.crew_positions == POSITIONS, "+14A2");
_Static_assert(sizeof g_world.game.ship.slots / sizeof g_world.game.ship.slots[0] == SLOTS, "+D6");
_Static_assert(sizeof g_sf3.enemy_ship_images / sizeof g_sf3.enemy_ship_images[0] == ENEMY_IMAGES,
               "6A8E");
_Static_assert(sizeof g_world.enemy_crew_hp / sizeof g_world.enemy_crew_hp[0] == ENEMY_CREW_SLOTS,
               "GD-1.0.1 PD-69");

// [DR-1.0.1 #233] The captain's name copied NUL-ended (CP_152 D-5).
enum { CAPTAIN_NAME = sizeof g_party.crew[0].name };

// A little-endian 16-bit word as the original's int, without an implementation-defined conversion.
static int16_t ends_s16(uint8_t lo, uint8_t hi)
{
    uint16_t v = (uint16_t)(lo | (hi << 8));
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// [DR-1.0.1 #233] The 8-, 16- and 32-bit wraps the original's registers make (CODE_GUIDELINE; as
// sf3_jam.c's).
static int8_t ends_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

static int16_t ends_w16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t ends_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// TA-1.0.1.8 §4.4 (GD:PD-53, AD-7; CP_231 F-14): DEFAULT.CRW opened "r" (NULL: the original's
// error_exit(816h)); its count word read into a word set to 0; per record i (i < count, signed) at
// (16-bit i x 20Ch) + 2 read into a buffer zeroed once (a short read keeps the previous record's
// bytes), its hp (+08h) set to crew_hp[10 + i] when that is below its hp_max (+0Ah, both signed),
// and the record written back at the same place; then closed. GD:PD-68 (AD-9): a slot 10 + i past
// crew_hp's 120 words is FATAL_PORT before any of its record's steps. Reads only w and the file.
void space_sailors_hp_store(World *w)
{
    FILEOBJ *f = file_open(str_board_default_crw, str_caplog_mode_r);
    if (f == NULL) {
        error_exit(ERROR_CRW);
    }
    uint8_t word[COUNT_WORD] = {0, 0};
    (void)file_read(f, word, COUNT_WORD);
    int16_t count = ends_s16(word[0], word[1]);
    uint8_t rec[CREW_RECORD] = {0};
    for (int16_t i = 0; i < count; i++) {
        int32_t slot = SAILORS_FIRST + (int32_t)i;
        if (slot >= CREW_HP_SLOTS) {
            proc_fatal(FATAL_PORT, 0, "space_sailors_hp_store");
        }
        int32_t at = (int32_t)(uint16_t)((uint32_t)(uint16_t)i * CREW_RECORD) + COUNT_WORD;
        (void)file_seek(f, at, 0);
        (void)file_read(f, rec, CREW_RECORD);
        int16_t hp = w->game.crew_hp[slot];
        if (hp < ends_s16(rec[RECORD_HP_MAX_AT], rec[RECORD_HP_MAX_AT + 1])) {
            rec[RECORD_HP_AT] = (uint8_t)((uint16_t)hp & 0xFFu);
            rec[RECORD_HP_AT + 1] = (uint8_t)((uint16_t)hp >> 8);
        }
        (void)file_seek(f, at, 0);
        (void)file_write(f, rec, CREW_RECORD);
    }
    file_close(f);
}

// ================================================================== [DR-1.0.1 #233] T-3.6

// [DR-1.0.1 #233] The captain's experience (crew[0].xp) plus v, wrapped to 32 bits.
static void ends_xp_add(PARTY *party, int32_t v)
{
    party->crew[0].xp = ends_s32((uint32_t)party->crew[0].xp + (uint32_t)v);
}

// [DR-1.0.1 #233] The captain's prestige (crew[0].prestige) plus v, one 8-bit add.
static void ends_prestige_add(PARTY *party, int v)
{
    party->crew[0].prestige =
        ends_s8((uint8_t)((uint32_t)(uint8_t)party->crew[0].prestige + (uint32_t)v));
}

// [DR-1.0.1 #233] Outcome 0 (CP_233 F-1): the mission's encounter done; then against a hostile
// start (above 65, signed) L = hull x 200 plus, with a positive morale whose tenth m is not 0, the
// low 32 bits of L x m over 100 (signed, truncating), floored at 0, prestige + 2 and + 1 for ship
// types 4 and 7, and the loop's 5000; else L = hull x 10 + morale x 2 floored at 0, prestige + 2
// then + 1 for types 4 and 7, else - 3.
static void ends_award_destroyed(World *w, PARTY *party)
{
    SF3_GAME *g = &w->game;
    if (g->mission_encounter != 0) {
        g->mission.state = (uint8_t)(g->mission.state | MISSION_STATE_DONE);
        ends_prestige_add(party, 1);
        ends_xp_add(party, XP_MISSION);
        g->mission_encounter = 0;
    }
    uint8_t type = w->dgroup.enemy_ship_type;
    bool rare = type == TYPE_4 || type == TYPE_7;
    if (g->hostility_start > HOSTILITY_LINE) {
        int32_t l = (int32_t)g->enemy.hull * XP_HULL_HOSTILE;
        if (g->enemy_morale > 0) {
            int32_t m = g->enemy_morale / MORALE_TENTH;
            if (m != 0) {
                int32_t product = ends_s32((uint32_t)l * (uint32_t)m);
                l = ends_s32((uint32_t)l + (uint32_t)(product / PERCENT));
            }
        }
        if (l < 0) {
            l = 0;
        }
        ends_xp_add(party, l);
        ends_prestige_add(party, 2);
        if (rare) {
            ends_prestige_add(party, 1);
        }
        ends_xp_add(party, XP_LOOP_HOSTILE);
        return;
    }
    int32_t l = (int32_t)g->enemy.hull * XP_HULL + (int32_t)g->enemy_morale * XP_MORALE;
    if (l < 0) {
        l = 0;
    }
    ends_xp_add(party, l);
    ends_prestige_add(party, 2);
    ends_prestige_add(party, rare ? 1 : -3);
}

// [DR-1.0.1 #233] TA-1.0.1.8 §4.4, AD-4 (CP_233 D-4, F-1): the captain's reward for an encounter's
// outcome, on w and party only (no draw, no file, no line). 0 the enemy destroyed (the static
// above); 1 xp + 2000; 2 xp + max(500 + morale, 10) + 1000, prestige + 1; 3 v = morale + (ship hull
// - enemy hull cut to 16 bits), xp - v when v is above 0, prestige - 2; any other value (unsigned
// above 3) nothing. Then always the prestige (signed 8-bit) clamped to -110..110. The ten-step
// loops are their sums (GD-1.0.1 RL-1). Original: SF3 encounter_award_captain (CODE_09FC:000C)
void encounter_award_captain(World *w, PARTY *party, int16_t outcome)
{
    SJ_TRACE_FN();
    SF3_GAME *g = &w->game;
    switch ((uint16_t)outcome) {
    case OUTCOME_DESTROYED:
        ends_award_destroyed(w, party);
        break;
    case OUTCOME_DISENGAGED:
        ends_xp_add(party, XP_LOOP_DISENGAGED);
        break;
    case OUTCOME_2: {
        int32_t l = XP_BASE_2 + (int32_t)g->enemy_morale;
        if (l < XP_FLOOR_2) {
            l = XP_FLOOR_2;
        }
        ends_xp_add(party, l);
        ends_prestige_add(party, 1);
        ends_xp_add(party, XP_LOOP_2);
        break;
    }
    case OUTCOME_3: {
        int32_t v = (int32_t)g->enemy_morale +
                    (int32_t)ends_w16((uint16_t)((uint16_t)g->ship.hull - (uint16_t)g->enemy.hull));
        if (v > 0) {
            ends_xp_add(party, -v);
        }
        ends_prestige_add(party, -2);
        break;
    }
    default:
        break;
    }
    if (party->crew[0].prestige > PRESTIGE_MAX) {
        party->crew[0].prestige = PRESTIGE_MAX;
    }
    if (party->crew[0].prestige < -PRESTIGE_MAX) {
        party->crew[0].prestige = -PRESTIGE_MAX;
    }
}

// [DR-1.0.1 #233] TA-1.0.1.8 §4.4, AD-4, AD-9 (GD-1.0.1 PD-68, RL-1; CP_233 D-5, F-3, F-8, F-9): on
// w, party and the file only. DEFAULT.CRW opened "r" (NULL: the original's error_exit(314h)); its
// count word read into a word set to 0 (F-8: the original's unset local); per record i (i < count,
// signed) at (16-bit i x 20Ch) + 2 with no carry (TA-1.0.1.8 AD-17 (f): AD-9's guard keeps i at or
// below 109, 57,118) read into a buffer zeroed once, crew_hp[10 + i] = its hp (+08h), the record
// written back unchanged; closed. GD-1.0.1 PD-68 (AD-9): a slot 10 + i past crew_hp's 120 words is
// FATAL_PORT before any of its record's steps. Then the split without a recount: sailors =
// crew_alive - the filled bridge positions (16-bit, signed); needed = the crew of the slots with an
// item; gunners_needed = needed; gunners and then sailing (crew_min, zero-extended) each take what
// they need of the sailors, or what is left; ship.crew = the 8-bit sum of the three.
// Original: SF3 crew_hp_reload_split (OVL01:15FA)
void crew_hp_reload_split(World *w, PARTY *party)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(str_reload_default_crw, str_reload_mode_r);
    if (f == NULL) {
        error_exit(ERROR_RELOAD_CRW);
    }
    uint8_t word[COUNT_WORD] = {0, 0};
    (void)file_read(f, word, COUNT_WORD);
    int16_t count = ends_s16(word[0], word[1]);
    uint8_t rec[CREW_RECORD] = {0};
    for (int16_t i = 0; i < count; i++) {
        int32_t slot = SAILORS_FIRST + (int32_t)i;
        if (slot >= CREW_HP_SLOTS) {
            proc_fatal(FATAL_PORT, 0, "crew_hp_reload_split");
        }
        int32_t at = (int32_t)(uint16_t)((uint32_t)(uint16_t)i * CREW_RECORD + COUNT_WORD);
        (void)file_seek(f, at, 0);
        (void)file_read(f, rec, CREW_RECORD);
        w->game.crew_hp[slot] = ends_s16(rec[RECORD_HP_AT], rec[RECORD_HP_AT + 1]);
        (void)file_seek(f, at, 0);
        (void)file_write(f, rec, CREW_RECORD);
    }
    file_close(f);

    uint16_t filled = 0;
    for (int i = 0; i < POSITIONS; i++) {
        if (party->crew_positions[i] != 0) {
            filled++;
        }
    }
    int16_t spare = ends_w16((uint16_t)((uint16_t)party->crew_alive - filled));
    uint16_t sum = 0;
    const SHIP *ship = &w->game.ship;
    for (int i = 0; i < SLOTS; i++) {
        if (ship->slots[i].item != 0) {
            sum = (uint16_t)(sum + (uint16_t)ship->slots[i].crew);
        }
    }
    int16_t needed = ends_w16(sum);
    party->gunners_needed = needed;
    int16_t gunners;
    if (needed > spare) {
        gunners = spare;
        spare = 0;
    } else {
        gunners = needed;
        spare = ends_w16((uint16_t)((uint16_t)spare - (uint16_t)needed));
    }
    int16_t crew_min = (int16_t)ship->crew_min;
    int16_t sailing;
    if (crew_min > spare) {
        sailing = spare;
        spare = 0;
    } else {
        sailing = crew_min;
        spare = ends_w16((uint16_t)((uint16_t)spare - (uint16_t)crew_min));
    }
    party->gunners = gunners;
    party->sailing_crew = sailing;
    party->spare_crew = spare;
    w->game.ship.crew = (uint8_t)((uint32_t)(uint16_t)spare + (uint32_t)(uint16_t)gunners +
                                  (uint32_t)(uint16_t)sailing);
}

// [DR-1.0.1 #233] The enemy's nine images freed, each pointer cleared (C7's helper's way).
static void ends_free_enemy_images(void)
{
    for (int i = 0; i < ENEMY_IMAGES; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
            g_sf3.enemy_ship_images[i] = NULL;
        }
    }
}

// [DR-1.0.1 #233] TA-1.0.1.8 §4.4, AD-7 (GD-1.0.1 PD-53, AC-32, RL-1; CP_233 D-6, F-2, F-11): in
// the original's order: story stage 7 sets the trigger; encounter_award_captain(1); the combat song
// stopped for the travel song; "DISENGAGING <captain>." in 14h; combat_state 0; the speed of the 10
// shots of each side and of the first 10 small arms of each side 0 (the other 15 kept, GD-1.0.1
// RL-1); the enemy's nine images freed and cleared; both penalties 0; " Disenaged." (the typo kept)
// and caplog_encounter_summary; enemy_present and the enemy object's kind 0. Then GD-1.0.1 PD-53
// (TA-1.0.1.8 AD-7): space_sailors_hp_store right before crew_hp_reload_split, which reloads what
// it stored (its error_exit(816h) now precedes the reload's 314h for a missing DEFAULT.CRW: F-11).
// Original: SF3 combat_disengage (CODE_0BC5:0DCE)
void combat_disengage(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    if (d->story_stage == STAGE_7) {
        d->story_trigger = 1;
    }
    encounter_award_captain(&g_world, &g_party, OUTCOME_DISENGAGED);
    if (d->travel_song == SONG_COMBAT) {
        mel_music_stop();
        d->travel_song = SONG_TRAVEL;
    }
    char captain[CAPTAIN_NAME + 1];
    memcpy(captain, g_party.crew[0].name, CAPTAIN_NAME);
    captain[CAPTAIN_NAME] = '\0';
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_disengaging_fmt, captain);
    textwin_print(g_sprintf_buf, COLOR_LINE);
    d->combat_state = 0;
    for (int i = 0; i < SHOTS_AND_ARMS; i++) {
        d->shots[i].speed = 0;
        d->enemy_shots[i].speed = 0;
        d->small_arms[i].speed = 0;
        d->enemy_small_arms[i].speed = 0;
    }
    ends_free_enemy_images();
    g->speed_penalty = 0;
    g->maneuver_penalty = 0;
    caplog_append((char *)str_log_disengaged);
    caplog_encounter_summary(&g_world, &g_party);
    d->enemy_present = 0;
    d->enemy_obj.kind = 0;
    // GD-1.0.1 PD-53, TA-1.0.1.8 AD-7 (CP_233 D-6).
    space_sailors_hp_store(&g_world);
    crew_hp_reload_split(&g_world, &g_party);
}

// [DR-1.0.1 #233] OPCREW.CRW's write-back (CP_233 F-5, F-6, F-8, F-9, D-12): opened "r" (NULL: the
// original's error_exit(832h)); its count word read into a word set to 0 and its records into a
// buffer zeroed once (F-8: the original's held DEFAULT.CRW's count and last record); per record i
// (i < count, signed) read whole, its hp (+08h) set to enemy_crew_hp[i] when that is below its
// hp_max (+0Ah, signed; also above the record's hp), written back whole either way. GD-1.0.1 PD-80
// (TA-1.0.1.8 AD-23): record i at 2 + i x 20Ch at full width, where the original kept the
// product's low 16 bits ((u16)(i x 20Ch) + 2 with carry, from record 126 on 10000h short); the
// loop, the test and every value written are the original's. An index past the table's 144
// (GD-1.0.1 PD-69, C5:AD-12) is FATAL_PORT before the record's steps (AD-17 (c)).
static void ends_opcrew_store(void)
{
    FILEOBJ *f = file_open(str_opcrew_crw, str_caplog_mode_r);
    if (f == NULL) {
        error_exit(ERROR_OPCREW);
    }
    uint8_t word[COUNT_WORD] = {0, 0};
    (void)file_read(f, word, COUNT_WORD);
    int16_t count = ends_s16(word[0], word[1]);
    uint8_t rec[CREW_RECORD] = {0};
    for (int16_t i = 0; i < count; i++) {
        if (i >= ENEMY_CREW_SLOTS) {
            proc_fatal(FATAL_PORT, 0, "board_enemy_ship");
        }
        // GD-1.0.1 PD-80, TA-1.0.1.8 AD-23: the original's (u16)(i x 20Ch) + 2, here at full width.
        int32_t at = (int32_t)i * CREW_RECORD + COUNT_WORD;
        (void)file_seek(f, at, 0);
        (void)file_read(f, rec, CREW_RECORD);
        int16_t hp = g_world.enemy_crew_hp[i];
        if (hp < ends_s16(rec[RECORD_HP_MAX_AT], rec[RECORD_HP_MAX_AT + 1])) {
            rec[RECORD_HP_AT] = (uint8_t)((uint16_t)hp & 0xFFu);
            rec[RECORD_HP_AT + 1] = (uint8_t)((uint16_t)hp >> 8);
        }
        (void)file_seek(f, at, 0);
        (void)file_write(f, rec, CREW_RECORD);
    }
    file_close(f);
}

// [DR-1.0.1 #233] TA-1.0.1.8 §4.8, AD-7, AD-15, AD-23 (GD-1.0.1 PD-4, PD-53, PD-80, RL-22, AC-32;
// CP_233 D-7, D-12, F-5 to F-9): in the original's order. Story stage 6 with an argument, the
// enemy's hull below half its hull_max (signed, truncating) and no trigger: the enemy stopped,
// tactic 6, hailed, "THEY ARE HAILING US." in 07h, the trigger set, and nothing else. Else
// " Boarded enemy ship!"; [DR-1.0.1 #339] the exec's three values read where the original formats
// them (the refusal 100 for flags bit 1, else 0; our and the enemy's ship types: TA-1.0.1.11 AD-3);
// combat_state 1; GD-1.0.1 PD-4 (AD-15): an open log entry (log_depth not 0, left as it is) moved
// as save_game_dialog moves it (error_exit(22Ch)); "temp.gsf" in g_sprintf_buf and save_game,
// [DR-1.0.1 #339] whose failure is error_exit(4Dh) before any write-back (TA-1.0.1.11 AD-4;
// GD-1.0.1 RL-22); each officer's hp lowered to crew_hp[i] (signed) and DEFAULT.PTY written;
// GD-1.0.1 PD-53 (AD-7): space_sailors_hp_store in the original's loop's place (error_exit(816h));
// OPCREW.CRW's write-back (ends_opcrew_store, GD-1.0.1 PD-80). [DR-1.0.1 #339] Then C11's exec
// (TA-1.0.1.11 §4.2, AD-3; CP_339 C-1): the timer suspended, sysmenu_free,
// wildspace_screen_shutdown, video_shutdown unregistered, the handlers run, and proc_exec of
// MODULE_OTC, which does not return. The magic number's sprintf, execl and error_exit(856h) have no
// counterpart (SJ_decomp docs/exe-flow.md "What the port does instead"). Original: SF3
// board_enemy_ship (CODE_0BC5:365C)
void board_enemy_ship(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    if (d->story_stage == STAGE_HAIL && d->story_arg != 0 &&
        g->enemy.hull < g->enemy.hull_max / 2 && d->story_trigger == 0) {
        d->enemy_obj.speed = 0;
        g->enemy_tactic = TACTIC_HAILING;
        g->hailed = 1;
        textwin_print((char *)str_board_hailing_us, COLOR_HAIL);
        d->story_trigger = 1;
        return;
    }
    caplog_append((char *)str_log_boarded);
    // [DR-1.0.1 #339] The exec's values, read where the original formats them (TA-1.0.1.11 AD-3;
    // CP_339 D-5).
    uint8_t refusal = (g->flags & FLAG_NO_PARLEY) != 0 ? REFUSAL_NO_PARLEY : 0;
    uint8_t ship_type = g->ship.type;
    uint8_t enemy_type = g->enemy.type;
    d->combat_state = 1;
    // GD-1.0.1 PD-4, TA-1.0.1.8 AD-15 (CP_233 F-7): before the snapshot's copy into g_sprintf_buf,
    // which the move's chunks use.
    if (g->log_depth != 0) {
        caplog_entry_move(ERROR_CAPLOG);
    }
    memcpy(g_sprintf_buf, str_temp_gsf, sizeof str_temp_gsf);
    // [DR-1.0.1 #339] TA-1.0.1.11 AD-4 (GD-1.0.1 RL-22): a snapshot not written ends here, before
    // any write-back.
    if (save_game(g_sprintf_buf) != 0) {
        error_exit(ERROR_SNAPSHOT);
    }
    for (int i = 0; i < OFFICERS; i++) {
        if (g->crew_hp[i] < g_party.crew[i].hp) {
            g_party.crew[i].hp = g->crew_hp[i];
        }
    }
    party_write(&g_party, str_board_default_pty);
    // GD-1.0.1 PD-53, TA-1.0.1.8 AD-7: the original's DEFAULT.CRW loop.
    space_sailors_hp_store(&g_world);
    ends_opcrew_store();
    // [DR-1.0.1 #339] TA-1.0.1.11 §4.2, AD-3 (CP_339 C-1): the original's teardown, then E2.
    g_timer_suspended = TIMER_EXEC;
    sysmenu_free();
    wildspace_screen_shutdown();
    shutdown_unregister(video_shutdown);
    shutdown_run_all();
    proc_exec(&(ModuleRequest){.module = MODULE_OTC,
                               .otc_our_type = ship_type,
                               .otc_enemy_type = enemy_type,
                               .otc_refusal = refusal});
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
