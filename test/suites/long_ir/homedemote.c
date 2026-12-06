/* A register home the lowerer cannot realise is demoted to a stack slot and
 * the function lowered again. The demote hands the freed register to the next
 * candidate, which can be just as unrealisable, so it has to be able to happen
 * more than once: here the loop counter and the value copied between array
 * elements are both given BC, and neither can keep it. Fatal ("value read with
 * no live register and no stack slot") when only one retry was allowed.
 */

#include "test.h"

static unsigned char idx_byte(void)
{
    unsigned short arr3[4];
    unsigned short b = 1;
    unsigned short *r = &arr3[1];
    unsigned char out = 0;
    unsigned char i;
    arr3[0] = 0; arr3[1] = 100; arr3[2] = 256; arr3[3] = 1;
    for (i = 0; i < 2; i++) {
        unsigned short *q = &b;
        unsigned short t = *q;
        arr3[2] = arr3[1];
        out = (unsigned char)(t ^ (unsigned short)(*r - 2));
    }
    return out;
}

static void test_homedemote(void)
{
    Assert(idx_byte() == 99, "two unrealisable homes in one function");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("home demotion retries");
    suite_add_test(test_homedemote);
    return suite_run();
}
