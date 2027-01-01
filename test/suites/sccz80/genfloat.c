#include "test.h"

/* A folded float comparison is int, and the value is 0 or 1.
   The same checks are linked three ways: -lm (math32), --math32,
   and --math16 --math32. --math16 is the half-float adjunct. The
   alias is an explicit maths selection, so -lm does not also add
   math32; the third link names --math32. The runtime compares call
   the library; a store keeps the call from folding. */

static volatile float sink;

static float idf(float x)
{
    sink = x;
    return x;
}

static void test_folded(void)
{
    Assert(_Generic(1.0 < 2.0, int: 1, default: 0) == 1, "a folded < is int");
    Assert(_Generic(1.0 > 2.0, int: 1, default: 0) == 1, "a folded > is int");
    Assert(_Generic(1.0 <= 2.0, int: 1, default: 0) == 1, "a folded <= is int");
    Assert(_Generic(1.0 >= 2.0, int: 1, default: 0) == 1, "a folded >= is int");
    Assert(_Generic(1.0 == 1.0, int: 1, default: 0) == 1, "a folded == is int");
    Assert(_Generic(1.0 != 2.0, int: 1, default: 0) == 1, "a folded != is int");
    Assert(sizeof(1.0 < 2.0) == sizeof(int), "sizeof a folded comparison");
    Assert((1.0 < 2.0) && !(1.0 > 2.0) && (1.0 <= 2.0) && (1.0 >= 1.0)
        && (1.0 == 1.0) && (1.0 != 2.0), "folded comparisons keep their value");
    Assert((1.0 < 2.0) + (1.0 > 2.0) == 1, "folded comparisons add as int");
    Assert(_Generic(1.0 + 2.0, int: 1, default: 0) == 0, "folded arithmetic is not int");
    Assert(1.0 + 2.0 == 3.0, "a folded sum is 3");
}

static void test_runtime(void)
{
    float a = idf(1.0f);
    float b = idf(2.0f);

    Assert(_Generic(a < b, int: 1, default: 0) == 1, "a runtime < is int");
    Assert(_Generic(a > b, int: 1, default: 0) == 1, "a runtime > is int");
    Assert(_Generic(a <= b, int: 1, default: 0) == 1, "a runtime <= is int");
    Assert(_Generic(a >= b, int: 1, default: 0) == 1, "a runtime >= is int");
    Assert(_Generic(a == b, int: 1, default: 0) == 1, "a runtime == is int");
    Assert(_Generic(a != b, int: 1, default: 0) == 1, "a runtime != is int");
    Assert(sizeof(a < b) == sizeof(int), "sizeof a runtime comparison");
    Assert((a < b) && !(a > b) && (a <= b) && !(a >= b)
        && !(a == b) && (a != b) && (a == a), "runtime comparisons keep their value");
    Assert((a < b) + (b < a) == 1, "runtime comparisons add as int");
    Assert(idf(1.0f) + idf(2.0f) == 3.0f, "a runtime sum is 3");
}

#ifdef __MATH_MATH16
static volatile _Float16 hsink;

static _Float16 idh(_Float16 x)
{
    hsink = x;
    return x;
}

static void test_half(void)
{
    _Float16 a = idh((_Float16)1.0);
    _Float16 b = idh((_Float16)2.0);

    Assert(_Generic((_Float16)1.0 < (_Float16)2.0, int: 1, default: 0) == 1, "a folded half < is int");
    Assert(_Generic(a < b, int: 1, default: 0) == 1, "a runtime half < is int");
    Assert(_Generic(a > b, int: 1, default: 0) == 1, "a runtime half > is int");
    Assert(_Generic(a == a, int: 1, default: 0) == 1, "a runtime half == is int");
    Assert(_Generic(a != b, int: 1, default: 0) == 1, "a runtime half != is int");
    Assert(sizeof(a < b) == sizeof(int), "sizeof a half comparison");
    Assert((a < b) && !(a > b) && (a <= b) && !(a >= b)
        && !(a == b) && (a != b), "half comparisons keep their value");
    Assert((a < b) + (b < a) == 1, "half comparisons add as int");
    Assert(((_Float16)1.0 < (_Float16)2.0) && !((_Float16)1.0 > (_Float16)2.0), "folded half values");
}
#endif

int suite_genfloat(void)
{
    suite_setup("Float comparison link");
    suite_add_test(test_folded);
    suite_add_test(test_runtime);
#ifdef __MATH_MATH16
    suite_add_test(test_half);
#endif
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res;

    (void)argc;
    (void)argv;
    res = suite_genfloat();
    exit(res);
}
