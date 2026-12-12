# ADR 0173 — A function marked pure counts as pure, and the libc headers mark the read-only ones

Status: **Accepted**. On by default; `--opt-disable=pure-attr` turns it off. Regression tests:
`test/suites/long_ir/pureattr.c`, `purelibc.c`.

## Context

ADR 0145 works out that a function is pure from its body, and only for a function
defined earlier in the same file. A function in another file, in a library, or defined
later never qualified, so ADR 0171 could not hoist `for (i = 0; i < strlen(s); i++)` at
all: the library `strlen` is called on every trip. A census of 1,500 files (examples,
support/benchmarks, libsrc) found ADR 0171 firing on none of them; with the real
`strlen` marked it fires on one (`libsrc/target/trs80/fcntl/addext.c`). Much
existing code has been written with the call hoisted by hand, so that count is a lower
bound on what new code would see.

## Decision

A call to `f` counts as pure (`sym_is_pure`, ir_build.c) if either:

1. **ADR 0145** worked it out from the body.
2. **The programmer says so.** `__attribute__((pure))`, `__attribute__((const))`,
   `[[reproducible]]` and `[[unsequenced]]` were accepted and ignored; they now set
   `PUREATTR`. The mark counts when it is on the prototype, on a later redeclaration
   that omits it (`addglb` records it on the symbol, `pure_attr`), or on the definition
   alone (`declfunc` copies it onto the prototype's type, as it does `__naked`). It
   is taken at its word, as GCC does, even for a function in another file or a library.
   It is used only for the plain scalar signature ADR 0145 handles: no varargs, no
   old-style declaration, scalar arguments and result, and not naked, interrupt, banked,
   critical or noreturn. `const` is treated the same as `pure`: the compiler does not
   yet use the fact that it reads no memory.

There is no list of library names in the compiler. A library marks its own functions.
`sys/compiler.h` gives one spelling: `__z88dk_pure` and `__z88dk_const` expand to the
attributes for 80cc (`__80CC`) and to nothing for sccz80, sdcc, clang and the rest, so
the same header compiles everywhere. A library puts it after the declarator:

```c
extern int __LIB__ f_fastcall(int x) __z88dk_fastcall __z88dk_pure;
```

For a function declared through `__ZPROTO2` or `__ZPROTO3` (`sys/proto.h`), which have no
attribute slot, `__ZPROTO2_PURE` and `__ZPROTO3_PURE` take the same arguments and put the mark
in the declaration (`__ZPROTO1` takes it in its `attr` argument). A new parameter would have
changed the arity of every existing use. The plain form is the one 80cc calls on gbz80,
where the `_callee` forms are not declared, and in `__STDC_ABI_ONLY` builds. Both sccz80 and
sdcc compile headers that use them.

The headers now mark the read-only libc functions in the forms 80cc calls (`_callee`,
`_fastcall`, and the plain smallc form), as glibc does: in `string.h` `strlen`, `strcmp`,
`strncmp`, `strcasecmp`, `strncasecmp`, `strcoll`, `memcmp`, `bcmp`, `strchr`, `strrchr`,
`strstr`, `memchr`, `memrchr`, `strnlen`, `strspn`, `strcspn`, `strpbrk`; in `ctype.h` the
`is*` tests, `isascii`, `isblank`, `toascii`, `toupper` and `tolower`; in `stdlib.h` `abs`,
`labs`, `atoi` and `atol`; and `__builtin_strchr`. Not marked: `ffs` (declared once with
both `__z88dk_callee` and `__z88dk_fastcall`), the float builtins (`__builtin_fabs`,
`signbit`: the signature rule is integers and pointers only) and `__builtin_bswap64`
(64 bits); the `bswap` builtins are already effect-free ops.
80cc expands `strchr` in line as `IR_STRCHR`, a scan that
reads the string and writes nothing, so that op counts as effect-free: a loop holding one
no longer keeps other calls from moving, and it moves out of a loop that does not change
its string, as a call does. (`string.h` declares the plain form of `strpbrk` as
`strpkbrk`, an existing typo that is left alone.)

## What "pure" means, and what it assumes

This is GCC's `pure`: no effect but its result, and the result may depend on memory.
That is enough to drop an unused call and to fold `0 * f(x)`. Hoisting also needs
nothing in the loop to write memory, which ADR 0171 checks, so a store in the loop
keeps the call (`d_has` against `c_has`: the same limit as GCC and clang, since a
`char *` can alias anything).

It also assumes no asynchronous writer: no interrupt handler, DMA or hardware changes
what the function reads while the loop runs, unless the access is `volatile`. This is
the usual C convention (sdcc needs `volatile` for a polled flag even in a tight loop), and the compiler already relied on it for a direct read:
`while (!ready);` on a non-volatile `ready` is compiled to nothing. What is new is that
a read inside a function counts too, so

```c
static unsigned char is_ready(void) { return ready; }
void wait_for_it(void) { while (!is_ready()) ; }     /* ready set by an interrupt */
```

no longer waits unless `ready` is `volatile`. A polling loop needs `volatile` whether the
read is direct or inside a function. `--opt-disable=licm-call` restores the old behaviour.

## Result

On the article's example (`strlen` in the loop condition) the call is made once; with a
global store in the loop it stays, as in GCC and clang. The census numbers above are
the only measure on existing code so far.
