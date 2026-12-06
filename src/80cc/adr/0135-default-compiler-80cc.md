# ADR 0135 — Make 80cc the default compiler

Status: **Proposed**. The change is on branch `80cc-default` (commit
`d48895d759`, "zcc: default `-compiler` is now `80cc`") and is **not in this
tree**: `src/zcc/zcc.c` here still starts with `compiler_type = CC_SCCZ80`.
The evidence below is from `HANDOVER_2026-11-19_default-switch.md` and is
incomplete in the ways it lists.

## Context

`zcc` defaulted to sccz80. 80cc now compiles the library's C code, the
examples and the test suites. As long as sccz80 is the default, the library, every
example and every downstream user's code is built by the compiler that is not
being developed.

## Decision

1. **`zcc`'s default `-compiler` is `80cc`.** `-compiler=sccz80` selects the
   old compiler and is the opt-out.
2. **The library is built by 80cc.** `libsrc/Make.config` calls plain `zcc`,
   so the library's C code follows the default.
3. **`examples/` and `test/feature` build with 80cc only.**
   `test/feature` builds a hello-world for about 200 targets.
4. **`test/Makefile`'s `suites` target runs three passes:** sccz80, 80cc in sp
   mode, and 80cc with `FP=1` (frame pointer). `testsuite/Makefile` is pinned
   to sccz80.
5. **Library routines that C code calls must preserve IX.** 80cc may hold its
   frame pointer in IX (ADR 0011, ADR 0012), so an assembly routine that
   clobbers IX breaks a caller that sccz80 would have compiled differently.
   The branch carries the fixes (gray graphics, `w_putsprite3`,
   `memopi` / `memopd`, `r_IntersectRect16`, with `test/suites/ixsave`) and an
   audit, `libsrc/classic/IX_SAVE_TODO.md`. The known remaining clobberer is
   the math48 six-byte double (`cm48_sccz80p_dcallee*`, `mm48_*`), left as low
   priority now that math32 is the default.

## Evidence, and its limits

**Library compile only.** The 5,229 C compile commands of `make -n -B -k all`
in `libsrc` were rerun with `-compiler=80cc`, output to a scratch directory:
**5,179 of 5,179 compile** (50 lines from a nested code-generator step were not
library compiles). Before that, two files failed: one was an 80cc `ir_lower`
error, fixed in 80cc, and one was a source that read an unassigned variable.

**Examples built, not run.** The tracked examples were built in a scratch copy
in sp and fp mode. One real source bug surfaced (`examples/osca/wc.c` read
`gotcha` unassigned, which sccz80 compiled to garbage), and one 80cc bug
(`_Float16` arithmetic with a `double` literal, since fixed with a regression
test).

**Not done:**
- No 80cc-built library was linked, and no suite was run against one.
  Successful compilation says nothing about generated-code correctness; CI is
  the first real test.
- Library size and compile time against sccz80 were not measured. The bench
  rule is ticks, size and compile time.

## Consequences

Every library and example bug that is really an 80cc bug now shows up in the
default build. Users who depend on sccz80's behaviour have to pass `-compiler=sccz80`. The
`wc.c` case above is the kind of difference to expect: sccz80 compiled a read
of an unassigned variable, and 80cc rejects it.

Docs, the wiki and the release notes have to say the default changed.

## To decide before it moves to Accepted

- Link a real 80cc-built library into a scratch location and run the three
  suite passes against it.
- Measure library size and compile time.
- Whether `test/feature` keeps an sccz80 pass.
- Whether the examples pinned to sccz80 (`demo_bifrost2`, `demo_nirvanap`)
  stay pinned.
- The s1mp3 `rs232_isr.c` fix was made without hardware knowledge, and needs a
  look from someone who has it.
