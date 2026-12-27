/* An automatic pointer to char[2] is not this address. */
void f(void)
{
    char (*p)[2] = &L"AB";
}
