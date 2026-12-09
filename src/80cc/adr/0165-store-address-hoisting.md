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

## Results (z80, speed preset)

| benchmark | cycles | size |
|---|---|---|
| coremark | -5.3% (29.70M -> 28.13M) | -64 B |
| linsolve | -2.4% | -23 B |
| stdcbench | -1.4% | +38 B |
| dhrystone | -0.9% | +23 B |
| aes256 | -1.1% alone, -10.8% with ADR 0164's `ivsr-zx` | +23 B |
| puff | **+1.0%** | +16 B |

The other 11 benchmarks are unchanged. The puff regression comes from a hoisted address that no longer
fits a register and is reloaded from a slot in the loop; it was accepted because the sum is positive and
the regression is small. `--opt-disable=licm-store-addr` restores the old behaviour.
