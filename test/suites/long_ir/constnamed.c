/* N3833: a const integer object with a constant initialiser, at block scope or static at file scope, is a named
 * constant: it can size an array, label a case, give an enumerator or a bit-field width, and be named in
 * static_assert. It stays an object as well, so its address can be taken.
 */

#include "test.h"

static const int size = 4;
static int arr[size];
static const int derived = size * 2 + 1;
static const unsigned char wrapped = 300;
static const char negative = -1;
static const long wide = 100000L;
static const bool flag = 5;

enum { E_SIZE = size + 1 };
struct bits { unsigned lo : size; unsigned hi : 4; };

static_assert(size == 4, "static const int is constant");
static_assert(derived == 9, "a constant built from a constant");

int not_constant = 6;

static void test_file_scope(void)
{
    char sized[derived];

    Assert(sizeof arr == 4 * sizeof(int), "static const int sizes an array");
    Assert(sizeof sized == 9, "a constant derived from a constant sizes an array");
    Assert(E_SIZE == 5, "static const int gives an enumerator");
    Assert(wrapped == 44, "a constant takes the value its type holds");
    Assert(negative < 0, "a signed char constant keeps its sign");
    Assert(wide == 100000L, "a long constant");
    Assert(flag == 1, "a bool constant is 0 or 1");
}

static void test_case_labels(void)
{
    int hit = 0;

    switch ( 9 ) {
    case size:    hit = 1; break;
    case derived: hit = 2; break;
    }
    Assert(hit == 2, "a static const int labels a case");
}

static void test_bitfield(void)
{
    struct bits b;

    b.lo = 15;
    b.hi = 9;
    Assert(b.lo == 15 && b.hi == 9, "a static const int gives a bit-field width");
}

static void test_address(void)
{
    const int *p = &size;
    const long *q = &wide;

    Assert(*p == 4, "the address of a constant reads its value");
    Assert(p == &size, "the address of a constant is stable");
    Assert(*q == 100000L, "the address of a long constant reads its value");
}

static int use_pointer(const int *p)
{
    return *p + 1;
}

static void test_local(void)
{
    const int n = 3;
    int b[n];
    const int m = n + 2;
    static const int s = 2;
    int c[s + n];
    enum { E_LOCAL = n };

    Assert(sizeof b == 3 * sizeof(int), "a local const int sizes an array");
    Assert(sizeof c == 5 * sizeof(int), "a local static const int takes part in a constant");
    Assert(m == 5, "a local constant built from another");
    Assert(E_LOCAL == 3, "a local const int gives an enumerator");
    Assert(use_pointer(&n) == 4, "the address of a local constant");

    switch ( 5 ) {
    case m: Assert(1, "a local const int labels a case"); break;
    default: Assert(0, "a local const int labels a case"); break;
    }
}

static int runtime_value = 10;

static void test_not_constant(void)
{
    int runtime = runtime_value;

    const int r = runtime + 1;
    const int g = not_constant;
    volatile const int v = 7;

    Assert(r == runtime + 1, "a const with a run-time initialiser is read at run time");
    Assert(g == 6, "a const initialised from a variable");
    Assert(v == 7, "a volatile const stays an object");
}

static void test_shadow(void)
{
    const int n = 3;

    {
        int n = 7;

        Assert(n == 7, "an inner object shadows a constant");
        n++;
        Assert(n == 8, "the shadowing object can change");
    }
    Assert(n == 3, "the constant again after the inner scope");
}

enum colour { RED, GREEN, BLUE };

/* An enum type is marked const inside the compiler, so an enum object must not be taken for a named constant. */
static void test_enum_objects(void)
{
    enum colour loc = GREEN;
    static enum colour st = RED;
    enum colour param = BLUE;

    Assert(loc == GREEN && st == RED, "enum objects keep their initial value");
    loc = param;
    st = loc;
    Assert(loc == BLUE && st == BLUE, "an initialised enum object can be assigned");
    loc = RED;
    Assert(loc == RED, "an initialised enum local assigned a constant");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("const integer objects as named constants");
    suite_add_test(test_file_scope);
    suite_add_test(test_case_labels);
    suite_add_test(test_bitfield);
    suite_add_test(test_address);
    suite_add_test(test_local);
    suite_add_test(test_shadow);
    suite_add_test(test_enum_objects);
    suite_add_test(test_not_constant);
    return suite_run();
}
