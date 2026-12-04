# ADR 0142 — `IR_LEA` is not added to `cse_eligible`

Status: **Rejected**; the alternative below is **Accepted** and shipped.
13 August 2026.

## Context

Frame-array accesses do not share an address because every `&local` is a fresh
vreg: `cse_eligible` (`ir_opt.c`) does not list `IR_LEA`. Six distinct LEA vregs
named the same slot in one `record` loop body. That blocked two passes:

- `addr_desc_same_group` compared `gbase` by vreg id, so three accesses to
  `loc[k]` never grouped and each rebuilt `base + k*2`;
- IVSR saw a base defined inside the loop, so no walking pointer formed.

## Refused: `case IR_LEA: return 1;`

The codegen gain was real: `localbench` sp `record` 253 to 210, fp `scratch`
143 to 135, fp `escaped` 161 to 150. But it broke **30 of 501 `long_ir` tests in
both sp and fp**: `long_ir.c:1965` (struct copy, local to local), `long_ir.c:1264`
(a value return in a `for`), `irgaps.c:113` (a folded double aggregate store),
all four struct-by-value tests in `structval.c` (28, 38, 50, 61) and
`longlong.c:150` and `:208` (long long local arrays).

The cause is the LEA rematerialisation machinery. `remat_def` marks LEA vregs
`NO_SLOT` and rematerialises at each read, and store-base LEAs are already
excluded because the pointer-store read-modify-write holds the base in a
register across the value's `pop hl`, which does not compose with just-in-time
remat (`ir_lower.c` near 4610). One shared LEA vreg with many uses collides with
that model.

## Accepted instead

`addr_desc_same_group` matches two rematerialised LEAs by the `(slot,
displacement)` they name, recorded as `gslot` / `gofs` in `MemDesc` at
`addr_desc_build` time. The LEA vregs stay separate, and only the address vreg
(an ordinary spillable ADD result) is shared, so remat's one-vreg-per-use model
is untouched. `localbench` sp 378.3 M to 348.2 M ticks and −43 B; fp 341.0 M to
324.7 M ticks and −30 B. The corpus blast radius is `localbench` alone, and real
files are byte-identical. A LEA is `&slot + imm`, constant for the function, so
matching by `(slot, imm)` is sound even if a LEA vreg had several defs.

## To reopen

Only by making remat and a shared multi-use LEA vreg compose, which means the
store-base exclusion has to be solved first.
