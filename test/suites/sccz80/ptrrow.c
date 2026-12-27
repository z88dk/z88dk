#include "test.h"

/* A row of a 2D array is an address. m[i] + n steps by the element,
   *(m + i) stays that row, and a difference of rows is in elements.
   A real pointer loaded from a row already stepped. */

struct G { int a; int g[2][3]; };

int gm[3][4];
struct G gs;

static void fill(int m[][4])
{
    int i, j;

    for (i = 0; i < 3; i++)
        for (j = 0; j < 4; j++)
            m[i][j] = i * 10 + j;
}

static int param_value(int m[][4], int k, int n)
{
    return *(m[k] + n);
}

static int param_byte(int m[][4])
{
    return (char *)(m[2] + 3) - (char *)m;
}

static int param_deref(int m[][4])
{
    return *(*(m + 2) + 3);
}

static void test_rows(void)
{
    int k = 2;
    int n = 3;
    int loc[3][4];
    static int sm[3][4];
    int (*pp)[4];
    int *row;

    fill(gm);
    fill(loc);
    fill(sm);
    gs.g[1][0] = 53;
    gs.g[1][1] = 54;
    gs.g[1][2] = 55;
    pp = gm;

    Assert((char *)(gm[2] + 3) - (char *)gm == 22, "global row is byte 22");
    Assert(*(gm[2] + 3) == 23 && *(gm[k] + n) == 23, "global row is 23");
    Assert(*(3 + gm[2]) == 23, "constant plus a row is 23");
    Assert(*(gm[2] - 1) == 13, "row minus one is 13");
    Assert((char *)(gm[2] - 1) - (char *)gm == 14, "row minus one is byte 14");
    Assert(*(*(gm + 2) + 3) == 23, "global *(row + n) is 23");

    Assert((char *)(sm[2] + 3) - (char *)sm == 22, "static row is byte 22");
    Assert(*(sm[2] + 3) == 23 && *(sm[k] + n) == 23, "static row is 23");
    Assert(*(*(sm + 2) + 3) == 23, "static *(row + n) is 23");

    Assert((char *)(loc[2] + 3) - (char *)loc == 22, "local row is byte 22");
    Assert(*(loc[2] + 3) == 23 && *(loc[k] + n) == 23, "local row is 23");
    Assert(loc[2] - loc[0] == 8, "local row difference is 8");

    Assert(param_byte(gm) == 22, "parameter row is byte 22");
    Assert(param_value(gm, k, n) == 23, "parameter row is 23");
    Assert(param_deref(gm) == 23, "parameter *(row + n) is 23");

    Assert(*(*(pp + 2) + 3) == 23, "pointer-to-array *(row + n) is 23");
    Assert((char *)(pp[2] + 3) - (char *)pp == 22, "pointer-to-array row is byte 22");

    Assert(*(gs.g[1] + 2) == 55 && *(*(gs.g + 1) + 2) == 55, "member rows are 55");

    Assert(gm[2] - gm[0] == 8, "row difference is 8");
    Assert(&gm[2][3] - gm[1] == 7, "mixed difference is 7");
    Assert(&gm[2][3] - &gm[1][1] == 6, "element difference is 6");

    row = gm[1];
    row += 2;
    Assert(*row == 12, "loaded pointer += 2 reads 12");
    Assert(sizeof(gm[2]) == 8 && sizeof(*(gm + 1)) == 8, "sizeof a row stays 8");
}

int suite_ptrrow(void)
{
    suite_setup("Pointer arithmetic on a row");
    suite_add_test(test_rows);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_ptrrow());
}
