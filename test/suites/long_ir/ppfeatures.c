/* C23 and C2y preprocessor features, through the compiler: #elifdef and #elifndef,
   __COUNTER__, __VA_OPT__ and an omitted variable argument. ucpp's own checks of the
   token output are in src/ucpp/t/c23_preprocessor.t. */
#include "test.h"

#define PRESENT
#undef ABSENT

#ifdef ABSENT
#error "ABSENT is not defined"
#elifdef PRESENT
#define ELIFDEF 1
#else
#define ELIFDEF 0
#endif

#ifdef ABSENT
#error "ABSENT is not defined"
#elifndef ABSENT
#define ELIFNDEF 1
#else
#define ELIFNDEF 0
#endif

#define SUM(x, ...) ((x) __VA_OPT__(+ (__VA_ARGS__)))
#define CALL3(f, ...) f(1 __VA_OPT__(,) __VA_ARGS__)

static int two(int a, int b) { return a * 10 + b; }
static int one(int a) { return a * 10; }

static void test_ppfeatures(void)
{
    int c0 = __COUNTER__, c1 = __COUNTER__;

    Assert(ELIFDEF == 1, "#elifdef");
    Assert(ELIFNDEF == 1, "#elifndef");
    Assert(c1 == c0 + 1, "__COUNTER__ counts up");
    Assert(SUM(5) == 5, "__VA_OPT__ without arguments");
    Assert(SUM(5, 6) == 11, "__VA_OPT__ with an argument");
    Assert(CALL3(one) == 10, "__VA_OPT__(,) dropped");
    Assert(CALL3(two, 2) == 12, "__VA_OPT__(,) kept");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("C23 preprocessor");
    suite_add_test(test_ppfeatures);
    return suite_run();
}
