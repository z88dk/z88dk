# ADR 0153 — A boolean value added to a counter

Status: **Accepted**. On by default (`cse-synth-rhs`, `cond-inc`), covered by
`test/suites/long_ir/condinc.c`.

## Context

`cmpbench` adds 16 `&&` chains to a counter: `n += (rc == K && p[i] == K && p[j] != K+1)`.
80cc took 4.59M ticks on z80 against x80cc's 3.51M, and 5.44M on the 8080 against
3.49M. Two separate things were wrong.

1. **Loads hoisted out of `&&`.** The AST pass that synthesises temporaries for
   repeated subexpressions (`cse-synth`) collected from both operands of `&&` and
   `||`. A load `p[12]` that appears on the right of two different chains was hoisted
   to the top of the function. Nine such loads were computed on every call, whether
   or not their chains got that far, and kept live across the whole function in
   stack slots, each reload (`ld hl,N; add hl,sp; ld a,(hl)`, 28 T) dearer than the
   `ld a,(ix+d)` (19 T) it replaced. The pass already refused to look into `if`
   and `?:` arms and `switch` bodies for this reason; the right operand of `&&` /
   `||` is the same kind of arm.
2. **The 0/1 was built and then added.** Each chain ended in two blocks, `t = 1` and
   `t = 0`, joining at `n = n + t`: `ld hl,1; jp J; F: ld hl,0; J: add hl,bc;
   ld bc,hl`, about 30-40 T even when the chain is false, which is most of the time.

## Decision

1. `collect_sef_subtrees` collects only the left operand of `&&` and `||`.
2. `ir_opt_cond_inc`: when a block J has exactly two predecessors, one `t = 1; br J`
   and one `t = 0; br J`, J begins with `d = n + t` (or `n - t`, or `t + n`), and t
   is read nowhere else, the add moves into the predecessors: `d = n + 1` on the
   true side, nothing (or `d = n`) on the false side, and J loses it. The false
   block, now empty, is threaded away later.

## Consequences

`cmpbench` (each step off → on; nothing else changed on any of these CPUs):

| CPU   | before | `cse-synth-rhs` | + `cond-inc` | x80cc |
|-------|--------|-----------------|--------------|-------|
| z80   | 4.59M  | 4.12M           | 3.53M        | 3.51M |
| 8080  | 5.44M  | 4.24M           | 3.63M        | 3.49M |
| 8085  | 4.26M  | 3.46M           | 2.89M        | —     |
| gbz80 | 4.69M  | 3.72M           | 3.15M        | —     |
| vm1   | 5.35M  | 4.16M           | 3.54M        | —     |

Bytes fall 159-263 on each CPU (z80 4,396 → 4,133).

What is left is register choice: the parameter `rc` is reloaded from the caller's
slot in every arm, and DE is unused, because every DE word home requires a loop
(`REGALLOC_GAPS_PLAN.md`, item 1).
