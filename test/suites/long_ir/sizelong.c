/* Four-byte frame slots under --opt-code-size are read and written through
 * l_80cc_load32 / l_80cc_store32, one 6-byte call each, where the inline address
 * setup and byte walk is 11. Many long locals, so most of them live in the
 * frame, in the shapes the ellipse routines use. Expected values come from the
 * same arithmetic done in Python. The makefile links the two helpers from the
 * source tree and checks that the asm calls them.
 */
#include "test.h"

static unsigned long mix(unsigned long a, unsigned long b, int rounds)
{
    unsigned long x = a, y = b, z = a ^ b, w = a + b, v = 1;
    int i;

    for (i = 0; i < rounds; i++) {
        x += y;
        y -= z;
        z ^= x;
        w += y << 1;
        v = v * 3 + w;
        x ^= v >> 3;
    }
    return x + y + z + w + v;
}

/* The midpoint ellipse's decision variables: signed, compared and updated in a
   loop, with products of two radii. */
static unsigned long walk(int a0, int b0, int *xo, int *yo)
{
    long a = a0, b = b0;
    int x = 0, y = b0;
    long asq = a * a, tasq = asq << 1;
    long bsq = b * b, tbsq = bsq << 1;
    long d = (bsq - asq * b + asq) >> 2, dx = 0, dy = tasq * b;
    unsigned long chk = 0;

    while (dx < dy) {
        chk += (unsigned long)x * 7 + y;
        if (d > 0L) { y--; dy -= tasq; d -= dy; }
        x++; dx += tbsq; d += bsq + dx;
    }
    *xo = x; *yo = y;
    return chk;
}

static void test_mix(void)
{
    Assert(mix(1UL, 2UL, 1) == 0x7UL, "mix 1");
    Assert(mix(0x12345678UL, 0x9abcdef0UL, 5) == 0x2601cba3UL, "mix 2");
    Assert(mix(0xffffffffUL, 1UL, 3) == 0xe6UL, "mix 3");
    Assert(mix(100000UL, 65537UL, 7) == 0x054dee31UL, "mix 4");
    Assert(mix(0UL, 0UL, 4) == 0x5aUL, "mix 5");
}

static void test_walk(void)
{
    int x, y;

    Assert(walk(5, 3, &x, &y) == 52UL && x == 4 && y == 1, "walk 5,3");
    Assert(walk(30, 20, &x, &y) == 2527UL && x == 25 && y == 10, "walk 30,20");
    Assert(walk(7, 7, &x, &y) == 101UL && x == 5 && y == 4, "walk 7,7");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("four-byte frame slots under --opt-code-size");
    suite_add_test(test_mix);
    suite_add_test(test_walk);
    return suite_run();
}
