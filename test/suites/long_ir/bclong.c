/* [bc-ranged-long, callbc-dehl-fresh] Stress for a BC home in a function that
   handles a long. bc-ranged-long lets a word take BC there when its live range
   holds no long op and no call. That reaches lowering paths the whole-function
   veto used to keep away: callbc-dehl-fresh fixed one (a long call result whose
   store was skipped on the DEHL claim, dropped by the BC update after the call).
   Each function mixes short-lived counters with long call results, long helper
   arithmetic and pre-pushed calls; all results are checked against host values.
 */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned long acc;
static volatile unsigned long vlong;
static unsigned int sink;

NI static unsigned long lstep(unsigned long v, unsigned char k, unsigned char n)
{
    unsigned char t = (unsigned char)(k << 1);
    sink += t;
    return (v >> (n & 15)) + t;
}

NI unsigned long lmul3(unsigned long v) { return v * 3ul + 1ul; }

/* 1: a counter that dies before the long accumulate, then long call results
      with pre-pushed arguments */
NI unsigned long shape1(unsigned char rounds)
{
    unsigned int i, c;
    unsigned long total = 0;
    unsigned char n;
    vlong = 0;
    c = 0;
    for (i = 0; i < 300; i++) c += i & 7;
    for (n = 0; n < rounds; n++)
        total += lstep(0x89abcdeful + c, (unsigned char)(n * 7u), n);
    return total + c;
}

/* 2: a counter live across long helper calls (must keep a slot or survive) */
NI unsigned long shape2(unsigned int n)
{
    unsigned int i;
    unsigned long v = 7;
    for (i = 1; i <= n; i++) {
        v = v * 5ul + i;
        v ^= (unsigned long)i << 9;
        if (v > 0x40000000ul) v >>= 3;
    }
    return v + i;
}

/* 3: a long result used straight after the call, a BC counter elsewhere */
NI unsigned long shape3(unsigned long seed)
{
    unsigned int k, w = 0;
    unsigned long r;
    for (k = 0; k < 40; k++) w += k ^ 3;
    r = lmul3(seed);
    r += lmul3(r);
    for (k = 0; k < 25; k++) w ^= k << 2;
    return r + w;
}

/* 4: a single-call static with its own counter, inlined into a long function */
static unsigned int countup(void) { unsigned int i = 0; do i++; while (i <= 999); return i; }
NI unsigned long shape4(void)
{
    unsigned long t;
    vlong = 0;
    t = countup();
    vlong = vlong + t;
    acc = vlong * 3ul;
    return acc + (unsigned long)countup();
}

/* 5: long shifts, multiplies and compares between counted loops */
NI unsigned long shape5(unsigned long x)
{
    unsigned int i, j;
    unsigned long m = 0;
    for (i = 0; i < 9; i++) {
        for (j = 0; j < 4; j++) m += (x >> j) & 0xffu;
        x = x * 1103515245ul + 12345ul;
        if (x < m) m -= x >> 20;
    }
    return m ^ x;
}

static void test_bclong(void)
{
    Assert(shape1(32) == 648885120ul, "shape1");
    Assert(sink == 3616u, "shape1 sink");
    Assert(shape2(200) == 321080450ul, "shape2");
    Assert(shape3(0x12345678ul) == 3665039633ul, "shape3");
    Assert(shape4() == 4000ul, "shape4");
    Assert(shape5(0xdeadbeeful) == 2730718182ul, "shape5");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("BC homes beside long arithmetic");
    suite_add_test(test_bclong);
    return suite_run();
}
