/* Frames of 5 and 6 bytes are reclaimed with `pop af` / `inc sp` (three pops
   at most), which leave HL and DE:HL alone, instead of the
   `ex de,hl; ld hl,N; add hl,sp; ld sp,hl; ex de,hl` restore: smaller and
   faster. Volatile locals give each function its frame; each result (char,
   int, long) must survive the teardown.
 */
#include "test.h"

#define NI __attribute__((noinline))

NI static int i6(int x)
{
    volatile int a = x, b = x * 3, c = x + 7;
    return a + b - c;
}

NI static int i5(int x)
{
    volatile int a = x, b = x ^ 0x55aa;
    volatile char k = (char)x;
    return a - b + k;
}

NI static long l6(int x)
{
    volatile int a = x, b = x * 5, c = x - 3;
    return (long)a * 70000L + b - c;
}

NI static unsigned char c6(unsigned char x)
{
    volatile int a = x, b = x + 1, c = x + 2;
    return (unsigned char)(a + b + c);
}

static void test_teardown(void)
{
    volatile int x = 1234;
    volatile unsigned char y = 200;
    Assert(i6(x) == 1234 + 3702 - 1241, "int, 6-byte frame");
    Assert(i5(x) == 1234 - (1234 ^ 0x55aa) + (int)(char)1234, "int, 5-byte frame");
    Assert(l6(x) == 1234L * 70000L + 6170L - 1231L, "long, 6-byte frame");
    Assert(c6(y) == (unsigned char)(200 + 201 + 202), "char, 6-byte frame");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("pop teardown");
    suite_add_test(test_teardown);
    return suite_run();
}
