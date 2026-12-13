# ADR 0156 — NOPs are removed before allocation

Status: **Accepted**. On by default (`nop-drop`), covered by
`test/suites/long_ir/nopdrop.c` and `idxderef.c`. Item 6 of
`REGALLOC_GAPS_PLAN.md`, the first change after its census.

## Context

The census for item 6 (a value held in HL for more than one op) counted the words
the lowerer stores and reloads where the def and every use are in one block. One
class was a gap of nothing but `IR_NOP` ops between a def and its reader: 93 values
in the corpus, 36 of them behind exactly one NOP. The passes turn dead or folded
ops into NOPs and leave them in place (CSE reusing an earlier load is the usual
source). A NOP emits nothing, but every "the next op reads it" test looks at op
`j + 1`: `op_dst_spill_is_dead` in the allocator, `def_dst_dead` in the lowerer,
and the lowerer's one-op lookahead (ADR 0003). With a NOP at `j + 1`, the value
goes through a frame slot.

### First try: make the tests skip NOPs (rejected)

A shared `hl_next_op` that stepped over NOPs, used by both predicates, changed 160
builds and broke `idxderef` on every CPU: the lowerer's other lookaheads still
looked at `j + 1`, so the predicates and the render disagreed. Changing every
lookahead is a long list; removing the NOPs makes all of them agree at once.

## Decision

1. **`nop-drop`** (ir_lower.c, before `ir_compact_vregs`): remove the `IR_NOP` ops
   from every block before liveness and allocation. A block that would be empty
   keeps one NOP.
2. **`home-dst-live`** (`def_dst_dead`): a value whose home is BC or DE is never
   "dead after the next op". Without the NOPs, `idxderef`'s `fpcalls_sum` put two
   adds to a BC-homed sum side by side. The first add's result counted as dead (the
   next add reads it from HL), so BC was not written. But the next add, whose other
   operand is in a slot, loads that operand into HL and adds BC. That is a
   pre-existing lowerer bug which the NOP hid. A home must hold its value. With
   `nop-drop` off, the guard alone changes 4 corpus builds by 1-2 lines (a dead
   store before a return).
3. **`dead-slot-autopush`** (`rec_end`): the partial dead-slot drop also runs when
   the whole frame is dead but the function has an auto-pushed (fastcall)
   parameter. The whole-frame retry refuses that case, and the partial drop
   required `deadbytes < fs`, so neither ran and the frame stayed. `nopdrop.c`'s
   `move()` showed it: its result rode HL, its slot was never touched, and the
   2-byte frame grew to 4.
4. Two copt rules in `lib/80cc_rules.1` for shapes that NOP removal makes
   common:
   - `#NDK`: `ld hl,K; ex de,hl; pop hl` becomes `ld de,K; pop hl`. Immediates
     only: no `(nn)`, no `sp+n`.
   - `#NDL`: `ex de,hl; ld hl,(ix+d); add hl,de; ex de,hl; ld hl,X` becomes
     `ld de,(ix+d); add hl,de; ...`. DE is the same after the `ex`.

## Results

Corpus (`examples/`, `support/benchmarks`, the bench sources), z80 sp, z80 fp and
8080, code_compiler bytes, `nop-drop` on vs off: 174 builds changed, **-1,535 B**.
156 builds are smaller (-1,582 B) and 18 larger (+47 B).

Benches, all three options on vs off, 33 benches x {z80, z80 fp, 8080}, with the
copt rules: geomean ticks **0.9983**, bytes 1.0002. No bench failed.

| bench | z80 | fp | 8080 |
|---|---|---|---|
| recordbench | -4.2 % | -4.2 % | -3.1 % |
| widthbench | -2.5 % | 0 | -1.7 % |
| structbench | -0.13 % | -0.23 % | -0.09 % |
| localbench | -0.06 % | 0 | -0.05 % |

The other cells change by a few ticks: allocation churn in the framework's
`suite_add_test_real`, +3 B on z80 and +1 B on 8080. Removing ops shortens live
ranges, and the allocator gives BC to a different value there. 11 benches on 8080
are 1-2 ticks slower because of it; no other cell is slower.

Without the copt rules, widthbench fp was +0.14 % (`ld hl,_ubuf; ex de,hl; pop hl`)
and localbench fp +0.02 % (`ex de,hl; ld hl,(ix-6); add hl,de`). `#NDK` and `#NDL`
bring both back to the old code.

A first version of `#NDL` matched `ld hl,(%1)` for any `%1`. In a long_ir run it
turned `ld hl,(sp+20)` into `ld de,(sp+20)`, which does not exist (boolcarry, Rabbit).
`(hl)` and `(nn)` would be wrong in the same way. The rule matches `(ix%1)` only,
and `%2` must not address through HL, because HL differs between the two forms at
that point.

## Consequences

- Op indices are smaller after the pass. Nothing before it keeps indices across
  it. Code after it sees no NOPs.
- `IR_OFF=nop-drop,home-dst-live,dead-slot-autopush` reproduces the previous
  code, apart from the two copt rules.
- The census's other classes are unchanged. Class C (a constant load between a
  def and a helper call that reads it) needs the rematerialisation decision moved
  before allocation (item 6, steps 2-4). Class A (a pointer stored through, or an
  address read twice) is a separate lowering question.
