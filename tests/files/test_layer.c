// [DR-1.0.1 #57] files.layer (TA-1.0.1.2 §4.4.2-§4.4.5, §8, AD-2, AD-3, AD-4, AD-7, AD-13 (a), (d),
// (e), AD-16; GD-1.0.1 RL-17, RL-22, PD-26, AC-4, AC-29; coding plan CP_57 §4): engine/files'
// stores, file layer, DOS calls and hand-off store, suite layer, against the original's results
// (SJ_decomp docs/platform/files.md "Behavior", src/common/file.c, src/common/vmem_cache.c,
// src/common/game_records.c; docs/analysis/rtl.md for access, unlink and rename).
//
// Each case calls setup(<case>), which rebuilds SCRATCH/<case>: a fake installation (game, with
// ART\ITEMS.ITM of 300 patterned bytes, OFFSET.DAT and ART\1.VOC, and no 2.VOC), a save folder and
// a current game holding STR6.INV, then hands them to content_set_installation and
// files_set_places. No case reads the sandbox, the registry or the GOG folder, and nothing is
// created outside SJPORT_TEST_SCRATCH (TA-1.0.1.2 AD-11). Fixture files are written whole with
// host_save_file. A held file is opened with the C library (Windows only), as content.check does:
// "ab" so that SDL's read open fails on sharing, "rb" so that a delete fails; each hold that must
// make a read fail is checked to do so first (CP_57 R-4).
//
// The hand-off store lives for the process: handoff_list lists its named entries by exporting it
// into a fresh folder of the case; each case asserts it empty first and empties it last, so every
// entry a case makes has a hand-off name (TA-1.0.1 §4.3 rule 3). Tables are asserted non-empty
// first. reset_frees runs only with msvc-debug's CRT debug heap and skips elsewhere.
//
// Built a second time with FILES_LAYER_EXITS as test_files_layer_exits, whose layer_exit cases end
// the process through proc_fatal or error_exit; CTest runs each through tests/app/expect_exit.cmake
// and matches its stderr. main refuses to run without SDL's dummy video driver, which keeps every
// fatal's box on stderr.
//
// [DR-1.0.1 #184] TA-1.0.1.7 §4.2 (coding plan CP_184 §4 FL-1 to FL-10, D-13): a save's place is
// its stored name on the host (NAME_save.sav, NAME_save.bak) and in the hand-off store
// (NAME_SAVE.SAV), which handoff_clear unnames through the game's name; the stored_names case
// holds the rest.

// fopen, remove and getenv are the C library's; MSVC's CRT asks for its _s forms, which are not
// portable C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/content/content.h"
#include "engine/files/files.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// reset_frees: the UCRT's debug heap in msvc-debug (/MDd defines _DEBUG), not a Windows SDK
// header (CP_57 R-3).
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#define LAYER_CRTDBG 1
#else
#define LAYER_CRTDBG 0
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

#define ITEMS_SIZE 300
#define BIG_SIZE 70000

// ------------------------------------------------------------------------------------- fixture

// The case's folders.
typedef struct Fixture {
    char root[PATH_MAX_LEN];
    char game[PATH_MAX_LEN];
    char save[PATH_MAX_LEN];
    char current[PATH_MAX_LEN];
    int exports;
} Fixture;

static Fixture fx;
static uint8_t items[ITEMS_SIZE];
static uint8_t big[BIG_SIZE];
// Big enough for a read or write of the full 32-bit counts' 65,539 bytes (the counts mutant).
static uint8_t big_buf[0x20000];

static uint8_t pattern(size_t i) { return (uint8_t)(i * 7u + 3u); }

static void fill_pattern(uint8_t *buf, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        buf[i] = pattern(i);
    }
}

static void join(char out[PATH_MAX_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_MAX_LEN, "%s/%s", dir, rel);
}

// dir/rel written whole with n bytes; the folder must exist.
static bool put(const char *dir, const char *rel, const void *bytes, size_t n)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return host_save_file(path, bytes, n);
}

static bool put_text(const char *dir, const char *rel, const char *text)
{
    return put(dir, rel, text, strlen(text));
}

static bool make_dir(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return host_make_dirs(path);
}

static bool remove_file(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return remove(path) == 0;
}

// Whether dir/rel holds exactly the n bytes at bytes.
static bool holds(const char *dir, const char *rel, const void *bytes, size_t n)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    size_t size = 0;
    void *data = host_load_file(path, &size);
    bool ok = data != NULL && size == n && (n == 0 || memcmp(data, bytes, n) == 0);
    host_free(data);
    return ok;
}

static bool holds_text(const char *dir, const char *rel, const char *text)
{
    return holds(dir, rel, text, strlen(text));
}

static int kind_of(const char *dir, const char *rel, uint64_t *size)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return (int)host_path_kind(path, size);
}

// Whether host_load_file reads dir/rel.
static bool readable(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    void *data = host_load_file(path, NULL);
    host_free(data);
    return data != NULL;
}

// dir/rel opened with the C library in mode ("ab": SDL's read open fails on sharing; "rb": a delete
// fails); NULL off Windows.
static FILE *hold(const char *dir, const char *rel, const char *mode)
{
#ifdef _WIN32
    char path[PATH_MAX_LEN];
    join(path, dir, rel);
    return fopen(path, mode);
#else
    (void)dir;
    (void)rel;
    (void)mode;
    return NULL;
#endif
}

// The case's fixture (above), rebuilt from nothing.
static bool setup(const char *name)
{
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, name);
    join(fx.game, fx.root, "game");
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    fill_pattern(items, ITEMS_SIZE);
    if (!host_remove_tree(fx.root) || !make_dir(fx.game, "ART") || !host_make_dirs(fx.save) ||
        !host_make_dirs(fx.current)) {
        return false;
    }
    if (!put(fx.game, "ART/ITEMS.ITM", items, ITEMS_SIZE) ||
        !put_text(fx.game, "OFFSET.DAT", "offset") || !put_text(fx.game, "ART/1.VOC", "voc") ||
        !put_text(fx.current, "STR6.INV", "stock")) {
        return false;
    }
    if (!content_set_installation(fx.game)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    return true;
}

// ---------------------------------------------------------------------------- object helpers

// Whether f's bytes from its position to its end (at most 255) are text.
static bool rest_is(FILEOBJ *f, const char *text)
{
    char buf[256];
    memset(buf, 0, sizeof buf);
    size_t n = file_read(f, buf, (uint32_t)(sizeof buf - 1));
    return n == strlen(text) && memcmp(buf, text, n) == 0;
}

// rest_is after a seek to 0.
static bool all_is(FILEOBJ *f, const char *text)
{
    return file_seek(f, 0, 0) == 0 && rest_is(f, text);
}

// name opened with mode, text written, closed: true when every byte went.
static bool write_text(const char *name, const char *mode, const char *text)
{
    FILEOBJ *f = file_open(name, mode);
    if (f == NULL) {
        return false;
    }
    size_t n = file_write(f, text, (uint32_t)strlen(text));
    file_close(f);
    return n == strlen(text);
}

// Whether name opens for reading with exactly text.
static bool reads_text(const char *name, const char *text)
{
    FILEOBJ *f = file_open(name, "r");
    bool ok = f != NULL && rest_is(f, text);
    file_close(f);
    return ok;
}

// -------------------------------------------------------------------------- folder listings

#define NAMES_MAX 16
#define NAME_LEN 64

typedef struct Names {
    char items[NAMES_MAX][NAME_LEN];
    size_t count;
} Names;

static bool collect_name(const char *name, HostPathKind kind, void *ctx)
{
    Names *names = ctx;
    (void)kind;
    if (names->count == NAMES_MAX || strlen(name) >= NAME_LEN) {
        return false;
    }
    snprintf(names->items[names->count++], NAME_LEN, "%s", name);
    return true;
}

static int compare_names(const void *a, const void *b) { return strcmp(a, b); }

// folder's entries, sorted, joined by ' ' into out; false when it cannot be listed.
static bool list_folder(const char *folder, char *out, size_t size)
{
    Names names;
    memset(&names, 0, sizeof names);
    out[0] = '\0';
    if (!host_list_folder(folder, collect_name, &names)) {
        return false;
    }
    qsort(names.items, names.count, sizeof names.items[0], compare_names);
    for (size_t i = 0; i < names.count; i++) {
        size_t len = strlen(out);
        snprintf(out + len, size - len, "%s%s", i > 0 ? " " : "", names.items[i]);
    }
    return true;
}

// The hand-off store's named entries, exported into a fresh folder of the case and listed.
static bool handoff_list(char *out, size_t size)
{
    char folder[PATH_MAX_LEN];
    snprintf(folder, sizeof folder, "%s/handoff_%d", fx.root, fx.exports++);
    out[0] = '\0';
    return files_handoff_export(folder) && list_folder(folder, out, size);
}

static bool handoff_empty(void)
{
    char names[NAMES_MAX * NAME_LEN];
    return handoff_list(names, sizeof names) && names[0] == '\0';
}

// Unnames every named entry (each a hand-off name); true when the store then lists empty.
// [DR-1.0.1 #184] An exported <NAME>_SAVE.SAV or <NAME>_SAVE.BAK, which no name resolves to, is
// unnamed through <NAME>.GSF or <NAME>.!GS, the game's names of that entry (CP_184 D-13).
static bool handoff_clear(void)
{
    char names[NAMES_MAX * NAME_LEN];
    if (!handoff_list(names, sizeof names)) {
        return false;
    }
    const char *at = names;
    while (*at != '\0') {
        char name[NAME_LEN];
        size_t n = strcspn(at, " ");
        snprintf(name, sizeof name, "%.*s", (int)n, at);
        size_t len = strlen(name);
        if (len > 9 && strcmp(name + len - 9, "_SAVE.SAV") == 0) {
            snprintf(name + len - 9, 10, "%s", ".GSF");
        } else if (len > 9 && strcmp(name + len - 9, "_SAVE.BAK") == 0) {
            snprintf(name + len - 9, 10, "%s", ".!GS");
        }
        files_unlink(name);
        at += n;
        at += *at == ' ' ? 1 : 0;
    }
    return handoff_empty();
}

// ---------------------------------------------------------------------------------- the opens

// §4.4.2's disk modes: r and c need the file, w creates or empties it, another mode creates it
// and writes at the end; a folder, a missing folder, FILES_ROOT and unresolved names give NULL in
// every mode. A name created by w has DOS's upper-case name (AD-8). [DR-1.0.1 #184] A save's file
// is its stored name NAME_save.sav (TA-1.0.1.7 §4.2; CP_184 D-13).
UTEST(layer, modes_disk)
{
    ASSERT_TRUE(setup("modes_disk"));
    ASSERT_TRUE(handoff_empty());
    EXPECT_TRUE(file_open("NONE.GSF", "r") == NULL);
    EXPECT_TRUE(file_open("none.gsf", "c") == NULL);
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "NONE_save.sav", NULL)));

    FILEOBJ *f = file_open("s1.gsf", "w");
    ASSERT_TRUE(f != NULL);
    uint64_t size = 99;
    EXPECT_EQ(N(HOST_PATH_FILE), N(kind_of(fx.save, "S1_save.sav", &size)));
    EXPECT_EQ(N(0), N(size));
    file_close(f);
    char names[256];
    ASSERT_TRUE(list_folder(fx.save, names, sizeof names));
    EXPECT_STREQ("S1_save.sav", names); // [DR-1.0.1 #184]
    ASSERT_TRUE(put_text(fx.save, "S1_save.sav", "hello"));
    EXPECT_TRUE(reads_text("S1.GSF", "hello"));
    f = file_open("S1.GSF", "w");
    ASSERT_TRUE(f != NULL);
    size = 99;
    EXPECT_EQ(N(HOST_PATH_FILE), N(kind_of(fx.save, "S1_save.sav", &size)));
    EXPECT_EQ(N(0), N(size));
    file_close(f);

    f = file_open("S2.GSF", "x");
    ASSERT_TRUE(f != NULL);
    size = 99;
    EXPECT_EQ(N(HOST_PATH_FILE), N(kind_of(fx.save, "S2_save.sav", &size)));
    EXPECT_EQ(N(0), N(size));
    file_close(f);
    ASSERT_TRUE(put_text(fx.save, "S2_save.sav", "abc"));
    f = file_open("S2.GSF", "x");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(N(0), N(file_seek(f, 0, 0)));
    EXPECT_EQ(N(1), N(file_write(f, "d", 1)));
    EXPECT_EQ(N(4), N(file_tell(f)));
    file_close(f);
    EXPECT_TRUE(holds_text(fx.save, "S2_save.sav", "abcd"));

    ASSERT_TRUE(make_dir(fx.save, "SUB"));
    static const char *const no_file[] = {
        "C:\\SPELLJAM",
        "C:\\SPELLJAM\\SUB",
        "C:\\SPELLJAM\\NOPE\\X.GSF",
        "C:\\X.GSF",
        "C:\\",
        "D:X",
        "BAD+",
    };
    static const char *const modes[] = {"r", "c", "w", "x"};
    size_t count = sizeof no_file / sizeof no_file[0];
    ASSERT_TRUE(count > 0);
    for (size_t i = 0; i < count; i++) {
        for (size_t k = 0; k < sizeof modes / sizeof modes[0]; k++) {
            f = file_open(no_file[i], modes[k]);
            EXPECT_TRUE_MSG(f == NULL, no_file[i]);
            file_close(f);
        }
    }
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "NOPE", NULL)));
    EXPECT_EQ(N(HOST_PATH_FOLDER), N(kind_of(fx.save, "SUB", NULL)));
    EXPECT_TRUE(handoff_clear());
}

// §2's exact counts: only the low word of a count moves (a count of 10000h moves nothing), and
// the position follows the bytes moved.
UTEST(layer, counts)
{
    ASSERT_TRUE(setup("counts"));
    ASSERT_TRUE(handoff_empty());
    fill_pattern(big, BIG_SIZE);
    ASSERT_TRUE(put(fx.save, "BIG.DAT", big, BIG_SIZE));
    FILEOBJ *f = file_open("BIG.DAT", "r");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(N(BIG_SIZE), N(files_open_length(f)));
    memset(big_buf, 0, sizeof big_buf);
    EXPECT_EQ(N(2), N(file_read(f, big_buf, 0x10002u)));
    EXPECT_EQ(N(big[0]), N(big_buf[0]));
    EXPECT_EQ(N(big[1]), N(big_buf[1]));
    EXPECT_EQ(N(0), N(big_buf[2]));
    EXPECT_EQ(N(2), N(file_tell(f)));
    EXPECT_EQ(N(0), N(file_read(f, big_buf, 0x10000u)));
    EXPECT_EQ(N(0), N(big_buf[2]));
    EXPECT_EQ(N(2), N(file_tell(f)));
    memset(big_buf, 'w', sizeof big_buf);
    EXPECT_EQ(N(3), N(file_write(f, big_buf, 0x10003u)));
    EXPECT_EQ(N(5), N(file_tell(f)));
    file_close(f);
    memset(big + 2, 'w', 3);
    EXPECT_TRUE(holds(fx.save, "BIG.DAT", big, BIG_SIZE));
    EXPECT_TRUE(handoff_clear());
}

// Writes and reads through one object: a write past the end extends the file, or a hand-off entry,
// with zeros in the gap (AD-13 (e)); a read at the end or past it moves nothing; an "r" object
// writes past the end, as shop_sell appends its lines.
UTEST(layer, write_read)
{
    ASSERT_TRUE(setup("write_read"));
    ASSERT_TRUE(handoff_empty());
    FILEOBJ *f = file_open("WR.DAT", "w");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(N(6), N(file_write(f, "abcdef", 6)));
    EXPECT_TRUE(all_is(f, "abcdef"));
    EXPECT_EQ(N(0), N(file_seek(f, 10, 0)));
    EXPECT_EQ(N(1), N(file_write(f, "Z", 1)));
    static const uint8_t grown[13] = {'a', 'b', 'c', 'd', 'e', 'f', 0, 0, 0, 0, 'Z', '\r', '\n'};
    uint64_t size = 0;
    EXPECT_EQ(N(HOST_PATH_FILE), N(kind_of(fx.save, "WR.DAT", &size)));
    EXPECT_EQ(N(11), N(size));
    EXPECT_TRUE(holds(fx.save, "WR.DAT", grown, 11));
    uint8_t buf[16];
    memset(buf, 0x55, sizeof buf);
    EXPECT_EQ(N(0), N(file_seek(f, 5, 0)));
    EXPECT_EQ(N(6), N(file_read(f, buf, (uint32_t)sizeof buf)));
    EXPECT_EQ(0, memcmp(buf, grown + 5, 6));
    EXPECT_EQ(N(0), N(file_read(f, buf, (uint32_t)sizeof buf)));
    EXPECT_EQ(N(0), N(file_seek(f, 20, 0)));
    EXPECT_EQ(N(0), N(file_read(f, buf, (uint32_t)sizeof buf)));
    EXPECT_EQ(N(20), N(file_tell(f)));
    file_close(f);

    f = file_open("WR.DAT", "r");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(N(0), N(file_seek(f, 0, 2)));
    EXPECT_EQ(N(11), N(file_tell(f)));
    EXPECT_EQ(N(2), N(file_write(f, "\r\n", 2)));
    EXPECT_EQ(N(13), N(file_tell(f)));
    file_close(f);
    EXPECT_TRUE(holds(fx.save, "WR.DAT", grown, sizeof grown));

    // The hand-off store's gap (AD-13 (e)): the entry grows from 2 bytes to 7, and realloc's new
    // bytes are not zero (ASan fills them with BEh, msvc-debug's heap with CDh).
    f = file_open("CAPLOG.TMP", "w");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(N(2), N(file_write(f, "ab", 2)));
    EXPECT_EQ(N(0), N(file_seek(f, 6, 0)));
    EXPECT_EQ(N(1), N(file_write(f, "Z", 1)));
    static const uint8_t hgrown[7] = {'a', 'b', 0, 0, 0, 0, 'Z'};
    memset(buf, 0x55, sizeof buf);
    EXPECT_EQ(N(0), N(file_seek(f, 0, 0)));
    EXPECT_EQ(N(7), N(file_read(f, buf, (uint32_t)sizeof buf)));
    EXPECT_EQ(0, memcmp(buf, hgrown, sizeof hgrown));
    file_close(f);
    FILEOBJ *h = file_open("CAPLOG.TMP", "r");
    ASSERT_TRUE(h != NULL);
    memset(buf, 0x55, sizeof buf);
    EXPECT_EQ(N(7), N(file_read(h, buf, (uint32_t)sizeof buf)));
    EXPECT_EQ(0, memcmp(buf, hgrown, sizeof hgrown));
    file_close(h);
    char names[NAMES_MAX * NAME_LEN];
    ASSERT_TRUE(handoff_list(names, sizeof names));
    EXPECT_STREQ("CAPLOG.TMP", names); // [DR-1.0.1 #184]
    EXPECT_TRUE(handoff_clear());
}

// AD-4: two objects of one disk file, A having read once (its copy loaded): A reads what B wrote,
// nothing after C's emptying, a delete or a rename away, the bytes again after the rename back,
// and a written "c" object's write-back after its close.
UTEST(layer, two_objects)
{
    ASSERT_TRUE(setup("two_objects"));
    ASSERT_TRUE(handoff_empty());
    ASSERT_TRUE(put_text(fx.save, "TWO.DAT", "hello"));
    FILEOBJ *a = file_open("TWO.DAT", "r");
    ASSERT_TRUE(a != NULL);
    char buf[8];
    memset(buf, 0, sizeof buf);
    EXPECT_EQ(N(2), N(file_read(a, buf, 2)));
    EXPECT_EQ(0, memcmp(buf, "he", 2));

    FILEOBJ *b = file_open("two.dat", "r");
    ASSERT_TRUE(b != NULL);
    EXPECT_EQ(N(0), N(file_seek(b, 2, 0)));
    EXPECT_EQ(N(2), N(file_write(b, "LL", 2)));
    EXPECT_TRUE(rest_is(a, "LLo"));
    file_close(b);

    FILEOBJ *c = file_open("TWO.DAT", "w");
    ASSERT_TRUE(c != NULL);
    EXPECT_TRUE(all_is(a, ""));
    EXPECT_EQ(N(3), N(file_write(c, "new", 3)));
    file_close(c);
    EXPECT_TRUE(all_is(a, "new"));

    EXPECT_EQ(N(0), N(files_unlink("TWO.DAT")));
    EXPECT_TRUE(all_is(a, ""));
    ASSERT_TRUE(put_text(fx.save, "TWO.DAT", "again"));
    EXPECT_TRUE(all_is(a, "again"));
    EXPECT_EQ(N(0), N(files_rename("TWO.DAT", "TWO2.DAT")));
    EXPECT_TRUE(all_is(a, ""));
    EXPECT_EQ(N(0), N(files_rename("TWO2.DAT", "TWO.DAT")));
    EXPECT_TRUE(all_is(a, "again"));

    FILEOBJ *d = file_open("TWO.DAT", "c");
    ASSERT_TRUE(d != NULL);
    EXPECT_EQ(N(2), N(file_write(d, "XY", 2)));
    EXPECT_TRUE(all_is(a, "again"));
    file_close(d);
    EXPECT_TRUE(all_is(a, "XYain"));
    file_close(a);
    EXPECT_TRUE(handoff_clear());
}

// AD-4: open objects hold no host file, so another program opens the file for writing and the
// game's delete succeeds.
UTEST(layer, no_handles)
{
    ASSERT_TRUE(setup("no_handles"));
    ASSERT_TRUE(handoff_empty());
    ASSERT_TRUE(put_text(fx.save, "HELD.DAT", "bytes"));
    FILEOBJ *r = file_open("HELD.DAT", "r");
    FILEOBJ *c = file_open("HELD.DAT", "c");
    FILEOBJ *x = file_open("HELD.DAT", "x");
    ASSERT_TRUE(r != NULL && c != NULL && x != NULL);
    char buf[8];
    EXPECT_EQ(N(2), N(file_read(r, buf, 2)));
    EXPECT_EQ(N(2), N(file_read(c, buf, 2)));
    EXPECT_EQ(N(1), N(file_write(x, "!", 1)));
    char path[PATH_MAX_LEN];
    join(path, fx.save, "HELD.DAT");
    FILE *other = fopen(path, "r+b");
    EXPECT_TRUE(other != NULL);
    if (other != NULL) {
        fclose(other);
    }
    EXPECT_EQ(N(0), N(files_unlink("HELD.DAT")));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "HELD.DAT", NULL)));
    file_close(r);
    file_close(c);
    file_close(x);
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "HELD.DAT", NULL)));
    EXPECT_TRUE(handoff_clear());
}

// files_open_length (FILEOBJ +12h) of every kind of object is the length at its open, whatever
// is written later.
UTEST(layer, length_at_open)
{
    ASSERT_TRUE(setup("length_at_open"));
    ASSERT_TRUE(handoff_empty());
    ASSERT_TRUE(put_text(fx.save, "LEN.DAT", "12345"));
    FILEOBJ *r = file_open("LEN.DAT", "r");
    FILEOBJ *x = file_open("LEN.DAT", "x");
    FILEOBJ *c = file_open("LEN.DAT", "c");
    FILEOBJ *ir = file_open("ITEMS.ITM", "r");
    FILEOBJ *ic = file_open("items.itm", "c");
    FILEOBJ *hw = file_open("TEMP.GSF", "w");
    ASSERT_TRUE(r != NULL && x != NULL && c != NULL && ir != NULL && ic != NULL && hw != NULL);
    EXPECT_EQ(N(4), N(file_write(hw, "abcd", 4)));
    FILEOBJ *hr = file_open("TEMP.GSF", "r");
    FILEOBJ *hc = file_open("TEMP.GSF", "c");
    ASSERT_TRUE(hr != NULL && hc != NULL);
    EXPECT_EQ(N(5), N(files_open_length(r)));
    EXPECT_EQ(N(5), N(files_open_length(x)));
    EXPECT_EQ(N(5), N(files_open_length(c)));
    EXPECT_EQ(N(ITEMS_SIZE), N(files_open_length(ir)));
    EXPECT_EQ(N(ITEMS_SIZE), N(files_open_length(ic)));
    EXPECT_EQ(N(0), N(files_open_length(hw)));
    EXPECT_EQ(N(4), N(files_open_length(hr)));
    EXPECT_EQ(N(4), N(files_open_length(hc)));

    EXPECT_EQ(N(3), N(file_write(x, "678", 3)));
    EXPECT_EQ(N(2), N(file_write(hw, "ef", 2)));
    EXPECT_EQ(N(5), N(files_open_length(r)));
    EXPECT_EQ(N(5), N(files_open_length(x)));
    EXPECT_EQ(N(5), N(files_open_length(c)));
    EXPECT_EQ(N(0), N(files_open_length(hw)));
    EXPECT_EQ(N(4), N(files_open_length(hr)));
    EXPECT_EQ(N(4), N(files_open_length(hc)));
    FILEOBJ *w = file_open("LEN.DAT", "w");
    ASSERT_TRUE(w != NULL);
    EXPECT_EQ(N(0), N(files_open_length(w)));
    EXPECT_EQ(N(2), N(file_write(w, "zz", 2)));
    EXPECT_EQ(N(0), N(files_open_length(w)));
    EXPECT_EQ(N(5), N(files_open_length(r)));
    FILEOBJ *all[] = {r, x, c, ir, ic, hw, hr, hc, w};
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) {
        file_close(all[i]);
    }
    EXPECT_TRUE(handoff_clear());
}

// Seeks of objects that are not "c" on disk, in the installation and in the hand-off store: whence
// 0, 1 and 2 return 0; a target below 0 or above UINT32_MAX returns -1 and keeps the position;
// past the end is 0, up to UINT32_MAX; whence 2 counts from the size after another object's write.
UTEST(layer, seek_plain)
{
    ASSERT_TRUE(setup("seek_plain"));
    ASSERT_TRUE(handoff_empty());
    ASSERT_TRUE(put_text(fx.save, "SEEK.DAT", "0123456789"));
    ASSERT_TRUE(write_text("TEMP.PTY", "w", "abcdef"));
    FILEOBJ *objs[] = {file_open("SEEK.DAT", "r"), file_open("ITEMS.ITM", "r"),
                       file_open("TEMP.PTY", "r")};
    static const int32_t sizes[] = {10, ITEMS_SIZE, 6};
    size_t count = sizeof objs / sizeof objs[0];
    ASSERT_TRUE(count > 0);
    for (size_t i = 0; i < count; i++) {
        FILEOBJ *f = objs[i];
        int32_t size = sizes[i];
        ASSERT_TRUE(f != NULL);
        EXPECT_EQ(N(0), N(file_seek(f, 4, 0)));
        EXPECT_EQ(N(4), N(file_tell(f)));
        EXPECT_EQ(N(0), N(file_seek(f, 2, 1)));
        EXPECT_EQ(N(6), N(file_tell(f)));
        EXPECT_EQ(N(0), N(file_seek(f, -1, 2)));
        EXPECT_EQ(N(size - 1), N(file_tell(f)));
        EXPECT_EQ(N(-1), N(file_seek(f, -size, 1)));
        EXPECT_EQ(N(size - 1), N(file_tell(f)));
        EXPECT_EQ(N(-1), N(file_seek(f, -1, 0)));
        EXPECT_EQ(N(-1), N(file_seek(f, -size - 1, 2)));
        EXPECT_EQ(N(size - 1), N(file_tell(f)));
        EXPECT_EQ(N(0), N(file_seek(f, 5, 2)));
        EXPECT_EQ(N(size + 5), N(file_tell(f)));
        // The position is 32 bits (file_tell gives its bits signed): FFFFFFFEh, then a target of
        // 100000000h refused with the position kept, then FFFFFFFFh accepted.
        EXPECT_EQ(N(0), N(file_seek(f, INT32_MAX, 0)));
        EXPECT_EQ(N(0), N(file_seek(f, INT32_MAX, 1)));
        EXPECT_EQ(N(-2), N(file_tell(f)));
        EXPECT_EQ(N(-1), N(file_seek(f, 2, 1)));
        EXPECT_EQ(N(-2), N(file_tell(f)));
        EXPECT_EQ(N(0), N(file_seek(f, 1, 1)));
        EXPECT_EQ(N(-1), N(file_tell(f)));
    }
    ASSERT_TRUE(write_text("SEEK.DAT", "x", "AB"));
    EXPECT_EQ(N(0), N(file_seek(objs[0], 0, 2)));
    EXPECT_EQ(N(12), N(file_tell(objs[0])));
    ASSERT_TRUE(write_text("TEMP.PTY", "x", "gh"));
    EXPECT_EQ(N(0), N(file_seek(objs[2], 0, 2)));
    EXPECT_EQ(N(8), N(file_tell(objs[2])));
    for (size_t i = 0; i < count; i++) {
        file_close(objs[i]);
    }
    EXPECT_TRUE(handoff_clear());
}

// AD-3's "c" objects on disk, in the installation and in the hand-off store: reads and writes cut
// at the length; seeks to the length, from the end and to a negative position refused with the
// position kept; file_flush -1; a write-back at the close only when written, a write of 0 bytes
// included, that neither truncates nor recreates the file; a hand-off write-back into the entry.
UTEST(layer, cached)
{
    ASSERT_TRUE(setup("cached"));
    ASSERT_TRUE(handoff_empty());
    ASSERT_TRUE(put_text(fx.save, "CACHE.DAT", "0123456789"));
    ASSERT_TRUE(write_text("TEMP.SFI", "w", "0123456789"));
    FILEOBJ *objs[] = {file_open("CACHE.DAT", "c"), file_open("ITEMS.ITM", "c"),
                       file_open("TEMP.SFI", "c")};
    static const int32_t lengths[] = {10, ITEMS_SIZE, 10};
    size_t count = sizeof objs / sizeof objs[0];
    ASSERT_TRUE(count > 0);
    for (size_t i = 0; i < count; i++) {
        FILEOBJ *f = objs[i];
        int32_t len = lengths[i];
        ASSERT_TRUE(f != NULL);
        memset(big_buf, 0, 1024);
        EXPECT_EQ(N(len), N(file_read(f, big_buf, (uint32_t)len + 20)));
        EXPECT_EQ(N(len), N(file_tell(f)));
        EXPECT_EQ(N(0), N(file_read(f, big_buf, 1)));
        EXPECT_EQ(N(0), N(file_seek(f, 0, 0)));
        EXPECT_EQ(N(1), N(file_seek(f, len, 0)));
        EXPECT_EQ(N(0), N(file_tell(f)));
        EXPECT_EQ(N(1), N(file_seek(f, -1, 2)));
        EXPECT_EQ(N(1), N(file_seek(f, -len, 2)));
        EXPECT_EQ(N(0), N(file_tell(f)));
        EXPECT_EQ(N(1), N(file_seek(f, -1, 1)));
        EXPECT_EQ(N(1), N(file_seek(f, -1, 0)));
        EXPECT_EQ(N(0), N(file_tell(f)));
        EXPECT_EQ(N(0), N(file_seek(f, len - 1, 0)));
        EXPECT_EQ(N(len - 1), N(file_tell(f)));
        EXPECT_EQ(N(1), N(file_seek(f, 1, 1)));
        EXPECT_EQ(N(len - 1), N(file_tell(f)));
        EXPECT_EQ(N(-1), N(file_flush(f)));
    }
    EXPECT_EQ(N(0), N(file_seek(objs[0], 8, 0)));
    EXPECT_EQ(N(2), N(file_write(objs[0], "ABCDE", 5)));
    EXPECT_EQ(N(10), N(file_tell(objs[0])));
    EXPECT_EQ(N(0), N(file_seek(objs[2], 8, 0)));
    EXPECT_EQ(N(2), N(file_write(objs[2], "ABCDE", 5)));
    EXPECT_TRUE(holds_text(fx.save, "CACHE.DAT", "0123456789"));
    EXPECT_TRUE(reads_text("TEMP.SFI", "0123456789"));
    for (size_t i = 0; i < count; i++) {
        file_close(objs[i]);
    }
    EXPECT_TRUE(holds_text(fx.save, "CACHE.DAT", "01234567AB"));
    EXPECT_TRUE(reads_text("TEMP.SFI", "01234567AB"));
    EXPECT_TRUE(holds(fx.game, "ART/ITEMS.ITM", items, ITEMS_SIZE));

    // Unwritten: another object's bytes stay.
    ASSERT_TRUE(put_text(fx.save, "UNW.DAT", "aaaa"));
    FILEOBJ *u = file_open("UNW.DAT", "c");
    ASSERT_TRUE(u != NULL);
    EXPECT_EQ(N(4), N(file_read(u, big_buf, 8)));
    ASSERT_TRUE(write_text("UNW.DAT", "r", "bbbb"));
    file_close(u);
    EXPECT_TRUE(holds_text(fx.save, "UNW.DAT", "bbbb"));

    // Written, the file grown by another object: the write-back keeps the bytes past the length.
    ASSERT_TRUE(put_text(fx.save, "GROW.DAT", "0123456789"));
    FILEOBJ *g = file_open("GROW.DAT", "c");
    ASSERT_TRUE(g != NULL);
    EXPECT_EQ(N(1), N(file_write(g, "X", 1)));
    ASSERT_TRUE(write_text("GROW.DAT", "x", "ABCDE"));
    file_close(g);
    EXPECT_TRUE(holds_text(fx.save, "GROW.DAT", "X123456789ABCDE"));

    // A write of 0 bytes at the length still writes back.
    ASSERT_TRUE(put_text(fx.save, "ZERO.DAT", "0123456789"));
    FILEOBJ *z = file_open("ZERO.DAT", "c");
    ASSERT_TRUE(z != NULL);
    EXPECT_EQ(N(10), N(file_read(z, big_buf, 10)));
    EXPECT_EQ(N(0), N(file_write(z, "Q", 0)));
    ASSERT_TRUE(write_text("ZERO.DAT", "r", "zz"));
    EXPECT_TRUE(holds_text(fx.save, "ZERO.DAT", "zz23456789"));
    file_close(z);
    EXPECT_TRUE(holds_text(fx.save, "ZERO.DAT", "0123456789"));

    // Written, its file deleted: the close creates nothing.
    ASSERT_TRUE(put_text(fx.save, "GONE.DAT", "abc"));
    FILEOBJ *gone = file_open("GONE.DAT", "c");
    ASSERT_TRUE(gone != NULL);
    EXPECT_EQ(N(1), N(file_write(gone, "z", 1)));
    EXPECT_EQ(N(0), N(files_unlink("GONE.DAT")));
    file_close(gone);
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "GONE.DAT", NULL)));
    EXPECT_TRUE(handoff_clear());
}

// file_getc's 0FFh at the end, file_ungetc, and file_gets: the kept newline, the empty line read
// as the end, AD-13 (a)'s terminator right after the last byte read, the limit n - 1.
UTEST(layer, getc_gets)
{
    ASSERT_TRUE(setup("getc_gets"));
    ASSERT_TRUE(handoff_empty());
    static const uint8_t ab[2] = {'A', 0xFF};
    ASSERT_TRUE(put(fx.save, "GETC.DAT", ab, sizeof ab));
    FILEOBJ *f = file_open("GETC.DAT", "r");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(N('A'), N(file_getc(f)));
    EXPECT_EQ(N('q'), N(file_ungetc('q', f)));
    EXPECT_EQ(N(0), N(file_tell(f)));
    EXPECT_EQ(N('A'), N(file_getc(f)));
    EXPECT_EQ(N(0xFF), N(file_getc(f)));
    EXPECT_EQ(N(2), N(file_tell(f)));
    EXPECT_EQ(N(0xFF), N(file_getc(f)));
    EXPECT_EQ(N(2), N(file_tell(f)));
    EXPECT_EQ(N(0), N(file_seek(f, 0, 0)));
    EXPECT_EQ(N('x'), N(file_ungetc('x', f)));
    EXPECT_EQ(N(0), N(file_tell(f)));
    file_close(f);

    ASSERT_TRUE(put_text(fx.save, "GETS.DAT", "AB\n\nCD"));
    f = file_open("GETS.DAT", "r");
    ASSERT_TRUE(f != NULL);
    char line[16];
    memset(line, 0x55, sizeof line);
    EXPECT_TRUE(file_gets(f, line, 16) == line);
    EXPECT_EQ(0, memcmp(line, "AB\n", 4));
    EXPECT_EQ(N(0x55), N((unsigned char)line[4]));
    memset(line, 0x55, sizeof line);
    EXPECT_TRUE(file_gets(f, line, 16) == NULL);
    memset(line, 0x55, sizeof line);
    EXPECT_TRUE(file_gets(f, line, 16) == line);
    EXPECT_EQ(0, memcmp(line, "CD", 3));
    EXPECT_EQ(N(0x55), N((unsigned char)line[3]));
    memset(line, 0x55, sizeof line);
    EXPECT_TRUE(file_gets(f, line, 16) == NULL);
    file_close(f);

    ASSERT_TRUE(put_text(fx.save, "LIMIT.DAT", "ABCDEF\nX\r\n"));
    f = file_open("LIMIT.DAT", "r");
    ASSERT_TRUE(f != NULL);
    memset(line, 0x55, sizeof line);
    EXPECT_TRUE(file_gets(f, line, 4) == line);
    EXPECT_EQ(0, memcmp(line, "ABC", 4));
    EXPECT_EQ(N(0x55), N((unsigned char)line[4]));
    memset(line, 0x55, sizeof line);
    EXPECT_TRUE(file_gets(f, line, 16) == line);
    EXPECT_EQ(0, memcmp(line, "DEF\n", 5));
    EXPECT_EQ(N(0x55), N((unsigned char)line[5]));
    memset(line, 0x55, sizeof line);
    EXPECT_TRUE(file_gets(f, line, 16) == line);
    EXPECT_EQ(0, memcmp(line, "X\r\n", 4));
    EXPECT_EQ(N(0), N(file_seek(f, 0, 0)));
    memset(line, 0x55, sizeof line);
    EXPECT_TRUE(file_gets(f, line, 1) == NULL);
    EXPECT_EQ(N(0), N(file_tell(f)));
    EXPECT_EQ(N(0x55), N((unsigned char)line[0]));
    file_close(f);
    EXPECT_TRUE(handoff_clear());
}

// file_load: a mem_alloc block of the file's bytes, freed with mem_free; NULL with no block for a
// missing name; of a 70,000-byte file a 70,000-byte block holding the length's low word, 4,464
// bytes, the rest zero (the original's 16-bit read).
UTEST(layer, load)
{
    ASSERT_TRUE(setup("load"));
    ASSERT_TRUE(handoff_empty());
    size_t live = mem_test_live();
    uint8_t *block = file_load("ITEMS.ITM");
    ASSERT_TRUE(block != NULL);
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_EQ(0, memcmp(block, items, ITEMS_SIZE));
    mem_free(block, "ITEMS.ITM");
    EXPECT_EQ(N(live), N(mem_test_live()));

    ASSERT_TRUE(put_text(fx.save, "LOAD.DAT", "loaded"));
    block = file_load("load.dat");
    ASSERT_TRUE(block != NULL);
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_EQ(0, memcmp(block, "loaded", 6));
    mem_free(block, "load.dat");
    EXPECT_TRUE(file_load("NONE.DAT") == NULL);
    EXPECT_EQ(N(live), N(mem_test_live()));

    fill_pattern(big, BIG_SIZE);
    ASSERT_TRUE(put(fx.save, "BIG.DAT", big, BIG_SIZE));
    block = file_load("BIG.DAT");
    ASSERT_TRUE(block != NULL);
    EXPECT_EQ(N(BIG_SIZE & 0xFFFF), N(4464));
    EXPECT_EQ(0, memcmp(block, big, 4464));
    bool zero = true;
    for (size_t i = 4464; i < BIG_SIZE; i++) {
        zero = zero && block[i] == 0;
    }
    EXPECT_TRUE(zero);
    mem_free(block, "BIG.DAT");
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(handoff_clear());
}

// AD-2, AD-5: an installation object holds the whole file from its open, and every load reads the
// file at its call.
UTEST(layer, installation_reads)
{
    ASSERT_TRUE(setup("installation_reads"));
    ASSERT_TRUE(handoff_empty());
    FILEOBJ *f = file_open("items.itm", "r");
    ASSERT_TRUE(f != NULL);
    uint8_t buf[512];
    EXPECT_EQ(N(100), N(file_read(f, buf, 100)));
    ASSERT_TRUE(remove_file(fx.game, "ART/ITEMS.ITM"));
    EXPECT_EQ(N(200), N(file_read(f, buf + 100, 400)));
    EXPECT_EQ(0, memcmp(buf, items, ITEMS_SIZE));
    file_close(f);

    // Both versions have 6 bytes, so a kept first version stays inside the second block.
    ASSERT_TRUE(put_text(fx.game, "OFFSET.DAT", "first1"));
    char *one = file_load("OFFSET.DAT");
    ASSERT_TRUE(one != NULL);
    EXPECT_EQ(0, memcmp(one, "first1", 6));
    ASSERT_TRUE(put_text(fx.game, "OFFSET.DAT", "second"));
    char *two = file_load("offset.dat");
    ASSERT_TRUE(two != NULL);
    EXPECT_EQ(0, memcmp(two, "second", 6));
    mem_free(one, "OFFSET.DAT");
    mem_free(two, "offset.dat");
    EXPECT_TRUE(handoff_clear());
}

// GD:RL-22: an optional name with no file, from the start or removed since the index was built,
// opens as NULL in "r" and "c" and its caller goes on.
UTEST(layer, optional_missing)
{
    ASSERT_TRUE(setup("optional_missing"));
    ASSERT_TRUE(handoff_empty());
    EXPECT_TRUE(file_open("2.VOC", "r") == NULL);
    EXPECT_TRUE(file_open("2.voc", "c") == NULL);
    FILEOBJ *f = file_open("1.VOC", "r");
    EXPECT_TRUE(f != NULL);
    file_close(f);
    ASSERT_TRUE(remove_file(fx.game, "ART/1.VOC"));
    EXPECT_TRUE(file_open("1.VOC", "r") == NULL);
    EXPECT_TRUE(file_open("1.VOC", "c") == NULL);
    EXPECT_TRUE(handoff_clear());
}

// §4.4.3: a NULL object gets the original's results, file_read's 0 being AD-13 (d)'s; whence is
// checked only for an object; file_open of NULL arguments is NULL.
UTEST(layer, null_objects)
{
    ASSERT_TRUE(setup("null_objects"));
    ASSERT_TRUE(handoff_empty());
    char buf[8];
    memset(buf, 'k', sizeof buf);
    EXPECT_EQ(N(0), N(file_read(NULL, buf, 4)));
    EXPECT_EQ(N(0), N(file_write(NULL, buf, 4)));
    EXPECT_EQ(N(0), N(file_seek(NULL, 5, 0)));
    EXPECT_EQ(N(0), N(file_seek(NULL, 0, 7)));
    EXPECT_EQ(N(0), N(file_tell(NULL)));
    EXPECT_EQ(N(-1), N(file_flush(NULL)));
    EXPECT_EQ(N(0xFF), N(file_getc(NULL)));
    EXPECT_EQ(N('x'), N(file_ungetc('x', NULL)));
    EXPECT_TRUE(file_gets(NULL, buf, 8) == buf);
    bool kept = true;
    for (size_t i = 0; i < sizeof buf; i++) {
        kept = kept && buf[i] == 'k';
    }
    EXPECT_TRUE(kept);
    file_close(NULL);
    EXPECT_EQ(N(0), N(files_open_length(NULL)));
    EXPECT_TRUE(file_open(NULL, "r") == NULL);
    EXPECT_TRUE(file_open("S1.GSF", NULL) == NULL);
    EXPECT_TRUE(file_load(NULL) == NULL);
    FILEOBJ *f = file_open("ITEMS.ITM", "r");
    ASSERT_TRUE(f != NULL);
    EXPECT_TRUE(file_gets(f, NULL, 8) == NULL);
    EXPECT_EQ(N(0), N(file_read(f, NULL, 4)));
    EXPECT_EQ(N(0), N(file_tell(f)));
    file_close(f);
    EXPECT_TRUE(handoff_clear());
}

// ------------------------------------------------------------------------- the hand-off store

// §4.4.5's entries: "w" makes one, which a second object reads at once; "r" of a missing entry is
// NULL, another mode creates it, "w" empties it in place. save_buffer_pop's order on TEMP1.SF:
// the held entry reads on after files_unlink while the name is gone at once. A held entry renamed
// keeps its holder, which writes on into the new name.
UTEST(layer, handoff)
{
    ASSERT_TRUE(setup("handoff"));
    ASSERT_TRUE(handoff_empty());
    char names[NAMES_MAX * NAME_LEN];
    FILEOBJ *w = file_open("temp.gsf", "w");
    ASSERT_TRUE(w != NULL);
    ASSERT_TRUE(handoff_list(names, sizeof names));
    EXPECT_STREQ("TEMP_SAVE.SAV", names); // [DR-1.0.1 #184]
    EXPECT_EQ(N(3), N(file_write(w, "abc", 3)));
    FILEOBJ *r = file_open("TEMP.GSF", "r");
    ASSERT_TRUE(r != NULL);
    EXPECT_TRUE(rest_is(r, "abc"));
    EXPECT_TRUE(file_open("BOARD.CRW", "r") == NULL);
    FILEOBJ *x = file_open("BOARD.CRW", "x");
    ASSERT_TRUE(x != NULL);
    EXPECT_EQ(N(2), N(file_write(x, "bo", 2)));
    ASSERT_TRUE(handoff_list(names, sizeof names));
    EXPECT_STREQ("BOARD.CRW TEMP_SAVE.SAV", names);
    FILEOBJ *w2 = file_open("TEMP.GSF", "w");
    ASSERT_TRUE(w2 != NULL);
    EXPECT_TRUE(all_is(r, ""));
    EXPECT_EQ(N(2), N(file_write(w2, "zz", 2)));
    EXPECT_TRUE(all_is(r, "zz"));
    file_close(w);
    file_close(w2);
    file_close(r);
    file_close(x);
    EXPECT_TRUE(reads_text("BOARD.CRW", "bo"));

    ASSERT_TRUE(write_text("TEMP1.SF", "w", "0123456789"));
    FILEOBJ *pop = file_open("TEMP1.SF", "r");
    ASSERT_TRUE(pop != NULL);
    char buf[8];
    EXPECT_EQ(N(4), N(file_read(pop, buf, 4)));
    EXPECT_EQ(0, memcmp(buf, "0123", 4));
    EXPECT_EQ(N(0), N(files_unlink("TEMP1.SF")));
    EXPECT_TRUE(rest_is(pop, "456789"));
    EXPECT_TRUE(file_open("TEMP1.SF", "r") == NULL);
    EXPECT_EQ(N(-1), N(files_unlink("TEMP1.SF")));
    EXPECT_EQ(N(-1), N(files_access("TEMP1.SF", 0)));
    FILEOBJ *fresh = file_open("TEMP1.SF", "w");
    ASSERT_TRUE(fresh != NULL);
    EXPECT_EQ(N(3), N(file_write(fresh, "new", 3)));
    EXPECT_TRUE(all_is(pop, "0123456789"));
    file_close(pop);
    file_close(fresh);
    EXPECT_TRUE(reads_text("TEMP1.SF", "new"));

    FILEOBJ *tw = file_open("TTEMP.CRW", "w");
    ASSERT_TRUE(tw != NULL);
    EXPECT_EQ(N(4), N(file_write(tw, "crew", 4)));
    EXPECT_EQ(N(0), N(files_rename("TTEMP.CRW", "CAPLOG.TMP")));
    EXPECT_EQ(N(2), N(file_write(tw, "!!", 2)));
    EXPECT_TRUE(file_open("TTEMP.CRW", "r") == NULL);
    EXPECT_TRUE(reads_text("CAPLOG.TMP", "crew!!"));
    EXPECT_TRUE(all_is(tw, "crew!!"));
    file_close(tw);
    EXPECT_EQ(N(-1), N(files_rename("CAPLOG.TMP", "BOARD.CRW")));
    ASSERT_TRUE(handoff_list(names, sizeof names));
    EXPECT_STREQ("BOARD.CRW CAPLOG.TMP TEMP1.SF TEMP_SAVE.SAV", names);
    EXPECT_TRUE(handoff_clear());
}

// §4.4.5's import and export: each file directly in the folder becomes an entry under its upper-
// case name, replacing an entry of that name whose holder keeps the old bytes; the export writes
// each named entry byte for byte into a folder it makes, an empty one for an empty store, never an
// unnamed entry. An import that cannot read a file, or of a missing folder, leaves the store as it
// was; an export onto a file fails. [DR-1.0.1 #184] The host's TEMP_save.sav is the entry
// TEMP_SAVE.SAV, which the game opens as TEMP.GSF (CP_184 D-13).
UTEST(layer, import_export)
{
    ASSERT_TRUE(setup("import_export"));
    ASSERT_TRUE(handoff_empty());
    char in[PATH_MAX_LEN];
    char names[NAMES_MAX * NAME_LEN];
    join(in, fx.root, "in");
    ASSERT_TRUE(make_dir(in, "SUB"));
    ASSERT_TRUE(put_text(in, "ttemp.crw", "crew"));
    ASSERT_TRUE(put_text(in, "TEMP_save.sav", "game"));
    ASSERT_TRUE(put_text(in, "SUB/BOARD.CRW", "not imported"));
    EXPECT_TRUE(files_handoff_import(in));
    ASSERT_TRUE(handoff_list(names, sizeof names));
    EXPECT_STREQ("TEMP_SAVE.SAV TTEMP.CRW", names);
    EXPECT_TRUE(reads_text("ttemp.crw", "crew"));
    char out[PATH_MAX_LEN];
    join(out, fx.root, "out/a/b");
    EXPECT_TRUE(files_handoff_export(out));
    ASSERT_TRUE(list_folder(out, names, sizeof names));
    EXPECT_STREQ("TEMP_SAVE.SAV TTEMP.CRW", names);
    EXPECT_TRUE(holds_text(out, "TTEMP.CRW", "crew"));
    EXPECT_TRUE(holds_text(out, "TEMP_SAVE.SAV", "game"));

    FILEOBJ *held = file_open("TEMP.GSF", "r");
    ASSERT_TRUE(held != NULL);
    char in2[PATH_MAX_LEN];
    join(in2, fx.root, "in2");
    ASSERT_TRUE(host_make_dirs(in2));
    ASSERT_TRUE(put_text(in2, "temp_save.sav", "fresh"));
    EXPECT_TRUE(files_handoff_import(in2));
    EXPECT_TRUE(rest_is(held, "game"));
    EXPECT_TRUE(reads_text("TEMP.GSF", "fresh"));
    file_close(held);

    char in3[PATH_MAX_LEN];
    join(in3, fx.root, "in3");
    ASSERT_TRUE(host_make_dirs(in3));
    ASSERT_TRUE(put_text(in3, "board.crw", "b"));
    ASSERT_TRUE(put_text(in3, "temp.sfi", "s"));
    FILE *h = hold(in3, "temp.sfi", "ab");
#ifdef _WIN32
    ASSERT_TRUE(h != NULL);
    EXPECT_FALSE(readable(in3, "temp.sfi"));
    EXPECT_FALSE(files_handoff_import(in3));
#endif
    if (h != NULL) {
        fclose(h);
    }
    char missing[PATH_MAX_LEN];
    join(missing, fx.root, "missing");
    EXPECT_FALSE(files_handoff_import(missing));
    EXPECT_FALSE(files_handoff_import(NULL));
    ASSERT_TRUE(handoff_list(names, sizeof names));
    EXPECT_STREQ("TEMP_SAVE.SAV TTEMP.CRW", names);
    EXPECT_TRUE(reads_text("TEMP.GSF", "fresh"));

    ASSERT_TRUE(put_text(fx.root, "AFILE", "x"));
    char afile[PATH_MAX_LEN];
    join(afile, fx.root, "AFILE");
    EXPECT_FALSE(files_handoff_export(afile));
    EXPECT_FALSE(files_handoff_export(NULL));

    FILEOBJ *u = file_open("CAPLOG.TMP", "w");
    ASSERT_TRUE(u != NULL);
    EXPECT_EQ(N(1), N(file_write(u, "u", 1)));
    EXPECT_EQ(N(0), N(files_unlink("CAPLOG.TMP")));
    EXPECT_TRUE(handoff_clear());
    char empty[PATH_MAX_LEN];
    join(empty, fx.root, "empty/x");
    EXPECT_TRUE(files_handoff_export(empty));
    EXPECT_EQ(N(HOST_PATH_FOLDER), N(kind_of(fx.root, "empty/x", NULL)));
    ASSERT_TRUE(list_folder(empty, names, sizeof names));
    EXPECT_STREQ("", names);
    EXPECT_TRUE(all_is(u, "u"));
    file_close(u);
    EXPECT_TRUE(handoff_clear());
}

// ------------------------------------------------------------------------------ the DOS calls

// §4.4.4 files_access (mode 0): 0 for a file or a folder, C:\ and C:\SPELLJAM included, a named
// entry and an installation file, one that exists but cannot be read included; -1 for anything
// missing, FILES_ROOT's other names and unresolved names.
UTEST(layer, access)
{
    ASSERT_TRUE(setup("access"));
    ASSERT_TRUE(handoff_empty());
    ASSERT_TRUE(put_text(fx.save, "S1_save.sav", "s"));
    ASSERT_TRUE(make_dir(fx.save, "SUB"));
    ASSERT_TRUE(write_text("BOARD.CRW", "w", "b"));
    static const char *const there[] = {
        "S1.GSF",        "C:\\SPELLJAM\\S1.GSF",
        "C:\\SPELLJAM",  "C:\\SPELLJAM\\SUB",
        "C:\\",          "C:",
        "BOARD.CRW",     "ITEMS.ITM",
        "items.itm",     "OFFSET.DAT",
        "1.VOC",         "STR6.INV",
        "ART\\STR6.INV",
    };
    static const char *const missing[] = {
        "S9.GSF", "C:\\SPELLJAM\\NOPE", "TEMP.GSF", "2.VOC",
        "C:\\X",  "C:\\SPELLJAM.GSF",   "D:X",      "BAD+",
    };
    size_t n_there = sizeof there / sizeof there[0];
    size_t n_missing = sizeof missing / sizeof missing[0];
    ASSERT_TRUE(n_there > 0 && n_missing > 0);
    for (size_t i = 0; i < n_there; i++) {
        EXPECT_EQ_MSG(N(0), N(files_access(there[i], 0)), there[i]);
    }
    for (size_t i = 0; i < n_missing; i++) {
        EXPECT_EQ_MSG(N(-1), N(files_access(missing[i], 0)), missing[i]);
    }
    EXPECT_EQ(N(-1), N(files_access(NULL, 0)));

    // An installation file that exists but cannot be read (CONTENT_UNREADABLE) exists for DOS.
    FILE *h = hold(fx.game, "ART/1.VOC", "ab");
#ifdef _WIN32
    ASSERT_TRUE(h != NULL);
    EXPECT_FALSE(readable(fx.game, "ART/1.VOC"));
    EXPECT_EQ(N(0), N(files_access("1.VOC", 0)));
#endif
    if (h != NULL) {
        fclose(h);
    }
    EXPECT_TRUE(handoff_clear());
}

// §4.4.4 files_unlink: files of the disk stores and named entries go (0, then -1); an empty
// folder stays (-1); FILES_ROOT and unresolved names are -1.
UTEST(layer, unlink)
{
    ASSERT_TRUE(setup("unlink"));
    ASSERT_TRUE(handoff_empty());
    ASSERT_TRUE(put_text(fx.save, "U1_save.sav", "u"));
    ASSERT_TRUE(put_text(fx.current, "OPCREW.CRW", "o"));
    ASSERT_TRUE(write_text("TEMP.GSF", "w", "t"));
    ASSERT_TRUE(make_dir(fx.save, "EMPTY"));
    static const char *const gone[] = {"U1.GSF", "opcrew.crw", "TEMP.GSF"};
    size_t count = sizeof gone / sizeof gone[0];
    ASSERT_TRUE(count > 0);
    for (size_t i = 0; i < count; i++) {
        EXPECT_EQ_MSG(N(0), N(files_unlink(gone[i])), gone[i]);
        EXPECT_EQ_MSG(N(-1), N(files_unlink(gone[i])), gone[i]);
        EXPECT_EQ_MSG(N(-1), N(files_access(gone[i], 0)), gone[i]);
    }
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "U1_save.sav", NULL)));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.current, "OPCREW.CRW", NULL)));
    static const char *const refused[] = {
        "C:\\SPELLJAM\\EMPTY", "C:\\SPELLJAM", "C:\\", "C:\\X", "D:X", "BAD+", "NONE.GSF"};
    count = sizeof refused / sizeof refused[0];
    ASSERT_TRUE(count > 0);
    for (size_t i = 0; i < count; i++) {
        EXPECT_EQ_MSG(N(-1), N(files_unlink(refused[i])), refused[i]);
    }
    EXPECT_EQ(N(-1), N(files_unlink(NULL)));
    EXPECT_EQ(N(HOST_PATH_FOLDER), N(kind_of(fx.save, "EMPTY", NULL)));
    EXPECT_TRUE(handoff_clear());
}

// §4.4.4 files_rename: within the save folder; DOS's refusal onto an existing file, both kept; a
// missing from, FILES_ROOT, a folder and unresolved names refused; across stores the bytes move;
// crew_file_purge_dead's TTEMP.CRW onto an existing OPCREW.CRW refused; a to in a missing folder,
// or a from that cannot be removed, leaves from as it was and nothing at to.
UTEST(layer, rename)
{
    ASSERT_TRUE(setup("rename"));
    ASSERT_TRUE(handoff_empty());
    ASSERT_TRUE(put_text(fx.save, "R1_save.sav", "one"));
    ASSERT_TRUE(put_text(fx.save, "R2_save.sav", "two"));
    ASSERT_TRUE(make_dir(fx.save, "SUB"));
    EXPECT_EQ(N(0), N(files_rename("R1.GSF", "C:\\SPELLJAM\\R3.GSF")));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "R1_save.sav", NULL)));
    EXPECT_TRUE(holds_text(fx.save, "R3_save.sav", "one"));
    EXPECT_EQ(N(-1), N(files_rename("R3.GSF", "r2.gsf")));
    EXPECT_TRUE(holds_text(fx.save, "R3_save.sav", "one"));
    EXPECT_TRUE(holds_text(fx.save, "R2_save.sav", "two"));
    static const char *const refused[][2] = {
        {"NONE.GSF", "R4.GSF"},
        {"C:\\X.GSF", "R4.GSF"},
        {"R3.GSF", "C:\\X.GSF"},
        {"R3.GSF", "C:\\"},
        {"C:\\SPELLJAM\\SUB", "C:\\SPELLJAM\\SUB2"},
        {"BAD+", "R4.GSF"},
        {"R3.GSF", "D:X"},
        {"R3.GSF", "C:\\SPELLJAM\\SUB"},
    };
    size_t count = sizeof refused / sizeof refused[0];
    ASSERT_TRUE(count > 0);
    for (size_t i = 0; i < count; i++) {
        EXPECT_EQ_MSG(N(-1), N(files_rename(refused[i][0], refused[i][1])), refused[i][0]);
    }
    EXPECT_EQ(N(-1), N(files_rename(NULL, "R4.GSF")));
    EXPECT_EQ(N(-1), N(files_rename("R3.GSF", NULL)));
    EXPECT_TRUE(holds_text(fx.save, "R3_save.sav", "one"));
    EXPECT_EQ(N(HOST_PATH_FOLDER), N(kind_of(fx.save, "SUB", NULL)));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "SUB2", NULL)));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "R4_save.sav", NULL)));

    EXPECT_EQ(N(0), N(files_rename("R3.GSF", "CAPLOG.LOG")));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "R3_save.sav", NULL)));
    EXPECT_TRUE(holds_text(fx.current, "CAPLOG.LOG", "one"));
    EXPECT_EQ(N(0), N(files_rename("CAPLOG.LOG", "TEMP.GSF")));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.current, "CAPLOG.LOG", NULL)));
    EXPECT_TRUE(reads_text("TEMP.GSF", "one"));
    EXPECT_EQ(N(0), N(files_rename("TEMP.GSF", "OPCREW.CRW")));
    EXPECT_EQ(N(-1), N(files_access("TEMP.GSF", 0)));
    EXPECT_TRUE(holds_text(fx.current, "OPCREW.CRW", "one"));

    ASSERT_TRUE(write_text("TTEMP.CRW", "w", "purged"));
    EXPECT_EQ(N(-1), N(files_rename("TTEMP.CRW", "OPCREW.CRW")));
    EXPECT_TRUE(reads_text("TTEMP.CRW", "purged"));
    EXPECT_TRUE(holds_text(fx.current, "OPCREW.CRW", "one"));

    EXPECT_EQ(N(-1), N(files_rename("R2.GSF", "C:\\SPELLJAM\\NOPE\\R2.GSF")));
    EXPECT_TRUE(holds_text(fx.save, "R2_save.sav", "two"));
    EXPECT_EQ(N(-1), N(files_rename("TTEMP.CRW", "C:\\SPELLJAM\\NOPE\\T.GSF")));
    EXPECT_TRUE(reads_text("TTEMP.CRW", "purged"));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "NOPE", NULL)));
    ASSERT_TRUE(write_text("BOARD.CRW", "w", "board"));
    EXPECT_EQ(N(-1), N(files_rename("TTEMP.CRW", "BOARD.CRW")));
    EXPECT_TRUE(reads_text("TTEMP.CRW", "purged"));
    EXPECT_TRUE(reads_text("BOARD.CRW", "board"));

    // A from that cannot be removed (held without delete sharing): nothing stays at to.
    FILE *h = hold(fx.save, "R2_save.sav", "rb");
#ifdef _WIN32
    ASSERT_TRUE(h != NULL);
    EXPECT_EQ(N(-1), N(files_rename("R2.GSF", "TEMP.PTY")));
    EXPECT_EQ(N(-1), N(files_access("TEMP.PTY", 0)));
    EXPECT_EQ(N(-1), N(files_rename("R2.GSF", "OPCREW.CRW")));
    EXPECT_EQ(N(-1), N(files_rename("R2.GSF", "PREFS.DAT")));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.current, "PREFS.DAT", NULL)));
#endif
    if (h != NULL) {
        fclose(h);
    }
    EXPECT_TRUE(holds_text(fx.save, "R2_save.sav", "two"));
    EXPECT_TRUE(handoff_clear());
}

// [DR-1.0.1 #184] TA-1.0.1.7 §4.2 (CP_184 §4 FL-1 to FL-10, D-1 to D-4): a save NAME.GSF is the
// host file NAME_save.sav and the entry NAME_SAVE.SAV, its backup NAME.!GS NAME_save.bak, for every
// call; a folder is reached under its own name; a save named after a device is a file like any
// other; no save without a base; every other name keeps its own.
UTEST(layer, stored_names)
{
    ASSERT_TRUE(setup("stored_names"));
    ASSERT_TRUE(handoff_empty());
    char names[NAMES_MAX * NAME_LEN];
    char path[PATH_MAX_LEN];

    // FL-1: w creates, r reads, c writes back, a appends, all on S1_save.sav; no host S1.GSF.
    ASSERT_TRUE(write_text("s1.gsf", "w", "abc"));
    EXPECT_TRUE(holds_text(fx.save, "S1_save.sav", "abc"));
    EXPECT_TRUE(reads_text("S1.GSF", "abc"));
    EXPECT_TRUE(write_text("C:\\SPELLJAM\\S1.GSF", "c", "X"));
    EXPECT_TRUE(holds_text(fx.save, "S1_save.sav", "Xbc"));
    EXPECT_TRUE(write_text("S1.GSF", "a", "d"));
    EXPECT_TRUE(holds_text(fx.save, "S1_save.sav", "Xbcd"));
    ASSERT_TRUE(list_folder(fx.save, names, sizeof names));
    EXPECT_STREQ("S1_save.sav", names);

    // FL-2: a host file S1.GSF is no save, nor a host folder S1_save.sav; a host folder X.GSF is
    // reached under its own name, a save in it under its stored name; a host file S1_save.sav is.
    ASSERT_TRUE(remove_file(fx.save, "S1_save.sav"));
    ASSERT_TRUE(put_text(fx.save, "S1.GSF", "raw"));
    EXPECT_EQ(N(-1), N(files_access("S1.GSF", 0)));
    EXPECT_TRUE(file_open("S1.GSF", "r") == NULL);
    ASSERT_TRUE(remove_file(fx.save, "S1.GSF"));
    ASSERT_TRUE(make_dir(fx.save, "S1_save.sav"));
    EXPECT_EQ(N(-1), N(files_access("S1.GSF", 0)));
    join(path, fx.save, "S1_save.sav");
    ASSERT_TRUE(host_remove(path));
    ASSERT_TRUE(make_dir(fx.save, "X.GSF"));
    EXPECT_EQ(N(0), N(files_access("X.GSF", 0)));
    EXPECT_EQ(N(0), N(files_access("C:\\SPELLJAM\\X.GSF", 0)));
    ASSERT_TRUE(write_text("C:\\SPELLJAM\\X.GSF\\S2.GSF", "w", "in"));
    EXPECT_TRUE(holds_text(fx.save, "X.GSF/S2_save.sav", "in"));
    EXPECT_EQ(N(0), N(files_access("C:\\SPELLJAM\\X.GSF\\S2.GSF", 0)));
    ASSERT_TRUE(put_text(fx.save, "S1_save.sav", "file"));
    EXPECT_EQ(N(0), N(files_access("S1.GSF", 0)));

    // FL-3: files_unlink removes the stored file and leaves a host S1.GSF.
    ASSERT_TRUE(put_text(fx.save, "S1.GSF", "raw"));
    EXPECT_EQ(N(0), N(files_unlink("S1.GSF")));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "S1_save.sav", NULL)));
    EXPECT_TRUE(holds_text(fx.save, "S1.GSF", "raw"));
    EXPECT_EQ(N(-1), N(files_unlink("S1.GSF")));
    ASSERT_TRUE(remove_file(fx.save, "S1.GSF"));

    // FL-4: renames on stored names, the backup's included, DOS's refusal and across stores.
    ASSERT_TRUE(put_text(fx.save, "S1_save.sav", "one"));
    EXPECT_EQ(N(0), N(files_rename("S1.GSF", "C:\\SPELLJAM\\S1.!GS")));
    EXPECT_TRUE(holds_text(fx.save, "S1_save.bak", "one"));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "S1_save.sav", NULL)));
    ASSERT_TRUE(put_text(fx.save, "S2_save.sav", "two"));
    EXPECT_EQ(N(-1), N(files_rename("S1.!GS", "S2.GSF")));
    EXPECT_TRUE(holds_text(fx.save, "S1_save.bak", "one"));
    EXPECT_TRUE(holds_text(fx.save, "S2_save.sav", "two"));
    EXPECT_EQ(N(0), N(files_rename("s1.!gs", "TEMP.GSF")));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "S1_save.bak", NULL)));
    ASSERT_TRUE(handoff_list(names, sizeof names));
    EXPECT_STREQ("TEMP_SAVE.SAV", names);
    EXPECT_EQ(N(0), N(files_rename("TEMP.GSF", "S3.GSF")));
    EXPECT_TRUE(holds_text(fx.save, "S3_save.sav", "one"));
    EXPECT_EQ(N(-1), N(files_access("TEMP.GSF", 0)));

    // FL-5: the hand-off store's entries; a rename into TEMP.GSF takes the stored name.
    ASSERT_TRUE(write_text("TEMP.GSF", "w", "g"));
    ASSERT_TRUE(write_text("temp.pty", "w", "p"));
    ASSERT_TRUE(handoff_list(names, sizeof names));
    EXPECT_STREQ("TEMP.PTY TEMP_SAVE.SAV", names);
    EXPECT_EQ(N(0), N(files_access("TEMP.GSF", 0)));
    EXPECT_EQ(N(0), N(files_unlink("TEMP.GSF")));
    EXPECT_EQ(N(-1), N(files_access("TEMP.GSF", 0)));
    EXPECT_EQ(N(0), N(files_rename("TEMP.PTY", "TEMP.GSF")));
    EXPECT_TRUE(reads_text("TEMP.GSF", "p"));
    ASSERT_TRUE(handoff_list(names, sizeof names));
    EXPECT_STREQ("TEMP_SAVE.SAV", names);
    EXPECT_TRUE(handoff_clear());

    // FL-6: an imported host temp_save.sav is TEMP.GSF, which handoff_clear unnames.
    char in[PATH_MAX_LEN];
    join(in, fx.root, "in");
    ASSERT_TRUE(host_make_dirs(in));
    ASSERT_TRUE(put_text(in, "temp_save.sav", "imported"));
    ASSERT_TRUE(files_handoff_import(in));
    EXPECT_TRUE(reads_text("TEMP.GSF", "imported"));
    ASSERT_TRUE(handoff_list(names, sizeof names));
    EXPECT_STREQ("TEMP_SAVE.SAV", names);
    EXPECT_TRUE(handoff_clear());

    // FL-7: saves named after devices are files like any other, the backup's rename included.
    ASSERT_TRUE(write_text("CON.GSF", "w", "con"));
    ASSERT_TRUE(write_text("C:\\SPELLJAM\\COM5.GSF", "w", "com"));
    EXPECT_TRUE(holds_text(fx.save, "CON_save.sav", "con"));
    EXPECT_TRUE(holds_text(fx.save, "COM5_save.sav", "com"));
    EXPECT_TRUE(reads_text("con.gsf", "con"));
    EXPECT_TRUE(reads_text("COM5.GSF", "com"));
    EXPECT_EQ(N(0), N(files_access("CON.GSF", 0)));
    EXPECT_EQ(N(0), N(files_rename("CON.GSF", "CON.!GS")));
    EXPECT_TRUE(holds_text(fx.save, "CON_save.bak", "con"));
    EXPECT_EQ(N(-1), N(files_access("CON.GSF", 0)));
    EXPECT_EQ(N(0), N(files_unlink("CON.!GS")));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "CON_save.bak", NULL)));
    EXPECT_EQ(N(0), N(files_unlink("COM5.GSF")));
    EXPECT_EQ(N(-1), N(files_access("COM5.GSF", 0)));

    // FL-8: a rel of 79 characters ending ABCDEFGH.GSF is an 84-character stored rel, whole.
    char deep[PATH_MAX_LEN];
    size_t at = 0;
    for (int i = 0; i < 7; i++) {
        at += (size_t)snprintf(deep + at, sizeof deep - at, "FOLDER%02d/", i);
    }
    at += (size_t)snprintf(deep + at, sizeof deep - at, "%s", "LST");
    ASSERT_EQ(N(66), N(at));
    char dos[PATH_MAX_LEN];
    snprintf(dos, sizeof dos, "C:\\SPELLJAM\\%s\\ABCDEFGH.GSF", deep);
    for (char *p = dos; *p != '\0'; p++) {
        *p = *p == '/' ? '\\' : *p;
    }
    FilesPlace place;
    ASSERT_EQ(N(FILES_OK), N(files_resolve(dos, &place)));
    EXPECT_EQ(N(79), N(strlen(place.rel)));
    ASSERT_TRUE(make_dir(fx.save, deep));
    ASSERT_TRUE(write_text(dos, "w", "deep"));
    char deep_file[PATH_MAX_LEN];
    snprintf(deep_file, sizeof deep_file, "%s/ABCDEFGH_save.sav", deep);
    EXPECT_EQ(N(84), N(strlen(deep_file)));
    EXPECT_TRUE(holds_text(fx.save, deep_file, "deep"));

    // FL-9: every other name keeps its own: DEFAULT.GSF in the current game, TEMP.SJP in the save
    // folder.
    ASSERT_TRUE(write_text("DEFAULT.GSF", "w", "cur"));
    EXPECT_TRUE(holds_text(fx.current, "DEFAULT.GSF", "cur"));
    ASSERT_TRUE(write_text("TEMP.SJP", "w", "sjp"));
    EXPECT_TRUE(holds_text(fx.save, "TEMP.SJP", "sjp"));

    // FL-10: no save without a base, in any call.
    EXPECT_TRUE(file_open(".GSF", "w") == NULL);
    EXPECT_EQ(N(-1), N(files_access(".GSF", 0)));
    EXPECT_EQ(N(-1), N(files_unlink(".GSF")));
    EXPECT_EQ(N(-1), N(files_rename("S3.GSF", ".GSF")));
    EXPECT_TRUE(holds_text(fx.save, "S3_save.sav", "one"));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, "_save.sav", NULL)));
    EXPECT_EQ(N(HOST_PATH_NONE), N(kind_of(fx.save, ".GSF", NULL)));
    EXPECT_TRUE(handoff_clear());
}

// ------------------------------------------------------------------------------- the reset

// AD-16: files_reset drops written "c" objects without a write-back; the files, the entries and
// the places stay; a second reset does nothing; new objects then work as before.
UTEST(layer, reset)
{
    ASSERT_TRUE(setup("reset"));
    ASSERT_TRUE(handoff_empty());
    ASSERT_TRUE(put_text(fx.save, "RST.DAT", "disk"));
    // [DR-1.0.1 #184] CAPLOG.TMP: TEMP.SJP is no longer a hand-off name (CP_184 D-5)
    ASSERT_TRUE(write_text("CAPLOG.TMP", "w", "hand"));
    FILEOBJ *dc = file_open("RST.DAT", "c");
    FILEOBJ *hc = file_open("CAPLOG.TMP", "c");
    FILEOBJ *dr = file_open("RST.DAT", "r");
    ASSERT_TRUE(dc != NULL && hc != NULL && dr != NULL);
    EXPECT_EQ(N(2), N(file_write(dc, "XX", 2)));
    EXPECT_EQ(N(2), N(file_write(hc, "YY", 2)));
    char buf[4];
    EXPECT_EQ(N(1), N(file_read(dr, buf, 1)));
    files_reset();
    EXPECT_TRUE(holds_text(fx.save, "RST.DAT", "disk"));
    EXPECT_TRUE(reads_text("CAPLOG.TMP", "hand"));
    files_reset();
    EXPECT_TRUE(write_text("RST.DAT", "x", "!"));
    EXPECT_TRUE(holds_text(fx.save, "RST.DAT", "disk!"));
    EXPECT_TRUE(write_text("CAPLOG.TMP", "c", "Z"));
    EXPECT_TRUE(reads_text("CAPLOG.TMP", "Zand"));
    EXPECT_TRUE(write_text("RST.DAT", "c", "Q"));
    EXPECT_TRUE(holds_text(fx.save, "RST.DAT", "Qisk!"));
    EXPECT_TRUE(handoff_clear());
}

// AD-16 in msvc-debug's CRT debug heap: every object files_reset drops is freed with what it
// holds, so no block of the window between two checkpoints is left (CP_57 R-3). A warm-up absorbs
// the one-time allocations of SDL and the C library first.
UTEST(layer, reset_frees)
{
#if LAYER_CRTDBG
    ASSERT_TRUE(setup("reset_frees"));
    ASSERT_TRUE(handoff_empty());
    ASSERT_TRUE(put_text(fx.save, "FREE.DAT", "free"));
    ASSERT_TRUE(write_text("TEMP.GSF", "w", "hand"));
    char buf[4];
    for (int pass = 0; pass < 2; pass++) {
        FILEOBJ *warm[] = {file_open("FREE.DAT", "r"),  file_open("FREE.DAT", "c"),
                           file_open("TEMP.GSF", "r"),  file_open("TEMP.GSF", "c"),
                           file_open("ITEMS.ITM", "r"), file_open("BOARD.CRW", "w")};
        for (size_t i = 0; i < sizeof warm / sizeof warm[0]; i++) {
            ASSERT_TRUE(warm[i] != NULL);
            file_read(warm[i], buf, 1);
            file_close(warm[i]);
        }
        EXPECT_EQ(N(0), N(files_unlink("BOARD.CRW")));
        EXPECT_TRUE(file_open("NONE.DAT", "r") == NULL);
        FILEOBJ *dropped = file_open("FREE.DAT", "r");
        ASSERT_TRUE(dropped != NULL);
        file_read(dropped, buf, 1);
        files_reset();
    }

    _CrtMemState before;
    _CrtMemState after;
    _CrtMemState diff;
    _CrtMemCheckpoint(&before);
    FILEOBJ *dr = file_open("FREE.DAT", "r");
    FILEOBJ *dc = file_open("FREE.DAT", "c");
    FILEOBJ *hr = file_open("TEMP.GSF", "r");
    FILEOBJ *hc = file_open("TEMP.GSF", "c");
    FILEOBJ *ir = file_open("ITEMS.ITM", "r");
    FILEOBJ *bw = file_open("BOARD.CRW", "w");
    bool opened = dr != NULL && dc != NULL && hr != NULL && hc != NULL && ir != NULL && bw != NULL;
    size_t moved = 0;
    if (opened) {
        moved += file_read(dr, buf, 2);
        moved += file_write(dc, "F", 1);
        moved += file_read(hr, buf, 1);
        moved += file_write(hc, "H", 1);
        moved += file_read(ir, buf, 1);
        moved += file_write(bw, "b", 1);
    }
    int16_t unlinked = files_unlink("BOARD.CRW");
    files_reset();
    _CrtMemCheckpoint(&after);
    int differs = _CrtMemDifference(&diff, &before, &after);
    ASSERT_TRUE(opened);
    EXPECT_EQ(N(7), N(moved));
    EXPECT_EQ(N(0), N(unlinked));
    EXPECT_EQ(N(0), N(differs));
    EXPECT_TRUE(reads_text("TEMP.GSF", "hand"));
    EXPECT_TRUE(holds_text(fx.save, "FREE.DAT", "free"));
    EXPECT_TRUE(handoff_clear());
#else
    UTEST_SKIP("reset_frees needs msvc-debug's CRT debug heap (_DEBUG, crtdbg.h)");
#endif
}

// ------------------------------------------------------------------------ exit paths (CTest)

#ifdef FILES_LAYER_EXITS

// Each case ends the process through proc_fatal or error_exit: CTest checks its exit code and
// stderr (tests/CMakeLists.txt). 99 means the fatal call returned; 97 and 98 a broken fixture.
#define EXIT_CASE_BEGIN(name)                                                                      \
    do {                                                                                           \
        (void)utest_result;                                                                        \
        if (!setup(name)) {                                                                        \
            exit(98);                                                                              \
        }                                                                                          \
    } while (0)

// GD:AC-29: a required file removed from the installation in use.
UTEST(layer_exit, fatal_removed)
{
    EXIT_CASE_BEGIN("fatal_removed");
    if (!remove_file(fx.game, "ART/ITEMS.ITM")) {
        exit(97);
    }
    file_open("ITEMS.ITM", "c");
    exit(99);
}

// AD-7: an optional file that exists but cannot be read is GD:RL-22's unreadable file.
UTEST(layer_exit, fatal_optional_held)
{
    EXIT_CASE_BEGIN("fatal_optional_held");
    FILE *h = hold(fx.game, "ART/1.VOC", "ab");
    if (h == NULL || readable(fx.game, "ART/1.VOC")) {
        exit(97);
    }
    file_open("1.VOC", "r");
    exit(99);
}

// AD-7: a shop's stock file missing from the current game.
UTEST(layer_exit, fatal_stock_missing)
{
    EXIT_CASE_BEGIN("fatal_stock_missing");
    if (!remove_file(fx.current, "STR6.INV")) {
        exit(97);
    }
    file_open("STR6.INV", "r");
    exit(99);
}

// AD-7: a shop's stock file whose read the host reports as failed.
UTEST(layer_exit, fatal_stock_read)
{
    EXIT_CASE_BEGIN("fatal_stock_read");
    FILEOBJ *f = file_open("art\\str6.inv", "r");
    if (f == NULL || !remove_file(fx.current, "STR6.INV")) {
        exit(97);
    }
    char buf[4];
    file_read(f, buf, (uint32_t)sizeof buf);
    exit(99);
}

// GD:RL-17, GD:AC-4: a create of an installation name.
UTEST(layer_exit, port_open_w)
{
    EXIT_CASE_BEGIN("port_open_w");
    file_open("items.itm", "w");
    exit(99);
}

// A write to an installation object, here a "c" one.
UTEST(layer_exit, port_write)
{
    EXIT_CASE_BEGIN("port_write");
    FILEOBJ *f = file_open("ITEMS.ITM", "c");
    if (f == NULL) {
        exit(97);
    }
    file_write(f, "x", 1);
    exit(99);
}

UTEST(layer_exit, port_unlink)
{
    EXIT_CASE_BEGIN("port_unlink");
    files_unlink("items.itm");
    exit(99);
}

UTEST(layer_exit, port_rename_from)
{
    EXIT_CASE_BEGIN("port_rename_from");
    files_rename("ITEMS.ITM", "X.GSF");
    exit(99);
}

UTEST(layer_exit, port_rename_to)
{
    EXIT_CASE_BEGIN("port_rename_to");
    if (!put_text(fx.save, "S1_save.sav", "s")) {
        exit(97);
    }
    files_rename("S1.GSF", "offset.dat");
    exit(99);
}

// A whence no original caller passes.
UTEST(layer_exit, port_whence)
{
    EXIT_CASE_BEGIN("port_whence");
    FILEOBJ *f = file_open("s1.gsf", "w");
    if (f == NULL) {
        exit(97);
    }
    file_seek(f, 0, 3);
    exit(99);
}

// An access mode no original caller passes.
UTEST(layer_exit, port_access)
{
    EXIT_CASE_BEGIN("port_access");
    files_access("s1.gsf", 2);
    exit(99);
}

// file_load's block cannot be had: the original's error_exit(0x91D).
UTEST(layer_exit, load_no_memory)
{
    EXIT_CASE_BEGIN("load_no_memory");
    mem_test_fail_alloc(1);
    file_load("ITEMS.ITM");
    exit(99);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_files_layer: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
