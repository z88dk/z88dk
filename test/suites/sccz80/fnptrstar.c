/* A call through (*pp) loads the function pointer. A star of a
   function pointer is the function already loaded. main returns 0
   when every shape matches. */
#include <stdarg.h>

typedef int (*FP)(int);
typedef int (*FP0)(void);
typedef int (*FP2)(int, int);
typedef int (*FPfast)(int) __z88dk_fastcall;
typedef int (*FPsdcc)(int) __z88dk_sdccdecl;
typedef int (*FP2small)(int, int) __smallc;
typedef int (*FPcallee)(int, int) __z88dk_callee;
typedef int (*FPvar)(int, ...);

static int tag, arg0, arg1;

static int inc(int x)
{
    tag = 1;
    arg0 = x;
    return x + 1;
}

static int twice(int x)
{
    tag = 2;
    arg0 = x;
    return x * 2;
}

static int answer(void)
{
    tag = 3;
    return 42;
}

static int join(int x, int y)
{
    tag = 4;
    arg0 = x;
    arg1 = y;
    return x * 10 + y;
}

static int id_fast(int x) __z88dk_fastcall
{
    tag = 5;
    arg0 = x;
    return x + 7;
}

static int id_sdcc(int x) __z88dk_sdccdecl
{
    tag = 6;
    arg0 = x;
    return x + 8;
}

static int id_small(int x, int y) __smallc
{
    tag = 7;
    arg0 = x;
    arg1 = y;
    return x * 10 + y;
}

static int id_callee(int x, int y) __z88dk_callee
{
    tag = 9;
    arg0 = x;
    arg1 = y;
    return x + y;
}

static int nested_add(int x)
{
    tag = 10;
    arg0 = x;
    return x + 3;
}

static int vsum(int n, ...)
{
    va_list ap;
    int x;

    /* The named word and the extra word do not stay in source order.
       The call still has to match a direct call of this function. */
    va_start(ap, n);
    x = va_arg(ap, int);
    va_end(ap);
    tag = 12;
    arg0 = n;
    arg1 = x;
    return n * 10 + x;
}

static FP g1 = inc;
static FP table[2] = { inc, twice };
static FP0 g0 = answer;
static FP2 g2 = join;
static FP *gpp = &g1;
static FPfast gfast = id_fast;
static FPsdcc gsdcc = id_sdcc;
static FP2small gsmall = id_small;
static FPcallee gcallee = id_callee;
static FPvar gvar = vsum;
static struct holder { FP *m; } held = { &table[1] };

static void reset(void)
{
    tag = 0;
    arg0 = 0;
    arg1 = 0;
}

static int saw(int ret, int expect, int etag, int e0, int check0, int e1, int check1)
{
    if (ret != expect)
        return 1;
    if (tag != etag)
        return 2;
    if (check0 && arg0 != e0)
        return 3;
    if (check1 && arg1 != e1)
        return 4;
    return 0;
}

static int param_call(FP *pp)
{
    return (*pp)(4);
}

int main(void)
{
    FP local;
    FP copy;
    FP *pp;
    FP **ppp;
    FP loc[2];
    FP *p;
    FP0 *p0;
    FP2small *p2;
    FPfast *pf;
    FPsdcc *ps;
    FPcallee *pc;
    FPvar *pv;
    struct holder h;
    int r;
    int x;
    int bad;

    local = twice;
    reset();
    if ((bad = saw(local(5), 10, 2, 5, 1, 0, 0)) != 0)
        return 10 + bad;

    reset();
    if ((bad = saw((*local)(5), 10, 2, 5, 1, 0, 0)) != 0)
        return 20 + bad;

    reset();
    if ((bad = saw((***local)(5), 10, 2, 5, 1, 0, 0)) != 0)
        return 30 + bad;

    reset();
    copy = *local;
    if (copy != local)
        return 4;
    if ((bad = saw(copy(5), 10, 2, 5, 1, 0, 0)) != 0)
        return 40 + bad;

    pp = &g1;
    reset();
    if ((bad = saw((*pp)(4), 5, 1, 4, 1, 0, 0)) != 0)
        return 50 + bad;

    reset();
    if ((bad = saw(((*pp))(4), 5, 1, 4, 1, 0, 0)) != 0)
        return 60 + bad;

    reset();
    if ((bad = saw((**pp)(4), 5, 1, 4, 1, 0, 0)) != 0)
        return 70 + bad;

    ppp = &pp;
    reset();
    if ((bad = saw((***ppp)(4), 5, 1, 4, 1, 0, 0)) != 0)
        return 80 + bad;

    reset();
    if ((bad = saw((*gpp)(4), 5, 1, 4, 1, 0, 0)) != 0)
        return 90 + bad;

    reset();
    if ((bad = saw((*held.m)(6), 12, 2, 6, 1, 0, 0)) != 0)
        return 100 + bad;

    h.m = &local;
    reset();
    if ((bad = saw((*h.m)(5), 10, 2, 5, 1, 0, 0)) != 0)
        return 110 + bad;

    loc[0] = inc;
    loc[1] = twice;
    p = &loc[0];
    reset();
    if ((bad = saw((*p)(4), 5, 1, 4, 1, 0, 0)) != 0)
        return 120 + bad;

    reset();
    if ((bad = saw(param_call(&g1), 5, 1, 4, 1, 0, 0)) != 0)
        return 130 + bad;

    p0 = &g0;
    reset();
    r = (*p0)();
    if ((bad = saw(r, 42, 3, 0, 0, 0, 0)) != 0)
        return 140 + bad;

    p2 = &gsmall;
    reset();
    r = (*p2)(3, 4);
    if ((bad = saw(r, 34, 7, 3, 1, 4, 1)) != 0)
        return 150 + bad;

    reset();
    r = (*pp)(4);
    if ((bad = saw(r, 5, 1, 4, 1, 0, 0)) != 0)
        return 160 + bad;

    reset();
    r = (*pp)(nested_add(4));
    if ((bad = saw(r, 8, 1, 7, 1, 0, 0)) != 0)
        return 170 + bad;

    pf = &gfast;
    reset();
    if ((bad = saw((*pf)(4), 11, 5, 4, 1, 0, 0)) != 0)
        return 180 + bad;

    ps = &gsdcc;
    reset();
    if ((bad = saw((*ps)(4), 12, 6, 4, 1, 0, 0)) != 0)
        return 190 + bad;

    pc = &gcallee;
    reset();
    r = (*pc)(3, 4);
    if ((bad = saw(r, 7, 9, 3, 1, 4, 1)) != 0)
        return 200 + bad;

    reset();
    if ((bad = saw(pp[0](4), 5, 1, 4, 1, 0, 0)) != 0)
        return 210 + bad;

    x = 1;
    reset();
    if ((bad = saw(table[x](4), 8, 2, 4, 1, 0, 0)) != 0)
        return 220 + bad;

    reset();
    {
        FP from_pp = g1;

        copy = *pp;
        if (copy != from_pp)
            return 23;
    }
    if ((bad = saw(copy(4), 5, 1, 4, 1, 0, 0)) != 0)
        return 230 + bad;

    pv = &gvar;
    x = 4;
    reset();
    r = vsum(1, x);
    if (tag != 12)
        return 24;
    reset();
    if ((*pv)(1, x) != r)
        return 25;
    if (tag != 12)
        return 26;

    return 0;
}
