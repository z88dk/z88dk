/* [[nodiscard]] and [[deprecated]] diagnostics; the Makefile rule counts them */
[[nodiscard]] int a(int x);
[[nodiscard("check it")]] int b(void);
[[deprecated]] int old1(void);
[[deprecated("use new2")]] int old2(void);
int c(void) [[deprecated("after")]];
[[deprecated("var")]] int gold;
int plain(void);

void t(void)
{
    int r;
    a(1);              /* warn */
    b();               /* warn */
    (void)a(2);
    r = a(3);
    plain();
    old1();            /* warn */
    old2();            /* warn */
    c();               /* warn */
    gold = 1;          /* warn */
    r = gold;          /* warn */
    r += old1();       /* warn */
    (void)r;
}
