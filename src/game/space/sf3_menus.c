// [DR-1.0.1 #165] game/space: the panel's menus and the orbit (TA-1.0.1.6 §4.1, §4.2, §4.3, §4.6,
// AD-1, AD-8; GD-1.0.1 RL-1, RL-4; IP-1.0.1.6 §1; coding plan CP_165 D-1 to D-4): sysmenu_run,
// planet_orbit_menu and the rule function planet_images_free, with the strings and tables only they
// read (TA-1.0.1.6 §4.2). SJ_decomp src/sf3/OVL37.c, OVL00.c and SF3's disassembly (linear
// 79643-799B3, 4C994-4C9E7, 4CA10-4CEB7); docs/game/sf3-crew.md "The button panels",
// docs/game/sf3-encounters.md "In orbit: planet_orbit_menu".
// [DR-1.0.1 #247] port_slot_index with g_orbit_port_numbers (IP-1.0.1.8 T-6.1; CP_247 D-2):
// OVL00.c, SF3's disassembly 4C9E8-4CA0F.
// [DR-1.0.1 #265] planet_orbit_menu's esc_result, the DI it holds, carried into port_screen
// (TA-1.0.1.9 §4.1, AD-5; CP_265 D-7): SF3's disassembly 19D6F-19DA4, 4CA10-4CEB7.
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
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

// The strings, each under its original name with its DGROUP offset (CP_165 C-6): the three are
// their only readers (str_air_replenished_fmt's other user, CODE_2BDC, has no counterpart).
SPACE_STRING(str_air_replenished_fmt, 64,
             "%s, AIR REPLENISHED. WE HAVE ENOUGH FOR %d MONTHS, AND %d DAYS."); /* 1152 */
SPACE_STRING(str_dock_btn_fmt, 7, "dock%d");                                     /* 1134 */
SPACE_STRING(str_log_docked_fmt, 16, ": DOCKED AT %s.");                         /* 11A9 */
SPACE_STRING(str_no_helm, 23, "YOUR SHIP HAS NO HELM!");                         /* 1192 */
SPACE_STRING(str_no_navigate_docked, 30, "MAY NOT NAVIGATE WHEN DOCKED.");       /* 4C9F */
SPACE_STRING(str_no_save_docked, 31, "MAY NOT SAVE/LOAD WHEN DOCKED.");          /* 4C80 */
SPACE_STRING(str_no_ship, 23, "YOU DON'T HAVE A SHIP!");                         /* 113B */
SPACE_STRING(str_now_orbiting_fmt, 21, "%s, now orbiting %s.");                  /* 111F */
SPACE_STRING(str_panel_citadel, 8, "citadel");                                   /* 4CBD */
SPACE_STRING(str_panel_shp_msh_fmt, 9, "shp%ds%d");                              /* 4CC5 */

// The orbit's tables, from space_internal.h (CP_165 C-6): each planet's first port number and its
// number of ports, the first buttons of its DOCK<n>.BTN.
static const uint8_t g_planet_first_port[8] = {0xA,  0x14, 0x1E, 0x28,
                                               0x32, 0x3C, 0x46, 0x50}; /* 1075 */
_Static_assert(sizeof g_planet_first_port / sizeof g_planet_first_port[0] == 8, "1075");
static const uint8_t g_planet_port_count[8] = {1, 2, 1, 0, 0, 1, 1, 0}; /* 107D */
_Static_assert(sizeof g_planet_port_count / sizeof g_planet_port_count[0] == 8, "107D");
// [DR-1.0.1 #247] The six orbit ports' numbers, by slot (TA-1.0.1.8 §4.2; CP_247 D-2, F-6).
static const uint8_t g_orbit_port_numbers[6] = {10, 20, 21, 30, 60, 70}; /* 106F */
_Static_assert(sizeof g_orbit_port_numbers / sizeof g_orbit_port_numbers[0] == 6, "106F");

// The constants (CP_165 C-1 to C-3, D-1): the view's and the op area's rectangles, the save
// buffers' bytes as wildspace_screen_init allocates them, the 9 enemy images, the 10 officers, the
// year's 365 days, the panel's buttons 1-5 and the loop's 6, the colours of the boxes and the
// lines, the text window's last line on a port, the orbit's group, ESC and the right release, the
// songs, the citadel's picture, the month's 30 days, the error codes, the flush's ticks and its
// threshold, the 8 planets, the captain's and a planet's name bytes.
enum {
    VIEW_X1 = 8,
    VIEW_Y1 = 7,
    VIEW_X2 = 0xA7,
    VIEW_Y2 = 0x8E,
    OP_X1 = 0xAB,
    OP_Y1 = 4,
    OP_X2 = 0x13F,
    OP_Y2 = 0x92,
    SAVE_SF_BYTES = 24000,
    SAVE_OP_BYTES = 22000,
    ENEMY_IMAGES = 9,
    OFFICERS = 10,
    YEAR_DAYS = 365,
    BTN_DISK = 1,
    BTN_SHIP = 2,
    BTN_CREW = 3,
    BTN_NAV = 4,
    BTN_PREFS = 5,
    PANEL_BUTTONS = 5,
    BTN_END = 6,
    COLOR_BOX = 0x20,
    COLOR_LINE = 0x14,
    TEXTWIN_PORT_LINE = 6,
    GROUP_ORBIT = 100,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4,
    K_REPLENISH = 0,
    K_LEAVE = 1,
    K_PORT = 2,
    SONG_PORT = 4,
    SONG_TRAVEL = 1,
    PICTURE_CITADEL = 'b',
    MONTH_DAYS = 30,
    SHIP_NONE = 0xFF,
    ERROR_CITADEL = 0xFD,
    ERROR_SHP = 0x105,
    ERROR_DOCK = 0x1F7,
    FLUSH_TICKS = 3,
    FLUSH_DAC = 4,
    ORBIT_PLANETS = 8,
    // [DR-1.0.1 #265] The DI wildspace_view_frame's 30-step dust loop leaves (SF3 19D6F-19D86),
    // planet_orbit_menu's on entry (CP_265 D-7).
    ORBIT_ESC_ENTRY = 30,
    CAPTAIN_NAME = sizeof g_party.crew[0].name,
    PLANET_NAME = sizeof g_world.dgroup.planets[0].name
};
_Static_assert(sizeof g_sf3.enemy_ship_images / sizeof g_sf3.enemy_ship_images[0] == ENEMY_IMAGES,
               "6A8E");
_Static_assert(sizeof g_sf3.planet_images / sizeof g_sf3.planet_images[0] == ORBIT_PLANETS, "6A6E");
_Static_assert(sizeof g_world.dgroup.planets / sizeof g_world.dgroup.planets[0] == ORBIT_PLANETS,
               "6BCE");
_Static_assert(sizeof g_party.crew / sizeof g_party.crew[0] == OFFICERS, "crew");
_Static_assert(sizeof g_world.game.crew_hp / sizeof g_world.game.crew_hp[0] > OFFICERS, "+1F2");
_Static_assert((VIEW_X2 - VIEW_X1 + 1) * (VIEW_Y2 - VIEW_Y1 + 1) <= SAVE_SF_BYTES, "view");
_Static_assert((OP_X2 - OP_X1 + 1) * (OP_Y2 - OP_Y1 + 1) <= SAVE_OP_BYTES, "op area");

// A 16-bit word as the original's signed int, without an implementation-defined conversion.
static int16_t menus_s16(uint16_t v) { return v < 0x8000u ? (int16_t)v : (int16_t)(v - 0x10000L); }

// The enemy's nine images: each loaded one freed, its pointer cleared (CP_165 C-5).
static void menus_free_enemy_images(void)
{
    for (int i = 0; i < ENEMY_IMAGES; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
            g_sf3.enemy_ship_images[i] = NULL;
        }
    }
}

// A layer over the caller's buffer of bytes (draw.h's port-only size), saved from the rectangle.
static void menus_layer_save(GFX_LAYER *layer, uint8_t *pixels, uint32_t bytes, int16_t x1,
                             int16_t y1, int16_t x2, int16_t y2)
{
    memset(layer, 0, sizeof *layer);
    layer->pixels = pixels;
    layer->size = bytes;
    gfx_layer_save(x1, y1, x2, y2, layer);
}

// The crew menu's heal days (CP_165 C-1): the officers' hit points into crew_hp[0..9], the days
// added to the day in 16 bits, CALENDAR_MINUTE (in place of the original's air_daily_update:
// TA-1.0.1.6 §4.3), past 365 (signed) the year carried; the heal days 0.
static void menus_heal_days(void)
{
    WorldDgroup *d = &g_world.dgroup;
    for (int i = 0; i < OFFICERS; i++) {
        g_world.game.crew_hp[i] = g_party.crew[i].hp;
    }
    d->day = menus_s16((uint16_t)((uint16_t)d->day + (uint16_t)g_heal_days));
    tick_calendar_run(CALENDAR_MINUTE);
    if (d->day > YEAR_DAYS) {
        d->year = menus_s16((uint16_t)((uint16_t)d->year + 1u));
        d->day = menus_s16((uint16_t)((uint16_t)d->day - YEAR_DAYS));
    }
    g_heal_days = 0;
}

// One pass of the panel's menus (CP_165 C-1): button 1-5 (button - 1 unsigned below 5) runs its
// menu, the docked refusals with the box; another value runs nothing. Returns the next button.
static int16_t menus_run_button(int16_t button)
{
    const WorldDgroup *d = &g_world.dgroup;
    if ((uint16_t)((uint16_t)button - 1u) >= PANEL_BUTTONS) {
        return button;
    }
    switch (button) {
    case BTN_DISK:
        if (d->docking == 0) {
            return disk_menu();
        }
        gui_message_box(str_no_save_docked, COLOR_BOX, 0, 0);
        return 0;
    case BTN_SHIP:
        return ship_menu();
    case BTN_CREW:
        button = crew_menu();
        if (g_heal_days != 0) {
            menus_heal_days();
        }
        return button;
    case BTN_NAV:
        if (d->docking == 0) {
            return nav_menu();
        }
        gui_message_box(str_no_navigate_docked, COLOR_BOX, 0, 0);
        return 0;
    case BTN_PREFS:
    default:
        return prefs_screen();
    }
}

// The enemy's views reloaded in combat (CP_165 C-1): the citadel's picture 'b' into [0], else
// shp<picture>s<0-8> into [0]-[8]; a NULL is the original's error exit.
static void menus_reload_enemy_images(void)
{
    uint8_t picture = g_world.game.enemy.picture;
    if (picture == PICTURE_CITADEL) {
        g_sf3.enemy_ship_images[0] = msh_load(str_panel_citadel);
        if (g_sf3.enemy_ship_images[0] == NULL) {
            error_exit(ERROR_CITADEL);
        }
        return;
    }
    for (int i = 0; i < ENEMY_IMAGES; i++) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_panel_shp_msh_fmt, (int)picture, i);
        g_sf3.enemy_ship_images[i] = msh_load(g_sprintf_buf);
        if (g_sf3.enemy_ship_images[i] == NULL) {
            error_exit(ERROR_SHP);
        }
    }
}

// TA-1.0.1.6 §4.3, §4.6 (CP_165 C-1, C-4, C-5, D-2): not docking, the enemy's images freed; the
// panel's chain kept in panel_saved_chain and unchained; the view (8, 7)-(A7h, 8Eh) saved into
// g_save_buffer and the op area (ABh, 4)-(13Fh, 92h) into save_op_buffer, each through a layer of
// the buffer's bytes; the panel redrawn, the dispatcher reset; the buttons' menus while each
// returns another button below 6 (a button below 0 loops for ever, as the original's: no caller
// passes one); then the chain back and drawn, the op area restored and marked, the view restored,
// the animations, saving 1; in combat not docking the enemy's views reloaded; a DAC parameter of
// 4 or more (unsigned; lib_init's 3 makes it dead) waits 3 BIOS ticks and flushes, twice. GD:RL-4
// (AD-8): no panel, where the original read and wrote through NULL, is FATAL_PORT after the
// entry's frees; a NULL save buffer, where it wrote through 0000:0000, FATAL_PORT before its save;
// the shipped game reaches none. The port clears each enemy image it frees (C-5).
// Original: SF3 sysmenu_run (OVL37:0143)
void sysmenu_run(int16_t button)
{
    SJ_TRACE_FN();
    if (g_world.dgroup.docking == 0) {
        menus_free_enemy_images();
    }
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "sysmenu_run");
    }
    g_sf3.panel_saved_chain = g_panel_last_button->next;
    g_panel_last_button->next = NULL;
    screen_update_begin();
    if (g_save_buffer == NULL) {
        proc_fatal(FATAL_PORT, 0, "sysmenu_run");
    }
    GFX_LAYER view;
    menus_layer_save(&view, g_save_buffer, SAVE_SF_BYTES, VIEW_X1, VIEW_Y1, VIEW_X2, VIEW_Y2);
    if (g_sf3.save_op_buffer == NULL) {
        proc_fatal(FATAL_PORT, 0, "sysmenu_run");
    }
    GFX_LAYER op;
    menus_layer_save(&op, g_sf3.save_op_buffer, SAVE_OP_BYTES, OP_X1, OP_Y1, OP_X2, OP_Y2);
    button_panel_redraw();
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    do {
        button = menus_run_button(button);
        if (button == 0) {
            break;
        }
        button_panel_redraw();
        gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    } while (button < BTN_END);
    mouse_cursor_erase();
    g_panel_last_button->next = g_sf3.panel_saved_chain;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    button_panel_redraw();
    if (g_sf3.panel_saved_chain != NULL) {
        gui_redraw_buttons(g_sf3.panel_saved_chain);
    }
    gfx_layer_restore(&op);
    RECT r = {OP_X1, OP_Y1, OP_X2, OP_Y2};
    drawbuf_mark_dirty(&r);
    gfx_layer_restore(&view);
    gui_start_anims(g_screen_buttons);
    g_drawbuf_erase_enabled = 1;
    if (g_world.dgroup.combat_state == 1 && g_world.dgroup.docking == 0) {
        menus_free_enemy_images();
        menus_reload_enemy_images();
    }
    if ((uint16_t)g_video_dac_param >= FLUSH_DAC) {
        timer_wait_bios_ticks(FLUSH_TICKS);
        input_flush();
        timer_wait_bios_ticks(FLUSH_TICKS);
        input_flush();
    }
}

// The orbit's air line (CP_165 C-2): months = air / 30 and days = air - months x 30, signed
// 16-bit, the captain's name copied NUL-ended (CP_152 D-5), in 14h. [DR-1.0.1 #265] Returns months,
// the DI the original sets there (4CC37, 4CDCC: air / 30, cwd; idiv) (CP_265 D-7).
static int16_t orbit_air_line(void)
{
    char captain[CAPTAIN_NAME + 1];
    memcpy(captain, g_party.crew[0].name, CAPTAIN_NAME);
    captain[CAPTAIN_NAME] = '\0';
    int16_t air = g_world.game.ship.air;
    int16_t months = (int16_t)(air / MONTH_DAYS);
    int16_t days = menus_s16((uint16_t)((uint16_t)air - (uint16_t)(months * MONTH_DAYS)));
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_air_replenished_fmt, captain, (int)months,
             (int)days);
    textwin_print(g_sprintf_buf, COLOR_LINE);
    return months;
}

// A refusal: the box in 20h, then the dispatcher reset.
static void orbit_refuse(const char *text)
{
    gui_message_box(text, COLOR_BOX, 0, 0);
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
}

// [DR-1.0.1 #247] port's slot in g_orbit_port_numbers, 0 when absent (CP_247 F-3; TA-1.0.1.8
// §4.3): the original's byte compare, so port's byte is compared unsigned. No draw, no global.
// Original: SF3 port_slot_index (OVL00:0718)
uint8_t port_slot_index(int8_t port)
{
    SJ_TRACE_FN();
    uint8_t byte = (uint8_t)(port < 0 ? port + 0x100 : port);
    for (uint8_t i = 0; i < sizeof g_orbit_port_numbers; i++) {
        if (g_orbit_port_numbers[i] == byte) {
            return i;
        }
    }
    return 0;
}

// A port of the planet (CP_165 C-2, C-7): the music stopped when on, song 4, the text window
// cleared to line 6, the panel redrawn, the log's entry ": DOCKED AT <planet>.", the button and
// the slot, port_screen(first + n), the music stopped when on, song 1, the entry ended, DOCK
// chained, reset and drawn again, then the air refilled with its line (no ship test).
// [DR-1.0.1 #265] port_screen gets the orbit's esc_result (4CD6A pushes the port alone: DI crosses
// the call); returns the refill's months, the DI after it (4CDCC) (CP_265 D-7).
static int16_t orbit_port(GADGET *dock, int16_t id, int16_t planet, const char *name,
                          int16_t esc_result)
{
    WorldDgroup *d = &g_world.dgroup;
    if (g_prefs.music != 0) {
        mel_music_stop();
    }
    d->travel_song = SONG_PORT;
    textwin_print(NULL, TEXTWIN_PORT_LINE);
    button_panel_redraw();
    // [DR-1.0.1 #219]
    caplog_entry_begin(&g_world);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_log_docked_fmt, name);
    caplog_append(g_sprintf_buf);
    uint16_t n = (uint16_t)((uint16_t)id - (uint16_t)dock->id);
    uint16_t port = (uint16_t)(g_planet_first_port[planet] + n);
    d->dock_port_button = (uint8_t)(n & 0xFFu);
    uint8_t low = (uint8_t)(port & 0xFFu);
    d->dock_port_slot = port_slot_index((int8_t)(low < 0x80u ? low : low - 0x100));
    port_screen(menus_s16(port), esc_result); // [DR-1.0.1 #265]
    if (g_prefs.music != 0) {
        mel_music_stop();
    }
    d->travel_song = SONG_TRAVEL;
    // [DR-1.0.1 #219]
    caplog_entry_end(&g_world);
    g_panel_last_button->next = dock;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_redraw_buttons(dock);
    air_replenish(&g_world, &g_party);
    return orbit_air_line(); // [DR-1.0.1 #265]
}

// TA-1.0.1.6 §4.6 (CP_165 C-2, C-4, D-3): planet_images_free(0); "<captain>, now orbiting
// <planet>." in 14h (both names copied NUL-ended: CP_152 D-5); the palette copied; the panel's
// chain kept and the panel redrawn; DOCK<planet> loaded, drawn, chained and the dispatcher reset.
// Each frame until LEAVE ORBIT or quit_to_dos: ESC or a right release leaves (without the screen's
// update end); the dispatcher runs with an event's code or g_gui_state; a group-100 id gives k =
// id - the planet's port count - DOCK's first id (16-bit; below 0 a port: 2): 0 REPLENISH AIR (no
// ship: the box), 1 LEAVE ORBIT (no ship, no helm: the box), 2 the port; above 2 nothing (the
// quirk: a group-100 id two past LEAVE ORBIT would open port count + 2; no shipped file has one);
// any other group's id goes to sysmenu_run. Leaving: DOCK unchained and freed,
// planet_images_free(1), the panel redrawn, its chain back (no NULL test), reset and drawn, the
// briefing picture cleared, the palette back, saving 1. The event and result locals start zeroed.
// GD:RL-4 (AD-8): a planet outside 0-7 (unsigned), where the original read past the tables'
// copies and the 8 names, is FATAL_PORT after planet_images_free(0); no panel, where it read and
// wrote through NULL, FATAL_PORT after the palette's copy; the shipped game reaches neither.
// error_exit(1F7h) stays at its place (btn_load never returns NULL). [DR-1.0.1 #265] esc_result,
// the DI the original holds, is 30 from the entry and the air's months after REPLENISH AIR with a
// ship and after each port's refill; the refusals, k above 2, sysmenu_run and the exits leave it
// (TA-1.0.1.9 §4.1, AD-5; CP_265 C-5, D-7).
// Original: SF3 planet_orbit_menu (OVL00:0740)
void planet_orbit_menu(int16_t planet)
{
    SJ_TRACE_FN();
    planet_images_free(&g_world, &g_sf3, 0);
    if ((uint16_t)planet >= ORBIT_PLANETS) {
        proc_fatal(FATAL_PORT, 0, "planet_orbit_menu");
    }
    char captain[CAPTAIN_NAME + 1];
    memcpy(captain, g_party.crew[0].name, CAPTAIN_NAME);
    captain[CAPTAIN_NAME] = '\0';
    char name[PLANET_NAME + 1];
    memcpy(name, g_world.dgroup.planets[planet].name, PLANET_NAME);
    name[PLANET_NAME] = '\0';
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_now_orbiting_fmt, captain, name);
    textwin_print(g_sprintf_buf, COLOR_LINE);
    uint8_t palette[sizeof g_palette];
    memcpy(palette, g_palette, sizeof palette);
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "planet_orbit_menu");
    }
    GADGET *kept = g_panel_last_button->next;
    button_panel_redraw();
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_dock_btn_fmt, (int)planet);
    GADGET *dock = btn_load(g_sprintf_buf);
    if (dock == NULL) {
        error_exit(ERROR_DOCK);
    }
    gui_redraw_buttons(dock);
    g_panel_last_button->next = dock;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    const SHIP *ship = &g_world.game.ship;
    bool done = false;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t esc_result = ORBIT_ESC_ENTRY; // [DR-1.0.1 #265]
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
            code = ev.code;
            if (ev.code == KEY_ESC || ev.type == EV_RIGHT_RELEASE) {
                break;
            }
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_screen_buttons, &res, &ev, dock->id) != 0) {
            if (res.value == GROUP_ORBIT) {
                int16_t k = menus_s16((uint16_t)((uint16_t)res.id - g_planet_port_count[planet] -
                                                 (uint16_t)dock->id));
                if (k < 0) {
                    k = K_PORT;
                }
                switch (k) {
                case K_REPLENISH:
                    if (ship->type == SHIP_NONE) {
                        orbit_refuse(str_no_ship);
                    } else {
                        air_replenish(&g_world, &g_party);
                        esc_result = orbit_air_line(); // [DR-1.0.1 #265]
                    }
                    break;
                case K_LEAVE:
                    if (ship->type == SHIP_NONE) {
                        orbit_refuse(str_no_ship);
                    } else if (ship->helm == 0) {
                        orbit_refuse(str_no_helm);
                    } else {
                        done = true;
                    }
                    break;
                case K_PORT:
                    // [DR-1.0.1 #265]
                    esc_result = orbit_port(dock, res.id, planet, name, esc_result);
                    break;
                default:
                    break;
                }
            } else {
                sysmenu_run(res.id);
            }
        }
        screen_update_end();
    }
    g_panel_last_button->next = NULL;
    gui_controls_free(dock);
    planet_images_free(&g_world, &g_sf3, 1);
    button_panel_redraw();
    g_panel_last_button->next = kept;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_redraw_buttons(kept);
    briefing_clear_picture();
    memcpy(g_palette, palette, sizeof palette);
    video_set_palette(g_palette);
    g_drawbuf_erase_enabled = 1;
}

// TA-1.0.1.6 §4.6 (a rule function on w and s; CP_165 C-3, D-4): keep 0 frees each loaded one of
// s's planet images below w's planet_count (zero-extended, signed compare) and clears its pointer;
// any other keep, nothing. GD:RL-4 (AD-8): the walk reaching index 8 below planet_count, where the
// original read past the 8, is FATAL_PORT before the read; the shipped game's count is 8.
// Original: SF3 planet_images_free (OVL00:06C4)
void planet_images_free(World *w, Sf3SceneState *s, int16_t keep)
{
    SJ_TRACE_FN();
    if (keep != 0) {
        return;
    }
    for (int16_t i = 0; i < (int16_t)w->dgroup.planet_count; i++) {
        if (i >= ORBIT_PLANETS) {
            proc_fatal(FATAL_PORT, 0, "planet_images_free");
        }
        if (s->planet_images[i] != NULL) {
            mem_free_wrapper(s->planet_images[i], NULL);
            s->planet_images[i] = NULL;
        }
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
