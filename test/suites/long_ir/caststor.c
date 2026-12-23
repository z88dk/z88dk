/* A storage class before the type of a compound literal is kept.
   A plain cast is unchanged. */
static int param_bound(int a[static 3])
{
    return a[0] + a[2];
}

static int reg_after(int register x)
{
    return x;
}

int main(void)
{
    int x = (int)1;
    int *p = &(static int){5};
    int static s = 3;
    int v[3];

    v[0] = 1;
    v[2] = 4;
    if (x != 1) return 1;
    if (*p != 5) return 2;
    if (s != 3) return 3;
    if ((const int)4 != 4) return 4;
    if (sizeof(int) != 2) return 5;
    if (sizeof(int[3]) != 6) return 6;
    if (param_bound(v) != 5) return 7;
    if (sizeof(char (*)(int)) != 2) return 8;
    if (sizeof(char (*)(register int)) != 2) return 9;
    if (sizeof(char (*)(int register)) != 2) return 10;
    if (reg_after(6) != 6) return 11;
    return 0;
}
