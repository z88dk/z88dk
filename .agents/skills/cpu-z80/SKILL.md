---
name: cpu-z80
description: >
  Z80-family coding notes for z88dk library and app asm: IX/IY, exx, djnz,
  shadow registers, documented vs strict Z80, opcode map (flags and T-states),
  and ED absolute loads ld bc/de/sp,(nn) and ld (nn),bc/de/sp.
  Use when writing or reviewing z80 (not 8085/8080/gbz80) assembly under
  libsrc or hand asm.
---

# CPU — Z80

Default classic and newlib CPU for most targets.

z88dk uses **Zilog mnemonics**. Opcode bytes, flags, and T-states are **Z80**, not 8085.

## Opcode reference

Full grids: [references/opcodes.md](references/opcodes.md).

| Topic | Authority |
|-------|-----------|
| Flags and T-states | [clrhome Z80 table](https://clrhome.org/table/) |
| Native encodings | `src/z80asm/dev/cpu/cpu_test_z80_strict_ok.asm` |
| Undocumented forms z80asm accepts | `cpu_test_z80_ok.asm` (not `*_strict_*`) |
| Assembler reject | `cpu_test_z80_err.asm` — `rg` only, never bulk-read |

Documented encodings in this skill were checked against `cpu_test_z80_strict_ok.asm` (173 representatives, 0 misses). If a fixture and clrhome disagree on **bytes**, the fixture wins. If they disagree on **flags or T-states**, clrhome wins.

## clrhome colours

The grid is [clrhome](https://clrhome.org/table/). Read the colour before you copy an opcode.

| Colour | CSS class | Meaning |
|--------|-----------|---------|
| Grey | (default) | Documented Z80 |
| Blue | `link` | The cell opens a longer form |
| Pink | `undocumented` | Undocumented **Z80 only**. Not a strict op |
| Purple | `z180` | **Not Z80.** Z180, eZ80, and other Z180-compatible CPUs. See `cpu-z180` |

The page legend says "Z180 only" on the purple cells. Treat that set as the Z180 family, including eZ80 and other CPUs that copy it.

Pink copies of the absolute word loads are `ED 63` (`ld (**),hl`) and `ED 6B` (`ld hl,(**)`). Do not emit them. z80asm emits `22` and `2A` for those mnemonics.

## Static word in BC, DE, or SP

These documented ED ops move one static word. Flags stay unchanged. Each op is 4 bytes and 20 T-states. Encodings are `cpu_test_z80_strict_ok.asm`.

| Zilog | Encoding |
|-------|----------|
| `ld bc,(**)` | `ED 4B` |
| `ld de,(**)` | `ED 5B` |
| `ld sp,(**)` | `ED 7B` |
| `ld (**),bc` | `ED 43` |
| `ld (**),de` | `ED 53` |
| `ld (**),sp` | `ED 73` |

`ld hl,(**)` is `2A` (3 bytes, 16 T). `ld (**),hl` is `22` (3 bytes, 16 T). Use those when the word belongs in HL.

`ld ix,(**)` / `ld (**),ix` are `DD 2A` / `DD 22`. IY uses `FD`. They are not ED ops.

Use the ED form when the word already sits in BC, DE, or SP, or must end in that pair. HL stays as it was. Do not `push hl`, load the static word through HL, and `pop hl`.

Keep `2A` and `22` when HL is free and the word should stay in HL. Those ops are shorter than a trip through BC or DE.

`ld de,hl` is two 8-bit loads. It is not `ld de,(nn)`. There is no `ld de,sp`. Store SP with `ld (**),sp`.

8085 has no ED prefix. Do not put these ops in an `asm/8085/` tree. In a file that both CPUs assemble, keep them inside an `IF` for Z80.

```asm
    ld      de,(count)          ;HL stays
    ld      (params),de         ;DE stays, HL stays
    ld      (save_sp),sp
    ld      sp,(save_sp)
```

Do not write the long form when BC or DE is free:

```asm
    push    hl
    ld      hl,(count)
    ld      d,h
    ld      e,l
    pop     hl
```

When BC, DE, and HL are all live, one `push` / `pop` remains. Use a free pair when one exists.

## Conventions

1. Emit **Zilog** (`ld a,b`, `jp nz,label`). Do not emit Intel `MOV` / `JNZ` in tree sources.
2. Immediate placeholders in the map: `*` = d8 or displacement, `**` = d16/a16.
3. Conditional T-states are `taken/not-taken` (example `13/8` for `djnz`).
4. **Strict** z80asm forbids synthetics and undocumented index halves / `sll`.
5. Hand-written library asm does **not** run through `z88dk-copt`.

## Registers

```
15 ...... 8  7 ...... 0
     A            F      → AF / af'  (ex af,af')
     B            C      → BC / bc'
     D            E      → DE / de'
     H            L      → HL / hl'
15 ............... 0
        IX   IY
        SP   PC
         I    R
```

`exx` swaps BC/DE/HL with the shadow set. `ex af,af'` swaps AF. Newlib sdcc often reserves **IY**. Classic sccz80 may use IX and IY.

## Stack top

`push`, `call`, `rst`, and an interrupt store the low byte at SP−2 and the high byte at SP−1, then set SP to SP−2. The address that was in SP is not written.

Load SP with the first address that must stay untouched. That is the object directly above the stack: the vector table, the next section, or one past the last RAM byte. Do not subtract 2 from that address. Those two bytes are the first word `push` writes.

An object at `0xFFE0` and an initial SP of `0xFFDE` leaves `0xFFDE` and `0xFFDF` empty. The first `push` writes `0xFFDC` and `0xFFDD`. The initial SP is `0xFFE0`. The first `push` fills `0xFFDE` and `0xFFDF` and leaves `0xFFE0` alone.

Z180, Z80N, and Rabbit use this same 16-bit store. Each of those skills repeats the rule.

## Flag register (F)

| Bit | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
|-----|---|---|---|---|---|---|---|---|
|     | S | Z | Y | H | X | P/V | N | C |

| Flag | Meaning |
|------|---------|
| **S** | Sign |
| **Z** | Zero |
| **Y** / **X** | Undocumented copies of result bits 5 and 3 |
| **H** | Half-carry |
| **P/V** | Parity **or** overflow (one bit) |
| **N** | Subtract (1 after sub/dec/sbc/cp) |
| **C** | Carry |

Map column order is **SZHPNC**. 8085 has separate P and V, plus K. Do not copy 8085 masks onto Z80.

Condition codes: `nz` `z` `nc` `c` `po` `pe` `p` `m`. No `k` / `nk`.

## Flag rules agents must not get wrong

| Group | SZHPNC | Notes |
|-------|--------|-------|
| `inc`/`dec` **16-bit** (`inc bc` … `dec sp`, `inc ix`) | `------` | **Does not set Z**. Do not `dec bc` / `jp nz`. Test through A (`ld a,b` / `or c`) |
| `inc`/`dec` **8-bit** (incl. `(hl)`) | `SZHV0-` / `SZHV1-` | C unchanged. 8-bit `dec r` **does** set Z |
| `rlca` `rla` `rrca` `rra` | `--0-0C` | **Z unchanged**. Never `rla` / `jp z` |
| `add hl,rp` / `add ix,rp` | `--H-0C` | Z unchanged |
| `adc hl,rp` / `sbc hl,rp` | `SZHV0C` / `SZHV1C` | 16-bit with borrow/carry. Not on 8085 (`sbc hl,de`) |
| 8-bit `add`/`adc` | `SZHV0C` | |
| 8-bit `sub`/`sbc`/`cp` | `SZHV1C` | |
| `and` | `SZ1P00` | H=1, P=parity |
| `or` / `xor` | `SZ0P00` | |
| `djnz` | `------` | B decrements inside the op. No flags |
| `ld a,i` / `ld a,r` | `SZ0*0-` | P/V ← IFF2 |
| `ldi`/`ldd` | `--00*-` | P/V set if BC≠0 after the step |
| `ldir`/`lddr` | `--000-` | P/V reset when the block ends |
| `scf` | `--0-01` | |
| `ccf` | `--*-0*` | N=0, C inverted |
| `pop af` | (loaded) | Restores the stored F |

## Timing notes (clrhome)

- `halt` is **4** T (8085 is 5).
- `jp cc` is **always 10** T (8085 is 10/7).
- `jr cc` is 12/7. `djnz` is 13/8. `call cc` is 17/10. `ret cc` is 11/5.
- `push` is 11 T. `pop` is 10 T.
- `ldir` family: 21 T per repeat, 16 T on the last. Selector stand-in may use `21×n`.
- Indexed ALU `(ix+d)` is 19 T. `inc (ix+d)` is 23 T.

## Style in z88dk `libsrc`

- Prefer documented ops. Use undocumented `ixh` / `sll` only with a measured win, and not under strict assemble.
- Prefer synthetics when the assembler expands them cleanly (see below).
- Match neighbour file whitespace (spaces in most math cores).
- One major function per file — see `style-libsrc-layout`.
- Use `exx` for a second 32-bit value in float/math cores. 8085 cannot.

## Synthetic opcodes (z80asm, normal mode)

**z80asm** expands many source forms into real ops. **Strict** / `-no-synth` forbids free synthetics.

### Word copies — full set

Two 8-bit `ld`s each (example `ld de,hl` → `ld d,h` / `ld e,l`).

| Allowed | Forbidden in this set |
|---------|------------------------|
| `ld` among **bc / de / hl** — any → any | **af**, **sp** |

Prefer `ld bc,hl` / `ld hl,bc` to park and restore one pair.

Other synthetics exist (example `ld a,(hl+)`). Listings (`-l`) show the expansion. **`tool-z80asm`**.

### Shared source — cheap set and `jr` distance

A standard Z80 file that the makefile also builds for 8080, gbz80, 8085, or Rabbit uses the **cheap set** in `cpu-8080` (pair copies, `(hl+)`, `ld a,(de+)`, ALU `(hl+)`, `djnz`, `jr`, `ld hl,sp+n`). Do not hand-expand those lines. The richer CPU then emits its short form. A file that already uses `ix`, `exx`, or other Z80-only ops is not that shared source.

`jr`, `jr cc`, and `djnz` take a signed displacement of **−128 … +127**, counted from the byte after the 2-byte branch:

```text
disp = target - (addr(branch) + 2)
```

The target is in the same file and the same `SECTION`. `INCLUDE` text is that unit. Another file or section is `jp`. Every code, rodata, data, or bss block names a section from the CRT list before its first byte. One file may hold several. The names are in `style-libsrc-layout`.

On Rabbit 4000 and later (`-mr4k`, `-mr5k`, `-mr6k`) each `ld r,r` and each 8-bit ALU op on a register or `(hl)` gains a `7F` prefix. `cp (hl+)` is `7F BE 23`. `ld a,(hl)` stays one byte. `ld hl,de` shrinks to `A1`. Rabbit 2000 and 3000 keep the Z80 sizes. A Z80 displacement of `$7F` can become `$A8` on r4k. The assembler then says `error: integer range: $a8`. That branch is `jp`.

Classic `sdcard.mak` and `floppy.mak` are the shared case. Prove the branch with `-mr4k -l`, not with a Z80 listing alone. The formula and the `7F` page are in `cpu-8080` and `tool-z80asm`.

## Contrast with 8085

Do **not** use `exx`, IX/IY, `djnz`, `sbc hl,de`, CB/ED/DD/FD prefixes, or block I/O in `asm/8085/` trees.

On Z80, `CB`/`DD`/`ED`/`FD` are prefixes. On 8085 those bytes are different one-byte extended ops (`rst v`, `jp nk`, `ld hl,(de)`, `jp k`).

16-bit `dec rr` sets **K** on 8085 (underflow to −1). On Z80 it sets **nothing**. Portable 16-bit count test is `or` through A.

## Assembler capability (last resort)

Fixtures under `src/z80asm/dev/cpu/` answer: does **z80asm** accept this **source line** for `-mz80`, and what encoding does it emit?

| File | Meaning |
|------|---------|
| `cpu_test_z80_ok.asm` | Assembles successfully; comment after `;` is expected encoding |
| `cpu_test_z80_err.asm` | Must fail (`; Error`) |
| `*_strict_*` | **Strict mode: synthetics and most undocumented ops forbidden** |
| `*_ixiy_*` | IX/IY swap build |

**ok is not always one native chip opcode** (normal mode may allow synthetics).

How to read lines: skill **`tool-z80asm`**. `rg` one mnemonic. Never bulk-read huge `*_err.asm` files.

## Pitfalls

1. **`dec bc` does not set Z.** Use `ld a,b` / `or c` / `jp nz`, or two 8-bit loops, or `sbc hl,bc` if HL is free and flags may change.
2. **`rla` / `rra` / `rlca` / `rrca` do not set Z.**
3. **`djnz` does not set flags.** A following `jp z` tests an older Z.
4. **`jp cc` is always 10 T.** Do not copy 8085 10/7.
5. **`ld a,i` P/V is IFF2**, not parity of A.
6. **`sll` and `ixh`/`ixl` are undocumented.** Strict assemble rejects them.
7. **`mlt` / `slp` / `in0` are Z180.** They are not on this CPU.
8. **`ei` does not enable interrupts until the following instruction has completed.** `ei` / `ret` therefore returns without an interrupt between them. An interrupt cannot land on the instruction after `ei`.
9. No copt pass on library asm. Scan for `ex de,hl` / pair copies before you finish a hot routine.
10. **Do not copy a static word through HL** when the pair is BC, DE, or SP. `ld de,(nn)` leaves HL. `push hl` / `ld hl,(nn)` / `pop hl` is the long form.
11. **The initial SP is the first untouched address.** `push` writes SP−2 and SP−1. A top two bytes below the next object leaves those two bytes empty. See **Stack top**.

## Preference order (Z80-only code)

1. Documented ops that z80asm strict accepts.
2. Static word into or out of BC, DE, or SP: `ld rr,(nn)` / `ld (nn),rr`. Leave HL alone.
3. `exx` for a second long. IX/IY when an index or frame is real.
4. `sbc hl,de` / `adc hl,bc` for 16-bit add/sub with carry.
5. `djnz` and `ldir`/`cpir` when the count is in B or BC.
6. Synthetics `ld de,hl` and friends in normal mode.
7. Undocumented `ixh` / `sll` only when the size or T-state win is measured.

## Related

- Full map: [references/opcodes.md](references/opcodes.md)
- Assembler: `tool-z80asm`
- 8085 (different flags and prefixes): `cpu-8085`
- Z80N extras: `cpu-z80n`
- Z180 extras: `cpu-z180`
- Measure: `methodology-measure`, `tool-ticks`
