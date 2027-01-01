/* A block left from its middle: `c && w > K` tests c, loads w and tests w, and
 * both tests jump to the same place. What a register holds at the end of the
 * block need not hold at the first jump.
 *
 *  - word_*   a global word loaded for the second test, read after the join
 *  - loop_*   a byte kept in E whose store to the stack came after the first
 *             jump (the counter of a loop whose condition does not change)
 *  - two_*    one exit with the byte in E and one without, same target
 */
#include "test.h"

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned int u16;

u16 w, x, *pw = &x;
int s;
s8 sc, *psc = &sc;
u8 b;

u16 word_and(u8 c) { return c && w > 255 ? 255 : w; }
u16 word_lt(u8 c) { return c && w < 200 ? 200 : w; }
u16 word_or(u8 c) { return c || w <= 255 ? w : 255; }
int word_signed(u8 c) { return c && s > 99 ? 99 : s; }
u16 word_if(u8 c) { if (c && w > 255) return 255; return w; }
u16 word_three(u8 c, u8 d) { return c && d && w > 255 ? 1 : w; }
/* the same word on both ways in: still right when it is not loaded again */
u16 word_both(u8 c) { return w > 10 && c ? 1 : w; }
u8 byte_and(u8 c) { return c && b > 99 ? 99 : b; }
u16 arg_and(u8 c, u16 v) { return c && v > 255 ? 255 : v; }

u16 loop_or(u8 c, u8 d)
{
    u16 r = 0;
    u8 n;

    for (n = 0; n < 3; n++) {
        if ((c || d) || w >= 300)
            r += 255;
        else
            r ^= w;
        if (n == 1)
            x++;
    }
    return r;
}

u16 loop_word(u8 c)
{
    u16 l = w, r = 0;
    u8 n;

    for (n = 0; n < 3; n++) {
        if (c || l >= 255)
            r = r + l + 1;
        else
            r ^= l;
        if (n == 1)
            x++;
    }
    return r;
}

s8 loop_byte(u8 c)
{
    s8 l = sc, r = 0;
    u8 n;

    for (n = 0; n < 3; n++) {
        if ((c || l == 99) && l < 5)
            r = r + *psc + 1;
        else
            r ^= *psc;
        if (n == 1)
            b++;
    }
    return r;
}

u16 two_ways(u8 d)
{
    u8 n, i = 3, y = w;
    u16 r = 0;

    n = 4;
    while (n-- && (!d && i++ < 2))
        r++;
    r ^= (++y != 3 || y != 128) ? *pw : i;
    return r + n * 3 + y + i;
}

void test_words(void)
{
    w = s = 300;
    b = 120;
    assertEqual(word_and(0), 300);
    assertEqual(word_and(1), 255);
    assertEqual(word_lt(0), 300);
    assertEqual(word_lt(1), 300);
    assertEqual(word_or(0), 255);
    assertEqual(word_or(1), 300);
    assertEqual(word_signed(0), 300);
    assertEqual(word_signed(1), 99);
    assertEqual(word_if(0), 300);
    assertEqual(word_if(1), 255);
    assertEqual(word_three(0, 1), 300);
    assertEqual(word_three(1, 0), 300);
    assertEqual(word_three(1, 1), 1);
    assertEqual(word_both(0), 300);
    assertEqual(word_both(1), 1);
    assertEqual(byte_and(0), 120);
    assertEqual(byte_and(1), 99);
    assertEqual(arg_and(0, 300), 300);
    assertEqual(arg_and(1, 300), 255);
    w = 7;
    assertEqual(word_lt(0), 7);
    assertEqual(word_lt(1), 200);
    assertEqual(word_both(1), 7);
}

void test_loops(void)
{
    x = 0;
    w = 5;
    assertEqual(loop_or(1, 0), 765);
    assertEqual(loop_or(0, 1), 765);
    assertEqual(loop_or(0, 0), 5);
    assertEqual(x, 3);
    w = 300;
    assertEqual(loop_or(0, 0), 765);
    assertEqual(x, 4);

    x = 0;
    w = 100;
    assertEqual(loop_word(1), 303);
    assertEqual(loop_word(0), 100);
    w = 255;
    assertEqual(loop_word(0), 768);
    assertEqual(x, 3);

    b = 0;
    sc = 2;
    assertEqual(loop_byte(1), 9);
    assertEqual(loop_byte(0), 2);
    sc = 9;
    assertEqual(loop_byte(1), 9);
    assertEqual(b, 3);
}

void test_two_ways(void)
{
    w = 0;
    x = 0;
    assertEqual(two_ways(0), 14);
    assertEqual(two_ways(1), 13);
    w = 300;
    x = 1;
    assertEqual(two_ways(0), 59);
    assertEqual(two_ways(1), 58);
}

int main(int argc, char *argv[])
{
    suite_setup("80cc exits from the middle of a block");
    suite_add_test(test_words);
    suite_add_test(test_loops);
    suite_add_test(test_two_ways);
    return suite_run();
}
