/* continue in a do-while goes to the condition test, not past it. */
#include "test.h"
#include <stdlib.h>

static int skip_one(void)
{
    int i = 0;
    int n = 0;

    do {
        i++;
        if (i == 2)
            continue;
        n++;
    } while (i < 5);
    return n;
}

static int last_pass_continue(void)
{
    int i = 0;

    do {
        i++;
        if (i == 3)
            continue;
    } while (i < 3);
    return i;
}

static int false_condition_continue(void)
{
    int n = 0;

    do {
        n++;
        continue;
    } while (0);
    return n;
}

static int nested(void)
{
    int i, j, n = 0;

    i = 0;
    do {
        i++;
        j = 0;
        do {
            j++;
            if (j == 2)
                continue;
            n++;
        } while (j < 3);
        if (i == 1)
            continue;
        n += 10;
    } while (i < 2);
    return n;
}

void test_docontinue(void)
{
    assertEqual(skip_one(), 4);
    assertEqual(last_pass_continue(), 3);
    assertEqual(false_condition_continue(), 1);
    assertEqual(nested(), 14);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("do-while continue");
    suite_add_test(test_docontinue);
    exit(suite_run());
}
