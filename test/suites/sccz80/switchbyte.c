#include "test.h"
#include <stdlib.h>

/* Byte-range int switches. Distinct arm results. 256, 257 and -1 must
   take the default: their low bytes alias case 0, case 1 and case 255. */

int sw_mask(int x)
{
    switch (x & 7) {
    case 0: return 10;
    case 1: return 11;
    case 2: return 12;
    case 3: return 13;
    case 4: return 14;
    case 5: return 15;
    case 6: return 16;
    case 7: return 17;
    default: return 19;
    }
}

int sw_mask_uc(unsigned char x)
{
    switch (x & 7) {
    case 0: return 10;
    case 1: return 11;
    case 7: return 17;
    default: return 19;
    }
}

int sw_int(int x)
{
    switch (x) {
    case 0: return 20;
    case 1: return 21;
    case 7: return 27;
    case 8: return 28;
    case 128: return 30;
    case 255: return 35;
    default: return 39;
    }
}

int sw_wide(int x)
{
    switch (x) {
    case 0: return 1;
    case 256: return 2;
    case 1: return 3;
    default: return 4;
    }
}

int sw_nine(int x)
{
    switch (x) {
    case 0: return 1;
    case 1: return 2;
    case 2: return 3;
    case 3: return 4;
    case 4: return 5;
    case 5: return 6;
    case 6: return 7;
    case 7: return 8;
    case 8: return 9;
    default: return 0;
    }
}

int sw_short(short s)
{
    switch (s) {
    case 0: return 1;
    case 1: return 2;
    case 128: return 3;
    case 255: return 4;
    default: return 9;
    }
}

int sw_ushort(unsigned short s)
{
    switch (s) {
    case 0: return 1;
    case 1: return 2;
    case 255: return 4;
    default: return 9;
    }
}

int sw_uint(unsigned int x)
{
    switch (x) {
    case 0: return 1;
    case 1: return 2;
    case 255: return 3;
    default: return 9;
    }
}

int sw_nodef(int x)
{
    int r;

    r = 1;
    switch (x) {
    case 0: r = 2; break;
    case 1: r = 3; break;
    case 255: r = 4; break;
    }
    return r;
}

int sw_fall(int x)
{
    int r;

    r = 0;
    switch (x) {
    case 0:
        r = 1;
    case 1:
        return r + 10;
    case 2:
        break;
    case 3:
        return 30;
    case 4:
        ;
    case 5:
        return 50;
    default:
        return 90;
    }
    return 20;
}

int sw_falldef(int x)
{
    switch (x) {
    case 0:
        return 1;
    case 1:
    default:
        return 2;
    }
}

int sw_one(int x)
{
    switch (x) {
    case 0: return 1;
    default: return 9;
    }
}

int sw_eight(int x)
{
    switch (x) {
    case 0: return 1;
    case 1: return 2;
    case 2: return 3;
    case 3: return 4;
    case 4: return 5;
    case 5: return 6;
    case 6: return 7;
    case 7: return 8;
    default: return 0;
    }
}

int sw_none(int x)
{
    int r;

    r = 1;
    switch (x) {
    default:
        r = 2;
        break;
    }
    (void)x;
    return r;
}

int sw_plus(int x)
{
    switch (x + 256) {
    case 0: return 1;
    case 1: return 2;
    default: return 9;
    }
}

int sw_nest(int n, int x)
{
    int s;
    int i;

    s = 0;
    for (i = 0; i < n; i++) {
        switch (x) {
        case 0:
            switch (i & 1) {
            case 0:
                s = s + 1;
                break;
            default:
                s = s + 10;
                break;
            }
            break;
        case 1:
            if (i == 1)
                continue;
            s = s + 2;
            break;
        default:
            s = s + 100;
            break;
        }
    }
    return s;
}

int sw_char(unsigned char x)
{
    switch (x) {
    case 0: return 1;
    case 1: return 2;
    case 7: return 3;
    case 255: return 4;
    default: return 9;
    }
}

int sw_schar(signed char x)
{
    switch (x) {
    case 0: return 1;
    case 1: return 2;
    case -1: return 3;
    default: return 9;
    }
}

int sw_long(long x)
{
    switch (x) {
    case 0: return 1;
    case 1: return 2;
    case 256: return 3;
    default: return 9;
    }
}

int sw_longbyte(long x)
{
    switch (x) {
    case 0: return 1;
    case 1: return 2;
    case 7: return 3;
    default: return 9;
    }
}

int sw_ll(long long x)
{
    switch (x) {
    case 0: return 1;
    case 1: return 2;
    default: return 9;
    }
}

enum swbit { SW_ZERO = 0, SW_ONE = 1, SW_SEVEN = 7 };

int sw_enum(int x)
{
    enum swbit e;

    e = (enum swbit)x;
    switch (e) {
    case SW_ZERO: return 1;
    case SW_ONE: return 2;
    case SW_SEVEN: return 3;
    default: return 9;
    }
}

int sw_vol(volatile int *p)
{
    switch (*p) {
    case 0: return 1;
    case 1: return 2;
    case 255: return 3;
    default: return 9;
    }
}

/* Case labels sit after a local, so the dispatcher enters through stubs. */
int sw_deepdef(int x)
{
    int r;

    r = 1;
    switch (x) {
        int y;
        case 0:
            y = 2;
            r = y;
            break;
        default:
            y = 7;
            r = y;
            break;
    }
    return r;
}

/* Eight labels, a local before them, no default. count % 8 stays in 0..7. */
int sw_duff(int count)
{
    char from[8];
    char to[8];
    int i;
    int n;
    char *t;
    char *f;

    for (i = 0; i < count; i++) {
        from[i] = (char)(i + 1);
        to[i] = 0;
    }
    n = (count + 7) / 8;
    t = to;
    f = from;
    switch (count % 8) {
        char scratch[4];
        case 0: do { *t++ = *f++;
        case 7:      *t++ = *f++;
        case 6:      *t++ = *f++;
        case 5:      *t++ = *f++;
        case 4:      *t++ = *f++;
        case 3:      *t++ = *f++;
        case 2:      *t++ = *f++;
        case 1:      *t++ = *f++;
                     scratch[0] = 11;
                     if (scratch[0] != 11)
                         return 0;
               } while (--n > 0);
    }
    for (i = 0; i < count; i++) {
        if (to[i] != from[i])
            return 0;
    }
    return 1;
}

static void test_mask(void)
{
    assertEqual(sw_mask(0), 10);
    assertEqual(sw_mask(1), 11);
    assertEqual(sw_mask(7), 17);
    assertEqual(sw_mask(8), 10);
    assertEqual(sw_mask(255), 17);
    assertEqual(sw_mask(256), 10);
    assertEqual(sw_mask(257), 11);
    assertEqual(sw_mask(-1), 17);
    assertEqual(sw_mask(-128), 10);
    assertEqual(sw_mask_uc(0), 10);
    assertEqual(sw_mask_uc(1), 11);
    assertEqual(sw_mask_uc(7), 17);
    assertEqual(sw_mask_uc(8), 10);
    assertEqual(sw_mask_uc(255), 17);
}

static void test_int(void)
{
    assertEqual(sw_int(0), 20);
    assertEqual(sw_int(1), 21);
    assertEqual(sw_int(7), 27);
    assertEqual(sw_int(8), 28);
    assertEqual(sw_int(128), 30);
    assertEqual(sw_int(255), 35);
    assertEqual(sw_int(256), 39);
    assertEqual(sw_int(257), 39);
    assertEqual(sw_int(-1), 39);
    assertEqual(sw_int(-128), 39);
    assertEqual(sw_int(9), 39);
    assertEqual(sw_int(254), 39);
    assertEqual(sw_one(0), 1);
    assertEqual(sw_one(256), 9);
    assertEqual(sw_one(-1), 9);
    assertEqual(sw_one(1), 9);
    assertEqual(sw_eight(0), 1);
    assertEqual(sw_eight(7), 8);
    assertEqual(sw_eight(8), 0);
    assertEqual(sw_eight(256), 0);
    assertEqual(sw_eight(-1), 0);
}

static void test_alias_kinds(void)
{
    assertEqual(sw_wide(0), 1);
    assertEqual(sw_wide(256), 2);
    assertEqual(sw_wide(1), 3);
    assertEqual(sw_wide(257), 4);
    assertEqual(sw_wide(-1), 4);
    assertEqual(sw_nine(0), 1);
    assertEqual(sw_nine(8), 9);
    assertEqual(sw_nine(9), 0);
    assertEqual(sw_nine(256), 0);
    assertEqual(sw_nine(-1), 0);
    assertEqual(sw_short(0), 1);
    assertEqual(sw_short(1), 2);
    assertEqual(sw_short(128), 3);
    assertEqual(sw_short(255), 4);
    assertEqual(sw_short((short)-1), 9);
    assertEqual(sw_short((short)-128), 9);
    assertEqual(sw_short((short)256), 9);
    assertEqual(sw_short((short)0xFF00), 9);
    assertEqual(sw_ushort(0), 1);
    assertEqual(sw_ushort(1), 2);
    assertEqual(sw_ushort(255), 4);
    assertEqual(sw_ushort(256), 9);
    assertEqual(sw_ushort(65535), 9);
    assertEqual(sw_uint(0), 1);
    assertEqual(sw_uint(1), 2);
    assertEqual(sw_uint(255), 3);
    assertEqual(sw_uint(256), 9);
    assertEqual(sw_uint(257), 9);
    assertEqual(sw_uint(65535u), 9);
    assertEqual(sw_uint(0xFF00u), 9);
}

static void test_flow(void)
{
    volatile int v;

    assertEqual(sw_nodef(0), 2);
    assertEqual(sw_nodef(1), 3);
    assertEqual(sw_nodef(255), 4);
    assertEqual(sw_nodef(5), 1);
    assertEqual(sw_nodef(256), 1);
    assertEqual(sw_nodef(257), 1);
    assertEqual(sw_nodef(-1), 1);
    assertEqual(sw_fall(0), 11);
    assertEqual(sw_fall(1), 10);
    assertEqual(sw_fall(2), 20);
    assertEqual(sw_fall(3), 30);
    assertEqual(sw_fall(4), 50);
    assertEqual(sw_fall(5), 50);
    assertEqual(sw_fall(256), 90);
    assertEqual(sw_fall(-1), 90);
    assertEqual(sw_falldef(0), 1);
    assertEqual(sw_falldef(1), 2);
    assertEqual(sw_falldef(256), 2);
    assertEqual(sw_falldef(-1), 2);
    assertEqual(sw_none(0), 2);
    assertEqual(sw_none(256), 2);
    assertEqual(sw_plus(0), 9);
    assertEqual(sw_plus(1), 9);
    assertEqual(sw_plus(-256), 1);
    assertEqual(sw_plus(-255), 2);
    assertEqual(sw_nest(3, 1), 4);
    assertEqual(sw_nest(2, 0), 11);
    assertEqual(sw_nest(1, 256), 100);
    assertEqual(sw_nest(1, -1), 100);
    v = 0;
    assertEqual(sw_vol(&v), 1);
    v = 255;
    assertEqual(sw_vol(&v), 3);
    v = 256;
    assertEqual(sw_vol(&v), 9);
    v = -1;
    assertEqual(sw_vol(&v), 9);
    assertEqual(sw_deepdef(0), 2);
    assertEqual(sw_deepdef(1), 7);
    assertEqual(sw_deepdef(256), 7);
    assertEqual(sw_deepdef(-1), 7);
    assertEqual(sw_deepdef(255), 7);
}

static void test_char_and_wide(void)
{
    assertEqual(sw_char(0), 1);
    assertEqual(sw_char(1), 2);
    assertEqual(sw_char(7), 3);
    assertEqual(sw_char(255), 4);
    assertEqual(sw_char(8), 9);
    assertEqual(sw_schar(0), 1);
    assertEqual(sw_schar(1), 2);
    assertEqual(sw_schar(-1), 3);
    assertEqual(sw_schar(2), 9);
    assertEqual(sw_long(0L), 1);
    assertEqual(sw_long(1L), 2);
    assertEqual(sw_long(256L), 3);
    assertEqual(sw_long(65536L), 9);
    assertEqual(sw_long(-1L), 9);
    assertEqual(sw_longbyte(0L), 1);
    assertEqual(sw_longbyte(1L), 2);
    assertEqual(sw_longbyte(7L), 3);
    assertEqual(sw_longbyte(256L), 9);
    assertEqual(sw_longbyte(65536L), 9);
    assertEqual(sw_longbyte(-1L), 9);
    assertEqual(sw_ll(0LL), 1);
    assertEqual(sw_ll(1LL), 2);
    assertEqual(sw_ll(256LL), 9);
    assertEqual(sw_ll(65536LL), 9);
    assertEqual(sw_ll(-1LL), 9);
    assertEqual(sw_enum(0), 1);
    assertEqual(sw_enum(1), 2);
    assertEqual(sw_enum(7), 3);
    assertEqual(sw_enum(8), 9);
    assertEqual(sw_enum(256), 9);
    assertEqual(sw_enum(-1), 9);
    assertEqual(sw_duff(1), 1);
    assertEqual(sw_duff(7), 1);
    assertEqual(sw_duff(8), 1);
}

int suite_switchbyte(void)
{
    suite_setup("Byte-range int switch");
    suite_add_test(test_mask);
    suite_add_test(test_int);
    suite_add_test(test_alias_kinds);
    suite_add_test(test_flow);
    suite_add_test(test_char_and_wide);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_switchbyte();
    exit(res);
}
