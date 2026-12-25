#include "test.h"
#include <stdlib.h>

/* A tag in a block hides an outer tag of the same name.
   Enumerators are a separate binding: an inner A that replaces
   an outer A stays replaced until that binding is undone.
   80cc still has one tag scope, so this file is not on that leg. */

struct S { int a; };

static int test_e12(void)
{
    struct S x;

    x.a = 1;
    {
        struct S { int b; int c; } y;

        y.b = 2;
        y.c = 3;
        if (sizeof y != 2 * sizeof(int))
            return 1;
    }
    if (sizeof x != sizeof(int))
        return 2;
    return x.a == 1 ? 0 : 3;
}

static int test_g06(void)
{
    struct Local { int a; int b; } x;

    x.a = 1;
    x.b = 2;
    if (x.a + x.b != 3)
        return 1;
    {
        struct Local { int c; } y;

        y.c = 4;
        if (sizeof y != sizeof(int))
            return 2;
    }
    return 0;
}

static int test_m15(void)
{
    struct S;
    struct S *p;

    {
        struct S { int b; } x;

        x.b = 2;
        if (sizeof x != sizeof(int))
            return 1;
    }
    p = 0;
    (void)p;
    return sizeof(struct S) == sizeof(int) ? 0 : 2;
}

enum E { A = 1 };

static int test_t03(void)
{
    int E = 5;
    enum E x = A;

    return (E == 5 && x == 1) ? 0 : 1;
}

static int test_t05_inner(void)
{
    enum E x = A;

    {
        enum E { A = 2, B = 3 };

        if (A != 2 || B != 3)
            return 1;
        (void)x;
    }
    /* A is still 2 here. Restoring the outer enumerator is separate. */
    return A == 2 ? 0 : 2;
}

void test_tagblock(void)
{
    Assert(test_e12() == 0, "inner struct tag hides the outer one");
    Assert(test_g06() == 0, "nested blocks each define struct Local");
    Assert(test_m15() == 0, "a forward use keeps the outer struct");
    Assert(test_t03() == 0, "an enum tag and a variable share a name");
    Assert(test_t05_inner() == 0, "an inner enum tag accepts new enumerators");
}

int suite_tagblock(void)
{
    suite_setup("Tag block scope");
    suite_add_test(test_tagblock);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_tagblock();
    exit(res);
}
