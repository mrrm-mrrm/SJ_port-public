// [DR-1.0.1 #27] [DR-1.0.1 #56] [DR-1.0.1 #57] Module engine/files: the game file namespace
// (TA-1.0.1 §3, §4.3). #56 gives TA-1.0.1.2 §4.4.1 (coding plan CP_56 D-1, D-8 to D-12):
// files_resolve, which applies TA-1.0.1 §4.3's rules lexically, without a disk or a host call, and
// files_set_places, which keeps the two disk stores' folders for the process in the C library's
// malloc, never mem_alloc (TA-1.0.1.2 §4.1). #57 adds the place-to-path join the stores use
// (coding plan CP_57 D-3); the rest of §4.4 is in files_layer.c, files_handoff.c and files_dos.c.
// Port-only code: no SJ_TRACE_FN (TA-1.0.1 §4.1). Main thread only (TA-1.0.1.2 §7). The #27
// anchor's check of AD-1's standard stays. [DR-1.0.1 #184] TA-1.0.1.7 §4.2's saves' names (coding
// plan CP_184 D-1, D-3 to D-5): the stored names a place takes on the host or as an entry, no save
// without a base, the device exemption of a save's last component, and rule 3 without TEMP.SJP.
#include "engine/files/files.h"
#include "files_internal.h"

#include "engine/content/content.h"
#include "engine/trace/trace.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded by a length checked beside it; the analyzer asks for Annex
// K's _s functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// D-10: the walk's bound below C:\, "SPELLJAM\" and a rel of at most FILES_REL_SIZE - 1.
#define FILES_WALK_MAX (9 + FILES_REL_SIZE - 1)

// D-9: a canonical 8.3 component, 8 + '.' + 3 characters.
#define FILES_COMPONENT_MAX 12

// D-12: the disk stores' folders, NULL while unset.
static char *files_save_folder;
static char *files_current_folder;

// ------------------------------------------------------------------------------------ the names

// D-8 step 2: a character as the namespace reads it, ASCII a-z upper-cased and '/' as '\'.
static char files_norm(char c)
{
    if (c >= 'a' && c <= 'z') {
        return (char)(c - 'a' + 'A');
    }
    return c == '/' ? '\\' : c;
}

static bool files_is_sep(char c) { return c == '\\' || c == '/'; }

// D-9: DOS's characters of a name (upper case already): A-Z, 0-9, !#$%&'()-@^_{}~ and the
// backquote. Space, control bytes, 7Fh, 80h-FFh and the requester's + , ; = [ ] " < > | and :
// are not among them (TA-1.0.1.2 AD-8, Q-2).
static bool files_char_ok(char c)
{
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
        return true;
    }
    return c != '\0' && strchr("!#$%&'()-@^_{}~`", c) != NULL;
}

typedef enum FilesComponent {
    FILES_COMPONENT_OK,
    FILES_COMPONENT_INVALID,
    FILES_COMPONENT_DEVICE
} FilesComponent;

// D-9, Q-2: a canonical component whose base, its first base characters, is one of DOS's device
// names.
static bool files_is_device(const char *canon, size_t base)
{
    if (base == 3) {
        return memcmp(canon, "CON", 3) == 0 || memcmp(canon, "PRN", 3) == 0 ||
               memcmp(canon, "AUX", 3) == 0 || memcmp(canon, "NUL", 3) == 0;
    }
    return base == 4 && (memcmp(canon, "COM", 3) == 0 || memcmp(canon, "LPT", 3) == 0) &&
           canon[3] >= '1' && canon[3] <= '9';
}

// D-9: checks the len characters at s as one component and writes its canonical form into out:
// upper case, a trailing '.' with no extension dropped ("S1." is "S1"). Valid: a base of 1-8
// characters, then optionally '.' and 0-3 more, or no base and '.' with 1-3 more. out is zeroed
// first, so it is a terminated string whatever the result.
static FilesComponent files_component(const char *s, size_t len, char out[FILES_COMPONENT_MAX + 1])
{
    memset(out, 0, FILES_COMPONENT_MAX + 1);
    size_t base = 0;
    size_t ext = 0;
    size_t k = 0;
    bool dot = false;
    for (size_t i = 0; i < len; i++) {
        char c = files_norm(s[i]);
        if (c == '.') {
            if (dot) {
                return FILES_COMPONENT_INVALID;
            }
            dot = true;
        } else if (!files_char_ok(c)) {
            return FILES_COMPONENT_INVALID;
        } else if (dot ? ++ext > 3 : ++base > 8) {
            return FILES_COMPONENT_INVALID;
        }
        out[k++] = c;
    }
    if (base == 0 && ext == 0) {
        return FILES_COMPONENT_INVALID; // "" or "."
    }
    if (dot && ext == 0) {
        k--;
    }
    out[k] = '\0';
    return files_is_device(out, base) ? FILES_COMPONENT_DEVICE : FILES_COMPONENT_OK;
}

// [DR-1.0.1 #184] CP_184 D-4: a canonical component with a save's extension or its backup's (GSF,
// !GS), the only ones a device's name may take as a save-folder place's last component (TA-1.0.1.7
// §4.2; GD-1.0.1 PD-70).
static bool files_save_ext(const char *canon)
{
    const char *dot = strchr(canon, '.');
    return dot != NULL && (strcmp(dot + 1, "GSF") == 0 || strcmp(dot + 1, "!GS") == 0);
}

// ------------------------------------------------------------------------------- rules 2 to 5

// D-11: base X with any extension, the empty one included (DOS's X.*).
static bool files_base_is(const char *name, const char *base)
{
    size_t n = strlen(base);
    return strncmp(name, base, n) == 0 && (name[n] == '\0' || name[n] == '.');
}

// D-11: <prefix>, one or more decimal digits, <suffix>.
static bool files_numbered(const char *name, const char *prefix, const char *suffix)
{
    size_t n = strlen(prefix);
    if (strncmp(name, prefix, n) != 0) {
        return false;
    }
    const char *digits = name + n;
    size_t count = 0;
    while (digits[count] >= '0' && digits[count] <= '9') {
        count++;
    }
    return count > 0 && strcmp(digits + count, suffix) == 0;
}

// D-11: the shops' stock files, STR<n>.INV, DRY<n>.INV and WRH<n>.INV (SJ_decomp
// docs/formats/LOCATIONS.md; TA-1.0.1.2 §4.4.1).
static bool files_stock(const char *name)
{
    return files_numbered(name, "STR", ".INV") || files_numbered(name, "DRY", ".INV") ||
           files_numbered(name, "WRH", ".INV");
}

static bool files_listed(const char *name, const char *const *list, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        if (strcmp(name, list[i]) == 0) {
            return true;
        }
    }
    return false;
}

// D-11: TA-1.0.1 §4.3 rule 2's named files; the stock files and DEFAULT.* are patterns.
static const char *const files_current_names[] = {
    "DEFAULT.PTY", "DEFAULT.CRW", "DEFAULT.PIM", "CREW.PIM",   "DEFAULT.CRG", "OP.CRG",
    "OPCREW.CRW",  "TEMP.CRW",    "PORT10.ROL",  "PORT20.ROL", "PORT21.ROL",  "PORT30.ROL",
    "PORT60.ROL",  "PORT70.ROL",  "CAPLOG.LOG",  "PREFS.DAT",
};

// D-11: TA-1.0.1 §4.3 rule 3's named files; TEMP<n>.SF is a pattern. [DR-1.0.1 #184] TEMP.SJP is
// no longer among them, so it is a bare name of rule 5 (TA-1.0.1.7 §4.2; CP_184 D-5).
static const char *const files_handoff_names[] = {
    "TEMP.GSF", "TEMP.PTY", "TEMP.SFI", "BOARD.CRW", "TTEMP.CRW", "CAPLOG.TMP",
};

// D-11: the store of a canonical bare name by TA-1.0.1 §4.3 rules 2-5.
static FilesStore files_bare_store(const char *name)
{
    if (files_listed(name, files_current_names,
                     sizeof files_current_names / sizeof files_current_names[0]) ||
        files_stock(name) || (files_base_is(name, "DEFAULT") && strcmp(name, "DEFAULT.NAM") != 0)) {
        return FILES_CURRENT;
    }
    if (files_listed(name, files_handoff_names,
                     sizeof files_handoff_names / sizeof files_handoff_names[0]) ||
        files_numbered(name, "TEMP", ".SF")) {
        return FILES_HANDOFF;
    }
    if (strcmp(name, "DEFAULT.NAM") == 0 || files_base_is(name, "TORIL_FN")) {
        return FILES_SAVE;
    }
    return content_manifest_find(name) != NULL ? FILES_INSTALLATION : FILES_SAVE;
}

// D-8 step 5: a bare name, one component in the last position, then rules 2-5.
// [DR-1.0.1 #184] CP_184 D-4: a device's name with a save's extension that rules 2-5 send to the
// save folder is accepted; every other device's name stays FILES_ACCESS_DENIED.
static FilesError files_bare(const char *name, FilesPlace *place)
{
    char canon[FILES_COMPONENT_MAX + 1];
    FilesComponent comp = files_component(name, strlen(name), canon);
    if (comp == FILES_COMPONENT_DEVICE &&
        !(files_save_ext(canon) && files_bare_store(canon) == FILES_SAVE)) {
        return FILES_ACCESS_DENIED;
    }
    if (comp == FILES_COMPONENT_INVALID) {
        return FILES_NOT_FOUND;
    }
    place->store = files_bare_store(canon);
    memcpy(place->rel, canon, strlen(canon) + 1);
    return FILES_OK;
}

// D-8 step 4: exactly "ART\" and a stock file name, without a drive (TA-1.0.1 §4.3 rule 1's
// exception, taken literally): FILES_CURRENT with that name.
static bool files_art_stock(const char *name, FilesPlace *place)
{
    // Each test stops at the terminator, which matches none of them.
    if (files_norm(name[0]) != 'A' || files_norm(name[1]) != 'R' || files_norm(name[2]) != 'T' ||
        !files_is_sep(name[3])) {
        return false;
    }
    const char *rest = name + 4;
    char canon[FILES_COMPONENT_MAX + 1];
    if (strpbrk(rest, "\\/") != NULL ||
        files_component(rest, strlen(rest), canon) != FILES_COMPONENT_OK || !files_stock(canon)) {
        return false;
    }
    place->store = FILES_CURRENT;
    memcpy(place->rel, canon, strlen(canon) + 1);
    return true;
}

// ------------------------------------------------------------------------------------- rule 1

// D-10: a DOS path from C:\SPELLJAM, rest being what follows the drive (if any). The path below
// C:\ is walked in walk: "." stays, ".." drops the last component (above C:\: PATH_NOT_FOUND), any
// other component is checked and appended; a step that would overflow FILES_WALK_MAX fails at
// once. Then the final path maps to its store.
// [DR-1.0.1 #184] CP_184 D-4: a device's name as the last textual component with a save's extension
// is walked on; unless the path then ends inside C:\SPELLJAM with a non-empty rel, it is the
// FILES_ACCESS_DENIED it was. A device's name anywhere else is refused where it stands, as before.
static FilesError files_rule1(const char *rest, FilesPlace *place)
{
    char walk[FILES_WALK_MAX + 1];
    size_t len = 0;
    bool device_last = false;
    if (files_is_sep(rest[0])) {
        rest++;
    } else {
        memcpy(walk, "SPELLJAM", 8);
        len = 8;
    }
    walk[len] = '\0';
    // An empty remainder has no components; otherwise each separator ends one, so a trailing or
    // doubled separator makes an empty component, which the 8.3 check refuses.
    bool more = rest[0] != '\0';
    while (more) {
        size_t n = strcspn(rest, "\\/");
        bool last = rest[n] == '\0';
        if (n == 1 && rest[0] == '.') {
            // stays
        } else if (n == 2 && rest[0] == '.' && rest[1] == '.') {
            if (len == 0) {
                return FILES_PATH_NOT_FOUND;
            }
            while (len > 0 && walk[len - 1] != '\\') {
                len--;
            }
            if (len > 0) {
                len--;
            }
            walk[len] = '\0';
        } else {
            char canon[FILES_COMPONENT_MAX + 1];
            FilesComponent comp = files_component(rest, n, canon);
            if (comp == FILES_COMPONENT_DEVICE) {
                if (!last || !files_save_ext(canon)) {
                    return FILES_ACCESS_DENIED;
                }
                device_last = true; // [DR-1.0.1 #184] decided by the place below
            } else if (comp != FILES_COMPONENT_OK) {
                return last ? FILES_NOT_FOUND : FILES_PATH_NOT_FOUND;
            }
            size_t add = strlen(canon);
            if (len + (len > 0 ? 1 : 0) + add > FILES_WALK_MAX) {
                return device_last ? FILES_ACCESS_DENIED : FILES_PATH_NOT_FOUND;
            }
            if (len > 0) {
                walk[len++] = '\\';
            }
            memcpy(walk + len, canon, add + 1);
            len += add;
        }
        more = !last;
        if (more) {
            rest += n + 1;
        }
    }
    const char *sep = strchr(walk, '\\');
    size_t first = sep != NULL ? (size_t)(sep - walk) : len;
    // [DR-1.0.1 #184] CP_184 D-4: a device's name walked on lies in the save folder or is refused.
    if (device_last && !(first == 8 && memcmp(walk, "SPELLJAM", 8) == 0 && sep != NULL)) {
        return FILES_ACCESS_DENIED;
    }
    if (len == 0) {
        place->store = FILES_ROOT;
        place->rel[0] = '\0';
    } else if (first == 8 && memcmp(walk, "SPELLJAM", 8) == 0) {
        const char *rel = sep != NULL ? sep + 1 : "";
        place->store = FILES_SAVE;
        memcpy(place->rel, rel, strlen(rel) + 1);
    } else if (sep == NULL) {
        place->store = FILES_ROOT;
        memcpy(place->rel, walk, len + 1);
    } else {
        return FILES_PATH_NOT_FOUND;
    }
    return FILES_OK;
}

// -------------------------------------------------------------------------------- the namespace

// [DR-1.0.1 #184] A rel's last component: what follows its last '\', or the whole rel.
static const char *files_last(const char *rel)
{
    const char *sep = strrchr(rel, '\\');
    return sep != NULL ? sep + 1 : rel;
}

// [DR-1.0.1 #184] CP_184 D-1, D-3: the stores whose saves take stored names.
static bool files_save_store(FilesStore store)
{
    return store == FILES_SAVE || store == FILES_HANDOFF;
}

// D-8: the steps in their order; *out only on FILES_OK.
// [DR-1.0.1 #184] CP_184 D-3: a save with no base, ".GSF" or ".!GS" last in the save folder or the
// hand-off store, is FILES_NOT_FOUND, before step 7 (TA-1.0.1.7 §4.2: no save without a name).
FilesError files_resolve(const char *name, FilesPlace *out)
{
    if (name == NULL) {
        return FILES_NOT_FOUND;
    }
    FilesPlace place;
    memset(&place, 0, sizeof place);
    char letter = files_norm(name[0]);
    bool drive = letter >= 'A' && letter <= 'Z' && name[1] == ':';
    if (drive && letter != 'C') {
        return FILES_INVALID_DRIVE;
    }
    FilesError err;
    if (!drive && files_art_stock(name, &place)) {
        err = FILES_OK;
    } else if (!drive && strpbrk(name, "\\/") == NULL && strcmp(name, ".") != 0 &&
               strcmp(name, "..") != 0) {
        err = files_bare(name, &place);
    } else {
        err = files_rule1(drive ? name + 2 : name, &place);
    }
    if (err == FILES_OK && files_save_store(place.store) &&
        (strcmp(files_last(place.rel), ".GSF") == 0 ||
         strcmp(files_last(place.rel), ".!GS") == 0)) {
        err = FILES_NOT_FOUND;
    }
    // D-8 step 7, D-12: a disk store's place before its folder is set.
    if (err == FILES_OK && ((place.store == FILES_SAVE && files_save_folder == NULL) ||
                            (place.store == FILES_CURRENT && files_current_folder == NULL))) {
        err = FILES_PATH_NOT_FOUND;
    }
    if (err == FILES_OK && out != NULL) {
        *out = place;
    }
    return err;
}

// D-12: a copy of a store's folder; NULL for NULL, "" or a failed allocation (logged).
static char *files_copy_folder(const char *folder, const char *what)
{
    (void)what; // SJ_LOG's only use; it vanishes under NDEBUG
    if (folder == NULL || folder[0] == '\0') {
        return NULL;
    }
    size_t n = strlen(folder) + 1;
    char *copy = malloc(n);
    if (copy == NULL) {
        SJ_LOG("files: no memory for the %s's folder; the store stays unset", what);
        return NULL;
    }
    memcpy(copy, folder, n);
    return copy;
}

// D-12: the copies are made before the old ones are freed.
void files_set_places(const FilesPlaces *places)
{
    char *save = files_copy_folder(places != NULL ? places->save_folder : NULL, "save folder");
    char *current =
        files_copy_folder(places != NULL ? places->current_folder : NULL, "current game");
    free(files_save_folder);
    free(files_current_folder);
    files_save_folder = save;
    files_current_folder = current;
}

// ---------------------------------------------------------------------------- places to paths

// [DR-1.0.1 #57] D-3: folder, then FILES_SEP unless rel is "" or folder already ends with a
// separator, then rel with its '\' as FILES_SEP.
char *files_join(const char *folder, const char *rel)
{
    size_t nf = strlen(folder);
    size_t nr = strlen(rel);
    bool sep = nr > 0 && !(nf > 0 && files_is_sep(folder[nf - 1]));
    char *path = malloc(nf + (sep ? 1 : 0) + nr + 1);
    if (path == NULL) {
        return NULL;
    }
    memcpy(path, folder, nf);
    size_t k = nf;
    if (sep) {
        path[k++] = FILES_SEP;
    }
    for (size_t i = 0; i < nr; i++) {
        path[k++] = rel[i] == '\\' ? FILES_SEP : rel[i];
    }
    path[k] = '\0';
    return path;
}

// [DR-1.0.1 #184] CP_184 D-1: a save's stored name and its backup's (TA-1.0.1.7 §4.2): host files
// in lower case after the base, hand-off entries upper case throughout (TA-1.0.1.2 §4.4.5).
static const char *const files_stored_ext[2][2] = {
    {"_save.sav", "_save.bak"}, /* FILES_SAVE */
    {"_SAVE.SAV", "_SAVE.BAK"}, /* FILES_HANDOFF */
};

// [DR-1.0.1 #184] CP_184 D-1: rel with a last component NAME.GSF or NAME.!GS (NAME not empty) of
// the save folder or the hand-off store as its stored name; any other rel unchanged.
void files_stored_rel(const FilesPlace *place, char out[FILES_STORED_SIZE])
{
    const char *last = files_last(place->rel);
    const char *dot = strchr(last, '.');
    size_t keep = (size_t)(last - place->rel) + (dot != NULL ? (size_t)(dot - last) : 0);
    int which = -1;
    if (files_save_store(place->store) && dot != NULL && dot > last) {
        which = strcmp(dot, ".GSF") == 0 ? 0 : strcmp(dot, ".!GS") == 0 ? 1 : -1;
    }
    if (which < 0) {
        memcpy(out, place->rel, strlen(place->rel) + 1);
        return;
    }
    const char *ext = files_stored_ext[place->store == FILES_SAVE ? 0 : 1][which];
    memcpy(out, place->rel, keep);
    memcpy(out + keep, ext, strlen(ext) + 1);
}

// [DR-1.0.1 #184] CP_184 D-2: the place's last component names a device (a save CON.GSF's).
bool files_place_device(const FilesPlace *place)
{
    const char *last = files_last(place->rel);
    const char *dot = strchr(last, '.');
    return files_is_device(last, dot != NULL ? (size_t)(dot - last) : strlen(last));
}

// [DR-1.0.1 #57] D-3: the disk stores' folders.
static const char *files_place_folder(const FilesPlace *place)
{
    if (place->store == FILES_SAVE) {
        return files_save_folder;
    }
    return place->store == FILES_CURRENT ? files_current_folder : NULL;
}

// [DR-1.0.1 #57] D-3: the disk stores' places only. [DR-1.0.1 #184] CP_184 D-1: under the stored
// name.
char *files_place_path(const FilesPlace *place)
{
    const char *folder = files_place_folder(place);
    if (folder == NULL) {
        return NULL;
    }
    char stored[FILES_STORED_SIZE];
    files_stored_rel(place, stored);
    return files_join(folder, stored);
}

// [DR-1.0.1 #184] CP_184 D-1: the place under its own rel, as a folder is reached.
char *files_place_folder_path(const FilesPlace *place)
{
    const char *folder = files_place_folder(place);
    return folder != NULL ? files_join(folder, place->rel) : NULL;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
