/* A word accumulator summed over a small byte-range counter. The counter
 * stays in [0,255], so it is a byte in a word register and the test is a byte
 * compare. Shapes that must keep a full word counter or a signed test:
 *
 *  ksum          t += i, i in 1..200           the target shape
 *  ksum_after    i read after the loop (201)
 *  past_byte     bound 300: i leaves the byte range
 *  index_use     i also indexes an array
 *  call_in       a call in the body
 *  two_carried   a second word carried round the loop
 *  neg_bound     counter starts below zero
 *  wide_step     step 100: 200 + 100 passes 255
 */
#include "test.h"

static volatile int sink;
static unsigned char tab[256];

static int ksum(void)
{
    int t = 0;
    for (int i = 1; i <= 200; i++) t += i;
    return t;
}

static int ksum_after(void)
{
    int t = 0, i;
    for (i = 1; i <= 200; i++) t += i;
    return t + i;
}

static int past_byte(void)
{
    int t = 0;
    for (int i = 1; i <= 300; i++) t += i;
    return t;
}

static int index_use(void)
{
    int t = 0;
    for (int i = 0; i < 200; i++) { tab[i] = (unsigned char)i; t += i; }
    return t + tab[199];
}

static int bump(int v) { sink = v; return v & 3; }

static int call_in(void)
{
    int t = 0;
    for (int i = 1; i <= 100; i++) t += i + bump(i);
    return t;
}

static int two_carried(void)
{
    int t = 0, u = 1;
    for (int i = 1; i <= 100; i++) { t += i; u += t; }
    return t + (u & 0x7fff);
}

static int neg_bound(void)
{
    int t = 0;
    for (int i = -5; i <= 20; i++) t += i;
    return t;
}

static int wide_step(void)
{
    int t = 0;
    for (int i = 0; i <= 250; i += 100) t += i;
    return t;
}

static void check(void)
{
    assertEqual(ksum(), 20100);
    assertEqual(ksum_after(), 20100 + 201);
    assertEqual(past_byte(), 45150 - 65536);
    assertEqual(index_use(), 19900 + 199);
    assertEqual(call_in(), 5050 + 150);
    assertEqual(two_carried(), 5050 + 7861);
    assertEqual(neg_bound(), 195);
    assertEqual(wide_step(), 300);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("byte-range counter sums");
    suite_add_test(check);
    return suite_run();
}
