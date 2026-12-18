/* A variably modified type in a _Generic association. */
int n;

int f(void)
{
    return _Generic(0, int (*)[n]: 1, default: 0);
}
