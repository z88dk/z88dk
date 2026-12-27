#include <stdint.h>
#include "test.h"

extern void bit_beep(int duration, int period) __smallc;
extern void set_interrupts(uint8_t on) __z88dk_fastcall;
extern uint8_t get_interrupts(void);
extern uint8_t beeps;

static void test_interrupts_stay_on(void)
{
    uint8_t on;

    beeps = 0;
    set_interrupts(1);
    bit_beep(10, 100);
    on = get_interrupts();
    set_interrupts(0);
    assertEqual(on, 1);
    assertEqual(beeps, 1);
}

static void test_interrupts_stay_off(void)
{
    uint8_t on;

    set_interrupts(0);
    bit_beep(10, 100);
    on = get_interrupts();
    set_interrupts(0);
    assertEqual(on, 0);
}

int main(int argc, char *argv[])
{
    suite_setup("ZX beeper");
    suite_add_test(test_interrupts_stay_on);
    suite_add_test(test_interrupts_stay_off);
    return suite_run();
}
