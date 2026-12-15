/* A counted inner loop whose counter lives in E (`dec e; jp nz`) while the
 * loop body keeps DE clean: the CRC-16 bit step on a word in BC. Where the
 * body is not DE-clean (word compares staged through DE, a helper call, a
 * helper call) the counter stays in its slot. Every shape is checked
 * against a reference done a different way, and the loops are re-entered many
 * times so the counter is re-initialised each trip.
 */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned char buf[40];

NI static unsigned int crc16_e(const unsigned char *p, unsigned int len)
{
    unsigned int crc = 0;
    unsigned char i;
    while (len--) {
        crc ^= (unsigned int)*p++ << 8;
        for (i = 0; i < 8; i++) {
            if (crc & 0x8000)
                crc = (unsigned int)(crc << 1) ^ 0x1021;
            else
                crc <<= 1;
        }
    }
    return crc;
}

NI static unsigned int crc16_ref(const unsigned char *p, unsigned int len)
{
    unsigned int crc = 0, old;
    unsigned int k, bit;
    for (k = 0; k < len; k++) {
        unsigned char hi = (unsigned char)(crc >> 8), lo = (unsigned char)crc;
        hi = (unsigned char)(hi ^ p[k]);
        crc = (unsigned int)(hi * 256u + lo);
        for (bit = 0; bit < 8; bit++) {
            old = crc; crc = crc + crc;
            if (old & 0x8000u) crc = crc ^ 0x1021u;
        }
    }
    return crc;
}

/* a counted loop with a word compare against a variable in the body: staged
   through DE, so the region cannot hold E */
NI static unsigned int clamp_loop(unsigned int x, unsigned int lim, unsigned char n)
{
    unsigned char i;
    for (i = 0; i < n; i++) {
        x = x + x + 3;
        if (x > lim) x -= lim;
    }
    return x;
}

NI static unsigned int clamp_ref(unsigned int x, unsigned int lim, unsigned char n)
{
    unsigned long t = x;
    unsigned int k;
    for (k = 0; k < n; k++) {
        t = (t + t + 3UL) & 0xFFFFUL;
        if (t > lim) t -= lim;
    }
    return (unsigned int)t;
}

static void test_crc_in_e(void)
{
    unsigned int i, n;
    static const unsigned char v[] = "123456789";
    Assert(crc16_e(v, 9) == 0x31C3, "CRC-16/XMODEM of 123456789");
    for (i = 0; i < sizeof buf; i++) buf[i] = (unsigned char)(i * 29u + 3u);
    for (n = 0; n <= sizeof buf; n += 4)
        Assert(crc16_e(buf, n) == crc16_ref(buf, n), "crc against the halves reference");
}

static void test_not_de_clean(void)
{
    unsigned int x;
    for (x = 1; x < 300; x += 37) {
        Assert(clamp_loop(x, 1000u, 6) == clamp_ref(x, 1000u, 6), "word compare in the body");
        Assert(clamp_loop(x, 40000u, 11) == clamp_ref(x, 40000u, 11), "longer run");
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a countdown counter held in E");
    suite_add_test(test_crc_in_e);
    suite_add_test(test_not_de_clean);
    return suite_run();
}
