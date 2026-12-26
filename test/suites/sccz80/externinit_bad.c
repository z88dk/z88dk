/* A block-scope extern must not have an initialiser. */
int main(void)
{
    extern int x = 1;
    return x;
}
