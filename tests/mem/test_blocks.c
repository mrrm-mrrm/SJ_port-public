// [DR-1.0.1 #53] mem.blocks (TA-1.0.1.2 §4.1, §8, AD-2, AD-13 (b) and (c); coding plan CP_53 §4):
// engine/mem's mem_alloc, mem_free, mem_free_wrapper and mem_reset, observed through its test
// header (engine/mem/mem_test.h).
//
// The exact results are static facts of the original: SJ_decomp src/common/mem.c (mem_alloc is
// malloc((uint16_t)size), then memset(s, 0, (uint16_t)size): the zero fill, and AD-13 (b)'s low
// word, which the port lifts) and SJ_decomp docs/analysis/rtl.md "Far heap" (farmalloc gives NULL
// for 0 bytes; farfree ignores NULL). Every case starts from mem_reset and no injected failure,
// checks each block non-NULL before its bytes, ends with no live block, and passes alone. No host,
// no window, no box.
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

// A fresh case: no live block and no injected failure.
static void begin(void)
{
    mem_reset();
    mem_test_fail_alloc(0);
}

// Whether all n bytes at p are value.
static bool all_bytes(const uint8_t *p, size_t n, uint8_t value)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != value) {
            return false;
        }
    }
    return true;
}

// A block's pattern: byte i is (seed + 7 i) mod 256.
static void pattern_fill(uint8_t *p, size_t n, uint8_t seed)
{
    for (size_t i = 0; i < n; i++) {
        p[i] = (uint8_t)(seed + 7u * (unsigned)i);
    }
}

static bool pattern_intact(const uint8_t *p, size_t n, uint8_t seed)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != (uint8_t)(seed + 7u * (unsigned)i)) {
            return false;
        }
    }
    return true;
}

// Zeros in every byte of every new block, also where a freed block left A5h. msvc-debug's CRT
// fills a new malloc block with CDh and ASan with BEh, so a port that does not zero fails there;
// in msvc-release the dirtied block, when it is reused, catches it.
UTEST(blocks, zero_fill)
{
    begin();
    uint8_t *dirty = mem_alloc("dirty", 4096);
    ASSERT_TRUE(dirty != NULL);
    memset(dirty, 0xA5, 4096);
    mem_free(dirty, NULL);
    EXPECT_EQ((size_t)0, mem_test_live());
    static const uint32_t sizes[3] = {4096, 1, 37};
    for (size_t i = 0; i < COUNT(sizes); i++) {
        uint8_t *block = mem_alloc("zero", sizes[i]);
        ASSERT_TRUE(block != NULL);
        EXPECT_TRUE(all_bytes(block, sizes[i], 0));
    }
    EXPECT_EQ((size_t)3, mem_test_live());
    mem_reset();
    EXPECT_EQ((size_t)0, mem_test_live());
}

// A size of 0 is NULL (farmalloc) and allocates nothing, so it does not count for the injected
// failure either (CP_53 D-2).
UTEST(blocks, size_zero)
{
    begin();
    EXPECT_TRUE(mem_alloc("x", 0) == NULL);
    EXPECT_EQ((size_t)0, mem_test_live());
    mem_test_fail_alloc(1);
    EXPECT_TRUE(mem_alloc("x", 0) == NULL);
    EXPECT_EQ((size_t)0, mem_test_live());
    // The countdown is still at the next allocation: this one fails, the one after succeeds.
    EXPECT_TRUE(mem_alloc("x", 16) == NULL);
    EXPECT_EQ((size_t)0, mem_test_live());
    uint8_t *block = mem_alloc("x", 16);
    ASSERT_TRUE(block != NULL);
    EXPECT_TRUE(all_bytes(block, 16, 0));
    EXPECT_EQ((size_t)1, mem_test_live());
    mem_free(block, NULL);
    EXPECT_EQ((size_t)0, mem_test_live());
}

// AD-13 (b): sizes of 64 KB and more are whole. The original took the low word: 65,536 gave NULL
// (0 bytes) and 65,541 gave 5 bytes. Each block is zero over its whole size, and its first and
// last byte hold what is written there; ASan bounds the last byte in clang-cl-asan-ubsan.
UTEST(blocks, large)
{
    begin();
    static const uint32_t sizes[4] = {65535u, 65536u, 65541u, 1048579u};
    uint8_t *blocks[4] = {NULL, NULL, NULL, NULL};
    for (size_t i = 0; i < COUNT(sizes); i++) {
        blocks[i] = mem_alloc("large", sizes[i]);
        ASSERT_TRUE(blocks[i] != NULL);
        EXPECT_TRUE(all_bytes(blocks[i], sizes[i], 0));
        blocks[i][0] = 0x5A;
        blocks[i][sizes[i] - 1] = 0xC3;
    }
    EXPECT_EQ((size_t)4, mem_test_live());
    for (size_t i = 0; i < COUNT(sizes); i++) {
        EXPECT_EQ(0x5A, blocks[i][0]);
        EXPECT_EQ(0xC3, blocks[i][sizes[i] - 1]);
        EXPECT_TRUE(all_bytes(blocks[i] + 1, sizes[i] - 2, 0));
    }
    for (size_t i = 0; i < COUNT(sizes); i++) {
        mem_free(blocks[i], NULL);
    }
    EXPECT_EQ((size_t)0, mem_test_live());
}

// mem_free of NULL does nothing (farfree), with a name or without, and through the wrapper.
UTEST(blocks, free_null)
{
    begin();
    uint8_t *block = mem_alloc("kept", 32);
    ASSERT_TRUE(block != NULL);
    pattern_fill(block, 32, 0x11);
    mem_free(NULL, NULL);
    mem_free(NULL, "opsf");
    mem_free_wrapper(NULL, NULL);
    EXPECT_EQ((size_t)1, mem_test_live());
    EXPECT_TRUE(pattern_intact(block, 32, 0x11));
    mem_free(block, NULL);
    EXPECT_EQ((size_t)0, mem_test_live());
}

// Live blocks freed from the middle of the list, its oldest end and its newest end, through the
// wrapper and with a name (AD-2: the named free frees, it keeps nothing). The rest keep their
// bytes. Under ASan a bad unlink shows as a use after free or a double free at the next walk or
// the next case's mem_reset.
UTEST(blocks, free_live)
{
    begin();
    uint8_t *a = mem_alloc("a", 24);
    uint8_t *b = mem_alloc("b", 24);
    uint8_t *c = mem_alloc("c", 24);
    uint8_t *d = mem_alloc("d", 24);
    ASSERT_TRUE(a != NULL);
    ASSERT_TRUE(b != NULL);
    ASSERT_TRUE(c != NULL);
    ASSERT_TRUE(d != NULL);
    pattern_fill(a, 24, 0xA0);
    pattern_fill(b, 24, 0xB0);
    pattern_fill(c, 24, 0xC0);
    pattern_fill(d, 24, 0xD0);
    EXPECT_EQ((size_t)4, mem_test_live());

    mem_free(c, NULL);
    EXPECT_EQ((size_t)3, mem_test_live());
    EXPECT_TRUE(pattern_intact(a, 24, 0xA0));
    EXPECT_TRUE(pattern_intact(b, 24, 0xB0));
    EXPECT_TRUE(pattern_intact(d, 24, 0xD0));

    mem_free(a, NULL);
    EXPECT_EQ((size_t)2, mem_test_live());
    EXPECT_TRUE(pattern_intact(b, 24, 0xB0));
    EXPECT_TRUE(pattern_intact(d, 24, 0xD0));

    mem_free_wrapper(d, NULL);
    EXPECT_EQ((size_t)1, mem_test_live());
    EXPECT_TRUE(pattern_intact(b, 24, 0xB0));

    mem_free(b, "opsf");
    EXPECT_EQ((size_t)0, mem_test_live());
}

// AD-13 (c): a pointer that is not a live block is left as it is (and logged in debug builds,
// which this test does not read: CP_53 R-4). Strays: a pointer inside a live block, a static
// object and a block of the C library's own malloc. A freed or reset block is not used as a
// stray: its value is indeterminate in C (CP_53 R-3).
static int stray_object;

UTEST(blocks, stray)
{
    begin();
    uint8_t *block = mem_alloc("p", 64);
    ASSERT_TRUE(block != NULL);
    pattern_fill(block, 64, 0x3C);
    uint8_t *foreign = malloc(16);
    ASSERT_TRUE(foreign != NULL);
    mem_free(block + 1, NULL);
    mem_free(&stray_object, NULL);
    mem_free(foreign, NULL);
    mem_free_wrapper(block + 1, NULL);
    EXPECT_EQ((size_t)1, mem_test_live());
    EXPECT_TRUE(pattern_intact(block, 64, 0x3C));
    // A double free under ASan if mem_free had freed it.
    free(foreign);
    mem_free(block, NULL);
    EXPECT_EQ((size_t)0, mem_test_live());
}

// mem_reset frees every live block, whatever frees came before; a second reset does nothing (a
// double free under ASan otherwise), and allocation goes on after it.
UTEST(blocks, reset)
{
    begin();
    static uint8_t *blocks[1000];
    for (size_t i = 0; i < COUNT(blocks); i++) {
        blocks[i] = mem_alloc("r", (uint32_t)(i % 300 + 1));
        ASSERT_TRUE(blocks[i] != NULL);
    }
    EXPECT_EQ((size_t)1000, mem_test_live());
    // The 333 blocks at indices 2, 5, ..., 998, from alternating ends: 2, 998, 5, 995, ...
    size_t low = 2;
    size_t high = 998;
    size_t freed = 0;
    while (low <= high) {
        mem_free(blocks[low], NULL);
        freed++;
        if (high != low) {
            mem_free(blocks[high], NULL);
            freed++;
        }
        low += 3;
        high -= 3;
    }
    EXPECT_EQ((size_t)333, freed);
    EXPECT_EQ((size_t)667, mem_test_live());
    mem_reset();
    EXPECT_EQ((size_t)0, mem_test_live());
    mem_reset();
    EXPECT_EQ((size_t)0, mem_test_live());
    uint8_t *after = mem_alloc("after", 8);
    ASSERT_TRUE(after != NULL);
    EXPECT_EQ((size_t)1, mem_test_live());
    mem_free(after, NULL);
    EXPECT_EQ((size_t)0, mem_test_live());
}

// TA-1.0.1.2 §4.1's injected failure: the n-th allocation from now fails, and a failure adds no
// live block; 0 and less mean none.
UTEST(blocks, injected_failure)
{
    begin();
    mem_test_fail_alloc(3);
    void *first = mem_alloc("f", 8);
    void *second = mem_alloc("f", 8);
    void *third = mem_alloc("f", 8);
    void *fourth = mem_alloc("f", 8);
    EXPECT_TRUE(first != NULL);
    EXPECT_TRUE(second != NULL);
    EXPECT_TRUE(third == NULL);
    EXPECT_TRUE(fourth != NULL);
    EXPECT_EQ((size_t)3, mem_test_live());

    mem_test_fail_alloc(1);
    EXPECT_TRUE(mem_alloc("f", 8) == NULL);
    EXPECT_EQ((size_t)3, mem_test_live());

    mem_test_fail_alloc(2);
    mem_test_fail_alloc(0);
    for (int i = 0; i < 4; i++) {
        EXPECT_TRUE(mem_alloc("f", 8) != NULL);
    }
    EXPECT_EQ((size_t)7, mem_test_live());

    mem_test_fail_alloc(-4);
    for (int i = 0; i < 4; i++) {
        EXPECT_TRUE(mem_alloc("f", 8) != NULL);
    }
    EXPECT_EQ((size_t)11, mem_test_live());

    mem_reset();
    EXPECT_EQ((size_t)0, mem_test_live());
}

UTEST_MAIN()

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
