// [DR-1.0.1 #60] app.startup, app.startup_env_places and app.startup_env_default (TA-1.0.1.2
// §4.5.1, §8, AD-10, AD-11, AD-17; GD-1.0.1 FL-1, AC-2, RL-18, RL-19; coding plan CP_60 §4, D-10):
// app_startup with fake functions on fake installations (suite startup), and app_startup_env's
// places with SJPORT_PLACES set (suite startup_env_places) and unset (suite startup_env_default),
// each suite one CTest of this one executable.
//
// Two fake installations are built once per process under SCRATCH/fakes: gog/GAME/SPELLJAM holds
// every required manifest name as an empty file (the LIB, AD, MNC and DAT files at its root, the
// rest in ART), but ART/ITEMS.ITM holding "complete", plus S1.GSF, S1.PTY and S1.SFI at its root;
// incomplete/ is the same without ART/ITEMS.ITM. Each case of suite startup uses SCRATCH/<case>
// and its data folder SCRATCH/<case>/data, never SJ_port_data, with scripted fakes for find_gog,
// choose_folder and message; nothing reads the sandbox, the registry or the GOG folder, and no
// case opens a dialog (TA-1.0.1.2 AD-11). A held file is held with the C library ("ab", Windows
// only; those cases skip elsewhere), each hold checked to make host_load_file fail. CTest runs
// every suite with SDL_VIDEO_DRIVER=dummy and SDL_FILE_DIALOG_DRIVER=none.

// fopen and getenv are the C library's; MSVC's CRT asks for their _s forms, which are not portable
// C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "app/startup.h"
#include "app/startup_test.h"
#include "engine/content/content.h"
#include "engine/files/files.h"
#include "host/host.h"

#ifdef _WIN32
#include "host/win32/win32.h"
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

#define SCRATCH SJPORT_TEST_SCRATCH

// The separator start-up and engine/content join paths with.
#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_MAX_LEN 1024
#define TEXT_MAX 8192
#define N(x) ((long long)(x))

#define FAKE_GOG SCRATCH "/fakes/gog"
#define FAKE_COMPLETE SCRATCH "/fakes/gog/GAME/SPELLJAM"
#define FAKE_INCOMPLETE SCRATCH "/fakes/incomplete"

// TA-1.0.1.2 AD-10's dialog title and the check message's last line.
#define TITLE "Choose the Spelljammer folder: the GOG folder or its GAME\\SPELLJAM folder"
#define CHOOSE "Choose the GOG folder of Spelljammer or its GAME\\SPELLJAM folder."

// ---------------------------------------------------------------------------------------- paths

static void join(char out[PATH_MAX_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_MAX_LEN, "%s/%s", dir, rel);
}

static int kind(const char *path) { return (int)host_path_kind(path, NULL); }

static int kind_in(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return kind(path);
}

// dir/rel written whole with n bytes; the folder must exist.
static bool put(const char *dir, const char *rel, const char *bytes, size_t n)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return host_save_file(path, bytes, n);
}

static bool put_text(const char *dir, const char *rel, const char *text)
{
    return put(dir, rel, text, strlen(text));
}

// Whether dir/rel holds exactly n bytes.
static bool holds(const char *dir, const char *rel, const char *bytes, size_t n)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    bool same = data != NULL && size == n && memcmp(data, bytes, n) == 0;
    host_free(data);
    return same;
}

static bool holds_text(const char *dir, const char *rel, const char *text)
{
    return holds(dir, rel, text, strlen(text));
}

static bool readable(const char *path)
{
    void *data = host_load_file(path, NULL);
    host_free(data);
    return data != NULL;
}

// dir/rel opened for appending, which SDL's read open cannot share, and checked to make
// host_load_file fail; NULL off Windows or when the hold does not block the read.
static FILE *hold_unreadable(const char *dir, const char *rel)
{
#ifdef _WIN32
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    FILE *h = fopen(path, "ab");
    if (h != NULL && readable(path)) {
        fclose(h);
        h = NULL;
    }
    return h;
#else
    (void)dir;
    (void)rel;
    return NULL;
#endif
}

#ifdef _WIN32
#define SKIP_WITHOUT_HOLDS()
#else
#define SKIP_WITHOUT_HOLDS() UTEST_SKIP("held files need Windows' sharing rules")
#endif

static bool count_one(const char *name, HostPathKind k, void *ctx)
{
    (void)name;
    (void)k;
    (*(int *)ctx)++;
    return true;
}

// The number of entries directly in dir; -1 when it cannot be listed.
static int count_entries(const char *dir)
{
    int n = 0;
    return host_list_folder(dir, count_one, &n) ? n : -1;
}

// ------------------------------------------------------------------------------- flat snapshot

// A flat folder as text: its sorted entries, each "name/" for a folder or "name=<bytes>" for a
// file, ';' after each; "" with ok false when it cannot be listed or does not fit.
typedef struct Flat {
    char names[256][64];
    int count;
    bool ok;
} Flat;

static bool flat_one(const char *name, HostPathKind k, void *ctx)
{
    Flat *f = ctx;
    if (f->count >= 256 || strlen(name) >= 60) {
        f->ok = false;
        return false;
    }
    snprintf(f->names[f->count++], 64, "%s%s", name, k == HOST_PATH_FOLDER ? "/" : "");
    return true;
}

static int flat_cmp(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

static void snapshot(const char *dir, char *out, size_t cap)
{
    static Flat f;
    memset(&f, 0, sizeof f);
    f.ok = host_list_folder(dir, flat_one, &f);
    out[0] = '\0';
    if (!f.ok) {
        return;
    }
    qsort(f.names, (size_t)f.count, sizeof f.names[0], flat_cmp);
    size_t len = 0;
    for (int i = 0; i < f.count && len < cap; i++) {
        const char *name = f.names[i];
        size_t n = strlen(name);
        if (n > 0 && name[n - 1] == '/') {
            len += (size_t)snprintf(out + len, cap - len, "%s;", name);
            continue;
        }
        char path[PATH_MAX_LEN];
        join(path, dir, name);
        size_t size = 0;
        char *data = host_load_file(path, &size);
        len += (size_t)snprintf(out + len, cap - len, "%s=%s;", name,
                                data != NULL ? data : "<unreadable>");
        host_free(data);
    }
}

// ----------------------------------------------------------------------------- the manifest

// The i-th required entry of the manifest; NULL past the last.
static const char *required_at(size_t i)
{
    size_t count = 0;
    const ContentEntry *table = content_manifest(&count);
    for (size_t k = 0; k < count; k++) {
        if (table[k].need == CONTENT_REQUIRED) {
            if (i == 0) {
                return table[k].name;
            }
            i--;
        }
    }
    return NULL;
}

static size_t required_count(void)
{
    size_t count = 0;
    const ContentEntry *table = content_manifest(&count);
    size_t n = 0;
    for (size_t k = 0; k < count; k++) {
        n += table[k].need == CONTENT_REQUIRED ? 1 : 0;
    }
    return n;
}

// A required name's place in a fake: "NAME" at the root or "ART/NAME".
static void fake_rel(char *out, size_t size, const char *name)
{
    const char *dot = strrchr(name, '.');
    bool root = dot != NULL && (strcmp(dot, ".LIB") == 0 || strcmp(dot, ".AD") == 0 ||
                                strcmp(dot, ".MNC") == 0 || strcmp(dot, ".DAT") == 0);
    snprintf(out, size, root ? "%s" : "ART/%s", name);
}

// A shop's stock file, STR<n>.INV, DRY<n>.INV or WRH<n>.INV.
static bool stock_name(const char *name)
{
    if (strncmp(name, "STR", 3) != 0 && strncmp(name, "DRY", 3) != 0 &&
        strncmp(name, "WRH", 3) != 0) {
        return false;
    }
    size_t i = 3;
    while (name[i] >= '0' && name[i] <= '9') {
        i++;
    }
    return i > 3 && strcmp(name + i, ".INV") == 0;
}

// dir with every required name as an empty file, its ART folder made; false when none was made.
static bool make_fake(const char *dir)
{
    char art[PATH_MAX_LEN];
    join(art, dir, "ART");
    if (!host_remove_tree(dir) || !host_make_dirs(art)) {
        return false;
    }
    size_t made = 0;
    for (size_t i = 0;; i++) {
        const char *name = required_at(i);
        if (name == NULL) {
            break;
        }
        char rel[64];
        fake_rel(rel, sizeof rel, name);
        if (!put(dir, rel, NULL, 0)) {
            return false;
        }
        made++;
    }
    return made > 0;
}

// The two fakes of the process (D-10), built at the first call.
static bool fakes_ready(void)
{
    static int state; // 0 not built, 1 built, -1 failed
    if (state == 0) {
        bool ok = make_fake(FAKE_COMPLETE) && make_fake(FAKE_INCOMPLETE) &&
                  put_text(FAKE_COMPLETE, "ART/ITEMS.ITM", "complete") &&
                  put_text(FAKE_COMPLETE, "S1.GSF", "S1.GSF") &&
                  put_text(FAKE_COMPLETE, "S1.PTY", "S1.PTY") &&
                  put_text(FAKE_COMPLETE, "S1.SFI", "S1.SFI") &&
                  put_text(FAKE_INCOMPLETE, "S1.GSF", "S1.GSF");
        char items[PATH_MAX_LEN];
        join(items, FAKE_INCOMPLETE, "ART/ITEMS.ITM");
        ok = ok && host_remove(items) && count_entries(FAKE_COMPLETE "/ART") > 600 &&
             count_entries(FAKE_INCOMPLETE "/ART") > 600;
        state = ok ? 1 : -1;
    }
    return state == 1;
}

// ------------------------------------------------------------------------------------- the fakes

#define SCRIPT_MAX 8

typedef struct Fakes {
    // find_gog
    int lookups;
    bool lookup_result;
    const char *lookup_path;
    // choose_folder: script[i] is the i-th answer, a folder or NULL for a cancel
    const char *script[SCRIPT_MAX];
    int script_len;
    int dialogs;
    bool overrun;
    char titles[SCRIPT_MAX][160];
    // message
    char *messages[SCRIPT_MAX];
    int message_count;
} Fakes;

static Fakes fk;

static bool fake_find_gog(char *out, size_t size)
{
    fk.lookups++;
    snprintf(out, size, "%s", fk.lookup_path != NULL ? fk.lookup_path : "");
    return fk.lookup_result;
}

static bool fake_choose_folder(const char *title, char *out, size_t size)
{
    if (fk.dialogs >= fk.script_len) {
        fk.overrun = true;
        fk.dialogs++;
        return false;
    }
    snprintf(fk.titles[fk.dialogs], sizeof fk.titles[0], "%s", title != NULL ? title : "(null)");
    const char *answer = fk.script[fk.dialogs++];
    if (answer == NULL) {
        return false;
    }
    snprintf(out, size, "%s", answer);
    return true;
}

static void fake_message(const char *text)
{
    if (fk.message_count < SCRIPT_MAX) {
        size_t n = strlen(text) + 1;
        char *copy = malloc(n);
        if (copy != NULL) {
            memcpy(copy, text, n);
        }
        fk.messages[fk.message_count] = copy;
    }
    fk.message_count++;
}

static void fakes_clear(void)
{
    for (int i = 0; i < SCRIPT_MAX; i++) {
        free(fk.messages[i]);
    }
    memset(&fk, 0, sizeof fk);
}

// The i-th message, or "" when none was recorded.
static const char *message_at(int i)
{
    return i < fk.message_count && i < SCRIPT_MAX && fk.messages[i] != NULL ? fk.messages[i] : "";
}

// --------------------------------------------------------------------------------------- the case

typedef struct Case {
    char root[PATH_MAX_LEN];
    char data[PATH_MAX_LEN];
    char save[PATH_MAX_LEN];
    char current[PATH_MAX_LEN];
    char installation[PATH_MAX_LEN];
    AppStartupEnv env;
} Case;

static Case cs;

// D-10's set-up: the countdown cleared, another installation in use and the places unset, so a
// case that passes proves start-up set them; SCRATCH/name rebuilt with no data folder; the fakes
// scripted from nothing, with find_gog, choose_folder and message in env.
static bool setup(const char *name)
{
    app_startup_test_fail(0, 0);
    fakes_clear();
    memset(&cs, 0, sizeof cs);
    if (!fakes_ready() || !content_set_installation(FAKE_INCOMPLETE)) {
        return false;
    }
    files_set_places(NULL);
    join(cs.root, SCRATCH, name);
    join(cs.data, cs.root, "data");
    snprintf(cs.save, sizeof cs.save, "%s" SEP "save", cs.data);
    snprintf(cs.current, sizeof cs.current, "%s" SEP "current", cs.data);
    join(cs.installation, cs.data, "installation.txt");
    cs.env.data_folder = cs.data;
    cs.env.find_gog = fake_find_gog;
    cs.env.choose_folder = fake_choose_folder;
    cs.env.message = fake_message;
    return host_remove_tree(cs.root) && host_make_dirs(cs.root);
}

static bool remember(const char *text, size_t n)
{
    return host_make_dirs(cs.data) && put(cs.data, "installation.txt", text, n);
}

// The check message of a folder that cannot be read, and of one that lacks only ITEMS.ITM.
static void text_unlisted(char *out, size_t size, const char *dir)
{
    snprintf(out, size, "%s cannot be read.\n" CHOOSE, dir);
}

static void text_items(char *out, size_t size, const char *dir)
{
    snprintf(out, size,
             "%s is not a complete Spelljammer installation.\nMissing: ITEMS.ITM.\n" CHOOSE, dir);
}

static void text_creation(char *out, size_t size, const char *path)
{
    snprintf(out, size, "Spelljammer cannot create %s.\nThe next start tries again.", path);
}

// The game directory content_check gives for the GOG fake.
#define GOG_GAME_DIR FAKE_GOG SEP "GAME" SEP "SPELLJAM"

// ----------------------------------------------------------------------------- suite startup

// FL-1 step 1 and steps 5-6: a remembered complete folder, with a CR LF after it, passes; no
// lookup, dialog or message; the first start copies no save; installation.txt is not rewritten;
// the installation and the places are start-up's (M1, M8, M12, M14).
UTEST(startup, remembered_pass)
{
    ASSERT_TRUE(setup("remembered_pass"));
    static const char remembered[] = FAKE_COMPLETE "\r\n";
    ASSERT_TRUE(remember(remembered, strlen(remembered)));

    EXPECT_EQ((int)APP_STARTUP_READY, (int)app_startup(&cs.env));
    EXPECT_EQ(0, fk.lookups);
    EXPECT_EQ(0, fk.dialogs);
    EXPECT_EQ(0, fk.message_count);
    EXPECT_EQ(3, count_entries(cs.data));
    // [DR-1.0.1 #182] The first start copies none of the installation's saves (TA-1.0.1.7 §4.8).
    EXPECT_EQ((int)HOST_PATH_FOLDER, kind(cs.save));
    EXPECT_EQ(0, count_entries(cs.save));
    EXPECT_EQ((int)HOST_PATH_NONE, kind_in(cs.save, "S1.GSF"));
    EXPECT_EQ((int)HOST_PATH_NONE, kind_in(cs.save, "S1.PTY"));
    EXPECT_EQ((int)HOST_PATH_NONE, kind_in(cs.save, "S1.SFI"));
    EXPECT_EQ((int)HOST_PATH_FOLDER, kind(cs.current));
    EXPECT_GT(count_entries(cs.current), 0);
    EXPECT_TRUE(holds(cs.data, "installation.txt", remembered, strlen(remembered)));

    // Step 5's installation: the complete fake's ITEMS.ITM, where setup set the incomplete one.
    void *data = NULL;
    size_t size = 0;
    ASSERT_EQ((int)CONTENT_OK, (int)content_load("ITEMS.ITM", &data, &size));
    EXPECT_EQ(N(8), N(size));
    EXPECT_TRUE(data != NULL && memcmp(data, "complete", 8) == 0);
    content_free(data);

    // Step 6's places: a save path and a current-game name reach their folders.
    FILEOBJ *f = file_open("C:\\SPELLJAM\\PROBE.GSF", "w");
    ASSERT_TRUE(f != NULL);
    file_close(f);
    // [DR-1.0.1 #184] A save's file is its stored name (TA-1.0.1.7 §4.2).
    EXPECT_EQ((int)HOST_PATH_FILE, kind_in(cs.save, "PROBE_save.sav"));
    EXPECT_EQ((int)HOST_PATH_NONE, kind_in(cs.save, "PROBE.GSF"));
    f = file_open("DEFAULT.PTY", "w");
    ASSERT_TRUE(f != NULL);
    file_close(f);
    EXPECT_EQ((int)HOST_PATH_FILE, kind_in(cs.current, "DEFAULT.PTY"));
    files_reset();
}

// GD:AC-2: a remembered incomplete folder: exactly the check message naming ITEMS.ITM, then one
// dialog with AD-10's title; the complete fake chosen passes; installation.txt rewritten (M3).
UTEST(startup, remembered_fail)
{
    ASSERT_TRUE(setup("remembered_fail"));
    ASSERT_TRUE(remember(FAKE_INCOMPLETE, strlen(FAKE_INCOMPLETE)));
    fk.script[0] = FAKE_GOG;
    fk.script_len = 1;

    EXPECT_EQ((int)APP_STARTUP_READY, (int)app_startup(&cs.env));
    EXPECT_EQ(0, fk.lookups);
    ASSERT_EQ(1, fk.message_count);
    char expect[TEXT_MAX];
    text_items(expect, sizeof expect, FAKE_INCOMPLETE);
    EXPECT_STREQ(expect, message_at(0));
    ASSERT_EQ(1, fk.dialogs);
    EXPECT_FALSE(fk.overrun);
    EXPECT_STREQ(TITLE, fk.titles[0]);
    EXPECT_TRUE(holds_text(cs.data, "installation.txt", GOG_GAME_DIR));
}

// GD §8's remembered folder gone: the check message for a folder that cannot be read; a cancel is
// CANCELLED and the data folder keeps installation.txt alone (AD-17).
UTEST(startup, remembered_gone)
{
    ASSERT_TRUE(setup("remembered_gone"));
    char missing[PATH_MAX_LEN];
    join(missing, cs.root, "missing");
    ASSERT_TRUE(remember(missing, strlen(missing)));
    fk.script[0] = NULL;
    fk.script_len = 1;

    EXPECT_EQ((int)APP_STARTUP_CANCELLED, (int)app_startup(&cs.env));
    ASSERT_EQ(1, fk.message_count);
    char expect[TEXT_MAX];
    text_unlisted(expect, sizeof expect, missing);
    EXPECT_STREQ(expect, message_at(0));
    EXPECT_EQ(1, fk.dialogs);
    EXPECT_EQ(0, fk.lookups);
    EXPECT_EQ(1, count_entries(cs.data));
    EXPECT_TRUE(holds_text(cs.data, "installation.txt", missing));
}

// FL-1 step 1 to step 2: no installation.txt, the lookup's folder passes with no dialog;
// installation.txt is content_check's game directory, its GAME\SPELLJAM.
UTEST(startup, registry_pass)
{
    ASSERT_TRUE(setup("registry_pass"));
    fk.lookup_result = true;
    fk.lookup_path = FAKE_GOG;

    EXPECT_EQ((int)APP_STARTUP_READY, (int)app_startup(&cs.env));
    EXPECT_EQ(1, fk.lookups);
    EXPECT_EQ(0, fk.dialogs);
    EXPECT_EQ(0, fk.message_count);
    EXPECT_TRUE(holds_text(cs.data, "installation.txt", GOG_GAME_DIR));
    EXPECT_EQ((int)HOST_PATH_FOLDER, kind(cs.save));
    EXPECT_EQ(0, count_entries(cs.save)); // [DR-1.0.1 #182] no save copied (TA-1.0.1.7 §4.8)
}

// The lookup's folder fails: the message, the dialog, the complete fake passes.
UTEST(startup, registry_fail)
{
    ASSERT_TRUE(setup("registry_fail"));
    fk.lookup_result = true;
    fk.lookup_path = FAKE_INCOMPLETE;
    fk.script[0] = FAKE_GOG;
    fk.script_len = 1;

    EXPECT_EQ((int)APP_STARTUP_READY, (int)app_startup(&cs.env));
    EXPECT_EQ(1, fk.lookups);
    ASSERT_EQ(1, fk.message_count);
    char expect[TEXT_MAX];
    text_items(expect, sizeof expect, FAKE_INCOMPLETE);
    EXPECT_STREQ(expect, message_at(0));
    EXPECT_EQ(1, fk.dialogs);
    EXPECT_FALSE(fk.overrun);
    EXPECT_TRUE(holds_text(cs.data, "installation.txt", GOG_GAME_DIR));
}

// FL-1 step 2: nothing found goes to the dialog with no message; a cancel is CANCELLED and nothing
// is created (AD-17; M6).
UTEST(startup, none_found)
{
    ASSERT_TRUE(setup("none_found"));
    fk.lookup_result = false;
    fk.lookup_path = FAKE_GOG; // written, but the result says none
    fk.script[0] = NULL;
    fk.script_len = 1;

    EXPECT_EQ((int)APP_STARTUP_CANCELLED, (int)app_startup(&cs.env));
    EXPECT_EQ(1, fk.lookups);
    EXPECT_EQ(1, fk.dialogs);
    EXPECT_STREQ(TITLE, fk.titles[0]);
    EXPECT_EQ(0, fk.message_count);
    EXPECT_EQ((int)HOST_PATH_NONE, kind(cs.data));
}

// No lookup at all (a debug run's SJPORT_PLACES, or no Windows): the same.
UTEST(startup, no_lookup)
{
    ASSERT_TRUE(setup("no_lookup"));
    cs.env.find_gog = NULL;
    fk.script[0] = NULL;
    fk.script_len = 1;

    EXPECT_EQ((int)APP_STARTUP_CANCELLED, (int)app_startup(&cs.env));
    EXPECT_EQ(0, fk.lookups);
    EXPECT_EQ(1, fk.dialogs);
    EXPECT_EQ(0, fk.message_count);
    EXPECT_EQ((int)HOST_PATH_NONE, kind(cs.data));

    // A NULL choose_folder is a cancel too, with no dialog.
    cs.env.choose_folder = NULL;
    EXPECT_EQ((int)APP_STARTUP_CANCELLED, (int)app_startup(&cs.env));
    EXPECT_EQ(1, fk.dialogs);
    EXPECT_EQ((int)HOST_PATH_NONE, kind(cs.data));
}

// D-6, R-10: an installation.txt of CR LF alone is none, so the lookup runs (M19); an empty
// lookup result is none too, so the dialog follows with no message.
UTEST(startup, empty_remembered)
{
    ASSERT_TRUE(setup("empty_remembered"));
    ASSERT_TRUE(remember("\r\n", 2));
    fk.lookup_result = true;
    fk.lookup_path = "";
    fk.script[0] = FAKE_GOG;
    fk.script_len = 1;

    EXPECT_EQ((int)APP_STARTUP_READY, (int)app_startup(&cs.env));
    EXPECT_EQ(1, fk.lookups);
    EXPECT_EQ(1, fk.dialogs);
    EXPECT_EQ(0, fk.message_count);
    EXPECT_TRUE(holds_text(cs.data, "installation.txt", GOG_GAME_DIR));
}

// GD:AC-2: the dialog repeats until a complete folder: two messages, three dialogs.
UTEST(startup, dialog_again)
{
    ASSERT_TRUE(setup("dialog_again"));
    fk.lookup_result = false;
    fk.script[0] = FAKE_INCOMPLETE;
    fk.script[1] = FAKE_INCOMPLETE;
    fk.script[2] = FAKE_GOG;
    fk.script_len = 3;

    EXPECT_EQ((int)APP_STARTUP_READY, (int)app_startup(&cs.env));
    EXPECT_EQ(3, fk.dialogs);
    EXPECT_FALSE(fk.overrun);
    ASSERT_EQ(2, fk.message_count);
    char expect[TEXT_MAX];
    text_items(expect, sizeof expect, FAKE_INCOMPLETE);
    EXPECT_STREQ(expect, message_at(0));
    EXPECT_STREQ(expect, message_at(1));
    for (int i = 0; i < 3; i++) {
        EXPECT_STREQ(TITLE, fk.titles[i]);
    }
}

// The case's fake at SCRATCH/<case>/fake given by the lookup, then a cancel; its one message.
static bool texts_run(const char *fake, char *got, size_t size)
{
    fk.lookup_result = true;
    fk.lookup_path = fake;
    fk.script[0] = NULL;
    fk.script_len = 1;
    bool cancelled = app_startup(&cs.env) == APP_STARTUP_CANCELLED;
    snprintf(got, size, "%s", message_at(0));
    return cancelled && fk.message_count == 1 && fk.dialogs == 1;
}

// AD-10's cap (content.check's pattern): required entries 0, 50, ..., 550, the third held and the
// rest removed: ten names over both lines in the manifest's order, the unreadable one on its own
// line, which, as the last line shown, carries " and 2 more" (M4, M5).
UTEST(startup, texts_cap)
{
    SKIP_WITHOUT_HOLDS();
    ASSERT_TRUE(setup("texts_cap"));
    char fake[PATH_MAX_LEN];
    join(fake, cs.root, "fake");
    ASSERT_TRUE(make_fake(fake));
    const char *names[12];
    char held_rel[64] = "";
    for (size_t k = 0; k < 12; k++) {
        names[k] = required_at(k * 50);
        ASSERT_TRUE(names[k] != NULL);
        char rel[64];
        fake_rel(rel, sizeof rel, names[k]);
        if (k == 2) {
            snprintf(held_rel, sizeof held_rel, "%s", rel);
        } else {
            char path[PATH_MAX_LEN];
            join(path, fake, rel);
            ASSERT_TRUE(host_remove(path));
        }
    }
    // Nothing returns while the file is held: the results are asserted after the close.
    FILE *held = hold_unreadable(fake, held_rel);
    ASSERT_TRUE(held != NULL);
    char got[TEXT_MAX];
    bool ran = texts_run(fake, got, sizeof got);
    ASSERT_EQ(0, fclose(held));
    EXPECT_TRUE(ran);
    char expect[TEXT_MAX];
    snprintf(expect, sizeof expect,
             "%s is not a complete Spelljammer installation.\n"
             "Missing: %s, %s, %s, %s, %s, %s, %s, %s, %s.\n"
             "Unreadable: %s and 2 more.\n" CHOOSE,
             fake, names[0], names[1], names[3], names[4], names[5], names[6], names[7], names[8],
             names[9], names[2]);
    EXPECT_STREQ(expect, got);
}

// An empty folder that can be listed: the first ten required names under Missing alone, with the
// rest counted (M4).
UTEST(startup, texts_missing_many)
{
    ASSERT_TRUE(setup("texts_missing_many"));
    char empty[PATH_MAX_LEN];
    join(empty, cs.root, "empty");
    ASSERT_TRUE(host_make_dirs(empty));
    size_t total = required_count();
    ASSERT_GT(N(total), N(10));
    char got[TEXT_MAX];
    EXPECT_TRUE(texts_run(empty, got, sizeof got));
    char expect[TEXT_MAX];
    int len = snprintf(expect, sizeof expect,
                       "%s is not a complete Spelljammer installation.\nMissing: ", empty);
    for (size_t i = 0; i < 10; i++) {
        const char *name = required_at(i);
        ASSERT_TRUE(name != NULL);
        len += snprintf(expect + len, sizeof expect - (size_t)len, "%s%s", i > 0 ? ", " : "", name);
    }
    snprintf(expect + len, sizeof expect - (size_t)len, " and %zu more.\n" CHOOSE, total - 10);
    EXPECT_STREQ(expect, got);
}

// One held file: its name under Unreadable alone.
UTEST(startup, texts_unreadable)
{
    SKIP_WITHOUT_HOLDS();
    ASSERT_TRUE(setup("texts_unreadable"));
    char fake[PATH_MAX_LEN];
    join(fake, cs.root, "fake");
    ASSERT_TRUE(make_fake(fake));
    FILE *held = hold_unreadable(fake, "ART/ITEMS.ITM");
    ASSERT_TRUE(held != NULL);
    char got[TEXT_MAX];
    bool ran = texts_run(fake, got, sizeof got);
    ASSERT_EQ(0, fclose(held));
    EXPECT_TRUE(ran);
    char expect[TEXT_MAX];
    snprintf(expect, sizeof expect,
             "%s is not a complete Spelljammer installation.\nUnreadable: ITEMS.ITM.\n" CHOOSE,
             fake);
    EXPECT_STREQ(expect, got);
}

// GD:FL-1 step 4: a file at <data>\save makes the first start fail at its save folder (after the
// retry's second of refused renames): the creation message names <data>\save, never a .new folder,
// and nothing is remembered, no current game kept (M7, M11).
UTEST(startup, first_fail_save)
{
    ASSERT_TRUE(setup("first_fail_save"));
    ASSERT_TRUE(host_make_dirs(cs.data));
    ASSERT_TRUE(put_text(cs.data, "save", "a file"));
    fk.lookup_result = true;
    fk.lookup_path = FAKE_GOG;

    EXPECT_EQ((int)APP_STARTUP_FAILED, (int)app_startup(&cs.env));
    ASSERT_EQ(1, fk.message_count);
    char expect[TEXT_MAX];
    text_creation(expect, sizeof expect, cs.save);
    EXPECT_STREQ(expect, message_at(0));
    EXPECT_EQ((int)HOST_PATH_NONE, kind(cs.installation));
    EXPECT_EQ((int)HOST_PATH_NONE, kind(cs.current));
    EXPECT_EQ((int)HOST_PATH_NONE, kind_in(cs.data, "save.new"));
    EXPECT_EQ((int)HOST_PATH_NONE, kind_in(cs.data, "current.new"));
    EXPECT_TRUE(holds_text(cs.data, "save", "a file"));
}

// The first start fails at its first operation, the current game's (ten calls refused): the
// creation message names <data>\current; nothing remembered, no save folder (M7, M11).
UTEST(startup, first_fail_current)
{
    ASSERT_TRUE(setup("first_fail_current"));
    fk.lookup_result = true;
    fk.lookup_path = FAKE_GOG;
    app_startup_test_fail(1, 10);

    EXPECT_EQ((int)APP_STARTUP_FAILED, (int)app_startup(&cs.env));
    app_startup_test_fail(0, 0);
    ASSERT_EQ(1, fk.message_count);
    char expect[TEXT_MAX];
    text_creation(expect, sizeof expect, cs.current);
    EXPECT_STREQ(expect, message_at(0));
    EXPECT_EQ((int)HOST_PATH_NONE, kind(cs.installation));
    EXPECT_EQ((int)HOST_PATH_NONE, kind(cs.save));
    EXPECT_EQ((int)HOST_PATH_NONE, kind(cs.current));
}

// The save folder and the current game in place: a later start copies nothing (the fake holds
// S1.*) and leaves both as they were (GD:AC-3's FL-1 part; M9).
UTEST(startup, later_start)
{
    ASSERT_TRUE(setup("later_start"));
    ASSERT_TRUE(host_make_dirs(cs.save));
    ASSERT_TRUE(host_make_dirs(cs.current));
    ASSERT_TRUE(put_text(cs.save, "MARKER.GSF", "marker"));
    ASSERT_TRUE(put_text(cs.current, "DEFAULT.PTY", "mine"));
    ASSERT_TRUE(remember(FAKE_COMPLETE, strlen(FAKE_COMPLETE)));
    static char save_before[TEXT_MAX], current_before[TEXT_MAX];
    static char save_after[TEXT_MAX], current_after[TEXT_MAX];
    snapshot(cs.save, save_before, sizeof save_before);
    snapshot(cs.current, current_before, sizeof current_before);
    ASSERT_STREQ("MARKER.GSF=marker;", save_before);
    ASSERT_STREQ("DEFAULT.PTY=mine;", current_before);

    EXPECT_EQ((int)APP_STARTUP_READY, (int)app_startup(&cs.env));
    snapshot(cs.save, save_after, sizeof save_after);
    snapshot(cs.current, current_after, sizeof current_after);
    EXPECT_STREQ(save_before, save_after);
    EXPECT_STREQ(current_before, current_after);
    EXPECT_EQ(3, count_entries(cs.data));
    EXPECT_EQ(0, fk.message_count);
    EXPECT_TRUE(holds_text(cs.data, "installation.txt", FAKE_COMPLETE));
}

// The expected rebuilt current game: every required stock file, empty, in the manifest's order.
static void stock_snapshot(char *out, size_t cap)
{
    static Flat f;
    memset(&f, 0, sizeof f);
    for (size_t i = 0;; i++) {
        const char *name = required_at(i);
        if (name == NULL) {
            break;
        }
        if (stock_name(name) && f.count < 256) {
            snprintf(f.names[f.count++], 64, "%s", name);
        }
    }
    qsort(f.names, (size_t)f.count, sizeof f.names[0], flat_cmp);
    size_t len = 0;
    out[0] = '\0';
    for (int i = 0; i < f.count && len < cap; i++) {
        len += (size_t)snprintf(out + len, cap - len, "%s=;", f.names[i]);
    }
}

// GD:RL-18: the save folder in place and no current game: the current game alone is rebuilt from
// the installation's stock files; the save folder is untouched (M10).
UTEST(startup, later_rebuild)
{
    ASSERT_TRUE(setup("later_rebuild"));
    ASSERT_TRUE(host_make_dirs(cs.save));
    ASSERT_TRUE(put_text(cs.save, "MARKER.GSF", "marker"));
    ASSERT_TRUE(remember(FAKE_COMPLETE, strlen(FAKE_COMPLETE)));
    static char save_before[TEXT_MAX], save_after[TEXT_MAX];
    static char current_after[TEXT_MAX], stock[TEXT_MAX];
    snapshot(cs.save, save_before, sizeof save_before);
    ASSERT_STREQ("MARKER.GSF=marker;", save_before);
    stock_snapshot(stock, sizeof stock);
    ASSERT_GT(N(strlen(stock)), N(0));

    EXPECT_EQ((int)APP_STARTUP_READY, (int)app_startup(&cs.env));
    snapshot(cs.save, save_after, sizeof save_after);
    snapshot(cs.current, current_after, sizeof current_after);
    EXPECT_STREQ(save_before, save_after);
    EXPECT_STREQ(stock, current_after);
    EXPECT_EQ(0, fk.message_count);
}

// GD:FL-1 step 4's later start: the rebuild fails: the creation message names <data>\current, no
// current game is kept and the save folder is untouched (M11).
UTEST(startup, later_rebuild_fail)
{
    ASSERT_TRUE(setup("later_rebuild_fail"));
    ASSERT_TRUE(host_make_dirs(cs.save));
    ASSERT_TRUE(put_text(cs.save, "MARKER.GSF", "marker"));
    ASSERT_TRUE(remember(FAKE_COMPLETE, strlen(FAKE_COMPLETE)));
    static char save_before[TEXT_MAX], save_after[TEXT_MAX];
    snapshot(cs.save, save_before, sizeof save_before);
    ASSERT_STREQ("MARKER.GSF=marker;", save_before);
    app_startup_test_fail(1, 10);

    EXPECT_EQ((int)APP_STARTUP_FAILED, (int)app_startup(&cs.env));
    app_startup_test_fail(0, 0);
    ASSERT_EQ(1, fk.message_count);
    char expect[TEXT_MAX];
    text_creation(expect, sizeof expect, cs.current);
    EXPECT_STREQ(expect, message_at(0));
    EXPECT_EQ((int)HOST_PATH_NONE, kind(cs.current));
    snapshot(cs.save, save_after, sizeof save_after);
    EXPECT_STREQ(save_before, save_after);
}

// NULL env and a NULL data folder are FAILED, with no function called.
UTEST(startup, arguments)
{
    ASSERT_TRUE(setup("arguments"));
    EXPECT_EQ((int)APP_STARTUP_FAILED, (int)app_startup(NULL));
    cs.env.data_folder = NULL;
    fk.lookup_result = true;
    fk.lookup_path = FAKE_GOG;
    EXPECT_EQ((int)APP_STARTUP_FAILED, (int)app_startup(&cs.env));
    EXPECT_EQ(0, fk.lookups);
    EXPECT_EQ(0, fk.dialogs);
    EXPECT_EQ(0, fk.message_count);
    EXPECT_FALSE(app_startup_env(NULL));
}

// ------------------------------------------------------------- suites startup_env_*

// <program folder>SJ_port_data into out; false without a program folder.
static bool beside_program(char out[PATH_MAX_LEN])
{
    const char *program = host_program_folder();
    if (program == NULL || program[0] == '\0') {
        return false;
    }
    snprintf(out, PATH_MAX_LEN, "%sSJ_port_data", program);
    return true;
}

// The pointers every build sets, and the dialog that shows nothing under the dummy driver.
static bool env_functions(const AppStartupEnv *env)
{
    if (env->choose_folder != host_choose_folder || env->message != host_message_box) {
        return false;
    }
    if (!host_init(true)) {
        return false;
    }
    char out[64] = "unchanged";
    bool chosen = env->choose_folder("app.startup_env: the dialog's title", out, sizeof out);
    host_shutdown();
    return !chosen && out[0] == '\0';
}

// CTest sets SJPORT_PLACES to a scratch folder with a trailing '/': without NDEBUG it is the data
// folder, that '/' dropped, and there is no lookup (M21); under NDEBUG it is ignored (M13).
// Nothing is created, beside the program either.
UTEST(startup_env_places, override)
{
    const char *var = host_getenv("SJPORT_PLACES");
    ASSERT_TRUE(var != NULL);
    size_t var_len = strlen(var);
    ASSERT_GT(N(var_len), N(1));
    ASSERT_TRUE(var[var_len - 1] == '/');
    char places[PATH_MAX_LEN];
    snprintf(places, sizeof places, "%.*s", (int)(var_len - 1), var);
    char beside[PATH_MAX_LEN];
    ASSERT_TRUE(beside_program(beside));
    ASSERT_EQ((int)HOST_PATH_NONE, kind(places));
    ASSERT_EQ((int)HOST_PATH_NONE, kind(beside));

    AppStartupEnv env;
    memset(&env, 0, sizeof env);
    ASSERT_TRUE(app_startup_env(&env));
    ASSERT_TRUE(env.data_folder != NULL);
#ifndef NDEBUG
    EXPECT_STREQ(places, env.data_folder);
    EXPECT_TRUE(env.find_gog == NULL);
#else
    EXPECT_STREQ(beside, env.data_folder);
#ifdef _WIN32
    EXPECT_TRUE(env.find_gog == win32_gog_path);
#else
    EXPECT_TRUE(env.find_gog == NULL);
#endif
#endif
    EXPECT_TRUE(env_functions(&env));
    EXPECT_EQ((int)HOST_PATH_NONE, kind(places));
    EXPECT_EQ((int)HOST_PATH_NONE, kind(beside));
}

// CTest unsets SJPORT_PLACES: the data folder is SJ_port_data beside the program in every build,
// with the lookup on Windows; nothing is created.
UTEST(startup_env_default, beside_program)
{
    ASSERT_TRUE(host_getenv("SJPORT_PLACES") == NULL);
    char beside[PATH_MAX_LEN];
    ASSERT_TRUE(beside_program(beside));
    ASSERT_EQ((int)HOST_PATH_NONE, kind(beside));

    AppStartupEnv env;
    memset(&env, 0, sizeof env);
    ASSERT_TRUE(app_startup_env(&env));
    ASSERT_TRUE(env.data_folder != NULL);
    EXPECT_STREQ(beside, env.data_folder);
#ifdef _WIN32
    EXPECT_TRUE(env.find_gog == win32_gog_path);
#else
    EXPECT_TRUE(env.find_gog == NULL);
#endif
    EXPECT_TRUE(env_functions(&env));
    EXPECT_EQ((int)HOST_PATH_NONE, kind(beside));
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
