/* A word count stepped with `n--` in the loop test. The count rides DE, also
 * when it is a parameter, and its value after the loop must still be right.
 *
 *  fill_n      while (n--) *p++ = c      parameter count
 *  fill_local  the same through a local copy
 *  zero_count  n == 0 runs the body no times
 *  after       n read after the loop (all ones)
 *  two_counts  two counts stepped in one loop
 *  call_in     a call in the body
 */
#include "test.h"

static unsigned char buf[320];
static volatile int sink;

static void fill_n(unsigned char *p, unsigned char c, unsigned n)
{
    while (n--) *p++ = c;
}

static void fill_local(unsigned char *p, unsigned char c, unsigned n)
{
    unsigned m = n;
    while (m--) *p++ = c;
}

static unsigned after(unsigned n)
{
    unsigned s = 0;
    while (n--) s += n;
    return s + n;
}

static unsigned two_counts(unsigned a, unsigned b)
{
    unsigned s = 0;
    while (a--) { if (!b--) break; s++; }
    return s * 100 + a + b;
}

static void touch(unsigned char v) { sink = v; }

static int call_in(unsigned n)
{
    int t = 0;
    while (n--) { touch((unsigned char)n); t += sink; }
    return t;
}

static int sum(unsigned from, unsigned n)
{
    int t = 0;
    for (unsigned i = 0; i < n; i++) t += buf[from + i];
    return t;
}

static void check(void)
{
    for (int i = 0; i < 320; i++) buf[i] = 0;
    fill_n(buf + 10, 7, 300);
    assertEqual(sum(10, 300), 2100);
    assertEqual(buf[9], 0);
    assertEqual(buf[310], 0);
    fill_n(buf, 1, 0);
    assertEqual(buf[0], 0);
    fill_local(buf + 20, 3, 5);
    assertEqual(sum(20, 5), 15);
    assertEqual(buf[25], 7);
    assertEqual(after(4), 5u);
    assertEqual(after(0), 0xFFFF);
    assertEqual(two_counts(5, 3), 300u);
    assertEqual(two_counts(2, 9), 206u);
    assertEqual(call_in(5), 10);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("word counts stepped with n--");
    suite_add_test(check);
    return suite_run();
}
