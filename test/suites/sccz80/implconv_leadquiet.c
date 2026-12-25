/* Leading __SAVEFRAME__ and __LIB__ are not calling conventions.
   Each definition keeps the __stdc prototype. Both calls return 34. */

static volatile int A = 3;
static volatile int B = 4;

int g(int a, int b) __stdc;

int __SAVEFRAME__ g(int a, int b)
{
    return a * 10 + b;
}

int h(int a, int b) __stdc;

int __LIB__ h(int a, int b)
{
    return a * 10 + b;
}

int main(void)
{
    volatile unsigned can = 0x5a5a;

    if (g(A, B) != 34 || can != 0x5a5a)
        return 1;
    if (h(A, B) != 34 || can != 0x5a5a)
        return 2;
    return 0;
}
