// [DR-1.0.1 #54] content.lib (TA-1.0.1.2 §4.2 "LIB entries", §2 Exact results, §8; coding plan
// CP_54 §4, D-8, D-10): content_lib_entry on archives the test builds (suite lib_fake), and every
// entry of the sandbox's nine archives against SJ_decomp's tools/fmt/lib.py (suite lib_sandbox,
// the oracle). The CTest fixture content.lib_extract (tests/content/lib_py.cmake) runs
// lib.py <SJPORT_GAME_DIR> --out CONTENT_LIB_PY_OUT --raw, which writes <STEM>/index.tsv and one
// <NNN>.bin per entry. Without SJPORT_GAME_DIR the oracle suite skips with a message, which is no
// evidence; with it set, a missing extract fails. SJPORT_GAME_DIR names SJ_decomp's sandbox, never
// the GOG folder (TA-1.0.1.2 AD-11). The layout is SJ_decomp docs/formats/LIB.md "Layout".

// getenv and fopen are the C library's; MSVC's CRT asks for _dupenv_s and fopen_s, which are not
// portable C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/content/content.h"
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
#ifndef CONTENT_LIB_PY_OUT
#error "CONTENT_LIB_PY_OUT names lib.py's extract (tests/CMakeLists.txt)"
#endif

#define SCRATCH SJPORT_TEST_SCRATCH
#define FAKE SCRATCH "/lib_fake"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define EMPTY_SLOT 0xFFFFFFFFu
#define TILE 585u

// ------------------------------------------------------------------------------------- helpers

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

// A table of slots u32 slots, every one empty.
static void empty_table(uint8_t *p, size_t slots)
{
    for (size_t i = 0; i < slots; i++) {
        put32(p + 4 * i, EMPTY_SLOT);
    }
}

static bool put(const char *name, const void *bytes, size_t n)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", FAKE, name);
    return host_save_file(path, bytes, n);
}

// The archives every lib_fake case reads. DRESS7.LIB: 256 slots, entries 0 (AAA), 1 (BBBBB) and
// 3 (CCCCCCC), slot 2 empty.
static uint8_t dress7[1024 + 3 + 5 + 7];
// STORY.LIB: 100 slots, entry 0 the 624 bytes 400-1023, entry 1 the 700 bytes after; bytes
// 400-1023 are the offsets a 256-slot reading would take for slots 100-255 (1024 + 4 (k - 100)),
// so that reading would return data for 100 and 150 and make entry 1 empty.
static uint8_t story[1024 + 700];
// TILE5.LIB: two whole tiles and 100 bytes of a third.
static uint8_t tile5[2 * TILE + 100];
// ICON9.LIB: 256 slots, entry 0 empty (slots 0 and 1 equal), 1 (DDDD), 2 (EEE).
static uint8_t icon9[1024 + 4 + 3];
// Malformed: shorter than the table; an offset past the end; a next offset below the entry's.
static uint8_t shortlib[100];
static uint8_t past[1100];
static uint8_t down[1100];

static void build_archives(void)
{
    empty_table(dress7, 256);
    put32(dress7 + 0, 1024);
    put32(dress7 + 4, 1027);
    put32(dress7 + 12, 1032);
    memcpy(dress7 + 1024, "AAABBBBBCCCCCCC", 15);

    empty_table(story, 100);
    put32(story + 0, 400);
    put32(story + 4, 1024);
    for (uint32_t k = 100; k < 256; k++) {
        put32(story + 4 * k, 1024 + 4 * (k - 100));
    }
    for (size_t i = 1024; i < sizeof story; i++) {
        story[i] = (uint8_t)(i * 3);
    }

    for (size_t i = 0; i < sizeof tile5; i++) {
        tile5[i] = (uint8_t)(i * 7);
    }

    empty_table(icon9, 256);
    put32(icon9 + 0, 1024);
    put32(icon9 + 4, 1024);
    put32(icon9 + 8, 1028);
    memcpy(icon9 + 1024, "DDDDEEE", 7);

    memset(shortlib, 0, sizeof shortlib);
    memset(past, 0, sizeof past);
    empty_table(past, 256);
    put32(past, 5000);
    memset(down, 0, sizeof down);
    empty_table(down, 256);
    put32(down + 0, 1050);
    put32(down + 4, 1030);
}

// Writes the fake archives and makes their folder the installation.
static bool use_fake(void)
{
    build_archives();
    return host_make_dirs(FAKE) && put("DRESS7.LIB", dress7, sizeof dress7) &&
           put("STORY.LIB", story, sizeof story) && put("TILE5.LIB", tile5, sizeof tile5) &&
           put("ICON9.LIB", icon9, sizeof icon9) && put("SHORT.LIB", shortlib, sizeof shortlib) &&
           put("PAST.LIB", past, sizeof past) && put("DOWN.LIB", down, sizeof down) &&
           put("HELD.LIB", dress7, sizeof dress7) && content_set_installation(FAKE);
}

// content_lib_entry gives OK with exactly these n bytes.
static bool entry_is(const char *lib, uint16_t index, const void *bytes, size_t n)
{
    void *data = NULL;
    size_t size = 0;
    ContentStatus status = content_lib_entry(lib, index, &data, &size);
    bool same = status == CONTENT_OK && data != NULL && size == n &&
                (n == 0 || memcmp(data, bytes, n) == 0);
    content_free(data);
    return same;
}

// content_lib_entry gives status, with data NULL and size 0 (both set to other values first).
static bool entry_fails(const char *lib, uint16_t index, ContentStatus status)
{
    static char other;
    void *data = &other;
    size_t size = 99;
    ContentStatus got = content_lib_entry(lib, index, &data, &size);
    bool ok = got == status && data == NULL && size == 0;
    if (got == CONTENT_OK) {
        content_free(data);
    }
    return ok;
}

// ---------------------------------------------------------------------------- suite lib_fake

UTEST(lib_fake, table)
{
    ASSERT_TRUE(use_fake());
    EXPECT_TRUE(entry_is("DRESS7.LIB", 0, "AAA", 3));
    // Entry 1 ends at the next used slot's offset (slot 3), not at the empty slot 2's.
    EXPECT_TRUE(entry_is("DRESS7.LIB", 1, "BBBBB", 5));
    // The last entry ends at the end of the file.
    EXPECT_TRUE(entry_is("DRESS7.LIB", 3, "CCCCCCC", 7));
    static const uint16_t empty[] = {2, 4, 255, 256, 65535};
    for (size_t i = 0; i < sizeof empty / sizeof empty[0]; i++) {
        EXPECT_TRUE(entry_fails("DRESS7.LIB", empty[i], CONTENT_MISSING));
    }
    // Letter case ignored, in the lookup and in the kind.
    EXPECT_TRUE(entry_is("dress7.lib", 1, "BBBBB", 5));
    // NULL arguments.
    EXPECT_TRUE(entry_fails(NULL, 0, CONTENT_MISSING));
    size_t size = 0;
    EXPECT_EQ((int)CONTENT_MISSING, (int)content_lib_entry("DRESS7.LIB", 0, NULL, &size));
    void *data = NULL;
    EXPECT_EQ((int)CONTENT_MISSING, (int)content_lib_entry("DRESS7.LIB", 0, &data, NULL));
    EXPECT_TRUE(data == NULL);
}

UTEST(lib_fake, story_slots)
{
    ASSERT_TRUE(use_fake());
    EXPECT_TRUE(entry_is("STORY.LIB", 0, story + 400, 624));
    EXPECT_TRUE(entry_is("STORY.LIB", 1, story + 1024, 700));
    EXPECT_TRUE(entry_fails("STORY.LIB", 99, CONTENT_MISSING));
    EXPECT_TRUE(entry_fails("STORY.LIB", 100, CONTENT_MISSING));
    EXPECT_TRUE(entry_fails("STORY.LIB", 150, CONTENT_MISSING));
    EXPECT_TRUE(entry_is("story.lib", 1, story + 1024, 700));
}

UTEST(lib_fake, tiles)
{
    ASSERT_TRUE(use_fake());
    EXPECT_TRUE(entry_is("TILE5.LIB", 0, tile5, TILE));
    EXPECT_TRUE(entry_is("TILE5.LIB", 1, tile5 + TILE, TILE));
    EXPECT_TRUE(entry_is("tile5.lib", 1, tile5 + TILE, TILE));
    // A partial tile is no tile.
    EXPECT_TRUE(entry_fails("TILE5.LIB", 2, CONTENT_MISSING));
    EXPECT_TRUE(entry_fails("TILE5.LIB", 3, CONTENT_MISSING));
    EXPECT_TRUE(entry_fails("TILE5.LIB", 65535, CONTENT_MISSING));
}

UTEST(lib_fake, zero_length)
{
    ASSERT_TRUE(use_fake());
    void *data = NULL;
    size_t size = 99;
    EXPECT_EQ((int)CONTENT_OK, (int)content_lib_entry("ICON9.LIB", 0, &data, &size));
    EXPECT_TRUE(data != NULL);
    EXPECT_EQ((size_t)0, size);
    content_free(data);
    EXPECT_TRUE(entry_is("ICON9.LIB", 1, "DDDD", 4));
    EXPECT_TRUE(entry_is("ICON9.LIB", 2, "EEE", 3));
}

UTEST(lib_fake, malformed)
{
    ASSERT_TRUE(use_fake());
    EXPECT_TRUE(entry_fails("SHORT.LIB", 0, CONTENT_UNREADABLE));
    EXPECT_TRUE(entry_fails("PAST.LIB", 0, CONTENT_UNREADABLE));
    EXPECT_TRUE(entry_fails("DOWN.LIB", 0, CONTENT_UNREADABLE));
    // Past the table stays MISSING, whatever the archive holds.
    EXPECT_TRUE(entry_fails("SHORT.LIB", 256, CONTENT_MISSING));
}

UTEST(lib_fake, missing_held)
{
#ifndef _WIN32
    UTEST_SKIP("held files need Windows' sharing rules");
#endif
    ASSERT_TRUE(use_fake());
    EXPECT_TRUE(entry_fails("NOSUCH.LIB", 0, CONTENT_MISSING));
    EXPECT_TRUE(entry_is("HELD.LIB", 1, "BBBBB", 5));
    // SDL's read open shares only FILE_SHARE_READ, so it fails on a file held for appending.
    // Nothing returns while the file is held: the results are asserted after the close.
    FILE *held = fopen(FAKE "/HELD.LIB", "ab");
    ASSERT_TRUE(held != NULL);
    size_t n = 0;
    void *raw = host_load_file(FAKE "/HELD.LIB", &n);
    bool blocked = raw == NULL;
    host_free(raw);
    bool unreadable = entry_fails("HELD.LIB", 1, CONTENT_UNREADABLE);
    ASSERT_EQ(0, fclose(held));
    ASSERT_TRUE(blocked);
    EXPECT_TRUE(unreadable);
    EXPECT_TRUE(entry_is("HELD.LIB", 1, "BBBBB", 5));
}

// ------------------------------------------------------------------------- suite lib_sandbox

// LIB.md's table: the nine archives and their entry counts.
static const struct {
    const char *name;
    const char *stem;
    unsigned count;
} sandbox_libs[9] = {
    {"TILE0.LIB", "TILE0", 73},       {"TILE1.LIB", "TILE1", 71},   {"DRESS0.LIB", "DRESS0", 22},
    {"DRESS1.LIB", "DRESS1", 22},     {"DRESS2.LIB", "DRESS2", 22}, {"TNM0.LIB", "TNM0", 1},
    {"SPELLANM.LIB", "SPELLANM", 13}, {"ICON0.LIB", "ICON0", 30},   {"STORY.LIB", "STORY", 37},
};

// Every entry index.tsv lists: content_lib_entry equals <NNN>.bin in size and bytes. Returns the
// rows read; *same counts the entries that matched.
static unsigned compare_lib(const char *name, const char *stem, unsigned *same)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s/index.tsv", CONTENT_LIB_PY_OUT, stem);
    size_t n = 0;
    char *text = host_load_file(path, &n);
    if (text == NULL) {
        printf("   no extract: %s\n", path);
        return 0;
    }
    unsigned rows = 0;
    char *line = strchr(text, '\n'); // the header row
    while (line != NULL && line[1] != '\0') {
        line++;
        char *end = NULL;
        unsigned long index = strtoul(line, &end, 10);
        if (end == line || *end != '\t' || index > 65535) {
            printf("   bad row in %s\n", path);
            break;
        }
        rows++;
        char bin[512];
        snprintf(bin, sizeof bin, "%s/%s/%03lu.bin", CONTENT_LIB_PY_OUT, stem, index);
        size_t want_n = 0;
        void *want = host_load_file(bin, &want_n);
        void *got = NULL;
        size_t got_n = 0;
        ContentStatus status = content_lib_entry(name, (uint16_t)index, &got, &got_n);
        if (want != NULL && status == CONTENT_OK && got != NULL && got_n == want_n &&
            memcmp(got, want, want_n) == 0) {
            (*same)++;
        } else {
            printf("   differs: %s entry %lu (status %d, %zu bytes, lib.py %zu)\n", name, index,
                   (int)status, got_n, want_n);
        }
        content_free(got);
        host_free(want);
        line = strchr(line, '\n');
    }
    host_free(text);
    return rows;
}

UTEST(lib_sandbox, entries)
{
    const char *game = getenv("SJPORT_GAME_DIR");
    if (game == NULL || game[0] == '\0') {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the comparison with lib.py did not run");
    }
    ASSERT_TRUE(content_set_installation(game));
    unsigned total = 0;
    for (size_t i = 0; i < 9; i++) {
        unsigned same = 0;
        unsigned rows = compare_lib(sandbox_libs[i].name, sandbox_libs[i].stem, &same);
        EXPECT_EQ(sandbox_libs[i].count, rows);
        EXPECT_EQ(rows, same);
        total += same;
        // The entry count, and past the table or the last tile.
        EXPECT_TRUE(
            entry_fails(sandbox_libs[i].name, (uint16_t)sandbox_libs[i].count, CONTENT_MISSING));
        EXPECT_TRUE(entry_fails(sandbox_libs[i].name, 100, CONTENT_MISSING));
        EXPECT_TRUE(entry_fails(sandbox_libs[i].name, 256, CONTENT_MISSING));
    }
    EXPECT_EQ(291u, total);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
