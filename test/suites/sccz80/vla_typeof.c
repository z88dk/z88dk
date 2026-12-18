/* typeof of a variably modified type. */
int n;

void f(void)
{
    typeof(int[n]) *p;

    (void)p;
}
