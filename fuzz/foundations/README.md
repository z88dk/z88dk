# Fuzz foundations

Build and run the classic `+test` compiler matrix for Z80, 8080, and 8085. Sibling blocks call the two scripts below. The stdout contract is stable.

Programs under test use fixed-width unsigned arithmetic, print one checksum with `printf("%08lx\n", (unsigned long)value)`, and return 0.

## Prerequisites

A fresh tree has no submodule sources, no `src/config.h`, and no classic libraries. Run these commands from the z88dk root, in this order. `git archive` does not contain the submodule trees. A clone does, after the first command.

Initialize the submodules this build compiles:

```bash
git submodule update --init ext/regex ext/optparse ext/uthash ext/lua
```

`ext/regex`, `ext/optparse`, and `ext/uthash` are required to compile z80asm and the compilers. `ext/lua` is required when `build-asan.sh` builds ticks.

Generate `src/config.h`. The top-level Makefile writes it. If that file is absent, `build-asan.sh` writes a shadow header under `build-asan/work` and does not create `src/config.h`. The library commands below use the Makefile header.

```bash
make src/config.h
```

Build the unsanitized tools the library makefiles invoke by name, then the classic libraries the matrix and the stage reproducers link. `zcc` reads `ZCCCFG`. `libsrc` runs `z88dk-z80asm` and `zcc` from `PATH`. `make bin/z88dk-z80asm` installs `lib/z88dk-z80asm.lib`.

Build one library target per `make`, with `-j1`. These targets share object directories. A parallel `make` can create `obj/<cpu>` before the recipe that adds `cimpl`, and `zcc` then stops with `Couldn't copy output file`.

```bash
export ZCCCFG="$PWD/lib/config"
export PATH="$PWD/bin:$PATH"
make -j"$(nproc)" bin/zcc bin/z88dk-z80asm bin/z88dk-ucpp bin/z88dk-sccz80 bin/z88dk-copt bin/z88dk-zpragma
for lib in test_clib.lib test8080_clib.lib test8085_clib.lib z80_crt0.lib 8080_crt0.lib 8085_crt0.lib z80_clib.lib ndos.lib; do
  make -C libsrc -j1 "$lib"
done
make -C libsrc install
```

`make -C libsrc install` copies those libraries flat into `lib/clibs/`. `test_clib.lib`, `test8080_clib.lib`, `test8085_clib.lib`, and the three `crt0` libraries are the `+test` matrix. `z80_clib.lib` and `ndos.lib` are the classic `+z80` libraries the stage reproducers link. `lib/config/test.cfg` also names `lib/clibs/z80`, `lib/clibs/8080`, and `lib/clibs/8085`. The link finds the flat files through the default `-L` path `lib/clibs`.

Then build the sanitizer tools and run the smoke test.

## Build the sanitizer tools

From the z88dk root:

```bash
fuzz/foundations/build-asan.sh
```

`fuzz/foundations/build-asan.sh clean` removes the build directory.

Binaries land in `fuzz/foundations/build-asan/bin/` (gitignored):

| Binary | Role |
| --- | --- |
| `zcc` | Driver. Invoke this absolute path. |
| `z88dk-ucpp` | Preprocessor. This tree has no `zpp` target; `zcc` runs `z88dk-ucpp`. |
| `z88dk-sccz80` | sccz80 |
| `z88dk-80cc` | 80cc, built when `src/80cc` is present |
| `z88dk-copt` | Peephole optimiser |
| `z88dk-z80asm` | Assembler and linker. `z80asm` is the same binary. |
| `z88dk-zpragma` | Pragma pass. `zcc` runs it from the same directory as itself. |

Compiler and link lines add:

```text
-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined
```

The script checks that each binary runs and exits 0. `zcc --version` and `z88dk-z80asm` with no arguments exit 0. `z88dk-ucpp` preprocesses a one-line file. `z88dk-copt` and `z88dk-zpragma` read empty stdin. `sccz80` and `80cc` compile that file with `--c1mode`. Their `-h` pages exit 1.

### How this follows the tree build

The top-level `Makefile` builds each tool with `make -C src/<tool> PREFIX=<tree> install`. Those Makefiles write `.o` files next to the sources. This script mirrors the needed sources under `fuzz/foundations/build-asan/work/` (symlinks for files, real directories for objects) and runs the same Makefiles there. `src/` is left unchanged.

Deviations:

- Sanitizer flags are exported in the environment. `CFLAGS=` on the `make` command line is an override, and these Makefiles append with `+=`, which does not change a command-line variable. A command-line `CFLAGS` drops `-DSTAND_ALONE` from ucpp, and the link then has no `main`.
- `z80asm` is the executable only, built with `OPT=-O1`. `make install` in `src/z80asm` also rebuilds `z88dk-z80asm.lib` and can copy that library into `ZCCCFG`. The harness links the classic libraries from the prerequisites above.
- `src/z80asm` compiles C++ with `-Werror`. gcc 15 plus the sanitizers warns in libstdc++ `<regex>` (`-Wmaybe-uninitialized`). The script's `build-asan/cxx-wrap` is `g++` with `-Wno-error` appended, so that warning stays a warning. `-pedantic-errors` is unchanged. Re-running the script keeps `build-asan/work`. sccz80 and z80asm objects are deleted on each run so their extra sanitizer flags are compiled in. The other tools rebuild only stale objects. `build-asan.sh clean` starts over.
- sccz80 is compiled with `-fno-sanitize-address-use-after-scope`. `dodeclare2` reads a nested `DeclSpecs` after that object is out of scope (`reject_inline_on_object` in `declparse.c`), and AddressSanitizer reports it on every function definition. Heap AddressSanitizer and UndefinedBehaviorSanitizer stay enabled. The other tools keep stack-use-after-scope.
- z80asm is compiled with `-fno-sanitize=alignment,nonnull-attribute`. `DEF_CLASS` allocates with `m_new`, those pointers are 4-byte aligned, and UndefinedBehaviorSanitizer reports a misaligned `Section1` on every assembly. An empty section also calls `fwrite` with a null buffer and a zero count (`xfwrite` in `fileutil.c`), which the `nonnull` attribute rejects. AddressSanitizer and the other undefined checks stay enabled. Without these two suppressions the assembler aborts before it writes an object file.
- `z88dk-zpragma` is part of the pipeline. `zcc` prefixes the compiler, preprocessor, copt, and zpragma names with the directory that contains `zcc`. The link step runs the bare name `z88dk-z80asm`, and the shell searches `PATH`. `harness.sh` puts `build-asan/bin` on `PATH` before `zcc` runs, so the documented smoke test does not need that directory exported. `m4` stays the system binary.

`zcc` takes its install root from `ZCCCFG` (`lib/config` → the checkout root two levels up) and takes its tool directory from `argv[0]` when that path is a real directory. The run scripts set `ZCCCFG` to this checkout's `lib/config` and call `build-asan/bin/zcc` by absolute path.

Runtime options (set by the run scripts):

```text
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1
UBSAN_OPTIONS=halt_on_error=1:abort_on_error=1:print_stacktrace=1
```

A leak report at process exit is ignored. An AddressSanitizer or UndefinedBehaviorSanitizer abort is `CRASH`.

## Run one configuration

```bash
fuzz/foundations/run-one.sh path/to/prog.c sccz80
```

Stdout is one token: a lowercase hex checksum, `CRASH`, or `TIMEOUT`. Diagnostics stay on stderr. Exit 0 means a token was printed. Exit 2 means the harness failed (unknown config name, or `build-asan.sh` has not been run).

`configs.txt` is `name<TAB>zcc-arguments`, one configuration per line. `#` lines are comments. The script appends `-o` and the source path. Edit the file to change flags. The default names are `sccz80`, `sccz80-speed`, `sccz80-size`, `80cc`, `80cc-speed`, `sccz80-8080`, `sccz80-8085`, `80cc-8080`, and `80cc-8085`.

Compilation uses a private temporary directory (`zcc_opt.def` is per directory). `FUZZ_KEEP_TMP=1` leaves that directory in place and prints its path on stderr. A compile that exits non-zero, or that runs longer than 180 seconds, prints `CRASH`.

## Ticks

`+test` is the classic target. The default clib is Z80. `-clib=8080` and `-clib=8085` are the same target with those CPUs. `fputc_cons` issues `SYSCALL` / `CMD_PRINTCHAR`. Ticks writes that character to its own stdout. No `-iochar` port is required.

The run scripts prefer, in order: `FUZZ_TICKS`, this checkout's `bin/z88dk-ticks`, `build-asan/bin/z88dk-ticks`, then `z88dk-ticks` on `PATH`. A fresh tree has no `bin/z88dk-ticks`. If none of those exist, `build-asan.sh` builds `src/ticks` into `build-asan/bin` without sanitizers (a sanitizer abort inside the emulator would look like a bad program). That build needs `ext/lua`.

Invocation. The CPU flag matches the configuration: an explicit `-m<cpu>` in the zcc arguments is copied; otherwise `-clib=8080` selects `-m8080`, `-clib=8085` selects `-m8085`, and every other row uses `-mz80`.

```text
bin/z88dk-ticks -mz80 -counter 1000000000000 prog.bin
bin/z88dk-ticks -m8080 -counter 1000000000000 prog.bin
bin/z88dk-ticks -m8085 -counter 1000000000000 prog.bin
```

The CPU flag is before the binary. `-counter` is `1e12` so a long program hits the 10 second wall clock (`timeout -k 2 10`) instead of the default `100000000` T-state cap. A cap stop prints a partial checksum and is reported as `TIMEOUT`. `timeout` status 124 or 137 is `TIMEOUT`.

On a normal exit this ticks prints a blank line and `Ticks: N` from `cmd_exit`. `-no-cycles` does not suppress that footer. `run-one.sh` removes it and keeps the last remaining line when that line is hex.

## Matrix

```bash
fuzz/foundations/run-diff.sh path/to/prog.c
```

Stdout, one line per `configs.txt` row, in file order:

```text
CONFIG sccz80 CHECKSUM 41710290
CONFIG sccz80-speed CHECKSUM 41710290
CONFIG sccz80-size CHECKSUM 41710290
CONFIG 80cc CHECKSUM 41710290
CONFIG 80cc-speed CHECKSUM 41710290
CONFIG sccz80-8080 CHECKSUM 41710290
CONFIG sccz80-8085 CHECKSUM 41710290
CONFIG 80cc-8080 CHECKSUM 41710290
CONFIG 80cc-8085 CHECKSUM 41710290
```

Exit 0 when every row ran and every token is the same hex checksum. Exit 1 when every row ran and every token is `CRASH`, or every token is `TIMEOUT`. Identical crash tokens are not a pass: a missing assembler or a missing library looks like that, and the script writes the reason on stderr. Exit 3 when every row ran and any token differs, including one `CRASH` among checksums. Exit 2 when the harness fails. Stdout is only the `CONFIG` lines in every case.

Default rows. Z80 rows are `+test -vn`. 8080 and 8085 rows add `-clib=8080` or `-clib=8085`, which this `test.cfg` expands to `-m8080` / `-m8085` plus the matching classic library.

| Name | Extra `zcc` arguments |
| --- | --- |
| `sccz80` | `-compiler=sccz80` |
| `sccz80-speed` | `-compiler=sccz80 --opt-code-speed` |
| `sccz80-size` | `-compiler=sccz80 --opt-code-size` |
| `80cc` | `-compiler=80cc` |
| `80cc-speed` | `-compiler=80cc --opt-code-speed` |
| `sccz80-8080` | `-clib=8080 -compiler=sccz80` |
| `sccz80-8085` | `-clib=8085 -compiler=sccz80` |
| `80cc-8080` | `-clib=8080 -compiler=80cc` |
| `80cc-8085` | `-clib=8085 -compiler=80cc` |

`zcc +test --help` accepts `-compiler=sccz80`, `-compiler=80cc`, `--opt-code-speed`, `--opt-code-size`, and `-clib`. `z88dk-80cc -h` accepts `-m8080` and `-m8085`, and `zcc -clib=8080` / `-clib=8085` forwards those. No substitution was required for the 8080 or 8085 rows. `sccz80-size` is a duplicate of the default `sccz80` row, not a distinct optimisation test. `--opt-code-size` is marked "sdcc only". With `-compiler=sccz80`, `zcc` accepts the flag and does not pass it to sccz80, which has no matching option, so `sccz80` and `sccz80-size` compile the same program. With `-compiler=80cc`, `zcc` does forward `--opt-code-size`; that row is not in the default matrix. `--opt-code-speed` on 80cc is accepted and does not change 80cc codegen. The Z80 opt rows stay so a crash or a future codegen change shows up as a different token. The 8080 and 8085 rows are the default optimisation only.

## Seeds

`fuzz/foundations/seeds/` holds five programs. Each must print the same checksum on every matrix row.

| Seed | What it exercises |
| --- | --- |
| `arith.c` | `uint32_t` and `uint64_t` add, multiply, divide, shift |
| `alias.c` | `memcpy` and an `unsigned char` member of a union |
| `induction.c` | Nested loops and an induction variable |
| `switch.c` | A switch whose case labels cover contiguous ranges |
| `fnptr.c` | Calls through function pointers |

`switch.c` uses consecutive `case` labels. sccz80 rejects the GNU form `case lo ... hi` (it parses `...` as a member operator).

Smoke test, after the prerequisites and `build-asan.sh`:

```bash
for s in fuzz/foundations/seeds/*.c; do
  fuzz/foundations/run-diff.sh "$s" || echo "FAIL $s"
done
```

Each command exits 0. `harness.sh` puts `build-asan/bin` on `PATH`. A run whose every row is `CRASH` or `TIMEOUT` exits 1.

## Sibling blocks

Build once with `fuzz/foundations/build-asan.sh`. Then, from the z88dk root:

```bash
fuzz/foundations/run-one.sh path/to/prog.c sccz80
fuzz/foundations/run-diff.sh path/to/prog.c
```

`run-one.sh` takes a source path and a name from `fuzz/foundations/configs.txt`. Its stdout is one token: lowercase hex, `CRASH`, or `TIMEOUT`. Exit 0 means that token was printed. Exit 2 means the name is unknown or the sanitizer build is missing.

`run-diff.sh` takes a source path, runs every row in `configs.txt`, and writes one line per row:

```text
CONFIG <name> CHECKSUM <hex|CRASH|TIMEOUT>
```

Exit 0 when every row ran and the tokens are one hex checksum. Exit 1 when every row is `CRASH` or every row is `TIMEOUT`. Exit 3 when every row ran and any token differs. Exit 2 when the harness fails. Edit `configs.txt` to change flags. Do not parse the shell scripts.

## Limits

- The matrix is classic `+test` for Z80, 8080, and 8085. Other targets are out of scope.
- `lib/config/test.cfg` adds `-L` paths `lib/clibs/8080` and `lib/clibs/8085`. The libraries from the prerequisites are installed flat in `lib/clibs/` (`test8080_clib.lib`, `test8085_clib.lib`, and the crt0 libraries). The default link path is `lib/clibs`, so the link resolves them. A tree that has not built those libraries cannot run the rows: `run-diff.sh` then prints `CRASH` on every row and exits 1.
- The program's stdout must be one hex line. Any other last line is `CRASH`.
- A compiler run longer than 180 seconds is `CRASH`. The 10 second limit applies to ticks.
- AddressSanitizer leak detection is off.
- The z80asm runtime library is `lib/z88dk-z80asm.lib` from `make bin/z88dk-z80asm` in the prerequisites. A fresh tree does not contain it. The 8080 and 8085 rows need it for helpers such as `__z80asm__adc_hl_bc`.
- `m4` is the system binary. `zcc` does not prefix `m4` with its tool directory.
