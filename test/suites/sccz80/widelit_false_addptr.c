/* A cast of 0 does not convert the wide string added to it. */
void f(void)
{
    char *p = (char *)0 + L"AB";
}
