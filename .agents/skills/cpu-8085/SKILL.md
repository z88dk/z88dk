---
name: cpu-8085
description: >
  Intel 8085 assembly for z88dk: Zilog mnemonics, full opcode map (flags K/V,
  timings), and extended-instruction usage. Strong rule: stack-only locals and
  intermediates; do not invent BSS scratch (C static / file-scope stay BSS).
  Prefer when writing or
  reviewing 8085 library asm, mapping Intel↔Zilog, choosing stack frames,
  K-flag loops, restoring float/integer divide, legal (de) stores,
  jr-as-jp synthetics, or /cpu-8085.
---

# CPU — 8085

Compatible extension of the Intel 8080 (April 1974). Same documented 8080 ops; ten extra ops in 8080 unused cells. **This skill is complete for opcodes, flags, timings, and extended-op usage.** 8080-only jobs (no extras) use `cpu-8080` in the z88dk tree — this pack does not ship it.

z88dk uses **Zilog mnemonics** for 8085 sources. Extended opcodes are first-class on every 8085. Design notes: https://feilipu.me/2021/09/27/8085-software/

## Conventions (always follow)

1. **Mnemonics are Zilog**, as in Z80 assembly — not Intel 8080/8085 names.
2. **Opcode bytes and timings are 8085**, not 8080 and not Z80.
3. **Undocumented / extended** opcodes are noted in tables (column or section).
4. Immediate forms: `*` = 8-bit immediate (d8), `**` = 16-bit immediate/address (d16/a16). These `*`/`**` are operand placeholders only.
5. For **LDHI** / **LDSI** equivalents (`ld de,hl+*` / `ld de,sp+*`), the 8-bit offset is **unsigned**.
6. Conditional cycle counts use `taken/not-taken` (e.g. `12/6`, `10/7`, `18/9`).

Prefer the full tables in [references/opcodes.md](references/opcodes.md). Use this skill body for rules, flags, mnemonic mapping, and undocumented ops.

Coding preferences for extended ops are in the **Extended instruction usage** section below.

## Sources

| Topic | Source |
|-------|--------|
| Zilog mnemonics & descriptions | [feilipu/8085-opcodes](https://gitlab.com/feilipu/8085-opcodes) `8085_instructions.html` |
| Flag effects (S Z K A P V C), timings | [pastraiser i8085 opcodes](https://pastraiser.com/cpu/i8085/i8085_opcodes.html) |

When sources conflict on **flags**, trust **pastraiser** (8085-specific K and V). When they conflict on **mnemonic spelling**, trust **8085_instructions.html** (Zilog).

## Registers

```
15 ...... 8  7 ...... 0
     A            F      → AF (PSW); Zilog: af
     B            C      → BC
     D            E      → DE
     H            L      → HL
15 ............... 0
        SP
        PC
```

Memory via HL is written `(hl)` (Intel `M`).

## Stack top

`push`, `call`, `rst`, and an interrupt decrement SP before the store. The high byte is written at the old SP−1 and the low byte at the old SP−2. SP then holds the old SP−2. The address that was in SP is not a stack byte.

Load SP with the first address that must stay untouched. That is the object directly above the stack: the vector table, the next section, or one past the last RAM byte. Do not subtract 2 from that address. Those two bytes are the first word `push` writes.

An object at `0xFFE0` and an initial SP of `0xFFDE` leaves `0xFFDE` and `0xFFDF` empty. The first `push` writes `0xFFDC` and `0xFFDD`. The initial SP is `0xFFE0`. The first `push` fills `0xFFDE` and `0xFFDF` and leaves `0xFFE0` alone.

## Flag register (F)

| Bit | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
|-----|---|---|---|---|---|---|---|---|
|     | S | Z | K | A | 0 | P | V | C |

| Flag | Meaning |
|------|---------|
| **S** | Sign |
| **Z** | Zero |
| **K** | Undocumented; also **X5** / **UI** (underflow/overflow indicator) |
| **A** | Auxiliary carry (half-carry / AC) |
| **0** | Unused; always zero |
| **P** | Parity |
| **V** | Undocumented overflow |
| **C** | Carry |

Flag columns in tables are always **S Z K A P V C**:

- letter → that flag is affected as defined by the instruction
- `-` → unchanged
- `0` / `1` → forced clear / set

**Important:** On the Z80, P and V share one bit (P/V). On the **8085 they are separate bits** (P bit 2, V bit 1). Do not collapse them.

Condition codes for jumps/calls/returns:

| Zilog cc | Meaning |
|----------|---------|
| `nz` / `z` | Z clear / set |
| `nc` / `c` | C clear / set |
| `po` / `pe` | P odd / even (parity) |
| `p` / `m` | S clear (plus) / set (minus) |
| `nk` / `k` | K clear / set (undocumented) |
| `v` (rst v only) | V set |

## Intel → Zilog mnemonic map (primary)

Use Zilog in all generated/edited z88dk code. Intel names appear in fixtures and external sources; when importing external code, **translate to Zilog**.

| Intel | Zilog |
|-------|-------|
| `NOP` | `nop` |
| `LXI rp,d16` | `ld bc/de/hl/sp,**` |
| `STAX B/D` | `ld (bc),a` / `ld (de),a` |
| `LDAX B/D` | `ld a,(bc)` / `ld a,(de)` |
| `INX/DCX rp` | `inc/dec bc/de/hl/sp` |
| `INR/DCR r` | `inc/dec r` ; `M` → `(hl)` |
| `MVI r,d8` | `ld r,*` |
| `MOV r1,r2` | `ld r1,r2` |
| `RLC/RRC` | `rlca` / `rrca` |
| `RAL/RAR` | `rla` / `rra` |
| `DAD rp` | `add hl,bc/de/hl/sp` |
| `LDA/STA a16` | `ld a,(**)` / `ld (**),a` |
| `LHLD/SHLD a16` | `ld hl,(**)` / `ld (**),hl` |
| `DAA` | `daa` |
| `CMA` | `cpl` |
| `STC/CMC` | `scf` / `ccf` |
| `HLT` | `halt` |
| `ADD/ADC r` | `add a,r` / `adc a,r` |
| `SUB/SBB r` | `sub r` / `sbc a,r` |
| `ANA/XRA/ORA/CMP r` | `and r` / `xor r` / `or r` / `cp r` |
| `ADI/ACI/SUI/SBI` | `add a,*` / `adc a,*` / `sub *` / `sbc a,*` |
| `ANI/XRI/ORI/CPI` | `and *` / `xor *` / `or *` / `cp *` |
| `JMP/Jcc` | `jp **` / `jp cc,**` |
| `CALL/Ccc` | `call **` / `call cc,**` |
| `RET/Rcc` | `ret` / `ret cc` |
| `PCHL` | `jp (hl)` |
| `SPHL` | `ld sp,hl` |
| `XCHG` | `ex de,hl` |
| `XTHL` | `ex (sp),hl` |
| `PUSH/POP B\|D\|H\|PSW` | `push/pop bc\|de\|hl\|af` |
| `IN/OUT d8` | `in a,(*)` / `out (*),a` |
| `EI/DI` | `ei` / `di` |
| `RIM/SIM` | `rim` / `sim` (8085 only) |
| `RST n` | `rst 00h` … `rst 38h` |

### Undocumented / extended

| Op | Intel | Zilog | Bytes | Cycles | Flags (SZKAPVC) | Effect |
|----|-------|-------|-------|--------|-----------------|--------|
| `08` | DSUB | `sub hl,bc` | 1 | 10 | `SZKAPVC` | HL ← HL − BC |
| `10` | ARHL | `sra hl` | 1 | 7 | `-----0C` | Arithmetic right shift HL; V←0; Z unchanged |
| `18` | RDEL | `rl de` | 1 | 10 | `-----VC` | Rotate DE left through C; Z unchanged |
| `28` | LDHI d8 | `ld de,hl+*` | 2 | 10 | `-------` | DE ← HL + unsigned * |
| `38` | LDSI d8 | `ld de,sp+*` | 2 | 10 | `-------` | DE ← SP + unsigned * |
| `CB` | RSTV | `rst v` | 1 | 12/6 | `-------` | If V set: push PC, PC←40h |
| `D9` | SHLX | `ld (de),hl` | 1 | 10 | `-------` | (DE)←L, (DE+1)←H |
| `DD` | JNK a16 | `jp nk,**` | 3 | 10/7 | `-------` | Jump if K=0 (also jnx5/jnui) |
| `ED` | LHLX | `ld hl,(de)` | 1 | 10 | `-------` | L←(DE), H←(DE+1) |
| `FD` | JK a16 | `jp k,**` | 3 | 10/7 | `-------` | Jump if K=1 (also jx5/jui) |

These are **not** standard Z80 opcodes at those encodings (Z80 uses `CB`/`DD`/`ED`/`FD` as prefixes). On 8085 they are single-byte (or 3-byte jump) instructions.

## Flag rules agents must not get wrong

| Group | Flags | Notes |
|-------|-------|-------|
| `inc`/`dec` **16-bit** (`inc bc` … `dec sp`) | `--K----` | Only **K** changes. K sets on the rollover from 0 to `$FFFF`, not when the result is 0. Z is not written |
| `inc`/`dec` **8-bit** (incl. `(hl)`) | `SZKAPV-` | All but **C** |
| `rlca` / `rla` | `-----VC` | V and C |
| `rrca` / `rra` | `-----0C` | **V forced 0** |
| `add hl,rp` | `-----VC` | V and C (not C alone) |
| 8-bit ALU (`add`…`cp`, immediates) | `SZKAPVC` | Full set |
| `daa` | `SZKAPVC` | |
| `cpl` | `-------` | **No flags** (Z80 `cpl` sets H,N) |
| `sub hl,bc` (undoc) | `SZKAPVC` | Full set |
| `sra hl` (undoc) | `-----0C` | V←0, C from bit 0, **Z unchanged** |
| `rl de` (undoc) | `-----VC` | V and C, **Z unchanged** |
| `scf` | `------1` | C←1 |
| `ccf` | `------C` | C toggled |
| `pop af` | `SZKAPVC` | Restores **all** flags including K,V. Bit 3 stays 0 |

Logical ops still use the full pastraiser mask `SZKAPVC` (how individual bits are computed is instruction-defined; do not invent Z80 N-flag behavior — 8085 has **no N flag**).

## Timing notes

Pastraiser T-states (8085 clocks). Not 8080 (many documented ops differ by 1T).

- Conditional **ret**: 12 taken / 6 not taken.
- Conditional **jp**: 10 / 7 (address bytes skipped when not taken).
- Conditional **call**: 18 / 9.
- `call **` 18, `ret` 10, `rst` 12.
- `halt` is **5**.
- `push` 12, `pop` 10.
- 8-bit ALU register **4**, `(hl)` 7, immediate 7.
- `ld r,r'` **4**, `ld r,(hl)` / `ld (hl),r` 7.
- 8-bit `inc`/`dec` r **4**; `(hl)` 10. 16-bit `inc`/`dec` rp **6**.
- `add hl,rp` 10, `ex de,hl` 4, `ex (sp),hl` **16**.
- `ld hl,(**)` / `ld (**),hl` 16; `ld a,(**)` / `ld (**),a` 13.
- `jp (hl)` / `ld sp,hl` 6.

## Coding rules for this project

1. Emit **Zilog** mnemonics only (`ld a,b` not `MOV A,B`; `jp nz,label` not `JNZ`).
2. Register pairs: `bc`, `de`, `hl`, `af`, `sp` — never Intel `B`, `D`, `H`, `PSW` in new code.
3. Use `(hl)`, `(bc)`, `(de)`, `(**)` for memory; never `M`.
4. Prefer undocumented ops when they clearly win (e.g. `sub hl,bc`, `ld hl,(de)`, `ld (de),hl`, `ld de,hl+*`) **and** the target assembler/CPU path supports them. Prefer **saccharine** (§10) over the two-insn spelling of the same bytes.
5. Never assume Z80 instruction timings or prefix opcodes exist on 8085. **`jr` / `jr cc` are allowed** in normal mode (synthetics on): z80asm emits `jp` / `jp cc` (3 bytes; cond `jp` is 10/7). Same source then assembles for Z80, where `jr` is native. **Strict** / `-no-synth` rejects `jr`. Do not expect a 2-byte relative branch (`18` is `rl de`).
6. When optimizing, consult [references/opcodes.md](references/opcodes.md) for exact size/cycle/flag data.
7. **Assembler support last resort:** fixtures `src/z80asm/dev/cpu/cpu_test_8085_{ok,err}.asm` (and `*_strict_*`). **ok** = z80asm accepts that source form (native, synthetic, or `call __z80asm__*`). **err** = rejected. **`_strict_`** = **synthetics forbidden**. Fixtures may include **Intel** spellings for external-compat testing; **z88dk always writes Zilog**. Full decode: **`tool-z80asm`**. `rg` only; do not bulk-read.
8. **C90 shapes even without C.** When writing 8085 assembly directly, use the shapes documented in this skill (pointer walk vs `a[i]`, word cursor DE, dual cursors, DSUB signed/unsigned, stack-only automatics). Those shapes produce better 8085 than a naïve statement-by-statement lowering.

## Quick lookup

Full 16×16 opcode grid, Intel cross-ref, and macro helpers:

→ **[references/opcodes.md](references/opcodes.md)**

---

# Extended instruction usage

When and how to use the ten 8085 extended instructions. **Encodings, timings, and flags** are in **this skill** and [references/opcodes.md](references/opcodes.md).

Background: [8085 Software — Extended Instructions](https://feilipu.me/2021/09/27/8085-software/) (feilipu, 2021). Present on every 8085 (also Tundra CA80C85B).

**Always emit Zilog mnemonics** (project convention).

## Hard rule: stack variables, not static/BSS

**Do not invent BSS for temps.** Locals, intermediates, and spills live on the stack. BSS/data holds only state that already must outlive the call.

| Allowed in static/BSS | Forbidden in static/BSS |
|-----------------------|-------------------------|
| C **`static`** and **file-scope** objects (honor the C — do not move them to the stack “for 8085 style”) | Locals, temps, intermediate results, compiler scratch |
| True module state, MMIO, interrupt vectors, ROM constants | “Scratch” cells to avoid a push or stack frame |
| | Anything justified only by fewer cycles or easier coding |

- Function **locals, temporaries, and intermediate results** live **only on the stack** (arguments, return slots, pushes, explicit frames).
- Access with **`ld de,sp+*`**, **`ld hl,(de)`**, **`ld (de),hl`**, **`ld a,(de)`**, push/pop, **`ex (sp),hl`**.
- Prefer **pointers passed on the stack** over **new** static cells when the caller already owns the buffer. Do **not** rewrite a C `static` / file-scope object to the stack.
- “Slightly fewer cycles” or “easier to write” is **not** enough justification for static/BSS scratch.
- Function header (purpose, inputs, outputs, uses), including hand-written routines.

## Instruction preferences

| Zilog | Prefer for | Avoid / watch |
|-------|------------|----------------|
| `ld de,sp+*` | SP-relative address of a byte/word on the stack | `*` is **unsigned** 8-bit |
| `ld de,hl+*` | DE ← HL + unsigned offset (struct/buffer) | Same unsigned rule |
| `ld hl,(de)` / `ld (de),hl` | 16-bit load/store through DE | Not Z80 prefix encodings |
| `sub hl,bc` | 16-bit subtract; **== / !=**; signed order **K**; unsigned order **C** | **No borrow-in**; not multi-word subtract chains. Use K/C **immediately**; do not mix |
| `sra hl` | Signed 16-bit arithmetic right shift | V←0; C ← old bit 0; **Z unchanged** — never `sra hl; jp z` |
| `rl de` | Rotate DE left through C; ×2 on DE; 32-bit with HL | **Z unchanged** — never `rl de; jp z`. Pair with `add hl,hl` |
| `jp k,**` / `jp nk,**` | After 16-bit `dec`; signed compare outcomes | K after `dec rp` sets on rollover 0→`$FFFF`, not on **0** |
| `rst v` | Branch to handler if V set | Vector **0040h** must exist |

## Core formulations

### 1. Stack access (primary working storage)

```asm
    ld  de,sp+n        ; n = unsigned offset (0…255)
    ld  hl,(de)        ; word load
    ld  a,(de)         ; byte load
    ld  (de),hl        ; word store
```

Often best: leave the pointer in **DE** and use `(de)` / `ld hl,(de)` without swapping. Second 32-bit value: keep it **on the stack**, not a shadow register bank.

### 2. HL ← SP+n — prefer extended over `ld hl,nn` / `add hl,sp`

Classic (any 16-bit offset):

```asm
    ld  hl,nn          ; 10c, 3B
    add hl,sp          ; 10c, 1B  → total 20c / 4B; sets V,C; DE preserved
```

**Unsigned 8-bit offset** — use `ld de,sp+n` (10c, 2B, no flags) plus `ex de,hl` (4c, 1B, no flags):

| Goal | Sequence | Bytes | Cycles | Flags | DE | Notes |
|------|----------|------:|-------:|-------|-----|-------|
| Pointer in DE, HL untouched | `ld de,sp+n` | 2 | **10** | none | = SP+n | Prefer when HL must stay |
| HL = SP+n, DE free | `ld de,sp+n` / `ex de,hl` | 3 | **14** | none | becomes old HL | **6c faster**, 1B smaller than classic |
| HL = SP+n, **preserve DE** | `ex de,hl` / `ld de,sp+n` / `ex de,hl` | 4 | **18** | none | restored | **2c faster** than classic; same size; no flag damage |

**DE-preserving form** (only final HL is the new value; DE restored; flags untouched):

```asm
    ex  de,hl          ; 4c   DE↔HL
    ld  de,sp+n        ; 10c  DE = SP+n  (old HL in DE is overwritten — OK)
    ex  de,hl          ; 4c   HL = SP+n, DE = original DE
```

Trace: start DE=D₀, HL=H₀ → after 1st `ex`: DE=H₀, HL=D₀ → after `ld de,sp+n`: DE=SP+n, HL=D₀ → after 2nd `ex`: **DE=D₀**, **HL=SP+n**.

Temporary use then restore previous HL (DE ends as SP+n, not original DE):

```asm
    ld  de,sp+n
    ex  de,hl          ; HL = SP+n, DE = old HL
    ; ... use HL ...
    ex  de,hl          ; HL restored; DE = SP+n
```

**Still prefer classic** when offset is not an unsigned 0…255, or when you need the **C/V** from `add hl,sp`.

### 3. Stack frame

```asm
    ; HL = SP+n (pick a sequence from §2)
    ; adjust HL as needed, then:
    ld  sp,hl
```

Document every slot. Drop consumed args in one epilogue:

```asm
    pop bc             ; return address — never pop af for this
    ; pop/discard arg words as required (pop af is OK here to discard only)
    push bc            ; return
```

**`pop af` and the return address:** F bit 3 is hardwired 0 on the 8085 (K and V **are** restored), so a word popped into AF can never be a faithful 16-bit value (`$FFFF` → `$FFF7`). **Never `pop af` the return address** (and never `push af` / `ret` a return path that depends on an intact address). **Do** use `pop af` to **discard** intermediate stack words on return when A/F need not be preserved — the corrupted F is irrelevant because the value is thrown away.

#### Multi-word frame rebuild (no `exx`)

Without alternate registers, a second long value lives **on the stack**, not in a shadow bank. When assembling a clean frame on top of junk:

1. **Push order vs layout.** Stack grows down. For layout top→bottom `W0, W1, W2` (W0 at lowest address / first pop), push **W2, then W1, then W0**. After `pop bc; pop de; pop hl` of pushed temps, restore with `push bc; push de; push hl` only if that matches the desired top word — verify with a depth diagram.
2. **Overlapping copy (memmove).** Copying a block upward when `dest = src + k` and `k < size` **overlaps**. Copy **high → low** (last byte first). Forward copy corrupts the tail.
3. **Raise SP over junk.** After a correct prefix of *N* good bytes sits above *J* junk bytes: copy the *N*-byte frame up by *J* (non-overlapping if *J ≥ N*, else high→low), then `ld hl,J` / `add hl,sp` / `ld sp,hl`.
4. **Product / result in BC·DE·HL while scrubbing.** Hold the full result in registers; do not park the return address in AF. Typical pattern: write result over a callee-owned slot, drop temps with SP math, then:

```asm
    pop hl             ; ret
    pop bc             ; result.bc
    pop de             ; result.ml
    ex  (sp),hl        ; HL = result.mh; (sp) = ret
    ex  de,hl          ; DE = mh, HL = ml
    ret                ; BC DEHL = result; only ret on stack
```

### 4. 16-bit compare and subtract — `sub hl,bc`

```asm
    ld  bc,de          ; if second operand is in DE
    sub hl,bc          ; HL − BC
    jp  z,equal        ; or jp nz,not_equal
```

Signed order (**K**, immediately). `<=` is K **or** Z; `>` is NK and NZ:

```asm
    ld  bc,de
    sub hl,bc
    jp  k,less         ; signed HL < BC
```

Unsigned order (**C** / borrow, immediately). `<=` is C **or** Z; `>` is NC and NZ. Do not use `jp k` for unsigned `<`.

**Polarity.** C sets when **HL < BC** (borrow). For `i < n` tested as
`n−i` (HL=n, BC=i): continue only on **no-borrow AND NZ**:

```asm
    sub hl,bc           ; C => n < i; Z => n == i
    jp  c,done
    jp  z,done
    ; body
```

`jp c,body` here is inverted. `lo<=hi` with a possibly negative `hi`
is **signed** (K or Z), not C.

For multi-word subtract **with borrow**, use **`sub` / `sbc` through A**, not `sub hl,bc`.

### 5. Counted loops — two forms, both valid

16-bit **`dec bc` / `dec de` / `dec hl` / `dec sp`** update **K** only. K sets when the pair rolls from **0 to `$FFFF`**. It is not a zero flag, and this `dec` does not write Z. Do not copy Z80 `dec bc; jp nz`. **C `n--` / `--i == 0` is not `jp k` / `jp nk`.** Those C loops test Z (`ld a,h` / `or l`) or use the nested form below.

**Flat form.** `ld bc,N-1`, body, `dec bc`, `jp nk`. The body runs **N** times, because the trip is the rollover to `$FFFF`, not the arrival at 0. `jp k` / `jp nk` have no `jr` form.

```asm
    ld  bc,N-1
loop:
    ; body, N times
    dec bc
    jp  nk,loop
```

**Nested form.** `dec bc` / `inc b` / `inc c`, then an inner `dec c` / `jp nz` and an outer `dec b` / `jp nz`. Any pair works; **`bc`** is the usual one because HL and DE have other jobs. The inner step is faster than `dec bc` / `jp nk`. The loop is larger: on 8085, `jr` is a 3-byte `jp`. The body runs **BC** times, including a count of 0 (256×256).

```asm
    dec bc
    inc b
    inc c
loop:
    ; body, repeated BC times
    dec c
    jr  nz,loop        ; → jp nz on 8085; native jr on Z80
    dec b
    jr  nz,loop
```

**`jr nz` is allowed** in normal mode when the same source may also build for Z80. Strict mode: write `jp nz`.

Do not mix the setups. `inc b` / `inc c` belongs to the nested form. Putting that pair in front of a flat `jp nk` loop overcounts by 256. Dropping the `-1` on the flat form copies one byte past the range.

### 6. Multiply / divide building blocks — `rl de` + `sub hl,bc`

Shift-add mul and restoring div center on:

- **`rl de`** (and often **`add hl,hl`**) to shift
- **`sub hl,bc`** / **`add hl,bc`** to trial-subtract and restore
- **`ccf`** into quotient bits when dividing

Partial **unroll** when the body is small. Entry style: public DE/HL form → **`ld bc,de`** (or `ld bc,hl`) → HL/BC core so callers that already have BC can join mid-routine.

#### Float divide (math32 / math16) — restoring wins

| Lesson | Detail |
|--------|--------|
| Prefer **restoring** `fsdiv` / `f16_div` for general `/` and for public `inv` | z80 + 8085 cores; large TIMER win on divide-hot code (whetstone ~1.4×) |
| Public reciprocal is restoring `1/x` | `m32_fsinv_fastcall` / `asm_f16_inv` call the restoring divider. NR bodies live in `asm/<cpu>/hist/` and are not assembled. `invsqrt` stays NR |
| 8085 core | Stack-only second operand / temps; `sub hl,bc` + `rl de`; **no** EXX / IX / IY |
| Loop counter | Do not reuse the count register as a working BC/DE mid-loop (classic hang: never reaches `TIMER_STOP`) |
| Rem / count clobber | Keep remainder high and step count off the hot DEHL path (stack slots) |

#### `(de)` stores — only legal forms

On 8085, **`ld (de),r` / `ld (de),n` are illegal as chip ops** for r ≠ A. Valid chip: **`ld a,(de)`**, **`ld (de),a`**, **`ld hl,(de)`**, **`ld (de),hl`**. Saccharine **`ld a,(de+)` / `ld (de-),a`** (and `+`) is the chip op plus `inc`/`dec de` — use it. **`ld (de),l`** / **`ld b,(de+)`** insert `ex de,hl` — not saccharine; prefer `ld (de),hl` or move through A.

#### Style (listings)

- Four-space indent. Prefer **saccharine** (§10): `ld de,hl`, `ld b,(hl+)`, `ld (de-),a`. If DE is dead after a transfer, **`ex de,hl`** over `ld h,d` / `ld l,e`.
- **New 8085-only listings:** blank line after `jp` / `jp cc` / `jp (hl)` / `ret` / `ret cc`. **Not** after `call` / `call cc`. Write `jp`, not `jr`.
- **Existing libsrc:** match that file. math32/math16 cores often blank only after unconditional `jr`/`jp`. Dual-CPU library may write `jr` (assembler → `jp` on 8085).

### 7. Shifts

**Signed 16-bit >>**

```asm
    sra hl
```

**Logical 16-bit >>** (no `srl hl` — **`srl` is Z80 CB, not 8085**):

```asm
    sra hl
    ld  a,$7f
    and h
    ld  h,a            ; force bit 15 clear
```

**`rra`×n is not a logical `>> n`.** `rra` is rotate-through-carry
(Intel `RAR`). After the first `rra`, C holds the old bit 0, so the
next `rra` injects that bit into bit 7. `c=0x91` then four bare `rra`
yields `0x29`, not `0x09`.

8-bit logical `>> n` (n≤4): `rlca`×n then `and ((1<<(8-n))-1)`; or
`and a` **before each** `rra`. 16-bit logical: `sra hl` with H=0, or
the `$7f` form above.

**Logical multi-byte >>** (24/32-bit etc.): chain **`rra` through A**
across bytes — **first** byte with C cleared (`xor a` / `or a` on the
MSB), later bytes consume the previous C. Not Z80 `srl`. Not a bare
`rra`×n on one register. There is **no** `rra d` / `rra e` — `rra` is A
only (`ld a,d` / `rra` / `ld d,a`).

**32-bit <<** (value in DEHL):

```asm
    add hl,hl
    rl  de
```

**32-bit rotate** (sketch):

```asm
    rl  de
    ex  de,hl
    ; continue on the other half
```

**`rl de` as ×2 on DE** for table/struct scaling.

**Bitfield open/close on DE** (packed fields in D/E): open with **`rl de`**; repack with **`rra` via A** into D then E. Test a register for zero without destroying it: **`inc r` / `dec r` / `jp z`**.

### 8. Extra 16-bit slot — `ex (sp),hl`

Push a scratch word; **`ex (sp),hl`** swaps with it when AF/BC/DE/HL are full (16c). **Do not** use `push af`/`pop af` as a free 16-bit temp or to hold a return address: F bit 3 is hardwired 0 (`$FFFF` → `$FFF7` on the round trip). **`pop af` is fine only when the popped word is discarded** (e.g. clearing intermediates off the stack in an epilogue).

### 9. I/O and Z80-only ops to avoid

| Prefer on 8085 | Avoid (Z80-only or wrong) |
|----------------|---------------------------|
| `out (*),a` / `in a,(*)` (byte in A) | `outi`, `in r,(c)`, block I/O |
| `dec b` / `jr nz` (→ `jp nz`) | native `djnz` (`10` is `sra hl`) |
| Stack + DE for second long | `exx`, IX/IY as default temps |
| `sub hl,bc` | Assuming `sbc hl,de` exists |
| `and a` / `rra`, `sra hl` + clear H7, `rlca`×n + mask | Z80 `srl r` / `srl hl` / `bit n,r` (CB prefix; `CB` on 8085 is `rst v`) |
| `ld a,r` / `rra` / `ld r,a` | `rra r` (r ≠ A). `rra` is A only |
| `cpl` / `inc a` (8-bit) or `cpl` both / `inc hl` (16-bit) | Z80 `neg` (`ED 44`) — not 8085 |
| `ld de,sp+*` | `ld bc,sp+*` / `ld hl,sp+*` (LDSI is DE only) |
| `ld hl,(de)` / `ld (de),hl` | `ld bc,(de)` / `ld (de),bc` |
| Open-coded extended-op sequences | Assuming Z80 library mul/div cores |

Assembler must be **8085-aware** (these encodings are not Z80 prefixes).

### 10. Saccharine (zero-cost assembler sugar)

**Saccharine** is a z80asm synthetic whose expansion is exactly the bytes (and flags) you would write by hand. Use it in listings — it is **free** and more readable. Normal mode (`-m8085`); **strict** / `-no-synth` rejects it. Ground truth: `cpu_test_8085_ok.asm` (`tool-z80asm`).

**Use (zero cost):**

| Form | Expansion | Notes |
|------|-----------|--------|
| `ld bc,de` / `ld de,hl` / `ld hl,bc` / … | two 8-bit `ld`s | **`bc`/`de`/`hl` any → any.** Not `af`, not `sp` |
| `ld r,(hl+)` / `ld r,(hl-)` | `ld r,(hl)` / `inc` or `dec hl` | r is A,B,C,D,E,H,L |
| `ld (hl+),r` / `ld (hl-),r` | `ld (hl),r` / `inc` or `dec hl` | |
| `ld a,(de+)` / `ld a,(de-)` | `ld a,(de)` / `inc` or `dec de` | |
| `ld (de+),a` / `ld (de-),a` | `ld (de),a` / `inc` or `dec de` | |
| `add a,(hl+)` / `cp (hl+)` / `inc (hl+)` / … | `(hl)` ALU / `inc hl` | Same family |

```asm
    ld  bc,de          ; park DE in BC
    ld  a,(hl+)        ; *p++
    ld  (de-),a        ; *--q = a
```

**Prefer these over** `ld b,d` / `ld c,e` and over `ld a,(hl)` / `inc hl` as two source lines.

```asm
    ld  bc,hl          ; park lo; DE (hi) stays
    ld  hl,14
    add hl,sp
    ld  sp,hl
    ld  hl,bc
```

**Not saccharine** (assembler accepts; extra `ex` / `push` / helper — do not use for legibility):

| Form | Why it costs |
|------|----------------|
| `ld (de),l` / `ld (de+),b` / `ld b,(de+)` / `ld (de+),n` | `ex de,hl` around `(hl)` |
| `ld (hl+),hl` | push/pop AF |
| `sub hl,de` as a source form | helper `call`, not DSUB |
| `jr` / `jr cc` | 3-byte `jp` on 8085 (allowed in dual-CPU library) |

**`jr` / `jr cc`:** allowed in **normal** mode as `jp` / `jp cc`. Use them when the same source may also build for Z80. 8085-only listings write `jp`. **Strict** / `-no-synth` rejects `jr` and all saccharine. Cost `jr` as a 3-byte `jp` (cond 10/7). `18` is native `rl de`, not `jr`.

## Pitfalls

1. **`pop af` never for function return** — F bit 3 is hardwired 0, so AF cannot hold a correct return address. Use BC/DE/HL for the return word. **`pop af` is OK only to discard** intermediate stack values when the popped data is unused. AF is also not a clean 16-bit temp (`$FFFF` → `$FFF7`).
2. **`sub hl,bc` has no borrow-in** — multi-precision use A + `sbc`.
3. **K ≠ Z on 16-bit dec** — K sets on rollover 0→`$FFFF`. Flat and nested loops are both valid (§5). Do not mix their setups.
4. **Offsets on `ld de,sp+*` / `ld de,hl+*` are unsigned.**
5. **`rst v`** only if **0040h** is defined.
6. **Rotates do not write Z** (pastraiser). `rla` / `rlca` / `rl de` = `-----VC`. `rra` / `rrca` / `sra hl` = `-----0C`. Never `rl de; jp z` or `sra hl; jp z`. Z80 CB `RL` / `SRA` do write Z. Test with `or a` / `and a`, or `inc r` / `dec r` / `jp z` (C kept). **`rra`×n is not logical `>> n`** (rotate-through-carry; §7).
7. **No `exx`, IX, IY, native `djnz` / native `jr`.** `jr` **is allowed** in normal mode (→ `jp`; shared Z80 source). Strict: write `jp`. Second long operand on stack; counted loops via `dec b`/`jr nz` or K pre-dec (§5).
8. **Forward overlapping stack copy corrupts** — see multi-word frame rebuild above.
9. **No copt pass on library asm** — hand-written `libsrc/**` is assembled as-is. Remove copy-backs (`ld r,a` then `ld a,r`) and other dead moves yourself. Match the **target file’s** whitespace (spaces vs tabs); do not reformat to sccz80/copt tab style. **Before finalising** any hand-coded math16/math32 (or similar) edit: scan for copt-equivalent wins (`ex de,hl` / `ld bc,hl` instead of push/pop transfers; drop `ld a,e` after `ld e,a`; pair zeros → `ld hl,0`; etc.) and run the matching suite. Do **not** use `xor a` for `ld a,0` when CF must survive. Full checklist: **`tool-copt`** and **`methodology-measure`** (“Before finalising hand-coded library work”).
10. **Illegal chip `(de)` stores** — only `a` / `hl`. Saccharine `ld (de+),a` is fine. `ld (de),l` assembling is a **paid** `ex de,hl` expansion, not a chip op.
11. **`__CPU_INTEL__` is set for 8085.** 9-common `IF __CPU_INTEL__` takes the 8080-portable path and will not emit `rl de` / `sra hl`. Do not “fix” those files with `#if __CPU_8085__`. Fork into `7-8085/` and list the module first (`l/util/8085.lst`, `l/sccz80/8085.lst`). Existing forks: `l_lsl_dehl`, `l_asr_dehl`, `l_long_asr`, `l_small_atoul` / `htoul` / `otoul` / `utoa`, `l_gint1sp`…`l_gint8sp`. **New 8085-only code** does not `call l_gint*sp` — open-code `ld de,sp+*` / `ld hl,(de)`.
12. **No `srl`, no `bit n,r`, no `ld bc,sp+*`, no `ld bc,(de)`.** `CB` is `rst v`. LDSI is **DE** only. Word through DE is HL. `inc`/`dec` on a pair are **±1 byte**, not ±element.
13. **`ei` does not enable interrupts until the following instruction has completed.** `ei` / `ret` returns without an interrupt between them. An interrupt cannot land on the instruction after `ei`.
14. **The initial SP is the first untouched address.** `push` writes the old SP−1 and the old SP−2. A top two bytes below the next object leaves those two bytes empty. See **Stack top**.

## Preference order (when writing 8085-only code)

1. Stack-only locals/temps/intermediates. **Do not invent BSS scratch.** C `static` / file-scope and true module state stay in BSS/data.
2. **`ld de,sp+*`** for stack pointers; **`ex de,hl`** forms for HL←SP+n (see §2) over `ld hl,nn`/`add hl,sp` when offset is u8.
3. **`ld hl,(de)` / `ld (de),hl` / `ld a,(de)`** for stack traffic through DE.
4. **`sub hl,bc`** for 16-bit == / != (Z); signed order **K**; unsigned order **C**.
5. Counted loops (§5): flat `ld bc,N-1` / `jp nk`, or nested `inc b` / `inc c`. Do not mix them. Not `n--` → `jp nk`.
6. **`rl de`** for ×2, mul/div shifts, 32-bit with HL.
7. **`sra hl`** for signed 16-bit >>; logical multi-byte >> via A.
8. Fall back to 8080-portable sequences only when the binary must run without 8085 extended ops.
9. Name the shape (kernel) before emitting opcodes, even for hand-written asm.
10. Write **saccharine** (`ld bc,de`, `ld b,(hl+)`, `ld (de-),a`) instead of the two-insn spelling.

## Related

- Full opcode grid: [references/opcodes.md](references/opcodes.md)
- 8080-only jobs (no extras): `cpu-8080` in the z88dk tree — this pack does not ship it
- How to read z80asm ok/err fixtures: `tool-z80asm` (`src/z80asm/dev/cpu/` in the z88dk tree)
- C90 shapes for better 8085 asm (hand-written or from C): see this skill's shape rules
- Measurement / A/B: `methodology-measure`
- copt vs library asm: `tool-copt`
- Design notes: https://feilipu.me/2021/09/27/8085-software/
