/* A cast on another argument does not convert the wide string. */
int g(int x, char *p);

void f(void)
{
    char *p = g((int)(char *)0, L"AB") ? 0 : 0;
}
