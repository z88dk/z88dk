#include "test.h"
#include <stdlib.h>

/* identifier : statement is one statement. The label is not the whole body. */

int if_label(int x)
{
    if (x)
        lab:
            return 1;
    return 0;
}

int for_label(void)
{
    int i;
    int n;

    n = 0;
    for (i = 0; i < 3; i++)
        lab:
            n++;
    return n;
}

int else_label(int x, int y)
{
    int n;

    n = 0;
    if (x)
        lab:
            if (y)
                n = 1;
            else
                n = 2;
    return n;
}

int do_label(void)
{
    int n;

    n = 0;
    do
        lab:
            n++;
    while (n < 3);
    return n;
}

int while_label(void)
{
    int n;

    n = 0;
    while (0)
        lab:
            n++;
    return n;
}

int stacked(int x)
{
    if (!x)
        a:
        b:
            return 3;
    return 4;
}

int after_decl(void)
{
    lab:
    int x;

    x = 4;
    return x;
}

void end_label(void)
{
done:
}

int fwd(int x)
{
    if (x)
        goto lab;
    return 1;
lab:
    return 2;
}

int same_a(void)
{
lab:
    return 1;
}

int same_b(void)
{
lab:
    return 1;
}

void test_label_statement(void)
{
    Assert(if_label(0) == 0, "if label, false");
    Assert(if_label(1) == 1, "if label, true");
    Assert(for_label() == 3, "for body is the labelled increment");
    Assert(else_label(0, 0) == 0, "else stays inside the outer if");
    Assert(else_label(1, 0) == 2, "inner else");
    Assert(else_label(1, 1) == 1, "inner then");
    Assert(do_label() == 3, "do body is the labelled increment");
    Assert(while_label() == 0, "while (0) does not run the labelled body");
    Assert(stacked(0) == 3, "stacked labels");
    Assert(stacked(1) == 4, "stacked labels skipped");
    Assert(after_decl() == 4, "declaration after a label");
    end_label();
    Assert(fwd(0) == 1, "forward goto, not taken");
    Assert(fwd(1) == 2, "forward goto, taken");
    Assert(same_a() == 1 && same_b() == 1, "one label name in each function");
}

int suite_labelstmt(void)
{
    suite_setup("labelled statement");
    suite_add_test(test_label_statement);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_labelstmt();
    exit(res);
}
