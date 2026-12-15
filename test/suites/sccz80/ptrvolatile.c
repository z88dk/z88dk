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

void cptr(int *const c)
{
    (void)c;
}

void cpointee(const int *d)
{
    (void)d;
}

void bracket(int b[const 2])
{
    (void)b;
}
