/* `x ^= (unsigned)b << 8` and `x |= (unsigned)b << 8` into a word kept in BC:
 * the shifted value only has a high byte, so the update is one byte op on B
 * (zero-extend, shift and update are fused into `xor b` / `or b`). Each case
 * is checked against the same update done a different way (split into halves),
 * and the shapes that must not fuse (the shifted value used twice, a shift
 * that is not by 8, an update that is not in place) are checked too.
 */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned char data[32];

/* reference: operate on the two halves, no shift of a word */
static unsigned int halves_xor(unsigned int x, unsigned char b)
{
    unsigned char hi = (unsigned char)(x >> 8), lo = (unsigned char)x;
    hi = (unsigned char)(hi ^ b);
    return (unsigned int)((unsigned int)hi * 256u + lo);
}

static unsigned int halves_or(unsigned int x, unsigned char b)
{
    unsigned char hi = (unsigned char)(x >> 8), lo = (unsigned char)x;
    hi = (unsigned char)(hi | b);
    return (unsigned int)((unsigned int)hi * 256u + lo);
}

/* the loop shape the CRC uses: a byte per step into a word, then bit steps */
NI static unsigned int fold_xor(const unsigned char *p, unsigned int n)
{
    unsigned int x = 0x1234u;
    unsigned char i;
    while (n--) {
        x ^= (unsigned int)*p++ << 8;
        for (i = 0; i < 3; i++) {
            if (x & 0x8000) x = (unsigned int)(x << 1) ^ 0x1021u; else x <<= 1;
        }
    }
    return x;
}

NI static unsigned int fold_xor_ref(const unsigned char *p, unsigned int n)
{
    unsigned int x = 0x1234u, old;
    unsigned char i;
    while (n--) {
        x = halves_xor(x, *p++);
        for (i = 0; i < 3; i++) {
            old = x; x = x + x;
            if (old & 0x8000u) x = x ^ 0x1021u;
        }
    }
    return x;
}

NI static unsigned int fold_or(const unsigned char *p, unsigned int n)
{
    unsigned int x = 0x0102u;
    unsigned char i;
    while (n--) {
        x |= (unsigned int)*p++ << 8;
        for (i = 0; i < 2; i++) {
            if (x & 0x8000) x = (unsigned int)(x << 1) ^ 0x0301u; else x <<= 1;
        }
    }
    return x;
}

NI static unsigned int fold_or_ref(const unsigned char *p, unsigned int n)
{
    unsigned int x = 0x0102u, old;
    unsigned char i;
    while (n--) {
        x = halves_or(x, *p++);
        for (i = 0; i < 2; i++) {
            old = x; x = x + x;
            if (old & 0x8000u) x = x ^ 0x0301u;
        }
    }
    return x;
}

/* the shifted value is used twice, so it has to exist as a word */
NI static unsigned int twice(unsigned int x, unsigned char b)
{
    unsigned int t = (unsigned int)b << 8;
    x ^= t;
    return x + t;
}

/* shift by 7, not 8: not the high-byte update */
NI static unsigned int by7(unsigned int x, unsigned char b)
{
    x ^= (unsigned int)b << 7;
    return x;
}

/* the source is a word, not a byte: only its low byte reaches the high half */
NI static unsigned int from_word(unsigned int x, unsigned int w)
{
    x ^= w << 8;
    return x;
}

static void test_fused(void)
{
    unsigned int i, n;
    for (i = 0; i < sizeof data; i++) data[i] = (unsigned char)(i * 53u + 7u);
    for (n = 0; n <= sizeof data; n += 3) {
        Assert(fold_xor(data, n) == fold_xor_ref(data, n), "x ^= b << 8 in a loop");
        Assert(fold_or(data, n) == fold_or_ref(data, n), "x |= b << 8 in a loop");
    }
}

static void test_not_fused(void)
{
    Assert(twice(0x1234u, 0x0Fu) == (unsigned int)(0x1234u ^ 0x0F00u) + 0x0F00u, "shifted value used twice");
    Assert(by7(0x1234u, 0x81u) == (0x1234u ^ (0x81u << 7)), "shift by 7");
    Assert(from_word(0x1234u, 0xAB56u) == (0x1234u ^ 0x5600u), "only the low byte of a word source");
    Assert(from_word(0x00FFu, 0x0001u) == 0x01FFu, "low half untouched");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a byte shifted into the high half of a word and merged");
    suite_add_test(test_fused);
    suite_add_test(test_not_fused);
    return suite_run();
}
