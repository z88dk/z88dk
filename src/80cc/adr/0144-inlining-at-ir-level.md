# ADR 0144 — Inline functions are spliced in at the IR level

Status: **Accepted**. Explicit `inline`, deferred emission of `static`
functions, the call-sized automatic case, the single-call `static` case, and
`__z88dk_fastcall` / `__z88dk_callee` functions are implemented and on by
default; see "as built" below. The hot-loop case is not built. The measurements
that settled the defaults are in the sections below, including the corrections
real code forced on the first cost model. Not measured: CPUs other than z80 and
8080, and the benchmark programs under `support/benchmarks` that need runtime
setup (`coremark`, `stdcbench`).

## Context

`inline` is accepted and ignored: `parse_function_specifiers` swallows
`KW_INLINE`, and `always_inline` / `noinline` appear only in the attribute-name
list. Every call is a real call, so a small accessor costs a push/call/ret and
a frame, and its arguments are opaque to the optimiser.

Two facts constrain the design.

- **The compiler is function-at-a-time.** `parse_decl_func` parses a body,
  runs `ir_generate_code` and frees it before the next function starts.
  `loctab` is reset per function (`locptr = STARTLOC`), so the `SYMBOL*`s a
  kept AST points at would be overwritten. `ast_clone` copies only
  side-effect-free expression trees. An AST-level inliner would need its own
  symbol table and a deep tree copy.
- **The IR can already be cloned.** `ir_clone_func` is a deep copy of the
  pre-backend IR; `IR_CLONE_TEST` lowers a clone and the output matched
  lowering the original over the corpus. Its header says it is "reusable for
  inlining". A call is an explicit `IR_CALL` whose `args[]` are vregs and
  whose `ret_vreg` receives the value, so the calling convention is separate
  from the callee's body.

## Decision

1. **Inline in the IR, after the callee is built and before it is optimised.**
   At the end of `ir_generate_code_impl`, an eligible function is cloned with
   `ir_clone_func` and the clone kept in a table keyed by its symbol. The
   original is lowered as today.
2. **A splice pass in the caller, `ir_inline_calls(Func*)`,** runs after the
   build and before `ir_validate`. For each direct `IR_CALL` whose target has a
   stored body it:
   - copies the callee's BBs and vregs into the caller, renumbering them;
   - turns each `PARAM` vreg into an ordinary vreg set from the matching
     argument, with a narrowing move where the caller passed a char widened to
     an int, and a local slot with an initial store where the parameter is
     address-taken;
   - turns each `IR_RET v` into a move to `ret_vreg` and a jump to a new
     continuation BB (a single-return callee becomes straight-line code);
   - drops the `IR_CALL`.
   The splice runs before `ir_opt`, so a constant argument folds through the
   body and a dead branch of the callee disappears.
3. **The convention does not matter to the body.** `smallc`, `__z88dk_callee`,
   `__z88dk_fastcall` and the stdc layouts differ only in how the arguments get
   into the callee. After the splice there is no callee frame, so none of
   them is a reason to refuse.
4. **A callee is not eligible if** it is variadic or recursive (directly or
   through a cycle among stored bodies); `__naked`, `__interrupt`, banked,
   shortcall or `__critical`; marked `noinline`; uses `va_start`; contains
   inline asm that addresses the frame; or is built with `-debug`, where the
   cdb and line records would name the wrong function. A struct return and a
   struct by-value parameter are left out of phase 1, because the hidden
   result pointer (ADR 0130) and `PARAM_IN_PLACE` both need their own
   rewriting.
5. **`--opt-disable=inline` turns the pass off,** so a miscompile can be
   bisected the way the other IR passes can.
6. **Emission, phase 1: unchanged.** Every function, inline or not, is still
   emitted. This is always correct and saves no bytes.
7. **Emission, phase 2: `static` functions are emitted last.** A `static` or
   `static inline` function is lowered at the end of the translation unit, and
   only if a call to it that was not inlined, or a use of its address,
   remains. The check runs to a fixpoint because a deferred body can contain
   the remaining call to another. This needs a "referenced" mark on the
   function symbol. It is the step that saves bytes.

## Functions not marked inline

C does not require the programmer to say `inline`, and the effect is the same
for any function that is cheap to inline. Three cases, in order of how safe
they are:

1. **A `static` function with one call site.** Inlining it removes the call,
   the prologue and epilogue, and the body, so it is smaller and faster with
   no tuning. It needs phase 2, because "one call site" is only known once the
   whole translation unit has been seen, and so the body must be held back
   until then.
2. **A function whose inlined body is no larger than the call it replaces.**
   Typically an accessor or a wrapper: `return p->field;`, `return a + b;`, a
   one-line forwarder. This is a size win for any linkage, because it costs
   nothing to inline and saves the call. The test is a comparison of the
   callee's IR cost against the cost of the call sequence for its argument
   widths, and it can use the same estimate the lowerer already makes.
   A non-`static` function is still emitted, since another file may call it.
3. **A larger function called from a hot loop.** This trades size for ticks and
   so belongs behind `--opt-code-speed`, not the default. Loop depth is already
   known to the allocator (`4^depth` weights, ADR 0028), so the information
   exists, but it is the case most likely to lose and needs measuring.

Limits that apply to all three:

- **Definition before use.** The pass sees a callee only if it was built
  earlier in the file. A caller that precedes the callee, or a call across
  files, is not inlined. That is the same limit as for explicit `inline`, and
  is accepted for now; lifting it means building the whole unit before
  lowering any function.
- **Explicit markers win.** `noinline` always blocks; `inline` and
  `always_inline` bypass the size test (but not the eligibility list).
  `--opt-code-size` lowers every threshold and disables case 3.
- **Each heuristic is a separate, gated step.** Cases 1 and 2 go in as
  independent switches, each measured on its own for bytes, ticks and compile
  time over the benchmark set and the library, on z80 and a second CPU, before
  it is made the default. A case that does not win is recorded as a Rejected
  ADR with its numbers, as the others here are.

## Consequences

- No AST work and no symbol-lifetime problem: the clone owns its vregs.
- `sym` pointers on cloned vregs refer to `loctab` slots that no longer exist.
  The clone must carry across what the allocator and lowerer read through them
  (volatile, kind, ctype-derived width) and null the pointer, or the splice
  reads freed or reused storage.
- A caller grows with each inlined body, and its frame may grow with the
  callee's locals. The size cap in decision 4's eligibility test is what bounds
  this, and has to be chosen by measurement.
- Phase 2 changes the order of output: static functions move to the end of the
  unit. Anything that relies on function order within a section needs checking,
  `-debug` records in particular.
- Nested inlining is a splice of a splice. The recursion check must cover it.

## Phase 1 as built

- `inline`, `__inline` and `__attribute__((always_inline))` set `INLINE_FN` on
  the function type; `noinline` sets `NOINLINE`. A leading `inline` at file
  scope is read in `main.c` and handed to the declaration with
  `attr_set_inline`.
- `inline_register` (`ir_build.c`) clones the built function just before
  `ir_lower_to_output` and stores it keyed by the symbol. The clone's vreg
  `sym` pointers are cleared, since they name `loctab` entries.
- `ir_inline_ok` and `ir_splice_call` are in `ir.c`, so `ir_selftest` still
  links without `ccdefs.h`. The size cap is 60 ops, 30 under
  `--opt-code-size`; it has not been tuned.
- The call site is in the direct-call case of `build_expr_hinted`.
  `inline_candidate` decides before anything is emitted, so a call that
  declines is built exactly as before. `build_inline_call` builds each argument,
  widens it as the call path does, and copies it to a private temp, so a body
  may assign to its parameter and a later argument cannot change an earlier one.
  Arguments are evaluated left to right whatever the calling convention.
- A body that is one reachable block ending in `RET` is merged into the current
  block with no jump. Anything else gets copied blocks and a continuation
  block.
- Left out of phase 1, and not inlined: parameters or returns that are not
  integer or pointer of at most four bytes (so no struct, float or `long long`),
  address-taken or volatile
  parameters, and any body with inline asm, an `__sfr` port taken by a vreg,
  `__critical` statements, a self-call or `setjmp`. Calls through a function
  pointer are never inlined.
- Every function is still emitted (decision 6) unless it is `static inline`;
  see phase 2.

## Phase 2 as built

- `declfunc` writes a `static inline` function (header, body, epilogue) to a
  scratch file (`defer_begin` / `defer_end` in `codegen.c`); `defer_flush`, at
  the end of the unit and before the literal queues are dumped, copies it into
  the output unless it is dropped. The section tracker is reset around the
  scratch text so it starts with its own `SECTION` line.
- A function is dropped when its body was kept for inlining (`inl_kept`) and
  its use count is zero. `findglb` counts every lookup of a global as a use;
  the definition's own lookup and each call that was inlined subtract one. An
  over-count therefore only keeps a function; a function used by a path that
  does not look the name up would be dropped and fail to link, which is loud.
- A deferred function that was not kept (too large, recursive, an unsupported
  shape) is emitted as before. A dropped function's string literals and
  constants stay in the pool.
- A use inside a function that is itself dropped still counts, so a chain of
  dropped functions can leave the last one emitted. There is no fixpoint yet.
- `static` and `extern` may be followed by `inline`; `main.c` reads the
  specifiers after the storage class too, because parsing the parameter list
  clears them.

## Automatic inlining as built

The call-sized case (case 2 above) is on by default. A function that is not
marked is inlined when `ir_inline_cost` of its body is at most 6, it passes the
same eligibility test as an explicit `inline`, and it is defined earlier in the
file. `--opt-disable=inline-auto` turns it off; `--opt-disable=inline` turns off
all inlining and deferral. Every `static` function is now buffered while it is
built (`defer_begin`/`defer_end`) and goes straight out if its body was not
kept, so the output of code that is not inlined is unchanged.

`ir_inline_cost` weights 32-bit operations 3, 32-bit shifts and rotates 6, a
call 3 plus its arguments, and everything else 1. An op count did not do: with
a cap of 6 ops `rotl32` on the 8080 grew by 4240 B, because six ops of 32-bit
shifts are a long run of instructions.

Measured over `test/suites/long_ir`, 2317 binaries across the CPUs and maths
modes, against the same build with the knob at 0 (the corpus is small functions
called from tests, which suits this, so the saving is an upper bound for
ordinary code):

| cap | bytes | smaller | larger | worst binary |
|----:|------:|--------:|-------:|-------------:|
|   4 | -51,351 (-0.42 %) |  959 | 109 | +91 B |
|   6 | -72,615 (-0.60 %) | 1129 | 174 | +326 B |
|   8 | -73,401 (-0.61 %) | 1201 | 284 | +431 B |
|  12 | -34,804 (-0.29 %) | 1232 | 415 | +1229 B; 3 failures, since fixed |

Six is the smallest cap that takes nearly all of the saving. The whole suite
passes at 4, 6 and 8.

Calls: over all 327 `long_ir` sources on the default CPU, calls to C functions
fall from 10,229 to 9,015 (-11.9 %) and emitted function bodies from 4,690 to
3,996 (-14.8 %). Calls to runtime helpers rise from 4,049 to 4,084, because a
body with a multiply or shift is copied to each call site.

Benchmarks: the 30 `test/suites/*bench` suites (m4bench has its own build and is
left out), each built with and without `inline-auto`, on z80 and on 8080. Three
suites change and none gets bigger or slower; every suite that built passes its
own check.

| suite | z80 size | z80 ticks | 8080 ticks |
|---|---:|---:|---:|
| `localbench` | -17 B | -10.2 % | -8.9 % |
| `shiftbench` | -48 B | -8.0 % | -3.5 % |
| `predbench` | -11 B | -2.2 % | -2.0 % |
| all 30 | -76 B (-0.05 %) | -2.64 % | -1.95 % |

Compile time over all the builds is unchanged within noise (17.3 s to 17.1 s on
z80, 16.8 s to 17.1 s on 8080). These suites are single-loop kernels with few
small helpers, so most do not change at all. Not measured: the larger programs
in `support/benchmarks`, and CPUs other than z80 and 8080. The library needs no
separate measurement: no header defines an `inline` function, and only
unmarked functions defined earlier in the same file are inlined.

The failures at 12 were `byterange` on gbz80 and 8085. They reproduced with no
inlining at all (`while (x >= m) x -= m;` after a call, with `x` a `CALL_SPLIT`
BC home), and a larger cap only reached them. See the fifth item below; with it
fixed `byterange` passes on all 13 variants at a cap of 12. The cap stays at 6
because that is where the saving is, not because of the failure.

Five things in the compiler had to change for this to pass the suite, none of
them in the inliner:

- `ir_opt_st2ld` treated a store as dead when a later store in the same block
  hit the same address, ignoring a conditional branch between them. `(x++, 0)
  && (x++, 1)` left `x` at 0.
- The `home-demote` recovery re-lowered once. Demoting one BC home can give BC
  to another value that is just as unrealisable, so it now retries up to four
  times, and the veto list lasts across the retries.
- A cloned `__sfr` port operand was shared with the function it came from, and
  was freed twice.
- The byte-wise unsigned loop compare read BC's two halves with no check that
  BC held the operand. A ranged (`CALL_SPLIT`) home owns BC only inside its
  span, and at a loop header the belief is cold, so on gbz80 and 8085 the loop
  compared stale data. It now reloads the operand from its slot first.
- `findglb` now counts uses, the base of the deferral test.

## Single-call and the use scan as built

A `static` function whose name occurs exactly twice in the preprocessed file, the
definition and one call, with nothing before the definition that looked the name
up, is inlined and dropped when its body costs at most 12 (`ir_inline_cost`; at
most 150 IR operations). The count comes from `use_prescan` (`sym.c`), a scan of
the whole text taken before parsing, as `txt_prescan` does for printf. It needs
`--c1mode` (which `zcc` uses); for a pipe there is no scan and a `static`
function is left as it was. `--opt-disable=inline-single` turns it off.

The limit matters. With none, over `test/suites/long_ir` the case saved 61,500 B
(-0.51 %), but over the 30 `test/suites/*bench` suites on z80 it made the programs
0.49 % bigger and 7.2 % slower, 11 of them slower by 2 to 44 %, and `divbench`
failed its own check. A big function folded into a hot loop costs the allocator
more than the call it saves. Limiting the cost, z80, single-call off against on:

| limit | size | ticks | suites changed | slower by more than 0.5 % |
|------:|-----:|------:|---------------:|--------------------------:|
| none | +0.49 % | +7.2 % | 28 | 11 |
| 48 | +0.06 % | +1.78 % | 19 | 11 |
| 24 | -0.05 % | -0.56 % | 8 | 2 (`strbench` +36.5 %) |
| 12 | -0.02 % | -0.33 % | 3 | none |

Twelve is the largest limit that slows nothing down. The gain there is small
because the benchmarks are mostly one large loop; the case earns more on code
made of small single-use helpers.

The same scan fixes a bug in the deferral above: a `static` function used only
from inline assembly (`__asm__("call _f")`) was dropped, because the parser
never sees that use. A `_name` in a string or an `#asm` line now counts as a use
of `name`, and a function with such a reference is not kept for inlining.

Getting the case to pass the suite found four existing bugs, fixed in their own
commit and none specific to inlining: a long loaded through a pointer and stored
to a global was never loaded (`wide-mem`); a constant stored through a stepping
pointer did not step it (`const-fold`); a demoted register home was put back by a
late placer on every retry; and on the 8085 a K-flag loop exit read a flag the
write-back had changed.

### The divbench miscompile (fixed)

The `divbench` loop, written out by hand with its four helper functions expanded
in place and no call to inline, failed its checksum on z80 at the default
settings, so it was not caused by inlining; the unlimited single-call case only
made a loop that size common. Each of the four pieces was right alone, and only
all four in one loop body failed. The IY reduction-chain picker (`lra`) took
`t = a + b; s = s + t` for a chain of fresh partials and homed both `t` and `s`
in IY. But `s` was live before the chain, so `t` overwrote it, and the code
`push hl; pop iy; add iy,iy` added `t` to itself. A chain member now has to be
defined once and not be read by the add that defines it. Test: `iychain.c`.

## Real code, and the cost model it corrected

The test corpus is full of tiny single-purpose functions and flatters inlining, so
the feature was also run on the real programs in the repository: the 11
programs in `support/benchmarks` that build, and 101 of the 227 programs under
`examples` (the rest need other targets), all with inlining off against on.

| corpus | result |
|---|---|
| `support/benchmarks`, z80 | one program changes, `fannkuch`: -20 B, -1.4 % ticks; ten are byte-identical |
| `examples`, `+zx`, size only | six of 101 change, net -2 B: `wall.c` -29, `adv_a.c` +20, three `dstar.c` +3 |

The first version of the cost model made `examples/console/clisp.c` 74 B bigger.
It has two non-static functions, `long D_GET_TAG(long)` and `D_GET_DATA(long)`,
each a single 32-bit AND with a constant, and 80 call sites. They scored 3
against a limit of 6 and were inlined everywhere; each copy is about 10 bytes
against 7 for the call, and being non-static the bodies stay. A 32-bit
arithmetic, logic, load or store is a run of byte operations on DEHL, so
`ir_inline_cost` now weights it 8, not 3.

That weight is right for a function that keeps its body and wrong for one that
does not. A static function that is only called, with at most four call sites, is
dropped once its calls are inlined, so each copy only has to beat its share of
the body; those still use the lighter weight (3). The count of calls comes from
the same text scan as the single-call case. Over `long_ir` this gives -0.10 %
(2496 binaries; 631 smaller, 215 larger), a long way under the -0.60 % the first
model showed, and that difference is the point: the larger saving included
inlining that grows real code.

## Calling conventions

`__z88dk_fastcall` and `__z88dk_callee` functions are inlined like any other. They
were excluded at first out of caution. Decision 3 says why that was not needed:
the convention only decides how arguments reach a callee and how it returns, and
after the splice there is no call. Nothing in `ir_splice_call` reads either flag;
the parameters of the stored body are the `PARAM` vregs the splice already maps to
the argument temporaries. Still refused: `__sdcccall(1)` and `__z88dk_sdccdecl`
(they change the width of a char parameter), and the other conventions listed in
decision 4. Test: `inline.c`, `test_conventions`, each function against a
`noinline` twin.

## Plan

1. Eligibility, the clone table, the splice pass, `--opt-disable=inline`.
   Tests in `test/suites/long_ir/inline.c`: arg and return widths, a void
   callee, multiple returns, an inlined loop, an address-taken parameter,
   nested inline, a recursive callee that must not inline, and constant
   folding compared against a `noinline` twin. Run on std, r2ka, r4k, gbz80,
   8080, 8085 and fp.
2. Deferred emission of `static` functions (done), then auto case 1 (not done:
   it needs the number of call sites before the first is inlined, so a
   look-ahead over the source).
3. Auto case 2, behind its own switch, with the measurement above (done).
4. Struct return and struct parameters.
5. Auto case 3, only if the measurement in step 3 shows the machinery is
   cheap and a loop-depth trigger is worth having.
