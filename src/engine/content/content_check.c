// [DR-1.0.1 #54] engine/content: FL-1's check of a folder (TA-1.0.1.2 §4.2 "The check", GD-1.0.1
// FL-1 steps 2 and 3, AC-2; TA-1.0.1 §4.6; coding plan CP_54 D-7). It builds an index of its own,
// so the installation in use stays as it was, and reads every required manifest entry once,
// releasing it at once; optional entries are never looked up. Port-only platform code: no trace,
// main thread only (TA-1.0.1.2 §7).
#include "engine/content/content.h"
#include "content_internal.h"

#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded by a length computed beside it; the analyzer asks for Annex
// K's _s functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The host path of folder's first sub-folder keyed key (the first in byte order); NULL when folder
// cannot be listed, holds none, or the path cannot be allocated.
static char *content_check_sub(const char *folder, const char *key)
{
    ContentNames folders = {0};
    char *path = NULL;
    if (content_names_list(folder, NULL, &folders)) {
        const ContentName *hit = content_names_find(&folders, key);
        if (hit != NULL) {
            path = content_join(folder, hit->name);
        }
    }
    content_names_free(&folders);
    return path;
}

// One required entry: absent from the index, MISSING; present, read whole and released, a failed
// read classified at once (D-5).
static ContentStatus content_check_entry(const ContentIndex *index, const char *name)
{
    bool found = false;
    char *path = content_index_path(index, name, &found);
    if (path == NULL) {
        return found ? CONTENT_UNREADABLE : CONTENT_MISSING;
    }
    size_t size = 0;
    void *bytes = host_load_file(path, &size);
    ContentStatus status = bytes != NULL ? CONTENT_OK : content_failed_read(path);
    host_free(bytes);
    free(path);
    return status;
}

// D-7: <folder>\GAME\SPELLJAM when folder holds both, else folder.
bool content_check(const char *folder, ContentCheck *out)
{
    if (out == NULL) {
        return false;
    }
    memset(out, 0, sizeof *out);
    if (folder == NULL) {
        return false;
    }
    char *game = content_check_sub(folder, "GAME");
    char *spelljam = game != NULL ? content_check_sub(game, "SPELLJAM") : NULL;
    free(game);
    out->game_dir = spelljam != NULL ? spelljam : content_copy(folder);
    if (out->game_dir == NULL) {
        return false;
    }
    ContentIndex index;
    if (!content_index_build(&index, out->game_dir)) {
        content_index_free(&index);
        return false;
    }
    out->listed = true;
    size_t count = 0;
    const ContentEntry *manifest = content_manifest(&count);
    for (size_t i = 0; i < count; i++) {
        if (manifest[i].need != CONTENT_REQUIRED) {
            continue;
        }
        ContentStatus status = content_check_entry(&index, manifest[i].name);
        if (status == CONTENT_OK) {
            continue;
        }
        if (status == CONTENT_MISSING) {
            out->missing++;
        } else {
            out->unreadable++;
        }
        if (out->first_count < CONTENT_CHECK_FIRST) {
            out->first[out->first_count] = manifest[i].name;
            out->first_status[out->first_count] = status;
            out->first_count++;
        }
    }
    content_index_free(&index);
    return out->missing == 0 && out->unreadable == 0;
}

void content_check_free(ContentCheck *check)
{
    if (check == NULL) {
        return;
    }
    free(check->game_dir);
    memset(check, 0, sizeof *check);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
