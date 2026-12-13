# ADR 0157 — A helper's HL argument behind a constant rides HL

Status: **Accepted**. On by default (`hcall-const-hl`), covered by
`test/suites/long_ir/hcallconst.c`. Item 6 of `REGALLOC_GAPS_PLAN.md`, class C
of its census.

## Context

`x = ...; K = const; helper(x, K)` is how `x / K`, `x % K` and `x * K` reach
a library helper: the helper takes x in HL and K in DE. The constant load sits
between x's def and its one reader, so x is stored to a slot and reloaded,
although the helper call loads DE first (`ld de,K`, HL untouched) and would have
found x in HL.

The first try at this (ADR 0155, backed out) let the two dead-dst predicates step
over the constant. The lowerer then still emitted `ld hl,K` for the constant where
it stood, and the call read a slot that was never written. ADR 0156 showed the
general lesson: the lowerer has many one-op lookaheads, so change the IR, not
the predicates.

## Decision

1. **`ir_remat_imm_word`** (ir_alloc.c): the lowerer's rematerialisation test
   for an `LD_IMM` (one def, word, not address-taken, volatile, a parameter or a
   store base), computed from the IR alone so the allocator can ask before the
   remat table exists.
2. **`ir_hl_arg_const`**: the next op takes x first, from HL, with a
   rematerialised constant K as its other argument. Two cases:
   - an `HCALL` with no stacked arguments and two register ones (x in HL, K in
     DE; the helper loads DE first);
   - **`fc1-const-hl`**: a direct `__z88dk_fastcall(1)` call with nothing
     pre-pushed (x to DE through HL with `ex de,hl`, the `fastcall1-swap` path,
     then `ld hl,K`).

   Both `op_dst_spill_is_dead` (allocator) and `def_dst_dead` (lowerer) accept
   it as a cache-served reader.
3. **The move** (ir_lower.c, after `nop-drop`): the constant load goes up above
   the chain of ops that each feed the next, so it splits no def from its next-op
   reader. Moving it only above x's def split the `LD_MEM`/`XOR` pair before it
   in a loop, and the loaded value was parked on the stack.
4. **`Op.remat_hoisted`**: a moved constant's def emits nothing
   (`gen_ld_imm`, through `remat_def_materialization_dead`). The call
   rematerialises it (into DE for a helper, into HL for fastcall(1)).

## Results

Corpus (`examples/`, `support/benchmarks`, bench sources), z80 sp, z80 fp,
8080, code bytes: 18 builds changed, all smaller, **-355 B**. The census counted
115 class-C values, but most were copies of the same benchmark under several
compiler directories, and calls that are not helpers are not covered.

Benches, 33 x {z80, fp, 8080}: hashbench -0.1 %, lexbench -0.02 %, nothing
slower, geomean 0.99998. On 8085, vm1, z180, ez80, gbz80, r2ka, r4k, r6k, kc160,
z80n and r800 (sp): nothing slower, no failure. The Rabbits gain most, because
they multiply through a helper: divbench -3.0 %, bitfieldbench -1.8 %, sortbench
-0.9 %, matrixbench -0.3 % (geomean 0.998). hashbench -0.1 % on z180, ez80, z80n,
r800.

maskbench under `IR_AUTO_FASTCALL1=1` (its `look(key, 0x7ff)` is the fastcall(1)
case): z80 30.95M -> 30.44M ticks, fp 24.05M -> 23.62M, which is -1.6 % against
the default build (it was 0.02 % slower before). 8080 is unchanged; the back-out
keeps the stack form there.

`IR_AUTO_FASTCALL1=1` against the default, both with this change, 33 benches on
14 configurations: no cell slower and no failure. Geomean ticks: z80 0.9918, fp
0.9887, 8080 0.9948, 8085 0.9990, vm1 0.9953, z180 0.9890, ez80 0.9935, gbz80
0.9956, r2ka/r4k/r6k 0.9947, kc160 0.9962, z80n 0.9914, r800 0.9862; bytes
0.9983-0.9999. long_ir under `IR_AUTO_FASTCALL1=1` has only the known failures.
maskbench was the last loss listed against making it the default (ADR 0155).

## Consequences

- `IR_OFF=hcall-const-hl` restores the previous code; `IR_OFF=fc1-const-hl` only
  the fastcall(1) part.
