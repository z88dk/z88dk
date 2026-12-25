#include "test.h"
#include <stdlib.h>

/* A declaration-specifier with no type word is int. f(); declares a
   function. A bare name in a block stays an expression. 80cc still
   rejects the omitted type, so this file is not on that leg.
   A bare extern is not a definition; ex is defined on the next line. */

static x;
extern ex;
int ex;
static y;
const z = 4;
volatile vol = 5;
static const sc = 8;

decl2();
declkr();
int declb();
fv(void);

int fv(void)
{
    return 3;
}

fvdef(void)
{
    return 6;
}

impl()
{
    return 7;
}

int knr(a, b)
int a;
int b;
{
    return a * b;
}

int knrc(a)
char a;
{
    return a;
}

int knrh()
{
    return 9;
}

kradd(a, b)
int a;
int b;
{
    return a + b;
}

static krst(a)
int a;
{
    return a + 1;
}

int bf(void)
{
    return 4;
}

int decl2(void)
{
    return 3;
}

declkr()
{
    return 3;
}

declb()
{
    return 3;
}

void test_implicit(void)
{
    register r = 2;
    auto a = 3;
    int v;
    extern bf();

    v = 1;
    v;
    Assert(x == 0 && y == 0 && ex == 0, "static and defined extern int are zero");
    Assert(z == 4 && vol == 5 && sc == 8, "qualified omitted types keep their value");
    Assert(r == 2 && a == 3 && v == 1, "register, auto, and a bare statement");
    Assert(decl2() == 3 && declkr() == 3 && declb() == 3, "f(); then a definition");
    Assert(impl() == 7, "f(){ } is a definition");
    Assert(knr(3, 4) == 12 && knrc(65) == 65 && knrh() == 9, "typed K&R definitions");
    Assert(kradd(2, 3) == 5 && krst(4) == 5, "implicit-int K&R");
    Assert(bf() == 4, "block-scope extern f();");
    Assert(fv() == 3 && fvdef() == 6, "f(void) is an empty parameter list");
    {
        int n = 4;
        far char *p = (far char *)0;

        /* No object uses these specifier words. Each cast is far int,
           const int, __banked int, or auto int. */
        Assert((far) n == 4 && (const) n == 4, "implicit far and const casts");
        Assert((__banked) n == 4 && (auto) n == 4, "implicit banked and auto casts");
        Assert((far int) n == 4 && sizeof(far int) == 2, "explicit far int");
        Assert(sizeof(far int *) == 3 && p == 0, "far pointer cast");
        /* No parentheses. These are types: nothing named far is in scope. */
        Assert(sizeof int == 2 && sizeof long == 4, "sizeof int and long");
        Assert(sizeof char == 1 && sizeof unsigned == 2, "sizeof char and unsigned");
        Assert(sizeof far int == 2 && sizeof far char == 1, "sizeof far int and far char");
        Assert(sizeof far int * == 3, "sizeof far int *");
        Assert(sizeof typeof(long) == 4, "sizeof typeof(long)");
        Assert(sizeof far == 2 && sizeof(far) == 2, "sizeof far with no object");
    }
}

int suite_implicit(void)
{
    suite_setup("Implicit int");
    suite_add_test(test_implicit);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_implicit();
    exit(res);
}
