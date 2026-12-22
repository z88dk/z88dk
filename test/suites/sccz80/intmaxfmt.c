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
    return 0;
}
