#include "test.h"

static int probe(void)
{
    return sizeof(__func__) == 6;
}

static int elem(void)
{
    return sizeof(__func__) == 5 && sizeof(__func__[0]) == 1;
}

void test_funcsize(void)
{
    Assert(probe(), "sizeof probe is 6");
    Assert(elem(), "sizeof elem is 5");
}

int main(void)
{
    suite_setup("func size");
    suite_add_test(test_funcsize);
    exit(suite_run());
}
