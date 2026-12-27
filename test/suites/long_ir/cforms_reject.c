/* cforms_reject: the default compiles; each of the others must not. What makes the
   forms of cforms.c valid must not let these through. */
struct s { int x; } a[2], one, *p;
int i, n[4];
long l;

#if BAD == 1
int f(void) { return one->x; }                  /* a struct is no pointer */
#elif BAD == 2
int f(void) { return n->x; }
#elif BAD == 3
int f(void) { return i[l]; }
#elif BAD == 4
void f(void) { +i = 1; }
#elif BAD == 5
int f(void) { return +p; }
#elif BAD == 6
int f(void) { struct t { int a; }; struct t { long a; }; return 0; }
#elif BAD == 7
int f(void) { { struct t { int a; } z; z.a = 1; } { struct t z; } return 0; }
#elif BAD == 8
int f(void) { return ((int)i)(4); }
#elif BAD == 9
char *w = L"ab" U"cd";
#elif BAD == 10
char w[] = L"ab";
#elif BAD == 11
int w[] = "ab";
#elif BAD == 12
static foo_t w;
#elif BAD == 13
int m[3]; long m[];
#elif BAD == 14
extern int q[]; int f(void) { return sizeof(q); }
#elif BAD == 15
int f(void) { enum e { A }; struct e { int z; }; return 0; }
#elif BAD == 16
int c = '';
#elif BAD == 17
void h(struct P { int a; } *p); struct P z;
#elif BAD == 18
void h(struct P { int a; } *p); void h(struct P { long a; } *p) { }
#elif BAD == 19
void h(void) { char *a[2] = { L"a" }; }
#elif BAD == 20
struct { char *s; int n; } w = { L"a", 1 };
#elif BAD == 21
int *w = U"ab";
#elif defined(WIDEARGS)
/* four warnings: the argument is a wide string, and the parameter points to something else */
void g(char *p); void u(int *p); void v(void *p); int pf(const char *s, ...);
void h(void)
{
    void (*fp)(char *) = g;

    g(L"ab"); g(L"ab" + 1); fp(u"ab"); pf(L"ab");
    g((char *)L"ab"); g("ab"); u(L"ab"); v(L"ab"); pf("ab", L"ab");
}
#else
int *wi = L"ab", *we = &L"ab"[1], (*wa)[3] = &L"ab"; void *wv = L"ab"; char *wc = (char *)L"ab" + 2;
int f(void) { return a->x + 2[n] + +i; }
#endif
