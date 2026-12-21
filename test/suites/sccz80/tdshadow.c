/* A local of the same name hides a typedef. The typedef returns after
   that local's block. A block typedef is sccz80 only. */
#include "test.h"

typedef int T;

static void file_td(void)
{
    T x = 5;

    Assert(x == 5, "a file-scope typedef still names a type");
}

static void shadow(void)
{
    char T;

    T = 5;
    Assert(T + 40 == 45, "an assignment to a shadowing variable stores");
}

static void sized(void)
{
    char T;

    Assert(sizeof(T) == 1, "sizeof a shadowing variable is the variable");
}

static void assigned(void)
{
    char T;

    Assert((T = 5) + 40 == 45, "an assignment expression uses the variable");
}

static void after(void)
{
    {
        char T;

        T = 5;
    }
    {
        T x = 7;

        Assert(x == 7, "the typedef is visible again after the block");
    }
}

static void static_shadow(void)
{
    static char T;

    T = 5;
    Assert(T + 40 == 45, "a local static hides the typedef");
}

static void multiplied(void)
{
    char T = 3;
    int p = 4;

    Assert(T * p == 12, "a shadowing variable is an expression operand");
}

#ifndef __80CC
static void block_td(void)
{
    typedef char T;
    T x = 5;

    Assert((int)x + 40 == 45, "a block typedef hides the outer typedef");
}
#endif

int suite_tdshadow(void)
{
    suite_setup("Typedef shadow");
    suite_add_test(file_td);
    suite_add_test(shadow);
    suite_add_test(sized);
    suite_add_test(assigned);
    suite_add_test(after);
    suite_add_test(static_shadow);
    suite_add_test(multiplied);
#ifndef __80CC
    suite_add_test(block_td);
#endif
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res;

    (void)argc;
    (void)argv;
    res = suite_tdshadow();
    exit(res);
}
