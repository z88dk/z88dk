/* An array bound shall not be negative. */
void f(void)
{
    int a[-3];

    (void)a;
}
