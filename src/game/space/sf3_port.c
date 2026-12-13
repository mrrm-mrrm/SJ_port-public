// [DR-1.0.1 #267] game/space: the port (TA-1.0.1.9 §2, §4.1, §4.2, §4.3, §4.11, AD-1, AD-4, AD-5,
// AD-10, AD-12; GD-1.0.1 RL-1, RL-4, RL-8, RL-22, §13; IP-1.0.1.9 T-2.1; coding plan CP_267 D-1 to
// D-7): port_screen, building_screen, building_action, the rule functions port_ledger_update and
// week_mission_pick, mission_port_check, and the palette's cycling pal_cycle_load and
// pal_cycle_step, with the table and the strings only they read (TA-1.0.1.9 §4.2). SJ_decomp
// src/sf3/OVL06.c, src/sf3/CODE_196B.c and SF3's disassembly (linear 29B60-29D3F, 54B0D-554A9);
// docs/game/sf3-ports.md "Arriving at a port", "The ledger's week and month", "Port missions";
// docs/formats/LOCATIONS.md "A port and its buildings", MDA.md "Palette". prt_has_action1 and
// pal_cycle_save, which nothing calls, are not ported (TA-1.0.1.9 §4.3).
// [DR-1.0.1 #268] T-2.2 (coding plan CP_268 D-1 to D-4, D-11, D-12; TA-1.0.1.9 §4.1, §4.3, AD-9,
// AD-14; GD-1.0.1 RL-1, RL-5, PD-68, PD-84) adds the arrival's taxes, taxes_pay and taxes_assess,
// the crew's wages, crew_wages_pay with GD:PD-84's short pay at wages of 0 and GD:PD-68's cap on a
// join at the wages, and the port-only space_sailor_room that cap reads (SJ_decomp src/sf3/OVL06.c
// 108-471, linear 54240-54B0C; docs/game/sf3-ports.md "Taxes", "The crew's wages").
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/anim/anim.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"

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

// The strings, each under its original name with its DGROUP offset (CP_267 D-1): this file is their
// only reader.
// [DR-1.0.1 #268] The taxes' and the wages' (CP_268 D-1).
SPACE_STRING(str_wages_ld_fmt, 4, "%ld");                                              /* 15CC */
SPACE_STRING(str_wages_prompt_fmt, 44, "CREW WAGES ARE %ld GP, HOW MUCH DO YOU PAY?"); /* 15D0 */
SPACE_STRING(str_wages_paid, 48, "THE CREW HAPPILY BOARDS SHIP, READY FOR ACTION.");   /* 15FC */
SPACE_STRING(str_crew_leaves_fmt, 40, "%d OF YOUR CREW LEAVES FOR LACK OF PAY.");      /* 162C */
SPACE_STRING(str_taxes_owe_fmt, 27, "YOU OWE %ld GP TAXES, PAY?");                     /* 1654 */
SPACE_STRING(str_taxes_thanks, 33, "THANK YOU FOR PAYING YOUR TAXES.");                /* 166F */
SPACE_STRING(str_taxes_now_owe_fmt, 26, "YOU NOW OWE %ld GP TAXES.");                  /* 1690 */
SPACE_STRING(str_taxes_none, 18, "YOU OWE NO TAXES.");                                 /* 16AA */
SPACE_STRING(str_taxes_manifest_btn, 9, "manifest");                                   /* 16BC */
SPACE_STRING(str_taxes_title, 6, "TAXES");                                             /* 16C5 */
SPACE_STRING(str_moorage_tax, 13, "MOORAGE TAX:");                                     /* 16CB */
SPACE_STRING(str_taxes_gp_fmt, 7, "%ld GP");                                           /* 16D8 */
SPACE_STRING(str_air_tax, 9, "AIR TAX:");                                              /* 16DF */
SPACE_STRING(str_cargo_tax, 11, "CARGO TAX:");                                         /* 16E8 */
SPACE_STRING(str_taxes_interest, 10, "INTEREST:");                                     /* 16F3 */
SPACE_STRING(str_total_new_tax, 15, "TOTAL NEW TAX:");                                 /* 16FD */
SPACE_STRING(str_total_tax, 11, "TOTAL TAX:");                                         /* 170C */
SPACE_STRING(str_please_pay_at, 18, "PLEASE PAY AT THE");                              /* 1717 */
SPACE_STRING(str_government_building, 21, "GOVERNMENT BUILDING.");                     /* 1729 */
// [DR-1.0.1 #268] Port-only: space_sailor_room's file and mode (CP_268 D-12), no original's.
static const char str_room_crw[] = "default.crw";
static const char str_room_mode_r[] = "r";
SPACE_STRING(str_package_given, 36, "YOU ARE GIVEN A PACKAGE TO DELIVER."); /* 173E */
SPACE_STRING(str_building_types_tpl, 4, "tpl");                             /* 1762 */
SPACE_STRING(str_building_types_hal, 4, "hal");                             /* 1766 */
SPACE_STRING(str_building_types_dry, 4, "dry");                             /* 176A */
SPACE_STRING(str_building_types_bnk, 4, "bnk");                             /* 176E */
SPACE_STRING(str_building_types_tav, 4, "tav");                             /* 1772 */
SPACE_STRING(str_building_types_wrh, 4, "wrh");                             /* 1776 */
SPACE_STRING(str_building_types_str, 4, "str");                             /* 177A */
SPACE_STRING(str_building_name_fmt, 5, "%s%d");                             /* 177E */
SPACE_STRING(str_ext_cyl, 5, ".cyl");                                       /* 1783 */
SPACE_STRING(str_port_fmt, 7, "port%d");                                    /* 1788 */
SPACE_STRING(str_port_rol_fmt, 11, "port%d.rol");                           /* 178F */
SPACE_STRING(str_cyl_mode_r, 2, "r");                                       /* 59BC */

// The building types' names by type (CP_267 D-1, F-5): type 0 is the NUL of "%ld" (15CFh), the
// empty name, so its screen's name is the number alone.
enum { BUILDING_TYPES = 8 };
static const char *const g_building_types[BUILDING_TYPES] = {"",
                                                             str_building_types_tpl,
                                                             str_building_types_hal,
                                                             str_building_types_dry,
                                                             str_building_types_bnk,
                                                             str_building_types_tav,
                                                             str_building_types_wrh,
                                                             str_building_types_str}; /* 15AC */
_Static_assert(sizeof g_building_types / sizeof g_building_types[0] == BUILDING_TYPES, "15AC");

// The constants (CP_267 F-1 to F-15): the animation's place, the error codes, ESC and the right
// release, the screens' group, a slot's leave, the slots, the building types' actions, the
// story's prestige, the ledger's week and month, the loan's interest, the missions' 36, the draw's
// range, the missions' flags and states, the box's colour, a palette entry's bytes and the port's
// name buffer.
enum {
    ANIM_X = 8,
    ANIM_Y = 7,
    ERROR_PORT_BTN = 0x2C9,
    ERROR_BUILDING_BTN = 0x235,
    ERROR_BUILDING_TYPE = 0x209,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4,
    GROUP_SCREEN = 100,
    ACTION_LEAVE = 10,
    PRT_SLOTS = 10,
    TYPE_TEMPLE = 1,
    TYPE_HALL = 2,
    TYPE_DRYDOCK = 3,
    TYPE_BANK = 4,
    TYPE_TAVERN = 5,
    TYPE_WAREHOUSE = 6,
    TYPE_STORE = 7,
    STORY_PRESTIGE = 0x16,
    YEAR_DAYS = 365,
    WEEK_DAYS = 7,
    MONTH_LAST = 0x1D,
    INTEREST_TIMES = 10,
    INTEREST_PER = 100,
    INTEREST_MIN = 10,
    MISSIONS = 0x24,
    RAND_RANGE = 0x8000,
    MISSION_PORT = 1,
    MISSION_DELIVERY = 4,
    STATE_GIVEN = 2,
    STATE_DONE = 8,
    COLOR_BOX = 0x20,
    PAL_ENTRY = 3,
    PORT_NAME = 26,
    // [DR-1.0.1 #268] The taxes' and the wages' (CP_268 F-1 to F-12): the input boxes' lengths and
    // prefill, the wages' divisor and shift, the percentages, the 40 % test, the prestige's floor,
    // the EASY speed and the reverse speed's cap; the assessment's free assets and its divisors;
    // the TAXES box's place, panel, rows, columns, colours, EXIT id and error code; the sailors'
    // room.
    WAGES_LEN = 8,
    TAXES_LEN = 9,
    PREFILL = 16,
    WAGES_SHIFT = 2,
    WAGES_DIV = 30,
    PERCENT = 100,
    TAXES_MIN_PCT = 40,
    PRESTIGE_MIN = -110,
    EASY_SPEED = 8,
    REVERSE_MAX = 2,
    ASSETS_FREE = 50000,
    CARGO_PER = 1000,
    INTEREST_DIV = 10,
    BOX_X = 0xB0,
    BOX_Y = 0x17,
    BOX_PANEL_D = 2,
    BOX_PANEL_W = 0x87,
    BOX_PANEL_H = 0x74,
    BOX_PANEL_FLAGS = 0x40,
    BOX_X2 = 0x13C,
    BOX_Y2 = 0x8D,
    BOX_TITLE_W = 0x82,
    BOX_TITLE_X = 0xB1,
    BOX_ROW0 = 4,
    BOX_ROW = 8,
    BOX_LABEL_X = 0xB5,
    BOX_MOORAGE_X = 0xF1,
    BOX_AIR_X = 0xDC,
    BOX_CARGO_X = 0xE6,
    BOX_NEW_X = 0xF8,
    BOX_TOTAL_X = 0xE4,
    BOX_VALUE = 0x0F,
    BOX_EXIT = 0x14,
    BOX_TYPE_BUTTON = 1,
    ERROR_MANIFEST_BTN = 0xD4,
    SAILORS_MAX = 110,
    HP_DEAD = -10
};
_Static_assert(sizeof g_world.game.mission.done == MISSIONS, "+1334");
_Static_assert(sizeof((PRT *)NULL)->buttons / sizeof((PRT *)NULL)->buttons[0] == PRT_SLOTS,
               "PRT.buttons");
_Static_assert(sizeof g_palette == 256 * PAL_ENTRY, "g_palette");

// A 16-bit word and a 32-bit long as the original's signed values, without an implementation-
// defined conversion (CP_267 D-1, F-9).
static int16_t port_s16(uint16_t v) { return v < 0x8000u ? (int16_t)v : (int16_t)(v - 0x10000L); }
static int32_t port_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// [DR-1.0.1 #268] A byte as the original's signed byte; a * b and a + b in 32 bits, as LXMUL@ and
// add/adc wrap; a / b as Borland's LDIV@, truncating, whose INT32_MIN / -1 is INT32_MIN, a 64-bit
// quotient cut to 32 bits (CP_268 C-5, D-1). No caller divides by 0 (GD:PD-84 at the wages).
static int8_t port_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)(-(int)(uint8_t)~v - 1); }
static int32_t port_mul(int32_t a, int32_t b) { return port_s32((uint32_t)a * (uint32_t)b); }
static int32_t port_add(int32_t a, int32_t b) { return port_s32((uint32_t)a + (uint32_t)b); }
static int32_t port_sub(int32_t a, int32_t b) { return port_s32((uint32_t)a - (uint32_t)b); }
static int32_t port_ldiv(int32_t a, int32_t b)
{
    return port_s32((uint32_t)(uint64_t)((int64_t)a / (int64_t)b));
}

// The days from (year, day) to (w's year, w's day) as the original's 16-bit imul and add (CP_267
// F-9): each difference, the product and the sum wrap.
static int16_t port_days_since(const World *w, int16_t year, int16_t day)
{
    uint16_t years = (uint16_t)((uint16_t)w->dgroup.year - (uint16_t)year);
    uint16_t days = (uint16_t)((uint16_t)w->dgroup.day - (uint16_t)day);
    return port_s16((uint16_t)((uint16_t)(years * (uint32_t)YEAR_DAYS) + days));
}

// No panel to chain a screen's buttons after, where the original wrote through NULL, is FATAL_PORT
// with the screen's name before its first write (CP_267 F-7; GD:RL-4, AD-10); the shipped game
// always has the panel.
static void port_panel_check(const char *name)
{
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, name);
    }
}

// The screen's animation (CP_267 F-6): mda_load's NULL, which the original used unchecked, is
// FATAL_PORT with the screen's name right after the call; every port and building has its MDA.
static MDA_ANIM *port_anim_load(const char *file, const char *name)
{
    MDA_ANIM *anim = mda_load(file, ANIM_X, ANIM_Y);
    if (anim == NULL) {
        proc_fatal(FATAL_PORT, 0, name);
    }
    return anim;
}

// TA-1.0.1.9 §4.3 (CP_267 D-2; F-1-F-3, F-6, F-7, F-14): "port<n>" (port_file_load nonzero
// returns at once); the ledger port<n>.rol into g_sf3.port_ledger; a debt (either word of
// taxes_owed nonzero) taxes_pay(esc_result), the DI the original's caller holds (TA:§4.1, AD-5);
// taxes_assess; port_ledger_update; the buttons (NULL: error_exit(2C9h)); story stage 0 with the
// captain's prestige above 22 (signed) the first briefing, stage + 1, story_arg the day, trigger 0;
// the animation, the picture's palette (kept), port<n>.cyl's cycling (a zeroed record first), the
// buttons drawn and chained after the panel, mission_port_check, the dispatcher reset. Each frame
// until done or quit_to_dos: ESC or a right release pays the wages (crew_wages_pay) and resets the
// dispatcher, a nonzero result leaving without the frame's end; with a code or g_gui_state the
// dispatch: a group-100 id walks the ten slots: a leave (action 10) pays the wages into done and
// resets, the walk going on; another action runs building_screen(number, action) and restores the
// animation, the picture, the palette and the buttons, ending the walk; another group's id goes to
// sysmenu_run; then the animation, the cycling and the frame's end. Leaving: unchained, reset, the
// animation and the buttons freed, the panel redrawn, the ledger written back. GD:RL-4 (AD-10): no
// panel is FATAL_PORT before the chain's first write, a NULL animation after its load; error_exit
// stays at its place (GD:RL-22). It pushes no save-under record (AD-12).
// Original: SF3 port_screen (OVL06:0E72)
void port_screen(int16_t port, int16_t esc_result)
{
    SJ_TRACE_FN();
    char name[PORT_NAME];
    snprintf(name, sizeof name, str_port_fmt, (int)port);
    PRT prt;
    if (port_file_load(&prt, name) != 0) {
        return;
    }
    ROL *ledger = &g_sf3.port_ledger;
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_port_rol_fmt, (int)port);
    rol_file_read(ledger, g_sprintf_buf);
    if (ledger->taxes_owed != 0) {
        taxes_pay(esc_result);
    }
    taxes_assess();
    port_ledger_update(&g_world, &g_sf3, port, &g_rand);
    GADGET *buttons = btn_load(name);
    if (buttons == NULL) {
        error_exit(ERROR_PORT_BTN);
    }
    WorldDgroup *d = &g_world.dgroup;
    if (d->story_stage == 0 && g_party.crew[0].prestige > STORY_PRESTIGE) {
        briefing_show(0);
        d->story_stage = port_s16((uint16_t)((uint16_t)d->story_stage + 1u));
        d->story_arg = d->day;
        d->story_trigger = 0;
    }
    MDA_ANIM *anim = port_anim_load(name, "port_screen");
    mouse_hide();
    briefing_clear_picture();
    mpl_load(name);
    video_set_palette(g_palette);
    uint8_t saved[sizeof g_palette];
    memcpy(saved, g_palette, sizeof saved);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "%s%s", name, str_ext_cyl);
    PAL_CYCLE cycle;
    memset(&cycle, 0, sizeof cycle);
    pal_cycle_load(g_sprintf_buf, &cycle);
    gui_redraw_buttons(buttons);
    port_panel_check("port_screen");
    g_panel_last_button->next = buttons;
    mission_port_check();
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    mouse_show();
    int16_t done = 0;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    while (done == 0 && g_sf3.quit_to_dos == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        if (g_prefs.button_anims != 0) {
            gui_update_anims(g_screen_buttons);
        }
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (ev.code == KEY_ESC || ev.type == EV_RIGHT_RELEASE) {
                int16_t paid = crew_wages_pay();
                gui_dispatch(g_screen_buttons, NULL, NULL, -1);
                if (paid != 0) {
                    break;
                }
            }
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_screen_buttons, &res, &ev, buttons->id) != 0) {
            if (res.value == GROUP_SCREEN) {
                for (int i = 0; i < PRT_SLOTS; i++) {
                    const PRT_BUTTON *slot = &prt.buttons[i];
                    if (slot->button != res.id) {
                        continue;
                    }
                    if (slot->action != ACTION_LEAVE) {
                        mda_free(anim);
                        building_screen(slot->number, slot->action);
                        anim = port_anim_load(name, "port_screen");
                        briefing_clear_picture();
                        mda_start(anim);
                        memcpy(g_palette, saved, sizeof saved);
                        video_set_palette(g_palette);
                        button_panel_redraw();
                        gui_redraw_buttons(buttons);
                        g_panel_last_button->next = buttons;
                        gui_dispatch(g_screen_buttons, NULL, NULL, -1);
                        break;
                    }
                    done = crew_wages_pay();
                    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
                }
            } else {
                sysmenu_run(res.id);
            }
        }
        mda_update(anim);
        pal_cycle_step(&cycle);
        screen_update_end();
    }
    g_panel_last_button->next = NULL;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    mda_free(anim);
    gui_controls_free(buttons);
    button_panel_redraw();
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_port_rol_fmt, (int)port);
    rol_file_write(ledger, g_sprintf_buf);
}

// TA-1.0.1.9 §4.3 (CP_267 D-3; F-5-F-8, F-15): "<type's name><number>" in g_sprintf_buf (type 0's
// name empty); a local PRT (port_file_load nonzero returns at once); the animation, the buttons
// (NULL: error_exit(235h)), the picture's palette, <name>.cyl's cycling (a zeroed record first),
// the panel redrawn with the buttons drawn and chained after it, the dispatcher reset. Each frame
// until done or quit_to_dos: ESC or a right release leaves at once, without the frame's end; with a
// code or g_gui_state the dispatch: a group-100 id finds its slot: a leave (action 10) sets done,
// another action runs building_action(type, action, number, animation) and resets the dispatcher;
// either ends the walk; another group's id goes to sysmenu_run; then the animation, the cycling and
// the frame's end. Leaving: unchained, reset, the buttons and the animation freed, the panel
// redrawn. GD:RL-4 (AD-10): a type outside 0-7, where the original read past g_building_types, is
// FATAL_PORT before the read; no panel before the chain's first write; a NULL animation after its
// load. error_exit stays at its place (GD:RL-22). It pushes no save-under record (AD-12).
// Original: SF3 building_screen (OVL06:0BB4)
void building_screen(int16_t number, int16_t type)
{
    SJ_TRACE_FN();
    if ((uint16_t)type >= BUILDING_TYPES) {
        proc_fatal(FATAL_PORT, 0, "building_screen");
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_building_name_fmt, g_building_types[type],
             (int)number);
    PRT prt;
    if (port_file_load(&prt, g_sprintf_buf) != 0) {
        return;
    }
    MDA_ANIM *anim = port_anim_load(g_sprintf_buf, "building_screen");
    GADGET *buttons = btn_load(g_sprintf_buf);
    if (buttons == NULL) {
        error_exit(ERROR_BUILDING_BTN);
    }
    briefing_clear_picture();
    mpl_load(g_sprintf_buf);
    video_set_palette(g_palette);
    size_t len = strlen(g_sprintf_buf);
    if (len + sizeof str_ext_cyl <= sizeof g_sprintf_buf) {
        memcpy(g_sprintf_buf + len, str_ext_cyl, sizeof str_ext_cyl);
    }
    PAL_CYCLE cycle;
    memset(&cycle, 0, sizeof cycle);
    pal_cycle_load(g_sprintf_buf, &cycle);
    button_panel_redraw();
    gui_redraw_buttons(buttons);
    port_panel_check("building_screen");
    g_panel_last_button->next = buttons;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    bool done = false;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    while (!done && g_sf3.quit_to_dos == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        if (g_prefs.button_anims != 0) {
            gui_update_anims(g_screen_buttons);
        }
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            if (ev.code == KEY_ESC || ev.type == EV_RIGHT_RELEASE) {
                break;
            }
            code = ev.code;
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_screen_buttons, &res, &ev, buttons->id) != 0) {
            if (res.value == GROUP_SCREEN) {
                for (int i = 0; i < PRT_SLOTS; i++) {
                    const PRT_BUTTON *slot = &prt.buttons[i];
                    if (slot->button != res.id) {
                        continue;
                    }
                    if (slot->action == ACTION_LEAVE) {
                        done = true;
                    } else {
                        building_action(type, slot->action, number, anim);
                        gui_dispatch(g_screen_buttons, NULL, NULL, -1);
                    }
                    break;
                }
            } else {
                sysmenu_run(res.id);
            }
        }
        mda_update(anim);
        pal_cycle_step(&cycle);
        screen_update_end();
    }
    g_panel_last_button->next = NULL;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_controls_free(buttons);
    mda_free(anim);
    button_panel_redraw();
}

// TA-1.0.1.9 §4.1, §4.3 (CP_267 D-4, F-4): types 1-7 temple_action(action, number),
// hall_action(action, anim, number), drydock_action(action, number), bank_action(action, number),
// tavern_action, warehouse_action and store_action (action, number); number is the DI the
// original's three one-argument calls carry (AD-5). Any other type is error_exit(209h) (GD:RL-22).
// Original: SF3 building_action (OVL06:0B17)
void building_action(int16_t type, int16_t action, int16_t number, MDA_ANIM *anim)
{
    SJ_TRACE_FN();
    switch (type) {
    case TYPE_TEMPLE:
        temple_action(action, number);
        return;
    case TYPE_HALL:
        hall_action(action, anim, number);
        return;
    case TYPE_DRYDOCK:
        drydock_action(action, number);
        return;
    case TYPE_BANK:
        bank_action(action, number);
        return;
    case TYPE_TAVERN:
        tavern_action(action, number);
        return;
    case TYPE_WAREHOUSE:
        warehouse_action(action, number);
        return;
    case TYPE_STORE:
        store_action(action, number);
        return;
    default:
        break;
    }
    error_exit(ERROR_BUILDING_TYPE);
}

// TA-1.0.1.9 §4.3, §4.11 (a rule function on w, s and rng; CP_267 D-5, F-9): from 7 days after the
// week's date (or before it) the date becomes w's, the five counters base[0..4], week_updated 1
// and week_mission_pick; else week_updated 0. From 30 days after the month's date (or before it)
// the date becomes w's, loan_months + 1 (a byte) and the loan + its interest, loan x 10 / 100
// (32-bit, signed, truncating) at least 10 (GD:RL-1, §13: the ten-gold loan), the sum wrapping.
// The differences are the original's 16-bit products and sums. port is not read. It reads and
// writes only w's week_updated and mission.done, s's port_ledger and rng.
// Original: SF3 port_ledger_update (OVL06:0945)
void port_ledger_update(World *w, Sf3SceneState *s, int16_t port, BorlandRand *rng)
{
    SJ_TRACE_FN();
    (void)port;
    ROL *l = &s->port_ledger;
    int16_t week = port_days_since(w, l->week_year, l->week_day);
    if (week < WEEK_DAYS && week >= 0) {
        w->dgroup.week_updated = 0;
    } else {
        l->week_year = w->dgroup.year;
        l->week_day = w->dgroup.day;
        l->officers = l->base[3];
        l->sailors = l->base[2];
        l->cargo_jobs = l->base[0];
        l->rumors = l->base[1];
        l->jobs = l->base[4];
        w->dgroup.week_updated = 1;
        week_mission_pick(w, s, rng);
    }
    int32_t loan = l->loan;
    int16_t month = port_days_since(w, l->month_year, l->month_day);
    if (month > MONTH_LAST || month < 0) {
        l->month_year = w->dgroup.year;
        l->month_day = w->dgroup.day;
        l->loan_months = (uint8_t)(l->loan_months + 1u);
        int32_t interest = port_s32((uint32_t)l->loan * (uint32_t)INTEREST_TIMES) / INTEREST_PER;
        if (interest < INTEREST_MIN) {
            interest = INTEREST_MIN;
        }
        loan = port_s32((uint32_t)interest + (uint32_t)loan);
    }
    l->loan = loan;
}

// TA-1.0.1.9 §4.3, §4.11 (a rule function on w, s and rng; CP_267 D-5, F-10): all 36 of w's
// mission.done bytes nonzero clears them; then (rand x 36) / 8000h until a zero byte, its low byte
// into s's port_ledger.sailor_dice.bonus (ROL +28h). The index is 0-35 and a zero byte exists, so
// the draws end. It reads and writes only those and rng.
// Original: SF3 week_mission_pick (OVL06:08CD)
void week_mission_pick(World *w, Sf3SceneState *s, BorlandRand *rng)
{
    SJ_TRACE_FN();
    uint8_t *done = w->game.mission.done;
    int marked = 0;
    for (int i = 0; i < MISSIONS; i++) {
        if (done[i] != 0) {
            marked++;
        }
    }
    if (marked == MISSIONS) {
        for (int i = 0; i < MISSIONS; i++) {
            done[i] = 0;
        }
    }
    int16_t index;
    do {
        int32_t r = brand_rand(rng);
        index = (int16_t)(r * MISSIONS / RAND_RANGE);
    } while (done[index] != 0);
    s->port_ledger.sailor_dice.bonus = (uint8_t)index;
}

// TA-1.0.1.9 §4.3 (CP_267 D-6, F-11): with mission.active, state bit 3 clear and flags bit 0:
// without flags bit 2 docking at mission.planet and mission.port (dock_planet, dock_port_button)
// sets bit 3; with it, before bit 1 the same dock shows "YOU ARE GIVEN A PACKAGE TO DELIVER." in
// 20h between mouse_show and mouse_hide and sets bit 1, after it docking at planet2 and port2 sets
// bit 3. The compares are the original's bytes, mission.planet's (int8_t) among them.
// Original: SF3 mission_port_check (OVL06:0A26)
void mission_port_check(void)
{
    SJ_TRACE_FN();
    MISSION *m = &g_world.game.mission;
    const WorldDgroup *d = &g_world.dgroup;
    if (m->active == 0 || (m->state & STATE_DONE) != 0 || (m->flags & MISSION_PORT) == 0) {
        return;
    }
    bool first = (uint8_t)m->planet == d->dock_planet && m->port == d->dock_port_button;
    if ((m->flags & MISSION_DELIVERY) == 0) {
        if (first) {
            m->state = (uint8_t)(m->state | STATE_DONE);
        }
    } else if ((m->state & STATE_GIVEN) == 0) {
        if (first) {
            mouse_show();
            gui_message_box(str_package_given, COLOR_BOX, 0, 0);
            mouse_hide();
            m->state = (uint8_t)(m->state | STATE_GIVEN);
        }
    } else if (m->planet2 == d->dock_planet && m->port2 == d->dock_port_button) {
        m->state = (uint8_t)(m->state | STATE_DONE);
    }
}

// TA-1.0.1.9 §4.3, §4.11 (CP_267 D-7, F-12): name opened "r": NULL zeroes *cycle and returns 1;
// else up to its first 6 bytes read over *cycle's (a short file keeps the bytes it misses, as
// C4's readers), the file closed, 0. A second record is never read. File I/O only.
// Original: SF3 pal_cycle_load (CODE_196B:0000)
int16_t pal_cycle_load(const char *name, PAL_CYCLE *cycle)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(name, str_cyl_mode_r);
    if (f == NULL) {
        memset(cycle, 0, sizeof *cycle);
        return 1;
    }
    uint8_t rec[PAL_CYCLE_SIZE];
    world_pal_cycle_write(cycle, rec);
    (void)file_read(f, rec, sizeof rec);
    file_close(f);
    world_pal_cycle_read(rec, cycle);
    return 0;
}

// TA-1.0.1.9 §4.3 (CP_267 D-7, F-13): mode 0 does nothing; otherwise, once next is below
// g_timer_ticks (unsigned 16-bit), next = ticks + delay (16-bit) and g_palette's entries
// first..last rotate by one: mode 1 up (last to first), any other mode down (first to last); then
// the DAC. GD:RL-4 (AD-10): last below first, where the original moved 64 KiB past g_palette, is
// FATAL_PORT before the copies; every shipped .cyl has first < last.
// Original: SF3 pal_cycle_step (CODE_196B:00CC)
void pal_cycle_step(PAL_CYCLE *cycle)
{
    SJ_TRACE_FN();
    if (cycle->mode == 0 || !(cycle->next < g_timer_ticks)) {
        return;
    }
    cycle->next = (uint16_t)(g_timer_ticks + cycle->delay);
    if (cycle->last < cycle->first) {
        proc_fatal(FATAL_PORT, 0, "pal_cycle_step");
    }
    size_t first = (size_t)cycle->first * PAL_ENTRY;
    size_t last = (size_t)cycle->last * PAL_ENTRY;
    size_t n = last - first;
    uint8_t entry[PAL_ENTRY];
    if (cycle->mode == 1) {
        memcpy(entry, g_palette + last, PAL_ENTRY);
        memmove(g_palette + first + PAL_ENTRY, g_palette + first, n);
        memcpy(g_palette + first, entry, PAL_ENTRY);
    } else {
        memcpy(entry, g_palette + first, PAL_ENTRY);
        memmove(g_palette + first, g_palette + first + PAL_ENTRY, n);
        memcpy(g_palette + last, entry, PAL_ENTRY);
    }
    video_set_palette(g_palette);
}

// [DR-1.0.1 #268] --------------------------------------------------------- the taxes and the wages

// TA-1.0.1.9 §4.1, §4.3 (CP_268 D-2; F-7): taxes_owed 0 (both words) shows "YOU OWE NO TAXES." in
// 20h and nothing else. Otherwise "YOU OWE %ld GP TAXES, PAY?" in g_sprintf_buf and the input box
// (length 9) prefilled with "%ld" of the gold or, when the gold is above it, the debt (signed 32);
// its ESC gives esc_result, the DI the original's caller holds (AD-5). CANCEL (0), an amount of 0
// or less, or one that, capped at the gold and then at the debt, is under 40 % of the debt (amount
// x 100 in 32 bits over the debt, signed: GD:RL-1, §13) is cargo_confiscate(): the gold and the
// hold go and the debt stays. Else the amount leaves the gold and the debt (32-bit), then "THANK
// YOU FOR PAYING YOUR TAXES." or "YOU NOW OWE %ld GP TAXES." in 20h. The debt is not 0 at its
// division. It pushes no save-under record (AD-12).
// Original: SF3 taxes_pay (OVL06:028F)
void taxes_pay(int16_t esc_result)
{
    SJ_TRACE_FN();
    ROL *l = &g_sf3.port_ledger;
    CHARACTER *capt = &g_party.crew[0];
    if (l->taxes_owed == 0) {
        gui_message_box(str_taxes_none, COLOR_BOX, 0, 0);
        return;
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_taxes_owe_fmt, (long)l->taxes_owed);
    char text[PREFILL];
    snprintf(text, sizeof text, str_wages_ld_fmt,
             (long)(capt->gold <= l->taxes_owed ? capt->gold : l->taxes_owed));
    bool confiscate = true;
    if (gui_input_box(text, COLOR_BOX, g_sprintf_buf, TAXES_LEN, esc_result) != 0) {
        int32_t amount = port_s32((uint32_t)atol(text));
        if (amount > 0) {
            if (amount > capt->gold) {
                amount = capt->gold;
            }
            if (amount > l->taxes_owed) {
                amount = l->taxes_owed;
            }
            if (port_ldiv(port_mul(amount, PERCENT), l->taxes_owed) >= TAXES_MIN_PCT) {
                confiscate = false;
                capt->gold = port_sub(capt->gold, amount);
                l->taxes_owed = port_sub(l->taxes_owed, amount);
                if (l->taxes_owed == 0) {
                    gui_message_box(str_taxes_thanks, COLOR_BOX, 0, 0);
                } else {
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_taxes_now_owe_fmt,
                             (long)l->taxes_owed);
                    gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
                }
            }
        }
    }
    if (confiscate) {
        cargo_confiscate();
    }
}

// CP_268 F-9, F-11 (D-1; TA-1.0.1.8 AD-17 (a)): MANIFEST's controls, each record's colour 20h (the
// record's word +10h; the original also zeroed its word +12h, which the port's GUI_BUTTON has no
// field for, as CP_237 F-2 and CP_238 F-2 read it) and its place moved by (B0h, 17h) in 16 bits; a
// control that is no button or has no record, through which the original wrote, is FATAL_PORT
// "taxes_assess" first (MANIFEST.BTN holds one button).
static void port_taxes_place(GADGET *list)
{
    for (GADGET *g = list; g != NULL; g = g->next) {
        if (g->type != BOX_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "taxes_assess");
        }
        ((GUI_BUTTON *)g->data)->color = COLOR_BOX;
        g->x = port_s16((uint16_t)((uint16_t)g->x + BOX_X));
        g->y = port_s16((uint16_t)((uint16_t)g->y + BOX_Y));
    }
}

// One of the TAXES box's rows from row (its label at B5h in 20h, "%ld GP" of value at x in 0Fh).
static void port_taxes_row(int16_t row, const char *label, int16_t x, int32_t value)
{
    text_draw_shadowed(BOX_LABEL_X, (int16_t)(BOX_Y + row), COLOR_BOX, label);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_taxes_gp_fmt, (long)value);
    text_draw_shadowed(x, (int16_t)(BOX_Y + row), BOX_VALUE, g_sprintf_buf);
}

// CP_268 F-9, F-10 (D-1): the TAXES box. The cursor hidden, the panel redrawn, a zeroed panel (B2h,
// 19h) 87h x 74h, flags 40h, drawn raised; MANIFEST.BTN (NULL: error_exit(D4h), kept: btn_load
// never gives NULL) placed (port_taxes_place), the dispatcher reset with it, drawn; (B0h, 17h)-
// (13Ch, 8Dh) marked; the title "TAXES" (82h wide at (B1h, 1Bh)); from row 4 each nonzero line 8
// px down: MOORAGE TAX (its value at F1h), AIR TAX (DCh), CARGO TAX and INTEREST (E6h); then TOTAL
// NEW TAX (F8h) and TOTAL TAX, the debt (E4h); 16 px down "PLEASE PAY AT THE", 8 px down
// "GOVERNMENT BUILDING."; presented, the cursor shown. Each tick: the cursor erased; an event's
// code kept (the word is written only on an event, kept across passes); ESC or a right release
// leaves at once, without the pass's cursor and present; with a code or g_gui_state, the dispatch
// with the first control's id, EXIT (14h) ending the loop after the pass's cursor and present.
// Then MANIFEST freed and the panel redrawn; the cursor stays shown. The event and the result are
// zeroed once (CP_236 F-8).
static void port_taxes_box(int32_t moorage, int32_t air, int32_t cargo, int32_t interest,
                           int32_t fresh, int32_t owed)
{
    mouse_hide();
    button_panel_redraw();
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = BOX_X + BOX_PANEL_D;
    panel.y = BOX_Y + BOX_PANEL_D;
    panel.w = BOX_PANEL_W;
    panel.h = BOX_PANEL_H;
    panel.flags = BOX_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    GADGET *list = btn_load(str_taxes_manifest_btn);
    if (list == NULL) {
        error_exit(ERROR_MANIFEST_BTN);
    }
    port_taxes_place(list);
    gui_dispatch(list, NULL, NULL, -1);
    gui_draw_controls(list);
    RECT r = {BOX_X, BOX_Y, BOX_X2, BOX_Y2};
    drawbuf_mark_dirty(&r);
    int16_t row = BOX_ROW0;
    gui_draw_title(BOX_TITLE_W, BOX_TITLE_X, (int16_t)(BOX_Y + row), str_taxes_title);
    if (moorage != 0) {
        row = (int16_t)(row + BOX_ROW);
        port_taxes_row(row, str_moorage_tax, BOX_MOORAGE_X, moorage);
    }
    if (air != 0) {
        row = (int16_t)(row + BOX_ROW);
        port_taxes_row(row, str_air_tax, BOX_AIR_X, air);
    }
    if (cargo != 0) {
        row = (int16_t)(row + BOX_ROW);
        port_taxes_row(row, str_cargo_tax, BOX_CARGO_X, cargo);
    }
    if (interest != 0) {
        row = (int16_t)(row + BOX_ROW);
        port_taxes_row(row, str_taxes_interest, BOX_CARGO_X, interest);
    }
    row = (int16_t)(row + BOX_ROW);
    port_taxes_row(row, str_total_new_tax, BOX_NEW_X, fresh);
    row = (int16_t)(row + BOX_ROW);
    port_taxes_row(row, str_total_tax, BOX_TOTAL_X, owed);
    row = (int16_t)(row + 2 * BOX_ROW);
    text_draw_shadowed(BOX_LABEL_X, (int16_t)(BOX_Y + row), COLOR_BOX, str_please_pay_at);
    row = (int16_t)(row + BOX_ROW);
    text_draw_shadowed(BOX_LABEL_X, (int16_t)(BOX_Y + row), COLOR_BOX, str_government_building);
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
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(list, &res, &ev, list->id) != 0 &&
            res.id == BOX_EXIT) {
            done = true;
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    gui_controls_free(list);
    button_panel_redraw();
}

// TA-1.0.1.9 §4.3 (CP_268 D-3; F-8 to F-11): the new taxes on port_ledger: the moorage (a word,
// signed), the air (air_tax x our ship's tonnage, a 16-bit product, signed), the cargo (cargo_tax
// x ((ship_assets_value() - 50000, below 0 0) / 1000), 32-bit) and the interest (taxes_owed / 10,
// truncating), their sum added to taxes_owed (32-bit). A debt of 0 then returns; else the TAXES
// box (port_taxes_box) waits for EXIT, ESC or a right release. GD:RL-4 (AD-10, C8:AD-17 (a)): a
// MANIFEST control that is no button or has no record is FATAL_PORT "taxes_assess" before the
// write; error_exit D4h stays at its place (GD:RL-22). It pushes no save-under record (AD-12).
// Original: SF3 taxes_assess (OVL06:0435)
void taxes_assess(void)
{
    SJ_TRACE_FN();
    ROL *l = &g_sf3.port_ledger;
    int32_t moorage = l->moorage_tax;
    int32_t air =
        port_s16((uint16_t)((uint32_t)(uint16_t)l->air_tax * (uint16_t)g_world.game.ship.tonnage));
    int32_t assets = port_sub(ship_assets_value(&g_world), ASSETS_FREE);
    if (assets < 0) {
        assets = 0;
    }
    int32_t cargo = port_mul(l->cargo_tax, assets / CARGO_PER);
    int32_t interest = l->taxes_owed / INTEREST_DIV;
    int32_t fresh = port_add(port_add(port_add(moorage, air), cargo), interest);
    l->taxes_owed = port_add(l->taxes_owed, fresh);
    if (l->taxes_owed == 0) {
        return;
    }
    port_taxes_box(moorage, air, cargo, interest, fresh, l->taxes_owed);
}

// TA-1.0.1.9 §4.1, §4.3, AD-9, AD-14 (CP_268 D-4, D-11; F-1 to F-6, F-12, F-13): no sailors
// (sailor_count 0) returns 1 at once. Else the wages: days = (year - wages_year) x 365 + (day -
// wages_day) in 16 bits, sailor_count x (days << 2) in 32 bits / 30, at least sailor_count;
// "CREW WAGES ARE %ld GP, HOW MUCH DO YOU PAY?" in g_sprintf_buf and the input box (length 8)
// prefilled with "%ld" of the wages or, when the wages are above it, the gold; its ESC gives 0,
// port_screen's DI (TA:§4.1). CANCEL returns 0, the gold and the date kept. Else 1: the amount
// (below 0 0, then at most the gold, then at most the wages, signed 32) leaves the gold (32-bit);
// equal to the wages "THE CREW HAPPILY BOARDS SHIP, READY FOR ACTION."; else the prestige byte - 1
// (wrapping) and n = (sailor_count x (100 - amount x 100 / wages), the 16-bit product's low word) /
// 100; n not 0 shows "%d OF YOUR CREW LEAVES FOR LACK OF PAY.", calls crew_sailors_change(-n),
// ship_speed_update and ship_crew_update with penalty 0 (EASY: speed at least 8, signed; maneuver
// 0) and sets reverse_speed_max to the speed up to 2 (signed). Both payments set the wages date to
// today. Past the sailors' test the prestige is kept at -110 or more (signed byte). GD:PD-84 and
// GD:PD-68 at the wages (AD-14, AD-9): wages of 0 give n = 0 without the division; n below 0 gives
// crew_sailors_change(min(-n, space_sailor_room()), at least 0), the room read after the box. It
// pushes no save-under record (AD-12).
// Original: SF3 crew_wages_pay (OVL06:0000)
int16_t crew_wages_pay(void)
{
    SJ_TRACE_FN();
    int16_t sailors = g_party.sailor_count;
    if (sailors == 0) {
        return 1;
    }
    SF3_GAME *game = &g_world.game;
    CHARACTER *capt = &g_party.crew[0];
    int16_t days = port_days_since(&g_world, game->wages_year, game->wages_day);
    int32_t wages =
        port_ldiv(port_mul(sailors, port_s32((uint32_t)(int32_t)days << WAGES_SHIFT)), WAGES_DIV);
    if (wages < sailors) {
        wages = sailors;
    }
    char text[PREFILL];
    snprintf(text, sizeof text, str_wages_ld_fmt, (long)(wages <= capt->gold ? wages : capt->gold));
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_wages_prompt_fmt, (long)wages);
    int16_t result = 0;
    if (gui_input_box(text, COLOR_BOX, g_sprintf_buf, WAGES_LEN, 0) != 0) {
        result = 1;
        int32_t amount = port_s32((uint32_t)atol(text));
        if (amount < 0) {
            amount = 0;
        }
        if (amount > capt->gold) {
            amount = capt->gold;
        }
        if (amount > wages) {
            amount = wages;
        }
        capt->gold = port_sub(capt->gold, amount);
        if (amount == wages) {
            gui_message_box(str_wages_paid, COLOR_BOX, 0, 0);
        } else {
            capt->prestige = port_s8((uint8_t)((uint8_t)capt->prestige - 1u));
            int16_t n = 0;
            // [DR-1.0.1 #268] GD:PD-84 (TA:AD-14; CP_268 D-11 (a)): wages of 0, which the original
            // divided by (a divide error at 543D5), give n = 0 without the division: nobody leaves.
            if (wages != 0) {
                int32_t pct = port_sub(PERCENT, port_ldiv(port_mul(amount, PERCENT), wages));
                int32_t product = (int32_t)sailors * port_s16((uint16_t)(uint32_t)pct);
                n = (int16_t)(port_s16((uint16_t)(uint32_t)product) / PERCENT);
            }
            if (n != 0) {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_crew_leaves_fmt, (int)n);
                gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
                int16_t count = (int16_t)-n; // |n| <= 327: a 16-bit value over 100
                // [DR-1.0.1 #268] GD:PD-68 at the wages (TA:AD-9; CP_268 D-11 (b)): a negative n,
                // which the original passed on as a join, is capped at the room under 110 sailors,
                // read here, after the box; the call is made with 0 too.
                if (n < 0) {
                    int16_t room = space_sailor_room();
                    if (count > room) {
                        count = room;
                    }
                    if (count < 0) {
                        count = 0;
                    }
                }
                crew_sailors_change(&g_world, &g_party, count, &g_rand);
                SHIP *ship = &game->ship;
                ship_speed_update(&g_party, ship, 0, &g_rand);
                if (g_prefs.difficulty == 0 && port_s8(ship->speed) < EASY_SPEED) {
                    ship->speed = EASY_SPEED;
                }
                ship_crew_update(&g_world, &g_party, ship, 0);
                if (g_prefs.difficulty == 0) {
                    ship->maneuver = 0;
                }
                int8_t speed = port_s8(ship->speed);
                g_world.dgroup.reverse_speed_max =
                    (int16_t)(speed > REVERSE_MAX ? REVERSE_MAX : speed);
            }
        }
        game->wages_year = g_world.dgroup.year;
        game->wages_day = g_world.dgroup.day;
    }
    if (capt->prestige < PRESTIGE_MIN) {
        capt->prestige = PRESTIGE_MIN;
    }
    return result;
}

// [DR-1.0.1 #268] TA-1.0.1.9 §4.3, AD-9 (CP_268 D-12; C-7): the room under 110 sailors that
// crew_sailors_change would leave: DEFAULT.CRW opened "r" (none: 110); its count word (signed: a
// negative count keeps none), then up to that many 20Ch records, a short read ending the walk,
// counting those with hit points above -10 (signed), the records crew_sailors_change keeps
// (SJ_decomp src/sf3/OVL36.c 243-255); the file closed; 110 less that count. Port-only: no trace,
// no original ported. Its callers: crew_wages_pay's GD:PD-68 branch; T-6.1's tavern_recruit.
int16_t space_sailor_room(void)
{
    FILEOBJ *f = file_open(str_room_crw, str_room_mode_r);
    if (f == NULL) {
        return SAILORS_MAX;
    }
    int16_t kept = 0;
    uint8_t word[2] = {0, 0};
    if (file_read(f, word, sizeof word) == sizeof word) {
        int16_t count = port_s16((uint16_t)(word[0] | (uint16_t)(word[1] << 8)));
        uint8_t rec[CHARACTER_SIZE];
        CHARACTER ch;
        for (int16_t i = 0; i < count; i++) {
            if (file_read(f, rec, CHARACTER_SIZE) != CHARACTER_SIZE) {
                break;
            }
            world_character_read(rec, &ch);
            if (ch.hp > HP_DEAD) {
                kept = (int16_t)(kept + 1);
            }
        }
    }
    file_close(f);
    return (int16_t)(SAILORS_MAX - kept);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
