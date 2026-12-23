/* Members of a local struct reached through an inlined pointer parameter. The pointer is a copy of
   the local's address, and a member is that copy plus a constant: both have to be seen as frame
   addresses, so the accesses (and stores of constants) use (ix+d). framememb_asm.ok checks the
   text. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

struct rec {
    u16 head;
    u8 count;
    u8 up;
    u16 word;
    u8 pad[6];
    u8 last;
    u8 (*input)(void);
};

static u8 ticks;

static u8 next(void) { return ++ticks; }

static inline void step(struct rec *r)
{
    if (r->count == 0) {
        r->count = r->input();
        r->word = 0x1234;
        r->last = 0;
    }
    r->count--;
    r->up++;
    r->last = (u8)(r->last + r->input());
}

static void kernel(u16 *out, u8 n)
{
    struct rec r;
    u8 i;

    r.input = next;
    r.head = 0xbeef;
    r.count = 0;
    r.up = 250;
    r.word = 0xff80;
    r.last = 0xff;
    out[0] = r.word;
    for (i = 0; i < n; i++)
        step(&r);
    out[1] = r.head;
    out[2] = r.count;
    out[3] = r.up;
    out[4] = r.word;
    out[5] = r.last;
}

static u16 out[6];

/* the address is passed on, so the constants have to be stored */
struct pair {
    u8 a;
    u16 w;
    u16 x;
};

static struct pair seen;

static void keep(const struct pair *p) { seen = *p; }

static void fill(void)
{
    struct pair p;

    p.a = 200;
    p.w = 0x8001;
    p.x = 0x1234;
    keep(&p);
}

static void test_framememb(void)
{
    ticks = 0;
    kernel(out, 0);
    Assert(out[0] == 0xff80 && out[1] == 0xbeef, "constant words");
    Assert(out[2] == 0 && out[3] == 250 && out[4] == 0xff80 && out[5] == 0xff, "constant bytes");

    ticks = 0;
    kernel(out, 8);
    /* refills at passes 0, 1 and 4 */
    Assert(out[0] == 0xff80 && out[1] == 0xbeef, "untouched members");
    Assert(out[4] == 0x1234, "word stored through the pointer");
    Assert(out[3] == 2, "byte incremented past 255");
    Assert(out[2] == 3, "count decremented");
    Assert(out[5] == 8 + 9 + 10 + 11, "byte accumulated");
}

static void test_constants(void)
{
    fill();
    Assert(seen.a == 200 && seen.w == 0x8001 && seen.x == 0x1234, "constants stored");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Members of a local struct through an inlined pointer");
    suite_add_test(test_framememb);
    suite_add_test(test_constants);
    return suite_run();
}
