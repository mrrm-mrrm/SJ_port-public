// [DR-1.0.1 #107] game/title's captain creation (TA-1.0.1.4 §4.8, AD-1, AD-5, AD-9 (a), (o), AD-11;
// coding plan CP_107 D-3-D-6): SJ_decomp src/sj/OVL02.c (SJ OVL02:0000-19AA, linear
// 0x35b10-0x374ba), its five functions in the original's order. Behaviour: SJ_decomp
// docs/game/title.md "Captain creation (captain_create)", read with the disassembly
// (work/xmatch/disasm_sj.txt 0x35b10-0x374ba), which fixes CP_107 C-1-C-7: the screens' places,
// texts and disables, the loops' cancel and dispatch tests, the name input on the stack, and the
// records and files in the original's order. Draws: captain_create's from &g_rand, its rule
// function crew_alignment_roll's from the stream it is given (AD-5). Kept: ESC at the name input
// accepts the name; the template of DEFAULT.CRW is never reset, so the experience char_roll gives
// the first sailor carries to the others; the cancels after the warning leave smallbrs and longbrs
// allocated (mem_reset frees them at SJ's exit). AD-9 (o): the gender chain's pointer is cleared
// at its free, so the name screen's cancel frees nothing; a .ROL record and the cargo record start
// at zero; an old captain's name without a NUL is FATAL_PORT before its copy. Every record goes
// through game/world's codecs. The tables and texts are the binary's (SJ DGROUP 02E8-05FB).
#include "game/title/title.h"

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

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Every memset below clears an object of its own size and every copy of a name (cc_copy) ends
// within its target; the analyzer asks for Annex K's _s functions, which are not portable C
// (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// SJ DGROUP 02E8-0399 (CP_107 C-1): the ports whose ledgers are reset; the starting items by
// class_index (items.itm record numbers, 0 ends a row); party members 1-9's names by the captain's
// gender (entry 0 is the empty string at DGROUP 03A5), classes, icons and races; the readied items
// by class_index.
static const uint8_t start_ports[6] = {10, 20, 21, 30, 60, 70};
static const uint8_t class_start_items[6][8] = {
    {0x2D, 0xC5, 0xC3, 0x19, 0x2E, 0x20, 0x3C, 0x00},  // fighter
    {0x25, 0x2E, 0xC6, 0xC4, 0xC7, 0x1A, 0x1F, 0x3C},  // ranger
    {0x2D, 0xC5, 0xC3, 0x13, 0x31, 0xC8, 0xC9, 0x00},  // paladin
    {0x24, 0xC7, 0x14, 0xC5, 0xC2, 0x3E, 0xC8, 0xC9},  // cleric
    {0x25, 0xCA, 0x19, 0xC7, 0xC2, 0xCC, 0x3E, 0x00},  // thief
    {0xC7, 0x24, 0xCA, 0x17, 0xCB, 0x00, 0x00, 0x00}}; // mage
static const char *const crew_names_male[10] = {"",
                                                "GRENDAL",
                                                "LORIC BRIGHTSHIELD",
                                                "MORAN SILVERLEAF",
                                                "MELCAR THE WISE",
                                                "NORY GREYBEARD",
                                                "GROG STIFFBEARD",
                                                "SIR AERON",
                                                "STEPHAN LONGLEGS",
                                                "SOPA SWIFTFINGERS"};
static const char *const crew_names_female[10] = {
    "",           "ERICA RAVENHAIR", "JASMINE BLOSSOM",   "JULIA VALADOR",    "MADAM MONA",
    "LADY ARINA", "EVA DULAC",       "CYSTAL CLOVERLEAF", "LATITIA LENDLOFT", "ROBIN SWIFTSAIL"};
static const uint8_t crew_start_classes[10] = {1, 1, 1, 0x20, 0x20, 0x20, 4, 8, 0x10, 0x40};
static const uint8_t crew_start_byte207[10] = {7, 7, 7, 0x0A, 0x0A, 0x0A, 9, 0x0C, 8, 0x0B};
static const uint8_t crew_start_races[10] = {0, 2, 0, 4, 0, 0, 0, 0, 2, 1};
static const uint8_t class_readied_items[6] = {5, 6, 5, 4, 4, 4};

// SJ DGROUP 039A-05FB: the files, the modes ("r" is str_roll_char's tail, which the compiler
// merged: title.md "Quirks") and the screens' texts.
static const char str_default_crg[] = "default.crg";
static const char str_mode_w[] = "w";
static const char str_mode_r[] = "r";
static const char str_option_pcx[] = "option.pcx";
static const char str_medbrs[] = "medbrs";
static const char str_longbrs[] = "longbrs";
static const char str_warning_this_option[] = "WARNING! THIS OPTION";
static const char str_deletes_your_player[] = "DELETES YOUR PLAYER!!!";
static const char str_warn[] = "warn";
static const char str_default_pty[] = "default.pty";
static const char str_smallbrs[] = "smallbrs";
static const char str_select_class[] = "SELECT CLASS";
static const char str_class[] = "class";
static const char str_select_alignment[] = "SELECT ALIGNMENT";
static const char str_algn[] = "algn";
static const char str_select_race[] = "SELECT RACE";
static const char str_race[] = "race";
static const char str_select_gender[] = "SELECT GENDER";
static const char str_sex[] = "sex";
static const char str_enter_name[] = "ENTER NAME";
static const char str_please_wait[] = "PLEASE WAIT...";
static const char str_default_gsf[] = "default.gsf";
static const char str_caplog_log[] = "caplog.log";
static const char str_default_nam[] = "default.nam";
static const char str_opcrew_crw[] = "opcrew.crw";
static const char str_port_rol_fmt[] = "port%d.rol";
static const char str_default_crw[] = "default.crw";
static const char str_crew_name_fmt[] = "CREW %d";
static const char str_items_itm[] = "items.itm";
static const char str_default_pim[] = "default.pim";
static const char str_crew_pim[] = "crew.pim";

// The disassembly's constants (CP_107 C-2-C-7): the error codes at their places; the screens'
// borders and titles (the shadow in BAh one pixel down and right, the text in 0Fh); the button
// ids; the cancel's key and event; the name input's GADGET and record; the records' values; the
// cargo records; the .ROL fields' value.
enum {
    CC_ERROR_CARGO = 0x3B,
    CC_ERROR_MEDBRS = 0x18A,
    CC_ERROR_LONGBRS = 0x18E,
    CC_ERROR_WARN = 0x1B4,
    CC_ERROR_SMALLBRS = 0x1FA,
    CC_ERROR_CLASS = 0x213,
    CC_ERROR_ALGN = 0x289,
    CC_ERROR_RACE = 0x315,
    CC_ERROR_SEX = 0x39A,
    CC_ERROR_ROL = 0x465,
    CC_ERROR_CRW = 0x474,
    CC_ERROR_ITEMS = 0x4A1,
    CC_ERROR_PIM = 0x4A5,
    CC_SHADOW_COLOR = 0xBA,
    CC_TEXT_COLOR = 0x0F,
    CC_MEDBRS_X = 0x64,
    CC_MEDBRS_Y = 0x3C,
    CC_WARN_X = 0x7C,
    CC_WARN_Y1 = 0x42,
    CC_WARN_Y2 = 0x4B,
    CC_BORDER_X = 0x78,
    CC_BORDER_Y = 0x2D,
    CC_BORDER_LOW_Y = 0x41,
    CC_ALGN_BORDER_X = 0x6E,
    CC_ALGN_BORDER_Y = 0x23,
    CC_TITLE_X = 0x90,
    CC_TITLE_Y = 0x33,
    CC_TITLE_LOW_Y = 0x47,
    CC_ALGN_TITLE_X = 0x7C,
    CC_ALGN_TITLE_Y = 0x29,
    CC_ID_FIRST = 0x14,
    CC_ID_WARN_EXIT = 0x14,
    CC_ID_WARN_CONTINUE = 0x15,
    CC_ID_FEMALE = 0x14,
    CC_ID_MALE = 0x15,
    CC_CLASSES = 6,
    CC_ALIGNMENTS = 9,
    CC_RACES = 6,
    CC_KEY_ESC = 0x1B,
    CC_EV_RIGHT_RELEASE = 4,
    CC_NAME_ID = 99,
    CC_NAME_TYPE = 3,
    CC_NAME_X = 0x55,
    CC_NAME_Y = 0x69,
    CC_NAME_W = 0xA0,
    CC_NAME_H = 0x0B,
    CC_NAME_COLOR = 0xB5,
    CC_NAME_FLAGS = 1,
    CC_NAME_MAXLEN = 0x19,
    CC_NAME_TEXT_COLOR = 1,
    CC_NAME_CURSOR_1 = 2,
    CC_NAME_CURSOR_2 = 4,
    CC_NAME_UNKNOWN_C = 1,
    CC_GUI_STATE_INPUT = 1,
    CC_STATUS_COLOR = 0x0F,
    CC_MOVE = 0x0C,
    CC_LEVEL = 5,
    CC_CHANCE = 0x64,
    CC_MEMBERS = 10,
    CC_ALIGN_LG = 9,
    CC_ALIGN_CG = 0x0C,
    CC_ALIGN_GOOD = 8,
    CC_SAILORS = 0x1E,
    CC_SUM_FACTOR = 10,
    CC_AVG_DIVISOR = 0x28,
    CC_ROL_VALUE = 3,
    CC_ITEMS = 16,
    CC_START_ITEMS = 8,
    CC_READIED = 0x40,
    CC_SAILOR_SIDES = 6,
    CC_SAILOR_CLASS = 4,
    CC_SAILOR_AC = 8,
    CC_SAILOR_LEVEL = 2,
    CC_SAILOR_ICON = 0x0D,
    CC_SAILOR_RACES = 6,
    CC_FEMALE_ABOVE = 0x59,
    CC_CARGO_COUNT = 3,
    CC_CARGO_ELM = 0x8A,
    CC_CARGO_PINE = 0x89,
    CC_CARGO_LIMESTONE = 0xAB
};

// cc_pass's cancel: outside every 16-bit result id.
#define CC_CANCEL ((int32_t)0x10000)

// The classes and their per-class results (C-4): class_bits and icon by button id - 14h.
static const uint8_t class_bits_by_id[CC_CLASSES] = {1, 4, 0x10, 8, 0x20, 0x40};
static const uint8_t class_icon_by_id[CC_CLASSES] = {7, 9, 8, 0x0C, 0x0A, 0x0B};
// The alignments by button id - 14h.
static const uint8_t alignment_by_id[CC_ALIGNMENTS] = {9,    0x0A, 0x0C, 0x11, 0x12,
                                                       0x14, 0x21, 0x22, 0x24};
// The sailors' starting items (0x37087-0x370a3).
static const int16_t sailor_items[4] = {0x23, 0x25, 0x1F, 0x3C};

// The class bits captain creation names.
enum {
    CLASS_CLERIC = 0x01,
    CLASS_FIGHTER = 0x04,
    CLASS_PALADIN = 0x08,
    CLASS_RANGER = 0x10,
    CLASS_MAGE = 0x20,
    CLASS_THIEF = 0x40
};

// A 16-bit word read as signed without C's implementation-defined conversion (title_sequence.c's
// ts_s16).
static int16_t cc_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// The original's strcpy: text with its NUL into buf, the bytes after it kept (char_sheet.c's
// sheet_copy).
static void cc_copy(char *buf, const char *text) { memcpy(buf, text, strlen(text) + 1); }

// A count word of a file, little-endian.
static void cc_put16(uint16_t v, uint8_t *dst)
{
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)(v >> 8);
}

// Original: SJ captain_write_start_cargo (OVL02:0000). C-2: default.crg "w" (NULL:
// error_exit(3Bh)), the count word 3, then cargo.crg's records 8Ah, 89h and ABh read into one
// record and each written through the codec. AD-9 (o) 4: the record starts at zero, where the
// original's stack record was unset beyond what a read reaches.
void captain_write_start_cargo(void)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(str_default_crg, str_mode_w);
    if (f == NULL) {
        error_exit(CC_ERROR_CARGO);
    }
    uint8_t word[2];
    cc_put16(CC_CARGO_COUNT, word);
    (void)file_write(f, word, 2);
    static const int16_t ids[3] = {CC_CARGO_ELM, CC_CARGO_PINE, CC_CARGO_LIMESTONE};
    CARGO cargo;
    memset(&cargo, 0, sizeof cargo);
    uint8_t rec[CARGO_SIZE];
    for (int i = 0; i < 3; i++) {
        cargo_read(ids[i], &cargo);
        world_cargo_write(&cargo, rec);
        (void)file_write(f, rec, CARGO_SIZE);
    }
    file_close(f);
}

// Original: SJ class_index (OVL02:0235). C-2: fighter 4 -> 0, ranger 10h -> 1, paladin 8 -> 2,
// cleric 1 -> 3, thief 40h -> 4, mage 20h -> 5. AD-9 (a): any other class, for which the original
// returned an unset DX, is FATAL_PORT.
int16_t class_index(int16_t class_bits)
{
    SJ_TRACE_FN();
    switch (class_bits) {
    case CLASS_FIGHTER:
        return 0;
    case CLASS_RANGER:
        return 1;
    case CLASS_PALADIN:
        return 2;
    case CLASS_CLERIC:
        return 3;
    case CLASS_THIEF:
        return 4;
    case CLASS_MAGE:
        return 5;
    default:
        proc_fatal(FATAL_PORT, 0, "class_index");
    }
}

// Original: SJ char_set_start_items (OVL02:027E). C-2: the 16 item ids zeroed, then for the six
// classes the row's 8 bytes as words into ids 0-7; any other class keeps none.
void char_set_start_items(CHARACTER *ch)
{
    SJ_TRACE_FN();
    memset(ch->item_ids, 0, sizeof ch->item_ids);
    int row;
    switch (ch->class_bits) {
    case CLASS_FIGHTER:
        row = 0;
        break;
    case CLASS_RANGER:
        row = 1;
        break;
    case CLASS_PALADIN:
        row = 2;
        break;
    case CLASS_CLERIC:
        row = 3;
        break;
    case CLASS_THIEF:
        row = 4;
        break;
    case CLASS_MAGE:
        row = 5;
        break;
    default:
        return;
    }
    for (int i = 0; i < CC_START_ITEMS; i++) {
        ch->item_ids[i] = (int16_t)class_start_items[row][i];
    }
}

// A d100 as the original computes it: (int32) rand × 100 / 8000h, in 16 bits.
static int16_t cc_d100(BorlandRand *rng)
{
    return (int16_t)((int32_t)brand_rand(rng) * 100 / 0x8000);
}

// Original: SJ crew_alignment_roll (OVL02:0391). C-2, AD-5: the good/evil bits (38h) kept; r =
// rand × 3 / 8000h adds lawful (1), neutral (2) or chaotic (4); a cleric rolled true neutral (12h)
// draws again, below 50 LN (11h) else CN (14h); a thief rolled LG (9) likewise NG (0Ah) or CG
// (0Ch); an evil ranger and a paladin who is not LG become fighters. Every draw from rng.
uint8_t crew_alignment_roll(uint8_t alignment, uint8_t *class_bits, BorlandRand *rng)
{
    SJ_TRACE_FN();
    uint8_t a = (uint8_t)(alignment & 0x38u);
    int16_t r = (int16_t)((int32_t)brand_rand(rng) * 3 / 0x8000);
    if (r == 0) {
        a = (uint8_t)(a | 1u);
    } else if (r == 1) {
        a = (uint8_t)(a | 2u);
    } else if (r == 2) {
        a = (uint8_t)(a | 4u);
    }
    if (*class_bits == CLASS_CLERIC && a == 0x12u) {
        a = (uint8_t)(cc_d100(rng) < 0x32 ? 0x11u : 0x14u);
    }
    if (*class_bits == CLASS_THIEF && a == 9u) {
        a = (uint8_t)(cc_d100(rng) < 0x32 ? 0x0Au : 0x0Cu);
    }
    if (*class_bits == CLASS_RANGER && (a & 0x20u) != 0) {
        *class_bits = CLASS_FIGHTER;
    }
    if (*class_bits == CLASS_PALADIN && a != 9u) {
        *class_bits = CLASS_FIGHTER;
    }
    return a;
}

// A screen's title (C-3): the text in BAh at (x + 1, y + 1), then in 0Fh at (x, y).
static void cc_title(int16_t x, int16_t y, const char *s)
{
    gfx_set_color(CC_SHADOW_COLOR);
    text_move_to((int16_t)(x + 1), (int16_t)(y + 1));
    text_draw(s);
    gfx_set_color(CC_TEXT_COLOR);
    text_move_to(x, y);
    text_draw(s);
}

// A button screen's opening (C-3): the dispatcher reset with its chain, the chain drawn, the whole
// screen presented.
static void cc_open(GADGET *buttons)
{
    gui_dispatch(buttons, NULL, NULL, -1);
    gui_draw_controls(buttons);
    drawbuf_present_full();
}

// A button screen's pass up to its dispatch (C-5): polled to a tick, the cursor erased, the labels
// animated when the screen animates and g_prefs.button_anims is set, one event read; ESC or a
// right release is CC_CANCEL; with a code or g_gui_state set the event goes to the chain with its
// first id as default, a nonzero result giving the result's id; otherwise 0. The caller ends the
// pass (cc_pass_end) after it has acted, as the original's loop does.
static int32_t cc_pass(GADGET *buttons, int animate, INPUT_EVENT *ev, GUI_RESULT *res)
{
    do {
        game_poll();
    } while (g_timer_ticked == 0);
    mouse_cursor_erase();
    int16_t code = 0;
    if (animate && g_prefs.button_anims != 0) {
        gui_update_anims(buttons);
    }
    if (input_get(ev) != 0) {
        code = ev->code;
        if (code == CC_KEY_ESC || ev->type == CC_EV_RIGHT_RELEASE) {
            return CC_CANCEL;
        }
    }
    if ((code != 0 || g_gui_state != 0) && gui_dispatch(buttons, res, ev, buttons->id) != 0) {
        return res->id;
    }
    return 0;
}

// A pass's end (C-5): the cursor drawn, the screen presented.
static void cc_pass_end(void)
{
    mouse_cursor_draw();
    drawbuf_present();
}

// A button id as an index from 14h, or -1 outside 0..count-1 (the original's unsigned compare).
static int cc_index(int32_t id, int count)
{
    uint16_t i = (uint16_t)((uint16_t)id - (uint16_t)CC_ID_FIRST);
    return i < (uint16_t)count ? (int)i : -1;
}

// One item of a .PIM file (0x371b4-0x37290, 0x372e2-0x3739a): items.itm's record of id at the
// original's 16-bit offset; when the seek's result has a high word of 0 and the read is whole, the
// record, readied (flags bit 6) for an officer's slot j below its class's count; otherwise zeros.
static void cc_pim_item(FILEOBJ *items, FILEOBJ *out, int16_t id, const CHARACTER *officer, int j)
{
    uint8_t rec[ITEM_SIZE];
    ITEM item;
    uint16_t off = (uint16_t)((uint16_t)id * (uint16_t)ITEM_SIZE);
    int32_t r = file_seek(items, (int32_t)off, 0);
    uint16_t got = file_read(items, rec, ITEM_SIZE);
    if ((uint16_t)((uint32_t)r >> 16) == 0 && got == ITEM_SIZE) {
        world_item_read(rec, &item);
        if (officer != NULL && j < class_readied_items[class_index(officer->class_bits)]) {
            item.flags = (uint16_t)(item.flags | CC_READIED);
        }
    } else {
        memset(&item, 0, sizeof item);
    }
    world_item_write(&item, rec);
    (void)file_write(out, rec, ITEM_SIZE);
}

// The records and files of a created captain (C-7, 0x36d34-0x37490): the party's 10 officers, the
// four deletions, the six ledgers, DEFAULT.CRW, DEFAULT.PTY, DEFAULT.PIM, CREW.PIM; then the
// borders freed and DEFAULT.CRG.
static void cc_write_files(uint8_t *longbrs, uint8_t *smallbrs)
{
    CHARACTER *cap = &g_party.crew[0];
    g_party.unknown_12 = 0;
    g_party.sailor_chain = 0;
    g_party.unknown_1a = 0;
    cap->id = 1;
    cap->ac_bonus = 0;
    cap->attack_count = 1;
    cap->attacks[0].chance = CC_CHANCE;
    cap->attacks[0].flags_b = 0;
    cap->attacks[0].flags_a = 1;
    char_set_start_items(cap);
    for (int i = 1; i < CC_MEMBERS; i++) {
        CHARACTER *m = &g_party.crew[i];
        *m = *cap;
        // The name over the copied one: the bytes after its NUL keep the captain's.
        cc_copy(m->name, cap->gender == 0 ? crew_names_male[i] : crew_names_female[i]);
        m->class_bits = crew_start_classes[i];
        m->icon = crew_start_byte207[i];
        m->id = (int16_t)(i + 1);
        m->xp = 0;
        m->race = crew_start_races[i];
        m->alignment = CC_ALIGN_LG;
        if (i == CC_MEMBERS - 1) {
            g_party.crew[CC_MEMBERS - 1].alignment = CC_ALIGN_CG;
        }
        if ((cap->alignment & CC_ALIGN_GOOD) == 0) {
            m->alignment = crew_alignment_roll(cap->alignment, &m->class_bits, &g_rand);
        }
        char_set_start_items(m);
        memset(m->mage_memorized, 0, sizeof m->mage_memorized);
        char_roll(m, &g_rand);
    }
    int16_t sum = (int16_t)(cap->level * CC_SUM_FACTOR);
    g_party.sailor_count = CC_SAILORS;
    (void)files_unlink(str_default_gsf);
    (void)files_unlink(str_caplog_log);
    (void)files_unlink(str_default_nam);
    (void)files_unlink(str_opcrew_crw);

    // The ledgers (0x36f9c-0x3705c): read through ROL's codec over a zeroed record (AD-9 (o) 2),
    // base[4] (+05) and jobs (+0A) 3, taxes_owed, loan and deposit (+1A-+25) 0, written back at 0.
    for (int i = 0; i < 6; i++) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_port_rol_fmt, start_ports[i]);
        FILEOBJ *f = file_open(g_sprintf_buf, str_mode_r);
        if (f == NULL) {
            error_exit(CC_ERROR_ROL);
        }
        ROL rol;
        memset(&rol, 0, sizeof rol);
        uint8_t rec[ROL_SIZE];
        world_rol_write(&rol, rec);
        (void)file_read(f, rec, ROL_SIZE);
        world_rol_read(rec, &rol);
        rol.taxes_owed = 0;
        rol.loan = 0;
        rol.deposit = 0;
        rol.base[4] = CC_ROL_VALUE;
        rol.jobs = CC_ROL_VALUE;
        (void)file_seek(f, 0, 0);
        world_rol_write(&rol, rec);
        (void)file_write(f, rec, ROL_SIZE);
        file_close(f);
    }

    // DEFAULT.CRW (0x3705d-0x37170): the count, then the template, zeroed once, for each sailor.
    FILEOBJ *f = file_open(str_default_crw, str_mode_w);
    if (f == NULL) {
        error_exit(CC_ERROR_CRW);
    }
    uint8_t word[2];
    cc_put16((uint16_t)g_party.sailor_count, word);
    (void)file_write(f, word, 2);
    CHARACTER tpl;
    memset(&tpl, 0, sizeof tpl);
    tpl.attacks[0].chance = CC_CHANCE;
    tpl.attacks[0].damage.sides = CC_SAILOR_SIDES;
    tpl.attacks[0].damage.count = 1;
    tpl.attacks[0].damage.bonus = 0;
    tpl.attacks[0].flags_a = (uint16_t)(tpl.attacks[0].flags_a | 1u);
    tpl.class_bits = CC_SAILOR_CLASS;
    for (int i = 0; i < 4; i++) {
        tpl.item_ids[i] = sailor_items[i];
    }
    tpl.ac_bonus = CC_SAILOR_AC;
    tpl.level = CC_SAILOR_LEVEL;
    tpl.move = CC_MOVE;
    tpl.attack_count = 1;
    tpl.icon = CC_SAILOR_ICON;
    uint8_t crec[CHARACTER_SIZE];
    for (int16_t i = 0; i < g_party.sailor_count; i++) {
        sum = cc_s16((uint16_t)((uint16_t)sum + tpl.level));
        tpl.race = (uint8_t)((int32_t)brand_rand(&g_rand) * CC_SAILOR_RACES / 0x8000);
        tpl.gender = (uint8_t)(cc_d100(&g_rand) > CC_FEMALE_ABOVE ? 1u : 0u);
        snprintf(tpl.name, sizeof tpl.name, str_crew_name_fmt, i);
        memset(tpl.mage_memorized, 0, sizeof tpl.mage_memorized);
        char_roll(&tpl, &g_rand);
        world_character_write(&tpl, crec);
        (void)file_write(f, crec, CHARACTER_SIZE);
    }
    file_close(f);
    sum = (int16_t)(sum / CC_AVG_DIVISOR);
    g_party.avg_level = (uint8_t)sum;
    party_write(&g_party, str_default_pty);

    // DEFAULT.PIM and CREW.PIM (0x37171-0x3746a): each item id's record of items.itm at its 16-bit
    // offset; a seek whose result's high word is 0 and a whole read give the record, the officers'
    // first ones readied; anything else is written as zeros. CREW.PIM's open is not checked, and
    // the file layer's NULL object writes nothing (TA-1.0.1.2 AD-13 (d)).
    FILEOBJ *items = file_open(str_items_itm, str_mode_r);
    if (items == NULL) {
        error_exit(CC_ERROR_ITEMS);
    }
    FILEOBJ *pim = file_open(str_default_pim, str_mode_w);
    if (pim == NULL) {
        error_exit(CC_ERROR_PIM);
    }
    for (int i = 0; i < CC_MEMBERS; i++) {
        for (int j = 0; j < CC_ITEMS; j++) {
            cc_pim_item(items, pim, g_party.crew[i].item_ids[j], &g_party.crew[i], j);
        }
    }
    file_close(pim);
    pim = file_open(str_crew_pim, str_mode_w);
    for (int16_t i = 0; i < g_party.sailor_count; i++) {
        for (int j = 0; j < CC_ITEMS; j++) {
            cc_pim_item(items, pim, tpl.item_ids[j], NULL, j);
        }
    }
    file_close(pim);
    file_close(items);
    mem_free_wrapper(longbrs, NULL);
    mem_free_wrapper(smallbrs, NULL);
    captain_write_start_cargo();
}

// Original: SJ captain_create (OVL02:049C). C-3-C-7 in the original's order: the warning over
// option.pcx with medbrs (drawn, freed) and longbrs (kept); after CONTINUE default.pty read, the
// captain copied and cleared, the copy's name put back (AD-9 (o) 3: a name without a NUL in its 26
// bytes is FATAL_PORT before the copy); the class, alignment (none for a paladin, who is LG), race
// and gender screens over smallbrs, each with its disables; the name input on the stack, which
// holds the keyboard until Enter or ESC, both accepting; then the captain's record and roll,
// "PLEASE WAIT..." and the files. ESC or a right release cancels a screen: the warning frees its
// chain and longbrs, the others free their chain and put the copy back, leaving the borders; each
// returns 0. One pointer holds the current chain and is cleared at each free, so the name screen's
// cancel, reached only after F10's pause box has reset the dispatcher, frees nothing where the
// original freed the gender chain again (AD-9 (o) 1).
int16_t captain_create(void)
{
    SJ_TRACE_FN();
    CHARACTER *cap = &g_party.crew[0];
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);

    // 1. The warning (0x35fac-0x36290).
    mouse_cursor_erase();
    pcx_show(str_option_pcx);
    uint8_t *border = msh_load(str_medbrs);
    if (border == NULL) {
        error_exit(CC_ERROR_MEDBRS);
    }
    uint8_t *longbrs = msh_load(str_longbrs);
    if (longbrs == NULL) {
        error_exit(CC_ERROR_LONGBRS);
    }
    msh_draw(border, CC_MEDBRS_X, CC_MEDBRS_Y);
    mem_free_wrapper(border, NULL);
    cc_title(CC_WARN_X, CC_WARN_Y1, str_warning_this_option);
    cc_title(CC_WARN_X, CC_WARN_Y2, str_deletes_your_player);
    GADGET *buttons = btn_load(str_warn);
    if (buttons == NULL) {
        error_exit(CC_ERROR_WARN);
    }
    cc_open(buttons);
    for (int done = 0; done == 0;) {
        int32_t id = cc_pass(buttons, 0, &ev, &res);
        if (id == CC_CANCEL || id == CC_ID_WARN_EXIT) {
            gui_controls_free(buttons);
            mem_free_wrapper(longbrs, NULL);
            return 0;
        }
        if (id == CC_ID_WARN_CONTINUE) {
            done = 1;
        }
        cc_pass_end();
    }
    gui_controls_free(buttons);
    buttons = NULL;
    party_read(&g_party, str_default_pty);
    CHARACTER saved = *cap;
    memset(cap, 0, sizeof *cap);
    if (memchr(saved.name, '\0', sizeof saved.name) == NULL) {
        proc_fatal(FATAL_PORT, 0, "captain_create");
    }
    cc_copy(cap->name, saved.name);
    border = msh_load(str_smallbrs);
    if (border == NULL) {
        error_exit(CC_ERROR_SMALLBRS);
    }

    // 2. The class (0x362a6-0x36463).
    mouse_cursor_erase();
    pcx_show(str_option_pcx);
    msh_draw(border, CC_BORDER_X, CC_BORDER_Y);
    cc_title(CC_TITLE_X, CC_TITLE_Y, str_select_class);
    buttons = btn_load(str_class);
    if (buttons == NULL) {
        error_exit(CC_ERROR_CLASS);
    }
    cc_open(buttons);
    for (int done = 0; done == 0;) {
        int32_t id = cc_pass(buttons, 1, &ev, &res);
        if (id == CC_CANCEL) {
            gui_controls_free(buttons);
            *cap = saved;
            return 0;
        }
        int k = id != 0 ? cc_index(id, CC_CLASSES) : -1;
        if (k >= 0) {
            done = 1;
            cap->class_bits = class_bits_by_id[k];
            cap->icon = class_icon_by_id[k];
        }
        cc_pass_end();
    }
    gui_controls_free(buttons);
    buttons = NULL;

    // 3. The alignment (0x36464-0x36692): a paladin is LG without asking.
    if (cap->class_bits == CLASS_PALADIN) {
        cap->alignment = CC_ALIGN_LG;
    } else {
        mouse_hide();
        pcx_show(str_option_pcx);
        msh_draw(border, CC_ALGN_BORDER_X, CC_ALGN_BORDER_Y);
        cc_title(CC_ALGN_TITLE_X, CC_ALGN_TITLE_Y, str_select_alignment);
        buttons = btn_load(str_algn);
        if (buttons == NULL) {
            error_exit(CC_ERROR_ALGN);
        }
        if (cap->class_bits == CLASS_CLERIC) {
            gui_button_disable(buttons, 0x18);
        } else if (cap->class_bits == CLASS_RANGER) {
            for (int16_t id = 0x17; id <= 0x1C; id++) {
                gui_button_disable(buttons, id);
            }
        } else if (cap->class_bits == CLASS_THIEF) {
            gui_button_disable(buttons, 0x14);
        }
        cc_open(buttons);
        mouse_show();
        for (int done = 0; done == 0;) {
            int32_t id = cc_pass(buttons, 1, &ev, &res);
            if (id == CC_CANCEL) {
                gui_controls_free(buttons);
                *cap = saved;
                return 0;
            }
            int k = id != 0 ? cc_index(id, CC_ALIGNMENTS) : -1;
            if (k >= 0) {
                done = 1;
                cap->alignment = alignment_by_id[k];
            }
            cc_pass_end();
        }
        gui_controls_free(buttons);
        buttons = NULL;
    }

    // 4. The race (0x36693-0x36980).
    mouse_hide();
    pcx_show(str_option_pcx);
    msh_draw(border, CC_BORDER_X, CC_BORDER_Y);
    cc_title(CC_TITLE_X, CC_TITLE_Y, str_select_race);
    buttons = btn_load(str_race);
    if (buttons == NULL) {
        error_exit(CC_ERROR_RACE);
    }
    if (cap->class_bits == CLASS_PALADIN) {
        for (int16_t id = 0x15; id <= 0x19; id++) {
            gui_button_disable(buttons, id);
        }
    } else if (cap->class_bits == CLASS_RANGER || cap->class_bits == CLASS_MAGE) {
        gui_button_disable(buttons, 0x15);
        gui_button_disable(buttons, 0x17);
        gui_button_disable(buttons, 0x19);
    }
    cc_open(buttons);
    mouse_show();
    for (int done = 0; done == 0;) {
        int32_t id = cc_pass(buttons, 1, &ev, &res);
        if (id == CC_CANCEL) {
            gui_controls_free(buttons);
            *cap = saved;
            return 0;
        }
        int k = id != 0 ? cc_index(id, CC_RACES) : -1;
        if (k >= 0) {
            done = 1;
            cap->race = (uint8_t)k;
        }
        cc_pass_end();
    }
    gui_controls_free(buttons);
    buttons = NULL;

    // 5. The gender (0x36981-0x36b84), never animated.
    mouse_cursor_erase();
    pcx_show(str_option_pcx);
    msh_draw(border, CC_BORDER_X, CC_BORDER_LOW_Y);
    cc_title(CC_TITLE_X, CC_TITLE_LOW_Y, str_select_gender);
    buttons = btn_load(str_sex);
    if (buttons == NULL) {
        error_exit(CC_ERROR_SEX);
    }
    cc_open(buttons);
    for (int done = 0; done == 0;) {
        int32_t id = cc_pass(buttons, 0, &ev, &res);
        if (id == CC_CANCEL) {
            gui_controls_free(buttons);
            *cap = saved;
            return 0;
        }
        if (id == CC_ID_FEMALE) {
            done = 1;
            cap->gender = 1;
        } else if (id == CC_ID_MALE) {
            done = 1;
            cap->gender = 0;
        }
        cc_pass_end();
    }
    gui_controls_free(buttons);
    buttons = NULL; // AD-9 (o) 1

    // 6. The name (0x36b85-0x36d33): the input on the stack edits the captain's name in place and
    // holds the keyboard; the cancel only once g_gui_state's bit 0 is clear.
    mouse_cursor_erase();
    pcx_show(str_option_pcx);
    msh_draw(border, CC_BORDER_X, CC_BORDER_LOW_Y);
    cc_title(CC_TITLE_X, CC_TITLE_LOW_Y, str_enter_name);
    GUI_INPUT input;
    memset(&input, 0, sizeof input);
    input.maxlen = CC_NAME_MAXLEN;
    input.color = CC_NAME_TEXT_COLOR;
    input.cursor_color[0] = CC_NAME_CURSOR_1;
    input.cursor_color[1] = CC_NAME_CURSOR_2;
    input.unknown_c = CC_NAME_UNKNOWN_C;
    input.buf = cap->name;
    GADGET name;
    memset(&name, 0, sizeof name);
    name.id = CC_NAME_ID;
    name.type = CC_NAME_TYPE;
    name.x = CC_NAME_X;
    name.y = CC_NAME_Y;
    name.w = CC_NAME_W;
    name.h = CC_NAME_H;
    name.color = CC_NAME_COLOR;
    name.flags = CC_NAME_FLAGS;
    name.data = &input;
    gui_dispatch(&name, NULL, NULL, -1);
    g_gui_state = (uint16_t)(g_gui_state | CC_GUI_STATE_INPUT);
    g_gui_active = &name;
    gui_draw_controls(&name);
    drawbuf_present_full();
    for (int done = 0; done == 0;) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if ((code == CC_KEY_ESC || ev.type == CC_EV_RIGHT_RELEASE) &&
                (g_gui_state & CC_GUI_STATE_INPUT) == 0) {
                gui_controls_free(buttons); // NULL since the gender screen: AD-9 (o) 1
                *cap = saved;
                return 0;
            }
        }
        if (code != 0 && gui_dispatch(&name, &res, &ev, CC_NAME_ID) != 0) {
            done = 1;
        }
        cc_pass_end();
    }

    // 7. The captain (0x36d34-0x36e1e).
    brand_strupr(cap->name);
    cap->move = CC_MOVE;
    cap->attack_count = 1;
    cap->level = CC_LEVEL;
    memset(cap->mage_memorized, 0, sizeof cap->mage_memorized);
    char_roll(cap, &g_rand);
    mouse_hide();
    pcx_show(str_option_pcx);
    mouse_show();
    gui_status_box(str_please_wait, CC_STATUS_COLOR, 0, 0);
    cc_write_files(longbrs, border);
    gui_status_box(NULL, CC_STATUS_COLOR, 0, 0);
    return 1;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
