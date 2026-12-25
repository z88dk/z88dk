/* Prototype, then a definition, for each convention keyword.
   An omitted keyword on the definition keeps the prototype.
   Each agreeing call returns 34. p_fast takes one argument and returns 30. */

int p_plain(int a, int b);
int p_plain(int a, int b) { return a * 10 + b; }
int p_smallc(int a, int b) __smallc;
int p_smallc(int a, int b) __smallc { return a * 10 + b; }
int p_stdc(int a, int b) __stdc;
int p_stdc(int a, int b) __stdc { return a * 10 + b; }
int p_callee(int a, int b) __z88dk_callee;
int p_callee(int a, int b) __z88dk_callee { return a * 10 + b; }
int p_fast(int a) __z88dk_fastcall;
int p_fast(int a) __z88dk_fastcall { return a * 10; }
int p_sdcc(int a, int b) __z88dk_sdccdecl;
int p_sdcc(int a, int b) __z88dk_sdccdecl { return a * 10 + b; }
int p_omit(int a, int b) __stdc;
int p_omit(int a, int b) { return a * 10 + b; }

static volatile int A = 3;
static volatile int B = 4;

int main(void)
{
    if (p_plain(A, B) != 34)
        return 1;
    if (p_smallc(A, B) != 34)
        return 2;
    if (p_stdc(A, B) != 34)
        return 3;
    if (p_callee(A, B) != 34)
        return 4;
    if (p_fast(A) != 30)
        return 5;
    if (p_sdcc(A, B) != 34)
        return 6;
    if (p_omit(A, B) != 34)
        return 7;
    return 0;
}
