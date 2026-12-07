/* [fastcall1-backout] Two-argument auto-fastcall (IR_AUTO_FASTCALL1) is taken
   back when the callee keeps both arguments in frame slots anyway: the body is
   rendered both ways and the stack form kept, and the callers that follow
   push their arguments as normal.

   safe() reads both arguments from its frame throughout its loop, so it is
   backed out. shr() uses both where they arrive and keeps the registers.
   rgcd() calls itself, so its own calls fix the convention and it keeps it.
   Every result must be right whichever way each function went.
 */
#include "test.h"

#define NI __attribute__((noinline))
#define NQ 6

static int board[NQ];
static unsigned int solutions;

NI static int safe(int col, int row)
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

NI static void place(int col)
{
    int row;
    if (col == NQ) { solutions++; return; }
    for (row = 0; row < NQ; row++)
        if (safe(col, row)) {
            board[col] = row;
            place(col + 1);
        }
}

NI static unsigned int shr(unsigned int v, int n)
{
    return v >> n;
}

NI static unsigned int rgcd(unsigned int a, unsigned int b)
{
    return b ? rgcd(b, a % b) : a;
}

static void test_queens(void)
{
    solutions = 0;
    place(0);
    Assert(solutions == 4, "6-queens has 4 solutions");
}

static void test_kept(void)
{
    volatile unsigned int v = 0xb3c5u;
    unsigned int t = 0;
    int n;
    for (n = 0; n < 16; n++) t += shr(v, n);
    Assert(t == 0xb3c5u + 0x59e2u + 0x2cf1u + 0x1678u + 0x0b3cu + 0x059eu
                + 0x02cfu + 0x0167u + 0x00b3u + 0x0059u + 0x002cu + 0x0016u
                + 0x000bu + 0x0005u + 0x0002u + 0x0001u, "shift sum");
}

static void test_recursive(void)
{
    Assert(rgcd(1071u, 462u) == 21u, "gcd 1071 462");
    Assert(rgcd(65535u, 4369u) == 4369u, "gcd 65535 4369");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("fastcall(1) back-out");
    suite_add_test(test_queens);
    suite_add_test(test_kept);
    suite_add_test(test_recursive);
    return suite_run();
}
