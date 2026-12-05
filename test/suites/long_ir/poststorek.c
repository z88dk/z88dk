/* A post-stepping store of a constant (`*d-- = 10; *d-- = 11;`) steps its
 * pointer too. The constant is folded into the store as an immediate, and the
 * immediate form of the store did not step the pointer, so every store after
 * the first went to the same byte.
 */
#include "test.h"

static unsigned char line[8];
static int words[4];

static void check(void)
{
    int i;

    for (i = 0; i < 8; ++i) line[i] = 0;
    {
        unsigned char v = 10;
        unsigned char *d = line + 7;
        *d-- = v;
        *d-- = v + 1;
        *d-- = v + 2;
    }
    assertEqual(line[7], 10);
    assertEqual(line[6], 11);
    assertEqual(line[5], 12);
    assertEqual(line[4], 0);

    for (i = 0; i < 8; ++i) line[i] = 0;
    {
        unsigned char *d = line;
        *d++ = 5;
        *d++ = 6;
        *d++ = 7;
    }
    assertEqual(line[0], 5);
    assertEqual(line[1], 6);
    assertEqual(line[2], 7);
    assertEqual(line[3], 0);

    for (i = 0; i < 4; ++i) words[i] = 0;
    {
        int *w = words;
        *w++ = 1000;
        *w++ = 2000;
    }
    assertEqual(words[0], 1000);
    assertEqual(words[1], 2000);
    assertEqual(words[2], 0);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("post-stepping stores of a constant");
    suite_add_test(check);
    return suite_run();
}
