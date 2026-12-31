/* Invalid C. The member expression is reached with a null symbol.
   The compiler must report the errors and must not dereference that
   symbol. The null load is a sanitizer finding; these messages are
   what the ordinary compiler prints. */
struct S { int m1; };
struct S gt };
void f(int x)
{
    struct S *pp[2];
    pp[1] = &gt;
    x = pp[0]->m1 + pp[1]->m2;
}
