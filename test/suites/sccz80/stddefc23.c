/* C23 <stddef.h>: unreachable() and nullptr_t, for the compilers that have them (80cc, and sdcc with -std=c23). */
#include "test.h"
#include <stddef.h>
#include <stdlib.h>

#if defined(__80CC) || (defined(__SDCC) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L)
#define HAVE_C23_STDDEF 1
#endif

#ifdef HAVE_C23_STDDEF
static int classify(int x)
{
    switch (x) {
    case 0: return 10;
    case 1: return 20;
    default: unreachable();
    }
    return -1;
}

static nullptr_t none = nullptr;

static int is_null(nullptr_t n)
{
    return n == nullptr;
}
#endif

void test_stddef(void)
{
#ifdef HAVE_C23_STDDEF
    assertEqual(classify(0), 10);
    assertEqual(classify(1), 20);
    assertEqual(none == nullptr, 1);
    assertEqual(is_null(nullptr), 1);
    assertEqual((int)sizeof(nullptr_t), (int)sizeof(void *));
#else
    assertEqual(1, 1);
#endif
}

int main(int argc, char *argv[])
{
    suite_setup("C23 stddef");
    suite_add_test(test_stddef);
    exit(suite_run());
}
