# ADR 0144 — Inline functions are spliced in at the IR level

Status: **Proposed**. Phase 1 (explicit `inline`) is implemented on branch
`80cc-inline`; see "Phase 1 as built". Deferred emission and the automatic
inlining in the second half are a direction, and each of their heuristics needs
measuring before it is accepted.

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
  `__z88dk_fastcall` and `__z88dk_callee` functions, address-taken or volatile
  parameters, and any body with inline asm, an `__sfr` port taken by a vreg,
  `__critical` statements, a self-call or `setjmp`. Calls through a function
  pointer are never inlined.
- Every function is still emitted (decision 6); nothing is deferred yet.

## Plan

1. Eligibility, the clone table, the splice pass, `--opt-disable=inline`.
   Tests in `test/suites/long_ir/inline.c`: arg and return widths, a void
   callee, multiple returns, an inlined loop, an address-taken parameter,
   nested inline, a recursive callee that must not inline, and constant
   folding compared against a `noinline` twin. Run on std, r2ka, r4k, gbz80,
   8080, 8085 and fp.
2. Deferred emission of `static` functions, then auto case 1.
3. Auto case 2, behind its own switch, with the measurement above.
4. Struct return and struct parameters.
5. Auto case 3, only if the measurement in step 3 shows the machinery is
   cheap and a loop-depth trigger is worth having.
