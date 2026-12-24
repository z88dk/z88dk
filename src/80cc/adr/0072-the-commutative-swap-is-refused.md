# ADR 0072 — The commutative swap in addition is refused

Status: **Superseded 24/12/2026**: built as `long-add-swap`. The regressions below were not
inherent. The direct add never told the lazy spill that its other operand was read from
registers (`ss_note_cache_read`), so that read counted as a slot read and kept the store.
With the note in place `binary-trees` is byte-identical and `md5` still gains 6 to 9 %.
The Rabbits and kc160 are excluded: they load a word straight from `(sp+d)`, and the
pair form is cheaper there. The original record follows.

## The idea

`gen_bitop` has a commutative swap and addition is equally commutative. Swapping
so the DEHL-resident operand stays put and the other is read from its slot
*looks* free — and `md5` gained **6 % of its cycles**.

## Why it is refused

Reading a slot in **pass 1** of the lazy spill makes that slot's store **live in
pass 2**, resurrecting a store the previous op had elided.

Where the memory operand really is in memory (`md5`'s `x[]`) that costs nothing.
Where it is a fresh value that would never otherwise reach memory —
`binary-trees`' `ItemCheck`, whose operand is a call result — it adds a store
**and** a reload:

| | effect |
|---|---|
| `md5` | −6 % ticks |
| `binary-trees` | **+0.39 % ticks and +28 bytes** |
| `emu.c` | **+75 bytes** |

## What it would take

Gating it needs a **cost model over the two-pass spill decision**. The relevant
question is whether reading the operand here resurrects a store that the other
pass elided. Nothing in the allocator can answer that today.

Recorded so the next person who notices the missing swap in addition does not
have to rediscover the two-pass interaction.
