/* Division by a constant, plain and compound, against division by a variable. A constant
   above the range of the left side gives 0 and the value itself; a power of two is a shift
   or a mask; an unsigned char takes the unsigned routines. */
#include "test.h"

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned int u16;
typedef int s16;

#define NI __attribute__((noinline))

static long q1, r1, q2, r2;
static volatile int ks;
static volatile u16 ku;

NI void ub1(u8 v) { u8 a = v, b = v; q1 = v / (1); r1 = v % (1); a /= (1); b %= (1); q2 = a; r2 = b; }
NI void ub2(u8 v) { u8 a = v, b = v; q1 = v / (2); r1 = v % (2); a /= (2); b %= (2); q2 = a; r2 = b; }
NI void ub3(u8 v) { u8 a = v, b = v; q1 = v / (3); r1 = v % (3); a /= (3); b %= (3); q2 = a; r2 = b; }
NI void ub7(u8 v) { u8 a = v, b = v; q1 = v / (7); r1 = v % (7); a /= (7); b %= (7); q2 = a; r2 = b; }
NI void ub8(u8 v) { u8 a = v, b = v; q1 = v / (8); r1 = v % (8); a /= (8); b %= (8); q2 = a; r2 = b; }
NI void ub10(u8 v) { u8 a = v, b = v; q1 = v / (10); r1 = v % (10); a /= (10); b %= (10); q2 = a; r2 = b; }
NI void ub16(u8 v) { u8 a = v, b = v; q1 = v / (16); r1 = v % (16); a /= (16); b %= (16); q2 = a; r2 = b; }
NI void ub100(u8 v) { u8 a = v, b = v; q1 = v / (100); r1 = v % (100); a /= (100); b %= (100); q2 = a; r2 = b; }
NI void ub128(u8 v) { u8 a = v, b = v; q1 = v / (128); r1 = v % (128); a /= (128); b %= (128); q2 = a; r2 = b; }
NI void ub200(u8 v) { u8 a = v, b = v; q1 = v / (200); r1 = v % (200); a /= (200); b %= (200); q2 = a; r2 = b; }
NI void ub255(u8 v) { u8 a = v, b = v; q1 = v / (255); r1 = v % (255); a /= (255); b %= (255); q2 = a; r2 = b; }
NI void ub256(u8 v) { u8 a = v, b = v; q1 = v / (256); r1 = v % (256); a /= (256); b %= (256); q2 = a; r2 = b; }
NI void ub300(u8 v) { u8 a = v, b = v; q1 = v / (300); r1 = v % (300); a /= (300); b %= (300); q2 = a; r2 = b; }
NI void ub512(u8 v) { u8 a = v, b = v; q1 = v / (512); r1 = v % (512); a /= (512); b %= (512); q2 = a; r2 = b; }
NI void ub32767(u8 v) { u8 a = v, b = v; q1 = v / (32767); r1 = v % (32767); a /= (32767); b %= (32767); q2 = a; r2 = b; }
NI void sb1(s8 v) { s8 a = v, b = v; q1 = v / (1); r1 = v % (1); a /= (1); b %= (1); q2 = a; r2 = b; }
NI void sb2(s8 v) { s8 a = v, b = v; q1 = v / (2); r1 = v % (2); a /= (2); b %= (2); q2 = a; r2 = b; }
NI void sb8(s8 v) { s8 a = v, b = v; q1 = v / (8); r1 = v % (8); a /= (8); b %= (8); q2 = a; r2 = b; }
NI void sb10(s8 v) { s8 a = v, b = v; q1 = v / (10); r1 = v % (10); a /= (10); b %= (10); q2 = a; r2 = b; }
NI void sb64(s8 v) { s8 a = v, b = v; q1 = v / (64); r1 = v % (64); a /= (64); b %= (64); q2 = a; r2 = b; }
NI void sb127(s8 v) { s8 a = v, b = v; q1 = v / (127); r1 = v % (127); a /= (127); b %= (127); q2 = a; r2 = b; }
NI void sb128(s8 v) { s8 a = v, b = v; q1 = v / (128); r1 = v % (128); a /= (128); b %= (128); q2 = a; r2 = b; }
NI void sb129(s8 v) { s8 a = v, b = v; q1 = v / (129); r1 = v % (129); a /= (129); b %= (129); q2 = a; r2 = b; }
NI void sb300(s8 v) { s8 a = v, b = v; q1 = v / (300); r1 = v % (300); a /= (300); b %= (300); q2 = a; r2 = b; }
NI void sbm1(s8 v) { s8 a = v, b = v; q1 = v / (-1); r1 = v % (-1); a /= (-1); b %= (-1); q2 = a; r2 = b; }
NI void sbm8(s8 v) { s8 a = v, b = v; q1 = v / (-8); r1 = v % (-8); a /= (-8); b %= (-8); q2 = a; r2 = b; }
NI void sbm128(s8 v) { s8 a = v, b = v; q1 = v / (-128); r1 = v % (-128); a /= (-128); b %= (-128); q2 = a; r2 = b; }
NI void sbm129(s8 v) { s8 a = v, b = v; q1 = v / (-129); r1 = v % (-129); a /= (-129); b %= (-129); q2 = a; r2 = b; }
NI void uw1(u16 v) { u16 a = v, b = v; q1 = v / 1u; r1 = v % 1u; a /= 1u; b %= 1u; q2 = a; r2 = b; }
NI void uw8(u16 v) { u16 a = v, b = v; q1 = v / 8u; r1 = v % 8u; a /= 8u; b %= 8u; q2 = a; r2 = b; }
NI void uw10(u16 v) { u16 a = v, b = v; q1 = v / 10u; r1 = v % 10u; a /= 10u; b %= 10u; q2 = a; r2 = b; }
NI void uw255(u16 v) { u16 a = v, b = v; q1 = v / 255u; r1 = v % 255u; a /= 255u; b %= 255u; q2 = a; r2 = b; }
NI void uw256(u16 v) { u16 a = v, b = v; q1 = v / 256u; r1 = v % 256u; a /= 256u; b %= 256u; q2 = a; r2 = b; }
NI void uw300(u16 v) { u16 a = v, b = v; q1 = v / 300u; r1 = v % 300u; a /= 300u; b %= 300u; q2 = a; r2 = b; }
NI void uw4096(u16 v) { u16 a = v, b = v; q1 = v / 4096u; r1 = v % 4096u; a /= 4096u; b %= 4096u; q2 = a; r2 = b; }
NI void uw32768(u16 v) { u16 a = v, b = v; q1 = v / 32768u; r1 = v % 32768u; a /= 32768u; b %= 32768u; q2 = a; r2 = b; }
NI void uw65535(u16 v) { u16 a = v, b = v; q1 = v / 65535u; r1 = v % 65535u; a /= 65535u; b %= 65535u; q2 = a; r2 = b; }
NI void sw1(s16 v) { s16 a = v, b = v; q1 = v / (1); r1 = v % (1); a /= (1); b %= (1); q2 = a; r2 = b; }
NI void sw8(s16 v) { s16 a = v, b = v; q1 = v / (8); r1 = v % (8); a /= (8); b %= (8); q2 = a; r2 = b; }
NI void sw10(s16 v) { s16 a = v, b = v; q1 = v / (10); r1 = v % (10); a /= (10); b %= (10); q2 = a; r2 = b; }
NI void sw300(s16 v) { s16 a = v, b = v; q1 = v / (300); r1 = v % (300); a /= (300); b %= (300); q2 = a; r2 = b; }
NI void sw16384(s16 v) { s16 a = v, b = v; q1 = v / (16384); r1 = v % (16384); a /= (16384); b %= (16384); q2 = a; r2 = b; }
NI void sw32767(s16 v) { s16 a = v, b = v; q1 = v / (32767); r1 = v % (32767); a /= (32767); b %= (32767); q2 = a; r2 = b; }
NI void swm7(s16 v) { s16 a = v, b = v; q1 = v / (-7); r1 = v % (-7); a /= (-7); b %= (-7); q2 = a; r2 = b; }

/* a value that is never negative needs no bias, and may be a byte by then */
NI u8 masked(u8 a, u8 b) { int v = (int)((u16)a & (u16)b) / 8; return (u8)v; }
NI u16 word_by_long(u16 v) { v /= 70000L; return v; }
NI u16 word_mod_long(u16 v) { return v % 70000L; }
NI u16 sbyte_by_unsigned(s8 v) { return v / 300u; }

/* the expected values use a divisor the compiler cannot see */
static u8 bad;
static void want(long q, long r, long cq, long cr) { if (q1 != q || r1 != r || q2 != cq || r2 != cr) bad = 1; }

static void test_ub(void)
{
    u16 i;
    bad = 0; ks = 1; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub1(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 1");
    bad = 0; ks = 2; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub2(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 2");
    bad = 0; ks = 3; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub3(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 3");
    bad = 0; ks = 7; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub7(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 7");
    bad = 0; ks = 8; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub8(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 8");
    bad = 0; ks = 10; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub10(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 10");
    bad = 0; ks = 16; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub16(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 16");
    bad = 0; ks = 100; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub100(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 100");
    bad = 0; ks = 128; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub128(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 128");
    bad = 0; ks = 200; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub200(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 200");
    bad = 0; ks = 255; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub255(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 255");
    bad = 0; ks = 256; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub256(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 256");
    bad = 0; ks = 300; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub300(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 300");
    bad = 0; ks = 512; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub512(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 512");
    bad = 0; ks = 32767; for (i = 0; i < 256; i++) { u8 v = (u8)i; ub32767(v); want(v / ks, v % ks, (u8)(v / ks), (u8)(v % ks)); }
    Assert(!bad, "u8 by 32767");
}
static void test_sb(void)
{
    int i;
    bad = 0; ks = 1; for (i = -128; i < 128; i++) { s8 v = (s8)i; sb1(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by 1");
    bad = 0; ks = 2; for (i = -128; i < 128; i++) { s8 v = (s8)i; sb2(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by 2");
    bad = 0; ks = 8; for (i = -128; i < 128; i++) { s8 v = (s8)i; sb8(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by 8");
    bad = 0; ks = 10; for (i = -128; i < 128; i++) { s8 v = (s8)i; sb10(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by 10");
    bad = 0; ks = 64; for (i = -128; i < 128; i++) { s8 v = (s8)i; sb64(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by 64");
    bad = 0; ks = 127; for (i = -128; i < 128; i++) { s8 v = (s8)i; sb127(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by 127");
    bad = 0; ks = 128; for (i = -128; i < 128; i++) { s8 v = (s8)i; sb128(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by 128");
    bad = 0; ks = 129; for (i = -128; i < 128; i++) { s8 v = (s8)i; sb129(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by 129");
    bad = 0; ks = 300; for (i = -128; i < 128; i++) { s8 v = (s8)i; sb300(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by 300");
    bad = 0; ks = -1; for (i = -128; i < 128; i++) { s8 v = (s8)i; sbm1(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by -1");
    bad = 0; ks = -8; for (i = -128; i < 128; i++) { s8 v = (s8)i; sbm8(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by -8");
    bad = 0; ks = -128; for (i = -128; i < 128; i++) { s8 v = (s8)i; sbm128(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by -128");
    bad = 0; ks = -129; for (i = -128; i < 128; i++) { s8 v = (s8)i; sbm129(v); want(v / ks, v % ks, (s8)(v / ks), (s8)(v % ks)); }
    Assert(!bad, "s8 by -129");
}
static void test_uw(void)
{
    u16 i, n;
    bad = 0; ku = 1u; for (i = 0, n = 0; n < 70; n++, i += 997) { u16 v = (u16)i; uw1(v); want(v / ku, v % ku, (u16)(v / ku), (u16)(v % ku)); }
    Assert(!bad, "u16 by 1");
    bad = 0; ku = 8u; for (i = 0, n = 0; n < 70; n++, i += 997) { u16 v = (u16)i; uw8(v); want(v / ku, v % ku, (u16)(v / ku), (u16)(v % ku)); }
    Assert(!bad, "u16 by 8");
    bad = 0; ku = 10u; for (i = 0, n = 0; n < 70; n++, i += 997) { u16 v = (u16)i; uw10(v); want(v / ku, v % ku, (u16)(v / ku), (u16)(v % ku)); }
    Assert(!bad, "u16 by 10");
    bad = 0; ku = 255u; for (i = 0, n = 0; n < 70; n++, i += 997) { u16 v = (u16)i; uw255(v); want(v / ku, v % ku, (u16)(v / ku), (u16)(v % ku)); }
    Assert(!bad, "u16 by 255");
    bad = 0; ku = 256u; for (i = 0, n = 0; n < 70; n++, i += 997) { u16 v = (u16)i; uw256(v); want(v / ku, v % ku, (u16)(v / ku), (u16)(v % ku)); }
    Assert(!bad, "u16 by 256");
    bad = 0; ku = 300u; for (i = 0, n = 0; n < 70; n++, i += 997) { u16 v = (u16)i; uw300(v); want(v / ku, v % ku, (u16)(v / ku), (u16)(v % ku)); }
    Assert(!bad, "u16 by 300");
    bad = 0; ku = 4096u; for (i = 0, n = 0; n < 70; n++, i += 997) { u16 v = (u16)i; uw4096(v); want(v / ku, v % ku, (u16)(v / ku), (u16)(v % ku)); }
    Assert(!bad, "u16 by 4096");
    bad = 0; ku = 32768u; for (i = 0, n = 0; n < 70; n++, i += 997) { u16 v = (u16)i; uw32768(v); want(v / ku, v % ku, (u16)(v / ku), (u16)(v % ku)); }
    Assert(!bad, "u16 by 32768");
    bad = 0; ku = 65535u; for (i = 0, n = 0; n < 70; n++, i += 997) { u16 v = (u16)i; uw65535(v); want(v / ku, v % ku, (u16)(v / ku), (u16)(v % ku)); }
    Assert(!bad, "u16 by 65535");
}
static void test_sw(void)
{
    s16 i; u8 n;
    bad = 0; ks = 1; for (i = -32000, n = 0; n < 70; n++, i += 913) { s16 v = (s16)i; sw1(v); want(v / ks, v % ks, (s16)(v / ks), (s16)(v % ks)); }
    Assert(!bad, "s16 by 1");
    bad = 0; ks = 8; for (i = -32000, n = 0; n < 70; n++, i += 913) { s16 v = (s16)i; sw8(v); want(v / ks, v % ks, (s16)(v / ks), (s16)(v % ks)); }
    Assert(!bad, "s16 by 8");
    bad = 0; ks = 10; for (i = -32000, n = 0; n < 70; n++, i += 913) { s16 v = (s16)i; sw10(v); want(v / ks, v % ks, (s16)(v / ks), (s16)(v % ks)); }
    Assert(!bad, "s16 by 10");
    bad = 0; ks = 300; for (i = -32000, n = 0; n < 70; n++, i += 913) { s16 v = (s16)i; sw300(v); want(v / ks, v % ks, (s16)(v / ks), (s16)(v % ks)); }
    Assert(!bad, "s16 by 300");
    bad = 0; ks = 16384; for (i = -32000, n = 0; n < 70; n++, i += 913) { s16 v = (s16)i; sw16384(v); want(v / ks, v % ks, (s16)(v / ks), (s16)(v % ks)); }
    Assert(!bad, "s16 by 16384");
    bad = 0; ks = 32767; for (i = -32000, n = 0; n < 70; n++, i += 913) { s16 v = (s16)i; sw32767(v); want(v / ks, v % ks, (s16)(v / ks), (s16)(v % ks)); }
    Assert(!bad, "s16 by 32767");
    bad = 0; ks = -7; for (i = -32000, n = 0; n < 70; n++, i += 913) { s16 v = (s16)i; swm7(v); want(v / ks, v % ks, (s16)(v / ks), (s16)(v % ks)); }
    Assert(!bad, "s16 by -7");
}
static void test_long(void)
{
    Assert(masked(0xF3, 0x7F) == 14, "masked bytes by 8");
    Assert(word_by_long(65535u) == 0, "word by a larger long");
    Assert(word_mod_long(65535u) == 65535u, "word modulo a larger long");
    Assert(sbyte_by_unsigned(-1) == 218, "signed char by an unsigned constant");
    Assert(sbyte_by_unsigned(100) == 0, "signed char by an unsigned constant, positive");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Division by constants");
    suite_add_test(test_ub);
    suite_add_test(test_sb);
    suite_add_test(test_uw);
    suite_add_test(test_sw);
    suite_add_test(test_long);
    return suite_run();
}
