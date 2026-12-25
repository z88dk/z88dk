#include "test.h"

/* A cast on a static pointer sum selects the addition's type.
   (char *) of an int array stays a one-byte step. 80cc still scales
   from the symbol, so this file is not in the 80cc leg. */

int cast_a[4] = {10, 20, 30, 40};
char *cast_c = (char *)cast_a + 2;
long *cast_l = (long *)cast_a + 1;
int *cast_i = (int *)cast_a + 2;
char *cast_outer = (char *)(int *)cast_a + 2;

void test_init_cast_scale(void)
{
    Assert((char *)cast_c - (char *)cast_a == 2, "char cast stays 2");
    Assert((char *)cast_l - (char *)cast_a == 4, "long cast is 4");
    Assert((char *)cast_i - (char *)cast_a == 4, "int cast is 4");
    Assert(*cast_i == 30, "int cast reads 30");
    Assert((char *)cast_outer - (char *)cast_a == 2, "outer char cast is 2");
}

int suite_initscalecast(void)
{
    suite_setup("Static cast pointer scale");
    suite_add_test(test_init_cast_scale);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_initscalecast());
}
