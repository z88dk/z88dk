/* [ex-pair-hl] `ex de,hl; <rebuild HL>; ex de,hl; <replace HL>`: the first
   swap only parked an HL value that is overwritten straight after, so it goes.
   crc16_ccitt() with its arguments in registers keeps the data pointer in its
   slot and the CRC in BC; the byte shifted up for the xor is built in HL while
   HL still holds the pointer just stored, and staged to DE for `ld hl,bc`.
 */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned char buf[64];

NI static unsigned int crc16_ccitt(unsigned char *data, unsigned int len) __z88dk_fastcall(1)
{
    unsigned int crc = 0xFFFFU;
    unsigned char *end = data + len;
    while (data < end) {
        crc ^= ((unsigned int)*data++) << 8;
        crc = (crc & 0x8000U) ? ((crc << 1) ^ 0x1021U) : (crc << 1);
        crc = (crc & 0x8000U) ? ((crc << 1) ^ 0x1021U) : (crc << 1);
        crc = (crc & 0x8000U) ? ((crc << 1) ^ 0x1021U) : (crc << 1);
        crc = (crc & 0x8000U) ? ((crc << 1) ^ 0x1021U) : (crc << 1);
        crc = (crc & 0x8000U) ? ((crc << 1) ^ 0x1021U) : (crc << 1);
        crc = (crc & 0x8000U) ? ((crc << 1) ^ 0x1021U) : (crc << 1);
        crc = (crc & 0x8000U) ? ((crc << 1) ^ 0x1021U) : (crc << 1);
        crc = (crc & 0x8000U) ? ((crc << 1) ^ 0x1021U) : (crc << 1);
    }
    return crc;
}

static void test_crc(void)
{
    int i;
    for (i = 0; i < 9; i++) buf[i] = (unsigned char)('1' + i);
    Assert(crc16_ccitt(buf, 9) == 0x29B1U, "CRC-16/CCITT-FALSE of 123456789");
    Assert(crc16_ccitt(buf, 0) == 0xFFFFU, "empty buffer");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("ex pair around a dead HL");
    suite_add_test(test_crc);
    return suite_run();
}
