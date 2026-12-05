# ADR 0127 — Large frame objects go last in sp mode

Status: **Accepted**. Gated: `--opt-disable=big-slots-last`.

## Context

An sp-mode slot is addressed relative to sp. gbz80 has `ld hl,sp+d` with d up
to 127; the Rabbits and kc160 have `ld hl,(sp+n)` and 8085 has `ldsi n`, with n
up to 255. Past that reach every access is `ld hl,N; add hl,sp`, 4 to 5 bytes
instead of 2.

`ir_assign_slots` gives address-taken and parameter slots their own slot first
(pass 0), then fits the other values around them. A local buffer is such a
slot, so it landed at the lowest offsets and pushed every scalar behind it.
CP/M `read()` has `unsigned char buffer[130]`: on gbz80 it made 110 slot
accesses use the long form. `read.c` was 205 bytes larger than `write.c`, which
has no buffer, although the two functions are about the same size.

An IX frame is the other way round. Offsets map to `ix - (frame_size - off)`,
so the low offsets are the far ones, and a buffer there already leaves the
scalars nearest IX.

## Decision

In sp mode on gbz80, Rabbit, kc160 and 8085, every slot wider than 16 bytes is
moved behind all the others. Only the numbering changes; each vreg keeps its
slot and its width. 8080, z80, z180 and ez80 pay the same for every offset, so
they are left alone. The first-fit order, and the hot slot at offset 0, are
untouched.

## Consequences

CP/M `read.c`: gbz80 1576 to 1408 B, kc160 1696 to 1245 B. `write.c` has no
big slot and does not change. The Rabbits and 8085 do not change for these two
files: their frames are under 255 bytes. The 8085 would gain for a buffer above
that. The corpus is another **-180 B** against master (-7235 B in total over the
858 cells), no cell fails.

## Tests

`long_ir/bigframe.c` — a 130-byte and a 300-byte local buffer beside word and
long scalars across calls, on every `long_ir` target.
