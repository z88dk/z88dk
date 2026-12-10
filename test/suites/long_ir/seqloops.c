/* A loop followed by a loop nest whose body branches back to a lower-numbered
 * block. The first loop is not part of the second, so its pointer may share BC
 * with the later ones, and every value must still reach the end of its loop.
 *
 *  sieve       fill, then a sieve with an inner loop (the target shape)
 *  rle         a nest with short-circuit conditions and a run counter
 *  two_fills   two fills, then a fold over both
 *  tail_use    a value from the first loop read after the second
 */
#include "test.h"

static unsigned char flags[300];
static unsigned char inb[200];
static unsigned char outb[400];
static volatile int sink;

static int sieve(void)
{
    for (int i = 0; i < 300; i++) flags[i] = 1;
    int count = 0;
    for (int i = 2; i < 300; i++)
        if (flags[i]) {
            count++;
            for (int j = i + i; j < 300; j += i) flags[j] = 0;
        }
    return count;
}

static unsigned rle(void)
{
    unsigned i = 0, o = 0, run;
    unsigned char v;
    for (unsigned k = 0; k < 200; k++) inb[k] = (unsigned char)((k / 7) & 3);
    while (i < 200) {
        v = inb[i];
        run = 1;
        i++;
        while (i < 200 && inb[i] == v && run < 255) { run++; i++; }
        outb[o++] = (unsigned char)run;
        outb[o++] = v;
    }
    unsigned chk = 0;
    for (unsigned k = 0; k < o; k++) chk = (chk + outb[k] * (k + 1)) & 0xffffu;
    return o * 1000u + (chk % 1000u);
}

static int two_fills(void)
{
    for (int i = 0; i < 100; i++) inb[i] = (unsigned char)i;
    for (int i = 0; i < 100; i++) outb[i] = (unsigned char)(i * 2);
    int s = 0;
    for (int i = 0; i < 100; i++) s += inb[i] + outb[i];
    return s;
}

static int tail_use(void)
{
    int last = 0;
    for (int i = 0; i < 50; i++) { inb[i] = (unsigned char)(i + 1); last = i; }
    int t = 0;
    for (int i = 1; i < 50; i++)
        if (inb[i] & 1) { t++; for (int j = i; j < 50; j += 5) t += inb[j] & 3; }
    return t * 100 + last;
}

static void check(void)
{
    assertEqual(sieve(), 62);
    assertEqual(rle(), 58004u);
    assertEqual(two_fills(), 14850);
    assertEqual(tail_use(), 22449);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("sequential loops and loop nests");
    suite_add_test(check);
    return suite_run();
}
