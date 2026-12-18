/* A floating constant is not an integer constant expression. */
void f(void)
{
    int a[3.5];

    (void)a;
}
