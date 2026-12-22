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

int main(void)
{
    int
    const
    static vx = 7;
    word static lx = 8;
    unsigned const word uw = 9;

    if (u != 1 || vg != 3 || vh != 4 || ws != 5 || wc != 6)
        return 1;
    if (vx != 7 || lx != 8 || uw != 9)
        return 2;
    return 0;
}
