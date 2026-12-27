#include <stdint.h>
#include "test.h"

/*
 * Clearing the text screen writes a space and an attribute for each cell of it, from
 * port 0x3000 and 0x2000, and nothing past them: the graphics planes start at 0x4000,
 * and the model does not clear them as the machine's write to all the planes does.
 */

extern void cls(void);
extern uint8_t port_get(uint16_t port) __z88dk_fastcall;
extern uint8_t console_size[2];         /* columns, rows */

static void check(uint8_t columns)
{
    uint16_t p;
    uint8_t marks = 0;

    console_size[0] = columns;
    console_size[1] = 25;
    cls();
    for (p = 0x4000; p < 0x6000; ++p)
        marks |= port_get(p);
    assertEqual(marks, 0);
}

static void test_40_columns(void)
{
    check(40);
}

static void test_80_columns(void)
{
    check(80);
}

int main(int argc, char *argv[])
{
    suite_setup("X1 console");
    suite_add_test(test_40_columns);
    suite_add_test(test_80_columns);
    return suite_run();
}
