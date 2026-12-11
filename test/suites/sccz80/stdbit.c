/* C23 <stdbit.h>: every operation at 8, 16 and 32 bits against bit-by-bit reference loops, through the suffixed
 * functions, which exist for sccz80, sdcc and 80cc alike.
 */
#include "test.h"
#include <stdbit.h>
#include <stdlib.h>

static unsigned ref_lz(unsigned long v, int w) { unsigned n = 0; int i; for (i = w - 1; i >= 0 && !((v >> i) & 1); i--) n++; return n; }
static unsigned ref_lo(unsigned long v, int w) { unsigned n = 0; int i; for (i = w - 1; i >= 0 && ((v >> i) & 1); i--) n++; return n; }
static unsigned ref_tz(unsigned long v, int w) { unsigned n = 0; int i; for (i = 0; i < w && !((v >> i) & 1); i++) n++; return n; }
static unsigned ref_to(unsigned long v, int w) { unsigned n = 0; int i; for (i = 0; i < w && ((v >> i) & 1); i++) n++; return n; }
/* first_*_one / first_*_zero: 1 + the count, or 0 when the count is the whole width */
static unsigned first_of(unsigned count, int w) { return count == (unsigned)w ? 0 : count + 1; }
static unsigned long mask_of(int w) { return w >= 32 ? 0xffffffffUL : (1UL << w) - 1; }
static unsigned ref_ones(unsigned long v, int w) { unsigned n = 0; int i; for (i = 0; i < w; i++) n += (unsigned)((v >> i) & 1); return n; }

static const unsigned long values[] = {
    0, 1, 2, 3, 0x7f, 0x80, 0xff, 0x100, 0x1234, 0x7fff, 0x8000, 0xffff, 0x10000,
    0x12345678UL, 0x80000000UL, 0xffffffffUL, 0x55555555UL, 0xAAAAAAAAUL, 0x00800000UL, 0x00000100UL
};
#define NVALUES (sizeof(values) / sizeof(values[0]))

/* Reference results, from the definitions in C23 7.18 */
static unsigned ref_leading_zeros(unsigned long v, int w)       { return ref_lz(v, w); }
static unsigned ref_leading_ones(unsigned long v, int w)        { return ref_lo(v, w); }
static unsigned ref_trailing_zeros(unsigned long v, int w)      { return ref_tz(v, w); }
static unsigned ref_trailing_ones(unsigned long v, int w)       { return ref_to(v, w); }
static unsigned ref_first_leading_one(unsigned long v, int w)   { return first_of(ref_lz(v, w), w); }
static unsigned ref_first_leading_zero(unsigned long v, int w)  { return first_of(ref_lo(v, w), w); }
static unsigned ref_first_trailing_one(unsigned long v, int w)  { return first_of(ref_tz(v, w), w); }
static unsigned ref_first_trailing_zero(unsigned long v, int w) { return first_of(ref_to(v, w), w); }
static unsigned ref_count_ones(unsigned long v, int w)          { return ref_ones(v, w); }
static unsigned ref_count_zeros(unsigned long v, int w)         { return w - ref_ones(v, w); }
static unsigned ref_has_single_bit(unsigned long v, int w)      { return ref_ones(v, w) == 1; }
static unsigned ref_bit_width(unsigned long v, int w)           { return w - ref_lz(v, w); }
static unsigned long ref_bit_floor(unsigned long v, int w)      { return v ? 1UL << (w - ref_lz(v, w) - 1) : 0; }
static unsigned long ref_bit_ceil(unsigned long v, int w)       { return v <= 1 ? 1UL : 1UL << (w - ref_lz(v - 1, w)); }

/* One small function per operation and width: the compilers (sdcc 4.6 among them) are happier with these than with
   one large one. */
#define CHECK_COUNT(OP, S, T, W)                                                                         \
static void c_##OP##_##S(unsigned long raw)                                                              \
{                                                                                                        \
    T v = (T)raw;                                                                                        \
    unsigned long r = raw & mask_of(W);                                                                  \
    assertEqual(stdc_##OP##_##S(v), ref_##OP(r, W));                                                     \
}
#define CHECK_BOOL(OP, S, T, W)                                                                          \
static void c_##OP##_##S(unsigned long raw)                                                              \
{                                                                                                        \
    T v = (T)raw;                                                                                        \
    unsigned long r = raw & mask_of(W);                                                                  \
    assertEqual(stdc_##OP##_##S(v) ? 1 : 0, (int)ref_##OP(r, W));                                        \
}
#define CHECK_FLOOR(S, T, W)                                                                             \
static void c_bit_floor_##S(unsigned long raw)                                                           \
{                                                                                                        \
    T v = (T)raw;                                                                                        \
    unsigned long r = raw & mask_of(W);                                                                  \
    assertEqual(stdc_bit_floor_##S(v) == (T)ref_bit_floor(r, W) ? 1 : 0, 1);                             \
}
/* the next power of two must fit the type */
#define CHECK_CEIL(S, T, W)                                                                              \
static void c_bit_ceil_##S(unsigned long raw)                                                            \
{                                                                                                        \
    T v = (T)raw;                                                                                        \
    unsigned long r = raw & mask_of(W);                                                                  \
    if (r <= (1UL << ((W) - 1)))                                                                         \
        assertEqual(stdc_bit_ceil_##S(v) == (T)ref_bit_ceil(r, W) ? 1 : 0, 1);                           \
}

#define CHECK(S, T, W)                                                                                   \
CHECK_COUNT(leading_zeros, S, T, W)                                                                      \
CHECK_COUNT(leading_ones, S, T, W)                                                                       \
CHECK_COUNT(trailing_zeros, S, T, W)                                                                     \
CHECK_COUNT(trailing_ones, S, T, W)                                                                      \
CHECK_COUNT(first_leading_one, S, T, W)                                                                  \
CHECK_COUNT(first_leading_zero, S, T, W)                                                                 \
CHECK_COUNT(first_trailing_one, S, T, W)                                                                 \
CHECK_COUNT(first_trailing_zero, S, T, W)                                                                \
CHECK_COUNT(count_ones, S, T, W)                                                                         \
CHECK_COUNT(count_zeros, S, T, W)                                                                        \
CHECK_BOOL(has_single_bit, S, T, W)                                                                      \
CHECK_COUNT(bit_width, S, T, W)                                                                          \
CHECK_FLOOR(S, T, W)                                                                          \
CHECK_CEIL(S, T, W)                                                                           \
static void check_##S(unsigned long raw)                                                                 \
{                                                                                                        \
    c_leading_zeros_##S(raw);                                                                            \
    c_leading_ones_##S(raw);                                                                             \
    c_trailing_zeros_##S(raw);                                                                           \
    c_trailing_ones_##S(raw);                                                                            \
    c_first_leading_one_##S(raw);                                                                        \
    c_first_leading_zero_##S(raw);                                                                       \
    c_first_trailing_one_##S(raw);                                                                       \
    c_first_trailing_zero_##S(raw);                                                                      \
    c_count_ones_##S(raw);                                                                               \
    c_count_zeros_##S(raw);                                                                              \
    c_has_single_bit_##S(raw);                                                                           \
    c_bit_width_##S(raw);                                                                                \
    c_bit_floor_##S(raw);                                                                                \
    c_bit_ceil_##S(raw);                                                                                 \
}

CHECK(uc, unsigned char, 8)
CHECK(us, unsigned short, 16)
CHECK(ui, unsigned int, 16)
CHECK(ul, unsigned long, 32)

void test_widths(void)
{
    unsigned i;

    for (i = 0; i < NVALUES; i++) {
        check_uc(values[i]);
        check_us(values[i]);
        check_ui(values[i]);
        check_ul(values[i]);
    }
}

void test_known(void)
{
    assertEqual(stdc_count_ones_ui(7u), 3);
    assertEqual(stdc_leading_zeros_uc(1), 7);
    assertEqual(stdc_leading_zeros_ui(1u), 15);
    assertEqual(stdc_leading_zeros_ul(1ul), 31);
    assertEqual(stdc_trailing_zeros_ui(0x80u), 7);
    assertEqual(stdc_trailing_zeros_ui(0u), 16);
    assertEqual(stdc_bit_width_ui(0u), 0);
    assertEqual(stdc_bit_width_ui(255u), 8);
    assertEqual(stdc_bit_floor_ui(100u), 64);
    assertEqual(stdc_bit_ceil_ui(100u), 128);
    assertEqual(stdc_bit_ceil_ui(64u), 64);
    assertEqual(stdc_bit_ceil_ui(0u), 1);
    assertEqual(stdc_has_single_bit_ui(64u) ? 1 : 0, 1);
    assertEqual(stdc_has_single_bit_ui(65u) ? 1 : 0, 0);
    assertEqual(stdc_has_single_bit_ui(0u) ? 1 : 0, 0);
    assertEqual(stdc_bit_ceil_ul(100000ul) == 131072ul ? 1 : 0, 1);
    assertEqual(stdc_bit_floor_ul(100000ul) == 65536ul ? 1 : 0, 1);
    assertEqual(__STDC_ENDIAN_NATIVE__ == __STDC_ENDIAN_LITTLE__ ? 1 : 0, 1);
}

int suite_stdbit(void)
{
    suite_setup("stdbit");
    suite_add_test(test_widths);
    suite_add_test(test_known);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_stdbit();
    exit(res);
}
