/* inline is a function specifier, so it may follow the type: void inline f(void), unsigned inline g(void). */

#include "test.h"

static int inline add1(int a) { return a + 1; }
static unsigned inline twice(unsigned a) { return a * 2; }
static char inline low(int a) { return (char)a; }

void inline bump(int *p);
void inline bump(int *p) { ++*p; }

static long inline widen(int a) { return (long)a * 3; }

static void test_after_type(void)
{
    int v = 5;

    Assert(add1(v) == 6, "int after static inline");
    Assert(twice(21) == 42, "unsigned inline");
    Assert(low(0x141) == 0x41, "char inline");
    bump(&v);
    Assert(v == 6, "void inline, declared and defined");
    Assert(widen(100) == 300L, "long inline");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("inline after the type");
    suite_add_test(test_after_type);
    return suite_run();
}
