# ADR 0164 — IVSR: a counter times an invariant, and a byte counter's index

Status: **Accepted**. `ivsr-mul` and `ivsr-zx` are on by default. Tests:
`test/suites/long_ir/ivsrmul.c` (asm check that `sum_u32` has no `l_mult` call, switch-off build) and
`ivsrzx.c` (switch-off build).

## Context

After ADR 0162 and 0163 the profile of CoreMark against sdcc showed 12,767 `l_mult_u` calls to its
6,241. The extra ones were `k * N` and `i * s + j` recomputed with a multiply every trip. The
induction-variable strength reduction (ADR 0008) only knew a constant stride.

For AES the loops use `uint8_t` counters, `a[j]` reaches the address through a zero-extension, and
that shape was never recognised: `AddRoundKey` recomputed `state + i*4 + j` and `RoundKey + ...` on
every byte at about 445 T, against llvm's 171 T.

## Decision

1. **`ivsr-mul`** (`ir_opt_ivsr_mul`, after `ir_opt_ivsr`). In a single-latch loop, a call of
   `l_mult_u`/`l_mult` whose operands are a basic IV `k` (literal start 0 or 1, step +1 or -1) and a
   value `N` that nothing in the loop writes becomes a copy of a running sum `s`: `s = 0` (or `N`)
   in the pre-header and `s += N` (or `-=`) directly after the counter's own step. A 32-bit counter
   read through a truncation is handled: the low 16 bits of the product depend only on the low 16
   bits of `k`, and the sum wraps the same way. The call is replaced only where it reads the counter
   at the value `s` was kept for. Software-multiply CPUs only (not z80n, z180, ez80, kc160, Rabbit,
   R800), because a hardware multiply is about as cheap as a carried sum.
2. **`ivsr-zx`.** A single-use `CONV_ZX` of a byte counter (alone, or under a `SHL`) is a valid
   IVSR index term when the counter counts up from a literal and a constant bound on its exit test
   keeps it at most 255. The pointer steps by one element a trip. `ivsr_basic_iv` also accepts a start
   that is a truncation of a literal, which is how a byte counter's `= 0` arrives before constant
   folding. A byte counter keeps its own exit test: the `inc c; cp 4` compare is about 27 T, where the
   rewritten pointer compare against an end address in a frame slot was about 100 T.

## Results (z80, speed preset)

| change | result |
|---|---|
| `ivsr-mul` | CoreMark 33.47M -> 30.63M (-8.5%), stdcbench 91.2M -> 84.1M (-7.8%), each smaller; other 15 unchanged |
| `ivsr-zx` (with ADR 0165) | aes256 72.08M -> 64.27M (-10.8%), +39 B |

## Tried and rejected

- **LFTR of a byte counter.** The first `ivsr-zx` made aes256 3.4% slower: `SubBytes` went from 14.9M
  to 19.7M because the cheap byte compare was replaced by a pointer compare against a slot. Keeping the
  byte compare gave the -10.8% above.
- **Chaining a second round that steps a pointer from a stepped integer** (`m[i*s + j]`: round one steps
  `i*s + j`, round two steps `m + 2*(...)` from a non-literal start). It works, but the pointer has no
  register and lives in a slot: 52 T of slot traffic against a 46 T rebuild. No benchmark moved and
  `imul_mv`'s code was unchanged, so it was not kept. IVSR's own gate warns that a stepped pointer only
  pays when it can stay in BC.
