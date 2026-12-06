# ADR 0143 — Outlining bulky inline sequences is a size-for-speed trade, not a lever

Status: **Rejected** as a speed or quality lever. 26 May 2026.

## Context

Long (DEHL) loads and stores are bulky inline sequences. The idea was to move
them into helper calls, either new helpers or sccz80's `l_glong`, `l_glong2sp`
and `l_plong`.

## What was measured

Naive DEHL load and store outlining:

| Benchmark | size | speed |
|---|---|---|
| md5 | −19.2 % | **+15.3 % slower** |
| crcbench | −4.2 % | +20.8 % slower |
| `long_ir` | −7.8 % | +2.6 % slower |
| intbench | about 0 | about 0 |

Each outlined `call` costs about 27 T-states (call, `ret`, pipeline) on top of
the same byte-walk, so the change trades cycles for bytes. sccz80's helpers are
the same seven-instruction byte-walks with the same overhead, so adopting them
reaches parity at best. sccz80 is smaller and competitive because it emits fewer
long operations, not because its helpers are faster.

## What reduces the count

Fewer operations: whole-function register allocation, so long values survive
across operations without a reload; fusing multi-operation chains; IR-level CSE,
LICM and DCE; function inlining.

## Exception

Outlining is a legitimate size-only win (md5 −19.2 %) if an explicit
optimise-for-size mode is ever wanted. 80cc is speed-first, so it is off by
default. The `HCALL` / `ir_match` mechanism (for example `incmhl` to
`l_long_inc_mhl`) is the sanctioned form of helper-call replacement, but only
when the fused shape also cuts the operation count and beats the inline code in
ticks (`incmhl`: about 99 T against about 220 T), not for byte rearrangement
alone.

Under `--opt-code-size` there are two such outlined forms, both size-only:
`l_glong` for a four-byte load through HL (`size-glong`), and
`l_80cc_load32` / `l_80cc_store32` for a four-byte frame slot in the
sp-relative build (`size-slot-long`). The slot helpers take the offset in HL,
so a site is `ld hl,N; call` (6 bytes) against 11 inline. Over 719 library C
files that is 115,735 to 113,901 bytes in size mode (+3.8 % to +2.1 % against
sccz80), 51 files smaller and none larger; the C128 ellipse routine drops
965 to 780. With `-fframe-pointer` the slot is already `(ix+d)` and the form is
not used there. The default build is unchanged. On the 8085 the same helpers replace the LDSI + LHLX walk (11 bytes against 6): CP/M `fcntl` in size mode went from +8.3 % to +5.1 % over sccz80. The two-byte `l_gint<N>sp` helpers stay off there: tried, they saved about 1 % (944 against 955 bytes in `write.c`) for a real tick cost.

## To reopen

An opt-for-size mode, with the speed cost stated.
