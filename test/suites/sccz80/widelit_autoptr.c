/* An automatic char pointer is not a wide string. */
void f(void)
{
    char *p = L"ab";
}
