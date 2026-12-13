// [DR-1.0.1 #155] [DR-1.0.1 #156] game/space: the navigation map (TA-1.0.1.6 §4.1, §4.2, §4.6,
// §4.7, AD-1, AD-6, AD-8, AD-9; GD-1.0.1 RL-1, RL-2, RL-4; IP-1.0.1.6 §1; coding plan CP_155 D-1 to
// D-5): navmap_screen, navmap_default_scale, navmap_cycle_palette and navmap_blink_ship, with the
// strings and the table only they read (TA-1.0.1.6 §4.2). SJ_decomp src/sf3/OVL10.c and SF3's
// disassembly (linear 56EA5-57DCE, the jump table at OVL10:10E3) where the decompile is silent;
// docs/game/sf3-navigation.md "Navigation", "Quirks". #156 adds the map's drawers (coding plan
// CP_156 D-1 to D-6): navmap_draw_planet, navmap_draw_pois, navmap_draw_planets,
// navmap_draw_selection, navmap_hotspots_create and nav_status_panel_draw, with OVL11's table and
// strings (SJ_decomp src/sf3/OVL11.c; SF3's disassembly, linear 57FE0-58870).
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

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The strings and the table, each under its original name with its DGROUP offset (TA-1.0.1.6
// §4.2; CP_155 D-1): the map screen is their only reader.
SPACE_STRING(str_navwin, 7, "navwin");                            /* 1C5E */
SPACE_STRING(str_nav2, 5, "nav2");                                /* 1C65 */
SPACE_STRING(str_inner, 6, "inner");                              /* 1C6A */
SPACE_STRING(str_outer, 6, "outer");                              /* 1C70 */
SPACE_STRING(str_system, 7, "system");                            /* 1C76 */
SPACE_STRING(str_pnt, 4, "pnt");                                  /* 1C7D */
SPACE_STRING(str_no_poi_found, 27, "YOU HAVEN'T FOUND ANY YET!"); /* 1C81 */
SPACE_STRING(str_nav_none_caps, 5, "NONE");                       /* 1C9C */
// OVL10's copy of the map's divisors; [DR-1.0.1 #156] OVL11's is g_navmap_scales below.
static const int32_t g_nav_blink_scales[3] = {0x20, 0xB4, 0x100}; /* 1C36 */
_Static_assert(sizeof g_nav_blink_scales / sizeof g_nav_blink_scales[0] == 3, "1C36");

// [DR-1.0.1 #156] OVL11's table and strings, moved here from space_internal.h: the map's drawers
// are their only reader (TA-1.0.1.6 §4.2; CP_156 D-1).
static const int32_t g_navmap_scales[3] = {0x20, 0xB4, 0x100}; /* 1CDA */
_Static_assert(sizeof g_navmap_scales / sizeof g_navmap_scales[0] == 3, "1CDA");
SPACE_STRING(str_nav_speed_fmt, 10, "SPEED: %s");             /* 1CE6 */
SPACE_STRING(str_nav_heading_fmt, 12, "HEADING: %d");         /* 1CF0 */
SPACE_STRING(str_nav_destination_fmt, 16, "DESTINATION: %s"); /* 1CFC */
SPACE_STRING(str_nav_location_fmt, 13, "LOCATION: %s");       /* 1D0C */
SPACE_STRING(str_nav_wildspace, 10, "WILDSPACE");             /* 1D19 */

// The map's constants (CP_155 C-1 to C-7): the ship's point at the map's centre and the view's
// offset on the screen, the blink's window, its period and the cycle's, the marker's white, the
// cycled colours, the default scale's radius, the view's rectangle, the frame's and the pictures'
// places, the status panel's place, NAV2's six buttons and the hotspots after them, the points and
// planets, the box's colour, the buttons' group, ESC and the right release, the error codes.
enum {
    MAP_CENTER_X = 0x50,
    MAP_CENTER_Y = 0x44,
    MAP_VIEW_DX = 8,
    MAP_VIEW_DY = 7,
    MAP_WINDOW_X = 0x4A,
    MAP_WINDOW_Y = 0x3D,
    BLINK_PERIOD = 25,
    CYCLE_PERIOD = 5,
    MARKER_WHITE = 0x0F,
    CYCLE_FIRST = 64,
    CYCLE_LAST = 254,
    SUN_NEAR = 2200,
    VIEW_X1 = 8,
    VIEW_Y1 = 7,
    VIEW_X2 = 0xA7,
    VIEW_Y2 = 0x8E,
    CLEARVW_X = 0x2C,
    CLEARVW_Y = 0,
    LABEL_X = 0x4A,
    LABEL_Y = 0,
    CLEARVW_IMAGE = 4,
    PANEL_X = 8,
    PANEL_Y = 0x63,
    NAV2_BUTTONS = 6,
    POIS = 15,
    PLANETS = 8,
    NAME_SIZE = 20,
    BOX_COLOR = 0x20,
    GROUP_NAV = 100,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4,
    ERROR_NAVWIN = 0x13B,
    ERROR_NAV2 = 0x145
};

// The scales (C-6): INNER, OUTER, SYSTEM and POINTS OF INTEREST, and NAV2's buttons by k.
enum { SCALE_INNER = 1, SCALE_OUTER = 2, SCALE_SYSTEM = 3, SCALE_POI = 4 };
enum { K_SYSTEM = 0, K_INNER = 1, K_OUTER = 2, K_POI = 3, K_COURSE = 4, K_EXIT = 5 };

// [DR-1.0.1 #156] The drawers' constants (CP_156 C-1 to C-6, D-1): the colours of the sun, the
// points, the ship's box, the selection's box and the panel's text; s[2]'s index (the points' and
// scale 4's divisor); the box's half side; the hotspots' origin, size, flags, state and first id;
// the status panel's image and its four lines; the heading's shift and divisor; the speed buffer.
enum {
    SUN_COLOR = 0x0E,
    POI_COLOR = 9,
    SHIP_BOX_COLOR = 4,
    SELECTION_COLOR = 0x0E,
    PANEL_TEXT_COLOR = 0x10,
    SCALE_INDEX_SYSTEM = 2,
    SCALES = 3,
    BOX_HALF = 2,
    HOT_X = 0x55,
    HOT_Y = 0x49,
    HOT_W = 6,
    HOT_H = 5,
    HOT_FLAGS = 0x80,
    HOT_STATE = 1,
    HOT_FIRST_ID = 0x1A,
    HOT_TYPE = 1,
    PANEL_IMAGE_DX = 0xAB,
    PANEL_IMAGE_DY = 4,
    PANEL_TEXT_X = 0xB1,
    PANEL_HEADING_X = 0xFA,
    PANEL_SPEED_Y = 0x0A,
    PANEL_DESTINATION_Y = 0x15,
    PANEL_LOCATION_Y = 0x20,
    HEADING_SHIFT = 12,
    HEADING_DIVISOR = 11651,
    SPEED_SIZE = 26,
    DESTINATION_SIZE = 90
};
_Static_assert(sizeof g_world.dgroup.destination_name == DESTINATION_SIZE, "destination_name");

_Static_assert(sizeof g_world.game.pois / sizeof g_world.game.pois[0] == POIS, "pois");
_Static_assert(sizeof g_world.dgroup.planets / sizeof g_world.dgroup.planets[0] == PLANETS,
               "planets");
_Static_assert(sizeof g_world.game.pois[0].name == NAME_SIZE, "MAP_POI name");
_Static_assert(sizeof g_world.dgroup.planets[0].name == NAME_SIZE, "PLANET name");
_Static_assert(sizeof g_world.dgroup.destination_name > NAME_SIZE, "destination_name");
_Static_assert(sizeof g_palette == 768, "g_palette");

// The 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_travel.c's).
static int16_t navmap_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t navmap_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int8_t navmap_s8(uint16_t v)
{
    uint8_t b = (uint8_t)v;
    return b < 0x80u ? (int8_t)b : (int8_t)((int)b - 0x100);
}

// The low word of Borland's LDIV quotient, signed and truncating as C's; the divisors are the
// table's, never 0 or -1.
static int16_t navmap_q(int32_t sys, int32_t s) { return navmap_s16((uint16_t)(sys / s)); }

// A 16-bit |v| as the original's CWD/XOR/SUB gives it: 8000h stays -8000h.
static int16_t navmap_abs16(int16_t v)
{
    return v < 0 ? navmap_s16((uint16_t)(0u - (uint16_t)v)) : v;
}

// A 16-bit sum, as the original's ADD.
static int16_t navmap_add16(int16_t a, int16_t b)
{
    return navmap_s16((uint16_t)((uint16_t)a + (uint16_t)b));
}

// [DR-1.0.1 #156] CP_156 D-2, C-7: GD:RL-4 (AD-8): a read of g_navmap_scales outside its 3
// entries, of the planets outside 8 or of the points outside 15, which the shipped game never
// makes, is FATAL_PORT with the reading function's name.
static int32_t navmap_scale(int16_t i, const char *fn)
{
    if (i < 0 || i >= SCALES) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return g_navmap_scales[i];
}

static PLANET *navmap_planet_of(int16_t i, const char *fn)
{
    if (i < 0 || i >= PLANETS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return &g_world.dgroup.planets[i];
}

static MAP_POI *navmap_poi_of(int16_t i, const char *fn)
{
    if (i < 0 || i >= POIS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return &g_world.game.pois[i];
}

// [DR-1.0.1 #156] A map object's place (CP_156 C-1, C-6): the low words of the truncating
// quotients by s added at 16 bits to (cx, cy), x by +, y by -.
static void navmap_point(const SPACE_POS *pos, int32_t s, int16_t cx, int16_t cy, int16_t *x,
                         int16_t *y)
{
    *x = navmap_add16(cx, navmap_q(pos->sys_x, s));
    *y = navmap_s16((uint16_t)((uint16_t)cy - (uint16_t)navmap_q(pos->sys_y, s)));
}

// [DR-1.0.1 #156] At most n bytes of src up to its NUL into dst, NUL-ended (dst holds n + 1): the
// original's strcpy and sprintf of a name, CP_152 D-5's rule (CP_156 D-2).
static void navmap_copy(char *dst, const char *src, size_t n)
{
    size_t i = 0;
    while (i < n && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

// CP_155 C-6, R-2 (disassembly 0x52D-0x570, 0x640-0x6E0): a point counts as found when its sys_x
// or its sys_y is nonzero. GD:RL-4 (AD-8): a read outside the 15 points, which the shipped game
// never makes, is FATAL_PORT.
static bool navmap_found(int16_t i)
{
    // [DR-1.0.1 #156] The check through navmap_poi_of (CP_156 D-2).
    const SPACE_POS *p = &navmap_poi_of(i, "navmap_screen")->pos;
    return p->sys_x != 0 || p->sys_y != 0;
}

// The original's walk from 0 to the first found point, 15 when none: its read of pois[15] at the
// walk's end decides nothing (both outcomes give 15), so it is not made.
static int8_t navmap_first_found(void)
{
    int16_t i = 0;
    while (i < POIS && !navmap_found(i)) {
        i++;
    }
    return (int8_t)i;
}

// The original's strcpy of a 20-byte name into the destination, copied NUL-ended within the name's
// 20 bytes (CP_152 D-5's rule; C-11): a name of 20 characters without a NUL keeps all 20.
static void navmap_name(const char *src)
{
    // [DR-1.0.1 #156] Through navmap_copy (CP_156 D-2).
    navmap_copy(g_world.dgroup.destination_name, src, NAME_SIZE);
}

// GD:RL-4 (AD-8; C-11): a planet's name outside the 8 planets, where the original read past them,
// is FATAL_PORT; the shipped game reaches none.
static void navmap_planet_name(int8_t i)
{
    // [DR-1.0.1 #156] The check through navmap_planet_of (CP_156 D-2).
    navmap_name(navmap_planet_of(i, "navmap_screen")->name);
}

// GD:RL-4 (AD-8; C-11): a point's name outside the 15 points (a hotspot's index, a walk that
// found none) is FATAL_PORT; the shipped game reaches none.
static void navmap_poi_name(int8_t i)
{
    // [DR-1.0.1 #156] The check through navmap_poi_of (CP_156 D-2).
    navmap_name(navmap_poi_of(i, "navmap_screen")->name);
}

// A scale's picture at (4Ah, 0), freed. GD:RL-4 (AD-8 (a); C-11): a NULL picture, where the
// original drew through NULL, is FATAL_PORT; the four are required manifest names, which C2's
// FATAL_FILE ends first.
static void navmap_label(const char *name)
{
    uint8_t *img = msh_load(name);
    if (img == NULL) {
        proc_fatal(FATAL_PORT, 0, "navmap_screen");
    }
    msh_draw(img, LABEL_X, LABEL_Y);
    mem_free_wrapper(img, NULL);
}

// TA-1.0.1.6 §4.6's w row (CP_155 C-1, D-2): isqrt_long of the 32-bit wrapped sum of the squares
// (LXMUL@'s low 32 bits), compared as a signed long with 2200. Original: SF3 navmap_default_scale
// (OVL10:066D)
int16_t navmap_default_scale(World *w)
{
    SJ_TRACE_FN();
    uint32_t x = (uint32_t)w->dgroup.ship_obj.pos.sys_x;
    uint32_t y = (uint32_t)w->dgroup.ship_obj.pos.sys_y;
    uint32_t sum = y * y + x * x;
    return navmap_s32(isqrt_long(sum)) < SUN_NEAR ? SCALE_INNER : SCALE_OUTER;
}

// CP_155 C-2, D-3: colour 254's triplet saved, the 23Dh bytes from colour 64 moved up one colour
// (which reaches colour 255: it takes the old 254 as colour 64 does), the triplet into colour 64,
// the palette set. Original: SF3 navmap_cycle_palette (OVL10:01C5)
void navmap_cycle_palette(void)
{
    SJ_TRACE_FN();
    uint8_t saved[3];
    memcpy(saved, g_palette + CYCLE_LAST * 3, sizeof saved);
    memmove(g_palette + (CYCLE_FIRST + 1) * 3, g_palette + CYCLE_FIRST * 3,
            (size_t)(CYCLE_LAST - CYCLE_FIRST + 1) * 3);
    memcpy(g_palette + CYCLE_FIRST * 3, saved, sizeof saved);
    video_set_palette(g_palette);
}

// The marker's place for scale 1-3 (0: the map's centre) as the original's 16-bit sums.
static void navmap_marker_at(int16_t scale, int16_t *x, int16_t *y, int16_t *qx, int16_t *qy)
{
    *qx = 0;
    *qy = 0;
    if (scale != 0) {
        const SPACE_POS *pos = &g_world.dgroup.ship_obj.pos;
        int32_t s = g_nav_blink_scales[scale - 1];
        *qx = navmap_q(pos->sys_x, s);
        *qy = navmap_q(pos->sys_y, s);
    }
    *x = navmap_add16(MAP_CENTER_X, *qx);
    *y = navmap_s16((uint16_t)((uint16_t)MAP_CENTER_Y - (uint16_t)*qy));
}

// CP_155 C-3, D-4: a negative scale first reads the pixel under the marker, in the window or not
// (an off-bitmap read is C3:AD-12 (a)'s 0: CP_155 Q-1); then, when the tick count is a multiple of
// 25 by Borland's signed long modulo and later than nav_blink_tick as signed longs, nav_blink_tick
// takes it, and a marker within 74 x 61 of the centre by the quotients' 16-bit low words toggles
// between white and the saved colour. GD:RL-4 (AD-8; C-11): a scale outside -3..3, where the
// original read past g_nav_blink_scales, is FATAL_PORT before any read; the shipped game passes
// -3..3. Original: SF3 navmap_blink_ship (OVL10:0212)
void navmap_blink_ship(int16_t scale)
{
    SJ_TRACE_FN();
    if (scale < -SCALE_SYSTEM || scale > SCALE_SYSTEM) {
        proc_fatal(FATAL_PORT, 0, "navmap_blink_ship");
    }
    int16_t x;
    int16_t y;
    int16_t qx;
    int16_t qy;
    if (scale < 1) {
        scale = navmap_s16((uint16_t)(0u - (uint16_t)scale));
        navmap_marker_at(scale, &x, &y, &qx, &qy);
        g_sf3.nav_marker_under =
            gfx_get_pixel(navmap_add16(x, MAP_VIEW_DX), navmap_add16(y, MAP_VIEW_DY));
    }
    int32_t count = navmap_s32(g_world.dgroup.wild_tick_count);
    if (count % BLINK_PERIOD != 0 || count <= navmap_s32(g_world.nav_blink_tick)) {
        return;
    }
    g_world.nav_blink_tick = g_world.dgroup.wild_tick_count;
    navmap_marker_at(scale, &x, &y, &qx, &qy);
    bool in_window =
        scale == 0 || (navmap_abs16(qx) < MAP_WINDOW_X && navmap_abs16(qy) < MAP_WINDOW_Y);
    if (!in_window) {
        return;
    }
    g_sf3.nav_marker_color =
        g_sf3.nav_marker_color != MARKER_WHITE ? MARKER_WHITE : g_sf3.nav_marker_under;
    gfx_set_color(g_sf3.nav_marker_color);
    gfx_put_pixel(navmap_add16(x, MAP_VIEW_DX), navmap_add16(y, MAP_VIEW_DY));
    RECT r = {navmap_add16(x, MAP_VIEW_DX - 1), navmap_add16(y, MAP_VIEW_DY - 1),
              navmap_add16(x, MAP_VIEW_DX), navmap_add16(y, MAP_VIEW_DY)};
    drawbuf_mark_dirty(&r);
}

// [DR-1.0.1 #156] One pixel of the map at (x, y) in the current colour, (x - 1, y - 1)-(x, y)
// dirty: the original's plot in navmap_draw_planet, navmap_draw_pois and navmap_draw_planets.
static void navmap_plot_at(int16_t x, int16_t y)
{
    gfx_put_pixel(x, y);
    RECT r = {navmap_add16(x, -1), navmap_add16(y, -1), x, y};
    drawbuf_mark_dirty(&r);
}

// [DR-1.0.1 #156] An object's pixel at its place by s from the map's centre (58h, 4Bh).
static void navmap_plot(const SPACE_POS *pos, int32_t s)
{
    int16_t x;
    int16_t y;
    navmap_point(pos, s, MAP_CENTER_X + MAP_VIEW_DX, MAP_CENTER_Y + MAP_VIEW_DY, &x, &y);
    navmap_plot_at(x, y);
}

// [DR-1.0.1 #156] The sun in colour 0Eh at the map's centre.
static void navmap_plot_sun(void)
{
    gfx_set_color(SUN_COLOR);
    navmap_plot_at(MAP_CENTER_X + MAP_VIEW_DX, MAP_CENTER_Y + MAP_VIEW_DY);
}

// [DR-1.0.1 #156] TA-1.0.1.6 §4.7 (CP_156 C-1, C-7, D-3): the planet's pixel by
// g_navmap_scales[scale] in the current colour, no window test. GD:RL-4 (AD-8): a scale outside
// 0-2, where the original read past the table, is FATAL_PORT; the shipped game passes 0-2.
// Original: SF3 navmap_draw_planet (OVL11:0000)
void navmap_draw_planet(PLANET *planet, int16_t scale)
{
    SJ_TRACE_FN();
    navmap_plot(&planet->pos, navmap_scale(scale, "navmap_draw_planet"));
}

// [DR-1.0.1 #156] TA-1.0.1.6 §4.7 (CP_156 C-2, D-3): the sun, then in colour 9 each of the 15
// points whose sys_x and sys_y are both nonzero, by g_navmap_scales[2].
// Original: SF3 navmap_draw_pois (OVL11:0086)
void navmap_draw_pois(MAP_POI *pois)
{
    SJ_TRACE_FN();
    navmap_plot_sun();
    gfx_set_color(POI_COLOR);
    for (int16_t i = 0; i < POIS; i++) {
        const SPACE_POS *pos = &pois[i].pos;
        if (pos->sys_x != 0 && pos->sys_y != 0) {
            navmap_plot(pos, g_navmap_scales[SCALE_INDEX_SYSTEM]);
        }
    }
}

// [DR-1.0.1 #156] TA-1.0.1.6 §4.7 (CP_156 C-3, C-7, D-3): scale 3 and up (signed) the points of
// interest; else the sun and planets first to end - 1, each in its colour word. GD:RL-4 (AD-8): a
// planet outside the 8, where the original read past them, is FATAL_PORT; the shipped game passes
// [0, 4), [4, 8) and [0, 8). Original: SF3 navmap_draw_planets (OVL11:01A4)
void navmap_draw_planets(int16_t first, int16_t end, int16_t scale)
{
    SJ_TRACE_FN();
    if (scale > SCALE_INDEX_SYSTEM) {
        navmap_draw_pois(g_world.game.pois);
        return;
    }
    navmap_plot_sun();
    for (int16_t i = first; i < end; i++) {
        PLANET *planet = navmap_planet_of(i, "navmap_draw_planets");
        gfx_set_color(planet->color);
        navmap_draw_planet(planet, scale);
    }
}

// [DR-1.0.1 #156] TA-1.0.1.6 §4.7 (CP_156 C-5, C-7, D-4): the 5 x 5 outline around the selection:
// scale 4 the point nav_poi (0Eh; untested) or with -1 the ship (4) by s[2]; scales other than 0
// the ship (4) with nav_planet -1 by s[scale - 1], else the planet (0Eh) when the scale shows it
// (1: below 4, 2: above 3, 3: any; signed bytes) by s[scale - 1]. The colour is set before the
// window test (|q_x| < 74, |q_y| < 61 by the 16-bit CWD/XOR/SUB: 8000h passes); two spans and two
// lines, then the box dirty. GD:RL-4 (AD-8): a scale outside 0-4 with nav_planet -1 (s past the
// table), a planet outside 0-7 or a point outside 0-14, where the original read past them, are
// FATAL_PORT; the shipped game reaches none. Original: SF3 navmap_draw_selection (OVL11:0372)
void navmap_draw_selection(int16_t scale)
{
    SJ_TRACE_FN();
    static const char fn[] = "navmap_draw_selection";
    const SPACE_POS *ship = &g_world.dgroup.ship_obj.pos;
    const SPACE_POS *pos = NULL;
    int32_t s = 0;
    if (scale == SCALE_POI) {
        s = g_navmap_scales[SCALE_INDEX_SYSTEM];
        if (g_sf3.nav_poi == -1) {
            pos = ship;
            gfx_set_color(SHIP_BOX_COLOR);
        } else {
            pos = &navmap_poi_of(g_sf3.nav_poi, fn)->pos;
            gfx_set_color(SELECTION_COLOR);
        }
    } else if (scale != 0) {
        int8_t planet = g_sf3.nav_planet;
        if (planet == -1) {
            s = navmap_scale(navmap_s16((uint16_t)((uint16_t)scale - 1u)), fn);
            pos = ship;
            gfx_set_color(SHIP_BOX_COLOR);
        } else if ((scale == SCALE_INNER && planet < 4) || (scale == SCALE_OUTER && planet > 3) ||
                   scale == SCALE_SYSTEM) {
            pos = &navmap_planet_of(planet, fn)->pos;
            s = navmap_scale((int16_t)(scale - 1), fn);
            gfx_set_color(SELECTION_COLOR);
        }
    }
    if (pos == NULL) {
        return;
    }
    int16_t qx = navmap_q(pos->sys_x, s);
    int16_t qy = navmap_q(pos->sys_y, s);
    if (navmap_abs16(qx) >= MAP_WINDOW_X || navmap_abs16(qy) >= MAP_WINDOW_Y) {
        return;
    }
    int16_t x = navmap_add16(MAP_CENTER_X + MAP_VIEW_DX, qx);
    int16_t y = navmap_s16((uint16_t)((uint16_t)(MAP_CENTER_Y + MAP_VIEW_DY) - (uint16_t)qy));
    RECT r = {navmap_add16(x, -BOX_HALF), navmap_add16(y, -BOX_HALF), navmap_add16(x, BOX_HALF),
              navmap_add16(y, BOX_HALF)};
    gfx_hline(r.x1, r.x2, r.y1);
    gfx_hline(r.x1, r.x2, r.y2);
    gfx_line(r.x1, r.y1, r.x1, r.y2);
    gfx_line(r.x2, r.y1, r.x2, r.y2);
    drawbuf_mark_dirty(&r);
}

// [DR-1.0.1 #156] One hidden 6 x 5 button chained after last at the object's place by s from
// (55h, 49h): type 1, flags 80h, state 1, group 100, hotkey 0. gui_control_alloc never returns
// NULL (C3's error exits).
static GADGET *navmap_hotspot_add(GADGET *last, int16_t id, const SPACE_POS *pos, int32_t s)
{
    GADGET *g = gui_control_alloc(HOT_TYPE);
    last->next = g;
    g->id = id;
    g->type = HOT_TYPE;
    g->w = HOT_W;
    g->h = HOT_H;
    g->flags = HOT_FLAGS;
    g->state = HOT_STATE;
    GUI_BUTTON *rec = g->data;
    rec->group = GROUP_NAV;
    rec->hotkey = 0;
    navmap_point(pos, s, HOT_X, HOT_Y, &g->x, &g->y);
    return g;
}

// [DR-1.0.1 #156] TA-1.0.1.6 §4.7 (CP_156 C-6, C-7, D-5): the controls after last freed, then
// one hotspot per object from id 1Ah: scale 4 all 15 points by s[2]; scales 1, 2, 3 planets
// [0, 4), [4, 8), [0, 8) by s[scale - 1]; scale 0 none. GD:RL-4 (AD-8): a scale outside 0-4, for
// which the original's loop bounds are unset, is FATAL_PORT before the free; the shipped game
// passes 1-4. Original: SF3 navmap_hotspots_create (OVL11:05FE)
void navmap_hotspots_create(GADGET *last, int16_t scale)
{
    SJ_TRACE_FN();
    if (scale < 0 || scale > SCALE_POI) {
        proc_fatal(FATAL_PORT, 0, "navmap_hotspots_create");
    }
    if (last->next != NULL) {
        gui_controls_free(last->next);
        last->next = NULL;
    }
    int16_t id = HOT_FIRST_ID;
    if (scale == SCALE_POI) {
        for (int16_t i = 0; i < POIS; i++) {
            last = navmap_hotspot_add(last, id++, &g_world.game.pois[i].pos,
                                      g_navmap_scales[SCALE_INDEX_SYSTEM]);
        }
        return;
    }
    if (scale == 0) {
        return;
    }
    int16_t first = scale == SCALE_OUTER ? 4 : 0;
    int16_t end = scale == SCALE_INNER ? 4 : PLANETS;
    int32_t s = g_navmap_scales[scale - 1];
    for (int16_t i = first; i < end; i++) {
        last = navmap_hotspot_add(last, id++, &g_world.dgroup.planets[i].pos, s);
    }
}

// [DR-1.0.1 #156] TA-1.0.1.6 §4.7, AD-9 (CP_156 C-4, C-7, C-8, D-6): saving off; the status
// panel image at (x + ABh, y + 4); in colour 10h, shadowed, "SPEED: %s" at (x + B1h, y + 0Ah),
// "HEADING: %d" of the zero-extended heading << 12 / 11651 (its low word) at (x + FAh, y + 0Ah),
// "DESTINATION: %s" at (x + B1h, y + 15h) and "LOCATION: %s" (the docked planet's name while
// docking, else WILDSPACE) at (x + B1h, y + 20h), each formatted into g_sprintf_buf; saving on.
// The speed prints from the zeroed buffer speed_text is given, which the original's speed_text
// returns. The destination and the planet's name are copied NUL-ended first (CP_152 D-5's rule).
// GD:RL-4 (AD-8): a NULL status_panel_image, where the original drew through NULL, and a docked
// planet outside 0-7, where it read past them, are FATAL_PORT; the shipped game reaches neither.
// Original: SF3 nav_status_panel_draw (OVL11:024C)
void nav_status_panel_draw(int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    if (g_sf3.status_panel_image == NULL) {
        proc_fatal(FATAL_PORT, 0, "nav_status_panel_draw");
    }
    WorldDgroup *d = &g_world.dgroup;
    int16_t text_x = navmap_add16(x, PANEL_TEXT_X);
    g_drawbuf_erase_enabled = 0;
    msh_draw(g_sf3.status_panel_image, navmap_add16(x, PANEL_IMAGE_DX),
             navmap_add16(y, PANEL_IMAGE_DY));

    char speed[SPEED_SIZE];
    memset(speed, 0, sizeof speed);
    (void)speed_text(&g_world, speed);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_nav_speed_fmt, speed);
    text_draw_shadowed(text_x, navmap_add16(y, PANEL_SPEED_Y), PANEL_TEXT_COLOR, g_sprintf_buf);

    uint32_t heading = (uint32_t)(uint16_t)d->ship_obj.heading << HEADING_SHIFT;
    int16_t degrees = navmap_s16((uint16_t)(heading / HEADING_DIVISOR));
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_nav_heading_fmt, (int)degrees);
    text_draw_shadowed(navmap_add16(x, PANEL_HEADING_X), navmap_add16(y, PANEL_SPEED_Y),
                       PANEL_TEXT_COLOR, g_sprintf_buf);

    char destination[DESTINATION_SIZE + 1];
    navmap_copy(destination, d->destination_name, DESTINATION_SIZE);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_nav_destination_fmt, destination);
    text_draw_shadowed(text_x, navmap_add16(y, PANEL_DESTINATION_Y), PANEL_TEXT_COLOR,
                       g_sprintf_buf);

    char name[NAME_SIZE + 1];
    const char *location = str_nav_wildspace;
    if (d->docking != 0) {
        navmap_copy(name, navmap_planet_of(d->dock_planet, "nav_status_panel_draw")->name,
                    NAME_SIZE);
        location = name;
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_nav_location_fmt, location);
    text_draw_shadowed(text_x, navmap_add16(y, PANEL_LOCATION_Y), PANEL_TEXT_COLOR, g_sprintf_buf);
    g_drawbuf_erase_enabled = 1;
}

// The map's state across its redraws: the frame picture, NAV2's last control (the hotspots'
// anchor) and the scale.
typedef struct NavMap {
    uint8_t *navwin;
    GADGET *last;
    int16_t scale;
} NavMap;

// A scale's redraw (C-6), the original's switch: k 0/1/2 SYSTEM, INNER, OUTER; k 3 POINTS OF
// INTEREST, or the box when none is found; k 5 EXIT (true: done). Saving goes off before each
// draw (AD-9).
static bool navmap_redraw(NavMap *m, uint16_t k)
{
    uint8_t *clearvw = g_sf3.view_frame_images[CLEARVW_IMAGE];
    switch (k) {
    case K_SYSTEM:
        m->scale = SCALE_SYSTEM;
        g_drawbuf_erase_enabled = 0;
        msh_draw(m->navwin, VIEW_X1, VIEW_Y1);
        msh_draw(clearvw, CLEARVW_X, CLEARVW_Y);
        navmap_label(str_system);
        navmap_draw_planets(0, 8, 2);
        navmap_blink_ship(-SCALE_SYSTEM);
        navmap_draw_selection(SCALE_SYSTEM);
        navmap_hotspots_create(m->last, SCALE_SYSTEM);
        break;
    case K_INNER:
        m->scale = SCALE_INNER;
        g_drawbuf_erase_enabled = 0;
        msh_draw(m->navwin, VIEW_X1, VIEW_Y1);
        msh_draw(clearvw, CLEARVW_X, CLEARVW_Y);
        navmap_label(str_inner);
        navmap_draw_planets(0, 4, 0);
        navmap_blink_ship(-SCALE_INNER);
        navmap_draw_selection(SCALE_INNER);
        navmap_hotspots_create(m->last, SCALE_INNER);
        break;
    case K_OUTER:
        m->scale = SCALE_OUTER;
        g_drawbuf_erase_enabled = 0;
        msh_draw(m->navwin, VIEW_X1, VIEW_Y1);
        msh_draw(clearvw, CLEARVW_X, CLEARVW_Y);
        navmap_label(str_outer);
        navmap_draw_planets(4, 8, 1);
        navmap_blink_ship(-SCALE_OUTER);
        navmap_draw_selection(SCALE_OUTER);
        navmap_hotspots_create(m->last, SCALE_OUTER);
        break;
    case K_POI:
        if (g_sf3.nav_poi == -1) {
            g_sf3.nav_poi = navmap_first_found();
        }
        // A selection that is not -1 is kept without a test (C-6).
        if (g_sf3.nav_poi < POIS && g_sf3.nav_poi != -1) {
            m->scale = SCALE_POI;
            g_drawbuf_erase_enabled = 0;
            msh_draw(clearvw, CLEARVW_X, CLEARVW_Y);
            navmap_label(str_pnt);
            msh_draw(m->navwin, VIEW_X1, VIEW_Y1);
            navmap_draw_planets(4, 8, 3);
            navmap_blink_ship(-SCALE_SYSTEM);
            navmap_draw_selection(SCALE_POI);
            navmap_hotspots_create(m->last, SCALE_POI);
        } else {
            gui_message_box(str_no_poi_found, BOX_COLOR, 0, 0);
            g_sf3.nav_poi = -1;
        }
        break;
    case K_EXIT:
        return true;
    default:
        break;
    }
    return false;
}

// The redraw that follows a selection: SYSTEM's for scale 3, POINTS OF INTEREST's for 4, else the
// scale's own (the original's scale-0 arm is dead: the scale is 1-4).
static uint16_t navmap_redraw_of(int16_t scale)
{
    if (scale == SCALE_SYSTEM) {
        return K_SYSTEM;
    }
    return scale == SCALE_POI ? K_POI : (uint16_t)scale;
}

// SET NEW COURSE (C-6): on scale 4 the next found point (15 reached: the first found from 0);
// else the next planet against planet_count unsigned, none above 3 on INNER, 4 below 4 on OUTER;
// route_legs 1 even at none; the status panel. Returns the redraw.
static uint16_t navmap_set_course(int16_t scale)
{
    WorldDgroup *d = &g_world.dgroup;
    if (scale == SCALE_POI) {
        do {
            g_sf3.nav_poi = navmap_s8((uint16_t)(g_sf3.nav_poi + 1));
        } while (g_sf3.nav_poi < POIS && !navmap_found(g_sf3.nav_poi));
        if (g_sf3.nav_poi == POIS) {
            g_sf3.nav_poi = navmap_first_found();
        }
        d->route_legs = 1;
        g_world.game.course_to_planet = 0;
        navmap_poi_name(g_sf3.nav_poi);
    } else {
        if (g_sf3.nav_planet == -1) {
            g_sf3.nav_planet = 0;
        } else {
            g_sf3.nav_planet = navmap_s8((uint16_t)(g_sf3.nav_planet + 1));
            if (d->planet_count <= (uint8_t)g_sf3.nav_planet) {
                g_sf3.nav_planet = -1;
            }
        }
        if (scale == SCALE_INNER) {
            if (g_sf3.nav_planet > 3) {
                g_sf3.nav_planet = -1;
            }
        } else if (scale == SCALE_OUTER && g_sf3.nav_planet < 4) {
            g_sf3.nav_planet = 4;
        }
        d->route_legs = 1;
        g_world.game.course_to_planet = 1;
        if (g_sf3.nav_planet == -1) {
            navmap_name(str_nav_none_caps);
        } else {
            navmap_planet_name(g_sf3.nav_planet);
        }
    }
    nav_status_panel_draw(PANEL_X, PANEL_Y);
    return navmap_redraw_of(scale);
}

// A hotspot k (C-6): on scale 4 point k - 6, unchecked (its name's read is C-11's); else planet
// k - 6 (+ 4 on OUTER); the status panel. Returns the redraw.
static uint16_t navmap_hotspot(int16_t scale, uint16_t k)
{
    WorldDgroup *d = &g_world.dgroup;
    int8_t i = navmap_s8((uint16_t)(k - NAV2_BUTTONS));
    d->route_legs = 1;
    if (scale == SCALE_POI) {
        g_sf3.nav_poi = i;
        g_world.game.course_to_planet = 0;
        navmap_poi_name(g_sf3.nav_poi);
    } else {
        g_sf3.nav_planet = scale == SCALE_OUTER ? navmap_s8((uint16_t)(i + 4)) : i;
        g_world.game.course_to_planet = 1;
        navmap_planet_name(g_sf3.nav_planet);
    }
    nav_status_panel_draw(PANEL_X, PANEL_Y);
    return navmap_redraw_of(scale);
}

// TA-1.0.1.6 §4.7 (CP_155 C-4 to C-7, C-9, C-11, D-5): the planets moved, the panel's next and the
// palette saved, navwin with navwin.mpl over colours 64-255 (0-63 kept from the saved copy), NAV2
// chained after the panel, the default scale drawn; each frame ESC or a right release closes at
// once, the palette cycles on the signed modulo by 5, the marker blinks (scale 4 on scale 3's
// divisor), and the dispatcher runs only with an event's code or g_gui_state; group 100's k 0-5
// are NAV2's buttons, k 6 up the hotspots; another group's id closes and is returned. Closing gives
// back the palette, the view from g_save_buffer, clearvw (AD-9's one record, which
// button_panel_redraw restores), the panel's next it found, then the course from the selection.
// The event local starts zeroed. GD:RL-4 (AD-8; C-11): no panel after the planets' loop, where the
// original read through NULL, is FATAL_PORT; the shipped game always has one. Original: SF3
// navmap_screen (OVL10:06E0)
int16_t navmap_screen(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    for (int16_t i = 0; i < (int16_t)d->planet_count; i++) {
        int16_t steps = planet_orbit_steps_due(&g_world, i);
        if (steps != 0) {
            planet_orbit_advance(&g_world, i, steps);
        }
    }
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "navmap_screen");
    }
    GADGET *saved_next = g_panel_last_button->next;
    uint8_t saved_palette[sizeof g_palette];
    memcpy(saved_palette, g_palette, sizeof saved_palette);
    screen_update_begin();
    mouse_cursor_erase();
    briefing_clear_picture();
    NavMap m;
    m.navwin = msh_load(str_navwin);
    if (m.navwin == NULL) {
        error_exit(ERROR_NAVWIN);
    }
    mpl_load(str_navwin);
    memcpy(g_palette, saved_palette, CYCLE_FIRST * 3);
    video_set_palette(g_palette);
    g_drawbuf_erase_enabled = 0;
    msh_draw(m.navwin, VIEW_X1, VIEW_Y1);
    GADGET *nav2 = btn_load(str_nav2);
    if (nav2 == NULL) {
        error_exit(ERROR_NAV2);
    }
    m.last = nav2;
    while (m.last->next != NULL) {
        m.last = m.last->next;
    }
    button_panel_redraw();
    g_panel_last_button->next = nav2;
    gui_redraw_buttons(nav2);
    msh_draw(g_sf3.view_frame_images[CLEARVW_IMAGE], CLEARVW_X, CLEARVW_Y);
    m.scale = navmap_default_scale(&g_world);
    navmap_draw_selection(m.scale);
    if (m.scale == SCALE_INNER) {
        navmap_draw_planets(0, 4, 0);
        navmap_label(str_inner);
    } else {
        navmap_draw_planets(4, 8, 1);
        navmap_label(str_outer);
    }
    navmap_hotspots_create(m.last, m.scale);
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    nav_status_panel_draw(PANEL_X, PANEL_Y);
    navmap_blink_ship(navmap_s16((uint16_t)(0u - (uint16_t)m.scale)));
    screen_update_end();

    bool done = false;
    int16_t result = 0;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    while (!done) {
        bool mouse_hidden = false;
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        if (g_prefs.button_anims != 0) {
            gui_update_anims(g_screen_buttons);
        }
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            if (ev.code == KEY_ESC) {
                break;
            }
            code = ev.code;
            if (ev.type == EV_RIGHT_RELEASE) {
                break;
            }
        }
        if (navmap_s32(d->wild_tick_count) % CYCLE_PERIOD == 0) {
            navmap_cycle_palette();
        }
        navmap_blink_ship(m.scale == SCALE_POI ? SCALE_SYSTEM : m.scale);
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_screen_buttons, &res, &ev, nav2->id) != 0) {
            if (res.value == GROUP_NAV) {
                uint16_t k = (uint16_t)((uint16_t)res.id - (uint16_t)nav2->id);
                // The original's loop hides the mouse once before the redraw that follows a
                // selection (the flag is 0 at its first pass).
                if (k >= NAV2_BUTTONS) {
                    k = navmap_hotspot(m.scale, k);
                    mouse_hidden = true;
                    mouse_hide();
                } else if (k == K_COURSE) {
                    k = navmap_set_course(m.scale);
                    mouse_hidden = true;
                    mouse_hide();
                }
                done = navmap_redraw(&m, k);
                gui_dispatch(g_screen_buttons, NULL, NULL, -1);
            } else {
                result = res.id;
                done = true;
            }
        }
        if (mouse_hidden) {
            mouse_show();
        }
        screen_update_end();
    }

    mouse_hide();
    g_panel_last_button->next = NULL;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_controls_free(nav2);
    mem_free_wrapper(m.navwin, NULL);
    briefing_clear_picture();
    memcpy(g_palette, saved_palette, sizeof saved_palette);
    video_set_palette(g_palette);
    gfx_put_area(g_save_buffer, VIEW_X1, VIEW_Y1, VIEW_X2, VIEW_Y2);
    RECT view = {VIEW_X1, VIEW_Y1, VIEW_X2, VIEW_Y2};
    drawbuf_mark_dirty(&view);
    drawbuf_present();
    msh_draw(g_sf3.view_frame_images[CLEARVW_IMAGE], CLEARVW_X, CLEARVW_Y);
    button_panel_redraw();
    g_panel_last_button->next = saved_next;
    gui_redraw_buttons(saved_next);
    if (d->route_legs != 0) {
        if (g_world.game.course_to_planet != 0) {
            course_set_to_planet(&g_world, &g_party, &g_sf3, &g_rand);
        } else {
            course_set_to_poi(&g_world, &g_party, &g_sf3, &g_rand);
        }
    }
    mouse_show();
    return result;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
