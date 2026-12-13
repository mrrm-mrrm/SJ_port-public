// [DR-1.0.1 #186] files.find (TA-1.0.1.7 §4.2 "The directory calls", §8, AD-3; GD-1.0.1 RL-4,
// RL-15, RL-21, RL-23, PD-10, PD-11, PD-70; coding plan CP_186 §4): engine/files' directory calls
// of row F2, suite find, against Borland's results as TA-1.0.1.7 §4.2 states them (SJ_decomp
// docs/analysis/rtl.md "DOS and BIOS wrappers"; src/sf3/OVL16.c, the requester, their one caller).
//
// Each case calls setup(<case>), which rebuilds SCRATCH/<case>: an empty installation (game), a
// save folder and a current game, handed to content_set_installation and files_set_places. No case
// reads the sandbox, the registry or the GOG folder, and nothing is created outside
// SJPORT_TEST_SCRATCH (TA-1.0.1.2 AD-11). A fixture save is the host file <NAME>_save.sav.
//
// find_list walks one search to its end and joins its entries as "NAME:10 NAME:20 ..." (attrib in
// hex), or gives "-1" when files_findfirst finds nothing. It fills the FilesFind with ABh first and
// checks that every call finding nothing leaves it byte for byte as it was, that the walk ends
// within 64 entries and that a second files_findnext after the last is -1 too; a broken rule gives
// a "BROKEN: ..." text, which no expected list matches. reset_frees runs only with msvc-debug's CRT
// debug heap, device_folders only on Windows; both skip elsewhere. main refuses to run without
// SDL's dummy video driver, which keeps an unexpected fatal's box on stderr.

// remove and getenv are the C library's; MSVC's CRT asks for its _s forms, which are not portable C
// (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/content/content.h"
#include "engine/files/files.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// reset_frees: the UCRT's debug heap in msvc-debug (/MDd defines _DEBUG), as files.layer's.
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#define FIND_CRTDBG 1
#else
#define FIND_CRTDBG 0
#endif

// device_folders: the CRT's wide folder calls, which take \\?\ paths (CP_186 R-1).
#ifdef _WIN32
#include <direct.h>
#include <wchar.h>
#endif

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

#define SCRATCH SJPORT_TEST_SCRATCH

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_MAX_LEN 1024

// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

// ------------------------------------------------------------------------------------- fixture

typedef struct Fixture {
    char root[PATH_MAX_LEN];
    char game[PATH_MAX_LEN];
    char save[PATH_MAX_LEN];
    char current[PATH_MAX_LEN];
} Fixture;

static Fixture fx;

static void join(char out[PATH_MAX_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_MAX_LEN, "%s/%s", dir, rel);
}

// dir/rel written whole with a few bytes; the folder must exist.
static bool put(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return host_save_file(path, "data", 4);
}

// dir/<name>_save.sav, a save as the save folder holds it.
static bool save_at(const char *dir, const char *name)
{
    char rel[PATH_MAX_LEN];
    snprintf(rel, sizeof rel, "%s_save.sav", name);
    return put(dir, rel);
}

static bool folder_at(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return host_make_dirs(path);
}

static bool remove_at(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return remove(path) == 0;
}

// The case's folders, rebuilt from nothing, and the places set.
static bool setup(const char *name)
{
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, name);
    join(fx.game, fx.root, "game");
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.game) || !host_make_dirs(fx.save) ||
        !host_make_dirs(fx.current) || !content_set_installation(fx.game)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    return true;
}

// FF-1's save folder: the saves S1, S2, CON and COM5 and the folder X.GSF.
static bool setup_ff1(const char *name)
{
    return setup(name) && save_at(fx.save, "S1") && save_at(fx.save, "S2") &&
           save_at(fx.save, "CON") && save_at(fx.save, "COM5") && folder_at(fx.save, "X.GSF");
}

#define FF1_GSF "COM5.GSF:20 CON.GSF:20 S1.GSF:20 S2.GSF:20"
#define FF1_ALL ".:10 ..:10 COM5.GSF:20 CON.GSF:20 S1.GSF:20 S2.GSF:20 X.GSF:10"

// ------------------------------------------------------------------------------------ the walk

#define LIST_MAX 64

static char list_out[4096];

// One search walked to its end (see the header comment).
static const char *find_list(const char *pattern, int attrib)
{
    FilesFind ff;
    FilesFind before;
    memset(&ff, 0xAB, sizeof ff);
    memcpy(&before, &ff, sizeof ff);
    list_out[0] = '\0';
    if (files_findfirst(pattern, &ff, (int16_t)attrib) != 0) {
        return memcmp(&ff, &before, sizeof ff) == 0 ? "-1" : "BROKEN: a -1 changed the FilesFind";
    }
    int16_t rc = 0;
    for (int n = 0; rc == 0; n++) {
        if (n == LIST_MAX) {
            return "BROKEN: the search does not end";
        }
        size_t len = strlen(list_out);
        snprintf(list_out + len, sizeof list_out - len, "%s%.13s:%02X", n > 0 ? " " : "",
                 ff.ff_name, (unsigned)ff.ff_attrib);
        memcpy(&before, &ff, sizeof ff);
        rc = files_findnext(&ff);
    }
    if (rc != -1 || memcmp(&ff, &before, sizeof ff) != 0) {
        return "BROKEN: the last findnext changed the FilesFind";
    }
    if (files_findnext(&ff) != -1 || memcmp(&ff, &before, sizeof ff) != 0) {
        return "BROKEN: a second findnext past the end";
    }
    return list_out;
}

// A FilesFind filled with ABh, as every row that finds nothing starts.
static void fill_ab(FilesFind *ff) { memset(ff, 0xAB, sizeof *ff); }

static bool same(const FilesFind *a, const FilesFind *b) { return memcmp(a, b, sizeof *a) == 0; }

// ------------------------------------------------------------------------------- the entries

// FF-1: a save folder's saves, the device's name CON among them (GD-1.0.1 PD-70), as NAME.GSF in
// strcmp order; *.gsf with attrib 0 finds no folder.
UTEST(find, saves)
{
    ASSERT_TRUE(setup_ff1("saves"));
    EXPECT_STREQ(FF1_GSF, find_list("*.gsf", 0));
}

// FF-2: with 10h, the dots and the folder too.
UTEST(find, all_entries)
{
    ASSERT_TRUE(setup_ff1("all_entries"));
    EXPECT_STREQ(FF1_ALL, find_list("C:\\SPELLJAM\\*.*", 0x10));
}

// FF-3: the entries' rule at its boundaries (host names 17/18, the suffix 9/10, folder names 12/13,
// bases 8/9) and what is never an entry.
UTEST(find, entry_rule)
{
    ASSERT_TRUE(setup("entry_rule"));
    const char *const files[] = {"X.GSF",        "S1_save.bak",        "DEFAULT.NAM",
                                 "NOTES.TXT",    "_save.sav",          "LONGNAME1_save.sav",
                                 "A.B_save.sav", "ABCDEFGHI_save.sav", "S 1_save.sav",
                                 "A_save.sav",   "ABCDEFGH_save.sav",  "s2_SAVE.SAV"};
    const char *const folders[] = {"LONGFOLDER",    "A B",          "A.B.C",
                                   "ABCDEFGHI.JKL", "ABCDEFGH.IJK", "lower"};
    for (size_t i = 0; i < sizeof files / sizeof files[0]; i++) {
        ASSERT_TRUE(put(fx.save, files[i]));
    }
    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++) {
        ASSERT_TRUE(folder_at(fx.save, folders[i]));
    }
    EXPECT_STREQ(".:10 ..:10 A.GSF:20 ABCDEFGH.GSF:20 ABCDEFGH.IJK:10 LOWER:10 S2.GSF:20",
                 find_list("*.*", 0x10));
}

// FF-4: strcmp order whatever the host's (GD-1.0.1 PD-10), a folder before a save of the same name.
UTEST(find, order)
{
    ASSERT_TRUE(setup("order"));
    ASSERT_TRUE(folder_at(fx.save, "_F") && folder_at(fx.save, "0D") && folder_at(fx.save, "!A") &&
                folder_at(fx.save, "S1.GSF"));
    ASSERT_TRUE(save_at(fx.save, "~Z") && save_at(fx.save, "S1A") && save_at(fx.save, "S12") &&
                save_at(fx.save, "S1"));
    EXPECT_STREQ("!A:10 .:10 ..:10 0D:10 S1.GSF:10 S1.GSF:20 S12.GSF:20 S1A.GSF:20 _F:10 ~Z.GSF:20",
                 find_list("*.*", 0x10));
}

// FF-5: a folder of the save folder under each spelling of its directory.
UTEST(find, sub_folder)
{
    ASSERT_TRUE(setup("sub_folder"));
    char sub[PATH_MAX_LEN];
    join(sub, fx.save, "SUB");
    ASSERT_TRUE(folder_at(sub, "INNER") && save_at(sub, "T1") && save_at(sub, "T2"));
    EXPECT_STREQ(".:10 ..:10 INNER:10 T1.GSF:20 T2.GSF:20",
                 find_list("C:\\SPELLJAM\\SUB\\*.*", 0x10));
    EXPECT_STREQ("T1.GSF:20 T2.GSF:20", find_list("SUB\\*.GSF", 0));
    EXPECT_STREQ("T1.GSF:20 T2.GSF:20", find_list("C:SUB\\*.gsf", 0));
    EXPECT_STREQ("T1.GSF:20 T2.GSF:20", find_list("c:/spelljam/sub/*.gsf", 0));
}

// FF-6: an entry's place must resolve: rel 79 is listed, 80 is not.
UTEST(find, deep_rel)
{
    ASSERT_TRUE(setup("deep_rel"));
    char rel[128] = "";
    char host[PATH_MAX_LEN];
    snprintf(host, sizeof host, "%s", fx.save);
    for (int i = 0; i < 8; i++) {
        char part[9];
        memset(part, 'A' + i, 8);
        part[8] = '\0';
        size_t len = strlen(rel);
        snprintf(rel + len, sizeof rel - len, "%s%s", i > 0 ? "\\" : "", part);
        len = strlen(host);
        snprintf(host + len, sizeof host - len, "/%s", part);
    }
    ASSERT_EQ(N(71), N(strlen(rel)));
    ASSERT_TRUE(host_make_dirs(host));
    ASSERT_TRUE(folder_at(host, "ABCDEFG") && folder_at(host, "ABCDEFGH"));
    ASSERT_TRUE(save_at(host, "ABC") && save_at(host, "ABCD"));
    char pattern[256];
    snprintf(pattern, sizeof pattern, "C:\\SPELLJAM\\%s\\*.*", rel);
    EXPECT_STREQ(".:10 ..:10 ABC.GSF:20 ABCDEFG:10", find_list(pattern, 0x10));
}

// FF-7: the root C:\ holds SPELLJAM alone, a directory, with no dots (GD-1.0.1 RL-15).
UTEST(find, root)
{
    ASSERT_TRUE(setup_ff1("root"));
    EXPECT_STREQ("SPELLJAM:10", find_list("C:\\*.*", 0x10));
    EXPECT_STREQ("SPELLJAM:10", find_list("\\*.*", 0x10));
    EXPECT_STREQ("SPELLJAM:10", find_list("C:\\SPELLJAM", 0x10));
    EXPECT_STREQ("SPELLJAM:10", find_list("C:\\SPELLJAM\\..\\*.*", 0x10));
    EXPECT_STREQ("-1", find_list("C:\\*.*", 0));
    EXPECT_STREQ("-1", find_list("C:\\*.gsf", 0));
    EXPECT_STREQ("-1", find_list("C:\\*.gsf", 0x10));
    EXPECT_STREQ("-1", find_list("C:\\SPELLJAM", 0));
}

// FF-8: the current directory is C:\SPELLJAM, with or without the drive.
UTEST(find, current_directory)
{
    ASSERT_TRUE(setup_ff1("current_directory"));
    EXPECT_STREQ(FF1_GSF, find_list("*.gsf", 0));
    EXPECT_STREQ(FF1_GSF, find_list("C:*.gsf", 0));
}

// FF-9: other drives, other root folders, missing folders, files and devices as folders, bad
// names, an empty name pattern: nothing. A save named CON is found by its own name.
UTEST(find, nothing)
{
    ASSERT_TRUE(setup_ff1("nothing"));
    ASSERT_TRUE(put(fx.save, "DEFAULT.NAM"));
    const char *const patterns[] = {
        "A:\\*.*",
        "B:*.*",
        "D:\\*.*",
        "C:\\OTHER\\*.*",
        "C:\\OTHER\\SUB\\*.*",
        "C:\\SPELLJAM\\NOPE\\*.*",
        "C:\\SPELLJAM\\S1.GSF\\*.*",
        "C:\\SPELLJAM\\DEFAULT.NAM\\*.*",
        "C:\\SPELLJAM\\CON.GSF\\*.*",
        "C:\\SPELLJAM\\CON\\*.*",
        "C:\\SPELLJAM\\A*B\\*.*",
        "C:\\SPELLJAM\\",
    };
    for (size_t i = 0; i < sizeof patterns / sizeof patterns[0]; i++) {
        EXPECT_STREQ("-1", find_list(patterns[i], 0x10));
    }
    EXPECT_STREQ("CON.GSF:20", find_list("C:\\SPELLJAM\\CON.GSF", 0));
}

// The hand-off store's named entries, exported into a fresh folder and counted; -1 when the export
// or its listing fails.
static bool count_name(const char *name, HostPathKind kind, void *ctx)
{
    (void)name;
    (void)kind;
    (*(int *)ctx)++;
    return true;
}

static int handoff_count(const char *folder)
{
    int count = 0;
    if (!files_handoff_export(folder) || !host_list_folder(folder, count_name, &count)) {
        return -1;
    }
    return count;
}

// FF-10: a listing shows the save folder alone: never the current game, the installation or the
// hand-off store (TA-1.0.1.7 §12 seam 5; REQ-1.0.1 NFR-3, NFR-4).
UTEST(find, other_stores)
{
    ASSERT_TRUE(setup("other_stores"));
    char handoff[PATH_MAX_LEN];
    join(handoff, fx.root, "handoff_before");
    ASSERT_EQ(N(0), N(handoff_count(handoff)));
    ASSERT_TRUE(put(fx.current, "DEFAULT.PTY") && save_at(fx.current, "C9") &&
                folder_at(fx.current, "CUR9"));
    ASSERT_TRUE(save_at(fx.game, "S9") && folder_at(fx.game, "ART"));
    ASSERT_TRUE(content_set_installation(fx.game));
    FILEOBJ *temp = file_open("TEMP.GSF", "w");
    FILEOBJ *board = file_open("BOARD.CRW", "w");
    ASSERT_TRUE(temp != NULL && board != NULL);
    file_close(temp);
    file_close(board);
    ASSERT_TRUE(save_at(fx.save, "S1"));
    EXPECT_STREQ(".:10 ..:10 S1.GSF:20", find_list("*.*", 0x10));
    EXPECT_STREQ("S1.GSF:20", find_list("*.gsf", 0));
    const char *const none[] = {"TEMP.*", "DEFAULT.*", "BOARD.*", "C9.*", "S9.*"};
    for (size_t i = 0; i < sizeof none / sizeof none[0]; i++) {
        EXPECT_STREQ("-1", find_list(none[i], 0x10));
    }
    EXPECT_STREQ("-1", find_list("CUR9", 0x10));
    EXPECT_EQ(N(0), N(files_unlink("TEMP.GSF")));
    EXPECT_EQ(N(0), N(files_unlink("BOARD.CRW")));
    join(handoff, fx.root, "handoff_after");
    EXPECT_EQ(N(0), N(handoff_count(handoff)));
}

// FF-11: with the places unset the save folder finds nothing, the root still SPELLJAM.
UTEST(find, places_unset)
{
    ASSERT_TRUE(setup_ff1("places_unset"));
    files_set_places(NULL);
    EXPECT_STREQ("-1", find_list("C:\\SPELLJAM\\*.*", 0x10));
    EXPECT_STREQ("SPELLJAM:10", find_list("C:\\*.*", 0x10));
}

// FF-12: more entries than the array's first size, made in descending order, found ascending.
UTEST(find, many)
{
    ASSERT_TRUE(setup("many"));
    for (int i = 39; i >= 0; i--) {
        char name[8];
        snprintf(name, sizeof name, "S%02d", i);
        ASSERT_TRUE(save_at(fx.save, name));
    }
    char expected[1024] = "";
    for (int i = 0; i < 40; i++) {
        size_t len = strlen(expected);
        snprintf(expected + len, sizeof expected - len, "%sS%02d.GSF:20", i > 0 ? " " : "", i);
    }
    ASSERT_EQ(N(40 * 11 - 1), N(strlen(expected)));
    EXPECT_STREQ(expected, find_list("*.gsf", 0));
}

// ----------------------------------------------------------------------------------- matching

// FM-1 to FM-3's save folder.
static bool setup_match(const char *name)
{
    return setup(name) && save_at(fx.save, "S") && save_at(fx.save, "S1") &&
           save_at(fx.save, "S12") && save_at(fx.save, "ABCDEFGH") && folder_at(fx.save, "SUB") &&
           folder_at(fx.save, "X.ABC");
}

// FM-1: '?' any one character or none at a part's end, '*' the rest of its part, case ignored,
// name and extension apart.
UTEST(find, match_wildcards)
{
    ASSERT_TRUE(setup_match("match_wildcards"));
    EXPECT_STREQ("S.GSF:20 S1.GSF:20", find_list("S?.GSF", 0));
    EXPECT_STREQ("S.GSF:20 S1.GSF:20 S12.GSF:20", find_list("S??.GSF", 0));
    EXPECT_STREQ("S.GSF:20 S1.GSF:20 S12.GSF:20", find_list("S*.GSF", 0));
    EXPECT_STREQ("-1", find_list("T*.GSF", 0));
    EXPECT_STREQ("S1.GSF:20", find_list("S1.GSF", 0));
    EXPECT_STREQ("S1.GSF:20", find_list("s1.gsf", 0));
    EXPECT_STREQ("-1", find_list("S1", 0));
    EXPECT_STREQ("-1", find_list(".GSF", 0));
}

#define FM_ALL_SAVES "ABCDEFGH.GSF:20 S.GSF:20 S1.GSF:20 S12.GSF:20"

// FM-2: the widths 8 and 3, characters past them ignored, characters after '*' ignored.
UTEST(find, match_widths)
{
    ASSERT_TRUE(setup_match("match_widths"));
    EXPECT_STREQ("ABCDEFGH.GSF:20", find_list("ABCDEFGH.GSF", 0));
    EXPECT_STREQ("ABCDEFGH.GSF:20", find_list("ABCDEFGHZ.GSF", 0));
    EXPECT_STREQ("-1", find_list("ABCDEFG.GSF", 0));
    EXPECT_STREQ("ABCDEFGH.GSF:20", find_list("ABCDEFG?.GSF", 0));
    EXPECT_STREQ("ABCDEFGH.GSF:20", find_list("A*Z.GSF", 0));
    EXPECT_STREQ("-1", find_list("*.GS", 0));
    EXPECT_STREQ(FM_ALL_SAVES, find_list("*.GS?", 0));
    EXPECT_STREQ(FM_ALL_SAVES, find_list("*.GSFX", 0));
}

// FM-3: directories, the dots matched as names.
UTEST(find, match_directories)
{
    ASSERT_TRUE(setup_match("match_directories"));
    EXPECT_STREQ(".:10 ..:10 SUB:10", find_list("*", 0x10));
    EXPECT_STREQ(".:10 ..:10 SUB:10", find_list("*.", 0x10));
    EXPECT_STREQ(".:10", find_list("?", 0x10));
    EXPECT_STREQ(".:10 ..:10", find_list("??", 0x10));
    EXPECT_STREQ("-1", find_list("X.AB", 0x10));
    EXPECT_STREQ("X.ABC:10", find_list("X.ABC", 0x10));
    EXPECT_STREQ("X.ABC:10", find_list("X.ABCD", 0x10));
}

// FA-1: a directory needs bit 10h of attrib; files are found with any attrib.
UTEST(find, attrib)
{
    ASSERT_TRUE(setup_ff1("attrib"));
    EXPECT_STREQ(FF1_GSF, find_list("*.*", 0));
    EXPECT_STREQ(FF1_GSF, find_list("*.*", 0x0F));
    EXPECT_STREQ(FF1_GSF, find_list("*.*", 0x20));
    EXPECT_STREQ(FF1_ALL, find_list("*.*", 0x10));
    EXPECT_STREQ(FF1_ALL, find_list("*.*", 0x30));
    EXPECT_STREQ(FF1_ALL, find_list("*.*", -1));
}

// ---------------------------------------------------------------------------------- the search

// ST-1: one search at a time (TA-1.0.1.7 AD-3): a new search ends the one before.
UTEST(find, one_search)
{
    ASSERT_TRUE(setup_ff1("one_search"));
    FilesFind ff1;
    FilesFind ff2;
    FilesFind copy;
    fill_ab(&ff1);
    fill_ab(&ff2);
    ASSERT_EQ(N(0), N(files_findfirst("*.*", &ff1, 0x10)));
    ASSERT_STREQ(".", ff1.ff_name);
    ASSERT_EQ(N(0), N(files_findfirst("*.gsf", &ff2, 0)));
    ASSERT_STREQ("COM5.GSF", ff2.ff_name);
    memcpy(&copy, &ff1, sizeof copy);
    EXPECT_EQ(N(-1), N(files_findnext(&ff1)));
    EXPECT_TRUE(same(&ff1, &copy));
    EXPECT_EQ(N(0), N(files_findnext(&ff2)));
    EXPECT_STREQ("CON.GSF", ff2.ff_name);
    EXPECT_EQ(N(0x20), N(ff2.ff_attrib));
}

// ST-2: a search that finds nothing ends the live one too, and leaves its FilesFind as it was.
UTEST(find, empty_search_ends)
{
    ASSERT_TRUE(setup_ff1("empty_search_ends"));
    FilesFind ff1;
    FilesFind ff2;
    FilesFind copy;
    fill_ab(&ff1);
    fill_ab(&ff2);
    ASSERT_EQ(N(0), N(files_findfirst("*.*", &ff1, 0x10)));
    memcpy(&copy, &ff2, sizeof copy);
    EXPECT_EQ(N(-1), N(files_findfirst("NOPE.*", &ff2, 0)));
    EXPECT_TRUE(same(&ff2, &copy));
    memcpy(&copy, &ff1, sizeof copy);
    EXPECT_EQ(N(-1), N(files_findnext(&ff1)));
    EXPECT_TRUE(same(&ff1, &copy));
}

// ST-3: files_reset ends the search; a FilesFind of a search before it never matches a later
// search (GD-1.0.1 RL-4).
UTEST(find, reset_ends)
{
    ASSERT_TRUE(setup_ff1("reset_ends"));
    FilesFind ff;
    FilesFind copy;
    fill_ab(&ff);
    ASSERT_EQ(N(0), N(files_findfirst("*.gsf", &ff, 0)));
    files_reset();
    memcpy(&copy, &ff, sizeof copy);
    EXPECT_EQ(N(-1), N(files_findnext(&ff)));
    EXPECT_TRUE(same(&ff, &copy));

    FilesFind ff_old;
    FilesFind ff_new;
    fill_ab(&ff_old);
    fill_ab(&ff_new);
    ASSERT_EQ(N(0), N(files_findfirst("*.gsf", &ff_old, 0)));
    files_reset();
    ASSERT_EQ(N(0), N(files_findfirst("*.gsf", &ff_new, 0)));
    memcpy(&copy, &ff_old, sizeof copy);
    EXPECT_EQ(N(-1), N(files_findnext(&ff_old)));
    EXPECT_TRUE(same(&ff_old, &copy));
    EXPECT_EQ(N(0), N(files_findnext(&ff_new)));
    EXPECT_STREQ("CON.GSF", ff_new.ff_name);
}

// ST-4: a zeroed FilesFind names no search, with none live and with one live.
UTEST(find, zeroed)
{
    ASSERT_TRUE(setup_ff1("zeroed"));
    files_reset();
    FilesFind zero;
    FilesFind copy;
    memset(&zero, 0, sizeof zero);
    memcpy(&copy, &zero, sizeof copy);
    EXPECT_EQ(N(-1), N(files_findnext(&zero)));
    EXPECT_TRUE(same(&zero, &copy));
    FilesFind live;
    fill_ab(&live);
    ASSERT_EQ(N(0), N(files_findfirst("*.gsf", &live, 0)));
    EXPECT_EQ(N(-1), N(files_findnext(&zero)));
    EXPECT_TRUE(same(&zero, &copy));
}

// ST-5: a search gives the directory as files_findfirst read it.
UTEST(find, read_once)
{
    ASSERT_TRUE(setup("read_once"));
    ASSERT_TRUE(save_at(fx.save, "A") && save_at(fx.save, "B"));
    FilesFind ff;
    fill_ab(&ff);
    ASSERT_EQ(N(0), N(files_findfirst("*.gsf", &ff, 0)));
    ASSERT_STREQ("A.GSF", ff.ff_name);
    ASSERT_TRUE(save_at(fx.save, "AA"));
    ASSERT_TRUE(remove_at(fx.save, "B_save.sav"));
    EXPECT_EQ(N(0), N(files_findnext(&ff)));
    EXPECT_STREQ("B.GSF", ff.ff_name);
    EXPECT_EQ(N(-1), N(files_findnext(&ff)));
    EXPECT_STREQ("A.GSF:20 AA.GSF:20", find_list("*.gsf", 0));
}

// ST-6: NULL arguments find nothing and leave the live search as it was.
UTEST(find, null_arguments)
{
    ASSERT_TRUE(setup("null_arguments"));
    ASSERT_TRUE(save_at(fx.save, "A") && save_at(fx.save, "B") && save_at(fx.save, "C"));
    FilesFind ff;
    FilesFind x;
    FilesFind copy;
    fill_ab(&ff);
    fill_ab(&x);
    ASSERT_EQ(N(0), N(files_findfirst("*.gsf", &ff, 0)));
    ASSERT_STREQ("A.GSF", ff.ff_name);
    memcpy(&copy, &x, sizeof copy);
    EXPECT_EQ(N(-1), N(files_findfirst(NULL, &x, 0)));
    EXPECT_TRUE(same(&x, &copy));
    EXPECT_EQ(N(-1), N(files_findfirst("*.*", NULL, 0x10)));
    EXPECT_EQ(N(-1), N(files_findnext(NULL)));
    EXPECT_EQ(N(0), N(files_findnext(&ff)));
    EXPECT_STREQ("B.GSF", ff.ff_name);
    EXPECT_EQ(N(0), N(files_findnext(&ff)));
    EXPECT_STREQ("C.GSF", ff.ff_name);
}

// ST-7: past the end stays past the end.
UTEST(find, past_end)
{
    ASSERT_TRUE(setup("past_end"));
    ASSERT_TRUE(save_at(fx.save, "A") && save_at(fx.save, "B"));
    FilesFind ff;
    FilesFind copy;
    fill_ab(&ff);
    ASSERT_EQ(N(0), N(files_findfirst("*.gsf", &ff, 0)));
    ASSERT_EQ(N(0), N(files_findnext(&ff)));
    ASSERT_STREQ("B.GSF", ff.ff_name);
    memcpy(&copy, &ff, sizeof copy);
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(N(-1), N(files_findnext(&ff)));
        EXPECT_TRUE(same(&ff, &copy));
    }
}

// ------------------------------------------------------------------------------------ the drive

// DR-1: C: is the one drive, and setdisk selects nothing (GD-1.0.1 PD-11): the requester's test
// (SJ_decomp src/sf3/OVL16.c filereq_drive_exists) finds C alone.
UTEST(find, drive)
{
    EXPECT_EQ(N(2), N(files_getdisk()));
    const int16_t drives[] = {-1, 0, 1, 2, 3, 25};
    for (size_t i = 0; i < sizeof drives / sizeof drives[0]; i++) {
        EXPECT_EQ(N(3), N(files_setdisk(drives[i])));
        EXPECT_EQ(N(2), N(files_getdisk()));
    }
    char found[8] = "";
    for (char letter = 'A'; letter <= 'D'; letter++) {
        files_getdisk();
        files_setdisk((int16_t)(letter - 'A'));
        if (files_getdisk() == letter - 'A') {
            size_t len = strlen(found);
            found[len] = letter;
            found[len + 1] = '\0';
        }
    }
    EXPECT_STREQ("C", found);
}

// DR-2: the current directory of drive 0 (the default) and 3 (C:) is SPELLJAM.
UTEST(find, current_dir)
{
    const int16_t drives[] = {-1, 0, 1, 2, 3, 4};
    const int16_t results[] = {-1, 0, -1, -1, 0, -1};
    for (size_t i = 0; i < sizeof drives / sizeof drives[0]; i++) {
        char buf[16];
        char ab[16];
        memset(buf, 0xAB, sizeof buf);
        memset(ab, 0xAB, sizeof ab);
        EXPECT_EQ(N(results[i]), N(files_getcurdir(drives[i], buf)));
        if (results[i] == 0) {
            EXPECT_STREQ("SPELLJAM", buf);
            EXPECT_EQ(N(0), N(memcmp(buf + 9, ab + 9, sizeof buf - 9)));
        } else {
            EXPECT_EQ(N(0), N(memcmp(buf, ab, sizeof buf)));
        }
    }
    EXPECT_EQ(N(-1), N(files_getcurdir(0, NULL)));
}

// ------------------------------------------------------------------------------------ the memory

// RF-1 in msvc-debug's CRT debug heap: a search's entries are freed by the next search and by
// files_reset, so no block of the window between two checkpoints is left. A warm-up absorbs the
// one-time allocations of SDL and the C library first.
UTEST(find, reset_frees)
{
#if FIND_CRTDBG
    ASSERT_TRUE(setup_ff1("reset_frees"));
    FilesFind ff;
    fill_ab(&ff);
    for (int pass = 0; pass < 2; pass++) {
        ASSERT_EQ(N(0), N(files_findfirst("*.*", &ff, 0x10)));
        ASSERT_EQ(N(0), N(files_findfirst("*.gsf", &ff, 0)));
        files_reset();
    }
    _CrtMemState before;
    _CrtMemState after;
    _CrtMemState diff;
    _CrtMemCheckpoint(&before);
    int16_t first = files_findfirst("*.*", &ff, 0x10);
    int16_t second = files_findfirst("*.gsf", &ff, 0);
    files_reset();
    _CrtMemCheckpoint(&after);
    int differs = _CrtMemDifference(&diff, &before, &after);
    EXPECT_EQ(N(0), N(first));
    EXPECT_EQ(N(0), N(second));
    EXPECT_EQ(N(0), N(differs));
#else
    UTEST_SKIP("reset_frees needs msvc-debug's CRT debug heap (_DEBUG, crtdbg.h)");
#endif
}

// ------------------------------------------------------------------------------ device folders

#ifdef _WIN32
// path (absolute, '/' or '\') as \\?\<path>\<rel> in out, '\' throughout; false when it does not
// fit or path is not absolute.
static bool extended_path(wchar_t *out, size_t size, const char *path, const char *rel)
{
    char narrow[PATH_MAX_LEN];
    int n = snprintf(narrow, sizeof narrow, "\\\\?\\%s/%s", path, rel);
    if (n < 0 || (size_t)n >= size || (size_t)n >= sizeof narrow || path[0] == '\0' ||
        path[1] != ':') {
        return false;
    }
    for (int i = 0; i <= n; i++) {
        char c = narrow[i] == '/' ? '\\' : narrow[i];
        out[i] = (wchar_t)(unsigned char)c;
    }
    return true;
}
#endif

// DV-1: folders named CON and CON.GSF exist on Windows only through \\?\; a listing never shows
// them (TA-1.0.1.7 §4.2 Device names; CP_186 R-1).
UTEST(find, device_folders)
{
#ifdef _WIN32
    char root[PATH_MAX_LEN];
    char save[PATH_MAX_LEN];
    snprintf(root, sizeof root, "%s/device_folders", SCRATCH);
    join(save, root, "save");
    wchar_t con[PATH_MAX_LEN];
    wchar_t con_gsf[PATH_MAX_LEN];
    ASSERT_TRUE(extended_path(con, PATH_MAX_LEN, save, "CON"));
    ASSERT_TRUE(extended_path(con_gsf, PATH_MAX_LEN, save, "CON.GSF"));
    (void)_wrmdir(con); // a crashed run's leftovers, which host_remove_tree may not reach
    (void)_wrmdir(con_gsf);
    ASSERT_TRUE(setup("device_folders"));
    ASSERT_TRUE(folder_at(fx.save, "OK"));
    ASSERT_EQ(N(0), N(_wmkdir(con)));
    ASSERT_EQ(N(0), N(_wmkdir(con_gsf)));
    EXPECT_STREQ(".:10 ..:10 OK:10", find_list("*.*", 0x10));
    EXPECT_EQ(N(0), N(_wrmdir(con)));
    EXPECT_EQ(N(0), N(_wrmdir(con_gsf)));
#else
    UTEST_SKIP("device_folders needs Windows' \\\\?\\ paths");
#endif
}

UTEST_STATE();

// A real box waits for OK: an unexpected fatal needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_files_find: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
