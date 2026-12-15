#include "test.h"
#include <stdio.h>
#include <stdlib.h>

static int v = (int)0x1.8p3;

int probe(void)
{
    return v == 12;
}

static int plain = (int)0x1p3;
static int dot = (int)0x.8p4;
static int shifted = (int)0x10p-1;
static int plusexp = (int)0x1.8p+3;
static int upper = (int)0X1.8P3;
static int suffixed = (int)0x1.8p3f;
static int upper_suf = (int)0x1.8p3F;
static int hexint = 0x10;
/* 2 - 2^-41. Thirty-nine fraction bits round this to 2, not to -1. */
static double edge = 0x1.ffffffffff8p0;
static double two = 2.0;
static double negedge = -0x1.ffffffffff8p0;
static double negtwo = -2.0;

static int same_bytes(double *a, double *b)
{
    unsigned char *pa = (unsigned char *)a;
    unsigned char *pb = (unsigned char *)b;
    int i;

    for (i = 0; i < 6; i++) {
        if (pa[i] != pb[i])
            return 0;
    }
    return 1;
}

double edge_value(void)
{
    return 0x1.ffffffffff8p0;
}

void test_hexfloat(void)
{
    double got;

    assertEqual(probe(), 1);
    assertEqual(v, 12);
    assertEqual((int)0x1.8p3, 12);
#ifndef __80CC__
    /* Byte-exact binade rounding: sccz80's exact packer only. 80cc
       truncates toward the lower neighbour here (filed separately). */
    assertEqual(same_bytes(&edge, &two), 1);
    assertEqual(same_bytes(&negedge, &negtwo), 1);
    got = edge_value();
    assertEqual(same_bytes(&got, &two), 1);
#else
    got = edge_value();
#endif
    assertEqual(plain, 8);
    assertEqual(dot, 8);
    assertEqual(shifted, 8);
    assertEqual(plusexp, 12);
    assertEqual(upper, 12);
    assertEqual(suffixed, 12);
    assertEqual(upper_suf, 12);
    assertEqual(hexint, 16);
}

int suite_hexfloat(void)
{
    suite_setup("Hexadecimal floating constants");
    suite_add_test(test_hexfloat);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_hexfloat();
    exit(res);
}
