/* A struct member that only ever takes one constant is replaced by it. Its
   definition used to leave an `ld hl,N` that nothing read. deadconst_asm.ok
   checks the text. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

struct rec {
    u8 count;
    u16 mark;
    u8 (*input)(void);
};

static u8 ticks;

static u8 next(void) { return ++ticks; }

static inline void step(struct rec *r)
{
    if (r->count == 0) {
        r->count = r->input();
        r->mark = 0x8001;
    }
    r->count--;
}

static void kernel(u16 *out, u8 n)
{
    struct rec r;
    u8 i;

    r.input = next;
    r.count = 0;
    for (i = 0; i < n; i++)
        step(&r);
    out[0] = r.count;
    out[1] = r.mark;
}

static u16 out[2];

static void test_deadconst(void)
{
    kernel(out, 4);
    /* refills at passes 0, 1 and 3 */
    Assert(out[0] == 2 && out[1] == 0x8001, "count and mark");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Unread constant load");
    suite_add_test(test_deadconst);
    return suite_run();
}
