/* A cast at the start of a static initialiser is part of the value: `(char)300` stored 300, and `(int)(double)1.5`
   was refused. Also the forms next to it: 'AB', `(const)n`, a designator after a union's first member, a trailing
   comma after a string in braces, and a tag declared in a parameter list. */
#include "test.h"

struct S { int a; long b; };
int a1 = (int)(double)1.5, a2 = (char)300, a3 = (unsigned char)-1, a4 = (int)(long double)-2.5, a5 = (int)70000L;
long b1 = (long)(int)70000L, b2 = (unsigned)-1, b3 = (long)(double)100000L, b4 = (long)1.5e5, b5 = (int)100000L;
double d1 = (double)3, d2 = (double)1.5, d3 = (float)2.5, d4 = (int)2.9;
int *p1 = (int *)0x1234, *p2 = (int *)(char *)0x4321;
struct S s1 = { (int)3.9, (long)(char)5 }, s2[2] = { { (int)1, (long)2 }, { (3), (4L) } };
unsigned char c1 = (int)(double)65.9, c2[] = { (char)1, (int)2.5 };
_Bool t1 = (int)0.5, t2 = (double)0.5 != 0;

static void test_static(void)
{
    static int l1 = (char)300;
    static long l2 = (unsigned)-1;

    Assert(a1 == 1 && a4 == -2, "a cast of a cast");
    Assert(a2 == 44 && a3 == 255 && a5 == 4464, "an int from a narrower type");
    Assert(b1 == 4464 && b2 == 65535L && b5 == -31072, "a long from a narrower type");
    Assert(b3 == 100000L && b4 == 150000L, "a long from a double");
    Assert((int)(d1 * 10) == 30 && (int)(d2 * 10) == 15 && (int)(d3 * 10) == 25 && (int)(d4 * 10) == 20, "a double");
    Assert((unsigned)p1 == 0x1234 && (unsigned)p2 == 0x4321, "a pointer");
    Assert(s1.a == 3 && s1.b == 5 && s2[0].b == 2 && s2[1].a == 3 && s2[1].b == 4, "members");
    Assert(c1 == 65 && c2[0] == 1 && c2[1] == 2 && !t1 && t2, "bytes and bools");
    Assert(l1 == 44 && l2 == 65535L, "statics of a function");
}

static int pick(int x)
{
    switch (x) {
    case 'AB': return 1;
    case 'CD': return 2;
    }
    return 0;
}

static void test_multichar(void)
{
    Assert('AB' == 0x4142 && 'ABC' == 0x4243 && '\x81\x82' == (int)0x8182, "two characters");
    Assert(sizeof 'AB' == 2 && pick(0x4344) == 2, "an int, in a case label");
    Assert(L'AB' == 'B', "a wide one is its last character");
    Assert((char *)(&"abc" + 1) - (char *)&"abc" == 4 && *(*&"mn" + 1) == 'n', "the address of a string is an array's");
}

union U { int a[2]; char c; int n; long l; };
union U u1 = { 1, .c = 'x' }, u2 = { .a = { 1, 2 }, .n = 7 }, u3 = { { 1, 2 }, }, u4 = { 5, .l = 0x12345678L };
struct T { union U u; int z; } ut1 = { { 1, .n = 6 }, 9 }, ut2 = { 1, 2, 9 };
struct big { unsigned char a[11]; int n; long l; };
struct big zb = { 0 }, after = { { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, 12, 13 };
char rows[2][3] = { { "ab", }, { "cd", } };
struct { int a[2]; int b; } split = { 1, .
    b = 9 };

static void test_lists(void)
{
    union U l1 = { 1, .c = 'x' }, l4 = { 5, .l = 0x12345678L };

    Assert(u1.c == 'x' && u2.n == 7 && u3.a[1] == 2 && u4.l == 0x12345678L, "a designator in a union");
    Assert(ut1.u.n == 6 && ut1.z == 9 && ut2.u.a[1] == 2 && ut2.z == 9, "a union in a struct");
    Assert(zb.a[10] == 0 && zb.n == 0 && zb.l == 0 && after.a[0] == 1 && after.l == 13, "a zero for a whole struct");
    Assert(l1.c == 'x' && l4.l == 0x12345678L, "a local union");
    Assert(rows[1][1] == 'd' && split.a[1] == 0 && split.b == 9, "a trailing comma, a split designator");
}

/* the tag ends with the prototype, and one of the same content in the definition is compatible */
int first(struct P { struct P *next; int v; } *p);
int first(struct P { struct P *next; int v; } *p)
{
    struct P q;

    q.v = 5;
    return p ? p->v : q.v;
}
struct P { long b, c; } gp;
int en(enum E { A = 3, B } x) { return x == B; }
enum E { B = 9 } ge = B;

static void test_param_tags(void)
{
    struct P l;

    l.c = 100000L;
    gp = l;
    Assert(sizeof(struct P) == 8 && gp.c == 100000L, "the later tag is the file's");
    Assert(first(0) == 5 && en(4) && !en(9) && ge == 9, "the parameter's tag is the body's");
}

static void test_const_cast(void)
{
    int n = 7;

    Assert((const)n == 7 && sizeof(volatile) == 2, "a qualifier alone in a type name");
}

int main(int argc, char *argv[])
{
    suite_setup("Casts in static initialisers");
    suite_add_test(test_static);
    suite_add_test(test_multichar);
    suite_add_test(test_lists);
    suite_add_test(test_param_tags);
    suite_add_test(test_const_cast);
    return suite_run();
}
