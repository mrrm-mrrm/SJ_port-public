// [DR-1.0.1 #59] app.first_start (TA-1.0.1.2 §4.5.2, §8, AD-9, AD-17; TA-1.0.1 §4.3, AD-10;
// GD-1.0.1 RL-18, RL-19, PD-60, FL-1 step 4; coding plan CP_59 §4): app_first_start on fake
// installations, suite first_start.
//
// Each case rebuilds SCRATCH/<case>: game, a fake installation in which every file holds its own
// relative path, as the case wrote it ('/' between folders), as its bytes, so copies are told
// apart by content; content_set_installation(game); and the places <case>/data/save and
// <case>/data/current. Nothing reads the sandbox, the registry or the GOG folder, nothing is
// written outside SJPORT_TEST_SCRATCH, and the data folder is <case>/data, never SJ_port_data
// (TA-1.0.1.2 AD-11): SJ_port_data appears only as a folder inside a fake installation (skips).
// Failures come from conditions on disk (CP_59 D-11): a file held open with the C library ("ab",
// Windows only, so SDL's read open and Windows' delete both fail; each hold is checked to make
// host_load_file fail first), a file in place of the data folder, a file at <save>, a missing
// installation. Trees are compared through a snapshot: sorted relative paths with '/', exact
// names, a folder's ending with '/', each file's whole bytes. Every expected set is asserted
// non-empty first, or its folder asserted present when it must be empty.
//
// [DR-1.0.1 #62] Coding plan CP_62 §4, D-7, D-8: each expected result comes from one call, since
// app_first_start itself retries a removal or rename that host refuses (TA-1.0.1.2 §4.5.2 Retry,
// AD-18), which absorbs another process briefly holding a fresh file (CP_59 R-4). This build runs
// in real time, so the retry's waits are real: the held cases run their retries out (about 10 s
// in all), and a transient on a just-written file is waited out. The inject_* cases fail host file
// operations through app/startup_test.h's countdown, each n in a fresh case root. Built a second
// time with FIRST_START_WAITS as test_app_first_start_waits, it adds the suite first_start_waits,
// which reads the waits in virtual time (TA-1.0.1.1 §4.1) over an installation with nothing to
// copy; CTest runs that build with --filter=first_start_waits.* only, since virtual time is
// one-way per process and would take away the other cases' real waits (CP_62 R-3).

// fopen is the C library's; MSVC's CRT asks for fopen_s, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "app/startup.h"
#include "app/startup_test.h"
#include "engine/content/content.h"
#include "engine/files/files.h"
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

#define SCRATCH SJPORT_TEST_SCRATCH

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_MAX_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

// ---------------------------------------------------------------------------------------- paths

static void join(char out[PATH_MAX_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_MAX_LEN, "%s/%s", dir, rel);
}

static char *copy_string(const char *s)
{
    size_t n = strlen(s) + 1;
    char *copy = malloc(n);
    if (copy != NULL) {
        memcpy(copy, s, n);
    }
    return copy;
}

// The ASCII upper case of s into out (the first start's names).
static void upper(char out[PATH_MAX_LEN], const char *s)
{
    size_t i = 0;
    for (; s[i] != '\0' && i + 1 < PATH_MAX_LEN; i++) {
        out[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 'a' + 'A') : s[i];
    }
    out[i] = '\0';
}

static int kind(const char *path) { return (int)host_path_kind(path, NULL); }

static int kind_in(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return kind(path);
}

// dir/rel written whole with text as its bytes, its folders made first.
static bool put(const char *dir, const char *rel, const char *text)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    char parent[PATH_MAX_LEN];
    snprintf(parent, sizeof parent, "%s", path);
    char *slash = strrchr(parent, '/');
    if (slash != NULL) {
        *slash = '\0';
        if (!host_make_dirs(parent)) {
            return false;
        }
    }
    return host_save_file(path, text, strlen(text));
}

// Whether dir/rel is a file of exactly text.
static bool holds(const char *dir, const char *rel, const char *text)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    bool same = data != NULL && size == strlen(text) && memcmp(data, text, size) == 0;
    host_free(data);
    return same;
}

// Whether host_load_file reads path.
static bool readable(const char *path)
{
    void *data = host_load_file(path, NULL);
    host_free(data);
    return data != NULL;
}

// path opened with the C library for appending, which SDL's read open and Windows' delete cannot
// share; NULL off Windows (the cases that hold skip there).
static FILE *hold(const char *path)
{
#ifdef _WIN32
    return fopen(path, "ab");
#else
    (void)path;
    return NULL;
#endif
}

// hold(path), checked to make host_load_file fail; NULL (released) when it does not.
static FILE *hold_unreadable(const char *path)
{
    FILE *h = hold(path);
    if (h != NULL && readable(path)) {
        fclose(h);
        h = NULL;
    }
    return h;
}

#ifdef _WIN32
#define SKIP_WITHOUT_HOLDS()
#else
#define SKIP_WITHOUT_HOLDS() UTEST_SKIP("held files need Windows' sharing rules")
#endif

// The number of entries directly in dir; -1 when it cannot be listed.
static bool count_one(const char *name, HostPathKind k, void *ctx)
{
    (void)name;
    (void)k;
    (*(int *)ctx)++;
    return true;
}

static int count_entries(const char *dir)
{
    int n = 0;
    return host_list_folder(dir, count_one, &n) ? n : -1;
}

// ------------------------------------------------------------------------------------ snapshots

typedef struct SnapEntry {
    char *rel;  /* '/' between folders; a folder's ends with '/' */
    char *data; /* a file's bytes; NULL for a folder or a file host_load_file cannot read */
    size_t size;
    bool folder;
} SnapEntry;

typedef struct Snap {
    SnapEntry *items;
    size_t count;
    size_t cap;
    bool ok; /* every folder listed and every allocation made */
} Snap;

// Takes rel and data; false, freeing both, when out of memory.
static bool snap_push(Snap *s, char *rel, bool folder, char *data, size_t size)
{
    if (rel == NULL) {
        host_free(data);
        return false;
    }
    if (s->count == s->cap) {
        size_t cap = s->cap == 0 ? 32 : s->cap * 2;
        SnapEntry *items = realloc(s->items, cap * sizeof *items);
        if (items == NULL) {
            free(rel);
            host_free(data);
            return false;
        }
        s->items = items;
        s->cap = cap;
    }
    s->items[s->count].rel = rel;
    s->items[s->count].data = data;
    s->items[s->count].size = size;
    s->items[s->count].folder = folder;
    s->count++;
    return true;
}

typedef struct SnapWalk {
    Snap *snap;
    const char *dir;
    const char *rel;
} SnapWalk;

static bool snap_walk(Snap *snap, const char *dir, const char *rel);

static bool snap_entry(const char *name, HostPathKind k, void *ctx)
{
    const SnapWalk *w = ctx;
    char path[PATH_MAX_LEN];
    char rel[PATH_MAX_LEN];
    join(path, w->dir, name);
    if (w->rel[0] == '\0') {
        snprintf(rel, sizeof rel, "%s", name);
    } else {
        snprintf(rel, sizeof rel, "%s/%s", w->rel, name);
    }
    if (k == HOST_PATH_FOLDER) {
        char folder[PATH_MAX_LEN];
        snprintf(folder, sizeof folder, "%s/", rel);
        return snap_push(w->snap, copy_string(folder), true, NULL, 0) &&
               snap_walk(w->snap, path, rel);
    }
    size_t size = 0;
    char *data = host_load_file(path, &size);
    return snap_push(w->snap, copy_string(rel), false, data, data != NULL ? size : 0);
}

static bool snap_walk(Snap *snap, const char *dir, const char *rel)
{
    SnapWalk w = {snap, dir, rel};
    return host_list_folder(dir, snap_entry, &w);
}

static int snap_cmp(const void *a, const void *b)
{
    return strcmp(((const SnapEntry *)a)->rel, ((const SnapEntry *)b)->rel);
}

// Everything below dir, sorted by relative path.
static Snap snap_take(const char *dir)
{
    Snap s;
    memset(&s, 0, sizeof s);
    s.ok = snap_walk(&s, dir, "");
    if (s.count > 1) {
        qsort(s.items, s.count, sizeof *s.items, snap_cmp);
    }
    return s;
}

static void snap_free(Snap *s)
{
    for (size_t i = 0; i < s->count; i++) {
        free(s->items[i].rel);
        host_free(s->items[i].data);
    }
    free(s->items);
    memset(s, 0, sizeof *s);
}

static const SnapEntry *snap_find(const Snap *s, const char *rel)
{
    for (size_t i = 0; i < s->count; i++) {
        if (strcmp(s->items[i].rel, rel) == 0) {
            return &s->items[i];
        }
    }
    return NULL;
}

static void snap_print(const Snap *s, const char *what)
{
    fprintf(stderr, "%s (%s, %zu entries):\n", what, s->ok ? "listed" : "NOT listed", s->count);
    for (size_t i = 0; i < s->count; i++) {
        fprintf(stderr, "  %s%s\n", s->items[i].rel,
                s->items[i].folder || s->items[i].data != NULL ? "" : " (unreadable)");
    }
}

// Two snapshots with the same entries and, for files, the same readable bytes.
static bool snap_equal(const Snap *a, const Snap *b)
{
    if (!a->ok || !b->ok || a->count != b->count) {
        return false;
    }
    for (size_t i = 0; i < a->count; i++) {
        const SnapEntry *x = &a->items[i];
        const SnapEntry *y = &b->items[i];
        if (strcmp(x->rel, y->rel) != 0 || x->folder != y->folder) {
            return false;
        }
        if (!x->folder && (x->data == NULL || y->data == NULL || x->size != y->size ||
                           memcmp(x->data, y->data, x->size) != 0)) {
            return false;
        }
    }
    return true;
}

// One expected entry: its relative path ('/' between folders, a folder's ending with '/') and,
// for a file, its bytes (the fake installation's path it came from); NULL for a folder.
typedef struct Expect {
    const char *rel;
    const char *bytes;
} Expect;

// Whether dir holds exactly the n entries of list.
static bool tree_is(const char *dir, const Expect *list, size_t n)
{
    Snap s = snap_take(dir);
    bool same = s.ok && s.count == n;
    for (size_t i = 0; same && i < n; i++) {
        const SnapEntry *e = snap_find(&s, list[i].rel);
        if (e == NULL) {
            same = false;
        } else if (list[i].bytes == NULL) {
            same = e->folder;
        } else {
            same = !e->folder && e->data != NULL && e->size == strlen(list[i].bytes) &&
                   memcmp(e->data, list[i].bytes, e->size) == 0;
        }
    }
    if (!same) {
        fprintf(stderr, "tree %s differs from its %zu expected entries\n", dir, n);
        snap_print(&s, dir);
    }
    snap_free(&s);
    return same;
}

// --------------------------------------------------------------------------------------- the case

typedef struct Case {
    char root[PATH_MAX_LEN];
    char game[PATH_MAX_LEN];
    char data[PATH_MAX_LEN];
    char save[PATH_MAX_LEN];
    char current[PATH_MAX_LEN];
    char save_new[PATH_MAX_LEN];
    char current_new[PATH_MAX_LEN];
    char missing[PATH_MAX_LEN];
} Case;

static Case cs;

// SCRATCH/name rebuilt with the fake installation of the n files (each holding its own path),
// set as the installation; the data folder is not made.
// [DR-1.0.1 #62] CP_62 S4: the test countdown is cleared first, so no case inherits one.
static bool setup(const char *name, const char *const *files, size_t n)
{
    app_startup_test_fail(0, 0);
    memset(&cs, 0, sizeof cs);
    join(cs.root, SCRATCH, name);
    join(cs.game, cs.root, "game");
    join(cs.data, cs.root, "data");
    join(cs.save, cs.data, "save");
    join(cs.current, cs.data, "current");
    snprintf(cs.save_new, sizeof cs.save_new, "%s.new", cs.save);
    snprintf(cs.current_new, sizeof cs.current_new, "%s.new", cs.current);
    join(cs.missing, cs.root, "missing");
    if (!host_remove_tree(cs.root) || !host_make_dirs(cs.game)) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if (!put(cs.game, files[i], files[i])) {
            return false;
        }
    }
    return content_set_installation(cs.game);
}

// No save folder, no current game and no staging folder.
static bool none_left(void)
{
    return kind(cs.save) == HOST_PATH_NONE && kind(cs.current) == HOST_PATH_NONE &&
           kind(cs.save_new) == HOST_PATH_NONE && kind(cs.current_new) == HOST_PATH_NONE;
}

// [DR-1.0.1 #182] The save folder after a first start: a folder holding nothing, whatever saves,
// DEFAULT.NAM or TORIL_FN.* the installation has (TA-1.0.1.7 §4.8, GD-1.0.1 RL-19).
static bool save_empty(void)
{
    return kind(cs.save) == (int)HOST_PATH_FOLDER && count_entries(cs.save) == 0;
}

// --------------------------------------------------------------------------------------- copies

// D-5's lists and their decoys (CP_59 §4 copies); [DR-1.0.1 #182] the saves are copied nowhere.
static const char *const copies_game[] = {
    // A: the 16 listed names (two in other letter cases), DEFAULT.* but DEFAULT.NAM, a stock file
    "DEFAULT.PTY",
    "DEFAULT.CRW",
    "DEFAULT.PIM",
    "CREW.PIM",
    "DEFAULT.CRG",
    "OP.CRG",
    "OPCREW.CRW",
    "TEMP.CRW",
    "PORT10.ROL",
    "PORT20.ROL",
    "PORT21.ROL",
    "PORT30.ROL",
    "PORT60.ROL",
    "PORT70.ROL",
    "caplog.log",
    "Prefs.Dat",
    "DEFAULT.GSF",
    "default.xyz",
    "DEFAULT",
    "STR3.INV",
    // C at the root: rule 4 and saves, the empty name and two dots among them
    "DEFAULT.NAM",
    "TORIL_FN.SFI",
    "TORIL_FN",
    "S1.GSF",
    "s1.pty",
    "S1.SFI",
    ".GSF",
    "A.B.GSF",
    // decoys: the installation's, hand-off files, near misses
    "OFFSET.DAT",
    "TEMP.GSF",
    "TEMP1.SF",
    "BOARD.CRW",
    "CAPLOG.TMP",
    "NOTES.TXT",
    "DEFAULTX.PTY",
    "STR.INV",
    // B: ART's stock files (STR3.INV is the root's), its other files
    "Art/STR3.INV",
    "Art/STR6.INV",
    "Art/str7.inv",
    "Art/DRY1.INV",
    "Art/WRH2.INV",
    "Art/ITEMS.ITM",
    "Art/STR1A.INV",
    "Art/S4.GSF",
    // C at depth, and what is not
    "sub/S2.GSF",
    "Sub/deep/s3.pty",
    "sub/DEFAULT.GSF",
    "sub/TEMP.SFI",
    "sub/x.txt",
    "sub/STR9.INV",
};

static const Expect copies_current[] = {
    {"DEFAULT.PTY", "DEFAULT.PTY"}, {"DEFAULT.CRW", "DEFAULT.CRW"}, {"DEFAULT.PIM", "DEFAULT.PIM"},
    {"CREW.PIM", "CREW.PIM"},       {"DEFAULT.CRG", "DEFAULT.CRG"}, {"OP.CRG", "OP.CRG"},
    {"OPCREW.CRW", "OPCREW.CRW"},   {"TEMP.CRW", "TEMP.CRW"},       {"PORT10.ROL", "PORT10.ROL"},
    {"PORT20.ROL", "PORT20.ROL"},   {"PORT21.ROL", "PORT21.ROL"},   {"PORT30.ROL", "PORT30.ROL"},
    {"PORT60.ROL", "PORT60.ROL"},   {"PORT70.ROL", "PORT70.ROL"},   {"CAPLOG.LOG", "caplog.log"},
    {"PREFS.DAT", "Prefs.Dat"},     {"DEFAULT.GSF", "DEFAULT.GSF"}, {"DEFAULT.XYZ", "default.xyz"},
    {"DEFAULT", "DEFAULT"},         {"STR3.INV", "STR3.INV"},       {"STR6.INV", "Art/STR6.INV"},
    {"STR7.INV", "Art/str7.inv"},   {"DRY1.INV", "Art/DRY1.INV"},   {"WRH2.INV", "Art/WRH2.INV"},
};

// RL-18, RL-19, PD-60, AD-9: the two lists, the root winning, names upper-cased, no hand-off file,
// the installation left as it was. [DR-1.0.1 #182] The save folder is made empty: none of the
// installation's saves (root, depth, empty name, two dots), DEFAULT.NAM or TORIL_FN.* is copied.
UTEST(first_start, copies)
{
    ASSERT_GT(N(COUNT(copies_current)), N(0));
    ASSERT_TRUE(setup("copies", copies_game, COUNT(copies_game)));
    Snap before = snap_take(cs.game);
    ASSERT_TRUE(before.ok);
    ASSERT_EQ(N(before.count), N(COUNT(copies_game) + 3)); // the files and Art/, sub/, sub/deep/

    const char *failed = "unset";
    // [DR-1.0.1 #62] One call: the retry is app_first_start's own (CP_62 S4).
    ASSERT_TRUE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);
    EXPECT_EQ(count_entries(cs.data), 2);
    EXPECT_EQ(kind(cs.save), (int)HOST_PATH_FOLDER);
    EXPECT_EQ(kind(cs.current), (int)HOST_PATH_FOLDER);
    EXPECT_TRUE(tree_is(cs.current, copies_current, COUNT(copies_current)));
    EXPECT_TRUE(save_empty()); // [DR-1.0.1 #182] its saves, DEFAULT.NAM, TORIL_FN* stay put

    Snap after = snap_take(cs.game);
    EXPECT_TRUE(snap_equal(&before, &after));
    snap_free(&before);
    snap_free(&after);
}

// AD-17: nothing in a folder named SJ_port_data, at any depth and in any letter case, is copied
// (a fake installation, no port binary, no real data folder: CP_59 R-8). [DR-1.0.1 #182] With
// the save set gone, neither are saves outside it: both folders stay empty.
UTEST(first_start, skips)
{
    static const char *const game[] = {
        "SJ_port_data/S5.GSF",
        "sub/sj_PORT_data/S6.GSF",
        "SJ_port_data/save/S8.GSF",
        "SJ_port_data/current/S9.PTY",
        "SJ_port_data/current/DEFAULT.PTY",
        "SJ_port_data.GSF",
        "sub/S7.GSF",
        "sj_port_data/deep/TORIL_FN.SFI",
    };
    ASSERT_TRUE(setup("skips", game, COUNT(game)));
    const char *failed = "unset";
    // [DR-1.0.1 #62] One call: the retry is app_first_start's own (CP_62 S4).
    ASSERT_TRUE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);
    EXPECT_TRUE(save_empty());
    EXPECT_EQ(kind(cs.current), (int)HOST_PATH_FOLDER);
    EXPECT_EQ(count_entries(cs.current), 0);
}

// D-5 against engine/files' rule 2: a root name is copied to the current game exactly when
// files_resolve sends it there (ART\<name> for ART's), and a hand-off name is copied nowhere.
UTEST(first_start, sets_agree_with_resolve)
{
    static const char *const root[] = {
        // rule 2's names and patterns
        "DEFAULT.PTY",
        "DEFAULT.CRW",
        "DEFAULT.PIM",
        "CREW.PIM",
        "DEFAULT.CRG",
        "OP.CRG",
        "OPCREW.CRW",
        "TEMP.CRW",
        "PORT10.ROL",
        "PORT20.ROL",
        "PORT21.ROL",
        "PORT30.ROL",
        "PORT60.ROL",
        "PORT70.ROL",
        "CAPLOG.LOG",
        "PREFS.DAT",
        "DEFAULT",
        "DEFAULT.GSF",
        "default.xyz",
        "DEFAULT.SFI",
        "STR3.INV",
        "DRY12.INV",
        "wrh0.inv",
        // near misses and other stores
        "DEFAULT.NAM",
        "DEFAULTX.PTY",
        "DEFAUL.PTY",
        "STR.INV",
        "STRA.INV",
        "STR3.IN",
        "XSTR3.INV",
        "TEMP.CR",
        "CREW.PIX",
        "PORT11.ROL",
        "OP.CR",
        "PREFS.DA",
        "TORIL_FN.SFI",
        "TORIL_FN",
        "S1.GSF",
        "OFFSET.DAT",
        "NOTES.TXT",
        "TEMP.SF",
        "TEMPX.SF",
        "TEMP2.SFX",
        // [DR-1.0.1 #184] no longer rule 3's (TA-1.0.1.7 §4.2)
        "TEMP.SJP",
        // rule 3
        "TEMP.GSF",
        "TEMP.PTY",
        "TEMP.SFI",
        "BOARD.CRW",
        "TTEMP.CRW",
        "CAPLOG.TMP",
        "TEMP1.SF",
        "TEMP23.SF",
        "TEMP2.SF",
    };
    static const char *const art[] = {
        "STR6.INV",  "dry1.inv",  "WRH2.INV", "STR10.INV",
        "ITEMS.ITM", "STR1A.INV", "S4.GSF",   "BOARD2.CRW",
    };
    // Constant sizes (no VLA: TA-1.0.1 AD-1), and their size_t values for the loops.
    enum { ROOT = COUNT(root), ART = COUNT(art) };
    const size_t root_n = ROOT;
    const size_t total_n = (size_t)ROOT + ART;
    const char *files[ROOT + ART];
    char art_paths[ART][PATH_MAX_LEN];
    for (size_t i = 0; i < root_n; i++) {
        files[i] = root[i];
    }
    for (size_t i = root_n; i < total_n; i++) {
        join(art_paths[i - root_n], "Art", art[i - root_n]);
        files[i] = art_paths[i - root_n];
    }
    ASSERT_TRUE(setup("sets_agree", files, total_n));
    char places_save[PATH_MAX_LEN];
    char places_current[PATH_MAX_LEN];
    join(places_save, cs.root, "places/save");
    join(places_current, cs.root, "places/current");
    FilesPlaces places = {places_save, places_current};
    files_set_places(&places);

    const char *failed = "unset";
    // [DR-1.0.1 #62] One call: the retry is app_first_start's own (CP_62 S4).
    ASSERT_TRUE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);

    int current_names = 0;
    int handoff_names = 0;
    int other_names = 0;
    for (size_t i = 0; i < total_n; i++) {
        bool in_art = i >= root_n;
        const char *name = in_art ? art[i - root_n] : root[i];
        char query[PATH_MAX_LEN];
        if (in_art) {
            snprintf(query, sizeof query, "ART\\%s", name);
        } else {
            snprintf(query, sizeof query, "%s", name);
        }
        FilesPlace place;
        ASSERT_EQ(N(files_resolve(query, &place)), N(FILES_OK));
        char up[PATH_MAX_LEN];
        upper(up, name);
        bool copied = holds(cs.current, up, files[i]);
        bool to_current = place.store == FILES_CURRENT;
        if (copied != to_current) {
            fprintf(stderr, "%s: copied to current %d, files_resolve's store %d\n", query,
                    (int)copied, (int)place.store);
        }
        EXPECT_EQ(N(copied), N(to_current));
        if (place.store == FILES_HANDOFF) {
            EXPECT_EQ(kind_in(cs.current, up), (int)HOST_PATH_NONE);
            EXPECT_EQ(kind_in(cs.save, up), (int)HOST_PATH_NONE);
            handoff_names++;
        }
        current_names += to_current ? 1 : 0;
        other_names += to_current || place.store == FILES_HANDOFF ? 0 : 1;
    }
    EXPECT_GT(current_names, 0);
    EXPECT_GT(handoff_names, 0);
    EXPECT_GT(other_names, 0);
    EXPECT_EQ(count_entries(cs.current), current_names);
    files_set_places(NULL);
}

// [DR-1.0.1 #62] An installation with nothing to copy, at file scope for the waits cases too
// (CP_62 §4).
static const char *const empty_game[] = {"OFFSET.DAT", "NOTES.TXT", "Art/ITEMS.ITM", "sub/x.txt"};

// D-7: an installation without a current-game or save file still gets both folders, empty.
// [DR-1.0.1 #62] One call, over empty_game (CP_62 S4).
UTEST(first_start, empty_installation)
{
    ASSERT_TRUE(setup("empty_installation", empty_game, COUNT(empty_game)));
    const char *failed = "unset";
    ASSERT_TRUE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);
    ASSERT_EQ(kind(cs.save), (int)HOST_PATH_FOLDER);
    ASSERT_EQ(kind(cs.current), (int)HOST_PATH_FOLDER);
    EXPECT_EQ(count_entries(cs.save), 0);
    EXPECT_EQ(count_entries(cs.current), 0);
    EXPECT_EQ(count_entries(cs.data), 2);
}

// The installation and expectations of the cases below.
static const char *const small_game[] = {
    "DEFAULT.PTY", "DEFAULT.NAM", "OP.CRG", "S1.GSF", "Art/STR6.INV", "Art/ITEMS.ITM", "sub/S2.GSF",
};
static const Expect small_current[] = {
    {"DEFAULT.PTY", "DEFAULT.PTY"},
    {"OP.CRG", "OP.CRG"},
    {"STR6.INV", "Art/STR6.INV"},
};

static bool setup_small(const char *name) { return setup(name, small_game, COUNT(small_game)); }

// Step 1: an earlier start's staging folders go and nothing of them reaches the final folders.
UTEST(first_start, leftovers)
{
    ASSERT_TRUE(setup_small("leftovers"));
    ASSERT_TRUE(put(cs.current_new, "OLD.TXT", "old"));
    ASSERT_TRUE(put(cs.save_new, "OLD.GSF", "old"));
    const char *failed = "unset";
    // [DR-1.0.1 #62] One call: the retry is app_first_start's own (CP_62 S4).
    ASSERT_TRUE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.save_new), (int)HOST_PATH_NONE);
    EXPECT_TRUE(tree_is(cs.current, small_current, COUNT(small_current)));
    EXPECT_TRUE(save_empty());
}

// RL-18: an earlier current game is replaced by exactly the installation's set.
UTEST(first_start, replaces_current)
{
    ASSERT_TRUE(setup_small("replaces_current"));
    ASSERT_TRUE(put(cs.current, "EXTRA.TXT", "extra"));
    ASSERT_TRUE(put(cs.current, "DEFAULT.PTY", "changed"));
    const char *failed = "unset";
    // [DR-1.0.1 #62] One call: the retry is app_first_start's own (CP_62 S4).
    ASSERT_TRUE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);
    EXPECT_TRUE(tree_is(cs.current, small_current, COUNT(small_current)));
    EXPECT_TRUE(save_empty());
}

// ------------------------------------------------------------------------------------- failures

// D-7, D-8, FL-1 step 4: each case fails one step and checks the folder reported (the caller's
// own pointer), what is left and the installation.

// 1. Step 1: a held leftover in <current>.new. Only it stays; after its release the next call,
// again a first start, succeeds.
UTEST(first_start, fail1_current_leftover_held)
{
    SKIP_WITHOUT_HOLDS();
    ASSERT_TRUE(setup_small("fail1"));
    ASSERT_TRUE(put(cs.current_new, "X", "x"));
    char x[PATH_MAX_LEN];
    join(x, cs.current_new, "X");
    FILE *h = hold_unreadable(x);
    ASSERT_TRUE(h != NULL);
    Snap before = snap_take(cs.game);

    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_EQ(kind(cs.save), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.current), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.save_new), (int)HOST_PATH_NONE);
    EXPECT_EQ(count_entries(cs.current_new), 1);
    EXPECT_EQ(kind(x), (int)HOST_PATH_FILE);
    fclose(h);
    Snap after = snap_take(cs.game);
    EXPECT_TRUE(snap_equal(&before, &after));
    snap_free(&before);
    snap_free(&after);

    failed = "unset";
    // [DR-1.0.1 #62] One call: the retry is app_first_start's own (CP_62 S4).
    EXPECT_TRUE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    EXPECT_TRUE(tree_is(cs.current, small_current, COUNT(small_current)));
    EXPECT_TRUE(save_empty());
}

// 2. Step 1: a held leftover in <save>.new: the save folder failed; only the leftover stays.
UTEST(first_start, fail2_save_leftover_held)
{
    SKIP_WITHOUT_HOLDS();
    ASSERT_TRUE(setup_small("fail2"));
    ASSERT_TRUE(put(cs.save_new, "X", "x"));
    char x[PATH_MAX_LEN];
    join(x, cs.save_new, "X");
    FILE *h = hold_unreadable(x);
    ASSERT_TRUE(h != NULL);

    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == cs.save);
    EXPECT_EQ(kind(cs.save), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.current), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    EXPECT_EQ(count_entries(cs.save_new), 1);
    EXPECT_EQ(kind(x), (int)HOST_PATH_FILE);
    fclose(h);
}

// 3. Step 2: the installation cannot be listed.
UTEST(first_start, fail3_no_installation)
{
    ASSERT_TRUE(setup_small("fail3"));
    ASSERT_FALSE(content_set_installation(cs.missing));
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_TRUE(none_left());
    EXPECT_EQ(kind(cs.data), (int)HOST_PATH_NONE);
}

// 4. Step 2: a file in place of the data folder, so <current>.new cannot be made; the file stays.
UTEST(first_start, fail4_data_is_file)
{
    ASSERT_TRUE(setup_small("fail4"));
    ASSERT_TRUE(put(cs.root, "data", "a file"));
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_EQ(kind(cs.data), (int)HOST_PATH_FILE);
    EXPECT_TRUE(holds(cs.root, "data", "a file"));
}

// One failing copy: name in the installation held, then the call; *failed must be expect and the
// installation as it was. *code: 0 passed, 1 no hold, 2 true, 3 another folder, 4 changed.
static bool fail_on_held_copy(const char *name, const char *expect, int *code)
{
    char path[PATH_MAX_LEN];
    join(path, cs.game, name);
    Snap before = snap_take(cs.game);
    FILE *h = hold_unreadable(path);
    *code = 1;
    if (h == NULL) {
        snap_free(&before);
        return false;
    }
    const char *failed = "unset";
    bool result = app_first_start(cs.save, cs.current, &failed);
    fclose(h);
    Snap after = snap_take(cs.game);
    *code = result ? 2 : failed != expect ? 3 : !snap_equal(&before, &after) ? 4 : 0;
    snap_free(&before);
    snap_free(&after);
    return *code == 0;
}

// 5. Step 2: a root current-game file cannot be read.
UTEST(first_start, fail5_root_held)
{
    SKIP_WITHOUT_HOLDS();
    ASSERT_TRUE(setup_small("fail5"));
    int code = 0;
    EXPECT_TRUE(fail_on_held_copy("DEFAULT.PTY", cs.current, &code));
    EXPECT_EQ(code, 0);
    EXPECT_TRUE(none_left());
}

// 6. Step 2: an ART stock file cannot be read.
UTEST(first_start, fail6_art_held)
{
    SKIP_WITHOUT_HOLDS();
    ASSERT_TRUE(setup_small("fail6"));
    int code = 0;
    EXPECT_TRUE(fail_on_held_copy("Art/STR6.INV", cs.current, &code));
    EXPECT_EQ(code, 0);
    EXPECT_TRUE(none_left());
}

// 7, 8. [DR-1.0.1 #182] A held save at depth and a held DEFAULT.NAM in the installation do not
// fail the first start: step 3 reads neither (TA-1.0.1.7 §4.8). The save folder is made empty.
UTEST(first_start, held_save_and_name_ignored)
{
    SKIP_WITHOUT_HOLDS();
    ASSERT_TRUE(setup_small("fail7_8"));
    char save_path[PATH_MAX_LEN];
    char name_path[PATH_MAX_LEN];
    join(save_path, cs.game, "sub/S2.GSF");
    join(name_path, cs.game, "DEFAULT.NAM");
    ASSERT_EQ(kind(save_path), (int)HOST_PATH_FILE);
    ASSERT_EQ(kind(name_path), (int)HOST_PATH_FILE);
    FILE *hs = hold_unreadable(save_path);
    ASSERT_TRUE(hs != NULL);
    FILE *hn = hold_unreadable(name_path);
    if (hn == NULL) {
        fclose(hs);
    }
    ASSERT_TRUE(hn != NULL);
    const char *failed = "unset";
    bool result = app_first_start(cs.save, cs.current, &failed);
    fclose(hn);
    fclose(hs);
    EXPECT_TRUE(result);
    EXPECT_TRUE(failed == NULL);
    EXPECT_TRUE(save_empty());
    EXPECT_TRUE(tree_is(cs.current, small_current, COUNT(small_current)));
}

// 9. Step 4: an earlier current game holding a held file cannot be removed. The held file stays,
// nothing else does; after its release the next call succeeds.
UTEST(first_start, fail9_current_held)
{
    SKIP_WITHOUT_HOLDS();
    ASSERT_TRUE(setup_small("fail9"));
    ASSERT_TRUE(put(cs.current, "HELD.TXT", "held"));
    char held[PATH_MAX_LEN];
    join(held, cs.current, "HELD.TXT");
    FILE *h = hold_unreadable(held);
    ASSERT_TRUE(h != NULL);

    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_EQ(kind(cs.save), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.save_new), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(held), (int)HOST_PATH_FILE);
    fclose(h);

    failed = "unset";
    // [DR-1.0.1 #62] One call: the retry is app_first_start's own (CP_62 S4).
    EXPECT_TRUE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);
    EXPECT_TRUE(tree_is(cs.current, small_current, COUNT(small_current)));
    EXPECT_TRUE(save_empty());
}

// 10. Step 4: a file at <save> refuses the last rename. The committed current game goes again,
// with both staging folders; the file stays.
// [DR-1.0.1 #62] One call (CP_62 S4): the refused rename runs its ten calls out (0.9 s of real
// waits), and a transient on the first rename or a removal of step 5 is the retry's to absorb.
UTEST(first_start, fail10_save_is_file)
{
    ASSERT_TRUE(setup_small("fail10"));
    ASSERT_TRUE(put(cs.current, "EXTRA.TXT", "extra"));
    ASSERT_TRUE(put(cs.data, "save", "a file"));
    const char *failed = "unset";
    bool result = app_first_start(cs.save, cs.current, &failed);
    EXPECT_FALSE(result);
    EXPECT_TRUE(failed == cs.save);
    EXPECT_EQ(kind(cs.current), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.save_new), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.save), (int)HOST_PATH_FILE);
    EXPECT_TRUE(holds(cs.data, "save", "a file"));
}

// --------------------------------------------------------------------------- the current game
// alone

// GD-1.0.1 RL-18, FL-1 step 4 (save_folder NULL): an existing save folder and a stale <save>.new
// are never touched; a success leaves the current game, a failure none.
typedef struct Alone {
    Snap save;
    Snap save_new;
} Alone;

static bool alone_setup(const char *name, Alone *alone)
{
    memset(alone, 0, sizeof *alone);
    if (!setup_small(name) || !put(cs.save, "S1.GSF", "kept 1") ||
        !put(cs.save, "SUB/S2.GSF", "kept 2") || !put(cs.save_new, "KEEP.GSF", "kept 3")) {
        return false;
    }
    alone->save = snap_take(cs.save);
    alone->save_new = snap_take(cs.save_new);
    return alone->save.ok && alone->save.count == 3 && alone->save_new.ok &&
           alone->save_new.count == 1;
}

// The save folder and <save>.new as they were; frees the snapshots.
static bool alone_untouched(Alone *alone)
{
    Snap save = snap_take(cs.save);
    Snap save_new = snap_take(cs.save_new);
    bool same = snap_equal(&alone->save, &save) && snap_equal(&alone->save_new, &save_new);
    snap_free(&save);
    snap_free(&save_new);
    snap_free(&alone->save);
    snap_free(&alone->save_new);
    return same;
}

UTEST(first_start, alone_success_missing)
{
    Alone alone;
    ASSERT_TRUE(alone_setup("alone_missing", &alone));
    const char *failed = "unset";
    // [DR-1.0.1 #62] One call: the retry is app_first_start's own (CP_62 S4).
    EXPECT_TRUE(app_first_start(NULL, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);
    EXPECT_TRUE(tree_is(cs.current, small_current, COUNT(small_current)));
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    EXPECT_TRUE(alone_untouched(&alone));
}

UTEST(first_start, alone_success_current_file)
{
    Alone alone;
    ASSERT_TRUE(alone_setup("alone_file", &alone));
    ASSERT_TRUE(put(cs.data, "current", "a plain file"));
    const char *failed = "unset";
    // [DR-1.0.1 #62] One call: the retry is app_first_start's own (CP_62 S4).
    EXPECT_TRUE(app_first_start(NULL, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);
    EXPECT_TRUE(tree_is(cs.current, small_current, COUNT(small_current)));
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    EXPECT_TRUE(alone_untouched(&alone));
}

UTEST(first_start, alone_fail_leftover_held)
{
    SKIP_WITHOUT_HOLDS();
    Alone alone;
    ASSERT_TRUE(alone_setup("alone_leftover", &alone));
    ASSERT_TRUE(put(cs.current_new, "X", "x"));
    char x[PATH_MAX_LEN];
    join(x, cs.current_new, "X");
    FILE *h = hold_unreadable(x);
    ASSERT_TRUE(h != NULL);
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(NULL, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_EQ(kind(cs.current), (int)HOST_PATH_NONE);
    EXPECT_EQ(count_entries(cs.current_new), 1);
    fclose(h);
    EXPECT_TRUE(alone_untouched(&alone));
}

UTEST(first_start, alone_fail_no_installation)
{
    Alone alone;
    ASSERT_TRUE(alone_setup("alone_no_installation", &alone));
    ASSERT_FALSE(content_set_installation(cs.missing));
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(NULL, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_EQ(kind(cs.current), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    EXPECT_TRUE(alone_untouched(&alone));
}

UTEST(first_start, alone_fail_root_held)
{
    SKIP_WITHOUT_HOLDS();
    Alone alone;
    ASSERT_TRUE(alone_setup("alone_root_held", &alone));
    char path[PATH_MAX_LEN];
    join(path, cs.game, "DEFAULT.PTY");
    FILE *h = hold_unreadable(path);
    ASSERT_TRUE(h != NULL);
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(NULL, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    fclose(h);
    EXPECT_EQ(kind(cs.current), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    EXPECT_TRUE(alone_untouched(&alone));
}

UTEST(first_start, alone_fail_current_held)
{
    SKIP_WITHOUT_HOLDS();
    Alone alone;
    ASSERT_TRUE(alone_setup("alone_current_held", &alone));
    ASSERT_TRUE(put(cs.data, "current", "a held file"));
    FILE *h = hold_unreadable(cs.current);
    ASSERT_TRUE(h != NULL);
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(NULL, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_EQ(kind(cs.current), (int)HOST_PATH_FILE);
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    fclose(h);
    EXPECT_TRUE(holds(cs.data, "current", "a held file"));
    EXPECT_TRUE(alone_untouched(&alone));
}

// ------------------------------------------------------------------------------------ arguments

// D-4: a NULL current game or an empty place touches nothing and reports that argument; failed
// may be NULL; trailing separators give the same folders.
UTEST(first_start, arguments)
{
    ASSERT_TRUE(setup_small("arguments"));
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, NULL, &failed));
    EXPECT_TRUE(failed == NULL);
    static const char empty[] = "";
    static const char slashes[] = "/\\/";
    failed = "unset";
    EXPECT_FALSE(app_first_start(empty, cs.current, &failed));
    EXPECT_TRUE(failed == empty);
    failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, slashes, &failed));
    EXPECT_TRUE(failed == slashes);
    EXPECT_EQ(kind(cs.data), (int)HOST_PATH_NONE);
    EXPECT_FALSE(app_first_start(NULL, NULL, NULL));

    // failed NULL on a failure (no installation) and on a success.
    ASSERT_FALSE(content_set_installation(cs.missing));
    EXPECT_FALSE(app_first_start(cs.save, cs.current, NULL));
    EXPECT_TRUE(none_left());
    ASSERT_TRUE(content_set_installation(cs.game));

    char save[PATH_MAX_LEN];
    char current[PATH_MAX_LEN];
    snprintf(save, sizeof save, "%s/", cs.save);
    snprintf(current, sizeof current, "%s\\\\", cs.current);
    // [DR-1.0.1 #62] One call: the retry is app_first_start's own (CP_62 S4).
    EXPECT_TRUE(app_first_start(save, current, NULL));
    EXPECT_EQ(count_entries(cs.data), 2);
    EXPECT_TRUE(tree_is(cs.current, small_current, COUNT(small_current)));
    EXPECT_TRUE(save_empty());
}

// ---------------------------------------------------------------------------- injected failures

// [DR-1.0.1 #62] TA-1.0.1.2 §4.5.2 Retry and Test support, §8 (coding plan CP_62 §4, D-1, D-3,
// D-4): host file operations failed through app/startup_test.h, in real time. On small_game with a
// save folder app_first_start counts, in order: 1 and 2 the removals of <current>.new and
// <save>.new (step 1); 3 the make of <current>.new and 4 to 6 its copies DEFAULT.PTY, OP.CRG and
// STR6.INV (step 2); 7 the make of <save>.new (step 3, [DR-1.0.1 #182] which copies nothing); 8
// the removal of <current>, 9 and 10 the renames (step 4). The current game alone: 1 the removal,
// 2 the make, 3 to 5 the copies, 6 the removal of <current>, 7 the rename. A real transient adds
// calls only at a removal or rename of fresh copies (9, 10 and step 5), which every injected n
// either comes before or is a retried operation whose expected result is true, so the
// expectations hold when the retry absorbs one.

// Both folders hold small_game's sets and no staging folder is left.
static bool small_done(void)
{
    return tree_is(cs.current, small_current, COUNT(small_current)) && save_empty() &&
           kind(cs.current_new) == (int)HOST_PATH_NONE && kind(cs.save_new) == (int)HOST_PATH_NONE;
}

// Each operation of a first start failed once in turn, n = 11 past the last: a removal or rename
// is retried to success, any other operation fails its step and leaves nothing (FL-1 step 4).
// [DR-1.0.1 #182] n = 10, the save folder's rename, is the last operation: failed and retried.
UTEST(first_start, inject_each_operation)
{
    ASSERT_GT(N(COUNT(small_current)), N(0));
    for (int n = 1; n <= 11; n++) {
        char name[64];
        snprintf(name, sizeof name, "inject_%d", n);
        ASSERT_TRUE(setup_small(name));
        app_startup_test_fail(n, 1);
        const char *failed = "unset";
        bool result = app_first_start(cs.save, cs.current, &failed);
        bool retried = n == 1 || n == 2 || n >= 8;
        bool ok = retried ? result && failed == NULL && small_done()
                          : !result && failed == (n <= 6 ? cs.current : cs.save) && none_left();
        if (!ok) {
            fprintf(stderr, "inject_each_operation: n = %d, result %d\n", n, (int)result);
        }
        EXPECT_TRUE(ok);
    }
}

// The same for the current game alone, n = 8 past the last; the save folder and a stale
// <save>.new stay as they were whatever happens, and a failure leaves no current game.
UTEST(first_start, inject_each_operation_alone)
{
    ASSERT_GT(N(COUNT(small_current)), N(0));
    for (int n = 1; n <= 8; n++) {
        char name[64];
        snprintf(name, sizeof name, "inject_alone_%d", n);
        Alone alone;
        ASSERT_TRUE(alone_setup(name, &alone));
        app_startup_test_fail(n, 1);
        const char *failed = "unset";
        bool result = app_first_start(NULL, cs.current, &failed);
        bool retried = n == 1 || n >= 6;
        bool ok = retried ? result && failed == NULL &&
                                tree_is(cs.current, small_current, COUNT(small_current)) &&
                                kind(cs.current_new) == (int)HOST_PATH_NONE
                          : !result && failed == cs.current &&
                                kind(cs.current) == (int)HOST_PATH_NONE &&
                                kind(cs.current_new) == (int)HOST_PATH_NONE;
        bool untouched = alone_untouched(&alone);
        if (!ok || !untouched) {
            fprintf(stderr, "inject_each_operation_alone: n = %d, result %d, untouched %d\n", n,
                    (int)result, (int)untouched);
        }
        EXPECT_TRUE(ok);
        EXPECT_TRUE(untouched);
    }
}

// Step 5's removal of <current>.new, which holds two fresh copies, refused once after the third
// copy failed: it is retried, so nothing is left (#59's review, note 2).
UTEST(first_start, inject_cleanup_after_copies)
{
    ASSERT_TRUE(setup_small("inject_cleanup"));
    app_startup_test_fail(6, 2);
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_TRUE(none_left());
}

// Step 4 removed an earlier current game, then the first rename was refused ten times: false with
// the current game, and neither the earlier current game nor anything else is left (FL-1 step 4;
// CP_59 R-1's last unreached path). The earlier current game is an empty folder: a file written
// into it moments before could be held at its removal, whose retry would take the injected calls.
UTEST(first_start, inject_rename_after_removal)
{
    ASSERT_TRUE(setup_small("inject_rename"));
    ASSERT_TRUE(host_make_dirs(cs.current));
    ASSERT_EQ(kind(cs.current), (int)HOST_PATH_FOLDER);
    app_startup_test_fail(9, 10); // [DR-1.0.1 #182] the first rename is now operation 9
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_TRUE(none_left());
}

#ifdef FIRST_START_WAITS

// ------------------------------------------------------------------------------ the waits
// [DR-1.0.1 #62] Suite first_start_waits, only in test_app_first_start_waits (coding plan CP_62
// D-7, §4): the retry's waits read in virtual time (TA-1.0.1.1 §4.1), TA-1.0.1.2 §8's nine 100-ms
// waits, the per-operation retry and step 5's. Each case enters virtual time in its setup over
// empty_game, so no file is copied and only empty folders are removed or renamed while the waits
// take no real time. On empty_game app_first_start counts: 1 and 2 the removals of <current>.new
// and <save>.new, 3 and 4 their makes, 5 the removal of <current>, 6 and 7 the renames; the
// current game alone: 1 the removal, 2 the make, 3 the removal of <current>, 4 the rename.

#define WAITS_MAX 16
#define WAIT_NS 100000000ULL

// The virtual times at which the observer ran, one per wait (host_advance_to_ns).
typedef struct Waits {
    uint64_t at[WAITS_MAX];
    int count;
    bool overflow;
} Waits;

static Waits waits;

static void waits_observe(uint64_t now_ns, void *ctx)
{
    (void)ctx;
    if (waits.count < WAITS_MAX) {
        waits.at[waits.count++] = now_ns;
    } else {
        waits.overflow = true;
    }
}

// setup over empty_game, then virtual time restarted at 0 with the observer.
static bool waits_setup(const char *name)
{
    static const HostDateTime waits_clock = {1992, 1, 1, 0, 0, 0, 0};
    memset(&waits, 0, sizeof waits);
    if (!setup(name, empty_game, COUNT(empty_game))) {
        return false;
    }
    host_use_virtual_time(&waits_clock, waits_observe, NULL);
    return true;
}

// Exactly n waits so far, the k-th at k x 100 ms.
static bool waits_are(int n)
{
    bool same = !waits.overflow && waits.count == n;
    for (int k = 0; same && k < n; k++) {
        same = waits.at[k] == (uint64_t)(k + 1) * WAIT_NS;
    }
    if (!same) {
        fprintf(stderr, "%d waits%s, %d expected:", waits.count,
                waits.overflow ? " (and more)" : "", n);
        for (int k = 0; k < waits.count; k++) {
            fprintf(stderr, " %llu", (unsigned long long)waits.at[k]);
        }
        fprintf(stderr, "\n");
    }
    return same;
}

// Whether path is a folder with nothing in it.
static bool empty_folder(const char *path)
{
    return kind(path) == (int)HOST_PATH_FOLDER && count_entries(path) == 0;
}

// The first commit rename refused nine times: its tenth call succeeds, after nine waits.
UTEST(first_start_waits, rename_refused_nine)
{
    ASSERT_TRUE(waits_setup("waits_nine"));
    app_startup_test_fail(6, 9);
    const char *failed = "unset";
    EXPECT_TRUE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == NULL);
    EXPECT_TRUE(empty_folder(cs.save));
    EXPECT_TRUE(empty_folder(cs.current));
    EXPECT_EQ(kind(cs.save_new), (int)HOST_PATH_NONE);
    EXPECT_EQ(kind(cs.current_new), (int)HOST_PATH_NONE);
    EXPECT_TRUE(waits_are(9));
}

// Refused ten times: its tenth result stands, step 5 cleans up, and there is no tenth wait.
UTEST(first_start_waits, rename_refused_ten)
{
    ASSERT_TRUE(waits_setup("waits_ten"));
    app_startup_test_fail(6, 10);
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_TRUE(none_left());
    EXPECT_TRUE(waits_are(9));
}

// Step 1's removal of <current>.new refused ten times: the current game failed.
UTEST(first_start_waits, step1_removal_refused_ten)
{
    ASSERT_TRUE(waits_setup("waits_step1"));
    app_startup_test_fail(1, 10);
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_TRUE(none_left());
    EXPECT_TRUE(waits_are(9));
}

// Each operation failed once in turn: a removal or rename waits once and succeeds, a make fails
// with no wait. n = 8, past the last, fails nothing; the countdown then spans calls, so the next
// call's first operation (a removal) is the one that fails, which also shows that the first call
// made exactly seven operations.
UTEST(first_start_waits, each_operation)
{
    for (int n = 1; n <= 8; n++) {
        char name[64];
        snprintf(name, sizeof name, "waits_each_%d", n);
        ASSERT_TRUE(waits_setup(name));
        app_startup_test_fail(n, 1);
        const char *failed = "unset";
        bool result = app_first_start(cs.save, cs.current, &failed);
        bool ok = false;
        if (n == 3 || n == 4) {
            ok =
                !result && failed == (n == 3 ? cs.current : cs.save) && waits_are(0) && none_left();
        } else {
            ok = result && failed == NULL && empty_folder(cs.save) && empty_folder(cs.current) &&
                 kind(cs.save_new) == (int)HOST_PATH_NONE &&
                 kind(cs.current_new) == (int)HOST_PATH_NONE && waits_are(n == 8 ? 0 : 1);
        }
        if (ok && n == 8) {
            failed = "unset";
            ok = app_first_start(NULL, cs.current, &failed) && failed == NULL &&
                 empty_folder(cs.current) && waits_are(1);
        }
        if (!ok) {
            fprintf(stderr, "each_operation: n = %d, result %d\n", n, (int)result);
        }
        EXPECT_TRUE(ok);
    }
}

// The current game alone, each operation failed once in turn (n = 5 past the last), beside an
// empty save folder and an empty <save>.new, which stay as they were.
UTEST(first_start_waits, each_operation_alone)
{
    for (int n = 1; n <= 5; n++) {
        char name[64];
        snprintf(name, sizeof name, "waits_alone_%d", n);
        ASSERT_TRUE(waits_setup(name));
        ASSERT_TRUE(host_make_dirs(cs.save));
        ASSERT_TRUE(host_make_dirs(cs.save_new));
        app_startup_test_fail(n, 1);
        const char *failed = "unset";
        bool result = app_first_start(NULL, cs.current, &failed);
        bool ok = false;
        if (n == 2) {
            ok = !result && failed == cs.current && waits_are(0) &&
                 kind(cs.current) == (int)HOST_PATH_NONE;
        } else {
            ok = result && failed == NULL && empty_folder(cs.current) && waits_are(n == 5 ? 0 : 1);
        }
        ok = ok && kind(cs.current_new) == (int)HOST_PATH_NONE && empty_folder(cs.save) &&
             empty_folder(cs.save_new);
        if (!ok) {
            fprintf(stderr, "each_operation_alone: n = %d, result %d\n", n, (int)result);
        }
        EXPECT_TRUE(ok);
    }
}

// Step 5's removals are retried: the make of <current>.new fails (operation 3), the removal of
// <current>.new is refused on all its ten calls (4 to 13, nine waits) without stopping the
// clean-up, and the removal of <save>.new is refused once (14, one wait) and succeeds (15).
UTEST(first_start_waits, cleanup_removals)
{
    ASSERT_TRUE(waits_setup("waits_cleanup"));
    app_startup_test_fail(3, 12);
    const char *failed = "unset";
    EXPECT_FALSE(app_first_start(cs.save, cs.current, &failed));
    EXPECT_TRUE(failed == cs.current);
    EXPECT_TRUE(none_left());
    EXPECT_TRUE(waits_are(10));
}

#endif

UTEST_MAIN()

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
