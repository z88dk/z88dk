struct S { int x; int a[2]; };
union U { int x; char c[2]; };

void f_sx(void)
{
    const struct S s = {1, {2, 3}};

    s.x = 4;
}

void f_sa(void)
{
    const struct S s = {1, {2, 3}};

    s.a[0] = 4;
}

void f_inc(void)
{
    const struct S s = {1, {2, 3}};

    s.x++;
}

void f_ux(void)
{
    const union U u = {1};

    u.x = 2;
}

void f_deref(void)
{
    const struct S s = {1, {2, 3}};
    const struct S *p = &s;

    (*p).x = 4;
}

void f_arrow(void)
{
    const struct S s = {1, {2, 3}};
    const struct S *p = &s;

    p->x = 4;
}

void f_arr(void)
{
    const struct S arr[1] = {{1, {2, 3}}};

    arr[0].x = 2;
}

void f_arrow_arr(void)
{
    const struct S s = {1, {2, 3}};
    const struct S *p = &s;

    p->a[0] = 4;
}

void f_pele(void)
{
    struct S s = {1, {2, 3}};
    const struct S *p = &s;

    (*p).a[1] = 2;
}

void f_whole(void)
{
    const struct S s = {1, {2, 3}};
    struct S t;

    s = t;
}

