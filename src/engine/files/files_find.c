// [DR-1.0.1 #186] engine/files: the game's directory calls of row F2 (TA-1.0.1.7 §4.2 "The
// directory calls", AD-3; coding plan CP_186 D-1 to D-11). The five functions replace Borland RTL
// routines the original calls (SJ_decomp docs/platform-boundary.md row F2, docs/analysis/rtl.md
// "DOS and BIOS wrappers"): findfirst and findnext over the game's namespace, which list a folder
// of the save folder (files_resolve's rule 1 and host_list_folder) or the root C:\, and getdisk,
// setdisk and getcurdir, which give C:\SPELLJAM as the one drive and directory (GD-1.0.1 RL-15,
// PD-11). One search is live at a time; files_reset ends it (files_find_end). The search's memory
// is the C library's malloc, never mem_alloc (TA-1.0.1.2 §4.1). Port-only code: no SJ_TRACE_FN
// (TA-1.0.1.7 §4.1). Main thread only (TA-1.0.1.2 §7).
#include "engine/files/files.h"
#include "files_internal.h"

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

// D-4: the longest host name that can be an entry: NAME_save.sav with an 8-character NAME, longer
// than any DOS folder name (12).
#define FIND_HOST_NAME_MAX 17

// D-4: the save's stored suffix and its length.
#define FIND_SAVE_SUFFIX "_save.sav"
#define FIND_SAVE_SUFFIX_LEN 9

// D-4: an entry's game path, "C:\SPELLJAM\" (12), a rel (at most FILES_REL_SIZE - 1), '\', a host
// name (at most FIND_HOST_NAME_MAX) and "\." or ".GSF", with room to spare.
#define FIND_PATH_SIZE (12 + FILES_REL_SIZE + 1 + FIND_HOST_NAME_MAX + 8)

// D-5: DOS's search name, 8 characters of name and 3 of extension.
#define FIND_FCB_NAME 8
#define FIND_FCB_SIZE 11

#define FIND_ATTRIB_DIR 0x10u
#define FIND_ATTRIB_FILE 0x20u

// D-1: one entry of a search.
typedef struct FindEntry {
    char name[13];
    uint8_t attrib;
} FindEntry;

// D-1: the live search's entries (count 0: no search), its id, and the serial that only grows.
static FindEntry *find_entries;
static size_t find_count;
static uint32_t find_live;
static uint32_t find_serial;

// D-1: the entries a listing gathers before they become the live search's.
typedef struct FindList {
    FindEntry *items;
    size_t count;
    size_t cap;
    bool failed;             /* D-10: an allocation failed */
    const char *rel;         /* the directory's rel in the save folder */
    char fcb[FIND_FCB_SIZE]; /* the pattern's search name */
    uint16_t attrib;
} FindList;

// ------------------------------------------------------------------------------------ matching

static char find_upper(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c; }

// D-5: s as DOS's 11-character search name: name and extension split at the first '.' ("." and
// ".." are all name), upper-cased, padded with spaces; a part's characters past its width are
// ignored; in a pattern a '*' fills the rest of its part with '?' and ends that part.
static void find_fcb(const char *s, char out[FIND_FCB_SIZE])
{
    memset(out, ' ', FIND_FCB_SIZE);
    bool dots = strcmp(s, ".") == 0 || strcmp(s, "..") == 0;
    size_t at = 0;
    size_t width = FIND_FCB_NAME;
    char *part = out;
    bool ext = false;
    bool star = false;
    for (const char *p = s; *p != '\0'; p++) {
        if (*p == '.' && !dots && !ext) {
            ext = true;
            star = false;
            part = out + FIND_FCB_NAME;
            width = FIND_FCB_SIZE - FIND_FCB_NAME;
            at = 0;
        } else if (star || at >= width) {
            // ignored
        } else if (*p == '*') {
            while (at < width) {
                part[at++] = '?';
            }
            star = true;
        } else {
            part[at++] = find_upper(*p);
        }
    }
}

// D-5: every position of the pattern is '?' or the entry's own.
static bool find_match(const char pattern[FIND_FCB_SIZE], const char *name)
{
    char fcb[FIND_FCB_SIZE];
    find_fcb(name, fcb);
    for (size_t i = 0; i < FIND_FCB_SIZE; i++) {
        if (pattern[i] != '?' && pattern[i] != fcb[i]) {
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------------------------- entries

// D-1, D-5, D-10: name (at most 12 characters) appended when it matches the pattern and, for a
// directory, attrib has 10h; false for a failed allocation.
static bool find_add(FindList *list, const char *name, uint8_t attrib)
{
    if (!find_match(list->fcb, name) ||
        (attrib == FIND_ATTRIB_DIR && (list->attrib & FIND_ATTRIB_DIR) == 0)) {
        return true;
    }
    if (list->count == list->cap) {
        size_t cap = list->cap > 0 ? list->cap * 2 : 16;
        FindEntry *items = realloc(list->items, cap * sizeof *items);
        if (items == NULL) {
            list->failed = true;
            return false;
        }
        list->items = items;
        list->cap = cap;
    }
    FindEntry *entry = &list->items[list->count++];
    memset(entry, 0, sizeof *entry);
    memcpy(entry->name, name, strlen(name) + 1);
    entry->attrib = attrib;
    return true;
}

// D-4: whether host's name ends in _save.sav, letter case ignored, with at least one character
// before it.
static bool find_save_name(const char *name, size_t len)
{
    if (len <= FIND_SAVE_SUFFIX_LEN) {
        return false;
    }
    const char *suffix = name + len - FIND_SAVE_SUFFIX_LEN;
    for (size_t i = 0; i < FIND_SAVE_SUFFIX_LEN; i++) {
        if (find_upper(suffix[i]) != find_upper(FIND_SAVE_SUFFIX[i])) {
            return false;
        }
    }
    return true;
}

// D-4: one host entry of the directory. A folder is an entry when C:\SPELLJAM\<rel>\<name>\.
// resolves, a file <NAME>_save.sav when C:\SPELLJAM\<rel>\<NAME>.GSF does; the entry's name is
// the resolved place's last component. Host attributes are never read.
static bool find_visit(const char *name, HostPathKind kind, void *ctx)
{
    FindList *list = ctx;
    size_t len = strlen(name);
    if ((kind != HOST_PATH_FOLDER && kind != HOST_PATH_FILE) || len > FIND_HOST_NAME_MAX) {
        return true;
    }
    size_t keep = len;
    const char *tail = "\\.";
    if (kind == HOST_PATH_FILE) {
        if (!find_save_name(name, len)) {
            return true;
        }
        keep = len - FIND_SAVE_SUFFIX_LEN;
        tail = ".GSF";
    }
    char path[FIND_PATH_SIZE];
    snprintf(path, sizeof path, "C:\\SPELLJAM\\%s%s%.*s%s", list->rel,
             list->rel[0] != '\0' ? "\\" : "", (int)keep, name, tail);
    FilesPlace place;
    if (files_resolve(path, &place) != FILES_OK) {
        return true;
    }
    const char *sep = strrchr(place.rel, '\\');
    const char *last = sep != NULL ? sep + 1 : place.rel;
    return find_add(list, last, kind == HOST_PATH_FOLDER ? FIND_ATTRIB_DIR : FIND_ATTRIB_FILE);
}

// D-6: ascending strcmp order of the names, a folder before a file of the same name.
static int find_compare(const void *a, const void *b)
{
    const FindEntry *x = a;
    const FindEntry *y = b;
    int c = strcmp(x->name, y->name);
    if (c != 0) {
        return c;
    }
    return (int)x->attrib - (int)y->attrib;
}

// D-3: the directory's entries into list. FILES_SAVE: its host folder's, with "." and "..";
// FILES_ROOT "": SPELLJAM alone; anything else nothing. A folder that cannot be listed, or a
// listing that fails, finds nothing.
static void find_read(const FilesPlace *dir, FindList *list)
{
    if (dir->store == FILES_ROOT && dir->rel[0] == '\0') {
        find_add(list, "SPELLJAM", FIND_ATTRIB_DIR);
        return;
    }
    if (dir->store != FILES_SAVE) {
        return;
    }
    char *path = files_place_folder_path(dir);
    if (path == NULL) {
        list->failed = true;
        return;
    }
    list->rel = dir->rel;
    bool listed = host_list_folder(path, find_visit, list);
    free(path);
    if (!listed) {
        list->count = 0;
        return;
    }
    if (!find_add(list, ".", FIND_ATTRIB_DIR) || !find_add(list, "..", FIND_ATTRIB_DIR)) {
        list->count = 0;
    }
}

// D-2: the directory part of pattern, as the namespace resolves it: the text before the name
// pattern with '.' appended. FILES_OK and *dir, or the failure (a failed copy: FILES_NOT_FOUND,
// logged).
static FilesError find_directory(const char *pattern, const char **name, FilesPlace *dir)
{
    size_t start = 0;
    for (size_t i = 0; pattern[i] != '\0'; i++) {
        if (pattern[i] == '\\' || pattern[i] == '/') {
            start = i + 1;
        }
    }
    if (start == 0 && pattern[0] != '\0' && pattern[1] == ':') {
        start = 2;
    }
    *name = pattern + start;
    char *text = malloc(start + 2);
    if (text == NULL) {
        SJ_LOG("files: no memory for the directory of %s; nothing found", pattern);
        return FILES_NOT_FOUND;
    }
    memcpy(text, pattern, start);
    text[start] = '.';
    text[start + 1] = '\0';
    FilesError err = files_resolve(text, dir);
    free(text);
    return err;
}

// ------------------------------------------------------------------------------------ the search

// D-8: the live search ends.
void files_find_end(void)
{
    free(find_entries);
    find_entries = NULL;
    find_count = 0;
}

// D-7: entry k of the live search into *ff.
static void find_give(FilesFind *ff, size_t k)
{
    ff->ff_attrib = find_entries[k].attrib;
    memcpy(ff->ff_name, find_entries[k].name, sizeof ff->ff_name);
    ff->search = find_live;
    ff->next = (uint32_t)(k + 1);
}

// [DR-1.0.1 #186] D-2 to D-7, D-10: a new search, the directory read once.
// Original: SF3 findfirst (CODE_0000:242A)
int16_t files_findfirst(const char *pattern, FilesFind *ff, int16_t attrib)
{
    if (pattern == NULL || ff == NULL) {
        return -1;
    }
    files_find_end();
    find_live = ++find_serial;
    FindList list;
    memset(&list, 0, sizeof list);
    list.attrib = (uint16_t)attrib;
    const char *name = NULL;
    FilesPlace dir;
    if (find_directory(pattern, &name, &dir) == FILES_OK) {
        find_fcb(name, list.fcb);
        find_read(&dir, &list);
    }
    if (list.failed) {
        SJ_LOG("files: no memory to list %s; nothing found", pattern);
        list.count = 0;
    }
    if (list.count == 0) {
        free(list.items);
        return -1;
    }
    qsort(list.items, list.count, sizeof list.items[0], find_compare);
    find_entries = list.items;
    find_count = list.count;
    find_give(ff, 0);
    return 0;
}

// [DR-1.0.1 #186] D-7: the next entry of ff's search while it is the live one.
// Original: SF3 findnext (CODE_0000:245D)
int16_t files_findnext(FilesFind *ff)
{
    if (ff == NULL || ff->search != find_live || ff->next >= find_count) {
        return -1;
    }
    find_give(ff, ff->next);
    return 0;
}

// ---------------------------------------------------------------------------------- the drive

// [DR-1.0.1 #186] D-9: C: (GD-1.0.1 PD-11). Original: SF3 getdisk (CODE_0000:06E5)
int16_t files_getdisk(void) { return 2; }

// [DR-1.0.1 #186] D-9: selects nothing; 3, the letters up to C:, which no caller reads.
// Original: SF3 setdisk (CODE_0000:06FF)
int16_t files_setdisk(int16_t drive)
{
    (void)drive;
    return 3;
}

// [DR-1.0.1 #186] D-9: SPELLJAM, the current directory of C: (GD-1.0.1 RL-15).
// Original: SF3 getcurdir (CODE_0000:06A2)
int16_t files_getcurdir(int16_t drive, char *dir)
{
    if (dir == NULL || (drive != 0 && drive != 3)) {
        return -1;
    }
    memcpy(dir, "SPELLJAM", sizeof "SPELLJAM");
    return 0;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
