/* Implicit call, then prototype __stdc, then an unqualified definition.
   The call before the prototype is 43. The call after it is 34. */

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

int g(int a, int b) __stdc;

int g(int a, int b)
{
    return a * 10 + b;
}

static int later(void)
{
    volatile unsigned can = 0x5a5a;
    int (*p)(int, int) __stdc;
    int r;

    r = g(A, B);
    if (r != 34 || can != 0x5a5a)
        return 99;
    p = g;
    r = p(A, B);
    if (can != 0x5a5a)
        return 99;
    return r;
}

int main(void)
{
    if (early() != 43)
        return 1;
    if (later() != 34)
        return 2;
    return 0;
}
