/* A pointer to one type used as a pointer to another without a cast is warned about in an argument, an initialiser
   and a return, as in an assignment. The Makefile counts the warnings: 17 with BAD, and none without. */
#include <stddef.h>

struct a { int x; } sa;
struct b { int x; };
int  i, ia[3];
char c[4], m[2][4];
void take(char *p);
void takev(const void *p);
void call(int (*f)(const void *, const void *));
int  cmp(const void *a, const void *b);
int  f1(int x);

#ifdef BAD
char *g1 = ia;
char *g2 = &i;
char *g3[2] = { "a", &i };
struct { char *p; } g4 = { &i };
struct b *g5 = &sa;
void (*g6)(void) = f1;
char *r1(void) { return &i; }
void args(int *q, void (*fp)(char *))
{
    char *l1 = q;
    static char *l2 = ia;
    char *l3[1] = { q };
    take(q);
    take(ia);
    take(&c);
    fp(q);
    l1 = q;
}
char s1[3];
unsigned char *g7 = s1;
int *g8 = "ab";
#else
unsigned char *u1 = "ab", *u2[2] = { "a", ("b") };
struct { const unsigned char *p; } u3 = { "ab" };
void ustr(void) { const unsigned char *l = "ab"; static unsigned char *k = "ab"; unsigned char *m2[1] = { "ab" }; }
char *g1 = c, *g2 = &c[1], *g3[2] = { "a", 0 }, *g4 = (char *)&i, *g5 = NULL;
char (*g6)[4] = m, (*g7)[3] = &"ab";
int  (*g8)[3] = &ia, (*g9)[3] = &L"ab", (*g10)(int) = f1, (*g11)(int) = &f1;
void *g12 = &i;
struct a *g13 = &sa;
char *r1(void) { return m[1]; }
void *r2(void) { return &i; }
char *r3(void) { return 0; }
void args(char *q, void *v, void (*fp)(char *))
{
    char *l1 = q, *l2 = v, *l3[2] = { q, m[0] };
    const char *l4 = q;
    take(q); take(c); take(v); take(0); take(NULL); take("ab"); take((char *)&i); take(*g6);
    takev(&i); takev(ia); takev(l4); takev(m);
    call(cmp); call(&cmp); call(NULL);
    fp(q);
}
#endif
