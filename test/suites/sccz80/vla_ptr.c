/* Pointer to a variable length array. */
int n;

int f(void)
{
    int (*p)[n];

    return (int)sizeof p;
}
