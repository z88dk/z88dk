#include "test.h"

#ifdef __func__
#error __func__ is not a macro
#endif

static int probe(void)
{
    return __func__[0] == 'p' && __func__[4] == 'e' && __func__[5] == 0
        && sizeof(__func__) == 6;
}

static int hidden(void)
{
    return __func__[0] == 'h' && __func__[6] == 0 && sizeof(__func__) == 7;
}

static int local_name(void)
{
    char __func__[4];

    __func__[0] = 'z';
    return __func__[0] == 'z' && sizeof(__func__) == 4;
}

void test_funcname(void)
{
    Assert(probe(), "probe");
    Assert(hidden(), "static function name");
    Assert(local_name(), "a local of this name hides the array");
}

int main(void)
{
    suite_setup("func name");
    suite_add_test(test_funcname);
    exit(suite_run());
}
