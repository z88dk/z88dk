/* Compiled with -set-r2l-by-default. An explicit __smallc stays
   left to right. __stdc and __z88dk_sdccdecl reverse once.
   Direct, p() and (*p)() each return 34 for (3,4). */

static volatile int A = 3;
static volatile int B = 4;

static int plain(int a, int b) { return a * 10 + b; }
static int smallc(int a, int b) __smallc { return a * 10 + b; }
static int stdc(int a, int b) __stdc { return a * 10 + b; }
static int sdcc(int a, int b) __z88dk_sdccdecl { return a * 10 + b; }

static int (*p_plain)(int, int) = plain;
static int (*p_smallc)(int, int) __smallc = smallc;
static int (*p_stdc)(int, int) __stdc = stdc;
static int (*p_sdcc)(int, int) __z88dk_sdccdecl = sdcc;

static int pair(int direct, int via, int star, int code)
{
    if (direct != 34 || via != 34 || star != 34)
        return code;
    return 0;
}

int main(void)
{
    int e;

    e = pair(plain(A, B), p_plain(A, B), (*p_plain)(A, B), 1);
    if (e)
        return e;
    e = pair(smallc(A, B), p_smallc(A, B), (*p_smallc)(A, B), 2);
    if (e)
        return e;
    e = pair(stdc(A, B), p_stdc(A, B), (*p_stdc)(A, B), 3);
    if (e)
        return e;
    e = pair(sdcc(A, B), p_sdcc(A, B), (*p_sdcc)(A, B), 4);
    if (e)
        return e;
    return 0;
}
