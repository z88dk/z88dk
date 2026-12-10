BINARY-TREES
============

http://benchmarksgame.alioth.debian.org/u64q/program.php?test=binarytrees&lang=gcc&id=1

The purpose of this benchmark is to verify that malloc/free
function trouble free and to measure the speed of malloc/free
with allocations done in the context of constructing binary trees.

The base source code used for benchmarking is in this directory.

This is modified as little as possible to be compilable by the
compilers under test and any modified source code is present in
subdirectories.

When compiling binary-trees, several defines are possible:

/*
 * COMMAND LINE DEFINES
 *
 * -DSTATIC
 * Use static variables instead of locals.
 *
 * -DPRINTF
 * Enable printing of results.
 *
 * -DTIMER
 * Insert asm labels into source code at timing points (Z88DK).
 *
 * -DCOMMAND
 * Enable reading of N from the command line.
 *
 * MALLOC and FREE
 * Can be defined to replace malloc() and free().
 *
 */

STATIC can be optionally defined to improve performance.

All compiles are first checked for correctness by running the program
with PRINTF defined.  After correctness is verified, time should be
measured with PRINTF undefined so that execution time of printf is not
measured.  The original benchmark calls for running with N=10 but since
that takes a lot of time, timed runs will be done with N=8.

=====================================

N=10

stretch tree of depth 11	 check: -1
2048	 trees of depth 4	 check: -2048
512	 trees of depth 6	 check: -512
128	 trees of depth 8	 check: -128
32	 trees of depth 10	 check: -32
long lived tree of depth 10	 check: -1

N = 8

stretch tree of depth 9	 check: -1
512	 trees of depth 4	 check: -512
128	 trees of depth 6	 check: -128
32	 trees of depth 8	 check: -32
long lived tree of depth 8	 check: -1

=====================================

TIMER is defined for Z88DK compiles so that assembly labels are inserted
into the code at time begin and time stop points.

When COMMAND is not defined, N=8.


CLASSIC Z80 / 8085 SUMMARY
==========================

Timer-bounded classic +test (main z80/8085). Full RESULT blocks:
z88dk-classic/readme.txt.

Compiler | CPU  | Library | Ticks
---------|------|---------|-------------
sccz80   | z80  | mbf32   | 139_738_149  (Dec 10, 2026)
sccz80   | 8085 | mbf32   | 125_966_534  (Dec 10, 2026)
zsdcc    | z80  | math48  | 149_280_700 (Aug 16, 2026)
80cc     | z80  | mbf32   | 137_486_796 (Oct 15, 2026)
80cc     | 8085 | mbf32   | 125_194_602 (Oct 15, 2026)


RESULTS (full multi-toolchain archive)
======================================


1.
Z88DK August 16, 2026
zsdcc 4.6.0 #16639 / classic c library
3538 bytes less page zero

cycle count  = 149280700
time @ 4MHz  = 149280700 / 4*10^6 =   37.3 sec

2.
Z88DK August 28, 2022
sccz80 / classic c library
3800 bytes less page zero

cycle count  = 145563150
time @ 4MHz  = 145563150 / 4*10^6 = 36.39 sec

3.
SDCC 4.6.0 #16608 Linux
7196 bytes less page zero

cycle count  = 193466493
time @ 4MHz  = 193466493 / 4*10^6 = 48.37 sec

Large size caused by float package implemented in C.

4.
HITECH C MSDOS V780pl2
4247 bytes exact

cycle count  = 240336355
time @ 4MHz  = 240336355 / 4x10^6 = 60.09 seconds

5.
Z88DK October 14, 2026
zsdcc 4.6.0 #16639 / new c library
7705 bytes less page zero

cycle count  = 388921443
time @ 4MHz  = 388921443 / 4*10^6 = 1 min 37.23 sec

Issue #113: https://github.com/z88dk/z88dk/issues/113
This row is the fast setting, measured before the size pass in row 6.
__CLIB_OPT_MALLOC is 1, the spare-tail search. z88dk-zsdcc was not
available to retime that pass. Previous published run on the old
allocator was 6570984020 cycles.

6.
Z88DK October 14, 2026
sccz80 / new c library
7707 bytes less page zero

cycle count  = 389283490
time @ 4MHz  = 389283490 / 4*10^6 = 1 min 37.32 sec

Issue #113: https://github.com/z88dk/z88dk/issues/113
This row is the fast setting. __CLIB_OPT_MALLOC is 1, the spare-tail
search. malloc searches an address-ordered free list of spare tails,
so this benchmark no longer walks every live block. Removing a tail
splices the node from the links it already holds. In-place realloc
still compares the next header. Same source against the previous
allocator: 6578438820 cycles. The free-list allocator before this
size pass was 394509309 cycles and 7795 bytes less page zero.

7.
IAR Z80 V4.06A
4525 bytes less small amount

cycle count  = 7358336547
time @ 4MHz  = 7358336547 / 4x10^6 = 30 min 40 sec

IAR is likely implementing a heap similar to z88dk's new c library
where an emphasis is placed on the speed of realloc().

8.
Z88DK July 20, 2026
sccz80 / classic c library / 8085 CPU
3609 bytes less page zero

cycle count  = 127055600
time @ 4MHz  = 127055600 / 4*10^6 = 31.76 sec

9.
HITECH C CPM V309-15
5,821 bytes exact

cycle count  = 298416076
time @ 4MHz  = 298416076 / 4x10^6 = 74.60 seconds


BENCHMARKS GAME COMMENTS
========================

Background
----------

A simplistic adaptation of Hans Boehm's GCBench, which in turn was adapted from a benchmark by John Ellis and Pete Kovac.

Thanks to Christophe Troestler and Einar Karttunen for help with this benchmark.


Variance
--------

Use default GC, use per node allocation or use a library memory pool.

As a practical matter, the myriad ways to tune GC will not be accepted.

As a practical matter, the myriad ways to custom allocate memory will not be accepted.

Please don't implement your own custom "arena" or "memory pool" or "free list" - they will not be accepted.


The work
--------

The work is to create binary trees - composed only of tree nodes all the way down-to depth 0, before any of those nodes are GC'd - using at-minimum the number of allocations of Jeremy Zerfas's C program. Don't optimize away the work.


How to implement
----------------

We ask that contributed programs not only give the correct result, but also use the same algorithm to calculate that result.

Each program should:

    define a tree node class and methods, a tree node record and procedures, or an algebraic data type and functions, or�

    allocate a binary tree to 'stretch' memory, check it exists, and deallocate it

    allocate a long-lived binary tree which will live-on while other trees are allocated and deallocated

    allocate, walk, and deallocate many bottom-up binary trees

        allocate a tree

        walk the tree nodes, checksum the node items (and maybe deallocate the node)

        deallocate the tree

    check that the long-lived binary tree still exists

diff program output N = 10 with this 1KB output file to check your program output has the correct format, before you contribute your program.

Use a larger command line argument (20) to check program performance.
