int abcde(void)
{
    return sizeof(__func__) == 6;
}

int x = sizeof(__func__);
