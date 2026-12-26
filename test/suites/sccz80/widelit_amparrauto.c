/* An automatic pointer to an array is not this address. */
void f(void)
{
    int (*pa)[3] = &L"AB";
}
