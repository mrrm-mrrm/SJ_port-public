// [DR-1.0.1 #152] game/space: the frame (TA-1.0.1.6 §4.1, §4.2, §4.3, §4.6, AD-1, AD-5, AD-6, AD-8;
// GD-1.0.1 PD-19, RL-1, RL-3, RL-4; IP-1.0.1.6 §1; coding plan CP_152 D-1 to D-6):
// wildspace_view_frame, the wildspace screen's frame, with the three tables and the strings only it
// reads (TA-1.0.1.6 §4.2). SJ_decomp src/sf3/CODE_04E5.c and SF3's disassembly (linear
// 18413-19F7C) where the decompile is silent or wrong; docs/game/sf3-travel.md "The view:
// wildspace_view_frame", "Quirks"; docs/game/sf3-crew.md "The button panels";
// docs/game/sf3-combat.md "Drawing the fight"; docs/platform/input.md "Event types", the key codes;
// docs/formats/MSH.md "Unpack buffer and ids". [DR-1.0.1 #163] #163 adds the view's frame and the
// status panel (coding plan CP_163 C-8 to C-12, D-2, D-3): view_frame_draw, speed_text and
// status_panel_draw, with the strings only they read (SJ_decomp src/sf3/CODE_0FC6.c, CODE_04E5.c;
// SF3's disassembly, linear 237C0-2386E, 168D7-16A66). [DR-1.0.1 #167] #167 adds view_shake
// (TA-1.0.1.6 §4.6, AD-8; coding plan CP_167 C-1, C-5, D-1; SJ_decomp src/sf3/CODE_09FC.c, SF3's
// disassembly, linear 1A368-1A475).
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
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

// The strings and tables, each under its original name with its DGROUP offset (TA-1.0.1.6 §4.2;
// CP_152 D-1): the frame is their only reader. The ETA's plurals are the original's string tails:
// "" is GALLEON's NUL at 019A, "S" YES's tail at 021E.
SPACE_STRING(str_sun_approaching, 21, "APPROACHING THE SUN.");       /* 02F4 */
SPACE_STRING(str_sun_very_hot, 30, "THE SHIP IS GETTING VERY HOT."); /* 0309 */
SPACE_STRING(str_sun_charring, 52,
             "PARTS OF THE SHIP ARE CHARRING FROM THE SUN'S HEAT!"); /* 0327 */
SPACE_STRING(str_air_good, 23, "THE SHIPS AIR IS GOOD.");            /* 035B */
SPACE_STRING(str_air_fouled, 25, "THE SHIPS AIR IS FOULED.");        /* 0372 */
SPACE_STRING(str_air_deadly, 25, "THE SHIPS AIR IS DEADLY!");        /* 038B */
SPACE_STRING(str_air_none, 31, "THE SHIP HAS NO AIR! ARRRGH...");    /* 03A4 */
SPACE_STRING(str_hit_hull, 9, "THE HULL");                           /* 03C3 */
SPACE_STRING(str_hit_crew, 14, "A CREW MEMBER");                     /* 03CC */
SPACE_STRING(str_hit_rigging, 12, "THE RIGGING");                    /* 03DA */
SPACE_STRING(str_hit_weapon, 9, "A WEAPON");                         /* 03E6 */

static const char *const g_sun_warnings[3] = {str_sun_approaching, str_sun_very_hot,
                                              str_sun_charring}; /* 0167 */
_Static_assert(sizeof g_sun_warnings / sizeof g_sun_warnings[0] == 3, "0167");
static const char *const g_air_messages[4] = {str_air_good, str_air_fouled, str_air_deadly,
                                              str_air_none}; /* 0173 */
_Static_assert(sizeof g_air_messages / sizeof g_air_messages[0] == 4, "0173");
static const char *const g_hit_location_names[4] = {str_hit_hull, str_hit_crew, str_hit_rigging,
                                                    str_hit_weapon}; /* 0183 */
_Static_assert(sizeof g_hit_location_names / sizeof g_hit_location_names[0] == 4, "0183");

SPACE_STRING(str_adjusting_course_fmt, 23, "ADJUSTING COURSE TO %d");               /* 0585 */
SPACE_STRING(str_air_message_fmt, 7, "%s, %s");                                     /* 04D9 */
SPACE_STRING(str_avoid_sun, 35, "ADJUSTING COURSE TO AVOID THE SUN.");              /* 061B */
SPACE_STRING(str_end_of_first_leg, 34, "REACHED END OF FIRST LEG OF TRIP.");        /* 05DF */
SPACE_STRING(str_enemy_rigging_damaged, 29, "DAMAGED THE ENEMIES RIGGING.");        /* 03FB */
SPACE_STRING(str_eta_days_fmt, 38, "WE SHOULD BE THERE IN ABOUT %d DAY%s.");        /* 0510 */
SPACE_STRING(str_eta_hours_fmt, 39, "WE SHOULD BE THERE IN ABOUT %d HOUR%s.");      /* 0536 */
SPACE_STRING(str_eta_under_hour, 40, "WE SHOULD BE THERE IN LESS THAN A HOUR.");    /* 055D */
SPACE_STRING(str_helm_not_responding, 21, "HELM NOT RESPONDING.");                  /* 063E */
SPACE_STRING(str_hit_fmt, 35, "%s, %s HAS BEEN HIT FOR %d DAMAGE!");                /* 04A2 */
SPACE_STRING(str_hit_times_fmt, 44, "%s, %s HAS BEEN HIT %d TIMES FOR %d DAMAGE!"); /* 0476 */
SPACE_STRING(str_leaving_asteroid_field, 24, "LEAVING ASTEROID FIELD.");            /* 066F */
SPACE_STRING(str_log_asteroid_hits_fmt, 44,
             ": Encountered asteroid field, took %d hits."); /* 0687 */
SPACE_STRING(str_log_asteroid_no_damage, 49,
             ": Encountered asteroid field, no damage to ship.");        /* 06B3 */
SPACE_STRING(str_none_destination, 5, "NONE");                           /* 0616 */
SPACE_STRING(str_our_rigging_damaged, 27, "OUR RIGGINGS BEEN DAMAGED!"); /* 045B */
SPACE_STRING(str_reached_destination, 21, "REACHED DESTINATION.");       /* 0601 */
SPACE_STRING(str_setting_course_fmt, 48,
             "AYE, AYE! CAP'N, SETTING COURSE FOR %s, %d DEG.");                 /* 04E0 */
SPACE_STRING(str_ship_badly_damaged, 20, "SHIP BADLY DAMAGED!");                 /* 04C5 */
SPACE_STRING(str_sphere_approaching, 31, "APROACHING THE CRYSTAL SPHERE!");      /* 059C */
SPACE_STRING(str_sphere_reached, 36, "WE HAVE REACHED THE CRYSTAL SPHERE!");     /* 05BB */
SPACE_STRING(str_still_grappled, 28, "CAN'T MOVE! STILL GRAPPLED!");             /* 0653 */
SPACE_STRING(str_version_1_1, 12, "VERSION 1.1");                                /* 03EF */
SPACE_STRING(str_we_hit_fmt, 29, "%s, WE HIT %s FOR %d DAMAGE!");                /* 043E */
SPACE_STRING(str_we_hit_times_fmt, 38, "%s, WE HIT %s %d TIMES FOR %d DAMAGE!"); /* 0418 */
SPACE_STRING(str_plural_one, 1, "");                                             /* 019A */
SPACE_STRING(str_plural_many, 2, "S");                                           /* 021E */

// [DR-1.0.1 #163] T-5.5's strings, moved here from space_internal.h, and str_wildspace: the frame's
// and the panel's drawers are their only reader (TA-1.0.1.6 §4.2; CP_163 C-12).
// str_panel_number_fmt stays in space_internal.h: C8's combat_panel_draw reads it too.
SPACE_STRING(str_spelljam, 9, "SPELLJAM");                /* 0250 */
SPACE_STRING(str_speed_fmt, 10, "SPEED: %s");             /* 0259 */
SPACE_STRING(str_heading_fmt, 12, "HEADING: %d");         /* 0263 */
SPACE_STRING(str_destination_fmt, 16, "DESTINATION: %s"); /* 026F */
SPACE_STRING(str_location_fmt, 13, "LOCATION: %s");       /* 027F */
SPACE_STRING(str_wildspace, 10, "WILDSPACE");             /* 028C */

// [DR-1.0.1 #163] The frame strip and the panel (CP_163 C-8 to C-10): clearvw's index and place,
// the four direction frames' indices and columns (row 0); the panel's two images and four lines
// from (x, y), their colour, the speed's buffer (26 bytes in the original's frame) and what
// speed_text writes at most (SPELLJAM with its NUL); the planets and their names.
enum {
    CLEARVW = 4,
    CLEARVW_X = 0x2C,
    STRIP_Y = 0,
    BOWVW = 0,
    PORTVW = 1,
    STERNVW = 2,
    STARVW = 3,
    BOWVW_X = 0x41,
    STARVW_X = 0x31,
    STERNVW_X = 0x3D,
    PORTVW_X = 0x3E,
    PANEL_IMAGE_DX = 0xAB,
    PANEL_IMAGE_DY = 4,
    PANEL_IMAGE2_DY = 0x28,
    PANEL_TEXT_DX = 0xB1,
    PANEL_HEADING_DX = 0xFA,
    PANEL_SPEED_DY = 0x0A,
    PANEL_DESTINATION_DY = 0x15,
    PANEL_LOCATION_DY = 0x20,
    PANEL_TEXT_COLOR = 0x10,
    SPEED_BUF = 26,
    SPEED_TEXT_MAX = 9,
    PLANETS = 8,
    PLANET_NAME = 20
};
_Static_assert(sizeof str_spelljam == SPEED_TEXT_MAX, "0250");
_Static_assert(sizeof g_world.dgroup.planets / sizeof g_world.dgroup.planets[0] == PLANETS,
               "planets");
_Static_assert(sizeof g_world.dgroup.planets[0].name == PLANET_NAME, "PLANET name");

// The bow view (sf3-travel.md "The view"): g_view_rect's corners, the sprites' centre (the code's
// 50h and 44h), the fill of the sun's end. AD-5 (GD:PD-19): the records hold 20 shots, 12 debris
// and the enemy; the order list's 54 words.
enum {
    VIEW_X1 = 8,
    VIEW_Y1 = 7,
    VIEW_X2 = 0xA7,
    VIEW_Y2 = 0x8E,
    VIEW_CENTRE_X = 0x50,
    VIEW_CENTRE_Y = 0x44,
    ORDER_MAX = 54,
    SHOTS = 10,
    DEBRIS = 12,
    EFFECTS = 10,
    STARS = 100,
    DUST = 30,
    DUST_UPDATES = 20,
    ENEMY_IMAGES = 9,
    SHOT_IMAGES = 9,
    SHOT_FRAMES = 2
};
_Static_assert(SHOTS + SHOTS + DEBRIS + 1 == VIEW_SPRITES_MAX, "TA-1.0.1.6 AD-5");

// The MSH header (MSH.md "Layout"): the packed size, the unpack id, width, height, flags (bit 3
// packed), the payload.
enum {
    MSH_PACKED_SIZE = 0,
    MSH_ID = 2,
    MSH_WIDTH = 4,
    MSH_HEIGHT = 6,
    MSH_FLAGS = 8,
    MSH_DATA = 9
};
enum { MSH_PACKED = 8 };

// input.md "Event types" and the key codes (negated scan codes for the F keys); the button groups
// of the three panels (sf3-crew.md; the table at SF3.bin CS:50FB); g_gui_state bit 1, a control
// holds the mouse; the view directions F6-F9 set.
enum {
    EV_KEY = 6,
    EV_FIRE = 0x0E,
    EV_FIRE_HELD = 0x10,
    KEY_F6 = -0x40,
    KEY_F7 = -0x41,
    KEY_F8 = -0x42,
    KEY_F9 = -0x43,
    KEY_SPACE = 0x20,
    KEY_V = 0x56,
    KEY_V_LOWER = 0x76,
    GROUP_COMBAT = 0x62,
    GROUP_SYSMENU = 0x63,
    GROUP_NSPACE = 0x64,
    GUI_STATE_HOLD = 2,
    VIEW_F6 = 0,
    VIEW_F7 = 0x300,
    VIEW_F8 = 0x100,
    VIEW_F9 = 0x200
};

// The angles (1024 to the circle) and the fixed point (4096 is 1.0) of the sky; its thresholds
// and step (CP_152 C-5); Borland's rand range.
enum {
    ANGLE_MASK = 0x3FF,
    ANGLE_HALF = 0x200,
    ANGLE_FULL = 0x400,
    FIX_SHIFT = 12,
    SKY_ANGLE_SHIFT = 6,
    SKY_NEAR = 28000,
    SKY_STEP = 875,
    SKY_BRIGHT = 31,
    RAND_RANGE = 0x8000
};

// The sun's warnings (CP_152 C-6): their states 0, 2, 4, 6 below 290, 200, 100 and 50; the switch's
// range; the reset at 291.
enum {
    SUN_NEAR = 291,
    SUN_WARN_1 = 290,
    SUN_WARN_2 = 200,
    SUN_WARN_3 = 100,
    SUN_BURN = 50,
    SUN_STATES = 7,
    SUN_STATE_1 = 2,
    SUN_STATE_2 = 4,
    SUN_STATE_3 = 6
};

// The text's colours; the frame's distances and rolls (CP_152 C-5, C-7, C-11, C-12); the
// collision test's range and size; the status panel's place; the shake; the bridge position whose
// officer reports; the docking's leave.
enum {
    COLOR_WARN = 4,
    COLOR_INFO = 7,
    COLOR_TAKEN = 0x0E,
    COLOR_BOX = 0x0F,
    COLOR_REPORT = 0x14,
    FILL_BURN = 4,
    DEBRIS_FAR = 5000,
    SPAWN_FIELD = 3000,
    SPAWN_FAR = 5000,
    SPAWN_SPREAD = 1000,
    SPAWN_PERCENT = 100,
    CRIT_ROLLS = 10,
    ASTEROID_ROLLS = 1000,
    ASTEROID_CHANCE = 15,
    DISENGAGE_DIST = 7000,
    SPHERE_RESET = 32000,
    SPHERE_NEAR = 33000,
    SPHERE_REACHED = 35000,
    COURSE_DIVISOR = 11651,
    COLLIDE_RANGE = 140,
    COLLIDE_SIZE = 1100,
    PANEL_X = 8,
    PANEL_Y = 0x1E,
    SHAKES = 2,
    NAV_POSITION = 5,
    DOCK_SCALE = 2,
    DOCK_EXTRA = 1
};

// Combat, the reports, the air, the course and the clock (CP_152 C-4, C-9 to C-12).
enum {
    COMBAT_ON = 1,
    COLLISION_SHIP = 1,
    COLLISION_DEBRIS = 2,
    REPORTS = 4,
    REPORT_RIGGING = 2,
    RIGGING_DAMAGE = 9,
    RIGGING_HITS_MAX = 2,
    HITS_ONCE = 1,
    AIR_FOULED = 1,
    AIR_DEADLY = 2,
    AIR_MESSAGES = 4,
    COURSE_ADJUST = 1,
    ETA_ONE = 1,
    SECONDS_PER_MINUTE = 60,
    SECONDS_PER_HOUR = 3600,
    SMALL_ARMS_PERIOD = 2,
    DEBRIS_MAX = 4,
    SPAWN_CHANCE = 5,
    GAME_OVER_HULL = 0,
    GAME_OVER_AIR = 1,
    GAME_OVER_SUN = 4
};

// The story's frame encounters (sf3-outcomes.md): stage 7's, at most 6, and stage 9's.
enum { STAGE_7 = 7, STAGE_7_ENCOUNTERS = 6, STAGE_9 = 9 };

// The navigation messages 1-6 (wildspace_tick and the later slices set them).
enum { NAV_FIRST_LEG = 1, NAV_ARRIVED, NAV_AVOID_SUN, NAV_HELM, NAV_GRAPPLED, NAV_REDRAW };

// The captain's name and the destination copied NUL-ended (CP_152 D-5).
enum { CAPTAIN_NAME = sizeof g_party.crew[0].name, DESTINATION = 90 };
_Static_assert(sizeof g_world.dgroup.destination_name == DESTINATION, "8AA4");

// The 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_tick.c's).
static int16_t frame_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t frame_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// The arithmetic right shift (SAR) of a 16-bit value, without C's implementation-defined shift of
// a negative value.
static int16_t frame_sar(int16_t v, int n)
{
    if (v >= 0) {
        return (int16_t)(v >> n);
    }
    return (int16_t)(-(((-(int32_t)v) - 1) >> n) - 1);
}

static uint16_t frame_u16(const uint8_t *p, int off)
{
    return (uint16_t)(p[off] | ((uint16_t)p[off + 1] << 8));
}

// A roll of 0 to k - 1 from a draw: (int16)(r * k / 8000h), the original's long arithmetic.
static int16_t frame_scale(int16_t r, int32_t k) { return (int16_t)((int32_t)r * k / RAND_RANGE); }

// Every draw is written in wildspace_view_frame itself, so that a trace build's rand.tsv names it
// (TA-1.0.1.1 §4.6: the caller's __func__).
#define FRAME_ROLL(k) frame_scale(brand_rand(&g_rand), (k))

// GD:RL-4 (TA-1.0.1.6 AD-8; CP_152 C-14, D-4): a read the original made through a NULL pointer,
// past a table or with a zero divisor; the shipped game reaches none.
static _Noreturn void frame_fault(void) { proc_fatal(FATAL_PORT, 0, "wildspace_view_frame"); }

// A long below a bound, as the original's high-word-then-low-word tests read it.
static bool frame_below(int32_t v, int32_t bound) { return v < bound; }

// D-3: one sprite record drawn into g_view_rect (TA-1.0.1.6 §4.1 Images; TA-1.0.1.3 AD-4, AD-5;
// MSH.md): a packed image through g_unpack_buf under the unpack-id protocol, msh_unpack bounded by
// g_unpack_buf_size, the blit with src_rows; the record becomes the last drawn (C-8). GD:RL-4
// (D-4): a record without an image, or a packed image larger than the buffer or with no buffer,
// is FATAL_PORT before the read.
static void frame_sprite_draw(VIEW_SPRITE *sp, VIEW_SPRITE **last)
{
    *last = sp;
    uint8_t *img = sp->image;
    if (img == NULL) {
        frame_fault();
    }
    int16_t w = frame_s16(frame_u16(img, MSH_WIDTH));
    int16_t h = frame_s16(frame_u16(img, MSH_HEIGHT));
    const uint8_t *src = img + MSH_DATA;
    if ((img[MSH_FLAGS] & MSH_PACKED) != 0) {
        uint16_t id = frame_u16(img, MSH_ID);
        if (id == 0) {
            g_unpack_last_id = (uint16_t)(g_unpack_last_id + 1);
            id = g_unpack_last_id;
            img[MSH_ID] = (uint8_t)id;
            img[MSH_ID + 1] = (uint8_t)(id >> 8);
        }
        // A size of 0 or less draws nothing (TA-1.0.1.3 AD-12 (b)), so only a positive one is
        // tested against the buffer.
        if (g_unpack_buf == NULL ||
            (w > 0 && h > 0 && (int32_t)w * h > (int32_t)g_unpack_buf_size)) {
            frame_fault();
        }
        if (id != g_unpack_buf_id) {
            g_unpack_buf_id = id;
            (void)msh_unpack(img + MSH_DATA, g_unpack_buf, frame_u16(img, MSH_PACKED_SIZE),
                             g_unpack_buf_size);
        }
        src = g_unpack_buf;
    }
    int16_t dx = frame_s16((uint16_t)((int32_t)sp->x + VIEW_CENTRE_X - sp->w / 2));
    int16_t dy = frame_s16((uint16_t)((int32_t)VIEW_CENTRE_Y - sp->h / 2 + sp->y));
    gfx_blit_scaled_clipped(sp->mode, src, w, h, 0, 0, w, h, g_gfx_target_bits, g_gfx_target_stride,
                            dx, dy, sp->w, sp->h, &g_view_rect);
}

// The records an order list names, far to near. GD:RL-4 (D-4): an entry outside the records.
static void frame_draw_order(const int16_t *order, int16_t n, VIEW_SPRITE **last)
{
    for (int16_t i = 0; i < n; i++) {
        int16_t at = order[i];
        if (at < 0 || at >= VIEW_SPRITES_MAX) {
            frame_fault();
        }
        frame_sprite_draw(&g_sf3.view_sprites[at], last);
    }
}

// The order list emptied (54 x -1).
static void frame_order_clear(int16_t *order)
{
    for (int i = 0; i < ORDER_MAX; i++) {
        order[i] = -1;
    }
}

// C-3's dust: the 30 particles freed, then 20 updates.
static void frame_dust_reset(WorldDgroup *d)
{
    for (int i = 0; i < DUST; i++) {
        d->space_dust[i].active = 0;
    }
    for (int i = 0; i < DUST_UPDATES; i++) {
        space_dust_update(&g_world, &g_sf3, d->space_dust, &g_rand);
    }
}

// C-3: the frame's keys, type 6 only: not spelljamming F6-F9 and V, spelljamming Space with a
// course and a jam mode.
static void frame_keys(WorldDgroup *d)
{
    if (d->wild_event.type != EV_KEY) {
        return;
    }
    int16_t code = d->wild_event.code;
    if (d->ship_obj.spelljamming != 0) {
        if (code == KEY_SPACE && d->route_legs != 0 && d->jam_mode != 0) {
            d->fast_travel = 1;
        }
        return;
    }
    if (code == KEY_F8) {
        d->ship_obj.view = VIEW_F8;
        view_frame_draw();
    } else if (code == KEY_V || code == KEY_V_LOWER) {
        textwin_print((char *)str_version_1_1, COLOR_INFO);
    } else if (code == KEY_F9) {
        d->ship_obj.view = VIEW_F9;
        frame_dust_reset(d);
        view_frame_draw();
    } else if (code == KEY_F7) {
        d->ship_obj.view = VIEW_F7;
        view_frame_draw();
    } else if (code == KEY_F6) {
        d->ship_obj.view = VIEW_F6;
        frame_dust_reset(d);
        view_frame_draw();
    }
}

// C-2: the GUI event, then C-3's keys; true when sysmenu_run left a start mode, which ends the
// frame at once with the event still pending. GD:RL-4 (C-14): no screen buttons, where the
// original read ->id.
static bool frame_gui(WorldDgroup *d)
{
    if (d->gui_event_pending == 0 && g_gui_state == 0) {
        return false;
    }
    if (g_screen_buttons == NULL) {
        frame_fault();
    }
    GUI_RESULT res = {0, 0};
    int16_t fired = gui_dispatch(g_screen_buttons, &res, &d->wild_event, g_screen_buttons->id);
    if (fired != 0 && (g_gui_state & GUI_STATE_HOLD) == 0) {
        d->gui_event_pending = 1;
        view_frame_draw();
        drawbuf_present();
        if (res.value == GROUP_COMBAT) {
            combat_button_press(res.id);
        } else if (res.value == GROUP_SYSMENU) {
            sysmenu_run(res.id);
            if (g_sf3.start_mode != 0) {
                return true;
            }
        } else if (res.value == GROUP_NSPACE) {
            nspace_button_press(res.id);
        }
        view_frame_draw();
    }
    d->gui_event_pending = 0;
    frame_keys(d);
    return false;
}

// One side's small arms re-armed more than 2 s after their last shot, in 16 bits, signed (C-4).
static void frame_small_arms(const WorldDgroup *d, uint8_t minute, uint8_t second, uint8_t *ready)
{
    if (*ready != 0) {
        return;
    }
    uint16_t minutes = (uint16_t)((uint16_t)d->minute - minute);
    uint16_t seconds = (uint16_t)((uint16_t)(uint32_t)d->second - second);
    if (frame_s16((uint16_t)(minutes * SECONDS_PER_MINUTE + seconds)) > SMALL_ARMS_PERIOD) {
        *ready = 1;
    }
}

// C-4: in combat both sides' weapons reloaded and small arms re-armed.
static void frame_combat_timers(const WorldDgroup *d, SF3_GAME *game)
{
    // [DR-1.0.1 #219]
    weapons_reload_update(&g_world, game->weapons, game->weapon_timers);
    frame_small_arms(d, game->small_arms_minute, game->small_arms_second, &game->small_arms_ready);
    // [DR-1.0.1 #219]
    weapons_reload_update(&g_world, game->enemy_weapons, game->enemy_weapon_timers);
    frame_small_arms(d, game->enemy_small_arms_minute, game->enemy_small_arms_second,
                     &game->enemy_small_arms_ready);
}

// C-5: the sky's colour from the previous frame's sun distance and the ship's bearing from the sun.
// GD:RL-4 (AD-8 (b)): the ship at the sun (r 0) is FATAL_PORT before the division.
static uint8_t frame_sky_color(const WorldDgroup *d)
{
    if (frame_below(d->sun_dist, SKY_NEAR)) {
        return 0;
    }
    int16_t q = frame_s16((uint16_t)(uint32_t)((d->sun_dist - SKY_NEAR) / SKY_STEP));
    int32_t x = d->ship_obj.pos.sys_x;
    int32_t y = d->ship_obj.pos.sys_y;
    uint32_t r = isqrt_long((uint32_t)x * (uint32_t)x + (uint32_t)y * (uint32_t)y);
    if (r == 0) {
        frame_fault();
    }
    int16_t s = frame_s16((uint16_t)(uint32_t)(frame_s32((uint32_t)x << FIX_SHIFT) / (int32_t)r));
    int16_t a = 0;
    if (s < 0) {
        a = frame_s16((uint16_t)(0u - (uint16_t)fix_asin((uint16_t)(0u - (uint16_t)s))));
    } else {
        a = fix_asin((uint16_t)s);
    }
    if (y < 0) {
        a = frame_s16((uint16_t)(ANGLE_HALF - a));
    } else if (x < 0) {
        a = frame_s16((uint16_t)(a + ANGLE_FULL));
    }
    int16_t m = frame_s16((uint16_t)(a - d->ship_obj.heading));
    if (m < 0) {
        m = frame_s16((uint16_t)(0u - (uint16_t)m));
    }
    if (m > ANGLE_HALF) {
        m = frame_s16((uint16_t)(ANGLE_FULL - m));
    }
    uint16_t color = (uint16_t)(frame_sar(m, SKY_ANGLE_SHIFT) + (SKY_BRIGHT - q));
    return color > SKY_BRIGHT ? 0 : (uint8_t)color;
}

// The 9 enemy images freed.
static void frame_free_enemy_images(void)
{
    for (int i = 0; i < ENEMY_IMAGES; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
            g_sf3.enemy_ship_images[i] = NULL;
        }
    }
}

// C-6: the sun's warnings by record 0's distance; true when the ship burns (game_over(4) called).
static bool frame_sun_warnings(WorldDgroup *d, int32_t dist)
{
    if (!frame_below(dist, SUN_NEAR)) {
        d->sun_warning = 0;
        return false;
    }
    switch (d->sun_warning) {
    case 0:
        if (frame_below(dist, SUN_WARN_1)) {
            textwin_print((char *)g_sun_warnings[0], COLOR_WARN);
            d->sun_warning = SUN_STATE_1;
        }
        break;
    case SUN_STATE_1:
        if (frame_below(dist, SUN_WARN_2)) {
            textwin_print((char *)g_sun_warnings[1], COLOR_WARN);
            d->sun_warning = SUN_STATE_2;
        }
        break;
    case SUN_STATE_2:
        if (frame_below(dist, SUN_WARN_3)) {
            textwin_print((char *)g_sun_warnings[2], COLOR_WARN);
            d->sun_warning = SUN_STATE_3;
        }
        break;
    case SUN_STATE_3:
        if (frame_below(dist, SUN_BURN)) {
            screen_update_begin();
            gfx_fill_area(FILL_BURN, VIEW_X1, VIEW_Y1, VIEW_X2, VIEW_Y2);
            drawbuf_mark_dirty(&g_view_rect);
            screen_update_end();
            planet_images_free(&g_world, &g_sf3, 0);
            frame_free_enemy_images();
            game_over(GAME_OVER_SUN);
            return true;
        }
        break;
    default:
        break;
    }
    return false;
}

// The shots of one side at index i (C-1: ours and the enemy's interleaved): record n cleared,
// projected with the shot's frame's 9 images; a visible shot's distance kept and sorted in.
// GD:RL-4 (C-14): a frame outside the two shot kinds, past shot_images.
static void frame_shot(SPACE_OBJECT *shot, int32_t *dist, int16_t *order, int16_t *n)
{
    if (shot->speed == 0) {
        return;
    }
    if (shot->frame < 0 || shot->frame >= SHOT_FRAMES) {
        frame_fault();
    }
    VIEW_SPRITE *sp = &g_sf3.view_sprites[*n];
    memset(sp, 0, sizeof *sp);
    if (view_project_nearby(&g_world, &g_world.dgroup.ship_obj, shot, sp,
                            &g_sf3.shot_images[shot->frame * SHOT_IMAGES]) != 0) {
        *dist = sp->dist;
        view_sort_insert(g_sf3.view_sprites, frame_s16((uint16_t)(uint32_t)sp->dist), order, *n);
        *n = (int16_t)(*n + 1);
    }
}

// C-7: the 12 debris into the order list. A debris not in view, or not projected, leaves the view
// when record 0's distance is above 5000 (the disassembly at 190EB reads DS:6780, not the debris's
// own record: kept, GD:RL-1).
static void frame_debris(WorldDgroup *d, int16_t *order, int16_t *n)
{
    Sf3SceneState *s = &g_sf3;
    for (int i = 0; i < DEBRIS; i++) {
        VIEW_SPRITE *sp = &s->view_sprites[*n];
        memset(sp, 0, sizeof *sp);
        SPACE_OBJECT *debris = &d->debris[i];
        if (debris->view == 0 ||
            view_project_nearby(&g_world, &d->ship_obj, debris, sp, s->debris_images) == 0) {
            if (!frame_below(s->view_sprites[0].dist, DEBRIS_FAR + 1)) {
                debris->view = 0;
            }
        } else {
            view_sort_insert(s->view_sprites, frame_s16((uint16_t)(uint32_t)sp->dist), order, *n);
            *n = (int16_t)(*n + 1);
        }
    }
}

// C-7, C-8: the enemy into the order list. Its distance is kept visible or not; the visible
// enemy's top is that of the record last drawn, which the port starts at record 0 each frame
// (CP_152 Q-1's placeholder, D-6: the same record wherever the original defines it).
static void frame_enemy(WorldDgroup *d, int16_t *order, int16_t *n, const VIEW_SPRITE *last)
{
    Sf3SceneState *s = &g_sf3;
    if (d->enemy_present == 0) {
        return;
    }
    VIEW_SPRITE *sp = &s->view_sprites[*n];
    memset(sp, 0, sizeof *sp);
    int16_t visible =
        view_project_nearby(&g_world, &d->ship_obj, &d->enemy_obj, sp, s->enemy_ship_images);
    d->enemy_dist = sp->dist;
    if (visible != 0) {
        d->enemy_sprite_top = frame_s16((uint16_t)((int32_t)VIEW_CENTRE_Y - last->h / 2 + sp->y));
        view_sort_insert(s->view_sprites, frame_s16((uint16_t)(uint32_t)sp->dist), order, *n);
        *n = (int16_t)(*n + 1);
    }
}

// C-1: in combat the effects' second list and its draw.
static void frame_effects(WorldDgroup *d, VIEW_SPRITE **last)
{
    int16_t order[ORDER_MAX];
    frame_order_clear(order);
    int16_t n = 0;
    for (int i = 0; i < EFFECTS; i++) {
        if (d->effects[i].active == 0) {
            continue;
        }
        VIEW_SPRITE *sp = &g_sf3.view_sprites[n];
        memset(sp, 0, sizeof *sp);
        if (view_project_nearby(&g_world, &d->ship_obj, &d->effects[i], sp, g_sf3.effect_images) !=
            0) {
            view_sort_insert(g_sf3.view_sprites, frame_s16((uint16_t)(uint32_t)sp->dist), order, n);
            n = (int16_t)(n + 1);
        }
    }
    frame_draw_order(order, n, last);
}

// C-1: the view's objects after the sky and the stars: the sun into record 0 and its warnings, the
// first visible planet, dust or streaks, the shots, debris and enemy far to near, the effects and
// the small arms; with the enemy destroyed its wreck in place of them. true when the sun ended the
// game.
static bool frame_objects(WorldDgroup *d)
{
    Sf3SceneState *s = &g_sf3;
    VIEW_SPRITE *last = &s->view_sprites[0];
    int16_t sun = view_project_sun(&g_world, &g_sf3, &d->ship_obj, &s->view_sprites[0]);
    d->sun_dist = s->view_sprites[0].dist;
    if (frame_sun_warnings(d, s->view_sprites[0].dist)) {
        return true;
    }
    if (sun != 0) {
        frame_sprite_draw(&s->view_sprites[0], &last);
    }
    // GD:RL-4: a planet count above the 8 planets, past g_planets.
    if (d->planet_count > sizeof d->planets / sizeof d->planets[0]) {
        frame_fault();
    }
    for (int16_t i = 0; i < (int16_t)d->planet_count; i++) {
        memset(&s->view_sprites[0], 0, sizeof s->view_sprites[0]);
        if (view_project_planet(&g_world, &d->ship_obj, &d->planets[i], &s->view_sprites[0],
                                s->planet_images) != 0) {
            frame_sprite_draw(&s->view_sprites[0], &last);
            break;
        }
    }
    if (d->ship_obj.spelljamming == 0) {
        space_dust_draw(d->space_dust);
    } else if (d->last_speed != 0) {
        jam_streaks_draw();
    }
    int16_t order[ORDER_MAX];
    frame_order_clear(order);
    int16_t n = 0;
    if (d->combat_state == COMBAT_ON) {
        for (int i = 0; i < SHOTS; i++) {
            frame_shot(&d->shots[i], &d->shot_dist[i], order, &n);
            frame_shot(&d->enemy_shots[i], &d->enemy_shot_dist[i], order, &n);
        }
    }
    frame_debris(d, order, &n);
    if (d->enemy_destroyed != 0) {
        enemy_destroyed_update();
        return false;
    }
    frame_enemy(d, order, &n, last);
    frame_draw_order(order, n, &last);
    if (d->combat_state == COMBAT_ON) {
        frame_effects(d, &last);
        small_arms_draw();
        enemy_small_arms_draw();
    }
    return false;
}

// C-9: one report line: the plain format at most one hit, the "TIMES" one above.
static void frame_report_line(const char *plain, const char *times, const char *captain, int i,
                              uint8_t hits, int16_t damage, int16_t color)
{
    if (hits <= HITS_ONCE) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, plain, captain, g_hit_location_names[i],
                 (int)damage);
    } else {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, times, captain, g_hit_location_names[i],
                 (int)hits, (int)damage);
    }
    textwin_print(g_sprintf_buf, color);
}

// C-10: one side's reports: the rigging above 9 damage costs the other ship a speed point, at most
// twice, and prints its line; the other locations print their damage; damage (but a rigging's of
// 9 or less) and hits cleared.
static void frame_reports(const char *captain, int16_t *damage, uint8_t *hits, uint8_t *rigging,
                          SHIP *other, const char *const *formats, const char *rigging_line,
                          int16_t color, int16_t rigging_color)
{
    for (int i = 0; i < REPORTS; i++) {
        if (i == REPORT_RIGGING) {
            if (damage[i] > RIGGING_DAMAGE) {
                if (*rigging < RIGGING_HITS_MAX) {
                    *rigging = (uint8_t)(*rigging + 1);
                    if (other->speed != 0) {
                        other->speed = (uint8_t)(other->speed - 1);
                    }
                }
                damage[i] = 0;
                textwin_print((char *)rigging_line, rigging_color);
            }
        } else {
            if (damage[i] != 0) {
                frame_report_line(formats[0], formats[1], captain, i, hits[i], damage[i], color);
            }
            damage[i] = 0;
        }
        hits[i] = 0;
    }
}

// C-9's ETA: days, else hours, else less than an hour; the plural "" at 1 or less.
static void frame_eta(const SF3_GAME *game)
{
    if (game->eta_days != 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_eta_days_fmt, (int)game->eta_days,
                 game->eta_days <= ETA_ONE ? str_plural_one : str_plural_many);
    } else if (game->eta_hours != 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_eta_hours_fmt, (int)game->eta_hours,
                 game->eta_hours <= ETA_ONE ? str_plural_one : str_plural_many);
    } else {
        textwin_print((char *)str_eta_under_hour, COLOR_REPORT);
        return;
    }
    textwin_print(g_sprintf_buf, COLOR_REPORT);
}

// C-9: the course messages; the heading in degrees, truncating (512 gives 179).
static void frame_course(WorldDgroup *d, const SF3_GAME *game)
{
    if (d->course_message == 0) {
        return;
    }
    int16_t degrees =
        frame_s16((uint16_t)(((uint32_t)d->course_heading << FIX_SHIFT) / COURSE_DIVISOR));
    if (d->course_message <= COURSE_ADJUST) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_adjusting_course_fmt, (int)degrees);
        textwin_print(g_sprintf_buf, COLOR_REPORT);
    } else {
        char name[DESTINATION + 1];
        memcpy(name, d->destination_name, DESTINATION);
        name[DESTINATION] = '\0';
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_setting_course_fmt, name, (int)degrees);
        textwin_print(g_sprintf_buf, COLOR_REPORT);
        frame_eta(game);
    }
    d->course_message = 0;
}

// C-11: the air's message (fouled: a box with the clock suspended; deadly: game_over(1)); true when
// the game ended. GD:RL-4 (C-14): a message past g_air_messages.
static bool frame_air(WorldDgroup *d, const char *captain)
{
    if (d->air_message == 0) {
        return false;
    }
    if (d->air_message >= AIR_MESSAGES) {
        frame_fault();
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_air_message_fmt, captain,
             g_air_messages[d->air_message]);
    if (d->air_message == AIR_FOULED) {
        g_timer_suspended = 1;
        gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
        timer_resync();
        g_timer_suspended = 0;
    } else {
        textwin_print(g_sprintf_buf, COLOR_WARN);
    }
    if (d->air_message == AIR_DEADLY) {
        game_over(GAME_OVER_AIR);
        return true;
    }
    d->air_message = 0;
    return false;
}

// C-11: the instruments; in combat beyond 7000 with the combat panel shown, the travel panel back
// and the fight left. GD:RL-4 (C-14): no panel button, where the original read ->next.
static void frame_panel(const WorldDgroup *d)
{
    if (d->combat_state == 0) {
        status_panel_draw(PANEL_X, PANEL_Y);
        return;
    }
    combat_panel_draw();
    combat_ai_update();
    if (d->combat_state != COMBAT_ON || frame_below(d->enemy_dist, DISENGAGE_DIST + 1)) {
        return;
    }
    if (g_panel_last_button == NULL) {
        frame_fault();
    }
    if (g_panel_last_button->next != g_sf3.combat_buttons) {
        return;
    }
    button_panel_redraw();
    g_panel_last_button->next = g_sf3.nspace_buttons;
    gui_redraw_buttons(g_sf3.nspace_buttons);
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    combat_disengage();
}

// C-11: the crystal sphere by the new sun distance.
static void frame_sphere(WorldDgroup *d)
{
    bool reports = g_party.crew_positions[NAV_POSITION] != 0;
    if (frame_below(d->sun_dist, SPHERE_RESET)) {
        d->sphere_warning = 0;
    } else if (d->sphere_warning == 0 && !frame_below(d->sun_dist, SPHERE_NEAR + 1)) {
        if (reports) {
            textwin_print((char *)str_sphere_approaching, COLOR_REPORT);
        }
        d->sphere_warning = 1;
    } else if (d->sphere_warning == 1 && !frame_below(d->sun_dist, SPHERE_REACHED + 1)) {
        spelljam_set_mode(0);
        d->ship_obj.speed = 0;
        if (reports) {
            textwin_print((char *)str_sphere_reached, COLOR_REPORT);
        }
        d->sphere_warning = 2;
    }
}

// C-11: the navigation messages 1-6.
static void frame_nav(WorldDgroup *d)
{
    if (d->nav_message == 0) {
        return;
    }
    switch (d->nav_message) {
    case NAV_FIRST_LEG:
        textwin_print((char *)str_end_of_first_leg, COLOR_REPORT);
        break;
    case NAV_ARRIVED:
        textwin_print((char *)str_reached_destination, COLOR_REPORT);
        // The 5 bytes of "NONE" with its NUL into the 90.
        memcpy(d->destination_name, str_none_destination, sizeof str_none_destination);
        break;
    case NAV_AVOID_SUN:
        textwin_print((char *)str_avoid_sun, COLOR_REPORT);
        break;
    case NAV_HELM:
        textwin_print((char *)str_helm_not_responding, COLOR_TAKEN);
        break;
    case NAV_GRAPPLED:
        textwin_print((char *)str_still_grappled, COLOR_REPORT);
        break;
    case NAV_REDRAW:
        view_frame_draw();
        break;
    default:
        break;
    }
    d->nav_message = 0;
}

// C-12: in a field, its end after asteroid_duration seconds (the 32-bit sum of the 16-bit hour and
// minute terms and the long seconds): the spawn rules back, the line, the captain's log.
static void frame_field_end(WorldDgroup *d, SF3_GAME *game)
{
    int32_t hours = frame_s16((uint16_t)(d->hour - game->asteroid_hour));
    int32_t minutes =
        frame_s16((uint16_t)((uint16_t)(d->minute - game->asteroid_minute) * SECONDS_PER_MINUTE));
    uint32_t seconds = (uint32_t)d->second - (uint32_t)game->asteroid_second;
    int32_t elapsed = frame_s32((uint32_t)(hours * SECONDS_PER_HOUR) + (uint32_t)minutes + seconds);
    if (game->asteroid_duration >= elapsed) {
        return;
    }
    d->debris_max = DEBRIS_MAX;
    d->spawn_chance = d->ship_obj.spelljamming == 0 && d->combat_state == 0 ? SPAWN_CHANCE : 0;
    if (g_party.crew_positions[NAV_POSITION] != 0) {
        textwin_print((char *)str_leaving_asteroid_field, COLOR_REPORT);
    }
    // [DR-1.0.1 #219]
    caplog_entry_begin(&g_world);
    if (d->asteroid_hits == 0) {
        caplog_append((char *)str_log_asteroid_no_damage);
    } else {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_log_asteroid_hits_fmt,
                 (int)d->asteroid_hits);
        caplog_append(g_sprintf_buf);
    }
    // [DR-1.0.1 #219]
    caplog_entry_end(&g_world);
    d->asteroid_hits = 0;
    d->in_asteroid_field = 0;
    d->debris_max = DEBRIS_MAX;
}

// C-13: docking: out of combat the view cleared, the clock stopped, the crew's levels and healing
// and the orbit menu; always the ship off the planet.
static void frame_dock(WorldDgroup *d)
{
    if (d->combat_state == 0) {
        frame_free_enemy_images();
        for (int i = 0; i < DEBRIS; i++) {
            d->debris[i].view = 0;
        }
        for (int i = 0; i < DUST; i++) {
            d->space_dust[i].active = 0;
        }
        clock_set_rate(&g_world, 0);
        view_frame_draw();
        crew_advance_levels();
        crew_heal_travel_days(&g_world, &g_party);
        planet_orbit_menu(d->dock_planet);
        g_sf3.status_panel_redraw = 1;
    }
    ship_leave_planet(&g_world, d->dock_planet, DOCK_SCALE, DOCK_EXTRA);
    d->docking = 0;
    view_frame_draw();
}

// TA-1.0.1.6 §4.6 (CP_152 C-1 to C-14, D-1 to D-6): sf3-travel.md's frame in the original's order:
// the story's encounters, the GUI event and keys, the weapons, the screen update with the sky, the
// calendar's day (CALENDAR_DAY in place of travel_day_update: §4.3), the stars and the objects
// (GD:PD-19's 33 records: AD-5), the collisions and impacts, the reports and messages, the
// instruments, then the asteroid field or the docking and the hull. Every draw is brand_rand's
// here (FRAME_ROLL); each game_over is followed by a return. Original: SF3 wildspace_view_frame
// (CODE_04E5:35A3)
void wildspace_view_frame(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    char captain[CAPTAIN_NAME + 1];
    memcpy(captain, g_party.crew[0].name, CAPTAIN_NAME);
    captain[CAPTAIN_NAME] = '\0';
    if (d->docking == 0) {
        if (d->story_stage == STAGE_7 && d->story_arg != 0 && d->story_count < STAGE_7_ENCOUNTERS &&
            d->story_trigger != 0 && d->combat_state == 0) {
            d->story_count = frame_s16((uint16_t)(d->story_count + 1));
            encounter_start();
            d->story_trigger = 0;
        }
        if (d->story_stage == STAGE_9 && d->story_trigger != 0 && d->combat_state == 0) {
            d->story_trigger = 0;
            encounter_start();
        }
    }
    if (frame_gui(d)) {
        return;
    }
    if (d->wild_event.type == EV_FIRE || d->wild_event.type == EV_FIRE_HELD) {
        fire_weapons();
    }
    screen_update_begin();
    combat_arcs_update(&g_world);
    if (d->combat_state == COMBAT_ON) {
        frame_combat_timers(d, game);
    }
    if (d->in_asteroid_field != 0) {
        debris_spawn(&g_world, (int16_t)(FRAME_ROLL(SPAWN_SPREAD) + SPAWN_FIELD), &g_rand);
    } else if (d->jam_mode == 0 && FRAME_ROLL(SPAWN_PERCENT) < d->spawn_chance) {
        debris_spawn(&g_world, (int16_t)(FRAME_ROLL(SPAWN_SPREAD) + SPAWN_FAR), &g_rand);
    }
    if (g_prefs.button_anims != 0) {
        gui_update_anims(g_screen_buttons);
    }
    gfx_fill_area(frame_sky_color(d), VIEW_X1, VIEW_Y1, VIEW_X2, VIEW_Y2);
    drawbuf_mark_dirty(&g_view_rect);
    tick_calendar_run(CALENDAR_DAY);
    int16_t heading = d->ship_obj.heading;
    d->ship_obj.heading =
        frame_s16((uint16_t)((uint16_t)(heading + d->ship_obj.view) & ANGLE_MASK));
    for (int i = 0; i < STARS; i++) {
        view_draw_star(&d->ship_obj, &d->stars[i]);
    }
    d->ship_obj.heading = heading;
    if (frame_objects(d)) {
        return;
    }
    ship_collision_test(&g_world, COLLIDE_RANGE, COLLIDE_SIZE);
    debris_bounce_update(&g_world, &g_rand);
    if (d->enemy_present != 0) {
        // [DR-1.0.1 #219]
        enemy_debris_collide(&g_world, COLLIDE_RANGE, COLLIDE_SIZE, &g_rand);
    }
    if (game->collision != 0) {
        if (game->collision == COLLISION_SHIP) {
            ship_collision_resolve();
        } else if (game->collision == COLLISION_DEBRIS) {
            debris_hit_ship();
        }
        game->collision = 0;
    }
    shot_impacts_update();
    static const char *const dealt[2] = {str_we_hit_fmt, str_we_hit_times_fmt};
    static const char *const taken[2] = {str_hit_fmt, str_hit_times_fmt};
    frame_reports(captain, game->damage_dealt, game->hits_dealt, &game->rigging_hits_dealt,
                  &game->enemy, dealt, str_enemy_rigging_damaged, COLOR_REPORT, COLOR_INFO);
    if (game->hits_taken[0] != 0) {
        view_shake(SHAKES, VIEW_X1, VIEW_Y1, VIEW_X2, VIEW_Y2);
    }
    frame_reports(captain, game->damage_taken, game->hits_taken, &game->rigging_hits_taken,
                  &game->ship, taken, str_our_rigging_damaged, COLOR_TAKEN, COLOR_TAKEN);
    if (game->enemy_badly_damaged == 0 && game->enemy.hull < frame_sar(game->enemy.hull_max, 1)) {
        game->enemy_badly_damaged = 1;
        ship_critical_damage(FRAME_ROLL(CRIT_ROLLS), 1);
    }
    if (game->badly_damaged == 0 && game->ship.hull < frame_sar(game->ship.hull_max, 1)) {
        game->badly_damaged = 1;
        ship_critical_damage(FRAME_ROLL(CRIT_ROLLS), 0);
        textwin_print((char *)str_ship_badly_damaged, COLOR_WARN);
    }
    if (frame_air(d, captain)) {
        return;
    }
    frame_course(d, game);
    frame_panel(d);
    frame_sphere(d);
    frame_nav(d);
    screen_update_end();
    if (d->docking != 0) {
        frame_dock(d);
    } else if (d->in_asteroid_field != 0) {
        frame_field_end(d, game);
    } else if (game->asteroid_day != d->day) {
        int16_t days = frame_s16((uint16_t)(game->asteroid_day - d->day));
        if (days < 0) {
            days = frame_s16((uint16_t)(0u - (uint16_t)days));
        }
        game->asteroid_day = d->day;
        for (int16_t i = 0; i < days; i++) {
            if (FRAME_ROLL(ASTEROID_ROLLS) < ASTEROID_CHANCE && d->docking == 0) {
                asteroid_field_enter();
                break;
            }
        }
    }
    if (game->ship.hull < 1) {
        game_over(GAME_OVER_HULL);
        return;
    }
}

// [DR-1.0.1 #163] D-2, C-11: one of the strip's or the panel's images drawn at (x, y) as loaded
// (msh_draw). GD:RL-4 (AD-8): a NULL image, where the original drew through NULL, is FATAL_PORT
// with the drawer's name; wildspace_screen_init loads every one or the program exits, and only
// the teardown after the last frame frees them.
static void frame_image_draw(uint8_t *img, int16_t x, int16_t y, const char *name)
{
    if (img == NULL) {
        proc_fatal(FATAL_PORT, 0, name);
    }
    msh_draw(img, x, y);
}

// [DR-1.0.1 #163] TA-1.0.1.6 §4.6 (CP_163 C-8, C-11, D-2, D-3): the frame around the view.
// Saving off, clearvw (view_frame_images[4]) at (2Ch, 0), saving off; then, not docking, not
// spelljamming and no GUI event pending, the view direction's frame (compared unsigned): 0 bowvw
// ([0]) at (41h, 0), 100h starvw ([3]) at (31h, 0), 200h sternvw ([2]) at (3Dh, 0), 300h portvw
// ([1]) at (3Eh, 0), any other none. Saving stays off (the original's). GD:RL-4 (AD-8): a NULL
// image where it is drawn (frame_image_draw).
// Original: SF3 view_frame_draw (CODE_0FC6:37C0)
void view_frame_draw(void)
{
    SJ_TRACE_FN();
    const WorldDgroup *d = &g_world.dgroup;
    uint8_t *const *img = g_sf3.view_frame_images;
    g_drawbuf_erase_enabled = 0;
    frame_image_draw(img[CLEARVW], CLEARVW_X, STRIP_Y, "view_frame_draw");
    g_drawbuf_erase_enabled = 0;
    if (d->docking != 0 || d->ship_obj.spelljamming != 0 || d->gui_event_pending != 0) {
        return;
    }
    switch ((uint16_t)d->ship_obj.view) {
    case VIEW_F6:
        frame_image_draw(img[BOWVW], BOWVW_X, STRIP_Y, "view_frame_draw");
        break;
    case VIEW_F8:
        frame_image_draw(img[STARVW], STARVW_X, STRIP_Y, "view_frame_draw");
        break;
    case VIEW_F9:
        frame_image_draw(img[STERNVW], STERNVW_X, STRIP_Y, "view_frame_draw");
        break;
    case VIEW_F7:
        frame_image_draw(img[PORTVW], PORTVW_X, STRIP_Y, "view_frame_draw");
        break;
    default:
        break;
    }
}

// [DR-1.0.1 #163] TA-1.0.1.6 §4.6 (CP_163 C-9, D-2): w's speed for the panel into buf, which
// holds at least 9 bytes: "%d" of the signed 16-bit speed when not spelljamming, else "SPELLJAM";
// at most 9 bytes with the NUL written. Returns buf.
// Original: SF3 speed_text (CODE_04E5:1A67)
char *speed_text(World *w, char *buf)
{
    SJ_TRACE_FN();
    const SPACE_OBJECT *ship = &w->dgroup.ship_obj;
    if (ship->spelljamming == 0) {
        snprintf(buf, SPEED_TEXT_MAX, str_panel_number_fmt, (int)ship->speed);
    } else {
        memcpy(buf, str_spelljam, sizeof str_spelljam);
    }
    return buf;
}

// [DR-1.0.1 #163] A 16-bit sum, as the original's ADD.
static int16_t frame_add16(int16_t a, int16_t b)
{
    return frame_s16((uint16_t)((uint16_t)a + (uint16_t)b));
}

// [DR-1.0.1 #163] TA-1.0.1.6 §4.6, AD-9 (CP_163 C-10, C-11, D-2, D-3): the travel status panel at
// (x, y). Saving off, status_panel_image at (x + ABh, y + 4); with status_panel_redraw, saving off,
// status_panel_image2 at (x + ABh, y + 28h) and the flag 0; saving on; in colour 10h, shadowed,
// each formatted into g_sprintf_buf: "SPEED: %s" (speed_text into a 26-byte buffer, zeroed: the
// original's was not, and speed_text writes its NUL) at (x + B1h, y + 0Ah), "HEADING: %d" (the
// low word of (zero-extended heading << 12) / 11651) at (x + FAh, y + 0Ah), "DESTINATION: %s"
// (the 90 bytes copied NUL-ended: CP_152 D-5) at (x + B1h, y + 15h) and "LOCATION: %s"
// (WILDSPACE, or while docking the docked planet's 20-byte name copied NUL-ended) at (x + B1h,
// y + 20h); saving on. 16-bit coordinates. GD:RL-4 (AD-8): a NULL image where it is drawn
// (frame_image_draw) and, while docking, a dock_planet past the 8 planets, where the original read
// past them, are FATAL_PORT; dock_planet is a planet below planet_count, which is at most 8.
// Original: SF3 status_panel_draw (CODE_04E5:1AA5)
void status_panel_draw(int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    const WorldDgroup *d = &g_world.dgroup;
    int16_t image_x = frame_add16(x, PANEL_IMAGE_DX);
    int16_t text_x = frame_add16(x, PANEL_TEXT_DX);
    g_drawbuf_erase_enabled = 0;
    frame_image_draw(g_sf3.status_panel_image, image_x, frame_add16(y, PANEL_IMAGE_DY),
                     "status_panel_draw");
    if (g_sf3.status_panel_redraw != 0) {
        g_drawbuf_erase_enabled = 0;
        frame_image_draw(g_sf3.status_panel_image2, image_x, frame_add16(y, PANEL_IMAGE2_DY),
                         "status_panel_draw");
        g_sf3.status_panel_redraw = 0;
    }
    g_drawbuf_erase_enabled = 1;

    char speed[SPEED_BUF];
    memset(speed, 0, sizeof speed);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_speed_fmt, speed_text(&g_world, speed));
    text_draw_shadowed(text_x, frame_add16(y, PANEL_SPEED_DY), PANEL_TEXT_COLOR, g_sprintf_buf);

    int16_t degrees = frame_s16(
        (uint16_t)(((uint32_t)(uint16_t)d->ship_obj.heading << FIX_SHIFT) / COURSE_DIVISOR));
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_heading_fmt, (int)degrees);
    text_draw_shadowed(frame_add16(x, PANEL_HEADING_DX), frame_add16(y, PANEL_SPEED_DY),
                       PANEL_TEXT_COLOR, g_sprintf_buf);

    char destination[DESTINATION + 1];
    memcpy(destination, d->destination_name, DESTINATION);
    destination[DESTINATION] = '\0';
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_destination_fmt, destination);
    text_draw_shadowed(text_x, frame_add16(y, PANEL_DESTINATION_DY), PANEL_TEXT_COLOR,
                       g_sprintf_buf);

    char name[PLANET_NAME + 1];
    const char *location = str_wildspace;
    if (d->docking != 0) {
        if (d->dock_planet >= PLANETS) {
            proc_fatal(FATAL_PORT, 0, "status_panel_draw");
        }
        memcpy(name, d->planets[d->dock_planet].name, PLANET_NAME);
        name[PLANET_NAME] = '\0';
        location = name;
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_location_fmt, location);
    text_draw_shadowed(text_x, frame_add16(y, PANEL_LOCATION_DY), PANEL_TEXT_COLOR, g_sprintf_buf);
    g_drawbuf_erase_enabled = 1;
}

// [DR-1.0.1 #167] The shake's constants (CP_167 C-1, C-5, D-1): the shift, the smallest side the
// port accepts, the op buffer's bytes as wildspace_screen_init allocates them, the wait's ticks.
enum { SHAKE_SHIFT = 3, SHAKE_MIN_SIDE = 4, SHAKE_OP_BYTES = 22000, SHAKE_WAIT_TICKS = 1 };

// [DR-1.0.1 #167] TA-1.0.1.6 §4.6 (CP_167 C-1, D-1): r = (x1, y1)-(x2, y2) saved into
// g_save_buffer; save_op_buffer's first (uint16)(w x h) bytes zeroed, then r less its last 3
// columns and rows saved into it; times passes (signed; none for times <= 0) each showing that
// copy 3 pixels right and down (r's left and top strips keep the picture), presenting, waiting a
// BIOS tick, putting r back and presenting. GD:RL-4 (AD-8; C-5): w or h below 4, w x h above
// 22,000 or a NULL buffer, where the original wrote past or through its buffers, is FATAL_PORT at
// entry; the shipped callers pass the view, 21,760 bytes, with both buffers allocated.
// Original: SF3 view_shake (CODE_09FC:0378)
void view_shake(int16_t times, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    SJ_TRACE_FN();
    int32_t w = (int32_t)x2 - x1 + 1;
    int32_t h = (int32_t)y2 - y1 + 1;
    if (w < SHAKE_MIN_SIDE || h < SHAKE_MIN_SIDE || (int64_t)w * h > SHAKE_OP_BYTES ||
        g_save_buffer == NULL || g_sf3.save_op_buffer == NULL) {
        proc_fatal(FATAL_PORT, 0, "view_shake");
    }
    RECT r = {x1, y1, x2, y2};
    gfx_get_area(g_save_buffer, x1, y1, x2, y2);
    memset(g_sf3.save_op_buffer, 0, (uint16_t)(w * h));
    gfx_get_area(g_sf3.save_op_buffer, x1, y1, (int16_t)(x2 - SHAKE_SHIFT),
                 (int16_t)(y2 - SHAKE_SHIFT));
    for (int16_t i = 0; i < times; i++) {
        gfx_put_area(g_sf3.save_op_buffer, (int16_t)(x1 + SHAKE_SHIFT), (int16_t)(y1 + SHAKE_SHIFT),
                     x2, y2);
        drawbuf_mark_dirty(&r);
        drawbuf_present();
        timer_wait_bios_ticks(SHAKE_WAIT_TICKS);
        gfx_put_area(g_save_buffer, x1, y1, x2, y2);
        drawbuf_mark_dirty(&r);
        drawbuf_present();
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
