/* A function marked pure, const, [[reproducible]] or [[unsequenced]] (sys/compiler.h:
 * __z88dk_pure, __z88dk_const) is taken as having no effect but its result, whether or
 * not its body has been seen: a loop-invariant call to it is made once (ADR 0171) and an
 * unused call is dropped. The mark counts on the prototype, on a later redeclaration
 * that omits it, and on the definition alone. hoist_* must lose the call to their loop;
 * keep_* must keep it and still give the right answer (a function without the mark, a
 * store in the loop). The functions are defined after their callers, so the compiler
 * cannot have worked the purity out from the body. The makefile reads the asm.
 */
#include "test.h"

#define NI __attribute__((noinline))
typedef unsigned char u8;
typedef unsigned int u16;

static u8 buf[64];
static u16 gk = 3;

NI u16 pa_help(u16 x);                                 /* unmarked */

extern u16 pa_sum(const u8 *p, u16 n) __attribute__((pure));
extern u16 pa_const(u16 x) __attribute__((const));
extern u16 pa_repro(u16 x) [[reproducible]];
extern u16 pa_unseq(u16 x) [[unsequenced]];
extern u16 pa_redecl(u16 x) __attribute__((pure));
extern u16 pa_redecl(u16 x);                           /* the mark is kept */
NI u16 pa_proto_plain(u16 x);                          /* the definition carries it */
NI u16 pa_plain(u16 x);                                /* no mark anywhere */

NI u16 hoist_pure(void)   { u16 a = 0, r; for (r = 0; r < 9; r++) a ^= pa_sum(buf, 64); return a; }
NI u16 hoist_const(u16 k) { u16 a = 0, r; for (r = 0; r < 9; r++) a ^= pa_const(k);     return a; }
NI u16 hoist_repro(u16 k) { u16 a = 0, r; for (r = 0; r < 9; r++) a ^= pa_repro(k);     return a; }
NI u16 hoist_unseq(u16 k) { u16 a = 0, r; for (r = 0; r < 9; r++) a ^= pa_unseq(k);     return a; }
NI u16 hoist_redecl(u16 k){ u16 a = 0, r; for (r = 0; r < 9; r++) a ^= pa_redecl(k);    return a; }
NI u16 keep_plain(u16 k)  { u16 a = 0, r; for (r = 0; r < 9; r++) a ^= pa_plain(k);     return a; }
NI u16 keep_store(void)
{
    u16 a = 0, r;
    for (r = 0; r < 9; r++) { buf[0] = (u8)r; a ^= pa_sum(buf, 64); }
    return a;
}
NI void drop_unused(void) { pa_sum(buf, 64); }

NI u16 pa_help(u16 x) { return x * 3 + gk; }
NI u16 pa_sum(const u8 *p, u16 n) { u16 s = 0; while (n--) s += *p++; return s; }
NI u16 pa_const(u16 x) { return x * 7 + 1; }
NI u16 pa_repro(u16 x) { return x * 5 + 2; }
NI u16 pa_unseq(u16 x) { return x * 9 + 3; }
NI u16 pa_redecl(u16 x) { return x * 11 + 4; }
/* the body calls something the compiler cannot show is pure: only the mark says so */
NI __attribute__((pure)) u16 pa_proto_plain(u16 x) { return pa_help(x) + 1; }
NI u16 pa_plain(u16 x) { return pa_help(x) + 2; }

NI u16 hoist_def_only(u16 k) { u16 a = 0, r; for (r = 0; r < 9; r++) a ^= pa_proto_plain(k); return a; }

static volatile u16 vi;
static u16 ref_xor(u16 v, u16 n) { u16 a = 0; for (vi = 0; vi < n; vi++) a ^= v; return a; }

static void test_hoist(void)
{
    u16 i, ks[3] = { 0, 3, 0x1234 };
    for (i = 0; i < sizeof buf; i++) buf[i] = (u8)(i * 3 + 1);
    Assert(hoist_pure() == ref_xor(pa_sum(buf, 64), 9), "pure, on the prototype");
    for (i = 0; i < 3; i++) {
        u16 k = ks[i];
        Assert(hoist_const(k) == ref_xor(k * 7 + 1, 9), "const");
        Assert(hoist_repro(k) == ref_xor(k * 5 + 2, 9), "[[reproducible]]");
        Assert(hoist_unseq(k) == ref_xor(k * 9 + 3, 9), "[[unsequenced]]");
        Assert(hoist_redecl(k) == ref_xor(k * 11 + 4, 9), "kept across a redeclaration");
        Assert(hoist_def_only(k) == ref_xor(k * 3 + gk + 1, 9), "marked on the definition only");
        Assert(keep_plain(k) == ref_xor(k * 3 + gk + 2, 9), "no mark");
    }
    drop_unused();
}

static void test_keep(void)
{
    u16 i, exp = 0, s;
    volatile u16 vs;
    for (i = 0; i < sizeof buf; i++) buf[i] = (u8)(i * 3 + 1);
    for (i = 0; i < 9; i++) {
        buf[0] = (u8)i;
        for (vs = 0, s = 0; s < 64; s++) vs += buf[s];
        exp ^= vs;
    }
    for (i = 0; i < sizeof buf; i++) buf[i] = (u8)(i * 3 + 1);
    Assert(keep_store() == exp, "a store in the loop");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("pure and const function attributes");
    suite_add_test(test_hoist);
    suite_add_test(test_keep);
    return suite_run();
}
