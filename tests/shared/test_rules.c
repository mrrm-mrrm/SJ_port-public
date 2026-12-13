// [DR-1.0.1 #98] shared.rules (TA-1.0.1.4 §4.4, §8, AD-5, AD-9 (a), (h); GD-1.0.1 PD-63, RL-5,
// RL-8; coding plan CP_98 §4, D-7): game/shared's name helpers, rules and rolls against the
// original's tables and texts (typed here from SJ_decomp work/flat/SJ.bin) and against a model of
// SJ_decomp docs/game/characters.md's formulas, draw by draw.
//
// Four suites. rules always runs. Its roll rows (D-7): the model, this file's own code of
// characters.md's steps with the binary's exceptional-strength rule (CP_98 C-3), runs on a copy of
// the stream and logs each draw as (char_roll or dice_roll, value); a row searches seeds 1 to 10^6
// for the first whose model run meets its precondition and asserts one was found, runs the port on
// that seed with a record prefilled from 5Ah bytes, asserts that the record's bytes
// (world_character_write) and the final seed equal the model's, then asserts the row's own field
// values, written independently of the model. rules_sandbox reads SJPORT_GAME_DIR's DEFAULT.PTY,
// .PIM and .CRW read-only through host_load_file and the codecs, and skips without it.
// rules_trace exists only under SJPORT_TRACE. Inputs are asserted non-empty before their
// properties.
//
// Built a second time with SHARED_RULES_EXITS as test_shared_rules_exits, whose rules_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

// The ability bytes (characters.md "Records the code reads": STR, INT, WIS, CON, CHA, DEX).
enum { STR = 0, INT = 1, WIS = 2, CON = 3, CHA = 4, DEX = 5 };

// --------------------------------------------------------------------- the original's tables

// SJ.bin DGROUP:0C20-0D7F (char_stats), 113A-1169 (char_roll_sj_sf3).
static const int T_DEX_AC[19] = {0, -5, -5, -4, -3, -2, -1, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 4};
static const int T_WARRIOR[21] = {20, 20, 20, 18, 18, 16, 16, 14, 14, 12, 10,
                                  10, 8,  8,  6,  6,  4,  4,  4,  4,  4};
static const int T_PRIEST[21] = {21, 20, 20, 20, 18, 18, 18, 16, 16, 16, 16,
                                 14, 14, 14, 12, 10, 14, 10, 8,  8,  8};
static const int T_WIZARD[26] = {21, 20, 20, 20, 20, 20, 19, 19, 19, 19, 19, 16, 16,
                                 16, 16, 16, 13, 13, 13, 13, 13, 11, 11, 11, 11, 11};
static const int T_ROGUE[25] = {21, 20, 20, 20, 20, 19, 19, 19, 19, 16, 16, 16, 16,
                                14, 14, 14, 14, 12, 12, 12, 12, 10, 10, 10, 10};
// Fighter; ranger and paladin; mage; cleric; thief.
static const int32_t T_XP[5][12] = {
    {0, 2000, 4000, 8000, 16000, 32000, 64000, 125000, 250000, 500000, 750000, 1000000},
    {0, 2250, 4500, 9000, 18000, 36000, 75000, 150000, 300000, 600000, 900000, 1200000},
    {0, 2500, 5000, 10000, 20000, 40000, 60000, 90000, 135000, 250000, 375000, 750000},
    {0, 1500, 3000, 6000, 13000, 27500, 55000, 110000, 225000, 450000, 675000, 900000},
    {0, 1250, 2500, 5000, 10000, 20000, 40000, 70000, 110000, 160000, 220000, 440000}};
static const uint8_t T_XP_CLASS[5] = {0x04, 0x10, 0x20, 0x01, 0x40};
static const uint8_t T_SPELLS1[9] = {6, 0, 7, 13, 14, 4, 11, 12, 10};
static const uint8_t T_SPELLS2[7] = {24, 21, 22, 32, 26, 20, 19};
static const uint8_t T_SPELLS3[5] = {41, 42, 49, 39, 45};
static const uint8_t T_EXCLUDED[4] = {4, 7, 13, 30};
static const int T_CON_HP[22] = {0, -3, -2, -2, -1, -1, -1, 0, 0, 0, 0,
                                 0, 0,  0,  0,  1,  2,  2,  2, 2, 2, 0};

// ------------------------------------------------------------------------------------ helpers

// A record as the port's codec writes it.
static void rec_bytes(const CHARACTER *c, uint8_t out[CHARACTER_SIZE])
{
    world_character_write(c, out);
}

// Whether a and b give the same record bytes, the first difference on stderr.
static bool same_record(const char *what, const CHARACTER *a, const CHARACTER *b)
{
    uint8_t x[CHARACTER_SIZE];
    uint8_t y[CHARACTER_SIZE];
    rec_bytes(a, x);
    rec_bytes(b, y);
    for (size_t i = 0; i < CHARACTER_SIZE; i++) {
        if (x[i] != y[i]) {
            fprintf(stderr, "%s: record byte %03zX is %02X, the model's %02X\n", what, i, x[i],
                    y[i]);
            return false;
        }
    }
    return true;
}

// A record of fill bytes, then the given race, class and level, xp 0.
static CHARACTER rec_fill(uint8_t fill, uint8_t race, uint8_t cls, uint8_t level)
{
    uint8_t buf[CHARACTER_SIZE];
    memset(buf, fill, sizeof buf);
    CHARACTER c;
    world_character_read(buf, &c);
    c.race = race;
    c.class_bits = cls;
    c.level = level;
    c.xp = 0;
    return c;
}

static CHARACTER rec_new(uint8_t race, uint8_t cls, uint8_t level)
{
    return rec_fill(0x5A, race, cls, level);
}

// 16 items with distinct ids, none readied.
static void items_clear(ITEM items[16])
{
    uint8_t buf[ITEM_SIZE];
    memset(buf, 0, sizeof buf);
    for (int i = 0; i < 16; i++) {
        world_item_read(buf, &items[i]);
        items[i].id = (int16_t)(i + 1);
    }
}

static int16_t s16(int v)
{
    unsigned u = (unsigned)v & 0xFFFFu;
    return (int16_t)(u < 0x8000u ? (int)u : (int)u - 0x10000);
}

// ------------------------------------------------------------------------------------ the model

#define LOG_MAX 4096
#define HP_MAX 512

typedef struct Draw {
    const char *fn;
    int16_t value;
} Draw;

// One model run: the record, the stream, every draw and what the rows' preconditions read.
typedef struct Model {
    CHARACTER ch;
    BorlandRand rng;
    Draw log[LOG_MAX];
    int n;          // draws, also past LOG_MAX
    int xp_draws;   // char_roll's experience draws
    int32_t xp_add; // the last experience step
    uint8_t raw[6]; // the abilities as rolled
    int hp_dice;    // the class's hit-point dice (each face before the adjustment)
    int hp_die[HP_MAX];
} Model;

static int16_t m_draw(Model *m, const char *fn)
{
    int16_t v = brand_rand(&m->rng);
    if (m->n < LOG_MAX) {
        m->log[m->n].fn = fn;
        m->log[m->n].value = v;
    }
    m->n++;
    return v;
}

static int face(int sides, int16_t r) { return sides * (int)r / 32768 + 1; }

// characters.md / util.maths' model_dice: a draw per die, each 1..sides, then the bonus; 16 bits.
static int m_dice(Model *m, int sides, int count, int bonus)
{
    int sum = 0;
    for (int i = 0; i < count; i++) {
        sum += face(sides, m_draw(m, "dice_roll"));
    }
    return s16(sum + bonus);
}

// 4d6, the first lowest dropped.
static int m_ability(Model *m)
{
    int d[4];
    for (int i = 0; i < 4; i++) {
        d[i] = m_dice(m, 6, 1, 0);
    }
    int low = 0;
    for (int i = 1; i < 4; i++) {
        if (d[i] < d[low]) {
            low = i;
        }
    }
    return d[0] + d[1] + d[2] + d[3] - d[low];
}

static void m_spells(uint8_t book[9], const uint8_t *list, int n)
{
    for (int i = 0; i < n; i++) {
        book[list[i] >> 3] = (uint8_t)(book[list[i] >> 3] | (1 << (list[i] & 7)));
    }
}

static void m_spellbook(Model *m, CHARACTER *c)
{
    memset(c->mage_spellbook, 0, 9);
    int n1 = m_dice(m, 6, 1, 3);
    m_spells(c->mage_spellbook, T_SPELLS1, n1);
    int n2 = m_dice(m, 6, 1, 1);
    m_spells(c->mage_spellbook, T_SPELLS2, n2);
    int n3 = m_dice(m, 4, 1, 1);
    m_spells(c->mage_spellbook, T_SPELLS3, n3);
    c->spell_lock = 0;
}

static void m_cleric(CHARACTER *c)
{
    for (int i = 0; i < 9; i++) {
        c->cleric_spells[i] = 0xFF;
    }
    for (size_t i = 0; i < COUNT(T_EXCLUDED); i++) {
        c->cleric_spells[T_EXCLUDED[i] >> 3] &= (uint8_t)~(1 << (T_EXCLUDED[i] & 7));
    }
}

static int m_level(uint8_t cls, int32_t xp)
{
    int t = 0;
    while (T_XP_CLASS[t] != cls && !(cls == 0x08 && t == 1)) {
        t++;
    }
    int level = 1;
    for (int k = 1; k < 12; k++) {
        if (xp >= T_XP[t][k]) {
            level = k + 1;
        }
    }
    return level;
}

// The THAC0 frame of char_update_thac0 (TA-1.0.1.4 §4.4): -1000 at an unset byte or past it.
static int m_thac0(uint8_t cls, int level)
{
    int frame[96];
    for (int i = 0; i < 96; i++) {
        frame[i] = -1000;
    }
    for (int i = 0; i < 25; i++) {
        frame[i] = T_ROGUE[i];
    }
    for (int i = 0; i < 26; i++) {
        frame[26 + i] = T_WIZARD[i];
    }
    for (int i = 0; i < 21; i++) {
        frame[52 + i] = T_PRIEST[i];
        frame[74 + i] = T_WARRIOR[i];
    }
    int base = cls == 0x01 ? 52 : cls == 0x20 ? 26 : cls == 0x40 ? 0 : 74;
    return base + level < 96 ? frame[base + level] : -1000;
}

// characters.md step 5's classes: the die, the reroll limit (none for the mage), the spells (1
// cleric, 2 mage), the class, the CON bonus and the minimums (STR, INT, WIS, CON, CHA, DEX).
typedef struct ClassRule {
    int sides, reroll_below, spells;
    uint8_t cls;
    bool con_bonus;
    uint8_t mins[6];
} ClassRule;

static const ClassRule CLASS_RULES[] = {
    {10, 4, 0, 0x04, true, {9, 0, 0, 0, 0, 0}},    {10, 4, 0, 0x00, true, {9, 0, 0, 0, 0, 0}},
    {10, 4, 1, 0x08, true, {12, 0, 13, 9, 17, 0}}, {10, 4, 0, 0x10, true, {13, 13, 14, 14, 0, 13}},
    {8, 3, 1, 0x01, false, {0, 0, 9, 0, 0, 0}},    {4, -999, 2, 0x20, false, {0, 10, 0, 0, 0, 0}},
    {6, 2, 0, 0x40, false, {0, 0, 0, 0, 0, 9}}};

// characters.md step 4's races 1-5: the changes, then the minimums.
static const int RACE_DELTA[6][6] = {
    {0}, {-1, 0, 0, 0, 0, 1}, {0}, {0, 1, -1, 0, 0, 0}, {0, 0, 0, -1, 0, 1}, {0, 0, 0, 1, -1, 0}};
static const uint8_t RACE_MIN[6][6] = {{0},
                                       {7, 6, 0, 10, 0, 7},
                                       {0, 0, 0, 6, 0, 6},
                                       {6, 6, 0, 8, 0, 0},
                                       {0, 8, 0, 7, 8, 6},
                                       {8, 0, 0, 11, 0, 0}};

// characters.md's char_roll, steps 1-8, on stream seed.
static void m_char_roll(Model *m, const CHARACTER *start, uint32_t seed)
{
    CHARACTER *c = &m->ch;
    *c = *start;
    m->rng.seed = seed;
    m->n = 0;
    m->xp_draws = 0;
    m->xp_add = 0;
    m->hp_dice = 0;
    if (c->race != 6) {
        if (c->level > 11) {
            c->level = 11;
        }
        while (m_level(c->class_bits, c->xp) < c->level) {
            int16_t r = m_draw(m, "char_roll");
            m->xp_add = 500 + (int32_t)r * 500 / 32768;
            c->xp += m->xp_add;
            m->xp_draws++;
        }
    }
    for (int i = 0; i < 6; i++) {
        c->abilities[i] = (uint8_t)m_ability(m);
        m->raw[i] = c->abilities[i];
    }
    if (c->abilities[STR] != 18) {
        memset(c->exc_str, 0, 3);
    } else if ((c->class_bits == 0x04 || c->class_bits == 0x08 || c->class_bits == 0x10) &&
               c->race != 1) {
        int a = m_dice(m, 10, 1, 0);
        int b = m_dice(m, 10, 1, 0);
        memset(c->exc_str, (a - 1) * 10 + (b - 1), 3);
    }
    if (c->race >= 1 && c->race <= 5) {
        for (int i = 0; i < 6; i++) {
            c->abilities[i] = (uint8_t)(c->abilities[i] + RACE_DELTA[c->race][i]);
        }
        for (int i = 0; i < 6; i++) {
            if (c->abilities[i] < RACE_MIN[c->race][i]) {
                c->abilities[i] = RACE_MIN[c->race][i];
            }
        }
    }
    c->hp = 0;
    for (size_t k = 0; k < COUNT(CLASS_RULES); k++) {
        const ClassRule *rule = &CLASS_RULES[k];
        if (rule->cls != c->class_bits) {
            continue;
        }
        for (int i = 0; i < 6; i++) {
            if (c->abilities[i] < rule->mins[i]) {
                c->abilities[i] = rule->mins[i];
            }
        }
        for (int l = 0; l < c->level; l++) {
            int v;
            do {
                int die = m_dice(m, rule->sides, 1, 0);
                if (m->hp_dice < HP_MAX) {
                    m->hp_die[m->hp_dice] = die;
                }
                m->hp_dice++;
                v = die + T_CON_HP[c->abilities[CON]];
            } while (v < rule->reroll_below);
            c->hp = s16(c->hp + v);
            if (rule->con_bonus && c->abilities[CON] > 16) {
                c->hp = s16(c->hp + c->abilities[CON] - 16);
            }
        }
        if (rule->spells == 1) {
            m_cleric(c);
        } else if (rule->spells == 2 && c->race != 6) {
            m_spellbook(m, c);
        }
    }
    if (c->race == 6) {
        c->hp = c->fixed_hp != 0
                    ? c->fixed_hp
                    : (int16_t)m_dice(m, c->hit_dice.sides, c->hit_dice.count, c->hit_dice.bonus);
    }
    memcpy(c->abilities2, c->abilities, 6);
    memcpy(c->abilities3, c->abilities, 6);
    c->xp_copy = c->xp;
    c->exc_str[1] = c->exc_str[0];
    c->exc_str[2] = c->exc_str[0];
    if (c->hp == 0) {
        c->hp = (int16_t)((int32_t)m_draw(m, "char_roll") * 3 / 32768 + 1);
    }
    c->hp_max = c->hp;
    c->hp_copy = c->hp;
    c->thac0 = (int16_t)m_thac0(c->class_bits, c->level);
    c->gold = 0;
    for (int l = 1; l <= c->level; l++) {
        for (int k = 0; k < l; k++) {
            c->gold += m_dice(m, 100, 1, 0);
        }
    }
}

static int m_count(const Model *m, const char *fn)
{
    int n = 0;
    for (int i = 0; i < m->n && i < LOG_MAX; i++) {
        n += strcmp(m->log[i].fn, fn) == 0;
    }
    return n;
}

// A row's precondition on a model run: up to two raw abilities in ranges (ab -1: none), the
// number of class hit-point dice (-1: any) and the first one's face (0: any).
typedef struct Pre {
    int ab1;
    int lo1, hi1;
    int ab2;
    int lo2, hi2;
    int hp_count;
    int hp_first;
} Pre;

#define PRE_ANY ((Pre){-1, 0, 0, -1, 0, 0, -1, 0})

static bool pre_holds(const Model *m, const Pre *p)
{
    if (p->ab1 >= 0 && (m->raw[p->ab1] < p->lo1 || m->raw[p->ab1] > p->hi1)) {
        return false;
    }
    if (p->ab2 >= 0 && (m->raw[p->ab2] < p->lo2 || m->raw[p->ab2] > p->hi2)) {
        return false;
    }
    if (p->hp_count >= 0 && m->hp_dice != p->hp_count) {
        return false;
    }
    return p->hp_first == 0 || (m->hp_dice > 0 && m->hp_die[0] == p->hp_first);
}

static Model mdl;

// D-7 (a)-(c): the first seed whose model run meets pre, the port's char_roll on it from start,
// its record and final seed against the model's. got gets the port's record, mdl the model run.
static bool roll_row(const char *row, const CHARACTER *start, const Pre *pre, CHARACTER *got)
{
    uint32_t seed = 0;
    for (uint32_t s = 1; s <= 1000000u; s++) {
        m_char_roll(&mdl, start, s);
        if (pre_holds(&mdl, pre)) {
            seed = s;
            break;
        }
    }
    if (seed == 0) {
        fprintf(stderr, "%s: no seed up to 10^6 meets the precondition\n", row);
        return false;
    }
    if (mdl.n > LOG_MAX) {
        fprintf(stderr, "%s: %d draws, more than the log holds\n", row, mdl.n);
        return false;
    }
    *got = *start;
    BorlandRand r = {seed};
    char_roll(got, &r);
    bool ok = same_record(row, got, &mdl.ch);
    if (r.seed != mdl.rng.seed) {
        fprintf(stderr, "%s: final seed %08X, the model's %08X\n", row, (unsigned)r.seed,
                (unsigned)mdl.rng.seed);
        ok = false;
    }
    return ok;
}

// The face of logged draw i as a die of sides.
static int log_face(int i, int sides) { return face(sides, mdl.log[i].value); }

// ------------------------------------------------------------------------------- name helpers

// NAM-1
UTEST(rules, NAM_1_class_name)
{
    static const uint8_t bits[6] = {0x01, 0x04, 0x10, 0x08, 0x20, 0x40};
    static const char *const names[6] = {"CLERIC", "FIGHTER", "RANGER", "PALADIN", "MAGE", "THIEF"};
    for (int i = 0; i < 6; i++) {
        const char *s = class_name(bits[i]);
        ASSERT_TRUE(s != NULL);
        EXPECT_STREQ(names[i], s);
    }
    static const uint8_t other[5] = {0, 2, 5, 0x80, 0xFF};
    for (int i = 0; i < 5; i++) {
        const char *s = class_name(other[i]);
        ASSERT_TRUE(s != NULL);
        EXPECT_STREQ("NONE", s);
    }
}

// POS-1
UTEST(rules, POS_1_position_name)
{
    static const char *const texts[6] = {"CAPTAIN         ", "1ST MATE        ",
                                         "HELMSMAN       ",  "2nd HELMSMAN  ",
                                         "NAVIGATOR      ",  "LOOKOUT         "};
    static const size_t lengths[6] = {16, 16, 15, 14, 15, 16};
    for (int i = 0; i < 6; i++) {
        g_party.crew_positions[i] = (uint8_t)(i + 1);
    }
    for (int i = 0; i < 6; i++) {
        const char *s = position_name((int16_t)(i + 1));
        ASSERT_TRUE(s != NULL);
        EXPECT_STREQ(texts[i], s);
        EXPECT_EQ(N(lengths[i]), N(strlen(s)));
    }
    EXPECT_STREQ("CREW", position_name(7));
    EXPECT_STREQ("CREW", position_name(0));
    memset(g_party.crew_positions, 0, 6);
    EXPECT_STREQ(texts[0], position_name(0));
    memset(g_party.crew_positions, 5, 6);
    EXPECT_STREQ(texts[0], position_name(5));
    memset(g_party.crew_positions, 0, 6);
    g_party.crew_positions[2] = 0xFF;
    EXPECT_STREQ("CREW", position_name(-1));
    EXPECT_STREQ(texts[2], position_name(255));
    memset(g_party.crew_positions, 0, 6);
    EXPECT_STREQ("CREW", position_name(256));
    memset(g_party.crew_positions, 0, 6);
}

// CND-1
UTEST(rules, CND_1_condition_text)
{
    CHARACTER c = rec_new(0, 4, 1);
    memset(c.conditions, 0, sizeof c.conditions);
    char buf[32];
    static const struct {
        int16_t hp;
        const char *want;
    } hps[4] = {{-10, "DEAD"}, {-9, "UNCONSCIOUS"}, {0, "UNCONSCIOUS"}, {1, "OK"}};
    for (int i = 0; i < 4; i++) {
        c.hp = hps[i].hp;
        memset(buf, 'x', sizeof buf);
        char *got = char_condition_text(&c, buf);
        ASSERT_TRUE(got == buf);
        EXPECT_STREQ(hps[i].want, buf);
    }
    c.hp = 5;
    static const uint8_t codes[10] = {1, 2, 0x1E, 0, 0, 0, 0, 0, 0, 3};
    for (int i = 0; i < 10; i++) {
        c.conditions[i].code = codes[i];
    }
    EXPECT_TRUE(char_condition_text(&c, buf) == buf);
    EXPECT_STREQ("PETRAFIED", buf);
    memset(c.conditions, 0, sizeof c.conditions);
    c.conditions[2].code = 4;
    c.conditions[5].code = 3;
    EXPECT_STREQ("POISONED", char_condition_text(&c, buf));
    memset(c.conditions, 0, sizeof c.conditions);
    c.conditions[4].code = 5;
    EXPECT_STREQ("DISEASED", char_condition_text(&c, buf));
    memset(c.conditions, 0, sizeof c.conditions);
    c.conditions[7].code = 0x1F;
    EXPECT_STREQ("STUNNED", char_condition_text(&c, buf));
    for (int i = 0; i < 10; i++) {
        c.conditions[i].code = (uint8_t)(0x20 + i);
    }
    EXPECT_STREQ("OK", char_condition_text(&c, buf));
}

// PRS-1
UTEST(rules, PRS_1_prestige_name)
{
    static const struct {
        int8_t prestige;
        const char *want;
    } rows[14] = {{-128, "INFAMOUS"},  {-101, "INFAMOUS"},  {-100, "INFAMOUS"}, {-81, "INFAMOUS"},
                  {-80, "BLACKGUARD"}, {-61, "BLACKGUARD"}, {-60, "ROUGE"},     {-40, "SCOUNDREL"},
                  {-20, "UNRELIABLE"}, {0, "AN UNKNOWN"},   {20, "RELIABLE"},   {27, "RELIABLE"},
                  {28, "INFAMOUS"},    {127, "INFAMOUS"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        memset(g_sprintf_buf, 'x', sizeof g_sprintf_buf);
        char *got = prestige_name(rows[i].prestige);
        ASSERT_TRUE(got == g_sprintf_buf);
        EXPECT_STREQ(rows[i].want, got);
    }
}

// ALN-1
UTEST(rules, ALN_1_alignment_text)
{
    static const struct {
        uint8_t alignment;
        const char *want;
    } rows[13] = {{0x09, "LG"}, {0x0A, "NG"}, {0x0C, "CG"}, {0x11, "LN"}, {0x12, "TN"},
                  {0x14, "CN"}, {0x21, "LE"}, {0x22, "NE"}, {0x24, "CE"}, {0x13, "LN"},
                  {0x03, "LE"}, {0x18, "CG"}, {0x00, "CE"}};
    char buf[8];
    for (size_t i = 0; i < COUNT(rows); i++) {
        memset(buf, 'x', sizeof buf);
        char *got = alignment_text(rows[i].alignment, buf);
        ASSERT_TRUE(got == buf);
        EXPECT_STREQ(rows[i].want, buf);
    }
}

// ------------------------------------------------------------------------------------- the AC

// AC-1: the old bonus kept and DEX 17's +4 added at each call (CP_98 §4 gave 6: DEX 17 is +4).
UTEST(rules, AC_1_items_null)
{
    CHARACTER c = rec_new(0, 4, 1);
    c.ac_bonus = 3;
    c.abilities[DEX] = 17;
    char_update_ac(&c, NULL);
    EXPECT_EQ(7, N(c.ac_bonus));
    char_update_ac(&c, NULL);
    EXPECT_EQ(11, N(c.ac_bonus));
    c.ac_bonus = 3;
    c.abilities[DEX] = 0;
    char_update_ac(&c, NULL);
    EXPECT_EQ(3, N(c.ac_bonus));
}

// AC-2
UTEST(rules, AC_2_items_loop)
{
    ITEM items[16];
    items_clear(items);
    items[0].flags = 0x40;
    items[0].ac_base = 2;
    items[7].flags = 0x40;
    items[7].ac_magic = 3;
    items[15].flags = 0x40;
    items[15].ac_base = 4;
    items[15].ac_magic = 1;
    items[9].flags = 0x41;
    items[9].ac_base = 5;
    items[3].flags = 0x01;
    items[3].ac_base = 9;
    items[3].ac_magic = 9;
    items[5].flags = 0x40;
    CHARACTER c = rec_new(0, 4, 1);
    c.ac_bonus = 50;
    c.abilities[DEX] = 10;
    char_update_ac(&c, items);
    EXPECT_EQ(15, N(c.ac_bonus));
    // The last item alone counts.
    items_clear(items);
    items[15].flags = 0x40;
    items[15].ac_base = 4;
    items[15].ac_magic = 1;
    char_update_ac(&c, items);
    EXPECT_EQ(5, N(c.ac_bonus));
}

// AC-3
UTEST(rules, AC_3_byte_wrap)
{
    ITEM items[16];
    items_clear(items);
    for (int i = 0; i < 13; i++) {
        items[i].flags = 0x40;
        items[i].ac_base = 9;
        items[i].ac_magic = 7;
    }
    CHARACTER c = rec_new(0, 4, 1);
    c.abilities[DEX] = 18;
    char_update_ac(&c, items);
    EXPECT_EQ(-44, N(c.ac_bonus));
    items_clear(items);
    items[4].flags = 0x40;
    items[4].ac_magic = -2;
    c.abilities[DEX] = 10;
    char_update_ac(&c, items);
    EXPECT_EQ(-2, N(c.ac_bonus));
}

// AC-4
UTEST(rules, AC_4_dex_table)
{
    ITEM items[16];
    items_clear(items);
    CHARACTER c = rec_new(0, 4, 1);
    for (int dex = 0; dex <= 18; dex++) {
        c.ac_bonus = 77;
        c.abilities[DEX] = (uint8_t)dex;
        char_update_ac(&c, items);
        EXPECT_EQ(N(T_DEX_AC[dex]), N(c.ac_bonus));
    }
}

// AC-5: GD-1.0.1 PD-63.
UTEST(rules, AC_5_pd63_dex_above_18)
{
    ITEM items[16];
    items_clear(items);
    CHARACTER c = rec_new(0, 4, 1);
    static const uint8_t dex[4] = {18, 19, 20, 255};
    for (int i = 0; i < 4; i++) {
        c.ac_bonus = 77;
        c.abilities[DEX] = dex[i];
        char_update_ac(&c, items);
        EXPECT_EQ(4, N(c.ac_bonus));
    }
}

// -------------------------------------------------------------------------------- the THAC0

static int16_t thac0_of(uint8_t cls, uint8_t level)
{
    CHARACTER c = rec_new(0, cls, level);
    c.thac0 = 99;
    char_update_thac0(&c);
    return c.thac0;
}

// TH-1
UTEST(rules, TH_1_tables)
{
    static const uint8_t warriors[3] = {0x04, 0x08, 0x10};
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(20, N(thac0_of(warriors[i], 0)));
        EXPECT_EQ(16, N(thac0_of(warriors[i], 5)));
        EXPECT_EQ(4, N(thac0_of(warriors[i], 20)));
    }
    EXPECT_EQ(21, N(thac0_of(0x01, 0)));
    EXPECT_EQ(18, N(thac0_of(0x01, 5)));
    EXPECT_EQ(10, N(thac0_of(0x01, 15)));
    EXPECT_EQ(14, N(thac0_of(0x01, 16)));
    EXPECT_EQ(8, N(thac0_of(0x01, 20)));
    EXPECT_EQ(21, N(thac0_of(0x20, 0)));
    EXPECT_EQ(11, N(thac0_of(0x20, 25)));
    EXPECT_EQ(21, N(thac0_of(0x40, 0)));
    EXPECT_EQ(10, N(thac0_of(0x40, 24)));
}

// TH-2: CP_98 C-1, a class outside the six takes the warrior table.
UTEST(rules, TH_2_other_classes_warrior)
{
    static const uint8_t cls[7] = {0, 2, 3, 0x11, 0x41, 0x80, 0xFF};
    for (int i = 0; i < 7; i++) {
        EXPECT_EQ(16, N(thac0_of(cls[i], 5)));
    }
}

// TH-3: the frame past a table's end (GD-1.0.1 RL-5).
UTEST(rules, TH_3_frame)
{
    EXPECT_EQ(21, N(thac0_of(0x40, 26)));
    EXPECT_EQ(11, N(thac0_of(0x40, 51)));
    EXPECT_EQ(21, N(thac0_of(0x40, 52)));
    EXPECT_EQ(8, N(thac0_of(0x40, 72)));
    EXPECT_EQ(20, N(thac0_of(0x40, 74)));
    EXPECT_EQ(4, N(thac0_of(0x40, 94)));
    EXPECT_EQ(21, N(thac0_of(0x20, 26)));
    EXPECT_EQ(18, N(thac0_of(0x20, 30)));
    EXPECT_EQ(8, N(thac0_of(0x20, 46)));
    EXPECT_EQ(20, N(thac0_of(0x20, 48)));
    EXPECT_EQ(20, N(thac0_of(0x01, 22)));
    EXPECT_EQ(4, N(thac0_of(0x01, 42)));
}

// ------------------------------------------------------------------------------ the conditions

static CHARACTER cond_rec(void)
{
    CHARACTER c = rec_new(0, 4, 1);
    static const uint8_t codes[10] = {1, 4, 0, 3, 5, 0, 0x1F, 3, 2, 9};
    for (int i = 0; i < 10; i++) {
        c.conditions[i].code = codes[i];
        c.conditions[i].duration = (uint8_t)(0x30 + i);
    }
    return c;
}

// CC-1
UTEST(rules, CC_1_condition_clear)
{
    CHARACTER c = cond_rec();
    CHARACTER before = c;
    char_condition_clear(&c, 3);
    EXPECT_EQ(0, N(c.conditions[3].code));
    EXPECT_EQ(3, N(c.conditions[7].code));
    EXPECT_EQ(0x33, N(c.conditions[3].duration));
    before.conditions[3].code = 0;
    EXPECT_TRUE(same_record("CC-1 clear 3", &c, &before));
    char_condition_clear(&c, 9);
    EXPECT_EQ(0, N(c.conditions[9].code));
    before.conditions[9].code = 0;
    char_condition_clear(&c, 6);
    char_condition_clear(&c, 0x103);
    EXPECT_TRUE(same_record("CC-1 clear 6, 103h", &c, &before));
    c.conditions[8].code = 0xFF;
    before = c;
    char_condition_clear(&c, -1);
    EXPECT_TRUE(same_record("CC-1 clear -1", &c, &before));
    char_condition_clear(&c, 255);
    EXPECT_EQ(0, N(c.conditions[8].code));
}

// HC-1
UTEST(rules, HC_1_has_condition)
{
    CHARACTER c = cond_rec();
    EXPECT_EQ(1, N(char_has_condition(&c, 9)));
    EXPECT_EQ(1, N(char_has_condition(&c, 3)));
    EXPECT_EQ(0, N(char_has_condition(&c, 6)));
    EXPECT_EQ(1, N(char_has_condition(&c, 0)));
    EXPECT_EQ(0, N(char_has_condition(&c, 0x103)));
    c.conditions[8].code = 0xFF;
    EXPECT_EQ(0, N(char_has_condition(&c, -1)));
    EXPECT_EQ(1, N(char_has_condition(&c, 255)));
    for (int i = 0; i < 10; i++) {
        c.conditions[i].code = (uint8_t)(i + 1);
    }
    EXPECT_EQ(0, N(char_has_condition(&c, 0)));
}

// --------------------------------------------------------------------------------- the levels

// LFE-1
UTEST(rules, LFE_1_level_for_experience)
{
    static const uint8_t cls[6] = {0x04, 0x08, 0x10, 0x20, 0x01, 0x40};
    static const int table[6] = {0, 1, 1, 2, 3, 4};
    for (int i = 0; i < 6; i++) {
        const int32_t *t = T_XP[table[i]];
        int16_t c = (int16_t)cls[i];
        EXPECT_EQ(1, N(level_for_experience(c, -1)));
        EXPECT_EQ(1, N(level_for_experience(c, 0)));
        EXPECT_EQ(1, N(level_for_experience(c, t[1] - 1)));
        EXPECT_EQ(2, N(level_for_experience(c, t[1])));
        EXPECT_EQ(6, N(level_for_experience(c, t[6] - 1)));
        EXPECT_EQ(7, N(level_for_experience(c, t[6])));
        EXPECT_EQ(11, N(level_for_experience(c, t[11] - 1)));
        EXPECT_EQ(12, N(level_for_experience(c, t[11])));
        EXPECT_EQ(12, N(level_for_experience(c, INT32_MAX)));
    }
}

// ---------------------------------------------------------------------------------- the rolls

// ASR-1: the first seed whose four d6 are the given faces.
UTEST(rules, ASR_1_ability_score_roll)
{
    static const int rows[4][5] = {
        {6, 5, 4, 2, 15}, {2, 5, 6, 4, 15}, {3, 3, 3, 3, 9}, {2, 2, 5, 6, 13}};
    for (int k = 0; k < 4; k++) {
        uint32_t seed = 0;
        for (uint32_t s = 1; s <= 1000000u && seed == 0; s++) {
            BorlandRand r = {s};
            bool hit = true;
            for (int i = 0; i < 4; i++) {
                hit = face(6, brand_rand(&r)) == rows[k][i] && hit;
            }
            seed = hit ? s : 0;
        }
        ASSERT_NE(0u, seed);
        mdl.rng.seed = seed;
        mdl.n = 0;
        int want = m_ability(&mdl);
        EXPECT_EQ(N(rows[k][4]), N(want));
        BorlandRand r = {seed};
        EXPECT_EQ(N(rows[k][4]), N(ability_score_roll(&r)));
        EXPECT_EQ(4, mdl.n);
        EXPECT_EQ(N(mdl.rng.seed), N(r.seed));
    }
}

// MSB-1
UTEST(rules, MSB_1_mage_spellbook_init)
{
    static const int ns[2][3] = {{9, 7, 5}, {4, 2, 2}};
    for (int k = 0; k < 2; k++) {
        uint32_t seed = 0;
        for (uint32_t s = 1; s <= 1000000u && seed == 0; s++) {
            BorlandRand r = {s};
            int a = face(6, brand_rand(&r)) + 3;
            int b = face(6, brand_rand(&r)) + 1;
            int c = face(4, brand_rand(&r)) + 1;
            seed = a == ns[k][0] && b == ns[k][1] && c == ns[k][2] ? s : 0;
        }
        ASSERT_NE(0u, seed);
        CHARACTER c = rec_new(0, 0x20, 1);
        memset(c.mage_spellbook, 0xFF, 9);
        c.spell_lock = 9;
        CHARACTER want = c;
        mdl.rng.seed = seed;
        mdl.n = 0;
        m_spellbook(&mdl, &want);
        BorlandRand r = {seed};
        mage_spellbook_init(&c, &r);
        EXPECT_TRUE(same_record("MSB-1", &c, &want));
        EXPECT_EQ(N(mdl.rng.seed), N(r.seed));
        EXPECT_EQ(3, mdl.n);
        EXPECT_EQ(0, N(c.spell_lock));
        uint8_t book[9] = {0};
        for (int i = 0; i < ns[k][0]; i++) {
            book[T_SPELLS1[i] / 8] |= (uint8_t)(1u << (T_SPELLS1[i] % 8));
        }
        for (int i = 0; i < ns[k][1]; i++) {
            book[T_SPELLS2[i] / 8] |= (uint8_t)(1u << (T_SPELLS2[i] % 8));
        }
        for (int i = 0; i < ns[k][2]; i++) {
            book[T_SPELLS3[i] / 8] |= (uint8_t)(1u << (T_SPELLS3[i] % 8));
        }
        EXPECT_EQ(0, memcmp(book, c.mage_spellbook, 9));
        bool id10 = (c.mage_spellbook[1] & 0x04) != 0;
        bool id19 = (c.mage_spellbook[2] & 0x08) != 0;
        bool id45 = (c.mage_spellbook[5] & 0x20) != 0;
        EXPECT_EQ(N(k == 0), N(id10));
        EXPECT_EQ(N(k == 0), N(id19));
        EXPECT_EQ(N(k == 0), N(id45));
        if (k == 1) {
            // Only ids 6, 0, 7, 13 of list 1: byte 0 bits 0, 6, 7; byte 1 bit 5.
            EXPECT_EQ(0xC1, N(c.mage_spellbook[0]));
            EXPECT_EQ(0x20, N(c.mage_spellbook[1]));
        }
    }
}

// CSI-1
UTEST(rules, CSI_1_cleric_spells_init)
{
    static const uint8_t want[9] = {0x6F, 0xDF, 0xFF, 0xBF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t fills[2] = {0x00, 0x5A};
    for (int k = 0; k < 2; k++) {
        CHARACTER c = rec_fill(fills[k], 0, 1, 1);
        CHARACTER before = c;
        g_rand.seed = 12345u;
        cleric_spells_init(&c);
        EXPECT_EQ(0, memcmp(want, c.cleric_spells, 9));
        memcpy(before.cleric_spells, want, 9);
        EXPECT_TRUE(same_record("CSI-1", &c, &before));
        EXPECT_EQ(12345u, g_rand.seed);
    }
}

// CR-1, CR-11: the experience loop, then the copies and THAC0.
UTEST(rules, CR_1_xp_loop_and_copies)
{
    CHARACTER start = rec_new(0, 0x04, 5);
    Pre p = PRE_ANY;
    CHARACTER got;
    ASSERT_TRUE(roll_row("CR-1", &start, &p, &got));
    ASSERT_TRUE(mdl.xp_draws > 0);
    EXPECT_EQ(5, N(level_for_experience(4, got.xp)));
    EXPECT_TRUE(got.xp - mdl.xp_add < 16000);
    EXPECT_TRUE(mdl.xp_add >= 500 && mdl.xp_add <= 999);
    // CR-11
    for (int i = 0; i < 6; i++) {
        EXPECT_EQ(N(got.abilities[i]), N(got.abilities2[i]));
        EXPECT_EQ(N(got.abilities[i]), N(got.abilities3[i]));
    }
    EXPECT_EQ(N(got.xp), N(got.xp_copy));
    EXPECT_EQ(N(got.hp), N(got.hp_max));
    EXPECT_EQ(N(got.hp), N(got.hp_copy));
    EXPECT_EQ(16, N(got.thac0));
}

// CR-2
UTEST(rules, CR_2_below_level)
{
    CHARACTER start = rec_new(0, 0x04, 2);
    start.xp = 1999;
    Pre p = PRE_ANY;
    CHARACTER got;
    ASSERT_TRUE(roll_row("CR-2 1999", &start, &p, &got));
    ASSERT_TRUE(mdl.n > 2);
    EXPECT_EQ(1, mdl.xp_draws);
    EXPECT_STREQ("char_roll", mdl.log[0].fn);
    EXPECT_STREQ("dice_roll", mdl.log[1].fn);
    EXPECT_TRUE(got.xp >= 2000);
    start.xp = 2000;
    ASSERT_TRUE(roll_row("CR-2 2000", &start, &p, &got));
    EXPECT_EQ(0, mdl.xp_draws);
    EXPECT_STREQ("dice_roll", mdl.log[0].fn);
    EXPECT_EQ(2000, N(got.xp));
}

// CR-3
UTEST(rules, CR_3_level_cap)
{
    Pre p = PRE_ANY;
    CHARACTER got;
    CHARACTER start = rec_new(0, 0x04, 11);
    ASSERT_TRUE(roll_row("CR-3 11", &start, &p, &got));
    EXPECT_EQ(11, N(got.level));
    EXPECT_EQ(11, N(level_for_experience(4, got.xp)));
    start = rec_new(0, 0x04, 12);
    ASSERT_TRUE(roll_row("CR-3 12", &start, &p, &got));
    EXPECT_EQ(11, N(got.level));
    EXPECT_EQ(11, N(level_for_experience(4, got.xp)));
    start = rec_new(6, 0x04, 12);
    start.fixed_hp = 7;
    ASSERT_TRUE(roll_row("CR-3 race 6", &start, &p, &got));
    EXPECT_EQ(12, N(got.level));
    EXPECT_EQ(0, mdl.xp_draws);
    EXPECT_EQ(0, N(got.xp));
    EXPECT_STREQ("dice_roll", mdl.log[0].fn);
}

// CR-4: exceptional strength (CP_98 C-3).
UTEST(rules, CR_4_exceptional_strength)
{
    static const struct {
        uint8_t race, cls;
        int str;
        bool rolled;
        uint8_t keep;
    } rows[6] = {{0, 0x04, 18, true, 0},   {0, 0x08, 18, true, 0},   {2, 0x10, 18, true, 0},
                 {1, 0x04, 18, false, 57}, {0, 0x20, 18, false, 57}, {0, 0x04, 17, false, 0}};
    for (int k = 0; k < 6; k++) {
        CHARACTER start = rec_new(rows[k].race, rows[k].cls, 1);
        start.exc_str[0] = 57;
        start.exc_str[1] = 5;
        start.exc_str[2] = 6;
        Pre p = PRE_ANY;
        p.ab1 = STR;
        p.lo1 = p.hi1 = rows[k].str;
        CHARACTER got;
        char row[32];
        snprintf(row, sizeof row, "CR-4 row %d", k);
        ASSERT_TRUE(roll_row(row, &start, &p, &got));
        int want = rows[k].keep;
        if (rows[k].rolled) {
            int at = mdl.xp_draws + 24;
            ASSERT_TRUE(mdl.n > at + 1);
            want = (log_face(at, 10) - 1) * 10 + (log_face(at + 1, 10) - 1);
        }
        for (int i = 0; i < 3; i++) {
            EXPECT_EQ(N(want), N(got.exc_str[i]));
        }
    }
}

// CR-5: the race's changes and minimums, at a raw roll below and at each minimum; the class
// chosen so that no class minimum touches the ability.
UTEST(rules, CR_5_race_minimums)
{
    static const struct {
        uint8_t race, cls;
        int ab, raw, want;
    } rows[] = {{1, 0x01, STR, 7, 7},  {1, 0x01, STR, 8, 7},   {1, 0x01, INT, 5, 6},
                {1, 0x01, INT, 6, 6},  {1, 0x01, CON, 9, 10},  {1, 0x01, CON, 10, 10},
                {1, 0x01, DEX, 5, 7},  {1, 0x01, DEX, 6, 7},   {1, 0x01, DEX, 18, 19},
                {2, 0x01, CON, 5, 6},  {2, 0x01, CON, 6, 6},   {2, 0x01, DEX, 5, 6},
                {2, 0x01, DEX, 6, 6},  {3, 0x40, STR, 5, 6},   {3, 0x40, STR, 6, 6},
                {3, 0x40, INT, 4, 6},  {3, 0x40, INT, 5, 6},   {3, 0x40, CON, 7, 8},
                {3, 0x40, CON, 8, 8},  {3, 0x40, WIS, 10, 9},  {4, 0x01, DEX, 4, 6},
                {4, 0x01, DEX, 5, 6},  {4, 0x01, CON, 7, 7},   {4, 0x01, CON, 8, 7},
                {4, 0x01, INT, 7, 8},  {4, 0x01, INT, 8, 8},   {4, 0x01, CHA, 7, 8},
                {4, 0x01, CHA, 8, 8},  {5, 0x01, STR, 7, 8},   {5, 0x01, STR, 8, 8},
                {5, 0x01, CON, 9, 11}, {5, 0x01, CON, 10, 11}, {5, 0x01, CHA, 10, 9}};
    for (size_t k = 0; k < COUNT(rows); k++) {
        CHARACTER start = rec_new(rows[k].race, rows[k].cls, 1);
        Pre p = PRE_ANY;
        p.ab1 = rows[k].ab;
        p.lo1 = p.hi1 = rows[k].raw;
        CHARACTER got;
        char row[32];
        snprintf(row, sizeof row, "CR-5 row %zu", k);
        ASSERT_TRUE(roll_row(row, &start, &p, &got));
        EXPECT_EQ(N(rows[k].want), N(got.abilities[rows[k].ab]));
    }
    // Races 0, 6 and 7: no change and no minimum (a raw STR of 6 or less kept; thieves' DEX 9+).
    static const uint8_t races[3] = {0, 6, 7};
    for (int k = 0; k < 3; k++) {
        CHARACTER start = rec_new(races[k], 0x40, 1);
        Pre p = PRE_ANY;
        p.ab1 = STR;
        p.lo1 = 3;
        p.hi1 = 6;
        p.ab2 = DEX;
        p.lo2 = 9;
        p.hi2 = 18;
        CHARACTER got;
        ASSERT_TRUE(roll_row("CR-5 unchanged", &start, &p, &got));
        EXPECT_EQ(0, memcmp(mdl.raw, got.abilities, 6));
    }
}

// CR-6: the class minimums, race 0, at the minimum minus 1 and at it; race 6's classes 0, 2, 9.
UTEST(rules, CR_6_class_minimums)
{
    static const struct {
        uint8_t cls;
        int ab, min;
    } rows[] = {{0x04, STR, 9},  {0x08, STR, 12}, {0x08, CON, 9},  {0x08, WIS, 13}, {0x08, CHA, 17},
                {0x10, STR, 13}, {0x10, INT, 13}, {0x10, DEX, 13}, {0x10, CON, 14}, {0x10, WIS, 14},
                {0x01, WIS, 9},  {0x20, INT, 10}, {0x40, DEX, 9}};
    for (size_t k = 0; k < COUNT(rows); k++) {
        for (int below = 1; below >= 0; below--) {
            CHARACTER start = rec_new(0, rows[k].cls, 1);
            Pre p = PRE_ANY;
            p.ab1 = rows[k].ab;
            p.lo1 = p.hi1 = rows[k].min - below;
            CHARACTER got;
            char row[40];
            snprintf(row, sizeof row, "CR-6 row %zu below %d", k, below);
            ASSERT_TRUE(roll_row(row, &start, &p, &got));
            EXPECT_EQ(N(rows[k].min), N(got.abilities[rows[k].ab]));
        }
    }
    static const struct {
        uint8_t cls;
        int want;
    } r6[3] = {{0x00, 9}, {0x02, 8}, {0x09, 8}};
    for (int k = 0; k < 3; k++) {
        CHARACTER start = rec_new(6, r6[k].cls, 1);
        start.fixed_hp = 7;
        Pre p = PRE_ANY;
        p.ab1 = STR;
        p.lo1 = p.hi1 = 8;
        CHARACTER got;
        ASSERT_TRUE(roll_row("CR-6 race 6", &start, &p, &got));
        EXPECT_EQ(N(r6[k].want), N(got.abilities[STR]));
        EXPECT_EQ(7, N(got.hp));
        if (r6[k].cls != 0) {
            // No class hit-point die: the abilities' 24 dice, then the one d100 of gold.
            EXPECT_EQ(25, mdl.n);
            EXPECT_EQ(0, mdl.hp_dice);
        } else {
            EXPECT_TRUE(mdl.hp_dice >= 1);
        }
    }
}

// CR-7: hit points.
UTEST(rules, CR_7_hit_points)
{
    static const struct {
        uint8_t race, cls, level;
        int con_lo, con_hi;
        int count, first;
        int bonus; // the adjustment plus the CON bonus, or -100: the dice's sum
    } rows[] = {{0, 0x04, 1, 9, 9, 2, 3, 0},       {0, 0x04, 1, 9, 9, 1, 4, 0},
                {0, 0x04, 1, 16, 16, 1, 0, 2},     {0, 0x04, 1, 17, 17, 1, 0, 3},
                {5, 0x04, 1, 18, 18, 1, 0, 5},     {0, 0x04, 3, 7, 14, 3, 0, -100},
                {0, 0x01, 1, 7, 14, 2, 2, 0},      {0, 0x01, 1, 7, 14, 1, 3, 0},
                {0, 0x40, 1, 7, 14, 2, 1, 0},      {0, 0x40, 1, 7, 14, 1, 2, 0},
                {0, 0x08, 2, 3, 18, -1, 0, -1000}, {0, 0x10, 2, 3, 18, -1, 0, -1000}};
    for (size_t k = 0; k < COUNT(rows); k++) {
        CHARACTER start = rec_new(rows[k].race, rows[k].cls, rows[k].level);
        Pre p = PRE_ANY;
        p.ab1 = CON;
        p.lo1 = rows[k].con_lo;
        p.hi1 = rows[k].con_hi;
        p.hp_count = rows[k].count;
        p.hp_first = rows[k].first;
        CHARACTER got;
        char row[32];
        snprintf(row, sizeof row, "CR-7 row %zu", k);
        ASSERT_TRUE(roll_row(row, &start, &p, &got));
        if (rows[k].bonus == -1000) {
            continue; // the model alone
        }
        ASSERT_TRUE(mdl.hp_dice >= 1);
        int want = mdl.hp_die[mdl.hp_dice - 1] + rows[k].bonus;
        if (rows[k].bonus == -100) {
            want = mdl.hp_die[0] + mdl.hp_die[1] + mdl.hp_die[2];
        }
        EXPECT_EQ(N(want), N(got.hp));
    }
}

// CR-8: a mage's hit points, d4 of 1 at CON 3, 4 and 9.
UTEST(rules, CR_8_mage_hit_points)
{
    static const struct {
        int con;
        int draws; // char_roll's own draws
    } rows[3] = {{3, 0}, {4, 1}, {9, 0}};
    for (int k = 0; k < 3; k++) {
        CHARACTER start = rec_new(0, 0x20, 1);
        Pre p = PRE_ANY;
        p.ab1 = CON;
        p.lo1 = p.hi1 = rows[k].con;
        p.hp_first = 1;
        CHARACTER got;
        ASSERT_TRUE(roll_row("CR-8", &start, &p, &got));
        EXPECT_EQ(N(rows[k].draws), N(m_count(&mdl, "char_roll")));
        if (k == 0) {
            EXPECT_EQ(-1, N(got.hp));
        } else if (k == 1) {
            EXPECT_TRUE(got.hp >= 1 && got.hp <= 3);
            EXPECT_STREQ("char_roll", mdl.log[mdl.n - 2].fn);
        } else {
            EXPECT_EQ(1, N(got.hp));
        }
    }
}

// CR-9: the spells.
UTEST(rules, CR_9_spells)
{
    static const uint8_t cleric[9] = {0x6F, 0xDF, 0xFF, 0xBF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t priests[2] = {0x08, 0x01};
    Pre p = PRE_ANY;
    CHARACTER got;
    for (int k = 0; k < 2; k++) {
        CHARACTER start = rec_new(0, priests[k], 1);
        ASSERT_TRUE(roll_row("CR-9 priest", &start, &p, &got));
        EXPECT_EQ(0, memcmp(cleric, got.cleric_spells, 9));
    }
    // A mage of race 0: the spellbook's three dice right after the one d4.
    CHARACTER start = rec_new(0, 0x20, 1);
    ASSERT_TRUE(roll_row("CR-9 mage", &start, &p, &got));
    ASSERT_TRUE(mdl.n >= 28);
    uint8_t book[9] = {0};
    int n1 = log_face(25, 6) + 3;
    int n2 = log_face(26, 6) + 1;
    int n3 = log_face(27, 4) + 1;
    for (int i = 0; i < n1; i++) {
        book[T_SPELLS1[i] / 8] |= (uint8_t)(1u << (T_SPELLS1[i] % 8));
    }
    for (int i = 0; i < n2; i++) {
        book[T_SPELLS2[i] / 8] |= (uint8_t)(1u << (T_SPELLS2[i] % 8));
    }
    for (int i = 0; i < n3; i++) {
        book[T_SPELLS3[i] / 8] |= (uint8_t)(1u << (T_SPELLS3[i] % 8));
    }
    EXPECT_EQ(0, memcmp(book, got.mage_spellbook, 9));
    EXPECT_EQ(0, N(got.spell_lock));
    // A mage of race 6 keeps its spellbook: no spell draw.
    start = rec_new(6, 0x20, 1);
    start.fixed_hp = 7;
    ASSERT_TRUE(roll_row("CR-9 mage race 6", &start, &p, &got));
    for (int i = 0; i < 9; i++) {
        EXPECT_EQ(0x5A, N(got.mage_spellbook[i]));
    }
    EXPECT_EQ(0x5A, N(got.spell_lock));
    EXPECT_EQ(26, mdl.n);
}

// CR-10: race 6's hit points.
UTEST(rules, CR_10_race_6_hit_points)
{
    Pre p = PRE_ANY;
    p.ab1 = STR;
    p.lo1 = 3;
    p.hi1 = 17;
    CHARACTER got;
    CHARACTER start = rec_new(6, 0x04, 3);
    start.fixed_hp = 25;
    ASSERT_TRUE(roll_row("CR-10 fixed", &start, &p, &got));
    EXPECT_TRUE(mdl.hp_dice >= 3);
    EXPECT_EQ(24 + mdl.hp_dice + 6, mdl.n);
    EXPECT_EQ(25, N(got.hp));
    start.fixed_hp = 0;
    start.hit_dice.sides = 8;
    start.hit_dice.count = 3;
    start.hit_dice.bonus = 2;
    ASSERT_TRUE(roll_row("CR-10 dice", &start, &p, &got));
    ASSERT_EQ(24 + mdl.hp_dice + 3 + 6, mdl.n);
    int at = mdl.n - 6 - 3;
    EXPECT_EQ(N(log_face(at, 8) + log_face(at + 1, 8) + log_face(at + 2, 8) + 2), N(got.hp));
    start.fixed_hp = -1;
    ASSERT_TRUE(roll_row("CR-10 -1", &start, &p, &got));
    EXPECT_EQ(-1, N(got.hp));
    EXPECT_EQ(0, N(m_count(&mdl, "char_roll")));
    EXPECT_EQ(24 + mdl.hp_dice + 6, mdl.n);
}

// CR-12: gold.
UTEST(rules, CR_12_gold)
{
    Pre p = PRE_ANY;
    CHARACTER got;
    CHARACTER start = rec_new(0, 0x01, 1);
    ASSERT_TRUE(roll_row("CR-12 level 1", &start, &p, &got));
    EXPECT_EQ(N(log_face(mdl.n - 1, 100)), N(got.gold));
    start = rec_new(0, 0x01, 3);
    ASSERT_TRUE(roll_row("CR-12 level 3", &start, &p, &got));
    int32_t sum = 0;
    for (int i = mdl.n - 6; i < mdl.n; i++) {
        sum += log_face(i, 100);
    }
    EXPECT_EQ(N(sum), N(got.gold));
    start = rec_new(0, 0x01, 0);
    start.gold = 12345;
    ASSERT_TRUE(roll_row("CR-12 level 0", &start, &p, &got));
    EXPECT_EQ(0, N(got.gold));
    EXPECT_EQ(25, mdl.n);
    EXPECT_STREQ("char_roll", mdl.log[24].fn);
    EXPECT_TRUE(got.hp >= 1 && got.hp <= 3);
    start = rec_new(6, 0x02, 20);
    start.fixed_hp = 7;
    ASSERT_TRUE(roll_row("CR-12 race 6 level 20", &start, &p, &got));
    ASSERT_EQ(24 + 210, mdl.n);
    sum = 0;
    for (int i = 24; i < mdl.n; i++) {
        sum += log_face(i, 100);
    }
    EXPECT_EQ(N(sum), N(got.gold));
}

// CR-13: the citadel's LICH (GD-1.0.1 RL-5's THAC0 frame).
UTEST(rules, CR_13_citadel_lich)
{
    static const struct {
        uint8_t level;
        int thac0;
    } rows[3] = {{25, 11}, {26, 21}, {30, 18}};
    Pre p = PRE_ANY;
    for (int k = 0; k < 3; k++) {
        CHARACTER start = rec_new(6, 0x20, rows[k].level);
        start.fixed_hp = 0;
        start.hit_dice.sides = 8;
        start.hit_dice.count = 11;
        start.hit_dice.bonus = 0;
        CHARACTER got;
        ASSERT_TRUE(roll_row("CR-13", &start, &p, &got));
        EXPECT_EQ(N(rows[k].level), N(got.level));
        EXPECT_EQ(N(rows[k].thac0), N(got.thac0));
        if (rows[k].level == 30) {
            // 24 ability dice, 30 d4, 11 d8, then 465 d100.
            EXPECT_EQ(24 + 30 + 11 + 465, mdl.n);
        }
    }
}

// AD5-1: the rolls draw from their own stream only.
UTEST(rules, AD5_1_own_stream)
{
    g_rand.seed = 777u;
    CHARACTER start = rec_new(0, 0x04, 3);
    CHARACTER got[2];
    for (uint32_t s = 1; s <= 2; s++) {
        got[s - 1] = start;
        BorlandRand r = {s};
        char_roll(&got[s - 1], &r);
        m_char_roll(&mdl, &start, s);
        EXPECT_TRUE(same_record("AD5-1 char_roll", &got[s - 1], &mdl.ch));
        EXPECT_EQ(N(mdl.rng.seed), N(r.seed));
        BorlandRand a = {s};
        mdl.rng.seed = s;
        mdl.n = 0;
        int want = m_ability(&mdl);
        EXPECT_EQ(N(want), N(ability_score_roll(&a)));
        EXPECT_EQ(N(mdl.rng.seed), N(a.seed));
        CHARACTER c = start;
        CHARACTER w = start;
        BorlandRand b = {s};
        mdl.rng.seed = s;
        m_spellbook(&mdl, &w);
        mage_spellbook_init(&c, &b);
        EXPECT_TRUE(same_record("AD5-1 spellbook", &c, &w));
        EXPECT_EQ(N(mdl.rng.seed), N(b.seed));
    }
    EXPECT_FALSE(same_record("AD5-1 (a difference is expected)", &got[0], &got[1]));
    EXPECT_EQ(777u, g_rand.seed);
}

// ------------------------------------------------------------------------------ the sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static uint8_t *game_file(const char *name, size_t *size)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game_dir(), name);
    return host_load_file(path, size);
}

// SBX-1: the original's own results in SJ_decomp's sandbox.
UTEST(rules_sandbox, SBX_1_original_records)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-1 needs the sandbox's DEFAULT.PTY, .PIM and "
                   ".CRW");
    }
    size_t npty = 0;
    size_t npim = 0;
    size_t ncrw = 0;
    uint8_t *pty = game_file("DEFAULT.PTY", &npty);
    uint8_t *pim = game_file("DEFAULT.PIM", &npim);
    uint8_t *crw = game_file("DEFAULT.CRW", &ncrw);
    ASSERT_TRUE(pty != NULL && pim != NULL && crw != NULL);
    ASSERT_EQ(N(PARTY_SIZE), N(npty));
    ASSERT_EQ(N(10 * 16 * ITEM_SIZE), N(npim));
    ASSERT_TRUE(ncrw >= 2);
    int sailors = crw[0] | crw[1] << 8;
    ASSERT_EQ(30, sailors);
    ASSERT_EQ(N(2 + 30 * CHARACTER_SIZE), N(ncrw));
    static PARTY party;
    world_party_read(pty, &party);
    int checked = 0;
    for (int i = 0; i < 10 + sailors; i++) {
        CHARACTER want;
        if (i < 10) {
            want = party.crew[i];
        } else {
            world_character_read(crw + 2 + (size_t)(i - 10) * CHARACTER_SIZE, &want);
        }
        ASSERT_NE(0, N(want.name[0]));
        CHARACTER c = want;
        if (i < 10) {
            ITEM items[16];
            for (int k = 0; k < 16; k++) {
                world_item_read(pim + ((size_t)i * 16 + (size_t)k) * ITEM_SIZE, &items[k]);
            }
            c.ac_bonus = 99;
            char_update_ac(&c, items);
            EXPECT_EQ(N(want.ac_bonus), N(c.ac_bonus));
        }
        c.thac0 = -999;
        char_update_thac0(&c);
        EXPECT_EQ(N(want.thac0), N(c.thac0));
        EXPECT_EQ(N(want.level), N(level_for_experience((int16_t)want.class_bits, want.xp)));
        EXPECT_EQ(0, memcmp(want.abilities, want.abilities2, 6));
        EXPECT_EQ(0, memcmp(want.abilities, want.abilities3, 6));
        EXPECT_EQ(N(want.xp), N(want.xp_copy));
        EXPECT_EQ(N(want.hp_max), N(want.hp_copy));
        checked++;
    }
    EXPECT_EQ(40, checked);
    host_free(pty);
    host_free(pim);
    host_free(crw);
}

// ------------------------------------------------------------------------------- the traces

#ifdef SJPORT_TRACE

static bool trace_dir(const char *leaf, char *dir, size_t size)
{
    snprintf(dir, size, "%s/%s", SJPORT_TEST_SCRATCH, leaf);
    return host_init(true) && host_remove_tree(dir) && host_make_dirs(dir);
}

// Whether functions.tsv has name's row of run 0 with calls calls.
static bool trace_row(const char *text, const char *name, int calls)
{
    char row[96];
    snprintf(row, sizeof row, "0\tSJ\t%s\t%d\t", name, calls);
    const char *at = strstr(text, row);
    bool ok = at != NULL && (at == text || at[-1] == '\n');
    if (!ok) {
        fprintf(stderr, "functions.tsv lacks %s with %d calls\n", name, calls);
    }
    return ok;
}

static char *trace_text(const char *dir, const char *name)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    size_t size = 0;
    return host_load_file(path, &size);
}

// TRC-1: one call of each function, char_roll a race 0 mage of level 2.
UTEST(rules_trace, TRC_1_functions)
{
    CHARACTER start = rec_new(0, 0x20, 2);
    m_char_roll(&mdl, &start, 1);
    ASSERT_TRUE(mdl.xp_draws > 0);
    int xp_draws = mdl.xp_draws;
    char dir[PATH_LEN];
    ASSERT_TRUE(trace_dir("trace1", dir, sizeof dir));
    trace_enable(dir);
    trace_begin_run("SJ");
    char buf[32];
    CHARACTER c = rec_new(0, 0x04, 1);
    BorlandRand r = {1u};
    (void)class_name(1);
    (void)position_name(1);
    (void)char_condition_text(&c, buf);
    (void)prestige_name(0);
    (void)alignment_text(0x12, buf);
    char_update_ac(&c, NULL);
    char_update_thac0(&c);
    char_condition_clear(&c, 3);
    (void)char_has_condition(&c, 3);
    (void)level_for_experience(4, 0);
    (void)ability_score_roll(&r);
    mage_spellbook_init(&c, &r);
    cleric_spells_init(&c);
    CHARACTER m = start;
    BorlandRand r1 = {1u};
    char_roll(&m, &r1);
    ASSERT_TRUE(trace_finish());
    char *text = trace_text(dir, "functions.tsv");
    ASSERT_TRUE(text != NULL);
    static const char *const once[] = {
        "class_name",         "position_name",  "char_condition_text",  "prestige_name",
        "alignment_text",     "char_update_ac", "char_condition_clear", "char_has_condition",
        "cleric_spells_init", "char_roll"};
    for (size_t i = 0; i < COUNT(once); i++) {
        EXPECT_TRUE(trace_row(text, once[i], 1));
    }
    EXPECT_TRUE(trace_row(text, "char_update_thac0", 2));
    EXPECT_TRUE(trace_row(text, "ability_score_roll", 7));
    EXPECT_TRUE(trace_row(text, "mage_spellbook_init", 2));
    EXPECT_TRUE(trace_row(text, "level_for_experience", xp_draws + 2));
    host_free(text);
}

// TRC-2: rand.tsv draw by draw: char_roll of a race 0 fighter of level 3 with STR 18, then
// ability_score_roll and mage_spellbook_init on the same stream.
UTEST(rules_trace, TRC_2_draws)
{
    CHARACTER start = rec_new(0, 0x04, 3);
    Pre p = PRE_ANY;
    p.ab1 = STR;
    p.lo1 = p.hi1 = 18;
    uint32_t seed = 0;
    for (uint32_t s = 1; s <= 1000000u && seed == 0; s++) {
        m_char_roll(&mdl, &start, s);
        seed = pre_holds(&mdl, &p) ? s : 0;
    }
    ASSERT_NE(0u, seed);
    CHARACTER w = start;
    (void)m_ability(&mdl);
    m_spellbook(&mdl, &w);
    ASSERT_TRUE(mdl.n > 30 && mdl.n < LOG_MAX);
    ASSERT_TRUE(m_count(&mdl, "char_roll") > 0);
    static char want[LOG_MAX * 32];
    size_t len = (size_t)snprintf(want, sizeof want, "run\tkind\tfunction\tvalue\n");
    for (int i = 0; i < mdl.n; i++) {
        len += (size_t)snprintf(want + len, sizeof want - len, "0\tdraw\t%s\t%d\n", mdl.log[i].fn,
                                mdl.log[i].value);
    }
    char dir[PATH_LEN];
    ASSERT_TRUE(trace_dir("trace2", dir, sizeof dir));
    trace_enable(dir);
    trace_begin_run("SJ");
    CHARACTER c = start;
    BorlandRand r = {seed};
    char_roll(&c, &r);
    (void)ability_score_roll(&r);
    mage_spellbook_init(&c, &r);
    ASSERT_TRUE(trace_finish());
    char *text = trace_text(dir, "rand.tsv");
    ASSERT_TRUE(text != NULL);
    bool same = strcmp(text, want) == 0;
    if (!same) {
        fprintf(stderr, "--- got\n%s--- expected\n%s---\n", text, want);
    }
    EXPECT_TRUE(same);
    host_free(text);
}

#endif

// ------------------------------------------------------------------------ exit paths (CTest)

#ifdef SHARED_RULES_EXITS

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the fatal call returned.
static void exit_lfe(int16_t cls)
{
    (void)level_for_experience(cls, 0);
    exit(99);
}

static void exit_thac0(uint8_t cls, uint8_t level)
{
    CHARACTER c = rec_new(0, cls, level);
    char_update_thac0(&c);
    exit(99);
}

UTEST(rules_exit, X_1_lfe_class_0)
{
    (void)utest_result;
    exit_lfe(0);
}
UTEST(rules_exit, X_2_lfe_class_2)
{
    (void)utest_result;
    exit_lfe(2);
}
UTEST(rules_exit, X_3_lfe_class_11h)
{
    (void)utest_result;
    exit_lfe(0x11);
}
UTEST(rules_exit, X_4_lfe_class_41h)
{
    (void)utest_result;
    exit_lfe(0x41);
}
UTEST(rules_exit, X_5_lfe_class_80h)
{
    (void)utest_result;
    exit_lfe(0x80);
}
UTEST(rules_exit, X_6_lfe_class_minus_1)
{
    (void)utest_result;
    exit_lfe(-1);
}

UTEST(rules_exit, X_7_char_roll_class_0)
{
    (void)utest_result;
    CHARACTER c = rec_new(0, 0, 1);
    BorlandRand r = {1u};
    char_roll(&c, &r);
    exit(99);
}

UTEST(rules_exit, X_8_thac0_fighter_21)
{
    (void)utest_result;
    exit_thac0(0x04, 21);
}
UTEST(rules_exit, X_9_thac0_cleric_21)
{
    (void)utest_result;
    exit_thac0(0x01, 21);
}
UTEST(rules_exit, X_10_thac0_thief_25)
{
    (void)utest_result;
    exit_thac0(0x40, 25);
}
UTEST(rules_exit, X_11_thac0_thief_96)
{
    (void)utest_result;
    exit_thac0(0x40, 96);
}
UTEST(rules_exit, X_12_thac0_mage_70)
{
    (void)utest_result;
    exit_thac0(0x20, 70);
}
UTEST(rules_exit, X_13_thac0_class_FFh_255)
{
    (void)utest_result;
    exit_thac0(0xFF, 255);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_shared_rules: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
