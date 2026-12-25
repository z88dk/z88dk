/* Implicit call, then int g(int, int) __z88dk_callee.
   The later named call returns 34 and the epilogue pops the arguments.
   The call above the definition is the warned mismatch. */

static volatile int A = 3;
static volatile int B = 4;

static int early(void)
{
    volatile unsigned can = 0x5a5a;
    int r;

    r = g(A, B);
    if (can != 0x5a5a)
        return 99;
    return r;
}

int g(int a, int b) __z88dk_callee
{
    return a * 10 + b;
}

static int later(void)
{
    volatile unsigned can = 0x5a5a;
    int r;

    r = g(A, B);
    if (can != 0x5a5a)
        return 99;
    return r;
}

int main(void)
{
    if (later() != 34)
        return 1;
    return 0;
}
