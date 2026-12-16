/* N3346: a structure is assigned from one of a compatible type only. */
struct point { int x, y; };
struct other { int x, y; };

int mismatch(void)
{
    struct other o = { 1, 2 };
    struct point p;

    p = o;
    return p.x;
}
