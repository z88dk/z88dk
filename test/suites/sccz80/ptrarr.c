#include "test.h"

/* Pointer-to-array steps by the whole row. int (*)[3] moves 6 bytes.
   int, long, struct, and pointer controls stay on their own sizes.
   p[1] must stay one row: the old subscript factor and the new scale
   would otherwise stack. *(p+1) is that row, not a load of its
   first element. */

struct RowS { int a; int b; };

void test_ptrarr(void)
{
    int arr[4] = {0, 1, 2, 3};
    int *ip = arr;
    long la[2] = {1, 2};
    long *lp = la;
    struct RowS sa[2];
    struct RowS *sp = sa;
    int *pp[2];
    int **ppp = pp;
    int a[2][3] = {{1, 2, 3}, {4, 5, 6}};
    int (*p)[3] = a;
    int (*q)[3];
    int i = 1;
    int (*old)[3];

    Assert((char *)(ip + 1) - (char *)ip == 2, "int step 2");
    Assert((char *)(lp + 1) - (char *)lp == 4, "long step 4");
    Assert((char *)(sp + 1) - (char *)sp == (int)sizeof(struct RowS), "struct step");
    Assert((char *)(ppp + 1) - (char *)ppp == 2, "pointer step 2");
    Assert((char *)(a + 1) - (char *)a == 6, "array object steps a row");

    Assert((char *)(p + 1) - (char *)p == 6, "p+1 is 6 bytes");
    Assert((char *)(p - 1) - (char *)p == -6, "p-1 is -6 bytes");
    Assert((char *)(p + i) - (char *)p == 6, "p+i is 6 bytes");
    Assert(p[1][2] == 6, "p[1][2] is 6");
    Assert((char *)p[1] - (char *)p == 6, "p[1] is 6 bytes");
    Assert((char *)p[i] - (char *)p == 6, "p[i] is 6 bytes");
    Assert((char *)*(p + 1) - (char *)p == 6, "*(p+1) is the row");
    Assert((*(p + 1))[2] == 6, "*(p+1)[2] is 6");

    q = p + 1;
    Assert(q - p == 1, "q-p is one row");
    Assert(q - a == 1, "q-a is one row");

    old = p++;
    Assert(old == a, "p++ yields the old row");
    Assert((char *)p - (char *)a == 6, "p++ stores the next row");
    p = a;
    Assert((char *)(++p) - (char *)a == 6, "++p is the next row");
    p = a;
    p += 1;
    Assert((char *)p - (char *)a == 6, "p+=1 is 6 bytes");
    p = a;
    p += i;
    Assert((char *)p - (char *)a == 6, "p+=i is 6 bytes");
    p = a;
    --p;
    Assert((char *)p - (char *)a == -6, "--p is -6 bytes");
}

int suite_ptrarr(void)
{
    suite_setup("Pointer to array scale");
    suite_add_test(test_ptrarr);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_ptrarr());
}
