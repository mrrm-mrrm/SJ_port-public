// [DR-1.0.1 #34] [DR-1.0.1 #60] host.box_files (TA-1.0.1.1 §4.1 Box and log; coding plan CP_34
// §4): the box's stderr fallback under the dummy driver, the log, and the file helpers over UTF-8
// paths (TA-1.0.1 AD-24), in the test's scratch folder. #60: the folder dialog under the dummy
// driver (TA-1.0.1.2 §4.3; coding plan CP_60 §4).
#include "host/host.h"

#include <string.h>

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

#define SCRATCH SJPORT_TEST_SCRATCH

// The file exists and holds exactly these bytes, NUL-terminated by host_load_file.
static bool file_is(const char *path, const void *bytes, size_t n)
{
    size_t size = 0;
    char *data = host_load_file(path, &size);
    bool same = data != NULL && size == n && memcmp(data, bytes, n) == 0 && data[n] == '\0';
    host_free(data);
    return same;
}

UTEST(box, dummy_writes_stderr)
{
    // A real box would wait for OK past CTest's 30-s timeout and fail the test.
    ASSERT_TRUE(host_init(true));
    host_message_box("host.box_files: the box's text, on stderr under the dummy driver");
    host_shutdown();
}

// [DR-1.0.1 #60] host_choose_folder under the dummy driver shows nothing and returns at once with
// out emptied (TA-1.0.1.2 §4.3; coding plan CP_60 §4, D-10). CTest also sets
// SDL_FILE_DIALOG_DRIVER=none, under which SDL's Windows dialog fails without opening, so not even
// a broken guard can open a dialog on the desktop.
UTEST(box, choose_folder_dummy)
{
    ASSERT_TRUE(host_init(true));
    char out[64] = "unchanged";
    EXPECT_FALSE(host_choose_folder("host.box_files: the dialog's title", out, sizeof out));
    EXPECT_STREQ("", out);
    char none[8] = "kept";
    EXPECT_FALSE(host_choose_folder(NULL, none, sizeof none));
    EXPECT_STREQ("", none);
    EXPECT_FALSE(host_choose_folder("title", NULL, 64));
    char zero[4] = "abc";
    EXPECT_FALSE(host_choose_folder("title", zero, 0));
    EXPECT_STREQ("abc", zero); // size 0: nothing written
    host_shutdown();
}

UTEST(log, returns)
{
    host_log("host.box_files: log %d %s", 42, "returns");
    ASSERT_TRUE(true);
}

UTEST(files, load_and_save)
{
    ASSERT_TRUE(host_make_dirs(SCRATCH));

    // Binary bytes round-trip unchanged (no text-mode translation of 1Ah, 0Dh 0Ah).
    static const uint8_t bytes[] = {0x00, 0x1A, 0xFF, 0x0D, 0x0A, 0x00};
    ASSERT_TRUE(host_save_file(SCRATCH "/bytes.bin", bytes, sizeof bytes));
    ASSERT_TRUE(file_is(SCRATCH "/bytes.bin", bytes, sizeof bytes));

    // An empty file loads non-NULL with size 0; a missing one gives NULL.
    ASSERT_TRUE(host_save_file(SCRATCH "/empty.bin", NULL, 0));
    size_t size = 99;
    char *data = host_load_file(SCRATCH "/empty.bin", &size);
    ASSERT_TRUE(data != NULL);
    EXPECT_EQ((int)size, 0);
    EXPECT_EQ((int)data[0], 0);
    host_free(data);
    EXPECT_TRUE(host_load_file(SCRATCH "/missing.bin", &size) == NULL);

    // A UTF-8 name outside the ANSI code page ("größe_λ.bin").
    static const char text[] = "größe λ";
    ASSERT_TRUE(host_save_file(SCRATCH "/größe_λ.bin", text, strlen(text)));
    EXPECT_TRUE(file_is(SCRATCH "/größe_λ.bin", text, strlen(text)));

    // The folder must exist; host_free(NULL) is safe.
    EXPECT_FALSE(host_save_file(SCRATCH "/nowhere/x.bin", "x", 1));
    host_free(NULL);
}

// [DR-1.0.1 #59] host_save_file writes the whole file through host's own loop (coding plan CP_59
// D-2, §4). SDL_SaveFile, which it replaces, answered true for NULL data with a size above 0 and
// left an empty file: the first check is the regression test.
UTEST(files, save_whole)
{
    ASSERT_TRUE(host_make_dirs(SCRATCH "/save_whole"));
    const char *refused = SCRATCH "/save_whole/refused.bin";
    ASSERT_EQ((int)host_path_kind(refused, NULL), (int)HOST_PATH_NONE);
    EXPECT_FALSE(host_save_file(refused, NULL, 5));
    EXPECT_EQ((int)host_path_kind(refused, NULL), (int)HOST_PATH_NONE);

    // 300,000 patterned bytes round-trip whole.
    enum { BIG = 300000 };
    static uint8_t big[BIG];
    for (size_t i = 0; i < BIG; i++) {
        big[i] = (uint8_t)(i * 31u + (i >> 8) + 7u);
    }
    ASSERT_NE((int)big[1], (int)big[2]);
    ASSERT_TRUE(host_save_file(SCRATCH "/save_whole/big.bin", big, BIG));
    uint64_t size = 0;
    EXPECT_EQ((int)host_path_kind(SCRATCH "/save_whole/big.bin", &size), (int)HOST_PATH_FILE);
    EXPECT_EQ((long long)size, (long long)BIG);
    EXPECT_TRUE(file_is(SCRATCH "/save_whole/big.bin", big, BIG));

    // A longer file is replaced by 3 bytes: "wb" empties it first.
    ASSERT_TRUE(host_save_file(SCRATCH "/save_whole/big.bin", "abc", 3));
    EXPECT_TRUE(file_is(SCRATCH "/save_whole/big.bin", "abc", 3));

    // A NULL path is refused.
    EXPECT_FALSE(host_save_file(NULL, "abc", 3));
}

UTEST(files, make_dirs)
{
    ASSERT_TRUE(host_make_dirs(SCRATCH "/dirs/a/b/c"));
    EXPECT_TRUE(host_save_file(SCRATCH "/dirs/a/b/c/x.bin", "x", 1));
    EXPECT_TRUE(host_make_dirs(SCRATCH "/dirs/a/b/c"));
}

UTEST(files, copy_tree)
{
    // A tree with nested files and an empty folder.
    ASSERT_TRUE(host_make_dirs(SCRATCH "/tree/src/sub/deeper"));
    ASSERT_TRUE(host_make_dirs(SCRATCH "/tree/src/empty"));
    static const uint8_t three[] = {0x00, 0x1A, 0xFF};
    ASSERT_TRUE(host_save_file(SCRATCH "/tree/src/one.txt", "1", 1));
    ASSERT_TRUE(host_save_file(SCRATCH "/tree/src/sub/two.txt", "22", 2));
    ASSERT_TRUE(host_save_file(SCRATCH "/tree/src/sub/deeper/three.bin", three, sizeof three));

    // Into a destination whose parents are missing.
    ASSERT_TRUE(host_copy_tree(SCRATCH "/tree/src", SCRATCH "/tree/dst/x/y"));
    EXPECT_TRUE(file_is(SCRATCH "/tree/dst/x/y/one.txt", "1", 1));
    EXPECT_TRUE(file_is(SCRATCH "/tree/dst/x/y/sub/two.txt", "22", 2));
    EXPECT_TRUE(file_is(SCRATCH "/tree/dst/x/y/sub/deeper/three.bin", three, sizeof three));
    EXPECT_TRUE(host_save_file(SCRATCH "/tree/dst/x/y/empty/new.txt", "n", 1));

    // A second copy replaces a changed file.
    ASSERT_TRUE(host_save_file(SCRATCH "/tree/src/one.txt", "changed", 7));
    ASSERT_TRUE(host_copy_tree(SCRATCH "/tree/src", SCRATCH "/tree/dst/x/y"));
    EXPECT_TRUE(file_is(SCRATCH "/tree/dst/x/y/one.txt", "changed", 7));

    // The source must be a folder.
    EXPECT_FALSE(host_copy_tree(SCRATCH "/tree/nosuch", SCRATCH "/tree/dst2"));
    EXPECT_FALSE(host_copy_tree(SCRATCH "/tree/src/one.txt", SCRATCH "/tree/dst3"));
}

UTEST_MAIN()
