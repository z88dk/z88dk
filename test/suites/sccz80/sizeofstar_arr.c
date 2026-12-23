extern int (*q)[];
int main(void)
{
    return (int)sizeof *q;
}
