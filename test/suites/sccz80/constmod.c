/* Each store into a const object must be diagnosed. */

const int g = 1;

void local_int(void)
{
    const int x = 1;

    x = 2;
}

void local_long(void)
{
    const long w = 1;

    w = 2;
}

void ptr_const(int *const p)
{
    p = 0;
}

void pointee(const int *p)
{
    *p = 1;
}

void element(const int a[2])
{
    a[0] = 1;
}

void global_obj(void)
{
    g = 2;
}

void postinc(void)
{
    const int x = 1;

    x++;
}
