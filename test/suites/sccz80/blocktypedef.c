/* A typedef in a block names a type for the rest of that block (C 6.2.1, 6.7.8). */
#include "test.h"
#include <stdlib.h>

typedef long G;

static int plain(void)
{
    typedef int T;
    T x = 4;

    return sizeof(T) == 2 && x == 4;
}

static int shadow(void)
{
    typedef char G;     /* hides the file's G */
    G c = 1;
    int r = sizeof(G) == 1 && c == 1;

    {
        typedef int G;
        r = r && sizeof(G) == 2;
    }
    return r && sizeof(G) == 1;
}

static int outer_back(void)
{
    {
        typedef char G;
        G c = 0;

        (void)c;
    }
    return sizeof(G) == 4;     /* the file's G again */
}

static int aggregates(void)
{
    typedef struct { int a; int b; } P;
    typedef int Arr[3];
    typedef P *PP;
    P p = { 1, 2 };
    Arr a = { 3, 4, 5 };
    PP q = &p;

    return q->b == 2 && a[2] == 5 && sizeof(Arr) == 6 && sizeof(P) == 4;
}

static int in_loops(void)
{
    int i, n = 0;

    for (i = 0; i < 6; i++) {
        typedef unsigned char B;
        B v = (B)i;

        if (i == 1)
            continue;
        if (i == 4)
            break;
        n += v;
    }
    while (n < 100) {
        typedef int W;
        W k = 50;

        n += k;
    }
    return n;
}

static int multi(void)
{
    typedef int A, *B;
    A x = 3;
    B p = &x;

    return *p == 3;
}

void test_blocktypedef(void)
{
    assertEqual(plain(), 1);
    assertEqual(shadow(), 1);
    assertEqual(outer_back(), 1);
    assertEqual(aggregates(), 1);
    assertEqual(in_loops(), 105);
    assertEqual(multi(), 1);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("block-scope typedef");
    suite_add_test(test_blocktypedef);
    exit(suite_run());
}
