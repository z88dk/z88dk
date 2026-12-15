/* Bracket static and cvr-qualifiers that are not a parameter's outermost array,
   and assignment through the const the brackets put on the pointer. */

int n;

void local_static(void)
{
    int a[static 3];

    (void)a;
}

void inner(int a[3][static 4])
{
    (void)a;
}

void pointed(int (*a)[static 3])
{
    (void)a;
}

void star(int a[*])
{
    (void)a;
}

void static_star(int a[static *])
{
    (void)a;
}

void nosize(int a[static])
{
    (void)a;
}

void vla(int a[static n])
{
    (void)a;
}

void assign_ptr(int b[const 2])
{
    b = 0;
}

void assign_both(int b[static const 3])
{
    b = 0;
}

int krbad(a)
int a[const 2];
{
    a = 0;
    return a[0];
}
