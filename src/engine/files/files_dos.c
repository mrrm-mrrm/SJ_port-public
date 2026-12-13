// [DR-1.0.1 #57] engine/files: the DOS calls the game makes itself, Borland's access, unlink and
// rename (TA-1.0.1.2 §4.4.4; row F1; SJ_decomp docs/analysis/rtl.md "File I/O and process",
// docs/platform-boundary.md "Files (F1-F6, K1)"; coding plan CP_57 D-10). Each returns 0 or -1 as
// Borland's, keeps DOS's refusal of a rename onto an existing file, and guards the installation
// with FATAL_PORT (AD-7). Every call that names a disk store's place drops the read copies of that
// place's objects after its attempt, whatever the result (AD-4, D-6). Port functions over the
// RTL's: no SJ_TRACE_FN. Main thread only (TA-1.0.1.2 §7). [DR-1.0.1 #184] A file or an entry is
// reached under its stored name (files_stored_rel), a folder under its own (TA-1.0.1.7 §4.2;
// coding plan CP_184 D-1, D-2).
#include "engine/files/files.h"
#include "files_internal.h"

#include "engine/content/content.h"
#include "engine/proc/proc.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Whether the place is one of the disk stores.
static bool files_on_disk(const FilesPlace *place)
{
    return place->store == FILES_SAVE || place->store == FILES_CURRENT;
}

// A disk place's host path; a failed allocation is the object's error_exit(0x334), as the file
// layer's.
static char *files_dos_path(const FilesPlace *place)
{
    char *path = files_place_path(place);
    if (path == NULL) {
        error_exit(0x334);
    }
    return path;
}

// [DR-1.0.1 #184] CP_184 D-1: the named entry of a hand-off place, under its stored name.
static FilesEntry *files_entry_at(const FilesPlace *place)
{
    char name[FILES_STORED_SIZE];
    files_stored_rel(place, name);
    return files_entry_find(name);
}

// The kind of what lies at a disk place.
static HostPathKind files_disk_kind(const FilesPlace *place)
{
    char *path = files_dos_path(place);
    HostPathKind kind = host_path_kind(path, NULL);
    free(path);
    return kind;
}

// [DR-1.0.1 #57] D-10: the existence of a file or a folder. An installation name is read whole,
// since TA-1.0.1.2 §4.2 has no existence query (CP_57 R-6). Original: SJ access (CODE_0000:262D)
int16_t files_access(const char *name, int16_t mode)
{
    FilesPlace place;
    FilesError err = files_resolve(name, &place);
    if (mode != 0) {
        files_fatal_port("files_access", name, err, &place);
    }
    if (err != FILES_OK) {
        return -1;
    }
    switch (place.store) {
    case FILES_ROOT:
        return place.rel[0] == '\0' ? 0 : -1;
    case FILES_SAVE:
    case FILES_CURRENT: {
        // [DR-1.0.1 #184] CP_184 D-2: the stored file, else the folder under its own name, never
        // under a device's name.
        if (files_disk_kind(&place) == HOST_PATH_FILE) {
            return 0;
        }
        if (files_place_device(&place)) {
            return -1;
        }
        char *path = files_place_folder_path(&place);
        if (path == NULL) {
            error_exit(0x334);
        }
        HostPathKind kind = host_path_kind(path, NULL);
        free(path);
        return kind == HOST_PATH_FOLDER ? 0 : -1;
    }
    case FILES_HANDOFF:
        return files_entry_at(&place) != NULL ? 0 : -1;
    case FILES_INSTALLATION: {
        void *data = NULL;
        size_t size = 0;
        ContentStatus status = content_load(place.rel, &data, &size);
        content_free(data);
        return status == CONTENT_MISSING ? -1 : 0;
    }
    }
    return -1;
}

// [DR-1.0.1 #57] D-10: a file of a disk store, or a named hand-off entry.
// Original: SJ unlink (CODE_0000:1418)
int16_t files_unlink(const char *name)
{
    FilesPlace place;
    FilesError err = files_resolve(name, &place);
    if (err == FILES_OK && place.store == FILES_INSTALLATION) {
        files_fatal_port("files_unlink", name, err, &place);
    }
    if (err != FILES_OK || place.store == FILES_ROOT) {
        return -1;
    }
    if (place.store == FILES_HANDOFF) {
        FilesEntry *entry = files_entry_at(&place);
        if (entry == NULL) {
            return -1;
        }
        files_entry_unname(entry);
        return 0;
    }
    char *path = files_dos_path(&place);
    bool ok = host_path_kind(path, NULL) == HOST_PATH_FILE && host_remove(path);
    free(path);
    files_drop_copies(&place);
    return ok ? 0 : -1;
}

// D-10: whether something lies at to: anything on a disk, a named entry in the hand-off store.
static bool files_taken(const FilesPlace *to)
{
    if (files_on_disk(to)) {
        return files_disk_kind(to) != HOST_PATH_NONE;
    }
    return files_entry_at(to) != NULL;
}

// D-10: to made with the bytes; false, nothing left at to, when it cannot be.
static bool files_rename_write(const FilesPlace *to, const void *bytes, size_t size)
{
    if (!files_on_disk(to)) {
        char name[FILES_STORED_SIZE];
        files_stored_rel(to, name);
        return files_entry_create(name, bytes, size) != NULL;
    }
    char *path = files_dos_path(to);
    bool ok = host_create_file(path) && host_write_at(path, 0, bytes, size);
    if (!ok) {
        host_remove(path); // what this call made: nothing was at to before it
    }
    free(path);
    return ok;
}

// D-10: removes what is at a place (a disk file, a named entry); false when a disk file stays.
static bool files_rename_remove(const FilesPlace *place)
{
    if (!files_on_disk(place)) {
        FilesEntry *entry = files_entry_at(place);
        if (entry != NULL) {
            files_entry_unname(entry);
        }
        return true;
    }
    char *path = files_dos_path(place);
    bool ok = host_remove(path);
    free(path);
    return ok;
}

// D-10: across stores, from's bytes are written to to, then from is removed; a failure on either
// side leaves from as it was and nothing at to.
static bool files_rename_across(const FilesPlace *from, const FilesPlace *to)
{
    const void *bytes = NULL;
    size_t size = 0;
    void *loaded = NULL;
    if (files_on_disk(from)) {
        char *path = files_dos_path(from);
        loaded = host_load_file(path, &size);
        free(path);
        if (loaded == NULL) {
            return false;
        }
        bytes = loaded;
    } else {
        const FilesEntry *entry = files_entry_at(from);
        bytes = entry->bytes;
        size = entry->size;
    }
    bool ok = files_rename_write(to, bytes, size);
    host_free(loaded);
    if (ok && !files_rename_remove(from)) {
        files_rename_remove(to);
        ok = false;
    }
    return ok;
}

// [DR-1.0.1 #57] D-10. Original: OTC rename (CODE_0000:3679)
int16_t files_rename(const char *from, const char *to)
{
    FilesPlace a;
    FilesPlace b;
    FilesError err_a = files_resolve(from, &a);
    FilesError err_b = files_resolve(to, &b);
    if (err_a == FILES_OK && a.store == FILES_INSTALLATION) {
        files_fatal_port("files_rename", from, err_a, &a);
    }
    if (err_b == FILES_OK && b.store == FILES_INSTALLATION) {
        files_fatal_port("files_rename", to, err_b, &b);
    }
    if (err_a != FILES_OK || err_b != FILES_OK || a.store == FILES_ROOT || b.store == FILES_ROOT) {
        return -1;
    }
    FilesEntry *entry = files_on_disk(&a) ? NULL : files_entry_at(&a);
    bool from_ok = files_on_disk(&a) ? files_disk_kind(&a) == HOST_PATH_FILE : entry != NULL;
    if (!from_ok || files_taken(&b)) {
        return -1;
    }
    bool ok;
    if (entry != NULL && b.store == FILES_HANDOFF) {
        char name[FILES_STORED_SIZE];
        files_stored_rel(&b, name);
        ok = files_entry_rename(entry, name);
    } else if (a.store == b.store) {
        char *path_a = files_dos_path(&a);
        char *path_b = files_dos_path(&b);
        ok = host_rename(path_a, path_b);
        free(path_a);
        free(path_b);
    } else {
        ok = files_rename_across(&a, &b);
    }
    files_drop_copies(&a);
    files_drop_copies(&b);
    return ok ? 0 : -1;
}
