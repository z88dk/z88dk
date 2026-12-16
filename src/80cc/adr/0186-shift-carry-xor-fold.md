# ADR 0186: shift by one, xor a constant on the bit shifted out

## Context

A CRC step, a GF(2^n) doubling (AES `xtime`) and a Galois LFSR all compute
`(x << 1) ^ (bit shifted out ? K : 0)`, or the right-shifting mirror for a reflected CRC.
80cc compiled the if/else and ternary spellings as a diamond, with a test, two arms and a
join, and the expression spelling as a shift plus a multiply of a 0/1 value by K. The
shift already produces the bit that is tested.

## Decision

A late IR op, `IR_SHL_CXOR` (`imm` = K, `IR_CX_RIGHT` selects the right shift), built by two
passes that run after the optimisation fixpoint, so no earlier pass sees it:

- `ir_opt_shl_cxor`: the diamond (test of the top bit, or bit 0 for a right shift; a
  then-arm `(x<<1) ^ K`; an else-arm `x<<1`; same destination) becomes one op. When the
  join block is left with one predecessor it is merged into the fused block, and the block
  is examined again so a run of unrolled steps all fold. The merge matters: the lowerer
  flushes a dirty byte home at a block's end only for a merge or a back edge.
- `ir_opt_shl_cxor_expr`: `(x<<1) ^ f(bit)` where `bit` is `(x>>top)&1` (or `x&1`) and
  `f` is a chain of shifts and adds that gives 0 at bit=0 and K at bit=1, found by
  evaluating the chain at both values. Byte `xtime` folds this way.

The lowerer shifts first and branches on the carry: `add a,a` / `add hl,hl` / `add hl,hl;
rl e; rl d` (right: `srl`/`rr`), then `jr nc` over byte-wise xors of K through A. CPUs with
no CB prefix shift through A (`or a; rra`). A byte in a resident home shifts there; a long
at the stack top is popped and pushed back once; inside the DE:HL loop region (ADR 0185)
the op works in place.

## Consequences

- crcbench -43% ticks / -5% size on fp (107.5M to 60.9M), -48% on gbz80, -41% on 8080;
  z80-bench crc32 -34% (z80) and -18% (sm83), both smaller; charbench -1.5% to -13%;
  aes256 -3.5% (the fold only shortens `xtime`; its call overhead is untouched).
  coremark and dhrystone are byte-identical with the gates on or off.
- Over the whole tree only CRC-shaped test sources and two benchmarks change.
- Not folded: the word expression `((x>>15)&1)*K` (an earlier pass narrows it to byte
  ops first), the 32-bit expression with a large K (the multiply stays a helper call), and
  the `K & -bit` spelling.
- Gates: `shl-cxor` (both passes), `shl-cxor-expr`, `shl-cxor-merge`, `shl-cxor-tos`.
  Test: long_ir `shlcxor` (13 variants, an asm check, a gate-off run).

## Two enabling changes

- **A 0/1 value times a constant** (`bool-mul`, ir_build.c): where the AST helper
  `expr_nonneg_max` proves an operand is 0 or 1, `v * C` is `(-v) & C`, two ops, instead of
  the shift-and-add chain for C. That is `(x & 1) * K`, `(a < b) * K`, `((x>>7)&1) * 0x1b`.
- **Inline cost of the optimised body** (`inline-opt-cost`, ir_build.c): the inliner's cost
  limit (ADR 0144) is measured on the raw build, which counts byte-to-int conversions, a
  literal that ends up unused and an expanded chain that later passes remove. When the raw
  cost is within four times the limit, the body is costed again on a scratch clone after the
  size-reducing passes (and the expression fold); it is inlined when that cost is within the
  limit and at most half the raw cost. A body only a little over the limit is left alone:
  that is where the limit was tuned, and inlining it grows the code.

aes256 inlines `xtime` at every site: z80 62.0M to 54.3M ticks (-12.5%) and 3427 to 3155
bytes; sm83 -12%. All 17 z80-bench benchmarks other than aes256 are byte-identical on
z80 and sm83. Over the tree, seven further sources change, with instruction counts from
-51 to +17.


## Join-block merge is not optional

The fold merges the join block into the block that holds the fold when the join has one
predecessor. This is not a switch that can be turned off: with the merge disabled, the 8085
crc8 loop in `shlcxor` returns a wrong value, because the byte home that the fold leaves dirty is
never stored before the loop's flag-consuming back edge (`jp nk`). The same loops with the
whole fold disabled (the original diamond) pass, so the weakness is in how the dirty byte
home crosses the block boundary after a fold, not in the diamond. The `shl-cxor-merge` gate
was removed and the merge is unconditional. Root cause of the unmerged case is not found.
