/* A byte accumulator beside a counted inner loop: the counter lives in B, the
 * byte in C. A call sits before the loop, or after it, but never inside the
 * byte's life.
 *
 *  crc8        bitwise CRC-8 over a buffer, a call before the loop
 *  crc_xor     the same, plus a second byte accumulator
 *  across      a call between two uses of the byte (it may not live in C)
 *  after_call  a call after the loop, the byte returned
 */
#include "test.h"

static unsigned char buf[64];
static volatile int sink;

static void fill_buf(void)
{
    for (int i = 0; i < 64; i++) buf[i] = (unsigned char)(i * 37 + 11);
}

static void touch(void) { sink++; }

static int crc8(void)
{
    fill_buf();
    unsigned char crc = 0;
    for (int i = 0; i < 64; i++) {
        crc ^= buf[i];
        for (unsigned char b = 0; b < 8; b++) {
            if (crc & 0x80)
                crc = (unsigned char)((crc << 1) ^ 0x07);
            else
                crc = (unsigned char)(crc << 1);
        }
    }
    return crc;
}

static unsigned crc_xor(void)
{
    fill_buf();
    unsigned char crc = 0xff, x = 0;
    for (int i = 0; i < 64; i++) {
        crc ^= buf[i];
        x ^= (unsigned char)(buf[i] << 1);
        for (unsigned char b = 0; b < 8; b++) {
            if (crc & 0x01)
                crc = (unsigned char)((crc >> 1) ^ 0xa0);
            else
                crc = (unsigned char)(crc >> 1);
        }
    }
    return (unsigned)crc * 256u + x;
}

static int across(void)
{
    fill_buf();
    unsigned char crc = 3;
    for (int i = 0; i < 32; i++) {
        crc ^= buf[i];
        for (unsigned char b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (unsigned char)((crc << 1) ^ 0x1d) : (unsigned char)(crc << 1);
        if (i == 15) touch();
    }
    return crc;
}

static int after_call(void)
{
    unsigned char crc = 0x5a;
    for (int i = 0; i < 40; i++) {
        crc += buf[i];
        for (unsigned char b = 0; b < 3; b++)
            crc = (unsigned char)((crc << 1) | (crc >> 7));
    }
    touch();
    return crc;
}

static void check(void)
{
    assertEqual(crc8(), 30);
    assertEqual(crc_xor(), 59520u);
    assertEqual(across(), 192);
    assertEqual(after_call(), 92);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("byte accumulator beside a B counter");
    suite_add_test(check);
    return suite_run();
}
