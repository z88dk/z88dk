/* The value of an assignment to a bit-field, and of ++, -- and op= on one, is that of the field afterwards, or
   before for a postfix step. The address is evaluated once. The same for a bool, which holds 0 or 1. */
#include "test.h"

struct s { unsigned a:3; signed b:4; unsigned c:9; _Bool d:1; unsigned w:16; signed e:10; signed f:6; };
static struct s v, spare, *p = &v, *q;
static int calls, one = 1, two = 2;
static struct s *at(void) { calls++; return &v; }

static _Bool flag, flags[2];
static _Bool *flag_at(void) { calls++; return flags; }

static void start(void)
{
    v.a = 7; v.b = 7; v.c = 511; v.d = 0; v.w = 32766; v.e = 511; v.f = -32;
    calls = 0;
}

static int same(int a, int b, int c, int d, int e, int f, unsigned w, int n)
{
    return v.a == a && v.b == b && v.c == c && v.d == d && v.e == e && v.f == f && v.w == w && calls == n;
}

#define CHECK(E, value, a, b, c, d, e, f, w, n) \
    r = (E); Assert(r == value, #E ": value"); Assert(same(a, b, c, d, e, f, w, n), #E);

/* The checks follow one another: each starts from the fields that the one before left. */
static void test_1(void)
{
    int r;

    start();
    CHECK(v.a++, 7, 0, 7, 511, 0, 511, -32, 32766, 0)
    CHECK(v.a++, 0, 1, 7, 511, 0, 511, -32, 32766, 0)
    CHECK(v.a--, 1, 0, 7, 511, 0, 511, -32, 32766, 0)
    CHECK(v.a--, 0, 7, 7, 511, 0, 511, -32, 32766, 0)
    CHECK(++v.a, 0, 0, 7, 511, 0, 511, -32, 32766, 0)
    CHECK(--v.a, 7, 7, 7, 511, 0, 511, -32, 32766, 0)
    CHECK(v.b++, 7, 7, -8, 511, 0, 511, -32, 32766, 0)
    CHECK(v.b++, -8, 7, -7, 511, 0, 511, -32, 32766, 0)
    CHECK(v.b--, -7, 7, -8, 511, 0, 511, -32, 32766, 0)
    CHECK(--v.b, 7, 7, 7, 511, 0, 511, -32, 32766, 0)
    CHECK(++v.b, -8, 7, -8, 511, 0, 511, -32, 32766, 0)
    CHECK(v.c++, 511, 7, -8, 0, 0, 511, -32, 32766, 0)
    CHECK(v.c--, 0, 7, -8, 511, 0, 511, -32, 32766, 0)
}

static void test_2(void)
{
    int r;

    CHECK(--v.c, 510, 7, -8, 510, 0, 511, -32, 32766, 0)
    CHECK(++v.c, 511, 7, -8, 511, 0, 511, -32, 32766, 0)
    CHECK(v.d++, 0, 7, -8, 511, 1, 511, -32, 32766, 0)
    CHECK(v.d--, 1, 7, -8, 511, 0, 511, -32, 32766, 0)
    CHECK(v.d--, 0, 7, -8, 511, 1, 511, -32, 32766, 0)
    CHECK(--v.d, 0, 7, -8, 511, 0, 511, -32, 32766, 0)
    CHECK(++v.d, 1, 7, -8, 511, 1, 511, -32, 32766, 0)
    CHECK(v.w++, 32766, 7, -8, 511, 1, 511, -32, 32767, 0)
    CHECK(v.w--, 32767, 7, -8, 511, 1, 511, -32, 32766, 0)
    CHECK(--v.w, 32765, 7, -8, 511, 1, 511, -32, 32765, 0)
    CHECK(v.e++, 511, 7, -8, 511, 1, -512, -32, 32765, 0)
    CHECK(v.e--, -512, 7, -8, 511, 1, 511, -32, 32765, 0)
    CHECK(++v.e, -512, 7, -8, 511, 1, -512, -32, 32765, 0)
}

static void test_3(void)
{
    int r;

    CHECK(--v.e, 511, 7, -8, 511, 1, 511, -32, 32765, 0)
    CHECK(v.f--, -32, 7, -8, 511, 1, 511, 31, 32765, 0)
    CHECK(v.f++, 31, 7, -8, 511, 1, 511, -32, 32765, 0)
    CHECK(--v.f, 31, 7, -8, 511, 1, 511, 31, 32765, 0)
    CHECK(++v.f, -32, 7, -8, 511, 1, 511, -32, 32765, 0)
    CHECK(v.a += 9, 0, 0, -8, 511, 1, 511, -32, 32765, 0)
    CHECK(v.b -= 12, -4, 0, -4, 511, 1, 511, -32, 32765, 0)
    CHECK(v.c *= 3, 509, 0, -4, 509, 1, 511, -32, 32765, 0)
    CHECK(v.d ^= 1, 0, 0, -4, 509, 0, 511, -32, 32765, 0)
    CHECK(v.e <<= 1, -2, 0, -4, 509, 0, -2, -32, 32765, 0)
    CHECK(v.f |= 5, -27, 0, -4, 509, 0, -2, -27, 32765, 0)
    CHECK(v.a = 9, 1, 1, -4, 509, 0, -2, -27, 32765, 0)
    CHECK(v.b = 9, -7, 1, -7, 509, 0, -2, -27, 32765, 0)
}

static void test_4(void)
{
    int r;

    CHECK(v.c = 1000, 488, 1, -7, 488, 0, -2, -27, 32765, 0)
    CHECK(v.d = 4, 1, 1, -7, 488, 1, -2, -27, 32765, 0)
    CHECK(v.e = 600, -424, 1, -7, 488, 1, -424, -27, 32765, 0)
    CHECK(v.f = 33, -31, 1, -7, 488, 1, -424, -31, 32765, 0)
    CHECK(v.w = 1000, 1000, 1, -7, 488, 1, -424, -31, 1000, 0)
    CHECK(v.w = 32000, 32000, 1, -7, 488, 1, -424, -31, 32000, 0)
    CHECK(v.a = v.b = 13, 5, 5, -3, 488, 1, -424, -31, 32000, 0)
    CHECK(v.b = v.a = 13, 5, 5, 5, 488, 1, -424, -31, 32000, 0)
    CHECK(v.c = v.f = two + 40, 490, 5, 5, 490, 1, -424, -22, 32000, 0)
    CHECK(v.d = v.a = 8, 0, 0, 5, 490, 0, -424, -22, 32000, 0)
    CHECK(p->a++, 0, 1, 5, 490, 0, -424, -22, 32000, 0)
    CHECK(p->b--, 5, 1, 4, 490, 0, -424, -22, 32000, 0)
    CHECK(--p->e, -425, 1, 4, 490, 0, -425, -22, 32000, 0)
}

static void test_5(void)
{
    int r;

    CHECK(p->f = two, 2, 1, 4, 490, 0, -425, 2, 32000, 0)
    CHECK((at()->a++), 1, 2, 4, 490, 0, -425, 2, 32000, 1)
    CHECK(at()->b--, 4, 2, 3, 490, 0, -425, 2, 32000, 2)
    CHECK(--at()->c, 489, 2, 3, 489, 0, -425, 2, 32000, 3)
    CHECK(at()->d++, 0, 2, 3, 489, 1, -425, 2, 32000, 4)
    CHECK(at()->f += 40, -22, 2, 3, 489, 1, -425, -22, 32000, 5)
    CHECK(at()->e = 900, -124, 2, 3, 489, 1, -124, -22, 32000, 6)
    CHECK(at()->a = at()->b = 7, 7, 7, 7, 489, 1, -124, -22, 32000, 8)
    CHECK((one ? p : &spare)->a++, 7, 0, 7, 489, 1, -124, -22, 32000, 8)
    CHECK((one--, p)->b += 3, -6, 0, -6, 489, 1, -124, -22, 32000, 8)
    CHECK((one++, p)->f--, -22, 0, -6, 489, 1, -124, -23, 32000, 8)
    CHECK((q = p)->c++, 489, 0, -6, 490, 1, -124, -23, 32000, 8)
}

static void test_local(void)
{
    struct s l;
    int r;

    l.a = 6; l.b = -8; l.f = 31;
    r = l.a++; Assert(r == 6 && l.a == 7, "l.a++");
    r = l.b--; Assert(r == -8 && l.b == 7, "l.b--");
    r = ++l.f; Assert(r == -32 && l.f == -32, "++l.f");
    r = l.f--; Assert(r == -32 && l.f == 31, "l.f--");
    r = 0;
    while (l.a--) r++;
    Assert(r == 7 && l.a == 7, "while (l.a--)");
    if (l.a++ != 7) r = 0;
    Assert(r == 7 && l.a == 0, "if (l.a++)");
}

static void test_bool(void)
{
    _Bool l = 0;
    int r;

    r = flag++; Assert(r == 0 && flag == 1, "flag++");
    r = flag++; Assert(r == 1 && flag == 1, "flag++ of 1");
    r = flag--; Assert(r == 1 && flag == 0, "flag--");
    r = flag--; Assert(r == 0 && flag == 1, "flag-- of 0");
    r = --flag; Assert(r == 0 && flag == 0, "--flag");
    r = l++; Assert(r == 0 && l == 1, "l++");
    r = l--; Assert(r == 1 && l == 0, "l--");
    calls = 0;
    r = (*flag_at())++; Assert(r == 0 && flags[0] == 1 && calls == 1, "(*f())++");
    r = ++*flag_at(); Assert(r == 1 && flags[0] == 1 && calls == 2, "++*f()");
    r = (*flag_at() += 5); Assert(r == 1 && flags[0] == 1 && calls == 3, "*f() += 5");
    r = flags[calls++ & 1]--; Assert(r == 0 && flags[0] == 1 && flags[1] == 1 && calls == 4, "flags[n++]--");
}

int suite_bitvalue(void)
{
    suite_setup("The value of a bit-field assignment");
    suite_add_test(test_1);
    suite_add_test(test_2);
    suite_add_test(test_3);
    suite_add_test(test_4);
    suite_add_test(test_5);
    suite_add_test(test_local);
    suite_add_test(test_bool);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_bitvalue();
    exit(res);
}
