void vol(int *volatile p)
{
    p = 0;
}

void both(int *const volatile q)
{
    (void)q;
}

void rev(int *volatile const r)
{
    (void)r;
}

void prefix(volatile int *s)
{
    *s = 1;
}
