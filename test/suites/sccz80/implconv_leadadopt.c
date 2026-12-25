/* Implicit call, then a leading __FASTCALL__ prototype, then a
   plain definition. The prototype changes the convention.
   The early call is 44. The later call is 34. */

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

int __FASTCALL__ g(int a, int b);

int g(int a, int b)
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
