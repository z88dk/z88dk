/* Parameter whose type is a pointer to a variable length array. */
int f(int n, int (*a)[n])
{
    return (*a)[0];
}
