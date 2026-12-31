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

/* Signed add, subtract and multiply wrap in 64 bits. The host fold
   used to overflow. A shift of 64 or more, and INT64_MIN / -1, stay
   on the paths that already refuse that overflow. */
NI static s64 add_max(void)
{
    return 9223372036854775807ll + 1;
}

NI static s64 sub_under(void)
{
    return ((s64)0x8000000000000000ull) - 1;
}

NI static s64 sub_prop(void)
{
    const s64 x = 1;
    return x - (s64)0x8000000000000000ull;
}

NI static s64 mul_pow(void)
{
    return 4611686018427387904ll * 2;
}

NI static s64 mul_min(void)
{
    return ((s64)0x8000000000000000ull) * 2;
}

NI static s64 add_small_s(void) { return 40ll + 2ll; }
NI static s64 sub_small_s(void) { return 40ll - 2ll; }
NI static s64 mul_small_s(void) { return 40ll * 2ll; }

NI static s64 shl_wide(void)
{
    return 1ll << 64;
}

NI static s64 shr_wide(void)
{
    return ((s64)0x8000000000000000ull) >> 64;
}

NI static s64 shl_63(void)
{
    return 1ll << 63;
}

NI static s64 div_min(void)
{
    return ((s64)0x8000000000000000ull) / -1;
}

NI static s64 mod_min(void)
{
    return ((s64)0x8000000000000000ull) % -1;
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
    Assert(add_max() == (s64)0x8000000000000000ull, "signed max + 1");
    Assert(sub_under() == 9223372036854775807ll, "signed min - 1");
    Assert(sub_prop() == (s64)0x8000000000000001ull, "const 1 - signed min");
    Assert(mul_pow() == (s64)0x8000000000000000ull, "signed 2^62 * 2");
    Assert(mul_min() == 0, "signed min * 2");
    Assert(add_small_s() == 42 && sub_small_s() == 38 && mul_small_s() == 80, "signed small");
    Assert(shl_wide() == 0 && shr_wide() == 0, "shift by 64 folds to 0");
    Assert(shl_63() == (s64)0x8000000000000000ull, "shift by 63 keeps the bit");
    Assert(div_min() == (s64)0x8000000000000000ull, "signed min / -1");
    Assert(mod_min() == 0, "signed min % -1");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("unsigned long long constant reassociation");
    suite_add_test(check);
    return suite_run();
}
