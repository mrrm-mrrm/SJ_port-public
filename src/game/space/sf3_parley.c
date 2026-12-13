// [DR-1.0.1 #243] [DR-1.0.1 #244] game/space: OVL24, HAIL and the opening of the parley
// (TA-1.0.1.8 §4.1, §4.2, §4.7, AD-1, AD-7, AD-10, AD-14, AD-17, AD-18; GD-1.0.1 RL-1, RL-4, RL-19,
// PD-13, PD-25, PD-36, PD-53, Q-15; IP-1.0.1.8 T-5.1; coding plan CP_243 D-1, D-2, D-8):
// parley_run, parley_say, parley_choices_show and parley_reply, and T-5.2's three, the talk's
// opening and the trade's offer and reply (IP-1.0.1.8 T-5.2; coding plan CP_244 D-1), with the
// strings only they read. SJ_decomp src/sf3/OVL24.c and SF3's disassembly (linear 67F50-698A6);
// docs/game/sf3-outcomes.md "The parley", "Quirks".
// [DR-1.0.1 #339] parley_mother_ship shared through space_internal.h (TA-1.0.1.11 §4.5; coding
// plan CP_339 D-3).
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL24's strings under their original names with their DGROUP offsets (SF3.bin; CP_243 F-9).
// [DR-1.0.1 #244] 324B-3298 are T-5.2's (CP_244 F-7); the finale's 33A5-33BE are sf3_combat.c's
// (CODE_04E5's same text).
SPACE_STRING(str_parley_more, 5, "MORE");                                             /* 30DC */
SPACE_STRING(str_parley_i_surrender, 13, "I SURRENDER.");                             /* 30E1 */
SPACE_STRING(str_parley_surrender_now, 15, "SURRENDER NOW.");                         /* 30EE */
SPACE_STRING(str_parley_withdraw, 20, "LETS BOTH WITHDRAW.");                         /* 30FD */
SPACE_STRING(str_parley_lets_talk, 11, "LETS TALK.");                                 /* 3111 */
SPACE_STRING(str_parley_go_away, 9, "GO AWAY.");                                      /* 311C */
SPACE_STRING(str_parley_lets_trade, 12, "LETS TRADE.");                               /* 3125 */
SPACE_STRING(str_parley_agreed, 8, "AGREED.");                                        /* 3131 */
SPACE_STRING(str_parley_give_less, 16, "I'LL GIVE LESS.");                            /* 3139 */
SPACE_STRING(str_parley_give_little, 18, "I'LL GIVE LITTLE.");                        /* 3149 */
SPACE_STRING(str_parley_give_nothing, 19, "I'LL GIVE NOTHING.");                      /* 315B */
SPACE_STRING(str_parley_want_more, 13, "I WANT MORE.");                               /* 316E */
SPACE_STRING(str_parley_want_alot_more, 18, "I WANT ALOT MORE.");                     /* 317B */
SPACE_STRING(str_parley_want_it_all, 15, "I WANT IT ALL!");                           /* 318D */
SPACE_STRING(str_parley_tell_me_more, 14, "TELL ME MORE.");                           /* 319C */
SPACE_STRING(str_parley_believe, 15, "I BELEIVE YOU.");                               /* 31AA */
SPACE_STRING(str_parley_dont_believe, 17, "I DON'T BELEIVE.");                        /* 31B9 */
SPACE_STRING(str_parley_thanks_goodbye, 17, "THANKS, GOODBYE.");                      /* 31CA */
SPACE_STRING(str_parley_hello, 7, "HELLO.");                                          /* 31DB */
SPACE_STRING(str_parley_nice_ship, 11, "NICE SHIP.");                                 /* 31E2 */
SPACE_STRING(str_parley_hows_the_kids, 16, "HOWS THE KIDS?.");                        /* 31ED */
SPACE_STRING(str_parley_ok_believe, 19, "OK, I BELEIVE YOU.");                        /* 31FD */
SPACE_STRING(str_parley_still_dont_believe, 23, "I STILL DON'T BELIEVE.");            /* 3210 */
SPACE_STRING(str_parley_yes_trade, 16, "YES, LETS TRADE");                            /* 3227 */
SPACE_STRING(str_parley_no_thanks, 20, "NO THANKS, GOODBYE.");                        /* 3237 */
SPACE_STRING(str_parley_ok_goodbye, 13, "OK, GOODBYE.");                              /* 324B */
SPACE_STRING(str_parley_like_to_trade, 25, "WOULD YOU LIKE TO TRADE?");               /* 3258 */
SPACE_STRING(str_parley_told_all, 39, "FARE WELL, I HAVE TOLD YOU ALL I KNOW.");      /* 3271 */
SPACE_STRING(str_parley_nothing_to_say, 34, "FARE WELL, I HAVE NOTHING TO SAY.");     /* 3298 */
SPACE_STRING(str_parley_opcrew_crw, 11, "opcrew.crw");                                /* 32BA */
SPACE_STRING(str_parley_mode_r, 2, "r");                                              /* 32C5 */
SPACE_STRING(str_parley_no_response, 13, "NO RESPONSE.");                             /* 32C7 */
SPACE_STRING(str_parley_prepare_to_die, 16, "PREPARE TO DIE!");                       /* 32D4 */
SPACE_STRING(str_parley_you_would_attack, 36, "YOU WOULD ATTACK? PREPARE TO FIGHT!"); /* 32E4 */
SPACE_STRING(str_parley_how_rude, 20, "HOW RUDE! GOOD-BYE!");                         /* 3308 */
SPACE_STRING(str_parley_you_will_lose, 27, "YOU WILL LOSE THIS BATTLE!");             /* 331C */
SPACE_STRING(str_parley_farewell_then, 15, "FAREWELL THEN!");                         /* 3337 */
SPACE_STRING(str_parley_die_coward, 16, "HA! DIE COWARD!");                           /* 3346 */
SPACE_STRING(str_parley_no_talk, 45, "I DO NOT WISH TO TALK WITH THE LIKES OF YOU."); /* 3356 */
SPACE_STRING(str_parley_too_far, 22, "TOO FAR AWAY TO HAIL.");                        /* 3383 */
SPACE_STRING(str_poi_mother_ship, 12, "MOTHER SHIP");                                 /* 3399 */
SPACE_STRING(str_sfneg, 6, "sfneg");                                                  /* 33C7 */
SPACE_STRING(str_negotiation, 12, "NEGOTIATION");                                     /* 33CD */
SPACE_STRING(str_parley_citadel, 8, "citadel");                                       /* 33D9 */
SPACE_STRING(str_parley_shp_msh_fmt, 9, "shp%ds%d");                                  /* 33E1 */

// "GOODBYE." is the THANKS string from its eighth byte (CP_243 F-2).
enum { PY_GOODBYE_AT = 8 };
_Static_assert(sizeof str_parley_thanks_goodbye > PY_GOODBYE_AT, "31CA + 8");

// CP_243 F-1-F-5 (D-1): the say box, its text and the MORE box; the choices' box, their column,
// rows and colour; the menus and the modes; the actions; the walks' bits; the file's record; the
// tactics, the songs and the comparisons of parley_reply; the range, the stages, the panel and its
// frames, the loop's keys and ids, the view and the op area, the save buffers, the images, the
// error codes and the POI.
enum {
    PY_FILL = 0x27,
    PY_SAY_X1 = 0xB9,
    PY_SAY_Y1 = 0x72,
    PY_SAY_X2 = 0x133,
    PY_SAY_Y2 = 0x86,
    PY_SAY_COLOR = 0x10,
    PY_SAY_ROW0 = 1,
    PY_SAY_ROW_STEP = 7,
    PY_SAY_LINES = 3,
    PY_LINE_BUF = 110,
    PY_LINE_WIDTH = 110,
    PY_MORE_COLOR = 0x20,
    PY_MORE_DX = 0x5A,
    PY_MORE_DY = -0x1E,
    PY_CHOICE_X1 = 0xB7,
    PY_CHOICE_Y1 = 0x29,
    PY_CHOICE_X2 = 0x137,
    PY_CHOICE_Y2 = 0x61,
    PY_CHOICE_X = 0xD3,
    PY_CHOICE_Y = 0x2F,
    PY_CHOICE_STEP = 0x0E,
    PY_CHOICE_COLOR = 0x20,
    PY_MENU_OPENING = 0,
    PY_MENU_PAY = 1,
    PY_MENU_TAKE = 2,
    PY_MENU_TALK = 4,
    PY_MENU_TRADE = 5,
    PY_MENU_NONE = 7,
    PY_MENUS = 8,
    PY_MODES = 6,
    PY_HOSTILE = 0x42,
    PY_TABLE_N_UNSET = -1,
    PY_STATE_ENABLED = 0x0001,
    PY_FLAG_DISABLED = 0x0080,
    PY_FLAG_DRAW = 0x0001,
    PY_REC_OFFSET = 2,
    PY_REC_SIZE = 0x20C,
    PY_REC_BITS = 4,
    PY_UNDEAD = 0x200,
    PY_TACTIC_ATTACK = 0,
    PY_TACTIC_CLOSE = 1,
    PY_TACTIC_TALK = 2,
    PY_TACTIC_TRADE = 3,
    PY_TACTIC_LEAVE = 4,
    PY_TACTIC_FLEE = 6,
    PY_FLAG_NO_ANSWER = 0x02,
    PY_FAR_FLEE = 400,
    PY_SONG_CALM = 1,
    PY_SONG_COMBAT = 2,
    PY_D100 = 100,
    PY_HOSTILITY_DIV = 5,
    PY_PCT_ROLL = 50,
    PY_PAY_GOLD_MIN = 10,
    PY_PCT_MIN = 1,
    PY_ALL = 100,
    PY_HAIL_RANGE = 2000,
    PY_FAR_COLOR = 7,
    PY_TYPE_BUTTON = 1,
    PY_STAGE_GOLD = 1,
    PY_STAGE_MOTHER = 6,
    PY_STAGE_FINALE = 9,
    PY_GOLD_GIFT = 1000,
    PY_ENEMY_SPEED = 5,
    PY_PANEL_X = 0xB5,
    PY_PANEL_Y = 0x20,
    PY_PANEL_W = 0x84,
    PY_PANEL_H = 0x6B,
    PY_FRAME_LIGHT = 0x3E,
    PY_FRAME_DARK = 0x24,
    PY_MARK_D = 2,
    PY_TITLE_W = 0x82,
    PY_TITLE_DX = -1,
    PY_TITLE_DY = 3,
    PY_BOX_DX = 4,
    PY_BOX_DY = 0x52,
    PY_BOX_W = 0x7C,
    PY_BOX_H = 0x16,
    PY_BUTTON_COLOR = 0x20,
    PY_ACTIONS = 30,
    PY_ID_FIRST = 0x14,
    PY_K_EXIT = 4,
    PY_KEY_ESC = 0x1B,
    PY_EV_RIGHT_RELEASE = 4,
    PY_VIEW_X1 = 8,
    PY_VIEW_Y1 = 7,
    PY_VIEW_X2 = 0xA7,
    PY_VIEW_Y2 = 0x8E,
    PY_OP_X1 = 0xAB,
    PY_OP_Y1 = 4,
    PY_OP_X2 = 0x13F,
    PY_OP_Y2 = 0x92,
    PY_SAVE_SF_BYTES = 24000,
    PY_SAVE_OP_BYTES = 22000,
    PY_IMAGES = 9,
    PY_IN_COMBAT = 1,
    PY_PICTURE_CITADEL = 'b',
    PY_ERR_OPCREW = 0x1C0,
    PY_ERR_NAM = 0x33F,
    PY_ERR_SFNEG = 0x354,
    PY_ERR_CITADEL = 0x403,
    PY_ERR_SHP = 0x40B,
    PY_POIS = 15,
    PY_POI_LAST = PY_POIS - 1,
    PY_MOTHER_SYS_X = -4834,
    PY_MOTHER_SYS_Y = -7925
};
_Static_assert(sizeof g_sf3.enemy_ship_images / sizeof g_sf3.enemy_ship_images[0] == PY_IMAGES,
               "6A8E");
_Static_assert(sizeof g_world.game.pois / sizeof g_world.game.pois[0] == PY_POIS, "pois");
_Static_assert(sizeof str_poi_mother_ship <= sizeof g_world.game.pois[0].name, "MOTHER SHIP");
_Static_assert((PY_VIEW_X2 - PY_VIEW_X1 + 1) * (PY_VIEW_Y2 - PY_VIEW_Y1 + 1) <= PY_SAVE_SF_BYTES,
               "view");
_Static_assert((PY_OP_X2 - PY_OP_X1 + 1) * (PY_OP_Y2 - PY_OP_Y1 + 1) <= PY_SAVE_OP_BYTES,
               "op area");

// A value's low 16 bits as the original's signed word (the hostility adds).
static int16_t parley_s16(int32_t v)
{
    uint16_t u = (uint16_t)(uint32_t)v;
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// A 32-bit word as the original's signed long, without an implementation-defined conversion.
static int32_t parley_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// A roll of 0 to k - 1 from a draw: r x k / 8000h, C's truncating division as LDIV@'s.
static int16_t parley_scale(int16_t r, int32_t k) { return (int16_t)((int32_t)r * k / 0x8000); }

// Every draw is written in its function's own body, so that a trace build's rand.tsv names it
// (TA-1.0.1.1 §4.6; as sf3_panels.c's PANEL_ROLL).
#define PARLEY_ROLL(k) parley_scale(brand_rand(&g_rand), (k))

// The song s (1 calm, 2 combat): when travel_song is another, the music stopped and s stored.
static void parley_song(uint8_t s)
{
    if (g_world.dgroup.travel_song != s) {
        mel_music_stop();
        g_world.dgroup.travel_song = s;
    }
}

// TA-1.0.1.8 AD-10 (CP_243 D-2): a store into PARLEY.mode, also kept as g_sf3.parley_mode.
// [DR-1.0.1 #244] Shared through space_internal.h with sf3_tribute.c (CP_244 D-3).
void parley_mode_set(PARLEY *state, uint8_t mode)
{
    state->mode = mode;
    g_sf3.parley_mode = (int16_t)mode;
}

// --------------------------------------------------------------------------------- parley_say

// The say box (B9h, 72h)-(133h, 86h) filled in 27h and marked, the colour 10h set for the text.
static void parley_say_clear(void)
{
    RECT r = {PY_SAY_X1, PY_SAY_Y1, PY_SAY_X2, PY_SAY_Y2};
    gfx_set_color(PY_FILL);
    gfx_fill_rect(&r);
    drawbuf_mark_dirty(&r);
    gfx_set_color(PY_SAY_COLOR);
}

// TA-1.0.1.8 §4.7 (CP_243 F-1; GD:RL-1): the other captain's words in the say box, in the current
// font and colour 10h at x BAh, rows 72h + 1 + 7k. A line: characters appended while the line,
// measured before each append, is narrower than 110 px; with text left, the line is cut back to its
// last space (kept at its end) and the text resumes after it, or, with no space, the line is its
// first character alone and the text resumes at the second (a word wider than a line prints a
// character a line until the rest fits). After the third line with text left: the cursor drawn,
// the screen presented, the box "MORE" in 20h at (5Ah, -1Eh), the dispatcher reset with
// parley_buttons, the cursor erased and the box cleared, the rows from the first. Every pass takes
// at least one character. AD-17 (c): a write at the line's index 110 or past (the three fonts'
// narrowest glyph is 2 px, so a line holds at most 55 characters) is FATAL_PORT "parley_say"
// before it.
// Original: SF3 parley_say (OVL24:0000)
void parley_say(char *text)
{
    SJ_TRACE_FN();
    parley_say_clear();
    int16_t row = PY_SAY_ROW0;
    int16_t lines = 0;
    char line[PY_LINE_BUF];
    while (*text != '\0') {
        int16_t j = 0;
        line[0] = '\0';
        while (text_width(line) < PY_LINE_WIDTH && *text != '\0') {
            if (j + 1 >= PY_LINE_BUF) {
                proc_fatal(FATAL_PORT, 0, "parley_say");
            }
            line[j] = *text;
            line[j + 1] = '\0';
            j++;
            text++;
        }
        if (*text != '\0') {
            while (line[j] != ' ' && j != 0) {
                j--;
                text--;
            }
            text++;
            line[j + 1] = '\0';
        }
        text_move_to(PY_SAY_X1 + 1, (int16_t)(PY_SAY_Y1 + row));
        text_draw(line);
        row = (int16_t)(row + PY_SAY_ROW_STEP);
        lines++;
        if (lines == PY_SAY_LINES && *text != '\0') {
            mouse_cursor_draw();
            drawbuf_present();
            gui_message_box(str_parley_more, PY_MORE_COLOR, PY_MORE_DX, PY_MORE_DY);
            (void)gui_dispatch(g_sf3.parley_buttons, NULL, NULL, -1);
            mouse_cursor_erase();
            parley_say_clear();
            row = PY_SAY_ROW0;
            lines = 0;
        }
    }
}

// ------------------------------------------------------------------------ parley_choices_show

// Up to four choices at (D3h, 2Fh + 0Eh i) in 20h, shadowed.
static void parley_choices_draw(const char *const *texts, int n)
{
    for (int i = 0; i < n; i++) {
        text_draw_shadowed(PY_CHOICE_X, (int16_t)(PY_CHOICE_Y + PY_CHOICE_STEP * i),
                           PY_CHOICE_COLOR, texts[i]);
    }
}

// The actions' first n bytes.
static void parley_actions_set(char *actions, const int8_t *values, int n)
{
    for (int i = 0; i < n; i++) {
        actions[i] = (char)values[i];
    }
}

// CP_243 F-2: menu 4's choices by state->mode 0-5 (table 06C4): 0 and 1 the first set, 2 the
// greetings, 3 the second disbelief, 4 TELL ME MORE. and GOODBYE., 5 none (modes 3-5 kept though
// never stored: GD:RL-1). Returns the number shown; a mode above 5 PY_TABLE_N_UNSET.
static int parley_talk_choices(char *actions, uint8_t mode)
{
    static const char *const set_first[4] = {str_parley_tell_me_more, str_parley_believe,
                                             str_parley_dont_believe, str_parley_thanks_goodbye};
    static const char *const set_hello[4] = {str_parley_hello, str_parley_nice_ship,
                                             str_parley_hows_the_kids, str_parley_thanks_goodbye};
    static const char *const set_still[4] = {str_parley_tell_me_more, str_parley_ok_believe,
                                             str_parley_still_dont_believe,
                                             str_parley_thanks_goodbye};
    static const char *const set_last[2] = {str_parley_tell_me_more,
                                            str_parley_thanks_goodbye + PY_GOODBYE_AT};
    static const int8_t act_doubt[4] = {1, 1, 2, 3};
    static const int8_t act_hello[4] = {1, 1, 1, 3};
    static const int8_t act_last[2] = {1, 3};
    switch (mode) {
    case 0:
    case 1:
        parley_choices_draw(set_first, 4);
        parley_actions_set(actions, act_doubt, 4);
        return 4;
    case 2:
        parley_choices_draw(set_hello, 4);
        parley_actions_set(actions, act_hello, 4);
        return 4;
    case 3:
        parley_choices_draw(set_still, 4);
        parley_actions_set(actions, act_doubt, 4);
        return 4;
    case 4:
        parley_choices_draw(set_last, 2);
        parley_actions_set(actions, act_last, 2);
        return 2;
    case 5:
        return 0;
    default:
        return PY_TABLE_N_UNSET;
    }
}

// CP_243 F-2: the choices of menu (table 06D0, unsigned 0-7) drawn and their actions stored.
// Returns the number shown; menus 3, 6, above 7 and menu 4 with a mode above 5 PY_TABLE_N_UNSET.
static int parley_menu_choices(int16_t menu, char *actions, const PARLEY *state)
{
    static const char *const opening[4] = {str_parley_lets_talk, str_parley_go_away,
                                           str_parley_surrender_now, str_parley_lets_trade};
    static const char *const fired[3] = {str_parley_i_surrender, str_parley_surrender_now,
                                         str_parley_withdraw};
    static const char *const pay[4] = {str_parley_agreed, str_parley_give_less,
                                       str_parley_give_little, str_parley_give_nothing};
    static const char *const take[4] = {str_parley_agreed, str_parley_want_more,
                                        str_parley_want_alot_more, str_parley_want_it_all};
    static const char *const trade[2] = {str_parley_yes_trade, str_parley_no_thanks};
    static const int8_t act_opening[4] = {4, 6, 2, 5};
    static const int8_t act_fired[3] = {1, 2, 3};
    static const int8_t act_haggle[4] = {-100, 10, 25, 50};
    static const int8_t act_trade[2] = {0, 1};
    if ((uint16_t)menu >= PY_MENUS) {
        return PY_TABLE_N_UNSET;
    }
    switch (menu) {
    case PY_MENU_OPENING:
        if (g_world.game.enemy_fired == 0) {
            int n = g_world.game.hostility < PY_HOSTILE ? 4 : 3;
            parley_choices_draw(opening, n);
            parley_actions_set(actions, act_opening, 4);
            return n;
        }
        parley_choices_draw(fired, 3);
        parley_actions_set(actions, act_fired, 3);
        return 3;
    case PY_MENU_PAY:
        parley_choices_draw(pay, 4);
        parley_actions_set(actions, act_haggle, 4);
        return 4;
    case PY_MENU_TAKE:
        parley_choices_draw(take, 4);
        parley_actions_set(actions, act_haggle, 4);
        return 4;
    case PY_MENU_TALK:
        return parley_talk_choices(actions, state->mode);
    case PY_MENU_TRADE:
        parley_choices_draw(trade, 2);
        parley_actions_set(actions, act_trade, 2);
        return 2;
    case PY_MENU_NONE:
        return 0;
    default:
        return PY_TABLE_N_UNSET;
    }
}

// TA-1.0.1.8 §4.7 (CP_243 F-2; GD:RL-1, RL-4): our replies. The cursor erased; (B7h, 29h)-(137h,
// 61h) filled in 27h and marked. Menu 0: not fired LETS TALK., GO AWAY., SURRENDER NOW. and, while
// hostility < 66 (signed), LETS TRADE., the actions 4, 6, 2, 5 always all four; fired I
// SURRENDER., SURRENDER NOW., LETS BOTH WITHDRAW., actions 1, 2, 3 (the fourth byte untouched).
// Menus 1 and 2: AGREED. and the three haggles, actions -100, 10, 25, 50. Menu 4: by state->mode
// (parley_talk_choices). Menu 5: YES, LETS TRADE / NO THANKS, GOODBYE., actions 0, 1. Menu 7:
// none. Texts in 20h at (D3h, 2Fh + 0Eh i). Then the first n buttons enabled (state | 1, flags &
// ~80h | 1) and drawn; each following button that has a next disabled (state & ~1, flags | 80h),
// not drawn; the last (EXIT) untouched. GD:RL-4 (AD-17): menus 3, 6 and above 7, and menu 4 with
// a mode above 5, where the original enabled an unset number of buttons, are FATAL_PORT
// "parley_choices_show" after the clear; either walk reaching a NULL button (a chain of n buttons
// or fewer; SFNEG.BTN has 5 and n is at most 4) is FATAL_PORT "parley_choices_show" before it.
// Original: SF3 parley_choices_show (OVL24:016E)
void parley_choices_show(int16_t menu, GADGET *buttons, char *actions, PARLEY *state)
{
    SJ_TRACE_FN();
    mouse_cursor_erase();
    RECT r = {PY_CHOICE_X1, PY_CHOICE_Y1, PY_CHOICE_X2, PY_CHOICE_Y2};
    gfx_set_color(PY_FILL);
    gfx_fill_rect(&r);
    drawbuf_mark_dirty(&r);
    int n = parley_menu_choices(menu, actions, state);
    if (n == PY_TABLE_N_UNSET) {
        proc_fatal(FATAL_PORT, 0, "parley_choices_show");
    }
    GADGET *g = buttons;
    for (int i = 0; i < n; i++) {
        if (g == NULL) {
            proc_fatal(FATAL_PORT, 0, "parley_choices_show");
        }
        g->state |= PY_STATE_ENABLED;
        g->flags &= (uint16_t)~PY_FLAG_DISABLED;
        g->flags |= PY_FLAG_DRAW;
        gui_button_draw(g);
        g = g->next;
    }
    if (g == NULL) {
        proc_fatal(FATAL_PORT, 0, "parley_choices_show");
    }
    while (g->next != NULL) {
        g->state &= (uint16_t)~PY_STATE_ENABLED;
        g->flags |= PY_FLAG_DISABLED;
        g = g->next;
    }
}

// ------------------------------------------------------------------------------- parley_reply

// CP_243 F-3: the enemy's crew record 0 from OPCREW.CRW (opened "r", NULL: error_exit(1C0h)) at
// byte 2, 20Ch bytes into a zeroed record (a short file reads zeros past its end: AD-17 (d));
// returns its creature_bits (+4, a little-endian word) & 200h, the undead bit.
static uint16_t parley_undead(void)
{
    uint8_t rec[PY_REC_SIZE];
    memset(rec, 0, sizeof rec);
    FILEOBJ *f = file_open(str_parley_opcrew_crw, str_parley_mode_r);
    if (f == NULL) {
        error_exit(PY_ERR_OPCREW);
    }
    (void)file_seek(f, PY_REC_OFFSET, 0);
    (void)file_read(f, rec, PY_REC_SIZE);
    file_close(f);
    uint16_t bits = (uint16_t)(rec[PY_REC_BITS] | (uint16_t)(rec[PY_REC_BITS + 1] << 8));
    return (uint16_t)(bits & PY_UNDEAD);
}

// A refusal or a threat that ends the parley: the words, menu 7.
static void parley_end_say(const char *text, GADGET *buttons, char *actions, PARLEY *state)
{
    parley_say((char *)text);
    parley_choices_show(PY_MENU_NONE, buttons, actions, state);
}

// FAREWELL THEN! (actions 3 and 6): song 1, the words, tactic 4, menu 7, intent 0.
static void parley_farewell(GADGET *buttons, char *actions, PARLEY *state)
{
    parley_song(PY_SONG_CALM);
    parley_say((char *)str_parley_farewell_then);
    g_world.game.enemy_tactic = PY_TACTIC_LEAVE;
    parley_choices_show(PY_MENU_NONE, buttons, actions, state);
    g_world.game.enemy_intent = 0;
}

// TA-1.0.1.8 §4.7, AD-10 (CP_243 D-2; GD:PD-36): the second chance of LETS TALK (hostile, r <= 50,
// hostility <= 90, d100 >= 10). Song 1. No mode stored yet (parley_mode -1): tactic 2, the talk,
// then menu 4 for a result of 0. Else the original's order: menu 4 from the stored mode, tactic 2,
// the talk, a result of 0 leaving that menu. Either way a result of 1 (the talk's farewells) is
// menu 7 and 1, where the original dropped it.
static int16_t parley_talk_again(GADGET *buttons, char *actions, PARLEY *state)
{
    parley_song(PY_SONG_CALM);
    int16_t r;
    if (g_sf3.parley_mode == -1) {
        g_world.game.enemy_tactic = PY_TACTIC_TALK;
        r = parley_talk_open(state);
        if (r == 0) {
            parley_choices_show(PY_MENU_TALK, buttons, actions, state);
            return 0;
        }
    } else {
        parley_choices_show(PY_MENU_TALK, buttons, actions, state);
        g_world.game.enemy_tactic = PY_TACTIC_TALK;
        r = parley_talk_open(state);
        if (r == 0) {
            return 0;
        }
    }
    parley_choices_show(PY_MENU_NONE, buttons, actions, state);
    return 1;
}

// TA-1.0.1.8 §4.7, AD-10 (CP_243 F-3, D-2; GD:RL-1, PD-36): our reply action from the opening
// (menu 0's actions 1-6). First, for every action, OPCREW.CRW's undead bit (parley_undead). NO
// RESPONSE. and menu 7, returning 1, with nothing else: tactic 6 (fleeing), or 1 beyond 400
// (signed 32-bit), or flags bit 1. Else r = d100 + hostility / 5 (truncating); action - 1 above 5
// (unsigned) returns 0. The song s goes through parley_song. Every mode store goes through
// parley_mode_set (AD-10).
// - 1 (I SURRENDER): r <= 95 and (r <= 85 or morale <= 45): song 1, mode 0, choice 0, gold_pct
//   roll(50) + 10, cargo_pct roll(50) + 1, then morale > 40: choice 100 and both 100; the pay
//   haggle, its result dropped, 0. Else song 2, "PREPARE TO DIE!", menu 7, tactic 0, 1.
// - 2 (SURRENDER NOW), hostility < 66 and tactic not 0 or 1: morale <= 25, d100 >= 10 and not
//   undead: morale <= -5 and r >= 40 surrender (song 1, both pcts roll(50) + 1, choice 0, mode 0,
//   the take haggle dropped, 0), else "HOW RUDE! GOOD-BYE!" (no song), menu 7, tactic 4, hostility
//   + roll(33), intent 0, 1. Otherwise song 2, "YOU WOULD ATTACK? PREPARE TO FIGHT!", menu 7,
//   tactic 0, hostility + roll(66), 1.
// - 2, otherwise: morale <= 20 and (morale <= -10 or r <= 50), d100 >= 10 and not undead: song 1,
//   both pcts, choice 0, mode roll(2), the take haggle dropped, 0. Else song 2, "YOU WILL LOSE THIS
//   BATTLE!", menu 7, tactic 0, hostility + roll(20), 1.
// - 3 and 6 (WITHDRAW, GO AWAY): hostility < 66, r < 66 or morale < -10: FAREWELL THEN!
//   (parley_farewell), 1; else song 2, "HA! DIE COWARD!", menu 7, tactic 0, 1. The original's
//   second farewell (r <= 50 with its d100) and its hostility + roll(66) "while below 66" there
//   cannot run: that path has r >= 66 and hostility >= 66, so neither draws (GD:RL-1).
// - 4 and 5 (TALK, TRADE), hostility < 66: song 1, tactic 2 / 3, parley_talk_open /
//   parley_trade_offer, its result 0 menu 4 / 5, else menu 7; the result returned. Hostile: r <=
//   50, hostility <= 90 and d100 >= 10 the second chance (4: parley_talk_again; 5: song 1, menu 5,
//   tactic 3, the offer, its result dropped, 0); else "I DO NOT WISH TO TALK WITH THE LIKES OF
//   YOU." (no song), tactic 4, menu 7, intent 0, 1.
// Draws: r, then the path's (the d100s, the pcts, the mode, the hostility roll). The hostility
// adds wrap at 16 bits. error_exit(1C0h) without OPCREW.CRW.
// Original: SF3 parley_reply (OVL24:08F0)
int16_t parley_reply(int16_t action, GADGET *buttons, char *actions, PARLEY *state)
{
    SJ_TRACE_FN();
    SF3_GAME *g = &g_world.game;
    uint16_t undead = parley_undead();
    if (g->enemy_tactic == PY_TACTIC_FLEE ||
        (g->enemy_tactic == PY_TACTIC_CLOSE && g_world.dgroup.enemy_dist > PY_FAR_FLEE) ||
        (g->flags & PY_FLAG_NO_ANSWER) != 0) {
        parley_end_say(str_parley_no_response, buttons, actions, state);
        return 1;
    }
    int16_t r = (int16_t)(PARLEY_ROLL(PY_D100) + g->hostility / PY_HOSTILITY_DIV);
    switch (action) {
    case 1:
        if (r < 96 && (r < 86 || g->enemy_morale < 46)) {
            parley_song(PY_SONG_CALM);
            parley_mode_set(state, 0);
            state->choice = 0;
            state->gold_pct = (int8_t)(PARLEY_ROLL(PY_PCT_ROLL) + PY_PAY_GOLD_MIN);
            state->cargo_pct = (int8_t)(PARLEY_ROLL(PY_PCT_ROLL) + PY_PCT_MIN);
            if (g->enemy_morale > 40) {
                parley_mode_set(state, 0);
                state->choice = PY_ALL;
                state->gold_pct = PY_ALL;
                state->cargo_pct = PY_ALL;
            }
            (void)tribute_pay_haggle(buttons, actions, state);
            return 0;
        }
        parley_song(PY_SONG_COMBAT);
        parley_end_say(str_parley_prepare_to_die, buttons, actions, state);
        g->enemy_tactic = PY_TACTIC_ATTACK;
        return 1;
    case 2:
        if (g->hostility < PY_HOSTILE && g->enemy_tactic != PY_TACTIC_ATTACK &&
            g->enemy_tactic != PY_TACTIC_CLOSE) {
            if (g->enemy_morale < 26 && PARLEY_ROLL(PY_D100) > 9 && undead == 0) {
                if (g->enemy_morale < -4 && r > 39) {
                    parley_song(PY_SONG_CALM);
                    state->gold_pct = (int8_t)(PARLEY_ROLL(PY_PCT_ROLL) + PY_PCT_MIN);
                    state->cargo_pct = (int8_t)(PARLEY_ROLL(PY_PCT_ROLL) + PY_PCT_MIN);
                    state->choice = 0;
                    parley_mode_set(state, 0);
                    (void)tribute_take_haggle(buttons, actions, state);
                    return 0;
                }
                parley_end_say(str_parley_how_rude, buttons, actions, state);
                g->enemy_tactic = PY_TACTIC_LEAVE;
                g->hostility = parley_s16((int32_t)g->hostility + PARLEY_ROLL(33));
                g->enemy_intent = 0;
                return 1;
            }
            parley_song(PY_SONG_COMBAT);
            parley_end_say(str_parley_you_would_attack, buttons, actions, state);
            g->enemy_tactic = PY_TACTIC_ATTACK;
            g->hostility = parley_s16((int32_t)g->hostility + PARLEY_ROLL(66));
            return 1;
        }
        if (g->enemy_morale < 21 && (g->enemy_morale < -9 || r < 51) && PARLEY_ROLL(PY_D100) > 9 &&
            undead == 0) {
            parley_song(PY_SONG_CALM);
            state->gold_pct = (int8_t)(PARLEY_ROLL(PY_PCT_ROLL) + PY_PCT_MIN);
            state->cargo_pct = (int8_t)(PARLEY_ROLL(PY_PCT_ROLL) + PY_PCT_MIN);
            state->choice = 0;
            parley_mode_set(state, (uint8_t)PARLEY_ROLL(2));
            (void)tribute_take_haggle(buttons, actions, state);
            return 0;
        }
        parley_song(PY_SONG_COMBAT);
        parley_end_say(str_parley_you_will_lose, buttons, actions, state);
        g->enemy_tactic = PY_TACTIC_ATTACK;
        g->hostility = parley_s16((int32_t)g->hostility + PARLEY_ROLL(20));
        return 1;
    case 3:
    case 6:
        if (g->hostility < PY_HOSTILE || r < 66 || g->enemy_morale < -10) {
            parley_farewell(buttons, actions, state);
            return 1;
        }
        // Here r >= 66 and hostility >= 66: the original's second farewell (morale <= 35, r <= 90,
        // r <= 50 and a d100 >= 15) and its hostility add (hostility < 66) cannot run, nor draw.
        parley_song(PY_SONG_COMBAT);
        parley_end_say(str_parley_die_coward, buttons, actions, state);
        g->enemy_tactic = PY_TACTIC_ATTACK;
        return 1;
    case 4:
    case 5:
        if (g->hostility < PY_HOSTILE) {
            parley_song(PY_SONG_CALM);
            g->enemy_tactic = (uint8_t)(action == 4 ? PY_TACTIC_TALK : PY_TACTIC_TRADE);
            int16_t res = action == 4 ? parley_talk_open(state) : parley_trade_offer();
            parley_choices_show(res == 0 ? action : PY_MENU_NONE, buttons, actions, state);
            return res;
        }
        if (r < 51 && g->hostility < 91 && PARLEY_ROLL(PY_D100) > 9) {
            if (action == 4) {
                return parley_talk_again(buttons, actions, state);
            }
            parley_song(PY_SONG_CALM);
            parley_choices_show(PY_MENU_TRADE, buttons, actions, state);
            g->enemy_tactic = PY_TACTIC_TRADE;
            (void)parley_trade_offer();
            return 0;
        }
        parley_say((char *)str_parley_no_talk);
        g->enemy_tactic = PY_TACTIC_LEAVE;
        parley_choices_show(PY_MENU_NONE, buttons, actions, state);
        g->enemy_intent = 0;
        return 1;
    default:
        return 0;
    }
}

// ------------------------------------------------------------------ [DR-1.0.1 #244] the talk

// [DR-1.0.1 #244] CP_244 F-3: the talk's d100 thresholds, its modes and the rumour's buffer (the
// original's 258-byte local).
enum {
    PY_TALK_AGAIN = 10,
    PY_TALK_NOTHING = 25,
    PY_TALK_RUMOUR = 75,
    PY_TALK_TRUE = 50,
    PY_MODE_FALSE = 0,
    PY_MODE_TRUE = 1,
    PY_MODE_HELLO = 2,
    PY_RUMOUR_BUF = 0x102
};

// [DR-1.0.1 #244] CP_244 F-3, F-5 (d), F-6: a rumour said, true (TEXT1.RUM, mode 1) or false
// (TEXT2.RUM, mode 0): the mode stored (parley_mode_set), the record picked (rumor_pick_index: 1
// or 2 draws), read into a buffer zeroed per call (the original's was not; every shipped record is
// read whole, so nothing reads the zeros) and said.
static void parley_rumour_say(PARLEY *state, uint8_t is_true)
{
    char rumour[PY_RUMOUR_BUF];
    memset(rumour, 0, sizeof rumour);
    parley_mode_set(state, is_true);
    int16_t index = rumor_pick_index(&g_world, &g_rand);
    (void)rumor_read(is_true, index, rumour);
    parley_say(rumour);
}

// [DR-1.0.1 #244] TA-1.0.1.8 §4.7, AD-10 (CP_244 F-3, F-6; GD:RL-1, PD-36): the talk's opening.
// talked_out set: a d100 below 10 is mode 2 and "HELLO.", 0; else "FARE WELL, I HAVE TOLD YOU ALL
// I KNOW.", tactic 4, 1 (talked_out as it was). Else a d100 below 25: "FARE WELL, I HAVE NOTHING
// TO SAY.", tactic 4, talked_out 1, 1; else a d100 below 75 a rumour (a d100 below 50 a true one,
// mode 1, else a false one, mode 0: parley_rumour_say), 0; else mode 2 and "HELLO.", 0. Every mode
// store goes through parley_mode_set; the farewells store none. No menu; enemy_intent untouched.
// Draws: 1 (talked out, or nothing to say), 2 (HELLO.), 3 and the pick's 1 or 2 (a rumour).
// Original: SF3 parley_talk_open (OVL24:0778)
int16_t parley_talk_open(PARLEY *state)
{
    SJ_TRACE_FN();
    SF3_GAME *g = &g_world.game;
    if (g->talked_out != 0) {
        if (PARLEY_ROLL(PY_D100) < PY_TALK_AGAIN) {
            parley_mode_set(state, PY_MODE_HELLO);
            parley_say((char *)str_parley_hello);
            return 0;
        }
        parley_say((char *)str_parley_told_all);
        g->enemy_tactic = PY_TACTIC_LEAVE;
        return 1;
    }
    if (PARLEY_ROLL(PY_D100) < PY_TALK_NOTHING) {
        parley_say((char *)str_parley_nothing_to_say);
        g->enemy_tactic = PY_TACTIC_LEAVE;
        g->talked_out = 1;
        return 1;
    }
    if (PARLEY_ROLL(PY_D100) < PY_TALK_RUMOUR) {
        if (PARLEY_ROLL(PY_D100) < PY_TALK_TRUE) {
            parley_rumour_say(state, PY_MODE_TRUE);
        } else {
            parley_rumour_say(state, PY_MODE_FALSE);
        }
        return 0;
    }
    parley_mode_set(state, PY_MODE_HELLO);
    parley_say((char *)str_parley_hello);
    return 0;
}

// ----------------------------------------------------------------- [DR-1.0.1 #244] the trade

// [DR-1.0.1 #244] TA-1.0.1.8 §4.7 (CP_244 F-2): "WOULD YOU LIKE TO TRADE?", 0; no draw, no menu.
// Original: SF3 parley_trade_offer (OVL24:0766)
int16_t parley_trade_offer(void)
{
    SJ_TRACE_FN();
    parley_say((char *)str_parley_like_to_trade);
    return 0;
}

// [DR-1.0.1 #244] TA-1.0.1.8 §4.7, §4.9 (CP_244 F-1; GD:RL-1): the trade's reply by
// state->choice: 0 (YES) trade_screen(buttons) (C9's), then "OK, GOODBYE.", menu 7 and tactic 4;
// any other (NO) tactic 4 first, then the words and menu 7. Returns 1 either way; no draw.
// Original: SF3 parley_trade_reply (OVL24:06E0)
int16_t parley_trade_reply(GADGET *buttons, char *actions, PARLEY *state)
{
    SJ_TRACE_FN();
    if (state->choice == 0) {
        trade_screen(buttons);
        parley_say((char *)str_parley_ok_goodbye);
        parley_choices_show(PY_MENU_NONE, buttons, actions, state);
        g_world.game.enemy_tactic = PY_TACTIC_LEAVE;
        return 1;
    }
    g_world.game.enemy_tactic = PY_TACTIC_LEAVE;
    parley_say((char *)str_parley_ok_goodbye);
    parley_choices_show(PY_MENU_NONE, buttons, actions, state);
    return 1;
}

// --------------------------------------------------------------------------------- parley_run

// CP_243 F-4: the enemy's nine images, each loaded one freed and cleared.
static void parley_images_free(void)
{
    for (int i = 0; i < PY_IMAGES; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
            g_sf3.enemy_ship_images[i] = NULL;
        }
    }
}

// CP_243 F-4: in combat at the close, the citadel's picture 'b' loads CITADEL into [0]
// (error_exit 403h), any other shp<picture>s<0-8> into [0]-[8] (the picture an unsigned byte;
// error_exit 40Bh), through g_sprintf_buf.
static void parley_images_reload(void)
{
    uint8_t picture = g_world.game.enemy.picture;
    if (picture == PY_PICTURE_CITADEL) {
        g_sf3.enemy_ship_images[0] = msh_load(str_parley_citadel);
        if (g_sf3.enemy_ship_images[0] == NULL) {
            error_exit(PY_ERR_CITADEL);
        }
        return;
    }
    for (int i = 0; i < PY_IMAGES; i++) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_parley_shp_msh_fmt, (int)picture, i);
        g_sf3.enemy_ship_images[i] = msh_load(g_sprintf_buf);
        if (g_sf3.enemy_ship_images[i] == NULL) {
            error_exit(PY_ERR_SHP);
        }
    }
}

// TA-1.0.1.8 §4.1 Layers (CP_243 F-4, F-7 (a)): a layer over the caller's buffer of bytes,
// saved from the rectangle; a NULL buffer, which the original wrote through at 0000:0000, is
// FATAL_PORT "parley_run" before the save.
static void parley_layer_save(GFX_LAYER *layer, uint8_t *pixels, uint32_t bytes, int16_t x1,
                              int16_t y1, int16_t x2, int16_t y2)
{
    if (pixels == NULL) {
        proc_fatal(FATAL_PORT, 0, "parley_run");
    }
    memset(layer, 0, sizeof *layer);
    layer->pixels = pixels;
    layer->size = bytes;
    gfx_layer_save(x1, y1, x2, y2, layer);
}

// CP_243 F-5 (GD §13): the MOTHER SHIP in the first of the 15 POI slots whose sys_x or sys_y is 0,
// else slot 14 (the index tested first, where the original read a 16th record's words first,
// which change nothing); sys -4834, -7925, cells and x, y 0, the name's first 12 bytes.
// [DR-1.0.1 #339] Shared through space_internal.h with the loot (TA-1.0.1.11 §4.5; CP_339 D-3).
void parley_mother_ship(void)
{
    int i = 0;
    while (i < PY_POIS && g_world.game.pois[i].pos.sys_x != 0 &&
           g_world.game.pois[i].pos.sys_y != 0) {
        i++;
    }
    if (i == PY_POIS) {
        i = PY_POI_LAST;
    }
    MAP_POI *p = &g_world.game.pois[i];
    p->pos.sys_x = PY_MOTHER_SYS_X;
    p->pos.sys_y = PY_MOTHER_SYS_Y;
    p->pos.cell_x = 0;
    p->pos.cell_y = 0;
    p->pos.x = 0;
    p->pos.y = 0;
    memcpy(p->name, str_poi_mother_ship, sizeof str_poi_mother_ship);
}

// CP_243 F-4: SFNEG.BTN (NULL: error_exit(354h), which C2's FATAL_FILE comes before) as
// parley_buttons, each button's colour 20h (word +10h), placed by (B5h, 20h). A control that is no
// button or has no record, through which the original wrote, is FATAL_PORT "parley_run" first
// (SFNEG's five are text buttons; sf3_log.c's guard).
static GADGET *parley_buttons_load(void)
{
    GADGET *chain = btn_load(str_sfneg);
    if (chain == NULL) {
        error_exit(PY_ERR_SFNEG);
    }
    g_sf3.parley_buttons = chain;
    for (GADGET *g = chain; g != NULL; g = g->next) {
        if (g->type != PY_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "parley_run");
        }
        GUI_BUTTON *rec = g->data;
        // [DR-1.0.1 #290] The original's 0 goes to the record's unused word +12h, not to the hot
        // colour +14h, which keeps SFNEG.BTN's 10h (OVL24.c parley_run; SJ:platform/gui.md). The
        // port's GUI_BUTTON keeps no field for that word (gui_read_button), so the store has no
        // counterpart and PY_BUTTON_HOT is gone.
        rec->color = PY_BUTTON_COLOR;
        g->x = parley_s16((int32_t)g->x + PY_PANEL_X);
        g->y = parley_s16((int32_t)g->y + PY_PANEL_Y);
    }
    return chain;
}

// CP_243 F-4: the panel (B5h, 20h)-(138h, 8Ah) filled in 27h and framed (3Eh, 24h, 1), (B3h,
// 1Eh)-(13Ah, 8Ch) marked, the title "NEGOTIATION" 82h wide at (B4h, 23h), the buttons; the say
// box (B9h, 72h)-(134h, 87h) filled and framed.
static void parley_panel_draw(GADGET *chain)
{
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = PY_PANEL_X;
    frame.y = PY_PANEL_Y;
    frame.w = PY_PANEL_W;
    frame.h = PY_PANEL_H;
    RECT r = {PY_PANEL_X, PY_PANEL_Y, PY_PANEL_X + PY_PANEL_W - 1, PY_PANEL_Y + PY_PANEL_H - 1};
    gfx_set_color(PY_FILL);
    gfx_fill_rect(&r);
    gui_draw_frame(&frame, PY_FRAME_LIGHT, PY_FRAME_DARK, 1);
    r.x1 = (int16_t)(r.x1 - PY_MARK_D);
    r.y1 = (int16_t)(r.y1 - PY_MARK_D);
    r.x2 = (int16_t)(r.x2 + PY_MARK_D);
    r.y2 = (int16_t)(r.y2 + PY_MARK_D);
    drawbuf_mark_dirty(&r);
    gui_draw_title(PY_TITLE_W, PY_PANEL_X + PY_TITLE_DX, PY_PANEL_Y + PY_TITLE_DY, str_negotiation);
    gui_draw_controls(chain);
    frame.x = PY_PANEL_X + PY_BOX_DX;
    frame.y = PY_PANEL_Y + PY_BOX_DY;
    frame.w = PY_BOX_W;
    frame.h = PY_BOX_H;
    RECT b = {frame.x, frame.y, PY_PANEL_X + PY_BOX_DX + PY_BOX_W - 1,
              PY_PANEL_Y + PY_BOX_DY + PY_BOX_H - 1};
    gfx_set_color(PY_FILL);
    gfx_fill_rect(&b);
    gui_draw_frame(&frame, PY_FRAME_LIGHT, PY_FRAME_DARK, 1);
}

// The negotiation on parley_run's stack (CP_243 F-4, F-7 (d)): the actions, the state, one event
// and one result kept across the passes, zeroed once (each is written before it is read).
typedef struct Negotiation {
    char actions[PY_ACTIONS];
    PARLEY state;
    INPUT_EVENT ev;
    GUI_RESULT res;
} Negotiation;

// CP_243 F-4: one press's handler: k = id - 14h (unsigned): 0-3 the choice (actions[k] as a
// signed byte) and the menu's handler (table 1957, the menu unsigned): 0 the menu becomes the
// action and parley_reply runs; 1 the pay haggle; 2 the take haggle; 4 the talk's reply; 5 the
// trade's reply; 3 and above 5 nothing. k 4 (EXIT) sets *done. Returns the handler's result, else
// ended as it was.
static int16_t parley_press(Negotiation *n, GADGET *chain, uint16_t *menu, int16_t ended,
                            int16_t *done)
{
    uint16_t k = (uint16_t)((uint16_t)n->res.id - PY_ID_FIRST);
    if (k == PY_K_EXIT) {
        *done = 1;
        return ended;
    }
    if (k >= PY_K_EXIT) {
        return ended;
    }
    int8_t act = (int8_t)n->actions[k];
    n->state.choice = act;
    switch (*menu) {
    case PY_MENU_OPENING:
        *menu = (uint16_t)(int16_t)act;
        return parley_reply((int16_t)*menu, chain, n->actions, &n->state);
    case PY_MENU_PAY:
        return tribute_pay_haggle(chain, n->actions, &n->state);
    case PY_MENU_TAKE:
        return tribute_take_haggle(chain, n->actions, &n->state);
    case PY_MENU_TALK:
        return parley_talk_reply(chain, n->actions, &n->state);
    case PY_MENU_TRADE:
        return parley_trade_reply(chain, n->actions, &n->state);
    default:
        return ended;
    }
}

// CP_243 F-4: the NEGOTIATION panel (parley_buttons_load, parley_panel_draw), menu 0 shown with
// the state's mode g_sf3.parley_mode (0 while -1: AD-10), the dispatcher reset with the chain, the
// screen presented. Once per tick: the cursor erased; ESC or a right release (the event's type,
// as the original reads it, also kept from an earlier pass) leave at once; with an event's code or
// g_gui_state a dispatch of the chain that reports: once a handler has returned nonzero any press
// leaves, else parley_press. The cursor drawn and the screen presented. Then the buttons freed
// and parley_buttons NULL.
static void parley_negotiate(void)
{
    GADGET *chain = parley_buttons_load();
    parley_panel_draw(chain);
    Negotiation neg;
    memset(&neg, 0, sizeof neg);
    neg.state.mode = (uint8_t)(g_sf3.parley_mode == -1 ? 0 : g_sf3.parley_mode);
    uint16_t menu = PY_MENU_OPENING;
    parley_choices_show(PY_MENU_OPENING, chain, neg.actions, &neg.state);
    (void)gui_dispatch(chain, NULL, NULL, -1);
    drawbuf_present();
    int16_t done = 0;
    int16_t ended = 0;
    while (done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&neg.ev) != 0) {
            code = neg.ev.code;
        }
        if (code == PY_KEY_ESC || neg.ev.type == PY_EV_RIGHT_RELEASE) {
            break; // straight to the close, without this pass's cursor draw
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(chain, &neg.res, &neg.ev, chain->id) != 0) {
            if (ended != 0) {
                done = 1;
            } else {
                ended = parley_press(&neg, chain, &menu, ended, &done);
            }
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    gui_controls_free(chain);
    g_sf3.parley_buttons = NULL;
}

// TA-1.0.1.8 §4.1, §4.7 (CP_243 F-4-F-8, D-1, D-3; GD:RL-1, RL-19, PD-13, PD-25, PD-36, PD-53,
// AC-32): the combat order HAIL. The tick handler suspended, enemy_tactic_time the frame count
// (32-bit). Beyond 2000 (signed 32-bit enemy_dist): "TOO FAR AWAY TO HAIL." in 07h. Else the
// enemy's nine images freed and cleared, the update opened (AD-18: the erase stack emptied, and
// nothing here pushes a save-under record), the view (8, 7)-(A7h, 8Eh) saved into g_save_buffer
// and the op area (ABh, 4)-(13Fh, 92h) into save_op_buffer, each through a layer of the buffer's
// bytes (TA-1.0.1.8 §4.1; a NULL buffer FATAL_PORT "parley_run" before its save: AD-17 (a)), the
// panel redrawn. Story stage 1 with story_trigger: briefing 1, the stage + 1, the captain's gold +
// 1000 (32-bit), tactic 4. Else stage 6 with story_arg: briefing 6, the stage + 1, tactic 4, the
// enemy's speed 5, intent 0, story_arg 0, story_trigger 1, story_count 0, the MOTHER SHIP
// (parley_mother_ship). Else stage 9: the finale, space_finale(33Fh) (TA-1.0.1.8 §4.7; it does
// not return). Else the negotiation (parley_negotiate). Then (not after the finale): the cursor
// erased, the op area restored and marked, the view restored, the animations, saving 1; in combat
// (1) the enemy's images reloaded (parley_images_reload). Last, on every path, the timer resumed
// and resynced. error_exit 354h (no SFNEG.BTN), 403h (no CITADEL), 40Bh (a missing SHP image),
// 33Fh (the finale's DEFAULT.NAM), 1C0h (parley_reply's OPCREW.CRW).
// Original: SF3 parley_run (OVL24:11D8)
void parley_run(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    g_timer_suspended = 1;
    g->enemy_tactic_time = parley_s32(d->frame_count);
    if (d->enemy_dist > PY_HAIL_RANGE) {
        textwin_print((char *)str_parley_too_far, PY_FAR_COLOR);
        g_timer_suspended = 0;
        timer_resync();
        return;
    }
    parley_images_free();
    screen_update_begin();
    GFX_LAYER view;
    parley_layer_save(&view, g_save_buffer, PY_SAVE_SF_BYTES, PY_VIEW_X1, PY_VIEW_Y1, PY_VIEW_X2,
                      PY_VIEW_Y2);
    GFX_LAYER op;
    parley_layer_save(&op, g_sf3.save_op_buffer, PY_SAVE_OP_BYTES, PY_OP_X1, PY_OP_Y1, PY_OP_X2,
                      PY_OP_Y2);
    button_panel_redraw();
    if (d->story_stage == PY_STAGE_GOLD && d->story_trigger != 0) {
        briefing_show(PY_STAGE_GOLD);
        d->story_stage = parley_s16((int32_t)d->story_stage + 1);
        CHARACTER *captain = &g_party.crew[0];
        captain->gold = parley_s32((uint32_t)captain->gold + PY_GOLD_GIFT);
        g->enemy_tactic = PY_TACTIC_LEAVE;
    } else if (d->story_stage == PY_STAGE_MOTHER && d->story_arg != 0) {
        briefing_show(PY_STAGE_MOTHER);
        d->story_stage = parley_s16((int32_t)d->story_stage + 1);
        g->enemy_tactic = PY_TACTIC_LEAVE;
        d->enemy_obj.speed = PY_ENEMY_SPEED;
        g->enemy_intent = 0;
        d->story_arg = 0;
        d->story_trigger = 1;
        d->story_count = 0;
        parley_mother_ship();
    } else if (d->story_stage == PY_STAGE_FINALE) {
        space_finale(PY_ERR_NAM);
        return;
    } else {
        parley_negotiate();
    }
    mouse_cursor_erase();
    gfx_layer_restore(&op);
    RECT r = {PY_OP_X1, PY_OP_Y1, PY_OP_X2, PY_OP_Y2};
    drawbuf_mark_dirty(&r);
    gfx_layer_restore(&view);
    gui_start_anims(g_screen_buttons);
    g_drawbuf_erase_enabled = 1;
    if (d->combat_state == PY_IN_COMBAT) {
        parley_images_reload();
    }
    g_timer_suspended = 0;
    timer_resync();
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
