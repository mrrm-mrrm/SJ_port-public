// [DR-1.0.1 #155] [DR-1.0.1 #157] game/space: the NAVIGATE menu (TA-1.0.1.6 §4.1, §4.2, §4.7, AD-1,
// AD-8; GD-1.0.1 RL-4; IP-1.0.1.6 §1; coding plan CP_155 D-6): nav_menu, with the strings only it
// reads (TA-1.0.1.6 §4.2). SJ_decomp src/sf3/OVL10.c and SF3's disassembly (linear 57DCF-57FE0, the
// jump table at OVL10:12EA); docs/game/sf3-navigation.md "Navigation". #157 adds the courses and
// the navigation error, course_set_to_poi, course_set_to_planet and course_apply_nav_error, rule
// functions of TA-1.0.1.6 §4.6 (AD-6; GD-1.0.1 RL-1, RL-8; coding plan CP_157 D-1 to D-3), from
// src/sf3/OVL10.c, OVL11.c and SF3's disassembly (linear 5707F-5734C, 58871-58BF1), with the
// string they read. [DR-1.0.1 #167] #167 adds story stage 5, captain_has_sceptre and
// story_stage5_arrive (TA-1.0.1.6 §4.6, §4.7; coding plan CP_167 C-2 to C-4, D-2 to D-4), from
// src/sf3/OVL10.c and SF3's disassembly (linear 56CE0-56EA4), with the two strings they read.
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

// The strings, each under its original name with its DGROUP offset (TA-1.0.1.6 §4.2; CP_155 D-6):
// nav_menu is their only text reader (OVL11's str_sir + scale * 4 is g_navmap_scales).
SPACE_STRING(str_nav, 4, "nav");                                                       /* 1CA1 */
SPACE_STRING(str_no_destination_fmt, 42, "BUT %s, YOU HAVEN'T CHOSEN A DESTINATION."); /* 1CA5 */
SPACE_STRING(str_maam, 6, "M'AAM");                                                    /* 1CCF */
SPACE_STRING(str_sir, 4, "SIR");                                                       /* 1CD5 */
// [DR-1.0.1 #157] The courses' "None" (not the map's "NONE"), from space_internal.h (CP_157 D-1).
SPACE_STRING(str_nav_none, 5, "None"); /* 1C59 */
// [DR-1.0.1 #167] Story stage 5's two, from space_internal.h (CP_167 D-4).
SPACE_STRING(str_neogi_raid, 11, "NEOGI RAID");   /* 1C4E */
SPACE_STRING(str_view_itm_mn, 12, "view itm mn"); /* 1C42 */

// The menu's constants (CP_155 C-8): NAV's four buttons by k, the buttons' group, ESC and the
// right release, the line's colour, the error code.
enum {
    K_JAM_TO_DESTINATION = 0,
    K_JAM_MANUALLY = 1,
    K_NAVIGATE = 2,
    K_EXIT = 3,
    NAV_BUTTONS = 4,
    GROUP_NAV = 100,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4,
    LINE_COLOR = 0x14,
    ERROR_NAV = 0x2B7
};

// TA-1.0.1.6 §4.7 (CP_155 C-8, C-11, D-6): NAV chained after the panel (the previous chain not
// kept: sysmenu_run restores the travel panel's); each frame ESC or a right release closes, the
// dispatcher runs only with an event's code or g_gui_state; group 100's k 0-3: SPELLJAM TO
// DESTINATION (without a course the line, by the captain's gender), SPELLJAM MANUALLY (the course
// dropped), NAVIGATE (closes when the map returns an id), EXIT; another group's id closes and is
// returned. The event local starts zeroed. GD:RL-4 (AD-8; C-11): no panel, where the original
// wrote through NULL, is FATAL_PORT right after btn_load; the shipped game always has one.
// Original: SF3 nav_menu (OVL10:10EF)
int16_t nav_menu(void)
{
    SJ_TRACE_FN();
    GADGET *nav = btn_load(str_nav);
    if (nav == NULL) {
        error_exit(ERROR_NAV);
    }
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "nav_menu");
    }
    g_panel_last_button->next = nav;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_redraw_buttons(nav);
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
            if (ev.code == KEY_ESC) {
                break;
            }
            code = ev.code;
            if (ev.type == EV_RIGHT_RELEASE) {
                break;
            }
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_screen_buttons, &res, &ev, nav->id) != 0) {
            if (res.value == GROUP_NAV) {
                uint16_t k = (uint16_t)((uint16_t)res.id - (uint16_t)nav->id);
                if (k < NAV_BUTTONS) {
                    switch (k) {
                    case K_JAM_TO_DESTINATION:
                        if (g_world.dgroup.route_legs == 0) {
                            const char *title = g_party.crew[0].gender == 0 ? str_sir : str_maam;
                            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_no_destination_fmt,
                                     title);
                            textwin_print(g_sprintf_buf, LINE_COLOR);
                        } else {
                            spelljam_start();
                            done = true;
                        }
                        break;
                    case K_JAM_MANUALLY:
                        g_world.dgroup.route_legs = 0;
                        spelljam_start();
                        done = true;
                        break;
                    case K_NAVIGATE:
                        result = navmap_screen();
                        if (result != 0) {
                            done = true;
                        }
                        break;
                    case K_EXIT:
                        done = true;
                        break;
                    default:
                        break;
                    }
                }
                gui_dispatch(g_screen_buttons, NULL, NULL, -1);
            } else {
                result = res.id;
                done = true;
            }
        }
        screen_update_end();
    }
    mouse_cursor_erase();
    g_panel_last_button->next = NULL;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_controls_free(nav);
    button_panel_redraw();
    return result;
}

// [DR-1.0.1 #157] The courses' and the navigation error's constants (CP_157 C-1 to C-4): no
// selection, the 8 planets and 15 points, a name's 20 bytes, the course's 2 waypoints; the
// navigator's and the captain's bridge positions, the skill's step and base, d's unit; Borland's
// rand range, the roll's percent, the lucky rolls (below 6: error 50) and the sure ones (95 up:
// error 0); the bands (above 40 the sys jitter, above 20 the wide cells) and each band's spread
// and half.
enum {
    COURSE_NONE = -1,
    COURSE_PLANETS = 8,
    COURSE_POIS = 15,
    COURSE_NAME_SIZE = 20,
    COURSE_WAYPOINTS = 2,
    POS_CAPTAIN = 0,
    POS_NAVIGATOR = 4,
    SKILL_STEP = 10,
    SKILL_BASE = 20,
    DIST_UNIT = 1000,
    NAV_RAND_RANGE = 0x8000,
    NAV_PERCENT = 100,
    ROLL_LUCKY = 6,
    ROLL_SURE = 95,
    ERROR_LUCKY = 50,
    BAND_SYS = 40,
    BAND_WIDE = 20,
    SYS_SPREAD = 8,
    SYS_HALF = 4,
    WIDE_SPREAD = 4000,
    WIDE_HALF = 2000,
    NARROW_SPREAD = 1600,
    NARROW_HALF = 800
};
_Static_assert(sizeof g_world.dgroup.route / sizeof g_world.dgroup.route[0] == COURSE_WAYPOINTS,
               "1F90");
_Static_assert(sizeof g_world.dgroup.planets / sizeof g_world.dgroup.planets[0] == COURSE_PLANETS,
               "6BCE");
_Static_assert(sizeof g_world.game.pois / sizeof g_world.game.pois[0] == COURSE_POIS, "pois");
_Static_assert(sizeof g_world.dgroup.planets[0].name == COURSE_NAME_SIZE, "PLANET name");
_Static_assert(sizeof g_world.game.pois[0].name == COURSE_NAME_SIZE, "MAP_POI name");
_Static_assert(sizeof g_world.dgroup.destination_name > COURSE_NAME_SIZE, "1FC0");
_Static_assert(sizeof g_party.crew_positions > POS_NAVIGATOR, "14A2");

// [DR-1.0.1 #157] The 32-bit wrap the original's ADD/ADC and SUB/SBB make, without an
// implementation-defined conversion (CODE_GUIDELINE; as sf3_travel.c's).
static int32_t nav_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// [DR-1.0.1 #157] A roll of 0 to k - 1 from a draw: (int16)(r * k / 8000h), the original's
// LXMUL@ (or LXLSH@) and N_LDIV@'s quotient.
static int16_t nav_scale(int16_t r, int32_t k)
{
    return (int16_t)((int32_t)r * k / NAV_RAND_RANGE);
}

// [DR-1.0.1 #157] Every draw is written in course_apply_nav_error's body, so that a trace build's
// rand.tsv names it (TA-1.0.1.1 §4.6: the caller's __func__; brand.h).
#define NAV_ROLL(k) nav_scale(brand_rand(rng), (k))

// [DR-1.0.1 #157] A field plus a 16-bit offset, CWD-extended and added at 32 bits, wrapping.
static int32_t nav_add(int32_t field, int16_t off)
{
    return nav_s32((uint32_t)field + (uint32_t)(int32_t)off);
}

// [DR-1.0.1 #157] The original's strcpy of a name: at most its 20 bytes up to its NUL, then a NUL
// (CP_152 D-5's rule; CP_157 C-5): a name of 20 characters without a NUL keeps all 20.
static void nav_name_copy(char *dst, const char *src)
{
    size_t i = 0;
    while (i < COURSE_NAME_SIZE && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

// [DR-1.0.1 #157] TA-1.0.1.6 §4.6, §4.7 (CP_157 C-3, C-4, D-2): on w's course and ship, party's
// bridge and rng. d = isqrt_long of the 32-bit wrapped sum of the squares of the ship's sys offset
// from route[0], / 1000; skill = the navigator's level, else the captain's / 2 when position 0 is
// filled, else 0; r = rand() x 100 / 8000h (Borland's quotient); error 50 for r below 6, 0 from
// 95, else r - (skill x 10 + 20 - d). Error above 40: each waypoint's sys_x, sys_y += 4 - r x 8 /
// 8000h, then the narrow cells (the quirk below); 21-40: the cells += 2000 - r x 4000 / 8000h;
// 1-20: += 800 - r x 1600 / 8000h; x before y, waypoint 0 before 1, each add 32-bit wrapping.
// Draws: 1, 5 or 9.
// Original: SF3 course_apply_nav_error (OVL11:0891)
void course_apply_nav_error(World *w, PARTY *party, BorlandRand *rng)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    SPACE_POS *route = d->route;
    uint32_t dx = (uint32_t)d->ship_obj.pos.sys_x - (uint32_t)route[0].sys_x;
    uint32_t dy = (uint32_t)d->ship_obj.pos.sys_y - (uint32_t)route[0].sys_y;
    uint32_t sum = dy * dy + dx * dx;
    int16_t dist = (int16_t)(isqrt_long(sum) / DIST_UNIT);
    int16_t skill = 0;
    if (party->crew_positions[POS_NAVIGATOR] != 0) {
        skill = party->position_level[POS_NAVIGATOR];
    } else if (party->crew_positions[POS_CAPTAIN] != 0) {
        skill = (int16_t)(party->position_level[POS_CAPTAIN] >> 1);
    }
    int16_t r = NAV_ROLL(NAV_PERCENT);
    int16_t error = 0;
    if (r < ROLL_LUCKY) {
        error = ERROR_LUCKY;
    } else if (r < ROLL_SURE) {
        error = (int16_t)(r - (skill * SKILL_STEP + SKILL_BASE - dist));
    }
    if (error <= 0) {
        return;
    }
    if (error > BAND_SYS) {
        int16_t i = 0;
        for (i = 0; i < COURSE_WAYPOINTS; i++) {
            route[i].sys_x = nav_add(route[i].sys_x, (int16_t)(SYS_HALF - NAV_ROLL(SYS_SPREAD)));
            route[i].sys_y = nav_add(route[i].sys_y, (int16_t)(SYS_HALF - NAV_ROLL(SYS_SPREAD)));
        }
        // GD:RL-1: the original's loop counter is the error's register (SI), so the error now
        // reads 2 and the cells take the narrow band, not the wide one the docs give (CP_157 C-6).
        error = i;
    }
    if (error > BAND_WIDE) {
        for (int i = 0; i < COURSE_WAYPOINTS; i++) {
            route[i].cell_x =
                nav_add(route[i].cell_x, (int16_t)(WIDE_HALF - NAV_ROLL(WIDE_SPREAD)));
            route[i].cell_y =
                nav_add(route[i].cell_y, (int16_t)(WIDE_HALF - NAV_ROLL(WIDE_SPREAD)));
        }
        return;
    }
    for (int i = 0; i < COURSE_WAYPOINTS; i++) {
        route[i].cell_x =
            nav_add(route[i].cell_x, (int16_t)(NARROW_HALF - NAV_ROLL(NARROW_SPREAD)));
        route[i].cell_y =
            nav_add(route[i].cell_y, (int16_t)(NARROW_HALF - NAV_ROLL(NARROW_SPREAD)));
    }
}

// [DR-1.0.1 #157] The setters' common course (CP_157 C-1, C-2, D-3): one leg from waypoint 0, the
// name, both waypoints the target's position, then the error on w, party and rng (AD-6's pass-on).
static void course_set(World *w, PARTY *party, BorlandRand *rng, const SPACE_POS *pos,
                       const char *name)
{
    WorldDgroup *d = &w->dgroup;
    d->route_legs = 1;
    d->route_leg = 0;
    nav_name_copy(d->destination_name, name);
    for (int i = 0; i < COURSE_WAYPOINTS; i++) {
        d->route[i] = *pos;
    }
    course_apply_nav_error(w, party, rng);
}

// [DR-1.0.1 #157] The selection -1: no course, the destination "None", nothing else written.
static void course_clear(World *w)
{
    w->dgroup.route_legs = 0;
    nav_name_copy(w->dgroup.destination_name, str_nav_none);
}

// [DR-1.0.1 #157] TA-1.0.1.6 §4.6, §4.7 (CP_157 C-1, C-5, D-3): s's nav_poi -1 clears w's course;
// else the course to that point (not tested for being found) with the navigation error. GD:RL-4
// (AD-8): a point outside -1..14, which the map never selects and the original read past the 15,
// is FATAL_PORT before any write.
// Original: SF3 course_set_to_poi (OVL10:039F)
void course_set_to_poi(World *w, PARTY *party, Sf3SceneState *s, BorlandRand *rng)
{
    SJ_TRACE_FN();
    int8_t poi = s->nav_poi;
    if (poi == COURSE_NONE) {
        course_clear(w);
        return;
    }
    if (poi < 0 || poi >= COURSE_POIS) {
        proc_fatal(FATAL_PORT, 0, "course_set_to_poi");
    }
    const MAP_POI *p = &w->game.pois[poi];
    course_set(w, party, rng, &p->pos, p->name);
}

// [DR-1.0.1 #157] TA-1.0.1.6 §4.6, §4.7 (CP_157 C-2, C-5, D-3): as course_set_to_poi with s's
// nav_planet and w's 8 planets; FATAL_PORT for a planet outside -1..7.
// Original: SF3 course_set_to_planet (OVL10:051D)
void course_set_to_planet(World *w, PARTY *party, Sf3SceneState *s, BorlandRand *rng)
{
    SJ_TRACE_FN();
    int8_t planet = s->nav_planet;
    if (planet == COURSE_NONE) {
        course_clear(w);
        return;
    }
    if (planet < 0 || planet >= COURSE_PLANETS) {
        proc_fatal(FATAL_PORT, 0, "course_set_to_planet");
    }
    const PLANET *p = &w->dgroup.planets[planet];
    course_set(w, party, rng, &p->pos, p->name);
}

// [DR-1.0.1 #167] Story stage 5's constants (CP_167 C-2, C-3): the captain's 16 items, the
// sceptre's id and the result, the block's error code, the briefing, the raid's point and the last
// slot the walk falls back to.
enum {
    SCEPTRE_ITEMS = 16,
    SCEPTRE_ID = 0x7D,
    SCEPTRE_FOUND = 7,
    ERROR_SCEPTRE_BLOCK = 0x3B,
    STAGE5_BRIEFING = 5,
    RAID_SYS_X = 411,
    RAID_SYS_Y = 277,
    RAID_SLOT_LAST = COURSE_POIS - 1
};
_Static_assert(sizeof str_neogi_raid == 11, "NEOGI RAID and its NUL");

// [DR-1.0.1 #167] The 16-bit wrap of the original's INC (CODE_GUIDELINE; as sf3_menus.c's).
static int16_t nav_s16(uint16_t v) { return v < 0x8000u ? (int16_t)v : (int16_t)(v - 0x10000L); }

// [DR-1.0.1 #167] TA-1.0.1.6 §4.6 (CP_167 C-2, D-2): the captain's (record 0's) 16 items read into
// a block; 7 when one's id is 7Dh (the docs' quirk: 7, not 1), else 0. error_exit(3Bh) without the
// block.
// Original: SF3 captain_has_sceptre (OVL10:0000)
int16_t captain_has_sceptre(void)
{
    SJ_TRACE_FN();
    ITEM *items = mem_alloc(str_view_itm_mn, (uint32_t)(SCEPTRE_ITEMS * sizeof(ITEM)));
    if (items == NULL) {
        error_exit(ERROR_SCEPTRE_BLOCK);
    }
    crew_items_read(items, 0);
    int16_t result = 0;
    for (int i = 0; i < SCEPTRE_ITEMS; i++) {
        if (items[i].id == SCEPTRE_ID) {
            result = SCEPTRE_FOUND;
            break;
        }
    }
    mem_free(items, NULL);
    return result;
}

// [DR-1.0.1 #167] TA-1.0.1.6 §4.7 (CP_167 C-3, C-4, D-3): without the sceptre story_count 1 around
// encounter_start, then 0; with it the stage + 1 (16-bit), briefing 5, and the first slot whose
// sys_x or sys_y is 0 (each 32-bit), or slot 14 when all 15 are used (GD:RL-1, GD §13: the 15th
// point overwritten), becomes the raid at sys (411, 277), cells and x, y 0, named "NEOGI RAID" (its
// 11 bytes; the name's rest kept). Both end story_arg 0. GD:RL-4 (C-4): the index is tested before
// a point's words, where the original read a 16th record's; the result is the same.
// Original: SF3 story_stage5_arrive (OVL10:0084)
void story_stage5_arrive(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    if (captain_has_sceptre() == 0) {
        d->story_count = 1;
        encounter_start();
        d->story_count = 0;
    } else {
        d->story_stage = nav_s16((uint16_t)((uint16_t)d->story_stage + 1u));
        briefing_show(STAGE5_BRIEFING);
        int i = 0;
        while (i < COURSE_POIS && g_world.game.pois[i].pos.sys_x != 0 &&
               g_world.game.pois[i].pos.sys_y != 0) {
            i++;
        }
        if (i == COURSE_POIS) {
            i = RAID_SLOT_LAST;
        }
        MAP_POI *p = &g_world.game.pois[i];
        p->pos.sys_x = RAID_SYS_X;
        p->pos.sys_y = RAID_SYS_Y;
        p->pos.cell_x = 0;
        p->pos.cell_y = 0;
        p->pos.x = 0;
        p->pos.y = 0;
        memcpy(p->name, str_neogi_raid, sizeof str_neogi_raid);
    }
    d->story_arg = 0;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
