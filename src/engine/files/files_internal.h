// [DR-1.0.1 #57] Private to engine/files (not in its HEADERS): the object and the hand-off entry
// the sources share, and their shared helpers (TA-1.0.1.2 §4.4.2-§4.4.5; coding plan CP_57 D-1 to
// D-3, D-9). files.c holds the namespace and the place-to-path join, files_layer.c the objects and
// the file layer, files_handoff.c the hand-off store, files_dos.c the DOS calls. Every block here
// comes from the C library's malloc, never from mem_alloc, which mem_reset frees (TA-1.0.1.2 §4.1).
// Main thread only (TA-1.0.1.2 §7).
#ifndef SJ_ENGINE_FILES_FILES_INTERNAL_H
#define SJ_ENGINE_FILES_FILES_INTERNAL_H

#include "engine/files/files.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// D-3: the host's path separator, as engine/content joins ('\' on Windows; _WIN32 needs no header).
#ifdef _WIN32
#define FILES_SEP '\\'
#else
#define FILES_SEP '/'
#endif

// D-9: one record of the hand-off store. A named record is what the namespace finds under name
// (unique among the named ones); an unnamed one lives only while objects hold it (refs) and is
// freed with the last. bytes may be NULL when size is 0.
typedef struct FilesEntry FilesEntry;
struct FilesEntry {
    char *name; /* upper case */
    uint8_t *bytes;
    size_t size;
    bool named;
    size_t refs; /* the objects holding it */
    FilesEntry *next;
};

// D-2: what frees an object's block (content_free, host_free or free).
typedef void (*FilesFree)(void *block);

// D-2: one open object. "Objects of one file" share store and rel (D-3), both canonical.
struct FILEOBJ {
    FilesPlace place;
    char mode;       /* 'r', 'w', 'c' or 'a' */
    bool written;    /* a 'c' object written to (the original's flag bit 1) */
    bool stock;      /* a shop's stock file in the current game: its failures are FATAL_FILE */
    uint32_t length; /* at the open (+12h) */
    uint32_t pos;    /* +2Ah */
    char *path;      /* a disk store's host path; NULL otherwise */
    uint8_t *bytes;  /* a 'c' object's bytes, an installation object's, a disk object's read copy */
    size_t size;     /* bytes' count */
    FilesFree free_bytes;
    FilesEntry *entry; /* a hand-off object's record, held (refs) */
    FILEOBJ *next;     /* the registry */
};

// files.c, D-3: folder and rel joined with FILES_SEP, which is not doubled after a folder ending
// in '\' or '/'; "" gives the folder itself; rel's '\' become FILES_SEP. A malloc'ed string, NULL
// for a failed allocation.
char *files_join(const char *folder, const char *rel);

// [DR-1.0.1 #184] The size of a stored rel, its terminator included: ".GSF" becomes "_save.sav".
#define FILES_STORED_SIZE (FILES_REL_SIZE + 5)

// [DR-1.0.1 #184] files.c, CP_184 D-1 (TA-1.0.1.7 §4.2): the place's rel as the store holds it. In
// the save folder a last component NAME.GSF is NAME_save.sav and NAME.!GS NAME_save.bak; in the
// hand-off store NAME_SAVE.SAV and NAME_SAVE.BAK, the entry's name. Any other rel, and every rel
// of another store, unchanged.
void files_stored_rel(const FilesPlace *place, char out[FILES_STORED_SIZE]);

// [DR-1.0.1 #184] files.c, CP_184 D-2: whether the place's last component's base is a device's
// name (a save CON.GSF's), which is never taken as a folder.
bool files_place_device(const FilesPlace *place);

// files.c, D-3: the host path of a disk store's place, files_join of its store's folder and rel; a
// malloc'ed string, NULL for another store, an unset folder or a failed allocation.
// [DR-1.0.1 #184] The rel is the stored one (files_stored_rel): a file's path.
char *files_place_path(const FilesPlace *place);

// [DR-1.0.1 #184] files.c, CP_184 D-1: as files_place_path under the place's own rel: the path a
// folder is reached at.
char *files_place_folder_path(const FilesPlace *place);

// files_layer.c, D-6: drops the read copy of every open object of place (disk stores only; 'c'
// objects keep their bytes).
void files_drop_copies(const FilesPlace *place);

// files_layer.c, D-10: proc_fatal(FATAL_PORT, 0, "<function> <shown>"), shown being the place's
// rel when resolved (err FILES_OK) and the name as given otherwise.
_Noreturn void files_fatal_port(const char *function, const char *name, FilesError err,
                                const FilesPlace *place);

// [DR-1.0.1 #186] files_find.c, CP_186 D-8: the live directory search ends, its entries freed;
// files_reset calls it.
void files_find_end(void);

// files_handoff.c, D-9: the named record called name; NULL when none.
FilesEntry *files_entry_find(const char *name);

// files_handoff.c, D-9: a new named record called name holding a copy of size bytes of bytes (NULL
// with size 0: empty), not held by any object; the caller has checked that no named record has
// that name. NULL for a failed allocation.
FilesEntry *files_entry_create(const char *name, const void *bytes, size_t size);

// files_handoff.c, D-9: the record loses its name; freed at once when no object holds it.
void files_entry_unname(FilesEntry *entry);

// files_handoff.c, D-9: one object stops holding the record; an unnamed record is freed with its
// last holder.
void files_entry_release(FilesEntry *entry);

// files_handoff.c, D-5, D-8: writes count bytes of src at offset, growing the record and zeroing
// any gap before offset (TA-1.0.1.2 AD-13 (e)). False, the record as it was, for a failed
// allocation.
bool files_entry_put(FilesEntry *entry, uint64_t offset, const void *src, size_t count);

// files_handoff.c, D-4: the record's bytes are emptied in place (its holders see it empty).
void files_entry_empty(FilesEntry *entry);

// files_handoff.c, D-9: the record's name becomes name, in place; false for a failed allocation.
bool files_entry_rename(FilesEntry *entry, const char *name);

#endif
