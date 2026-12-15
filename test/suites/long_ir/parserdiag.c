/* Compile-only diagnostics for incomplete types. The default file must
 * build; each -DCASE=n must fail with the named diagnostic (see the
 * parserdiag.ok rule in the Makefile). */
#if !defined(CASE) || CASE == 0

/* A tentative definition may name an incomplete type that is completed
 * later in the file, and member access is fine once completed. */
struct later;
static struct later completed;
struct later { int x; };

struct done { int a; };

int f(void)
{
	struct later *p = &completed;
	return p->x + (int)sizeof((struct done *)0)->a;
}

#elif CASE == 1
/* Member access on an incomplete type. */
struct self;
int f(void) { return ((struct self *)0)->a; }

#elif CASE == 2
/* A tentative definition whose type is never completed. */
struct never;
static struct never incomplete;
int f(void) { return 0; }

#elif CASE == 3
/* The value of an lvalue of incomplete type is never needed. */
struct opaque;
void f(struct opaque *p) { *p; }

#elif CASE == 4
/* sizeof of an incomplete type name. */
struct opaque;
int f(void) { return (int)sizeof(struct opaque); }

#elif CASE == 5
/* sizeof of an incomplete lvalue. */
struct opaque;
int f(struct opaque *p) { return (int)sizeof *p; }

#else
#error "unknown CASE"
#endif
