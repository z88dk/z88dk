#include "test.h"

/* A label may share a name with a typedef, a function, or an enum
   constant. default: stays the switch keyword. */

typedef int L;
typedef int (*FP)(int);
typedef int ARR[2];

static int inc(int x)
{
    return x + 1;
}

int f(void)
{
    return 0;
}

enum E { A = 1 };

int use_typedef_label(void)
{
    goto L;
    return 1;
L:
    return 0;
}

int decl_and_label(void)
{
    L x;

    x = 3;
    goto Lab;
    return 1;
Lab:
    return x;
}

int nested_typedef_label(void)
{
    goto Inner;
    return 1;
    {
        typedef int Inner;
    Inner:
        return 0;
    }
}

int funcptr_typedef_label(void)
{
    FP p;

    p = inc;
    goto FP;
    return 1;
FP:
    return p(4);
}

int array_typedef_label(void)
{
    goto ARR;
    return 1;
ARR:
    {
        ARR a;

        a[0] = 2;
        a[1] = 3;
        return a[0] + a[1];
    }
}

int label_func(void)
{
    goto f;
    return 1;
f:
    return 0;
}

int label_enum(void)
{
    goto A;
    return 1;
A:
    return 0;
}

int label_end(void)
{
    goto end;
    return 1;
end:
}

int if_word_label(void)
{
    goto if;
    return 2;
if:
    return 0;
}

int switch_default(int x)
{
    int y;

    y = 0;
    switch (x) {
    default:
        y = 2;
        break;
    case 1:
        y = 1;
        break;
    }
    return y;
}

void test_labeltd(void)
{
    Assert(use_typedef_label() == 0, "typedef name is a label");
    Assert(decl_and_label() == 3, "typedef declaration is not a label");
    Assert(nested_typedef_label() == 0, "nested typedef label");
    Assert(funcptr_typedef_label() == 5, "function-pointer typedef label");
    Assert(array_typedef_label() == 5, "array typedef label");
    Assert(label_func() == 0, "label shares a function name");
    Assert(label_enum() == 0, "label shares an enum constant");
    label_end();
    Assert(1, "label at end of block runs");
    Assert(if_word_label() == 0, "if: is a goto label");
    Assert(switch_default(1) == 1, "case still matches");
    Assert(switch_default(3) == 2, "default is not a goto label");
}

int suite_labeltd(void)
{
    suite_setup("Label and typedef namespace");
    suite_add_test(test_labeltd);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_labeltd());
}
