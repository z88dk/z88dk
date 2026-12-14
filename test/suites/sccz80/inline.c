#include "test.h"
#include <stdlib.h>

/* inline is accepted and ignored. Calls stay calls.
   static inline is internal. A non-static inline is published. */

static inline int square(int x)
{
    return x * x;
}

inline int cube(int x)
{
    return x * x * x;
}

extern int cube(int x);

void test_inline_probe(void)
{
    Assert(square(3) == 9 && cube(2) == 8, "square(3) == 9 && cube(2) == 8");
}

int suite_inline(void)
{
    suite_setup("inline function specifier");
    suite_add_test(test_inline_probe);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_inline();
    exit(res);
}
