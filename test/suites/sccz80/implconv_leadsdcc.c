/* Prototype __stdc, then a definition with __z88dk_sdccdecl.
   The declaration is used. Char parameters stay the declaration size.
   The call returns 34. */

static volatile unsigned char A = 3;
static volatile unsigned char B = 4;

int g(unsigned char a, unsigned char b) __stdc;

int g(unsigned char a, unsigned char b) __z88dk_sdccdecl
{
    return a * 10 + b;
}

int main(void)
{
    volatile unsigned can = 0x5a5a;
    int r;

    r = g(A, B);
    if (can != 0x5a5a)
        return 99;
    if (r != 34)
        return 1;
    return 0;
}
