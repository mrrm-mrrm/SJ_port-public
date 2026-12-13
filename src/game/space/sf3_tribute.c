// [DR-1.0.1 #244] [DR-1.0.1 #245] game/space: OVL33 whole (TA-1.0.1.8 §4.1, §4.2, §4.4, §4.7,
// AD-1, AD-4, AD-10, AD-17, AD-21, AD-24; GD-1.0.1 RL-1, RL-4, PD-36, PD-45, PD-81, Q-15;
// IP-1.0.1.8 T-5.2, T-5.3; coding plans CP_244 D-2, CP_245 D-1): parley_talk_reply (#244), then
// cargo_transfer, tribute_pay_haggle and tribute_take_haggle (#245), with the strings only they
// read. SJ_decomp src/sf3/OVL33.c and SF3's disassembly (linear 74230-75199);
// docs/game/sf3-outcomes.md "The parley", "Tribute", "Quirks"; docs/formats/CRG.md.
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL33's strings the talk's reply reads, with their DGROUP offsets (SF3.bin; CP_244 F-7).
SPACE_STRING(str_talk_hello, 7, "HELLO.");                                     /* 4426 */
SPACE_STRING(str_talk_told_all, 39, "FARE WELL, I HAVE TOLD YOU ALL I KNOW."); /* 442D */
SPACE_STRING(str_talk_thats_all, 18, "THATS ALL I KNOW.");                     /* 4454 */
SPACE_STRING(str_talk_insulted, 23, "I AM INSULTED, GOODBYE");                 /* 4466 */
SPACE_STRING(str_talk_is_true, 12, "IT IS TRUE.");                             /* 447D */
SPACE_STRING(str_talk_kidding_fmt, 18, "I WAS KIDDING, %s");                   /* 4489 */
SPACE_STRING(str_talk_goodbye, 9, "GOODBYE.");                                 /* 449B */

// [DR-1.0.1 #245] The tribute's strings (CP_245 F-9); "BYE." is "GOODBYE." from its fifth byte.
SPACE_STRING(str_tribute_thank_you, 11, "THANK YOU.");             /* 44A4 */
SPACE_STRING(str_tribute_op_crg, 7, "op.crg");                     /* 44AF */
SPACE_STRING(str_tribute_mode_r, 2, "r");                          /* 44B6 */
SPACE_STRING(str_cargo_transferred, 17, "CARGO TRANSFERED");       /* 44B8 */
SPACE_STRING(str_enemy_has_no_cargo, 19, "ENEMY HAS NO CARGO");    /* 44C9 */
SPACE_STRING(str_tribute_default_crg, 12, "default.crg");          /* 44DC */
SPACE_STRING(str_demand_gold_fmt, 25, "I WANT %ld OF YOUR GOLD."); /* 44E8 */
SPACE_STRING(str_demand_gold_cargo_fmt, 46,
             "I WANT %ld GOLD AND %d PERCENT OF YOUR CARGO.");       /* 4501 */
SPACE_STRING(str_demand_fool_die, 11, "FOOL, DIE!");                 /* 452F */
SPACE_STRING(str_demand_all, 32, "I WANT ALL YOUR GOLD AND CARGO!"); /* 453A */
SPACE_STRING(str_offer_greedy_swine, 19, "GREEDY SWINE, DIE!");      /* 455A */
SPACE_STRING(str_offer_gold_fmt, 25, "I 'LL GIVE YOU %ld GOLD.");    /* 456D */
SPACE_STRING(str_offer_gold_cargo_fmt, 52,
             "I 'LL GIVE YOU %ld GOLD AND %d PERCENT OF MY CARGO.");     /* 4586 */
SPACE_STRING(str_offer_all, 37, "I'LL GIVE YOU ALL MY GOLD AND CARGO!"); /* 45BA */

enum { TB_BYE_AT = 4 };
_Static_assert(sizeof str_talk_goodbye > TB_BYE_AT, "449B + 4");

// CP_244 F-4, F-5: the d100 and its thresholds, the choices, the modes, the tactic, the menus, the
// rumour's buffer (the original's 258-byte local) and the longest rumour the kidding text holds in
// g_sprintf_buf (256 bytes: the format's 15 characters, the rumour and the NUL).
enum {
    TB_D100 = 100,
    TB_TALKED_HELLO = 45,
    TB_THATS_ALL = 50,
    TB_RUMOUR = 75,
    TB_TRUE = 50,
    TB_INSULTED_TRUE = 50,
    TB_INSULTED = 45,
    TB_KIDDING = 30,
    TB_CHOICE_MORE = 1,
    TB_CHOICE_DOUBT = 2,
    TB_CHOICE_GOODBYE = 3,
    TB_MODE_FALSE = 0,
    TB_MODE_TRUE = 1,
    TB_MODE_HELLO = 2,
    TB_TACTIC_LEAVE = 4,
    TB_MENU_TALK = 4,
    TB_MENU_NONE = 7,
    TB_RUMOUR_BUF = 0x102,
    TB_KIDDING_MAX = 240,
    // [DR-1.0.1 #245] CP_245 F-1, F-3, F-4: the share's divisor, the nudges' roll and caps, the
    // haggles' divisors, rolls and modes, the morale and d100 thresholds, the menus, the tactic,
    // the box's colour, the award's outcomes and the calm song.
    TB_PERCENT = 100,
    TB_NUDGE = 20,
    TB_PCT_MAX = 100,
    TB_PAY_K_DIV = 67,
    TB_PAY_UP = 50,
    TB_PAY_MODE_ROLL = 50,
    TB_PAY_MODE_DIV = 25,
    TB_PAY_BOLD = 20,
    TB_TAKE_KIND_ROLL = 3,
    TB_TAKE_CHOICE_MAX = 200,
    TB_TAKE_MODE_ROLL = 75,
    TB_TAKE_MODE_DIV = 50,
    TB_TAKE_SCARED = -10,
    TB_TAKE_ALL = 15,
    TB_TAKE_BOLD = 10,
    TB_TAKE_HALVE_ABOVE = 5000,
    TB_TAKE_HALVE = 30,
    TB_HOSTILITY_ROLL = 10,
    TB_HOSTILE = 0x42,
    TB_MODE_GOLD = 0,
    TB_MODE_GOLD_CARGO = 1,
    TB_MODE_ALL = 2,
    TB_MODE_THREAT = 3,
    TB_MENU_PAY = 1,
    TB_MENU_TAKE = 2,
    TB_TACTIC_ATTACK = 0,
    TB_BOX_COLOR = 0x20,
    TB_AWARD_HOSTILE = 2,
    TB_AWARD_CALM = 3,
    TB_SONG_CALM = 1
};
_Static_assert(sizeof g_sprintf_buf == sizeof str_talk_kidding_fmt - 3 + TB_KIDDING_MAX + 1,
               "15 + 240 + 1");

// A roll of 0 to k - 1 from a draw: r x k / 8000h, C's truncating division as LDIV@'s.
static int16_t tribute_scale(int16_t r, int32_t k) { return (int16_t)((int32_t)r * k / 0x8000); }

// Every draw is written in its function's own body, so that a trace build's rand.tsv names it
// (TA-1.0.1.1 §4.6; as sf3_parley.c's PARLEY_ROLL).
#define TRIBUTE_ROLL(k) tribute_scale(brand_rand(&g_rand), (k))

// CP_244 F-4, F-5 (d): a rumour's record (TEXT1.RUM when is_true, else TEXT2.RUM) picked
// (rumor_pick_index: 1 or 2 draws) and read into rumour, zeroed first (the original's was not;
// every shipped record is read whole, so nothing reads the zeros).
static void tribute_rumour_read(uint8_t is_true, char rumour[TB_RUMOUR_BUF])
{
    memset(rumour, 0, TB_RUMOUR_BUF);
    int16_t index = rumor_pick_index(&g_world, &g_rand);
    (void)rumor_read(is_true, index, rumour);
}

// CP_244 F-4, F-6: a rumour said after the first reply: the mode stored (parley_mode_set), then
// the rumour read and said.
static void tribute_rumour_say(PARLEY *state, uint8_t is_true)
{
    char rumour[TB_RUMOUR_BUF];
    parley_mode_set(state, is_true);
    tribute_rumour_read(is_true, rumour);
    parley_say(rumour);
}

// CP_244 F-4, F-5 (c), F-6: "I WAS KIDDING, <rumour>" through g_sprintf_buf, then the mode stored
// (after the words, as the original). AD-17 (c): a rumour above 240 characters, which would write
// past g_sprintf_buf, is FATAL_PORT "parley_talk_reply" before the format (the shipped records hold
// at most 157).
static void tribute_kidding_say(PARLEY *state, uint8_t is_true)
{
    char rumour[TB_RUMOUR_BUF];
    tribute_rumour_read(is_true, rumour);
    if (strlen(rumour) > TB_KIDDING_MAX) {
        proc_fatal(FATAL_PORT, 0, "parley_talk_reply");
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_talk_kidding_fmt, rumour);
    parley_say(g_sprintf_buf);
    parley_mode_set(state, is_true);
}

// TA-1.0.1.8 §4.7, AD-10, AD-17 (CP_244 F-4-F-6, F-9; GD:RL-1, PD-36): the talk's reply. talked_out
// set, whatever the choice: a d100 below 45 is mode 2 and "HELLO.", 0; else "FARE WELL, I HAVE TOLD
// YOU ALL I KNOW.", tactic 4, talked_out 1, 1. Else by state->choice: 1 (TELL ME MORE.) a d100
// below 50 "THATS ALL I KNOW.", tactic 4, talked_out 1, 1; else a d100 below 75 a rumour (a d100
// below 50 a true one, mode 1, else a false one, mode 0, the mode stored before the pick), 0; else
// mode 2 and "HELLO.", 0. 2 (I DON'T BELEIVE.), mode 1: a d100 below 50 "I AM INSULTED, GOODBYE",
// tactic 4, 1; else "IT IS TRUE.", 0. 2, any other mode (a greeting judged as a false rumour): a
// d100 below 45 insulted, tactic 4, 1; else a d100 below 30 "I WAS KIDDING, <rumour>" (a d100
// below 50 a true one and then mode 1, else a false one and then mode 0), 0; else "IT IS TRUE.",
// 0. 3 (THANKS, GOODBYE.): "GOODBYE.", tactic 4, 1. Any other choice: nothing said, 0. Then menu 4
// for 0, else menu 7; the result returned. Insulted and GOODBYE. leave talked_out; nothing touches
// enemy_intent. Every mode store goes through parley_mode_set (AD-10). Draws: 1 or 2, a rumour 3
// and the pick's 1 or 2; none for choice 3 and the others.
// Original: SF3 parley_talk_reply (OVL33:01E6)
int16_t parley_talk_reply(GADGET *buttons, char *actions, PARLEY *state)
{
    SJ_TRACE_FN();
    SF3_GAME *g = &g_world.game;
    int16_t result = 0;
    if (g->talked_out != 0) {
        if (TRIBUTE_ROLL(TB_D100) < TB_TALKED_HELLO) {
            parley_mode_set(state, TB_MODE_HELLO);
            parley_say((char *)str_talk_hello);
        } else {
            parley_say((char *)str_talk_told_all);
            result = 1;
            g->enemy_tactic = TB_TACTIC_LEAVE;
            g->talked_out = 1;
        }
    } else {
        switch (state->choice) {
        case TB_CHOICE_MORE:
            if (TRIBUTE_ROLL(TB_D100) < TB_THATS_ALL) {
                parley_say((char *)str_talk_thats_all);
                result = 1;
                g->enemy_tactic = TB_TACTIC_LEAVE;
                g->talked_out = 1;
            } else if (TRIBUTE_ROLL(TB_D100) < TB_RUMOUR) {
                if (TRIBUTE_ROLL(TB_D100) < TB_TRUE) {
                    tribute_rumour_say(state, TB_MODE_TRUE);
                } else {
                    tribute_rumour_say(state, TB_MODE_FALSE);
                }
            } else {
                parley_mode_set(state, TB_MODE_HELLO);
                parley_say((char *)str_talk_hello);
            }
            break;
        case TB_CHOICE_DOUBT:
            if (state->mode == TB_MODE_TRUE) {
                if (TRIBUTE_ROLL(TB_D100) < TB_INSULTED_TRUE) {
                    parley_say((char *)str_talk_insulted);
                    result = 1;
                    g->enemy_tactic = TB_TACTIC_LEAVE;
                } else {
                    parley_say((char *)str_talk_is_true);
                }
            } else if (TRIBUTE_ROLL(TB_D100) < TB_INSULTED) {
                parley_say((char *)str_talk_insulted);
                result = 1;
                g->enemy_tactic = TB_TACTIC_LEAVE;
            } else if (TRIBUTE_ROLL(TB_D100) < TB_KIDDING) {
                if (TRIBUTE_ROLL(TB_D100) < TB_TRUE) {
                    tribute_kidding_say(state, TB_MODE_TRUE);
                } else {
                    tribute_kidding_say(state, TB_MODE_FALSE);
                }
            } else {
                parley_say((char *)str_talk_is_true);
            }
            break;
        case TB_CHOICE_GOODBYE:
            parley_say((char *)str_talk_goodbye);
            result = 1;
            g->enemy_tactic = TB_TACTIC_LEAVE;
            break;
        default:
            break;
        }
    }
    parley_choices_show(result == 0 ? TB_MENU_TALK : TB_MENU_NONE, buttons, actions, state);
    return result;
}

// ------------------------------------------------------------- [DR-1.0.1 #245] the tribute

// [DR-1.0.1 #245] Port-only wraps (CP_245 F-8; sf3_parley.c's parley_s16 way): a value's low 8,
// 16 or 32 bits as the original's signed byte, word or long, without an implementation-defined
// conversion.
static int8_t tribute_s8(int32_t v)
{
    uint8_t u = (uint8_t)(uint32_t)v;
    return u < 0x80u ? (int8_t)u : (int8_t)((int32_t)u - 0x100);
}

static int16_t tribute_s16(int32_t v)
{
    uint16_t u = (uint16_t)(uint32_t)v;
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int32_t tribute_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// [DR-1.0.1 #245] CP_245 F-1, F-3, F-4, F-8: pct percent of an amount as LXMUL@ and LDIV@ give it:
// the product's low 32 bits, signed, divided by 100 truncating.
static int32_t tribute_share(int32_t amount, int32_t pct)
{
    return tribute_s32((uint32_t)amount * (uint32_t)pct) / TB_PERCENT;
}

// [DR-1.0.1 #245] CP_245 F-3, F-4, F-8: a share less a roll, below 0 made 0 (8-bit, signed).
static void tribute_pct_down(int8_t *pct, int16_t roll)
{
    *pct = tribute_s8((int32_t)*pct - roll);
    if (*pct < 0) {
        *pct = 0;
    }
}

// [DR-1.0.1 #245] CP_245 F-3, F-8: a share plus a roll, above 100 made 100 (8-bit, signed).
static void tribute_pct_up(int8_t *pct, int16_t roll)
{
    *pct = tribute_s8((int32_t)*pct + roll);
    if (*pct > TB_PCT_MAX) {
        *pct = TB_PCT_MAX;
    }
}

// [DR-1.0.1 #245] CP_245 F-3, F-4, F-8: the choice less a roll, below 0 made 0 (16-bit, signed).
static void tribute_choice_down(PARLEY *state, int16_t roll)
{
    state->choice = tribute_s16((int32_t)state->choice - roll);
    if (state->choice < 0) {
        state->choice = 0;
    }
}

// [DR-1.0.1 #245] CP_245 F-3, F-4, F-8: the choice plus a roll, above max made max.
static void tribute_choice_up(PARLEY *state, int16_t roll, int16_t max)
{
    state->choice = tribute_s16((int32_t)state->choice + roll);
    if (state->choice > max) {
        state->choice = max;
    }
}

// [DR-1.0.1 #245] TA-1.0.1.8 §4.4, §4.7, AD-4, AD-17, AD-21, AD-24 (CP_245 F-1, F-2, F-7; GD:PD-45,
// PD-81, RL-1, RL-4): percent of the cargo file from moved into the cargo file to. The count starts
// at 0, so a missing from is an empty hold (AD-24); a count of 0 returns with nothing written. Else
// the total of the amounts (unsigned, 32-bit) times percent (the low 32 bits) over 100 is the
// quota; while it is above 0: the pick is the first record with an amount and a price above the
// best so far (signed 32-bit, from 0: a price of 0 or less never moves); none ends the quota; an
// amount below the quota (32-bit) is appended whole to to and taken off the quota, the record's
// amount made 0; else GD:PD-45: to gets a copy whose amount is the quota's low word, which the
// record loses, and the quota ends. Then from is deleted and every record with an amount appended
// to it in index order (an amount-0 record is dropped); GD:PD-81: when that appended none, from is
// written as the empty cargo file (the count 0, no record). The block is freed. Records at full
// width (AD-21); no global read, no draw, no presentation (seam 3).
// Original: SF3 cargo_transfer (OVL33:0000)
void cargo_transfer(int16_t percent, char *to, char *from)
{
    SJ_TRACE_FN();
    int16_t count = 0;
    CARGO *block = cargo_file_load(from, &count);
    if (count == 0) {
        return;
    }
    uint32_t total = 0;
    for (int16_t i = 0; i < count; i++) {
        total += block[i].amount;
    }
    int32_t quota = tribute_share(tribute_s32(total), percent);
    while (quota > 0) {
        int32_t best = 0;
        int16_t pick = 0;
        for (int16_t i = 0; i < count; i++) {
            if (block[i].amount != 0 && block[i].price > best) {
                best = block[i].price;
                pick = i;
            }
        }
        if (best == 0) {
            quota = 0;
            continue;
        }
        CARGO *rec = &block[pick];
        if ((int32_t)rec->amount < quota) {
            cargo_file_append(rec, to);
            quota -= rec->amount;
            rec->amount = 0;
        } else {
            CARGO part = *rec;
            part.amount = (uint16_t)quota;
            cargo_file_append(&part, to);
            rec->amount = (uint16_t)(rec->amount - part.amount);
            quota = 0;
        }
    }
    (void)files_unlink(from);
    int16_t kept = 0;
    for (int16_t i = 0; i < count; i++) {
        if (block[i].amount != 0) {
            cargo_file_append(&block[i], from);
            kept++;
        }
    }
    if (kept == 0) {
        cargo_file_save(NULL, from, 0);
    }
    mem_free(block, NULL);
}

// [DR-1.0.1 #245] TA-1.0.1.8 §4.7, AD-10, AD-17 (CP_245 F-3, F-5-F-10; GD:RL-1, PD-36, §13): the
// enemy's demand after our I SURRENDER. AGREED (choice below 0): 1, menu 7, "THANK YOU.", intent 0,
// tactic 4; gold_pct of the captain's gold moves to enemy_gold; OP.CRG's count word (0 for no file
// or a short one) gives the box "ENEMY HAS NO CARGO" (0) or "CARGO TRANSFERED" (the enemy's hold:
// kept); cargo_transfer(cargo_pct, op.crg, default.crg), whatever the last demand said; no draw.
// Haggling: k = (d100 + choice) / 67 (16-bit): 0 choice and both shares less a roll(20) each (below
// 0: 0); 1 a d100 below 50 both shares plus a roll(20) (above 100: 100), else less; 2 choice and
// both plus a roll(20) (above 100: 100); another k nothing. The demand g = gold_pct of the
// captain's gold, then mode = (roll(50) + choice) / 25's low byte, above 3 made 3: 0 "I WANT %ld OF
// YOUR GOLD.", 1 "I WANT %ld GOLD AND %d PERCENT OF YOUR CARGO.", 2 both shares 100 and "I WANT ALL
// YOUR GOLD AND CARGO!", 3 with morale 20 or less as 2 (mode 3 kept), else 1, menu 7, "FOOL, DIE!",
// hostility plus a roll(10) (16-bit), tactic 0. Result 0: menu 1. Every mode store goes through
// parley_mode_set (AD-10). The formats reach at most 61 characters of g_sprintf_buf.
// Original: SF3 tribute_pay_haggle (OVL33:0569)
int16_t tribute_pay_haggle(GADGET *buttons, char *actions, PARLEY *state)
{
    SJ_TRACE_FN();
    SF3_GAME *g = &g_world.game;
    int32_t *gold = &g_party.crew[0].gold;
    int32_t *enemy_gold = &g_world.enemy_crew.enemy_gold;
    int16_t result = 0;
    if (state->choice < 0) {
        result = 1;
        parley_choices_show(TB_MENU_NONE, buttons, actions, state);
        parley_say((char *)str_tribute_thank_you);
        g->enemy_intent = 0;
        g->enemy_tactic = TB_TACTIC_LEAVE;
        int32_t share = tribute_share(*gold, state->gold_pct);
        *gold = tribute_s32((uint32_t)*gold - (uint32_t)share);
        *enemy_gold = tribute_s32((uint32_t)*enemy_gold + (uint32_t)share);
        uint8_t word[2] = {0, 0};
        FILEOBJ *f = file_open(str_tribute_op_crg, str_tribute_mode_r);
        if (f != NULL) {
            (void)file_read(f, word, sizeof word);
            file_close(f);
        }
        if ((word[0] | word[1]) == 0) {
            gui_message_box(str_enemy_has_no_cargo, TB_BOX_COLOR, 0, 0);
        } else {
            gui_message_box(str_cargo_transferred, TB_BOX_COLOR, 0, 0);
        }
        cargo_transfer(state->cargo_pct, (char *)str_tribute_op_crg,
                       (char *)str_tribute_default_crg);
        return result;
    }
    int16_t k =
        (int16_t)(tribute_s16((int32_t)TRIBUTE_ROLL(TB_D100) + state->choice) / TB_PAY_K_DIV);
    if (k == 0) {
        tribute_choice_down(state, TRIBUTE_ROLL(TB_NUDGE));
        tribute_pct_down(&state->gold_pct, TRIBUTE_ROLL(TB_NUDGE));
        tribute_pct_down(&state->cargo_pct, TRIBUTE_ROLL(TB_NUDGE));
    } else if (k == 1) {
        if (TRIBUTE_ROLL(TB_D100) < TB_PAY_UP) {
            tribute_pct_up(&state->gold_pct, TRIBUTE_ROLL(TB_NUDGE));
            tribute_pct_up(&state->cargo_pct, TRIBUTE_ROLL(TB_NUDGE));
        } else {
            tribute_pct_down(&state->gold_pct, TRIBUTE_ROLL(TB_NUDGE));
            tribute_pct_down(&state->cargo_pct, TRIBUTE_ROLL(TB_NUDGE));
        }
    } else if (k == 2) {
        tribute_choice_up(state, TRIBUTE_ROLL(TB_NUDGE), TB_PCT_MAX);
        tribute_pct_up(&state->gold_pct, TRIBUTE_ROLL(TB_NUDGE));
        tribute_pct_up(&state->cargo_pct, TRIBUTE_ROLL(TB_NUDGE));
    }
    int32_t share = tribute_share(*gold, state->gold_pct);
    int16_t sum = tribute_s16((int32_t)TRIBUTE_ROLL(TB_PAY_MODE_ROLL) + state->choice);
    parley_mode_set(state, (uint8_t)(sum / TB_PAY_MODE_DIV));
    if (state->mode > TB_MODE_THREAT) {
        parley_mode_set(state, TB_MODE_THREAT);
    }
    switch (state->mode) {
    case TB_MODE_GOLD:
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_demand_gold_fmt, (long)share);
        parley_say(g_sprintf_buf);
        break;
    case TB_MODE_GOLD_CARGO:
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_demand_gold_cargo_fmt, (long)share,
                 (int)state->cargo_pct);
        parley_say(g_sprintf_buf);
        break;
    default:
        if (state->mode == TB_MODE_THREAT && g->enemy_morale > TB_PAY_BOLD) {
            result = 1;
            parley_choices_show(TB_MENU_NONE, buttons, actions, state);
            parley_say((char *)str_demand_fool_die);
            g->hostility = tribute_s16((int32_t)g->hostility + TRIBUTE_ROLL(TB_HOSTILITY_ROLL));
            g->enemy_tactic = TB_TACTIC_ATTACK;
            break;
        }
        state->gold_pct = TB_PCT_MAX;
        state->cargo_pct = TB_PCT_MAX;
        parley_say((char *)str_demand_all);
        break;
    }
    if (result == 0) {
        parley_choices_show(TB_MENU_PAY, buttons, actions, state);
    }
    return result;
}

// [DR-1.0.1 #245] TA-1.0.1.8 §4.7, AD-10, AD-17 (CP_245 F-4-F-10; GD:RL-1, PD-36, §13): the enemy's
// offer after our SURRENDER NOW. AGREED (choice below 0): 1, menu 7, "BYE.", intent 0, tactic 4;
// g = gold_pct of enemy_gold, above 5000 (signed) and a d100 below 30 halved; the captain gains
// it, enemy_gold loses it; cargo_transfer(cargo_pct, default.crg, op.crg);
// encounter_award_captain 3 for hostility below 66, else 2; travel_song not 1: the music stopped
// and 1 stored. Haggling: roll(3) 0 choice plus a roll(20) (above 200: 200); 2 choice and both
// shares less a roll(20) each (below 0: 0); 1 nothing. The offer g = gold_pct of the captain's
// gold (GD:RL-1: our gold, kept), mode = (roll(75) + choice) / 50's low byte, above 3 made 3; mode
// 2 made 1 for morale above -10, else for a d100 below 15. 0 "I 'LL GIVE YOU %ld GOLD.", 1 "I 'LL
// GIVE YOU %ld GOLD AND %d PERCENT OF MY CARGO.", 2 both shares 100 and "I'LL GIVE YOU ALL MY GOLD
// AND CARGO!", 3 with morale 10 or less as 0 (mode 3 kept), else 1, menu 7, "GREEDY SWINE, DIE!",
// hostility plus a roll(10), tactic 0. Result 0: menu 2. Every mode store goes through
// parley_mode_set (AD-10).
// Original: SF3 tribute_take_haggle (OVL33:0B3F)
int16_t tribute_take_haggle(GADGET *buttons, char *actions, PARLEY *state)
{
    SJ_TRACE_FN();
    SF3_GAME *g = &g_world.game;
    int32_t *gold = &g_party.crew[0].gold;
    int32_t *enemy_gold = &g_world.enemy_crew.enemy_gold;
    int16_t result = 0;
    if (state->choice < 0) {
        result = 1;
        parley_choices_show(TB_MENU_NONE, buttons, actions, state);
        parley_say((char *)str_talk_goodbye + TB_BYE_AT);
        g->enemy_intent = 0;
        g->enemy_tactic = TB_TACTIC_LEAVE;
        int32_t share = tribute_share(*enemy_gold, state->gold_pct);
        if (share > TB_TAKE_HALVE_ABOVE && TRIBUTE_ROLL(TB_D100) < TB_TAKE_HALVE) {
            share /= 2;
        }
        *gold = tribute_s32((uint32_t)*gold + (uint32_t)share);
        *enemy_gold = tribute_s32((uint32_t)*enemy_gold - (uint32_t)share);
        cargo_transfer(state->cargo_pct, (char *)str_tribute_default_crg,
                       (char *)str_tribute_op_crg);
        encounter_award_captain(&g_world, &g_party,
                                g->hostility < TB_HOSTILE ? TB_AWARD_CALM : TB_AWARD_HOSTILE);
        if (g_world.dgroup.travel_song != TB_SONG_CALM) {
            mel_music_stop();
            g_world.dgroup.travel_song = TB_SONG_CALM;
        }
        return result;
    }
    int16_t kind = TRIBUTE_ROLL(TB_TAKE_KIND_ROLL);
    if (kind == 0) {
        tribute_choice_up(state, TRIBUTE_ROLL(TB_NUDGE), TB_TAKE_CHOICE_MAX);
    } else if (kind == 2) {
        tribute_choice_down(state, TRIBUTE_ROLL(TB_NUDGE));
        tribute_pct_down(&state->gold_pct, TRIBUTE_ROLL(TB_NUDGE));
        tribute_pct_down(&state->cargo_pct, TRIBUTE_ROLL(TB_NUDGE));
    }
    int32_t share = tribute_share(*gold, state->gold_pct);
    int16_t sum = tribute_s16((int32_t)TRIBUTE_ROLL(TB_TAKE_MODE_ROLL) + state->choice);
    parley_mode_set(state, (uint8_t)(sum / TB_TAKE_MODE_DIV));
    if (state->mode > TB_MODE_THREAT) {
        parley_mode_set(state, TB_MODE_THREAT);
    }
    if (state->mode == TB_MODE_ALL &&
        (g->enemy_morale > TB_TAKE_SCARED || TRIBUTE_ROLL(TB_D100) < TB_TAKE_ALL)) {
        parley_mode_set(state, TB_MODE_GOLD_CARGO);
    }
    switch (state->mode) {
    case TB_MODE_GOLD_CARGO:
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_offer_gold_cargo_fmt, (long)share,
                 (int)state->cargo_pct);
        parley_say(g_sprintf_buf);
        break;
    case TB_MODE_ALL:
        state->gold_pct = TB_PCT_MAX;
        state->cargo_pct = TB_PCT_MAX;
        parley_say((char *)str_offer_all);
        break;
    default:
        if (state->mode == TB_MODE_THREAT && g->enemy_morale > TB_TAKE_BOLD) {
            result = 1;
            parley_choices_show(TB_MENU_NONE, buttons, actions, state);
            parley_say((char *)str_offer_greedy_swine);
            g->hostility = tribute_s16((int32_t)g->hostility + TRIBUTE_ROLL(TB_HOSTILITY_ROLL));
            g->enemy_tactic = TB_TACTIC_ATTACK;
            break;
        }
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_offer_gold_fmt, (long)share);
        parley_say(g_sprintf_buf);
        break;
    }
    if (result == 0) {
        parley_choices_show(TB_MENU_TAKE, buttons, actions, state);
    }
    return result;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
