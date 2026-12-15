/* Automatic string casts: a local, an array element, and a struct element. */

struct P { char *s; };

int scalar(void)
{
    char *s = (char[])"x";

    return s[0];
}

int element(void)
{
    char *a[1] = { (char[])"x" };

    return a[0][0];
}

int field(void)
{
    struct P p = { (char[])"x" };

    return p.s[0];
}
