// [DR-1.0.1 #221] game/space: the captain's log (TA-1.0.1.8 §4.5, AD-1, AD-4, AD-6, AD-17;
// GD-1.0.1 RL-1, RL-4, RL-5; IP-1.0.1.8 T-1.3; coding plan CP_221 D-1 to D-5): CODE_0BC5's five
// log functions, caplog_date_text, caplog_entry_begin, caplog_append, caplog_entry_end and
// caplog_encounter_summary, with the tables and strings only they read (TA-1.0.1.8 §4.2).
// CAPLOG.TMP lies in the hand-off store and CAPLOG.LOG in the current game (TA-1.0.1 §4.3 rules 3
// and 2); the three entry functions emit TA-1.0.1 §4.9's log events, each after the call's own
// effect (AD-6). SJ_decomp src/sf3/CODE_0BC5.c and SF3's disassembly (1c0c5-1c376, 1ee15-1ef36);
// docs/game/sf3-combat.md "The captain's log", "Quirks".
// [DR-1.0.1 #233] With the port-only caplog_entry_move, the open entry's move that
// caplog_entry_end, save_game_dialog and board_enemy_ship call (TA-1.0.1.8 §4.8; GD-1.0.1 PD-4;
// CP_233 D-2).
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/events/events.h"
#include "engine/files/files.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The tables (TA-1.0.1.8 §4.2): the month names and the months' days, under their original names
// with their DGROUP offsets, this file their only reader.
SPACE_STRING(str_jan, 4, "JAN");     /* 07BE */
SPACE_STRING(str_feb, 4, "FEB");     /* 07C2 */
SPACE_STRING(str_march, 6, "MARCH"); /* 07C6 */
SPACE_STRING(str_april, 6, "APRIL"); /* 07CC */
SPACE_STRING(str_may, 4, "MAY");     /* 07D2 */
SPACE_STRING(str_june, 5, "JUNE");   /* 07D6 */
SPACE_STRING(str_july, 5, "JULY");   /* 07DB */
SPACE_STRING(str_aug, 4, "AUG");     /* 07E0 */
SPACE_STRING(str_sept, 5, "SEPT");   /* 07E4 */
SPACE_STRING(str_oct, 4, "OCT");     /* 07E9 */
SPACE_STRING(str_nov, 4, "NOV");     /* 07ED */
SPACE_STRING(str_dec, 4, "DEC");     /* 07F1 */

static const char *const g_month_names[12] = {str_jan,  str_feb,  str_march, str_april,
                                              str_may,  str_june, str_july,  str_aug,
                                              str_sept, str_oct,  str_nov,   str_dec}; /* 0734 */
_Static_assert(sizeof g_month_names / sizeof g_month_names[0] == 12, "0734");

static const uint8_t g_month_days[12] = {30, 31, 30, 31, 30, 31, 30, 31, 30, 30, 31, 30}; /* 0764 */
_Static_assert(sizeof g_month_days / sizeof g_month_days[0] == 12, "0764");

// The strings the five read, under their original names with their DGROUP offsets; the mode "r"
// (0818) is space_internal.h's (CP_221 D-6).
SPACE_STRING(str_log_date_fmt, 15, "%d%s of %s, %d");                                /* 07F5 */
SPACE_STRING(str_st, 3, "st");                                                       /* 0804 */
SPACE_STRING(str_th, 3, "th");                                                       /* 0807 */
SPACE_STRING(str_nd, 3, "nd");                                                       /* 080A */
SPACE_STRING(str_caplog_tmp, 11, "caplog.tmp");                                      /* 080D */
SPACE_STRING(str_caplog_mode_w, 2, "w");                                             /* 081A */
SPACE_STRING(str_caplog_newline, 2, "\n");                                           /* 081C */
SPACE_STRING(str_caplog_log, 11, "caplog.log");                                      /* 081E */
SPACE_STRING(str_log_ship_no_damage, 24, " No damage to the ship.");                 /* 0AD7 */
SPACE_STRING(str_log_ship_heavy_damage, 30, " Ship sustained heavy damage.");        /* 0AEF */
SPACE_STRING(str_log_ship_some_damage, 29, " Ship sustained some damage.");          /* 0B0D */
SPACE_STRING(str_log_ship_light_damage, 30, " Ship sustained light damage.");        /* 0B2A */
SPACE_STRING(str_log_no_crew_lost, 15, " No crew lost.");                            /* 0B48 */
SPACE_STRING(str_log_crew_lost_fmt, 29, " %d crew lost in the battle.");             /* 0B57 */
SPACE_STRING(str_log_enemy_no_damage, 30, " No damage to the enemy ship.");          /* 0B74 */
SPACE_STRING(str_log_enemy_heavy_damage, 36, " Enemy ship sustained heavy damage."); /* 0B92 */
SPACE_STRING(str_log_enemy_some_damage, 35, " Enemy ship sustained some damage.");   /* 0BB6 */
SPACE_STRING(str_log_enemy_light_damage, 36, " Enemy ship sustained light damage."); /* 0BD9 */

// The original's constants: the year's base (7C8h) and the months; the date's room, the longest
// text "31th of MARCH, -32768" (21 characters) and its NUL; the log's chunk; file_seek's whence
// from the end; caplog_entry_end's error code; 100 %, our damage's thresholds (above 50 heavy,
// above 30 some) and the enemy's (below 50 heavy, below 60 some). CREW_LOST_SHOWN (CP_221 F-1):
// the original's sprintf of " %d crew lost in the battle." passes no number, so %d reads the word
// above its arguments, the caller's SI that the summary saved; both callers leave SI at 9
// (combat_disengage after its nine-image loop, enemy_destroyed_update on its branch for wreck frame
// 9), so the code determines the value and the port prints it (GD-1.0.1 RL-5).
enum {
    YEAR_BASE = 0x7C8,
    MONTHS = 12,
    DATE_TEXT_SIZE = 22,
    LOG_CHUNK = 200,
    SEEK_FROM_END = 2,
    ERROR_CAPLOG_LOG = 0x118,
    PERCENT = 100,
    SHIP_HEAVY_ABOVE = 50,
    SHIP_SOME_ABOVE = 30,
    ENEMY_HEAVY_BELOW = 50,
    ENEMY_SOME_BELOW = 60,
    CREW_LOST_SHOWN = 9
};
_Static_assert((size_t)DATE_TEXT_SIZE <= sizeof g_sprintf_buf, "the date in g_sprintf_buf");
_Static_assert((size_t)LOG_CHUNK <= sizeof g_sprintf_buf, "the log's chunk");

// The 16-bit word v as the signed value the original's register holds (TA-1.0.1 §4.1 Integers).
static int16_t caplog_s16(uint16_t v) { return v < 0x8000u ? (int16_t)v : (int16_t)(v - 0x10000L); }

// One event of TA-1.0.1 §4.9 (AD-6).
static void caplog_emit(DomainEventKind kind, const char *text)
{
    DomainEvent ev = {kind, text};
    events_emit(&ev);
}

// TA-1.0.1.8 §4.5 (CP_221 D-2): w's date as "%d%s of %s, %d" in buf (at least DATE_TEXT_SIZE
// bytes), with the kept quirks (GD-1.0.1 RL-1): the month search stops at the first month whose
// running total reaches the day, so day 30 is "31th of JAN"; "st" for 1, "nd" for 2 and 3, "th"
// else. AD-17 (c) (CP_221 F-3): the search's read past the 12 days (a day above 365) and the
// name's read before the first (a negative day) are FATAL_PORT before the read; the clock never
// forms either. Original: SF3 caplog_date_text (CODE_0BC5:0435)
char *caplog_date_text(World *w, char *buf)
{
    SJ_TRACE_FN();
    int16_t day = w->dgroup.day;
    int16_t year = caplog_s16((uint16_t)((uint16_t)w->dgroup.year + YEAR_BASE));
    int month = 0;
    if (day != 0) {
        int total = 0;
        month = -1;
        while (total < day) {
            if (month + 1 >= MONTHS) {
                proc_fatal(FATAL_PORT, 0, "caplog_date_text");
            }
            total += g_month_days[month + 1];
            month++;
        }
    }
    int before = 0;
    for (int i = 0; i < month; i++) {
        before += g_month_days[i];
    }
    if (month < 0) {
        proc_fatal(FATAL_PORT, 0, "caplog_date_text");
    }
    int16_t shown = caplog_s16((uint16_t)((uint16_t)day - (uint16_t)before + 1u));
    const char *suffix = shown == 1 ? str_st : shown <= 3 ? str_nd : str_th;
    snprintf(buf, DATE_TEXT_SIZE, str_log_date_fmt, (int)shown, suffix, g_month_names[month],
             (int)year);
    return buf;
}

// TA-1.0.1.8 §4.5 (CP_221 D-3): at log_depth 0 the date (in g_sprintf_buf) appended; log_depth + 1
// in 16 bits; then EV_LOG_BEGIN with a NULL text (AD-6). Original: SF3 caplog_entry_begin
// (CODE_0BC5:0500)
void caplog_entry_begin(World *w)
{
    SJ_TRACE_FN();
    if (w->game.log_depth == 0) {
        caplog_append(caplog_date_text(w, g_sprintf_buf));
    }
    w->game.log_depth = caplog_s16((uint16_t)((uint16_t)w->game.log_depth + 1u));
    caplog_emit(EV_LOG_BEGIN, NULL);
}

// TA-1.0.1.8 §4.5 (CP_221 D-3): text appended at the end of CAPLOG.TMP (opened "r", else created
// "w"; the hand-off object writes in any mode: TA-1.0.1.2 D-5), then EV_LOG_APPEND with text
// (AD-6). AD-17 (a) (CP_221 F-5): the second open, which the original used unchecked, NULL (an
// allocation failure) is FATAL_PORT right after it. Original: SF3 caplog_append (CODE_0BC5:0527)
void caplog_append(char *text)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(str_caplog_tmp, str_caplog_mode_r);
    if (f == NULL) {
        f = file_open(str_caplog_tmp, str_caplog_mode_w);
        if (f == NULL) {
            proc_fatal(FATAL_PORT, 0, "caplog_append");
        }
    }
    (void)file_seek(f, 0, SEEK_FROM_END);
    (void)file_write(f, text, (uint16_t)strlen(text));
    file_close(f);
    caplog_emit(EV_LOG_APPEND, text);
}

// [DR-1.0.1 #233] TA-1.0.1.8 §4.8 (GD-1.0.1 PD-4, AD-15; CP_233 D-2, F-7): the open entry's move,
// port-only, no trace: CAPLOG.TMP, when it opens, appended to CAPLOG.LOG (opened "r", else created
// "w", else error_exit(error_code)) in 200-byte chunks through g_sprintf_buf, both closed,
// CAPLOG.TMP removed. The original's same lines in caplog_entry_end (118h) and save_game_dialog
// (22Ch), which board_enemy_ship now takes too (space_internal.h).
void caplog_entry_move(int16_t error_code)
{
    FILEOBJ *tmp = file_open(str_caplog_tmp, str_caplog_mode_r);
    if (tmp == NULL) {
        return;
    }
    FILEOBJ *log = file_open(str_caplog_log, str_caplog_mode_r);
    if (log == NULL) {
        log = file_open(str_caplog_log, str_caplog_mode_w);
        if (log == NULL) {
            error_exit(error_code);
        }
    }
    (void)file_seek(log, 0, SEEK_FROM_END);
    for (;;) {
        uint16_t n = file_read(tmp, g_sprintf_buf, LOG_CHUNK);
        if (n == 0) {
            break;
        }
        (void)file_write(log, g_sprintf_buf, n);
    }
    file_close(tmp);
    file_close(log);
    (void)files_unlink(str_caplog_tmp);
}

// TA-1.0.1.8 §4.5 (CP_221 D-3): a nonzero log_depth less 1 in 16 bits; at 0 then "\n" appended and
// CAPLOG.TMP, when it opens (CP_221 F-6: the original's own check), appended to CAPLOG.LOG (opened
// "r", else created "w", else the original's error_exit(118h)) in 200-byte chunks through
// g_sprintf_buf, both closed, CAPLOG.TMP removed. EV_LOG_END with a NULL text at every call
// (AD-6). [DR-1.0.1 #233] The move is caplog_entry_move with this function's error code, the merge
// CP_221 D-3 left to T-3.6 (CP_233 D-2). Original: SF3 caplog_entry_end (CODE_0BC5:05BE)
void caplog_entry_end(World *w)
{
    SJ_TRACE_FN();
    if (w->game.log_depth != 0) {
        w->game.log_depth = caplog_s16((uint16_t)((uint16_t)w->game.log_depth - 1u));
        if (w->game.log_depth == 0) {
            caplog_append((char *)str_caplog_newline);
            caplog_entry_move(ERROR_CAPLOG_LOG); // [DR-1.0.1 #233]
        }
    }
    caplog_emit(EV_LOG_END, NULL);
}

// AD-17 (b) (CP_221 F-4): the original's idiv by a hull_max of 0 faulted; no ship record has one,
// so FATAL_PORT before the division.
static void caplog_divisor_check(int16_t hull_max)
{
    if (hull_max == 0) {
        proc_fatal(FATAL_PORT, 0, "caplog_encounter_summary");
    }
}

// TA-1.0.1.8 §4.5 (CP_221 D-4): after a fight, our hull's loss since encounter_hull as a share of
// hull_max (none; above 50 heavy, above 30 some, else light), the crew (" No crew lost.", or the
// crew line with 9: CREW_LOST_SHOWN), the enemy's hull left as a share of its hull_max (full: none;
// 0: no line; below 50 heavy, below 60 some, else light), then caplog_entry_end on every path. Each
// product keeps its low 16 bits, signed, before the division (imul, cwd: CP_221 F-2), so the
// citadel's hull of 328 or more wraps, as in the shipped game; C's division truncates toward zero,
// as idiv. Only w's log_depth changes, nothing of party. Original: SF3 caplog_encounter_summary
// (CODE_0BC5:3185)
void caplog_encounter_summary(World *w, PARTY *party)
{
    SJ_TRACE_FN();
    const SHIP *ship = &w->game.ship;
    if (ship->hull == w->game.encounter_hull) {
        caplog_append((char *)str_log_ship_no_damage);
    } else {
        caplog_divisor_check(ship->hull_max);
        int16_t loss =
            caplog_s16((uint16_t)((uint16_t)w->game.encounter_hull - (uint16_t)ship->hull));
        int pct = caplog_s16((uint16_t)((uint16_t)loss * (uint16_t)PERCENT)) / (int)ship->hull_max;
        if (pct > SHIP_HEAVY_ABOVE) {
            caplog_append((char *)str_log_ship_heavy_damage);
        } else if (pct > SHIP_SOME_ABOVE) {
            caplog_append((char *)str_log_ship_some_damage);
        } else {
            caplog_append((char *)str_log_ship_light_damage);
        }
    }
    if (party->encounter_crew == party->crew_alive) {
        caplog_append((char *)str_log_no_crew_lost);
    } else {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_log_crew_lost_fmt, CREW_LOST_SHOWN);
        caplog_append(g_sprintf_buf);
    }
    const SHIP *enemy = &w->game.enemy;
    if (enemy->hull == enemy->hull_max) {
        caplog_append((char *)str_log_enemy_no_damage);
    } else if (enemy->hull != 0) {
        caplog_divisor_check(enemy->hull_max);
        int pct = caplog_s16((uint16_t)((uint16_t)enemy->hull * (uint16_t)PERCENT)) /
                  (int)enemy->hull_max;
        if (pct < ENEMY_HEAVY_BELOW) {
            caplog_append((char *)str_log_enemy_heavy_damage);
        } else if (pct < ENEMY_SOME_BELOW) {
            caplog_append((char *)str_log_enemy_some_damage);
        } else {
            caplog_append((char *)str_log_enemy_light_damage);
        }
    }
    caplog_entry_end(w);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
