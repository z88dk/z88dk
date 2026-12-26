#include "test.h"

/* C90 wide literals. wchar_t is a 16-bit int. A wide string is an
   array of those units, including the terminating 0. L'AB' keeps the
   last unit. A string still initialises a whole array. */

int wc = L'A';
int wmult = L'AB';
int wmult3 = L'ABC';
int wempty = L'';
int whex = L'\x1234';
int woct = L'\101';
int woct400 = L'\400';
int woct777 = L'\777';
int wucn = L'\u00e9';
int wsz = sizeof(L"AB");
int wempty_sz = sizeof(L"");
int wchar_sz = sizeof(L'A');
int wcat = sizeof(L"A" L"B");
const int *wp = L"abc";
static int *wstep = L"ab" + 1;
int warr[] = L"AB";
int wcut[2] = L"ABC";
int rows[2][3] = { L"AB", L"CD" };
int wbraced[3] = { L"AB" };
int rowsb[2][3] = { { L"AB" }, { L"CD" } };

struct W {
    int a[3];
    int n;
};
struct W wobj = { L"AB", 9 };
struct W wbr = { { L"AB" }, 7 };
int *pw[2] = { L"AB" };
char *cq = (char *)L"AB" + 2;
char *wca = (char[4])L"AB" + 2;
long *wlp = (long[2])L"ABCDEFGH" + 1;
int *pa = &L"AB"[1];
char *ca = (char *)&L"AB"[1];
char *cfp = (char *)(L"AB") + 2;
char *cfdeep = (char *)(((L"AB"))) + 2;
char *cfarr[2] = { (char *)(L"AB") + 2, 0 };

static void test_wide(void)
{
    const int *q = L"abc";
    const int *cat = L"AB" L"CD";
    int *ip = L"ab";
    static char *wc3 = (char[4])L"AB" + 2;
    short *sp = L"cd";
    char *cq2 = (char *)(L"AB") + 2;
    char *cq3 = ((char *)L"AB") + 2;
    char *cq4 = (char *)&L"AB"[1];
    char *cq5 = (char *)(L"AB" + 1);
    char *lpb = (char *)((long *)(L"AB") + 1) - 4;
    static char *cfst = (char *)(L"AB") + 2;
    char *ccomma = (char *)(0, L"AB");
    char *csz = (char *)(L"AB" + sizeof((char *)0));
    char *cdeep = (char *)((((L"AB")))) + 2;
    char *ctern = (char *)(L"AB" ? L"AB" : L"CD");
    static int local[] = L"Z";
    int step = (L"ab" + 1)[0];
    int cat2 = (L"AB" L"CD")[2];

    assertEqual(wc, 'A');
    assertEqual(L'a', 'a');
    assertEqual(wmult, 'B');
    assertEqual(wmult3, 'C');
    assertEqual(wempty, 0);
    assertEqual(whex, 0x1234);
    assertEqual(woct, 'A');
    assertEqual(woct400, 256);
    assertEqual(woct777, 511);
    assertEqual((int)'\400', 0);
    assertEqual(wucn, 0xe9);
    assertEqual(L'\n', '\n');
    assertEqual(wsz, 3 * (int)sizeof(int));
    assertEqual(wempty_sz, (int)sizeof(int));
    assertEqual(wchar_sz, (int)sizeof(int));
    assertEqual(wcat, 3 * (int)sizeof(int));
    assertEqual((int)sizeof(L"x"), 2 * (int)sizeof(int));
    assertEqual((int)sizeof L"x", 2 * (int)sizeof(int));
    assertEqual((int)sizeof L'Z', (int)sizeof(int));
    assertEqual(wstep[0], 'b');
    assertEqual(rows[0][0], 'A');
    assertEqual(rows[0][2], 0);
    assertEqual(rows[1][0], 'C');
    assertEqual(rows[1][1], 'D');
    assertEqual(rows[1][2], 0);
    assertEqual(wp[0], 'a');
    assertEqual(wp[1], 'b');
    assertEqual(wp[2], 'c');
    assertEqual(wp[3], 0);
    assertEqual(q[0], 'a');
    assertEqual(q[1], 'b');
    assertEqual(q[3], 0);
    assertEqual(L""[0], 0);
    assertEqual(warr[0], 'A');
    assertEqual(warr[1], 'B');
    assertEqual(warr[2], 0);
    assertEqual((int)sizeof(warr), 3 * (int)sizeof(int));
    assertEqual(wcut[0], 'A');
    assertEqual(wcut[1], 'B');
    assertEqual(step, 'b');
    assertEqual(wobj.a[0], 'A');
    assertEqual(wobj.a[1], 'B');
    assertEqual(wobj.a[2], 0);
    assertEqual(wobj.n, 9);
    assertEqual(wbraced[0], 'A');
    assertEqual(wbraced[1], 'B');
    assertEqual(wbraced[2], 0);
    assertEqual(rowsb[0][0], 'A');
    assertEqual(rowsb[1][1], 'D');
    assertEqual(rowsb[1][2], 0);
    assertEqual(wbr.a[0], 'A');
    assertEqual(wbr.a[2], 0);
    assertEqual(wbr.n, 7);
    assertEqual(cat[0], 'A');
    assertEqual(cat[2], 'C');
    assertEqual(cat[4], 0);
    assertEqual(cat2, 'C');
    assertEqual(pw[0][0], 'A');
    assertEqual(pw[0][1], 'B');
    assertEqual((int)pw[1], 0);
    assertEqual(cq[0], 'B');
    assertEqual(wca[0], 'B');
    assertEqual(((char *)wlp)[0], 'C');
    assertEqual(pa[0], 'B');
    assertEqual(ca[0], 'B');
    assertEqual(cq2[0], 'B');
    assertEqual(cq3[0], 'B');
    assertEqual(cq4[0], 'B');
    assertEqual(cq5[0], 'B');
    assertEqual(lpb[0], 'A');
    assertEqual(cfp[0], 'B');
    assertEqual(cfdeep[0], 'B');
    assertEqual(cfarr[0][0], 'B');
    assertEqual((int)cfarr[1], 0);
    assertEqual(cfst[0], 'B');
    assertEqual(ccomma[0], 'A');
    assertEqual(csz[0], 0);
    assertEqual(cdeep[0], 'B');
    assertEqual(ctern[0], 'A');
    assertEqual(wc3[0], 'B');
    assertEqual(ip[0], 'a');
    assertEqual(sp[0], 'c');
    assertEqual(L"\400"[0], 256);
    assertEqual(local[0], 'Z');
    assertEqual(local[1], 0);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("Wide literals");
    suite_add_test(test_wide);
    return suite_run();
}
