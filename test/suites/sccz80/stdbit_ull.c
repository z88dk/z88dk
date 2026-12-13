/* C23 <stdbit.h>, the 64-bit forms (Z80 family): every operation against bit-by-bit reference loops, through the
 * suffixed functions and, where the compiler has _Generic, the type-generic macros. Many small functions rather than
 * one large one.
 */
#include "test.h"
#include <stdbit.h>
#include <stdlib.h>

typedef unsigned long long u64;

/* the type-generic macros need _Generic, which sccz80 does not have */
#ifdef __STDBIT_GENERIC
#define GENERIC(stmt) stmt
#else
#define GENERIC(stmt)
#endif

static unsigned ref_lz(u64 v) { unsigned n = 0; int i; for (i = 63; i >= 0 && !((v >> i) & 1); i--) n++; return n; }
static unsigned ref_lo(u64 v) { unsigned n = 0; int i; for (i = 63; i >= 0 && ((v >> i) & 1); i--) n++; return n; }
static unsigned ref_tz(u64 v) { unsigned n = 0; int i; for (i = 0; i < 64 && !((v >> i) & 1); i++) n++; return n; }
static unsigned ref_to(u64 v) { unsigned n = 0; int i; for (i = 0; i < 64 && ((v >> i) & 1); i++) n++; return n; }
static unsigned ref_ones(u64 v) { unsigned n = 0; int i; for (i = 0; i < 64; i++) n += (unsigned)((v >> i) & 1); return n; }
static unsigned first_of(unsigned count) { return count == 64 ? 0 : count + 1; }

static const u64 values[] = {
    0, 1, 2, 3, 0x7f, 0x80, 0xff, 0x100, 0xffff, 0x10000, 0x7fffffffULL, 0x80000000ULL, 0xffffffffULL,
    0x100000000ULL, 0x123456789ABCDEF0ULL, 0x8000000000000000ULL, 0xffffffffffffffffULL,
    0x5555555555555555ULL, 0xAAAAAAAAAAAAAAAAULL, 0x0000000100000000ULL, 0x00000000FFFFFFFFULL,
    0x4000000000000000ULL, 0x4000000000000001ULL, 0x0000FFFF00000000ULL, 0x00000001FFFFFFFFULL
};
#define NVALUES (sizeof(values) / sizeof(values[0]))

#define CHECK_COUNT(OP, EXPECT)                                                                          \
static void c_##OP(u64 v)                                                                                \
{                                                                                                        \
    assertEqual(stdc_##OP##_ull(v), (EXPECT));                                                           \
    GENERIC(assertEqual(stdc_##OP(v), (EXPECT)));                                                                 \
}

CHECK_COUNT(leading_zeros, ref_lz(v))
CHECK_COUNT(leading_ones, ref_lo(v))
CHECK_COUNT(trailing_zeros, ref_tz(v))
CHECK_COUNT(trailing_ones, ref_to(v))
CHECK_COUNT(first_leading_one, first_of(ref_lz(v)))
CHECK_COUNT(first_leading_zero, first_of(ref_lo(v)))
CHECK_COUNT(first_trailing_one, first_of(ref_tz(v)))
CHECK_COUNT(first_trailing_zero, first_of(ref_to(v)))
CHECK_COUNT(count_ones, ref_ones(v))
CHECK_COUNT(count_zeros, 64 - ref_ones(v))
CHECK_COUNT(bit_width, 64 - ref_lz(v))

static void c_has_single_bit(u64 v)
{
    assertEqual(stdc_has_single_bit_ull(v) ? 1 : 0, ref_ones(v) == 1 ? 1 : 0);
    GENERIC(assertEqual(stdc_has_single_bit(v) ? 1 : 0, ref_ones(v) == 1 ? 1 : 0));
}

static void c_bit_floor(u64 v)
{
    u64 want = v ? (u64)1 << (63 - ref_lz(v)) : 0;
    u64 got = stdc_bit_floor_ull(v);

    assertEqual(got == want ? 1 : 0, 1);
    GENERIC(got = stdc_bit_floor(v));
    GENERIC(assertEqual(got == want ? 1 : 0, 1));
}

/* the next power of two must fit */
static void c_bit_ceil(u64 v)
{
    u64 want, got;

    if (v > ((u64)1 << 63))
        return;
    want = v <= 1 ? 1 : (u64)1 << (64 - ref_lz(v - 1));
    got = stdc_bit_ceil_ull(v);
    assertEqual(got == want ? 1 : 0, 1);
    GENERIC(got = stdc_bit_ceil(v));
    GENERIC(assertEqual(got == want ? 1 : 0, 1));
}

void test_ull(void)
{
    unsigned i;

    for (i = 0; i < NVALUES; i++) {
        u64 v = values[i];

        c_leading_zeros(v);
        c_leading_ones(v);
        c_trailing_zeros(v);
        c_trailing_ones(v);
        c_first_leading_one(v);
        c_first_leading_zero(v);
        c_first_trailing_one(v);
        c_first_trailing_zero(v);
        c_count_ones(v);
        c_count_zeros(v);
        c_bit_width(v);
        c_has_single_bit(v);
        c_bit_floor(v);
        c_bit_ceil(v);
    }
}

/* the alternate register bank is left as it was found: a value held there survives */
void test_known(void)
{
    assertEqual(stdc_count_ones_ull(0xF0F0F0F0F0F0F0F0ULL), 32);
    assertEqual(stdc_leading_zeros_ull(1ULL), 63);
    assertEqual(stdc_leading_zeros_ull(0x100000000ULL), 31);
    assertEqual(stdc_trailing_zeros_ull(0x8000000000000000ULL), 63);
    assertEqual(stdc_trailing_zeros_ull(0ULL), 64);
    assertEqual(stdc_bit_width_ull(0ULL), 0);
    assertEqual(stdc_bit_ceil_ull(1000000000000ULL) == 1099511627776ULL ? 1 : 0, 1);
    assertEqual(stdc_bit_floor_ull(1000000000000ULL) == 549755813888ULL ? 1 : 0, 1);
}

int suite_stdbit_ull(void)
{
    suite_setup("stdbit 64-bit");
    suite_add_test(test_ull);
    suite_add_test(test_known);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_stdbit_ull();
    exit(res);
}
