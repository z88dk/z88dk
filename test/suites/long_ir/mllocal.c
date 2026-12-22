/* A local initialiser may put its closing brace on the next line, including
   after a negative or a constant expression. A call in that list still runs. */
static int id(int x) { return x; }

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
    return 0;
}
