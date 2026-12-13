// [DR-1.0.1 #281] game/space: OVL36, the tavern (TA-1.0.1.9 §2, §4.1, §4.2, §4.9, §4.11, §12 seam
// 3, AD-1, AD-4, AD-5, AD-8, AD-9, AD-10, AD-12; GD-1.0.1 RL-1, RL-5, RL-8, PD-44, PD-68, §13;
// IP-1.0.1.9 T-6.1; coding plan CP_281 D-1 to D-9): tavern_action, a tavern's five buttons, with
// the rumours (tavern_rumor_pick_index, tavern_rumor_read), the recruits (recruit_chance,
// tavern_recruit) and the sailors' file rewrite crew_sailors_change, with the tables and the
// strings only they read (TA-1.0.1.9 §4.2). tavern_action and tavern_recruit read g_world, g_party,
// g_sf3, g_prefs and g_rand (§12 seam 3); the other four are rule functions (§4.11). GD:PD-68: the
// hire's MAX and the typed number are held to the room under 110 sailors (space_sailor_room);
// GD:PD-44: crew_sailors_change rewrites CREW.PIM with each sailor's own items. SJ_decomp
// src/sf3/OVL36.c and SF3's disassembly (linear 785E0-794F4); docs/game/sf3-ports.md "The tavern
// (tav1-tav6, OVL36)", "Quirks"; docs/formats/TEXT.md. None pushes a save-under record (AD-12;
// CP_281 F-11): gui_message_paged saves and restores its own layer, the boxes theirs.
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL36's strings under their original names with their DGROUP offsets (SF3.bin; CP_281 C-3): this
// file is their only reader. Two tails the original reads as strings are their own literals: the
// mode "w" (49C4, str_tavern_default_crw + 10) and the prefill's "%d" (49D4, str_tavern_crew_fmt +
// 5).
SPACE_STRING(str_tavern_rum_fmt, 10, "r%d%c.rum");       /* 49AE */
SPACE_STRING(str_tavern_mode_r, 2, "r");                 /* 49B8 */
SPACE_STRING(str_tavern_default_crw, 12, "default.crw"); /* 49BA */
SPACE_STRING(str_tavern_mode_w, 2, "w");                 /* 49C4: str_tavern_default_crw + 10 */
SPACE_STRING(str_tavern_temp_crw, 9, "temp.crw");        /* 49C6 */
SPACE_STRING(str_tavern_crew_fmt, 8, "CREW %d");         /* 49CF */
SPACE_STRING(str_tavern_count_fmt, 3, "%d");             /* 49D4: str_tavern_crew_fmt + 5 */
SPACE_STRING(str_tavern_default_pty, 12, "default.pty"); /* 49D7 */
SPACE_STRING(str_tavern_items_itm, 10, "items.itm");     /* 49E3 */
SPACE_STRING(str_tavern_crew_pim, 9, "crew.pim");        /* 49ED */
SPACE_STRING(str_recruit_spalding_horest, 16, "SPALDING HOREST");                   /* 49F6 */
SPACE_STRING(str_recruit_homer_illiad, 13, "HOMER ILLIAD");                         /* 4A06 */
SPACE_STRING(str_recruit_scopes_mosey, 13, "SCOPES MOSEY");                         /* 4A13 */
SPACE_STRING(str_recruit_morack_klik, 12, "MORACK KLIK");                           /* 4A20 */
SPACE_STRING(str_recruit_grevlin_dorv, 13, "GREVLIN DORV");                         /* 4A2C */
SPACE_STRING(str_recruit_peter_the_brave, 16, "PETER THE BRAVE");                   /* 4A39 */
SPACE_STRING(str_recruit_markus_belvin, 14, "MARKUS BELVIN");                       /* 4A49 */
SPACE_STRING(str_recruit_eldran_whiteglove, 18, "ELDRAN WHITEGLOVE");               /* 4A57 */
SPACE_STRING(str_recruit_grimm_formist, 14, "GRIMM FORMIST");                       /* 4A69 */
SPACE_STRING(str_recruit_swifty_nobells, 15, "SWIFTY NOBELLS");                     /* 4A77 */
SPACE_STRING(str_recruit_mirage_spellbinder, 19, "MIRAGE SPELLBINDER");             /* 4A86 */
SPACE_STRING(str_recruit_caroline_cloverleaf, 20, "CAROLINE CLOVERLEAF");           /* 4A99 */
SPACE_STRING(str_recruit_lilac_the_swift, 16, "LILAC THE SWIFT");                   /* 4AAD */
SPACE_STRING(str_recruit_maurine_the_merry, 18, "MAURINE THE MERRY");               /* 4ABD */
SPACE_STRING(str_recruit_tish_yuldirwick, 16, "TISH YULDIRWICK");                   /* 4ACF */
SPACE_STRING(str_recruit_danielle_goshkin, 17, "DANIELLE GOSHKIN");                 /* 4ADF */
SPACE_STRING(str_recruit_holly_green, 12, "HOLLY GREEN");                           /* 4AF0 */
SPACE_STRING(str_recruit_anita_coulren, 14, "ANITA COULREN");                       /* 4AFC */
SPACE_STRING(str_recruit_kayla_the_swift, 16, "KAYLA THE SWIFT");                   /* 4B0A */
SPACE_STRING(str_recruit_madame_goldtouch, 17, "MADAME GOLDTOUCH");                 /* 4B1A */
SPACE_STRING(str_recruit_offer_fmt, 40, "A %d LEVEL %s OFFERS TO JOIN YOUR CREW."); /* 4B2B */
SPACE_STRING(str_tavern_default_pim, 12, "default.pim");                            /* 4B53 */
SPACE_STRING(str_no_more_crew, 34, "YOUR SHIP CAN NOT HOLD MORE CREW.");            /* 4B5F */
SPACE_STRING(str_sailors_offer_fmt, 36, "%d SAILORS OFFER TO JOIN YOUR CREW.");     /* 4B81 */
SPACE_STRING(str_hire_how_many_fmt, 30, "HOW MANY DO YOU HIRE (MAX %d)");           /* 4BA5 */
SPACE_STRING(str_no_offers, 19, "YOU GET NO OFFERS.");                              /* 4BC3 */
SPACE_STRING(str_hear_nothing, 30, "YOU HEAR NOTHING OF INTEREST.");                /* 4BD6 */
SPACE_STRING(str_buy_ale, 18, "BUY AN ALE? (1GP)");                                 /* 4BF4 */
SPACE_STRING(str_nice_ale, 20, "YOU BUY A NICE ALE.");                              /* 4C06 */
SPACE_STRING(str_flat_broke, 20, "YOU ARE FLAT BROKE.");                            /* 4C1A */
SPACE_STRING(str_buy_round_fmt, 21, "BUY A ROUND? (%ldGP)");                        /* 4C2E */
SPACE_STRING(str_cannot_afford_round, 34, "YOU CANNOT AFFORD TO BUY A ROUND.");     /* 4C43 */
SPACE_STRING(str_round_bought, 27, "YOU BUY A ROUND OF DRINKS.");                   /* 4C65 */

// [DR-1.0.1 #281] Port-only: the GD:PD-44 blocks' name (CP_281 D-5), no original's.
static const char str_crew_keep_block[] = "crew keep";

// The recruits' tables by the dead officer's slot (CP_281 C-3): entry 0, the captain's, is never
// read.
enum { OFFICERS = 10 };
static const char *const g_recruit_names_male[OFFICERS] = {
    str_recruit_spalding_horest, str_recruit_homer_illiad,      str_recruit_scopes_mosey,
    str_recruit_morack_klik,     str_recruit_grevlin_dorv,      str_recruit_peter_the_brave,
    str_recruit_markus_belvin,   str_recruit_eldran_whiteglove, str_recruit_grimm_formist,
    str_recruit_swifty_nobells}; /* 494A */
static const char *const g_recruit_names_female[OFFICERS] = {
    str_recruit_mirage_spellbinder, str_recruit_caroline_cloverleaf, str_recruit_lilac_the_swift,
    str_recruit_maurine_the_merry,  str_recruit_tish_yuldirwick,     str_recruit_danielle_goshkin,
    str_recruit_holly_green,        str_recruit_anita_coulren,       str_recruit_kayla_the_swift,
    str_recruit_madame_goldtouch}; /* 4972 */
static const uint8_t g_recruit_class_bits[OFFICERS] = {1,    1, 1, 0x20, 0x20,
                                                       0x20, 4, 4, 4,    0x40}; /* 499A */
static const uint8_t g_recruit_icons[OFFICERS] = {7,    7, 7, 0x0A, 0x0A,
                                                  0x0A, 9, 9, 9,    0x0B}; /* 49A4 */
_Static_assert(sizeof g_recruit_names_male / sizeof g_recruit_names_male[0] == OFFICERS, "494A");
_Static_assert(sizeof g_recruit_names_female / sizeof g_recruit_names_female[0] == OFFICERS,
               "4972");

// The constants (CP_281 F-1 to F-10): the stream's range and the d100; the rumours' sequential
// records, their range and first, the true chance, the record's size and buffer, the ledger's
// steps; the chance's bands; the dead's hit points; the sailors' and the hire's limits; the levels;
// the items' blocks; the error codes; the boxes' colour; the actions; the round's price.
enum {
    RAND_RANGE = 0x8000,
    D100 = 100,
    RUMOR_SEQUENTIAL = 10,
    RUMOR_ROLLS = 70,
    RUMOR_FIRST = 10,
    RUMOR_TRUE = 70,
    RUMOR_RECORD = 0x100,
    RUMOR_BUF = 258,
    RUMORS_STEP = 20,
    LEDGER_STEP = 10,
    LEDGER_TOP = 100,
    ROUND_RUMOR = 20,
    CHANCE_LOW = -50,
    PRESTIGE_1 = 19,
    PRESTIGE_2 = 39,
    PRESTIGE_3 = 59,
    PRESTIGE_4 = 79,
    BONUS_1 = 20,
    BONUS_2 = 50,
    BONUS_3 = 100,
    BONUS_4 = 200,
    CHANCE_MIN = 5,
    CHANCE_DOUBLE = 150,
    HP_DEAD = -10,
    ALIVE_MAX = 115,
    ALIVE_JOIN_MAX = 117,
    FEMALE_D100 = 90,
    SAILOR_LEVEL_DIV = 3,
    SAILOR_ICON = 13,
    RECRUIT_LEVEL_DROP = 2,
    RECRUIT_L_MIN = 2,
    RECRUIT_L_MAX = 9,
    RECRUIT_LEVEL_BASE = 2,
    GOLD_DIV = 4,
    HIRE_LEN = 6,
    PREFILL = 16,
    CREW_ITEMS = 16,
    CREW_BLOCKS = CREW_ITEMS * ITEM_SIZE,
    ESC_AFTER_OFFICER = 16,
    EASY_SPEED = 8,
    REVERSE_MAX = 2,
    COLOR_BOX = 0x20,
    ERROR_RUM = 0x43,
    ERROR_CRW_READ = 0x5F,
    ERROR_TEMP = 0x63,
    ERROR_TEMP_WRITE = 0x7B,
    ERROR_CRW_WRITE = 0x9E,
    ERROR_ITEMS = 0xC2,
    ERROR_OFFICER_ITEMS = 0x18A,
    ERROR_OFFICER_PIM = 0x18E,
    ACTION_RUMOR = 1,
    ACTION_WORK = 2,
    ACTION_RECRUIT = 3,
    ACTION_ALE = 4,
    ACTION_ROUND = 5,
    ROUND_BASE = 20,
    ROUND_SPAN = 30,
    REC_HP = 0x08,
    REC_ITEM_IDS = 0x62
};
_Static_assert(sizeof((CHARACTER *)NULL)->item_ids / sizeof(int16_t) == CREW_ITEMS, "+62");

// rng's next draw scaled by k (r x k / 8000h, LXMUL@ and LDIV@ truncating). A macro, so that a
// trace build records the draw under the ported function's name (sf3_panels.c's PANEL_ROLL).
#define TAVERN_ROLL(rng, k) ((int16_t)((int32_t)brand_rand(rng) * (k) / RAND_RANGE))

// A byte, a word and a long as the original's signed values, without an implementation-defined
// conversion (sf3_port.c's).
static int8_t tavern_s8(uint8_t v)
{
    return v < 0x80u ? (int8_t)v : (int8_t)(-(int)(uint8_t)~v - 1);
}
static int16_t tavern_s16(uint32_t v)
{
    uint16_t w = (uint16_t)v;
    return w < 0x8000u ? (int16_t)w : (int16_t)(w - 0x10000L);
}
static int32_t tavern_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// A little-endian word of a record's bytes, signed.
static int16_t tavern_word(const uint8_t *p)
{
    return tavern_s16((uint32_t)p[0] | (uint32_t)p[1] << 8);
}

// ---------------------------------------------------------------------------- the rumours

// TA-1.0.1.9 §4.9, §4.11 (a rule function on w and rng; CP_281 D-2, F-1): rumor_pick_index's twin.
// A d100 (r x 100 / 8000h) below 10 gives w's rumor_next (the byte zero-extended), which then
// counts on by 1 (8-bit) and wraps to 0 only at 10 (FFh to 0 by the byte); else a second draw
// gives 10 + r x 70 / 8000h (10-79). Writes only rumor_next; 1 or 2 draws.
// Original: SF3 tavern_rumor_pick_index (OVL36:0000)
int16_t tavern_rumor_pick_index(World *w, BorlandRand *rng)
{
    SJ_TRACE_FN();
    if (TAVERN_ROLL(rng, D100) < RUMOR_SEQUENTIAL) {
        SF3_GAME *g = &w->game;
        int16_t v = g->rumor_next;
        g->rumor_next = (uint8_t)(g->rumor_next + 1u);
        if (g->rumor_next == RUMOR_SEQUENTIAL) {
            g->rumor_next = 0;
        }
        return v;
    }
    return (int16_t)(TAVERN_ROLL(rng, RUMOR_ROLLS) + RUMOR_FIRST);
}

// TA-1.0.1.9 §4.9, §4.11 (nothing more; CP_281 D-3, F-2): "r%d%c.rum" of number and 't' (is_true
// not 0) or 'f' in g_sprintf_buf, opened "r" (NULL: error_exit(43h), behind C2's FATAL_FILE for a
// manifest name); the record at (index << 8) as the original's 16-bit word, signed, from the
// position; 100h bytes into buf (257 bytes), decoded, buf[100h] the NUL, trailing spaces trimmed;
// the file closed; buf.
// Original: SF3 tavern_rumor_read (OVL36:008E)
char *tavern_rumor_read(int16_t is_true, int16_t index, char *buf, int16_t number)
{
    SJ_TRACE_FN();
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_tavern_rum_fmt, (int)number,
             is_true != 0 ? 't' : 'f');
    FILEOBJ *f = file_open(g_sprintf_buf, str_tavern_mode_r);
    if (f == NULL) {
        error_exit(ERROR_RUM);
    }
    (void)file_seek(f, (int32_t)tavern_s16((uint32_t)(uint16_t)index << 8), 1);
    (void)file_read(f, buf, RUMOR_RECORD);
    xor_decode_record(buf);
    buf[RUMOR_RECORD] = '\0';
    str_trim_right(buf);
    file_close(f);
    return buf;
}

// ---------------------------------------------------------------------------- the sailors' files

// [DR-1.0.1 #281] GD:PD-44, TA-1.0.1.9 §4.9, AD-8 (CP_281 D-5): a "crew keep" block of size bytes,
// NULL for 0; a refused one is FATAL_PORT "crew_sailors_change" (sf3_shop.c's GD:PD-83 arrays).
static void *tavern_keep_alloc(size_t size)
{
    if (size == 0) {
        return NULL;
    }
    void *p = mem_alloc(str_crew_keep_block, (uint32_t)size);
    if (p == NULL) {
        proc_fatal(FATAL_PORT, 0, "crew_sailors_change");
    }
    return p;
}

// F-4: one item block for id from items (ITEMS.ITM) written to out: the record at the original's
// 16-bit offset (id x 88h, the low word unsigned) when 88h bytes are read there, else a zeroed
// block.
static void tavern_item_block(FILEOBJ *items, FILEOBJ *out, int16_t id)
{
    uint8_t blk[ITEM_SIZE];
    uint16_t offset = (uint16_t)((uint32_t)(uint16_t)id * ITEM_SIZE);
    (void)file_seek(items, (int32_t)offset, 0);
    if (file_read(items, blk, ITEM_SIZE) != ITEM_SIZE) {
        memset(blk, 0, sizeof blk);
    }
    (void)file_write(out, blk, ITEM_SIZE);
}

// F-4's split: the filled bridge positions; crew_alive the new count with them; the gunners the
// installed slots need (16-bit sum), the gunners, then the sailing crew up to crew_min and the
// spare from the sailors alone; the ship's crew their sum's low byte.
static void tavern_split(World *w, PARTY *party, int16_t sailors)
{
    int16_t positions = 0;
    for (int i = 0; i < (int)sizeof party->crew_positions; i++) {
        if (party->crew_positions[i] != 0) {
            positions++;
        }
    }
    party->crew_alive = tavern_s16((uint32_t)(uint16_t)sailors + (uint16_t)positions);
    SHIP *ship = &w->game.ship;
    uint16_t needed = 0;
    for (int i = 0; i < (int)(sizeof ship->slots / sizeof ship->slots[0]); i++) {
        if (ship->slots[i].item != 0) {
            needed = (uint16_t)(needed + (uint16_t)ship->slots[i].crew);
        }
    }
    int16_t need = tavern_s16(needed);
    party->gunners_needed = need;
    if (need > sailors) {
        party->gunners = sailors;
        party->spare_crew = 0;
    } else {
        party->gunners = need;
        party->spare_crew = tavern_s16((uint32_t)(uint16_t)sailors - (uint16_t)need);
    }
    int16_t crew_min = ship->crew_min;
    if (crew_min > party->spare_crew) {
        party->sailing_crew = party->spare_crew;
        party->spare_crew = 0;
    } else {
        party->sailing_crew = crew_min;
        party->spare_crew = tavern_s16((uint32_t)(uint16_t)party->spare_crew - (uint16_t)crew_min);
    }
    ship->crew = (uint8_t)((uint8_t)party->spare_crew + (uint8_t)party->gunners +
                           (uint8_t)party->sailing_crew);
}

// TA-1.0.1.9 §4.9, §4.11 (a rule function on w, party and rng; CP_281 D-5, F-3, F-4): DEFAULT.CRW
// opened "r" (NULL: error_exit(5Fh)), TEMP.CRW "w" (63h); for each of the count word's records
// those with hit points above -10 (signed) are counted and written to TEMP.CRW (a write short of
// 20Ch: error_exit(7Bh)); DEFAULT.CRW closed. MONSTERS.CHR's record 1 into the buffer, level 1,
// icon 13; count above 0 adds count sailors, each from the previous one's bytes: female with a d100
// of 90 or more, level the captain's / 3 (0: 1), "CREW %d" of his place among the kept, char_roll
// on rng, written. TEMP.CRW back from its start; DEFAULT.CRW "w" (9Eh) gets the word survivors +
// count (16-bit) and that many records from TEMP.CRW; both closed, TEMP.CRW removed; party's
// sailor_count the new count, written to DEFAULT.PTY. ITEMS.ITM opened "r" (C2h) and CREW.PIM "w"
// rewritten with 16 item blocks for each sailor (none for a count of 0 or less); then party's
// split (tavern_split) on w's ship. A negative count drops the last survivors, and the new count
// may be below 0 (GD:RL-1, GD §13: kept).
// Original: SF3 crew_sailors_change (OVL36:015C)
void crew_sailors_change(World *w, PARTY *party, int16_t count, BorlandRand *rng)
{
    SJ_TRACE_FN();
    FILEOBJ *crw = file_open(str_tavern_default_crw, str_tavern_mode_r);
    if (crw == NULL) {
        error_exit(ERROR_CRW_READ);
    }
    FILEOBJ *temp = file_open(str_tavern_temp_crw, str_tavern_mode_w);
    if (temp == NULL) {
        error_exit(ERROR_TEMP);
    }
    // [DR-1.0.1 #281] GD:PD-68, TA-1.0.1.9 §4.3, §4.9, AD-9, AD-10 (CP_281 F-10 (d), C-6): the
    // count word read short is 0 and a record read short ends the walk, space_sailor_room's rule,
    // so that the room and the survivors agree; the original kept the buffer's earlier bytes there.
    uint8_t rec[CHARACTER_SIZE];
    memset(rec, 0, sizeof rec);
    uint8_t word[2] = {0, 0};
    int16_t old_count = 0;
    if (file_read(crw, word, sizeof word) == sizeof word) {
        old_count = tavern_word(word);
    }
    // [DR-1.0.1 #281] GD:PD-44, TA-1.0.1.9 §4.9, AD-8 (CP_281 D-5): each survivor's old place.
    int16_t *places = old_count > 0 ? tavern_keep_alloc((size_t)old_count * sizeof *places) : NULL;
    int16_t survivors = 0;
    for (int16_t i = 0; i < old_count; i++) {
        if (file_read(crw, rec, CHARACTER_SIZE) != CHARACTER_SIZE) {
            break;
        }
        if (tavern_word(rec + REC_HP) > HP_DEAD) {
            places[survivors] = i; // [DR-1.0.1 #281] GD:PD-44
            survivors++;
            if (file_write(temp, rec, CHARACTER_SIZE) != CHARACTER_SIZE) {
                error_exit(ERROR_TEMP_WRITE);
            }
        }
    }
    file_close(crw);
    CHARACTER ch;
    world_character_read(rec, &ch);
    monster_read(0, &ch);
    ch.level = 1;
    ch.icon = SAILOR_ICON;
    if (count > 0) {
        for (int16_t i = 0; i < count; i++) {
            ch.gender = TAVERN_ROLL(rng, D100) >= FEMALE_D100 ? 1 : 0;
            ch.level = (uint8_t)(party->crew[0].level / SAILOR_LEVEL_DIV);
            if (ch.level == 0) {
                ch.level = 1;
            }
            snprintf(ch.name, sizeof ch.name, str_tavern_crew_fmt,
                     (int)tavern_s16((uint32_t)(uint16_t)i + (uint16_t)survivors));
            char_roll(&ch, rng);
            world_character_write(&ch, rec);
            (void)file_write(temp, rec, CHARACTER_SIZE);
        }
    }
    (void)file_flush(temp);
    (void)file_seek(temp, 0, 0);
    crw = file_open(str_tavern_default_crw, str_tavern_mode_w);
    if (crw == NULL) {
        error_exit(ERROR_CRW_WRITE);
    }
    int16_t sailors = tavern_s16((uint32_t)(uint16_t)survivors + (uint16_t)count);
    word[0] = (uint8_t)(uint16_t)sailors;
    word[1] = (uint8_t)((uint16_t)sailors >> 8);
    (void)file_write(crw, word, sizeof word);
    // [DR-1.0.1 #281] GD:PD-44 (CP_281 D-5): each new sailor's 16 item ids from his record.
    int16_t *ids = count > 0 ? tavern_keep_alloc((size_t)count * CREW_ITEMS * sizeof *ids) : NULL;
    for (int16_t i = 0; i < sailors; i++) {
        (void)file_read(temp, rec, CHARACTER_SIZE);
        (void)file_write(crw, rec, CHARACTER_SIZE);
        int16_t fresh = (int16_t)(i - survivors); // [DR-1.0.1 #281] GD:PD-44
        if (ids != NULL && fresh >= 0 && fresh < count) {
            for (int j = 0; j < CREW_ITEMS; j++) {
                ids[(size_t)fresh * CREW_ITEMS + (size_t)j] =
                    tavern_word(rec + REC_ITEM_IDS + 2 * j);
            }
        }
    }
    file_close(temp);
    file_close(crw);
    (void)files_unlink(str_tavern_temp_crw);
    party->sailor_count = sailors;
    party_write(party, str_tavern_default_pty);
    FILEOBJ *items = file_open(str_tavern_items_itm, str_tavern_mode_r);
    if (items == NULL) {
        error_exit(ERROR_ITEMS);
    }
    // [DR-1.0.1 #281] GD:PD-44, TA-1.0.1.9 §4.9, AD-8 (CP_281 D-5): the kept sailors' blocks from
    // the old CREW.PIM at their old places (missing: zeros; a block read short: zeros), before the
    // file is emptied; the original gave every sailor the items the buffer's last record names.
    int16_t kept = survivors < sailors ? survivors : sailors;
    if (kept < 0) {
        kept = 0;
    }
    uint8_t *blocks = tavern_keep_alloc((size_t)kept * CREW_BLOCKS);
    if (kept > 0) {
        FILEOBJ *old = file_open(str_tavern_crew_pim, str_tavern_mode_r);
        for (int16_t i = 0; i < kept; i++) {
            uint8_t *b = blocks + (size_t)i * CREW_BLOCKS;
            (void)file_seek(old, (int32_t)places[i] * CREW_BLOCKS, 0);
            for (int j = 0; j < CREW_ITEMS; j++) {
                uint8_t *blk = b + (size_t)j * ITEM_SIZE;
                if (old == NULL || file_read(old, blk, ITEM_SIZE) != ITEM_SIZE) {
                    memset(blk, 0, ITEM_SIZE);
                }
            }
        }
        file_close(old);
    }
    FILEOBJ *pim = file_open(str_tavern_crew_pim, str_tavern_mode_w);
    // [DR-1.0.1 #281] TA-1.0.1.9 AD-10, C8:AD-17 (a) (CP_281 F-10 (a)): the original wrote through
    // the open's NULL unchecked; the shipped game always creates the file.
    if (pim == NULL) {
        proc_fatal(FATAL_PORT, 0, "crew_sailors_change");
    }
    for (int16_t i = 0; i < party->sailor_count; i++) {
        if (i < kept) { // [DR-1.0.1 #281] GD:PD-44
            (void)file_write(pim, blocks + (size_t)i * CREW_BLOCKS, CREW_BLOCKS);
            continue;
        }
        const int16_t *own = ids + (size_t)(i - survivors) * CREW_ITEMS;
        for (int j = 0; j < CREW_ITEMS; j++) {
            tavern_item_block(items, pim, own[j]);
        }
    }
    file_close(pim);
    file_close(items);
    mem_free(blocks, NULL);
    mem_free(ids, NULL);
    mem_free(places, NULL);
    tavern_split(w, party, sailors);
}

// ---------------------------------------------------------------------------- the recruits

// TA-1.0.1.9 §4.9, §4.11 (a rule function on party; CP_281 D-4, F-5): base plus the captain's
// prestige's band (signed byte): below 0 -50, to 18 0, to 38 +20, to 58 +50, to 78 +100, from 79
// +200 (16-bit); below 5 gives 5. Reads only party's captain's prestige.
// Original: SF3 recruit_chance (OVL36:05F3)
int16_t recruit_chance(PARTY *party, int16_t base)
{
    SJ_TRACE_FN();
    int8_t prestige = party->crew[0].prestige;
    int32_t bonus = 0;
    if (prestige < 0) {
        bonus = CHANCE_LOW;
    } else if (prestige < PRESTIGE_1) {
        bonus = 0;
    } else if (prestige < PRESTIGE_2) {
        bonus = BONUS_1;
    } else if (prestige < PRESTIGE_3) {
        bonus = BONUS_2;
    } else if (prestige < PRESTIGE_4) {
        bonus = BONUS_3;
    } else {
        bonus = BONUS_4;
    }
    int16_t chance = tavern_s16((uint32_t)(uint16_t)base + (uint32_t)bonus);
    return chance < CHANCE_MIN ? CHANCE_MIN : chance;
}

// The offers' state: a hire made, no offer of either kind yet, the HOW MANY box's ESC value.
typedef struct TavernHire {
    bool hired;
    bool no_offer;
    int16_t esc;
} TavernHire;

// F-6: an officer. Ten living (the captain and slots 1-9 above -10) draw nothing. Else a d100 below
// recruit_chance(officers): officers above 10 (unsigned) less 10, an offer; the first dead slot's
// record copied with ac_bonus 0, the slot's name by the captain's gender (0 the male table), his
// gender, the slot's class and icon, no item ids, level 2 + (L x r) / 8000h with L the captain's
// level - 2 within 2-9; char_roll; the dead's alignment again; "A %d LEVEL %s OFFERS TO JOIN YOUR
// CREW."; yes: hired, the record into the slot with id slot + 1, avg_level (avg + level) / 2,
// DEFAULT.PTY, the slot's 16 DEFAULT.PIM blocks from ITEMS.ITM (error_exit(18Ah), (18Eh)), the ESC
// value 16 (the original's DI after the loop: TA:§4.1), crew_hp[slot] its hit points.
static void tavern_officer(TavernHire *h)
{
    PARTY *p = &g_party;
    ROL *l = &g_sf3.port_ledger;
    int living = 1;
    for (int slot = 1; slot < OFFICERS; slot++) {
        if (p->crew[slot].hp > HP_DEAD) {
            living++;
        }
    }
    if (living >= OFFICERS) {
        return;
    }
    int16_t chance = recruit_chance(p, l->officers);
    if (!(TAVERN_ROLL(&g_rand, D100) < chance)) {
        return;
    }
    if (l->officers > LEDGER_STEP) {
        l->officers = (uint8_t)(l->officers - LEDGER_STEP);
    }
    h->no_offer = false;
    int slot = 1;
    while (slot < OFFICERS && p->crew[slot].hp > HP_DEAD) {
        slot++;
    }
    const CHARACTER *capt = &p->crew[0];
    CHARACTER rec = p->crew[slot];
    rec.ac_bonus = 0;
    const char *name =
        capt->gender == 0 ? g_recruit_names_male[slot] : g_recruit_names_female[slot];
    memcpy(rec.name, name, strlen(name) + 1);
    rec.gender = capt->gender;
    rec.class_bits = g_recruit_class_bits[slot];
    rec.icon = g_recruit_icons[slot];
    memset(rec.item_ids, 0, sizeof rec.item_ids);
    int16_t span = (int16_t)(capt->level - RECRUIT_LEVEL_DROP);
    if (span > RECRUIT_L_MAX) {
        span = RECRUIT_L_MAX;
    }
    if (span < RECRUIT_L_MIN) {
        span = RECRUIT_L_MIN;
    }
    rec.level = (uint8_t)(TAVERN_ROLL(&g_rand, span) + RECRUIT_LEVEL_BASE);
    char_roll(&rec, &g_rand);
    rec.alignment = p->crew[slot].alignment;
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_recruit_offer_fmt, (int)rec.level,
             class_name(rec.class_bits));
    if (gui_confirm_box(g_sprintf_buf, COLOR_BOX) == 0) {
        return;
    }
    h->hired = true;
    p->crew[slot] = rec;
    p->crew[slot].id = (int16_t)(slot + 1);
    p->avg_level = (uint8_t)(((unsigned)p->avg_level + rec.level) / 2u);
    party_write(p, str_tavern_default_pty);
    FILEOBJ *items = file_open(str_tavern_items_itm, str_tavern_mode_r);
    if (items == NULL) {
        error_exit(ERROR_OFFICER_ITEMS);
    }
    FILEOBJ *pim = file_open(str_tavern_default_pim, str_tavern_mode_r);
    if (pim == NULL) {
        error_exit(ERROR_OFFICER_PIM);
    }
    (void)file_seek(pim, (int32_t)slot * CREW_BLOCKS, 0);
    for (int j = 0; j < CREW_ITEMS; j++) {
        tavern_item_block(items, pim, p->crew[slot].item_ids[j]);
    }
    file_close(pim);
    file_close(items);
    // [DR-1.0.1 #281] GD:RL-5, TA-1.0.1.9 §4.1, AD-5 (CP_281 D-6, C-2): the HOW MANY box's ESC
    // value is the original's DI, which the 16 blocks' loop leaves at 16.
    h->esc = ESC_AFTER_OFFICER;
    g_world.game.crew_hp[slot] = p->crew[slot].hp;
}

// F-7: the sailors. crew_alive above 115, or above crew_max x 3 / 2: "YOUR SHIP CAN NOT HOLD MORE
// CREW.". Else a d100 below recruit_chance(sailors): n = dice_roll(sailor_dice) with the bonus 0
// (a copy: the ledger's byte as it was), doubled (16-bit) for a chance above 150; crew_alive + n at
// most 117 and at most crew_max x 3 / 2: an offer, "%d SAILORS OFFER TO JOIN YOUR CREW.", sailors
// above 10 (unsigned) less 10, the confirm; yes: the prefill "%d" of n, the gold / 4 (signed,
// truncating) g4, "HOW MANY DO YOU HIRE (MAX %d)" and the input box (length 6) with h's ESC value;
// OK: k, atol's low word, with (int32) k at most g4, above 0 and at most n hires k by
// crew_sailors_change (nothing paid) and zeroes sailors.
static void tavern_sailors(TavernHire *h)
{
    PARTY *p = &g_party;
    ROL *l = &g_sf3.port_ledger;
    const SHIP *ship = &g_world.game.ship;
    int16_t cap = (int16_t)((ship->crew_max * 3) / 2);
    if (p->crew_alive > ALIVE_MAX || cap < p->crew_alive) {
        gui_message_box(str_no_more_crew, COLOR_BOX, 0, 0);
        return;
    }
    int16_t chance = recruit_chance(p, l->sailors);
    if (!(TAVERN_ROLL(&g_rand, D100) < chance)) {
        return;
    }
    DICE dice = l->sailor_dice;
    dice.bonus = 0;
    int16_t n = dice_roll(&g_rand, &dice);
    if (chance > CHANCE_DOUBLE) {
        n = tavern_s16((uint32_t)(uint16_t)n * 2u);
    }
    int16_t total = tavern_s16((uint32_t)(uint16_t)p->crew_alive + (uint16_t)n);
    if (total > ALIVE_JOIN_MAX || cap < total) {
        return;
    }
    h->no_offer = false;
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_sailors_offer_fmt, (int)n);
    if (l->sailors > LEDGER_STEP) {
        l->sailors = (uint8_t)(l->sailors - LEDGER_STEP);
    }
    if (gui_confirm_box(g_sprintf_buf, COLOR_BOX) == 0) {
        return;
    }
    char prefill[PREFILL];
    snprintf(prefill, sizeof prefill, str_tavern_count_fmt, (int)n);
    int32_t g4 = p->crew[0].gold / GOLD_DIV;
    int32_t most = (int32_t)n < g4 ? (int32_t)n : g4;
    // [DR-1.0.1 #281] GD:PD-68, TA-1.0.1.9 §4.9, AD-9 (CP_281 D-6): the room under 110 sailors,
    // read after the yes, also caps MAX and the typed number; the original's limits were n and g4
    // alone.
    int16_t room = space_sailor_room();
    if ((int32_t)room < most) {
        most = room;
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_hire_how_many_fmt,
             (int)tavern_s16((uint32_t)most));
    if (gui_input_box(prefill, COLOR_BOX, g_sprintf_buf, HIRE_LEN, h->esc) == 0) {
        return;
    }
    int16_t k = tavern_s16((uint32_t)atol(prefill));
    if ((int32_t)k <= g4 && k > 0 && k <= n && k <= room) { // [DR-1.0.1 #281] GD:PD-68: the room
        h->hired = true;
        crew_sailors_change(&g_world, p, k, &g_rand);
        l->sailors = 0;
    }
}

// TA-1.0.1.9 §4.1, §4.9 (CP_281 D-6, F-6 to F-8): an officer's offer (tavern_officer), then the
// sailors' (tavern_sailors). After a hire of either kind: ship_speed_update with penalty 0 (EASY:
// speed at least 8, signed), ship_crew_update with penalty 0 (EASY: maneuver 0) and
// reverse_speed_max the speed up to 2 (signed). Else no offer of either kind (the full ship's box
// is none) shows "YOU GET NO OFFERS.". esc_result is the HOW MANY box's ESC value, tavern_action's
// number, or 16 after an accepted officer (AD-5). GD:PD-68 holds the hire to the room under 110
// sailors (AD-9). It pushes no save-under record (AD-12).
// Original: SF3 tavern_recruit (OVL36:0642)
void tavern_recruit(int16_t esc_result)
{
    SJ_TRACE_FN();
    TavernHire h = {false, true, esc_result};
    tavern_officer(&h);
    tavern_sailors(&h);
    if (h.hired) {
        SHIP *ship = &g_world.game.ship;
        ship_speed_update(&g_party, ship, 0, &g_rand);
        if (g_prefs.difficulty == 0 && tavern_s8(ship->speed) < EASY_SPEED) {
            ship->speed = EASY_SPEED;
        }
        ship_crew_update(&g_world, &g_party, ship, 0);
        if (g_prefs.difficulty == 0) {
            ship->maneuver = 0;
        }
        int8_t speed = tavern_s8(ship->speed);
        g_world.dgroup.reverse_speed_max = (int16_t)(speed > REVERSE_MAX ? REVERSE_MAX : speed);
        return;
    }
    if (h.no_offer) {
        gui_message_box(str_no_offers, COLOR_BOX, 0, 0);
    }
}

// ---------------------------------------------------------------------------- the buttons

// F-9: a rumour into buf: the record's pick, a d100 below 70 the true file, else the false, read
// from the tavern's own; shown a page at a time.
static void tavern_rumour(char *buf, int16_t number)
{
    int16_t index = tavern_rumor_pick_index(&g_world, &g_rand);
    int16_t is_true = TAVERN_ROLL(&g_rand, D100) < RUMOR_TRUE ? 1 : 0;
    tavern_rumor_read(is_true, index, buf, number);
    gui_message_paged(buf, COLOR_BOX, 0, 0);
}

// F-9: the ledger's rumours spent: above 20 (unsigned) less 20, else 0.
static void tavern_rumors_spent(ROL *l)
{
    l->rumors = l->rumors > RUMORS_STEP ? (uint8_t)(l->rumors - RUMORS_STEP) : 0;
}

// TA-1.0.1.9 §4.9 (CP_281 D-7, F-9): action 1 LISTEN FOR RUMOURS: a d100 below the ledger's rumors
// gives a rumour (tavern_rumour), else "YOU HEAR NOTHING OF INTEREST."; the rumours spent either
// way. 2 INQUIRE ABOUT WORK: mission_offer(0). 3 LOOK FOR NEW RECRUITS: tavern_recruit(number). 4
// BUY A DRINK: "BUY AN ALE? (1GP)"; yes: no gold (32-bit 0) "YOU ARE FLAT BROKE.", else gold - 1
// and "YOU BUY A NICE ALE.". 5 BUY A ROUND OF DRINKS: the price 20 + r x 30 / 8000h, "BUY A
// ROUND? (%ldGP)"; yes: gold below it (signed 32) "YOU CANNOT AFFORD TO BUY A ROUND.", else paid,
// rumors and sailors each + 10 below 100 (unsigned), "YOU BUY A ROUND OF DRINKS." and with a d100
// below 20 a rumour and the rumours spent. Any other action (action - 1 above 4 unsigned) nothing.
// The rumour's buffer is the original's 258 bytes, zeroed first (AD-10, CP_281 F-10 (d)): an index
// of 80 or more, which no shipped save forms, reads past the file's records. No save-under record
// is pushed (AD-12).
// Original: SF3 tavern_action (OVL36:0C75)
void tavern_action(int16_t action, int16_t number)
{
    SJ_TRACE_FN();
    char buf[RUMOR_BUF];
    memset(buf, 0, sizeof buf);
    ROL *l = &g_sf3.port_ledger;
    CHARACTER *capt = &g_party.crew[0];
    switch (action) {
    case ACTION_RUMOR:
        if (TAVERN_ROLL(&g_rand, D100) < (int16_t)l->rumors) {
            tavern_rumour(buf, number);
        } else {
            gui_message_box(str_hear_nothing, COLOR_BOX, 0, 0);
        }
        tavern_rumors_spent(l);
        return;
    case ACTION_WORK:
        mission_offer(0);
        return;
    case ACTION_RECRUIT:
        tavern_recruit(number);
        return;
    case ACTION_ALE:
        if (gui_confirm_box(str_buy_ale, COLOR_BOX) == 0) {
            return;
        }
        if (capt->gold == 0) {
            gui_message_box(str_flat_broke, COLOR_BOX, 0, 0);
            return;
        }
        capt->gold = tavern_s32((uint32_t)capt->gold - 1u);
        gui_message_box(str_nice_ale, COLOR_BOX, 0, 0);
        return;
    case ACTION_ROUND: {
        int32_t price = (int32_t)TAVERN_ROLL(&g_rand, ROUND_SPAN) + ROUND_BASE;
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_buy_round_fmt, (long)price);
        if (gui_confirm_box(g_sprintf_buf, COLOR_BOX) == 0) {
            return;
        }
        if (capt->gold < price) {
            gui_message_box(str_cannot_afford_round, COLOR_BOX, 0, 0);
            return;
        }
        capt->gold = tavern_s32((uint32_t)capt->gold - (uint32_t)price);
        if (l->rumors < LEDGER_TOP) {
            l->rumors = (uint8_t)(l->rumors + LEDGER_STEP);
        }
        if (l->sailors < LEDGER_TOP) {
            l->sailors = (uint8_t)(l->sailors + LEDGER_STEP);
        }
        gui_message_box(str_round_bought, COLOR_BOX, 0, 0);
        if (TAVERN_ROLL(&g_rand, D100) < ROUND_RUMOR) {
            tavern_rumour(buf, number);
            tavern_rumors_spent(l);
        }
        return;
    }
    default:
        return;
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
