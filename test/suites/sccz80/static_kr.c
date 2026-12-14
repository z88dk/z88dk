#include "test.h"
#include <stdlib.h>

/* Implicit-int K&R. static stays internal. The next function is published,
   so a saved storage class cannot stick. typed is the explicit-int path. */

static foo(x)
int x;
{
    return x;
}

published(y)
int y;
{
    return y + 1;
}

static int typed(z)
int z;
{
    return z + 2;
}

static inline hidden(w)
int w;
{
    return w + 3;
}

void test_static_kr(void)
{
    Assert(foo(4) == 4 && published(4) == 5 && typed(4) == 6 && hidden(4) == 7,
           "foo(4) == 4 && published(4) == 5 && typed(4) == 6 && hidden(4) == 7");
}

int suite_static_kr(void)
{
    suite_setup("static implicit-int K&R");
    suite_add_test(test_static_kr);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_static_kr();
    exit(res);
}
