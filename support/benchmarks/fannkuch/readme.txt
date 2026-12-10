fannkuch-redux description
--------------------------

http://benchmarksgame.alioth.debian.org/u64q/program.php?test=fannkuchredux&lang=gcc&id=1

The base source code used for benchmarking is in this directory.

This is modified as little as possible to be compilable by the
compilers under test and any modified source code is present in
subdirectories.

When compiling fannkuch, several defines are possible:

/*
 * COMMAND LINE DEFINES
 *
 * -DSTATIC
 * Make locals static.
 *
 * -DPRINTF
 * Enable printing of results.
 *
 * -DTIMER
 * Insert asm labels into source code at timing points (Z88DK).
 *
 * -DINLINE
 * Compiler supports inline functions.
 *
 * -DCOMMAND
 * Enable reading of N from the command line.
 *
 */

STATIC can be optionally defined to improve performance.

All compiles are first checked for correctness by running the program
with PRINTF defined.  After correctness is verified, time should be
measured with PRINTF undefined so that execution time of printf is not
measured.

=====================================

228
Pfannkuchen(7) = 16

=====================================

TIMER is defined for Z88DK compiles so that assembly labels are inserted
into the code at time begin and time stop points.

When COMMAND is not defined, the benchmark runs with N=7.


CLASSIC Z80 / 8085 SUMMARY
==========================

Timer-bounded classic +test (main z80/8085). Full RESULT blocks:
z88dk-classic/readme.txt and sibling directories.

Compiler | CPU  | Ticks
---------|------|-------------
sccz80   | z80  | 75_381_296  (Jan 3, 2022)
sccz80   | 8085 | 67_328_442  (Dec 9, 2026)
sccz80+inline | z80  | 73_015_993  (Dec 9, 2026)
80cc     | z80  | 55_832_025  (Oct 15, 2026)
80cc     | 8085 | 53_080_371  (Oct 15, 2026)
zsdcc    | z80  | 62_181_357  (Aug 16, 2026)


RESULTS (full multi-toolchain archive)
======================================

1.
HITECH C MSDOS V780pl2
868 bytes exact

cycle count  = 51982515
time @ 4MHz  = 51982515 / 4x10^6 = 12.99 seconds

2.
Z88DK August 16, 2026
zsdcc 4.6.0 #16639 / new c library
1109 bytes less page zero

cycle count  = 52705234
time @ 4MHz  = 52705234 / 4*10^6 =   13.2 sec

3.
HITECH C CPM V309-15
2771 bytes exact

cycle count  = 56614856
time @ 4MHz  = 56614856 / 4*10^6 = 14.1537 sec

4.
IAR Z80 V4.06A
1347 bytes less small amount

cycle count  = 56708022
time @ 4MHz  = 56708022 / 4x10^6 = 14.18 sec

5.
Z88DK August 16, 2026
zsdcc 4.6.0 #16639 / classic c library
2028 bytes less page zero

cycle count  = 62181357
time @ 4MHz  = 62181357 / 4*10^6 =   15.5 sec

6.
SDCC 4.6.0 #16608 Linux
946 bytes less page zero

cycle count  = 55733097
time @ 4MHz  = 55733097 / 4*10^6 = 13.93 sec

7.
Z88DK April 20, 2020
sccz80 / new c library
957 bytes less page zero

cycle count  = 77386481
time @ 4MHz  = 77386481 / 4*10^6 = 19.35 sec

8.
Z88DK January 3, 2022
sccz80 / classic c library
1763 bytes less page zero

cycle count  = 75381296
time @ 4MHz  = 75381296 / 4*10^6 = 18.84 sec

9.
Z88DK July 20, 2026
sccz80 / classic c library / 8085 CPU
1719 bytes less page zero

cycle count  = 67749895
time @ 4MHz  = 67749895 / 4*10^6 = 16.94 sec

10.
Z88DK October 15, 2026
80cc / classic c library
1765 bytes less page zero

cycle count  = 55832025
time @ 4MHz  = 55832025 / 4*10^6 =   13.96 sec

11.
Z88DK October 15, 2026
80cc / classic c library / 8085 CPU
1607 bytes less page zero

cycle count  = 53080371
time @ 4MHz  = 53080371 / 4*10^6 =   13.27 sec


Background
----------

The fannkuch benchmark is defined by programs in Performing Lisp Analysis of the FANNKUCH Benchmark, Kenneth R. Anderson and Duane Rettig. FANNKUCH is an abbreviation for the German word Pfannkuchen, or pancakes, in analogy to flipping pancakes. The conjecture is that the maximum count is approximated by n*log(n) when n goes to infinity.


How to implement
----------------

We ask that contributed programs not only give the correct result, but also use the same algorithm to calculate that result.

Each program should:

    Take a permutation of {1,...,n}, for example: {4,2,1,5,3}.

    Take the first element, here 4, and reverse the order of the first 4 elements: {5,1,2,4,3}.

    Repeat this until the first element is a 1, so flipping won't change anything more: {3,4,2,1,5}, {2,4,3,1,5}, {4,2,3,1,5}, {1,3,2,4,5}.

    Count the number of flips, here 5.

    Keep a checksum

        checksum = checksum + (if permutation_index is even then flips_count else -flips_count)

        checksum = checksum + (toggle_sign_-1_1 * flips_count)

    Do this for all n! permutations, and record the maximum number of flips needed for any permutation.

diff program output N = 7 with this output file to check your program output has the correct format, before you contribute your program.

Use a larger command line argument (12) to check program performance.
