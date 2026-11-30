/*
 * zsdcc -SO3 peephole rules that read A after a load into A has replaced
 * it. This suite always builds with zsdcc, at -SO3 and with
 * --opt-code-size. run_at() and sink() are in sink.c, so that zsdcc
 * compiles attr() and text() as in the reports.
 */

#include "test.h"
#include <stdint.h>
#include <setjmp.h>

uint8_t pclr, pset;
uint32_t rend;
uint8_t rkey;

extern uint16_t cells[];
extern uint8_t ncells, maxcells;
extern jmp_buf sink_full;

uint8_t run_at(uint32_t fc);
void sink(uint16_t cell);

/* #3337: z88dk-606e moved the read of A after "ld a,(_pset)". */
uint16_t attr(uint8_t k)
{
    return (uint16_t)((k & ~pclr) | pset) << 8;
}

/* #3338: z88dk-397k3 emitted "or a,(_pset)", which z80asm assembles as an
 * immediate, the low byte of &pset. With 397k3 fixed, z88dk-414d read A
 * after "ld a,(_pset)". sink() leaves the loop with longjmp. */
void text(uint32_t fc)
{
    uint8_t k;

    for (;; fc++) {
        k = fc < rend ? rkey : run_at(fc);
        sink((uint16_t)((k & ~pclr) | pset) << 8);
    }
}

void test_attr(void)
{
    pclr = 0x0f;
    pset = 0x80;
    assertEqual(attr(0x31), 0xb000);
    assertEqual(attr(0x0f), 0x8000);
    pset = 0x01;
    assertEqual(attr(0x40), 0x4100);
}

void test_text(void)
{
    pclr = 0x0f;
    pset = 0x02;
    rend = 2;
    rkey = 0x50;
    ncells = 0;
    maxcells = 4;
    if (setjmp(sink_full) == 0)
        text(0);
    assertEqual(ncells, 4);
    assertEqual(cells[0], 0x5200);
    assertEqual(cells[1], 0x5200);
    assertEqual(cells[2], 0x0200);
    assertEqual(cells[3], 0x0200);
}

int suite_peep(void)
{
    suite_setup("zsdcc peephole Tests");

    suite_add_test(test_attr);
    suite_add_test(test_text);

    return suite_run();
}

int main(void)
{
    int res = 0;

    res += suite_peep();

    exit(res);
    return res;
}
