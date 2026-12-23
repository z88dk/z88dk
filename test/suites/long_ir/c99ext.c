/* inline, _Noreturn, _Alignof/_Alignas, unnamed parameters in definitions,
 * array-parameter qualifiers and long double. */
#include "test.h"
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

inline int plain_inline(int x) { return x + 1; }
static inline int static_inline(int x) { return x + 2; }
inline static int inline_static(int x) { return x + 3; }
static __inline__ int gnu_inline(int x) { return x + 4; }

_Noreturn static void never(void) { for (;;) ; }

/* An unnamed parameter still takes its stack slot */
static int second(int, int b) { return b; }
static int first(int a, int) { return a; }
static int middle(int a, char, int c) { return a * 10 + c; }

static int sum3(int a[static 3]) { return a[0] + a[1] + a[2]; }
static int sumq(int a[const], int b[restrict]) { return a[0] + b[0]; }

_Alignas(2) static char aligned_char = 7;

static long double ld = 1.5L;

static void functions(void)
{
    assertEqual(plain_inline(1), 2);
    assertEqual(static_inline(1), 3);
    assertEqual(inline_static(1), 4);
    assertEqual(gnu_inline(1), 5);
    assertEqual(second(1, 2), 2);
    assertEqual(first(1, 2), 1);
    assertEqual(middle(3, 'x', 4), 34);
    (void)never;
}

static void arrays(void)
{
    int a[3] = {1, 2, 3};
    int b[1] = {10};
    assertEqual(sum3(a), 6);
    assertEqual(sumq(a, b), 11);
}

static void alignment(void)
{
    assertEqual(_Alignof(int), 1);
    assertEqual(_Alignof(char[5]), 1);
    assertEqual(aligned_char, 7);
}

static void longdouble(void)
{
    long double x = 2.0L;
    assertEqual((int)(ld * x), 3);
    assertEqual(sizeof(long double), sizeof(double));
}

#if !defined(__8080) && !defined(__GBZ80) && !defined(__8085) && !defined(__VM1)
/* the compiler picks the 64-bit printf conversions from the format strings */
#define HAVE_PRINTF64 1
#endif

static void inttypes_macros(void)
{
    char buf[32];
    uint16_t u16 = 65535u;
    int32_t  i32 = -70000L;
    uint32_t x32 = 0xdeadbeefUL;

    sprintf(buf, "%" PRIu16, u16);
    assertEqual(strcmp(buf, "65535"), 0);
    sprintf(buf, "%" PRId32, i32);
    assertEqual(strcmp(buf, "-70000"), 0);
    sprintf(buf, "%" PRIx32, x32);
    assertEqual(strcmp(buf, "deadbeef"), 0);
    /* PRIdMAX matches intmax_t. The value fits in a long, so the
     * 8080/8085/gbz80/vm1 low-half conversion prints it too. */
    sprintf(buf, "%" PRIdMAX, (intmax_t)-123456789LL);
    assertEqual(strcmp(buf, "-123456789"), 0);
    {
        intmax_t x = (intmax_t)0x1122334455667788LL;
        uintmax_t u = (uintmax_t)0x1122334455667788ULL;
        assertEqual(sscanf("-42", "%" SCNdMAX, &x), 1);
        assertEqual(x == (intmax_t)-42, 1);
        assertEqual(sscanf("42", "%" SCNuMAX, &u), 1);
        assertEqual(u == (uintmax_t)42, 1);
    }
    /* printf has no %i; PRIi* print through d */
    sprintf(buf, "%" PRIi16 "/%" PRIi32, (int16_t)-3, (int32_t)70000L);
    assertEqual(strcmp(buf, "-3/70000"), 0);
#ifdef HAVE_PRINTF64
    /* 64-bit conversions: the sign is in the top byte, and x / X differ in case */
    sprintf(buf, "%" PRIdMAX, (intmax_t)42);
    assertEqual(strcmp(buf, "42"), 0);
    sprintf(buf, "%" PRIdMAX, (intmax_t)-1099511627776LL);
    assertEqual(strcmp(buf, "-1099511627776"), 0);
    sprintf(buf, "%" PRId64, (int64_t)200);
    assertEqual(strcmp(buf, "200"), 0);
    sprintf(buf, "%" PRId64, (int64_t)-200);
    assertEqual(strcmp(buf, "-200"), 0);
    sprintf(buf, "%" PRId64, (int64_t)-1099511627776LL);
    assertEqual(strcmp(buf, "-1099511627776"), 0);
    sprintf(buf, "%" PRIx64 "/%" PRIX64, (uint64_t)0xabcdefULL, (uint64_t)0xabcdefULL);
    assertEqual(strcmp(buf, "abcdef/ABCDEF"), 0);
    /* the case flag must not stick from one conversion to the next */
    sprintf(buf, "%" PRIX64 "/%" PRIx64 "/%x", (uint64_t)0xbeefULL, (uint64_t)0xbeefULL, 0xbeef);
    assertEqual(strcmp(buf, "BEEF/beef/beef"), 0);
    /* the # flag alone must switch flag handling on */
    sprintf(buf, "%#" PRIx64 "/%#" PRIX64, (uint64_t)0xbeefULL, (uint64_t)0xbeefULL);
    assertEqual(strcmp(buf, "0xbeef/0XBEEF"), 0);
    sprintf(buf, "%" PRIu64, (uint64_t)3000000000ULL);
    assertEqual(strcmp(buf, "3000000000"), 0);
#endif
}

/* A step inside the subscript of a compound assignment still happens: the
 * constant propagation did not see it and kept i at its initial value. */
static void compound_assign_effects(void)
{
    int  i = 0, j = 5;
    int  a[4] = { 0, 0, 0, 0 };
    char c[4] = { 0, 0, 0, 0 };
    int *p = a;

    a[i++] += 5;
    assertEqual(i, 1); assertEqual(a[0], 5);
    a[i++] -= 2;
    assertEqual(i, 2); assertEqual(a[1], -2);
    c[i++] += 7;
    assertEqual(i, 3); assertEqual(c[2], 7);
    a[--j - 2] |= 8;
    assertEqual(j, 4); assertEqual(a[2], 8);
    *p++ += 1;
    assertEqual((int)(p - a), 1); assertEqual(a[0], 6);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("C99/C11 small features");
    suite_add_test(functions);
    suite_add_test(arrays);
    suite_add_test(alignment);
    suite_add_test(longdouble);
    suite_add_test(inttypes_macros);
    suite_add_test(compound_assign_effects);
    return suite_run();
}
