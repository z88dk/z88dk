/* A 32-bit add of a constant whose high half contains a zero byte.
   On 8080, 8085, gbz80 and vm1 that byte is loaded into A and added
   with the carry from the low half. ld a,0 must keep that carry:
   xor a clears it. The left operand is volatile so the add is not folded. */
#include "test.h"
#include <stdint.h>

static volatile uint32_t v;

static uint32_t add_mid0(void)
{
    return v + 0xf800da2eu;
}

static uint32_t add_chain(void)
{
    return (0xe437a7e0u + v) + (0x03be7718u + 0xf4426316u);
}

static uint32_t add_top0(void)
{
    return 0x00fef16bu + (0xc2c034a8u | v);
}

static uint32_t add_topbyte(void)
{
    return v + 0x00b7fb58u;
}

static uint32_t add_mid_nocarry(void)
{
    return v + 0xf8000001u;
}

static uint32_t add_both(void)
{
    return v + 0x12345678u;
}

static void test_carry(void)
{
    v = 0xe437a7e0u;
    assertEqual(add_mid0(), 0xdc38820eu);
    v = 0;
    assertEqual(add_chain(), 0xdc38820eu);
    v = 0;
    assertEqual(add_top0(), 0xc3bf2613u);
    v = 0x005004a8u;
    assertEqual(add_topbyte(), 0x01080000u);
    v = 0;
    assertEqual(add_mid_nocarry(), 0xf8000001u);
    v = 0x0000ffffu;
    assertEqual(add_both(), 0x12355677u);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("long add keeps a carry into a zero constant byte");
    suite_add_test(test_carry);
    return suite_run();
}
