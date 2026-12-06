# ADR 0133 — Attributes live on the Type; three of them have effects

Status: **Accepted**. Not gated. The diagnostics are on by default and turn off
with `-Wno-<category>`.

## Context

C23 `[[...]]` and GNU `__attribute__((...))` were parsed and thrown away.
`noreturn`, `nodiscard` and `deprecated` are the ones whose absence loses
information the programmer wrote, and the first one changes code (ADR 0131).

## Decision

1. **Both spellings fill one `AttrBag` (`pending_attrs`).** `parse_one_attribute`
   handles an attribute, with or without a `__x__` form and a `gnu::` prefix.
   `attr_merge_into` applies the bag to a declaration's type; a function type
   takes its attributes directly.
2. **The effects are Type flags and fields:** `NORETURN`, `NODISCARD` (0x800000)
   and `DEPRECATED` (0x1000000), with `nodiscard_msg` and `deprecated_msg` for
   the optional message string. `warn_unused_result` is `nodiscard`.
3. **A non-function type is copied before `DEPRECATED` is set** (`dodeclare2`),
   so one `typedef int old __attribute__((deprecated))` does not mark `int`.
4. **A later declaration without the attribute does not remove it.** Attributes
   accumulate across redeclarations.
5. **Use sites warn.** `note_deprecated` (`primary.c`) warns on a reference to a
   deprecated local, global or function, not inside the deprecated function
   itself. `check_nodiscard` (`stmt.c`) warns when an expression statement
   discards a nodiscard call: it unwraps the `AST_COMPOUND_STMT` that `doexpr`
   puts round a statement, and `(void)f()` is a cast node, so it is silent.
6. **Categories** `deprecated-declarations`, `unused-result` and
   `invalid-noreturn` are in the default-enabled list in `error.c`.
7. **Everything else is parsed and ignored:** `maybe_unused`, `fallthrough`,
   `unsequenced`, `reproducible`, and vendor attributes (`attr_ignored`).

## Tests

`test/suites/long_ir/attr_diag.c` (messages, both spellings, `(void)` silence,
typedef copy), `c23attr_at.c`, `c23attr_kw.c` and `c23off.c`.
