/* C23 <stdbit.h>: every operation at every width (8, 16 and 32 bits), against bit-by-bit reference loops, and the
 * type-generic macros against the suffixed functions. The 64-bit forms are not provided yet.
 */
#include <stdbit.h>
#include "test.h"

typedef unsigned long long u64;

static unsigned ref_lz(u64 v, int w) { unsigned n = 0; for (int i = w - 1; i >= 0 && !((v >> i) & 1); i--) n++; return n; }
static unsigned ref_lo(u64 v, int w) { unsigned n = 0; for (int i = w - 1; i >= 0 && ((v >> i) & 1); i--) n++; return n; }
static unsigned ref_tz(u64 v, int w) { unsigned n = 0; for (int i = 0; i < w && !((v >> i) & 1); i++) n++; return n; }
static unsigned ref_to(u64 v, int w) { unsigned n = 0; for (int i = 0; i < w && ((v >> i) & 1); i++) n++; return n; }
static unsigned ref_ones(u64 v, int w) { unsigned n = 0; for (int i = 0; i < w; i++) n += (v >> i) & 1; return n; }

static const u64 values[] = {
    0, 1, 2, 3, 0x7f, 0x80, 0xff, 0x100, 0x1234, 0x7fff, 0x8000, 0xffff, 0x10000,
    0x12345678UL, 0x80000000UL, 0xffffffffUL, 0x100000000ULL, 0x123456789ABCDEF0ULL,
    0x8000000000000000ULL, 0xffffffffffffffffULL, 0x5555555555555555ULL, 0xAAAAAAAAAAAAAAAAULL
};
#define NVALUES (sizeof(values) / sizeof(values[0]))

#define CHECK(S, T, W)                                                                                   \
static void check_##S(u64 raw)                                                                           \
{                                                                                                        \
    T   v = (T)raw;                                                                                      \
    u64 m = (W) == 64 ? ~0ULL : ((1ULL << (W)) - 1);                                                     \
    u64 r = raw & m;                                                                                     \
    unsigned lz = ref_lz(r, W), lo = ref_lo(r, W), tz = ref_tz(r, W), to = ref_to(r, W), ones = ref_ones(r, W); \
    unsigned bw = (W) - lz;                                                                              \
                                                                                                         \
    assertEqual(stdc_leading_zeros_##S(v), lz);                                                          \
    assertEqual(stdc_leading_ones_##S(v), lo);                                                           \
    assertEqual(stdc_trailing_zeros_##S(v), tz);                                                         \
    assertEqual(stdc_trailing_ones_##S(v), to);                                                          \
    assertEqual(stdc_first_leading_one_##S(v), lz == (W) ? 0 : lz + 1);                                  \
    assertEqual(stdc_first_leading_zero_##S(v), lo == (W) ? 0 : lo + 1);                                 \
    assertEqual(stdc_first_trailing_one_##S(v), tz == (W) ? 0 : tz + 1);                                 \
    assertEqual(stdc_first_trailing_zero_##S(v), to == (W) ? 0 : to + 1);                                \
    assertEqual(stdc_count_ones_##S(v), ones);                                                           \
    assertEqual(stdc_count_zeros_##S(v), (W) - ones);                                                    \
    assertEqual(stdc_has_single_bit_##S(v) ? 1 : 0, ones == 1);                                          \
    assertEqual(stdc_bit_width_##S(v), bw);                                                              \
    assertEqual(stdc_bit_floor_##S(v) == (T)(r ? 1ULL << (bw - 1) : 0), 1);                              \
    if (r <= (1ULL << ((W) - 1))) {      /* the next power of two is representable */                    \
        u64 ceilv = r <= 1 ? 1ULL : 1ULL << ((W) - ref_lz(r - 1, W));                                    \
        assertEqual(stdc_bit_ceil_##S(v) == (T)ceilv, 1);                                                \
    }                                                                                                    \
                                                                                                         \
    /* the type-generic forms agree with the suffixed ones */                                            \
    assertEqual(stdc_leading_zeros(v), stdc_leading_zeros_##S(v));                                       \
    assertEqual(stdc_leading_ones(v), stdc_leading_ones_##S(v));                                         \
    assertEqual(stdc_trailing_zeros(v), stdc_trailing_zeros_##S(v));                                     \
    assertEqual(stdc_trailing_ones(v), stdc_trailing_ones_##S(v));                                       \
    assertEqual(stdc_first_leading_one(v), stdc_first_leading_one_##S(v));                               \
    assertEqual(stdc_first_leading_zero(v), stdc_first_leading_zero_##S(v));                             \
    assertEqual(stdc_first_trailing_one(v), stdc_first_trailing_one_##S(v));                             \
    assertEqual(stdc_first_trailing_zero(v), stdc_first_trailing_zero_##S(v));                           \
    assertEqual(stdc_count_ones(v), stdc_count_ones_##S(v));                                             \
    assertEqual(stdc_count_zeros(v), stdc_count_zeros_##S(v));                                           \
    assertEqual(stdc_has_single_bit(v), stdc_has_single_bit_##S(v));                                     \
    assertEqual(stdc_bit_width(v), stdc_bit_width_##S(v));                                               \
    assertEqual(stdc_bit_floor(v) == stdc_bit_floor_##S(v), 1);                                          \
}

CHECK(uc, unsigned char, 8)
CHECK(us, unsigned short, 16)
CHECK(ui, unsigned int, 16)
CHECK(ul, unsigned long, 32)

static void test_widths(void)
{
    for (unsigned i = 0; i < NVALUES; i++) {
        check_uc(values[i]);
        check_us(values[i]);
        check_ui(values[i]);
        check_ul(values[i]);
    }
}

static void test_known(void)
{
    assertEqual(stdc_count_ones(7u), 3);
    assertEqual(stdc_leading_zeros((unsigned char)1), 7);
    assertEqual(stdc_leading_zeros(1u), 15);
    assertEqual(stdc_leading_zeros(1ul), 31);
    assertEqual(stdc_trailing_zeros(0x80u), 7);
    assertEqual(stdc_trailing_zeros(0u), 16);
    assertEqual(stdc_bit_width(0u), 0);
    assertEqual(stdc_bit_width(255u), 8);
    assertEqual(stdc_bit_floor(100u), 64);
    assertEqual(stdc_bit_ceil(100u), 128);
    assertEqual(stdc_bit_ceil(64u), 64);
    assertEqual(stdc_bit_ceil(0u), 1);
    assertEqual(stdc_has_single_bit(64u), 1);
    assertEqual(stdc_has_single_bit(65u), 0);
    assertEqual(stdc_has_single_bit(0u), 0);
    assertEqual(__STDC_ENDIAN_NATIVE__ == __STDC_ENDIAN_LITTLE__, 1);
    assertEqual(__STDC_VERSION_STDBIT_H__ >= 202311L, 1);
}

static int evals;
static unsigned bump(void) { evals++; return 12u; }

static void test_single_evaluation(void)
{
    evals = 0;
    assertEqual(stdc_count_ones(bump()), 2);
    assertEqual(evals, 1);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("stdbit");
    suite_add_test(test_widths);
    suite_add_test(test_known);
    suite_add_test(test_single_evaluation);
    return suite_run();
}
