/* int a[n] in a parameter list. The name of n is in scope. */
int f(int n, int a[n])
{
    return a[0];
}
