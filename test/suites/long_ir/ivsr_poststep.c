/* A walking pointer replaces an indexed access when the loop test reads the
 * counter AFTER its step (do-while). The test then sees i+1, so rewriting it to
 * `p < p_end` before the pointer step ran the loop once too often. Every array
 * carries a poison element just past the bound so an extra pass changes the sum.
 *
 *  dw_bytes     do { s += a[i]; i++; } while (i < 100)
 *  dw_words     same over int elements (scale 2)
 *  dw_var       the bound is a parameter
 *  brk_after    for (;;) { s += a[i]; i++; if (!(i < 100)) break; }
 *  for_header   the usual header test: pointer compare still applies
 */
#include "test.h"

static unsigned char a[128];
static int w[64];

static int dw_bytes(void)
{
    int i = 0, s = 0;
    do { s += a[i]; i++; } while (i < 100);
    return s;
}

static int dw_words(void)
{
    int i = 0, s = 0;
    do { s += w[i]; i++; } while (i < 50);
    return s;
}

static int dw_var(int n)
{
    int i = 0, s = 0;
    do { s += a[i]; i++; } while (i < n);
    return s;
}

static int brk_after(void)
{
    int i = 0, s = 0;
    for (;;) {
        s += a[i];
        i++;
        if (!(i < 100)) break;
    }
    return s;
}

static int for_header(void)
{
    int s = 0;
    for (int i = 0; i < 100; i++) s += a[i];
    return s;
}

static void check(void)
{
    for (int k = 0; k < 128; k++) a[k] = (unsigned char)(k < 100 ? k + 1 : 0x7f);
    for (int k = 0; k < 64; k++) w[k] = k < 50 ? k * 3 : 1000;
    assertEqual(dw_bytes(), 5050);
    assertEqual(dw_words(), 3675);
    assertEqual(dw_var(100), 5050);
    assertEqual(dw_var(1), 1);
    assertEqual(brk_after(), 5050);
    assertEqual(for_header(), 5050);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("ivsr compare after the step");
    suite_add_test(check);
    return suite_run();
}
