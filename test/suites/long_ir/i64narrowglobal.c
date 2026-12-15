/* A long long value stored into a narrower global, by plain assignment or by a
 * compound operator, is truncated through the i64->int helper like the cast
 * and the local assignment: the wide value must not be stored as if it were
 * the narrow one's width (the destination then takes the wrong bytes).
 */
#include "test.h"

#define NI __attribute__((noinline))

long g32;
unsigned long gu32;
int g16;
unsigned int gu16;
long long src64 = 0x1122334455667788LL;

NI static long long mk(long long x) { return x; }

static void test_assign(void)
{
    g32 = mk(src64);
    Assert(g32 == 0x55667788L, "long long into a global long");
    gu32 = mk(0x8765432100ABCDEFLL);
    Assert(gu32 == 0x00ABCDEFUL, "long long into a global unsigned long");
    g16 = (int)0;
    g16 = mk(src64);
    Assert(g16 == 0x7788, "long long into a global int");
    gu16 = mk(0xFFFFFFFFFFFF1234LL);
    Assert(gu16 == 0x1234U, "long long into a global unsigned int");
}

static void test_compound(void)
{
    g32 = 1L;
    g32 += mk(src64);
    Assert(g32 == 0x55667789L, "global long += long long");
    g32 = 0L;
    g32 |= mk(0x00000000FF00FF00LL);
    Assert((unsigned long)g32 == 0xFF00FF00UL, "global long |= long long");
    g16 = 5;
    g16 += (int)mk(10LL);
    Assert(g16 == 15, "global int += long long");
    g16 = 0x1000;
    g16 ^= mk(0x1122334455661111LL);
    Assert(g16 == 0x0111, "global int ^= long long");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("long long stored into narrower globals");
    suite_add_test(test_assign);
    suite_add_test(test_compound);
    return suite_run();
}
