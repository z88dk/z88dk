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
#else
int f(void) { return a->x + 2[n] + +i; }
#endif
