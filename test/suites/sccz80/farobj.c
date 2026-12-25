/* A specifier word that names an object is that object in parentheses.
   `(far) x` stays a cast only when no such object is in scope: that
   lock lives in implicit.c, which does not declare these names. */
#include "test.h"

static int id(int x)
{
    return x;
}

static int add10(int x)
{
    return x + 10;
}

static int plus(int far, int near)
{
    return (far) + near;
}

static int minus(int far, int near)
{
    return (far) - near;
}

static int times(int far, int near)
{
    return (far) * near;
}

static int alone(int far, int near)
{
    int x;

    (void)near;
    x = (far);
    return x;
}

static int wrapped(int far, int near)
{
    (void)near;
    return ((far));
}

static int sub_plus(int *far, int near)
{
    return (far[0]) + near;
}

static int sub_alone(int *far, int near)
{
    (void)near;
    return (far[1]);
}

static int call_fp(int (*far)(int), int near)
{
    return (far)(near);
}

static int ptr_sub(int *far, int near)
{
    return (far)[1] + near;
}

static int sized_long(long far, int near)
{
    (void)near;
    return sizeof(far) * 10 + sizeof((far));
}

static int sized_char(char far)
{
    return sizeof(far);
}

/* A statement that starts with far is still a declaration: far implies
   int. The array's size is the object. An element is written through
   parentheses, which are an expression. */
static int sized_arr(void)
{
    int far[3];

    (far)[0] = 4;
    return sizeof(far) * 10 + (far[0]);
}

static int sized_deref(long *far)
{
    return sizeof(*far);
}

/* No parentheses. The name is the object, not the type word. */
static int sized_long_word(long far, int near)
{
    (void)near;
    return sizeof far;
}

static int sized_char_word(char far)
{
    return sizeof far;
}

static int sized_deref_word(long *far)
{
    return sizeof *far;
}

static int sized_arr_word(void)
{
    int far[3];

    return sizeof far;
}

struct FarBig {
    long a[4];
};

static int sized_struct(struct FarBig far)
{
    return sizeof(far);
}

static int generic_long(long far)
{
    return _Generic(far, long: 1, int: 2, default: 0) * 10
        + _Generic((far), long: 1, int: 2, default: 0);
}

static int typeof_long(long far)
{
    typeof(far) x;

    x = 7;
    return sizeof(x) * 10 + x;
}

static int call_arg(int far, int near)
{
    return id((far) + near);
}

static int init_local(int far, int near)
{
    int a = (far);
    int b = (far) + near;

    return a * 10 + b;
}

typedef int FarT;

static int typedef_cast(int far, int near)
{
    FarT a = (FarT)(far);

    (void)near;
    return a;
}

static int spec_auto(void)
{
    long auto = 4;

    return sizeof(auto) * 10 + (auto + 1);
}

static int spec_banked(void)
{
    int __banked = 4;

    return (__banked + 1);
}

static int spec_register(void)
{
    int register = 3;

    return (register) + 1;
}

static void test_paren_values(void)
{
    int buf[2];
    struct FarBig big;

    buf[0] = 4;
    buf[1] = 5;
    big.a[0] = 1;
    Assert(plus(4, 2) == 6, "(far) + near");
    Assert(minus(4, 2) == 2, "(far) - near");
    Assert(times(4, 2) == 8, "(far) * near");
    Assert(alone(4, 2) == 4, "(far)");
    Assert(wrapped(4, 2) == 4, "((far))");
    Assert(sub_plus(buf, 2) == 6, "(far[0]) + near");
    Assert(sub_alone(buf, 2) == 5, "(far[1])");
    Assert(call_fp(add10, 2) == 12, "(far)(near)");
    Assert(ptr_sub(buf, 2) == 7, "(far)[1] + near");
    Assert(sized_long(4, 2) == 44, "sizeof(far) and sizeof((far))");
    Assert(sized_char(4) == 1, "sizeof char far");
    Assert(sized_arr() == 64, "sizeof array far");
    Assert(sized_deref(&big.a[0]) == 4, "sizeof *far");
    Assert(sized_struct(big) == 16, "sizeof struct far");
    Assert(generic_long(4) == 11, "_Generic of long far");
    Assert(typeof_long(4) == 47, "typeof of long far");
    Assert(call_arg(4, 2) == 6, "call argument (far) + near");
    Assert(init_local(4, 2) == 46, "local (far) initialisers");
    Assert(typedef_cast(4, 2) == 4, "(T)(far)");
    Assert(spec_auto() == 45, "(auto) object");
    Assert(spec_banked() == 5, "(__banked) object");
    Assert(spec_register() == 4, "(register) object");
    Assert(sized_long_word(4, 2) == 4, "sizeof far is the long");
    Assert(sized_char_word(4) == 1, "sizeof far is the char");
    {
        long v = 1;

        Assert(sized_deref_word(&v) == 4, "sizeof *far");
    }
    Assert(sized_arr_word() == 6, "sizeof far is the array");
}

static void test_static_enum(void)
{
    enum { far = 4, near = 2 };
    static int alone = (far);
    static int sum = (far) + near;

    Assert(alone == 4, "static (far) is the enumerator");
    Assert(sum == 6, "static (far) + near");
}

int suite_farobj(void)
{
    suite_setup("Specifier word objects");
    suite_add_test(test_paren_values);
    suite_add_test(test_static_enum);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_farobj();
    exit(res);
}
