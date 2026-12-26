/* A cast inside sizeof does not convert the wide string. */
void f(void)
{
    char *p = L"AB" + sizeof((char *)0);
}
