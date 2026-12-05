# ADR 0136 — The `ld bc,hl` stash after a wide store stays

Status: **Rejected**. Measured on 9 August 2026. Nothing shipped.

## Context

After a width-4 store or load the lowerer emits `ld bc,hl` to keep the DEHL
cache invariant "BC holds the low half". After the elisions already made for
long call arguments and for a dead destination that is then pushed, `emu.c` in
fp mode still had about **377** such sites, **250** of them in the lazy-spill
branch of `store_dehl_cached`. That is about 500 bytes, and it looked like the
biggest density lever left. The argument for removing them is that HL still
holds the low half, so the copy in BC is redundant.

## What was measured

A probe over every width-4 destination in `emu.c`:

| HL after the store | sites |
|---|---|
| survives to the last read in the block | 0 |
| clobbered before the last read | 1446 |
| no read in the block at all | 36 |

Of 1482 sites, none has HL surviving to its last read. HL is the scratch
register of this lowerer, so nearly anything between the store and the read
clobbers it. The stash exists because HL does not survive. Wiring up the 36
no-read sites was worth 2 bytes (`clisp`) and 0 (`emu.c`).

## Why it is also a hazard

The lazy-spill branch fires under `ss_store_dead_here()`, where the slot store
was skipped. The value then lives only in registers. A mistake there reads a
stale slot: a miscompile, not a lost reload. When `cur_store_dehl_bc_dead`
fires, the code falls through to a real `store_dehl`, and that is what keeps it
safe today.

## What did pay

In the same session, the call-argument cases (`clisp` −435 B, fp) and unifying
the lazy-spill publish of `store_dehl_cached` with `cache_dehl_no_spill`
(`clisp` −125 B). Both are committed.

## To reopen

The census above would have to change: HL would have to survive to the read.
ADR 0137 records the guard that tried to skip the copy by trusting the cache.
