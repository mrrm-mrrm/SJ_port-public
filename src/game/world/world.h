// [DR-1.0.1 #27] [DR-1.0.1 #95] [DR-1.0.1 #126] [DR-1.0.1 #265] [DR-1.0.1 #300] Public header of
// module game/world: record types and their codecs, the World, entity ids, owners (TA-1.0.1 §3,
// §4.7). Empty until its slice adds declarations (AD-7). C4 (#95) adds TA-1.0.1.4 §4.2: the records
// of SJ_decomp annotations/types/core.h and platform.h (PREFS) as port types (AD-3) and their byte
// codecs, port-only pure functions. C5 (#126) adds TA-1.0.1.5 §4.2: SF3's records, the World
// g_world with its .GSF codec and owners, world_reset, and g_party, defined here from C5 (C4 AD-4).
// C9 (#265) adds TA-1.0.1.9 §4.2: INV_HEADER, INV_ITEM and PAL_CYCLE with their codecs (coding plan
// CP_265 D-8). C10 (#300) adds TA-1.0.1.10 §4.2: OML_LEVEL_HEADER, OML_CELL, OML_DANIM,
// OML_DRESSING and IPC_POS with their codecs (coding plan CP_300 D-8).
#ifndef SJ_GAME_WORLD_WORLD_H
#define SJ_GAME_WORLD_WORLD_H

#include <stdint.h>

// [DR-1.0.1 #126] POINT and INPUT_EVENT, inside the World (TA-1.0.1.5 §4.2, AD-1).
#include "engine/draw/draw.h"
#include "engine/input/input.h"
#include "engine/util/util.h"

// [DR-1.0.1 #95] TA-1.0.1.4 §4.2: each record's size in bytes, in the files and in the original's
// memory.
enum {
    ITEM_SIZE = 0x88,
    CHARACTER_SIZE = 0x20C,
    PARTY_SIZE = 0x14AA,
    SHIP_SIZE = 0x19E,
    CARGO_SIZE = 0x5D,
    ROL_SIZE = 0x2A,
    PRT_SIZE = 0x98,
    SHIP_OFFSET_SIZE = 2,
    PREFS_SIZE = 8,
    // [DR-1.0.1 #274] SHIPW.SWD's record, a SHIP's slot element (TA-1.0.1 §4.7; CP_274 D-12).
    SHIP_SLOT_SIZE = 14
};

// [DR-1.0.1 #95] The records (TA-1.0.1.4 AD-3): every field of core.h's and platform.h's records
// under its name and in its order, with TA-1.0.1 §4.1's widths (int int16_t, uint uint16_t, long
// int32_t, uchar uint8_t, a numeric char int8_t). A char[n] string keeps all n bytes, the stale
// bytes after its NUL included; an unknown span is a uint8_t array; a far pointer is the uint32_t
// of the 4 bytes read. The +offsets are the record's in its file, never this struct's layout: only
// the codecs below turn one into the other.

// ITM.md: one magic effect of an item.
typedef struct ITEM_EFFECT {
    uint8_t unknown_0[2]; /* +0 */
    uint8_t effect;       /* +2 spell-effect number, 0 = none */
    uint8_t flags;        /* +3 */
} ITEM_EFFECT;

// ITM.md: an item, spell or ship weapon.
typedef struct ITEM {
    ITEM_EFFECT effects[5];  /* +00 */
    DICE damage_sm;          /* +14 */
    uint8_t pad_17;          /* +17 */
    DICE damage_l;           /* +18 */
    uint8_t pad_1b;          /* +1B */
    int16_t range[3];        /* +1C */
    uint16_t xp_value;       /* +22 */
    uint16_t weight;         /* +24 */
    uint16_t flags;          /* +26 */
    int16_t id;              /* +28 */
    uint16_t unknown_2a;     /* +2A */
    uint16_t race_mask;      /* +2C */
    uint16_t alignment_mask; /* +2E */
    uint16_t class_mask;     /* +30 */
    uint16_t slayer_mask;    /* +32 */
    int32_t price;           /* +34 */
    int8_t ship_hit;         /* +38 */
    uint8_t attacks;         /* +39 */
    uint8_t reload;          /* +3A */
    int8_t fired_sec;        /* +3B */
    int8_t fired_min;        /* +3C */
    uint8_t unknown_3d[2];   /* +3D */
    uint8_t unknown_3f;      /* +3F */
    uint8_t charges;         /* +40 */
    int8_t quantity;         /* +41 */
    uint8_t type;            /* +42 */
    uint8_t traits;          /* +43 */
    uint8_t use;             /* +44 */
    int8_t ac_base;          /* +45 */
    int8_t ac_magic;         /* +46 */
    uint8_t durability;      /* +47 */
    uint8_t hit_bonus;       /* +48 */
    uint8_t slayer_bonus;    /* +49 */
    char name[31];           /* +4A */
    char generic_name[31];   /* +69 */
} ITEM;

// CHR.md: a condition slot.
typedef struct CONDITION {
    uint8_t code;     /* +0 */
    uint8_t duration; /* +1 */
} CONDITION;

// CHR.md: an attack slot.
typedef struct ATTACK {
    DICE damage;          /* +0 */
    uint8_t pad_3;        /* +3 */
    uint16_t flags_a;     /* +4 */
    uint16_t flags_b;     /* +6 */
    uint16_t flags_c;     /* +8 */
    uint8_t unknown_a[2]; /* +A */
    uint8_t chance;       /* +C */
    uint8_t unknown_d;    /* +D */
} ATTACK;

// CHR.md: a character, crew member or monster. `next` is the far pointer of the original's chain,
// kept as its bytes.
// [maintenance #389] The fields keep the original's order (TA-1.0.1.4 AD-3), whose 4 padding
// bytes stay.
// NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding)
typedef struct CHARACTER {
    int16_t id;                   /* +00 */
    int16_t fixed_hp;             /* +02 */
    uint16_t creature_bits;       /* +04 */
    uint16_t foe_bits;            /* +06 */
    int16_t hp;                   /* +08 */
    int16_t hp_max;               /* +0A */
    int16_t hp_copy;              /* +0C */
    uint8_t unknown_0e[2];        /* +0E */
    int16_t identify_used;        /* +10 */
    uint8_t unknown_12[12];       /* +12 */
    int32_t xp;                   /* +1E */
    uint8_t unknown_22[24];       /* +22 */
    int32_t xp_copy;              /* +3A */
    uint8_t unknown_3e[24];       /* +3E */
    int32_t gold;                 /* +56 */
    int32_t xp_value;             /* +5A */
    uint16_t immunity;            /* +5E */
    uint16_t resistance;          /* +60 */
    int16_t item_ids[16];         /* +62 */
    int16_t thac0;                /* +82 */
    CONDITION conditions[10];     /* +84 */
    DICE hit_dice;                /* +98 */
    uint8_t pad_9b;               /* +9B */
    ATTACK attacks[3];            /* +9C */
    uint8_t unknown_c6[98];       /* +C6 */
    uint32_t next;                /* +128 far pointer */
    char name[26];                /* +12C */
    uint8_t race;                 /* +146 */
    uint8_t gender;               /* +147 */
    uint8_t abilities[6];         /* +148 */
    uint8_t unknown_14e[2];       /* +14E */
    uint8_t abilities2[6];        /* +150 */
    uint8_t unknown_156[2];       /* +156 */
    uint8_t abilities3[6];        /* +158 */
    uint8_t unknown_15e[2];       /* +15E */
    uint8_t class_bits;           /* +160 */
    uint8_t unknown_161[6];       /* +161 */
    uint8_t alignment;            /* +167 */
    uint8_t unknown_168;          /* +168 */
    uint8_t move_mode;            /* +169 */
    uint8_t unknown_16a[2];       /* +16A */
    uint8_t move;                 /* +16C */
    uint8_t move_alt;             /* +16D */
    uint8_t unknown_16e[2];       /* +16E */
    uint8_t small;                /* +170 */
    int8_t ac_bonus;              /* +171 */
    uint8_t unknown_172;          /* +172 */
    int8_t prestige;              /* +173 */
    uint8_t unknown_174[5];       /* +174 */
    uint8_t magic_resistance;     /* +179 */
    uint8_t hit_plus_needed;      /* +17A */
    uint8_t save_bonus[5];        /* +17B */
    uint8_t level;                /* +180 */
    uint8_t unknown_181[7];       /* +181 */
    uint8_t spell_lock;           /* +188 */
    uint8_t mage_memorized[69];   /* +189 */
    uint8_t cleric_memorized[37]; /* +1CE */
    uint8_t mage_spellbook[9];    /* +1F3 */
    uint8_t cleric_spells[9];     /* +1FC */
    uint8_t ai;                   /* +205 */
    uint8_t attack_count;         /* +206 */
    uint8_t icon;                 /* +207 */
    uint8_t unknown_208;          /* +208 */
    uint8_t exc_str[3];           /* +209 */
} CHARACTER;

// CHR.md "The party file": the party block, the whole of DEFAULT.PTY. `sailor_chain` is a far
// pointer kept as its bytes.
typedef struct PARTY {
    int16_t unknown_00;        /* +00 */
    int16_t officers_alive;    /* +02 */
    int16_t crew_alive;        /* +04 */
    int16_t gunners_needed;    /* +06 */
    int16_t gunners;           /* +08 */
    int16_t spare_crew;        /* +0A */
    int16_t sailing_crew;      /* +0C */
    int16_t encounter_crew;    /* +0E */
    int16_t sailor_count;      /* +10 */
    int32_t unknown_12;        /* +12 */
    uint32_t sailor_chain;     /* +16 far pointer */
    int32_t unknown_1a;        /* +1A */
    CHARACTER crew[10];        /* +1E */
    uint8_t position_level[6]; /* +1496 */
    uint8_t position_thac0[6]; /* +149C */
    uint8_t crew_positions[6]; /* +14A2 */
    uint8_t avg_level;         /* +14A8 */
    uint8_t unknown_14a9;      /* +14A9 */
} PARTY;

// SHI.md: a ship weapon slot.
typedef struct SHIP_SLOT {
    int16_t item;      /* +0 */
    int16_t lob;       /* +2 */
    int16_t x, y;      /* +4 */
    int16_t crew;      /* +8 */
    uint8_t group;     /* +A */
    uint8_t unknown_b; /* +B */
    uint8_t mode;      /* +C */
    uint8_t unknown_d; /* +D */
} SHIP_SLOT;

// SHI.md: a ship. `party` and `weapons` are far pointers kept as their bytes. `weapons_items` is
// the port's own member (AD-3), after core.h's fields: ship_load (T-1.3) points it at the ship's
// ITEM[10]; the codecs neither read nor write it.
typedef struct SHIP {
    int16_t tonnage;         /* +00 */
    int16_t length, width;   /* +02 */
    int16_t air;             /* +06 */
    int16_t cargo_capacity;  /* +08 */
    int16_t cargo_load;      /* +0A */
    uint8_t unknown_0c[198]; /* +0C */
    int16_t hull;            /* +D2 */
    int16_t hull_max;        /* +D4 */
    SHIP_SLOT slots[10];     /* +D6 */
    uint8_t unknown_162[2];  /* +162 */
    uint8_t maneuver_base;   /* +164 */
    uint8_t unknown_165[3];  /* +165 */
    uint32_t party;          /* +168 far pointer */
    uint32_t weapons;        /* +16C far pointer */
    char name[31];           /* +170 */
    uint8_t type;            /* +18F */
    uint8_t crew_min;        /* +190 */
    uint8_t crew_max;        /* +191 */
    uint8_t crew;            /* +192 */
    uint8_t air_quality;     /* +193 */
    uint8_t maneuver;        /* +194 */
    uint8_t speed;           /* +195 */
    uint8_t unknown_196;     /* +196 */
    uint8_t landing;         /* +197 */
    uint8_t ram_type;        /* +198 */
    uint8_t options;         /* +199 */
    uint8_t gunnery;         /* +19A */
    uint8_t hull_material;   /* +19B */
    uint8_t helm;            /* +19C */
    uint8_t picture;         /* +19D */
    ITEM *weapons_items;     /* port-only: not in the record */
} SHIP;

// CRG.md: a cargo record.
typedef struct CARGO {
    int16_t id;              /* +00 */
    int16_t item;            /* +02 */
    uint16_t quantity;       /* +04 */
    uint16_t amount;         /* +06 */
    int32_t price;           /* +08 */
    int16_t port_percent[6]; /* +0C */
    uint8_t unknown_18[6];   /* +18 */
    char name[31];           /* +1E */
    char container[31];      /* +3D */
    uint8_t kind;            /* +5C */
} CARGO;

// ROL.md: a port's ledger.
typedef struct ROL {
    uint8_t marque;      /* +00 */
    uint8_t base[5];     /* +01 */
    uint8_t cargo_jobs;  /* +06 */
    uint8_t rumors;      /* +07 */
    uint8_t sailors;     /* +08 */
    uint8_t officers;    /* +09 */
    uint8_t jobs;        /* +0A */
    uint8_t loan_months; /* +0B */
    int16_t month_year;  /* +0C */
    int16_t month_day;   /* +0E */
    int16_t week_year;   /* +10 */
    int16_t week_day;    /* +12 */
    int16_t moorage_tax; /* +14 */
    int16_t air_tax;     /* +16 */
    int16_t cargo_tax;   /* +18 */
    int32_t taxes_owed;  /* +1A */
    int32_t loan;        /* +1E */
    int32_t deposit;     /* +22 */
    DICE sailor_dice;    /* +26 */
    uint8_t unknown_29;  /* +29 */
} ROL;

// LOCATIONS.md: one button slot of a .prt file.
typedef struct PRT_BUTTON {
    int16_t button; /* +0 */
    int16_t action; /* +2 */
    int16_t number; /* +4 */
} PRT_BUTTON;

// LOCATIONS.md: a port or building screen, <name>.prt.
typedef struct PRT {
    int16_t port;           /* +00 */
    char name[50];          /* +02 */
    uint8_t unused_34[40];  /* +34 */
    PRT_BUTTON buttons[10]; /* +5C */
} PRT;

// SMALL.md "OFFSET.DAT and YOFFSET.DAT": one bearing of an OFFSET.DAT record.
typedef struct SHIP_OFFSET {
    int8_t dx; /* +0 */
    int8_t dy; /* +1 */
} SHIP_OFFSET;

// platform.h, docs/game/preferences.md: the settings block, the whole of PREFS.DAT.
typedef struct PREFS {
    uint8_t music;        /* +00 */
    uint8_t sound;        /* +01 */
    uint8_t button_anims; /* +02 */
    uint8_t hp_bars;      /* +03 */
    int16_t difficulty;   /* +04 */
    int16_t combat_delay; /* +06 */
} PREFS;

// [DR-1.0.1 #265] TA-1.0.1.9 §4.2, AD-3 (TA-1.0.1 §4.7: the formats' first reader; coding plan
// CP_265 D-8): the shops' stock files and the palette-cycling file, with each one's size.
enum { INV_HEADER_SIZE = 6, INV_ITEM_SIZE = 6, PAL_CYCLE_SIZE = 6 };

// LOCATIONS.md "INV": the header of a shop's <base><n>.inv (inv_header_read, OVL28:0000).
typedef struct INV_HEADER {
    uint8_t unused_00[4]; /* +0 0 in every file; never read */
    uint8_t sells;        /* +4 what shop_sell buys (01h, 02h-20h, 10h, 40h, 80h) */
    uint8_t items;        /* +5 0 cargo, 1 items */
} INV_HEADER;

// LOCATIONS.md "INV": one stock line, line i at 6 + 6i (inv_item_read, OVL28:0078).
typedef struct INV_ITEM {
    int16_t id;      /* +0 the cargo.crg (an item shop: items.itm) record */
    int16_t count;   /* +2 in stock; 0 is not listed */
    uint8_t chance;  /* +4 % that the weekly restock changes the count */
    uint8_t minimum; /* +5 a count below it becomes minimum + rand(10) at the restock */
} INV_ITEM;

// MDA.md "Palette": a .cyl file's palette-cycling record (pal_cycle_load, CODE_196B:0000).
typedef struct PAL_CYCLE {
    uint8_t mode;  /* +0 0 off; 1 the colours one entry up; any other value one entry down */
    uint8_t first; /* +1 the range's first g_palette entry */
    uint8_t last;  /* +2 its last entry */
    uint8_t delay; /* +3 ticks between steps, less 1 */
    uint16_t next; /* +4 g_timer_ticks of the next step */
} PAL_CYCLE;

// [DR-1.0.1 #300] TA-1.0.1.10 §4.2 (TA-1.0.1 §4.7: the formats' first reader; coding plan CP_300
// D-8): a deck map's level, its cells, animated dressings and dressings (SJ_decomp
// docs/formats/OML.md), and a start position (LOCATIONS.md "IPC"), with each one's size.
enum {
    OML_LEVEL_HEADER_SIZE = 22,
    OML_CELL_SIZE = 3,
    OML_DANIM_SIZE = 13,
    OML_DRESSING_SIZE = 9,
    IPC_POS_SIZE = 6
};

// OML.md: a level's header, at the slot table's offset in dng<n>.oml (oml_level_read).
typedef struct OML_LEVEL_HEADER {
    uint8_t tile_set;            /* +00 tile<n>.lib */
    uint8_t dress_set;           /* +01 dress<n>.lib */
    uint8_t tnm_set;             /* +02 tnm<n>.lib */
    uint8_t danim_count;         /* +03 */
    uint8_t dressing_count;      /* +04 */
    uint8_t width;               /* +05 cells */
    uint8_t height;              /* +06 */
    uint8_t unknown_7[3];        /* +07 81 00 00 or 00 01 00; never read */
    uint8_t editor_pointers[12]; /* +0A the map editor's three stale pointers; skipped */
} OML_LEVEL_HEADER;

// OML.md: one cell of a level, width x height of them row by row after the header.
typedef struct OML_CELL {
    uint8_t tile;  /* +0 tile<set>.lib image */
    uint8_t flags; /* +1 1 blocks, 2 door, 4 visible, 8 stairs, 10h locked or see-through, 20h open
                      or up, 40h always seen, 80h in sight this pass */
    uint8_t area;  /* +2 area (room) number, 0 none */
} OML_CELL;

// OML.md: an animated dressing, danim_count of them after the cells; also the fight's own
// animations (OtcState.spell_anim, anim10, anim11).
typedef struct OML_DANIM {
    uint8_t delay;       /* +0 ticks between frames */
    uint8_t frame_count; /* +1 frames */
    int8_t frame;        /* +2 current frame of the tnm<set>.lib entry */
    uint8_t mode;        /* +3 bit 0 back and forth; bit 1 counting up in that mode */
    int16_t x, y;        /* +4, +6 cell */
    int16_t dx, dy;      /* +8, +A pixel offset in the cell */
    uint8_t entry;       /* +C tnm<set>.lib entry */
} OML_DANIM;

// OML.md: a dressing, dressing_count of them after the danims.
typedef struct OML_DRESSING {
    int16_t x, y;   /* +0, +2 cell */
    int16_t dx, dy; /* +4, +6 pixel offset in the cell */
    uint8_t entry;  /* +8 dress<set>.lib entry */
} OML_DRESSING;

// LOCATIONS.md "IPC": one start position of s<type>c0.ipc or s<type>c1.ipc, record n at 6n
// (ipc_pos_read, OVL02:02B9).
typedef struct IPC_POS {
    int16_t x;        /* +0 map column */
    int16_t y;        /* +2 map row */
    int16_t unused_4; /* +4 0 or -127; never read */
} IPC_POS;

// [DR-1.0.1 #95] The codecs (TA-1.0.1.4 §4.2): world_<type>_read decodes <TYPE>_SIZE bytes at src,
// little-endian at core.h's offsets, into every field of *out; world_<type>_write encodes every
// field of *in into <TYPE>_SIZE bytes at dst, so a write after a read gives the bytes read.

// ITEM_SIZE bytes; the 5 effects through their 4-byte element.
void world_item_read(const uint8_t *src, ITEM *out);
void world_item_write(const ITEM *in, uint8_t *dst);
// CHARACTER_SIZE bytes; the conditions and attacks through their elements.
void world_character_read(const uint8_t *src, CHARACTER *out);
void world_character_write(const CHARACTER *in, uint8_t *dst);
// PARTY_SIZE bytes; crew[i] is the CHARACTER codec's at 1Eh + i * CHARACTER_SIZE.
void world_party_read(const uint8_t *src, PARTY *out);
void world_party_write(const PARTY *in, uint8_t *dst);
// SHIP_SIZE bytes; slots[i] is the 14-byte slot element's at D6h + i * 14; weapons_items untouched.
void world_ship_read(const uint8_t *src, SHIP *out);
void world_ship_write(const SHIP *in, uint8_t *dst);
// [DR-1.0.1 #274] SHIP_SLOT_SIZE bytes: a SHIP's slot element and SHIPW.SWD's record, whose first
// reader is ship_slot_template_read (TA-1.0.1 §4.7; TA-1.0.1.9 §4.2; CP_274 D-12).
void world_ship_slot_read(const uint8_t *src, SHIP_SLOT *out);
void world_ship_slot_write(const SHIP_SLOT *in, uint8_t *dst);
// CARGO_SIZE bytes.
void world_cargo_read(const uint8_t *src, CARGO *out);
void world_cargo_write(const CARGO *in, uint8_t *dst);
// ROL_SIZE bytes.
void world_rol_read(const uint8_t *src, ROL *out);
void world_rol_write(const ROL *in, uint8_t *dst);
// PRT_SIZE bytes; the 10 buttons through their 6-byte element.
void world_prt_read(const uint8_t *src, PRT *out);
void world_prt_write(const PRT *in, uint8_t *dst);
// SHIP_OFFSET_SIZE bytes.
void world_ship_offset_read(const uint8_t *src, SHIP_OFFSET *out);
void world_ship_offset_write(const SHIP_OFFSET *in, uint8_t *dst);
// PREFS_SIZE bytes.
void world_prefs_read(const uint8_t *src, PREFS *out);
void world_prefs_write(const PREFS *in, uint8_t *dst);
// [DR-1.0.1 #265] INV_HEADER_SIZE, INV_ITEM_SIZE and PAL_CYCLE_SIZE bytes (TA-1.0.1.9 §4.2).
void world_inv_header_read(const uint8_t *src, INV_HEADER *out);
void world_inv_header_write(const INV_HEADER *in, uint8_t *dst);
void world_inv_item_read(const uint8_t *src, INV_ITEM *out);
void world_inv_item_write(const INV_ITEM *in, uint8_t *dst);
void world_pal_cycle_read(const uint8_t *src, PAL_CYCLE *out);
void world_pal_cycle_write(const PAL_CYCLE *in, uint8_t *dst);
// [DR-1.0.1 #300] OML_LEVEL_HEADER_SIZE, OML_CELL_SIZE, OML_DANIM_SIZE, OML_DRESSING_SIZE and
// IPC_POS_SIZE bytes (TA-1.0.1.10 §4.2); the header's two spans byte for byte.
void world_oml_level_header_read(const uint8_t *src, OML_LEVEL_HEADER *out);
void world_oml_level_header_write(const OML_LEVEL_HEADER *in, uint8_t *dst);
void world_oml_cell_read(const uint8_t *src, OML_CELL *out);
void world_oml_cell_write(const OML_CELL *in, uint8_t *dst);
void world_oml_danim_read(const uint8_t *src, OML_DANIM *out);
void world_oml_danim_write(const OML_DANIM *in, uint8_t *dst);
void world_oml_dressing_read(const uint8_t *src, OML_DRESSING *out);
void world_oml_dressing_write(const OML_DRESSING *in, uint8_t *dst);
void world_ipc_pos_read(const uint8_t *src, IPC_POS *out);
void world_ipc_pos_write(const IPC_POS *in, uint8_t *dst);

// [DR-1.0.1 #126] TA-1.0.1.5 §4.2: the sizes of the World's parts and of its .GSF image.
enum {
    SF3_GAME_SIZE = 0x13B0,
    WORLD_DGROUP_SIZE = 0x203F,
    WORLD_ENEMY_CREW_SIZE = 0x1A,
    WORLD_GSF_SIZE = 13329
};

// [DR-1.0.1 #173] TA-1.0.1.5 §4.2, AD-12 (GD:PD-69): the enemy crew table's entries, for the
// largest crew an encounter counts, and those of them the .GSF holds (the game block's 120 words
// at +02E2).
enum { WORLD_ENEMY_CREW_HP_SLOTS = 144, WORLD_GSF_ENEMY_CREW_HP = 120 };

// [DR-1.0.1 #126] SF3's records (TA-1.0.1.5 §4.2, AD-3): core.h's (SJ:formats/GSF.md "C
// declarations"), shaped as C4's above: core.h's names, order and nesting, TA-1.0.1 §4.1's widths
// (ulong uint32_t), every byte of a string, unknown spans as uint8_t arrays. The +offsets are the
// record's in the .GSF, never this struct's layout.

// A position in wildspace: three levels of coordinates.
typedef struct SPACE_POS {
    int32_t x, y;           /* +00 */
    int32_t cell_x, cell_y; /* +08 */
    int32_t sys_x, sys_y;   /* +10 */
} SPACE_POS;

// An object in wildspace: a ship, a shot, an effect, a debris.
typedef struct SPACE_OBJECT {
    SPACE_POS pos;        /* +00 */
    int16_t speed;        /* +18 */
    int16_t heading;      /* +1A */
    int16_t spelljamming; /* +1C */
    int16_t alt;          /* +1E */
    int16_t unknown_20;   /* +20 */
    int16_t size;         /* +22 */
    int16_t unknown_24;   /* +24 */
    int16_t view;         /* +26 */
    uint8_t kind;         /* +28 */
    uint8_t active;       /* +29 */
    int16_t frame;        /* +2A */
} SPACE_OBJECT;

// A small-arms shot of the ship combat.
typedef struct SMALL_ARMS_SHOT {
    SPACE_POS pos;        /* +00 */
    int16_t speed;        /* +18 */
    int16_t heading;      /* +1A */
    int16_t spelljamming; /* +1C */
    int16_t color;        /* +1E */
    int16_t y;            /* +20 */
    int16_t y_end;        /* +22 */
} SMALL_ARMS_SHOT;

// A star of the view background.
typedef struct SPACE_STAR {
    SPACE_POS pos; /* +00 */
    int16_t y;     /* +18 */
    int16_t color; /* +1A */
} SPACE_STAR;

// A planet of the system.
typedef struct PLANET {
    SPACE_POS pos;        /* +00 */
    int32_t orbit;        /* +18 */
    int16_t index;        /* +1C */
    int16_t angle;        /* +1E */
    int16_t period;       /* +20 */
    int16_t period_unit;  /* +22 */
    int16_t unknown_24;   /* +24 */
    int16_t color;        /* +26 */
    int16_t orbit_year;   /* +28 */
    int16_t orbit_day;    /* +2A */
    int16_t orbit_hour;   /* +2C */
    int16_t orbit_minute; /* +2E */
    int32_t orbit_second; /* +30 */
    uint32_t orbit_frame; /* +34 */
    char name[20];        /* +38 */
} PLANET;

// A point of interest of the navigation map.
typedef struct MAP_POI {
    SPACE_POS pos; /* +00 */
    char name[20]; /* +18 */
} MAP_POI;

// A dust particle of the wildspace view.
typedef struct SPACE_DUST {
    int16_t active;     /* +00 */
    int16_t x, y;       /* +02 */
    int16_t dx, dy;     /* +06 */
    int16_t unknown_0a; /* +0A */
    int16_t unknown_0c; /* +0C */
    uint8_t color;      /* +0E */
} SPACE_DUST;

// A streak of the spelljamming view.
typedef struct JAM_STREAK {
    int16_t active; /* +00 */
    int16_t x, y;   /* +02 */
    int16_t dx, dy; /* +06 */
    int16_t len;    /* +0A */
    int16_t color;  /* +0C */
} JAM_STREAK;

// A cargo delivery job: SF3_GAME.cargo_job (+12A4h).
typedef struct CARGO_JOB {
    int32_t fee;          /* +00 */
    int16_t cargo_ids[8]; /* +04 */
    uint16_t amounts[8];  /* +14 */
    uint8_t active;       /* +24 */
    uint8_t planet;       /* +25 */
    uint8_t port;         /* +26 */
    uint8_t unknown_27;   /* +27 */
} CARGO_JOB;

// A mission: SF3_GAME.mission (+12CCh; the offsets are the game block's, as core.h's).
typedef struct MISSION {
    int32_t reward;         /* +12CC */
    uint8_t unknown_04[16]; /* +12D0 */
    int32_t sys_x;          /* +12E0 */
    int32_t sys_y;          /* +12E4 */
    uint8_t unknown_1c[64]; /* +12E8 */
    int16_t prestige;       /* +1328 */
    int16_t ship_type;      /* +132A */
    uint8_t unknown_60[6];  /* +132C */
    int16_t story;          /* +1332 */
    uint8_t done[36];       /* +1334 */
    uint8_t pay_planet;     /* +1358 */
    uint8_t pay_port;       /* +1359 */
    uint8_t active;         /* +135A */
    uint8_t flags;          /* +135B */
    uint8_t state;          /* +135C */
    int8_t planet;          /* +135D */
    uint8_t planet2;        /* +135E */
    uint8_t port;           /* +135F */
    uint8_t port2;          /* +1360 */
    uint8_t chance;         /* +1361 */
} MISSION;

// SF3's game block, the original's *g_game: SF3_GAME_SIZE bytes. ship.weapons_items and
// enemy.weapons_items are the port's own members (C4 AD-3); the codec leaves them. [DR-1.0.1 #173]
// The block's enemy_crew_hp (+02E2, 120 words) is the World's table (World.enemy_crew_hp), not a
// member here (TA-1.0.1.5 §4.2).
typedef struct SF3_GAME {
    int16_t eta_hours;               /* +0000 */
    int16_t eta_days;                /* +0002 */
    int16_t hostility_start;         /* +0004 */
    int16_t hostility;               /* +0006 */
    int16_t enemy_morale;            /* +0008 */
    int16_t enemy_hull;              /* +000A */
    int16_t damage_dealt[4];         /* +000C */
    int16_t damage_taken[4];         /* +0014 */
    int16_t air_day;                 /* +001C */
    int16_t air_year;                /* +001E */
    int16_t wages_day;               /* +0020 */
    int16_t wages_year;              /* +0022 */
    int16_t asteroid_day;            /* +0024 */
    int16_t asteroid_minute;         /* +0026 */
    int16_t asteroid_hour;           /* +0028 */
    int16_t encounter_day;           /* +002A */
    int16_t course_to_planet;        /* +002C */
    int16_t log_depth;               /* +002E */
    int16_t enemy_helm;              /* +0030 */
    int16_t enemy_bearing;           /* +0032 */
    int16_t travel_days;             /* +0034 */
    int32_t asteroid_second;         /* +0036 */
    int32_t asteroid_duration;       /* +003A */
    int16_t encounter_hull;          /* +003E */
    uint32_t speed_frame;            /* +0040 */
    uint32_t enemy_speed_frame;      /* +0044 */
    uint32_t helm_frame;             /* +0048 */
    uint32_t enemy_helm_frame;       /* +004C */
    int32_t enemy_tactic_time;       /* +0050 */
    SHIP ship;                       /* +0054 */
    int16_t crew_hp[120];            /* +01F2 */
    ITEM weapons[10];                /* +03D2 */
    SHIP enemy;                      /* +0922 */
    ITEM enemy_weapons[10];          /* +0AC0 */
    MAP_POI pois[15];                /* +1010 */
    CARGO_JOB cargo_job;             /* +12A4 */
    MISSION mission;                 /* +12CC */
    uint8_t weapon_timers[10];       /* +1362 */
    uint8_t enemy_weapon_timers[10]; /* +136C */
    uint8_t flags;                   /* +1376 */
    uint8_t weapon_blink;            /* +1377 */
    uint8_t mission_encounter;       /* +1378 */
    uint8_t small_arms_minute;       /* +1379 */
    uint8_t small_arms_second;       /* +137A */
    uint8_t small_arms_ready;        /* +137B */
    uint8_t enemy_small_arms_minute; /* +137C */
    uint8_t enemy_small_arms_second; /* +137D */
    uint8_t enemy_small_arms_ready;  /* +137E */
    int8_t maneuver_penalty;         /* +137F */
    uint8_t enemy_maneuver_penalty;  /* +1380 */
    uint8_t speed_penalty;           /* +1381 */
    uint8_t enemy_speed_penalty;     /* +1382 */
    int8_t fire;                     /* +1383 */
    int8_t enemy_fire;               /* +1384 */
    uint8_t badly_damaged;           /* +1385 */
    uint8_t enemy_badly_damaged;     /* +1386 */
    uint8_t collision;               /* +1387 */
    uint8_t collision_debris;        /* +1388 */
    uint8_t ram_order;               /* +1389 */
    uint8_t enemy_intent;            /* +138A */
    uint8_t rigging_hits_taken;      /* +138B */
    uint8_t rigging_hits_dealt;      /* +138C */
    uint8_t weapon_count;            /* +138D */
    uint8_t enemy_weapon_count;      /* +138E */
    uint8_t grapple_lines;           /* +138F */
    uint8_t enemy_grapple_lines;     /* +1390 */
    uint8_t ram_aim_offset;          /* +1391 */
    uint8_t enemy_weave;             /* +1392 */
    uint8_t small_arms_on;           /* +1393 */
    uint8_t fire_arc;                /* +1394 */
    uint8_t enemy_fire_arc;          /* +1395 */
    uint8_t hits_dealt[4];           /* +1396 */
    uint8_t hits_taken[4];           /* +139A */
    uint8_t archers;                 /* +139E */
    uint8_t enemy_archers;           /* +139F */
    uint8_t enemy_tactic;            /* +13A0 */
    uint8_t enemy_type;              /* +13A1 */
    uint8_t enemy_speed;             /* +13A2 */
    uint8_t enemy_maneuver;          /* +13A3 */
    uint8_t hailed;                  /* +13A4 */
    uint8_t enemy_fired;             /* +13A5 */
    uint8_t fight_started;           /* +13A6 */
    uint8_t talked_out;              /* +13A7 */
    uint8_t rumor_next;              /* +13A8 */
    int8_t crew_attack;              /* +13A9 */
    uint8_t crew_damage;             /* +13AA */
    int8_t crew_ac;                  /* +13AB */
    int8_t enemy_crew_attack;        /* +13AC */
    uint8_t enemy_crew_damage;       /* +13AD */
    int8_t enemy_crew_ac;            /* +13AE */
    uint8_t enemy_avg_level;         /* +13AF */
} SF3_GAME;

// [DR-1.0.1 #126] save.py DGROUP_IMAGE: SF3 DGROUP 6AE4-8B22 in save.py's order, each field typed
// by its code and named as the SF3 global at its address less g_, save.py's unknown_<offset> where
// no global lies. The +offsets are the part's.
typedef struct WorldDgroup {
    INPUT_EVENT wild_event;               /* +0000 */
    int16_t story_stage;                  /* +0010 */
    int16_t story_arg;                    /* +0012 */
    int16_t story_trigger;                /* +0014 */
    int16_t story_count;                  /* +0016 */
    int16_t reverse_speed_max;            /* +0018 */
    int16_t view_last_yoffset;            /* +001A */
    int16_t enemy_sprite_top;             /* +001C */
    int16_t unknown_6b02;                 /* +001E */
    int16_t clock_steps;                  /* +0020 */
    int16_t spawn_chance;                 /* +0022 */
    int16_t dust_shift;                   /* +0024 */
    int16_t effect_next;                  /* +0026 */
    uint16_t course_heading;              /* +0028 */
    uint32_t wild_tick_count;             /* +002A */
    int32_t clock_seconds;                /* +002E */
    int32_t course_last_dist;             /* +0032 */
    int32_t sun_dist;                     /* +0036 */
    int32_t enemy_dist;                   /* +003A */
    int32_t shot_dist[10];                /* +003E */
    int32_t enemy_shot_dist[10];          /* +0066 */
    int16_t enemy_wreck_x;                /* +008E */
    int16_t enemy_wreck_y;                /* +0090 */
    SPACE_OBJECT ship_obj;                /* +0092 */
    SPACE_OBJECT enemy_obj;               /* +00BE */
    PLANET planets[8];                    /* +00EA */
    SPACE_OBJECT debris[12];              /* +034A */
    SPACE_STAR stars[100];                /* +055A */
    SMALL_ARMS_SHOT small_arms[25];       /* +104A */
    SMALL_ARMS_SHOT enemy_small_arms[25]; /* +13CE */
    SPACE_OBJECT shots[10];               /* +1752 */
    SPACE_OBJECT effects[10];             /* +190A */
    SPACE_OBJECT enemy_shots[10];         /* +1AC2 */
    uint8_t unknown_875e[44];             /* +1C7A */
    SPACE_DUST space_dust[30];            /* +1CA6 */
    JAM_STREAK jam_streaks[20];           /* +1E68 */
    int16_t year;                         /* +1F80 */
    int16_t day;                          /* +1F82 */
    int16_t hour;                         /* +1F84 */
    int16_t minute;                       /* +1F86 */
    int32_t second;                       /* +1F88 */
    uint32_t frame_count;                 /* +1F8C */
    SPACE_POS route[2];                   /* +1F90 */
    char destination_name[90];            /* +1FC0 */
    uint8_t route_legs;                   /* +201A */
    uint8_t route_leg;                    /* +201B */
    int8_t turn_input;                    /* +201C */
    int8_t speed_input;                   /* +201D */
    uint8_t unknown_8b02;                 /* +201E */
    uint8_t unknown_8b03;                 /* +201F */
    uint8_t dock_port_button;             /* +2020 */
    uint8_t dock_port_slot;               /* +2021 */
    uint8_t week_updated;                 /* +2022 */
    uint8_t travel_song;                  /* +2023 */
    uint8_t nav_message;                  /* +2024 */
    uint8_t sun_warning;                  /* +2025 */
    uint8_t sun_detour;                   /* +2026 */
    uint8_t fire_second;                  /* +2027 */
    uint8_t fire_minute;                  /* +2028 */
    uint8_t enemy_fire_second;            /* +2029 */
    uint8_t enemy_fire_minute;            /* +202A */
    uint8_t air_message;                  /* +202B */
    uint8_t enemy_present;                /* +202C */
    uint8_t planet_count;                 /* +202D */
    uint8_t debris_max;                   /* +202E */
    uint8_t course_message;               /* +202F */
    uint8_t course_aligned;               /* +2030 */
    uint8_t combat_state;                 /* +2031 */
    uint8_t gui_event_pending;            /* +2032 */
    uint8_t dock_planet;                  /* +2033 */
    uint8_t autopilot;                    /* +2034 */
    uint8_t jam_mode;                     /* +2035 */
    uint8_t docking;                      /* +2036 */
    uint8_t last_speed;                   /* +2037 */
    uint8_t in_asteroid_field;            /* +2038 */
    uint8_t asteroid_hits;                /* +2039 */
    uint8_t enemy_ship_type;              /* +203A */
    uint8_t enemy_destroyed;              /* +203B */
    uint8_t sphere_warning;               /* +203C */
    uint8_t day_update_forced;            /* +203D */
    uint8_t fast_travel;                  /* +203E */
} WorldDgroup;

// [DR-1.0.1 #126] save.py ENEMY_CREW: SF3 DGROUP 6ABE-6AD7, named as WorldDgroup's.
typedef struct WorldEnemyCrew {
    uint8_t enemy_save_part[4];   /* +00 */
    int16_t enemy_crew_alive;     /* +04 */
    int16_t enemy_crew_count;     /* +06 */
    int16_t enemy_gunners;        /* +08 */
    int16_t enemy_spare_crew;     /* +0A */
    int16_t enemy_sailing_crew;   /* +0C */
    uint8_t enemy_treasure_level; /* +0E */
    uint8_t enemy_level;          /* +0F */
    int32_t enemy_gold;           /* +10 */
    uint8_t unknown_6ad2[4];      /* +14 */
    uint8_t enemy_market;         /* +18 */
    uint8_t unknown_6ad7;         /* +19 */
} WorldEnemyCrew;

// [DR-1.0.1 #126] The owners (TA-1.0.1 §4.7; TA-1.0.1.5 §4.2): port[i] owns the port
// g_port_numbers[i] (10, 20, 21, 30, 60, 70), building[i][j] the building of button slot j of that
// port's .PRT (SJ:formats/LOCATIONS.md). All OWNER_NONE in v1.0; the original codec leaves them.
enum { OWNER_NONE = 0 };
typedef struct WorldOwners {
    uint16_t port[6];
    uint16_t building[6][10];
} WorldOwners;

// [DR-1.0.1 #126] The World (TA-1.0.1.5 §4.2, AD-3): the five parts of the .GSF in save.py's
// order, each under save.py's name, and the port-only owners beside them. [DR-1.0.1 #173] Last,
// the enemy crew table (GD:PD-69, AD-12): the original's g_game->enemy_crew_hp, entry k the hit
// points of enemy crew member k, for WORLD_ENEMY_CREW_HP_SLOTS members; entries 0 to
// WORLD_GSF_ENEMY_CREW_HP - 1 are the .GSF's game block words at +02E2, the others the save
// file's ECHP (TA-1.0.1.7 §4.3).
typedef struct World {
    WorldDgroup dgroup;        /* .GSF +0000 */
    SF3_GAME game;             /* +203F: the block the original reaches through g_game */
    POINT heading_dot;         /* +33EF: g_heading_dot */
    uint32_t nav_blink_tick;   /* +33F3: g_nav_blink_tick */
    WorldEnemyCrew enemy_crew; /* +33F7 */
    WorldOwners owners;        /* port-only, beside the save image: not in the .GSF */
    /* g_game->enemy_crew_hp: [0..119] at .GSF game +02E2 */
    int16_t enemy_crew_hp[WORLD_ENEMY_CREW_HP_SLOTS];
} World;

// [DR-1.0.1 #126] The one instance (TA-1.0.1 §4.7): SF3's save-image globals are its fields
// (g_story_stage is g_world.dgroup.story_stage, g_game->ship is g_world.game.ship). g_party is
// defined here from C5 (C4 AD-4, §12); shared.h no longer declares it, and its readers keep the
// name through shared.h's include of this header.
extern World g_world;
extern PARTY g_party;

// [DR-1.0.1 #126] Port-only: g_world and g_party at SF3's program image, all zero (no global of
// SF3 DGROUP 6ABA-8B22, g_nav_blink_tick or g_party has an initializer); every owner OWNER_NONE,
// both weapons_items NULL, [DR-1.0.1 #173] the enemy crew table zero. app_start adds it right
// before shared_reset (TA-1.0.1.5 §4.6).
void world_reset(void);

// [DR-1.0.1 #126] The .GSF codec (TA-1.0.1.5 §4.2): world_gsf_read decodes WORLD_GSF_SIZE bytes at
// src into the five parts at their offsets, little-endian, the SHIPs and ITEMs through the C4
// codecs, and leaves out->owners and both weapons_items as they were; world_gsf_write encodes the
// five parts into WORLD_GSF_SIZE bytes at dst, so a write after a read gives the bytes read.
// [DR-1.0.1 #173] The enemy crew table's entries 0 to WORLD_GSF_ENEMY_CREW_HP - 1 are read and
// written with the game block, at its +02E2; its other entries are left as they were and never
// encoded.
void world_gsf_read(const uint8_t *src, World *out);
void world_gsf_write(const World *in, uint8_t *dst);

#endif
