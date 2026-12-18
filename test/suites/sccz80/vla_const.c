/* const int is not an integer constant expression. */
void f(void)
{
    const int n = 4;
    int a[n];

    (void)a;
}
