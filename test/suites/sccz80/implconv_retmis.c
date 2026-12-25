/* Implicit int call, then a char definition. The type error stands.
   There is no calling-convention warning. */

static int early(void)
{
    return g(3, 4);
}

char g(int a, int b) __stdc
{
    return a * 10 + b;
}

int main(void)
{
    return early();
}
