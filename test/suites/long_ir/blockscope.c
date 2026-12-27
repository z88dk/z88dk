/* Names declared in a block.
     - `extern` in a block names the file's object, even where a local of an outer
       block has the same name. The local was used
     - an enumerator hides outer names until its block ends. It changed or kept the
       outer value
     - an enum tag declared again in a block is a new type
     - two blocks can each have an initialised array of one name. Both initialisers
       had the same label */
#include "test.h"

int v = 7, w = 8;
int arr[3] = { 5, 6, 7 };
enum { A = 1, Z = 9 };
enum E { P = 3 };
typedef int T;
int eleven(void) { return 11; }
int twice(int x) { return x * 2; }

static int ext_local(void) { int v = 1; { extern int v; v += 10; } return v; }
static int ext_static(void) { static int v = 2; { extern int v; v++; } return v; }
static int ext_nested(void)
{
    int v = 1;
    {
        extern int v;
        {
            int v = 5;
            v++;
            { extern int v; v = 40; }
            if (v != 6) return -1;
        }
        if (v != 40) return -2;
    }
    return v;
}
static int ext_array(void)
{
    int arr = 2;
    { extern int arr[3]; if (arr[2] != 7 || sizeof arr != 6) return -1; }
    return arr;
}
static int ext_func(void)
{
    int eleven = 4, twice = 5, r;
    { extern int eleven(void), twice(int); r = eleven() + twice(3); }
    return r + eleven + twice;
}
static int ext_late(void)          /* the storage class after the type */
{
    int v = 1, w = 2;
    { int extern v; v = 50; }
    { extern int v, w; v += w; }
    return v + w;
}
static int ext_static_init(void)
{
    int v = 1;
    { extern int v; static int *p = &v; return *p + 1; }
}
static int ext_param(int v) { { extern int v; v = 60; } return v; }

static void test_extern(void)
{
    Assert(ext_local() == 1 && v == 17, "a local");
    Assert(ext_static() == 2 && v == 18, "a local static");
    Assert(ext_nested() == 1 && v == 40, "nested blocks");
    Assert(ext_array() == 2, "an array");
    Assert(ext_func() == 26, "functions");
    Assert(ext_late() == 3 && v == 58, "storage class after the type, and a list");
    Assert(ext_static_init() == 59, "address in a static initialiser");
    Assert(ext_param(3) == 3 && v == 60, "a parameter");
}

static int enum_outer(void)
{
    int r = A;
    { enum { A = 5, B }; r = r * 10 + A; r = r * 10 + B; }
    return r * 10 + A;
}
static int enum_local(void)
{
    int A = 9;
    {
        enum { A = 5 };
        if (A != 5) return -1;
        { int A = 7; if (A != 7) return -2; }
        if (A != 5) return -3;
    }
    return A;
}
static int enum_siblings(void)
{
    int r = 0, i;
    for (i = 0; i < 3; i++) { enum { STEP = 2 }; r += STEP; }
    { enum { STEP = 3 }; r *= STEP; }
    return r;
}
static int enum_const(int k)
{
    enum { Q = 4, C1 = 1, C2 };
    static int s = Q;
    static int t[Q] = { Q, Q + 1 };
    int a[Q];
    switch (k) {
    case C1: return s + t[1];
    case C2: return sizeof a;
    }
    return 0;
}
static int enum_same_name(void) { enum { Q = 6 }; return Q; }
static int enum_typedef(void) { { enum { T = 5 }; if (T * 2 != 10) return -1; } { T x = 3; return x; } }

static void test_enum(void)
{
    Assert(enum_outer() == 1561, "an outer enumerator");
    Assert(enum_local() == 9, "a local");
    Assert(enum_siblings() == 18, "two blocks");
    Assert(enum_const(1) == 9 && enum_const(2) == 8, "constant expressions");
    Assert(enum_same_name() == 6, "another function");
    Assert(enum_typedef() == 3, "a typedef name");
    Assert(A == 1 && Z == 9, "the file's own");
}

static int tag_block(void)
{
    enum E e = P;
    {
        enum E { P = 30, R };
        enum E f = R;
        e += f;
        if (_Generic(f, enum E: 1, default: 2) != 1) return -1;
        if (_Generic(e, enum E: 1, default: 2) != 2) return -2;
    }
    return _Generic(e, enum E: 0, default: -3) + e + P;
}
static int tag_outer_seen(void) { enum F { G = 2 } x = G; { enum F y = G; return x + y; } }

static void test_tag(void)
{
    Assert(tag_block() == 37, "a new type in a block");
    Assert(tag_outer_seen() == 4, "seen in an inner block");
}

static int sum4(const int *p) { return p[0] + p[1] * 10 + p[2] * 100 + p[3] * 1000; }
static int same_name(int k)
{
    int r = 0;
    { int a[4] = { 1, 2, 3, 4 }; r += sum4(a); }
    { int a[4] = { 5, 1, 1, 1 }; r += sum4(a); { int a[4] = { 2, k }; r += sum4(a); } r += sum4(a); }
    { struct { char c; int i[3]; } a = { 1, { 2, 3 } }; r += a.c + a.i[1] + a.i[2]; }
    return r;
}

static int clash_x(int k) { int y[4] = { 1, 2, 3 }; y[3] = k; return sum4(y); }
static int clash(int k) { int x_y[4] = { 4, 5, 6 }; x_y[3] = k; return sum4(x_y); }

static void test_same_name(void)
{
    Assert(same_name(1) == 4321 + 1115 + 12 + 1115 + 4, "arrays of one name");
    Assert(clash_x(7) == 7321 && clash(8) == 8654, "clash_x's y and clash's x_y");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Names scoped to a block");
    suite_add_test(test_extern);
    suite_add_test(test_enum);
    suite_add_test(test_tag);
    suite_add_test(test_same_name);
    return suite_run();
}
