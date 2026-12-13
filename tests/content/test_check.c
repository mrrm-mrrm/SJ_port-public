// [DR-1.0.1 #54] content.check (TA-1.0.1.2 §4.2, §8, AD-5; GD-1.0.1 FL-1 steps 2 and 3, AC-2,
// RL-17; TA-1.0.1 §4.6; coding plan CP_54 §4, D-11): FL-1's check (suite check) and the
// installation's index, reads and listing (suite registry), on fake installations the cases build
// under the scratch folder. A check fake holds every required manifest name as an empty file:
// the LIB, AD, MNC and DAT files at the root, the rest in ART. No case reads the sandbox, the
// registry, the GOG folder or the player's folders (TA-1.0.1.2 AD-11).
//
// Each case makes its own folders under SJPORT_TEST_SCRATCH, which CTest's tests.scratch_clean
// empties first; the executable run alone needs that folder emptied too. A held file is opened
// for appending with the C library (Windows only; the case skips elsewhere): SDL 3.4.18's read
// open shares only FILE_SHARE_READ, so it fails on sharing, while the listing and host_path_kind
// still see the file (CP_54 R-2). Every hold is first checked to make host_load_file fail.

// fopen and remove are the C library's; MSVC's CRT asks for fopen_s, which is not portable C
// (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/content/content.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// [DR-1.0.1 #56] The UCRT's low-level I/O for load_short_read's byte-range lock, not Windows SDK
// headers (coding plan CP_56 D-14).
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/locking.h>
#endif

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

#define SCRATCH SJPORT_TEST_SCRATCH

// engine/content's separator in the paths it joins (CP_54 D-3).
#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_MAX_LEN 1024

// ------------------------------------------------------------------------------------- helpers

// dir/rel written with n bytes (an empty file for n 0); the folder must exist.
static bool put(const char *dir, const char *rel, const void *bytes, size_t n)
{
    char path[PATH_MAX_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, bytes, n);
}

static bool make_dir(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_make_dirs(path);
}

static bool remove_file(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return remove(path) == 0;
}

// Whether host_load_file reads path.
static bool readable(const char *path)
{
    size_t n = 0;
    void *data = host_load_file(path, &n);
    bool ok = data != NULL;
    host_free(data);
    return ok;
}

// Opens dir/rel for appending, so that SDL's read open fails on sharing; NULL off Windows.
static FILE *hold(const char *dir, const char *rel)
{
#ifdef _WIN32
    char path[PATH_MAX_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return fopen(path, "ab");
#else
    (void)dir;
    (void)rel;
    return NULL;
#endif
}

// Whether a check fake keeps name at the root (else in ART).
static bool at_root(const char *name)
{
    const char *dot = strrchr(name, '.');
    return dot != NULL && (strcmp(dot, ".LIB") == 0 || strcmp(dot, ".AD") == 0 ||
                           strcmp(dot, ".MNC") == 0 || strcmp(dot, ".DAT") == 0);
}

// A required name's place in a check fake, relative to it: "NAME" or "ART/NAME".
static void fake_rel(char *out, size_t size, const char *name)
{
    snprintf(out, size, at_root(name) ? "%s" : "ART/%s", name);
}

// ASCII A-Z lower-cased in place.
static void to_lower(char *s)
{
    for (; *s != '\0'; s++) {
        if (*s >= 'A' && *s <= 'Z') {
            *s = (char)(*s - 'A' + 'a');
        }
    }
}

// A check fake at dir: every required manifest name as an empty file. With lower set, the names
// and the ART folder are lower-case.
static bool make_fake(const char *dir, bool lower)
{
    if (!make_dir(dir, lower ? "art" : "ART")) {
        return false;
    }
    size_t count = 0;
    const ContentEntry *table = content_manifest(&count);
    size_t made = 0;
    for (size_t i = 0; i < count; i++) {
        if (table[i].need != CONTENT_REQUIRED) {
            continue;
        }
        char rel[64];
        fake_rel(rel, sizeof rel, table[i].name);
        if (lower) {
            to_lower(rel);
        }
        if (!put(dir, rel, NULL, 0)) {
            return false;
        }
        made++;
    }
    return made > 0;
}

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

// content_load gives OK with exactly these n bytes.
static bool loads(const char *name, const void *bytes, size_t n)
{
    void *data = NULL;
    size_t size = 0;
    ContentStatus status = content_load(name, &data, &size);
    bool same = status == CONTENT_OK && data != NULL && size == n &&
                (n == 0 || memcmp(data, bytes, n) == 0);
    content_free(data);
    return same;
}

// content_load gives status, with data NULL and size 0 (both set to other values first).
static bool fails(const char *name, ContentStatus status)
{
    static char other;
    void *data = &other;
    size_t size = 99;
    ContentStatus got = content_load(name, &data, &size);
    bool ok = got == status && data == NULL && size == 0;
    if (got == CONTENT_OK) {
        content_free(data);
    }
    return ok;
}

// A checked result with no problem.
static bool clean_pass(const ContentCheck *check)
{
    return check->listed && check->missing == 0 && check->unreadable == 0 &&
           check->first_count == 0;
}

// ------------------------------------------------------------------------------ suite check

UTEST(check, pass_at_folder)
{
    const char *dir = SCRATCH "/pass_at_folder";
    ASSERT_TRUE(make_fake(dir, false));
    ContentCheck check;
    EXPECT_TRUE(content_check(dir, &check));
    EXPECT_TRUE(clean_pass(&check));
    ASSERT_TRUE(check.game_dir != NULL);
    EXPECT_STREQ(dir, check.game_dir);
    content_check_free(&check);
    ContentCheck zero;
    memset(&zero, 0, sizeof zero);
    EXPECT_EQ(0, memcmp(&zero, &check, sizeof check));
    content_check_free(&check); // safe on a zeroed struct
    content_check_free(NULL);
}

UTEST(check, pass_at_game_spelljam)
{
    ContentCheck check;
    char expect[PATH_MAX_LEN];

    // G holds nothing but GAME\SPELLJAM, which holds the fake.
    const char *g = SCRATCH "/pass_gs/G";
    ASSERT_TRUE(make_fake(SCRATCH "/pass_gs/G/GAME/SPELLJAM", false));
    EXPECT_TRUE(content_check(g, &check));
    EXPECT_TRUE(clean_pass(&check));
    ASSERT_TRUE(check.game_dir != NULL);
    snprintf(expect, sizeof expect, "%s" SEP "GAME" SEP "SPELLJAM", g);
    EXPECT_STREQ(expect, check.game_dir);
    content_check_free(&check);

    // Letter case ignored; game_dir keeps the names on disk.
    const char *h = SCRATCH "/pass_gs/H";
    ASSERT_TRUE(make_fake(SCRATCH "/pass_gs/H/game/spelljam", false));
    EXPECT_TRUE(content_check(h, &check));
    EXPECT_TRUE(clean_pass(&check));
    ASSERT_TRUE(check.game_dir != NULL);
    snprintf(expect, sizeof expect, "%s" SEP "game" SEP "spelljam", h);
    EXPECT_STREQ(expect, check.game_dir);
    content_check_free(&check);

    // A GAME folder without SPELLJAM: the folder itself is checked.
    const char *k = SCRATCH "/pass_gs/K";
    ASSERT_TRUE(make_fake(k, false));
    ASSERT_TRUE(make_dir(k, "GAME"));
    EXPECT_TRUE(content_check(k, &check));
    EXPECT_TRUE(clean_pass(&check));
    ASSERT_TRUE(check.game_dir != NULL);
    EXPECT_STREQ(k, check.game_dir);
    content_check_free(&check);
}

// GD:AC-2: the missing file is named.
UTEST(check, missing_named)
{
    const char *dir = SCRATCH "/missing_named";
    ASSERT_TRUE(make_fake(dir, false));
    ASSERT_TRUE(remove_file(dir, "ART/ITEMS.ITM"));
    ContentCheck check;
    EXPECT_FALSE(content_check(dir, &check));
    EXPECT_TRUE(check.listed);
    EXPECT_EQ((size_t)1, check.missing);
    EXPECT_EQ((size_t)0, check.unreadable);
    ASSERT_EQ((size_t)1, check.first_count);
    ASSERT_TRUE(check.first[0] != NULL);
    EXPECT_STREQ("ITEMS.ITM", check.first[0]);
    EXPECT_EQ((int)CONTENT_MISSING, (int)check.first_status[0]);
    content_check_free(&check);
}

UTEST(check, unreadable_named)
{
#ifndef _WIN32
    UTEST_SKIP("held files need Windows' sharing rules");
#endif
    const char *dir = SCRATCH "/unreadable_named";
    ASSERT_TRUE(make_fake(dir, false));
    // Nothing returns while the file is held: the results are asserted after the close.
    FILE *held = hold(dir, "ART/ITEMS.ITM");
    ASSERT_TRUE(held != NULL);
    bool blocked = !readable(SCRATCH "/unreadable_named/ART/ITEMS.ITM");
    ContentCheck check;
    bool passed = content_check(dir, &check);
    int closed = fclose(held);
    ASSERT_TRUE(blocked);
    ASSERT_EQ(0, closed);
    EXPECT_FALSE(passed);
    EXPECT_TRUE(check.listed);
    EXPECT_EQ((size_t)0, check.missing);
    EXPECT_EQ((size_t)1, check.unreadable);
    EXPECT_EQ((size_t)1, check.first_count);
    EXPECT_STREQ("ITEMS.ITM", check.first[0]);
    EXPECT_EQ((int)CONTENT_UNREADABLE, (int)check.first_status[0]);
    content_check_free(&check);

    // Readable again once closed.
    EXPECT_TRUE(content_check(dir, &check));
    EXPECT_TRUE(clean_pass(&check));
    content_check_free(&check);
}

UTEST(check, not_listed)
{
    const char *base = SCRATCH "/not_listed";
    ASSERT_TRUE(host_make_dirs(base));
    ASSERT_TRUE(put(base, "file.txt", "f", 1));
    const char *folders[2] = {SCRATCH "/not_listed/nosuch", SCRATCH "/not_listed/file.txt"};
    for (size_t i = 0; i < 2; i++) {
        ContentCheck check;
        EXPECT_FALSE(content_check(folders[i], &check));
        EXPECT_FALSE(check.listed);
        EXPECT_EQ((size_t)0, check.missing);
        EXPECT_EQ((size_t)0, check.unreadable);
        EXPECT_EQ((size_t)0, check.first_count);
        ASSERT_TRUE(check.game_dir != NULL);
        EXPECT_STREQ(folders[i], check.game_dir);
        content_check_free(&check);
    }
    ContentCheck check;
    memset(&check, 0xA5, sizeof check);
    EXPECT_FALSE(content_check(NULL, &check));
    EXPECT_FALSE(check.listed);
    EXPECT_TRUE(check.game_dir == NULL);
    EXPECT_EQ((size_t)0, check.missing);
    content_check_free(&check);
    EXPECT_FALSE(content_check(base, NULL));
}

// AD-10's cap: required entries 0, 50, ..., 550, the third held and the rest removed.
UTEST(check, first_ten)
{
#ifndef _WIN32
    UTEST_SKIP("held files need Windows' sharing rules");
#endif
    const char *dir = SCRATCH "/first_ten";
    ASSERT_TRUE(make_fake(dir, false));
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
            ASSERT_TRUE(remove_file(dir, rel));
        }
    }
    // Nothing returns while the file is held: the results are asserted after the close.
    FILE *held = hold(dir, held_rel);
    ASSERT_TRUE(held != NULL);
    ContentCheck check;
    bool passed = content_check(dir, &check);
    ASSERT_EQ(0, fclose(held));
    EXPECT_FALSE(passed);
    EXPECT_TRUE(check.listed);
    EXPECT_EQ((size_t)11, check.missing);
    EXPECT_EQ((size_t)1, check.unreadable);
    ASSERT_EQ((size_t)CONTENT_CHECK_FIRST, check.first_count);
    for (size_t k = 0; k < CONTENT_CHECK_FIRST; k++) {
        ASSERT_TRUE(check.first[k] != NULL);
        EXPECT_STREQ(names[k], check.first[k]);
        EXPECT_EQ((int)(k == 2 ? CONTENT_UNREADABLE : CONTENT_MISSING), (int)check.first_status[k]);
    }
    content_check_free(&check);
}

// Optional entries are never looked at: each is a folder, but the first a held file.
UTEST(check, optional_unchecked)
{
#ifndef _WIN32
    UTEST_SKIP("held files need Windows' sharing rules");
#endif
    const char *dir = SCRATCH "/optional_unchecked";
    ASSERT_TRUE(make_fake(dir, false));
    size_t count = 0;
    const ContentEntry *table = content_manifest(&count);
    const char *first = NULL;
    size_t optional = 0;
    for (size_t i = 0; i < count; i++) {
        if (table[i].need != CONTENT_OPTIONAL) {
            continue;
        }
        if (first == NULL) {
            first = table[i].name;
            ASSERT_TRUE(put(dir, first, "o", 1));
        } else {
            ASSERT_TRUE(make_dir(dir, table[i].name));
        }
        optional++;
    }
    ASSERT_EQ((size_t)45, optional);
    // Nothing returns while the file is held: the results are asserted after the close.
    char first_path[PATH_MAX_LEN];
    snprintf(first_path, sizeof first_path, "%s/%s", dir, first);
    FILE *held = hold(dir, first);
    ASSERT_TRUE(held != NULL);
    bool blocked = !readable(first_path);
    ContentCheck check;
    bool passed = content_check(dir, &check);
    ASSERT_EQ(0, fclose(held));
    ASSERT_TRUE(blocked);
    EXPECT_TRUE(passed);
    EXPECT_TRUE(clean_pass(&check));
    content_check_free(&check);
}

UTEST(check, letter_case)
{
    const char *dir = SCRATCH "/letter_case";
    ASSERT_TRUE(make_fake(dir, true));
    ContentCheck check;
    EXPECT_TRUE(content_check(dir, &check));
    EXPECT_TRUE(clean_pass(&check));
    content_check_free(&check);
}

// The installation in use stays as it was through a passing and a failing check of another folder.
UTEST(check, installation_kept)
{
    const char *a = SCRATCH "/kept/A";
    const char *b = SCRATCH "/kept/B";
    ASSERT_TRUE(make_fake(a, false));
    ASSERT_TRUE(put(a, "ONLYA.TXT", "a", 1));
    ASSERT_TRUE(make_fake(b, false));
    ASSERT_TRUE(put(b, "ONLYB.TXT", "b", 1));
    ASSERT_TRUE(content_set_installation(a));
    ASSERT_TRUE(loads("ONLYA.TXT", "a", 1));

    ContentCheck check;
    EXPECT_TRUE(content_check(b, &check));
    content_check_free(&check);
    ASSERT_TRUE(remove_file(b, "ART/ITEMS.ITM"));
    EXPECT_FALSE(content_check(b, &check));
    EXPECT_EQ((size_t)1, check.missing);
    content_check_free(&check);

    EXPECT_TRUE(loads("ONLYA.TXT", "a", 1));
    EXPECT_TRUE(fails("ONLYB.TXT", CONTENT_MISSING));
}

// --------------------------------------------------------------------------- suite registry

UTEST(registry, load_by_name)
{
    const char *dir = SCRATCH "/reg_name";
    static const uint8_t binary[5] = {0x00, 0x1A, 0x0D, 0x0A, 0xFF};
    ASSERT_TRUE(make_dir(dir, "ART"));
    ASSERT_TRUE(put(dir, "CLSPELLS.DAT", "root", 4));
    ASSERT_TRUE(put(dir, "ART/CLSPELLS.DAT", "art", 3));
    ASSERT_TRUE(put(dir, "ART/OnlyArt.Bin", binary, sizeof binary));
    ASSERT_TRUE(put(dir, "EMPTY.TXT", NULL, 0));
    ASSERT_TRUE(put(dir, "Mixed.Dat", "mixed", 5));
    ASSERT_TRUE(content_set_installation(dir));

    // Letter case ignored, both ways.
    EXPECT_TRUE(loads("mixed.dat", "mixed", 5));
    EXPECT_TRUE(loads("MIXED.DAT", "mixed", 5));
    // The root before ART.
    EXPECT_TRUE(loads("clspells.dat", "root", 4));
    // ART's own name, binary bytes exact (no text-mode translation of 1Ah, 0Dh 0Ah).
    EXPECT_TRUE(loads("ONLYART.BIN", binary, sizeof binary));
    // An empty file: OK, size 0, a block all the same.
    void *data = NULL;
    size_t size = 99;
    EXPECT_EQ((int)CONTENT_OK, (int)content_load("EMPTY.TXT", &data, &size));
    EXPECT_TRUE(data != NULL);
    EXPECT_EQ((size_t)0, size);
    content_free(data);
    // An absent name.
    EXPECT_TRUE(fails("NOSUCH.TXT", CONTENT_MISSING));
    EXPECT_TRUE(fails("", CONTENT_MISSING));
    // NULL arguments.
    EXPECT_TRUE(fails(NULL, CONTENT_MISSING));
    EXPECT_EQ((int)CONTENT_MISSING, (int)content_load("MIXED.DAT", NULL, &size));
    EXPECT_EQ((int)CONTENT_MISSING, (int)content_load("MIXED.DAT", &data, NULL));
    EXPECT_TRUE(data == NULL);
    content_free(NULL);
}

// Reads happen at the call, after the index was built.
UTEST(registry, load_at_call)
{
#ifndef _WIN32
    UTEST_SKIP("held files need Windows' sharing rules");
#endif
    const char *dir = SCRATCH "/reg_call";
    ASSERT_TRUE(make_dir(dir, "ART"));
    ASSERT_TRUE(put(dir, "GONE.TXT", "g", 1));
    ASSERT_TRUE(put(dir, "HELD.TXT", "h", 1));
    ASSERT_TRUE(put(dir, "FOLDER.TXT", "f", 1));
    ASSERT_TRUE(content_set_installation(dir));
    ASSERT_TRUE(loads("GONE.TXT", "g", 1));

    ASSERT_TRUE(remove_file(dir, "GONE.TXT"));
    EXPECT_TRUE(fails("GONE.TXT", CONTENT_MISSING));

    // Nothing returns while the file is held: the results are asserted after the close.
    FILE *held = hold(dir, "HELD.TXT");
    ASSERT_TRUE(held != NULL);
    bool blocked = !readable(SCRATCH "/reg_call/HELD.TXT");
    bool unreadable = fails("HELD.TXT", CONTENT_UNREADABLE);
    ASSERT_EQ(0, fclose(held));
    ASSERT_TRUE(blocked);
    EXPECT_TRUE(unreadable);
    EXPECT_TRUE(loads("HELD.TXT", "h", 1));

    ASSERT_TRUE(remove_file(dir, "FOLDER.TXT"));
    ASSERT_TRUE(make_dir(dir, "FOLDER.TXT"));
    EXPECT_TRUE(fails("FOLDER.TXT", CONTENT_MISSING));

    // A file new since the index: not by its bare name, by its path.
    ASSERT_TRUE(put(dir, "ART/NEW.TXT", "n", 1));
    EXPECT_TRUE(fails("NEW.TXT", CONTENT_MISSING));
    EXPECT_TRUE(loads("ART\\NEW.TXT", "n", 1));
}

// [DR-1.0.1 #56] #54's finding, fixed in host_load_file (coding plan CP_56 D-2, D-14): a file
// that opens but cannot be read to its end is CONTENT_UNREADABLE (TA-1.0.1.2 §4.2), where C1's
// SDL_LoadFile gave CONTENT_OK with the bytes read before the failure. Its second half is locked
// through another handle, so SDL's ReadFile fails after the open; the results are asserted after
// the release.
UTEST(registry, load_short_read)
{
#ifndef _WIN32
    UTEST_SKIP("byte-range locks need Windows");
#else
    const char *dir = SCRATCH "/reg_short";
    static uint8_t big[8192];
    for (size_t i = 0; i < sizeof big; i++) {
        big[i] = (uint8_t)(i * 13 + 5);
    }
    ASSERT_TRUE(make_dir(dir, "ART"));
    ASSERT_TRUE(put(dir, "ART/BIG.DAT", big, sizeof big));
    ASSERT_TRUE(content_set_installation(dir));

    int fd = -1;
    bool opened =
        _sopen_s(&fd, SCRATCH "/reg_short/ART/BIG.DAT", _O_RDONLY | _O_BINARY, _SH_DENYNO, 0) == 0;
    bool locked =
        opened && _lseek(fd, 4096, SEEK_SET) == 4096 && _locking(fd, _LK_NBLCK, 4096) == 0;
    bool unreadable = fails("BIG.DAT", CONTENT_UNREADABLE);
    bool unlocked =
        locked && _lseek(fd, 4096, SEEK_SET) == 4096 && _locking(fd, _LK_UNLCK, 4096) == 0;
    if (opened) {
        _close(fd);
    }
    ASSERT_TRUE(locked);
    ASSERT_TRUE(unlocked);
    EXPECT_TRUE(unreadable);
    EXPECT_TRUE(loads("BIG.DAT", big, sizeof big));
#endif
}

// Paths below the game directory; none leaves it.
UTEST(registry, load_by_path)
{
    const char *base = SCRATCH "/reg_path";
    const char *dir = SCRATCH "/reg_path/P";
    ASSERT_TRUE(make_dir(dir, "ART"));
    ASSERT_TRUE(make_dir(dir, "SAVES/SUB"));
    ASSERT_TRUE(put(base, "X", "x", 1));
    ASSERT_TRUE(put(dir, "ART/ITEMS.ITM", "items", 5));
    ASSERT_TRUE(put(dir, "SAVES/SUB/S1.GSF", "s1", 2));
    ASSERT_TRUE(content_set_installation(dir));

    EXPECT_TRUE(loads("ART\\ITEMS.ITM", "items", 5));
    EXPECT_TRUE(loads("SAVES\\SUB\\S1.GSF", "s1", 2));
    static const char *const refused[] = {
        "..\\X",      "ART\\..\\ART\\ITEMS.ITM", ".\\ART\\ITEMS.ITM", "\\ART\\ITEMS.ITM",
        "ART\\",      "ART\\\\ITEMS.ITM",        "ART/ITEMS.ITM",     "C:\\X",
        "SAVES\\SUB",
    };
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        EXPECT_TRUE(fails(refused[i], CONTENT_MISSING));
        if (!fails(refused[i], CONTENT_MISSING)) {
            printf("   accepted: %s\n", refused[i]);
        }
    }
}

// Counts the visits; continues while ctx's limit allows.
typedef struct Visits {
    size_t count;
    size_t stop_after; /* 0: never stop */
    char text[PATH_MAX_LEN];
} Visits;

static bool visit_rel(const char *rel, void *ctx)
{
    Visits *v = ctx;
    v->count++;
    size_t len = strlen(v->text);
    snprintf(v->text + len, sizeof v->text - len, "%s%s", len > 0 ? "|" : "", rel);
    return v->stop_after == 0 || v->count < v->stop_after;
}

static bool visit_entry(const char *name, HostPathKind kind, void *ctx)
{
    (void)kind;
    return visit_rel(name, ctx);
}

UTEST(registry, no_installation)
{
    const char *dir = SCRATCH "/reg_none";
    ASSERT_TRUE(host_make_dirs(dir));
    ASSERT_TRUE(put(dir, "A.TXT", "a", 1));
    const char *missing[2] = {SCRATCH "/reg_none/nosuch", NULL};
    for (size_t i = 0; i < 2; i++) {
        ASSERT_TRUE(content_set_installation(dir));
        ASSERT_TRUE(loads("A.TXT", "a", 1));
        EXPECT_FALSE(content_set_installation(missing[i]));
        EXPECT_TRUE(fails("A.TXT", CONTENT_MISSING));
        EXPECT_TRUE(fails("ART\\A.TXT", CONTENT_MISSING));
        Visits v = {0};
        EXPECT_FALSE(content_list(visit_rel, &v));
        EXPECT_EQ((size_t)0, v.count);
    }
}

UTEST(registry, list_order)
{
    const char *dir = SCRATCH "/reg_list";
    ASSERT_TRUE(make_dir(dir, "ART/SUB"));
    ASSERT_TRUE(make_dir(dir, "EMPTY"));
    ASSERT_TRUE(put(dir, "B.TXT", "b", 1));
    ASSERT_TRUE(put(dir, "a.txt", "a", 1));
    ASSERT_TRUE(put(dir, "ART2.DAT", "2", 1));
    ASSERT_TRUE(put(dir, "ART/Z.MSH", "z", 1));
    ASSERT_TRUE(put(dir, "ART/SUB/X.BIN", "x", 1));
    ASSERT_TRUE(content_set_installation(dir));

    // Byte order: '2' (32h) before '\' (5Ch), so ART2.DAT before ART\...; 'S' (53h) before 'Z'
    // (5Ah); 'B' (42h) before 'a' (61h). The empty folder gives nothing.
    Visits v = {0};
    EXPECT_TRUE(content_list(visit_rel, &v));
    EXPECT_EQ((size_t)5, v.count);
    EXPECT_STREQ("ART2.DAT|ART\\SUB\\X.BIN|ART\\Z.MSH|B.TXT|a.txt", v.text);

    // A visit returning false stops content_list there.
    Visits stop = {0};
    stop.stop_after = 1;
    EXPECT_FALSE(content_list(visit_rel, &stop));
    EXPECT_EQ((size_t)1, stop.count);
    EXPECT_STREQ("ART2.DAT", stop.text);
    EXPECT_FALSE(content_list(NULL, NULL));

    // host_list_folder: the root's five entries, and its own stop.
    Visits all = {0};
    EXPECT_TRUE(host_list_folder(dir, visit_entry, &all));
    EXPECT_EQ((size_t)5, all.count);
    Visits one = {0};
    one.stop_after = 1;
    EXPECT_FALSE(host_list_folder(dir, visit_entry, &one));
    EXPECT_EQ((size_t)1, one.count);
}

// An order-free digest of a tree: every file's relative path and bytes, every folder's path.
typedef struct Snapshot {
    uint64_t sum;
    size_t files;
    size_t folders;
    bool ok;
} Snapshot;

static uint64_t fnv1a(uint64_t h, const void *p, size_t n)
{
    const uint8_t *b = p;
    for (size_t i = 0; i < n; i++) {
        h = (h ^ b[i]) * 0x100000001B3u;
    }
    return h;
}

typedef struct SnapshotDir {
    Snapshot *snap;
    const char *host_dir;
    const char *rel_dir;
} SnapshotDir;

static void snapshot_dir(Snapshot *snap, const char *host_dir, const char *rel_dir);

static bool snapshot_entry(const char *name, HostPathKind kind, void *ctx)
{
    const SnapshotDir *d = ctx;
    char host[PATH_MAX_LEN];
    char rel[PATH_MAX_LEN];
    snprintf(host, sizeof host, "%s/%s", d->host_dir, name);
    snprintf(rel, sizeof rel, "%s/%s", d->rel_dir, name);
    uint64_t h = fnv1a(0xCBF29CE484222325u, rel, strlen(rel) + 1);
    if (kind == HOST_PATH_FILE) {
        size_t n = 0;
        void *data = host_load_file(host, &n);
        if (data == NULL) {
            d->snap->ok = false;
            return false;
        }
        h = fnv1a(h, data, n);
        host_free(data);
        d->snap->files++;
    } else if (kind == HOST_PATH_FOLDER) {
        d->snap->folders++;
        snapshot_dir(d->snap, host, rel);
    }
    d->snap->sum += h;
    return true;
}

static void snapshot_dir(Snapshot *snap, const char *host_dir, const char *rel_dir)
{
    SnapshotDir d = {snap, host_dir, rel_dir};
    if (!host_list_folder(host_dir, snapshot_entry, &d)) {
        snap->ok = false;
    }
}

static Snapshot snapshot(const char *dir)
{
    Snapshot snap = {0, 0, 0, true};
    snapshot_dir(&snap, dir, "");
    return snap;
}

static bool count_rel(const char *rel, void *ctx)
{
    (void)rel;
    (*(size_t *)ctx)++;
    return true;
}

// GD:RL-17: the registry's reads change nothing in the installation.
UTEST(registry, reads_change_nothing)
{
    const char *dir = SCRATCH "/reg_same";
    ASSERT_TRUE(make_fake(dir, false));
    // A STORY.LIB with one entry, ITEMS.ITM with bytes, and a sub-folder.
    uint8_t story[400 + 5];
    memset(story, 0xFF, 400);
    story[0] = 0x90; // offset 190h = 400, little-endian
    story[1] = 0x01;
    story[2] = 0x00;
    story[3] = 0x00;
    memcpy(story + 400, "story", 5);
    ASSERT_TRUE(put(dir, "STORY.LIB", story, sizeof story));
    ASSERT_TRUE(put(dir, "ART/ITEMS.ITM", "items", 5));
    ASSERT_TRUE(make_dir(dir, "SUB"));
    ASSERT_TRUE(put(dir, "SUB/DEEP.BIN", "deep", 4));

    Snapshot before = snapshot(dir);
    ASSERT_TRUE(before.ok);
    ASSERT_GT(before.files, (size_t)669);
    ASSERT_EQ((size_t)2, before.folders);

    ASSERT_TRUE(content_set_installation(dir));
    EXPECT_TRUE(loads("items.itm", "items", 5));
    EXPECT_TRUE(loads("ART\\ITEMS.ITM", "items", 5));
    EXPECT_TRUE(loads("SUB\\DEEP.BIN", "deep", 4));
    size_t listed = 0;
    EXPECT_TRUE(content_list(count_rel, &listed));
    EXPECT_EQ(before.files, listed);
    ContentCheck check;
    EXPECT_TRUE(content_check(dir, &check));
    content_check_free(&check);
    void *data = NULL;
    size_t size = 0;
    EXPECT_EQ((int)CONTENT_OK, (int)content_lib_entry("STORY.LIB", 0, &data, &size));
    EXPECT_EQ((size_t)5, size);
    content_free(data);

    Snapshot after = snapshot(dir);
    ASSERT_TRUE(after.ok);
    EXPECT_EQ(before.files, after.files);
    EXPECT_EQ(before.folders, after.folders);
    EXPECT_TRUE(before.sum == after.sum);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
