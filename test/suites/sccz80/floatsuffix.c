/* Uppercase F and L are floating suffixes, the same as f and l. */

#include "test.h"
#include <stdio.h>
#include <stdlib.h>

static int from_l = (int)1.0L;
static int from_f = (int)1.5F;
static int from_l_lower = (int)1.0l;
static int from_f_lower = (int)1.5f;

int probe_l(void)
{
    return (int)1.0L;
}

int probe_f(void)
{
    return (int)1.5F;
}

void test_suffix(void)
{
    assertEqual(from_l, 1);
    assertEqual(from_f, 1);
    assertEqual(from_l_lower, 1);
    assertEqual(from_f_lower, 1);
    assertEqual(probe_l(), 1);
    assertEqual(probe_f(), 1);
}

int suite_suffix(void)
{
    suite_setup("Float suffix case");
    suite_add_test(test_suffix);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_suffix();
    exit(res);
}
