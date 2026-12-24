# ADR 0192: long long add, subtract and logic ops on their operands in place

## Status

**Parked. Not implemented in the tree** (2026-12-24). It was built and passed long_ir, but the
gain has only been seen in microbenchmarks and the approach is not yet accepted.

## Context

Every 64-bit operation goes through `__i64_acc`: load one operand (8 bytes), push it, load the
other, call a helper, store the result. `g = a; g ^= b; g += 3; g -= a` makes seven loads and
four stores.

libsrc already had routines that work on addresses, `l_add_64_mde_mhl` (`*de += *hl`),
`l_sub_64_mde_mhl` and the `_mde_mbc_mhl` forms (`*de = *bc op *hl`); `l_i64_add` itself calls
the first. Editing the asm of the case above by hand took it from 4702 to 2274 T-states per
call with add, subtract and the copy in place, and to 1228 with xor in place too.

## What was tried

- add, sub, and, or and xor call the address routines when the operands can be addressed:
  frame slots, globals, pointer targets (members and elements included) and literal-pool
  constants. The result goes straight to a slot, a global or through a pointer. A value
  already in `__i64_acc`, or taken from it by the next op, stays on the old path.
- and, or and xor need six routines the library does not have, a `*de op= *hl` and a
  `*de = *bc op *hl` form of each. `l_add_64_mde_mbc_mhl` is only in the z80 list, so 8080 and
  gbz80 need it added.
- Globals go through wide-mem.
- A pointer operand must become an operand of the op in the IR, because the allocator
  otherwise treats the pointer as dead after the load.
- `+= -= &= |= ^=` with a literal read it from the pool.

## Measured

z80 `+test`, T-states per call:

| Case | before | in place | x80cc |
|---|---|---|---|
| sum of 8 array elements | 11791 | 3723 | 4747 |
| global updates (above) | 4701 | 1494 | 1134 |
| add, and/or/xor, shifts, compare, `a++` | unchanged | unchanged | |
| multiply, divide | level | level | |

No change at all, in ticks or size, on any of the real 64-bit programs tried: a 64-bit
popcount program, and z80-bench's `fact64` and `pi64`. Their hot code works on temporaries that are already in
`__i64_acc`, or is multiply, divide and remainder.

## Costs

- A second calling convention for 64-bit helpers (addresses in DE, HL, BC) beside the
  accumulator-and-stack one, with its own library entry points.
- About 370 lines in the compiler and two lowering paths. The test for when an op can work in
  place must agree with the code that decides which temporaries are never stored (`compute_no_slot_wide`, `wide_next_reads_acc`,
  `wide_prepush_target`): a disagreement is a miscompile.
- Two `long long` objects reached through pointers would be assumed to be the same or disjoint. A
  partial overlap (casts into a byte buffer) would give a wrong result. Partly overlapping
  globals can be detected.

## Why it was parked

The gain needs `long long` variables that are updated and stored back. No real program
measured so far spends its time doing that, and compare and shifts would need still more
entry points.

## To reopen

Find code of that shape that matters to someone. Not tried: compare and shifts by
a constant in place. Not measured: the pool constants on their own,
and the three-operand routines with `__i64_acc` as destination for results that are returned
or consumed at once.
