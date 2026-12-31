/* `(int)(double)<integer>` folds when the magnitude fits in 24 bits.
   The check is unsigned. A signed absolute value of the high bit is
   undefined, and the wrapped result still looks small enough to fold.
   A value outside that range stays a conversion. It is compiled here
   and not executed. */
#include "test.h"

#define NI __attribute__((noinline))

typedef long long s64;
typedef unsigned long long u64;

NI static s64 fold_0(void) { return (s64)(double)0ll; }
NI static s64 fold_1(void) { return (s64)(double)1ll; }
NI static s64 fold_m1(void) { return (s64)(double)-1ll; }
NI static int fold_i(void) { return (int)(double)123ll; }
NI static int fold_mi(void) { return (int)(double)-123ll; }
NI static s64 fold_just(void) { return (s64)(double)16777215ll; }
NI static s64 fold_lim(void) { return (s64)(double)16777216ll; }
NI static s64 fold_nlim(void) { return (s64)(double)-16777216ll; }
NI static s64 fold_njust(void) { return (s64)(double)-16777215ll; }
NI static s64 fold_u(void) { return (s64)(double)(u64)16777216ull; }

/* The high bit does not fit in 24 bits, so the double cast stays.
   The arm is not taken. Fold still has to compile it. */
NI static int wide_int(void)
{
    return 0 ? (int)(double)(u64)0x8000000000000000ull : 1;
}

NI static s64 wide_ll(void)
{
    return 0 ? (s64)(double)(u64)0x8000000000000000ull : 1;
}

static void test_castfold(void)
{
    Assert(fold_0() == 0, "0");
    Assert(fold_1() == 1, "1");
    Assert(fold_m1() == -1, "-1");
    Assert(fold_i() == 123, "int 123");
    Assert(fold_mi() == -123, "int -123");
    Assert(fold_just() == 16777215ll, "2^24-1");
    Assert(fold_lim() == 16777216ll, "2^24");
    Assert(fold_nlim() == -16777216ll, "-2^24");
    Assert(fold_njust() == -16777215ll, "-(2^24-1)");
    Assert(fold_u() == 16777216ll, "unsigned 2^24");
    Assert(wide_int() == 1, "high bit int cast is compiled");
    Assert(wide_ll() == 1, "high bit long cast is compiled");
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("integer cast through double folds inside 24 bits");
    suite_add_test(test_castfold);
    return suite_run();
}
