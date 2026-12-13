// [DR-1.0.1 #238] [DR-1.0.1 #239] game/space: OVL20, the SHIP menu (TA-1.0.1.8 §4.1, §4.2, §4.6,
// AD-1, AD-17, AD-18; GD-1.0.1 RL-1, PD-40, AC-31, Q-15; IP-1.0.1.8 T-4.4; coding plan CP_238 D-1
// to D-5, D-8): ship_menu, ship_specs_screen with its two pages ship_specs_draw_main and
// ship_specs_draw_more, weapon_status_screen and weapon_info_show, with the tables and strings only
// they read (g_helm_names, g_ram_type_names, g_landing_names, g_air_quality_specs_names,
// g_air_bar_colors, g_hull_material_names; g_ship_class_names is space_internal.h's). GD:PD-40:
// RAM's value for ram_type 4 is empty. SJ_decomp src/sf3/OVL20.c (OVL20:0000-1D62),
// src/sf3/CODE_0000.c (g_hull_material_names) and SF3's disassembly (linear 60480-623D2);
// docs/game/sf3-crew.md "The SHIP menu", "Quirks". #239 adds REPAIRS and the cargo's helpers
// (TA-1.0.1.8 §4.4, §4.6, AD-4, AD-13, AD-17, AD-21; GD-1.0.1 RL-1, RL-5, PD-76, §13; IP-1.0.1.8
// T-4.5; coding plan CP_239 D-1 to D-5): ship_repair, repair_material_match and
// repair_material_consume (src/sf3/OVL34.c, linear 76DAC-77194), ship_cargo_space_free and
// ship_assets_value (src/sf3/CODE_0BC5.c, 1BC96-1C0C4, with g_helm_cargo_ids) and cargo_confiscate
// (src/sf3/OVL00.c, 4C2D0-4C307); docs/game/sf3-crew.md "REPAIR", "Quirks", sf3-combat.md "Other",
// sf3-encounters.md.
// [DR-1.0.1 #276] g_hull_material_names and its six strings are space_internal.h's, a second
// reader being sf3_drydock.c (CP_276 D-2).
// [DR-1.0.1 #342] g_helm_names with its strings and str_none_specs are space_internal.h's, a second
// reader being sf3_loot.c (CP_342 D-5).
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/draw/draw.h"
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
// [DR-1.0.1 #239] atol (ship_repair).
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL20's strings under their original names with their DGROUP offsets (SF3.bin; CP_238 F-10).
// [DR-1.0.1 #342] str_none_specs and the 13 helm names (2502-259C) are space_internal.h's with
// g_helm_names, a second reader being sf3_loot.c (CP_342 D-5).
SPACE_STRING(str_weapon_info_exit, 6, "E^XIT");                         /* 25A2 */
SPACE_STRING(str_weapon_name_label, 6, "NAME:");                        /* 25A8 */
SPACE_STRING(str_specs_fmt_s, 3, "%s");                                 /* 25AE */
SPACE_STRING(str_range_short, 13, "RANGE SHORT:");                      /* 25B1 */
SPACE_STRING(str_specs_fmt_d, 3, "%d");                                 /* 25BE */
SPACE_STRING(str_range_medium, 8, "MEDIUM:");                           /* 25C1 */
SPACE_STRING(str_range_long, 6, "LONG:");                               /* 25C9 */
SPACE_STRING(str_reload_time, 13, "RELOAD TIME:");                      /* 25CF */
SPACE_STRING(str_weapon_damage_label, 8, "DAMAGE:");                    /* 25DC */
SPACE_STRING(str_weapon_damage_fmt, 8, "%d - %d");                      /* 25E4 */
SPACE_STRING(str_weapon_status_label, 8, "STATUS:");                    /* 25EC */
SPACE_STRING(str_weapon_ok, 3, "OK");                                   /* 25F4 */
SPACE_STRING(str_weapon_status_damaged, 8, "DAMAGED");                  /* 25F7 */
SPACE_STRING(str_no_ship_menu, 23, "YOU DON'T HAVE A SHIP!");           /* 25FF */
SPACE_STRING(str_mem_view_weapon, 12, "view weapon");                   /* 2616 */
SPACE_STRING(str_weapon_row_name_fmt, 9, "%-30.30s");                   /* 2622 */
SPACE_STRING(str_mem_view_wepaon, 12, "view wepaon");                   /* 262B */
SPACE_STRING(str_swlook, 7, "swlook");                                  /* 2637 */
SPACE_STRING(str_ship_weapons, 13, "SHIP WEAPONS");                     /* 263E */
SPACE_STRING(str_ram_blunt, 6, "BLUNT");                                /* 264B */
SPACE_STRING(str_ram_piercing, 9, "PIERCING");                          /* 2651 */
SPACE_STRING(str_ram_grappling, 10, "GRAPPLING");                       /* 265A */
SPACE_STRING(str_landing_may_not, 8, "MAY NOT");                        /* 2664 */
SPACE_STRING(str_landing_water_only, 11, "WATER ONLY");                 /* 266C */
SPACE_STRING(str_landing_land_only, 10, "LAND ONLY");                   /* 2677 */
SPACE_STRING(str_landing_water_or_land, 14, "WATER OR LAND");           /* 2681 */
SPACE_STRING(str_air_fresh, 6, "FRESH");                                /* 268F */
SPACE_STRING(str_air_specs_fouled, 7, "FOULED");                        /* 2695 */
SPACE_STRING(str_air_specs_deadly, 7, "DEADLY");                        /* 269C */
SPACE_STRING(str_air_specs_depleted, 9, "DEPLETED");                    /* 26A3 */
SPACE_STRING(str_specs_type, 6, "TYPE:");                               /* 26AC */
SPACE_STRING(str_specs_crew, 6, "CREW:");                               /* 26B2 */
SPACE_STRING(str_specs_slash, 2, "/");                                  /* 26B8 */
SPACE_STRING(str_specs_hull, 6, "HULL:");                               /* 26BA */
SPACE_STRING(str_specs_air, 5, "AIR:");                                 /* 26C0 */
SPACE_STRING(str_specs_days_of_air, 13, "DAYS OF AIR:");                /* 26C5 */
SPACE_STRING(str_specs_air_quality, 13, "AIR QUALITY:");                /* 26D2 */
SPACE_STRING(str_specs_power_source, 14, "POWER SOURCE:");              /* 26DF */
SPACE_STRING(str_specs_ram, 5, "RAM:");                                 /* 26ED */
SPACE_STRING(str_specs_maneuverability, 17, "MANEUVERABILITY:");        /* 26F2 */
SPACE_STRING(str_specs_class_fmt, 3, "%c");                             /* 2703 */
SPACE_STRING(str_specs_ships_rating, 14, "SHIPS RATING:");              /* 2706 */
SPACE_STRING(str_specs_landing, 9, "LANDING:");                         /* 2714 */
SPACE_STRING(str_specs_keel_length, 13, "KEEL LENGTH:");                /* 271D */
SPACE_STRING(str_specs_feet_fmt, 4, "%d'");                             /* 272A */
SPACE_STRING(str_specs_beam_length, 13, "BEAM LENGTH:");                /* 272E */
SPACE_STRING(str_specs_tonnage, 9, "TONNAGE:");                         /* 273B */
SPACE_STRING(str_specs_cargo_capacity, 16, "CARGO CAPACITY:");          /* 2744 */
SPACE_STRING(str_specs_cargo_space_left, 23, "CARGO SPACE REMAINING:"); /* 2754 */
SPACE_STRING(str_specs_ship_material, 15, "SHIP MATERIAL:");            /* 276B */
SPACE_STRING(str_specs_options, 9, "OPTIONS:");                         /* 277A */
SPACE_STRING(str_option_extra_rigging, 14, "EXTRA RIGGING");            /* 2783 */
SPACE_STRING(str_option_armour_plating, 15, "ARMOUR PLATING");          /* 2791 */
SPACE_STRING(str_option_thicker_hull, 13, "THICKER HULL");              /* 27A0 */
SPACE_STRING(str_option_netting, 8, "NETTING");                         /* 27AD */
SPACE_STRING(str_option_stripped, 9, "STRIPPED");                       /* 27B5 */
SPACE_STRING(str_sfwin, 6, "sfwin");                                    /* 27BE */
SPACE_STRING(str_showshp, 8, "showshp");                                /* 27C4 */
SPACE_STRING(str_specs_shp_msh_fmt, 9, "shp%ds%d");                     /* 27CC */
SPACE_STRING(str_ship_btn, 5, "ship");                                  /* 27D5 */
SPACE_STRING(str_no_current_delivery, 21, "NO CURRENT DELIVERY.");      /* 27DA */
// [DR-1.0.1 #276] CODE_0000's materials (00B4-00D7) are space_internal.h's with their table, two
// readers (CP_276 D-2).
// [DR-1.0.1 #239] OVL34's REPAIRS strings, CODE_0BC5's and OVL00's, under their original names with
// their DGROUP offsets (SF3.bin; CP_239 F-10); 45E5 ("%d") is space_internal.h's, two readers.
SPACE_STRING(str_no_repair_in_combat, 33, "Can't Repair ship during combat.");   /* 46A2 */
SPACE_STRING(str_ship_not_damaged, 21, "SHIP IS NOT DAMAGED.");                  /* 46C3 */
SPACE_STRING(str_repair_no_crew, 32, "Not enough crew to repair ship.");         /* 46D8 */
SPACE_STRING(str_repair_default_crg, 12, "default.crg");                         /* 46F8 */
SPACE_STRING(str_repair_not_enough, 37, "NOT ENOUGH MATERIALS TO REPAIR SHIP."); /* 4704 */
SPACE_STRING(str_no_repair_material, 29, "NO REPAIR MATERIAL IN CARGO.");        /* 4729 */
SPACE_STRING(str_repair_amount_prompt, 24, "Enter amount to Repair:");           /* 4746 */
SPACE_STRING(str_hull_repaired_fmt, 25, "%d Hull Points Repaired.");             /* 475E */
SPACE_STRING(str_repair_too_much, 24, "Can't Repair that much.");                /* 4777 */
SPACE_STRING(str_cargo_default_crg, 12, "default.crg");                          /* 07B2 */
SPACE_STRING(str_confiscate_default_crg, 12, "default.crg");                     /* 1085 */
SPACE_STRING(str_gold_cargo_confiscated, 53,
             "YOUR GOLD AND CARGO ARE CONFISCATED FOR TAXES OWING!"); /* 1091 */

// The tables' sizes (CP_238 F-10): 14 helms; RAM's four names, its fifth entry PD-40's empty
// value; four landings, four air qualities with their bar colours, six materials.
// [DR-1.0.1 #342] SM_HELMS is space_internal.h's HELM_NAMES (CP_342 D-5).
enum {
    SM_HELMS = HELM_NAMES,
    SM_RAMS = 4,
    SM_RAM_PD40 = 4,
    SM_LANDINGS = 4,
    SM_QUALITIES = 4,
    SM_MATERIALS = 6
};

// [DR-1.0.1 #342] 2492, the power sources by the ship's helm, is space_internal.h's g_helm_names:
// OVL32's reader, sf3_loot.c's loot_helm_offer, is the second (CP_238 D-5, CP_342 D-5).
// 24CA, 24DA, 24EA: the names ship_specs_draw_main copies to its stack.
static const char *const g_ram_type_names[SM_RAMS] = {str_none_specs, str_ram_blunt,
                                                      str_ram_piercing, str_ram_grappling};
_Static_assert(sizeof g_ram_type_names / sizeof g_ram_type_names[0] == SM_RAMS, "24CA");
static const char *const g_landing_names[SM_LANDINGS] = {
    str_landing_may_not, str_landing_water_only, str_landing_land_only, str_landing_water_or_land};
_Static_assert(sizeof g_landing_names / sizeof g_landing_names[0] == SM_LANDINGS, "24DA");
static const char *const g_air_quality_specs_names[SM_QUALITIES] = {
    str_air_fresh, str_air_specs_fouled, str_air_specs_deadly, str_air_specs_depleted};
_Static_assert(sizeof g_air_quality_specs_names / sizeof g_air_quality_specs_names[0] ==
                   SM_QUALITIES,
               "24EA");
// 24FA: the AIR bar's colour by the air quality (the fourth word 0).
static const int16_t g_air_bar_colors[SM_QUALITIES] = {9, 0x35, 4, 0};
_Static_assert(sizeof g_air_bar_colors / sizeof g_air_bar_colors[0] == SM_QUALITIES, "24FA");
// [DR-1.0.1 #276] 009C, the hull materials by our ship's hull_material, is space_internal.h's
// g_hull_material_names (CP_276 D-2).
_Static_assert(SM_MATERIALS == HULL_MATERIALS, "009C");
// [DR-1.0.1 #239] 0726 (CODE_0BC5's): the CARGO.CRG record of each helm by ship.helm, 0 for none:
// helm 10 (FURNANCE HELM) reads record 183, CROWN OF STARS, and 11 record 184, FURNACE (CP_239
// F-7).
static const uint8_t g_helm_cargo_ids[SM_HELMS] = {0, 0, 0, 0xB5, 0xB6, 0,    0,
                                                   0, 0, 0, 0xB7, 0xB8, 0xB9, 0};
_Static_assert(sizeof g_helm_cargo_ids / sizeof g_helm_cargo_ids[0] == SM_HELMS, "0726");

// CP_238 F-1-F-7 (D-1): the colour the menu passes; the panel's corner and its zeroed panel; the
// marked areas; the ids, the value of the SHIP menu's group, its last case; the error codes; the
// enemy images and the view; the frame's centre, the rotation's period and bearings; the pages'
// rows, columns and value colour; the bars' width and scale; WEAPON STATUS's list, slider and
// blocks; INFO's button and box; the events the loops read; the ship type of no ship.
enum {
    SM_COLOR = 0x20,
    SM_X = 0xB0,
    SM_Y = 0x17,
    SM_PANEL_D = 2,
    SM_PANEL_W = 0x87,
    SM_PANEL_H = 0x74,
    SM_PANEL_FLAGS = 0x40,
    SM_SPECS_X2 = 0x8C,
    SM_SPECS_Y2 = 0x76,
    SM_STATUS_X2 = 0x8C,
    SM_STATUS_Y2 = 0x78,
    SM_ID_MORE = 0x14,
    SM_ID_EXIT = 0x15,
    SM_GROUP_SHIP = 100,
    SM_K_SPECS = 0,
    SM_K_CARGO = 1,
    SM_K_WEAPONS = 2,
    SM_K_REPAIR = 3,
    SM_K_LOG = 4,
    SM_K_MANIFEST = 5,
    SM_K_EXIT = 6,
    SM_ERR_SHIP = 0x3F9,
    SM_ERR_SHOWSHP = 0x2E6,
    SM_ERR_SHP = 0x30C,
    SM_ERR_SWLOOK = 0xF6,
    SM_ERR_ROW = 0xD4,
    SM_ERR_NONE_ROW = 0xE0,
    SM_IMAGES = 9,
    SM_VIEW_X1 = 8,
    SM_VIEW_Y1 = 7,
    SM_VIEW_X2 = 0xA7,
    SM_VIEW_Y2 = 0x8E,
    SM_FRAME_X = 0x58,
    SM_FRAME_Y = 0x4B,
    SM_FRAME_PERIOD = 15,
    SM_BEARINGS = 16,
    SM_BEARING_LAST = 15,
    SM_BEARING_HALF = 8,
    SM_MIRROR = 2,
    SM_SHP_NAME = 26,
    SM_PAGES = 2,
    SM_TITLE_W = 0x84,
    SM_TITLE_DY = 4,
    SM_FILL_D = 2,
    SM_MORE_FILL_DY = 0x0A,
    SM_FILL_X2 = 0x87,
    SM_FILL_Y2 = 0x64,
    SM_ROW0 = 0x10,
    SM_ROW_H = 8,
    SM_LABEL_X = 5,
    SM_VALUE = 0x0F,
    SM_BAR_X = 0x22,
    SM_BAR_W = 100,
    SM_BAR_SCALE = 100,
    SM_BAR_FULL = 100,
    SM_BAR_LOW = 50,
    SM_BAR_RED = 4,
    SM_BAR_GREEN = 2,
    SM_FIX_SHIFT = 12,
    SM_AIR_SHIFT = 6,
    SM_AIR_FRESH = 50,
    SM_CLASS_LETTER = 0x41,
    SM_OPTIONS_ROW = 0x40,
    SM_SLOTS = 10,
    SM_ROW_BLOCK = 0x32,
    SM_STATUS_TITLE_Y = 0x1B,
    SM_LIST_ID = 0x3E9,
    SM_SLIDER_ID = 0x3EA,
    SM_TYPE_BUTTON = 1,
    SM_TYPE_SLIDER = 2,
    SM_TYPE_LIST = 4,
    SM_CONTROL_DY = 0x0E,
    SM_CONTROL_H = 0x53,
    SM_LIST_DX = 6,
    SM_LIST_W = 0x6C,
    SM_LIST_COLOR = 0x1E,
    SM_LIST_MARKED = 1,
    SM_LIST_CURRENT = 0x14,
    SM_LIST_CURRENT_MARKED = 4,
    SM_LIST_BAR = 0x1E,
    SM_LIST_FONT = 1,
    SM_LIST_BOX = 0x27,
    SM_SLIDER_DX = 0x76,
    SM_SLIDER_W = 0x0F,
    SM_SLIDER_MAX = 0x52,
    SM_SLIDER_PAGE = 10,
    SM_SLIDER_FLAGS = 5,
    SM_PASSTHROUGH = 7,
    SM_INFO_ID = 0x14,
    SM_INFO_GROUP = 0x3EB,
    SM_INFO_X = 0xE2,
    SM_INFO_Y = 0x64,
    SM_INFO_W = 0x1E,
    SM_INFO_H = 0x0F,
    SM_INFO_HOTKEY = 0x58,
    SM_INFO_X1 = 0xB2,
    SM_INFO_X2 = 0x137,
    SM_INFO_TOP = 0x17,
    SM_INFO_Y1 = 0x0A,
    SM_INFO_Y2 = 0x74,
    SM_INFO_ROW0 = 0x10,
    SM_INFO_LABEL_X = 0xB5,
    SM_KEY_ESC = 0x1B,
    SM_EV_RIGHT_RELEASE = 4,
    SM_NO_SHIP = 0xFF
};
_Static_assert(sizeof g_sf3.enemy_ship_images / sizeof g_sf3.enemy_ship_images[0] == SM_IMAGES,
               "6A8E");
_Static_assert(sizeof g_ship_offsets / sizeof g_ship_offsets[0] == SM_BEARINGS, "offsets");
_Static_assert(sizeof g_world.game.weapons / sizeof g_world.game.weapons[0] == SM_SLOTS, "3D2");
_Static_assert(sizeof g_world.game.ship.slots / sizeof g_world.game.ship.slots[0] == SM_SLOTS,
               "D6");
_Static_assert((SM_VIEW_X2 - SM_VIEW_X1 + 1) * (SM_VIEW_Y2 - SM_VIEW_Y1 + 1) <= 24000, "view");

// The MSH header (MSH.md "Layout"): the packed size, the unpack id, width, height, flags (bit 3
// packed), the payload.
enum {
    SM_MSH_PACKED_SIZE = 0,
    SM_MSH_ID = 2,
    SM_MSH_WIDTH = 4,
    SM_MSH_HEIGHT = 6,
    SM_MSH_FLAGS = 8,
    SM_MSH_DATA = 9,
    SM_MSH_PACKED = 8
};

// A button's redraw-on-select bit cleared (flags & FFF7h); a slider's track (flags bit 2) and its
// drag bit (state bit 0); the options' five bits.
#define SM_BUTTON_FLAGS_KEEP 0xFFF7u
#define SM_SLIDER_TRACK 0x0004u
#define SM_SLIDER_DRAGGING 0x0001u
#define SM_OPT_RIGGING 0x01u
#define SM_OPT_ARMOUR 0x02u
#define SM_OPT_THICKER 0x04u
#define SM_OPT_NETTING 0x08u
#define SM_OPT_STRIPPED 0x10u

// [DR-1.0.1 #239] CP_239 F-1-F-6 (D-1): the materials' item bounds (wood 134-143, metal 147-1150,
// stone 171; material 0 and 1 wood, 2 metal, 3 stone); a material record's kind; a line of the
// hold (4000); the fight's state that refuses; the crew a repair needs and the crew per day's
// work; the days' factor and floor and the year's days; the box's length and the buffer; a
// weapon's CARGO.CRG record past its item; the price bound of the fine value; the assets' floor.
enum {
    SM_WOOD_ABOVE = 0x85,
    SM_WOOD_BELOW = 0x90,
    SM_METAL_ABOVE = 0x92,
    SM_METAL_BELOW = 0x47F,
    SM_STONE = 0xAB,
    SM_MAT_WOOD = 0,
    SM_MAT_THICK_WOOD = 1,
    SM_MAT_METAL = 2,
    SM_MAT_STONE = 3,
    SM_KIND_MATERIAL = 1,
    SM_LINE = 4000,
    SM_IN_COMBAT = 1,
    SM_REPAIR_CREW = 5,
    SM_CREW_PER_DAY = 5,
    SM_DAY_FACTOR = 7,
    SM_DAYS_MIN = 2,
    SM_YEAR_DAYS = 0x16D,
    SM_AMOUNT_LEN = 9,
    SM_AMOUNT_BUF = 16,
    SM_WEAPON_RECORD = 0x0B,
    SM_PRICE_BOUND = 1000000,
    SM_ASSETS_MIN = 1000
};

// CP_238 F-8 (D-1): the original's words without UB, as sf3_assign.c's crew_* helpers: a value's
// low 16 bits and a 32-bit pattern, signed; LXMUL@ (the low 32 bits), LXLSH@ by 12 (the bits
// shifted out lost), LDIV@ (truncating; -2^31 / -1 is -2^31) and LXRSH@ by 12 (arithmetic).
static int16_t shipmenu_s16(int32_t v)
{
    uint16_t u = (uint16_t)(uint32_t)v;
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int32_t shipmenu_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int32_t shipmenu_mul(int32_t a, int32_t b)
{
    return shipmenu_s32((uint32_t)a * (uint32_t)b);
}

static int32_t shipmenu_shl12(int32_t v) { return shipmenu_s32((uint32_t)v << SM_FIX_SHIFT); }

static int32_t shipmenu_ldiv(int32_t a, int32_t b)
{
    return shipmenu_s32((uint32_t)(uint64_t)((int64_t)a / (int64_t)b));
}

static int32_t shipmenu_sar(int32_t v, int n)
{
    uint32_t u = (uint32_t)v;
    uint32_t fill = (u & 0x80000000u) != 0u ? ~(0xFFFFFFFFu >> n) : 0u;
    return shipmenu_s32((u >> n) | fill);
}

// [DR-1.0.1 #239] a + b in 32 bits, as the original's add/adc sums (CP_239 F-9).
static int32_t shipmenu_add(int32_t a, int32_t b)
{
    return shipmenu_s32((uint32_t)a + (uint32_t)b);
}

// [DR-1.0.1 #239] CP_239 F-5 (D-1): one record's value from its amount (4000 a line, unsigned) and
// price: a price below 1,000,000 as a signed long (a negative one too) gives ((amount << 12) / 4000
// x price) >> 12, else price / 4000 x amount, each product's low 32 bits, the shift arithmetic
// (LXLSH@, LDIV@, LXMUL@, LXRSH@). Port-only: ship_assets_value's three loops share it; no trace.
static int32_t shipmenu_cargo_value(uint16_t amount, int32_t price)
{
    if (price < SM_PRICE_BOUND) {
        int32_t lines = shipmenu_ldiv(shipmenu_shl12((int32_t)amount), SM_LINE);
        return shipmenu_sar(shipmenu_mul(lines, price), SM_FIX_SHIFT);
    }
    return shipmenu_mul(shipmenu_ldiv(price, SM_LINE), (int32_t)amount);
}

// x + d in 16 bits, as the original's coordinates.
static int16_t shipmenu_at(int16_t x, int32_t d) { return shipmenu_s16((int32_t)x + d); }

static uint16_t shipmenu_u16(const uint8_t *p, int off)
{
    return (uint16_t)(p[off] | ((uint16_t)p[off + 1] << 8));
}

// AD-17 (c) (D-3): a name of 31 bytes without a NUL, which the original read past, is FATAL_PORT
// before its read (SHIPS.SHI's names reach 18 characters, the item files' 24).
static void shipmenu_name_ok(const char *name, size_t size, const char *fn)
{
    if (memchr(name, '\0', size) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
}

// CP_238 F-2's walk (D-1; AD-17 (a)) for SHOWSHP and SWLOOK: each control's colour (the record's
// word +10h; the original also zeroed its word +12h, which the port's GUI_BUTTON has no field for:
// CP_237 F-2) and its place moved by (B0h, 17h); a control that is no button or has no record,
// through which the original wrote that colour, is FATAL_PORT first.
static void shipmenu_place_buttons(GADGET *list, int16_t color, const char *fn)
{
    for (GADGET *g = list; g != NULL; g = g->next) {
        if (g->type != SM_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        ((GUI_BUTTON *)g->data)->color = color;
        g->x = shipmenu_at(g->x, SM_X);
        g->y = shipmenu_at(g->y, SM_Y);
    }
}

// The two screens' zeroed panel (B2h, 19h) 87h x 74h, flags 40h, drawn raised.
static void shipmenu_panel(void)
{
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = SM_X + SM_PANEL_D;
    panel.y = SM_Y + SM_PANEL_D;
    panel.w = SM_PANEL_W;
    panel.h = SM_PANEL_H;
    panel.flags = SM_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
}

// The panel's buttons after its last one redrawn; no panel button, which the original read
// through at 0000:0000, is FATAL_PORT before the read (AD-17 (a); sysmenu_run refuses it first).
static void shipmenu_panel_next_redraw(const char *fn)
{
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    gui_redraw_buttons(g_panel_last_button->next);
}

// ---------------------------------------------------------------------------- weapon_info_show

// TA-1.0.1.8 §4.6 (CP_238 F-7): the INFO panel of one weapon. A created EXIT button (14h, group
// 3EBh) at (E2h, 64h) 1Eh x 0Fh, 'X', its redraw-on-select bit cleared; (B2h, 21h)-(137h, 8Bh)
// filled in the face colour; the labels at B5h (MEDIUM: CBh, LONG: D7h) in color and the values in
// 0Fh, rows 27h + 8n: NAME the name ("%s"; a name without a NUL in its 31 bytes is FATAL_PORT
// before its read: AD-17 (c)), RANGE SHORT/MEDIUM/LONG range[0-2], RELOAD TIME the reload byte
// signed, DAMAGE "%d - %d" of bonus + 1 and sides + bonus (one die: the count ignored, GD:RL-1),
// STATUS "DAMAGED" for charges 0 else "OK". The area marked, the button drawn, the screen presented
// and the dispatcher reset with it; once per tick until EXIT, ESC or a right release (those two
// at once); then the button freed, the cursor erased, the area filled, marked and presented.
// g_sprintf_buf is left holding the status. The event and the result are zeroed once (CP_236 F-8).
// Original: SF3 weapon_info_show (OVL20:0000)
void weapon_info_show(ITEM *weapon, int16_t color)
{
    SJ_TRACE_FN();
    GADGET *button = gui_button_create(SM_INFO_ID, SM_INFO_GROUP, SM_INFO_X, SM_INFO_Y, SM_INFO_W,
                                       SM_INFO_H, SM_INFO_HOTKEY, str_weapon_info_exit);
    button->flags &= SM_BUTTON_FLAGS_KEEP;
    mouse_hide();
    RECT r = {SM_INFO_X1, SM_INFO_TOP + SM_INFO_Y1, SM_INFO_X2, SM_INFO_TOP + SM_INFO_Y2};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    static const int16_t label_x[7] = {SM_INFO_LABEL_X, SM_INFO_LABEL_X, 0xCB,           0xD7,
                                       SM_INFO_LABEL_X, SM_INFO_LABEL_X, SM_INFO_LABEL_X};
    static const int16_t value_x[7] = {0xD0, 0xEF, 0xF0, 0xF0, 0xEE, 0xDA, 0xDA};
    static const char *const labels[7] = {
        str_weapon_name_label, str_range_short,         str_range_medium,       str_range_long,
        str_reload_time,       str_weapon_damage_label, str_weapon_status_label};
    const size_t n = sizeof g_sprintf_buf;
    for (int i = 0; i < 7; i++) {
        int16_t row = (int16_t)(SM_INFO_TOP + SM_INFO_ROW0 + i * SM_ROW_H);
        text_draw_shadowed(label_x[i], row, color, labels[i]);
        switch (i) {
        case 0:
            shipmenu_name_ok(weapon->name, sizeof weapon->name, "weapon_info_show");
            snprintf(g_sprintf_buf, n, str_specs_fmt_s, weapon->name);
            break;
        case 1:
        case 2:
        case 3:
            snprintf(g_sprintf_buf, n, str_specs_fmt_d, (int)weapon->range[i - 1]);
            break;
        case 4:
            snprintf(g_sprintf_buf, n, str_specs_fmt_d, (int)(int8_t)weapon->reload);
            break;
        case 5:
            snprintf(g_sprintf_buf, n, str_weapon_damage_fmt, (int)weapon->damage_sm.bonus + 1,
                     (int)weapon->damage_sm.sides + (int)weapon->damage_sm.bonus);
            break;
        default:
            snprintf(g_sprintf_buf, n, str_specs_fmt_s,
                     weapon->charges == 0 ? str_weapon_status_damaged : str_weapon_ok);
            break;
        }
        text_draw_shadowed(value_x[i], row, SM_VALUE, g_sprintf_buf);
    }
    mouse_show();
    drawbuf_mark_dirty(&r);
    gui_draw_controls(button);
    drawbuf_present();
    (void)gui_dispatch(button, NULL, NULL, -1);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    bool done = false;
    while (!done) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (code == SM_KEY_ESC || ev.type == SM_EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's cursor and present
            }
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(button, &res, &ev, button->id) != 0) {
            done = true;
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    gui_controls_free(button);
    mouse_cursor_erase();
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    drawbuf_mark_dirty(&r);
    drawbuf_present();
}

// ------------------------------------------------------------------------ weapon_status_screen

// WEAPON STATUS on weapon_status_screen's stack (D-4): the row blocks and their count, the list's
// one mark word, the scale, the records and controls, the buttons, the done word, the row the last
// pass ended on, one event and one result kept across the passes.
typedef struct StatusBox {
    char *rows[SM_SLOTS];
    int16_t count, mark, done;
    int32_t last; // [DR-1.0.1 #275] a row (CP_275 D-16)
    GUI_SCALE scale;
    GUI_SLIDER slider_rec;
    GUI_LIST list_rec;
    GADGET list, slider;
    GADGET *buttons;
    INPUT_EVENT ev;
    GUI_RESULT res;
} StatusBox;

// CP_238 F-6: a 50-byte row block under the original's name; NULL is the original's error exit.
static char *status_block(const char *name, int16_t error)
{
    char *row = mem_alloc(name, SM_ROW_BLOCK);
    if (row == NULL) {
        error_exit(error);
    }
    return row;
}

// CP_238 F-6: a row "%-30.30s" of the name for each slot 0-9 whose weapon has an id, in slot
// order; none: one "view wepaon" block holding "NONE", the count staying 0 (C3's list then draws
// it in its colour, C3:Q-3's placeholder: TA-1.0.1.8 §11). The area (B0h, 17h)-(13Ch, 128h) marked
// (the original's bottom from x, kept; the drawbuf clips it), the panel, SWLOOK placed and
// coloured, the title.
static void status_open(StatusBox *b, const ITEM *weapons, int16_t color)
{
    for (int16_t i = 0; i < SM_SLOTS; i++) {
        if (weapons[i].id == 0) {
            continue;
        }
        char *row = status_block(str_mem_view_weapon, SM_ERR_ROW);
        snprintf(row, SM_ROW_BLOCK, str_weapon_row_name_fmt, weapons[i].name);
        b->rows[b->count] = row;
        b->count++;
    }
    if (b->count == 0) {
        b->rows[0] = status_block(str_mem_view_wepaon, SM_ERR_NONE_ROW);
        snprintf(b->rows[0], SM_ROW_BLOCK, "%s", str_none_specs);
    }
    RECT r = {SM_X, SM_Y, SM_X + SM_STATUS_X2, SM_X + SM_STATUS_Y2};
    drawbuf_mark_dirty(&r);
    shipmenu_panel();
    b->buttons = btn_load(str_swlook);
    if (b->buttons == NULL) {
        error_exit(SM_ERR_SWLOOK);
    }
    shipmenu_place_buttons(b->buttons, color, "weapon_status_screen");
    gui_draw_title(SM_TITLE_W, SM_X, SM_STATUS_TITLE_Y, str_ship_weapons);
}

// CP_238 F-6: the slider (0-52h, page 10, scaled to the rows) at (126h, 25h) 0Fh x 53h in the face
// colour + 2, flags 5; the list in the normal font at (B6h, 25h) 6Ch x 53h in 27h, its colours
// 1Eh, 1, 14h, 4, bar 1Eh, font 1, its marks one word, not markable; chained list, slider, SWLOOK.
static void status_controls(StatusBox *b)
{
    b->slider_rec.min = 0;
    b->slider_rec.max = SM_SLIDER_MAX;
    b->slider_rec.knob_start = 0;
    b->scale.page = SM_SLIDER_PAGE;
    gui_slider_scale_init(&b->scale, b->count, &b->slider_rec);
    b->slider.id = SM_SLIDER_ID;
    b->slider.type = SM_TYPE_SLIDER;
    b->slider.x = SM_X + SM_SLIDER_DX;
    b->slider.y = SM_Y + SM_CONTROL_DY;
    b->slider.w = SM_SLIDER_W;
    b->slider.h = SM_CONTROL_H;
    b->slider.color = (int16_t)(g_gui_color_face + 2);
    b->slider.flags |= SM_SLIDER_FLAGS;
    b->slider.data = &b->slider_rec;

    b->list_rec.color = SM_LIST_COLOR;
    b->list_rec.color_marked = SM_LIST_MARKED;
    b->list_rec.color_current = SM_LIST_CURRENT;
    b->list_rec.color_current_marked = SM_LIST_CURRENT_MARKED;
    b->list_rec.bar_color = SM_LIST_BAR;
    b->list_rec.font = SM_LIST_FONT;
    font_set(g_font_normal);
    b->list_rec.row_height = (int16_t)(g_font->height + 2);
    b->list_rec.top = 0;
    b->list_rec.current = 0;
    b->list_rec.marks = &b->mark;
    b->list_rec.count = b->count;
    b->list_rec.items = b->rows;
    b->list.id = SM_LIST_ID;
    b->list.type = SM_TYPE_LIST;
    b->list.x = SM_X + SM_LIST_DX;
    b->list.y = SM_Y + SM_CONTROL_DY;
    b->list.w = SM_LIST_W;
    b->list.h = SM_CONTROL_H;
    b->list.state = 0;
    b->list.flags = 0;
    b->list.color = SM_LIST_BOX;
    b->list.data = &b->list_rec;
    b->list.next = &b->slider;
    b->slider.next = b->buttons;
}

// CP_238 F-6: INFO by the list (a double click or Enter) or the button: weapon_info_show of the
// list's current row's record, weapons[current], not the slot of the row's weapon (the quirk,
// GD:RL-1; current stays within the count, at most 9), then the dispatcher reset with the list, the
// slider's track drawn, the list's chain drawn and SWLOOK redrawn; by the button between the
// cursor hidden and shown, and presented.
static void status_info(StatusBox *b, ITEM *weapons, int16_t color, bool by_button)
{
    weapon_info_show(&weapons[b->list_rec.current], color);
    if (by_button) {
        mouse_hide();
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
    b->slider.flags |= SM_SLIDER_TRACK;
    gui_draw_controls(&b->list);
    gui_redraw_buttons(b->buttons);
    if (by_button) {
        mouse_show();
        drawbuf_present();
    }
}

// CP_238 F-6: the slider: not dragged, the list follows the knob; dragged, an event (its result
// unread), the slider's handler and the list following until the drag ends, then the dispatcher
// reset with the list.
static void status_slider(StatusBox *b)
{
    if ((b->slider.state & SM_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
        return;
    }
    while ((b->slider.state & SM_SLIDER_DRAGGING) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->slider, &b->res, &b->ev);
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// TA-1.0.1.8 §4.6 (CP_238 F-6, F-9, F-11; D-4): WEAPON STATUS. Without a ship (our type FFh) the
// box "YOU DON'T HAVE A SHIP!" in 20h and nothing else. Else the keyboard to the BIOS (7), the
// cursor hidden, the panel redrawn (saving left 0: AD-18), the rows, the box and its controls
// drawn, the cursor shown, the screen presented and the dispatcher reset with the list. Once per
// tick until EXIT, ESC or a right release (those two at once, without the pass's cursor and
// present): the list (3E9h) and INFO (14h) show the current row's record (status_info), the
// slider moves the list; after each dispatching pass the slider follows the list when the result
// was not the slider's and the current row changed. Then the blocks and SWLOOK freed, the cursor
// erased, the dispatcher reset, the panel redrawn, the keyboard back (0), the panel's following
// buttons redrawn (FATAL_PORT "weapon_status_screen" without a panel button, before the read).
// error_exit D4h and E0h for a NULL row block, F6h for no SWLOOK (btn_load never gives NULL).
// Original: SF3 weapon_status_screen (OVL20:03CD)
void weapon_status_screen(ITEM *weapons, int16_t color)
{
    SJ_TRACE_FN();
    if (g_world.game.ship.type == SM_NO_SHIP) {
        gui_message_box(str_no_ship_menu, SM_COLOR, 0, 0);
        return;
    }
    (void)kbd_set_passthrough(SM_PASSTHROUGH);
    mouse_hide();
    button_panel_redraw();
    StatusBox box;
    memset(&box, 0, sizeof box);
    StatusBox *b = &box;
    status_open(b, weapons, color);
    status_controls(b);
    gui_draw_controls(&b->list);
    mouse_show();
    drawbuf_present();
    (void)gui_dispatch(&b->list, NULL, NULL, -1);

    while (b->done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&b->ev) != 0) {
            code = b->ev.code;
            if (code == SM_KEY_ESC || b->ev.type == SM_EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's cursor and present
            }
        }
        if (code != 0 || g_gui_state != 0) {
            if (gui_dispatch(&b->list, &b->res, &b->ev, b->list.id) != 0) {
                switch ((uint16_t)b->res.id) {
                case SM_LIST_ID:
                    status_info(b, weapons, color, false);
                    break;
                case SM_INFO_ID:
                    status_info(b, weapons, color, true);
                    break;
                case SM_ID_EXIT:
                    b->done = 1;
                    break;
                case SM_SLIDER_ID:
                    status_slider(b);
                    break;
                default:
                    break;
                }
            }
            if ((uint16_t)b->res.id != SM_SLIDER_ID && b->list_rec.current != b->last) {
                gui_slider_sync(&b->scale, &b->slider, &b->list);
            }
            b->last = b->list_rec.current;
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    int16_t blocks = b->count == 0 ? 1 : b->count;
    for (int16_t i = 0; i < blocks; i++) {
        mem_free(b->rows[i], NULL);
    }
    gui_controls_free(b->buttons);
    mouse_cursor_erase();
    (void)gui_dispatch(NULL, NULL, NULL, -1);
    button_panel_redraw();
    (void)kbd_set_passthrough(0);
    shipmenu_panel_next_redraw("weapon_status_screen");
}

// ------------------------------------------------------------------------- ship_specs_draw_main

// CP_238 F-4 (D-1; AD-17 (b)): the CREW bar's fill: 1 for no crew, else (crew x 100 << 12) /
// crew_max >> 12, above 100 cut to 100. crew_max 0 with crew is FATAL_PORT before the division
// (every SHIPS.SHI record holds crew_max 10 or more).
static int32_t specs_bar_crew(const SHIP *ship)
{
    if (ship->crew == 0) {
        return 1;
    }
    if (ship->crew_max == 0) {
        proc_fatal(FATAL_PORT, 0, "ship_specs_draw_main");
    }
    int32_t v = shipmenu_sar(
        shipmenu_ldiv(shipmenu_shl12(shipmenu_mul(ship->crew, SM_BAR_SCALE)), ship->crew_max),
        SM_FIX_SHIFT);
    return v > SM_BAR_FULL ? SM_BAR_FULL : v;
}

// CP_238 F-4: the HULL bar's fill (hull x 100 << 12) / hull_max >> 12, not cut. hull_max 0 is
// FATAL_PORT before the division (every SHIPS.SHI record holds 10 or more).
static int32_t specs_bar_hull(const SHIP *ship)
{
    if (ship->hull_max == 0) {
        proc_fatal(FATAL_PORT, 0, "ship_specs_draw_main");
    }
    return shipmenu_sar(
        shipmenu_ldiv(shipmenu_shl12(shipmenu_mul(ship->hull, SM_BAR_SCALE)), ship->hull_max),
        SM_FIX_SHIFT);
}

// CP_238 F-4: the AIR bar's fill. The full air t = tonnage << 6 (16 bits): with a party (AD-3:
// ship.party not 0 is g_party) t / crew_alive (LDIV@), else t / ((crew_min + crew_max) >> 1) (a
// 16-bit idiv); p = (air x 100 << 12) / full >> 12; fresh air (p sar 1) + 50, other air p sar 1 and
// above fouled 1; above 100 cut to 100, below 0 1. FATAL_PORT before each division of 0: a party
// with crew_alive 0, no party with (crew_min + crew_max) >> 1 of 0, a full air of 0 (CP_231's
// reading of crew_alive; our ship always has its party and a tonnage of 10 or more).
static int32_t specs_bar_air(const SHIP *ship)
{
    int16_t t = shipmenu_s16((int32_t)((uint32_t)(uint16_t)ship->tonnage << SM_AIR_SHIFT));
    int32_t full;
    if (ship->party != 0) {
        if (g_party.crew_alive == 0) {
            proc_fatal(FATAL_PORT, 0, "ship_specs_draw_main");
        }
        full = shipmenu_ldiv(t, g_party.crew_alive);
    } else {
        int16_t mid = (int16_t)(((int32_t)ship->crew_min + ship->crew_max) >> 1);
        if (mid == 0) {
            proc_fatal(FATAL_PORT, 0, "ship_specs_draw_main");
        }
        full = (int16_t)(t / mid);
    }
    if (full == 0) {
        proc_fatal(FATAL_PORT, 0, "ship_specs_draw_main");
    }
    int32_t p = shipmenu_sar(
        shipmenu_ldiv(shipmenu_shl12(shipmenu_mul(ship->air, SM_BAR_SCALE)), full), SM_FIX_SHIFT);
    if (ship->air_quality == 0) {
        p = shipmenu_sar(p, 1) + SM_AIR_FRESH;
    } else {
        p = shipmenu_sar(p, 1);
        if (ship->air_quality > 1) {
            p = 1;
        }
    }
    if (p > SM_BAR_FULL) {
        p = SM_BAR_FULL;
    }
    return p < 0 ? 1 : p;
}

// A bar at (x + 22h, row), 100 px, filled to v's low word.
static void specs_bar(int16_t x, int16_t row, int16_t color, int32_t v)
{
    gui_draw_bar(shipmenu_at(x, SM_BAR_X), row, color, SM_BAR_W, shipmenu_s16(v));
}

// CREW's and HULL's colour: 4 below 50 (a negative fill too), else 2.
static int16_t specs_bar_color(int32_t v) { return v < SM_BAR_LOW ? SM_BAR_RED : SM_BAR_GREEN; }

// A "%d" value in g_sprintf_buf at (x + dx, row) in 0Fh.
static void specs_number(int16_t x, int16_t dx, int16_t row, const char *fmt, int v)
{
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, v);
    text_draw_shadowed(shipmenu_at(x, dx), row, SM_VALUE, g_sprintf_buf);
}

// Row n of a page: y + 10h + 8n.
static int16_t specs_row(int16_t y, int n) { return shipmenu_at(y, SM_ROW0 + n * SM_ROW_H); }

// TA-1.0.1.8 §4.6 (CP_238 F-4, F-9, D-2, D-3): page 1 of the specifications at (x, y) for ship.
// The cursor hidden; (x + 2, y + 2)-(x + 87h, y + 64h) filled in the face colour; the name as a
// title 84h wide at (x, y + 4); rows from y + 10h, 8 apart, the labels at x + 5 in color and the
// values in 0Fh: TYPE g_ship_class_names[picture]; CREW crew / crew_max and HULL hull / hull_max,
// or with g_prefs.hp_bars their bars (colour 4 below 50, else 2); DAYS OF AIR air, or the AIR bar
// in g_air_bar_colors[air_quality]; AIR QUALITY; POWER SOURCE g_helm_names[helm]; RAM
// g_ram_type_names[ram_type], empty for ram_type 4 (GD:PD-40, AC-31); MANEUVERABILITY 'A' +
// maneuver; SHIPS RATING the speed (signed); LANDING. The cursor shown, the fill marked;
// g_sprintf_buf is left holding the rating. FATAL_PORT "ship_specs_draw_main", none of which the
// shipped game forms, each before its access: a name without a NUL in its 31 bytes, picture 12 or
// more, air_quality 4 or more (before the AIR row), helm 14 or more, ram_type 5 or more, landing 4
// or more, and the bars' divisions of 0 (specs_bar_crew, _hull, _air).
// Original: SF3 ship_specs_draw_main (OVL20:0A2A)
void ship_specs_draw_main(int16_t x, int16_t y, SHIP *ship, int16_t color)
{
    SJ_TRACE_FN();
    const char *fn = "ship_specs_draw_main";
    mouse_hide();
    RECT r = {shipmenu_at(x, SM_FILL_D), shipmenu_at(y, SM_FILL_D), shipmenu_at(x, SM_FILL_X2),
              shipmenu_at(y, SM_FILL_Y2)};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    shipmenu_name_ok(ship->name, sizeof ship->name, fn);
    gui_draw_title(SM_TITLE_W, x, shipmenu_at(y, SM_TITLE_DY), ship->name);
    int16_t lx = shipmenu_at(x, SM_LABEL_X);
    bool bars = g_prefs.hp_bars != 0;

    int16_t row = specs_row(y, 0);
    text_draw_shadowed(lx, row, color, str_specs_type);
    if (ship->picture >= SHIP_CLASSES) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    text_draw_shadowed(shipmenu_at(x, 0x1E), row, SM_VALUE, g_ship_class_names[ship->picture]);

    row = specs_row(y, 1);
    text_draw_shadowed(lx, row, color, str_specs_crew);
    if (bars) {
        int32_t v = specs_bar_crew(ship);
        specs_bar(x, row, specs_bar_color(v), v);
    } else {
        text_draw_shadowed(shipmenu_at(x, 0x2D), row, color, str_specs_slash);
        specs_number(x, 0x1F, row, str_specs_fmt_d, (int)ship->crew);
        specs_number(x, 0x37, row, str_specs_fmt_d, (int)ship->crew_max);
    }

    row = specs_row(y, 2);
    text_draw_shadowed(lx, row, color, str_specs_hull);
    if (bars) {
        int32_t v = specs_bar_hull(ship);
        specs_bar(x, row, specs_bar_color(v), v);
    } else {
        text_draw_shadowed(shipmenu_at(x, 0x2C), row, color, str_specs_slash);
        specs_number(x, 0x1E, row, str_specs_fmt_d, (int)ship->hull);
        specs_number(x, 0x36, row, str_specs_fmt_d, (int)ship->hull_max);
    }

    if (ship->air_quality >= SM_QUALITIES) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    row = specs_row(y, 3);
    if (bars) {
        text_draw_shadowed(lx, row, color, str_specs_air);
        specs_bar(x, row, g_air_bar_colors[ship->air_quality], specs_bar_air(ship));
    } else {
        text_draw_shadowed(lx, row, color, str_specs_days_of_air);
        specs_number(x, 0x3F, row, str_specs_fmt_d, (int)ship->air);
    }

    row = specs_row(y, 4);
    text_draw_shadowed(lx, row, color, str_specs_air_quality);
    text_draw_shadowed(shipmenu_at(x, 0x3C), row, SM_VALUE,
                       g_air_quality_specs_names[ship->air_quality]);

    row = specs_row(y, 5);
    text_draw_shadowed(lx, row, color, str_specs_power_source);
    if (ship->helm >= SM_HELMS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    text_draw_shadowed(shipmenu_at(x, 0x46), row, SM_VALUE, g_helm_names[ship->helm]);

    row = specs_row(y, 6);
    text_draw_shadowed(lx, row, color, str_specs_ram);
    if (ship->ram_type > SM_RAM_PD40) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    // GD:PD-40: ram_type 4 read the colours' words after the four names as a far pointer (0035:
    // 0009); its value is empty, the draw kept.
    text_draw_shadowed(shipmenu_at(x, 0x1E), row, SM_VALUE,
                       ship->ram_type < SM_RAMS ? g_ram_type_names[ship->ram_type] : "");

    row = specs_row(y, 7);
    text_draw_shadowed(lx, row, color, str_specs_maneuverability);
    specs_number(x, 0x52, row, str_specs_class_fmt, (int)(int8_t)ship->maneuver + SM_CLASS_LETTER);

    row = specs_row(y, 8);
    text_draw_shadowed(lx, row, color, str_specs_ships_rating);
    specs_number(x, 0x46, row, str_specs_fmt_d, (int)(int8_t)ship->speed);

    row = specs_row(y, 9);
    text_draw_shadowed(lx, row, color, str_specs_landing);
    if (ship->landing >= SM_LANDINGS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    text_draw_shadowed(shipmenu_at(x, 0x2F), row, SM_VALUE, g_landing_names[ship->landing]);
    mouse_show();
    drawbuf_mark_dirty(&r);
}

// ------------------------------------------------------------------------- ship_specs_draw_more

// TA-1.0.1.8 §4.6 (CP_238 F-5, F-9): page 2 of the specifications at (x, y) for ship. The cursor
// hidden; (x + 2, y + 0Ah)-(x + 87h, y + 64h) filled, so the title stays; rows from y + 10h, the
// labels at x + 5 in color and the values in 0Fh: KEEL LENGTH length', BEAM LENGTH width', TONNAGE,
// CARGO CAPACITY, CARGO SPACE REMAINING capacity - (cargo_load + the weights of the ship's weapons
// in the slots whose item is not 0), 16-bit; SHIP MATERIAL g_hull_material_names of OUR ship's
// hull_material, whatever ship is passed; OPTIONS: "NONE", or a line for each of bits 1, 2, 4, 8,
// 10h from y + 40h, 8 apart (the higher bits ignored). The cursor shown, the fill marked;
// g_sprintf_buf is left holding the material. FATAL_PORT "ship_specs_draw_more", neither of which
// the shipped game forms, each before its access: a filled slot with no weapons_items (AD-3), our
// hull_material 6 or more.
// Original: SF3 ship_specs_draw_more (OVL20:1163)
void ship_specs_draw_more(int16_t x, int16_t y, SHIP *ship, int16_t color)
{
    SJ_TRACE_FN();
    const char *fn = "ship_specs_draw_more";
    mouse_hide();
    RECT r = {shipmenu_at(x, SM_FILL_D), shipmenu_at(y, SM_MORE_FILL_DY),
              shipmenu_at(x, SM_FILL_X2), shipmenu_at(y, SM_FILL_Y2)};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    int16_t lx = shipmenu_at(x, SM_LABEL_X);
    int16_t vx = shipmenu_at(x, 0x2F);

    text_draw_shadowed(lx, specs_row(y, 0), color, str_specs_keel_length);
    specs_number(x, 0x3C, specs_row(y, 0), str_specs_feet_fmt, (int)ship->length);
    text_draw_shadowed(lx, specs_row(y, 1), color, str_specs_beam_length);
    specs_number(x, 0x3E, specs_row(y, 1), str_specs_feet_fmt, (int)ship->width);
    text_draw_shadowed(lx, specs_row(y, 2), color, str_specs_tonnage);
    specs_number(x, 0x2F, specs_row(y, 2), str_specs_fmt_d, (int)ship->tonnage);
    text_draw_shadowed(lx, specs_row(y, 3), color, str_specs_cargo_capacity);
    specs_number(x, 0x4F, specs_row(y, 3), str_specs_fmt_d, (int)ship->cargo_capacity);

    int16_t used = ship->cargo_load;
    for (int i = 0; i < SM_SLOTS; i++) {
        if (ship->slots[i].item != 0) {
            if (ship->weapons_items == NULL) {
                proc_fatal(FATAL_PORT, 0, fn);
            }
            used = shipmenu_s16((int32_t)used + ship->weapons_items[i].weight);
        }
    }
    text_draw_shadowed(lx, specs_row(y, 4), color, str_specs_cargo_space_left);
    specs_number(x, 0x70, specs_row(y, 4), str_specs_fmt_d,
                 (int)shipmenu_s16((int32_t)ship->cargo_capacity - used));

    text_draw_shadowed(lx, specs_row(y, 5), color, str_specs_ship_material);
    uint8_t material = g_world.game.ship.hull_material;
    if (material >= SM_MATERIALS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_specs_fmt_s, g_hull_material_names[material]);
    text_draw_shadowed(shipmenu_at(x, 0x47), specs_row(y, 5), SM_VALUE, g_sprintf_buf);

    text_draw_shadowed(lx, shipmenu_at(y, SM_OPTIONS_ROW), color, str_specs_options);
    if (ship->options == 0) {
        text_draw_shadowed(vx, shipmenu_at(y, SM_OPTIONS_ROW), SM_VALUE, str_none_specs);
    } else {
        static const uint8_t bits[5] = {SM_OPT_RIGGING, SM_OPT_ARMOUR, SM_OPT_THICKER,
                                        SM_OPT_NETTING, SM_OPT_STRIPPED};
        static const char *const lines[5] = {str_option_extra_rigging, str_option_armour_plating,
                                             str_option_thicker_hull, str_option_netting,
                                             str_option_stripped};
        int32_t at = SM_OPTIONS_ROW;
        for (int i = 0; i < 5; i++) {
            if ((ship->options & bits[i]) != 0) {
                text_draw_shadowed(vx, shipmenu_at(y, at), SM_VALUE, lines[i]);
                at += SM_ROW_H;
            }
        }
    }
    mouse_show();
    drawbuf_mark_dirty(&r);
}

// --------------------------------------------------------------------------- ship_specs_screen

// CP_238 F-2 (AD-17 (a)): not docking, each of the nine enemy images freed when set and OUR ship's
// shp<picture>s<i> loaded into it (NULL: error_exit(30Ch), which picture 10 reaches: it has no SHP
// files).
static void specs_images_load(void)
{
    char name[SM_SHP_NAME];
    for (int i = 0; i < SM_IMAGES; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
        }
        snprintf(name, sizeof name, str_specs_shp_msh_fmt, (int)g_world.game.ship.picture, i);
        g_sf3.enemy_ship_images[i] = msh_load(name);
        if (g_sf3.enemy_ship_images[i] == NULL) {
            error_exit(SM_ERR_SHP);
        }
    }
}

// CP_238 F-3 (D-1; AD-17 (a)): one frame of the ship: the view (8, 7)-(A7h, 8Eh) filled with 0,
// image i blitted in mode m (2 mirrored) at (58h - (w >> 1) + dx[b], 4Bh - (h >> 1) + dy[b])
// (16-bit; w and h unsigned; the offsets signed bytes) clipped to g_view_rect, a packed image
// through g_unpack_buf under the unpack-id protocol (frame_sprite_draw's); g_view_rect marked.
// A NULL image, a packed one larger than the buffer or no buffer, which the original read through,
// is FATAL_PORT before the read (frame_sprite_draw's rule).
static void specs_frame(int i, int16_t mode, int b)
{
    gfx_fill_area(0, SM_VIEW_X1, SM_VIEW_Y1, SM_VIEW_X2, SM_VIEW_Y2);
    uint8_t *img = g_sf3.enemy_ship_images[i];
    if (img == NULL) {
        proc_fatal(FATAL_PORT, 0, "ship_specs_screen");
    }
    uint16_t uw = shipmenu_u16(img, SM_MSH_WIDTH);
    uint16_t uh = shipmenu_u16(img, SM_MSH_HEIGHT);
    int16_t w = shipmenu_s16(uw);
    int16_t h = shipmenu_s16(uh);
    const uint8_t *src = img + SM_MSH_DATA;
    if ((img[SM_MSH_FLAGS] & SM_MSH_PACKED) != 0) {
        uint16_t id = shipmenu_u16(img, SM_MSH_ID);
        if (id == 0) {
            g_unpack_last_id = (uint16_t)(g_unpack_last_id + 1);
            id = g_unpack_last_id;
            img[SM_MSH_ID] = (uint8_t)id;
            img[SM_MSH_ID + 1] = (uint8_t)(id >> 8);
        }
        if (g_unpack_buf == NULL ||
            (w > 0 && h > 0 && (int32_t)w * h > (int32_t)g_unpack_buf_size)) {
            proc_fatal(FATAL_PORT, 0, "ship_specs_screen");
        }
        if (id != g_unpack_buf_id) {
            g_unpack_buf_id = id;
            (void)msh_unpack(img + SM_MSH_DATA, g_unpack_buf, shipmenu_u16(img, SM_MSH_PACKED_SIZE),
                             g_unpack_buf_size);
        }
        src = g_unpack_buf;
    }
    int16_t dx = shipmenu_s16((int32_t)SM_FRAME_X - (uw >> 1) + g_ship_offsets[b].dx);
    int16_t dy = shipmenu_s16((int32_t)SM_FRAME_Y - (uh >> 1) + g_ship_offsets[b].dy);
    gfx_blit_scaled_clipped(mode, src, w, h, 0, 0, w, h, g_gfx_target_bits, g_gfx_target_stride, dx,
                            dy, w, h, &g_view_rect);
    drawbuf_mark_dirty(&g_view_rect);
}

// TA-1.0.1.8 §4.6 (CP_238 F-2, F-3, F-9; D-4): SPECIFICATIONS FOR VESSEL. Without a ship (OUR type
// FFh, whatever ship is passed) the box "YOU DON'T HAVE A SHIP!" in 20h and nothing else. Else the
// cursor hidden; not docking, the palette kept, SFWIN.MPL loaded, the briefing picture cleared and
// the palette set; the panel redrawn (saving left 0: AD-18), the zeroed panel, SHOWSHP placed and
// coloured, the dispatcher reset with it, its buttons drawn, (B0h, 17h)-(13Ch, 8Dh) marked, page 1.
// Not docking, our ship's nine images (specs_images_load) and its offsets (ship_offsets_load: they
// stay ours afterwards, sysmenu_run reloading the enemy's images alone: GD:RL-1) and the first
// frame, image 0 unmirrored with offsets[0]. Presented, the cursor shown. Once per tick: not
// docking, at a tick count that divides by 15 (signed) and is past the last frame's (unsigned),
// the next of 16 bearings b (from 0): image 8 - b for b below 8, else b - 8, mirrored for b 0 and
// 8-15; then ESC or a right release leave at once, MORE toggles the pages, EXIT leaves. Then the
// panel redrawn and its following buttons; not docking, the palette back and set, the view put
// back from g_save_buffer (sysmenu_run's saved rows), marked, presented, the nine images freed and
// cleared; SHOWSHP freed. Docking, the bearing never moves (the original's register, ship_menu's,
// is never read then). FATAL_PORT "ship_specs_screen", none of which the shipped game forms, each
// before its access: a SHOWSHP control that is no button or has no record, a frame's NULL or
// oversized image (specs_frame), no panel button and a NULL g_save_buffer at the close. error_exit
// 2E6h for no SHOWSHP (btn_load never gives NULL) and 30Ch for a missing image. The event and the
// result are zeroed once (CP_238 F-9 (d)).
// Original: SF3 ship_specs_screen (OVL20:14DD)
void ship_specs_screen(SHIP *ship, int16_t color)
{
    SJ_TRACE_FN();
    if (g_world.game.ship.type == SM_NO_SHIP) {
        gui_message_box(str_no_ship_menu, SM_COLOR, 0, 0);
        return;
    }
    const WorldDgroup *d = &g_world.dgroup;
    // Port-only: the copy is taken whatever the docking flag, so a flag set at the open and clear
    // at the close (nothing here changes it) restores the call's palette, not undefined bytes.
    uint8_t palette[sizeof g_palette];
    memcpy(palette, g_palette, sizeof palette);
    mouse_hide();
    if (d->docking == 0) {
        mpl_load(str_sfwin);
        briefing_clear_picture();
        video_set_palette(g_palette);
    }
    button_panel_redraw();
    shipmenu_panel();
    GADGET *buttons = btn_load(str_showshp);
    if (buttons == NULL) {
        error_exit(SM_ERR_SHOWSHP);
    }
    shipmenu_place_buttons(buttons, color, "ship_specs_screen");
    (void)gui_dispatch(buttons, NULL, NULL, -1);
    gui_draw_controls(buttons);
    RECT area = {SM_X, SM_Y, SM_X + SM_SPECS_X2, SM_Y + SM_SPECS_Y2};
    drawbuf_mark_dirty(&area);
    ship_specs_draw_main(SM_X, SM_Y, ship, color);
    int bearing = 0;
    if (d->docking == 0) {
        specs_images_load();
        ship_offsets_load((int16_t)g_world.game.ship.picture);
        specs_frame(0, 0, 0);
    }
    drawbuf_present();
    mouse_show();

    uint32_t last = d->wild_tick_count;
    int16_t page = 0;
    bool done = false;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    while (!done) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        uint32_t count = d->wild_tick_count;
        if (d->docking == 0 && shipmenu_s32(count) % SM_FRAME_PERIOD == 0 && count > last) {
            last = count;
            bearing = bearing >= SM_BEARING_LAST ? 0 : bearing + 1;
            int16_t mode = bearing == 0 || bearing >= SM_BEARING_HALF ? SM_MIRROR : 0;
            int image =
                bearing < SM_BEARING_HALF ? SM_BEARING_HALF - bearing : bearing - SM_BEARING_HALF;
            specs_frame(image, mode, bearing);
        }
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (code == SM_KEY_ESC || ev.type == SM_EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's cursor and present
            }
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(buttons, &res, &ev, buttons->id) != 0) {
            if (res.id == SM_ID_MORE) {
                page = (int16_t)((page + 1) % SM_PAGES);
                if (page == 0) {
                    ship_specs_draw_main(SM_X, SM_Y, ship, color);
                } else {
                    ship_specs_draw_more(SM_X, SM_Y, ship, color);
                }
            } else if (res.id == SM_ID_EXIT) {
                done = true;
            }
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    button_panel_redraw();
    shipmenu_panel_next_redraw("ship_specs_screen");
    if (d->docking == 0) {
        memcpy(g_palette, palette, sizeof palette);
        video_set_palette(g_palette);
        if (g_save_buffer == NULL) {
            proc_fatal(FATAL_PORT, 0, "ship_specs_screen");
        }
        gfx_put_area(g_save_buffer, SM_VIEW_X1, SM_VIEW_Y1, SM_VIEW_X2, SM_VIEW_Y2);
        RECT view = {SM_VIEW_X1, SM_VIEW_Y1, SM_VIEW_X2, SM_VIEW_Y2};
        drawbuf_mark_dirty(&view);
        drawbuf_present();
        for (int i = 0; i < SM_IMAGES; i++) {
            if (g_sf3.enemy_ship_images[i] != NULL) {
                mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
                g_sf3.enemy_ship_images[i] = NULL;
            }
        }
    }
    gui_controls_free(buttons);
}

// ---------------------------------------------------------------------------------- ship_menu

// TA-1.0.1.8 §4.6 (CP_238 F-1, F-9): the panel's SHIP menu (sysmenu_run's button 2). SHIP.BTN
// (NULL: error_exit(3F9h), which the port's btn_load never gives) chained after the panel's last
// button, the dispatcher reset with the screen's chain, SHIP drawn. Once per tick: the screen's
// update opened, the animations with g_prefs.button_anims; ESC or a right release leave at once
// (without the update's end); with an event's code or g_gui_state, a dispatch of value 100 (32-bit)
// gives k = id - SHIP's first id (16-bit, unsigned): 0 SPECIFICATIONS FOR VESSEL
// ship_specs_screen(&our ship, 20h), 1 CARGO STATUS cargo_status_screen(20h), 2 WEAPON STATUS
// weapon_status_screen(our weapons, 20h), 3 REPAIRS ship_repair, 4 REVIEW CAPTAIN'S LOG
// log_screen, 5 CHECK SHIP'S MANIFEST cargo_job_manifest with an active cargo job, else the box
// "NO CURRENT DELIVERY." in 20h, 6 EXIT; any k (above 6: nothing) then resets the dispatcher; any
// other value is another panel button: its id returned, the menu left. Leaving: the panel's next
// NULL, the dispatcher reset, SHIP freed, the panel redrawn. Returns that id, else 0. FATAL_PORT
// "ship_menu" for no panel button at the chaining, before the access (sysmenu_run refuses it
// first). The event and the result are zeroed once (CP_236 F-8).
// Original: SF3 ship_menu (OVL20:1D62)
int16_t ship_menu(void)
{
    SJ_TRACE_FN();
    GADGET *ship_btn = btn_load(str_ship_btn);
    if (ship_btn == NULL) {
        error_exit(SM_ERR_SHIP);
    }
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "ship_menu");
    }
    g_panel_last_button->next = ship_btn;
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_redraw_buttons(ship_btn);
    bool done = false;
    int16_t result = 0;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    while (!done) {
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
            if (code == SM_KEY_ESC || ev.type == SM_EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's update end
            }
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_screen_buttons, &res, &ev, ship_btn->id) != 0) {
            if (res.value == SM_GROUP_SHIP) {
                switch ((uint16_t)((uint16_t)res.id - (uint16_t)ship_btn->id)) {
                case SM_K_SPECS:
                    ship_specs_screen(&g_world.game.ship, SM_COLOR);
                    break;
                case SM_K_CARGO:
                    cargo_status_screen(SM_COLOR);
                    break;
                case SM_K_WEAPONS:
                    weapon_status_screen(g_world.game.weapons, SM_COLOR);
                    break;
                case SM_K_REPAIR:
                    ship_repair();
                    break;
                case SM_K_LOG:
                    log_screen();
                    break;
                case SM_K_MANIFEST:
                    if (g_world.game.cargo_job.active == 0) {
                        gui_message_box(str_no_current_delivery, SM_COLOR, 0, 0);
                    } else {
                        cargo_job_manifest();
                    }
                    break;
                case SM_K_EXIT:
                    done = true;
                    break;
                default:
                    break;
                }
                (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
            } else {
                result = res.id;
                done = true;
            }
        }
        screen_update_end();
    }
    g_panel_last_button->next = NULL;
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_controls_free(ship_btn);
    button_panel_redraw();
    return result;
}

// [DR-1.0.1 #239] ----------------------------------------------- REPAIR and the cargo's helpers

// [DR-1.0.1 #239] TA-1.0.1.8 §4.4 (CP_239 F-1): 1 when cargo's item is a repair material of
// material, else 0, reading only its arguments. Material as an unsigned word: 0 and 1 (wood) items
// 134-143, 2 (metal) 147-1150 (GD §13's metal repairs), 3 (stone) 171; 4, 5 and above 5 nothing.
// The item is compared signed; the kind is not read (the callers test it).
// Original: SF3 repair_material_match (OVL34:1BFC)
int16_t repair_material_match(CARGO *cargo, int16_t material)
{
    SJ_TRACE_FN();
    switch ((uint16_t)material) {
    case SM_MAT_WOOD:
    case SM_MAT_THICK_WOOD:
        return (int16_t)(cargo->item > SM_WOOD_ABOVE && cargo->item < SM_WOOD_BELOW ? 1 : 0);
    case SM_MAT_METAL:
        return (int16_t)(cargo->item > SM_METAL_ABOVE && cargo->item < SM_METAL_BELOW ? 1 : 0);
    case SM_MAT_STONE:
        return (int16_t)(cargo->item == SM_STONE ? 1 : 0);
    default:
        return 0; // 4, 5, and above 5 before the original's table
    }
}

// [DR-1.0.1 #239] TA-1.0.1.8 §4.4 (CP_239 F-2; D-4): amount (4000 a line) taken from the records of
// kind 1 that match material, in order, reading only its arguments. A record above the rest (as
// signed longs) loses the rest's low word and the walk ends; else the rest loses the record's
// amount (32-bit) and the record is removed, the later ones moved down at full width (GD:PD-76,
// AD-21), the count one less; the walk goes on at the next index, so the record moved in is
// skipped (GD §13). A record equal to the rest is used up. *count is the records left.
// Original: SF3 repair_material_consume (OVL34:1C84)
void repair_material_consume(CARGO *cargo, int32_t amount, int16_t material, int16_t *count)
{
    SJ_TRACE_FN();
    int16_t n = *count;
    int32_t rest = amount;
    for (int16_t i = 0; i < n; i++) {
        CARGO *rec = &cargo[i];
        if (rec->kind != SM_KIND_MATERIAL || repair_material_match(rec, material) == 0) {
            continue;
        }
        if ((int32_t)rec->amount > rest) {
            rec->amount = (uint16_t)(rec->amount - (uint16_t)(uint32_t)rest);
            break;
        }
        rest = shipmenu_s32((uint32_t)rest - rec->amount);
        if (n - 1 > i) {
            memmove(&cargo[i], &cargo[i + 1], (size_t)(n - i - 1) * sizeof(CARGO));
        }
        n = (int16_t)(n - 1);
    }
    *count = n;
}

// [DR-1.0.1 #239] CP_239 F-3 (D-3): REPAIRS' box and its amount on the hold of count records whose
// materials sum to sum (4000 or more). The default, the damage or the points (sum / 4000, its low
// word) when fewer, "%d" in buf; the box's ESC value is the damage (AD-13: the original's DI, set
// at 0x76f55 and unchanged up to its call at 0x77094), so ESC repairs the default still in buf.
// CANCEL nothing. The typed amount's low word below 1 or above the points: "Can't Repair that
// much."; else cut to the damage, the hull + amount, amount x 4000 consumed, DEFAULT.CRG saved, "%d
// Hull Points Repaired." (g_sprintf_buf), then (amount x 7, 16-bit) / (crew_alive / 5) days, at
// least 2, on the day, which past 365 loses 365 for a year, once. No air update (seam 2).
static void repair_amount(CARGO *cargo, int16_t *count, int32_t sum, int16_t damage,
                          int16_t material)
{
    SHIP *ship = &g_world.game.ship;
    WorldDgroup *d = &g_world.dgroup;
    int16_t points = shipmenu_s16(shipmenu_ldiv(sum, SM_LINE));
    int16_t per_day = (int16_t)(g_party.crew_alive / SM_CREW_PER_DAY);
    char buf[SM_AMOUNT_BUF];
    snprintf(buf, sizeof buf, str_crew_count_fmt, (int)(damage <= points ? damage : points));
    if (gui_input_box(buf, SM_COLOR, str_repair_amount_prompt, SM_AMOUNT_LEN, damage) == 0) {
        return;
    }
    int16_t amount = shipmenu_s16((int32_t)atol(buf));
    if (amount < 1 || amount > points) {
        gui_message_box(str_repair_too_much, SM_COLOR, 0, 0);
        return;
    }
    if (amount > damage) {
        amount = damage;
    }
    ship->hull = shipmenu_s16((int32_t)ship->hull + amount);
    repair_material_consume(cargo, shipmenu_mul(amount, SM_LINE), material, count);
    cargo_file_save(cargo, str_repair_default_crg, *count);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_hull_repaired_fmt, (int)amount);
    gui_message_box(g_sprintf_buf, SM_COLOR, 0, 0);
    int16_t days = (int16_t)(shipmenu_s16((int32_t)amount * SM_DAY_FACTOR) / per_day);
    if (days < SM_DAYS_MIN) {
        days = SM_DAYS_MIN;
    }
    d->day = shipmenu_s16((int32_t)d->day + days);
    if (d->day > SM_YEAR_DAYS) {
        d->day = shipmenu_s16((int32_t)d->day - SM_YEAR_DAYS);
        d->year = shipmenu_s16((int32_t)d->year + 1);
    }
}

// [DR-1.0.1 #239] TA-1.0.1.8 §4.6 (CP_239 F-3, F-8 (d); D-3): REPAIRS on g_world and g_party, each
// box in 20h. combat_state 1: "Can't Repair ship during combat."; a damage (hull_max - hull,
// 16-bit) of 0: "SHIP IS NOT DAMAGED."; crew_alive below 5: "Not enough crew to repair ship." (no
// file read for any). DEFAULT.CRG loaded (a missing file an empty hold: the count 0, AD-17 (d)); no
// record: "NO REPAIR MATERIAL IN CARGO."; else the amounts of the kind-1 records matching our
// hull_material summed in 32 bits: 0 that box, below 4000 "NOT ENOUGH MATERIALS TO REPAIR SHIP.",
// else the box and the amount (repair_amount); the block freed. A hull above its maximum passes the
// damage test, its negative default refusing on ESC while a typed amount is cut to it.
// Original: SF3 ship_repair (OVL34:1D71)
void ship_repair(void)
{
    SJ_TRACE_FN();
    SHIP *ship = &g_world.game.ship;
    if (g_world.dgroup.combat_state == SM_IN_COMBAT) {
        gui_message_box(str_no_repair_in_combat, SM_COLOR, 0, 0);
        return;
    }
    int16_t damage = shipmenu_s16((int32_t)ship->hull_max - ship->hull);
    if (damage == 0) {
        gui_message_box(str_ship_not_damaged, SM_COLOR, 0, 0);
        return;
    }
    if (g_party.crew_alive < SM_REPAIR_CREW) {
        gui_message_box(str_repair_no_crew, SM_COLOR, 0, 0);
        return;
    }
    int16_t material = ship->hull_material;
    int16_t count = 0;
    CARGO *cargo = cargo_file_load(str_repair_default_crg, &count);
    if (count == 0) {
        gui_message_box(str_no_repair_material, SM_COLOR, 0, 0);
        return;
    }
    int32_t sum = 0;
    for (int16_t i = 0; i < count; i++) {
        if (cargo[i].kind == SM_KIND_MATERIAL && repair_material_match(&cargo[i], material) != 0) {
            sum = shipmenu_add(sum, cargo[i].amount);
        }
    }
    if (sum < SM_LINE) {
        gui_message_box(sum != 0 ? str_repair_not_enough : str_no_repair_material, SM_COLOR, 0, 0);
    } else {
        repair_amount(cargo, &count, sum, damage, material);
    }
    mem_free(cargo, NULL);
}

// [DR-1.0.1 #239] TA-1.0.1.8 §4.4, §6's C9 line (CP_239 F-4, F-8 (a), (d); D-5): the hold's free
// space of w's ship, reading and writing only w and DEFAULT.CRG. cargo_load becomes the sum of
// every record's amount (32-bit) / 4000, its low word; the result is cargo_capacity - (cargo_load
// + the weight of weapons_items[i] for each slot i 0-9 whose item is not 0), 16-bit; the charges
// are not tested. A missing DEFAULT.CRG is an empty hold. FATAL_PORT "ship_cargo_space_free" for a
// filled slot without weapons_items, before the read (TA-1.0.1.6 AD-3).
// Original: SF3 ship_cargo_space_free (CODE_0BC5:0006)
int16_t ship_cargo_space_free(World *w)
{
    SJ_TRACE_FN();
    SHIP *ship = &w->game.ship;
    int16_t count = 0;
    CARGO *cargo = cargo_file_load(str_cargo_default_crg, &count);
    int32_t sum = 0;
    for (int16_t i = 0; i < count; i++) {
        sum = shipmenu_add(sum, cargo[i].amount);
    }
    ship->cargo_load = shipmenu_s16(shipmenu_ldiv(sum, SM_LINE));
    int16_t used = ship->cargo_load;
    for (int i = 0; i < SM_SLOTS; i++) {
        if (ship->slots[i].item != 0) {
            if (ship->weapons_items == NULL) {
                proc_fatal(FATAL_PORT, 0, "ship_cargo_space_free");
            }
            used = shipmenu_s16((int32_t)used + ship->weapons_items[i].weight);
        }
    }
    int16_t space = shipmenu_s16((int32_t)ship->cargo_capacity - used);
    if (cargo != NULL) {
        mem_free(cargo, NULL);
    }
    return space;
}

// [DR-1.0.1 #239] TA-1.0.1.8 §4.4, §6's C9 line (CP_239 F-5, F-7, F-8 (c), (d); D-5): the value of
// w's ship's assets, reading only w, DEFAULT.CRG and CARGO.CRG: the sum (32-bit) of each
// DEFAULT.CRG record's value (shipmenu_cargo_value), of CARGO.CRG record item + 11 for each slot
// 0-9 whose item is not 0 and whose weapon in w's World array has charges, and of CARGO.CRG record
// g_helm_cargo_ids[helm] for a helm and a record id other than 0; below 1000 (signed) 1000. The
// record starts zeroed and a read past CARGO.CRG keeps the last one read (AD-17 (d)). A missing
// DEFAULT.CRG is an empty hold. FATAL_PORT "ship_assets_value" for helm 14 or more, before the
// table's read (AD-17 (c)).
// Original: SF3 ship_assets_value (CODE_0BC5:00E1)
int32_t ship_assets_value(World *w)
{
    SJ_TRACE_FN();
    SF3_GAME *g = &w->game;
    int16_t count = 0;
    CARGO *cargo = cargo_file_load(str_cargo_default_crg, &count);
    int32_t total = 0;
    for (int16_t i = 0; i < count; i++) {
        total = shipmenu_add(total, shipmenu_cargo_value(cargo[i].amount, cargo[i].price));
    }
    if (cargo != NULL) {
        mem_free(cargo, NULL);
    }
    CARGO rec;
    memset(&rec, 0, sizeof rec);
    for (int i = 0; i < SM_SLOTS; i++) {
        if (g->ship.slots[i].item != 0 && g->weapons[i].charges != 0) {
            cargo_read(shipmenu_s16((int32_t)g->ship.slots[i].item + SM_WEAPON_RECORD), &rec);
            total = shipmenu_add(total, shipmenu_cargo_value(rec.amount, rec.price));
        }
    }
    if (g->ship.helm != 0) {
        if (g->ship.helm >= SM_HELMS) {
            proc_fatal(FATAL_PORT, 0, "ship_assets_value");
        }
        int16_t id = g_helm_cargo_ids[g->ship.helm];
        if (id != 0) {
            cargo_read(id, &rec);
            total = shipmenu_add(total, shipmenu_cargo_value(rec.amount, rec.price));
        }
    }
    return total < SM_ASSETS_MIN ? SM_ASSETS_MIN : total;
}

// [DR-1.0.1 #239] TA-1.0.1.8 §4.6, §6's C9 line (CP_239 F-6; D-5): the captain's gold 0 and
// DEFAULT.CRG saved empty (its count word 0, no record), then "YOUR GOLD AND CARGO ARE CONFISCATED
// FOR TAXES OWING!" in 20h.
// Original: SF3 cargo_confiscate (OVL00:0000)
void cargo_confiscate(void)
{
    SJ_TRACE_FN();
    g_party.crew[0].gold = 0;
    int16_t count = 0;
    cargo_file_save(NULL, str_confiscate_default_crg, count);
    gui_message_box(str_gold_cargo_confiscated, SM_COLOR, 0, 0);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
