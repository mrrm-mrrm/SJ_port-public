// [DR-1.0.1 #95] world.records (TA-1.0.1.4 §4.2, AD-3, AD-10, §8; coding plan CP_95 §4): the record
// types and codecs of game/world. Per type, a field table in the decoder's layout order (SJ_decomp
// tools/fmt db.py, save.py, loc.py, small.py) names each leaf with its kind, its record offset and
// its port member (offsetof, sizeof, and its C type through _Generic). Three suites:
// records_table checks the tables against <TYPE>_SIZE and AD-3's widths and order; records_model
// runs the codecs over bytes made and decoded by the test's own little-endian model (never by
// world.c); records_dump compares every record of the files in T-1.1's dump (tools/fmt_records.py,
// fixture fmt_records under FMT_RECORDS_OUT) row for row and round-trips its bytes, read whole from
// SJPORT_GAME_DIR; without that variable its cases skip. Records sit in malloc'ed blocks of exactly
// their size (an overrun is an ASan report); each read runs over a struct prefilled with 5Ah and
// again with A5h, each write into a buffer prefilled with the complement of the bytes expected.
// [DR-1.0.1 #126] C5 (TA-1.0.1.5 §4.2, §8, AD-3; coding plan CP_126 §4, D-7): SF3's records, the
// World's parts and the World join the tables (save.py's layout; two more kinds, L and a nested
// rec), so every suite runs over the .GSF too; records_model adds the World's arrays, owners and
// world_reset; records_dump reads the sandbox's S1-S7.GSF through the dump's .GSF rows.
// [DR-1.0.1 #173] The enemy crew table is World's (TA-1.0.1.5 §4.2, §8, AD-12; coding plan CP_173
// §4 W-1 to W-6, D-10): T_GAME's enemy_crew_hp row is a beside row on its entries 0-119, TAB-5
// checks the table, ECT-1 and ECT-2 its read and write, WRS-1 and LOOP-2 its reset and last entry.
// [DR-1.0.1 #265] C9 (TA-1.0.1.9 §4.2, §8, AD-3; coding plan CP_265 §4, D-10): INV_HEADER, INV_ITEM
// and PAL_CYCLE join the tables (loc.py's INV_HEADER and INV_ITEM, oml.py's CYL_FIELDS), so
// records_table and records_model run over them; records_dump reads the sandbox's ART\*.INV (one
// structure: the header, then each line) and ART\*.CYL, and DMP-8 pins the values a wrong codec
// would miss.
// [DR-1.0.1 #274] SHIP_SLOT's codec, exported for SHIPW.SWD's record (TA-1.0.1 §4.7; coding plan
// CP_274 D-12, §4 "world.records"): SLT-1 runs the model's checks on T_SLOT_CODEC (T_SLOT's fields
// with world_ship_slot_read and world_ship_slot_write) and compares world_ship_read's slots 0 and 9
// with the slot codec's reads at D6h and 154h.
// [DR-1.0.1 #300] C10 (TA-1.0.1.10 §4.2, §8; coding plan CP_300 §4, D-8, D-10): OML_LEVEL_HEADER,
// OML_CELL, OML_DANIM, OML_DRESSING and IPC_POS join the tables (oml.py's level, DANIM_FIELDS and
// DRESSING_FIELDS, loc.py's IPC_POS), so records_table and records_model run over them;
// records_dump reads the sandbox's ART\DNG*.OML (one record per filled slot of the 256-entry table,
// numbered by the slot: the header, then each cell, danim and dressing, rebuilt from the four
// codecs) and ART\S*C*.IPC, and DMP-8 pins the values a wrong codec or walk would miss.

// getenv and fopen are the C library's; MSVC's CRT asks for their _s forms, which are not portable
// C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "game/world/world.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#ifndef FMT_RECORDS_OUT
#error "FMT_RECORDS_OUT names tools.fmt_records_dump's folder (tests/CMakeLists.txt)"
#endif

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

// ------------------------------------------------------------------------------ the field tables

// A leaf's kind: the decoder's letter ("B" U8, "b" I8, "H" U16, "h" I16, "l" I32, "P" PTR, raw
// HEX, "s" STR, dice DICE) or an array of element records (SUB). [DR-1.0.1 #126] "L" U32, and one
// nested record (REC: save.py's "rec", rows <name>.<f>).
typedef enum Kind {
    K_U8,
    K_I8,
    K_U16,
    K_I16,
    K_I32,
    K_PTR,
    K_HEX,
    K_STR,
    K_DICE,
    K_SUB,
    K_U32,
    K_REC
} Kind;

// A member's C type (of its element for an array). char and int8_t are distinct types, but MSVC
// 19.29 refuses both in one _Generic (C7700: it takes char and signed char for compatible), so
// there a char member selects int8_t's association and a string reads as T_I8; clang-cl
// (clang-cl-asan-ubsan) tells them apart (CP_95 R-4).
typedef enum CType { T_OTHER, T_U8, T_I8, T_U16, T_I16, T_I32, T_U32, T_CHAR, T_DICE } CType;

#if defined(_MSC_VER) && !defined(__clang__)
#define CHAR_ASSOCIATION
#define T_STRING T_I8
#else
#define CHAR_ASSOCIATION char : T_CHAR,
#define T_STRING T_CHAR
#endif

#define CTYPE(e)                                                                                   \
    _Generic((e),                                                                                  \
        uint8_t: T_U8,                                                                             \
        int8_t: T_I8,                                                                              \
        uint16_t: T_U16,                                                                           \
        int16_t: T_I16,                                                                            \
        int32_t: T_I32,                                                                            \
        uint32_t: T_U32,                                                                           \
        CHAR_ASSOCIATION DICE: T_DICE,                                                             \
        default: T_OTHER)

typedef struct Table Table;

// One decoder field: its name (the dump's path part), kind, count (0 a scalar; n elements, or n
// bytes for HEX and STR), the port member's offset, size and C type, the record offset, and for SUB
// the element table ([DR-1.0.1 #126] for REC the nested record's). [DR-1.0.1 #173] beside: the
// member lies in World past the game block, its offset counted from the game block's start inside
// World (T_GAME's enemy_crew_hp row: CP_173 D-10); such a row is valid only while T_GAME is walked
// inside T_WORLD.
typedef struct Field {
    const char *name;
    Kind kind;
    int count;
    size_t member;
    size_t msize;
    CType ctype;
    int rec;
    const Table *sub;
    bool beside;
} Field;

// A record type: its fields, sizeof the port type, its record size, its leaf rows, and for the nine
// record types of TA-1.0.1.4 §4.2 its codec pair.
struct Table {
    const char *name;
    const Field *fields;
    int nfields;
    size_t struct_size;
    int rec_size;
    int rows;
    void (*read)(const uint8_t *src, void *out);
    void (*write)(const void *in, uint8_t *dst);
};

#define FS(nm, T, m, k, r)                                                                         \
    {nm, k, 0, offsetof(T, m), sizeof(((T *)0)->m), CTYPE(((T *)0)->m), r, NULL, false}
#define FA(nm, T, m, k, n, r)                                                                      \
    {nm, k, n, offsetof(T, m), sizeof(((T *)0)->m), CTYPE(((T *)0)->m[0]), r, NULL, false}
#define FT(nm, T, m, tab, n, r)                                                                    \
    {nm, K_SUB, n, offsetof(T, m), sizeof(((T *)0)->m), CTYPE(((T *)0)->m[0]), r, &tab, false}
// [DR-1.0.1 #126] A nested record member.
#define FR(nm, T, m, tab, r)                                                                       \
    {nm, K_REC, 0, offsetof(T, m), sizeof(((T *)0)->m), CTYPE(((T *)0)->m), r, &tab, false}
#define S1(T, m, k, r) FS(#m, T, m, k, r)
#define SA(T, m, k, n, r) FA(#m, T, m, k, n, r)
#define ST(T, m, tab, n, r) FT(#m, T, m, tab, n, r)
#define SR(T, m, tab, r) FR(#m, T, m, tab, r)
// [DR-1.0.1 #173] T_GAME's enemy_crew_hp row (CP_173 D-10): the dump's game.enemy_crew_hp[i],
// record offset 02E2h, 120 int16s, are World.enemy_crew_hp's entries 0-119, given relative to the
// game block's start inside World; its size the 120 entries'.
#define GAME_ENEMY_CREW_HP_ROW                                                                     \
    {"enemy_crew_hp",                                                                              \
     K_I16,                                                                                        \
     WORLD_GSF_ENEMY_CREW_HP,                                                                      \
     offsetof(World, enemy_crew_hp) - offsetof(World, game),                                       \
     WORLD_GSF_ENEMY_CREW_HP * sizeof(int16_t),                                                    \
     CTYPE(((World *)0)->enemy_crew_hp[0]),                                                        \
     0x02E2,                                                                                       \
     NULL,                                                                                         \
     true}
#define TABLE(nm, f, T, size, rows, rd, wr) {nm, f, (int)COUNT(f), sizeof(T), size, rows, rd, wr}

#define CODEC(name, T)                                                                             \
    static void rd_##name(const uint8_t *src, void *out) { world_##name##_read(src, (T *)out); }   \
    static void wr_##name(const void *in, uint8_t *dst)                                            \
    {                                                                                              \
        world_##name##_write((const T *)in, dst);                                                  \
    }
CODEC(item, ITEM)
CODEC(character, CHARACTER)
CODEC(party, PARTY)
CODEC(ship, SHIP)
CODEC(cargo, CARGO)
CODEC(rol, ROL)
CODEC(prt, PRT)
CODEC(ship_offset, SHIP_OFFSET)
CODEC(prefs, PREFS)
// [DR-1.0.1 #126]
CODEC(gsf, World)
// [DR-1.0.1 #265]
CODEC(inv_header, INV_HEADER)
CODEC(inv_item, INV_ITEM)
CODEC(pal_cycle, PAL_CYCLE)
// [DR-1.0.1 #274] SHIP_SLOT's (CP_274 D-12).
CODEC(ship_slot, SHIP_SLOT)
// [DR-1.0.1 #300] C10's five (CP_300 D-8).
CODEC(oml_level_header, OML_LEVEL_HEADER)
CODEC(oml_cell, OML_CELL)
CODEC(oml_danim, OML_DANIM)
CODEC(oml_dressing, OML_DRESSING)
CODEC(ipc_pos, IPC_POS)

// db.py EFFECT: core.h's unknown_0[2] is the decoder's unknown_0, unknown_1.
static const Field F_EFFECT[] = {
    FS("unknown_0", ITEM_EFFECT, unknown_0[0], K_U8, 0),
    FS("unknown_1", ITEM_EFFECT, unknown_0[1], K_U8, 1),
    S1(ITEM_EFFECT, effect, K_U8, 2),
    S1(ITEM_EFFECT, flags, K_U8, 3),
};
static const Table T_EFFECT = TABLE("ITEM_EFFECT", F_EFFECT, ITEM_EFFECT, 4, 4, NULL, NULL);

// db.py ITEM.
static const Field F_ITEM[] = {
    ST(ITEM, effects, T_EFFECT, 5, 0x00),
    S1(ITEM, damage_sm, K_DICE, 0x14),
    S1(ITEM, pad_17, K_U8, 0x17),
    S1(ITEM, damage_l, K_DICE, 0x18),
    S1(ITEM, pad_1b, K_U8, 0x1B),
    SA(ITEM, range, K_I16, 3, 0x1C),
    S1(ITEM, xp_value, K_U16, 0x22),
    S1(ITEM, weight, K_U16, 0x24),
    S1(ITEM, flags, K_U16, 0x26),
    S1(ITEM, id, K_I16, 0x28),
    S1(ITEM, unknown_2a, K_U16, 0x2A),
    S1(ITEM, race_mask, K_U16, 0x2C),
    S1(ITEM, alignment_mask, K_U16, 0x2E),
    S1(ITEM, class_mask, K_U16, 0x30),
    S1(ITEM, slayer_mask, K_U16, 0x32),
    S1(ITEM, price, K_I32, 0x34),
    S1(ITEM, ship_hit, K_I8, 0x38),
    S1(ITEM, attacks, K_U8, 0x39),
    S1(ITEM, reload, K_U8, 0x3A),
    S1(ITEM, fired_sec, K_I8, 0x3B),
    S1(ITEM, fired_min, K_I8, 0x3C),
    SA(ITEM, unknown_3d, K_HEX, 2, 0x3D),
    S1(ITEM, unknown_3f, K_U8, 0x3F),
    S1(ITEM, charges, K_U8, 0x40),
    S1(ITEM, quantity, K_I8, 0x41),
    S1(ITEM, type, K_U8, 0x42),
    S1(ITEM, traits, K_U8, 0x43),
    S1(ITEM, use, K_U8, 0x44),
    S1(ITEM, ac_base, K_I8, 0x45),
    S1(ITEM, ac_magic, K_I8, 0x46),
    S1(ITEM, durability, K_U8, 0x47),
    S1(ITEM, hit_bonus, K_U8, 0x48),
    S1(ITEM, slayer_bonus, K_U8, 0x49),
    SA(ITEM, name, K_STR, 31, 0x4A),
    SA(ITEM, generic_name, K_STR, 31, 0x69),
};
static const Table T_ITEM = TABLE("ITEM", F_ITEM, ITEM, ITEM_SIZE, 60, rd_item, wr_item);

// db.py CONDITION, ATTACK, CHARACTER.
static const Field F_CONDITION[] = {
    S1(CONDITION, code, K_U8, 0),
    S1(CONDITION, duration, K_U8, 1),
};
static const Table T_CONDITION = TABLE("CONDITION", F_CONDITION, CONDITION, 2, 2, NULL, NULL);

static const Field F_ATTACK[] = {
    S1(ATTACK, damage, K_DICE, 0x0), S1(ATTACK, pad_3, K_U8, 0x3),
    S1(ATTACK, flags_a, K_U16, 0x4), S1(ATTACK, flags_b, K_U16, 0x6),
    S1(ATTACK, flags_c, K_U16, 0x8), SA(ATTACK, unknown_a, K_HEX, 2, 0xA),
    S1(ATTACK, chance, K_U8, 0xC),   S1(ATTACK, unknown_d, K_U8, 0xD),
};
static const Table T_ATTACK = TABLE("ATTACK", F_ATTACK, ATTACK, 14, 10, NULL, NULL);

static const Field F_CHARACTER[] = {
    S1(CHARACTER, id, K_I16, 0x00),
    S1(CHARACTER, fixed_hp, K_I16, 0x02),
    S1(CHARACTER, creature_bits, K_U16, 0x04),
    S1(CHARACTER, foe_bits, K_U16, 0x06),
    S1(CHARACTER, hp, K_I16, 0x08),
    S1(CHARACTER, hp_max, K_I16, 0x0A),
    S1(CHARACTER, hp_copy, K_I16, 0x0C),
    SA(CHARACTER, unknown_0e, K_HEX, 2, 0x0E),
    S1(CHARACTER, identify_used, K_I16, 0x10),
    SA(CHARACTER, unknown_12, K_HEX, 12, 0x12),
    S1(CHARACTER, xp, K_I32, 0x1E),
    SA(CHARACTER, unknown_22, K_HEX, 24, 0x22),
    S1(CHARACTER, xp_copy, K_I32, 0x3A),
    SA(CHARACTER, unknown_3e, K_HEX, 24, 0x3E),
    S1(CHARACTER, gold, K_I32, 0x56),
    S1(CHARACTER, xp_value, K_I32, 0x5A),
    S1(CHARACTER, immunity, K_U16, 0x5E),
    S1(CHARACTER, resistance, K_U16, 0x60),
    SA(CHARACTER, item_ids, K_I16, 16, 0x62),
    S1(CHARACTER, thac0, K_I16, 0x82),
    ST(CHARACTER, conditions, T_CONDITION, 10, 0x84),
    S1(CHARACTER, hit_dice, K_DICE, 0x98),
    S1(CHARACTER, pad_9b, K_U8, 0x9B),
    ST(CHARACTER, attacks, T_ATTACK, 3, 0x9C),
    SA(CHARACTER, unknown_c6, K_HEX, 98, 0xC6),
    S1(CHARACTER, next, K_PTR, 0x128),
    SA(CHARACTER, name, K_STR, 26, 0x12C),
    S1(CHARACTER, race, K_U8, 0x146),
    S1(CHARACTER, gender, K_U8, 0x147),
    SA(CHARACTER, abilities, K_U8, 6, 0x148),
    SA(CHARACTER, unknown_14e, K_HEX, 2, 0x14E),
    SA(CHARACTER, abilities2, K_U8, 6, 0x150),
    SA(CHARACTER, unknown_156, K_HEX, 2, 0x156),
    SA(CHARACTER, abilities3, K_U8, 6, 0x158),
    SA(CHARACTER, unknown_15e, K_HEX, 2, 0x15E),
    S1(CHARACTER, class_bits, K_U8, 0x160),
    SA(CHARACTER, unknown_161, K_HEX, 6, 0x161),
    S1(CHARACTER, alignment, K_U8, 0x167),
    S1(CHARACTER, unknown_168, K_U8, 0x168),
    S1(CHARACTER, move_mode, K_U8, 0x169),
    SA(CHARACTER, unknown_16a, K_HEX, 2, 0x16A),
    S1(CHARACTER, move, K_U8, 0x16C),
    S1(CHARACTER, move_alt, K_U8, 0x16D),
    SA(CHARACTER, unknown_16e, K_HEX, 2, 0x16E),
    S1(CHARACTER, small, K_U8, 0x170),
    S1(CHARACTER, ac_bonus, K_I8, 0x171),
    S1(CHARACTER, unknown_172, K_U8, 0x172),
    S1(CHARACTER, prestige, K_I8, 0x173),
    SA(CHARACTER, unknown_174, K_HEX, 5, 0x174),
    S1(CHARACTER, magic_resistance, K_U8, 0x179),
    S1(CHARACTER, hit_plus_needed, K_U8, 0x17A),
    SA(CHARACTER, save_bonus, K_U8, 5, 0x17B),
    S1(CHARACTER, level, K_U8, 0x180),
    SA(CHARACTER, unknown_181, K_HEX, 7, 0x181),
    S1(CHARACTER, spell_lock, K_U8, 0x188),
    SA(CHARACTER, mage_memorized, K_U8, 69, 0x189),
    SA(CHARACTER, cleric_memorized, K_U8, 37, 0x1CE),
    SA(CHARACTER, mage_spellbook, K_HEX, 9, 0x1F3),
    SA(CHARACTER, cleric_spells, K_HEX, 9, 0x1FC),
    S1(CHARACTER, ai, K_U8, 0x205),
    S1(CHARACTER, attack_count, K_U8, 0x206),
    S1(CHARACTER, icon, K_U8, 0x207),
    S1(CHARACTER, unknown_208, K_U8, 0x208),
    SA(CHARACTER, exc_str, K_U8, 3, 0x209),
};
static const Table T_CHARACTER =
    TABLE("CHARACTER", F_CHARACTER, CHARACTER, CHARACTER_SIZE, 254, rd_character, wr_character);

// db.py PARTY_HEADER_FIELDS, the 10 records, PARTY_TRAILER_FIELDS: the dump's header.<f>,
// records[<i>].<f> (crew[i]), trailer.<f>.
static const Field F_PARTY[] = {
    FS("header.unknown_00", PARTY, unknown_00, K_I16, 0x00),
    FS("header.officers_alive", PARTY, officers_alive, K_I16, 0x02),
    FS("header.crew_alive", PARTY, crew_alive, K_I16, 0x04),
    FS("header.gunners_needed", PARTY, gunners_needed, K_I16, 0x06),
    FS("header.gunners", PARTY, gunners, K_I16, 0x08),
    FS("header.spare_crew", PARTY, spare_crew, K_I16, 0x0A),
    FS("header.sailing_crew", PARTY, sailing_crew, K_I16, 0x0C),
    FS("header.encounter_crew", PARTY, encounter_crew, K_I16, 0x0E),
    FS("header.sailor_count", PARTY, sailor_count, K_I16, 0x10),
    FS("header.unknown_12", PARTY, unknown_12, K_I32, 0x12),
    FS("header.sailor_chain", PARTY, sailor_chain, K_PTR, 0x16),
    FS("header.unknown_1a", PARTY, unknown_1a, K_I32, 0x1A),
    FT("records", PARTY, crew, T_CHARACTER, 10, 0x1E),
    FA("trailer.position_level", PARTY, position_level, K_U8, 6, 0x1496),
    FA("trailer.position_thac0", PARTY, position_thac0, K_U8, 6, 0x149C),
    FA("trailer.crew_positions", PARTY, crew_positions, K_U8, 6, 0x14A2),
    FS("trailer.avg_level", PARTY, avg_level, K_U8, 0x14A8),
    FS("trailer.unknown_14a9", PARTY, unknown_14a9, K_U8, 0x14A9),
};
static const Table T_PARTY = TABLE("PARTY", F_PARTY, PARTY, PARTY_SIZE, 2572, rd_party, wr_party);

// db.py SLOT, SHIP.
static const Field F_SLOT[] = {
    S1(SHIP_SLOT, item, K_I16, 0x0),     S1(SHIP_SLOT, lob, K_I16, 0x2),
    S1(SHIP_SLOT, x, K_I16, 0x4),        S1(SHIP_SLOT, y, K_I16, 0x6),
    S1(SHIP_SLOT, crew, K_I16, 0x8),     S1(SHIP_SLOT, group, K_U8, 0xA),
    S1(SHIP_SLOT, unknown_b, K_U8, 0xB), S1(SHIP_SLOT, mode, K_U8, 0xC),
    S1(SHIP_SLOT, unknown_d, K_U8, 0xD),
};
static const Table T_SLOT = TABLE("SHIP_SLOT", F_SLOT, SHIP_SLOT, 14, 9, NULL, NULL);
// [DR-1.0.1 #274] The same fields through the exported codec (CP_274 D-12).
static const Table T_SLOT_CODEC =
    TABLE("SHIP_SLOT", F_SLOT, SHIP_SLOT, SHIP_SLOT_SIZE, 9, rd_ship_slot, wr_ship_slot);

static const Field F_SHIP[] = {
    S1(SHIP, tonnage, K_I16, 0x00),
    S1(SHIP, length, K_I16, 0x02),
    S1(SHIP, width, K_I16, 0x04),
    S1(SHIP, air, K_I16, 0x06),
    S1(SHIP, cargo_capacity, K_I16, 0x08),
    S1(SHIP, cargo_load, K_I16, 0x0A),
    SA(SHIP, unknown_0c, K_HEX, 198, 0x0C),
    S1(SHIP, hull, K_I16, 0xD2),
    S1(SHIP, hull_max, K_I16, 0xD4),
    ST(SHIP, slots, T_SLOT, 10, 0xD6),
    SA(SHIP, unknown_162, K_HEX, 2, 0x162),
    S1(SHIP, maneuver_base, K_U8, 0x164),
    SA(SHIP, unknown_165, K_HEX, 3, 0x165),
    S1(SHIP, party, K_PTR, 0x168),
    S1(SHIP, weapons, K_PTR, 0x16C),
    SA(SHIP, name, K_STR, 31, 0x170),
    S1(SHIP, type, K_U8, 0x18F),
    S1(SHIP, crew_min, K_U8, 0x190),
    S1(SHIP, crew_max, K_U8, 0x191),
    S1(SHIP, crew, K_U8, 0x192),
    S1(SHIP, air_quality, K_U8, 0x193),
    S1(SHIP, maneuver, K_U8, 0x194),
    S1(SHIP, speed, K_U8, 0x195),
    S1(SHIP, unknown_196, K_U8, 0x196),
    S1(SHIP, landing, K_U8, 0x197),
    S1(SHIP, ram_type, K_U8, 0x198),
    S1(SHIP, options, K_U8, 0x199),
    S1(SHIP, gunnery, K_U8, 0x19A),
    S1(SHIP, hull_material, K_U8, 0x19B),
    S1(SHIP, helm, K_U8, 0x19C),
    S1(SHIP, picture, K_U8, 0x19D),
};
static const Table T_SHIP = TABLE("SHIP", F_SHIP, SHIP, SHIP_SIZE, 120, rd_ship, wr_ship);

// db.py CARGO.
static const Field F_CARGO[] = {
    S1(CARGO, id, K_I16, 0x00),
    S1(CARGO, item, K_I16, 0x02),
    S1(CARGO, quantity, K_U16, 0x04),
    S1(CARGO, amount, K_U16, 0x06),
    S1(CARGO, price, K_I32, 0x08),
    SA(CARGO, port_percent, K_I16, 6, 0x0C),
    SA(CARGO, unknown_18, K_HEX, 6, 0x18),
    SA(CARGO, name, K_STR, 31, 0x1E),
    SA(CARGO, container, K_STR, 31, 0x3D),
    S1(CARGO, kind, K_U8, 0x5C),
};
static const Table T_CARGO = TABLE("CARGO", F_CARGO, CARGO, CARGO_SIZE, 15, rd_cargo, wr_cargo);

// save.py ROL.
static const Field F_ROL[] = {
    S1(ROL, marque, K_U8, 0x00),        SA(ROL, base, K_U8, 5, 0x01),
    S1(ROL, cargo_jobs, K_U8, 0x06),    S1(ROL, rumors, K_U8, 0x07),
    S1(ROL, sailors, K_U8, 0x08),       S1(ROL, officers, K_U8, 0x09),
    S1(ROL, jobs, K_U8, 0x0A),          S1(ROL, loan_months, K_U8, 0x0B),
    S1(ROL, month_year, K_I16, 0x0C),   S1(ROL, month_day, K_I16, 0x0E),
    S1(ROL, week_year, K_I16, 0x10),    S1(ROL, week_day, K_I16, 0x12),
    S1(ROL, moorage_tax, K_I16, 0x14),  S1(ROL, air_tax, K_I16, 0x16),
    S1(ROL, cargo_tax, K_I16, 0x18),    S1(ROL, taxes_owed, K_I32, 0x1A),
    S1(ROL, loan, K_I32, 0x1E),         S1(ROL, deposit, K_I32, 0x22),
    S1(ROL, sailor_dice, K_DICE, 0x26), S1(ROL, unknown_29, K_U8, 0x29),
};
static const Table T_ROL = TABLE("ROL", F_ROL, ROL, ROL_SIZE, 26, rd_rol, wr_rol);

// loc.py PRT_BUTTON, PRT.
static const Field F_BUTTON[] = {
    S1(PRT_BUTTON, button, K_I16, 0),
    S1(PRT_BUTTON, action, K_I16, 2),
    S1(PRT_BUTTON, number, K_I16, 4),
};
static const Table T_BUTTON = TABLE("PRT_BUTTON", F_BUTTON, PRT_BUTTON, 6, 3, NULL, NULL);

static const Field F_PRT[] = {
    S1(PRT, port, K_I16, 0x00),
    SA(PRT, name, K_STR, 50, 0x02),
    SA(PRT, unused_34, K_HEX, 40, 0x34),
    ST(PRT, buttons, T_BUTTON, 10, 0x5C),
};
static const Table T_PRT = TABLE("PRT", F_PRT, PRT, PRT_SIZE, 33, rd_prt, wr_prt);

// small.py's OFFSET.DAT grouping: bearing b of a record is the dump's [b][0] (dx), [b][1] (dy), so
// the two entries render as "[0]" and "[1]" under the prefix "[b]".
static const Field F_SHIP_OFFSET[] = {
    FS("[0]", SHIP_OFFSET, dx, K_I8, 0),
    FS("[1]", SHIP_OFFSET, dy, K_I8, 1),
};
static const Table T_SHIP_OFFSET = TABLE("SHIP_OFFSET", F_SHIP_OFFSET, SHIP_OFFSET,
                                         SHIP_OFFSET_SIZE, 2, rd_ship_offset, wr_ship_offset);

// small.py PREFS.
static const Field F_PREFS[] = {
    S1(PREFS, music, K_U8, 0),   S1(PREFS, sound, K_U8, 1),       S1(PREFS, button_anims, K_U8, 2),
    S1(PREFS, hp_bars, K_U8, 3), S1(PREFS, difficulty, K_I16, 4), S1(PREFS, combat_delay, K_I16, 6),
};
static const Table T_PREFS = TABLE("PREFS", F_PREFS, PREFS, PREFS_SIZE, 6, rd_prefs, wr_prefs);

// [DR-1.0.1 #265] loc.py INV_HEADER, INV_ITEM; oml.py CYL_FIELDS (PAL_CYCLE) (CP_265 TAB-1).
static const Field F_INV_HEADER[] = {
    SA(INV_HEADER, unused_00, K_HEX, 4, 0),
    S1(INV_HEADER, sells, K_U8, 4),
    S1(INV_HEADER, items, K_U8, 5),
};
static const Table T_INV_HEADER =
    TABLE("INV_HEADER", F_INV_HEADER, INV_HEADER, 6, 3, rd_inv_header, wr_inv_header);

static const Field F_INV_ITEM[] = {
    S1(INV_ITEM, id, K_I16, 0),
    S1(INV_ITEM, count, K_I16, 2),
    S1(INV_ITEM, chance, K_U8, 4),
    S1(INV_ITEM, minimum, K_U8, 5),
};
static const Table T_INV_ITEM =
    TABLE("INV_ITEM", F_INV_ITEM, INV_ITEM, 6, 4, rd_inv_item, wr_inv_item);

static const Field F_PAL_CYCLE[] = {
    S1(PAL_CYCLE, mode, K_U8, 0),  S1(PAL_CYCLE, first, K_U8, 1), S1(PAL_CYCLE, last, K_U8, 2),
    S1(PAL_CYCLE, delay, K_U8, 3), S1(PAL_CYCLE, next, K_U16, 4),
};
static const Table T_PAL_CYCLE =
    TABLE("PAL_CYCLE", F_PAL_CYCLE, PAL_CYCLE, 6, 5, rd_pal_cycle, wr_pal_cycle);

// [DR-1.0.1 #300] oml.py's level header (decode_level: the seven bytes, unknown_7 and the three
// pointers as fmt_records.py's two hex rows), cell, DANIM_FIELDS and DRESSING_FIELDS; loc.py's
// IPC_POS (CP_300 TAB-1).
static const Field F_OML_LEVEL_HEADER[] = {
    S1(OML_LEVEL_HEADER, tile_set, K_U8, 0),
    S1(OML_LEVEL_HEADER, dress_set, K_U8, 1),
    S1(OML_LEVEL_HEADER, tnm_set, K_U8, 2),
    S1(OML_LEVEL_HEADER, danim_count, K_U8, 3),
    S1(OML_LEVEL_HEADER, dressing_count, K_U8, 4),
    S1(OML_LEVEL_HEADER, width, K_U8, 5),
    S1(OML_LEVEL_HEADER, height, K_U8, 6),
    SA(OML_LEVEL_HEADER, unknown_7, K_HEX, 3, 7),
    SA(OML_LEVEL_HEADER, editor_pointers, K_HEX, 12, 10),
};
static const Table T_OML_LEVEL_HEADER =
    TABLE("OML_LEVEL_HEADER", F_OML_LEVEL_HEADER, OML_LEVEL_HEADER, 22, 9, rd_oml_level_header,
          wr_oml_level_header);

static const Field F_OML_CELL[] = {
    S1(OML_CELL, tile, K_U8, 0),
    S1(OML_CELL, flags, K_U8, 1),
    S1(OML_CELL, area, K_U8, 2),
};
static const Table T_OML_CELL =
    TABLE("OML_CELL", F_OML_CELL, OML_CELL, 3, 3, rd_oml_cell, wr_oml_cell);

static const Field F_OML_DANIM[] = {
    S1(OML_DANIM, delay, K_U8, 0),  S1(OML_DANIM, frame_count, K_U8, 1),
    S1(OML_DANIM, frame, K_I8, 2),  S1(OML_DANIM, mode, K_U8, 3),
    S1(OML_DANIM, x, K_I16, 4),     S1(OML_DANIM, y, K_I16, 6),
    S1(OML_DANIM, dx, K_I16, 8),    S1(OML_DANIM, dy, K_I16, 10),
    S1(OML_DANIM, entry, K_U8, 12),
};
static const Table T_OML_DANIM =
    TABLE("OML_DANIM", F_OML_DANIM, OML_DANIM, 13, 9, rd_oml_danim, wr_oml_danim);

static const Field F_OML_DRESSING[] = {
    S1(OML_DRESSING, x, K_I16, 0),    S1(OML_DRESSING, y, K_I16, 2),
    S1(OML_DRESSING, dx, K_I16, 4),   S1(OML_DRESSING, dy, K_I16, 6),
    S1(OML_DRESSING, entry, K_U8, 8),
};
static const Table T_OML_DRESSING =
    TABLE("OML_DRESSING", F_OML_DRESSING, OML_DRESSING, 9, 5, rd_oml_dressing, wr_oml_dressing);

static const Field F_IPC_POS[] = {
    S1(IPC_POS, x, K_I16, 0),
    S1(IPC_POS, y, K_I16, 2),
    S1(IPC_POS, unused_4, K_I16, 4),
};
static const Table T_IPC_POS = TABLE("IPC_POS", F_IPC_POS, IPC_POS, 6, 3, rd_ipc_pos, wr_ipc_pos);

// [DR-1.0.1 #126] save.py's shared records (TA-1.0.1.5 §4.2): POINT, INPUT_EVENT, SPACE_POS and
// the records that start with one, SPACE_DUST, JAM_STREAK.
static const Field F_POINT[] = {S1(POINT, x, K_I16, 0), S1(POINT, y, K_I16, 2)};
static const Table T_POINT = TABLE("POINT", F_POINT, POINT, 4, 2, NULL, NULL);

static const Field F_EVENT[] = {
    S1(INPUT_EVENT, x, K_I16, 0x0),     S1(INPUT_EVENT, y, K_I16, 0x2),
    S1(INPUT_EVENT, sec, K_I16, 0x4),   S1(INPUT_EVENT, ms, K_I16, 0x6),
    S1(INPUT_EVENT, shift, K_I16, 0x8), S1(INPUT_EVENT, scan, K_I16, 0xA),
    S1(INPUT_EVENT, code, K_I16, 0xC),  S1(INPUT_EVENT, type, K_I16, 0xE),
};
static const Table T_EVENT = TABLE("INPUT_EVENT", F_EVENT, INPUT_EVENT, 16, 8, NULL, NULL);

static const Field F_POS[] = {
    S1(SPACE_POS, x, K_I32, 0x00),      S1(SPACE_POS, y, K_I32, 0x04),
    S1(SPACE_POS, cell_x, K_I32, 0x08), S1(SPACE_POS, cell_y, K_I32, 0x0C),
    S1(SPACE_POS, sys_x, K_I32, 0x10),  S1(SPACE_POS, sys_y, K_I32, 0x14),
};
static const Table T_POS = TABLE("SPACE_POS", F_POS, SPACE_POS, 24, 6, NULL, NULL);

static const Field F_OBJECT[] = {
    SR(SPACE_OBJECT, pos, T_POS, 0x00),     S1(SPACE_OBJECT, speed, K_I16, 0x18),
    S1(SPACE_OBJECT, heading, K_I16, 0x1A), S1(SPACE_OBJECT, spelljamming, K_I16, 0x1C),
    S1(SPACE_OBJECT, alt, K_I16, 0x1E),     S1(SPACE_OBJECT, unknown_20, K_I16, 0x20),
    S1(SPACE_OBJECT, size, K_I16, 0x22),    S1(SPACE_OBJECT, unknown_24, K_I16, 0x24),
    S1(SPACE_OBJECT, view, K_I16, 0x26),    S1(SPACE_OBJECT, kind, K_U8, 0x28),
    S1(SPACE_OBJECT, active, K_U8, 0x29),   S1(SPACE_OBJECT, frame, K_I16, 0x2A),
};
static const Table T_OBJECT = TABLE("SPACE_OBJECT", F_OBJECT, SPACE_OBJECT, 44, 17, NULL, NULL);

static const Field F_SHOT[] = {
    SR(SMALL_ARMS_SHOT, pos, T_POS, 0x00),     S1(SMALL_ARMS_SHOT, speed, K_I16, 0x18),
    S1(SMALL_ARMS_SHOT, heading, K_I16, 0x1A), S1(SMALL_ARMS_SHOT, spelljamming, K_I16, 0x1C),
    S1(SMALL_ARMS_SHOT, color, K_I16, 0x1E),   S1(SMALL_ARMS_SHOT, y, K_I16, 0x20),
    S1(SMALL_ARMS_SHOT, y_end, K_I16, 0x22),
};
static const Table T_SHOT = TABLE("SMALL_ARMS_SHOT", F_SHOT, SMALL_ARMS_SHOT, 36, 12, NULL, NULL);

static const Field F_STAR[] = {
    SR(SPACE_STAR, pos, T_POS, 0x00),
    S1(SPACE_STAR, y, K_I16, 0x18),
    S1(SPACE_STAR, color, K_I16, 0x1A),
};
static const Table T_STAR = TABLE("SPACE_STAR", F_STAR, SPACE_STAR, 28, 8, NULL, NULL);

static const Field F_PLANET[] = {
    SR(PLANET, pos, T_POS, 0x00),          S1(PLANET, orbit, K_I32, 0x18),
    S1(PLANET, index, K_I16, 0x1C),        S1(PLANET, angle, K_I16, 0x1E),
    S1(PLANET, period, K_I16, 0x20),       S1(PLANET, period_unit, K_I16, 0x22),
    S1(PLANET, unknown_24, K_I16, 0x24),   S1(PLANET, color, K_I16, 0x26),
    S1(PLANET, orbit_year, K_I16, 0x28),   S1(PLANET, orbit_day, K_I16, 0x2A),
    S1(PLANET, orbit_hour, K_I16, 0x2C),   S1(PLANET, orbit_minute, K_I16, 0x2E),
    S1(PLANET, orbit_second, K_I32, 0x30), S1(PLANET, orbit_frame, K_U32, 0x34),
    SA(PLANET, name, K_STR, 20, 0x38),
};
static const Table T_PLANET = TABLE("PLANET", F_PLANET, PLANET, 76, 20, NULL, NULL);

static const Field F_POI[] = {
    SR(MAP_POI, pos, T_POS, 0x00),
    SA(MAP_POI, name, K_STR, 20, 0x18),
};
static const Table T_POI = TABLE("MAP_POI", F_POI, MAP_POI, 44, 7, NULL, NULL);

static const Field F_DUST[] = {
    S1(SPACE_DUST, active, K_I16, 0x0),     S1(SPACE_DUST, x, K_I16, 0x2),
    S1(SPACE_DUST, y, K_I16, 0x4),          S1(SPACE_DUST, dx, K_I16, 0x6),
    S1(SPACE_DUST, dy, K_I16, 0x8),         S1(SPACE_DUST, unknown_0a, K_I16, 0xA),
    S1(SPACE_DUST, unknown_0c, K_I16, 0xC), S1(SPACE_DUST, color, K_U8, 0xE),
};
static const Table T_DUST = TABLE("SPACE_DUST", F_DUST, SPACE_DUST, 15, 8, NULL, NULL);

static const Field F_STREAK[] = {
    S1(JAM_STREAK, active, K_I16, 0x0), S1(JAM_STREAK, x, K_I16, 0x2),
    S1(JAM_STREAK, y, K_I16, 0x4),      S1(JAM_STREAK, dx, K_I16, 0x6),
    S1(JAM_STREAK, dy, K_I16, 0x8),     S1(JAM_STREAK, len, K_I16, 0xA),
    S1(JAM_STREAK, color, K_I16, 0xC),
};
static const Table T_STREAK = TABLE("JAM_STREAK", F_STREAK, JAM_STREAK, 14, 7, NULL, NULL);

// [DR-1.0.1 #126] save.py DGROUP_IMAGE.
static const Field F_DGROUP[] = {
    SR(WorldDgroup, wild_event, T_EVENT, 0x0000),
    S1(WorldDgroup, story_stage, K_I16, 0x0010),
    S1(WorldDgroup, story_arg, K_I16, 0x0012),
    S1(WorldDgroup, story_trigger, K_I16, 0x0014),
    S1(WorldDgroup, story_count, K_I16, 0x0016),
    S1(WorldDgroup, reverse_speed_max, K_I16, 0x0018),
    S1(WorldDgroup, view_last_yoffset, K_I16, 0x001A),
    S1(WorldDgroup, enemy_sprite_top, K_I16, 0x001C),
    S1(WorldDgroup, unknown_6b02, K_I16, 0x001E),
    S1(WorldDgroup, clock_steps, K_I16, 0x0020),
    S1(WorldDgroup, spawn_chance, K_I16, 0x0022),
    S1(WorldDgroup, dust_shift, K_I16, 0x0024),
    S1(WorldDgroup, effect_next, K_I16, 0x0026),
    S1(WorldDgroup, course_heading, K_U16, 0x0028),
    S1(WorldDgroup, wild_tick_count, K_U32, 0x002A),
    S1(WorldDgroup, clock_seconds, K_I32, 0x002E),
    S1(WorldDgroup, course_last_dist, K_I32, 0x0032),
    S1(WorldDgroup, sun_dist, K_I32, 0x0036),
    S1(WorldDgroup, enemy_dist, K_I32, 0x003A),
    SA(WorldDgroup, shot_dist, K_I32, 10, 0x003E),
    SA(WorldDgroup, enemy_shot_dist, K_I32, 10, 0x0066),
    S1(WorldDgroup, enemy_wreck_x, K_I16, 0x008E),
    S1(WorldDgroup, enemy_wreck_y, K_I16, 0x0090),
    SR(WorldDgroup, ship_obj, T_OBJECT, 0x0092),
    SR(WorldDgroup, enemy_obj, T_OBJECT, 0x00BE),
    ST(WorldDgroup, planets, T_PLANET, 8, 0x00EA),
    ST(WorldDgroup, debris, T_OBJECT, 12, 0x034A),
    ST(WorldDgroup, stars, T_STAR, 100, 0x055A),
    ST(WorldDgroup, small_arms, T_SHOT, 25, 0x104A),
    ST(WorldDgroup, enemy_small_arms, T_SHOT, 25, 0x13CE),
    ST(WorldDgroup, shots, T_OBJECT, 10, 0x1752),
    ST(WorldDgroup, effects, T_OBJECT, 10, 0x190A),
    ST(WorldDgroup, enemy_shots, T_OBJECT, 10, 0x1AC2),
    SA(WorldDgroup, unknown_875e, K_HEX, 44, 0x1C7A),
    ST(WorldDgroup, space_dust, T_DUST, 30, 0x1CA6),
    ST(WorldDgroup, jam_streaks, T_STREAK, 20, 0x1E68),
    S1(WorldDgroup, year, K_I16, 0x1F80),
    S1(WorldDgroup, day, K_I16, 0x1F82),
    S1(WorldDgroup, hour, K_I16, 0x1F84),
    S1(WorldDgroup, minute, K_I16, 0x1F86),
    S1(WorldDgroup, second, K_I32, 0x1F88),
    S1(WorldDgroup, frame_count, K_U32, 0x1F8C),
    ST(WorldDgroup, route, T_POS, 2, 0x1F90),
    SA(WorldDgroup, destination_name, K_STR, 90, 0x1FC0),
    S1(WorldDgroup, route_legs, K_U8, 0x201A),
    S1(WorldDgroup, route_leg, K_U8, 0x201B),
    S1(WorldDgroup, turn_input, K_I8, 0x201C),
    S1(WorldDgroup, speed_input, K_I8, 0x201D),
    S1(WorldDgroup, unknown_8b02, K_U8, 0x201E),
    S1(WorldDgroup, unknown_8b03, K_U8, 0x201F),
    S1(WorldDgroup, dock_port_button, K_U8, 0x2020),
    S1(WorldDgroup, dock_port_slot, K_U8, 0x2021),
    S1(WorldDgroup, week_updated, K_U8, 0x2022),
    S1(WorldDgroup, travel_song, K_U8, 0x2023),
    S1(WorldDgroup, nav_message, K_U8, 0x2024),
    S1(WorldDgroup, sun_warning, K_U8, 0x2025),
    S1(WorldDgroup, sun_detour, K_U8, 0x2026),
    S1(WorldDgroup, fire_second, K_U8, 0x2027),
    S1(WorldDgroup, fire_minute, K_U8, 0x2028),
    S1(WorldDgroup, enemy_fire_second, K_U8, 0x2029),
    S1(WorldDgroup, enemy_fire_minute, K_U8, 0x202A),
    S1(WorldDgroup, air_message, K_U8, 0x202B),
    S1(WorldDgroup, enemy_present, K_U8, 0x202C),
    S1(WorldDgroup, planet_count, K_U8, 0x202D),
    S1(WorldDgroup, debris_max, K_U8, 0x202E),
    S1(WorldDgroup, course_message, K_U8, 0x202F),
    S1(WorldDgroup, course_aligned, K_U8, 0x2030),
    S1(WorldDgroup, combat_state, K_U8, 0x2031),
    S1(WorldDgroup, gui_event_pending, K_U8, 0x2032),
    S1(WorldDgroup, dock_planet, K_U8, 0x2033),
    S1(WorldDgroup, autopilot, K_U8, 0x2034),
    S1(WorldDgroup, jam_mode, K_U8, 0x2035),
    S1(WorldDgroup, docking, K_U8, 0x2036),
    S1(WorldDgroup, last_speed, K_U8, 0x2037),
    S1(WorldDgroup, in_asteroid_field, K_U8, 0x2038),
    S1(WorldDgroup, asteroid_hits, K_U8, 0x2039),
    S1(WorldDgroup, enemy_ship_type, K_U8, 0x203A),
    S1(WorldDgroup, enemy_destroyed, K_U8, 0x203B),
    S1(WorldDgroup, sphere_warning, K_U8, 0x203C),
    S1(WorldDgroup, day_update_forced, K_U8, 0x203D),
    S1(WorldDgroup, fast_travel, K_U8, 0x203E),
};
static const Table T_DGROUP =
    TABLE("WorldDgroup", F_DGROUP, WorldDgroup, WORLD_DGROUP_SIZE, 2793, NULL, NULL);

// [DR-1.0.1 #126] save.py SF3_GAME: its cargo_job_* and mission_* paths name core.h's nested
// members (CP_125 R-2); mission_encounter is SF3_GAME's own (+1378h).
static const Field F_GAME[] = {
    S1(SF3_GAME, eta_hours, K_I16, 0x0000),
    S1(SF3_GAME, eta_days, K_I16, 0x0002),
    S1(SF3_GAME, hostility_start, K_I16, 0x0004),
    S1(SF3_GAME, hostility, K_I16, 0x0006),
    S1(SF3_GAME, enemy_morale, K_I16, 0x0008),
    S1(SF3_GAME, enemy_hull, K_I16, 0x000A),
    SA(SF3_GAME, damage_dealt, K_I16, 4, 0x000C),
    SA(SF3_GAME, damage_taken, K_I16, 4, 0x0014),
    S1(SF3_GAME, air_day, K_I16, 0x001C),
    S1(SF3_GAME, air_year, K_I16, 0x001E),
    S1(SF3_GAME, wages_day, K_I16, 0x0020),
    S1(SF3_GAME, wages_year, K_I16, 0x0022),
    S1(SF3_GAME, asteroid_day, K_I16, 0x0024),
    S1(SF3_GAME, asteroid_minute, K_I16, 0x0026),
    S1(SF3_GAME, asteroid_hour, K_I16, 0x0028),
    S1(SF3_GAME, encounter_day, K_I16, 0x002A),
    S1(SF3_GAME, course_to_planet, K_I16, 0x002C),
    S1(SF3_GAME, log_depth, K_I16, 0x002E),
    S1(SF3_GAME, enemy_helm, K_I16, 0x0030),
    S1(SF3_GAME, enemy_bearing, K_I16, 0x0032),
    S1(SF3_GAME, travel_days, K_I16, 0x0034),
    S1(SF3_GAME, asteroid_second, K_I32, 0x0036),
    S1(SF3_GAME, asteroid_duration, K_I32, 0x003A),
    S1(SF3_GAME, encounter_hull, K_I16, 0x003E),
    S1(SF3_GAME, speed_frame, K_U32, 0x0040),
    S1(SF3_GAME, enemy_speed_frame, K_U32, 0x0044),
    S1(SF3_GAME, helm_frame, K_U32, 0x0048),
    S1(SF3_GAME, enemy_helm_frame, K_U32, 0x004C),
    S1(SF3_GAME, enemy_tactic_time, K_I32, 0x0050),
    SR(SF3_GAME, ship, T_SHIP, 0x0054),
    SA(SF3_GAME, crew_hp, K_I16, 120, 0x01F2),
    GAME_ENEMY_CREW_HP_ROW, // [DR-1.0.1 #173]
    ST(SF3_GAME, weapons, T_ITEM, 10, 0x03D2),
    SR(SF3_GAME, enemy, T_SHIP, 0x0922),
    ST(SF3_GAME, enemy_weapons, T_ITEM, 10, 0x0AC0),
    ST(SF3_GAME, pois, T_POI, 15, 0x1010),
    FS("cargo_job_fee", SF3_GAME, cargo_job.fee, K_I32, 0x12A4),
    FA("cargo_job_cargo_ids", SF3_GAME, cargo_job.cargo_ids, K_I16, 8, 0x12A8),
    FA("cargo_job_amounts", SF3_GAME, cargo_job.amounts, K_U16, 8, 0x12B8),
    FS("cargo_job_active", SF3_GAME, cargo_job.active, K_U8, 0x12C8),
    FS("cargo_job_planet", SF3_GAME, cargo_job.planet, K_U8, 0x12C9),
    FS("cargo_job_port", SF3_GAME, cargo_job.port, K_U8, 0x12CA),
    FS("cargo_job_unknown_27", SF3_GAME, cargo_job.unknown_27, K_U8, 0x12CB),
    FS("mission_reward", SF3_GAME, mission.reward, K_I32, 0x12CC),
    FA("mission_unknown_04", SF3_GAME, mission.unknown_04, K_HEX, 16, 0x12D0),
    FS("mission_sys_x", SF3_GAME, mission.sys_x, K_I32, 0x12E0),
    FS("mission_sys_y", SF3_GAME, mission.sys_y, K_I32, 0x12E4),
    FA("mission_unknown_1c", SF3_GAME, mission.unknown_1c, K_HEX, 64, 0x12E8),
    FS("mission_prestige", SF3_GAME, mission.prestige, K_I16, 0x1328),
    FS("mission_ship_type", SF3_GAME, mission.ship_type, K_I16, 0x132A),
    FA("mission_unknown_60", SF3_GAME, mission.unknown_60, K_HEX, 6, 0x132C),
    FS("mission_story", SF3_GAME, mission.story, K_I16, 0x1332),
    FA("mission_done", SF3_GAME, mission.done, K_U8, 36, 0x1334),
    FS("mission_pay_planet", SF3_GAME, mission.pay_planet, K_U8, 0x1358),
    FS("mission_pay_port", SF3_GAME, mission.pay_port, K_U8, 0x1359),
    FS("mission_active", SF3_GAME, mission.active, K_U8, 0x135A),
    FS("mission_flags", SF3_GAME, mission.flags, K_U8, 0x135B),
    FS("mission_state", SF3_GAME, mission.state, K_U8, 0x135C),
    FS("mission_planet", SF3_GAME, mission.planet, K_I8, 0x135D),
    FS("mission_planet2", SF3_GAME, mission.planet2, K_U8, 0x135E),
    FS("mission_port", SF3_GAME, mission.port, K_U8, 0x135F),
    FS("mission_port2", SF3_GAME, mission.port2, K_U8, 0x1360),
    FS("mission_chance", SF3_GAME, mission.chance, K_U8, 0x1361),
    SA(SF3_GAME, weapon_timers, K_U8, 10, 0x1362),
    SA(SF3_GAME, enemy_weapon_timers, K_U8, 10, 0x136C),
    S1(SF3_GAME, flags, K_U8, 0x1376),
    S1(SF3_GAME, weapon_blink, K_U8, 0x1377),
    S1(SF3_GAME, mission_encounter, K_U8, 0x1378),
    S1(SF3_GAME, small_arms_minute, K_U8, 0x1379),
    S1(SF3_GAME, small_arms_second, K_U8, 0x137A),
    S1(SF3_GAME, small_arms_ready, K_U8, 0x137B),
    S1(SF3_GAME, enemy_small_arms_minute, K_U8, 0x137C),
    S1(SF3_GAME, enemy_small_arms_second, K_U8, 0x137D),
    S1(SF3_GAME, enemy_small_arms_ready, K_U8, 0x137E),
    S1(SF3_GAME, maneuver_penalty, K_I8, 0x137F),
    S1(SF3_GAME, enemy_maneuver_penalty, K_U8, 0x1380),
    S1(SF3_GAME, speed_penalty, K_U8, 0x1381),
    S1(SF3_GAME, enemy_speed_penalty, K_U8, 0x1382),
    S1(SF3_GAME, fire, K_I8, 0x1383),
    S1(SF3_GAME, enemy_fire, K_I8, 0x1384),
    S1(SF3_GAME, badly_damaged, K_U8, 0x1385),
    S1(SF3_GAME, enemy_badly_damaged, K_U8, 0x1386),
    S1(SF3_GAME, collision, K_U8, 0x1387),
    S1(SF3_GAME, collision_debris, K_U8, 0x1388),
    S1(SF3_GAME, ram_order, K_U8, 0x1389),
    S1(SF3_GAME, enemy_intent, K_U8, 0x138A),
    S1(SF3_GAME, rigging_hits_taken, K_U8, 0x138B),
    S1(SF3_GAME, rigging_hits_dealt, K_U8, 0x138C),
    S1(SF3_GAME, weapon_count, K_U8, 0x138D),
    S1(SF3_GAME, enemy_weapon_count, K_U8, 0x138E),
    S1(SF3_GAME, grapple_lines, K_U8, 0x138F),
    S1(SF3_GAME, enemy_grapple_lines, K_U8, 0x1390),
    S1(SF3_GAME, ram_aim_offset, K_U8, 0x1391),
    S1(SF3_GAME, enemy_weave, K_U8, 0x1392),
    S1(SF3_GAME, small_arms_on, K_U8, 0x1393),
    S1(SF3_GAME, fire_arc, K_U8, 0x1394),
    S1(SF3_GAME, enemy_fire_arc, K_U8, 0x1395),
    SA(SF3_GAME, hits_dealt, K_U8, 4, 0x1396),
    SA(SF3_GAME, hits_taken, K_U8, 4, 0x139A),
    S1(SF3_GAME, archers, K_U8, 0x139E),
    S1(SF3_GAME, enemy_archers, K_U8, 0x139F),
    S1(SF3_GAME, enemy_tactic, K_U8, 0x13A0),
    S1(SF3_GAME, enemy_type, K_U8, 0x13A1),
    S1(SF3_GAME, enemy_speed, K_U8, 0x13A2),
    S1(SF3_GAME, enemy_maneuver, K_U8, 0x13A3),
    S1(SF3_GAME, hailed, K_U8, 0x13A4),
    S1(SF3_GAME, enemy_fired, K_U8, 0x13A5),
    S1(SF3_GAME, fight_started, K_U8, 0x13A6),
    S1(SF3_GAME, talked_out, K_U8, 0x13A7),
    S1(SF3_GAME, rumor_next, K_U8, 0x13A8),
    S1(SF3_GAME, crew_attack, K_I8, 0x13A9),
    S1(SF3_GAME, crew_damage, K_U8, 0x13AA),
    S1(SF3_GAME, crew_ac, K_I8, 0x13AB),
    S1(SF3_GAME, enemy_crew_attack, K_I8, 0x13AC),
    S1(SF3_GAME, enemy_crew_damage, K_U8, 0x13AD),
    S1(SF3_GAME, enemy_crew_ac, K_I8, 0x13AE),
    S1(SF3_GAME, enemy_avg_level, K_U8, 0x13AF),
};
static const Table T_GAME = TABLE("SF3_GAME", F_GAME, SF3_GAME, SF3_GAME_SIZE, 1974, NULL, NULL);

// [DR-1.0.1 #126] save.py ENEMY_CREW.
static const Field F_ENEMY_CREW[] = {
    SA(WorldEnemyCrew, enemy_save_part, K_HEX, 4, 0x00),
    S1(WorldEnemyCrew, enemy_crew_alive, K_I16, 0x04),
    S1(WorldEnemyCrew, enemy_crew_count, K_I16, 0x06),
    S1(WorldEnemyCrew, enemy_gunners, K_I16, 0x08),
    S1(WorldEnemyCrew, enemy_spare_crew, K_I16, 0x0A),
    S1(WorldEnemyCrew, enemy_sailing_crew, K_I16, 0x0C),
    S1(WorldEnemyCrew, enemy_treasure_level, K_U8, 0x0E),
    S1(WorldEnemyCrew, enemy_level, K_U8, 0x0F),
    S1(WorldEnemyCrew, enemy_gold, K_I32, 0x10),
    SA(WorldEnemyCrew, unknown_6ad2, K_HEX, 4, 0x14),
    S1(WorldEnemyCrew, enemy_market, K_U8, 0x18),
    S1(WorldEnemyCrew, unknown_6ad7, K_U8, 0x19),
};
static const Table T_ENEMY_CREW =
    TABLE("WorldEnemyCrew", F_ENEMY_CREW, WorldEnemyCrew, WORLD_ENEMY_CREW_SIZE, 12, NULL, NULL);

// [DR-1.0.1 #126] save.py GSF: the World's five parts; owners are not in the record.
static const Field F_WORLD[] = {
    SR(World, dgroup, T_DGROUP, 0x0000),         SR(World, game, T_GAME, 0x203F),
    SR(World, heading_dot, T_POINT, 0x33EF),     S1(World, nav_blink_tick, K_U32, 0x33F3),
    SR(World, enemy_crew, T_ENEMY_CREW, 0x33F7),
};
static const Table T_WORLD = TABLE("World", F_WORLD, World, WORLD_GSF_SIZE, 4782, rd_gsf, wr_gsf);

// [DR-1.0.1 #126] T_WORLD and the element and part tables of C5. [DR-1.0.1 #265] C9's three.
// [DR-1.0.1 #300] C10's five.
static const Table *const RECORDS[] = {
    &T_ITEM,      &T_CHARACTER,        &T_PARTY,    &T_SHIP,      &T_CARGO,        &T_ROL,
    &T_PRT,       &T_SHIP_OFFSET,      &T_PREFS,    &T_WORLD,     &T_INV_HEADER,   &T_INV_ITEM,
    &T_PAL_CYCLE, &T_OML_LEVEL_HEADER, &T_OML_CELL, &T_OML_DANIM, &T_OML_DRESSING, &T_IPC_POS};
static const Table *const ELEMENTS[] = {
    &T_EFFECT, &T_CONDITION, &T_ATTACK, &T_SLOT,   &T_BUTTON, &T_POINT,
    &T_EVENT,  &T_POS,       &T_OBJECT, &T_SHOT,   &T_STAR,   &T_PLANET,
    &T_POI,    &T_DUST,      &T_STREAK, &T_DGROUP, &T_GAME,   &T_ENEMY_CREW,
};

// ------------------------------------------------------------------------------------ helpers

// The last block allocated. An ASSERT's early return leaves the case's blocks behind, which the
// analyzer reports as leaks; each block's address escapes here, and the process ends after the run.
// External linkage, since nothing reads it (clang's -Wunused-but-set-global takes static ones).
extern void *last_block;
void *last_block;

static void *xmalloc(size_t n)
{
    void *p = malloc(n == 0 ? 1 : n);
    if (p == NULL) {
        fprintf(stderr, "test_world_records: out of memory\n");
        exit(98);
    }
    last_block = p;
    return p;
}

// A copy of n bytes in a block of exactly n bytes.
static uint8_t *exact_copy(const uint8_t *src, size_t n)
{
    uint8_t *p = xmalloc(n);
    memcpy(p, src, n);
    return p;
}

// A block of n bytes holding the bytewise complement of want.
static uint8_t *complement_of(const uint8_t *want, size_t n)
{
    uint8_t *p = xmalloc(n);
    for (size_t i = 0; i < n; i++) {
        p[i] = (uint8_t)~want[i];
    }
    return p;
}

static int kind_width(Kind k)
{
    switch (k) {
    case K_U16:
    case K_I16:
        return 2;
    case K_I32:
    case K_PTR:
    // [DR-1.0.1 #126]
    case K_U32:
        return 4;
    case K_DICE:
        return 3;
    default:
        return 1;
    }
}

// The member bytes of one leaf element (DICE: the port type's size).
static size_t kind_mwidth(Kind k) { return k == K_DICE ? sizeof(DICE) : (size_t)kind_width(k); }

static CType kind_ctype(Kind k)
{
    switch (k) {
    case K_U8:
    case K_HEX:
        return T_U8;
    case K_I8:
        return T_I8;
    case K_U16:
        return T_U16;
    case K_I16:
        return T_I16;
    case K_I32:
        return T_I32;
    case K_PTR:
    // [DR-1.0.1 #126]
    case K_U32:
        return T_U32;
    case K_STR:
        return T_STRING;
    case K_DICE:
        return T_DICE;
    default:
        return T_OTHER;
    }
}

// A field's bytes in the record.
static int field_rec_bytes(const Field *f)
{
    if (f->kind == K_SUB) {
        return f->count * f->sub->rec_size;
    }
    // [DR-1.0.1 #126]
    if (f->kind == K_REC) {
        return f->sub->rec_size;
    }
    if (f->kind == K_HEX || f->kind == K_STR) {
        return f->count;
    }
    return (f->count == 0 ? 1 : f->count) * kind_width(f->kind);
}

// A field's leaf rows in the dump.
static int field_rows(const Field *f)
{
    if (f->kind == K_SUB) {
        return f->count * f->sub->rows;
    }
    // [DR-1.0.1 #126]
    if (f->kind == K_REC) {
        return f->sub->rows;
    }
    if (f->kind == K_HEX || f->kind == K_STR) {
        return 1;
    }
    return (f->count == 0 ? 1 : f->count) * (f->kind == K_DICE ? 3 : 1);
}

static int table_rows(const Table *t)
{
    int n = 0;
    for (int i = 0; i < t->nfields; i++) {
        n += field_rows(&t->fields[i]);
    }
    return n;
}

// ------------------------------------------------------------------------------- rows (AD-10)

enum { PATH_LEN = 80, VALUE_LEN = 404 };

typedef struct Row {
    char path[PATH_LEN];
    char value[VALUE_LEN];
} Row;

typedef struct Rows {
    Row *row;
    int n, cap;
} Rows;

static Row *rows_next(Rows *r)
{
    if (r->n == r->cap) {
        int cap = r->cap == 0 ? 64 : r->cap * 2;
        Row *grown = realloc(r->row, (size_t)cap * sizeof *grown);
        if (grown == NULL) {
            fprintf(stderr, "test_world_records: out of memory\n");
            exit(98);
        }
        r->row = grown;
        r->cap = cap;
        last_block = grown;
    }
    return &r->row[r->n++];
}

static void rows_add(Rows *r, const char *path, const char *value)
{
    Row *row = rows_next(r);
    snprintf(row->path, sizeof row->path, "%s", path);
    snprintf(row->value, sizeof row->value, "%s", value);
}

static void rows_free(Rows *r)
{
    free(r->row);
    r->row = NULL;
    r->n = r->cap = 0;
}

static void hex_of(const uint8_t *p, int n, char *out, size_t size)
{
    static const char digits[] = "0123456789abcdef";
    size_t j = 0;
    for (int i = 0; i < n && j + 2 < size; i++) {
        out[j++] = digits[p[i] >> 4];
        out[j++] = digits[p[i] & 0xF];
    }
    out[j] = '\0';
}

// One leaf of the port struct as the dump renders it (fmt_records.py's walk).
static void render_leaf(Kind k, const uint8_t *m, const char *path, Rows *out)
{
    char v[32];
    switch (k) {
    case K_U8: {
        uint8_t x;
        memcpy(&x, m, sizeof x);
        snprintf(v, sizeof v, "%u", (unsigned)x);
        break;
    }
    case K_I8: {
        int8_t x;
        memcpy(&x, m, sizeof x);
        snprintf(v, sizeof v, "%d", (int)x);
        break;
    }
    case K_U16: {
        uint16_t x;
        memcpy(&x, m, sizeof x);
        snprintf(v, sizeof v, "%u", (unsigned)x);
        break;
    }
    case K_I16: {
        int16_t x;
        memcpy(&x, m, sizeof x);
        snprintf(v, sizeof v, "%d", (int)x);
        break;
    }
    case K_I32: {
        int32_t x;
        memcpy(&x, m, sizeof x);
        snprintf(v, sizeof v, "%" PRId32, x);
        break;
    }
    case K_PTR: {
        uint32_t x;
        memcpy(&x, m, sizeof x);
        snprintf(v, sizeof v, "%04x:%04x", (unsigned)(x >> 16), (unsigned)(x & 0xFFFFu));
        break;
    }
    // [DR-1.0.1 #126]
    case K_U32: {
        uint32_t x;
        memcpy(&x, m, sizeof x);
        snprintf(v, sizeof v, "%" PRIu32, x);
        break;
    }
    case K_DICE: {
        DICE d;
        memcpy(&d, m, sizeof d);
        char p[PATH_LEN];
        snprintf(p, sizeof p, "%s.sides", path);
        snprintf(v, sizeof v, "%u", (unsigned)d.sides);
        rows_add(out, p, v);
        snprintf(p, sizeof p, "%s.count", path);
        snprintf(v, sizeof v, "%u", (unsigned)d.count);
        rows_add(out, p, v);
        snprintf(p, sizeof p, "%s.bonus", path);
        snprintf(v, sizeof v, "%u", (unsigned)d.bonus);
        rows_add(out, p, v);
        return;
    }
    default:
        snprintf(v, sizeof v, "?");
        break;
    }
    rows_add(out, path, v);
}

// The dump's rows of a port struct (s its bytes), every path under prefix.
static void render_struct(const Table *t, const uint8_t *s, const char *prefix, Rows *out)
{
    for (int fi = 0; fi < t->nfields; fi++) {
        const Field *f = &t->fields[fi];
        const uint8_t *m = s + f->member;
        char p[PATH_LEN];
        if (f->kind == K_SUB) {
            for (int i = 0; i < f->count; i++) {
                snprintf(p, sizeof p, "%s%s[%d].", prefix, f->name, i);
                render_struct(f->sub, m + (size_t)i * f->sub->struct_size, p, out);
            }
        } else if (f->kind == K_REC) {
            // [DR-1.0.1 #126] fmt_records.py's rec: <name>.<f>.
            snprintf(p, sizeof p, "%s%s.", prefix, f->name);
            render_struct(f->sub, m, p, out);
        } else if (f->kind == K_HEX || f->kind == K_STR) {
            char v[VALUE_LEN];
            hex_of(m, f->count, v, sizeof v);
            snprintf(p, sizeof p, "%s%s", prefix, f->name);
            rows_add(out, p, v);
        } else if (f->count == 0) {
            snprintf(p, sizeof p, "%s%s", prefix, f->name);
            render_leaf(f->kind, m, p, out);
        } else {
            for (int i = 0; i < f->count; i++) {
                snprintf(p, sizeof p, "%s%s[%d]", prefix, f->name, i);
                render_leaf(f->kind, m + (size_t)i * kind_mwidth(f->kind), p, out);
            }
        }
    }
}

// The rows equal, in order; the first difference goes to stderr under what.
static bool rows_same(const char *what, const Rows *got, const Rows *want)
{
    int n = got->n < want->n ? got->n : want->n;
    for (int i = 0; i < n; i++) {
        if (strcmp(got->row[i].path, want->row[i].path) != 0 ||
            strcmp(got->row[i].value, want->row[i].value) != 0) {
            fprintf(stderr, "%s: row %d: got %s = %s, want %s = %s\n", what, i, got->row[i].path,
                    got->row[i].value, want->row[i].path, want->row[i].value);
            return false;
        }
    }
    if (got->n != want->n) {
        fprintf(stderr, "%s: %d rows, want %d (first unmatched: %s)\n", what, got->n, want->n,
                got->n > want->n ? got->row[n].path : want->row[n].path);
        return false;
    }
    return true;
}

// ----------------------------------------------------------------- the model (independent of
// world.c)

// Little-endian, unsigned, w bytes.
static uint32_t model_get(const uint8_t *p, int w)
{
    uint32_t v = 0;
    for (int j = w - 1; j >= 0; j--) {
        v = v << 8 | p[j];
    }
    return v;
}

// One leaf from its record bytes r into its member m.
static void model_leaf(Kind k, const uint8_t *r, uint8_t *m)
{
    uint32_t v = model_get(r, kind_width(k));
    switch (k) {
    case K_U8: {
        uint8_t x = (uint8_t)v;
        memcpy(m, &x, sizeof x);
        break;
    }
    case K_I8: {
        int8_t x = (int8_t)(v >= 0x80u ? (int)v - 0x100 : (int)v);
        memcpy(m, &x, sizeof x);
        break;
    }
    case K_U16: {
        uint16_t x = (uint16_t)v;
        memcpy(m, &x, sizeof x);
        break;
    }
    case K_I16: {
        int16_t x = (int16_t)(v >= 0x8000u ? (int32_t)v - 0x10000 : (int32_t)v);
        memcpy(m, &x, sizeof x);
        break;
    }
    case K_I32: {
        int32_t x = (int32_t)(v >= 0x80000000u ? (int64_t)v - 0x100000000LL : (int64_t)v);
        memcpy(m, &x, sizeof x);
        break;
    }
    case K_PTR:
    // [DR-1.0.1 #126]
    case K_U32:
        memcpy(m, &v, sizeof v);
        break;
    case K_DICE: {
        DICE d;
        d.sides = r[0];
        d.count = r[1];
        d.bonus = r[2];
        memcpy(m, &d, sizeof d);
        break;
    }
    default:
        break;
    }
}

// A port struct (s its bytes) filled from record bytes by the model: every field set, from rec.
static void model_fill(const Table *t, const uint8_t *rec, uint8_t *s)
{
    for (int fi = 0; fi < t->nfields; fi++) {
        const Field *f = &t->fields[fi];
        const uint8_t *r = rec + f->rec;
        uint8_t *m = s + f->member;
        if (f->kind == K_SUB) {
            for (int i = 0; i < f->count; i++) {
                model_fill(f->sub, r + i * f->sub->rec_size, m + (size_t)i * f->sub->struct_size);
            }
        } else if (f->kind == K_REC) {
            // [DR-1.0.1 #126]
            model_fill(f->sub, r, m);
        } else if (f->kind == K_HEX || f->kind == K_STR) {
            memcpy(m, r, (size_t)f->count);
        } else {
            int n = f->count == 0 ? 1 : f->count;
            for (int i = 0; i < n; i++) {
                model_leaf(f->kind, r + i * kind_width(f->kind),
                           m + (size_t)i * kind_mwidth(f->kind));
            }
        }
    }
}

// Record contents: RAMP (leaf k in table order gets 37k + 5, each further byte of a leaf 40h more;
// a span's or string's bytes a running counter), MAX and MIN (every numeric leaf its kind's
// maximum or minimum; spans and strings the counter), ONES (every byte FFh).
typedef enum Mode { RAMP, MAX, MIN, ONES } Mode;
static const char *const MODE_NAMES[] = {"ramp", "max", "min", "ones"};

static void gen_leaf(Kind k, Mode mode, uint8_t *r, int key)
{
    int w = kind_width(k);
    bool is_signed = k == K_I8 || k == K_I16 || k == K_I32;
    for (int j = 0; j < w; j++) {
        uint8_t b;
        if (mode == RAMP) {
            b = (uint8_t)((37 * key + 5 + 0x40 * j) & 0xFF);
        } else if (mode == MAX) {
            b = (uint8_t)(is_signed && j == w - 1 ? 0x7F : 0xFF);
        } else {
            b = (uint8_t)(is_signed && j == w - 1 ? 0x80 : 0x00);
        }
        r[j] = b;
    }
}

static void gen_fields(const Table *t, Mode mode, uint8_t *rec, int *key, int *counter)
{
    for (int fi = 0; fi < t->nfields; fi++) {
        const Field *f = &t->fields[fi];
        uint8_t *r = rec + f->rec;
        if (f->kind == K_SUB) {
            for (int i = 0; i < f->count; i++) {
                gen_fields(f->sub, mode, r + i * f->sub->rec_size, key, counter);
            }
        } else if (f->kind == K_REC) {
            // [DR-1.0.1 #126]
            gen_fields(f->sub, mode, r, key, counter);
        } else if (f->kind == K_HEX || f->kind == K_STR) {
            for (int j = 0; j < f->count; j++) {
                r[j] = (uint8_t)((*counter)++ & 0xFF);
            }
        } else if (f->kind == K_DICE) {
            for (int j = 0; j < 3; j++) {
                gen_leaf(K_U8, mode, r + j, (*key)++);
            }
        } else {
            int n = f->count == 0 ? 1 : f->count;
            for (int i = 0; i < n; i++) {
                gen_leaf(f->kind, mode, r + i * kind_width(f->kind), (*key)++);
            }
        }
    }
}

// A record of t in mode, in a block of exactly its size.
static uint8_t *gen_record(const Table *t, Mode mode)
{
    uint8_t *rec = xmalloc((size_t)t->rec_size);
    memset(rec, mode == ONES ? 0xFF : 0x00, (size_t)t->rec_size);
    if (mode != ONES) {
        int key = 0;
        int counter = 1;
        gen_fields(t, mode, rec, &key, &counter);
    }
    return rec;
}

// The model's struct of rec, in a block of exactly its size.
static uint8_t *model_struct(const Table *t, const uint8_t *rec)
{
    uint8_t *s = xmalloc(t->struct_size);
    memset(s, 0x5A, t->struct_size);
    model_fill(t, rec, s);
    return s;
}

// The codec's read of rec over a struct prefilled with fill.
static uint8_t *codec_struct(const Table *t, const uint8_t *rec, uint8_t fill)
{
    uint8_t *s = xmalloc(t->struct_size);
    memset(s, fill, t->struct_size);
    t->read(rec, s);
    return s;
}

// MOD-1: the codec's read, over both prefills, renders as the model's struct.
static bool check_read(const Table *t, const uint8_t *rec, const char *what)
{
    uint8_t *model = model_struct(t, rec);
    Rows want = {0};
    render_struct(t, model, "", &want);
    bool ok = want.n == t->rows;
    if (!ok) {
        fprintf(stderr, "%s: the model renders %d rows, want %d\n", what, want.n, t->rows);
    }
    static const uint8_t fills[] = {0x5A, 0xA5};
    for (size_t i = 0; i < COUNT(fills); i++) {
        uint8_t *s = codec_struct(t, rec, fills[i]);
        Rows got = {0};
        render_struct(t, s, "", &got);
        char label[96];
        snprintf(label, sizeof label, "%s read over %02Xh", what, fills[i]);
        ok = rows_same(label, &got, &want) && ok;
        rows_free(&got);
        free(s);
    }
    rows_free(&want);
    free(model);
    return ok;
}

// MOD-3: the codec's write of the model's struct gives rec.
static bool check_write(const Table *t, const uint8_t *rec, const char *what)
{
    uint8_t *model = model_struct(t, rec);
    uint8_t *dst = complement_of(rec, (size_t)t->rec_size);
    t->write(model, dst);
    bool ok = memcmp(dst, rec, (size_t)t->rec_size) == 0;
    for (int i = 0; !ok && i < t->rec_size; i++) {
        if (dst[i] != rec[i]) {
            fprintf(stderr, "%s write: byte +%Xh is %02X, want %02X\n", what, i, dst[i], rec[i]);
            break;
        }
    }
    free(dst);
    free(model);
    return ok;
}

// MOD-4 and DMP-3: a write after a read gives rec.
static bool check_round_trip(const Table *t, const uint8_t *rec, const char *what)
{
    uint8_t *s = codec_struct(t, rec, 0x5A);
    uint8_t *dst = complement_of(rec, (size_t)t->rec_size);
    t->write(s, dst);
    bool ok = memcmp(dst, rec, (size_t)t->rec_size) == 0;
    for (int i = 0; !ok && i < t->rec_size; i++) {
        if (dst[i] != rec[i]) {
            fprintf(stderr, "%s round trip: byte +%Xh is %02X, want %02X\n", what, i, dst[i],
                    rec[i]);
            break;
        }
    }
    free(dst);
    free(s);
    return ok;
}

// ----------------------------------------------------------------------- records_table (AD-3)

static bool check_table_layout(const Table *t)
{
    int pos = 0;
    bool ok = t->nfields > 0;
    for (int i = 0; i < t->nfields; i++) {
        const Field *f = &t->fields[i];
        if (f->rec != pos) {
            fprintf(stderr, "%s.%s: record offset %Xh, want %Xh\n", t->name, f->name, f->rec, pos);
            ok = false;
        }
        pos = f->rec + field_rec_bytes(f);
    }
    if (pos != t->rec_size) {
        fprintf(stderr, "%s: fields end at %Xh, want %Xh\n", t->name, pos, t->rec_size);
        ok = false;
    }
    if (table_rows(t) != t->rows) {
        fprintf(stderr, "%s: %d leaf rows, want %d\n", t->name, table_rows(t), t->rows);
        ok = false;
    }
    return ok;
}

UTEST(records_table, TAB_1_offsets_and_rows)
{
    // [DR-1.0.1 #126] The World: 13,329 bytes, 4,782 rows (CP_126 TAB-1). [DR-1.0.1 #265] C9's
    // three by literal, 6 bytes each, 3, 4 and 5 rows (CP_265 TAB-1). [DR-1.0.1 #300] C10's five
    // by literal: 22, 3, 13, 9 and 6 bytes, 9, 3, 9, 5 and 3 rows (CP_300 TAB-1).
    static const int sizes[] = {ITEM_SIZE,  CHARACTER_SIZE,
                                PARTY_SIZE, SHIP_SIZE,
                                CARGO_SIZE, ROL_SIZE,
                                PRT_SIZE,   SHIP_OFFSET_SIZE,
                                PREFS_SIZE, 13329,
                                6,          6,
                                6,          22,
                                3,          13,
                                9,          6};
    static const int rows[] = {60, 254, 2572, 120, 15, 26, 33, 2, 6, 4782, 3, 4, 5, 9, 3, 9, 5, 3};
    // [DR-1.0.1 #126] C5's elements and parts by literal, so the constants are checked too.
    static const int element_sizes[] = {4,  2,  14, 14, 6,  4,  16,     24,     44,
                                        36, 28, 76, 44, 15, 14, 0x203F, 0x13B0, 0x1A};
    static const int element_rows[] = {4,  2, 10, 9, 3, 2, 8,    6,    17,
                                       12, 8, 20, 7, 8, 7, 2793, 1974, 12};
    ASSERT_EQ(COUNT(sizes), COUNT(RECORDS));
    ASSERT_EQ(COUNT(rows), COUNT(RECORDS));
    for (size_t i = 0; i < COUNT(RECORDS); i++) {
        ASSERT_EQ(sizes[i], RECORDS[i]->rec_size);
        ASSERT_EQ(rows[i], RECORDS[i]->rows);
        EXPECT_TRUE_MSG(check_table_layout(RECORDS[i]), RECORDS[i]->name);
    }
    ASSERT_EQ(COUNT(element_sizes), COUNT(ELEMENTS));
    ASSERT_EQ(COUNT(element_rows), COUNT(ELEMENTS));
    for (size_t i = 0; i < COUNT(ELEMENTS); i++) {
        ASSERT_EQ(element_sizes[i], ELEMENTS[i]->rec_size);
        ASSERT_EQ(element_rows[i], ELEMENTS[i]->rows);
        EXPECT_TRUE_MSG(check_table_layout(ELEMENTS[i]), ELEMENTS[i]->name);
    }
    // [DR-1.0.1 #126] world.h's sizes, and the parts with heading_dot and nav_blink_tick.
    EXPECT_EQ(0x13B0, SF3_GAME_SIZE);
    EXPECT_EQ(0x203F, WORLD_DGROUP_SIZE);
    EXPECT_EQ(0x1A, WORLD_ENEMY_CREW_SIZE);
    EXPECT_EQ(13329, WORLD_GSF_SIZE);
    EXPECT_EQ(13329, WORLD_DGROUP_SIZE + SF3_GAME_SIZE + 4 + 4 + WORLD_ENEMY_CREW_SIZE);
    // [DR-1.0.1 #265] world.h's sizes of C9's three (CP_265 TAB-1).
    EXPECT_EQ(6, INV_HEADER_SIZE);
    EXPECT_EQ(6, INV_ITEM_SIZE);
    EXPECT_EQ(6, PAL_CYCLE_SIZE);
    // [DR-1.0.1 #300] world.h's sizes of C10's five (CP_300 TAB-1).
    EXPECT_EQ(22, OML_LEVEL_HEADER_SIZE);
    EXPECT_EQ(3, OML_CELL_SIZE);
    EXPECT_EQ(13, OML_DANIM_SIZE);
    EXPECT_EQ(9, OML_DRESSING_SIZE);
    EXPECT_EQ(6, IPC_POS_SIZE);
}

static bool check_table_widths(const Table *t)
{
    bool ok = t->nfields > 0;
    for (int i = 0; i < t->nfields; i++) {
        const Field *f = &t->fields[i];
        if (f->ctype != kind_ctype(f->kind)) {
            fprintf(stderr, "%s.%s: member type %d, want %d\n", t->name, f->name, (int)f->ctype,
                    (int)kind_ctype(f->kind));
            ok = false;
        }
        // [DR-1.0.1 #126] A nested record: its type's size.
        size_t want = f->kind == K_SUB ? (size_t)f->count * f->sub->struct_size
                      : f->kind == K_REC
                          ? f->sub->struct_size
                          : (size_t)(f->count == 0 ? 1 : f->count) * kind_mwidth(f->kind);
        if (f->msize != want) {
            fprintf(stderr, "%s.%s: member size %zu, want %zu\n", t->name, f->name, f->msize, want);
            ok = false;
        }
    }
    return ok;
}

UTEST(records_table, TAB_2_widths)
{
    ASSERT_EQ(3u, (unsigned)sizeof(DICE));
    for (size_t i = 0; i < COUNT(RECORDS); i++) {
        EXPECT_TRUE_MSG(check_table_widths(RECORDS[i]), RECORDS[i]->name);
    }
    for (size_t i = 0; i < COUNT(ELEMENTS); i++) {
        EXPECT_TRUE_MSG(check_table_widths(ELEMENTS[i]), ELEMENTS[i]->name);
    }
    // The port-only member is a pointer, after core.h's fields (AD-3).
    ASSERT_TRUE(offsetof(SHIP, weapons_items) > offsetof(SHIP, picture));
    ASSERT_EQ((unsigned)sizeof(ITEM *), (unsigned)sizeof(((SHIP *)0)->weapons_items));
    // [DR-1.0.1 #126] The World's port-only owners after its five parts: 6 ports and 6 x 10
    // buildings of uint16_t, OWNER_NONE 0 (TA-1.0.1.5 §4.2).
    ASSERT_TRUE(offsetof(World, owners) > offsetof(World, enemy_crew));
    EXPECT_EQ((int)T_U16, (int)CTYPE(((World *)0)->owners.port[0]));
    EXPECT_EQ((int)T_U16, (int)CTYPE(((World *)0)->owners.building[0][0]));
    EXPECT_EQ(6u, (unsigned)COUNT(((World *)0)->owners.port));
    EXPECT_EQ(6u, (unsigned)COUNT(((World *)0)->owners.building));
    EXPECT_EQ(10u, (unsigned)COUNT(((World *)0)->owners.building[0]));
    EXPECT_EQ(12u, (unsigned)sizeof(((World *)0)->owners.port));
    EXPECT_EQ(120u, (unsigned)sizeof(((World *)0)->owners.building));
    EXPECT_EQ(0, OWNER_NONE);
}

// [DR-1.0.1 #173] A beside row is skipped by the order walk and lies instead in World past the game
// block (CP_173 D-10, R-3).
static bool check_beside(const Table *t, const Field *f)
{
    bool ok = t == &T_GAME && f->member >= sizeof(SF3_GAME) &&
              offsetof(World, game) + f->member + f->msize <= sizeof(World);
    if (!ok) {
        fprintf(stderr, "%s.%s: a beside row not inside World past the game block\n", t->name,
                f->name);
    }
    return ok;
}

static bool check_table_order(const Table *t)
{
    bool ok = t->nfields > 0;
    const Field *prev = NULL;
    const Field *last = NULL;
    for (int i = 0; i < t->nfields; i++) {
        const Field *f = &t->fields[i];
        if (f->beside) { // [DR-1.0.1 #173]
            ok = check_beside(t, f) && ok;
            continue;
        }
        if (prev != NULL && f->member <= prev->member) {
            fprintf(stderr, "%s.%s: member at %zu, not after %s at %zu\n", t->name, f->name,
                    f->member, prev->name, prev->member);
            ok = false;
        }
        prev = f;
        last = f;
    }
    if (last == NULL || last->member + last->msize > t->struct_size) {
        fprintf(stderr, "%s: the last member ends past the struct\n", t->name);
        ok = false;
    }
    return ok;
}

UTEST(records_table, TAB_3_order)
{
    for (size_t i = 0; i < COUNT(RECORDS); i++) {
        EXPECT_TRUE_MSG(check_table_order(RECORDS[i]), RECORDS[i]->name);
    }
    for (size_t i = 0; i < COUNT(ELEMENTS); i++) {
        EXPECT_TRUE_MSG(check_table_order(ELEMENTS[i]), ELEMENTS[i]->name);
    }
}

// [DR-1.0.1 #126] TAB-4 (CP_125 R-2): save.py flattens CARGO_JOB and MISSION. T_GAME's fields whose
// member lies inside SF3_GAME.cargo_job are the 7 cargo_job_* ones, at record bytes 12A4h-12CBh;
// inside mission, the 20 from mission_reward to mission_chance, 12CCh-1361h; mission_encounter
// (+1378h) is SF3_GAME's own, outside mission.
static void count_inside(size_t member, size_t size, const char *prefix, int *named, int *other,
                         int *lo, int *hi)
{
    *named = *other = 0;
    *lo = 0x7FFFFFFF;
    *hi = -1;
    for (int i = 0; i < T_GAME.nfields; i++) {
        const Field *f = &T_GAME.fields[i];
        if (f->member < member || f->member >= member + size) {
            continue;
        }
        if (strncmp(f->name, prefix, strlen(prefix)) == 0) {
            (*named)++;
        } else {
            (*other)++;
        }
        *lo = f->rec < *lo ? f->rec : *lo;
        int end = f->rec + field_rec_bytes(f) - 1;
        *hi = end > *hi ? end : *hi;
    }
}

UTEST(records_table, TAB_4_flattened_names)
{
    int named = 0;
    int other = 0;
    int lo = 0;
    int hi = 0;
    count_inside(offsetof(SF3_GAME, cargo_job), sizeof(CARGO_JOB), "cargo_job_", &named, &other,
                 &lo, &hi);
    EXPECT_EQ(7, named);
    EXPECT_EQ(0, other);
    EXPECT_EQ(0x12A4, lo);
    EXPECT_EQ(0x12CB, hi);
    count_inside(offsetof(SF3_GAME, mission), sizeof(MISSION), "mission_", &named, &other, &lo,
                 &hi);
    EXPECT_EQ(20, named);
    EXPECT_EQ(0, other);
    EXPECT_EQ(0x12CC, lo);
    EXPECT_EQ(0x1361, hi);
    // The names that start "cargo_job_" or "mission_" outside both members: mission_encounter.
    int outside = 0;
    for (int i = 0; i < T_GAME.nfields; i++) {
        const Field *f = &T_GAME.fields[i];
        bool in_job = f->member >= offsetof(SF3_GAME, cargo_job) &&
                      f->member < offsetof(SF3_GAME, cargo_job) + sizeof(CARGO_JOB);
        bool in_mission = f->member >= offsetof(SF3_GAME, mission) &&
                          f->member < offsetof(SF3_GAME, mission) + sizeof(MISSION);
        if (!in_job && !in_mission &&
            (strncmp(f->name, "cargo_job_", 10) == 0 || strncmp(f->name, "mission_", 8) == 0)) {
            outside++;
            EXPECT_STREQ("mission_encounter", f->name);
            EXPECT_EQ(0x1378, f->rec);
            EXPECT_EQ(offsetof(SF3_GAME, mission_encounter), f->member);
        }
    }
    EXPECT_EQ(1, outside);
}

// [DR-1.0.1 #173] TAB-5 (CP_173 W-1): the enemy crew table is World's, WORLD_ENEMY_CREW_HP_SLOTS
// int16_t entries, and SF3_GAME has no room for it; T_GAME's one beside row is its .GSF entries.
UTEST(records_table, TAB_5_enemy_crew_table)
{
    EXPECT_EQ(144, WORLD_ENEMY_CREW_HP_SLOTS);
    EXPECT_EQ(120, WORLD_GSF_ENEMY_CREW_HP);
    EXPECT_EQ(144u, (unsigned)COUNT(((World *)0)->enemy_crew_hp));
    EXPECT_EQ((int)T_I16, (int)CTYPE(((World *)0)->enemy_crew_hp[0]));
    ASSERT_TRUE(offsetof(World, enemy_crew_hp) > offsetof(World, owners));
    size_t crew_hp_end = offsetof(SF3_GAME, crew_hp) + sizeof(((SF3_GAME *)0)->crew_hp);
    ASSERT_TRUE(offsetof(SF3_GAME, weapons) >= crew_hp_end);
    EXPECT_LT(offsetof(SF3_GAME, weapons) - crew_hp_end, (size_t)(120 * 2));
    int beside = 0;
    for (int i = 0; i < T_GAME.nfields; i++) {
        const Field *f = &T_GAME.fields[i];
        if (!f->beside) {
            continue;
        }
        beside++;
        EXPECT_STREQ("enemy_crew_hp", f->name);
        EXPECT_EQ(0x02E2, f->rec);
        EXPECT_EQ(120, f->count);
        EXPECT_EQ(offsetof(World, enemy_crew_hp) - offsetof(World, game), f->member);
        EXPECT_EQ((size_t)240, f->msize);
        EXPECT_TRUE(f->member >= sizeof(SF3_GAME));
        EXPECT_TRUE(offsetof(World, game) + f->member + f->msize <= sizeof(World));
    }
    EXPECT_EQ(1, beside);
    for (size_t i = 0; i < COUNT(RECORDS); i++) {
        for (int k = 0; k < RECORDS[i]->nfields; k++) {
            EXPECT_FALSE(RECORDS[i]->fields[k].beside);
        }
    }
}

// --------------------------------------------------------------------------- records_model

UTEST(records_model, MOD_1_read_ramp)
{
    for (size_t i = 0; i < COUNT(RECORDS); i++) {
        uint8_t *rec = gen_record(RECORDS[i], RAMP);
        EXPECT_TRUE_MSG(check_read(RECORDS[i], rec, RECORDS[i]->name), RECORDS[i]->name);
        free(rec);
    }
}

// [DR-1.0.1 #126] Defined with MOD-6's helpers below.
static void value_of(const Table *t, const uint8_t *s, const char *path, char *out, size_t size);

UTEST(records_model, MOD_2_boundaries)
{
    static const Mode modes[] = {MAX, MIN, ONES};
    for (size_t m = 0; m < COUNT(modes); m++) {
        for (size_t i = 0; i < COUNT(RECORDS); i++) {
            uint8_t *rec = gen_record(RECORDS[i], modes[m]);
            char what[64];
            snprintf(what, sizeof what, "%s %s", RECORDS[i]->name, MODE_NAMES[modes[m]]);
            EXPECT_TRUE_MSG(check_read(RECORDS[i], rec, what), what);
            free(rec);
        }
    }
    // Both sides of each sign boundary, by name: I16 7FFFh / 8000h, I8 7Fh / 80h, I32 both ends,
    // -1 from FFh; U16 FFFFh, U8 FFh.
    uint8_t *rec = gen_record(&T_ITEM, MAX);
    ASSERT_EQ(0xFF, rec[0x1C]);
    ASSERT_EQ(0x7F, rec[0x1D]);
    ITEM *it = (ITEM *)codec_struct(&T_ITEM, rec, 0x5A);
    EXPECT_EQ(32767, it->range[0]);
    EXPECT_EQ(INT32_MAX, it->price);
    EXPECT_EQ(127, it->ship_hit);
    EXPECT_EQ(65535, it->xp_value);
    EXPECT_EQ(255, it->attacks);
    free(it);
    free(rec);
    rec = gen_record(&T_ITEM, MIN);
    ASSERT_EQ(0x00, rec[0x1C]);
    ASSERT_EQ(0x80, rec[0x1D]);
    it = (ITEM *)codec_struct(&T_ITEM, rec, 0x5A);
    EXPECT_EQ(-32768, it->range[0]);
    EXPECT_EQ(INT32_MIN, it->price);
    EXPECT_EQ(-128, it->ship_hit);
    EXPECT_EQ(0, it->xp_value);
    EXPECT_EQ(0, it->attacks);
    free(it);
    free(rec);
    rec = gen_record(&T_ITEM, ONES);
    it = (ITEM *)codec_struct(&T_ITEM, rec, 0x5A);
    EXPECT_EQ(-1, it->range[0]);
    EXPECT_EQ(-1, it->price);
    EXPECT_EQ(-1, it->ship_hit);
    EXPECT_EQ(65535, it->xp_value);
    EXPECT_EQ(255, it->attacks);
    free(it);
    free(rec);
    rec = gen_record(&T_SHIP_OFFSET, MIN);
    SHIP_OFFSET *so = (SHIP_OFFSET *)codec_struct(&T_SHIP_OFFSET, rec, 0x5A);
    EXPECT_EQ(-128, so->dx);
    EXPECT_EQ(-128, so->dy);
    free(so);
    free(rec);
    rec = gen_record(&T_CHARACTER, ONES);
    CHARACTER *ch = (CHARACTER *)codec_struct(&T_CHARACTER, rec, 0x5A);
    EXPECT_EQ(0xFFFFFFFFu, ch->next);
    EXPECT_EQ(-1, ch->xp);
    EXPECT_EQ(-1, ch->prestige);
    free(ch);
    free(rec);

    // [DR-1.0.1 #126] The World (CP_126 MOD-2): an L both sides of the sign bit is unsigned, a b
    // signed, an H unsigned.
    static const struct {
        uint32_t bytes;
        const char *text;
    } ticks[] = {
        {0xFFFFFFFFu, "4294967295"}, {0x7FFFFFFFu, "2147483647"}, {0x80000000u, "2147483648"}};
    for (size_t i = 0; i < COUNT(ticks); i++) {
        rec = gen_record(&T_WORLD, RAMP);
        for (int j = 0; j < 4; j++) {
            rec[0x33F3 + j] = (uint8_t)(ticks[i].bytes >> (8 * j));
        }
        World *w = (World *)codec_struct(&T_WORLD, rec, 0x5A);
        EXPECT_EQ(ticks[i].bytes, w->nav_blink_tick);
        char value[VALUE_LEN];
        value_of(&T_WORLD, (const uint8_t *)w, "nav_blink_tick", value, sizeof value);
        EXPECT_STREQ(ticks[i].text, value);
        free(w);
        free(rec);
    }
    rec = gen_record(&T_WORLD, MAX);
    ASSERT_EQ(0x7F, rec[0x201C]);
    ASSERT_EQ(0xFF, rec[0x28]);
    ASSERT_EQ(0xFF, rec[0x29]);
    World *w = (World *)codec_struct(&T_WORLD, rec, 0x5A);
    EXPECT_EQ(127, w->dgroup.turn_input);
    EXPECT_EQ(65535, w->dgroup.course_heading);
    EXPECT_EQ(0xFFFFFFFFu, w->nav_blink_tick);
    char value[VALUE_LEN];
    value_of(&T_WORLD, (const uint8_t *)w, "dgroup.course_heading", value, sizeof value);
    EXPECT_STREQ("65535", value);
    free(w);
    free(rec);
    rec = gen_record(&T_WORLD, MIN);
    ASSERT_EQ(0x80, rec[0x201C]);
    ASSERT_EQ(0x80, rec[0x203F + 0x135D]);
    w = (World *)codec_struct(&T_WORLD, rec, 0x5A);
    EXPECT_EQ(-128, w->dgroup.turn_input);
    EXPECT_EQ(-128, w->game.mission.planet);
    value_of(&T_WORLD, (const uint8_t *)w, "game.mission_planet", value, sizeof value);
    EXPECT_STREQ("-128", value);
    free(w);
    free(rec);

    // [DR-1.0.1 #265] C9's three (CP_265 MOD-2): INV_ITEM's id and count signed at both ends and
    // -1 from FFFFh; PAL_CYCLE's next unsigned (65535 from FFFFh) and mode 255; INV_HEADER's sells
    // 255.
    static const struct {
        Mode mode;
        int16_t want;
    } words[] = {{MAX, 32767}, {MIN, -32768}, {ONES, -1}};
    for (size_t i = 0; i < COUNT(words); i++) {
        rec = gen_record(&T_INV_ITEM, words[i].mode);
        INV_ITEM *item = (INV_ITEM *)codec_struct(&T_INV_ITEM, rec, 0x5A);
        EXPECT_EQ(words[i].want, item->id);
        EXPECT_EQ(words[i].want, item->count);
        free(item);
        free(rec);
    }
    rec = gen_record(&T_PAL_CYCLE, ONES);
    PAL_CYCLE *cycle = (PAL_CYCLE *)codec_struct(&T_PAL_CYCLE, rec, 0x5A);
    EXPECT_EQ(65535, cycle->next);
    EXPECT_EQ(255, cycle->mode);
    value_of(&T_PAL_CYCLE, (const uint8_t *)cycle, "next", value, sizeof value);
    EXPECT_STREQ("65535", value);
    free(cycle);
    free(rec);
    rec = gen_record(&T_INV_HEADER, MAX);
    INV_HEADER *hdr = (INV_HEADER *)codec_struct(&T_INV_HEADER, rec, 0x5A);
    EXPECT_EQ(255, hdr->sells);
    EXPECT_EQ(255, hdr->items);
    free(hdr);
    free(rec);

    // [DR-1.0.1 #300] C10's five (CP_300 MOD-2): OML_DANIM's frame signed at both ends and -1 from
    // FFh; its and OML_DRESSING's words signed at both ends and -1 from FFFFh; IPC_POS's unused_4
    // -1 from FFFFh; the header's width 255 and both spans all FFh under ONES.
    static const struct {
        Mode mode;
        int8_t frame;
        int16_t word;
    } danims[] = {{MAX, 127, 32767}, {MIN, -128, -32768}, {ONES, -1, -1}};
    for (size_t i = 0; i < COUNT(danims); i++) {
        rec = gen_record(&T_OML_DANIM, danims[i].mode);
        OML_DANIM *da = (OML_DANIM *)codec_struct(&T_OML_DANIM, rec, 0x5A);
        EXPECT_EQ(danims[i].frame, da->frame);
        EXPECT_EQ(danims[i].word, da->x);
        EXPECT_EQ(danims[i].word, da->y);
        EXPECT_EQ(danims[i].word, da->dx);
        EXPECT_EQ(danims[i].word, da->dy);
        free(da);
        free(rec);
        rec = gen_record(&T_OML_DRESSING, danims[i].mode);
        OML_DRESSING *dr = (OML_DRESSING *)codec_struct(&T_OML_DRESSING, rec, 0x5A);
        EXPECT_EQ(danims[i].word, dr->x);
        EXPECT_EQ(danims[i].word, dr->y);
        EXPECT_EQ(danims[i].word, dr->dx);
        EXPECT_EQ(danims[i].word, dr->dy);
        free(dr);
        free(rec);
    }
    rec = gen_record(&T_OML_DANIM, MIN);
    OML_DANIM *da = (OML_DANIM *)codec_struct(&T_OML_DANIM, rec, 0x5A);
    value_of(&T_OML_DANIM, (const uint8_t *)da, "frame", value, sizeof value);
    EXPECT_STREQ("-128", value);
    free(da);
    free(rec);
    rec = gen_record(&T_IPC_POS, ONES);
    IPC_POS *ipc = (IPC_POS *)codec_struct(&T_IPC_POS, rec, 0x5A);
    EXPECT_EQ(-1, ipc->unused_4);
    value_of(&T_IPC_POS, (const uint8_t *)ipc, "unused_4", value, sizeof value);
    EXPECT_STREQ("-1", value);
    free(ipc);
    free(rec);
    rec = gen_record(&T_OML_LEVEL_HEADER, ONES);
    OML_LEVEL_HEADER *oh = (OML_LEVEL_HEADER *)codec_struct(&T_OML_LEVEL_HEADER, rec, 0x5A);
    EXPECT_EQ(255, oh->width);
    value_of(&T_OML_LEVEL_HEADER, (const uint8_t *)oh, "unknown_7", value, sizeof value);
    EXPECT_STREQ("ffffff", value);
    value_of(&T_OML_LEVEL_HEADER, (const uint8_t *)oh, "editor_pointers", value, sizeof value);
    EXPECT_STREQ("ffffffffffffffffffffffff", value);
    free(oh);
    free(rec);
}

UTEST(records_model, MOD_3_write)
{
    static const Mode modes[] = {RAMP, MAX, MIN};
    for (size_t m = 0; m < COUNT(modes); m++) {
        for (size_t i = 0; i < COUNT(RECORDS); i++) {
            uint8_t *rec = gen_record(RECORDS[i], modes[m]);
            char what[64];
            snprintf(what, sizeof what, "%s %s", RECORDS[i]->name, MODE_NAMES[modes[m]]);
            EXPECT_TRUE_MSG(check_write(RECORDS[i], rec, what), what);
            free(rec);
        }
    }
}

UTEST(records_model, MOD_4_round_trip)
{
    static const Mode modes[] = {RAMP, MAX, MIN, ONES};
    for (size_t m = 0; m < COUNT(modes); m++) {
        for (size_t i = 0; i < COUNT(RECORDS); i++) {
            uint8_t *rec = gen_record(RECORDS[i], modes[m]);
            char what[64];
            snprintf(what, sizeof what, "%s %s", RECORDS[i]->name, MODE_NAMES[modes[m]]);
            EXPECT_TRUE_MSG(check_round_trip(RECORDS[i], rec, what), what);
            free(rec);
        }
    }
}

// The rows of one element struct (s its bytes) under t, against the model's of rec.
static bool element_same(const char *what, const Table *t, const uint8_t *s, const uint8_t *rec)
{
    uint8_t *model = model_struct(t, rec);
    Rows got = {0};
    Rows want = {0};
    render_struct(t, s, "", &got);
    render_struct(t, model, "", &want);
    bool ok = want.n == t->rows && rows_same(what, &got, &want);
    rows_free(&got);
    rows_free(&want);
    free(model);
    return ok;
}

UTEST(records_model, MOD_5_elements)
{
    uint8_t *rec = gen_record(&T_PARTY, RAMP);
    PARTY *party = (PARTY *)codec_struct(&T_PARTY, rec, 0x5A);
    const uint8_t *crew0 = rec + 0x1E;
    const uint8_t *crew9 = rec + 0x1E + 9 * 0x20C;
    ASSERT_NE(0, memcmp(crew0, crew9, 0x20C));
    CHARACTER *c = (CHARACTER *)codec_struct(&T_CHARACTER, crew0, 0xA5);
    EXPECT_TRUE(element_same("crew[0]", &T_CHARACTER, (const uint8_t *)&party->crew[0], crew0));
    EXPECT_TRUE(
        element_same("crew[0] by the CHARACTER codec", &T_CHARACTER, (const uint8_t *)c, crew0));
    free(c);
    c = (CHARACTER *)codec_struct(&T_CHARACTER, crew9, 0xA5);
    EXPECT_TRUE(element_same("crew[9]", &T_CHARACTER, (const uint8_t *)&party->crew[9], crew9));
    EXPECT_TRUE(
        element_same("crew[9] by the CHARACTER codec", &T_CHARACTER, (const uint8_t *)c, crew9));
    free(c);
    EXPECT_EQ(rec[0x14A9], party->unknown_14a9);
    EXPECT_EQ(rec[0x14A8], party->avg_level);
    EXPECT_EQ(rec[0x1496], party->position_level[0]);
    EXPECT_EQ((int32_t)model_get(rec + 0x1A, 4), party->unknown_1a);
    free(party);
    free(rec);

    rec = gen_record(&T_SHIP, RAMP);
    SHIP *ship = (SHIP *)codec_struct(&T_SHIP, rec, 0x5A);
    ASSERT_NE(0, memcmp(rec + 0xD6, rec + 0x154, 14));
    EXPECT_TRUE(element_same("slots[9]", &T_SLOT, (const uint8_t *)&ship->slots[9], rec + 0x154));
    EXPECT_TRUE(element_same("slots[8]", &T_SLOT, (const uint8_t *)&ship->slots[8], rec + 0x146));
    EXPECT_TRUE(element_same("slots[0]", &T_SLOT, (const uint8_t *)&ship->slots[0], rec + 0xD6));
    EXPECT_EQ((int16_t)model_get(rec + 0xD4, 2), ship->hull_max);
    EXPECT_EQ(rec[0x162], ship->unknown_162[0]);
    EXPECT_EQ(rec[0x163], ship->unknown_162[1]);
    free(ship);
    free(rec);
}

// The rendered value of path in a struct (s its bytes) of t, or "" when no row has it.
static void value_of(const Table *t, const uint8_t *s, const char *path, char *out, size_t size)
{
    Rows rows = {0};
    render_struct(t, s, "", &rows);
    out[0] = '\0';
    for (int i = 0; i < rows.n; i++) {
        if (strcmp(rows.row[i].path, path) == 0) {
            snprintf(out, size, "%s", rows.row[i].value);
        }
    }
    rows_free(&rows);
}

// A far pointer's 4 bytes at off read as v, render as text and write back (MOD-6).
static bool check_pointer(const Table *t, int off, const uint8_t bytes[4], size_t member,
                          uint32_t v, const char *path, const char *text)
{
    uint8_t *rec = gen_record(t, RAMP);
    memcpy(rec + off, bytes, 4);
    uint8_t *s = codec_struct(t, rec, 0x5A);
    uint32_t got;
    memcpy(&got, s + member, sizeof got);
    char value[VALUE_LEN];
    value_of(t, s, path, value, sizeof value);
    bool ok = got == v && strcmp(value, text) == 0;
    if (!ok) {
        fprintf(stderr, "%s.%s: %08X \"%s\", want %08X \"%s\"\n", t->name, path, (unsigned)got,
                value, (unsigned)v, text);
    }
    uint8_t *dst = complement_of(rec, (size_t)t->rec_size);
    t->write(s, dst);
    ok = memcmp(dst + off, bytes, 4) == 0 && memcmp(dst, rec, (size_t)t->rec_size) == 0 && ok;
    free(dst);
    free(s);
    free(rec);
    return ok;
}

// [DR-1.0.1 #274] SLT-1 (CP_274 D-12): SHIP_SLOT's exported codec reads every mode as the model,
// writes the model's struct back (ramp and both boundaries), and a write after a read gives the
// bytes read; world_ship_read's slots 0 and 9 are the slot codec's reads at D6h and 154h.
UTEST(records_model, SLT_1_ship_slot_codec)
{
    EXPECT_EQ(14, SHIP_SLOT_SIZE);
    static const Mode modes[] = {RAMP, MAX, MIN, ONES};
    for (size_t m = 0; m < COUNT(modes); m++) {
        uint8_t *rec = gen_record(&T_SLOT_CODEC, modes[m]);
        char what[64];
        snprintf(what, sizeof what, "SHIP_SLOT codec %s", MODE_NAMES[modes[m]]);
        EXPECT_TRUE_MSG(check_read(&T_SLOT_CODEC, rec, what), what);
        if (modes[m] != ONES) {
            EXPECT_TRUE_MSG(check_write(&T_SLOT_CODEC, rec, what), what);
        }
        EXPECT_TRUE_MSG(check_round_trip(&T_SLOT_CODEC, rec, what), what);
        free(rec);
    }
    uint8_t *rec = gen_record(&T_SLOT_CODEC, MIN);
    SHIP_SLOT *slot = (SHIP_SLOT *)codec_struct(&T_SLOT_CODEC, rec, 0x5A);
    EXPECT_EQ(-32768, slot->item);
    EXPECT_EQ(0, slot->unknown_d);
    free(slot);
    free(rec);
    rec = gen_record(&T_SHIP, RAMP);
    ASSERT_NE(0, memcmp(rec + 0xD6, rec + 0x154, SHIP_SLOT_SIZE));
    SHIP *ship = (SHIP *)codec_struct(&T_SHIP, rec, 0x5A);
    static const int at[2][2] = {{0, 0xD6}, {9, 0x154}};
    for (size_t i = 0; i < COUNT(at); i++) {
        SHIP_SLOT one;
        memset(&one, 0xA5, sizeof one);
        world_ship_slot_read(rec + at[i][1], &one);
        EXPECT_EQ(ship->slots[at[i][0]].item, one.item);
        EXPECT_EQ(ship->slots[at[i][0]].lob, one.lob);
        EXPECT_EQ(ship->slots[at[i][0]].x, one.x);
        EXPECT_EQ(ship->slots[at[i][0]].y, one.y);
        EXPECT_EQ(ship->slots[at[i][0]].crew, one.crew);
        EXPECT_EQ(ship->slots[at[i][0]].group, one.group);
        EXPECT_EQ(ship->slots[at[i][0]].unknown_b, one.unknown_b);
        EXPECT_EQ(ship->slots[at[i][0]].mode, one.mode);
        EXPECT_EQ(ship->slots[at[i][0]].unknown_d, one.unknown_d);
        EXPECT_TRUE(
            element_same("slot by the codec", &T_SLOT, (const uint8_t *)&one, rec + at[i][1]));
    }
    free(ship);
    free(rec);
}

UTEST(records_model, MOD_6_far_pointers_and_weapons_items)
{
    static ITEM items[10];
    uint8_t *rec = gen_record(&T_SHIP, RAMP);
    SHIP *ship = xmalloc(sizeof *ship);
    memset(ship, 0x5A, sizeof *ship);
    ship->weapons_items = &items[0];
    world_ship_read(rec, ship);
    EXPECT_TRUE(ship->weapons_items == &items[0]);
    SHIP *other = xmalloc(sizeof *other);
    memcpy(other, ship, sizeof *other);
    other->weapons_items = NULL;
    uint8_t *a = complement_of(rec, SHIP_SIZE);
    uint8_t *b = complement_of(rec, SHIP_SIZE);
    world_ship_write(ship, a);
    world_ship_write(other, b);
    EXPECT_EQ(0, memcmp(a, b, SHIP_SIZE));
    EXPECT_EQ(0, memcmp(a, rec, SHIP_SIZE));
    EXPECT_TRUE(ship->weapons_items == &items[0]);
    free(a);
    free(b);
    free(other);
    free(ship);
    free(rec);

    static const uint8_t weapons[4] = {0xcd, 0xab, 0x34, 0x12};
    static const uint8_t party[4] = {0x78, 0x56, 0x9a, 0xbc};
    static const uint8_t next[4] = {0x01, 0x80, 0xff, 0x7f};
    static const uint8_t chain[4] = {0xfe, 0xff, 0x00, 0x80};
    EXPECT_TRUE(check_pointer(&T_SHIP, 0x16C, weapons, offsetof(SHIP, weapons), 0x1234abcdu,
                              "weapons", "1234:abcd"));
    EXPECT_TRUE(check_pointer(&T_SHIP, 0x168, party, offsetof(SHIP, party), 0xbc9a5678u, "party",
                              "bc9a:5678"));
    EXPECT_TRUE(check_pointer(&T_CHARACTER, 0x128, next, offsetof(CHARACTER, next), 0x7fff8001u,
                              "next", "7fff:8001"));
    EXPECT_TRUE(check_pointer(&T_PARTY, 0x16, chain, offsetof(PARTY, sailor_chain), 0x8000fffeu,
                              "header.sailor_chain", "8000:fffe"));
}

UTEST(records_model, MOD_7_strings)
{
    static const char full[31] = {'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K',
                                  'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V',
                                  'W', 'X', 'Y', 'Z', 'a', 'b', 'c', 'd', 'e'};
    char stale[31];
    memset(stale, 0, sizeof stale);
    memcpy(stale, "SWORD", 5);
    for (int i = 6; i < 31; i++) {
        stale[i] = (char)(0x11 + i);
    }
    const char *cases[] = {full, stale};
    for (size_t c = 0; c < COUNT(cases); c++) {
        uint8_t *rec = gen_record(&T_ITEM, RAMP);
        memcpy(rec + 0x4A, cases[c], 31);
        ITEM *it = (ITEM *)codec_struct(&T_ITEM, rec, 0x5A);
        EXPECT_EQ(0, memcmp(it->name, cases[c], 31));
        uint8_t *dst = complement_of(rec, ITEM_SIZE);
        world_item_write(it, dst);
        EXPECT_EQ(0, memcmp(dst + 0x4A, cases[c], 31));
        EXPECT_EQ(0, memcmp(dst, rec, ITEM_SIZE));
        free(dst);
        free(it);
        free(rec);
    }
}

// The rows whose path is "<name>[<i>]" or starts "<name>[<i>].".
static void rows_under(const Rows *all, const char *name, int i, Rows *out)
{
    char key[PATH_LEN];
    snprintf(key, sizeof key, "%s[%d]", name, i);
    size_t n = strlen(key);
    for (int r = 0; r < all->n; r++) {
        const char *p = all->row[r].path;
        if (strncmp(p, key, n) == 0 && (p[n] == '\0' || p[n] == '.')) {
            rows_add(out, p, all->row[r].value);
        }
    }
}

UTEST(records_model, LOOP_1_last_elements)
{
    int arrays = 0;
    for (size_t ti = 0; ti < COUNT(RECORDS); ti++) {
        const Table *t = RECORDS[ti];
        uint8_t *rec = gen_record(t, RAMP);
        uint8_t *model = model_struct(t, rec);
        uint8_t *s = codec_struct(t, rec, 0xA5);
        uint8_t *dst = complement_of(rec, (size_t)t->rec_size);
        t->write(model, dst);
        Rows got = {0};
        Rows want = {0};
        render_struct(t, s, "", &got);
        render_struct(t, model, "", &want);
        for (int fi = 0; fi < t->nfields; fi++) {
            const Field *f = &t->fields[fi];
            if (f->count < 2 || f->kind == K_HEX || f->kind == K_STR) {
                continue;
            }
            arrays++;
            int w = f->kind == K_SUB ? f->sub->rec_size : kind_width(f->kind);
            for (int i = 0; i < f->count; i++) {
                for (int j = i + 1; j < f->count; j++) {
                    ASSERT_NE(0, memcmp(rec + f->rec + i * w, rec + f->rec + j * w, (size_t)w));
                }
            }
            int last = f->count - 1;
            Rows g = {0};
            Rows m = {0};
            rows_under(&got, f->name, last, &g);
            rows_under(&want, f->name, last, &m);
            char what[96];
            snprintf(what, sizeof what, "%s.%s[%d]", t->name, f->name, last);
            EXPECT_TRUE_MSG(m.n > 0 && rows_same(what, &g, &m), what);
            EXPECT_EQ(0, memcmp(dst + f->rec + last * w, rec + f->rec + last * w, (size_t)w));
            rows_free(&g);
            rows_free(&m);
        }
        rows_free(&got);
        rows_free(&want);
        free(dst);
        free(s);
        free(model);
        free(rec);
    }
    // effects, range; item_ids, conditions, attacks, abilities x3, save_bonus, mage_memorized,
    // cleric_memorized, exc_str; crew, position_level, position_thac0, crew_positions; slots;
    // port_percent; base; buttons. [DR-1.0.1 #126] The World's top level has none: LOOP-2.
    ASSERT_EQ(20, arrays);
}

// [DR-1.0.1 #126] LOOP-2's record: RAMP, then each element of width 2 or more of each part's
// arrays stamped with its index + 1 in its first two bytes, since RAMP alone repeats elements
// (stars[j] and stars[j + 32]: 8 leaves x 37 repeat every 32). The call visits the arrays: the
// part's field and the array's.
typedef void (*ArrayVisit)(const Field *part, const Field *f, void *ctx);

static int world_arrays(ArrayVisit visit, void *ctx)
{
    int n = 0;
    for (int pi = 0; pi < T_WORLD.nfields; pi++) {
        const Field *part = &T_WORLD.fields[pi];
        if (part->kind != K_REC) {
            continue;
        }
        for (int fi = 0; fi < part->sub->nfields; fi++) {
            const Field *f = &part->sub->fields[fi];
            if (f->count < 2 || f->kind == K_HEX || f->kind == K_STR) {
                continue;
            }
            n++;
            visit(part, f, ctx);
        }
    }
    return n;
}

static int element_width(const Field *f)
{
    return f->kind == K_SUB ? f->sub->rec_size : kind_width(f->kind);
}

static void stamp_array(const Field *part, const Field *f, void *ctx)
{
    uint8_t *rec = ctx;
    int w = element_width(f);
    for (int i = 0; w >= 2 && i < f->count; i++) {
        uint8_t *e = rec + part->rec + f->rec + i * w;
        e[0] = (uint8_t)((i + 1) & 0xFF);
        e[1] = (uint8_t)((i + 1) >> 8);
    }
}

typedef struct LoopCheck {
    const uint8_t *rec;
    const uint8_t *dst;
    const Rows *got;
    const Rows *want;
    int failures;
} LoopCheck;

static void check_array(const Field *part, const Field *f, void *ctx)
{
    LoopCheck *c = ctx;
    int w = element_width(f);
    const uint8_t *a = c->rec + part->rec + f->rec;
    char name[PATH_LEN];
    snprintf(name, sizeof name, "%s.%s", part->name, f->name);
    for (int i = 0; i < f->count; i++) {
        for (int j = i + 1; j < f->count; j++) {
            if (memcmp(a + i * w, a + j * w, (size_t)w) == 0) {
                fprintf(stderr, "%s: elements %d and %d equal\n", name, i, j);
                c->failures++;
            }
        }
    }
    int last = f->count - 1;
    Rows g = {0};
    Rows m = {0};
    rows_under(c->got, name, last, &g);
    rows_under(c->want, name, last, &m);
    char what[PATH_LEN + 16];
    snprintf(what, sizeof what, "%s[%d]", name, last);
    if (m.n == 0 || !rows_same(what, &g, &m)) {
        fprintf(stderr, "%s: the last element's rows differ or are missing\n", what);
        c->failures++;
    }
    size_t off = (size_t)(part->rec + f->rec + last * w);
    if (memcmp(c->dst + off, c->rec + off, (size_t)w) != 0) {
        fprintf(stderr, "%s: the write of the last element differs\n", what);
        c->failures++;
    }
    rows_free(&g);
    rows_free(&m);
}

static void no_visit(const Field *part, const Field *f, void *ctx)
{
    (void)part;
    (void)f;
    (void)ctx;
}

// LOOP-2 (CP_126): the World's 27 arrays: distinct elements, the codec's full rows the model's, the
// last element's rows present, and the write giving the record, the last element's bytes included.
UTEST(records_model, LOOP_2_world_arrays)
{
    // dgroup: shot_dist, enemy_shot_dist, planets, debris, stars, small_arms, enemy_small_arms,
    // shots, effects, enemy_shots, space_dust, jam_streaks, route; game: damage_dealt,
    // damage_taken, crew_hp, enemy_crew_hp, weapons, enemy_weapons, pois, cargo_job_cargo_ids,
    // cargo_job_amounts, mission_done, weapon_timers, enemy_weapon_timers, hits_dealt, hits_taken.
    ASSERT_EQ(27, world_arrays(no_visit, NULL));
    uint8_t *rec = gen_record(&T_WORLD, RAMP);
    world_arrays(stamp_array, rec);
    uint8_t *model = model_struct(&T_WORLD, rec);
    uint8_t *s = codec_struct(&T_WORLD, rec, 0xA5);
    uint8_t *dst = complement_of(rec, WORLD_GSF_SIZE);
    world_gsf_write((const World *)model, dst);
    Rows got = {0};
    Rows want = {0};
    render_struct(&T_WORLD, s, "", &got);
    render_struct(&T_WORLD, model, "", &want);
    ASSERT_EQ(4782, want.n);
    EXPECT_TRUE(rows_same("World", &got, &want));
    EXPECT_EQ(0, memcmp(dst, rec, WORLD_GSF_SIZE));
    LoopCheck c = {rec, dst, &got, &want, 0};
    EXPECT_EQ(27, world_arrays(check_array, &c));
    EXPECT_EQ(0, c.failures);
    // [DR-1.0.1 #173] CP_173 W-6: game.enemy_crew_hp's last element, entry 119, stamped 120 and
    // reached through World's member in both the codec's struct and the model's.
    EXPECT_EQ(120u, (unsigned)model_get(rec + 0x203F + 0x02E2 + 238, 2));
    EXPECT_EQ(120, (int)((const World *)s)->enemy_crew_hp[119]);
    EXPECT_EQ(120, (int)((const World *)model)->enemy_crew_hp[119]);
    rows_free(&got);
    rows_free(&want);
    free(dst);
    free(s);
    free(model);
    free(rec);
}

static bool all_zero(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != 0) {
            return false;
        }
    }
    return true;
}

// The 66 owners in order: the 6 ports, then the 6 x 10 buildings.
static void owners_flat(const WorldOwners *o, uint16_t out[66])
{
    for (int i = 0; i < 6; i++) {
        out[i] = o->port[i];
        for (int j = 0; j < 10; j++) {
            out[6 + 10 * i + j] = o->building[i][j];
        }
    }
}

// Every owner of w set distinct and nonzero: port[i] 101h + i, building[i][j] 201h + 10i + j.
static void owners_set(World *w)
{
    for (int i = 0; i < 6; i++) {
        w->owners.port[i] = (uint16_t)(0x101 + i);
        for (int j = 0; j < 10; j++) {
            w->owners.building[i][j] = (uint16_t)(0x201 + 10 * i + j);
        }
    }
}

// OWN-1 (CP_126): a read leaves the owners and both weapons_items as set; two Worlds differing only
// there write equal bytes, the record's.
UTEST(records_model, OWN_1_owners_and_weapons_items)
{
    static ITEM items[2];
    uint8_t *rec = gen_record(&T_WORLD, RAMP);
    World *w = xmalloc(sizeof *w);
    memset(w, 0x5A, sizeof *w);
    owners_set(w);
    w->game.ship.weapons_items = &items[0];
    w->game.enemy.weapons_items = &items[1];
    // Distinct and nonzero, asserted.
    uint16_t all[66];
    owners_flat(&w->owners, all);
    ASSERT_EQ(66u * 2u, (unsigned)sizeof w->owners);
    for (int i = 0; i < 66; i++) {
        ASSERT_NE(0, all[i]);
        for (int j = i + 1; j < 66; j++) {
            ASSERT_NE(all[i], all[j]);
        }
    }
    WorldOwners set = w->owners;
    world_gsf_read(rec, w);
    EXPECT_EQ(0, memcmp(&set, &w->owners, sizeof set));
    EXPECT_EQ(0x106, w->owners.port[5]);
    EXPECT_EQ(0x201 + 59, w->owners.building[5][9]);
    EXPECT_TRUE(w->game.ship.weapons_items == &items[0]);
    EXPECT_TRUE(w->game.enemy.weapons_items == &items[1]);
    World *other = xmalloc(sizeof *other);
    memcpy(other, w, sizeof *other);
    memset(&other->owners, 0, sizeof other->owners);
    other->game.ship.weapons_items = NULL;
    other->game.enemy.weapons_items = NULL;
    uint8_t *a = complement_of(rec, WORLD_GSF_SIZE);
    uint8_t *b = complement_of(rec, WORLD_GSF_SIZE);
    world_gsf_write(w, a);
    world_gsf_write(other, b);
    EXPECT_EQ(0, memcmp(a, b, WORLD_GSF_SIZE));
    EXPECT_EQ(0, memcmp(a, rec, WORLD_GSF_SIZE));
    EXPECT_EQ(0, memcmp(&set, &w->owners, sizeof set));
    free(a);
    free(b);
    free(other);
    free(w);
    free(rec);
}

// [DR-1.0.1 #173] The enemy crew table's .GSF words: the game block's +02E2h, entry i at 2i.
enum { ECHP_GSF_AT = 0x203F + 0x02E2 };

// [DR-1.0.1 #173] ECT-1 (CP_173 W-3): a read over a World whose 144 entries are distinct (6100h +
// i) gives entries 0-119 the record's and leaves 120-143 as set.
UTEST(records_model, ECT_1_read)
{
    uint8_t *rec = gen_record(&T_WORLD, RAMP);
    World *w = xmalloc(sizeof *w);
    memset(w, 0x5A, sizeof *w);
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        w->enemy_crew_hp[i] = (int16_t)(0x6100 + i);
    }
    world_gsf_read(rec, w);
    uint16_t want119 = (uint16_t)model_get(rec + ECHP_GSF_AT + 238, 2);
    ASSERT_NE(0x6100u + 119u, (unsigned)want119);
    EXPECT_EQ((unsigned)want119, (unsigned)(uint16_t)w->enemy_crew_hp[119]);
    int wrong = 0;
    for (int i = 0; i < WORLD_GSF_ENEMY_CREW_HP; i++) {
        uint16_t u = (uint16_t)model_get(rec + ECHP_GSF_AT + 2 * i, 2);
        wrong += (uint16_t)w->enemy_crew_hp[i] != u;
    }
    EXPECT_EQ(0, wrong);
    EXPECT_EQ(0x6100 + 120, (int)w->enemy_crew_hp[120]);
    EXPECT_EQ(0x6100 + 143, (int)w->enemy_crew_hp[143]);
    for (int i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        EXPECT_EQ(0x6100 + i, (int)w->enemy_crew_hp[i]);
    }
    free(w);
    free(rec);
}

// [DR-1.0.1 #173] ECT-2 (CP_173 W-4): Worlds A and B equal but in entries 120-143 (B's all 7F7Fh)
// write equal bytes, the record's; C, A with entry 119 changed, differs exactly at that entry's two
// bytes.
UTEST(records_model, ECT_2_write)
{
    uint8_t *rec = gen_record(&T_WORLD, RAMP);
    World *a = xmalloc(sizeof *a);
    memset(a, 0x5A, sizeof *a);
    world_gsf_read(rec, a);
    for (int i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        a->enemy_crew_hp[i] = (int16_t)(0x1100 + i);
    }
    World *b = xmalloc(sizeof *b);
    memcpy(b, a, sizeof *b);
    for (int i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        b->enemy_crew_hp[i] = 0x7F7F;
    }
    World *c = xmalloc(sizeof *c);
    memcpy(c, a, sizeof *c);
    c->enemy_crew_hp[119] = (int16_t)(a->enemy_crew_hp[119] ^ 0x0101);
    uint8_t *ba = complement_of(rec, WORLD_GSF_SIZE);
    uint8_t *bb = complement_of(rec, WORLD_GSF_SIZE);
    uint8_t *bc = complement_of(rec, WORLD_GSF_SIZE);
    world_gsf_write(a, ba);
    world_gsf_write(b, bb);
    world_gsf_write(c, bc);
    EXPECT_EQ(0, memcmp(ba, rec, WORLD_GSF_SIZE));
    EXPECT_EQ(0, memcmp(bb, ba, WORLD_GSF_SIZE));
    int diffs = 0;
    for (int i = 0; i < WORLD_GSF_SIZE; i++) {
        if (bc[i] != ba[i]) {
            diffs++;
            EXPECT_TRUE(i == ECHP_GSF_AT + 238 || i == ECHP_GSF_AT + 239);
        }
    }
    EXPECT_EQ(2, diffs);
    free(bc);
    free(bb);
    free(ba);
    free(c);
    free(b);
    free(a);
    free(rec);
}

// WRS-1 (CP_126): g_world (codec bytes, owners, both pointers) and g_party off the image; after
// world_reset, 13,329 zero bytes, every owner 0, both pointers NULL, the party's bytes zero.
UTEST(records_model, WRS_1_world_reset)
{
    static ITEM items[2];
    uint8_t *ones = gen_record(&T_WORLD, ONES);
    world_gsf_read(ones, &g_world);
    owners_set(&g_world);
    // [DR-1.0.1 #173] CP_173 W-5: every entry of the enemy crew table nonzero, 120-143 included.
    for (int i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        g_world.enemy_crew_hp[i] = (int16_t)(0x3300 + i);
    }
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        ASSERT_NE(0, (int)g_world.enemy_crew_hp[i]);
    }
    g_world.game.ship.weapons_items = &items[0];
    g_world.game.enemy.weapons_items = &items[1];
    uint8_t *party = xmalloc(PARTY_SIZE);
    memset(party, 0x5A, PARTY_SIZE);
    world_party_read(party, &g_party);
    uint8_t *bytes = xmalloc(WORLD_GSF_SIZE);
    world_gsf_write(&g_world, bytes);
    ASSERT_EQ(0, memcmp(bytes, ones, WORLD_GSF_SIZE));
    memset(party, 0, PARTY_SIZE);
    world_party_write(&g_party, party);
    ASSERT_FALSE(all_zero(party, PARTY_SIZE));
    ASSERT_EQ(0x106, g_world.owners.port[5]);

    world_reset();
    world_gsf_write(&g_world, bytes);
    EXPECT_TRUE(all_zero(bytes, WORLD_GSF_SIZE));
    uint16_t all[66];
    owners_flat(&g_world.owners, all);
    int set = 0;
    for (int i = 0; i < 66; i++) {
        set += all[i] != OWNER_NONE;
    }
    EXPECT_EQ(0, set);
    EXPECT_EQ(OWNER_NONE, g_world.owners.port[5]);
    EXPECT_EQ(OWNER_NONE, g_world.owners.building[5][9]);
    EXPECT_TRUE(g_world.game.ship.weapons_items == NULL);
    EXPECT_TRUE(g_world.game.enemy.weapons_items == NULL);
    // [DR-1.0.1 #173] The whole table zero.
    EXPECT_EQ(0, (int)g_world.enemy_crew_hp[0]);
    EXPECT_EQ(0, (int)g_world.enemy_crew_hp[119]);
    EXPECT_EQ(0, (int)g_world.enemy_crew_hp[120]);
    EXPECT_EQ(0, (int)g_world.enemy_crew_hp[143]);
    EXPECT_TRUE(all_zero((const uint8_t *)g_world.enemy_crew_hp, sizeof g_world.enemy_crew_hp));
    memset(party, 0xFF, PARTY_SIZE);
    world_party_write(&g_party, party);
    EXPECT_TRUE(all_zero(party, PARTY_SIZE));
    free(bytes);
    free(party);
    free(ones);
}

// --------------------------------------------------------------------------------- records_dump

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the records_dump cases need the records' "     \
                       "oracle (tools.fmt_records_dump)");                                         \
        }                                                                                          \
    } while (0)

// A whole file read with stdio, in a block of exactly its size; NULL when missing or unreadable.
static uint8_t *load_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    uint8_t *data = NULL;
    long n = -1;
    if (fseek(f, 0, SEEK_END) == 0) {
        n = ftell(f);
    }
    if (n >= 0 && fseek(f, 0, SEEK_SET) == 0) {
        data = xmalloc((size_t)n);
        if (fread(data, 1, (size_t)n, f) != (size_t)n) {
            free(data);
            data = NULL;
        }
    }
    fclose(f);
    *size = n < 0 ? 0 : (size_t)n;
    return data;
}

// One dump line: record, path, value (pointers into the loaded text).
typedef struct DumpRow {
    int record;
    const char *path;
    const char *value;
} DumpRow;

typedef struct DumpRows {
    uint8_t *text;
    DumpRow *row;
    int n;
} DumpRows;

// The line at *p (before limit) split on its two tabs into three NUL-terminated parts, *p moved
// past its LF; false for a line without its LF or with other than two tabs. Bounded by limit
// alone: the text needs no terminator.
static bool split_line(char **p, const char *limit, char *part[3])
{
    char *line = *p;
    char *end = memchr(line, '\n', (size_t)(limit - line));
    char *tab1 = end == NULL ? NULL : memchr(line, '\t', (size_t)(end - line));
    char *tab2 = tab1 == NULL ? NULL : memchr(tab1 + 1, '\t', (size_t)(end - tab1 - 1));
    if (tab2 == NULL || memchr(tab2 + 1, '\t', (size_t)(end - tab2 - 1)) != NULL) {
        return false;
    }
    *tab1 = *tab2 = *end = '\0';
    part[0] = line;
    part[1] = tab1 + 1;
    part[2] = tab2 + 1;
    *p = end + 1;
    return true;
}

// <name>.tsv of the dump split into its lines and their three tab-separated parts; false when
// missing or malformed (a message on stderr).
static bool dump_rows_load(const char *name, DumpRows *out)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.tsv", FMT_RECORDS_OUT, name);
    size_t size = 0;
    memset(out, 0, sizeof *out);
    out->text = load_file(path, &size);
    if (out->text == NULL) {
        fprintf(stderr, "dump file missing: %s\n", path);
        return false;
    }
    char *p = (char *)out->text;
    const char *limit = p + size;
    int lines = 0;
    for (const char *q = p; (q = memchr(q, '\n', (size_t)(limit - q))) != NULL; q++) {
        lines++;
    }
    out->row = xmalloc((size_t)(lines + 1) * sizeof *out->row);
    while (p < limit) {
        char *part[3];
        if (out->n == lines || !split_line(&p, limit, part)) {
            fprintf(stderr, "%s: malformed line %d\n", path, out->n + 1);
            return false;
        }
        DumpRow *r = &out->row[out->n++];
        r->record = atoi(part[0]);
        r->path = part[1];
        r->value = part[2];
    }
    return true;
}

static void dump_rows_free(DumpRows *r)
{
    free(r->text);
    free(r->row);
    memset(r, 0, sizeof *r);
}

// The files of the dump's index the codecs read (CP_95 D-6). header: a u16 count word before the
// records; single: exactly one record of the file's size; offsets: OFFSET.DAT, 16 SHIP_OFFSETs to
// a dump record and zero padding after the dumped ones; pinned: the records of a shipped table.
// [DR-1.0.1 #265] head: a shop's .INV, one structure (CP_265 DMP-1): its 6-byte header through
// head (rows "header."), then every line of t (rows "lines[i]."), all dump record 0.
// [DR-1.0.1 #300] oml: a deck map's .OML (CP_300 DMP-1): a 1024-byte slot table (header), then its
// levels, each one dump record numbered by its slot, t the level header's table.
enum { OML_SLOTS = 256, OML_TABLE_SIZE = 4 * OML_SLOTS };
typedef struct Entry {
    char name[32];
    int records, rows;
    const Table *t;
    bool art, single, offsets;
    int header;
    int pinned;
    const Table *head;
    bool oml;
} Entry;

typedef struct Known {
    const char *name;
    const Table *t;
    int header;
    int pinned;
    bool art;
    bool single;
} Known;

static const Known KNOWN[] = {
    {"ITEMS.ITM", &T_ITEM, 0, 212, true, false},
    {"MUSPELL.ITM", &T_ITEM, 0, 69, true, false},
    {"CLERICSP.ITM", &T_ITEM, 0, 69, true, false},
    {"MONSTERS.CHR", &T_CHARACTER, 0, 31, true, false},
    {"SHIPS.SHI", &T_SHIP, 0, 13, true, false},
    {"CARGO.CRG", &T_CARGO, 0, 213, true, false},
    {"OFFSET.DAT", &T_SHIP_OFFSET, 0, -1, true, false},
    {"PREFS.DAT", &T_PREFS, 0, -1, false, true},
    {"DEFAULT.PTY", &T_PARTY, 0, -1, false, true},
    {"DEFAULT.PIM", &T_ITEM, 0, -1, false, false},
    {"CREW.PIM", &T_ITEM, 0, -1, false, false},
    {"DEFAULT.CRW", &T_CHARACTER, 2, -1, false, false},
    {"DEFAULT.CRG", &T_CARGO, 2, -1, false, false},
};

// T-1.3's files, which have no codec here (TA-1.0.1.4 §4.3).
static const char *const SKIPPED[] = {"YOFFSET.DAT", "TEXT1.RUM", "TEXT2.RUM"};

static bool ends_with(const char *s, const char *tail)
{
    size_t n = strlen(s);
    size_t m = strlen(tail);
    return n >= m && strcmp(s + n - m, tail) == 0;
}

// 1 an entry the codecs read (filled in), 0 one of C4's T-1.3 files (SKIPPED), -1 unknown.
static int classify(const char *name, Entry *e)
{
    for (size_t i = 0; i < COUNT(SKIPPED); i++) {
        if (strcmp(name, SKIPPED[i]) == 0) {
            return 0;
        }
    }
    memset(e, 0, sizeof *e);
    snprintf(e->name, sizeof e->name, "%s", name);
    e->pinned = -1;
    // [DR-1.0.1 #125] [DR-1.0.1 #126] The saves (TA-1.0.1.5 §4.6): one World each, at the top of
    // the game directory (CP_125 D-4, CP_126 D-7).
    if (ends_with(name, ".GSF")) {
        e->t = &T_WORLD;
        e->single = true;
        return 1;
    }
    for (size_t i = 0; i < COUNT(KNOWN); i++) {
        if (strcmp(name, KNOWN[i].name) == 0) {
            e->t = KNOWN[i].t;
            e->art = KNOWN[i].art;
            e->header = KNOWN[i].header;
            e->single = KNOWN[i].single;
            e->pinned = KNOWN[i].pinned;
            e->offsets = KNOWN[i].t == &T_SHIP_OFFSET;
            return 1;
        }
    }
    if (ends_with(name, ".PRT")) {
        e->t = &T_PRT;
        e->art = true;
        e->single = true;
        return 1;
    }
    if (strncmp(name, "PORT", 4) == 0 && ends_with(name, ".ROL")) {
        e->t = &T_ROL;
        e->single = true;
        return 1;
    }
    // [DR-1.0.1 #265] The shops' stock and the palette-cycling files, in ART (CP_265 DMP-1).
    if (ends_with(name, ".INV")) {
        e->t = &T_INV_ITEM;
        e->head = &T_INV_HEADER;
        e->header = INV_HEADER_SIZE;
        e->art = true;
        e->single = true;
        return 1;
    }
    if (ends_with(name, ".CYL")) {
        e->t = &T_PAL_CYCLE;
        e->art = true;
        return 1;
    }
    // [DR-1.0.1 #300] The deck maps and their start positions, in ART (CP_300 DMP-1).
    if (ends_with(name, ".OML")) {
        e->t = &T_OML_LEVEL_HEADER;
        e->header = OML_TABLE_SIZE;
        e->art = true;
        e->oml = true;
        return 1;
    }
    if (ends_with(name, ".IPC")) {
        e->t = &T_IPC_POS;
        e->art = true;
        return 1;
    }
    return -1;
}

typedef struct Dump {
    Entry *e;
    int n;
    int unknown;
} Dump;

// The index's entries the codecs read; false when index.tsv is missing, empty or malformed.
static bool dump_open(Dump *d)
{
    memset(d, 0, sizeof *d);
    char path[1024];
    snprintf(path, sizeof path, "%s/index.tsv", FMT_RECORDS_OUT);
    size_t size = 0;
    uint8_t *data = load_file(path, &size);
    if (data == NULL || size == 0) {
        fprintf(stderr, "index missing or empty: %s\n", path);
        free(data);
        return false;
    }
    d->e = xmalloc(size * sizeof *d->e);
    bool ok = true;
    char *p = (char *)data;
    const char *limit = p + size;
    while (p < limit) {
        char *part[3];
        if (d->n == (int)size || !split_line(&p, limit, part)) {
            fprintf(stderr, "index.tsv: malformed line\n");
            ok = false;
            break;
        }
        Entry e;
        int kind = classify(part[0], &e);
        if (kind < 0) {
            fprintf(stderr, "index.tsv: unknown entry %s\n", part[0]);
            d->unknown++;
        } else if (kind > 0) {
            e.records = atoi(part[1]);
            e.rows = atoi(part[2]);
            d->e[d->n++] = e;
        }
    }
    free(data);
    return ok && d->n > 0;
}

static void dump_close(Dump *d)
{
    free(d->e);
    memset(d, 0, sizeof *d);
}

static const Entry *dump_find(const Dump *d, const char *name)
{
    for (int i = 0; i < d->n; i++) {
        if (strcmp(d->e[i].name, name) == 0) {
            return &d->e[i];
        }
    }
    return NULL;
}

// The game file of an entry, read whole from SJPORT_GAME_DIR.
static uint8_t *entry_file(const Entry *e, size_t *size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s%s", game_dir(), e->art ? "ART/" : "", e->name);
    uint8_t *data = load_file(path, size);
    if (data == NULL) {
        fprintf(stderr, "game file missing: %s\n", path);
    }
    return data;
}

// [DR-1.0.1 #265] The lines of an .INV file of size bytes.
static int inv_lines(size_t size)
{
    return size < INV_HEADER_SIZE ? 0 : (int)((size - INV_HEADER_SIZE) / INV_ITEM_SIZE);
}

// The codec's rows of record r of a file (OFFSET.DAT: its 16 SHIP_OFFSETs as [b][0], [b][1]).
// [DR-1.0.1 #265] An .INV (record 0 of size bytes): the header's rows, then each line's.
// [DR-1.0.1 #300] An .OML (size bytes): record r is the level in slot r.
static void render_oml_level(const uint8_t *file, size_t size, int slot, Rows *out);
static void render_record_sized(const Entry *e, const uint8_t *file, size_t size, int r, Rows *out)
{
    const Table *t = e->t;
    if (e->oml) {
        render_oml_level(file, size, r, out);
        return;
    }
    if (e->head != NULL) {
        uint8_t *hrec = exact_copy(file, (size_t)e->head->rec_size);
        uint8_t *hs = codec_struct(e->head, hrec, 0x5A);
        render_struct(e->head, hs, "header.", out);
        free(hs);
        free(hrec);
        for (int i = 0; i < inv_lines(size); i++) {
            size_t off = (size_t)e->header + (size_t)i * (size_t)t->rec_size;
            uint8_t *rec = exact_copy(file + off, (size_t)t->rec_size);
            uint8_t *s = codec_struct(t, rec, 0x5A);
            char prefix[32];
            snprintf(prefix, sizeof prefix, "lines[%d].", i);
            render_struct(t, s, prefix, out);
            free(s);
            free(rec);
        }
        return;
    }
    int per = e->offsets ? 16 : 1;
    for (int b = 0; b < per; b++) {
        size_t off = (size_t)e->header + (size_t)(r * per + b) * (size_t)t->rec_size;
        uint8_t *rec = exact_copy(file + off, (size_t)t->rec_size);
        uint8_t *s = codec_struct(t, rec, 0x5A);
        char prefix[16] = "";
        if (e->offsets) {
            snprintf(prefix, sizeof prefix, "[%d]", b);
        }
        render_struct(t, s, prefix, out);
        free(s);
        free(rec);
    }
}

// A file without a head (every entry but an .INV [DR-1.0.1 #300] and an .OML).
static void render_record(const Entry *e, const uint8_t *file, int r, Rows *out)
{
    render_record_sized(e, file, 0, r, out);
}

// [DR-1.0.1 #300] An .OML's level (CP_300 DMP-1): its slot, its offset and size in the file, and
// its header's counts and dimensions.
typedef struct OmlLevel {
    int slot;
    size_t off, size;
    int w, h, nd, nr;
} OmlLevel;

// The filled slots of an .OML of size bytes in offset order (the dump's records), at most
// OML_SLOTS; -1 when the table is cut or a level's header lies past the end.
static int oml_levels(const uint8_t *file, size_t size, OmlLevel out[OML_SLOTS])
{
    if (size < (size_t)OML_TABLE_SIZE) {
        return -1;
    }
    int n = 0;
    for (int s = 0; s < OML_SLOTS; s++) {
        uint32_t off = model_get(file + 4 * s, 4);
        if (off == 0xFFFFFFFFu) {
            continue;
        }
        if ((size_t)off + OML_LEVEL_HEADER_SIZE > size) {
            return -1;
        }
        OmlLevel lv = {s, off, 0, file[off + 5], file[off + 6], file[off + 3], file[off + 4]};
        lv.size = (size_t)OML_LEVEL_HEADER_SIZE + (size_t)lv.w * (size_t)lv.h * OML_CELL_SIZE +
                  (size_t)lv.nd * OML_DANIM_SIZE + (size_t)lv.nr * OML_DRESSING_SIZE;
        int at = n++;
        while (at > 0 && out[at - 1].off > lv.off) {
            out[at] = out[at - 1];
            at--;
        }
        out[at] = lv;
    }
    return n;
}

// Its rows: 9 + 3wh + 9nd + 5nr.
static int oml_level_rows(const OmlLevel *lv)
{
    return T_OML_LEVEL_HEADER.rows + lv->w * lv->h * T_OML_CELL.rows + lv->nd * T_OML_DANIM.rows +
           lv->nr * T_OML_DRESSING.rows;
}

// The dump's number of an entry's k-th record: an .OML's slot, else k.
static int entry_record_id(const Entry *e, const uint8_t *file, size_t size, int k)
{
    if (!e->oml) {
        return k;
    }
    static OmlLevel levels[OML_SLOTS];
    int n = oml_levels(file, size, levels);
    return k < n ? levels[k].slot : -1;
}

// One element table's records from off on, n of them, under "<name>[i].".
static void render_elements(const Table *t, const uint8_t *file, size_t off, int n,
                            const char *name, Rows *out)
{
    for (int i = 0; i < n; i++) {
        uint8_t *rec =
            exact_copy(file + off + (size_t)i * (size_t)t->rec_size, (size_t)t->rec_size);
        uint8_t *s = codec_struct(t, rec, 0x5A);
        char prefix[32];
        snprintf(prefix, sizeof prefix, "%s[%d].", name, i);
        render_struct(t, s, prefix, out);
        free(s);
        free(rec);
    }
}

// The codecs' rows of an .OML's level in slot (fmt_records.py's rows_oml): the header, then each
// cell, danim and dressing; none when the slot is empty or its level overruns the file.
static void render_oml_level(const uint8_t *file, size_t size, int slot, Rows *out)
{
    static OmlLevel levels[OML_SLOTS];
    int n = oml_levels(file, size, levels);
    for (int k = 0; k < n; k++) {
        const OmlLevel *lv = &levels[k];
        if (lv->slot != slot || lv->off + lv->size > size) {
            continue;
        }
        uint8_t *hrec = exact_copy(file + lv->off, OML_LEVEL_HEADER_SIZE);
        uint8_t *hs = codec_struct(&T_OML_LEVEL_HEADER, hrec, 0x5A);
        render_struct(&T_OML_LEVEL_HEADER, hs, "header.", out);
        free(hs);
        free(hrec);
        size_t off = lv->off + OML_LEVEL_HEADER_SIZE;
        render_elements(&T_OML_CELL, file, off, lv->w * lv->h, "cells", out);
        off += (size_t)lv->w * (size_t)lv->h * OML_CELL_SIZE;
        render_elements(&T_OML_DANIM, file, off, lv->nd, "danims", out);
        off += (size_t)lv->nd * OML_DANIM_SIZE;
        render_elements(&T_OML_DRESSING, file, off, lv->nr, "dressings", out);
    }
}

UTEST(records_dump, DMP_0_index_present)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_open(&d));
    ASSERT_TRUE(d.n > 0);
    ASSERT_EQ(0, d.unknown);
    dump_close(&d);
}

UTEST(records_dump, DMP_1_index)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_open(&d));
    ASSERT_EQ(0, d.unknown);
    for (size_t i = 0; i < COUNT(KNOWN); i++) {
        EXPECT_TRUE_MSG(dump_find(&d, KNOWN[i].name) != NULL, KNOWN[i].name);
    }
    int prt = 0;
    int rol = 0;
    // [DR-1.0.1 #126] The sandbox's S1-S7.GSF (CP_126 DMP-1).
    int gsf = 0;
    // [DR-1.0.1 #265] Its 21 ART\*.INV and 5 ART\*.CYL (CP_265 DMP-1).
    int inv = 0;
    int cyl = 0;
    // [DR-1.0.1 #300] Its 12 ART\DNG*.OML and 28 ART\S*C*.IPC (CP_300 DMP-1).
    int oml = 0;
    int ipc = 0;
    for (int i = 0; i < d.n; i++) {
        const Entry *e = &d.e[i];
        prt += e->t == &T_PRT;
        rol += e->t == &T_ROL;
        size_t size = 0;
        uint8_t *file = entry_file(e, &size);
        ASSERT_TRUE_MSG(file != NULL, e->name);
        // [DR-1.0.1 #126]
        if (e->t == &T_WORLD) {
            gsf++;
            EXPECT_EQ((size_t)WORLD_GSF_SIZE, size);
            EXPECT_EQ(1, e->records);
            EXPECT_EQ(4782, e->rows);
        }
        size_t rec = (size_t)e->t->rec_size;
        cyl += e->t == &T_PAL_CYCLE;
        ipc += e->t == &T_IPC_POS; // [DR-1.0.1 #300]
        if (e->oml) {
            // [DR-1.0.1 #300] One record per filled slot, 9 + 3wh + 9nd + 5nr rows each.
            oml++;
            EXPECT_TRUE(e->t == &T_OML_LEVEL_HEADER && e->art && !e->single);
            EXPECT_EQ(OML_TABLE_SIZE, e->header);
            static OmlLevel levels[OML_SLOTS];
            int n = oml_levels(file, size, levels);
            EXPECT_TRUE_MSG(n > 0, e->name);
            EXPECT_EQ(n, e->records);
            int rows = 0;
            for (int k = 0; k < n; k++) {
                rows += oml_level_rows(&levels[k]);
            }
            EXPECT_EQ(rows, e->rows);
        } else if (e->head != NULL) {
            // [DR-1.0.1 #265] One structure: the header, then n > 0 whole lines; 3 + 4n rows.
            inv++;
            EXPECT_TRUE(e->head == &T_INV_HEADER && e->t == &T_INV_ITEM);
            EXPECT_EQ(6, e->header);
            EXPECT_TRUE(e->art && e->single);
            ASSERT_TRUE_MSG(size > (size_t)e->header, e->name);
            EXPECT_EQ(0u, (unsigned)((size - (size_t)e->header) % rec));
            int n = inv_lines(size);
            EXPECT_TRUE_MSG(n > 0, e->name);
            EXPECT_EQ(1, e->records);
            EXPECT_EQ(e->head->rows + n * e->t->rows, e->rows);
            EXPECT_EQ(3 + 4 * n, e->rows);
        } else if (e->offsets) {
            EXPECT_TRUE_MSG(e->records > 0 && (size_t)e->records * 16 <= size / 2, e->name);
            EXPECT_EQ(0u, (unsigned)(size % rec));
            EXPECT_EQ(e->records * 16 * e->t->rows, e->rows);
        } else {
            ASSERT_TRUE_MSG(size >= (size_t)e->header, e->name);
            EXPECT_EQ(0u, (unsigned)((size - (size_t)e->header) % rec));
            EXPECT_EQ((int)((size - (size_t)e->header) / rec), e->records);
            if (e->header == 2) {
                EXPECT_EQ(e->records, (int)(file[0] | file[1] << 8));
            }
            if (e->single) {
                EXPECT_EQ(1, e->records);
            }
            EXPECT_EQ(e->records * e->t->rows, e->rows);
        }
        if (e->pinned >= 0) {
            EXPECT_EQ(e->pinned, e->records);
        }
        EXPECT_TRUE_MSG(e->records > 0, e->name);
        free(file);
    }
    EXPECT_EQ(46, prt);
    EXPECT_EQ(6, rol);
    // [DR-1.0.1 #126]
    EXPECT_EQ(7, gsf);
    // [DR-1.0.1 #265]
    EXPECT_EQ(21, inv);
    EXPECT_EQ(5, cyl);
    // [DR-1.0.1 #300]
    EXPECT_EQ(12, oml);
    EXPECT_EQ(28, ipc);
    for (int s = 1; s <= 7; s++) {
        char name[16];
        snprintf(name, sizeof name, "S%d.GSF", s);
        EXPECT_TRUE_MSG(dump_find(&d, name) != NULL, name);
    }
    const Entry *pty = dump_find(&d, "DEFAULT.PTY");
    ASSERT_TRUE(pty != NULL);
    EXPECT_EQ(2572, pty->rows);
    dump_close(&d);
}

UTEST(records_dump, DMP_2_fields)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_open(&d));
    long compared = 0;
    long indexed = 0;
    for (int i = 0; i < d.n; i++) {
        const Entry *e = &d.e[i];
        indexed += e->records;
        size_t size = 0;
        uint8_t *file = entry_file(e, &size);
        ASSERT_TRUE_MSG(file != NULL, e->name);
        DumpRows dump;
        ASSERT_TRUE_MSG(dump_rows_load(e->name, &dump), e->name);
        ASSERT_EQ(e->rows, dump.n);
        int cursor = 0;
        bool ok = true;
        for (int ri = 0; ri < e->records && ok; ri++) {
            // [DR-1.0.1 #300] An .OML's records are its slots (CP_300 DMP-2).
            int r = entry_record_id(e, file, size, ri);
            Rows got = {0};
            render_record_sized(e, file, size, r, &got); // [DR-1.0.1 #265] an .INV's lines
            ASSERT_TRUE_MSG(got.n > 0, e->name);
            for (int k = 0; k < got.n && ok; k++, cursor++) {
                if (cursor >= dump.n || dump.row[cursor].record != r ||
                    strcmp(dump.row[cursor].path, got.row[k].path) != 0 ||
                    strcmp(dump.row[cursor].value, got.row[k].value) != 0) {
                    fprintf(stderr, "%s record %d: got %s = %s, dump %s\n", e->name, r,
                            got.row[k].path, got.row[k].value,
                            cursor < dump.n ? dump.row[cursor].path : "(no row)");
                    if (cursor < dump.n) {
                        fprintf(stderr, "  dump record %d value %s\n", dump.row[cursor].record,
                                dump.row[cursor].value);
                    }
                    ok = false;
                }
            }
            if (ok && cursor < dump.n && dump.row[cursor].record == r) {
                fprintf(stderr, "%s record %d: dump row %s has no rendered row\n", e->name, r,
                        dump.row[cursor].path);
                ok = false;
            }
            compared += ok;
            rows_free(&got);
        }
        EXPECT_TRUE_MSG(ok, e->name);
        EXPECT_TRUE_MSG(!ok || cursor == dump.n, e->name);
        dump_rows_free(&dump);
        free(file);
    }
    // Every record of every file compared, so the last of each too.
    EXPECT_TRUE(indexed > 0);
    EXPECT_EQ(indexed, compared);
    dump_close(&d);
}

// [DR-1.0.1 #300] One element table's n records from off on through its codec, into out at the
// same place; false when a write after its read differs.
static bool round_trip_elements(const Table *t, const uint8_t *file, size_t off, int n,
                                uint8_t *out)
{
    bool ok = true;
    size_t rec = (size_t)t->rec_size;
    for (int i = 0; i < n; i++) {
        size_t at = off + (size_t)i * rec;
        uint8_t *src = exact_copy(file + at, rec);
        uint8_t *s = codec_struct(t, src, 0x5A);
        uint8_t *dst = complement_of(src, rec);
        t->write(s, dst);
        ok = ok && memcmp(dst, src, rec) == 0;
        memcpy(out + at, dst, rec);
        free(dst);
        free(s);
        free(src);
    }
    return ok;
}

// [DR-1.0.1 #300] An .OML rebuilt from its table and the four codecs' writes of each level: the
// levels follow the table with no gap, the last ends at the file's end, and the bytes equal the
// file's (CP_300 DMP-3).
static bool oml_round_trip(const Entry *e, const uint8_t *file, size_t size)
{
    static OmlLevel levels[OML_SLOTS];
    int n = oml_levels(file, size, levels);
    if (n <= 0) {
        fprintf(stderr, "%s: no level\n", e->name);
        return false;
    }
    uint8_t *out = complement_of(file, size);
    memcpy(out, file, OML_TABLE_SIZE);
    bool ok = true;
    size_t pos = OML_TABLE_SIZE;
    for (int k = 0; k < n && ok; k++) {
        const OmlLevel *lv = &levels[k];
        if (lv->off != pos || lv->off + lv->size > size) {
            fprintf(stderr, "%s slot %d: at %zu, the previous level ends at %zu\n", e->name,
                    lv->slot, lv->off, pos);
            ok = false;
            break;
        }
        size_t off = lv->off;
        ok = round_trip_elements(&T_OML_LEVEL_HEADER, file, off, 1, out) && ok;
        off += OML_LEVEL_HEADER_SIZE;
        ok = round_trip_elements(&T_OML_CELL, file, off, lv->w * lv->h, out) && ok;
        off += (size_t)lv->w * (size_t)lv->h * OML_CELL_SIZE;
        ok = round_trip_elements(&T_OML_DANIM, file, off, lv->nd, out) && ok;
        off += (size_t)lv->nd * OML_DANIM_SIZE;
        ok = round_trip_elements(&T_OML_DRESSING, file, off, lv->nr, out) && ok;
        pos = lv->off + lv->size;
    }
    if (ok && pos != size) {
        fprintf(stderr, "%s: %zu bytes after the last level\n", e->name, size - pos);
        ok = false;
    }
    ok = ok && memcmp(out, file, size) == 0;
    free(out);
    return ok;
}

UTEST(records_dump, DMP_3_round_trips)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_open(&d));
    for (int i = 0; i < d.n; i++) {
        const Entry *e = &d.e[i];
        size_t size = 0;
        uint8_t *file = entry_file(e, &size);
        ASSERT_TRUE_MSG(file != NULL, e->name);
        // [DR-1.0.1 #300] An .OML level by level (CP_300 DMP-3).
        if (e->oml) {
            EXPECT_TRUE_MSG(oml_round_trip(e, file, size), e->name);
            free(file);
            continue;
        }
        const Table *t = e->t;
        size_t rec = (size_t)t->rec_size;
        int n = (int)((size - (size_t)e->header) / rec);
        ASSERT_TRUE_MSG(n > 0, e->name);
        uint8_t *out = complement_of(file, size);
        memcpy(out, file, (size_t)e->header);
        bool ok = true;
        // [DR-1.0.1 #265] An .INV's header through its own codec (CP_265 DMP-3).
        if (e->head != NULL) {
            uint8_t *src = exact_copy(file, (size_t)e->head->rec_size);
            uint8_t *s = codec_struct(e->head, src, 0x5A);
            uint8_t *dst = complement_of(src, (size_t)e->head->rec_size);
            e->head->write(s, dst);
            ok = memcmp(dst, src, (size_t)e->head->rec_size) == 0;
            memcpy(out, dst, (size_t)e->head->rec_size);
            free(dst);
            free(s);
            free(src);
        }
        for (int r = 0; r < n; r++) {
            size_t off = (size_t)e->header + (size_t)r * rec;
            uint8_t *src = exact_copy(file + off, rec);
            uint8_t *s = codec_struct(t, src, 0x5A);
            uint8_t *dst = complement_of(src, rec);
            t->write(s, dst);
            if (memcmp(dst, src, rec) != 0) {
                fprintf(stderr, "%s record %d: the write after the read differs\n", e->name, r);
                ok = false;
            }
            memcpy(out + off, dst, rec);
            free(dst);
            free(s);
            free(src);
        }
        EXPECT_TRUE_MSG(ok, e->name);
        EXPECT_TRUE_MSG(memcmp(out, file, size) == 0, e->name);
        if (strcmp(e->name, "DEFAULT.PTY") == 0) {
            EXPECT_EQ((size_t)5290, size);
        }
        free(out);
        free(file);
    }
    dump_close(&d);
}

UTEST(records_dump, DMP_4_offset_dat)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_open(&d));
    const Entry *e = dump_find(&d, "OFFSET.DAT");
    ASSERT_TRUE(e != NULL);
    size_t size = 0;
    uint8_t *file = entry_file(e, &size);
    ASSERT_TRUE(file != NULL);
    ASSERT_EQ((size_t)5000, size);
    DumpRows dump;
    ASSERT_TRUE(dump_rows_load(e->name, &dump));
    int dumped = e->records * 16;
    ASSERT_EQ(160, dumped);
    ASSERT_EQ(2 * dumped, dump.n);
    bool negative = false;
    for (int i = 0; i < (int)(size / 2); i++) {
        uint8_t *src = exact_copy(file + 2 * i, 2);
        SHIP_OFFSET *so = (SHIP_OFFSET *)codec_struct(&T_SHIP_OFFSET, src, 0x5A);
        if (i < dumped) {
            char p0[16];
            char p1[16];
            snprintf(p0, sizeof p0, "[%d][0]", i % 16);
            snprintf(p1, sizeof p1, "[%d][1]", i % 16);
            const DumpRow *rx = &dump.row[2 * i];
            const DumpRow *ry = &dump.row[2 * i + 1];
            ASSERT_EQ(i / 16, rx->record);
            ASSERT_EQ(i / 16, ry->record);
            ASSERT_STREQ(p0, rx->path);
            ASSERT_STREQ(p1, ry->path);
            ASSERT_EQ(atoi(rx->value), (int)so->dx);
            ASSERT_EQ(atoi(ry->value), (int)so->dy);
            negative = negative || so->dx < 0 || so->dy < 0;
        } else {
            ASSERT_EQ(0, (int)so->dx);
            ASSERT_EQ(0, (int)so->dy);
        }
        uint8_t *dst = complement_of(src, 2);
        world_ship_offset_write(so, dst);
        ASSERT_EQ(0, memcmp(dst, src, 2));
        free(dst);
        free(so);
        free(src);
    }
    EXPECT_TRUE(negative);
    // The boundary rows: 159 is dump record 9's [15], 160 the first padding.
    EXPECT_EQ(9, dump.row[2 * 159].record);
    EXPECT_STREQ("[15][0]", dump.row[2 * 159].path);
    SHIP_OFFSET so;
    world_ship_offset_read(file + 2 * 159, &so);
    EXPECT_EQ(atoi(dump.row[2 * 159].value), (int)so.dx);
    EXPECT_EQ(atoi(dump.row[2 * 159 + 1].value), (int)so.dy);
    world_ship_offset_read(file + 2 * 160, &so);
    EXPECT_EQ(0, (int)so.dx);
    EXPECT_EQ(0, (int)so.dy);
    dump_rows_free(&dump);
    free(file);
    dump_close(&d);
}

// The dump's value at record r, path; NULL when absent.
static const char *dump_value(const DumpRows *dump, int r, const char *path)
{
    for (int i = 0; i < dump->n; i++) {
        if (dump->row[i].record == r && strcmp(dump->row[i].path, path) == 0) {
            return dump->row[i].value;
        }
    }
    return NULL;
}

// The codec's value of path in record r of a file.
static void codec_value(const Entry *e, const uint8_t *file, int r, const char *path, char *out,
                        size_t size)
{
    Rows rows = {0};
    render_record(e, file, r, &rows);
    out[0] = '\0';
    for (int i = 0; i < rows.n; i++) {
        if (strcmp(rows.row[i].path, path) == 0) {
            snprintf(out, size, "%s", rows.row[i].value);
        }
    }
    rows_free(&rows);
}

UTEST(records_dump, DMP_5_non_vacuity)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_open(&d));
    static const struct {
        const char *file;
        const char *path;
    } cases[] = {{"ITEMS.ITM", "name"}, {"MONSTERS.CHR", "next"}, {"SHIPS.SHI", "party"}};
    for (size_t c = 0; c < COUNT(cases); c++) {
        const Entry *e = dump_find(&d, cases[c].file);
        ASSERT_TRUE(e != NULL);
        size_t size = 0;
        uint8_t *file = entry_file(e, &size);
        ASSERT_TRUE(file != NULL);
        DumpRows dump;
        ASSERT_TRUE(dump_rows_load(e->name, &dump));
        const char *want = dump_value(&dump, 0, cases[c].path);
        ASSERT_TRUE(want != NULL);
        if (c == 0) {
            // A string with nonzero stale bytes after its NUL.
            size_t n = strlen(want);
            ASSERT_EQ((size_t)62, n);
            size_t nul = n;
            bool stale = false;
            for (size_t i = 0; i + 1 < n; i += 2) {
                bool zero = want[i] == '0' && want[i + 1] == '0';
                if (zero && nul == n) {
                    nul = i;
                } else if (!zero && nul < n) {
                    stale = true;
                }
            }
            ASSERT_TRUE(nul < n);
            ASSERT_TRUE(stale);
        } else {
            ASSERT_STRNE("0000:0000", want);
        }
        char got[VALUE_LEN];
        codec_value(e, file, 0, cases[c].path, got, sizeof got);
        EXPECT_STREQ(want, got);
        dump_rows_free(&dump);
        free(file);
    }
    dump_close(&d);
}

// The dump's rows of record r whose path starts with prefix, and the codec's, are equal and n.
static bool prefix_rows_same(const Entry *e, const uint8_t *file, const DumpRows *dump, int r,
                             const char *prefix, int n)
{
    Rows got = {0};
    Rows all = {0};
    Rows want = {0};
    render_record(e, file, r, &all);
    size_t len = strlen(prefix);
    for (int i = 0; i < all.n; i++) {
        if (strncmp(all.row[i].path, prefix, len) == 0) {
            rows_add(&got, all.row[i].path, all.row[i].value);
        }
    }
    for (int i = 0; i < dump->n; i++) {
        if (dump->row[i].record == r && strncmp(dump->row[i].path, prefix, len) == 0) {
            rows_add(&want, dump->row[i].path, dump->row[i].value);
        }
    }
    bool ok = want.n == n && rows_same(prefix, &got, &want);
    if (want.n != n) {
        fprintf(stderr, "%s %s: %d dump rows, want %d\n", e->name, prefix, want.n, n);
    }
    rows_free(&got);
    rows_free(&all);
    rows_free(&want);
    return ok;
}

UTEST(records_dump, DMP_6_element_codecs)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_open(&d));
    const Entry *pty = dump_find(&d, "DEFAULT.PTY");
    const Entry *shi = dump_find(&d, "SHIPS.SHI");
    ASSERT_TRUE(pty != NULL);
    ASSERT_TRUE(shi != NULL);
    size_t size = 0;
    uint8_t *file = entry_file(pty, &size);
    ASSERT_TRUE(file != NULL);
    DumpRows dump;
    ASSERT_TRUE(dump_rows_load(pty->name, &dump));
    EXPECT_TRUE(prefix_rows_same(pty, file, &dump, 0, "records[9].", 254));
    dump_rows_free(&dump);
    free(file);
    file = entry_file(shi, &size);
    ASSERT_TRUE(file != NULL);
    ASSERT_TRUE(dump_rows_load(shi->name, &dump));
    ASSERT_EQ(13, shi->records);
    EXPECT_TRUE(prefix_rows_same(shi, file, &dump, 12, "slots[9].", 9));
    dump_rows_free(&dump);
    free(file);
    dump_close(&d);
}

// [DR-1.0.1 #126] DMP-7 (CP_126): the saves' values the codec must reach, equal to the dump's: S1's
// ship name (a NUL, then stale bytes), the two far pointers' runtime addresses, the cargo job's and
// the mission's first fields, the last byte of the .GSF, and S4's nav_blink_tick, nonzero at
// +33F3h (the dump's one nonzero value past the game block).
UTEST(records_dump, DMP_7_saves_non_vacuity)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_open(&d));
    static const struct {
        const char *file;
        const char *path;
        const char *value; // NULL: any; the codec's must equal the dump's
    } cases[] = {
        {"S1.GSF", "game.ship.name", NULL},           {"S1.GSF", "game.ship.party", "36e2:8b43"},
        {"S1.GSF", "game.ship.weapons", "68a0:03d6"}, {"S1.GSF", "game.cargo_job_fee", NULL},
        {"S1.GSF", "game.mission_reward", NULL},      {"S1.GSF", "enemy_crew.unknown_6ad7", NULL},
        {"S4.GSF", "nav_blink_tick", "64725"},
    };
    for (size_t c = 0; c < COUNT(cases); c++) {
        const Entry *e = dump_find(&d, cases[c].file);
        ASSERT_TRUE_MSG(e != NULL, cases[c].file);
        ASSERT_TRUE(e->t == &T_WORLD);
        size_t size = 0;
        uint8_t *file = entry_file(e, &size);
        ASSERT_TRUE(file != NULL);
        ASSERT_EQ((size_t)WORLD_GSF_SIZE, size);
        DumpRows dump;
        ASSERT_TRUE(dump_rows_load(e->name, &dump));
        const char *want = dump_value(&dump, 0, cases[c].path);
        ASSERT_TRUE_MSG(want != NULL, cases[c].path);
        if (cases[c].value != NULL) {
            ASSERT_STREQ(cases[c].value, want);
        }
        if (c == 0) {
            // 31 bytes: text, a NUL, then nonzero stale bytes.
            size_t n = strlen(want);
            ASSERT_EQ((size_t)62, n);
            size_t nul = n;
            bool stale = false;
            for (size_t i = 0; i + 1 < n; i += 2) {
                bool zero = want[i] == '0' && want[i + 1] == '0';
                if (zero && nul == n) {
                    nul = i;
                } else if (!zero && nul < n) {
                    stale = true;
                }
            }
            ASSERT_TRUE(nul > 0 && nul < n);
            ASSERT_TRUE(stale);
        }
        if (c == COUNT(cases) - 1) {
            ASSERT_EQ(64725u, (unsigned)model_get(file + 0x33F3, 4));
        }
        char got[VALUE_LEN];
        codec_value(e, file, 0, cases[c].path, got, sizeof got);
        EXPECT_STREQ(want, got);
        dump_rows_free(&dump);
        free(file);
    }
    dump_close(&d);
}

// [DR-1.0.1 #265] DMP-8 (CP_265): C9's records against the dump at values a wrong codec misses:
// STR10.INV's last line, 38 (no lines[39]. row: the walk ends at the last line, not one early or
// late); WRH6.INV's count of 256 (a low-byte read gives 0); WRH2.INV's chance 250 (a signed read
// gives -6); DRY2.INV's sells 145; PORT30.CYL record 1's first 48, not record 0's 128 (the second
// record read from its own bytes). [DR-1.0.1 #300] C10's records (CP_300 DMP-8): DNG98's cell 185
// in slots 0 and 129 (1 and 36: the second level's own bytes); DNG5's dressings[51], its last;
// DNG0's two hex spans and dressing count; DNG3's tile set 1; S10C0's unused_4 -127 (a u16 read
// gives 65409); S99C1's record 31's x 16 against record 0's 27, and no record 32.
UTEST(records_dump, DMP_8_stock_and_cycling)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_open(&d));
    static const struct {
        const char *file;
        int record;
        const char *path;
        const char *value; // NULL: any; the codec's must equal the dump's
    } cases[] = {
        {"STR10.INV", 0, "lines[38].id", NULL},
        {"WRH6.INV", 0, "lines[1].count", "256"},
        {"WRH2.INV", 0, "lines[6].chance", "250"},
        {"DRY2.INV", 0, "header.sells", "145"},
        {"PORT30.CYL", 0, "first", "128"},
        {"PORT30.CYL", 1, "first", "48"},
        // [DR-1.0.1 #300] CP_300 DMP-8.
        {"DNG98.OML", 0, "cells[185].tile", "1"},
        {"DNG98.OML", 129, "cells[185].tile", "36"},
        {"DNG5.OML", 0, "dressings[51].x", "15"},
        {"DNG5.OML", 0, "dressings[51].y", "9"},
        {"DNG5.OML", 0, "dressings[51].dx", "4"},
        {"DNG5.OML", 0, "dressings[51].dy", "2"},
        {"DNG5.OML", 0, "dressings[51].entry", "13"},
        {"DNG0.OML", 0, "header.unknown_7", "810000"},
        {"DNG0.OML", 0, "header.editor_pointers", "000000000400ad240400c524"},
        {"DNG0.OML", 0, "header.dressing_count", "41"},
        {"DNG3.OML", 0, "header.tile_set", "1"},
        {"S10C0.IPC", 0, "unused_4", "-127"},
        {"S99C1.IPC", 0, "x", "27"},
        {"S99C1.IPC", 31, "x", "16"},
    };
    for (size_t c = 0; c < COUNT(cases); c++) {
        const Entry *e = dump_find(&d, cases[c].file);
        ASSERT_TRUE_MSG(e != NULL, cases[c].file);
        size_t size = 0;
        uint8_t *file = entry_file(e, &size);
        ASSERT_TRUE(file != NULL);
        DumpRows dump;
        ASSERT_TRUE(dump_rows_load(e->name, &dump));
        const char *want = dump_value(&dump, cases[c].record, cases[c].path);
        ASSERT_TRUE_MSG(want != NULL, cases[c].path);
        if (cases[c].value != NULL) {
            ASSERT_STREQ(cases[c].value, want);
        }
        Rows rows = {0};
        render_record_sized(e, file, size, cases[c].record, &rows);
        const char *got = NULL;
        for (int i = 0; i < rows.n; i++) {
            if (strcmp(rows.row[i].path, cases[c].path) == 0) {
                got = rows.row[i].value;
            }
        }
        ASSERT_TRUE_MSG(got != NULL, cases[c].path);
        EXPECT_STREQ(want, got);
        if (c == 0) {
            // The 39th line is the last: no lines[39]. row in the dump or the codec's.
            EXPECT_EQ(39, inv_lines(size));
            EXPECT_TRUE(dump_value(&dump, 0, "lines[39].id") == NULL);
            EXPECT_STREQ("lines[38].minimum", rows.row[rows.n - 1].path);
            EXPECT_EQ(dump.n, rows.n);
        }
        // [DR-1.0.1 #300] DNG98's two levels, 3897 rows each, the second read from its own bytes;
        // DNG5's 52nd dressing its last; S10C0's unused_4 signed; S99C1's 32nd record its last.
        if (strcmp(cases[c].file, "DNG98.OML") == 0) {
            EXPECT_EQ(2, e->records);
            EXPECT_EQ(2 * 3897, e->rows);
            EXPECT_EQ(3897, rows.n);
        }
        if (strcmp(cases[c].file, "DNG5.OML") == 0) {
            EXPECT_TRUE(dump_value(&dump, 0, "dressings[52].x") == NULL);
            EXPECT_STREQ("dressings[51].entry", rows.row[rows.n - 1].path);
            EXPECT_EQ(dump.n, rows.n);
        }
        if (strcmp(cases[c].file, "S10C0.IPC") == 0) {
            EXPECT_EQ(65409u, (unsigned)model_get(file + 4, 2));
        }
        if (strcmp(cases[c].file, "S99C1.IPC") == 0) {
            EXPECT_EQ(32, e->records);
            EXPECT_TRUE(dump_value(&dump, 32, "x") == NULL);
        }
        rows_free(&rows);
        dump_rows_free(&dump);
        free(file);
    }
    dump_close(&d);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
