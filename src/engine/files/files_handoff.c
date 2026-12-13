// [DR-1.0.1 #57] engine/files: the hand-off store (TA-1.0.1.2 §4.4.5; TA-1.0.1 §4.3 rule 3, §4.11;
// coding plan CP_57 D-9). Its records live in the C library's malloc for the process, the store
// empty at the port's start. Objects share a record's bytes: an unlink or a rename moves the name
// at once and leaves the bytes to the objects that hold them, as save_buffer_pop needs (it deletes
// its TEMP<n>.SF before closing it: SJ_decomp src/common/game_records.c). The import and export
// carry the store across a replay (TA-1.0.1.2 §4.5.3). Port-only code: no SJ_TRACE_FN (TA-1.0.1
// §4.1). Main thread only (TA-1.0.1.2 §7).
#include "engine/files/files.h"
#include "files_internal.h"

#include "engine/trace/trace.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded by a length checked beside it; the analyzer asks for Annex
// K's _s functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// Every record, named or held.
static FilesEntry *files_entries;

// A malloc'ed copy of s with ASCII a-z upper-cased; NULL for a failed allocation.
static char *files_upper_copy(const char *s)
{
    size_t n = strlen(s) + 1;
    char *copy = malloc(n);
    if (copy != NULL) {
        for (size_t i = 0; i < n; i++) {
            char c = s[i];
            copy[i] = c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
        }
    }
    return copy;
}

// A record outside the list, named, holding a copy of the bytes; NULL for a failed allocation.
static FilesEntry *files_entry_new(const char *name, const void *bytes, size_t size)
{
    FilesEntry *entry = calloc(1, sizeof *entry);
    if (entry == NULL) {
        return NULL;
    }
    entry->name = files_upper_copy(name);
    if (entry->name == NULL || (size > 0 && (entry->bytes = malloc(size)) == NULL)) {
        free(entry->name);
        free(entry);
        return NULL;
    }
    if (size > 0) {
        memcpy(entry->bytes, bytes, size);
    }
    entry->size = size;
    entry->named = true;
    return entry;
}

static void files_entry_free(FilesEntry *entry)
{
    free(entry->name);
    free(entry->bytes);
    free(entry);
}

// Unlinks entry from the list and frees it.
static void files_entry_drop(FilesEntry *entry)
{
    for (FilesEntry **at = &files_entries; *at != NULL; at = &(*at)->next) {
        if (*at == entry) {
            *at = entry->next;
            break;
        }
    }
    files_entry_free(entry);
}

FilesEntry *files_entry_find(const char *name)
{
    for (FilesEntry *entry = files_entries; entry != NULL; entry = entry->next) {
        if (entry->named && strcmp(entry->name, name) == 0) {
            return entry;
        }
    }
    return NULL;
}

FilesEntry *files_entry_create(const char *name, const void *bytes, size_t size)
{
    FilesEntry *entry = files_entry_new(name, bytes, size);
    if (entry != NULL) {
        entry->next = files_entries;
        files_entries = entry;
    }
    return entry;
}

void files_entry_unname(FilesEntry *entry)
{
    entry->named = false;
    if (entry->refs == 0) {
        files_entry_drop(entry);
    }
}

void files_entry_release(FilesEntry *entry)
{
    if (entry->refs > 0) {
        entry->refs--;
    }
    if (entry->refs == 0 && !entry->named) {
        files_entry_drop(entry);
    }
}

// D-5: the gap between the end and offset is zeroed (AD-13 (e)); the record keeps its bytes past
// the write.
bool files_entry_put(FilesEntry *entry, uint64_t offset, const void *src, size_t count)
{
    if (count == 0) {
        return true;
    }
    if (offset > (uint64_t)SIZE_MAX - count) {
        return false;
    }
    size_t at = (size_t)offset;
    size_t end = at + count;
    if (end > entry->size) {
        uint8_t *grown = realloc(entry->bytes, end);
        if (grown == NULL) {
            SJ_LOG("files: no memory to grow the hand-off entry %s to %zu bytes", entry->name, end);
            return false;
        }
        if (at > entry->size) {
            memset(grown + entry->size, 0, at - entry->size);
        }
        entry->bytes = grown;
        entry->size = end;
    }
    memcpy(entry->bytes + at, src, count);
    return true;
}

void files_entry_empty(FilesEntry *entry)
{
    free(entry->bytes);
    entry->bytes = NULL;
    entry->size = 0;
}

bool files_entry_rename(FilesEntry *entry, const char *name)
{
    char *copy = files_upper_copy(name);
    if (copy == NULL) {
        return false;
    }
    free(entry->name);
    entry->name = copy;
    return true;
}

// ----------------------------------------------------------------------- import and export

// D-9: the import's records, built aside until every file is read.
typedef struct FilesImport {
    const char *folder;
    FilesEntry *built;
} FilesImport;

// D-9: one entry of the folder: a file becomes a record; folders and other entries are skipped.
// False (stopping the listing) when the file cannot be read or memory runs out.
static bool files_import_visit(const char *name, HostPathKind kind, void *ctx)
{
    FilesImport *import = ctx;
    if (kind != HOST_PATH_FILE) {
        return true;
    }
    char *path = files_join(import->folder, name);
    if (path == NULL) {
        return false;
    }
    size_t size = 0;
    void *data = host_load_file(path, &size);
    free(path);
    if (data == NULL) {
        SJ_LOG("files: the hand-off import cannot read %s", name);
        return false;
    }
    FilesEntry *entry = files_entry_new(name, data, size);
    host_free(data);
    if (entry == NULL) {
        return false;
    }
    entry->next = import->built;
    import->built = entry;
    return true;
}

// D-9: built aside, committed only when the whole folder was read; a record of the same name is
// replaced (unnamed, so its holders keep its bytes).
bool files_handoff_import(const char *folder)
{
    if (folder == NULL) {
        return false;
    }
    FilesImport import = {folder, NULL};
    bool ok = host_list_folder(folder, files_import_visit, &import);
    while (import.built != NULL) {
        FilesEntry *entry = import.built;
        import.built = entry->next;
        if (!ok) {
            files_entry_free(entry);
            continue;
        }
        FilesEntry *old = files_entry_find(entry->name);
        if (old != NULL) {
            files_entry_unname(old);
        }
        entry->next = files_entries;
        files_entries = entry;
    }
    return ok;
}

// D-9: each named record by create and write at 0, never host's whole-file save (D-12).
bool files_handoff_export(const char *folder)
{
    if (folder == NULL || !host_make_dirs(folder)) {
        return false;
    }
    for (FilesEntry *entry = files_entries; entry != NULL; entry = entry->next) {
        if (!entry->named) {
            continue;
        }
        char *path = files_join(folder, entry->name);
        bool ok = path != NULL && host_create_file(path) &&
                  host_write_at(path, 0, entry->bytes, entry->size);
        free(path);
        if (!ok) {
            SJ_LOG("files: the hand-off export cannot write %s", entry->name);
            return false;
        }
    }
    return true;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
