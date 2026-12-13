// [DR-1.0.1 #27] [DR-1.0.1 #95] [DR-1.0.1 #126] [DR-1.0.1 #300] Module game/world (TA-1.0.1 §3,
// AD-1). C4 (#95): TA-1.0.1.4 §4.2's record codecs, port-only pure functions (no original function,
// no trace: TA-1.0.1.4 §4.1), with no state (§10's preamble): each reads or writes one record's
// bytes field by field, little-endian at core.h's offsets (CODE_GUIDELINE §Data and portability);
// no struct layout stands for a record's (TA-1.0.1 §4.7). Coding plan CP_95. C5 (#126): TA-1.0.1.5
// §4.2's World, the state g_world and g_party (moved here from game/shared: C4 AD-4) with
// world_reset, and the .GSF codec over SF3's records, port-only too (no trace: TA-1.0.1.5 §4.1).
// Coding plan CP_126. [DR-1.0.1 #265] C9 (#265): TA-1.0.1.9 §4.2's INV_HEADER, INV_ITEM and
// PAL_CYCLE codecs, port-only pure functions as C4's (coding plan CP_265 D-8). [DR-1.0.1 #274] C9
// (#274): SHIP_SLOT's codec exported for SHIPW.SWD's record (TA-1.0.1 §4.7; coding plan CP_274
// D-12). [DR-1.0.1 #300] C10 (#300): TA-1.0.1.10 §4.2's OML_LEVEL_HEADER, OML_CELL, OML_DANIM,
// OML_DRESSING and IPC_POS codecs, port-only pure functions as C4's (coding plan CP_300 D-8).
#include "game/world/world.h"

#include <stdint.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #95] Every memcpy below copies a span or string member by its own sizeof; the analyzer
// asks for Annex K's _s functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #95] Elements of a fixed array member.
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

// [DR-1.0.1 #95] The element records' sizes, and the offsets of the fields that end a record or
// bound one of its arrays (CP_95 D-3). The codecs read and write at these constants, and the
// assertions below tie them to <TYPE>_SIZE and to each other (TA-1.0.1.4 §4.2, TA-1.0.1 AD-1).
enum {
    ITEM_EFFECT_SIZE = 4,
    ITEM_EFFECT_FLAGS = 3,
    CONDITION_SIZE = 2,
    CONDITION_DURATION = 1,
    ATTACK_SIZE = 14,
    ATTACK_UNKNOWN_D = 0xD,
    // [DR-1.0.1 #274] SHIP_SLOT_SIZE is world.h's (CP_274 D-12).
    SHIP_SLOT_UNKNOWN_D = 0xD,
    PRT_BUTTON_SIZE = 6,
    PRT_BUTTON_NUMBER = 4,

    ITEM_EFFECTS = 0x00,
    ITEM_DAMAGE_SM = 0x14,
    ITEM_RANGE = 0x1C,
    ITEM_XP_VALUE = 0x22,
    ITEM_GENERIC_NAME = 0x69,

    CHARACTER_ITEM_IDS = 0x62,
    CHARACTER_THAC0 = 0x82,
    CHARACTER_CONDITIONS = 0x84,
    CHARACTER_HIT_DICE = 0x98,
    CHARACTER_ATTACKS = 0x9C,
    CHARACTER_UNKNOWN_C6 = 0xC6,
    CHARACTER_MAGE_MEMORIZED = 0x189,
    CHARACTER_CLERIC_MEMORIZED = 0x1CE,
    CHARACTER_MAGE_SPELLBOOK = 0x1F3,
    CHARACTER_EXC_STR = 0x209,

    PARTY_CREW = 0x1E,
    PARTY_POSITION_LEVEL = 0x1496,
    PARTY_POSITION_THAC0 = 0x149C,
    PARTY_CREW_POSITIONS = 0x14A2,
    PARTY_UNKNOWN_14A9 = 0x14A9,

    SHIP_SLOTS = 0xD6,
    SHIP_UNKNOWN_162 = 0x162,
    SHIP_PICTURE = 0x19D,

    CARGO_PORT_PERCENT = 0x0C,
    CARGO_UNKNOWN_18 = 0x18,
    CARGO_KIND = 0x5C,

    ROL_BASE = 0x01,
    ROL_CARGO_JOBS = 0x06,
    ROL_UNKNOWN_29 = 0x29,

    PRT_BUTTONS = 0x5C,

    SHIP_OFFSET_DY = 1,

    PREFS_COMBAT_DELAY = 6,

    // [DR-1.0.1 #265] TA-1.0.1.9 §4.2 (CP_265 D-8).
    INV_HEADER_ITEMS = 5,
    INV_ITEM_MINIMUM = 5,
    PAL_CYCLE_NEXT = 4,

    // [DR-1.0.1 #300] TA-1.0.1.10 §4.2 (CP_300 D-8).
    OML_HEADER_POINTERS = 10,
    OML_DANIM_ENTRY = 12,
    OML_DRESSING_ENTRY = 8,
    IPC_POS_UNUSED_4 = 4
};

// [DR-1.0.1 #95] Each record's last field ends at its size, and each array ends where the next
// field begins.
_Static_assert(ITEM_EFFECT_FLAGS + 1 == ITEM_EFFECT_SIZE, "ITEM_EFFECT ends at +4");
_Static_assert(CONDITION_DURATION + 1 == CONDITION_SIZE, "CONDITION ends at +2");
_Static_assert(ATTACK_UNKNOWN_D + 1 == ATTACK_SIZE, "ATTACK ends at +0Eh");
_Static_assert(SHIP_SLOT_UNKNOWN_D + 1 == SHIP_SLOT_SIZE, "SHIP_SLOT ends at +0Eh");
_Static_assert(PRT_BUTTON_NUMBER + 2 == PRT_BUTTON_SIZE, "PRT_BUTTON ends at +6");
_Static_assert(ITEM_EFFECTS + COUNT(((ITEM *)0)->effects) * ITEM_EFFECT_SIZE == ITEM_DAMAGE_SM,
               "ITEM.effects end at damage_sm");
_Static_assert(ITEM_RANGE + COUNT(((ITEM *)0)->range) * 2 == ITEM_XP_VALUE,
               "ITEM.range ends at xp_value");
_Static_assert(ITEM_GENERIC_NAME + sizeof(((ITEM *)0)->generic_name) == ITEM_SIZE,
               "ITEM ends at ITEM_SIZE");
_Static_assert(CHARACTER_ITEM_IDS + COUNT(((CHARACTER *)0)->item_ids) * 2 == CHARACTER_THAC0,
               "CHARACTER.item_ids end at thac0");
_Static_assert(CHARACTER_CONDITIONS + COUNT(((CHARACTER *)0)->conditions) * CONDITION_SIZE ==
                   CHARACTER_HIT_DICE,
               "CHARACTER.conditions end at hit_dice");
_Static_assert(CHARACTER_ATTACKS + COUNT(((CHARACTER *)0)->attacks) * ATTACK_SIZE ==
                   CHARACTER_UNKNOWN_C6,
               "CHARACTER.attacks end at unknown_c6");
_Static_assert(CHARACTER_UNKNOWN_C6 + sizeof(((CHARACTER *)0)->unknown_c6) == 0x128,
               "CHARACTER.unknown_c6 ends at next");
_Static_assert(CHARACTER_MAGE_MEMORIZED + COUNT(((CHARACTER *)0)->mage_memorized) ==
                   CHARACTER_CLERIC_MEMORIZED,
               "CHARACTER.mage_memorized ends at cleric_memorized");
_Static_assert(CHARACTER_CLERIC_MEMORIZED + COUNT(((CHARACTER *)0)->cleric_memorized) ==
                   CHARACTER_MAGE_SPELLBOOK,
               "CHARACTER.cleric_memorized ends at mage_spellbook");
_Static_assert(CHARACTER_EXC_STR + COUNT(((CHARACTER *)0)->exc_str) == CHARACTER_SIZE,
               "CHARACTER ends at CHARACTER_SIZE");
_Static_assert(PARTY_CREW + COUNT(((PARTY *)0)->crew) * CHARACTER_SIZE == PARTY_POSITION_LEVEL,
               "PARTY.crew ends at position_level");
_Static_assert(PARTY_POSITION_LEVEL + COUNT(((PARTY *)0)->position_level) == PARTY_POSITION_THAC0,
               "PARTY.position_level ends at position_thac0");
_Static_assert(PARTY_POSITION_THAC0 + COUNT(((PARTY *)0)->position_thac0) == PARTY_CREW_POSITIONS,
               "PARTY.position_thac0 ends at crew_positions");
_Static_assert(PARTY_CREW_POSITIONS + COUNT(((PARTY *)0)->crew_positions) + 1 == PARTY_UNKNOWN_14A9,
               "PARTY.crew_positions and avg_level end at unknown_14a9");
_Static_assert(PARTY_UNKNOWN_14A9 + 1 == PARTY_SIZE, "PARTY ends at PARTY_SIZE");
_Static_assert(SHIP_SLOTS + COUNT(((SHIP *)0)->slots) * SHIP_SLOT_SIZE == SHIP_UNKNOWN_162,
               "SHIP.slots end at unknown_162");
_Static_assert(SHIP_PICTURE + 1 == SHIP_SIZE, "SHIP ends at SHIP_SIZE");
_Static_assert(CARGO_PORT_PERCENT + COUNT(((CARGO *)0)->port_percent) * 2 == CARGO_UNKNOWN_18,
               "CARGO.port_percent ends at unknown_18");
_Static_assert(CARGO_KIND + 1 == CARGO_SIZE, "CARGO ends at CARGO_SIZE");
_Static_assert(ROL_BASE + COUNT(((ROL *)0)->base) == ROL_CARGO_JOBS, "ROL.base ends at cargo_jobs");
_Static_assert(ROL_UNKNOWN_29 + 1 == ROL_SIZE, "ROL ends at ROL_SIZE");
_Static_assert(PRT_BUTTONS + COUNT(((PRT *)0)->buttons) * PRT_BUTTON_SIZE == PRT_SIZE,
               "PRT ends at PRT_SIZE");
_Static_assert(SHIP_OFFSET_DY + 1 == SHIP_OFFSET_SIZE, "SHIP_OFFSET ends at SHIP_OFFSET_SIZE");
_Static_assert(PREFS_COMBAT_DELAY + 2 == PREFS_SIZE, "PREFS ends at PREFS_SIZE");
// [DR-1.0.1 #265]
_Static_assert(COUNT(((INV_HEADER *)0)->unused_00) + 2 == INV_HEADER_SIZE &&
                   INV_HEADER_ITEMS + 1 == INV_HEADER_SIZE,
               "INV_HEADER ends at INV_HEADER_SIZE");
_Static_assert(INV_ITEM_MINIMUM + 1 == INV_ITEM_SIZE, "INV_ITEM ends at INV_ITEM_SIZE");
_Static_assert(PAL_CYCLE_NEXT + 2 == PAL_CYCLE_SIZE, "PAL_CYCLE ends at PAL_CYCLE_SIZE");
// [DR-1.0.1 #300]
_Static_assert(7 + COUNT(((OML_LEVEL_HEADER *)0)->unknown_7) == OML_HEADER_POINTERS &&
                   OML_HEADER_POINTERS + COUNT(((OML_LEVEL_HEADER *)0)->editor_pointers) ==
                       OML_LEVEL_HEADER_SIZE,
               "OML_LEVEL_HEADER ends at OML_LEVEL_HEADER_SIZE");
_Static_assert(OML_DANIM_ENTRY + 1 == OML_DANIM_SIZE, "OML_DANIM ends at OML_DANIM_SIZE");
_Static_assert(OML_DRESSING_ENTRY + 1 == OML_DRESSING_SIZE,
               "OML_DRESSING ends at OML_DRESSING_SIZE");
_Static_assert(IPC_POS_UNUSED_4 + 2 == IPC_POS_SIZE, "IPC_POS ends at IPC_POS_SIZE");

// [DR-1.0.1 #95] Little-endian scalars at a byte pointer. Shifts are done on uint32_t, never on a
// promoted int; unsigned to signed goes through a bias, branch-free and defined for every value.
static int8_t get_i8(const uint8_t *p) { return (int8_t)((int)(p[0] ^ 0x80u) - 0x80); }

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)((uint32_t)p[0] | (uint32_t)p[1] << 8);
}

static int16_t get_i16(const uint8_t *p)
{
    return (int16_t)((int32_t)(get_u16(p) ^ 0x8000u) - 0x8000);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int32_t get_i32(const uint8_t *p)
{
    return (int32_t)((int64_t)(get_u32(p) ^ 0x80000000u) - 0x80000000LL);
}

static void put_i8(uint8_t *p, int8_t v) { p[0] = (uint8_t)v; }

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void put_i16(uint8_t *p, int16_t v) { put_u16(p, (uint16_t)v); }

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8 & 0xFFu);
    p[2] = (uint8_t)(v >> 16 & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

static void put_i32(uint8_t *p, int32_t v) { put_u32(p, (uint32_t)v); }

// [DR-1.0.1 #95] DICE (engine/util): sides, count, bonus at +0, +1, +2.
static void dice_get(const uint8_t *p, DICE *d)
{
    d->sides = p[0];
    d->count = p[1];
    d->bonus = p[2];
}

static void dice_put(uint8_t *p, const DICE *d)
{
    p[0] = d->sides;
    p[1] = d->count;
    p[2] = d->bonus;
}

// [DR-1.0.1 #95] The element records: ITEM_EFFECT (4 bytes), CONDITION (2), ATTACK (14),
// SHIP_SLOT (14), PRT_BUTTON (6).
static void effect_read(const uint8_t *src, ITEM_EFFECT *out)
{
    memcpy(out->unknown_0, src, sizeof out->unknown_0);
    out->effect = src[2];
    out->flags = src[ITEM_EFFECT_FLAGS];
}

static void effect_write(const ITEM_EFFECT *in, uint8_t *dst)
{
    memcpy(dst, in->unknown_0, sizeof in->unknown_0);
    dst[2] = in->effect;
    dst[ITEM_EFFECT_FLAGS] = in->flags;
}

static void condition_read(const uint8_t *src, CONDITION *out)
{
    out->code = src[0];
    out->duration = src[CONDITION_DURATION];
}

static void condition_write(const CONDITION *in, uint8_t *dst)
{
    dst[0] = in->code;
    dst[CONDITION_DURATION] = in->duration;
}

static void attack_read(const uint8_t *src, ATTACK *out)
{
    dice_get(src, &out->damage);
    out->pad_3 = src[3];
    out->flags_a = get_u16(src + 4);
    out->flags_b = get_u16(src + 6);
    out->flags_c = get_u16(src + 8);
    memcpy(out->unknown_a, src + 0xA, sizeof out->unknown_a);
    out->chance = src[0xC];
    out->unknown_d = src[ATTACK_UNKNOWN_D];
}

static void attack_write(const ATTACK *in, uint8_t *dst)
{
    dice_put(dst, &in->damage);
    dst[3] = in->pad_3;
    put_u16(dst + 4, in->flags_a);
    put_u16(dst + 6, in->flags_b);
    put_u16(dst + 8, in->flags_c);
    memcpy(dst + 0xA, in->unknown_a, sizeof in->unknown_a);
    dst[0xC] = in->chance;
    dst[ATTACK_UNKNOWN_D] = in->unknown_d;
}

// [DR-1.0.1 #274] SHIP_SLOT's codec, exported for SHIPW.SWD's record (CP_274 D-12).
void world_ship_slot_read(const uint8_t *src, SHIP_SLOT *out)
{
    out->item = get_i16(src);
    out->lob = get_i16(src + 2);
    out->x = get_i16(src + 4);
    out->y = get_i16(src + 6);
    out->crew = get_i16(src + 8);
    out->group = src[0xA];
    out->unknown_b = src[0xB];
    out->mode = src[0xC];
    out->unknown_d = src[SHIP_SLOT_UNKNOWN_D];
}

void world_ship_slot_write(const SHIP_SLOT *in, uint8_t *dst)
{
    put_i16(dst, in->item);
    put_i16(dst + 2, in->lob);
    put_i16(dst + 4, in->x);
    put_i16(dst + 6, in->y);
    put_i16(dst + 8, in->crew);
    dst[0xA] = in->group;
    dst[0xB] = in->unknown_b;
    dst[0xC] = in->mode;
    dst[SHIP_SLOT_UNKNOWN_D] = in->unknown_d;
}

static void button_read(const uint8_t *src, PRT_BUTTON *out)
{
    out->button = get_i16(src);
    out->action = get_i16(src + 2);
    out->number = get_i16(src + PRT_BUTTON_NUMBER);
}

static void button_write(const PRT_BUTTON *in, uint8_t *dst)
{
    put_i16(dst, in->button);
    put_i16(dst + 2, in->action);
    put_i16(dst + PRT_BUTTON_NUMBER, in->number);
}

// [DR-1.0.1 #95] ITEM.
void world_item_read(const uint8_t *src, ITEM *out)
{
    for (size_t i = 0; i < COUNT(out->effects); i++) {
        effect_read(src + ITEM_EFFECTS + i * ITEM_EFFECT_SIZE, &out->effects[i]);
    }
    dice_get(src + ITEM_DAMAGE_SM, &out->damage_sm);
    out->pad_17 = src[0x17];
    dice_get(src + 0x18, &out->damage_l);
    out->pad_1b = src[0x1B];
    for (size_t i = 0; i < COUNT(out->range); i++) {
        out->range[i] = get_i16(src + ITEM_RANGE + i * 2);
    }
    out->xp_value = get_u16(src + ITEM_XP_VALUE);
    out->weight = get_u16(src + 0x24);
    out->flags = get_u16(src + 0x26);
    out->id = get_i16(src + 0x28);
    out->unknown_2a = get_u16(src + 0x2A);
    out->race_mask = get_u16(src + 0x2C);
    out->alignment_mask = get_u16(src + 0x2E);
    out->class_mask = get_u16(src + 0x30);
    out->slayer_mask = get_u16(src + 0x32);
    out->price = get_i32(src + 0x34);
    out->ship_hit = get_i8(src + 0x38);
    out->attacks = src[0x39];
    out->reload = src[0x3A];
    out->fired_sec = get_i8(src + 0x3B);
    out->fired_min = get_i8(src + 0x3C);
    memcpy(out->unknown_3d, src + 0x3D, sizeof out->unknown_3d);
    out->unknown_3f = src[0x3F];
    out->charges = src[0x40];
    out->quantity = get_i8(src + 0x41);
    out->type = src[0x42];
    out->traits = src[0x43];
    out->use = src[0x44];
    out->ac_base = get_i8(src + 0x45);
    out->ac_magic = get_i8(src + 0x46);
    out->durability = src[0x47];
    out->hit_bonus = src[0x48];
    out->slayer_bonus = src[0x49];
    memcpy(out->name, src + 0x4A, sizeof out->name);
    memcpy(out->generic_name, src + ITEM_GENERIC_NAME, sizeof out->generic_name);
}

void world_item_write(const ITEM *in, uint8_t *dst)
{
    for (size_t i = 0; i < COUNT(in->effects); i++) {
        effect_write(&in->effects[i], dst + ITEM_EFFECTS + i * ITEM_EFFECT_SIZE);
    }
    dice_put(dst + ITEM_DAMAGE_SM, &in->damage_sm);
    dst[0x17] = in->pad_17;
    dice_put(dst + 0x18, &in->damage_l);
    dst[0x1B] = in->pad_1b;
    for (size_t i = 0; i < COUNT(in->range); i++) {
        put_i16(dst + ITEM_RANGE + i * 2, in->range[i]);
    }
    put_u16(dst + ITEM_XP_VALUE, in->xp_value);
    put_u16(dst + 0x24, in->weight);
    put_u16(dst + 0x26, in->flags);
    put_i16(dst + 0x28, in->id);
    put_u16(dst + 0x2A, in->unknown_2a);
    put_u16(dst + 0x2C, in->race_mask);
    put_u16(dst + 0x2E, in->alignment_mask);
    put_u16(dst + 0x30, in->class_mask);
    put_u16(dst + 0x32, in->slayer_mask);
    put_i32(dst + 0x34, in->price);
    put_i8(dst + 0x38, in->ship_hit);
    dst[0x39] = in->attacks;
    dst[0x3A] = in->reload;
    put_i8(dst + 0x3B, in->fired_sec);
    put_i8(dst + 0x3C, in->fired_min);
    memcpy(dst + 0x3D, in->unknown_3d, sizeof in->unknown_3d);
    dst[0x3F] = in->unknown_3f;
    dst[0x40] = in->charges;
    put_i8(dst + 0x41, in->quantity);
    dst[0x42] = in->type;
    dst[0x43] = in->traits;
    dst[0x44] = in->use;
    put_i8(dst + 0x45, in->ac_base);
    put_i8(dst + 0x46, in->ac_magic);
    dst[0x47] = in->durability;
    dst[0x48] = in->hit_bonus;
    dst[0x49] = in->slayer_bonus;
    memcpy(dst + 0x4A, in->name, sizeof in->name);
    memcpy(dst + ITEM_GENERIC_NAME, in->generic_name, sizeof in->generic_name);
}

// [DR-1.0.1 #95] CHARACTER.
void world_character_read(const uint8_t *src, CHARACTER *out)
{
    out->id = get_i16(src);
    out->fixed_hp = get_i16(src + 0x02);
    out->creature_bits = get_u16(src + 0x04);
    out->foe_bits = get_u16(src + 0x06);
    out->hp = get_i16(src + 0x08);
    out->hp_max = get_i16(src + 0x0A);
    out->hp_copy = get_i16(src + 0x0C);
    memcpy(out->unknown_0e, src + 0x0E, sizeof out->unknown_0e);
    out->identify_used = get_i16(src + 0x10);
    memcpy(out->unknown_12, src + 0x12, sizeof out->unknown_12);
    out->xp = get_i32(src + 0x1E);
    memcpy(out->unknown_22, src + 0x22, sizeof out->unknown_22);
    out->xp_copy = get_i32(src + 0x3A);
    memcpy(out->unknown_3e, src + 0x3E, sizeof out->unknown_3e);
    out->gold = get_i32(src + 0x56);
    out->xp_value = get_i32(src + 0x5A);
    out->immunity = get_u16(src + 0x5E);
    out->resistance = get_u16(src + 0x60);
    for (size_t i = 0; i < COUNT(out->item_ids); i++) {
        out->item_ids[i] = get_i16(src + CHARACTER_ITEM_IDS + i * 2);
    }
    out->thac0 = get_i16(src + CHARACTER_THAC0);
    for (size_t i = 0; i < COUNT(out->conditions); i++) {
        condition_read(src + CHARACTER_CONDITIONS + i * CONDITION_SIZE, &out->conditions[i]);
    }
    dice_get(src + CHARACTER_HIT_DICE, &out->hit_dice);
    out->pad_9b = src[0x9B];
    for (size_t i = 0; i < COUNT(out->attacks); i++) {
        attack_read(src + CHARACTER_ATTACKS + i * ATTACK_SIZE, &out->attacks[i]);
    }
    memcpy(out->unknown_c6, src + CHARACTER_UNKNOWN_C6, sizeof out->unknown_c6);
    out->next = get_u32(src + 0x128);
    memcpy(out->name, src + 0x12C, sizeof out->name);
    out->race = src[0x146];
    out->gender = src[0x147];
    for (size_t i = 0; i < COUNT(out->abilities); i++) {
        out->abilities[i] = src[0x148 + i];
    }
    memcpy(out->unknown_14e, src + 0x14E, sizeof out->unknown_14e);
    for (size_t i = 0; i < COUNT(out->abilities2); i++) {
        out->abilities2[i] = src[0x150 + i];
    }
    memcpy(out->unknown_156, src + 0x156, sizeof out->unknown_156);
    for (size_t i = 0; i < COUNT(out->abilities3); i++) {
        out->abilities3[i] = src[0x158 + i];
    }
    memcpy(out->unknown_15e, src + 0x15E, sizeof out->unknown_15e);
    out->class_bits = src[0x160];
    memcpy(out->unknown_161, src + 0x161, sizeof out->unknown_161);
    out->alignment = src[0x167];
    out->unknown_168 = src[0x168];
    out->move_mode = src[0x169];
    memcpy(out->unknown_16a, src + 0x16A, sizeof out->unknown_16a);
    out->move = src[0x16C];
    out->move_alt = src[0x16D];
    memcpy(out->unknown_16e, src + 0x16E, sizeof out->unknown_16e);
    out->small = src[0x170];
    out->ac_bonus = get_i8(src + 0x171);
    out->unknown_172 = src[0x172];
    out->prestige = get_i8(src + 0x173);
    memcpy(out->unknown_174, src + 0x174, sizeof out->unknown_174);
    out->magic_resistance = src[0x179];
    out->hit_plus_needed = src[0x17A];
    for (size_t i = 0; i < COUNT(out->save_bonus); i++) {
        out->save_bonus[i] = src[0x17B + i];
    }
    out->level = src[0x180];
    memcpy(out->unknown_181, src + 0x181, sizeof out->unknown_181);
    out->spell_lock = src[0x188];
    for (size_t i = 0; i < COUNT(out->mage_memorized); i++) {
        out->mage_memorized[i] = src[CHARACTER_MAGE_MEMORIZED + i];
    }
    for (size_t i = 0; i < COUNT(out->cleric_memorized); i++) {
        out->cleric_memorized[i] = src[CHARACTER_CLERIC_MEMORIZED + i];
    }
    memcpy(out->mage_spellbook, src + CHARACTER_MAGE_SPELLBOOK, sizeof out->mage_spellbook);
    memcpy(out->cleric_spells, src + 0x1FC, sizeof out->cleric_spells);
    out->ai = src[0x205];
    out->attack_count = src[0x206];
    out->icon = src[0x207];
    out->unknown_208 = src[0x208];
    for (size_t i = 0; i < COUNT(out->exc_str); i++) {
        out->exc_str[i] = src[CHARACTER_EXC_STR + i];
    }
}

void world_character_write(const CHARACTER *in, uint8_t *dst)
{
    put_i16(dst, in->id);
    put_i16(dst + 0x02, in->fixed_hp);
    put_u16(dst + 0x04, in->creature_bits);
    put_u16(dst + 0x06, in->foe_bits);
    put_i16(dst + 0x08, in->hp);
    put_i16(dst + 0x0A, in->hp_max);
    put_i16(dst + 0x0C, in->hp_copy);
    memcpy(dst + 0x0E, in->unknown_0e, sizeof in->unknown_0e);
    put_i16(dst + 0x10, in->identify_used);
    memcpy(dst + 0x12, in->unknown_12, sizeof in->unknown_12);
    put_i32(dst + 0x1E, in->xp);
    memcpy(dst + 0x22, in->unknown_22, sizeof in->unknown_22);
    put_i32(dst + 0x3A, in->xp_copy);
    memcpy(dst + 0x3E, in->unknown_3e, sizeof in->unknown_3e);
    put_i32(dst + 0x56, in->gold);
    put_i32(dst + 0x5A, in->xp_value);
    put_u16(dst + 0x5E, in->immunity);
    put_u16(dst + 0x60, in->resistance);
    for (size_t i = 0; i < COUNT(in->item_ids); i++) {
        put_i16(dst + CHARACTER_ITEM_IDS + i * 2, in->item_ids[i]);
    }
    put_i16(dst + CHARACTER_THAC0, in->thac0);
    for (size_t i = 0; i < COUNT(in->conditions); i++) {
        condition_write(&in->conditions[i], dst + CHARACTER_CONDITIONS + i * CONDITION_SIZE);
    }
    dice_put(dst + CHARACTER_HIT_DICE, &in->hit_dice);
    dst[0x9B] = in->pad_9b;
    for (size_t i = 0; i < COUNT(in->attacks); i++) {
        attack_write(&in->attacks[i], dst + CHARACTER_ATTACKS + i * ATTACK_SIZE);
    }
    memcpy(dst + CHARACTER_UNKNOWN_C6, in->unknown_c6, sizeof in->unknown_c6);
    put_u32(dst + 0x128, in->next);
    memcpy(dst + 0x12C, in->name, sizeof in->name);
    dst[0x146] = in->race;
    dst[0x147] = in->gender;
    for (size_t i = 0; i < COUNT(in->abilities); i++) {
        dst[0x148 + i] = in->abilities[i];
    }
    memcpy(dst + 0x14E, in->unknown_14e, sizeof in->unknown_14e);
    for (size_t i = 0; i < COUNT(in->abilities2); i++) {
        dst[0x150 + i] = in->abilities2[i];
    }
    memcpy(dst + 0x156, in->unknown_156, sizeof in->unknown_156);
    for (size_t i = 0; i < COUNT(in->abilities3); i++) {
        dst[0x158 + i] = in->abilities3[i];
    }
    memcpy(dst + 0x15E, in->unknown_15e, sizeof in->unknown_15e);
    dst[0x160] = in->class_bits;
    memcpy(dst + 0x161, in->unknown_161, sizeof in->unknown_161);
    dst[0x167] = in->alignment;
    dst[0x168] = in->unknown_168;
    dst[0x169] = in->move_mode;
    memcpy(dst + 0x16A, in->unknown_16a, sizeof in->unknown_16a);
    dst[0x16C] = in->move;
    dst[0x16D] = in->move_alt;
    memcpy(dst + 0x16E, in->unknown_16e, sizeof in->unknown_16e);
    dst[0x170] = in->small;
    put_i8(dst + 0x171, in->ac_bonus);
    dst[0x172] = in->unknown_172;
    put_i8(dst + 0x173, in->prestige);
    memcpy(dst + 0x174, in->unknown_174, sizeof in->unknown_174);
    dst[0x179] = in->magic_resistance;
    dst[0x17A] = in->hit_plus_needed;
    for (size_t i = 0; i < COUNT(in->save_bonus); i++) {
        dst[0x17B + i] = in->save_bonus[i];
    }
    dst[0x180] = in->level;
    memcpy(dst + 0x181, in->unknown_181, sizeof in->unknown_181);
    dst[0x188] = in->spell_lock;
    for (size_t i = 0; i < COUNT(in->mage_memorized); i++) {
        dst[CHARACTER_MAGE_MEMORIZED + i] = in->mage_memorized[i];
    }
    for (size_t i = 0; i < COUNT(in->cleric_memorized); i++) {
        dst[CHARACTER_CLERIC_MEMORIZED + i] = in->cleric_memorized[i];
    }
    memcpy(dst + CHARACTER_MAGE_SPELLBOOK, in->mage_spellbook, sizeof in->mage_spellbook);
    memcpy(dst + 0x1FC, in->cleric_spells, sizeof in->cleric_spells);
    dst[0x205] = in->ai;
    dst[0x206] = in->attack_count;
    dst[0x207] = in->icon;
    dst[0x208] = in->unknown_208;
    for (size_t i = 0; i < COUNT(in->exc_str); i++) {
        dst[CHARACTER_EXC_STR + i] = in->exc_str[i];
    }
}

// [DR-1.0.1 #95] PARTY: a header, crew[] through the CHARACTER codec, a trailer.
void world_party_read(const uint8_t *src, PARTY *out)
{
    out->unknown_00 = get_i16(src);
    out->officers_alive = get_i16(src + 0x02);
    out->crew_alive = get_i16(src + 0x04);
    out->gunners_needed = get_i16(src + 0x06);
    out->gunners = get_i16(src + 0x08);
    out->spare_crew = get_i16(src + 0x0A);
    out->sailing_crew = get_i16(src + 0x0C);
    out->encounter_crew = get_i16(src + 0x0E);
    out->sailor_count = get_i16(src + 0x10);
    out->unknown_12 = get_i32(src + 0x12);
    out->sailor_chain = get_u32(src + 0x16);
    out->unknown_1a = get_i32(src + 0x1A);
    for (size_t i = 0; i < COUNT(out->crew); i++) {
        world_character_read(src + PARTY_CREW + i * CHARACTER_SIZE, &out->crew[i]);
    }
    for (size_t i = 0; i < COUNT(out->position_level); i++) {
        out->position_level[i] = src[PARTY_POSITION_LEVEL + i];
    }
    for (size_t i = 0; i < COUNT(out->position_thac0); i++) {
        out->position_thac0[i] = src[PARTY_POSITION_THAC0 + i];
    }
    for (size_t i = 0; i < COUNT(out->crew_positions); i++) {
        out->crew_positions[i] = src[PARTY_CREW_POSITIONS + i];
    }
    out->avg_level = src[0x14A8];
    out->unknown_14a9 = src[PARTY_UNKNOWN_14A9];
}

void world_party_write(const PARTY *in, uint8_t *dst)
{
    put_i16(dst, in->unknown_00);
    put_i16(dst + 0x02, in->officers_alive);
    put_i16(dst + 0x04, in->crew_alive);
    put_i16(dst + 0x06, in->gunners_needed);
    put_i16(dst + 0x08, in->gunners);
    put_i16(dst + 0x0A, in->spare_crew);
    put_i16(dst + 0x0C, in->sailing_crew);
    put_i16(dst + 0x0E, in->encounter_crew);
    put_i16(dst + 0x10, in->sailor_count);
    put_i32(dst + 0x12, in->unknown_12);
    put_u32(dst + 0x16, in->sailor_chain);
    put_i32(dst + 0x1A, in->unknown_1a);
    for (size_t i = 0; i < COUNT(in->crew); i++) {
        world_character_write(&in->crew[i], dst + PARTY_CREW + i * CHARACTER_SIZE);
    }
    for (size_t i = 0; i < COUNT(in->position_level); i++) {
        dst[PARTY_POSITION_LEVEL + i] = in->position_level[i];
    }
    for (size_t i = 0; i < COUNT(in->position_thac0); i++) {
        dst[PARTY_POSITION_THAC0 + i] = in->position_thac0[i];
    }
    for (size_t i = 0; i < COUNT(in->crew_positions); i++) {
        dst[PARTY_CREW_POSITIONS + i] = in->crew_positions[i];
    }
    dst[0x14A8] = in->avg_level;
    dst[PARTY_UNKNOWN_14A9] = in->unknown_14a9;
}

// [DR-1.0.1 #95] SHIP: slots[] through the slot element; weapons_items is left as it is.
void world_ship_read(const uint8_t *src, SHIP *out)
{
    out->tonnage = get_i16(src);
    out->length = get_i16(src + 0x02);
    out->width = get_i16(src + 0x04);
    out->air = get_i16(src + 0x06);
    out->cargo_capacity = get_i16(src + 0x08);
    out->cargo_load = get_i16(src + 0x0A);
    memcpy(out->unknown_0c, src + 0x0C, sizeof out->unknown_0c);
    out->hull = get_i16(src + 0xD2);
    out->hull_max = get_i16(src + 0xD4);
    for (size_t i = 0; i < COUNT(out->slots); i++) {
        world_ship_slot_read(src + SHIP_SLOTS + i * SHIP_SLOT_SIZE, &out->slots[i]);
    }
    memcpy(out->unknown_162, src + SHIP_UNKNOWN_162, sizeof out->unknown_162);
    out->maneuver_base = src[0x164];
    memcpy(out->unknown_165, src + 0x165, sizeof out->unknown_165);
    out->party = get_u32(src + 0x168);
    out->weapons = get_u32(src + 0x16C);
    memcpy(out->name, src + 0x170, sizeof out->name);
    out->type = src[0x18F];
    out->crew_min = src[0x190];
    out->crew_max = src[0x191];
    out->crew = src[0x192];
    out->air_quality = src[0x193];
    out->maneuver = src[0x194];
    out->speed = src[0x195];
    out->unknown_196 = src[0x196];
    out->landing = src[0x197];
    out->ram_type = src[0x198];
    out->options = src[0x199];
    out->gunnery = src[0x19A];
    out->hull_material = src[0x19B];
    out->helm = src[0x19C];
    out->picture = src[SHIP_PICTURE];
}

void world_ship_write(const SHIP *in, uint8_t *dst)
{
    put_i16(dst, in->tonnage);
    put_i16(dst + 0x02, in->length);
    put_i16(dst + 0x04, in->width);
    put_i16(dst + 0x06, in->air);
    put_i16(dst + 0x08, in->cargo_capacity);
    put_i16(dst + 0x0A, in->cargo_load);
    memcpy(dst + 0x0C, in->unknown_0c, sizeof in->unknown_0c);
    put_i16(dst + 0xD2, in->hull);
    put_i16(dst + 0xD4, in->hull_max);
    for (size_t i = 0; i < COUNT(in->slots); i++) {
        world_ship_slot_write(&in->slots[i], dst + SHIP_SLOTS + i * SHIP_SLOT_SIZE);
    }
    memcpy(dst + SHIP_UNKNOWN_162, in->unknown_162, sizeof in->unknown_162);
    dst[0x164] = in->maneuver_base;
    memcpy(dst + 0x165, in->unknown_165, sizeof in->unknown_165);
    put_u32(dst + 0x168, in->party);
    put_u32(dst + 0x16C, in->weapons);
    memcpy(dst + 0x170, in->name, sizeof in->name);
    dst[0x18F] = in->type;
    dst[0x190] = in->crew_min;
    dst[0x191] = in->crew_max;
    dst[0x192] = in->crew;
    dst[0x193] = in->air_quality;
    dst[0x194] = in->maneuver;
    dst[0x195] = in->speed;
    dst[0x196] = in->unknown_196;
    dst[0x197] = in->landing;
    dst[0x198] = in->ram_type;
    dst[0x199] = in->options;
    dst[0x19A] = in->gunnery;
    dst[0x19B] = in->hull_material;
    dst[0x19C] = in->helm;
    dst[SHIP_PICTURE] = in->picture;
}

// [DR-1.0.1 #95] CARGO.
void world_cargo_read(const uint8_t *src, CARGO *out)
{
    out->id = get_i16(src);
    out->item = get_i16(src + 0x02);
    out->quantity = get_u16(src + 0x04);
    out->amount = get_u16(src + 0x06);
    out->price = get_i32(src + 0x08);
    for (size_t i = 0; i < COUNT(out->port_percent); i++) {
        out->port_percent[i] = get_i16(src + CARGO_PORT_PERCENT + i * 2);
    }
    memcpy(out->unknown_18, src + CARGO_UNKNOWN_18, sizeof out->unknown_18);
    memcpy(out->name, src + 0x1E, sizeof out->name);
    memcpy(out->container, src + 0x3D, sizeof out->container);
    out->kind = src[CARGO_KIND];
}

void world_cargo_write(const CARGO *in, uint8_t *dst)
{
    put_i16(dst, in->id);
    put_i16(dst + 0x02, in->item);
    put_u16(dst + 0x04, in->quantity);
    put_u16(dst + 0x06, in->amount);
    put_i32(dst + 0x08, in->price);
    for (size_t i = 0; i < COUNT(in->port_percent); i++) {
        put_i16(dst + CARGO_PORT_PERCENT + i * 2, in->port_percent[i]);
    }
    memcpy(dst + CARGO_UNKNOWN_18, in->unknown_18, sizeof in->unknown_18);
    memcpy(dst + 0x1E, in->name, sizeof in->name);
    memcpy(dst + 0x3D, in->container, sizeof in->container);
    dst[CARGO_KIND] = in->kind;
}

// [DR-1.0.1 #95] ROL.
void world_rol_read(const uint8_t *src, ROL *out)
{
    out->marque = src[0];
    for (size_t i = 0; i < COUNT(out->base); i++) {
        out->base[i] = src[ROL_BASE + i];
    }
    out->cargo_jobs = src[ROL_CARGO_JOBS];
    out->rumors = src[0x07];
    out->sailors = src[0x08];
    out->officers = src[0x09];
    out->jobs = src[0x0A];
    out->loan_months = src[0x0B];
    out->month_year = get_i16(src + 0x0C);
    out->month_day = get_i16(src + 0x0E);
    out->week_year = get_i16(src + 0x10);
    out->week_day = get_i16(src + 0x12);
    out->moorage_tax = get_i16(src + 0x14);
    out->air_tax = get_i16(src + 0x16);
    out->cargo_tax = get_i16(src + 0x18);
    out->taxes_owed = get_i32(src + 0x1A);
    out->loan = get_i32(src + 0x1E);
    out->deposit = get_i32(src + 0x22);
    dice_get(src + 0x26, &out->sailor_dice);
    out->unknown_29 = src[ROL_UNKNOWN_29];
}

void world_rol_write(const ROL *in, uint8_t *dst)
{
    dst[0] = in->marque;
    for (size_t i = 0; i < COUNT(in->base); i++) {
        dst[ROL_BASE + i] = in->base[i];
    }
    dst[ROL_CARGO_JOBS] = in->cargo_jobs;
    dst[0x07] = in->rumors;
    dst[0x08] = in->sailors;
    dst[0x09] = in->officers;
    dst[0x0A] = in->jobs;
    dst[0x0B] = in->loan_months;
    put_i16(dst + 0x0C, in->month_year);
    put_i16(dst + 0x0E, in->month_day);
    put_i16(dst + 0x10, in->week_year);
    put_i16(dst + 0x12, in->week_day);
    put_i16(dst + 0x14, in->moorage_tax);
    put_i16(dst + 0x16, in->air_tax);
    put_i16(dst + 0x18, in->cargo_tax);
    put_i32(dst + 0x1A, in->taxes_owed);
    put_i32(dst + 0x1E, in->loan);
    put_i32(dst + 0x22, in->deposit);
    dice_put(dst + 0x26, &in->sailor_dice);
    dst[ROL_UNKNOWN_29] = in->unknown_29;
}

// [DR-1.0.1 #95] PRT: buttons[] through the button element.
void world_prt_read(const uint8_t *src, PRT *out)
{
    out->port = get_i16(src);
    memcpy(out->name, src + 0x02, sizeof out->name);
    memcpy(out->unused_34, src + 0x34, sizeof out->unused_34);
    for (size_t i = 0; i < COUNT(out->buttons); i++) {
        button_read(src + PRT_BUTTONS + i * PRT_BUTTON_SIZE, &out->buttons[i]);
    }
}

void world_prt_write(const PRT *in, uint8_t *dst)
{
    put_i16(dst, in->port);
    memcpy(dst + 0x02, in->name, sizeof in->name);
    memcpy(dst + 0x34, in->unused_34, sizeof in->unused_34);
    for (size_t i = 0; i < COUNT(in->buttons); i++) {
        button_write(&in->buttons[i], dst + PRT_BUTTONS + i * PRT_BUTTON_SIZE);
    }
}

// [DR-1.0.1 #95] SHIP_OFFSET.
void world_ship_offset_read(const uint8_t *src, SHIP_OFFSET *out)
{
    out->dx = get_i8(src);
    out->dy = get_i8(src + SHIP_OFFSET_DY);
}

void world_ship_offset_write(const SHIP_OFFSET *in, uint8_t *dst)
{
    put_i8(dst, in->dx);
    put_i8(dst + SHIP_OFFSET_DY, in->dy);
}

// [DR-1.0.1 #95] PREFS.
void world_prefs_read(const uint8_t *src, PREFS *out)
{
    out->music = src[0];
    out->sound = src[1];
    out->button_anims = src[2];
    out->hp_bars = src[3];
    out->difficulty = get_i16(src + 4);
    out->combat_delay = get_i16(src + PREFS_COMBAT_DELAY);
}

void world_prefs_write(const PREFS *in, uint8_t *dst)
{
    dst[0] = in->music;
    dst[1] = in->sound;
    dst[2] = in->button_anims;
    dst[3] = in->hp_bars;
    put_i16(dst + 4, in->difficulty);
    put_i16(dst + PREFS_COMBAT_DELAY, in->combat_delay);
}

// [DR-1.0.1 #265] INV_HEADER, INV_ITEM and PAL_CYCLE (TA-1.0.1.9 §4.2; CP_265 D-8).
void world_inv_header_read(const uint8_t *src, INV_HEADER *out)
{
    memcpy(out->unused_00, src, sizeof out->unused_00);
    out->sells = src[4];
    out->items = src[INV_HEADER_ITEMS];
}

void world_inv_header_write(const INV_HEADER *in, uint8_t *dst)
{
    memcpy(dst, in->unused_00, sizeof in->unused_00);
    dst[4] = in->sells;
    dst[INV_HEADER_ITEMS] = in->items;
}

void world_inv_item_read(const uint8_t *src, INV_ITEM *out)
{
    out->id = get_i16(src);
    out->count = get_i16(src + 2);
    out->chance = src[4];
    out->minimum = src[INV_ITEM_MINIMUM];
}

void world_inv_item_write(const INV_ITEM *in, uint8_t *dst)
{
    put_i16(dst, in->id);
    put_i16(dst + 2, in->count);
    dst[4] = in->chance;
    dst[INV_ITEM_MINIMUM] = in->minimum;
}

void world_pal_cycle_read(const uint8_t *src, PAL_CYCLE *out)
{
    out->mode = src[0];
    out->first = src[1];
    out->last = src[2];
    out->delay = src[3];
    out->next = get_u16(src + PAL_CYCLE_NEXT);
}

void world_pal_cycle_write(const PAL_CYCLE *in, uint8_t *dst)
{
    dst[0] = in->mode;
    dst[1] = in->first;
    dst[2] = in->last;
    dst[3] = in->delay;
    put_u16(dst + PAL_CYCLE_NEXT, in->next);
}

// [DR-1.0.1 #300] OML_LEVEL_HEADER, OML_CELL, OML_DANIM, OML_DRESSING and IPC_POS (TA-1.0.1.10
// §4.2; CP_300 D-8).
void world_oml_level_header_read(const uint8_t *src, OML_LEVEL_HEADER *out)
{
    out->tile_set = src[0];
    out->dress_set = src[1];
    out->tnm_set = src[2];
    out->danim_count = src[3];
    out->dressing_count = src[4];
    out->width = src[5];
    out->height = src[6];
    memcpy(out->unknown_7, src + 7, sizeof out->unknown_7);
    memcpy(out->editor_pointers, src + OML_HEADER_POINTERS, sizeof out->editor_pointers);
}

void world_oml_level_header_write(const OML_LEVEL_HEADER *in, uint8_t *dst)
{
    dst[0] = in->tile_set;
    dst[1] = in->dress_set;
    dst[2] = in->tnm_set;
    dst[3] = in->danim_count;
    dst[4] = in->dressing_count;
    dst[5] = in->width;
    dst[6] = in->height;
    memcpy(dst + 7, in->unknown_7, sizeof in->unknown_7);
    memcpy(dst + OML_HEADER_POINTERS, in->editor_pointers, sizeof in->editor_pointers);
}

void world_oml_cell_read(const uint8_t *src, OML_CELL *out)
{
    out->tile = src[0];
    out->flags = src[1];
    out->area = src[2];
}

void world_oml_cell_write(const OML_CELL *in, uint8_t *dst)
{
    dst[0] = in->tile;
    dst[1] = in->flags;
    dst[2] = in->area;
}

void world_oml_danim_read(const uint8_t *src, OML_DANIM *out)
{
    out->delay = src[0];
    out->frame_count = src[1];
    out->frame = get_i8(src + 2);
    out->mode = src[3];
    out->x = get_i16(src + 4);
    out->y = get_i16(src + 6);
    out->dx = get_i16(src + 8);
    out->dy = get_i16(src + 10);
    out->entry = src[OML_DANIM_ENTRY];
}

void world_oml_danim_write(const OML_DANIM *in, uint8_t *dst)
{
    dst[0] = in->delay;
    dst[1] = in->frame_count;
    put_i8(dst + 2, in->frame);
    dst[3] = in->mode;
    put_i16(dst + 4, in->x);
    put_i16(dst + 6, in->y);
    put_i16(dst + 8, in->dx);
    put_i16(dst + 10, in->dy);
    dst[OML_DANIM_ENTRY] = in->entry;
}

void world_oml_dressing_read(const uint8_t *src, OML_DRESSING *out)
{
    out->x = get_i16(src);
    out->y = get_i16(src + 2);
    out->dx = get_i16(src + 4);
    out->dy = get_i16(src + 6);
    out->entry = src[OML_DRESSING_ENTRY];
}

void world_oml_dressing_write(const OML_DRESSING *in, uint8_t *dst)
{
    put_i16(dst, in->x);
    put_i16(dst + 2, in->y);
    put_i16(dst + 4, in->dx);
    put_i16(dst + 6, in->dy);
    dst[OML_DRESSING_ENTRY] = in->entry;
}

void world_ipc_pos_read(const uint8_t *src, IPC_POS *out)
{
    out->x = get_i16(src);
    out->y = get_i16(src + 2);
    out->unused_4 = get_i16(src + IPC_POS_UNUSED_4);
}

void world_ipc_pos_write(const IPC_POS *in, uint8_t *dst)
{
    put_i16(dst, in->x);
    put_i16(dst + 2, in->y);
    put_i16(dst + IPC_POS_UNUSED_4, in->unused_4);
}

// ------------------------------------------------------------------- the World (TA-1.0.1.5 §4.2)

// [DR-1.0.1 #126] TA-1.0.1.5 §4.2 (CP_126 D-3): no initializer, as none of SF3 DGROUP 6ABA-8B22,
// g_nav_blink_tick and g_party has one in the original (GLOBALS.tsv init no); world_reset restores
// the image at each switch.
World g_world;
PARTY g_party;

// [DR-1.0.1 #126] Port-only (CP_126 D-3): both at the program image by assignment from zero
// constants, as shared_reset does: every byte zero, every owner OWNER_NONE, both weapons_items
// NULL, [DR-1.0.1 #173] the enemy crew table zero.
void world_reset(void)
{
    static const World zero_world = {0};
    static const PARTY zero_party = {0};
    g_world = zero_world;
    g_party = zero_party;
}

// [DR-1.0.1 #126] SF3's element records' sizes, and the offsets of the fields that start, follow
// or end an array, a record or a part (CP_126 D-2, CP_95 D-3). Each part's offsets are its own:
// WorldDgroup's from DGROUP 6AE4, SF3_GAME's from the game block, CARGO_JOB's and MISSION's from
// their own start; the World's from the .GSF's.
enum {
    POINT_SIZE = 4,
    POINT_Y = 2,
    INPUT_EVENT_SIZE = 16,
    INPUT_EVENT_TYPE = 0xE,
    SPACE_POS_SIZE = 24,
    SPACE_POS_SYS_Y = 0x14,
    SPACE_OBJECT_SIZE = 44,
    SPACE_OBJECT_FRAME = 0x2A,
    SMALL_ARMS_SHOT_SIZE = 36,
    SMALL_ARMS_SHOT_Y_END = 0x22,
    SPACE_STAR_SIZE = 28,
    SPACE_STAR_COLOR = 0x1A,
    PLANET_SIZE = 76,
    PLANET_NAME = 0x38,
    MAP_POI_SIZE = 44,
    MAP_POI_NAME = 0x18,
    SPACE_DUST_SIZE = 15,
    SPACE_DUST_COLOR = 0xE,
    JAM_STREAK_SIZE = 14,
    JAM_STREAK_COLOR = 0xC,
    CARGO_JOB_SIZE = 40,
    CARGO_JOB_CARGO_IDS = 0x04,
    CARGO_JOB_AMOUNTS = 0x14,
    CARGO_JOB_ACTIVE = 0x24,
    CARGO_JOB_UNKNOWN_27 = 0x27,
    MISSION_SIZE = 150,
    MISSION_UNKNOWN_04 = 0x04,
    MISSION_SYS_X = 0x14,
    MISSION_UNKNOWN_1C = 0x1C,
    MISSION_PRESTIGE = 0x5C,
    MISSION_UNKNOWN_60 = 0x60,
    MISSION_STORY = 0x66,
    MISSION_DONE = 0x68,
    MISSION_PAY_PLANET = 0x8C,
    MISSION_CHANCE = 0x95,

    DGROUP_STORY_STAGE = 0x10,
    DGROUP_SHOT_DIST = 0x3E,
    DGROUP_ENEMY_SHOT_DIST = 0x66,
    DGROUP_ENEMY_WRECK_X = 0x8E,
    DGROUP_SHIP_OBJ = 0x92,
    DGROUP_ENEMY_OBJ = 0xBE,
    DGROUP_PLANETS = 0xEA,
    DGROUP_DEBRIS = 0x34A,
    DGROUP_STARS = 0x55A,
    DGROUP_SMALL_ARMS = 0x104A,
    DGROUP_ENEMY_SMALL_ARMS = 0x13CE,
    DGROUP_SHOTS = 0x1752,
    DGROUP_EFFECTS = 0x190A,
    DGROUP_ENEMY_SHOTS = 0x1AC2,
    DGROUP_UNKNOWN_875E = 0x1C7A,
    DGROUP_SPACE_DUST = 0x1CA6,
    DGROUP_JAM_STREAKS = 0x1E68,
    DGROUP_YEAR = 0x1F80,
    DGROUP_ROUTE = 0x1F90,
    DGROUP_DESTINATION_NAME = 0x1FC0,
    DGROUP_ROUTE_LEGS = 0x201A,
    DGROUP_FAST_TRAVEL = 0x203E,

    GAME_DAMAGE_DEALT = 0x0C,
    GAME_DAMAGE_TAKEN = 0x14,
    GAME_AIR_DAY = 0x1C,
    GAME_SHIP = 0x54,
    GAME_CREW_HP = 0x1F2,
    GAME_ENEMY_CREW_HP = 0x2E2,
    GAME_WEAPONS = 0x3D2,
    GAME_ENEMY = 0x922,
    GAME_ENEMY_WEAPONS = 0xAC0,
    GAME_POIS = 0x1010,
    GAME_CARGO_JOB = 0x12A4,
    GAME_MISSION = 0x12CC,
    GAME_WEAPON_TIMERS = 0x1362,
    GAME_ENEMY_WEAPON_TIMERS = 0x136C,
    GAME_FLAGS = 0x1376,
    GAME_HITS_DEALT = 0x1396,
    GAME_HITS_TAKEN = 0x139A,
    GAME_ARCHERS = 0x139E,
    GAME_ENEMY_AVG_LEVEL = 0x13AF,

    ENEMY_CREW_ENEMY_CREW_ALIVE = 0x04,
    ENEMY_CREW_UNKNOWN_6AD2 = 0x14,
    ENEMY_CREW_ENEMY_MARKET = 0x18,
    ENEMY_CREW_UNKNOWN_6AD7 = 0x19,

    WORLD_GAME = 0x203F,
    WORLD_HEADING_DOT = 0x33EF,
    WORLD_NAV_BLINK_TICK = 0x33F3,
    WORLD_ENEMY_CREW = 0x33F7
};

// [DR-1.0.1 #126] Each element record ends at its size, each array where the next field begins,
// each part at its size, and the five parts make the .GSF (TA-1.0.1.5 §4.2).
_Static_assert(POINT_Y + 2 == POINT_SIZE, "POINT ends at +4");
_Static_assert(INPUT_EVENT_TYPE + 2 == INPUT_EVENT_SIZE, "INPUT_EVENT ends at +10h");
_Static_assert(SPACE_POS_SYS_Y + 4 == SPACE_POS_SIZE, "SPACE_POS ends at +18h");
_Static_assert(SPACE_OBJECT_FRAME + 2 == SPACE_OBJECT_SIZE, "SPACE_OBJECT ends at +2Ch");
_Static_assert(SMALL_ARMS_SHOT_Y_END + 2 == SMALL_ARMS_SHOT_SIZE, "SMALL_ARMS_SHOT ends at +24h");
_Static_assert(SPACE_STAR_COLOR + 2 == SPACE_STAR_SIZE, "SPACE_STAR ends at +1Ch");
_Static_assert(PLANET_NAME + sizeof(((PLANET *)0)->name) == PLANET_SIZE, "PLANET ends at +4Ch");
_Static_assert(MAP_POI_NAME + sizeof(((MAP_POI *)0)->name) == MAP_POI_SIZE, "MAP_POI ends at +2Ch");
_Static_assert(SPACE_DUST_COLOR + 1 == SPACE_DUST_SIZE, "SPACE_DUST ends at +0Fh");
_Static_assert(JAM_STREAK_COLOR + 2 == JAM_STREAK_SIZE, "JAM_STREAK ends at +0Eh");
_Static_assert(CARGO_JOB_CARGO_IDS + COUNT(((CARGO_JOB *)0)->cargo_ids) * 2 == CARGO_JOB_AMOUNTS,
               "CARGO_JOB.cargo_ids end at amounts");
_Static_assert(CARGO_JOB_AMOUNTS + COUNT(((CARGO_JOB *)0)->amounts) * 2 == CARGO_JOB_ACTIVE,
               "CARGO_JOB.amounts end at active");
_Static_assert(CARGO_JOB_UNKNOWN_27 + 1 == CARGO_JOB_SIZE, "CARGO_JOB ends at +28h");
_Static_assert(MISSION_UNKNOWN_04 + sizeof(((MISSION *)0)->unknown_04) == MISSION_SYS_X,
               "MISSION.unknown_04 ends at sys_x");
_Static_assert(MISSION_UNKNOWN_1C + sizeof(((MISSION *)0)->unknown_1c) == MISSION_PRESTIGE,
               "MISSION.unknown_1c ends at prestige");
_Static_assert(MISSION_UNKNOWN_60 + sizeof(((MISSION *)0)->unknown_60) == MISSION_STORY,
               "MISSION.unknown_60 ends at story");
_Static_assert(MISSION_DONE + COUNT(((MISSION *)0)->done) == MISSION_PAY_PLANET,
               "MISSION.done ends at pay_planet");
_Static_assert(MISSION_CHANCE + 1 == MISSION_SIZE, "MISSION ends at +96h");
_Static_assert(DGROUP_STORY_STAGE == INPUT_EVENT_SIZE,
               "WorldDgroup.wild_event ends at story_stage");
_Static_assert(DGROUP_SHOT_DIST + COUNT(((WorldDgroup *)0)->shot_dist) * 4 ==
                   DGROUP_ENEMY_SHOT_DIST,
               "WorldDgroup.shot_dist ends at enemy_shot_dist");
_Static_assert(DGROUP_ENEMY_SHOT_DIST + COUNT(((WorldDgroup *)0)->enemy_shot_dist) * 4 ==
                   DGROUP_ENEMY_WRECK_X,
               "WorldDgroup.enemy_shot_dist ends at enemy_wreck_x");
_Static_assert(DGROUP_ENEMY_WRECK_X + 4 == DGROUP_SHIP_OBJ, "WorldDgroup.ship_obj at +92h");
_Static_assert(DGROUP_SHIP_OBJ + SPACE_OBJECT_SIZE == DGROUP_ENEMY_OBJ,
               "WorldDgroup.ship_obj ends at enemy_obj");
_Static_assert(DGROUP_ENEMY_OBJ + SPACE_OBJECT_SIZE == DGROUP_PLANETS,
               "WorldDgroup.enemy_obj ends at planets");
_Static_assert(DGROUP_PLANETS + COUNT(((WorldDgroup *)0)->planets) * PLANET_SIZE == DGROUP_DEBRIS,
               "WorldDgroup.planets end at debris");
_Static_assert(DGROUP_DEBRIS + COUNT(((WorldDgroup *)0)->debris) * SPACE_OBJECT_SIZE ==
                   DGROUP_STARS,
               "WorldDgroup.debris ends at stars");
_Static_assert(DGROUP_STARS + COUNT(((WorldDgroup *)0)->stars) * SPACE_STAR_SIZE ==
                   DGROUP_SMALL_ARMS,
               "WorldDgroup.stars end at small_arms");
_Static_assert(DGROUP_SMALL_ARMS + COUNT(((WorldDgroup *)0)->small_arms) * SMALL_ARMS_SHOT_SIZE ==
                   DGROUP_ENEMY_SMALL_ARMS,
               "WorldDgroup.small_arms end at enemy_small_arms");
_Static_assert(DGROUP_ENEMY_SMALL_ARMS +
                       COUNT(((WorldDgroup *)0)->enemy_small_arms) * SMALL_ARMS_SHOT_SIZE ==
                   DGROUP_SHOTS,
               "WorldDgroup.enemy_small_arms end at shots");
_Static_assert(DGROUP_SHOTS + COUNT(((WorldDgroup *)0)->shots) * SPACE_OBJECT_SIZE ==
                   DGROUP_EFFECTS,
               "WorldDgroup.shots end at effects");
_Static_assert(DGROUP_EFFECTS + COUNT(((WorldDgroup *)0)->effects) * SPACE_OBJECT_SIZE ==
                   DGROUP_ENEMY_SHOTS,
               "WorldDgroup.effects end at enemy_shots");
_Static_assert(DGROUP_ENEMY_SHOTS + COUNT(((WorldDgroup *)0)->enemy_shots) * SPACE_OBJECT_SIZE ==
                   DGROUP_UNKNOWN_875E,
               "WorldDgroup.enemy_shots end at unknown_875e");
_Static_assert(DGROUP_UNKNOWN_875E + sizeof(((WorldDgroup *)0)->unknown_875e) == DGROUP_SPACE_DUST,
               "WorldDgroup.unknown_875e ends at space_dust");
_Static_assert(DGROUP_SPACE_DUST + COUNT(((WorldDgroup *)0)->space_dust) * SPACE_DUST_SIZE ==
                   DGROUP_JAM_STREAKS,
               "WorldDgroup.space_dust ends at jam_streaks");
_Static_assert(DGROUP_JAM_STREAKS + COUNT(((WorldDgroup *)0)->jam_streaks) * JAM_STREAK_SIZE ==
                   DGROUP_YEAR,
               "WorldDgroup.jam_streaks end at year");
_Static_assert(DGROUP_ROUTE + COUNT(((WorldDgroup *)0)->route) * SPACE_POS_SIZE ==
                   DGROUP_DESTINATION_NAME,
               "WorldDgroup.route ends at destination_name");
_Static_assert(DGROUP_DESTINATION_NAME + sizeof(((WorldDgroup *)0)->destination_name) ==
                   DGROUP_ROUTE_LEGS,
               "WorldDgroup.destination_name ends at route_legs");
_Static_assert(DGROUP_FAST_TRAVEL + 1 == WORLD_DGROUP_SIZE, "WorldDgroup ends at its size");
_Static_assert(GAME_DAMAGE_DEALT + COUNT(((SF3_GAME *)0)->damage_dealt) * 2 == GAME_DAMAGE_TAKEN,
               "SF3_GAME.damage_dealt ends at damage_taken");
_Static_assert(GAME_DAMAGE_TAKEN + COUNT(((SF3_GAME *)0)->damage_taken) * 2 == GAME_AIR_DAY,
               "SF3_GAME.damage_taken ends at air_day");
_Static_assert(GAME_SHIP + SHIP_SIZE == GAME_CREW_HP, "SF3_GAME.ship ends at crew_hp");
_Static_assert(GAME_CREW_HP + COUNT(((SF3_GAME *)0)->crew_hp) * 2 == GAME_ENEMY_CREW_HP,
               "SF3_GAME.crew_hp ends at enemy_crew_hp");
// [DR-1.0.1 #173] The block's enemy_crew_hp is the World's table's first WORLD_GSF_ENEMY_CREW_HP
// entries (TA-1.0.1.5 §4.2, AD-12): the table holds more, and its words end at weapons.
_Static_assert(GAME_ENEMY_CREW_HP + WORLD_GSF_ENEMY_CREW_HP * 2 == GAME_WEAPONS,
               "the block's enemy_crew_hp ends at weapons");
_Static_assert(WORLD_GSF_ENEMY_CREW_HP < WORLD_ENEMY_CREW_HP_SLOTS &&
                   COUNT(((World *)0)->enemy_crew_hp) == WORLD_ENEMY_CREW_HP_SLOTS,
               "World.enemy_crew_hp holds the .GSF's entries and more");
_Static_assert(GAME_WEAPONS + COUNT(((SF3_GAME *)0)->weapons) * ITEM_SIZE == GAME_ENEMY,
               "SF3_GAME.weapons end at enemy");
_Static_assert(GAME_ENEMY + SHIP_SIZE == GAME_ENEMY_WEAPONS,
               "SF3_GAME.enemy ends at enemy_weapons");
_Static_assert(GAME_ENEMY_WEAPONS + COUNT(((SF3_GAME *)0)->enemy_weapons) * ITEM_SIZE == GAME_POIS,
               "SF3_GAME.enemy_weapons end at pois");
_Static_assert(GAME_POIS + COUNT(((SF3_GAME *)0)->pois) * MAP_POI_SIZE == GAME_CARGO_JOB,
               "SF3_GAME.pois end at cargo_job");
_Static_assert(GAME_CARGO_JOB + CARGO_JOB_SIZE == GAME_MISSION,
               "SF3_GAME.cargo_job ends at mission");
_Static_assert(GAME_MISSION + MISSION_SIZE == GAME_WEAPON_TIMERS,
               "SF3_GAME.mission ends at weapon_timers");
_Static_assert(GAME_WEAPON_TIMERS + COUNT(((SF3_GAME *)0)->weapon_timers) ==
                   GAME_ENEMY_WEAPON_TIMERS,
               "SF3_GAME.weapon_timers end at enemy_weapon_timers");
_Static_assert(GAME_ENEMY_WEAPON_TIMERS + COUNT(((SF3_GAME *)0)->enemy_weapon_timers) == GAME_FLAGS,
               "SF3_GAME.enemy_weapon_timers end at flags");
_Static_assert(GAME_HITS_DEALT + COUNT(((SF3_GAME *)0)->hits_dealt) == GAME_HITS_TAKEN,
               "SF3_GAME.hits_dealt end at hits_taken");
_Static_assert(GAME_HITS_TAKEN + COUNT(((SF3_GAME *)0)->hits_taken) == GAME_ARCHERS,
               "SF3_GAME.hits_taken end at archers");
_Static_assert(GAME_ENEMY_AVG_LEVEL + 1 == SF3_GAME_SIZE, "SF3_GAME ends at SF3_GAME_SIZE");
_Static_assert(ENEMY_CREW_ENEMY_CREW_ALIVE == sizeof(((WorldEnemyCrew *)0)->enemy_save_part),
               "WorldEnemyCrew.enemy_save_part ends at enemy_crew_alive");
_Static_assert(ENEMY_CREW_UNKNOWN_6AD2 + sizeof(((WorldEnemyCrew *)0)->unknown_6ad2) ==
                   ENEMY_CREW_ENEMY_MARKET,
               "WorldEnemyCrew.unknown_6ad2 ends at enemy_market");
_Static_assert(ENEMY_CREW_UNKNOWN_6AD7 + 1 == WORLD_ENEMY_CREW_SIZE,
               "WorldEnemyCrew ends at its size");
_Static_assert(WORLD_DGROUP_SIZE == WORLD_GAME, "the game block follows the DGROUP part");
_Static_assert(WORLD_GAME + SF3_GAME_SIZE == WORLD_HEADING_DOT, "heading_dot follows the game");
_Static_assert(WORLD_HEADING_DOT + POINT_SIZE == WORLD_NAV_BLINK_TICK,
               "nav_blink_tick follows heading_dot");
_Static_assert(WORLD_NAV_BLINK_TICK + 4 == WORLD_ENEMY_CREW, "enemy_crew follows nav_blink_tick");
_Static_assert(WORLD_ENEMY_CREW + WORLD_ENEMY_CREW_SIZE == WORLD_GSF_SIZE,
               "the .GSF ends after enemy_crew");
_Static_assert(0x203F + 0x13B0 + 4 + 4 + 0x1A == WORLD_GSF_SIZE, "the .GSF is 13,329 bytes");

// [DR-1.0.1 #126] POINT and INPUT_EVENT (engine/draw, engine/input): every field int16_t.
static void point_read(const uint8_t *src, POINT *out)
{
    out->x = get_i16(src);
    out->y = get_i16(src + POINT_Y);
}

static void point_write(const POINT *in, uint8_t *dst)
{
    put_i16(dst, in->x);
    put_i16(dst + POINT_Y, in->y);
}

static void event_read(const uint8_t *src, INPUT_EVENT *out)
{
    out->x = get_i16(src);
    out->y = get_i16(src + 0x2);
    out->sec = get_i16(src + 0x4);
    out->ms = get_i16(src + 0x6);
    out->shift = get_i16(src + 0x8);
    out->scan = get_i16(src + 0xA);
    out->code = get_i16(src + 0xC);
    out->type = get_i16(src + INPUT_EVENT_TYPE);
}

static void event_write(const INPUT_EVENT *in, uint8_t *dst)
{
    put_i16(dst, in->x);
    put_i16(dst + 0x2, in->y);
    put_i16(dst + 0x4, in->sec);
    put_i16(dst + 0x6, in->ms);
    put_i16(dst + 0x8, in->shift);
    put_i16(dst + 0xA, in->scan);
    put_i16(dst + 0xC, in->code);
    put_i16(dst + INPUT_EVENT_TYPE, in->type);
}

// [DR-1.0.1 #126] SPACE_POS (24 bytes), and the records that start with one.
static void pos_read(const uint8_t *src, SPACE_POS *out)
{
    out->x = get_i32(src);
    out->y = get_i32(src + 0x04);
    out->cell_x = get_i32(src + 0x08);
    out->cell_y = get_i32(src + 0x0C);
    out->sys_x = get_i32(src + 0x10);
    out->sys_y = get_i32(src + SPACE_POS_SYS_Y);
}

static void pos_write(const SPACE_POS *in, uint8_t *dst)
{
    put_i32(dst, in->x);
    put_i32(dst + 0x04, in->y);
    put_i32(dst + 0x08, in->cell_x);
    put_i32(dst + 0x0C, in->cell_y);
    put_i32(dst + 0x10, in->sys_x);
    put_i32(dst + SPACE_POS_SYS_Y, in->sys_y);
}

static void object_read(const uint8_t *src, SPACE_OBJECT *out)
{
    pos_read(src, &out->pos);
    out->speed = get_i16(src + 0x18);
    out->heading = get_i16(src + 0x1A);
    out->spelljamming = get_i16(src + 0x1C);
    out->alt = get_i16(src + 0x1E);
    out->unknown_20 = get_i16(src + 0x20);
    out->size = get_i16(src + 0x22);
    out->unknown_24 = get_i16(src + 0x24);
    out->view = get_i16(src + 0x26);
    out->kind = src[0x28];
    out->active = src[0x29];
    out->frame = get_i16(src + SPACE_OBJECT_FRAME);
}

static void object_write(const SPACE_OBJECT *in, uint8_t *dst)
{
    pos_write(&in->pos, dst);
    put_i16(dst + 0x18, in->speed);
    put_i16(dst + 0x1A, in->heading);
    put_i16(dst + 0x1C, in->spelljamming);
    put_i16(dst + 0x1E, in->alt);
    put_i16(dst + 0x20, in->unknown_20);
    put_i16(dst + 0x22, in->size);
    put_i16(dst + 0x24, in->unknown_24);
    put_i16(dst + 0x26, in->view);
    dst[0x28] = in->kind;
    dst[0x29] = in->active;
    put_i16(dst + SPACE_OBJECT_FRAME, in->frame);
}

static void shot_read(const uint8_t *src, SMALL_ARMS_SHOT *out)
{
    pos_read(src, &out->pos);
    out->speed = get_i16(src + 0x18);
    out->heading = get_i16(src + 0x1A);
    out->spelljamming = get_i16(src + 0x1C);
    out->color = get_i16(src + 0x1E);
    out->y = get_i16(src + 0x20);
    out->y_end = get_i16(src + SMALL_ARMS_SHOT_Y_END);
}

static void shot_write(const SMALL_ARMS_SHOT *in, uint8_t *dst)
{
    pos_write(&in->pos, dst);
    put_i16(dst + 0x18, in->speed);
    put_i16(dst + 0x1A, in->heading);
    put_i16(dst + 0x1C, in->spelljamming);
    put_i16(dst + 0x1E, in->color);
    put_i16(dst + 0x20, in->y);
    put_i16(dst + SMALL_ARMS_SHOT_Y_END, in->y_end);
}

static void star_read(const uint8_t *src, SPACE_STAR *out)
{
    pos_read(src, &out->pos);
    out->y = get_i16(src + 0x18);
    out->color = get_i16(src + SPACE_STAR_COLOR);
}

static void star_write(const SPACE_STAR *in, uint8_t *dst)
{
    pos_write(&in->pos, dst);
    put_i16(dst + 0x18, in->y);
    put_i16(dst + SPACE_STAR_COLOR, in->color);
}

static void planet_read(const uint8_t *src, PLANET *out)
{
    pos_read(src, &out->pos);
    out->orbit = get_i32(src + 0x18);
    out->index = get_i16(src + 0x1C);
    out->angle = get_i16(src + 0x1E);
    out->period = get_i16(src + 0x20);
    out->period_unit = get_i16(src + 0x22);
    out->unknown_24 = get_i16(src + 0x24);
    out->color = get_i16(src + 0x26);
    out->orbit_year = get_i16(src + 0x28);
    out->orbit_day = get_i16(src + 0x2A);
    out->orbit_hour = get_i16(src + 0x2C);
    out->orbit_minute = get_i16(src + 0x2E);
    out->orbit_second = get_i32(src + 0x30);
    out->orbit_frame = get_u32(src + 0x34);
    memcpy(out->name, src + PLANET_NAME, sizeof out->name);
}

static void planet_write(const PLANET *in, uint8_t *dst)
{
    pos_write(&in->pos, dst);
    put_i32(dst + 0x18, in->orbit);
    put_i16(dst + 0x1C, in->index);
    put_i16(dst + 0x1E, in->angle);
    put_i16(dst + 0x20, in->period);
    put_i16(dst + 0x22, in->period_unit);
    put_i16(dst + 0x24, in->unknown_24);
    put_i16(dst + 0x26, in->color);
    put_i16(dst + 0x28, in->orbit_year);
    put_i16(dst + 0x2A, in->orbit_day);
    put_i16(dst + 0x2C, in->orbit_hour);
    put_i16(dst + 0x2E, in->orbit_minute);
    put_i32(dst + 0x30, in->orbit_second);
    put_u32(dst + 0x34, in->orbit_frame);
    memcpy(dst + PLANET_NAME, in->name, sizeof in->name);
}

static void poi_read(const uint8_t *src, MAP_POI *out)
{
    pos_read(src, &out->pos);
    memcpy(out->name, src + MAP_POI_NAME, sizeof out->name);
}

static void poi_write(const MAP_POI *in, uint8_t *dst)
{
    pos_write(&in->pos, dst);
    memcpy(dst + MAP_POI_NAME, in->name, sizeof in->name);
}

// [DR-1.0.1 #126] SPACE_DUST (15 bytes) and JAM_STREAK (14).
static void dust_read(const uint8_t *src, SPACE_DUST *out)
{
    out->active = get_i16(src);
    out->x = get_i16(src + 0x2);
    out->y = get_i16(src + 0x4);
    out->dx = get_i16(src + 0x6);
    out->dy = get_i16(src + 0x8);
    out->unknown_0a = get_i16(src + 0xA);
    out->unknown_0c = get_i16(src + 0xC);
    out->color = src[SPACE_DUST_COLOR];
}

static void dust_write(const SPACE_DUST *in, uint8_t *dst)
{
    put_i16(dst, in->active);
    put_i16(dst + 0x2, in->x);
    put_i16(dst + 0x4, in->y);
    put_i16(dst + 0x6, in->dx);
    put_i16(dst + 0x8, in->dy);
    put_i16(dst + 0xA, in->unknown_0a);
    put_i16(dst + 0xC, in->unknown_0c);
    dst[SPACE_DUST_COLOR] = in->color;
}

static void streak_read(const uint8_t *src, JAM_STREAK *out)
{
    out->active = get_i16(src);
    out->x = get_i16(src + 0x2);
    out->y = get_i16(src + 0x4);
    out->dx = get_i16(src + 0x6);
    out->dy = get_i16(src + 0x8);
    out->len = get_i16(src + 0xA);
    out->color = get_i16(src + JAM_STREAK_COLOR);
}

static void streak_write(const JAM_STREAK *in, uint8_t *dst)
{
    put_i16(dst, in->active);
    put_i16(dst + 0x2, in->x);
    put_i16(dst + 0x4, in->y);
    put_i16(dst + 0x6, in->dx);
    put_i16(dst + 0x8, in->dy);
    put_i16(dst + 0xA, in->len);
    put_i16(dst + JAM_STREAK_COLOR, in->color);
}

// [DR-1.0.1 #126] CARGO_JOB (40 bytes) and MISSION (150), at their own offsets.
static void cargo_job_read(const uint8_t *src, CARGO_JOB *out)
{
    out->fee = get_i32(src);
    for (size_t i = 0; i < COUNT(out->cargo_ids); i++) {
        out->cargo_ids[i] = get_i16(src + CARGO_JOB_CARGO_IDS + i * 2);
    }
    for (size_t i = 0; i < COUNT(out->amounts); i++) {
        out->amounts[i] = get_u16(src + CARGO_JOB_AMOUNTS + i * 2);
    }
    out->active = src[CARGO_JOB_ACTIVE];
    out->planet = src[0x25];
    out->port = src[0x26];
    out->unknown_27 = src[CARGO_JOB_UNKNOWN_27];
}

static void cargo_job_write(const CARGO_JOB *in, uint8_t *dst)
{
    put_i32(dst, in->fee);
    for (size_t i = 0; i < COUNT(in->cargo_ids); i++) {
        put_i16(dst + CARGO_JOB_CARGO_IDS + i * 2, in->cargo_ids[i]);
    }
    for (size_t i = 0; i < COUNT(in->amounts); i++) {
        put_u16(dst + CARGO_JOB_AMOUNTS + i * 2, in->amounts[i]);
    }
    dst[CARGO_JOB_ACTIVE] = in->active;
    dst[0x25] = in->planet;
    dst[0x26] = in->port;
    dst[CARGO_JOB_UNKNOWN_27] = in->unknown_27;
}

static void mission_read(const uint8_t *src, MISSION *out)
{
    out->reward = get_i32(src);
    memcpy(out->unknown_04, src + MISSION_UNKNOWN_04, sizeof out->unknown_04);
    out->sys_x = get_i32(src + MISSION_SYS_X);
    out->sys_y = get_i32(src + 0x18);
    memcpy(out->unknown_1c, src + MISSION_UNKNOWN_1C, sizeof out->unknown_1c);
    out->prestige = get_i16(src + MISSION_PRESTIGE);
    out->ship_type = get_i16(src + 0x5E);
    memcpy(out->unknown_60, src + MISSION_UNKNOWN_60, sizeof out->unknown_60);
    out->story = get_i16(src + MISSION_STORY);
    for (size_t i = 0; i < COUNT(out->done); i++) {
        out->done[i] = src[MISSION_DONE + i];
    }
    out->pay_planet = src[MISSION_PAY_PLANET];
    out->pay_port = src[0x8D];
    out->active = src[0x8E];
    out->flags = src[0x8F];
    out->state = src[0x90];
    out->planet = get_i8(src + 0x91);
    out->planet2 = src[0x92];
    out->port = src[0x93];
    out->port2 = src[0x94];
    out->chance = src[MISSION_CHANCE];
}

static void mission_write(const MISSION *in, uint8_t *dst)
{
    put_i32(dst, in->reward);
    memcpy(dst + MISSION_UNKNOWN_04, in->unknown_04, sizeof in->unknown_04);
    put_i32(dst + MISSION_SYS_X, in->sys_x);
    put_i32(dst + 0x18, in->sys_y);
    memcpy(dst + MISSION_UNKNOWN_1C, in->unknown_1c, sizeof in->unknown_1c);
    put_i16(dst + MISSION_PRESTIGE, in->prestige);
    put_i16(dst + 0x5E, in->ship_type);
    memcpy(dst + MISSION_UNKNOWN_60, in->unknown_60, sizeof in->unknown_60);
    put_i16(dst + MISSION_STORY, in->story);
    for (size_t i = 0; i < COUNT(in->done); i++) {
        dst[MISSION_DONE + i] = in->done[i];
    }
    dst[MISSION_PAY_PLANET] = in->pay_planet;
    dst[0x8D] = in->pay_port;
    dst[0x8E] = in->active;
    dst[0x8F] = in->flags;
    dst[0x90] = in->state;
    put_i8(dst + 0x91, in->planet);
    dst[0x92] = in->planet2;
    dst[0x93] = in->port;
    dst[0x94] = in->port2;
    dst[MISSION_CHANCE] = in->chance;
}

// [DR-1.0.1 #126] The DGROUP part (WORLD_DGROUP_SIZE bytes).
static void dgroup_read(const uint8_t *src, WorldDgroup *out)
{
    event_read(src, &out->wild_event);
    out->story_stage = get_i16(src + DGROUP_STORY_STAGE);
    out->story_arg = get_i16(src + 0x12);
    out->story_trigger = get_i16(src + 0x14);
    out->story_count = get_i16(src + 0x16);
    out->reverse_speed_max = get_i16(src + 0x18);
    out->view_last_yoffset = get_i16(src + 0x1A);
    out->enemy_sprite_top = get_i16(src + 0x1C);
    out->unknown_6b02 = get_i16(src + 0x1E);
    out->clock_steps = get_i16(src + 0x20);
    out->spawn_chance = get_i16(src + 0x22);
    out->dust_shift = get_i16(src + 0x24);
    out->effect_next = get_i16(src + 0x26);
    out->course_heading = get_u16(src + 0x28);
    out->wild_tick_count = get_u32(src + 0x2A);
    out->clock_seconds = get_i32(src + 0x2E);
    out->course_last_dist = get_i32(src + 0x32);
    out->sun_dist = get_i32(src + 0x36);
    out->enemy_dist = get_i32(src + 0x3A);
    for (size_t i = 0; i < COUNT(out->shot_dist); i++) {
        out->shot_dist[i] = get_i32(src + DGROUP_SHOT_DIST + i * 4);
    }
    for (size_t i = 0; i < COUNT(out->enemy_shot_dist); i++) {
        out->enemy_shot_dist[i] = get_i32(src + DGROUP_ENEMY_SHOT_DIST + i * 4);
    }
    out->enemy_wreck_x = get_i16(src + DGROUP_ENEMY_WRECK_X);
    out->enemy_wreck_y = get_i16(src + 0x90);
    object_read(src + DGROUP_SHIP_OBJ, &out->ship_obj);
    object_read(src + DGROUP_ENEMY_OBJ, &out->enemy_obj);
    for (size_t i = 0; i < COUNT(out->planets); i++) {
        planet_read(src + DGROUP_PLANETS + i * PLANET_SIZE, &out->planets[i]);
    }
    for (size_t i = 0; i < COUNT(out->debris); i++) {
        object_read(src + DGROUP_DEBRIS + i * SPACE_OBJECT_SIZE, &out->debris[i]);
    }
    for (size_t i = 0; i < COUNT(out->stars); i++) {
        star_read(src + DGROUP_STARS + i * SPACE_STAR_SIZE, &out->stars[i]);
    }
    for (size_t i = 0; i < COUNT(out->small_arms); i++) {
        shot_read(src + DGROUP_SMALL_ARMS + i * SMALL_ARMS_SHOT_SIZE, &out->small_arms[i]);
    }
    for (size_t i = 0; i < COUNT(out->enemy_small_arms); i++) {
        shot_read(src + DGROUP_ENEMY_SMALL_ARMS + i * SMALL_ARMS_SHOT_SIZE,
                  &out->enemy_small_arms[i]);
    }
    for (size_t i = 0; i < COUNT(out->shots); i++) {
        object_read(src + DGROUP_SHOTS + i * SPACE_OBJECT_SIZE, &out->shots[i]);
    }
    for (size_t i = 0; i < COUNT(out->effects); i++) {
        object_read(src + DGROUP_EFFECTS + i * SPACE_OBJECT_SIZE, &out->effects[i]);
    }
    for (size_t i = 0; i < COUNT(out->enemy_shots); i++) {
        object_read(src + DGROUP_ENEMY_SHOTS + i * SPACE_OBJECT_SIZE, &out->enemy_shots[i]);
    }
    memcpy(out->unknown_875e, src + DGROUP_UNKNOWN_875E, sizeof out->unknown_875e);
    for (size_t i = 0; i < COUNT(out->space_dust); i++) {
        dust_read(src + DGROUP_SPACE_DUST + i * SPACE_DUST_SIZE, &out->space_dust[i]);
    }
    for (size_t i = 0; i < COUNT(out->jam_streaks); i++) {
        streak_read(src + DGROUP_JAM_STREAKS + i * JAM_STREAK_SIZE, &out->jam_streaks[i]);
    }
    out->year = get_i16(src + DGROUP_YEAR);
    out->day = get_i16(src + 0x1F82);
    out->hour = get_i16(src + 0x1F84);
    out->minute = get_i16(src + 0x1F86);
    out->second = get_i32(src + 0x1F88);
    out->frame_count = get_u32(src + 0x1F8C);
    for (size_t i = 0; i < COUNT(out->route); i++) {
        pos_read(src + DGROUP_ROUTE + i * SPACE_POS_SIZE, &out->route[i]);
    }
    memcpy(out->destination_name, src + DGROUP_DESTINATION_NAME, sizeof out->destination_name);
    out->route_legs = src[DGROUP_ROUTE_LEGS];
    out->route_leg = src[0x201B];
    out->turn_input = get_i8(src + 0x201C);
    out->speed_input = get_i8(src + 0x201D);
    out->unknown_8b02 = src[0x201E];
    out->unknown_8b03 = src[0x201F];
    out->dock_port_button = src[0x2020];
    out->dock_port_slot = src[0x2021];
    out->week_updated = src[0x2022];
    out->travel_song = src[0x2023];
    out->nav_message = src[0x2024];
    out->sun_warning = src[0x2025];
    out->sun_detour = src[0x2026];
    out->fire_second = src[0x2027];
    out->fire_minute = src[0x2028];
    out->enemy_fire_second = src[0x2029];
    out->enemy_fire_minute = src[0x202A];
    out->air_message = src[0x202B];
    out->enemy_present = src[0x202C];
    out->planet_count = src[0x202D];
    out->debris_max = src[0x202E];
    out->course_message = src[0x202F];
    out->course_aligned = src[0x2030];
    out->combat_state = src[0x2031];
    out->gui_event_pending = src[0x2032];
    out->dock_planet = src[0x2033];
    out->autopilot = src[0x2034];
    out->jam_mode = src[0x2035];
    out->docking = src[0x2036];
    out->last_speed = src[0x2037];
    out->in_asteroid_field = src[0x2038];
    out->asteroid_hits = src[0x2039];
    out->enemy_ship_type = src[0x203A];
    out->enemy_destroyed = src[0x203B];
    out->sphere_warning = src[0x203C];
    out->day_update_forced = src[0x203D];
    out->fast_travel = src[DGROUP_FAST_TRAVEL];
}

static void dgroup_write(const WorldDgroup *in, uint8_t *dst)
{
    event_write(&in->wild_event, dst);
    put_i16(dst + DGROUP_STORY_STAGE, in->story_stage);
    put_i16(dst + 0x12, in->story_arg);
    put_i16(dst + 0x14, in->story_trigger);
    put_i16(dst + 0x16, in->story_count);
    put_i16(dst + 0x18, in->reverse_speed_max);
    put_i16(dst + 0x1A, in->view_last_yoffset);
    put_i16(dst + 0x1C, in->enemy_sprite_top);
    put_i16(dst + 0x1E, in->unknown_6b02);
    put_i16(dst + 0x20, in->clock_steps);
    put_i16(dst + 0x22, in->spawn_chance);
    put_i16(dst + 0x24, in->dust_shift);
    put_i16(dst + 0x26, in->effect_next);
    put_u16(dst + 0x28, in->course_heading);
    put_u32(dst + 0x2A, in->wild_tick_count);
    put_i32(dst + 0x2E, in->clock_seconds);
    put_i32(dst + 0x32, in->course_last_dist);
    put_i32(dst + 0x36, in->sun_dist);
    put_i32(dst + 0x3A, in->enemy_dist);
    for (size_t i = 0; i < COUNT(in->shot_dist); i++) {
        put_i32(dst + DGROUP_SHOT_DIST + i * 4, in->shot_dist[i]);
    }
    for (size_t i = 0; i < COUNT(in->enemy_shot_dist); i++) {
        put_i32(dst + DGROUP_ENEMY_SHOT_DIST + i * 4, in->enemy_shot_dist[i]);
    }
    put_i16(dst + DGROUP_ENEMY_WRECK_X, in->enemy_wreck_x);
    put_i16(dst + 0x90, in->enemy_wreck_y);
    object_write(&in->ship_obj, dst + DGROUP_SHIP_OBJ);
    object_write(&in->enemy_obj, dst + DGROUP_ENEMY_OBJ);
    for (size_t i = 0; i < COUNT(in->planets); i++) {
        planet_write(&in->planets[i], dst + DGROUP_PLANETS + i * PLANET_SIZE);
    }
    for (size_t i = 0; i < COUNT(in->debris); i++) {
        object_write(&in->debris[i], dst + DGROUP_DEBRIS + i * SPACE_OBJECT_SIZE);
    }
    for (size_t i = 0; i < COUNT(in->stars); i++) {
        star_write(&in->stars[i], dst + DGROUP_STARS + i * SPACE_STAR_SIZE);
    }
    for (size_t i = 0; i < COUNT(in->small_arms); i++) {
        shot_write(&in->small_arms[i], dst + DGROUP_SMALL_ARMS + i * SMALL_ARMS_SHOT_SIZE);
    }
    for (size_t i = 0; i < COUNT(in->enemy_small_arms); i++) {
        shot_write(&in->enemy_small_arms[i],
                   dst + DGROUP_ENEMY_SMALL_ARMS + i * SMALL_ARMS_SHOT_SIZE);
    }
    for (size_t i = 0; i < COUNT(in->shots); i++) {
        object_write(&in->shots[i], dst + DGROUP_SHOTS + i * SPACE_OBJECT_SIZE);
    }
    for (size_t i = 0; i < COUNT(in->effects); i++) {
        object_write(&in->effects[i], dst + DGROUP_EFFECTS + i * SPACE_OBJECT_SIZE);
    }
    for (size_t i = 0; i < COUNT(in->enemy_shots); i++) {
        object_write(&in->enemy_shots[i], dst + DGROUP_ENEMY_SHOTS + i * SPACE_OBJECT_SIZE);
    }
    memcpy(dst + DGROUP_UNKNOWN_875E, in->unknown_875e, sizeof in->unknown_875e);
    for (size_t i = 0; i < COUNT(in->space_dust); i++) {
        dust_write(&in->space_dust[i], dst + DGROUP_SPACE_DUST + i * SPACE_DUST_SIZE);
    }
    for (size_t i = 0; i < COUNT(in->jam_streaks); i++) {
        streak_write(&in->jam_streaks[i], dst + DGROUP_JAM_STREAKS + i * JAM_STREAK_SIZE);
    }
    put_i16(dst + DGROUP_YEAR, in->year);
    put_i16(dst + 0x1F82, in->day);
    put_i16(dst + 0x1F84, in->hour);
    put_i16(dst + 0x1F86, in->minute);
    put_i32(dst + 0x1F88, in->second);
    put_u32(dst + 0x1F8C, in->frame_count);
    for (size_t i = 0; i < COUNT(in->route); i++) {
        pos_write(&in->route[i], dst + DGROUP_ROUTE + i * SPACE_POS_SIZE);
    }
    memcpy(dst + DGROUP_DESTINATION_NAME, in->destination_name, sizeof in->destination_name);
    dst[DGROUP_ROUTE_LEGS] = in->route_legs;
    dst[0x201B] = in->route_leg;
    put_i8(dst + 0x201C, in->turn_input);
    put_i8(dst + 0x201D, in->speed_input);
    dst[0x201E] = in->unknown_8b02;
    dst[0x201F] = in->unknown_8b03;
    dst[0x2020] = in->dock_port_button;
    dst[0x2021] = in->dock_port_slot;
    dst[0x2022] = in->week_updated;
    dst[0x2023] = in->travel_song;
    dst[0x2024] = in->nav_message;
    dst[0x2025] = in->sun_warning;
    dst[0x2026] = in->sun_detour;
    dst[0x2027] = in->fire_second;
    dst[0x2028] = in->fire_minute;
    dst[0x2029] = in->enemy_fire_second;
    dst[0x202A] = in->enemy_fire_minute;
    dst[0x202B] = in->air_message;
    dst[0x202C] = in->enemy_present;
    dst[0x202D] = in->planet_count;
    dst[0x202E] = in->debris_max;
    dst[0x202F] = in->course_message;
    dst[0x2030] = in->course_aligned;
    dst[0x2031] = in->combat_state;
    dst[0x2032] = in->gui_event_pending;
    dst[0x2033] = in->dock_planet;
    dst[0x2034] = in->autopilot;
    dst[0x2035] = in->jam_mode;
    dst[0x2036] = in->docking;
    dst[0x2037] = in->last_speed;
    dst[0x2038] = in->in_asteroid_field;
    dst[0x2039] = in->asteroid_hits;
    dst[0x203A] = in->enemy_ship_type;
    dst[0x203B] = in->enemy_destroyed;
    dst[0x203C] = in->sphere_warning;
    dst[0x203D] = in->day_update_forced;
    dst[DGROUP_FAST_TRAVEL] = in->fast_travel;
}

// [DR-1.0.1 #126] The game block (SF3_GAME_SIZE bytes): the SHIPs and ITEMs through C4's codecs,
// which leave both weapons_items as they were. [DR-1.0.1 #173] The block's enemy_crew_hp words are
// the World's table's entries 0 to WORLD_GSF_ENEMY_CREW_HP - 1 (enemy_crew_hp), in the block's
// field order; its other entries are neither read nor written.
static void game_read(const uint8_t *src, SF3_GAME *out, int16_t *enemy_crew_hp)
{
    out->eta_hours = get_i16(src);
    out->eta_days = get_i16(src + 0x02);
    out->hostility_start = get_i16(src + 0x04);
    out->hostility = get_i16(src + 0x06);
    out->enemy_morale = get_i16(src + 0x08);
    out->enemy_hull = get_i16(src + 0x0A);
    for (size_t i = 0; i < COUNT(out->damage_dealt); i++) {
        out->damage_dealt[i] = get_i16(src + GAME_DAMAGE_DEALT + i * 2);
    }
    for (size_t i = 0; i < COUNT(out->damage_taken); i++) {
        out->damage_taken[i] = get_i16(src + GAME_DAMAGE_TAKEN + i * 2);
    }
    out->air_day = get_i16(src + GAME_AIR_DAY);
    out->air_year = get_i16(src + 0x1E);
    out->wages_day = get_i16(src + 0x20);
    out->wages_year = get_i16(src + 0x22);
    out->asteroid_day = get_i16(src + 0x24);
    out->asteroid_minute = get_i16(src + 0x26);
    out->asteroid_hour = get_i16(src + 0x28);
    out->encounter_day = get_i16(src + 0x2A);
    out->course_to_planet = get_i16(src + 0x2C);
    out->log_depth = get_i16(src + 0x2E);
    out->enemy_helm = get_i16(src + 0x30);
    out->enemy_bearing = get_i16(src + 0x32);
    out->travel_days = get_i16(src + 0x34);
    out->asteroid_second = get_i32(src + 0x36);
    out->asteroid_duration = get_i32(src + 0x3A);
    out->encounter_hull = get_i16(src + 0x3E);
    out->speed_frame = get_u32(src + 0x40);
    out->enemy_speed_frame = get_u32(src + 0x44);
    out->helm_frame = get_u32(src + 0x48);
    out->enemy_helm_frame = get_u32(src + 0x4C);
    out->enemy_tactic_time = get_i32(src + 0x50);
    world_ship_read(src + GAME_SHIP, &out->ship);
    for (size_t i = 0; i < COUNT(out->crew_hp); i++) {
        out->crew_hp[i] = get_i16(src + GAME_CREW_HP + i * 2);
    }
    for (size_t i = 0; i < WORLD_GSF_ENEMY_CREW_HP; i++) { // [DR-1.0.1 #173]
        enemy_crew_hp[i] = get_i16(src + GAME_ENEMY_CREW_HP + i * 2);
    }
    for (size_t i = 0; i < COUNT(out->weapons); i++) {
        world_item_read(src + GAME_WEAPONS + i * ITEM_SIZE, &out->weapons[i]);
    }
    world_ship_read(src + GAME_ENEMY, &out->enemy);
    for (size_t i = 0; i < COUNT(out->enemy_weapons); i++) {
        world_item_read(src + GAME_ENEMY_WEAPONS + i * ITEM_SIZE, &out->enemy_weapons[i]);
    }
    for (size_t i = 0; i < COUNT(out->pois); i++) {
        poi_read(src + GAME_POIS + i * MAP_POI_SIZE, &out->pois[i]);
    }
    cargo_job_read(src + GAME_CARGO_JOB, &out->cargo_job);
    mission_read(src + GAME_MISSION, &out->mission);
    for (size_t i = 0; i < COUNT(out->weapon_timers); i++) {
        out->weapon_timers[i] = src[GAME_WEAPON_TIMERS + i];
    }
    for (size_t i = 0; i < COUNT(out->enemy_weapon_timers); i++) {
        out->enemy_weapon_timers[i] = src[GAME_ENEMY_WEAPON_TIMERS + i];
    }
    out->flags = src[GAME_FLAGS];
    out->weapon_blink = src[0x1377];
    out->mission_encounter = src[0x1378];
    out->small_arms_minute = src[0x1379];
    out->small_arms_second = src[0x137A];
    out->small_arms_ready = src[0x137B];
    out->enemy_small_arms_minute = src[0x137C];
    out->enemy_small_arms_second = src[0x137D];
    out->enemy_small_arms_ready = src[0x137E];
    out->maneuver_penalty = get_i8(src + 0x137F);
    out->enemy_maneuver_penalty = src[0x1380];
    out->speed_penalty = src[0x1381];
    out->enemy_speed_penalty = src[0x1382];
    out->fire = get_i8(src + 0x1383);
    out->enemy_fire = get_i8(src + 0x1384);
    out->badly_damaged = src[0x1385];
    out->enemy_badly_damaged = src[0x1386];
    out->collision = src[0x1387];
    out->collision_debris = src[0x1388];
    out->ram_order = src[0x1389];
    out->enemy_intent = src[0x138A];
    out->rigging_hits_taken = src[0x138B];
    out->rigging_hits_dealt = src[0x138C];
    out->weapon_count = src[0x138D];
    out->enemy_weapon_count = src[0x138E];
    out->grapple_lines = src[0x138F];
    out->enemy_grapple_lines = src[0x1390];
    out->ram_aim_offset = src[0x1391];
    out->enemy_weave = src[0x1392];
    out->small_arms_on = src[0x1393];
    out->fire_arc = src[0x1394];
    out->enemy_fire_arc = src[0x1395];
    for (size_t i = 0; i < COUNT(out->hits_dealt); i++) {
        out->hits_dealt[i] = src[GAME_HITS_DEALT + i];
    }
    for (size_t i = 0; i < COUNT(out->hits_taken); i++) {
        out->hits_taken[i] = src[GAME_HITS_TAKEN + i];
    }
    out->archers = src[GAME_ARCHERS];
    out->enemy_archers = src[0x139F];
    out->enemy_tactic = src[0x13A0];
    out->enemy_type = src[0x13A1];
    out->enemy_speed = src[0x13A2];
    out->enemy_maneuver = src[0x13A3];
    out->hailed = src[0x13A4];
    out->enemy_fired = src[0x13A5];
    out->fight_started = src[0x13A6];
    out->talked_out = src[0x13A7];
    out->rumor_next = src[0x13A8];
    out->crew_attack = get_i8(src + 0x13A9);
    out->crew_damage = src[0x13AA];
    out->crew_ac = get_i8(src + 0x13AB);
    out->enemy_crew_attack = get_i8(src + 0x13AC);
    out->enemy_crew_damage = src[0x13AD];
    out->enemy_crew_ac = get_i8(src + 0x13AE);
    out->enemy_avg_level = src[GAME_ENEMY_AVG_LEVEL];
}

static void game_write(const SF3_GAME *in, const int16_t *enemy_crew_hp, uint8_t *dst)
{
    put_i16(dst, in->eta_hours);
    put_i16(dst + 0x02, in->eta_days);
    put_i16(dst + 0x04, in->hostility_start);
    put_i16(dst + 0x06, in->hostility);
    put_i16(dst + 0x08, in->enemy_morale);
    put_i16(dst + 0x0A, in->enemy_hull);
    for (size_t i = 0; i < COUNT(in->damage_dealt); i++) {
        put_i16(dst + GAME_DAMAGE_DEALT + i * 2, in->damage_dealt[i]);
    }
    for (size_t i = 0; i < COUNT(in->damage_taken); i++) {
        put_i16(dst + GAME_DAMAGE_TAKEN + i * 2, in->damage_taken[i]);
    }
    put_i16(dst + GAME_AIR_DAY, in->air_day);
    put_i16(dst + 0x1E, in->air_year);
    put_i16(dst + 0x20, in->wages_day);
    put_i16(dst + 0x22, in->wages_year);
    put_i16(dst + 0x24, in->asteroid_day);
    put_i16(dst + 0x26, in->asteroid_minute);
    put_i16(dst + 0x28, in->asteroid_hour);
    put_i16(dst + 0x2A, in->encounter_day);
    put_i16(dst + 0x2C, in->course_to_planet);
    put_i16(dst + 0x2E, in->log_depth);
    put_i16(dst + 0x30, in->enemy_helm);
    put_i16(dst + 0x32, in->enemy_bearing);
    put_i16(dst + 0x34, in->travel_days);
    put_i32(dst + 0x36, in->asteroid_second);
    put_i32(dst + 0x3A, in->asteroid_duration);
    put_i16(dst + 0x3E, in->encounter_hull);
    put_u32(dst + 0x40, in->speed_frame);
    put_u32(dst + 0x44, in->enemy_speed_frame);
    put_u32(dst + 0x48, in->helm_frame);
    put_u32(dst + 0x4C, in->enemy_helm_frame);
    put_i32(dst + 0x50, in->enemy_tactic_time);
    world_ship_write(&in->ship, dst + GAME_SHIP);
    for (size_t i = 0; i < COUNT(in->crew_hp); i++) {
        put_i16(dst + GAME_CREW_HP + i * 2, in->crew_hp[i]);
    }
    for (size_t i = 0; i < WORLD_GSF_ENEMY_CREW_HP; i++) { // [DR-1.0.1 #173]
        put_i16(dst + GAME_ENEMY_CREW_HP + i * 2, enemy_crew_hp[i]);
    }
    for (size_t i = 0; i < COUNT(in->weapons); i++) {
        world_item_write(&in->weapons[i], dst + GAME_WEAPONS + i * ITEM_SIZE);
    }
    world_ship_write(&in->enemy, dst + GAME_ENEMY);
    for (size_t i = 0; i < COUNT(in->enemy_weapons); i++) {
        world_item_write(&in->enemy_weapons[i], dst + GAME_ENEMY_WEAPONS + i * ITEM_SIZE);
    }
    for (size_t i = 0; i < COUNT(in->pois); i++) {
        poi_write(&in->pois[i], dst + GAME_POIS + i * MAP_POI_SIZE);
    }
    cargo_job_write(&in->cargo_job, dst + GAME_CARGO_JOB);
    mission_write(&in->mission, dst + GAME_MISSION);
    for (size_t i = 0; i < COUNT(in->weapon_timers); i++) {
        dst[GAME_WEAPON_TIMERS + i] = in->weapon_timers[i];
    }
    for (size_t i = 0; i < COUNT(in->enemy_weapon_timers); i++) {
        dst[GAME_ENEMY_WEAPON_TIMERS + i] = in->enemy_weapon_timers[i];
    }
    dst[GAME_FLAGS] = in->flags;
    dst[0x1377] = in->weapon_blink;
    dst[0x1378] = in->mission_encounter;
    dst[0x1379] = in->small_arms_minute;
    dst[0x137A] = in->small_arms_second;
    dst[0x137B] = in->small_arms_ready;
    dst[0x137C] = in->enemy_small_arms_minute;
    dst[0x137D] = in->enemy_small_arms_second;
    dst[0x137E] = in->enemy_small_arms_ready;
    put_i8(dst + 0x137F, in->maneuver_penalty);
    dst[0x1380] = in->enemy_maneuver_penalty;
    dst[0x1381] = in->speed_penalty;
    dst[0x1382] = in->enemy_speed_penalty;
    put_i8(dst + 0x1383, in->fire);
    put_i8(dst + 0x1384, in->enemy_fire);
    dst[0x1385] = in->badly_damaged;
    dst[0x1386] = in->enemy_badly_damaged;
    dst[0x1387] = in->collision;
    dst[0x1388] = in->collision_debris;
    dst[0x1389] = in->ram_order;
    dst[0x138A] = in->enemy_intent;
    dst[0x138B] = in->rigging_hits_taken;
    dst[0x138C] = in->rigging_hits_dealt;
    dst[0x138D] = in->weapon_count;
    dst[0x138E] = in->enemy_weapon_count;
    dst[0x138F] = in->grapple_lines;
    dst[0x1390] = in->enemy_grapple_lines;
    dst[0x1391] = in->ram_aim_offset;
    dst[0x1392] = in->enemy_weave;
    dst[0x1393] = in->small_arms_on;
    dst[0x1394] = in->fire_arc;
    dst[0x1395] = in->enemy_fire_arc;
    for (size_t i = 0; i < COUNT(in->hits_dealt); i++) {
        dst[GAME_HITS_DEALT + i] = in->hits_dealt[i];
    }
    for (size_t i = 0; i < COUNT(in->hits_taken); i++) {
        dst[GAME_HITS_TAKEN + i] = in->hits_taken[i];
    }
    dst[GAME_ARCHERS] = in->archers;
    dst[0x139F] = in->enemy_archers;
    dst[0x13A0] = in->enemy_tactic;
    dst[0x13A1] = in->enemy_type;
    dst[0x13A2] = in->enemy_speed;
    dst[0x13A3] = in->enemy_maneuver;
    dst[0x13A4] = in->hailed;
    dst[0x13A5] = in->enemy_fired;
    dst[0x13A6] = in->fight_started;
    dst[0x13A7] = in->talked_out;
    dst[0x13A8] = in->rumor_next;
    put_i8(dst + 0x13A9, in->crew_attack);
    dst[0x13AA] = in->crew_damage;
    put_i8(dst + 0x13AB, in->crew_ac);
    put_i8(dst + 0x13AC, in->enemy_crew_attack);
    dst[0x13AD] = in->enemy_crew_damage;
    put_i8(dst + 0x13AE, in->enemy_crew_ac);
    dst[GAME_ENEMY_AVG_LEVEL] = in->enemy_avg_level;
}

// [DR-1.0.1 #126] The enemy crew part (WORLD_ENEMY_CREW_SIZE bytes).
static void enemy_crew_read(const uint8_t *src, WorldEnemyCrew *out)
{
    memcpy(out->enemy_save_part, src, sizeof out->enemy_save_part);
    out->enemy_crew_alive = get_i16(src + ENEMY_CREW_ENEMY_CREW_ALIVE);
    out->enemy_crew_count = get_i16(src + 0x06);
    out->enemy_gunners = get_i16(src + 0x08);
    out->enemy_spare_crew = get_i16(src + 0x0A);
    out->enemy_sailing_crew = get_i16(src + 0x0C);
    out->enemy_treasure_level = src[0x0E];
    out->enemy_level = src[0x0F];
    out->enemy_gold = get_i32(src + 0x10);
    memcpy(out->unknown_6ad2, src + ENEMY_CREW_UNKNOWN_6AD2, sizeof out->unknown_6ad2);
    out->enemy_market = src[ENEMY_CREW_ENEMY_MARKET];
    out->unknown_6ad7 = src[ENEMY_CREW_UNKNOWN_6AD7];
}

static void enemy_crew_write(const WorldEnemyCrew *in, uint8_t *dst)
{
    memcpy(dst, in->enemy_save_part, sizeof in->enemy_save_part);
    put_i16(dst + ENEMY_CREW_ENEMY_CREW_ALIVE, in->enemy_crew_alive);
    put_i16(dst + 0x06, in->enemy_crew_count);
    put_i16(dst + 0x08, in->enemy_gunners);
    put_i16(dst + 0x0A, in->enemy_spare_crew);
    put_i16(dst + 0x0C, in->enemy_sailing_crew);
    dst[0x0E] = in->enemy_treasure_level;
    dst[0x0F] = in->enemy_level;
    put_i32(dst + 0x10, in->enemy_gold);
    memcpy(dst + ENEMY_CREW_UNKNOWN_6AD2, in->unknown_6ad2, sizeof in->unknown_6ad2);
    dst[ENEMY_CREW_ENEMY_MARKET] = in->enemy_market;
    dst[ENEMY_CREW_UNKNOWN_6AD7] = in->unknown_6ad7;
}

// [DR-1.0.1 #126] The .GSF: the five parts at their offsets; owners never touched. [DR-1.0.1 #173]
// The enemy crew table's entries 0-119 with the game block; entries 120-143 never touched.
void world_gsf_read(const uint8_t *src, World *out)
{
    dgroup_read(src, &out->dgroup);
    game_read(src + WORLD_GAME, &out->game, out->enemy_crew_hp);
    point_read(src + WORLD_HEADING_DOT, &out->heading_dot);
    out->nav_blink_tick = get_u32(src + WORLD_NAV_BLINK_TICK);
    enemy_crew_read(src + WORLD_ENEMY_CREW, &out->enemy_crew);
}

void world_gsf_write(const World *in, uint8_t *dst)
{
    dgroup_write(&in->dgroup, dst);
    game_write(&in->game, in->enemy_crew_hp, dst + WORLD_GAME);
    point_write(&in->heading_dot, dst + WORLD_HEADING_DOT);
    put_u32(dst + WORLD_NAV_BLINK_TICK, in->nav_blink_tick);
    enemy_crew_write(&in->enemy_crew, dst + WORLD_ENEMY_CREW);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
