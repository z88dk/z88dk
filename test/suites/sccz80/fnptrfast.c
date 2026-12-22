/* Calling a fastcall function through a pointer passes the argument in
   HL or DEHL. The function address must not travel through AF. */
typedef int (*fp)(int) __z88dk_fastcall;
typedef unsigned long (*fl)(unsigned long) __z88dk_fastcall;
typedef long long (*fll)(int) __z88dk_fastcall;

static int f(int x) __z88dk_fastcall
{
    return x;
}

static unsigned long g(unsigned long x) __z88dk_fastcall
{
    return x + 1;
}

static long long h(int x) __z88dk_fastcall
{
    return (long long)x * 10000000000LL + x;
}

int main(void)
{
    fp p = f;
    fl q = g;
    fll lp = h;
    signed char sc = -5;
    unsigned long v = 0x12345678UL;
    long long r;

    if (f(sc) != -5)
        return 1;
    if (g(v) != v + 1)
        return 2;
    if (p(sc) != -5)
        return 3;
    if (p(-5) != -5)
        return 4;
    if (q(v) != v + 1)
        return 5;
    r = lp(5);
    if (r != 50000000005LL)
        return 6;
    r = lp(-2);
    if (r != -20000000002LL)
        return 7;
    return 0;
}
