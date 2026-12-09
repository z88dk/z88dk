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

A candidate found this way must also contain a scaled index (a shift or a multiply). A bare
`p + constant` is a field address that the code generator folds into the access, so hoisting it only
adds a setup and a frame slot: puff's `decode` and `construct` hoisted `s + 20` and `h + 2`, grew 16
bytes and ran 1.0% slower.

## Results (z80, speed preset)

| benchmark | cycles | size |
|---|---|---|
| coremark | -5.3% (29.70M -> 28.13M) | -64 B |
| linsolve | -2.4% | -23 B |
| stdcbench | -1.4% | +19 B |
| dhrystone | -0.9% | +23 B |
| aes256 | -1.1% alone, -10.8% with ADR 0164's `ivsr-zx` | +23 B |
| puff | unchanged | unchanged |

The other 12 benchmarks are unchanged. What remains costly: dhrystone's `Proc_8` hoists
`Arr_2 + Int_Loc*100` out of a two-trip loop (+23 B for -0.9%, one multiply saved), and stdcbench's `imul_mv`
hoists `&r[i]` (+28 B). `--opt-disable=licm-store-addr` restores the old behaviour.
