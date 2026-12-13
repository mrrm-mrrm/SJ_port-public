// [DR-1.0.1 #282] [DR-1.0.1 #283] game/space: OVL35, the missions (TA-1.0.1.9 §2, §4.1, §4.2,
// §4.10, §4.11, §12 seams 1 and 3, AD-1, AD-4, AD-10, AD-12; GD-1.0.1 RL-1, RL-4, RL-8, PD-55,
// AC-32, §13; IP-1.0.1.9 T-6.2, T-6.3; coding plans CP_282 D-2 to D-7, CP_283 D-1 to D-8): the
// mission texts, story_load_text, mission_text_build, scroll_text_page and mission_text_show
// (T-6.2), and the offer and the reward, mission_offer, mission_reward_compute, sys_travel_days,
// mission_planet_pick, story_read_tags and story_tag_value (T-6.3), with the tables and the strings
// only they read (TA-1.0.1.9 §4.2). story_load_text and mission_text_build are rule functions on
// w, mission_planet_pick on w and rng, mission_reward_compute on w, party and rng; sys_travel_days,
// story_read_tags and story_tag_value take nothing more (§4.11); scroll_text_page,
// mission_text_show and mission_offer read g_world, g_party, g_sf3 and g_rand (§12 seam 3).
// GD:RL-1, §13 (kept): ~PLANET~ and ~PLANETB~ name planet2, the character a forced break loses,
// More's label block that gui_controls_free leaves (CP_282 F-5), the marks every offer clears, the
// delivery's leg measured from the pick-up planet, the chance in a byte, the job a refusal costs,
// the port mission's kind flag 20h from a tag nothing sets; byte_bits_string, which nothing calls,
// is not ported. GD:PD-55: a ship mission stores its drawn planet (CP_283 F-7). SJ_decomp
// src/sf3/OVL35.c and SF3's disassembly (linear 771A0-785D3; the jump tables at OVL35:0E92, 0E9E
// and 1434); docs/game/sf3-missions.md "Offering a mission", "The reward", "The text", "Story
// entries", "Quirks"; docs/formats/LIB.md. None pushes a save-under record (AD-12; CP_282 F-7,
// CP_283 F-9): button_panel_redraw at mission_text_show's entry leaves the save-under off, so the
// scroll and its text only mark; the offer's boxes keep their own.
#include "game/space/space.h"
#include "space_internal.h"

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

// OVL35's text strings under their original names with their DGROUP offsets (SF3.bin; CP_282 C-2,
// CP_283 C-2): this file is their only reader.
SPACE_STRING(str_mem_stryb_t, 8, "stryb t");                      /* 4839 */
SPACE_STRING(str_story_lib, 10, "story.lib");                     /* 4841 */
SPACE_STRING(str_story_mode_r, 2, "r");                           /* 484B */
SPACE_STRING(str_story_ld_fmt, 4, "%ld");                         /* 484D */
SPACE_STRING(str_mission_port_umberguard, 11, "UMBERGUARD");      /* 4851 */
SPACE_STRING(str_mission_port_hisssta, 8, "HISSSTA");             /* 485C */
SPACE_STRING(str_mission_port_athenar, 8, "ATHENAR");             /* 4864 */
SPACE_STRING(str_mission_port_waterdeep, 10, "WATERDEEP");        /* 486C */
SPACE_STRING(str_mission_port_mingabwe, 9, "MINGABWE");           /* 4876 */
SPACE_STRING(str_mission_port_cliveden, 12, "CLIVE'S DEN");       /* 487F */
SPACE_STRING(str_mission_port_spindle, 12, "THE SPINDLE");        /* 488B */
SPACE_STRING(str_mission_will_be_paid, 19, " YOU WILL BE PAID "); /* 4897 */
SPACE_STRING(str_mission_paid_on_completion_fmt, 43,
             "%ld GP UPON COMPLETION OF THIS MISSION AT "); /* 48AA */
SPACE_STRING(str_mission_on, 5, " ON ");                    /* 48D5 */
SPACE_STRING(str_mission_period, 2, ".");                   /* 48DA */
SPACE_STRING(str_scroll_msh, 7, "scroll");                  /* 48DC */
SPACE_STRING(str_mem_story, 6, "story");                    /* 48E3 */
SPACE_STRING(str_scroll_more, 6, "^More");                  /* 48E9 */
// [DR-1.0.1 #283] T-6.3's three (CP_283 C-2).
SPACE_STRING(str_cancel_current_job, 40, "DO YOU WISH TO CANCEL YOUR CURRENT JOB?"); /* 48EF */
SPACE_STRING(str_no_jobs_available, 19, "NO JOBS AVAILABLE.");                       /* 4917 */
SPACE_STRING(str_accept_mission, 32, "DO YOU WISH TO ACCEPT THIS JOB?");             /* 492A */

// The tables (TA-1.0.1.9 §4.2; CP_282 C-2). The pay port's names by planet x 2 + port: the nine
// without a port of their own point at str_mem_stryb_t's NUL in the original, the empty name here
// (sf3_jobs.c's pattern). The scroll's line indents: 11 of the 12 are read.
enum { MISSION_PORT_NAMES = 16, SCROLL_LINES = 11, SCROLL_INDENTS = 12 };
static const char *const g_mission_port_names[MISSION_PORT_NAMES] = {str_mission_port_umberguard,
                                                                     "",
                                                                     str_mission_port_hisssta,
                                                                     str_mission_port_athenar,
                                                                     str_mission_port_waterdeep,
                                                                     "",
                                                                     "",
                                                                     "",
                                                                     "",
                                                                     "",
                                                                     str_mission_port_mingabwe,
                                                                     "",
                                                                     str_mission_port_cliveden,
                                                                     "",
                                                                     str_mission_port_spindle,
                                                                     ""}; /* 47E0 */
static const uint8_t g_scroll_line_indents[SCROLL_INDENTS] = {0x0A, 3,    1,    0,    4,    0x0A,
                                                              0x0E, 0x12, 0x13, 0x14, 0x15, 0x14};
/* 4820 */

// The constants (CP_282 F-1 to F-8): the story block's size and its two error codes, the library's
// table entry; the scroll's place, its error code and the story block's; More's id, group,
// rectangle, hotkey and flags (hidden, GUI_HIDDEN being gui.c's); the text's colour, the line's
// width, the back-up's steps, the insets and the row; the World's planets; the keys the scroll
// reads.
enum {
    STORY_BLOCK = 0x708,
    ERR_STORY_BLOCK = 0x139,
    ERR_STORY_LIB = 0x13F,
    LIB_ENTRY = 4,
    SCROLL_X = 0xB0,
    SCROLL_Y = 0x17,
    ERR_SCROLL = 0x24B,
    ERR_STORY = 0x251,
    MORE_ID = 0x14,
    MORE_GROUP = 100,
    MORE_X = 0xC0,
    MORE_DY = 0x5D,
    MORE_W = 100,
    MORE_H = 0x0E,
    MORE_KEY = 0x4D,
    MORE_FLAGS = 0x80,
    TEXT_COLOR = 0x2F,
    LINE_WIDTH = 0x68,
    BACKUP_STEPS = 16,
    TEXT_DX = 6,
    TEXT_DY = 4,
    LINE_DY = 8,
    WORLD_PLANETS = 8,
    PLANET_NAME = sizeof g_world.dgroup.planets[0].name,
    TAG_KIND = 0,
    TAG_PLANET = 6,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4
};

_Static_assert(sizeof g_world.dgroup.planets / sizeof g_world.dgroup.planets[0] == WORLD_PLANETS,
               "the World's 8 planets");
_Static_assert(sizeof g_world.dgroup.planets[0].name == 20, "a planet's 20-byte name");
_Static_assert(offsetof(MISSION, story) == 0x66, "+1332: the story");
_Static_assert(sizeof g_sprintf_buf == 256, "g_sprintf_buf's 256 bytes");

// [DR-1.0.1 #283] T-6.3's tables (TA-1.0.1.9 §4.2; CP_283 C-2): the ship missions' rewards by ship
// type, the planets' rewards, the five planets a pick draws from and each planet's ports.
enum { SHIP_TYPES = 12, PICK_PLANETS = 5 };
static const int32_t g_mission_ship_rewards[SHIP_TYPES] = {
    3500, 4000, 7000, 5000, 1500, 8000, 20000, 5000, 3000, 1500, 0, 1500}; /* 4790 */
static const int32_t g_mission_planet_rewards[WORLD_PLANETS] = {600, 500, 700, 0,
                                                                0,   800, 900, 0};     /* 47C0 */
static const uint8_t g_mission_planets[PICK_PLANETS] = {0, 1, 2, 5, 6};                /* 482C */
static const uint8_t g_mission_planet_ports[WORLD_PLANETS] = {1, 2, 1, 0, 0, 1, 1, 0}; /* 4831 */

// [DR-1.0.1 #283] T-6.3's constants (CP_283 F-1 to F-8, D-1): the tags' error code, window and
// value; the offer's unpack sizes, the boxes' colour, the reward's floors, the port fee, the pay
// per day, the delivery's fee; the travel's shift, divisor (1 / 26.67) and hours; the chance's
// prestige divisor, base, span and the difficulty's two bytes; a reward per chance point; the
// draws' spans (the ship kind in mode 2 and otherwise, a ship type); the 36 story entries; the
// "none" byte (FFh); the hall's mode 2; the mission's flags (a port mission, the leg set, a
// delivery, the ship kind's first and the port mission's planet); the stream's range; the letters
// and types the tags read.
enum {
    ERR_STORY_TAGS = 0x2DD,
    TAGS_READ = 250,
    TAG_VALUE = 10,
    OFFER_UNPACK = 22000,
    UNPACK_AFTER = 14000,
    BOX_COLOR = 0x20,
    REWARD_MIN = 1000,
    TAG_REWARD_MIN = 2000,
    PORT_FEE = 500,
    DAY_PAY = 100,
    DELIVERY_FEE = 0x8CA,
    TRAVEL_SHIFT = 12,
    HOURS = 24,
    PRESTIGE_DIV = 3,
    CHANCE_BASE = 0x0A,
    CHANCE_SPAN = 30,
    CHANCE_EASY = 0xF6,
    CHANCE_HARD = 0x0A,
    CHANCE_PAY = 50,
    KIND_SPAN_MODE2 = 3,
    KIND_SPAN = 4,
    SHIP_SPAN = 8,
    MISSIONS = 36,
    NONE = 0xFF,
    MODE_HALL_SHIP = 2,
    FLAG_PORT = 0x01,
    FLAG_LEG = 0x02,
    FLAG_DELIVERY = 0x04,
    FLAG_KIND0 = 0x10,
    FLAG_KIND1 = 0x20,
    FLAG_KIND2 = 0x40,
    FLAG_PLANET = 0x80,
    RAND_RANGE = 0x8000,
    LETTER_BASE = 'N',
    TYPE_PORT = 0,
    TYPE_DELIVERY = 1,
    TYPE_SHIP_FIRST = 2,
    TYPE_SHIP_LAST = 5,
    TAG_SET = 7
};
// The travel's divisor, 1AAABh (CP_283 F-1).
static const int32_t TRAVEL_DIV = 0x1AAAB;

_Static_assert(offsetof(MISSION, chance) + 1 == 0x96, "the original's 96h-byte mission");
_Static_assert(sizeof((MISSION *)NULL)->done == MISSIONS, "+1334: the 36 marks");

// A word as the original's signed value, without an implementation-defined conversion; v + d in 16
// bits, as the original's coordinates.
static int16_t mission_s16(uint32_t v)
{
    uint16_t w = (uint16_t)v;
    return w < 0x8000u ? (int16_t)w : (int16_t)(w - 0x10000L);
}
static int16_t mission_at(int16_t v, int32_t d) { return mission_s16((uint32_t)((int32_t)v + d)); }

// [DR-1.0.1 #283] CP_283 D-1: a byte and a long as the original's signed values; a + b, a - b and
// a x b in 32 bits, as add/adc, sub/sbb and LXMUL@ wrap; a / b as Borland's LDIV@, truncating;
// LXLSH@ by 12. No divisor is 0 (F-8 (f)).
static int8_t mission_s8(uint8_t v)
{
    return v < 0x80u ? (int8_t)v : (int8_t)(-(int)(uint8_t)~v - 1);
}
static int32_t mission_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }
static int32_t mission_add(int32_t a, int32_t b) { return mission_s32((uint32_t)a + (uint32_t)b); }
static int32_t mission_sub(int32_t a, int32_t b) { return mission_s32((uint32_t)a - (uint32_t)b); }
static int32_t mission_mul(int32_t a, int32_t b) { return mission_s32((uint32_t)a * (uint32_t)b); }
static int32_t mission_ldiv(int32_t a, int32_t b)
{
    return mission_s32((uint32_t)(uint64_t)((int64_t)a / (int64_t)b));
}
static int32_t mission_shl12(int32_t v) { return mission_s32((uint32_t)v << TRAVEL_SHIFT); }

// rng's next draw scaled by span (r x span / 8000h, LXMUL@ and LDIV@ truncating). A macro, so that
// a trace build records the draw under the ported function's name (sf3_jobs.c's JOBS_DRAW).
#define MISSION_DRAW(rng, span) ((int16_t)((int32_t)brand_rand(rng) * (span) / RAND_RANGE))

// ----------------------------------------------------------------------------- the story's text

// CP_282 F-8 (c), D-1: the story block's byte at i; a read at index 1,800 or past, past "stryb t",
// is FATAL_PORT "story_load_text" (the @ scan's step past a 1,799-byte text without '@', a tag's
// scan without its closing '~' through the zeroed rest).
static char story_at(const char *block, size_t i)
{
    if (i >= STORY_BLOCK) {
        proc_fatal(FATAL_PORT, 0, "story_load_text");
    }
    return block[i];
}

// CP_282 F-8 (c), D-1: c into dst at i; dst is a zeroed 1,800-byte block (mission_text_show's), so
// a write at index 1,800 or past is FATAL_PORT "story_load_text".
static void story_put(char *dst, size_t i, char c)
{
    if (i >= STORY_BLOCK) {
        proc_fatal(FATAL_PORT, 0, "story_load_text");
    }
    dst[i] = c;
}

// CP_282 F-8 (d): a planet's 20-byte name copied NUL-ended at 20 into out (21 bytes), where the
// original's strcpy read on into the next field (sf3_menus.c's planet name).
static void mission_planet_name(const World *w, uint8_t planet, char out[PLANET_NAME + 1])
{
    memcpy(out, w->dgroup.planets[planet].name, PLANET_NAME);
    out[PLANET_NAME] = '\0';
}

// TA-1.0.1.9 §4.10, §4.11 (a rule function on w; CP_282 D-2; F-1, F-8 (c), (d)): story entry
// mission->story (the parameter's) of STORY.LIB into dst, a zeroed 1,800-byte block. A zeroed
// "stryb t" block of 1,800 bytes (NULL: error_exit(139h)); "story.lib" opened "r" (NULL:
// error_exit(13Fh), behind C2's FATAL_FILE for a manifest name); the table entry at story x 4
// (32-bit) gives the offset (4 bytes), the offset the length (2 bytes, signed), then that many
// bytes; the file closed, the block's byte at the length 0. LF becomes a space up to the first NUL;
// the body starts one past the first '@' or NUL. Until a NUL: a '~' opens a tag copied into
// g_sprintf_buf up to the next '~' (not stopping at a NUL), NUL-ended; a first byte 'R' gives "%ld"
// of w's reward (32-bit); else a 7th byte 'A' (~PLANETA~) w's planet's name, any other w's
// planet2's (~PLANETB~, ~PLANET~, and a tag shorter than 7 by the byte the earlier text left there:
// kept, GD:RL-1, §13), copied NUL-ended at 20 into g_sprintf_buf; the buffer's text into dst, past
// the closing '~'. Any other byte is copied. No terminator is written (the callers' block is
// zeroed); the block freed. FATAL_PORT "story_load_text", none of which the shipped game forms
// (C8:AD-17 (c)), each before its access: a length outside 0-1,799, a read at index 1,800, a tag of
// 256 characters or more, a planet tag's planet above 7, a write at dst index 1,800. The offset and
// the length read short are 0 (F-8 (d)). Reads only STORY.LIB and w's mission and planets; writes
// dst and g_sprintf_buf.
// Original: SF3 story_load_text (OVL35:03B6)
void story_load_text(World *w, char *dst, MISSION *mission)
{
    SJ_TRACE_FN();
    char *block = mem_alloc(str_mem_stryb_t, STORY_BLOCK);
    if (block == NULL) {
        error_exit(ERR_STORY_BLOCK);
    }
    int16_t story = mission->story;
    FILEOBJ *f = file_open(str_story_lib, str_story_mode_r);
    if (f == NULL) {
        error_exit(ERR_STORY_LIB);
    }
    uint8_t off[4] = {0, 0, 0, 0}; // F-8 (d): a short read leaves them 0
    uint8_t len[2] = {0, 0};
    (void)file_seek(f, (int32_t)story * LIB_ENTRY, 0);
    (void)file_read(f, off, sizeof off);
    uint32_t offset =
        (uint32_t)off[0] | (uint32_t)off[1] << 8 | (uint32_t)off[2] << 16 | (uint32_t)off[3] << 24;
    (void)file_seek(f, offset < 0x80000000u ? (int32_t)offset : -(int32_t)~offset - 1, 0);
    (void)file_read(f, len, sizeof len);
    int16_t length = mission_s16((uint32_t)len[0] | (uint32_t)len[1] << 8);
    // F-8 (c): the read and the terminator past "stryb t".
    if (length < 0 || length >= STORY_BLOCK) {
        proc_fatal(FATAL_PORT, 0, "story_load_text");
    }
    (void)file_read(f, block, (uint32_t)length);
    file_close(f);
    block[length] = '\0';
    for (size_t i = 0; block[i] != '\0'; i++) {
        if (block[i] == '\n') {
            block[i] = ' ';
        }
    }
    size_t p = 0;
    while (block[p] != '\0' && block[p] != '@') {
        p++;
    }
    p++;
    size_t d = 0;
    const MISSION *m = &w->game.mission;
    while (story_at(block, p) != '\0') {
        if (block[p] != '~') {
            story_put(dst, d++, block[p++]);
            continue;
        }
        p++;
        size_t q = 0;
        while (story_at(block, p) != '~') {
            // F-8 (c): the tag's NUL past g_sprintf_buf.
            if (q >= sizeof g_sprintf_buf - 1) {
                proc_fatal(FATAL_PORT, 0, "story_load_text");
            }
            g_sprintf_buf[q++] = block[p++];
        }
        g_sprintf_buf[q] = '\0';
        if (g_sprintf_buf[TAG_KIND] == 'R') {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_story_ld_fmt, (long)m->reward);
        } else {
            uint8_t planet = g_sprintf_buf[TAG_PLANET] == 'A' ? (uint8_t)m->planet : m->planet2;
            // F-8 (c): past g_planets.
            if (planet >= WORLD_PLANETS) {
                proc_fatal(FATAL_PORT, 0, "story_load_text");
            }
            char name[PLANET_NAME + 1];
            mission_planet_name(w, planet, name);
            // strcpy's bytes: those past the name's NUL keep the tag's (a later short tag reads
            // them).
            memcpy(g_sprintf_buf, name, strlen(name) + 1);
        }
        for (size_t k = 0; g_sprintf_buf[k] != '\0'; k++) {
            story_put(dst, d++, g_sprintf_buf[k]);
        }
        p++;
    }
    mem_free(block, NULL);
}

// CP_282 F-8 (c), D-1: s appended to dst at *len, dst's NUL at index 1,799 at most; an append past
// the block is FATAL_PORT "mission_text_build" before any byte of it.
static void mission_append(char *dst, size_t *len, const char *s)
{
    size_t n = strlen(s);
    if (*len + n >= STORY_BLOCK) {
        proc_fatal(FATAL_PORT, 0, "mission_text_build");
    }
    memcpy(dst + *len, s, n + 1);
    *len += n;
}

// TA-1.0.1.9 §4.10, §4.11 (a rule function on w; CP_282 D-3; F-2, F-8 (c), (d)): w's mission's
// text in dst, a zeroed 1,800-byte block: dst[0] 0, story_load_text(w, dst, &w's mission), then "
// YOU WILL BE PAID ", "%ld GP UPON COMPLETION OF THIS MISSION AT " of the reward (32-bit, formatted
// in g_sprintf_buf), the pay port's name g_mission_port_names[pay_planet x 2 + pay_port] (both
// zero-extended), " ON ", the pay planet's name (copied NUL-ended at 20) and "."; returns dst.
// FATAL_PORT "mission_text_build", none of which the shipped game forms (C8:AD-17 (c)): no NUL in
// dst's 1,800 bytes before the first append, an append past the block, a port name index above 15
// (a pay planet above 7 always gives one). Reads only STORY.LIB and w's mission and planets.
// Original: SF3 mission_text_build (OVL35:0689)
char *mission_text_build(World *w, char *dst)
{
    SJ_TRACE_FN();
    const MISSION *m = &w->game.mission;
    dst[0] = '\0';
    story_load_text(w, dst, &w->game.mission);
    const char *end = memchr(dst, '\0', STORY_BLOCK);
    // F-8 (c): strcat's scan past the block.
    if (end == NULL) {
        proc_fatal(FATAL_PORT, 0, "mission_text_build");
    }
    size_t len = (size_t)(end - dst);
    mission_append(dst, &len, str_mission_will_be_paid);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_mission_paid_on_completion_fmt,
             (long)m->reward);
    mission_append(dst, &len, g_sprintf_buf);
    unsigned index = (unsigned)m->pay_planet * 2u + m->pay_port;
    // F-8 (c): past the table's copy (and, from a pay planet of 8, past g_planets).
    if (index >= MISSION_PORT_NAMES) {
        proc_fatal(FATAL_PORT, 0, "mission_text_build");
    }
    mission_append(dst, &len, g_mission_port_names[index]);
    mission_append(dst, &len, str_mission_on);
    char name[PLANET_NAME + 1];
    mission_planet_name(w, m->pay_planet, name);
    mission_append(dst, &len, name);
    mission_append(dst, &len, str_mission_period);
    return dst;
}

// ------------------------------------------------------------------------------------ the scroll

// TA-1.0.1.9 §4.10 (CP_282 D-4; F-3, F-8 (c)): scroll drawn at (x, y), the colour 2Fh, then up to
// 11 lines while text is not NULL. A line takes characters while text_width of those before the
// cursor stays under 104 px (each measured with a NUL at the cursor, put back after); at the
// text's NUL it is the last line, else the cursor backs up while not on a space, at most 16 steps
// (k ... k - 16, k - 16 taken whatever it holds: a character there not a space is lost, kept:
// GD:RL-1, §13); the line drawn up to the cursor at (x + 6 + indent[line], y + 4 + 8 x line), the
// sums in 16 bits; the rest starts one past the cursor, NULL after the last line. Returns the rest.
// The text is as it was after the call. FATAL_PORT "scroll_text_page", which no shipped font
// forms (F-9; C8:AD-17 (c)): a back-up below text, the page's first character (R-2; the back-up
// to that character is kept, its line drawn from the line's start).
// Original: SF3 scroll_text_page (OVL35:0784)
char *scroll_text_page(char *text, int16_t x, int16_t y, uint8_t *scroll)
{
    SJ_TRACE_FN();
    msh_draw(scroll, x, y);
    int16_t row = TEXT_DY;
    x = mission_at(x, TEXT_DX);
    gfx_set_color(TEXT_COLOR);
    bool last = false;
    char *const page = text;
    for (int line = 0; line < SCROLL_LINES && text != NULL; line++) {
        char *cur = text;
        char c = *cur;
        *cur = '\0';
        while (text_width(text) < LINE_WIDTH && c != '\0') {
            *cur = c;
            cur++;
            c = *cur;
            *cur = '\0';
        }
        *cur = c;
        if (*cur == '\0') {
            last = true;
        } else {
            for (int steps = BACKUP_STEPS; *cur != ' ' && steps != 0; steps--) {
                // F-8 (c): a back-up below the page's first character, before the block.
                if (cur == page) {
                    proc_fatal(FATAL_PORT, 0, "scroll_text_page");
                }
                cur--;
            }
        }
        c = *cur;
        *cur = '\0';
        text_move_to(mission_at(x, g_scroll_line_indents[line]), mission_at(y, row));
        text_draw(text);
        row = mission_at(row, LINE_DY);
        *cur = c;
        text = last ? NULL : cur + 1;
    }
    return text;
}

// TA-1.0.1.9 §4.10 (CP_282 D-5; F-4 to F-7, F-8 (a)): the mission's text on the scroll. The cursor
// hidden, the panel redrawn; "scroll" loaded (NULL: error_exit(24Bh), behind C2's FATAL_FILE)
// and drawn at (B0h, 17h); a zeroed "story" block of 1,800 bytes (NULL: error_exit(251h)); More,
// gui_button_create(14h, 100, C0h, 74h, 100, 0Eh, 'M', "^More") with its flags 80h (hidden: no
// label drawn, so gui_controls_free leaves its 8-byte label block, kept: F-5) and next NULL,
// drawn, the dispatcher reset with it; mission_text_build(&g_world, block) and its first page at
// (B0h, 17h); presented, the cursor shown. Each tick: the cursor erased; an event's code kept (the
// word is written only on an event, kept across passes, starting at 0: F-6); ESC or a right
// release leaves at once, without the pass's cursor and present; with a code or g_gui_state, the
// dispatch with More's id: a result id 14h shows the next page, or ends the loop when the rest is
// NULL; then the cursor drawn and presented. More is freed, the block, the scroll; the panel
// redrawn, the chain after g_panel_last_button redrawn. The event and the result are zeroed once
// (CP_236 F-8). FATAL_PORT "mission_text_show" for a NULL g_panel_last_button at the close, before
// the read. It pushes no save-under record (AD-12).
// Original: SF3 mission_text_show (OVL35:08C6)
void mission_text_show(void)
{
    SJ_TRACE_FN();
    mouse_hide();
    button_panel_redraw();
    uint8_t *scroll = msh_load(str_scroll_msh);
    if (scroll == NULL) {
        error_exit(ERR_SCROLL);
    }
    msh_draw(scroll, SCROLL_X, SCROLL_Y);
    char *block = mem_alloc(str_mem_story, STORY_BLOCK);
    if (block == NULL) {
        error_exit(ERR_STORY);
    }
    GADGET *more = gui_button_create(MORE_ID, MORE_GROUP, MORE_X, SCROLL_Y + MORE_DY, MORE_W,
                                     MORE_H, MORE_KEY, str_scroll_more);
    more->flags = MORE_FLAGS;
    more->next = NULL;
    gui_draw_controls(more);
    (void)gui_dispatch(more, NULL, NULL, -1);
    (void)mission_text_build(&g_world, block);
    char *rest = scroll_text_page(block, SCROLL_X, SCROLL_Y, scroll);
    drawbuf_present();
    mouse_show();
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t code = 0;
    bool done = false;
    while (!done) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (code == KEY_ESC || ev.type == EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's cursor and present
            }
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(more, &res, &ev, more->id) != 0 &&
            res.id == MORE_ID) {
            if (rest != NULL) {
                rest = scroll_text_page(rest, SCROLL_X, SCROLL_Y, scroll);
            } else {
                done = true;
            }
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    gui_controls_free(more);
    mem_free(block, NULL);
    mem_free_wrapper(scroll, NULL);
    button_panel_redraw();
    // F-8 (a): no panel button, whose next the original read.
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "mission_text_show");
    }
    gui_redraw_buttons(g_panel_last_button->next);
}

// ------------------------------------------------------------------- [DR-1.0.1 #283] the reward

// TA-1.0.1.9 §4.10, §4.11 (nothing more; CP_283 D-2; F-1): the days of travel between two system
// positions: d = dist_approx(x1 - x2, y1 - y2) (32-bit differences); the hours the low word of
// (d << 12) / 1AAABh (the shift wrapping, signed LDIV@); returns the hours (sign-extended) / 24,
// truncating.
// Original: SF3 sys_travel_days (OVL35:0000)
int16_t sys_travel_days(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    SJ_TRACE_FN();
    int32_t d = dist_approx(mission_sub(x1, x2), mission_sub(y1, y2));
    int16_t hours = mission_s16((uint32_t)mission_ldiv(mission_shl12(d), TRAVEL_DIV));
    return (int16_t)(hours / HOURS);
}

// TA-1.0.1.9 §4.10, §4.11 (a rule function on w, party and rng; CP_283 D-3; F-2, F-8 (c)): w's
// mission's chance, story and reward. The chance the byte of party's captain's prestige (signed) /
// 3 (truncating) + 0Ah, plus the byte of a draw (r x 30) / 8000h, plus F6h at g_prefs.difficulty 0
// (C4's settings, which §4.11's row gives no parameter) or 0Ah at 2; the story active - 1 (a
// word). The reward the chance x 50, then for a ship (flags bit 0 clear) the ship type FFh drawn
// (r x 8) / 8000h and stored, plus g_mission_ship_rewards of the ship type; for a port mission the
// ship type FFh, + 500, + 100 x sys_travel_days(w's ship, the planet) + the planet's reward, and
// for a delivery (flags bit 2) + 100 x sys_travel_days(the planet, the planet again) + the planet's
// reward + 2,250 (kept: GD:RL-1, §13); then + bonus, below 1,000 (signed) 1,000. Every sum wraps in
// 32 bits. FATAL_PORT "mission_reward_compute", which the shipped game never forms (C8:AD-17 (c)),
// before the read: a ship type above 11 (an unsigned word), a port mission's planet above 7 (the
// unsigned byte, FFh included: the original's sys_x/sys_y branch for FFh is not ported, as every
// path through it reads past the planets' rewards). Writes only w's mission's chance, story and
// ship type; reads w's ship and planets, party's captain and g_prefs.
// Original: SF3 mission_reward_compute (OVL35:0084)
int32_t mission_reward_compute(World *w, PARTY *party, int32_t bonus, BorlandRand *rng)
{
    SJ_TRACE_FN();
    MISSION *m = &w->game.mission;
    int quotient = party->crew[0].prestige / PRESTIGE_DIV;
    m->chance = (uint8_t)(quotient + CHANCE_BASE);
    m->chance = (uint8_t)(m->chance + MISSION_DRAW(rng, CHANCE_SPAN));
    if (g_prefs.difficulty == 0) {
        m->chance = (uint8_t)(m->chance + CHANCE_EASY);
    } else if (g_prefs.difficulty == 2) {
        m->chance = (uint8_t)(m->chance + CHANCE_HARD);
    }
    m->story = (int16_t)(m->active - 1);
    int32_t reward = (int32_t)m->chance * CHANCE_PAY;
    if ((m->flags & FLAG_PORT) == 0) {
        if (m->ship_type == NONE) {
            m->ship_type = MISSION_DRAW(rng, SHIP_SPAN);
        }
        uint16_t type = (uint16_t)m->ship_type;
        // F-8 (c): past g_mission_ship_rewards' copy.
        if (type >= SHIP_TYPES) {
            proc_fatal(FATAL_PORT, 0, "mission_reward_compute");
        }
        reward = mission_add(reward, g_mission_ship_rewards[type]);
    } else {
        m->ship_type = NONE;
        reward = mission_add(reward, PORT_FEE);
        uint8_t planet = (uint8_t)m->planet;
        // F-8 (c): past g_planets (FFh: the unported sys_x branch) and the rewards' copy.
        if (planet >= WORLD_PLANETS) {
            proc_fatal(FATAL_PORT, 0, "mission_reward_compute");
        }
        const SPACE_POS *ship = &w->dgroup.ship_obj.pos;
        const SPACE_POS *at = &w->dgroup.planets[planet].pos;
        int16_t days = sys_travel_days(ship->sys_x, ship->sys_y, at->sys_x, at->sys_y);
        reward = mission_add(reward, mission_mul(days, DAY_PAY));
        reward = mission_add(reward, g_mission_planet_rewards[planet]);
        if ((m->flags & FLAG_DELIVERY) != 0) {
            days = sys_travel_days(at->sys_x, at->sys_y, at->sys_x, at->sys_y);
            reward = mission_add(reward, mission_mul(days, DAY_PAY));
            reward =
                mission_add(mission_add(reward, g_mission_planet_rewards[planet]), DELIVERY_FEE);
        }
    }
    reward = mission_add(reward, bonus);
    return reward < REWARD_MIN ? REWARD_MIN : reward;
}

// ------------------------------------------------------------------ [DR-1.0.1 #283] the planet

// TA-1.0.1.9 §4.10, §4.11 (a rule function on w and rng; CP_283 D-4; F-3): a planet of
// g_mission_planets drawn (r x 5) / 8000h; with except not FFh (a word) the planet equal to except
// becomes w's dock planet; drawn again while it is the dock planet (zero-extended). At most two of
// the five are excluded, so it ends. Reads only w's dock planet and rng.
// Original: SF3 mission_planet_pick (OVL35:0AE8)
int16_t mission_planet_pick(World *w, int16_t except, BorlandRand *rng)
{
    SJ_TRACE_FN();
    int16_t dock = w->dgroup.dock_planet;
    int16_t planet;
    do {
        planet = g_mission_planets[MISSION_DRAW(rng, PICK_PLANETS)];
        if (except != NONE && planet == except) {
            planet = dock;
        }
    } while (planet == dock);
    return planet;
}

// ------------------------------------------------------------------- [DR-1.0.1 #283] the tags

// TA-1.0.1.9 §4.10, §4.11 (nothing more; CP_283 D-5; F-4): src's characters up to the next '~'
// copied into dst, NUL-ended; returns one past the '~'. No bound, as the original's: the caller
// (story_read_tags) has checked that the '~' lies within its window and that the value holds fewer
// than 10 characters (F-8 (c)).
// Original: SF3 story_tag_value (OVL35:0B4D)
char *story_tag_value(char *src, char *dst)
{
    SJ_TRACE_FN();
    while (*src != '~') {
        *dst++ = *src++;
    }
    *dst = '\0';
    return src + 1;
}

// CP_283 F-8 (c), D-6: g_sprintf_buf's byte at i of the window's n bytes; an access at index n or
// past is FATAL_PORT "story_read_tags" (TA-1.0.1.9 §4.10's story entry 36 bullet).
static char tags_at(size_t i, size_t n)
{
    if (i >= n) {
        proc_fatal(FATAL_PORT, 0, "story_read_tags");
    }
    return g_sprintf_buf[i];
}

// TA-1.0.1.9 §4.10, §4.11 (nothing more; CP_283 D-6; F-5, F-8 (c), (d)): story entry index's tags.
// tags zeroed, then planet_a, planet_b, port, not_planet, ship_type and ship_kind FFh. "story.lib"
// opened "r" (NULL: error_exit(2DDh), behind C2's FATAL_FILE for a manifest name). The offset's
// four bytes start as index x 4's (the sign-extended index shifted, 32-bit) and the table entry's
// read lands on them (a short read keeps the rest: F-8 (d)); the length word read (unused), one
// byte into g_sprintf_buf, [1] 0, atol's low word the type: 0 port_mission 7, 1 delivery 7, 2-5
// ship_mission 1 and ship_kind type - 2, any other nothing. Then 250 bytes into g_sprintf_buf, n
// those read. From [0], while not '@': on to the next '~' or '@'; '@' ends; the two letters f and
// l (signed) after the '~', the value to the next '~' (story_tag_value), its atol: f 'N'
// not_planet, 'P' with l 'R' port, 'A' planet_a, 'B' planet_b, 'T' prestige, 'R' with l 'B'
// reward_bonus and 'W' reward (32-bit), 'S' ship_type; the bytes the value's low byte; any other
// letter nothing. The file closed. FATAL_PORT "story_read_tags", which entries 0-35 never form
// (F-10), each before its access: an access at index n or past (the '@' scan, the letters, the
// value's '~' scan; entry 36, the file's last, gives 11 bytes and no '@'), a value of 10 characters
// or more (its NUL past the original's 10-byte local). Reads only STORY.LIB; writes tags and
// g_sprintf_buf.
// Original: SF3 story_read_tags (OVL35:0B7F)
void story_read_tags(STORY_TAGS *tags, int16_t index)
{
    SJ_TRACE_FN();
    memset(tags, 0, sizeof *tags);
    tags->ship_type = NONE;
    tags->port = NONE;
    tags->planet_a = NONE;
    tags->planet_b = NONE;
    tags->not_planet = NONE;
    tags->ship_kind = NONE;
    FILEOBJ *f = file_open(str_story_lib, str_story_mode_r);
    if (f == NULL) {
        error_exit(ERR_STORY_TAGS);
    }
    uint32_t entry = (uint32_t)(int32_t)index << 2;
    uint8_t off[4] = {(uint8_t)entry, (uint8_t)(entry >> 8), (uint8_t)(entry >> 16),
                      (uint8_t)(entry >> 24)};
    (void)file_seek(f, mission_s32(entry), 0);
    (void)file_read(f, off, sizeof off);
    uint32_t offset =
        (uint32_t)off[0] | (uint32_t)off[1] << 8 | (uint32_t)off[2] << 16 | (uint32_t)off[3] << 24;
    (void)file_seek(f, mission_s32(offset), 0);
    uint8_t len[2];
    (void)file_read(f, len, sizeof len);
    (void)file_read(f, g_sprintf_buf, 1);
    g_sprintf_buf[1] = '\0';
    uint16_t type = (uint16_t)(uint32_t)atol(g_sprintf_buf);
    if (type == TYPE_PORT) {
        tags->port_mission = TAG_SET;
    } else if (type == TYPE_DELIVERY) {
        tags->delivery = TAG_SET;
    } else if (type >= TYPE_SHIP_FIRST && type <= TYPE_SHIP_LAST) {
        tags->ship_mission = 1;
        tags->ship_kind = (uint8_t)(type - TYPE_SHIP_FIRST);
    }
    size_t n = file_read(f, g_sprintf_buf, TAGS_READ);
    size_t p = 0;
    while (tags_at(p, n) != '@') {
        while (tags_at(p, n) != '~' && g_sprintf_buf[p] != '@') {
            p++;
        }
        if (g_sprintf_buf[p] == '@') {
            break;
        }
        p++;
        int8_t letter = mission_s8((uint8_t)tags_at(p++, n));
        int8_t second = mission_s8((uint8_t)tags_at(p++, n));
        // F-8 (c): the value's '~' within the window, its NUL within the 10-byte local.
        size_t q = p;
        while (tags_at(q, n) != '~') {
            q++;
        }
        if (q - p >= TAG_VALUE) {
            proc_fatal(FATAL_PORT, 0, "story_read_tags");
        }
        char value[TAG_VALUE];
        p = (size_t)(story_tag_value(g_sprintf_buf + p, value) - g_sprintf_buf);
        uint32_t v = (uint32_t)atol(value);
        switch (letter - LETTER_BASE) {
        case 0: // N
            tags->not_planet = (uint8_t)v;
            break;
        case 2: // P
            if (second == 'R') {
                tags->port = (uint8_t)v;
            } else if (second == 'A') {
                tags->planet_a = (uint8_t)v;
            } else if (second == 'B') {
                tags->planet_b = (uint8_t)v;
            } else if (second == 'T') {
                tags->prestige = (uint8_t)v;
            }
            break;
        case 4: // R
            if (second == 'B') {
                tags->reward_bonus = mission_s32(v);
            } else if (second == 'W') {
                tags->reward = mission_s32(v);
            }
            break;
        case 5: // S
            tags->ship_type = (uint8_t)v;
            break;
        default: // O, Q and every other letter
            break;
        }
    }
    file_close(f);
}

// ------------------------------------------------------------------- [DR-1.0.1 #283] the offer

// CP_283 F-8 (c), D-7: g_mission_planet_ports' entry for planet (an unsigned word); one above 7,
// past the original's 8-byte copy, is FATAL_PORT "mission_offer".
static uint8_t offer_ports(int16_t planet)
{
    if ((uint16_t)planet >= WORLD_PLANETS) {
        proc_fatal(FATAL_PORT, 0, "mission_offer");
    }
    return g_mission_planet_ports[planet];
}

// The mission's flags with bit set (the original's or of a byte).
static void offer_flag(MISSION *m, unsigned bit) { m->flags = (uint8_t)(m->flags | bit); }

// TA-1.0.1.9 §4.10 (CP_283 D-7; F-6 to F-9; GD:PD-55, AC-32): a tavern's or a hall's offer, mode 0
// the tavern's, 1 and 2 the hall's (2 the kind draw over three). An active mission asks "DO YOU
// WISH TO CANCEL YOUR CURRENT JOB?" (20h), NO returning. No jobs in the ledger: "NO JOBS
// AVAILABLE." (20h at (0, 0)) and back. Else a job less; the save buffer pushed, the unpack ids 0,
// g_unpack_buf on g_save_buffer with 22,000 bytes; the mission zeroed (its marks included: kept),
// paid at the dock (planet, port button); active the ledger's sailor_dice.bonus + 1, outside 1-36
// week_mission_pick first; the entry active - 1's tags; with not_planet not FFh, while the pay
// planet is not_planet: week_mission_pick, active, the tags again. A port mission or a delivery:
// flags 1 and the kind's 20h (port_ship_kind, which no tag sets: kept); a delivery flags 4, the
// pick-up planet PA or mission_planet_pick(FFh) at port PR or a draw of its ports, the delivery
// planet PB or mission_planet_pick(the pick-up planet) at a draw of its ports; a port mission the
// planet PA or the pick at PR or a draw of its ports, flags 80h; then flags 2 and the pay the
// (delivery) planet and port. A ship mission: the kind (r x 3) / 8000h in mode 2, else (r x 4) /
// 8000h, replaced by ship_kind when not FFh, flags 10h, 20h, 40h or 80h by kind 0-3; the planet PA
// or the pick at a draw of its ports, the planet stored (GD:PD-55: the original leaves it 0); the
// pay stays the dock. A port draw is (r x ports) / 8000h, none for a planet without ports (0).
// Then prestige PT, ship type S (words), the reward mission_reward_compute(RB); RW not 0: RW + RB,
// below 2,000 (signed) 2,000. mission_text_show; "DO YOU WISH TO ACCEPT THIS JOB?" (20h): NO zeroes
// the mission (the job stays spent: kept), OK week_mission_pick. The ids 0, the unpack buffer back
// with 14,000 bytes (the constant), the save buffer popped. FATAL_PORT "mission_offer", which the
// shipped game never forms (C8:AD-17; F-10): a ports read for a planet above 7, and the
// not_planet loop once every entry 0-35 has been read with the dock's planet as not_planet (it
// could never end), at that round before its draw. It pushes no save-under record (AD-12).
// Original: SF3 mission_offer (OVL35:0EAA)
void mission_offer(int16_t mode)
{
    SJ_TRACE_FN();
    MISSION *m = &g_world.game.mission;
    ROL *ledger = &g_sf3.port_ledger;
    if (m->active != 0 && gui_confirm_box(str_cancel_current_job, BOX_COLOR) == 0) {
        return;
    }
    if (ledger->jobs == 0) {
        gui_message_box(str_no_jobs_available, BOX_COLOR, 0, 0);
        return;
    }
    ledger->jobs = (uint8_t)(ledger->jobs - 1u);
    save_buffer_push();
    g_unpack_buf_id = 0;
    g_unpack_last_id = 0;
    uint8_t *keep = g_unpack_buf;
    g_unpack_buf = g_save_buffer;
    g_unpack_buf_size = OFFER_UNPACK;
    memset(m, 0, sizeof *m);
    m->pay_planet = g_world.dgroup.dock_planet;
    m->pay_port = g_world.dgroup.dock_port_button;
    m->active = (uint8_t)(ledger->sailor_dice.bonus + 1u);
    if (m->active < 1 || m->active > MISSIONS) {
        week_mission_pick(&g_world, &g_sf3, &g_rand);
        m->active = (uint8_t)(ledger->sailor_dice.bonus + 1u);
    }
    STORY_TAGS t;
    story_read_tags(&t, (int16_t)(m->active - 1));
    if (t.not_planet != NONE) {
        // F-8 (e): the entries read with the dock's planet as not_planet.
        bool seen[MISSIONS] = {false};
        int seen_n = 0;
        while (m->pay_planet == t.not_planet) {
            unsigned e = (unsigned)m->active - 1u;
            if (e < MISSIONS && !seen[e]) {
                seen[e] = true;
                seen_n++;
            }
            if (seen_n == MISSIONS) {
                proc_fatal(FATAL_PORT, 0, "mission_offer");
            }
            week_mission_pick(&g_world, &g_sf3, &g_rand);
            m->active = (uint8_t)(ledger->sailor_dice.bonus + 1u);
            story_read_tags(&t, (int16_t)(m->active - 1));
        }
    }
    if (t.port_mission != 0 || t.delivery != 0) {
        offer_flag(m, FLAG_PORT);
        if (t.port_ship_kind == 0) {
            offer_flag(m, FLAG_KIND1);
        } else if (t.port_ship_kind == 1) {
            offer_flag(m, FLAG_KIND2);
        } else if (t.port_ship_kind == 2) {
            offer_flag(m, FLAG_KIND0);
        }
        if (t.delivery != 0) {
            offer_flag(m, FLAG_DELIVERY);
            for (int i = 0; i < 2; i++) {
                int16_t planet;
                uint8_t port;
                if (i != 0) {
                    planet = t.planet_b != NONE
                                 ? t.planet_b
                                 : mission_planet_pick(&g_world, (uint8_t)m->planet, &g_rand);
                    uint8_t ports = offer_ports(planet);
                    port = ports != 0 ? (uint8_t)MISSION_DRAW(&g_rand, ports) : 0;
                } else {
                    planet = t.planet_a != NONE ? t.planet_a
                                                : mission_planet_pick(&g_world, NONE, &g_rand);
                    if (t.port != NONE) {
                        port = t.port;
                    } else {
                        uint8_t ports = offer_ports(planet);
                        port = ports != 0 ? (uint8_t)MISSION_DRAW(&g_rand, ports) : 0;
                    }
                }
                if (i != 0) {
                    m->port2 = port;
                    m->planet2 = (uint8_t)planet;
                } else {
                    m->port = port;
                    m->planet = mission_s8((uint8_t)planet);
                }
            }
        } else {
            int16_t planet =
                t.planet_a != NONE ? t.planet_a : mission_planet_pick(&g_world, NONE, &g_rand);
            if (t.port != NONE) {
                m->port = t.port;
            } else {
                uint8_t ports = offer_ports(planet);
                m->port = ports != 0 ? (uint8_t)MISSION_DRAW(&g_rand, ports) : 0;
            }
            m->planet = mission_s8((uint8_t)planet);
            offer_flag(m, FLAG_PLANET);
        }
        offer_flag(m, FLAG_LEG);
        if ((m->flags & FLAG_DELIVERY) != 0) {
            m->pay_planet = m->planet2;
            m->pay_port = m->port2;
        } else {
            m->pay_planet = (uint8_t)m->planet;
            m->pay_port = m->port;
        }
    } else {
        int16_t kind = mode == MODE_HALL_SHIP ? MISSION_DRAW(&g_rand, KIND_SPAN_MODE2)
                                              : MISSION_DRAW(&g_rand, KIND_SPAN);
        if (t.ship_kind != NONE) {
            kind = t.ship_kind;
        }
        if ((uint16_t)kind <= 3u) {
            offer_flag(m, (unsigned)FLAG_KIND0 << kind);
        }
        int16_t planet =
            t.planet_a != NONE ? t.planet_a : mission_planet_pick(&g_world, NONE, &g_rand);
        uint8_t ports = offer_ports(planet);
        m->port = ports != 0 ? (uint8_t)MISSION_DRAW(&g_rand, ports) : 0;
        // GD:PD-55 (F-7): the drawn planet stored; planet2 stays 0.
        m->planet = mission_s8((uint8_t)planet);
    }
    m->prestige = t.prestige;
    m->ship_type = t.ship_type;
    m->reward = mission_reward_compute(&g_world, &g_party, t.reward_bonus, &g_rand);
    if (t.reward != 0) {
        int32_t reward = mission_add(t.reward, t.reward_bonus);
        m->reward = reward < TAG_REWARD_MIN ? TAG_REWARD_MIN : reward;
    }
    mission_text_show();
    if (gui_confirm_box(str_accept_mission, BOX_COLOR) == 0) {
        memset(m, 0, sizeof *m);
    } else {
        week_mission_pick(&g_world, &g_sf3, &g_rand);
    }
    g_unpack_buf_id = 0;
    g_unpack_last_id = 0;
    g_unpack_buf = keep;
    g_unpack_buf_size = UNPACK_AFTER;
    save_buffer_pop();
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
