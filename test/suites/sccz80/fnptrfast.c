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

typedef int (*f0)(void) __z88dk_fastcall;
typedef long long (*fll0)(void) __z88dk_fastcall;
typedef int (*fnorm)(void);

static int z0(void) __z88dk_fastcall
{
    return 7;
}

static long long h0(void) __z88dk_fastcall
{
    return -50000000005LL;
}

static int plain(void)
{
    return 4;
}

static f0 gp;
static fll0 glp;

static int via_param(f0 p)
{
    return p();
}

static long long via_param_ll(fll0 p)
{
    return p();
}

static int global_only(void)
{
    return gp();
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
    {
        fll0 zp = h0;
        int n = 3;
        f0 ip = z0;

        r = zp();
        if (r != -50000000005LL)
            return 8;
        if (ip() + ip() != 14)
            return 9;
        if (ip() + n != 10)
            return 10;
    }
    gp = z0;
    glp = h0;
    if (global_only() != 7)
        return 11;
    if (via_param(z0) != 7)
        return 12;
    if (glp() != -50000000005LL)
        return 13;
    if (via_param_ll(h0) != -50000000005LL)
        return 14;
    {
        fnorm np = plain;

        if (np() != 4)
            return 15;
    }
    return 0;
}
