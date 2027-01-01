/* An assignment operator whose value is used, mostly as a condition.
 *
 *  - sar_*   a right shift of a signed char keeps the sign, by a constant and
 *            by a variable, for a local, a global and through a pointer
 *  - shr_*   the unsigned one; the count must not replace the result (Z80N)
 *  - mul_*   `if (*p *= k)`: the product is stored and then tested
 *  - long_*  `if (l >>= 1)` on a copy of a parameter
 *  - step_*  `r ^= a; r += b;` with r in an index register
 *  - keep_*  a byte variable in a register survives a shift by a variable
 */
#include "test.h"

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned int u16;
typedef unsigned long u32;

s8 gs;
u8 gu, arr[3];

int sar_const(s8 v) { v >>= 1; return v; }
int sar_var(s8 v, u8 n) { v >>= n; return v; }
int sar_cond(s8 v) { int r = 5; if (v >>= 3) r = 9; return r + v; }
int sar_global(u8 n) { gs >>= n; return gs; }
int sar_deref(s8 *p, u8 n) { *p >>= n; return *p; }
int shr_var(u8 v, u8 n) { v >>= n; return v; }
int shr_all(u8 v) { int r = 5; if (v >>= 8) r = 9; return r + v; }
int shl_all(u8 v) { int r = 5; if (v <<= 8) r = 9; return r + v; }
int sar_all(s8 v) { v >>= 8; return v; }
int shr_global(u8 n) { int r = 5; if (gu >>= n) r = 9; return r + gu; }

u32 mul_const(u8 v, u8 n, u8 i)
{
    int r = 5;
    u8 *p = &arr[i];

    *p = v;
    if (*p *= 3)
        r = 9;
    r += *p *= 3;
    return (u32)*p + ((u32)r << 16);
}

u32 mul_var(u8 v, u8 n, u8 i)
{
    int r = 5;

    arr[i] = v;
    if (arr[i] *= n)
        r = 9;
    r += arr[i] *= n;
    return (u32)arr[i] + ((u32)r << 16);
}

u32 long_shr(u32 v)
{
    int r = 5;
    u32 l = v;

    if (l >>= 1)
        r = 9;
    r += (int)(l >>= 1);
    return l + ((u32)r << 16);
}

u32 long_shl(u32 v)
{
    int r = 5;
    u32 l = v;

    if (l <<= 1)
        r = 9;
    r += (int)(l <<= 1);
    return l + ((u32)r << 16);
}

int keep_bytes(u8 v, u8 n, u8 k)
{
    u8 a = v ^ k, i, t = 0;
    u16 q = 0x8421;

    for (i = 0; i < 3; i++) {
        t += a;
        q = q >> (n & 3);
        a ^= (u8)q;
    }
    return t + a + i;
}

u16 words[8], start;
u8 gate;

u8 pass(u8 v) { return v; }

u16 step_index(u8 c, u8 d, u16 v)
{
    u8 n = 0, i = 3;
    u16 y = gate;
    u16 r = start;

    n = 4;
    while (n-- && (--i || !(y & 4)))
        r += words[c & 7];
    start = words[c & 7];
    r ^= ((!d || (pass(gate) & 1)) || (y > 1u || (v & 0x80))) ? v + y : c;
    r += y;
    return r + n * 3 + y + i;
}

void test_sar(void)
{
    static s8 v;

    assertEqual(sar_const(-86), -43);
    assertEqual(sar_const(86), 43);
    assertEqual(sar_var(-86, 2), -22);
    assertEqual(sar_var(-86, 0), -86);
    assertEqual(sar_var(-1, 7), -1);
    assertEqual(sar_cond(-128), -7);
    assertEqual(sar_cond(3), 5);
    gs = -128;
    assertEqual(sar_global(2), -32);
    assertEqual(sar_global(4), -2);
    v = -5;
    assertEqual(sar_deref(&v, 1), -3);
    assertEqual(v, -3);
}

void test_shr(void)
{
    assertEqual(shr_var(200, 2), 50);
    assertEqual(shr_var(200, 0), 200);
    assertEqual(shr_all(200), 5);
    assertEqual(shl_all(200), 5);
    assertEqual(sar_all(-86), -1);
    assertEqual(sar_all(86), 0);
    gu = 77;
    assertEqual(shr_global(2), 28);
    assertEqual(gu, 19);
    assertEqual(shr_global(5), 5);
}

void test_mul(void)
{
    assertEqual(mul_const(1, 2, 1) == 9UL + (18UL << 16), 1);
    assertEqual(mul_const(0, 2, 1) == 5UL << 16, 1);
    assertEqual(mul_var(3, 2, 1) == 12UL + (21UL << 16), 1);
    assertEqual(mul_var(0, 2, 1) == 5UL << 16, 1);
}

void test_long(void)
{
    assertEqual(long_shr(0x10000UL) == 0x4000UL + (0x4009UL << 16), 1);
    assertEqual(long_shr(1UL) == 5UL << 16, 1);
    assertEqual(long_shl(1UL) == 4UL + (13UL << 16), 1);
    assertEqual(long_shl(0UL) == 5UL << 16, 1);
}

void test_keep(void)
{
    gate = 9;
    start = 1000;
    words[1] = 77;
    assertEqual(step_index(1, 2, 300), 2103);
    assertEqual(start, 77);
    assertEqual(keep_bytes(5, 1, 3), 215);
    assertEqual(keep_bytes(5, 0, 3), 93);
}

int main(int argc, char *argv[])
{
    suite_setup("80cc assignment operators as values");
    suite_add_test(test_sar);
    suite_add_test(test_shr);
    suite_add_test(test_mul);
    suite_add_test(test_long);
    suite_add_test(test_keep);
    return suite_run();
}
