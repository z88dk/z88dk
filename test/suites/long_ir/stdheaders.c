/* C11 <stdalign.h> and <stdnoreturn.h>. 80cc and sdcc know _Alignas, _Alignof and
   _Noreturn; sccz80 does not, so the headers drop alignas and noreturn there and
   make alignof(x) 1. Only what holds on every compiler is checked. */
#include <stdalign.h>
#include <stdnoreturn.h>
#include "test.h"

static alignas(int) char small;
static unsigned char table[4];

noreturn void never_returns(void)
{
    for (;;)
        ;
}

static int guarded(int x)
{
    if (x > 100) never_returns();
    return x + 1;
}

static void test_stdheaders(void)
{
    Assert(__alignas_is_defined == 1, "__alignas_is_defined");
    Assert(__alignof_is_defined == 1, "__alignof_is_defined");
    Assert(alignof(char) == 1, "alignof(char)");
    Assert(alignof(int) >= 1, "alignof(int)");
    small = 5;
    table[3] = 7;
    Assert(sizeof small == 1 && small == 5, "alignas on a static");
    Assert(table[3] == 7, "static array");
    Assert(guarded(4) == 5, "noreturn function not taken");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("stdalign and stdnoreturn");
    suite_add_test(test_stdheaders);
    return suite_run();
}
