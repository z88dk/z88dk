/* Pointers made from a constant.
     - `(int *)0x4000 + 1` was not scaled, and was 0x4001
     - `((int *)0x4000)[3]` read element 0
     - `&((int *)0x4000)[3]` and `((int *)0x4000)[3]++` were refused */
#include "test.h"

typedef unsigned int u16;
struct S { int a, b, c; };

#define BASE 0xC000
#define P ((int *)BASE)
#define Q ((struct S *)BASE)
#define ADDR(p) ((u16)(p) - BASE)

int two = 2;
long ltwo = 2;

int *g_next = P + 1;
long *g_back = (long *)BASE - 2;
int *g_flip = 3 + (int *)BASE;
struct S *g_struct = Q + 2;
int *g_elem = &P[4];
int *g_member = &Q[1].b;
char *g_char = (char *)BASE + 3;
int *g_table[] = {
    P,
    P + 5,
    &P[6]
};

static void test_offsets(void)
{
    Assert(ADDR(P + 1) == 2 && ADDR(P - 1) == (u16)-2 && ADDR(1 + P) == 2, "constant");
    Assert(ADDR(P + two) == 4 && ADDR(P - two) == (u16)-4 && ADDR(two + P) == 4, "variable");
    Assert(ADDR(P + ltwo) == 4 && ADDR(P + 1 + 1) == 4, "long, and two steps");
    Assert(ADDR(Q + 2) == 12 && ADDR(Q + two) == 12, "struct");
    Assert(ADDR((char *)BASE + 1) == 1 && ADDR((long *)(P + 1) + 1) == 6, "char and long");
    Assert(&P[5] - P == 5 && (P + 4) - P == 4 && (int *)(BASE + 16) - P == 8, "differences");
    Assert(P - (P + 3) == -3 && (P - (P + 3)) < 0 && (Q + 2) - Q == 2, "negative, and of structs");
}

static void test_addresses(void)
{
    Assert(ADDR(&P[1]) == 2 && ADDR(&P[two]) == 4, "element");
    Assert(ADDR(&Q[2].b) == 14 && ADDR(&(Q + 1)->c) == 10 && ADDR(&Q->b) == 2, "member");
}

static void test_static(void)
{
    Assert(ADDR(g_next) == 2 && ADDR(g_back) == (u16)-8 && ADDR(g_flip) == 6, "sums");
    Assert(ADDR(g_struct) == 12 && ADDR(g_elem) == 8 && ADDR(g_member) == 8, "struct, element, member");
    Assert(ADDR(g_char) == 3, "char");
    Assert(ADDR(g_table[0]) == 0 && ADDR(g_table[1]) == 10 && ADDR(g_table[2]) == 12, "table");
}

static void test_access(void)
{
    u16 k;

    for (k = 0; k < 32; k++) *((unsigned char *)BASE + k) = (unsigned char)k;
    Assert(P[3] == 0x0706 && P[two] == 0x0504 && *(P + 1) == 0x0302, "read elements");
    Assert(Q->b == 0x0302 && Q[1].b == 0x0908 && (Q + two)->a == 0x0d0c, "read members");
    P[3] = 1000; *(P + two) = 2000; Q[1].c = 3000; P[7]++;
    Assert(*(int *)(BASE + 6) == 1000 && *(int *)(BASE + 4) == 2000, "write elements");
    Assert(P[2]++ == 2000 && --P[2] == 2000 && ++Q->a == 0x0101, "step a constant element");
    (*(char *)BASE)--; P[two]++;
    Assert(P[0] == 0x0100 && P[2] == 2001, "step a byte, and a variable element");
    Assert(*(int *)(BASE + 10) == 3000 && *(int *)(BASE + 14) == 0x0f0f, "write a member, step");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Pointers made from a constant");
    suite_add_test(test_offsets);
    suite_add_test(test_addresses);
    suite_add_test(test_static);
    suite_add_test(test_access);
    return suite_run();
}
