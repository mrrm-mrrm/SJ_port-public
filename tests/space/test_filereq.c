// [DR-1.0.1 #188] space.filereq (TA-1.0.1.7 §4.5, §8, AD-3, AD-4, AD-9; GD-1.0.1 RL-4, RL-21,
// RL-22, PD-10, PD-11, PD-71; coding plan CP_188 §4): the file requester's checks, listing and
// drives in game/space's sf3_filereq.c, suite filereq, against SJ_decomp src/sf3/OVL16.c and
// CODE_0BC5.c (char_in_set) and docs/game/sf3-disk.md "The file requester", "Quirks", as
// TA-1.0.1.7 §4.5 and AD-9 change them. Every expected value is the test's own.
//
// The string checks run on heap copies of exactly strlen + 1 bytes, and every path buffer is a heap
// block of FILEREQ_PATH_SIZE bytes followed by 16 guard bytes EEh, so clang-cl-asan-ubsan sees a
// read or write past a string and the guards show a write past the buffer. A listing case rebuilds
// SCRATCH/<case> as files.find's fixture does: an empty installation (game), a save folder and a
// current game, handed to content_set_installation and files_set_places; a save is the host file
// <NAME>_save.sav. No case reads the sandbox, the registry or the GOG folder, and nothing is
// created outside SJPORT_TEST_SCRATCH. list() runs filereq_list_dir with names and kinds of 151
// entries pre-filled with a sentinel and ABh, checks the guards, the NUL, every entry past the
// count and that the rows' blocks are all the blocks it left (mem_test_live), and joins the rows as
// "ROW:kind ..."; a broken rule is named in L.why. TRC_1 exists only under SJPORT_TRACE.
//
// Built a second time with SPACE_FILEREQ_EXITS as test_space_filereq_exits, whose filereq_exit
// cases end the process; CTest runs each through tests/app/expect_exit.cmake and matches its
// stderr. main refuses to run without SDL's dummy video driver, which keeps every fatal's box on
// stderr.
//
// [DR-1.0.1 #189] The run cases of filereq_run (TA-1.0.1.7 §4.5, §8, AD-7, AD-9, AD-10; GD-1.0.1
// FL-4, RL-1, RL-20, RL-21, PD-22, PD-62, PD-70, PD-71, PD-72, PD-73, AC-26, AC-30, AC-31;
// coding plan CP_189 §4; PD-72 and PD-73 through C3's list handler: RW-7, RW-8), against SJ_decomp
// src/sf3/OVL16.c (OVL16:07F9) and docs/game/sf3-disk.md "The file requester", "Quirks":
// SJPORT_GAME_DIR is the installation (ART/FILEREQ.BTN) and each case skips without it; the save
// folder and the current game are the case's scratch folders. The engine runs lib_init(3)'s modules
// headless in virtual time with the identity font for every font, a 320 x 200 target with an erase
// buffer filled with a pattern, the GUI colours 11h/22h/33h and g_save_buffer a static 24,000-byte
// block of EEh. Inputs are timed acts at 100-ms steps after the open (the observer's first sight of
// passthrough 7): keys, mouse presses, releases and moves in picture coordinates, and calls that
// snapshot the picture or read or set the active field's record. A list click is followed by four
// quiet steps (C3's click classifier reads the events of its window). Each EV_MESSAGE_BOX is logged
// as "box: <text>". The caller's path is a guarded heap block; every run checks the guards, the NUL
// and mem_test_live back at its value. Pictures are compared with references the test draws with
// C3's drawers from records it builds from the doc's table. X-6 is an exits-build case.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/events/events.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/world/world.h"
#include "host/host.h"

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

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_LEN 1024
#define GUARD 16
#define ENTRIES 151
#define ROWS_LEN 4096
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

// ------------------------------------------------------------------------------ the buffers

// A heap copy of exactly strlen(s) + 1 bytes (NULL when malloc fails).
static char *dup_exact(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p != NULL) {
        memcpy(p, s, n);
    }
    return p;
}

// A path buffer of FILEREQ_PATH_SIZE bytes holding in (zeros after it), then GUARD bytes EEh.
static char *guarded_new(const char *in)
{
    size_t n = strlen(in) + 1;
    if (n > FILEREQ_PATH_SIZE) {
        return NULL;
    }
    char *b = malloc((size_t)FILEREQ_PATH_SIZE + GUARD);
    if (b != NULL) {
        memset(b, 0, FILEREQ_PATH_SIZE);
        memset(b + FILEREQ_PATH_SIZE, 0xEE, GUARD);
        memcpy(b, in, n);
    }
    return b;
}

static bool guards_intact(const char *b)
{
    for (size_t i = 0; i < GUARD; i++) {
        if ((unsigned char)b[FILEREQ_PATH_SIZE + i] != 0xEEu) {
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------------------- the fixture

typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
} Fixture;

static Fixture fx;

static void join(char out[PATH_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_LEN, "%s/%s", dir, rel);
}

// dir/rel written whole with a few bytes; the folder must exist.
static bool put(const char *dir, const char *rel)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    return host_save_file(path, "data", 4);
}

// dir/<name>_save.sav, a save as the save folder holds it.
static bool save_at(const char *dir, const char *name)
{
    char rel[PATH_LEN];
    snprintf(rel, sizeof rel, "%s_save.sav", name);
    return put(dir, rel);
}

static bool folder_at(const char *dir, const char *rel)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    return host_make_dirs(path);
}

// The modules the functions touch at their program image.
static void start(void)
{
    files_reset();
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
}

// The case's folders, rebuilt from nothing, and the places set.
static bool setup(const char *name)
{
    start();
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

// LD-1's save folder: saves S2, S1, CON; folders SUB, ART, LONGFOLDER; files DEFAULT.NAM,
// S1_save.bak, NOTES.TXT; SUB holds saves T2, T1 and the folder INNER; ART is empty.
// [DR-1.0.1 #189] The contents alone (ld1_fill), which the requester's run cases put into their
// own save folder.
static bool ld1_fill(void)
{
    char sub[PATH_LEN];
    join(sub, fx.save, "SUB");
    return save_at(fx.save, "S2") && save_at(fx.save, "S1") && save_at(fx.save, "CON") &&
           folder_at(fx.save, "SUB") && folder_at(fx.save, "ART") &&
           folder_at(fx.save, "LONGFOLDER") && put(fx.save, "DEFAULT.NAM") &&
           put(fx.save, "S1_save.bak") && put(fx.save, "NOTES.TXT") && save_at(sub, "T2") &&
           save_at(sub, "T1") && folder_at(sub, "INNER");
}

static bool setup_ld1(const char *name)
{
    if (!setup(name)) {
        return false;
    }
    return ld1_fill();
}

#define LD1_ROWS "..PARENT:0 ART (DIR):0 SUB (DIR):0 CON.GSF:1 S1.GSF:1 S2.GSF:1"

// count saves <prefix>NN from first up (descending creation when down).
static bool saves_n(const char *prefix, int first, int count, bool down)
{
    for (int k = 0; k < count; k++) {
        int i = down ? first + count - 1 - k : first + k;
        char name[16];
        snprintf(name, sizeof name, "%s%02d", prefix, i);
        if (!save_at(fx.save, name)) {
            return false;
        }
    }
    return true;
}

static bool folders_n(const char *prefix, int count)
{
    for (int i = 0; i < count; i++) {
        char name[16];
        snprintf(name, sizeof name, "%s%02d", prefix, i);
        if (!folder_at(fx.save, name)) {
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------------------- the listing

typedef struct Listing {
    int16_t count;
    char why[160]; /* "" when every rule held */
    char rows[ROWS_LEN];
    char path[FILEREQ_PATH_SIZE];
    char name[ENTRIES][32];
    uint8_t kind[ENTRIES];
} Listing;

static Listing L;
static char sentinel_byte;
#define SENTINEL (&sentinel_byte)

static void broken(const char *what)
{
    if (L.why[0] == '\0') {
        snprintf(L.why, sizeof L.why, "BROKEN: %s", what);
    }
}

// filereq_list_dir(in, pattern) with every rule of the header checked; the rows are freed.
static int16_t list(const char *in, const char *pattern)
{
    memset(&L, 0, sizeof L);
    char *buf = guarded_new(in);
    char *pat = dup_exact(pattern);
    if (buf == NULL || pat == NULL) {
        broken("fixture");
        free(buf);
        free(pat);
        L.count = -1;
        return -1;
    }
    char *names[ENTRIES];
    uint8_t kinds[ENTRIES];
    for (size_t i = 0; i < ENTRIES; i++) {
        names[i] = SENTINEL;
        kinds[i] = 0xAB;
    }
    size_t live = mem_test_live();
    int16_t count = filereq_list_dir(buf, names, kinds, pat);
    L.count = count;
    if (!guards_intact(buf)) {
        broken("guard bytes");
    }
    if (memchr(buf, 0, FILEREQ_PATH_SIZE) == NULL) {
        broken("no NUL in the path");
    } else {
        snprintf(L.path, sizeof L.path, "%s", buf);
    }
    if (count < 0 || count > 150) {
        broken("count");
        count = 0;
    }
    if (count == 0 && names[0] != NULL) {
        broken("names[0] not NULL");
    }
    for (int i = count == 0 ? 1 : count; i < ENTRIES; i++) {
        if (names[i] != SENTINEL) {
            broken("a name written past the count");
        }
    }
    for (int i = count; i < ENTRIES; i++) {
        if (kinds[i] != 0xAB) {
            broken("a kind written past the count");
        }
    }
    size_t at = 0;
    for (int i = 0; i < count; i++) {
        if (names[i] == NULL || names[i] == SENTINEL) {
            broken("a row missing");
            continue;
        }
        if (kinds[i] > 1) {
            broken("a kind not 0 or 1");
        }
        snprintf(L.name[i], sizeof L.name[i], "%s", names[i]);
        L.kind[i] = kinds[i];
        int n = snprintf(L.rows + at, sizeof L.rows - at, "%s%s:%u", i == 0 ? "" : " ", names[i],
                         (unsigned)kinds[i]);
        if (n > 0 && (size_t)n < sizeof L.rows - at) {
            at += (size_t)n;
        }
        mem_free(names[i], NULL);
    }
    if (mem_test_live() != live) {
        broken("blocks left");
    }
    free(buf);
    free(pat);
    return L.count;
}

// A listing with rows: the expected list asserted non-empty first.
#define EXPECT_LIST(in, want_rows, want_count, want_path)                                          \
    do {                                                                                           \
        ASSERT_NE(N(0), N(strlen(want_rows)));                                                     \
        EXPECT_EQ(N(want_count), N(list((in), "*.gsf")));                                          \
        EXPECT_STREQ("", L.why);                                                                   \
        EXPECT_STREQ((want_rows), L.rows);                                                         \
        EXPECT_STREQ((want_path), L.path);                                                         \
    } while (0)

// A listing that finds nothing (AD-9 (b)).
#define EXPECT_EMPTY(in, want_path)                                                                \
    do {                                                                                           \
        EXPECT_EQ(N(0), N(list((in), "*.gsf")));                                                   \
        EXPECT_STREQ("", L.why);                                                                   \
        EXPECT_STREQ("", L.rows);                                                                  \
        EXPECT_STREQ((want_path), L.path);                                                         \
    } while (0)

// ------------------------------------------------------------------------- the checks (CK, NV)

typedef struct CharRow {
    const char *set;
    int16_t c;
    int16_t want;
} CharRow;

static int16_t in_set(int16_t c, const char *set)
{
    char *s = dup_exact(set);
    if (s == NULL) {
        return -2;
    }
    int16_t r = char_in_set(c, s);
    free(s);
    return r;
}

// CK-1: the requester's set, its first and last byte; a letter, -1, byte E1h, the empty set.
UTEST(filereq, CK_1_char_in_set)
{
    static const CharRow rows[] = {
        {"*?\\ :", '*', 1}, {"*?\\ :", '?', 1}, {"*?\\ :", '\\', 1},
        {"*?\\ :", ' ', 1}, {"*?\\ :", ':', 1}, {"*?\\ :", 'A', 0},
        {"*?\\ :", -1, 0},  {"*?\\ :", -31, 0}, {"", 'A', 0},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        EXPECT_EQ(N(rows[i].want), N(in_set(rows[i].c, rows[i].set)));
    }
}

// CK-2: toupper's edges: 61h and 7Ah upper-cased, 60h and 7Bh not, a code above FFh by its low
// byte.
UTEST(filereq, CK_2_toupper_edges)
{
    static const CharRow rows[] = {
        {"A", 'a', 1}, {"Z", 'z', 1}, {"@", '`', 0}, {"[", '{', 0}, {"A", 0x161, 1},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        EXPECT_EQ(N(rows[i].want), N(in_set(rows[i].c, rows[i].set)));
    }
}

typedef struct NameRow {
    const char *text;
    int16_t want;
} NameRow;

static int16_t name_valid(const char *name)
{
    char *s = dup_exact(name);
    if (s == NULL) {
        return -2;
    }
    int16_t r = filereq_name_valid(s);
    free(s);
    return r;
}

static int16_t path_valid(const char *path)
{
    char *s = dup_exact(path);
    if (s == NULL) {
        return -2;
    }
    int16_t r = filereq_path_valid(s);
    free(s);
    return r;
}

// NV-1: the empty name, 8/9 before '.', 3/4 after it, a later '.', lower case, DOS's other
// characters and a device name, 20 letters.
UTEST(filereq, NV_1_name_valid)
{
    static const NameRow rows[] = {
        {"", 0},
        {"S1", 7},
        {"ABCDEFGH", 7},
        {"ABCDEFGHI", 0},
        {"ABCDEFGH.GSF", 7},
        {"ABCDEFGHI.G", 0},
        {"S1.", 7},
        {"S1.ABC", 7},
        {"S1.ABCD", 0},
        {".ABC", 7},
        {".ABCD", 0},
        {"A.B.C", 7},
        {"A.B.CD", 0},
        {"s1.gsf", 7},
        {"A;B", 7},
        {"CON", 7},
        {"ABCDEFGHIJKLMNOPQRST", 0},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        EXPECT_EQ(N(rows[i].want), N(name_valid(rows[i].text)));
    }
}

// NV-2: a bad character first, in the middle and last.
UTEST(filereq, NV_2_bad_characters)
{
    static const char *const names[] = {"*AB", "A?B", "A\\B", "A B", "AB:"};
    for (size_t i = 0; i < COUNT(names); i++) {
        EXPECT_EQ(N(0), N(name_valid(names[i])));
    }
}

// ----------------------------------------------------------------------------- the paths (PV)

// PV-1: valid paths, the empty one, a bare letter and drive, with and without '\'.
UTEST(filereq, PV_1_valid)
{
    static const char *const paths[] = {
        "",
        "C",
        "C:",
        "C:\\",
        "\\",
        "C:\\SPELLJAM",
        "C:\\SPELLJAM\\",
        "C:\\SPELLJAM\\SUB",
        "SPELLJAM\\SUB",
        "C:SUB",
        "A:B",
        "C:\\SPELLJAM\\A.B.C",
        "C:\\SPELLJAM\\CON",
    };
    for (size_t i = 0; i < COUNT(paths); i++) {
        EXPECT_EQ(N(7), N(path_valid(paths[i])));
    }
}

// PV-2: a bad component in the middle, too long, last; a later valid one does not revive it; an
// empty component.
UTEST(filereq, PV_2_invalid)
{
    static const char *const paths[] = {
        "C:\\SPELLJAM\\A B", "C:\\TOOLONGNAME", "C:\\SPELLJAM\\SUB*",
        "C:\\BAD*\\OK",      "C:\\A\\\\B",      "\\\\A",
    };
    for (size_t i = 0; i < COUNT(paths); i++) {
        EXPECT_EQ(N(0), N(path_valid(paths[i])));
    }
}

// PV-3: one component of 127 and of 200 characters after C:\ (AD-9 (c)): 0, no overrun.
UTEST(filereq, PV_3_long_component)
{
    static const int lens[] = {127, 200};
    for (size_t i = 0; i < COUNT(lens); i++) {
        char text[256];
        memcpy(text, "C:\\", 3);
        memset(text + 3, 'A', (size_t)lens[i]);
        text[3 + lens[i]] = '\0';
        ASSERT_EQ(N(3 + lens[i]), N(strlen(text)));
        EXPECT_EQ(N(0), N(path_valid(text)));
    }
}

// ------------------------------------------------------------------------- the extension (SE)

typedef struct ExtRow {
    const char *in, *pattern, *want;
} ExtRow;

// filereq_set_ext on a guarded buffer: the result, the returned pointer and the guards.
static bool set_ext(const char *in, const char *pattern, char out[FILEREQ_PATH_SIZE])
{
    char *buf = guarded_new(in);
    char *pat = dup_exact(pattern);
    bool ok = buf != NULL && pat != NULL;
    if (ok) {
        ok = filereq_set_ext(buf, pat) == buf;
        ok = ok && guards_intact(buf) && memchr(buf, 0, FILEREQ_PATH_SIZE) != NULL;
        snprintf(out, FILEREQ_PATH_SIZE, "%s", ok ? buf : "BROKEN");
    }
    free(buf);
    free(pat);
    return ok;
}

// SE-1: no extension, one, a bare '.', two, a name that is an extension, a '.' in a folder, no
// '\' with and without a '.' at index 0, the empty path.
UTEST(filereq, SE_1_set_ext)
{
    static const ExtRow rows[] = {
        {"C:\\SPELLJAM\\S1", "*.gsf", "C:\\SPELLJAM\\S1.gsf"},
        {"C:\\SPELLJAM\\S1.TXT", "*.gsf", "C:\\SPELLJAM\\S1.gsf"},
        {"C:\\SPELLJAM\\S1.", "*.gsf", "C:\\SPELLJAM\\S1.gsf"},
        {"C:\\SPELLJAM\\A.B.C", "*.gsf", "C:\\SPELLJAM\\A.B.gsf"},
        {"C:\\SPELLJAM\\.ABC", "*.gsf", "C:\\SPELLJAM\\.gsf"},
        {"C:\\SP.LL\\S1", "*.gsf", "C:\\SP.LL\\S1.gsf"},
        {"AX", "*.gsf", "AX.gsf"},
        {".X", "*.gsf", ".gsf"},
        {"", "*.gsf", ".gsf"},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        char out[FILEREQ_PATH_SIZE];
        EXPECT_TRUE(set_ext(rows[i].in, rows[i].pattern, out));
        EXPECT_STREQ(rows[i].want, out);
    }
}

// SE-2: a pattern of more than 7 characters, one without '.', and a 125-character path that the
// extension would carry past the buffer (D-9).
UTEST(filereq, SE_2_bounds)
{
    char out[FILEREQ_PATH_SIZE];
    EXPECT_TRUE(set_ext("C:\\SPELLJAM\\S1", "*.TOOLONGEXT", out));
    EXPECT_STREQ("C:\\SPELLJAM\\S1.TOOLO", out);
    EXPECT_TRUE(set_ext("C:\\S\\S1.TXT", "*", out));
    EXPECT_STREQ("C:\\S\\S1", out);

    char in[FILEREQ_PATH_SIZE];
    memcpy(in, "C:\\", 3);
    memset(in + 3, 'A', 122);
    in[125] = '\0';
    ASSERT_EQ(N(125), N(strlen(in)));
    EXPECT_TRUE(set_ext(in, "*.gsf", out));
    char want[FILEREQ_PATH_SIZE];
    memcpy(want, in, 125);
    memcpy(want + 125, ".g", 3);
    EXPECT_EQ(N(127), N(strlen(out)));
    EXPECT_STREQ(want, out);
}

// ---------------------------------------------------------------------------- the sort (SN, SS)

static int sign(int16_t v) { return (v > 0) - (v < 0); }

// SN-1: the comparator's sign over char * elements (byte order).
UTEST(filereq, SN_1_name_cmp)
{
    static const struct {
        const char *a, *b;
        int want;
    } rows[] = {
        {"A", "B", -1},
        {"B", "A", 1},
        {"S1", "S1", 0},
        {"S1", "S12", -1},
        {"Z", "a", -1},
        {". (DIR)", ".. (DIR)", -1},
        {"!A (DIR)", ". (DIR)", -1},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        char *a = dup_exact(rows[i].a);
        char *b = dup_exact(rows[i].b);
        EXPECT_TRUE(a != NULL && b != NULL);
        if (a != NULL && b != NULL) {
            EXPECT_EQ(N(rows[i].want), N(sign(filereq_name_cmp(&a, &b))));
        }
        free(a);
        free(b);
    }
}

// The pointers of strings after the sort, as their texts joined by ' ', and whether every one is
// one of the originals (the strings stay).
static bool sorted_text(char *const *names, int n, char *const *orig, char *out, size_t size)
{
    bool same = true;
    size_t at = 0;
    out[0] = '\0';
    for (int i = 0; i < n; i++) {
        bool found = false;
        for (int j = 0; j < n; j++) {
            found = found || names[i] == orig[j];
        }
        same = same && found;
        int w = snprintf(out + at, size - at, "%s%s", i == 0 ? "" : ",", names[i]);
        if (w > 0 && (size_t)w < size - at) {
            at += (size_t)w;
        }
    }
    return same;
}

// SS-1: counts 0 and 1 leave the list; 2 sorts two of three; the dot rows; five, the last E.
UTEST(filereq, SS_1_sort_names)
{
    char b[] = "B", a[] = "A", c[] = "C";
    char *two[2] = {b, a};
    filereq_sort_names(two, 0);
    EXPECT_TRUE(two[0] == b && two[1] == a);
    filereq_sort_names(two, 1);
    EXPECT_TRUE(two[0] == b && two[1] == a);
    filereq_sort_names(two, 2);
    EXPECT_TRUE(two[0] == a && two[1] == b);

    char *three[3] = {c, b, a};
    filereq_sort_names(three, 2);
    EXPECT_TRUE(three[0] == b && three[1] == c && three[2] == a);

    char x[] = "X (DIR)", dd[] = ".. (DIR)", d[] = ". (DIR)", ex[] = "!A (DIR)";
    char *dirs[4] = {x, dd, d, ex};
    char *const dirs0[4] = {x, dd, d, ex};
    filereq_sort_names(dirs, 4);
    char text[128];
    EXPECT_TRUE(sorted_text(dirs, 4, dirs0, text, sizeof text));
    EXPECT_STREQ("!A (DIR),. (DIR),.. (DIR),X (DIR)", text);

    char e5[] = "E", d5[] = "D", c5[] = "C", b5[] = "B", a5[] = "A";
    char *five[5] = {e5, d5, c5, b5, a5};
    char *const five0[5] = {e5, d5, c5, b5, a5};
    filereq_sort_names(five, 5);
    EXPECT_TRUE(sorted_text(five, 5, five0, text, sizeof text));
    EXPECT_STREQ("A,B,C,D,E", text);
    EXPECT_TRUE(five[4] == e5);
}

// --------------------------------------------------------------------------- the listing (LD)

// LD-1: the empty path is the current directory: only saves, valid folders, "." dropped.
UTEST(filereq, LD_1_current)
{
    ASSERT_TRUE(setup_ld1("ld1"));
    EXPECT_LIST("", LD1_ROWS, 6, "C:\\SPELLJAM");
}

// LD-2: the save folder with and without its trailing '\'.
UTEST(filereq, LD_2_save_folder)
{
    ASSERT_TRUE(setup_ld1("ld2"));
    EXPECT_LIST("C:\\SPELLJAM", LD1_ROWS, 6, "C:\\SPELLJAM");
    EXPECT_LIST("C:\\SPELLJAM\\", LD1_ROWS, 6, "C:\\SPELLJAM");
}

// LD-3: the root: SPELLJAM alone, no "..PARENT".
UTEST(filereq, LD_3_root)
{
    ASSERT_TRUE(setup_ld1("ld3"));
    EXPECT_LIST("C:", "SPELLJAM (DIR):0", 1, "C:");
    EXPECT_LIST("C:\\", "SPELLJAM (DIR):0", 1, "C:");
}

// LD-4: a sub-folder, and an empty one (the rename at two directories).
UTEST(filereq, LD_4_sub_folders)
{
    ASSERT_TRUE(setup_ld1("ld4"));
    EXPECT_LIST("C:\\SPELLJAM\\SUB", "..PARENT:0 INNER (DIR):0 T1.GSF:1 T2.GSF:1", 4,
                "C:\\SPELLJAM\\SUB");
    EXPECT_LIST("C:\\SPELLJAM\\ART", "..PARENT:0", 1, "C:\\SPELLJAM\\ART");
}

// LD-5: folders sorting before '.' leave the dot rows as they are (GD-1.0.1 RL-1).
UTEST(filereq, LD_5_before_dot)
{
    ASSERT_TRUE(setup("ld5"));
    ASSERT_TRUE(folder_at(fx.save, "!A") && folder_at(fx.save, "-B") && folder_at(fx.save, "X") &&
                save_at(fx.save, "S1"));
    EXPECT_LIST("C:\\SPELLJAM", "!A (DIR):0 -B (DIR):0 . (DIR):0 .. (DIR):0 X (DIR):0 S1.GSF:1", 6,
                "C:\\SPELLJAM");
}

// LD-6: the file cap: 75 saves all, 76 the first 75 of the sorted order (GD-1.0.1 PD-10).
UTEST(filereq, LD_6_file_cap)
{
    ASSERT_TRUE(setup("ld6a"));
    ASSERT_TRUE(saves_n("S", 0, 75, false));
    EXPECT_EQ(N(76), N(list("C:\\SPELLJAM", "*.gsf")));
    EXPECT_STREQ("", L.why);
    EXPECT_STREQ("..PARENT", L.name[0]);
    EXPECT_STREQ("S00.GSF", L.name[1]);
    EXPECT_STREQ("S74.GSF", L.name[75]);
    EXPECT_EQ(N(1), N(L.kind[75]));

    ASSERT_TRUE(setup("ld6b"));
    ASSERT_TRUE(saves_n("S", 0, 76, true));
    EXPECT_EQ(N(76), N(list("C:\\SPELLJAM", "*.gsf")));
    EXPECT_STREQ("", L.why);
    EXPECT_STREQ("S00.GSF", L.name[1]);
    EXPECT_STREQ("S74.GSF", L.name[75]);
    EXPECT_TRUE(strstr(L.rows, "S75") == NULL);
}

// LD-7: the directory cap counts "." and ".." and no file: 73 folders and three saves among them
// all; 74 folders the first 75 entries.
UTEST(filereq, LD_7_directory_cap)
{
    ASSERT_TRUE(setup("ld7a"));
    ASSERT_TRUE(folders_n("F", 73) && save_at(fx.save, "F10A") && save_at(fx.save, "F20A") &&
                save_at(fx.save, "F30A"));
    EXPECT_EQ(N(77), N(list("C:\\SPELLJAM", "*.gsf")));
    EXPECT_STREQ("", L.why);
    EXPECT_STREQ("..PARENT", L.name[0]);
    EXPECT_STREQ("F00 (DIR)", L.name[1]);
    EXPECT_STREQ("F72 (DIR)", L.name[73]);
    EXPECT_EQ(N(0), N(L.kind[73]));
    EXPECT_STREQ("F10A.GSF", L.name[74]);
    EXPECT_STREQ("F30A.GSF", L.name[76]);
    EXPECT_EQ(N(1), N(L.kind[76]));

    ASSERT_TRUE(setup("ld7b"));
    ASSERT_TRUE(folders_n("F", 74));
    EXPECT_EQ(N(74), N(list("C:\\SPELLJAM", "*.gsf")));
    EXPECT_STREQ("", L.why);
    EXPECT_STREQ("F72 (DIR)", L.name[73]);
    EXPECT_TRUE(strstr(L.rows, "F73") == NULL);
}

// LD-8: both caps: 149 rows, the last at names[148] (GD-1.0.1 PD-10).
UTEST(filereq, LD_8_both_caps)
{
    ASSERT_TRUE(setup("ld8"));
    ASSERT_TRUE(saves_n("S", 0, 80, false) && folders_n("F", 80));
    EXPECT_EQ(N(149), N(list("C:\\SPELLJAM", "*.gsf")));
    EXPECT_STREQ("", L.why);
    EXPECT_STREQ("..PARENT", L.name[0]);
    EXPECT_STREQ("F00 (DIR)", L.name[1]);
    EXPECT_STREQ("F72 (DIR)", L.name[73]);
    EXPECT_EQ(N(0), N(L.kind[73]));
    EXPECT_STREQ("S00.GSF", L.name[74]);
    EXPECT_EQ(N(1), N(L.kind[74]));
    EXPECT_STREQ("S74.GSF", L.name[148]);
    EXPECT_EQ(N(1), N(L.kind[148]));
}

// LD-9: nothing found (GD-1.0.1 PD-71, AD-9 (b)): a path naming a save or a file, a missing folder,
// another drive with and without '\'.
UTEST(filereq, LD_9_nothing)
{
    ASSERT_TRUE(setup_ld1("ld9"));
    EXPECT_EMPTY("C:\\SPELLJAM\\S1.GSF", "C:\\SPELLJAM\\S1.GSF");
    EXPECT_EMPTY("C:\\SPELLJAM\\DEFAULT.NAM", "C:\\SPELLJAM\\DEFAULT.NAM");
    EXPECT_EMPTY("C:\\SPELLJAM\\NOPE", "C:\\SPELLJAM\\NOPE");
    EXPECT_EMPTY("A:", "A:");
    EXPECT_EMPTY("D:\\", "D:");
}

// LD-10: the second pass's first entry a file: the first directory comes from the loop.
UTEST(filereq, LD_10_file_first)
{
    ASSERT_TRUE(setup("ld10"));
    ASSERT_TRUE(save_at(fx.save, "!A") && folder_at(fx.save, "SUB"));
    EXPECT_LIST("C:\\SPELLJAM", "..PARENT:0 SUB (DIR):0 !A.GSF:1", 3, "C:\\SPELLJAM");
}

// LD-11: over-long paths (D-9): 121 characters, whose appends fit, and 127, whose appends are cut.
UTEST(filereq, LD_11_long_paths)
{
    ASSERT_TRUE(setup_ld1("ld11"));
    char in[FILEREQ_PATH_SIZE];
    memcpy(in, "C:\\SPELLJAM\\", 12);
    memset(in + 12, 'A', 109);
    in[121] = '\0';
    ASSERT_EQ(N(121), N(strlen(in)));
    EXPECT_EMPTY(in, in);

    memset(in + 12, 'A', 115);
    in[127] = '\0';
    ASSERT_EQ(N(127), N(strlen(in)));
    EXPECT_EMPTY(in, "C:\\SPELLJAM");
}

// ------------------------------------------------------------------------------ the drives (DR)

// DR-1, DR-2: only C: exists and is ready, the drive left at C: (GD-1.0.1 PD-11, AD-4).
UTEST(filereq, DR_1_2_drives)
{
    start();
    static const char letters[] = {'A', 'B', 'C', 'D', 'Z', 'c', '@'};
    static const int16_t want[] = {0, 0, 1, 0, 0, 0, 0};
    for (size_t i = 0; i < COUNT(letters); i++) {
        EXPECT_EQ(N(want[i]), N(filereq_drive_exists(letters[i])));
        EXPECT_EQ(N(2), N(files_getdisk()));
        EXPECT_EQ(N(want[i]), N(filereq_drive_ready(letters[i])));
        EXPECT_EQ(N(2), N(files_getdisk()));
    }
}

// ------------------------------------------------------------------------------- the trace

#ifdef SJPORT_TRACE

// Run 0's row of the function: its calls and rank (false when absent).
static bool trace_row(const char *text, const char *name, long *calls, long *rank)
{
    char head[96];
    snprintf(head, sizeof head, "0\tSF3\t%s\t", name);
    for (const char *at = strstr(text, head); at != NULL; at = strstr(at + 1, head)) {
        if (at == text || at[-1] == '\n') {
            return sscanf(at + strlen(head), "%ld\t%ld", calls, rank) == 2;
        }
    }
    return false;
}

// TRC-1: the seven game-layer functions in their order of first call with their counts; no row
// for the two drive checks (layer platform).
UTEST(filereq, TRC_1_functions)
{
    ASSERT_TRUE(setup_ld1("trc1"));
    char dir[PATH_LEN];
    join(dir, fx.root, "trace");
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    EXPECT_EQ(N(7), N(path_valid("C:\\SPELLJAM\\SUB")));
    EXPECT_EQ(N(6), N(list("", "*.gsf")));
    char out[FILEREQ_PATH_SIZE];
    EXPECT_TRUE(set_ext("C:\\SPELLJAM\\S1", "*.gsf", out));
    EXPECT_EQ(N(1), N(filereq_drive_exists('C')));
    EXPECT_EQ(N(1), N(filereq_drive_ready('C')));
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    join(path, dir, "functions.tsv");
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[] = {
        "filereq_path_valid", "filereq_name_valid", "char_in_set",    "filereq_list_dir",
        "filereq_sort_names", "filereq_name_cmp",   "filereq_set_ext"};
    static const long calls_want[] = {1, 2, 11, 1, 2, -1, 1};
    long prev = 0;
    for (size_t i = 0; i < COUNT(order); i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        if (calls_want[i] < 0) {
            EXPECT_GE(N(calls), N(1));
        } else {
            EXPECT_EQ(N(calls_want[i]), N(calls));
        }
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    long calls = 0;
    long rank = 0;
    EXPECT_FALSE(trace_row(text, "filereq_drive_exists", &calls, &rank));
    EXPECT_FALSE(trace_row(text, "filereq_drive_ready", &calls, &rank));
    host_free(text);
}

#endif

// [DR-1.0.1 #189] ------------------------------------------------------- the requester's run

// The identity font (gui.controls) for every font: a glyph's rows are its character's code.
static FONT *f_one;

static FONT *font_make(uint8_t height, uint8_t advance)
{
    size_t size = 98 + (size_t)96 * height;
    uint8_t *b = calloc(size, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = height;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = (uint8_t)(advance - 1);
        for (int r = 0; r < height; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

// Every font the identity font (height 6, advance 4: rows of 8 px).
static void fonts_identity(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 4);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
}

enum { W = 320, H = 200, SAVE_BYTES = 24000, BX = 75, BY = 16, LIGHT = 0x11, FACE = 0x22 };
enum { DARK = 0x33 };

static DRAWBUF *tgt;
static uint8_t save_block[SAVE_BYTES];

// The pattern under the box.
static uint8_t spat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

static void fill_spat(DRAWBUF *b)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = spat(x, y);
        }
    }
    for (int i = 0; i < b->n_update; i++) {
        b->update[i].flag = 0;
    }
}

#ifndef SPACE_FILEREQ_EXITS

#define MS 1000000ULL
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static DRAWBUF *ref; // the expected pictures are drawn here

// Set-1 make codes of the keys the cases press (arrows extended).
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_CTRL = 0x1D,
    K_X = 0x2D,
    K_P = 0x19,
    K_F = 0x21,
    K_A = 0x1E,
    K_B = 0x30,
    K_C = 0x2E,
    K_D = 0x20,
    K_Q = 0x10,
    K_O = 0x18,
    K_UP = 0x48,
    K_PGUP = 0x49, // [DR-1.0.1 #189] RW-8
    K_END = 0x4F,
    K_DOWN = 0x50
};

// ------------------------------------------------------------------- the log of the boxes

enum { LOG_MAX = 32, LOG_TEXT = 64 };
static char log_text[LOG_MAX][LOG_TEXT];
static int log_n;

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL && log_n < LOG_MAX) {
        snprintf(log_text[log_n++], LOG_TEXT, "box: %s", ev->text);
    }
}

// The log equal to want's n entries; the log on stderr if not.
static bool log_is(const char *const *want, int n)
{
    bool ok = log_n == n;
    for (int i = 0; ok && i < n; i++) {
        ok = strcmp(log_text[i], want[i]) == 0;
    }
    if (!ok) {
        fprintf(stderr, "the log (%d entries):\n", log_n);
        for (int i = 0; i < log_n; i++) {
            fprintf(stderr, "  %s\n", log_text[i]);
        }
    }
    return ok;
}

#define LOG_IS(...)                                                                                \
    do {                                                                                           \
        static const char *const want_[] = {__VA_ARGS__};                                          \
        EXPECT_TRUE(log_is(want_, (int)COUNT(want_)));                                             \
    } while (0)

// ------------------------------------------------------------------------------ timed acts

typedef enum { A_PUSH, A_SNAP, A_SET, A_PROBE } ActKind;

typedef struct Act {
    uint64_t at;
    ActKind kind;
    HostInput in;
    int slot;
    const char *text;
    bool done;
} Act;

static Act acts[256];
static int acts_n;
static bool opened;
static uint64_t open_at;

// What a snapshot or probe saw.
typedef struct Snap {
    bool taken;
    uint8_t pic[W * H];
    uint8_t save[SAVE_BYTES];
    uint16_t gui_state;
    int16_t active_id, maxlen;
    char text[FILEREQ_PATH_SIZE];
} Snap;

static Snap snaps[4];

static void snap_take(Snap *s)
{
    s->taken = true;
    memcpy(s->pic, tgt->bits, sizeof s->pic);
    memcpy(s->save, g_save_buffer, sizeof s->save);
    s->gui_state = g_gui_state;
    s->active_id = -1;
    s->maxlen = -1;
    s->text[0] = '\0';
    if (g_gui_active != NULL && g_gui_active->type == 3) {
        const GUI_INPUT *rec = g_gui_active->data;
        s->active_id = g_gui_active->id;
        s->maxlen = rec->maxlen;
        snprintf(s->text, sizeof s->text, "%s", rec->buf);
    }
}

// The active field's text set (within its maxlen), its cursor at the end.
static void field_set(const char *text)
{
    if (g_gui_active == NULL || g_gui_active->type != 3) {
        fprintf(stderr, "field_set: no field holds the keyboard\n");
        return;
    }
    GUI_INPUT *rec = g_gui_active->data;
    snprintf(rec->buf, (size_t)rec->maxlen + 1, "%s", text);
    rec->cursor = (int16_t)strlen(rec->buf);
    rec->scroll = 0;
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!opened && kbd_set_passthrough(-1) == 7) {
        opened = true;
        open_at = now;
    }
    if (!opened) {
        return;
    }
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || now < open_at + a->at) {
            continue;
        }
        switch (a->kind) {
        case A_PUSH:
            a->done = host_push_input(&a->in);
            break;
        case A_SNAP:
        case A_PROBE:
            snap_take(&snaps[a->slot]);
            a->done = true;
            break;
        case A_SET:
            field_set(a->text);
            a->done = true;
            break;
        }
    }
}

static Act *act_new(int step, ActKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Act *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = STEP(step);
    a->kind = kind;
    return a;
}

static void push(int step, HostInput in) { act_new(step, A_PUSH)->in = in; }

static void key_ext(int step, uint8_t scan, bool extended)
{
    HostInput make = {HOST_KEY, scan, extended, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, extended, false, 0, 0, 0, 0};
    push(step, make);
    push(step, brk);
}

static void key(int step, uint8_t scan) { key_ext(step, scan, false); }
static void arrow(int step, uint8_t scan) { key_ext(step, scan, true); }

// Ctrl+X: the field's text cleared.
static void ctrl_x(int step)
{
    HostInput cm = {HOST_KEY, K_CTRL, false, true, 0, 0, 0, 0};
    HostInput cb = {HOST_KEY, K_CTRL, false, false, 0, 0, 0, 0};
    push(step, cm);
    key(step, K_X);
    push(step, cb);
}

// The scan code of a lower-case letter or digit.
static uint8_t scan_of(char c)
{
    static const char rows[3][11] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    static const uint8_t first[3] = {0x10, 0x1E, 0x2C};
    if (c >= '1' && c <= '9') {
        return (uint8_t)(0x02 + (c - '1'));
    }
    if (c == '0') {
        return 0x0B;
    }
    for (int r = 0; r < 3; r++) {
        const char *at = strchr(rows[r], c);
        if (at != NULL) {
            return (uint8_t)(first[r] + (at - rows[r]));
        }
    }
    exit(98);
}

// Each character a step, from *step on.
static void type_text(int *step, const char *s)
{
    for (; *s != '\0'; s++) {
        key((*step)++, scan_of(*s));
    }
}

static void button(int step, uint8_t which, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, which, x, y, 0};
    push(step, in);
}

// A left click: press and release in one step.
static void click(int step, int16_t x, int16_t y)
{
    button(step, 0, true, x, y);
    button(step, 0, false, x, y);
}

// A double click: its four events in one step.
static void dclick(int step, int16_t x, int16_t y)
{
    click(step, x, y);
    click(step, x, y);
}

static void move(int step, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    push(step, in);
}

static void snap(int step, int slot)
{
    snaps[slot].taken = false;
    act_new(step, A_SNAP)->slot = slot;
}

static void probe(int step, int slot)
{
    snaps[slot].taken = false;
    act_new(step, A_PROBE)->slot = slot;
}

static void set_text(int step, const char *text) { act_new(step, A_SET)->text = text; }

// ------------------------------------------------------------------------------ the start

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// Every module at its program image, virtual time at 0 with the observer.
static bool run_start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    tick_set_pause_box(NULL);
    draw_reset();
    draw_test_fail_alloc(0);
    files_reset();
    files_set_places(NULL);
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    events_subscribe(on_event, NULL);
    log_n = 0;
    acts_n = 0;
    opened = false;
    memset(snaps, 0, sizeof snaps);
    return true;
}

// The case's folders from nothing (the save folder and the current game), the sandbox the
// installation, lib_init(3), the identity fonts, ref and the target filled with the pattern, the
// GUI colours, g_save_buffer the static block of EEh.
static bool run_setup(const char *name)
{
    if (!run_start()) {
        return false;
    }
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, name);
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.save) || !host_make_dirs(fx.current) ||
        !content_set_installation(game_dir())) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    lib_init(3);
    shutdown_init();
    fonts_identity();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (ref == NULL || tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    fill_spat(tgt);
    g_gui_color_light = LIGHT;
    g_gui_color_face = FACE;
    g_gui_color_dark = DARK;
    memset(save_block, 0xEE, sizeof save_block);
    g_save_buffer = save_block;
    return true;
}

#define RUN_CASE(name, fill)                                                                       \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's FILEREQ.BTN");    \
        }                                                                                          \
        ASSERT_TRUE(run_setup(name));                                                              \
        ASSERT_TRUE(fill);                                                                         \
    } while (0)

// The folders of the plan (F1-F6 and PT-6's nest), in the case's save folder.
static bool f1(void) { return ld1_fill(); }
static bool f2(bool zz) { return saves_n("S", 0, 20, false) && (!zz || folder_at(fx.save, "ZZ")); }
static bool f3(void) { return true; }
static bool f4(void)
{
    return folder_at(fx.save, "!A") && folder_at(fx.save, "AB") && folder_at(fx.save, "AB/!A") &&
           folder_at(fx.save, "AB/AB");
}
static bool f5(void) { return saves_n("S", 0, 76, false) && folders_n("F", 10); }
static bool f6(void)
{
    return save_at(fx.save, "SAVE~") && save_at(fx.save, "GAM~12") && folder_at(fx.save, "DIR~");
}
static bool f_nest(void)
{
    return folder_at(fx.save, "ABCDEFGH/ABCDEFGH/ABCDEFGH/ABCDEFGH/ABCDEFGH/ABCDEFGH");
}

// ------------------------------------------------------------------------------- the run

typedef struct RunOut {
    int16_t result;
    char path[FILEREQ_PATH_SIZE];
    bool guards, live;
} RunOut;

static RunOut R;

// filereq_run(in, "*.gsf", title, flags, x, y) on a guarded path with exact copies of the pattern
// and title, the acts scheduled before it; the acts are dropped after it.
static int16_t run_full(const char *in, uint16_t flags, int16_t x, int16_t y, const char *title)
{
    memset(&R, 0, sizeof R);
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    char *buf = guarded_new(in);
    char *pat = dup_exact("*.gsf");
    char *tit = dup_exact(title);
    if (buf == NULL || pat == NULL || tit == NULL) {
        exit(98);
    }
    opened = false;
    size_t live = mem_test_live();
    R.result = filereq_run(buf, pat, tit, flags, x, y);
    R.live = mem_test_live() == live;
    R.guards = guards_intact(buf) && memchr(buf, 0, FILEREQ_PATH_SIZE) != NULL;
    if (R.guards) {
        snprintf(R.path, sizeof R.path, "%s", buf);
    }
    if (!R.live) {
        fprintf(stderr, "blocks: %zu before, %zu after\n", live, mem_test_live());
    }
    free(buf);
    free(pat);
    free(tit);
    acts_n = 0;
    return R.result;
}

static int16_t run(const char *in, uint16_t flags) { return run_full(in, flags, BX, BY, "LOAD"); }

// The result and the caller's path, the guards and the blocks.
#define EXPECT_RUN(want_result, want_path)                                                         \
    do {                                                                                           \
        EXPECT_EQ(N(want_result), N(R.result));                                                    \
        EXPECT_STREQ((want_path), R.path);                                                         \
        EXPECT_TRUE(R.guards);                                                                     \
        EXPECT_TRUE(R.live);                                                                       \
    } while (0)

// A run that returns a file: the expected path asserted non-empty first.
#define EXPECT_FILE(want_path)                                                                     \
    do {                                                                                           \
        ASSERT_NE(N(0), N(strlen(want_path)));                                                     \
        EXPECT_RUN(1, (want_path));                                                                \
    } while (0)

// ------------------------------------------------------------------------------ the pictures

// The plan's rows, as items.
static char *const LD1[] = {"..PARENT", "ART (DIR)", "SUB (DIR)", "CON.GSF", "S1.GSF", "S2.GSF"};
static char *const SUB_ROWS[] = {"..PARENT", "INNER (DIR)", "T1.GSF", "T2.GSF"};
static char *const ROOT_ROWS[] = {"SPELLJAM (DIR)"};
static char *const PARENT_ROWS[] = {"..PARENT"};
static char *const F6_ROWS[] = {"..PARENT", "DIR~ (DIR)", "GAM~12.GSF", "SAVE~.GSF"};

static char *f2_rows[22];
static char f2_text[22][16];

// F2's rows (with ZZ: 22; without: 21).
static char *const *f2_items(bool zz)
{
    int n = 0;
    snprintf(f2_text[n++], sizeof f2_text[0], "..PARENT");
    if (zz) {
        snprintf(f2_text[n++], sizeof f2_text[0], "ZZ (DIR)");
    }
    for (int i = 0; i < 20; i++) {
        snprintf(f2_text[n++], sizeof f2_text[0], "S%02d.GSF", i);
    }
    for (int i = 0; i < n; i++) {
        f2_rows[i] = f2_text[i];
    }
    return f2_rows;
}

// The doc's list at (x + 6, y + 14), 80 x 80, face, with its record: colours 1Eh, 1, 14h, 4, bar
// 1Eh, rows of 8 px, font 1; count 0 has items[0] NULL.
static void ref_list_gadget(GADGET *g, GUI_LIST *lr, char **items, int16_t *mark, int16_t x,
                            int16_t y, int16_t count, int16_t current, int16_t top)
{
    memset(lr, 0, sizeof *lr);
    lr->color = 0x1E;
    lr->color_marked = 1;
    lr->color_current = 0x14;
    lr->color_current_marked = 4;
    lr->bar_color = 0x1E;
    lr->row_height = 8;
    lr->count = count;
    lr->top = top;
    lr->current = current;
    lr->font = 1;
    lr->marks = mark;
    lr->items = items;
    memset(g, 0, sizeof *g);
    g->id = 0x3E9;
    g->type = 4;
    g->x = (int16_t)(x + 6);
    g->y = (int16_t)(y + 14);
    g->w = 80;
    g->h = 80;
    g->color = FACE;
    g->data = lr;
}

static void ref_slider_gadget(GADGET *g, GUI_SLIDER *sr, int16_t x, int16_t y, int16_t ks,
                              int16_t ke)
{
    memset(sr, 0, sizeof *sr);
    sr->min = 0;
    sr->max = 79;
    sr->knob_start = ks;
    sr->knob_end = ke;
    memset(g, 0, sizeof *g);
    g->id = 0x3EA;
    g->type = 2;
    g->x = (int16_t)(x + 93);
    g->y = (int16_t)(y + 14);
    g->w = 15;
    g->h = 80;
    g->color = FACE + 2;
    g->flags = 5;
    g->data = sr;
}

// The list of rows drawn alone on ref (the pattern elsewhere).
static void ref_list(char *const *rows, int16_t count, int16_t current, int16_t top)
{
    char *items[150];
    items[0] = NULL;
    for (int i = 0; i < count; i++) {
        items[i] = rows[i];
    }
    fill_spat(ref);
    drawbuf_select(ref);
    int16_t mark = 0;
    GUI_LIST lr;
    GADGET g;
    ref_list_gadget(&g, &lr, items, &mark, BX, BY, count, current, top);
    gui_list_draw(&g);
    drawbuf_select(tgt);
}

// The slider drawn alone on ref, its track and its knob.
static void ref_slider(int16_t ks, int16_t ke)
{
    fill_spat(ref);
    drawbuf_select(ref);
    GUI_SLIDER sr;
    GADGET g;
    ref_slider_gadget(&g, &sr, BX, BY, ks, ke);
    gui_slider_draw(&g);
    drawbuf_select(tgt);
}

// The rectangle of got equal to ref's, the first difference on stderr.
static bool region_equal(const char *what, const uint8_t *got, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (got[y * W + x] != ref->bits[y * W + x]) {
                fprintf(stderr, "%s: (%d, %d) is %02Xh, want %02Xh\n", what, x, y, got[y * W + x],
                        ref->bits[y * W + x]);
                return false;
            }
        }
    }
    return true;
}

// The list's pixels (its frame included) and the slider's.
static bool list_equal(const uint8_t *got)
{
    return region_equal("list", got, BX + 5, BY + 13, BX + 86, BY + 94);
}

static bool slider_equal(const uint8_t *got)
{
    return region_equal("slider", got, BX + 92, BY + 13, BX + 108, BY + 94);
}

// The snapshot's list equal to the reference of rows (asserted non-empty first unless count 0).
#define EXPECT_LIST_IS(slot, rows, count, current, top)                                            \
    do {                                                                                           \
        ASSERT_TRUE(snaps[(slot)].taken);                                                          \
        if ((count) > 0) {                                                                         \
            ASSERT_NE(N(0), N(strlen((rows)[0])));                                                 \
        }                                                                                          \
        ref_list((rows), (int16_t)(count), (int16_t)(current), (int16_t)(top));                    \
        EXPECT_TRUE(list_equal(snaps[(slot)].pic));                                                \
    } while (0)

// The whole box as the doc's table draws it at (x, y) on ref over the pattern: the panel, its
// frame, the title, then in the normal font the chain list (current 0, top 0), slider, PATH,
// FILE and FILEREQ.BTN moved by (x + 4, y + 4).
static void ref_box(int16_t x, int16_t y, const char *title, char *const *rows, int16_t count,
                    int16_t ks, int16_t ke, const char *path_text, const char *file_text)
{
    fill_spat(ref);
    drawbuf_select(ref);
    RECT r = {(int16_t)(x + 2), (int16_t)(y + 2), (int16_t)(x + 152), (int16_t)(y + 137)};
    gfx_set_color(FACE);
    gfx_fill_rect(&r);
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = (int16_t)(x + 2);
    panel.y = (int16_t)(y + 2);
    panel.w = 151;
    panel.h = 136;
    gui_draw_frame(&panel, DARK, LIGHT, 1);
    gui_draw_title(145, (int16_t)(x + 1), (int16_t)(y + 5), title);
    font_set(g_font_normal);

    GUI_SLIDER sr;
    GADGET slider;
    ref_slider_gadget(&slider, &sr, x, y, ks, ke);
    char pbuf[FILEREQ_PATH_SIZE];
    char fbuf[21];
    snprintf(pbuf, sizeof pbuf, "%s", path_text);
    snprintf(fbuf, sizeof fbuf, "%s", file_text);
    GUI_INPUT pr = {0, 0, 65, 1, {0x0E, 4}, 1, pbuf};
    GUI_INPUT fr = {0, 0, 20, 1, {0x0E, 4}, 1, fbuf};
    GADGET pin, fin;
    memset(&pin, 0, sizeof pin);
    memset(&fin, 0, sizeof fin);
    pin.id = 0x3EB;
    pin.type = 3;
    pin.x = (int16_t)(x + 44);
    pin.y = (int16_t)(y + 104);
    pin.w = 102;
    pin.h = 11;
    pin.color = FACE;
    pin.flags = 1;
    pin.data = &pr;
    fin = pin;
    fin.id = 0x3EC;
    fin.y = (int16_t)(y + 124);
    fin.data = &fr;
    GADGET *buttons = btn_load("filereq");
    for (GADGET *g = buttons; g != NULL; g = g->next) {
        g->x = (int16_t)(g->x + x + 4);
        g->y = (int16_t)(g->y + y + 4);
    }
    char *items[8];
    for (int i = 0; i < count && i < 8; i++) {
        items[i] = rows[i];
    }
    int16_t mark = 0;
    GUI_LIST lr;
    GADGET list;
    ref_list_gadget(&list, &lr, items, &mark, x, y, count, 0, 0);
    list.next = &slider;
    slider.next = &pin;
    pin.next = &fin;
    fin.next = buttons;
    gui_draw_controls(&list);
    gui_controls_free(buttons);
    drawbuf_select(tgt);
}

static bool same_as_ref(const uint8_t *got) { return region_equal("box", got, 0, 0, W - 1, H - 1); }

static bool is_spat(const uint8_t *got)
{
    fill_spat(ref);
    return same_as_ref(got);
}

// --------------------------------------------------------------------------- OP: the opening

// OP-1: the box at (75, 16) "LOAD GAME" and at (10, 20) "SAVE GAME" on F1: the reference's panel,
// frame, title, rows (current 0), slider scaled to 6 rows (knob 0-13), PATH C:\SPELLJAM, FILE
// CON.GSF and FILEREQ.BTN moved; Q gives 0.
UTEST(filereq, OP_1_box)
{
    RUN_CASE("op1", f1());
    static const struct {
        int16_t x, y;
        const char *title;
    } at[] = {{BX, BY, "LOAD GAME"}, {10, 20, "SAVE GAME"}};
    for (size_t i = 0; i < COUNT(at); i++) {
        fill_spat(tgt);
        snap(1, 0);
        key(2, K_Q);
        run_full("", 0, at[i].x, at[i].y, at[i].title);
        EXPECT_RUN(0, "");
        ASSERT_TRUE(snaps[0].taken);
        ref_box(at[i].x, at[i].y, at[i].title, LD1, 6, 0, 13, "C:\\SPELLJAM", "CON.GSF");
        EXPECT_TRUE(same_as_ref(snaps[0].pic));
        EXPECT_TRUE(is_spat(tgt->bits));
    }
}

// OP-2: the save buffer holds the box's 161 x 141 pixels from before row by row, then EEh; after
// Q the picture is as before, the buffer all EEh, the keyboard back from the BIOS, the path "".
UTEST(filereq, OP_2_layer)
{
    RUN_CASE("op2", f1());
    snap(1, 0);
    key(2, K_Q);
    run("", 0);
    EXPECT_RUN(0, "");
    ASSERT_TRUE(snaps[0].taken);
    bool held = true;
    for (int y = 0; y < 141 && held; y++) {
        for (int x = 0; x < 161 && held; x++) {
            held = snaps[0].save[y * 161 + x] == spat(BX + x, BY + y);
        }
    }
    EXPECT_TRUE(held);
    bool rest = true;
    for (int i = 161 * 141; i < SAVE_BYTES; i++) {
        rest = rest && snaps[0].save[i] == 0xEE;
    }
    EXPECT_TRUE(rest);
    EXPECT_TRUE(is_spat(tgt->bits));
    bool all = true;
    for (int i = 0; i < SAVE_BYTES; i++) {
        all = all && save_block[i] == 0xEE;
    }
    EXPECT_TRUE(all);
    EXPECT_EQ(N(0), N(kbd_set_passthrough(-1)));
}

// OP-3: P gives PATH the keyboard (C:\SPELLJAM, 65); F gives FILE its first file after three
// directories (CON.GSF, 20); on F3 FILE is NEW.
UTEST(filereq, OP_3_fields)
{
    RUN_CASE("op3", f1());
    key(1, K_P);
    probe(2, 0);
    key(3, K_ENTER);
    key(4, K_F);
    probe(5, 1);
    key(6, K_ENTER);
    key(7, K_Q);
    run("", 0);
    EXPECT_RUN(0, "");
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0x3EB), N(snaps[0].active_id));
    EXPECT_EQ(N(1), N(snaps[0].gui_state & 1));
    EXPECT_EQ(N(65), N(snaps[0].maxlen));
    EXPECT_STREQ("C:\\SPELLJAM", snaps[0].text);
    ASSERT_TRUE(snaps[1].taken);
    EXPECT_EQ(N(0x3EC), N(snaps[1].active_id));
    EXPECT_EQ(N(20), N(snaps[1].maxlen));
    EXPECT_STREQ("CON.GSF", snaps[1].text);

    RUN_CASE("op3b", f3());
    key(1, K_F);
    probe(2, 0);
    key(3, K_ENTER);
    key(4, K_Q);
    run("", 0);
    EXPECT_RUN(0, "");
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0x3EC), N(snaps[0].active_id));
    EXPECT_STREQ("NEW", snaps[0].text);
}

// ------------------------------------------------------------------------ EX: the ways out

// EX-1: QUIT gives 0 and leaves the path, "" and a sub-folder.
UTEST(filereq, EX_1_quit)
{
    RUN_CASE("ex1", f1());
    key(1, K_Q);
    run("", 0);
    EXPECT_RUN(0, "");
    key(1, K_Q);
    run("C:\\SPELLJAM\\SUB", 0);
    EXPECT_RUN(0, "C:\\SPELLJAM\\SUB");
}

// EX-2: ESC and a right press and release give 0.
UTEST(filereq, EX_2_escape)
{
    RUN_CASE("ex2", f1());
    key(1, K_ESC);
    run("", 0);
    EXPECT_RUN(0, "");
    button(1, 1, true, 300, 190);
    button(2, 1, false, 300, 190);
    run("", 0);
    EXPECT_RUN(0, "");
}

// EX-3: OK by O and by a click on it (206, 100); from a sub-folder, its first file.
UTEST(filereq, EX_3_ok)
{
    RUN_CASE("ex3", f1());
    key(1, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\CON.gsf");
    click(1, 206, 100);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\CON.gsf");
    key(1, K_O);
    run("C:\\SPELLJAM\\SUB", 0);
    EXPECT_FILE("C:\\SPELLJAM\\SUB\\T1.gsf");
}

// ------------------------------------------------------------------------ BT: the drives

// BT-2: A:, B: and D: are no drive (GD-1.0.1 PD-11): three boxes, the path kept.
UTEST(filereq, BT_2_no_drive)
{
    RUN_CASE("bt2", f1());
    key(1, K_A);
    key(2, K_ENTER);
    key(3, K_B);
    key(4, K_ENTER);
    key(5, K_D);
    key(6, K_ENTER);
    key(7, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\CON.gsf");
    LOG_IS("box: Invalid drive", "box: Invalid drive", "box: Invalid drive");
}

// BT-3: C: by its key and by a click lists the root; OK gives C:\CON.gsf.
UTEST(filereq, BT_3_drive_c)
{
    RUN_CASE("bt3", f1());
    key(1, K_C);
    snap(2, 0);
    key(3, K_O);
    run("", 0);
    EXPECT_FILE("C:\\CON.gsf");
    EXPECT_LIST_IS(0, ROOT_ROWS, 1, 0, 0);
    click(1, 195, 48);
    key(3, K_O);
    run("", 0);
    EXPECT_FILE("C:\\CON.gsf");
    EXPECT_EQ(N(0), N(log_n));
}

// ------------------------------------------------------------------------- RW: the rows

// RW-1: the last row, a file, into FILE.
UTEST(filereq, RW_1_last_row)
{
    RUN_CASE("rw1", f1());
    int s = 1;
    for (int i = 0; i < 5; i++) {
        arrow(s++, K_DOWN);
    }
    key(s++, K_ENTER);
    key(s, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\S2.gsf");
}

// RW-2: ..PARENT at row 0 to the root, SPELLJAM back.
UTEST(filereq, RW_2_parent)
{
    RUN_CASE("rw2", f1());
    key(1, K_ENTER);
    snap(2, 0);
    key(3, K_ENTER);
    snap(4, 1);
    key(5, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\CON.gsf");
    EXPECT_LIST_IS(0, ROOT_ROWS, 1, 0, 0);
    EXPECT_LIST_IS(1, LD1, 6, 0, 0);
}

// RW-3: a directory: its rows, current 0, top 0; FILE kept.
UTEST(filereq, RW_3_directory)
{
    RUN_CASE("rw3", f1());
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    key(3, K_ENTER);
    snap(4, 0);
    key(5, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\SUB\\CON.gsf");
    EXPECT_LIST_IS(0, SUB_ROWS, 4, 0, 0);
}

// RW-4: a relist keeps top (R-4): a double click on ZZ with top 1 shows no row; a key's relist
// (the Home key) sends the list to its top.
UTEST(filereq, RW_4_top_kept)
{
    RUN_CASE("rw4", f2(true));
    int s = 1;
    for (int i = 0; i < 10; i++) {
        arrow(s++, K_DOWN);
    }
    dclick(s++, 90, 33);
    snap(s++, 0);
    key(s++, K_ENTER);
    snap(s++, 1);
    key(s, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\S00.gsf");
    EXPECT_LIST_IS(0, PARENT_ROWS, 1, 0, 1);
    EXPECT_LIST_IS(1, f2_items(true), 22, 0, 0);

    s = 1;
    for (int i = 0; i < 10; i++) {
        arrow(s++, K_DOWN);
    }
    for (int i = 0; i < 9; i++) {
        arrow(s++, K_UP);
    }
    key(s++, K_ENTER);
    snap(s++, 2);
    key(s, K_ESC);
    run("", 0);
    EXPECT_RUN(0, "");
    EXPECT_LIST_IS(2, PARENT_ROWS, 1, 0, 0);
}

// RW-5: folders sorting before '.': "!A" at row 0 entered; ". (DIR)" and ".. (DIR)" entered as
// names (GD-1.0.1 RL-1).
UTEST(filereq, RW_5_dot_rows)
{
    RUN_CASE("rw5", f4());
    key(1, K_ENTER);
    key(2, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\!A\\NEW.gsf");
    arrow(1, K_DOWN);
    key(2, K_ENTER);
    key(3, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\.\\NEW.gsf");
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    key(3, K_ENTER);
    snap(4, 0);
    key(5, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\..\\NEW.gsf");
    EXPECT_LIST_IS(0, ROOT_ROWS, 1, 0, 0);
}

// RW-6: the row bound (TA-1.0.1.7 §4.5, AD-7): from 112 characters, AB (115) is refused (OK then
// gives the 112 characters' name), "." (114) entered, "." again (116) refused.
UTEST(filereq, RW_6_row_bound)
{
    RUN_CASE("rw6", f4());
    char in[FILEREQ_PATH_SIZE];
    snprintf(in, sizeof in, "C:\\SPELLJAM\\AB");
    for (size_t i = 0; i < 49; i++) {
        memcpy(in + 14 + 2 * i, "\\.", 3);
    }
    ASSERT_EQ(N(112), N(strlen(in)));
    char want[FILEREQ_PATH_SIZE];
    snprintf(want, sizeof want, "%s\\NEW.gsf", in);
    arrow(1, K_DOWN);
    arrow(2, K_DOWN);
    arrow(3, K_DOWN);
    key(4, K_ENTER);
    key(5, K_O);
    run(in, 0);
    EXPECT_FILE(want);

    snprintf(want, sizeof want, "%s\\.\\NEW.gsf", in);
    int s = 1;
    for (int i = 0; i < 3; i++) {
        arrow(s++, K_DOWN);
    }
    key(s++, K_ENTER);
    arrow(s++, K_DOWN);
    key(s++, K_ENTER);
    arrow(s++, K_DOWN);
    key(s++, K_ENTER);
    key(s, K_O);
    run(in, 0);
    EXPECT_FILE(want);
}

// A double click on (x, y) whose last release lies at (lx, y): its four events in one step.
static void dclick_off(int step, int16_t x, int16_t y, int16_t lx)
{
    button(step, 0, true, x, y);
    button(step, 0, false, x, y);
    button(step, 0, true, x, y);
    button(step, 0, false, lx, y);
}

static uint8_t rw7_pics[2][4][W * H];

// RW-7: a double click chooses a file; a single click only moves the bar. A double click whose
// last release lies a pixel right of the list (x 162; the list ends at 161 as gui_holds takes it)
// is no click (GD-1.0.1 PD-72, TA-1.0.1.7 §4.5 The chosen row): on F1 (6 rows) and on the root's
// one row the picture after it equals the one before (FILE, PATH, the list and the knob), no box,
// and OK gives the first file; both runs twice with equal pictures (AC-31).
UTEST(filereq, RW_7_clicks)
{
    RUN_CASE("rw7", f1());
    dclick(1, 90, 65);
    key(2, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\S1.gsf");
    click(1, 90, 65);
    key(6, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\CON.gsf");
    for (int r = 0; r < 2; r++) {
        snap(1, 0);
        dclick_off(2, 90, 65, 162);
        snap(7, 1);
        key(8, K_O);
        run("", 0);
        EXPECT_FILE("C:\\SPELLJAM\\CON.gsf");
        ASSERT_TRUE(snaps[0].taken);
        ASSERT_TRUE(snaps[1].taken);
        EXPECT_LIST_IS(0, LD1, 6, 0, 0);
        ref_slider(0, 13);
        EXPECT_TRUE(slider_equal(snaps[0].pic));
        EXPECT_EQ(0, memcmp(snaps[0].pic, snaps[1].pic, sizeof snaps[0].pic));
        memcpy(rw7_pics[r][0], snaps[0].pic, sizeof rw7_pics[r][0]);
        memcpy(rw7_pics[r][1], snaps[1].pic, sizeof rw7_pics[r][1]);

        key(1, K_C);
        snap(2, 0);
        dclick_off(3, 90, 33, 162);
        snap(8, 1);
        key(9, K_O);
        run("", 0);
        EXPECT_FILE("C:\\CON.gsf");
        ASSERT_TRUE(snaps[0].taken);
        ASSERT_TRUE(snaps[1].taken);
        EXPECT_LIST_IS(0, ROOT_ROWS, 1, 0, 0);
        ref_slider(0, 79);
        EXPECT_TRUE(slider_equal(snaps[0].pic));
        EXPECT_EQ(0, memcmp(snaps[0].pic, snaps[1].pic, sizeof snaps[0].pic));
        memcpy(rw7_pics[r][2], snaps[0].pic, sizeof rw7_pics[r][2]);
        memcpy(rw7_pics[r][3], snaps[1].pic, sizeof rw7_pics[r][3]);
    }
    EXPECT_EQ(0, memcmp(rw7_pics[0], rw7_pics[1], sizeof rw7_pics[0]));
    EXPECT_EQ(N(0), N(log_n));
}

static uint8_t rw8_pics[2][2][W * H];

// RW-8: PgUp after a relist by the mouse (GD-1.0.1 PD-73): on F2 End leaves current 21, top 12;
// C: clicked relists the root keeping top 12, so the list shows no row (RL-1, TA-1.0.1.7 Q-6);
// PgUp then goes to the first row (current 0, top 0, its bar drawn) and the knob stays on its
// track (0-79); Enter chooses SPELLJAM (DIR), OK gives S00. The case twice, pictures equal (AC-31).
UTEST(filereq, RW_8_page_up_after_relist)
{
    RUN_CASE("rw8", f2(true));
    for (int r = 0; r < 2; r++) {
        arrow(1, K_END);
        click(2, 195, 48);
        snap(7, 0);
        arrow(8, K_PGUP);
        snap(9, 1);
        key(10, K_ENTER);
        key(11, K_O);
        run("", 0);
        EXPECT_FILE("C:\\SPELLJAM\\S00.gsf");
        EXPECT_LIST_IS(0, ROOT_ROWS, 1, 0, 12);
        EXPECT_LIST_IS(1, ROOT_ROWS, 1, 0, 0);
        ref_slider(0, 79);
        EXPECT_TRUE(slider_equal(snaps[1].pic));
        memcpy(rw8_pics[r][0], snaps[0].pic, sizeof rw8_pics[r][0]);
        memcpy(rw8_pics[r][1], snaps[1].pic, sizeof rw8_pics[r][1]);
    }
    EXPECT_EQ(0, memcmp(rw8_pics[0], rw8_pics[1], sizeof rw8_pics[0]));
    EXPECT_EQ(N(0), N(log_n));
}

// -------------------------------------------------------------------------- SL: the slider

// SL-1: a click on the track below the knob moves it by its length (10-20) and the list to row
// 3; the slider's own id skips the sync.
UTEST(filereq, SL_1_track_click)
{
    RUN_CASE("sl1", f2(false));
    click(1, 175, 100);
    snap(6, 0);
    key(7, K_ENTER);
    key(8, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\S02.gsf");
    ASSERT_TRUE(snaps[0].taken);
    ref_slider(10, 20);
    EXPECT_TRUE(slider_equal(snaps[0].pic));
    EXPECT_LIST_IS(0, f2_items(false), 21, 3, 0);
}

// SL-2: a drag of the knob to the track's end ends at the release with End sent.
UTEST(filereq, SL_2_drag)
{
    RUN_CASE("sl2", f2(false));
    button(1, 0, true, 175, 34);
    move(4, 175, 150);
    button(7, 0, false, 175, 150);
    key(10, K_ENTER);
    key(11, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\S19.gsf");
}

// SL-3: 86 rows divide the scale (count > 79, no fatal): End puts the knob at 69-79 and gives the
// 75th file; 21 rows: 60-70.
UTEST(filereq, SL_3_scale)
{
    RUN_CASE("sl3", f5());
    arrow(1, K_END);
    snap(2, 0);
    key(3, K_ENTER);
    key(4, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\S74.gsf");
    ASSERT_TRUE(snaps[0].taken);
    ref_slider(69, 79);
    EXPECT_TRUE(slider_equal(snaps[0].pic));

    RUN_CASE("sl3b", f2(false));
    arrow(1, K_END);
    snap(2, 0);
    key(3, K_ESC);
    run("", 0);
    EXPECT_RUN(0, "");
    ASSERT_TRUE(snaps[0].taken);
    ref_slider(60, 70);
    EXPECT_TRUE(slider_equal(snaps[0].pic));
}

// ------------------------------------------------------------------------------ PT: PATH

// PT-1: a committed PATH relists; ESC, and a right release, then give 1 with the path unchanged
// (the kept quirk).
UTEST(filereq, PT_1_commit_then_escape)
{
    RUN_CASE("pt1", f1());
    key(1, K_P);
    key(2, K_ENTER);
    snap(3, 0);
    key(4, K_ESC);
    run("", 0);
    EXPECT_RUN(1, "");
    EXPECT_LIST_IS(0, LD1, 6, 0, 0);
    key(1, K_P);
    key(2, K_ENTER);
    button(3, 1, false, 300, 190);
    run("", 0);
    EXPECT_RUN(1, "");
}

// PT-2: an invalid path's box gives PATH the keyboard back; a valid one is listed.
UTEST(filereq, PT_2_invalid)
{
    RUN_CASE("pt2", f1());
    key(1, K_P);
    set_text(2, "C:\\SPELLJAM\\TOOLONGNAME");
    key(3, K_ENTER);
    key(4, K_ENTER);
    probe(5, 0);
    set_text(6, "C:\\SPELLJAM\\SUB");
    key(7, K_ENTER);
    key(8, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\SUB\\CON.gsf");
    LOG_IS("box: Invalid path name");
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0x3EB), N(snaps[0].active_id));
    EXPECT_EQ(N(1), N(snaps[0].gui_state & 1));
}

// PT-3: paths files_access does not find: a missing folder, one beside SPELLJAM, a device's name
// and a path through it; each box gives PATH the keyboard back.
UTEST(filereq, PT_3_not_found)
{
    static const char *const paths[] = {"C:\\SPELLJAM\\NOPE", "C:\\OTHER", "C:\\SPELLJAM\\CON",
                                        "C:\\SPELLJAM\\CON\\SUB"};
    RUN_CASE("pt3", f1());
    key(1, K_P);
    for (int i = 0; i < 4; i++) {
        set_text(2 + 4 * i, paths[i]);
        key(3 + 4 * i, K_ENTER);
        key(4 + 4 * i, K_ENTER);
        probe(5 + 4 * i, i);
    }
    set_text(18, "C:\\SPELLJAM");
    key(19, K_ENTER);
    key(20, K_Q);
    run("", 0);
    EXPECT_RUN(0, "");
    LOG_IS("box: Path not found", "box: Path not found", "box: Path not found",
           "box: Path not found");
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(snaps[i].taken);
        EXPECT_EQ(N(0x3EB), N(snaps[i].active_id));
        EXPECT_EQ(N(1), N(snaps[i].gui_state & 1));
    }
}

// PT-4: a new drive letter is checked (a failure clears the result word, no keyboard back); the
// same letter is not; a changed one is upper-cased; a path without a drive checks none.
UTEST(filereq, PT_4_drive_letter)
{
    RUN_CASE("pt4", f1());
    key(1, K_P);
    set_text(2, "A:");
    key(3, K_ENTER);
    key(4, K_ENTER);
    probe(5, 0);
    key(6, K_ESC);
    run("", 0);
    EXPECT_RUN(0, "");
    LOG_IS("box: Invalid drive");
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0), N(snaps[0].gui_state));

    log_n = 0;
    key(1, K_P);
    set_text(2, "A:");
    key(3, K_ENTER);
    key(4, K_ENTER);
    key(5, K_P);
    key(6, K_ENTER);
    key(7, K_ENTER);
    set_text(8, "c:\\spelljam\\sub");
    key(9, K_ENTER);
    key(10, K_O);
    run("", 0);
    EXPECT_FILE("C:\\spelljam\\sub\\CON.gsf");
    LOG_IS("box: Invalid drive", "box: Path not found");

    log_n = 0;
    key(1, K_P);
    set_text(2, "A:");
    key(3, K_ENTER);
    key(4, K_ENTER);
    key(5, K_P);
    key(6, K_ENTER);
    key(7, K_ENTER);
    set_text(8, "c:\\spelljam\\sub");
    key(9, K_ENTER);
    key(10, K_P);
    set_text(11, "\\SPELLJAM");
    key(12, K_ENTER);
    key(13, K_O);
    run("", 0);
    EXPECT_FILE("\\SPELLJAM\\CON.gsf");
    LOG_IS("box: Invalid drive", "box: Path not found");
}

// PT-5: a PATH naming a save lists nothing: "None" in color (1Eh, no 14h), after a listing with
// rows and after the empty one, twice alike (GD-1.0.1 PD-71, AC-31).
UTEST(filereq, PT_5_empty_list)
{
    RUN_CASE("pt5", f1());
    static uint8_t pics[4][W * H];
    for (int k = 0; k < 2; k++) {
        key(1, K_P);
        set_text(2, "C:\\SPELLJAM\\S1.GSF");
        key(3, K_ENTER);
        snap(4, 0);
        key(5, K_P);
        key(6, K_ENTER);
        snap(7, 1);
        key(8, K_Q);
        run("", 0);
        EXPECT_RUN(0, "");
        ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
        memcpy(pics[2 * k], snaps[0].pic, sizeof pics[0]);
        memcpy(pics[2 * k + 1], snaps[1].pic, sizeof pics[0]);
    }
    ref_list(NULL, 0, 0, 0);
    int c1e = 0;
    int c14 = 0;
    for (int y = BY + 14; y < BY + 94; y++) {
        for (int x = BX + 6; x < BX + 86; x++) {
            c1e += ref->bits[y * W + x] == 0x1E;
            c14 += ref->bits[y * W + x] == 0x14;
        }
    }
    EXPECT_GT(N(c1e), N(0));
    EXPECT_EQ(N(0), N(c14));
    for (int i = 0; i < 4; i++) {
        EXPECT_TRUE(list_equal(pics[i]));
    }
}

// PT-6: a PATH of 65 characters through six folders, and the full name past it (GD-1.0.1 PD-22).
UTEST(filereq, PT_6_long_path)
{
    RUN_CASE("pt6", f_nest());
    static const char path65[] =
        "C:\\SPELLJAM\\ABCDEFGH\\ABCDEFGH\\ABCDEFGH\\ABCDEFGH\\ABCDEFGH\\ABCDEFGH";
    ASSERT_EQ(N(65), N(strlen(path65)));
    char want[FILEREQ_PATH_SIZE];
    snprintf(want, sizeof want, "%s\\NEW.gsf", path65);
    key(1, K_P);
    set_text(2, path65);
    key(3, K_ENTER);
    key(4, K_O);
    run("", 0);
    EXPECT_FILE(want);
}

// ------------------------------------------------------------------------------ FL: FILE

// FL-1: a typed name committed by Enter, and by ESC while edited, upper-cased.
UTEST(filereq, FL_1_typed)
{
    RUN_CASE("fl1", f1());
    static const uint8_t ends[] = {K_ENTER, K_ESC};
    for (size_t i = 0; i < COUNT(ends); i++) {
        int s = 1;
        key(s++, K_F);
        ctrl_x(s++);
        type_text(&s, "s9");
        key(s++, ends[i]);
        key(s, K_O);
        run("", 0);
        EXPECT_FILE("C:\\SPELLJAM\\S9.gsf");
    }
}

// FL-2: a name of 9 characters before '.' is refused, FILE keeps the keyboard; then A.
UTEST(filereq, FL_2_invalid)
{
    RUN_CASE("fl2", f1());
    int s = 1;
    key(s++, K_F);
    ctrl_x(s++);
    type_text(&s, "abcdefghi");
    key(s++, K_ENTER);
    key(s++, K_ENTER);
    probe(s++, 0);
    ctrl_x(s++);
    type_text(&s, "a");
    key(s++, K_ENTER);
    key(s, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\A.gsf");
    LOG_IS("box: Invalid file name");
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(N(0x3EC), N(snaps[0].active_id));
}

// FL-3: 16 letters, then 21 (FILE holds 20), each refused with PATH intact (GD-1.0.1 PD-22).
UTEST(filereq, FL_3_long_names)
{
    RUN_CASE("fl3", f1());
    int s = 1;
    key(s++, K_F);
    ctrl_x(s++);
    type_text(&s, "abcdefghijklmnop");
    probe(s++, 0);
    key(s++, K_ENTER);
    key(s++, K_ENTER);
    ctrl_x(s++);
    type_text(&s, "abcdefghijklmnopqrstu");
    probe(s++, 1);
    key(s++, K_ENTER);
    key(s++, K_ENTER);
    ctrl_x(s++);
    type_text(&s, "b");
    key(s++, K_ENTER);
    key(s, K_O);
    run("", 0);
    EXPECT_FILE("C:\\SPELLJAM\\B.gsf");
    LOG_IS("box: Invalid file name", "box: Invalid file name");
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_STREQ("abcdefghijklmnop", snaps[0].text);
    EXPECT_STREQ("abcdefghijklmnopqrst", snaps[1].text);
}

// ------------------------------------------------------------------------------ OK: the flags

// A FILE of text set and committed from step 1 on; the next step returned.
static int file_set(const char *text)
{
    key(1, K_F);
    set_text(2, text);
    key(3, K_ENTER);
    return 4;
}

// OK-1: flags 1: an existing file is taken; a missing one is "FILE NOT FOUND" and stays.
UTEST(filereq, OK_1_must_exist)
{
    RUN_CASE("ok1", f1());
    key(1, K_O);
    run("", 1);
    EXPECT_FILE("C:\\SPELLJAM\\CON.gsf");
    int s = file_set("S9");
    key(s++, K_O);
    key(s++, K_ENTER);
    key(s, K_Q);
    run("", 1);
    EXPECT_RUN(0, "");
    LOG_IS("box: FILE NOT FOUND");
}

// OK-2: flags 2: an existing file asks (OK takes it, NO stays); a missing one does not.
UTEST(filereq, OK_2_overwrite)
{
    RUN_CASE("ok2", f1());
    key(1, K_O);
    key(2, K_ENTER);
    run("", 2);
    EXPECT_FILE("C:\\SPELLJAM\\CON.gsf");
    key(1, K_O);
    key(2, K_ESC);
    key(3, K_Q);
    run("", 2);
    EXPECT_RUN(0, "");
    int s = file_set("S9");
    key(s++, K_O);
    key(s + 1, K_ESC); // unread: no box opens
    run("", 2);
    EXPECT_FILE("C:\\SPELLJAM\\S9.gsf");
    EXPECT_EQ(N(0), N(log_n));
}

// OK-3: names the checks pass and the namespace refuses (GD-1.0.1 RL-20, PD-70): with flags 1 on
// F1 CON is found and the rest are not; on F3 none is; with flags 2 on F3 each is taken.
UTEST(filereq, OK_3_names)
{
    static const char *const names[] = {"CON", "A;B", "A.B.C", ".ABC"};
    static const char *const fulls[] = {"C:\\SPELLJAM\\CON.gsf", "C:\\SPELLJAM\\A;B.gsf",
                                        "C:\\SPELLJAM\\A.B.gsf", "C:\\SPELLJAM\\.gsf"};
    RUN_CASE("ok3", f1());
    for (int i = 0; i < 4; i++) {
        int s = file_set(names[i]);
        key(s++, K_O);
        if (i > 0) {
            key(s++, K_ENTER);
            key(s, K_Q);
        }
        run("", 1);
        if (i == 0) {
            EXPECT_FILE(fulls[0]);
        } else {
            EXPECT_RUN(0, "");
        }
    }
    LOG_IS("box: FILE NOT FOUND", "box: FILE NOT FOUND", "box: FILE NOT FOUND");

    RUN_CASE("ok3b", f3());
    for (int i = 0; i < 4; i++) {
        int s = file_set(names[i]);
        key(s++, K_O);
        key(s++, K_ENTER);
        key(s, K_Q);
        run("", 1);
        EXPECT_RUN(0, "");
    }
    LOG_IS("box: FILE NOT FOUND", "box: FILE NOT FOUND", "box: FILE NOT FOUND",
           "box: FILE NOT FOUND");
    log_n = 0;
    for (int i = 0; i < 4; i++) {
        int s = file_set(names[i]);
        key(s, K_O);
        run("", 2);
        EXPECT_FILE(fulls[i]);
    }
    EXPECT_EQ(N(0), N(log_n));
}

// OK-4: a save aimed at the root: no question (GD-1.0.1 PD-10), and not found with flags 1.
UTEST(filereq, OK_4_root)
{
    RUN_CASE("ok4", f1());
    key(1, K_C);
    key(2, K_O);
    run("", 2);
    EXPECT_FILE("C:\\CON.gsf");
    EXPECT_EQ(N(0), N(log_n));
    key(1, K_C);
    key(2, K_O);
    key(3, K_ENTER);
    key(4, K_Q);
    run("", 1);
    EXPECT_RUN(0, "");
    LOG_IS("box: FILE NOT FOUND");
}

// OK-5: a full name from a path ending in '\' gets no second one; one from "A:" gets one.
UTEST(filereq, OK_5_backslash)
{
    RUN_CASE("ok5", f1());
    key(1, K_P);
    set_text(2, "A:\\");
    key(3, K_ENTER);
    key(4, K_ENTER);
    key(5, K_O);
    run("", 2);
    EXPECT_FILE("A:\\CON.gsf");
    LOG_IS("box: Invalid drive");
    key(1, K_P);
    set_text(2, "A:");
    key(3, K_ENTER);
    key(4, K_ENTER);
    key(5, K_O);
    run("", 2);
    EXPECT_FILE("A:\\CON.gsf");
}

// QK-3: OK's refusals clear the result word (R-3): after a committed PATH, ESC then gives 0.
UTEST(filereq, QK_3_ok_clears)
{
    RUN_CASE("qk3", f1());
    int s = file_set("S9");
    key(s++, K_P);
    key(s++, K_ENTER);
    key(s++, K_O);
    key(s++, K_ENTER);
    key(s, K_ESC);
    run("", 1);
    EXPECT_RUN(0, "");
    LOG_IS("box: FILE NOT FOUND");
    key(1, K_P);
    key(2, K_ENTER);
    key(3, K_O);
    key(4, K_ESC);
    key(5, K_ESC);
    run("", 2);
    EXPECT_RUN(0, "");
}

// ------------------------------------------------------------------------------- RN: the rows

// RN-1: rows with '~' draw to their string's end, twice alike (GD-1.0.1 PD-62, AC-31).
UTEST(filereq, RN_1_tilde_rows)
{
    RUN_CASE("rn1", f6());
    static uint8_t pics[2][W * H];
    for (int k = 0; k < 2; k++) {
        snap(1, 0);
        key(2, K_ESC);
        run("", 0);
        EXPECT_RUN(0, "");
        ASSERT_TRUE(snaps[0].taken);
        memcpy(pics[k], snaps[0].pic, sizeof pics[0]);
    }
    ASSERT_NE(N(0), N(strlen(F6_ROWS[3])));
    ref_list(F6_ROWS, 4, 0, 0);
    EXPECT_TRUE(list_equal(pics[0]));
    EXPECT_TRUE(list_equal(pics[1]));
}

#ifdef SJPORT_TRACE

// TRC-2: filereq_run's row before filereq_list_dir's; filereq_path_valid once, after the failed
// drive check; no row for the drive checks (layer platform).
UTEST(filereq, TRC_2_run)
{
    RUN_CASE("trc2", f1());
    char dir[PATH_LEN];
    join(dir, fx.root, "trace");
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    key(1, K_P);
    set_text(2, "A:");
    key(3, K_ENTER);
    key(4, K_ENTER);
    key(5, K_Q);
    run("", 0);
    EXPECT_RUN(0, "");
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    join(path, dir, "functions.tsv");
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    long calls = 0;
    long rank_run = 0;
    long rank_list = 0;
    EXPECT_TRUE(trace_row(text, "filereq_run", &calls, &rank_run));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_TRUE(trace_row(text, "filereq_list_dir", &calls, &rank_list));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_LT(N(rank_run), N(rank_list));
    EXPECT_TRUE(trace_row(text, "filereq_path_valid", &calls, &rank_list));
    EXPECT_EQ(N(1), N(calls));
    EXPECT_FALSE(trace_row(text, "filereq_drive_exists", &calls, &rank_list));
    EXPECT_FALSE(trace_row(text, "filereq_drive_ready", &calls, &rank_list));
    host_free(text);
}

#endif

#endif
// ------------------------------------------------------------------------ exit paths (CTest)

#ifdef SPACE_FILEREQ_EXITS

// Each case ends the process: CTest checks its exit code and its stderr (tests/CMakeLists.txt).
// 99 means the exit did not come; 98 a broken fixture. Each first lists its folder unfailed and
// checks the count, so the failure it arms is the one named.
static void exit_list(int16_t want, int fail)
{
    if (list("C:\\SPELLJAM", "*.gsf") != want || L.why[0] != '\0') {
        exit(98);
    }
    mem_test_fail_alloc(fail);
    char *buf = guarded_new("C:\\SPELLJAM");
    static char *names[ENTRIES];
    static uint8_t kinds[ENTRIES];
    if (buf == NULL) {
        exit(98);
    }
    (void)filereq_list_dir(buf, names, kinds, "*.gsf");
    exit(99);
}

// X-1: the first file's block (AD-9 (a)).
UTEST(filereq_exit, X_1_first_file)
{
    (void)utest_result;
    if (!setup("x1") || !save_at(fx.save, "S1") || !save_at(fx.save, "S2")) {
        exit(98);
    }
    exit_list(3, 1);
}

// X-2: the second file's block: error_exit(16Ah).
UTEST(filereq_exit, X_2_second_file)
{
    (void)utest_result;
    if (!setup("x2") || !save_at(fx.save, "S1") || !save_at(fx.save, "S2")) {
        exit(98);
    }
    exit_list(3, 2);
}

// X-3: the first directory's block, ".", from findfirst (AD-9 (a)).
UTEST(filereq_exit, X_3_first_directory)
{
    (void)utest_result;
    if (!setup("x3") || !folder_at(fx.save, "SUB")) {
        exit(98);
    }
    exit_list(2, 1);
}

// X-4: the second directory's block, "..": error_exit(18Bh).
UTEST(filereq_exit, X_4_second_directory)
{
    (void)utest_result;
    if (!setup("x4") || !folder_at(fx.save, "SUB")) {
        exit(98);
    }
    exit_list(2, 2);
}

// X-5: the second pass's first entry a file: "." comes from the loop, error_exit(18Bh).
UTEST(filereq_exit, X_5_loop_first_directory)
{
    (void)utest_result;
    if (!setup("x5") || !save_at(fx.save, "!A") || !folder_at(fx.save, "SUB")) {
        exit(98);
    }
    exit_list(3, 2);
}

// [DR-1.0.1 #189] X-6: an installation without FILEREQ.BTN: the spill, the layer, the listing, the
// panel and the title need no installation file, so btn_load's open is the first fatal, C2's
// FATAL_FILE (R-9), before error_exit(253h) could be reached.
UTEST(filereq_exit, X_6_no_filereq_btn)
{
    (void)utest_result;
    if (!host_init(true) || !setup("x6")) {
        exit(98);
    }
    fonts_identity();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    drawbuf_select(tgt);
    fill_spat(tgt);
    memset(save_block, 0xEE, sizeof save_block);
    g_save_buffer = save_block;
    char *buf = guarded_new("");
    if (buf == NULL) {
        exit(98);
    }
    fprintf(stderr, "X-6 ok\n");
    (void)filereq_run(buf, "*.gsf", "LOAD GAME", 0, BX, BY);
    fprintf(stderr, "returned\n");
    exit(99);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_filereq: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
