/* [mask-mul] A product of two masked values, `((x >> s) & M) * ((y >> t) & N)` with M and N
   at most 0xFFFF, fits 16 x 16 -> 32, so the compiler calls l_mulu_32_16x16 instead of the
   32x32 multiply. The shift is narrowed too when s plus the mask width stays within 16 bits;
   a shift that reaches above bit 15 must keep the wide source. Results are checked against
   the same expression on volatile 32-bit values, which stays wide. When the two mask widths
   sum to 16 or less the product is a plain 16-bit multiply, zero-extended. */
#include "test.h"

#define NI __attribute__((noinline))

typedef unsigned long u32;

static volatile u32 vx, vy;
static volatile long vs;
static unsigned fails;

static void chk(u32 got, u32 want, unsigned n)
{
    if (got != want) fails |= 1u << n;
}

/* CoreMark's bit_extract product */
NI static u32 bitx(long tmp)
{
    return ((tmp >> 2) & 15) * ((tmp >> 5) & 127);
}

/* shift at the edge: 8 + 8 bits is 16, still narrowable */
NI static u32 edge(u32 x, u32 y)
{
    return ((x >> 8) & 0xFF) * ((y >> 4) & 0xFFF);
}

/* the shift reaches bit 16 and above: the wide source is needed */
NI static u32 above(u32 x, u32 y)
{
    return ((x >> 12) & 0xFFFF) * ((y >> 20) & 0xFF);
}

/* mask on the left, no shift, a full 16-bit mask both sides */
NI static u32 full(u32 x, u32 y)
{
    return (0xFFFFu & x) * (y & 0xFFFFu);
}

/* mask widths summing to 16: the product still fits 16 bits (255 * 255 < 65536) */
NI static u32 sum16(u32 x, u32 y)
{
    return (x & 0xFF) * ((y >> 8) & 0xFF);
}

static void test_maskmul(void)
{
    u32 x, y;
    long t;
    unsigned i;

    fails = 0;
    for (i = 0; i < 40; i++) {
        x = 0x9E3779B9ul * (i + 1) ^ (0x7F4A7C15ul << (i & 7));
        y = 0x85EBCA6Bul * (i + 3) + ((u32)i << 17);
        vx = x; vy = y;
        vs = (long)(x ^ (y >> 3));
        if (i & 1) vs = -vs;
        t = vs;
        chk(bitx(t), ((vs >> 2) & 15) * ((vs >> 5) & 127), 0);
        chk(edge(x, y), ((vx >> 8) & 0xFF) * ((vy >> 4) & 0xFFF), 1);
        chk(above(x, y), ((vx >> 12) & 0xFFFF) * ((vy >> 20) & 0xFF), 2);
        chk(sum16(x, y), (vx & 0xFF) * ((vy >> 8) & 0xFF), 4);
        chk(full(x, y), (0xFFFFu & vx) * (vy & 0xFFFFu), 3);
    }
    Assert(fails == 0, "masked products");
    Assert(bitx(0x123456l) == 5ul * 34ul, "bitx known value");
    Assert(sum16(0xFFul, 0xFF00ul) == 65025ul, "255 * 255");
    Assert(full(0xFFFFFFFFul, 0xFFFFFFFFul) == 0xFFFE0001ul, "full 16x16 range");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Product of masked values");
    suite_add_test(test_maskmul);
    return suite_run();
}
