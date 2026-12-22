struct S;
extern struct S *p;
int main(void)
{
    return (int)sizeof(*(p));
}
