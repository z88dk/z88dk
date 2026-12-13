#include "test.h"
#include <stdio.h>
#include <stdlib.h>

static int ticks;

static int zero(void)
{
    ticks++;
    return 0;
}

static int bump(int v)
{
    ticks++;
    return v;
}

static int probe(void)
{
    return (zero() ?: 5) == 5 && (3 ?: 5) == 3;
}

void test_probe(void)
{
    ticks = 0;
    Assert(probe(), "probe");
    assertEqual(ticks, 1);
}

void test_arms(void)
{
    int v;
    unsigned char uc;
    long L;
    unsigned long long q;
    int obj;
    int *p;
    int *nil;

    ticks = 0;
    assertEqual(bump(0) ?: 5, 5);
    assertEqual(ticks, 1);

    ticks = 0;
    assertEqual(bump(3) ?: 5, 3);
    assertEqual(ticks, 1);

    ticks = 0;
    assertEqual(bump(0) ? : 5, 5);
    assertEqual(bump(8) ? : 5, 8);
    assertEqual(ticks, 2);

    assertEqual(0 ?: 5, 5);
    assertEqual(3 ?: 5, 3);
    assertEqual((0 ?: 5L), 5L);
    assertEqual((3 ?: 5L), 3L);

    v = 0;
    assertEqual(v ?: 5, 5);
    v = 4;
    assertEqual(v ?: 5, 4);
    v = -2;
    assertEqual(v ?: 5, -2);

    uc = 0;
    assertEqual(uc ?: 5, 5);
    uc = 200;
    assertEqual(uc ?: 5, 200);

    L = 0;
    assertEqual(L ?: 5L, 5L);
    L = 9;
    assertEqual(L ?: 5L, 9L);

    q = 0;
    assertEqual((int)(q ?: 5ULL), 5);
    q = 11;
    assertEqual((int)(q ?: 5ULL), 11);

    v = 0;
    assertEqual((v == 0) ?: 5, 1);
    v = 4;
    assertEqual((v == 0) ?: 5, 5);

    ticks = 0;
    assertEqual((0 && bump(1)) ?: 5, 5);
    assertEqual(ticks, 0);
    assertEqual((1 && bump(0)) ?: 5, 5);
    assertEqual(ticks, 1);
    assertEqual((1 && bump(4)) ?: 5, 1);
    assertEqual(ticks, 2);

    ticks = 0;
    assertEqual((bump(1), 0) ?: 7, 7);
    assertEqual(ticks, 1);
    assertEqual((bump(6), 6) ?: 7, 6);
    assertEqual(ticks, 2);

    obj = 7;
    nil = 0;
    p = &obj;
    Assert((nil ?: p) == p, "null pointer falls through");
    Assert((p ?: nil) == p, "live pointer is kept");
    assertEqual(*(p ?: nil), 7);

    assertEqual(0 ?: 1 ?: 9, 1);
    assertEqual(0 ?: 0 ?: 9, 9);
    assertEqual(4 ?: 0 ?: 9, 4);

    v = 0;
    assertEqual(v++ ?: 5, 5);
    assertEqual(v, 1);
    v = 4;
    assertEqual(v++ ?: 5, 4);
    assertEqual(v, 5);
    v = 0;
    assertEqual(++v ?: 5, 1);
    assertEqual(v, 1);
}

int suite_elvis(void)
{
    suite_setup("Elvis operator");
    suite_add_test(test_probe);
    suite_add_test(test_arms);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_elvis();
    exit(res);
}
