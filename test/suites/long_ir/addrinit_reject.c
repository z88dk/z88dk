/* A pointer's static initialiser must be an address constant. The value of an object,
   a whole struct, and an element reached through a pointer object, were accepted. BAD is the
   initialiser, from the Makefile. The default is one that must build. */
struct S { int *z; int v[3]; int n; } s, *sp;
int *p, x, a[4];
#ifndef BAD
#define BAD a + 1
#endif
int *q = BAD;
