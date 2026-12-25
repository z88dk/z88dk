/* `(far(1))` is a call when far is a function. A type look-ahead must
   not diagnose the argument or keep a function type. */
#include "test.h"

int far(int x)
{
    return x + 1;
}

static void test_call_fn(void)
{
    int near = 4;

    Assert((far(1)) == 2, "call (far(1))");
    Assert((far(near)) == 5, "call (far(near))");
    Assert(sizeof(far(1)) == 2, "sizeof call");
    Assert(_Generic(far(1), int: 1, default: 0) == 1, "generic call");
    {
        typeof(far(1)) x;

        x = 3;
        Assert(x == 3 && sizeof(x) == 2, "typeof call");
    }
}

int suite_farcall(void)
{
    suite_setup("Call named far");
    suite_add_test(test_call_fn);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_farcall();
    exit(res);
}
