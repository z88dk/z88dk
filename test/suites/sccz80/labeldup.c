/* Two definitions of one label in one function. */
int twice(void)
{
twice:
    return 1;
twice:
    return 2;
}
