/* A constant outer bound does not save an inner variable length. */
int n;

void f(void)
{
    int a[3][n];

    (void)a;
}
