/* Address constants in static initialisers. The offset was scaled by the size of the
   object's own element, whatever cast or `&` was applied to it, and members, `+ n`
   after `&` and two-step sums were not accepted. */
#include "test.h"

struct S { int a; int b[3]; char c; long l; };
struct N { struct S in[2]; int tail; };
typedef int (*fn_t)(int);

char bytes[12];
int words[6] = { 10, 20, 30, 40, 50, 60 };
long longs[3];
int grid[3][4];
struct S recs[4];
struct N nest;
int one;
extern int later[5];
int *ptr = words;
int add1(int x) { return x + 1; }
int add2(int x) { return x + 2; }

int  *c_int = (int *)bytes + 2;
long *c_long = (long *)bytes + 1;
char *c_char = (char *)words + 3;
char *c_outer = (char *)(words + 1);
char *c_two = (char *)((int *)bytes + 1) + 1;
struct S *r_next = &recs[1] + 1;
struct S *r_plain = recs + 3;
int  *m_elem = &recs[2].b[1] + 1;
int  *m_decay = recs[1].b + 2;
int  *n_deep = &nest.in[1].b[2];
int  *n_tail = &nest.tail - 1;
long *m_long = &recs[1].l;
int (*g_row)[4] = &grid[1] + 1;
int  *g_elem = grid[2] + 3;
int (*w_all)[6] = &words + 1;
int  *o_past = &one + 1;
int  *sum = words + 1 + 2 - 1;
int  *neg = words + 3 - (4 - 2);
int  *star = &*words;
int  *ext = later + 2;
void *v_ptr = &words[4];
const char *s_mid = "abcdef" + 1 + 2;
const char *s_sub = &"abcdef"[1] + 2;
const char *s_plain = "xyz";
int  *nul = 0;
fn_t funcs[] = { add1, &add2, (fn_t)add1 };
int *table[] = {
    words,
    &words[1]
        + 1,
    (int *)bytes
        + 1,
    [4] = words + 5
};
struct { const char *name; int *p; fn_t f; } rows[] = {
    { "first", words + 1, add1 },
    { "second" + 1, &recs[1].a + 1,
      add2 }
};
char *fixed[] = {
    (char *)0x4000,
    (char *)words + 1,
    (char *)(0x5000 + 2)
};
int later[5] = { 1, 2, 3, 4, 5 };

/* an address in an integer of its size */
int  i_addr = (int)&one;
unsigned i_sum = (unsigned)&words[1] + 1;
unsigned i_fn = (unsigned)add1;
unsigned i_tab[] = { (unsigned)words, (unsigned)&recs[1].c,
    (unsigned)bytes + 3
};
struct { unsigned at; char n; } i_rows[] = { { (unsigned)&one, 1 }, { (unsigned)longs, 2 } };

#define OFF(p, base) ((int)((char *)(p) - (char *)(base)))

static void test_casts(void)
{
    Assert(OFF(c_int, bytes) == 4, "(int *)char array + 2");
    Assert(OFF(c_long, bytes) == 4, "(long *)char array + 1");
    Assert(OFF(c_char, words) == 3, "(char *)int array + 3");
    Assert(OFF(c_outer, words) == 2, "cast of a sum");
    Assert(OFF(c_two, bytes) == 3, "two casts");
}

static void test_address(void)
{
    Assert(r_next == &recs[2] && r_plain == &recs[3], "struct array");
    Assert(m_elem == &recs[2].b[2] && m_decay == &recs[1].b[2], "member array");
    Assert(n_deep == &nest.in[1].b[2], "nested member");
    Assert(OFF(n_tail, &nest) == 2 * (int)sizeof(struct S) - 2, "member minus one");
    Assert(m_long == &recs[1].l, "long member");
    Assert(g_row == &grid[2] && g_elem == &grid[2][3], "rows");
    Assert(OFF(w_all, words) == 12 && OFF(o_past, &one) == 2, "one past");
    Assert(*sum == 30 && *neg == 20 && *star == 10, "sums");
    Assert(*ext == 3 && *(int *)v_ptr == 50 && nul == 0, "extern, void * and null");
}

static void test_strings(void)
{
    Assert(*s_mid == 'd' && *s_sub == 'd' && s_plain[2] == 'z', "strings");
}

static void test_tables(void)
{
    Assert(funcs[0](1) == 2 && funcs[1](1) == 3 && funcs[2](5) == 6, "functions");
    Assert(*table[0] == 10 && *table[1] == 30 && table[2] == (int *)bytes + 1, "split lines");
    Assert(table[3] == 0 && *table[4] == 60, "designated");
    Assert(fixed[0] == (char *)0x4000 && fixed[2] == (char *)0x5002, "fixed addresses");
    Assert(OFF(fixed[1], words) == 1, "between fixed addresses");
    Assert(rows[0].name[0] == 'f' && *rows[0].p == 20 && rows[0].f(1) == 2, "row 0");
    Assert(rows[1].name[0] == 'e' && rows[1].p == &recs[1].b[0] && rows[1].f(1) == 3, "row 1");
}

static int in_block(int k)
{
    static int own[4] = { 5, 6, 7, 8 };
    static int *sp = own + 1;
    static char *cp = (char *)own + 4;
    int *autos[3] = { words + 2, (int *)bytes + 1, &own[2] + 1 };
    int *mixed[2] = { &k, (int *)((char *)words + 2) };

    if (*sp != 6 || *(int *)cp != 7) return 1;
    if (*autos[0] != 30 || autos[1] != (int *)bytes + 1 || *autos[2] != 8) return 2;
    if (*mixed[0] != k || *mixed[1] != 20) return 3;
    return 0;
}

static void test_integers(void)
{
    static unsigned own = (unsigned)&grid[1][1];

    Assert(i_addr == (int)&one && i_sum == (unsigned)words + 3, "object and sum");
    Assert((*(fn_t)i_fn)(4) == 5, "function");
    Assert(i_tab[0] == (unsigned)words && i_tab[1] == (unsigned)&recs[1].c
           && i_tab[2] == (unsigned)&bytes[3], "table");
    Assert(i_rows[0].at == (unsigned)&one && i_rows[1].at == (unsigned)longs && i_rows[1].n == 2, "struct");
    Assert(own == (unsigned)&grid[1][1], "in a function");
}

static void test_block(void) { Assert(in_block(9) == 0, "in a function"); Assert(*ptr == 10, "pointer"); }

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Address constants");
    suite_add_test(test_casts);
    suite_add_test(test_address);
    suite_add_test(test_strings);
    suite_add_test(test_tables);
    suite_add_test(test_integers);
    suite_add_test(test_block);
    return suite_run();
}
