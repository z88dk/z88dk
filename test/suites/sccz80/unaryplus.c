#include "test.h"

/* C90 unary +. The operator promotes and does not change the value.
   A failing compile, a negation, or a char that stays 8 bits trips these. */

enum { PLUS_ENUM = +1 };

void test_unary_plus(void)
{
    char sc;
    unsigned char uc;
    int x;
    int *p;
    int n;

    Assert(+5 == 5, "+5");
    Assert(+(1 + 2) == 3, "+(1+2)");
    Assert(+(+5) == 5, "double unary plus");
    x = +5;
    Assert(x == 5, "int x = +5");

    uc = 255;
    Assert(+uc == 255, "unsigned char promotes to 255");
    sc = -1;
    Assert(+sc == -1, "signed char promotes to -1");
    Assert(sizeof(+sc) == sizeof(int), "sizeof(+char) is int");
    Assert(sizeof(+uc) == sizeof(int), "sizeof(+uchar) is int");
    Assert(sizeof(+1.0) == sizeof(1.0), "float unary plus keeps the float width");

    p = &x;
    Assert(+p == p, "pointer unary plus keeps the address");

    Assert(PLUS_ENUM == 1, "enum +1");
    n = 1;
    switch (n) {
    case +1:
        break;
    default:
        Assert(0, "case +1");
        break;
    }
}

int suite_unaryplus(void)
{
    suite_setup("Unary plus");
    suite_add_test(test_unary_plus);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_unaryplus());
}
