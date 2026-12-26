/* A block-scope extern designates the file-scope object. It hides an
   automatic of the same name and is popped with the block. */
#include "test.h"
#include <stdlib.h>

int x = 1;
int y;
int ax[2] = { 4, 5 };
static int s = 4;

int hidden_fn(void)
{
    return 11;
}

static int shadow(void)
{
    int x = 2;

    {
        extern int x;

        if (x != 1)
            return 1;
    }
    if (x != 2)
        return 2;
    return 0;
}

static int nested(void)
{
    int x = 2;

    {
        int x = 3;

        {
            extern int x;

            if (x != 1)
                return 1;
        }
        if (x != 3)
            return 3;
    }
    if (x != 2)
        return 2;
    return 0;
}

/* The inner block still sees the outer extern. The automatic returns. */
static int inner_sees(void)
{
    int x = 2;
    int n;

    {
        extern int x;

        {
            n = x;
        }
        if (n != 1 || x != 1)
            return 1;
    }
    return x == 2 ? 0 : 2;
}

/* No file-scope initialiser. The extern is that object, not the automatic. */
static int hide_auto(void)
{
    int y = 7;

    {
        extern int y;

        if (y != 0)
            return 1;
        y = 9;
    }
    if (y != 7)
        return 7;
    {
        extern int y;

        if (y != 9)
            return 9;
    }
    return 0;
}

static int param_hide(int x)
{
    {
        extern int x;

        if (x != 1)
            return 1;
    }
    if (x != 3)
        return 3;
    return 0;
}

/* A file-scope static keeps its linkage through a block extern. */
static int file_static(void)
{
    extern int s;
    int before = s;

    s = before + 1;
    if (s != before + 1)
        return 1;
    s = before;
    return 0;
}

static int repeated(void)
{
    int x = 2;

    {
        extern int x;
        extern int x;

        if (x != 1)
            return 1;
    }
    return x == 2 ? 0 : 2;
}

static int comma_list(void)
{
    int x = 2;

    {
        extern int x, s;

        if (x != 1 || s != 4)
            return 1;
    }
    return x == 2 ? 0 : 2;
}

/* An array and an address must name the file-scope object, not a stack slot. */
static int array_hide(void)
{
    int ax = 8;

    {
        extern int ax[2];

        if (ax[0] != 4 || ax[1] != 5)
            return 1;
    }
    return ax == 8 ? 0 : 8;
}

static int address_of(void)
{
    int x = 2;
    int *p;

    {
        extern int x;

        p = &x;
        if (*p != 1)
            return 1;
    }
    return x == 2 ? 0 : 2;
}

static int fn_hide(void)
{
    int hidden_fn = 4;

    {
        extern int hidden_fn(void);

        if (hidden_fn() != 11)
            return 1;
    }
    return hidden_fn == 4 ? 0 : 4;
}

void test_externshadow(void)
{
    assertEqual(shadow(), 0);
    assertEqual(nested(), 0);
    assertEqual(inner_sees(), 0);
    assertEqual(hide_auto(), 0);
    assertEqual(param_hide(3), 0);
    assertEqual(file_static(), 0);
    assertEqual(repeated(), 0);
    assertEqual(comma_list(), 0);
    assertEqual(array_hide(), 0);
    assertEqual(address_of(), 0);
    assertEqual(fn_hide(), 0);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("block extern shadow");
    suite_add_test(test_externshadow);
    exit(suite_run());
}
