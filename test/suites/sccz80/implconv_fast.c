/* Implicit call, then int g(int, int) __z88dk_fastcall on the
   default convention, so the two-argument fastcall strip does not fire.
   The call above the definition is 44. The later named call is 34. */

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

int g(int a, int b) __z88dk_fastcall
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
    if (early() != 44)
        return 1;
    if (later() != 34)
        return 2;
    return 0;
}
