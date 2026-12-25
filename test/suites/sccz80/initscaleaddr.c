#include "test.h"

/* &object, &member and &array in a static initialiser step by the
   addressed type. An array is not decayed, so &array steps by the
   whole array. A cast written on that operand still selects the
   step. 80cc scales from the symbol, so this file is not in that leg. */

struct AdS { int a; int b; };
int ad_a[4] = {10, 20, 30, 40};
int ad_gi = 11;
long ad_gl = 22;
struct AdS ad_gs = {33, 44};
double ad_gd = 5.5;
short ad_gsh = 7;
char ad_gc = 9;

int *ad_pi = &ad_gi + 1;
long *ad_pl = &ad_gl + 1;
struct AdS *ad_ps = &ad_gs + 1;
double *ad_pd = &ad_gd + 1;
short *ad_psh = &ad_gsh + 1;
char *ad_pc = &ad_gc + 1;
int (*ad_pa)[4] = &ad_a + 1;
int *ad_pma = &ad_gs.a + 2;
int *ad_pmb = &ad_gs.b + 2;
char *ad_pci = (char *)&ad_gi + 2;

int *ad_m2 = ad_a - 2;
int *ad_pn = ad_a + (-1);
int *ad_mn = ad_a - (-1);

struct AdH { int *ip; char *cp; };
struct AdH ad_h1 = { ad_a + 2, (char *)ad_a + 3 };
struct AdH ad_h2 = { .ip = ad_a - 1, .cp = (char *)ad_a + 2 };
int *ad_hp1[2] = { ad_a + 1, ad_a + 3 };
int *ad_hp2[2] = { [1] = ad_a + 2, [0] = ad_a - 1 };
int *ad_sub = &ad_a[1];
int *ad_chain = &ad_a[1] + 1;
int *ad_chain2 = &ad_a[1] + 1 + 1;
int *ad_back = &ad_a[2] - 1;
int ad_rowm[2][3] = {{1, 2, 3}, {4, 5, 6}};
int *ad_row = &ad_rowm[1][2];
int *ad_rowc = &ad_rowm[0][1] + 1;
struct AdA { int v[3]; };
struct AdA ad_aa = {{7, 8, 9}};
int *ad_ms = &ad_aa.v[1] + 1;
/* 80cc rejects &"s"[i] + n and an int cast step, and it folds
   "s" - 1 + 2 as one subtraction. Those stay on this sccz80 leg. */
char *ad_sm = "abcd" - 1 + 2;
char *ad_sc = (int *)"wxyz" + 1;
char *ad_sa = &"hello"[1] + 2;
int *ad_sh = ad_a + 1<<1;
int *ad_bor = ad_a + 1|2;
int *ad_cnd = ad_a + 1 ? 2 : 0;
char *ad_ssh = "abcd" + 1<<1;

void test_init_addr_scale(void)
{
    Assert((char *)ad_pi - (char *)&ad_gi == 2, "&int steps by 2");
    Assert((char *)ad_pl - (char *)&ad_gl == 4, "&long steps by 4");
    Assert((char *)ad_ps - (char *)&ad_gs == (int)sizeof(ad_gs), "&struct steps by sizeof");
    Assert((char *)ad_pd - (char *)&ad_gd == (int)sizeof(ad_gd), "&double steps by sizeof");
    Assert((char *)ad_psh - (char *)&ad_gsh == 2, "&short steps by 2");
    Assert((char *)ad_pc - (char *)&ad_gc == 1, "&char steps by 1");
    Assert((char *)ad_pa - (char *)&ad_a == (int)sizeof(ad_a), "&array steps by the whole array");
    Assert((char *)ad_pma - (char *)&ad_gs.a == 4, "&member a + 2 is 4");
    Assert((char *)ad_pmb - (char *)&ad_gs.b == 4, "&member b + 2 is 4");
    Assert((char *)ad_pci - (char *)&ad_gi == 2, "cast of &int steps by the cast");
    Assert((char *)ad_m2 - (char *)ad_a == -4, "a-2 stays -4");
    Assert((char *)ad_pn - (char *)ad_a == -2, "a+(-1) stays -2");
    Assert((char *)ad_mn - (char *)ad_a == 2, "a-(-1) stays 2");
    Assert(ad_h1.ip == &ad_a[2], "holder a+2");
    Assert((char *)ad_h1.cp - (char *)ad_a == 3, "holder char cast stays 3");
    Assert(ad_h2.ip == ad_a - 1, "designated a-1");
    Assert((char *)ad_h2.cp - (char *)ad_a == 2, "designated char cast stays 2");
    Assert(ad_hp1[0] == &ad_a[1] && ad_hp1[1] == &ad_a[3], "pointer array offsets");
    Assert(ad_hp2[1] == &ad_a[2] && ad_hp2[0] == ad_a - 1, "designated pointer array");
    Assert(ad_sub == &ad_a[1], "&a[1] is that element");
    Assert(ad_chain == &ad_a[2] && *ad_chain == 30, "&a[1] + 1 is &a[2]");
    Assert(ad_chain2 == &ad_a[3] && *ad_chain2 == 40, "&a[1] + 1 + 1 is &a[3]");
    Assert(ad_back == &ad_a[1] && *ad_back == 20, "&a[2] - 1 is &a[1]");
    Assert(*ad_row == 6, "&row[1][2] reads 6");
    Assert(*ad_rowc == 3, "&row[0][1] + 1 reads 3");
    Assert(*ad_ms == 9, "&member[1] + 1 reads 9");
    Assert(ad_sm[0] == 'b', "string - 1 + 2 reads b");
    Assert(ad_sc[0] == 'y', "int cast of a string steps by sizeof int");
    Assert(ad_sa[0] == 'l', "&string[1] + 2 reads l");
    Assert(ad_sh == &ad_a[2] && *ad_sh == 30, "a + 1<<1 is two elements");
    Assert(ad_bor == &ad_a[3] && *ad_bor == 40, "a + 1|2 is three elements");
    Assert(ad_cnd == &ad_a[2] && *ad_cnd == 30, "a + 1 ? 2 : 0 is two elements");
    Assert(ad_ssh[0] == 'c', "string + 1<<1 reads c");
}

int suite_initscaleaddr(void)
{
    suite_setup("Static address offset scale");
    suite_add_test(test_init_addr_scale);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_initscaleaddr());
}
