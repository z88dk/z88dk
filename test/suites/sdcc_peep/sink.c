/* Helpers for sdcc_peep.c, kept in their own file. */

#include <stdint.h>
#include <setjmp.h>

uint16_t cells[4];
uint8_t ncells, maxcells;
jmp_buf sink_full;

uint8_t run_at(uint32_t fc)
{
    return (uint8_t)fc;
}

void sink(uint16_t cell)
{
    cells[ncells++] = cell;
    if (ncells == maxcells)
        longjmp(sink_full, 1);
}
