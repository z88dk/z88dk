/* A long shifted right by whole bytes and then truncated reads only the bytes it
 * keeps. When the long is already in DEHL (here the product a multiply helper
 * returns), only those bytes are moved down and the ones above are left as they
 * are (shr-narrow-dehl): `(unsigned)(p >> 8)` is `ld l,h; ld h,e`. Each result is
 * compared with the same computation through volatiles, including shifts with a
 * bit part, a byte result, a shifted value read twice (which keeps every byte), and
 * every count from 8 to 31 to both a word and a byte.
 */
#include "test.h"

#define NI __attribute__((noinline))

NI static unsigned int mid8(unsigned int a, unsigned int b)
{
    unsigned long p = (unsigned long)a * b;
    return (unsigned int)((p >> 8) & 0xffffu);
}
NI static unsigned int hi16(unsigned int a, unsigned int b)
{
    unsigned long p = (unsigned long)a * b;
    return (unsigned int)(p >> 16);
}
NI static unsigned int mid12(unsigned int a, unsigned int b)
{
    unsigned long p = (unsigned long)a * b;
    return (unsigned int)(p >> 12);
}
NI static unsigned char byte3(unsigned int a, unsigned int b)
{
    unsigned long p = (unsigned long)a * b;
    return (unsigned char)(p >> 24);
}
NI static unsigned char byte1x(unsigned int a, unsigned int b)
{
    unsigned long p = (unsigned long)a * b;
    return (unsigned char)(p >> 10);
}
/* the shifted long is read again whole, so all its bytes must be right */
NI static unsigned long twice(unsigned int a, unsigned int b)
{
    unsigned long p = (unsigned long)a * b;
    unsigned long s = p >> 8;
    return s + (unsigned int)s;
}

/* every whole-byte-and-more count, to both result widths */
#define SW(K) \
  NI static unsigned int  w16_##K(unsigned int a, unsigned int b) { unsigned long p = (unsigned long)a * b; return (unsigned int)(p >> K); } \
  NI static unsigned char w8_##K(unsigned int a, unsigned int b)  { unsigned long p = (unsigned long)a * b; return (unsigned char)(p >> K); }
SW(8)
SW(9)
SW(10)
SW(11)
SW(12)
SW(13)
SW(14)
SW(15)
SW(16)
SW(17)
SW(18)
SW(19)
SW(20)
SW(21)
SW(22)
SW(23)
SW(24)
SW(25)
SW(26)
SW(27)
SW(28)
SW(29)
SW(30)
SW(31)

static void sweep(unsigned int a, unsigned int b, unsigned long p)
{
    Assert(w16_8(a, b) == (unsigned int)(p >> 8) && w8_8(a, b) == (unsigned char)(p >> 8), "sweep 8");
    Assert(w16_9(a, b) == (unsigned int)(p >> 9) && w8_9(a, b) == (unsigned char)(p >> 9), "sweep 9");
    Assert(w16_10(a, b) == (unsigned int)(p >> 10) && w8_10(a, b) == (unsigned char)(p >> 10), "sweep 10");
    Assert(w16_11(a, b) == (unsigned int)(p >> 11) && w8_11(a, b) == (unsigned char)(p >> 11), "sweep 11");
    Assert(w16_12(a, b) == (unsigned int)(p >> 12) && w8_12(a, b) == (unsigned char)(p >> 12), "sweep 12");
    Assert(w16_13(a, b) == (unsigned int)(p >> 13) && w8_13(a, b) == (unsigned char)(p >> 13), "sweep 13");
    Assert(w16_14(a, b) == (unsigned int)(p >> 14) && w8_14(a, b) == (unsigned char)(p >> 14), "sweep 14");
    Assert(w16_15(a, b) == (unsigned int)(p >> 15) && w8_15(a, b) == (unsigned char)(p >> 15), "sweep 15");
    Assert(w16_16(a, b) == (unsigned int)(p >> 16) && w8_16(a, b) == (unsigned char)(p >> 16), "sweep 16");
    Assert(w16_17(a, b) == (unsigned int)(p >> 17) && w8_17(a, b) == (unsigned char)(p >> 17), "sweep 17");
    Assert(w16_18(a, b) == (unsigned int)(p >> 18) && w8_18(a, b) == (unsigned char)(p >> 18), "sweep 18");
    Assert(w16_19(a, b) == (unsigned int)(p >> 19) && w8_19(a, b) == (unsigned char)(p >> 19), "sweep 19");
    Assert(w16_20(a, b) == (unsigned int)(p >> 20) && w8_20(a, b) == (unsigned char)(p >> 20), "sweep 20");
    Assert(w16_21(a, b) == (unsigned int)(p >> 21) && w8_21(a, b) == (unsigned char)(p >> 21), "sweep 21");
    Assert(w16_22(a, b) == (unsigned int)(p >> 22) && w8_22(a, b) == (unsigned char)(p >> 22), "sweep 22");
    Assert(w16_23(a, b) == (unsigned int)(p >> 23) && w8_23(a, b) == (unsigned char)(p >> 23), "sweep 23");
    Assert(w16_24(a, b) == (unsigned int)(p >> 24) && w8_24(a, b) == (unsigned char)(p >> 24), "sweep 24");
    Assert(w16_25(a, b) == (unsigned int)(p >> 25) && w8_25(a, b) == (unsigned char)(p >> 25), "sweep 25");
    Assert(w16_26(a, b) == (unsigned int)(p >> 26) && w8_26(a, b) == (unsigned char)(p >> 26), "sweep 26");
    Assert(w16_27(a, b) == (unsigned int)(p >> 27) && w8_27(a, b) == (unsigned char)(p >> 27), "sweep 27");
    Assert(w16_28(a, b) == (unsigned int)(p >> 28) && w8_28(a, b) == (unsigned char)(p >> 28), "sweep 28");
    Assert(w16_29(a, b) == (unsigned int)(p >> 29) && w8_29(a, b) == (unsigned char)(p >> 29), "sweep 29");
    Assert(w16_30(a, b) == (unsigned int)(p >> 30) && w8_30(a, b) == (unsigned char)(p >> 30), "sweep 30");
    Assert(w16_31(a, b) == (unsigned int)(p >> 31) && w8_31(a, b) == (unsigned char)(p >> 31), "sweep 31");
}

static unsigned long ref_p(unsigned int a, unsigned int b)
{
    volatile unsigned long va = a;
    volatile unsigned long vb = b;
    return va * vb;
}

static unsigned int vals[] = { 0, 1, 3, 0x7f, 0x80, 0xff, 0x100, 0x1234, 0x7fff,
                               0x8000, 0xabcd, 0xfffe, 0xffff };

static void test_shrdehl(void)
{
    unsigned i, j;
    for (i = 0; i < sizeof vals / sizeof vals[0]; i++)
        for (j = 0; j < sizeof vals / sizeof vals[0]; j++) {
            unsigned int a = vals[i], b = vals[j] ^ 0x0101u;
            unsigned long p = ref_p(a, b);
            unsigned long s = p >> 8;
            Assert(mid8(a, b)   == (unsigned int)(p >> 8),   "mid8");
            Assert(hi16(a, b)   == (unsigned int)(p >> 16),  "hi16");
            Assert(mid12(a, b)  == (unsigned int)(p >> 12),  "mid12");
            Assert(byte3(a, b)  == (unsigned char)(p >> 24), "byte3");
            Assert(byte1x(a, b) == (unsigned char)(p >> 10), "byte1x");
            Assert(twice(a, b)  == s + (unsigned int)s,      "twice");
            sweep(a, b, p);
        }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("truncated long shift right in DEHL");
    suite_add_test(test_shrdehl);
    return suite_run();
}
