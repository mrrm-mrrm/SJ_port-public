// [DR-1.0.1 #129] persist.commit (TA-1.0.1.5 §4.4, §4.6, §8, AD-4, AD-5; GD-1.0.1 PD-25, AC-28;
// coding plan CP_129 §4, D-10): the all-or-nothing writer on scratch save folders.
//
// Each case removes SCRATCH/<case> at its start; each iteration of a case has its own folders
// SCRATCH/<case>/<k>/save and .../current, handed to files_set_places, so no set-up ever removes a
// file a scanner may hold. Files hold synthetic bytes: byte j of source s is (59s + 7j + 3) mod
// 256, so every source differs at every byte, and a file is "the first len bytes of source s".
//
// The expected outcome of a save is the test's own model of TA-1.0.1.5 §4.4 over an in-memory save
// folder (written from the TA's text, not from persist_write.c): the counted calls, the test
// support's rule (persist_test.h) and the file layer's refusals (a missing folder, a folder at a
// name, nothing to rename or remove). A save compares its result, the whole save folder (every
// file and folder, recursively, byte for byte, nothing more), the empty current game and
// persist_test_refused() with the model's; the plan's anchors are then asserted literally, so a
// model that mirrors a misreading fails them.
//
// TA-1.0.1.5 §8's rule for files written moments before: before each save, every file the save
// meets in step 1 (existing files, leftover backups, the files an earlier save wrote) is renamed
// away and back, each rename tried up to ten times 100 ms apart. A name the model expects removed
// by an undo's first part (a file step 2 created) is checked again likewise; when it stays, a
// scanner's hold refused its removal, which passes only when persist_test_refused() counts that
// refusal beyond the model's, and the name is then left out of the comparison.
//
// Built a second time with PERSIST_COMMIT_EXITS as test_persist_commit_exits, whose commit_exit
// cases end the process; CTest runs each through tests/app/expect_exit.cmake and matches its
// stderr. main refuses to run without SDL's dummy video driver, which keeps the fatal's box on
// stderr.
//
// [DR-1.0.1 #184] A save's one file NAME.GSF lies in the save folder as NAME_save.sav, its backup
// as NAME_save.bak (TA-1.0.1.7 §4.2, §4.4; coding plan CP_184 D-14): the lists' second file is
// GAMES\S1.GSF at those rels, and the slots that held the .PTY and the .SFI take names that are no
// save's part (GAMES\S1.DAT, GAMES\S1.LOG), their sizes kept so that every anchor's call keeps
// its number. The model's "existed" is files_access's: the stored file, or a folder under the
// game's name. The hand-off cases write TEMP.GSF with BOARD.CRW and TTEMP.CRW.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/files/files.h"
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
    CHUNK = 0xFFFF, /* the file layer's 16-bit count */
    M_MAX = 32,     /* a model folder's entries */
    LIST_MAX = 8,   /* a save's files in a case */
    LISTING_MAX = 64,
    TRIES = 10,
    TRY_NS = 100000000, /* 100 ms */

    // The synthetic sources.
    OLD_NAM = 1,
    OLD_GSF = 2,
    OLD_SFI = 3,
    OLD_X = 4,
    OLD_TEMP = 5,
    NEW_NAM = 11,
    NEW_GSF = 12,
    NEW_PTY = 13,
    NEW_SFI = 14,
    NEW_SJP = 15,
    NEW_X = 16,
    NEW_TEMP = 17,
    LEFT_NAM = 21,
    LEFT_PTY = 22
};

// ------------------------------------------------------------------------------------- helpers

// Byte j of source s.
static uint8_t synth(int s, size_t j)
{
    return (uint8_t)(59u * (unsigned)s + 7u * (unsigned)j + 3u);
}

// malloc's len bytes of source s (one byte for len 0, so that the block is never NULL).
static uint8_t *bytes_of(int s, uint32_t len)
{
    uint8_t *p = malloc(len > 0 ? len : 1u);
    if (p == NULL) {
        fprintf(stderr, "test_persist_commit: out of memory\n");
        exit(97);
    }
    for (uint32_t j = 0; j < len; j++) {
        p[j] = synth(s, j);
    }
    return p;
}

// dir and rel joined with '/', rel's '\' turned to '/'.
static void join(char out[PATH_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_LEN, "%s/%s", dir, rel);
    for (char *p = out; *p != '\0'; p++) {
        if (*p == '\\') {
            *p = '/';
        }
    }
}

static void wait_a_try(void) { host_sleep_until_ns(host_time_ns() + TRY_NS); }

// ------------------------------------------------------------------------------------- the model

typedef enum MKind { M_NONE, M_FILE, M_FOLDER } MKind;

// A file or folder of a save folder: rel as the save folder's, upper case, '\' between folders; a
// file holds the first len bytes of source src.
typedef struct MEntry {
    char rel[REL_LEN];
    MKind kind;
    int src;
    uint32_t len;
} MEntry;

typedef struct MFolder {
    MEntry e[M_MAX]; /* kind M_NONE: a free slot */
} MFolder;

// An entry of a case's literal folder; the arrays end with rel NULL.
typedef struct Init {
    const char *rel;
    MKind kind;
    int src;
    uint32_t len;
} Init;

// A file of a save's list: the name passed, its place in the save folder and its backup's (both
// the test's literals), its new bytes.
typedef struct LFile {
    const char *name;
    const char *rel;
    const char *backup;
    int src;
    uint32_t len;
} LFile;

// Names a save's undo removed (the model) or a hold kept (the real folder).
typedef struct Names {
    char rel[LIST_MAX][REL_LEN];
    int n;
} Names;

static bool names_has(const Names *names, const char *rel)
{
    for (int i = 0; names != NULL && i < names->n; i++) {
        if (strcmp(names->rel[i], rel) == 0) {
            return true;
        }
    }
    return false;
}

static void names_add(Names *names, const char *rel)
{
    if (names->n < LIST_MAX) {
        snprintf(names->rel[names->n++], REL_LEN, "%s", rel);
    }
}

static MEntry *m_find(MFolder *m, const char *rel)
{
    for (int i = 0; i < M_MAX; i++) {
        if (m->e[i].kind != M_NONE && strcmp(m->e[i].rel, rel) == 0) {
            return &m->e[i];
        }
    }
    return NULL;
}

// Whether rel's folder exists (the save folder itself always does).
static bool m_folder_of(MFolder *m, const char *rel)
{
    const char *last = strrchr(rel, '\\');
    if (last == NULL) {
        return true;
    }
    char parent[REL_LEN];
    snprintf(parent, sizeof parent, "%.*s", (int)(last - rel), rel);
    const MEntry *e = m_find(m, parent);
    return e != NULL && e->kind == M_FOLDER;
}

static MEntry *m_put(MFolder *m, const char *rel, MKind kind, int src, uint32_t len)
{
    MEntry *e = m_find(m, rel);
    for (int i = 0; e == NULL && i < M_MAX; i++) {
        if (m->e[i].kind == M_NONE) {
            e = &m->e[i];
        }
    }
    if (e == NULL) {
        fprintf(stderr, "test_persist_commit: model folder full\n");
        exit(97);
    }
    snprintf(e->rel, REL_LEN, "%s", rel);
    e->kind = kind;
    e->src = src;
    e->len = len;
    return e;
}

static void m_from(MFolder *m, const Init *init)
{
    memset(m, 0, sizeof *m);
    for (const Init *i = init; i->rel != NULL; i++) {
        m_put(m, i->rel, i->kind, i->src, i->len);
    }
}

// One save in the model: the setting (at, count), the calls so far, the refusals.
typedef struct MRun {
    MFolder *m;
    int at, count;
    int call, full;
    int refused;
    Names removed; /* the files step 2 created that the undo removed */
} MRun;

// TA-1.0.1.5 §4.6: from the at-th call, count calls in a row fail; for a negative count, the next
// -count opens 'w' and writes fail, every other call succeeding; at 0 sets none.
static bool m_injected(MRun *r, bool open_or_write)
{
    r->call++;
    if (r->at <= 0 || r->count == 0 || r->call < r->at) {
        return false;
    }
    if (r->count > 0) {
        return r->call < r->at + r->count;
    }
    if (open_or_write && r->full < -r->count) {
        r->full++;
        return true;
    }
    return false;
}

// DOS's rename: from a file, nothing at to, to's folder there.
static bool m_rename(MRun *r, const char *from, const char *to)
{
    if (m_injected(r, false)) {
        return false;
    }
    MEntry *e = m_find(r->m, from);
    if (e == NULL || e->kind != M_FILE || m_find(r->m, to) != NULL || !m_folder_of(r->m, to)) {
        r->refused++;
        return false;
    }
    snprintf(e->rel, REL_LEN, "%s", to);
    return true;
}

static bool m_remove(MRun *r, const char *rel)
{
    if (m_injected(r, false)) {
        return false;
    }
    MEntry *e = m_find(r->m, rel);
    if (e == NULL || e->kind != M_FILE) {
        r->refused++;
        return false;
    }
    e->kind = M_NONE;
    return true;
}

static bool m_read(MRun *r, const char *rel, int *src, uint32_t *len)
{
    if (m_injected(r, false)) {
        return false;
    }
    const MEntry *e = m_find(r->m, rel);
    if (e == NULL || e->kind != M_FILE) {
        r->refused++;
        return false;
    }
    *src = e->src;
    *len = e->len;
    return true;
}

// TA-1.0.1.5 AD-4: an open 'w' (a call), then a write (a call) per FFFFh bytes; an open fails under
// a missing folder or onto a folder.
static bool m_write(MRun *r, const char *rel, int src, uint32_t len, bool *opened)
{
    *opened = false;
    if (m_injected(r, true)) {
        return false;
    }
    const MEntry *at = m_find(r->m, rel);
    if ((at != NULL && at->kind == M_FOLDER) || !m_folder_of(r->m, rel)) {
        r->refused++;
        return false;
    }
    *opened = true;
    MEntry *e = m_put(r->m, rel, M_FILE, src, 0);
    for (uint32_t done = 0; done < len;) {
        uint32_t k = len - done < CHUNK ? len - done : CHUNK;
        if (m_injected(r, true)) {
            return false;
        }
        done += k;
        e->len = done;
    }
    return true;
}

// [DR-1.0.1 #184] The game's rel of a save's stored rel: <..>NAME_save.sav is <..>NAME.GSF and
// <..>NAME_save.bak <..>NAME.!GS; false for any other rel (CP_184 D-14).
static bool m_game_rel(const char *rel, char out[REL_LEN])
{
    static const char *const stored[2] = {"_save.sav", "_save.bak"};
    static const char *const game[2] = {".GSF", ".!GS"};
    size_t n = strlen(rel);
    for (int k = 0; k < 2; k++) {
        size_t m = strlen(stored[k]);
        if (n > m && strcmp(rel + n - m, stored[k]) == 0) {
            snprintf(out, REL_LEN, "%.*s%s", (int)(n - m), rel, game[k]);
            return true;
        }
    }
    return false;
}

// [DR-1.0.1 #184] files_access as the writer's pass 0 asks it (CP_184 D-2): anything at an
// unmapped rel; for a save's stored rel its file, or a folder under the game's name.
static bool m_existed(MFolder *m, const char *rel)
{
    const MEntry *e = m_find(m, rel);
    char game[REL_LEN];
    if (!m_game_rel(rel, game)) {
        return e != NULL;
    }
    const MEntry *g = m_find(m, game);
    return (e != NULL && e->kind == M_FILE) || (g != NULL && g->kind == M_FOLDER);
}

// TA-1.0.1.5 §4.4 over the save folder's files of the list.
static bool m_write_all(MRun *r, const LFile *l, int n)
{
    bool existed[LIST_MAX] = {false};
    bool aside[LIST_MAX] = {false};
    bool opened[LIST_MAX] = {false};
    for (int i = 0; i < n; i++) {
        existed[i] = m_existed(r->m, l[i].rel); // [DR-1.0.1 #184]
    }
    // 1. Set aside: a leftover backup removed, then the file renamed to its backup name; a failure
    // renames back those set aside so far.
    for (int i = 0; i < n; i++) {
        if (!existed[i]) {
            continue;
        }
        bool ok = m_find(r->m, l[i].backup) == NULL || m_remove(r, l[i].backup);
        if (!ok || !m_rename(r, l[i].rel, l[i].backup)) {
            for (int j = 0; j < i; j++) {
                if (aside[j]) {
                    m_rename(r, l[j].backup, l[j].rel);
                }
            }
            return false;
        }
        aside[i] = true;
    }
    // 2. Write each file whole; a failure's undo.
    for (int i = 0; i < n; i++) {
        if (m_write(r, l[i].rel, l[i].src, l[i].len, &opened[i])) {
            continue;
        }
        for (int j = 0; j < n; j++) {
            if (opened[j] && !existed[j] && m_remove(r, l[j].rel)) {
                names_add(&r->removed, l[j].rel);
            }
        }
        for (int j = 0; j < n; j++) {
            if (!aside[j]) {
                continue;
            }
            if (m_find(r->m, l[j].rel) == NULL) {
                m_rename(r, l[j].backup, l[j].rel);
                continue;
            }
            int src = 0;
            uint32_t len = 0;
            bool unused = false;
            if (!m_read(r, l[j].backup, &src, &len)) {
                continue; // the backup stays beside this step's file
            }
            if (m_write(r, l[j].rel, src, len, &unused)) {
                m_remove(r, l[j].backup);
            } else if (m_remove(r, l[j].backup) && !m_write(r, l[j].rel, src, len, &unused)) {
                m_write(r, l[j].backup, src, len, &unused); // failing too: the file is lost
            }
        }
        return false;
    }
    // 3. Clean.
    for (int i = 0; i < n; i++) {
        if (m_find(r->m, l[i].backup) != NULL) {
            m_remove(r, l[i].backup);
        }
    }
    return true;
}

// ------------------------------------------------------------------------------------- the folders

// One iteration: its folders and the model of its save folder.
typedef struct Iter {
    char root[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
    MFolder m;     /* equal to the real save folder after each checked save */
    MFolder start; /* the set-up's */
    Names held;    /* the last save's names a hold kept */
} Iter;

static char g_case[PATH_LEN];
static int g_iter;
static Iter it;

// The case's folder removed, the hand-off entries a save may name unnamed, no setting left.
// [DR-1.0.1 #184] BOARD.CRW and TTEMP.CRW are the hand-off cases' other names (CP_184 D-13).
static bool case_begin(const char *name)
{
    snprintf(g_case, sizeof g_case, "%s/%s", SCRATCH, name);
    g_iter = 0;
    persist_test_fail_at(0, 0);
    files_unlink("TEMP.GSF");
    files_unlink("BOARD.CRW");
    files_unlink("TTEMP.CRW");
    return host_remove_tree(g_case);
}

#define CASE_BEGIN(name) ASSERT_TRUE(case_begin(name))

// A new iteration's folders with init's folders and files, the places set, no object open.
static bool iter_begin(const Init *init)
{
    memset(&it, 0, sizeof it);
    g_iter++;
    snprintf(it.root, sizeof it.root, "%s/%d", g_case, g_iter);
    join(it.save, it.root, "save");
    join(it.current, it.root, "current");
    if (!host_make_dirs(it.save) || !host_make_dirs(it.current)) {
        return false;
    }
    m_from(&it.m, init);
    it.start = it.m;
    for (const Init *i = init; i->rel != NULL; i++) {
        char path[PATH_LEN];
        join(path, it.save, i->rel);
        if (i->kind == M_FOLDER) {
            if (!host_make_dirs(path)) {
                return false;
            }
            continue;
        }
        uint8_t *b = bytes_of(i->src, i->len);
        bool ok = host_save_file(path, b, i->len);
        free(b);
        if (!ok) {
            return false;
        }
    }
    FilesPlaces places = {it.save, it.current};
    files_set_places(&places);
    files_reset();
    return true;
}

#define ITER_BEGIN(init) ASSERT_TRUE(iter_begin(init))

// A real folder's entries, recursively.
typedef struct Listing {
    char rel[LISTING_MAX][REL_LEN];
    HostPathKind kind[LISTING_MAX];
    int n;
} Listing;

typedef struct ListCtx {
    Listing *out;
    const char *prefix;
} ListCtx;

static bool list_visit(const char *name, HostPathKind kind, void *ctx)
{
    ListCtx *c = ctx;
    if (c->out->n >= LISTING_MAX) {
        fprintf(stderr, "listing: too many entries\n");
        return false;
    }
    snprintf(c->out->rel[c->out->n], REL_LEN, "%s%s%s", c->prefix, c->prefix[0] != '\0' ? "\\" : "",
             name);
    c->out->kind[c->out->n] = kind;
    c->out->n++;
    return true;
}

static bool list_tree(const char *root, const char *rel, Listing *out)
{
    char path[PATH_LEN];
    if (rel[0] != '\0') {
        join(path, root, rel);
    } else {
        snprintf(path, sizeof path, "%s", root);
    }
    int first = out->n;
    ListCtx ctx = {out, rel};
    if (!host_list_folder(path, list_visit, &ctx)) {
        fprintf(stderr, "listing: %s cannot be listed\n", path);
        return false;
    }
    int last = out->n;
    for (int i = first; i < last; i++) {
        if (out->kind[i] == HOST_PATH_FOLDER && !list_tree(root, out->rel[i], out)) {
            return false;
        }
    }
    return true;
}

// Whether the real file at path holds the first len bytes of source src.
static bool real_file_is(const char *path, int src, uint32_t len)
{
    size_t size = 0;
    uint8_t *b = host_load_file(path, &size);
    if (b == NULL) {
        fprintf(stderr, "%s cannot be read\n", path);
        return false;
    }
    bool ok = size == len;
    if (!ok) {
        fprintf(stderr, "%s holds %zu bytes, expected %lu\n", path, size, (unsigned long)len);
    }
    for (size_t j = 0; ok && j < size; j++) {
        if (b[j] != synth(src, j)) {
            fprintf(stderr, "%s: byte %zu is %02X, expected source %d's\n", path, j, b[j], src);
            ok = false;
        }
    }
    host_free(b);
    return ok;
}

// The real save folder against want, names in skip left out: every entry, nothing more.
static bool save_folder_is(const MFolder *want_in, const Names *skip)
{
    MFolder want = *want_in;
    Listing ls;
    ls.n = 0;
    if (!list_tree(it.save, "", &ls)) {
        return false;
    }
    bool ok = true;
    for (int i = 0; i < ls.n; i++) {
        if (names_has(skip, ls.rel[i])) {
            continue;
        }
        const MEntry *e = m_find(&want, ls.rel[i]);
        HostPathKind kind = e == NULL             ? HOST_PATH_NONE
                            : e->kind == M_FOLDER ? HOST_PATH_FOLDER
                                                  : HOST_PATH_FILE;
        if (e == NULL || kind != ls.kind[i]) {
            fprintf(stderr, "save folder: %s is there, unexpected\n", ls.rel[i]);
            ok = false;
            continue;
        }
        char path[PATH_LEN];
        join(path, it.save, ls.rel[i]);
        if (e->kind == M_FILE && !real_file_is(path, e->src, e->len)) {
            ok = false;
        }
    }
    for (int i = 0; i < M_MAX; i++) {
        const MEntry *e = &want.e[i];
        if (e->kind == M_NONE || names_has(skip, e->rel)) {
            continue;
        }
        bool found = false;
        for (int k = 0; k < ls.n && !found; k++) {
            found = strcmp(ls.rel[k], e->rel) == 0;
        }
        if (!found) {
            fprintf(stderr, "save folder: %s is missing\n", e->rel);
            ok = false;
        }
    }
    return ok;
}

// The literal folder want (the anchors), the last save's held names left out.
static bool save_folder_literal(const Init *want)
{
    MFolder m;
    m_from(&m, want);
    return save_folder_is(&m, &it.held);
}

static bool current_empty(void)
{
    Listing ls;
    ls.n = 0;
    if (!list_tree(it.current, "", &ls)) {
        return false;
    }
    if (ls.n != 0) {
        fprintf(stderr, "current game: %s is there\n", ls.rel[0]);
    }
    return ls.n == 0;
}

// A host rename tried up to TRIES times, TRY_NS apart.
static bool rename_retried(const char *from, const char *to)
{
    for (int t = 0; t < TRIES; t++) {
        if (t > 0) {
            wait_a_try();
        }
        if (host_rename(from, to)) {
            return true;
        }
    }
    fprintf(stderr, "settle: %s stays held\n", from);
    return false;
}

// TA-1.0.1.5 §8: rel renamed away and back, so that no scanner's hold remains on it.
static bool settle(const char *rel)
{
    char path[PATH_LEN];
    char away[PATH_LEN];
    join(path, it.save, rel);
    snprintf(away, sizeof away, "%s~", path);
    return rename_retried(path, away) && rename_retried(away, path);
}

// Whether rel is gone, checked up to TRIES times, TRY_NS apart.
static bool gone_retried(const char *rel)
{
    char path[PATH_LEN];
    join(path, it.save, rel);
    for (int t = 0; t < TRIES; t++) {
        if (t > 0) {
            wait_a_try();
        }
        if (host_path_kind(path, NULL) == HOST_PATH_NONE) {
            return true;
        }
    }
    return false;
}

// The list of l's n files built through persist_add.
static bool list_build(PersistSave *save, const LFile *l, int n)
{
    memset(save, 0, sizeof *save);
    for (int i = 0; i < n; i++) {
        if (!persist_add(save, l[i].name, bytes_of(l[i].src, l[i].len), l[i].len)) {
            fprintf(stderr, "persist_add %s failed\n", l[i].name);
            return false;
        }
    }
    return true;
}

typedef struct Fail {
    int16_t at, count;
} Fail;

// One save of l's n files with the setting fail (NULL: none set), against the model; *result is
// persist_write_all's.
static bool save_check(const LFile *l, int n, const Fail *fail, bool *result)
{
    it.held.n = 0;
    *result = false;
    for (int i = 0; i < n; i++) {
        const MEntry *e = m_find(&it.m, l[i].rel);
        const MEntry *b = m_find(&it.m, l[i].backup);
        if ((e != NULL && e->kind == M_FILE && !settle(l[i].rel)) ||
            (b != NULL && b->kind == M_FILE && !settle(l[i].backup))) {
            return false;
        }
    }
    PersistSave save;
    if (!list_build(&save, l, n)) {
        persist_save_free(&save);
        return false;
    }
    if (fail != NULL) {
        persist_test_fail_at(fail->at, fail->count);
    }
    bool got = persist_write_all(&save);
    int refused = persist_test_refused();
    persist_save_free(&save);
    *result = got;

    MRun r;
    memset(&r, 0, sizeof r);
    r.m = &it.m;
    r.at = fail != NULL ? fail->at : 0;
    r.count = fail != NULL ? fail->count : 0;
    bool want = m_write_all(&r, l, n);

    bool ok = true;
    const char *tag = fail != NULL ? "" : " (no setting)";
    int at = fail != NULL ? fail->at : 0;
    int count = fail != NULL ? fail->count : 0;
    if (got != want) {
        fprintf(stderr, "save at %d count %d%s: result %d, model %d\n", at, count, tag, got, want);
        ok = false;
    }
    for (int i = 0; i < r.removed.n; i++) {
        if (!gone_retried(r.removed.rel[i])) {
            names_add(&it.held, r.removed.rel[i]);
        }
    }
    if (refused != r.refused + it.held.n) {
        fprintf(stderr, "save at %d count %d%s: refusals %d, model %d, held %d\n", at, count, tag,
                refused, r.refused, it.held.n);
        ok = false;
    }
    if (!save_folder_is(&it.m, &it.held) || !current_empty()) {
        fprintf(stderr, "save at %d count %d%s: folders differ\n", at, count, tag);
        ok = false;
    }
    return ok;
}

// ------------------------------------------------------------------------------------- scenarios

// Scenario C, in save_game's order (plan §4), and W-5's fifth file. [DR-1.0.1 #184] The save's
// one file at its stored rels; two files that are no save's part in the .PTY's and the .SFI's
// slots (CP_184 D-14).
static const LFile list_c[] = {
    {"default.nam", "DEFAULT.NAM", "DEFAULT.!NA", NEW_NAM, 60},
    {"C:\\SPELLJAM\\GAMES\\S1.GSF", "GAMES\\S1_save.sav", "GAMES\\S1_save.bak", NEW_GSF, 13329},
    {"C:\\SPELLJAM\\GAMES\\S1.DAT", "GAMES\\S1.DAT", "GAMES\\S1.!DA", NEW_PTY, 5290},
    {"C:\\SPELLJAM\\GAMES\\S1.LOG", "GAMES\\S1.LOG", "GAMES\\S1.!LO", NEW_SFI, 70000},
    {"C:\\SPELLJAM\\GAMES\\S1.SJP", "GAMES\\S1.SJP", "GAMES\\S1.!SJ", NEW_SJP, 3000},
};
// Scenario U: C, then a file whose folder is missing.
static const LFile list_u[] = {
    {"default.nam", "DEFAULT.NAM", "DEFAULT.!NA", NEW_NAM, 60},
    {"C:\\SPELLJAM\\GAMES\\S1.GSF", "GAMES\\S1_save.sav", "GAMES\\S1_save.bak", NEW_GSF, 13329},
    {"C:\\SPELLJAM\\GAMES\\S1.DAT", "GAMES\\S1.DAT", "GAMES\\S1.!DA", NEW_PTY, 5290},
    {"C:\\SPELLJAM\\GAMES\\S1.LOG", "GAMES\\S1.LOG", "GAMES\\S1.!LO", NEW_SFI, 70000},
    {"C:\\SPELLJAM\\NOPE\\S1.SJP", "NOPE\\S1.SJP", "NOPE\\S1.!SJ", NEW_SJP, 3000},
};
enum { C_FILES = 4, L_FILES = 3, U_FILES = 5 };

static const Init init_games[] = {{"GAMES", M_FOLDER, 0, 0}, {NULL, M_NONE, 0, 0}};
static const Init init_c[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};
// Scenario L: leftover backups of the record and of the .PTY, which does not exist.
static const Init init_l[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, OLD_NAM, 60},
    {"DEFAULT.!NA", M_FILE, LEFT_NAM, 7},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.!DA", M_FILE, LEFT_PTY, 9},
    {NULL, M_NONE, 0, 0},
};
static const Init want_c_new[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, NEW_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, NEW_GSF, 13329},
    {"GAMES\\S1.DAT", M_FILE, NEW_PTY, 5290},
    {"GAMES\\S1.LOG", M_FILE, NEW_SFI, 70000},
    {NULL, M_NONE, 0, 0},
};
static const Init want_l_new[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, NEW_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, NEW_GSF, 13329},
    {"GAMES\\S1.DAT", M_FILE, NEW_PTY, 5290},
    {NULL, M_NONE, 0, 0},
};
// F1-b, n 2 to 9: the record's leftover gone, the .PTY's kept.
static const Init want_l_step1[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.!DA", M_FILE, LEFT_PTY, 9},
    {NULL, M_NONE, 0, 0},
};

// ------------------------------------------------------------------------------------- anchors

// A1, A2: the record only under its backup name.
static const Init anchor_a1[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.!NA", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};
// A3, A5: the record 0 bytes, its backup old.
static const Init anchor_a3[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, NEW_NAM, 0},
    {"DEFAULT.!NA", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};
// A6: the record 0 bytes, its old bytes lost.
static const Init anchor_a6[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, NEW_NAM, 0},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};
// A7: the .PTY 0 bytes left.
static const Init anchor_a7[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.DAT", M_FILE, NEW_PTY, 0},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};
// A8: the new .PTY left, the record new and its backup old.
static const Init anchor_a8[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, NEW_NAM, 60},
    {"DEFAULT.!NA", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.DAT", M_FILE, NEW_PTY, 5290},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};
// A9: the record new beside its old backup; the .GSF 0 bytes beside its old backup.
static const Init anchor_a9[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, NEW_NAM, 60},
    {"DEFAULT.!NA", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, NEW_GSF, 0},
    {"GAMES\\S1_save.bak", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};
// U1: the record 0 bytes, its backup old (never opened 'w').
static const Init anchor_u1[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, NEW_NAM, 0},
    {"DEFAULT.!NA", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};
// U2: the record old, its backup old beside it.
static const Init anchor_u2[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, OLD_NAM, 60},
    {"DEFAULT.!NA", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};
// U3: the .SFI the old one's first 65,535 bytes, its backup old.
static const Init anchor_u3[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 65535},
    {"GAMES\\S1.!LO", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};
// U4: the .SFI new, the old one lost.
static const Init anchor_u4[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.LOG", M_FILE, NEW_SFI, 70000},
    {NULL, M_NONE, 0, 0},
};
// U5: the new .PTY left.
static const Init anchor_u5[] = {
    {"GAMES", M_FOLDER, 0, 0},
    {"DEFAULT.NAM", M_FILE, OLD_NAM, 60},
    {"GAMES\\S1_save.sav", M_FILE, OLD_GSF, 12000},
    {"GAMES\\S1.DAT", M_FILE, NEW_PTY, 5290},
    {"GAMES\\S1.LOG", M_FILE, OLD_SFI, 103301},
    {NULL, M_NONE, 0, 0},
};

typedef struct Anchor {
    int16_t at, count;
    const Init *want;
} Anchor;

static const Anchor anchors_c[] = {
    {2, 2, anchor_a1}, {4, 2, anchor_a1},  {5, 2, anchor_a3},
    {5, -2, init_c},   {5, -3, anchor_a3}, {5, -4, anchor_a6},
    {9, 2, anchor_a7}, {10, 3, anchor_a8}, {7, 3, anchor_a9},
};
static const Anchor anchors_u[] = {
    {17, 2, anchor_u1},  {18, 1, anchor_u2}, {26, 2, anchor_u3},
    {24, -3, anchor_u4}, {14, 1, anchor_u5},
};

// The anchor of (at, count), or NULL.
static const Init *anchor_of(const Anchor *a, size_t n, int16_t at, int16_t count)
{
    for (size_t i = 0; i < n; i++) {
        if (a[i].at == at && a[i].count == count) {
            return a[i].want;
        }
    }
    return NULL;
}

// One save of an iteration of init with the setting, its outcome against the model and, when
// (at, count) is an anchor, against it; *found counts the anchors met.
static bool save_with_anchor(const Init *init, const LFile *l, int n, Fail fail, bool want_result,
                             const Anchor *a, size_t na, int *found)
{
    bool result = false;
    if (!iter_begin(init) || !save_check(l, n, &fail, &result)) {
        return false;
    }
    if (result != want_result) {
        fprintf(stderr, "at %d count %d: result %d\n", fail.at, fail.count, result);
        return false;
    }
    const Init *anchor = anchor_of(a, na, fail.at, fail.count);
    if (anchor != NULL) {
        (*found)++;
        if (!save_folder_literal(anchor)) {
            fprintf(stderr, "at %d count %d: the anchor differs\n", fail.at, fail.count);
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------------------------- the list

// ADD-1: five adds, names copied, pointers and sizes kept.
UTEST(commit, ADD_1_five)
{
    PersistSave s;
    memset(&s, 0, sizeof s);
    uint8_t *kept[PERSIST_FILES_MAX];
    for (int i = 0; i < PERSIST_FILES_MAX; i++) {
        char name[16];
        snprintf(name, sizeof name, "F%d.DAT", i + 1);
        kept[i] = bytes_of(NEW_X + i, (uint32_t)(10 + i));
        ASSERT_TRUE(persist_add(&s, name, kept[i], (uint32_t)(10 + i)));
        name[1] = 'X'; // the list's copy stays
        ASSERT_EQ(N(i + 1), N(s.count));
    }
    for (int i = 0; i < PERSIST_FILES_MAX; i++) {
        char want[16];
        snprintf(want, sizeof want, "F%d.DAT", i + 1);
        EXPECT_STREQ(want, s.files[i].name);
        EXPECT_TRUE(s.files[i].bytes == kept[i]);
        EXPECT_EQ(N(10 + i), N(s.files[i].size));
    }
    EXPECT_STREQ("F5.DAT", s.files[4].name);
    EXPECT_EQ(N(14), N(s.files[4].size));
    persist_save_free(&s);
}

// ADD-2: the list full at 5.
UTEST(commit, ADD_2_full)
{
    PersistSave s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(persist_add(&s, "A.DAT", bytes_of(NEW_X, 4), 4));
    }
    ASSERT_EQ(N(4), N(s.count));
    EXPECT_TRUE(persist_add(&s, "E.DAT", bytes_of(NEW_X, 4), 4));
    EXPECT_EQ(N(5), N(s.count));
    EXPECT_FALSE(persist_add(&s, "F.DAT", bytes_of(NEW_X, 4), 4));
    EXPECT_EQ(N(5), N(s.count));
    persist_save_free(&s);
}

// ADD-3: names of 95 and 96 characters; NULL.
UTEST(commit, ADD_3_names)
{
    PersistSave s;
    memset(&s, 0, sizeof s);
    char name[PERSIST_NAME_SIZE + 1];
    memset(name, 'A', sizeof name);
    name[95] = '\0';
    EXPECT_TRUE(persist_add(&s, name, bytes_of(NEW_X, 4), 4));
    EXPECT_EQ(N(1), N(s.count));
    EXPECT_EQ(N(95), N(strlen(s.files[0].name)));
    name[95] = 'A';
    name[96] = '\0';
    EXPECT_FALSE(persist_add(&s, name, bytes_of(NEW_X, 4), 4));
    EXPECT_FALSE(persist_add(&s, NULL, bytes_of(NEW_X, 4), 4));
    EXPECT_EQ(N(1), N(s.count));
    persist_save_free(&s);
}

// ADD-4: NULL bytes.
UTEST(commit, ADD_4_null_bytes)
{
    PersistSave s;
    memset(&s, 0, sizeof s);
    ASSERT_TRUE(persist_add(&s, "A.DAT", bytes_of(NEW_X, 4), 4));
    EXPECT_FALSE(persist_add(&s, "B.DAT", NULL, 4));
    EXPECT_EQ(N(1), N(s.count));
    persist_save_free(&s);
}

// FREE-1: every file freed and emptied, twice, and an empty list.
UTEST(commit, FREE_1_free)
{
    PersistSave s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < PERSIST_FILES_MAX; i++) {
        ASSERT_TRUE(persist_add(&s, "A.DAT", bytes_of(NEW_X, 8), 8));
    }
    ASSERT_EQ(N(5), N(s.count));
    persist_save_free(&s);
    EXPECT_EQ(N(0), N(s.count));
    for (int i = 0; i < PERSIST_FILES_MAX; i++) {
        EXPECT_TRUE(s.files[i].bytes == NULL);
        EXPECT_EQ(N(0), N(s.files[i].size));
    }
    persist_save_free(&s);
    EXPECT_EQ(N(0), N(s.count));
    PersistSave empty;
    memset(&empty, 0, sizeof empty);
    persist_save_free(&empty);
    EXPECT_EQ(N(0), N(empty.count));
    persist_save_free(NULL);
}

// [DR-1.0.1 #135]
// ADD-5: a NULL save and a count of -1 refused, the list unchanged (a guard before it shows a
// write before its first file); a name copied whole over the longer one a freed list keeps
// (persist_save_free leaves the names).
UTEST(commit, ADD_5_refusals_and_reuse)
{
    static struct {
        PersistFile guard;
        PersistSave s;
    } g;
    memset(&g, 0, sizeof g);
    EXPECT_FALSE(persist_add(NULL, "A.DAT", bytes_of(NEW_X, 4), 4));
    g.s.count = -1;
    EXPECT_FALSE(persist_add(&g.s, "A.DAT", bytes_of(NEW_X, 4), 4));
    EXPECT_EQ(N(-1), N(g.s.count));
    EXPECT_EQ(N(0), N(g.guard.name[0]));
    EXPECT_TRUE(g.guard.bytes == NULL);
    g.s.count = 0;
    ASSERT_TRUE(persist_add(&g.s, "LONGNAME.DAT", bytes_of(NEW_X, 4), 4));
    persist_save_free(&g.s);
    ASSERT_TRUE(persist_add(&g.s, "AB.D", bytes_of(NEW_X, 4), 4));
    EXPECT_STREQ("AB.D", g.s.files[0].name);
    persist_save_free(&g.s);
}

// [DR-1.0.1 #135]
// FREE-2: a count of -1 frees nothing: the files as they were, the count 0.
UTEST(commit, FREE_2_negative_count)
{
    PersistSave s;
    memset(&s, 0, sizeof s);
    ASSERT_TRUE(persist_add(&s, "A.DAT", bytes_of(NEW_X, 8), 8));
    uint8_t *kept = s.files[0].bytes;
    s.count = -1;
    persist_save_free(&s);
    EXPECT_EQ(N(0), N(s.count));
    EXPECT_TRUE(s.files[0].bytes == kept);
    EXPECT_EQ(N(8), N(s.files[0].size));
    free(s.files[0].bytes); // no longer the list's
}

// ------------------------------------------------------------------------------------- the pack

// [DR-1.0.1 #184] TA-1.0.1.7 §4.3's persist_save_pack (CP_184 §4 PK-1 to PK-5, D-6): a save's
// three spans, valid for C5's checks: G of WORLD_GSF_SIZE bytes, P of PARTY_SIZE with sailor_count
// 0, S with counts 0/0/0, the party's items, the six .ROLs and a log length of 0.
enum {
    PK_G = 21,
    PK_P = 22,
    PK_S = 23,
    PK_S_SIZE = 6 + 160 * ITEM_SIZE + 6 * ROL_SIZE + 4,
    PK_FRAME = 72 + 132 + 48 /* [DR-1.0.1 #173] five sections, ECHP's 48 bytes */
};

static uint8_t *pk_span(int which, uint32_t len)
{
    uint8_t *b = bytes_of(which, len);
    if (which == PK_P && len >= 0x12) {
        b[0x10] = 0;
        b[0x11] = 0;
    }
    if (which == PK_S && len >= 10) {
        memset(b, 0, 6);
        memset(b + len - 4, 0, 4);
    }
    return b;
}

static void pk_world(World *w)
{
    memset(w, 0, sizeof *w);
    for (size_t i = 0; i < COUNT(w->owners.port); i++) {
        w->owners.port[i] = (uint16_t)(0x0300u + i);
        for (size_t j = 0; j < COUNT(w->owners.building[i]); j++) {
            w->owners.building[i][j] = (uint16_t)(0x4000u + 16u * i + j);
        }
    }
    // [DR-1.0.1 #173] The enemy crew table's entries 120-143 distinct (CP_173 §4).
    for (int i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        w->enemy_crew_hp[i] = (int16_t)(0x2200 + i);
    }
}

// The list's three save spans appended, G's under name.
static bool pk_add_save(PersistSave *s, const char *name, uint32_t g_len)
{
    return persist_add(s, name, pk_span(PK_G, g_len), g_len) &&
           persist_add(s, "C:\\SPELLJAM\\S1.PTY", pk_span(PK_P, PARTY_SIZE), PARTY_SIZE) &&
           persist_add(s, "C:\\SPELLJAM\\S1.SFI", pk_span(PK_S, PK_S_SIZE), PK_S_SIZE);
}

// Whether slot i of s holds the one file of the three spans and w's owners, under name,
// [DR-1.0.1 #173] and ECHP w's entries 120-143, read into a scratch table whose entries 0-119 keep
// their sentinel.
static bool pk_echp_is(const int16_t *got, const World *w)
{
    for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        int16_t want = k < WORLD_GSF_ENEMY_CREW_HP ? (int16_t)0x5A5A : w->enemy_crew_hp[k];
        if (got[k] != want) {
            fprintf(stderr, "enemy_crew_hp[%d] is %04X, expected %04X\n", k,
                    (unsigned)(uint16_t)got[k], (unsigned)(uint16_t)want);
            return false;
        }
    }
    return got[143] == w->enemy_crew_hp[143];
}

static bool pk_file_is(const PersistSave *s, int i, const char *name, const World *w)
{
    const PersistFile *f = &s->files[i];
    PersistSections sec;
    memset(&sec, 0, sizeof sec);
    WorldOwners o;
    memset(&o, 0, sizeof o);
    int16_t crew[WORLD_ENEMY_CREW_HP_SLOTS];
    memset(crew, 0x5A, sizeof crew);
    bool ok = f->bytes != NULL && strcmp(f->name, name) == 0 &&
              f->size == PK_FRAME + WORLD_GSF_SIZE + PARTY_SIZE + PK_S_SIZE &&
              persist_file_sections(f->bytes, f->size, &sec, &o, crew) &&
              sec.gsf_size == WORLD_GSF_SIZE && sec.pty_size == PARTY_SIZE &&
              sec.sfi_size == PK_S_SIZE && memcmp(&o, &w->owners, sizeof o) == 0 &&
              pk_echp_is(crew, w);
    uint8_t *g = pk_span(PK_G, WORLD_GSF_SIZE);
    uint8_t *pt = pk_span(PK_P, PARTY_SIZE);
    uint8_t *sf = pk_span(PK_S, PK_S_SIZE);
    ok = ok && memcmp(sec.gsf, g, WORLD_GSF_SIZE) == 0 && memcmp(sec.pty, pt, PARTY_SIZE) == 0 &&
         memcmp(sec.sfi, sf, PK_S_SIZE) == 0;
    free(g);
    free(pt);
    free(sf);
    if (!ok) {
        fprintf(stderr, "slot %d: not the packed file of %s\n", i, name);
    }
    return ok;
}

static bool pk_cleared(const PersistSave *s, int i)
{
    return s->files[i].bytes == NULL && s->files[i].size == 0 && s->files[i].name[0] == '\0';
}

UTEST(commit, PK_pack)
{
    static World w;
    pk_world(&w);
    // PK-1: [NAM, G, P, S]: the record untouched, the one file in G's slot, two slots cleared.
    PersistSave s;
    memset(&s, 0, sizeof s);
    ASSERT_TRUE(persist_add(&s, "default.nam", bytes_of(NEW_NAM, 60), 60));
    ASSERT_TRUE(pk_add_save(&s, "C:\\SPELLJAM\\S1.GSF", WORLD_GSF_SIZE));
    uint8_t *nam = s.files[0].bytes;
    ASSERT_EQ(N(4), N(s.count));
    EXPECT_TRUE(persist_save_pack(&s, &w));
    EXPECT_EQ(N(2), N(s.count));
    EXPECT_TRUE(s.files[0].bytes == nam);
    EXPECT_EQ(N(60), N(s.files[0].size));
    EXPECT_STREQ("default.nam", s.files[0].name);
    EXPECT_TRUE(pk_file_is(&s, 1, "C:\\SPELLJAM\\S1.GSF", &w));
    EXPECT_TRUE(pk_cleared(&s, 2));
    EXPECT_TRUE(pk_cleared(&s, 3));
    persist_save_free(&s);

    // PK-2: [G, P, S], temp's list.
    memset(&s, 0, sizeof s);
    ASSERT_TRUE(pk_add_save(&s, "temp.gsf", WORLD_GSF_SIZE));
    EXPECT_TRUE(persist_save_pack(&s, &w));
    EXPECT_EQ(N(1), N(s.count));
    EXPECT_TRUE(pk_file_is(&s, 0, "temp.gsf", &w));
    EXPECT_TRUE(pk_cleared(&s, 1));
    EXPECT_TRUE(pk_cleared(&s, 2));
    persist_save_free(&s);

    // PK-4: [A, B, G, P, S]: the last three packed, A and B untouched.
    memset(&s, 0, sizeof s);
    ASSERT_TRUE(persist_add(&s, "A.DAT", bytes_of(NEW_X, 7), 7));
    ASSERT_TRUE(persist_add(&s, "B.DAT", bytes_of(NEW_X + 1, 8), 8));
    ASSERT_TRUE(pk_add_save(&s, "S2.GSF", WORLD_GSF_SIZE));
    uint8_t *a = s.files[0].bytes;
    uint8_t *b = s.files[1].bytes;
    ASSERT_EQ(N(PERSIST_FILES_MAX), N(s.count));
    EXPECT_TRUE(persist_save_pack(&s, &w));
    EXPECT_EQ(N(3), N(s.count));
    EXPECT_TRUE(s.files[0].bytes == a && s.files[0].size == 7);
    EXPECT_TRUE(s.files[1].bytes == b && s.files[1].size == 8);
    EXPECT_STREQ("A.DAT", s.files[0].name);
    EXPECT_STREQ("B.DAT", s.files[1].name);
    EXPECT_TRUE(pk_file_is(&s, 2, "S2.GSF", &w));
    EXPECT_TRUE(pk_cleared(&s, 3));
    EXPECT_TRUE(pk_cleared(&s, 4));
    persist_save_free(&s);

    // PK-3: counts -1, 0, 2 and 6, NULL list and world: false, the list as it was.
    memset(&s, 0, sizeof s);
    ASSERT_TRUE(persist_add(&s, "default.nam", bytes_of(NEW_NAM, 60), 60));
    ASSERT_TRUE(pk_add_save(&s, "S1.GSF", WORLD_GSF_SIZE));
    ASSERT_TRUE(persist_add(&s, "E.DAT", bytes_of(NEW_X, 5), 5));
    static const int16_t bad[] = {-1, 0, 2, 6};
    for (size_t i = 0; i < COUNT(bad); i++) {
        s.count = bad[i];
        PersistSave before = s;
        EXPECT_FALSE(persist_save_pack(&s, &w));
        EXPECT_EQ(0, memcmp(&before, &s, sizeof s));
    }
    s.count = 5;
    PersistSave before = s;
    EXPECT_FALSE(persist_save_pack(&s, NULL));
    EXPECT_EQ(0, memcmp(&before, &s, sizeof s));
    EXPECT_FALSE(persist_save_pack(NULL, &w));
    persist_save_free(&s);

    // PK-5: a .GSF one byte short: the build refuses, the list as it was.
    memset(&s, 0, sizeof s);
    ASSERT_TRUE(persist_add(&s, "default.nam", bytes_of(NEW_NAM, 60), 60));
    ASSERT_TRUE(pk_add_save(&s, "S1.GSF", WORLD_GSF_SIZE - 1));
    before = s;
    EXPECT_FALSE(persist_save_pack(&s, &w));
    EXPECT_EQ(0, memcmp(&before, &s, sizeof s));
    persist_save_free(&s);
}

// ------------------------------------------------------------------------------------- successes

// W-1: C's files all new.
UTEST(commit, W_1_new)
{
    CASE_BEGIN("W_1");
    ITER_BEGIN(init_games);
    bool result = false;
    ASSERT_TRUE(save_check(list_c, C_FILES, NULL, &result));
    EXPECT_TRUE(result);
    EXPECT_EQ(N(0), N(persist_test_refused()));
    EXPECT_TRUE(save_folder_literal(want_c_new));
}

// W-2: C as given, the old files longer and shorter.
UTEST(commit, W_2_replace)
{
    CASE_BEGIN("W_2");
    ITER_BEGIN(init_c);
    bool result = false;
    ASSERT_TRUE(save_check(list_c, C_FILES, NULL, &result));
    EXPECT_TRUE(result);
    EXPECT_TRUE(save_folder_literal(want_c_new));
    EXPECT_TRUE(current_empty());
}

// W-3: L, the leftovers removed.
UTEST(commit, W_3_leftovers)
{
    CASE_BEGIN("W_3");
    ITER_BEGIN(init_l);
    bool result = false;
    ASSERT_TRUE(save_check(list_c, L_FILES, NULL, &result));
    EXPECT_TRUE(result);
    EXPECT_TRUE(save_folder_literal(want_l_new));
}

// W-4: the chunks: each size a new file written whole, its calls an open and its writes.
UTEST(commit, W_4_chunks)
{
    CASE_BEGIN("W_4");
    static const uint32_t sizes[] = {0, 1, 65535, 65536, 131070, 131071};
    static const int16_t writes[] = {0, 1, 1, 2, 2, 3};
    for (size_t i = 0; i < COUNT(sizes); i++) {
        const LFile file = {"C:\\SPELLJAM\\GAMES\\W.DAT", "GAMES\\W.DAT", "GAMES\\W.!DA", NEW_X,
                            sizes[i]};
        const Init want[] = {{"GAMES", M_FOLDER, 0, 0},
                             {"GAMES\\W.DAT", M_FILE, NEW_X, sizes[i]},
                             {NULL, M_NONE, 0, 0}};
        bool result = false;
        ITER_BEGIN(init_games);
        ASSERT_TRUE(save_check(&file, 1, NULL, &result));
        EXPECT_TRUE(result);
        EXPECT_TRUE(save_folder_literal(want));
        char path[PATH_LEN];
        join(path, it.save, "GAMES\\W.DAT");
        uint64_t size = 0;
        EXPECT_EQ(N(HOST_PATH_FILE), N(host_path_kind(path, &size)));
        EXPECT_EQ(N(sizes[i]), N(size));

        Fail last = {(int16_t)(writes[i] + 1), 1};
        ITER_BEGIN(init_games);
        ASSERT_TRUE(save_check(&file, 1, &last, &result));
        EXPECT_FALSE(result);
        EXPECT_TRUE(save_folder_literal(init_games));

        Fail past = {(int16_t)(writes[i] + 2), 1};
        ITER_BEGIN(init_games);
        ASSERT_TRUE(save_check(&file, 1, &past, &result));
        EXPECT_TRUE(result);
        EXPECT_TRUE(save_folder_literal(want));
    }
}

// W-5: the count: -1 and 6 fail before any call, 0 writes nothing, 5 writes the fifth file.
UTEST(commit, W_5_count)
{
    CASE_BEGIN("W_5");
    PersistSave save;
    static const int16_t bad[] = {-1, 6};
    for (size_t i = 0; i < COUNT(bad); i++) {
        ITER_BEGIN(init_c);
        ASSERT_TRUE(list_build(&save, list_c, 5));
        save.count = bad[i];
        EXPECT_FALSE(persist_write_all(&save));
        EXPECT_EQ(N(0), N(persist_test_refused()));
        save.count = 5;
        persist_save_free(&save);
        EXPECT_TRUE(save_folder_literal(init_c));
    }
    bool result = false;
    ITER_BEGIN(init_c);
    ASSERT_TRUE(save_check(list_c, 0, NULL, &result));
    EXPECT_TRUE(result);
    EXPECT_TRUE(save_folder_literal(init_c));

    ITER_BEGIN(init_c);
    ASSERT_TRUE(save_check(list_c, 5, NULL, &result));
    EXPECT_TRUE(result);
    char path[PATH_LEN];
    join(path, it.save, "GAMES\\S1.SJP");
    EXPECT_TRUE(real_file_is(path, NEW_SJP, 3000));
    EXPECT_FALSE(persist_write_all(NULL));
}

// [DR-1.0.1 #135]
// W-6: the full list (five files) with only its first file there before: the record set aside,
// all five written, its backup removed; step 1's walk ends at the list's last file.
UTEST(commit, W_6_full_list_first_existing)
{
    CASE_BEGIN("W_6");
    static const Init init[] = {
        {"GAMES", M_FOLDER, 0, 0}, {"DEFAULT.NAM", M_FILE, OLD_NAM, 60}, {NULL, M_NONE, 0, 0}};
    static const Init want[] = {
        {"GAMES", M_FOLDER, 0, 0},
        {"DEFAULT.NAM", M_FILE, NEW_NAM, 60},
        {"GAMES\\S1_save.sav", M_FILE, NEW_GSF, 13329},
        {"GAMES\\S1.DAT", M_FILE, NEW_PTY, 5290},
        {"GAMES\\S1.LOG", M_FILE, NEW_SFI, 70000},
        {"GAMES\\S1.SJP", M_FILE, NEW_SJP, 3000},
        {NULL, M_NONE, 0, 0},
    };
    ITER_BEGIN(init);
    bool result = false;
    ASSERT_TRUE(save_check(list_c, PERSIST_FILES_MAX, NULL, &result));
    EXPECT_TRUE(result);
    EXPECT_EQ(N(0), N(persist_test_refused()));
    EXPECT_TRUE(save_folder_literal(want));
}

// B-1 to B-6: the backup names, kept by a failed step-3 removal (call 4). [DR-1.0.1 #184] A
// save's backup at its stored rel NAME_save.bak, a save named CON's among them.
UTEST(commit, B_backup_names)
{
    CASE_BEGIN("B");
    static const LFile files[] = {
        {"C:\\SPELLJAM\\GAMES\\S1.GSF", "GAMES\\S1_save.sav", "GAMES\\S1_save.bak", NEW_X, 100},
        {"C:\\SPELLJAM\\CON.GSF", "CON_save.sav", "CON_save.bak", NEW_X, 100}, // [DR-1.0.1 #184]
        {"C:\\SPELLJAM\\GAMES\\NOEXT", "GAMES\\NOEXT", "GAMES\\NOEXT.!", NEW_X, 100},
        {"C:\\SPELLJAM\\GAMES\\X.A", "GAMES\\X.A", "GAMES\\X.!A", NEW_X, 100},
        {"C:\\SPELLJAM\\GAMES\\X.AB", "GAMES\\X.AB", "GAMES\\X.!AB", NEW_X, 100},
        {"C:\\SPELLJAM\\GAMES\\SUB\\Y.GSF", "GAMES\\SUB\\Y_save.sav", "GAMES\\SUB\\Y_save.bak",
         NEW_X, 100},
        {"default.nam", "DEFAULT.NAM", "DEFAULT.!NA", NEW_X, 100},
    };
    for (size_t i = 0; i < COUNT(files); i++) {
        const Init init[] = {{"GAMES", M_FOLDER, 0, 0},
                             {"GAMES\\SUB", M_FOLDER, 0, 0},
                             {files[i].rel, M_FILE, OLD_X, 50},
                             {NULL, M_NONE, 0, 0}};
        const Init want[] = {{"GAMES", M_FOLDER, 0, 0},
                             {"GAMES\\SUB", M_FOLDER, 0, 0},
                             {files[i].rel, M_FILE, NEW_X, 100},
                             {files[i].backup, M_FILE, OLD_X, 50},
                             {NULL, M_NONE, 0, 0}};
        Fail fail = {4, 1};
        bool result = false;
        ITER_BEGIN(init);
        ASSERT_TRUE(save_check(&files[i], 1, &fail, &result));
        EXPECT_TRUE(result);
        EXPECT_TRUE(save_folder_literal(want));
        EXPECT_TRUE(current_empty());
    }
}

// ------------------------------------------------------------------------------------- refusals

// R-1 to R-3: a name outside the save folder or no DOS name fails before any call.
UTEST(commit, R_1_unresolved)
{
    CASE_BEGIN("R_1");
    static const char *const names[] = {"C:\\S1.GSF", "A:\\S1.GSF", "C:\\SPELLJAM\\TOOLONGNAME.GSF",
                                        "C:\\OTHER\\S1.GSF"};
    for (size_t i = 0; i < COUNT(names); i++) {
        ITER_BEGIN(init_l);
        PersistSave save;
        memset(&save, 0, sizeof save);
        ASSERT_TRUE(persist_add(&save, list_c[0].name, bytes_of(NEW_NAM, 60), 60));
        ASSERT_TRUE(persist_add(&save, names[i], bytes_of(NEW_GSF, 100), 100));
        EXPECT_FALSE(persist_write_all(&save));
        EXPECT_EQ(N(0), N(persist_test_refused()));
        persist_save_free(&save);
        EXPECT_TRUE(save_folder_literal(init_l));
        EXPECT_TRUE(current_empty());
    }
}

// R-4: a save into a missing folder; R-5: a folder at a save's name ([DR-1.0.1 #184] the game's
// GAMES\S1.GSF, which files_access finds: the set-aside rename has no file).
UTEST(commit, R_4_missing_folder)
{
    CASE_BEGIN("R_4");
    static const LFile files[] = {
        {"default.nam", "DEFAULT.NAM", "DEFAULT.!NA", NEW_NAM, 60},
        {"C:\\SPELLJAM\\NOPE\\S1.GSF", "NOPE\\S1_save.sav", "NOPE\\S1_save.bak", NEW_GSF, 13329},
    };
    const Init init[] = {{"DEFAULT.NAM", M_FILE, OLD_NAM, 60}, {NULL, M_NONE, 0, 0}};
    bool result = false;
    ITER_BEGIN(init);
    ASSERT_TRUE(save_check(files, 2, NULL, &result));
    EXPECT_FALSE(result);
    EXPECT_EQ(N(1), N(persist_test_refused()));
    EXPECT_TRUE(save_folder_literal(init));
    char path[PATH_LEN];
    join(path, it.save, "NOPE");
    EXPECT_EQ(N(HOST_PATH_NONE), N(host_path_kind(path, NULL)));
}

UTEST(commit, R_5_folder_at_name)
{
    CASE_BEGIN("R_5");
    const Init init[] = {{"GAMES", M_FOLDER, 0, 0},
                         {"GAMES\\S1.GSF", M_FOLDER, 0, 0},
                         {"DEFAULT.NAM", M_FILE, OLD_NAM, 60},
                         {NULL, M_NONE, 0, 0}};
    bool result = false;
    ITER_BEGIN(init);
    ASSERT_TRUE(save_check(list_c, 2, NULL, &result));
    EXPECT_FALSE(result);
    EXPECT_EQ(N(1), N(persist_test_refused()));
    EXPECT_TRUE(save_folder_literal(init));
}

// ------------------------------------------------------------------------------------- failures

// F1-a: C, one failure at each call of steps 1 and 2: false, every file as before.
UTEST(commit, F1_a_each_call)
{
    CASE_BEGIN("F1_a");
    for (int16_t n = 1; n <= 12; n++) {
        Fail fail = {n, 1};
        bool result = true;
        ITER_BEGIN(init_c);
        ASSERT_TRUE(save_check(list_c, C_FILES, &fail, &result));
        EXPECT_FALSE(result);
        EXPECT_TRUE(save_folder_literal(init_c));
        EXPECT_EQ(N(it.held.n), N(persist_test_refused()));
    }
}

// F1-b: L, one failure at each call of steps 1 and 2.
UTEST(commit, F1_b_leftovers)
{
    CASE_BEGIN("F1_b");
    for (int16_t n = 1; n <= 9; n++) {
        Fail fail = {n, 1};
        bool result = true;
        ITER_BEGIN(init_l);
        ASSERT_TRUE(save_check(list_c, L_FILES, &fail, &result));
        EXPECT_FALSE(result);
        EXPECT_TRUE(save_folder_literal(n == 1 ? init_l : want_l_step1));
    }
}

// F2: C, counts 2, 3, -2, -3, -4 at each call of step 2, so that the undo's first calls fail
// too; A1 at step 1.
UTEST(commit, F2_undo_failures)
{
    CASE_BEGIN("F2");
    static const int16_t counts[] = {2, 3, -2, -3, -4};
    int found = 0;
    EXPECT_TRUE(save_with_anchor(init_c, list_c, C_FILES, (Fail){2, 2}, false, anchors_c,
                                 COUNT(anchors_c), &found));
    for (size_t k = 0; k < COUNT(counts); k++) {
        for (int16_t n = 4; n <= 12; n++) {
            EXPECT_TRUE(save_with_anchor(init_c, list_c, C_FILES, (Fail){n, counts[k]}, false,
                                         anchors_c, COUNT(anchors_c), &found));
        }
    }
    EXPECT_EQ(N(COUNT(anchors_c)), N(found));
}

// F3: one failure at each removal of step 3: true, that backup left; the next save of the list
// removes it.
UTEST(commit, F3_clean_failures)
{
    CASE_BEGIN("F3");
    static const struct {
        const Init *init;
        const Init *want;
        int files;
        int16_t at;
        const char *backup;
        int src;
        uint32_t len;
    } runs[] = {
        {init_c, want_c_new, C_FILES, 13, "DEFAULT.!NA", OLD_NAM, 60},
        {init_c, want_c_new, C_FILES, 14, "GAMES\\S1_save.bak", OLD_GSF, 12000},
        {init_c, want_c_new, C_FILES, 15, "GAMES\\S1.!LO", OLD_SFI, 103301},
        {init_l, want_l_new, L_FILES, 10, "DEFAULT.!NA", OLD_NAM, 60},
        {init_l, want_l_new, L_FILES, 11, "GAMES\\S1_save.bak", OLD_GSF, 12000},
        {init_l, want_l_new, L_FILES, 12, "GAMES\\S1.!DA", LEFT_PTY, 9},
    };
    for (size_t i = 0; i < COUNT(runs); i++) {
        Fail fail = {runs[i].at, 1};
        bool result = false;
        ITER_BEGIN(runs[i].init);
        ASSERT_TRUE(save_check(list_c, runs[i].files, &fail, &result));
        EXPECT_TRUE(result);
        MFolder want;
        m_from(&want, runs[i].want);
        m_put(&want, runs[i].backup, M_FILE, runs[i].src, runs[i].len);
        EXPECT_TRUE(save_folder_is(&want, NULL));

        ASSERT_TRUE(save_check(list_c, runs[i].files, NULL, &result));
        EXPECT_TRUE(result);
        EXPECT_TRUE(save_folder_literal(runs[i].want));
    }
}

// U-0: a file of the list cannot be created: false, all as before, one refusal.
UTEST(commit, U_0_refused)
{
    CASE_BEGIN("U_0");
    bool result = true;
    ITER_BEGIN(init_c);
    ASSERT_TRUE(save_check(list_u, U_FILES, NULL, &result));
    EXPECT_FALSE(result);
    EXPECT_EQ(N(1 + it.held.n), N(persist_test_refused()));
    EXPECT_TRUE(save_folder_literal(init_c));
}

// U-1: U's undo with its own calls failing.
UTEST(commit, U_1_undo_calls)
{
    CASE_BEGIN("U_1");
    int found = 0;
    for (int16_t count = 1; count <= 2; count++) {
        for (int16_t n = 14; n <= 27; n++) {
            EXPECT_TRUE(save_with_anchor(init_c, list_u, U_FILES, (Fail){n, count}, false,
                                         anchors_u, COUNT(anchors_u), &found));
        }
    }
    static const int16_t full[] = {-2, -3};
    static const int16_t at[] = {16, 20, 24};
    for (size_t k = 0; k < COUNT(full); k++) {
        for (size_t i = 0; i < COUNT(at); i++) {
            EXPECT_TRUE(save_with_anchor(init_c, list_u, U_FILES, (Fail){at[i], full[k]}, false,
                                         anchors_u, COUNT(anchors_u), &found));
        }
    }
    EXPECT_EQ(N(COUNT(anchors_u)), N(found));
}

// ------------------------------------------------------------------------------------- hand-off

// Whether the hand-off entry name holds the first len bytes of source src.
static bool entry_is(const char *name, int src, uint32_t len)
{
    FILEOBJ *f = file_open(name, "r");
    if (f == NULL) {
        fprintf(stderr, "%s cannot be opened\n", name);
        return false;
    }
    bool ok = files_open_length(f) == len;
    uint8_t *b = bytes_of(src, len);
    uint8_t *got = calloc(len > 0 ? len : 1u, 1);
    ok = ok && got != NULL && file_read(f, got, len) == len && memcmp(b, got, len) == 0;
    file_close(f);
    free(got);
    free(b);
    if (!ok) {
        fprintf(stderr, "%s does not hold source %d's %lu bytes\n", name, src, (unsigned long)len);
    }
    return ok;
}

static bool entry_put(const char *name, int src, uint32_t len)
{
    FILEOBJ *f = file_open(name, "w");
    uint8_t *b = bytes_of(src, len);
    bool ok = f != NULL && file_write(f, b, len) == len;
    file_close(f);
    free(b);
    return ok;
}

// [DR-1.0.1 #184] TEMP.GSF with two names that are no save's part (CP_184 D-13).
static const char *const temp_names[] = {"temp.gsf", "board.crw", "ttemp.crw"};
static const uint32_t temp_sizes[] = {13329, 5290, 7000};

static bool temp_save(int16_t at)
{
    PersistSave save;
    memset(&save, 0, sizeof save);
    for (int i = 0; i < 3; i++) {
        persist_add(&save, temp_names[i], bytes_of(NEW_TEMP + i, temp_sizes[i]), temp_sizes[i]);
    }
    persist_test_fail_at(at, 1);
    bool ok = persist_write_all(&save);
    persist_save_free(&save);
    return ok;
}

// H-1: new entries.
UTEST(commit, H_1_new)
{
    CASE_BEGIN("H_1");
    ITER_BEGIN(init_games);
    EXPECT_TRUE(temp_save(0));
    for (int i = 0; i < 3; i++) {
        EXPECT_TRUE(entry_is(temp_names[i], NEW_TEMP + i, temp_sizes[i]));
    }
    EXPECT_TRUE(save_folder_literal(init_games));
    EXPECT_TRUE(current_empty());
}

// H-2: an existing, longer entry holds the new bytes only.
UTEST(commit, H_2_replace)
{
    CASE_BEGIN("H_2");
    ITER_BEGIN(init_games);
    ASSERT_TRUE(entry_put("TEMP.GSF", OLD_TEMP, 20000));
    EXPECT_TRUE(temp_save(0));
    EXPECT_TRUE(entry_is("TEMP.GSF", NEW_TEMP, temp_sizes[0]));
    EXPECT_TRUE(save_folder_literal(init_games));
}

// H-3: a failed save removes the entries it created.
UTEST(commit, H_3_failed_new)
{
    CASE_BEGIN("H_3");
    ITER_BEGIN(init_games);
    EXPECT_FALSE(temp_save(3));
    EXPECT_NE(N(0), N(files_access("TEMP.GSF", 0)));
    EXPECT_NE(N(0), N(files_access("BOARD.CRW", 0)));
    EXPECT_NE(N(0), N(files_access("TTEMP.CRW", 0)));
}

// H-4: an entry that existed keeps the failed save's bytes (no backup).
UTEST(commit, H_4_failed_existing)
{
    CASE_BEGIN("H_4");
    ITER_BEGIN(init_games);
    ASSERT_TRUE(entry_put("TEMP.GSF", OLD_TEMP, 20000));
    EXPECT_FALSE(temp_save(3));
    EXPECT_TRUE(entry_is("TEMP.GSF", NEW_TEMP, temp_sizes[0]));
    EXPECT_NE(N(0), N(files_access("BOARD.CRW", 0)));
    EXPECT_TRUE(save_folder_literal(init_games));
}

// ------------------------------------------------------------------------------------- test
// support

// T-1: settings that fail nothing.
UTEST(commit, T_1_no_failure)
{
    CASE_BEGIN("T_1");
    static const Fail none[] = {{0, 5}, {-1, 1}, {1, 0}};
    for (size_t i = 0; i < COUNT(none); i++) {
        bool result = false;
        ITER_BEGIN(init_c);
        ASSERT_TRUE(save_check(list_c, C_FILES, &none[i], &result));
        EXPECT_TRUE(result);
        EXPECT_TRUE(save_folder_literal(want_c_new));
    }
}

// T-2: a setting serves one save.
UTEST(commit, T_2_consumed)
{
    CASE_BEGIN("T_2");
    Fail first = {1, 1};
    bool result = true;
    ITER_BEGIN(init_c);
    ASSERT_TRUE(save_check(list_c, C_FILES, &first, &result));
    EXPECT_FALSE(result);
    ASSERT_TRUE(save_check(list_c, C_FILES, NULL, &result));
    EXPECT_TRUE(result);
    EXPECT_TRUE(save_folder_literal(want_c_new));
}

// T-3: the refusals are each save's.
UTEST(commit, T_3_refusals_reset)
{
    CASE_BEGIN("T_3");
    static const LFile files[] = {
        {"default.nam", "DEFAULT.NAM", "DEFAULT.!NA", NEW_NAM, 60},
        {"C:\\SPELLJAM\\NOPE\\S1.GSF", "NOPE\\S1_save.sav", "NOPE\\S1_save.bak", NEW_GSF, 13329},
    };
    bool result = true;
    ITER_BEGIN(init_c);
    ASSERT_TRUE(save_check(files, 2, NULL, &result));
    EXPECT_FALSE(result);
    EXPECT_EQ(N(1), N(persist_test_refused()));
    ITER_BEGIN(init_c);
    ASSERT_TRUE(save_check(list_c, C_FILES, NULL, &result));
    EXPECT_TRUE(result);
    EXPECT_EQ(N(0), N(persist_test_refused()));
}

// ------------------------------------------------------------------------ exit paths (CTest)

#ifdef PERSIST_COMMIT_EXITS

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the exit did not come; 98 a broken fixture.
static void exit_save(const char *second)
{
    const Init init[] = {{"DEFAULT.NAM", M_FILE, OLD_NAM, 60}, {NULL, M_NONE, 0, 0}};
    if (!iter_begin(init)) {
        exit(98);
    }
    PersistSave save;
    memset(&save, 0, sizeof save);
    if (!persist_add(&save, "default.nam", bytes_of(NEW_NAM, 60), 60) ||
        !persist_add(&save, second, bytes_of(NEW_X, 100), 100)) {
        exit(98);
    }
    persist_write_all(&save);
}

UTEST(commit_exit, X_1_current)
{
    (void)utest_result;
    if (!case_begin("X_1")) {
        exit(98);
    }
    exit_save("default.crw");
    exit(99);
}

UTEST(commit_exit, X_2_installation)
{
    (void)utest_result;
    if (!case_begin("X_2")) {
        exit(98);
    }
    exit_save("ITEMS.ITM");
    exit(99);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_persist_commit: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
