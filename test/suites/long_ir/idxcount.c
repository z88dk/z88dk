/* A counted loop whose counter would not fit a register, because the body does
 * 32-bit work that takes BC, DE and HL, now keeps its byte counter in an index
 * half (`dec iyl; jr nz`) instead of a stack slot. The bodies are a bit-serial
 * CRC (the loop-carried long shifted and xored) and a plain count down; each is
 * compared with the same computation through volatiles.
 */
#include "test.h"

#define NI __attribute__((noinline))

NI static unsigned int crc_step(unsigned int crc, unsigned char c)
{
    unsigned long x = ((unsigned long)crc << 8) + c;
    unsigned int i;
    for (i = 0; i < 8; i++) {
        x = x << 1;
        if (x & 0x01000000UL)
            x = x ^ 0x01102100UL;
    }
    return (unsigned int)((x & 0x00ffff00UL) >> 8);
}

NI static unsigned int crc_step_ref(unsigned int crc, unsigned char c)
{
    volatile unsigned long x = ((unsigned long)crc << 8) + c;
    volatile unsigned int i;
    for (i = 0; i < 8; i++) {
        x = x << 1;
        if (x & 0x01000000UL)
            x = x ^ 0x01102100UL;
    }
    return (unsigned int)((x & 0x00ffff00UL) >> 8);
}

NI static unsigned long fold(unsigned long v, unsigned char n)
{
    unsigned char i;
    unsigned long acc = 0;
    for (i = n; i > 0; i--) {
        acc = (acc << 3) ^ (v >> 1) ^ i;
        v = v + 0x01010101UL;
    }
    return acc;
}

NI static unsigned long fold_ref(unsigned long v, unsigned char n)
{
    volatile unsigned long acc = 0;
    volatile unsigned long vv = v;
    volatile unsigned char i;
    for (i = n; i > 0; i--) {
        acc = (acc << 3) ^ (vv >> 1) ^ i;
        vv = vv + 0x01010101UL;
    }
    return acc;
}

static void test_crc(void)
{
    unsigned int crc = 0xffffu, ref = 0xffffu;
    unsigned int i;
    for (i = 0; i < 64; i++) {
        crc = crc_step(crc, (unsigned char)(i * 5 + 3));
        ref = crc_step_ref(ref, (unsigned char)(i * 5 + 3));
        Assert(crc == ref, "crc step");
    }
}

static void test_fold(void)
{
    unsigned n;
    for (n = 1; n <= 17; n++)
        Assert(fold(0x12345679UL, (unsigned char)n) == fold_ref(0x12345679UL, (unsigned char)n),
               "fold");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("byte counter in an index half");
    suite_add_test(test_crc);
    suite_add_test(test_fold);
    return suite_run();
}
