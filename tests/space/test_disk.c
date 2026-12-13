// [DR-1.0.1 #131] space.disk (TA-1.0.1.5 §4.5, §8, AD-2, AD-6, AD-8, AD-9, AD-10; GD-1.0.1 PD-13,
// PD-25, AC-28, RL-1, RL-18; coding plan CP_131 §4, D-9, D-10): game/space's save_game and
// load_game (SJ_decomp src/sf3/OVL01.c, docs/formats/GSF.md "Saving and loading",
// docs/game/sf3-disk.md "Saving", "Loading", "Quirks") and space_reset.
//
// Each case starts from the program image of every module the functions touch and builds
// SCRATCH/<case>: a save folder and a current game, handed to files_set_places, with no hand-off
// entry named. Synthetic bytes: byte j of source s is (59s + 7j + 3) mod 256, and (59s + 11j + 3)
// for the load save's sources (s >= LOAD), so every record differs from every other. The setting:
// g_world from a synthetic .GSF image (enemy_present, combat_state and travel_song 0 unless a case
// sets them) and g_party from a synthetic party (sailor_count 2), through game/world's codecs; a
// complete current game (DEFAULT.CRW, OPCREW.CRW and DEFAULT.CRG with counts 2, DEFAULT.PIM's 160
// items, CREW.PIM's two blocks, the six PORT<n>.ROL, a 35-byte CAPLOG.LOG); a 320 x 200 target
// filled with the pattern P, one identity font, no mouse. Every expected file is the test's own:
// the .GSF image with the combat copies at GSF.md's offsets, the party image, the .SFI as the
// current game's files concatenated in GSF.md's order, DEFAULT.NAM as the cut name and zeros, the
// caller's buffers by replaying the original's cut and strcat (and the 11-byte "port70.rol" of the
// .ROL names) on a copy: nothing expected is computed by sf3_disk.c or persist.
//
// Two time modes, by file order (CP_131 R-1): the real-time cases come first, the box cases (BX_*)
// last, since they switch the process to virtual time (one-way), whose observer logs each status
// box's coming and going with a copy of the screen and the case's probe. TA-1.0.1.5 §8's rule
// holds in the real-time cases: before a save every file its first step meets is renamed away and
// back, each rename tried up to ten times 100 ms apart, and a new file the undo removes is checked
// again likewise and expected left only when persist_test_refused counts that refusal. The BX
// cases save only to fresh names.
//
// Built a second time with SPACE_DISK_EXITS as test_space_disk_exits, whose disk_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #184] A save is DEFAULT.NAM and the one file NAME_save.sav (temp: the entry TEMP.GSF),
// TA-1.0.1.7 §4.3, §4.4 (coding plan CP_184 §4, D-12): a file a save wrote is read back with
// persist_file_sections, whose spans and owners are compared with the test's own expected bytes;
// the load save is the file persist_file_build makes from the test's three spans and the owners
// o_load.
//
// [DR-1.0.1 #173] The file's fifth section ECHP (TA-1.0.1.7 §4.3, §8; coding plan CP_173 §4,
// D-11): a written file's ECHP is compared with the expected enemy crew table's entries 120-143
// through a sentinel scratch table; g_world's are distinct after the set-up, the load file's are
// e_load's, and load_prepare sets g_world's to other words, which a failed load keeps.
//
// [DR-1.0.1 #226] load_game's enemy and combat branches (TA-1.0.1.8 §4.8, AD-17; coding plan
// CP_226 §4): the installation rows (EN, CB, TRC-2, and the exits X-1 and X-2) run on
// SJPORT_GAME_DIR's installation and skip without it (the exits print "SKIPPED:" and exit 0). Each
// is setup()'s case plus space.dialogs' engine set-up: the sandbox the installation, lib_init(3),
// the identity font, a target with an erase buffer filled with P, the crafted icons and, for the
// combat rows, sysmenu_load's panel chained to the travel buttons. The expected World is img_s1
// with the enemy the test's own model gives: SHIPS.SHI's and ITEMS.ITM's bytes from the sandbox by
// GSF.md's and TA-1.0.1.4 §4.3's rules, or the citadel's literals; the images are the sandbox's
// ART/<name>.MSH bytes. Nothing expected is computed by src/.
//
// [DR-1.0.1 #339] load_game's snapshot case (TA-1.0.1.11 §4.3, AD-6; GD-1.0.1 PD-7; coding plan
// CP_339 §4): LD-5's snapshot keeps the DEFAULT.CRW, DEFAULT.PIM and CREW.PIM written before the
// load; LD-8's save named TEMP in the save folder loads with the full split.
//
// [DR-1.0.1 #375] LD-1 of coding plan CP_375 §4 (TA-1.0.1.12 §4.10, §10 T-3.3): the call hook's
// record, set by start, holds every call Mel reports. load_game stops the music when the loaded
// travel song is the combat song (2) and only then (LD-4).

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// [DR-1.0.1 #375]
#include "audio/audio.h"
#include "audio/audio_test.h"
#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/world/world.h"
#include "host/host.h"
#include "persist/persist.h"
#include "persist/persist_test.h"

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
#define SCRATCH SJPORT_TEST_SCRATCH

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_LEN 1024
#define REL_LEN 64
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum {
    W = 320,
    H = 200,
    SCREEN = W * H,
    N_UPDATE = 50,
    B90_SIZE = 90, /* a dialog's buffer */
    TRIES = 10,
    TRY_NS = 100000000, /* 100 ms */
    LISTING_MAX = 32,

    ITEMS = 160,
    BLOCKS = 2,
    BLOCK = 16 * ITEM_SIZE,
    PORTS = 6,
    LOG_N = 35,
    GFILE_MAX = ITEMS * ITEM_SIZE,
    SFI_MAX = 40000,

    // The synthetic sources: the current game's records 1-205, the load save's from LOAD on.
    LOAD = 1000,
    R_CRW = 1,
    R_OPCREW = 3,
    R_CRG = 5,
    R_ITEM = 7,
    R_BLOCK = R_ITEM + ITEMS,
    R_ROL = R_BLOCK + 16 * BLOCKS,
    R_LOG = R_ROL + PORTS,
    R_GSF = 300,
    R_PTY = 400,
    R_OLD = 600,

    // GSF.md's offsets in the .GSF: the DGROUP image's bytes, the game block and its two SHIPs.
    GSF_TRAVEL_SONG = 0x2023,
    GSF_ENEMY_PRESENT = 0x202C,
    GSF_COMBAT_STATE = 0x2031,
    GSF_GAME = 0x203F,
    GSF_ENEMY_HULL = GSF_GAME + 0x0A,
    GSF_ENEMY_SPEED = GSF_GAME + 0x13A2,
    GSF_ENEMY_MANEUVER = GSF_GAME + 0x13A3,
    GSF_SHIP = GSF_GAME + 0x54,
    GSF_SHIP_PARTY = GSF_SHIP + 0x168,
    GSF_SHIP_WEAPONS = GSF_SHIP + 0x16C,
    GSF_ENEMY = GSF_GAME + 0x922,
    GSF_ENEMY_SHIP_HULL = GSF_ENEMY + 0xD2,
    GSF_ENEMY_SHIP_MANEUVER = GSF_ENEMY + 0x194,
    GSF_ENEMY_SHIP_SPEED = GSF_ENEMY + 0x195,
    PTY_SAILOR_COUNT = 0x10,

    // [DR-1.0.1 #226] GSF.md's offsets the branches read or write: the DGROUP image's docking,
    // enemy_ship_type and enemy_obj.kind, the enemy's items, the heading dot; SHI.md's and ITM.md's
    // offsets in a ship and an item record.
    GSF_DOCKING = 0x2036,
    GSF_ENEMY_SHIP_TYPE = 0x203A,
    GSF_ENEMY_OBJ_KIND = 0xBE + 0x28,
    GSF_ENEMY_ITEMS = GSF_GAME + 0xAC0,
    GSF_HEADING_DOT = 0x33EF,
    SR_TONNAGE = 0x00,
    SR_HULL = 0xD2,
    SR_HULL_MAX = 0xD4,
    SR_SLOTS = 0xD6,
    SR_SLOT_SIZE = 14,
    SR_MANEUVER_BASE = 0x164,
    SR_WEAPONS = 0x16C,
    SR_TYPE = 0x18F,
    SR_CREW_MIN = 0x190,
    SR_CREW_MAX = 0x191,
    SR_MANEUVER = 0x194,
    SR_SPEED = 0x195,
    SR_PICTURE = 0x19D,
    IT_FLAGS = 0x26,
    IT_ID = 0x28,
    IT_FIRED_SEC = 0x3B,
    IT_FIRED_MIN = 0x3C,
    IT_AC_MAGIC = 0x46,
    IT_DURABILITY = 0x47,
    WEAPON_SLOTS = 10,
    PICTURE_CITADEL = 'b',
    IMAGES = 9,
    SAVE_BYTES = 24000,
    // The crafted icons (space.dialogs, CP_225 DL): raw 2 x 2 images in 5Ch and 5Dh.
    C_ICON_OWN = 0x5C,
    C_ICON_ENEMY = 0x5D,
    ICON_RAW = 9 + 4,
    DOT_SENTINEL = 0x7171
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------------- helpers

// Byte j of source s.
static uint8_t synth(int s, size_t j)
{
    unsigned stride = s >= LOAD ? 11u : 7u;
    return (uint8_t)(59u * (unsigned)s + stride * (unsigned)j + 3u);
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

static uint32_t le_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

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

// Whether the size bytes at b are synthetic record r.
static bool rec_is(const uint8_t *b, int r, size_t size)
{
    for (size_t j = 0; j < size; j++) {
        if (b[j] != synth(r, j)) {
            fprintf(stderr, "record %d: byte %zu is %02X\n", r, j, b[j]);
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

static void join(char out[PATH_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_LEN, "%s/%s", dir, rel);
    for (char *p = out; *p != '\0'; p++) {
        if (*p == '\\') {
            *p = '/';
        }
    }
}

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    return host_save_file(path, data, n);
}

// A file of dir equal to want's n bytes.
static bool file_is(const char *dir, const char *rel, const uint8_t *want, size_t n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    size_t got_n = 0;
    uint8_t *got = host_load_file(path, &got_n);
    if (got == NULL) {
        fprintf(stderr, "%s: missing\n", rel);
        return false;
    }
    bool ok = got_n == n;
    if (!ok) {
        fprintf(stderr, "%s: %zu bytes, expected %zu\n", rel, got_n, n);
    } else {
        ok = same(rel, got, want, n);
    }
    host_free(got);
    return ok;
}

static bool save_is(const char *rel, const uint8_t *want, size_t n)
{
    return file_is(fx.save, rel, want, n);
}

static bool save_has(const char *rel)
{
    char path[PATH_LEN];
    join(path, fx.save, rel);
    return host_path_kind(path, NULL) == HOST_PATH_FILE;
}

static bool no_entry(const char *name) { return files_access(name, 0) != 0; }

// [DR-1.0.1 #184] Whether the save file's fn bytes hold the spans img, pty and sfi (sn bytes) and
// the owners o, read back by persist_file_sections (CP_184 D-12), [DR-1.0.1 #173] and ECHP e's
// entries 120-143 (a sentinel scratch table's entries 0-119 untouched).
static bool file_holds(const char *what, const uint8_t *file, size_t fn, const uint8_t *img,
                       const uint8_t *pty, const uint8_t *sfi, size_t sn, const WorldOwners *o,
                       const int16_t *e)
{
    PersistSections sec;
    memset(&sec, 0, sizeof sec);
    WorldOwners got;
    memset(&got, 0, sizeof got);
    int16_t crew[WORLD_ENEMY_CREW_HP_SLOTS];
    memset(crew, 0x5A, sizeof crew);
    if (file == NULL || fn > UINT32_MAX ||
        !persist_file_sections(file, (uint32_t)fn, &sec, &got, crew)) {
        fprintf(stderr, "%s: no readable save file\n", what);
        return false;
    }
    bool ok = sec.gsf_size == WORLD_GSF_SIZE && sec.pty_size == PARTY_SIZE && sec.sfi_size == sn;
    if (!ok) {
        fprintf(stderr, "%s: sections of %lu/%lu/%lu bytes\n", what, (unsigned long)sec.gsf_size,
                (unsigned long)sec.pty_size, (unsigned long)sec.sfi_size);
        return false;
    }
    ok = same(what, sec.gsf, img, WORLD_GSF_SIZE) && same(what, sec.pty, pty, PARTY_SIZE) &&
         same(what, sec.sfi, sfi, sn);
    if (memcmp(&got, o, sizeof got) != 0) {
        fprintf(stderr, "%s: OWNR differs\n", what);
        ok = false;
    }
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) { // [DR-1.0.1 #173]
        int16_t want = i < WORLD_GSF_ENEMY_CREW_HP ? (int16_t)0x5A5A : e[i];
        if (crew[i] != want) {
            fprintf(stderr, "%s: ECHP entry %d is %04X, expected %04X\n", what, i,
                    (unsigned)(uint16_t)crew[i], (unsigned)(uint16_t)want);
            ok = false;
            break;
        }
    }
    return ok;
}

// [DR-1.0.1 #184] The save folder's file rel as file_holds.
static bool save_file_is(const char *rel, const uint8_t *img, const uint8_t *pty,
                         const uint8_t *sfi, size_t sn, const WorldOwners *o, const int16_t *e)
{
    char path[PATH_LEN];
    join(path, fx.save, rel);
    size_t fn = 0;
    uint8_t *file = host_load_file(path, &fn);
    bool ok = file_holds(rel, file, fn, img, pty, sfi, sn, o, e);
    host_free(file);
    return ok;
}

// [DR-1.0.1 #184] The hand-off entry name, read whole through the file layer, as file_holds.
static bool entry_file_is(const char *name, const uint8_t *img, const uint8_t *pty,
                          const uint8_t *sfi, size_t sn, const WorldOwners *o, const int16_t *e)
{
    FILEOBJ *f = file_open(name, "r");
    uint32_t fn = files_open_length(f);
    uint8_t *file = f != NULL ? calloc(fn > 0 ? fn : 1u, 1) : NULL;
    uint32_t done = 0;
    while (file != NULL && done < fn) {
        uint32_t want = fn - done < 0xFFFFu ? fn - done : 0xFFFFu;
        uint16_t got = file_read(f, file + done, want);
        if (got == 0) {
            break;
        }
        done += got;
    }
    file_close(f);
    bool ok = file != NULL && done == fn && file_holds(name, file, fn, img, pty, sfi, sn, o, e);
    if (f == NULL) {
        fprintf(stderr, "%s: no entry\n", name);
    }
    free(file);
    return ok;
}

// [DR-1.0.1 #184] The load save's owners, each slot its own value (set by setup_skip).
static WorldOwners o_load;
// [DR-1.0.1 #173] The load save's enemy crew table: entries 120-143 distinct (0900h + i), set by
// setup_skip; entries 0-119 7E7Eh, which the file does not hold.
static int16_t e_load[WORLD_ENEMY_CREW_HP_SLOTS];

// [DR-1.0.1 #184] Owners with every slot its own value, from base.
static void owners_distinct(WorldOwners *o, uint32_t base)
{
    for (size_t i = 0; i < COUNT(o->port); i++) {
        o->port[i] = (uint16_t)(base + 0x80u + i);
        for (size_t j = 0; j < COUNT(o->building[i]); j++) {
            o->building[i][j] = (uint16_t)(base + 16u * i + j);
        }
    }
}

// ------------------------------------------------------------------------ the save folder listing

typedef struct Listing {
    char rel[LISTING_MAX][REL_LEN];
    int n;
} Listing;

typedef struct ListCtx {
    Listing *out;
    const char *prefix;
    bool ok;
} ListCtx;

static bool list_visit(const char *name, HostPathKind kind, void *ctx)
{
    ListCtx *c = ctx;
    (void)kind;
    if (c->out->n >= LISTING_MAX) {
        c->ok = false;
        return false;
    }
    snprintf(c->out->rel[c->out->n], REL_LEN, "%s%s%s", c->prefix, c->prefix[0] != '\0' ? "\\" : "",
             name);
    c->out->n++;
    return true;
}

static bool list_tree(const char *rel, Listing *out)
{
    char path[PATH_LEN];
    if (rel[0] != '\0') {
        join(path, fx.save, rel);
    } else {
        snprintf(path, sizeof path, "%s", fx.save);
    }
    int first = out->n;
    ListCtx ctx = {out, rel, true};
    if (!host_list_folder(path, list_visit, &ctx) || !ctx.ok) {
        fprintf(stderr, "listing: %s cannot be listed\n", path);
        return false;
    }
    int last = out->n;
    for (int i = first; i < last; i++) {
        char sub[PATH_LEN];
        join(sub, fx.save, out->rel[i]);
        if (host_path_kind(sub, NULL) == HOST_PATH_FOLDER && !list_tree(out->rel[i], out)) {
            return false;
        }
    }
    return true;
}

static bool same_name(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        char x = *a >= 'a' && *a <= 'z' ? (char)(*a - 32) : *a;
        char y = *b >= 'a' && *b <= 'z' ? (char)(*b - 32) : *b;
        if (x != y) {
            return false;
        }
    }
    return *a == *b;
}

static bool in_names(const char *const *names, size_t n, const char *rel)
{
    for (size_t i = 0; i < n; i++) {
        if (names[i] != NULL && same_name(names[i], rel)) {
            return true;
        }
    }
    return false;
}

// The save folder holds exactly want's n entries (files and folders, recursively), skip's left
// out: no backup name, nothing more.
static bool listing_skip(const char *const *want, size_t n, const char *const *skip, size_t ns)
{
    Listing ls;
    ls.n = 0;
    if (!list_tree("", &ls)) {
        return false;
    }
    bool ok = true;
    for (int i = 0; i < ls.n; i++) {
        if (!in_names(skip, ns, ls.rel[i]) && !in_names(want, n, ls.rel[i])) {
            fprintf(stderr, "save folder: %s is there, unexpected\n", ls.rel[i]);
            ok = false;
        }
    }
    for (size_t k = 0; k < n; k++) {
        bool found = false;
        for (int i = 0; i < ls.n && !found; i++) {
            found = same_name(ls.rel[i], want[k]);
        }
        if (!found) {
            fprintf(stderr, "save folder: %s is missing\n", want[k]);
            ok = false;
        }
    }
    return ok;
}

static bool listing(const char *const *want, size_t n) { return listing_skip(want, n, NULL, 0); }

// ---------------------------------------------------------------------- TA-1.0.1.5 §8's rule

static bool rename_retried(const char *from, const char *to)
{
    for (int t = 0; t < TRIES; t++) {
        if (t > 0) {
            host_sleep_until_ns(host_time_ns() + TRY_NS);
        }
        if (host_rename(from, to)) {
            return true;
        }
    }
    fprintf(stderr, "settle: %s stays held\n", from);
    return false;
}

// Each named save-folder file that exists renamed away and back (a missing one: nothing).
static bool settle(const char *const *rels, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        char path[PATH_LEN];
        char away[PATH_LEN];
        join(path, fx.save, rels[i]);
        if (host_path_kind(path, NULL) != HOST_PATH_FILE) {
            continue;
        }
        snprintf(away, sizeof away, "%s~", path);
        if (!rename_retried(path, away) || !rename_retried(away, path)) {
            return false;
        }
    }
    return true;
}

// Whether rel is gone, checked up to TRIES times, TRY_NS apart.
static bool gone_retried(const char *rel)
{
    char path[PATH_LEN];
    join(path, fx.save, rel);
    for (int t = 0; t < TRIES; t++) {
        if (t > 0) {
            host_sleep_until_ns(host_time_ns() + TRY_NS);
        }
        if (host_path_kind(path, NULL) == HOST_PATH_NONE) {
            return true;
        }
    }
    return false;
}

// ------------------------------------------------------------------------- the current game

enum { G_CRW, G_OPCREW, G_CRG, G_PIM, G_CREW_PIM, G_ROL, G_LOG = G_ROL + PORTS, G_FILES };

static const char *const g_file_names[G_FILES] = {
    "DEFAULT.CRW", "OPCREW.CRW", "DEFAULT.CRG", "DEFAULT.PIM", "CREW.PIM",   "PORT10.ROL",
    "PORT20.ROL",  "PORT21.ROL", "PORT30.ROL",  "PORT60.ROL",  "PORT70.ROL", "CAPLOG.LOG"};

typedef struct GFile {
    uint8_t b[GFILE_MAX];
    size_t n;
} GFile;

typedef struct Game {
    GFile f[G_FILES];
} Game;

// The current game's files (cur) and the load save S1's (s1), from their sources.
static Game g_cur;
static Game g_s1;

static void g_records(GFile *f, size_t at, int first, size_t size, size_t nrec)
{
    for (size_t k = 0; k < nrec * size; k++) {
        f->b[at + k] = synth(first + (int)(k / size), k % size);
    }
    f->n = at + nrec * size;
}

static void g_counted(GFile *f, int first, size_t size, int count)
{
    put16(f->b, count);
    g_records(f, 2, first, size, count > 0 ? (size_t)count : 0);
}

static void game_make(Game *g, int base)
{
    g_counted(&g->f[G_CRW], base + R_CRW, CHARACTER_SIZE, 2);
    g_counted(&g->f[G_OPCREW], base + R_OPCREW, CHARACTER_SIZE, 2);
    g_counted(&g->f[G_CRG], base + R_CRG, CARGO_SIZE, 2);
    g_records(&g->f[G_PIM], 0, base + R_ITEM, ITEM_SIZE, ITEMS);
    g_records(&g->f[G_CREW_PIM], 0, base + R_BLOCK, ITEM_SIZE, 16 * BLOCKS);
    for (int i = 0; i < PORTS; i++) {
        g_records(&g->f[G_ROL + i], 0, base + R_ROL + i, ROL_SIZE, 1);
    }
    g_records(&g->f[G_LOG], 0, base + R_LOG, LOG_N, 1);
}

// The game's files written into dir, but the one numbered skip (-1: none).
static bool game_write(const char *dir, const Game *g, int skip)
{
    for (int i = 0; i < G_FILES; i++) {
        if (i != skip && !put(dir, g_file_names[i], g->f[i].b, g->f[i].n)) {
            return false;
        }
    }
    return true;
}

// The current game's files equal g's, OPCREW.CRW opcrew's.
static bool current_is(const Game *g, const GFile *opcrew)
{
    bool ok = true;
    for (int i = 0; i < G_FILES; i++) {
        const GFile *f = i == G_OPCREW ? opcrew : &g->f[i];
        ok = file_is(fx.current, g_file_names[i], f->b, f->n) && ok;
    }
    return ok;
}

// The .SFI of g: its files concatenated in GSF.md's order, OPCREW.CRW a count word 0 for temp, the
// log's uint32_t length before its bytes.
static uint8_t sfi_buf[SFI_MAX];

static size_t sfi_of(const Game *g, bool temp, uint8_t *out)
{
    size_t at = 0;
    for (int i = 0; i < G_LOG; i++) {
        if (i == G_OPCREW && temp) {
            put16(out + at, 0);
            at += 2;
            continue;
        }
        memcpy(out + at, g->f[i].b, g->f[i].n);
        at += g->f[i].n;
    }
    put32(out + at, (uint32_t)g->f[G_LOG].n);
    at += 4;
    memcpy(out + at, g->f[G_LOG].b, g->f[G_LOG].n);
    return at + g->f[G_LOG].n;
}

// Anchors of a built .SFI written literally from GSF.md, so that a model that mirrors a misreading
// fails them: the opcrew count word (0 for temp, else 2 and the second record), PORT70.ROL right
// before the log's length 35.
static bool sfi_anchors(const uint8_t *b, size_t n, int base, bool temp)
{
    size_t opcrew = 2 + 2 * CHARACTER_SIZE;
    size_t log = n - LOG_N - 4;
    bool ok =
        n > opcrew + 2 && b[0] == 2 && b[1] == 0 && rec_is(b + 2, base + R_CRW, CHARACTER_SIZE);
    if (temp) {
        ok = ok && b[opcrew] == 0 && b[opcrew + 1] == 0 && b[opcrew + 2] == 2;
    } else {
        ok = ok && b[opcrew] == 2 && b[opcrew + 1] == 0 &&
             rec_is(b + opcrew + 2 + CHARACTER_SIZE, base + R_OPCREW + 1, CHARACTER_SIZE);
    }
    return ok && le_u32(b + log) == LOG_N &&
           rec_is(b + log - ROL_SIZE, base + R_ROL + PORTS - 1, ROL_SIZE);
}

// ------------------------------------------------------------------------- the World and party

// The current setting's .GSF and party (img_cur, pty_cur), the load save's (img_s1, pty_s1).
static uint8_t img_cur[WORLD_GSF_SIZE];
static uint8_t img_s1[WORLD_GSF_SIZE];
static uint8_t pty_cur[PARTY_SIZE];
static uint8_t pty_s1[PARTY_SIZE];
static uint8_t img_want[WORLD_GSF_SIZE];

// A synthetic .GSF: enemy_present, combat_state and travel_song 0; the enemy SHIP's hull 1234h,
// maneuver 7 and speed 9 against the game block's copies 0101h, 2 and 3.
static void img_make(uint8_t *img, int base)
{
    for (size_t j = 0; j < WORLD_GSF_SIZE; j++) {
        img[j] = synth(base + R_GSF + (int)(j / 1000), j % 1000);
    }
    img[GSF_TRAVEL_SONG] = 0;
    img[GSF_ENEMY_PRESENT] = 0;
    img[GSF_COMBAT_STATE] = 0;
    put16(img + GSF_ENEMY_SHIP_HULL, 0x1234);
    img[GSF_ENEMY_SHIP_MANEUVER] = 7;
    img[GSF_ENEMY_SHIP_SPEED] = 9;
    put16(img + GSF_ENEMY_HULL, 0x0101);
    img[GSF_ENEMY_SPEED] = 3;
    img[GSF_ENEMY_MANEUVER] = 2;
}

// img with save_game's combat copies (GSF.md: the game block's enemy_hull, enemy_speed and
// enemy_maneuver take the enemy SHIP's hull, speed and maneuver).
static void img_copies(uint8_t *img)
{
    put16(img + GSF_ENEMY_HULL, 0x1234);
    img[GSF_ENEMY_SPEED] = 9;
    img[GSF_ENEMY_MANEUVER] = 7;
}

static void pty_make(uint8_t *pty, int base)
{
    for (size_t j = 0; j < PARTY_SIZE; j++) {
        pty[j] = synth(base + R_PTY + (int)(j / 1000), j % 1000);
    }
    put16(pty + PTY_SAILOR_COUNT, BLOCKS);
}

static bool world_is(const uint8_t *img)
{
    static uint8_t enc[WORLD_GSF_SIZE];
    world_gsf_write(&g_world, enc);
    return same("g_world", enc, img, WORLD_GSF_SIZE);
}

static bool party_is(const uint8_t *pty)
{
    static uint8_t enc[PARTY_SIZE];
    world_party_write(&g_party, enc);
    return same("g_party", enc, pty, PARTY_SIZE);
}

// --------------------------------------------------------------------------- screen and start

// The identity font (gui.controls) for every font: a glyph's rows are its character's code.
static FONT *font_make(uint8_t height, uint8_t advance)
{
    size_t size = 98 + (size_t)96 * height;
    uint8_t *b = calloc(size, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = height;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = (uint8_t)(advance - 1);
        for (int r = 0; r < height; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

static FONT *f_one;
static DRAWBUF *tgt;

// The pattern P.
static uint8_t pat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

// The target filled with P, current; the font, the GUI colours, no mouse.
static void screen(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 5);
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, N_UPDATE, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            tgt->bits[y * W + x] = pat(x, y);
        }
    }
    drawbuf_select(tgt);
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    g_mouse_present = 0;
}

static bool screen_is_pattern(void)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            if (tgt->bits[y * W + x] != pat(x, y)) {
                fprintf(stderr, "the target at (%d, %d) is not the pattern\n", x, y);
                return false;
            }
        }
    }
    return true;
}

// The box removed after a call: no layer, the clock running, the blocks as before, P again.
static bool box_removed(int blocks)
{
    bool ok = g_gui_status_layer == NULL && g_timer_suspended == 0;
    if (!ok) {
        fprintf(stderr, "the status box is still up\n");
    }
    if (draw_test_live_blocks() != blocks) {
        fprintf(stderr, "live blocks %d, before %d\n", draw_test_live_blocks(), blocks);
        ok = false;
    }
    return screen_is_pattern() && ok;
}

// A call with the box's removal checked after it.
#define CALL(result, expr)                                                                         \
    do {                                                                                           \
        int blocks_ = draw_test_live_blocks();                                                     \
        (result) = (expr);                                                                         \
        EXPECT_TRUE(box_removed(blocks_));                                                         \
    } while (0)

// [DR-1.0.1 #226] Whether an installation row set the installation.
static bool inst_used;

// [DR-1.0.1 #375] The call hook's record (TA-1.0.1.12 §4.10; coding plan CP_375 D-1): every call
// Mel reports, the first REC_MAX kept and all counted in g_rec_n. The fixture's start clears it
// and sets the hook; rec_slice gives the kept calls [from, to) as "init", "shutdown", "play <n>",
// "stop" and "sound <n>" joined by spaces ("" for none), rec_text the whole record.
enum { REC_MAX = 4096 };
static AudioCall g_rec[REC_MAX];
static int g_rec_n;

static void rec_hook(const AudioCall *call, void *ctx)
{
    (void)ctx;
    if (g_rec_n < REC_MAX) {
        g_rec[g_rec_n] = *call;
    }
    g_rec_n++;
}

static void rec_start(void)
{
    g_rec_n = 0;
    audio_test_set_call_hook(rec_hook, NULL);
}

// Both builds run LD-4.
static const char *rec_slice(int from, int to)
{
    static char text[REC_MAX * 14 + 1];
    static const char *const names[] = {"init", "shutdown", "play", "stop", "sound"};
    size_t n = 0;
    text[0] = '\0';
    for (int i = from < 0 ? 0 : from; i < to && i < REC_MAX; i++) {
        const AudioCall *c = &g_rec[i];
        const char *sep = n == 0 ? "" : " ";
        int k = c->kind == AUDIO_CALL_MUSIC_PLAY || c->kind == AUDIO_CALL_SOUND_PLAY
                    ? snprintf(text + n, sizeof text - n, "%s%s %d", sep, names[c->kind], c->number)
                    : snprintf(text + n, sizeof text - n, "%s%s", sep, names[c->kind]);
        if (k < 0 || (size_t)k >= sizeof text - n) {
            break;
        }
        n += (size_t)k;
    }
    return text;
}

static const char *rec_text(void) { return rec_slice(0, g_rec_n); }

// Every module the functions touch at its program image, in real time unless a BX case switches.
static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    draw_reset();
    draw_test_fail_alloc(0);
    files_reset();
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    // [DR-1.0.1 #226] No installation's files after an installation row.
    if (inst_used) {
        (void)content_set_installation(NULL);
        inst_used = false;
    }
    rec_start(); // [DR-1.0.1 #375] the record cleared and the hook set
    return true;
}

// The case's folders rebuilt from nothing, the setting, the current game without the file skip.
static bool setup_skip(const char *leaf, int skip)
{
    if (!start()) {
        return false;
    }
    persist_test_fail_at(0, 0);
    files_unlink("TEMP.GSF");
    files_unlink("TEMP.PTY");
    files_unlink("TEMP.SFI");
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.save) || !host_make_dirs(fx.current)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    game_make(&g_cur, 0);
    game_make(&g_s1, LOAD);
    img_make(img_cur, 0);
    img_make(img_s1, LOAD);
    img_s1[GSF_SHIP_PARTY] = 0x43;
    img_s1[GSF_SHIP_PARTY + 1] = 0x8B;
    img_s1[GSF_SHIP_PARTY + 2] = 0xE2;
    img_s1[GSF_SHIP_PARTY + 3] = 0x36;
    img_s1[GSF_SHIP_WEAPONS] = 0xD6;
    img_s1[GSF_SHIP_WEAPONS + 1] = 0x03;
    img_s1[GSF_SHIP_WEAPONS + 2] = 0xA0;
    img_s1[GSF_SHIP_WEAPONS + 3] = 0x68;
    pty_make(pty_cur, 0);
    pty_make(pty_s1, LOAD);
    owners_distinct(&o_load, 0x0700u); // [DR-1.0.1 #184]
    world_gsf_read(img_cur, &g_world);
    // [DR-1.0.1 #173] g_world's entries 120-143 distinct, e_load's others.
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        bool echp = i >= WORLD_GSF_ENEMY_CREW_HP;
        e_load[i] = (int16_t)(echp ? 0x0900 + i : 0x7E7E);
        if (echp) {
            g_world.enemy_crew_hp[i] = (int16_t)(0x0600 + i);
        }
    }
    world_party_read(pty_cur, &g_party);
    screen();
    return game_write(fx.current, &g_cur, skip);
}

static bool setup(const char *leaf) { return setup_skip(leaf, -1); }

#define CASE_BEGIN(leaf) ASSERT_TRUE(setup(leaf))

// ----------------------------------------------------------------------- the callers' buffers

static char b90[B90_SIZE];
static char want_b90[B90_SIZE];
static char want_gsb[sizeof g_sprintf_buf];

// A dialog's buffer: name, then 'Q' after its NUL; want_b90 a copy.
static void b90_set(const char *name)
{
    memset(b90, 'Q', sizeof b90);
    memcpy(b90, name, strlen(name) + 1);
    memcpy(want_b90, b90, sizeof b90);
}

// g_sprintf_buf: name, then 'S' after its NUL; want_gsb a copy.
static void gsb_set(const char *name)
{
    memset(g_sprintf_buf, 'S', sizeof g_sprintf_buf);
    memcpy(g_sprintf_buf, name, strlen(name) + 1);
    memcpy(want_gsb, g_sprintf_buf, sizeof want_gsb);
}

// The original's cut (OVL01.c: strlen - 4 as a 16-bit int above 0 and a '.' there) and strcat,
// replayed on a copy: save_game's three names in turn.
static void m_cut(char *b)
{
    int i = (int)strlen(b) - 4;
    if (i > 0 && b[i] == '.') {
        b[i] = '\0';
    }
}

// strcat's effect: ext and its NUL at b's NUL (every caller's buffer has the room).
static void m_cat(char *b, const char *ext) { memcpy(b + strlen(b), ext, strlen(ext) + 1); }

static void m_save_names(char *b)
{
    m_cut(b);
    m_cat(b, ".gsf");
    m_cut(b);
    m_cat(b, ".pty");
    m_cut(b);
    m_cat(b, ".sfi");
}

// The last .ROL name sprintf'd into g_sprintf_buf: "port70.rol" and its NUL.
static void m_rol_overlay(char *b) { memcpy(b, "port70.rol", 11); }

static bool b90_is(const char *want)
{
    return same("the dialog's buffer", (const uint8_t *)b90, (const uint8_t *)want, B90_SIZE);
}

static bool gsb_is(const char *want)
{
    return same("g_sprintf_buf", (const uint8_t *)g_sprintf_buf, (const uint8_t *)want,
                sizeof g_sprintf_buf);
}

// DEFAULT.NAM at the save folder's root: the cut name's bytes, at most 60, then zeros.
static bool nam_is(const char *cut)
{
    uint8_t want[PERSIST_NAM_SIZE];
    memset(want, 0, sizeof want);
    size_t n = strlen(cut);
    memcpy(want, cut, n < PERSIST_NAM_SIZE ? n : PERSIST_NAM_SIZE);
    return save_is("DEFAULT.NAM", want, sizeof want);
}

// ---------------------------------------------------------------------------- old files

// An earlier save's file: the first len bytes of source R_OLD + k.
static uint8_t old_bytes[4][60000];
static const size_t old_sizes[4] = {PERSIST_NAM_SIZE, 20000, 6000, 50000};

static bool old_put(int k, const char *rel)
{
    for (size_t j = 0; j < old_sizes[k]; j++) {
        old_bytes[k][j] = synth(R_OLD + k, j);
    }
    return put(fx.save, rel, old_bytes[k], old_sizes[k]);
}

static bool old_is(int k, const char *rel) { return save_is(rel, old_bytes[k], old_sizes[k]); }

// An old DEFAULT.NAM, settled.
static bool old_nam(void)
{
    static const char *const nam[] = {"DEFAULT.NAM"};
    return old_put(0, "DEFAULT.NAM") && settle(nam, 1);
}

// ------------------------------------------------------------------------------- load set-up

static ITEM dummy_items[2];
static WorldOwners owners_before;
static int16_t crew_before[WORLD_ENEMY_CREW_HP_SLOTS]; // [DR-1.0.1 #173]

// [DR-1.0.1 #184] The load save's one file (CP_184 D-12): persist_file_build of img, pty_s1, the
// .SFI of game g, o_load and [DR-1.0.1 #173] e_load; malloc's, *fn bytes.
static uint8_t *s1_file(const uint8_t *img, const Game *g, uint32_t *fn)
{
    size_t n = sfi_of(g, false, sfi_buf);
    PersistSections in = {img, pty_s1, sfi_buf, WORLD_GSF_SIZE, PARTY_SIZE, (uint32_t)n};
    return persist_file_build(&in, &o_load, e_load, fn);
}

// The load save's file under base in the save folder: [DR-1.0.1 #184] <base>_save.sav, s1_file's.
static bool s1_put(const char *base, const uint8_t *img, const Game *g)
{
    uint32_t fn = 0;
    uint8_t *file = s1_file(img, g, &fn);
    char rel[REL_LEN];
    snprintf(rel, sizeof rel, "%s_save.sav", base);
    bool ok = file != NULL && put(fx.save, rel, file, fn);
    free(file);
    return ok;
}

// The state a load must change or keep: owners nonzero, both weapons_items the dummies,
// quit_to_dos 7 (disk_menu's quit), [DR-1.0.1 #173] the enemy crew table's entries 120-143 words
// other than e_load's.
static void load_prepare(void)
{
    g_world.owners.port[2] = 0x1234;
    g_world.owners.building[5][9] = 0x4321;
    owners_before = g_world.owners;
    for (int i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        g_world.enemy_crew_hp[i] = (int16_t)(0x0A00 + i);
    }
    memcpy(crew_before, g_world.enemy_crew_hp, sizeof crew_before);
    g_world.game.ship.weapons_items = &dummy_items[0];
    g_world.game.enemy.weapons_items = &dummy_items[1];
    g_sf3.quit_to_dos = 7;
}

// A failed load changed nothing: g_world, g_party, quit_to_dos and the current game as before.
static bool nothing_changed(void)
{
    bool ok = world_is(img_cur) && party_is(pty_cur) && current_is(&g_cur, &g_cur.f[G_OPCREW]);
    ok = ok && memcmp(&g_world.owners, &owners_before, sizeof owners_before) == 0;
    ok = ok && memcmp(g_world.enemy_crew_hp, crew_before, sizeof crew_before) == 0;
    ok = ok && g_world.game.ship.weapons_items == &dummy_items[0];
    ok = ok && g_world.game.enemy.weapons_items == &dummy_items[1];
    return ok && g_sf3.quit_to_dos == 7;
}

// LD-1's outcome over the image img: the World's codec bytes, the far pointers' bytes read,
// [DR-1.0.1 #184] the owners the file's (o_load), ship.weapons_items the block's weapons and
// enemy.weapons_items the caller's, the party, quit_to_dos 0, each state file its part of the .SFI
// (opcrew: OPCREW.CRW's expected bytes), [DR-1.0.1 #173] the enemy crew table's entries 120-143
// e_load's (0-119 in the World's codec bytes). [DR-1.0.1 #226] enemy.weapons_items enemy_items
// (the caller's dummy, or the enemy's items after the enemy's branch).
static bool loaded(const uint8_t *img, const Game *g, const GFile *opcrew, const ITEM *enemy_items)
{
    bool ok = world_is(img) && party_is(pty_s1) && current_is(g, opcrew);
    ok = ok && g_world.game.ship.party == 0x36E28B43u && g_world.game.ship.weapons == 0x68A003D6u;
    ok = ok && memcmp(&g_world.owners, &o_load, sizeof o_load) == 0;
    ok = ok &&
         memcmp(g_world.enemy_crew_hp + WORLD_GSF_ENEMY_CREW_HP, e_load + WORLD_GSF_ENEMY_CREW_HP,
                sizeof(int16_t) * (WORLD_ENEMY_CREW_HP_SLOTS - WORLD_GSF_ENEMY_CREW_HP)) == 0;
    ok = ok && g_world.game.ship.weapons_items == g_world.game.weapons;
    ok = ok && g_world.game.enemy.weapons_items == enemy_items;
    if (!ok) {
        fprintf(stderr, "the load's World, party or state files differ\n");
    }
    return ok && g_sf3.quit_to_dos == 0;
}

// Literal anchors of the split's state files: CREW.PIM's second block, PORT70.ROL, a 35-byte log.
static bool split_anchors(void)
{
    char path[PATH_LEN];
    size_t n = 0;
    join(path, fx.current, "CREW.PIM");
    uint8_t *crew = host_load_file(path, &n);
    bool ok =
        crew != NULL && n == BLOCKS * BLOCK && rec_is(crew + BLOCK, LOAD + R_BLOCK + 16, ITEM_SIZE);
    host_free(crew);
    join(path, fx.current, "PORT70.ROL");
    uint8_t *rol = host_load_file(path, &n);
    ok = ok && rol != NULL && n == ROL_SIZE && rec_is(rol, LOAD + R_ROL + PORTS - 1, ROL_SIZE);
    host_free(rol);
    join(path, fx.current, "CAPLOG.LOG");
    uint64_t log_n = 0;
    return ok && host_path_kind(path, &log_n) == HOST_PATH_FILE && log_n == LOG_N;
}

// The 95- and 96-character names (TA-1.0.1.5 AD-8): C:\SPELLJAM\, fifteen A\..\, then the file.
static void long_name(char *out, size_t size, const char *file)
{
    int n = snprintf(out, size, "C:\\SPELLJAM\\");
    for (int i = 0; i < 15 && n > 0 && (size_t)n < size; i++) {
        n += snprintf(out + n, size - (size_t)n, "A\\..\\");
    }
    if (n > 0 && (size_t)n < size) {
        snprintf(out + n, size - (size_t)n, "%s", file);
    }
}

// ---------------------------------------------------------------------------- the save cases

// [DR-1.0.1 #184] A save is DEFAULT.NAM and its one file NAME_save.sav (TA-1.0.1.7 §4.4).
static const char *const s1_games[] = {"DEFAULT.NAM", "GAMES", "GAMES\\S1_save.sav"};
static const char *const only_nam[] = {"DEFAULT.NAM"};

// SV-1: a new save in a sub-folder; [DR-1.0.1 #184] its one file holds the three spans and
// g_world's owners, each slot its own value.
UTEST(disk, SV_1_new)
{
    CASE_BEGIN("sv1");
    char games[PATH_LEN];
    join(games, fx.save, "GAMES");
    ASSERT_TRUE(host_make_dirs(games));
    owners_distinct(&g_world.owners, 0x0500u);
    // [DR-1.0.1 #173] CP_173 D-SV: g_world's entries 120-143 distinct (set-up), so ECHP is seen.
    ASSERT_EQ(N(0x0600 + 143), N(g_world.enemy_crew_hp[143]));
    b90_set("C:\\SPELLJAM\\GAMES\\S1.gsf");
    m_save_names(want_b90);
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(nam_is("C:\\SPELLJAM\\GAMES\\S1"));
    size_t n = sfi_of(&g_cur, false, sfi_buf);
    EXPECT_TRUE(save_file_is("GAMES\\S1_save.sav", img_cur, pty_cur, sfi_buf, n, &g_world.owners,
                             g_world.enemy_crew_hp));
    EXPECT_EQ(N(0x0500u + 5u * 16u + 9u), N(g_world.owners.building[5][9]));
    EXPECT_TRUE(sfi_anchors(sfi_buf, n, 0, false));
    EXPECT_TRUE(listing(s1_games, COUNT(s1_games)));
    EXPECT_TRUE(b90_is(want_b90));
    EXPECT_STREQ("C:\\SPELLJAM\\GAMES\\S1.sfi", b90);
    // combat_state 0: no copies, in the file or the World.
    EXPECT_TRUE(world_is(img_cur));
    EXPECT_EQ(N(0x0101), N(g_world.game.enemy_hull));
    EXPECT_EQ(N(3), N(g_world.game.enemy_speed));
    EXPECT_EQ(N(2), N(g_world.game.enemy_maneuver));
}

// SV-2: SV-1 over an existing save and DEFAULT.NAM, longer than the new files: the new bytes only.
UTEST(disk, SV_2_over_existing)
{
    CASE_BEGIN("sv2");
    char games[PATH_LEN];
    join(games, fx.save, "GAMES");
    ASSERT_TRUE(host_make_dirs(games));
    ASSERT_TRUE(old_put(0, "DEFAULT.NAM") && old_put(3, "GAMES\\S1_save.sav"));
    ASSERT_TRUE(settle(s1_games, COUNT(s1_games)));
    b90_set("C:\\SPELLJAM\\GAMES\\S1.gsf");
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(nam_is("C:\\SPELLJAM\\GAMES\\S1"));
    size_t n = sfi_of(&g_cur, false, sfi_buf);
    EXPECT_TRUE(save_file_is("GAMES\\S1_save.sav", img_cur, pty_cur, sfi_buf, n, &g_world.owners,
                             g_world.enemy_crew_hp));
    EXPECT_TRUE(listing(s1_games, COUNT(s1_games)));
}

// SV-3: combat_state 1 and 2 copy the enemy's hull, speed and maneuver into the game block, in the
// file and in g_world.game (SV-1 holds state 0).
UTEST(disk, SV_3_combat_copies)
{
    static const char *const leaves[2] = {"sv3_1", "sv3_2"};
    for (int s = 1; s <= 2; s++) {
        CASE_BEGIN(leaves[s - 1]);
        g_world.dgroup.combat_state = (uint8_t)s;
        b90_set("C:\\SPELLJAM\\S1.gsf");
        int16_t r = -1;
        CALL(r, save_game(b90));
        EXPECT_EQ(N(0), N(r));
        memcpy(img_want, img_cur, sizeof img_want);
        img_want[GSF_COMBAT_STATE] = (uint8_t)s;
        img_copies(img_want);
        size_t n = sfi_of(&g_cur, false, sfi_buf);
        EXPECT_TRUE(save_file_is("S1_save.sav", img_want, pty_cur, sfi_buf, n, &g_world.owners,
                                 g_world.enemy_crew_hp));
        EXPECT_TRUE(world_is(img_want));
        EXPECT_EQ(N(0x1234), N(g_world.game.enemy_hull));
        EXPECT_EQ(N(9), N(g_world.game.enemy_speed));
        EXPECT_EQ(N(7), N(g_world.game.enemy_maneuver));
    }
}

// SV-4: "temp": [DR-1.0.1 #184] the hand-off entry TEMP.GSF holds the one file, no TEMP.PTY or
// TEMP.SFI; the .SFI's opcrew count 0 and no record, DEFAULT.NAM kept.
UTEST(disk, SV_4_temp)
{
    CASE_BEGIN("sv4");
    ASSERT_TRUE(old_nam());
    b90_set("temp");
    m_save_names(want_b90);
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(0), N(r));
    size_t n = sfi_of(&g_cur, true, sfi_buf);
    EXPECT_TRUE(entry_file_is("TEMP.GSF", img_cur, pty_cur, sfi_buf, n, &g_world.owners,
                              g_world.enemy_crew_hp));
    EXPECT_TRUE(no_entry("TEMP.PTY") && no_entry("TEMP.SFI"));
    EXPECT_TRUE(sfi_anchors(sfi_buf, n, 0, true));
    EXPECT_TRUE(old_is(0, "DEFAULT.NAM"));
    EXPECT_TRUE(listing(only_nam, COUNT(only_nam)));
    EXPECT_TRUE(b90_is(want_b90));
    EXPECT_STREQ("temp.sfi", b90);
}

// SV-5: C11's "temp.gsf" in g_sprintf_buf: SV-4's entry; the buffer ends as "port70.rol".
UTEST(disk, SV_5_temp_sprintf_buf)
{
    CASE_BEGIN("sv5");
    gsb_set("temp.gsf");
    m_save_names(want_gsb);
    m_rol_overlay(want_gsb);
    int16_t r = -1;
    CALL(r, save_game(g_sprintf_buf));
    EXPECT_EQ(N(0), N(r));
    size_t n = sfi_of(&g_cur, true, sfi_buf);
    EXPECT_TRUE(entry_file_is("TEMP.GSF", img_cur, pty_cur, sfi_buf, n, &g_world.owners,
                              g_world.enemy_crew_hp));
    EXPECT_TRUE(no_entry("TEMP.PTY") && no_entry("TEMP.SFI"));
    EXPECT_TRUE(gsb_is(want_gsb));
    EXPECT_EQ(0, memcmp(g_sprintf_buf, "port70.rol\0SSSS", 15));
    EXPECT_TRUE(listing(NULL, 0));
}

// SV-6: C:\SPELLJAM\TEMP.gsf is an ordinary save (GD-1.0.1 PD-7, PD-60).
UTEST(disk, SV_6_temp_path)
{
    CASE_BEGIN("sv6");
    b90_set("C:\\SPELLJAM\\TEMP.gsf");
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(nam_is("C:\\SPELLJAM\\TEMP"));
    size_t n = sfi_of(&g_cur, false, sfi_buf);
    EXPECT_TRUE(save_file_is("TEMP_save.sav", img_cur, pty_cur, sfi_buf, n, &g_world.owners,
                             g_world.enemy_crew_hp));
    static const char *const temp_files[] = {"DEFAULT.NAM", "TEMP_save.sav"};
    EXPECT_TRUE(listing(temp_files, COUNT(temp_files)));
    EXPECT_TRUE(no_entry("TEMP.GSF") && no_entry("TEMP.PTY") && no_entry("TEMP.SFI"));
}

// SV-7: the finale's "toril_fn.gsf" in g_sprintf_buf: at the root, DEFAULT.NAM "toril_fn".
UTEST(disk, SV_7_toril_fn)
{
    CASE_BEGIN("sv7");
    gsb_set("toril_fn.gsf");
    m_save_names(want_gsb);
    m_rol_overlay(want_gsb);
    int16_t r = -1;
    CALL(r, save_game(g_sprintf_buf));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(nam_is("toril_fn"));
    size_t n = sfi_of(&g_cur, false, sfi_buf);
    EXPECT_TRUE(save_file_is("TORIL_FN_save.sav", img_cur, pty_cur, sfi_buf, n, &g_world.owners,
                             g_world.enemy_crew_hp));
    EXPECT_TRUE(gsb_is(want_gsb));
    EXPECT_EQ(0, memcmp(g_sprintf_buf, "port70.rol\0i\0SS", 15));
}

// SV-8: the cut's boundaries: a '.' at index 1; no '.'; another extension; a '.' at len - 3.
UTEST(disk, SV_8_cuts)
{
    static const struct {
        const char *leaf, *name, *nam, *file;
    } rows[3] = {
        {"sv8a", "a.gsf", "a", "A_save.sav"},
        {"sv8b", "C:\\SPELLJAM\\S1", "C:\\SPELLJAM\\S1", "S1_save.sav"},
        {"sv8c", "C:\\SPELLJAM\\S1.TXT", "C:\\SPELLJAM\\S1", "S1_save.sav"},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        CASE_BEGIN(rows[i].leaf);
        b90_set(rows[i].name);
        m_save_names(want_b90);
        int16_t r = -1;
        CALL(r, save_game(b90));
        EXPECT_EQ(N(0), N(r));
        EXPECT_TRUE(nam_is(rows[i].nam));
        size_t n = sfi_of(&g_cur, false, sfi_buf);
        EXPECT_TRUE(save_file_is(rows[i].file, img_cur, pty_cur, sfi_buf, n, &g_world.owners,
                                 g_world.enemy_crew_hp));
        EXPECT_TRUE(b90_is(want_b90));
    }
    // The last row's save folder: its save and DEFAULT.NAM, nothing more.
    static const char *const c_files[] = {"DEFAULT.NAM", "S1_save.sav"};
    EXPECT_TRUE(listing(c_files, COUNT(c_files)));

    // No cut: S1.GS.gsf is no DOS name, so nothing is written.
    CASE_BEGIN("sv8d");
    ASSERT_TRUE(old_nam());
    b90_set("C:\\SPELLJAM\\S1.GS");
    m_save_names(want_b90);
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(7), N(r));
    EXPECT_TRUE(old_is(0, "DEFAULT.NAM"));
    EXPECT_TRUE(listing(only_nam, COUNT(only_nam)));
    EXPECT_TRUE(b90_is(want_b90));
    EXPECT_STREQ("C:\\SPELLJAM\\S1.GS.sfi", b90);
}

// SV-9: the empty name saves as .gsf, which has no base and fails (TA-1.0.1.5 AD-8; TA-1.0.1.7
// §4.4).
UTEST(disk, SV_9_empty)
{
    CASE_BEGIN("sv9");
    ASSERT_TRUE(old_nam());
    b90_set("");
    m_save_names(want_b90);
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(7), N(r));
    EXPECT_TRUE(old_is(0, "DEFAULT.NAM"));
    EXPECT_TRUE(listing(only_nam, COUNT(only_nam)));
    EXPECT_TRUE(b90_is(want_b90));
    EXPECT_STREQ(".gsf.sfi", b90);
}

// SV-10: names of 95 characters fit PERSIST_NAME_SIZE, of 96 do not: nothing written, the build
// skipped (no .ROL name over the buffer).
UTEST(disk, SV_10_long_names)
{
    char name[128];
    CASE_BEGIN("sv10a");
    long_name(name, sizeof name, "S123.gsf");
    ASSERT_EQ(N(95), N(strlen(name)));
    gsb_set(name);
    m_save_names(want_gsb);
    m_rol_overlay(want_gsb);
    int16_t r = -1;
    CALL(r, save_game(g_sprintf_buf));
    EXPECT_EQ(N(0), N(r));
    name[strlen(name) - 4] = '\0';
    EXPECT_TRUE(nam_is(name));
    size_t n = sfi_of(&g_cur, false, sfi_buf);
    EXPECT_TRUE(save_file_is("S123_save.sav", img_cur, pty_cur, sfi_buf, n, &g_world.owners,
                             g_world.enemy_crew_hp));
    EXPECT_TRUE(gsb_is(want_gsb));

    CASE_BEGIN("sv10b");
    long_name(name, sizeof name, "S1234.gsf");
    ASSERT_EQ(N(96), N(strlen(name)));
    gsb_set(name);
    m_save_names(want_gsb);
    CALL(r, save_game(g_sprintf_buf));
    EXPECT_EQ(N(7), N(r));
    EXPECT_TRUE(listing(NULL, 0));
    EXPECT_TRUE(gsb_is(want_gsb));
}

// SV-11: a save at C:\ fails before anything is written; the combat copies stay (TA-1.0.1.5 §7).
UTEST(disk, SV_11_root)
{
    CASE_BEGIN("sv11");
    ASSERT_TRUE(old_nam());
    g_world.dgroup.combat_state = 1;
    b90_set("C:\\S1.gsf");
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(7), N(r));
    EXPECT_TRUE(old_is(0, "DEFAULT.NAM"));
    EXPECT_TRUE(listing(only_nam, COUNT(only_nam)));
    EXPECT_EQ(N(0x1234), N(g_world.game.enemy_hull));
    EXPECT_EQ(N(9), N(g_world.game.enemy_speed));
    EXPECT_EQ(N(7), N(g_world.game.enemy_maneuver));
}

// SV-12: a missing folder: DEFAULT.NAM put back, no folder made.
UTEST(disk, SV_12_missing_folder)
{
    CASE_BEGIN("sv12");
    ASSERT_TRUE(old_nam());
    b90_set("C:\\SPELLJAM\\NOPE\\S1.gsf");
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(7), N(r));
    EXPECT_TRUE(old_is(0, "DEFAULT.NAM"));
    EXPECT_TRUE(listing(only_nam, COUNT(only_nam)));
}

// The old save of SV-2 at the root, settled: [DR-1.0.1 #184] DEFAULT.NAM and the one file.
static const char *const s1_root[] = {"DEFAULT.NAM", "S1_save.sav"};

static bool old_save(void)
{
    return old_put(0, "DEFAULT.NAM") && old_put(3, "S1_save.sav") &&
           settle(s1_root, COUNT(s1_root));
}

// [DR-1.0.1 #184] The counted calls of steps 1 and 2 of a save of S1 at the root (TA-1.0.1.5 §4.4,
// the test's own count): a rename per existing file (no backup there), then per file an open 'w'
// and one write per FFFFh bytes: DEFAULT.NAM's 60 bytes, then the one file.
static int16_t sv13_calls(bool existing)
{
    size_t n = sfi_of(&g_cur, false, sfi_buf);
    size_t file = 72 + WORLD_GSF_SIZE + PARTY_SIZE + n + 132 + 48; // [DR-1.0.1 #173]
    size_t writes = (file + 0xFFFEu) / 0xFFFFu;
    return (int16_t)((existing ? 2 : 1) + 2 + 1 + writes);
}

// SV-13: [DR-1.0.1 #184] each counted call of steps 1 and 2 failing once, over an existing save
// and a new one: 7, the folder as before, no backup; step 3's first call (the record's backup's
// removal) failing: 0, that backup left beside the new save (CP_184 §4 SV-13).
UTEST(disk, SV_13_each_call_fails)
{
    char leaf[32];
    for (int existing = 1; existing >= 0; existing--) {
        CASE_BEGIN(existing ? "sv13_e" : "sv13_n");
        int16_t calls = sv13_calls(existing != 0);
        ASSERT_GE(N(calls), N(existing ? 6 : 5));
        for (int16_t k = 1; k <= calls + 1; k++) {
            snprintf(leaf, sizeof leaf, "sv13_%s_%d", existing ? "e" : "n", (int)k);
            CASE_BEGIN(leaf);
            ASSERT_TRUE(existing ? old_save() : old_nam());
            b90_set("C:\\SPELLJAM\\S1.gsf");
            persist_test_fail_at(k, 1);
            int16_t r = -1;
            CALL(r, save_game(b90));
            int refused = persist_test_refused();
            EXPECT_TRUE(old_is(0, "DEFAULT.NAM") || k > calls);
            if (k > calls) {
                // Step 3: the save is made, the record's backup stays.
                EXPECT_EQ(N(0), N(r));
                EXPECT_TRUE(nam_is("C:\\SPELLJAM\\S1"));
                EXPECT_TRUE(old_is(0, "DEFAULT.!NA"));
                size_t n = sfi_of(&g_cur, false, sfi_buf);
                EXPECT_TRUE(save_file_is("S1_save.sav", img_cur, pty_cur, sfi_buf, n,
                                         &g_world.owners, g_world.enemy_crew_hp));
                static const char *const with_backup[] = {"DEFAULT.NAM", "DEFAULT.!NA",
                                                          "S1_save.sav"};
                EXPECT_TRUE(listing(with_backup, COUNT(with_backup)));
                continue;
            }
            EXPECT_EQ(N(7), N(r));
            if (existing) {
                EXPECT_EQ(N(0), N(refused));
                EXPECT_TRUE(old_is(3, "S1_save.sav"));
                EXPECT_TRUE(listing(s1_root, COUNT(s1_root)));
            } else {
                // A new file the undo removed may stay under a scanner's hold (TA-1.0.1.5 §8).
                static const char *const made[] = {"S1_save.sav"};
                const char *held[1] = {NULL};
                int n_held = gone_retried(made[0]) ? 0 : 1;
                held[0] = n_held > 0 ? made[0] : NULL;
                EXPECT_EQ(N(n_held), N(refused));
                EXPECT_TRUE(listing_skip(only_nam, COUNT(only_nam), held, 1));
            }
        }
    }
}

// RN-1: [DR-1.0.1 #184] the refused names (TA-1.0.1.7 §4.4; GD-1.0.1 RL-20): a character DOS
// refuses, a second '.', the root, another drive, the empty name and C:\SPELLJAM\.gsf: 7, nothing
// written, the old record kept.
UTEST(disk, RN_1_refused_names)
{
    static const char *const names[] = {
        "A;B", "A.B", "C:\\X", "D:\\X", "", "C:\\SPELLJAM\\.gsf",
    };
    char leaf[16];
    for (size_t i = 0; i < COUNT(names); i++) {
        snprintf(leaf, sizeof leaf, "rn1_%zu", i);
        CASE_BEGIN(leaf);
        ASSERT_TRUE(old_nam());
        b90_set(names[i]);
        int16_t r = -1;
        CALL(r, save_game(b90));
        EXPECT_EQ_MSG(N(7), N(r), names[i]);
        EXPECT_TRUE(old_is(0, "DEFAULT.NAM"));
        EXPECT_TRUE(listing(only_nam, COUNT(only_nam)));
    }
}

// DV-1: [DR-1.0.1 #184] saves named after devices (GD-1.0.1 PD-70): C:\SPELLJAM\CON and COM5 are
// the files CON_save.sav and COM5_save.sav, and load back.
UTEST(disk, DV_1_devices)
{
    CASE_BEGIN("dv1");
    static const char *const devices[2] = {"CON", "COM5"};
    size_t n = sfi_of(&g_cur, false, sfi_buf);
    for (int i = 0; i < 2; i++) {
        char name[64];
        char file[32];
        snprintf(name, sizeof name, "C:\\SPELLJAM\\%s", devices[i]);
        snprintf(file, sizeof file, "%s_save.sav", devices[i]);
        b90_set(name);
        int16_t r = -1;
        CALL(r, save_game(b90));
        EXPECT_EQ_MSG(N(0), N(r), devices[i]);
        EXPECT_TRUE(save_file_is(file, img_cur, pty_cur, sfi_buf, n, &g_world.owners,
                                 g_world.enemy_crew_hp));
    }
    static const char *const files[] = {"DEFAULT.NAM", "CON_save.sav", "COM5_save.sav"};
    EXPECT_TRUE(listing(files, COUNT(files)));
    for (int i = 0; i < 2; i++) {
        char name[64];
        snprintf(name, sizeof name, "C:\\SPELLJAM\\%s.gsf", devices[i]);
        world_gsf_read(img_s1, &g_world);
        world_party_read(pty_s1, &g_party);
        b90_set(name);
        int16_t r = -1;
        CALL(r, load_game(b90));
        EXPECT_EQ_MSG(N(0), N(r), devices[i]);
        EXPECT_TRUE(world_is(img_cur));
        EXPECT_TRUE(party_is(pty_cur));
    }
}

// ---------------------------------------------------------------------------- the load cases

// LD-1: a load rewrites the World, the party and the current game; the dialog's buffer as given.
UTEST(disk, LD_1_load)
{
    CASE_BEGIN("ld1");
    ASSERT_TRUE(s1_put("S1", img_s1, &g_s1));
    load_prepare();
    b90_set("C:\\SPELLJAM\\S1.gsf");
    int16_t r = -1;
    CALL(r, load_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(loaded(img_s1, &g_s1, &g_s1.f[G_OPCREW], &dummy_items[1]));
    EXPECT_EQ(N(o_load.building[5][9]), N(g_world.owners.building[5][9]));
    // [DR-1.0.1 #173] CP_173 D-LD: ECHP's first and last entries e_load's.
    EXPECT_EQ(N(0x0900 + 120), N(g_world.enemy_crew_hp[120]));
    EXPECT_EQ(N(0x0900 + 143), N(g_world.enemy_crew_hp[143]));
    EXPECT_TRUE(split_anchors());
    EXPECT_TRUE(b90_is(want_b90));
}

// LD-2: an opcrew count of 0 keeps OPCREW.CRW.
UTEST(disk, LD_2_opcrew_zero)
{
    CASE_BEGIN("ld2");
    g_counted(&g_s1.f[G_OPCREW], LOAD + R_OPCREW, CHARACTER_SIZE, 0);
    ASSERT_TRUE(s1_put("S1", img_s1, &g_s1));
    load_prepare();
    b90_set("C:\\SPELLJAM\\S1.gsf");
    int16_t r = -1;
    CALL(r, load_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(loaded(img_s1, &g_s1, &g_cur.f[G_OPCREW], &dummy_items[1]));
}

// LD-3: combat_state 2 is not the combat branch's (== 1).
UTEST(disk, LD_3_combat_2)
{
    CASE_BEGIN("ld3");
    img_s1[GSF_COMBAT_STATE] = 2;
    ASSERT_TRUE(s1_put("S1", img_s1, &g_s1));
    load_prepare();
    b90_set("C:\\SPELLJAM\\S1.gsf");
    int16_t r = -1;
    CALL(r, load_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(loaded(img_s1, &g_s1, &g_s1.f[G_OPCREW], &dummy_items[1]));
}

// LD-4: travel_song 1, 2 and 3 load alike; [DR-1.0.1 #375] the music stopped at 2 alone (CP_375
// LD-1).
UTEST(disk, LD_4_travel_song)
{
    static const char *const leaves[3] = {"ld4_1", "ld4_2", "ld4_3"};
    for (int s = 1; s <= 3; s++) {
        CASE_BEGIN(leaves[s - 1]);
        img_s1[GSF_TRAVEL_SONG] = (uint8_t)s;
        ASSERT_TRUE(s1_put("S1", img_s1, &g_s1));
        load_prepare();
        b90_set("C:\\SPELLJAM\\S1.gsf");
        int16_t r = -1;
        CALL(r, load_game(b90));
        EXPECT_EQ(N(0), N(r));
        EXPECT_TRUE(loaded(img_s1, &g_s1, &g_s1.f[G_OPCREW], &dummy_items[1]));
        EXPECT_STREQ(s == 2 ? "stop" : "", rec_text()); // [DR-1.0.1 #375]
    }
}

// LD-5: SV-5's snapshot loaded back from g_sprintf_buf: the World and party saved, OPCREW.CRW kept
// (count 0), the buffer ending as "port70.rol". [DR-1.0.1 #339] TA-1.0.1.11 AD-6 (CP_339 §4):
// DEFAULT.CRW, DEFAULT.PIM and CREW.PIM keep the load save's bytes written before the load; the
// other files are the snapshot's.
static Game g_snap_kept;

UTEST(disk, LD_5_temp)
{
    CASE_BEGIN("ld5");
    gsb_set("temp.gsf");
    int16_t r = -1;
    CALL(r, save_game(g_sprintf_buf));
    ASSERT_EQ(N(0), N(r));
    world_gsf_read(img_s1, &g_world);
    world_party_read(pty_s1, &g_party);
    ASSERT_TRUE(game_write(fx.current, &g_s1, -1));
    g_sf3.quit_to_dos = 7;
    gsb_set("temp.gsf");
    m_rol_overlay(want_gsb);
    CALL(r, load_game(g_sprintf_buf));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(world_is(img_cur));
    EXPECT_TRUE(party_is(pty_cur));
    // [DR-1.0.1 #339] The three kept (CP_339 §4).
    g_snap_kept = g_cur;
    g_snap_kept.f[G_CRW] = g_s1.f[G_CRW];
    g_snap_kept.f[G_PIM] = g_s1.f[G_PIM];
    g_snap_kept.f[G_CREW_PIM] = g_s1.f[G_CREW_PIM];
    ASSERT_GT(N(g_s1.f[G_CRW].n), N(2));
    EXPECT_TRUE(current_is(&g_snap_kept, &g_s1.f[G_OPCREW]));
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
    EXPECT_TRUE(gsb_is(want_gsb));
}

// [DR-1.0.1 #339] LD-8 (TA-1.0.1.11 §4.3; GD-1.0.1 PD-7, AC-22; CP_339 §4): a save named TEMP in
// the save folder (TEMP_save.sav) arrives with its path and is an ordinary save: the World, the
// party and the full split, DEFAULT.CRW, DEFAULT.PIM and CREW.PIM among them, the dialog's buffer
// as given.
UTEST(disk, LD_8_save_named_temp)
{
    CASE_BEGIN("ld8");
    ASSERT_TRUE(s1_put("TEMP", img_s1, &g_s1));
    load_prepare();
    b90_set("C:\\SPELLJAM\\TEMP.gsf");
    int16_t r = -1;
    CALL(r, load_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(loaded(img_s1, &g_s1, &g_s1.f[G_OPCREW], &dummy_items[1]));
    EXPECT_TRUE(split_anchors());
    EXPECT_TRUE(b90_is(want_b90));
}

// LD-7: names of 95 characters load, of 96 fail with nothing changed.
UTEST(disk, LD_7_long_names)
{
    char name[128];
    CASE_BEGIN("ld7a");
    ASSERT_TRUE(s1_put("S123", img_s1, &g_s1));
    load_prepare();
    long_name(name, sizeof name, "S123.gsf");
    gsb_set(name);
    m_rol_overlay(want_gsb);
    int16_t r = -1;
    CALL(r, load_game(g_sprintf_buf));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(loaded(img_s1, &g_s1, &g_s1.f[G_OPCREW], &dummy_items[1]));
    EXPECT_TRUE(gsb_is(want_gsb));

    CASE_BEGIN("ld7b");
    ASSERT_TRUE(s1_put("S1234", img_s1, &g_s1));
    load_prepare();
    long_name(name, sizeof name, "S1234.gsf");
    gsb_set(name);
    CALL(r, load_game(g_sprintf_buf));
    EXPECT_EQ(N(7), N(r));
    EXPECT_TRUE(nothing_changed());
    EXPECT_TRUE(gsb_is(want_gsb));
}

// LF: [DR-1.0.1 #184] a missing file; 59 bytes; another magic; format_version 2; a changed CRC; a
// changed tag; an offset moved; a .PTY of sailor_count 3 over the .SFI's two blocks (each changed
// file sealed again with its own CRC-32, so that only the change is wrong); the empty name; the
// base-less C:\SPELLJAM\.gsf with a _save.sav there: 7, nothing changed (TA-1.0.1.7 §4.3, §4.4).
UTEST(disk, LF_failures)
{
    enum { MISSING, SHORT, MAGIC, VERSION, CRC, TAG, OFFSET, SAILORS, EMPTY, NO_BASE, ROWS };
    char leaf[16];
    for (int k = 0; k < ROWS; k++) {
        snprintf(leaf, sizeof leaf, "lf_%d", k);
        CASE_BEGIN(leaf);
        uint32_t fn = 0;
        uint8_t *f = s1_file(img_s1, &g_s1, &fn);
        ASSERT_TRUE(f != NULL);
        ASSERT_GT(N(fn), N(72 + WORLD_GSF_SIZE + PARTY_SIZE)); // [DR-1.0.1 #173]
        const char *name = "C:\\SPELLJAM\\S1.gsf";
        const char *rel = "S1_save.sav";
        size_t n = fn;
        bool reseal = true;
        switch (k) {
        case SHORT:
            n = 59;
            reseal = false;
            break;
        case MAGIC:
            f[0] = 'X';
            break;
        case VERSION:
            f[4] = 2;
            break;
        case CRC:
            f[fn - 1] ^= 0x01u;
            reseal = false;
            break;
        case TAG:
            f[8 + 12] = 'X';
            break;
        case OFFSET:
            put32(f + 8 + 12 + 4, le_u32(f + 8 + 12 + 4) + 1u);
            break;
        case SAILORS:
            put16(f + 68 + WORLD_GSF_SIZE + PTY_SAILOR_COUNT, 3); // [DR-1.0.1 #173]
            break;
        case EMPTY:
            name = "";
            break;
        case NO_BASE:
            name = "C:\\SPELLJAM\\.gsf";
            rel = "_save.sav";
            break;
        default:
            break;
        }
        if (reseal) {
            put32(f + fn - 4, persist_crc32(f, fn - 4));
        }
        bool written = k == MISSING || put(fx.save, rel, f, n);
        free(f);
        ASSERT_TRUE(written);
        load_prepare();
        gsb_set(name);
        int16_t r = -1;
        CALL(r, load_game(g_sprintf_buf));
        EXPECT_EQ_MSG(N(7), N(r), leaf);
        EXPECT_TRUE(nothing_changed());
        EXPECT_TRUE(gsb_is(want_gsb));
    }
}

// AP-1: a save right after a load writes back the save's spans byte for byte, the far pointers'
// bytes included (TA-1.0.1.5 AD-9), [DR-1.0.1 #184] and the loaded owners.
UTEST(disk, AP_1_pointers_back)
{
    CASE_BEGIN("ap1");
    ASSERT_TRUE(s1_put("S1", img_s1, &g_s1));
    load_prepare();
    b90_set("C:\\SPELLJAM\\S1.gsf");
    int16_t r = -1;
    CALL(r, load_game(b90));
    ASSERT_EQ(N(0), N(r));
    b90_set("C:\\SPELLJAM\\S2.gsf");
    CALL(r, save_game(b90));
    EXPECT_EQ(N(0), N(r));
    size_t n = sfi_of(&g_s1, false, sfi_buf);
    EXPECT_TRUE(save_file_is("S2_save.sav", img_s1, pty_s1, sfi_buf, n, &o_load, e_load));
}
// RS-1: space_reset puts g_sf3 at its program image.
UTEST(disk, RS_1_reset)
{
    g_sf3.quit_to_dos = 7;
    space_reset();
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
}

// ------------------------------------------------------- the installation rows ([DR-1.0.1 #226])

// SJPORT_GAME_DIR, the sandbox (NULL when unset).
static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static uint8_t save_block[SAVE_BYTES];
static uint8_t icon_own[ICON_RAW];
static uint8_t icon_enemy[ICON_RAW];

// A raw 2 x 2 image of colour c (MSH.md's header, then the pixels).
static uint8_t *icon_make(uint8_t *img, uint8_t c)
{
    memset(img, 0, 9);
    img[4] = 2;
    img[6] = 2;
    memset(img + 9, c, 4);
    return img;
}

// setup_skip's case on the installation (CP_226 §4 "Fixture"), as space.dialogs' run_engine: the
// sandbox the installation, lib_init(3), the identity font, a 320 x 200 target with an erase buffer
// filled with P (current), g_save_buffer a static block, the crafted icons.
static bool inst_setup_skip(const char *leaf, int skip)
{
    if (!setup_skip(leaf, skip)) {
        return false;
    }
    inst_used = true;
    if (!content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            tgt->bits[y * W + x] = pat(x, y);
        }
    }
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
    gui_set_colors(0xB0, 0xB5, 0xBA);
    g_mouse_present = 0;
    memset(save_block, 0xEE, sizeof save_block);
    g_save_buffer = save_block;
    g_sf3.icon_own_ship[0] = icon_make(icon_own, C_ICON_OWN);
    g_sf3.icon_enemy_ship[0] = icon_make(icon_enemy, C_ICON_ENEMY);
    return true;
}

#define INST_CASE(leaf)                                                                            \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(inst_setup_skip(leaf, -1));                                                    \
    } while (0)

// The panel of sysmenu_load chained to the travel buttons.
static bool panel_travel(void)
{
    sysmenu_load();
    if (g_panel_last_button == NULL || g_sf3.nspace_buttons == NULL ||
        g_sf3.combat_buttons == NULL) {
        return false;
    }
    g_panel_last_button->next = g_sf3.nspace_buttons;
    return true;
}

// img_s1's bytes the branches read: enemy_present, combat_state, docking, the saved enemy's
// picture and enemy_ship_type; the heading dot a sentinel.
static void s1_branches(uint8_t enemy, uint8_t combat, uint8_t docking, uint8_t picture,
                        uint8_t type)
{
    img_s1[GSF_ENEMY_PRESENT] = enemy;
    img_s1[GSF_COMBAT_STATE] = combat;
    img_s1[GSF_DOCKING] = docking;
    img_s1[GSF_ENEMY + SR_PICTURE] = picture;
    img_s1[GSF_ENEMY_SHIP_TYPE] = type;
    put16(img_s1 + GSF_HEADING_DOT, DOT_SENTINEL);
    put16(img_s1 + GSF_HEADING_DOT + 2, DOT_SENTINEL);
}

static int le16(const uint8_t *p) { return (int16_t)(uint16_t)(p[0] | p[1] << 8); }

// The sandbox's ART/<name>, host's block of *n bytes (a broken fixture without it).
static uint8_t *art_load(const char *name, size_t *n)
{
    char rel[REL_LEN];
    char path[PATH_LEN];
    snprintf(rel, sizeof rel, "ART/%s", name);
    join(path, game_dir(), rel);
    uint8_t *b = host_load_file(path, n);
    if (b == NULL || *n == 0) {
        exit(98);
    }
    return b;
}

// The game block's copies over want's enemy (GSF.md; CP_226 F-1, D-3): weapons the save's bytes,
// speed, maneuver, hull and maneuver_base from enemy_speed, enemy_maneuver, enemy_hull and
// enemy_maneuver.
static void want_restores(uint8_t *want, const uint8_t *img)
{
    uint8_t *rec = want + GSF_ENEMY;
    memcpy(rec + SR_WEAPONS, img + GSF_ENEMY + SR_WEAPONS, 4);
    rec[SR_SPEED] = img[GSF_ENEMY_SPEED];
    rec[SR_MANEUVER] = img[GSF_ENEMY_MANEUVER];
    memcpy(rec + SR_HULL, img + GSF_ENEMY_HULL, 2);
    rec[SR_MANEUVER_BASE] = img[GSF_ENEMY_MANEUVER];
}

// The heading dot combat_panel_setup leaves, (E1h, 1Eh), in want.
static void want_dot(uint8_t *want)
{
    put16(want + GSF_HEADING_DOT, 0xE1);
    put16(want + GSF_HEADING_DOT + 2, 0x1E);
}

// want = img with the enemy rebuilt as ship type (CP_226 §4 "The expectation"): SHIPS.SHI[type]'s
// bytes; each slot with an item its ITEMS.ITM record with both fired counters -10, flags | 40h and
// ac_magic the durability byte (TA-1.0.1.4 §4.3), an empty slot id 0 and the save's other bytes;
// then the copies; the dot for a combat row.
static void want_ship(uint8_t *want, const uint8_t *img, int type, bool combat)
{
    memcpy(want, img, WORLD_GSF_SIZE);
    size_t shi_n = 0;
    size_t itm_n = 0;
    uint8_t *shi = art_load("SHIPS.SHI", &shi_n);
    uint8_t *itm = art_load("ITEMS.ITM", &itm_n);
    if ((size_t)(type + 1) * SHIP_SIZE > shi_n) {
        exit(98);
    }
    uint8_t *rec = want + GSF_ENEMY;
    memcpy(rec, shi + (size_t)type * SHIP_SIZE, SHIP_SIZE);
    for (int s = 0; s < WEAPON_SLOTS; s++) {
        int item = le16(rec + SR_SLOTS + s * SR_SLOT_SIZE);
        uint8_t *it = want + GSF_ENEMY_ITEMS + (size_t)s * ITEM_SIZE;
        if (item == 0) {
            put16(it + IT_ID, 0);
            continue;
        }
        if (item < 0 || (size_t)(item + 1) * ITEM_SIZE > itm_n) {
            exit(98);
        }
        memcpy(it, itm + (size_t)item * ITEM_SIZE, ITEM_SIZE);
        it[IT_FIRED_SEC] = 0xF6;
        it[IT_FIRED_MIN] = 0xF6;
        it[IT_FLAGS] = (uint8_t)(it[IT_FLAGS] | 0x40u);
        it[IT_AC_MAGIC] = it[IT_DURABILITY];
    }
    host_free(shi);
    host_free(itm);
    want_restores(want, img);
    if (combat) {
        want_dot(want);
    }
}

// want = img with the citadel (CP_226 §4 EN-2, the literals): the record zero but hull_max 2000,
// picture 'b', tonnage 200, crew 70-80, type 63h, then the copies; the ten items' ids 0 with their
// other bytes kept; enemy_ship_type 0, enemy_obj.kind 6; the dot for a combat row.
static void want_citadel(uint8_t *want, const uint8_t *img, bool combat)
{
    memcpy(want, img, WORLD_GSF_SIZE);
    uint8_t *rec = want + GSF_ENEMY;
    memset(rec, 0, SHIP_SIZE);
    put16(rec + SR_HULL_MAX, 2000);
    put16(rec + SR_TONNAGE, 200);
    rec[SR_PICTURE] = PICTURE_CITADEL;
    rec[SR_CREW_MIN] = 70;
    rec[SR_CREW_MAX] = 80;
    rec[SR_TYPE] = 0x63;
    for (int s = 0; s < WEAPON_SLOTS; s++) {
        put16(want + GSF_ENEMY_ITEMS + (size_t)s * ITEM_SIZE + IT_ID, 0);
    }
    want[GSF_ENEMY_SHIP_TYPE] = 0;
    want[GSF_ENEMY_OBJ_KIND] = 6;
    want_restores(want, img);
    if (combat) {
        want_dot(want);
    }
}

// A block for an image slot.
static uint8_t *block(void)
{
    uint8_t *b = mem_alloc("image", 16);
    if (b == NULL) {
        exit(98);
    }
    return b;
}

// The sandbox's ART/<name>.MSH equal to the block's first bytes.
static bool image_is(const uint8_t *img, const char *name)
{
    if (img == NULL) {
        fprintf(stderr, "%s: no block\n", name);
        return false;
    }
    char file[REL_LEN];
    snprintf(file, sizeof file, "%s.MSH", name);
    size_t n = 0;
    uint8_t *b = art_load(file, &n);
    bool ok = memcmp(img, b, n) == 0;
    if (!ok) {
        fprintf(stderr, "%s: the block differs\n", name);
    }
    host_free(b);
    return ok;
}

// SHP<picture>S0-SHP<picture>S8 in [0]-[8].
static bool images_shp(int picture)
{
    bool ok = true;
    for (int i = 0; i < IMAGES; i++) {
        char name[16];
        snprintf(name, sizeof name, "SHP%dS%d", picture, i);
        ok = image_is(g_sf3.enemy_ship_images[i], name) && ok;
    }
    return ok;
}

// The nine images NULL from first to last.
static bool images_null(int first, int last)
{
    for (int i = first; i <= last; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            fprintf(stderr, "image %d is loaded\n", i);
            return false;
        }
    }
    return true;
}

// The combat branch's panel: the combat buttons after the panel, the dot (E1h, 1Eh), the clock
// running, no status box.
static bool combat_panel(void)
{
    bool ok = g_panel_last_button != NULL && g_sf3.combat_buttons != NULL &&
              g_panel_last_button->next == g_sf3.combat_buttons;
    ok = ok && g_world.heading_dot.x == 0xE1 && g_world.heading_dot.y == 0x1E;
    ok = ok && g_timer_suspended == 0 && g_gui_status_layer == NULL;
    if (!ok) {
        fprintf(stderr, "panel: dot (%d, %d), timer %d\n", g_world.heading_dot.x,
                g_world.heading_dot.y, g_timer_suspended);
    }
    return ok;
}

// The save S1 of img_s1 written and load_prepare; blocks in [0] and [8] (the others NULL) when
// asked, *b0 and *b8 them; *live the live blocks before those.
static bool load_ready(bool blocks, size_t *live, uint8_t **b0, uint8_t **b8)
{
    if (!s1_put("S1", img_s1, &g_s1)) {
        return false;
    }
    load_prepare();
    *live = mem_test_live();
    *b0 = blocks ? block() : NULL;
    *b8 = blocks ? block() : NULL;
    g_sf3.enemy_ship_images[0] = *b0;
    g_sf3.enemy_ship_images[8] = *b8;
    b90_set("C:\\SPELLJAM\\S1.gsf");
    return true;
}

// EN-1: the enemy's branch out of combat: SHIPS.SHI's type 6 (picture 63h, enemy_present 1) and
// type 11 (picture 61h, enemy_present FFh) rebuilt with the copies and the save's weapons bytes;
// C4's item loop to slot 9 (type 6's empty, type 11's ITEMS.ITM 55); the images untouched, the box
// gone with the screen still P (no draw: TA-1.0.1.8 AD-16), the buffer as given.
UTEST(disk, EN_1_enemy)
{
    static const struct {
        const char *leaf;
        uint8_t enemy, picture, type;
        int slot9;
    } rows[2] = {{"en1a", 1, 0x63, 6, 0}, {"en1b", 0xFF, 0x61, 11, 55}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        INST_CASE(rows[i].leaf);
        s1_branches(rows[i].enemy, 0, 0, rows[i].picture, rows[i].type);
        want_ship(img_want, img_s1, rows[i].type, false);
        size_t live = 0;
        uint8_t *b0 = NULL;
        uint8_t *b8 = NULL;
        ASSERT_TRUE(load_ready(false, &live, &b0, &b8));
        int16_t r = -1;
        CALL(r, load_game(b90));
        EXPECT_EQ(N(0), N(r));
        EXPECT_TRUE(loaded(img_want, &g_s1, &g_s1.f[G_OPCREW], g_world.game.enemy_weapons));
        EXPECT_EQ(N(rows[i].slot9), N(g_world.game.enemy.slots[9].item));
        EXPECT_EQ(N(0x0101), N(g_world.game.enemy.hull));
        EXPECT_EQ(N(3), N(g_world.game.enemy.speed));
        EXPECT_EQ(N(2), N(g_world.game.enemy.maneuver));
        EXPECT_EQ(N(2), N(g_world.game.enemy.maneuver_base));
        EXPECT_EQ(N(le_u32(img_s1 + GSF_ENEMY + SR_WEAPONS)), N(g_world.game.enemy.weapons));
        EXPECT_TRUE(images_null(0, IMAGES - 1));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_TRUE(split_anchors());
        EXPECT_TRUE(b90_is(want_b90));
    }
}

// EN-2: the saved picture 'b' rebuilds the citadel: its literals with the copies and the save's
// weapons bytes, the ten ids 0, enemy_ship_type 0, the object's kind 6; [0] CITADEL (its block
// freed), [8] kept.
UTEST(disk, EN_2_citadel)
{
    INST_CASE("en2");
    s1_branches(1, 0, 0, PICTURE_CITADEL, 6);
    want_citadel(img_want, img_s1, false);
    size_t live = 0;
    uint8_t *b0 = NULL;
    uint8_t *b8 = NULL;
    ASSERT_TRUE(load_ready(true, &live, &b0, &b8));
    int16_t r = -1;
    CALL(r, load_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(loaded(img_want, &g_s1, &g_s1.f[G_OPCREW], g_world.game.enemy_weapons));
    EXPECT_EQ(N(2000), N(g_world.game.enemy.hull_max));
    EXPECT_EQ(N(0x0101), N(g_world.game.enemy.hull));
    EXPECT_EQ(N(3), N(g_world.game.enemy.speed));
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_ship_type));
    EXPECT_EQ(N(6), N(g_world.dgroup.enemy_obj.kind));
    EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[0], "CITADEL"));
    EXPECT_TRUE(g_sf3.enemy_ship_images[8] == b8);
    EXPECT_TRUE(images_null(1, IMAGES - 2));
    EXPECT_EQ(N(live + 2), N(mem_test_live()));
    EXPECT_TRUE(b90_is(want_b90));
}

// EN-3: enemy_present 0 with the citadel's picture: no rebuild, the World the save's exactly,
// enemy.weapons_items the dummy, [0] untouched.
UTEST(disk, EN_3_no_enemy)
{
    INST_CASE("en3");
    s1_branches(0, 0, 0, PICTURE_CITADEL, 6);
    size_t live = 0;
    uint8_t *b0 = NULL;
    uint8_t *b8 = NULL;
    ASSERT_TRUE(load_ready(true, &live, &b0, &b8));
    int16_t r = -1;
    CALL(r, load_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(loaded(img_s1, &g_s1, &g_s1.f[G_OPCREW], &dummy_items[1]));
    EXPECT_TRUE(g_sf3.enemy_ship_images[0] == b0);
    EXPECT_TRUE(g_sf3.enemy_ship_images[8] == b8);
    EXPECT_EQ(N(live + 2), N(mem_test_live()));
}

// CB-1: in combat with an enemy, not docking, saved picture 200 (SHP200 is no file): the enemy
// rebuilt first (SHIPS.SHI's type 6, picture 5), so [0]-[8] are SHP5S0-SHP5S8; the blocks in [0]
// and [8] freed ([4] NULL skipped); the combat buttons chained, the dot; the World the model's.
UTEST(disk, CB_1_combat)
{
    INST_CASE("cb1");
    ASSERT_TRUE(panel_travel());
    s1_branches(1, 1, 0, 200, 6);
    want_ship(img_want, img_s1, 6, true);
    ASSERT_EQ(N(5), N(img_want[GSF_ENEMY + SR_PICTURE]));
    size_t live = 0;
    uint8_t *b0 = NULL;
    uint8_t *b8 = NULL;
    ASSERT_TRUE(load_ready(true, &live, &b0, &b8));
    int16_t r = load_game(b90);
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(images_shp(5));
    EXPECT_EQ(N(live + IMAGES), N(mem_test_live()));
    EXPECT_TRUE(combat_panel());
    EXPECT_TRUE(loaded(img_want, &g_s1, &g_s1.f[G_OPCREW], g_world.game.enemy_weapons));
    EXPECT_TRUE(b90_is(want_b90));
}

// [DR-1.0.1 #252] CB-4 (CP_226 F-2, D-2): CB-1's load. The branch's draws made again (the panel
// redrawn, the combat buttons drawn, combat_panel_setup) change no pixel outside the status box's
// rectangle, whose pixels the box's removal put back from before the branch: the branch drew each
// last (the audit's DEL-dcb7c00b, DEL-bc830488). The dispatcher, left with sentinel bounds, a
// default id 77 and an active control before the call, is reset on the screen's chain: a reset
// now changes no bound, and nothing is active, held or defaulted (DEL-f473626e).
UTEST(disk, CB_4_branch_drawn_and_reset)
{
    INST_CASE("cb4");
    ASSERT_TRUE(panel_travel());
    s1_branches(1, 1, 0, 200, 6);
    size_t live = 0;
    uint8_t *b0 = NULL;
    uint8_t *b8 = NULL;
    ASSERT_TRUE(load_ready(true, &live, &b0, &b8));
    g_gui_bounds_x1 = g_gui_bounds_y1 = g_gui_bounds_x2 = g_gui_bounds_y2 = 0x1234;
    g_gui_default_id = 77;
    g_gui_active = g_panel_last_button;
    int16_t r = load_game(b90);
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(combat_panel());
    int16_t b[4] = {g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2, g_gui_bounds_y2};
    GADGET *active = g_gui_active;
    uint16_t state = g_gui_state;
    int16_t def = g_gui_default_id;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    EXPECT_EQ(N(g_gui_bounds_x1), N(b[0]));
    EXPECT_EQ(N(g_gui_bounds_y1), N(b[1]));
    EXPECT_EQ(N(g_gui_bounds_x2), N(b[2]));
    EXPECT_EQ(N(g_gui_bounds_y2), N(b[3]));
    EXPECT_TRUE(active == NULL);
    EXPECT_EQ(N(0), N(state));
    EXPECT_EQ(N(-1), N(def));
    static uint8_t before[W * H];
    memcpy(before, tgt->bits, sizeof before);
    RECT box = g_gui_status_rect;
    button_panel_redraw();
    gui_redraw_buttons(g_sf3.combat_buttons);
    combat_panel_setup();
    int changed = 0;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            bool in_box = x >= box.x1 && x <= box.x2 && y >= box.y1 && y <= box.y2;
            changed += !in_box && before[y * W + x] != tgt->bits[y * W + x] ? 1 : 0;
        }
    }
    EXPECT_EQ(0, changed);
}

// CB-2: CB-1 with the saved picture 'b': [0] CITADEL, [1]-[8] NULL ([8]'s block freed and cleared:
// CP_226 F-4); the panel; the World the citadel's.
UTEST(disk, CB_2_citadel)
{
    INST_CASE("cb2");
    ASSERT_TRUE(panel_travel());
    s1_branches(1, 1, 0, PICTURE_CITADEL, 6);
    want_citadel(img_want, img_s1, true);
    size_t live = 0;
    uint8_t *b0 = NULL;
    uint8_t *b8 = NULL;
    ASSERT_TRUE(load_ready(true, &live, &b0, &b8));
    int16_t r = load_game(b90);
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[0], "CITADEL"));
    EXPECT_TRUE(images_null(1, IMAGES - 1));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_TRUE(combat_panel());
    EXPECT_TRUE(loaded(img_want, &g_s1, &g_s1.f[G_OPCREW], g_world.game.enemy_weapons));
}

// CB-3: CB-1 docking: the panel; [0] and [8] keep their blocks, the others NULL; no image loaded.
UTEST(disk, CB_3_docking)
{
    INST_CASE("cb3");
    ASSERT_TRUE(panel_travel());
    s1_branches(1, 1, 1, 200, 6);
    want_ship(img_want, img_s1, 6, true);
    size_t live = 0;
    uint8_t *b0 = NULL;
    uint8_t *b8 = NULL;
    ASSERT_TRUE(load_ready(true, &live, &b0, &b8));
    int16_t r = load_game(b90);
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(g_sf3.enemy_ship_images[0] == b0);
    EXPECT_TRUE(g_sf3.enemy_ship_images[8] == b8);
    EXPECT_TRUE(images_null(1, IMAGES - 2));
    EXPECT_EQ(N(live + 2), N(mem_test_live()));
    EXPECT_TRUE(combat_panel());
    EXPECT_TRUE(loaded(img_want, &g_s1, &g_s1.f[G_OPCREW], g_world.game.enemy_weapons));
}

// CB-4: in combat without an enemy, picture 0: no rebuild, SHP0S0-SHP0S8 for the save's picture;
// the panel; the World the save's with the dot.
UTEST(disk, CB_4_no_enemy)
{
    INST_CASE("cb4");
    ASSERT_TRUE(panel_travel());
    s1_branches(0, 1, 0, 0, 6);
    memcpy(img_want, img_s1, sizeof img_want);
    want_dot(img_want);
    size_t live = 0;
    uint8_t *b0 = NULL;
    uint8_t *b8 = NULL;
    ASSERT_TRUE(load_ready(false, &live, &b0, &b8));
    int16_t r = load_game(b90);
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(images_shp(0));
    EXPECT_EQ(N(live + IMAGES), N(mem_test_live()));
    EXPECT_TRUE(combat_panel());
    EXPECT_TRUE(loaded(img_want, &g_s1, &g_s1.f[G_OPCREW], &dummy_items[1]));
}

// CB-5: CB-1 from g_sprintf_buf: 0, the buffer C5's "port70.rol" over the name and nothing else, so
// no image's name was formed there (CP_226 F-5).
UTEST(disk, CB_5_sprintf_buf)
{
    INST_CASE("cb5");
    ASSERT_TRUE(panel_travel());
    s1_branches(1, 1, 0, 200, 6);
    size_t live = 0;
    uint8_t *b0 = NULL;
    uint8_t *b8 = NULL;
    ASSERT_TRUE(load_ready(true, &live, &b0, &b8));
    gsb_set("C:\\SPELLJAM\\S1.gsf");
    m_rol_overlay(want_gsb);
    int16_t r = load_game(g_sprintf_buf);
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(images_shp(5));
    EXPECT_TRUE(gsb_is(want_gsb));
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

// TRC-1: SV-1 then a load of the save it wrote, space_reset inside: save_game and load_game once,
// gui_status_box four times, ranked save_game < gui_status_box < load_game; the port-only
// space_reset and persist_write_all have no row.
UTEST(disk, TRC_1_functions)
{
    CASE_BEGIN("trc1");
    char dir[PATH_LEN];
    join(dir, fx.root, "trace");
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    b90_set("C:\\SPELLJAM\\S1.gsf");
    EXPECT_EQ(N(0), N(save_game(b90)));
    b90_set("C:\\SPELLJAM\\S1.gsf");
    EXPECT_EQ(N(0), N(load_game(b90)));
    space_reset();
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    join(path, dir, "functions.tsv");
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[3] = {"save_game", "gui_status_box", "load_game"};
    static const long calls_want[3] = {1, 4, 1};
    long prev = 0;
    for (int i = 0; i < 3; i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_EQ(N(calls_want[i]), N(calls));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    long calls = 0;
    long rank = 0;
    EXPECT_FALSE(trace_row(text, "space_reset", &calls, &rank));
    EXPECT_FALSE(trace_row(text, "persist_write_all", &calls, &rank));
    host_free(text);
}

// [DR-1.0.1 #226] TRC-2: CB-1's load, then CB-2's (the save S2) in one run: load_game keeps its
// row; the branches' callees ranked in their order of first call, each with its count.
UTEST(disk, TRC_2_branches)
{
    INST_CASE("trc2");
    ASSERT_TRUE(panel_travel());
    char dir[PATH_LEN];
    join(dir, fx.root, "trace");
    ASSERT_TRUE(host_make_dirs(dir));
    s1_branches(1, 1, 0, 200, 6);
    ASSERT_TRUE(s1_put("S1", img_s1, &g_s1));
    s1_branches(1, 1, 0, PICTURE_CITADEL, 6);
    ASSERT_TRUE(s1_put("S2", img_s1, &g_s1));
    trace_enable(dir);
    trace_begin_run("SF3");
    b90_set("C:\\SPELLJAM\\S1.gsf");
    EXPECT_EQ(N(0), N(load_game(b90)));
    b90_set("C:\\SPELLJAM\\S2.gsf");
    EXPECT_EQ(N(0), N(load_game(b90)));
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    join(path, dir, "functions.tsv");
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[] = {"load_game", "ship_load", "button_panel_redraw",
                                        "combat_panel_setup", "citadel_ship_load"};
    static const long calls_want[] = {2, 1, 2, 2, 1};
    long prev = 0;
    for (size_t i = 0; i < COUNT(order); i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_EQ_MSG(N(calls_want[i]), N(calls), order[i]);
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    host_free(text);
}

#endif

// ------------------------------------------------------------------------- the box cases (BX)

// Virtual time from here on (one-way): these cases stay last in the file (CP_131 R-1).

typedef struct BoxSeen {
    bool up;
    uint32_t probe;
} BoxSeen;

static BoxSeen bx_log[8];
static int bx_n;
static bool bx_muted;
static bool bx_last_up;
static uint8_t bx_ref[SCREEN];
static uint8_t bx_up_px[SCREEN];
static uint32_t (*bx_probe)(void);

// At each step of time: a status box come ("up", the screen copied) or gone, with the probe.
static void bx_observe(uint64_t now_ns, void *ctx)
{
    (void)now_ns;
    (void)ctx;
    bool up = g_gui_status_layer != NULL;
    if (bx_muted || up == bx_last_up) {
        return;
    }
    bx_last_up = up;
    if (bx_n < (int)COUNT(bx_log)) {
        bx_log[bx_n].up = up;
        bx_log[bx_n].probe = bx_probe != NULL ? bx_probe() : 0;
        if (up && bx_n == 0) {
            memcpy(bx_up_px, tgt->bits, SCREEN);
        }
    }
    bx_n++;
}

// A box case: the set-up in virtual time with the observer, then REF (muted): the pattern screen
// with the box of text, copied before its removal.
static bool bx_setup(const char *leaf, const char *text)
{
    if (!setup(leaf)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, bx_observe, NULL);
    bx_n = 0;
    bx_last_up = false;
    bx_probe = NULL;
    bx_muted = true;
    gui_status_box(text, 0x20, -0x46, 0);
    memcpy(bx_ref, tgt->bits, SCREEN);
    gui_status_box(NULL, 0x20, 0, 0);
    bx_muted = false;
    return g_gui_status_layer == NULL && screen_is_pattern();
}

// The log: the box up, showing REF, then gone; the probes at each.
static bool bx_up_gone(uint32_t at_up, uint32_t at_gone)
{
    bool ok = bx_n == 2 && bx_log[0].up && !bx_log[1].up;
    if (!ok) {
        fprintf(stderr, "box log: %d entries\n", bx_n);
        return false;
    }
    if (bx_log[0].probe != at_up || bx_log[1].probe != at_gone) {
        fprintf(stderr, "box probes %X, %X; expected %X, %X\n", (unsigned)bx_log[0].probe,
                (unsigned)bx_log[1].probe, (unsigned)at_up, (unsigned)at_gone);
        ok = false;
    }
    return same("the box's screen", bx_up_px, bx_ref, SCREEN) && ok;
}

// BX-1's probe: DEFAULT.NAM and [DR-1.0.1 #184] GAMES\S1_save.sav present.
static uint32_t probe_s1_files(void)
{
    static const char *const files[2] = {"DEFAULT.NAM", "GAMES\\S1_save.sav"};
    uint32_t bits = 0;
    for (int i = 0; i < 2; i++) {
        bits |= save_has(files[i]) ? 1u << i : 0u;
    }
    return bits;
}

// BX-2's probe: the TEMP.GSF entry named.
static uint32_t probe_temp(void) { return no_entry("TEMP.GSF") ? 0u : 1u; }

// BX-3's probe: g_world the old (1) or the loaded (4) image; DEFAULT.CRW the old (2) or the
// loaded (8) file.
static uint32_t probe_load(void)
{
    static uint8_t enc[WORLD_GSF_SIZE];
    world_gsf_write(&g_world, enc);
    uint32_t bits = 0;
    bits |= memcmp(enc, img_cur, WORLD_GSF_SIZE) == 0 ? 1u : 0u;
    bits |= memcmp(enc, img_s1, WORLD_GSF_SIZE) == 0 ? 4u : 0u;
    char path[PATH_LEN];
    join(path, fx.current, "DEFAULT.CRW");
    size_t n = 0;
    uint8_t *crw = host_load_file(path, &n);
    if (crw != NULL) {
        const GFile *old = &g_cur.f[G_CRW];
        const GFile *now = &g_s1.f[G_CRW];
        bits |= n == old->n && memcmp(crw, old->b, n) == 0 ? 2u : 0u;
        bits |= n == now->n && memcmp(crw, now->b, n) == 0 ? 8u : 0u;
        host_free(crw);
    }
    return bits;
}

// BX-1: SV-1's box, its files written between the box's coming and going.
UTEST(disk, BX_1_save)
{
    ASSERT_TRUE(bx_setup("bx1", "SAVING GAME..."));
    char games[PATH_LEN];
    join(games, fx.save, "GAMES");
    ASSERT_TRUE(host_make_dirs(games));
    bx_probe = probe_s1_files;
    b90_set("C:\\SPELLJAM\\GAMES\\S1.gsf");
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(bx_up_gone(0, 0x3));
}

// BX-2: SV-4's box.
UTEST(disk, BX_2_temp)
{
    ASSERT_TRUE(bx_setup("bx2", "PREPARING FOR COMBAT..."));
    bx_probe = probe_temp;
    b90_set("temp");
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(bx_up_gone(0, 1));
}

// BX-3: LD-1's box: the World and the current game change between its coming and going.
UTEST(disk, BX_3_load)
{
    ASSERT_TRUE(bx_setup("bx3", "LOADING GAME..."));
    ASSERT_TRUE(s1_put("S1", img_s1, &g_s1));
    load_prepare();
    bx_probe = probe_load;
    b90_set("C:\\SPELLJAM\\S1.gsf");
    int16_t r = -1;
    CALL(r, load_game(b90));
    EXPECT_EQ(N(0), N(r));
    EXPECT_TRUE(bx_up_gone(3, 0xC));
}

// BX-4: SV-11's failed save; BX-5: LF's missing file: the box up and gone, 7.
UTEST(disk, BX_4_save_failed)
{
    ASSERT_TRUE(bx_setup("bx4", "SAVING GAME..."));
    g_world.dgroup.combat_state = 1;
    b90_set("C:\\S1.gsf");
    int16_t r = -1;
    CALL(r, save_game(b90));
    EXPECT_EQ(N(7), N(r));
    EXPECT_TRUE(bx_up_gone(0, 0));
}

UTEST(disk, BX_5_load_failed)
{
    ASSERT_TRUE(bx_setup("bx5", "LOADING GAME..."));
    load_prepare();
    b90_set("C:\\SPELLJAM\\S1.gsf");
    int16_t r = -1;
    CALL(r, load_game(b90));
    EXPECT_EQ(N(7), N(r));
    EXPECT_TRUE(bx_up_gone(0, 0));
    EXPECT_TRUE(nothing_changed());
}

// ------------------------------------------------------------------------ exit paths (CTest)

#ifdef SPACE_DISK_EXITS

// Each case ends the process: CTest checks its exit code, its stderr and the files it left
// (tests/CMakeLists.txt). 99 means the exit did not come; 98 a broken fixture.

// [DR-1.0.1 #226] The exits' probe: the dot combat_panel_setup left, at the exit's shutdown.
static void exit_probe(void)
{
    fprintf(stderr, "dot %d %d\n", g_world.heading_dot.x, g_world.heading_dot.y);
}

// [DR-1.0.1 #226] A load of S1 in combat without an enemy, not docking, picture 200 (SHP200S0 is no
// file), on the installation with the travel panel (none when no_panel), over a complete current
// game without CAPLOG.LOG, which the split would write; "SKIPPED:" and 0 without the installation.
static void exit_combat(const char *leaf, const char *marker, bool no_panel)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!inst_setup_skip(leaf, G_LOG) || !panel_travel()) {
        exit(98);
    }
    s1_branches(0, 1, 0, 200, 6);
    if (!s1_put("S1", img_s1, &g_s1)) {
        exit(98);
    }
    shutdown_register(exit_probe, "probe");
    if (no_panel) {
        g_panel_last_button = NULL;
    }
    b90_set("C:\\SPELLJAM\\S1.gsf");
    fprintf(stderr, "%s ok\n", marker);
    (void)load_game(b90);
    fprintf(stderr, "returned\n");
}

// [DR-1.0.1 #226] X-1: the combat branch's error_exit(158h) after combat_panel_setup (its dot at
// the shutdown).
UTEST(disk_exit, X_1_combat_picture_200)
{
    (void)utest_result;
    exit_combat("x1", "X-1", false);
    exit(99);
}

// [DR-1.0.1 #226] X-2: X-1 with no panel: GD-1.0.1 RL-4's FATAL_PORT before the write through it.
UTEST(disk_exit, X_2_combat_no_panel)
{
    (void)utest_result;
    exit_combat("x2", "X-2", true);
    exit(99);
}

// A save without DEFAULT.CRW: persist_sfi_build's error exit before anything is written.
UTEST(disk_exit, X_4_save_crw_missing)
{
    (void)utest_result;
    if (!setup_skip("x4", G_CRW)) {
        exit(98);
    }
    b90_set("C:\\SPELLJAM\\S1.gsf");
    save_game(b90);
    exit(99);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_disk: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
