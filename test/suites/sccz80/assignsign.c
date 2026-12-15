/* Plain assignment widens with the source signedness.
   A declaration initialiser and a cast already did. */
#include "test.h"
#include <stdlib.h>

static unsigned long assign_su(int s)
{
    unsigned long u;

    u = s;
    return u;
}

static long assign_us(unsigned int u)
{
    long s;

    s = u;
    return s;
}

static long long assign_us64(unsigned int u)
{
    long long s;

    s = u;
    return s;
}

static unsigned long decl_su(int s)
{
    unsigned long u = s;

    return u;
}

static long decl_us(unsigned int u)
{
    long s = u;

    return s;
}

static long long decl_us64(unsigned int u)
{
    long long s = u;

    return s;
}

static unsigned long cast_su(int s)
{
    return (unsigned long)s;
}

static void test_widen(void)
{
    Assert(assign_su(-1) == 4294967295UL, "signed int assigns sign-extended");
    Assert(assign_us(0x8000) == 32768L, "unsigned int assigns zero-extended");
    Assert(assign_us64(0x8000) == 32768LL, "unsigned int assigns zero-extended to long long");
    Assert(decl_su(-1) == 4294967295UL, "declaration still sign-extends");
    Assert(decl_us(0x8000) == 32768L, "declaration still zero-extends");
    Assert(decl_us64(0x8000) == 32768LL, "declaration still zero-extends to long long");
    Assert(cast_su(-1) == 4294967295UL, "cast still sign-extends");
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    suite_setup("Assignment source signedness");
    suite_add_test(test_widen);
    res += suite_run();
    exit(res);
}
