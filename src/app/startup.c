// [DR-1.0.1 #59] [DR-1.0.1 #62] [DR-1.0.1 #60] Module app: the first start, app_first_start
// (TA-1.0.1.2 §4.5.2, AD-9, AD-17; TA-1.0.1 §4.3, AD-10; GD-1.0.1 RL-18, RL-19, FL-1 step 4; coding
// plan CP_59 D-1, D-4 to D-10). #60 adds the rest of TA-1.0.1.2 §4.5.1 at the end: the start-up's
// places (app_startup_env) and FL-1 (app_startup), with AD-10's texts (coding plan CP_60 D-3 to
// D-8). Port-only code, no original function:
// the sets are TA-1.0.1 §4.3's (SJ_decomp docs/exe-flow.md "The state files",
// docs/formats/LOCATIONS.md for the shops' bases, docs/formats/GSF.md "Quirks" for the empty-name
// save). They are written again here, not taken from files_resolve, which answers nothing for the
// disk stores before files_set_places, and start-up sets the places after the first start
// (TA-1.0.1.2 §4.5.1 step 6); app.first_start holds them to engine/files' rule 2 (D-5). The
// installation is read through engine/content, the folders written through host; memory is the C
// library's malloc, freed on every exit; no state is kept between calls but the test countdown of
// app/startup_test.h, which sjport never arms (D-10; CP_62 D-3, D-6). #62 (coding plan CP_62 D-1
// to D-6): the removals and renames of steps 1, 4 and 5 that host refuses are made again after a
// 100-ms sleep of host's, up to ten calls (TA-1.0.1.2 §4.5.2 Retry, AD-18), and every host file
// call passes the test countdown first. Main thread only (TA-1.0.1.2 §7). [DR-1.0.1 #182]
// (TA-1.0.1.7 §4.8, GD-1.0.1 RL-19): the save folder is made empty; no save, DEFAULT.NAM or
// TORIL_FN.* is taken from the installation.
#include "app/startup.h"
#include "startup_internal.h"

#include "engine/content/content.h"
#include "engine/files/files.h"
#include "engine/trace/trace.h"
#include "host/host.h"

// [DR-1.0.1 #60] The GOG lookup, on Windows only (TA-1.0.1.2 §4.5.1; app links host/win32 there).
#ifdef _WIN32
#include "host/win32/win32.h"
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded by a length computed beside it; the analyzer asks for Annex
// K's _s functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// D-6: the host's separator, as engine/content builds its paths ('\' on Windows, '/' elsewhere).
#ifdef _WIN32
#define STARTUP_SEP '\\'
#else
#define STARTUP_SEP '/'
#endif

// [DR-1.0.1 #62] CP_62 D-1: the retry's calls in all and its sleep between two of them
// (TA-1.0.1.2 §4.5.2 Retry, AD-18).
#define STARTUP_RETRY_CALLS 10
#define STARTUP_RETRY_WAIT_NS 100000000ULL

// ------------------------------------------------------------------------------- test support

// [DR-1.0.1 #62] CP_62 D-3: the test countdown (startup_internal.h), set only by
// app_startup_test_fail; defined here so that sjport links none of startup_test.c.
int app_startup_fail_next;
int app_startup_fail_left;

// [DR-1.0.1 #62] CP_62 D-4: one host file operation passes the countdown. Disarmed: false. Before
// the operation it names: one step nearer, false. At it: true (the operation fails), one fewer
// left, and disarmed once none is left.
static bool startup_injected(void)
{
    if (app_startup_fail_next <= 0) {
        return false;
    }
    if (app_startup_fail_next > 1) {
        app_startup_fail_next--;
        return false;
    }
    app_startup_fail_left--;
    if (app_startup_fail_left <= 0) {
        app_startup_fail_next = 0;
        app_startup_fail_left = 0;
    }
    return true;
}

// [DR-1.0.1 #62] CP_62 D-4: the only callers of host's four file operations in this file, each
// passing the countdown first; an injected failure returns false without reaching host.
static bool startup_host_remove_tree(const char *path)
{
    if (startup_injected()) {
        return false;
    }
    return host_remove_tree(path);
}

static bool startup_host_make_dirs(const char *path)
{
    if (startup_injected()) {
        return false;
    }
    return host_make_dirs(path);
}

static bool startup_host_save_file(const char *path, const void *data, size_t size)
{
    if (startup_injected()) {
        return false;
    }
    return host_save_file(path, data, size);
}

static bool startup_host_rename(const char *from, const char *to)
{
    if (startup_injected()) {
        return false;
    }
    return host_rename(from, to);
}

// ------------------------------------------------------------------------------------ the sets

// D-5: DOS names, only ASCII a-z change (non-ASCII bytes are kept: CP_59 R-2).
static char startup_upper_char(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c; }

// D-5: a malloc'ed copy of s, ASCII upper-cased; NULL for a failed allocation.
static char *startup_upper(const char *s)
{
    size_t n = strlen(s);
    char *up = malloc(n + 1);
    if (up != NULL) {
        for (size_t i = 0; i < n; i++) {
            up[i] = startup_upper_char(s[i]);
        }
        up[n] = '\0';
    }
    return up;
}

// D-5: name past prefix when name starts with it; NULL otherwise. Compared a character at a time,
// so nothing past name's terminator is read.
static const char *startup_after(const char *name, const char *prefix)
{
    size_t i = 0;
    while (prefix[i] != '\0') {
        if (name[i] != prefix[i]) {
            return NULL;
        }
        i++;
    }
    return name + i;
}

// D-5: base X with any extension or none (DOS's X.*), as engine/files' rules 2 and 4.
static bool startup_base_is(const char *name, const char *base)
{
    const char *rest = startup_after(name, base);
    return rest != NULL && (*rest == '\0' || *rest == '.');
}

// D-5: <prefix>, one or more decimal digits, <suffix>.
static bool startup_numbered(const char *name, const char *prefix, const char *suffix)
{
    const char *digits = startup_after(name, prefix);
    if (digits == NULL) {
        return false;
    }
    size_t count = 0;
    while (digits[count] >= '0' && digits[count] <= '9') {
        count++;
    }
    return count > 0 && strcmp(digits + count, suffix) == 0;
}

// D-5: the shops' stock files, STR<n>.INV, DRY<n>.INV and WRH<n>.INV (SJ_decomp
// docs/formats/LOCATIONS.md; TA-1.0.1.2 §4.4.1).
static bool startup_stock(const char *name)
{
    return startup_numbered(name, "STR", ".INV") || startup_numbered(name, "DRY", ".INV") ||
           startup_numbered(name, "WRH", ".INV");
}

// D-5: TA-1.0.1 §4.3 rule 2's named files; the stock files and DEFAULT.* are patterns.
static const char *const startup_current_names[] = {
    "DEFAULT.PTY", "DEFAULT.CRW", "DEFAULT.PIM", "CREW.PIM",   "DEFAULT.CRG", "OP.CRG",
    "OPCREW.CRW",  "TEMP.CRW",    "PORT10.ROL",  "PORT20.ROL", "PORT21.ROL",  "PORT30.ROL",
    "PORT60.ROL",  "PORT70.ROL",  "CAPLOG.LOG",  "PREFS.DAT",
};

// D-5 list A: an upper-case root name of the current-game set (TA-1.0.1 §4.3 rule 2, GD-1.0.1
// PD-60): a listed name, a stock file, or base DEFAULT but DEFAULT.NAM. No 8.3 check: a name the
// game cannot open is copied and never read.
static bool startup_current_name(const char *name)
{
    for (size_t i = 0; i < sizeof startup_current_names / sizeof startup_current_names[0]; i++) {
        if (strcmp(name, startup_current_names[i]) == 0) {
            return true;
        }
    }
    return startup_stock(name) ||
           (startup_base_is(name, "DEFAULT") && strcmp(name, "DEFAULT.NAM") != 0);
}

// ----------------------------------------------------------------------------------- the lists

// D-5: one file to copy: its path as content_list gave it, for the read, and that path ASCII
// upper-cased, for the tests and the destination.
typedef struct StartupFile {
    char *rel;
    char *upper;
} StartupFile;

typedef struct StartupList {
    StartupFile *items;
    size_t count;
    size_t cap;
} StartupList;

// D-5: the two lists, each in content_list's order. [DR-1.0.1 #182] List C (the save folder's
// files) is gone: the first start copies nothing into the save folder (TA-1.0.1.7 §4.8, RL-19).
typedef struct StartupLists {
    StartupList root; /* A: the current game's root files */
    StartupList art;  /* B: ART's stock files; one a root file holds is skipped at its copy */
} StartupLists;

// Takes rel and upper; false, freeing both, for a failed allocation.
static bool startup_add(StartupList *list, char *rel, char *upper)
{
    if (list->count == list->cap) {
        size_t cap = list->cap == 0 ? 64 : list->cap * 2;
        StartupFile *items = cap <= SIZE_MAX / sizeof(StartupFile)
                                 ? realloc(list->items, cap * sizeof(StartupFile))
                                 : NULL;
        if (items == NULL) {
            free(rel);
            free(upper);
            return false;
        }
        list->items = items;
        list->cap = cap;
    }
    list->items[list->count].rel = rel;
    list->items[list->count].upper = upper;
    list->count++;
    return true;
}

static void startup_list_free(StartupList *list)
{
    for (size_t i = 0; i < list->count; i++) {
        free(list->items[i].rel);
        free(list->items[i].upper);
    }
    free(list->items);
    memset(list, 0, sizeof *list);
}

// D-5: one path of content_list into A, B or none. A root file is A when its name is in the
// current-game set; a path of exactly two components whose first is ART and whose second is a
// stock name is B; anything else, saves, DEFAULT.NAM and TORIL_FN.* included, is none
// ([DR-1.0.1 #182] TA-1.0.1.7 §4.8). False, stopping the listing, for a failed allocation.
static bool startup_visit(const char *rel, void *ctx)
{
    StartupLists *lists = ctx;
    char *upper = startup_upper(rel);
    if (upper == NULL) {
        SJ_LOG("app_first_start: no memory for the listing at %s", rel);
        return false;
    }
    const char *last = strrchr(upper, '\\');
    StartupList *list = NULL;
    if (last == NULL) {
        if (startup_current_name(upper)) {
            list = &lists->root;
        }
    } else if (last - upper == 3 && memcmp(upper, "ART", 3) == 0 && startup_stock(last + 1)) {
        list = &lists->art;
    }
    if (list == NULL) {
        free(upper);
        return true;
    }
    size_t n = strlen(rel) + 1;
    char *copy = malloc(n);
    if (copy == NULL) {
        free(upper);
        SJ_LOG("app_first_start: no memory for the listing at %s", rel);
        return false;
    }
    memcpy(copy, rel, n);
    if (!startup_add(list, copy, upper)) {
        SJ_LOG("app_first_start: no memory for the listing at %s", rel);
        return false;
    }
    return true;
}

// TA-1.0.1.2 AD-9: whether a root file of A has this upper-case name (the root wins over ART).
static bool startup_root_holds(const StartupList *root, const char *name)
{
    for (size_t i = 0; i < root->count; i++) {
        if (strcmp(root->items[i].upper, name) == 0) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------- paths and copies

// D-4: the length of place without its trailing '\' and '/'.
static size_t startup_stem(const char *place)
{
    size_t n = strlen(place);
    while (n > 0 && (place[n - 1] == '\\' || place[n - 1] == '/')) {
        n--;
    }
    return n;
}

// D-4: place without its trailing separators, then suffix ("" or ".new"), in one malloc'ed
// string; NULL for a failed allocation.
static char *startup_place(const char *place, const char *suffix)
{
    size_t n = startup_stem(place);
    size_t ns = strlen(suffix);
    char *s = malloc(n + ns + 1);
    if (s != NULL) {
        memcpy(s, place, n);
        memcpy(s + n, suffix, ns + 1);
    }
    return s;
}

// D-6: folder, the host's separator, then rel with its '\' as the host's separator, in one
// malloc'ed string; NULL for a failed allocation.
static char *startup_join(const char *folder, const char *rel)
{
    size_t nf = strlen(folder);
    size_t nr = strlen(rel);
    char *path = malloc(nf + 1 + nr + 1);
    if (path == NULL) {
        return NULL;
    }
    memcpy(path, folder, nf);
    path[nf] = STARTUP_SEP;
    for (size_t i = 0; i < nr; i++) {
        path[nf + 1 + i] = rel[i] == '\\' ? STARTUP_SEP : rel[i];
    }
    path[nf + 1 + nr] = '\0';
    return path;
}

// D-6: one copy, in order: content_load(rel), anything but CONTENT_OK failing; host_save_file of
// folder\dest; content_free. [DR-1.0.1 #182] dest is a bare name (lists A and B), so no folder is
// made here. [DR-1.0.1 #62] CP_62 D-1, D-4: the host call passes the countdown, not retried.
static bool startup_copy(const char *rel, const char *folder, const char *dest)
{
    char *path = startup_join(folder, dest);
    if (path == NULL) {
        SJ_LOG("app_first_start: no memory for the copy of %s", rel);
        return false;
    }
    void *data = NULL;
    size_t size = 0;
    bool ok = content_load(rel, &data, &size) == CONTENT_OK;
    if (!ok) {
        SJ_LOG("app_first_start: cannot read %s", rel);
    }
    if (ok) {
        ok = startup_host_save_file(path, data, size);
        if (!ok) {
            SJ_LOG("app_first_start: cannot write %s", path);
        }
    }
    content_free(data);
    free(path);
    return ok;
}

// [DR-1.0.1 #62] CP_62 D-1, D-2: after the call-th refused call of a retried operation, whether it
// is made again: false after the tenth; otherwise a sleep of 100 ms from now, the moment after the
// refused call, in host's wait (TA-1.0.1.2 §7: time is read only here, and the wait sleeps; in
// virtual time it is host_advance_to_ns), then true.
static bool startup_retry(int call)
{
    if (call >= STARTUP_RETRY_CALLS) {
        return false;
    }
    host_sleep_until_ns(host_time_ns() + STARTUP_RETRY_WAIT_NS);
    return true;
}

// D-9: host's calls, each failure logged with its path.
// [DR-1.0.1 #62] CP_62 D-1, D-5: the removals of steps 1, 4 and 5, retried; each refused call is
// logged with its number, so a debug run shows a transient the retry absorbed.
static bool startup_remove(const char *path)
{
    for (int call = 1; !startup_host_remove_tree(path); call++) {
        SJ_LOG("app_first_start: %s refused its removal, call %d of %d", path, call,
               STARTUP_RETRY_CALLS);
        if (!startup_retry(call)) {
            SJ_LOG("app_first_start: cannot remove %s", path);
            return false;
        }
    }
    return true;
}

// [DR-1.0.1 #62] CP_62 D-1: the staging folders' makes are not retried (AD-18).
static bool startup_make(const char *path)
{
    bool ok = startup_host_make_dirs(path);
    if (!ok) {
        SJ_LOG("app_first_start: cannot make %s", path);
    }
    return ok;
}

// [DR-1.0.1 #62] CP_62 D-1, D-5: the renames of step 4, retried as the removals.
static bool startup_rename(const char *from, const char *to)
{
    for (int call = 1; !startup_host_rename(from, to); call++) {
        SJ_LOG("app_first_start: %s refused its rename to %s, call %d of %d", from, to, call,
               STARTUP_RETRY_CALLS);
        if (!startup_retry(call)) {
            SJ_LOG("app_first_start: cannot rename %s to %s", from, to);
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------- the first start

// One call's places and lists: the caller's own pointers, which *failed returns, and the
// malloc'ed paths built from them (the save folder's only with a save folder).
typedef struct StartupRun {
    const char *save_arg;
    const char *current_arg;
    char *save;
    char *save_new;
    char *current;
    char *current_new;
    StartupLists lists;
    bool committed; /* step 4's first rename is done */
} StartupRun;

// D-7: TA-1.0.1.2 §4.5.2 steps 1-4, each result checked; NULL when every step passed, otherwise
// the caller's pointer to the final place of the folder the failed step was making. A failed
// allocation fails the operation in progress.
static const char *startup_steps(StartupRun *run)
{
    bool with_save = run->save_arg != NULL;
    run->current = startup_place(run->current_arg, "");
    run->current_new = startup_place(run->current_arg, ".new");
    if (run->current == NULL || run->current_new == NULL) {
        SJ_LOG("app_first_start: no memory for the current game's paths");
        return run->current_arg;
    }
    if (with_save) {
        run->save = startup_place(run->save_arg, "");
        run->save_new = startup_place(run->save_arg, ".new");
        if (run->save == NULL || run->save_new == NULL) {
            SJ_LOG("app_first_start: no memory for the save folder's paths");
            return run->save_arg;
        }
    }

    // Step 1: an earlier start's staging folders.
    if (!startup_remove(run->current_new)) {
        return run->current_arg;
    }
    if (with_save && !startup_remove(run->save_new)) {
        return run->save_arg;
    }

    // Step 2: the listing, taken once before anything is made, then the current game.
    if (!content_list(startup_visit, &run->lists)) {
        SJ_LOG("app_first_start: the installation cannot be listed");
        return run->current_arg;
    }
    if (!startup_make(run->current_new)) {
        return run->current_arg;
    }
    for (size_t i = 0; i < run->lists.root.count; i++) {
        const StartupFile *f = &run->lists.root.items[i];
        if (!startup_copy(f->rel, run->current_new, f->upper)) {
            return run->current_arg;
        }
    }
    for (size_t i = 0; i < run->lists.art.count; i++) {
        const StartupFile *f = &run->lists.art.items[i];
        const char *name = f->upper + 4; // "ART\" dropped
        if (!startup_root_holds(&run->lists.root, name) &&
            !startup_copy(f->rel, run->current_new, name)) {
            return run->current_arg;
        }
    }

    // Step 3: the save folder, made empty. [DR-1.0.1 #182] Nothing of the installation goes into
    // it (TA-1.0.1.7 §4.8, GD-1.0.1 RL-19).
    if (with_save && !startup_make(run->save_new)) {
        return run->save_arg;
    }

    // Step 4: the commit.
    if (!startup_remove(run->current) || !startup_rename(run->current_new, run->current)) {
        return run->current_arg;
    }
    run->committed = true;
    if (with_save && !startup_rename(run->save_new, run->save)) {
        return run->save_arg;
    }
    return NULL;
}

// D-8, TA-1.0.1.2 §4.5.2 step 5: the staging folders, then the committed current game once the
// first rename is done; a failed removal is logged (startup_remove) and ignored.
// [DR-1.0.1 #62] CP_62 D-1: each removal is retried through startup_remove before it counts as
// failed.
static void startup_clean(const StartupRun *run)
{
    if (run->current_new != NULL) {
        (void)startup_remove(run->current_new);
    }
    if (run->save_new != NULL) {
        (void)startup_remove(run->save_new);
    }
    if (run->committed) {
        (void)startup_remove(run->current);
    }
}

// D-4 to D-10.
bool app_first_start(const char *save_folder, const char *current_folder, const char **failed)
{
    if (failed != NULL) {
        *failed = NULL;
    }
    // D-4: a caller defect, which T-3.2 never commits: nothing is touched.
    const char *defect = NULL;
    bool refused = true;
    if (current_folder == NULL || startup_stem(current_folder) == 0) {
        defect = current_folder;
    } else if (save_folder != NULL && startup_stem(save_folder) == 0) {
        defect = save_folder;
    } else {
        refused = false;
    }
    if (refused) {
        SJ_LOG("app_first_start: a NULL or empty place");
        if (failed != NULL) {
            *failed = defect;
        }
        return false;
    }

    StartupRun run;
    memset(&run, 0, sizeof run);
    run.save_arg = save_folder;
    run.current_arg = current_folder;
    const char *fail = startup_steps(&run);
    if (fail != NULL) {
        startup_clean(&run);
    }
    startup_list_free(&run.lists.root);
    startup_list_free(&run.lists.art);
    free(run.save);
    free(run.save_new);
    free(run.current);
    free(run.current_new);
    if (failed != NULL) {
        *failed = fail;
    }
    return fail == NULL;
}

// ------------------------------------------------------------------------- start-up (FL-1), #60

// [DR-1.0.1 #60] D-8: the buffer of a folder found by the lookup or chosen in the dialog (R-4).
#define APP_STARTUP_PATH_SIZE 4096

// [DR-1.0.1 #60] D-5, TA-1.0.1.2 AD-10: the dialog's title and the check message's last line; the
// data folder's name beside the program (TA-1.0.1 §4.3, AD-10).
#define STARTUP_TITLE "Choose the Spelljammer folder: the GOG folder or its GAME\\SPELLJAM folder"
#define STARTUP_CHOOSE "Choose the GOG folder of Spelljammer or its GAME\\SPELLJAM folder."
#define STARTUP_DATA_NAME "SJ_port_data"
#define STARTUP_CREATION_FORMAT "Spelljammer cannot create %s.\nThe next start tries again."

// [DR-1.0.1 #60] D-3: app_startup_env's data folder, kept for the process; the next call frees it.
static char *startup_data_folder;

// [DR-1.0.1 #60] D-3: a malloc'ed copy of the first n bytes of a, then b; NULL for a failed
// allocation.
static char *startup_concat(const char *a, size_t n, const char *b)
{
    size_t nb = strlen(b);
    char *s = malloc(n + nb + 1);
    if (s != NULL) {
        memcpy(s, a, n);
        memcpy(s + n, b, nb + 1);
    }
    return s;
}

// [DR-1.0.1 #60] D-3, TA-1.0.1.2 §4.5.1, AD-11, AD-17: nothing is created, no file is read and
// find_gog is never called here; *env is written only on success.
bool app_startup_env(AppStartupEnv *env)
{
    if (env == NULL) {
        SJ_LOG("app_startup_env: no env");
        return false;
    }
    char *data = NULL;
    bool (*find_gog)(char *out, size_t size) = NULL;
    bool overridden = false;
#ifndef NDEBUG
    // AD-11: a debug build's data folder in a test folder; a release build takes no override.
    const char *places = host_getenv("SJPORT_PLACES");
    if (places != NULL && places[0] != '\0') {
        size_t n = startup_stem(places);
        data = startup_concat(places, n > 0 ? n : 1, "");
        if (data == NULL) {
            SJ_LOG("app_startup_env: no memory for the data folder");
            return false;
        }
        overridden = true;
    }
#endif
    if (!overridden) {
        const char *program = host_program_folder();
        if (program == NULL) {
            SJ_LOG("app_startup_env: no program folder");
            return false;
        }
        data = startup_concat(program, strlen(program), STARTUP_DATA_NAME);
        if (data == NULL) {
            SJ_LOG("app_startup_env: no memory for the data folder");
            return false;
        }
#ifdef _WIN32
        find_gog = win32_gog_path;
#endif
    }
    free(startup_data_folder);
    startup_data_folder = data;
    env->data_folder = data;
    env->find_gog = find_gog;
    env->choose_folder = host_choose_folder;
    env->message = host_message_box;
    SJ_LOG("app_startup_env: data folder %s%s", data, overridden ? " (SJPORT_PLACES)" : "");
    return true;
}

// [DR-1.0.1 #60] D-5: the creation message (startup_internal.h), measured with snprintf.
char *app_startup_creation_text(const char *what)
{
    if (what == NULL) {
        what = "?";
    }
    int n = snprintf(NULL, 0, STARTUP_CREATION_FORMAT, what);
    char *text = n >= 0 ? malloc((size_t)n + 1) : NULL;
    if (text == NULL) {
        SJ_LOG("app_startup: no memory for the creation message");
        return NULL;
    }
    snprintf(text, (size_t)n + 1, STARTUP_CREATION_FORMAT, what);
    return text;
}

// [DR-1.0.1 #60] D-5: a text measured by a first pass with no buffer, then written by a second
// into one of the measured size.
typedef struct StartupText {
    char *buf;
    size_t len;
} StartupText;

static void startup_put(StartupText *t, const char *s)
{
    size_t n = strlen(s);
    if (t->buf != NULL) {
        memcpy(t->buf + t->len, s, n);
    }
    t->len += n;
}

// [DR-1.0.1 #60] D-5, R-2: whether a kind of problem gets its line: its count is not 0 and one of
// its names is among the first ten.
static bool startup_kind_shown(const ContentCheck *check, ContentStatus kind)
{
    size_t count = kind == CONTENT_MISSING ? check->missing : check->unreadable;
    if (count == 0) {
        return false;
    }
    for (size_t i = 0; i < check->first_count; i++) {
        if (check->first_status[i] == kind) {
            return true;
        }
    }
    return false;
}

// [DR-1.0.1 #60] D-5, TA-1.0.1.2 AD-10: one pass of the check message over t.
static void startup_check_pass(StartupText *t, const ContentCheck *check, const char *dir)
{
    startup_put(t, dir);
    startup_put(t, check->listed ? " is not a complete Spelljammer installation."
                                 : " cannot be read.");
    size_t problems = check->missing + check->unreadable;
    size_t more = problems > check->first_count ? problems - check->first_count : 0;
    bool unreadable_shown = startup_kind_shown(check, CONTENT_UNREADABLE);
    static const ContentStatus kinds[2] = {CONTENT_MISSING, CONTENT_UNREADABLE};
    for (size_t k = 0; k < 2; k++) {
        if (!startup_kind_shown(check, kinds[k])) {
            continue;
        }
        startup_put(t, kinds[k] == CONTENT_MISSING ? "\nMissing: " : "\nUnreadable: ");
        bool first = true;
        for (size_t i = 0; i < check->first_count; i++) {
            if (check->first_status[i] != kinds[k]) {
                continue;
            }
            if (!first) {
                startup_put(t, ", ");
            }
            startup_put(t, check->first[i] != NULL ? check->first[i] : "?");
            first = false;
        }
        // The last line shown carries what the first ten leave out.
        bool last = kinds[k] == CONTENT_UNREADABLE || !unreadable_shown;
        if (last && more > 0) {
            char tail[48];
            snprintf(tail, sizeof tail, " and %zu more", more);
            startup_put(t, tail);
        }
        startup_put(t, ".");
    }
    startup_put(t, "\n" STARTUP_CHOOSE);
}

// [DR-1.0.1 #60] D-5: the check message for a failed check of folder in a malloc'ed string; NULL
// for a failed allocation. A NULL game_dir (a failed allocation in content_check) names the folder
// as given.
static char *startup_check_text(const ContentCheck *check, const char *folder)
{
    const char *dir = check->game_dir != NULL ? check->game_dir : folder;
    StartupText t = {NULL, 0};
    startup_check_pass(&t, check, dir);
    size_t size = t.len + 1;
    t.buf = malloc(size);
    if (t.buf == NULL) {
        return NULL;
    }
    t.len = 0;
    startup_check_pass(&t, check, dir);
    t.buf[t.len] = '\0';
    return t.buf;
}

// [DR-1.0.1 #60] D-4, D-5: a message through env->message only (NULL: none); a NULL text is a
// failed allocation, whose message is skipped.
static void startup_message(const AppStartupEnv *env, const char *text)
{
    if (text == NULL) {
        SJ_LOG("app_startup: no memory for a message; it is skipped");
        return;
    }
    if (env->message != NULL) {
        env->message(text);
    }
}

// [DR-1.0.1 #60] D-4 step 1, D-6: the remembered folder, host_load_file's block trimmed to its
// first NUL and with no trailing CR or LF; NULL (none) when unreadable or empty then.
static char *startup_remembered(const char *installation)
{
    char *text = host_load_file(installation, NULL);
    if (text == NULL) {
        SJ_LOG("app_startup: nothing remembered");
        return NULL;
    }
    size_t n = strlen(text);
    while (n > 0 && (text[n - 1] == '\r' || text[n - 1] == '\n')) {
        n--;
    }
    text[n] = '\0';
    if (n == 0) {
        SJ_LOG("app_startup: nothing remembered (an empty installation.txt)");
        host_free(text);
        return NULL;
    }
    SJ_LOG("app_startup: remembered %s", text);
    return text;
}

// [DR-1.0.1 #60] D-4 step 2, D-6, R-10: the lookup into buf; buf, or NULL for none (no lookup,
// false or an empty path).
static const char *startup_lookup(const AppStartupEnv *env, char *buf, size_t size)
{
    if (env->find_gog == NULL) {
        SJ_LOG("app_startup: no GOG lookup");
        return NULL;
    }
    buf[0] = '\0';
    if (!env->find_gog(buf, size) || buf[0] == '\0') {
        buf[0] = '\0';
        SJ_LOG("app_startup: the GOG lookup found nothing");
        return NULL;
    }
    SJ_LOG("app_startup: the GOG lookup found %s", buf);
    return buf;
}

// [DR-1.0.1 #60] D-4 step 3: content_check of folder; true keeps the pass in *check, false shows
// the check message and frees *check.
static bool startup_check(const AppStartupEnv *env, const char *folder, ContentCheck *check)
{
    if (content_check(folder, check)) {
        SJ_LOG("app_startup: check %s: pass", check->game_dir);
        return true;
    }
    SJ_LOG("app_startup: check %s: fail (listed %d, missing %zu, unreadable %zu)",
           check->game_dir != NULL ? check->game_dir : folder, check->listed ? 1 : 0,
           check->missing, check->unreadable);
    char *text = startup_check_text(check, folder);
    startup_message(env, text);
    free(text);
    content_check_free(check);
    return false;
}

// [DR-1.0.1 #60] D-4 steps 5 and 6 over a passed check's game directory: the installation, the
// first start or the current game alone, the places and the remembered folder.
static AppStartupResult startup_finish(const AppStartupEnv *env, const char *game_dir,
                                       const char *remembered, const char *installation,
                                       const char *save, const char *current)
{
    if (!content_set_installation(game_dir)) {
        SJ_LOG("app_startup: %s cannot be listed since its check", game_dir);
    }
    const char *failed = NULL;
    bool made = true;
    if (host_path_kind(save, NULL) != HOST_PATH_FOLDER) {
        SJ_LOG("app_startup: first start");
        made = app_first_start(save, current, &failed);
    } else if (host_path_kind(current, NULL) != HOST_PATH_FOLDER) {
        SJ_LOG("app_startup: later start; no current game: rebuilt");
        made = app_first_start(NULL, current, &failed);
    } else {
        SJ_LOG("app_startup: later start");
    }
    if (!made) {
        SJ_LOG("app_startup: creation failed at %s", failed != NULL ? failed : "?");
        char *text = app_startup_creation_text(failed);
        startup_message(env, text);
        free(text);
        return APP_STARTUP_FAILED;
    }
    FilesPlaces places = {save, current};
    files_set_places(&places);
    if (remembered != NULL && strcmp(game_dir, remembered) == 0) {
        SJ_LOG("app_startup: installation.txt unchanged");
    } else if (host_save_file(installation, game_dir, strlen(game_dir))) {
        SJ_LOG("app_startup: installation.txt written: %s", game_dir);
    } else {
        SJ_LOG("app_startup: cannot write %s; the folder is not remembered", installation);
    }
    SJ_LOG("app_startup: ready");
    return APP_STARTUP_READY;
}

// [DR-1.0.1 #60] D-4: steps 1-4 until a pass or a cancel, then steps 5 and 6.
static AppStartupResult startup_run(const AppStartupEnv *env, const char *installation,
                                    const char *save, const char *current)
{
    char buf[APP_STARTUP_PATH_SIZE];
    char *remembered = startup_remembered(installation);
    const char *folder = remembered != NULL ? remembered : startup_lookup(env, buf, sizeof buf);
    ContentCheck check;
    memset(&check, 0, sizeof check);
    // A failed folder never returns to the lookup: GD:FL-1's fall-back to step 2 is the dialog.
    while (folder == NULL || !startup_check(env, folder, &check)) {
        SJ_LOG("app_startup: dialog");
        buf[0] = '\0';
        if (env->choose_folder == NULL || !env->choose_folder(STARTUP_TITLE, buf, sizeof buf)) {
            SJ_LOG("app_startup: cancelled");
            host_free(remembered);
            return APP_STARTUP_CANCELLED;
        }
        buf[sizeof buf - 1] = '\0';
        SJ_LOG("app_startup: chose %s", buf);
        folder = buf;
    }
    AppStartupResult result =
        startup_finish(env, check.game_dir, remembered, installation, save, current);
    content_check_free(&check);
    host_free(remembered);
    return result;
}

// [DR-1.0.1 #60] D-4, TA-1.0.1.2 §4.5.1: the three paths, freed on every return.
AppStartupResult app_startup(const AppStartupEnv *env)
{
    if (env == NULL || env->data_folder == NULL) {
        SJ_LOG("app_startup: no env or no data folder");
        return APP_STARTUP_FAILED;
    }
    SJ_LOG("app_startup: data folder %s", env->data_folder);
    char *installation = startup_join(env->data_folder, "installation.txt");
    char *save = startup_join(env->data_folder, "save");
    char *current = startup_join(env->data_folder, "current");
    AppStartupResult result = APP_STARTUP_FAILED;
    if (installation == NULL || save == NULL || current == NULL) {
        SJ_LOG("app_startup: no memory for the data folder's paths");
    } else {
        result = startup_run(env, installation, save, current);
    }
    free(installation);
    free(save);
    free(current);
    return result;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
