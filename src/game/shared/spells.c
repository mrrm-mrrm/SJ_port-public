// [DR-1.0.1 #101] game/shared's spell module (TA-1.0.1.4 §4.5, AD-1, AD-9 (k); GD-1.0.1 PD-65;
// coding plan CP_101 D-1-D-7): SJ_decomp src/common/spells.c (SJ OVL03, OTC OVL04, SF3 OVL22), its
// eight functions in the original's order, their tables, texts and geometry const data.
// Behaviour: SJ_decomp docs/game/items-spells.md, read with the disassembly (work/xmatch/
// disasm_sj.txt 0x378d0-0x39b1f), which fixes what TA-1.0.1.4 §4.5's clarification of 2026-11-11
// states (CP_101 C-1-C-6). The tables are the binary's one DGROUP run 0652-077B, byte for byte
// (work/flat/SJ.bin), read as the original reads them, so a level-11 read past a max table takes
// the next table's first byte (GD-1.0.1 RL-5); a place past the run, and the seven other accesses
// the original made outside what it addressed, are FATAL_PORT before the access (AD-9 (k)). The
// per-level counts of spell levels 5-9, which the original never set, are 0 (GD-1.0.1 PD-65). The
// texts are the binary's (SJ DGROUP 077C-08F8; its dead "NONE" dropped).
#include "game/shared/shared.h"

#include "engine/draw/draw.h"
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
#include <stdio.h>
#include <string.h>

// Every copy below is of a text whose length is checked first into a buffer sized for it, as the
// original's strcpy and strcat; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// SJ DGROUP 0652-077B: the mage's maximum spell level by level (11), spells per level (12 rows of
// 9), the cleric's maximum (11) and spells per level (12 x 9), the mage's and the cleric's spell
// ranges (5 pairs each), the heal points by level (12) and the cleric's wisdom bonus (7 rows of 4).
static const uint8_t g_spell_tables[298] = {
    0x01, 0x01, 0x02, 0x02, 0x03, 0x03, 0x04, 0x04, 0x05, 0x05, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
    0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x04, 0x02, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x03, 0x02, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x04, 0x03, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x03, 0x03, 0x02,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x03, 0x02, 0x02, 0x00, 0x00, 0x00, 0x00, 0x04, 0x04,
    0x04, 0x03, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x02, 0x02, 0x03, 0x03, 0x04, 0x04, 0x05,
    0x05, 0x06, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
    0x03, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x03, 0x03, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x03, 0x03, 0x02, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x04, 0x04, 0x03, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x04, 0x05, 0x03, 0x03,
    0x02, 0x00, 0x00, 0x00, 0x00, 0x05, 0x06, 0x03, 0x03, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x13,
    0x13, 0x23, 0x23, 0x32, 0x32, 0x3F, 0x3F, 0x45, 0x00, 0x07, 0x07, 0x0F, 0x0F, 0x18, 0x18, 0x1F,
    0x1F, 0x25, 0x01, 0x10, 0x20, 0x26, 0x30, 0x32, 0x34, 0x36, 0x54, 0x6E, 0xA0, 0xAA, 0x01, 0x00,
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01};

// The tables' places in the run (DGROUP address - 0652h) and its length.
enum {
    SPL_MAGE_MAX = 0x000,         // 0652
    SPL_MAGE_PER_LEVEL = 0x00B,   // 065D
    SPL_CLERIC_MAX = 0x077,       // 06C9
    SPL_CLERIC_PER_LEVEL = 0x082, // 06D4
    SPL_MAGE_RANGES = 0x0EE,      // 0740
    SPL_CLERIC_RANGES = 0x0F8,    // 074A
    SPL_HEAL_POINTS = 0x102,      // 0754
    SPL_WISDOM_BONUS = 0x10E,     // 0760
    SPL_TABLES = 298
};

// SJ DGROUP 077C-08F8: the confirm text, the blocks' names, the formats and the screens' texts.
static const char str_heal_all_officers[] = "HEAL ALL OFFICERS?";
static const char str_item_identify_screen_view_itm_mn[] = "view itm mn";
static const char str_item_identify_screen_use_itm[] = "use itm";
static const char str_item_identify_screen_s_fmt[] = "%-25.25s";
static const char str_itemget[] = "itemget";
static const char str_select_item_to_id[] = "SELECT ITEM TO ID";
static const char str_s_has_no_items_to_be_ided_fmt[] = "%s HAS NO ITEMS TO BE ID'ED";
static const char str_its_a_s_fmt[] = "ITS A %s";
static const char str_may_only_id_one_item_per_day[] = "MAY ONLY ID ONE ITEM PER DAY";
static const char str_player_to_do_id_for[] = "PLAYER TO DO ID FOR";
static const char str_view_spell[] = "view spell";
static const char str_level_1_spells[] = "LEVEL 1 SPELLS:";
static const char str_spell_list_memorized_s_x_d_fmt[] = "  %sx%d";
static const char str_spell_list_memorized_s_fmt[] = "  %s";
static const char str_level_d_spells_fmt[] = "LEVEL %d SPELLS:";
static const char str_spell_list_memorized_d_fmt[] = "%d ";
static const char str_study_spell[] = "study spell";
static const char str_splbook[] = "splbook";
static const char str_spells_studied[] = "SPELLS STUDIED:";
static const char str_that_spell_is_too_high_level[] = "THAT SPELL IS TOO HIGH LEVEL";
static const char str_memorized_max_level_d_spells_fmt[] = "MEMORIZED MAX LEVEL %d SPELLS";
static const char str_spllook[] = "spllook";
static const char str_spells_cast[] = "SPELLS CAST:";
static const char str_may_not_cast_when_injured[] = "MAY NOT CAST WHEN INJURED";
static const char str_study_spells[] = "STUDY SPELLS";

// The rules' constants (0x378d0-0x387e8): the confirm's and the messages' colour, the party's
// officers, the hit points that count as alive, the heal table's rows, the wisdom rows and
// columns; the classes; the spell levels a builder lists, the lines' blocks and the most lines a
// builder makes (1 + 69 + 8); the summary's numbers.
enum {
    SPL_BOX_COLOR = 0x20,
    SPL_CREW = 10,
    SPL_HP_DEAD = -10,
    SPL_HEAL_LEVELS = 12,
    SPL_WIS_BASE = 12,
    SPL_WIS_ROWS = 7,
    SPL_WIS_COLUMNS = 4,
    SPL_BONUS = 10,
    SPL_CLASS_CLERIC = 0x01,
    SPL_CLASS_PALADIN = 0x08,
    SPL_CLASS_MAGE = 0x20,
    SPL_PALADIN_LEVELS = 8,
    SPL_LEVELS = 5,
    SPL_PER_LEVEL_ROW = 9,
    SPL_LINE_BLOCK = 0x23,
    SPL_HEADER_BLOCK = 0x32,
    SPL_ID_HEADER = 0xFF,
    SPL_LINES = 78,
    SPL_SUMMARY_MAX = 7,
    SPL_STUDY_SUMMARY = 20,
    SPL_CAST_SUMMARY = 50,
    SPL_MAGE_SPELLS = 69,
    SPL_CLERIC_SPELLS = 37,
    SPL_ERROR_MEMORIZED_LINE = 0x1EA,
    SPL_ERROR_STUDYABLE_LINE = 0x259
};

// The ITEM bits and fields the identification reads: flags bit 0 identified; the 16 slots, the
// row blocks, the name fields and a member's name.
enum {
    SPL_ITEM_IDENTIFIED = 0x0001,
    SPL_SLOTS = 16,
    SPL_ROW_BLOCK = 0x1E,
    SPL_ITEM_NAME = 31,
    SPL_CREW_NAME = 26,
    SPL_ERROR_ITEMS = 0xA1
};

// The dialogs' geometry (0x379bc-0x39b1f), offsets from (x, y): the box and its layer
// (x + 8Ch, y + 78h); the panel (x + 2, y + 2) 87h x 74h with flags 40h; the title band 84h wide
// at (x, y + 4); the list at (x + 6, y + 0Eh) 6Ch wide with its colours and font; the slider at
// (x + 76h, y + 0Eh) 0Fh wide, colour face + 2, flags 5; the identification's place (0B5h, 0),
// list height, slider maximum and page; the study and cast screens' height, maximum and page, their
// labels at (x + 9, y + 5Ch), the summaries at x + 4Fh and x + 45h in 0Fh, the study's summary
// fill (x + 4Eh, y + 5Ah)-(x + 80h, y + 64h); the ids, the types and the events the loops read.
enum {
    SPL_BOX_W = 0x8C,
    SPL_BOX_H = 0x78,
    SPL_PANEL_X = 2,
    SPL_PANEL_Y = 2,
    SPL_PANEL_W = 0x87,
    SPL_PANEL_H = 0x74,
    SPL_PANEL_FLAGS = 0x40,
    SPL_TITLE_W = 0x84,
    SPL_TITLE_Y = 4,
    SPL_LIST_X = 6,
    SPL_LIST_Y = 0x0E,
    SPL_LIST_W = 0x6C,
    SPL_SLIDER_X = 0x76,
    SPL_SLIDER_W = 0x0F,
    SPL_SLIDER_FLAGS = 5,
    SPL_LIST_COLOR = 0x1E,
    SPL_LIST_MARKED = 1,
    SPL_LIST_CURRENT = 0x14,
    SPL_LIST_CURRENT_MARKED = 4,
    SPL_LIST_BAR = 0x1E,
    SPL_LIST_FONT = 1,
    SPL_LIST_MARKABLE = 1,
    SPL_ID_X = 0xB5,
    SPL_ID_Y = 0,
    SPL_ID_LIST_H = 0x39,
    SPL_ID_SLIDER_MAX = 0x38,
    SPL_ID_PAGE = 7,
    SPL_BOOK_LIST_H = 0x48,
    SPL_BOOK_SLIDER_MAX = 0x47,
    SPL_BOOK_PAGE = 9,
    SPL_LABEL_X = 9,
    SPL_LABEL_Y = 0x5C,
    SPL_STUDY_SUMMARY_X = 0x4F,
    SPL_CAST_SUMMARY_X = 0x45,
    SPL_SUMMARY_COLOR = 0x0F,
    SPL_FILL_X1 = 0x4E,
    SPL_FILL_Y1 = 0x5A,
    SPL_FILL_X2 = 0x80,
    SPL_FILL_Y2 = 0x64,
    SPL_PASSTHROUGH = 7,
    SPL_TYPE_BUTTON = 1,
    SPL_TYPE_SLIDER = 2,
    SPL_TYPE_LIST = 4,
    SPL_ID_ADD = 0x14,
    SPL_ID_SUB = 0x15,
    SPL_ID_CANCEL = 0x16,
    SPL_ID_EXIT = 0x17,
    SPL_ID_CAST = 0x14,
    SPL_ID_STUDY = 0x15,
    SPL_ID_CAST_EXIT = 0x16,
    SPL_ID_PICK_CANCEL = 0x14,
    SPL_ID_PICK_OK = 0x15,
    SPL_ID_LIST = 0x3E9,
    SPL_ID_SLIDER = 0x3EA,
    SPL_EV_RIGHT_RELEASE = 4,
    SPL_KEY_ESC = 0x1B
};

// The flags the screens test: bit 1 saves and restores the box's background, bit 3 disables CAST;
// the slider's dragging state bit.
#define SPL_FLAGS_LAYER 0x02u
#define SPL_FLAGS_NO_CAST 0x08u
#define SPL_SLIDER_DRAGGING 0x0001u

// A 16-bit word read as signed without C's implementation-defined conversion (inventory.c's
// inv_s16).
static int16_t spl_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// The original's 16-bit add of a coordinate and an offset, its wrap explicit.
static int16_t spl_add(int16_t a, int16_t b)
{
    return spl_s16((uint16_t)((uint16_t)a + (uint16_t)b));
}

// A byte of the tables' run at place at, as the original read DGROUP. AD-9 (k) item 3: a place
// past 077B, where the original read the strings after the run, is FATAL_PORT fn first.
static uint8_t spell_table(const char *fn, unsigned at)
{
    if (at >= SPL_TABLES) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return g_spell_tables[at];
}

// A block the original wrote through without a NULL check (AD-9 (k) item 4): NULL is FATAL_PORT
// fn.
static char *spl_block(const char *name, uint32_t size, const char *fn)
{
    char *b = mem_alloc(name, size);
    if (b == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return b;
}

// A spell line into its 35-byte block: "  %s" below a count of 2, else "  %sx%d". AD-9 (k) item 5:
// a line of 35 characters or more, which overran the block, is FATAL_PORT fn first.
static void spl_line(const char *fn, char *block, const char *name, unsigned count)
{
    char text[64];
    int n = count < 2
                ? snprintf(text, sizeof text, str_spell_list_memorized_s_fmt, name)
                : snprintf(text, sizeof text, str_spell_list_memorized_s_x_d_fmt, name, (int)count);
    if (n < 0 || n >= SPL_LINE_BLOCK) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    memcpy(block, text, (size_t)n + 1);
}

// The study screen's summary: "%d " of each count below the maximum spell level of the max table
// at the caster's level (capped at 7) through g_sprintf_buf into the 20-byte buffer. AD-9 (k) item
// 6: a text that would overrun the buffer is FATAL_PORT "spell_study_screen" first.
static void spl_study_summary(char summary[SPL_STUDY_SUMMARY], const CHARACTER *caster,
                              unsigned max_table, const uint8_t *counts)
{
    summary[0] = '\0';
    unsigned max = spell_table("spell_study_screen", max_table + caster->level);
    if (max > SPL_SUMMARY_MAX) {
        max = SPL_SUMMARY_MAX;
    }
    for (unsigned i = 0; i < max; i++) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_list_memorized_d_fmt,
                 (int)counts[i]);
        size_t have = strlen(summary);
        size_t add = strlen(g_sprintf_buf);
        if (have + add >= SPL_STUDY_SUMMARY) {
            proc_fatal(FATAL_PORT, 0, "spell_study_screen");
        }
        memcpy(summary + have, g_sprintf_buf, add + 1);
    }
}

// Original: SJ spell_heal_all (OVL03:0000). Rounds of the level's pool over the 10 officers until
// a round heals nobody, that round counted (CP_101 C-2): an officer above -10 hp whose need (the
// 16-bit max - hp) is above 0 is healed fully; a need above the pool left empties the pool and ends
// the round. AD-9 (k) item 1: a level of 12 or more, which read past the original's 12-byte stack
// copy of the table, is FATAL_PORT before the read; the dead rounds != 0 test is dropped.
void spell_heal_all(CHARACTER *caster)
{
    SJ_TRACE_FN();
    if (gui_confirm_box(str_heal_all_officers, SPL_BOX_COLOR) == 0) {
        return;
    }
    int16_t rounds = 0;
    int16_t healed = 0;
    do {
        healed = 0;
        if (caster->level >= SPL_HEAL_LEVELS) {
            proc_fatal(FATAL_PORT, 0, "spell_heal_all");
        }
        uint16_t pool = g_spell_tables[SPL_HEAL_POINTS + caster->level];
        rounds = spl_add(rounds, 1);
        for (int i = 0; i < SPL_CREW && pool != 0; i++) {
            CHARACTER *m = &g_party.crew[i];
            if (m->hp <= SPL_HP_DEAD) {
                continue;
            }
            int16_t need = spl_s16((uint16_t)((uint16_t)m->hp_max - (uint16_t)m->hp));
            if (need <= 0) {
                continue;
            }
            healed = 7;
            if (need > (int16_t)pool) {
                m->hp = spl_add(m->hp, need);
                pool = 0;
            } else {
                pool = (uint16_t)(pool - (uint16_t)need);
                m->hp = m->hp_max;
            }
        }
    } while (healed != 0);
    g_heal_days = rounds;
}

// A dialog's controls: the slider's record, scale and control, the list's record and control, the
// buttons of its .BTN file.
typedef struct SplDialog {
    GUI_SLIDER slider_rec;
    GUI_SCALE scale;
    GADGET slider;
    GUI_LIST list_rec;
    GADGET list;
    GADGET *buttons;
} SplDialog;

// What differs between the three dialogs' lists: height, slider maximum, page and markability.
typedef struct SplShape {
    int16_t list_h, slider_max, page, markable;
} SplShape;

static const SplShape spl_identify_shape = {SPL_ID_LIST_H, SPL_ID_SLIDER_MAX, SPL_ID_PAGE, 0};
static const SplShape spl_study_shape = {SPL_BOOK_LIST_H, SPL_BOOK_SLIDER_MAX, SPL_BOOK_PAGE, 1};
static const SplShape spl_cast_shape = {SPL_BOOK_LIST_H, SPL_BOOK_SLIDER_MAX, SPL_BOOK_PAGE, 0};

// The dialog at (x, y) in the original's order: the panel; the buttons of btn moved to (x, y),
// coloured color with hot colour 0; the title; the slider; the list over lines and marks, chained
// list, slider, buttons; then drawn. AD-9 (k) item 8: a control without a button record, whose
// colour the original wrote through its data pointer, is FATAL_PORT fn first (btn_load never
// returns NULL, so the original's error_exit is dead and dropped: CP_101 C-8).
static void spl_dialog_open(SplDialog *d, const char *fn, const char *btn, int16_t x, int16_t y,
                            int16_t color, const char *title, const SplShape *shape, int16_t count,
                            char **lines, int16_t *marks)
{
    memset(d, 0, sizeof *d);
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = spl_add(x, SPL_PANEL_X);
    panel.y = spl_add(y, SPL_PANEL_Y);
    panel.w = SPL_PANEL_W;
    panel.h = SPL_PANEL_H;
    panel.flags = SPL_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    d->buttons = btn_load(btn);
    for (GADGET *g = d->buttons; g != NULL; g = g->next) {
        if (g->type != SPL_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        GUI_BUTTON *b = g->data;
        // [DR-1.0.1 #109] F-1: the original's zero goes to the record's unused word +12h, not to
        // the hot colour +14h, which keeps the file's value (0x37bc5, 0x38a4e, 0x3954d;
        // SJ:platform/gui.md). The port's GUI_BUTTON has no field for that word
        // (gui_read_button), so the store has no counterpart.
        b->color = color;
        g->x = spl_add(g->x, x);
        g->y = spl_add(g->y, y);
    }
    gui_draw_title(SPL_TITLE_W, x, spl_add(y, SPL_TITLE_Y), title);

    d->slider_rec.min = 0;
    d->slider_rec.max = shape->slider_max;
    d->slider_rec.knob_start = 0;
    d->scale.page = shape->page;
    gui_slider_scale_init(&d->scale, count, &d->slider_rec);
    d->slider.id = SPL_ID_SLIDER;
    d->slider.type = SPL_TYPE_SLIDER;
    d->slider.x = spl_add(x, SPL_SLIDER_X);
    d->slider.y = spl_add(y, SPL_LIST_Y);
    d->slider.w = SPL_SLIDER_W;
    d->slider.h = shape->list_h;
    d->slider.color = spl_add(g_gui_color_face, 2);
    d->slider.flags |= SPL_SLIDER_FLAGS;
    d->slider.data = &d->slider_rec;
    d->list_rec.color = SPL_LIST_COLOR;
    d->list_rec.color_marked = SPL_LIST_MARKED;
    d->list_rec.color_current = SPL_LIST_CURRENT;
    d->list_rec.color_current_marked = SPL_LIST_CURRENT_MARKED;
    d->list_rec.bar_color = SPL_LIST_BAR;
    d->list_rec.font = SPL_LIST_FONT;
    font_set(g_font_normal);
    d->list_rec.row_height = (int16_t)(g_font->height + 2);
    d->list_rec.count = count;
    d->list_rec.top = 0;
    d->list_rec.current = 0;
    d->list_rec.marks = marks;
    d->list_rec.items = lines;
    d->list.id = SPL_ID_LIST;
    d->list.type = SPL_TYPE_LIST;
    d->list.x = spl_add(x, SPL_LIST_X);
    d->list.y = spl_add(y, SPL_LIST_Y);
    d->list.w = SPL_LIST_W;
    d->list.h = shape->list_h;
    d->list.flags = 0;
    if (shape->markable != 0) {
        d->list.state |= SPL_LIST_MARKABLE;
    }
    d->list.color = g_gui_color_face;
    d->list.data = &d->list_rec;
    d->list.next = &d->slider;
    d->slider.next = d->buttons;
    gui_draw_controls(&d->list);
}

// The slider (3EAh): a click scrolls the list; a drag first resets the dispatcher, then follows the
// knob until the release (inventory.c's inv_slider).
static void spl_slider(SplDialog *d, GUI_RESULT *res, INPUT_EVENT *ev)
{
    if ((d->slider.state & SPL_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&d->scale, &d->slider_rec, &d->list);
        return;
    }
    gui_dispatch(NULL, NULL, NULL, -1);
    while ((d->slider.state & SPL_SLIDER_DRAGGING) != 0) {
        input_get(ev);
        gui_slider_handle(&d->slider, res, ev);
        gui_slider_scroll_list(&d->scale, &d->slider_rec, &d->list);
    }
    gui_dispatch(&d->list, NULL, NULL, -1);
}

// The knob synced after any result but the slider's when the current row moved.
// [DR-1.0.1 #275] *last a row (CP_275 D-16).
static void spl_sync(SplDialog *d, const GUI_RESULT *res, int32_t *last)
{
    if ((uint16_t)res->id != SPL_ID_SLIDER && d->list_rec.current != *last) {
        gui_slider_sync(&d->scale, &d->slider, &d->list);
    }
    *last = d->list_rec.current;
}

// The box's rectangle (x, y)-(x + 8Ch, y + 78h).
static RECT spl_box(int16_t x, int16_t y)
{
    RECT r = {x, y, spl_add(x, SPL_BOX_W), spl_add(y, SPL_BOX_H)};
    return r;
}

// Original: SJ item_identify_screen (OVL03:00EC). As CP_101 C-3: rows only from the slots below
// the number of items carried; one game_poll per pass, without a tick wait; the pass-through set to
// 7 and never reset, the dispatcher not reset at the exit. The result is the original's SI: 0 after
// an identification, 1 for CANCEL or no item, else the code of the ESC or right release that left.
// The box at (0B5h, 0), whose layer reads past column 319 as C3's linear layer does. AD-9 (k): an
// unchecked row block (item 4), and a name with no NUL in its field for the two messages (item 7),
// are FATAL_PORT first.
int16_t item_identify_screen(int16_t officer)
{
    SJ_TRACE_FN();
    ITEM *items =
        mem_alloc(str_item_identify_screen_view_itm_mn, (uint32_t)(SPL_SLOTS * sizeof(ITEM)));
    if (items == NULL) {
        error_exit(SPL_ERROR_ITEMS);
    }
    crew_items_read(items, officer);
    int16_t carried = 0;
    for (int i = 0; i < SPL_SLOTS; i++) {
        if (items[i].id != 0) {
            carried++;
        }
    }
    kbd_set_passthrough(SPL_PASSTHROUGH);
    int16_t count = 0;
    uint8_t slots[SPL_SLOTS];
    char *rows[SPL_SLOTS];
    memset(slots, 0, sizeof slots);
    memset(rows, 0, sizeof rows);
    for (int16_t i = 0; i < carried; i++) {
        if (items[i].id != 0 && (items[i].flags & SPL_ITEM_IDENTIFIED) == 0) {
            rows[count] =
                spl_block(str_item_identify_screen_use_itm, SPL_ROW_BLOCK, "item_identify_screen");
            slots[count] = (uint8_t)i;
            snprintf(rows[count], SPL_ROW_BLOCK, str_item_identify_screen_s_fmt,
                     items[i].generic_name);
            count++;
        }
    }
    int16_t si = 1;
    int16_t chosen = 0;
    if (count == 0) {
        const char *name = g_party.crew[officer].name;
        if (memchr(name, '\0', SPL_CREW_NAME) == NULL) {
            proc_fatal(FATAL_PORT, 0, "item_identify_screen");
        }
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_s_has_no_items_to_be_ided_fmt, name);
        gui_message_box(g_sprintf_buf, SPL_BOX_COLOR, 0, 0);
    } else {
        mouse_hide();
        GFX_LAYER *layer =
            gfx_layer_save(SPL_ID_X, SPL_ID_Y, SPL_ID_X + SPL_BOX_W, SPL_ID_Y + SPL_BOX_H, NULL);
        RECT box = spl_box(SPL_ID_X, SPL_ID_Y);
        drawbuf_mark_dirty(&box);
        SplDialog d;
        int16_t mark = 0; // the list's one mark word: the list is not markable
        spl_dialog_open(&d, "item_identify_screen", str_itemget, SPL_ID_X, SPL_ID_Y, SPL_BOX_COLOR,
                        str_select_item_to_id, &spl_identify_shape, count, rows, &mark);
        mouse_show();
        drawbuf_present();
        gui_dispatch(&d.list, NULL, NULL, -1);

        GUI_RESULT res;
        memset(&res, 0, sizeof res);
        INPUT_EVENT ev;
        memset(&ev, 0, sizeof ev);
        int16_t done = 0;
        int32_t last = 0; // [DR-1.0.1 #275] a row (CP_275 D-16)
        while (done == 0) {
            game_poll();
            mouse_cursor_erase();
            si = 0;
            if (input_get(&ev) != 0) {
                si = ev.code;
                if (si == SPL_KEY_ESC || ev.type == SPL_EV_RIGHT_RELEASE) {
                    break; // straight to the exit, the event's code the result
                }
            }
            if (si != 0 || g_gui_state != 0) {
                if (gui_dispatch(&d.list, &res, &ev, d.list.id) != 0) {
                    switch ((uint16_t)res.id) {
                    case SPL_ID_LIST:
                        if (res.value != 0) {
                            chosen = slots[d.list_rec.current];
                            done = 1;
                            si = 0;
                        }
                        break;
                    case SPL_ID_PICK_CANCEL:
                        done = 1;
                        si = 1;
                        break;
                    case SPL_ID_PICK_OK:
                        chosen = slots[d.list_rec.current];
                        done = 1;
                        si = 0;
                        break;
                    case SPL_ID_SLIDER:
                        spl_slider(&d, &res, &ev);
                        break;
                    default:
                        break;
                    }
                }
                spl_sync(&d, &res, &last);
            }
            mouse_cursor_draw();
            drawbuf_present();
        }
        for (int i = 0; i < count; i++) {
            mem_free(rows[i], NULL);
        }
        mouse_hide();
        gui_controls_free(d.buttons);
        drawbuf_mark_dirty(&box);
        mouse_show();
        drawbuf_present();
        mouse_cursor_erase();
        gfx_layer_restore(layer);
        gfx_layer_free(layer);
        box = spl_box(SPL_ID_X, SPL_ID_Y);
        drawbuf_mark_dirty(&box);
        mouse_cursor_draw();
    }
    if (si == 0) {
        ITEM *it = &items[chosen];
        it->flags |= SPL_ITEM_IDENTIFIED;
        if (memchr(it->name, '\0', SPL_ITEM_NAME) == NULL) {
            proc_fatal(FATAL_PORT, 0, "item_identify_screen");
        }
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_its_a_s_fmt, it->name);
        gui_message_box(g_sprintf_buf, SPL_BOX_COLOR, 0, 0);
        crew_items_write(items, officer);
    }
    mem_free(items, NULL);
    return si;
}

// Original: SJ spell_identify (OVL03:07DA). For class 20h only: once a day (identify_used, any
// nonzero word), the officer picked and identify_used set when the screen returns 0.
void spell_identify(CHARACTER *caster)
{
    SJ_TRACE_FN();
    if (caster->class_bits != SPL_CLASS_MAGE) {
        return;
    }
    if (caster->identify_used != 0) {
        gui_message_box(str_may_only_id_one_item_per_day, SPL_BOX_COLOR, 0, 0);
        return;
    }
    int16_t officer = crew_select(g_party.crew, str_player_to_do_id_for, 0);
    if (officer != -1 && item_identify_screen(officer) == 0) {
        caster->identify_used = 1;
    }
}

// A builder's class: class bit 5 the mage's ranges, memorized counts, book, names and tables,
// else the cleric's.
typedef struct SplClass {
    unsigned ranges, max, per_level;
    const uint8_t *memorized, *book;
    char *const *names;
} SplClass;

static SplClass spl_class(const CHARACTER *caster)
{
    SplClass c;
    if ((caster->class_bits & SPL_CLASS_MAGE) != 0) {
        c.ranges = SPL_MAGE_RANGES;
        c.max = SPL_MAGE_MAX;
        c.per_level = SPL_MAGE_PER_LEVEL;
        c.memorized = caster->mage_memorized;
        c.book = caster->mage_spellbook;
        c.names = g_mage_spell_names;
    } else {
        c.ranges = SPL_CLERIC_RANGES;
        c.max = SPL_CLERIC_MAX;
        c.per_level = SPL_CLERIC_PER_LEVEL;
        c.memorized = caster->cleric_memorized;
        c.book = caster->cleric_spells;
        c.names = g_cleric_spell_names;
    }
    return c;
}

// A builder's first line, "LEVEL 1 SPELLS:" in an unchecked block (AD-9 (k) item 4), id FFh.
static void spl_title_line(char **lines, uint8_t *ids, const char *block_name, const char *fn)
{
    lines[0] = spl_block(block_name, SPL_LINE_BLOCK, fn);
    memcpy(lines[0], str_level_1_spells, sizeof str_level_1_spells);
    ids[0] = SPL_ID_HEADER;
}

// After spell levels 0-3: an empty line and "LEVEL <level + 2> SPELLS:" in unchecked blocks
// (AD-9 (k) item 4), ids FFh; the next line's index.
static int16_t spl_header_lines(char **lines, uint8_t *ids, int16_t n, unsigned level,
                                const char *block_name, const char *fn)
{
    lines[n] = spl_block(block_name, SPL_LINE_BLOCK, fn);
    lines[n][0] = '\0';
    ids[n] = SPL_ID_HEADER;
    lines[n + 1] = spl_block(block_name, SPL_HEADER_BLOCK, fn);
    snprintf(lines[n + 1], SPL_HEADER_BLOCK, str_level_d_spells_fmt, (int)level + 2);
    ids[n + 1] = SPL_ID_HEADER;
    return (int16_t)(n + 2);
}

// Original: SJ spell_list_memorized (OVL03:0833). Per spell level 0-4 the memorized spells'
// lines, each line's spell index in ids, FFh for the title, empty and header lines; the count
// per level. The summary: for each spell level below the max table's entry at the caster's level
// (capped at 7), the per-level table's entry less the count, 0 when that byte is negative, as
// "%d "; the counts of levels 5-9, which the original never set, are 0 (GD-1.0.1 PD-65). summary
// holds 29 bytes or more. The dead "NONE" branch is dropped (CP_101 C-4).
int16_t spell_list_memorized(CHARACTER *caster, char **lines, uint8_t *ids, char *summary)
{
    SJ_TRACE_FN();
    const char *fn = "spell_list_memorized";
    SplClass c = spl_class(caster);
    uint8_t counts[SPL_BONUS];
    memset(counts, 0, sizeof counts);
    spl_title_line(lines, ids, str_view_spell, fn);
    int16_t n = 1;
    for (unsigned level = 0; level < SPL_LEVELS; level++) {
        unsigned first = g_spell_tables[c.ranges + level * 2];
        unsigned end = g_spell_tables[c.ranges + level * 2 + 1];
        counts[level] = 0;
        for (unsigned i = first; i < end; i++) {
            uint8_t memorized = c.memorized[i];
            if (memorized == 0) {
                continue;
            }
            counts[level] = (uint8_t)(counts[level] + memorized);
            lines[n] = mem_alloc(str_view_spell, SPL_LINE_BLOCK);
            if (lines[n] == NULL) {
                error_exit(SPL_ERROR_MEMORIZED_LINE);
            }
            ids[n] = (uint8_t)i;
            spl_line(fn, lines[n], c.names[i], memorized);
            n++;
        }
        if (level < SPL_LEVELS - 1) {
            n = spl_header_lines(lines, ids, n, level, str_view_spell, fn);
        }
    }
    summary[0] = '\0';
    unsigned max = spell_table(fn, c.max + caster->level);
    if (max > SPL_SUMMARY_MAX) {
        max = SPL_SUMMARY_MAX;
    }
    for (unsigned i = 0; i < max; i++) {
        uint8_t left =
            (uint8_t)(spell_table(fn, c.per_level + caster->level * SPL_PER_LEVEL_ROW + i) -
                      counts[i]);
        if (left >= 0x80u) {
            left = 0;
        }
        char piece[8];
        snprintf(piece, sizeof piece, str_spell_list_memorized_d_fmt, (int)left);
        memcpy(summary + strlen(summary), piece, strlen(piece) + 1);
    }
    return n;
}

// Original: SJ spell_list_studyable (OVL03:0BE9). Per spell level 0-4 a line for each spell whose
// bit is set in the book (book[i >> 3] bit i & 7), with its index in ids, its memorized count in
// spells and its level in levels; FFh ids for the title, empty and header lines; counts the
// memorized counts per level in 8 bits. The dead "NONE" branch is dropped (CP_101 C-4).
int16_t spell_list_studyable(CHARACTER *caster, char **lines, uint8_t *ids, uint8_t *spells,
                             uint8_t *levels, char *counts)
{
    SJ_TRACE_FN();
    const char *fn = "spell_list_studyable";
    SplClass c = spl_class(caster);
    uint8_t *count_bytes = (uint8_t *)counts;
    spl_title_line(lines, ids, str_study_spell, fn);
    int16_t n = 1;
    for (unsigned level = 0; level < SPL_LEVELS; level++) {
        unsigned first = g_spell_tables[c.ranges + level * 2];
        unsigned end = g_spell_tables[c.ranges + level * 2 + 1];
        count_bytes[level] = 0;
        for (unsigned i = first; i < end; i++) {
            if ((c.book[i >> 3] & (1u << (i & 7u))) == 0) {
                continue;
            }
            count_bytes[level] = (uint8_t)(count_bytes[level] + c.memorized[i]);
            lines[n] = mem_alloc(str_study_spell, SPL_LINE_BLOCK);
            if (lines[n] == NULL) {
                error_exit(SPL_ERROR_STUDYABLE_LINE);
            }
            ids[n] = (uint8_t)i;
            spells[n] = c.memorized[i];
            levels[n] = (uint8_t)level;
            spl_line(fn, lines[n], c.names[i], c.memorized[i]);
            n++;
        }
        if (level < SPL_LEVELS - 1) {
            n = spl_header_lines(lines, ids, n, level, str_study_spell, fn);
        }
    }
    return n;
}

// Original: SJ spell_wisdom_bonus (OVL03:0F19). bonus[0..9] cleared; for class 1 with WIS above
// 12, rows 0..WIS - 13 of the 7 x 4 table added column by column in 8 bits. AD-9 (k) item 2: WIS
// 20 or more, whose rows read past the original's 28-byte stack copy, is FATAL_PORT first.
void spell_wisdom_bonus(CHARACTER *caster, char *bonus)
{
    SJ_TRACE_FN();
    uint8_t *b = (uint8_t *)bonus;
    memset(b, 0, SPL_BONUS);
    uint8_t wis = caster->abilities[2];
    if (caster->class_bits != SPL_CLASS_CLERIC || wis <= SPL_WIS_BASE) {
        return;
    }
    int rows = wis - SPL_WIS_BASE;
    if (rows > SPL_WIS_ROWS) {
        proc_fatal(FATAL_PORT, 0, "spell_wisdom_bonus");
    }
    for (int r = 0; r < rows; r++) {
        for (int col = 0; col < SPL_WIS_COLUMNS; col++) {
            uint8_t v = g_spell_tables[SPL_WISDOM_BONUS + r * SPL_WIS_COLUMNS + col];
            if (v != 0) {
                b[col] = (uint8_t)(b[col] + v);
            }
        }
    }
}

// A spell screen's lists: the lines, their ids, the memorized counts and spell levels per line,
// the counts per level and the marks (the original's 79 and 80-entry stack arrays, zeroed once:
// CP_101 C-9).
typedef struct SplLists {
    char *lines[SPL_LINES + 1];
    uint8_t ids[SPL_LINES + 2];
    uint8_t spells[SPL_LINES + 2];
    uint8_t levels[SPL_LINES + 2];
    uint8_t counts[SPL_BONUS];
    int16_t marks[SPL_LINES + 1];
} SplLists;

// A row's mark: 0 for a header or a spell with no count, else 1.
// [DR-1.0.1 #275] row a row (CP_275 D-16).
static int16_t spl_mark(const SplLists *s, int32_t row)
{
    return s->ids[row] == SPL_ID_HEADER || s->spells[row] == 0 ? 0 : 1;
}

// After ADD or SUB: the summary rebuilt, its fill in the face colour, the text, the fill marked and
// the list redrawn.
static void spl_study_redraw(SplDialog *d, char summary[SPL_STUDY_SUMMARY], const CHARACTER *caster,
                             unsigned max_table, const SplLists *s, int16_t x, int16_t y)
{
    spl_study_summary(summary, caster, max_table, s->counts);
    RECT r = {spl_add(x, SPL_FILL_X1), spl_add(y, SPL_FILL_Y1), spl_add(x, SPL_FILL_X2),
              spl_add(y, SPL_FILL_Y2)};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    text_draw_shadowed(spl_add(x, SPL_STUDY_SUMMARY_X), spl_add(y, SPL_LABEL_Y), SPL_SUMMARY_COLOR,
                       summary);
    drawbuf_mark_dirty(&r);
    gui_list_draw(&d->list);
}

// Original: SJ spell_study_screen (OVL03:0FA9). A paladin's level byte is 8 less while the screen
// runs. ADD (14h) on a spell row adds one when the per-level table's entry at the level plus the
// wisdom bonus is above the level's count (a signed compare of the zero-extended bytes), else a
// message; SUB (15h) takes one; CANCEL (16h) leaves; EXIT (17h) clears the 69 mage or 37 cleric
// bytes and writes the rows' counts. The first dirty rectangle's bottom is x + 78h (0x389b4: the
// original's, kept). AD-9 (k): a place past the tables (item 3), a line of 35 characters or more
// (item 5), a summary past its 20 bytes (item 6) and a control without a record (item 8) are
// FATAL_PORT first.
void spell_study_screen(CHARACTER *caster, const char *title, int16_t flags, int16_t x, int16_t y,
                        int16_t color)
{
    SJ_TRACE_FN();
    const char *fn = "spell_study_screen";
    kbd_set_passthrough(SPL_PASSTHROUGH);
    if (caster->class_bits == SPL_CLASS_PALADIN) {
        caster->level = (uint8_t)(caster->level - SPL_PALADIN_LEVELS);
    }
    SplClass c = spl_class(caster);
    uint8_t bonus[SPL_BONUS];
    if ((caster->class_bits & SPL_CLASS_MAGE) == 0) {
        spell_wisdom_bonus(caster, (char *)bonus);
    } else {
        memset(bonus, 0, sizeof bonus);
    }
    mouse_hide();
    SplLists s;
    memset(&s, 0, sizeof s);
    int16_t count =
        spell_list_studyable(caster, s.lines, s.ids, s.spells, s.levels, (char *)s.counts);
    for (int16_t i = 0; i < SPL_LINES; i++) {
        s.marks[i] = spl_mark(&s, i);
    }
    GFX_LAYER *layer = NULL;
    if (((uint16_t)flags & SPL_FLAGS_LAYER) != 0) {
        layer = gfx_layer_save(x, y, spl_add(x, SPL_BOX_W), spl_add(y, SPL_BOX_H), NULL);
    }
    RECT r = {x, y, spl_add(x, SPL_BOX_W), spl_add(x, SPL_BOX_H)}; // x + 78h, as 0x389b4
    drawbuf_mark_dirty(&r);
    SplDialog d;
    spl_dialog_open(&d, fn, str_splbook, x, y, color, title, &spl_study_shape, count, s.lines,
                    s.marks);
    char summary[SPL_STUDY_SUMMARY];
    spl_study_summary(summary, caster, c.max, s.counts);
    text_draw_shadowed(spl_add(x, SPL_LABEL_X), spl_add(y, SPL_LABEL_Y), color, str_spells_studied);
    text_draw_shadowed(spl_add(x, SPL_STUDY_SUMMARY_X), spl_add(y, SPL_LABEL_Y), SPL_SUMMARY_COLOR,
                       summary);
    mouse_show();
    drawbuf_present();
    gui_dispatch(&d.list, NULL, NULL, -1);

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
            if (code == SPL_KEY_ESC || ev.type == SPL_EV_RIGHT_RELEASE) {
                break; // straight to the exit, without this pass's cursor and present
            }
        }
        if (code != 0 || g_gui_state != 0) {
            if (gui_dispatch(&d.list, &res, &ev, d.list.id) != 0) {
                int32_t cur = d.list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
                uint8_t lv = s.levels[cur];
                switch ((uint16_t)res.id) {
                case SPL_ID_EXIT: {
                    done = 1;
                    uint8_t *mem = (caster->class_bits & SPL_CLASS_MAGE) != 0
                                       ? caster->mage_memorized
                                       : caster->cleric_memorized;
                    memset(mem, 0,
                           (caster->class_bits & SPL_CLASS_MAGE) != 0 ? SPL_MAGE_SPELLS
                                                                      : SPL_CLERIC_SPELLS);
                    for (int16_t i = 0; i < count; i++) {
                        if (s.ids[i] != SPL_ID_HEADER) {
                            mem[s.ids[i]] = s.spells[i];
                        }
                    }
                    break;
                }
                case SPL_ID_ADD: {
                    if (s.ids[cur] == SPL_ID_HEADER) {
                        break;
                    }
                    unsigned at = c.per_level + (unsigned)caster->level * SPL_PER_LEVEL_ROW + lv;
                    uint8_t limit = spell_table(fn, at);
                    if (limit == 0) {
                        gui_message_box(str_that_spell_is_too_high_level, SPL_BOX_COLOR, 0, 0);
                        gui_dispatch(&d.list, NULL, NULL, -1);
                    } else if ((int)limit + (int)bonus[lv] > (int)s.counts[lv]) {
                        s.spells[cur] = (uint8_t)(s.spells[cur] + 1);
                        s.marks[cur] = 1;
                        s.counts[lv] = (uint8_t)(s.counts[lv] + 1);
                        spl_line(fn, s.lines[cur], c.names[s.ids[cur]], s.spells[cur]);
                        spl_study_redraw(&d, summary, caster, c.max, &s, x, y);
                    } else {
                        snprintf(g_sprintf_buf, sizeof g_sprintf_buf,
                                 str_memorized_max_level_d_spells_fmt, (int)lv + 1);
                        gui_message_box(g_sprintf_buf, SPL_BOX_COLOR, 0, 0);
                        gui_dispatch(&d.list, NULL, NULL, -1);
                    }
                    break;
                }
                case SPL_ID_SUB:
                    if (s.ids[cur] != SPL_ID_HEADER && s.spells[cur] != 0) {
                        s.spells[cur] = (uint8_t)(s.spells[cur] - 1);
                        s.counts[lv] = (uint8_t)(s.counts[lv] - 1);
                        s.marks[cur] = s.spells[cur] == 0 ? 0 : 1;
                        spl_line(fn, s.lines[cur], c.names[s.ids[cur]], s.spells[cur]);
                        spl_study_redraw(&d, summary, caster, c.max, &s, x, y);
                    }
                    break;
                case SPL_ID_CANCEL:
                    done = 1;
                    break;
                case SPL_ID_LIST:
                    s.marks[cur] = spl_mark(&s, cur);
                    if (cur != 0) {
                        s.marks[cur - 1] = spl_mark(&s, (int16_t)(cur - 1));
                    }
                    gui_list_draw(&d.list);
                    break;
                case SPL_ID_SLIDER:
                    spl_slider(&d, &res, &ev);
                    break;
                default:
                    break;
                }
            }
            spl_sync(&d, &res, &last);
        }
        mouse_cursor_draw();
        drawbuf_present();
    }

    for (int16_t i = 0; i < count; i++) {
        mem_free(s.lines[i], NULL);
    }
    gui_controls_free(d.buttons);
    mouse_cursor_erase();
    gui_dispatch(NULL, NULL, NULL, -1);
    if (((uint16_t)flags & SPL_FLAGS_LAYER) != 0) {
        gfx_layer_restore(layer);
        gfx_layer_free(layer);
        r = spl_box(x, y);
        drawbuf_mark_dirty(&r);
    }
    if (caster->class_bits == SPL_CLASS_PALADIN) {
        caster->level = (uint8_t)(caster->level + SPL_PALADIN_LEVELS);
    }
    kbd_set_passthrough(0);
}

// Original: SJ spell_cast_screen (OVL03:1B6E). CAST (14h): "MAY NOT CAST WHEN INJURED" at hp 0
// or less, else class 1 heals all and class 20h identifies; then a dispatcher reset. STUDY (15h)
// closes the screen, runs the study screen titled "STUDY SPELLS" with the flags' low byte, which is
// all any reader tests, and reopens it with the pass-through the study screen left, 0 (CP_101 C-6).
// spell_lock disables STUDY, flags bit 3 CAST; the list's own results do nothing; 16h leaves. The
// first dirty rectangle's bottom is x + 78h (0x394b4: the original's, kept); the count == 0 free is
// dead and dropped. AD-9 (k) item 8: a control without a record is FATAL_PORT first.
void spell_cast_screen(CHARACTER *caster, const char *title, int16_t flags, int16_t x, int16_t y,
                       int16_t color)
{
    SJ_TRACE_FN();
    const char *fn = "spell_cast_screen";
    kbd_set_passthrough(SPL_PASSTHROUGH);
    for (;;) {
        mouse_hide();
        char *lines[SPL_LINES + 1];
        uint8_t ids[SPL_LINES];
        char summary[SPL_CAST_SUMMARY];
        memset(lines, 0, sizeof lines);
        memset(ids, 0, sizeof ids);
        int16_t count = spell_list_memorized(caster, lines, ids, summary);
        GFX_LAYER *layer = NULL;
        if (((uint16_t)flags & SPL_FLAGS_LAYER) != 0) {
            layer = gfx_layer_save(x, y, spl_add(x, SPL_BOX_W), spl_add(y, SPL_BOX_H), NULL);
        }
        RECT r = {x, y, spl_add(x, SPL_BOX_W), spl_add(x, SPL_BOX_H)}; // x + 78h, as 0x394b4
        drawbuf_mark_dirty(&r);
        SplDialog d;
        int16_t mark = 0; // the list's one mark word: the list is not markable
        spl_dialog_open(&d, fn, str_spllook, x, y, color, title, &spl_cast_shape, count, lines,
                        &mark);
        text_draw_shadowed(spl_add(x, SPL_LABEL_X), spl_add(y, SPL_LABEL_Y), color,
                           str_spells_cast);
        text_draw_shadowed(spl_add(x, SPL_CAST_SUMMARY_X), spl_add(y, SPL_LABEL_Y),
                           SPL_SUMMARY_COLOR, summary);
        if (caster->spell_lock != 0) {
            gui_button_disable(d.buttons, SPL_ID_STUDY);
        }
        if (((uint16_t)flags & SPL_FLAGS_NO_CAST) != 0) {
            gui_button_disable(d.buttons, SPL_ID_CAST);
        }
        mouse_show();
        drawbuf_present();
        gui_dispatch(&d.list, NULL, NULL, -1);

        GUI_RESULT res;
        memset(&res, 0, sizeof res);
        INPUT_EVENT ev;
        memset(&ev, 0, sizeof ev);
        int16_t done = 0;
        int16_t study = 0;
        int32_t last = 0; // [DR-1.0.1 #275] a row (CP_275 D-16)
        while (done == 0) {
            do {
                game_poll();
            } while (g_timer_ticked == 0);
            mouse_cursor_erase();
            int16_t code = 0;
            if (input_get(&ev) != 0) {
                code = ev.code;
                if (code == SPL_KEY_ESC || ev.type == SPL_EV_RIGHT_RELEASE) {
                    break; // straight to the exit, without this pass's cursor and present
                }
            }
            if (code != 0 || g_gui_state != 0) {
                if (gui_dispatch(&d.list, &res, &ev, d.list.id) != 0) {
                    switch ((uint16_t)res.id) {
                    case SPL_ID_CAST_EXIT:
                        done = 1;
                        break;
                    case SPL_ID_CAST:
                        if (caster->hp < 1) {
                            gui_message_box(str_may_not_cast_when_injured, SPL_BOX_COLOR, 0, 0);
                        } else if (caster->class_bits == SPL_CLASS_CLERIC) {
                            spell_heal_all(caster);
                        } else if (caster->class_bits == SPL_CLASS_MAGE) {
                            spell_identify(caster);
                        }
                        gui_dispatch(NULL, NULL, NULL, -1);
                        break;
                    case SPL_ID_STUDY:
                        study = 1;
                        done = 1;
                        break;
                    case SPL_ID_SLIDER:
                        spl_slider(&d, &res, &ev);
                        break;
                    default:
                        break;
                    }
                }
                if (study != 0) {
                    break; // straight to the study, without the sync, cursor and present
                }
                spl_sync(&d, &res, &last);
            }
            mouse_cursor_draw();
            drawbuf_present();
        }

        for (int16_t i = 0; i < count; i++) {
            mem_free(lines[i], NULL);
        }
        gui_controls_free(d.buttons);
        mouse_cursor_erase();
        gui_dispatch(NULL, NULL, NULL, -1);
        if (((uint16_t)flags & SPL_FLAGS_LAYER) != 0) {
            gfx_layer_restore(layer);
            gfx_layer_free(layer);
            r = spl_box(x, y);
            drawbuf_mark_dirty(&r);
        }
        if (study == 0) {
            break;
        }
        spell_study_screen(caster, str_study_spells, (int16_t)((uint16_t)flags & 0xFFu), x, y,
                           color);
    }
    kbd_set_passthrough(0);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
