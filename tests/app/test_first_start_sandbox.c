// [DR-1.0.1 #59] app.first_start_sandbox (TA-1.0.1.2 §8, AD-9; TA-1.0.1.1 §4.10 step 4; TA-1.0.1
// §4.11; GD-1.0.1 RL-18, RL-19; coding plan CP_59 §4, D-12): the first start over SJ_decomp's
// sandbox makes the same save folder and current game, file by file, as the sandbox/save and
// sandbox/current of tools/port_scenario.py intro --no-run, which the CTest fixture
// app.first_start_driver (tests/app/first_start_driver.cmake) writes into FIRST_START_DRIVER_OUT.
//
// SJPORT_GAME_DIR names SJ_decomp's sandbox, never the GOG folder; without it the case skips with
// a message, which is no evidence. The first start writes only under SJPORT_TEST_SCRATCH, into
// SCRATCH/data, never a SJ_port_data folder (TA-1.0.1.2 AD-11). The comparison takes both trees
// whole: sorted relative paths with '/', exact names, a folder's ending with '/', each file's
// bytes.

// getenv is the C library's; MSVC's CRT asks for _dupenv_s, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "app/startup.h"
#include "engine/content/content.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#ifndef FIRST_START_DRIVER_OUT
#error "FIRST_START_DRIVER_OUT names the driver's sandbox folder (tests/CMakeLists.txt)"
#endif

#define SCRATCH SJPORT_TEST_SCRATCH

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_MAX_LEN 1024

// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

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
        size_t cap = s->cap == 0 ? 64 : s->cap * 2;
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

// Whether a holds a readable file rel.
static bool snap_has_file(const Snap *s, const char *rel)
{
    const SnapEntry *e = snap_find(s, rel);
    return e != NULL && !e->folder && e->data != NULL;
}

// Two snapshots with the same entries and, for files, the same readable bytes; the first
// difference is printed.
static bool snap_equal(const Snap *a, const Snap *b, const char *what)
{
    if (!a->ok || !b->ok) {
        fprintf(stderr, "%s: a tree could not be listed\n", what);
        return false;
    }
    size_t n = a->count < b->count ? a->count : b->count;
    for (size_t i = 0; i < n; i++) {
        const SnapEntry *x = &a->items[i];
        const SnapEntry *y = &b->items[i];
        if (strcmp(x->rel, y->rel) != 0 || x->folder != y->folder) {
            fprintf(stderr, "%s: entry %zu is %s in the first start, %s in the driver's\n", what, i,
                    x->rel, y->rel);
            return false;
        }
        if (!x->folder && (x->data == NULL || y->data == NULL || x->size != y->size ||
                           memcmp(x->data, y->data, x->size) != 0)) {
            fprintf(stderr, "%s: %s differs (%zu and %zu bytes)\n", what, x->rel, x->size, y->size);
            return false;
        }
    }
    if (a->count != b->count) {
        fprintf(stderr, "%s: %zu entries in the first start, %zu in the driver's\n", what, a->count,
                b->count);
        return false;
    }
    return true;
}

// ------------------------------------------------------------------------------------------ case

// D2: GD-1.0.1 RL-18's and RL-19's copies equal the driver's sandbox (TA-1.0.1.1 §4.10 step 4).
UTEST(first_start_sandbox, matches_driver)
{
    const char *game = getenv("SJPORT_GAME_DIR");
    if (game == NULL || game[0] == '\0') {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the comparison with the driver's sandbox did not "
                   "run");
    }
    char driver_save[PATH_MAX_LEN];
    char driver_current[PATH_MAX_LEN];
    join(driver_save, FIRST_START_DRIVER_OUT, "save");
    join(driver_current, FIRST_START_DRIVER_OUT, "current");
    // Missing: the fixture app.first_start_driver failed or did not run.
    ASSERT_EQ((int)host_path_kind(driver_save, NULL), (int)HOST_PATH_FOLDER);
    ASSERT_EQ((int)host_path_kind(driver_current, NULL), (int)HOST_PATH_FOLDER);

    char data[PATH_MAX_LEN];
    char save[PATH_MAX_LEN];
    char current[PATH_MAX_LEN];
    join(data, SCRATCH, "data");
    join(save, data, "save");
    join(current, data, "current");
    ASSERT_TRUE(host_remove_tree(SCRATCH));
    ASSERT_TRUE(content_set_installation(game));
    // [DR-1.0.1 #62] One call (coding plan CP_62 S5): app_first_start itself retries a removal or
    // rename that host refuses, such as the commit's folder rename while another process briefly
    // holds a fresh file (TA-1.0.1.2 §4.5.2 Retry, AD-18).
    const char *failed = "unset";
    ASSERT_TRUE(app_first_start(save, current, &failed));
    ASSERT_TRUE(failed == NULL);

    Snap ds = snap_take(driver_save);
    Snap dc = snap_take(driver_current);
    Snap ps = snap_take(save);
    Snap pc = snap_take(current);
    EXPECT_TRUE(ds.ok && dc.ok && ps.ok && pc.ok);
    EXPECT_GT(N(ds.count), N(0));
    EXPECT_GT(N(dc.count), N(0));
    EXPECT_TRUE(snap_has_file(&ds, "DEFAULT.NAM"));
    EXPECT_TRUE(snap_has_file(&ds, "S1.GSF"));
    EXPECT_TRUE(snap_has_file(&dc, "DEFAULT.PTY"));
    EXPECT_TRUE(snap_has_file(&dc, "STR6.INV"));
    EXPECT_GT(N(pc.count), N(0)); // [DR-1.0.1 #182] non-empty before the comparison
    EXPECT_TRUE(snap_equal(&pc, &dc, "current"));
    // [DR-1.0.1 #182] The save folder holds nothing of the installation's saves and DEFAULT.NAM,
    // which the DOS driver's save tree above shows it has (TA-1.0.1.7 §4.8, GD-1.0.1 RL-19).
    EXPECT_EQ((int)HOST_PATH_FOLDER, (int)host_path_kind(save, NULL));
    EXPECT_EQ(N(0), N(ps.count));
    snap_free(&ds);
    snap_free(&dc);
    snap_free(&ps);
    snap_free(&pc);
}

UTEST_MAIN()

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
