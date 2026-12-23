/* A storage class may follow a type or a qualifier, on a later line too.
   unsigned const int is one type. A typedef name may be followed by static. */
typedef int word;

unsigned const int u = 1;
int
static vg = 3;
int const
static vh = 4;
word static ws = 5;
const word static wc = 6;

int static sg = 7;
extern int eg = 2;
int gseen = 12;
unsigned const int static ul = 8;

static int sized(int a[static 3])
{
    return a[0];
}

struct Slate { int x; };
int e1 = 11, e2 = 13;

/* The storage class is not the first token, so it is applied by the
   declarator list rather than by a leading typedef or extern. */
static int typedef_same(void)
{
    struct Slate typedef T, U;
    T a;
    U b;

    a.x = 1;
    b.x = 2;
    if (sizeof(T) != sizeof(struct Slate) || sizeof(U) != sizeof(struct Slate))
        return 1;
    if (a.x + b.x != 3)
        return 1;
    return 0;
}

static int typedef_nl(void)
{
    struct Slate
    typedef Tn, Un;
    Tn a;
    Un b;

    a.x = 1;
    b.x = 2;
    if (sizeof(Tn) != sizeof(struct Slate) || sizeof(Un) != sizeof(struct Slate))
        return 1;
    if (a.x + b.x != 3)
        return 1;
    return 0;
}

static int extern_same(void)
{
    int extern e1, e2;

    if (e1 != 11 || e2 != 13)
        return 1;
    return 0;
}

static int extern_nl(void)
{
    int
    extern e1, e2;

    if (e1 != 11 || e2 != 13)
        return 1;
    return 0;
}

static int typedef_sameline(void)
{
    int typedef Ts, Us;
    Ts a = 4;
    Us b = 5;

    if (a + b != 9)
        return 1;
    return 0;
}

/* Both names keep the static. The second call sees both increments. */
static int comma_static_sum(void)
{
    int
    static sx = 1, sy = 10;

    sx++;
    sy++;
    return sx + sy;
}

static int single_names(void)
{
    struct Slate typedef Only;
    struct Slate
    typedef OnlyN;
    int extern e1;
    int
    extern e2;
    int static s1 = 8;
    int
    static s2 = 9;
    Only o;
    OnlyN n;

    o.x = 4;
    n.x = 6;
    if (sizeof(Only) != sizeof(struct Slate) || sizeof(OnlyN) != sizeof(struct Slate))
        return 1;
    if (o.x + n.x + e1 + e2 + s1 + s2 != 51)
        return 1;
    return 0;
}

int main(void)
{
    int
    const
    static vx = 7;
    word static lx = 8;
    unsigned const word uw = 9;
    int typedef T;
    T tv = 10;
    int extern gseen;
    int buf[3];

    buf[0] = 11;
    if (u != 1 || vg != 3 || vh != 4 || ws != 5 || wc != 6)
        return 1;
    if (vx != 7 || lx != 8 || uw != 9)
        return 2;
    if (sg != 7 || eg != 2 || ul != 8 || tv != 10 || gseen != 12)
        return 3;
    if (sized(buf) != 11)
        return 4;
    if (typedef_same())
        return 5;
    if (typedef_nl())
        return 6;
    if (extern_same())
        return 7;
    if (extern_nl())
        return 8;
    if (typedef_sameline())
        return 9;
    if (comma_static_sum() != 13)
        return 10;
    if (comma_static_sum() != 15)
        return 11;
    if (single_names())
        return 12;
    return 0;
}
