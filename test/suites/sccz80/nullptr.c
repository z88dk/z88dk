/* C23 nullptr (N3042). Same model as 80cc: a null void pointer.
   sccz80 has no _Generic and no typeof, so this association is a separate gap:
   _Generic(nullptr, typeof(nullptr): 1, default: 0) */
#include "test.h"
#include <stddef.h>
#include <stdlib.h>

static char *g_null = nullptr;
static void (*g_fp)(void) = nullptr;
static struct { char *p; int n; } g_s = { nullptr, 3 };
static nullptr_t none = nullptr;
static char *xs[2] = { nullptr, nullptr };

static int is_null(nullptr_t n)
{
    return n == nullptr && n == 0;
}

static int take_ptr(char *p)
{
    return p == nullptr;
}

static char *give(void)
{
    return nullptr;
}

static int if_null(char *p)
{
    if (nullptr)
        return 9;
    if (p)
        return 1;
    if (!p)
        return 2;
    return 0;
}

void test_nullptr(void)
{
    char *p = nullptr;
    void (*fp)(void) = nullptr;
    int *ip = nullptr;
    nullptr_t local = nullptr;
    int spins = 0;

    assertEqual(g_null == nullptr, 1);
    assertEqual(g_null == 0, 1);
    assertEqual(g_fp == nullptr, 1);
    assertEqual(g_s.p == nullptr, 1);
    assertEqual(g_s.n, 3);
    assertEqual(xs[0] == nullptr, 1);
    assertEqual(xs[1] == 0, 1);
    assertEqual(none == nullptr, 1);
    assertEqual(is_null(nullptr), 1);
    assertEqual(is_null(none), 1);
    assertEqual(is_null(local), 1);
    assertEqual(p == nullptr, 1);
    assertEqual(p == 0, 1);
    assertEqual(!p, 1);
    assertEqual(!nullptr, 1);
    assertEqual(fp == nullptr, 1);
    assertEqual(ip == 0, 1);
    assertEqual(p == give(), 1);
    assertEqual(take_ptr(nullptr), 1);
    assertEqual(take_ptr(g_null), 1);
    assertEqual(if_null(nullptr), 2);
    assertEqual((int)sizeof(nullptr), (int)sizeof(void *));
    assertEqual((int)sizeof(nullptr_t), (int)sizeof(void *));
    while (nullptr)
        spins++;
    assertEqual(spins, 0);
    p = "x";
    assertEqual(p == nullptr, 0);
    assertEqual(!p, 0);
    assertEqual(if_null(p), 1);
    local = 0;
    assertEqual(local == nullptr, 1);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("C23 nullptr");
    suite_add_test(test_nullptr);
    exit(suite_run());
}
