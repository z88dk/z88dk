/* __func__ is const: a store into it is an error. */
void f(void)
{
    __func__[0] = 'x';
}
