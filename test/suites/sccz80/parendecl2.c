/* A parenthesised name is a declarator; a parenthesised typedef is a type. */
#include "test.h"
#include <stdlib.h>

typedef int T;

static int one(T);
static int one(T x)
{
    return x + 1;
}

static int (*fp)(int) = one;
static int (arr)[2] = { 3, 4 };
static int (*(pa))[2] = &arr;
int (g_i) = 7;

void test_parendecl2(void)
{
    assertEqual(one(1), 2);
    assertEqual(fp(2), 3);
    assertEqual(arr[1], 4);
    assertEqual((*pa)[0], 3);
    assertEqual(g_i, 7);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("parenthesised declarators");
    suite_add_test(test_parendecl2);
    exit(suite_run());
}
