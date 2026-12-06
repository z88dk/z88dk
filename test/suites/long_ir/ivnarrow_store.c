/* A loop counter kept in a byte must not be stored as a byte into an int
 * location: the store writes the width of its value, so the high byte of the
 * target kept its old contents. Each shape stores the counter inside its own
 * loop, into a global, a pointer, a field, an array element and a parameter
 * pointer, over a poisoned target (0x7777).
 */
#include "test.h"
int gi; int ga[8]; long gl; unsigned gu; int *gp = &gi; unsigned long gul;
struct S { int a; int b; } gs_;
int gsink;
void sink(int x) { gsink += x; }
static void pre(void) { gi = 0x7777; gu = 0x7777; gl = 0x77777777L; gul = 0x77777777UL; ga[3] = 0x7777; gs_.b = 0x7777; gsink = 0; }
static void m_glob(void)  { int i; for (i = 0; i < 100; i++) { gi = i; } }
static void m_ptr(void)   { int i; for (i = 0; i < 100; i++) { *gp = i; } }
static void m_uns(void)   { int i; for (i = 0; i < 100; i++) { gu = i; } }
static void m_long(void)  { int i; for (i = 0; i < 100; i++) { gl = i; } }
static void m_ulong(void) { int i; for (i = 0; i < 100; i++) { gul = i; } }
static void m_field(void) { int i; for (i = 0; i < 100; i++) { gs_.b = i; } }
static void m_param(int *p) { int i; for (i = 0; i < 100; i++) { p[0] = i; } }
static void m_arr(void)   { int i; for (i = 0; i < 100; i++) { ga[3] = i; } }
static void m_copy(void)  { int i, j = 0; for (i = 0; i < 100; i++) { j = i; sink(j); } gi = j; }
static void m_call(void)  { int i; for (i = 0; i < 100; i++) { sink(i); } }
static void m_ret(void)   { int i; for (i = 0; i < 100; i++) { gsink += i; } }
static int  m_retv(void)  { int i; for (i = 0; i < 100; i++) { if (gsink == i) return i; } return -1; }
static void t_glob(void){ pre(); m_glob(); assertEqual(gi, 99); }
static void t_ptr(void){ pre(); m_ptr(); assertEqual(gi, 99); }
static void t_uns(void){ pre(); m_uns(); assertEqual(gu, 99); }
static void t_long(void){ pre(); m_long(); assertEqual((int)(gl >> 16), 0); assertEqual((int)gl, 99); }
static void t_ulong(void){ pre(); m_ulong(); assertEqual((int)(gul >> 16), 0); assertEqual((int)gul, 99); }
static void t_field(void){ pre(); m_field(); assertEqual(gs_.b, 99); }
static void t_param(void){ pre(); m_param(&gi); assertEqual(gi, 99); }
static void t_arr(void){ pre(); m_arr(); assertEqual(ga[3], 99); }
static void t_copy(void){ pre(); m_copy(); assertEqual(gi, 99); assertEqual(gsink, 4950); }
static void t_call(void){ pre(); m_call(); assertEqual(gsink, 4950); }
static void t_ret(void){ pre(); m_ret(); assertEqual(gsink, 4950); }
static void t_retv(void){ pre(); gsink = 42; assertEqual(m_retv(), 42); }
int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("narrowed counter stores");
 suite_add_test(t_glob); suite_add_test(t_ptr); suite_add_test(t_uns); suite_add_test(t_long); suite_add_test(t_ulong); suite_add_test(t_field); suite_add_test(t_param); suite_add_test(t_arr); suite_add_test(t_copy); suite_add_test(t_call); suite_add_test(t_ret); suite_add_test(t_retv);
    return suite_run();
}
