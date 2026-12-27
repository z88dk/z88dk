# Wiki change index

Read this file at the start of a page edit. Add rows when new commits or pull requests land. Do not rescan history for a page that already has a row.

The subject line is a filter. Each "Parsed patch" row below was taken from the diff (`git show` or the pull-request files), not from the commit comment. Procedure: skill `docs-wiki`, heading "Change index".

Index built **2026-10-04**. Added **2026-10-15** through product `origin/master` `2a5638fa37`, then **2026-10-31** through `e0e198e7fa`, then **2026-11-09** through `345d45e220`, then **2026-11-09** through `2d933257ab`, then **2026-12-24** through product `71b52c6ee4` (full `71b52c6ee463ef9ea1875df5bd14c9715cd083d6`). Wiki `origin/master` at the previous cutoff is `5366634`. The wiki clone at the start of this pass is `98deb35` (38 commits after `5366634`). The page sentences from this pass are `b86b73c`. `262d364` renamed `CRT_OPEN_MAX` to `CLIB_OPEN_MAX` on `Platform---CPM`. Wiki clone: `/tmp/z88dk.wiki`. Printf pages: `6a20572`. #3040 page split and `draft:imported` removal: `eaa1cb0`. `draft:verified` removal: `811d405`. Earlier page edits `d9ebfaf` and `a7d0299` stay as recorded below. That clone is shallow. `2137fdf` ("Add some more details.") has no parent here, so its patch was not parsed. Do not treat that subject as a list of facts. The 2026-10-31 page sentences are on the wiki as `8ae3d02`. The 2026-11-09 page sentences are on the wiki as `00b8f10`, `ce7c5ad`, `c2512eb`, `f9a6a2b`, and `5366634`.

#3187 merged as `49678ddd96` and #3186 merged as `8ab2e80f99`. Both size and malloc sentences are already on the wiki as `d9ebfaf`. The rows below from closed issues #29, #1881, and #201 are on the wiki as `a7d0299`, pushed to `origin/master`.

`9576e21668` ("benchmarks - test 80cc updates (30 / 60 days)") is the October 15, 2026 classic 80cc TIMER paste. Wiki commit `1f84392` is on `origin/master`.

| Source | What the patch says | Page |
|--------|---------------------|------|
| `9576e21668` | Classic 80cc TIMER rows for the existing z80 and 8085 lines. Z80 uses the faster of the stack pointer and `-fframe-pointer`. 8085 stays stack-only. No new CPU row. Dhrystone TIMER is not published. Sorting is not on these wiki pages. | `Benchmarks` and `Classic--Maths-Libraries`. Numbers, sizes, dates, and bold cells. Checked `1f84392`. |

## Parsed patch — classic sdcc printf scan

| Source | What the patch says | Page |
|--------|---------------------|------|
| `5215f2081f` (merge `2afaa14410`, PR #3171). Subject: "(zpragma): Re-implement the format string scanning" | `zcc` passes `-autoformat` to zpragma for sdcc only (not ez80clang). zpragma scans printf and scanf string literals and ORs `CRT_printf_format` / `CRT_scanf_format` in that zcc run. Classic CRT uses the mask when `CLIB_OPT_PRINTF` is not set, so a literal `%f`, `%e`, or `%g` links that converter. An explicit `#pragma printf` or `-pragma-define:CLIB_OPT_PRINTF` replaces the scan. A non-literal format is not scanned. `zcc_opt.def` is new for each zcc run, so `zcc -c` then a later link drops the scan. Newlib does not read `CRT_printf_format`. | Corrected in `Math32`, `Classic--Maths-Libraries` (math32 and am9511), `Classic--Pragmas`, `Math16`, `NewLib--Platform--Embedded`. Product readmes: math32, math16, am9511, math48. The newlib clause is replaced by `731173ca7f`. |

The printf rows are on the wiki (`6a20572`). The #3040 rows at the bottom are on the wiki (`eaa1cb0`).

## Rules already decided (#3040)

Read from the issue comments, not from a commit subject.

| Topic | Decision | Checked |
|-------|----------|---------|
| Classic vs newlib on one target page | Separate pages. One comment link only. First pages: `Platform---CPM`, `Platform---Sinclair-ZX-Spectrum` | `eaa1cb0` |
| Reference cards | Not for the wiki. Cfg detail stays in the target skill | `eaa1cb0` on the #3040 pages below |
| "Not the other target" tables | Not for the wiki. One sentence and a link | `eaa1cb0` on those pages |
| Draft HTML comments | Not for the wiki | `draft:imported` removed in `eaa1cb0`. `draft:verified` removed in `811d405` |
| Human sections already on the page | Keep them. Correct stale facts in place | — |

## Skipped (subject and paths are not a target page)

| Source | Why it was left closed |
|--------|------------------------|
| z88dk#3048 | `test/suites/recordbench/recordbench.c` only. Signed/unsigned compare. No platform page |
| z88dk#2155 | `src/ticks/debugger_mi2.c`, `src/ticks/syms.c`. Host debugger. No platform page |
| product `origin/master` `c076f150d2`..`49678ddd96`, except the rows below | 80cc, sccz80, copt, ticks, tests, temporary-path fixes, and merges #3174, #3177, #3178, #3180, #3181, #3182, #3183, #3184. No CLIB default, target cfg, or wiki sentence. |
| `47901a27c1`, `6343d0ef10` | `z88dk-ticks` Z180 state counts. Host emulator. No platform page. |
| `0936a566b0`, `4025e3ca60` | `src/ticks/reltool.c` only. Host tool. |
| `2a5638fa37`..`e0e198e7fa`, except the rows below | 80cc opts (#3194, #3195, #3200, #3212), sccz80 and 80cc constant folding (#3204, #3207, #321, #2440), zsdcc shift peephole (#3213), stdcbench and the other benchmark pastes, ticks help and the debugger (#3179, #3199, #3208, reltool), zx81bas TODO, the zcc `-debug` alias, tests, and agent text. No CLIB default and no wiki sentence. |
| `e0e198e7fa`..`345d45e220`, except the 2026-11-09 rows | sccz80, 80cc, copt, ticks, gdb, dis, debug, zx81bas, agents, changelog, and the Dhrystone readme scores (#3266). No CLIB default and no wiki sentence from those commits. |
| `345d45e220`..`2d933257ab`, except the rows in that section | Agent index commits, the sccz80 C90 changelog line, 80cc #3278, sccz80 declaration specifiers (#3280), appmake, PSGlib, MTX `psg_init`, and z80asm `UNDEFINE`. No page states the old behaviour. |

## Parsed patches — wiki commits already applied

These commits **are** the wiki text. Do not add a second sentence from the subject. A later product commit must be parsed the same way before you change the sentence. Where the subject names one machine, the diff edits others. The hunk wins.

| Source | What the patch says | Page |
|--------|---------------------|------|
| `7f97a28` | v2.5 `-lm` is math32 on the overview pages, with `-lmz` and target exceptions named in `Classic--Maths-Libraries`, `Newlib-Overview`, `Tool---zcc`, `Math32`, `Math16`, `maths` | those pages, not a new target paragraph |
| `242620c` | `+zx`: `-lm` is math32. ROM calculator is `-lmz` → `mzx` (same as `-lmzx`). `-lmzx_tiny` stays the small ROM library. 6-byte is `--genmath` or `--math48` | `Platform---Sinclair-ZX-Spectrum` floating-point sentences. Already on the page |
| `242620c` | `+zx81`: `-lm` is `genmath_zx81`, not math32. The ROM interrupt does not save AF'. `-lmz` is ROM `m81` (same as `-lm81`). The examples were swapped to match | `Platform---Sinclair-ZX81`. Do not "correct" this to math32 from the 8080-family subject |
| `242620c` | `+lambda`: `-lm` is `genmath_zx81` for the same AF' reason. The old `-lmlambda` example is now `-lmz` (`mlambda_tiny`). `-lmlambda` remains the larger ROM name | `Platform---Lambda` |
| `242620c` | `+cpm -clib=8080` and `-clib=8085`: `-lm` is `math32_8080` / `math32_8085`. `--math-mbf32` is `mbf32_*`. The smoke table row changed from `--math32` to `-lm` | `Platform---CPM` Quick Start and the smoke table. Keep the fact. The smoke table itself is still agent scaffolding (#3040) |
| `242620c` | Same `-lm` / `--math-mbf32` sentence for 8080 or 8085 on Altair 8800, Alphatronic P2, Corvette, DAI (`--math-dai32` and `--math-am9511` stay), Krokha, Lviv, Mikro-80, PMD-85, Radio-86, Sol-20, Specialist, Vector-06C, M100 (`math32_8085`), Micro8085, Game Boy (`math32_gbz80`), Sanyo `mbc2000` (`-clib=8080`, not 8085) | that machine's page. One sentence. Already inserted |
| `242620c` | `+cpc` and `+z88`: `-lm` is math32. `-lmz` is `cpc_math` or `z88_math`. `+ts2068`: `-lmz` is `m2068` | `Platform---Amstrad-CPC`, `Platform---Cambridge-z88`, `Platform---Timex-TS2068` |
| `916f24a` | Replaces "newlib `-lm` is math48" on bare `+z180`. Both newlib and classic `-clib=default` `-lm` are `math32_z180`. `--math48` is `m_z180` (newlib) or `math48_z180` (classic). No Z180 genmath. Do not link plain Z80 `math32` / `math48` into `-mz180` | `Platform---Z180` |
| `916f24a` | Same `math32_z180` sentence on `+scz180` and `+yaz180` | `Platform---SCZ180`, `Platform---YAZ180` |
| `916f24a` | `+cpm -subtype` TIM-011 is classic `-clib=z180`. The old "do not use `-lm`" lines were removed. `-lm` is `math32_z180` | `Platform---TIM011` |
| `916f24a` | `+cpm -clib=z180 -lm` is `math32_z180`. `--math48` is `math48_z180`. One smoke-table row | `Platform---CPM` |
| `916f24a` | `+rcmx000 -lm` and `+z80 -clib=r2ka -lm` are `math32_r2ka`. `r4k` is `math32_r4k`. `r6k` is classic and its suffix is `_r4k`, so `-lm` is `math32_r4k`, not `math32_r6k`. Before v2.5, Rabbit `-lm` was math48 | `Platform---Rabbit`, and the matching sentence on `Platform---Z80-Embedded` |
| `916f24a` | `+z80 -clib=vm1` and `+test -clib=vm1`: `-lm` is `math32_vm1`. No `math16_vm1`. `--math-mbf32` stays `mbf32_vm1` | `kr580vm1`, `Platform---Z80-Embedded` |
| `b7635e8` | `+zxn` `-lm` / `--math32` is `math32_z80n` on newlib (`sdcc_iy`, `sdcc_ix`, `new`) and on `-clib=classic`. `--genmath` is `genmath_z80n` on classic and `genmath` (no suffix) on newlib. `--math48` is `math48_z80n` on classic and `m` on newlib. `-lmz` is `mzx` with classic | `Platform---ZX-Spectrum-Next-zxn` and `Platform---Sinclair-ZX-Spectrum-Next` |
| `b7635e8` then `28e401e` then `791be74` | RC2014 external page. The later diff wins. `791be74` keeps the v2.5 facts inside the older float prose: Z80 `-lm` is math32. 8085 subtypes `basic85`, `acia85`, `uart85` `-lm` is `math32_8085`. `--math-mbf32` is `mbf32_8085`. `--am9511` is `am9511_8085`. `--math48` is `m` on newlib and `math48` on classic. math16 pairs with `-lm` for printf | `RC2014-Using-Z88DK`. Do not restore the `28e401e` shortening |
| `28e401e` | Also corrects `-lm` wording on `Assembly-Language`, `CallingConventions`, `Classic-8080` (`printf %f` with `-lm`), `NewLib--Platform--Embedded`, `Platform--Laser-350-500-700` (`-lm` is math32; `--math-mbf32` is the ROM stubs, sccz80 only), `Tool---z80asm---directives` (`FLOAT` ieee32 column is `-lm` / `--math32`). Benchmarks: unlabelled Z88DK/SDCC rows are pre-v2.5 math48, not a new number | those pages. Number paste stays with `methodology-measure` |
| `242620c` | `Platform.md` capability rows: 8085 `-lm` is `math32_8085`. 8080, gbz80, and vm1 `-lm` are `math32_8080` / `math32_gbz80` / `math32_vm1`. The old "default float stays MBF32" cell was removed | `Platform` |
| `60a6b63` | Wiki commit. The diff edits `Platform---PMD85.md` only | That page. Do not add a sentence from the subject "Colour output etc." |
| `e98df63` | Wiki commit. The diff edits `Home.md` by one line | `Home` |
| `d9ebfaf` | Wiki commit for the 2026-10-14 page edit | `Configuration`, `NewLib--Platform--Embedded`, `Classic--Pragmas`, `Math32`, `Tool---80cc` |

## Parsed patches — product commits since 2026-10-04

| Source | What the patch says | Page |
|--------|---------------------|------|
| `49678ddd96` merge of #3187, head `882356991b` | `__CLIB_OPT_MALLOC` is `0` in the generated headers. `0` walks the address chain. `1` searches spare tails. The value is fixed when that target's library is assembled. It does not set the heap size. Targets: sms, z180, z80, zx, zxn, cpm, hbios, rc2014, scz180, yaz180. `rc2014-8085` and the math configs do not define it. The PR title names the spare-tail search. The merged value is `0`. | `Configuration` `clib_cfg.asm`, after `CLIB_OPT_SORT`. `NewLib--Platform--Embedded` beside `CLIB_MALLOC_HEAP_SIZE` and `CRT_STACK_SIZE`. Checked `d9ebfaf`. |
| `731173ca7f` "newlib - honor scanned float printf converters" | `lib/crt/newlib/clib_stubs.inc` reads `CRT_printf_format` and `CRT_scanf_format`. When the scan names a float converter the library mask omits, the CRT sets `CLIB_OPT_PRINTF` to the library mask OR the scan and rebuilds `vfprintf`. An explicit `CLIB_OPT_PRINTF` still replaces both. Width bits alone do not rebuild. | `Classic--Pragmas`, `Math32`, `NewLib--Platform--Embedded`. Checked `d9ebfaf`. |
| `9f7f69c885` "math32 - move N-R inverse into the archive of history" | Public `inv` stays on disk as restoring `1/x`. The Newton-Raphson bodies move to `hist/` and leave the build. | No wiki sentence names the Newton-Raphson body as the public inverse. No edit. |
| `8bff7a7265` "rc2014 - sio tx to 32 bytes" | `__IO_SIO_TX_SIZE` changes from `0x10` to `0x20`. Rx size stays `0x80`. | No page states this size. Left off the wiki. |
| `bc5970c045`, `09825638aa` | Intel and gbz80 `strnlen`, `stpncpy`, `strxfrm`, `memccpy`, and `strlcat` bugfixes. The C results match the existing contracts. | `string` does not state the old bug. No edit. |
| `b98c7d57dc` | gbz80 `strlen` stays the C function. `strlen_fastcall` is not the gbz80 alias. | `string` does not name `strlen_fastcall`. No edit. |
| `62bec728f9` | `intrinsic_label` for llvmz80 and clang is `__asm__(#name ":")`. | `intrinsic` already says the call inlines a label for the map file. No edit. |
| `48804b0ec6`, `245c7b9874` | llvmz80 no longer passes `-fdefault-calling-conv=sdcccall0`. The test note says classic only. | `Clang-support` is ez80-clang, not this driver. No edit. |
| `9138a24f32` | Agent skill text for `ei`. | No wiki page. |

## Parsed patches — open pull requests (not shipped)

Do not write these onto the wiki until they merge. The title is not the change. #3186 has merged. Its row stays here so the size sentence is not written a second time.

| Source | What the patch says | Page when it merges |
|--------|---------------------|---------------------|
| z88dk#2850 "Vz200 new asm files" | `include/arch/vz.h` and `libsrc/target/vz/vz200.lst`. Drops `vz_bgrd`, `vz_brick`, `vz_clrscr`, `vz_color` from the header and the list. Adds coarse scroll, smooth scroll, sprite draw, text, paper, irq on/off, `vz_waitvb`, and the matching callees. Comments inside the new asm disagree (1 pixel vs 4 pixels; `vz_coursescroll` comments say smooth scroll). Document only symbols that agree in the header and the `.lst` | `Platform---VZ200` |
| z88dk#2162 "Add filesystem API and improve console output" | The file list is `libsrc/target/ticalc/fcntl/` plus TI-83 Plus and TI-86 `.def` files. It adds AppVar `open` / `read` / `write` / `close` / `lseek` / `remove` / `rename`. There is no console-output diff in the file list. Do not add a "small text" claim from the title | `Platform---TI-Calculators` or `ti_calculators` |
| z88dk#3186 merged as `8ab2e80f99` "80cc: Floating point optimisations" | `zcc --opt-code-size` passes `--opt-code-size` to 80cc as well as to sdcc. 80cc then uses a helper call when that call is shorter than the inline code. `OPTIONS.md` opt-out names stay off the wiki. `-fframe-pointer` was already on the page. | `Tool---80cc`. The size sentence is already there. Checked `d9ebfaf`. No further edit. |
| z88dk#3217 "(zxn) BANK/PAGE origins carry the page, so __banked calls work (#3214)" | Classic `memory_map.asm` changes `ORG CRT_ORG_BANK_n_*` to `ORG (page base) + (CRT_ORG_BANK_n & 0xffff)`. Bank 0 is `0x000000`, bank 1 is `0x020000`, bank 3 is `0x060000`. The high bits carry the page. Also touches `zxn_crt0.asm` and `libsrc/newlib/target/zxn/zxn_rules.inc`. | Merged `85ca52e4ae` (2026-10-31). See the 2026-11-09 section. No page states the old origin. |
| z88dk#3218 "z88dk-gdb: match 24-bit lines while their ZXN page is mapped, and step over call banked_call" | `src/ticks/debugger_gdb.c` and `src/ticks/debugger_mi2.c` only. Host debugger. | Merged `5b06f051f0` (2026-10-31). No platform page. |
| z88dk#3219 "(zx) newlib: default BANK origins carry the bank, so __banked calls work" | `CRT_ORG_BANK_n` changes from `0xc000` to `n * 0x10000 + 0xc000`. `BANK_3` is `0x3c000`. Bits 16–23 hold the 16K bank that `banked_call` pages in at `0xc000` through port `0x7ffd`. The default stack `0xff58` is not below `0xc000`. With `__banked` calls the stack moves, for example `-pragma-define:REGISTER_SP=0xc000`. Also adds `target/zx/far/banked_call` to the sdcc_ix list. | Merged `5c7855a7d1` (2026-11-01). See the 2026-11-09 section. No page states the old origin. |

## Closed issues since 2026-10-14

The issue title is a filter. The merged patch is the fact. These rows are not on the wiki yet, except where the table says the page already matches.

| Source | What the patch says | Page |
|--------|---------------------|------|
| #29, merge `3e8951d995` (PR #3189) and `50a1a97b79` | `asm_shellsort.asm` keeps the sort state on the stack and in the alternate register set. A comparator may call shellsort again. The sort does not use AF' or IY. IX is the comparator. The multiply is not wrapped in `push ix` / `pop ix`. Classic `qsort` links `asm_quicksort` and does not include this file. | `Configuration`, footnote 3. Checked `a7d0299`. |
| #113, merge `49678ddd96` (PR #3187) | Already parsed above. `__CLIB_OPT_MALLOC` `0` is the address-chain walker. The built libraries use `0`. | `Configuration` and `NewLib--Platform--Embedded`. Checked `d9ebfaf`. No further edit. |
| #1881, merges `f5acc85e4b` (PR #3191) and `2a5638fa37` (PR #3193) | Classic `strtod` reads a C90 decimal number and a C99 hexadecimal number (`0x`, optional point, optional `p`/`P` and a decimal power). `inf` and `nan` stay unrecognised. The prototype in `include/stdlib.h` is present for `__MATH_MATH32`, `__MATH_MATH48`, and `__MATH_AM9511` on every CPU, and for `__MATH_MBF32` or `__MATH_DAI32` when the CPU is `__8080`, `__8085`, `__VM1`, or `__GBZ80`. `+cpm -clib=8085` defines `__8085` only. Z80-family math32, math48, and am9511 link the crt0 assembly parser. Stack-only math32, and mbf32 and daimath32 on 8080, 8085, vm1, and gbz80, link `libsrc/math/float/cimpl/strtod.c`. `strtod.c` is not built for genmath, mbf64, or cpc maths. | `Classic--Maths-Libraries`, section "Floating point maths". Checked `a7d0299`. `overview.md` and `Configuration` `CLIB_OPT_STRTOD` were left unchanged. |
| #201, merge `d3697a38ad` (PR #3190) | `z180_delay_tstate` waits at least 115 states, including the call and the ret. The counts in the routine are the Z8018x manual (call 16, `add hl,rr` 7, `jr` taken 8). `z180_delay_ms` waits that many milliseconds at `__CPU_CLOCK`. Classic `cpu_delay_tstate` and `cpu_delay_ms` on the Z180 are these routines. The Z80 functions stay at a minimum of 141. | `Platform---Z180`, new "Delay" section after "Floating point". Checked `a7d0299`. The 141 on `z80.md` and `stdlib.md` was left unchanged. |
| #27, merge `c3d7eb8c85` (PR #3188) | `const` was added on read-only pointers in `include/_DEVELOPMENT/common/stdio.h`, `stdlib.h`, and `string.h`, and in the matching `proto/` headers. | No wiki page reprints those newlib prototypes. `string.md` and `stdlib.md` cite classic `include/string.h` and `include/stdlib.h`, which this patch does not change. No edit. |
| #1129 closed 2026-10-14 | No product diff in this index range. The zsdcc 4.6.0 object for the reported loop is a 254-iteration `djnz`. Warning 158 is still emitted. | No wiki page describes warning 158. Do not write that the warning is gone. No edit. |
| #3157, #3059 closed 2026-10-02 | The printf and scanf scan is the parsed row for `5215f2081f` / `731173ca7f`. | Already on the wiki (`6a20572`, `d9ebfaf`). No further edit. |
| #3185, #3165, #3169, #2974, #380 | No wiki sentence states the old behaviour. #3185 is an llvm-z80 callback attribute. #3165 is an sccz80 unsigned long remainder. #3169 is a host antivirus report. #2974 is the SDCC 4.6.0 test request. #380 has no single patch in `63aca848fa..2a5638fa37`. | No edit. |
| #3209, merge `3c3f8bb47c` (PR #3211) | Newlib routines that assign IX save it and restore it. sccz80, 80cc stack, and 80cc frame pointer share that library. | `Tool---80cc` lists `-fframe-pointer` and does not say newlib clobbers IX. No edit. Changelog line added. |
| #3192, `ef1ed0c475` | Parsed below. The map section column was empty. | `Tool---z80asm---command-line` `### -m`. |
| #2488, `a11376a6f5` | CMake no longer tokenizes a filename on spaces. The toolchain sets the C and ASM compiler-id run flags and refuses the Visual Studio and Xcode generators. | `CMake.md` does not say ABI detection fails. No edit. |
| #2440, #321 | Compiler constant-fold and pointer-scale repairs. | No wiki sentence states the old scale. No edit. |
| #1864, `991555f9ac` | ZX0 forward data is v2. `-c` writes classic v1. The changelog line is already in `changelog.txt`. | `Tool---zx0`. `-c` and the v2 sentence are written locally. Checked `8ae3d02`. |
| #167, `2d7967c6fa` | `include/font/font.h` adds `font_*_end` and `zx7_font_*_end`. A 6x8 name shares the 8x8 image and uses the 8x8 end label. | No wiki page lists those end labels. No edit. Changelog line added. |
| #134 | `-iotimer` and `-mmtimer` are already a changelog line. | No further edit. |
| #1621 | stdcbench numbers. Benchmark paste stays with `methodology-measure`. | `Benchmarks`. No new row in this pass. |

## Parsed patches — product commits `2a5638fa37`..`e0e198e7fa`

The hunk is the fact. Rows that asked for a sentence are on the wiki as `8ae3d02`. Do not write them again. A later page edit reads the row, then the tree file named here.

| Source | What the patch says | Page |
|--------|---------------------|------|
| `c5a564d4bb` | `include/msx.h` adds `in_MouseMSX`, `in_MouseMSXInit(port)`, `in_MouseMSXSetPos`, and `in_MouseMSXPresent`. The library keeps a position and adds the movement. Init takes connector 1 or 2, or 0 for both, and returns the connector that answered, or 0 if there is none. With none, the call returns no buttons and leaves the position. | `Platform---MSX`, "Library support", new "Mouse" heading. Written locally. Checked `8ae3d02`. |
| `c84f4248ab` | `include/arch/sam.h` adds `in_MouseSAM`, `in_MouseSAMInit`, `in_MouseSAMSetPos`, and `in_MouseSAMPresent`. Init returns non-zero if a mouse answered. With none, the call returns no buttons and leaves the position. | `Platform--Sam-Coupe`, "Hardware support". Written locally. Checked `8ae3d02`. |
| `d5b8f41451` | `include/arch/aqplus.h` adds `in_MouseAQPlus`, `in_MouseAQPlusInit`, `in_MouseAQPlusSetPos`, and `in_MouseAQPlusPresent`. Init returns non-zero if the ESP32 has a mouse. With none, the call returns no buttons and leaves the position. The same commit adjusts the SAM mouse asm. The SAM sentence stays the row above. | `Platform---Mattel-Aquarius`, "Aquarius Plus library". Written locally. Checked `8ae3d02`. |
| `e0e198e7fa` | `include/arch/mz2500.h` adds `in_MouseMZ2500` and the Init, SetPos, and Present calls. The mouse is SIO channel B. The position is 0..319 by 0..199. A mouse cannot be detected, and Init always returns non-zero. The commit subject says the driver is untested. | `Platform---Sharp-MZ2500`, "Quick start". Untested mouse sentence written locally. Checked `8ae3d02`. |
| `e0a1377fa3`, `e32af987be` | `mz2500.h` adds `mz2500_map_page`, `mz2500_get_page`, `mz2500_map_planes`, `mz2500_cg_set`, `mz2500_set_mode`, `mz2500_set_palette`, `mz2500_set_pixel_palette`, `mz2500_set_display_planes`, `mz2500_set_start_address`, `mz2500_wait_vblank`, `mz2500_disk_rw`, and `mz2500_disk_off`. `CRT_ORG_CODE` may be 0. A section `BANK_n` is RAM page n, linked at `(n << 16) \| CRT_ORG_BANK_n`, with code in `CODE_n`, `RODATA_n`, and `DATA_n`. `CRT_ORG_BANK_n` defaults to `$4000`, except `CRT_ORG_BANK_12` which defaults to `$8000`. Pages below 8 are not in the loader list. Appmake builds that list from `<name>_BANK_<n>.bin`. | `Platform---Sharp-MZ2500`, "Quick start". The 24k limit now names the main image. `BANK_n` and `CRT_ORG_CODE` are written locally. Checked `8ae3d02`. |
| `d9b414eafd`, `3bd7e94cd0` | `+spc1000 -subtype=allram` links the program at `$0000`, puts the stack at the top, and leaves BASIC. `include/arch/spc1000.h` adds `tape_save(name, addr, len, user, ulen)` and `tape_load_to(name, buf, len, user, ulen)`. `3bd7e94cd0` adjusts that same bootstrap. This row is the tree at `e0e198e7fa`. | `Platform-Samsung-SPC-1000`, "Compilation". The ROM load path stays. allram and the tape calls are written locally. Checked `8ae3d02`. |
| `1f164d8282` | `include/arch/x1.h` adds `x1_disk_read` and `x1_disk_write`. Sectors are 256 bytes. The first sector on a track is 1. Drive 0 is the boot disc. The call returns 0, or 1 on an error, and interrupts are off for the call. | `Platform---Sharp-X1`, "Custom library". Written locally. Checked `8ae3d02`. |
| `979b2d3121` | Adds `#include <stdint.h>` to `include/arch/x1.h`. | No behaviour change. No edit. |
| `9f03583950` | `include/arch/pc88.h` adds `pc88_disk_read` and `pc88_disk_write`. Sectors are 256 bytes. The first sector on a track is 1. Track is `2 * cylinder + side`. The call returns 0, or 1 on an error. | `Platform---NEC-PC8801`, "Advanced library usage". Written locally. Checked `8ae3d02`. |
| `9f03583950` | `+multi8` exports `tape_save(void *addr, size_t len)` and `tape_load_to(void *buf, size_t len)`. Those prototypes are in the asm comments. `include/arch/multi8.h` still declares only `tape_load()`. | `Platform---Mitsubishi-Multi8`, "Compilation". Written locally. The header line says it declares only `tape_load()`. Checked `8ae3d02`. |
| `e7dc951633` | `+pc88` allram installs the vsync handler at `$f302` only when bit 1 of `__crt_enable_eidi` is set. | No page says the handler is always installed. No edit. |
| `6df76e000e` | `+aquarius -subtype=allram` takes the whole 64K machine. The stage-1 program is linked at `$0200` unless a pragma says otherwise. The bootstrap is loaded at `$3e00` and relocates itself to `$0000`. | `Platform---Mattel-Aquarius`, "Quick start". allram sentence written locally. Checked `8ae3d02`. |
| `821374e60d` | `CRT_COMPRESS_AQX` links `aqx_zx0.asm`, calls `dzx0_standard`, and jumps to the program. This keeps the packed program off BASIC's stack. | `Platform---Mattel-Aquarius`, "Aquarius Plus library". Written locally. Checked `8ae3d02`. |
| `33d4c333ea` | `CRT_AQPLUS_BANK3_RAM` copies the bank 2 page number plus one into bank 3 before crt init. The stack must stay below `$c000`. | `Platform---Mattel-Aquarius`, "512k memory support". Bank 3 sentence written locally. The far-heap sentence stays. Checked `8ae3d02`. |
| `6bc1123d9a` | `+aquarius` generic console plotting is faster. | No page quotes a cycle count. No edit. Changelog line added. |
| `81ee7e6dcc` | A classic `+zxn -subtype=nex` program whose `crt_org_code` is below `$4000` is stored in its own 16K bank. The `.nex` starts with a stub that writes `nextreg $50` and `nextreg $51` (8K pages `2 * bank` and `2 * bank + 1`) and jumps to `crt_org_code`. | `Platform---ZX-Spectrum-Next-zxn`, under the subtype table. `Platform---Sinclair-ZX-Spectrum-Next`, "Compilation (RAM programs)". The same three sentences are written locally. Checked `8ae3d02`. |
| `12fbb8c0f7`, `e58774dbf2`, `34ae6cf6b9`, `41ded507ed` | Rabbit 2000 and 3000 use an 8-bit `XPC` and reach the first 1MB. Rabbit 4000 and later use a 12-bit `LXPC` and reach 16MB. Far strings are the `*f` functions in `string.h`, and `sprintf` accepts a far `%S`. The far heap is `CRT_RABBIT_FARHEAP_SIZE` on `+test`, `+z80`, and `+rcmx000`. The default base is `0x10000 + CRT_RABBIT_BANKS * 0x2000`. On a 2000 or 3000 the heap stays inside the first 1MB. A Rabbit 4000 far access keeps the old `LXPC` in a static word and is not reentrant. `doc/rabbit-memory.md` is the tree text. The changelog already says Rabbit targets support `__banked` and `__far`. | `Platform---Rabbit`, "#### >64k memory model". The 64k limit sentence is replaced locally. The Todo warning and the heading stay. Checked `8ae3d02`. |
| `ef1ed0c475` | In the map file, `__<section>_head`, `__<section>_tail`, and `__<section>_size` name the section that starts their bank. That is the last section at or before them with `ORG` or `ORG -1`, which is the section that names the binary file. | `Tool---z80asm---command-line`, `### -m`. The bank sentence is written locally. Checked `8ae3d02`. |
| `94be67e81d` | `+z88` writes `.ap0` only when `--installer` is set. `.63` and `.epr` are still written on every build. `.ap1` was already installer-only. | `Platform---Cambridge-z88` already lists `.epr` and `.63` as the normal output, and installer files as `.app`, `.apX`, and `.a5p`. It does not say `.ap0` is written every time. No edit. Changelog line added. |
| `991555f9ac` | Host ZX0 and the decompressors are v2.2. Forward data uses the v2 format. `-c` writes classic v1. `6c46b27e91` splits the 8080 and gbz80 copy loops inside that same v2.2 set. | `Tool---zx0`, "Host usage" and "Target library". `-c` and the v2 sentence are written locally. Checked `8ae3d02`. |
| `86c49c0a4a` | RC2014 8085 `__CRTCFG` 1 (ACIA) and 4 (16550) set `TAR__crt_model` to 3. It was 1. | No page states the model number. No edit. |
| `a11376a6f5` | Parsed with #2488 above. | No edit. |
| `e517d50ab1` | Banked-call stack symbols are `___z88dk_banked_mainsp` and `___z88dk_banked_banksp` on every target that had the old names. | No page names the old symbols. No edit. |
| `3c3f8bb47c` | Parsed with #3209 above. | No edit. |
| `2d7967c6fa` | Parsed with #167 above. | No edit. |

## Parsed patches — product commits `e0e198e7fa`..`345d45e220`

Added **2026-11-09**. Product `origin/master` is `345d45e220` (merge of #3266). Wiki `origin/master` is `5366634`. Read a live page with `git -C /tmp/z88dk.wiki show origin/master:<page>`. The page sentences are on the wiki as `00b8f10`, `ce7c5ad`, `c2512eb`, `f9a6a2b`, and `5366634`.

### Wiki commits `8ae3d02`..`e0950eb`

These commits **are** the wiki text. Do not add a second sentence from the subject.

| Source | What the patch says | Page |
|--------|---------------------|------|
| `e4844d1` | Moves the Libraries and Subtypes block down the page. The words are the same. | `Platform---Sinclair-ZX-Spectrum`. No new fact. |
| `160d282` | Adds the classic checklist. Mode 0 is text 40 by 25. Mode 1 is text 80 by 25. Mode 2 is written as "Graphics 40x25". Hardware joystick is unchecked in this commit. | `Platform---Sharp-MZ2500`. Already the page. `00b8f10` replaces the mode 2 line. |
| `00b8f10` | Writes the allram and disc sentences, and the mode 2 pixel size. | `Platform---Casio-FP1000` and `Platform---Sharp-MZ2500`. Checked. |
| `ce7c5ad` | Adds the classic sccz80 and 80cc Dhrystone rows, z80 and 8085. | `Benchmarks`, "Dhrystone 2.1". Checked. |
| `c2512eb` | Removes the sccz80 frame-pointer help lines. The multi list says sccz80 uses stack locals. | `Tool---sccz80` and `Tool---zcc`. Checked. |
| `f9a6a2b` | The help paste also lists `-mvm1`, `-mr800`, the ignored `--reserve-regs-ix` and `--reserve-regs-iy`, `-I`, `--c1mode`, and `--cpp`. | `Tool---sccz80`, "Help". Checked. The version stamp on the page stays the July 2026 paste. `-h` prints the build stamp and the path used to start the compiler. |
| `5366634` | The 80cc help paste adds `-mr800` and `--opt-code-size`, and the `--opt-disable` line names `OPTIONS.md` instead of the old pass list. | `Tool---80cc`, "Help (live)". Checked. The version stamp on the page stays the August 2026 paste. Frame-pointer flags on that page already matched `-h`. |
| `e0950eb` | Checks Hardware joystick. | `Platform---Sharp-MZ2500`. Already the page. Product `267af6f07c` is this check. |

### Product commits

| Source | What the patch says | Page |
|--------|---------------------|------|
| `d65f4ad0f5`, `c2ce03852f` | `+fp1100 -subtype=allram` links `-clib=allram` and `-startup=2`. The program starts at address 0, the stack is `0xfff0`, the console has 25 rows, and exit halts. The allram library has an inkey driver. `include/arch/fp1100.h` adds `fp1100_disk_read` and `fp1100_disk_write`. A call moves `count` sectors (1 to 255) of 256 bytes, from `sector` (1 to 16) of `track` (`2 * cylinder + side`) on drive `unit` (0 to 3). It returns 0, or 1 the pack is not there, 2 not ready, 3 the seek failed, 4 the controller refused, 5 timed out. Default startup stays 1: origin `$b000`, 24 rows, stack `-1`. allram `getmaxx` returns 319 and `getmaxy` returns 199. `d4d4fe5b2a` and `95ffb4e7c8` rebuild the sub-CPU program. `497489d13a` records the last cursor position and skips a repeat move. | `Platform---Casio-FP1000`, "Compilation" and "Limitations". Checked `00b8f10`. File I/O stays unchecked. The default Inkey box stays unchecked. The mode list stays 24 rows. The SubCPU limitation stays. |
| `d6bfff4b09`, `2bceca081f`, `33588fb17c`, `f7518a4ca1`, `267af6f07c` | Inkey, hires graphics, text plus graphics console, 80-column mode 1, and the joystick. | Already on `Platform---Sharp-MZ2500` as `160d282` and `e0950eb`. No second sentence. |
| `bac1789665`, `e80e690468` | The public comment in `include/arch/mz2500.h` says mode 0 is 40-column text, mode 1 is 80-column text, and mode 2 is 40 by 25 characters on the graphics screen. Graphics are 320 by 200 in 16 colours. Text modes use 8 colours. `grafix.inc` sets `_GFX_MAXX` 320 and `_GFX_MAXY` 200 for `FORmz2500`. The same commit defines `__MZ2500_IPL` and turns the IPL cursor off at startup. | `Platform---Sharp-MZ2500`, "Generic console". Mode 2 and the colour sentences are written. Checked `00b8f10`. The page does not mention the IPL cursor. No cursor sentence. |
| `f88dd282c8` | The bank-image buffer is one byte past the last page. | The page says `BANK_n` loads extra RAM. It does not state the buffer length. No edit. |
| `af347370ee` | A printf sign helper stays in the main program. | No page states the old placement. No edit. |
| `57f8443317` | `lib/target/mz2500/def/maths.def` lists IPL ROM maths entries. The file says the entries are guesses from a disassembly. | No page lists those entries. Do not publish the guessed addresses. No edit. |
| `04c3ea549f` | SIO receive size stays `0x80` and transmit size stays `0x20`. SIO `RX_FULLISH` changes from size minus 24 to size minus 16. SIO `RX_EMPTYISH` changes from `0x08` to size minus 32. ACIA `RX_EMPTYISH` changes from `0x08` to size minus 32. UART `RX_FULLISH` changes from size minus 24 to size minus 32, and `RX_EMPTYISH` from `0x08` to size minus 48. | No page states these sizes. No edit. |
| `6d0413c3dd`, `735dd65fd5`, `e26f0fa414`, `a2b0f8aa48`, merge `5c7855a7d1` (#3219) | Classic `banked_call` changes only the RAM bank bits of port `0x7ffd` (`@11111000`). It no longer uses `or 16`. A 128K SNA writes `SV_BANKM` (`0x5b5c`) to match the byte written to that port. `e26f0fa414` takes the `SV_BANKM` address from the map. Newlib `CRT_ORG_BANK_n` defaults to `n * 0x10000 + 0xc000`. | `Platform---Sinclair-ZX-Spectrum` says banks page in at `c000`–`ffff` and that a `.tap` can hold banked data. It does not state the old origin or the old `or 16`. `Newlib-Overview` does not either. No edit. |
| `ed2c3ebe87`, merge `85ca52e4ae` (#3217, #3214) | Newlib default BANK and PAGE origins carry the page. | `Platform---ZX-Spectrum-Next-zxn` and `Platform---Sinclair-ZX-Spectrum-Next` do not state the old origin. No edit. |
| `5b06f051f0` (#3218) | Host `z88dk-gdb` only. | No platform page. No edit. |
| `8ed64442b3` | PHC-20 `CRT_ORG_CODE` moves from `$4000` to `$2000`. The stack is `$2bff`. `$4000` is video RAM. The commit comment says a Takeda `.cas` still cannot be loaded. | `Platform---Unsupported` says the PHC-20 is not a supported machine. It does not quote `$4000`. Do not write a support page from this address change. Do not add the cassette note. |
| `dbfc894185` | Integer `pow` with the absolute exponent below 2^24 is exponentiation by squaring. Every other exponent uses the APU `PWR` operation. | `math.md` has the `pow` heading and no sentence about the old result. No edit. |
| `4f6eec2486` (#3205) | zx81bas writes no `DEFB` when the list is empty. | No tool page states the old empty `DEFB`. No edit. |
| `646efdf1b1` | sccz80 drops `-frameix` and `-frameiy`, and the help header "Framepointer configuration (for debugging)". `-zcc-opt` stays with the code generation options. Locals stay on the stack. A debug build still writes entry points when adb output is on. | `Tool---sccz80`, "Help". The frame-pointer heading and the two flags are removed. `Tool---zcc` multi item 1 says stack locals. Checked `c2512eb`. |
| `e833c48b86`, `5435803e68`, `2d3a7b5a42` | `e833c48b86` adds `-mr800`. `5435803e68` changes the `--opt-disable` help text so the names live in `src/80cc/OPTIONS.md` and `IR_OFF`. `2d3a7b5a42` adds `--opt-code-size`: prefer a shorter library helper to a longer inline sequence. `-fframe-pointer` and `-fomit-frame-pointer` stay. | `Tool---80cc`, "Help (live)". Checked `5366634`. |
| `cf8e9dd1da`, `633a14ec26`, `0444094b3b`, merge `345d45e220` (#3266) | Classic Dhrystone 2.1 TIMER scores for sccz80 and 80cc, on z80 and 8085, are in `support/benchmarks/dhrystone21/` (8 Nov 2026). sccz80 z80 is 8366 bytes, 473021519 cycles, 118.26 s, 169.1255 dhry/s, 0.0963 DMIPS. sccz80 8085 is 7972, 385680196, 96.42 s, 207.4257, 0.1181. 80cc z80 is 8159, 284380153, 71.10 s, 281.3136, 0.1601. The Z80 80cc row uses the stack pointer. 80cc 8085 is 7802, 287860112, 71.97 s, 277.9128, 0.1582. `z88dk-new/readme.txt` still says sccz80 cannot compile the newlib port. That line was not retested. | `Benchmarks`, "Dhrystone 2.1". Four rows written. The 8085 speed bold is the 80cc row. The z80 speed bold stays on `Z88DK/SDCC_NEW`. Checked `ce7c5ad`. Do not mark the newlib port as fixed. |

Still open, and still not for the wiki until they merge: #2850, #2162, #2155. Their rows above still apply. #3217, #3218, #3219, and #3266 have merged.

### Closed issues since 2026-10-31

The issue title is a filter. The merged patch is the fact.

| Source | What the patch says | Page |
|--------|---------------------|------|
| #3267, #3259, #3256, #3255, #3254, #3248, #3247, #3246, #3245, #3239, #3236, #3234, #3233, #3232, #3228, #3222, #3220, #3215 | ticks, gdb, dis, sccz80, and 80cc. The merged patches are compiler or host-debugger fixes. #3239 is the struct-copy review, merged as #3266 `345d45e220`. | No platform page states the old behaviour. No edit. |
| #3214, merge `85ca52e4ae` (#3217) | Parsed with `ed2c3ebe87` above. | Next pages do not state the old page origin. No edit. |
| #3205, `4f6eec2486` | Parsed above. | No tool page. No edit. |

## Parsed patches — product commits `345d45e220`..`2d933257ab`

Added **2026-11-09**. Product `origin/master` at this scan is `2d933257ab` (merge of #3280). Wiki `origin/master` is `5366634`. There are no new wiki commits. Read a live page with `git -C /tmp/z88dk.wiki show origin/master:<page>`.

The hunk is the fact. No page in this section states the old behaviour, so none of these rows is a wiki edit.

| Source | What the patch says | Page |
|--------|---------------------|------|
| `f76ae92783`, `bf5d214778`, `e3fbbc09bb`, `4e3b0461de`, `89416052f3`, `b2490a094a` | The change index itself. | No page. |
| `91916c1f16` | `changelog.txt` gains one sccz80 C90 line. | No page reprints that line. |
| `b35b726733`, `01c53a8e84`, merge `2b3bdcce03` (#3278) | 80cc host warnings, and a long bit operation pushes HL when the BC stash was skipped. | No page states the old push. |
| `065e40d454`, `6b5167b38c`, `97296209d8`, `ba13b6aa97`, merge `2d933257ab` (#3280, closes #2335) | sccz80 accepts storage, qualifiers, and type specifiers in any C90 order. One storage class. A repeated class is an error. `const` after the type word still marks the object read-only. `__critical` stays a statement and a trailing function attribute. `T = ...` on a typedef is an error, and recovery stops at a real semicolon. | `Tool---sccz80` does not state the old order. No edit. |
| `1156df409e` (#258) | appmake with no arguments prints `Version:` and `Z88DK_VERSION` in the usage text. | `Tool---appmake` does not say the banner has no version. No edit. |
| `08ea120093` (#470) | PSGlib masks the saved volume with `0x0F` before it adds attenuation. SFX stop on channel 2 uses the channel 2 latch. | `Classic---PSG-Library` and `Platform---SMS` name PSGlib and do not state the old sum. No edit. |
| `7eaaabfed8` (#2143) | `psg_init` writes `$BF` and then reads the latch port. The channel 1 silence byte reaches the chip. | `Platform---Memotech-MTX` leaves one-bit sound unchecked. The feature flag stays off. Do not check that box from this latch fix. |
| `7a0f28ccab` (#702) | `UNDEFINE` clears a PUBLIC constant owned by this module and keeps the declaration. A later `defc` can replace the value. Another module's public is left alone. | `Tool---z80asm---preprocessor` already says the directive removes the definition. No edit. |
| `83e6a3651a` (#2539) | A section binary older than the map is left out, with a warning. A file from this link is kept. A newer extra file can still overlap. | No page says an older DATA or BSS file is packed into the new image. No edit. |
| `35f7a2d653` | `+mz2500` `joystick()`: hardware bit 4 sets result bit 5, and hardware bit 5 sets result bit 4. The QAOP words are right P, left O, down A, up Q, then M and N. | `Platform---Sharp-MZ2500` checks Hardware joystick and does not state the old bits. No edit. |

### Closed issues since 2026-11-08

The issue title is a filter. The merged patch is the fact.

| Source | What the patch says | Page |
|--------|---------------------|------|
| #2335, #258, #470, #2143, #702, #2539 | Parsed in the table above. | No edit. |
| #3275 | Signed-minimum range warning. The fix is inside #3266 (`64e33284e3`), already under the previous cutoff. The issue also asked for a version print. #3266 did not add one. | No wiki sentence. Do not claim a version print. |
| #3239 | Already the #3266 row. | No second sentence. |
| #3172, #2959, #2867, #2377, #2288, #2175, #2131, #2063, #1784, #1622, #1460, #934, #746, #704, #595, #346, #273, #149, #124, #3040 | Closed 2026-11-08. #3040 is the page-split rule. The others are compiler, host, or target fixes already in the tree. | `Platform---Canon-X07` already names the NSC800. `Platform---CPM` does not state the old argument count. No edit. |

### Open pull requests at this scan

Do not write these onto the wiki until they merge.

| Source | What the patch says | Page when it merges |
|--------|---------------------|---------------------|
| #3279 `version-2.5-prep` | Version numbers and the 80-column changelog list. Not merged. | Do not copy the branch's version strings onto the wiki. |
| #2850, #2162, #2155 | Still open. The earlier rows still apply. | No edit until merge. |

## Page rows from #3040

The `-lm` sentences above stay. These rows are the page split, on the wiki as `eaa1cb0`.

| Page | Source | What changed | Checked |
|------|--------|----------------|---------|
| `Platform---CPM` | #3040 | Classic page. Newlib card, comparison table, and smoke matrix removed. Newlib line is one link to `Newlib-Overview`. Quick Start, disc, console, file, and pragmas stay. Parsed `-lm` sentences stay | `eaa1cb0` |
| `Platform---Sinclair-ZX-Spectrum` | #3040 | Classic page. Newlib recipe and "Not the Spectrum Next" table removed. Next and newlib are one link each. `-lm` / `-lmz` stay. The `zx.cfg` name was dropped from the ROM-maths sentence | `eaa1cb0` |
| `Platform---SMS` | #3040 | Classic page. Reference card, comparison table, and smoke table removed. Newlib link only. The `_stdout` printf note moved to `Newlib-Overview` | `eaa1cb0` |
| `Platform---ZX-Spectrum-Next-zxn` | #3040 | Newlib page. Classic float and classic NEX/DOT recipes stay on `Platform---Sinclair-ZX-Spectrum-Next`. `b7635e8` newlib float sentences stay | `eaa1cb0` |
| `Platform---Sinclair-ZX-Spectrum-Next` | #3040 | Classic page. Draft banner, comparison table, and newlib example removed. Classic `-lm` sentences stay. Subtype list no longer cites `zxn.cfg` | `eaa1cb0` |
| `Platform---RC2014` | #3040 | Newlib page. Classic is one `-clib=default` sentence. 8085 subtype `-lm` sentence from `791be74` stays | `eaa1cb0` |
| `Platform---HBIOS` | #3040 | Newlib page. Classic is one `-clib=default` sentence. Reference card removed | `eaa1cb0` |
| `Platform---Z180` | #3040, `916f24a` | Newlib page. `math32_z180` / `--math48` sentences stay. Reference card removed | `eaa1cb0` |
| `Platform---YAZ180` | #3040, `916f24a` | Same float sentences. Human subtype table. Reference card removed | `eaa1cb0` |
| `Platform---SCZ180` | #3040, `916f24a` | Same float sentences. Human subtype table. Reference card removed | `eaa1cb0` |
| `Platform---Z80-Embedded` | #3040, `916f24a` | `+z80` is newlib by default. `+embedded` is classic by default. One sentence each for the other library. CPU `-lm` names stay | `eaa1cb0` |
| `Newlib-Overview` | #3040 | Human target table. CP/M, ZX, and SMS newlib lines live here. Maths paragraph from `7f97a28` stays. Cfg search-path sentence removed | `eaa1cb0` |
| `Platform` | #3040 | Machine table names classic or newlib. `+cpm`, `+zx`, and `+sms` newlib rows point at `Newlib-Overview`. Capability rows from `242620c` stay | `eaa1cb0` |

## New page — PK-8000

| Page | Source | What the page says | Wiki commit |
|------|--------|--------------------|-------------|
| `Platform---PK8000` | The PK-8000 port: `lib/config/pk8000.cfg`, `libsrc/target/pk8000/`, `src/appmake/msx.c` (`--slow`) | New classic page. `-create-app` makes a `.wav` (about 2200/1100 Hz tones through `appmake +msx --slow`) and a `.cas`. MAME loads the `.wav` with `BLOAD"name",R` and does not load the `.cas`. Modes 0 (40x24 text), 1 (32x24 text) and 2 (256x192 graphics). Plot sets the colour of the row of 8 pixels. Tested in MAME only | the commit that adds the page |
| `Platform` | Same | One row for the PK-8000 in the machine table | the commit that adds the page |

## Parsed patches — product commits `2d933257ab`..`71b52c6ee4`

Added **2026-12-24**. Product HEAD is `71b52c6ee463ef9ea1875df5bd14c9715cd083d6` (1076 commits after `2d933257ab`). Wiki clone before this pass is `98deb35`. Page sentences written in this pass are wiki `b86b73c` on branch `fm/z88dk-wiki-revision` in `wiki-scratch/z88dk.wiki`. That commit is local. It is not on a remote.

The hunk is the fact. A subject is only a filter. An unmerged pull request is not shipped behaviour.

### Wiki commits `5366634`..`98deb35`

These commits **are** the page text. Do not add a second sentence from the subject. Where this pass replaced one stale sentence, the row says so.

| Source | What the patch says | Page |
|--------|---------------------|------|
| `5d9e073` | 512px graphics are available only with `-subtype=app`. | `Platform---Cambridge-z88`. Already the page. |
| `0504ba5` | The Sharp MZ page points at a native MZ-800 target (320x200, SN76489, a boot disc). | `Platform---Sharp-MZ`. Already the page. |
| `0504ba5` | The diff also edits the MZ-800 page and the machine table. Those files at `98deb35` are the text. | `Platform---Sharp-MZ800` and `Platform`. Already the pages. |
| `db34308` | A bare `zcc +rc2014` build uses `-clib=sdcc_iy` and subtype `basic`. `-clib=sdcc_iy` links the same library as `-clib=sdcc_ix`. | `Platform---RC2014` and `RC2014-Using-Z88DK`. Already the pages. |
| `9b22803` | Adds the PC-6001 mkII section (`-clib=mk2`, `-subtype=mk2disc`), a 40x25 console, and disc access. | `Platform---NEC-PC6001`. Already the page. |
| `fa7402c` | SPC-1500 hardware summary: Z80 at 4 MHz, 64k RAM, IPL or Hangul BASIC ROM, MC6845 planes. | `Platform-Samsung-SPC-1500`. Already the page. |
| `fa7402c` | The same commit edits the machine table. | `Platform`. Already the page. |
| `a48fb97` | The diff edits the SPC-1500 page and adds no line. | `Platform-Samsung-SPC-1500`. The text at `98deb35` stands. |
| `fdedca7`, `1d9cd19`, `dcdf22b` | Later SPC-1500 hardware and joystick lines. The later file wins. | `Platform-Samsung-SPC-1500`. Already the page. |
| `18028d8` | There is no ABC800 appmake. `-create-app` without `-subtype=hex` does not build a tape or a disc. The example writes Intel HEX. | `Platform---Luxor-ABC800`. Kept. `b86b73c` adds the CP/M disc sentence after it. |
| `4490d31`, `d362120` | `+mz800` is MZ-800 mode from a disc. Colours, `xorplot`, modes, and a joystick row. | `Platform---Sharp-MZ800`. Already the page. |
| `6f75730` | A virus scanner can report a Windows or MinGW binary, or the install package. The kit is built on Linux. | `installation`. Already the page. |
| `f3ecd3c`, `d38f7ba`, `7434ca1`, `aded465`, `42a28ee`, `503f799` | PC-8001 hardware, mkII hires (`-clib=mk2`), joystick keys, allram, colour text, and disc sector calls. The later file wins. | `Platform---NEC-PC8001`. Already the page. `f3ecd3c` also edits `Platform`. |
| `3161047` | New PK-8000 page. The same port row is the section "New page — PK-8000" above. | `Platform---PK8000` and `Platform`. Already the pages. |
| `65c02eb`, `749c063`, `af8b21b` | PK-8000 feature table, Emu80 notes, and the BASIC screen restored when `main` returns. | `Platform---PK8000`. Already the page. |
| `bf1fa73` | Canon X-07 hardware summary, including the NSC800. | `Platform---Canon-X07`. Already the page. |
| `747ed02` | The diff edits the Canon X-07 page and adds no line. | `Platform---Canon-X07`. The text at `98deb35` stands. |
| `3b55f19` | Points benchmark bytes and ticks at `test/suites/BENCH_MATRIX.txt`, and gates `lib/sccz80_inline_common` on `--opt-code-speed=inlineints` or `all`. | `Benchmarks` pointer replaced in `b86b73c` after `43555821c0` removed that file. `Tool---copt` inline row stays. Do not copy the TIMER numbers. |
| `b9d6891`, `13c8192` | Fold sccz80 inline results into the classic rows, then refresh those TIMER numbers. | `Benchmarks`. Numbers stay on the page. This pass does not copy or refresh them. `methodology-measure` owns the figures. |
| `e896516`, `b3845eb`, `fc74b9a`, `98deb35` | Compiler-support intro, the sccz80 paragraph, the 80cc paragraph, and the `-compiler=` switch list. The subject of `e896516` says Clang. The diff edits `Compiler-support.md`. | `Compiler-support`. Language sentences added in `b86b73c`. The old "It's" and "compilea" lines stay. |
| `b3845eb`, `f134f2a` | Sidebar link to `Compilers`. | `_Sidebar`. Already the page. |
| `17e13a8` | Compilers table: zsdcc and 80cc rows, including the 80cc limits line. | `Compilers`. The Standards cells are replaced in `b86b73c`. |
| `dde6974`, `0cd7b35` | `var EQU expr` is the same as `DEFC`. | `Tool---z80asm---directives`. Already the page. |
| `9da7464` | `-zorg` sets where the ABC80 program is placed. | `Platform---Luxor-ABC80`. Already the page. `b86b73c` adds the CP/M disc sentence. |
| `66a36ae` | Adds `-subtype=abc800` as a Luxor disc image. | `Platform---CPM`. `b86b73c` names the ABC80 and ABC800 TeleDisk `.TD0`. |

### Product commits that change a page

| Source | What the patch says | Page |
|--------|---------------------|------|
| `43555821c0` | Removes `test/suites/BENCH_MATRIX.txt`. The commit says the results are recorded in z88dk-bench. | `Benchmarks`. The pointer sentence is replaced. Checked `b86b73c`. No numbers copied. `README.md` Benchmarks: "cycle counts" is removed from the `support/benchmarks` sentence. The next paragraph already names z88dk-bench. |
| `99b365a1c1`, `0f1ec91963`, `a21b8d7168` | sccz80 stores designated initialisers by offset, in any order. A second partial designator and an overlapping bit-field designator are errors. | `Suite-deficiencies`, "Designated initialisers". The old same-order sentence is replaced. Checked `b86b73c`. |
| `5e17e2b60c`, `1ca1045842` (#3388), `344e4a0861`, `559dd4b5ff`, `674898efea`, `0bc82dbed4` (#3402), `b94d1c4726`, `790a85378a`, `26fcee1ad0`, `812b7483e4` through `682b5b4648`, `8ce9f409b4`, `cba7de4e92` (#3419), `2e234e8a22`, `62a699cf84` | sccz80 accepts C90 plus designated initialisers, `?:`, named loops, `_Generic`, `typeof`, hex floats, an empty `{}`, `nullptr`, and `_Bool`. Falling off the end of `int main` returns 0. `__STDC_VERSION__` stays `199901L` (`zcc -std` help: sccz80 stays at C99). `__STDC_NO_VLA__`, `__STDC_NO_ATOMICS__`, `__STDC_NO_COMPLEX__`, and `__STDC_NO_THREADS__` are 1. An enum may name a fixed underlying type. The list in the tree is `doc/80cc_c23.md`. | `Compilers`, sccz80 **Standards**. `Compiler-support`, sccz80 paragraph. `README.md` sccz80 bullet. Checked `b86b73c` for the wiki pages. |
| `c395e12e43` | `--opt-code-speed=switchbyte`: an int or short switch of 1 to 8 labels, every value in 0..255, uses the char compare chain. `all` includes this bit. The flag is not a line in `z88dk-sccz80 -h`. | `WritingOptimalCode`, the opt-code-speed table. One row, with `-` for bytes and T-states. Checked `b86b73c`. Do not fill the sample number table. |
| `10a1a2ec5a`, `d9b95f9971`, `dce206781f`, `3b56837642`, `c7e2b24b74`, `62feefd5fe` | 80cc help text. Default standard is C23. `--std`, `--no-c23`, and `--reject` are in the language block. Where IX exists, `-fframe-pointer` is the default, and a function can be rendered against the stack pointer when that result is smaller or faster. Bare `--opt-code-speed` (`all`) expands `x / 10`. Other values are accepted and ignored. `--opt-jr-uncond` relaxes unconditional `jp` to `jr`. `--opt-disable` names stay in `src/80cc/OPTIONS.md`. `-mr6k` is the Rabbit 6000. | `Tool---80cc`, help paste. Strings are the tool text, including its semicolons. The August 2026 version stamp stays. `Compilers`, 80cc **Standards**. `Compiler-support`, the frame-pointer sentences. `README.md` 80cc bullet. Checked `b86b73c`. |
| `84fe7df037` (#3430, closes #3426). Files `creat.c`, `getfcb.c`, `open.c` | Classic `open` returns `(int)fc`, the FCB address. Failure is `-1`. An append seek must use that address, not the slot index. `O_RDONLY` is 0, so the read-only test is `(flags & 3) == O_RDONLY`. | `Platform---CPM`, file access. Test `fd == -1`. Checked `b86b73c`. |
| `84fe7df037` and `libsrc/newlib/fcntl/z80/asm_vopen.asm` | Newlib `open` returns a small file number (`hl` = fd) or `hl` = -1. It does not return the FCB address. The asm file is the current tree. This merge does not edit it. | `Newlib_File_IO_and_FatFs`, after Related. One sentence and a link to `Platform---CPM`. Checked `b86b73c`. |
| `90d99177d9` | `+cpm -subtype=prl` and `z88dk-appmake +prl` build an MP/M page relocatable `.prl` from images linked at `0x100` and `0x200`. | `Platform---CPM`, subtype table. `Tool---appmake`, `+prl` line and changelog row. Checked `b86b73c`. |
| `e06bd6e9a3`, `6b1f5c343d` | `+cpm -subtype=abc800` is `+cpmdisk -f luxor --container=td0`. The disc is a TeleDisk `.TD0` for the Luxor ABC80 and ABC800. There is still no `+abc800` appmake target. `+abc80` remains. | `Platform---CPM` hardware bullet. `Platform---Luxor-ABC800` after the HEX sentence. `Platform---Luxor-ABC80` after the bas/bac sentence. Checked `b86b73c`. |
| `516c03814a` (#2162) and later `204d55162a`, `b9fa3f2974`, `bd8913e96a`, `8456486e43` | `+ti83p` opens a calculator variable as a file. A bare name is an AppVar. A type letter and a colon select an existing variable. Letters in `ti_name.asm`: A, P, R, C, L, M, E, S, I, G, O. Only an AppVar is created, and only with `O_CREAT`. The mode is ignored. An archived write fails. `O_TRUNC` on a fixed-size type fails. A write past the end of a fixed variable writes no bytes. A resizable RAM variable grows. The example is `examples/ticalc/files.c`. The current tree wins over the first merge. | `Platform---TI-Calculators`, new "File access" under TI-83 Plus. Checked `b86b73c`. The section is shorter than the example comment. |
| `a0124593a5`, `2c67048084` (#3283), `5c51b428a2` | New appmake targets `+mz800` (`bin2mz800`), `+pc6001mk2` (`bin2d88mk2`), and `+spc1500` (`bin2spc15`). The live `+` list on this tree is 92 lines. | `Tool---appmake`, the `+target` list and the changelog table. Checked `b86b73c`. The platform pages for those machines are already the wiki commits above. No second recipe. |

### Skipped

| Source | Why it was left closed |
|--------|------------------------|
| `1637d2f16b`, `e44d988831` | Unsigned-char cast-add fold. No wiki sentence states the old add. |
| `af7d82e72d`, `ddf7c02fde` | 8085 copt guards for stack offsets and a byte-shift store. No page states the old offset. |
| `725f7f541f`, `3a0b12e6a3` | A parameter does not hide a typedef in the next declaration. A local can hide a typedef. The note is in the compiler. No wiki sentence states the old hide. |
| `e91e04aa3a`, `9658cf9ea8` | A folded comparison has type int. No page states the old type. |
| `37960a1a59` (#3279, merged 2026-11-10) | Version stamps and `changelog.txt`. `installation` names v2.2 only as an old compile failure. No page states the previous version as the current release. Do not copy the changelog list. The earlier open-PR row is closed by this merge. |
| #3345 | CP/M `clock()` magnitude and IX. `time.md` has an empty `clock_t clock(void)` heading. The new contract was not written onto that empty heading. |
| 80cc parity repairs in this range (specifier order, block typedef, parameter scope, parenthesised declarators, trailing storage, `__func__` shape, VLA denial text, const-store diagnostics) except the rows above | The user-visible standard and the `__STDC_NO_*` macros are the Compilers and Compiler-support rows. No page states the old diagnostic. |
| `378f83d84b`, `43e52ad9fe`, `67c6c15880`, `e73f01ed84`, and the other benchmark pastes | Recorded ticks. `methodology-measure` owns them. `Benchmarks` and `WritingOptimalCode` already show numbers. This pass does not refresh those tables. |
| `2d933257ab`..`71b52c6ee4`, except the rows in this section | Compiler, test, library, and host commits (including ticks RC2014 model changes). No wiki sentence states the old behaviour. |

### Closed issues since 2026-11-09

The search `closed:>=2026-11-09` returned 80 issues. The issue title is a filter. The merged patch is the fact. Rows below are the titles that name a target, file I/O, or a behaviour a page states. The other closed issues are the grouped skip above.

| Source | What the patch says | Page |
|--------|---------------------|------|
| #1144 | Designated initialisers. Parsed with `99b365a1c1`. | `Suite-deficiencies`. Checked `b86b73c`. |
| #912 | ABC80 and ABC800 disc image. Parsed with `e06bd6e9a3` and `6b1f5c343d`. Native `+abc800` still has no appmake. | `Platform---Luxor-ABC80`, `Platform---Luxor-ABC800`, `Platform---CPM`. Checked `b86b73c`. |
| #2160, closed by #2162 `516c03814a` | TI variable files. The earlier open-PR row for #2162 is closed by this section. | `Platform---TI-Calculators`. Checked `b86b73c`. |
| #3426, merge `84fe7df037` | Classic CP/M `open` bugs. Parsed above. | `Platform---CPM` and `Newlib_File_IO_and_FatFs`. Checked `b86b73c`. |
| #3345 | Parsed in Skipped. | No edit. |

### Open pull requests at this scan

Do not write these onto the wiki until they merge.

| Source | What the patch says | Page when it merges |
|--------|---------------------|---------------------|
| https://github.com/z88dk/z88dk/pull/3433 | 80cc inlining, block copy and fill, loop tests, and frame access. Not merged. `doc/80cc_c23.md` on this HEAD does not include that inlining sentence. | Do not add the inlining claim. |
| https://github.com/z88dk/z88dk/pull/3318 | Draft. 80cc as the default compiler. Not merged. | Do not say 80cc is the default. sccz80 stays the default in the README and on `Compilers`. |
| https://github.com/z88dk/z88dk/pull/2850 | Still open. The earlier Vz200 row still applies. | `Platform---VZ200`. No edit until merge. |
| https://github.com/z88dk/z88dk/pull/2155 | Still open. Host debugger. The earlier row still applies. | No platform page. |

## Parsed patches — product commits `71b52c6ee4`..`3e7b1f9af0`

Added **2026-12-26**. Product HEAD at that pass is `3e7b1f9af08bfe47a8130bd4b449fc1ac83d2850` (merge of #3453). The docs tip is `081744172a`. The wiki clone at the start of that pass is `b86b73c`. Page sentences from that pass are wiki `50f58e1` and `c78ae9a78d`. `c78ae9a78d` is on origin.

Follow-up on `081744172a`. The zsdcc CPU list, the zsdcc identifier sentence, the sccz80 section 3b intro, the zcc Reference paste, and the Clang-support links are wiki `133824032406`. `<fenv.h>` is the floating-point environment header. Section 3b names architectural and ABI gaps. Section 3a rejects variable-length arrays, variably modified types, and compound literals. That follow-up commit is local. It is not on a remote.

The hunk is the fact. A subject is only a filter. Rows below are the language merges that change a compiler sentence. The rest of this range is the skip line.

| Source | What the patch says | Page |
|--------|---------------------|------|
| `8a9e47a69b` (#3445), first-parent diff in `src/sccz80` | `declinit.c`, `expr.c`, `plunge.c`, and `primary.c` change static offsets, pointer scale, unary plus, `sizeof`, and narrow unsigned bit-field promotion. | [sccz80](Compiler---sccz80) gaps. The old "rejected" list is not restated. Checked `c78ae9a78d`. |
| `e0f88c5e2a` (#3447), first-parent diff in `src/sccz80` | `declparse.c` accepts `long double` as `double`. The same diff adjusts a function parameter to a pointer, a K&R struct parameter, a label that is a typedef name, and an incomplete tentative array. The guide changes four lines. | `Compiler---sccz80` and the architecture guide section 3. `long double` is not a rejected C99 item. Checked `c78ae9a78d`. |
| `4079ded233` (#3449), first-parent diff in `src/sccz80` | `declparse.c` and `expr.c` add block tags, enumerator scope, implicit int, a static string address offset, and an integer subscript on the left of the brackets. The guide changes eight lines. | `Compiler---sccz80`. No page stated the old rejection as the current rule. Checked `c78ae9a78d`. |
| `3e7b1f9af0` (#3453), first-parent diff in `src/sccz80` | `const.c` and `declinit.c` accept an unbraced subaggregate and a wide literal of 16-bit code units. | `Compiler---sccz80`. Wide literals leave the rejected list. Checked `c78ae9a78d`. |
| This pass, guide section 3b | The guide's rejected list still named `_Bool`, wide literals, character UCN escapes, and digraphs. Probes on `3e7b1f9af0` accept those. Digraphs are rewritten by `z88dk-ucpp`. Remaining gaps are struct return, `auto`/`register` after the type, identifier UCN, multi-file `inline`, a second partial designator, `<complex.h>`, `<tgmath.h>`, `<fenv.h>`, and classic `stdarg`. | Architecture guide section 3a and section 3b. `Compilers` standards cell. `Compiler-support` sccz80 sentence. The guide in this follow-up splits `<fenv.h>` from the complex kind. Wiki `133824032406` qualifies the section 3b intro. |

### Skipped

| Source | Why it was left closed |
|--------|------------------------|
| `71b52c6ee4`..`3e7b1f9af0`, except the four merges above | 80cc code generation, sccz80 peepholes, host tools, and tests. No platform page states the old behaviour. `-compiler=x80cc` was already a section on `Compiler-support`. This pass adds the accepted names to `Tool---zcc`. The Reference paste matches `zcc +zx -h` on this tree. The stamp is `v28020-3dd68e40c4-20261223`. The Usage line is written as `zcc`. The `-compiler` line still prints `script`. Checked `133824032406`. |

## Parsed patches — product commits `3e7b1f9af0`..`1b088ef8a4`

Added **2026-12-27**. Product HEAD is `1b088ef8a4` (merge of #3468). Wiki clone at the start of this pass is `811f3df` (one commit after `133824032406`). Page sentences written in this pass are wiki `e0f3f93` on branch `fm/z88dk-docs-final` in `wiki-scratch/z88dk.wiki`. That commit is local. It is not on a remote.

The hunk is the fact. `Tool---zcc` was checked against fresh `zcc +zx -h` on this tree. The Version stamp is `v28020-3dd68e40c4-20261223`. The `-compiler` line prints `(sccz80,sdcc,ez80clang,80cc,multi,script)`. `script`, `xcc`, `x80cc`, and `llvmz80` were checked in `src/zcc/zcc.c`.

### Wiki commits `133824032406`..`811f3df`

| Source | What the patch says | Page |
|--------|---------------------|------|
| `811f3df` | Renames the heading `--reserve-regs-iy__` to `--reserve-regs-iy`. | `Suite-deficiencies`. Already the page. Checked `e0f3f93`. |

### Product commits that change a page

| Source | What the patch says | Page |
|--------|---------------------|------|
| `903066dfed`, `c852f7897e`, `771534c30b`, `34c5085ad5`, `dd3f4e1056`, `d0fbb5058e`, `6ff862dd33`, `cf91c8a0e5`, `4bac58748b`, `ab7657c07d`, `554c851b2e` | Wide strings: a cast converts a concatenated wide string, an array cast selects the element step, a wide string address initialises `void *` or a wide array, the address of a wide string is not a `char *`, a trailing comma and a later designator stay with the list, a wide string initialises a 16-bit pointer only, a wide literal concatenates and accepts braces, and an unbraced subaggregate takes elements from the enclosing list. | `Compiler---sccz80` "Language on this tree" wide paragraphs. Architecture Guide section 3a. Checked `e0f3f93`. |
| `1c42eeea64` | `&L"..."` is the array address. A 2-byte struct, a `char` array, and a pointer to one unit are not that array. `&L"..."[i]` is one wide unit. | `Compiler---sccz80` wide string sentence. Architecture Guide section 3a. Checked `e0f3f93`. |
| `cac3a7b343` | A file-scope object with the derived `st_<function>___func__` name is a second definition error, not the implicit `__func__` array. | `Compiler---sccz80` `__func__` paragraph. Architecture Guide section 3a. Checked `e0f3f93`. |
| `d62f373e54`, `6b0ba19ece` | Pointer arithmetic on a row of an array and on a constant pointer scales by the element size. A static initialiser cast tail can cross lines. | `Compiler---sccz80` pointer scaling sentence. Architecture Guide sections 3a and 8 current record. Checked `e0f3f93`. |
| `76b0e67ed9`, `cc10efd725`, `dbc8817420` | The unsigned-char shift and shift-xor stay on the 16-bit ladder. The byte matcher is deleted. The suite locks the wide ladder. The guide states the wide ladder. | No wiki page states the old byte path. Guide section 8 current record. Checked `e0f3f93`. |
| `0469c97b9a` (#3454) | A block `extern` names the file-scope object and cannot have an initialiser. An array of an incomplete struct is an error. A full operand stack is an error. The macro name is the defined flag. | `Compiler---sccz80` "C90 with gaps" covers the accepted forms. No old sentence. Guide current record. Checked `e0f3f93`. |
| `a22457f5b8` (#3457) | Drops the deferred store fields and dead fields, functions and duplicate paths. The language output is unchanged. | Architecture Guide current record. No wiki sentence names the dropped fields. Checked `e0f3f93`. |
| `66aceffe18`, `081744172a`, `a359a884e8` | Previous pass docs: sccz80 C90 and C99 gaps, struct return, designator and byte count, and the zcc help index. | Already recorded in the follow-up note above. Checked `e0f3f93`. |
| `90e1ed8895`, `bf8ed632bc` | Removes the dangling `c_fold_hold` test from the cast-tail scan and shares the static fallback constant attempt. No user-visible language change. | No page. |
| `effa673ec8`, `2d9fcf7234`, `de188916a3`, `39600dfbd3`, `68eadc0c41` | Calls through function pointers: `(*pp)(x)`, `q = *fp` and `(***fp)(x)` load the pointer; arguments, register arguments and results follow the pointer type, including signed char and `__z88dk_fastcall`; a stepped pointer stays correct among call arguments. | `Compiler---80cc` function pointer paragraph. `Compiler-support` 80cc calling conventions. Checked `e0f3f93`. |
| `c9d25c51a6`, `77825e575d`, `644758875a` | `__func__` is a `const char` array with function name length plus the NUL. A local hides it. A file-scope use is unknown. A wrong-shape object with the derived name is not the predefined identifier. | `Compiler---80cc` `__func__` paragraph. `doc/80cc_c23.md` C99 `__func__` row. Checked `e0f3f93`. |
| `8fc9d7d8b0`, `d556ed7260`, `cd84906586`, `f76c9992c7`, `4854b8738e` | An automatic aggregate initialiser that reads its own object sees it zeroed, with leaves stored in list order. A long list is block-zeroed before its explicit leaves are stored. A global leaf is allowed. | `Compiler---80cc` initialiser paragraph. `doc/80cc_c23.md` Run-time initialisers row. Checked `e0f3f93`. |
| `9bc84a5e5f`, `9041a6d331`, `1b247f5f43` | A block `extern`, block enumerator, enum tag and block typedef have block scope. A block typedef takes no frame space. A second storage class and a block `extern` initialiser are errors. | `Compiler---80cc` block scope paragraph. Architecture Guide / `doc/80cc_c23.md` Conformance details. Checked `e0f3f93`. |
| `52d4483d6b`, `1ec897e2b7`, `3074c10f24`, `72e7ce6941` | Type specifiers may come in any order. A storage class may follow a qualifier or type keyword. A parameter is in scope for later declarators. `far`, `near`, `register` and `auto` are object names once in scope. | `Compiler---80cc` block scope and specifier paragraph. `doc/80cc_c23.md` Older code and Conformance details. Checked `e0f3f93`. |
| `285f8ff850`, `4346529dab`, `b07a76e9ab` | Stacked labels all name the loop that follows. Stacked loop names use the whole name buffer. | `Compiler---80cc` language overview and `doc/80cc_c23.md` named loops row. No old sentence. Checked `e0f3f93`. |
| `f8764dacc3`, `f042390977`, `e09401a240`, `bedeb26ab4` | A dense word switch of 3 or more cases over a span of at most 256 can use a bias, bounds check and indexed jump table. The size rule compares against the compare chain or `l_case`. The live pointer survives a dispatch or loop exit. | `Compiler---80cc` and `Tool---80cc` jump table sentences. `doc/80cc_c23.md` Switch dispatch. Checked `e0f3f93`. |
| `037306bfa8`, `0e228dcdd9`, `b1546faf49`, `3ff06ba5bb`, `bf68cb6d94`, `bfd1ee53a3`, `23e907fab9`, `46148584d0`, `ac4be22886`, `10a9f068d3`, `cd94422ae1`, `57cce27c97` | 80cc codegen and type fixes: `_Float16` store conversion, first member/element type, address-constant static pointer, constant pointer step, use counts, bit-field compound assignment, unsigned `sizeof`, narrow bit-field int type, scaled static address, row pointer difference, call result cleanup, constant divide, and values over calls. | No wiki sentence states the old result. `Compiler---80cc` language overview remains the pointer. No edit beyond the pointer and call paragraphs. |
| `57b7951aba`, `65cbb0054f`, `b1898148fe`, `f71c1dc6d0`, `d8ff066171`, `b61f0aa943`, `74d8165a99`, `f4ea896df7` | 80cc byte spill, char compound assignment, loop counter and `while (n--)` codegen fixes, plus the r800 ADR figures. | No wiki sentence states the old codegen. No platform page. |
| `f0f504ac00`, `a770d90ffa`, `dde9253980`, `954628436c` | 80cc inlining: a static function with one call from a text scan, small unmarked functions, costed on an optimised clone, and a clone free fix. | `doc/80cc_c23.md` Inlining already states the rules. No wiki page change. |
| `725f7f541f`, `3a0b12e6a3` | sccz80: a parameter does not hide a typedef in the next declaration, and a local variable hides a typedef of the same name. | `Compiler---sccz80` "C90 with gaps" covers the accepted forms. No old sentence. Guide section 3 current record. Checked `e0f3f93`. |
| `c4821ec769` (older than this scan) | The zsdcc baseline is SDCC 4.6.0 r16639 in `src/zsdcc/readme.md`. `Tool---zsdcc` named 4.5.0 r15248. | `Tool---zsdcc`. Checked `e0f3f93`. |
| Probes at `1b088ef8a4` (2026-12-27) | sccz80 promotes an int operand to long and calls `l_long_add` in mixed arithmetic. Constant subexpressions fold, so `1 + j + 3` and `j + 1 + 3` both emit `j + 4`. The help stamps on `Tool---sccz80` and `Tool---80cc` are updated to the tree binaries. | `Suite-deficiencies`, `pi`, `Tool---sccz80`, `Home`, `Glossary`, `Getting-Started`. Checked `e0f3f93`. |
| `cafc7ebcb4` and tree at `1b088ef8a4` | 80cc passes the far object, far call and far split tests. Far pointers are not sccz80-only. Math32 and Math16 C helpers for stack-only cores are built with sccz80, and zsdcc is Z80-only. | `More-Than-64k`, `Math32`, `Math16`. Checked `e0f3f93`. |

### Skipped

| Source | Why it was left closed |
|--------|------------------------|
| `1cb17e7186` | `appmake +cpmdisk`: a last directory entry keeps its length. No page states the old length. |
| `83f7d226bf` | z80n `l_mult.asm` optimisation. No page states the old sequence. |
| `f5ef1bc045`, `56910e28e0`, `20d9e16738`, `8624aa7082`, `e0df47992f`, `fac62b1621`, `1fc522ee7e`, `e9edb473c2`, `d4e6ba3f22`, `44e969fdc9`, `e9747732ca`, `1bafbe6644`, `6a6c276f2c`, `658535be6b`, `190fea9a17`, `d269ee2751`, `8ca59f3c20`, `afef42a67e`, `31aa3415e4`, `ba3becf1ad`, `4678131136`, `08a86fcc1a`, `619c2ceb1f` | sccz80 maintainability, removed debug macros and duplicate paths, plus the guide count refresh. No platform page states the old behaviour. |
| `d8ff066171`.. `b1898148fe` and the other 80cc commits in `3e7b1f9af0`..`1b088ef8a4` not named above | Codegen, register allocation, ADRs, tests, and host tools. No platform page states the old behaviour. |

### 80cc rows backfilled for pages edited in this pass

These commits landed before `3e7b1f9af0` and were in the previous pass's skip line. The pages now state their user-visible result. Checked `e0f3f93`.

| Source | What the patch says | Page |
|--------|---------------------|------|
| `de188916a3` (#3429), `effa673ec8`, `2d9fcf7234` | Function pointer calls load the pointer and follow its type; signed char and fastcall arguments and variadic counts survive; a stepped pointer stays correct among call arguments. | `Compiler---80cc`, `Compiler-support`. |
| `8fc9d7d8b0`, `d556ed7260`, `cd84906586`, `f76c9992c7` | An aggregate initialiser sees its object zeroed and stores leaves in list order. A long list is block-zeroed. | `Compiler---80cc`, `doc/80cc_c23.md`. |
| `c9d25c51a6`, `77825e575d`, `644758875a` | `__func__` is a const char array, hidden by a local, unknown at file scope, and not replaced by a wrong-shape global. | `Compiler---80cc`, `doc/80cc_c23.md`. |
| `285f8ff850`, `4346529dab`, `b07a76e9ab` | Stacked loop labels all name the loop that follows. | `Compiler---80cc`, `doc/80cc_c23.md`. |
| `1b247f5f43`, `52d4483d6b`, `1ec897e2b7`, `3074c10f24`, `9041a6d331` | Block typedef, any-order specifiers, trailing storage class, parameter scope, second storage class and block extern initialiser diagnostics. | `Compiler---80cc`, `Compiler-support`, `doc/80cc_c23.md`. |
| `f042390977`, `e09401a240` | Dense word switch jump table under the size rule and live pointer across its dispatch. | `Compiler---80cc`, `Tool---80cc`, `doc/80cc_c23.md`. |
| `f0f504ac00`, `a770d90ffa`, `dde9253980` | 80cc inlining rules in `doc/80cc_c23.md` already checked against the tree. | `doc/80cc_c23.md`. |
