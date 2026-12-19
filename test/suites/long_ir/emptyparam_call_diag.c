/* C23: () means (void), so only the call that passes an argument to a function declared with () is diagnosed. */
int none();
int none2(void);

int bad(void)
{
    return none(1);
}

int fine(void)
{
    return none() + none2();
}

int main(void)
{
    return bad() + fine();
}
