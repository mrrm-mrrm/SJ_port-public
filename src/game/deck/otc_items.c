// [DR-1.0.1 #312] game/deck's OVL15 (TA-1.0.1.10 §4.1, §4.7, §4.11, AD-4, AD-12; GD-1.0.1 RL-1,
// RL-4, §13; coding plan CP_312 D-1 to D-4): the target search's ten, target_figure_present,
// target_search and the eight target_step_ok_* (SJ_decomp src/otc/OVL15.c;
// docs/game/otc-attacks.md "The cursor's range checks and the target search", "Quirks (P5.64)"),
// as the original in its order, with the port-only helpers the targeting shares
// (deck_internal.h). [DR-1.0.1 #313] T-5.2 adds OVL15's other twelve in the original's offset
// order (TA-1.0.1.10 §4.7, §4.11, AD-12; GD-1.0.1 RL-1, RL-5, §13; coding plan CP_313 D-1 to
// D-7): combat_item_read, figure_target_member, ammo_fits_weapon, combat_weapon_get and
// natural_attack_item before target_figure_present; combat_defend, char_condition_tick,
// char_condition_duration, combat_effect_add, combat_effect_remove, combat_effect_at and
// char_condition_add after target_step_ok_e (docs/game/otc-attacks.md "The weapon", "Conditions
// and map effects", "Quirks (P5.64)"), with the strings they read and deck_order_figure.
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// [DR-1.0.1 #313] strcpy of the constant names and memset and memcpy are bounded here; the
// analyzer asks for Annex K's _s forms, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's constants (CP_312 C-2): the cell's flags, the figure's invisible bit, the
// targeting modes and the facings.
enum {
    CELL_BLOCKS = 0x01,
    CELL_DOOR = 0x02,
    CELL_OPEN = 0x20,
    FIG_INVISIBLE = 0x01,
    MODE_ANY_AS_OTHER = 0,
    MODE_OTHER_SIDE = 2,
    MODE_OWN_SIDE = 3,
    MODE_OWN_OR_UNCONSCIOUS = 5,
    FACING_UP = 0,
    FACING_DOWN = 1,
    FACING_LEFT = 2,
    FACING_RIGHT = 3,
    FACINGS = 4
};

// [DR-1.0.1 #313] The original's constants (CP_313 C-2, D-1): the item's record, the weapon type,
// the readied flag, the missile and ammunition bits of use, the dart and the three ammunitions,
// the PSI slot's bit, the made-up weapons' range and dice, the attack slots, the boxes' colour, the
// condition slots, the defence's bonus, the effects' growth, entry size and error code.
enum {
    ITEM_BYTES = 0x88,
    ITEM_WEAPON = 0x0A,
    ITEM_READIED = 0x40,
    USE_MISSILE = 0x01,
    USE_SLING = 0x20,
    USE_BOW = 0x40,
    USE_CROSSBOW = 0x80,
    ID_DART = 0x0B,
    ID_ARROWS = 0x3C,
    ID_BOLTS = 0x3D,
    ID_STONES = 0x3E,
    ATTACK_PSI = 0x01,
    PSI_RANGE = 6,
    HAND_SIDES = 2,
    ATTACK_SLOTS = 3,
    ITEM_IDS = 16,
    COLOR_BOX = 0x0F,
    CONDITION_SLOTS = 10,
    DEFEND_BONUS = 4,
    EFFECT_GROWTH = 50,
    EFFECT_BYTES = 7,
    ERROR_NEW_EFFECTS = 0x432
};

// [DR-1.0.1 #313] OTC DGROUP 1A1E-1A6F: the made-up weapons' names, the ammunition boxes and the
// effects' block name (OTC.bin; CP_313 D-1).
static const char str_psi_blast[] = "PSI BLAST";                                  /* 1A1E */
static const char str_last_ammunition[] = "THIS IS THE LAST OF YOUR AMMUNITION!"; /* 1A28 */
static const char str_no_ammunition[] = "YOU HAVE NO AMMUNITION!";                /* 1A4D */
static const char str_hand[] = "HAND";                                            /* 1A65 */
static const char str_claw[] = "CLAW";                                            /* 1A6A */
static const char str_new_map_effects[] = "new map effects";                      /* 1A6F */

// ------------------------------------------------------------------------------ helpers

// The original's 16-bit word of v, read as signed (CODE_GUIDELINE §Data: no implementation-defined
// conversion).
static int16_t items_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// [DR-1.0.1 #313] The original's 8-bit word of v, read as signed (ac_bonus, quantity; CP_313 D-3).
static int8_t items_s8(int32_t v)
{
    uint8_t u = (uint8_t)((uint32_t)v & 0xFFu);
    return u < 0x80u ? (int8_t)u : (int8_t)((int32_t)u - 0x100);
}

// The original's |v| in 16 bits, (v ^ s) - s with s the sign word (cwd), so -32768 stays -32768.
static int16_t items_abs16(int16_t v)
{
    int32_t s = v < 0 ? -1 : 0;
    return items_s16(((int32_t)v ^ s) - s);
}

// The cell (x, y) of s's map through the accessor (TA-1.0.1.10 §4.4, AD-12 (c)), its linear index
// formed in 32 bits.
static const OML_CELL *step_cell(const OtcState *s, int16_t x, int16_t y, const char *fn)
{
    return deck_oml_cell(s->map, (int32_t)x + (int32_t)y * (int32_t)s->map->h.width, fn);
}

// A cell the cursor may enter: not blocking (1), and not a closed door (2 without 20h).
static bool step_free(const OML_CELL *c)
{
    if ((c->flags & CELL_BLOCKS) != 0) {
        return false;
    }
    return !((c->flags & CELL_DOOR) != 0 && (c->flags & CELL_OPEN) == 0);
}

// The guards' limit, width - margin in 16 bits.
static int16_t step_lim(const OtcState *s)
{
    return items_s16((int32_t)s->map->h.width - s->margin);
}

// The distance |a - b| in 16 bits, as the original's range test forms it.
static int16_t step_dist(int16_t a, int16_t b) { return items_abs16(items_s16((int32_t)a - b)); }

// [DR-1.0.1 #313] CP_313 D-2, TA-1.0.1.10 AD-12 (c) (CP_309 D-3's rule, CP_312 D-2's bounds): s's
// order figure, the figure of entry order_pos. The entry below 0 or at or past figures_max, or its
// figure byte at or past it, is proc_fatal(FATAL_PORT, 0, fn). Port-only, untraced.
FIGURE *deck_order_figure(const OtcState *s, const char *fn)
{
    int16_t max = deck_figures_max(s);
    if (s->order_pos < 0 || s->order_pos >= max) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    uint8_t figure = s->init_order[s->order_pos].figure;
    if (figure >= max) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return &s->figures[figure];
}

// [DR-1.0.1 #312] CP_312 D-2, TA-1.0.1.10 AD-12 (c) (CP_309 D-3's rule): the side of s's order
// figure, the figure of entry order_pos. [DR-1.0.1 #313] Through deck_order_figure (CP_313 D-2).
// Port-only, untraced.
uint8_t deck_order_side(const OtcState *s, const char *fn)
{
    return deck_order_figure(s, fn)->side;
}

// [DR-1.0.1 #313] The four fields the original copies from a COMBAT_ITEM over the item it read
// (flags, quantity, charges and the five effects), and *slot the entry (CP_313 C-2, D-3).
static void weapon_take(ITEM *weapon, COMBAT_ITEM *entry, COMBAT_ITEM **slot)
{
    weapon->flags = entry->flags;
    weapon->quantity = entry->quantity;
    weapon->charges = entry->charges;
    memcpy(weapon->effects, entry->effects, sizeof weapon->effects);
    *slot = entry;
}

// [DR-1.0.1 #313] The made-up "HAND" (CP_313 C-2, D-3): zeroed, both names, a weapon of range 1,
// one attack, 1d2 for both sizes; *slot NULL.
static void weapon_hand(ITEM *weapon, COMBAT_ITEM **slot)
{
    memset(weapon, 0, sizeof *weapon);
    memcpy(weapon->generic_name, str_hand, sizeof str_hand);
    memcpy(weapon->name, str_hand, sizeof str_hand);
    weapon->type = ITEM_WEAPON;
    weapon->range[0] = 1;
    weapon->attacks = 1;
    weapon->damage_sm.sides = HAND_SIDES;
    weapon->damage_sm.count = 1;
    weapon->damage_sm.bonus = 0;
    weapon->damage_l = weapon->damage_sm;
    *slot = NULL;
}

// [DR-1.0.1 #313] An ammunition box and the main panel's dispatch reset, as the original after
// each (CP_313 C-2, D-3).
static void ammo_box(const char *text)
{
    gui_message_box(text, COLOR_BOX, 0, 0);
    (void)gui_dispatch(g_otc.main_buttons, NULL, NULL, -1);
}

// [DR-1.0.1 #313] TA-1.0.1.10 AD-12 (c) (CP_313 C-4, D-3): the effects' count below 0 or past
// effect_max, or a NULL table with a nonzero count, is proc_fatal(FATAL_PORT, 0, fn) before a read
// of the table. Port-only, untraced.
static void effects_check(const OtcState *s, const char *fn)
{
    if (s->effect_count < 0 || s->effect_count > s->effect_max ||
        (s->effects == NULL && s->effect_count > 0)) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
}

// ------------------------------------------------------------------------------ the weapon

// [DR-1.0.1 #313] Item id of s's ITEMS.ITM read over item (CP_313 C-2, D-4): the seek to id x 88h
// (32-bit), then a read of 88h bytes over the item's own bytes through the codec, so a short read
// (or a NULL file, which reads none) keeps the caller's bytes past the count, as the original's
// read into its buffer. Returns 1 on a short read, else 0. A rule function on s (TA-1.0.1.10
// §4.11). Original: OTC combat_item_read (OVL15:0000)
int16_t combat_item_read(const OtcState *s, int16_t id, ITEM *item)
{
    SJ_TRACE_FN();
    uint8_t buf[ITEM_BYTES];
    world_item_write(item, buf);
    (void)file_seek(s->items_file, (int32_t)id * ITEM_BYTES, 0);
    uint16_t n = file_read(s->items_file, buf, ITEM_BYTES);
    world_item_read(buf, item);
    return n != ITEM_BYTES ? 1 : 0;
}

// [DR-1.0.1 #313] The member of fig a blow or spell lands on (CP_313 C-2, D-6; GD-1.0.1 RL-5): up
// to members x 3 picks (int32)rand x members / 8000h, each read by figure_member_read with the
// previous one freed, until one has hp of 1 or more; else that one freed and members 0.. read in
// order, the first with hp above 0 kept, each other freed. *member is the one returned, or 0 with
// NULL when none lives. A figure of no members, which no caller forms, is proc_fatal(FATAL_PORT, 0,
// "figure_target_member") (AD-12 (c)): the original would return a freed record. A rule function
// on s and rng (TA-1.0.1.10 §4.11). Original: OTC figure_target_member (OVL15:0066)
CHARACTER *figure_target_member(const OtcState *s, FIGURE *fig, int16_t *member, BorlandRand *rng)
{
    SJ_TRACE_FN();
    if (fig->members == 0) {
        proc_fatal(FATAL_PORT, 0, "figure_target_member");
    }
    int16_t limit = (int16_t)(fig->members * 3);
    int16_t tries = 0;
    int16_t pick = 0;
    CHARACTER *c = NULL;
    do {
        if (c != NULL) {
            mem_free(c, NULL);
        }
        int16_t r = brand_rand(rng);
        pick = items_s16((int32_t)r * fig->members / 0x8000);
        c = figure_member_read(s, fig, pick);
        tries++;
    } while (c->hp < 1 && tries < limit);
    if (c->hp < 1) {
        mem_free(c, NULL);
        c = NULL;
        pick = 0;
        for (int16_t i = 0; i < fig->members; i++) {
            c = figure_member_read(s, fig, i);
            if (c->hp >= 1) {
                pick = i;
                break;
            }
            mem_free(c, NULL);
            c = NULL;
        }
    }
    *member = pick;
    return c;
}

// [DR-1.0.1 #313] 1 when ammo feeds weapon (CP_313 C-2): a DART (0Bh) takes only DARTs; else the
// first of use's bits 20h (SLING STONES, 3Eh), 40h (ARROWS, 3Ch), 80h (BOLTS, 3Dh) decides.
// Original: OTC ammo_fits_weapon (OVL15:0173)
int16_t ammo_fits_weapon(ITEM *weapon, ITEM *ammo)
{
    SJ_TRACE_FN();
    if (weapon->id == ID_DART) {
        return ammo->id == ID_DART ? 1 : 0;
    }
    if ((weapon->use & USE_SLING) != 0) {
        return ammo->id == ID_STONES ? 1 : 0;
    }
    if ((weapon->use & USE_BOW) != 0) {
        return ammo->id == ID_ARROWS ? 1 : 0;
    }
    if ((weapon->use & USE_CROSSBOW) != 0) {
        return ammo->id == ID_BOLTS ? 1 : 0;
    }
    return 0;
}

// [DR-1.0.1 #313] The computer's ammunition walk (CP_313 C-2, D-5): over entries 0 to count - 1,
// each read into a zeroed stack ITEM, the first that fits weapon with a quantity above 1 loses
// the weapon's attacks (8-bit), and 1 is returned; none, 0. Untraced.
static int16_t computer_missile(ITEM *weapon, COMBAT_ITEM *block, int16_t count)
{
    ITEM ammo;
    memset(&ammo, 0, sizeof ammo);
    for (int16_t k = 0; k < count; k++) {
        COMBAT_ITEM *e = &block[k];
        (void)combat_item_read(&g_otc, e->id, &ammo);
        if (ammo_fits_weapon(weapon, &ammo) != 0 && e->quantity > 1) {
            e->quantity = items_s8((int32_t)e->quantity - weapon->attacks);
            return 1;
        }
    }
    return 0;
}

// [DR-1.0.1 #313] The weapon c fights with, from the block of fig's first member (CP_313 C-2, D-5;
// GD-1.0.1 §13 lines 512 and 538): count is c's nonzero item_ids of 16. An attack slot below
// attack_count with flags_b bit 0 gives "PSI BLAST" (range 6, 1 attack; *slot untouched). A
// player's combatant (active->ai 0): the first readied (40h) entry read as a weapon (0Ah), its
// flags, quantity, charges and effects the entry's; with shoot and a missile weapon, the first
// entry that fits with attacks <= quantity (8-bit, signed) loses attacks, "THIS IS THE LAST OF
// YOUR AMMUNITION!" when below 1 (set 0), and with none "YOU HAVE NO AMMUNITION!" and HAND. The
// computer's: with shoot, the first missile weapon, readied or not, and computer_missile's walk;
// then, with none or an enemy adjacent, the first melee weapon (the ammunition stays spent). None:
// "HAND". Returns 1. The item lists NULL, first at or past the side's count, or attack_count past 3
// is proc_fatal(FATAL_PORT, 0, "combat_weapon_get") (AD-12 (c)). Original: OTC combat_weapon_get
// (OVL15:01E4)
int16_t combat_weapon_get(FIGURE *fig, CHARACTER *c, ITEM *weapon, COMBAT_ITEM **slot,
                          int16_t shoot)
{
    SJ_TRACE_FN();
    const char *fn = "combat_weapon_get";
    COMBAT_ITEM **lists = fig->side == 0 ? g_otc.crew_items : g_otc.enemy_items;
    int16_t lists_n = fig->side == 0 ? g_otc.crew_count : g_otc.enemy_count;
    if (lists == NULL || fig->first >= lists_n || c->attack_count > ATTACK_SLOTS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    COMBAT_ITEM *block = lists[fig->first];
    int16_t count = 0;
    for (int16_t i = 0; i < ITEM_IDS; i++) {
        if (c->item_ids[i] != 0) {
            count++;
        }
    }
    for (int16_t i = 0; i < c->attack_count; i++) {
        if ((c->attacks[i].flags_b & ATTACK_PSI) != 0) {
            memset(weapon, 0, sizeof *weapon);
            memcpy(weapon->generic_name, str_psi_blast, sizeof str_psi_blast);
            memcpy(weapon->name, str_psi_blast, sizeof str_psi_blast);
            weapon->range[0] = PSI_RANGE;
            weapon->attacks = 1;
            return 1;
        }
    }
    int16_t found = 0;
    if (g_otc.active->ai == 0) {
        for (int16_t i = 0; i < count; i++) {
            COMBAT_ITEM *e = &block[i];
            if ((e->flags & ITEM_READIED) == 0) {
                continue;
            }
            (void)combat_item_read(&g_otc, e->id, weapon);
            if (weapon->type == ITEM_WEAPON) {
                found = 1;
                weapon_take(weapon, e, slot);
                break;
            }
        }
        if (found != 0 && shoot != 0 && (weapon->use & USE_MISSILE) != 0) {
            ITEM ammo;
            memset(&ammo, 0, sizeof ammo);
            found = 0;
            for (int16_t i = 0; i < count; i++) {
                COMBAT_ITEM *e = &block[i];
                (void)combat_item_read(&g_otc, e->id, &ammo);
                if (ammo_fits_weapon(weapon, &ammo) != 0 &&
                    items_s8(weapon->attacks) <= e->quantity) {
                    found = 1;
                    e->quantity = items_s8((int32_t)e->quantity - weapon->attacks);
                    if (e->quantity < 1) {
                        e->quantity = 0;
                        ammo_box(str_last_ammunition);
                    }
                    break;
                }
            }
            if (found == 0) {
                ammo_box(str_no_ammunition);
                *slot = NULL;
            }
        }
    } else {
        for (int16_t i = 0; i < count; i++) {
            COMBAT_ITEM *e = &block[i];
            (void)combat_item_read(&g_otc, e->id, weapon);
            if (shoot != 0 && weapon->type == ITEM_WEAPON && (weapon->use & USE_MISSILE) != 0) {
                weapon_take(weapon, e, slot);
                found = computer_missile(weapon, block, count);
                break;
            }
        }
        if (found == 0 || combat_enemy_adjacent(&g_otc) != 0) {
            found = 0;
            for (int16_t i = 0; i < count; i++) {
                COMBAT_ITEM *e = &block[i];
                (void)combat_item_read(&g_otc, e->id, weapon);
                if (weapon->type == ITEM_WEAPON && (weapon->use & USE_MISSILE) == 0) {
                    found = 1;
                    weapon_take(weapon, e, slot);
                    break;
                }
            }
        }
    }
    if (found == 0) {
        weapon_hand(weapon, slot);
    }
    return 1;
}

// [DR-1.0.1 #313] The made-up weapon of c's natural attack slot (CP_313 C-2): zeroed, generic name
// "CLAW" (name empty), range 1, one attack, a weapon, both dice the slot's. A slot outside 0-2 is
// proc_fatal(FATAL_PORT, 0, "natural_attack_item") (AD-12 (c)). Original: OTC natural_attack_item
// (OVL15:0712)
void natural_attack_item(ITEM *item, CHARACTER *c, int16_t slot)
{
    SJ_TRACE_FN();
    if (slot < 0 || slot >= ATTACK_SLOTS) {
        proc_fatal(FATAL_PORT, 0, "natural_attack_item");
    }
    memset(item, 0, sizeof *item);
    memcpy(item->generic_name, str_claw, sizeof str_claw);
    item->range[0] = 1;
    item->attacks = 1;
    item->type = ITEM_WEAPON;
    item->damage_sm = c->attacks[slot].damage;
    item->damage_l = c->attacks[slot].damage;
}

// [DR-1.0.1 #312] CP_312 C-2, D-2: f fits mode against side on level: on level, with alive members
// (mode 5: or unconscious ones), and of a side mode allows (2 the other side only, 3 and 5 side's
// own only, else either). Port-only, untraced.
bool deck_target_fits(const FIGURE *f, int16_t mode, uint8_t side, int16_t level)
{
    if (f->pos.level != level) {
        return false;
    }
    if (f->alive == 0 && !(mode == MODE_OWN_OR_UNCONSCIOUS && f->unconscious != 0)) {
        return false;
    }
    if (mode == MODE_OTHER_SIDE && f->side == side) {
        return false;
    }
    if ((mode == MODE_OWN_SIDE || mode == MODE_OWN_OR_UNCONSCIOUS) && f->side != side) {
        return false;
    }
    return true;
}

// ------------------------------------------------------------------------------ the search

// [DR-1.0.1 #312] A figure that fits mode against side on level stands at (x, y) on s (CP_312 C-2):
// the first of figures 0 to figure_count - 1; the deck is not compared. The order's figure through
// deck_order_side (AD-12 (c)). A rule function on s (TA-1.0.1.10 §4.11). Original: OTC
// target_figure_present (OVL15:07EE)
int16_t target_figure_present(const OtcState *s, int16_t mode, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    uint8_t side = deck_order_side(s, "target_figure_present");
    int16_t level = s->active_pos->level;
    for (int16_t i = 0; i < s->figure_count; i++) {
        const FIGURE *f = &s->figures[i];
        if (deck_target_fits(f, mode, side, level) && f->pos.x == x && f->pos.y == y) {
            return 1;
        }
    }
    return 0;
}

// The area test of a searched cell (CP_312 D-4; GD-1.0.1 RL-4): an index outside the cells, which
// only a ring past the map's top or bottom forms, counts as another area and is not read (no
// figure stands outside a level, so the original's read there finds nothing); a row-wrapped index
// inside the cells is read, as the original's.
static bool search_area_is(const OtcState *s, int16_t x, int16_t y, uint8_t area)
{
    const OML_LEVEL *map = s->map;
    int32_t index = (int32_t)x + (int32_t)y * (int32_t)map->h.width;
    if (index < 0 || index >= (int32_t)map->h.width * map->h.height) {
        return false;
    }
    return deck_oml_cell(map, index, "target_search")->area == area;
}

// One searched cell (CP_312 C-2): in the start's area, a figure that fits mode against side on
// level stands on it, visible (flag 1 clear) and in sight from (x1, y1).
static bool search_cell(const OtcState *s, int16_t mode, uint8_t side, int16_t level, uint8_t area,
                        int16_t x1, int16_t y1, int16_t x, int16_t y)
{
    if (!search_area_is(s, x, y, area)) {
        return false;
    }
    for (int16_t i = 0; i < s->figure_count; i++) {
        const FIGURE *f = &s->figures[i];
        if (deck_target_fits(f, mode, side, level) && f->pos.x == x && f->pos.y == y &&
            (f->flags & FIG_INVISIBLE) == 0 && combat_line_of_sight(s, x1, y1, x, y) != 0) {
            return true;
        }
    }
    return false;
}

// [DR-1.0.1 #312] The cursor's first place (CP_312 C-2, D-4; GD-1.0.1 §13, P5.64's kept
// invisible and area rules): mode 0 searches as 2. From (*x, *y), first range cells straight ahead
// in facing (0 up, 1 down, 2 left, 3 right; (uint16_t)facing past 3 takes no step, so the start
// cell is tested range times), then the square rings 1 to range from (x - e, y - e), each side 2e
// cells: the top row rightwards, the right column down, the bottom row leftwards, the left column
// up. A cell counts in the start cell's area only (search_area_is). A find writes *x, *y and gives
// 1; none leaves them and gives 0. The start cell through the accessor (FATAL_PORT
// "target_search"), the order's figure through deck_order_side. A found cell's later tests in its
// side, which the original repeats with the same result, are not repeated. A rule function on s
// (TA-1.0.1.10 §4.11). Original: OTC target_search (OVL15:08D6)
int16_t target_search(const OtcState *s, int16_t mode, int16_t *x, int16_t *y, int16_t facing,
                      int16_t range, int16_t level)
{
    SJ_TRACE_FN();
    const char *fn = "target_search";
    if (mode == MODE_ANY_AS_OTHER) {
        mode = MODE_OTHER_SIDE;
    }
    uint8_t side = deck_order_side(s, fn);
    int16_t x1 = *x;
    int16_t y1 = *y;
    uint8_t area = step_cell(s, x1, y1, fn)->area;
    int16_t cx = x1;
    int16_t cy = y1;
    bool found = false;
    for (int16_t e = 0; !found && e < range; e++) {
        if ((uint16_t)facing < FACINGS) {
            switch (facing) {
            case FACING_UP:
                cy = items_s16((int32_t)cy - 1);
                break;
            case FACING_DOWN:
                cy = items_s16((int32_t)cy + 1);
                break;
            case FACING_LEFT:
                cx = items_s16((int32_t)cx - 1);
                break;
            default: // FACING_RIGHT
                cx = items_s16((int32_t)cx + 1);
                break;
            }
        }
        found = search_cell(s, mode, side, level, area, x1, y1, cx, cy);
    }
    for (int16_t e = 1; !found && e <= range; e++) {
        cx = items_s16((int32_t)x1 - e);
        cy = items_s16((int32_t)y1 - e);
        int16_t n = items_s16((int32_t)e * 2);
        for (int16_t k = 0; !found && k < n; k++) {
            found = search_cell(s, mode, side, level, area, x1, y1, cx, cy);
            cx = found ? cx : items_s16((int32_t)cx + 1);
        }
        for (int16_t k = 0; !found && k < n; k++) {
            found = search_cell(s, mode, side, level, area, x1, y1, cx, cy);
            cy = found ? cy : items_s16((int32_t)cy + 1);
        }
        for (int16_t k = 0; !found && k < n; k++) {
            found = search_cell(s, mode, side, level, area, x1, y1, cx, cy);
            cx = found ? cx : items_s16((int32_t)cx - 1);
        }
        for (int16_t k = 0; !found && k < n; k++) {
            found = search_cell(s, mode, side, level, area, x1, y1, cx, cy);
            cy = found ? cy : items_s16((int32_t)cy - 1);
        }
    }
    if (!found) {
        return 0;
    }
    *x = cx;
    *y = cy;
    return 1;
}

// ------------------------------------------------------------------------------ the range checks

// [DR-1.0.1 #312] The cursor at (x, y) may step to (x + 1, y - 1) (CP_312 C-2): y > margin and x +
// 1 < width - margin; the new cell free (step_free); its row and its column each within range of
// the active figure's. The index is never bounded but by the accessor (AD-12 (c)). A rule function
// on s (TA-1.0.1.10 §4.11). Original: OTC target_step_ok_ne (OVL15:0FEA)
int16_t target_step_ok_ne(const OtcState *s, int16_t x, int16_t y, int16_t range)
{
    SJ_TRACE_FN();
    if (y <= s->margin) {
        return 0;
    }
    int16_t nx = items_s16((int32_t)x + 1);
    int16_t ny = items_s16((int32_t)y - 1);
    if (step_lim(s) <= nx) {
        return 0;
    }
    if (!step_free(step_cell(s, nx, ny, "target_step_ok_ne"))) {
        return 0;
    }
    if (step_dist(s->active_pos->y, ny) <= range && step_dist(s->active_pos->x, nx) <= range) {
        return 1;
    }
    return 0;
}

// [DR-1.0.1 #312] To (x - 1, y - 1) (CP_312 C-2): y > margin and x > margin; then as
// target_step_ok_ne. A rule function on s (TA-1.0.1.10 §4.11). Original: OTC target_step_ok_nw
// (OVL15:10F3)
int16_t target_step_ok_nw(const OtcState *s, int16_t x, int16_t y, int16_t range)
{
    SJ_TRACE_FN();
    if (y <= s->margin) {
        return 0;
    }
    if (x <= s->margin) {
        return 0;
    }
    int16_t nx = items_s16((int32_t)x - 1);
    int16_t ny = items_s16((int32_t)y - 1);
    if (!step_free(step_cell(s, nx, ny, "target_step_ok_nw"))) {
        return 0;
    }
    if (step_dist(s->active_pos->y, ny) <= range && step_dist(s->active_pos->x, nx) <= range) {
        return 1;
    }
    return 0;
}

// [DR-1.0.1 #312] To (x + 1, y + 1) (CP_312 C-2): y + 1 and x + 1 each below width - margin (the
// row against the width: GD-1.0.1 §13, P5.64, kept); then as target_step_ok_ne. A rule function on
// s (TA-1.0.1.10 §4.11). Original: OTC target_step_ok_se (OVL15:11ED)
int16_t target_step_ok_se(const OtcState *s, int16_t x, int16_t y, int16_t range)
{
    SJ_TRACE_FN();
    int16_t nx = items_s16((int32_t)x + 1);
    int16_t ny = items_s16((int32_t)y + 1);
    if (step_lim(s) <= ny) {
        return 0;
    }
    if (step_lim(s) <= nx) {
        return 0;
    }
    if (!step_free(step_cell(s, nx, ny, "target_step_ok_se"))) {
        return 0;
    }
    if (step_dist(s->active_pos->y, ny) <= range && step_dist(s->active_pos->x, nx) <= range) {
        return 1;
    }
    return 0;
}

// [DR-1.0.1 #312] To (x - 1, y + 1) (CP_312 C-2): y + 1 below width - margin (the width, kept) and
// x > margin; then as target_step_ok_ne. A rule function on s (TA-1.0.1.10 §4.11). Original: OTC
// target_step_ok_sw (OVL15:1305)
int16_t target_step_ok_sw(const OtcState *s, int16_t x, int16_t y, int16_t range)
{
    SJ_TRACE_FN();
    int16_t nx = items_s16((int32_t)x - 1);
    int16_t ny = items_s16((int32_t)y + 1);
    if (step_lim(s) <= ny) {
        return 0;
    }
    if (x <= s->margin) {
        return 0;
    }
    if (!step_free(step_cell(s, nx, ny, "target_step_ok_sw"))) {
        return 0;
    }
    if (step_dist(s->active_pos->y, ny) <= range && step_dist(s->active_pos->x, nx) <= range) {
        return 1;
    }
    return 0;
}

// [DR-1.0.1 #312] To (x, y - 1) (CP_312 C-2): y > margin; the new cell free; its row within range.
// A rule function on s (TA-1.0.1.10 §4.11). Original: OTC target_step_ok_n (OVL15:140E)
int16_t target_step_ok_n(const OtcState *s, int16_t x, int16_t y, int16_t range)
{
    SJ_TRACE_FN();
    if (y <= s->margin) {
        return 0;
    }
    int16_t ny = items_s16((int32_t)y - 1);
    if (!step_free(step_cell(s, x, ny, "target_step_ok_n"))) {
        return 0;
    }
    if (range < step_dist(s->active_pos->y, ny)) {
        return 0;
    }
    return 1;
}

// [DR-1.0.1 #312] To (x, y + 1) (CP_312 C-2): y, not y + 1, below width - margin (the width and
// the current row: GD-1.0.1 §13, P5.64, kept); the new cell free; its row within range. A rule
// function on s (TA-1.0.1.10 §4.11). Original: OTC target_step_ok_s (OVL15:14DD)
int16_t target_step_ok_s(const OtcState *s, int16_t x, int16_t y, int16_t range)
{
    SJ_TRACE_FN();
    if (step_lim(s) <= y) {
        return 0;
    }
    int16_t ny = items_s16((int32_t)y + 1);
    if (!step_free(step_cell(s, x, ny, "target_step_ok_s"))) {
        return 0;
    }
    if (range < step_dist(s->active_pos->y, ny)) {
        return 0;
    }
    return 1;
}

// [DR-1.0.1 #312] To (x - 1, y) (CP_312 C-2): x > margin; the new cell free; its column within
// range. A rule function on s (TA-1.0.1.10 §4.11). Original: OTC target_step_ok_w (OVL15:1599)
int16_t target_step_ok_w(const OtcState *s, int16_t x, int16_t y, int16_t range)
{
    SJ_TRACE_FN();
    if (x <= s->margin) {
        return 0;
    }
    int16_t nx = items_s16((int32_t)x - 1);
    if (!step_free(step_cell(s, nx, y, "target_step_ok_w"))) {
        return 0;
    }
    if (range < step_dist(s->active_pos->x, nx)) {
        return 0;
    }
    return 1;
}

// [DR-1.0.1 #312] To (x + 1, y) (CP_312 C-2): x, not x + 1, below width - margin (kept); the new
// cell free; its column within range. A rule function on s (TA-1.0.1.10 §4.11). Original: OTC
// target_step_ok_e (OVL15:1649)
int16_t target_step_ok_e(const OtcState *s, int16_t x, int16_t y, int16_t range)
{
    SJ_TRACE_FN();
    if (step_lim(s) <= x) {
        return 0;
    }
    int16_t nx = items_s16((int32_t)x + 1);
    if (!step_free(step_cell(s, nx, y, "target_step_ok_e"))) {
        return 0;
    }
    if (range < step_dist(s->active_pos->x, nx)) {
        return 0;
    }
    return 1;
}

// ------------------------------------------------------------------------------ the defence and
// the conditions

// [DR-1.0.1 #313] DEFEND (CP_313 C-2; GD-1.0.1 §13 line 515): every member of s's order figure
// read, ac_bonus + 4 (8-bit), written back to the crew file, freed. The order's figure through
// deck_order_figure (AD-12 (c)). A rule function on s (TA-1.0.1.10 §4.11). Original: OTC
// combat_defend (OVL15:1705)
void combat_defend(const OtcState *s)
{
    SJ_TRACE_FN();
    FIGURE *fig = deck_order_figure(s, "combat_defend");
    for (int16_t m = 0; m < fig->members; m++) {
        CHARACTER *c = figure_member_read(s, fig, m);
        c->ac_bonus = items_s8((int32_t)c->ac_bonus + DEFEND_BONUS);
        figure_member_write(s, c, fig, m);
        mem_free(c, NULL);
    }
}

// The first of c's 10 condition slots whose code, zero-extended, equals code, else -1.
static int16_t condition_slot(const CHARACTER *c, int16_t code)
{
    for (int16_t i = 0; i < CONDITION_SLOTS; i++) {
        if ((int32_t)c->conditions[i].code == (int32_t)code) {
            return i;
        }
    }
    return -1;
}

// [DR-1.0.1 #313] The first slot with code (CP_313 C-2): a duration of 0 stays; else it loses 1,
// and at 0 the code is cleared. Original: OTC char_condition_tick (OVL15:1798)
void char_condition_tick(CHARACTER *c, int16_t code)
{
    SJ_TRACE_FN();
    int16_t i = condition_slot(c, code);
    if (i < 0 || c->conditions[i].duration == 0) {
        return;
    }
    c->conditions[i].duration = (uint8_t)(c->conditions[i].duration - 1);
    if (c->conditions[i].duration == 0) {
        c->conditions[i].code = 0;
    }
}

// [DR-1.0.1 #313] The duration byte of the first slot with code, else 0 (CP_313 C-2). Original:
// OTC char_condition_duration (OVL15:1815)
int16_t char_condition_duration(CHARACTER *c, int16_t code)
{
    SJ_TRACE_FN();
    int16_t i = condition_slot(c, code);
    return i < 0 ? 0 : (int16_t)c->conditions[i].duration;
}

// ------------------------------------------------------------------------------ the map effects

// [DR-1.0.1 #313] A map effect at (x, y) on s's shown level (CP_313 C-2, D-7; TA-1.0.1.10 §4.7):
// the first entry below the count with kind 0, else appended, the count + 1; a count that reaches
// effect_max grows the table by 50 ("new map effects"; NULL is error_exit(432h), GD-1.0.1 RL-22),
// the old entries copied and the old block freed. The level is s->level's low byte, signed. A NULL
// table or a count outside 0 to effect_max - 1, and a grown size past the original's 16 bits
// ((max + 50) x 7 above FFFFh), are proc_fatal(FATAL_PORT, 0, "combat_effect_add") (AD-12 (c),
// (f)). The block holds max + 50 of the port's entries. A rule function on s (TA-1.0.1.10 §4.11).
// Original: OTC combat_effect_add (OVL15:1855)
void combat_effect_add(OtcState *s, int16_t x, int16_t y, uint8_t kind, uint8_t rounds)
{
    SJ_TRACE_FN();
    const char *fn = "combat_effect_add";
    if (s->effects == NULL || s->effect_count < 0 || s->effect_count >= s->effect_max) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    int8_t level = items_s8(s->level);
    COMBAT_EFFECT *e = NULL;
    for (int16_t i = 0; i < s->effect_count; i++) {
        if (s->effects[i].kind == 0) {
            e = &s->effects[i];
            break;
        }
    }
    bool append = e == NULL;
    if (append) {
        e = &s->effects[s->effect_count];
    }
    e->level = level;
    e->x = x;
    e->y = y;
    e->kind = kind;
    e->rounds = rounds;
    if (!append) {
        return;
    }
    s->effect_count++;
    if (s->effect_count != s->effect_max) {
        return;
    }
    int32_t grown = (int32_t)s->effect_max + EFFECT_GROWTH;
    if (grown * EFFECT_BYTES > 0xFFFF) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    COMBAT_EFFECT *dest =
        mem_alloc(str_new_map_effects, (uint32_t)((size_t)grown * sizeof(COMBAT_EFFECT)));
    if (dest == NULL) {
        error_exit(ERROR_NEW_EFFECTS);
    }
    memcpy(dest, s->effects, (size_t)s->effect_max * sizeof(COMBAT_EFFECT));
    mem_free(s->effects, NULL);
    s->effect_max = (int16_t)grown;
    s->effects = dest;
}

// The first entry below s's count at (x, y) on level (the entry's level sign-extended) of kind,
// else NULL.
static COMBAT_EFFECT *effect_find(const OtcState *s, int16_t x, int16_t y, int16_t level,
                                  uint8_t kind)
{
    for (int16_t i = 0; i < s->effect_count; i++) {
        COMBAT_EFFECT *e = &s->effects[i];
        if (e->x == x && e->y == y && (int16_t)e->level == level && e->kind == kind) {
            return e;
        }
    }
    return NULL;
}

// [DR-1.0.1 #313] The first map effect at (x, y) on level of kind gets kind 0; none, nothing
// (CP_313 C-2). effects_check's bounds (AD-12 (c)). A rule function on s (TA-1.0.1.10 §4.11).
// Original: OTC combat_effect_remove (OVL15:1A15)
void combat_effect_remove(OtcState *s, int16_t x, int16_t y, int16_t level, uint8_t kind)
{
    SJ_TRACE_FN();
    effects_check(s, "combat_effect_remove");
    COMBAT_EFFECT *e = effect_find(s, x, y, level, kind);
    if (e != NULL) {
        e->kind = 0;
    }
}

// [DR-1.0.1 #313] 1 when a map effect of kind lies at (x, y) on level, else 0 (CP_313 C-2).
// effects_check's bounds (AD-12 (c)). A rule function on s (TA-1.0.1.10 §4.11). Original: OTC
// combat_effect_at (OVL15:1A79)
int16_t combat_effect_at(const OtcState *s, int16_t x, int16_t y, int16_t level, uint8_t kind)
{
    SJ_TRACE_FN();
    effects_check(s, "combat_effect_at");
    return effect_find(s, x, y, level, kind) != NULL ? 1 : 0;
}

// [DR-1.0.1 #313] {code, rounds} into c's first slot with code 0 (CP_313 C-2; GD-1.0.1 §13 line
// 518): nothing when c has the condition (char_has_condition; its duration is not renewed) or all
// 10 slots are taken. Original: OTC char_condition_add (OVL15:1ADA)
void char_condition_add(CHARACTER *c, int16_t code, uint8_t rounds)
{
    SJ_TRACE_FN();
    if (char_has_condition(c, code) != 0) {
        return;
    }
    int16_t i = condition_slot(c, 0);
    if (i < 0) {
        return;
    }
    c->conditions[i].code = (uint8_t)code;
    c->conditions[i].duration = rounds;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
