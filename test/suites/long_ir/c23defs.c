/* C23 <stddef.h>: unreachable() and nullptr_t; <string.h>: memset_explicit(). */
#include <stddef.h>
#include <string.h>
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

static void test_memset_explicit(void)
{
    char buf[6] = { 1, 2, 3, 4, 5, 6 };

    memset_explicit(buf + 1, 0x5a, 3);
    assertEqual(buf[0], 1);
    assertEqual(buf[1], 0x5a);
    assertEqual(buf[2], 0x5a);
    assertEqual(buf[3], 0x5a);
    assertEqual(buf[4], 5);
    assertEqual(buf[5], 6);
    memset_explicit(buf, 0, sizeof buf);
    assertEqual(buf[0] | buf[3] | buf[5], 0);
}

static void test_static_assert_expr(void)
{
    /* static_assert as an expression of type void (C2y N3715) */
    static_assert(1);
    _Static_assert(1, "ok");
    assertEqual(sizeof(static_assert(1)), 1);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("C23 stddef");
    suite_add_test(test_defs);
    suite_add_test(test_memset_explicit);
    suite_add_test(test_static_assert_expr);
    return suite_run();
}
