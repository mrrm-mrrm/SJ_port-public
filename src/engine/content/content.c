// [DR-1.0.1 #27] [DR-1.0.1 #54] Module engine/content: the content registry, the only reader of the
// installation (TA-1.0.1 §3, §4.6; TA-1.0.1.2 §4.2, AD-5; seam 5). #54 (coding plan CP_54 D-1, D-3
// to D-6, D-9, D-12): the index of an installation's names, content_manifest_find, the
// installation in use, whole-file reads and the listing; the check is content_check.c's, the LIB
// entries content_lib.c's, the table content_manifest.c's. Memory comes from the C library's
// malloc, never from mem_alloc (TA-1.0.1.2 §4.1); blocks of file data are host_load_file's. The
// layer is the platform's, so nothing here traces (TA-1.0.1 §4.1); SJ_LOG only. Main thread only
// (TA-1.0.1.2 §7). The #27 anchor's check of AD-1's standard stays.
#include "engine/content/content.h"
#include "content_internal.h"

#include "engine/trace/trace.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded by a length computed beside it; the analyzer asks for Annex
// K's _s functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// ------------------------------------------------------------------------------------- strings

// DOS names: only ASCII a-z change.
static char content_upper_char(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c; }

char *content_copy(const char *s)
{
    if (s == NULL) {
        return NULL;
    }
    size_t n = strlen(s) + 1;
    char *copy = malloc(n);
    if (copy != NULL) {
        memcpy(copy, s, n);
    }
    return copy;
}

// a, then sep unless it is '\0', then b, in one malloc'ed string; NULL for a failed allocation.
static char *content_concat(const char *a, char sep, const char *b)
{
    size_t na = strlen(a);
    size_t nsep = sep != '\0' ? 1 : 0;
    size_t nb = strlen(b);
    char *s = malloc(na + nsep + nb + 1);
    if (s != NULL) {
        memcpy(s, a, na);
        if (nsep != 0) {
            s[na] = sep;
        }
        memcpy(s + na + nsep, b, nb + 1);
    }
    return s;
}

char *content_join(const char *base, const char *name)
{
    size_t n = strlen(base);
    bool ends_sep = n > 0 && (base[n - 1] == '\\' || base[n - 1] == '/');
    return content_concat(base, ends_sep ? '\0' : CONTENT_SEP, name);
}

bool content_upper(const char *name, char *key, size_t size)
{
    size_t n = strlen(name);
    if (n >= size) {
        return false;
    }
    for (size_t i = 0; i <= n; i++) {
        key[i] = content_upper_char(name[i]);
    }
    return true;
}

// ----------------------------------------------------------------------------------- the names

// Appends name with its key; false for a failed allocation (names unchanged).
static bool content_names_add(ContentNames *names, const char *name)
{
    if (names->count == names->cap) {
        size_t cap = names->cap == 0 ? 64 : names->cap * 2;
        if (cap > SIZE_MAX / sizeof(ContentName)) {
            return false;
        }
        ContentName *items = realloc(names->items, cap * sizeof(ContentName));
        if (items == NULL) {
            return false;
        }
        names->items = items;
        names->cap = cap;
    }
    size_t n = strlen(name) + 1;
    char *key = malloc(n);
    char *copy = malloc(n);
    if (key == NULL || copy == NULL) {
        free(key);
        free(copy);
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        key[i] = content_upper_char(name[i]);
    }
    memcpy(copy, name, n);
    names->items[names->count].key = key;
    names->items[names->count].name = copy;
    names->count++;
    return true;
}

// By key, then by the name on disk, both in byte order (strcmp compares unsigned chars).
static int content_name_cmp(const void *a, const void *b)
{
    const ContentName *x = a;
    const ContentName *y = b;
    int c = strcmp(x->key, y->key);
    return c != 0 ? c : strcmp(x->name, y->name);
}

static void content_names_sort(ContentNames *names)
{
    if (names->count > 1) {
        qsort(names->items, names->count, sizeof(ContentName), content_name_cmp);
    }
}

typedef struct ContentListing {
    ContentNames *files;
    ContentNames *folders;
} ContentListing;

// One entry of content_names_list: a FILE or FOLDER into its list when that list is collected;
// anything else skipped.
static bool content_listing_entry(const char *name, HostPathKind kind, void *ctx)
{
    const ContentListing *listing = ctx;
    ContentNames *names = kind == HOST_PATH_FILE     ? listing->files
                          : kind == HOST_PATH_FOLDER ? listing->folders
                                                     : NULL;
    return names == NULL || content_names_add(names, name);
}

bool content_names_list(const char *path, ContentNames *files, ContentNames *folders)
{
    ContentListing listing = {files, folders};
    bool ok = host_list_folder(path, content_listing_entry, &listing);
    if (ok && files != NULL) {
        content_names_sort(files);
    }
    if (ok && folders != NULL) {
        content_names_sort(folders);
    }
    return ok;
}

// The lowest position whose key is not below key, so a duplicate key gives its first name.
const ContentName *content_names_find(const ContentNames *names, const char *key)
{
    size_t lo = 0;
    size_t hi = names->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (strcmp(names->items[mid].key, key) < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo < names->count && strcmp(names->items[lo].key, key) == 0) {
        return &names->items[lo];
    }
    return NULL;
}

void content_names_free(ContentNames *names)
{
    for (size_t i = 0; i < names->count; i++) {
        free(names->items[i].key);
        free(names->items[i].name);
    }
    free(names->items);
    memset(names, 0, sizeof *names);
}

// ----------------------------------------------------------------------------------- the index

bool content_index_build(ContentIndex *index, const char *game_dir)
{
    memset(index, 0, sizeof *index);
    if (game_dir == NULL) {
        return false;
    }
    index->game_dir = content_copy(game_dir);
    ContentNames folders = {0};
    bool ok = index->game_dir != NULL && content_names_list(game_dir, &index->root, &folders);
    if (ok) {
        const ContentName *art = content_names_find(&folders, "ART");
        if (art != NULL) {
            index->art_dir = content_join(game_dir, art->name);
            ok = index->art_dir != NULL;
            if (ok && !content_names_list(index->art_dir, &index->art, NULL)) {
                SJ_LOG("content: %s cannot be listed; its names are left out", index->art_dir);
                content_names_free(&index->art);
            }
        }
    }
    content_names_free(&folders);
    if (!ok) {
        content_names_free(&index->root);
        content_names_free(&index->art);
        free(index->art_dir);
        index->art_dir = NULL;
        return false;
    }
    index->listed = true;
    return true;
}

void content_index_free(ContentIndex *index)
{
    free(index->game_dir);
    free(index->art_dir);
    content_names_free(&index->root);
    content_names_free(&index->art);
    memset(index, 0, sizeof *index);
}

char *content_index_path(const ContentIndex *index, const char *name, bool *found)
{
    *found = false;
    char key[CONTENT_KEY_MAX];
    if (!index->listed || name == NULL || !content_upper(name, key, sizeof key)) {
        return NULL;
    }
    const char *dir = index->game_dir;
    const ContentName *hit = content_names_find(&index->root, key);
    if (hit == NULL && index->art_dir != NULL) {
        dir = index->art_dir;
        hit = content_names_find(&index->art, key);
    }
    if (hit == NULL) {
        return NULL;
    }
    *found = true;
    return content_join(dir, hit->name);
}

ContentStatus content_failed_read(const char *path)
{
    HostPathKind kind = host_path_kind(path, NULL);
    if (kind == HOST_PATH_FILE || kind == HOST_PATH_OTHER) {
        SJ_LOG("content: %s cannot be read", path);
        return CONTENT_UNREADABLE;
    }
    return CONTENT_MISSING;
}

// --------------------------------------------------------------------------------- the manifest

// D-9: a copy of up to 12 characters (8.3), upper-cased, binary-searched in the sorted table.
const ContentEntry *content_manifest_find(const char *name)
{
    char key[13];
    if (name == NULL || name[0] == '\0' || !content_upper(name, key, sizeof key)) {
        return NULL;
    }
    size_t count = 0;
    const ContentEntry *table = content_manifest(&count);
    size_t lo = 0;
    size_t hi = count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        int c = strcmp(table[mid].name, key);
        if (c == 0) {
            return &table[mid];
        }
        if (c < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return NULL;
}

// ------------------------------------------------------------------------ the installation

// The installation in use for the process (D-4): zeroed, so not listed, before the first
// content_set_installation.
static ContentIndex content_installation;

bool content_set_installation(const char *game_dir)
{
    ContentIndex index;
    bool ok = content_index_build(&index, game_dir);
    if (!ok) {
        SJ_LOG("content: %s cannot be listed; the installation has no files",
               game_dir != NULL ? game_dir : "(null)");
    }
    content_index_free(&content_installation);
    content_installation = index;
    return ok;
}

// D-5: a path below the game directory, its components separated by '\': none empty (so no
// leading, trailing or doubled '\'), none "." or "..", and no '/' or ':' anywhere.
static bool content_path_valid(const char *rel)
{
    if (strchr(rel, '/') != NULL || strchr(rel, ':') != NULL) {
        return false;
    }
    const char *p = rel;
    for (;;) {
        const char *end = strchr(p, '\\');
        size_t len = end != NULL ? (size_t)(end - p) : strlen(p);
        if (len == 0 || (len == 1 && p[0] == '.') || (len == 2 && p[0] == '.' && p[1] == '.')) {
            return false;
        }
        if (end == NULL) {
            return true;
        }
        p = end + 1;
    }
}

// The host path of a valid relative path: the game directory joined with it, its '\' made the
// host's separator; NULL for a failed allocation.
static char *content_rel_path(const char *game_dir, const char *rel)
{
    char *path = content_join(game_dir, rel);
    if (path != NULL) {
        for (char *c = path + strlen(game_dir); *c != '\0'; c++) {
            if (*c == '\\') {
                *c = CONTENT_SEP;
            }
        }
    }
    return path;
}

// D-5.
ContentStatus content_load(const char *name, void **data, size_t *size)
{
    if (data != NULL) {
        *data = NULL;
    }
    if (size != NULL) {
        *size = 0;
    }
    if (name == NULL || data == NULL || size == NULL || !content_installation.listed) {
        return CONTENT_MISSING;
    }
    char *path = NULL;
    if (strchr(name, '\\') == NULL) {
        bool found = false;
        path = content_index_path(&content_installation, name, &found);
        if (path == NULL) {
            if (found) {
                SJ_LOG("content: %s cannot be read (no memory for its path)", name);
                return CONTENT_UNREADABLE;
            }
            return CONTENT_MISSING;
        }
    } else {
        if (!content_path_valid(name)) {
            return CONTENT_MISSING;
        }
        path = content_rel_path(content_installation.game_dir, name);
        if (path == NULL) {
            SJ_LOG("content: %s cannot be read (no memory for its path)", name);
            return CONTENT_UNREADABLE;
        }
    }
    size_t n = 0;
    void *bytes = host_load_file(path, &n);
    ContentStatus status = CONTENT_OK;
    if (bytes != NULL) {
        *data = bytes;
        *size = n;
    } else {
        status = content_failed_read(path);
    }
    free(path);
    return status;
}

// --------------------------------------------------------------------------------- the listing

// The relative paths content_list collects (D-6).
typedef struct ContentPaths {
    char **items;
    size_t count;
    size_t cap;
} ContentPaths;

// Takes path; false, freeing it, for a failed allocation.
static bool content_paths_add(ContentPaths *paths, char *path)
{
    if (paths->count == paths->cap) {
        size_t cap = paths->cap == 0 ? 256 : paths->cap * 2;
        char **items =
            cap <= SIZE_MAX / sizeof(char *) ? realloc(paths->items, cap * sizeof(char *)) : NULL;
        if (items == NULL) {
            free(path);
            return false;
        }
        paths->items = items;
        paths->cap = cap;
    }
    paths->items[paths->count++] = path;
    return true;
}

static void content_paths_free(ContentPaths *paths)
{
    for (size_t i = 0; i < paths->count; i++) {
        free(paths->items[i]);
    }
    free(paths->items);
    memset(paths, 0, sizeof *paths);
}

static int content_path_cmp(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

// One folder of content_list's walk: its host path and its path relative to the game directory
// ("" at the game directory).
typedef struct ContentWalk {
    ContentPaths *paths;
    const char *host_dir;
    const char *rel_dir;
} ContentWalk;

static bool content_walk(ContentPaths *paths, const char *host_dir, const char *rel_dir);

// One entry: a FILE's relative path collected, a FOLDER walked, anything else skipped; false for
// a failed allocation or a folder that cannot be listed, which stops the walk.
static bool content_walk_entry(const char *name, HostPathKind kind, void *ctx)
{
    const ContentWalk *walk = ctx;
    if (kind != HOST_PATH_FILE && kind != HOST_PATH_FOLDER) {
        return true;
    }
    char *rel =
        walk->rel_dir[0] == '\0' ? content_copy(name) : content_concat(walk->rel_dir, '\\', name);
    if (rel == NULL) {
        return false;
    }
    if (kind == HOST_PATH_FILE) {
        return content_paths_add(walk->paths, rel);
    }
    char *host = content_join(walk->host_dir, name);
    bool ok = host != NULL && content_walk(walk->paths, host, rel);
    free(host);
    free(rel);
    return ok;
}

static bool content_walk(ContentPaths *paths, const char *host_dir, const char *rel_dir)
{
    ContentWalk walk = {paths, host_dir, rel_dir};
    return host_list_folder(host_dir, content_walk_entry, &walk);
}

// D-6: everything collected first, so a failed listing visits nothing; then sorted and visited.
bool content_list(bool (*visit)(const char *rel, void *ctx), void *ctx)
{
    if (visit == NULL || !content_installation.listed) {
        return false;
    }
    ContentPaths paths = {0};
    bool ok = content_walk(&paths, content_installation.game_dir, "");
    if (ok && paths.count > 1) {
        qsort(paths.items, paths.count, sizeof(char *), content_path_cmp);
    }
    for (size_t i = 0; ok && i < paths.count; i++) {
        ok = visit(paths.items[i], ctx);
    }
    content_paths_free(&paths);
    return ok;
}

void content_free(void *data) { host_free(data); }

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
