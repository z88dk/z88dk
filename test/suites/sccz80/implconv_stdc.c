/* Implicit call, then int g(int, int) __stdc.
   The call above the definition stays on the default convention (43).
   The definition, the later named call and the __stdc pointer return 34. */

static volatile int A = 3;
static volatile int B = 4;

static int call_g(void)
{
    volatile unsigned can = 0x5a5a;
    int r;

    r = g(A, B);
    if (can != 0x5a5a)
        return 99;
    return r;
}

int g(int a, int b) __stdc
{
    return a * 10 + b;
}

static int call_p(void)
{
    volatile unsigned can = 0x5a5a;
    int (*p)(int, int) __stdc;
    int r;

    p = g;
    r = p(A, B);
    if (can != 0x5a5a)
        return 99;
    return r;
}

int main(void)
{
    if (call_g() != 43)
        return 1;
    if (g(A, B) != 34)
        return 2;
    if (call_p() != 34)
        return 3;
    return 0;
}
