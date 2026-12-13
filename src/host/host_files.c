// [DR-1.0.1 #34] [DR-1.0.1 #54] host's file helpers: UTF-8 paths through SDL3's file and directory
// functions (TA-1.0.1 AD-24; TA-1.0.1.1 §4.1 Box and log; coding plan CP_34 S3), for the replay's
// script and outputs. C2 extends host's file access for its namespace: #54 adds host_path_kind
// and host_list_folder for engine/content (TA-1.0.1.2 §4.3; coding plan CP_54 D-2). Port-only
// code.
// [DR-1.0.1 #56] [DR-1.0.1 #59] #56 adds the rest of TA-1.0.1.2 §4.3 but host_choose_folder:
// writing at an offset, creating, removing, a tree's removal, renaming, the program's folder and
// the environment, and makes host_load_file fail on a short read (coding plan CP_56 D-2 to D-7).
// Each call opens what it needs and closes it before it returns (TA-1.0.1.2 AD-4). #59 writes
// host_save_file's file through host_write_all instead of SDL_SaveFile, whose SDL 3.4.18 body has
// three faults (coding plan CP_59 D-2).
#include "host/host.h"
#include "host_internal.h"

#include <stdint.h>

// [DR-1.0.1 #56] D-2: SDL_LoadFile_IO on a stream host keeps, so that its status tells a whole
// read (READY: SDL's last read of 0 bytes leaves it as it was) from a failed one (ERROR), where
// SDL_LoadFile returned the bytes read before the failure.
void *host_load_file(const char *path, size_t *size)
{
    // NUL-terminated; an empty file gives a non-NULL buffer of size 0, a missing one NULL.
    size_t n = 0;
    void *data = NULL;
    SDL_IOStream *io = path != NULL ? SDL_IOFromFile(path, "rb") : NULL;
    if (io != NULL) {
        data = SDL_LoadFile_IO(io, &n, false);
        if (data != NULL && SDL_GetIOStatus(io) == SDL_IO_STATUS_ERROR) {
            host_log("host_load_file: %s: %s", path, SDL_GetError());
            SDL_free(data);
            data = NULL;
        }
        SDL_CloseIO(io);
    }
    if (size != NULL) {
        *size = data != NULL ? n : 0;
    }
    return data;
}

void host_free(void *p) { SDL_free(p); }

// [DR-1.0.1 #56] [DR-1.0.1 #59] D-3: writes all count bytes at the stream's position, each chunk
// after the last byte written; false at a write of none. #59 moves it before host_save_file.
static bool host_write_all(SDL_IOStream *io, const void *src, size_t count)
{
    const uint8_t *p = src;
    while (count > 0) {
        size_t n = SDL_WriteIO(io, p, count);
        if (n == 0) {
            return false;
        }
        p += n;
        count -= n;
    }
    return true;
}

// [DR-1.0.1 #59] D-2: SDL_SaveFile's open, without SDL 3.4.18's SDL_SaveFile_IO, which resumes a
// short write at data + size_written instead of data + size_total, answers true for NULL data with
// a size above 0 after the "wb" open has already emptied the file, and ignores SDL_CloseIO's
// result. The arguments are checked before the open, so a refused call creates nothing.
bool host_save_file(const char *path, const void *data, size_t size)
{
    if (path == NULL || (data == NULL && size > 0)) {
        return false;
    }
    SDL_IOStream *io = SDL_IOFromFile(path, "wb");
    if (io == NULL) {
        return false;
    }
    bool ok = host_write_all(io, data, size);
    if (!ok) {
        host_log("host_save_file: %s: %s", path, SDL_GetError());
    }
    bool closed = SDL_CloseIO(io);
    return ok && closed;
}

bool host_make_dirs(const char *path) { return SDL_CreateDirectory(path); }

typedef struct HostCopyTree {
    const char *from;
    const char *to;
} HostCopyTree;

// One entry of host_copy_tree's source folder: a file is copied (replacing), a folder copied
// whole, anything else (neither file nor folder) skipped.
static SDL_EnumerationResult SDLCALL host_copy_entry(void *userdata, const char *dirname,
                                                     const char *fname)
{
    const HostCopyTree *tree = userdata;
    (void)dirname;
    char *from = NULL;
    char *to = NULL;
    bool ok = SDL_asprintf(&from, "%s/%s", tree->from, fname) >= 0 &&
              SDL_asprintf(&to, "%s/%s", tree->to, fname) >= 0;
    SDL_PathInfo info;
    SDL_zero(info);
    if (ok) {
        ok = SDL_GetPathInfo(from, &info);
    }
    if (ok) {
        if (info.type == SDL_PATHTYPE_DIRECTORY) {
            ok = host_copy_tree(from, to);
        } else if (info.type == SDL_PATHTYPE_FILE) {
            ok = SDL_CopyFile(from, to);
        }
    }
    if (!ok) {
        host_log("host_copy_tree: %s: %s", from != NULL ? from : fname, SDL_GetError());
    }
    SDL_free(from);
    SDL_free(to);
    return ok ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
}

bool host_copy_tree(const char *from, const char *to)
{
    SDL_PathInfo info;
    SDL_zero(info);
    if (from == NULL || to == NULL || !SDL_GetPathInfo(from, &info) ||
        info.type != SDL_PATHTYPE_DIRECTORY) {
        return false;
    }
    if (!SDL_CreateDirectory(to)) {
        return false;
    }
    // Stops at the first failure, which the enumeration then reports.
    HostCopyTree tree = {from, to};
    return SDL_EnumerateDirectory(from, host_copy_entry, &tree);
}

// [DR-1.0.1 #54] D-2: SDL's DIRECTORY, FILE and OTHER; NONE for NULL or a failed stat.
HostPathKind host_path_kind(const char *path, uint64_t *size)
{
    SDL_PathInfo info;
    SDL_zero(info);
    HostPathKind kind = HOST_PATH_NONE;
    if (path != NULL && SDL_GetPathInfo(path, &info)) {
        switch (info.type) {
        case SDL_PATHTYPE_FILE:
            kind = HOST_PATH_FILE;
            break;
        case SDL_PATHTYPE_DIRECTORY:
            kind = HOST_PATH_FOLDER;
            break;
        case SDL_PATHTYPE_OTHER:
            kind = HOST_PATH_OTHER;
            break;
        default:
            break;
        }
    }
    if (size != NULL) {
        *size = kind == HOST_PATH_FILE ? info.size : 0;
    }
    return kind;
}

// [DR-1.0.1 #54] D-2: host_list_folder's callback and its caller's visit.
typedef struct HostListFolder {
    bool (*visit)(const char *name, HostPathKind kind, void *ctx);
    void *ctx;
} HostListFolder;

// [DR-1.0.1 #54] D-2: one entry. SDL's dirname ends with a separator; an entry whose kind reads as
// NONE has gone since the enumeration found it and is skipped. A failed allocation or a visit
// returning false stops the enumeration, which then returns false.
static SDL_EnumerationResult SDLCALL host_list_entry(void *userdata, const char *dirname,
                                                     const char *fname)
{
    const HostListFolder *list = userdata;
    char *path = NULL;
    if (SDL_asprintf(&path, "%s%s", dirname, fname) < 0 || path == NULL) {
        return SDL_ENUM_FAILURE;
    }
    HostPathKind kind = host_path_kind(path, NULL);
    SDL_free(path);
    if (kind == HOST_PATH_NONE) {
        return SDL_ENUM_CONTINUE;
    }
    return list->visit(fname, kind, list->ctx) ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
}

// [DR-1.0.1 #54] D-2. The kind check first, because SDL enumerates the drives for "" and fails
// for a file only after trying it.
bool host_list_folder(const char *path,
                      bool (*visit)(const char *name, HostPathKind kind, void *ctx), void *ctx)
{
    if (path == NULL || visit == NULL || host_path_kind(path, NULL) != HOST_PATH_FOLDER) {
        return false;
    }
    HostListFolder list = {visit, ctx};
    return SDL_EnumerateDirectory(path, host_list_entry, &list);
}

// [DR-1.0.1 #56] D-3: the zeros a write past the end puts in the gap, a chunk at a time.
static const uint8_t host_zeros[4096] = {0};

// [DR-1.0.1 #56] D-3. "r+b" needs the file and keeps its bytes; SDL's write open shares nothing,
// so a file another handle holds fails. The zeros make AD-13 (e) hold on any file system, where
// Windows leaves a gap's bytes undefined.
bool host_write_at(const char *path, uint64_t offset, const void *src, size_t count)
{
    if (path == NULL || (src == NULL && count > 0) || offset > (uint64_t)INT64_MAX ||
        (uint64_t)count > (uint64_t)INT64_MAX - offset) {
        return false;
    }
    SDL_IOStream *io = SDL_IOFromFile(path, "r+b");
    if (io == NULL) {
        return false;
    }
    bool ok = true;
    if (count > 0) {
        Sint64 end = SDL_GetIOSize(io);
        ok = end >= 0;
        if (ok && offset > (uint64_t)end) {
            ok = SDL_SeekIO(io, end, SDL_IO_SEEK_SET) == end;
            uint64_t gap = offset - (uint64_t)end;
            while (ok && gap > 0) {
                size_t n = gap < sizeof host_zeros ? (size_t)gap : sizeof host_zeros;
                ok = host_write_all(io, host_zeros, n);
                gap -= n;
            }
        } else if (ok) {
            ok = SDL_SeekIO(io, (Sint64)offset, SDL_IO_SEEK_SET) == (Sint64)offset;
        }
        ok = ok && host_write_all(io, src, count);
        if (!ok) {
            host_log("host_write_at: %s: %s", path, SDL_GetError());
        }
    }
    bool closed = SDL_CloseIO(io);
    return ok && closed;
}

// [DR-1.0.1 #56] D-4: "wb" creates or empties the file; its exclusive open fails on a held file.
bool host_create_file(const char *path)
{
    if (path == NULL) {
        return false;
    }
    SDL_IOStream *io = SDL_IOFromFile(path, "wb");
    return io != NULL && SDL_CloseIO(io);
}

// [DR-1.0.1 #56] D-5. SDL_RemovePath also answers true for a missing path, hence the kind first.
bool host_remove(const char *path)
{
    HostPathKind kind = host_path_kind(path, NULL);
    return (kind == HOST_PATH_FILE || kind == HOST_PATH_FOLDER) && SDL_RemovePath(path);
}

// [DR-1.0.1 #56] D-5: the entries of one folder, collected before any is removed, so the removal
// never changes a folder while SDL enumerates it.
typedef struct HostTreeNames {
    char **items;
    size_t count;
    size_t cap;
} HostTreeNames;

// [DR-1.0.1 #56] D-5: collects one entry's name; false (stopping the listing) when out of memory.
static bool host_tree_collect(const char *name, HostPathKind kind, void *ctx)
{
    HostTreeNames *names = ctx;
    (void)kind;
    if (names->count == names->cap) {
        size_t cap = names->cap == 0 ? 16 : names->cap * 2;
        char **items = SDL_realloc(names->items, cap * sizeof *items);
        if (items == NULL) {
            return false;
        }
        names->items = items;
        names->cap = cap;
    }
    char *copy = SDL_strdup(name);
    if (copy == NULL) {
        return false;
    }
    names->items[names->count++] = copy;
    return true;
}

// [DR-1.0.1 #56] [DR-1.0.1 #60] D-5. The removal is tried first, so a junction is tried as a link
// first (RemoveDirectoryW), which removes the link alone; only a folder that refuses its removal
// as it stands is emptied entry by entry and tried again (coding plan CP_60 D-9).
bool host_remove_tree(const char *path)
{
    if (path == NULL) {
        return false;
    }
    HostPathKind kind = host_path_kind(path, NULL);
    if (kind == HOST_PATH_NONE) {
        return true;
    }
    if (SDL_RemovePath(path)) {
        return true;
    }
    if (kind != HOST_PATH_FOLDER) {
        host_log("host_remove_tree: %s: %s", path, SDL_GetError());
        return false;
    }
    HostTreeNames names = {NULL, 0, 0};
    bool ok = host_list_folder(path, host_tree_collect, &names);
    for (size_t i = 0; i < names.count; i++) {
        if (ok) {
            char *entry = NULL;
            ok = SDL_asprintf(&entry, "%s/%s", path, names.items[i]) >= 0 && entry != NULL &&
                 host_remove_tree(entry);
            SDL_free(entry);
        }
        SDL_free(names.items[i]);
    }
    SDL_free(names.items);
    ok = ok && SDL_RemovePath(path);
    if (!ok) {
        host_log("host_remove_tree: %s: %s", path, SDL_GetError());
    }
    return ok;
}

// [DR-1.0.1 #56] D-6. SDL's rename replaces an existing file on Windows (MoveFileExW with
// MOVEFILE_REPLACE_EXISTING), DOS's refuses it: to is checked first (TA-1.0.1.2 §4.3).
bool host_rename(const char *from, const char *to)
{
    if (from == NULL || to == NULL || host_path_kind(to, NULL) != HOST_PATH_NONE) {
        return false;
    }
    return SDL_RenamePath(from, to);
}

// [DR-1.0.1 #56] D-7: SDL's cached string, as is.
const char *host_program_folder(void) { return SDL_GetBasePath(); }

// [DR-1.0.1 #56] D-7.
const char *host_getenv(const char *name) { return name != NULL ? SDL_getenv(name) : NULL; }
