# ADR 0155 — `__z88dk_fastcall(1)`: two arguments in DE and HL

Status: **Accepted**. Applying it automatically to two-parameter static
functions was opt-in (`IR_AUTO_FASTCALL1=1`) while it lost on some benchmarks.
It is **on by default** since ADR 0157 removed the last loss (`maskbench`): no
slower bench cell on any of the 14 configurations; `--opt-disable=auto-fastcall1`
turns it off. `IR_AUTO_FASTCALL1` in the tables below is that former opt-in. Covered by `test/suites/long_ir/fastcall1.c`. Item 5 of
`REGALLOC_GAPS_PLAN.md`, second step after ADR 0154.

## Context

ADR 0154 gave one-argument static functions `__z88dk_fastcall`. The next step was
two arguments. `__sdcccall(1)` already passes a second argument in DE, but in 80cc
it is z80-family only, its callee marks both register arguments volatile and
stores them to slots, and it returns a word in DE. So a new convention, named as a
variant of the existing one: `__z88dk_fastcall(1)`.

## Decision

`__z88dk_fastcall(1)`: the last parameter in HL, as `__z88dk_fastcall`, and the
one before it in DE; the result in HL as usual; nothing on the stack. Exactly two
parameters of one or two bytes (char, int, pointer), not variadic, no struct
return; with one parameter it is plain `__z88dk_fastcall`. Every CPU of the family
has HL and DE, so it works on the 8080, 8085, gbz80 and KR580VM1 as well as the
Z80 line. 80cc only: sccz80 does not parse the `(1)`.

- **Caller** (`gen_call`): two words with nothing pushed around the call are
  loaded as a binop's operands (`load_binop_operands`, cache-aware); otherwise
  the first goes through the stack (`push hl` … `pop de`).
- **Callee** (`emit_prologue`): HL is stashed in BC across the frame
  allocation, which never touches BC or DE. Each argument is then placed from DE
  by the single-argument code (`place_reg_arg_from_de`): the one whose home is DE
  (or E/D) last, the other saved on the stack meanwhile (`cur_sp_adjust` steps
  over it).
- `ir_is_reg_arg` names the parameters that arrive in a register; every place
  that excluded the fastcall argument from the caller's stack layout uses it.

### A DE-liveness bug the first version hit

The text-level DE sweep (`[de-call]`, ADR 0084) is told at each call whether the
call reads DE. A fastcall call was recorded as DE-dead unless its argument was a
long, so the sweep deleted the `ex de,hl` that loads the first argument
(`fixedbench`, `strbench` on 8085 and gbz80). A `(1)` call now records DE as read.

## Consequences

Automatic use on two-parameter statics, off → on (`IR_AUTO_FASTCALL1`):

| CPU   | faster / slower | geomean ticks | bytes |
|-------|-----------------|---------------|-------|
| z80   | 4 / 15          | 1.006         | +241  |
| 8080  | 3 / 16          | 1.006         | +389  |
| 8085  | 2 / 17          | 1.008         | +338  |
| gbz80 | 5 / 14          | 1.015         | +417  |
| vm1   | 2 / 17          | 1.007         | +467  |

A stacked parameter costs the callee nothing at entry: the body reads it in place
from the caller's slot. A register argument without a register home must be
stored at entry, and the two-argument placement adds a stash and a save. The
caller saves two pushes and two pops (about 42 T); the callee usually pays more.
One argument (ADR 0154) wins because a single HL argument lands cheaply. Making
two pay needs the allocator to treat the arrival registers as the preferred
homes, which is a larger change. A first version that kept the DE argument out of
register homes altogether was much worse (`charbench` 2-3x: its walking pointer
lost its register).

The explicit attribute is still worth having where the callee has no prologue: an
assembly-language routine taking two words gets them in DE and HL, and every C
caller saves its pushes and pops.

### Bugs the stress run found

With `IR_AUTO_FASTCALL1=1` every two-parameter static in `long_ir` takes the
convention, which is the stress test for the entry placement. It found two bugs,
both reachable without `(1)`:

1. **`try_tos_rmw_reg` staged its operand through DE inside a DE word home**
   (`byterange_fp`). In fp mode an in-place `a -= m` on the top-of-stack slot
   loaded `m` into DE, destroying a DE-resident `q`, while the region proof had
   counted on the byte-wise `(ix+d)` fold (`binop_ixd_fold_de_clean_ok`). The
   path now subtracts from BC directly when the operand is there (`sbc hl,bc`,
   also cheaper; `tos-rmw-bc`) and otherwise declines while a DE word home is
   resident.
2. **A register-homed fastcall argument with no slot** (`ssevid_ez80_fp`). ADR
   0154 gave one a slot only when the function made calls, but the lowerer treats
   a word BC/DE home as reloadable even in a call-free function: it reuses the
   pair and reloads from the slot. A pushed parameter always has the caller's
   slot; a register argument now keeps one whenever its home is BC/DE (an index
   home is never reloaded and needs none). This also applies to one-argument
   `auto-fastcall`; its numbers in ADR 0154 are restated below.

After the fixes the stress run and the normal run show only the known
`l_80cc_load32/store32` failures.

### The slot, only where it is read

A slot for every BC/DE-homed argument cost one-argument `auto-fastcall` most of
its size gain, and in fp mode worse: a fastcall function was never frameless and
never took the sp rendering (`sp-flip`), so a small function that needed no frame
with a pushed parameter gained an IX frame and an unread store (`divbench`
+61 B, +9 % ticks in fp mode). Three changes:

- `[dead-slot-drop]` takes a register argument in a register home whose slot the
  render only wrote (the entry store) and never read (`regarg_slot_unread`,
  `fastcall-slot-drop`); the drop's own check restores the slot if the re-render
  reaches it.
- `frameless_ok` and `frame_has_saved_fp` refuse a fastcall function only when its
  argument has a slot (`fastcall_arg_slotted`, `fastcall-frameless`).
- The sp-flip may take a fastcall function (`sp-flip-fastcall`); `__sdcccall(1)`
  stays excluded.

### One-argument auto-fastcall (ADR 0154), final

All fourteen bench configurations, `auto-fastcall` off → on; no bench fails on any:

| CPU          | faster / slower | geomean ticks | bytes |
|--------------|-----------------|---------------|-------|
| z80          | 16 / 2          | 0.983         | −228  |
| z80 fp mode  | 19 / 0          | 0.981         | −246  |
| z80n         | 16 / 2          | 0.982         | −238  |
| z180         | 17 / 2          | 0.984         | −257  |
| ez80         | 19 / 0          | 0.981         | −181  |
| r800         | 17 / 1          | 0.985         | −242  |
| r2ka         | 19 / 0          | 0.993         | −100  |
| r4k          | 18 / 1          | 0.994         | −74   |
| r6k          | 18 / 1          | 0.994         | −74   |
| kc160        | 14 / 0          | 0.997         | −45   |
| 8080         | 17 / 2          | 0.990         | −236  |
| 8085         | 14 / 4          | 0.993         | −139  |
| gbz80        | 17 / 2          | 0.990         | −189  |
| vm1          | 17 / 1          | 0.987         | −248  |

### Fast entry: no stash, no save (`fastcall1-fast`)

When each register argument is either spilled or in a slotless word home in DE,
BC or an index register, the entry pushes the spilled ones at the top of the
frame (B, the HL one, first: its slot sits above A's), where the push is both the
store and part of the frame allocation, and moves the others into their homes
with one instruction before the allocation, which touches neither BC, DE nor
the index registers (`fc1_decide`, `fc1_move_from`). `add2` became `push hl; ld
b,d; ld c,e`. Other shapes keep the general placement above. The decision is
re-made after each re-render, because a slot dropped as unread can make the
next one eligible.

Automatic two-parameter use (`IR_AUTO_FASTCALL1`), off → on, with the fast entry:

| CPU          | faster / slower | geomean ticks | bytes |
|--------------|-----------------|---------------|-------|
| z80          | 11 / 8          | 1.002         | −125  |
| z80 fp mode  | 10 / 9          | 1.005         | −135  |
| z80n         | 11 / 8          | 1.003         | −111  |
| z180         | 12 / 7          | 1.002         | −142  |
| ez80         | 11 / 7          | 1.004         | +6    |
| r800         | 11 / 8          | 1.004         | −120  |
| r2ka         | 8 / 11          | 1.007         | +8    |
| r4k          | 6 / 13          | 1.006         | +17   |
| r6k          | 6 / 13          | 1.006         | +17   |
| kc160        | 5 / 14          | 1.007         | +131  |
| 8080         | 8 / 11          | 1.003         | −7    |
| 8085         | 6 / 13          | 1.003         | +45   |
| gbz80        | 9 / 10          | 1.004         | −44   |
| vm1          | 7 / 12          | 1.002         | +52   |

Close to neutral (was +200 to +470 B, up to 1.5 % slower), still not a win, so it
stays opt-in. The largest losses are `intbench` (+11 to +19 %) and `m4gcd` in fp
mode: in `crc16_ccitt` the walking pointer `data` ends up spilled. `ir_lower_func`
renders alternatives of a function and keeps the smallest, and with the cheaper
entry the spilled-pointer version is the smaller one. That is a size-versus-speed
choice in the picker, not the entry.

### Arguments that stay where they arrive, and the render picker

Two more changes:

- **The arrival registers as homes** (`fastcall1-keep`, `fastcall1-noslot`). A
  push leaves its register unchanged, so after the fast entry the lowerer believes
  DE (and HL, when the frame allocation spares it) still hold the pushed
  arguments. Where the body never touches a pushed argument's slot, the slot and
  the push go: `[dead-slot-drop]` takes such an argument, and when the whole frame
  is dead the dead-frame path marks the slots unused and re-decides the entry
  before clearing the frame. The value then simply stays in the register it
  arrived in. The usual checks restore the slot if a re-render reaches it.
  `fixedbench`'s `qmul(a, b)` became `ex de,hl; call l_mulu_32_16x16; ld l,h;
  ld h,e; ret`.
- **The DE re-arbitration's speed guard** (`rearb-ticks-guard`). `de-rearb` took
  a DE-vetoed render whenever it was 3 % smaller, however much slower; it already
  took a much faster render for a few more bytes, but not the converse. Now,
  unless `--opt-code-size` is on, it refuses a smaller render whose static tick
  estimate (`slot0_ticks`) is more than 4 % higher. In `intbench`'s `crc16_ccitt`
  the vetoed render spilled the walking pointer: 10 % smaller, 19 % slower. On
  default settings the guard changes 4 of about 260 bench cells, mixed: r800
  `m4kadane` −5.4 % ticks, `vecbench` −0.4 %, `ptrbench` +0.5 % and +72 B, kc160
  `m4josephus` +2.0 %.

Automatic two-parameter use (`IR_AUTO_FASTCALL1`), off → on, with both:

| CPU          | faster / slower | geomean ticks | bytes |
|--------------|-----------------|---------------|-------|
| z80          | 15 / 4          | 0.993         | −197  |
| z80 fp mode  | 13 / 6          | 0.997         | −209  |
| z80n         | 15 / 4          | 0.993         | −183  |
| z180         | 16 / 3          | 0.993         | −229  |
| ez80         | 13 / 5          | 0.998         | −64   |
| r800         | 14 / 5          | 0.997         | −175  |
| r2ka         | 9 / 9           | 1.003         | −20   |
| r4k          | 7 / 11          | 1.002         | −16   |
| r6k          | 7 / 10          | 1.002         | −16   |
| kc160        | 8 / 11          | 1.003         | +73   |
| 8080         | 11 / 8          | 0.997         | −68   |
| 8085         | 7 / 12          | 1.002         | +24   |
| gbz80        | 11 / 8          | 0.999         | −79   |
| vm1          | 10 / 9          | 0.998         | +10   |

A win on ten of fourteen. Still opt-in: the Rabbits, kc160 and 8085 lose
slightly, and a few cells lose much (`intbench` r800 +15.9 %, `m4gcd` fp +12.3 %,
`shiftbench` z80n +6.2 %), which is where to look next.

### The large regressions

Each of the three had a different cause, and only one was in the convention:

- **`intbench` r800: the tick model.** The R800 table in
  `src/common/ticks_model.c` read the newline that `fgets` leaves on a line as
  an empty operand, missed every signature, and fell back to Z80 T-states
  (`push` 11 instead of 4, `inc hl` 6 instead of 1). The compiler always passes
  such lines, so every estimate-driven choice on the R800 (the picker, the
  sp-flip, slot-0) was skewed: the spilled-pointer render of `crc16_ccitt`
  scored as fast as the register one. Fixed; the ticks_model test now scores
  every measured line with a trailing newline as well (91 R800 lines failed
  that before). On default settings this changes 3 R800 cells, the ones the
  speed guard above had moved: `m4kadane` back to its earlier time (its guard
  gain came from the wrong model), `ptrbench` −0.5 %, net −97 B.
- **`shiftbench` z80n: the caller** (`fastcall1-push`). With both arguments
  computed, the first is live while the second is built and lost its register
  to a new frame slot (frame −5 → −8, a store and a reload). Now it is pushed
  at its producer, like a stacked argument, and `gen_call` loads HL and pops
  it into DE: one push and one pop, no frame growth. +6.2 % → +0.75 %.
- **`m4gcd` fp mode: dropping IX** (`apf-ticks`). A fastcall function whose
  frame is only its pushed arguments drops the IX frame (`autopush_frameless`),
  which is smaller but leaves every access sp-relative; `gcd_sub` loops on both
  arguments. Now, unless `--opt-code-size`, the IX-framed render is made too and
  kept when the estimate says it is clearly faster (the sp-flip's rule turned
  round). +12.3 % → −5.8 %, and smaller.

And one in the entry (`fastcall1-slotted`, `callbench` r4k): an argument with a
register home that also keeps a slot sent the entry to the general placement
(stash, store, reload). It now takes the fast entry: the push writes the slot,
one move fills the home. The first version of this exposed a hazard: in
`compose` both arguments are BC tenants that reload from their slots; moving
both into BC left BC holding the first while the beliefs named the second.
When both share a home, the entry now pushes both and moves neither
(`fc1_shared_home`); `fastcall1.c` reads the second argument first to catch it.

Automatic two-parameter use (`IR_AUTO_FASTCALL1`), off → on, after all of it:

| CPU          | faster / slower | geomean ticks | bytes |
|--------------|-----------------|---------------|-------|
| z80          | 16 / 3          | 0.989         | −328  |
| z80 fp mode  | 15 / 4          | 0.990         | −288  |
| z80n         | 15 / 4          | 0.989         | −315  |
| z180         | 17 / 2          | 0.989         | −363  |
| ez80         | 15 / 3          | 0.994         | −205  |
| r800         | 16 / 3          | 0.988         | −332  |
| r2ka         | 10 / 9          | 0.999         | −77   |
| r4k          | 9 / 10          | 0.998         | −78   |
| r6k          | 9 / 9           | 0.998         | −78   |
| kc160        | 10 / 9          | 0.999         | −20   |
| 8080         | 12 / 7          | 0.994         | −225  |
| 8085         | 9 / 10          | 0.999         | −48   |
| gbz80        | 13 / 6          | 0.997         | −194  |
| vm1          | 11 / 8          | 0.995         | −148  |

Faster and smaller on all fourteen. Largest gains: `strbench` −10 to −14 % on
the Z80 line, `fixedbench` r800 −12 %. Largest losses left: `intbench` r2ka
+4.9 % and kc160 +4.0 %, `queenbench` 8085 +4.6 %, `lshiftbench` on the
Rabbits about +2 %.

### The last four losses

- **`intbench` kc160 and r2ka: the guard's margin.** The DE re-arbitration took
  a render 4 % smaller and estimated 3 % slower, inside the 4 % allowance; it
  ran 4-5 % slower, because the static sum counts all eight `if` arms of the CRC
  loop at full weight and so understates a difference in the loop's spine. The
  guard now refuses a render more than 1 % slower by estimate. On default
  settings that moves two cells, both faster (kc160 `structbench` −1.6 %, r800
  `vecbench` −0.4 %).
- **`queenbench` 8085: the epilogue** (`pop-teardown-6`). A 6-byte frame was
  reclaimed with `ex de,hl; ld hl,6; add hl,sp; ld sp,hl; ex de,hl`, 7 bytes and
  34 cycles where three `pop af` take 3 and 30; and because the text-level DE
  sweep reads `ex de,hl` as a use of DE, the loop above it kept a
  `push de`/`pop de` around an 8085 `ld de,sp+N` load. Frames of 5 and 6 bytes
  now take pops where the tick model says they are no slower
  (`pop_teardown_pays`): the Z80, Z80N, 8080, 8085 and VM1, not the Z180, eZ80
  or R800, where they cost a cycle or two. Without `fastcall(1)`: 8085 faster
  on all 38 benches (geomean 0.997), Z80 and Z80N on all 38, about −180 to
  −240 B on each of those; one 8080 cell (`divbench`) +0.4 % from a different
  allocation pick. Covered by `popteardown.c`.
- **`lshiftbench` Rabbits: the caller again.** `crc16_update(crc, buffer[i])`:
  a plain variable first, a computed byte second; the byte was built first and
  spilled to a new frame byte across the load of `crc`. `fastcall1-push` now
  fires whenever the second argument needs computing.

Automatic two-parameter use (`IR_AUTO_FASTCALL1`), off → on, on top of the above:

| CPU          | faster / slower | geomean ticks | bytes |
|--------------|-----------------|---------------|-------|
| z80          | 16 / 3          | 0.990         | −309  |
| z80 fp mode  | 16 / 3          | 0.990         | −290  |
| z80n         | 15 / 4          | 0.990         | −296  |
| z180         | 17 / 2          | 0.988         | −360  |
| ez80         | 16 / 2          | 0.994         | −205  |
| r800         | 16 / 3          | 0.987         | −339  |
| r2ka         | 10 / 8          | 0.997         | −81   |
| r4k          | 10 / 9          | 0.997         | −92   |
| r6k          | 10 / 8          | 0.997         | −92   |
| kc160        | 12 / 7          | 0.997         | −15   |
| 8080         | 12 / 6          | 0.994         | −243  |
| 8085         | 10 / 9          | 0.999         | −52   |
| gbz80        | 13 / 6          | 0.997         | −204  |
| vm1          | 11 / 7          | 0.994         | −164  |

No cell is now more than 2.5 % slower (`m4kadane` 8085 +2.5 %, `queenbench`
Rabbits and `hashbench` 8085 about +1.8 %).

### Every remaining loss, explained

- **`m4kadane` 8085: `ex de,hl` is a swap** (`ex-swap-dead`). With both
  arguments in its frame, `kadane`'s 10-byte frame is torn down with
  `ex de,hl; ld hl,10; add hl,sp; ld sp,hl; ex de,hl`. The text-level DE
  liveness walks read that first `ex de,hl` as a use of DE, so a
  `push de`/`pop de` park stayed in front of it and DE looked live back up into
  the loop, where the loop head lost its LDSI form (`ld de,sp+4; ex de,hl`, 14
  cycles) for `ld hl,4; add hl,sp` (20). An `ex de,hl` whose next line replaces
  HL now counts as a write of DE in all four walks. +2.5 % → 0. On default code
  it is faster in 137 cells and slower in one, −732 B (`histbench` z80n −3.0 %,
  `matrixbench` gbz80 −4.5 %, `sortbench` 8085 −2.5 %). The one slower cell,
  `divbench` r800 +0.4 %, is the slot-order picker choosing differently in
  `_sdiv`; that pick runs on the static tick estimate. The multiply fold's own
  look-ahead (`de_halves_dead_after`) needed the same rule, or an earlier
  rewrite that the rule allows hid the DE write it relied on.
- **`queenbench`, `callbench`, `maskbench`: the caller's shuffle**
  (`fastcall1-swap`). With BC saved around the call, the general placement put
  the first argument into HL, pushed it, loaded the second, and popped DE. When
  the second is in BC or a constant, loading it leaves DE alone, so the first
  now goes into HL and `ex de,hl` moves it. `callbench` is no longer slower on
  any CPU, and `queenbench` is clear on the Rabbits.
- **What is left: both arguments end up in memory anyway.** When the callee
  keeps both arguments in frame slots, `fastcall(1)` moves the two pushes from
  the caller into the callee, and the callee also frees their four bytes. The
  caller saves one push and one pop at best, and nothing when it has to stage
  the first argument through the stack. That is `queenbench` 8085 (+0.6 %),
  `hashbench` 8085 (+1.0 %; the caller's own LDSI loads need DE, so the first
  argument still goes by push/pop), `m4gcd` on the Rabbits and `bitfieldbench`
  8085. The choice of convention is made at the declaration, before the body
  is compiled, so it cannot see this.
- **`shiftbench` Rabbits and z80n: arrivals not used.** `bvshift` pushes both
  arguments at entry and reads both back from their slots straight away,
  although each was still in its register. This is the allocator not
  preferring the arrival registers as homes.
- **`maskbench`: a slot across a constant.** `idx = look(key, 0x7ff)`: `key`
  is computed, then the constant is loaded, then the call. The allocator keeps
  a value in HL only when its very next op reads it, so `key` gets a frame
  slot. Seeing past the constant needs the allocator and the lowerer to agree
  on which constants are rematerialised, and the lowerer decides that only
  after allocation; tried and backed out.
- **`intbench` r6k (+1.1 %): a different allocation.** In `crc16_ccitt` the
  data pointer lost BC to a slot once the arguments arrived in registers.

Automatic two-parameter use, off → on, with the two changes above:

| CPU          | faster / slower | geomean ticks | bytes |
|--------------|-----------------|---------------|-------|
| z80          | 17 / 1          | 0.990         | −332  |
| z80 fp mode  | 17 / 1          | 0.989         | −311  |
| z80n         | 16 / 2          | 0.990         | −319  |
| z180         | 17 / 1          | 0.988         | −383  |
| ez80         | 17 / 2          | 0.993         | −213  |
| r800         | 17 / 1          | 0.986         | −362  |
| r2ka         | 13 / 6          | 0.996         | −99   |
| r4k          | 12 / 6          | 0.996         | −111  |
| r6k          | 13 / 6          | 0.996         | −111  |
| kc160        | 14 / 5          | 0.997         | −36   |
| 8080         | 13 / 3          | 0.993         | −272  |
| 8085         | 11 / 7          | 0.998         | −87   |
| gbz80        | 15 / 3          | 0.996         | −221  |
| vm1          | 12 / 5          | 0.994         | −182  |

No cell is more than 1.2 % slower. Covered by `fc1swap.c`, whose asm checks
fail with either change disabled.

### Backing the promotion out (`fastcall1-backout`)

Most of what was left is the callee keeping both arguments in its frame,
whatever their arrival. That can be seen once the body is rendered, and it is
not too late then: `auto_fastcall` requires that nothing used the function
before its definition, so every call is compiled after the body. And the
lowerer takes the whole argument layout from `f->flags` (`param_caller_off`,
`ir_fastcall_arg_vreg`, the prologue), so the same IR renders under either
convention.

So an automatically promoted function (`SYMBOL.auto_fc1`; an explicit
`__z88dk_fastcall(1)` is never touched) is rendered twice, with and without
`FASTCALL|FASTCALL1`, and the stack form is kept when:

- the register form's tick estimate is above the stack form's by more than
  what each call saves at worst: the second push and the caller's cleanup of
  four bytes (`add sp,4` on the Rabbits and gbz80, two `pop bc` elsewhere),
  less the `pop de` that stages the first argument and, for a byte second
  parameter, the `ld h,0` the register form needs. On the Rabbits that is 3
  cycles, not a push and a pop (`lshiftbench` r2ka `crc16_update`: +0.18 %
  until the allowance said so); or
- the register form's entry pushes both arguments, unless it is clearly faster
  than that. The estimate counts every exit path in full, so it undercounts a
  shared `add hl,sp` teardown against the stack form's `pop af` at each `ret`
  (`hashbench` `key_eq`: estimate +6 cycles, measured +1 %).

Under `--opt-code-size` the comparison is in bytes, with two bytes per call
site. Keeping the stack form clears the flags on the symbol, so later callers
push. A function that calls itself is not considered (its own calls were built
for the register form), nor one compiled with `-debug` (its parameter records
use the declared layout). A backed-out function's asm says so in a comment.
Covered by `fc1backout.c`.

Automatic two-parameter use, off → on, with the back-out:

| CPU          | faster / slower | geomean ticks | bytes |
|--------------|-----------------|---------------|-------|
| z80          | 14 / 1          | 0.991         | −318  |
| z80 fp mode  | 14 / 1          | 0.989         | −307  |
| z80n         | 13 / 1          | 0.990         | −307  |
| z180         | 12 / 1          | 0.989         | −319  |
| ez80         | 13 / 0          | 0.993         | −191  |
| r800         | 12 / 0          | 0.987         | −321  |
| r2ka         | 8 / 0           | 0.995         | −65   |
| r4k          | 7 / 1           | 0.996         | −74   |
| r6k          | 8 / 0           | 0.995         | −53   |
| kc160        | 10 / 0          | 0.997         | −35   |
| 8080         | 8 / 0           | 0.994         | −209  |
| 8085         | 6 / 0           | 0.998         | −42   |
| gbz80        | 10 / 0          | 0.996         | −177  |
| vm1          | 8 / 0           | 0.994         | −196  |

### `intbench` on the Rabbits

In `crc16_ccitt` the register form gives BC to the CRC value and keeps the
data pointer in a slot. Two things made it lose:

- **An `ex de,hl` pair around a dead HL** (`ex-pair-hl`). The byte shifted up
  for the xor was built in HL while HL still held the pointer just stored, so
  the lowerer bracketed it with `ex de,hl ... ex de,hl` before `ld hl,bc`. The
  first swap only kept a value that is overwritten straight after; a peephole
  drops it, 2 cycles a byte. It never fires in default code on the benches
  (identical on all 14 CPUs). r4k: +0.36 % → −0.42 %.
- **Loops of unknown length.** On the r6k a stack load is 10 cycles, not 9,
  so the register form is a cycle a byte slower even then, against about 35
  saved at entry. The estimate scores a loop with an unknown bound at 32
  trips, which favours the entry; the back-out now scores it at 256, as the
  8085 callee costs do, since what it weighs is a once-per-call saving against
  a per-trip cost. r6k backs out.

Weighting the two arms of a branch in the estimate was tried here as well. It
was not the cause (the eight `if` arms are the same in both forms), and on
default code it kept the IX frame in small branchy functions that are faster
without it (`predbench` z80fp +0.6 %, every z80fp bench 6 bytes larger,
through the test framework): the full count of every exit path had been
favouring the right answer there. Not kept.

Automatic two-parameter use, off → on, now:

| CPU          | faster / slower | geomean ticks | bytes |
|--------------|-----------------|---------------|-------|
| z80          | 14 / 1          | 0.991         | −318  |
| z80 fp mode  | 14 / 1          | 0.989         | −307  |
| z80n         | 13 / 1          | 0.990         | −307  |
| z180         | 12 / 1          | 0.989         | −319  |
| ez80         | 13 / 0          | 0.993         | −191  |
| r800         | 12 / 0          | 0.987         | −321  |
| r2ka         | 8 / 0           | 0.995         | −65   |
| r4k          | 8 / 0           | 0.995         | −75   |
| r6k          | 8 / 0           | 0.995         | −53   |
| kc160        | 10 / 0          | 0.997         | −35   |
| 8080         | 8 / 0           | 0.994         | −209  |
| 8085         | 6 / 0           | 0.998         | −42   |
| gbz80        | 10 / 0          | 0.996         | −177  |
| vm1          | 8 / 0           | 0.994         | −196  |

The only slower cells are `maskbench` z80fp and z180 (about +0.2 %) and z80
and z80n (+0.02 %): the caller's slot across a constant, which the callee
cannot see. Covered by `expairhl.c`.

### Next

Decide whether two-parameter use goes on by default. Later: a value kept in HL
across a rematerialised constant (`maskbench`), and the allocator preferring the
arrival registers as homes, which would let more functions keep the register
form.
