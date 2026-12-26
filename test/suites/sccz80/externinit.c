/* A file-scope extern with an initialiser is a definition. */
#include "test.h"
#include <stdlib.h>

extern int x = 1;

static int file_extern_init(void)
{
    return x == 1 ? 0 : 1;
}

static void test_file_extern_init(void)
{
    assertEqual(file_extern_init(), 0);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("file-scope extern initialiser");
    suite_add_test(test_file_extern_init);
    exit(suite_run());
}
