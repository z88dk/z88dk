#include "test.h"
#include <stdlib.h>

/* An earlier parameter is in scope for a later parameter's array bound.
   sizeof of that parameter is an integer constant expression. The name
   does not remain visible after the declarator. */

char same;

int declared(int n, char buf[sizeof n]);

static int bytes(int n, char buf[sizeof n])
{
    return n + (int)sizeof buf;
}

static int pointed(int n, char (*buf)[sizeof n])
{
    return n + (int)sizeof *buf;
}

static int wide(long n, char (*buf)[sizeof n])
{
    return (int)sizeof *buf;
}

static int both(char c, long n, char (*buf)[sizeof c + sizeof n])
{
    return (int)sizeof *buf;
}

int declared(int n, char buf[sizeof n])
{
    return n + (int)sizeof buf;
}

static int shadow(int n)
{
    int inner(int n, char (*buf)[sizeof n]);

    return n;
}

static int hides_global(int same, char (*buf)[sizeof same])
{
    return (int)sizeof *buf;
}

static int kr(n, buf)
int n;
char buf[sizeof n];
{
    return n + (int)sizeof buf;
}

static int nested(long n, int (*g)(int m, char (*buf)[sizeof m]))
{
    return (int)sizeof n + g(0, 0);
}

static int inner_bound(int m, char (*buf)[sizeof m])
{
    return (int)sizeof *buf;
}

void test_param_scope(void)
{
    Assert(bytes(5, 0) == 7, "array parameter decays and n is in scope");
    Assert(pointed(5, 0) == 7, "bound is sizeof n");
    Assert(wide(1, 0) == 4, "bound is sizeof the long parameter");
    Assert(both(1, 1, 0) == 5, "bound sees every earlier parameter");
    Assert(declared(3, 0) == 5, "prototype and definition agree");
    Assert(shadow(11) == 11, "a nested prototype does not hide the parameter");
    Assert(hides_global(0, 0) == 2, "the parameter hides a global of the same name");
    Assert(kr(4, 0) == 6, "K&R declaration list sees the earlier parameter");
    Assert(nested(1, inner_bound) == 6, "a nested parameter list sees its own parameter");
}

int suite_paramsize(void)
{
    suite_setup("Parameter scope");
    suite_add_test(test_param_scope);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_paramsize();
    exit(res);
}
