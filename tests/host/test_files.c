// [DR-1.0.1 #56] host.files (TA-1.0.1.2 §4.3, §8, AD-4, AD-11, AD-13 (e); TA-1.0.1 AD-24; coding
// plan CP_56 §4, D-2 to D-7): host's file functions over UTF-8 paths in the test's scratch folder
// (suite files): kinds, listing, host_load_file's short read (#54's finding), writing at an
// offset, creating, removing, a tree's removal (a junction included), renaming, the program's
// folder and the environment.
//
// No case reads the registry, the GOG folder or the sandbox. Outside the scratch folder the only
// access is program_folder's stat of the test program itself (TA-1.0.1.2 AD-11). Each case makes
// its own folders under SJPORT_TEST_SCRATCH, which CTest's tests.scratch_clean empties first; the
// executable run alone needs that folder emptied too. A held file is held with the C library
// (Windows only; those checks skip elsewhere): SDL 3.4.18 opens a file for writing without
// sharing and for reading with FILE_SHARE_READ alone, and the UCRT's fopen shares no delete. The
// short reads lock a byte range through another handle, so that SDL's ReadFile fails after the
// open. Nothing returns while a file is held or locked: results are asserted after the release.

// fopen, getenv and the UCRT's _sopen_s family are the C library's; MSVC's CRT asks for its _s
// forms, which are not portable C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
// The UCRT's low-level I/O, not Windows SDK headers.
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/locking.h>
#endif

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#ifndef SJPORT_TEST_PROGRAM
#error "SJPORT_TEST_PROGRAM names this test program's path (tests/CMakeLists.txt)"
#endif

#define SCRATCH SJPORT_TEST_SCRATCH

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_MAX_LEN 1024

// The program folder's separator (SDL_GetBasePath's).
#ifdef _WIN32
#define FOLDER_SEP '\\'
#else
#define FOLDER_SEP '/'
#endif

// ------------------------------------------------------------------------------------- helpers

// dir/rel into out.
static void join(char *out, size_t size, const char *dir, const char *rel)
{
    snprintf(out, size, "%s/%s", dir, rel);
}

// dir/rel written with n bytes (an empty file for n 0); the folder must exist.
static bool put(const char *dir, const char *rel, const void *bytes, size_t n)
{
    char path[PATH_MAX_LEN];
    join(path, sizeof path, dir, rel);
    return host_save_file(path, bytes, n);
}

static bool make_dir(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, sizeof path, dir, rel);
    return host_make_dirs(path);
}

static HostPathKind kind_of(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, sizeof path, dir, rel);
    return host_path_kind(path, NULL);
}

// dir/rel exists and holds exactly these n bytes, NUL-terminated by host_load_file.
static bool holds(const char *dir, const char *rel, const void *bytes, size_t n)
{
    char path[PATH_MAX_LEN];
    join(path, sizeof path, dir, rel);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    bool same =
        data != NULL && size == n && (n == 0 || memcmp(data, bytes, n) == 0) && data[n] == '\0';
    host_free(data);
    return same;
}

// The C library opens dir/rel for reading and writing: no handle holds it any more (AD-4).
static bool reopens(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, sizeof path, dir, rel);
    FILE *f = fopen(path, "r+b");
    if (f == NULL) {
        return false;
    }
    return fclose(f) == 0;
}

// dir/rel held open by the C library in mode; NULL off Windows.
static FILE *hold(const char *dir, const char *rel, const char *mode)
{
#ifdef _WIN32
    char path[PATH_MAX_LEN];
    join(path, sizeof path, dir, rel);
    return fopen(path, mode);
#else
    (void)dir;
    (void)rel;
    (void)mode;
    return NULL;
#endif
}

// host_load_file gives NULL with size 0 (size set to another value first).
static bool load_fails(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, sizeof path, dir, rel);
    size_t size = 99;
    void *data = host_load_file(path, &size);
    bool failed = data == NULL && size == 0;
    host_free(data);
    return failed;
}

// ----------------------------------------------------------------------------------- the cases

UTEST(files, kinds)
{
    const char *dir = SCRATCH "/kinds";
    ASSERT_TRUE(host_make_dirs(dir));
    ASSERT_TRUE(put(dir, "five.bin", "12345", 5));
    ASSERT_TRUE(put(dir, "empty.bin", NULL, 0));
    ASSERT_TRUE(put(dir, "größe_λ.bin", "abc", 3));

    uint64_t size = 99;
    EXPECT_EQ((int)HOST_PATH_NONE, (int)host_path_kind(NULL, &size));
    EXPECT_EQ((uint64_t)0, size);
    size = 99;
    EXPECT_EQ((int)HOST_PATH_NONE, (int)host_path_kind(SCRATCH "/kinds/missing", &size));
    EXPECT_EQ((uint64_t)0, size);
    EXPECT_EQ((int)HOST_PATH_FILE, (int)host_path_kind(SCRATCH "/kinds/five.bin", &size));
    EXPECT_EQ((uint64_t)5, size);
    size = 99;
    EXPECT_EQ((int)HOST_PATH_FILE, (int)host_path_kind(SCRATCH "/kinds/empty.bin", &size));
    EXPECT_EQ((uint64_t)0, size);
    size = 99;
    EXPECT_EQ((int)HOST_PATH_FOLDER, (int)host_path_kind(dir, &size));
    EXPECT_EQ((uint64_t)0, size);
    // A NULL size is accepted; a UTF-8 name outside the ANSI code page works.
    EXPECT_EQ((int)HOST_PATH_FILE, (int)host_path_kind(SCRATCH "/kinds/five.bin", NULL));
    EXPECT_EQ((int)HOST_PATH_FILE, (int)host_path_kind(SCRATCH "/kinds/größe_λ.bin", &size));
    EXPECT_EQ((uint64_t)3, size);
}

// The visits host_list_folder made, as "name:kind" strings.
typedef struct Listing {
    size_t count;
    size_t stop_after; /* 0: never stop */
    char items[16][64];
} Listing;

static bool visit_entry(const char *name, HostPathKind kind, void *ctx)
{
    Listing *l = ctx;
    if (l->count < sizeof l->items / sizeof l->items[0]) {
        snprintf(l->items[l->count], sizeof l->items[0], "%s:%d", name, (int)kind);
    }
    l->count++;
    return l->stop_after == 0 || l->count < l->stop_after;
}

static int compare_items(const void *a, const void *b) { return strcmp(a, b); }

UTEST(files, listing)
{
    const char *dir = SCRATCH "/listing/full";
    const char *empty = SCRATCH "/listing/empty";
    ASSERT_TRUE(make_dir(dir, "sub"));
    ASSERT_TRUE(host_make_dirs(empty));
    ASSERT_TRUE(put(dir, "a.txt", "a", 1));
    ASSERT_TRUE(put(dir, "B.TXT", "b", 1));
    ASSERT_TRUE(put(dir, "größe_λ.bin", "g", 1));
    ASSERT_TRUE(put(dir, "sub/deep.txt", "d", 1));

    // An empty folder: true, no visit.
    Listing none = {0};
    EXPECT_TRUE(host_list_folder(empty, visit_entry, &none));
    EXPECT_EQ((size_t)0, none.count);

    // Exactly the four entries, sorted by the test, with their kinds: no ".", "..", or deep.txt
    // from the sub-folder.
    Listing all = {0};
    ASSERT_TRUE(host_list_folder(dir, visit_entry, &all));
    ASSERT_EQ((size_t)4, all.count);
    qsort(all.items, all.count, sizeof all.items[0], compare_items);
    char want[4][64];
    snprintf(want[0], sizeof want[0], "B.TXT:%d", (int)HOST_PATH_FILE);
    snprintf(want[1], sizeof want[1], "a.txt:%d", (int)HOST_PATH_FILE);
    snprintf(want[2], sizeof want[2], "größe_λ.bin:%d", (int)HOST_PATH_FILE);
    snprintf(want[3], sizeof want[3], "sub:%d", (int)HOST_PATH_FOLDER);
    for (size_t i = 0; i < 4; i++) {
        EXPECT_STREQ(want[i], all.items[i]);
    }

    // NULL arguments, a missing path and a file give false.
    Listing other = {0};
    EXPECT_FALSE(host_list_folder(NULL, visit_entry, &other));
    EXPECT_FALSE(host_list_folder(dir, NULL, &other));
    EXPECT_FALSE(host_list_folder(SCRATCH "/listing/missing", visit_entry, &other));
    EXPECT_FALSE(host_list_folder(SCRATCH "/listing/full/a.txt", visit_entry, &other));
    EXPECT_EQ((size_t)0, other.count);

    // A visit returning false stops the listing after it.
    Listing one = {0};
    one.stop_after = 1;
    EXPECT_FALSE(host_list_folder(dir, visit_entry, &one));
    EXPECT_EQ((size_t)1, one.count);
}

#ifdef _WIN32
// dir/rel opened read-only by the UCRT, sharing reads and writes; -1 when it cannot be.
static int open_shared(const char *dir, const char *rel)
{
    char path[PATH_MAX_LEN];
    join(path, sizeof path, dir, rel);
    int fd = -1;
    if (_sopen_s(&fd, path, _O_RDONLY | _O_BINARY, _SH_DENYNO, 0) != 0) {
        return -1;
    }
    return fd;
}

// Locks (or, with unlock, releases) count bytes from start through fd.
static bool lock_range(int fd, long start, long count, bool unlock)
{
    return _lseek(fd, start, SEEK_SET) == start &&
           _locking(fd, unlock ? _LK_UNLCK : _LK_NBLCK, count) == 0;
}
#endif

// D-2, #54's finding: a read that fails after the open gives NULL, where C1's SDL_LoadFile gave
// the bytes read before the failure (a block of size 0 when the first read failed).
UTEST(files, load_short_read)
{
#ifndef _WIN32
    UTEST_SKIP("byte-range locks and held files need Windows");
#else
    const char *dir = SCRATCH "/short";
    ASSERT_TRUE(host_make_dirs(dir));
    static uint8_t big[8192];
    for (size_t i = 0; i < sizeof big; i++) {
        big[i] = (uint8_t)(i * 7 + 1);
    }
    ASSERT_TRUE(put(dir, "big.bin", big, sizeof big));
    ASSERT_TRUE(put(dir, "small.bin", big, 100));
    ASSERT_TRUE(put(dir, "held.bin", "held", 4));

    // big.bin's second half locked: SDL's one ReadFile of 8,192 bytes fails. small.bin locked
    // whole: SDL's read-ahead path (a read under 1,024 bytes) fails.
    int big_fd = open_shared(dir, "big.bin");
    int small_fd = open_shared(dir, "small.bin");
    bool locked = big_fd >= 0 && small_fd >= 0 && lock_range(big_fd, 4096, 4096, false) &&
                  lock_range(small_fd, 0, 100, false);
    bool big_failed = load_fails(dir, "big.bin");
    bool small_failed = load_fails(dir, "small.bin");
    bool unlocked =
        locked && lock_range(big_fd, 4096, 4096, true) && lock_range(small_fd, 0, 100, true);
    if (big_fd >= 0) {
        _close(big_fd);
    }
    if (small_fd >= 0) {
        _close(small_fd);
    }
    ASSERT_TRUE(locked);
    ASSERT_TRUE(unlocked);
    EXPECT_TRUE(big_failed);
    EXPECT_TRUE(small_failed);
    // Released, both load whole and NUL-terminated.
    EXPECT_TRUE(holds(dir, "big.bin", big, sizeof big));
    EXPECT_TRUE(holds(dir, "small.bin", big, 100));

    // Held for appending, SDL's read open fails.
    FILE *held = hold(dir, "held.bin", "ab");
    bool held_failed = held != NULL && load_fails(dir, "held.bin");
    bool closed = held != NULL && fclose(held) == 0;
    ASSERT_TRUE(closed);
    EXPECT_TRUE(held_failed);
    EXPECT_TRUE(holds(dir, "held.bin", "held", 4));
#endif
}

UTEST(files, write_at)
{
    const char *dir = SCRATCH "/write_at";
    char path[PATH_MAX_LEN];
    join(path, sizeof path, dir, "f.bin");
    ASSERT_TRUE(host_make_dirs(dir));
    ASSERT_TRUE(put(dir, "f.bin", "abcdef", 6));

    // Inside the file, then at its end.
    EXPECT_TRUE(host_write_at(path, 2, "XY", 2));
    EXPECT_TRUE(holds(dir, "f.bin", "abXYef", 6));
    EXPECT_TRUE(host_write_at(path, 6, "gh", 2));
    EXPECT_TRUE(holds(dir, "f.bin", "abXYefgh", 8));

    // Past the end: the gap of 4,992 bytes (more than one zero chunk) reads as zeros (AD-13 (e)).
    EXPECT_TRUE(host_write_at(path, 5000, "Z", 1));
    size_t size = 0;
    uint8_t *data = host_load_file(path, &size);
    ASSERT_TRUE(data != NULL);
    bool zeros = true;
    for (size_t i = 8; i < 5000 && i < size; i++) {
        zeros = zeros && data[i] == 0;
    }
    bool shape = size == 5001 && memcmp(data, "abXYefgh", 8) == 0 && data[5000] == 'Z';
    host_free(data);
    EXPECT_TRUE(shape);
    EXPECT_TRUE(zeros);

    // count 0 changes nothing, even past the end.
    uint64_t length = 0;
    EXPECT_TRUE(host_write_at(path, 9000, "W", 0));
    EXPECT_EQ((int)HOST_PATH_FILE, (int)host_path_kind(path, &length));
    EXPECT_EQ((uint64_t)5001, length);

    // A missing file is not created; a folder, NULL arguments and offsets past INT64_MAX fail.
    char missing[PATH_MAX_LEN];
    join(missing, sizeof missing, dir, "missing.bin");
    EXPECT_FALSE(host_write_at(missing, 0, "m", 1));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)host_path_kind(missing, NULL));
    EXPECT_FALSE(host_write_at(dir, 0, "d", 1));
    EXPECT_FALSE(host_write_at(NULL, 0, "n", 1));
    EXPECT_FALSE(host_write_at(path, 0, NULL, 1));
    EXPECT_FALSE(host_write_at(path, UINT64_MAX, "u", 1));
    EXPECT_FALSE(host_write_at(path, (uint64_t)INT64_MAX, "i", 1));
    EXPECT_TRUE(host_path_kind(path, &length) == HOST_PATH_FILE && length == 5001);

#ifdef _WIN32
    // Held by another handle: SDL's write open shares nothing, so the write fails, bytes kept.
    ASSERT_TRUE(put(dir, "held.bin", "held", 4));
    char held_path[PATH_MAX_LEN];
    join(held_path, sizeof held_path, dir, "held.bin");
    FILE *held = hold(dir, "held.bin", "rb");
    bool refused = held != NULL && !host_write_at(held_path, 0, "XX", 2);
    bool closed = held != NULL && fclose(held) == 0;
    ASSERT_TRUE(closed);
    EXPECT_TRUE(refused);
    EXPECT_TRUE(holds(dir, "held.bin", "held", 4));
#endif

    // No call left the file open (AD-4).
    EXPECT_TRUE(reopens(dir, "f.bin"));
}

UTEST(files, create)
{
    const char *dir = SCRATCH "/create";
    ASSERT_TRUE(make_dir(dir, "folder"));
    char path[PATH_MAX_LEN];

    // A missing name becomes an empty file; an existing one is emptied.
    join(path, sizeof path, dir, "new.bin");
    EXPECT_TRUE(host_create_file(path));
    EXPECT_TRUE(holds(dir, "new.bin", NULL, 0));
    ASSERT_TRUE(put(dir, "abc.bin", "abc", 3));
    join(path, sizeof path, dir, "abc.bin");
    EXPECT_TRUE(host_create_file(path));
    EXPECT_TRUE(holds(dir, "abc.bin", NULL, 0));

    // A folder stays a folder; a missing parent and NULL fail.
    join(path, sizeof path, dir, "folder");
    EXPECT_FALSE(host_create_file(path));
    EXPECT_EQ((int)HOST_PATH_FOLDER, (int)kind_of(dir, "folder"));
    join(path, sizeof path, dir, "nowhere/x.bin");
    EXPECT_FALSE(host_create_file(path));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)kind_of(dir, "nowhere"));
    EXPECT_FALSE(host_create_file(NULL));

#ifdef _WIN32
    // A held file is neither replaced nor emptied.
    ASSERT_TRUE(put(dir, "held.bin", "held", 4));
    join(path, sizeof path, dir, "held.bin");
    FILE *held = hold(dir, "held.bin", "rb");
    bool refused = held != NULL && !host_create_file(path);
    bool closed = held != NULL && fclose(held) == 0;
    ASSERT_TRUE(closed);
    EXPECT_TRUE(refused);
    EXPECT_TRUE(holds(dir, "held.bin", "held", 4));
#endif

    EXPECT_TRUE(reopens(dir, "new.bin"));
    EXPECT_TRUE(reopens(dir, "abc.bin"));
}

UTEST(files, remove)
{
    const char *dir = SCRATCH "/remove";
    ASSERT_TRUE(make_dir(dir, "empty"));
    ASSERT_TRUE(make_dir(dir, "full"));
    ASSERT_TRUE(put(dir, "f.bin", "f", 1));
    ASSERT_TRUE(put(dir, "full/in.bin", "in", 2));
    char path[PATH_MAX_LEN];

    // A file and an empty folder go.
    ASSERT_EQ((int)HOST_PATH_FILE, (int)kind_of(dir, "f.bin"));
    join(path, sizeof path, dir, "f.bin");
    EXPECT_TRUE(host_remove(path));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)kind_of(dir, "f.bin"));
    ASSERT_EQ((int)HOST_PATH_FOLDER, (int)kind_of(dir, "empty"));
    join(path, sizeof path, dir, "empty");
    EXPECT_TRUE(host_remove(path));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)kind_of(dir, "empty"));

    // A folder that is not empty stays whole.
    join(path, sizeof path, dir, "full");
    EXPECT_FALSE(host_remove(path));
    EXPECT_TRUE(holds(dir, "full/in.bin", "in", 2));

    // Nothing at the path (SDL alone would answer true), a missing parent, NULL.
    join(path, sizeof path, dir, "missing.bin");
    EXPECT_FALSE(host_remove(path));
    join(path, sizeof path, dir, "nowhere/missing.bin");
    EXPECT_FALSE(host_remove(path));
    EXPECT_FALSE(host_remove(NULL));

#ifdef _WIN32
    // A held file stays.
    ASSERT_TRUE(put(dir, "held.bin", "held", 4));
    join(path, sizeof path, dir, "held.bin");
    FILE *held = hold(dir, "held.bin", "rb");
    bool refused = held != NULL && !host_remove(path);
    bool closed = held != NULL && fclose(held) == 0;
    ASSERT_TRUE(closed);
    EXPECT_TRUE(refused);
    EXPECT_TRUE(holds(dir, "held.bin", "held", 4));
#endif
}

UTEST(files, remove_tree)
{
    const char *dir = SCRATCH "/tree";
    ASSERT_TRUE(make_dir(dir, "t/a/b/c"));
    ASSERT_TRUE(make_dir(dir, "t/empty"));
    ASSERT_TRUE(make_dir(dir, "t/größe_λ"));
    ASSERT_TRUE(put(dir, "t/top.bin", "t", 1));
    ASSERT_TRUE(put(dir, "t/a/one.bin", "1", 1));
    ASSERT_TRUE(put(dir, "t/a/b/c/deep.bin", "d", 1));
    ASSERT_TRUE(put(dir, "t/größe_λ/λ.bin", "l", 1));
    ASSERT_TRUE(put(dir, "file.bin", "f", 1));
    char path[PATH_MAX_LEN];

    // The whole tree goes.
    ASSERT_TRUE(holds(dir, "t/a/b/c/deep.bin", "d", 1));
    join(path, sizeof path, dir, "t");
    EXPECT_TRUE(host_remove_tree(path));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)kind_of(dir, "t"));

    // Nothing there, a missing parent: nothing is left, so true. A file goes. NULL fails.
    join(path, sizeof path, dir, "missing");
    EXPECT_TRUE(host_remove_tree(path));
    join(path, sizeof path, dir, "nowhere/missing");
    EXPECT_TRUE(host_remove_tree(path));
    join(path, sizeof path, dir, "file.bin");
    EXPECT_TRUE(host_remove_tree(path));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)kind_of(dir, "file.bin"));
    EXPECT_FALSE(host_remove_tree(NULL));

#ifdef _WIN32
    // A tree with a held file: false, and the held file stays.
    ASSERT_TRUE(make_dir(dir, "h/sub"));
    ASSERT_TRUE(put(dir, "h/sub/held.bin", "held", 4));
    ASSERT_TRUE(put(dir, "h/other.bin", "o", 1));
    join(path, sizeof path, dir, "h");
    FILE *held = hold(dir, "h/sub/held.bin", "rb");
    bool refused = held != NULL && !host_remove_tree(path);
    bool closed = held != NULL && fclose(held) == 0;
    ASSERT_TRUE(closed);
    EXPECT_TRUE(refused);
    EXPECT_TRUE(holds(dir, "h/sub/held.bin", "held", 4));
#endif
}

#ifdef _WIN32
// path with every '/' as '\', for cmd.
static void backslashed(char *out, size_t size, const char *path)
{
    snprintf(out, size, "%s", path);
    for (char *p = out; *p != '\0'; p++) {
        if (*p == '/') {
            *p = '\\';
        }
    }
}
#endif

// D-5: a junction inside the tree is removed as a link; the folder it points to keeps its files.
UTEST(files, remove_tree_junction)
{
#ifndef _WIN32
    UTEST_SKIP("junctions are Windows'");
#else
    const char *dir = SCRATCH "/junction";
    ASSERT_TRUE(make_dir(dir, "tree/sub"));
    ASSERT_TRUE(make_dir(dir, "outside"));
    ASSERT_TRUE(put(dir, "tree/sub/in.bin", "in", 2));
    ASSERT_TRUE(put(dir, "outside/keep.txt", "keep", 4));

    char link[PATH_MAX_LEN];
    char target[PATH_MAX_LEN];
    char command[3 * PATH_MAX_LEN];
    join(command, sizeof command, dir, "tree/link");
    backslashed(link, sizeof link, command);
    join(command, sizeof command, dir, "outside");
    backslashed(target, sizeof target, command);
    snprintf(command, sizeof command, "mklink /J \"%s\" \"%s\" >NUL", link, target);
    if (system(command) != 0 || kind_of(dir, "tree/link/keep.txt") != HOST_PATH_FILE) {
        UTEST_SKIP("mklink /J could not make the junction");
    }

    char path[PATH_MAX_LEN];
    join(path, sizeof path, dir, "tree");
    EXPECT_TRUE(host_remove_tree(path));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)kind_of(dir, "tree"));
    EXPECT_TRUE(holds(dir, "outside/keep.txt", "keep", 4));
#endif
}

UTEST(files, rename)
{
    const char *dir = SCRATCH "/rename";
    ASSERT_TRUE(make_dir(dir, "folder/sub"));
    ASSERT_TRUE(put(dir, "folder/sub/in.bin", "in", 2));
    ASSERT_TRUE(put(dir, "a.bin", "a", 1));
    ASSERT_TRUE(put(dir, "b.bin", "bb", 2));
    ASSERT_TRUE(put(dir, "c.txt", "c", 1));
    ASSERT_TRUE(put(dir, "λ.bin", "l", 1));
    char from[PATH_MAX_LEN];
    char to[PATH_MAX_LEN];

    // A file moves with its bytes; a folder that is not empty moves whole.
    join(from, sizeof from, dir, "a.bin");
    join(to, sizeof to, dir, "moved.bin");
    EXPECT_TRUE(host_rename(from, to));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)kind_of(dir, "a.bin"));
    EXPECT_TRUE(holds(dir, "moved.bin", "a", 1));
    join(from, sizeof from, dir, "folder");
    join(to, sizeof to, dir, "folder2");
    EXPECT_TRUE(host_rename(from, to));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)kind_of(dir, "folder"));
    EXPECT_TRUE(holds(dir, "folder2/sub/in.bin", "in", 2));

    // Onto an existing file: DOS's refusal, where SDL would replace; both stay as they were.
    join(from, sizeof from, dir, "moved.bin");
    join(to, sizeof to, dir, "b.bin");
    EXPECT_FALSE(host_rename(from, to));
    EXPECT_TRUE(holds(dir, "moved.bin", "a", 1));
    EXPECT_TRUE(holds(dir, "b.bin", "bb", 2));
    // Another letter case of the same name is the same file.
    join(from, sizeof from, dir, "c.txt");
    join(to, sizeof to, dir, "C.TXT");
    EXPECT_FALSE(host_rename(from, to));
    EXPECT_TRUE(holds(dir, "c.txt", "c", 1));

    // A missing from, a to in a missing folder, NULL.
    join(from, sizeof from, dir, "missing.bin");
    join(to, sizeof to, dir, "new.bin");
    EXPECT_FALSE(host_rename(from, to));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)kind_of(dir, "new.bin"));
    join(from, sizeof from, dir, "b.bin");
    join(to, sizeof to, dir, "nowhere/b.bin");
    EXPECT_FALSE(host_rename(from, to));
    EXPECT_TRUE(holds(dir, "b.bin", "bb", 2));
    EXPECT_FALSE(host_rename(NULL, to));
    EXPECT_FALSE(host_rename(from, NULL));

    // UTF-8 names both ways.
    join(from, sizeof from, dir, "λ.bin");
    join(to, sizeof to, dir, "größe_λ.bin");
    EXPECT_TRUE(host_rename(from, to));
    EXPECT_EQ((int)HOST_PATH_NONE, (int)kind_of(dir, "λ.bin"));
    EXPECT_TRUE(holds(dir, "größe_λ.bin", "l", 1));
}

// ASCII letters' case ignored and '/' taken as the folder separator.
static char fold(char c)
{
    if (c >= 'a' && c <= 'z') {
        return (char)(c - 'a' + 'A');
    }
    return c == '/' ? FOLDER_SEP : c;
}

// D-7, TA-1.0.1.2 §8: the test program's own folder, as SDL gives it.
UTEST(files, program_folder)
{
    const char *folder = host_program_folder();
    ASSERT_TRUE(folder != NULL);
    size_t len = strlen(folder);
    ASSERT_GT(len, (size_t)0);
    EXPECT_TRUE(folder[len - 1] == FOLDER_SEP);

    // SJPORT_TEST_PROGRAM's folder with its separator: everything up to its last '/'.
    const char *program = SJPORT_TEST_PROGRAM;
    const char *slash = strrchr(program, '/');
    ASSERT_TRUE(slash != NULL);
    size_t want_len = (size_t)(slash - program) + 1;
    bool same = len == want_len;
    for (size_t i = 0; same && i < len; i++) {
        same = fold(folder[i]) == fold(program[i]);
    }
    EXPECT_TRUE(same);
    if (!same) {
        printf("   host_program_folder: %s\n   the test program: %s\n", folder, program);
    }

    // The folder joined with the program's file name is that program, a file of some size.
    char path[PATH_MAX_LEN];
    snprintf(path, sizeof path, "%s%s", folder, slash + 1);
    uint64_t size = 0;
    EXPECT_EQ((int)HOST_PATH_FILE, (int)host_path_kind(path, &size));
    EXPECT_GT(size, (uint64_t)0);

    // SDL's string, not a copy: the same pointer again.
    EXPECT_TRUE(host_program_folder() == folder);
}

// D-7: SDL's environment, which CTest's ENVIRONMENT property fills before the process starts.
UTEST(files, getenv)
{
    EXPECT_TRUE(host_getenv("SJPORT_TEST_HOST_GETENV_NEVER_SET") == NULL);
    EXPECT_TRUE(host_getenv(NULL) == NULL);
    if (getenv("SJPORT_TEST_HOST_GETENV") == NULL) {
        UTEST_SKIP("SJPORT_TEST_HOST_GETENV is unset: run through CTest");
    }
    const char *value = host_getenv("SJPORT_TEST_HOST_GETENV");
    ASSERT_TRUE(value != NULL);
    EXPECT_STREQ("a b=c", value);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
