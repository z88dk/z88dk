# ADR 0165 — The address of a store target is hoisted out of loops

Status: **Accepted**. `licm-store-addr` is on by default. Test:
`test/suites/long_ir/licmstore.c` (shapes where the base or row changes inside the loop must not
hoist; a switch-off build).

## Context

The AST-level loop-invariant code motion (`1licm_N` temporaries) collected invariant subtrees from the
right-hand side of an assignment only: "the left-hand side is an lvalue, a store target". But
`(*state)[i][j] ^= RoundKey[...]` has `state + i*4` in its address, which does not change in the `j`
loop. Only the final dereference is the store; the address arithmetic is an ordinary value. AES's
`AddRoundKey` rebuilt it on every byte.

## Decision

`licm_collect_invariants` also collects from the address of the left-hand side: the operand of a
`deref` for a compound assignment, and the left operand itself for a plain `=`, whose left is already
an address. The whole left side is never hoisted when it is the store target. Everything the existing
gates require still applies: the subtree must be side-effect free, safe to hoist, and read nothing
the loop modifies (a store through a computed address makes the loop opaque to globals and escaped
locals, as before).

A loop with a constant trip count of at most two (`i = X; i < B` or `i <= B` with `B - X` a constant,
stepped by `++`) is skipped (`licm-store-addr-trips`): dhrystone's `Proc_8` hoisted a multiply out of a
two-trip loop for -0.9% cycles and +23 B, and the gate gives that trade back.

A candidate found this way must also contain a scaled index (a shift or a multiply), and must not be a
bare shift of a variable. A bare `p + constant` is a field address that the code generator folds into the
access, so hoisting it only adds a setup and a frame slot: puff's `decode` and `construct` hoisted `s + 20`
and `h + 2`, grew 16 bytes and ran 1.0% slower. A bare `i << 2` is about as cheap to recompute as to reload
from a slot: hashbench (+34 B, +1.2% cycles on gbz80, vm1, 8080 and r800) and queenbench (+11 B, +0.9%) each
hoisted one, and are back to their previous size and cycles. `base + (i << 2)`, which AES's `state + i*4` is,
and anything with a multiply, are still hoisted.

## Results (z80, speed preset)

| benchmark | cycles | size |
|---|---|---|
| coremark | -5.3% (29.70M -> 28.13M) | -64 B |
| linsolve | -2.4% | -23 B |
| stdcbench | -1.4% | +19 B |
| dhrystone | unchanged | unchanged |
| aes256 | -1.1% alone, -10.8% with ADR 0164's `ivsr-zx` | +23 B |
| puff | unchanged | unchanged |

The other 12 benchmarks are unchanged. What remains costly: stdcbench's `imul_mv` hoists `&r[i]` out of a loop
whose trip count is a parameter, so no gate can see it: that one function is 0.29M ticks slower and 28 B bigger,
while `imul_mm` in the same program gains 1.43M and shrinks 9 B. `--opt-disable=licm-store-addr` restores the old
behaviour.

## Across the benchmark matrix

`test/suites/refresh_80cc_matrix.py`, 41 benchmarks, 13 CPUs, frame-pointer and stack-pointer builds (902
cells), baseline compiler at `e5433c1fa8` against this branch. The bare-shift rule above is the result of the
first comparison, which showed hashbench and queenbench losing; see ADR 0166 for the harness size growth that
the same comparison found.
