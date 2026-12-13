// [DR-1.0.1 #310] game/deck's round's end (TA-1.0.1.10 §4.1, §4.2, §4.6, §4.11, AD-4, AD-12,
// AD-13, AD-17; GD-1.0.1 RL-1, RL-2, PD-34, PD-35, PD-63, PD-88; coding plan CP_310 D-1 to D-8):
// the main panel's TALK and preferences screens, the disengage roll, the main and walk panels'
// buttons, the lasting conditions, the armour class in the fight, the crew files' updates, the
// figures' recount with the switch into a walk, and combat_round_end (SJ_decomp src/otc/OVL03.c;
// docs/game/otc-fight.md "Part 3 (P5.63): the panels and the round's end", "Quirks (P5.63)"), as
// the original in its order, with the tables and strings they read.
#include "game/deck/deck.h"
#include "deck_internal.h"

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

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// [DR-1.0.1 #310] snprintf, memset, memmove and memchr are bounded here; the analyzer asks for
// Annex K's _s forms, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #310] The original's constants (CP_310 C-2, D-1): the phases, the buttons and their
// table's span, the panels' colours, the boxes' and messages' colours, the preferences screen's
// labels, hotkeys, group, cases and offsets, the keys and events, the conditions, the item types,
// flags and traits, the record's size and the regeneration's bits, the disengage roll's terms, the
// walk's song, the officers.
enum {
    PHASE_DONE = 3,
    PHASE_NEXT = 5,
    PHASE_WALK = 0x32,
    PHASE_WALK_ROUND = 0x33,
    BTN_FIRST = 0x14,
    BTN_SPAN = 0x10,
    BTN_ATTACK = 0,
    BTN_DEFEND = 1,
    BTN_FLEE = 2,
    BTN_TALK = 3,
    BTN_VIEW = 4,
    BTN_USE = 5,
    BTN_CAST = 6,
    BTN_TURN = 7,
    BTN_QUICK = 8,
    BTN_HEAL = 9,
    BTN_BACK = 10,
    BTN_WAIT = 11,
    BTN_GUARD = 12,
    BTN_PREFS = 13,
    BTN_END = 15,
    BTN_ID_TALK = 0x17,
    BTN_ID_UNDO = 0x1E,
    WALK_FLEE = 0x14,
    WALK_HEAL = 0x15,
    WALK_LOOT = 0x16,
    PARLEY_SPAN = 6,
    PARLEY_EXIT = 5,
    GUI_LIGHT = 0xB0,
    GUI_FACE = 0xB7,
    GUI_DARK = 0xBF,
    GUI_LIGHT_OTC = 0x30,
    GUI_FACE_OTC = 0x34,
    GUI_DARK_OTC = 0x3D,
    COLOR_BOX = 0xB0,
    COLOR_MESSAGE = 0x0F,
    COLOR_ROUND = 0x0E,
    PREF_ID_MUSIC = 0x14,
    PREF_ID_SOUND = 0x15,
    PREF_ID_BARS = 0x18,
    PREF_ID_ANIMS = 0x19,
    PREF_KEY_MUSIC = 0x4D,
    PREF_KEY_SOUND = 0x45,
    PREF_KEY_BARS = 0x42,
    PREF_KEY_ANIMS = 0x41,
    PREF_GROUP = 100,
    PREF_MUSIC = 0,
    PREF_SOUND = 1,
    PREF_DIFFICULTY = 2,
    PREF_DELAYS = 3,
    PREF_BARS = 4,
    PREF_ANIMS = 5,
    PREF_SAVE = 6,
    PREF_EXIT = 7,
    PREF_CASES = 8,
    PREF_DX = 0x15,
    PREF_DY = -0x1B,
    PREF_DW = -0x22,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4,
    COND_POISON = 4,
    COND_ILL = 5,
    COND_INVISIBLE = 6,
    COND_FIRE_SHIELD = 0x19,
    COND_FIRE_SHIELD_COLD = 0x1A,
    COND_HASTE = 0x1D,
    COND_POISON_SLOWED = 0x23,
    COND_SLOW = 0x30,
    COND_NO_BLEEDING = 0x33,
    HASTE_ROUNDS = 10,
    CONDITIONS = 10,
    ITEM_READIED = 0x40,
    ITEM_SLOTS = 16,
    TYPE_ARMOUR = 9,
    TYPE_WEAPON = 0x0A,
    TYPE_POTION = 0x0E,
    TYPE_SHIELD = 0x0F,
    TRAIT_TWO_HANDED = 0x40,
    EFFECT_SPEED = 0x0E,
    EFFECT_ON = 0x40,
    RACE_MONSTER = 6,
    DEX = 5,
    WIS = 2,
    SAVES = 5,
    SAVE_SPELL = 4,
    FOE_HIT = 0xF7FF,
    REGEN_1 = 0x08,
    REGEN_2 = 0x10,
    REGEN_3 = 0x20,
    REGEN_4 = 0x40,
    HP_DEAD = -10,
    HP_BLED_OUT = -15,
    ILL_ROUNDS = 10,
    DISENGAGE_BASE = 50,
    DISENGAGE_HERE = 5,
    DISENGAGE_SIDES = 100,
    WALK_SONG = 7,
    OFFICERS = 10,
    GAME_OVER_DEFEAT = 3,
    FIG_INVISIBLE = 0x01,
    FIG_FIRE_SHIELD = 0x02,
    FIG_GUARDING = 0x04,
    ORDER_WAITED = 0x01
};

// [DR-1.0.1 #310] OTC DGROUP 0672, g_lasting_conditions (OTC.bin): 4 poisoned, 5 ill, 9, 35h, 3Bh
// mirror image, then the 0 that ends it.
static const uint8_t lasting[6] = {0x04, 0x05, 0x09, 0x35, 0x3B, 0x00};

// [DR-1.0.1 #310] OTC DGROUP 0678, g_combat_dex_ac_adjust: the armour class bonus by DEX 0-18.
// The original copies it into a 20-byte stack local and indexes it by DEX unbounded; GD-1.0.1
// PD-63 (as amended 2026-12-06, #310) gives DEX above 18 the DEX-18 entry.
static const int8_t dex_ac_adjust[19] = {0, -5, -5, -4, -3, -2, -1, 0, 0, 0,
                                         0, 0,  0,  0,  1,  2,  3,  4, 4};

// [DR-1.0.1 #310] OTC DGROUP 068B, g_wis_save_adjust: the spell save's bonus by WIS 0-20.
static const int8_t wis_save_adjust[21] = {-6, -6, -4, -3, -2, -1, 0, 0, 0, 0, 0,
                                           0,  0,  1,  2,  3,  4,  4, 4, 5, 6};

// [DR-1.0.1 #310] OTC DGROUP 06A0-07C8: the panels' boxes and the round's messages (OTC.bin). "---
// NEW ROUND ---" is writable, as the original's DGROUP: combat_message's split would cut it in
// place (CP_306 R-7; CP_310 C-6). The labels go to gui_button_set_label, which keeps the pointer.
static const char str_already_negotiated[] =
    "YOU HAVE ALREADY ATTEMPTED TO NEGOTIATE THIS TURN.";                            /* 06A0 */
static const char str_no_response[] = "NO RESPONSE.";                                /* 06D3 */
static const char str_pref[] = "pref";                                               /* 06E0 */
static const char str_music_on[] = "^MUSIC ON";                                      /* 06E5 */
static const char str_sound_on[] = "SOUND ^EFFECTS ON";                              /* 06EF */
static const char str_anims_on[] = "BUTTON ^ANIMS ON";                               /* 0701 */
static const char str_bars_to_numbers[] = "^BARS TO NUMBERS";                        /* 0712 */
static const char str_music_off[] = "^MUSIC OFF";                                    /* 0723 */
static const char str_sound_off[] = "SOUND ^EFFECTS OFF";                            /* 072E */
static const char str_numbers_to_bars[] = "NUMBERS TO ^BARS";                        /* 0741 */
static const char str_anims_off[] = "BUTTON ^ANIMS OFF";                             /* 0752 */
static const char str_defends[] = "%s DEFENDS.";                                     /* 0764 */
static const char str_disengage[] = "DISENGAGE?";                                    /* 0770 */
static const char str_enemy_prevents[] = "THE ENEMY PREVENTS YOU FROM DISENGAGING."; /* 077B */
static const char str_already_waited[] = "YOU HAVE ALREADY WAITED.";                 /* 07A4 */
static const char str_guards[] = "%s GUARDS.";                                       /* 07BD */
static char str_new_round[] = "--- NEW ROUND ---";                                   /* 07C8 */

// ------------------------------------------------------------------------------ helpers

// [DR-1.0.1 #310] The original's 16-bit add, its wrap explicit (prefs.c's pref_add).
static int16_t round_add(int16_t a, int16_t b)
{
    uint16_t v = (uint16_t)((uint16_t)a + (uint16_t)b);
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// [DR-1.0.1 #310] The 8-bit sum's byte as the signed char the original stores (char_stats.c's
// stats_s8).
static int8_t round_s8(uint8_t v) { return (int8_t)((int)v - (int)((v & 0x80u) << 1)); }

// [DR-1.0.1 #310] bonus + a + b in 8 bits, as the original's byte adds.
static int8_t ac_add(int8_t bonus, int8_t a, int8_t b)
{
    return round_s8((uint8_t)((uint8_t)bonus + (uint8_t)a + (uint8_t)b));
}

// [DR-1.0.1 #310] TA-1.0.1.10 AD-12 (c) (CP_310 C-5, D-2): c's name when it holds a NUL in its 26
// bytes, else proc_fatal(FATAL_PORT, 0, fn) before the format reads past the field (CP_306 D-7's
// rule, otc_turn.c's turn_name). Port-only, untraced.
static const char *round_name(const CHARACTER *c, const char *fn)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return c->name;
}

// [DR-1.0.1 #310] TA-1.0.1.10 AD-12 (c) (CP_310 C-5, D-2; CP_309 D-3's rule): the order's entry
// pos; below 0 or at or past figures_max is proc_fatal(FATAL_PORT, 0, fn). Port-only, untraced.
static COMBAT_ORDER *round_order_entry(int16_t pos, const char *fn)
{
    if (pos < 0 || pos >= deck_figures_max(&g_otc)) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return &g_otc.init_order[pos];
}

// [DR-1.0.1 #310] The figure of the order's entry pos, the entry through round_order_entry; its
// figure byte at or past figures_max is proc_fatal(FATAL_PORT, 0, fn) (otc_turn.c's order_figure).
// Port-only, untraced.
static FIGURE *round_order_figure(int16_t pos, const char *fn)
{
    uint8_t figure = round_order_entry(pos, fn)->figure;
    if (figure >= deck_figures_max(&g_otc)) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return &g_otc.figures[figure];
}

// [DR-1.0.1 #310] Record i of a crew file at offset (the original's LXMUL: 32 bits).
static void crew_seek(FILEOBJ *f, int16_t i, int32_t offset)
{
    (void)file_seek(f, (int32_t)i * CHARACTER_SIZE + offset, 0);
}

// [DR-1.0.1 #310] Record i of f at offset into c through C4's codec, a short read leaving zeros
// (CP_310 D-4).
static void crew_read(FILEOBJ *f, int16_t i, int32_t offset, CHARACTER *c)
{
    uint8_t rec[CHARACTER_SIZE];
    memset(rec, 0, sizeof rec);
    crew_seek(f, i, offset);
    (void)file_read(f, rec, CHARACTER_SIZE);
    world_character_read(rec, c);
}

// [DR-1.0.1 #310] c through C4's codec as record i of f at offset.
static void crew_write(FILEOBJ *f, int16_t i, int32_t offset, const CHARACTER *c)
{
    uint8_t rec[CHARACTER_SIZE];
    world_character_write(c, rec);
    crew_seek(f, i, offset);
    (void)file_write(f, rec, CHARACTER_SIZE);
}

// [DR-1.0.1 #310] A panel's control loop pass's input (combat_negotiate's and
// combat_prefs_screen's): game_poll until a tick, screen_update_begin, then, for a non-NULL anims
// (the preferences' buttons) with the animations on, their step; the event's code, 0 without one.
// *leave on ESC or a right release.
static int16_t round_input(INPUT_EVENT *ev, GADGET *anims, bool *leave)
{
    do {
        game_poll();
    } while (g_timer_ticked == 0);
    screen_update_begin();
    if (anims != NULL && g_prefs.button_anims != 0) {
        gui_update_anims(anims);
    }
    int16_t code = 0;
    if (input_get(ev) != 0) {
        code = ev->code;
    }
    *leave = code == KEY_ESC || ev->type == EV_RIGHT_RELEASE;
    return code;
}

// ------------------------------------------------------------------------------ the panels

// [DR-1.0.1 #310] TALK (CP_310 C-2): once per round; a second try says "YOU HAVE ALREADY
// ATTEMPTED TO NEGOTIATE THIS TURN." and an enemy that does not talk "NO RESPONSE." (boxes, B0h).
// Else the parley's panel in the box colours: each pass with an event or g_gui_state dispatched,
// ids 14h-18h run their parley_* and end it, 19h (EXIT) ends it; ESC or a right release leave
// without that pass's screen_update_end. Then the main panel reset, the colours 30h/34h/3Dh, the
// panel drawn, TALK (17h) disabled, the animations restarted. The event and the result start
// zeroed (CP_103 C-8's rule). Original: OTC combat_negotiate (OVL03:0000)
void combat_negotiate(void)
{
    SJ_TRACE_FN();
    if (g_otc.negotiated != 0) {
        gui_message_box(str_already_negotiated, COLOR_BOX, 0, 0);
        return;
    }
    g_otc.negotiated = 1;
    if (g_otc.enemy_talks == 0) {
        gui_message_box(str_no_response, COLOR_BOX, 0, 0);
        return;
    }
    gui_set_colors(GUI_LIGHT, GUI_FACE, GUI_DARK);
    deck_combat_panel_draw(g_otc.parley_buttons);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    bool done = false;
    while (!done) {
        bool leave = false;
        int16_t code = round_input(&ev, NULL, &leave);
        if (leave) {
            break;
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_otc.parley_buttons, &res, &ev, g_otc.parley_buttons->id) != 0) {
            uint16_t which = (uint16_t)((uint16_t)res.id - BTN_FIRST);
            if (which < PARLEY_SPAN) {
                done = true;
                switch (which) {
                case 0:
                    parley_demand_surrender();
                    break;
                case 1:
                    parley_offer_quarter();
                    break;
                case 2:
                    parley_suggest_withdraw();
                    break;
                case 3:
                    parley_ask_quarter();
                    break;
                case 4:
                    parley_beg_mercy();
                    break;
                default: // PARLEY_EXIT
                    break;
                }
            }
        }
        screen_update_end();
    }
    gui_dispatch(g_otc.main_buttons, NULL, NULL, -1);
    gui_set_colors(GUI_LIGHT_OTC, GUI_FACE_OTC, GUI_DARK_OTC);
    deck_combat_panel_draw(g_otc.main_buttons);
    gui_button_disable(g_otc.main_buttons, BTN_ID_TALK);
    mouse_hide();
    gui_start_anims(g_otc.main_buttons);
    mouse_show();
}

// [DR-1.0.1 #310] A toggle's label (combat_prefs_screen's relabels): when_zero for a value of 0,
// else when_set, each with its hotkey; then the redraw.
static void round_relabel(GADGET *list, int16_t id, uint8_t value, const char *when_zero,
                          int16_t key_zero, const char *when_set, int16_t key_set)
{
    if (value == 0) {
        gui_button_set_label(list, id, when_zero, key_zero);
    } else {
        gui_button_set_label(list, id, when_set, key_set);
    }
    screen_update_begin();
    gui_redraw_buttons(list);
}

// [DR-1.0.1 #310] v = 1 - (v != 0), the original's toggle.
static uint8_t round_toggle(uint8_t v) { return v == 0 ? 1u : 0u; }

// [DR-1.0.1 #310] The main panel's preferences (21h; CP_310 C-2, D-7): OTC's copy of prefs_screen.
// pref.btn (btn_load never returns NULL, so the original's error_exit(95h) is dead and dropped:
// CP_103 C-7), labelled from g_prefs (BARS only for hp_bars 1), every button moved by (+21, -27)
// and narrowed by 34 in 16 bits, reset, drawn in the box colours. Each pass as combat_negotiate's,
// with the animations while they are on; a result of value 100 picks its case by the unsigned
// offset from the first id: MUSIC (toggled with no mel_music_stop), SOUND, the difficulty and the
// delays' dialogs, BARS (relabelled "^BARS TO NUMBERS" with ANIMS's hotkey 41h: GD-1.0.1 RL-1,
// kept), ANIMS, prefs_save, EXIT; then a reset. Another value leaves. Then the buttons freed, the
// fight's panel reset and drawn. Original: OTC combat_prefs_screen (OVL03:0187)
void combat_prefs_screen(void)
{
    SJ_TRACE_FN();
    GADGET *list = btn_load(str_pref);
    const int16_t first_id = list->id; // the dispatch's default: btn_load never gives NULL
    if (g_prefs.music == 0) {
        gui_button_set_label(list, PREF_ID_MUSIC, str_music_on, PREF_KEY_MUSIC);
    }
    if (g_prefs.sound == 0) {
        gui_button_set_label(list, PREF_ID_SOUND, str_sound_on, PREF_KEY_SOUND);
    }
    if (g_prefs.button_anims == 0) {
        gui_button_set_label(list, PREF_ID_ANIMS, str_anims_on, PREF_KEY_ANIMS);
    }
    if (g_prefs.hp_bars == 1) {
        gui_button_set_label(list, PREF_ID_BARS, str_bars_to_numbers, PREF_KEY_BARS);
    }
    for (GADGET *g = list; g != NULL; g = g->next) {
        g->x = round_add(g->x, PREF_DX);
        g->y = round_add(g->y, PREF_DY);
        g->w = round_add(g->w, PREF_DW);
    }
    gui_dispatch(list, NULL, NULL, -1);
    mouse_hide();
    gui_set_colors(GUI_LIGHT, GUI_FACE, GUI_DARK);
    deck_combat_panel_draw(list);
    mouse_show();
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    bool done = false;
    while (!done) {
        bool leave = false;
        int16_t code = round_input(&ev, list, &leave);
        if (leave) {
            break;
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(list, &res, &ev, first_id) != 0) {
            if (res.value != PREF_GROUP) {
                done = true;
            } else {
                switch ((uint16_t)((uint16_t)res.id - (uint16_t)first_id)) {
                case PREF_MUSIC:
                    g_prefs.music = round_toggle(g_prefs.music);
                    round_relabel(list, PREF_ID_MUSIC, g_prefs.music, str_music_on, PREF_KEY_MUSIC,
                                  str_music_off, PREF_KEY_MUSIC);
                    break;
                case PREF_SOUND:
                    g_prefs.sound = round_toggle(g_prefs.sound);
                    round_relabel(list, PREF_ID_SOUND, g_prefs.sound, str_sound_on, PREF_KEY_SOUND,
                                  str_sound_off, PREF_KEY_SOUND);
                    break;
                case PREF_DIFFICULTY:
                    prefs_difficulty_screen();
                    break;
                case PREF_DELAYS:
                    prefs_combat_speed_screen();
                    break;
                case PREF_BARS:
                    g_prefs.hp_bars = round_toggle(g_prefs.hp_bars);
                    round_relabel(list, PREF_ID_BARS, g_prefs.hp_bars, str_numbers_to_bars,
                                  PREF_KEY_BARS, str_bars_to_numbers, PREF_KEY_ANIMS);
                    break;
                case PREF_ANIMS:
                    g_prefs.button_anims = round_toggle(g_prefs.button_anims);
                    round_relabel(list, PREF_ID_ANIMS, g_prefs.button_anims, str_anims_on,
                                  PREF_KEY_ANIMS, str_anims_off, PREF_KEY_ANIMS);
                    break;
                case PREF_SAVE:
                    prefs_save(&g_prefs);
                    break;
                case PREF_EXIT:
                    done = true;
                    break;
                default:
                    break;
                }
                gui_dispatch(list, NULL, NULL, -1);
            }
        }
        screen_update_end();
    }
    gui_controls_free(list);
    gui_dispatch(g_otc.panel, NULL, NULL, -1);
    mouse_hide();
    deck_combat_panel_draw(g_otc.panel);
    mouse_show();
}

// [DR-1.0.1 #310] The area of cell (x, y) of s's map, through the accessor (TA-1.0.1.10 §4.4,
// AD-12 (c)).
static uint8_t round_area(const OtcState *s, int16_t x, int16_t y)
{
    return deck_oml_cell(s->map, (int32_t)x + (int32_t)y * s->map->h.width, "combat_disengage_roll")
        ->area;
}

// [DR-1.0.1 #310] FLEE's roll (CP_310 C-2, D-5): the figures with able counted by side (side 0
// ours, any other theirs), and those whose own (x, y) on the active map lies in the active
// figure's area (their level not compared). With no enemy figure able, 1 and no draw; else one
// draw of rand(100) from rng: 1 below 50 + (ours - theirs) + 5 x (ours here - theirs here) in 16
// bits, else 0. A rule function on s and rng (TA-1.0.1.10 §4.11). Original: OTC
// combat_disengage_roll (OVL03:053A)
int16_t combat_disengage_roll(const OtcState *s, BorlandRand *rng)
{
    SJ_TRACE_FN();
    uint8_t area = round_area(s, s->active_pos->x, s->active_pos->y);
    int16_t theirs_here = 0;
    int16_t ours_here = 0;
    int16_t theirs = 0;
    int16_t ours = 0;
    for (int16_t i = 0; i < s->figure_count; i++) {
        const FIGURE *f = &s->figures[i];
        if (f->able == 0) {
            continue;
        }
        bool here = round_area(s, f->pos.x, f->pos.y) == area;
        if (f->side != 0) {
            theirs++;
            theirs_here = (int16_t)(theirs_here + (here ? 1 : 0));
        } else {
            ours++;
            ours_here = (int16_t)(ours_here + (here ? 1 : 0));
        }
    }
    if (theirs == 0) {
        return 1;
    }
    int16_t chance =
        (int16_t)((ours - theirs) + DISENGAGE_BASE + (ours_here - theirs_here) * DISENGAGE_HERE);
    int16_t draw = (int16_t)((int32_t)brand_rand(rng) * DISENGAGE_SIDES / 0x8000);
    return chance <= draw ? 0 : 1;
}

// [DR-1.0.1 #310] BACK (1Eh; CP_310 C-2): the active figure back to the undo point with its moves;
// a level or deck other than the undo's makes the shown level and deck and the figure's the undo's
// and reads that level; the view followed, BACK disabled, the animations restarted.
static void main_back(void)
{
    mouse_hide();
    FIGURE_POS *p = g_otc.active_pos;
    p->x = g_otc.undo_x;
    p->y = g_otc.undo_y;
    g_otc.moves = g_otc.undo_moves;
    if (p->level != g_otc.undo_level || p->deck != g_otc.undo_deck) {
        g_otc.level = g_otc.undo_level;
        p->level = g_otc.undo_level;
        g_otc.deck = g_otc.undo_deck;
        p->deck = g_otc.undo_deck;
        (void)oml_level_read(&g_otc, g_otc.deck, g_otc.level, g_otc.map);
    }
    combat_view_follow(g_otc.active_pos);
    gui_button_disable(g_otc.main_buttons, BTN_ID_UNDO);
    gui_start_anims(g_otc.main_buttons);
    mouse_show();
}

// [DR-1.0.1 #310] WAIT (1Fh; CP_310 C-2, C-5): the entry at order_pos copied; with no entry after
// it or one that has waited (bit 0), "YOU HAVE ALREADY WAITED." (B0h); else its bit 0 set, the
// entries after it moved up one and it put last (figure_count - 1), phase 5, order_pos - 1. The
// entries through round_order_entry.
static void main_wait(const char *fn)
{
    int16_t n = (int16_t)(g_otc.figure_count - g_otc.order_pos - 1);
    COMBAT_ORDER e = *round_order_entry(g_otc.order_pos, fn);
    if (n < 1 || (e.flags & ORDER_WAITED) != 0) {
        gui_message_box(str_already_waited, COLOR_BOX, 0, 0);
        return;
    }
    e.flags = (uint8_t)(e.flags | ORDER_WAITED);
    COMBAT_ORDER *last = round_order_entry((int16_t)(g_otc.figure_count - 1), fn);
    COMBAT_ORDER *at = &g_otc.init_order[g_otc.order_pos];
    memmove(at, at + 1, (size_t)n * sizeof(COMBAT_ORDER));
    *last = e;
    g_otc.phase = PHASE_NEXT;
    g_otc.order_pos = (int16_t)(g_otc.order_pos - 1);
}

// [DR-1.0.1 #310] The main panel's buttons (CP_310 C-2, D-6), in the box colours: an id of 14h-23h
// picks its case; ATTACK, DEFEND, VIEW, USE, CAST, TURN UNDEAD, HEAL, BACK, WAIT, GUARD and END
// only for a player's combatant (ai 0). ATTACK, USE, CAST, TURN UNDEAD and HEAL end the turn (phase
// 3) when they act; DEFEND defends, phase 3, "%s DEFENDS." (0Fh); FLEE: the roll's 0 says "THE
// ENEMY PREVENTS YOU FROM DISENGAGING." (B0h), phase 3, else "DISENGAGE?" (B0h) and over on yes;
// TALK; VIEW combat_view_control(0); QUICK combat_view_control(2) for the order's figure on our
// side; BACK, WAIT as above; GUARD: the order's figure guards (4), phase 3, "%s GUARDS." (0Fh); the
// preferences (21h); END: phase 5. Then the panel reset and the colours 30h/34h/3Dh. The order's
// reads through round_order_entry; a name with no NUL is FATAL_PORT (TA-1.0.1.10 AD-12 (c)).
// Original: OTC combat_main_button (OVL03:06B8)
void combat_main_button(GUI_RESULT *r)
{
    SJ_TRACE_FN();
    const char *fn = "combat_main_button";
    gui_set_colors(GUI_LIGHT, GUI_FACE, GUI_DARK);
    uint16_t which = (uint16_t)((uint16_t)r->id - BTN_FIRST);
    if (which < BTN_SPAN) {
        CHARACTER *a = g_otc.active;
        switch (which) {
        case BTN_ATTACK:
            if (a->ai == 0 && combat_attack() != 0) {
                g_otc.phase = PHASE_DONE;
            }
            break;
        case BTN_DEFEND:
            if (a->ai == 0) {
                combat_defend(&g_otc);
                g_otc.phase = PHASE_DONE;
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_defends,
                         round_name(g_otc.active, fn));
                combat_message(g_sprintf_buf, COLOR_MESSAGE);
            }
            break;
        case BTN_FLEE:
            if (combat_disengage_roll(&g_otc, &g_rand) == 0) {
                gui_message_box(str_enemy_prevents, COLOR_BOX, 0, 0);
                g_otc.phase = PHASE_DONE;
            } else if (gui_confirm_box(str_disengage, COLOR_BOX) != 0) {
                g_otc.over = 1;
            }
            break;
        case BTN_TALK:
            combat_negotiate();
            break;
        case BTN_VIEW:
            if (a->ai == 0) {
                combat_view_control(0);
            }
            break;
        case BTN_USE:
            if (a->ai == 0 && item_use() != 0) {
                g_otc.phase = PHASE_DONE;
            }
            break;
        case BTN_CAST:
            if (a->ai == 0 && combat_cast_spell() != 0) {
                g_otc.phase = PHASE_DONE;
            }
            break;
        case BTN_TURN:
            if (a->ai == 0 && turn_undead() != 0) {
                g_otc.phase = PHASE_DONE;
            }
            break;
        case BTN_QUICK:
            if (round_order_figure(g_otc.order_pos, fn)->side == 0) {
                combat_view_control(2);
            }
            break;
        case BTN_HEAL:
            if (a->ai == 0 && combat_heal() != 0) {
                g_otc.phase = PHASE_DONE;
            }
            break;
        case BTN_BACK:
            if (a->ai == 0) {
                main_back();
            }
            break;
        case BTN_WAIT:
            if (a->ai == 0) {
                main_wait(fn);
            }
            break;
        case BTN_GUARD:
            if (a->ai == 0) {
                FIGURE *f = round_order_figure(g_otc.order_pos, fn);
                f->flags = (uint8_t)(f->flags | FIG_GUARDING);
                g_otc.phase = PHASE_DONE;
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_guards,
                         round_name(g_otc.active, fn));
                combat_message(g_sprintf_buf, COLOR_MESSAGE);
            }
            break;
        case BTN_PREFS:
            combat_prefs_screen();
            break;
        case BTN_END:
            if (a->ai == 0) {
                g_otc.phase = PHASE_NEXT;
            }
            break;
        default: // 22h: nothing
            break;
        }
    }
    gui_dispatch(g_otc.main_buttons, NULL, NULL, -1);
    gui_set_colors(GUI_LIGHT_OTC, GUI_FACE_OTC, GUI_DARK_OTC);
}

// [DR-1.0.1 #310] The walk panel's buttons (CP_310 C-2): 14h FLEE sets over, 15h HEAL
// walk_render_aid, 16h LOOT over and loot; every id ends the walk's turn (phase 33h). Original:
// OTC combat_walk_button (OVL03:0B0E)
void combat_walk_button(GUI_RESULT *r)
{
    SJ_TRACE_FN();
    if (r->id == WALK_FLEE) {
        g_otc.over = 1;
    } else if (r->id == WALK_HEAL) {
        walk_render_aid();
    } else if (r->id == WALK_LOOT) {
        g_otc.over = 1;
        g_otc.loot = 1;
    }
    g_otc.phase = PHASE_WALK_ROUND;
}

// ------------------------------------------------------------------------------ the rules

// [DR-1.0.1 #310] 0 when code is in g_lasting_conditions (4, 5, 9, 35h, 3Bh), else 1; the end
// tested before each compare, so 0 gives 1. A rule function (TA-1.0.1.10 §4.11). Original: OTC
// condition_times_out (OVL03:0B4B)
int16_t condition_times_out(int16_t code)
{
    SJ_TRACE_FN();
    for (size_t i = 0; lasting[i] != 0; i++) {
        if ((int16_t)lasting[i] == code) {
            return 0;
        }
    }
    return 1;
}

// [DR-1.0.1 #310] The fight's armour class (CP_310 C-2, D-3). count is c's nonzero item ids of 16;
// with none, or a monster (race 6), nothing. Else ac_bonus 0 and three passes over items[0] to
// [count - 1], each readied entry (40h) read by combat_item_read into one ITEM, zeroed at the start
// (the original's is unset; T-5.2's read fills it): pass 1, the first armour (9) adds ac_base +
// ac_magic and ends it, a speed item before it (effects[0] 0Eh with flag 40h) clears slow (30h) or
// gives haste (1Dh) for 10 rounds; pass 2, the first readied weapon (0Ah), when not two-handed
// (traits 40h), lets the first readied shield (0Fh) add, searched over the count's entries
// (GD-1.0.1 PD-35; the original searched 16); pass 3, every readied type but 9, 0Ah, 0Eh, 0Fh adds.
// Then the DEX entry, DEX above 18 the DEX-18 entry (GD-1.0.1 PD-63, as amended for OTC by #310).
// Each add 8-bit. A rule function on c and items (TA-1.0.1.10 §4.11). Original: OTC
// char_combat_ac_update (OVL03:0B74)
void char_combat_ac_update(const OtcState *s, CHARACTER *c, COMBAT_ITEM *items)
{
    SJ_TRACE_FN();
    ITEM it;
    memset(&it, 0, sizeof it);
    int16_t count = 0;
    for (int16_t i = 0; i < ITEM_SLOTS; i++) {
        if (c->item_ids[i] != 0) {
            count++;
        }
    }
    if (count == 0 || c->race == RACE_MONSTER) {
        return;
    }
    c->ac_bonus = 0;
    for (int16_t i = 0; i < count; i++) {
        if ((items[i].flags & ITEM_READIED) == 0) {
            continue;
        }
        (void)combat_item_read(s, items[i].id, &it);
        if (it.type == TYPE_ARMOUR) {
            c->ac_bonus = ac_add(c->ac_bonus, it.ac_base, it.ac_magic);
            break;
        }
        if (it.effects[0].effect == EFFECT_SPEED && (it.effects[0].flags & EFFECT_ON) != 0) {
            if (char_has_condition(c, COND_SLOW) == 0) {
                char_condition_add(c, COND_HASTE, HASTE_ROUNDS);
            } else {
                char_condition_clear(c, COND_SLOW);
            }
        }
    }
    for (int16_t i = 0; i < count; i++) {
        if ((items[i].flags & ITEM_READIED) == 0) {
            continue;
        }
        (void)combat_item_read(s, items[i].id, &it);
        if (it.type != TYPE_WEAPON) {
            continue;
        }
        if ((it.traits & TRAIT_TWO_HANDED) == 0) {
            for (int16_t k = 0; k < count; k++) {
                if ((items[k].flags & ITEM_READIED) == 0) {
                    continue;
                }
                (void)combat_item_read(s, items[k].id, &it);
                if (it.type == TYPE_SHIELD) {
                    c->ac_bonus = ac_add(c->ac_bonus, it.ac_base, it.ac_magic);
                    break;
                }
            }
        }
        break;
    }
    for (int16_t i = 0; i < count; i++) {
        if ((items[i].flags & ITEM_READIED) == 0) {
            continue;
        }
        (void)combat_item_read(s, items[i].id, &it);
        if (it.type != TYPE_ARMOUR && it.type != TYPE_WEAPON && it.type != TYPE_SHIELD &&
            it.type != TYPE_POTION) {
            c->ac_bonus = ac_add(c->ac_bonus, it.ac_base, it.ac_magic);
        }
    }
    uint8_t dex = c->abilities[DEX];
    dex = dex > 18 ? 18 : dex;
    c->ac_bonus = ac_add(c->ac_bonus, dex_ac_adjust[dex], 0);
}

// [DR-1.0.1 #310] combat_init's armour classes (CP_310 C-2): for each of count records (signed) of
// f at offset + n x 20Ch, read, char_combat_ac_update with items[n], written back. A rule function
// on its parameters (TA-1.0.1.10 §4.11). Original: OTC crew_file_ac_update (OVL03:0D98)
void crew_file_ac_update(const OtcState *s, FILEOBJ *f, int16_t count, COMBAT_ITEM **items,
                         int32_t offset)
{
    SJ_TRACE_FN();
    for (int16_t i = 0; i < count; i++) {
        CHARACTER c;
        crew_read(f, i, offset, &c);
        char_combat_ac_update(s, &c, items[i]);
        crew_write(f, i, offset, &c);
    }
}

// [DR-1.0.1 #310] One record's round (CP_310 C-2): regeneration while the 32-bit immunity and
// resistance pair is nonzero and 0 < hp < hp_max (immunity 8, 10h, 20h, 40h add 1, 2, 3, 4, capped
// at hp_max); each of the ten slots but the lasting conditions counts down, its code cleared at 0;
// poisoned (4) above -10 hp: hp less char_condition_duration(4), halved (idiv) with 23h; ill (5)
// every tenth round (s's round as unsigned) above -10: hp less its duration; 0 >= hp > -15 without
// 33h: hp - 1 (bleeding, past death too, GD-1.0.1 RL-1).
static void round_record(const OtcState *s, CHARACTER *c)
{
    if ((c->immunity != 0 || c->resistance != 0) && c->hp > 0 && c->hp < c->hp_max) {
        int16_t hp = c->hp;
        hp = (int16_t)(hp + ((c->immunity & REGEN_1) != 0 ? 1 : 0));
        hp = (int16_t)(hp + ((c->immunity & REGEN_2) != 0 ? 2 : 0));
        hp = (int16_t)(hp + ((c->immunity & REGEN_3) != 0 ? 3 : 0));
        hp = (int16_t)(hp + ((c->immunity & REGEN_4) != 0 ? 4 : 0));
        c->hp = c->hp_max < hp ? c->hp_max : hp;
    }
    for (int k = 0; k < CONDITIONS; k++) {
        CONDITION *slot = &c->conditions[k];
        if (condition_times_out(slot->code) != 0 && slot->duration != 0) {
            slot->duration = (uint8_t)(slot->duration - 1);
            if (slot->duration == 0) {
                slot->code = 0;
            }
        }
    }
    if (char_has_condition(c, COND_POISON) != 0) {
        bool slowed = char_has_condition(c, COND_POISON_SLOWED) != 0;
        if (c->hp > HP_DEAD) {
            int16_t d = char_condition_duration(c, COND_POISON);
            c->hp = (int16_t)(c->hp - (slowed ? (int16_t)(d / 2) : d));
        }
    }
    if ((uint16_t)s->round % ILL_ROUNDS == 0 && char_has_condition(c, COND_ILL) != 0 &&
        c->hp > HP_DEAD) {
        c->hp = (int16_t)(c->hp - char_condition_duration(c, COND_ILL));
    }
    if (c->hp < 1 && c->hp > HP_BLED_OUT && char_has_condition(c, COND_NO_BLEEDING) == 0) {
        c->hp = (int16_t)(c->hp - 1);
    }
}

// [DR-1.0.1 #310] A side's round's end (CP_310 C-2, D-4): for each of count records of f at offset,
// read; round_record; char_combat_ac_update with items[n]; save_bonus[0-4] 0, then save_bonus[4]
// the WIS entry (8-bit); foe_bits' 800h (hit this round) cleared; written back. A WIS above 20,
// past the table's 21 entries, is unformable (officers at most 18, no racial WIS bonus,
// MONSTERS.CHR at most 9): proc_fatal(FATAL_PORT, 0, "crew_file_round_update") before the read
// (TA-1.0.1.10 AD-12 (c); CP_310 C-5). A rule function on its parameters and s's round (TA-1.0.1.10
// §4.11). Original: OTC crew_file_round_update (OVL03:0E5B)
void crew_file_round_update(const OtcState *s, FILEOBJ *f, int32_t offset, COMBAT_ITEM **items,
                            int16_t count)
{
    SJ_TRACE_FN();
    for (int16_t i = 0; i < count; i++) {
        CHARACTER c;
        crew_read(f, i, offset, &c);
        round_record(s, &c);
        char_combat_ac_update(s, &c, items[i]);
        for (int k = 0; k < SAVES; k++) {
            c.save_bonus[k] = 0;
        }
        uint8_t wis = c.abilities[WIS];
        if (wis >= sizeof wis_save_adjust) {
            proc_fatal(FATAL_PORT, 0, "crew_file_round_update");
        }
        c.save_bonus[SAVE_SPELL] =
            (uint8_t)(c.save_bonus[SAVE_SPELL] + (uint8_t)wis_save_adjust[wis]);
        c.foe_bits = (uint16_t)(c.foe_bits & FOE_HIT);
        crew_write(f, i, offset, &c);
    }
}

// ------------------------------------------------------------------------------ the round's end

// [DR-1.0.1 #310] The switch into a walk (CP_310 C-3, D-8; TA-1.0.1.10 §4.6, AD-17). GD-1.0.1
// PD-88: with active_pos the walker (no fight's turn begun since the walk began) it is the walk's
// own round: nothing freed, walker and active kept, order_pos figure_count. Else a won fight's, the
// original's: active freed when set, the walker figure 0's position with the icon of the first
// able figure among the first 10, and active that officer's g_party.crew record; with none, figure
// 10's icon and its first member's record, a "get char" block (GD-1.0.1 PD-34; freed by the next
// won switch or the module switch's mem_reset). Then for both: phase 32h, the walk's panel,
// active_pos the walker, the view, the box colours (left set), the panel drawn and reset, and with
// the music on, song 7 from the start.
static void round_walk_switch(void)
{
    bool own = g_otc.active_pos == &g_otc.walker;
    if (!own && g_otc.active != NULL) {
        mem_free(g_otc.active, NULL);
    }
    g_otc.phase = PHASE_WALK;
    g_otc.panel = g_otc.walk_buttons;
    if (own) {
        g_otc.order_pos = g_otc.figure_count;
    } else {
        g_otc.walker = g_otc.figures[0].pos;
        int16_t di = 0;
        while (g_otc.figures[di].able == 0 && di < OFFICERS) {
            di++;
        }
        g_otc.walker.icon = g_otc.figures[di].pos.icon;
        if (di < OFFICERS) {
            g_otc.active = &g_party.crew[di];
        } else {
            g_otc.active = figure_member_read(&g_otc, &g_otc.figures[di], 0);
        }
    }
    g_otc.active_pos = &g_otc.walker;
    combat_view_follow(&g_otc.walker);
    gui_set_colors(GUI_LIGHT, GUI_FACE, GUI_DARK);
    deck_combat_panel_draw(g_otc.panel);
    gui_draw_controls(g_otc.panel);
    gui_dispatch(g_otc.panel, NULL, NULL, -1);
    if (g_prefs.music != 0) {
        mel_music_stop();
        g_otc.song = 0;
        mel_music_play(WALK_SONG);
    }
}

// [DR-1.0.1 #310] [DR-1.0.1 #345] At every round's end (CP_310 C-2, C-3): per figure, flags anew
// from its first member (1 invisible: 6; 2 fire shield: 19h or 1Ah), then unconscious (0 >= hp >
// -10), alive (hp > 0) and able (hp > 0, no disabling condition) recounted over its members, each
// record freed (figure_member_read never returns NULL, so the original's test is dead and dropped).
// In a fight (phase below 32h): no enemy figure able switches into a walk (round_walk_switch); else
// none of ours able is game_over(3). Original: OTC combat_figures_recount (OVL03:10EB)
void combat_figures_recount(void)
{
    SJ_TRACE_FN();
    int16_t ours = 0;
    int16_t enemies = 0;
    for (int16_t i = 0; i < g_otc.figure_count; i++) {
        FIGURE *f = &g_otc.figures[i];
        CHARACTER *c = figure_member_read(&g_otc, f, 0);
        f->flags = 0;
        if (char_has_condition(c, COND_INVISIBLE) != 0) {
            f->flags = (uint8_t)(f->flags | FIG_INVISIBLE);
        }
        if (char_has_condition(c, COND_FIRE_SHIELD) != 0 ||
            char_has_condition(c, COND_FIRE_SHIELD_COLD) != 0) {
            f->flags = (uint8_t)(f->flags | FIG_FIRE_SHIELD);
        }
        mem_free(c, NULL);
        f->unconscious = 0;
        f->alive = 0;
        f->able = 0;
        for (int16_t m = 0; m < (int16_t)f->members; m++) {
            c = figure_member_read(&g_otc, f, m);
            if (c->hp < 1 && c->hp > HP_DEAD) {
                f->unconscious = (uint8_t)(f->unconscious + 1);
            }
            if (c->hp > 0) {
                f->alive = (uint8_t)(f->alive + 1);
            }
            if (char_disabling_condition(c) == 0 && c->hp > 0) {
                f->able = (uint8_t)(f->able + 1);
            }
            mem_free(c, NULL);
        }
        if (f->able != 0) {
            if (f->side == 0) {
                ours++;
            } else {
                enemies++;
            }
        }
    }
    if (g_otc.phase >= PHASE_WALK) {
        return;
    }
    if (enemies == 0) {
        round_walk_switch();
    } else if (ours == 0) {
        game_over(GAME_OVER_DEFEAT);
    }
}

// [DR-1.0.1 #310] The round's end (CP_310 C-2): "--- NEW ROUND ---" (0Eh); negotiated cleared
// and, in a fight, TALK (17h) enabled; each effect's rounds counted down, its kind cleared at 0;
// our side's records (BOARD.CRW at 0) and, in a fight, the enemy's (OPCREW.CRW at 2); the recount.
// Original: OTC combat_round_end (OVL03:13B3)
void combat_round_end(void)
{
    SJ_TRACE_FN();
    combat_message(str_new_round, COLOR_ROUND);
    g_otc.negotiated = 0;
    if (g_otc.phase < PHASE_WALK) {
        gui_button_enable(g_otc.main_buttons, BTN_ID_TALK);
    }
    for (int16_t i = 0; i < g_otc.effect_count; i++) {
        COMBAT_EFFECT *e = &g_otc.effects[i];
        if (e->rounds != 0) {
            e->rounds = (uint8_t)(e->rounds - 1);
            if (e->rounds == 0) {
                e->kind = 0;
            }
        }
    }
    crew_file_round_update(&g_otc, g_otc.board_file, 0, g_otc.crew_items, g_otc.crew_count);
    if (g_otc.phase < PHASE_WALK) {
        crew_file_round_update(&g_otc, g_otc.opcrew_file, 2, g_otc.enemy_items, g_otc.enemy_count);
    }
    combat_figures_recount();
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
