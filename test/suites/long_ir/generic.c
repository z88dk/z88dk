/* C11 _Generic: selection by the controlling expression's type, which is not evaluated. */
#include "test.h"

struct S { int a; };
union U { int a; char c; };
enum E { E0, E1 };

static int calls;
static int f_int(int v)           { calls++; return v + 1; }
static int f_long(long v)         { calls++; return (int)(v + 2); }
static int f_ptr(const char *p)   { calls++; return p[0]; }
#define TWICE(x) _Generic((x), int: f_int, long: f_long, char *: f_ptr, const char *: f_ptr)(x)

#define KIND(x) _Generic((x), \
    char: 1, signed char: 2, unsigned char: 3, short: 4, unsigned short: 5, \
    int: 6, unsigned int: 7, long: 8, unsigned long: 9, \
    char *: 10, const char *: 11, int *: 12, void *: 13, \
    struct S: 14, struct S *: 15, default: 0)

#define SAME(x, y) _Generic((x), typeof(y): 1, default: 0)

static int g;
static const int cg = 5;
static int arr[4];
static char name[] = "x";
static int fn(void) { return 3; }
static struct S s;
static union U u;

static void test_generic(void)
{
    char c = 'a';
    unsigned char uc = 1;
    short sh = 2;
    unsigned int ui = 3;
    long l = 4;
    unsigned long ul = 5;
    const char *cp = "hi";
    int *ip = &g;
    void *vp = &g;
    int n = 0;

    /* each type picks its own association */
    Assert(KIND(1) == 6 && KIND(1u) == 7, "int, unsigned");
    Assert(KIND(1L) == 8 && KIND(1uL) == 9, "long, unsigned long");
    Assert(KIND(uc) == 3 && KIND(sh) == 4, "unsigned char, short");
    Assert(KIND(ui) == 7 && KIND(l) == 8 && KIND(ul) == 9, "variables");
    Assert(KIND(ip) == 12 && KIND(vp) == 13, "pointers");
    Assert(KIND(cp) == 11, "pointer to const");
    Assert(KIND("text") == 10 || KIND("text") == 11, "a string literal decays to a pointer");
    Assert(KIND(&s) == 15, "pointer to struct");
    Assert(KIND(1.5) == 0, "no match: default");

    /* lvalue conversion: qualifiers dropped, arrays and functions decay */
    Assert(KIND(cg) == 6, "const int is int");
    Assert(_Generic(arr, int *: 1, default: 0) == 1, "array decays to a pointer");
    Assert(_Generic(name, char *: 1, default: 0) == 1, "char array decays");
    Assert(_Generic(fn, int (*)(void): 1, default: 0) == 1, "function decays to a pointer");
    Assert(_Generic(&arr[1], int *: 1, default: 0) == 1, "address of element");
    Assert(_Generic(E1, int: 1, default: 0) == 1 || _Generic(E1, enum E: 1, default: 0) == 1, "enum constant");

    /* not evaluated */
    Assert(_Generic(n++, int: 5, default: 0) == 5 && n == 0, "controlling expression is not evaluated");
    Assert(_Generic(calls, int: 1, default: 0) == 1 && calls == 0, "variable");

    /* only the selected expression is evaluated */
    Assert(_Generic(1, int: n + 7, long: n++, default: n--) == 7 && n == 0, "other branches are not run");

    /* a function chosen by type, then called */
    calls = 0;
    Assert(TWICE(10) == 11 && TWICE(10L) == 12 && calls == 2, "type-generic function selection");
    Assert(TWICE((char *)"A") == 'A', "pointer overload");

    /* in constant expressions and nested */
    {
        int table[_Generic(1, int: 3, default: 5)];
        enum { K = _Generic(1L, long: 11, default: 12) };

        Assert(sizeof table / sizeof table[0] == 3, "array size");
        Assert(K == 11, "enum value");
    }
    Assert(_Generic(1, int: _Generic(2L, long: 100, default: 200), default: 300) == 100, "nested");
    Assert(_Generic(1, default: 9, int: 4) == 4, "default listed first");

    /* an lvalue can be selected and assigned to */
    _Generic(g, int: g) = 42;
    Assert(g == 42, "selected expression is an lvalue");

    /* typeof as an association, and a type name as the controlling operand (C2y) */
    Assert(SAME(1, 2) == 1 && SAME(1, 2L) == 0 && SAME(c, uc) == 0, "typeof association");
    Assert(_Generic(int, int: 1, default: 0) == 1 && _Generic(long, int: 1, default: 0) == 0, "type name operand");
    Assert(_Generic(const int, const int: 1, default: 0) == 1 && _Generic(const int, int: 1, default: 0) == 0, "qualifiers kept for a type name");
    Assert(_Generic(nullptr, typeof(nullptr): 1, default: 0) == 1, "nullptr");

    /* void */
    Assert(_Generic((void)0, void: 1, default: 0) == 1, "void expression");
    (void)u;
}

/* C2y generic replacement (N3605): a _Generic in initialiser position is
   replaced by its selected association. */
static const char grepl_word[] = _Generic(0, default: "word");
enum { grepl_two = (int)(_Generic(0, int: (2.5))) };

static void test_generic_replacement(void)
{
    Assert(sizeof grepl_word == 5 && grepl_word[3] == 'd', "generic replacement supplies the initialiser");
    Assert(grepl_two == 2, "generic replacement in a constant expression");

    int v = _Generic(1, int: _Generic(2L, long: 7, default: 8), default: 9);
    Assert(v == 7, "nested generic replacement");
}

/* C2y generic star arrays (N3348): specified bounds must match at every
   dimension; [*] is a wildcard. */
static void test_generic_star_arrays(void)
{
    Assert(_Generic(int[3][2], int[*][*]: 1, default: 0) == 1, "[*][*] matches any bounds");
    Assert(_Generic(int[3][2], int[3][*]: 1, default: 0) == 1, "specified outer bound matches");
    Assert(_Generic(int[3][2], int[*][2]: 1, default: 0) == 1, "specified inner bound matches");
    Assert(_Generic(int[3][2], int[2][*]: 1, default: 0) == 0, "wrong outer bound does not match");
    Assert(_Generic(int[3][2], int[*][3]: 1, default: 0) == 0, "wrong inner bound does not match");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("_Generic");
    suite_add_test(test_generic);
    suite_add_test(test_generic_replacement);
    suite_add_test(test_generic_star_arrays);
    return suite_run();
}
