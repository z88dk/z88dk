/* Cast to a pointer to a variable length array. */
int n;

int f(void *p)
{
    return ((int (*)[n])p)[0][0];
}
