# ADR 0190: a constant-count copy or fill loop is a block operation

## Context

`for (i = 0; i < 4; i++) slot_key[idx][i] = k[i];` in hashbench took 341 T a byte in the IX
frame, with the index and the byte both in the frame. `IR_MEMCPY` and `IR_MEMSET` already exist
for `__builtin_memcpy` and `__builtin_memset` with a constant count.

## Decision

`ir_opt_loop_blockop` runs after LICM. It rewrites a single-entry loop when the header is
`i < N` (or `i != N`) with a constant N >= 2, `i` starts at 0 and steps by one, and the body holds
one byte store to `base + i`, at most one byte load from another `base + i`, and otherwise only
loop-invariant address and constant ops, which it moves before the loop. `i` is left at N.

Both block forms go forwards a byte at a time, as the loop does, so overlapping buffers need no
test. A loop that loads a pointer from memory is left alone, because the byte store may change
it, as are volatile, `__far`, `__addressmod` and port accesses. 8080, 8085, VM1 and gbz80 have
no `ldir`, so there the block ops emit an inline loop counted in C (in BC above 256 bytes).

Gate: `--opt-disable=loop-blockop`.

## Result

On the benchmarks (902 cells, 80cc fp and sp) only hashbench changes: 6.7 to 11.9 % fewer ticks
and 35 to 68 bytes smaller on every CPU; z80 fp 29.33M -> 27.06M, 8080 sp 33.43M -> 30.86M.

## Not done

A variable count (`while (n--) *d++ = *s++;`) needs block ops that take the count in a vreg.
