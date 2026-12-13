// [DR-1.0.1 #129] persist: the all-or-nothing writer (TA-1.0.1.5 §4.4, §4.6, AD-4, AD-5; GD-1.0.1
// PD-25; coding plan CP_129 D-1 to D-8). Port-only: the original wrote each file in place
// (SJ_decomp docs/formats/GSF.md "Saving and loading"), so no trace (TA-1.0.1.5 §4.1). A save's
// existing files are set aside under backup names, the new files written whole, then the backups
// removed; a failure at any step restores every file as it was, within GD-1.0.1 PD-25's known
// limit. Every call that changes a store or reads a backup goes through one counted wrapper, which
// applies the test support's setting first (persist_test.h); the setting and the refusals are the
// tests' (persist_internal.h), never set by sjport. Nothing here waits (AD-5).
#include "persist/persist.h"
#include "persist_internal.h"

#include "engine/files/files.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The test support's state (D-6): zero in every program, set only by persist_test.c.
int16_t persist_fail_at;
int16_t persist_fail_count;
int16_t persist_refused;

enum {
    FILE_CALL_MAX = 0xFFFF, /* the file layer's 16-bit count (AD-4) */
    BACKUP_EXT_KEPT = 2     /* the extension's characters a backup name keeps */
};

// Where rule 1 resolves a save-folder file whatever rule its own name took (TA-1.0.1 §4.3).
static const char str_save_root[] = "C:\\SPELLJAM\\";
static const char str_fatal[] = "persist_write_all ";

// ------------------------------------------------------------------------------ the list

bool persist_add(PersistSave *save, const char *name, uint8_t *bytes, uint32_t size)
{
    if (bytes == NULL) {
        return false;
    }
    size_t len = 0;
    while (name != NULL && len < PERSIST_NAME_SIZE && name[len] != '\0') {
        len++;
    }
    if (save == NULL || name == NULL || len >= PERSIST_NAME_SIZE || save->count < 0 ||
        save->count >= PERSIST_FILES_MAX) {
        free(bytes);
        return false;
    }
    PersistFile *file = &save->files[save->count];
    memcpy(file->name, name, len);
    file->name[len] = '\0';
    file->bytes = bytes;
    file->size = size;
    save->count++;
    return true;
}

void persist_save_free(PersistSave *save)
{
    if (save == NULL) {
        return;
    }
    int16_t count = save->count < 0                   ? 0
                    : save->count > PERSIST_FILES_MAX ? PERSIST_FILES_MAX
                                                      : save->count;
    for (int16_t i = 0; i < count; i++) {
        free(save->files[i].bytes);
        save->files[i].bytes = NULL;
        save->files[i].size = 0;
    }
    save->count = 0;
}

// ------------------------------------------------------------------------------ counted calls

// One persist_write_all's state (D-5), on the stack.
typedef struct Commit {
    const PersistSave *save;
    FilesStore store[PERSIST_FILES_MAX];
    bool existed[PERSIST_FILES_MAX]; /* a file or folder at the name before the save */
    bool aside[PERSIST_FILES_MAX];   /* step 1 renamed it to its backup name */
    bool opened[PERSIST_FILES_MAX];  /* step 2's open 'w' succeeded */
    char backup[PERSIST_FILES_MAX][PERSIST_NAME_SIZE]; /* "" for a hand-off entry */
    int16_t fail_at;                                   /* the test support's setting, taken */
    int16_t fail_count;
    int32_t call;      /* the counted calls so far */
    int32_t full_disk; /* the opens and writes a negative count has failed */
    int32_t refused;   /* calls failed without the setting */
    bool logging;      /* in an undo or step 3: failed calls are logged */
} Commit;

// D-4: counts one call; true when the setting fails it. full_disk_kind: an open 'w' or a write.
static bool commit_injected(Commit *c, bool full_disk_kind)
{
    c->call++;
    if (c->fail_at <= 0 || c->fail_count == 0 || c->call < c->fail_at) {
        return false;
    }
    if (c->fail_count > 0) {
        return c->call - c->fail_at < c->fail_count;
    }
    if (full_disk_kind && c->full_disk < -(int32_t)c->fail_count) {
        c->full_disk++;
        return true;
    }
    return false;
}

// A call failed: a refusal unless injected; logged in an undo or step 3 (op and name serve only
// the log, which NDEBUG drops).
static void commit_failed(Commit *c, bool injected, const char *op, const char *name)
{
    (void)op;
    (void)name;
    if (!injected) {
        c->refused++;
    }
    if (c->logging) {
        SJ_LOG("persist_write_all: %s %s failed", op, name);
    }
}

static bool commit_rename(Commit *c, const char *from, const char *to)
{
    bool injected = commit_injected(c, false);
    if (injected || files_rename(from, to) != 0) {
        commit_failed(c, injected, "rename to", to);
        return false;
    }
    return true;
}

static bool commit_remove(Commit *c, const char *name)
{
    bool injected = commit_injected(c, false);
    if (injected || files_unlink(name) != 0) {
        commit_failed(c, injected, "remove", name);
        return false;
    }
    return true;
}

// A backup read whole into malloc's bytes, *size their count: one call. NULL when it fails.
static uint8_t *commit_read(Commit *c, const char *name, uint32_t *size)
{
    *size = 0;
    if (commit_injected(c, false)) {
        commit_failed(c, true, "read", name);
        return NULL;
    }
    FILEOBJ *f = file_open(name, "r");
    uint32_t length = files_open_length(f);
    uint8_t *bytes = f != NULL ? malloc(length > 0 ? length : 1u) : NULL;
    uint32_t done = 0;
    while (bytes != NULL && done < length) {
        uint32_t want = length - done < FILE_CALL_MAX ? length - done : FILE_CALL_MAX;
        if (file_read(f, bytes + done, want) != want) {
            break;
        }
        done += want;
    }
    file_close(f);
    if (bytes == NULL || done < length) {
        free(bytes);
        commit_failed(c, false, "read", name);
        return NULL;
    }
    *size = length;
    return bytes;
}

// A whole file (AD-4): one open 'w' and one write per FFFFh bytes, each a call, stopping at the
// first failure. *opened tells whether the open succeeded.
static bool commit_write(Commit *c, const char *name, const uint8_t *bytes, uint32_t size,
                         bool *opened)
{
    *opened = false;
    bool injected = commit_injected(c, true);
    FILEOBJ *f = injected ? NULL : file_open(name, "w");
    if (f == NULL) {
        commit_failed(c, injected, "open", name);
        return false;
    }
    *opened = true;
    uint32_t done = 0;
    while (done < size) {
        uint32_t want = size - done < FILE_CALL_MAX ? size - done : FILE_CALL_MAX;
        injected = commit_injected(c, true);
        if (injected || file_write(f, bytes + done, want) != want) {
            file_close(f);
            commit_failed(c, injected, "write", name);
            return false;
        }
        done += want;
    }
    file_close(f);
    return true;
}

// ------------------------------------------------------------------------------ the commit

// D-2: C:\SPELLJAM\<rel>, the last component's extension replaced by '!' and its first two
// characters (S1.GSF: S1.!GS; X.A: X.!A; NOEXT: NOEXT.!). At most 12 + 79 + 1 + 3 characters.
static void backup_name(const char *rel, char out[PERSIST_NAME_SIZE])
{
    const char *last = strrchr(rel, '\\');
    const char *dot = strchr(last != NULL ? last + 1 : rel, '.');
    size_t keep = dot != NULL ? (size_t)(dot - rel) : strlen(rel);
    const char *ext = dot != NULL ? dot + 1 : "";
    snprintf(out, PERSIST_NAME_SIZE, "%s%.*s.!%.*s", str_save_root, (int)keep, rel, BACKUP_EXT_KEPT,
             ext);
}

// D-2, pass 0: each name resolved and each file's state before the save; no store touched. False
// for a name that does not resolve or lies in FILES_ROOT; FATAL_PORT for the current game or the
// installation; the first file of the list that fails decides.
static bool commit_resolve(Commit *c)
{
    for (int16_t i = 0; i < c->save->count; i++) {
        FilesPlace place;
        if (files_resolve(c->save->files[i].name, &place) != FILES_OK ||
            place.store == FILES_ROOT) {
            return false;
        }
        if (place.store == FILES_CURRENT || place.store == FILES_INSTALLATION) {
            char what[sizeof str_fatal + FILES_REL_SIZE];
            snprintf(what, sizeof what, "%s%s", str_fatal, place.rel);
            proc_fatal(FATAL_PORT, 0, what);
        }
        c->store[i] = place.store;
        if (place.store == FILES_SAVE) {
            backup_name(place.rel, c->backup[i]);
        }
    }
    for (int16_t i = 0; i < c->save->count; i++) {
        c->existed[i] = files_access(c->save->files[i].name, 0) == 0;
    }
    return true;
}

// Step 1 (D-5): each existing save-folder file set aside; a failure renames back those set aside
// so far, in list order.
static bool commit_set_aside(Commit *c)
{
    for (int16_t i = 0; i < c->save->count; i++) {
        if (c->store[i] != FILES_SAVE || !c->existed[i]) {
            continue;
        }
        const char *name = c->save->files[i].name;
        bool ok = files_access(c->backup[i], 0) != 0 || commit_remove(c, c->backup[i]);
        if (ok) {
            ok = commit_rename(c, name, c->backup[i]);
        }
        if (!ok) {
            c->logging = true;
            for (int16_t j = 0; j < i; j++) {
                if (c->aside[j]) {
                    commit_rename(c, c->backup[j], c->save->files[j].name);
                }
            }
            return false;
        }
        c->aside[i] = true;
    }
    return true;
}

// Step 2's undo for one set-aside file (D-5 (b), AD-5): renamed back onto a free name; otherwise
// its backup's bytes written over this step's file and the backup removed. On a failed write the
// backup is removed first to free the room, then the bytes are written again and, should that
// fail, under the backup name. A backup not read, or whose removal fails, stays.
static void commit_put_back(Commit *c, int16_t i)
{
    const char *name = c->save->files[i].name;
    const char *backup = c->backup[i];
    if (files_access(name, 0) != 0) {
        commit_rename(c, backup, name);
        return;
    }
    uint32_t size = 0;
    uint8_t *old = commit_read(c, backup, &size);
    if (old == NULL) {
        return;
    }
    bool opened = false;
    if (commit_write(c, name, old, size, &opened)) {
        commit_remove(c, backup);
    } else if (commit_remove(c, backup) && !commit_write(c, name, old, size, &opened) &&
               !commit_write(c, backup, old, size, &opened)) {
        SJ_LOG("persist_write_all: %s lost", name);
    }
    free(old);
}

// Step 2 (D-5, D-7): every file written in list order, hand-off entries included; a failure's
// undo, then false.
static bool commit_write_all(Commit *c)
{
    for (int16_t i = 0; i < c->save->count; i++) {
        const PersistFile *file = &c->save->files[i];
        if (commit_write(c, file->name, file->bytes, file->size, &c->opened[i])) {
            continue;
        }
        c->logging = true;
        for (int16_t j = 0; j < c->save->count; j++) {
            if (c->opened[j] && !c->existed[j]) {
                commit_remove(c, c->save->files[j].name);
            }
        }
        for (int16_t j = 0; j < c->save->count; j++) {
            if (c->aside[j]) {
                commit_put_back(c, j);
            }
        }
        return false;
    }
    return true;
}

// Step 3 (D-5): each backup name of the list that exists removed; a failure is logged.
static void commit_clean(Commit *c)
{
    c->logging = true;
    for (int16_t i = 0; i < c->save->count; i++) {
        if (c->store[i] == FILES_SAVE && files_access(c->backup[i], 0) == 0) {
            commit_remove(c, c->backup[i]);
        }
    }
}

bool persist_write_all(const PersistSave *save)
{
    Commit c;
    memset(&c, 0, sizeof c);
    c.save = save;
    c.fail_at = persist_fail_at;
    c.fail_count = persist_fail_count;
    persist_fail_at = 0;
    persist_fail_count = 0;
    persist_refused = 0;
    if (save == NULL || save->count < 0 || save->count > PERSIST_FILES_MAX) {
        return false;
    }
    bool ok = commit_resolve(&c) && commit_set_aside(&c) && commit_write_all(&c);
    if (ok) {
        commit_clean(&c);
    }
    persist_refused = (int16_t)(c.refused < INT16_MAX ? c.refused : INT16_MAX);
    return ok;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
