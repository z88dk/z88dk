/* A shift left of a zero-extended value followed by a shift right
 * ((unsigned long)x << a) >> b  is a single shift of x when no bit is lost, and
 * the truncation of `(p >> 8) & 0xffff` is a 16-bit shift. The folds
 * (shift-product-fold) must stay out of the way when bits would be lost (a shift
 * that pushes past bit 31, a mask narrower than the truncation) and of signed
 * shifts. Each case is compared with the same computation through volatiles.
 */
#include "test.h"

#define NI __attribute__((noinline))

/* q8.8 style: Q = (x * 2^a) >> b, narrowed */
NI static unsigned int q_down(unsigned int x)   /* a < b */
{
    unsigned long p = (unsigned long)x * 64u;
    return (unsigned int)((p >> 8) & 0xffffu);
}
NI static unsigned int q_down_ref(unsigned int x)
{
    volatile unsigned long p = x;
    p = p << 6;
    p = p >> 8;
    return (unsigned int)(p & 0xffffu);
}
NI static unsigned int q_same(unsigned int x)   /* a == b */
{
    unsigned long p = (unsigned long)x << 8;
    return (unsigned int)((p >> 8) & 0xffffu);
}
NI static unsigned int q_up(unsigned int x)     /* a > b */
{
    unsigned long p = (unsigned long)x << 12;
    return (unsigned int)((p >> 4) & 0xffffu);
}
NI static unsigned int q_up_ref(unsigned int x)
{
    volatile unsigned long p = x;
    p = p << 12;
    p = p >> 4;
    return (unsigned int)(p & 0xffffu);
}
/* 16 + 20 > 32: the shift loses the top bits, so the pair is not a single shift */
NI static unsigned long q_lost(unsigned int x)
{
    unsigned long p = (unsigned long)x << 20;
    return p >> 8;
}
NI static unsigned long q_lost_ref(unsigned int x)
{
    volatile unsigned long p = x;
    p = p << 20;
    p = p >> 8;
    return p;
}
/* a mask narrower than the truncation keeps fewer bits than the truncation takes */
NI static unsigned int q_mask12(unsigned int x)
{
    unsigned long p = (unsigned long)x << 4;
    return (unsigned int)((p >> 4) & 0x0fffu);
}
NI static unsigned int q_mask12_ref(unsigned int x)
{
    volatile unsigned long p = x;
    p = p << 4;
    p = p >> 4;
    return (unsigned int)(p & 0x0fffu);
}
/* a signed value takes the arithmetic shift, which the fold leaves alone */
NI static int q_signed(int x)
{
    long p = (long)x * 64;
    return (int)((p >> 8) & 0xffff);
}
NI static int q_signed_ref(int x)
{
    volatile long p = x;
    p = p * 64;
    p = p >> 8;
    return (int)(p & 0xffff);
}
/* the source changes between the widening and the shift */
NI static unsigned int q_moved(unsigned int x)
{
    unsigned long p = (unsigned long)x << 6;
    x = x + 0x1111u;
    return (unsigned int)((p >> 8) & 0xffffu) + x;
}
NI static unsigned int q_moved_ref(unsigned int x)
{
    volatile unsigned long p = x;
    p = p << 6;
    x = x + 0x1111u;
    p = p >> 8;
    return (unsigned int)(p & 0xffffu) + x;
}

static unsigned int vals[] = { 0, 1, 2, 3, 0x7f, 0x80, 0xff, 0x100, 0x1234, 0x7fff,
                               0x8000, 0x8001, 0xabcd, 0xfffe, 0xffff };

static void test_shift_product(void)
{
    unsigned i;
    for (i = 0; i < sizeof vals / sizeof vals[0]; i++) {
        unsigned int x = vals[i];
        Assert(q_down(x)   == q_down_ref(x),   "down");
        Assert(q_same(x)   == (x & 0xffffu),   "same");
        Assert(q_up(x)     == q_up_ref(x),     "up");
        Assert(q_lost(x)   == q_lost_ref(x),   "lost");
        Assert(q_mask12(x) == q_mask12_ref(x), "mask12");
        Assert(q_signed((int)x) == q_signed_ref((int)x), "signed");
        Assert(q_moved(x)  == q_moved_ref(x),  "moved");
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("shift of a zero-extended product");
    suite_add_test(test_shift_product);
    return suite_run();
}
