/* A long or long long added to a pointer. The scale is the element size,
   and a far pointer keeps its high byte. sccz80 only: 80cc does not widen
   a far pointer to long long. */
#include "test.h"
#include <stdlib.h>

struct S5 { char b[5]; };

static int elem(int *p, int *base)
{
    return (int)(p - base);
}

static int selem(struct S5 *p, struct S5 *base)
{
    return (int)(p - base);
}

void test_wide_near(void)
{
    static int a[8];
    static struct S5 s[4];
    int *p = a;
    struct S5 *sp = s;
    long one = 1;
    long neg = -1;
    long long one64 = 1;
    long long three = 3;
    long long neg64 = -1;

    Assert(elem((long)1 + p, a) == 1, "(long)1 + p");
    Assert(elem(p + (long)1, a) == 1, "p + (long)1");
    Assert(elem(p + (long long)1, a) == 1, "p + (long long)1");
    Assert(elem(1 + p, a) == 1, "1 + p");
    Assert(elem(p + 1, a) == 1, "p + 1");
    Assert(elem(one + p, a) == 1, "long + p");
    Assert(elem(p + one, a) == 1, "p + long");
    Assert(elem(one64 + p, a) == 1, "long long + p");
    Assert(elem(p + one64, a) == 1, "p + long long");
    Assert(elem(three + p, a) == 3, "long long 3 + p");
    Assert(elem(p + three, a) == 3, "p + long long 3");
    Assert(elem(p + neg, a) == -1, "p + negative long");
    Assert(elem(p + neg64, a) == -1, "p + negative long long");
    Assert(elem(p - one, a) == -1, "p - long");
    Assert(elem(p - one64, a) == -1, "p - long long");
    Assert(selem((long)1 + sp, s) == 1, "(long)1 + struct");
    Assert(selem(sp + (long long)1, s) == 1, "struct + (long long)1");
    Assert(selem(one + sp, s) == 1, "long + struct");
    Assert(selem(sp + one64, s) == 1, "struct + long long");
    Assert(selem(sp - one64, s) == -1, "struct - long long");
    Assert((int)((unsigned long)((long)40000 + p) - (unsigned long)a)
           == (int)(40000L * (long)sizeof(int)),
           "long 40000 + p");
}

void test_wide_far(void)
{
    static int near_far[4];
    int *__far fp = (int *__far)near_far;
    long one = 1;
    long long one64 = 1;
    int *__far hp;
    struct S5 *__far fs;

    Assert((unsigned long)(fp + one)
           == (unsigned long)(int *__far)near_far + sizeof(int),
           "far + long");
    Assert((unsigned long)(one + fp)
           == (unsigned long)(int *__far)near_far + sizeof(int),
           "long + far");
    Assert((unsigned long)(fp + one64)
           == (unsigned long)(int *__far)near_far + sizeof(int),
           "far + long long");
    Assert((unsigned long)(one64 + fp)
           == (unsigned long)(int *__far)near_far + sizeof(int),
           "long long + far");
    hp = (int *__far)0x123456UL;
    Assert((unsigned long)(one + hp) == 0x123456UL + sizeof(int),
           "long + far high");
    Assert((unsigned long)(hp + one) == 0x123456UL + sizeof(int),
           "far high + long");
    Assert((unsigned long)(one64 + hp) == 0x123456UL + sizeof(int),
           "long long + far high");
    Assert((unsigned long)(hp + one64) == 0x123456UL + sizeof(int),
           "far high + long long");
    fs = (struct S5 *__far)0x010000UL;
    Assert((unsigned long)(one + fs) == 0x010000UL + sizeof(struct S5),
           "long + far struct");
    Assert((unsigned long)(fs + one) == 0x010000UL + sizeof(struct S5),
           "far struct + long");
    Assert((unsigned long)(one64 + fs) == 0x010000UL + sizeof(struct S5),
           "long long + far struct");
    Assert((unsigned long)(fs + one64) == 0x010000UL + sizeof(struct S5),
           "far struct + long long");
}

int suite_wideoff(void)
{
    suite_setup("Wide pointer offsets");
    suite_add_test(test_wide_near);
    suite_add_test(test_wide_far);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_wideoff();
    exit(res);
}
