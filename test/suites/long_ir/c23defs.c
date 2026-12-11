/* C23 <stddef.h>: unreachable() and nullptr_t. */
#include <stddef.h>
#include "test.h"

static int classify(int x)
{
    switch (x) {
    case 0: return 10;
    case 1: return 20;
    default: unreachable();
    }
}

static nullptr_t none = nullptr;

static int is_null(nullptr_t n)
{
    return n == nullptr && n == 0;
}

static void test_defs(void)
{
    assertEqual(classify(0), 10);
    assertEqual(classify(1), 20);
    assertEqual(none == nullptr, 1);
    assertEqual(is_null(nullptr), 1);
    assertEqual(is_null(none), 1);
    assertEqual(sizeof(nullptr_t), sizeof(void *));
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("C23 stddef");
    suite_add_test(test_defs);
    return suite_run();
}
