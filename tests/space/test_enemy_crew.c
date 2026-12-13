// [DR-1.0.1 #224] space.enemy_crew (TA-1.0.1.8 §4.1, §4.2, §4.3, §4.4, §8, AD-4, AD-8, AD-17;
// TA-1.0.1 §4.3 rules 2 and 5; TA-1.0.1.5 AD-12; GD-1.0.1 RL-1, RL-4, RL-5, RL-8, PD-69, AC-32;
// coding plan CP_224 §4): game/space's enemy_crew_generate and its six crew builders against
// SJ_decomp docs/formats/SMALL.md "Enemy crews (MINENC.MNC)" (its table copied in below as
// literals) and CP_224 F-1 to F-11's readings of the disassembly, written into the doc_ model.
//
// Every case starts from the program images of engine/files, game/world and engine/util (begin),
// with SCRATCH/<leaf>/game an installation holding a synthetic MINENC.MNC (SMALL.md's 30 records)
// and ART/MONSTERS.CHR (31 records, record r: id r, race 6, class 20h, fixed_hp 1000 + r, gender r
// mod 3, item j 100 + j, name MON<r>, the rest 0), and SCRATCH/<leaf>/current the current game
// (OPCREW.CRW). The seven run on a local World and stream with sentinels; every case asserts
// g_world, g_sf3 and g_rand unchanged (TA-1.0.1.8 AD-4). g_prefs.difficulty is a global read
// (CP_219 R-1): begin sets it to 1 (NORMAL) and every row that changes it puts 1 back.
//
// The model (doc_*) builds each crew from SMALL.md and F-1 to F-11 on its own copy of the stream,
// decoding the members' records from the fixture's bytes and calling C4's char_roll on them as the
// builders do (CP_224 R-1): it gives the expected OPCREW.CRW bytes, table entries, sums, archers,
// counts and the stream's end. With the fixture every table entry is 1000 + the member's record, a
// literal checked beside the model. Seeds come from the test's own Borland generator or from the
// model by the events a row names (a row whose seed is not found fails).
//
// Built a second time with SPACE_ENEMY_CREW_EXITS as test_space_enemy_crew_exits, whose
// enemy_crew_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake. Each
// case writes its marker "<ID> ok" to stderr before its fatal call, and "returned" and exit 99
// after it. main refuses to run without SDL's dummy video driver, which keeps every fatal's box on
// stderr.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/content/content.h"
#include "engine/files/files.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/world/world.h"
#include "host/host.h"

#include <stdarg.h>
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

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

// ------------------------------------------------------------------------------ the fixture

enum { MNC_RECS = 30, MNC_REC = 35, MNC_SIZE = MNC_RECS * MNC_REC, CHR_RECS = 31 };
enum { SLOTS = 144, GSF_SLOTS = 120, SENTINEL = 0x5555, COUNTS_SENTINEL = 0x7777 };

// SMALL.md's table: the name and the five fields of each kind.
typedef struct DocKind {
    const char *name;
    int ac, level, archer, unused, range;
} DocKind;

static const DocKind doc_kinds[MNC_RECS] = {
    {"human", 8, 2, 75, 0, 3},    {"halfling", 8, 1, 75, 0, 2},    {"gnome", 8, 1, 75, 0, 2},
    {"elf", 8, 2, 75, 0, 2},      {"dwarve", 8, 2, 75, 0, 3},      {"aarakocra", 7, 2, 75, 0, 2},
    {"lizard", 7, 2, 75, 0, 2},   {"goblin", 6, 1, 75, 0, 1},      {"hobgoblin", 5, 2, 75, 0, 1},
    {"kobolds", 8, 1, 75, 0, 1},  {"orges", 6, 4, 75, 0, 1},       {"orc", 9, 1, 75, 0, 1},
    {"illithid", 5, 8, 75, 0, 3}, {"beholder", 0, 8, 0, 0, 10},    {"umber", 0, 8, 0, 0, 10},
    {"neogi", 3, 5, 75, 0, 5},    {"neog-master", 5, 20, 0, 0, 5}, {"skeleton", 7, 1, 0, 0, 1},
    {"zombie", 8, 2, 0, 0, 1},    {"ghoul", 6, 2, 0, 0, 2},        {"shadow", 7, 3, 0, 1, 2},
    {"wight", 5, 4, 0, 1, 2},     {"ghast", 4, 4, 0, 0, 2},        {"wraith", 4, 5, 0, 1, 2},
    {"mummy", 3, 6, 0, 1, 2},     {"spectre", 2, 7, 0, 1, 2},      {"vampire", 1, 9, 75, 1, 10},
    {"ghost", 0, 10, 0, 5, 1},    {"lich", 0, 11, 75, 1, 20},      {"lich", 0, 11, 75, 1, 20}};

static uint8_t mnc[MNC_SIZE];
static uint8_t chr[CHR_RECS * CHARACTER_SIZE];

static void fixture_build(void)
{
    memset(mnc, ' ', sizeof mnc);
    for (int k = 0; k < MNC_RECS; k++) {
        uint8_t *p = &mnc[(size_t)k * MNC_REC];
        memcpy(p, doc_kinds[k].name, strlen(doc_kinds[k].name));
        p[30] = (uint8_t)doc_kinds[k].ac;
        p[31] = (uint8_t)doc_kinds[k].level;
        p[32] = (uint8_t)doc_kinds[k].archer;
        p[33] = (uint8_t)doc_kinds[k].unused;
        p[34] = (uint8_t)doc_kinds[k].range;
    }
    for (int r = 0; r < CHR_RECS; r++) {
        CHARACTER c;
        memset(&c, 0, sizeof c);
        c.id = (int16_t)r;
        c.race = 6;
        c.class_bits = 0x20;
        c.fixed_hp = (int16_t)(1000 + r);
        c.gender = (uint8_t)(r % 3);
        for (int j = 0; j < 16; j++) {
            c.item_ids[j] = (int16_t)(100 + j);
        }
        snprintf(c.name, sizeof c.name, "MON%d", r);
        world_character_write(&c, &chr[(size_t)r * CHARACTER_SIZE]);
    }
}

static char root[PATH_LEN], game[PATH_LEN], art[PATH_LEN], cur[PATH_LEN];

// The local World and stream the seven run on; the globals' marks.
static World tw;
static BorlandRand trng;
#ifndef SPACE_ENEMY_CREW_EXITS
static World mark_world;
static Sf3SceneState mark_sf3;
static uint32_t mark_rand;
#endif

// The sentinels (CP_224 §4): enemy_crew_count 7777h, every table entry 5555h, the crew's bytes,
// treasure, level, enemy_weapon_count and every charges EEh, alive, sailing, spare, gunners 7777h.
static void sentinels(void)
{
    WorldEnemyCrew *ec = &tw.enemy_crew;
    ec->enemy_crew_count = COUNTS_SENTINEL;
    ec->enemy_crew_alive = COUNTS_SENTINEL;
    ec->enemy_sailing_crew = COUNTS_SENTINEL;
    ec->enemy_spare_crew = COUNTS_SENTINEL;
    ec->enemy_gunners = COUNTS_SENTINEL;
    ec->enemy_treasure_level = 0xEE;
    ec->enemy_level = 0xEE;
    for (int i = 0; i < SLOTS; i++) {
        tw.enemy_crew_hp[i] = SENTINEL;
    }
    SF3_GAME *g = &tw.game;
    g->enemy_crew_damage = 0xEE;
    g->enemy_archers = 0xEE;
    g->enemy_weapon_count = 0xEE;
    g->enemy_crew_ac = -18;
    g->enemy_crew_attack = -18;
    g->enemy_avg_level = 0xEE;
    for (int i = 0; i < 10; i++) {
        g->enemy_weapons[i].charges = 0xEE;
    }
}

// The three modules at their program image, SCRATCH/<leaf> fresh with installation (NULL: the
// synthetic one in game/, its MINENC.MNC the first mnc_len bytes, none for 0) and current/ the
// current game; the World zero but the sentinels; difficulty NORMAL; the globals marked.
static void begin_with(const char *leaf, const char *installation, size_t mnc_len)
{
    if (!host_init(true)) {
        exit(98);
    }
    files_reset();
    world_reset();
    util_reset();
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(game, sizeof game, "%s/game", root);
    snprintf(art, sizeof art, "%s/ART", game);
    snprintf(cur, sizeof cur, "%s/current", root);
    if (!host_remove_tree(root) || !host_make_dirs(art) || !host_make_dirs(cur)) {
        exit(98);
    }
    fixture_build();
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/MONSTERS.CHR", art);
    if (!host_save_file(path, chr, sizeof chr)) {
        exit(98);
    }
    if (mnc_len > 0) {
        snprintf(path, sizeof path, "%s/MINENC.MNC", game);
        if (!host_save_file(path, mnc, mnc_len)) {
            exit(98);
        }
    }
    if (!content_set_installation(installation != NULL ? installation : game)) {
        exit(98);
    }
    FilesPlaces places = {NULL, cur};
    files_set_places(&places);
    memset(&tw, 0, sizeof tw);
    trng.seed = 1;
    sentinels();
    g_prefs.difficulty = 1;
#ifndef SPACE_ENEMY_CREW_EXITS
    memcpy(&mark_world, &g_world, sizeof mark_world);
    memcpy(&mark_sf3, &g_sf3, sizeof mark_sf3);
    mark_rand = g_rand.seed;
#endif
}

static void begin(const char *leaf) { begin_with(leaf, NULL, MNC_SIZE); }

// The enemy ship: crew_max, crew_min, every slot empty.
static void ship_set(int crew_max, int crew_min)
{
    SHIP *s = &tw.game.enemy;
    s->crew_max = (uint8_t)crew_max;
    s->crew_min = (uint8_t)crew_min;
    for (int i = 0; i < 10; i++) {
        s->slots[i].item = 0;
        s->slots[i].crew = 0;
    }
}

static void slot_set(int i, int item, int crew)
{
    tw.game.enemy.slots[i].item = (int16_t)item;
    tw.game.enemy.slots[i].crew = (int16_t)crew;
}

#ifndef SPACE_ENEMY_CREW_EXITS

// ------------------------------------------------------------------------------ the generator

// Borland's generator, the test's own: the seed after n draws, the i-th draw (1-based) and its
// roll by k.
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

static uint32_t seed_after(uint32_t s, int n)
{
    for (int i = 0; i < n; i++) {
        s = lcg(s);
    }
    return s;
}

static int32_t draw_at(uint32_t seed, int i)
{
    return (int32_t)((seed_after(seed, i) >> 16) & 0x7FFF);
}

static int32_t roll_at(uint32_t seed, int i, int32_t k) { return draw_at(seed, i) * k / 0x8000; }

// The draws from seed to end (-1 beyond a million).
static long draws_between(uint32_t seed, uint32_t end)
{
    for (long n = 0; n < 1000000; n++) {
        if (seed == end) {
            return n;
        }
        seed = lcg(seed);
    }
    return -1;
}

// A roll the found seed must give: draw i by k within lo to hi.
typedef struct Roll {
    int i;
    int32_t k, lo, hi;
} Roll;

enum { ROLLS_MAX = 8 };

// The first seed from 1 whose draws give every roll; 0 when none below the bound.
static uint32_t seed_for(const Roll *want, size_t n)
{
    for (uint32_t s = 1; s < 50000000u; s++) {
        bool ok = true;
        for (size_t j = 0; ok && j < n; j++) {
            int32_t r = roll_at(s, want[j].i, want[j].k);
            ok = r >= want[j].lo && r <= want[j].hi;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

// seed_for of n rolls given as n groups of four ints (i, k, lo, hi).
static uint32_t seed_of(int n, ...)
{
    Roll want[ROLLS_MAX];
    va_list ap;
    va_start(ap, n);
    for (int j = 0; j < n && j < ROLLS_MAX; j++) {
        want[j].i = va_arg(ap, int);
        want[j].k = va_arg(ap, int);
        want[j].lo = va_arg(ap, int);
        want[j].hi = va_arg(ap, int);
    }
    va_end(ap);
    return seed_for(want, (size_t)(n < ROLLS_MAX ? n : ROLLS_MAX));
}

// g_world, g_sf3 and g_rand as begin left them.
static bool globals_kept(void)
{
    bool ok = memcmp(&mark_world, &g_world, sizeof mark_world) == 0 &&
              memcmp(&mark_sf3, &g_sf3, sizeof mark_sf3) == 0 && mark_rand == g_rand.seed;
    if (!ok) {
        fprintf(stderr, "a global changed\n");
    }
    return ok;
}

// ------------------------------------------------------------------------------ the model

// A 16-bit wrap and SAR 1 (the floor of half), written apart from src/.
static int w16(long v)
{
    long u = ((v % 65536) + 65536) % 65536;
    return (int)(u >= 32768 ? u - 65536 : u);
}

static int floor_half(int v) { return v >= 0 ? v / 2 : (v - 1) / 2; }

// A record's five fields as the model holds them.
typedef struct MK {
    int ac, level, archer, unused, range;
} MK;

static MK doc_mk(int kind)
{
    MK k = {doc_kinds[kind].ac, doc_kinds[kind].level, doc_kinds[kind].archer,
            doc_kinds[kind].unused, doc_kinds[kind].range};
    return k;
}

enum { MEMBERS_MAX = 160, EVENTS_MAX = 48 };

// The model's state for one crew: its stream, the files it reads, the record it reuses (F-10),
// the sums, the members and the events a row may name, and the expected OPCREW.CRW records.
typedef struct Model {
    BorlandRand rng;
    const uint8_t *mnc;
    size_t mnc_n;
    const uint8_t *chr;
    size_t chr_n;
    CHARACTER rec;
    int index;
    bool overflow;
    int16_t ac_sum, thac0_sum, level_sum;
    uint8_t archers;
    long builder_draws;
    int16_t hp[MEMBERS_MAX];
    int mon[MEMBERS_MAX], lvl[MEMBERS_MAX], ai[MEMBERS_MAX];
    int bonus_draw[MEMBERS_MAX], range_draw[MEMBERS_MAX], archer_draw[MEMBERS_MAX];
    int gender_draw[MEMBERS_MAX];
    int nrolls, roll[EVENTS_MAX];
    int ngroups, gdraw[EVENTS_MAX], gsize[EVENTS_MAX];
    int dice, target, target_index;
    bool in_builder;
    uint8_t out[MEMBERS_MAX * CHARACTER_SIZE];
} Model;

// The model on the fixture's files (or a row's), from seed; the sums 0, out left as it is.
static void m_init(Model *m, uint32_t seed, const uint8_t *mnc_bytes, size_t mnc_n,
                   const uint8_t *chr_bytes, size_t chr_n)
{
    memset(m, 0, offsetof(Model, out));
    m->rng.seed = seed;
    m->mnc = mnc_bytes;
    m->mnc_n = mnc_n;
    m->chr = chr_bytes;
    m->chr_n = chr_n;
    m->dice = -1;
    m->target = -99;
}

static void m_fixture(Model *m, uint32_t seed)
{
    m_init(m, seed, mnc, sizeof mnc, chr, sizeof chr);
}

// A draw scaled by span, truncating (LDIV); a builder's draws counted.
static int m_draw(Model *m, int span)
{
    m->rng.seed = lcg(m->rng.seed);
    long r = (long)((m->rng.seed >> 16) & 0x7FFF);
    if (m->in_builder) {
        m->builder_draws++;
    }
    return (int)(r * span / 0x8000);
}

// count dice of sides (dice_roll's draws).
static int m_dice(Model *m, int count, int sides)
{
    bool in = m->in_builder;
    m->in_builder = false;
    int sum = 0;
    for (int i = 0; i < count; i++) {
        sum += m_draw(m, sides) + 1;
    }
    m->in_builder = in;
    return sum;
}

// MINENC.MNC's five fields of kind laid over *k (a negative kind's seek is refused: offset 0);
// the count read.
static int m_read(const Model *m, int kind, MK *k)
{
    long off = kind < 0 ? 0 : (long)kind * MNC_REC + 30;
    int n = 0;
    int *f[5] = {&k->ac, &k->level, &k->archer, &k->unused, &k->range};
    for (int i = 0; i < 5; i++) {
        if ((size_t)(off + i) < m->mnc_n) {
            int v = m->mnc[off + i];
            *f[i] = v < 128 ? v : v - 256;
            n++;
        }
    }
    return n;
}

// The leaders of kind 0 (F-9): classes, icons.
static const uint8_t doc_classes[9] = {1, 1, 0x20, 0x20, 4, 4, 8, 0x10, 0x40};
static const uint8_t doc_icons[9] = {0x15, 0x15, 0x17, 0x17, 0x16, 0x16, 0x16, 0x16, 0x18};

// One member (F-7): level L already drawn; leader -1 or the leader's place.
static void m_member(Model *m, int monster, int L, const MK *k, int ai, int leader, int bonus,
                     int range)
{
    if (m->index >= MEMBERS_MAX) {
        m->overflow = true;
        return;
    }
    int i = m->index;
    m->bonus_draw[i] = bonus;
    m->range_draw[i] = range;
    m->level_sum = (int16_t)w16(m->level_sum + L);
    m->ac_sum = (int16_t)w16(m->ac_sum + k->ac - floor_half(L));
    m->thac0_sum = (int16_t)w16(m->thac0_sum + 20 - L);
    m->archer_draw[i] = m_draw(m, 100);
    if (m->archer_draw[i] < k->archer) {
        m->archers = (uint8_t)(m->archers + 1);
    }
    uint8_t rec[CHARACTER_SIZE];
    world_character_write(&m->rec, rec);
    size_t off = (size_t)(uint16_t)((monster + 1) * CHARACTER_SIZE);
    if (off < m->chr_n) {
        size_t n = m->chr_n - off < CHARACTER_SIZE ? m->chr_n - off : CHARACTER_SIZE;
        memcpy(rec, m->chr + off, n);
    }
    world_character_read(rec, &m->rec);
    m->rec.level = (uint8_t)(L & 0xFF);
    if (leader >= 0) {
        m->rec.class_bits = doc_classes[leader];
        if (doc_classes[leader] == 1) {
            m->rec.item_ids[0] = 0x14;
            m->rec.item_ids[1] = 0x14;
            m->rec.item_ids[3] = 0x14;
        } else if (doc_classes[leader] == 0x20) {
            m->rec.item_ids[0] = 0x17;
            m->rec.item_ids[1] = 0;
            m->rec.item_ids[2] = 0;
            m->rec.item_ids[3] = 0;
            m->rec.item_ids[4] = 0;
            m->rec.item_ids[5] = 0x24;
        }
    }
    m->gender_draw[i] = -1;
    if (m->rec.gender < 2) {
        m->gender_draw[i] = m_draw(m, 100);
        m->rec.gender = (uint8_t)(m->gender_draw[i] >= 90 ? 1 : 0);
    }
    bool in = m->in_builder;
    m->in_builder = false;
    char_roll(&m->rec, &m->rng);
    m->in_builder = in;
    if (leader >= 0) {
        m->rec.icon = doc_icons[leader];
    }
    m->hp[i] = m->rec.hp;
    m->rec.ai = (uint8_t)ai;
    m->mon[i] = monster;
    m->lvl[i] = L;
    m->ai[i] = ai;
    world_character_write(&m->rec, &m->out[(size_t)i * CHARACTER_SIZE]);
    m->index++;
}

// A member at level + rand(range).
static void m_plain(Model *m, int monster, const MK *k, int ai)
{
    if (m->index >= MEMBERS_MAX) {
        m->overflow = true;
        return;
    }
    int r = m_draw(m, k->range);
    m_member(m, monster, k->level + r, k, ai, -1, -1, r);
}

static void m_roll(Model *m, int r)
{
    if (m->nrolls < EVENTS_MAX) {
        m->roll[m->nrolls++] = r;
    }
}

static int m_group_size(Model *m, int draw)
{
    int size = m_draw(m, 4) + 1;
    if (m->ngroups < EVENTS_MAX) {
        m->gdraw[m->ngroups] = draw;
        m->gsize[m->ngroups++] = size;
    }
    return size;
}

// SMALL.md's builders (with F-6, F-7, F-9).
static void doc_humans(Model *m, int count, MK k)
{
    for (int i = 0; i < 9 && !m->overflow; i++) {
        int b = m_draw(m, 5);
        int r = m_draw(m, k.range);
        m_member(m, 0, k.level + b + 4 + r, &k, 1, i, b, r);
    }
    while (m->index < count && !m->overflow) {
        int roll = m_draw(m, 100);
        m_roll(m, roll);
        if (roll >= 20) {
            break;
        }
        int g = m_draw(m, 5);
        m_read(m, g, &k);
        int size = m_group_size(m, g);
        for (int i = 0; i < size; i++) {
            m_plain(m, g, &k, 1);
        }
    }
    m_read(m, 0, &k);
    while (m->index < count && !m->overflow) {
        m_plain(m, 0, &k, 1);
    }
}

static int doc_sub(int kind)
{
    if (kind == 10) {
        return 8;
    }
    return kind == 5 ? 6 : kind;
}

static void doc_humanoids(Model *m, int count, MK k, int kind)
{
    int s = doc_sub(kind);
    for (int i = 0; i < 5 && !m->overflow; i++) {
        int b = s >= 5 ? m_draw(m, 6) : -1;
        int r = m_draw(m, k.range);
        m_member(m, s, k.level + (b < 0 ? 0 : b) + 3 + r, &k, 1, -1, b, r);
    }
    while (m->index < count && !m->overflow) {
        int roll = m_draw(m, 100);
        m_roll(m, roll);
        if (roll >= 10) {
            break;
        }
        int d = m_draw(m, 11);
        int g = doc_sub(d);
        m_read(m, g, &k);
        int size = m_group_size(m, d);
        for (int i = 0; i < size; i++) {
            m_plain(m, g, &k, 1);
        }
    }
    m_read(m, s, &k);
    while (m->index < count && !m->overflow) {
        m_plain(m, s, &k, 1);
    }
}

static void doc_lizardmen(Model *m, int count, MK k, int kind)
{
    for (int i = 0; i < 5 && !m->overflow; i++) {
        int b = m_draw(m, 3);
        int r = m_draw(m, k.range);
        m_member(m, kind, k.level + b + 2 + r, &k, 1, -1, b, r);
    }
    while (m->index < count && !m->overflow) {
        int roll = m_draw(m, 100);
        m_roll(m, roll);
        if (roll >= 5) {
            break;
        }
        int d = m_draw(m, 12);
        int g = d == 10 ? 8 : d;
        m_read(m, g, &k);
        int size = m_group_size(m, d);
        for (int i = 0; i < size; i++) {
            m_plain(m, g, &k, 1);
        }
    }
    m_read(m, 6, &k);
    while (m->index < count && !m->overflow) {
        m_plain(m, 6, &k, 1);
    }
}

static void doc_illithids(Model *m, int count, MK k, int kind)
{
    m->dice = m_dice(m, 3, 4);
    for (int i = 0; i < m->dice && !m->overflow; i++) {
        m_plain(m, kind, &k, 1);
    }
    while (m->index < count && !m->overflow) {
        int g = m_draw(m, 5);
        m_read(m, g, &k);
        int size = m_group_size(m, g);
        for (int i = 0; i < size && !m->overflow; i++) {
            int b = m_draw(m, 2);
            m_member(m, g, b + 1, &k, 1, -1, b, -1);
        }
    }
}

static void doc_neogi(Model *m, int count, MK k)
{
    m->dice = m_dice(m, 2, 4);
    for (int i = 0; i < m->dice && !m->overflow; i++) {
        m_plain(m, 15, &k, 1);
    }
    m_read(m, 14, &k);
    while (m->index < count && !m->overflow) {
        m_plain(m, 14, &k, 1);
    }
}

static void doc_undead(Model *m, int count, MK k, int kind)
{
    m_plain(m, kind, &k, 1);
    m_read(m, kind - 1, &k);
    m->dice = m_dice(m, 2, 4);
    for (int i = 0; i < m->dice && !m->overflow; i++) {
        m_plain(m, kind - 1, &k, 1);
    }
    m_read(m, 17, &k);
    int share = m_draw(m, 100);
    m->target_index = m->index;
    m->target = w16((long)w16(count - m->index) * share) / 100;
    while (m->index < count && m->index < m->target && !m->overflow) {
        m_plain(m, 17, &k, 3);
    }
    m_read(m, 18, &k);
    while (m->index < count && !m->overflow) {
        m_plain(m, 18, &k, 3);
    }
}

// The builders as the tests name them.
enum { B_HUMANS, B_HUMANOIDS, B_LIZARDMEN, B_ILLITHIDS, B_NEOGI, B_UNDEAD, B_NONE };

static void doc_build(Model *m, int b, int count, MK k, int kind)
{
    m->in_builder = true;
    switch (b) {
    case B_HUMANS:
        doc_humans(m, count, k);
        break;
    case B_HUMANOIDS:
        doc_humanoids(m, count, k, kind);
        break;
    case B_LIZARDMEN:
        doc_lizardmen(m, count, k, kind);
        break;
    case B_ILLITHIDS:
        doc_illithids(m, count, k, kind);
        break;
    case B_NEOGI:
        doc_neogi(m, count, k);
        break;
    case B_UNDEAD:
        doc_undead(m, count, k, kind);
        break;
    default:
        break;
    }
    m->in_builder = false;
}

// SMALL.md's builder table by kind (13: the error exit, B_NONE here).
static int doc_builder(int kind)
{
    if (kind == 0) {
        return B_HUMANS;
    }
    if (kind == 6) {
        return B_LIZARDMEN;
    }
    if (kind == 12) {
        return B_ILLITHIDS;
    }
    if (kind >= 1 && kind <= 11) {
        return B_HUMANOIDS;
    }
    if (kind >= 14 && kind <= 16) {
        return B_NEOGI;
    }
    if (kind >= 17 && kind <= 28) {
        return B_UNDEAD;
    }
    return B_NONE;
}

// What enemy_crew_generate leaves.
typedef struct GenWant {
    int word, count, alive, sailing, spare, gunners, treasure, level, weapon_count, damage;
    int ac, attack, avg;
    bool count_written;
    uint8_t charges[10];
} GenWant;

// The generator (SMALL.md's reader steps with F-1 to F-4): orig_cut keeps the original's cut at
// every count (for GD:AC-32's comparison).
static void doc_generate(Model *m, int kind, int pers, int difficulty, const SHIP *ship,
                         bool orig_cut, GenWant *g)
{
    memset(g, 0, sizeof *g);
    for (int i = 0; i < 10; i++) {
        g->charges[i] = 0xEE;
    }
    g->weapon_count = 0xEE;
    if (pers == 6) {
        return;
    }
    g->damage = 8;
    g->weapon_count = 0;
    int gunners = 0;
    for (int i = 0; i < 10; i++) {
        if (ship->slots[i].item != 0) {
            g->charges[i] = 1;
            gunners = w16(gunners + ship->slots[i].crew);
            g->weapon_count++;
        }
    }
    g->gunners = gunners;
    long pct;
    if (pers == 7) {
        pct = m_draw(m, 20) + 5;
    } else {
        pct = m_draw(m, 80) + 45;
        pct = pct > 110 ? 110 : pct;
    }
    if (difficulty == 0) {
        pct -= 10;
    } else if (difficulty == 2) {
        pct += 10;
    }
    long count = pct * ship->crew_max / 100;
    if (count < 3) {
        count = 3;
    }
    if (kind == 12) {
        count = ship->crew_max;
    }
    if (count < w16(gunners + ship->crew_min)) {
        count = gunners + ship->crew_min + 1;
    }
    MK k = {0, 0, 0, 0, 0};
    (void)m_read(m, kind, &k);
    g->treasure = (k.level + m_draw(m, k.range)) & 0xFF;
    g->level = (k.level + m_draw(m, k.range)) & 0xFF;
    g->count = (int)count;
    g->count_written = true;
    g->sailing = ship->crew_min;
    int spare = w16(count - 2 - ship->crew_min - gunners);
    if (spare < 1) {
        count += 1 - spare;
        spare = 1;
    }
    g->spare = spare;
    g->alive = (int)count;
    if ((orig_cut || count <= GSF_SLOTS) && ship->crew_max + 10 < count) {
        count = ship->crew_max + 10;
    }
    g->word = (int)count;
    doc_build(m, doc_builder(kind), (int)count, k, kind);
    if (count != 0) {
        g->ac = (int)(int8_t)(uint8_t)((m->ac_sum / count) & 0xFF);
        g->attack = (int)(int8_t)(uint8_t)((m->thac0_sum / count) & 0xFF);
        g->avg = (int)((m->level_sum / count) & 0xFF);
    }
}

// ------------------------------------------------------------------------------ the checks

// The current game's OPCREW.CRW: the count word (none for -1), then the model's records.
static bool crw_is(int word, const Model *m)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/OPCREW.CRW", cur);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    if (got == NULL) {
        fprintf(stderr, "OPCREW.CRW: missing\n");
        return false;
    }
    size_t head = word < 0 ? 0 : 2;
    size_t want_n = head + (size_t)m->index * CHARACTER_SIZE;
    bool ok = n == want_n;
    if (ok && word >= 0) {
        ok = got[0] == (uint8_t)(word & 0xFF) && got[1] == (uint8_t)((word >> 8) & 0xFF);
    }
    if (ok) {
        ok = memcmp(got + head, m->out, want_n - head) == 0;
    }
    if (!ok) {
        size_t at = head;
        while (at < n && at < want_n && got[at] == m->out[at - head]) {
            at++;
        }
        fprintf(stderr, "OPCREW.CRW: %zu bytes, want %zu (word %d); first difference at %zu\n", n,
                want_n, word, at);
    }
    host_free(got);
    return ok;
}

// Record i of OPCREW.CRW (after a word when word is true).
static bool crw_record(int i, bool word, CHARACTER *out)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/OPCREW.CRW", cur);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    size_t at = (word ? 2u : 0u) + (size_t)i * CHARACTER_SIZE;
    bool ok = got != NULL && n >= at + CHARACTER_SIZE;
    if (ok) {
        world_character_read(got + at, out);
    }
    host_free(got);
    return ok;
}

static size_t crw_size(void)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/OPCREW.CRW", cur);
    size_t n = 0;
    uint8_t *got = host_load_file(path, &n);
    host_free(got);
    return got != NULL ? n : 0;
}

// The table: the model's entries below its index (with the fixture, also 1000 + the record),
// rest from there on.
static bool table_is(const Model *m, int rest, bool fixture)
{
    for (int i = 0; i < SLOTS; i++) {
        int want = i < m->index ? m->hp[i] : rest;
        if (tw.enemy_crew_hp[i] != want ||
            (fixture && i < m->index && tw.enemy_crew_hp[i] != 1000 + m->mon[i] + 1)) {
            fprintf(stderr, "entry %d: %d, want %d\n", i, tw.enemy_crew_hp[i], want);
            return false;
        }
    }
    return true;
}

#define CHECK(cond, ...)                                                                           \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, __VA_ARGS__);                                                          \
            return false;                                                                          \
        }                                                                                          \
    } while (0)

// enemy_crew_generate on tw from seed at difficulty against the model on the installation's files
// (fixture, or the given bytes): the stream's end, OPCREW.CRW, the table, the counts and bytes.
static bool gen_run_on(Model *m, GenWant *g, int16_t kind, int16_t pers, int difficulty,
                       uint32_t seed, const uint8_t *mnc_bytes, size_t mnc_n,
                       const uint8_t *chr_bytes, size_t chr_n, bool fixture)
{
    SHIP ship = tw.game.enemy;
    m_init(m, seed, mnc_bytes, mnc_n, chr_bytes, chr_n);
    doc_generate(m, kind, pers, difficulty, &ship, false, g);
    CHECK(!m->overflow, "model overflow\n");
    g_prefs.difficulty = (int16_t)difficulty;
    trng.seed = seed;
    enemy_crew_generate(&tw, kind, pers, &trng);
    g_prefs.difficulty = 1;
    CHECK(trng.seed == m->rng.seed, "stream: %ld draws, model %ld\n",
          draws_between(seed, trng.seed), draws_between(seed, m->rng.seed));
    CHECK(crw_is(pers == 6 ? 0 : g->word, m), "file\n");
    CHECK(table_is(m, 0, fixture), "table\n");
    const WorldEnemyCrew *ec = &tw.enemy_crew;
    const SF3_GAME *gm = &tw.game;
    int count_want = g->count_written ? g->count : COUNTS_SENTINEL;
    CHECK(ec->enemy_crew_count == count_want, "count %d, want %d\n", ec->enemy_crew_count,
          count_want);
    CHECK(ec->enemy_crew_alive == g->alive && ec->enemy_sailing_crew == g->sailing &&
              ec->enemy_spare_crew == g->spare && ec->enemy_gunners == g->gunners,
          "alive %d sailing %d spare %d gunners %d, want %d %d %d %d\n", ec->enemy_crew_alive,
          ec->enemy_sailing_crew, ec->enemy_spare_crew, ec->enemy_gunners, g->alive, g->sailing,
          g->spare, g->gunners);
    CHECK(ec->enemy_treasure_level == g->treasure && ec->enemy_level == g->level,
          "treasure %d level %d, want %d %d\n", ec->enemy_treasure_level, ec->enemy_level,
          g->treasure, g->level);
    CHECK(gm->enemy_crew_damage == g->damage && gm->enemy_archers == m->archers &&
              gm->enemy_weapon_count == g->weapon_count,
          "damage %d archers %d weapons %d, want %d %d %d\n", gm->enemy_crew_damage,
          gm->enemy_archers, gm->enemy_weapon_count, g->damage, m->archers, g->weapon_count);
    CHECK(gm->enemy_crew_ac == g->ac && gm->enemy_crew_attack == g->attack &&
              gm->enemy_avg_level == g->avg,
          "ac %d attack %d avg %d, want %d %d %d\n", gm->enemy_crew_ac, gm->enemy_crew_attack,
          gm->enemy_avg_level, g->ac, g->attack, g->avg);
    for (int i = 0; i < 10; i++) {
        CHECK(gm->enemy_weapons[i].charges == g->charges[i], "charges %d\n", i);
    }
    return true;
}

static Model mod, mod2, msearch;
static GenWant gw, gw2;

static bool gen_run(int16_t kind, int16_t pers, int difficulty, uint32_t seed)
{
    if (seed == 0) {
        fprintf(stderr, "no seed\n");
        return false;
    }
    return gen_run_on(&mod, &gw, kind, pers, difficulty, seed, mnc, sizeof mnc, chr, sizeof chr,
                      true);
}

typedef void (*Builder)(World *, FILEOBJ *, FILEOBJ *, int16_t, int8_t, int8_t, int8_t, int8_t,
                        int8_t, int16_t, int16_t *, int16_t *, int16_t *, BorlandRand *);
static const Builder builders[6] = {enemy_crew_humans,    enemy_crew_humanoids,
                                    enemy_crew_lizardmen, enemy_crew_illithids,
                                    enemy_crew_neogi,     enemy_crew_undead};

// A builder called directly (MINENC.MNC "r" and OPCREW.CRW "w" opened by the test, the sums 100,
// 200, 300, archers 10) against the model: the stream, the sums, archers, the file, the table
// (5555h past the members).
static bool build_run(int b, int16_t count, int16_t kind, MK k, uint32_t seed)
{
    CHECK(seed != 0, "no seed\n");
    m_init(&mod, seed, mnc, sizeof mnc, chr, sizeof chr);
    if (tw.game.enemy_archers == 0xEE) {
        tw.game.enemy_archers = 10;
    }
    mod.archers = tw.game.enemy_archers;
    mod.ac_sum = 100;
    mod.thac0_sum = 200;
    mod.level_sum = 300;
    doc_build(&mod, b, count, k, kind);
    CHECK(!mod.overflow, "model overflow\n");
    trng.seed = seed;
    FILEOBJ *mf = file_open("minenc.mnc", "r");
    FILEOBJ *cf = file_open("opcrew.crw", "w");
    CHECK(mf != NULL && cf != NULL, "open\n");
    int16_t a = 100;
    int16_t t = 200;
    int16_t l = 300;
    builders[b](&tw, mf, cf, count, (int8_t)k.level, (int8_t)k.ac, (int8_t)k.unused,
                (int8_t)k.range, (int8_t)k.archer, kind, &a, &t, &l, &trng);
    file_close(cf);
    file_close(mf);
    CHECK(trng.seed == mod.rng.seed, "stream: %ld draws, model %ld\n",
          draws_between(seed, trng.seed), draws_between(seed, mod.rng.seed));
    CHECK(a == mod.ac_sum && t == mod.thac0_sum && l == mod.level_sum,
          "sums %d %d %d, want %d %d %d\n", a, t, l, mod.ac_sum, mod.thac0_sum, mod.level_sum);
    CHECK(tw.game.enemy_archers == mod.archers, "archers %d, want %d\n", tw.game.enemy_archers,
          mod.archers);
    CHECK(crw_is(-1, &mod), "file\n");
    CHECK(table_is(&mod, SENTINEL, true), "table\n");
    return true;
}

// The events a seed search asks of the model (-1, or -99 for tgap: any).
typedef struct Ev {
    int nrolls, roll[4];
    int ngroups, gdraw[4], gsize[4];
    int dice, tgap, bonus0, range0, archer0, gender0;
    int min_index, max_index;
} Ev;

static Ev ev_any(void)
{
    Ev e;
    memset(&e, 0xFF, sizeof e); // every int -1
    e.tgap = -99;
    return e;
}

static bool ev_match(const Model *m, const Ev *e)
{
    if (m->overflow || (e->nrolls >= 0 && m->nrolls != e->nrolls) ||
        (e->ngroups >= 0 && m->ngroups != e->ngroups)) {
        return false;
    }
    for (int i = 0; i < 4; i++) {
        if (e->roll[i] >= 0 && (i >= m->nrolls || m->roll[i] != e->roll[i])) {
            return false;
        }
        if (e->gdraw[i] >= 0 && (i >= m->ngroups || m->gdraw[i] != e->gdraw[i])) {
            return false;
        }
        if (e->gsize[i] >= 0 && (i >= m->ngroups || m->gsize[i] != e->gsize[i])) {
            return false;
        }
    }
    return (e->dice < 0 || m->dice == e->dice) &&
           (e->tgap == -99 || m->target - m->target_index == e->tgap) &&
           (e->bonus0 < 0 || m->bonus_draw[0] == e->bonus0) &&
           (e->range0 < 0 || m->range_draw[0] == e->range0) &&
           (e->archer0 < 0 || m->archer_draw[0] == e->archer0) &&
           (e->gender0 < 0 || m->gender_draw[0] == e->gender0) &&
           (e->min_index < 0 || m->index >= e->min_index) &&
           (e->max_index < 0 || m->index <= e->max_index);
}

// The first seed whose direct build of b gives e; 0 when none below the bound.
static uint32_t build_seed(int b, int count, int kind, MK k, const Ev *e)
{
    for (uint32_t s = 1; s < 400000u; s++) {
        m_fixture(&msearch, s);
        doc_build(&msearch, b, count, k, kind);
        if (ev_match(&msearch, e)) {
            return s;
        }
    }
    return 0;
}

// ------------------------------------------------------------------------------ EG: the generator

// EG-1: personality 6 without MINENC.MNC: no draw, no fatal; the bytes and counts 0, the word 0,
// enemy_crew_count and the weapons untouched, every entry 0. [DR-1.0.1 #252] OPCREW.CRW made anew
// ("w"): a stale file of 100 FFh bytes before leaves the word alone (the audit's OFF-01ae5c5f:
// the mode one byte on is "", an append).
UTEST(enemy_crew, EG_1_personality_6)
{
    begin_with("eg1", NULL, 0);
    char stale_path[PATH_LEN];
    snprintf(stale_path, sizeof stale_path, "%s/OPCREW.CRW", cur);
    uint8_t stale[100];
    memset(stale, 0xFF, sizeof stale);
    ASSERT_TRUE(host_save_file(stale_path, stale, sizeof stale));
    ship_set(50, 5);
    slot_set(0, 5, 3);
    ASSERT_TRUE(gen_run(0, 6, 1, 1));
    EXPECT_EQ(1u, trng.seed);
    EXPECT_EQ(N(2), N(crw_size()));
    EXPECT_EQ(N(COUNTS_SENTINEL), N(tw.enemy_crew.enemy_crew_count));
    EXPECT_EQ(N(0xEE), N(tw.game.enemy_weapons[0].charges));
    EXPECT_EQ(N(0xEE), N(tw.game.enemy_weapon_count));
    EXPECT_EQ(N(0), N(tw.enemy_crew_hp[0]));
    EXPECT_EQ(N(0), N(tw.enemy_crew_hp[SLOTS - 1]));
    EXPECT_EQ(N(0), N(tw.game.enemy_archers));
    EXPECT_EQ(N(0), N(tw.game.enemy_crew_damage));
    EXPECT_TRUE(globals_kept());
}

// EG-2: kind 29: the whole table cleared, entries 0 and 143 included; three draws.
UTEST(enemy_crew, EG_2_clear)
{
    begin("eg2");
    ship_set(10, 0);
    ASSERT_TRUE(gen_run(29, 1, 1, 7));
    EXPECT_EQ(seed_after(7, 3), trng.seed);
    for (int i = 0; i < SLOTS; i++) {
        EXPECT_EQ(N(0), N(tw.enemy_crew_hp[i]));
    }
    int pct = roll_at(7, 1, 80) + 45;
    int want = (pct > 110 ? 110 : pct) * 10 / 100;
    EXPECT_EQ(N(want < 3 ? 3 : want), N(gw.word));
    EXPECT_TRUE(globals_kept());
}

// EG-3: the weapons: slots 0 and 9 counted, slot 4 (no item) skipped.
UTEST(enemy_crew, EG_3_weapons)
{
    begin("eg3");
    ship_set(100, 0);
    slot_set(0, 5, 3);
    slot_set(4, 0, 50);
    slot_set(9, 7, 4);
    ASSERT_TRUE(gen_run(29, 1, 1, 11));
    EXPECT_EQ(N(1), N(tw.game.enemy_weapons[0].charges));
    EXPECT_EQ(N(0xEE), N(tw.game.enemy_weapons[4].charges));
    EXPECT_EQ(N(1), N(tw.game.enemy_weapons[9].charges));
    EXPECT_EQ(N(2), N(tw.game.enemy_weapon_count));
    EXPECT_EQ(N(7), N(tw.enemy_crew.enemy_gunners));
    EXPECT_EQ(N(8), N(tw.game.enemy_crew_damage));
    EXPECT_TRUE(globals_kept());
}

// EG-4: the percent's cap at 110 (rand(80) 64, 65, 66), and personality 7's 5 + rand(20).
UTEST(enemy_crew, EG_4_percent)
{
    static const struct {
        int pers, span, draw, want;
    } rows[7] = {{1, 80, 0, 45},   {1, 80, 64, 109}, {1, 80, 65, 110}, {1, 80, 66, 110},
                 {1, 80, 79, 110}, {7, 20, 0, 5},    {7, 20, 19, 24}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("eg4");
        ship_set(100, 0);
        uint32_t seed = seed_of(1, 1, rows[i].span, rows[i].draw, rows[i].draw);
        ASSERT_TRUE(gen_run(29, (int16_t)rows[i].pers, 1, seed));
        EXPECT_EQ(N(rows[i].want), N(tw.enemy_crew.enemy_crew_count));
        EXPECT_EQ(N(rows[i].want), N(gw.word));
        EXPECT_EQ(seed_after(seed, 3), trng.seed);
        EXPECT_TRUE(globals_kept());
    }
}

// EG-5: the difficulty: EASY - 10, NORMAL, HARD + 10, 3 as NORMAL; personality 7 on EASY at -5 %
// and 2 % floored at 3; HARD at 120 % cut to 110 in the word.
UTEST(enemy_crew, EG_5_difficulty)
{
    static const struct {
        int pers, diff, span, draw, count, word;
    } rows[7] = {{1, 0, 80, 55, 90, 90},   {1, 1, 80, 55, 100, 100}, {1, 2, 80, 55, 110, 110},
                 {1, 3, 80, 55, 100, 100}, {7, 0, 20, 0, 3, 3},      {7, 0, 20, 7, 3, 3},
                 {1, 2, 80, 79, 120, 110}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("eg5");
        ship_set(100, 0);
        uint32_t seed = seed_of(1, 1, rows[i].span, rows[i].draw, rows[i].draw);
        ASSERT_TRUE(gen_run(29, (int16_t)rows[i].pers, rows[i].diff, seed));
        EXPECT_EQ(N(rows[i].count), N(tw.enemy_crew.enemy_crew_count));
        EXPECT_EQ(N(rows[i].word), N(gw.word));
        EXPECT_EQ(N(1), N(g_prefs.difficulty));
        EXPECT_TRUE(globals_kept());
    }
}

// EG-6: the quotient at 99 % and 100 % (catches / 100 off by one) and the floor 2/3/4.
UTEST(enemy_crew, EG_6_quotient)
{
    static const struct {
        int max, draw, want;
    } rows[5] = {{40, 54, 39}, {40, 55, 40}, {3, 54, 3}, {3, 55, 3}, {4, 55, 4}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("eg6");
        ship_set(rows[i].max, 0);
        uint32_t seed = seed_of(1, 1, 80, rows[i].draw, rows[i].draw);
        ASSERT_TRUE(gen_run(29, 1, 1, seed));
        EXPECT_EQ(N(rows[i].want), N(tw.enemy_crew.enemy_crew_count));
        EXPECT_TRUE(globals_kept());
    }
}

// EG-7: kind 12 takes crew_max itself (0: count 0, raised to 3 by the spare crew; 50 at 45 %),
// kind 11 the percent (22).
UTEST(enemy_crew, EG_7_illithid_count)
{
    static const struct {
        int kind, max, count, alive;
    } rows[3] = {{12, 0, 0, 3}, {12, 50, 50, 50}, {11, 50, 22, 22}};
    uint32_t seed = seed_of(1, 1, 80, 0, 0);
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("eg7");
        ship_set(rows[i].max, 0);
        ASSERT_TRUE(gen_run((int16_t)rows[i].kind, 1, 1, seed));
        EXPECT_EQ(N(rows[i].count), N(tw.enemy_crew.enemy_crew_count));
        EXPECT_EQ(N(rows[i].alive), N(tw.enemy_crew.enemy_crew_alive));
        EXPECT_EQ(N(rows[i].alive), N(gw.word));
        EXPECT_TRUE(globals_kept());
    }
}

// EG-8: the gunners' raise and the spare crew's, both ways (count 45, gunners 20).
UTEST(enemy_crew, EG_8_raises)
{
    static const struct {
        int min, count, alive, spare;
    } rows[5] = {
        {26, 47, 49, 1}, {25, 45, 48, 1}, {23, 45, 46, 1}, {22, 45, 45, 1}, {21, 45, 45, 2}};
    uint32_t seed = seed_of(1, 1, 80, 0, 0);
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("eg8");
        ship_set(100, rows[i].min);
        slot_set(2, 1, 20);
        ASSERT_TRUE(gen_run(29, 1, 1, seed));
        const WorldEnemyCrew *ec = &tw.enemy_crew;
        EXPECT_EQ(N(rows[i].count), N(ec->enemy_crew_count));
        EXPECT_EQ(N(rows[i].alive), N(ec->enemy_crew_alive));
        EXPECT_EQ(N(rows[i].spare), N(ec->enemy_spare_crew));
        EXPECT_EQ(N(rows[i].min), N(ec->enemy_sailing_crew));
        EXPECT_EQ(N(20), N(ec->enemy_gunners));
        EXPECT_TRUE(globals_kept());
    }
}

// EG-9: the cut at crew_max + 10 (alive 60 / 61) and GD:PD-69's guard at 120 / 121: HARD 120 cut
// to 110, 121 and 133 uncut (the original's 110, 111, 121); kind 0 builds 110 and 121.
UTEST(enemy_crew, EG_9_cut)
{
    static const struct {
        int kind, max, min, diff, draw, alive, word;
    } rows[7] = {{29, 50, 57, 1, 0, 60, 60},    {29, 50, 58, 1, 0, 61, 60},
                 {29, 100, 0, 2, 79, 120, 110}, {29, 101, 0, 2, 79, 121, 121},
                 {29, 111, 0, 2, 79, 133, 133}, {0, 100, 0, 2, 79, 120, 110},
                 {0, 101, 0, 2, 79, 121, 121}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("eg9");
        ship_set(rows[i].max, rows[i].min);
        uint32_t seed = seed_of(1, 1, 80, rows[i].draw, rows[i].draw);
        ASSERT_TRUE(gen_run((int16_t)rows[i].kind, 1, rows[i].diff, seed));
        EXPECT_EQ(N(rows[i].alive), N(tw.enemy_crew.enemy_crew_alive));
        EXPECT_EQ(N(rows[i].word), N(gw.word));
        if (rows[i].kind == 0) {
            EXPECT_GE(N(mod.index), N(rows[i].word));
            EXPECT_LE(N(mod.index), N(rows[i].word + 3));
        }
        EXPECT_TRUE(globals_kept());
    }
}

// The HIVEMOTHER (story 7): kind 15, crew_max 120, crew_min 60, ten slots of 46 crew in all.
static void hivemother(void)
{
    ship_set(120, 60);
    for (int i = 0; i < 10; i++) {
        slot_set(i, 1 + i, i < 6 ? 5 : 4);
    }
}

// EG-10: the HIVEMOTHER built to its count, 132, 126 and 109 on NORMAL, 144 on HARD, inside the
// table (GD:PD-69, GD:AC-32); HARD's first 130 records are the original's (its cut at 130).
UTEST(enemy_crew, EG_10_hivemother)
{
    static const struct {
        int diff, lo, hi, word;
    } rows[4] = {{1, 65, 79, 132}, {1, 60, 60, 126}, {1, 0, 0, 109}, {2, 65, 79, 144}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("eg10");
        hivemother();
        uint32_t seed = seed_of(1, 1, 80, rows[i].lo, rows[i].hi);
        ASSERT_TRUE(gen_run(15, 3, rows[i].diff, seed));
        EXPECT_EQ(N(rows[i].word), N(gw.word));
        EXPECT_EQ(N(rows[i].word), N(tw.enemy_crew.enemy_crew_alive));
        EXPECT_EQ(N(rows[i].word), N(mod.index));
        EXPECT_EQ(N(46), N(tw.enemy_crew.enemy_gunners));
        EXPECT_EQ(N(2 + rows[i].word * CHARACTER_SIZE), N(crw_size()));
        if (rows[i].word < SLOTS) {
            EXPECT_EQ(N(0), N(tw.enemy_crew_hp[rows[i].word]));
        }
        EXPECT_NE(N(0), N(tw.enemy_crew_hp[rows[i].word - 1]));
        if (rows[i].diff == 2) {
            SHIP ship = tw.game.enemy;
            m_fixture(&mod2, seed);
            doc_generate(&mod2, 15, 3, 2, &ship, true, &gw2);
            EXPECT_EQ(N(130), N(gw2.word));
            ASSERT_EQ(N(130), N(mod2.index));
            char path[PATH_LEN];
            snprintf(path, sizeof path, "%s/OPCREW.CRW", cur);
            size_t n = 0;
            uint8_t *got = host_load_file(path, &n);
            ASSERT_TRUE(got != NULL);
            ASSERT_GE(N(n), N(2 + 130 * CHARACTER_SIZE));
            EXPECT_EQ(0, memcmp(got + 2, mod2.out, (size_t)130 * CHARACTER_SIZE));
            host_free(got);
            for (int e = 0; e < 130; e++) {
                EXPECT_EQ(N(mod2.hp[e]), N(tw.enemy_crew_hp[e]));
            }
        }
        EXPECT_TRUE(globals_kept());
    }
}

// EG-11: the treasure level and the level, each level + rand(range), in that order.
UTEST(enemy_crew, EG_11_treasure_level)
{
    static const struct {
        int kind, span, d2, d3, treasure, level;
    } rows[3] = {{3, 2, 0, 1, 2, 3}, {3, 2, 1, 0, 3, 2}, {28, 20, 19, 19, 30, 30}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("eg11");
        ship_set(20, 0);
        uint32_t seed = seed_of(2, 2, rows[i].span, rows[i].d2, rows[i].d2, 3, rows[i].span,
                                rows[i].d3, rows[i].d3);
        ASSERT_TRUE(gen_run((int16_t)rows[i].kind, 1, 1, seed));
        EXPECT_EQ(N(rows[i].treasure), N(tw.enemy_crew.enemy_treasure_level));
        EXPECT_EQ(N(rows[i].level), N(tw.enemy_crew.enemy_level));
        EXPECT_TRUE(globals_kept());
    }
}

// EG-12: every kind's builder by SMALL.md's table (13 aside: X-2), 29 and -1 the word alone, -1
// with the fields of the file's first bytes ("human").
UTEST(enemy_crew, EG_12_kinds)
{
    for (int kind = -1; kind <= 29; kind++) {
        if (kind == 13) {
            continue;
        }
        begin("eg12");
        ship_set(30, 10);
        slot_set(1, 3, 5);
        uint32_t seed = 1000u + (uint32_t)(kind + 1) * 7919u;
        EXPECT_TRUE(gen_run((int16_t)kind, 1, 1, seed));
        if (doc_builder(kind) == B_NONE) {
            EXPECT_EQ(N(0), N(mod.index));
            EXPECT_EQ(seed_after(seed, 3), trng.seed);
        } else {
            EXPECT_GE(N(mod.index), N(gw.word));
        }
        if (kind == -1) {
            EXPECT_EQ(N(('u' + roll_at(seed, 2, 'n')) & 0xFF),
                      N(tw.enemy_crew.enemy_treasure_level));
            EXPECT_EQ(N(('u' + roll_at(seed, 3, 'n')) & 0xFF), N(tw.enemy_crew.enemy_level));
        }
        EXPECT_TRUE(globals_kept());
    }
}

// EG-13: the lich (kind 28) with count 3: its leader and 2d4 ghosts past the count; the AC
// average of a negative sum not a multiple of 3 truncates toward zero.
UTEST(enemy_crew, EG_13_truncation)
{
    begin("eg13");
    ship_set(5, 0);
    SHIP ship = tw.game.enemy;
    uint32_t seed = 0;
    for (uint32_t s = 1; s < 100000u && seed == 0; s++) {
        m_fixture(&msearch, s);
        doc_generate(&msearch, 28, 1, 1, &ship, false, &gw2);
        if (msearch.ac_sum < 0 && msearch.ac_sum % 3 != 0) {
            seed = s;
        }
    }
    ASSERT_NE(0u, seed);
    ASSERT_TRUE(gen_run(28, 1, 1, seed));
    EXPECT_EQ(N(3), N(gw.word));
    EXPECT_EQ(N(1 + mod.dice), N(mod.index));
    EXPECT_GT(N(mod.index), N(3));
    int sum = mod.ac_sum;
    EXPECT_EQ(N(-((-sum) / 3)), N(tw.game.enemy_crew_ac));
    EXPECT_NE(N((sum - 2) / 3), N(tw.game.enemy_crew_ac)); // not the floor
    EXPECT_TRUE(globals_kept());
}

// EG-14: kind 12, crew_max 0, one slot of crew -2: the count 1, the averages the 3d4's sums.
UTEST(enemy_crew, EG_14_count_one)
{
    begin("eg14");
    ship_set(0, 0);
    slot_set(3, 9, -2);
    ASSERT_TRUE(gen_run(12, 1, 1, 77));
    EXPECT_EQ(N(1), N(gw.word));
    EXPECT_EQ(N(mod.dice), N(mod.index));
    EXPECT_EQ(N((int8_t)(uint8_t)(mod.ac_sum & 0xFF)), N(tw.game.enemy_crew_ac));
    EXPECT_EQ(N((int8_t)(uint8_t)(mod.thac0_sum & 0xFF)), N(tw.game.enemy_crew_attack));
    EXPECT_EQ(N(mod.level_sum & 0xFF), N(tw.game.enemy_avg_level));
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------------------------ B: the builders

// BH-1: the 9 leaders whatever the count (9 and 3): F-9's classes, items and icons, ai 1, no group
// roll; leader 0 at level 8 (rand(5) 0, rand(range) 2) and 10 (4, 0): rand(5) first.
UTEST(enemy_crew, BH_1_leaders)
{
    static const struct {
        int count, b, r, level;
    } rows[2] = {{9, 0, 2, 8}, {3, 4, 0, 10}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("bh1");
        uint32_t seed = seed_of(2, 1, 5, rows[i].b, rows[i].b, 2, 3, rows[i].r, rows[i].r);
        ASSERT_TRUE(build_run(B_HUMANS, (int16_t)rows[i].count, 0, doc_mk(0), seed));
        EXPECT_EQ(N(9), N(mod.index));
        EXPECT_EQ(N(0), N(mod.nrolls));
        for (int j = 0; j < 9; j++) {
            CHARACTER c;
            ASSERT_TRUE(crw_record(j, false, &c));
            EXPECT_EQ(N(doc_classes[j]), N(c.class_bits));
            EXPECT_EQ(N(doc_icons[j]), N(c.icon));
            EXPECT_EQ(N(1), N(c.ai));
            EXPECT_EQ(N(1), N(c.id));
            if (j == 0) {
                EXPECT_EQ(N(rows[i].level), N(c.level));
            }
            if (doc_classes[j] == 1) {
                EXPECT_EQ(N(0x14), N(c.item_ids[0]));
                EXPECT_EQ(N(0x14), N(c.item_ids[1]));
                EXPECT_EQ(N(102), N(c.item_ids[2]));
                EXPECT_EQ(N(0x14), N(c.item_ids[3]));
            } else if (doc_classes[j] == 0x20) {
                EXPECT_EQ(N(0x17), N(c.item_ids[0]));
                for (int it = 1; it < 5; it++) {
                    EXPECT_EQ(N(0), N(c.item_ids[it]));
                }
                EXPECT_EQ(N(0x24), N(c.item_ids[5]));
                EXPECT_EQ(N(106), N(c.item_ids[6]));
            } else {
                EXPECT_EQ(N(100), N(c.item_ids[0]));
                EXPECT_EQ(N(105), N(c.item_ids[5]));
            }
        }
        EXPECT_TRUE(globals_kept());
    }
}

// BH-2: count 12: a group of 1 (kind 0) then 2 humans of record 0; a group of 4 (kind 4) past the
// count with no further roll; no group and 3 humans. The roll 19 makes a group, 20 ends (the first
// row's ending roll any from 20: the third row holds 20 itself).
UTEST(enemy_crew, BH_2_groups)
{
    Ev e[3] = {ev_any(), ev_any(), ev_any()};
    e[0].nrolls = 2;
    e[0].roll[0] = 19;
    e[0].gdraw[0] = 0;
    e[0].gsize[0] = 1;
    e[1].nrolls = 1;
    e[1].roll[0] = 19;
    e[1].gdraw[0] = 4;
    e[1].gsize[0] = 4;
    e[2].nrolls = 1;
    e[2].roll[0] = 20;
    static const int total[3] = {12, 13, 12};
    for (int i = 0; i < 3; i++) {
        begin("bh2");
        uint32_t seed = build_seed(B_HUMANS, 12, 0, doc_mk(0), &e[i]);
        ASSERT_TRUE(build_run(B_HUMANS, 12, 0, doc_mk(0), seed));
        EXPECT_EQ(N(total[i]), N(mod.index));
        EXPECT_EQ(N(i == 1 ? 4 : 0), N(mod.mon[9]));
        EXPECT_EQ(N(i == 1 ? 4 : 0), N(mod.mon[mod.index - 1]));
        EXPECT_TRUE(globals_kept());
    }
}

// BH-3: the archer roll 74/75 against kind 0's 75; the gender roll 89/90 (record 1, gender 1); a
// group of kind 1 (record 2, gender 2) draws no gender.
UTEST(enemy_crew, BH_3_archer_gender)
{
    static const int archer[2] = {74, 75};
    for (int i = 0; i < 2; i++) {
        begin("bh3");
        tw.game.enemy_archers = 10;
        Ev e = ev_any();
        e.archer0 = archer[i];
        uint32_t seed = build_seed(B_HUMANS, 9, 0, doc_mk(0), &e);
        ASSERT_TRUE(build_run(B_HUMANS, 9, 0, doc_mk(0), seed));
        EXPECT_EQ(N(i == 0 ? 1 : 0), N(mod.archer_draw[0] < 75));
        EXPECT_TRUE(globals_kept());
    }
    static const int gender[2] = {89, 90};
    for (int i = 0; i < 2; i++) {
        begin("bh3");
        Ev e = ev_any();
        e.gender0 = gender[i];
        uint32_t seed = build_seed(B_HUMANS, 9, 0, doc_mk(0), &e);
        ASSERT_TRUE(build_run(B_HUMANS, 9, 0, doc_mk(0), seed));
        CHARACTER c;
        ASSERT_TRUE(crw_record(0, false, &c));
        EXPECT_EQ(N(i), N(c.gender));
        EXPECT_TRUE(globals_kept());
    }
    begin("bh3");
    Ev e = ev_any();
    e.gdraw[0] = 1;
    uint32_t seed = build_seed(B_HUMANS, 12, 0, doc_mk(0), &e);
    ASSERT_TRUE(build_run(B_HUMANS, 12, 0, doc_mk(0), seed));
    EXPECT_EQ(N(1), N(mod.mon[9]));
    EXPECT_EQ(N(-1), N(mod.gender_draw[9]));
    CHARACTER c;
    ASSERT_TRUE(crw_record(9, false, &c));
    EXPECT_EQ(N(2), N(c.gender));
    EXPECT_TRUE(globals_kept());
}

// BHo-1: the substitute (4, 6 for 5, 7, 8 for 10, 1): the leaders' monster; rand(6) only from 5;
// the leaders at the passed record's level, the rest at the substitute's record (no group).
UTEST(enemy_crew, BHo_1_substitute)
{
    static const struct {
        int kind, sub;
    } rows[5] = {{4, 4}, {5, 6}, {7, 7}, {10, 8}, {1, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("bho1");
        Ev e = ev_any();
        e.ngroups = 0;
        MK k = doc_mk(rows[i].kind);
        uint32_t seed = build_seed(B_HUMANOIDS, 8, rows[i].kind, k, &e);
        ASSERT_TRUE(build_run(B_HUMANOIDS, 8, (int16_t)rows[i].kind, k, seed));
        CHARACTER c;
        ASSERT_TRUE(crw_record(0, false, &c));
        EXPECT_EQ(N(rows[i].sub + 1), N(c.id));
        int lvl0 = rows[i].sub >= 5 ? k.level + roll_at(seed, 1, 6) + 3 + roll_at(seed, 2, k.range)
                                    : k.level + 3 + roll_at(seed, 1, k.range);
        EXPECT_EQ(N(lvl0), N(c.level));
        ASSERT_TRUE(crw_record(7, false, &c));
        EXPECT_EQ(N(rows[i].sub + 1), N(c.id));
        int base = doc_kinds[rows[i].sub].level;
        EXPECT_GE(N(c.level), N(base));
        EXPECT_LT(N(c.level), N(base + doc_kinds[rows[i].sub].range));
        EXPECT_TRUE(globals_kept());
    }
}

// BHo-2: the group roll 9/10; group draws 5, 10 and 9 (monsters 6, 8, 9); sizes 1 and 4. The
// first row's ending roll is any from 10 (the second row holds 10 itself).
UTEST(enemy_crew, BHo_2_groups)
{
    Ev e[4] = {ev_any(), ev_any(), ev_any(), ev_any()};
    e[0].roll[0] = 9;
    e[0].nrolls = 2;
    e[0].gdraw[0] = 5;
    e[0].gsize[0] = 1;
    e[1].nrolls = 1;
    e[1].roll[0] = 10;
    e[2].gdraw[0] = 10;
    e[2].gsize[0] = 4;
    e[3].gdraw[0] = 9;
    static const int mon[4] = {6, 1, 8, 9};
    for (int i = 0; i < 4; i++) {
        begin("bho2");
        uint32_t seed = build_seed(B_HUMANOIDS, 12, 1, doc_mk(1), &e[i]);
        ASSERT_TRUE(build_run(B_HUMANOIDS, 12, 1, doc_mk(1), seed));
        EXPECT_EQ(N(mon[i]), N(mod.mon[5]));
        if (i == 2) {
            EXPECT_EQ(N(8), N(mod.mon[8]));
        }
        EXPECT_TRUE(globals_kept());
    }
}

// BL-1: the leaders' rand(3) 0/2; the group roll 4/5; group draws 5, 10, 11 (monsters 5, 8, 11);
// the rest record 6.
UTEST(enemy_crew, BL_1_lizardmen)
{
    Ev e[6] = {ev_any(), ev_any(), ev_any(), ev_any(), ev_any(), ev_any()};
    e[0].bonus0 = 0;
    e[1].bonus0 = 2;
    e[2].roll[0] = 4;
    e[2].gdraw[0] = 5;
    e[3].nrolls = 1;
    e[3].roll[0] = 5;
    e[4].gdraw[0] = 10;
    e[5].gdraw[0] = 11;
    static const int mon5[6] = {-1, -1, 5, 6, 8, 11};
    MK k = doc_mk(6);
    for (int i = 0; i < 6; i++) {
        begin("bl1");
        uint32_t seed = build_seed(B_LIZARDMEN, 10, 6, k, &e[i]);
        ASSERT_TRUE(build_run(B_LIZARDMEN, 10, 6, k, seed));
        if (i < 2) {
            EXPECT_EQ(N(k.level + e[i].bonus0 + 2 + mod.range_draw[0]), N(mod.lvl[0]));
        } else {
            EXPECT_EQ(N(mon5[i]), N(mod.mon[5]));
        }
        int rest = 5;
        for (int g = 0; g < mod.ngroups; g++) {
            rest += mod.gsize[g];
        }
        for (int j = rest; j < mod.index; j++) {
            EXPECT_EQ(N(6), N(mod.mon[j]));
        }
        EXPECT_TRUE(globals_kept());
    }
}

// BI-1: count 3 with 3d4 = 5: 5 illithids, no group; count 12 with 3d4 = 3: groups to 12 or
// more (at most 15), levels 1 and 2, the group record's AC and archer chance.
UTEST(enemy_crew, BI_1_illithids)
{
    MK k = doc_mk(12);
    begin("bi1");
    Ev e = ev_any();
    e.dice = 5;
    uint32_t seed = build_seed(B_ILLITHIDS, 3, 12, k, &e);
    ASSERT_TRUE(build_run(B_ILLITHIDS, 3, 12, k, seed));
    EXPECT_EQ(N(5), N(mod.index));
    EXPECT_EQ(N(0), N(mod.ngroups));
    EXPECT_EQ(N(12), N(mod.mon[4]));
    EXPECT_TRUE(globals_kept());
    begin("bi1");
    e.dice = 3;
    seed = 0;
    for (uint32_t s = 1; s < 400000u && seed == 0; s++) {
        m_fixture(&msearch, s);
        doc_build(&msearch, B_ILLITHIDS, 12, k, 12);
        bool one = false;
        bool two = false;
        for (int i = 3; i < msearch.index; i++) {
            one = one || msearch.lvl[i] == 1;
            two = two || msearch.lvl[i] == 2;
        }
        if (ev_match(&msearch, &e) && one && two) {
            seed = s;
        }
    }
    ASSERT_TRUE(build_run(B_ILLITHIDS, 12, 12, k, seed));
    EXPECT_GE(N(mod.index), N(12));
    EXPECT_LE(N(mod.index), N(15));
    for (int i = 3; i < mod.index; i++) {
        EXPECT_TRUE(mod.lvl[i] == 1 || mod.lvl[i] == 2);
    }
    EXPECT_TRUE(globals_kept());
}

// BN-1: 2d4 = 2 and 8 neogi (monster 15) at the passed record's levels (kinds 14, 15, 16), then
// umber hulks (record 14) to the count; count 5 with 8 neogi: no hulk.
UTEST(enemy_crew, BN_1_neogi)
{
    static const struct {
        int kind, count, dice, hulks;
    } rows[4] = {{14, 10, 2, 8}, {15, 10, 8, 2}, {16, 10, 2, 8}, {15, 5, 8, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("bn1");
        Ev e = ev_any();
        e.dice = rows[i].dice;
        MK k = doc_mk(rows[i].kind);
        uint32_t seed = build_seed(B_NEOGI, rows[i].count, rows[i].kind, k, &e);
        ASSERT_TRUE(build_run(B_NEOGI, (int16_t)rows[i].count, (int16_t)rows[i].kind, k, seed));
        EXPECT_EQ(N(rows[i].dice + rows[i].hulks), N(mod.index));
        EXPECT_EQ(N(15), N(mod.mon[rows[i].dice - 1]));
        EXPECT_GE(N(mod.lvl[0]), N(k.level));
        EXPECT_LT(N(mod.lvl[0]), N(k.level + k.range));
        if (rows[i].hulks > 0) {
            EXPECT_EQ(N(14), N(mod.mon[mod.index - 1]));
        }
        EXPECT_TRUE(globals_kept());
    }
}

// BU-1: count 3: the leader and 2d4 past the count; kind 17: kind 16's record for the 2d4; count 10
// with the target at the index (no skeleton) and one past it (one), then zombies to index 9;
// count 20 with two skeletons, the last zombie at 19; ai 3 for skeletons and zombies.
UTEST(enemy_crew, BU_1_undead)
{
    begin("bu1");
    Ev e = ev_any();
    uint32_t seed = build_seed(B_UNDEAD, 3, 28, doc_mk(28), &e);
    ASSERT_TRUE(build_run(B_UNDEAD, 3, 28, doc_mk(28), seed));
    EXPECT_EQ(N(1 + mod.dice), N(mod.index));
    EXPECT_EQ(N(27), N(mod.mon[1]));
    EXPECT_TRUE(globals_kept());
    begin("bu1");
    ASSERT_TRUE(build_run(B_UNDEAD, 10, 17, doc_mk(17), 5));
    EXPECT_EQ(N(16), N(mod.mon[1]));
    EXPECT_GE(N(mod.lvl[1]), N(20));
    EXPECT_TRUE(globals_kept());
    static const struct {
        int count, gap;
    } rows[3] = {{10, 0}, {10, 1}, {20, 2}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("bu1");
        Ev g = ev_any();
        g.tgap = rows[i].gap;
        g.max_index = rows[i].count; // the 2d4 not past the count
        MK k = doc_mk(20);
        seed = build_seed(B_UNDEAD, rows[i].count, 20, k, &g);
        ASSERT_TRUE(build_run(B_UNDEAD, (int16_t)rows[i].count, 20, k, seed));
        EXPECT_EQ(N(rows[i].count), N(mod.index));
        int first = 1 + mod.dice;
        for (int j = 0; j < mod.index; j++) {
            int want_mon = j == 0 ? 20 : j < first ? 19 : j < first + rows[i].gap ? 17 : 18;
            EXPECT_EQ(N(want_mon), N(mod.mon[j]));
            CHARACTER c;
            ASSERT_TRUE(crw_record(j, false, &c));
            EXPECT_EQ(N(want_mon < 19 ? 3 : 1), N(c.ai));
        }
        EXPECT_EQ(N(18), N(mod.mon[rows[i].count - 1]));
        EXPECT_TRUE(globals_kept());
    }
}

// BB-1: the table's last entry: neogi and undead at count 144, the others at 141 (groups may pass
// it by 3), no fatal, the entries past the last member 5555h.
UTEST(enemy_crew, BB_1_bound)
{
    static const struct {
        int b, kind, count;
    } rows[6] = {{B_NEOGI, 15, 144},    {B_UNDEAD, 18, 144},   {B_HUMANS, 0, 141},
                 {B_HUMANOIDS, 3, 141}, {B_LIZARDMEN, 6, 141}, {B_ILLITHIDS, 12, 141}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin("bb1");
        MK k = doc_mk(rows[i].kind);
        ASSERT_TRUE(build_run(rows[i].b, (int16_t)rows[i].count, (int16_t)rows[i].kind, k,
                              31u + (uint32_t)i));
        EXPECT_GE(N(mod.index), N(rows[i].count));
        EXPECT_LE(N(mod.index), N(SLOTS));
        if (rows[i].count == SLOTS) {
            EXPECT_EQ(N(SLOTS), N(mod.index));
            EXPECT_NE(N(SENTINEL), N(tw.enemy_crew_hp[SLOTS - 1]));
        }
        EXPECT_TRUE(globals_kept());
    }
}

// MN-1: MINENC.MNC cut at 627 bytes: kind 16's record whole, the skeletons' AC 7 and level 1 with
// kind 16's archer, +21 and range, the zombies' re-read reading nothing (F-5).
UTEST(enemy_crew, MN_1_short_mnc)
{
    begin_with("mn1", NULL, 627);
    MK k = doc_mk(17);
    m_init(&msearch, 1, mnc, 627, chr, sizeof chr);
    MK r = k;
    EXPECT_EQ(N(5), N(m_read(&msearch, 16, &r)));
    EXPECT_EQ(N(2), N(m_read(&msearch, 17, &r)));
    EXPECT_EQ(N(0), N(m_read(&msearch, 18, &r)));
    EXPECT_EQ(N(7), N(r.ac));
    EXPECT_EQ(N(1), N(r.level));
    EXPECT_EQ(N(5), N(r.range));
    uint32_t seed = 0;
    for (uint32_t s = 1; s < 100000u && seed == 0; s++) {
        m_init(&msearch, s, mnc, 627, chr, sizeof chr);
        doc_build(&msearch, B_UNDEAD, 20, k, 17);
        if (msearch.target - msearch.target_index >= 1) {
            seed = s;
        }
    }
    ASSERT_NE(0u, seed);
    m_init(&mod, seed, mnc, 627, chr, sizeof chr);
    mod.archers = 10;
    tw.game.enemy_archers = 10;
    mod.ac_sum = 100;
    mod.thac0_sum = 200;
    mod.level_sum = 300;
    doc_build(&mod, B_UNDEAD, 20, k, 17);
    trng.seed = seed;
    FILEOBJ *mf = file_open("minenc.mnc", "r");
    FILEOBJ *cf = file_open("opcrew.crw", "w");
    ASSERT_TRUE(mf != NULL && cf != NULL);
    int16_t a = 100;
    int16_t t = 200;
    int16_t l = 300;
    enemy_crew_undead(&tw, mf, cf, 20, (int8_t)k.level, (int8_t)k.ac, (int8_t)k.unused,
                      (int8_t)k.range, (int8_t)k.archer, 17, &a, &t, &l, &trng);
    file_close(cf);
    file_close(mf);
    EXPECT_EQ(mod.rng.seed, trng.seed);
    EXPECT_EQ(N(mod.ac_sum), N(a));
    EXPECT_TRUE(crw_is(-1, &mod));
    int sk = 1 + mod.dice;
    EXPECT_EQ(N(17), N(mod.mon[sk]));
    EXPECT_GE(N(mod.lvl[sk]), N(1));
    EXPECT_LE(N(mod.lvl[sk]), N(5));
    EXPECT_EQ(N(18), N(mod.mon[19]));
    EXPECT_TRUE(globals_kept());
}

// RL5-1: the citadel's LICH (kind 28): rand(20) 15-19 gives the leader levels 26-30 and THAC0 21,
// 20, 20, 20, 18 (GD-1.0.1 §13; C4's frame).
UTEST(enemy_crew, RL5_1_lich)
{
    static const int thac0[5] = {21, 20, 20, 20, 18};
    for (int d = 15; d <= 19; d++) {
        begin("rl51");
        ship_set(30, 5);
        uint32_t seed = seed_of(1, 4, 20, d, d);
        ASSERT_TRUE(gen_run(28, 1, 1, seed));
        CHARACTER c;
        ASSERT_TRUE(crw_record(0, true, &c));
        EXPECT_EQ(N(11 + d), N(c.level));
        EXPECT_EQ(N(thac0[d - 15]), N(c.thac0));
        EXPECT_EQ(N(29), N(c.id));
        EXPECT_TRUE(globals_kept());
    }
}

// ------------------------------------------------------------------------------ SB: sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// SB-1: the sandbox's MINENC.MNC equal to SMALL.md's table; on its MONSTERS.CHR the LICH (kind 28
// at 15 and 19: THAC0 21 and 18), each kind but 13, 16 and 17 against the model, and the
// HIVEMOTHER on HARD: 144 records.
UTEST(enemy_crew, SB_1_sandbox)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SB-1 needs SJ_decomp's sandbox");
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/MINENC.MNC", game_dir());
    size_t n_mnc = 0;
    uint8_t *smnc = host_load_file(path, &n_mnc);
    ASSERT_TRUE(smnc != NULL);
    snprintf(path, sizeof path, "%s/ART/MONSTERS.CHR", game_dir());
    size_t n_chr = 0;
    uint8_t *schr = host_load_file(path, &n_chr);
    ASSERT_TRUE(schr != NULL);
    fixture_build();
    ASSERT_EQ(N(MNC_SIZE), N(n_mnc));
    EXPECT_EQ(0, memcmp(smnc, mnc, MNC_SIZE));
    ASSERT_EQ(N(CHR_RECS * CHARACTER_SIZE), N(n_chr));
    static const int lich[2][2] = {{15, 21}, {19, 18}};
    for (int i = 0; i < 2; i++) {
        begin_with("sb1", game_dir(), MNC_SIZE);
        ship_set(30, 5);
        uint32_t seed = seed_of(1, 4, 20, lich[i][0], lich[i][0]);
        ASSERT_TRUE(gen_run_on(&mod, &gw, 28, 1, 1, seed, smnc, n_mnc, schr, n_chr, false));
        CHARACTER c;
        ASSERT_TRUE(crw_record(0, true, &c));
        EXPECT_EQ(0, strcmp(c.name, "LICH"));
        EXPECT_EQ(N(lich[i][1]), N(c.thac0));
    }
    for (int kind = 0; kind <= 28; kind++) {
        if (kind == 13 || kind == 16 || kind == 17) {
            continue;
        }
        begin_with("sb1", game_dir(), MNC_SIZE);
        ship_set(30, 10);
        slot_set(0, 2, 4);
        EXPECT_TRUE(gen_run_on(&mod, &gw, (int16_t)kind, 1, 1, 500u + (uint32_t)kind, smnc, n_mnc,
                               schr, n_chr, false));
    }
    begin_with("sb1", game_dir(), MNC_SIZE);
    hivemother();
    EXPECT_TRUE(gen_run_on(&mod, &gw, 15, 3, 2, seed_of(1, 1, 80, 65, 79), smnc, n_mnc, schr, n_chr,
                           false));
    EXPECT_EQ(N(SLOTS), N(gw.word));
    EXPECT_EQ(N(2 + SLOTS * CHARACTER_SIZE), N(crw_size()));
    host_free(smnc);
    host_free(schr);
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------------------------- the trace

#ifdef SJPORT_TRACE

// Run 0's row of the function: its calls and rank (false when absent).
static bool trace_row(const char *text, const char *name, long *calls, long *rank)
{
    char head[96];
    snprintf(head, sizeof head, "0\tSF3\t%s\t", name);
    for (const char *at = strstr(text, head); at != NULL; at = strstr(at + 1, head)) {
        if (at == text || at[-1] == '\n') {
            return sscanf(at + strlen(head), "%ld\t%ld", calls, rank) == 2;
        }
    }
    return false;
}

enum { TRC_SEED = 4242 };

// The kind-0 generate of TRC-1 and TRC-2, modelled before the session (its char_roll calls stay
// out of the trace).
static void trc_model(void)
{
    ship_set(20, 2);
    SHIP ship = tw.game.enemy;
    m_fixture(&mod, TRC_SEED);
    doc_generate(&mod, 0, 1, 1, &ship, false, &gw);
}

// TRC-1: enemy_crew_generate one call, enemy_crew_humans one after it, monster_read and char_roll
// one call per member (SJ_TRACE_FN first in each).
UTEST(enemy_crew, TRC_1_functions)
{
    begin("trc1");
    trc_model();
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    trng.seed = TRC_SEED;
    enemy_crew_generate(&tw, 0, 1, &trng);
    ASSERT_TRUE(trace_finish());
    EXPECT_EQ(mod.rng.seed, trng.seed);
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    long calls = 0;
    long rank_gen = 0;
    long rank = 0;
    EXPECT_TRUE(trace_row(text, "enemy_crew_generate", &calls, &rank_gen));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "enemy_crew_humans", &calls, &rank));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_GT(N(rank), N(rank_gen));
    EXPECT_TRUE(trace_row(text, "monster_read", &calls, &rank));
    EXPECT_EQ(N(mod.index), N(calls));
    EXPECT_TRUE(trace_row(text, "char_roll", &calls, &rank));
    EXPECT_EQ(N(mod.index), N(calls));
    EXPECT_TRUE(strstr(text, "crew_gen_") == NULL);
    host_free(text);
}

// TRC-2: rand.tsv: rows 1-3 under enemy_crew_generate, the builder's own draws (the members' level,
// archer and gender rolls and the group rolls) under enemy_crew_humans, one row per draw, none
// under a crew_gen_ helper.
UTEST(enemy_crew, TRC_2_draws)
{
    begin("trc2");
    trc_model();
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", root);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    trng.seed = TRC_SEED;
    enemy_crew_generate(&tw, 0, 1, &trng);
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    long rows = 0;
    long builder = 0;
    const char *line = strchr(text, '\n'); // past the header
    ASSERT_TRUE(line != NULL);
    for (line++; *line != '\0';) {
        const char *end = strchr(line, '\n');
        size_t len = end != NULL ? (size_t)(end - line) : strlen(line);
        rows++;
        char fn[64] = {0};
        long run = -1;
        long value = -1;
        char kind[16] = {0};
        if (sscanf(line, "%ld\t%15[^\t]\t%63[^\t]\t%ld", &run, kind, fn, &value) == 4) {
            if (rows <= 3) {
                EXPECT_EQ(0, strcmp(fn, "enemy_crew_generate"));
                EXPECT_EQ(N(draw_at(TRC_SEED, (int)rows)), N(value));
            }
            if (strcmp(fn, "enemy_crew_humans") == 0) {
                builder++;
            }
            EXPECT_TRUE(strncmp(fn, "crew_gen", 8) != 0);
        }
        line += len;
        if (*line == '\n') {
            line++;
        }
    }
    EXPECT_EQ(N(draws_between(TRC_SEED, trng.seed)), N(rows));
    EXPECT_EQ(N(mod.builder_draws), N(builder));
    EXPECT_GT(N(builder), N(0));
    host_free(text);
}

#endif

#else

// --------------------------------------------- suite enemy_crew_exit: one process for each case

// Each case ends the process in its call: CTest checks the exit code 1, the marker and the fatal
// on stderr and no "returned" (tests/CMakeLists.txt). 98 means a broken fixture. Each case has a
// scratch leaf of its own (its id), as CTest may run them at once.

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// A generate on a fresh scratch: crew_max 30 (no slots) unless set after begin.
static void gen_case(const char *id, int16_t kind, int16_t pers)
{
    marker(id);
    enemy_crew_generate(&tw, kind, pers, &trng);
    returned();
}

// X-1: OPCREW.CRW a folder: error_exit(1E7h).
UTEST(enemy_crew_exit, X_1_opcrew_folder)
{
    (void)utest_result;
    begin("x1");
    ship_set(30, 0);
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/OPCREW.CRW", cur);
    if (!host_make_dirs(path)) {
        exit(98);
    }
    gen_case("X-1", 0, 1);
}

// X-2: kind 13: error_exit(267h) at the original's place (GD-1.0.1 RL-4).
UTEST(enemy_crew_exit, X_2_kind_13)
{
    (void)utest_result;
    begin("x2");
    ship_set(30, 0);
    gen_case("X-2", 13, 1);
}

// X-3: kind 30: the record read short (F-3).
UTEST(enemy_crew_exit, X_3_kind_30)
{
    (void)utest_result;
    begin("x3");
    ship_set(30, 0);
    gen_case("X-3", 30, 1);
}

// X-4: the count 0 (kind 12, crew_max 0, slot crew -3): FATAL_PORT before the averages (F-4).
UTEST(enemy_crew_exit, X_4_count_0)
{
    (void)utest_result;
    begin("x4");
    ship_set(0, 0);
    slot_set(0, 1, -3);
    gen_case("X-4", 12, 1);
}

// X-5: no MINENC.MNC: C2's FATAL_FILE (F-11).
UTEST(enemy_crew_exit, X_5_no_mnc)
{
    (void)utest_result;
    begin_with("x5", NULL, 0);
    ship_set(30, 0);
    gen_case("X-5", 0, 1);
}

// X-6 to X-11: each builder at count 145 reaches index 144: AD-8's bound.
static void build_case(const char *id, int b, int16_t kind)
{
    char leaf[8];
    snprintf(leaf, sizeof leaf, "%s", id);
    begin(leaf);
    FILEOBJ *mf = file_open("minenc.mnc", "r");
    FILEOBJ *cf = file_open("opcrew.crw", "w");
    if (mf == NULL || cf == NULL) {
        exit(98);
    }
    static const struct {
        int8_t level, ac, unused, range, archer;
    } k = {2, 8, 0, 1, 75};
    int16_t a = 0;
    int16_t t = 0;
    int16_t l = 0;
    marker(id);
    switch (b) {
    case 0:
        enemy_crew_humans(&tw, mf, cf, 145, k.level, k.ac, k.unused, k.range, k.archer, kind, &a,
                          &t, &l, &trng);
        break;
    case 1:
        enemy_crew_humanoids(&tw, mf, cf, 145, k.level, k.ac, k.unused, k.range, k.archer, kind, &a,
                             &t, &l, &trng);
        break;
    case 2:
        enemy_crew_lizardmen(&tw, mf, cf, 145, k.level, k.ac, k.unused, k.range, k.archer, kind, &a,
                             &t, &l, &trng);
        break;
    case 3:
        enemy_crew_illithids(&tw, mf, cf, 145, k.level, k.ac, k.unused, k.range, k.archer, kind, &a,
                             &t, &l, &trng);
        break;
    case 4:
        enemy_crew_neogi(&tw, mf, cf, 145, k.level, k.ac, k.unused, k.range, k.archer, kind, &a, &t,
                         &l, &trng);
        break;
    default:
        enemy_crew_undead(&tw, mf, cf, 145, k.level, k.ac, k.unused, k.range, k.archer, kind, &a,
                          &t, &l, &trng);
        break;
    }
    returned();
}

UTEST(enemy_crew_exit, X_6_humans_145)
{
    (void)utest_result;
    build_case("X-6", 0, 0);
}

UTEST(enemy_crew_exit, X_7_humanoids_145)
{
    (void)utest_result;
    build_case("X-7", 1, 3);
}

UTEST(enemy_crew_exit, X_8_lizardmen_145)
{
    (void)utest_result;
    build_case("X-8", 2, 6);
}

UTEST(enemy_crew_exit, X_9_illithids_145)
{
    (void)utest_result;
    build_case("X-9", 3, 12);
}

UTEST(enemy_crew_exit, X_10_neogi_145)
{
    (void)utest_result;
    build_case("X-10", 4, 15);
}

UTEST(enemy_crew_exit, X_11_undead_145)
{
    (void)utest_result;
    build_case("X-11", 5, 18);
}

#endif

UTEST_STATE();

int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "space.enemy_crew needs SDL_VIDEO_DRIVER=dummy\n");
        return 2;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
