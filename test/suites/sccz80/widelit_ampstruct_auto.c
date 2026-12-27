/* An automatic pointer to a 2-byte struct is not this address. */
struct S2 { char a; char b; };
void f(void)
{
    struct S2 *p = &L"AB";
}
