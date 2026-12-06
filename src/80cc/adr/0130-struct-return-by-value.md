# ADR 0130 — A struct is returned through a hidden destination pointer

Status: **Accepted**. Not gated. The front end used to turn a struct return
type into a pointer with a warning, so no valid program changes meaning.

## Context

A struct is larger than any return register set, and the callee cannot leave it
in a frame that is torn down on return. `t = f()` should not build the struct
in a temporary and then copy it to `t`, and `struct S t = f()` should not copy
at all. 80cc already passes a hidden result-buffer pointer to a `long long`
function (the "stuffed pointer": `&__i64_acc`, pushed last, just above the
return address). A struct has no fixed buffer, so the pointer has to name the
real destination.

## Decision

1. **The caller passes the address of the destination as a hidden argument.**
   `struct S f(a, b)` is called as if it were `f(a, b, &dest)`. The IR builder
   gives the call an extra last argument, an `AST_PREBUILT` node holding an
   already-built vreg, on a copy of the call node (the AST is left alone, as a
   call can be built more than once).
2. **The destination is chosen by the context, not by the call.** A context that
   owns an object sets `b->sret_dst1` before it builds the call:
   `t = f()` (the assignment's left address), `struct S t = f()` (the new
   local), `return f()` (this function's own hidden pointer). The callee builds
   the result in place. Only a call with no destination (`f();`, `f().x`,
   `g(f())`) gets a frame temporary, from `temp_struct_addr`.
3. **The callee copies its `return` operand through the pointer and returns the
   pointer in HL.** The pointer is a PARAM vreg created after the declared
   ones, with no symbol. `return expr` is an `IR_MEMCPY` into it, so a call that
   is itself the operand of a `return` forwards the destination without a copy.
4. **The pointer sits last, nearest the return address, as for `long long`.**
   - smallc and `__z88dk_callee`: it is the last pushed argument, and the
     callee-cleanup count includes it.
   - `__z88dk_fastcall`: the last *declared* argument stays in HL and the hidden
     pointer is pushed on the stack. The caller inserts it in front of the last
     real argument. If there is no other argument the hidden pointer is the
     register argument.
5. **One definition of the register argument.** `ir_fastcall_arg_vreg` (in
   `ir_alloc.c`) picks it for both the allocator and the lowerer: the last PARAM
   vreg that is not a struct and has a symbol, else the hidden one. They had
   separate copies, and they disagreed as soon as the hidden vreg existed.
6. **Unsupported, with an error, not a miscompile:** `__sdcccall`, `__z88dk_sdccdecl`
   and the right-to-left `__stdc` layout (none has the smallc flag set), and a
   variadic function.

`struct S t = s;` and `struct S t = *p;` are the same machinery on the source
side: the parser keeps the expression as the declaration's initialiser and the
builder block-copies it. Only a brace list or a `(T){...}` goes through
`initials()`.

## Rejected

**Build in a temporary, then copy** (the first design, dropped before it was
built). It costs a second struct-sized copy on every
`t = f()` and a second frame object.

**The hidden pointer as the first argument** (as the library's `_div_(div_t *d,
int, int)` does by hand). It moves every declared argument one place up and
makes the first stacked argument the farthest one. Nearest the return address
matches `long long`, and keeps the declared arguments where a prototype says.

**Fastcall with the hidden pointer as the register argument.** It worked, and
was the first version, because the last PARAM was already the register
argument. It stacks the one argument fastcall exists to keep in HL. To reopen
it, there would have to be a fastcall ABI that does not care.

## Consequences

The callee still builds its own local and block-copies it to the destination.
Building straight into `*dest` (a named-return-value optimisation) is not done.

`f().x` and a struct call as an operand of other expressions go through the
temporary path and have little test coverage beyond `sumtwo(mk(..))`.

A fastcall struct return reads the destination from the stack above the
return address; the function pointer path builds the same extra argument but
does not align its argument types with the prototype past the hidden slot
(`call_param_type` handles the direct path).

## Tests

`test/suites/long_ir/structret.c` — `t = f()`, a global destination,
`return f()` forwarding, `struct S t = f()`, `struct S u = t`, an odd-size mixed
struct, `t = pass(t)`, struct arguments built from calls, a discarded result,
a call as a by-value argument, `__z88dk_fastcall` with one and with no
parameter, `__z88dk_callee`, and calls through a function pointer. z80, fp,
r2ka, r4k, gbz80, 8080 and 8085.
