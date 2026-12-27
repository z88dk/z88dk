#include <stdint.h>
#include "test.h"

/* ix is the caller's frame pointer, in code from 80cc and sdcc */

extern uint16_t mode_ix(int *mode) __z88dk_fastcall;
extern uint8_t bios_calls;

static void test_mode_change_keeps_ix(void)
{
    int mode;

    for (mode = 0; mode < 3; ++mode) {
        bios_calls = 0;
        assertEqual(mode_ix(&mode), 0x1234);
        assertEqual(bios_calls, 1);
    }
}

int main(int argc, char *argv[])
{
    suite_setup("PC-8801 console");
    suite_add_test(test_mode_change_keeps_ix);
    return suite_run();
}
