// [DR-1.0.1 #57] engine/files: the stores' objects and the game library's file layer (TA-1.0.1.2
// §4.4.2, §4.4.3, §4.4.5's reset and failures; rows F3 and F1's stdio; coding plan CP_57 D-2,
// D-4 to D-8, D-11). The original's behaviour (SJ_decomp docs/platform/files.md "Behavior",
// src/common/file.c, src/sj/CODE_15E1.c, src/common/vmem_cache.c) over the four stores:
// - the installation, read whole at the open through engine/content (AD-5, AD-2);
// - the save folder and the current game, which hold no host file open between calls (AD-4): a
//   write opens, writes and closes the host file; a read comes from the object's copy of the whole
//   file, which every change engine/files makes to that file drops (D-6);
// - the hand-off store's records (files_handoff.c);
// - 'c' objects, which keep the VMEM cache's contract in every store (AD-3).
// The objects are the C library's malloc in a process registry, which files_reset empties
// (AD-16). [DR-1.0.1 #184] A save's place reaches its host file or entry under its stored name
// (TA-1.0.1.7 §4.2); an object keeps the game's place, which every <NAME> shows. The file_*
// functions are layer platform (TA-1.0.1 §4.1): no SJ_TRACE_FN. Main thread only (TA-1.0.1.2 §7).
// [DR-1.0.1 #186] files_reset also ends the directory search (files_find.c; CP_186 D-8).
#include "engine/files/files.h"
#include "files_internal.h"

#include "engine/content/content.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded by a length checked beside it; the analyzer asks for Annex
// K's _s functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// D-2: every open object, the latest first.
static FILEOBJ *files_objects;

// ------------------------------------------------------------------------------- the helpers

// A 64-bit size as the 32-bit length or position the original keeps, saturated.
static uint32_t files_u32(uint64_t n) { return n > UINT32_MAX ? UINT32_MAX : (uint32_t)n; }

// D-10: "<function> <shown>" for proc_fatal, which keeps 63 characters.
_Noreturn void files_fatal_port(const char *function, const char *name, FilesError err,
                                const FilesPlace *place)
{
    const char *shown = err == FILES_OK ? place->rel : (name != NULL ? name : "");
    char what[2 * FILES_REL_SIZE];
    snprintf(what, sizeof what, "%s %s", function, shown);
    proc_fatal(FATAL_PORT, 0, what);
}

// §4.4.5: a manifest name that cannot be opened or read.
static _Noreturn void files_fatal_file(const FilesPlace *place)
{
    proc_fatal(FATAL_FILE, 0, place->rel);
}

// Frees the object's block, if any.
static void files_free_block(FILEOBJ *f)
{
    if (f->bytes != NULL && f->free_bytes != NULL) {
        f->free_bytes(f->bytes);
    }
    f->bytes = NULL;
    f->size = 0;
}

// D-2: the object's own memory and what it holds; the registry is the caller's.
static void files_free_object(FILEOBJ *f)
{
    files_free_block(f);
    if (f->entry != NULL) {
        files_entry_release(f->entry);
    }
    free(f->path);
    free(f);
}

void files_drop_copies(const FilesPlace *place)
{
    if (place->store != FILES_SAVE && place->store != FILES_CURRENT) {
        return;
    }
    for (FILEOBJ *f = files_objects; f != NULL; f = f->next) {
        if (f->mode != 'c' && f->place.store == place->store &&
            strcmp(f->place.rel, place->rel) == 0) {
            files_free_block(f);
        }
    }
}

// The size of the object's file now: the host file's, the installation bytes', the entry's.
static uint64_t files_current_size(const FILEOBJ *f)
{
    if (f->path != NULL) {
        uint64_t size = 0;
        return host_path_kind(f->path, &size) == HOST_PATH_FILE ? size : 0;
    }
    if (f->entry != NULL) {
        return f->entry->size;
    }
    return f->size;
}

// --------------------------------------------------------------------------------- the opens

// D-2: the object for an open that succeeded; a failed malloc frees what the open got and is the
// original's error_exit(0x334).
static FILEOBJ *files_new_object(const FilesPlace *place, char mode, char *path, void *bytes,
                                 size_t size, FilesFree free_bytes, FilesEntry *entry)
{
    FILEOBJ *f = calloc(1, sizeof *f);
    if (f == NULL) {
        if (bytes != NULL && free_bytes != NULL) {
            free_bytes(bytes);
        }
        if (entry != NULL) {
            files_entry_release(entry);
        }
        free(path);
        error_exit(0x334);
    }
    f->place = *place;
    f->mode = mode;
    f->path = path;
    f->bytes = bytes;
    f->size = size;
    f->free_bytes = free_bytes;
    f->entry = entry;
    f->next = files_objects;
    files_objects = f;
    return f;
}

// D-4: the installation, read-only.
static FILEOBJ *files_open_installation(const FilesPlace *place, char mode)
{
    if (mode != 'r' && mode != 'c') {
        files_fatal_port("file_open", NULL, FILES_OK, place);
    }
    void *data = NULL;
    size_t size = 0;
    ContentStatus status = content_load(place->rel, &data, &size);
    if (status != CONTENT_OK) {
        const ContentEntry *entry = content_manifest_find(place->rel);
        if (status == CONTENT_MISSING && entry != NULL && entry->need == CONTENT_OPTIONAL) {
            return NULL; // GD:RL-22: the caller skips it
        }
        files_fatal_file(place);
    }
    FILEOBJ *f = files_new_object(place, mode, NULL, data, size, content_free, NULL);
    f->length = files_u32(size);
    return f;
}

// D-4: the save folder and the current game. Every NULL of a stock file is FATAL_FILE (AD-7).
// [DR-1.0.1 #184] The host file is the place's stored name (files_place_path; CP_184 D-1).
static FILEOBJ *files_open_disk(const FilesPlace *place, char mode)
{
    bool stock = place->store == FILES_CURRENT && content_manifest_find(place->rel) != NULL;
    char *path = files_place_path(place);
    if (path == NULL) {
        error_exit(0x334);
    }
    uint64_t size = 0;
    HostPathKind kind = host_path_kind(path, &size);
    void *data = NULL;
    size_t loaded = 0;
    bool ok = true;
    bool changed = false;
    if (mode == 'r' || mode == 'c') {
        ok = kind == HOST_PATH_FILE;
        if (ok && mode == 'c') {
            data = host_load_file(path, &loaded);
            ok = data != NULL;
            size = loaded;
        }
    } else if (mode == 'w') {
        ok = host_create_file(path);
        size = 0;
        changed = ok;
    } else if (kind == HOST_PATH_NONE) {
        ok = host_create_file(path);
        size = 0;
        changed = ok;
    } else {
        ok = kind == HOST_PATH_FILE;
    }
    if (!ok) {
        free(path);
        if (stock) {
            files_fatal_file(place);
        }
        return NULL;
    }
    if (changed) {
        files_drop_copies(place);
    }
    FILEOBJ *f =
        files_new_object(place, mode, path, data, loaded, data != NULL ? host_free : NULL, NULL);
    f->length = files_u32(size);
    f->stock = stock;
    return f;
}

// D-4: the hand-off store's records. [DR-1.0.1 #184] Under the entry's stored name (CP_184 D-1).
static FILEOBJ *files_open_handoff(const FilesPlace *place, char mode)
{
    char name[FILES_STORED_SIZE];
    files_stored_rel(place, name);
    FilesEntry *entry = files_entry_find(name);
    uint8_t *copy = NULL;
    if (mode == 'r' || mode == 'c') {
        if (entry == NULL) {
            return NULL;
        }
        if (mode == 'c') {
            copy = malloc(entry->size > 0 ? entry->size : 1);
            if (copy == NULL) {
                return NULL;
            }
            if (entry->size > 0) {
                memcpy(copy, entry->bytes, entry->size);
            }
        }
    } else if (entry != NULL && mode == 'w') {
        files_entry_empty(entry);
    } else if (entry == NULL) {
        entry = files_entry_create(name, NULL, 0);
        if (entry == NULL) {
            return NULL;
        }
    }
    entry->refs++;
    size_t size = entry->size;
    FILEOBJ *f = files_new_object(place, mode, NULL, copy, copy != NULL ? size : 0,
                                  copy != NULL ? free : NULL, entry);
    f->length = files_u32(size);
    return f;
}

// [DR-1.0.1 #57] D-4: the name through §4.4.1, the mode's first letter as the original maps it.
// Original: SJ file_open (CODE_15E1:1221)
FILEOBJ *file_open(const char *name, const char *mode)
{
    if (name == NULL || mode == NULL) {
        return NULL;
    }
    FilesPlace place;
    if (files_resolve(name, &place) != FILES_OK) {
        return NULL;
    }
    char m = mode[0] == 'r' || mode[0] == 'c' || mode[0] == 'w' ? mode[0] : 'a';
    switch (place.store) {
    case FILES_INSTALLATION:
        return files_open_installation(&place, m);
    case FILES_SAVE:
    case FILES_CURRENT:
        return files_open_disk(&place, m);
    case FILES_HANDOFF:
        return files_open_handoff(&place, m);
    default:
        return NULL; // FILES_ROOT holds no file
    }
}

// --------------------------------------------------------------------------- close and reset

// D-8: the cached write-back neither creates nor truncates; its failure is ignored.
static void files_write_back(FILEOBJ *f)
{
    if (f->path != NULL) {
        if (!host_write_at(f->path, 0, f->bytes, f->length)) {
            SJ_LOG("files: the write-back of %s failed; ignored", f->place.rel);
        }
        files_drop_copies(&f->place);
    } else if (f->entry != NULL && !files_entry_put(f->entry, 0, f->bytes, f->length)) {
        SJ_LOG("files: the write-back of %s failed; ignored", f->place.rel);
    }
}

// Takes f out of the registry; false when it is not there.
static bool files_unregister(FILEOBJ *f)
{
    for (FILEOBJ **at = &files_objects; *at != NULL; at = &(*at)->next) {
        if (*at == f) {
            *at = f->next;
            return true;
        }
    }
    return false;
}

// [DR-1.0.1 #57] D-8: an object no longer registered (closed, or dropped by files_reset) is left
// alone. Original: SJ file_close (CODE_15E1:1661)
void file_close(FILEOBJ *f)
{
    if (f == NULL || !files_unregister(f)) {
        return;
    }
    if (f->mode == 'c' && f->written) {
        files_write_back(f);
    }
    files_free_object(f);
}

// [DR-1.0.1 #57] D-11: as file_close without a write-back (AD-16).
void files_reset(void)
{
    while (files_objects != NULL) {
        FILEOBJ *f = files_objects;
        files_objects = f->next;
        files_free_object(f);
    }
    files_find_end(); // [DR-1.0.1 #186] CP_186 D-8: and the directory search
}

// ---------------------------------------------------------------------- reading and writing

// D-5: n bytes of avail from the position, n at most count, the position advanced.
static uint16_t files_take(FILEOBJ *f, void *buf, uint16_t count, const uint8_t *src, size_t avail)
{
    if (f->pos >= avail || count == 0) {
        return 0;
    }
    size_t left = avail - f->pos;
    uint16_t n = left < count ? (uint16_t)left : count;
    memcpy(buf, src + f->pos, n);
    f->pos += n;
    return n;
}

// [DR-1.0.1 #57] D-5. Original: SJ file_read (CODE_15E1:17CD)
uint16_t file_read(FILEOBJ *f, void *buf, uint32_t count)
{
    uint16_t n16 = (uint16_t)(count & 0xFFFFu);
    if (f == NULL || (buf == NULL && n16 > 0)) {
        return 0;
    }
    if (f->mode == 'c') {
        return files_take(f, buf, n16, f->bytes, f->length);
    }
    if (f->entry != NULL) {
        return files_take(f, buf, n16, f->entry->bytes, f->entry->size);
    }
    if (f->path != NULL && f->bytes == NULL) {
        size_t size = 0;
        void *copy = host_load_file(f->path, &size);
        if (copy == NULL) {
            if (f->stock) {
                files_fatal_file(&f->place);
            }
            return 0;
        }
        f->bytes = copy;
        f->size = size;
        f->free_bytes = host_free;
    }
    return files_take(f, buf, n16, f->bytes, f->size);
}

// [DR-1.0.1 #57] D-5. Original: SJ file_write (CODE_15E1:1965)
uint16_t file_write(FILEOBJ *f, const void *buf, uint32_t count)
{
    uint16_t n16 = (uint16_t)(count & 0xFFFFu);
    if (f == NULL || (buf == NULL && n16 > 0)) {
        return 0;
    }
    if (f->place.store == FILES_INSTALLATION) {
        files_fatal_port("file_write", NULL, FILES_OK, &f->place);
    }
    if (f->mode == 'c') {
        // The original sets flag bit 1 before vmem_cache_file_write, which cuts at the length.
        f->written = true;
        if (f->pos >= f->length || n16 == 0) {
            return 0;
        }
        uint32_t left = f->length - f->pos;
        uint16_t n = left < n16 ? (uint16_t)left : n16;
        memcpy(f->bytes + f->pos, buf, n);
        f->pos += n;
        return n;
    }
    if (n16 == 0) {
        return 0; // Borland's __write of 0 bytes
    }
    if (f->entry != NULL) {
        if (f->mode == 'a') {
            f->pos = files_u32(f->entry->size);
        }
        if (!files_entry_put(f->entry, f->pos, buf, n16)) {
            return 0;
        }
        f->pos += n16;
        return n16;
    }
    if (f->mode == 'a') {
        uint64_t size = 0;
        if (host_path_kind(f->path, &size) == HOST_PATH_FILE) {
            f->pos = files_u32(size);
        }
    }
    bool ok = host_write_at(f->path, f->pos, buf, n16);
    files_drop_copies(&f->place);
    if (!ok) {
        return 0;
    }
    f->pos += n16;
    return n16;
}

// ------------------------------------------------------------------------ seeking and the rest

// [DR-1.0.1 #57] D-7. Original: SJ file_seek (CODE_15E1:1A7C)
int32_t file_seek(FILEOBJ *f, int32_t offset, int32_t whence)
{
    if (f == NULL) {
        return 0;
    }
    if (whence < 0 || whence > 2) {
        files_fatal_port("file_seek", NULL, FILES_OK, &f->place);
    }
    if (f->mode == 'c') {
        // The cached seek adds the FILE pointer field into SEEK_END's sum, so it always fails;
        // the target wraps as the original's unsigned 32-bit sum.
        if (whence == 2) {
            return 1;
        }
        uint32_t target = (whence == 0 ? 0u : f->pos) + (uint32_t)offset;
        if (target >= f->length) {
            return 1;
        }
        f->pos = target;
        return 0;
    }
    int64_t base = 0;
    if (whence == 1) {
        base = f->pos;
    } else if (whence == 2) {
        base = (int64_t)files_u32(files_current_size(f));
    }
    int64_t target = base + offset;
    if (target < 0 || target > (int64_t)UINT32_MAX) {
        return -1;
    }
    f->pos = (uint32_t)target;
    return 0;
}

// [DR-1.0.1 #57] D-7: the position's bits as a signed value, wrapped explicitly.
// Original: SJ file_tell (CODE_15E1:06F1)
int32_t file_tell(FILEOBJ *f)
{
    if (f == NULL) {
        return 0;
    }
    return f->pos <= (uint32_t)INT32_MAX ? (int32_t)f->pos
                                         : (int32_t)(f->pos - 0x80000000u) + INT32_MIN;
}

// [DR-1.0.1 #57] D-7. Original: SJ file_flush (CODE_15E1:05C3)
int32_t file_flush(FILEOBJ *f) { return f == NULL || f->mode == 'c' ? -1 : 0; }

// [DR-1.0.1 #57] D-7. Original: SJ file_getc (CODE_15E1:04B7)
uint8_t file_getc(FILEOBJ *f)
{
    uint8_t b = 0xFF;
    if (f != NULL) {
        file_read(f, &b, 1);
    }
    return b;
}

// [DR-1.0.1 #57] D-7. Original: SJ file_ungetc (CODE_15E1:04E5)
char file_ungetc(char c, FILEOBJ *f)
{
    if (f != NULL) {
        file_seek(f, -1, 1);
    }
    return c;
}

// [DR-1.0.1 #57] D-7: the original's loop and unsigned limit, with AD-13 (a)'s terminator right
// after the last byte read instead of one byte further. Original: SJ file_gets (CODE_15E1:0514)
char *file_gets(FILEOBJ *f, char *buf, int32_t n)
{
    if (f == NULL || buf == NULL) {
        return buf;
    }
    uint32_t limit = (uint32_t)n - 1u;
    uint32_t count = 0;
    char *at = buf;
    bool newline = false;
    while (count < limit) {
        if (file_read(f, at, 1) == 0) {
            break;
        }
        if (*at == '\n') {
            newline = true;
            break;
        }
        at++;
        count++;
    }
    if (count == 0) {
        return NULL;
    }
    at[newline ? 1 : 0] = '\0';
    return buf;
}

// [DR-1.0.1 #57] D-7: the block is mem_alloc's, named after the file; the read takes the length's
// low word, as the original's 16-bit file_read (AD-13 (b)). Original: SJ file_load (CODE_15E1:227A)
void *file_load(const char *name)
{
    FILEOBJ *f = file_open(name, "r");
    if (f == NULL) {
        return NULL;
    }
    void *block = mem_alloc(name, f->length);
    if (block == NULL) {
        file_close(f);
        error_exit(0x91D);
    }
    file_read(f, block, f->length);
    file_close(f);
    return block;
}

// [DR-1.0.1 #57] D-7.
uint32_t files_open_length(const FILEOBJ *f) { return f != NULL ? f->length : 0; }

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
