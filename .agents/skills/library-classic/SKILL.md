---
name: library-classic
description: >
  z88dk classic library world: libsrc/target and classic trees, multi-CPU
  (8080/8085/gbz80/…), fgets_cons line input, hybrid CRT traps, isolation from
  newlib. Use when working on classic clib, 8085 products, or hybrid consoles.
---

# Library — classic

## 1. Two library worlds (do not blur)

| World | Home | CPUs | Typical product |
|-------|------|------|-----------------|
| **Classic** | `libsrc/target/<name>/` (historic fcntl/stdio/gfx) + `libsrc/classic/` | Z80, IXIY, Z180, **8080**, **8085**, gbz80, … | `*_clib.lib`, `cpm8085_clib.lib`, … |
| **Newlib** | Was `libsrc/newlib/target/<name>/`; migrated → `libsrc/target/<name>/` beside classic | **Z80-class** (`-clib=new` / `sdcc_ix` / `sdcc_iy`) | `lib/clibs/{sccz80,sdcc_ix}/<target>.lib` |

**Hard rules**

1. Do **not** merge classic and newlib **stdio cores** or **fcntl `open` owners** in one link without a designed bridge.
2. Prefer sharing **device / thin driver** layers, not cores.
3. **CLIB** selects newlib; machine **SUBTYPE**s usually stay classic-owned (esp. CP/M’s 150+ machines).
4. After a path move, put the target name in `MIGRATED_TARGETS` in `libsrc/newlib/Makefile` so builds use `../target/<name>`.

**Mixed tree hazard:** when newlib Z80+ sources land under `libsrc/target/cpm/` next to classic multi-CPU code, isolation is **list ownership** (`*.lst`), never broad globs. Classic 8080/8085 images must never pull newlib objects (Z80-only opcodes / calling conventions).

---

## Classic I/O patterns (from target work)

### Hybrid classic+newlib consoles (rc2014-8085 lesson)

When a CRT mixes **classic** `fgetc_cons`/`fputc_cons` with newlib-style startup:

- FILE init flags must match classic expectations (**`18` / `20`** = `_IOSYSTEM|_IOREAD` / `_IOWRITE`).
- Wrong flags (`19`/`21` with spurious `_IOUNGETC`) made first `getchar` return NUL.
- Hybrid clib lists must **not** pull full newlib fcntl/stdio/threads.
- Build: classic `<stdio.h>` must win include order (`-I…/include` **before** `_DEVELOPMENT/common`) when the hybrid needs classic `stdin`/`stdout` objects.

### Cooked line input: newlib vs classic (general)

| World | Line API | Who echoes / edits |
|-------|----------|--------------------|
| **Newlib** | POSIX **`getline` / `getdelim`** | **console_01** (line mode, echo, BS, CR/LF cook) via tied oterm |
| **Classic** | **No `getline`** | **`fgets` on stdin → `fgets_cons`** (echo, DEL, optional soft cursor) |
| **Classic raw** | `fgetc` / `fgetc_cons` | **No** line editor — app must implement if needed |

**Rules of thumb**

1. **`getline` is newlib-only.** Never expect it on 8080/8085 classic products.
2. **One cook layer only.** If the driver/`fgets_cons` already echoes, do **not** also echo in app code (double echo).
3. Hybrid CRTs that only bind `fgetc_cons`/`fputc_cons` are **raw**. App-level line readers (e.g. shell `ya_getline`) are compensating for classic, not for the CPU.
4. Prefer **`fgets` / `fgets_cons`** on classic instead of reimplementing line edit. On serial targets, disable soft cursor if needed (`CLIB_DISABLE_FGETS_CURSOR=1` — already set for `rc2014-8085`).
5. Align dual-CPU apps (Z80 newlib + 8085 classic) at a **single call site** with `#ifdef`, not by linking newlib stdio into 8085 images.

### Dual-port FILE* vs classic `ttyin` macros

| | Newlib CRT | Classic hybrid (e.g. `uart85`) |
|--|------------|--------------------------------|
| Second port | Real drivers: `m4_rc_01_input_uartb(_ttyin, …)` etc. | Often **only** stdin/out/err → primary UART/ACIA |
| `ttyin` / `ttyout` in headers | `extern FILE *` | Classic macros → **`_sgoioblk[3]`…** slots |
| Meaning | Instantiated streams | **Declaration/slots ≠ working UARTB console** |

`fgetc` on classic special-cases **stdin** → `fgetc_cons`. Assigning `input = ttyin` does **not** create a second cooked port unless the CRT initialises that slot and a driver path exists. For dual-port on hybrid: either an **active-console** global in `fgetc_cons`, or real second-stream CRT work — do not copy newlib’s `input = ttyin` pattern blindly.

### CP/M IOBYTE seeds (firmware shells)

Shell may seed **`bios_iobyte`** before handing off to CCP; BIOS copies it to page-0 IOBYTE.

- CON is **low 2 bits** (CRT vs TTY, etc.).
- Hardware-specific high bits (e.g. 8085 module **LST → SOD**) may require seeds like **`0x81` / `0x80`**, not bare `1` / `0`. Match the BIOS `list`/`const` decode, not “Z80 values”.

---

## Classic call decoration

The header decides the convention. `defc` publishes the C name. Put the core and each preamble in their own files (see below). The worked example is `pow` in `include/math/math_am9511.h` (included from `include/math.h` when `__MATH_AM9511`). There is no `include/am9511.h`.

### Which decoration

| Arguments | Decoration on the root the call uses | Example |
|-----------|--------------------------------------|---------|
| One argument, at most 4 bytes (char, int, long, 32-bit float, any pointer) | `__z88dk_fastcall`. The value arrives in DEHL (low byte in L). A pointer arrives in HL. | `sin(double_t)` in `math_am9511.h` is fastcall on the plain name. `strlen` uses `strlen_fastcall` plus `#define strlen(x) strlen_fastcall(x)`. |
| Two or more arguments | `__z88dk_callee`, and keep a plain caller-cleanup prototype beside it. `#define` the plain name to the callee. | `pow` below. |
| One argument wider than 4 bytes (6-byte genmath `double`, `long long` by value, a struct by value) | No fastcall. Callee is still right when something must pop a stack slot. | `include/math/math_genmath.h` leaves `sin` undecorated. `FLOAT.DOC`: each genmath number is 6 bytes. |
| No arguments, or a variadic function | Neither. | |

The return register does not choose. Fastcall and callee both return in L, HL, or DEHL. A void one-argument function is still fastcall.

Game Boy SDCC: `include/sys/compiler.h` defines `__z88dk_fastcall` empty when `__SDCC && __GBZ80`. Do not put a fastcall macro on that path. Callee stays.

`__STDC_ABI_ONLY` (clang, `__XCC`, `__X80CC`) means the `#define` to `*_fastcall` / `*_callee` is omitted, as `string.h` and `math_math32.h` do. The plain prototype remains.

### `pow`, both compilers

sccz80 (`math_am9511.h` 56–58):

    extern double_t __LIB__ pow(double_t x,double_t y) __smallc;
    extern double_t __LIB__ pow_callee(double_t x,double_t y) __smallc __z88dk_callee;
    #define pow(a,b) pow_callee(a,b)

SDCC (134–136): the same two prototypes and the same `#define`. The SDCC callee is `__z88dk_callee` without `__smallc` (right to left). sccz80 adds `__LIB__` and `__smallc` (left to right). A written call is the callee. The undecorated `pow` stays caller-cleanup so a function pointer can use it.

A one-argument function in that header is fastcall on the plain declaration (`sin`, line 37 and line 115). Use a `*_fastcall` suffix plus a `#define` when the plain symbol must remain a stack entry for `&name` (`string.h` `strlen`, `math_math32.h` `sin`). math32's classic stack bridge versus `sin_fastcall` is `library-math32`. Half-float `defc sinf16 = _m16_sinf` is `library-math16`.

### Preamble and `defc`

The core exports two labels. `asm_am9511_pow` expects the right-hand float in DEHL and the left on the stack. `asm_am9511_pow_callee` pops the left float and joins.

Each compiler has its own preamble, and the `.lst` selects it:

| List | Preamble | defc |
|------|----------|------|
| `am9511_sccz80.lst` / `newlibfiles_sccz80.lst` | `cam32_sccz80_pow.asm`, `cam32_sccz80_pow_callee.asm` | `lam32/c/sccz80/pow.asm`: `defc pow = cam32_sccz80_pow` |
| `am9511_sdcc.lst` / newlib `am32_sdcc.lst` | `cam32_sdcc_pow.asm`, `cam32_sdcc_pow_callee.asm` | `lam32/c/sdcc/pow.asm`: `defc _pow = cam32_sdcc_pow` |

`IF __CLASSIC` in the sccz80 alias file adds `defc _pow_callee = pow_callee` (`lam32/c/sccz80/pow_callee.asm` 10–12). That file has no `___pow_callee`. The three-underscore clang bridge is on the string objects (`libsrc/string/c/sccz80/strlen_fastcall.asm` 20–23: `defc ___strlen_fastcall = strlen_fastcall`). Classic products are assembled `-D__CLASSIC` (`am9511/Makefile`). Newlib sccz80 and newlib SDCC are different lists (`am9511_sccz80.lst` versus `am9511_sdcc_ix.lst`), same split as `string_sccz80.lst` versus `string_sdcc_ix.lst`.

Compiler-generated operators (`l_f32_add`, `___fsadd`, `__fadd`) are not declared in the header. sccz80's `l_f32_add` is `defc`'d to the callee preamble. They are not fastcall roots.

### Underscore

The header spells `pow` and `pow_callee`. It does not spell `_pow`.

- `__LIB__` on sccz80 and 80cc strips the leading underscore (`dopref` / `ir_sym_prefix`). The asm public name is the C name.
- SDCC always emits one underscore. The classic object supplies `defc _pow_callee = pow_callee`.
- The classic clang bridge is three underscores where the object publishes it (`defc ___strlen_fastcall = strlen_fastcall`, under `IF __CLASSIC`). `lam32/c/sccz80/pow_callee.asm` does not publish `___pow_callee`.
- `__z88dk_sdccdecl` is a real sccz80/80cc convention and an empty macro on SDCC (`compiler.h` line 41). The `pow` header does not use it. The ten classic declarations are under `include/arch/`: `AsmCall` (`arch/z80.h`), `subcpu_7508` (`arch/px8.h`), plus `DosCall`, `BiosCall`, and six `Unapi*` functions in `arch/msx/asm.h`.

`__LIB__`, `__z88dk_fastcall`, and `__z88dk_callee` are empty for the IDE and, except `__LLVMZ80`, empty for clang. On sccz80, SDCC, and 80cc they are keywords. See `include/sys/compiler.h`.

### Classic SDCC uses the smallc entry

When SDCC compiles against the classic library, the prototype carries `__smallc`. SDCC then pushes the arguments left to right. The call uses the smallc preamble. The undecorated name and the `_name` spelling are that same preamble.

`memopd` and `_memopd` are one caller-cleanup entry (`libsrc/classic/string/memopd.asm` lines 3–8). `memopd_callee` and `_memopd_callee` are one callee entry (`memopd_callee.asm` lines 6–13).

`include/sys/proto.h` gives sccz80 and SDCC the same argument order. `__ZPROTO2` is lines 26–29. `__ZPROTO3` is lines 40–43. `__ZPROTO4` is lines 67–70. The sccz80 line has `__LIB__` and `__smallc`. The SDCC line has `__smallc` and no `__LIB__`. The callee prototype and the `#define` sit beside the plain name for both compilers (`include/string.h` `strtok`, lines 383–386). `memopd` is that shape written out (lines 422–425). It is not a `__ZPROTO` line.

Do not add a right-to-left preamble for a new classic library function. Do not put `__z88dk_sdccdecl` on a classic library prototype. That name is an empty macro on SDCC (`include/sys/compiler.h` line 41, also clang, `__XCC`, and `__X80CC`). It is a real convention on sccz80 and 80cc. `libsrc/classic/` has no `__z88dk_sdccdecl`. The classic header uses are the ten names under `include/arch/` listed above.

The am9511 SDCC list is the float exception in the table above (`cam32_sdcc_pow`). A new classic function follows `memopd`.

### Separate the preamble files

The linker includes a whole library module when one public name matches. One asm file is one module. Put the core, the caller-cleanup preamble, and the callee preamble in distinct files. An unused preamble then stays out of the link.

`memopd.asm` is only the caller-cleanup preamble. `memopd_callee.asm` holds the callee preamble and `asm_memopd`. A caller-cleanup link still pulls those callee bytes.

Publish each C name from its own `defc` file. `libsrc/math/float/am9511/lam32/c/sccz80/pow.asm` is `defc pow = cam32_sccz80_pow` (lines 2–6). `libsrc/math/float/math32/lm32/c/sccz80/pow.asm` is `defc pow = cm32_sccz80_pow` (lines 2–6) and `defc _pow = pow` (lines 10–11). `cam32_sccz80_pow.asm` is only the preamble (lines 4–12). It jumps to `asm_am9511_pow`.

A preamble that shares the body file links into every consumer of the body. This split is finer than one major function per file in `style-libsrc-layout`. That rule allows callee glue in the core file. Classic asm keeps each preamble in its own file.

## Agent rules

1. Classic **8080/8085** images must never pull newlib objects (Z80 opcodes / conventions).
2. Isolation is **list ownership** (`*.lst`), never broad globs over mixed trees.
3. Line input: **`fgets` → `fgets_cons`**; no `getline`.
4. Runtime: `libsrc/l/sccz80/7-8085/`, `8-8080/`, `8-gbz80/`, … → crt0 libs in `lib/clibs/`.
5. Call decoration: header chooses fastcall or callee; see Classic call decoration.

## Related

- Newlib world: `library-newlib`
- Layout and CRT sections: `style-libsrc-layout`
- Targets: `target-cpm`, `target-rc2014`; host TIMER / suites use `+test`
