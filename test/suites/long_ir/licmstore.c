/* [licm-store-addr] The address of a store target is an ordinary value: in `s[i][j] ^= x` the
   `s + i*4` part does not change in the j loop and is computed once. The final dereference
   (the store itself) stays where it is. Every shape is checked against the same walk written
   with explicit indexes on a volatile copy. Where the base or the index does change inside the
   loop the address must be recomputed. */
#include "test.h"

#define NI __attribute__((noinline))

typedef unsigned char u8;
typedef u8 state_t[4][4];

static volatile u8 vk[64];

/* compound store through s[i][j] with an invariant row address */
NI static void addkey(u8 round, state_t *s, const u8 *k)
{
    u8 i, j;
    for (i = 0; i < 4; ++i)
        for (j = 0; j < 4; ++j)
            (*s)[i][j] ^= k[(round * 16) + (i * 4) + j];
}

/* plain store through a row pointer */
NI static void copyrows(u8 (*d)[4], const u8 *k)
{
    u8 i, j;
    for (i = 0; i < 4; ++i)
        for (j = 0; j < 4; ++j)
            d[i][j] = k[i * 4 + j] + 1;
}

/* the base moves inside the inner loop: the address cannot be hoisted */
NI static void moving(u8 *p, const u8 *k)
{
    u8 i, j;
    for (i = 0; i < 4; ++i)
        for (j = 0; j < 4; ++j) {
            p[i] ^= k[j];
            p++;
        }
}

/* the row index changes in the inner loop */
NI static void rowmoves(u8 (*d)[4], const u8 *k)
{
    u8 i, j;
    for (i = 0; i < 4; ++i)
        for (j = 0; j < 4; ++j) {
            d[i][j] = k[j] + i;
            if (j == 1) i = i;   /* keeps i live without changing it */
        }
}

/* a loop of at most two trips: counted shapes whose trip count is known are left alone (their
   hoisting would not pay), and must still store the right values */
NI static void twotrips(int (*d)[50], int loc)
{
    int i;
    for (i = loc; i <= loc + 1; ++i) d[loc][i] = loc;
    for (i = 0; i < 2; ++i) d[loc][i + 10] = loc + i;
}

static void test_licmstore(void)
{
    state_t a, b;
    u8 d[4][4], e[4][4], m[24], n[24];
    u8 i, j, round;
    u8 want[4][4];

    for (i = 0; i < 64; i++) vk[i] = (u8)(i * 7 + 3);
    for (round = 0; round < 3; round++) {
        for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) { a[i][j] = (u8)(i * 16 + j * 5); b[i][j] = a[i][j]; }
        addkey(round, &a, (const u8 *)vk);
        for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) b[i][j] ^= vk[round * 16 + i * 4 + j];
        for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) Assert(a[i][j] == b[i][j], "addkey");
    }
    copyrows(d, (const u8 *)vk);
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) { want[i][j] = (u8)(vk[i * 4 + j] + 1); Assert(d[i][j] == want[i][j], "copyrows"); }
    for (i = 0; i < 24; i++) m[i] = n[i] = (u8)(i * 3);
    moving(m, (const u8 *)vk);
    { u8 *p = n; for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) { p[i] ^= vk[j]; p++; } }
    for (i = 0; i < 24; i++) Assert(m[i] == n[i], "moving base");
    {
        static int m2[5][50];
        twotrips(m2, 3);
        Assert(m2[3][3] == 3 && m2[3][4] == 3 && m2[3][10] == 3 && m2[3][11] == 4 && m2[3][5] == 0, "two-trip loops");
    }
    rowmoves(e, (const u8 *)vk);
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) Assert(e[i][j] == (u8)(vk[j] + i), "rowmoves");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Invariant store addresses");
    suite_add_test(test_licmstore);
    return suite_run();
}
