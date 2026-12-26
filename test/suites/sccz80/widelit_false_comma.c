/* A cast on the discarded operand does not convert the wide string. */
void f(void)
{
    char *p = ((char *)0, L"AB");
}
