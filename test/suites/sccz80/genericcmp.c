/* The result of a comparison or logical operator is int (C 6.5.8 - 6.5.14). */
#include "test.h"
#include <stdlib.h>

static char c;
static unsigned char uc;
static long l;
static float f;
static char *p;
static unsigned char uarr[2];
static short sh;

void test_genericcmp(void)
{
    assertEqual(_Generic(c == c, int: 1, default: 0), 1);
    assertEqual(_Generic(c != 1, int: 1, default: 0), 1);
    assertEqual(_Generic(c < c, int: 1, default: 0), 1);
    assertEqual(_Generic(uc <= uc, int: 1, default: 0), 1);
    assertEqual(_Generic(l > l, int: 1, default: 0), 1);
    assertEqual(_Generic(f >= f, int: 1, default: 0), 1);
    assertEqual(_Generic(p == p, int: 1, default: 0), 1);
    assertEqual(_Generic(!c, int: 1, default: 0), 1);
    assertEqual(_Generic(c && c, int: 1, default: 0), 1);
    assertEqual(_Generic(c || c, int: 1, default: 0), 1);
    /* arithmetic promotes, an lvalue of the same small type does not */
    assertEqual(_Generic(c + c, int: 1, default: 0), 1);
    assertEqual(_Generic(uc * uc, int: 1, default: 0), 1);
    assertEqual(_Generic(-c, int: 1, default: 0), 1);
    assertEqual(_Generic(sh + sh, int: 1, default: 0), 1);
    assertEqual(_Generic(uarr[0], unsigned char: 1, default: 0), 1);
    assertEqual(_Generic(c, char: 1, default: 0), 1);
    assertEqual(_Generic(sh, short: 1, default: 0), 1);
    /* a comparison that folds to a constant is int as well */
    assertEqual(_Generic(1L == 1L, int: 1, default: 0), 1);
#ifdef __80CC
    /* sccz80 types a folded floating-point comparison as double */
    assertEqual(_Generic(1.0 < 2.0, int: 1, default: 0), 1);
#endif
    assertEqual(_Generic((char)1 == (char)2, int: 1, default: 0), 1);
    assertEqual(_Generic(1 != 2, int: 1, default: 0), 1);
    assertEqual(sizeof(c == c), sizeof(int));
    assertEqual(sizeof(l < l), sizeof(int));
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("comparison type");
    suite_add_test(test_genericcmp);
    exit(suite_run());
}
