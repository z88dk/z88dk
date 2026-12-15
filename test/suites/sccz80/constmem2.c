struct C { const int x; int y; };
struct P { char *p; };
char buf[2];

void f_cmember(void)
{
    struct C c;

    c.x = 1;
    c.y = 2;
}

void f_reseat(void)
{
    const struct P s = { buf };

    s.p = buf;
}
