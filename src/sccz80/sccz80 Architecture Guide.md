# sccz80 architecture guide

This is the architecture of sccz80. The C90 declaration reader in section 3
is the model to keep. Later work maintains that model. It does not add a
pass, a frame pointer, or a second declaration grammar.

sccz80 is not a C99 compiler. The features it accepts beyond C90, and the
features it rejects, are in section 3a. Section 3b names the architectural
and ABI gaps that remain. Section 3a rejects variable-length arrays,
variably modified types, and compound literals. z88dk-ucpp implements C99
preprocessing for this compiler, and it also performs some C23 preprocessor
work. That work is not switched off for sccz80. zcc -std= does not change
sccz80 or that preprocessor. __STDC_VERSION__ stays 199901L.
__STDC_NO_VLA__ is predefined as 1.

sccz80 reads C and writes assembly for several 8-bit CPUs. It has no
intermediate representation and no register allocator. `z88dk-copt` rewrites
the assembly after sccz80 has finished.

Read this before a change. Stack depth, CPU legality, and the call conventions
constrain every edit.

---

## 1. Where sccz80 sits

z88dk is a toolchain, not a compiler. A build runs a chain of separate executables,
each a standalone program, driven by `zcc`:

```
 source.c
    |
    v
 zcc                driver: picks CPU, target config, compiler, rule set, libs
    |
    v
 sccz80 (or 80cc / zsdcc)    C -> z80-family assembly text
    |
    v
 z88dk-copt         peephole text optimiser, driven by rules files
    |
    v
 z88dk-z80asm       assembler + linker, emits the final image
```

Consequences:

* **sccz80 contains no peephole optimiser.** A search for `peep` in
  `src/sccz80/*.c` finds three comments (`declparse.c`, `codegen.c`). A
  search for `rules` finds none. Every pattern-based optimisation is
  applied by `z88dk-copt` to the emitted text, using rule files under
  `lib/`. Optimisation work therefore splits cleanly into "emit better
  instruction sequences" (sccz80) and "recognise sequences after the
  fact" (copt rules).
* **sccz80 never links and never knows a target.** It knows a *CPU*, a handful of
  code-model flags, and where to write assembly. Memory maps, CRT, and libraries
  belong to `zcc` and `lib/`.
* **Three compilers share the back end.** `sccz80` (this one), `80cc` (IR based,
  `src/80cc/`), and `zsdcc` (patched SDCC). They are independent front ends, but
  they share `z88dk-copt` rule files, `z88dk-z80asm`, the library set, and the
  call/return conventions of the target libraries. Any convention change in
  sccz80 codegen is a cross-compiler, cross-library change.

---

## 2. Size and shape of the tree

28,712 lines in 27 files. 21 of those files are C. The counts are the sources
beside this guide; they go stale, and the sources win. `codegen.c` is the largest
file. It emits the instructions.

| file | lines | role |
|---|---:|---|
| `codegen.c` | 6,578 | instruction emission |
| `declparse.c` | 3,936 | declarations and specifiers |
| `const.c` | 2,627 | literals, `sizeof`, folding |
| `plunge.c` | 3,129 | binary expressions |
| `primary.c` | 1,376 | primaries |
| `main.c` | 1,403 | options, CPU, driver |
| `expr.c` | 1,688 | expression precedence |
| `stmt.c` | 1,203 | statements |
| `callfunc.c` | 640 | call arguments |
| `declinit.c` | 2,020 | initialisers |
| `io.c` | 342 | character source |
| `cdbfile.c` | 368 | debug records |
| `preproc.c` | 749 | directives left after ucpp |
| `goto.c` | 285 | goto and labels |
| `error.c` | 286 | diagnostics |
| `lex.c` | 152 | scanner |
| `sym.c` | 187 | symbol table |
| `data.c` | 141 | data and bss |
| `cpp_invoke.c` | 94 | spawn `z88dk-ucpp` |
| `misc.c` | 176 | small helpers |
| `while.c` | 77 | loop helper |
| headers | 1,255 | `define.h` 518, `ccdefs.h` 477, `data.h` 128, `codegen.h` 67, `io.h` 47, `misc.h` 18 |

---

## 3. Front end: how C becomes a call into codegen

The front end is a single-pass recursive-descent parser with no intermediate
representation. It parses a construct and, as it goes, emits assembly. There is no
tree, no per-function IR, and no separate optimisation stage on the C side.

Flow for one translation unit:

1. **`cpp_invoke.c`** starts `z88dk-ucpp` on a direct compile. `--c1mode` reads
   the file as given. zcc passes `--c1mode` after its own ucpp run, on a normal
   sccz80 compile and on the sccz80 half of `-compiler=multi`. `-D`, `-U` and
   `-I` are forwarded. A direct sccz80 compile predefines `Z80` and `SMALL_C`
   for ucpp and for the compiler's own conditionals. It does not predefine
   `__SCCZ80`. zcc predefines `SCCZ80`, `SMALL_C` and `__SCCZ80` for ucpp,
   then runs sccz80 with `--c1mode`. zcc does not pass `-DZ80`. No target config
   under `lib/config` defines a bare `Z80`. Those configs define `__Z80` and
   `__Z80__`. After ucpp has resolved an `#if`, `defmac("Z80")` does not
   bring that test back.
2. **`io.c`** owns the character source after that. A comment that still reaches
   the lexer is reported as requiring the external preprocessor.
3. **`preproc.c`** handles the directives that remain: `#pragma`, `#undef`,
   `#ifdef` / `#ifndef` / `#else` / `#endif`, `#if`, and `#` line markers.
   `#elif` is handled only in `--c1mode`. There the condition must be the
   literal 0 or 1; anything else aborts with "Cannot evaluate #if" or
   "Cannot evaluate #elif".
4. **`lex.c`** produces tokens: identifiers, numbers, strings, punctuators. It is
   deliberately thin; most language knowledge lives in the parser.
5. **`declparse.c`** reads one declaration. Storage class, qualifiers, and
   type specifiers may stand in any C90 order. The rules are under
   Declaration specifiers below. `declinit.c` writes initialisers as data.
   A known-size automatic aggregate keeps that image when every leaf is
   constant. Otherwise the image is zero and each scalar leaf is stored,
   in list order, after the copy. Unsized aggregates, bitfields and
   compound literals stay constant or rejected.
6. **`stmt.c`** dispatches statements. Each statement form immediately calls into
   codegen for its control flow, using labels allocated from a global counter.
7. **`expr.c`** holds the expression grammar as a precedence chain of mutually
   recursive functions — `heir1`, `heir1a`, `heir2`…`heir9`, `heira`, `heirb` —
   plus the integer promotion and conditional-join helpers
   (`arith_integer`, `integer_reg_width`, `widen_primary_to`, `retag_conditional`,
   `join_conditional`). `heir1a` accepts an omitted middle operand (`?:`). That
   operand is the condition value, evaluated once. Every binary operator ends up
   either folded at compile time (`const.c`) or emitted as a `binop` function
   pointer stored in the lvalue.
8. **`primary.c`** produces the leaves: identifiers, literals, and the operands a
   call needs.

The parser's state is the only state. No whole expression or function exists as
a data structure that a later pass could reorder. A choice is made when the
parser sees the construct, or it is lost.

### Declaration specifiers

`parse_type` in `declparse.c` reads one declaration. Storage class, type
qualifiers, and type specifiers may stand in any C90 order. One `DeclSpecs`
holds that declaration.

`storage` starts at -1. The caller then keeps its default storage.
`ataddress` starts at -1. `permit_storage` is set for a real declaration.
A nested declarator clears it, so a storage class there is an error.
`allow_at` allows `__at`. `banked` records one leading `__banked`.
`consumed` means a bad statement was diagnosed and skipped.

Before the type word, and in any order, the reader accepts these words.

- `const` and `volatile`. They set `isconst` and `isvolatile`.
- `extern`, `static`, and `typedef`. C90 allows one storage class. A second
  class is an error. The first class is kept.
- `auto` and `register`. In this position they are storage. After the type
  word the same spellings are names.
- An address-space name.
- One `__banked`.
- `__at(constant)` when `allow_at` is set.
- A function modifier in the wrong place. The compiler reports it and
  consumes it.

`__critical` is not in that modifier list. A block `__critical` is a statement
in `stmt.c`. On a function, `__critical` is a trailing attribute, in the same
place as `__z88dk_fastcall`, `__z88dk_callee`, and `__naked`. A leading
`__critical` at file scope is not a modifier. The compiler keeps the
missing-token diagnostic.

The integer words are `signed`, `unsigned`, `char`, `short`, `int`, and
`long`. They may mix with `const`, `volatile`, and the storage class.
`char` is 8 bits. One `long` is 32 bits. Two `long` words are 64 bits.
Any other word in this group is a 16-bit `int`. `short` is in that group.
`short` and `long` do not combine. A sign word alone does not finish the type.
`float`, a typedef, or `_Accum` can still apply. `int _Accum` and
`short _Accum` are 16 bits. One `long` and then `_Accum` is 32 bits.
`long double` and `double long` are `double` (the same size). A type-specifier keyword after either spelling is an error, not a declarator name. A longer identifier, such as `longitude`, stays a name. `unsigned long double` and `long long double` are not that type.

`end_specs` still accepts a qualifier, one storage class, and `inline` after
the type word. `static int const x` and `int static const x` both set `isconst`.
The object goes in `rodata_compiler`, the same place as a leading `const`.
`auto` and `register` after the type word are names.

`__sfr` is an 8-bit port. `__sfr __banked` is a 16-bit port. `__at` supplies
the address. Words after the address are the cell type, not the port name.
The reader discards `const`, `volatile`, `unsigned`, `signed`, `char`,
`short`, `int`, and `long` there. `unsigned __sfr` keeps that order.
`__sfr __at` and then `__banked` also keeps the old order.

`enum`, `struct`, and `union` also keep a trailing qualifier on this
declaration.

`T = ...` is an error when `T` is a typedef. The diagnostic is
`Typedef '%s' is not a variable`. A local variable or a local static of
that name hides the typedef, so `T = 5` assigns to the variable. The skip
stops at a semicolon that is not inside quotes. A `}` that this skip did
not open stays for the statement parser. A bare `T;` emits nothing.

`dodeclare` uses the storage class from `DeclSpecs` when one was seen.
`declare_local` is the same reader inside a block.

## 3a. Language beyond the C90 reader

sccz80 is not a C99 compiler. ucpp, which preprocesses for it, implements
C99 preprocessing. The compiler itself accepts the following. Each item was
checked against the sources at the same revision as this guide's line counts.

Accepted:

- `const` and `volatile` may repeat. `restrict` is accepted and ignored.
- `inline` may repeat. It is not a storage class. A call is not replaced.
  A non-static inline function is still an external definition.
- An array parameter may write `static`, `const`, `volatile`, or `restrict` in
  the brackets. `static` is dropped. The parameter is a pointer.
- A designated initialiser.
- A flexible array member, including `arr[0]`, as the last member.
- `for (int i = ...)`. A storage class in that position is an error.
- A declaration may follow a statement in the same block.
- A scalar may be initialised with `{expr}`. That form is C90. An empty
  `{}` is also accepted. The empty form is zero. File scope accepts both.
- `_Bool`. A stored non-zero value becomes 1. A stored zero stays 0.
- A wide character literal and a wide string literal. The prefix is `L`.
  The code unit is 16 bits. `sizeof(L'A')` is 2. `sizeof(L"AB")` is 6.
- A known-size automatic aggregate may initialise scalar leaves at run time.
  An unsized aggregate, a non-constant bitfield, and a compound literal stay
  rejected.
- An enum list may end with a comma.
- An enum may name a fixed underlying integer type (`enum E : unsigned char`).
  The enum is that type. A colon that is not a type stays a bit-field width.
- `__func__` is the function name as a `static const char` array, emitted
  when its address is used. `sizeof(__func__)` is the length of that name
  plus a NUL and emits no data. A static initialiser and a file-scope use do
  not see the name.
- A hexadecimal floating constant requires a `p` exponent and one hex digit.
  Without the exponent, `0x10` stays an integer. The target bytes come from
  the hex digits.
- `long long` constants are 64-bit. Integer folding uses `int_const_val`.
  `const_val` remains a host floating mirror and is not exact for every
  `long long`.
- `int main` that reaches the closing brace returns 0. Another non-void
  function that does the same does not.
- A store through `const` is an error.
- `nullptr`, `typeof` and `__typeof__`, `_Generic`, an omitted `?:` middle
  operand, and a named `break` or `continue`, as sections 3 and 12 describe
  for the last four of those. `nullptr` is a null `void *`.
- `_Static_assert` as a statement. A false assertion is a fatal error.
  A file-scope `_Static_assert` is not accepted.

Rejected:

- Variable-length arrays and variably modified types. C11 6.10.8.3
  permits an implementation to leave them out. `__STDC_NO_VLA__` is
  predefined as 1 on a direct sccz80 compile, on `zcc -compiler=sccz80`,
  and on `zcc -compiler=multi`. An array bound that is not an integer
  constant expression, and a `[*]` bound, are a fatal error. Compilation
  stops and no object is written. A missing bound, a constant bound
  (including `sizeof` of a complete type and an enumeration constant),
  a flexible array member (`[]` and `[0]`), a parameter written
  `int a[]`, and an incomplete `extern int a[]` stay accepted.
- Compound literals.
- `_Complex`.
- Universal character names in identifiers. A `\u` or `\U` escape in a
  character or string literal is accepted. The bytes are UTF-8.
  Section 3b states why an identifier still rejects the escape.
- Digit separators in a C token. A digit separator inside `#if` is the
  preprocessor's, and the token that reaches sccz80 is unchanged.
- `constexpr`, a `0o` octal prefix, a `u8` string prefix, `_Thread_local`, a
  declaration in `if`, `typeof_unqual`,
  `auto` as type inference, and `_Alignof`. `_Alignof` is an ordinary
  identifier.
- C99 inline substitution, and a file-scope `_Static_assert`.
  Section 3b states the inline rule. A statement `_Static_assert` is
  accepted, as the list above says.

z88dk-ucpp also accepts C23 preprocessor forms on this path (`#elifdef`,
`#elifndef`, `#embed`, `__COUNTER__`, `__VA_OPT__`, `__has_include`,
`__has_embed`, `__has_c_attribute`, an omitted variadic argument). `-std=`
does not turn them off for sccz80. z88dk-ucpp rewrites a digraph to the
matching punctuator. The forms are `<%`, `%>`, `<:`, `:>`, `%:`, and `%:%:`.
A zcc compile accepts those forms. Phase-1 universal character names are not
applied unless the preprocessor is given that switch. zcc does not pass it.

## 3b. Gaps that remain

The C90 forms closed by parts 1 to 4 are accepted on this tree. The parser
still emits code as it reads. It does not keep a function body for a later
pass. A struct return is the sccz80 pointer convention. The classic
libraries share that convention. The other gaps are forms this compiler keeps.

### Struct and union return

A function that returns a struct or a union returns a pointer. The compiler
warns and converts the type. `HL` holds the pointer. There is no hidden
result pointer. An assignment of that call to a struct object is rejected.
The diagnostic is `Cannot assign to aggregate`. A `long long` return is a
different rule. Section 12 states the pointer model.

The call is emitted while the parser reads it. The argument order is the
library convention. sccz80 and the classic libraries use the pointer
convention. 80cc and zsdcc return the struct by value. A value return in
sccz80 would change every classic caller. The compiler has no stored
function body to rewrite.

### `auto` and `register` after the type

`auto` and `register` before the type word are storage classes. After the
type word the same spellings are names. `int register` declares an object
named `register`. `register int x` is still storage.

Headers in this tree use `register` as a name. The reader keeps that
spelling. This is a deliberate C90 deviation.

### Universal character names in identifiers

A `\u` or `\U` escape in a character or string literal is accepted. The
bytes are UTF-8. `"caf\u00e9"` is five bytes, and six bytes with the
terminator. `'\u0041'` is 65. The same escape in an identifier is rejected.

The lexer turns an identifier into one assembler symbol as it reads the
name. It has no later pass that encodes a universal character name.

### `inline` in more than one file

`inline` may repeat. It is not a storage class. The compiler does not
replace a call with the function body. A non-static inline function is an
external definition in that file. Two files that each define it fail at
link. A `static inline` function stays in its own file.

The definition is emitted when the parser sees it. The compiler does not
choose one file to own the external copy.

### Partial designators for one member

A designator may name a member out of order. One chain, such as `.a.x`, is
accepted. A braced member, `.a = { .x = 1, .y = 2 }`, is accepted. A second
partial designator for the same member is an error. The diagnostic is
`Partial designated initialisers for the same member are not supported`.
A repeated full designator replaces the earlier value when neither
designator is a chain.

Each partial initialiser is already text in a buffer. The compiler does not
merge two such texts into one member. In either order, the compiler rejects
a partial designator and a full designator for one member.

### Absent C99 maths headers

`<complex.h>`, `<tgmath.h>`, and `<fenv.h>` are not in the include tree.
A compile that includes one of them stops. The diagnostic names the missing
file.

`<complex.h>` needs a complex kind. `<tgmath.h>` needs that kind for its
complex macros. The code generator does not have that kind. `_Complex` is
rejected. `__STDC_NO_COMPLEX__` is predefined as 1.

`<fenv.h>` is the floating-point environment header. The library has no
floating-point environment support, so `<fenv.h>` is absent.

### Classic `stdarg`

Classic `<stdarg.h>` does not follow ISO variadic rules. The function
`two(int a, int b, ...)` is called as `two(11, 22, 1, 2, 3, -1)`. `a` reads
as 3 and `b` reads as -1. The first `va_arg` reads 22. The sccz80 suite
locks those values. The same call under 80cc prints the same three numbers.

Arguments are pushed in library order as the call is parsed. The header
walks that stack. A fix changes sccz80, 80cc, and the classic library
together.

---

## 4. Core data model

Four types carry the compiler. All are plain C structs, allocated from the parser's
own pools.

### `Kind` — the value type lattice

`KIND_VOID`, `KIND_CHAR`, `KIND_SHORT`, `KIND_INT`, `KIND_LONG`, `KIND_LONGLONG`,
`KIND_FLOAT`, `KIND_DOUBLE`, `KIND_FLOAT16`, `KIND_ACCUM16`, `KIND_ACCUM32`,
`KIND_ARRAY`, `KIND_PTR`, `KIND_CPTR`, `KIND_STRUCT`, `KIND_FUNC`, `KIND_ELLIPSES`,
`KIND_PORT8`, `KIND_PORT16`, `KIND_ENUM`, `KIND_CARRY`.

Classification is by predicate macro, never by arithmetic on the enum:
`kind_is_integer`, `kind_is_floating`, `kind_is_fixed`, `kind_is_decimal`. The
codegen ladder is ordered by width and kind; conversions walk that ladder.

There is no `CONVERT_*` ladder. Integer widening is the width code in
`codegen.c`. Decimal conversions are `zconvert_to_decimal`,
`zconvert_from_decimal`, and `zconvert_stacked_to_decimal`. `long` and
`long long` use `zconvert_to_long` and `zconvert_to_llong`. When reviewing a
conversion, check which helper the operator calls. Mixing widths is where
these bugs have historically come from.

### `Type` — structure and size

Base `Kind`, byte `size`, signedness (`isunsigned`, `explicitly_signed`), qualifiers
(`const`, `volatile`), `isfar` for far pointers, name and namespace, `ptr`/`len` for
pointers and arrays, `value` for enums and short-call values, bitfield
`bit_offset`/`bit_size`, struct `tag`/`fields`/`offset`, and a function block with
`return_type`, `parameters`, and a `flags` word carrying calling-convention details
(fast call, short call, register args, `stdcall`, `z88dk_fastcall`, etc.).

### `SYMBOL` — storage

Linked per scope, with a `Kind`-typed value, a `Type`, a storage class (`auto`,
`static`, `extern`, `register`, parameter, global), an offset (`loc`/`offset`), a
namespace pointer, and flags. `NAMESIZE` bounds identifiers. Local variables are
stack slots. The offset is stored on the symbol and in the `loctab` array
(`NUMLOC` = 512 entries); `getloc` loads that offset, adjusted by `Zsp`, into
`HL` and adds `SP`. Exceeding `NUMLOC` is a hard error, not a fallback.

### `LVALUE` — the compiler's working register

This is the single most important structure in the compiler and the one reviews
should understand first. An `LVALUE` is simultaneously:

* the operand being computed — `symbol`, `ltype`, `val_type`, `offset`,
  `indirect_kind`, `ptr_type`, `is_const` / `const_val` / `int_const_val`,
  and `vol_read` when a volatile object was loaded to form the lvalue;
* the *pending operation* — `binop`, a function pointer to the operator that should
  be emitted once both operands exist;
The deferred store (`stage_add`, `stage_add_ltype`) is gone. Its reader was
removed on 2018-03-29 (`8d961654bd`, "Remove the range checking for a bit").
Do not store those fields again. An in-place update of `x = a + b` would be a
new pass over the stage buffer. `binop` is still cleared at expression
boundaries, and those clears stay.

---

## 5. The code generation model

sccz80 targets a **small virtual machine** rather than a register allocator. This is
the principle that most determines what changes are cheap and what are not.

### Registers

* **Primary**: `HL` for 16-bit, `L`/`A` for 8-bit values. Holds the value just
  computed, or the low half of it.
* **Secondary**: `DE`. Holds the left operand of a binary operation while the right
  operand is being computed. `DE` and `HL` are swapped with `ex de,hl` when the
  order matters.
* **Spill**: the machine stack. Anything wider than 16 bits, anything needing three
  live operands, and all saved intermediate state goes to the stack in a defined
  order, low word first.
* **Accumulator**: `A`, used only for byte-sized results and comparisons.

`sccz80` has no register allocator and no live-range analysis. A function's local
frame is fixed at entry and addressed from `SP`, and every expression is
evaluated by pushing its left operand and folding into the right. There is no
index-register frame. `-frameix` and `-frameiy` are not options.

### Virtual stack pointer `Zsp`

`Zsp` is the compiler's model of the stack depth, in bytes, relative to a fixed
reference. It is *not* the CPU's `SP`. Every emission that changes stack depth must
maintain it in lockstep with the real stack, and `modstk(newsp, save, saveaf,
usebc)` is the only correct way to move between two depths: it computes the delta,
picks the cheapest legal instruction sequence for that delta and CPU (including
`pop`-based skips, `add sp,N` on CPUs that have it, and `inc sp`/`dec sp` chains),
and returns the new depth so the caller can update `Zsp`.

**Invariant:** after any codegen call returns, the emitted code must leave the real
stack at `Zsp` and `Zsp` must equal what the code left. A mismatch does not
necessarily fail immediately; it corrupts a later call or a return, which is why
stack-depth bugs surface far from their cause.

### Operating primitives

All binary operations follow the same shape, which is the heart of the architecture:

```
  <compute left>            -> primary
  push                      -> stack, Zsp += 2 (or 1..4 by width)
  <compute right>           -> primary
  pop into secondary        -> DE (or A/B, or stack for wide types)
  <emit op on pairing>
```

`putstk`/`puttos`/`put2tos` push the primary; `zpop`/`lpush`/`llpush`/`zpush` push
whole objects by `Kind`; `immed`/`immedlit` push an immediate; `getloc` loads a
local; `modstk` fixes depth. Everything else is a `Kind`-specialised operator:
separate code paths for 8-bit, 16-bit, 32-bit and 64-bit, for signed and unsigned,
and for the special cases (byte multiply, shifts by constant versus variable,
comparison to zero, and the fixed/floating ladder).

The practical rule a reviewer should apply: **an optimisation is cheap when it
removes emission inside one of these sequences, and expensive when it requires a
new kind of state**. Adding a live-range or choosing between two instruction
sequences with the same semantics is cheap (both operands already exist in known
places). Deferring a store across a call, reordering side effects, or keeping a
third value live outside the stack is expensive and usually illegal.

### lvalues and rvalues

`getloc` and friends compute an address and then load it into the primary for
an rvalue use. `stage_add` used to hold that address for a deferred store. The
reader was removed in 2018, and the field is gone. Do not bring the store back.

### Per-Kind operator surface

For each `Kind` width the compiler carries, as separate functions:
load, store, push, pop, convert up, convert down, add, subtract, multiply, divide,
modulo, and, or, xor, shift left, shift right, compare, negate, complement,
increment, decrement. Multipliers and dividers are not inline — divides and wide
multiplies call library routines (`l_asr`, `l_asr_u`, `l_mult`, …) chosen by width
and signedness.

---

## 6. Multi-CPU architecture

This is the part reviews most often underestimate. There is **one** code generator,
parameterised at a coarse granularity. It is a compile-time-constant bitmask plus
scattered conditional emission — not a backend abstraction layer.

### CPU identity

`c_cpu` is a bitmask of `CPU_*` values in `define.h`:

```
CPU_Z80 1, CPU_Z180 2, CPU_R2KA 4, CPU_R3K 8, CPU_Z80N 16, CPU_8080 32,
CPU_8085 64, CPU_GBZ80 128, CPU_EZ80_Z80 256, CPU_R4K 512, CPU_R6K 1024,
CPU_KC160 2048, CPU_KR580VM1 4096, CPU_R800 8192
CPU_RABBIT = R2KA|R3K|R4K|R6K
```

Note the shape: most CPUs are distinct bits (set one at a time), while Rabbit is a
*set*, because four Rabbit variants share codegen treatment. Predicates are macros
over that mask — `IS_8080()`, `IS_8085()`, `IS_808x()`, `IS_8080_CLASS()`,
`IS_GBZ80()`, `IS_Z80N()`, `IS_EZ80()`, `IS_KC160()`, `IS_R800()`,
`IS_KR580VM1()`, `CPU_POP_AF_IS_SAFE()`. Some of these exist for instruction
legality (`POP AF` is wrong on KR580VM1), some for cost (`add sp,N` exists on
Z180/Rabbit but not Z80), some for availability (no `IX` on 8080/8085).

### Where CPU knowledge is expressed

Three layers, deliberately separated:

**Layer 1 — instruction selection in `codegen.c`.** The CPU choices sit in this
file. Each one asks whether this CPU has the short form, and otherwise emits a
form the weaker CPU can run. Examples are `modstk` choosing `add sp,N`, a
`pop` skip, or an `inc sp` chain, `POP AF` substitution, and `LDIR`/`LDDR`
versus a byte loop. An 8085 sequence is used only where that CPU has the
instruction. Every fallback must be legal on the weakest CPU of the class.
The 8080 path has no undocumented opcode and no Z80-only instruction.

**Layer 2 — peephole rules per architecture.** `lib/arch/<cpu>/<cpu>_rules.1`.
The files that contain rules are `8085`, `gbz80`, `kc160`, `r800`, `rabbit`,
`z180`, `ez80`, `z80`, `z80n`, `8080`, and `vm1`. z80n loads `lib/arch/z80n/z80n_intrinsic` (nextreg and MMU)
immediately after `z88dk_intrinsic`, then `lib/arch/z80n/z80n_rules.1` with the
other CPU peepholes. zsdcc does not load `z80n_intrinsic`.
`lib/arch/z80n/z80n_peephole` is the testsuite custom file. `z80`,
`z80_ixiy`, and `z80_strict` share `lib/arch/z80/z80_rules.1`. copt leaves a comment-only file unchanged. zcc
warns when a named rules file is missing. The rules run *after* sccz80 has
finished, so they can exploit instruction sequences the compiler emitted
generically.

**Layer 3 — libraries and CRT per architecture.** `lib/arch/<cpu>/` and the
`libsrc/` build produce a separate pre-built library set per CPU. `zcc`'s
`cpu_map[]` table is the single place all three layers are wired together.

### The wiring table

`src/zcc/zcc.c` `cpu_map[CPU_TYPE_SIZE]` maps each CPU to a tuple:

```
{ z80asm -m flag, sccz80 -m flag, zsdcc -m flag, copt -m flag, cpu rules file, lib suffix, ez80-clang triple, cpu intrinsic file, 80cc -m flag }
```

Nine fields. The fourth is the `-m` flag passed to copt, not an index.
That table is the authoritative statement of "what this CPU means to this
toolchain". Notably it records asymmetries that are real constraints, not
oversights — for instance zsdcc has no 8080 or 8085 port (`NULL` in the zsdcc
flag), R800 objects stay z80-stamped so unmodified z80/MSX libraries link, and
KC160's clang triple is z180.

**Consequence for reviews:** there is no cheap way to add a CPU-specific
improvement. It lands in `codegen.c` behind a predicate, needs a fallback that is
legal on the neighbouring CPU class, and usually needs a matching rule-file or
`cpu_map` entry. Claiming an optimisation "for 8085" without showing the legal
fallback path is incomplete.

---

## 7. Peephole optimisation: copt

`z88dk-copt` is Christopher Fraser's peephole optimiser (`src/copt/copt.c`,
"copt version 1.00 (C) Copyright Christopher W. Fraser 1984"), extended with
variable substitution, regexp matching, `%activate`, and `%check`. It is a text
rewriter: pattern on the left, `=` separator, replacement on the right, applied to
a window of assembly lines until no rule fires or `MAX_PASS` (16) is reached.

### Rule language, in brief

* `%0` … `%9` are metavariables bound by the pattern and substituted in the
  replacement.
* `%eval(expr)` evaluates an RPN expression over bound values at rewrite time —
  this is how arithmetic on constants is folded (`%eval(%0 256 %%)` computes
  `%0 mod 256`).
* `%check` accepts or rejects a match on a condition; `%activate` enables a rule
  only in a context. The engine also carries named operators and a
  compiler-identity field, so a rule can be declared sound for one front end and
  not another.
* Rules are order-sensitive: the list order is the application order, and later
  files see the output of earlier ones.

### The chain sccz80 actually gets

From `fill_sccz80_copt_rules()`:

```
lib/z88dk_intrinsic                  always   (intrinsics and RST substitution)
  cpu intrinsics      (z80n: lib/arch/z80n/z80n_intrinsic; other CPUs have none)
  -O 0:  no sccz80_rules file (z88dk_intrinsic and the CPU rules still load)
  -O 1:  lib/sccz80_rules.1
  -O 2:  lib/sccz80_rules.2, lib/sccz80_rules.1
  -O 3+: lib/sccz80_rules.2, lib/sccz80_rules.1, lib/sccz80_rules.3
  target rules        (from the target's config)
  cpu rules           (from cpu_map[], e.g. lib/arch/8085/8085_rules.1)
  lib/sccz80_inline_common              (inlines, via --opt-code-speed=inlineints|all)
  lib/sccz80_inline                     (sccz80 op inlining, via -Ch)
  user rules
```

`lib/sccz80_inline_common` runs after the CPU rules so a CPU-specific
sequence (`ld hl,sp+N` on gbz80, `ld hl,(hl)` on ez80) has already replaced
the call. It inlines the generic `l_xor`/`l_and`/`l_or`, `l_gint`,
`l_gintspsp`, `l_gintsp`, `l_gcharsp`, `l_pint`, and `l_gintNsp` calls that
are left. Each costs a few bytes at the call site and removes the call and
return, so it uses the same `--opt-code-speed=inlineints`/`all` switch as
`lib/sccz80_inline`.

`sccz80_rules.1` is the main set. It runs at `-O 1`, and after `sccz80_rules.2`
at `-O 2` and `-O 3`. `ld a,0` becomes `xor a` in this file. A zero that must
survive that rewrite is written `ld a,0 ;carry`.

`sccz80_rules.2` runs first at `-O 2` and above. It folds
`ld hl,0 ;const` / `ld a,0 ;carry` / `rla` / `ld l,a` into the carry shift and
`ld h,0`. The `;carry` comment keeps the following `xor a` rule from matching.

`sccz80_rules.1` runs from `-O 1`. It rewrites `ld hl,N` `;const` /
`add hl,sp` / `call l_gint` to `call l_gintNsp` when 1 <= N <= 8. That rule is
off for the 8085, the VM1, every Rabbit, the KC160 and the gbz80. On the 8085,
`lib/arch/8085/8085_rules.1` rewrites the same sequence to `ld de,sp+N` /
`ld hl,(de)`, for an N that fits in a byte, and it rewrites an already
folded `l_gintsp` the same way. `sccz80_rules.3` runs only from `-O 3`. It
rewrites the general form to `call l_gintsp` on every CPU except the 8085,
so the VM1 gets `l_gintsp`. The char and long stack folds in that file still
exclude the VM1 and the 8085.

A line that begins with `;` is a pattern. A banner begins with `;;`, so copt
does not treat it as a rule. A `;` later on an instruction is part of the match.
That is why `;const` and `;carry` stay on the lines above.

`-O` is the peephole level; `--opt-code-speed` is a different axis entirely and
lives in the compiler, not in copt. `80cc` uses a different chain
(`z88dk_intrinsic`, then `80cc_rules.1`, then target/cpu/user), which is why a rule that
helps one front end can be wrong for the other.

`sccz80_rules.2` also rewrites `l_xor`/`l_and`/`l_or` to low-byte forms when a
following `ld h,0` or a byte store discards the high byte. Those are exact; they
are guarded off Rabbit 4000/6000, whose native 16-bit op is smaller.

### What this means for review

* A missing optimisation may be a compiler issue **or** a rules-file issue. Check
  both before proposing a change; the cheap fix is usually a rule.
* A rules-file change is invisible to sccz80's own test suite unless the tests run
  the full `zcc` pipeline.
* Rules must remain correct under every `-O` level and every CPU whose chain
  includes them. A rule in `sccz80_rules.1` runs on 8080 too.
* Anything that changes emitted text must keep **`-O 0` output byte-identical**
  after the assembly suite drops `^;` lines. `;	Module compile time:` is one of
  those comments, printed from `ctime` in `gen_file_header`. The project treats
  the remaining peephole-off stream as a hard gate: it is the compiler's
  observable baseline, and regressions there invalidate every downstream
  comparison.

---

## 8. Optimisation inside the compiler

`sccz80` has one optimisation knob of its own, `c_speed_optimisation`, a bitmask of
`OPT_*` flags set by `--opt-code-speed` and by per-feature options:

```
OPT_LSHIFT32, OPT_RSHIFT32, OPT_ADD32, OPT_SUB16, OPT_SUB32,
OPT_INT_COMPARE, OPT_LONG_COMPARE, OPT_UCHAR_MULT, OPT_DOUBLE_CONST,
OPT_CHAR_COMPARE, OPT_CONST_MUL, OPT_SWITCH_BYTE
```

The default mask is `OPT_RSHIFT32 | OPT_LSHIFT32 | OPT_INT_COMPARE`.
Each flag enables a *longer* but
faster instruction sequence for one operator class — for example a straight-line
32-bit shift instead of a library call, or a hardware byte multiply where the CPU
has one. They are speed-for-size trades by construction, which is why they are
individually selectable and off by default.

This is the correct place to put "same semantics, faster sequence" work: the flags
are already plumbed through, and each one is a bounded change with an obvious
opt-out for reviewers who want the old size behaviour.

`OPT_SWITCH_BYTE` (`switchbyte`, and therefore `all`) emits the char
compare chain for an `int` or `short` switch of 1..8 labels when every
label is in 0..255. The dispatcher tests H and branches to the default
label, or to the switch exit when the switch has no default, then uses
the existing `ld a,l` / `cp` / `jp z` sequence. A nonzero H is the miss
a word compare would take, so 256 does not select case 0 and a
sign-extended negative does not select the case with the same low byte.
Char switches already use that chain. Long, long long and cptr switches
keep their helpers. With the bit clear, the word table is unchanged.
copt cannot make this choice: the table is a variable run of `defw`
pairs after `call l_case`, and a peephole rule matches a fixed window
of instruction text.

An unsigned-char cast of `+` is known in `heira` before the operand is
emitted. The `+` must be the whole cast operand up to grouping
parentheses, and no preceding full-int operator may consume that sum.
Equality, ordered comparison, shifts, division and modulo clear the cast
flag while their right operand is parsed, so a sum there is widened
before those operators read HL. Unary `-` and `~`, a comma's right
operand, and integer low-byte arithmetic (`*`, `&`, `|`, `^`, `+` and
`-`) may still fire: the low byte depends only on the operand low bytes.
A decimal or fixed `+`, `-` or `*` clears that flag around its right
operand (`heir8` before `plnge2b`, `heir9` before `plnge2a`) when the
left operand is `kind_is_decimal` (double, `float`, `_Float16`, `_Accum`
or `long _Accum`). The int-to-decimal conversion reads HL, so the sum
must widen. An integer left operand does not clear.
Unary `!` reads the whole HL in `l_lneg`, so that parse clears the flag
too. An assignment, a `&&`/`||` operand, or a call argument still widens.
The add is restricted to plain unsigned-char lvalues. A constant, a
signed char, a far or port value, a bitfield, or a call result on the
right declines and stays a wide add. The right-hand load then leaves H
as the address byte and the add is `ld a,e` / `add a,l` / `ld l,a`. The
cast's `ld h,0` clears H. The low byte of the int sum is the sum mod
256, so the truncated result matches. copt cannot make this choice. The
cast is not a fixed instruction window around the add.

An unsigned-char cast, an unsigned-char return, or a plain `=` into
unsigned char of `(x << 1) ^ (((x >> 7) & 1) * C)` emits `ld a,l` /
`add a,a` / `jp nc` / `xor` of the low byte of C, then `ld l,a` /
`ld h,0`. Z80-class targets use `jr nc` (`opjumpr`). x is an 8-bit
lvalue, unsigned char, signed char, or `_Bool`, spelled the same on
both sides, with no call, assignment, or increment. Grouping
parentheses are ignored only when they do not change precedence,
on either side and around the whole expression. Parentheses that
group a looser operator stay in the comparison, so `r[(a+b)*c]`
and `r[a+b*c]` are different reads and stay wide. A postfix after
a unary is the same kind of boundary: `(*pp)[i]` is not `*pp[i]`,
and a following call, `.`, `->`, `++` or `--` stays with the
operand that the parentheses name. A `(` after a
name, `)` or `]` is a call and stays wide. C is the integer
constant written there. The shift count is the whole expression
`heir8` reads, and that constant must equal 1. `x << 1 * 2`,
`x << 1 / 2` and `x << 1 % 1` are other counts and stay on the
16-bit ladder. A small scan of `+`, `-`, `*`, `/` and `%` reads
that count. A discarded `heir8` parse folds a count that scan
cannot read when the count starts with `(`. That fold reads no
further line and declares no symbol. `(int)1`,
`2 - 1` and `(1?1:0)` are the integer 1. `(int)1 + 1` is 2.
A variable count stays on the 16-bit ladder. A wider operand, a live high byte, or any other
shape keeps the 16-bit shift and multiply. The carry out of the byte
add is bit 7, and the cast or the store discards the high byte a 16-bit
shift would have kept. copt cannot make this choice: the high byte is
still live for an `int` use of the same operators.

That same byte, shifted left by a constant 1 to 7, shortens when the
shift itself is the truncated value. The code is `ld a,l`, that many
`add a,a`, then `ld l,a` / `ld h,0`. The carry is discarded. A count
of 0, or of 8 or more, stays on the 16-bit ladder. `(unsigned char)(x << 2) ^ y`
shortens the cast. The xor is an ordinary xor. `(x << 2) ^ bit` does
not shorten: the xor is part of the value, and the high byte is live.
The GF multiply may be absent, and then it is 1. An unsigned char or
`_Bool` may omit `& 1`, because `>> 7` is 0 or 1. A signed char without
`& 1` stays on the 16-bit ladder: an arithmetic shift of a negative
value is -1. A second multiply after that term stays wide.

A declaration initialiser uses that flag too. An automatic scalar
sets it around its initialiser expression, and each unsigned-char
leaf of an aggregate or a designated initialiser sets it for that
leaf. The expression may end at `;`, `,`, or the closing `}` of that
leaf. A constant global or static initialiser is still folded. The
short form is the code compiled for a run-time leaf. An int member
clears the flag, so the same brace does not shorten it.

The truncation flag is cleared around every operand that reads that
high byte, the same sites that clear the unsigned-char cast flag:
a later `&&`/`||` operand, either arm of `?:`, the right operand of
`==`, `!=`, an ordered comparison, a shift, `/` or `%`, a decimal
`+`, `-` or `*`, unary `!`, and every cast operand. An unsigned-char
cast of that operand still shortens, through the cast flag. A call
argument stays wide.

The real parser records operand events while it reads. That same
parser reads the right-hand side of `^` as a speculative parse. The
compiler saves a snapshot first. The snapshot includes the
big-constant queue. A hit restores the rows that snapshot marks for
restore, including the big-constant queue. It rewinds the staged
load and emits the short form. A miss keeps the parse and restores
nothing.

Warnings and non-fatal errors from that parse are held. Each held
line is printed once, in source order. An error is counted when its
line is printed. A miss prints every held line. A hit drops the
repeated operand, so that operand's errors are not counted, and
prints the skeleton-literal diagnostics once. Those literals are the
shift count, the mask, and the multiplier.

A line that does not fit the hold declines the match. The hold is
128 lines. A line of 1024 bytes or more does not fit. While the
speculation's start line is still the current line, the snapshot is
restored and the ordinary parse prints each diagnostic once. A fatal
error, the error ceiling, and end of file are raised by that ordinary
parse. When the start line has already been read past, the held lines
are printed in order and later diagnostics print as they are raised.
The match declines. A nested speculative parse keeps its own start
line. Each level prints its own diagnostics once. An inner line is
kept when the outer level declines, and an outer line is kept when
the inner level overflows.

A volatile object read while forming the operand stays wide. That
includes the name,
a volatile member, a volatile pointer load, and a volatile index. A
non-volatile member of a volatile aggregate counts as that read, including
when the access is only the subscript index. The source reads that object
twice, and the short form would read it once.

`sccz80_rules.1` folds a static right-hand `ld hl,_sym` / `ld l,(hl)`
when that load is followed by the byte-add tail and `ld h,0`. The
replacement is `ld hl,(_sym)`. The byte at the next address lands in H,
and `ld h,0` clears it before anything reads H. The multiply path reads
H with `ld b,h` before that clear, so the fold does not match there.
gbz80 has no `ld hl,(nn)`. The tail's `ld h,0` is left as written.

The byte-width bitwise path is a default codegen choice, not an `OPT_*` flag.
`^`, `|` and `&` with two unsigned-char operands are emitted as `KIND_CHAR` and
retagged to `int`: promotion zero-extends both operands, so the low-byte op is
the whole result. An unsigned-char right shift by a small constant keeps
`KIND_CHAR` for the rotate path in `asr_const`. The sequence is equal or smaller
than the 16-bit call. Rabbit 4000/6000 keep their native 16-bit ops. The call-site
helper inlines are separate: they expand the call points and sit behind
`--opt-code-speed=inlineints`/`all` in `lib/sccz80_inline_common`.

The `inline` keyword is accepted and does not substitute a call. Beyond
constant folding in `const.c`, sccz80 does not inline, eliminate common
subexpressions, optimise loops, or reduce strength. The `stage_add` deferred
store was removed in 2018 and must not return. Call-site helper inlines stay
in `z88dk-copt`. That is the design, not an omission to be corrected.

---

## 9. Invariants

These hold the compiler together. A change that violates one is not a local fix.

1. **Stack discipline.** `Zsp` equals real stack depth after every codegen return,
   across every `Kind` and every CPU. Wide types are pushed low-word-first.
2. **Call/return conventions are shared.** Arguments go on the stack in the order
   the libraries expect, with the special forms (`fastcall` in registers,
   `shortcall` via `RST`, `stdcall`, register-specified args) preserved exactly.
   Changing one changes the ABI for sccz80, 80cc, zsdcc and the prebuilt libraries
   simultaneously.
3. **8080-class legality.** Code reachable on 8080/8085/VM1 uses no Z80-only
   instruction. `CPU_POP_AF_IS_SAFE()` and friends exist to encode this; new
   instruction choices need the legality question answered explicitly.
4. **Byte-identical `-O 0`.** The peephole-off assembly stream is the baseline.
5. **Kind conversions are total.** Every conversion has a defined result for every
   source kind, width and signedness, including the wide, fixed-point and float16
   paths, and including the narrowing directions.
6. **Constant folding agrees with runtime codegen.** `const.c` and the runtime
   paths must produce the same values; a fix to one without the other is a latent
   divergence that shows up only when a constant happens to be foldable.
7. **Diagnostics are non-fatal where the standard says so.** A non-fatal diagnostic
   accumulates until `MAXERRORS`. A fatal diagnostic calls `ccabort()` at once. A
   failed `_Static_assert` is fatal. The compiler does abort mid-function on a fatal error.

---

## 10. Where the risk concentrates

These are the places a change is most likely to go wrong.

* **`codegen.c` at 6,578 lines.** It is the largest file, and it is where
  instruction legality lives. A wrong or missing CPU predicate here is the
  usual shape of a codegen bug.
* **Parallel operator implementations.** For each width there are near-duplicate
  add/sub/mul/div/shift/compare paths with different staging. A fix applied to the
  16-bit path and not the 8-bit or 32-bit path is the single most common shape of
  regression, and it fails silently by producing a plausible wrong value.
* **The `LVALUE` `binop` field.** Correctness depends on every parse path
  clearing pending operator state at the right moment. The deferred store
  (`stage_add`) died in 2018 and is not part of this model. This is where the
  narrow-type and comparison bugs of recent history lived.
* **Conversion helpers.** There is no `CONVERT_*` ladder. Decimal conversions
  are the `zconvert_*` functions, and `long` / `long long` use
  `zconvert_to_long` and `zconvert_to_llong`. A conversion that calls the
  wrong helper takes a path that was never tested for that width.
* **Rules files versus compiler output.** A rules change can repair or break
  codegen invisibly. Reviewing one without the other gives a false picture.
* **Library boundary.** Divides, wide multiplies and floating point call into
  prebuilt libraries whose behaviour for extreme operands is not part of the
  compiler's own tests.
* **`declparse.c`.** The declaration grammar is the C90 specifier reader in
  section 3. Do not put the storage class back in front of the type as a
  required order.

---

## 11. What "good" looks like for this compiler

The design targets are unusual and should be the yardstick for every proposal.

* **Code density first.** The product is 8-bit code loaded from cassette, ROM, or
  a disk image. A 4-byte saving across a program matters more than a cycle.
* **Ticks second.** On real hardware a wrong instruction choice is measurable; the
  project verifies against cycle-accurate emulation and per-CPU instruction cost.
* **Correctness over speed of compilation.** sccz80 is single-pass and fast; nobody
  is asking it to be faster if the price is any of the above.
* **Portability without abstraction tax.** One code generator, predicates at the
  point of emission, no virtual backend. The cost is conditional density; the
  benefit is that every CPU improvement is visible in one file.
* **The compiler emits honest generic code and lets copt specialise.** Anything
  that makes sccz80 itself emit CPU-specialised sequences must justify why a rule
  cannot do it.

A recommendation is in the spirit of this design when it makes an existing sequence
shorter, a predicate more precise, a duplicated path shared, or a dead path gone —
with no new global state, no new pass, and no change to the ABI.

---

## 12. The model to keep

These choices are the compiler. A later change keeps them.

1. One code generator. No intermediate representation. No register allocator.
   Locals are stack slots from `SP`. There is no IX or IY frame. `-frameix`
   and `-frameiy` are not options. `__z88dk_saveframe` saves the caller's IX.
   It is not a frame for locals.
2. A function that returns a struct returns a pointer in `HL`. The compiler
   warns and converts the return type. There is no hidden result pointer.
   A function that returns `long long` is different. The compiler adds 2 to the
   parameter offset for a buffer pointer. The "no hidden result pointer"
   sentence is the struct rule.
   An automatic assignment of two struct objects copies the bytes. A file-scope
   initialiser from a returned struct is not that copy.
3. Declaration specifiers follow section 3. Storage, qualifiers, and the type
   words may stand in any C90 order. One storage class is allowed. A second
   class is an error, and the first class is kept.
4. `__critical` is a statement and a trailing function attribute. It is not a
   type specifier. A block calls `l_push_di` and then `l_pop_ei`. Rabbit uses
   `ipset 3` and `ipres`. The 8080, the VM1 and the gbz80 use `di` and `ei`.
   A `break`, `continue`, `return`, or `goto` that leaves the block restores
   that state. A jump into the block is an error. A `case` or `default` label
   inside the block is an error. A nested block is an error. An `__interrupt`
   handler keeps its existing entry and return. A statement `__critical`
   inside it restores before that return. A `longjmp` out of the block does
   not restore. An equal-depth `goto` from one block to a label in another
   block keeps the first enter and the second leave. When those blocks did
   not enter at the same stack position, the goto moves the saved word to
   the second block.
5. A fastcall argument stays in the registers. The caller does not push it.
   It is not part of the stack cleanup count. A `__z88dk_callee` function pops
   the stacked arguments. The caller does not pop them.
6. `int` is 16 bits. A `char` promotes to `int` before an arithmetic operator.
   An integer constant is a `uint64_t` in `int_const_val`. Integer folding uses
   those bits. `const_val` is still a `zdouble` mirror of the same constant, and
   that mirror is not exact for every `long long`.
7. `sizeof` parses its operand and discards the code. A type-name does
   not need parentheses (`sizeof int`, and `sizeof far` when that word
   is not an object). An in-scope object of the same name stays the
   object. A variable-length or variably modified operand is the fatal
   error in section 3a. `__STDC_NO_VLA__` is 1.
8. When a struct tag is complete, `publish_struct_size` writes that size into
   types that already point at the tag.
9. Peephole rules stay in `z88dk-copt`, in the files named in section 7.
   The compiler does not grow a peephole pass.
10. Call conventions stay the library conventions. A change here changes
    sccz80, 80cc, zsdcc, and the libraries together.
11. `_Generic` is a primary expression when `(` follows. The controlling
    operand is not evaluated. An expression loses its top-level qualifiers.
    An array or a function becomes a pointer. A type name is used as written.
    The match walks a pointer, an array, a function return, and each
    parameter. `short` stays `KIND_INT`. `isshort`, character signedness,
    qualifiers, `far`, and a struct or union tag are compared at every level.
    An array length counts when both lengths are known. An enum matches its
    integer type. A declaration carries only the qualifiers written on it.
    A type name `enum E` matches `int` and does not match `const int`.
    `const enum E` matches `const int` and stays distinct from `enum E`.
    Two enums match when both tags are present and equal.
    Only the selected association is evaluated.
12. `typeof` and `__typeof__` are type specifiers when `(` follows. The word
    is otherwise an ordinary identifier. The operand is a type name or an
    expression. The expression is not evaluated. Qualifiers on the operand
    stay, and a qualifier written before `typeof` stays too. A prefix `far`
    stays the same way. `sizeof` accepts the specifier.
