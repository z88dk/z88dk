/* N3346: the initialisations that are valid must still build. */
struct point { int x, y; };
typedef struct point pt_t;
typedef struct { int a; } anon_t;
struct wrap { struct point in; struct point arr[2]; };

struct point mk(void);

static char text[] = { "fine" };
static unsigned char utext[] = "fine";
static signed char stext[4] = "abc";
static const char ctext[] = "const";

int copy(struct wrap *w, const struct point *cp, pt_t t)
{
    struct point a = mk();
    struct point b = a;
    pt_t c = a;
    struct point d = t;
    struct point e = w->in;
    struct point f = w->arr[1];
    struct point g = *cp;
    anon_t n1 = { 1 };
    anon_t n2 = n1;
    const struct point i = a;

    a = b;
    a = mk();
    a = t;
    a = *cp;
    a = w->arr[0];
    w->in = c;
    n1 = n2;

    return b.x + c.x + d.x + e.x + f.x + g.x + n2.a + i.x + text[0] + utext[0] + stext[0] + ctext[0];
}

int main(void)
{
    return 0;
}
