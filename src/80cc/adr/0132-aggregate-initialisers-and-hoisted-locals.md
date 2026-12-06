# ADR 0132 — Compound literals and run-time initialisers are hoisted locals; bitfields initialise per field

Status: **Accepted**. Not gated.

## Context

C99 compound literals (`(struct S){...}`, `(int[]){...}`, `&(T){...}`) and
run-time aggregate initialisers (`struct P p = { a, f(b) };`) need storage and
code at the point they appear, but the parser builds expressions before any
statement is emitted. Separately, a local struct initialiser had to cope with
bitfields, where one source value is not one field slot: a storage unit holds
several fields, and `: 0` and unnamed fields have no initialiser at all.

## Decision

1. **A compound literal is a hidden local of the enclosing block.**
   `declare_compound_literal` declares a symbol (`__complit_N`) and parses the
   brace list with the ordinary initialiser code (`initials`, with
   `init_nonconst` set so run-time values are allowed). The declaration is not
   emitted at that point: it is queued in `hoisted_decls`, and `statement()`
   puts the queue in front of the statement that uses it, as an
   `AST_COMPOUND_STMT`. The expression then names the local.
2. **Evaluation order is therefore not the point of use.** The initialiser of
   a compound literal runs before the statement, not between the operands. This
   is a deliberate trade, documented in `doc/80cc_c23.md`, because the
   alternative is an expression node that owns a frame object and statements.
3. **The literal queue is saved around the nested parse.** `initials` uses the
   string-literal queue for its own strings; the enclosing expression's queued
   strings are copied and restored.
4. **A local struct initialiser carries one node per field.** `str_init2`
   keeps a `slot[]` per named field. A designated or bitfield list is rebuilt
   positionally with `init_placeholder` for the fields it skipped, so the IR
   builder (`init_typed_region`, one node per named field) stays in step.
5. **A run of bitfields is several fields, and counts as such.** `add_bitfield`
   returns the literal for each field, and the element count (`nelem`) is
   bumped per bitfield, otherwise the comma after a bitfield-only list is
   never consumed. Unnamed bitfields are not in `tag->fields` and take no node.
6. **`: 0` takes no space.** `parse_bitfield` marks it (`bit_offset = -1`) and
   `align_struct` flushes the open bit run and deletes the member, so
   `sizeof` and the next member's offset follow the standard.

## Consequences

`(struct S){ f(), g() }` runs `f` and `g` before the statement containing it.
Two literals in one statement run in source order, both before the statement.

A compound literal at file scope, and `sizeof` of one, are not supported.
Backward designators on bitfields are not either.

## Tests

`test/suites/long_ir/complit.c` (compound literals), `designated.c` (the
`bitfield_lists` group: bitfield-only, zero-width and mixed structs, global
and local, designated and positional) and the sccz80 `bitfields` test run under
80cc.
