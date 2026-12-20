---
name: cpu-z180
description: >
  Z180 notes for z88dk: mlt multiply, math32_z180, on-chip DMA0 and DMA1,
  eZ80 Z80-mode mlt share, ticks -mz180 / -mez80_z80, ASCI/IO context for
  yaz180/scz180 targets. clrhome purple cells are this family, not Z80.
  Use when writing or measuring Z180 or eZ80-Z80-mode float/mul code, or
  programming Z180 DMA on the chip or under ticks.
---

# CPU — Z180

Z80-compatible with extras (e.g. **`mlt`**). Used by `+z180`, `+yaz180`, `+scz180`, and related products.

## Agent facts

| Topic | Detail |
|-------|--------|
| ticks | `z88dk-ticks -mz180` selects the 1 MB MMU unless `-b` is set. Reset CBAR `0xF0`, BBR 0, CBR 0, ICR 0 is the low 64 kB. The loader also copies that image to physical `0xF0000`, so the SCZ180 preamble (CBAR `0xE0`, CBR `0xF0`) still sees it. Other banks stay 0 until the program writes them. `in0` and `out0` do I/O. `ED 28` (`in0 l`) is Z180 only. ICR bits 7–6 move the internal block (YAZ180 base `0x00`, SCZ180 `0xC0`). DMA is in the next section. Map detail: `doc/ticks-paging.md`. `-mez80_z80` executes `in0`/`out0`, does not take `ED 28` as `in0`, and does not select this map |
| classic TIMER | `+test -clib=z180` then `-mz180`. Do not paste **ez80_z80** ticks into a z180 row |
| HW mul | `mlt bc/de/hl/sp` = `ED 4C/5C/6C/7C` — same encodings on **eZ80 Z80-mode**. Helps mul/inv-heavy float; restoring div does not use it |
| math32 | `math32_z180.lib`; eZ80 Z80-mode product is **`math32_ez80_z80.lib`** (`newlibfiles_ez80_z80.lst` → same Z180 `mlt` helpers) |
| CPU define | `-mz180` → `__CPU_Z180__`. `-mez80_z80` → **`__CPU_EZ80_Z80__`** (not `__CPU_EZ80__`; that is ADL `-mez80`) |
| Targets | See `target/z180`, `target/yaz180`, `target/scz180`; classic `+test -clib=ez80_z80` for eZ80 Z80-mode |
| `ei` | Same as Z80 (`cpu-z80`): enables after the next instruction, so `ei` / `ret` is not interrupted |

## Stack top

`push`, `call`, `rst`, and an interrupt store the low byte at SP−2 and the high byte at SP−1, then set SP to SP−2. The address that was in SP is not written. Z180 and eZ80 in Z80 mode use this 16-bit store.

Load SP with the first address that must stay untouched. That is the object directly above the stack: the vector table, the next section, or one past the last RAM byte. Do not subtract 2 from that address. Those two bytes are the first word `push` writes.

An object at `0xFFE0` and an initial SP of `0xFFDE` leaves `0xFFDE` and `0xFFDF` empty. The first `push` writes `0xFFDC` and `0xFFDD`. The initial SP is `0xFFE0`. The first `push` fills `0xFFDE` and `0xFFDF` and leaves `0xFFE0` alone.

eZ80 ADL pushes three bytes. The initial SP is still the first untouched address. The first store is the three bytes below it.

## DMA

Channel 0 copies memory to memory, or memory to or from a 16-bit I/O port. Channel 1 copies memory to or from I/O. Channel 0 runs first.

Use the target port symbols. On `+yaz180` and `+scz180` those symbols are the real ports: `libsrc/target/yaz180/config_yaz180_public.inc` (`DSTAT` is `0x30`) and `libsrc/target/scz180/config_scz180_public.inc` (`DSTAT` is `0xF0`). The matching `.h` files publish the same bits as `__IO_DSTAT_DE0` and the same pattern. Generic names `SAR0L` through `DCNTL` in `libsrc/newlib/target/z180/config_z180_public.inc`, `config_z180.h`, and `include/_DEVELOPMENT/common/z180.h` are offsets from the internal block (`SAR0L` is 32). ICR bits 7–6 place that block. The SCZ180 preamble writes `ICR` (`0x3F`) with `0xC0` before it uses the relocated ports. The generic headers have no bit masks. Bit masks are `DSTAT_*`, `DMODE_*`, and `DCNTL_*` in the two target includes.

Write the address and `BCR`, then `DMODE`, then `DCNTL`, then `DSTAT`. `BCR` holds the remaining count. A `BCR` of 0 is 65536 bytes. Write `BCR` before `DE`. Writing `DE` to 1 when it is already 1 keeps the old count. Writing `BCR` while `DE` is 1 loads that count. The bank byte keeps four bits. Addresses are 20-bit physical and wrap at 1 MB. The MMU is not applied, so a logical address is the DMA address only on a 1:1 page. The byte is written to the current destination, then both addresses step.

`xor a` / `out0 (DMODE),a` is cycle steal, memory +1 to memory +1. `DMODE` bits 5–4 are the destination and bits 3–2 are the source: `00` memory +1, `01` memory −1, `10` memory fixed, `11` I/O. A transfer runs when at least one memory side increments or decrements. Any other pair leaves `DE` set and moves nothing. `DMODE_MMOD` (`0x02`) is burst, and only for channel 0 memory-to-memory. Burst holds the CPU until the count is 0. Cycle steal leaves the CPU running. Use it when the program polls or takes interrupts. I/O ignores `MMOD`. Channel 1 direction is `DCNTL` `DIM1`/`DIM0`: `00` memory +1 to I/O, `01` memory −1 to I/O, `10` I/O to memory +1, `11` I/O to memory −1.

`DWE1` and `DWE0` must be written 0 for that write to change `DE1` or `DE0`. Both read as 1. `DSTAT_DE0` (`0x40`) enables channel 0 and also clears channel 1. `DSTAT_DE0|DSTAT_DWE1` (`0x60`) enables channel 0 and leaves channel 1. `DSTAT_DE1|DSTAT_DWE0` (`0x90`) enables channel 1 and leaves channel 0. Poll with `in0 a,(DSTAT)` / `and DSTAT_DE0` / `jr nz` (channel 1 uses `DSTAT_DE1`). While channel 0 runs with `DIE` clear, `DSTAT` reads `0x73`. Idle reset is `0x32`. Reset `DMODE` reads `0xC1`. `DME` is bit 0 and is set while either `DE` bit is set.

Reset `DCNTL` is `0xF0`: 3 memory waits and 4 I/O waits. Write 0 for a 6-state byte. `MWI1`/`MWI0` are 0, 1, 2, or 3 memory waits. `IWI1`/`IWI0` encodings `00`/`01`/`10`/`11` are 0, 2, 3, or 4 I/O waits. The YAZ180 and SCZ180 preambles write `DCNTL_MWI0|DCNTL_IWI1` (1 memory wait and 3 I/O waits). `DMS0` and `DMS1` select edge `/DREQ` for channel 0 and channel 1. A zero bit is level. Waits apply to a DMA byte. CPU opcode times stay on the zero-wait table. Setting `DMODE_MMOD` while channel 0 is enabled starts the burst inside that `out0`. Clear `DE` before leaving edge mode or a reserved mode, or the next instruction moves a byte.

`/DREQ` applies to I/O. Memory-to-memory ignores it. Ticks has no pin, so edge-sensitive I/O does not transfer. Level-sensitive I/O runs while it is enabled. `DIE0` and `DIE1` are stored. The interrupt is not taken, so a halt that waits for it runs until `-counter`. `/TEND`, NMI, `/WAIT`, and refresh are outside the model. `IAR1B` stores the written byte. Its `/DREQ`, `TOUT`, and alternating-channel controls are not modelled.

`z88dk-ticks -mz180` runs this model. `-b standard` leaves it off. `-mz80 -b z180` keeps the map and leaves DMA off. `-mez80_z80` does not select this map. DMA I/O uses the same `in`/`out` path as the CPU. A memory-to-memory channel 0 takes every slot until its count is 0. Burst time is inside the `out0` that finds `MMOD` set and channel 0 enabled. That `out0` is 13 states plus `count * (6 + 2 * memory waits)`. A 5-byte zero-wait burst is 43 states. The same burst with one memory wait is 53. Memory-to-I/O is `6 + memory waits + I/O waits` per byte. The lock is `test/suites/ticks_page/z180_dma.asm`. Cycle steal moves one byte for each 3 CPU states and adds that byte cost to the cycle count. States left over from one instruction count toward the next byte. Interrupt acknowledge is not a DMA slot. The enabling `out0` moves up to four bytes before the next instruction. A one-byte copy has finished before the first poll. A five-byte copy still shows `DE0` on that poll. The poll repeats until the bit is clear. The CPU has to keep executing for the rest to move.

```asm
    ; Cycle-steal copy of 8 bytes. YAZ180 symbols, ICR base 0.
    ; +scz180 uses the same names at base 0xC0.
    ld hl,src
    ld a,l
    out0 (SAR0L),a
    ld a,h
    out0 (SAR0H),a
    xor a
    out0 (SAR0B),a
    ld hl,dst
    ld a,l
    out0 (DAR0L),a
    ld a,h
    out0 (DAR0H),a
    xor a
    out0 (DAR0B),a
    ld a,8
    out0 (BCR0L),a
    xor a
    out0 (BCR0H),a
    xor a
    out0 (DMODE),a
    xor a
    out0 (DCNTL),a
    ld a,DSTAT_DE0
    out0 (DSTAT),a
.wait
    in0 a,(DSTAT)
    and DSTAT_DE0
    jr nz,wait
```

Worked program: `test/suites/ticks_page/z180_dma.asm`. Model: `src/ticks/z180_dma.c` and `doc/ticks-paging.md`.

## clrhome purple

On [clrhome](https://clrhome.org/table/) the purple cells (CSS class `z180`) are not Z80. They are Z180, eZ80, and other CPUs that copy the Z180 set. The page legend says "Z180 only".

Pink cells (class `undocumented`) are undocumented Z80 only. They are not this CPU's extra ops. See `cpu-z80`.

Purple ops in the Z80 map are `mlt`, `slp`, `tst`, `tstio`, `in0`, `out0`, `otim`, `otimr`, `otdm`, and `otdmr`. Assemble them with `-mz180` or `-mez80_z80`. Do not emit them in `-mz80` code.

## Static word in BC, DE, or SP

This CPU has the documented Z80 absolute pair loads. The bytes match `cpu_test_z180_ok.asm` and `cpu_test_z80_strict_ok.asm`.

| Zilog | Encoding |
|-------|----------|
| `ld bc,(nn)` | `ED 4B` |
| `ld de,(nn)` | `ED 5B` |
| `ld sp,(nn)` | `ED 7B` |
| `ld (nn),bc` | `ED 43` |
| `ld (nn),de` | `ED 53` |
| `ld (nn),sp` | `ED 73` |

Each op is 4 bytes and 20 T-states. Flags stay unchanged. HL stays. Use them for a static word in BC, DE, or SP. Do not copy that word through HL.

`ld hl,(nn)` stays `2A` (3 bytes, 16 T). `ld (nn),hl` stays `22` (3 bytes, 16 T). Use those when the word belongs in HL. The pink duplicates `ED 6B` and `ED 63` are undocumented Z80. z80asm does not emit them.

The full Z80 rule is in `cpu-z80`.

## Synthetic opcodes (z80asm)

Same **word-copy** set as Z80 (normal mode): any of **`bc` / `de` / `hl`** ← any
of those pairs (`ld de,hl`, `ld bc,hl`, `ld hl,bc`, …) = two 8-bit loads.
Prefer to park/restore a pair instead of swap chains. **Not** **`af`** / **`sp`**.

Strict forbids free synthetics — **`tool-z80asm`**.

## Assembler capability (last resort)

Fixtures under `src/z80asm/dev/cpu/` answer: does **z80asm** accept this **source line** for this CPU, and what encoding does it emit?

| File | Meaning |
|------|---------|
| `cpu_test_<cpu>_ok.asm` | Assembles successfully; comment after `;` is expected encoding |
| `cpu_test_<cpu>_err.asm` | Must fail (`; Error`) |
| `*_strict_*` | **Strict mode: synthetics forbidden** (real ops / accepted aliases only) |

**ok is not always one native chip opcode** (normal mode may allow synthetics or `CD @__z80asm__…` helpers).

**8080/8085 only:** z80asm may accept **Intel** spellings for **external-code compatibility** (see fixtures). **z88dk writes Zilog only** everywhere.

How to read lines, map `-m` → filename, and `rg` without loading huge files: skill **`tool-z80asm`**.

## Related

- `library-math32`, `tool-ticks`
