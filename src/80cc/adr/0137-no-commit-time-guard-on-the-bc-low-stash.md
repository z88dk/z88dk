# ADR 0137 — No commit-time guard on the `ld bc,hl` stash

Status: **Rejected**. Investigated 22 and 23 July 2026, branch
`80cc-sym-cmp-fold`. The probe was reverted and nothing was committed.

## Context

Part of the HL-staging work. The scope document's lever L1 was a commit-time
`bc_has(v)` guard on the long-path `ld bc,hl` sites in `ir_lower_regcache.inc.c`,
which its findings sized at "md5 77×, the biggest single win".

## Why it is inert

That count came from a build before copt rules #GB1 to #GB7 existed. Those
rules (commit `856fc3957a`) already remove the consecutive `ld l,c; ld h,b;
ld bc,hl` no-ops. A precise cache-aware guard, `skip ld bc,hl when rs.dehl == v
&& rs.hl == v` (the correct reading of "BC already holds the low half"; `rs.bc`
is never set for a DEHL low half, the invariant lives in `rs.dehl`), fires
**twice** across the whole corpus, both in `long_ir`, and **0** on md5 z80 and
gbz80. A dead-store variant (BC never read before its next write) matches
**8 of 514** md5 sites, all edge cases of a straight-line window. The roughly
440 remaining `ld bc,hl` are legitimate: BC is read later through a dehl
cache hit or the `c`/`b` byte stores.

## Why it is unsafe

Both firings are the `fp_tos_slot` store path (`pop bc; pop bc; push de; push
hl; ld bc,hl`). The two `pop bc` physically clobber BC, leaving the old high
half, but do not invalidate the cache. So `rs.dehl == v` is transiently stale
there, and the unconditional `ld bc,hl` is what repairs it. A guard that trusts
the cache and skips it leaves BC as garbage, a later dehl load hit then
recovers HL as garbage, and the result is a miscompile. Fixing the
invalidation would make the guard safe and still inert.

## Lesson

The redundancy is a text-level one, and copt matches emitted text, so it cannot
be fooled by a stale belief. A codegen-side guard buys nothing and risks a
silent miscompile.

## To reopen

Only if a site appears that copt cannot see (a label in the window) and the
cache can be shown truthful at that commit point. ADR 0136 records the wider
census.
