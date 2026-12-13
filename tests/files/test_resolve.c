// [DR-1.0.1 #56] files.resolve (TA-1.0.1.2 §4.4.1, §8, §11 (Q-2, U Q-5's answer), AD-8; TA-1.0.1
// §4.3; GD-1.0.1 PD-9, PD-10, PD-11, PD-60, AC-14, AC-26, RL-15; coding plan CP_56 §4, D-8 to
// D-12): engine/files' resolution of the game's names into stores, suite resolve. Lexical only:
// no disk, no scratch folder; the folders handed to files_set_places are never touched. Each case
// sets the places itself. The tables are checked non-empty before their rows. [DR-1.0.1 #184]
// TA-1.0.1.7 §4.2: the saves' names (CP_184 §4).
#include "engine/content/content.h"
#include "engine/files/files.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// ------------------------------------------------------------------------------------- helpers

// One expected resolution: the error, and on FILES_OK the store and rel.
typedef struct Case {
    const char *name;
    FilesError err;
    FilesStore store;
    const char *rel;
} Case;

#define OK_AT(name, store, rel) {name, FILES_OK, store, rel}
#define FAILS(name, err) {name, err, FILES_ROOT, NULL}

// Both places set, to strings files_resolve never touches.
static void set_both(void)
{
    FilesPlaces places = {"C:/unused/save", "C:/unused/current"};
    files_set_places(&places);
}

// name with bytes outside 20h-7Eh as \xNN, for the failure lines.
static const char *shown(const char *name)
{
    static char out[512];
    size_t k = 0;
    if (name == NULL) {
        return "(NULL)";
    }
    for (const unsigned char *p = (const unsigned char *)name; *p != '\0' && k + 5 < sizeof out;
         p++) {
        if (*p >= 0x20 && *p < 0x7F) {
            out[k++] = (char)*p;
        } else {
            k += (size_t)snprintf(out + k, sizeof out - k, "\\x%02X", *p);
        }
    }
    out[k] = '\0';
    return out;
}

// files_resolve(name) gives err, and on FILES_OK store and rel; on a failure *out stays exactly
// as it was. A mismatch prints a line naming what came instead.
static bool resolves(const char *name, FilesError err, FilesStore store, const char *rel)
{
    FilesPlace out;
    memset(&out, 0x5A, sizeof out);
    out.rel[sizeof out.rel - 1] = '\0';
    FilesPlace before = out;
    FilesError got = files_resolve(name, &out);
    bool ok = got == err;
    if (ok && err == FILES_OK) {
        ok = out.store == store && strcmp(out.rel, rel) == 0;
    } else if (ok) {
        ok = memcmp(&out, &before, sizeof out) == 0;
    }
    if (!ok) {
        printf("   \"%s\": got %d", shown(name), (int)got);
        if (got == FILES_OK) {
            printf(" store %d rel \"%s\"", (int)out.store, out.rel);
        }
        printf(", want %d", (int)err);
        if (err == FILES_OK) {
            printf(" store %d rel \"%s\"", (int)store, rel);
        }
        printf("\n");
    }
    return ok;
}

// The rows of a table that do not resolve as given.
static size_t mismatches(const Case *cases, size_t count)
{
    size_t bad = 0;
    for (size_t i = 0; i < count; i++) {
        if (!resolves(cases[i].name, cases[i].err, cases[i].store, cases[i].rel)) {
            bad++;
        }
    }
    return bad;
}

#define CHECK_TABLE(table)                                                                         \
    do {                                                                                           \
        size_t rows_ = sizeof(table) / sizeof((table)[0]);                                         \
        ASSERT_GT(rows_, (size_t)0);                                                               \
        EXPECT_EQ((size_t)0, mismatches(table, rows_));                                            \
    } while (0)

// The test's own reading of a shop's stock file name: STR, DRY or WRH, digits, ".INV".
static bool stock_name(const char *name)
{
    if (strncmp(name, "STR", 3) != 0 && strncmp(name, "DRY", 3) != 0 &&
        strncmp(name, "WRH", 3) != 0) {
        return false;
    }
    size_t digits = 0;
    while (name[3 + digits] >= '0' && name[3 + digits] <= '9') {
        digits++;
    }
    return digits > 0 && strcmp(name + 3 + digits, ".INV") == 0;
}

// ------------------------------------------------------------------------------- suite resolve

// D-12, D-8 step 7: a disk store's place before its folder is set is FILES_PATH_NOT_FOUND.
UTEST(resolve, places)
{
    files_set_places(NULL);
    static const Case unset[] = {
        FAILS("S1.GSF", FILES_PATH_NOT_FOUND),
        FAILS("DEFAULT.PTY", FILES_PATH_NOT_FOUND),
        FAILS("C:\\SPELLJAM", FILES_PATH_NOT_FOUND),
        FAILS("STR6.INV", FILES_PATH_NOT_FOUND),
        OK_AT("ITEMS.ITM", FILES_INSTALLATION, "ITEMS.ITM"),
        OK_AT("TEMP.GSF", FILES_HANDOFF, "TEMP.GSF"),
        OK_AT("C:\\", FILES_ROOT, ""),
    };
    CHECK_TABLE(unset);

    static const Case set[] = {
        OK_AT("S1.GSF", FILES_SAVE, "S1.GSF"),
        OK_AT("DEFAULT.PTY", FILES_CURRENT, "DEFAULT.PTY"),
        OK_AT("C:\\SPELLJAM", FILES_SAVE, ""),
        OK_AT("STR6.INV", FILES_CURRENT, "STR6.INV"),
        OK_AT("ITEMS.ITM", FILES_INSTALLATION, "ITEMS.ITM"),
        OK_AT("TEMP.GSF", FILES_HANDOFF, "TEMP.GSF"),
        OK_AT("C:\\", FILES_ROOT, ""),
    };
    set_both();
    CHECK_TABLE(set);

    // A NULL member, then "", unsets only that store.
    FilesPlaces no_save = {NULL, "C:/unused/current"};
    files_set_places(&no_save);
    EXPECT_TRUE(resolves("S1.GSF", FILES_PATH_NOT_FOUND, FILES_ROOT, NULL));
    EXPECT_TRUE(resolves("DEFAULT.PTY", FILES_OK, FILES_CURRENT, "DEFAULT.PTY"));
    FilesPlaces no_current = {"C:/unused/save", ""};
    files_set_places(&no_current);
    EXPECT_TRUE(resolves("S1.GSF", FILES_OK, FILES_SAVE, "S1.GSF"));
    EXPECT_TRUE(resolves("DEFAULT.PTY", FILES_PATH_NOT_FOUND, FILES_ROOT, NULL));

    // Set from heap buffers freed at once: files keeps its own copies, which the next call frees
    // (ASan: no use and no second free of the caller's buffers).
    char *save = malloc(32);
    char *current = malloc(32);
    bool allocated = save != NULL && current != NULL;
    if (allocated) {
        snprintf(save, 32, "%s", "C:/heap/save");
        snprintf(current, 32, "%s", "C:/heap/current");
        FilesPlaces heap = {save, current};
        files_set_places(&heap);
    }
    free(save);
    free(current);
    ASSERT_TRUE(allocated);
    CHECK_TABLE(set);
    set_both();
    CHECK_TABLE(set);
    files_set_places(NULL);
}

// U§4.3 rule 1 inside C:\SPELLJAM (GD:PD-9, AC-14).
UTEST(resolve, rule1_save)
{
    set_both();
    static const Case cases[] = {
        OK_AT("C:\\SPELLJAM\\S3", FILES_SAVE, "S3"),
        OK_AT("C:\\SPELLJAM\\SUB\\S3", FILES_SAVE, "SUB\\S3"),
        OK_AT("SUB\\S3", FILES_SAVE, "SUB\\S3"),
        OK_AT("sub\\S3", FILES_SAVE, "SUB\\S3"),
        OK_AT("toril_fn", FILES_SAVE, "TORIL_FN"),
        OK_AT("C:", FILES_SAVE, ""),
        OK_AT("C:.", FILES_SAVE, ""),
        OK_AT("C:FOO.GSF", FILES_SAVE, "FOO.GSF"),
        OK_AT("C:SUB\\S1", FILES_SAVE, "SUB\\S1"),
        OK_AT("\\SPELLJAM\\S1.GSF", FILES_SAVE, "S1.GSF"),
        // Rule 1 before rules 2 and 3 (GD:PD-7: a player's save named TEMP).
        OK_AT("C:\\SPELLJAM\\DEFAULT.PTY", FILES_SAVE, "DEFAULT.PTY"),
        OK_AT("C:\\SPELLJAM\\TEMP.GSF", FILES_SAVE, "TEMP.GSF"),
    };
    CHECK_TABLE(cases);
}

// U§4.3 rule 1 at C:\ (GD:PD-10, RL-15): a root holding only SPELLJAM.
UTEST(resolve, rule1_root)
{
    set_both();
    static const Case cases[] = {
        OK_AT("C:\\", FILES_ROOT, ""),
        OK_AT("\\", FILES_ROOT, ""),
        OK_AT("C:\\X.GSF", FILES_ROOT, "X.GSF"),
        OK_AT("\\S1.GSF", FILES_ROOT, "S1.GSF"),
        OK_AT("C:\\SPELLJAM.GSF", FILES_ROOT, "SPELLJAM.GSF"),
        FAILS("C:\\X\\Y", FILES_PATH_NOT_FOUND),
        FAILS("C:\\X\\Y\\Z", FILES_PATH_NOT_FOUND),
        FAILS("\\X\\S1", FILES_PATH_NOT_FOUND),
    };
    CHECK_TABLE(cases);
}

// D-10: "." and ".." step as on DOS, lexically.
UTEST(resolve, dots)
{
    set_both();
    static const Case cases[] = {
        OK_AT("..", FILES_ROOT, ""),
        OK_AT("C:..", FILES_ROOT, ""),
        OK_AT("..\\X.GSF", FILES_ROOT, "X.GSF"),
        OK_AT("..\\SPELLJAM\\S1", FILES_SAVE, "S1"),
        OK_AT("C:\\X\\..\\SPELLJAM\\S1", FILES_SAVE, "S1"),
        OK_AT(".\\S1.GSF", FILES_SAVE, "S1.GSF"),
        OK_AT("SUB\\.\\S1", FILES_SAVE, "SUB\\S1"),
        OK_AT(".", FILES_SAVE, ""),
        OK_AT("C:\\SPELLJAM\\..", FILES_ROOT, ""),
        OK_AT("C:\\SPELLJAM\\.", FILES_SAVE, ""),
        FAILS("C:\\..", FILES_PATH_NOT_FOUND),
        FAILS("..\\..", FILES_PATH_NOT_FOUND),
        FAILS("SUB\\..\\..\\..", FILES_PATH_NOT_FOUND),
    };
    CHECK_TABLE(cases);
}

// GD:PD-11, AC-26: only C: exists, and a drive is checked before anything else.
UTEST(resolve, drives)
{
    set_both();
    static const Case cases[] = {
        FAILS("A:", FILES_INVALID_DRIVE),
        FAILS("B:\\S1.GSF", FILES_INVALID_DRIVE),
        FAILS("D:S1", FILES_INVALID_DRIVE),
        FAILS("e:\\x", FILES_INVALID_DRIVE),
        FAILS("Z:", FILES_INVALID_DRIVE),
        FAILS("A:\\BAD+", FILES_INVALID_DRIVE),
        OK_AT("c:\\spelljam\\s1.gsf", FILES_SAVE, "S1.GSF"),
    };
    CHECK_TABLE(cases);
}

// D-8 step 2, D-10: '/' as '\'; an empty component.
UTEST(resolve, separators)
{
    set_both();
    static const Case cases[] = {
        OK_AT("C:/SPELLJAM/S1.GSF", FILES_SAVE, "S1.GSF"),
        OK_AT("SUB/S1", FILES_SAVE, "SUB\\S1"),
        OK_AT("C:\\SPELLJAM/SUB\\S1", FILES_SAVE, "SUB\\S1"),
        FAILS("C:\\SPELLJAM\\\\S1", FILES_PATH_NOT_FOUND),
        FAILS("SUB\\\\S1", FILES_PATH_NOT_FOUND),
        FAILS("C:\\\\", FILES_PATH_NOT_FOUND),
        FAILS("\\\\SERVER\\SHARE", FILES_PATH_NOT_FOUND),
        FAILS("C:\\SPELLJAM\\", FILES_NOT_FOUND),
        FAILS("SUB\\", FILES_NOT_FOUND),
    };
    CHECK_TABLE(cases);
}

// U§4.3 rule 2, GD:PD-60, U Q-5: the current game, never the installation.
UTEST(resolve, rule2)
{
    set_both();
    static const char *const listed[] = {
        "DEFAULT.PTY", "DEFAULT.CRW", "DEFAULT.PIM", "CREW.PIM",   "DEFAULT.CRG", "OP.CRG",
        "OPCREW.CRW",  "TEMP.CRW",    "PORT10.ROL",  "PORT20.ROL", "PORT21.ROL",  "PORT30.ROL",
        "PORT60.ROL",  "PORT70.ROL",  "CAPLOG.LOG",  "PREFS.DAT",
    };
    size_t count = sizeof listed / sizeof listed[0];
    ASSERT_EQ((size_t)16, count);
    for (size_t i = 0; i < count; i++) {
        EXPECT_TRUE(resolves(listed[i], FILES_OK, FILES_CURRENT, listed[i]));
    }
    static const Case cases[] = {
        OK_AT("DEFAULT.GSF", FILES_CURRENT, "DEFAULT.GSF"),
        OK_AT("DEFAULT.SFI", FILES_CURRENT, "DEFAULT.SFI"),
        OK_AT("DEFAULT.XYZ", FILES_CURRENT, "DEFAULT.XYZ"),
        OK_AT("default.gsf", FILES_CURRENT, "DEFAULT.GSF"),
        OK_AT("DEFAULT", FILES_CURRENT, "DEFAULT"),
        OK_AT("DEFAULT.", FILES_CURRENT, "DEFAULT"),
        OK_AT("STR6.INV", FILES_CURRENT, "STR6.INV"),
        OK_AT("str6.inv", FILES_CURRENT, "STR6.INV"),
        OK_AT("ART\\STR6.INV", FILES_CURRENT, "STR6.INV"),
        OK_AT("art/str6.inv", FILES_CURRENT, "STR6.INV"),
        OK_AT("DRY1.INV", FILES_CURRENT, "DRY1.INV"),
        OK_AT("DRY2.INV", FILES_CURRENT, "DRY2.INV"),
        OK_AT("WRH1.INV", FILES_CURRENT, "WRH1.INV"),
        OK_AT("STR10.INV", FILES_CURRENT, "STR10.INV"),
        OK_AT("STR99999.INV", FILES_CURRENT, "STR99999.INV"),
        OK_AT("TEMP.CRW", FILES_CURRENT, "TEMP.CRW"),
        OK_AT("STR.INV", FILES_SAVE, "STR.INV"),
        OK_AT("STRX.INV", FILES_SAVE, "STRX.INV"),
    };
    CHECK_TABLE(cases);
}

// D-8 step 4: the ART\ exception is exactly ART\ and a stock file, without a drive.
UTEST(resolve, rule1_art)
{
    set_both();
    static const Case cases[] = {
        OK_AT("ART\\ITEMS.ITM", FILES_SAVE, "ART\\ITEMS.ITM"),
        OK_AT("ART\\DEFAULT.PTY", FILES_SAVE, "ART\\DEFAULT.PTY"),
        OK_AT("C:ART\\STR6.INV", FILES_SAVE, "ART\\STR6.INV"),
        OK_AT(".\\ART\\STR6.INV", FILES_SAVE, "ART\\STR6.INV"),
        OK_AT("ART\\SUB\\STR6.INV", FILES_SAVE, "ART\\SUB\\STR6.INV"),
    };
    CHECK_TABLE(cases);
}

// U§4.3 rule 3 (GD:PD-7): the hand-off store.
UTEST(resolve, rule3)
{
    set_both();
    static const Case cases[] = {
        OK_AT("TEMP.GSF", FILES_HANDOFF, "TEMP.GSF"),
        OK_AT("TEMP.PTY", FILES_HANDOFF, "TEMP.PTY"),
        OK_AT("TEMP.SFI", FILES_HANDOFF, "TEMP.SFI"),
        OK_AT("BOARD.CRW", FILES_HANDOFF, "BOARD.CRW"),
        OK_AT("TTEMP.CRW", FILES_HANDOFF, "TTEMP.CRW"),
        OK_AT("CAPLOG.TMP", FILES_HANDOFF, "CAPLOG.TMP"),
        OK_AT("TEMP1.SF", FILES_HANDOFF, "TEMP1.SF"),
        OK_AT("TEMP12.SF", FILES_HANDOFF, "TEMP12.SF"),
        OK_AT("temp0.sf", FILES_HANDOFF, "TEMP0.SF"),
        OK_AT("TEMP.SF", FILES_SAVE, "TEMP.SF"),
        OK_AT("TEMPX.SF", FILES_SAVE, "TEMPX.SF"),
        OK_AT("TEMP1.S", FILES_SAVE, "TEMP1.S"),
        // [DR-1.0.1 #184] FR-5: TEMP.SJP has left rule 3 (TA-1.0.1.7 §4.2; CP_184 D-5), the list's
        // last name still in it
        OK_AT("TEMP.SJP", FILES_SAVE, "TEMP.SJP"),
        OK_AT("temp.sjp", FILES_SAVE, "TEMP.SJP"),
    };
    CHECK_TABLE(cases);
}

// U§4.3 rule 4 (GD:RL-19): the save folder's root.
UTEST(resolve, rule4)
{
    set_both();
    static const Case cases[] = {
        OK_AT("DEFAULT.NAM", FILES_SAVE, "DEFAULT.NAM"),
        OK_AT("TORIL_FN.GSF", FILES_SAVE, "TORIL_FN.GSF"),
        OK_AT("TORIL_FN.PTY", FILES_SAVE, "TORIL_FN.PTY"),
        OK_AT("TORIL_FN", FILES_SAVE, "TORIL_FN"),
    };
    CHECK_TABLE(cases);
}

// U§4.3 rule 5: every manifest name, either case, is the installation's, but the stock files,
// which rule 2 takes first; any other bare name is the save folder's (the empty-name save's).
UTEST(resolve, rule5)
{
    set_both();
    size_t count = 0;
    const ContentEntry *table = content_manifest(&count);
    ASSERT_TRUE(table != NULL);
    ASSERT_GT(count, (size_t)600);
    size_t stock = 0;
    size_t bad = 0;
    for (size_t i = 0; i < count; i++) {
        const char *name = table[i].name;
        char lower[16];
        snprintf(lower, sizeof lower, "%s", name);
        for (char *p = lower; *p != '\0'; p++) {
            if (*p >= 'A' && *p <= 'Z') {
                *p = (char)(*p - 'A' + 'a');
            }
        }
        bool is_stock = stock_name(name);
        FilesStore want = is_stock ? FILES_CURRENT : FILES_INSTALLATION;
        if (!resolves(name, FILES_OK, want, name) || !resolves(lower, FILES_OK, want, name)) {
            bad++;
        }
        stock += is_stock ? 1 : 0;
    }
    EXPECT_EQ((size_t)0, bad);
    EXPECT_EQ((size_t)20, stock);

    static const Case cases[] = {
        OK_AT("S1.GSF", FILES_SAVE, "S1.GSF"), FAILS(".GSF", FILES_NOT_FOUND), // [DR-1.0.1 #184]
        OK_AT(".PTY", FILES_SAVE, ".PTY"),     OK_AT(".SFI", FILES_SAVE, ".SFI"),
        OK_AT("ART", FILES_SAVE, "ART"),
    };
    CHECK_TABLE(cases);
}

// TA-1.0.1.2 §11, U Q-5's answer: the traced runs' writes land in their sets.
UTEST(resolve, u_q5_writes)
{
    set_both();
    static const Case cases[] = {
        OK_AT("default.pty", FILES_CURRENT, "DEFAULT.PTY"),
        OK_AT("DEFAULT.CRW", FILES_CURRENT, "DEFAULT.CRW"),
        OK_AT("default.pim", FILES_CURRENT, "DEFAULT.PIM"),
        OK_AT("OP.CRG", FILES_CURRENT, "OP.CRG"),
        OK_AT("opcrew.crw", FILES_CURRENT, "OPCREW.CRW"),
        OK_AT("PORT30.ROL", FILES_CURRENT, "PORT30.ROL"),
        OK_AT("caplog.log", FILES_CURRENT, "CAPLOG.LOG"),
        OK_AT("art\\str6.inv", FILES_CURRENT, "STR6.INV"),
        OK_AT("BOARD.CRW", FILES_HANDOFF, "BOARD.CRW"),
        OK_AT("ttemp.crw", FILES_HANDOFF, "TTEMP.CRW"),
        OK_AT("TEMP.GSF", FILES_HANDOFF, "TEMP.GSF"),
        OK_AT("temp.pty", FILES_HANDOFF, "TEMP.PTY"),
        OK_AT("TEMP.SFI", FILES_HANDOFF, "TEMP.SFI"),
        OK_AT("CAPLOG.TMP", FILES_HANDOFF, "CAPLOG.TMP"),
        OK_AT("temp1.sf", FILES_HANDOFF, "TEMP1.SF"),
        OK_AT("DEFAULT.NAM", FILES_SAVE, "DEFAULT.NAM"),
        OK_AT("C:\\SPELLJAM\\P701.GSF", FILES_SAVE, "P701.GSF"),
        OK_AT("C:\\SPELLJAM\\P701.PTY", FILES_SAVE, "P701.PTY"),
        OK_AT("C:\\SPELLJAM\\P701.SFI", FILES_SAVE, "P701.SFI"),
    };
    CHECK_TABLE(cases);
}

// D-9, AD-8: DOS's 8.3 rule; the last component NOT_FOUND, a folder PATH_NOT_FOUND.
UTEST(resolve, names_83)
{
    set_both();
    static const Case good[] = {
        OK_AT("ABCDEFGH.IJK", FILES_SAVE, "ABCDEFGH.IJK"),
        OK_AT("C:\\SPELLJAM\\!#$%&'()\\-@^_{}~`", FILES_SAVE, "!#$%&'()\\-@^_{}~`"),
        OK_AT("a1_b-2.x~", FILES_SAVE, "A1_B-2.X~"),
    };
    CHECK_TABLE(good);

    static const char *const bad[] = {
        "ABCDEFGHI", "A.BCDE", ".ABCD", "A.B.C",  "..A", "...", "",
        "S 1.GSF",   "A\x01",  "A\x7F", "A*.GSF", "A?B", "\t",
    };
    size_t count = sizeof bad / sizeof bad[0];
    ASSERT_GT(count, (size_t)0);
    for (size_t i = 0; i < count; i++) {
        EXPECT_TRUE(resolves(bad[i], FILES_NOT_FOUND, FILES_ROOT, NULL));
        char path[64];
        snprintf(path, sizeof path, "C:\\SPELLJAM\\%s", bad[i]);
        EXPECT_TRUE(resolves(path, FILES_NOT_FOUND, FILES_ROOT, NULL));
        snprintf(path, sizeof path, "C:\\SPELLJAM\\%s\\S1", bad[i]);
        EXPECT_TRUE(resolves(path, FILES_PATH_NOT_FOUND, FILES_ROOT, NULL));
    }
}

// AD-8: what the requester's own check lets through, DOS refuses.
UTEST(resolve, requester_lets_through)
{
    set_both();
    static const Case cases[] = {
        FAILS("A+B.GSF", FILES_NOT_FOUND), FAILS("A,B", FILES_NOT_FOUND),
        FAILS("A;B", FILES_NOT_FOUND),     FAILS("A=B", FILES_NOT_FOUND),
        FAILS("A[B]", FILES_NOT_FOUND),    FAILS("A\"B", FILES_NOT_FOUND),
        FAILS("A<B", FILES_NOT_FOUND),     FAILS("A>B", FILES_NOT_FOUND),
        FAILS("A|B", FILES_NOT_FOUND),     FAILS("S1:X", FILES_NOT_FOUND),
    };
    CHECK_TABLE(cases);
}

// D-9: DOS's one name for "S1." and "S1".
UTEST(resolve, trailing_dot)
{
    set_both();
    static const Case cases[] = {
        OK_AT("S1.", FILES_SAVE, "S1"),
        OK_AT("C:\\SPELLJAM.\\S1", FILES_SAVE, "S1"),
        OK_AT("C:\\SPELLJAM\\SUB.\\S1.", FILES_SAVE, "SUB\\S1"),
    };
    CHECK_TABLE(cases);
}

// Q-2's placeholder: DOS's device names, any extension, any position.
UTEST(resolve, devices)
{
    set_both();
    static const Case cases[] = {
        FAILS("CON", FILES_ACCESS_DENIED),     FAILS("con.txt", FILES_ACCESS_DENIED),
        FAILS("NUL", FILES_ACCESS_DENIED),     OK_AT("PRN.GSF", FILES_SAVE, "PRN.GSF"), // #184
        FAILS("AUX", FILES_ACCESS_DENIED),     FAILS("COM1", FILES_ACCESS_DENIED),
        FAILS("COM9", FILES_ACCESS_DENIED),    FAILS("LPT1", FILES_ACCESS_DENIED),
        FAILS("LPT9", FILES_ACCESS_DENIED),    FAILS("C:\\SPELLJAM\\NUL\\S1", FILES_ACCESS_DENIED),
        FAILS("C:\\AUX", FILES_ACCESS_DENIED), OK_AT("COM10", FILES_SAVE, "COM10"),
        OK_AT("COM0", FILES_SAVE, "COM0"),     OK_AT("LPT0", FILES_SAVE, "LPT0"),
        OK_AT("CONX", FILES_SAVE, "CONX"),     OK_AT("CON1", FILES_SAVE, "CON1"),
        OK_AT(".CON", FILES_SAVE, ".CON"),
    };
    CHECK_TABLE(cases);
}

// [DR-1.0.1 #184] TA-1.0.1.7 §4.2 (CP_184 §4 FR-1 to FR-4, D-3, D-4): no save without a base, and
// a device's name as a save's last component in the save folder, but nowhere else.
UTEST(resolve, saves_names)
{
    // FR-1: before the places are set too, the code of a bad last component.
    files_set_places(NULL);
    EXPECT_TRUE(resolves(".GSF", FILES_NOT_FOUND, FILES_ROOT, NULL));
    set_both();
    static const Case no_base[] = {
        FAILS(".GSF", FILES_NOT_FOUND),
        FAILS(".!GS", FILES_NOT_FOUND),
        FAILS("C:\\SPELLJAM\\.gsf", FILES_NOT_FOUND),
        FAILS("C:\\SPELLJAM\\GAMES\\.GSF", FILES_NOT_FOUND),
        FAILS("c:\\spelljam\\games\\.!gs", FILES_NOT_FOUND),
    };
    CHECK_TABLE(no_base);

    // FR-2: the rule's other side.
    static const Case named[] = {
        OK_AT("A.GSF", FILES_SAVE, "A.GSF"),   OK_AT("A.!GS", FILES_SAVE, "A.!GS"),
        OK_AT(".GS", FILES_SAVE, ".GS"),       OK_AT(".GSX", FILES_SAVE, ".GSX"),
        OK_AT("C:\\.GSF", FILES_ROOT, ".GSF"),
    };
    CHECK_TABLE(named);

    // FR-3: a device's name with a save's extension, last in the save folder.
    static const Case devices[] = {
        OK_AT("CON.GSF", FILES_SAVE, "CON.GSF"),
        OK_AT("con.!gs", FILES_SAVE, "CON.!GS"),
        OK_AT("PRN.GSF", FILES_SAVE, "PRN.GSF"),
        OK_AT("COM5.GSF", FILES_SAVE, "COM5.GSF"),
        OK_AT("LPT9.GSF", FILES_SAVE, "LPT9.GSF"),
        OK_AT("C:\\SPELLJAM\\CON.GSF", FILES_SAVE, "CON.GSF"),
        OK_AT("C:\\SPELLJAM\\GAMES\\COM5.GSF", FILES_SAVE, "GAMES\\COM5.GSF"),
        OK_AT("C:\\SPELLJAM\\GAMES\\..\\AUX.GSF", FILES_SAVE, "AUX.GSF"),
    };
    CHECK_TABLE(devices);

    // FR-4: any other extension, a folder, the root, another folder of C:.
    static const Case refused[] = {
        FAILS("CON", FILES_ACCESS_DENIED),
        FAILS("CON.PTY", FILES_ACCESS_DENIED),
        FAILS("CON.GS", FILES_ACCESS_DENIED),
        FAILS("CON.SFI", FILES_ACCESS_DENIED),
        FAILS("CON\\S1.GSF", FILES_ACCESS_DENIED),
        FAILS("C:\\CON.GSF", FILES_ACCESS_DENIED),
        FAILS("C:\\OTHER\\CON.GSF", FILES_ACCESS_DENIED),
        FAILS("..\\CON.GSF", FILES_ACCESS_DENIED),
        FAILS("C:\\SPELLJAM\\CON.GSF\\.", FILES_ACCESS_DENIED),
        FAILS("C:\\SPELLJAM\\CON.GSF\\S1.GSF", FILES_ACCESS_DENIED),
    };
    CHECK_TABLE(refused);
    files_set_places(NULL);
}

// Q-2's placeholder: bytes 80h-FFh are not name characters.
UTEST(resolve, high_bytes)
{
    set_both();
    static const char *const names[] = {"\x80.GSF", "S\xE9.GSF", "S\xC3\xA9", "\xFF"};
    size_t count = sizeof names / sizeof names[0];
    ASSERT_GT(count, (size_t)0);
    for (size_t i = 0; i < count; i++) {
        EXPECT_TRUE(resolves(names[i], FILES_NOT_FOUND, FILES_ROOT, NULL));
        char path[64];
        snprintf(path, sizeof path, "C:\\SPELLJAM\\%s\\S1", names[i]);
        EXPECT_TRUE(resolves(path, FILES_PATH_NOT_FOUND, FILES_ROOT, NULL));
    }
}

// D-10: a FILES_SAVE rel fits FILES_REL_SIZE; the walk's bound holds at every step.
UTEST(resolve, rel_fit)
{
    set_both();
    // Six 12-character components and five separators: 77 characters.
    char rel77[128] = "";
    for (int i = 0; i < 6; i++) {
        size_t len = strlen(rel77);
        snprintf(rel77 + len, sizeof rel77 - len, "%sABCDEFGH.IJK", i > 0 ? "\\" : "");
    }
    ASSERT_EQ((size_t)77, strlen(rel77));
    char rel[128];
    char path[160];

    snprintf(rel, sizeof rel, "%s\\A", rel77);
    ASSERT_EQ((size_t)(FILES_REL_SIZE - 1), strlen(rel));
    snprintf(path, sizeof path, "C:\\SPELLJAM\\%s", rel);
    EXPECT_TRUE(resolves(path, FILES_OK, FILES_SAVE, rel));
    snprintf(path, sizeof path, "%s", rel); // relative: the same place
    EXPECT_TRUE(resolves(path, FILES_OK, FILES_SAVE, rel));

    snprintf(rel, sizeof rel, "%s\\AB", rel77);
    ASSERT_EQ((size_t)FILES_REL_SIZE, strlen(rel));
    snprintf(path, sizeof path, "C:\\SPELLJAM\\%s", rel);
    EXPECT_TRUE(resolves(path, FILES_PATH_NOT_FOUND, FILES_ROOT, NULL));

    // The bound is the walk's: a step past it fails even though a later ".." would undo it.
    snprintf(path, sizeof path, "C:\\SPELLJAM\\%s\\A\\X\\..", rel77);
    EXPECT_TRUE(resolves(path, FILES_PATH_NOT_FOUND, FILES_ROOT, NULL));
}

// D-9: components left to right, the first failure decides.
UTEST(resolve, first_failure)
{
    set_both();
    static const Case cases[] = {
        FAILS("C:\\SPELLJAM\\BAD+\\CON", FILES_PATH_NOT_FOUND),
        FAILS("C:\\SPELLJAM\\CON\\BAD+", FILES_ACCESS_DENIED),
    };
    CHECK_TABLE(cases);
}

// D-8 step 1: *out only on FILES_OK; a NULL out; a NULL name.
UTEST(resolve, out_handling)
{
    set_both();
    FilesPlace out;
    memset(&out, 0x33, sizeof out);
    FilesPlace before = out;
    EXPECT_EQ((int)FILES_NOT_FOUND, (int)files_resolve(NULL, &out));
    EXPECT_EQ((int)FILES_INVALID_DRIVE, (int)files_resolve("A:\\S1", &out));
    EXPECT_EQ((int)FILES_PATH_NOT_FOUND, (int)files_resolve("C:\\X\\Y", &out));
    EXPECT_EQ((int)FILES_ACCESS_DENIED, (int)files_resolve("CON", &out));
    EXPECT_EQ((int)FILES_NOT_FOUND, (int)files_resolve("A+B", &out));
    EXPECT_EQ(0, memcmp(&out, &before, sizeof out));

    EXPECT_EQ((int)FILES_OK, (int)files_resolve("S1.GSF", NULL));
    EXPECT_EQ((int)FILES_INVALID_DRIVE, (int)files_resolve("A:", NULL));
    EXPECT_EQ((int)FILES_NOT_FOUND, (int)files_resolve(NULL, NULL));

    EXPECT_EQ((int)FILES_OK, (int)files_resolve("s1.gsf", &out));
    EXPECT_EQ((int)FILES_SAVE, (int)out.store);
    EXPECT_STREQ("S1.GSF", out.rel);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
