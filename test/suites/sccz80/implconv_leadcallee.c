/* Prototype __stdc, then a definition with leading __CALLEE__.
   The declaration is used. The body is not callee.
   The call returns 34. */

static volatile int A = 3;
static volatile int B = 4;

int g(int a, int b) __stdc;

int __CALLEE__ g(int a, int b)
{
    return a * 10 + b;
}

int main(void)
{
    volatile unsigned can = 0x5a5a;
    int r;

    r = g(A, B);
    if (can != 0x5a5a)
        return 99;
    if (r != 34)
        return 1;
    return 0;
}
