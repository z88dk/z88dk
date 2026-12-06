/* Field offsets reached through a pointer: 8085 adds them with LDHI (an
 * unsigned byte, 4..255) and the other CPUs with an add or an inc chain. Byte,
 * word and long fields at the edges of that range, read and written through the
 * pointer, with a neighbouring field checked so a wrong address shows.
 */
#include "test.h"

struct big {
    unsigned char  pad0[3];
    unsigned char  b4;          /* offset 3  */
    unsigned int   w4;          /* offset 4  */
    unsigned long  l8;          /* offset 6  */
    unsigned char  pad1[30];
    unsigned int   w40;         /* offset 40 */
    unsigned long  l42;         /* offset 42 */
    unsigned char  pad2[200];
    unsigned char  b246;        /* offset 246 */
    unsigned int   w247;        /* offset 247 */
    unsigned long  l249;        /* offset 249 */
    unsigned char  tail;        /* offset 253 */
};

static struct big g;

static unsigned char rb(struct big *p) { return p->b246; }
static unsigned int  rw4(struct big *p) { return p->w4; }
static unsigned int  rw40(struct big *p) { return p->w40; }
static unsigned int  rw247(struct big *p) { return p->w247; }
static unsigned long rl8(struct big *p) { return p->l8; }
static unsigned long rl42(struct big *p) { return p->l42; }
static unsigned long rl249(struct big *p) { return p->l249; }

static void wr(struct big *p)
{
    p->w4 = 0x1234; p->l8 = 0x89abcdefUL;
    p->w40 = 0x4321; p->l42 = 0x01020304UL;
    p->b246 = 0x5a; p->w247 = 0xbeef; p->l249 = 0xdeadbeefUL;
}

static void test_read(void)
{
    g.b4 = 1; g.w4 = 0x1111; g.l8 = 0x22222222UL;
    g.w40 = 0x3333; g.l42 = 0x44444444UL;
    g.b246 = 0x55; g.w247 = 0x6666; g.l249 = 0x77777777UL; g.tail = 9;
    Assert(rw4(&g) == 0x1111, "w4");
    Assert(rl8(&g) == 0x22222222UL, "l8");
    Assert(rw40(&g) == 0x3333, "w40");
    Assert(rl42(&g) == 0x44444444UL, "l42");
    Assert(rb(&g) == 0x55, "b246");
    Assert(rw247(&g) == 0x6666, "w247");
    Assert(rl249(&g) == 0x77777777UL, "l249");
}

static void test_write(void)
{
    memset(&g, 0, sizeof g);
    wr(&g);
    Assert(g.w4 == 0x1234 && g.l8 == 0x89abcdefUL, "w4/l8 stored");
    Assert(g.w40 == 0x4321 && g.l42 == 0x01020304UL, "w40/l42 stored");
    Assert(g.b246 == 0x5a && g.w247 == 0xbeef && g.l249 == 0xdeadbeefUL, "tail stored");
    Assert(g.b4 == 0 && g.tail == 0 && g.pad1[0] == 0 && g.pad2[0] == 0, "neighbours intact");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("pointer field offsets 4..255");
    suite_add_test(test_read);
    suite_add_test(test_write);
    return suite_run();
}
