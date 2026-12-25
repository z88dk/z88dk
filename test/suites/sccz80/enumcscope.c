#include "test.h"
#include <stdlib.h>

/* Enumerators have the scope of their declaration. An inner one
   hides an outer enumerator or a local, and the outer binding is
   still there after the block.
   80cc still keeps the outer value, so this file is not on that leg. */

enum E { A = 1 };

static int test_t01(void)
{
    if (A != 1)
        return 1;
    {
        enum F { A = 2, B = 3 };

        if (A != 2 || B != 3)
            return 2;
    }
    if (A != 1)
        return 3;
    return 0;
}

static int test_t06(void)
{
    int A = 1;

    if (A != 1)
        return 1;
    {
        enum { A = 2 };

        if (A != 2)
            return 2;
    }
    if (A != 1)
        return 3;
    return 0;
}

enum Ed { Ad, Bd = 5, Cd, Dd = -1 };

static int test_d13(void)
{
    enum Ed e = Cd;
    int arr[Bd];

    return (Ad == 0 && Bd == 5 && Cd == 6 && Dd == -1
        && sizeof(e) == sizeof(int) && sizeof(arr) == 5 * sizeof(int)
        && e == 6) ? 0 : 1;
}

static int test_d14(void)
{
    enum E x = A;

    {
        enum E { A = 2, B = 3 };

        if (A != 2 || B != 3)
            return 1;
        (void)x;
    }
    if (A != 1)
        return 2;
    return 0;
}

static int test_bound(void)
{
    enum { N = 4 };
    int a[N];
    static int s = N;

    a[0] = N;
    return (sizeof(a) == 4 * sizeof(int) && s == 4 && a[0] == 4) ? 0 : 1;
}

void test_enumcscope(void)
{
    Assert(test_t01() == 0, "inner enumerator restores the outer one");
    Assert(test_t06() == 0, "inner enumerator hides a local");
    Assert(test_d13() == 0, "file-scope enumerators keep their values");
    Assert(test_d14() == 0, "inner enum tag restores enumerator A");
    Assert(test_bound() == 0, "a block enumerator is a constant bound");
}

int suite_enumcscope(void)
{
    suite_setup("Enum constant scope");
    suite_add_test(test_enumcscope);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_enumcscope();
    exit(res);
}
