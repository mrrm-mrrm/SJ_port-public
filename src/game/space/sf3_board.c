// [DR-1.0.1 #340] game/space: the fight's results back in SF3 (TA-1.0.1.11 §4.1, §4.4, AD-8,
// AD-12, AD-13; GD-1.0.1 PD-2, PD-3, PD-5, PD-6, PD-95, RL-1, RL-4, RL-22; IP-1.0.1.11 T-1.2;
// coding plan CP_340 D-1 to D-3, F-1 to F-8): board_result_apply, in the original's six steps and
// order, and the port-only rule function board_member_merge (GD:PD-3), with the strings only they
// read. SJ_decomp src/sf3/OVL32.c 110-255; SF3's disassembly linear 72350-726EA; docs/game/
// sf3-outcomes.md "Back from the boarding", "Quirks"; docs/exe-flow.md D3, D5. AD-8's two changes:
// each BOARD.CRW record is merged (board_member_merge), not copied whole, and the sailors are
// matched by walking DEFAULT.CRW with board_crew_build's own hp > 0 test (GD:PD-5), each written
// at his own record. AD-12 (F-1 to F-8): a crew_hp slot of 120 or more, a BOARD.CRW sailor with no
// record left and an enemy record past WORLD_ENEMY_CREW_HP_SLOTS are FATAL_PORT; the count word
// and the shared record buffer start at 0, where the original kept its stack (F-3, F-4; reached
// by no file a port flow makes: GD:RL-4). AD-13: the function draws nothing of its own and opens
// no input box.
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/files/files.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The strings the function reads (GLOBALS.tsv; SF3.bin), this file their only reader.
// [DR-1.0.1 #343] "r" (4198) is space_internal.h's, a second reader being sf3_loot.c (CP_343 D-6).
SPACE_STRING(str_board_crw_result, 10, "board.crw");           /* 418E */
SPACE_STRING(str_board_result_default_crw, 12, "default.crw"); /* 419A */
SPACE_STRING(str_board_result_default_pty, 12, "default.pty"); /* 41A6 */
SPACE_STRING(str_board_result_opcrew_crw, 11, "opcrew.crw");   /* 41B2 */

// The three error codes (TA-1.0.1.11 §7); the 10 officers, the sailors' first crew_hp slot and
// crew_hp's 120; the bridge's 6 positions and the ship's 10 slots; the count word's 2 bytes; a
// record's hp (+08h); EASY's speed 8 and the reverse limit 2; the hailing tactic 6; the combat
// song 2 and the travel song 1.
enum {
    ERROR_BOARD_CRW = 0x2C,
    ERROR_DEFAULT_CRW = 0x3C,
    ERROR_OPCREW_CRW = 0x79,
    OFFICERS = 10,
    SAILORS_FIRST = 10,
    CREW_HP_SLOTS = 120,
    POSITIONS = 6,
    SLOTS = 10,
    COUNT_WORD = 2,
    RECORD_HP_AT = 0x08,
    EASY_SPEED = 8,
    REVERSE_MAX = 2,
    TACTIC_HAILING = 6,
    SONG_COMBAT = 2,
    SONG_TRAVEL = 1
};

_Static_assert(CHARACTER_SIZE == 0x20C, "CHR.md");
_Static_assert(sizeof g_world.game.crew_hp / sizeof g_world.game.crew_hp[0] == CREW_HP_SLOTS,
               "01F2");
_Static_assert(sizeof g_world.enemy_crew_hp / sizeof g_world.enemy_crew_hp[0] ==
                   WORLD_ENEMY_CREW_HP_SLOTS,
               "GD-1.0.1 PD-69");
_Static_assert(sizeof g_party.crew_positions == POSITIONS, "+14A2");
_Static_assert(sizeof g_world.game.ship.slots / sizeof g_world.game.ship.slots[0] == SLOTS, "+D6");

// A little-endian 16-bit word as the original's int, without an implementation-defined conversion.
static int16_t board_s16(uint8_t lo, uint8_t hi)
{
    uint16_t v = (uint16_t)(lo | (hi << 8));
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// The 16- and 8-bit wraps the original's registers make (CODE_GUIDELINE; as sf3_ends.c's).
static int16_t board_w16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int8_t board_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

// TA-1.0.1.11 §4.4 (GD:PD-3; CP_340 D-2): out is fight with before's spell_lock, ai, ac_bonus,
// save_bonus[0..4] and thac0; an officer also takes before's item_ids (GD:PD-95 holds in
// DEFAULT.PIM); a sailor whose before has hp_max 0 gets hp_max 0. out is assigned last, so it may
// alias fight or before. Port-only, a rule function: no trace, no global.
void board_member_merge(CHARACTER *out, const CHARACTER *fight, const CHARACTER *before,
                        bool officer)
{
    CHARACTER m = *fight;
    m.spell_lock = before->spell_lock;
    m.ai = before->ai;
    m.ac_bonus = before->ac_bonus;
    memcpy(m.save_bonus, before->save_bonus, sizeof m.save_bonus);
    m.thac0 = before->thac0;
    if (officer) {
        memcpy(m.item_ids, before->item_ids, sizeof m.item_ids);
    } else if (before->hp_max == 0) {
        m.hp_max = 0;
    }
    *out = m;
}

// Step 2 (TA-1.0.1.11 AD-8; GD:PD-5; CP_340 D-3, F-1): DEFAULT.CRW walked from its first record
// (offset 2) to its first short read, as board_crew_build walks it. A record r with hp above 0
// takes BOARD.CRW's next record (rec): its slot 10 + r of 120 or more is FATAL_PORT before any
// write (AD-12; C8:AD-17 (c)); merged as a sailor with the record as read, crew_hp[10 + r] the
// fight's hp, counted when above 0, and written at 2 + r x 20Ch (a port-only seek: the original
// wrote in sequence). A record with hp below 1 stays, with its crew_hp. A short read of BOARD.CRW
// ends the walk; when DEFAULT.CRW ends first, BOARD.CRW is read once more (the original's last,
// short read) and a whole record there is a sailor with nowhere to go: FATAL_PORT (AD-8).
static void board_sailors_apply(FILEOBJ *board, FILEOBJ *crw, uint8_t *rec)
{
    uint8_t own[CHARACTER_SIZE];
    memset(own, 0, sizeof own);
    CHARACTER before;
    CHARACTER fight;
    (void)file_seek(crw, COUNT_WORD, 0);
    bool crw_ended = false;
    for (int32_t r = 0;; r++) {
        if (file_read(crw, own, CHARACTER_SIZE) != CHARACTER_SIZE) {
            crw_ended = true;
            break;
        }
        world_character_read(own, &before);
        if (before.hp < 1) {
            continue;
        }
        if (file_read(board, rec, CHARACTER_SIZE) != CHARACTER_SIZE) {
            break;
        }
        int32_t slot = SAILORS_FIRST + r;
        if (slot >= CREW_HP_SLOTS) {
            proc_fatal(FATAL_PORT, 0, "board_result_apply");
        }
        world_character_read(rec, &fight);
        board_member_merge(&before, &fight, &before, false);
        g_world.game.crew_hp[slot] = fight.hp;
        if (fight.hp > 0) {
            g_party.crew_alive++;
        }
        world_character_write(&before, own);
        (void)file_seek(crw, COUNT_WORD + r * CHARACTER_SIZE, 0);
        (void)file_write(crw, own, CHARACTER_SIZE);
    }
    if (crw_ended && file_read(board, rec, CHARACTER_SIZE) == CHARACTER_SIZE) {
        proc_fatal(FATAL_PORT, 0, "board_result_apply");
    }
}

// Step 4 (CP_340 F-2): spare = crew_alive - the filled positions; gunners_needed the crew of the
// slots with an item; the gunners and then the sailing crew (crew_min, zero-extended) each take
// what they need of the spare, or what is left (signed tests); ship.crew their 8-bit sum. Every
// value wraps at 16 bits as the original's registers.
static void board_split(void)
{
    PARTY *p = &g_party;
    SHIP *ship = &g_world.game.ship;
    uint16_t filled = 0;
    for (int i = 0; i < POSITIONS; i++) {
        if (p->crew_positions[i] != 0) {
            filled++;
        }
    }
    int16_t spare = board_w16((uint16_t)((uint16_t)p->crew_alive - filled));
    uint16_t sum = 0;
    for (int i = 0; i < SLOTS; i++) {
        if (ship->slots[i].item != 0) {
            sum = (uint16_t)(sum + (uint16_t)ship->slots[i].crew);
        }
    }
    int16_t needed = board_w16(sum);
    p->gunners_needed = needed;
    int16_t gunners;
    if (needed > spare) {
        gunners = spare;
        spare = 0;
    } else {
        gunners = needed;
        spare = board_w16((uint16_t)((uint16_t)spare - (uint16_t)needed));
    }
    int16_t crew_min = (int16_t)ship->crew_min;
    int16_t sailing;
    if (crew_min > spare) {
        sailing = spare;
        spare = 0;
    } else {
        sailing = crew_min;
        spare = board_w16((uint16_t)((uint16_t)spare - (uint16_t)crew_min));
    }
    p->gunners = gunners;
    p->sailing_crew = sailing;
    p->spare_crew = spare;
    ship->crew = (uint8_t)(((uint32_t)(uint16_t)spare + (uint32_t)(uint16_t)gunners +
                            (uint32_t)(uint16_t)sailing) &
                           0xFFu);
}

// Step 5 (CP_340 F-3, F-5, F-6): OPCREW.CRW opened "r" (error_exit(79h)); the enemy crew table
// cleared whole (C5§4.2); the count word read into a word set to 0; per k below the count (signed)
// a k of WORLD_ENEMY_CREW_HP_SLOTS or more FATAL_PORT before its read (AD-12), else the record read
// unchecked into rec and entry k its hp, counted when above 0. Returns the count of the living.
static int16_t board_enemies_apply(uint8_t *rec)
{
    FILEOBJ *f = file_open(str_board_result_opcrew_crw, str_board_result_mode_r);
    if (f == NULL) {
        error_exit(ERROR_OPCREW_CRW);
    }
    for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        g_world.enemy_crew_hp[k] = 0;
    }
    uint8_t word[COUNT_WORD] = {0, 0};
    (void)file_read(f, word, COUNT_WORD);
    int16_t count = board_s16(word[0], word[1]);
    int16_t alive = 0;
    for (int16_t k = 0; k < count; k++) {
        if (k >= WORLD_ENEMY_CREW_HP_SLOTS) {
            proc_fatal(FATAL_PORT, 0, "board_result_apply");
        }
        (void)file_read(f, rec, CHARACTER_SIZE);
        int16_t hp = board_s16(rec[RECORD_HP_AT], rec[RECORD_HP_AT + 1]);
        g_world.enemy_crew_hp[k] = hp;
        if (hp > 0) {
            alive++;
        }
    }
    file_close(f);
    return alive;
}

// TA-1.0.1.11 §4.4, AD-8, AD-12 (GD:PD-2, PD-3, PD-5, RL-1, RL-22; CP_340 D-3, F-1 to F-8), in the
// original's order. 1: BOARD.CRW opened "r" (error_exit(2Ch)); crew_alive 0; each of its first 10
// records read unchecked into a buffer zeroed once (F-4), crew_hp[i] its hp, merged into
// g_party.crew[i] (board_member_merge, officer), counted when the hp is above 0. 2: DEFAULT.CRW
// opened "r" (error_exit(3Ch)) and walked (board_sailors_apply); BOARD.CRW, then DEFAULT.CRW
// closed; the count word not written. 3: DEFAULT.PTY written, before the split (kept: GD:RL-1).
// 4: the split (board_split). 5: the enemy crew table from OPCREW.CRW (board_enemies_apply). 6:
// ship_crew_update with maneuver_penalty (sign-extended), EASY (difficulty 0) maneuver 0;
// ship_speed_update with speed_penalty (zero-extended) on g_rand, EASY a speed below 8 (signed) 8;
// reverse_speed_max the speed (signed) up to 2; with no enemy record above 0, enemy_tactic 6, the
// enemy object's speed 0 and the combat song stopped (travel_song 2 becomes 1). Draws only in
// ship_speed_update. Original: SF3 board_result_apply (OVL32:0000)
void board_result_apply(void)
{
    SJ_TRACE_FN();
    uint8_t rec[CHARACTER_SIZE];
    memset(rec, 0, sizeof rec);
    CHARACTER fight;

    FILEOBJ *board = file_open(str_board_crw_result, str_board_result_mode_r);
    if (board == NULL) {
        error_exit(ERROR_BOARD_CRW);
    }
    g_party.crew_alive = 0;
    for (int i = 0; i < OFFICERS; i++) {
        (void)file_read(board, rec, CHARACTER_SIZE);
        world_character_read(rec, &fight);
        g_world.game.crew_hp[i] = fight.hp;
        board_member_merge(&g_party.crew[i], &fight, &g_party.crew[i], true);
        if (g_party.crew[i].hp > 0) {
            g_party.crew_alive++;
        }
    }
    FILEOBJ *crw = file_open(str_board_result_default_crw, str_board_result_mode_r);
    if (crw == NULL) {
        error_exit(ERROR_DEFAULT_CRW);
    }
    board_sailors_apply(board, crw, rec);
    file_close(board);
    file_close(crw);

    party_write(&g_party, str_board_result_default_pty);
    board_split();
    int16_t alive = board_enemies_apply(rec);

    SHIP *ship = &g_world.game.ship;
    ship_crew_update(&g_world, &g_party, ship, (int16_t)g_world.game.maneuver_penalty);
    if (g_prefs.difficulty == 0) {
        ship->maneuver = 0;
    }
    ship_speed_update(&g_party, ship, (int16_t)g_world.game.speed_penalty, &g_rand);
    if (g_prefs.difficulty == 0 && board_s8(ship->speed) < EASY_SPEED) {
        ship->speed = EASY_SPEED;
    }
    int16_t speed = board_s8(ship->speed);
    g_world.dgroup.reverse_speed_max = (int16_t)(speed > REVERSE_MAX ? REVERSE_MAX : speed);
    if (alive == 0) {
        g_world.game.enemy_tactic = TACTIC_HAILING;
        g_world.dgroup.enemy_obj.speed = 0;
        if (g_world.dgroup.travel_song == SONG_COMBAT) {
            mel_music_stop();
            g_world.dgroup.travel_song = SONG_TRAVEL;
        }
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
