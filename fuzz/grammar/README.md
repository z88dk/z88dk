# Grammar differential fuzz

This directory is block 2 of the sccz80 fuzz campaign. It builds C programs from seeds, runs each program on the Z80, 8080, and 8085 rows in `configs.txt`, and records minimized disagreements.

The campaign calls `fuzz/foundations/run-diff.sh` when that file is present. It calls `fuzz/grammar/run-diff.sh` when the foundations file is absent. The stub uses the same command line, the same output lines, and the same exit status: 0 for one shared hex checksum, 1 when every row is `CRASH` or `TIMEOUT`, and 3 when the tokens differ. Campaign code stays the same when the foundations runner lands.

## Generator

`gen.py` writes one C program from an integer seed. The same seed writes the same source. The stream is xorshift64* in `gen.py`. It does not use the Python `random` module.

Each program prints one checksum line:

```
printf("%08lx\n", (unsigned long)state);
```

Every program contains these parts:

- Nested unsigned expressions, with masks and shifts
- `uint16_t`, `uint32_t`, and `uint64_t` values, joined by casts
- Pointer aliasing through a union and through `memcpy`
- Volatile reads and writes of `g_vol`
- A loop with an induction variable and a multiply by a loop invariant
- A second loop that adds a loop invariant once per trip
- A `switch` with a run of case labels and one fall-through
- A chain of conditional operators
- A call through a function pointer
- Struct members and bit-fields

sccz80 rejects the GNU form `case 1 ... 4`. A range here is a run of ordinary case labels.

## Rules that keep the programs defined

Arithmetic uses `uint32_t` and `uint64_t`. A narrower value is cast to `uint32_t` before an operator.

A shift count is a constant in range, or it is masked with `31u` or `63u`.

Every constant that the generator treats as 32 bits is written `((uint32_t)0x........u)`. On these targets a bare `u` suffix that fits in 16 bits has type unsigned int, not `uint32_t`. A small `1u` or `7u` is used only where the other operand already has a wider type, or as a shift count.

A divisor has the form `(x | 1u)` or `(x | 1ull)`. The divisor is not zero.

Locals and globals are set before a read. Array indexes are masked to the array length.

`memcpy` copies between two distinct objects of equal size. Union stores are full width (`pun.w` or a pointer to it). Narrower members are read only after that store. The generator does not store one byte or one halfword and then read the whole word.

`g_vol` is read or written in its own statement. A bit-field store is masked to the field width.

Loop trip counts are constants from 3 to 8. The programs do not use signed overflow. They do not shift a signed value.

## How to run

Use the z88dk tree that contains this file. Build the pipeline with the foundations `build-asan.sh` recipe and point `Z88DK_FUZZ_BIN` at that `bin` directory. The campaign refuses the worktree `bin/` and refuses a binary older than the compiler sources.

```
export Z88DK_FUZZ_BIN="<fresh-build>/bin"
export Z88DK_FUZZ_WORK="<campaign-work-dir>"
export ZCCCFG="<z88dk>/lib/config"
```

`Z88DK_FUZZ_WORK` defaults to `fuzz/grammar/work`, which is gitignored. The full minimized set is written there, not into the tree.

Batch 1 uses seeds 0 through 249. The next batch uses the next 250 seeds.

```
python3 fuzz/grammar/campaign.py --batch 1
```

Run from batch 2 through batch 8:

```
python3 fuzz/grammar/campaign.py --from-batch 2 --to-batch 8
```

Write one program:

```
python3 fuzz/grammar/gen.py --seed 17
```

Check ledger seeds against the stored source hashes:

```
python3 fuzz/grammar/gen.py --verify-ledger fuzz/grammar/ledger.json
```

Run the stub oracle on one file:

```
fuzz/grammar/run-diff.sh path/to/prog.c
```

The stub prints one `CONFIG <name> CHECKSUM <hex|CRASH|TIMEOUT>` line for each row in `configs.txt`. Exit status is 3 when those checksum tokens differ. Exit status is 0 when every token is equal. Exit status is 2 when the C file is missing.

Each row is `name|zcc flags|ticks cpu flag`. The compile line is `zcc +test <flags>` with a 180s limit. The run line is `z88dk-ticks <cpu flag> -counter 1000000000000` with a 10s wall-clock limit. The CPU flag comes before the binary. The counter sits above that window, so a hang is `TIMEOUT`.

Z80 rows:

- `sccz80-default` uses `-mz80`
- `sccz80-speed` adds `--opt-code-speed`
- `sccz80-size` adds `--opt-code-size`
- `80cc-default`
- `80cc-speed` adds `--opt-code-speed`

8080 rows use `-clib=8080` and `z88dk-ticks -m8080`:

- `sccz80-8080`
- `80cc-8080`

8085 rows use `-clib=8085` and `z88dk-ticks -m8085`:

- `sccz80-8085`
- `80cc-8085`

`zcc` accepts `--opt-code-size`. On the classic sccz80 path the flag does not select a different peephole file. The configuration is still compiled and run.

The minimizer deletes one marked statement at a time. It keeps a deletion when the two configurations that disagree still disagree. The checksum hex may change. A crash stays a crash. A timeout stays a timeout. Hex constants are folded only between the region markers. A 32-bit constant stays inside a `uint32_t` cast. An `ull` constant stays `ull`.

Host gcc `-fsanitize=undefined` does not model a 16-bit int. `screen.py` is that model: it rejects a one-byte or halfword union store, an uncast hex `u` constant, and a shift whose count is not masked and is not in range for the left operand's width. The campaign runs that screen and then host UBSan. Each batch line in the ledger records `git` HEAD, the sha256 of `zcc`, `z88dk-sccz80`, and `z88dk-80cc`, and the config list. It does not record a host path.

Check the generator fixes:

```
python3 fuzz/grammar/regress.py
python3 fuzz/grammar/gen.py --self-test
```

`regress.py` checks the generator with no toolchain. Set `Z88DK_FUZZ_BIN` to a fresh build to also compile the 32-bit shift probe. That probe runs `z88dk-ticks` from `FUZZ_TICKS`, then `fuzz/foundations/build-asan/bin/z88dk-ticks`, then `bin/z88dk-ticks`, then `PATH`. If none of those exist, the probe is skipped and the generator checks still pass.

## Resume

Read `Batches complete` in the counts below. The next batch number is one higher. Completed rows in `ledger.json` are kept. A seed that is already in the ledger is not added a second time.

```
python3 fuzz/grammar/campaign.py --from-batch N --to-batch 8
```

## Previous claim and corrected counts

The first grammar run, on the prebuilt tools recorded as commit `903066dfed`, reported 920 disagreements and 919 exact-source rows. That run called each minimized program a distinct issue. One extra seed matched an existing source. Those two numbers are not a root-cause count.

Seeds 0 through 1999 are the same seeds. The generator changes above rewrite the programs, so an origin hash from that first ledger does not match a program from this generator.

| | old claim | this rerun |
| --- | --- | --- |
| Toolchain git | `903066dfed` (prebuilt, 20261226) | `b3e4130f79` (includes `53b2d12219`) |
| Programs tested | 2000 | 2000 |
| Agree | 1080 | 1994 |
| Disagree (value) | 920 | 5 |
| Crash / hang / host UB | 0 / 0 / 0 | 1 / 0 / 0 |
| Minimized cases | 920 | 6 |
| Disagreements | 920 | 6 |
| Distinct rows | 919 exact-source rows | 4 root-cause groups |

The old 920 disagreements and 919 exact-source rows are not the same kind of count as these three: 6 minimized cases, 6 disagreements, 4 root-cause groups. The generator fixes change the program text where they apply. This toolchain also contains the unsigned 32-bit less-than fix, so the old sccz80 8080/8085 high-bit compare does not reproduce here. A probe of `z < 0xffffffffu` prints `00000001` on all nine configs.

`b3e4130f79` is the cherry-pick of `53b2d12219` (`sccz80: unsigned 32-bit less-than on 8080 calls l_long_ult`) onto the generator fixes.

## Provenance

Each batch row stores one provenance string: git HEAD, sha256 of `zcc`, `z88dk-sccz80`, and `z88dk-80cc`, the nine config names, `sanitizer=yes`, and `oracle=grammar-run-diff`. The string has no host path. The campaign refuses to start when `Z88DK_FUZZ_BIN` is unset, when it is this tree's `bin/`, or when any of those three binaries is older than the compiler sources or has no hash.

| binary | sha256 |
| --- | --- |
| git HEAD | `b3e4130f79ce50f6a22390c1e9689beff76e52e0` |
| zcc | `9b7c7a6bf0d1e288b42f6d50d612381197d87ea5ac5f37c985426b0ce6185ea6` |
| z88dk-sccz80 | `4175ccf42edf8b80d2b7aea9812c79eba336711131ddcd0d26f01a3afce03d1d` |
| z88dk-80cc | `30ec3c2c84eb9ceb4871d888691239316a710dc43861fe37d92e226b1daf2ee1` |

Configs: `sccz80-default`, `sccz80-speed`, `sccz80-size`, `80cc-default`, `80cc-speed`, `sccz80-8080`, `sccz80-8085`, `80cc-8080`, `80cc-8085`.

## How a root-cause group is chosen

A group key has three parts: the compiler/CPU rows whose checksum differs from host gcc, the symptom (`value`, `crash`, or `hang`), and one primary feature of the minimized region. The primary feature is the first hit in this order: high-bit comparison, any comparison, shift, divide, multiply, call, switch, bit-field, union, 64-bit op, memcpy, volatile, loop, bitwise, other. A `<` or `>` that belongs to `<<` or `>>` is a shift, not a comparison. Opt-level rows of one compiler on Z80 share a role. Two minimized programs with the same key are one group even when the source differs. The key can also split one bug when the leftover feature differs, and it can merge two bugs that share a config set and a primary feature.

The corrected comparison test puts these six minimized programs in 4 groups. An earlier pass of this same run grouped a shift with the comparisons, and that pass is not the count below. The batch column uses the corrected signature.

The wrong side is the set of roles that do not match the host checksum. Host gcc is built with `-fsanitize=undefined`. The 16-bit screen runs first.

## Root-cause groups

The wrong side is the set of roles that do not match host gcc. The six minimized programs are `fuzz/grammar/regress/G001.c` through `G006.c`. The generated corpus is not in this branch.

| group | key | cases | seeds | wrong side | host | other checksum | file |
| --- | --- | --- | --- | --- | --- | --- | --- |
| R01 | sccz80-8080,sccz80-8085 / value / rel | 2 | 8, 1473 | sccz80 on 8080 and 8085 | `01483cf9` / `dc38820e` | `00483cf9` / `dc37820e` | `regress/G001.c`, `regress/G006.c` |
| R02 | sccz80-8080,sccz80-8085 / value / shift | 2 | 480, 482 | sccz80 on 8080 and 8085 | `461f9a91` / `c3bf2613` | `46009a91` / `c2bf2613` | `regress/G002.c`, `regress/G003.c` |
| R03 | 80cc-z80,80cc-8080,80cc-8085 / crash / wide | 1 | 1010 | 80cc on Z80, 8080, and 8085 | `000003f2` | compile abort | `regress/G004.c` |
| R04 | sccz80-z80 split, sccz80-8080, sccz80-8085 / value / shift | 1 | 1180 | sccz80 default, size, 8080, 8085 | `886c54bd` | `886c54bc` | `regress/G005.c` |

The first two groups fail the same configs. They are separate signatures because one minimized region still has a comparison and the other does not. They may still be one sccz80 8080/8085 bug. Z80 sccz80 and every 80cc row match the host on those four seeds.

Seed 1180 is the split. `sccz80-speed` matches the host. `sccz80-default` and `sccz80-size` print `886c54bc`, and so do sccz80 on 8080 and 8085. Every 80cc row matches the host.

Seed 1010 is not a bad target checksum. 80cc aborts in `try_simplify_binop` (`src/80cc/ast_opt.c`) while folding an unsigned 64-bit add as a signed `long`. UBSan reports a signed overflow and the compile does not produce a binary. sccz80 matches the host. The minimized statement does not feed `printf`:

```
w64 = (0x369adb3dce1da7c9ull + (w64 - 0xa7bedf9c89f6aba8ull));
```

## Current counts

<!-- counts -->
Batches complete: 8
Programs tested: 2000
Agree: 1994
Disagree: 5
Crash: 1
Hang: 0
Host UB rejected: 0
Runner failures: 0
Minimized cases: 6
Disagreements: 6
Root-cause groups: 4
Z80 executions: 10000
8080 executions: 4000
8085 executions: 4000

Minimized cases, disagreements, and root-cause groups are three different counts.
A root-cause group is one config-pair plus one primary feature. It is not one minimized file.

| batch | tested | agree | disagree | crash | hang | minimized | groups so far |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 250 | 249 | 1 | 0 | 0 | 1 | 1 |
| 2 | 250 | 248 | 2 | 0 | 0 | 2 | 2 |
| 3 | 250 | 250 | 0 | 0 | 0 | 0 | 2 |
| 4 | 250 | 250 | 0 | 0 | 0 | 0 | 2 |
| 5 | 250 | 248 | 1 | 1 | 0 | 2 | 4 |
| 6 | 250 | 249 | 1 | 0 | 0 | 1 | 4 |
| 7 | 250 | 250 | 0 | 0 | 0 | 0 | 4 |
| 8 | 250 | 250 | 0 | 0 | 0 | 0 | 4 |

Toolchain: git=b3e4130f79ce50f6a22390c1e9689beff76e52e0; zcc=9b7c7a6bf0d1e288b42f6d50d612381197d87ea5ac5f37c985426b0ce6185ea6; sccz80=4175ccf42edf8b80d2b7aea9812c79eba336711131ddcd0d26f01a3afce03d1d; 80cc=30ec3c2c84eb9ceb4871d888691239316a710dc43861fe37d92e226b1daf2ee1; configs=sccz80-default,sccz80-speed,sccz80-size,80cc-default,80cc-speed,sccz80-8080,sccz80-8085,80cc-8080,80cc-8085; sanitizer=yes; oracle=grammar-run-diff
CPU coverage: z80, 8080, 8085
<!-- /counts -->
