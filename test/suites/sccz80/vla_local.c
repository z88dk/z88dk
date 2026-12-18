/* A block-scope array with a non-constant bound. */
int n;

int f(void)
{
    int a[n];

    return a[0];
}
