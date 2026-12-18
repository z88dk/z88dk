/* sizeof of a variable length array type. */
int n;

int f(void)
{
    return (int)sizeof(int[n]);
}
