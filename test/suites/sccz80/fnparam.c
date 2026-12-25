#include "test.h"

/* A parameter declared as a function is a pointer to that function.
   An explicit pointer parameter is unchanged. */

static int inc(int x)
{
    return x + 1;
}

static int add(int x, int y)
{
    return x + y;
}

static int id_fast(int x) __z88dk_fastcall
{
    return x + 7;
}

static int join(int x, int y) __stdc
{
    return x * 10 + y;
}

static int call_fn(int g(int))
{
    return g(2);
}

static int call_ptr(int (*g)(int))
{
    return g(2);
}

typedef int F(int);

static int call_td(F g)
{
    return g(4);
}

static int call_knr(g)
int g(int);
{
    return g(5);
}

static int declared(int g(int));

static int declared(int g(int))
{
    return g(6);
}

static int call_two(int g(int, int))
{
    return g(3, 4);
}

static int call_fast(int g(int) __z88dk_fastcall)
{
    return g(3);
}

static int call_stdc(int g(int, int) __stdc)
{
    return g(3, 4);
}

f(g)
int g(int);
{
    return g(8);
}

void test_fnparam(void)
{
    Assert(call_fn(inc) == 3, "function parameter calls through the pointer");
    Assert(call_ptr(inc) == 3, "pointer parameter is unchanged");
    Assert(call_td(inc) == 5, "typedef function parameter");
    Assert(call_knr(inc) == 6, "K&R function parameter");
    Assert(declared(inc) == 7, "declaration then definition");
    Assert(call_two(add) == 7, "two-argument function parameter");
    Assert(call_fast(id_fast) == 10, "fastcall function parameter");
    Assert(call_stdc(join) == 34, "stdc function parameter");
    Assert(f(inc) == 9, "implicit-int K&R function parameter");
}

int suite_fnparam(void)
{
    suite_setup("Function parameter adjustment");
    suite_add_test(test_fnparam);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_fnparam());
}
