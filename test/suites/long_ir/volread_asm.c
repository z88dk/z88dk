/* Every read of a volatile is made, as often as it is written, whether or not its value
   is used. The rule in the Makefile counts the accesses in each function: the name ends
   in the number expected. A wait must also still be a loop. An access is a line with
   the name of a volatile, or with a register as the address in the `reg_` functions,
   which use no parameter so that nothing else is read that way.
     - `volatile` before a typedef name was lost, so `while (fr < 4) ;` was deleted
     - so was a wait on an __sfr port, and a loop over a volatile local
     - two reads through a pointer or an index were made one
     - a member of a volatile struct was not volatile
     - copt dropped a load of a word that was followed by another
     - a store in a long by name read it first
     - two steps through one pointer were made one access, as were two stores of
       a long long */
#include <stdint.h>

typedef struct { uint8_t a; uint16_t b; } regs_t;

extern volatile uint16_t fr;
extern volatile uint8_t fb, va[4];
extern volatile uint32_t fl;
extern uint8_t volatile fp;
extern volatile regs_t rt;
extern volatile struct { uint8_t a; uint16_t b; } rs;
extern struct { uint8_t n; volatile uint8_t m; } rm;
extern volatile uint8_t *vp;
__sfr __at 0x10 port;
uint64_t nq;
uint16_t g;
uint8_t i;

#define HW (*(volatile uint8_t *)0x4000)

void wait_word_1(void)    { while (fr < 4) ; }
void wait_byte_1(void)    { while (fb < 4) ; }
void wait_not_1(void)     { while (!fb) ; }
void wait_post_1(void)    { while (fp != 2) ; }
void wait_do_1(void)      { do { } while (fb == 0); }
void wait_break_1(void)   { for (;;) if (fb >= 4) break; }
void wait_member_1(void)  { while (rt.a < 4) ; }
void wait_struct_1(void)  { while (rs.a < 4) ; }
void wait_field_1(void)   { while (!rm.m) ; }
void wait_element_1(void) { while (va[1] == 0) ; }
void wait_port_1(void)    { while (port & 1) ; }

void read_drop_1(void)    { fb; }
void read_member_1(void)  { rt.a; }
void read_element_1(void) { va[2]; }
void read_void_1(void)    { (void)rm.m; }
void read_sum_2(void)     { g = fb + fb; }
void read_over_2(void)    { uint8_t a = fb; a = fb; g = a; }
void read_unused_1(void)  { uint8_t a = fb; (void)a; }
void write_two_2(void)    { fb = g; fb = g; }
void write_port_2(void)   { port = 1; port = 2; }

void read_word_2(void)    { fr; fr; }
void read_word_over_2(void) { uint16_t a = fr; a = fr; g = a; }
void write_word_2(void)   { fr = g; fr = 0; }

/* two lines each, one for a half */
void read_long_4(void)    { fl; fl; }
void write_long_4(void)   { fl = g; fl = 0; }

void reg_wait_fixed_1(void) { while (HW & 1) ; }
void reg_wait_ptr_1(void)   { while (*vp & 1) ; }
void reg_fixed_2(void)      { g = HW; g = HW; }
void reg_drop_1(void)       { *vp; }
void reg_over_2(void)       { uint8_t a = *vp; a = *vp; g = a; }
void reg_index_2(void)      { g = va[i] + va[i]; }

void reg_step_ptr_4(void)   { volatile uint8_t *p = vp; (*p)++; (*p)++; }
void reg_step_read_ptr_3(void) { volatile uint8_t *p = vp; (*p)++; g = *p; }
void write_quad_2(void)     { volatile uint64_t *p = &nq; *p = 5; *p = 5; }

void wait_delay_0(void)     { volatile uint8_t d; for (d = 0; d < 200; d++) ; }
