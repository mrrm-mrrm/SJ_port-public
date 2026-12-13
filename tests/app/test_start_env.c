// [DR-1.0.1 #323] app.start_env (TA-1.0.1.10 §8, AD-16; coding plan CP_323 §4, D-2, D-5):
// app_start_env, a debug build's parse of SJPORT_START, on fixed strings (SE-1-SE-10). Every row
// starts from a preset request J = {MODULE_SF3, sf3_start_mode 5, otc 1 2 3, exit_code 9}: a
// well-formed value replaces the whole request with its MODULE_OTC one, any other value returns
// false and leaves J, and NULL (unset) returns true and leaves J. The process rows (the malformed
// value's message and exit 3 before the host, the two map fields, a replay and a release build that
// ignore it) are tests/CMakeLists.txt's app.start_env_*. Port-only: no original function.
#ifdef NDEBUG
#error "app_start_env exists only in debug builds (TA-1.0.1.10 AD-16): app.start_env is Debug-only"
#endif

#include "app/app.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "utest.h"

// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static ModuleRequest preset(void)
{
    return (ModuleRequest){.module = MODULE_SF3,
                           .sf3_start_mode = 5,
                           .otc_our_type = 1,
                           .otc_enemy_type = 2,
                           .otc_refusal = 3,
                           .exit_code = 9};
}

// Whether r still equals preset() in every field.
static bool kept(const ModuleRequest *r)
{
    const ModuleRequest j = preset();
    return r->module == j.module && r->sf3_start_mode == j.sf3_start_mode &&
           r->otc_our_type == j.otc_our_type && r->otc_enemy_type == j.otc_enemy_type &&
           r->otc_refusal == j.otc_refusal && r->exit_code == j.exit_code;
}

// A well-formed value: true and the whole request MODULE_OTC with those numbers.
#define EXPECT_OTC(value, our, enemy, refusal)                                                     \
    do {                                                                                           \
        ModuleRequest r_ = preset();                                                               \
        EXPECT_TRUE(app_start_env((value), &r_));                                                  \
        EXPECT_EQ(N(MODULE_OTC), N(r_.module));                                                    \
        EXPECT_EQ(N(our), N(r_.otc_our_type));                                                     \
        EXPECT_EQ(N(enemy), N(r_.otc_enemy_type));                                                 \
        EXPECT_EQ(N(refusal), N(r_.otc_refusal));                                                  \
        EXPECT_EQ(0, N(r_.sf3_start_mode));                                                        \
        EXPECT_EQ(0, N(r_.exit_code));                                                             \
    } while (0)

// Each value rejected: false and J kept.
static void expect_rejected(int *utest_result, const char *const *values, size_t count)
{
    ASSERT_TRUE(count > 0);
    for (size_t i = 0; i < count; i++) {
        ModuleRequest r = preset();
        bool parsed = app_start_env(values[i], &r);
        EXPECT_FALSE(parsed);
        EXPECT_TRUE(kept(&r));
        if (parsed || !kept(&r)) {
            UTEST_PRINTF("  the value of row %zu: '%s'\n", i, values[i]);
        }
    }
}

// SE-1: distinct values in the three numeric fields, so a parse reusing one field fails.
UTEST(start_env, se1_well_formed) { EXPECT_OTC("OTC 7 99 100", 7, 99, 100); }

// SE-2: 0 in each field, each different from J's.
UTEST(start_env, se2_zeros) { EXPECT_OTC("OTC 0 0 0", 0, 0, 0); }

// SE-3: 255, the bound, in each field.
UTEST(start_env, se3_upper_bound) { EXPECT_OTC("OTC 255 255 255", 255, 255, 255); }

// SE-4: 256 in each field in turn.
UTEST(start_env, se4_past_the_bound)
{
    static const char *const values[] = {"OTC 256 0 0", "OTC 0 256 0", "OTC 0 0 256"};
    expect_rejected(utest_result, values, COUNT(values));
}

// SE-5: three, two, one and five fields.
UTEST(start_env, se5_field_count)
{
    static const char *const values[] = {"OTC", "OTC 1", "OTC 1 1", "OTC 1 1 0 0"};
    expect_rejected(utest_result, values, COUNT(values));
}

// SE-6: runs of spaces and tabs before, between and after; a line end and commas are no separators.
UTEST(start_env, se6_separators)
{
    EXPECT_OTC("\tOTC  1\t2 3 ", 1, 2, 3);
    static const char *const values[] = {"OTC 1 1 0\n", "OTC,1,1,0"};
    expect_rejected(utest_result, values, COUNT(values));
}

// SE-7: the word's case and length, and the other modules' words. [DR-1.0.1 #326] "OTD": the
// word's third letter compared too.
UTEST(start_env, se7_the_word)
{
    static const char *const values[] = {"otc 1 1 0", "OT 1 1 0", "OTCX 1 1 0",
                                         "SF3 2",     "SJ",       "OTD 1 1 0"};
    expect_rejected(utest_result, values, COUNT(values));
}

// SE-8: leading zeros allowed; a sign, a letter, a bad last byte and 2^64 + 1 (which wraps to 1 in
// 64 bits, so only the per-digit bound rejects it) refused.
UTEST(start_env, se8_digits)
{
    EXPECT_OTC("OTC 007 1 0", 7, 1, 0);
    static const char *const values[] = {"OTC -1 1 0", "OTC +1 1 0", "OTC 1a 1 0", "OTC 1 1 0x",
                                         "OTC 18446744073709551617 1 0"};
    expect_rejected(utest_result, values, COUNT(values));
}

// SE-9: the empty value and values of blanks only are malformed, not unset.
UTEST(start_env, se9_empty)
{
    static const char *const values[] = {"", "   ", "\t"};
    expect_rejected(utest_result, values, COUNT(values));
}

// SE-10: unset leaves the request.
UTEST(start_env, se10_unset)
{
    ModuleRequest r = preset();
    EXPECT_TRUE(app_start_env(NULL, &r));
    EXPECT_TRUE(kept(&r));
}

UTEST_MAIN();
