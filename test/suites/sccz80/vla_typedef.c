/* typedef of a variable length array. */
int n;

void f(void)
{
    typedef int A[n];
    A *p;

    (void)p;
}
