/* typeof as a C99 identifier, and sizeof(typeof(...)).
   The Makefile keeps this file on sccz80. 80cc is a separate front end. */
#include "test.h"

static long l;
static int arr[3];

static void test_typeof_variable(void)
{
    int typeof;

    typeof = 1;
    Assert(typeof == 1, "a variable named typeof");
    Assert(sizeof(typeof) == sizeof(int), "sizeof a variable named typeof");
}

static void test_typeof_typedef(void)
{
    typedef int typeof;
    typeof x = 1;

    Assert(x == 1, "a typedef named typeof");
    Assert(sizeof(typeof) == sizeof(int), "sizeof a typedef named typeof");
}

static void test_sizeof_typeof(void)
{
    Assert(sizeof(typeof(long)) == sizeof(long), "sizeof typeof type");
    Assert(sizeof(typeof(l)) == sizeof(l), "sizeof typeof expression");
    Assert(sizeof(typeof(arr)) == sizeof(arr), "sizeof typeof array");
    Assert(sizeof(__typeof__(long)) == sizeof(long), "sizeof __typeof__");
    Assert(sizeof(typeof(int)) == sizeof(int), "sizeof typeof int");
}

static void test_generic_ident(void)
{
    int _Generic;

    _Generic = 1;
    Assert(_Generic == 1, "_Generic is an identifier without a parenthesis");
    Assert(sizeof(_Generic) == sizeof(int), "sizeof a variable named _Generic");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("typeof identifier");
    suite_add_test(test_typeof_variable);
    suite_add_test(test_typeof_typedef);
    suite_add_test(test_sizeof_typeof);
    suite_add_test(test_generic_ident);
    return suite_run();
}
