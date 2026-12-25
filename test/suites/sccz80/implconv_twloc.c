/* Implicit call, then a __stdc definition, then a __smallc prototype.
   The prototype warning cites line 14, not the implicit call.
   The early call is 43. The later call is 34. */

static volatile int A = 3;
static volatile int B = 4;

static int early(void)
{
    return g(A, B);
}

int g(int a, int b) __stdc
{
    return a * 10 + b;
}

int g(int a, int b) __smallc;

int main(void)
{
    volatile unsigned can = 0x5a5a;

    if (early() != 43 || can != 0x5a5a)
        return 1;
    if (g(A, B) != 34 || can != 0x5a5a)
        return 2;
    return 0;
}
