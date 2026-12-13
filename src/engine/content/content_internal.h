// [DR-1.0.1 #54] Private to engine/content (not in its HEADERS): the index type and the helpers
// content.c, content_check.c and content_lib.c share (TA-1.0.1.2 §4.2, AD-5; coding plan CP_54
// D-1, D-3). All memory here comes from the C library's malloc, never from mem_alloc (TA-1.0.1.2
// §4.1: no engine process state from it).
#ifndef SJ_ENGINE_CONTENT_CONTENT_INTERNAL_H
#define SJ_ENGINE_CONTENT_CONTENT_INTERNAL_H

#include "engine/content/content.h"

#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>

// The host's path separator: '\' on Windows, '/' elsewhere (_WIN32 is predefined; no header).
#ifdef _WIN32
#define CONTENT_SEP '\\'
#else
#define CONTENT_SEP '/'
#endif

// A key's buffer: names longer than CONTENT_KEY_MAX - 1 characters are never found.
#define CONTENT_KEY_MAX 256

// One name of a folder: its key (ASCII a-z upper-cased) and its name on disk.
typedef struct ContentName {
    char *key;
    char *name;
} ContentName;

// The names of one kind of entry in one folder, sorted by key, then by name on disk, both in byte
// order (content_names_sort).
typedef struct ContentNames {
    ContentName *items;
    size_t count;
    size_t cap;
} ContentNames;

// An installation's index (D-3): the game directory's path, whether it could be listed, and the
// file names of the root and of its ART folder (the root's first folder keyed ART).
typedef struct ContentIndex {
    char *game_dir;
    char *art_dir; /* the ART folder's host path; NULL without one */
    bool listed;
    ContentNames root;
    ContentNames art;
} ContentIndex;

// A malloc'ed copy of s (no strdup: MSVC C4996); NULL for NULL or a failed allocation.
char *content_copy(const char *s);

// base and name joined with CONTENT_SEP, which is not doubled after a base ending in '\' or '/';
// NULL for a failed allocation.
char *content_join(const char *base, const char *name);

// Writes name's key (ASCII a-z upper-cased) into key; false when it does not fit in size bytes.
bool content_upper(const char *name, char *key, size_t size);

// Lists path's FILE entries into files and its FOLDER entries into folders (either may be NULL:
// not collected), each sorted. False when path cannot be listed or an allocation fails; the lists
// then hold whatever they had collected, for content_names_free.
bool content_names_list(const char *path, ContentNames *files, ContentNames *folders);

// The first name of names whose key equals key (the first in content_names_list's order); NULL
// when none.
const ContentName *content_names_find(const ContentNames *names, const char *key);

// Frees every name and zeroes *names.
void content_names_free(ContentNames *names);

// Builds index for game_dir (D-3, D-4): false, with listed false and no names, for NULL, a folder
// that cannot be listed or a failed allocation; an ART folder that cannot be listed leaves its
// names out. game_dir is copied even when it cannot be listed.
bool content_index_build(ContentIndex *index, const char *game_dir);

// Frees what index holds and zeroes it.
void content_index_free(ContentIndex *index);

// The host path of name (no '\') in index, the root before ART, letter case ignored: a malloc'ed
// string, or NULL when the index has no such name (*found false) or the path cannot be allocated
// (*found true).
char *content_index_path(const ContentIndex *index, const char *name, bool *found);

// A read that host_load_file could not make, classified at once (D-5): CONTENT_UNREADABLE when
// path names a file or other entry, CONTENT_MISSING when nothing or a folder is there.
ContentStatus content_failed_read(const char *path);

#endif
