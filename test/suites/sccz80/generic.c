/* C11 _Generic: selection by the controlling operand's type.
   The operand is not evaluated. */
#include "test.h"

struct S { int a; };
union U { int a; char c; };
enum E { E0, E1 };
enum F { F0 };
typedef enum E TE;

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
static float gf;

static void test_generic(void)
{
    char c = 'a';
    signed char sc = 1;
    unsigned char uc = 1;
    short sh = 2;
    unsigned short us = 2;
    unsigned int ui = 3;
    long l = 4;
    unsigned long ul = 5;
    const char *cp = "hi";
    int *ip = &g;
    void *vp = &g;
    short *ps = &sh;
    unsigned short *pus = &us;
    char *pc = &c;
    signed char *psc = &sc;
    enum E ev = E0;
    enum F fv = F0;
    const enum E cev = E0;
    int n = 0;

    /* each type picks its own association */
    Assert(KIND(1) == 6 && KIND(1u) == 7, "int, unsigned");
    Assert(KIND(1L) == 8 && KIND(1uL) == 9, "long, unsigned long");
    Assert(KIND(c) == 1 && KIND(sc) == 2, "char, signed char");
    Assert(KIND(uc) == 3 && KIND(sh) == 4 && KIND(us) == 5, "unsigned char, short");
    Assert(KIND(ui) == 7 && KIND(l) == 8 && KIND(ul) == 9, "variables");
    Assert(KIND(ip) == 12 && KIND(vp) == 13, "pointers");
    Assert(KIND(cp) == 11, "pointer to const");
    Assert(KIND("text") == 10 || KIND("text") == 11, "a string literal decays to a pointer");
    Assert(KIND(&s) == 15, "pointer to struct");
    Assert(KIND(1.5) == 0, "no match: default");
    Assert(_Generic(c == c, int: 1, default: 0) == 1, "a comparison is int");
    Assert(_Generic(1.0 < 2.0, int: 1, default: 0) == 1, "a folded float < is int");
    Assert(_Generic(1.0 > 2.0, int: 1, default: 0) == 1, "a folded float > is int");
    Assert(_Generic(1.0 <= 2.0, int: 1, default: 0) == 1, "a folded float <= is int");
    Assert(_Generic(1.0 >= 2.0, int: 1, default: 0) == 1, "a folded float >= is int");
    Assert(_Generic(1.0 == 1.0, int: 1, default: 0) == 1, "a folded float == is int");
    Assert(_Generic(1.0 != 2.0, int: 1, default: 0) == 1, "a folded float != is int");
    Assert(sizeof(1.0 < 2.0) == sizeof(int), "sizeof a folded float comparison");
    Assert(_Generic(gf < gf, int: 1, default: 0) == 1, "an unfolded float < is int");
    Assert(_Generic(gf > gf, int: 1, default: 0) == 1, "an unfolded float > is int");
    Assert(_Generic(gf <= gf, int: 1, default: 0) == 1, "an unfolded float <= is int");
    Assert(_Generic(gf >= gf, int: 1, default: 0) == 1, "an unfolded float >= is int");
    Assert(_Generic(gf == gf, int: 1, default: 0) == 1, "an unfolded float == is int");
    Assert(_Generic(gf != gf, int: 1, default: 0) == 1, "an unfolded float != is int");
    Assert(sizeof(gf < gf) == sizeof(int), "sizeof an unfolded float comparison");
    Assert(!(1.0 > 2.0) && (1.0 < 2.0) && (1.0 == 1.0) && (1.0 != 2.0), "folded float comparisons keep their value");
    Assert(_Generic(c + c, int: 1, char: 2, default: 0) == 1, "char arithmetic is int");

    /* lvalue conversion: qualifiers dropped, arrays and functions decay */
    Assert(KIND(cg) == 6, "const int is int");
    Assert(_Generic(arr, int *: 1, default: 0) == 1, "array decays to a pointer");
    Assert(_Generic(name, char *: 1, default: 0) == 1, "char array decays");
    Assert(_Generic(fn, int (*)(void): 1, default: 0) == 1, "function decays to a pointer");
    Assert(_Generic(&arr[1], int *: 1, default: 0) == 1, "address of element");
    Assert(_Generic(E1, int: 1, default: 0) == 1 || _Generic(E1, enum E: 1, default: 0) == 1, "enum constant");
    Assert(_Generic(ev, int: 1, default: 0) == 1, "enum variable matches int");
    Assert(_Generic(ev, enum E: 1, default: 0) == 1, "enum variable matches its tag");
    Assert(_Generic(ev, enum F: 1, int: 2, default: 0) == 2, "enum matches int, not another enum");
    Assert(_Generic(fv, enum E: 1, default: 0) == 0, "different enum tags stay distinct");
    Assert(_Generic(enum E, int: 1, default: 0) == 1, "enum type name matches int");
    Assert(_Generic(enum E, enum E: 1, default: 0) == 1, "enum type name matches its tag");
    Assert(_Generic(enum E, enum F: 1, default: 0) == 0, "enum type name does not match another tag");
    Assert(_Generic(enum E, const int: 1, default: 0) == 0, "enum type name is not const int");
    Assert(_Generic(enum E *, int *: 1, default: 0) == 1, "pointer to an enum type name matches pointer to int");
    Assert(_Generic(const enum E, int: 1, default: 0) == 0, "const enum type name is not int");
    Assert(_Generic(const enum E, const int: 1, default: 0) == 1, "const enum type name matches const int");
    Assert(_Generic(const enum E, enum E: 1, default: 0) == 0, "const enum type name is not the plain enum");
    Assert(_Generic(const enum E, const enum E: 1, default: 0) == 1, "const enum type name matches itself");
    Assert(_Generic(const enum E *, const int *: 1, default: 0) == 1, "pointer to const enum matches pointer to const int");
    Assert(_Generic(const TE, int: 1, default: 0) == 0, "const typedef enum is not int");
    Assert(_Generic(const TE, const int: 1, default: 0) == 1, "const typedef enum matches const int");
    Assert(_Generic(cev, const enum E: 1, default: 0) == 0, "const enum variable is not a const enum type name");
    Assert(_Generic(nullptr, void *: 1, default: 0) == 1, "nullptr is void *");

    /* Nested short, character signedness, and array length. */
    Assert(_Generic(ps, short *: 1, int *: 2, default: 0) == 1, "pointer to short");
    Assert(_Generic(ps, int *: 1, default: 0) == 0, "pointer to short is not pointer to int");
    Assert(_Generic(pus, unsigned short *: 1, default: 0) == 1, "pointer to unsigned short");
    Assert(_Generic(pus, unsigned int *: 1, default: 0) == 0, "pointer to unsigned short is not pointer to unsigned int");
    Assert(_Generic(pc, signed char *: 1, default: 0) == 0, "pointer to char is not pointer to signed char");
    Assert(_Generic(psc, signed char *: 1, char *: 2, default: 0) == 1, "pointer to signed char");
    Assert(_Generic(psc, char *: 1, default: 0) == 0, "pointer to signed char is not pointer to char");
    Assert(_Generic(int[4], int[4]: 1, int[5]: 2, default: 0) == 1, "array length matches");
    Assert(_Generic(int[4], int[5]: 1, default: 0) == 0, "array length differs");
    Assert(_Generic((int (*)[4])0, int (*)[4]: 1, int (*)[5]: 2, default: 0) == 1, "pointer to array length matches");
    Assert(_Generic((int (*)[4])0, int (*)[5]: 1, default: 0) == 0, "pointer to array length differs");
    Assert(_Generic(typeof(int[5]), int[5]: 1, int[4]: 2, default: 0) == 1, "typeof keeps the array length");
    Assert(_Generic(int[], int[4]: 1, default: 0) == 1, "an unknown array length stays compatible");

    /* not evaluated */
    Assert(_Generic(n++, int: 5, default: 0) == 5 && n == 0, "controlling expression is not evaluated");
    Assert(_Generic(calls, int: 1, default: 0) == 1 && calls == 0, "variable");

    /* only the selected expression is evaluated */
    Assert(_Generic(1, int: n + 7, long: n++, default: n--) == 7 && n == 0, "other branches are not run");
    Assert(_Generic(1, default: n++, int: 4) == 4 && n == 0, "default before a match is not run");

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

    /* The operand may cross a line. A column saved without the line
       lands on the next line and the operand is not parsed. */
    {
        int far = 4;
        int near_ = 2;
        int one;

        one = _Generic(
            far + near_, int: 1, default: 0);
        Assert(one == 1, "controlling expression on the next line");
        one = _Generic(
            far, int: 1, default: 0);
        Assert(one == 1, "controlling name on the next line");
        one = _Generic(far
            + near_, int: 1, long: 2, default: 3);
        Assert(one == 1, "controlling sum split after the name");
        one = f_int(_Generic(
            int, int: 1, default: 0));
        Assert(one == 2, "type name on the next line inside a call");
    }
    (void)u;
    (void)E0;
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("_Generic");
    suite_add_test(test_generic);
    return suite_run();
}
