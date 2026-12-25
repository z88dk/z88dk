/* A second prototype writes leading __FASTCALL__. The earlier
   declaration is kept. The call returns 30. */

static volatile int A = 3;

int g(int a);
int __FASTCALL__ g(int a);

int g(int a)
{
    return a * 10;
}

int main(void)
{
    volatile unsigned can = 0x5a5a;
    int r;

    r = g(A);
    if (can != 0x5a5a)
        return 99;
    if (r != 30)
        return 1;
    return 0;
}
