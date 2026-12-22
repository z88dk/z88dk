/* An enum with a fixed underlying type is that type and its own tag.
   It is not another enum and not a wider integer. */
#include "test.h"

enum E1 : unsigned char { A1, B1 };
enum E2 : long { A2 };
enum E3 : short { A3 };
enum E4 { A4 };
enum E5 : signed char { A5 };
enum E6;
enum E6 : unsigned char { A6 = 9 };
enum E7 : unsigned char;
enum E7 { A7 = 4 };

static enum E1 e1;
static enum E2 e2;
static enum E3 e3;
static enum E4 e4;
static enum E5 e5;
static enum E6 e6;
static enum E7 e7;
static const enum E1 ce1 = A1;
static struct { enum E1 v : 3; } bits;
static struct { enum E4 w : 3; } wide;

#define IS(x, T) _Generic((x), T: 1, default: 0)

static void t(void)
{
    Assert(IS(e1, unsigned char), "enum : unsigned char is unsigned char");
    Assert(IS(e1, enum E1), "enum : unsigned char is its tag");
    Assert(!IS(e1, int), "enum : unsigned char is not int");
    Assert(!IS(e1, enum E2), "enum : unsigned char is not another enum");
    Assert(IS(e2, long), "enum : long is long");
    Assert(IS(e3, short), "enum : short is short");
    Assert(!IS(e3, int), "enum : short is not int");
    Assert(IS(e4, int), "enum without a fixed type is int");
    Assert(IS(e4, enum E4), "enum without a fixed type is its tag");
    Assert(IS(e5, signed char), "enum : signed char is signed char");
    Assert(IS(&e1, unsigned char *), "pointer to enum : unsigned char");
    Assert(IS(&e2, long *), "pointer to enum : long");
    Assert(!IS(&e3, int *), "pointer to enum : short is not pointer to int");
    Assert(IS(ce1, unsigned char), "a const enum object loses its qualifier");
    Assert(sizeof(e1) == 1 && sizeof(e2) == 4 && sizeof(e3) == 2, "sizes follow the underlying type");
    e1 = B1;
    Assert(e1 == 1, "an enumerator keeps its value");
    e6 = A6;
    Assert(IS(e6, unsigned char) && sizeof(e6) == 1 && e6 == 9, "a forward enum takes the underlying type");
    e7 = A7;
    Assert(IS(e7, unsigned char) && sizeof(e7) == 1 && e7 == 4, "a forward underlying type is kept");
    bits.v = B1;
    wide.w = A4;
    Assert(bits.v == 1 && wide.w == 0, "a colon width is still a bit-field");
}

int suite_enumfixed(void)
{
    suite_setup("Enum fixed underlying type");
    suite_add_test(t);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res;

    (void)argc;
    (void)argv;
    res = suite_enumfixed();
    exit(res);
}
