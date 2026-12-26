/* 32 parentheses, under the operand-stack cap. */
#include "test.h"
#include <stdlib.h>

static int thirty_two_parens(void)
{
    return ((((((((((((((((((((((((((((((((1)))))))))))))))))))))))))))))))) == 1 ? 0 : 1;
}

static void test_thirty_two_parens(void)
{
    assertEqual(thirty_two_parens(), 0);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("32 parentheses");
    suite_add_test(test_thirty_two_parens);
    exit(suite_run());
}
