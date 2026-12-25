/* The operand may cross a line. A column saved without the line
   lands on the next line and the operand is not parsed.
   far and near name objects here. */
#include "test.h"

static void test_generic_split(void)
{
    int far = 4;
    int near_ = 2;
    int one;

    one = _Generic(
        far + near_, int: 1, default: 0);
    Assert(one == 1, "controlling expression on the next line");
    one = _Generic(
        far, int: 1, default: 0);
    Assert(one == 1, "controlling name on the next line");
    one = _Generic(far
        + near_, int: 1, long: 2, default: 3);
    Assert(one == 1, "controlling sum split after the name");
}

static void test_typeof_split(void)
{
    long far = 4;
    int near_ = 2;
    typeof(far
        + near_) split = 7;

    Assert(sizeof(split) == sizeof(long) && split == 7, "typeof sum split after the name");
}

int suite_farsplit(void)
{
    suite_setup("Far split operand");
    suite_add_test(test_generic_split);
    suite_add_test(test_typeof_split);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_farsplit();
    exit(res);
}
