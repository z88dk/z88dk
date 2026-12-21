/* __func__ is an array object: its address can be taken (C99 6.4.2.2). */
#include "test.h"
#include <stdlib.h>

static int addr(void)
{
    return sizeof(*&__func__) == 5 && (*&__func__)[0] == 'a' && (*&__func__)[3] == 'r' && (*&__func__)[4] == 0;
}

static int through_pointer(void)
{
    const char (*p)[sizeof(__func__)] = &__func__;

    return sizeof(*p) == 16 && (*p)[0] == 't' && (*p)[14] == 'r';
}

void test_funcaddr(void)
{
    Assert(addr(), "the address of __func__");
    Assert(through_pointer(), "a pointer to the __func__ array");
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("address of __func__");
    suite_add_test(test_funcaddr);
    exit(suite_run());
}
