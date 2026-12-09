/* A 16x16->32 multiply by a constant: a power of two is a shift, and on the plain z80
 * 2^p+1 times a power of two (3, 5, 9, 17, 6, 192, ...) is a shift and an add
 * (mul-const-shift). A static function that multiplies its parameters and is called
 * with a constant is inlined at that call so the constant reaches the multiply
 * (inline-const-mul). Each result is compared with the multiply by a volatile
 * operand, which stays a real multiply.
 */
#include "test.h"

#define NI __attribute__((noinline))

static volatile unsigned int vk;

/* the callee is too big to inline everywhere; the constant call sites take it */
static unsigned int qmul(unsigned int a, unsigned int b)
{
    unsigned long p = (unsigned long)a * (unsigned long)b;
    return (unsigned int)((p >> 8) & 0xffffu);
}

static unsigned long widen(unsigned int a, unsigned int b)
{
    return (unsigned long)a * (unsigned long)b;
}

static unsigned int ref_q(unsigned int a, unsigned int b)
{
    volatile unsigned int vb = b;
    unsigned long p = (unsigned long)a * (unsigned long)vb;
    return (unsigned int)((p >> 8) & 0xffffu);
}

static unsigned long ref_w(unsigned int a, unsigned int b)
{
    volatile unsigned int vb = b;
    return (unsigned long)a * (unsigned long)vb;
}

#define KQ(K)  Assert(qmul(x, K) == ref_q(x, K) && qmul(K, x) == ref_q(x, K), "qmul " #K)
#define KW(K)  Assert(widen(x, K) == ref_w(x, K) && widen(K, x) == ref_w(x, K), "widen " #K)

static unsigned int vals[] = { 0, 1, 2, 3, 0x7f, 0x80, 0xff, 0x100, 0x1234, 0x7fff,
                               0x8000, 0x8001, 0xabcd, 0xfffe, 0xffff };

/* constants the compiler can expand: a power of two, 2^p+1, and 2^p+1 times a power
   of two when the product is shifted down by at least that power straight after */
#define W(x, K) ((unsigned long)(x) * (K))
NI static unsigned long fast_one(unsigned int x)
{
    return W(x, 2u) + W(x, 3u) + W(x, 5u) + W(x, 9u) + W(x, 17u) + W(x, 64u) + W(3u, x)
         + (W(x, 24u) >> 3) + (W(x, 192u) >> 8) + (W(x, 768u) >> 9);
}

NI static unsigned long fast_ref(unsigned int x)
{
    return ref_w(x, 2u) + ref_w(x, 3u) + ref_w(x, 5u) + ref_w(x, 9u) + ref_w(x, 17u)
         + ref_w(x, 64u) + ref_w(x, 3u)
         + (ref_w(x, 24u) >> 3) + (ref_w(x, 192u) >> 8) + (ref_w(x, 768u) >> 9);
}

/* Three calls, two with a constant: those two are inlined (inline-const-mul) and the
   third stays a call. */
static unsigned int qscale(unsigned int a, unsigned int b)
{
    unsigned long p = (unsigned long)a * (unsigned long)b;
    return (unsigned int)((p >> 8) & 0xffffu);
}

NI static unsigned int scaled(unsigned int x, unsigned int y)
{
    return qscale(192u, x) + qscale(y, 64u) + qscale(x, y);
}

NI static void run_one(unsigned int x)
{
    KQ(1u); KQ(2u); KQ(3u); KQ(4u); KQ(5u); KQ(6u); KQ(7u); KQ(9u); KQ(17u);
    KQ(24u); KQ(64u); KQ(192u); KQ(256u); KQ(257u); KQ(12u); KQ(0x8000u); KQ(0xffffu);
    KW(1u); KW(2u); KW(3u); KW(5u); KW(9u); KW(17u); KW(40u); KW(64u); KW(192u);
    KW(256u); KW(768u); KW(0x8000u); KW(0xffffu); KW(7u); KW(100u);
    Assert(fast_one(x) == fast_ref(x), "expandable constants");
    Assert(scaled(x, x ^ 0x5a5au) == (unsigned int)(ref_q(x, 192u) + ref_q(x ^ 0x5a5au, 64u)
                                                     + ref_q(x, x ^ 0x5a5au)), "scaled");
}

static void test_mulconst(void)
{
    unsigned i;
    for (i = 0; i < sizeof vals / sizeof vals[0]; i++) run_one(vals[i]);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("16x16 multiply by a constant");
    suite_add_test(test_mulconst);
    return suite_run();
}
