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
    return 0;
}
