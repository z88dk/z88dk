/* A 16-bit variable assigned a 32-bit expression (`x = (unsigned)(x << 1) ^
 * 0xA5C3UL`): the long result must be truncated into the variable, not built
 * straight into it. The destination hint used to take the long operation's
 * width, which turned the 16-bit parameter into a four-byte value: the code
 * wrote past its slot, and the else arm shifted a long.
 */
#include "test.h"

#define NI __attribute__((noinline))

NI static unsigned int poly_param(unsigned int x)
{
    if (x & 0x8000) x = (unsigned int)(x << 1) ^ 0xA5C3UL; else x <<= 1;
    return x;
}

NI static unsigned int poly_local(unsigned int v)
{
    unsigned int x = v;
    if (x & 0x8000) x = (unsigned int)(x << 1) | 0x0101UL; else x <<= 1;
    return x;
}

NI static unsigned int straight(unsigned int x)
{
    x = (unsigned int)(x << 1) + 0x0303UL;
    return x;
}

NI static unsigned int sub_param(unsigned int x)
{
    if (x & 0x8000) x = (unsigned int)(x << 1) - 0x0007UL; else x = x + 1;
    return x;
}

/* the neighbour of the written slot must not change */
NI static unsigned int guard(void)
{
    volatile unsigned int before = 0x1234, after = 0x5678;
    unsigned int x = 0xB4E1;
    if (x & 0x8000) x = (unsigned int)(x << 1) ^ 0xA5C3UL; else x <<= 1;
    return (before == 0x1234 && after == 0x5678) ? x : 0;
}

static void test_param(void)
{
    Assert(poly_param(0xB4E1) == 0xCC01, "param, bit 15 set");
    Assert(poly_param(0x34E1) == 0x69C2, "param, bit 15 clear");
    Assert(poly_param(0x8000) == 0xA5C3, "param, only bit 15");
    Assert(poly_param(0x0000) == 0x0000, "param, zero");
}

static void test_local_and_others(void)
{
    Assert(poly_local(0xB4E1) == 0x69C3, "local, or, bit 15 set");
    Assert(poly_local(0x34E1) == 0x69C2, "local, or, bit 15 clear");
    Assert(straight(0xFFFF) == 0x0301, "straight add, wraps");
    Assert(sub_param(0x8001) == 0xFFFB, "sub, bit 15 set");
    Assert(sub_param(0x0001) == 0x0002, "sub, else arm");
    Assert(guard() == 0xCC01, "neighbouring locals unchanged");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a long expression assigned into a 16-bit variable");
    suite_add_test(test_param);
    suite_add_test(test_local_and_others);
    return suite_run();
}
