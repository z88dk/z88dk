/* One incomplete-array cast is one diagnostic, including a nested call. */

int g(int x)
{
    return x;
}

int h(int a, int b)
{
    return a + b;
}

int once(void)
{
    return g((int[])0);
}

int nested(void)
{
    return g(g((int[])0));
}

int pair(void)
{
    return h(g((int[])0), g((int[])1));
}
