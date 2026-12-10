#include "test.h"
#include <stdlib.h>

/* Volatile sources keep both operands non-constant, so sccz80 has to
   widen the stacked narrow left operand at run time. */
static volatile unsigned char vuc;
static volatile signed char vsc;
static volatile unsigned int vui;
static volatile signed int vsi;
static volatile unsigned long vul;
static volatile signed long vsl;
static volatile unsigned long long vull;
static volatile long long vsll;

#define CHECK_UNSIGNED(NAME, N, W) do { \
    N = 3; W = 5; \
    Assert((N) + (W) == 8, NAME " +"); \
    Assert((N) - (W) == (unsigned long long)-2, NAME " -"); \
    Assert((N) * (W) == 15, NAME " *"); \
    Assert(((N) | (W)) == 7, NAME " |"); \
    Assert((W) + (N) == 8, NAME " wide-left +"); \
    Assert((W) - (N) == 2, NAME " wide-left -"); \
    Assert((W) * (N) == 15, NAME " wide-left *"); \
    Assert(((W) | (N)) == 7, NAME " wide-left |"); \
} while (0)

#define CHECK_SIGNED(NAME, N, W) do { \
    N = 3; W = 5; \
    Assert((N) + (W) == 8, NAME " +"); \
    Assert((N) - (W) == -2, NAME " -"); \
    Assert((N) * (W) == 15, NAME " *"); \
    Assert(((N) | (W)) == 7, NAME " |"); \
    Assert((W) + (N) == 8, NAME " wide-left +"); \
    Assert((W) - (N) == 2, NAME " wide-left -"); \
    Assert((W) * (N) == 15, NAME " wide-left *"); \
    Assert(((W) | (N)) == 7, NAME " wide-left |"); \
    N = -3; \
    Assert((N) + (W) == 2, NAME " negative +"); \
    Assert((N) - (W) == -8, NAME " negative -"); \
    Assert((N) * (W) == -15, NAME " negative *"); \
    Assert(((N) | (W)) == -3, NAME " negative |"); \
    Assert((W) + (N) == 2, NAME " negative wide-left +"); \
    Assert((W) - (N) == 8, NAME " negative wide-left -"); \
    Assert((W) * (N) == -15, NAME " negative wide-left *"); \
    Assert(((W) | (N)) == -3, NAME " negative wide-left |"); \
} while (0)

static void test_uchar(void)   { CHECK_UNSIGNED("uchar", vuc, vull); }
static void test_uint(void)    { CHECK_UNSIGNED("uint", vui, vull); }
static void test_ulong(void)   { CHECK_UNSIGNED("ulong", vul, vull); }
static void test_schar(void)   { CHECK_SIGNED("schar", vsc, vsll); }
static void test_sint(void)    { CHECK_SIGNED("sint", vsi, vsll); }
static void test_slong(void)   { CHECK_SIGNED("slong", vsl, vsll); }

int main(int argc, char *argv[])
{
    int res = 0;
    suite_setup("Mixed narrow/64-bit binary operators");
    suite_add_test(test_uchar);
    suite_add_test(test_uint);
    suite_add_test(test_ulong);
    suite_add_test(test_schar);
    suite_add_test(test_sint);
    suite_add_test(test_slong);
    res += suite_run();
    exit(res);
}
