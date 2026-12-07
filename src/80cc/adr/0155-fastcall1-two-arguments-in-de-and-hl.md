# ADR 0155 — `__z88dk_fastcall(1)`: two arguments in DE and HL

Status: **Accepted** for the explicit attribute. Applying it automatically to
two-parameter static functions is **opt-in** (`IR_AUTO_FASTCALL1=1`): measured a
net loss. Covered by `test/suites/long_ir/fastcall1.c`. Item 5 of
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

### Next

The incoming registers as homes: the allocator preferring DE (and BC by one
move) for a register argument, the lowerer keeping such a home rather than
treating it as reloadable (so no slot at all), and the render picker not trading a
walking pointer's register home for bytes.
