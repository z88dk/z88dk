/* __z88dk_fastcall(1) argument placement and the DE liveness it leaves.

   [fastcall1-swap] When the second argument lives in BC or is a constant,
   loading it into HL leaves DE alone, so the first goes into HL and is
   swapped into DE with `ex de,hl` -- no `push hl ... pop de` around the
   second. place() calls safe() with the row in BC; probe() calls look() with
   a constant second argument while BC is saved around the call.

   [ex-swap-dead] kadane()'s frame of arguments and locals is too big for
   pops, so on the 8085 its exit is `ex de,hl; ld hl,N; add hl,sp; ld sp,hl; ex de,hl`.
   The DE liveness walks used to read that first `ex de,hl` as a read of DE,
   which kept a `push de ... pop de` park in front of it and made DE look live
   back up into the loop.
 */
#include "test.h"

#define NI __attribute__((noinline))
#define NQ 6

static int board[NQ];
static unsigned int solutions;

NI static int safe(int col, int row) __z88dk_fastcall(1)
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

static int tab[64];

NI static int look(int key, int mask) __z88dk_fastcall(1)
{
    int lo = 0, hi = 63;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        int v = tab[mid] & mask;
        if (v == key) return mid;
        if (v < key) lo = mid + 1;
        else         hi = mid - 1;
    }
    return -1;
}

NI static unsigned int probe(void)
{
    unsigned int chk = 0, lcg = 0x51ed;
    int q;
    for (q = 0; q < 64; q++) tab[q] = q * 3;
    for (q = 0; q < 100; q++) {
        int key, idx;
        lcg = (lcg * 181u + 17u) & 0xffffu;
        key = (int)(lcg & 0xffu);
        idx = look(key, 0x7ff);
        if (idx >= 0) chk += (unsigned int)(idx + 1);
    }
    return chk;
}

NI static int kadane(const int *values, unsigned int length) __z88dk_fastcall(1)
{
    int best = 0, current = 0;
    unsigned int i;
    for (i = 0; i < length; i++) {
        current += values[i];
        if (current < 0) current = 0;
        if (current > best) best = current;
    }
    return best;
}

static const int vals[] = { -9, 2, 3, 4, -5, -5, 4, -8, 3, 2, -9, 2, 3, 4, -2, -1, 4, -8, 3, 2 };

static void test_queens(void)
{
    solutions = 0;
    place(0);
    Assert(solutions == 4, "6-queens has 4 solutions");
}

static void test_const_second(void)
{
    unsigned int want = 0, lcg = 0x51ed;
    int q;
    for (q = 0; q < 100; q++) {
        int key;
        lcg = (lcg * 181u + 17u) & 0xffffu;
        key = (int)(lcg & 0xffu);
        if (key % 3 == 0 && key / 3 < 64) want += (unsigned int)(key / 3 + 1);
    }
    Assert(probe() == want, "constant second argument");
}

static void test_kadane(void)
{
    Assert(kadane(vals, 20) == 10, "kadane, 20 values");
    Assert(kadane(vals, 4) == 9, "kadane, 4 values");
    Assert(kadane(vals, 1) == 0, "kadane, one negative value");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("fastcall(1) swap");
    suite_add_test(test_queens);
    suite_add_test(test_const_second);
    suite_add_test(test_kadane);
    return suite_run();
}
