/* A bit-at-a-time CRC-16 with the CRC in BC and its eight-step inner counter
 * in E. On kc160 and the Rabbits the word test of `len--` was judged to dirty
 * DE, so the counter stayed in a frame slot: `dec (ix+d)` every bit, 19% slower.
 *
 *  crc16      the CRC-16/XMODEM of a buffer, `while (len--)` outside, i < 8 inside
 */
#include "test.h"

static unsigned char buf[16];

unsigned short crc16(const unsigned char *p, unsigned short len)
{
    unsigned short crc = 0;
    unsigned char i;

    while (len--) {
        crc ^= (unsigned short)*p++ << 8;
        for (i = 0; i < 8; i++) {
            if (crc & 0x8000)
                crc = (unsigned short)(crc << 1) ^ 0x1021;
            else
                crc <<= 1;
        }
    }
    return crc;
}

static void check(void)
{
    unsigned char i;
    for (i = 0; i < 9; i++) buf[i] = "123456789"[i];
    assertEqual(crc16(buf, 9), 0x31C3);     /* the CRC-16/XMODEM check value */
    assertEqual(crc16(buf, 0), 0);
    assertEqual(crc16(buf, 1), 0x2672);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("crc16 with the bit counter in E");
    suite_add_test(check);
    return suite_run();
}
