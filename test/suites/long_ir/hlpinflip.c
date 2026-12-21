/* A pointer loop with a byte accumulator, compiled with the default IX frame. The sp-flip re-renders
   it against sp; the loop bound must still be pinned in HL there (hl-pin). Its first attempt trips
   over the accumulator's dead slot store, and the pin's veto used to outlive the dead-store retry
   that removes that store. hlpinflip_asm.ok checks the loop compare reads HL, not pop hl / push hl. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

static u8 buf[64];

static u8 sum(const u8 *p, u16 n)
{
    u16 i;
    u8 s = 0;

    for (i = 0; i < n; i++)
        s = (u8)(s + p[i]);
    return s;
}

static void test_hlpinflip(void)
{
    u16 i;
    u8 s = 0;

    for (i = 0; i < 64; i++) { buf[i] = (u8)(i * 37u + 11u); s = (u8)(s + buf[i]); }
    Assert(sum(buf, 64) == s, "sum 64");
    Assert(sum(buf, 1) == buf[0], "sum 1");
    Assert(sum(buf, 0) == 0, "sum 0");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Loop bound pinned after the sp flip");
    suite_add_test(test_hlpinflip);
    return suite_run();
}
