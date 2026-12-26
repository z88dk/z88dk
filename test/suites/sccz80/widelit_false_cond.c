/* A cast on the other arm does not convert the wide string. */
void f(void)
{
    char *p = 0 ? (char *)0 : L"AB";
}
