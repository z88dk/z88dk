TODO
====

- Preprocessor gets initial cpu and float type from input arguments
- Preprocessor keeps the internal cpu and float type and defines the
  predefined constants for each
- Preprocessor parses SETFLOAT and SETCPU internally
  move these from the Directives parsing to the preprocessor

# Features implemented that do not exist in z80asm1

- '_' as digit separator in numbers
- EXITM aborts REPT, REPTI and REPTC blocks
- SETCPU to select CPU from the source file

# Features posponed to after production

- <> and "" semantic in #include as in cpp
- include file without quotes
- -E option to dump preprocessed source file
- #pragma once detection

# Help from z80asm1 with options still not done

Usage:
  z80asm [options] { @<modulefile> | <filename> }

Preprocessor Options:
  -m4[=]OPTIONS         Pass options to the m4 subprocess

Code Generation Options:
  -m[=]CPU              Assemble for the specified CPU, default z80, one of:
                        *, 8080, 8080_strict, 8085, 8085_strict, 
                        ez80, ez80_strict, ez80_z80, ez80_z80_strict, 
                        gbz80, gbz80_strict, 
                        kc160, kc160_strict, kc160_z80, kc160_z80_strict, 
                        r2ka, r2ka_strict, r3k, r3k_strict, r4k, r4k_strict, 
                        r5k, r5k_strict, r6k, r6k_strict, 
                        r800, r800_strict, 
                        vm1, vm1_strict, 
                        z180, z180_strict, z80, z80_strict, z80n, z80n_strict
  -no-synth             Do not assemble synthetic opcodes
  -float[=]FORMAT       Set default float format, one of:
                        genmath, math48, ieee16, ieee32, ieee64,
                        z80, zx81, zx, z88, mbfs, mbf40, mbf64, am9511
  -opt-speed            Optimize for speed
  -debug                Add debug info to map file

Libraries:
  -L[=]DIR              Add directory to library search path
  -x[=]FILE[.lib]       Create a library file.lib
  -l[=]FILE[.lib]       Use library file.lib

Binary Output:
  -O[=]DIR              Output directory
  -o[=]FILE             Output binary file
  -b                    Assemble and link/relocate to file.bin
  -split-bin            Create one binary file per section
  -d                    Assemble only updated files
  -R                    Create relocatable code
  -reloc-info           Generate binary file relocation information
  -r[=]ADDR             Relocate binary file to given address in decimal or hex
  -f[=]BYTE             Default value to fill in DEFS in decimal or hex

Output File Options:
  -s                    Create symbol table file.sym
  -l                    Create listing file.lis
  -m                    Create address map file.map
  -g                    Create global definition file.def

Appmake Options:
  +zx81                 Generate ZX81 .P file, origin at 16514
  +zx                   Generate ZX Spectrum .tap file, origin defaults to
                        23760 (in a REM), but can be set with -rORG >= 24000
                        for above RAMTOP

# Complete help from z80asm1
Help Options:
  -h                    Show help options
  -v                    Be verbose

Preprocessor Options:
  -IXIY                 Swap IX and IY registers
  -I[=]DIR              Add directory to include search path
  -D[=]SYMBOL[=VALUE]   Define a static symbol in decimal or hex
  -ucase                Convert identifiers to upper case
  -raw-strings          Double-quoted strings may include any character
                        except double quotes
  -m4[=]OPTIONS         Pass options to the m4 subprocess

Code Generation Options:
  -m[=]CPU              Assemble for the specified CPU, default z80, one of:
                        *, 8080, 8080_strict, 8085, 8085_strict, 
                        ez80, ez80_strict, ez80_z80, ez80_z80_strict, 
                        gbz80, gbz80_strict, 
                        kc160, kc160_strict, kc160_z80, kc160_z80_strict, 
                        r2ka, r2ka_strict, r3k, r3k_strict, r4k, r4k_strict, 
                        r5k, r5k_strict, r6k, r6k_strict, 
                        r800, r800_strict, 
                        vm1, vm1_strict, 
                        z180, z180_strict, z80, z80_strict, z80n, z80n_strict
  -no-synth             Do not assemble synthetic opcodes
  -float[=]FORMAT       Set default float format, one of:
                        genmath, math48, ieee16, ieee32, ieee64,
                        z80, zx81, zx, z88, mbfs, mbf40, mbf64, am9511
  -opt-speed            Optimize for speed
  -debug                Add debug info to map file

Libraries:
  -L[=]DIR              Add directory to library search path
  -x[=]FILE[.lib]       Create a library file.lib
  -l[=]FILE[.lib]       Use library file.lib

Binary Output:
  -O[=]DIR              Output directory
  -o[=]FILE             Output binary file
  -b                    Assemble and link/relocate to file.bin
  -split-bin            Create one binary file per section
  -d                    Assemble only updated files
  -R                    Create relocatable code
  -reloc-info           Generate binary file relocation information
  -r[=]ADDR             Relocate binary file to given address in decimal or hex
  -f[=]BYTE             Default value to fill in DEFS in decimal or hex

Output File Options:
  -s                    Create symbol table file.sym
  -l                    Create listing file.lis
  -m                    Create address map file.map
  -g                    Create global definition file.def

Appmake Options:
  +zx81                 Generate ZX81 .P file, origin at 16514
  +zx                   Generate ZX Spectrum .tap file, origin defaults to
                        23760 (in a REM), but can be set with -rORG >= 24000
                        for above RAMTOP

# Git log from z80asm2_cpp branch

commit 11c5c90933a61c03b2049f08ab9adc669321a3b6
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Sep 6 13:25:08 2026 +0100

    Fix similar problem as in z80asm1
    32-bit constant with bit 31 set was truncated to zero

commit 3c3763b20e679ce6542a58ca372516b00adc30a5
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Sep 6 11:31:50 2026 +0100

    Add support to vm1

commit fbf6779ec6b1a88e9251b3608be8a31cfab9e8a2
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Aug 10 09:01:39 2026 +0100

    Start of phase 2 of the linker, SectionLayout
    Submitted spec for review in #1578

commit 6792f573642bd433aa707a6b012da66c97b4798c
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Aug 9 22:46:57 2026 +0100

    Rename phase 1 of the linker to ModuleResolver

commit e5e5c1afc3eb0810809e9c2fee148156b56f3dc3
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Aug 8 21:27:48 2026 +0100

    Add linker symbol resolution and module puller

commit 3762bb176fe4255b821fad97a5a8821702988520
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Aug 7 15:09:54 2026 +0100

    Add git hash and tribute to original writer to copyright screen

commit 8826fdda54db6e650cf400c1d141b81097724966
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Aug 7 11:41:58 2026 +0100

    Add search of libraries in -L path and detection of unexistent libraries

commit 244ca00f3a69195d41dedab986a8722d74fe59f4
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Aug 6 15:09:24 2026 +0100

    Use the cpu list from ObjModule instead of hard-coding

commit a1bc15667eabc2f31e03c627ce81859728e751fa
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Aug 5 23:24:26 2026 +0100

    Install ObjModule.pm and z80objcopy.pl

commit 4c17885245f5ecc0fa0362215ac6628769b86ee4
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Aug 5 23:04:41 2026 +0100

    Fix compilation in MSVC

commit 2ef5a238155023668d628584ef814707a58d5f8c
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Aug 5 16:52:26 2026 +0100

    White box tests for object file loading

commit e1faed98cae1b1e5511dee6365ea14a881382e25
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Aug 4 19:54:39 2026 +0100

    Fix tests to run in msys2

commit e978daf6b4d1dfab878b8f5016ce09b9d20059ec
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Aug 4 17:11:50 2026 +0100

    Fix tests to run in Arch Linux

commit 1a0feee99749b99b98f03223542a0d26ee4a84a7
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Aug 4 06:30:38 2026 +0100

    Fix bug in z80objcopy.pl: relocations
    can only be written from version 19 onwards.
    Default version is 19.

commit 336f0f71ff2b9c393cf280adf09393d14ebbd91f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Aug 3 21:48:42 2026 +0100

    Rename z88dk-z80objcopy.pl to z80objcopy.pl

commit 03a52b6b74fd876cea8239017c055658cee125a9
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Aug 3 21:05:21 2026 +0100

    Make ObjModule.pm independent from source tree

commit 67ae4a62a0159a147fe0cda6c35b4f96c26ea0ca
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Jul 30 22:38:24 2026 +0100

    WIP white box tests for object files loading

commit 4b8383e015a80d501fdba0b78ce4eca417539963
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Jul 30 20:42:57 2026 +0100

    normalize slashes in the command only, not in the arguments,
    so that Strawberry Perl is able to start build/Debug/z88dk-z80asm.exe

commit fca92755f6004fa5b493b1ad2c0099c72045eec1
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Jul 29 00:42:49 2026 +0100

    Add Debug and Release builds, to prepare to add white box test code
    to the main executable only in Debug builds, and to install
    the Release build

commit 442590b56a208600a1cbca38114db3b314a57ef5
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Jul 27 05:54:08 2026 +0100

    Add lazy loading of object and library files for the linker

commit 7872e561a5fb98e4fe5d70f87f4d32f705292085
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Jul 27 06:55:05 2026 +0100

    Add regression tests for #3024: $ was not regarding PHASE

commit 2670b50cc5f4c3c2f5949c91f88c83dbe4522dae
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Jul 16 22:08:23 2026 +0100

    Add reading/writing of new object file format v19

commit b44da037e650d01340e9e8b747edb952cc1c9984
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Jul 13 22:00:41 2026 +0100

    Add cast to pass compilation on MSVC

commit 2f3ea4987ab5274a218a6d87dbb969ba7fa15f24
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Jul 13 21:37:54 2026 +0100

    Update tests for the new output of z80nm

commit 08980d9036d10d5d558f5697f33030e8e8fb9962
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 26 11:14:24 2026 +0100

    Add install target

commit 5c478682b7fdc002b9e87e283cad2b17725e61fa
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 26 10:57:26 2026 +0100

    WIP linker; put on hold, because we need v19 of object file format

commit 581ead6e5ec8af5bd346d8577ec7c8c86aa6c381
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Jun 25 20:28:53 2026 +0100

    Read object files

commit 32305ae132a4624f321a315b5bc46a2317155f03
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Jun 23 23:03:45 2026 +0100

    Write object file result of the assembly

commit 5801c55d9044cdd34767cc8dd701c1fadde577d0
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Jun 24 22:53:57 2026 +0100

    Add release_assert
    assert is removed in the release builds in MSVC; replace by
    release_assert that is not removed

commit 86cd93d7df60e502f970199a0154a9be0f185d2f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Jun 23 19:18:35 2026 +0100

    Add SourceLoc to builtin symbols

commit 8a7d4fd05b78d97e4f19e709bf519be9534812df
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Jun 23 18:50:50 2026 +0100

    Fix -MD to use the list of included files, so that also BINARY files are referenced

commit f8bb233c946ec26f2dc46e54c93cc4b6f389fd34
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Jun 21 23:37:42 2026 +0100

    Add -MD option to output list of dependencies for Makefile

commit c19d4e04eeeec55fcca219340d5ee321ed74eb41
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Jun 21 22:34:33 2026 +0100

    Patch constant expressions before object file generation

commit 9ae64b1aba48c4ec12ff0d1d557af2d389eaa21c
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Jun 21 19:16:41 2026 +0100

    Add promotion of JR to JP if distance is too far

commit 445cf6ef40b476c5e76f0cd1f783b2f59219b045
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Jun 21 16:25:07 2026 +0100

    Compute expressions

commit bd0deac34e1d1a920f78bfc5e55f8de7b1131464
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Jun 21 00:10:36 2026 +0100

    Compute assembly layout

commit 06bb1771f66aec2019a9301f5bc13d5e8f17d9bb
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Jun 20 11:59:57 2026 +0100

    Resolve local labels

commit 8fccb5b2fc419226042cbf8a1e6a5b423fc3e9bc
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Jun 16 21:22:27 2026 +0100

    Add symbol collection

commit 7e34a5b53577a705535b10b43efbaf88a14453d4
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Jun 15 22:57:52 2026 +0100

    Rename ast.cpp/ast.h to ir.cpp/ir.h as it will contain all the
    intermediate representation of the assembler

commit c3e3425e23acfd045067f3d7b9625226addfecf4
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Jun 15 21:47:44 2026 +0100

    Add type for expression evaluation result and expression tokens
    needed for the next stages

commit 3c035ad23c3575281e9d2dc8217681e341c4c088
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Jun 14 15:02:22 2026 +0100

    Add PHASE, DEPHASE directives

commit c26ace8a1f8124dc885c898aef5b1eb80a123866
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Jun 14 14:30:34 2026 +0100

    Add LSTON and LSTOFF directives

commit 0d822f3d3f16e66f9ec96e768cc554b215dc4664
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Jun 14 12:36:43 2026 +0100

    Add INVOKE directive for ti83 and ti83plus

commit f53cfeff5c5677f4f57e5ee66f27abd1445d9d99
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Jun 14 11:28:53 2026 +0100

    Add ti83 and ti83plus as CPUs equivalent to the z80

commit dc122d20364fc869cff3dd17c3dea42a1460bdb9
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Jun 14 11:03:51 2026 +0100

    Add FPP directive

commit b6816ec2e6bc83d205d5a99d42346932333dcb67
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 12 17:31:02 2026 +0100

    Add SETFLOAT and FLOAT directives, and -float command line option

commit 56c3f4176194cc32d3f35824bcec584841a34a4b
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 12 16:56:09 2026 +0100

    Add LIB, XREF, XLIB, XDEF directives

commit 3330df81ccd75d05ad6feba901a4786e632c097a
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 12 16:43:09 2026 +0100

    Refactor the three node types for Public, Global and Extern
    to a single node type SymbolDeclareStmt

commit faaf54e26389e46ff06e82158227b98f50e95ba6
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 12 15:57:06 2026 +0100

    Fix bug in macro expansion with macro calls in the macro arguments
    Inner macro was not being expanded.

commit d19d4acfe142fd48b03a47e3e7a92bde9d24c501
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 12 15:14:51 2026 +0100

    Add z80n MMU directive
    Fix bug where result of macro expansion was not being checked for directives

commit 6539a3305805d01be6afa9b80d421fa55f97b00a
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 12 11:04:37 2026 +0100

    Refactor constant argument parsing
    Refactor emitting of DEFB instructions

commit 5f37816099282ef851589ac0f29bb8d3cbba355a
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 12 00:27:35 2026 +0100

    Normalize error messages, refactor DMA

commit fb7abc76e88159aa2352b6949824727a5486559f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 12 00:17:30 2026 +0100

    Fix bug in DMA.WRx missing argument error points at last argument
    instead of first missing one

commit f7631be2ecb6a776b80e708c52a760276f0c7520
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Jun 6 19:08:19 2026 +0100

    Add z80n DMA
    Add better error message when expression is expected

commit 04f3cefff5bbb23a290841e49025e3e9a137f335
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Jun 6 19:04:10 2026 +0100

    Add centralized range checks for copper unit.
    Fix CU.MOVE value range to -128..255.
    Add check for CALL_PKG not available on Rabbits (no RST $08)
    Add checks for all CU.* only available on z80n

commit 84e6b528a2040d7202108e1a8dead6a2e6a7ffe8
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Jun 6 12:44:18 2026 +0100

    Compute CU_WAIT and CU_MOVE expressions at preprocessing time

commit f3e77dcd03d6113699ec2f98e3398fb68112f448
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Jun 6 12:03:52 2026 +0100

    Compute CALL_PKG expression at preprocessing time

commit 8ecb89aa2df23a219a6322251f0dd74ba94581a5
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Jun 6 11:54:38 2026 +0100

    Simplify CALL_OZ to expect a preprocessing constant expression

commit ce375c96939845eca8947dc65fa87f29e65dc92f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Jun 6 07:51:47 2026 +0100

    Add DEFVARS

commit 193938d507d69c835bb241ee27afd35108d7531c
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Jun 6 05:37:58 2026 +0100

    Add DEFS, DS

commit a38e29fa210bdfd3d15082ccfb255ed7f932e43d
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Jun 6 05:04:04 2026 +0100

    Add clarity to copper instructions selection and fix a location bug

commit eef68c7f602b4c4e8bedd743d316acaa9e46e407
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Jun 6 00:13:07 2026 +0100

    Add DEFGROUP

commit f3e7bc08d3cb77ab41181651e2ff4af910229fe2
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 21:05:52 2026 +0100

    Add DC

commit 2083a6996c41ad62f1a32f52a661e1f167531ea9
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 20:37:11 2026 +0100

    Add DEFQ, DQ, DWORD

commit 07efd7c37ca4b1debeb8c6e2f2a41163e46c8acf
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 20:20:33 2026 +0100

    Add DEFP, DP, PTR

commit d9bb6d0660b2b424e261e15047c42d379ab39c93
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 20:11:42 2026 +0100

    Add DEFW_BE, DW_BE, DEFDB, DDB, WORD_BE

commit ce847d1608b65a382768b2729d5b009ccffb5b1f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 19:56:34 2026 +0100

    Add DEFW, DW, WORD

commit 170a46c24bc2435599ca1a94393e51cb0c976e0b
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 19:47:00 2026 +0100

    Add DEFB, DB, DEFM, DM, BYTE

commit 13811545494b461bb1bf8fc978afffe97dc4a083
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 19:13:02 2026 +0100

    Add Spectrum Next copper unit CU.WAIT, CU.MOVE, CU.STOP and CU.NOP

commit 8e4d1609a7610445a8694b1aa58e5a1269a15aae
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 17:10:01 2026 +0100

    Add CALL_PKG

commit 1effd21fd95579b3c31cc6661a4f1c8a197c8a42
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 16:10:53 2026 +0100

    Add CALL_OZ

commit ffb3ba4f1d1bde87484cb7eba88e05eedd89d950
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 15:47:38 2026 +0100

    Add .ASSUME ADL=0/1

commit f89ba1c07441f2ffc7d33d338c52dc9ff5d5f04a
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 12:45:11 2026 +0100

    In the preprocessor generate the DEFC directive in the column of the
    original directive

commit f75219ac3d12818119ed0dcc5fd1bf072f45db0c
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 12:14:47 2026 +0100

    Separate cpu_id to one instance per layer, so that we don't have
    cross layer contamination with .ASSUME ADL=0/1

commit a32ef0ab74b73287858bd695abab028c9b50fc09
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 10:28:21 2026 +0100

    Add ALIGN

commit 14c524593f1858ddce3f87618f16cb42a9afc6ff
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 05:09:56 2026 +0100

    Add filler byte option

commit 8b54bab6a2ec63424137553b3dd29e75ede1f34a
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 04:05:51 2026 +0100

    Increase the MAX_EXPANSION_DEPTH so that a 64K blob can be included
    with BINARY without hitting the limit. Add tests.

commit 63564f0d84ed79840d2979135439c4887d3aea1e
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 03:26:10 2026 +0100

    Move the table location to eliminate the forward declarations

commit c579fb2a1aca377c12d24b122d20649e69df2257
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Jun 5 03:25:42 2026 +0100

    Map the EQU processor to DEFC

commit df92cd994703ea32023aeee3ec25d536cc6c6b96
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Jun 4 23:00:46 2026 +0100

    make tidy with wrap at column 80

commit b1f2ff0e32f9303afe3f889c5a76ec9e3ad615f1
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Jun 4 22:49:25 2026 +0100

    Normalize DEFC and EQU into DEFC name = expression

commit 618a0362ff778e4631447adbfeafb4d1314c8d0c
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Jun 4 22:20:01 2026 +0100

    Remove keyword flags for opcodes and directives, keep register and flags

commit 263c1d736101a21fc9fbb0287f3f8a5711633a7b
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Jun 4 21:12:29 2026 +0100

    Prevent multiple errors on the same statement by propagating status
    
    Add directives EXTERN, GLOBAL, PUBLIC, ORG, DEFC, MODULE, SECTION

commit 3b6fd8bd78265ab5ca15d3fd3a70f587f9b246eb
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun May 31 18:35:33 2026 +0100

    Add trie-based opcode parsing and tests

commit b420920ff9f971a5bcfb99df8522d8bb89af49ca
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Jun 3 18:21:01 2026 +0100

    Fix #2978: allow 0..7 as arguments to RST

commit 699f9ab13dda9ced8904074593107652d2d2cb71
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun May 31 18:21:51 2026 +0100

    Keywords must be expanded in lower case for synthetic opcodes to be valid
    
      EXTERN __Z80ASM__ADD_BC_A : CALL __Z80ASM__ADD_BC_A
    
    is not valid, as the library has lower case function names

commit ffc1d0a98796243c40673f2f1b6d9ce09c20ca58
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun May 31 16:59:25 2026 +0100

    Add signed8() and unsigned8() operators
    
    Add type cast operators to syntetic opcodes that expand 8-bit values
    into 16-bit ones, so that correct interpretation of signess can be done
    and warning messages for out of range can be issued.

commit b782a1ad4786f18b720a32cd73960c94375ca390
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun May 31 12:06:02 2026 +0100

    Fix bug: cannot delete *.i in make clean, there are *.i test input files

commit 556ae3ef9c7605f674b34701f6cc421115dbb977
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat May 30 11:16:35 2026 +0100

    Create synthatic element for LocalLabel

commit f9afb789906df73b89ab772f12e59af05d3be329
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri May 29 22:49:19 2026 +0100

    Parse labels

commit c853fc8be4861af8c862014fb2c991d214515be4
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri May 29 11:37:16 2026 +0100

    Handle global, local and fully-qualified labels in the lexer
    The parser only handles Identifier, the semantic action for labels
    will have to look for the '@' and interpret local labels.

commit f151c2ff409820ac0391384288f2e96f489101c0
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri May 29 11:48:13 2026 +0100

    Add test to verify all source files are 7-bit clean

commit aaf2c9a44205b2f85bf8c04962cc85b0f7e79204
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue May 26 23:55:47 2026 +0100

    Remove heuristic to find span of an operand, by parsing an expression
    with the Pratt parser.
    
    This solves the bug that was committed earlier:
      HLA_ProgramBuilder::collect_operand_tokens() tries to heuristically guess where a
      comparison operand ends inside %IF conditions, and may consume too many tokens
      (e.g., parsing A > (10 && A) instead of stopping at &&).
    Fix:
      Replace the heuristic token collector with a restricted expression RD parser that
      accepts the full expression grammar minus comparison and logical operators.
      This parser becomes the operand grammar for %IF comparisons:
      comparison := restricted_expr cmp_op restricted_expr
      The boolean condition parser (&&, ||, !) remains unchanged and wraps comparisons
      as before.

commit eca3d6a64fb0bf28e1bdbd477ae100053f3f8854
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue May 26 22:25:17 2026 +0100

    Replace Recursive Descent parser for expressions by a Pratt parser
    in preparation for the next bugfix

commit 6c52a2c8abc9b5220286fd0412335659182aa0e2
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue May 26 21:46:21 2026 +0100

    eval_const_expr / eval_if_condition : receive ParseLine instead of tokens+pos,
    then ExprParseContext may be removed, it is the same as ParseLine

commit 6197a902307d116f31f7c779d3e1f071e080d490
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon May 25 22:34:49 2026 +0100

    Output of preprocessed text to file.i with -E option

commit 0ac14b9930ccf12ce673005e33fba0ac5f6914ea
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon May 25 21:33:04 2026 +0100

    Workaround for bug in rhs expression collection in %IF conditions
    
    Bug: HLA_ProgramBuilder::collect_operand_tokens() tries to heuristically guess where a
    comparison operand ends inside %IF conditions, and may consume too many tokens
    (e.g., parsing A > (10 && A) instead of stopping at &&).
    Fix: Replace the heuristic token collector with a restricted expression RD parser that
    accepts the full expression grammar minus comparison and logical operators.
    This parser becomes the operand grammar for %IF comparisons:
    comparison := restricted_expr cmp_op restricted_expr
    The boolean condition parser (&&, ||, !) remains unchanged and wraps comparisons
    as before.

commit 9bab68027ba744340cac02d6d17d6a4e3c88ecbd
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon May 25 20:08:37 2026 +0100

    Rename test directories

commit b98b202bac9e35a5cede0f5ad21a144b5ac317ef
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon May 25 19:52:09 2026 +0100

    dump_after_cmdline_and_exit was not outputting the values of
    dump_after_hla_expansion and dump_after_synth_expansion

commit 179b88f16bf266c570a053fd809bc10aaa0a779f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon May 25 19:27:14 2026 +0100

    LogicalLine created in synthetic opcode expansion was not initialized
    causing errors downstream

commit 4d7dbdf383286fb3d9699b04cdf43c3e52f2dc08
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon May 25 19:05:35 2026 +0100

    Update TODO

commit df23654a81264402f9636798780cddce4b9776be
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon May 25 19:05:19 2026 +0100

    Fix code coverage metric: total percentage was wrong

commit 10001f257a185450bf419f0082aac51bceadfe23
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun May 24 23:08:44 2026 +0100

    Remove extra -b option

commit ce90cb12e37a8aa794f06ea19bb039a5e6317743
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun May 24 22:31:29 2026 +0100

    Add tests to check the synthetic opcode expansion layer

commit 9025f92149582d738fa2d2a83a23d276339aada3
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu May 14 23:53:27 2026 +0100

    Add trie for synthetic opcode detection and bytecode
    for synthetic opcode expansion.
    
    Still not tested.

commit 9ea23fc74611bf678b9427943c50669d76249c3f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat May 23 12:33:51 2026 +0100

    Rename option -dump-after-hla to -dump-after-hla-expansion

commit 68255eb30479f396fea348f153df652ae2ffe109
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun May 3 18:21:49 2026 +0100

    Redesign the synthetic opcode validator
    
    Make structured comparison of effects instead of regular expression matches.

commit 32c486814a8cd8641a05d6f6c56430f4f53e1231
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Apr 27 19:26:34 2026 +0100

    Validate synthetic opcodes

commit 750b859c7204d4b8bfdab6041e0fefe22b323fd8
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 26 14:37:13 2026 +0100

    Add CPU option and predefined constants

commit f202b709d79d98271da06727769fef74b1049b29
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 26 12:10:28 2026 +0100

    Formalize the contract of only spliting lines after preprocessing with a test case

commit f6477709e209e80f71f7036474a9df6db5425583
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 24 10:47:07 2026 +0100

    Update TODO list with completed HLA task

commit 60ec477bfb62323c9e29316e77d3eaa7094e5b5f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Apr 23 22:48:43 2026 +0100

    Add -ucase option

commit b95abb362bf23acdc4d38bf29dc60d3a2e51bdb8
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Apr 23 22:27:52 2026 +0100

    Add -IXIY option

commit e03c0eeb48034d64dae030da73d23940185266e9
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Apr 22 22:28:42 2026 +0100

    HLA: add %BREAK IF condition, %CONTINUE IF condition

commit 75c6a088b65bc8f3de40d0addc89dc343c2a4769
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Apr 22 22:11:51 2026 +0100

    HLA: add register, MEM(address) and MEM(hl) as operands in comparison expressions
    Translated to LD A, expression : CP expression

commit 7931db9a15596617049320f041ca438e37afd600
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Apr 21 07:46:51 2026 +0100

    Add None as a TokenType, to be used in lookup-tables

commit 52f0cbfdb50d22d28b5da9f1c203f01f2ee2788e
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Apr 20 00:28:29 2026 +0100

    split lines on colons and backslashes
    
    except for the special case of a label definition at the start of
    the line (Identifier followed by Colon), and the colon that is
    part of a ternary condition ?:

commit 35ee0b59047a3a7d62617a7b95d8b1874a3b5862
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 19 18:51:26 2026 +0100

    Add tests and several bugfixes in HLA generation code

commit 1cdb6f9a7a19ba78ef6a9c54ad9b8db27951712b
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 19 11:36:07 2026 +0100

    Reorganize test directories

commit 62afacba0c408a9196dc4867efb0a8cc8c4fb330
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Apr 14 22:33:38 2026 +0100

    Implement High-Level-Assembly instructions; still not tested

commit 571e57e77a39484455ec5a202c79ec86e1194b6e
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Apr 13 21:35:08 2026 +0100

    Refactor reading the rest of the line and expanding macros, used in
    several preprocessor handlers

commit b2ed214f0fe12b5372d35e8eab9c08f752cc4562
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Apr 13 08:17:57 2026 +0100

    Add IFNDEF tests

commit 1342a8e37711da5b420ee277ae4e01c76f0aff0e
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Apr 13 00:52:08 2026 +0100

    Refactor parsing code using struct ParseLine to verify index when peeking tokens

commit a93bd768a7290dd59f7b2f264ed54ea201ecd83e
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 12 19:27:51 2026 +0100

    Add ERROR directive

commit b6fbdd29d7c4e84ed4c455f61b5ab34e174dffce
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 12 19:15:15 2026 +0100

    Add ASSERT directive

commit 0c1c102ebc8a94e79c407017c924653272cbbec2
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 12 18:46:54 2026 +0100

    Add PRAGMA ONCE directive

commit 930b6e85133cfe30a527253d513b51b81704d593
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 12 18:06:31 2026 +0100

    Add IFDEF, IFNDEF, ELSEIFDEF, ELSEIFNDEF, ELIFDEF, ELIFNDEF directives

commit b8fac6ebd3133f5db2c05e4aacabc316242407d1
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 11 22:50:21 2026 +0100

    Add IF, ELIF, ELSEIF, ELSE, ENDIF directives

commit 71dd5d9fdbd427a0b9dba1055fe2557e6b448714
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 11 15:56:40 2026 +0100

    Add EXITM directive

commit 566231fb9287869d389fee5ccd0941b678ad1dc4
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 11 13:43:14 2026 +0100

    Remove UTF-8 char

commit f249c514d3de6068a5e9de27d717999cf1ba80fc
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 11 12:11:27 2026 +0100

    Add LOCAL directive

commit 6308189f17d9d6471cb9e73d563e6466a3365143
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 11 10:17:06 2026 +0100

    Add REPT, REPTI, REPTC, ENDR directives

commit c68c122fe3fe65b683d4eb729151a1955b2c8af5
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 10 22:59:39 2026 +0100

    Add MACRO / ENDM directives

commit 91630e0d793af00d3d5995f3ebdb1c46872e4059
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 10 15:27:47 2026 +0100

    Add constant symbols to preprocessor dump

commit c92a8d3100b4e11c274f663b685cc96d4c84f854
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Apr 9 23:09:37 2026 +0100

    Change Preproc::preprocess interface to return vector of LogicalLine

commit 8d28e9e7122310f5cb98461fd7e2844f742f03be
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Apr 9 07:13:19 2026 +0100

    Extend line continuation test with one line starting in comment, some
    tokens, and start comment again

commit a32ed0f2d65cea1ea094db3b45bbf1a8be91f2a7
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Apr 9 00:01:24 2026 +0100

    Fix Bug: backslash at the end of a commented line was eating the next line
    Change SourceFile to contain a vector of LogicalLine instead of
    vector of vector of Token

commit f4cb0bfe80806cd43bad05e8d907edf6f7b1e774
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Apr 8 21:54:22 2026 +0100

    Add safeguard to infinite macro expansion loops

commit ac6967eb6196e4c36feb336ebdc8e39087c6eae8
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Apr 8 21:49:29 2026 +0100

    Add tests to verify logical line number works with continuation
    lines and multi-line comments, also after LINE and C_LINE directives.
    Create unified interface to retrieve LogicalLines from one of the three
    queues of the preprocessor driver, to be used later in the MACRO / ENDM
    parser.

commit 434d56903df34a39805a87aa437b033cd2676f96
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Apr 8 09:24:06 2026 +0100

    Update TODO with new tests and pipeline changes
    
    Added new tests for verifying line numbers after various cases and updated the pipeline tasks.

commit 85bf58c9676659d1d98a861ebc7cbb1f440a259b
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Apr 7 21:01:14 2026 +0100

    Add DEFL directive

commit 62090f5d5c6b95bebefc0e26f6d0cd28db14155f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Apr 6 23:17:08 2026 +0100

    Add UNDEFINE directive

commit 61b2ac49444eebf321b7aab259328b452da52424
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 5 15:13:04 2026 +0100

    Add UNDEF directive
    Add tests for # and ## in DEFINE

commit ae57af31d38217e6fddae3f95b746aa3b596e3ac
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 5 13:23:55 2026 +0100

    Load symbols defined with ASM directives (EQU, DEFC, =) to preprocessor
    symbol table so that they can be used in IF expressions

commit 39150d85fc80c8f829bd9de1dda2efd97bdc4b8b
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 5 12:33:55 2026 +0100

    preproc_macro.cpp:369:36: error: invalid UTF-8 in comment [-Werror,-Winvalid-utf8]
      369 |                 // Reject "NAME (" <97> the '(' must be adjacent to the identifier
          |                                    ^
    1 error generated.

commit 97fdf25e076d65931eb1251fb8baae0dc7e31206
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Apr 5 08:13:29 2026 +0100

    Add DEFINE directive

commit 4c399d5f0a999d3f6a23fa2d59db6f2bf3219f2e
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 4 20:05:07 2026 +0100

    Add LINE and C_LINE directives

commit e4591f3dc3f6e16f2ad65b983103e131037931b8
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 4 17:43:49 2026 +0100

    Move preprocessing to methods of a Preproc struct

commit 606be67f01e580f23b161527025e3a68f5a71539
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 4 16:27:58 2026 +0100

    Move option parsing to private methods of Args struct

commit 4d8f04b273c2a76eec8df9aec04b6f903a512900
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 4 15:11:11 2026 +0100

    Move error diagnostics to a g_diag singleton to be able to show the
    mapping from a logical line to a physical line in error messages

commit 148943395eb0bbc30c5a71375937c3e31cab1083
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 4 12:33:59 2026 +0100

    Move the file operations to a singleton object g_file_mgr, hiding the private methods
    Cache the binary files read, will be useful during linking.

commit 692e3dbaefc61b27a7b711e47f141f502d879618
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Apr 4 11:27:11 2026 +0100

    Remove const from std::string_view parameters - its just noise

commit 167391b874dee3d43b923a5ece80c1642b8be331
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 22:26:10 2026 +0100

    Bug fix: recursive include check must use actual file_id, not logical_file_id
    as the later can be changed with LINE and C_LINE

commit 87e158603a4329276fbcc7b4d4f9b250aba1f68d
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 20:42:29 2026 +0100

    Generate dependency information

commit 4f6c98c68595e6ccf589fb4ea1aa73a246c32709
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 20:35:54 2026 +0100

    Add INCBIN directive

commit 2367d580539160132252b02e67a6461219e556b6
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 20:26:22 2026 +0100

    Add BINARY directive

commit 782247e1f46d19ae318de3a67256ff136362ad44
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 18:54:20 2026 +0100

    Add dispatch table for directives

commit 8828acad340b54852130c0bc8764b5e20bb77927
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 18:40:24 2026 +0100

    Add support for INCLUDE file_winthout_quotes.inc

commit f14176f792e7ae45b999b5e829db2efdf2b45ee5
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 15:37:40 2026 +0100

    Add INCLUDE directive

commit c572e213e2fcd13eeaf052f6f2a4a25be6cfb51a
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 12:17:49 2026 +0100

    Reformatting

commit 9d08c2abd72fa3ae97eb05cbf683a215a9f2e4a3
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 12:17:29 2026 +0100

    Remove perror() call as a failed system() call may not set errno.
    This can cause wrong error messages.
    The C standard only specifies that errno may be set if system() itself
    fails to launch the process (e.g., fork() or CreateProcess failure),
    not when the child process returns a non-zero exit code.

commit f5b807a49dd7bc9037cf9dea5ab35e57a927affe
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 12:01:53 2026 +0100

    Remove dead code, remove .h files from coverage report

commit 551fb92c63698d1b2cc586030239e73a168376a0
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Apr 3 09:28:04 2026 +0100

    Add test coverage target

commit 04188853467e831dfcd09ea054ef4aea22355c5d
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Apr 2 23:25:50 2026 +0100

    Improve error messages
    - show the source file text in errors during tokenization; need to
      read the file separately because the cache is still being built
    - point the arrow past the last character for errors at end-of-line
    - in invalid number literals, point the arrow at the offending character

commit f53aace6e0cc86068dd32db84d3180782b357a99
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Apr 2 22:44:04 2026 +0100

    Add test for environment variable options
    Fix bug: verbose flag was not active while processing environment
    variable options.

commit 49673a12fad04ce3e5c59562f71802e78aa41c12
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Apr 2 22:03:21 2026 +0100

    Remove single-quotes from tests command lines
    as they do not work in Windows and cause the CI to fail in msys2

commit 0418d36c5c52d4d4a818a102218943796e029107
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Apr 1 23:22:36 2026 +0100

    Allow command line options in list files
    
    msys2 tests were failing because quoting rules are different in Windows,
    tests passed expressions via '-DE=2*3', but quotes were not escaping the
    expression, causing the shell to try to interpret < > and |.
    Moved expression tests to list files, allowed options to be parsed
    inside list files.
    Fixed double error messages for the same error.

commit df6445b311bdb090869b229ed6e327d80599e688
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Apr 1 22:07:45 2026 +0100

    Sort the result of wildcard expansion to make test results predictable

commit c83d852c14c6df2fcc1795d7ca22f013e8426506
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Apr 1 22:03:09 2026 +0100

    Change wildcard_06 test input data to avoid interference from other tests
    *.asm was matching test files during the parallel execution of other tests
    ??.asm only matches the 2-char asm files from the test input data

commit f3368b4ef97d5a0e588905b36dba7ebf2f67fc8f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Mar 31 13:09:08 2026 +0100

    Change note to diag for diff output

commit 2dc862a50452933595363d6c363083d5a2fbbecd
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Mar 31 11:55:04 2026 +0100

    Fix condition in int_to_hex function

commit 6b7d38ebd88fd3a7c04eff342e931065362d97b1
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Tue Mar 31 06:52:16 2026 +0100

    Remove unused variable causing compilation error on MacOS
    Clear the output vectors just in case this is called a second time

commit 9bcb16977ebd285dff7ea6558c96a05fd76c3a21
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Mar 30 22:37:41 2026 +0100

    Add tests for file selection
    - only stem, .o or .asm, -d option
    - list files
    - external preprocessors (m4, cpp, perl)
    - wildcard matching
    
    Fix a couple of bugs:
    - incorrect caret placing on errors while reading list files
    - missing detection of recursive include of list files
    - missing search of files from directory of list file
    - missing search of list files in include path
    - missing output in dump_after_cmdline_and_exit

commit 9f5b94a87b42eebed6162ec1bfb936911d448dc8
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Mar 28 09:57:51 2026 +0000

    Replace uint32_t by size_t except where memory usage matters: Token, SourceLoc, StringInterner::Id

commit 08d4cb1dd177fb2bf8d66fa63526dac2fa920bac
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Mar 28 08:58:10 2026 +0000

    Fix MacOS build: malloc.h does not exist

commit b0dc3f5a400c95799901f72eec955373c265c940
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Mar 28 08:41:54 2026 +0000

    Rename source files to be consistent with one file per concern

commit ef7e13ffb850c46a3a656d5d22af5f8afc7dc3f1
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Mar 28 01:22:04 2026 +0000

    Unify test scripts and move input data to input/*.txt

commit c100af78109f4364f0650559cee79db3f2b9ff8f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sat Mar 28 00:25:48 2026 +0000

    Refactor expression parser
    - create a context structure and pass it through the RD parser call tree
    - defensive in accessing tokens[pos-1]

commit e02d0deb8d0b1b6cf1b41bdf47712dfe3663f1c7
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Mar 27 23:50:44 2026 +0000

    Add tests for expression parser and fix a couple of bugs:
    - error messages were generic and not saying what was missing
    - errors were not respecting the silent flag
    - $ was not being parsed as ASMPC
    - 0**0 was returning 0 instead of error message that it is undefined
    - errors were trying to pull lines from virtual files like "<command-line>"
    - option errors were terminating the parse instead of terminating after all options are parsed
    - option error from command line was showing an empty string instead of the option text

commit e1c5f681d365db245ee2caf3cf94ce4e73be3748
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Mar 27 10:07:29 2026 +0000

    Complete preprocessor skeleton and dump options

commit 604f3f0c2996e98557b55cd78c007b7d75891363
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Fri Mar 27 00:07:03 2026 +0000

    Add option -dump-after-cmdline, start adding tests for command line arguments

commit 5e30040faf0b58c05131e93d6a6ed42587a5209c
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Thu Mar 26 22:17:31 2026 +0000

    Reorganize code in source files

commit df4405104263c77e08e5bbdaea011c7a79e7a3f5
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Mar 25 23:43:42 2026 +0000

    Add a skeleton preprocessor.
    Create new source files and organize code per function.

commit 902303a4b4afb80d5e5268e457f5c8bf7727349e
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Mar 25 22:25:40 2026 +0000

    Call WinMergeU.exe on expected vs output if environment variable DEBUG is set

commit 19779befd8ea421f1f0ad61f966f82d7d5e41317
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Wed Mar 25 22:24:26 2026 +0000

    Fix bug with dangling string_view where emplace_back reallocated
    the vector of interned strings. Changed the map key to string
    instead of string_view.

commit 27f66c6a5dca61ee528d50f41226e61526860608
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Mar 23 23:21:28 2026 +0000

    Finish lexer refactor, fix a couple of bugs, add diagnostic option and add tests.

commit e6ef5d928731d3164b1573ca2c4f69c1449f8028
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Mon Mar 16 15:26:09 2026 +0000

    Add missing characters in tokenizer
    Add parsing and evaluation of -DNAME=expr

commit bdefa14b61c2bc3891eded4727525c6e9e66bf88
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Mar 22 18:19:31 2026 +0000

    Add tempname helper to tests

commit c719202c8dce22d74f10fc58409496c6adc63bbb
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Mar 22 17:35:55 2026 +0000

    Rewrite the command line option parser to remove duplication
    Use std::string_view instead of const std::string& for performance

commit 3373bf17077863fc105c7fa49ee78e2cba9c2464
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Mar 22 12:44:45 2026 +0000

    Rewrite the lexer with focus on:
    - memory foot-print of the Token object (using uint16_t, interned strings, uint8_t TokenType)
    - interned strings stored in a vector instead of a set, more memory efficient
    - do not store raw source text in memory, store only offsets and lengths to retrieve text on demand (error messages, list files)
    - caching of open file handles to retrieve lines quickly if needed
    - separation of concerns - move upper case symbols, IX-IY swap, AF' detection, .ASSUME detection to semantic step
    - replace a giant C++ lexer of 1200 lines by a re2c of 500 lines (less is more!)
    - POD - structs with free-standing functions instead of classes
    - remove cludges from the lexer such as PlusA, this belongs in the parser

commit 5ac32ffbd19e189aa9ed45f52b6122e7406ef410
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Mar 15 17:18:54 2026 +0000

    Add global_defs symbols to Options. Still todo: parsing of -D option

commit 4125ed32c49a2e4c97ec1e77b7edd95ab51d8a5f
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Mar 15 16:20:27 2026 +0000

    Add constant expression parser and evaluator

commit 96cac9321516cd1998eb8b361dd17293dd9e1025
Author: Paulo Custodio <pauloscustodio@gmail.com>
Date:   Sun Mar 15 00:51:14 2026 +0000

    Add command line processing, source file searching, wildcard matching, errors and options


