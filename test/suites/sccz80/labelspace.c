#include "test.h"
#include <stdlib.h>

/* A colon is a separate token. A space or a tab before it is still a label. */

int spaced(void)
{
    int n;

    n = 0;
    goto there ;
    n = 1;
there :
    return n;
}

int tabbed(void)
{
    int n;

    n = 0;
    goto there ;
    n = 1;
there	:
    return n;
}

void test_label_space(void)
{
    Assert(spaced() == 0, "space before the colon");
    Assert(tabbed() == 0, "tab before the colon");
}

int suite_labelspace(void)
{
    suite_setup("label colon whitespace");
    suite_add_test(test_label_space);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_labelspace();
    exit(res);
}
