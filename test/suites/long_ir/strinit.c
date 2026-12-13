/* A string that exactly fills a char array has no terminating NUL, which C allows: `char a[3] = "abc";` holds a, b and
 * c. It was emitted as "ab" and a NUL, and warned about truncation. A longer string keeps its first len characters,
 * also without a NUL, and the compiler warns.
 */
#include "test.h"

static char fit[3] = "abc";
static char fit_u8[3] = u8"xyz";
static char roomy[6] = "abc";
static char exact_nul[4] = "abc";
static char embedded[] = "a\0b";
/* more characters than elements: as in C, the first len characters and no NUL (the compiler warns) */
static char over[3] = "abcdef";

static int local_sum(void)
{
    char a[3] = "abc";
    char b[4] = "abc";
    char c[6] = "abc";

    /* a, b, c, then NUL, then the padding */
    return a[0] + a[1] + a[2] + b[3] + c[3] + c[5];
}

static void test_exact_fit(void)
{
    assertEqual(sizeof(fit), 3);
    assertEqual(fit[0], 'a');
    assertEqual(fit[1], 'b');
    assertEqual(fit[2], 'c');
    assertEqual(fit_u8[0], 'x');
    assertEqual(fit_u8[2], 'z');
    assertEqual(local_sum(), 'a' + 'b' + 'c');
}

static void test_unchanged(void)
{
    assertEqual(roomy[2], 'c');
    assertEqual(roomy[3], 0);
    assertEqual(roomy[5], 0);
    assertEqual(exact_nul[2], 'c');
    assertEqual(exact_nul[3], 0);
    assertEqual(over[0], 'a');
    assertEqual(over[1], 'b');
    assertEqual(over[2], 'c');
    assertEqual(sizeof(embedded), 4);
    assertEqual(embedded[0], 'a');
    assertEqual(embedded[1], 0);
    assertEqual(embedded[2], 'b');
    assertEqual(embedded[3], 0);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("string initialisers");
    suite_add_test(test_exact_fit);
    suite_add_test(test_unchanged);
    return suite_run();
}
