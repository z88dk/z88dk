/* A function-static address is not a constant initialiser. The brace
   must diagnose that, the same as the unbraced form, and must not crash. */
struct S { int x; };

int f(void)
{
    static struct S s = { 5 };
    static struct S *p = { &s };

    return p->x;
}
