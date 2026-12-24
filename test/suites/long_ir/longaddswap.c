/* A long add whose second operand is the one in registers keeps it there and adds the first from its
   stack slot (long-add-swap). The register operand's store may then be dropped, so it is checked where
   it is read again later, and the carry through all four bytes is checked.
   longaddswap_asm.ok checks that the 8080 does not push the operand. */
#include "test.h"

typedef unsigned long u32;

static u32 g;
__attribute__((noinline)) u32 get(u32 v) { g += v; return v ^ 0x01010101UL; }

/* the running value is the second operand */
__attribute__((noinline)) u32 after(u32 a, u32 b, u32 c) { u32 t = b ^ c; return a + t; }
__attribute__((noinline)) u32 call2(u32 a) { u32 x = get(a); return x + get(a + 1); }
/* the register operand is read again after the add, and after a call */
__attribute__((noinline)) u32 again(u32 a, u32 b) { u32 t = a ^ b; u32 s = a + t; return s ^ t; }
__attribute__((noinline)) u32 again2(u32 a, u32 b) { u32 t = a ^ b; u32 s = a + t; get(s); return s - t + (t >> 8); }
__attribute__((noinline)) u32 twice(u32 a, u32 b) { u32 t = a & b; u32 s = a + t; u32 r = b + s; return r + t + s; }
__attribute__((noinline)) u32 self(u32 a, u32 b) { u32 t = a | b; return t + t; }
__attribute__((noinline)) u32 loop(u32 a, u32 b, unsigned char n)
{
    u32 s = 0;
    while (n--) { u32 t = (a ^ s) & b; s = s + t; a = b + t; b = a + (s ^ b); }
    return s ^ a ^ b;
}
__attribute__((noinline)) u32 branch(u32 a, u32 b, int k)
{
    u32 t = a ^ b, s = a + t;
    if (k) s += get(t); else s = b + s;
    return s + t;
}

struct node { struct node *l, *r; long item; };
static struct node n[7];
/* binary-trees' ItemCheck: a call result as the first operand (ADR 0072) */
__attribute__((noinline)) long item_check(struct node *t)
{
    if (!t->l) return t->item;
    return t->item + item_check(t->l) - item_check(t->r);
}

static void test_add(void)
{
    volatile u32 a = 0x12fffefdUL, b = 0xeddcba98UL;
    u32 x = a, y = b;
    unsigned char i;
    Assert(after(0x00ffffffUL, 1, 0) == 0x01000000UL, "carry all bytes");
    Assert(after(0xffffffffUL, 1, 0) == 0, "carry out");
    Assert(after(0x0000ff00UL, 0x0f00UL, 0x0ff00UL ^ 0x0f00UL ^ 0x100UL) == 0x0001FD00UL, "carry middle");
    g = 0;
    Assert(call2(0x1234ffffUL) == 0x2669FFFFUL && g == 0x2469ffffUL, "two calls");
    Assert(again(x, y) == 0xED000707UL, "read again");
    Assert(again2(x, y) == 0x13FF2241UL, "read again after a call");
    Assert(twice(x, y) == 0x1672E85AUL, "twice");
    Assert(self(x, y) == 0xFFFFFDFAUL, "itself");
    Assert(loop(x, y, 25) == 0xBA65FC00UL, "loop");
    Assert(branch(x, y, 1) == 0x0F68CD2BUL, "branch taken");
    Assert(branch(x, y, 0) == 0xFF23425FUL, "branch not taken");
    for (i = 0; i < 7; i++) n[i].item = (i & 1) ? -70000L * i : 65535L * i;
    for (i = 0; i < 3; i++) { n[i].l = &n[2 * i + 1]; n[i].r = &n[2 * i + 2]; }
    Assert(item_check(n) == 70000L, "tree");
}

int main(void)
{
    suite_setup("Long add with the register operand second");
    suite_add_test(test_add);
    return suite_run();
}
