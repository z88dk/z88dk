/* Indirect calls push in the callee's order. (3,4) returns 34 (a*10+b).
   (1,2,3) returns 123. A swapped push returns 43 or 321.
   (*pp)(), a __z88dk_sdccdecl char, and a fastcall under the
   right-to-left default are separate bugs and are not in this file. */

static volatile int A = 3;
static volatile int B = 4;
static volatile int C = 1;
static volatile int D = 2;
static volatile int E = 3;

static int plain(int a, int b) { return a * 10 + b; }
static int smallc(int a, int b) __smallc { return a * 10 + b; }
static int stdc(int a, int b) __stdc { return a * 10 + b; }
static int callee(int a, int b) __z88dk_callee { return a * 10 + b; }
static int fast(int a, int b) __z88dk_fastcall { return a * 10 + b; }
static int sdcc(int a, int b) __z88dk_sdccdecl { return a * 10 + b; }
static int stdc3(int a, int b, int c) __stdc { return a * 100 + b * 10 + c; }
static int stdc_va(int a, int b, ...) __stdc { return a * 10 + b; }

static int kr(a, b) __stdc
int a;
int b;
{
    return a * 10 + b;
}

static int (*p_plain)(int, int) = plain;
static int (*p_smallc)(int, int) __smallc = smallc;
static int (*p_stdc)(int, int) __stdc = stdc;
static int (*p_callee)(int, int) __z88dk_callee = callee;
static int (*p_fast)(int, int) __z88dk_fastcall = fast;
static int (*p_sdcc)(int, int) __z88dk_sdccdecl = sdcc;
static int (*p_stdc3)(int, int, int) __stdc = stdc3;
static int (*p_va)(int, int, ...) __stdc = stdc_va;
static int (*p_kr)(int, int) __stdc = kr;

static int pix(int x, int y) { return x * 10 + y; }
static int pix_smallc(int x, int y) __smallc { return x * 10 + y; }

static int draw(int x, int y, int (*pixel)(int, int)) __stdc
{
    return pixel(x, y);
}

static int draw_smallc(int x, int y, int (*pixel)(int, int) __smallc) __stdc
{
    return pixel(x, y);
}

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
    e = pair(callee(A, B), p_callee(A, B), (*p_callee)(A, B), 3);
    if (e)
        return e;
    e = pair(fast(A, B), p_fast(A, B), (*p_fast)(A, B), 4);
    if (e)
        return e;
    e = pair(stdc(A, B), p_stdc(A, B), (*p_stdc)(A, B), 5);
    if (e)
        return e;
    if ((0, stdc)(A, B) != 34)
        return 6;
    if ((*&stdc)(A, B) != 34)
        return 7;
    e = pair(kr(A, B), p_kr(A, B), (*p_kr)(A, B), 8);
    if (e)
        return e;
    e = pair(stdc_va(A, B), p_va(A, B), (*p_va)(A, B), 9);
    if (e)
        return e;
    if (stdc3(C, D, E) != 123 || p_stdc3(C, D, E) != 123 || (*p_stdc3)(C, D, E) != 123)
        return 10;
    e = pair(sdcc(A, B), p_sdcc(A, B), (*p_sdcc)(A, B), 11);
    if (e)
        return e;
    if (draw(A, B, pix) != 34)
        return 12;
    if (draw_smallc(A, B, pix_smallc) != 34)
        return 13;
    return 0;
}
