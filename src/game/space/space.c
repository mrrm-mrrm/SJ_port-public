// [DR-1.0.1 #27] [DR-1.0.1 #37] [DR-1.0.1 #131] [DR-1.0.1 #142] [DR-1.0.1 #146] [DR-1.0.1 #219]
// Module game/space (TA-1.0.1 §3). #37 adds the stub entry that C6 replaces (TA-1.0.1.1 §4.8). #131
// adds SF3's scene state g_sf3 and space_reset (TA-1.0.1.5 §4.5, AD-1; coding plan CP_131 D-2).
// #142 gives space_reset C6's image (TA-1.0.1.6 §4.2; coding plan CP_142 D-4). #146 replaces the
// stub with SF3's entry, game_run, game_loop and the calendar's subscriptions (TA-1.0.1.6 §4.3,
// §4.4; coding plan CP_146 D-1). #219 adds C8's fields to space_reset's image
// (TA-1.0.1.8 §4.2; coding plan CP_219 D-4). [DR-1.0.1 #265] #265 names C9's port_ledger in that
// image, zero (TA-1.0.1.9 §4.2; coding plan CP_265 D-4).
#include "game/space/space.h"

#include "engine/proc/proc.h"
// [DR-1.0.1 #146]
#include "engine/draw/draw.h"
#include "engine/mem/mem.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stddef.h>
#include <stdint.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #131] [DR-1.0.1 #142] No initializer: app_dispatch runs the resets before every entry,
// the first included, so space_reset gives g_sf3 its image.
Sf3SceneState g_sf3;

// [DR-1.0.1 #131] [DR-1.0.1 #142] Port-only (CP_142 D-4): g_sf3 at the program image by
// assignment from a constant, as world_reset does; no trace (TA-1.0.1.6 §4.1). The six values are
// those src/sf3's initializers give the globals GLOBALS.tsv marks initialized; every other field
// is zero or NULL. [DR-1.0.1 #219] C8 adds enemy_turn_rate 1 (src/sf3/CODE_0BC5.c) and the
// port-only parley_mode -1 (TA-1.0.1.8 §4.2, AD-10; CP_219 D-4). [DR-1.0.1 #265] C9's port_ledger
// zero: GLOBALS.tsv no initializer (TA-1.0.1.9 §4.2; CP_265 D-4).
void space_reset(void)
{
    static const Sf3SceneState image = {.nav_planet = -1,
                                        .nav_poi = -1,
                                        .status_panel_redraw = 1,
                                        .nav_marker_color = 0x0F,
                                        .dust_outward = 1,
                                        .turn_rate = 1,
                                        .enemy_turn_rate = 1,
                                        .parley_mode = -1};
    g_sf3 = image;
}

// [DR-1.0.1 #146] The original's constants (CP_146 D-1): the video mode, the cursor's place, the
// error code of mou2.msh (unreachable: a required manifest name, CP_146 C-4) and combat_state's
// first boarding value.
enum { SF3_VIDEO_MODE = 3, SF3_CURSOR_X = 150, SF3_CURSOR_Y = 100, SF3_ERROR_MOU2 = 0x69 };
enum { SF3_COMBAT_BOARDING = 2 };

// [DR-1.0.1 #146] SF3 DGROUP 00DF: the cursor's name.
static const char str_mou2[] = "mou2";

// [DR-1.0.1 #146] Port-only (TA-1.0.1.6 §4.3, AD-4): each list's one subscriber, the original's
// update, so every run of a list is the original's call. No trace.
void space_calendar_init(void)
{
    tick_calendar_subscribe(CALENDAR_MINUTE, air_daily_update);
    tick_calendar_subscribe(CALENDAR_DAY, travel_day_update);
}

// [DR-1.0.1 #37] [DR-1.0.1 #146] TA-1.0.1.6 §4.4 (CP_146 C-1, D-1): the original's steps less
// harderr, the magic number and the overlay manager, with space_calendar_init right after
// lib_init; g_unpack_buf_size keeps its image, 14,000. The start mode comes from the dispatcher
// (TA-1.0.1.1 §4.8), not from argv. Returning is X2. Original: SF3 main (CODE_04D4:0009)
void sf3_main(int16_t start_mode)
{
    SJ_TRACE_FN();
    lib_init(SF3_VIDEO_MODE);
    space_calendar_init();
    video_load_mode();
    mouse_set_position(SF3_CURSOR_X, SF3_CURSOR_Y);
    brand_srand(&g_rand, (uint16_t)brand_time(NULL));
    g_sf3.mouse_cursor_image = msh_load(str_mou2);
    if (g_sf3.mouse_cursor_image == NULL) {
        error_exit(SF3_ERROR_MOU2);
    }
    mouse_set_cursor(g_sf3.mouse_cursor_image);
    g_sf3.start_mode = start_mode;
    game_run();
    mem_free_wrapper(g_sf3.mouse_cursor_image, NULL);
}

// [DR-1.0.1 #146] Original: SF3 game_run (CODE_04E5:5165)
void game_run(void)
{
    SJ_TRACE_FN();
    wildspace_screen_open();
    mouse_show();
    screen_update_end();
    game_loop();
}

// [DR-1.0.1 #146] The original's loop (CP_146 D-1, D-3): combat_state and fast_travel are the
// World's uint8_t, quit_to_dos and start_mode g_sf3's int16_t. Original: SF3 game_loop
// (CODE_04E5:510D)
void game_loop(void)
{
    SJ_TRACE_FN();
    for (;;) {
        mouse_cursor_erase();
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        if (g_sf3.quit_to_dos != 0) {
            break;
        }
        if (g_world.dgroup.combat_state < SF3_COMBAT_BOARDING) {
            if (g_world.dgroup.fast_travel == 0) {
                wildspace_view_frame();
            } else {
                travel_skip_to_destination();
            }
        } else {
            board_enemy_ship();
        }
        if (g_sf3.start_mode != 0) {
            apply_start_mode();
            g_sf3.start_mode = 0;
        }
    }
}
