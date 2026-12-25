/* typeof and __typeof__: a type name or an unevaluated expression. */
#include "test.h"

struct S { int a; };

static const int cg = 5;
static int arr[4];
static int fn(void) { return 3; }
static struct S gs;

static void test_typeof(void)
{
    int n = 0;
    int *ip = &n;
    char c = 'a';
    typeof(int) ti = 4;
    typeof(n + 1) tn = 8;
    typeof(ip) ip2;
    typeof(gs) s2;
    typeof(c == c) cmp = 1;
    const typeof(int) *cp;
    __typeof__(n) alias = 6;

    ip2 = ip;
    s2.a = 9;
    cp = &cg;

    Assert(ti == 4 && tn == 8 && alias == 6, "typeof of a type and of an expression");
    Assert(ip2 == ip, "typeof keeps a pointer");
    Assert(s2.a == 9, "typeof keeps a struct");
    Assert(cmp == 1 && _Generic(typeof(c == c), int: 1, char: 2, default: 0) == 1, "typeof of a comparison is int");
    Assert(_Generic(typeof(cg), const int: 1, int: 2, default: 0) == 1, "typeof keeps const");
    Assert(_Generic(const typeof(int), const int: 1, int: 2, default: 0) == 1, "const before typeof stays");
    Assert(_Generic(typeof(arr), int[4]: 1, int *: 2, default: 0) == 1, "typeof keeps an array");
    Assert(_Generic(typeof(fn), int (*)(void): 1, default: 0) == 0, "typeof does not decay a function");
    Assert(_Generic(typeof(&fn), int (*)(void): 1, default: 0) == 1, "typeof of a function pointer");
    Assert(n == 0, "before the unevaluated operand");
    {
        typeof(n++) unused;

        (void)unused;
    }
    Assert(n == 0, "typeof operand is not evaluated");
    Assert(_Generic(typeof(nullptr), void *: 1, int: 2, default: 0) == 1, "typeof of nullptr is void *");
    {
        long far = 4;
        int near_ = 2;
        typeof(far
            + near_) split = 7;

        Assert(sizeof(split) == sizeof(long) && split == 7, "typeof sum split after the name");
    }
    (void)cp;
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("typeof");
    suite_add_test(test_typeof);
    return suite_run();
}
