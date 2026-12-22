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
    return 0;
}
