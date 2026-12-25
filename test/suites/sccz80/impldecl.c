/* f(); declares int f() and does not define it. test_impldecl greps
   the assembly: GLOBAL _f, and no ._f label. */
f();

int main(void)
{
    return 0;
}
