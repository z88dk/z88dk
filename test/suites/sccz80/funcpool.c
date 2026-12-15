#include "test.h"

/* A string before __func__ occupies pool offset 0. The use must still
   address the pool, not a code label numbered with that offset. */
static int probe(void)
{
    const char *p = "x";

    return p[0] == 'x' && __func__[0] == 'p' && __func__[4] == 'e' && __func__[5] == 0;
}

/* No earlier literal: the old use was the undefined label i_0. */
static int bare(void)
{
    return __func__[0] == 'b' && __func__[3] == 'e' && __func__[4] == 0;
}

void test_funcpool(void)
{
    Assert(probe(), "pool offset is not the pool label");
    Assert(bare(), "first string still names the function");
}

int main(void)
{
    suite_setup("func pool");
    suite_add_test(test_funcpool);
    exit(suite_run());
}
