/* A byte accumulator that lives in a register through an inner loop, inside an outer loop whose
   header uses the same register for a 16-bit counter: the register must be stored back to the
   accumulator's slot when the inner loop exits. z80-bench crc8 on the SM83 returned the stale
   slot (0x5d instead of 0xb2). */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

static u8 buf[64];

static u8 crc8(const u8 *p, u16 len)
{
    u8 crc = 0, i;

    while (len--) {
        crc ^= *p++;
        for (i = 0; i < 8; i++) {
            if (crc & 0x80)
                crc = (u8)(crc << 1) ^ 0x1D;
            else
                crc <<= 1;
        }
    }
    return crc;
}

static void test_bytehomeloop(void)
{
    u16 i;

    for (i = 0; i < 64; i++) buf[i] = (u8)(i * 37u + 11u);
    Assert(crc8(buf, 64) == 163, "64 bytes");
    Assert(crc8(buf, 1) == 207, "1 byte");
    Assert(crc8(buf, 0) == 0, "no bytes");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Byte home across an inner loop");
    suite_add_test(test_bytehomeloop);
    return suite_run();
}
