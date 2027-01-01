#include "test.h"

/* A near pointer is 16 bits and unsigned. A constant past 65535
   wraps. A far pointer keeps the bank and does not wrap at 16. */

static void test_near_const(void)
{
    Assert((char *)0x1FFFF == (char *)0xFFFF, "near 0x1FFFF is 0xFFFF");
    Assert((char *)0x10000 == (char *)0, "near 0x10000 is 0");
    Assert((char *)0xFFFF + 1 == (char *)0, "near add wraps");
    Assert((int *)0xFFFE + 1 == (int *)0, "near scaled add wraps");
    Assert((unsigned)(char *)0x1FFFF == 65535u, "near cast keeps 16 bits");
    Assert((unsigned)(char *)0x10000 == 0u, "near cast of 0x10000 is 0");
    Assert((char *)0xFFFF > (char *)0x7FFF, "near 0xFFFF is above 0x7FFF");
    Assert((char *)0x8000 > (char *)0x7FFF, "near 0x8000 is above 0x7FFF");
    Assert((unsigned)((char *)0x18000 >> 1) == 0x4000u, "near shift uses 16 bits");
    Assert((unsigned)((char *)0x8000 >> 1) == 0x4000u, "near logical shift");
    Assert((unsigned)((char *)1 << 15) == 0x8000u, "near shift 15");
}

static void test_far_const(void)
{
    Assert((char *__far)0x1FFFF != (char *__far)0xFFFF, "far 0x1FFFF is not 0xFFFF");
    Assert((char *__far)0x10000 != (char *__far)0, "far 0x10000 is not 0");
    Assert((char *__far)0xFFFF + 1 == (char *__far)0x10000, "far add keeps the bank");
}

int suite_kindptr(void)
{
    suite_setup("Near pointer width");
    suite_add_test(test_near_const);
    suite_add_test(test_far_const);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_kindptr());
}
