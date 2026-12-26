/* `while (n--)` on a word that lives in its frame slot (it survives a call in the loop): the step
 * and the zero test are one sequence that tests the low byte and touches the high byte only on a
 * borrow. The exit edge does not leave n at 0xFFFF, so a loop whose n is read afterwards must not
 * use it.
 *
 *  slot_loop    plain count, n dead after the loop
 *  body_reads   n read inside the body, after the step
 *  live_after   n read after the loop: C leaves it at 0xFFFF
 *  two_loops    the same word counted down twice
 */
#include "test.h"

#define NI __attribute__((noinline))

static volatile unsigned sink;

NI static void touch(void) { sink++; }

NI static unsigned slot_loop(unsigned n)
{
    unsigned c = 0;
    while (n--) { touch(); c++; }
    return c;
}

NI static unsigned body_reads(unsigned n)
{
    unsigned acc = 0;
    while (n--) { touch(); acc += n; }
    return acc;
}

NI static unsigned live_after(unsigned n)
{
    unsigned c = 0;
    while (n--) { touch(); c++; }
    return c + n;
}

NI static unsigned two_loops(unsigned n)
{
    unsigned c = 0;
    while (n--) { touch(); c++; }
    n = c + 300;
    while (n--) { touch(); c += 2; }
    return c;
}

static void check(void)
{
    assertEqual(slot_loop(0), 0);
    assertEqual(slot_loop(1), 1);
    assertEqual(slot_loop(2), 2);
    assertEqual(slot_loop(255), 255);
    assertEqual(slot_loop(256), 256);
    assertEqual(slot_loop(257), 257);
    assertEqual(slot_loop(513), 513);
    assertEqual(body_reads(0), 0);
    assertEqual(body_reads(1), 0);
    assertEqual(body_reads(5), 10);
    assertEqual(body_reads(257), 32896);
    assertEqual(live_after(0), 65535);
    assertEqual(live_after(3), 2);
    assertEqual(live_after(256), 255);
    assertEqual(two_loops(0), 600);
    assertEqual(two_loops(2), 606);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("word countdown in a frame slot");
    suite_add_test(check);
    return suite_run();
}
