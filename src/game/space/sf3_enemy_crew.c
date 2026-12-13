// [DR-1.0.1 #224] game/space: the enemy's crew (TA-1.0.1.8 §4.1, §4.2, §4.3, §4.4, AD-1, AD-4,
// AD-8, AD-17; GD-1.0.1 RL-1, RL-4, RL-5, RL-8, PD-69, AC-32; IP-1.0.1.8 T-2.2; coding plan CP_224
// D-1 to D-9): enemy_crew_generate and its six crew builders, rule functions on a caller's World
// and stream (TA-1.0.1.8 §4.4), with g_enemy_leader_classes, g_enemy_leader_icons and the three
// strings only these read (TA-1.0.1.8 §4.2). SJ_decomp src/sf3/OVL03.c, src/sf3/OVL05.c and SF3's
// disassembly (linear 50000-51460, 53130-5432C); docs/formats/SMALL.md "Enemy crews (MINENC.MNC)"
// and its Quirks; docs/game/sf3-encounters.md.
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/files/files.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// The draws' range 8000h and the percentages' 100.
enum { RAND_RANGE = 0x8000, PERCENT = 100 };

// 1598 and 15A2: the leaders' classes and icons, the tenth entry of each never used (CP_224 F-9).
enum { LEADER_TABLE = 10 };
static const uint8_t g_enemy_leader_classes[LEADER_TABLE] = {1, 1, 0x20, 0x20, 4,
                                                             4, 8, 0x10, 0x40, 4};
static const uint8_t g_enemy_leader_icons[LEADER_TABLE] = {0x15, 0x15, 0x17, 0x17, 0x16,
                                                           0x16, 0x16, 0x16, 0x18, 0x16};
_Static_assert(sizeof g_enemy_leader_classes == LEADER_TABLE, "1598");
_Static_assert(sizeof g_enemy_leader_icons == LEADER_TABLE, "15A2");
SPACE_STRING(str_enemy_crew_generate_opcrew_crw, 11, "opcrew.crw"); /* 156C */
SPACE_STRING(str_minenc_mnc, 11, "minenc.mnc");                     /* 1577 */
SPACE_STRING(str_enemy_crew_generate_mode_r, 2, "r");               /* 1582 */

// The "w" the original passes as OPCREW.CRW's mode: the name's tail (156C + 9 = 1575).
enum { OPCREW_MODE_AT = 9 };

// MINENC.MNC: 35-byte records, the five fields read at +30.
enum { MNC_RECORD = 35, MNC_FIELDS_AT = 30, MNC_FIELDS = 5 };

// The count (CP_224 F-1, F-2): the percent 45 + rand(80) capped at 110, personality 7's 5 +
// rand(20), EASY 0 and HARD 2 by 10; the floor 3; the two kept for the helm; the cut's + 10; the
// gunners' + 1; personality 6 (no crew) and its count word; the crew damage 8; the 10 weapon
// slots; the error exits 1E7h (OPCREW.CRW) and 267h (kind 13).
enum {
    PCT_BASE = 45,
    PCT_SPAN = 80,
    PCT_CAP = 110,
    PCT_SMALL_BASE = 5,
    PCT_SMALL_SPAN = 20,
    DIFFICULTY_EASY = 0,
    DIFFICULTY_HARD = 2,
    DIFFICULTY_STEP = 10,
    CREW_FLOOR = 3,
    CREW_KEPT = 2,
    CUT_MARGIN = 10,
    PERSONALITY_NONE = 6,
    PERSONALITY_SMALL = 7,
    CREW_DAMAGE = 8,
    SHIP_SLOTS = 10,
    COUNT_WORD = 2,
    ERROR_CRW_OPEN = 0x1E7,
    ERROR_BEHOLDER = 0x267
};

// The crew kinds the switch and the builders name (SMALL.md's table).
enum {
    KIND_HUMANS = 0,
    KIND_AARAKOCRA = 5,
    KIND_LIZARD_MEN = 6,
    KIND_HOBGOBLINS = 8,
    KIND_OGRES = 10,
    KIND_ORCS = 11,
    KIND_ILLITHIDS = 12,
    KIND_BEHOLDER = 13,
    KIND_UMBER_HULKS = 14,
    KIND_NEOGI = 15,
    KIND_OLD_MASTERS = 16,
    KIND_SKELETONS = 17,
    KIND_ZOMBIES = 18,
    KIND_LICH = 28
};

// The builders' rules (CP_224 F-7): 9 human leaders and 5 others; the group rolls (a d100 at most
// 19, 9, 4 makes a group) and the group kinds drawn (5, 11, 12, the illithids' 5); a group's size
// 1-4; the humanoids' leaders' rand(6) from the substitute 5; the illithids' group levels 1-2;
// the gender's draw below 2 and its 90; ai 1 and the undead's 3; THAC0's 20; the leaders' classes
// and items (CP_224 F-9).
enum {
    HUMAN_LEADERS = 9,
    LEADERS = 5,
    HUMAN_GROUP_AT_MOST = 19,
    HUMANOID_GROUP_AT_MOST = 9,
    LIZARD_GROUP_AT_MOST = 4,
    HUMAN_GROUP_KINDS = 5,
    HUMANOID_GROUP_KINDS = 11,
    LIZARD_GROUP_KINDS = 12,
    ILLITHID_GROUP_KINDS = 5,
    GROUP_SIZE_SPAN = 4,
    HUMANOID_BONUS_FROM = 5,
    GENDER_ROLLED_BELOW = 2,
    GENDER_FEMALE_ABOVE = 89,
    AI_CREW = 1,
    AI_UNDEAD = 3,
    THAC0_BASE = 20,
    CLASS_CLERIC = 1,
    CLASS_MAGE = 0x20,
    ITEM_CLERIC = 0x14,
    ITEM_MAGE = 0x17,
    ITEM_MAGE_LAST = 0x24,
    MAGE_ITEMS_CLEARED = 5
};

// The 8- and 16-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_enemy.c's).
static int8_t crew_gen_s8(uint8_t v)
{
    return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100);
}

static int16_t crew_gen_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static uint8_t crew_gen_lo(int32_t v) { return (uint8_t)((uint32_t)v & 0xFFu); }

// SAR 1: the floor of half, with no implementation-defined shift of a negative value.
static int16_t crew_gen_half(int16_t v) { return (int16_t)(v >= 0 ? v / 2 : -((1 - v) / 2)); }

// rng's next draw scaled to 0..span - 1 (r x span / 8000h, the original's LDIV, truncating), in
// enemy_crew_generate itself (a trace build names the draw by its __func__).
#define CREW_DRAW(rng, span) ((int16_t)((int32_t)brand_rand(rng) * (span) / RAND_RANGE))

// A record's five fields (CREW_KIND +1E to +22).
typedef struct CrewGenKind {
    int8_t ac, level, archer_pct, unused_21, level_range;
} CrewGenKind;

// The five fields of record kind of the open MINENC.MNC laid over *k: seek kind x 35 + 30 (32-bit),
// one read of 5 bytes, so a short read keeps the fields it misses (CP_224 F-5). Returns the count
// read.
static uint16_t crew_gen_read(FILEOBJ *mnc, int16_t kind, CrewGenKind *k)
{
    uint8_t b[MNC_FIELDS] = {(uint8_t)k->ac, (uint8_t)k->level, (uint8_t)k->archer_pct,
                             (uint8_t)k->unused_21, (uint8_t)k->level_range};
    (void)file_seek(mnc, (int32_t)kind * MNC_RECORD + MNC_FIELDS_AT, 0);
    uint16_t n = file_read(mnc, b, MNC_FIELDS);
    k->ac = crew_gen_s8(b[0]);
    k->level = crew_gen_s8(b[1]);
    k->archer_pct = crew_gen_s8(b[2]);
    k->unused_21 = crew_gen_s8(b[3]);
    k->level_range = crew_gen_s8(b[4]);
    return n;
}

// A builder call's state: the World, the files, the stream and the builder's name, the member
// record (one per call, reused across members, zeroed at the start where the original's local was
// uninitialised: CP_224 F-10), the next index and the three sums (the caller's at the start,
// written back at the end).
typedef struct CrewGen {
    World *w;
    FILEOBJ *crw;
    BorlandRand *rng;
    const char *builder;
    CHARACTER rec;
    int16_t index;
    int16_t ac_sum, thac0_sum, level_sum;
} CrewGen;

// The builder's draw, named by the builder in a trace build whichever helper makes it.
#ifdef SJPORT_TRACE
#define CREW_GEN_RAND(g) brand_rand_traced((g)->rng, (g)->builder)
#else
#define CREW_GEN_RAND(g) brand_rand((g)->rng)
#endif
#define CREW_GEN_DRAW(g, span) ((int16_t)((int32_t)CREW_GEN_RAND(g) * (span) / RAND_RANGE))

static void crew_gen_begin(CrewGen *g, World *w, FILEOBJ *crw, BorlandRand *rng,
                           const char *builder, const int16_t *ac_sum, const int16_t *thac0_sum,
                           const int16_t *level_sum)
{
    g->w = w;
    g->crw = crw;
    g->rng = rng;
    g->builder = builder;
    static const CHARACTER zero_rec = {0};
    g->rec = zero_rec;
    g->index = 0;
    g->ac_sum = *ac_sum;
    g->thac0_sum = *thac0_sum;
    g->level_sum = *level_sum;
}

static void crew_gen_end(const CrewGen *g, int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum)
{
    *ac_sum = g->ac_sum;
    *thac0_sum = g->thac0_sum;
    *level_sum = g->level_sum;
}

// How a member's level is drawn: the record's level + rand(span) (no draw for a span of 0) + add +
// rand(level_range); alone, rand(span) + add only.
typedef struct CrewGenLevel {
    int16_t span, add;
    bool alone;
} CrewGenLevel;

static const CrewGenLevel LEVEL_PLAIN = {0, 0, false};
static const CrewGenLevel LEVEL_HUMAN_LEADER = {5, 4, false};
static const CrewGenLevel LEVEL_HUMANOID_LEADER = {0, 3, false};
static const CrewGenLevel LEVEL_HUMANOID_LEADER_BONUS = {6, 3, false};
static const CrewGenLevel LEVEL_LIZARD_LEADER = {3, 2, false};
static const CrewGenLevel LEVEL_ILLITHID_GROUP = {2, 1, true};

// A human leader's class and icon (CP_224 F-9).
typedef struct CrewGenLeader {
    uint8_t class_bits, icon;
} CrewGenLeader;

// One member, in the original's order (CP_224 F-7): AD-8's bound first (an index at or past the
// table is FATAL_PORT under the builder's name, before any step: GD-1.0.1 RL-4); the level; the
// sums (16-bit); the archer roll; monster_read; the level's low byte; a leader's class and items;
// the gender roll below 2; char_roll; a leader's icon; the table entry; ai; the 524 bytes.
static void crew_gen_member(CrewGen *g, int16_t monster, const CrewGenKind *k,
                            const CrewGenLevel *how, uint8_t ai, const CrewGenLeader *leader)
{
    if (g->index >= WORLD_ENEMY_CREW_HP_SLOTS) {
        proc_fatal(FATAL_PORT, 0, g->builder);
    }
    int16_t level;
    if (how->alone) {
        level = crew_gen_s16(CREW_GEN_DRAW(g, how->span) + how->add);
    } else {
        int32_t l = k->level;
        if (how->span != 0) {
            l += CREW_GEN_DRAW(g, how->span);
        }
        l += how->add;
        l += CREW_GEN_DRAW(g, k->level_range);
        level = crew_gen_s16(l);
    }
    g->level_sum = crew_gen_s16(g->level_sum + level);
    g->ac_sum = crew_gen_s16(g->ac_sum + crew_gen_s16(k->ac - crew_gen_half(level)));
    g->thac0_sum = crew_gen_s16(g->thac0_sum + crew_gen_s16(THAC0_BASE - level));
    SF3_GAME *game = &g->w->game;
    if (CREW_GEN_DRAW(g, PERCENT) < k->archer_pct) {
        game->enemy_archers = crew_gen_lo(game->enemy_archers + 1);
    }
    monster_read(monster, &g->rec);
    g->rec.level = crew_gen_lo(level);
    if (leader != NULL) {
        g->rec.class_bits = leader->class_bits;
        if (g->rec.class_bits == CLASS_CLERIC) {
            g->rec.item_ids[0] = ITEM_CLERIC;
            g->rec.item_ids[1] = ITEM_CLERIC;
            g->rec.item_ids[3] = ITEM_CLERIC;
        }
        if (g->rec.class_bits == CLASS_MAGE) {
            for (int i = 0; i < MAGE_ITEMS_CLEARED; i++) {
                g->rec.item_ids[i] = 0;
            }
            g->rec.item_ids[0] = ITEM_MAGE;
            g->rec.item_ids[MAGE_ITEMS_CLEARED] = ITEM_MAGE_LAST;
        }
    }
    if (g->rec.gender < GENDER_ROLLED_BELOW) {
        g->rec.gender = CREW_GEN_DRAW(g, PERCENT) > GENDER_FEMALE_ABOVE ? 1 : 0;
    }
    char_roll(&g->rec, g->rng);
    if (leader != NULL) {
        g->rec.icon = leader->icon;
    }
    g->w->enemy_crew_hp[g->index] = g->rec.hp;
    g->rec.ai = ai;
    uint8_t buf[CHARACTER_SIZE];
    world_character_write(&g->rec, buf);
    (void)file_write(g->crw, buf, CHARACTER_SIZE);
    g->index++;
}

// count members of monster at the record's levels, while the index is below count.
static void crew_gen_rest(CrewGen *g, int16_t count, int16_t monster, const CrewGenKind *k,
                          uint8_t ai)
{
    while (g->index < count) {
        crew_gen_member(g, monster, k, &LEVEL_PLAIN, ai, NULL);
    }
}

// A group: rand(4) + 1 members of monster, drawn once, not cut at the count (SMALL.md Quirks).
static void crew_gen_group(CrewGen *g, int16_t monster, const CrewGenKind *k,
                           const CrewGenLevel *how)
{
    int16_t size = (int16_t)(CREW_GEN_DRAW(g, GROUP_SIZE_SPAN) + 1);
    for (int16_t i = 0; i < size; i++) {
        crew_gen_member(g, monster, k, how, AI_CREW, NULL);
    }
}

// Kind 0 (CP_224 D-3, F-7, F-9): 9 leaders of monster 0, levels level + rand(5) + 4 +
// rand(range), with the leaders' classes, items and icons, whatever the count; then, while the
// index is below count, a d100 above 19 ends, else a group of a kind drawn 0-4 with its record
// re-read; then record 0 re-read and humans to count. kind is unused (the original sets it 0).
// Original: SF3 enemy_crew_humans (OVL05:0000)
void enemy_crew_humans(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level, int8_t ac,
                       int8_t unused_21, int8_t level_range, int8_t archer_pct, int16_t kind,
                       int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum, BorlandRand *rng)
{
    SJ_TRACE_FN();
    (void)kind;
    CrewGen g;
    crew_gen_begin(&g, w, crw, rng, "enemy_crew_humans", ac_sum, thac0_sum, level_sum);
    CrewGenKind k = {ac, level, archer_pct, unused_21, level_range};
    for (int i = 0; i < HUMAN_LEADERS; i++) {
        const CrewGenLeader leader = {g_enemy_leader_classes[i], g_enemy_leader_icons[i]};
        crew_gen_member(&g, KIND_HUMANS, &k, &LEVEL_HUMAN_LEADER, AI_CREW, &leader);
    }
    while (g.index < count) {
        if (CREW_GEN_DRAW(&g, PERCENT) > HUMAN_GROUP_AT_MOST) {
            break;
        }
        int16_t group = CREW_GEN_DRAW(&g, HUMAN_GROUP_KINDS);
        (void)crew_gen_read(mnc, group, &k);
        crew_gen_group(&g, group, &k, &LEVEL_PLAIN);
    }
    (void)crew_gen_read(mnc, KIND_HUMANS, &k);
    crew_gen_rest(&g, count, KIND_HUMANS, &k, AI_CREW);
    crew_gen_end(&g, ac_sum, thac0_sum, level_sum);
}

// The humanoids' substitutions: 10 (ogres) becomes 8 (hobgoblins), then 5 (aarakocra) 6 (lizard
// men).
static int16_t crew_gen_substitute(int16_t kind)
{
    int16_t k = kind == KIND_OGRES ? (int16_t)KIND_HOBGOBLINS : kind;
    return k == KIND_AARAKOCRA ? (int16_t)KIND_LIZARD_MEN : k;
}

// Kinds 1-5 and 7-11 (CP_224 D-4, F-7): the substitute; 5 leaders of it with the passed record's
// values, levels level + 3 + rand(range), + rand(6) first when the substitute is 5 or more; then,
// while the index is below count, a d100 above 9 ends, else a group of a kind drawn 0-10 with both
// substitutions; then the substitute's record re-read and the rest of it to count.
// Original: SF3 enemy_crew_humanoids (OVL05:05F8)
void enemy_crew_humanoids(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level,
                          int8_t ac, int8_t unused_21, int8_t level_range, int8_t archer_pct,
                          int16_t kind, int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum,
                          BorlandRand *rng)
{
    SJ_TRACE_FN();
    CrewGen g;
    crew_gen_begin(&g, w, crw, rng, "enemy_crew_humanoids", ac_sum, thac0_sum, level_sum);
    CrewGenKind k = {ac, level, archer_pct, unused_21, level_range};
    const int16_t sub = crew_gen_substitute(kind);
    const CrewGenLevel *leaders =
        sub < HUMANOID_BONUS_FROM ? &LEVEL_HUMANOID_LEADER : &LEVEL_HUMANOID_LEADER_BONUS;
    for (int i = 0; i < LEADERS; i++) {
        crew_gen_member(&g, sub, &k, leaders, AI_CREW, NULL);
    }
    while (g.index < count) {
        if (CREW_GEN_DRAW(&g, PERCENT) > HUMANOID_GROUP_AT_MOST) {
            break;
        }
        int16_t group = crew_gen_substitute(CREW_GEN_DRAW(&g, HUMANOID_GROUP_KINDS));
        (void)crew_gen_read(mnc, group, &k);
        crew_gen_group(&g, group, &k, &LEVEL_PLAIN);
    }
    (void)crew_gen_read(mnc, sub, &k);
    crew_gen_rest(&g, count, sub, &k, AI_CREW);
    crew_gen_end(&g, ac_sum, thac0_sum, level_sum);
}

// Kind 6 (CP_224 D-5, F-7): 5 leaders of the passed kind, levels level + rand(3) + 2 +
// rand(range); then, while the index is below count, a d100 above 4 ends, else a group of a kind
// drawn 0-11 (10 becomes 8 only); then record 6 re-read and lizard men to count.
// Original: SF3 enemy_crew_lizardmen (OVL05:0B9A)
void enemy_crew_lizardmen(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level,
                          int8_t ac, int8_t unused_21, int8_t level_range, int8_t archer_pct,
                          int16_t kind, int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum,
                          BorlandRand *rng)
{
    SJ_TRACE_FN();
    CrewGen g;
    crew_gen_begin(&g, w, crw, rng, "enemy_crew_lizardmen", ac_sum, thac0_sum, level_sum);
    CrewGenKind k = {ac, level, archer_pct, unused_21, level_range};
    for (int i = 0; i < LEADERS; i++) {
        crew_gen_member(&g, kind, &k, &LEVEL_LIZARD_LEADER, AI_CREW, NULL);
    }
    while (g.index < count) {
        if (CREW_GEN_DRAW(&g, PERCENT) > LIZARD_GROUP_AT_MOST) {
            break;
        }
        int16_t group = CREW_GEN_DRAW(&g, LIZARD_GROUP_KINDS);
        if (group == KIND_OGRES) {
            group = KIND_HOBGOBLINS;
        }
        (void)crew_gen_read(mnc, group, &k);
        crew_gen_group(&g, group, &k, &LEVEL_PLAIN);
    }
    (void)crew_gen_read(mnc, KIND_LIZARD_MEN, &k);
    crew_gen_rest(&g, count, KIND_LIZARD_MEN, &k, AI_CREW);
    crew_gen_end(&g, ac_sum, thac0_sum, level_sum);
}

// The 3d4 and 2d4 of the illithids, the neogi and the undead.
static const DICE DICE_3D4 = {4, 3, 0};
static const DICE DICE_2D4 = {4, 2, 0};

// Kind 12 (CP_224 D-6, F-7): 3d4 illithids of the passed kind at level + rand(range), whatever the
// count; then, while the index is below count (no ending roll), a group of a kind drawn 0-4 with
// its record re-read, at levels rand(2) + 1 with that record's AC and archer chance.
// Original: SF3 enemy_crew_illithids (OVL03:0000)
void enemy_crew_illithids(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level,
                          int8_t ac, int8_t unused_21, int8_t level_range, int8_t archer_pct,
                          int16_t kind, int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum,
                          BorlandRand *rng)
{
    SJ_TRACE_FN();
    CrewGen g;
    crew_gen_begin(&g, w, crw, rng, "enemy_crew_illithids", ac_sum, thac0_sum, level_sum);
    CrewGenKind k = {ac, level, archer_pct, unused_21, level_range};
    int16_t n = dice_roll(rng, &DICE_3D4);
    for (int16_t i = 0; i < n; i++) {
        crew_gen_member(&g, kind, &k, &LEVEL_PLAIN, AI_CREW, NULL);
    }
    while (g.index < count) {
        int16_t group = CREW_GEN_DRAW(&g, ILLITHID_GROUP_KINDS);
        (void)crew_gen_read(mnc, group, &k);
        crew_gen_group(&g, group, &k, &LEVEL_ILLITHID_GROUP);
    }
    crew_gen_end(&g, ac_sum, thac0_sum, level_sum);
}

// Kinds 14-16 (CP_224 D-7, F-7): 2d4 neogi (monster 15) with the passed record's values, whatever
// the count; then record 14 re-read and umber hulks to count.
// Original: SF3 enemy_crew_neogi (OVL03:038E)
void enemy_crew_neogi(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level, int8_t ac,
                      int8_t unused_21, int8_t level_range, int8_t archer_pct, int16_t kind,
                      int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum, BorlandRand *rng)
{
    SJ_TRACE_FN();
    (void)kind;
    CrewGen g;
    crew_gen_begin(&g, w, crw, rng, "enemy_crew_neogi", ac_sum, thac0_sum, level_sum);
    CrewGenKind k = {ac, level, archer_pct, unused_21, level_range};
    int16_t n = dice_roll(rng, &DICE_2D4);
    for (int16_t i = 0; i < n; i++) {
        crew_gen_member(&g, KIND_NEOGI, &k, &LEVEL_PLAIN, AI_CREW, NULL);
    }
    (void)crew_gen_read(mnc, KIND_UMBER_HULKS, &k);
    crew_gen_rest(&g, count, KIND_UMBER_HULKS, &k, AI_CREW);
    crew_gen_end(&g, ac_sum, thac0_sum, level_sum);
}

// Kinds 17-28 (CP_224 D-8, F-6, F-7): one member of the kind at index 0; record kind - 1 re-read
// and 2d4 of it, whatever the count; record 17 re-read, the target (count - index) x rand(100) as
// a 16-bit product, / 100 (truncating), skeletons while the index is below count and the target;
// record 18 re-read and zombies to count. Skeletons and zombies get ai 3 (the code: SMALL.md says
// 1, CP_224 F-6), the others 1.
// Original: SF3 enemy_crew_undead (OVL03:06E6)
void enemy_crew_undead(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level, int8_t ac,
                       int8_t unused_21, int8_t level_range, int8_t archer_pct, int16_t kind,
                       int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum, BorlandRand *rng)
{
    SJ_TRACE_FN();
    CrewGen g;
    crew_gen_begin(&g, w, crw, rng, "enemy_crew_undead", ac_sum, thac0_sum, level_sum);
    CrewGenKind k = {ac, level, archer_pct, unused_21, level_range};
    crew_gen_member(&g, kind, &k, &LEVEL_PLAIN, AI_CREW, NULL);
    const int16_t below = crew_gen_s16(kind - 1);
    (void)crew_gen_read(mnc, below, &k);
    int16_t n = dice_roll(rng, &DICE_2D4);
    for (int16_t i = 0; i < n; i++) {
        crew_gen_member(&g, below, &k, &LEVEL_PLAIN, AI_CREW, NULL);
    }
    (void)crew_gen_read(mnc, KIND_SKELETONS, &k);
    int16_t share = CREW_GEN_DRAW(&g, PERCENT);
    int16_t target = (int16_t)(crew_gen_s16(crew_gen_s16(count - g.index) * share) / PERCENT);
    while (g.index < count && g.index < target) {
        crew_gen_member(&g, KIND_SKELETONS, &k, &LEVEL_PLAIN, AI_UNDEAD, NULL);
    }
    (void)crew_gen_read(mnc, KIND_ZOMBIES, &k);
    crew_gen_rest(&g, count, KIND_ZOMBIES, &k, AI_UNDEAD);
    crew_gen_end(&g, ac_sum, thac0_sum, level_sum);
}

// The count word, little-endian.
static void crew_gen_word(FILEOBJ *crw, int16_t count)
{
    const uint16_t u = (uint16_t)count;
    const uint8_t word[COUNT_WORD] = {(uint8_t)(u & 0xFFu), (uint8_t)(u >> 8)};
    (void)file_write(crw, word, COUNT_WORD);
}

// The enemy's crew (CP_224 D-2, F-1 to F-4, F-11; TA-1.0.1.8 §4.1, §4.3, AD-4, AD-8, AD-17;
// TA-1.0.1 §4.3 rules 2 and 5): OPCREW.CRW made in the current game (error_exit(1E7h) when it
// cannot be) and every entry of w's enemy crew table cleared. Personality 6: the crew's bytes and
// counts 0 and the count word 0, enemy_crew_count untouched. Otherwise the weapons' charges and
// count and the gunners from the enemy's slots; the percent (45 + rand(80) capped at 110,
// personality 7 5 + rand(20)) by g_prefs.difficulty (EASY - 10, HARD + 10) of crew_max, at least 3,
// kind 12 crew_max; below gunners + crew_min that + 1; enemy_crew_count; the spare crew at least 1
// (the count grows); the alive count; GD-1.0.1 PD-69 (AD-8): the cut at crew_max + 10 only for a
// count of at most 120. MINENC.MNC opened from the installation (C2's FATAL_FILE first), its record
// read (F-3: fewer than 5 bytes, kind 30 or more, is FATAL_PORT), the treasure level and the level
// (two draws), the count word, the builder by kind (13: error_exit(267h); 29 and outside 0-28
// none), the averages over the count (F-4: a count of 0 is FATAL_PORT before the division).
// Original: SF3 enemy_crew_generate (OVL03:0E0B)
void enemy_crew_generate(World *w, int16_t kind, int16_t personality, BorlandRand *rng)
{
    SJ_TRACE_FN();
    FILEOBJ *crw = file_open(str_enemy_crew_generate_opcrew_crw,
                             str_enemy_crew_generate_opcrew_crw + OPCREW_MODE_AT);
    if (crw == NULL) {
        error_exit(ERROR_CRW_OPEN);
    }
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        w->enemy_crew_hp[i] = 0;
    }
    SF3_GAME *game = &w->game;
    WorldEnemyCrew *ec = &w->enemy_crew;
    int16_t ac_sum = 0;
    int16_t thac0_sum = 0;
    int16_t level_sum = 0;
    game->enemy_archers = 0;
    game->enemy_crew_attack = 0;
    game->enemy_crew_ac = 0;
    game->enemy_avg_level = 0;
    if (personality == PERSONALITY_NONE) {
        game->enemy_crew_damage = 0;
        ec->enemy_treasure_level = 0;
        ec->enemy_level = 0;
        ec->enemy_crew_alive = 0;
        ec->enemy_sailing_crew = 0;
        ec->enemy_spare_crew = 0;
        ec->enemy_gunners = 0;
        crew_gen_word(crw, 0);
        file_close(crw);
        return;
    }
    game->enemy_crew_damage = CREW_DAMAGE;
    game->enemy_weapon_count = 0;
    int16_t gunners = 0;
    for (int i = 0; i < SHIP_SLOTS; i++) {
        if (game->enemy.slots[i].item != 0) {
            game->enemy_weapons[i].charges = 1;
            gunners = crew_gen_s16(gunners + game->enemy.slots[i].crew);
            game->enemy_weapon_count = crew_gen_lo(game->enemy_weapon_count + 1);
        }
    }
    ec->enemy_gunners = gunners;
    // F-1: the percent and the product in 32 bits; a product of 0 or less ends at the floor.
    int32_t pct;
    if (personality == PERSONALITY_SMALL) {
        pct = CREW_DRAW(rng, PCT_SMALL_SPAN) + PCT_SMALL_BASE;
    } else {
        pct = CREW_DRAW(rng, PCT_SPAN) + PCT_BASE;
        if (pct > PCT_CAP) {
            pct = PCT_CAP;
        }
    }
    if (g_prefs.difficulty == DIFFICULTY_EASY) {
        pct -= DIFFICULTY_STEP;
    } else if (g_prefs.difficulty == DIFFICULTY_HARD) {
        pct += DIFFICULTY_STEP;
    }
    const SHIP *ship = &game->enemy;
    int32_t crew = pct * ship->crew_max / PERCENT;
    if (crew < CREW_FLOOR) {
        crew = CREW_FLOOR;
    }
    int16_t count = (int16_t)crew;
    if (kind == KIND_ILLITHIDS) {
        count = ship->crew_max;
    }
    // F-2: the gunners' raise, then enemy_crew_count, then the spare crew's.
    const int16_t needed = crew_gen_s16(gunners + ship->crew_min);
    if (count < needed) {
        count = crew_gen_s16(needed + 1);
    }
    FILEOBJ *mnc = file_open(str_minenc_mnc, str_enemy_crew_generate_mode_r);
    CrewGenKind k = {0, 0, 0, 0, 0};
    if (crew_gen_read(mnc, kind, &k) < MNC_FIELDS) {
        proc_fatal(FATAL_PORT, 0, "enemy_crew_generate");
    }
    ec->enemy_treasure_level = crew_gen_lo(k.level + CREW_DRAW(rng, k.level_range));
    ec->enemy_level = crew_gen_lo(k.level + CREW_DRAW(rng, k.level_range));
    ec->enemy_crew_count = count;
    ec->enemy_sailing_crew = ship->crew_min;
    int16_t spare = crew_gen_s16(count - CREW_KEPT - ec->enemy_sailing_crew - gunners);
    if (spare < 1) {
        int16_t add = crew_gen_s16(1 - spare);
        spare = crew_gen_s16(spare + add);
        count = crew_gen_s16(count + add);
    }
    ec->enemy_spare_crew = spare;
    ec->enemy_crew_alive = count;
    if (count <= WORLD_GSF_ENEMY_CREW_HP && crew_gen_s16(ship->crew_max + CUT_MARGIN) < count) {
        count = crew_gen_s16(ship->crew_max + CUT_MARGIN);
    }
    crew_gen_word(crw, count);
    switch (kind) {
    case KIND_HUMANS:
        enemy_crew_humans(w, mnc, crw, count, k.level, k.ac, k.unused_21, k.level_range,
                          k.archer_pct, kind, &ac_sum, &thac0_sum, &level_sum, rng);
        break;
    case KIND_LIZARD_MEN:
        enemy_crew_lizardmen(w, mnc, crw, count, k.level, k.ac, k.unused_21, k.level_range,
                             k.archer_pct, kind, &ac_sum, &thac0_sum, &level_sum, rng);
        break;
    case KIND_ILLITHIDS:
        enemy_crew_illithids(w, mnc, crw, count, k.level, k.ac, k.unused_21, k.level_range,
                             k.archer_pct, kind, &ac_sum, &thac0_sum, &level_sum, rng);
        break;
    case KIND_BEHOLDER:
        error_exit(ERROR_BEHOLDER);
    default:
        if (kind >= 1 && kind <= KIND_ORCS) { // 1-5, 7-11
            enemy_crew_humanoids(w, mnc, crw, count, k.level, k.ac, k.unused_21, k.level_range,
                                 k.archer_pct, kind, &ac_sum, &thac0_sum, &level_sum, rng);
        } else if (kind >= KIND_UMBER_HULKS && kind <= KIND_OLD_MASTERS) {
            enemy_crew_neogi(w, mnc, crw, count, k.level, k.ac, k.unused_21, k.level_range,
                             k.archer_pct, kind, &ac_sum, &thac0_sum, &level_sum, rng);
        } else if (kind >= KIND_SKELETONS && kind <= KIND_LICH) {
            enemy_crew_undead(w, mnc, crw, count, k.level, k.ac, k.unused_21, k.level_range,
                              k.archer_pct, kind, &ac_sum, &thac0_sum, &level_sum, rng);
        }
        break;
    }
    file_close(mnc);
    if (count == 0) {
        proc_fatal(FATAL_PORT, 0, "enemy_crew_generate");
    }
    game->enemy_crew_ac = crew_gen_s8(crew_gen_lo(ac_sum / count));
    game->enemy_crew_attack = crew_gen_s8(crew_gen_lo(thac0_sum / count));
    game->enemy_avg_level = crew_gen_lo(level_sum / count);
    file_close(crw);
}
