/* A value that lives in BC only part of the function (a ranged, or "call
 * split", home) must be read back from its slot where BC may hold something
 * else. The byte-wise unsigned loop test read BC's two halves with no check.
 * Here the loop's first test is reached from the code after a call, where BC
 * was clobbered, so on a CPU that gives `x` a ranged BC home (gbz80, 8085) the
 * test compared a stale BC and the loop ran the wrong number of times.
 */

#include "test.h"

__attribute__((noinline)) static unsigned char helper(unsigned a, unsigned b)
{
    return a % b;
}

static int check(void)
{
    unsigned a, b;
    int bad = 0;

    for (a = 0; a < 600; a += 7)
        for (b = 1; b < 40; b += 3) {
            unsigned char r = helper(a, b);
            unsigned x = a, m = b;
            while (x >= m) x -= m;
            if (r != (unsigned char)x) ++bad;
        }
    return bad;
}

static void test_bcrange(void)
{
    Assert(check() == 0, "loop test after a call reads the right BC");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("ranged BC home, loop test after a call");
    suite_add_test(test_bcrange);
    return suite_run();
}
