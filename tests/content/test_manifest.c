// [DR-1.0.1 #54] content.manifest (TA-1.0.1.2 §4.2, §8, AD-6; TA-1.0.1 §4.6; coding plan CP_54
// §4): the committed table and content_manifest_find, and, with SJPORT_GAME_DIR set, FL-1's check
// of the sandbox and a read of every manifest name in it. SJPORT_GAME_DIR names SJ_decomp's
// sandbox, never the GOG folder (TA-1.0.1.2 AD-11); without it the sandbox case skips with a
// message, which is no evidence. tools/tests/test_content_manifest.py derives the table again
// from the sandbox and the traced runs.

// The sandbox case's getenv is the C library's; MSVC's CRT asks for _dupenv_s instead, which is
// not portable C (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/content/content.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// AD-6's counts in the sandbox (TA-1.0.1.2 AD-6; coding plan CP_54 §1).
#define MANIFEST_COUNT 714
#define MANIFEST_REQUIRED 669
#define MANIFEST_OPTIONAL 45

// DOS's characters in a name besides the letters and digits; never a lower-case letter.
static bool dos_char(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           (c != '\0' && strchr("!#$%&'()-@^_`{}~", c) != NULL);
}

// An upper-case 8.3 name: 1 to 8 characters, then a dot and 1 to 3 characters.
static bool upper_83(const char *name)
{
    size_t base = 0;
    size_t ext = 0;
    bool dot = false;
    for (const char *p = name; *p != '\0'; p++) {
        if (*p == '.') {
            if (dot) {
                return false;
            }
            dot = true;
        } else if (!dos_char(*p)) {
            return false;
        } else if (dot) {
            ext++;
        } else {
            base++;
        }
    }
    return base >= 1 && base <= 8 && dot && ext >= 1 && ext <= 3;
}

// name with ASCII A-Z lower-cased into out (size bytes); false when it does not fit.
static bool lower_copy(const char *name, char *out, size_t size)
{
    size_t n = strlen(name);
    if (n + 1 > size) {
        return false;
    }
    for (size_t i = 0; i <= n; i++) {
        char c = name[i];
        out[i] = c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
    }
    return true;
}

UTEST(manifest, table)
{
    size_t count = 0;
    const ContentEntry *table = content_manifest(&count);
    ASSERT_TRUE(table != NULL);
    ASSERT_EQ((size_t)MANIFEST_COUNT, count);
    EXPECT_TRUE(content_manifest(NULL) == table);
    size_t required = 0;
    size_t optional = 0;
    for (size_t i = 0; i < count; i++) {
        ASSERT_TRUE(table[i].name != NULL);
        EXPECT_TRUE(upper_83(table[i].name));
        if (i > 0) {
            // Strictly ascending in byte order: sorted and unique.
            EXPECT_LT(strcmp(table[i - 1].name, table[i].name), 0);
        }
        if (table[i].need == CONTENT_REQUIRED) {
            required++;
        } else if (table[i].need == CONTENT_OPTIONAL) {
            optional++;
        }
    }
    EXPECT_EQ((size_t)MANIFEST_REQUIRED, required);
    EXPECT_EQ((size_t)MANIFEST_OPTIONAL, optional);
}

UTEST(manifest, find)
{
    size_t count = 0;
    const ContentEntry *table = content_manifest(&count);
    ASSERT_TRUE(table != NULL);
    ASSERT_EQ((size_t)MANIFEST_COUNT, count);
    size_t found = 0;
    for (size_t i = 0; i < count; i++) {
        char lower[16];
        ASSERT_TRUE(lower_copy(table[i].name, lower, sizeof lower));
        EXPECT_TRUE(content_manifest_find(table[i].name) == &table[i]);
        EXPECT_TRUE(content_manifest_find(lower) == &table[i]);
        if (content_manifest_find(lower) == &table[i]) {
            found++;
        }
    }
    EXPECT_EQ(count, found);

    const ContentEntry *items = content_manifest_find("Items.Itm");
    ASSERT_TRUE(items != NULL);
    EXPECT_STREQ("ITEMS.ITM", items->name);
    EXPECT_EQ((int)CONTENT_REQUIRED, (int)items->need);
    const ContentEntry *song = content_manifest_find("st1_gr1.xmi");
    ASSERT_TRUE(song != NULL);
    EXPECT_STREQ("ST1_GR1.XMI", song->name);
    EXPECT_EQ((int)CONTENT_OPTIONAL, (int)song->need);

    // Outside the manifest: nothing, the current game's files, a longer name, a path, and a name
    // longer than any buffer an 8.3 name needs.
    EXPECT_TRUE(content_manifest_find(NULL) == NULL);
    EXPECT_TRUE(content_manifest_find("") == NULL);
    EXPECT_TRUE(content_manifest_find("DEFAULT.PTY") == NULL);
    EXPECT_TRUE(content_manifest_find("ITEMS.ITMX") == NULL);
    EXPECT_TRUE(content_manifest_find("ART\\ITEMS.ITM") == NULL);
    EXPECT_TRUE(content_manifest_find("ITEMS.ITMITEMS.ITMITEMS.ITMITEMS.ITMXXXX") == NULL);
}

// The sandbox: FL-1's check passes at its folder, and every manifest name, optional ones
// included, reads whole from it.
UTEST(manifest, sandbox)
{
    const char *game = getenv("SJPORT_GAME_DIR");
    if (game == NULL || game[0] == '\0') {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the sandbox's check and reads did not run");
    }
    ContentCheck check;
    EXPECT_TRUE(content_check(game, &check));
    EXPECT_TRUE(check.listed);
    EXPECT_EQ((size_t)0, check.missing);
    EXPECT_EQ((size_t)0, check.unreadable);
    EXPECT_EQ((size_t)0, check.first_count);
    ASSERT_TRUE(check.game_dir != NULL);
    EXPECT_STREQ(game, check.game_dir);
    content_check_free(&check);

    ASSERT_TRUE(content_set_installation(game));
    size_t count = 0;
    const ContentEntry *table = content_manifest(&count);
    ASSERT_EQ((size_t)MANIFEST_COUNT, count);
    size_t loaded = 0;
    for (size_t i = 0; i < count; i++) {
        void *data = NULL;
        size_t size = 0;
        ContentStatus status = content_load(table[i].name, &data, &size);
        EXPECT_EQ((int)CONTENT_OK, (int)status);
        // GETSPELL.BTN and OTARGET.BTN ship empty: an empty file reads as a block of size 0.
        if (status == CONTENT_OK && data != NULL) {
            loaded++;
        } else {
            printf("   not read: %s (status %d)\n", table[i].name, (int)status);
        }
        content_free(data);
    }
    EXPECT_EQ(count, loaded);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
