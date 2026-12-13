// [DR-1.0.1 #27] [DR-1.0.1 #54] Public header of module engine/content: the content registry, the
// only reader of the installation (TA-1.0.1 §3, §4.6; TA-1.0.1.2 §4.2; seam 5). #54 gives §4.2's
// whole API (coding plan CP_54 D-3 to D-9): the committed manifest, the installation's index and
// reads, FL-1's check and the LIB archives' entries. Every block it returns is freed with
// content_free; ContentCheck's folder with content_check_free. Main thread only (TA-1.0.1.2 §7).
#ifndef SJ_ENGINE_CONTENT_CONTENT_H
#define SJ_ENGINE_CONTENT_CONTENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// [DR-1.0.1 #54] The bound of ContentCheck's first problems (TA-1.0.1.2 §4.2, AD-10).
#define CONTENT_CHECK_FIRST 10

// [DR-1.0.1 #54] TA-1.0.1.2 §4.2's types.
typedef enum ContentNeed { CONTENT_REQUIRED, CONTENT_OPTIONAL } ContentNeed;
typedef enum ContentStatus { CONTENT_OK, CONTENT_MISSING, CONTENT_UNREADABLE } ContentStatus;
typedef struct ContentEntry {
    const char *name;
    ContentNeed need;
} ContentEntry;
typedef struct ContentCheck {
    char *game_dir;                         /* the folder checked (content_check_free) */
    bool listed;                            /* false: that folder cannot be listed */
    size_t missing, unreadable;             /* counts over the required entries */
    size_t first_count;                     /* at most CONTENT_CHECK_FIRST */
    const char *first[CONTENT_CHECK_FIRST]; /* the first problems, in the manifest's order */
    ContentStatus first_status[CONTENT_CHECK_FIRST];
} ContentCheck;

// [DR-1.0.1 #54] The manifest (TA-1.0.1.2 AD-6): every file of a GOG installation the port reads,
// as upper-case 8.3 names in strictly ascending byte order, each required or optional. count (may
// be NULL) gets the number of entries. The table lives as long as the process.
const ContentEntry *content_manifest(size_t *count);

// [DR-1.0.1 #54] The manifest's entry of name, letter case ignored (ASCII); NULL for NULL, "", a
// name longer than 12 characters and any name outside the manifest.
const ContentEntry *content_manifest_find(const char *name);

// [DR-1.0.1 #54] FL-1's check (D-7). Zeroes *out, then checks folder's GAME\SPELLJAM when the
// folder holds both (letter case ignored, the first in byte order), else folder itself; game_dir
// is a copy of the path checked (NULL only for a NULL folder or a failed allocation). Every
// required entry is read once and released; optional entries are never looked at; the
// installation in use stays as it was. listed is false, with counts 0, when the folder checked
// cannot be listed. The first CONTENT_CHECK_FIRST problems are kept in the manifest's order, their
// names pointing into the manifest. True exactly when listed and both counts are 0; false for a
// NULL out.
bool content_check(const char *folder, ContentCheck *out);

// [DR-1.0.1 #54] Frees game_dir and zeroes *check; safe on a zeroed struct and on NULL.
void content_check_free(ContentCheck *check);

// [DR-1.0.1 #54] Indexes game_dir's and its ART folder's file names for the process, replacing the
// previous installation (D-3, D-4). False, leaving an installation without files, for NULL, a
// folder that cannot be listed or a failed allocation; an ART folder that cannot be listed leaves
// its names out. Before the first call there is no installation.
bool content_set_installation(const char *game_dir);

// [DR-1.0.1 #54] Reads a whole installation file at the call (D-5; TA-1.0.1.2 AD-5). A name
// without '\' is looked up in the index, the root's names before ART's, letter case ignored; a
// name with '\' is a path below the game directory as content_list reports it, refused when it
// has an empty, "." or ".." component, a '/' or a ':'. CONTENT_MISSING when no file of that name
// exists then (NULL arguments, no installation, a refused path, a file gone since the index was
// built, a folder); CONTENT_UNREADABLE when one exists and cannot be read. On OK *data is a
// NUL-terminated block of *size bytes (non-NULL for an empty file) to free with content_free;
// otherwise *data is NULL and *size 0.
ContentStatus content_load(const char *name, void **data, size_t *size);

// [DR-1.0.1 #54] Visits every file below the game directory, its sub-folders included, as a path
// relative to it with '\' between folders and names as on disk, in byte order (D-6). False,
// having visited nothing, when there is no installation, visit is NULL, a folder cannot be listed
// or an allocation fails; false also when visit returns false, which stops the visits.
bool content_list(bool (*visit)(const char *rel, void *ctx), void *ctx);

// [DR-1.0.1 #54] [DR-1.0.1 #56] Entry index of the LIB archive lib, read whole through content_load
// at each call (D-8; SJ_decomp docs/formats/LIB.md "Layout"). The kind comes from lib's final
// component: TILE<digits>.LIB holds 585-byte tiles back to back, STORY.LIB a 100-slot table, any
// other name a 256-slot table of u32 little-endian offsets (FFFFFFFFh: empty), an entry running to
// the next used slot's offset or to the end. CONTENT_MISSING for an empty slot, an index past the
// table or the last whole tile, or a missing archive; CONTENT_UNREADABLE for an unreadable archive,
// one shorter than its table, or an offset past the end or below the entry's. On OK *data holds
// the entry's *size bytes with no NUL terminator after them (non-NULL for an empty entry);
// otherwise *data is NULL and *size 0. The block is freed with content_free.
ContentStatus content_lib_entry(const char *lib, uint16_t index, void **data, size_t *size);

// [DR-1.0.1 #54] Frees a block content_load or content_lib_entry returned; NULL does nothing.
void content_free(void *data);

#endif
