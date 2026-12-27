#include "test.h"

/* The derived name of another function is an ordinary object.
   Each function's __func__ is that function's name, including in a
   nested block. */
static const char st_notafunc___func__[] = "FAKE!";

static int nested(void)
{
    const char *outer = __func__;

    if (outer[0] != 'n' || outer[6] != 0)
        return 0;
    {
        const char *inner = __func__;

        return inner[0] == 'n' && inner[6] == 0 && outer[6] == 0;
    }
}

static int other(void)
{
    return __func__[0] == 'o' && __func__[4] == 'r' && __func__[5] == 0;
}

void test_funcshapes(void)
{
    Assert(nested(), "nested block");
    Assert(other(), "a different function");
    Assert(st_notafunc___func__[0] == 'F' && st_notafunc___func__[5] == 0,
        "an unrelated derived name");
}

int main(void)
{
    suite_setup("func shapes");
    suite_add_test(test_funcshapes);
    exit(suite_run());
}
