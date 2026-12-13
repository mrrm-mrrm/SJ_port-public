// [DR-1.0.1 #98] [DR-1.0.1 #99] [DR-1.0.1 #101] game/shared's character sheet module (TA-1.0.1.4
// §4.4, §4.5, AD-1, AD-9 (k); coding plans CP_98 D-2, D-3, CP_99 D-1-D-6 and CP_101 D-1, D-6):
// SJ_decomp src/common/char_sheet.c (SJ OVL04, OTC OVL28, SF3 OVL23). #98 ports its five name
// helpers with their tables as const data under their names; #99 the sheet's text, the spell names
// and the crew picker in the original's order, their texts and geometry const data; #101 the sheet
// dialog char_sheet_screen (0x3a757-0x3ac29; the spell screens are spells.c's). Behaviour:
// SJ_decomp docs/game/characters.md "The character sheet" and "Rules (OVL05) and their tables",
// SMALL.md "Spell lists"; offsets, colours and the bar's arithmetic from the disassembly
// (work/xmatch/disasm_sj.txt 0x39d92-0x3b33b). The texts are the binary's (SJ DGROUP 098C-0C13),
// the original's string tails ("RELIABLE", "FAMOUS", "L", "N", "C", "E", "MALE") plain literals.
#include "game/shared/shared.h"

// [DR-1.0.1 #99] draw, files, gui, input, mem, proc, text, tick and stdio for the sheet, the
// spell names and the picker.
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
#include "game/world/world.h"

#include <stdint.h>
// [DR-1.0.1 #99]
#include <stdio.h>
#include <string.h>

// Every copy below is of a constant text into a buffer the caller sizes for it, as the original's
// strcpy and strcat; the analyzer asks for Annex K's _s functions, which are not portable C
// (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The class bits in the order of g_class_names (SJ DGROUP:08FA).
static const uint8_t g_class_bits[6] = {0x01, 0x04, 0x10, 0x08, 0x20, 0x40};
// SJ DGROUP:0900: the six classes, then "NONE" for any other value.
static const char *const g_class_names[7] = {"CLERIC", "FIGHTER", "RANGER", "PALADIN",
                                             "MAGE",   "THIEF",   "NONE"};
// SJ DGROUP:091C: space-padded to 16, 16, 15, 14, 15 and 16 characters.
static const char *const g_position_names[6] = {"CAPTAIN         ", "1ST MATE        ",
                                                "HELMSMAN       ",  "2nd HELMSMAN  ",
                                                "NAVIGATOR      ",  "LOOKOUT         "};
// SJ DGROUP:0934 ("PETRAFIED" as the binary spells it).
static const char *const g_condition_names[5] = {"OK", "PETRAFIED", "POISONED", "DISEASED",
                                                 "STUNNED"};
// SJ DGROUP:0948.
static const char *const g_prestige_names[11] = {
    "INFAMOUS", "BLACKGUARD", "ROUGE",    "SCOUNDREL", "UNRELIABLE", "AN UNKNOWN",
    "RELIABLE", "WELL KNOWN", "RENOWNED", "FAMOUS",    "HERO"};

// The original's strcpy: text with its NUL into buf.
static void sheet_copy(char *buf, const char *text) { memcpy(buf, text, strlen(text) + 1); }

// The original's strcat: text with its NUL after buf's string.
static void sheet_append(char *buf, const char *text) { sheet_copy(buf + strlen(buf), text); }

// Original: SJ class_name (OVL04:0000). The first entry whose bit is class_bits, else "NONE".
char *class_name(uint8_t class_bits)
{
    SJ_TRACE_FN();
    int i = 0;
    while (i < 6 && g_class_bits[i] != class_bits) {
        i++;
    }
    // TA-1.0.1.4 §4.4's char *: a constant text, which no caller writes through.
    return (char *)g_class_names[i];
}

// Original: SJ position_name (OVL04:0041). The original compares each position byte zero-extended
// with the 16-bit crew_id, so -1 never matches a byte FFh and 255 does.
char *position_name(int16_t crew_id)
{
    SJ_TRACE_FN();
    for (int i = 0; i < 6; i++) {
        if ((int16_t)g_party.crew_positions[i] == crew_id) {
            // A constant text, which no caller writes through.
            return (char *)g_position_names[i];
        }
    }
    return (char *)"CREW";
}

// Original: SJ char_condition_text (OVL04:008A)
char *char_condition_text(const CHARACTER *ch, char *buf)
{
    SJ_TRACE_FN();
    if (ch->hp < -9) {
        sheet_copy(buf, "DEAD");
    } else if (ch->hp < 1) {
        sheet_copy(buf, "UNCONSCIOUS");
    } else {
        int name = 0;
        for (int i = 0; i < 10; i++) {
            uint8_t code = ch->conditions[i].code;
            if (code == 3) {
                name = 1;
                break;
            }
            if (code == 4) {
                name = 2;
                break;
            }
            if (code == 5) {
                name = 3;
                break;
            }
            if (code == 0x1F) {
                name = 4;
                break;
            }
        }
        sheet_copy(buf, g_condition_names[name]);
    }
    return buf;
}

// Original: SJ prestige_name (OVL04:0156). prestige + 100 in a byte, 0 when the original's signed
// char is negative (bit 7: from prestige 28 up it overflows, the quirk kept), divided by 20 and
// capped at 10 (unreachable, kept); the name goes into g_sprintf_buf.
char *prestige_name(int8_t prestige)
{
    SJ_TRACE_FN();
    uint8_t v = (uint8_t)((uint8_t)prestige + 100u);
    if ((v & 0x80u) != 0) {
        v = 0;
    }
    v = (uint8_t)(v / 20u);
    if (v > 10) {
        v = 10;
    }
    sheet_copy(g_sprintf_buf, g_prestige_names[v]);
    return g_sprintf_buf;
}

// Original: SJ alignment_text (OVL04:01C0). 12h is "TN"; else bit 0 L, bit 1 N, neither C, then
// bit 3 G, bit 4 N, neither E.
char *alignment_text(uint8_t alignment, char *buf)
{
    SJ_TRACE_FN();
    if (alignment == 0x12) {
        sheet_copy(buf, "TN");
    } else {
        if ((alignment & 0x01u) != 0) {
            sheet_copy(buf, "L");
        } else if ((alignment & 0x02u) != 0) {
            sheet_copy(buf, "N");
        } else {
            sheet_copy(buf, "C");
        }
        if ((alignment & 0x08u) != 0) {
            sheet_append(buf, "G");
        } else if ((alignment & 0x10u) != 0) {
            sheet_append(buf, "N");
        } else {
            sheet_append(buf, "E");
        }
    }
    return buf;
}

// [DR-1.0.1 #99] ------------------------------------------------- the sheet, spells and picker

// SJ DGROUP:0974's six far pointers to DGROUP:0AB1-0ACF, by race byte 0-5 ("ELF" is "HALF ELF"'s
// tail in the binary).
static const char *const g_race_names[6] = {"HUMAN", "HALFLING", "HALF ELF",
                                            "GNOME", "ELF",      "DWARF"};

// SJ DGROUP:0AD5-0B84: the sheet's labels, its texts and formats ("MALE" is "FEMALE"'s tail).
static const char str_position[] = "POSITION:";
static const char str_prestige[] = "PRESTIGE:";
static const char str_gender[] = "GENDER:";
static const char str_female[] = "FEMALE";
static const char str_race[] = "RACE:";
static const char str_algn[] = "ALGN:";
static const char str_class[] = "CLASS:";
static const char str_level_d_s_fmt[] = "LEVEL %d %s";
static const char str_experience[] = "EXPERIENCE:";
static const char str_ld_fmt[] = "%ld";
static const char str_hit_points[] = "HIT POINTS:";
static const char str_slash[] = "/";
static const char str_d_fmt[] = "%d";
static const char str_str[] = "STR:";
static const char str_d_d_fmt[] = "%d:%d";
static const char str_dex[] = "DEX:";
static const char str_con[] = "CON:";
static const char str_int[] = "INT:";
static const char str_wis[] = "WIS:";
static const char str_cha[] = "CHA:";
static const char str_armor_class[] = "ARMOR CLASS:";
static const char str_weapon[] = "WEAPON:";
static const char str_not_readied[] = "NOT READIED";
static const char str_thaco[] = "THACO:";
static const char str_condition[] = "CONDITION:";
// SJ DGROUP:0B8F-0BB6: the spell lists, their mode and their blocks' names.
static const char str_muspells_dat[] = "muspells.dat";
static const char str_spell_names_load_mode_r[] = "r";
static const char str_mu_sp_name[] = "mu sp name";
static const char str_clspells_dat[] = "clspells.dat";
static const char str_cl_sp_name[] = "cl sp name";
// SJ DGROUP:0BEB-0C13: the picker's block name, row format and button labels.
static const char str_slct_plyr[] = "slct plyr";
static const char str_crew_select_s_fmt[] = "%-30.30s";
static const char str_crew_select_exit[] = "E^XIT";
static const char str_crew_select_ok[] = "^OK";
static const char str_guiup_msh[] = "~guiup.msh";
static const char str_guidown_msh[] = "~guidown.msh";

// char_sheet_draw's geometry (0x39db3-0x3a50b), offsets from (x, y): the panel's fill and the
// title's band; the first row (11, or 14 for any id but the captain's 1), 7 apart; the labels' x;
// each value's x; the values' colour; the bar's width and colours (0x3a082-0x3a0c5).
enum {
    SHEET_FILL_X1 = 2,
    SHEET_FILL_Y1 = 2,
    SHEET_FILL_X2 = 0x87,
    SHEET_FILL_Y2 = 100,
    SHEET_TITLE_W = 0x84,
    SHEET_TITLE_Y = 4,
    SHEET_ROW_FIRST = 11,
    SHEET_ROW_NOT_CAPTAIN = 3,
    SHEET_ROW_STEP = 7,
    SHEET_LABEL_X = 5,
    SHEET_POSITION_X = 0x31,
    SHEET_GENDER_X = 0x28,
    SHEET_RACE_X = 0x1F,
    SHEET_ALGN_LABEL_X = 0x5A,
    SHEET_ALGN_X = 0x74,
    SHEET_CLASS_X = 0x24,
    SHEET_XP_X = 0x37,
    SHEET_SLASH_X = 0x46,
    SHEET_HP_X = 0x3B,
    SHEET_HP_MAX_X = 0x52,
    SHEET_BAR_X = 0x36,
    SHEET_COL1_X = 0x1A,
    SHEET_COL2_LABEL_X = 0x41,
    SHEET_COL2_X = 0x55,
    SHEET_COL3_LABEL_X = 0x66,
    SHEET_COL3_X = 0x7C,
    SHEET_AC_X = 0x43,
    SHEET_WEAPON_X = 0x2A,
    SHEET_THAC0_X = 0x24,
    SHEET_CONDITION_X = 0x36,
    SHEET_VALUE_COLOR = 15,
    SHEET_BAR_W = 80,
    SHEET_BAR_GREEN = 2,
    SHEET_BAR_YELLOW = 0x0E,
    SHEET_BAR_RED = 4,
    SHEET_RACES = 6,
    SHEET_ITEMS = 16,
    SHEET_WEAPON_TYPE = 0x0A
};

// The ITEM flags the WEAPON row reads: bit 6 readied, bit 0 identified (its name shown).
#define SHEET_ITEM_READIED 0x40u
#define SHEET_ITEM_IDENTIFIED 0x01u

// A 16-bit word read as signed without C's implementation-defined conversion (records.c's
// records_s16).
static int16_t sheet_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// A 32-bit word read as signed in the same way.
static int32_t sheet_s32(uint32_t v)
{
    return v < 0x80000000u ? (int32_t)v : (int32_t)((int64_t)v - 0x100000000LL);
}

// The original's 16-bit add of a coordinate and an offset, its wrap explicit.
static int16_t sheet_add(int16_t a, int16_t b)
{
    return sheet_s16((uint16_t)((uint16_t)a + (uint16_t)b));
}

// A text at (x + dx, y + row), as each of the sheet's text_draw_shadowed calls.
static void sheet_text(int16_t x, int16_t y, int16_t dx, int16_t row, int16_t color,
                       const char *text)
{
    text_draw_shadowed(sheet_add(x, dx), sheet_add(y, row), color, text);
}

// The hit-point bar's colour and fill.
typedef struct SheetBar {
    int16_t color, fill;
} SheetBar;

// The original's ((hp x 80) << 12) / hp_max >> 12 in 32 bits (LXMUL@, LXLSH@, LDIV@, LXRSH@ at
// 0x3a03b-0x3a07f), each step's result made explicit (CODE_GUIDELINE §Data): the product and the
// shift wrap in 32 bits; the quotient truncates toward zero and keeps its low 32 bits, so
// 80000000h / -1 gives 80000000h as ldiv_common did; the shift right is arithmetic, a floor
// division by 4096. The colour is decided on the 32-bit value (green above 40, yellow above 20,
// else red), the fill is its low word. A maximum of 0, where LDIV@ raised "Divide error", is
// GD-1.0.1 PD-64: the formula's value at hp = the maximum (80, green) while hp is above 0, at
// hp = 0 (0, red) otherwise.
static SheetBar sheet_bar(int16_t hp, int16_t hp_max)
{
    SheetBar bar;
    if (hp_max == 0) {
        bar.color = hp > 0 ? SHEET_BAR_GREEN : SHEET_BAR_RED;
        bar.fill = hp > 0 ? SHEET_BAR_W : 0;
        return bar;
    }
    uint32_t scaled = ((uint32_t)(int32_t)hp * (uint32_t)SHEET_BAR_W) << 12;
    int64_t quotient = (int64_t)sheet_s32(scaled) / hp_max;
    int32_t q = sheet_s32((uint32_t)((uint64_t)quotient & 0xFFFFFFFFu));
    int64_t v = q >= 0 ? (int64_t)q / 4096 : -((-(int64_t)q + 4095) / 4096);
    bar.color = v > 40 ? SHEET_BAR_GREEN : v > 20 ? SHEET_BAR_YELLOW : SHEET_BAR_RED;
    bar.fill = sheet_s16((uint16_t)((uint64_t)v & 0xFFFFu));
    return bar;
}

// Original: SJ char_sheet_draw (OVL04:0272). AD-9 (i) first: a race past the six names, or a name
// with no NUL in its 26 bytes, is FATAL_PORT before anything is drawn.
void char_sheet_draw(int16_t x, int16_t y, CHARACTER *ch, int16_t label_color, ITEM *items)
{
    SJ_TRACE_FN();
    if (ch->race >= SHEET_RACES || memchr(ch->name, '\0', sizeof ch->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, "char_sheet_draw");
    }
    mouse_hide();
    RECT panel = {sheet_add(x, SHEET_FILL_X1), sheet_add(y, SHEET_FILL_Y1),
                  sheet_add(x, SHEET_FILL_X2), sheet_add(y, SHEET_FILL_Y2)};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&panel);
    gui_draw_title(SHEET_TITLE_W, x, sheet_add(y, SHEET_TITLE_Y), ch->name);
    int16_t row = SHEET_ROW_FIRST;
    if (ch->id != 1) {
        row = (int16_t)(row + SHEET_ROW_NOT_CAPTAIN);
    }
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_position);
    sheet_text(x, y, SHEET_POSITION_X, row, SHEET_VALUE_COLOR, position_name(ch->id));
    if (ch->id == 1) {
        row = (int16_t)(row + SHEET_ROW_STEP);
        sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_prestige);
        sheet_text(x, y, SHEET_POSITION_X, row, SHEET_VALUE_COLOR, prestige_name(ch->prestige));
    }
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_gender);
    sheet_text(x, y, SHEET_GENDER_X, row, SHEET_VALUE_COLOR,
               ch->gender != 0 ? str_female : str_female + 2);
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_race);
    sheet_text(x, y, SHEET_RACE_X, row, SHEET_VALUE_COLOR, g_race_names[ch->race]);
    sheet_text(x, y, SHEET_ALGN_LABEL_X, row, label_color, str_algn);
    sheet_text(x, y, SHEET_ALGN_X, row, SHEET_VALUE_COLOR,
               alignment_text(ch->alignment, g_sprintf_buf));
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_class);
    const char *cls = class_name(ch->class_bits);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_level_d_s_fmt, (int)ch->level, cls);
    sheet_text(x, y, SHEET_CLASS_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_experience);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ld_fmt, (long)ch->xp);
    sheet_text(x, y, SHEET_XP_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_hit_points);
    if (g_prefs.hp_bars == 0) {
        sheet_text(x, y, SHEET_SLASH_X, row, label_color, str_slash);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_fmt, (int)ch->hp);
        sheet_text(x, y, SHEET_HP_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_fmt, (int)ch->hp_max);
        sheet_text(x, y, SHEET_HP_MAX_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    } else {
        SheetBar bar = sheet_bar(ch->hp, ch->hp_max);
        gui_draw_bar(sheet_add(x, SHEET_BAR_X), sheet_add(y, row), bar.color, SHEET_BAR_W,
                     bar.fill);
    }
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_str);
    if (ch->exc_str[0] != 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_d_fmt, (int)ch->abilities[0],
                 (int)ch->exc_str[0]);
    } else {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_fmt, (int)ch->abilities[0]);
    }
    sheet_text(x, y, SHEET_COL1_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    sheet_text(x, y, SHEET_COL2_LABEL_X, row, label_color, str_dex);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_fmt, (int)ch->abilities[5]);
    sheet_text(x, y, SHEET_COL2_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    sheet_text(x, y, SHEET_COL3_LABEL_X, row, label_color, str_con);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_fmt, (int)ch->abilities[3]);
    sheet_text(x, y, SHEET_COL3_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_int);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_fmt, (int)ch->abilities[1]);
    sheet_text(x, y, SHEET_COL1_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    sheet_text(x, y, SHEET_COL2_LABEL_X, row, label_color, str_wis);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_fmt, (int)ch->abilities[2]);
    sheet_text(x, y, SHEET_COL2_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    sheet_text(x, y, SHEET_COL3_LABEL_X, row, label_color, str_cha);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_fmt, (int)ch->abilities[4]);
    sheet_text(x, y, SHEET_COL3_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_armor_class);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_fmt, 10 - (int)ch->ac_bonus);
    sheet_text(x, y, SHEET_AC_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_weapon);
    int i = 0;
    while (i < SHEET_ITEMS && (items[i].id == 0 || items[i].type != SHEET_WEAPON_TYPE ||
                               (items[i].flags & SHEET_ITEM_READIED) == 0)) {
        i++;
    }
    if (i < SHEET_ITEMS) {
        sheet_text(x, y, SHEET_WEAPON_X, row, SHEET_VALUE_COLOR,
                   (items[i].flags & SHEET_ITEM_IDENTIFIED) != 0 ? items[i].name
                                                                 : items[i].generic_name);
    } else {
        sheet_text(x, y, SHEET_WEAPON_X, row, SHEET_VALUE_COLOR, str_not_readied);
    }
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_thaco);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_d_fmt, (int)ch->thac0);
    sheet_text(x, y, SHEET_THAC0_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    row = (int16_t)(row + SHEET_ROW_STEP);
    sheet_text(x, y, SHEET_LABEL_X, row, label_color, str_condition);
    char_condition_text(ch, g_sprintf_buf);
    sheet_text(x, y, SHEET_CONDITION_X, row, SHEET_VALUE_COLOR, g_sprintf_buf);
    mouse_show();
    drawbuf_mark_dirty(&panel);
}

// The spell lists (SMALL.md "Spell lists"): a list's lines and the 35-byte block each is read into.
enum { SPELL_MAGE_LINES = 69, SPELL_CLERIC_LINES = 37, SPELL_BLOCK = 0x23 };

// One list into names: the original's loop of spell_names_load, with its error codes for the open,
// an allocation and a read. Each block is cut at the CR found scanning back from the string's end
// (its NUL) to the block's first byte; AD-9 (f): a block with no CR, where the original's scan left
// the block, is FATAL_PORT "spell_names_load" before any write.
static void spell_list_load(const char *file, const char *block_name, char **names, int count,
                            int16_t open_code, int16_t alloc_code, int16_t read_code)
{
    FILEOBJ *f = file_open(file, str_spell_names_load_mode_r);
    if (f == NULL) {
        error_exit(open_code);
    }
    for (int i = 0; i < count; i++) {
        names[i] = mem_alloc(block_name, SPELL_BLOCK);
        if (names[i] == NULL) {
            error_exit(alloc_code);
        }
        if (file_gets(f, names[i], SPELL_BLOCK) == NULL) {
            error_exit(read_code);
        }
        size_t at = strlen(names[i]) + 1; // one past the scan's index: it starts at the NUL
        while (at > 0 && names[i][at - 1] != '\r') {
            at--;
        }
        if (at == 0) {
            proc_fatal(FATAL_PORT, 0, "spell_names_load");
        }
        names[i][at - 1] = '\0';
    }
    file_close(f);
}

// Original: SJ spell_names_load (OVL04:09F6). The open checks (19Ah, 1AFh) stand behind C2's
// FATAL_FILE, both names being required manifest names.
void spell_names_load(void)
{
    SJ_TRACE_FN();
    spell_list_load(str_muspells_dat, str_mu_sp_name, g_mage_spell_names, SPELL_MAGE_LINES, 0x19A,
                    0x1A0, 0x1A3);
    spell_list_load(str_clspells_dat, str_cl_sp_name, g_cleric_spell_names, SPELL_CLERIC_LINES,
                    0x1AF, 0x1B5, 0x1B8);
}

// Original: SJ spell_names_free (OVL04:0BEA)
void spell_names_free(void)
{
    SJ_TRACE_FN();
    for (int i = 0; i < SPELL_MAGE_LINES; i++) {
        mem_free(g_mage_spell_names[i], NULL);
    }
    for (int i = 0; i < SPELL_CLERIC_LINES; i++) {
        mem_free(g_cleric_spell_names[i], NULL);
    }
}

// [DR-1.0.1 #101] ------------------------------------------------------------ the sheet dialog

// SJ DGROUP 0BC1-0BDA: the items block's name, the two button files and the cast screen's title.
static const char str_char_sheet_screen_view_itm_mn[] = "view itm mn";
static const char str_showcr[] = "showcr";
static const char str_showc[] = "showc";
static const char str_spells_memorized[] = "SPELLS MEMORIZED";

// char_sheet_screen's constants (0x3a757-0x3ac29), offsets from (x, y): the box and its layer
// (x + 8Ch, y + 78h), the mark after the draw (x + 8Ch, y + 76h); the panel (x + 2, y + 2) 87h x
// 74h with flags 40h and the redraw's fill (x + 2, y + 2)-(x + 87h, y + 74h); the items block and
// its error code; the ids; the paladin's first SPELLS level; the events the loop reads.
enum {
    DLG_BOX_W = 0x8C,
    DLG_BOX_H = 0x78,
    DLG_MARK_H = 0x76,
    DLG_PANEL_X = 2,
    DLG_PANEL_Y = 2,
    DLG_PANEL_W = 0x87,
    DLG_PANEL_H = 0x74,
    DLG_PANEL_FLAGS = 0x40,
    DLG_FILL_X2 = 0x87,
    DLG_FILL_Y2 = 0x74,
    DLG_ITEMS = 16,
    DLG_ERROR_ITEMS = 0x1E2,
    DLG_TYPE_BUTTON = 1,
    DLG_ID_ITEMS = 0x14,
    DLG_ID_SPELLS = 0x15,
    DLG_ID_REROLL = 0x16,
    DLG_ID_OK = 0x17,
    DLG_IDS = 4,
    DLG_CLASS_CLERIC = 0x01,
    DLG_CLASS_PALADIN = 0x08,
    DLG_CLASS_MAGE = 0x20,
    DLG_PALADIN_SPELLS = 9,
    DLG_EV_RIGHT_RELEASE = 4,
    DLG_KEY_ESC = 0x1B
};

// The flags the sheet tests: bit 0 RE-ROLL and OK (showcr.btn), bit 1 the box's background saved
// and restored.
#define DLG_FLAGS_REROLL 0x01u
#define DLG_FLAGS_LAYER 0x02u

// After ITEMS or SPELLS: the panel's fill in the face colour, the sheet, the buttons redrawn, a
// dispatcher reset, presented.
static void sheet_dialog_redraw(int16_t x, int16_t y, CHARACTER *ch, int16_t label_color,
                                ITEM *items, GADGET *buttons)
{
    gfx_set_color(g_gui_color_face);
    RECT r = {sheet_add(x, DLG_PANEL_X), sheet_add(y, DLG_PANEL_Y), sheet_add(x, DLG_FILL_X2),
              sheet_add(y, DLG_FILL_Y2)};
    mouse_hide();
    gfx_fill_rect(&r);
    drawbuf_mark_dirty(&r);
    char_sheet_draw(x, y, ch, label_color, items);
    gui_redraw_buttons(buttons);
    gui_dispatch(buttons, NULL, NULL, -1);
    mouse_show();
    drawbuf_present();
}

// Original: SJ char_sheet_screen (OVL04:0C37). As CP_101 C-1: ITEMS runs the inventory screen on
// the record's name with the flags' low byte, at the sheet's (x, y), y being the DI that TRADE's
// ESC value starts from (AD-7); SPELLS writes the items back, runs the cast screen titled "SPELLS
// MEMORIZED" with the flags' low byte, which is all any reader tests, and reads them again; SPELLS
// is disabled unless the class has bit 0 or 5 or is a paladin above level 8. The exit changes
// neither the pass-through nor the dispatcher (0x3ab9c-0x3ac29). AD-9 (k) item 8: a control of
// showc.btn or showcr.btn without a button record is FATAL_PORT first; the dead btn_load NULL
// branches are dropped (CP_101 C-8). The GUI_RESULT starts zeroed (C-9).
int16_t char_sheet_screen(int16_t x, int16_t y, CHARACTER *ch, int16_t flags, int16_t label_color)
{
    SJ_TRACE_FN();
    ITEM *items =
        mem_alloc(str_char_sheet_screen_view_itm_mn, (uint32_t)(DLG_ITEMS * sizeof(ITEM)));
    if (items == NULL) {
        error_exit(DLG_ERROR_ITEMS);
    }
    crew_items_read(items, sheet_add(ch->id, -1));
    spell_names_load();
    mouse_hide();
    GFX_LAYER *layer = NULL;
    if (((uint16_t)flags & DLG_FLAGS_LAYER) != 0) {
        layer = gfx_layer_save(x, y, sheet_add(x, DLG_BOX_W), sheet_add(y, DLG_BOX_H), NULL);
    }
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = sheet_add(x, DLG_PANEL_X);
    panel.y = sheet_add(y, DLG_PANEL_Y);
    panel.w = DLG_PANEL_W;
    panel.h = DLG_PANEL_H;
    panel.flags = DLG_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    // btn_load never returns NULL (an empty file gives one bare GADGET), so the walk starts at a
    // control, whose id is later the dispatcher's default.
    GADGET *buttons = btn_load(((uint16_t)flags & DLG_FLAGS_REROLL) != 0 ? str_showcr : str_showc);
    GADGET *g = buttons;
    do {
        if (g->type != DLG_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "char_sheet_screen");
        }
        GUI_BUTTON *b = g->data;
        // [DR-1.0.1 #109] F-1: the original's zero goes to the record's unused word +12h, not to
        // the hot colour +14h, which keeps the file's value (0x3a897; SJ:platform/gui.md). The
        // port's GUI_BUTTON has no field for that word (gui_read_button), so the store has no
        // counterpart.
        b->color = label_color;
        g->x = sheet_add(g->x, x);
        g->y = sheet_add(g->y, y);
        g = g->next;
    } while (g != NULL);
    gui_dispatch(buttons, NULL, NULL, -1);
    gui_draw_controls(buttons);
    RECT r = {x, y, sheet_add(x, DLG_BOX_W), sheet_add(y, DLG_MARK_H)};
    drawbuf_mark_dirty(&r);
    char_sheet_draw(x, y, ch, label_color, items);
    if ((ch->class_bits & DLG_CLASS_CLERIC) == 0 && (ch->class_bits & DLG_CLASS_MAGE) == 0 &&
        (ch->class_bits != DLG_CLASS_PALADIN || ch->level < DLG_PALADIN_SPELLS)) {
        gui_button_disable(buttons, DLG_ID_SPELLS);
    }
    drawbuf_present();
    mouse_show();

    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    int16_t result = 0;
    int16_t done = 0;
    int16_t low_flags = (int16_t)((uint16_t)flags & 0xFFu);
    while (done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (code == DLG_KEY_ESC || ev.type == DLG_EV_RIGHT_RELEASE) {
                break; // straight to the exit, without this pass's cursor and present
            }
        }
        if (code != 0 || g_gui_state != 0) {
            if (gui_dispatch(buttons, &res, &ev, buttons->id) != 0 &&
                (uint16_t)((uint16_t)res.id - DLG_ID_ITEMS) < DLG_IDS) {
                switch ((uint16_t)res.id) {
                case DLG_ID_ITEMS:
                    inventory_screen(ch, ch->name, (uint8_t)low_flags, x, y, label_color, items);
                    sheet_dialog_redraw(x, y, ch, label_color, items, buttons);
                    break;
                case DLG_ID_SPELLS:
                    crew_items_write(items, sheet_add(ch->id, -1));
                    spell_cast_screen(ch, str_spells_memorized, low_flags, x, y, label_color);
                    crew_items_read(items, sheet_add(ch->id, -1));
                    sheet_dialog_redraw(x, y, ch, label_color, items, buttons);
                    break;
                case DLG_ID_REROLL:
                    if (((uint16_t)flags & DLG_FLAGS_REROLL) != 0) {
                        result = 1;
                    }
                    done = 1;
                    break;
                default: // DLG_ID_OK
                    done = 1;
                    break;
                }
            }
        }
        mouse_cursor_draw();
        drawbuf_present();
    }

    if (((uint16_t)flags & DLG_FLAGS_LAYER) != 0) {
        mouse_cursor_erase();
        gfx_layer_restore(layer);
        gfx_layer_free(layer);
        r.x1 = x;
        r.y1 = y;
        r.x2 = sheet_add(x, DLG_BOX_W);
        r.y2 = sheet_add(y, DLG_BOX_H);
        drawbuf_mark_dirty(&r);
        mouse_cursor_draw();
    }
    gui_controls_free(buttons);
    spell_names_free();
    crew_items_write(items, sheet_add(ch->id, -1));
    mem_free(items, NULL);
    return result;
}

// crew_select's constants (0x3ac34-0x3b33b): the 10 rows of 50-byte blocks, each formatted from
// a 30-byte span of its record (C-4); the box at (90, 16), 155 wide for the list, its saved
// rectangle (90, 16)-(280, 126), its fill and frame (92, 18) 185 x 107, the mark of the frame
// (90, 16)-(278, 126), the title band 180 wide at (91, 21); the controls' ids, places and sizes;
// the list's colours; the slider's range and page; the save buffer's bytes (AD-8); the events and
// codes the loop reads.
enum {
    CREW_ROWS = 10,
    CREW_ROW_BLOCK = 0x32,
    CREW_SPAN = 30,
    CREW_NAME = 26,
    CREW_PASSTHROUGH = 7,
    CREW_BOX_X1 = 0x5A,
    CREW_BOX_Y1 = 0x10,
    CREW_BOX_X2 = 0x5A + 0xBE,
    CREW_BOX_Y2 = 0x10 + 0x6E,
    CREW_LIST_W = 0x9B,
    CREW_FRAME_X = 0x5A + 2,
    CREW_FRAME_Y = 0x10 + 2,
    CREW_FRAME_W = 0x9B + 0x1E,
    CREW_FRAME_H = 0x6B,
    CREW_TITLE_W = 0xB4,
    CREW_TITLE_X = 0x5A + 1,
    CREW_TITLE_Y = 0x10 + 5,
    CREW_ID_EXIT = 0x14,
    CREW_ID_OK = 0x15,
    CREW_ID_UP = 0x16,
    CREW_ID_DOWN = 0x17,
    CREW_ID_LIST = 0x3E9,
    CREW_ID_SLIDER = 0x3EA,
    CREW_GROUP = 0x3EB,
    CREW_BUTTON_Y = 0x10 + 0x5B,
    CREW_BUTTON_W = 0x1E,
    CREW_BUTTON_H = 0x0F,
    CREW_EXIT_X = 0x5A + 4,
    CREW_OK_X = 0x5A + 0x4A,
    CREW_ARROW_X = 0x5A + 0xA3,
    CREW_UP_Y = 0x10 + 0x5A,
    CREW_DOWN_Y = 0x10 + 0x65,
    CREW_ARROW_W = 0x0F,
    CREW_ARROW_H = 7,
    CREW_LIST_X = 0x5A + 4,
    CREW_LIST_Y = 0x10 + 0x0E,
    CREW_LIST_H = 0x48,
    CREW_SLIDER_X = 0x5A + 0x9B + 8,
    CREW_SLIDER_W = 0x0F,
    CREW_SLIDER_FLAGS = 5,
    CREW_SLIDER_MAX = 0x47,
    CREW_SLIDER_PAGE = 9,
    CREW_LIST_COLOR = 0x1E,
    CREW_LIST_MARKED = 1,
    CREW_LIST_CURRENT = 0x14,
    CREW_LIST_CURRENT_MARKED = 4,
    CREW_LIST_BAR = 0x1E,
    CREW_LIST_FONT = 1,
    CREW_SAVE_BYTES = 24000,
    CREW_TYPE_SLIDER = 2,
    CREW_TYPE_LIST = 4,
    CREW_EV_RIGHT_RELEASE = 4,
    CREW_EV_KEY = 6,
    CREW_KEY_ESC = 0x1B,
    CREW_KEY_UP = -0x48,
    CREW_KEY_DOWN = -0x50
};

// The buttons lose their redraw-on-select bit (flags & FFF7h); OK is drawn as the default (state
// bit 1); the slider's state bit 0 is set while its knob is dragged.
#define CREW_BUTTON_FLAGS_KEEP 0xFFF7u
#define CREW_OK_STATE 0x0002u
#define CREW_SLIDER_DRAGGING 0x0001u

// Original: SJ crew_select (OVL04:1114). The count == 0 branches are dead (10 rows always) and
// dropped (CP_99 C-3). The rows format C-4's 30-byte span of each record, the name's 26 bytes then
// race, gender, STR and INT, which "%-30.30s" read past a name without a NUL, so every row is the
// original's. The box's background goes into g_save_buffer through a layer of 24,000 bytes after
// the push (AD-8, GD-1.0.1 PD-23). The control ids are compared as the original's unsigned words;
// the GUI_RESULT starts zeroed, which no read can tell from the original's unset words (C-5).
int16_t crew_select(CHARACTER *crew, const char *title, int16_t unused)
{
    SJ_TRACE_FN();
    (void)unused;
    char *names[CREW_ROWS];
    kbd_set_passthrough(CREW_PASSTHROUGH);
    for (int i = 0; i < CREW_ROWS; i++) {
        names[i] = mem_alloc(str_slct_plyr, CREW_ROW_BLOCK);
        if (names[i] == NULL) {
            error_exit(0x2AC);
        }
        const CHARACTER *c = &crew[i];
        char span[CREW_SPAN + 1];
        memcpy(span, c->name, CREW_NAME);
        span[CREW_NAME] = (char)c->race;
        span[CREW_NAME + 1] = (char)c->gender;
        span[CREW_NAME + 2] = (char)c->abilities[0];
        span[CREW_NAME + 3] = (char)c->abilities[1];
        span[CREW_SPAN] = '\0';
        snprintf(names[i], CREW_ROW_BLOCK, str_crew_select_s_fmt, span);
    }

    mouse_hide();
    save_buffer_push();
    GFX_LAYER layer;
    memset(&layer, 0, sizeof layer);
    layer.pixels = g_save_buffer;
    layer.size = CREW_SAVE_BYTES;
    gfx_layer_save(CREW_BOX_X1, CREW_BOX_Y1, CREW_BOX_X2, CREW_BOX_Y2, &layer);
    RECT r = {CREW_FRAME_X, CREW_FRAME_Y, CREW_FRAME_X + CREW_FRAME_W - 1,
              CREW_FRAME_Y + CREW_FRAME_H - 1};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = CREW_FRAME_X;
    frame.y = CREW_FRAME_Y;
    frame.w = CREW_FRAME_W;
    frame.h = CREW_FRAME_H;
    gui_draw_frame(&frame, g_gui_color_dark, g_gui_color_light, 1);
    r.x1 = (int16_t)(r.x1 - 2);
    r.y1 = (int16_t)(r.y1 - 2);
    r.x2 = (int16_t)(r.x2 + 2);
    r.y2 = (int16_t)(r.y2 + 2);
    drawbuf_mark_dirty(&r);
    gui_draw_title(CREW_TITLE_W, CREW_TITLE_X, CREW_TITLE_Y, title);

    GUI_SLIDER slider_rec;
    memset(&slider_rec, 0, sizeof slider_rec);
    slider_rec.min = 0;
    slider_rec.max = CREW_SLIDER_MAX;
    slider_rec.knob_start = 0;
    GUI_SCALE scale;
    memset(&scale, 0, sizeof scale);
    scale.page = CREW_SLIDER_PAGE;
    gui_slider_scale_init(&scale, CREW_ROWS, &slider_rec);
    GADGET slider;
    memset(&slider, 0, sizeof slider);
    slider.id = CREW_ID_SLIDER;
    slider.type = CREW_TYPE_SLIDER;
    slider.x = CREW_SLIDER_X;
    slider.y = CREW_LIST_Y;
    slider.w = CREW_SLIDER_W;
    slider.h = CREW_LIST_H;
    slider.color = sheet_add(g_gui_color_face, 2);
    slider.flags |= CREW_SLIDER_FLAGS;
    slider.data = &slider_rec;
    GADGET *exit_button =
        gui_button_create(CREW_ID_EXIT, CREW_GROUP, CREW_EXIT_X, CREW_BUTTON_Y, CREW_BUTTON_W,
                          CREW_BUTTON_H, 'X', str_crew_select_exit);
    exit_button->flags &= CREW_BUTTON_FLAGS_KEEP;
    GADGET *ok = gui_button_create(CREW_ID_OK, CREW_GROUP, CREW_OK_X, CREW_BUTTON_Y, CREW_BUTTON_W,
                                   CREW_BUTTON_H, 'O', str_crew_select_ok);
    exit_button->next = ok;
    ok->flags &= CREW_BUTTON_FLAGS_KEEP;
    ok->state |= CREW_OK_STATE;
    GADGET *up = gui_button_create(CREW_ID_UP, CREW_GROUP, CREW_ARROW_X, CREW_UP_Y, CREW_ARROW_W,
                                   CREW_ARROW_H, 'U', str_guiup_msh);
    ok->next = up;
    up->flags &= CREW_BUTTON_FLAGS_KEEP;
    GADGET *down = gui_button_create(CREW_ID_DOWN, CREW_GROUP, CREW_ARROW_X, CREW_DOWN_Y,
                                     CREW_ARROW_W, CREW_ARROW_H, 'D', str_guidown_msh);
    up->next = down;
    down->flags &= CREW_BUTTON_FLAGS_KEEP;

    int16_t result = -1;
    GUI_LIST list_rec;
    memset(&list_rec, 0, sizeof list_rec);
    list_rec.color = CREW_LIST_COLOR;
    list_rec.color_marked = CREW_LIST_MARKED;
    list_rec.color_current = CREW_LIST_CURRENT;
    list_rec.color_current_marked = CREW_LIST_CURRENT_MARKED;
    list_rec.bar_color = CREW_LIST_BAR;
    list_rec.font = CREW_LIST_FONT;
    font_set(g_font_normal);
    list_rec.row_height = (int16_t)(g_font->height + 2);
    list_rec.count = CREW_ROWS;
    list_rec.top = 0;
    list_rec.current = 0;
    list_rec.marks = &result;
    list_rec.items = names;
    GADGET list;
    memset(&list, 0, sizeof list);
    list.id = CREW_ID_LIST;
    list.type = CREW_TYPE_LIST;
    list.x = CREW_LIST_X;
    list.y = CREW_LIST_Y;
    list.w = CREW_LIST_W;
    list.h = CREW_LIST_H;
    list.flags = 0;
    list.color = g_gui_color_face;
    list.data = &list_rec;
    list.next = &slider;
    slider.next = exit_button;
    gui_draw_controls(&list);
    mouse_show();
    drawbuf_present();
    gui_dispatch(&list, NULL, NULL, -1);

    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    int16_t done = 0;
    int32_t last = 0; // [DR-1.0.1 #275] a row (CP_275 D-16)
    while (done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (code == CREW_KEY_ESC || ev.type == CREW_EV_RIGHT_RELEASE) {
                result = -1;
                break; // straight to the exit, without this pass's cursor and present
            }
        }
        if (code == 0 && g_gui_state == 0) {
            mouse_cursor_draw();
            drawbuf_present();
            continue;
        }
        while (gui_dispatch(&list, &res, &ev, list.id) != 0) {
            uint16_t id = (uint16_t)res.id;
            if (id == CREW_ID_DOWN || id == CREW_ID_UP) {
                ev.type = CREW_EV_KEY;
                ev.code = id == CREW_ID_DOWN ? CREW_KEY_DOWN : CREW_KEY_UP;
                continue;
            }
            if (id == CREW_ID_EXIT) {
                done = 1;
                result = -1;
            } else if (id == CREW_ID_OK) {
                done = 1;
                // [DR-1.0.1 #275] The 16-bit result of a 10-row list (CP_275 D-16): lossless.
                result = (int16_t)list_rec.current;
            } else if (id == CREW_ID_LIST) {
                if (res.value != 0) {
                    done = 1;
                    result = (int16_t)list_rec.current; // [DR-1.0.1 #275] as OK's
                }
            } else if (id == CREW_ID_SLIDER) {
                if ((slider.state & CREW_SLIDER_DRAGGING) == 0) {
                    gui_slider_scroll_list(&scale, &slider_rec, &list);
                } else {
                    while ((slider.state & CREW_SLIDER_DRAGGING) != 0) {
                        input_get(&ev);
                        gui_slider_handle(&slider, &res, &ev);
                        gui_slider_scroll_list(&scale, &slider_rec, &list);
                    }
                    gui_dispatch(&list, NULL, NULL, -1);
                }
            }
            break;
        }
        if ((uint16_t)res.id != CREW_ID_SLIDER && list_rec.current != last) {
            gui_slider_sync(&scale, &slider, &list);
        }
        last = list_rec.current;
        mouse_cursor_draw();
        drawbuf_present();
    }

    for (int i = 0; i < CREW_ROWS; i++) {
        mem_free(names[i], NULL);
    }
    gui_controls_free(exit_button);
    mouse_cursor_erase();
    gui_dispatch(NULL, NULL, NULL, -1);
    gfx_layer_restore(&layer);
    save_buffer_pop();
    RECT box = {CREW_BOX_X1, CREW_BOX_Y1, CREW_BOX_X2, CREW_BOX_Y2};
    drawbuf_mark_dirty(&box);
    g_drawbuf_erase_enabled = 1;
    mouse_cursor_draw();
    kbd_set_passthrough(0);
    return result;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
