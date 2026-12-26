#include "test.h"

/* C90 6.5.7: a subaggregate whose initialiser does not start with '{'
   takes its elements from the enclosing list. A string still initialises
   a whole char array. A designator after an elided value belongs to the
   enclosing object. */

int m[2][2] = {1, 2, 3, 4};
int deep[2][2][2] = {1, 2, 3, 4, 5, 6, 7, 8};
int row[][2] = {1, 2, 3, 4, 5};
int mix[2][2] = {{1, 2}, 3, 4};

struct S { int a[2]; int b; };
struct S s = {5, 6, 7};
struct S sbr = {{5, 6}, 7};
struct S spart = {5};
struct S sdes = {1, .b = 9};

struct I { int x; int y; };
struct O { struct I i; int z; };
struct O o = {1, 2, 3};
struct O obr = {{1, 2}, 3};
struct P { struct O o; int w; };
struct P p = {1, 2, 3, 4};

struct CS { char s[4]; int n; };
struct CS cs = {"xyz", 7};
struct CS cel = {'x', 'y', 'z', 0, 7};
char grid[2][4] = {"ab", "cd"};
char flat[2][3] = {'a', 'b', 'c', 'd', 'e', 'f'};
char grow[2][3] = { {"ab",}, {"cd",} };
char grow2[2][3] = { {"ab",}, "cd" };
struct S snl = { 1, .
    b = 9 };

int md[2][2] = {1, 2, [1][1] = 4};
int md2[2][2] = {1, [1][0] = 3};
int md3[2][2] = {1, 2, [1] = {3, 4}};

union U { int a[2]; char c; };
union U u = {8, 9};
union U udes = { 1, .c = 'x' };

struct Pair { int a; int b; };
struct Pair pairs[2] = {1, 2, 3, 4};
struct Pair ptail[2] = {1, 2, 3,};
struct Bits { int a:3; int b:5; };
struct Hold { struct Bits bits; int n; };
struct Hold hold = {1, 2, 3};

char str[] = "abc";
char exact[3] = "abc";
char *ps[] = {"a", "b", "c"};

void test_elide(void)
{
    int a[2][2] = {8, 9, 10, 11};
    struct S ls = {12, 13, 14};
    struct CS lu = {"xyz"};
    char d[] = "abc";

    Assert(m[0][0] == 1 && m[0][1] == 2 && m[1][0] == 3 && m[1][1] == 4,
           "int[2][2] elides both rows");
    Assert(deep[1][1][0] == 7 && deep[1][1][1] == 8, "three depths elide");
    Assert(sizeof(row) == 6 * sizeof(int) && row[2][0] == 5 && row[2][1] == 0,
           "unsized rows keep a partial tail");
    Assert(mix[0][1] == 2 && mix[1][0] == 3 && mix[1][1] == 4,
           "a braced row may sit beside an elided row");
    Assert(s.a[0] == 5 && s.a[1] == 6 && s.b == 7, "struct array member elides");
    Assert(sbr.a[1] == 6 && sbr.b == 7, "explicit braces still close the member");
    Assert(spart.a[0] == 5 && spart.a[1] == 0 && spart.b == 0, "a short list is zero");
    Assert(sdes.a[0] == 1 && sdes.a[1] == 0 && sdes.b == 9,
           "a designator ends the elided member");
    Assert(o.i.x == 1 && o.i.y == 2 && o.z == 3, "nested struct elides");
    Assert(obr.i.y == 2 && obr.z == 3, "braced nested struct stays braced");
    Assert(p.o.z == 3 && p.w == 4, "two elided structs in a row");
    Assert(cs.s[0] == 'x' && cs.s[3] == 0 && cs.n == 7,
           "a string is not taken as characters");
    Assert(cel.s[2] == 'z' && cel.s[3] == 0 && cel.n == 7,
           "characters elide into a char array");
    Assert(grid[1][0] == 'c' && grid[1][2] == 0, "string rows stay strings");
    Assert(flat[1][0] == 'd' && flat[1][2] == 'f', "char rows elide");
    Assert(md[0][0] == 1 && md[0][1] == 2 && md[1][0] == 0 && md[1][1] == 4,
           "a later designator is not an element");
    Assert(md2[0][0] == 1 && md2[0][1] == 0 && md2[1][0] == 3 && md2[1][1] == 0,
           "a designator stops the elided row");
    Assert(md3[1][0] == 3 && md3[1][1] == 4, "a braced designator is that row");
    Assert(u.a[0] == 8 && u.a[1] == 9, "a union elides its first member");
    Assert(udes.c == 'x', "a designator after a union member names that member");
    Assert(grow[0][0] == 'a' && grow[0][2] == 0 && grow[1][0] == 'c' && grow[1][2] == 0,
           "a string row keeps a trailing comma");
    Assert(grow2[0][1] == 'b' && grow2[1][0] == 'c' && grow2[1][1] == 'd',
           "a string row comma still separates the next row");
    Assert(snl.a[0] == 1 && snl.a[1] == 0 && snl.b == 9,
           "a designator may break the line after the dot");
    Assert(pairs[1].a == 3 && pairs[1].b == 4, "an array of structs elides");
    Assert(ptail[1].a == 3 && ptail[1].b == 0, "a trailing comma stays in the list");
    Assert(hold.bits.a == 1 && hold.bits.b == 2 && hold.n == 3,
           "a nested bit-field takes two values");
    Assert(sizeof(str) == 4 && exact[2] == 'c', "char strings are unchanged");
    Assert(ps[2][0] == 'c', "pointer strings are unchanged");
    Assert(a[1][0] == 10 && a[1][1] == 11, "an automatic array elides");
    Assert(ls.b == 14 && lu.s[1] == 'y' && d[2] == 'c', "automatic controls");
}

int suite_braceelide(void)
{
    suite_setup("Brace elision");
    suite_add_test(test_elide);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_braceelide());
}
