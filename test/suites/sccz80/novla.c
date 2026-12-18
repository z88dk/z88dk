/* __STDC_NO_VLA__ is 1. Constant arrays, flexible members, and
   incomplete arrays stay valid. */
#include "test.h"
#include <stdlib.h>

#if !defined(__STDC_NO_VLA__) || __STDC_NO_VLA__ != 1
#error __STDC_NO_VLA__ must be 1
#endif

enum { N = 4 };
#define M 3

extern int incomplete[];

struct fam {
    int n;
    int a[];
};

struct fam0 {
    int n;
    int a[0];
};

static int sized[sizeof(int)];
static int sum_init[] = { 1, 2, 3 };

static int decay(int n, int a[])
{
    return n + (int)sizeof a;
}

static int ice_sizeof(int n, char buf[sizeof n])
{
    return n + (int)sizeof buf;
}

static int fixed(void)
{
    int a[5];
    int b[N];
    int c[M];
    int d[sizeof(int) * 2];
    int e[1 + 2];
    int (*p)[4];
    int m[2][3];
    int local[2];

    (void)a;
    (void)p;
    (void)local;
    return (int)sizeof a + (int)sizeof b + (int)sizeof c + (int)sizeof d
        + (int)sizeof e + (int)sizeof *p + (int)sizeof m
        + decay(3, local) + ice_sizeof(9, 0);
}

void test_novla(void)
{
    assertEqual(__STDC_NO_VLA__, 1);
    assertEqual((int)sizeof(int[4]), 8);
    assertEqual((int)sizeof sized, 4);
    assertEqual((int)sizeof sum_init, 6);
    assertEqual((int)sizeof(struct fam), 2);
    assertEqual((int)sizeof(struct fam0), 2);
    /* 10+8+6+8+6+8+12 + (3+2) + (9+2) = 74 */
    assertEqual(fixed(), 74);
}

int suite_novla(void)
{
    suite_setup("No VLA");
    suite_add_test(test_novla);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_novla());
}
