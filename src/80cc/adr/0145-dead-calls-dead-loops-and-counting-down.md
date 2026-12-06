# ADR 0145 — Dead calls, dead loops, counting down, and the stack pair

Status: **Accepted**. All five are implemented and on by default; each has an
`--opt-disable` switch, and each has a regression test in `test/suites/long_ir`.

## Context

`fib2.c` is a Fibonacci function called 20,000 times from `main`, with the
result unused. sdcc removes the calls; a second compiler (`x80cc`) reduces `main`
to `ld hl,0; ret` and runs the loop in about 76 T per iteration. 80cc took 44.6M
ticks on it, and 45.1M with the result used. The work below closed that gap and
went past sdcc (33.4M) on the used-result form.

| `fib3.c` (result used, z80) | ticks |
|---|---|
| before | 45.1M |
| after | 21.8M (sdcc 33.4M) |
| `fib2.c` (result unused) | 44.6M → 6.6K (sdcc 505K) |
| `fib3.c`, 8080 | 49.0M → 22.8M (sccz80 160M) |

## Decisions

**1. A call to a pure function with an unused result is not made** (`pure-call`).
A function is pure when, as built, every op only computes a value, reads
memory that is not volatile, banked or a port, writes only its own frame, or
calls a function already known pure; and every loop has a conditional exit. The
test is a whitelist (`pure_op_ok`), so anything not listed is impure. Calls
only to functions defined earlier, so there is no recursion. Arguments are still
evaluated for their effects. Only a call in statement position is dropped.
Loops are allowed because C11 6.8.5p6 lets a compiler assume a loop with a
non-constant controlling expression terminates.

**2. A loop index read only by its exit test counts down** (`countdown`). With
`i` starting at 0, stepping by 1, dead after the loop, and a bound the loop does
not write, `c = n` counts down to zero and the test is `c != 0`. A signed bound
is clamped to `max(0, n)` once in the pre-header with `IR_SMAX0`, whose result
the allocator now keeps in BC. Not
done yet: byte-width indices and constant bounds.

**3. A loop that computes nothing is removed** (`dead-loop`). Every op in the
loop body only computes a value; no store, call or memory read; nothing it
defines is used outside; one exit, a conditional branch. The body is the set of
blocks that reach a back edge without passing the header, since this builder
lays rotated loops out non-contiguously. The phantom zero-trip guard in front of
a constant-trip loop is removed with it. This also removes busy-wait delay loops
over locals (`for (i = 0; i < 1000; i++);`), as sdcc and gcc do. A loop over a
`volatile`, or one that reads memory (a spin on a flag), is kept.

**4. A word at the top of the stack read by one move and overwritten by the next
is a `pop` and a `push`** (`tos-swap`): `t = b; b = a` with `b` at sp+0. It
writes only to index registers or a stack transient and reads only from an index
home or a register the lowerer's belief says holds the value; a BC or DE home is
shared by several values in turn, so the home alone proves nothing.

**5. Two words held at the top of the stack that rotate are five instructions**
(`tos-pair`): `t = b; b = a; a = a + t` with `a` at sp+0 and `b` at sp+2 is
`pop hl; pop de; push hl; add hl,de; push hl`. This is the layout 8080, 8085 and
gbz80 get, where only the counter has a register.

Small related changes: a word in BC is zero-tested with `ld a,b; or c` when the
lowerer believes BC holds it (not on the Rabbit, whose value form reads HL);
`lib/80cc_rules.1` copies `push hl; pop de` as `ld de,hl` and drops the
`push af … pop hl; push de` frame-init pair.

## What went wrong on the way

Three bugs the existing tests caught, all from trusting "homed in BC" to mean
"in BC now" (several vregs take turns in a BC home), and from the Rabbit's value
form of a compare reading HL. They are fixed by testing the lowerer's belief and
excluding the Rabbit.

## The DE home on the 8080

The allocator picked DE for `a` in `fib`, but the lowerer rejected the pick: the
static proof that DE stays clean through the loop failed on three ops. One was
the `counter != 0` test `countdown` creates, so that change had been defeating
the home on such loops. The others were `t = b` (a frame word read into a stack
transient) and `b = a` (the DE home stored to a frame word, which went through HL
and lost DE). Each is now accepted when its lowering touches only A and HL, and
the store goes straight from DE through HL (`de-clean-ne0`,
`de-clean-slotpark`, `de-clean-homeslot`). With the home accepted, `tos-swap`
reads it as a register and the step is `pop hl; push de; add hl,de; ex de,hl`.

| 8080 `fib3.c` | ticks | per iteration |
|---|---|---|
| frame words, address arithmetic | 49.0M | about 210 T |
| `tos-pair` (both words in the frame) | 22.8M | about 76 T |
| DE home + `tos-swap` | 21.0M | about 59 T |
| `x80cc` | | about 79 T |

All 30 benchmark suites are byte- and tick-identical with the three additions,
so they only act on loops of this shape. `tos-pair` still applies when no DE home
forms.

## To reopen

`dead-loop`: if removing delay loops proves too surprising, it is one switch to
change the default. `countdown` on byte indices: widen `countdown_loop` after the
narrowing passes, or run it later.
