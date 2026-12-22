/* PRI*MAX and SCN*MAX name an 8-byte intmax_t on every CPU. */
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

int main(void)
{
    char buf[32];
    intmax_t x = (intmax_t)0x1122334455667788LL;
    uintmax_t u = (uintmax_t)0x1122334455667788ULL;

    if (sizeof(intmax_t) != 8) return 1;
    if (strcmp(PRIdMAX, "lld") != 0) return 2;
    if (strcmp(PRIuMAX, "llu") != 0) return 3;
    if (strcmp(SCNdMAX, "lld") != 0) return 4;
    if (strcmp(SCNuMAX, "llu") != 0) return 5;
    sprintf(buf, "%" PRIdMAX, (intmax_t)-123456789LL);
    if (strcmp(buf, "-123456789") != 0) return 6;
    if (sscanf("-42", "%" SCNdMAX, &x) != 1) return 7;
    if (x != (intmax_t)-42) return 8;
    if (sscanf("42", "%" SCNuMAX, &u) != 1) return 9;
    if (u != (uintmax_t)42) return 10;
    /* %d and %s in this file must not drop the %ll scanf handlers. */
    {
        int d = 0;
        char word[8];
        intmax_t o = 0;

        if (sscanf("9", "%d", &d) != 1 || d != 9) return 11;
        if (sscanf("hi", "%s", word) != 1 || strcmp(word, "hi") != 0) return 12;
        u = 0;
        if (sscanf("2a", "%" SCNxMAX, &u) != 1 || u != 0x2a) return 13;
        if (sscanf("77", "%" SCNoMAX, &o) != 1 || o != 63) return 14;
        if (sscanf("42", "%" SCNuMAX, &u) != 1 || u != 42) return 15;
    }
    /* %lld consumes all 8 argument bytes, including the high half that
       these CPUs do not print. The next conversion must see its own
       argument. 4294967301 is 2^32+5, so a missed skip reads 1. */
    sprintf(buf, "A %lld %d", 5LL, 7);
    if (strcmp(buf, "A 5 7") != 0) return 16;
    sprintf(buf, "B %lld %s %x", -5LL, "z", 0x2a);
    if (strcmp(buf, "B -5 z 2a") != 0) return 17;
#if defined(__8080) || defined(__8085) || defined(__GBZ80) || defined(__GBZ80__) || defined(__VM1)
    sprintf(buf, "%llu/%d", 4294967301ULL, 4);
    if (strcmp(buf, "5/4") != 0) return 18;
    sprintf(buf, "%lld/%d", -4294967297LL, 3);
    if (strcmp(buf, "-1/3") != 0) return 19;
#else
    sprintf(buf, "%llu/%d", 4294967301ULL, 4);
    if (strcmp(buf, "4294967301/4") != 0) return 18;
    sprintf(buf, "%lld/%d", -4294967297LL, 3);
    if (strcmp(buf, "-4294967297/3") != 0) return 19;
#endif
    /* -0 must store zero. A minus fills 0xff only when the 32-bit
       result is not zero, for both signed and unsigned conversions.
       %llx reads hex, so its wide values are hex strings. */
    {
        intmax_t s;
        uintmax_t u, bits;

        if (sscanf("-0", "%lld", &s) != 1 || s != 0) return 20;
        if (sscanf("-0", "%llu", &u) != 1 || u != 0) return 21;
        if (sscanf("0", "%lld", &s) != 1 || s != 0) return 22;
        if (sscanf("+0", "%lld", &s) != 1 || s != 0) return 23;
        if (sscanf("7", "%lld", &s) != 1 || s != 7) return 24;
        if (sscanf("-5", "%lld", &s) != 1 || s != (intmax_t)-5) return 25;
        if (sscanf("+5", "%lld", &s) != 1 || s != 5) return 26;
        if (sscanf("2147483648", "%lld", &s) != 1 || s != (intmax_t)2147483648LL) return 27;
        if (sscanf("4294967295", "%lld", &s) != 1 || s != (intmax_t)4294967295LL) return 28;
        if (sscanf("-2147483648", "%lld", &s) != 1) return 29;
        memcpy(&bits, &s, sizeof bits);
        if (bits != 0xffffffff80000000ULL) return 30;
        if (sscanf("-4294967295", "%lld", &s) != 1) return 31;
        memcpy(&bits, &s, sizeof bits);
        if (bits != 0xffffffff00000001ULL) return 32;
        /* A magnitude of 2^32 does not fit in the 32-bit accumulator.
           -4294967295 is the widest negative value that does. */
        if (sscanf("-5", "%llu", &u) != 1 || u != 0xfffffffffffffffbULL) return 35;
        if (sscanf("-0", "%lli", &s) != 1 || s != 0) return 36;
        if (sscanf("-5", "%lli", &s) != 1 || s != (intmax_t)-5) return 37;
        if (sscanf("7", "%llu", &u) != 1 || u != 7) return 38;
        if (sscanf("+0", "%llu", &u) != 1 || u != 0) return 39;
        if (sscanf("2147483648", "%llu", &u) != 1 || u != 2147483648ULL) return 40;
        if (sscanf("4294967295", "%llu", &u) != 1 || u != 4294967295ULL) return 41;
        if (sscanf("-2147483648", "%llu", &u) != 1 || u != 0xffffffff80000000ULL) return 42;
        if (sscanf("-4294967295", "%llu", &u) != 1 || u != 0xffffffff00000001ULL) return 43;
        if (sscanf("7", "%llx", &u) != 1 || u != 7) return 44;
        if (sscanf("-5", "%llx", &u) != 1 || u != 0xfffffffffffffffbULL) return 45;
        if (sscanf("-0", "%llx", &u) != 1 || u != 0) return 46;
        if (sscanf("0", "%llx", &u) != 1 || u != 0) return 47;
        if (sscanf("+0", "%llx", &u) != 1 || u != 0) return 48;
        if (sscanf("7fffffff", "%llx", &u) != 1 || u != 0x7fffffffULL) return 49;
        if (sscanf("80000000", "%llx", &u) != 1 || u != 0x80000000ULL) return 50;
        if (sscanf("ffffffff", "%llx", &u) != 1 || u != 0xffffffffULL) return 51;
    }
    return 0;
}
