/* Prototype g(int, int) __stdc, then an unqualified definition.
   Both calls return 34. The definition writes no convention keyword. */

static volatile int A = 3;
static volatile int B = 4;

int g(int a, int b) __stdc;

static int via(void)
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

int g(int a, int b)
{
    return a * 10 + b;
}

int main(void)
{
    if (g(A, B) != 34)
        return 1;
    if (via() != 34)
        return 2;
    return 0;
}
