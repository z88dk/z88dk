/* Two front-end bugs CoreMark hit, shared by sccz80 and 80cc:
   1. a cast in front of a string literal in a static initialiser,
      `static ee_u8 *pat[] = { (ee_u8 *)"5012", ... }`, was "Expecting constant expression";
   2. a near pointer plus a long index, `*(p + total)` with an unsigned long total, made
      the sum a long, so there was nothing to dereference ("Can't dereference"). The index
      is cut to the pointer's 16 bits. */
#include <string.h>
#include "test.h"

typedef unsigned char u8;
typedef unsigned long u32;
typedef long s32;

static u8 *names[2] = { (u8 *)"ab", (u8 *)"cd" };
static char *one = (char *)"x";
static const u8 *two = (const u8 *)"yz";
static void *three = (void *)"w";
static u8 *nested = (u8 *)(void *)"v";

struct S { int a; char b; long c; };
static u8 buf[20];
static int ints[10];
static struct S st[6];

static void test_ptrlong(void)
{
    u8 *p = buf;
    int *ip = ints;
    struct S *sp = st;
    u32 t = 3, i = 4;
    s32 n = 2, m = -1;
    u8 *q;

    /* cast string literals as initialisers */
    Assert(names[0][0] == 'a' && names[0][1] == 'b' && names[1][1] == 'd', "array of cast strings");
    Assert(one[0] == 'x' && two[1] == 'z' && ((char *)three)[0] == 'w' && nested[0] == 'v', "scalar cast strings");

    /* byte pointer plus long indexes */
    *(p + t) = 1;
    *(p + t + i) = 9;
    Assert(buf[3] == 1 && buf[7] == 9, "*(p + long) and *(p + long + long)");
    Assert(*(p + t + i) == 9, "load through p + long");
    buf[8] = 4;
    Assert(p[t + i + 1] == 4 && *(p + (t + i) + 1) == 4, "indexing, and a parenthesised sum");
    *(p + t) = buf[i + 3];
    Assert(buf[3] == 9, "both sides use long indexes");

    /* scaled pointers: the index is scaled by the element size */
    *(ip + t) = 5;
    Assert(ints[3] == 5, "int pointer plus long");
    ip += t;
    Assert(ip == &ints[3], "int pointer += long");
    ip -= n;
    Assert(ip == &ints[1], "int pointer -= long");
    ip = ip + n - 1;
    Assert(ip == &ints[2], "int pointer + long - 1");
    (sp + t)->a = 7;
    Assert(st[3].a == 7 && (sp + i)->a == 0, "struct pointer plus long");

    /* pointers made from long sums, and their differences */
    q = p + t;
    Assert(q == &buf[3] && (p + i) - p == 4 && (q + i) - q == 4, "pointer from a long sum, and differences");
    q = p + 10 - n;
    Assert(q == &buf[8], "p + constant - long");

    /* a negative long index moves back */
    q = p + 5 + m;
    Assert(q == &buf[4], "negative long index");
    q = &buf[10] - n;
    Assert(q == &buf[8], "pointer - long");
    Assert(*(&buf[10] - t) == buf[7], "dereference of pointer - long");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Cast strings and pointer plus long");
    suite_add_test(test_ptrlong);
    return suite_run();
}
