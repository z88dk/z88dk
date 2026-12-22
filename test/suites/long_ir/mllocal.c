/* A local initialiser may put its closing brace on the next line, including
   after a negative or a constant expression. A call in that list still runs. */
static int id(int x) { return x; }
static int gval;

static int g[2] = {
    9,
    -10
};

int main(void)
{
    int a[3] = {
        1,
        -2,
        1 + 2
    };
    int b[2] = {
        id(3),
        id(4)
    };
    int c[2] = { 5, -6 };
    struct { int x; int y; } s = {
        -7,
        8
    };
    int t[2] = {
        1 ? 2 : 3
    };
    int land[2] = {
        1 && 2
    };
    int lor[2] = {
        1 || 0
    };
    int com[2] = {
        (1, 2)
    };
    int *p[2] = {
        &gval
    };
    struct { int *q; } sp = {
        &gval
    };
    int ts[2] = { 1 ? 2 : 3 };
    int lands[2] = { 1 && 2 };
    int lors[2] = { 1 || 0 };
    int *ps[2] = { &gval };

    if (g[0] != 9 || g[1] != -10)
        return 1;
    if (a[0] != 1 || a[1] != -2 || a[2] != 3)
        return 2;
    if (b[0] != 3 || b[1] != 4)
        return 3;
    if (c[0] != 5 || c[1] != -6)
        return 4;
    if (s.x != -7 || s.y != 8)
        return 5;
    if (t[0] != 2 || t[1] != 0)
        return 6;
    if (land[0] != 1 || land[1] != 0)
        return 7;
    if (lor[0] != 1 || lor[1] != 0)
        return 8;
    if (com[0] != 2 || com[1] != 0)
        return 9;
    if (p[0] != &gval || p[1] != 0)
        return 10;
    if (sp.q != &gval)
        return 11;
    if (ts[0] != 2 || lands[0] != 1 || lors[0] != 1 || ps[0] != &gval)
        return 12;
    return 0;
}
