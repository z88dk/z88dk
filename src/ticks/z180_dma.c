/*
 * Z180 DMA0 and DMA1 for z88dk-ticks.
 *
 * Channel 0 copies between 20-bit physical addresses, or between memory
 * and a 16-bit I/O port. Channel 1 is memory to or from I/O only.
 * Addresses bypass the MMU. BCR holds the remaining count. A write
 * replaces it, including while the channel is enabled. 0 means 65536.
 *
 * A memory-to-memory burst (DMODE MMOD) finishes in the write that
 * finds MMOD set and channel 0 enabled. Cycle steal moves one byte
 * for each 3 CPU states. States left over from one instruction count
 * toward the next byte. Each byte is 6 states plus the DCNTL waits
 * on that byte. Memory waits are 0 to 3. I/O waits are 0, 2, 3, or 4.
 * CPU opcode times stay on the zero-wait table.
 *
 * DWE1 and DWE0 must be written as 0 for that write to change DE1 or
 * DE0. Both read back as 1. DME is 1 while either DE bit is 1.
 * NMI, /TEND, and the DMA interrupt are not taken. A program that
 * waits for that interrupt runs until -counter.
 *
 * There is no /DREQ pin. Memory-to-memory ignores DMS. Level-sensitive
 * I/O runs while it is enabled. Edge-sensitive I/O does not transfer.
 * IAR1B keeps the written byte. Its /DREQ, TOUT, and alternating
 * controls are not modelled.
 *
 * A burst stops after 65536 bytes. A channel that writes its own BCR
 * stays enabled. The host does not spin.
 */

#include "ticks.h"

#define DE1  0x80
#define DE0  0x40
#define DWE1 0x20
#define DWE0 0x10
#define DIE1 0x08
#define DIE0 0x04

static int      model_on;
static int      in_dma;
static long long charged;
static int      slot_states;

static uint32_t sar0, dar0, mar1;
static uint16_t iar1, bcr0, bcr1;
static int      len0, len1;
static uint8_t  de0, de1, die0, die1;
static uint8_t  dmode, dcntl;
static uint8_t  iar1b;

static int mem_wait(void)
{
    return (dcntl >> 6) & 3;
}

static int io_wait(void)
{
    static const int tab[4] = { 0, 2, 3, 4 };
    return tab[(dcntl >> 4) & 3];
}

static uint32_t bump(uint32_t addr, int mode)
{
    if ( mode == 0 )
        return (addr + 1) & 0xfffff;
    if ( mode == 1 )
        return (addr - 1) & 0xfffff;
    return addr;
}

/* DMS selects edge. There is no /DREQ pin, so edge does not run. */
static int io_runs(int ch)
{
    return (dcntl & (ch ? 0x08 : 0x04)) == 0;
}

void z180_dma_reset(void)
{
    sar0 = dar0 = mar1 = 0;
    iar1 = bcr0 = bcr1 = 0;
    len0 = len1 = 0;
    de0 = de1 = die0 = die1 = 0;
    dmode = 0;
    dcntl = 0xf0; /* MWI and IWI are 1 at reset: 3 memory waits, 4 I/O waits */
    iar1b = 0;
    in_dma = 0;
    charged = 0;
    slot_states = 0;
}

void z180_dma_use_model(int on)
{
    model_on = on ? 1 : 0;
}

static int ch0_sm(void) { return (dmode >> 2) & 3; }
static int ch0_dm(void) { return (dmode >> 4) & 3; }

/* DM and SM both fixed, or either I/O combined with a fixed memory side
   that the transfer table marks reserved, does not move a byte. */
static int ch0_legal(void)
{
    int sm = ch0_sm();
    int dm = ch0_dm();

    if ( dm == 2 && sm >= 2 )
        return 0;
    if ( dm == 3 && sm >= 2 )
        return 0;
    return 1;
}

static int ch0_memmem(void)
{
    return ch0_sm() != 3 && ch0_dm() != 3;
}

static void finish0(void)
{
    de0 = 0;
    len0 = 0;
    bcr0 = 0;
}

static void finish1(void)
{
    de1 = 0;
    len1 = 0;
    bcr1 = 0;
}

static void arm0(void)
{
    len0 = bcr0 ? bcr0 : 65536;
}

static void arm1(void)
{
    len1 = bcr1 ? bcr1 : 65536;
}

/* One channel-0 byte. Returns 1 when a byte moves. */
static int step0(void)
{
    int sm, dm, waits;
    uint8_t byte;

    if ( in_dma || !model_on || !de0 || !ch0_legal() || len0 <= 0 )
        return 0;
    sm = ch0_sm();
    dm = ch0_dm();
    if ( (sm == 3 || dm == 3) && !io_runs(0) )
        return 0;

    waits = 0;
    in_dma = 1;
    if ( sm == 3 ) {
        byte = (uint8_t)in(sar0 & 0xffff);
        waits += io_wait();
    } else {
        byte = z180_phys_read(sar0);
        waits += mem_wait();
    }
    if ( dm == 3 ) {
        out(dar0 & 0xffff, byte);
        waits += io_wait();
    } else {
        z180_phys_write(dar0, byte);
        waits += mem_wait();
    }
    in_dma = 0;

    sar0 = bump(sar0, sm);
    dar0 = bump(dar0, dm);
    len0--;
    bcr0 = (uint16_t)len0;
    st += 6 + waits;
    charged += 6 + waits;
    if ( len0 == 0 )
        finish0();
    return 1;
}

static int step1(void)
{
    int dim, waits;
    uint8_t byte;

    if ( in_dma || !model_on || !de1 || len1 <= 0 )
        return 0;
    if ( !io_runs(1) )
        return 0;

    dim = dcntl & 3;
    waits = mem_wait() + io_wait();
    in_dma = 1;
    if ( dim & 2 ) {
        byte = (uint8_t)in(iar1);
        z180_phys_write(mar1, byte);
    } else {
        byte = z180_phys_read(mar1);
        out(iar1, byte);
    }
    in_dma = 0;

    mar1 = bump(mar1, (dim & 1) ? 1 : 0);
    len1--;
    bcr1 = (uint16_t)len1;
    st += 6 + waits;
    charged += 6 + waits;
    if ( len1 == 0 )
        finish1();
    return 1;
}

static void burst0(void)
{
    int n;

    if ( in_dma || !de0 || !ch0_memmem() || !(dmode & 0x02) || !ch0_legal() )
        return;
    /* 65536 is the longest count one enable can hold. */
    for ( n = 0; n < 65536 && step0(); n++ )
        ;
}

static void write_dstat(int value)
{
    if ( (value & DWE1) == 0 ) {
        if ( value & DE1 ) {
            if ( !de1 )
                arm1();
            de1 = 1;
        } else {
            de1 = 0;
        }
    }
    if ( (value & DWE0) == 0 ) {
        if ( value & DE0 ) {
            if ( !de0 )
                arm0();
            de0 = 1;
        } else {
            de0 = 0;
        }
    }
    die1 = (value & DIE1) ? 1 : 0;
    die0 = (value & DIE0) ? 1 : 0;
    if ( de0 && ch0_memmem() && (dmode & 0x02) )
        burst0();
}

int z180_dma_in(int off, int *value)
{
    if ( !model_on || off < 0x20 || off > 0x32 )
        return 0;
    switch ( off ) {
    case 0x20: *value = sar0 & 0xff; break;
    case 0x21: *value = (sar0 >> 8) & 0xff; break;
    case 0x22: *value = (sar0 >> 16) & 0x0f; break;
    case 0x23: *value = dar0 & 0xff; break;
    case 0x24: *value = (dar0 >> 8) & 0xff; break;
    case 0x25: *value = (dar0 >> 16) & 0x0f; break;
    case 0x26: *value = bcr0 & 0xff; break;
    case 0x27: *value = (bcr0 >> 8) & 0xff; break;
    case 0x28: *value = mar1 & 0xff; break;
    case 0x29: *value = (mar1 >> 8) & 0xff; break;
    case 0x2a: *value = (mar1 >> 16) & 0x0f; break;
    case 0x2b: *value = iar1 & 0xff; break;
    case 0x2c: *value = (iar1 >> 8) & 0xff; break;
    case 0x2d: *value = iar1b; break;
    case 0x2e: *value = bcr1 & 0xff; break;
    case 0x2f: *value = (bcr1 >> 8) & 0xff; break;
    case 0x30:
        *value = (de1 ? DE1 : 0) | (de0 ? DE0 : 0) | DWE1 | DWE0
            | (die1 ? DIE1 : 0) | (die0 ? DIE0 : 0) | 0x02
            | ((de0 || de1) ? 0x01 : 0);
        break;
    case 0x31: *value = (dmode & 0x3e) | 0xc1; break;
    case 0x32: *value = dcntl; break;
    default: return 0;
    }
    return 1;
}

int z180_dma_out(int off, int value)
{
    uint8_t v = (uint8_t)value;

    if ( !model_on || off < 0x20 || off > 0x32 )
        return 0;
    switch ( off ) {
    case 0x20: sar0 = (sar0 & 0xfff00) | v; break;
    case 0x21: sar0 = (sar0 & 0xf00ff) | ((uint32_t)v << 8); break;
    case 0x22: sar0 = (sar0 & 0x0ffff) | ((uint32_t)(v & 0x0f) << 16); break;
    case 0x23: dar0 = (dar0 & 0xfff00) | v; break;
    case 0x24: dar0 = (dar0 & 0xf00ff) | ((uint32_t)v << 8); break;
    case 0x25: dar0 = (dar0 & 0x0ffff) | ((uint32_t)(v & 0x0f) << 16); break;
    case 0x26:
        bcr0 = (bcr0 & 0xff00) | v;
        if ( de0 )
            arm0();
        break;
    case 0x27:
        bcr0 = (uint16_t)((bcr0 & 0x00ff) | (v << 8));
        if ( de0 )
            arm0();
        break;
    case 0x28: mar1 = (mar1 & 0xfff00) | v; break;
    case 0x29: mar1 = (mar1 & 0xf00ff) | ((uint32_t)v << 8); break;
    case 0x2a: mar1 = (mar1 & 0x0ffff) | ((uint32_t)(v & 0x0f) << 16); break;
    case 0x2b: iar1 = (iar1 & 0xff00) | v; break;
    case 0x2c: iar1 = (uint16_t)((iar1 & 0x00ff) | (v << 8)); break;
    case 0x2d: iar1b = v; break;
    case 0x2e:
        bcr1 = (bcr1 & 0xff00) | v;
        if ( de1 )
            arm1();
        break;
    case 0x2f:
        bcr1 = (uint16_t)((bcr1 & 0x00ff) | (v << 8));
        if ( de1 )
            arm1();
        break;
    case 0x30: write_dstat(v); break;
    case 0x31:
        dmode = v & 0x3e;
        if ( de0 && ch0_memmem() && (dmode & 0x02) )
            burst0();
        break;
    case 0x32: dcntl = v; break;
    default: return 0;
    }
    return 1;
}

void z180_dma_after_insn(long long cpu_states)
{
    int slots;
    int i;

    if ( !model_on )
        return;
    if ( cpu_states < 0 )
        cpu_states = 0;
    /* charged is DMA time already added to st in this instruction.
       Subtract it once so a burst does not also buy cycle-steal slots.
       Cycle-steal time is added after this sample. Clearing charged
       stops the next instruction from subtracting it. */
    if ( cpu_states > charged )
        cpu_states -= charged;
    else
        cpu_states = 0;
    charged = 0;

    if ( !de0 && !de1 ) {
        slot_states = 0;
        return;
    }

    slot_states += (int)cpu_states;
    slots = slot_states / 3;
    slot_states %= 3;
    for ( i = 0; i < slots; i++ ) {
        if ( step0() )
            continue;
        if ( !step1() )
            break;
    }
    charged = 0;
}
