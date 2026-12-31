# Stage and mutation fuzzing (sccz80 pipeline)

Block 3 of the sccz80 fuzz campaign. This directory owns mutation of C inputs through the full `zcc` pipeline, and mutation of the assembly text that `z88dk-copt` reads. It does not change compiler sources and it does not fix the bugs it finds.

Tools for this block are built by `fuzz/stages/build-asan.sh` into gitignored `fuzz/stages/build-asan/bin`. That build is separate from `fuzz/foundations/build-asan`.

## Tool provenance

Build with `bash fuzz/stages/build-asan.sh` (gcc, `-fsanitize=address,undefined -fno-omit-frame-pointer -g -O1`). The script mirrors sources under `fuzz/stages/build-asan/work` and writes objects only there. It does not write into `src/` or `ext/regex`.

- `zcc`, `z88dk-ucpp`, `z88dk-zpragma`, and `z88dk-copt` use that flag set. AddressSanitizer aborts the process. Undefined-behavior reports are printed and execution continues, except where a tool was linked with `-fno-sanitize-recover=all` (a new report then aborts, which is still a crash).
- `z88dk-sccz80` adds `-fno-sanitize-address-use-after-scope`. With that check left on, AddressSanitizer aborts inside `reject_inline_on_object` (`src/sccz80/declparse.c:65`) on every function definition, including `int main(void)`. That bug is ledgered as baseline S0001. The detector is off only so later stages still run. The same script writes `build-asan/bin/z88dk-sccz80.scope` without that opt-out.
- `z88dk-z80asm` adds `-fno-sanitize=alignment`. The assembler allocator stores a 4-byte header immediately before each object, so types that want 8-byte alignment (`Module1List`, `Section1`, `ByteArray`) are misaligned. With alignment checks left on, a normal assemble prints megabytes of reports and a link of `int main` takes over a second. That bug is ledgered as baseline S0002. The same script writes `build-asan/bin/z88dk-z80asm.align` with alignment checks left on. Reproduce it with `UBSAN_OPTIONS=halt_on_error=1`. That option makes the repro exit. The report itself is a sanitizer finding. Runs of the campaign binary do not emit it.
- The campaign `z88dk-z80asm` still reports a null pointer passed to `fwrite` from `xfwrite` (`src/common/fileutil.c:316`) while writing an object section. It prints twice on `int main` and the link continues. That is baseline S0003, a recoverable UBSan report, not a process abort. Its signature is a baseline, so later runs are not counted again.
- Campaign environment: `ASAN_OPTIONS=abort_on_error=1:halt_on_error=1:detect_leaks=0:symbolize=1` and `UBSAN_OPTIONS=halt_on_error=0:print_stacktrace=1:symbolize=1`. LeakSanitizer is off so a normal exit is not a crash. Input files larger than 64KB are refused. Each compile is killed after 10 seconds.

Invoke `zcc` by its path under `build-asan/bin`. Stored commands expand `$Z88DK_ROOT` to the checkout. `zcc` runs `z88dk-sccz80`, `z88dk-copt`, `z88dk-ucpp`, and `z88dk-zpragma` from that same directory. The link step runs the bare name `z88dk-z80asm`, so a stored command puts `build-asan/bin` on `PATH`. `ZCCCFG` is this checkout's `lib/config`.

## Per-stage commands

Full pipeline (sccz80, `+z80`). Optimisation level, CPU, and `-debug` vary per run. The flag-fuzzing CPU set is exactly `z80`, `z180`, `z80n`, `gbz80`, `8080`, and `8085` (the `-m` spellings `zcc` accepts in `src/zcc/zcc.c`). `8080` and `8085` are in that set on purpose.

| CPU | `zcc` flags |
|-----|-------------|
| `z80`, `z180`, `z80n`, `gbz80` | `-clib=classic -mCPU` |
| `8080` | `-clib=8080 -m8080` (`lib/config/z80.cfg` `CLIB 8080`, which also passes `-m8080` and links `8080_clib`) |
| `8085` | `-clib=8085 -m8085` (`CLIB 8085`, links `8085_clib`) |

Each ledger row names the CPU. About 60 percent of pipeline runs stay on `-mz80` with `-clib=classic`. The other 40 percent draw from the full set above. `+z80 -clib=classic -mz180` and `-mgbz80` often stop in the classic link (`undefined symbol: fputc_cons`). Those runs are assembler-or-linker results. The compiler and the assembler still ran. `8080` and `8085` link with their own libraries.

```
ZCCCFG=$ROOT/lib/config PATH=$BIN:$PATH \
  $BIN/zcc +z80 -compiler=sccz80 -clib=classic -mz80 -O2 \
  prog.c -o prog.bin
```

A verbose `-S` run of that line (system `zcc`, same config) shows the stages `zcc` actually spawns:

```
z88dk-ucpp -iquote. -D__EMBEDDED_Z80 -D__Z80 -D__Z88DK -DSCCZ80 -DSMALL_C \
  -D__SCCZ80 -D__STDC_NO_VLA__=1 -D__STDC_NO_ATOMICS__=1 \
  -D__STDC_NO_COMPLEX__=1 -D__STDC_NO_THREADS__=1 \
  -isystem$ROOT/include prog.c -o prog.i2
z88dk-zpragma -sccz80 -zcc-opt=$TMP/zcc_opt.def < prog.i2 > prog.i
z88dk-sccz80 -ext=opt -mz80 -zcc-opt=$TMP/zcc_opt.def --c1mode \
  -standard-escape-chars prog.i -o prog.opt
z88dk-copt -mz80 -compiler=sccz80 $ROOT/lib/z88dk_intrinsic < prog.opt > prog.op1
z88dk-copt -mz80 -compiler=sccz80 $ROOT/lib/sccz80_rules.2 < prog.op1 > prog.opt
z88dk-copt -mz80 -compiler=sccz80 $ROOT/lib/sccz80_rules.1 < prog.opt > prog.op1
z88dk-copt -mz80 -compiler=sccz80 $ROOT/lib/arch/z80/z80_rules.1 < prog.op1 > prog.asm
z88dk-z80asm -mz80 -b -d -o prog.bin ...libraries... prog.o
```

`-O2` is the `+z80` config default (`lib/config/z80.cfg` `OPTIONS`). Rule order comes from `fill_sccz80_copt_rules` in `src/zcc/zcc.c`:

| `-O` | copt rule files, in order |
|------|---------------------------|
| 0 | `lib/z88dk_intrinsic`, then the CPU rules |
| 1 | intrinsic, `lib/sccz80_rules.1`, CPU rules |
| 2 | intrinsic, `lib/sccz80_rules.2`, `lib/sccz80_rules.1`, CPU rules |
| 3 | intrinsic, rules.2, rules.1, `lib/sccz80_rules.3`, CPU rules |

CPU rule paths used here: `lib/arch/z80/z80_rules.1`, `lib/arch/z180/z180_rules.1`, `lib/arch/z80n/z80n_rules.1`, `lib/arch/gbz80/gbz80_rules.1`, `lib/arch/8080/8080_rules.1`, `lib/arch/8085/8085_rules.1`.

Stage-boundary mode does not call `zcc`. It takes the pre-copt `.opt` assembly (the file `z88dk-sccz80 -ext=opt` writes), mutates that text, runs the copt chain for a chosen `-O` and `-m`, then assembles the module:

```
z88dk-z80asm -mCPU -I$ROOT/lib -o prog.o prog.asm
```

No `-b`: a mutated compilation unit is not a finished program, and the full-pipeline mode is what links. `INCLUDE "z80_crt0.hdr"` resolves through `-I$ROOT/lib`.

## What is fuzzed

C mutations, token-aware (strings and comments left intact): operator swaps, integer constant edits, signedness and width flips, statement duplication or deletion, and brace or parenthesis damage on a small fraction of cases. One to three edits per input.

Assembly mutations: delete or duplicate an instruction, swap `inc`/`dec`, `add`/`sub`, `jp`/`jr`, or `call`/`jp`, retarget or break a jump, or delete a label.

`-O0` through `-O3`, and `-debug` on about 30 percent of runs. CPU selection is the table in "Per-stage commands".

## Campaign commands

From the repo root, with `python3`:

```
python3 fuzz/stages/mutate_run.py collect
python3 fuzz/stages/mutate_run.py batch --mode pipeline --n 500
python3 fuzz/stages/mutate_run.py batch --mode stage --n 500
python3 fuzz/stages/mutate_run.py verify
```

Each `batch` runs 500 inputs (3 compile workers), minimizes any new crash or hang, refreshes `issues.md`, and updates the counts below. State is `fuzz/stages/state/progress.json` (gitignored). Run the same command again to continue the next batch. Stop when `pipeline_tested + stage_tested` reaches 5000. Finish the current batch and minimize before stopping.

Corpus, raw crash dumps, logs, and `build-asan/` are gitignored. Tracked outputs are this file, `issues.md`, `build-asan.sh`, `mutate_run.py`, and `reproducers/`.

## Counts

<!-- COUNTS-START -->
pipeline_tested=3500
stage_tested=1500
tested=5000
clean=1175
reject=3107
asm_or_link=687
crash_events=31
hang_events=0
distinct_issues=4
minimized=4
seeds=1275
seeds_skipped=1365
<!-- COUNTS-END -->

S0001, S0002, and S0003 are baseline seeded findings. `install_known` records them because they fire on an unmutated program. The 5000 mutation inputs did not discover them. S0004 is the only signature the campaign discovered.

`crash_events=31` is the recorded number of fresh sanitizer reports. Those 31 reports are one signature, S0004. S0004 is a recoverable UBSan report (`halt_on_error=0`) on malformed input. The compiler exits 1 on the parse error. It is not 31 process aborts. S0003 is the same class of report: UBSan prints and the link exits 0. S0001 is an AddressSanitizer abort. S0002 is a UBSan alignment report. The stored repro sets `halt_on_error=1`, so that one command exits, and the campaign binary is built with the check disabled.

`distinct_issues=4` counts the four ledger rows. `minimized=4` counts the four stored reproducers. The numbers above are the recorded campaign counts.

## Resume

1. `bash fuzz/stages/build-asan.sh` if `fuzz/stages/build-asan/bin/zcc` is missing. That also writes `z88dk-sccz80.scope` and `z88dk-z80asm.align`.
2. `python3 fuzz/stages/mutate_run.py batch --mode pipeline --n 500` until pipeline_tested is 3500.
3. `python3 fuzz/stages/mutate_run.py batch --mode stage --n 500` until stage_tested is 1500.
4. `python3 fuzz/stages/mutate_run.py verify`.

The counts in this file are the finished campaign. A later batch continues from `fuzz/stages/state/progress.json`. Set `FM_STAGES_INBOX` to a directory of `*.msg` files to hold a new batch; the default path is `fuzz/stages/z88dk-fuzz-stages.inbox` and is ignored when that directory is absent.
