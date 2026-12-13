// [DR-1.0.1 #151] game/space: the tick (TA-1.0.1.6 §4.1, §4.2, §4.6, §12 seam 3, AD-1, AD-6, AD-8;
// GD-1.0.1 RL-1, RL-4, RL-8; IP-1.0.1.6 §1; coding plan CP_151 D-1 to D-3): wildspace_tick, the
// wildspace screen's TICK_HANDLER, with the two strings only it reads (TA-1.0.1.6 §4.2). SJ_decomp
// src/sf3/CODE_04E5.c; docs/game/sf3-travel.md "Timing", "The tick: wildspace_tick", "Quirks";
// docs/platform/input.md "Event types"; docs/platform/gui.md (the button record's group);
// docs/game/sf3-crew.md (the panels' ids); docs/game/sf3-ports.md, sf3-navigation.md and
// sf3-outcomes.md (the story places).
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/input/input.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "game/shared/shared.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// The strings, each under its original name with its DGROUP offset (TA-1.0.1.6 §4.2; CP_151 D-1).
SPACE_STRING(str_fire_extinguished, 19, "FIRE EXTINGUISHED."); /* 0220 */
SPACE_STRING(str_none_route, 5, "None");                       /* 0248 */

// The step: every 6th 10-ms tick (sf3-travel.md "Timing"); the music's songs 1-5, 6 wrapping to 1;
// the colour of the step's lines.
enum { TICK_STEP_PERIOD = 6, SONG_FIRST = 1, SONG_WRAP = 6, TICK_TEXT_COLOR = 7 };

// input.md "Event types": a left press, a key, the arrow directions (8/9 turn, 10/11 speed, 12/13
// release); the four arrow keys' codes (negated scan codes), which stay with the helm; the rate an
// arrow event sets.
enum {
    EV_LEFT_PRESS = 3,
    EV_KEY = 6,
    EV_TURN_LEFT = 8,
    EV_TURN_RIGHT = 9,
    EV_FASTER = 10,
    EV_SLOWER = 11,
    EV_TURN_STOP = 12,
    EV_SPEED_STOP = 13,
    KEY_LEFT = -0x4B,
    KEY_RIGHT = -0x4D,
    KEY_UP = -0x48,
    KEY_DOWN = -0x50,
    INPUT_RATE = 3
};

// input.md "g_gui_state": bit 1, a control holds the mouse; gui.md: the button's group (record
// +0Ah) of the combat panel; sf3-crew.md: the helm buttons, as their difference from the first id
// (COMBAT.BTN 18h, 1Dh-1Fh; NSPACE.BTN 15h, 17h-19h).
enum {
    GUI_STATE_HOLD = 2,
    BUTTON_TYPE = 1,
    GROUP_COMBAT = 0x62,
    COMBAT_HELM_FIRST = 0x18,
    COMBAT_FASTER = 0,
    COMBAT_LEFT = 5,
    COMBAT_SLOWER = 6,
    COMBAT_RIGHT = 7,
    NSPACE_HELM_FIRST = 0x15,
    NSPACE_FASTER = 0,
    NSPACE_LEFT = 2,
    NSPACE_SLOWER = 3,
    NSPACE_RIGHT = 4
};

// sf3-travel.md step 6: the fire every 10 game seconds; the air's qualities (sf3-combat.md "Air").
enum { FIRE_PERIOD = 10, SECONDS_PER_MINUTE = 60 };
enum { AIR_GOOD = 0, AIR_FOULED = 1, AIR_DEADLY = 2, AIR_NONE = 3 };

// Combat and the story (sf3-travel.md steps 8, 9, 11; sf3-encounters.md): in combat; the hail's
// stage and tactic; the wreck's view position; the kind of enemy that keeps stage 3's encounter
// away; the docking test's divisor (ship_at_planet(planet, 2, 0)).
enum {
    COMBAT_ON = 1,
    STAGE_HAIL = 6,
    TACTIC_HAILING = 6,
    WRECK_X = 0x58,
    WRECK_Y = 0x4B,
    ENEMY_KIND_NO_ENCOUNTER = 6,
    DOCK_DIVISOR = 2
};

// sf3-travel.md step 11: the route's two waypoints; a waypoint reached within 16 cell units; the
// distance the first leg's arrival leaves for the course; the spawn chance at normal speed.
enum { ROUTE_WAYPOINTS = 2, CELL_RANGE = 16, COURSE_LAST_DIST = -100, SPAWN_CHANCE = 5 };

// The story places on arrival, exact system squares: stage 3 the DWARVEN CITADEL and stage 5 the
// NEOGI MEETING (sf3-ports.md "SEEK AUDIENCE WITH GOVERNOR"), stage 6 and 7 the outcomes' places
// (sf3-navigation.md, sf3-outcomes.md).
enum {
    STAGE_3 = 3,
    PLACE_3_X = 10745,
    PLACE_3_Y = -2456,
    STAGE_5 = 5,
    PLACE_5_X = 312,
    PLACE_5_Y = 10617,
    STAGE_6 = 6,
    PLACE_6_X = 411,
    PLACE_6_Y = 277,
    STAGE_7 = 7,
    PLACE_7_X = -4834,
    PLACE_7_Y = -7925
};

// The 8-, 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_clock.c's).
static int8_t tick_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

static int16_t tick_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t tick_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// Within the cell range: Borland's labs of the 32-bit difference below 16, where labs(-2^31) stays
// negative and passes (GD:RL-1; C's labs(LONG_MIN) is undefined).
static bool tick_cell_near(int32_t a, int32_t b)
{
    int32_t diff = tick_s32((uint32_t)a - (uint32_t)b);
    return diff == INT32_MIN || (diff > -CELL_RANGE && diff < CELL_RANGE);
}

// The planets' orbits: each planet's due steps advanced (the byte planet_count as a count).
static void tick_orbits(const WorldDgroup *d)
{
    for (int16_t i = 0; i < (int16_t)d->planet_count; i++) {
        int16_t steps = planet_orbit_steps_due(&g_world, i);
        if (steps != 0) {
            planet_orbit_advance(&g_world, i, steps);
        }
    }
}

// The panel's helm button that holds the mouse acts at once (CP_151 C-3). GD:RL-4 (AD-8; CP_151
// C-7): no active control, or one that is not a button with its record, is FATAL_PORT where the
// original read the record's word at +0Ah; the shipped game never holds the mouse so.
static void tick_helm_button(void)
{
    const GADGET *g = g_gui_active;
    if (g == NULL || g->type != BUTTON_TYPE || g->data == NULL) {
        proc_fatal(FATAL_PORT, 0, "wildspace_tick");
    }
    uint16_t id = (uint16_t)g->id;
    if (((const GUI_BUTTON *)g->data)->group == GROUP_COMBAT) {
        switch ((uint16_t)(id - COMBAT_HELM_FIRST)) {
        case COMBAT_FASTER:
            // [DR-1.0.1 #219]
            helm_faster(&g_world, &g_party, &g_rand);
            break;
        case COMBAT_LEFT:
            helm_turn_left();
            break;
        case COMBAT_SLOWER:
            helm_slower();
            break;
        case COMBAT_RIGHT:
            helm_turn_right();
            break;
        default:
            break;
        }
        return;
    }
    switch ((uint16_t)(id - NSPACE_HELM_FIRST)) {
    case NSPACE_FASTER:
        // [DR-1.0.1 #219]
        helm_faster(&g_world, &g_party, &g_rand);
        break;
    case NSPACE_LEFT:
        helm_turn_left();
        break;
    case NSPACE_SLOWER:
        helm_slower();
        break;
    case NSPACE_RIGHT:
        helm_turn_right();
        break;
    default:
        break;
    }
}

// Step 3's input (CP_151 C-3): true when the event goes to the GUI, which ends the step.
static bool tick_input(WorldDgroup *d)
{
    if (input_get(&d->wild_event) == 0 && g_gui_state == 0) {
        return false;
    }
    if ((g_gui_state & GUI_STATE_HOLD) != 0) {
        tick_helm_button();
        g_timer_ticked = 1;
        return false;
    }
    int16_t type = d->wild_event.type;
    int16_t code = d->wild_event.code;
    bool arrow = code == KEY_LEFT || code == KEY_RIGHT || code == KEY_UP || code == KEY_DOWN;
    if ((type == EV_KEY && !arrow) || type == EV_LEFT_PRESS) {
        d->gui_event_pending = 1;
        g_timer_ticked = 1;
        return true;
    }
    if (type == EV_TURN_LEFT) {
        d->turn_input = -INPUT_RATE;
    } else if (type == EV_TURN_RIGHT) {
        d->turn_input = INPUT_RATE;
    } else if (type == EV_TURN_STOP) {
        d->turn_input = 0;
    }
    if (type == EV_FASTER) {
        d->speed_input = -INPUT_RATE;
    } else if (type == EV_SLOWER) {
        d->speed_input = INPUT_RATE;
    } else if (type == EV_SPEED_STOP) {
        d->speed_input = 0;
    }
    g_timer_ticked = 1;
    return false;
}

// Step 4's helm (CP_151 C-4): the inputs, then the ram order's turn or, with no input acting and
// no control holding the mouse, helm_idle.
static void tick_helm(const WorldDgroup *d)
{
    bool idle = true;
    if (d->turn_input > 0) {
        idle = false;
        helm_turn_right();
    } else if (d->turn_input < 0) {
        idle = false;
        helm_turn_left();
    }
    if (d->speed_input < 0) {
        // [DR-1.0.1 #219]
        helm_faster(&g_world, &g_party, &g_rand);
        idle = false;
    } else if (d->speed_input > 0) {
        helm_slower();
        idle = false;
    }
    if (g_world.game.ram_order != 0) {
        // [DR-1.0.1 #219]
        helm_turn_to_course(&g_world, &g_party, &g_sf3);
    } else if (idle && (g_gui_state & GUI_STATE_HOLD) == 0) {
        helm_idle(&g_world, &g_sf3);
    }
}

// Step 6's fire (CP_151 C-4): every more than 10 seconds, in 16 bits, of minute and second since
// the last; the fire grows, burns the hull, the spare crew puts out its low byte; below 0 it is
// out, else the air loses a day and at 0 takes air_daily_update's chain.
static void tick_fire(WorldDgroup *d, SF3_GAME *game)
{
    if (game->fire == 0) {
        return;
    }
    uint32_t minutes = (uint32_t)(uint16_t)d->minute - d->fire_minute;
    uint32_t seconds = (uint32_t)(uint16_t)d->second - d->fire_second;
    if (tick_s16((uint16_t)(minutes * SECONDS_PER_MINUTE + seconds)) <= FIRE_PERIOD) {
        return;
    }
    d->fire_minute = (uint8_t)d->minute;
    d->fire_second = (uint8_t)d->second;
    SHIP *ship = &game->ship;
    game->fire = tick_s8((uint8_t)(game->fire + 1));
    ship->hull = tick_s16((uint16_t)(ship->hull - game->fire));
    game->fire = tick_s8((uint8_t)((uint8_t)game->fire - (uint8_t)g_party.spare_crew));
    if (game->fire < 0) {
        game->fire = 0;
        textwin_print((char *)str_fire_extinguished, TICK_TEXT_COLOR);
        return;
    }
    ship->air = tick_s16((uint16_t)(ship->air - 1));
    if (ship->air >= 1) {
        return;
    }
    if (ship->air_quality == AIR_GOOD) {
        air_replenish(&g_world, &g_party);
        ship->air_quality = AIR_FOULED;
        d->air_message = AIR_FOULED;
    } else if (ship->air_quality == AIR_FOULED) {
        air_replenish(&g_world, &g_party);
        ship->air_quality = AIR_DEADLY;
        d->air_message = AIR_DEADLY;
    } else if (ship->air_quality == AIR_DEADLY) {
        ship->air = 0;
        ship->air_quality = AIR_NONE;
        d->air_message = AIR_NONE;
    }
}

// Steps 8 and 9 (CP_151 C-5): stage 6's hail below half the enemy's hull (signed, truncating);
// the enemy destroyed in combat.
static void tick_enemy(WorldDgroup *d, SF3_GAME *game)
{
    if (d->story_stage == STAGE_HAIL && d->story_arg != 0 &&
        game->enemy.hull < game->enemy.hull_max / 2 && d->story_trigger == 0) {
        d->enemy_obj.speed = 0;
        game->enemy_tactic = TACTIC_HAILING;
        game->hailed = 1;
        textwin_print((char *)str_hailing_us, TICK_TEXT_COLOR);
        d->story_trigger = 1;
    }
    if (d->combat_state == COMBAT_ON && game->enemy.hull < 1) {
        if (d->travel_song != SONG_FIRST) {
            mel_music_stop();
            d->travel_song = SONG_FIRST;
        }
        d->enemy_destroyed = 1;
        d->enemy_wreck_x = WRECK_X;
        d->enemy_wreck_y = WRECK_Y;
        d->ship_obj.view = 0;
        // [DR-1.0.1 #219]
        encounter_award_captain(&g_world, &g_party, 0);
    }
}

// Step 10 (CP_151 C-5): the first planet the ship reaches (spelljamming, also one in the jump's
// path) docks it; spelljamming drops the course.
static void tick_docking(WorldDgroup *d)
{
    bool jamming = d->ship_obj.spelljamming != 0;
    for (int16_t i = 0; i < (int16_t)d->planet_count; i++) {
        bool hit = ship_at_planet(&g_world, i, DOCK_DIVISOR, 0) != 0;
        if (!hit && jamming) {
            hit = planet_in_jam_path(&g_world, i) != 0;
        }
        if (!hit) {
            continue;
        }
        d->docking = 1;
        d->dock_planet = (uint8_t)i;
        if (jamming) {
            d->autopilot = 0;
            d->route_legs = 0;
            // The 5 bytes of "None" with its NUL into the 90; the analyzer asks for Annex K's _s
            // functions, which are not portable C (TA-1.0.1 AD-24).
            // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
            memcpy(d->destination_name, str_none_route, sizeof str_none_route);
        }
        spelljam_set_mode(0);
        d->ship_obj.speed = 0;
        ship_leave_planet(&g_world, i, DOCK_DIVISOR, 0);
        return;
    }
}

// The story on arrival at the last waypoint (CP_151 C-6): the four stages' places.
static void tick_story_places(WorldDgroup *d)
{
    const SPACE_POS *pos = &d->ship_obj.pos;
    if (d->story_stage == STAGE_3 && pos->sys_x == PLACE_3_X && pos->sys_y == PLACE_3_Y &&
        d->combat_state == 0 && d->enemy_obj.kind != ENEMY_KIND_NO_ENCOUNTER) {
        d->story_arg = 1;
        encounter_start();
    }
    if (d->story_stage == STAGE_5 && pos->sys_x == PLACE_5_X && pos->sys_y == PLACE_5_Y) {
        story_stage5_arrive();
    }
    if (d->story_stage == STAGE_6 && pos->sys_x == PLACE_6_X && pos->sys_y == PLACE_6_Y) {
        d->story_arg = 1;
        d->story_trigger = 0;
        encounter_start();
    }
    if (d->story_stage == STAGE_7 && pos->sys_x == PLACE_7_X && pos->sys_y == PLACE_7_Y) {
        d->story_arg = 1;
        d->story_trigger = 1;
    }
}

// Step 11 (CP_151 C-6): the course steered while spelljamming, then the arrival at the waypoint's
// system square within the cell range, the cell snapped to it. GD:RL-4 (AD-8; CP_151 C-7): a
// route_leg above 1 with a course, where the original read past g_route, is FATAL_PORT; only 0
// and 1 are ever set.
static void tick_course(WorldDgroup *d)
{
    if (d->ship_obj.spelljamming != 0) {
        if (d->route_legs == 0 || d->autopilot == 0) {
            jam_mode_auto_select();
        } else {
            course_steer_update();
        }
    }
    if (d->route_legs == 0) {
        return;
    }
    if (d->route_leg >= ROUTE_WAYPOINTS) {
        proc_fatal(FATAL_PORT, 0, "wildspace_tick");
    }
    const SPACE_POS *wp = &d->route[d->route_leg];
    SPACE_POS *pos = &d->ship_obj.pos;
    if (wp->sys_x != pos->sys_x || wp->sys_y != pos->sys_y ||
        !tick_cell_near(pos->cell_x, wp->cell_x) || !tick_cell_near(pos->cell_y, wp->cell_y)) {
        return;
    }
    pos->cell_x = wp->cell_x;
    pos->cell_y = wp->cell_y;
    if (d->route_legs == 1) {
        d->route_legs = 0;
        d->nav_message = 2;
        spelljam_set_mode(0);
        d->ship_obj.speed = 0;
        tick_story_places(d);
    } else if (d->route_leg == 0) {
        d->route_leg = 1;
        d->nav_message = 1;
        d->course_aligned = 0;
        d->course_last_dist = COURSE_LAST_DIST;
    } else {
        d->nav_message = 2;
        spelljam_set_mode(0);
        d->ship_obj.speed = 0;
        d->route_legs = 0;
    }
}

// TA-1.0.1.6 §4.6, §12 seam 3 (a TICK_HANDLER; CP_151 C-1, C-2, D-2): the event cleared and the
// count + 1 on every tick; on every 6th, by Borland's signed long modulo on the count,
// sf3-travel.md's twelve steps in the original's order, each rule function called on g_world,
// g_party, g_sf3 and g_rand. Original: SF3 wildspace_tick (CODE_04E5:0B1D)
void wildspace_tick(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    d->wild_event.type = 0;
    d->wild_tick_count++;
    if (tick_s32(d->wild_tick_count) % TICK_STEP_PERIOD != 0) {
        return;
    }
    if (g_prefs.music != 0 && mel_music_is_playing() == 0) {
        if (d->travel_song == SONG_WRAP) {
            d->travel_song = SONG_FIRST;
        }
        mel_music_play(d->travel_song);
    }
    if (d->enemy_destroyed != 0) {
        return;
    }
    if (d->gui_event_pending != 0) {
        g_timer_ticked = 1;
        return;
    }
    if (d->docking != 0) {
        game_clock_tick();
        tick_orbits(d);
        return;
    }
    game_clock_tick();
    if (tick_input(d)) {
        return;
    }
    tick_helm(d);
    if (d->ship_obj.spelljamming == 0 && d->route_legs == 0) {
        tick_orbits(d);
    }
    if (d->combat_state == COMBAT_ON) {
        // [DR-1.0.1 #219]
        combat_tick(&g_world, &g_sf3, &g_rand);
    }
    tick_fire(d, game);
    if (d->enemy_present != 0) {
        space_object_move(&d->enemy_obj);
    }
    if (d->ship_obj.spelljamming == 0) {
        debris_drift_update(&g_world);
        space_dust_update(&g_world, &g_sf3, d->space_dust, &g_rand);
    } else if (d->last_speed != 0) {
        jam_streaks_update(&g_world, &g_rand);
    }
    tick_enemy(d, game);
    tick_docking(d);
    if (d->docking != 0) {
        return;
    }
    tick_course(d);
    ship_move_update();
    d->last_speed = (uint8_t)d->ship_obj.speed;
    d->spawn_chance = d->ship_obj.spelljamming == 0 && d->combat_state == 0 ? SPAWN_CHANCE : 0;
}
