// [DR-1.0.1 #128] persist.codec (TA-1.0.1.5 §4.3, §8, AD-4, AD-6, AD-7, AD-10; GD-1.0.1 PD-13,
// PD-25, RL-1, RL-4, RL-18, RL-22; coding plan CP_128 §4, D-8): the original codec's files against
// the original's results (SJ_decomp docs/formats/GSF.md, src/sf3/OVL01.c save_game and load_game)
// and its runs' files.
//
// Each case builds SCRATCH/<case>: a save folder and a current game, handed to files_set_places.
// Synthetic records have byte j of record r equal to (59r + 7j + 3) mod 256, so every record
// differs. The expected .SFI of a build is the test's own model of save_game's step 4 over the
// files the case wrote (one count word and one 550-byte buffer, zero at the start: AD-7); the
// expected parts of a read and the files of a split come from the test's own layout of a synthetic
// .SFI: nothing expected is computed by persist_original.c. The oracle cases read SJ_decomp's runs
// traces/p411 and traces/p704 (SJ_DECOMP_DIR) and its sandbox (SJPORT_GAME_DIR), copy their files
// into the case's folders, and skip with a message without them. Inputs are asserted present and
// non-empty before their properties; outputs are prefilled so that a write that does not happen
// shows.
//
// Built a second time with PERSIST_CODEC_EXITS as test_persist_codec_exits, whose codec_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #148] The NP cases: persist_nam_path, the save a last-save record names (TA-1.0.1.6
// §4.4; GD-1.0.1 PD-9, PD-66; coding plan CP_148 §4).
//
// [DR-1.0.1 #184] The RD, SPL and ORC cases read a save through persist_save_read, the one file
// S1_save.sav that persist_file_build makes from the case's three spans and the owners O
// (TA-1.0.1.7 §4.3, §4.7; coding plan CP_184 §4, D-12); spans the build refuses are framed by the
// test's own writer of the file's layout, so the reader's checks still see them. The empty name
// refuses.
//
// [DR-1.0.1 #173] Every save file holds five sections, ECHP the fifth, from the enemy crew table E
// (entries 120-143 distinct); the caller's World holds other distinct words there, and a read
// gives load.world E's, never the caller's (TA-1.0.1.7 §4.3; coding plan CP_173 §4, D-8, D-11).
//
// [DR-1.0.1 #339] persist_sfi_split takes the snapshot flag (TA-1.0.1.11 §4.3, AD-6; coding plan
// CP_339 §4): SPL-1 to SPL-7 and the exits pass false; SPL-8 to SPL-10 split C11's snapshot.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/files/files.h"
#include "engine/util/util.h"
#include "game/world/world.h"
#include "host/host.h"
#include "persist/persist.h"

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
#ifndef SJ_DECOMP_DIR
#error "SJ_DECOMP_DIR names SJ_decomp's folder (tests/CMakeLists.txt)"
#endif

#define SCRATCH SJPORT_TEST_SCRATCH
#define TRACES SJ_DECOMP_DIR "/traces"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum {
    ITEMS = 160,
    BLOCK = 16 * ITEM_SIZE,
    PORTS = 6,
    MODEL_CAP = 1 << 20,

    // The synthetic records' numbers: the full game F's files and a synthetic .SFI share them.
    R_CRW = 1,
    R_OPCREW = 3,
    R_CRG = 5,
    R_ITEM = 7,
    R_BLOCK = R_ITEM + ITEMS,
    R_ROL = R_BLOCK + 32,
    R_LOG = R_ROL + PORTS,
    R_GSF = 300,
    R_PTY = 400,
    R_JUNK = 500,

    // F's .SFI (counts 2, 2, 2; two sailors; a 35-byte log): each part's offset.
    F_OPCREW = 2 + 2 * CHARACTER_SIZE,
    F_CARGO = F_OPCREW + 2 + 2 * CHARACTER_SIZE,
    F_ITEMS = F_CARGO + 2 + 2 * CARGO_SIZE,
    F_BLOCKS = F_ITEMS + ITEMS * ITEM_SIZE,
    F_PORTS = F_BLOCKS + 2 * BLOCK,
    F_CAPLOG = F_PORTS + PORTS * ROL_SIZE,
    F_LOG = 35,
    F_SIZE = F_CAPLOG + 4 + F_LOG
};

// ------------------------------------------------------------------------------------- helpers

// Blocks the cases allocate, kept here until the next case's setup frees them, so a failed
// assertion leaks nothing past its case.
#define ALLOCS_MAX 256
static void *allocs[ALLOCS_MAX];

static void *adopt(void *p)
{
    size_t i = 0;
    while (i < ALLOCS_MAX && allocs[i] != NULL) {
        i++;
    }
    if (p == NULL || i == ALLOCS_MAX) {
        fprintf(stderr, "test_persist_codec: out of memory\n");
        exit(97);
    }
    allocs[i] = p;
    return p;
}

static void *xmalloc(size_t n) { return adopt(calloc(n > 0 ? n : 1, 1)); }

static void allocs_release(void)
{
    for (size_t i = 0; i < ALLOCS_MAX; i++) {
        free(allocs[i]);
        allocs[i] = NULL;
    }
}

// Byte j of synthetic record r.
static uint8_t synth(int r, size_t j)
{
    return (uint8_t)(59u * (unsigned)r + 7u * (unsigned)j + 3u);
}

// nrec records of size bytes from record first on at p.
static void fill(uint8_t *p, int first, size_t nrec, size_t size)
{
    for (size_t k = 0; k < nrec * size; k++) {
        p[k] = synth(first + (int)(k / size), k % size);
    }
}

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)((unsigned)v & 0xFFu);
    p[1] = (uint8_t)((unsigned)v >> 8 & 0xFFu);
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8 & 0xFFu);
    p[2] = (uint8_t)(v >> 16 & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

static int le_i16(const uint8_t *p)
{
    int v = p[0] | p[1] << 8;
    return v >= 0x8000 ? v - 0x10000 : v;
}

static uint32_t le_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static size_t nonneg(int v) { return v > 0 ? (size_t)v : 0; }

// Whether got equals want, the first difference on stderr.
static bool same(const char *what, const uint8_t *got, const uint8_t *want, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (got[i] != want[i]) {
            fprintf(stderr, "%s: byte %zu is %02X, expected %02X\n", what, i, got[i], want[i]);
            return false;
        }
    }
    return true;
}

static bool all_zero(const void *p, size_t n)
{
    const uint8_t *b = p;
    for (size_t i = 0; i < n; i++) {
        if (b[i] != 0) {
            return false;
        }
    }
    return true;
}

// Whether the size bytes at b + off are synthetic record r.
static bool rec_at(const uint8_t *b, size_t off, int r, size_t size)
{
    for (size_t j = 0; j < size; j++) {
        if (b[off + j] != synth(r, j)) {
            fprintf(stderr, "record %d at %zu: byte %zu is %02X\n", r, off, j, b[off + j]);
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------------------------- fixture

typedef struct Fixture {
    char root[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
} Fixture;

static Fixture fx;
static World cur;
static World cur_before;
static ITEM cur_weapons[2];
static PersistLoad load;

static void join(char out[PATH_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_LEN, "%s/%s", dir, rel);
}

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    return host_save_file(path, data, n);
}

static uint8_t *load_file(const char *dir, const char *rel, size_t *n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    *n = 0;
    return host_load_file(path, n);
}

static bool absent(const char *dir, const char *rel)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    return host_path_kind(path, NULL) == HOST_PATH_NONE;
}

// The caller's World of a read: every byte 33h, owners and both weapons_items set, [DR-1.0.1 #173]
// the enemy crew table's entries 120-143 distinct words other than E's.
static void cur_init(void)
{
    memset(&cur, 0x33, sizeof cur);
    cur.owners.port[2] = 0x1234;
    cur.owners.building[5][9] = 0x4321;
    for (int i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        cur.enemy_crew_hp[i] = (int16_t)(0x4400 + i);
    }
    cur.game.ship.weapons_items = &cur_weapons[0];
    cur.game.enemy.weapons_items = &cur_weapons[1];
    cur_before = cur;
}

// The case's folders rebuilt from nothing, the open objects closed, g_sprintf_buf at its image.
static bool setup(const char *name)
{
    memset(&fx, 0, sizeof fx);
    memset(&load, 0, sizeof load);
    allocs_release();
    cur_init();
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, name);
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.save) || !host_make_dirs(fx.current)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    files_reset();
    util_reset();
    return true;
}

#define CASE_BEGIN(name) ASSERT_TRUE(setup(name))

// ------------------------------------------------------------------------- the current game

enum { G_CRW, G_OPCREW, G_CRG, G_PIM, G_CREW_PIM, G_ROL, G_LOG = G_ROL + PORTS, G_FILES };

static const char *const g_file_names[G_FILES] = {
    "DEFAULT.CRW", "OPCREW.CRW", "DEFAULT.CRG", "DEFAULT.PIM", "CREW.PIM",   "PORT10.ROL",
    "PORT20.ROL",  "PORT21.ROL", "PORT30.ROL",  "PORT60.ROL",  "PORT70.ROL", "CAPLOG.LOG"};

typedef struct GameFile {
    uint8_t *bytes;
    size_t n;
    bool present;
} GameFile;

static GameFile game[G_FILES];

static void game_set(int id, uint8_t *bytes, size_t n)
{
    game[id].bytes = bytes;
    game[id].n = n;
    game[id].present = true;
}

// nrec records of size bytes from record first on, and extra bytes of the next.
static uint8_t *records(size_t size, int first, size_t nrec, size_t extra, size_t *n)
{
    *n = size * nrec + extra;
    uint8_t *p = xmalloc(*n);
    for (size_t k = 0; k < *n; k++) {
        p[k] = synth(first + (int)(k / size), k % size);
    }
    return p;
}

// A counted file: the count word, then nrec records and extra bytes of the next.
static void game_counted(int id, int count, size_t size, int first, size_t nrec, size_t extra)
{
    size_t body = 0;
    uint8_t *recs = records(size, first, nrec, extra, &body);
    if (body > SIZE_MAX - 2) {
        exit(97);
    }
    uint8_t *p = xmalloc(2 + body);
    put16(p, count);
    memcpy(p + 2, recs, body);
    game_set(id, p, 2 + body);
}

static void game_records(int id, size_t size, int first, size_t nrec)
{
    size_t n = 0;
    uint8_t *p = records(size, first, nrec, 0, &n);
    game_set(id, p, n);
}

// The full game F: counts 2, 2, 2, 160 items, two blocks, six .ROL, a 35-byte log.
static void game_full(void)
{
    memset(game, 0, sizeof game);
    game_counted(G_CRW, 2, CHARACTER_SIZE, R_CRW, 2, 0);
    game_counted(G_OPCREW, 2, CHARACTER_SIZE, R_OPCREW, 2, 0);
    game_counted(G_CRG, 2, CARGO_SIZE, R_CRG, 2, 0);
    game_records(G_PIM, ITEM_SIZE, R_ITEM, ITEMS);
    game_records(G_CREW_PIM, ITEM_SIZE, R_BLOCK, 32);
    for (int i = 0; i < PORTS; i++) {
        game_records(G_ROL + i, ROL_SIZE, R_ROL + i, 1);
    }
    uint8_t *log = xmalloc(F_LOG);
    for (size_t j = 0; j < F_LOG; j++) {
        log[j] = synth(R_LOG, j);
    }
    game_set(G_LOG, log, F_LOG);
}

// The present files written into the current game, the missing ones removed.
static bool game_write(void)
{
    for (int i = 0; i < G_FILES; i++) {
        if (game[i].present) {
            if (!put(fx.current, g_file_names[i], game[i].bytes, game[i].n)) {
                return false;
            }
        } else if (!absent(fx.current, g_file_names[i])) {
            char path[PATH_LEN];
            join(path, fx.current, g_file_names[i]);
            if (!host_remove(path)) {
                return false;
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------- the build's model

// save_game's step 4 over game[]: one count word and one 550-byte buffer, zero at the start, over
// which every read lays what the file still holds (AD-7).
typedef struct Model {
    uint8_t *b;
    size_t n;
    uint8_t word[2];
    uint8_t rec[550];
} Model;

static void m_put(Model *m, const uint8_t *p, size_t n)
{
    if (m->n + n > MODEL_CAP) {
        fprintf(stderr, "test_persist_codec: the model outgrew its buffer\n");
        exit(97);
    }
    memcpy(m->b + m->n, p, n);
    m->n += n;
}

static void m_read(const GameFile *f, size_t *pos, uint8_t *dst, size_t n)
{
    size_t k = f->n - *pos < n ? f->n - *pos : n;
    if (k > 0) {
        memcpy(dst, f->bytes + *pos, k);
    }
    *pos += k;
}

static void m_counted(Model *m, const GameFile *f, size_t size)
{
    size_t pos = 0;
    m_read(f, &pos, m->word, 2);
    m_put(m, m->word, 2);
    int count = le_i16(m->word);
    for (int i = 0; i < count; i++) {
        m_read(f, &pos, m->rec, size);
        m_put(m, m->rec, size);
    }
}

static void m_fixed(Model *m, const GameFile *f, size_t count, size_t size)
{
    size_t pos = 0;
    for (size_t i = 0; i < count; i++) {
        m_read(f, &pos, m->rec, size);
        m_put(m, m->rec, size);
    }
}

static Model model;

static uint8_t *model_build(bool temp, int sailors, size_t *n)
{
    memset(&model, 0, sizeof model);
    model.b = xmalloc(MODEL_CAP);
    m_counted(&model, &game[G_CRW], CHARACTER_SIZE);
    if (temp || !game[G_OPCREW].present) {
        memset(model.word, 0, sizeof model.word);
        m_put(&model, model.word, 2);
    } else {
        m_counted(&model, &game[G_OPCREW], CHARACTER_SIZE);
    }
    m_counted(&model, &game[G_CRG], CARGO_SIZE);
    m_fixed(&model, &game[G_PIM], ITEMS, ITEM_SIZE);
    m_fixed(&model, &game[G_CREW_PIM], nonneg(sailors) * 16, ITEM_SIZE);
    for (int i = 0; i < PORTS; i++) {
        m_fixed(&model, &game[G_ROL + i], 1, ROL_SIZE);
    }
    uint8_t len[4] = {0};
    if (game[G_LOG].present) {
        put32(len, (uint32_t)game[G_LOG].n);
        m_put(&model, len, 4);
        m_put(&model, game[G_LOG].bytes, game[G_LOG].n);
    } else {
        m_put(&model, len, 4);
    }
    *n = model.n;
    return model.b;
}

// persist_sfi_build against the model: *size equal to the bytes' count and to the model's (BLD-8),
// every byte the model's. *got (kept until the next setup) and *n the build's.
static bool build_matches(bool temp, int16_t sailors, uint8_t **got, size_t *n)
{
    uint32_t size = 0xDEADBEEFu;
    uint8_t *b = persist_sfi_build(temp, sailors, &size);
    if (b == NULL) {
        fprintf(stderr, "persist_sfi_build returned NULL\n");
        return false;
    }
    adopt(b);
    size_t want_n = 0;
    uint8_t *want = model_build(temp, sailors, &want_n);
    if (size != want_n) {
        fprintf(stderr, "persist_sfi_build: *size %lu, the model %zu\n", (unsigned long)size,
                want_n);
        return false;
    }
    if (!same("persist_sfi_build", b, want, want_n)) {
        return false;
    }
    *got = b;
    *n = size;
    return true;
}

// The full game written and built (temp, sailors), checked against the model.
#define BUILD(temp, sailors, b, n) ASSERT_TRUE(build_matches(temp, sailors, &(b), &(n)))

// ------------------------------------------------------------------------- a synthetic .SFI

typedef struct Spec {
    int16_t count[3]; /* crew, opcrew, cargo */
    int16_t sailors;  /* the .PTY's */
    size_t blocks;    /* CREW.PIM's blocks in the .SFI */
    uint32_t length;  /* the length word L */
    size_t log_n;     /* the bytes after it */
} Spec;

static const int spec_first[3] = {R_CRW, R_OPCREW, R_CRG};
static const size_t spec_size[3] = {CHARACTER_SIZE, CHARACTER_SIZE, CARGO_SIZE};

static Spec spec_f(void)
{
    Spec s = {{2, 2, 2}, 2, 2, F_LOG, F_LOG};
    return s;
}

static size_t spec_total(const Spec *s)
{
    size_t total = 0;
    for (int k = 0; k < 3; k++) {
        total += 2 + nonneg(s->count[k]) * spec_size[k];
    }
    return total + ITEMS * ITEM_SIZE + s->blocks * BLOCK + PORTS * ROL_SIZE + 4 + s->log_n;
}

static uint8_t *sfi_make(const Spec *s, size_t *n)
{
    *n = spec_total(s);
    uint8_t *p = xmalloc(*n);
    size_t at = 0;
    for (int k = 0; k < 3; k++) {
        put16(p + at, s->count[k]);
        at += 2;
        fill(p + at, spec_first[k], nonneg(s->count[k]), spec_size[k]);
        at += nonneg(s->count[k]) * spec_size[k];
    }
    fill(p + at, R_ITEM, ITEMS, ITEM_SIZE);
    at += ITEMS * ITEM_SIZE;
    fill(p + at, R_BLOCK, s->blocks * 16, ITEM_SIZE);
    at += s->blocks * BLOCK;
    fill(p + at, R_ROL, PORTS, ROL_SIZE);
    at += PORTS * ROL_SIZE;
    put32(p + at, s->length);
    at += 4;
    for (size_t j = 0; j < s->log_n; j++) {
        p[at + j] = synth(R_LOG, j);
    }
    return p;
}

// The parts of a synthetic .SFI as the test lays them out.
static PersistSfiParts spec_parts(const Spec *s)
{
    PersistSfiParts p;
    memset(&p, 0, sizeof p);
    uint32_t at = 0;
    uint32_t *offsets[3] = {&p.crew, &p.opcrew, &p.cargo};
    int16_t *counts[3] = {&p.crew_count, &p.opcrew_count, &p.cargo_count};
    for (int k = 0; k < 3; k++) {
        *offsets[k] = at;
        *counts[k] = s->count[k];
        at += (uint32_t)(2 + nonneg(s->count[k]) * spec_size[k]);
    }
    p.sailor_count = s->sailors;
    p.party_items = at;
    at += ITEMS * ITEM_SIZE;
    p.crew_items = at;
    at += (uint32_t)(nonneg(s->sailors) * BLOCK);
    p.ports = at;
    at += PORTS * ROL_SIZE;
    p.caplog = at;
    size_t chunks = (s->length + 499u) / 500u * 500u;
    p.caplog_size = s->length == 0 ? 0 : (uint32_t)(s->log_n < chunks ? s->log_n : chunks);
    return p;
}

static bool parts_equal(const PersistSfiParts *got, const PersistSfiParts *want)
{
    bool ok = got->crew_count == want->crew_count && got->opcrew_count == want->opcrew_count &&
              got->cargo_count == want->cargo_count && got->sailor_count == want->sailor_count &&
              got->crew == want->crew && got->opcrew == want->opcrew && got->cargo == want->cargo &&
              got->party_items == want->party_items && got->crew_items == want->crew_items &&
              got->ports == want->ports && got->caplog == want->caplog &&
              got->caplog_size == want->caplog_size;
    if (!ok) {
        fprintf(stderr,
                "parts: counts %d/%d/%d sailors %d offsets %lu %lu %lu %lu %lu %lu %lu log %lu; "
                "expected %d/%d/%d sailors %d offsets %lu %lu %lu %lu %lu %lu %lu log %lu\n",
                got->crew_count, got->opcrew_count, got->cargo_count, got->sailor_count,
                (unsigned long)got->crew, (unsigned long)got->opcrew, (unsigned long)got->cargo,
                (unsigned long)got->party_items, (unsigned long)got->crew_items,
                (unsigned long)got->ports, (unsigned long)got->caplog,
                (unsigned long)got->caplog_size, want->crew_count, want->opcrew_count,
                want->cargo_count, want->sailor_count, (unsigned long)want->crew,
                (unsigned long)want->opcrew, (unsigned long)want->cargo,
                (unsigned long)want->party_items, (unsigned long)want->crew_items,
                (unsigned long)want->ports, (unsigned long)want->caplog,
                (unsigned long)want->caplog_size);
    }
    return ok;
}

// ------------------------------------------------------------------------------ a save

static uint8_t *gsf_make(size_t n)
{
    uint8_t *p = xmalloc(n);
    for (size_t j = 0; j < n; j++) {
        p[j] = synth(R_GSF + (int)(j / 1000), j % 1000);
    }
    return p;
}

static uint8_t *pty_make(size_t n, int sailors)
{
    uint8_t *p = xmalloc(n);
    for (size_t j = 0; j < n; j++) {
        p[j] = synth(R_PTY + (int)(j / 1000), j % 1000);
    }
    if (n >= 0x12) {
        put16(p + 0x10, sailors);
    }
    return p;
}

// [DR-1.0.1 #184] The owners O every save file of the cases holds, each slot its own value.
static WorldOwners owners_o(void)
{
    WorldOwners o;
    for (size_t i = 0; i < COUNT(o.port); i++) {
        o.port[i] = (uint16_t)(0x0100u + i);
        for (size_t j = 0; j < COUNT(o.building[i]); j++) {
            o.building[i][j] = (uint16_t)(0x2000u + 16u * i + j);
        }
    }
    return o;
}

static void put16u(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8 & 0xFFu);
}

// [DR-1.0.1 #173] The enemy crew table E every save file holds: entries 120-143 5100h + i, distinct
// and other than the caller's; entries 0-119 7E7Eh, which no file holds.
static const int16_t *crew_e(void)
{
    static int16_t e[WORLD_ENEMY_CREW_HP_SLOTS];
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        e[i] = (int16_t)(i < WORLD_GSF_ENEMY_CREW_HP ? 0x7E7E : 0x5100 + i);
    }
    return e;
}

// [DR-1.0.1 #184] The test's own writer of the file's layout (TA-1.0.1.7 §4.3), with no span
// check: "SJPS", version 1, [DR-1.0.1 #173] five entries, the sections, OWNR as uint16s, ECHP as
// e's entries 120-143, the CRC-32.
static uint8_t *frame_make(const uint8_t *gsf, size_t gn, const uint8_t *pty, size_t pn,
                           const uint8_t *sfi, size_t sn, const WorldOwners *o, const int16_t *e,
                           size_t *n)
{
    static const char tags[5][5] = {".GSF", ".PTY", ".SFI", "OWNR", "ECHP"};
    const uint8_t *spans[3] = {gsf, pty, sfi};
    size_t lens[5] = {gn, pn, sn, 132, 48};
    *n = 68 + gn + pn + sn + 132 + 48 + 4;
    uint8_t *f = xmalloc(*n);
    memcpy(f, "SJPS", 4);
    put16u(f + 4, 1);
    put16u(f + 6, 5);
    size_t at = 68;
    for (int k = 0; k < 5; k++) {
        memcpy(f + 8 + 12 * k, tags[k], 4);
        put32(f + 8 + 12 * k + 4, (uint32_t)at);
        put32(f + 8 + 12 * k + 8, (uint32_t)lens[k]);
        if (k < 3 && lens[k] > 0) {
            memcpy(f + at, spans[k], lens[k]);
        }
        at += lens[k];
    }
    size_t w = at - 48 - 132;
    for (size_t i = 0; i < COUNT(o->port); i++, w += 2) {
        put16u(f + w, o->port[i]);
    }
    for (size_t i = 0; i < COUNT(o->building); i++) {
        for (size_t j = 0; j < COUNT(o->building[i]); j++, w += 2) {
            put16u(f + w, o->building[i][j]);
        }
    }
    for (int i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++, w += 2) {
        put16u(f + w, (uint16_t)e[i]);
    }
    put32(f + at, persist_crc32(f, (uint32_t)at));
    return f;
}

// [DR-1.0.1 #184] CP_184 D-12: the save base's one file <base>_save.sav in the save folder, built
// by persist_file_build from the three spans, O and [DR-1.0.1 #173] E, or framed by frame_make when
// the build refuses them.
static bool file_put(const char *base, const uint8_t *gsf, size_t gn, const uint8_t *pty, size_t pn,
                     const uint8_t *sfi, size_t sn)
{
    WorldOwners o = owners_o();
    PersistSections in = {gsf, pty, sfi, (uint32_t)gn, (uint32_t)pn, (uint32_t)sn};
    uint32_t built = 0;
    uint8_t *f = persist_file_build(&in, &o, crew_e(), &built);
    size_t n = built;
    if (f != NULL) {
        adopt(f);
    } else {
        f = frame_make(gsf, gn, pty, pn, sfi, sn, &o, crew_e(), &n);
    }
    char name[64];
    snprintf(name, sizeof name, "%s_save.sav", base);
    return put(fx.save, name, f, n);
}

// The save S1's file in the save folder ([DR-1.0.1 #184] its one file: file_put).
static bool save_put(const uint8_t *gsf, size_t gn, const uint8_t *pty, size_t pn,
                     const uint8_t *sfi, size_t sn)
{
    return file_put("S1", gsf, gn, pty, pn, sfi, sn);
}

// [DR-1.0.1 #184] persist_save_read of a save in the save folder by its DOS name.
static bool read_save(const char *base)
{
    char gsf[64];
    snprintf(gsf, sizeof gsf, "C:\\SPELLJAM\\%s.GSF", base);
    return persist_save_read(gsf, &cur, &load);
}

// The synthetic save of s (a 13,329-byte .GSF, a 5,290-byte .PTY) written and read into load.
static bool load_spec(const Spec *s, uint8_t **sfi, size_t *sn)
{
    uint8_t *gsf = gsf_make(WORLD_GSF_SIZE);
    uint8_t *pty = pty_make(PARTY_SIZE, s->sailors);
    *sfi = sfi_make(s, sn);
    if (!save_put(gsf, WORLD_GSF_SIZE, pty, PARTY_SIZE, *sfi, *sn)) {
        fprintf(stderr, "cannot write the save\n");
        return false;
    }
    return read_save("S1");
}

// The caller's World unchanged, every byte.
static bool cur_unchanged(void) { return memcmp(&cur, &cur_before, sizeof cur) == 0; }

// load.world: the .GSF's five parts, [DR-1.0.1 #184] the owners O from OWNR, both weapons_items
// the caller's, [DR-1.0.1 #173] the enemy crew table's entries 0-119 the .GSF's (in its encode)
// and 120-143 E's from ECHP, not the caller's.
static bool echp_is_e(void)
{
    const int16_t *e = crew_e();
    for (int i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        if (load.world.enemy_crew_hp[i] != e[i]) {
            fprintf(stderr, "enemy_crew_hp[%d] is %04X, expected E's %04X\n", i,
                    (unsigned)(uint16_t)load.world.enemy_crew_hp[i], (unsigned)(uint16_t)e[i]);
            return false;
        }
    }
    return true;
}

static bool world_is(const uint8_t *gsf)
{
    static uint8_t enc[WORLD_GSF_SIZE];
    world_gsf_write(&load.world, enc);
    WorldOwners o = owners_o();
    return same("world", enc, gsf, WORLD_GSF_SIZE) && echp_is_e() &&
           memcmp(&load.world.owners, &o, sizeof o) == 0 &&
           load.world.game.ship.weapons_items == cur.game.ship.weapons_items &&
           load.world.game.enemy.weapons_items == cur.game.enemy.weapons_items;
}

static bool party_is(const uint8_t *pty)
{
    static uint8_t enc[PARTY_SIZE];
    world_party_write(&load.party, enc);
    return same("party", enc, pty, PARTY_SIZE);
}

// ------------------------------------------------------------------------------ the split

// A file of the current game equal to want's n bytes.
static bool file_is(const char *name, const uint8_t *want, size_t n)
{
    size_t got_n = 0;
    uint8_t *got = load_file(fx.current, name, &got_n);
    if (got == NULL) {
        fprintf(stderr, "%s: missing\n", name);
        return false;
    }
    bool ok = got_n == n;
    if (!ok) {
        fprintf(stderr, "%s: %zu bytes, expected %zu\n", name, got_n, n);
    } else {
        ok = same(name, got, want, n);
    }
    host_free(got);
    return ok;
}

// Every state file the split writes equal to its part of sfi under the layout p (OPCREW.CRW only
// on a count other than 0).
static bool split_files_are(const uint8_t *sfi, const PersistSfiParts *p)
{
    bool ok = file_is("DEFAULT.CRW", sfi + p->crew, p->opcrew - p->crew);
    if (p->opcrew_count != 0) {
        ok = file_is("OPCREW.CRW", sfi + p->opcrew, p->cargo - p->opcrew) && ok;
    }
    ok = file_is("DEFAULT.CRG", sfi + p->cargo, p->party_items - p->cargo) && ok;
    ok = file_is("DEFAULT.PIM", sfi + p->party_items, p->crew_items - p->party_items) && ok;
    ok = file_is("CREW.PIM", sfi + p->crew_items, p->ports - p->crew_items) && ok;
    for (int i = 0; i < PORTS; i++) {
        ok =
            file_is(g_file_names[G_ROL + i], sfi + p->ports + (size_t)i * ROL_SIZE, ROL_SIZE) && ok;
    }
    return file_is("CAPLOG.LOG", sfi + p->caplog + 4, p->caplog_size) && ok;
}

// Every state file of the current game replaced by junk of n + its index bytes (n 0: removed).
static bool junk_current(size_t n)
{
    for (int i = 0; i < G_FILES; i++) {
        size_t k = n + (size_t)i;
        uint8_t *p = xmalloc(k);
        fill(p, R_JUNK + i, 1, k);
        if (!put(fx.current, g_file_names[i], p, k)) {
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------------------ the oracles

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static bool folder_exists(const char *path)
{
    return host_path_kind(path, NULL) == HOST_PATH_FOLDER;
}

// from_dir/name copied to to_dir/name; a missing optional file is not copied.
static bool copy_in(const char *from_dir, const char *name, const char *to_dir, bool optional)
{
    size_t n = 0;
    uint8_t *p = load_file(from_dir, name, &n);
    if (p == NULL) {
        if (!optional) {
            fprintf(stderr, "%s/%s: missing\n", from_dir, name);
        }
        return optional;
    }
    bool ok = put(to_dir, name, p, n);
    host_free(p);
    return ok;
}

// A save's three files from dir into the save folder ([DR-1.0.1 #184] as its one file: file_put).
static bool copy_save(const char *dir, const char *base)
{
    char name[64];
    const char *ext[3] = {"GSF", "PTY", "SFI"};
    uint8_t *bytes[3];
    size_t n[3];
    for (int i = 0; i < 3; i++) {
        snprintf(name, sizeof name, "%s.%s", base, ext[i]);
        bytes[i] = adopt(load_file(dir, name, &n[i]));
        if (bytes[i] == NULL) {
            fprintf(stderr, "%s/%s: missing\n", dir, name);
            return false;
        }
    }
    return file_put(base, bytes[0], n[0], bytes[1], n[1], bytes[2], n[2]);
}

// The parts of every sandbox and P7 save (CP_128 §2's inventory): 30 sailors, counts 30/0/3.
static PersistSfiParts oracle_parts(uint32_t caplog_size)
{
    PersistSfiParts p = {30, 0, 3, 30, 0, 15722, 15724, 16005, 37765, 103045, 103297, caplog_size};
    return p;
}

// Reads the save base copied from dir and checks it against its files and the inventory.
static bool oracle_read(const char *dir, const char *base, uint32_t caplog_size)
{
    if (!copy_save(dir, base)) {
        return false;
    }
    if (!read_save(base)) {
        fprintf(stderr, "%s: persist_save_read failed\n", base);
        return false;
    }
    char name[64];
    size_t gn = 0;
    size_t pn = 0;
    size_t sn = 0;
    snprintf(name, sizeof name, "%s.GSF", base);
    uint8_t *gsf = load_file(dir, name, &gn);
    snprintf(name, sizeof name, "%s.PTY", base);
    uint8_t *pty = load_file(dir, name, &pn);
    snprintf(name, sizeof name, "%s.SFI", base);
    uint8_t *sfi = load_file(dir, name, &sn);
    PersistSfiParts want = oracle_parts(caplog_size);
    bool ok = gsf != NULL && pty != NULL && sfi != NULL && gn == WORLD_GSF_SIZE &&
              pn == PARTY_SIZE && sn == 103297u + 4u + caplog_size && world_is(gsf) &&
              party_is(pty) && load.sfi_size == sn && same(base, load.sfi, sfi, sn) &&
              parts_equal(&load.parts, &want);
    if (!ok) {
        fprintf(stderr, "%s: %zu/%zu/%zu bytes\n", base, gn, pn, sn);
    }
    host_free(gsf);
    host_free(pty);
    host_free(sfi);
    return ok;
}

// ======================================================================== DEFAULT.NAM (PD-13)

// NAM-1: a name's bytes, then zeros to 60.
UTEST(codec, NAM_1_names)
{
    const char *names[] = {"C:\\SPELLJAM\\S1", "toril_fn"};
    for (size_t i = 0; i < COUNT(names); i++) {
        uint8_t out[PERSIST_NAM_SIZE];
        memset(out, 0x5A, sizeof out);
        size_t len = strlen(names[i]);
        ASSERT_GT(N(len), 0);
        persist_nam_encode(names[i], out);
        EXPECT_EQ(0, memcmp(out, names[i], len));
        EXPECT_TRUE(all_zero(out + len, PERSIST_NAM_SIZE - len));
    }
}

// NAM-2: the stale text after the NUL becomes zeros.
UTEST(codec, NAM_2_stale_text)
{
    char buf[PERSIST_NAM_SIZE];
    memset(buf, 'Q', sizeof buf);
    memcpy(buf, "S1", 3);
    uint8_t out[PERSIST_NAM_SIZE];
    memset(out, 0x5A, sizeof out);
    persist_nam_encode(buf, out);
    EXPECT_EQ('S', out[0]);
    EXPECT_EQ('1', out[1]);
    EXPECT_TRUE(all_zero(out + 2, PERSIST_NAM_SIZE - 2));
}

// NAM-3: the empty name.
UTEST(codec, NAM_3_empty)
{
    uint8_t out[PERSIST_NAM_SIZE];
    memset(out, 0x5A, sizeof out);
    persist_nam_encode("", out);
    EXPECT_TRUE(all_zero(out, sizeof out));
}

// NAM-4: at most 60 bytes.
UTEST(codec, NAM_4_lengths)
{
    const size_t lengths[] = {59, 60, 61};
    for (size_t k = 0; k < COUNT(lengths); k++) {
        char name[64];
        for (size_t i = 0; i < lengths[k]; i++) {
            name[i] = (char)('A' + (int)(i % 26));
        }
        name[lengths[k]] = '\0';
        uint8_t out[PERSIST_NAM_SIZE];
        memset(out, 0x5A, sizeof out);
        persist_nam_encode(name, out);
        size_t kept = lengths[k] < PERSIST_NAM_SIZE ? lengths[k] : PERSIST_NAM_SIZE;
        EXPECT_EQ(0, memcmp(out, name, kept));
        EXPECT_TRUE(all_zero(out + kept, PERSIST_NAM_SIZE - kept));
    }
}

// ========================================================= persist_nam_path (PD-9, PD-66)

// [DR-1.0.1 #148] TA-1.0.1.6 §4.4's mapping (GD-1.0.1 PD-9, PD-66, AC-14; coding plan CP_148 §4):
// each case's places set by CASE_BEGIN; a record is the name, its NUL, then 'Q' to 60 bytes, the
// stale text the original writes; out is prefilled 'Z'. The expected names are PD-9's literals.

typedef struct NamRow {
    const char *record;
    const char *out;
} NamRow;

// The record of name (fewer than 60 bytes): its bytes, the NUL, then 'Q'.
static void nam_record(uint8_t rec[PERSIST_NAM_SIZE], const char *name)
{
    size_t n = strlen(name);
    memset(rec, 'Q', PERSIST_NAM_SIZE);
    memcpy(rec, name, n);
    rec[n] = 0;
}

// Each row: true, and out its name; the row on stderr if not.
static bool nam_rows(const NamRow *rows, size_t n)
{
    bool ok = true;
    for (size_t i = 0; i < n; i++) {
        uint8_t rec[PERSIST_NAM_SIZE];
        char out[PERSIST_NAME_SIZE];
        nam_record(rec, rows[i].record);
        memset(out, 'Z', sizeof out);
        bool r = persist_nam_path(rec, out);
        bool ended = memchr(out, '\0', sizeof out) != NULL;
        if (!r || !ended || strcmp(out, rows[i].out) != 0) {
            fprintf(stderr, "record %s: %s, out %.*s; expected true, %s\n", rows[i].record,
                    r ? "true" : "false", (int)sizeof out, out, rows[i].out);
            ok = false;
        }
    }
    return ok;
}

// [DR-1.0.1 #182] Each row: false, and out still all 'Z' (TA-1.0.1.7 §4.4: a name outside the
// save folder names nothing); the row on stderr if not. A row's out is unused.
static bool nam_false_rows(const NamRow *rows, size_t n)
{
    bool ok = true;
    for (size_t i = 0; i < n; i++) {
        uint8_t rec[PERSIST_NAM_SIZE];
        char out[PERSIST_NAME_SIZE];
        nam_record(rec, rows[i].record);
        memset(out, 'Z', sizeof out);
        bool r = persist_nam_path(rec, out);
        bool untouched = true;
        for (size_t k = 0; k < sizeof out; k++) {
            untouched = untouched && out[k] == 'Z';
        }
        if (r || !untouched) {
            fprintf(stderr, "record %s: %s, out touched %d; expected false, untouched\n",
                    rows[i].record, r ? "true" : "false", (int)!untouched);
            ok = false;
        }
    }
    return ok;
}

// NP-1: GD:AC-14's four records. [DR-1.0.1 #182] The fourth, on another drive, names nothing.
UTEST(codec, NP_1_ac14)
{
    CASE_BEGIN("NP_1");
    static const NamRow rows[] = {
        {"C:\\SPELLJAM\\S3", "C:\\SPELLJAM\\S3.gsf"},
        {"C:\\SPELLJAM\\SUB\\S3", "C:\\SPELLJAM\\SUB\\S3.gsf"},
        {"sub\\S3", "sub\\S3.gsf"},
    };
    EXPECT_TRUE(nam_rows(rows, COUNT(rows)));
    static const NamRow refused[] = {{"A:\\S3", NULL}};
    EXPECT_TRUE(nam_false_rows(refused, COUNT(refused)));
}

// NP-2: neither a drive nor a '\': the folder put before the name, which would stay bare without
// it.
UTEST(codec, NP_2_bare)
{
    CASE_BEGIN("NP_2");
    static const NamRow rows[] = {
        {"toril_fn", "C:\\SPELLJAM\\toril_fn.gsf"},
        {"S3", "C:\\SPELLJAM\\S3.gsf"},
    };
    EXPECT_TRUE(nam_rows(rows, COUNT(rows)));
}

// NP-3: a drive without a '\': no folder put before it; C: of either case kept. [DR-1.0.1 #182]
// Another drive's name is refused.
UTEST(codec, NP_3_drive)
{
    CASE_BEGIN("NP_3");
    static const NamRow rows[] = {
        {"C:S3", "C:S3.gsf"},
        {"c:s3", "c:s3.gsf"},
    };
    EXPECT_TRUE(nam_rows(rows, COUNT(rows)));
    static const NamRow refused[] = {{"A:S3", NULL}};
    EXPECT_TRUE(nam_false_rows(refused, COUNT(refused)));
}

// NP-4: the resolution's three outcomes: FILES_SAVE kept; [DR-1.0.1 #182] FILES_ROOT and an error
// (a 9-character folder) refused, out untouched.
UTEST(codec, NP_4_resolution)
{
    CASE_BEGIN("NP_4");
    static const NamRow rows[] = {
        {"..\\SPELLJAM\\SUB\\S3", "..\\SPELLJAM\\SUB\\S3.gsf"},
    };
    EXPECT_TRUE(nam_rows(rows, COUNT(rows)));
    static const NamRow refused[] = {
        {"C:\\S3", NULL},
        {"..\\S3", NULL},
        {"C:\\SPELLJAM\\BADNAME12\\S3", NULL},
    };
    EXPECT_TRUE(nam_false_rows(refused, COUNT(refused)));
}

// NP-5: [DR-1.0.1 #182] no fallback to what follows the last '\' or ':': refused.
UTEST(codec, NP_5_last_separator)
{
    CASE_BEGIN("NP_5");
    static const NamRow rows[] = {
        {"A:\\D1\\D2\\S3", NULL},
        {"A:\\D1:X", NULL},
    };
    EXPECT_TRUE(nam_false_rows(rows, COUNT(rows)));
}

// NP-6: the NUL: none in the 60 bytes (false, out untouched), the last byte, the first.
UTEST(codec, NP_6_nul)
{
    CASE_BEGIN("NP_6");
    uint8_t rec[PERSIST_NAM_SIZE];
    char out[PERSIST_NAME_SIZE];
    memset(rec, 'A', sizeof rec);
    memset(out, 'Z', sizeof out);
    EXPECT_FALSE(persist_nam_path(rec, out));
    bool untouched = true;
    for (size_t i = 0; i < sizeof out; i++) {
        untouched = untouched && out[i] == 'Z';
    }
    EXPECT_TRUE(untouched);
    // At byte 59: 59 'A'. [DR-1.0.1 #182] A 59-character component is no 8.3 name: refused, out
    // untouched.
    rec[PERSIST_NAM_SIZE - 1] = 0;
    memset(out, 'Z', sizeof out);
    EXPECT_FALSE(persist_nam_path(rec, out));
    untouched = true;
    for (size_t i = 0; i < sizeof out; i++) {
        untouched = untouched && out[i] == 'Z';
    }
    EXPECT_TRUE(untouched);
    // [DR-1.0.1 #182] At byte 59, a name that resolves to the save folder: 59 characters, kept.
    static const char deep[] = "C:\\SPELLJAM\\AAAAAAAA\\BBBBBBBB\\CCCCCCCC\\DDDDDDDD\\EEEEEEEE\\S3";
    ASSERT_EQ(N(59), N(strlen(deep)));
    memcpy(rec, deep, 59);
    rec[PERSIST_NAM_SIZE - 1] = 0;
    char want[PERSIST_NAME_SIZE];
    snprintf(want, sizeof want, "%s.gsf", deep);
    memset(out, 'Z', sizeof out);
    EXPECT_TRUE(persist_nam_path(rec, out));
    ASSERT_TRUE(memchr(out, '\0', sizeof out) != NULL);
    EXPECT_STREQ(want, out);
    // At byte 0. [DR-1.0.1 #184] The empty name's C:\SPELLJAM\.gsf has no base (TA-1.0.1.7 §4.2):
    // refused, out untouched.
    static const NamRow empty[] = {{"", NULL}};
    EXPECT_TRUE(nam_false_rows(empty, COUNT(empty)));
}

// NP-7: the record's letter case kept.
UTEST(codec, NP_7_case)
{
    CASE_BEGIN("NP_7");
    static const NamRow rows[] = {{"c:\\spelljam\\sub\\s3", "c:\\spelljam\\sub\\s3.gsf"}};
    EXPECT_TRUE(nam_rows(rows, COUNT(rows)));
}

// [DR-1.0.1 #182] The walk is gone: these records, none resolving to the save folder, are refused;
// the prefill check keeps two true records, and a refused one is checked untouched above.
// [DR-1.0.1 #171] NP-8: the separator walk's first and last bytes (the audit's LOOPS-5150efbb,
// CONST-ce620a5a, LOOPE-364a356f): a '\' or ':' as the record's first or last byte; none of
// these resolves to the save folder. On both paths out keeps its prefill past the name's NUL (the
// original's strcpy and strcat write the name alone: CONST-a07cff92); the longer candidate first
// leaves 'g' (of "SUB\S3.gsf") in the stack byte past the shorter one's NUL, which a copy of one
// byte more takes.
UTEST(codec, NP_8_walk_ends)
{
    CASE_BEGIN("NP_8");
    static const NamRow rows[] = {
        {"\\S3", NULL}, {":S3", NULL}, {"A:\\D1\\", NULL}, {"A:", NULL}, {"A:\\S3", NULL},
    };
    EXPECT_TRUE(nam_false_rows(rows, COUNT(rows)));
    static const char *const records[2] = {"C:\\SPELLJAM\\SUB\\S3", "C:\\SPELLJAM\\S3"};
    for (size_t i = 0; i < COUNT(records); i++) {
        uint8_t rec[PERSIST_NAM_SIZE];
        char out[PERSIST_NAME_SIZE];
        nam_record(rec, records[i]);
        memset(out, 'Z', sizeof out);
        ASSERT_TRUE(persist_nam_path(rec, out));
        size_t n = strlen(out);
        ASSERT_LT(n + 1, sizeof out);
        bool kept = true;
        for (size_t k = n + 1; k < sizeof out; k++) {
            kept = kept && out[k] == 'Z';
        }
        EXPECT_TRUE(kept);
    }
}

// ======================================================================== persist_sfi_build

// BLD-1: F; the last record of each part at its offset.
UTEST(codec, BLD_1_full_game)
{
    CASE_BEGIN("BLD_1");
    game_full();
    ASSERT_TRUE(game_write());
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(false, 2, b, n);
    ASSERT_EQ(N(F_SIZE), N(n));
    EXPECT_EQ(2, le_i16(b));
    EXPECT_TRUE(rec_at(b, 2 + CHARACTER_SIZE, R_CRW + 1, CHARACTER_SIZE));
    EXPECT_EQ(2, le_i16(b + F_OPCREW));
    EXPECT_TRUE(rec_at(b, F_OPCREW + 2 + CHARACTER_SIZE, R_OPCREW + 1, CHARACTER_SIZE));
    EXPECT_EQ(2, le_i16(b + F_CARGO));
    EXPECT_TRUE(rec_at(b, F_CARGO + 2 + CARGO_SIZE, R_CRG + 1, CARGO_SIZE));
    EXPECT_TRUE(rec_at(b, F_ITEMS + (ITEMS - 1) * ITEM_SIZE, R_ITEM + ITEMS - 1, ITEM_SIZE));
    EXPECT_TRUE(rec_at(b, F_BLOCKS + 31 * ITEM_SIZE, R_BLOCK + 31, ITEM_SIZE));
    EXPECT_TRUE(rec_at(b, F_PORTS + 5 * ROL_SIZE, R_ROL + 5, ROL_SIZE));
    EXPECT_EQ(N(F_LOG), N(le_u32(b + F_CAPLOG)));
    EXPECT_EQ(synth(R_LOG, F_LOG - 1), b[F_SIZE - 1]);
}

// BLD-2: each counted part at count -1, 0, 1 over two records: the word kept, then no record, no
// record, the first record only.
UTEST(codec, BLD_2_counts)
{
    const int ids[3] = {G_CRW, G_OPCREW, G_CRG};
    const size_t sizes[3] = {CHARACTER_SIZE, CHARACTER_SIZE, CARGO_SIZE};
    const int firsts[3] = {R_CRW, R_OPCREW, R_CRG};
    const size_t offsets[3] = {0, F_OPCREW, F_CARGO};
    const int counts[3] = {-1, 0, 1};
    for (int k = 0; k < 3; k++) {
        for (int c = 0; c < 3; c++) {
            char name[32];
            snprintf(name, sizeof name, "BLD_2_%d_%d", k, c);
            CASE_BEGIN(name);
            game_full();
            game_counted(ids[k], counts[c], sizes[k], firsts[k], 2, 0);
            ASSERT_TRUE(game_write());
            uint8_t *b = NULL;
            size_t n = 0;
            BUILD(false, 2, b, n);
            size_t recs = nonneg(counts[c]);
            ASSERT_EQ(N(F_SIZE - (2 - recs) * sizes[k]), N(n));
            EXPECT_EQ(counts[c], le_i16(b + offsets[k]));
            if (recs == 1) {
                EXPECT_TRUE(rec_at(b, offsets[k] + 2, firsts[k], sizes[k]));
            }
            // The next part's count word right after.
            size_t next = offsets[k] + 2 + recs * sizes[k];
            EXPECT_EQ(k < 2 ? 2 : synth(R_ITEM, 0), k < 2 ? le_i16(b + next) : b[next]);
        }
    }
}

// BLD-3: temp gives OPCREW's word 0 and no record; not temp its two records.
UTEST(codec, BLD_3_temp)
{
    CASE_BEGIN("BLD_3");
    game_full();
    ASSERT_TRUE(game_write());
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(true, 2, b, n);
    ASSERT_EQ(N(F_SIZE - 2 * CHARACTER_SIZE), N(n));
    EXPECT_EQ(0, le_i16(b + F_OPCREW));
    EXPECT_EQ(2, le_i16(b + F_OPCREW + 2));
    BUILD(false, 2, b, n);
    ASSERT_EQ(N(F_SIZE), N(n));
    EXPECT_TRUE(rec_at(b, F_OPCREW + 2, R_OPCREW, CHARACTER_SIZE));
}

// BLD-4: OPCREW.CRW missing, not temp: word 0, no record.
UTEST(codec, BLD_4_opcrew_missing)
{
    CASE_BEGIN("BLD_4");
    game_full();
    game[G_OPCREW].present = false;
    ASSERT_TRUE(game_write());
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(false, 2, b, n);
    ASSERT_EQ(N(F_SIZE - 2 * CHARACTER_SIZE), N(n));
    EXPECT_EQ(0, le_i16(b + F_OPCREW));
    EXPECT_EQ(2, le_i16(b + F_OPCREW + 2));
}

// BLD-5: sailor count -1, 0, 1, 2: none, none, one block, two.
UTEST(codec, BLD_5_sailors)
{
    CASE_BEGIN("BLD_5");
    game_full();
    ASSERT_TRUE(game_write());
    const int16_t sailors[4] = {-1, 0, 1, 2};
    for (int k = 0; k < 4; k++) {
        uint8_t *b = NULL;
        size_t n = 0;
        BUILD(false, sailors[k], b, n);
        size_t blocks = nonneg(sailors[k]);
        ASSERT_EQ(N(F_SIZE - (2 - blocks) * BLOCK), N(n));
        if (blocks > 0) {
            EXPECT_TRUE(rec_at(b, F_BLOCKS + blocks * BLOCK - ITEM_SIZE,
                               R_BLOCK + (int)blocks * 16 - 1, ITEM_SIZE));
        }
        EXPECT_TRUE(rec_at(b, F_BLOCKS + blocks * BLOCK, R_ROL, ROL_SIZE));
    }
}

// BLD-6: the six .ROL in the order 10, 20, 21, 30, 60, 70; g_sprintf_buf ends with the last name.
UTEST(codec, BLD_6_ports)
{
    CASE_BEGIN("BLD_6");
    game_full();
    ASSERT_TRUE(game_write());
    memset(g_sprintf_buf, 'Z', sizeof g_sprintf_buf - 1);
    g_sprintf_buf[sizeof g_sprintf_buf - 1] = '\0';
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(false, 2, b, n);
    for (int i = 0; i < PORTS; i++) {
        EXPECT_TRUE(rec_at(b, F_PORTS + (size_t)i * ROL_SIZE, R_ROL + i, ROL_SIZE));
    }
    EXPECT_STREQ("port70.rol", g_sprintf_buf);
    EXPECT_EQ('Z', g_sprintf_buf[11]);
}

// BLD-7: the log missing, 0, 35, 500, 501 and 1,201 bytes: its length word and every byte.
UTEST(codec, BLD_7_log)
{
    CASE_BEGIN("BLD_7");
    game_full();
    game[G_LOG].present = false;
    ASSERT_TRUE(game_write());
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(false, 2, b, n);
    ASSERT_EQ(N(F_CAPLOG + 4), N(n));
    EXPECT_EQ(0, N(le_u32(b + F_CAPLOG)));
    const size_t lengths[] = {0, 35, 500, 501, 1201};
    for (size_t k = 0; k < COUNT(lengths); k++) {
        uint8_t *log = xmalloc(lengths[k]);
        for (size_t j = 0; j < lengths[k]; j++) {
            log[j] = synth(R_LOG + (int)(j / 500), j % 500);
        }
        game_set(G_LOG, log, lengths[k]);
        ASSERT_TRUE(game_write());
        BUILD(false, 2, b, n);
        ASSERT_EQ(N(F_CAPLOG + 4 + lengths[k]), N(n));
        EXPECT_EQ(N(lengths[k]), N(le_u32(b + F_CAPLOG)));
        if (lengths[k] > 0) {
            EXPECT_EQ(log[lengths[k] - 1], b[n - 1]);
        }
    }
}

// BLD-9a: a DEFAULT.CRW of count 3 with record 1 and 100 bytes of record 2: record 1, then
// record 2's 100 bytes over record 1's rest, twice.
UTEST(codec, BLD_9a_short_crw)
{
    CASE_BEGIN("BLD_9a");
    game_full();
    game_counted(G_CRW, 3, CHARACTER_SIZE, R_CRW, 1, 100);
    ASSERT_TRUE(game_write());
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(false, 2, b, n);
    ASSERT_EQ(N(F_SIZE + CHARACTER_SIZE), N(n));
    EXPECT_TRUE(rec_at(b, 2, R_CRW, CHARACTER_SIZE));
    for (size_t r = 1; r <= 2; r++) {
        const uint8_t *rec = b + 2 + r * CHARACTER_SIZE;
        for (size_t j = 0; j < CHARACTER_SIZE; j++) {
            ASSERT_EQ(synth(j < 100 ? R_CRW + 1 : R_CRW, j), rec[j]);
        }
    }
}

// BLD-9b: the word and the buffer start at zero: a 0-byte DEFAULT.CRW gives word 0 and no record;
// a 1-byte one (05) word 5 and five zero records.
UTEST(codec, BLD_9b_zero_start)
{
    CASE_BEGIN("BLD_9b");
    game_full();
    game_set(G_CRW, xmalloc(1), 0);
    ASSERT_TRUE(game_write());
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(false, 2, b, n);
    ASSERT_EQ(N(F_SIZE - 2 * CHARACTER_SIZE), N(n));
    EXPECT_EQ(0, b[0]);
    EXPECT_EQ(0, b[1]);
    uint8_t *one = xmalloc(1);
    one[0] = 5;
    game_set(G_CRW, one, 1);
    ASSERT_TRUE(game_write());
    BUILD(false, 2, b, n);
    ASSERT_EQ(N(F_SIZE + 3 * CHARACTER_SIZE), N(n));
    EXPECT_EQ(5, b[0]);
    EXPECT_EQ(0, b[1]);
    EXPECT_TRUE(all_zero(b + 2, 5 * CHARACTER_SIZE));
}

// BLD-9c: one count word: an empty OPCREW.CRW after DEFAULT.CRW's count 2 repeats the word and
// CRW record 2 twice; OPCREW.CRW missing, then an empty DEFAULT.CRG gives the word 0 set for it.
UTEST(codec, BLD_9c_one_word)
{
    CASE_BEGIN("BLD_9c");
    game_full();
    game_set(G_OPCREW, xmalloc(1), 0);
    ASSERT_TRUE(game_write());
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(false, 2, b, n);
    ASSERT_EQ(N(F_SIZE), N(n));
    EXPECT_EQ(2, le_i16(b + F_OPCREW));
    EXPECT_TRUE(rec_at(b, F_OPCREW + 2, R_CRW + 1, CHARACTER_SIZE));
    EXPECT_TRUE(rec_at(b, F_OPCREW + 2 + CHARACTER_SIZE, R_CRW + 1, CHARACTER_SIZE));
    game[G_OPCREW].present = false;
    game_set(G_CRG, xmalloc(1), 0);
    ASSERT_TRUE(game_write());
    BUILD(false, 2, b, n);
    ASSERT_EQ(N(F_SIZE - 2 * CHARACTER_SIZE - 2 * CARGO_SIZE), N(n));
    EXPECT_EQ(0, le_i16(b + F_OPCREW + 2));
}

// BLD-9d: one buffer across files: OPCREW.CRW missing, DEFAULT.CRG count 1 with 10 bytes: the 10
// bytes, then CRW record 2's bytes 10-92.
UTEST(codec, BLD_9d_one_buffer)
{
    CASE_BEGIN("BLD_9d");
    game_full();
    game[G_OPCREW].present = false;
    game_counted(G_CRG, 1, CARGO_SIZE, R_CRG, 0, 10);
    ASSERT_TRUE(game_write());
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(false, 2, b, n);
    const uint8_t *rec = b + 2 + 2 * CHARACTER_SIZE + 2 + 2;
    ASSERT_EQ(1, le_i16(rec - 2));
    for (size_t j = 0; j < CARGO_SIZE; j++) {
        ASSERT_EQ(synth(j < 10 ? R_CRG : R_CRW + 1, j), rec[j]);
    }
}

// BLD-9e: short fixed parts: a DEFAULT.PIM of 100 items repeats item 100; a 0-byte PORT20.ROL
// gives PORT10's bytes.
UTEST(codec, BLD_9e_short_fixed)
{
    CASE_BEGIN("BLD_9e");
    game_full();
    game_records(G_PIM, ITEM_SIZE, R_ITEM, 100);
    game_set(G_ROL + 1, xmalloc(1), 0);
    ASSERT_TRUE(game_write());
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(false, 2, b, n);
    ASSERT_EQ(N(F_SIZE), N(n));
    for (size_t i = 100; i < ITEMS; i++) {
        EXPECT_TRUE(rec_at(b, F_ITEMS + i * ITEM_SIZE, R_ITEM + 99, ITEM_SIZE));
    }
    EXPECT_TRUE(rec_at(b, F_PORTS + ROL_SIZE, R_ROL, ROL_SIZE));
}

// BLD-9f: a fresh word and buffer at each call: after a full build, a DEFAULT.CRW of count 1
// without its record gives 524 zeros, and a 0-byte one the word 0.
UTEST(codec, BLD_9f_fresh_per_call)
{
    CASE_BEGIN("BLD_9f");
    game_full();
    ASSERT_TRUE(game_write());
    uint8_t *b = NULL;
    size_t n = 0;
    BUILD(false, 2, b, n);
    game_counted(G_CRW, 1, CHARACTER_SIZE, R_CRW, 0, 0);
    ASSERT_TRUE(game_write());
    BUILD(false, 2, b, n);
    ASSERT_EQ(1, le_i16(b));
    EXPECT_TRUE(all_zero(b + 2, CHARACTER_SIZE));
    BUILD(false, 2, b, n);
    game_set(G_CRW, xmalloc(1), 0);
    ASSERT_TRUE(game_write());
    BUILD(false, 2, b, n);
    EXPECT_EQ(0, le_i16(b));
}

// [DR-1.0.1 #135]
// BLD-10: a CAPLOG.LOG of 01020304h bytes (16,909,060), so that the .SFI grows past its first
// capacity many times and every byte of the log's length word differs: the parts before it F's,
// the length word 04 03 02 01 (GSF.md ".SFI layout": a little-endian dword), then every log byte.
// The case's folder goes at its end.
UTEST(codec, BLD_10_long_log)
{
    const size_t long_log = 0x01020304u;
    CASE_BEGIN("BLD_10");
    game_full();
    uint8_t *log = xmalloc(long_log);
    for (size_t j = 0; j < long_log; j++) {
        log[j] = synth(R_LOG + (int)(j / 500), j % 500);
    }
    game_set(G_LOG, log, long_log);
    ASSERT_TRUE(game_write());
    uint32_t size = 0xDEADBEEFu;
    uint8_t *b = persist_sfi_build(false, 2, &size);
    ASSERT_TRUE(b != NULL);
    adopt(b);
    ASSERT_EQ(N(F_CAPLOG + 4 + long_log), N(size));
    // The model of F without its log: the parts before the length word.
    game[G_LOG].present = false;
    size_t mn = 0;
    uint8_t *m = model_build(false, 2, &mn);
    ASSERT_EQ(N(F_CAPLOG + 4), N(mn));
    EXPECT_TRUE(same("BLD_10 parts", b, m, F_CAPLOG));
    EXPECT_EQ(0x04, b[F_CAPLOG]);
    EXPECT_EQ(0x03, b[F_CAPLOG + 1]);
    EXPECT_EQ(0x02, b[F_CAPLOG + 2]);
    EXPECT_EQ(0x01, b[F_CAPLOG + 3]);
    EXPECT_TRUE(same("BLD_10 log", b + F_CAPLOG + 4, log, long_log));
    allocs_release();
    EXPECT_TRUE(host_remove_tree(fx.root));
}

// ======================================================================== persist_save_read

// RD-1: a synthetic save read whole: the World, the party, the .SFI and its parts. [DR-1.0.1 #184]
// The owners are the file's O.
UTEST(codec, RD_1_read)
{
    CASE_BEGIN("RD_1");
    Spec s = spec_f();
    uint8_t *sfi = NULL;
    size_t sn = 0;
    ASSERT_TRUE(load_spec(&s, &sfi, &sn));
    ASSERT_EQ(N(F_SIZE), N(sn));
    // The synthetic .SFI is the model's build of F.
    game_full();
    size_t mn = 0;
    uint8_t *m = model_build(false, 2, &mn);
    ASSERT_EQ(N(sn), N(mn));
    EXPECT_TRUE(same("sfi_make", sfi, m, sn));
    EXPECT_TRUE(world_is(gsf_make(WORLD_GSF_SIZE)));
    WorldOwners o = owners_o();
    EXPECT_EQ(N(o.building[5][9]), N(load.world.owners.building[5][9]));
    EXPECT_EQ(N(o.port[0]), N(load.world.owners.port[0]));
    // [DR-1.0.1 #173] CP_173 §4: ECHP's first and last entries E's, not the caller's.
    EXPECT_EQ(N(0x5100 + 120), N(load.world.enemy_crew_hp[120]));
    EXPECT_EQ(N(0x5100 + 143), N(load.world.enemy_crew_hp[143]));
    EXPECT_NE(N(cur.enemy_crew_hp[143]), N(load.world.enemy_crew_hp[143]));
    EXPECT_NE(N(0x7E7E), N(load.world.enemy_crew_hp[119]));
    EXPECT_TRUE(party_is(pty_make(PARTY_SIZE, 2)));
    ASSERT_TRUE(load.sfi != NULL);
    EXPECT_EQ(N(sn), N(load.sfi_size));
    EXPECT_TRUE(same("sfi", load.sfi, sfi, sn));
    PersistSfiParts want = spec_parts(&s);
    EXPECT_TRUE(parts_equal(&load.parts, &want));
    EXPECT_EQ(N(F_CAPLOG), N(load.parts.caplog));
    EXPECT_EQ(N(F_LOG), N(load.parts.caplog_size));
    EXPECT_TRUE(cur_unchanged());
    persist_load_free(&load);
}

// RD-2: persist_load_free empties the load; a second call, and a call on a failed load, do
// nothing.
UTEST(codec, RD_2_free)
{
    CASE_BEGIN("RD_2");
    Spec s = spec_f();
    uint8_t *sfi = NULL;
    size_t sn = 0;
    ASSERT_TRUE(load_spec(&s, &sfi, &sn));
    ASSERT_TRUE(load.sfi != NULL);
    persist_load_free(&load);
    EXPECT_TRUE(load.sfi == NULL);
    EXPECT_EQ(0, N(load.sfi_size));
    persist_load_free(&load);
    EXPECT_TRUE(load.sfi == NULL);
    ASSERT_FALSE(read_save("NONE"));
    persist_load_free(&load);
    EXPECT_TRUE(all_zero(&load, sizeof load));
}

// RD-3: [DR-1.0.1 #184] no file, a 59-byte file, a changed CRC, and the names that refuse ("", the
// base-less C:\SPELLJAM\.gsf with a _save.sav there, A.B.gsf with an A.B_save.sav there): false,
// *out all zero, the caller's World unchanged.
static bool rd3_refused(const char *name)
{
    memset(&load, 0x5A, sizeof load);
    bool r = persist_save_read(name, &cur, &load);
    bool ok = !r && all_zero(&load, sizeof load) && cur_unchanged();
    if (!ok) {
        fprintf(stderr, "RD-3 %s: %s\n", name, r ? "true" : "out or World touched");
    }
    return ok;
}

UTEST(codec, RD_3_missing)
{
    CASE_BEGIN("RD_3");
    Spec s = spec_f();
    size_t sn = 0;
    uint8_t *sfi = sfi_make(&s, &sn);
    uint8_t *gsf = gsf_make(WORLD_GSF_SIZE);
    uint8_t *pty = pty_make(PARTY_SIZE, 2);
    EXPECT_TRUE(rd3_refused("C:\\SPELLJAM\\S1.GSF"));
    ASSERT_TRUE(put(fx.save, "S1_save.sav", gsf, 59));
    EXPECT_TRUE(rd3_refused("C:\\SPELLJAM\\S1.GSF"));
    ASSERT_TRUE(save_put(gsf, WORLD_GSF_SIZE, pty, PARTY_SIZE, sfi, sn));
    size_t n = 0;
    uint8_t *f = adopt(load_file(fx.save, "S1_save.sav", &n));
    ASSERT_TRUE(f != NULL);
    ASSERT_GT(N(n), 60);
    f[n - 1] ^= 0x01u;
    ASSERT_TRUE(put(fx.save, "S1_save.sav", f, n));
    EXPECT_TRUE(rd3_refused("C:\\SPELLJAM\\S1.GSF"));
    f[n - 1] ^= 0x01u;
    ASSERT_TRUE(put(fx.save, "_save.sav", f, n));
    ASSERT_TRUE(put(fx.save, "A.B_save.sav", f, n));
    EXPECT_TRUE(rd3_refused(""));
    EXPECT_TRUE(rd3_refused("C:\\SPELLJAM\\.gsf"));
    EXPECT_TRUE(rd3_refused("A.B.gsf"));
    // The same bytes under the save's own name read.
    ASSERT_TRUE(put(fx.save, "S1_save.sav", f, n));
    EXPECT_TRUE(read_save("S1"));
    persist_load_free(&load);
}

// RD-4: a .GSF of 13,328, 13,329 and 13,330 bytes: false, true, true with the first 13,329's.
UTEST(codec, RD_4_gsf_size)
{
    const size_t sizes[3] = {WORLD_GSF_SIZE - 1, WORLD_GSF_SIZE, WORLD_GSF_SIZE + 1};
    for (int k = 0; k < 3; k++) {
        char name[32];
        snprintf(name, sizeof name, "RD_4_%d", k);
        CASE_BEGIN(name);
        Spec s = spec_f();
        size_t sn = 0;
        uint8_t *sfi = sfi_make(&s, &sn);
        uint8_t *gsf = gsf_make(sizes[k]);
        ASSERT_TRUE(save_put(gsf, sizes[k], pty_make(PARTY_SIZE, 2), PARTY_SIZE, sfi, sn));
        memset(&load, 0x5A, sizeof load);
        bool ok = read_save("S1");
        EXPECT_EQ(k > 0, ok);
        if (ok) {
            EXPECT_TRUE(world_is(gsf));
            persist_load_free(&load);
        } else {
            EXPECT_TRUE(all_zero(&load, sizeof load));
        }
    }
}

// RD-5: a .PTY of 5,289, 5,290 and 5,291 bytes: false, true, true.
UTEST(codec, RD_5_pty_size)
{
    const size_t sizes[3] = {PARTY_SIZE - 1, PARTY_SIZE, PARTY_SIZE + 1};
    for (int k = 0; k < 3; k++) {
        char name[32];
        snprintf(name, sizeof name, "RD_5_%d", k);
        CASE_BEGIN(name);
        Spec s = spec_f();
        size_t sn = 0;
        uint8_t *sfi = sfi_make(&s, &sn);
        uint8_t *pty = pty_make(sizes[k], 2);
        ASSERT_TRUE(save_put(gsf_make(WORLD_GSF_SIZE), WORLD_GSF_SIZE, pty, sizes[k], sfi, sn));
        memset(&load, 0x5A, sizeof load);
        bool ok = read_save("S1");
        EXPECT_EQ(k > 0, ok);
        if (ok) {
            EXPECT_TRUE(party_is(pty));
            persist_load_free(&load);
        } else {
            EXPECT_TRUE(all_zero(&load, sizeof load));
        }
    }
}

// RD-6: the .SFI cut one byte inside each of its 11 spans: false; the whole file true.
UTEST(codec, RD_6_sfi_cut)
{
    CASE_BEGIN("RD_6");
    Spec s = spec_f();
    size_t sn = 0;
    uint8_t *sfi = sfi_make(&s, &sn);
    ASSERT_EQ(N(F_SIZE), N(sn));
    uint8_t *gsf = gsf_make(WORLD_GSF_SIZE);
    uint8_t *pty = pty_make(PARTY_SIZE, 2);
    const size_t ends[11] = {2,        F_OPCREW, F_OPCREW + 2, F_CARGO,      F_CARGO + 2, F_ITEMS,
                             F_BLOCKS, F_PORTS,  F_CAPLOG,     F_CAPLOG + 4, F_SIZE};
    for (int k = 0; k < 11; k++) {
        ASSERT_TRUE(save_put(gsf, WORLD_GSF_SIZE, pty, PARTY_SIZE, sfi, ends[k] - 1));
        memset(&load, 0x5A, sizeof load);
        EXPECT_FALSE(read_save("S1"));
        EXPECT_TRUE(all_zero(&load, sizeof load));
    }
    ASSERT_TRUE(save_put(gsf, WORLD_GSF_SIZE, pty, PARTY_SIZE, sfi, sn));
    EXPECT_TRUE(read_save("S1"));
    persist_load_free(&load);
}

// RD-7: a count of -1, 0, 1 in each counted part: true, no record, none, one; the next part's
// offset 2, 2, 2 + the record's size after it.
UTEST(codec, RD_7_counts)
{
    const int16_t counts[3] = {-1, 0, 1};
    for (int k = 0; k < 3; k++) {
        for (int c = 0; c < 3; c++) {
            char name[32];
            snprintf(name, sizeof name, "RD_7_%d_%d", k, c);
            CASE_BEGIN(name);
            Spec s = spec_f();
            s.count[k] = counts[c];
            uint8_t *sfi = NULL;
            size_t sn = 0;
            ASSERT_TRUE(load_spec(&s, &sfi, &sn));
            PersistSfiParts want = spec_parts(&s);
            EXPECT_TRUE(parts_equal(&load.parts, &want));
            const uint32_t offs[4] = {load.parts.crew, load.parts.opcrew, load.parts.cargo,
                                      load.parts.party_items};
            EXPECT_EQ(N(2 + nonneg(counts[c]) * spec_size[k]), N(offs[k + 1] - offs[k]));
            persist_load_free(&load);
        }
    }
}

// RD-8: sailor count -1, 0, 2 with 0, 0, 2 blocks: true; 2 with one block: false.
UTEST(codec, RD_8_sailors)
{
    const int16_t sailors[4] = {-1, 0, 2, 2};
    const size_t blocks[4] = {0, 0, 2, 1};
    for (int k = 0; k < 4; k++) {
        char name[32];
        snprintf(name, sizeof name, "RD_8_%d", k);
        CASE_BEGIN(name);
        Spec s = spec_f();
        s.sailors = sailors[k];
        s.blocks = blocks[k];
        uint8_t *sfi = NULL;
        size_t sn = 0;
        bool ok = load_spec(&s, &sfi, &sn);
        EXPECT_EQ(k < 3, ok);
        if (ok) {
            PersistSfiParts want = spec_parts(&s);
            EXPECT_TRUE(parts_equal(&load.parts, &want));
            persist_load_free(&load);
        } else {
            EXPECT_TRUE(all_zero(&load, sizeof load));
        }
    }
}

// RD-9: the log's length L against the bytes after it: short fails; otherwise the bytes up to
// the next multiple of 500, or the end.
UTEST(codec, RD_9_log)
{
    const struct {
        uint32_t length;
        size_t log_n;
        bool ok;
        uint32_t size;
    } rows[] = {{35, 34, false, 0},      {35, 35, true, 35},     {0, 3, true, 0},
                {500, 500, true, 500},   {500, 600, true, 500},  {501, 600, true, 600},
                {501, 1000, true, 1000}, {501, 1001, true, 1000}};
    for (size_t k = 0; k < COUNT(rows); k++) {
        char name[32];
        snprintf(name, sizeof name, "RD_9_%zu", k);
        CASE_BEGIN(name);
        Spec s = spec_f();
        s.length = rows[k].length;
        s.log_n = rows[k].log_n;
        uint8_t *sfi = NULL;
        size_t sn = 0;
        bool ok = load_spec(&s, &sfi, &sn);
        EXPECT_EQ(rows[k].ok, ok);
        if (ok) {
            EXPECT_EQ(N(rows[k].size), N(load.parts.caplog_size));
            EXPECT_EQ(N(sn), N(load.sfi_size));
            persist_load_free(&load);
        }
    }
}

// RD-10: a .SFI of 65,535 and 65,536 bytes read whole.
UTEST(codec, RD_10_long_sfi)
{
    const size_t sizes[2] = {65535, 65536};
    for (int k = 0; k < 2; k++) {
        char name[32];
        snprintf(name, sizeof name, "RD_10_%d", k);
        CASE_BEGIN(name);
        Spec s = spec_f();
        s.length = (uint32_t)(sizes[k] - (F_CAPLOG + 4));
        s.log_n = s.length;
        uint8_t *sfi = NULL;
        size_t sn = 0;
        ASSERT_TRUE(load_spec(&s, &sfi, &sn));
        ASSERT_EQ(N(sizes[k]), N(sn));
        EXPECT_EQ(N(sn), N(load.sfi_size));
        EXPECT_TRUE(same("sfi", load.sfi, sfi, sn));
        EXPECT_EQ(N(s.length), N(load.parts.caplog_size));
        persist_load_free(&load);
    }
}

// RD-11: [DR-1.0.1 #184] save files of exactly 65,535 and 65,536 bytes (the log's length chosen)
// read whole, the 16-bit read loop's two sides.
UTEST(codec, RD_11_long_file)
{
    const size_t sizes[2] = {65535, 65536};
    const size_t frame = 72 + WORLD_GSF_SIZE + PARTY_SIZE + 132 + 48; // [DR-1.0.1 #173]
    for (int k = 0; k < 2; k++) {
        char name[32];
        snprintf(name, sizeof name, "RD_11_%d", k);
        CASE_BEGIN(name);
        Spec s = spec_f();
        ASSERT_GT(N(sizes[k] - frame), N(F_CAPLOG + 4));
        s.length = (uint32_t)(sizes[k] - frame - (F_CAPLOG + 4));
        s.log_n = s.length;
        uint8_t *sfi = NULL;
        size_t sn = 0;
        ASSERT_TRUE(load_spec(&s, &sfi, &sn));
        size_t fn = 0;
        uint8_t *f = adopt(load_file(fx.save, "S1_save.sav", &fn));
        ASSERT_TRUE(f != NULL);
        EXPECT_EQ(N(sizes[k]), N(fn));
        EXPECT_EQ(N(sn), N(load.sfi_size));
        EXPECT_TRUE(same("sfi", load.sfi, sfi, sn));
        EXPECT_TRUE(world_is(gsf_make(WORLD_GSF_SIZE)));
        persist_load_free(&load);
    }
}

// ======================================================================== persist_sfi_split

// SPL-1: F's save split over shorter junk: every file its part, OPCREW.CRW written.
UTEST(codec, SPL_1_split)
{
    CASE_BEGIN("SPL_1");
    ASSERT_TRUE(junk_current(7));
    Spec s = spec_f();
    uint8_t *sfi = NULL;
    size_t sn = 0;
    ASSERT_TRUE(load_spec(&s, &sfi, &sn));
    memset(g_sprintf_buf, 'Z', sizeof g_sprintf_buf - 1);
    g_sprintf_buf[sizeof g_sprintf_buf - 1] = '\0';
    persist_sfi_split(&load, false);
    PersistSfiParts want = spec_parts(&s);
    EXPECT_TRUE(split_files_are(sfi, &want));
    size_t n = 0;
    uint8_t *op = adopt(load_file(fx.current, "OPCREW.CRW", &n));
    ASSERT_EQ(N(2 + 2 * CHARACTER_SIZE), N(n));
    EXPECT_EQ(2, le_i16(op));
    EXPECT_TRUE(rec_at(op, 2 + CHARACTER_SIZE, R_OPCREW + 1, CHARACTER_SIZE));
    EXPECT_STREQ("port70.rol", g_sprintf_buf);
    EXPECT_EQ('Z', g_sprintf_buf[11]);
    persist_load_free(&load);
}

// SPL-2: counts -1 in crew and cargo: DEFAULT.CRW and DEFAULT.CRG hold their word alone.
UTEST(codec, SPL_2_negative_counts)
{
    CASE_BEGIN("SPL_2");
    ASSERT_TRUE(junk_current(7));
    Spec s = spec_f();
    s.count[0] = -1;
    s.count[2] = -1;
    uint8_t *sfi = NULL;
    size_t sn = 0;
    ASSERT_TRUE(load_spec(&s, &sfi, &sn));
    persist_sfi_split(&load, false);
    const uint8_t ff[2] = {0xFF, 0xFF};
    EXPECT_TRUE(file_is("DEFAULT.CRW", ff, 2));
    EXPECT_TRUE(file_is("DEFAULT.CRG", ff, 2));
    PersistSfiParts want = spec_parts(&s);
    EXPECT_TRUE(split_files_are(sfi, &want));
    persist_load_free(&load);
}

// SPL-3: opcrew count -1: FF FF; 0: the old file kept, a missing one still missing; 1: its word
// and record.
UTEST(codec, SPL_3_opcrew)
{
    const int16_t counts[4] = {-1, 0, 0, 1};
    for (int k = 0; k < 4; k++) {
        char name[32];
        snprintf(name, sizeof name, "SPL_3_%d", k);
        CASE_BEGIN(name);
        ASSERT_TRUE(junk_current(7));
        size_t old_n = 0;
        uint8_t *old = adopt(load_file(fx.current, "OPCREW.CRW", &old_n));
        ASSERT_GT(N(old_n), 0);
        if (k == 2) {
            char path[PATH_LEN];
            join(path, fx.current, "OPCREW.CRW");
            ASSERT_TRUE(host_remove(path));
        }
        Spec s = spec_f();
        s.count[1] = counts[k];
        uint8_t *sfi = NULL;
        size_t sn = 0;
        ASSERT_TRUE(load_spec(&s, &sfi, &sn));
        persist_sfi_split(&load, false);
        PersistSfiParts want = spec_parts(&s);
        EXPECT_TRUE(split_files_are(sfi, &want));
        if (k == 0) {
            const uint8_t ff[2] = {0xFF, 0xFF};
            EXPECT_TRUE(file_is("OPCREW.CRW", ff, 2));
        } else if (k == 1) {
            EXPECT_TRUE(file_is("OPCREW.CRW", old, old_n));
        } else if (k == 2) {
            EXPECT_TRUE(absent(fx.current, "OPCREW.CRW"));
        } else {
            size_t n = 0;
            uint8_t *op = adopt(load_file(fx.current, "OPCREW.CRW", &n));
            ASSERT_EQ(N(2 + CHARACTER_SIZE), N(n));
            EXPECT_EQ(1, le_i16(op));
            EXPECT_TRUE(rec_at(op, 2, R_OPCREW, CHARACTER_SIZE));
        }
        persist_load_free(&load);
    }
}

// SPL-4: sailor count 0 empties CREW.PIM; 2 writes two blocks.
UTEST(codec, SPL_4_sailors)
{
    const int16_t sailors[2] = {0, 2};
    for (int k = 0; k < 2; k++) {
        char name[32];
        snprintf(name, sizeof name, "SPL_4_%d", k);
        CASE_BEGIN(name);
        ASSERT_TRUE(junk_current(7));
        Spec s = spec_f();
        s.sailors = sailors[k];
        s.blocks = nonneg(sailors[k]);
        uint8_t *sfi = NULL;
        size_t sn = 0;
        ASSERT_TRUE(load_spec(&s, &sfi, &sn));
        persist_sfi_split(&load, false);
        PersistSfiParts want = spec_parts(&s);
        EXPECT_TRUE(split_files_are(sfi, &want));
        size_t n = 0;
        uint8_t *pim = adopt(load_file(fx.current, "CREW.PIM", &n));
        EXPECT_EQ(N(s.blocks * BLOCK), N(n));
        if (k == 1) {
            EXPECT_TRUE(rec_at(pim, 2 * BLOCK - ITEM_SIZE, R_BLOCK + 31, ITEM_SIZE));
        }
        persist_load_free(&load);
    }
}

// SPL-5: caplog_size 0, 35 and 1,000: an old 35-byte CAPLOG.LOG becomes 0 bytes; 35; the 1,000
// bytes after the length word.
UTEST(codec, SPL_5_log)
{
    const struct {
        uint32_t length;
        size_t log_n;
        size_t size;
    } rows[3] = {{0, 0, 0}, {35, 35, 35}, {501, 1000, 1000}};
    for (int k = 0; k < 3; k++) {
        char name[32];
        snprintf(name, sizeof name, "SPL_5_%d", k);
        CASE_BEGIN(name);
        ASSERT_TRUE(junk_current(7));
        uint8_t *old = xmalloc(35);
        fill(old, R_JUNK, 1, 35);
        ASSERT_TRUE(put(fx.current, "CAPLOG.LOG", old, 35));
        Spec s = spec_f();
        s.length = rows[k].length;
        s.log_n = rows[k].log_n;
        uint8_t *sfi = NULL;
        size_t sn = 0;
        ASSERT_TRUE(load_spec(&s, &sfi, &sn));
        persist_sfi_split(&load, false);
        EXPECT_TRUE(file_is("CAPLOG.LOG", sfi + F_CAPLOG + 4, rows[k].size));
        persist_load_free(&load);
    }
}

// SPL-6: every file longer before the split holds only its part after it.
UTEST(codec, SPL_6_longer_old_files)
{
    CASE_BEGIN("SPL_6");
    ASSERT_TRUE(junk_current(70000));
    Spec s = spec_f();
    uint8_t *sfi = NULL;
    size_t sn = 0;
    ASSERT_TRUE(load_spec(&s, &sfi, &sn));
    persist_sfi_split(&load, false);
    PersistSfiParts want = spec_parts(&s);
    EXPECT_TRUE(split_files_are(sfi, &want));
    persist_load_free(&load);
}

// SPL-7: files past FFFFh bytes written whole: CAPLOG.LOG of 65,535 and 65,536 bytes, CREW.PIM of
// 31 sailors (67,456 bytes).
UTEST(codec, SPL_7_long_files)
{
    const uint32_t lengths[2] = {65535, 65536};
    for (int k = 0; k < 2; k++) {
        char name[32];
        snprintf(name, sizeof name, "SPL_7_%d", k);
        CASE_BEGIN(name);
        Spec s = spec_f();
        s.length = lengths[k];
        s.log_n = lengths[k];
        s.sailors = 31;
        s.blocks = 31;
        uint8_t *sfi = NULL;
        size_t sn = 0;
        ASSERT_TRUE(load_spec(&s, &sfi, &sn));
        persist_sfi_split(&load, false);
        PersistSfiParts want = spec_parts(&s);
        ASSERT_EQ(N(31 * BLOCK), N(want.ports - want.crew_items));
        ASSERT_EQ(67456, N(want.ports - want.crew_items));
        EXPECT_TRUE(split_files_are(sfi, &want));
        persist_load_free(&load);
    }
}

// [DR-1.0.1 #339] The snapshot's split (TA-1.0.1.11 §4.3, AD-6; CP_339 §4): the files it writes as
// for a save, DEFAULT.CRG, the six PORT<n>.ROL and CAPLOG.LOG, each its part of sfi.
static bool split_rest_are(const uint8_t *sfi, const PersistSfiParts *p)
{
    bool ok = file_is("DEFAULT.CRG", sfi + p->cargo, p->party_items - p->cargo);
    for (int i = 0; i < PORTS; i++) {
        ok =
            file_is(g_file_names[G_ROL + i], sfi + p->ports + (size_t)i * ROL_SIZE, ROL_SIZE) && ok;
    }
    return file_is("CAPLOG.LOG", sfi + p->caplog + 4, p->caplog_size) && ok;
}

// [DR-1.0.1 #339] The three files the snapshot keeps and OPCREW.CRW, as junk_current(7) made them
// (n 7 + the file's index), read back before the split: the marked bytes.
enum { SNAP_KEPT = 4 };
static const int snap_kept[SNAP_KEPT] = {G_CRW, G_PIM, G_CREW_PIM, G_OPCREW};

typedef struct SnapMarks {
    uint8_t *b[SNAP_KEPT];
    size_t n[SNAP_KEPT];
} SnapMarks;

static bool snap_marks_read(SnapMarks *m)
{
    for (int k = 0; k < SNAP_KEPT; k++) {
        m->b[k] = adopt(load_file(fx.current, g_file_names[snap_kept[k]], &m->n[k]));
        if (m->b[k] == NULL || m->n[k] != 7 + (size_t)snap_kept[k]) {
            fprintf(stderr, "%s: not the marked bytes\n", g_file_names[snap_kept[k]]);
            return false;
        }
    }
    return true;
}

// [DR-1.0.1 #339] SPL-8 (AD-6): snapshot true, opcrew count 0, over junk: DEFAULT.CRW, DEFAULT.PIM
// and CREW.PIM keep their marked bytes, OPCREW.CRW too; DEFAULT.CRG, the six .ROL (the 6th among
// them) and CAPLOG.LOG are their parts, as SPL-1's. Case 1: CREW.PIM absent stays absent.
UTEST(codec, SPL_8_snapshot_keeps)
{
    for (int k = 0; k < 2; k++) {
        char name[32];
        snprintf(name, sizeof name, "SPL_8_%d", k);
        CASE_BEGIN(name);
        ASSERT_TRUE(junk_current(7));
        SnapMarks m;
        ASSERT_TRUE(snap_marks_read(&m));
        if (k == 1) {
            char path[PATH_LEN];
            join(path, fx.current, "CREW.PIM");
            ASSERT_TRUE(host_remove(path));
        }
        Spec s = spec_f();
        s.count[1] = 0;
        uint8_t *sfi = NULL;
        size_t sn = 0;
        ASSERT_TRUE(load_spec(&s, &sfi, &sn));
        ASSERT_EQ(0, load.parts.opcrew_count);
        persist_sfi_split(&load, true);
        PersistSfiParts want = spec_parts(&s);
        EXPECT_TRUE(split_rest_are(sfi, &want));
        EXPECT_TRUE(file_is("DEFAULT.CRW", m.b[0], m.n[0]));
        EXPECT_TRUE(file_is("DEFAULT.PIM", m.b[1], m.n[1]));
        if (k == 0) {
            EXPECT_TRUE(file_is("CREW.PIM", m.b[2], m.n[2]));
        } else {
            EXPECT_TRUE(absent(fx.current, "CREW.PIM"));
        }
        EXPECT_TRUE(file_is("OPCREW.CRW", m.b[3], m.n[3]));
        persist_load_free(&load);
    }
}

// [DR-1.0.1 #339] SPL-9 (AD-6): snapshot true with opcrew count 1 writes OPCREW.CRW (its word and
// record); the three still keep their marked bytes.
UTEST(codec, SPL_9_snapshot_opcrew)
{
    CASE_BEGIN("SPL_9");
    ASSERT_TRUE(junk_current(7));
    SnapMarks m;
    ASSERT_TRUE(snap_marks_read(&m));
    Spec s = spec_f();
    s.count[1] = 1;
    uint8_t *sfi = NULL;
    size_t sn = 0;
    ASSERT_TRUE(load_spec(&s, &sfi, &sn));
    persist_sfi_split(&load, true);
    size_t n = 0;
    uint8_t *op = adopt(load_file(fx.current, "OPCREW.CRW", &n));
    ASSERT_EQ(N(2 + CHARACTER_SIZE), N(n));
    EXPECT_EQ(1, le_i16(op));
    EXPECT_TRUE(rec_at(op, 2, R_OPCREW, CHARACTER_SIZE));
    EXPECT_TRUE(file_is("DEFAULT.CRW", m.b[0], m.n[0]));
    EXPECT_TRUE(file_is("DEFAULT.PIM", m.b[1], m.n[1]));
    EXPECT_TRUE(file_is("CREW.PIM", m.b[2], m.n[2]));
    PersistSfiParts want = spec_parts(&s);
    EXPECT_TRUE(split_rest_are(sfi, &want));
    persist_load_free(&load);
}

// [DR-1.0.1 #339] SPL-10: SPL-8's fixture with snapshot false: the three overwritten by their
// parts, every file as SPL-1's; OPCREW.CRW's marked bytes kept (count 0).
UTEST(codec, SPL_10_save_overwrites)
{
    CASE_BEGIN("SPL_10");
    ASSERT_TRUE(junk_current(7));
    SnapMarks m;
    ASSERT_TRUE(snap_marks_read(&m));
    Spec s = spec_f();
    s.count[1] = 0;
    uint8_t *sfi = NULL;
    size_t sn = 0;
    ASSERT_TRUE(load_spec(&s, &sfi, &sn));
    persist_sfi_split(&load, false);
    PersistSfiParts want = spec_parts(&s);
    EXPECT_TRUE(split_files_are(sfi, &want));
    EXPECT_TRUE(file_is("OPCREW.CRW", m.b[3], m.n[3]));
    persist_load_free(&load);
}

// ======================================================================== the oracles

#define TRACES_NEEDED(sub)                                                                         \
    do {                                                                                           \
        if (!folder_exists(TRACES "/" sub)) {                                                      \
            UTEST_SKIP("SJ_decomp's " sub " is missing: the oracle cases need the original's "     \
                       "runs (gitignored scratch of SJ_decomp)");                                  \
        }                                                                                          \
    } while (0)

// ORC-1: the build over each traces/p411 folder's state files gives that folder's .SFI.
UTEST(codec, ORC_1_build_p411)
{
    TRACES_NEEDED("p411");
    const struct {
        int n;
        const char *folder;
    } runs[] = {{1, "s1"}, {2, "s2"}, {3, "s3"},          {4, "s4"},
                {5, "s5"}, {6, "s6"}, {7, "s7_loaded_s3"}};
    for (size_t k = 0; k < COUNT(runs); k++) {
        char name[32];
        char dir[PATH_LEN];
        snprintf(name, sizeof name, "ORC_1_%d", runs[k].n);
        snprintf(dir, sizeof dir, TRACES "/p411/%s", runs[k].folder);
        CASE_BEGIN(name);
        for (int i = 0; i < G_FILES; i++) {
            ASSERT_TRUE(copy_in(dir, g_file_names[i], fx.current, i == G_OPCREW || i == G_LOG));
        }
        char file[32];
        size_t pn = 0;
        size_t sn = 0;
        snprintf(file, sizeof file, "S%d.PTY", runs[k].n);
        uint8_t *pty = adopt(load_file(dir, file, &pn));
        snprintf(file, sizeof file, "S%d.SFI", runs[k].n);
        uint8_t *want = adopt(load_file(dir, file, &sn));
        ASSERT_EQ(N(PARTY_SIZE), N(pn));
        ASSERT_GT(N(sn), 0);
        int16_t sailors = (int16_t)le_i16(pty + 0x10);
        uint32_t size = 0;
        uint8_t *b = persist_sfi_build(false, sailors, &size);
        ASSERT_TRUE(b != NULL);
        adopt(b);
        EXPECT_EQ(N(sn), N(size));
        EXPECT_TRUE(size == sn && same(file, b, want, sn));
        EXPECT_TRUE(sn == 103301u || sn == 103336u);
    }
}

// ORC-2: every sandbox save S1-S7 read: its files re-encoded, its parts the inventory's; S3's far
// pointers kept as read (AD-9).
UTEST(codec, ORC_2_read_sandbox)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the sandbox's saves are missing");
    }
    for (int i = 1; i <= 7; i++) {
        char name[32];
        char base[8];
        snprintf(name, sizeof name, "ORC_2_%d", i);
        snprintf(base, sizeof base, "S%d", i);
        CASE_BEGIN(name);
        EXPECT_TRUE(oracle_read(game_dir(), base, i == 5 || i == 6 ? 35u : 0u));
        if (i == 3) {
            EXPECT_EQ(N(0x36E28B43u), N(load.world.game.ship.party));
            EXPECT_EQ(N(0x68A003D6u), N(load.world.game.ship.weapons));
        }
        persist_load_free(&load);
    }
}

// ORC-3: the six P7 saves read as ORC-2's.
UTEST(codec, ORC_3_read_p704)
{
    TRACES_NEEDED("p704");
    const struct {
        const char *folder;
        const char *base;
        uint32_t caplog_size;
    } saves[] = {{"p704_buy", "P704BA", 0},    {"p704_buy", "P704BB", 35},
                 {"p704_crew", "P704CA", 0},   {"p704_crew", "P704CB", 0},
                 {"p704_travel", "P704TA", 0}, {"p704_travel", "P704TB", 0}};
    for (size_t k = 0; k < COUNT(saves); k++) {
        char name[32];
        char dir[PATH_LEN];
        snprintf(name, sizeof name, "ORC_3_%s", saves[k].base);
        snprintf(dir, sizeof dir, TRACES "/p704/%s/after", saves[k].folder);
        CASE_BEGIN(name);
        EXPECT_TRUE(oracle_read(dir, saves[k].base, saves[k].caplog_size));
        persist_load_free(&load);
    }
}

// ORC-4: the split of traces/p411/s3's save gives s7_loaded_s3's state files over junk; a
// sentinel OPCREW.CRW stays.
UTEST(codec, ORC_4_split_p411)
{
    TRACES_NEEDED("p411");
    CASE_BEGIN("ORC_4");
    ASSERT_TRUE(copy_save(TRACES "/p411/s3", "S3"));
    ASSERT_TRUE(junk_current(7));
    size_t sentinel_n = 0;
    uint8_t *sentinel = adopt(load_file(fx.current, "OPCREW.CRW", &sentinel_n));
    ASSERT_GT(N(sentinel_n), 0);
    ASSERT_TRUE(read_save("S3"));
    EXPECT_EQ(0, load.parts.opcrew_count);
    persist_sfi_split(&load, false);
    for (int i = 0; i < G_FILES; i++) {
        if (i == G_OPCREW) {
            EXPECT_TRUE(file_is("OPCREW.CRW", sentinel, sentinel_n));
            continue;
        }
        size_t n = 0;
        uint8_t *want = adopt(load_file(TRACES "/p411/s7_loaded_s3", g_file_names[i], &n));
        ASSERT_TRUE(want != NULL);
        EXPECT_TRUE(file_is(g_file_names[i], want, n));
        if (i == G_LOG) {
            EXPECT_EQ(0, N(n));
        } else {
            EXPECT_GT(N(n), 0);
        }
    }
    persist_load_free(&load);
}

// ------------------------------------------------------------------------ exit paths (CTest)

#ifdef PERSIST_CODEC_EXITS

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the exit did not come; 98 a broken fixture.
#define EXIT_CASE_BEGIN(name)                                                                      \
    do {                                                                                           \
        (void)utest_result;                                                                        \
        if (!setup(name)) {                                                                        \
            exit(98);                                                                              \
        }                                                                                          \
    } while (0)

// persist_sfi_build over F without the file missing.
static void exit_build(int missing, int16_t sailors)
{
    game_full();
    game[missing].present = false;
    if (!game_write()) {
        exit(98);
    }
    uint32_t n = 0;
    persist_sfi_build(false, sailors, &n);
}

// persist_sfi_split of F's save (opcrew count) with a folder at the current game's file name.
static void exit_split(const char *name, int16_t opcrew)
{
    Spec s = spec_f();
    s.count[1] = opcrew;
    uint8_t *sfi = NULL;
    size_t sn = 0;
    char path[PATH_LEN];
    join(path, fx.current, name);
    if (!load_spec(&s, &sfi, &sn) || !host_make_dirs(path)) {
        exit(98);
    }
    persist_sfi_split(&load, false);
}

UTEST(codec_exit, X_1_build_crw_missing)
{
    EXIT_CASE_BEGIN("X_1");
    exit_build(G_CRW, 2);
    exit(99);
}

UTEST(codec_exit, X_2_build_crg_missing)
{
    EXIT_CASE_BEGIN("X_2");
    exit_build(G_CRG, 2);
    exit(99);
}

UTEST(codec_exit, X_3_build_pim_missing)
{
    EXIT_CASE_BEGIN("X_3");
    exit_build(G_PIM, 2);
    exit(99);
}

UTEST(codec_exit, X_4_build_crew_pim_missing)
{
    EXIT_CASE_BEGIN("X_4");
    exit_build(G_CREW_PIM, 0);
    exit(99);
}

UTEST(codec_exit, X_5_build_port70_missing)
{
    EXIT_CASE_BEGIN("X_5");
    exit_build(G_ROL + 5, 2);
    exit(99);
}

UTEST(codec_exit, X_6_split_crw)
{
    EXIT_CASE_BEGIN("X_6");
    exit_split("DEFAULT.CRW", 2);
    exit(99);
}

UTEST(codec_exit, X_7_split_opcrew)
{
    EXIT_CASE_BEGIN("X_7");
    exit_split("OPCREW.CRW", 1);
    exit(99);
}

UTEST(codec_exit, X_8_split_crg)
{
    EXIT_CASE_BEGIN("X_8");
    exit_split("DEFAULT.CRG", 2);
    exit(99);
}

UTEST(codec_exit, X_9_split_pim)
{
    EXIT_CASE_BEGIN("X_9");
    exit_split("DEFAULT.PIM", 2);
    exit(99);
}

UTEST(codec_exit, X_10_split_crew_pim)
{
    EXIT_CASE_BEGIN("X_10");
    exit_split("CREW.PIM", 2);
    exit(99);
}

UTEST(codec_exit, X_11_split_port70)
{
    EXIT_CASE_BEGIN("X_11");
    exit_split("PORT70.ROL", 2);
    exit(99);
}

UTEST(codec_exit, X_12_split_caplog)
{
    EXIT_CASE_BEGIN("X_12");
    exit_split("CAPLOG.LOG", 2);
    exit(99);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_persist_codec: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
