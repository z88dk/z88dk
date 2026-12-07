/* One-argument functions that take their argument in HL.
 *  - A static function with one parameter, every reference to it a call after
 *    its definition, becomes __z88dk_fastcall (auto-fastcall).
 *  - The fastcall entry places the argument in whatever home it was given:
 *    an index register (a read-only parameter, `col` in place()), a BC home
 *    with a frame slot it reloads from after a call (read_after(), in sp and in
 *    fp mode), a byte, a long.
 * Each result is checked against the same computation through volatiles, and
 * the explicit __z88dk_fastcall copies check the entry fixes without
 * auto-fastcall.
 */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned int g_seq;
static int board[8];
static unsigned int solutions;

static unsigned int step(unsigned int x)
{
    g_seq = (unsigned int)(g_seq + x);
    return (unsigned int)(x * 3u + 1u);
}

/* The argument has to survive a call that clobbers BC. */
static unsigned int read_after(unsigned int a)
{
    unsigned int r = step(a);
    step(a + 1u);
    return (unsigned int)(r + 7u + a);
}

unsigned int xstep(unsigned int x) __z88dk_fastcall
{
    g_seq = (unsigned int)(g_seq + x);
    return (unsigned int)(x * 3u + 1u);
}

unsigned int xread_after(unsigned int a) __z88dk_fastcall
{
    unsigned int r = xstep(a);
    xstep(a + 1u);
    return (unsigned int)(r + 7u + a);
}

/* Read-only recursive argument: a candidate for an index-register home. */
static int safe(int col, int row)
{
    int i, d;
    for (i = 0; i < col; i++) {
        int ri = board[i];
        if (ri == row) return 0;
        d = ri - row;
        if (d < 0) d = -d;
        if (d == col - i) return 0;
    }
    return 1;
}

static void place(int col)
{
    int row;
    if (col == 6) { solutions++; return; }
    for (row = 0; row < 6; row++)
        if (safe(col, row)) {
            board[col] = row;
            place(col + 1);
        }
}

/* A seed carried through a loop that also stores to memory. */
static unsigned int bins[16];
static unsigned int pass(unsigned int seed)
{
    int i;
    for (i = 0; i < 40; i++) {
        seed = (unsigned int)(seed * 25173u + 13849u);
        bins[(seed >> 3) & 15]++;
    }
    return seed;
}

NI static unsigned int pass_ref(unsigned int s)
{
    volatile unsigned int seed = s;
    volatile int i;
    for (i = 0; i < 40; i++) {
        seed = (unsigned int)(seed * 25173u + 13849u);
        bins[(seed >> 3) & 15]++;
    }
    return seed;
}

static unsigned char up(unsigned char c) { return (unsigned char)(c >= 'a' && c <= 'z' ? c - 32 : c); }
static long twice(long v) { return v + v + 1; }

static void test_calls(void)
{
    volatile unsigned int a = 5, b = 10;
    g_seq = 0;
    Assert(read_after(a) == 28u, "read_after 5");
    Assert(read_after(b) == 48u, "read_after 10");
    Assert(g_seq == 5u + 6u + 10u + 11u, "every step ran");
    g_seq = 0;
    Assert(xread_after(a) == 28u, "xread_after 5");
    Assert(xread_after(b) == 48u, "xread_after 10");
    Assert(g_seq == 5u + 6u + 10u + 11u, "every xstep ran");
}

static void test_queens(void)
{
    solutions = 0;
    place(0);
    Assert(solutions == 4u, "6 queens");
}

static void test_pass(void)
{
    unsigned int s1, s2, i;
    for (i = 0; i < 16; i++) bins[i] = 0;
    s1 = pass(0x777u);
    for (i = 0; i < 16; i++) bins[i] = 0;
    s2 = pass_ref(0x777u);
    Assert(s1 == s2, "pass");
}

static void test_widths(void)
{
    volatile unsigned char c = 'q', d = '7';
    volatile long v = 0x12345678L;
    Assert(up(c) == 'Q', "byte");
    Assert(up(d) == '7', "byte unchanged");
    Assert(twice(v) == 0x2468ACF1L, "long");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("one-argument functions in HL");
    suite_add_test(test_calls);
    suite_add_test(test_queens);
    suite_add_test(test_pass);
    suite_add_test(test_widths);
    return suite_run();
}
