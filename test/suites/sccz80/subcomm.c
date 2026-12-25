#include "test.h"
#include <stdlib.h>

/* E1[E2] is *(E1 + E2). The index may sit on either side.
   80cc still rejects an integer on the left, so this file is
   not on that leg. */

int gi = 3;
int ga[4] = {10, 11, 12, 13};

struct Row {
    int a[3];
    int i;
};

struct Row row = {{7, 8, 9}, 1};

void test_subcomm(void)
{
    int a[5] = {0, 1, 2, 3, 4};
    int m[2][3] = {{1, 2, 3}, {4, 5, 6}};
    int *p = a;
    char s[4] = {'a', 'b', 'c', 'd'};
    int i;
    char c;
    unsigned char u;

    /* An int initialiser and then two char initialisers is rewritten
       to ld l,a. sccz80_rules.1 then aborts in %eval. Assign instead. */
    i = 2;
    c = 1;
    u = 3;

    Assert(a[2] == 2 && 2[a] == 2, "constant index on either side");
    Assert(a[i] == 2 && i[a] == 2, "int index on either side");
    Assert((1 + 1)[a] == 2, "folded index on the left");
    Assert(p[2] == 2 && 2[p] == 2 && i[p] == 2, "pointer base");
    Assert(s[c] == 'b' && c[s] == 'b' && 2[s] == 'c' && 2["abcd"] == 'c', "char index and string");
    Assert(u[a] == 3 && a[u] == 3, "unsigned char index");
    Assert(m[1][2] == 6 && 1[m][2] == 6, "2D row on the left");
    Assert(gi[ga] == 13 && 1[row.a] == 8 && row.i[a] == 1, "global and member index");
    2[a] = 9;
    Assert(a[2] == 9, "assignment through a swapped subscript");
}

int suite_subcomm(void)
{
    suite_setup("Commutative subscript");
    suite_add_test(test_subcomm);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_subcomm();
    exit(res);
}
