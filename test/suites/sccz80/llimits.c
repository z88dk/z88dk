/* 64-bit limit macros, and the long long half of the arithmetic probe.
   _Bool is a separate change and is not in this file. */
#include "test.h"
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

/* C99 5.2.4.2.1: these must be #if constant expressions.
   9223372036854775808LL is not representable in long long. */
#if LLONG_MIN != (-9223372036854775807LL - 1)
#error LLONG_MIN wrong
#endif
#if INT64_MIN != (-9223372036854775807LL - 1)
#error INT64_MIN wrong
#endif
#if INT_LEAST64_MIN != (-9223372036854775807LL - 1)
#error INT_LEAST64_MIN wrong
#endif
#if INT_FAST64_MIN != (-9223372036854775807LL - 1)
#error INT_FAST64_MIN wrong
#endif
#if LLONG_MAX != 9223372036854775807LL
#error LLONG_MAX wrong
#endif
#if ULLONG_MAX != 18446744073709551615ULL
#error ULLONG_MAX wrong
#endif
#if INT64_MAX != 9223372036854775807LL
#error INT64_MAX wrong
#endif
#if UINT64_MAX != 18446744073709551615ULL
#error UINT64_MAX wrong
#endif
#if INT_LEAST64_MAX != 9223372036854775807LL
#error INT_LEAST64_MAX wrong
#endif
#if UINT_LEAST64_MAX != 18446744073709551615ULL
#error UINT_LEAST64_MAX wrong
#endif
#if INT_FAST64_MAX != 9223372036854775807LL
#error INT_FAST64_MAX wrong
#endif
#if UINT_FAST64_MAX != 18446744073709551615ULL
#error UINT_FAST64_MAX wrong
#endif

static void test_macros(void)
{
    Assert(INT64_MIN == (-9223372036854775807LL - 1), "INT64_MIN");
    Assert(INT64_MAX == 9223372036854775807LL, "INT64_MAX");
    Assert(UINT64_MAX == 18446744073709551615ULL, "UINT64_MAX");
    Assert(INT_LEAST64_MIN == INT64_MIN, "INT_LEAST64_MIN");
    Assert(INT_LEAST64_MAX == INT64_MAX, "INT_LEAST64_MAX");
    Assert(UINT_LEAST64_MAX == UINT64_MAX, "UINT_LEAST64_MAX");
    Assert(INT_FAST64_MIN == INT64_MIN, "INT_FAST64_MIN");
    Assert(INT_FAST64_MAX == INT64_MAX, "INT_FAST64_MAX");
    Assert(UINT_FAST64_MAX == UINT64_MAX, "UINT_FAST64_MAX");
    Assert(INT64_C(9223372036854775807) == INT64_MAX, "INT64_C");
    Assert(UINT64_C(18446744073709551615) == UINT64_MAX, "UINT64_C");
    Assert(LLONG_MIN == INT64_MIN, "LLONG_MIN");
    Assert(LLONG_MAX == INT64_MAX, "LLONG_MAX");
    Assert(ULLONG_MAX == UINT64_MAX, "ULLONG_MAX");
    Assert(INTMAX_MIN == INT64_MIN, "INTMAX_MIN");
    Assert(INTMAX_MAX == INT64_MAX, "INTMAX_MAX");
    Assert(UINTMAX_MAX == UINT64_MAX, "UINTMAX_MAX");
    Assert(sizeof(intmax_t) == 8, "sizeof intmax_t");
    Assert(sizeof(uintmax_t) == 8, "sizeof uintmax_t");
    Assert(INTMAX_C(9223372036854775807) == INTMAX_MAX, "INTMAX_C");
    Assert(UINTMAX_C(18446744073709551615) == UINTMAX_MAX, "UINTMAX_C");
    Assert((ptrdiff_t)-1 < 0, "ptrdiff_t is signed");
    Assert(MB_LEN_MAX >= 1, "MB_LEN_MAX");
    Assert(sizeof(INT64_C(1)) == 8, "sizeof INT64_C");
    Assert(sizeof(UINT64_C(1)) == 8, "sizeof UINT64_C");
}

static void test_shapes(void)
{
    long long ll = 1LL << 40;
    unsigned long long ull = 0xFFFFFFFFFFFFFFFFULL;
    int64_t s = -1;
    uint8_t u = 255;

    Assert((ll >> 40) == 1, "shift 40");
    Assert(ull + 1 == 0, "unsigned wrap");
    Assert(s < 0, "int64 negative");
    Assert((uint8_t)(u + 1) == 0, "uint8 wrap");
    Assert(sizeof(long long) == 8, "sizeof long long");
    Assert(sizeof(unsigned long long) == 8, "sizeof unsigned long long");
    Assert(sizeof(long long) * 8 >= 64, "long long width");
    Assert(sizeof(1LL) == 8, "sizeof 1LL");
    Assert(sizeof(0x100000000) == 8, "unsuffixed hex past 32 bits");
    Assert(sizeof(0xFFFFFFFF) == 4, "unsuffixed hex in unsigned long");
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    suite_setup("64-bit limit macros");
    suite_add_test(test_macros);
    suite_add_test(test_shapes);
    res += suite_run();
    exit(res);
}
