// [DR-1.0.1 #146] [DR-1.0.1 #147] game/space: the wildspace screen's set-up and teardown and a new
// game (TA-1.0.1.6 §4.5, AD-1, AD-3, AD-8 (a); IP-1.0.1.6 §1; coding plans CP_146 D-2 to D-6,
// CP_147 D-1 to D-4): wildspace_screen_open, wildspace_screen_init, game_new,
// wildspace_screen_shutdown, sysmenu_load, sysmenu_free and screen_buttons_show, with the strings
// only they read (TA-1.0.1.6 §4.2). SJ_decomp src/sf3/OVL17.c, CODE_0BC5.c, OVL37.c;
// docs/game/sf3-encounters.md "The screen and a new game".
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// The strings, each under its original name with its DGROUP offset (CP_146 D-6). "SFCOMBAT" (the
// game block), "sf logic" (the unregister's name) and "shp0sx.msh" (a copy never read) have no
// reader in the port.
SPACE_STRING(str_bowvw, 6, "bowvw");                     /* 2250 */
SPACE_STRING(str_clearvw, 8, "clearvw");                 /* 226C */
SPACE_STRING(str_combat, 7, "combat");                   /* 21CC */
SPACE_STRING(str_debri0, 7, "debri0");                   /* 22B1 */
SPACE_STRING(str_exp0, 5, "exp0");                       /* 2274 */
SPACE_STRING(str_gax, 4, "gax");                         /* 2282 */
SPACE_STRING(str_navrope, 8, "navrope");                 /* 22A4 */
SPACE_STRING(str_navstat, 8, "navstat");                 /* 229C */
SPACE_STRING(str_nspace, 7, "nspace");                   /* 21C5 */
SPACE_STRING(str_portvw, 7, "portvw");                   /* 2256 */
SPACE_STRING(str_save_op, 8, "save op");                 /* 2248 */
SPACE_STRING(str_save_sf, 8, "save sf");                 /* 2240 */
SPACE_STRING(str_screen_opsf, 5, "opsf");                /* 22AC */
SPACE_STRING(str_sf_pcx, 7, "sf.pcx");                   /* 2230 */
SPACE_STRING(str_shutdown_caplog_tmp, 11, "caplog.tmp"); /* 221C */
SPACE_STRING(str_standard, 9, "standard");               /* 21BC */
SPACE_STRING(str_starvw, 7, "starvw");                   /* 2265 */
SPACE_STRING(str_sternvw, 8, "sternvw");                 /* 225D */
SPACE_STRING(str_sun0, 5, "sun0");                       /* 2279 */
SPACE_STRING(str_swxsx, 6, "swxsx");                     /* 2296 */
SPACE_STRING(str_sysmenu, 8, "sysmenu");                 /* 21B4 */
SPACE_STRING(str_wax, 4, "wax");                         /* 227E */
SPACE_STRING(str_wg0, 4, "wg0");                         /* 228B */
SPACE_STRING(str_wred, 5, "wred");                       /* 2286 */
SPACE_STRING(str_wwhite, 7, "wwhite");                   /* 228F */
// [DR-1.0.1 #147] game_new's (CP_147 D-4).
SPACE_STRING(str_anadia, 7, "ANADIA");                    /* 21D3 */
SPACE_STRING(str_chandos, 8, "CHANDOS");                  /* 21EE */
SPACE_STRING(str_coliar, 7, "COLIAR");                    /* 21DA */
SPACE_STRING(str_garden, 7, "GARDEN");                    /* 21FC */
SPACE_STRING(str_glyth, 6, "GLYTH");                      /* 21F6 */
SPACE_STRING(str_hcatha, 8, "H'CATHA");                   /* 2203 */
SPACE_STRING(str_karpri, 7, "KARPRI");                    /* 21E7 */
SPACE_STRING(str_newgame_default_pty, 12, "default.pty"); /* 2210 */
SPACE_STRING(str_newgame_none, 5, "None");                /* 220B */
SPACE_STRING(str_toril, 6, "TORIL");                      /* 21E1 */

// The original's constants: the draw buffer (57 update rectangles, a 1,024-byte erase buffer, 10
// records), the save buffers' sizes, the tables' counts and their names' digit places, the
// difficulty and speed rules, the panel's five buttons with F1-F5 as negated scan codes (3Bh
// ...), Ctrl+S's key, the controls' ids, bits and type, and the error codes (each unreachable on
// a required manifest name or a btn_load that never returns NULL: CP_146 C-3, C-4).
enum {
    SF3_N_UPDATE = 0x39,
    SF3_ERASE_SIZE = 0x400,
    SF3_N_ERASE = 10,
    SF3_SAVE_SF_SIZE = 24000,
    SF3_SAVE_OP_SIZE = 22000,
    SF3_NAME_SIZE = 20,
    SF3_FRAMES = 5,
    SF3_EFFECTS = 5,
    SF3_SUNS = 5,
    SF3_ENEMY_SHIPS = 9,
    SF3_PLANETS = 8,
    SF3_ICONS = 8,
    SF3_READY = 5,
    SF3_SHOT_SIDES = 2,
    SF3_SHOT_IMAGES = 9,
    SF3_DEBRIS = 5,
    SF3_DIGIT_EXP_SUN = 3,
    SF3_DIGIT_ICON = 2,
    SF3_DIGIT_SHOT = 4,
    SF3_DIGIT_DEBRIS = 5,
    SF3_EASY = 0,
    SF3_EASY_SPEED = 8,
    SF3_REVERSE_LIMIT = 3,
    SF3_REVERSE_MAX = 2,
    SF3_PANEL_BUTTONS = 5,
    SF3_HOTKEY_F1 = -0x3B,
    SF3_KEY_CTRL_S = 0x13,
    SF3_ID_GO = 0x14,
    SF3_ID_STOP = 0x16,
    SF3_ID_COMBAT_REPEAT = 0x18,
    SF3_ID_COMBAT_LAST_ONCE = 0x1C,
    SF3_TYPE_BUTTON = 1,
    SF3_STATE_REPEAT = 0x20,
    SF3_STATE_CLEAR = 4,
    SF3_FLAGS_CLEAR = 8,
    SF3_FLAGS_REDRAW = 1,
    SF3_ERROR_STANDARD = 0x4A,
    SF3_ERROR_NSPACE = 0x5B,
    SF3_ERROR_COMBAT = 0x6E,
    SF3_ERROR_BOWVW = 0x229,
    SF3_ERROR_PORTVW = 0x230,
    SF3_ERROR_STERNVW = 0x237,
    SF3_ERROR_STARVW = 0x23E,
    SF3_ERROR_CLEARVW = 0x245,
    SF3_ERROR_EXP = 0x24F,
    SF3_ERROR_SUN = 0x257,
    SF3_ERROR_WA = 0x267,
    SF3_ERROR_GA = 0x26F,
    SF3_ERROR_WRED = 0x275,
    SF3_ERROR_WG = 0x27C,
    SF3_ERROR_WWHITE = 0x281,
    SF3_ERROR_SW = 0x28C,
    SF3_ERROR_NAVSTAT = 0x293,
    SF3_ERROR_NAVROPE = 0x299,
    SF3_ERROR_OPSF = 0x29F,
    SF3_ERROR_DEBRI = 0x2AC
};

// [DR-1.0.1 #147] game_new's constants (CP_147 D-3): the view rectangle, the frames of one speed
// step, the ship's place (TORIL's), heading and size, the counts of planets, debris, stars,
// weapons and bridge positions, the stars' place and distance, the draws' scales (a draw is
// 0-7FFFh: the angle 0-3FFh, the row 0-87h, the colour 10h-1Fh), the sines' 1000h, the enemy
// sprite's top, the cargo load and the GUI's colours.
enum {
    SF3_VIEW_X1 = 8,
    SF3_VIEW_Y1 = 7,
    SF3_VIEW_X2 = 0xA7,
    SF3_VIEW_Y2 = 0x8E,
    SF3_SPEED_FRAME = 100000,
    SF3_SHIP_CELL_Y = -200,
    SF3_SHIP_SYS_X = 1068,
    SF3_SHIP_SYS_Y = -704,
    SF3_SHIP_HEADING = 0x200,
    SF3_SHIP_SIZE = 2000,
    SF3_SONG_TRAVEL = 1,
    SF3_PLANET_COUNT = 8,
    SF3_SPAWN_CHANCE = 5,
    SF3_DEBRIS_MAX = 4,
    SF3_DEBRIS_SLOTS = 12,
    SF3_DEBRIS_KIND = 1,
    SF3_STARS = 100,
    SF3_STAR_X = 100,
    SF3_STAR_Y = 1000,
    SF3_STAR_DIST = 24999,
    SF3_RAND_RANGE = 0x8000,
    SF3_ANGLE_SHIFT = 10,
    SF3_FIX_ONE = 0x1000,
    SF3_STAR_ROWS = 0x88,
    SF3_COLOR_SHIFT = 4,
    SF3_STAR_COLOR_BASE = 0x10,
    SF3_ENEMY_SPRITE_TOP = 0x44,
    SF3_WEAPONS = 10,
    SF3_CARGO_LOAD = 5,
    SF3_BRIDGE = 6,
    SF3_GUI_LIGHT = 0x24,
    SF3_GUI_FACE = 0x27,
    SF3_GUI_DARK = 0x3E
};

// [DR-1.0.1 #147] TA-1.0.1.6 §4.5, AD-3 (TA-1.0.1.5 AD-9): the far pointers ship.party (&g_party,
// 36E2:8B43) and ship.weapons (g_game->weapons, 68A0:03D6) as P4.11's S1.GSF holds them, the offset
// in the low word.
static const uint32_t sf3_ship_party_far = 0x36E28B43u;
static const uint32_t sf3_ship_weapons_far = 0x68A003D6u;

// [DR-1.0.1 #147] The 8 planets in index order (CP_147 D-2): a table where the original assigns
// each field; code shape only.
typedef struct Sf3PlanetInit {
    int32_t orbit;
    int16_t angle, period, period_unit, unknown_24, color;
    const char *name;
} Sf3PlanetInit;

static const Sf3PlanetInit sf3_planets[SF3_PLANET_COUNT] = {
    {0x140, 500, 42, 1, 2, 2, str_anadia},   {0x280, 300, 6, 2, 7, 10, str_coliar},
    {0x500, 350, 9, 2, 5, 9, str_toril},     {0x780, 900, 15, 2, 4, 3, str_karpri},
    {0xA00, 200, 2, 3, 6, 11, str_chandos},  {0x1900, 600, 10, 3, 5, 10, str_glyth},
    {0x1E00, 100, 30, 3, 1, 10, str_garden}, {0x2800, 0, 59, 3, 3, 1, str_hcatha}};

// Port-only: the byte as the original's signed char, without an implementation-defined conversion
// (CODE_GUIDELINE §Data).
static int16_t sf3_s8(uint8_t b) { return b < 0x80u ? (int16_t)b : (int16_t)((int)b - 0x100); }

// Port-only: the original's strcpy into the name buffer; every text is one of the strings above,
// at most 7 characters. The analyzer asks for Annex K's memcpy_s, which is not portable C (TA-1.0.1
// AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
static void sf3_copy(char *buf, const char *text) { memcpy(buf, text, strlen(text) + 1); }
// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// Port-only: one image, error_exit(code) when it cannot be loaded.
static uint8_t *sf3_load(const char *name, int16_t code)
{
    uint8_t *img = msh_load(name);
    if (img == NULL) {
        error_exit(code);
    }
    return img;
}

// Port-only: the images base with '0' + i at the digit's place into table[i], i < count, each
// error_exit(code) when it cannot be loaded, as the original's loops.
static void sf3_load_table(uint8_t **table, int16_t count, const char *base, size_t digit,
                           int16_t code)
{
    char name[SF3_NAME_SIZE];
    sf3_copy(name, base);
    for (int16_t i = 0; i < count; i++) {
        name[digit] = (char)('0' + i);
        table[i] = msh_load(name);
        if (table[i] == NULL) {
            error_exit(code);
        }
    }
}

// Original: SF3 wildspace_screen_open (CODE_0BC5:32A7)
void wildspace_screen_open(void)
{
    SJ_TRACE_FN();
    wildspace_screen_init();
    sysmenu_load();
    screen_buttons_show();
    g_timer_suspended = 0;
    input_flush();
}

// TA-1.0.1.6 §4.5 (CP_146 C-2, C-4, D-2 to D-4): the original's order. The draw buffer's NULL is
// kept (its one reader, the teardown's drawbuf_free, takes NULL); the game block has no
// counterpart (it is g_world.game); a save buffer's NULL is AD-8 (a)'s FATAL_PORT right after its
// call. GD:RL-10: the debris images for a DOS other than 4. The speed rules read the ship's speed
// as a signed char, as the original; reverse_speed_max is the World's (C-2). Original: SF3
// wildspace_screen_init (OVL17:0B03)
void wildspace_screen_init(void)
{
    SJ_TRACE_FN();
    g_sf3.wild_drawbuf =
        drawbuf_create(g_screen_width, g_screen_height, 0, SF3_N_UPDATE, SF3_ERASE_SIZE,
                       SF3_N_ERASE, &g_sf3.wild_drawbuf_pos, &g_sf3.wild_drawbuf_margin);
    pcx_show(str_sf_pcx);
    drawbuf_present_full();
    game_new();
    g_save_buffer = mem_alloc(str_save_sf, SF3_SAVE_SF_SIZE);
    if (g_save_buffer == NULL) {
        proc_fatal(FATAL_PORT, 0, "wildspace_screen_init");
    }
    g_sf3.save_op_buffer = mem_alloc(str_save_op, SF3_SAVE_OP_SIZE);
    if (g_sf3.save_op_buffer == NULL) {
        proc_fatal(FATAL_PORT, 0, "wildspace_screen_init");
    }
    g_sf3.view_frame_images[0] = sf3_load(str_bowvw, SF3_ERROR_BOWVW);
    g_sf3.view_frame_images[1] = sf3_load(str_portvw, SF3_ERROR_PORTVW);
    g_sf3.view_frame_images[2] = sf3_load(str_sternvw, SF3_ERROR_STERNVW);
    g_sf3.view_frame_images[3] = sf3_load(str_starvw, SF3_ERROR_STARVW);
    g_sf3.view_frame_images[4] = sf3_load(str_clearvw, SF3_ERROR_CLEARVW);
    sf3_load_table(g_sf3.effect_images, SF3_EFFECTS, str_exp0, SF3_DIGIT_EXP_SUN, SF3_ERROR_EXP);
    sf3_load_table(g_sf3.sun_images, SF3_SUNS, str_sun0, SF3_DIGIT_EXP_SUN, SF3_ERROR_SUN);
    for (int16_t i = 0; i < SF3_ENEMY_SHIPS; i++) {
        g_sf3.enemy_ship_images[i] = NULL;
    }
    for (int16_t i = 0; i < SF3_PLANETS; i++) {
        g_sf3.planet_images[i] = NULL;
    }
    sf3_load_table(g_sf3.icon_own_ship, SF3_ICONS, str_wax, SF3_DIGIT_ICON, SF3_ERROR_WA);
    sf3_load_table(g_sf3.icon_enemy_ship, SF3_ICONS, str_gax, SF3_DIGIT_ICON, SF3_ERROR_GA);
    g_sf3.icon_weapon_broken = sf3_load(str_wred, SF3_ERROR_WRED);
    sf3_load_table(g_sf3.icon_weapon_ready, SF3_READY, str_wg0, SF3_DIGIT_ICON, SF3_ERROR_WG);
    g_sf3.icon_weapon_loading = sf3_load(str_wwhite, SF3_ERROR_WWHITE);
    char name[SF3_NAME_SIZE];
    sf3_copy(name, str_swxsx);
    for (int16_t c = 0; c < SF3_SHOT_SIDES; c++) {
        name[SF3_DIGIT_ICON] = (char)('0' + c);
        for (int16_t e = 0; e < SF3_SHOT_IMAGES; e++) {
            name[SF3_DIGIT_SHOT] = (char)('0' + e);
            g_sf3.shot_images[c * SF3_SHOT_IMAGES + e] = sf3_load(name, SF3_ERROR_SW);
        }
    }
    g_sf3.status_panel_image = sf3_load(str_navstat, SF3_ERROR_NAVSTAT);
    g_sf3.status_panel_image2 = sf3_load(str_navrope, SF3_ERROR_NAVROPE);
    uint8_t *opsf = sf3_load(str_screen_opsf, SF3_ERROR_OPSF);
    mem_free(opsf, str_screen_opsf);
    if (g_prefs.music != 0) {
        mel_music_play(g_world.dgroup.travel_song);
    }
    sf3_load_table(g_sf3.debris_images, SF3_DEBRIS, str_debri0, SF3_DIGIT_DEBRIS, SF3_ERROR_DEBRI);
    timer_set_tick_handler(wildspace_tick);
    const int16_t keys[1] = {SF3_KEY_CTRL_S};
    hotkeys_set(music_toggle_hotkey, 1, keys);
    g_sf3.quit_to_dos = 0;
    SHIP *ship = &g_world.game.ship;
    ship_crew_update(&g_world, &g_party, ship, g_world.game.maneuver_penalty);
    if (g_prefs.difficulty == SF3_EASY) {
        ship->maneuver = 0;
    }
    ship_speed_update(&g_party, ship, g_world.game.speed_penalty, &g_rand);
    if (g_prefs.difficulty == SF3_EASY && sf3_s8(ship->speed) < SF3_EASY_SPEED) {
        ship->speed = SF3_EASY_SPEED;
    }
    int16_t speed = sf3_s8(ship->speed);
    g_world.dgroup.reverse_speed_max =
        (int16_t)(speed < SF3_REVERSE_LIMIT ? speed : SF3_REVERSE_MAX);
    shutdown_register(wildspace_screen_shutdown, str_save_sf + 5);
}

// [DR-1.0.1 #147] TA-1.0.1.6 §4.5 (CP_147 C-1 to C-6, D-1): g_world for a new game in the
// original's order. dgroup and game zeroed (the original's two memsets), the owners OWNER_NONE;
// heading_dot, nav_blink_tick and enemy_crew keep their values. GD:RL-10: the spawn chance and
// debris for a DOS other than 4. GD:RL-8: three draws from &g_rand per star (angle, row, colour),
// a signed division truncating toward zero for the sines, as Borland's LDIV. ship_load points
// weapons_items at game.weapons; the far pointers take S1.GSF's bytes (AD-3). The EASY tests read
// g_prefs as it was at entry, before prefs_load replaces it, as the original's; the speed is read
// as a signed char. The bridge takes the low bytes of crew[i]'s THAC0 and id, as the original's
// byte reads. [DR-1.0.1 #173] The enemy crew table zero, every entry, with the game block, where
// the original's memset of the block cleared its 120 words (TA-1.0.1.6 §4.5, GD:PD-69).
// Original: SF3 game_new (OVL17:0268)
void game_new(void)
{
    SJ_TRACE_FN();
    static const WorldDgroup zero_dgroup = {0};
    static const SF3_GAME zero_game = {0};
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    *d = zero_dgroup;
    *game = zero_game;
    for (size_t i = 0; i < sizeof g_world.enemy_crew_hp / sizeof g_world.enemy_crew_hp[0]; i++) {
        g_world.enemy_crew_hp[i] = 0; // [DR-1.0.1 #173]
    }
    WorldOwners *owners = &g_world.owners;
    for (size_t i = 0; i < sizeof owners->port / sizeof owners->port[0]; i++) {
        owners->port[i] = OWNER_NONE;
        for (size_t j = 0; j < sizeof owners->building[i] / sizeof owners->building[i][0]; j++) {
            owners->building[i][j] = OWNER_NONE;
        }
    }
    game->speed_frame = SF3_SPEED_FRAME;
    g_view_rect.x1 = SF3_VIEW_X1;
    g_view_rect.y1 = SF3_VIEW_Y1;
    g_view_rect.x2 = SF3_VIEW_X2;
    g_view_rect.y2 = SF3_VIEW_Y2;
    clock_set_rate(&g_world, 0);
    d->travel_song = SF3_SONG_TRAVEL;
    SPACE_OBJECT *ship_obj = &d->ship_obj;
    ship_obj->pos.x = 0;
    ship_obj->pos.y = 0;
    ship_obj->pos.cell_x = 0;
    ship_obj->pos.cell_y = SF3_SHIP_CELL_Y;
    ship_obj->pos.sys_x = SF3_SHIP_SYS_X;
    ship_obj->pos.sys_y = SF3_SHIP_SYS_Y;
    ship_obj->heading = SF3_SHIP_HEADING;
    ship_obj->speed = 0;
    ship_obj->size = SF3_SHIP_SIZE;
    ship_obj->alt = 0;
    ship_obj->view = 0;
    ship_obj->kind = 0;
    d->planet_count = SF3_PLANET_COUNT;
    for (int16_t i = 0; i < SF3_PLANET_COUNT; i++) {
        PLANET *p = &d->planets[i];
        const Sf3PlanetInit *init = &sf3_planets[i];
        p->index = i;
        p->orbit = init->orbit;
        p->angle = init->angle;
        p->period = init->period;
        p->period_unit = init->period_unit;
        p->unknown_24 = init->unknown_24;
        p->color = init->color;
        sf3_copy(p->name, init->name);
    }
    sf3_copy(d->destination_name, str_newgame_none);
    game_clock_tick();
    game->wages_year = d->year;
    game->wages_day = d->day;
    for (int16_t i = 0; i < (int16_t)d->planet_count; i++) {
        planet_orbit_advance(&g_world, i, 1);
    }
    d->spawn_chance = SF3_SPAWN_CHANCE;
    d->debris_max = SF3_DEBRIS_MAX;
    for (int16_t i = 0; i < SF3_DEBRIS_SLOTS; i++) {
        d->debris[i].view = 0;
        d->debris[i].kind = SF3_DEBRIS_KIND;
    }
    for (int16_t i = 0; i < SF3_STARS; i++) {
        SPACE_STAR *star = &d->stars[i];
        int16_t r = brand_rand(&g_rand);
        star->pos.cell_x = 0;
        star->pos.cell_y = 0;
        star->pos.x = SF3_STAR_X;
        star->pos.y = SF3_STAR_Y;
        int16_t angle = (int16_t)(((int32_t)r << SF3_ANGLE_SHIFT) / SF3_RAND_RANGE);
        star->pos.sys_x = (int32_t)fix_sin(angle) * SF3_STAR_DIST / SF3_FIX_ONE;
        star->pos.sys_y = (int32_t)fix_cos(angle) * SF3_STAR_DIST / SF3_FIX_ONE;
        r = brand_rand(&g_rand);
        star->y = (int16_t)((int32_t)r * SF3_STAR_ROWS / SF3_RAND_RANGE);
        r = brand_rand(&g_rand);
        star->color =
            (int16_t)(((int32_t)r << SF3_COLOR_SHIFT) / SF3_RAND_RANGE + SF3_STAR_COLOR_BASE);
    }
    d->enemy_sprite_top = SF3_ENEMY_SPRITE_TOP;
    SHIP *ship = &game->ship;
    ship_load(ship, game->weapons, -1);
    ship->party = sf3_ship_party_far;
    ship->weapons = sf3_ship_weapons_far;
    game->weapon_count = 0;
    ship->cargo_load = SF3_CARGO_LOAD;
    for (int16_t i = 0; i < SF3_WEAPONS && game->weapons[i].id != 0; i++) {
        game->weapon_count++;
        game->weapons[i].charges = 1;
    }
    party_read(&g_party, str_newgame_default_pty);
    g_party.unknown_00 = 0;
    crew_census(&g_world, &g_party);
    air_replenish(&g_world, &g_party);
    ship_speed_update(&g_party, ship, 0, &g_rand);
    if (g_prefs.difficulty == SF3_EASY && sf3_s8(ship->speed) < SF3_EASY_SPEED) {
        ship->speed = SF3_EASY_SPEED;
    }
    ship_crew_update(&g_world, &g_party, ship, 0);
    if (g_prefs.difficulty == SF3_EASY) {
        ship->maneuver = 0;
    }
    int16_t speed = sf3_s8(ship->speed);
    d->reverse_speed_max = (int16_t)(speed < SF3_REVERSE_LIMIT ? speed : SF3_REVERSE_MAX);
    prefs_load(&g_prefs);
    for (int16_t i = 0; i < SF3_BRIDGE; i++) {
        if (g_party.crew_positions[i] == 0) {
            const CHARACTER *ch = &g_party.crew[i];
            g_party.position_thac0[i] = (uint8_t)((uint16_t)ch->thac0 & 0xFFu);
            g_party.position_level[i] = ch->level;
            g_party.crew_positions[i] = (uint8_t)((uint16_t)ch->id & 0xFFu);
        }
    }
    game->small_arms_ready = 1;
    game->enemy_small_arms_ready = 1;
    gui_set_colors(SF3_GUI_LIGHT, SF3_GUI_FACE, SF3_GUI_DARK);
}

// TA-1.0.1.6 §4.5 (CP_146 D-2): the original's loops in its order, the NULL tests where it makes
// them; g_game's free has no counterpart; CAPLOG.TMP is the hand-off store's (U§4.3 rule 3), its
// result ignored; the port's unregister takes the handler alone, so "sf logic" has no
// counterpart. The pointers keep their values, as the original's. Original: SF3
// wildspace_screen_shutdown (OVL17:0891)
void wildspace_screen_shutdown(void)
{
    SJ_TRACE_FN();
    mouse_hide();
    timer_disable_tick_handler();
    mem_free(g_save_buffer, NULL);
    mem_free(g_sf3.save_op_buffer, NULL);
    for (int16_t i = 0; i < SF3_SUNS; i++) {
        mem_free_wrapper(g_sf3.sun_images[i], NULL);
    }
    for (int16_t i = 0; i < SF3_EFFECTS; i++) {
        mem_free_wrapper(g_sf3.effect_images[i], NULL);
    }
    for (int16_t i = 0; i < SF3_FRAMES; i++) {
        mem_free_wrapper(g_sf3.view_frame_images[i], NULL);
    }
    for (int16_t i = 0; i < SF3_ENEMY_SHIPS; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
        }
    }
    for (int16_t i = 0; i < SF3_DEBRIS; i++) {
        if (g_sf3.debris_images[i] != NULL) {
            mem_free_wrapper(g_sf3.debris_images[i], NULL);
        }
    }
    for (int16_t i = 0; i < SF3_ICONS; i++) {
        mem_free_wrapper(g_sf3.icon_own_ship[i], NULL);
        mem_free_wrapper(g_sf3.icon_enemy_ship[i], NULL);
    }
    mem_free_wrapper(g_sf3.icon_weapon_broken, NULL);
    for (int16_t i = 0; i < SF3_READY; i++) {
        mem_free_wrapper(g_sf3.icon_weapon_ready[i], NULL);
    }
    mem_free_wrapper(g_sf3.icon_weapon_loading, NULL);
    for (int16_t i = 0; i < SF3_PLANETS; i++) {
        if (g_sf3.planet_images[i] != NULL) {
            mem_free_wrapper(g_sf3.planet_images[i], NULL);
        }
    }
    for (int16_t c = 0; c < SF3_SHOT_SIDES; c++) {
        for (int16_t e = 0; e < SF3_SHOT_IMAGES; e++) {
            mem_free_wrapper(g_sf3.shot_images[c * SF3_SHOT_IMAGES + e], NULL);
        }
    }
    if (g_sf3.status_panel_image != NULL) {
        mem_free_wrapper(g_sf3.status_panel_image, NULL);
    }
    if (g_sf3.status_panel_image2 != NULL) {
        mem_free_wrapper(g_sf3.status_panel_image2, NULL);
    }
    drawbuf_free(g_sf3.wild_drawbuf);
    (void)files_unlink(str_shutdown_caplog_tmp);
    shutdown_unregister(wildspace_screen_shutdown);
}

// TA-1.0.1.6 §4.5 (CP_146 C-3, C-5, D-2, D-5): the original's walks. Its quirk is kept: the tests
// before error_exit(5Bh) and (6Eh) read g_screen_buttons, not the chain just loaded. GD:RL-4
// (AD-8 (a)): a STANDARD.BTN whose first five controls are not five buttons with records, where
// the original wrote through NULL or into another record, is FATAL_PORT before the write; the
// shipped file holds five. Original: SF3 sysmenu_load (OVL17:0057)
void sysmenu_load(void)
{
    SJ_TRACE_FN();
    g_screen_buttons = btn_load(str_standard);
    if (g_screen_buttons == NULL) {
        error_exit(SF3_ERROR_STANDARD);
    }
    GADGET *g = g_screen_buttons;
    for (int16_t i = 0; i < SF3_PANEL_BUTTONS; i++) {
        if (i > 0) {
            g = g->next;
        }
        if (g == NULL || g->type != SF3_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "sysmenu_load");
        }
        ((GUI_BUTTON *)g->data)->hotkey = (int16_t)(SF3_HOTKEY_F1 - i);
    }
    g_panel_last_button = g;
    g_sf3.nspace_buttons = btn_load(str_nspace);
    if (g_screen_buttons == NULL) {
        error_exit(SF3_ERROR_NSPACE);
    }
    g_panel_last_button->next = g_sf3.nspace_buttons;
    for (GADGET *c = g_sf3.nspace_buttons; c != NULL; c = c->next) {
        if (c->id != SF3_ID_GO && c->id != SF3_ID_STOP) {
            c->state |= SF3_STATE_REPEAT;
            c->state &= (uint16_t)~SF3_STATE_CLEAR;
        }
        c->flags &= (uint16_t)~SF3_FLAGS_CLEAR;
    }
    g_sf3.combat_buttons = btn_load(str_combat);
    if (g_screen_buttons == NULL) {
        error_exit(SF3_ERROR_COMBAT);
    }
    for (GADGET *c = g_sf3.combat_buttons; c != NULL; c = c->next) {
        if (c->id == SF3_ID_COMBAT_REPEAT || c->id > SF3_ID_COMBAT_LAST_ONCE) {
            c->state |= SF3_STATE_REPEAT;
            c->state &= (uint16_t)~SF3_STATE_CLEAR;
        }
        c->flags &= (uint16_t)~SF3_FLAGS_CLEAR;
    }
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    shutdown_register(sysmenu_free, str_sysmenu);
}

// TA-1.0.1.6 §4.5 (CP_146 D-2, D-5): GD:RL-4 (AD-8 (a)): without a panel, where the original wrote
// through NULL, FATAL_PORT; the handler is registered only after sysmenu_load sets it. The
// "sysmenu" name of the unregister has no counterpart. Original: SF3 sysmenu_free (OVL17:0000)
void sysmenu_free(void)
{
    SJ_TRACE_FN();
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "sysmenu_free");
    }
    g_panel_last_button->next = NULL;
    gui_controls_free(g_screen_buttons);
    gui_controls_free(g_sf3.nspace_buttons);
    gui_controls_free(g_sf3.combat_buttons);
    shutdown_unregister(sysmenu_free);
}

// Original: SF3 screen_buttons_show (OVL37:008E)
void screen_buttons_show(void)
{
    SJ_TRACE_FN();
    for (GADGET *c = g_screen_buttons; c != NULL; c = c->next) {
        c->flags |= SF3_FLAGS_REDRAW;
    }
    gui_draw_controls(g_screen_buttons);
    gui_start_anims(g_screen_buttons);
}
