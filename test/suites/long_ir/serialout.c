/* An immediate port store in a loop is volatile, so the inliner still
 * costs the body. That cost is measured on a clone which shares the
 * port operand with the function. Freeing the clone as a finished
 * function released the port, and the strength reduction then read it.
 * The sum is what the loop did; the port write is what kept the body.
 */
#include "test.h"

__sfr __at 0xD0 SERIAL;

void serial_kernel(unsigned char *dst, unsigned char *src, unsigned int n)
{
    unsigned int i;
    unsigned char acc;

    acc = 0;
    for (i = 0; i < n; i++) {
        SERIAL = src[i];
        acc = (unsigned char)(acc + src[i]);
    }
    dst[0] = acc;
}

static void run(void)
{
    unsigned char src[] = { 1, 2, 4, 8, 16 };
    unsigned char dst[1];

    dst[0] = 0xC7;
    serial_kernel(dst, src, 0);
    Assert(dst[0] == 0, "no byte still stores the zero sum");

    dst[0] = 0xC7;
    serial_kernel(dst, src, 5);
    Assert(dst[0] == 31, "port loop stores the sum of the bytes");
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    suite_setup("Serial port loop");
    suite_add_test(run);
    return suite_run();
}
