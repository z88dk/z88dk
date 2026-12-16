/* A 16-bit value held in BC and shifted by a counted inner loop rides HL for that loop: it is
 * copied in once, shifted with `add hl,hl` (or `srl h; rr l`), and copied back on the way out.
 *
 *  crc_left     CRC-16/XMODEM, `x << 1` and the carry out of bit 15 selects the xor
 *  crc_right    CRC-16/ARC, reflected: `x >> 1` and bit 0 selects the xor
 *  crc_two      two counted loops over one value, with a use of it between them
 *  crc_outer    the value is also read and written by the outer loop
 *  crc_early    a loop with a second way out stays out of the region and must still be right
 *  crc_nox      a shift with no xor in the loop
 */
#include "test.h"

static unsigned char buf[16];

unsigned short crc_left(const unsigned char *p, unsigned short len)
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

unsigned short crc_right(const unsigned char *p, unsigned short len)
{
    unsigned short crc = 0;
    unsigned char i;

    while (len--) {
        crc ^= *p++;
        for (i = 0; i < 8; i++) {
            if (crc & 1)
                crc = (crc >> 1) ^ 0xA001;
            else
                crc >>= 1;
        }
    }
    return crc;
}

unsigned short crc_two(const unsigned char *p, unsigned short len)
{
    unsigned short crc = 0xFFFF;
    unsigned char i;

    while (len--) {
        crc ^= (unsigned short)*p++ << 8;
        for (i = 0; i < 4; i++) {
            if (crc & 0x8000) crc = (unsigned short)(crc << 1) ^ 0x1021;
            else crc <<= 1;
        }
        crc ^= 0x0F0F;
        for (i = 0; i < 4; i++) {
            if (crc & 0x8000) crc = (unsigned short)(crc << 1) ^ 0x8005;
            else crc <<= 1;
        }
    }
    return crc;
}

unsigned short crc_outer(const unsigned char *p, unsigned short len)
{
    unsigned short crc = 0x1234;
    unsigned char i, n = 0;

    while (len--) {
        for (i = 0; i < 3; i++) {
            if (crc & 0x8000) crc = (unsigned short)(crc << 1) ^ 0x1021;
            else crc <<= 1;
        }
        crc += *p++;
        n++;
    }
    return crc ^ n;
}

unsigned short crc_early(const unsigned char *p, unsigned short len)
{
    unsigned short crc = 0;
    unsigned char i;

    while (len--) {
        crc ^= (unsigned short)*p++ << 8;
        for (i = 0; i < 8; i++) {
            if (crc == 0x25EE) return 0xBEEF;
            if (crc & 0x8000) crc = (unsigned short)(crc << 1) ^ 0x1021;
            else crc <<= 1;
        }
    }
    return crc;
}

unsigned short crc_nox(unsigned short x, unsigned char n)
{
    unsigned char i;
    for (i = 0; i < n; i++) {
        if (x & 0x8000) x = (unsigned short)(x << 1) ^ 0;
        else x <<= 1;
    }
    return x;
}

static unsigned short ref_left(const unsigned char *p, int len)
{
    unsigned short c = 0;
    int i, b;
    for (i = 0; i < len; i++) {
        c ^= (unsigned short)p[i] << 8;
        for (b = 0; b < 8; b++) c = (c & 0x8000) ? (unsigned short)((c << 1) ^ 0x1021) : (unsigned short)(c << 1);
    }
    return c;
}

static void check(void)
{
    unsigned char i;
    for (i = 0; i < 9; i++) buf[i] = "123456789"[i];
    assertEqual(crc_left(buf, 9), 0x31C3);
    assertEqual(crc_left(buf, 0), 0);
    assertEqual(crc_left(buf, 1), 0x2672);
    assertEqual(crc_right(buf, 9), 0xBB3D);        /* CRC-16/ARC check value */
    assertEqual(crc_right(buf, 0), 0);
    for (i = 0; i < 16; i++) buf[i] = (unsigned char)(i * 37 + 11);
    assertEqual(crc_left(buf, 16), ref_left(buf, 16));
    assertEqual(crc_two(buf, 3), 0x19C3);
    assertEqual(crc_outer(buf, 5), 0x02B6);
    assertEqual(crc_early(buf, 16), 0xBEEF);
    assertEqual(crc_early(buf, 1), ref_left(buf, 1));
    assertEqual(crc_nox(0x8001, 3), 0x0008);
    assertEqual(crc_nox(0x1234, 0), 0x1234);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a word shifted in a counted loop");
    suite_add_test(check);
    return suite_run();
}
