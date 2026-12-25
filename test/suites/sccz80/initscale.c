#include "test.h"

/* Static pointer +/- n is scaled by the element size.
   An unscaled int offset of 2 reads 20. A scaled offset reads 30.
   A char step is 1, so that offset stays 2. Cast scaling is
   initscalecast.c. */

int is_a[4] = {10, 20, 30, 40};
int *is_p = is_a + 2;
int *is_m = is_a - 1;

long ls_a[3] = {10, 20, 30};
long *ls_p = ls_a + 2;

short ss_a[4] = {10, 20, 30, 40};
short *ss_p = ss_a + 3;

char cs_a[4] = "abcd";
char *cs_p = cs_a + 2;

struct Sc { int a; int b; } sc_a[3] = {{1, 2}, {3, 4}, {5, 6}};
struct Sc *sc_p = sc_a + 2;

int row[2][3] = {{1, 2, 3}, {4, 5, 6}};
int (*row_p)[3] = row + 1;

void test_init_scale(void)
{
    Assert(is_p == &is_a[2], "int a+2 is &a[2]");
    Assert(*is_p == 30, "int a+2 reads 30");
    Assert((char *)is_m - (char *)is_a == -2, "int a-1 is -2 bytes");
    Assert(ls_p == &ls_a[2], "long a+2 is &a[2]");
    Assert(*ls_p == 30, "long a+2 reads 30");
    Assert(ss_p == &ss_a[3], "short a+3 is &a[3]");
    Assert(*ss_p == 40, "short a+3 reads 40");
    Assert(cs_p == &cs_a[2], "char a+2 stays one byte");
    Assert(*cs_p == 'c', "char a+2 reads c");
    Assert(sc_p == &sc_a[2], "struct a+2 is &a[2]");
    Assert(sc_p->b == 6, "struct a+2 reads b");
    Assert(row_p == &row[1], "pointer to array steps a row");
    Assert((*row_p)[2] == 6, "row[1][2] is 6");
}

int suite_initscale(void)
{
    suite_setup("Static pointer scale");
    suite_add_test(test_init_scale);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_initscale());
}
