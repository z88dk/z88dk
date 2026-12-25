#include "test.h"

/* A file-scope tentative array takes a later size, including a size that
   arrives from its initialiser. A lone tentative array is one element.
   sizeof of an array that is still incomplete at the expression stays an
   error: the one-element size is applied after the translation unit. */

int arr[];
int arr[] = { 1, 2, 3 };

int c[];
int c[4];

int d[3] = { 7, 8, 9 };
int d[];

extern int e[3];
int e[];

int f[];
extern int f[2];

extern int g[];
int g[];

int twice[];
int twice[];

int lone[];

int row[][3];

extern int defined[];
int defined[3] = { 4, 5, 6 };

static int h[];
static int h[2] = { 4, 5 };

void test_tentarr(void)
{
    Assert(sizeof(arr) == 3 * sizeof(int), "initializer completes the array");
    Assert(arr[0] == 1 && arr[1] == 2 && arr[2] == 3, "initializer values");
    Assert(sizeof(c) == 4 * sizeof(int), "later bound completes the array");
    Assert(sizeof(d) == 3 * sizeof(int), "tentative does not shrink a definition");
    Assert(d[0] == 7 && d[1] == 8 && d[2] == 9, "definition values stay");
    Assert(sizeof(e) == 3 * sizeof(int), "extern complete type stays");
    e[0] = 1;
    e[1] = 2;
    e[2] = 3;
    Assert(e[2] == 3, "extern then tentative is a definition");
    Assert(sizeof(f) == 2 * sizeof(int), "later extern bound completes the array");
    g[0] = 5;
    Assert(g[0] == 5, "extern tentative then tentative is one element");
    twice[0] = 5;
    Assert(twice[0] == 5, "two tentatives are one element");
    lone[0] = 5;
    Assert(lone[0] == 5, "tentative array is one element");
    row[0][2] = 9;
    Assert(row[0][2] == 9, "tentative array of arrays is one row");
    Assert(sizeof(defined) == 3 * sizeof(int), "extern then definition");
    Assert(defined[0] == 4 && defined[2] == 6, "extern then definition values");
    Assert(sizeof(h) == 2 * sizeof(int), "static completed by a later definition");
    Assert(h[0] == 4 && h[1] == 5, "static later definition values");
}

int suite_tentarr(void)
{
    suite_setup("Tentative arrays");
    suite_add_test(test_tentarr);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_tentarr());
}
