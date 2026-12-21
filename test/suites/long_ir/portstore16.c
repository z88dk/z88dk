/* Byte stores to a banked __sfr port from every kind of byte source: the byte itself, a sign-extended
   char, a computed byte, and the low and high byte of a word. The port write needs only A, so the
   widened word it used to build in HL is gone; portstore_io.ok runs the binary under a Lua I/O hook
   and compares the bytes that reached the port with portstore.want. portstore_asm.ok checks the
   loop's compare reads HL, as hl-pin does once the port write no longer looks like an HL write. */
#include "test.h"

__sfr __banked __at 0x12D1 SERIAL;

void kernel(unsigned char *src, unsigned int n)
{
    unsigned int i;

    for (i = 0; i < n; i++)
        SERIAL = src[i];
}

static void widen(signed char *s, unsigned int n)
{
    unsigned int i;

    for (i = 0; i < n; i++)
        SERIAL = s[i];
}

static void expr(unsigned char *src, unsigned int n)
{
    unsigned int i;

    for (i = 0; i < n; i++)
        SERIAL = (unsigned char)(src[i] * 3 + 1);
}

static void lowbyte(unsigned int *w, unsigned int n)
{
    unsigned int i;

    for (i = 0; i < n; i++)
        SERIAL = (unsigned char)w[i];
}

static void highbyte(unsigned int *w, unsigned int n)
{
    unsigned int i;

    for (i = 0; i < n; i++)
        SERIAL = (unsigned char)(w[i] >> 8);
}

static unsigned char src[6] = { 1, 2, 3, 0xFE, 0x80, 7 };
static signed char ss[4];
static unsigned int ww[3] = { 0x1234, 0xABCD, 0x00FF };

static void test_portstore(void)
{
    ss[0] = -1; ss[1] = 2; ss[2] = (signed char)0x80; ss[3] = 127;
    kernel(src, 6);
    widen(ss, 4);
    expr(src, 6);
    lowbyte(ww, 3);
    highbyte(ww, 3);
    kernel(src, 0);
    Assert(1, "ports written");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Byte stores to a banked __sfr port");
    suite_add_test(test_portstore);
    return suite_run();
}
