/* Reassociation of a 64-bit add must wrap, not abort. `(e - 0xa7be…ull) + 0x369a…ull`
   flips the high-bit subtrahend into an add, then adds two constants that do not fit in
   a signed long. The fold is modulo 2^64. A value that fits in signed long is unchanged. */
#include "test.h"

#define NI __attribute__((noinline))

typedef unsigned long long u64;
typedef long long s64;

NI static u64 crash_shape(u64 x)
{
    return 0x369adb3dce1da7c9ull + (x - 0xa7bedf9c89f6aba8ull);
}

NI static u64 add_add(u64 x)
{
    return (x + 0x5841206376095458ull) + 0x369adb3dce1da7c9ull;
}

NI static u64 add_sub(u64 x)
{
    return (x + 0xa7bedf9c89f6aba8ull) - 0x369adb3dce1da7c9ull;
}

NI static u64 sub_sub(u64 x)
{
    return (x - 0xa7bedf9c89f6aba8ull) - 0x369adb3dce1da7c9ull;
}

NI static u64 mul_mul(u64 x)
{
    return (x * 0x100000001ull) * 0x80000001ull;
}

NI static u64 add_small(u64 x) { return (x + 3ull) + 5ull; }
NI static u64 sub_add_small(u64 x) { return (x - 10ull) + 3ull; }
NI static u64 add_sub_small(u64 x) { return (x + 10ull) - 3ull; }
NI static u64 sub_sub_small(u64 x) { return (x - 10ull) - 3ull; }
NI static u64 mul_small(u64 x) { return (x * 3ull) * 5ull; }

NI static s64 signed_wrap(s64 x)
{
    return (x + 0x7fffffffffffffffLL) + 2LL;
}

NI static long chain32(long x)
{
    return (x + -1L) + -1L;
}

NI static unsigned long chain32u(unsigned long x)
{
    return (x + 0xffffffffUL) + 0xffffffffUL;
}

NI static u64 add_min(u64 x)
{
    return x + 0x8000000000000000ull;
}

NI static u64 sub_min(u64 x)
{
    return x - 0x8000000000000000ull;
}

NI static u64 neg_min(void)
{
    return -0x8000000000000000ull;
}

static void check(void)
{
    u64 x = 0x591533e3d312398dull;

    Assert(crash_shape(x) == 0xe7f12f85173935aeull, "ull (C2 + (x - C1))");
    Assert(add_add(x) == 0xe7f12f85173935aeull, "ull (x + C1) + C2");
    Assert(add_sub(x) == 0xca3938428eeb3d6cull, "ull (x + C1) - C2");
    Assert(sub_sub(x) == 0x7abb79097afde61cull, "ull (x - C1) - C2");
    Assert(mul_mul(x) == 0x95b08a375312398dull, "ull (x * C1) * C2");
    Assert(add_small(x) == 0x591533e3d3123995ull, "ull (x + 3) + 5");
    Assert(sub_add_small(x) == 0x591533e3d3123986ull, "ull (x - 10) + 3");
    Assert(add_sub_small(x) == 0x591533e3d3123994ull, "ull (x + 10) - 3");
    Assert(sub_sub_small(x) == 0x591533e3d3123980ull, "ull (x - 10) - 3");
    Assert(mul_small(x) == 0x383e0a595e115f43ull, "ull (x * 3) * 5");
    Assert(signed_wrap(0x10LL) == (s64)0x8000000000000011LL, "signed long long wrap");
    Assert(chain32(0x10001L) == 0xffffL, "long (x + -1) + -1");
    Assert(chain32u(3UL) == 1UL, "unsigned long wrap");
    Assert(chain32u(0UL) == 0xfffffffeUL, "unsigned long 0 + all-ones twice");
    Assert(add_min(x) == 0xd91533e3d312398dull, "ull x + INT64_MIN bits");
    Assert(sub_min(x) == 0xd91533e3d312398dull, "ull x - INT64_MIN bits");
    Assert(neg_min() == 0x8000000000000000ull, "ull negation of INT64_MIN bits");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("unsigned long long constant reassociation");
    suite_add_test(check);
    return suite_run();
}
