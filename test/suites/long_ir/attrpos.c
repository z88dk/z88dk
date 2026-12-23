/* A function's attributes written after `static` or after the type were lost: the parameter list
   cleared them. attrpos_asm.ok checks that noinline, naked, deprecated and nodiscard still act
   there; a parameter's own attribute must not reach the function. It also checks that the z88dk_
   spellings of the calling conventions are taken. */
#include "test.h"

static unsigned char bytes[8];
static unsigned char *next;

static __attribute__((noinline)) unsigned char after_static(void) { return *next++; }
static unsigned char __attribute__((noinline)) after_type(void) { return *next++; }
static __attribute__((noinline)) unsigned char with_params(unsigned char a, unsigned char b)
{
    return (unsigned char)(a + b);
}
static __attribute__((deprecated)) void old_one(void) {}
static __attribute__((nodiscard)) int must_use(void) { return 1; }

#ifdef __Z80__
static __attribute__((naked)) void bare(void)
{
    __asm__("ret");
}
#endif

/* the z88dk_ spellings name the same conventions */
__attribute__((z88dk_callee)) int by_callee(int a, int b) { return a - b; }
__attribute__((__z88dk_fastcall__)) int by_fastcall(int a) { return a + 1; }
static __attribute__((noinline, z88dk_callee)) int by_callee_static(int a, int b) { return a - b; }

static unsigned char take_after_static(void) { return after_static(); }
static unsigned char take_after_type(void) { return after_type(); }

static void test_attrpos(void)
{
    unsigned char i;

    for (i = 0; i < 8; i++) bytes[i] = (unsigned char)(i * 3);
    next = bytes;
    Assert(take_after_static() == 0, "first");
    Assert(take_after_type() == 3, "second");
    Assert(with_params(bytes[2], bytes[3]) == 15, "parameters");
    Assert(by_callee(9, 4) == 5 && by_callee_static(9, 3) == 6, "z88dk_callee");
    Assert(by_fastcall(9) == 10, "z88dk_fastcall");
    old_one();
    must_use();
#ifdef __Z80__
    bare();
#endif
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Attributes after static or the type");
    suite_add_test(test_attrpos);
    return suite_run();
}
