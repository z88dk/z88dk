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
    return 0;
}
