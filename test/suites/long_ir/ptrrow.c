/* Pointer arithmetic on array elements, rows and members.
     - `m[i] + n` on a row of a 2D array stepped by n bytes
     - `*(m + i)` is a row: it was loaded as a value
     - `&a[3] - &a[1]` was 0, as it was divided by the size of the whole array */
#include "test.h"

struct S { int x; int v[4]; long w[3]; int g[2][3]; char t[3][5]; };

int a[8];
long l[5];
char c[9];
int m[3][4];
long cube[2][3][4];
struct S s[4], *sp = s;

static int at(int p[][4], int i, int j) { return *(*(p + i) + j); }
static int mix(int (*p)[4]) { return (*p)[2] + *(*p + 1) + **p; }
static int sum(int *p, int n) { int r = 0; while (n--) r += *p++; return r; }

static void fill(void)
{
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 4; j++) {
            m[i][j] = i * 10 + j;
            cube[1][i][j] = i * 100L + j;
        }
    for (i = 0; i < 2; i++)
        for (j = 0; j < 3; j++) s[0].g[i][j] = 50 + i * 3 + j;
    s[0].t[1][2] = 'q';
}

static void test_rows(void)
{
    int k = 2, n = 3, loc[3][4];
    int (*pp)[4] = m;
    int (*all)[3][4] = &m;

    fill();
    Assert(*(m[2] + 3) == 23 && *(m[k] + 3) == 23, "row + constant");
    Assert(*(m[k] + n) == 23 && *(n + m[k]) == 23, "row + variable");
    Assert(*(m[2] - 1) == 13 && 3 + m[2] == &m[2][3], "row - 1, constant + row");
    Assert(*(*(m + 2) + 3) == 23 && *(*(pp + k) + n) == 23, "dereferenced row");
    Assert(**(m + 1) == 10 && (*(m + 1))[2] == 12 && (*pp)[3] == 3, "first element");
    Assert((*all)[1][2] == 12 && *(*(*all + 1) + 3) == 13, "pointer to the array");
    Assert(at(m, 2, 1) == 21 && mix(m + 1) == 33 && sum(m[1] + 1, 2) == 23, "arguments");
    Assert(*(*(*(cube + 1) + 2) + 3) == 203L && *(cube[1][k] + n) == 203L, "three dimensions");
    Assert(*(sp->g[1] + 2) == 55 && *(*(s[0].g + 1) + 1) == 54, "member rows");
    Assert(*(sp->t[1] + 2) == 'q' && *(*(sp->t + 1) + 2) == 'q', "char rows");
    loc[1][2] = 7;
    *(m[1] + 2) = 77;
    *(loc[k - 1] + 2) += 5;
    Assert(m[1][2] == 77 && loc[1][2] == 12, "stores");
    Assert(sizeof(*pp) == 8 && sizeof(m[1]) == 8 && sizeof(*(m + 1)) == 8, "sizeof a row");
    pp++;
    Assert(**pp == 10 && *(*pp++ + 1) == 11 && **pp == 20, "stepped pointer");
}

static void test_differences(void)
{
    int i = 1, *p = a, loc[8];
    struct S *q = &s[1], ls;

    Assert(&a[3] - &a[1] == 2 && &a[5] - a == 5, "elements");
    Assert(&a[i + 2] - &a[i] == 2 && &p[4] - &p[1] == 3, "variable index");
    Assert(&l[4] - &l[1] == 3 && &c[7] - &c[2] == 5, "long and char");
    Assert(&s[3] - &s[1] == 2 && &s[2] - s == 2, "structs");
    Assert(&loc[6] - &loc[2] == 4 && &a[5] - p == 5 && p - &a[2] == -2, "locals and pointers");
    Assert(&s[1].v[3] - &s[1].v[1] == 2 && &sp->v[3] - sp->v == 3, "members");
    Assert((s[1].v + 2) - s[1].v == 2 && (ls.w + 2) - ls.w == 2, "member sums");
    Assert(s[i].v - &s[i].v[3] == -3 && &q->w[2] - q->w == 2, "backwards");
    Assert(&m[2][3] - &m[1][1] == 6 && &m[2][3] - m[1] == 7, "across rows");
    Assert(m[2] - m[0] == 8 && *(m + 2) - *m == 8, "rows");
    Assert(cube[1] - cube[0] == 3 && (sp->g + 1) - sp->g == 1, "rows of rows");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Pointer arithmetic on rows and elements");
    suite_add_test(test_rows);
    suite_add_test(test_differences);
    return suite_run();
}
