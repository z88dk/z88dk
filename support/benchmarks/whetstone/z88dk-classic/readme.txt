Before z88dk v2.5, classic `-lm` in these recipes linked genmath (6-byte, sccz80). From v2.5, `-lm` links math32. A 6-byte rerun is `--genmath` or `--math48` with sccz80 or 80cc. zsdcc stores a 4-byte IEEE value. 8-byte Microsoft format is `--mbf64` with either compiler.

CHANGES TO SOURCE CODE
======================

None.

VERIFY CORRECT RESULT
=====================

To verify correct results, compile for the zx spectrum target and
run in a spectrum emulator.

classic/sccz80/8085/MBF32
zcc +cpm -clib=8085 -vn -O2 -DSTATIC -DPRINTOUT whetstone.c -o whetstone --math-mbf32 -lndos -create-app

classic/sccz80/genmath : 40 bit mantissa
zcc +zx -vn -O2 -DSTATIC -DPRINTOUT whetstone.c -o whetstone -lm -lndos -create-app

classic/zsdcc/math48 : 40 bit mantissa internal, 24 bit mantissa presented by compiler
zcc +zx -vn -compiler=sdcc -SO3 --max-allocs-per-node200000 -DSTATIC -DPRINTOUT whetstone.c -o whetstone -lmath48 -lndos -create-app

(These compile settings were found to give the best results).

Compiles matched expected results exactly.

TIMING
======

To time, the program was compiled for the generic z80 target where
possible so that a binary ORGed at address 0 was produced.

This simplifies the use of TICKS for timing.

classic/sccz80/8085/MBF32
zcc +test -clib=8085 -vn -O2 -DSTATIC -DTIMER -D__Z88DK whetstone.c -o whetstone.bin --math-mbf32 -lndos -m

classic/sccz80/genmath : 40 bit mantissa
zcc +test -vn -O2 -DSTATIC -DTIMER -D__Z88DK whetstone.c -o whetstone.bin -lm -lndos -m

classic/sccz80/MBF32 : 24 bit mantissa
zcc +test -vn -O2 -DSTATIC -DTIMER -D__Z88DK whetstone.c -o whetstone.bin --math-mbf32 -lndos -m

classic/80cc/MBF32 : 24 bit mantissa
zcc +test -compiler=80cc -vn -O2 -DSTATIC -DTIMER -D__Z88DK whetstone.c -o whetstone.bin --math-mbf32 -lndos -m
# Z80 80cc best case: locals from the stack pointer.

classic/80cc/8085/MBF32 : 24 bit mantissa
zcc +test -clib=8085 -compiler=80cc -vn -O2 -DSTATIC -DTIMER -D__Z88DK whetstone.c -o whetstone.bin --math-mbf32 -lndos -m

classic/zsdcc/math48 : 40 bit mantissa internal, 24 bit mantissa presented by compiler
zcc +test -vn -compiler=sdcc -SO3 --max-allocs-per-node200000 -DSTATIC -DTIMER -D__Z88DK whetstone.c -o whetstone.bin -lmath48 -lndos -m

classic/80cc/math32
zcc +test -compiler=80cc -vn -O2 -DSTATIC -DTIMER -D__Z88DK whetstone.c -o whetstone.bin --math32 -lndos -m
# Z80 80cc best case: locals from the stack pointer.

classic/80cc/8085/math32
zcc +test -clib=8085 -compiler=80cc -vn -O2 -DSTATIC -DTIMER -D__Z88DK whetstone.c -o whetstone.bin --math32 -lndos -m

Note: 80cc + --math32 reaches TIMER_STOP. Do not skip. Use IEEE-bit
dumps if you need printed KWIPS intermediates; classic printf %f is
not required for TIMER.

The map file was used to look up symbols "TIMER_START" and "TIMER_STOP".
These address bounds were given to TICKS to measure execution time.

A typical invocation of TICKS looked like this:

z88dk-ticks whetstone.bin -x whetstone.map -start TIMER_START -end TIMER_STOP -counter 9999999999

For 8085 binaries add -m8085.

start   = TIMER_START in hex
end     = TIMER_STOP in hex
counter = High value to ensure completion

If the result is close to the counter value, the program may have
prematurely terminated so rerun with a higher counter if that is the case.

RESULT
======

Z88DK December 10, 2026
classic/sccz80/8085/MBF32
Microsoft 32-bit math 24 bit mantissa + 8 bit exponent
5954 bytes less page zero

cycle count  = 548164316
time @ 4MHz  = 548164316 / 4x10^6 = 137.0411 seconds
KWIPS        = 100*10*1 / 137.0411 = 7.2971
MWIPS        = 7.2971 / 1000 = 0.0072971


Z88DK January 3, 2022
classic/sccz80/genmath
40 bit mantissa + 8 bit exponent
6411 bytes less page zero

cycle count  = 1284172870
time @ 4MHz  = 1284172870 / 4x10^6 = 321.0432 seconds
KWIPS        = 100*10*1 / 320.8179 = 3.1148
MWIPS        = 3.1148 / 1000 = 0.0031148


Z88DK August 16, 2026
classic/zsdcc 4.6.0 #16639/math48
40 bit mantissa + 8 bit exponent internal, 24 bit mantissa + 8 bit exponent exposed by compiler
7083 bytes less page zero

cycle count  = 916750272
time @ 4MHz  = 916750272 / 4x10^6 = 229.1876 seconds
KWIPS        = 100*10*1 / 229.1876 = 4.3632
MWIPS        = 4.3632 / 1000 = 0.0043632


Z88DK December 10, 2026
classic/sccz80/MBF32
Microsoft 32-bit math 24 bit mantissa + 8 bit exponent
6193 bytes less page zero

cycle count  = 544126220
time @ 4MHz  = 544126220 / 4x10^6 = 136.0316 seconds
KWIPS        = 100*10*1 / 136.0316 = 7.3512
MWIPS        = 7.3512 / 1000 = 0.0073512


Z88DK October 15, 2026
classic/80cc/MBF32
Microsoft 32-bit math 24 bit mantissa + 8 bit exponent
6752 bytes less page zero

cycle count  = 541237337
time @ 4MHz  = 541237337 / 4x10^6 = 135.3093 seconds
KWIPS        = 100*10*1 / 135.3093 = 7.3905
MWIPS        = 7.3905 / 1000 = 0.0073905


Z88DK October 15, 2026
classic/80cc/8085/MBF32
Microsoft 32-bit math 24 bit mantissa + 8 bit exponent
6312 bytes less page zero

cycle count  = 543592857
time @ 4MHz  = 543592857 / 4x10^6 = 135.8982 seconds
KWIPS        = 100*10*1 / 135.8982 = 7.3585
MWIPS        = 7.3585 / 1000 = 0.0073585

8085+MBF32 -> 78.2 Seconds. (historical host measurement)
8085+AM9511 ->30.4 Seconds. (historical host measurement)


Z88DK December 10, 2026
classic/sccz80/math32
IEEE 32-bit float 24 bit mantissa + 8 bit exponent
10262 bytes less page zero

cycle count  = 356146383
time @ 4MHz  = 356146383 / 4x10^6 = 89.0366 seconds
KWIPS        = 100*10*1 / 89.0366 = 11.2313
MWIPS        = 11.2313 / 1000 = 0.0112313


Z88DK December 10, 2026
classic/sccz80/8085/math32
IEEE 32-bit float (math32_8085)
11759 bytes less page zero

cycle count  = 642363033
time @ 4MHz  = 642363033 / 4x10^6 = 160.5908 seconds
KWIPS        = 100*10*1 / 160.5908 = 6.2270
MWIPS        = 6.2270 / 1000 = 0.0062270


Z88DK October 15, 2026
classic/80cc/math32
IEEE 32-bit float 24 bit mantissa + 8 bit exponent
10782 bytes less page zero

cycle count  = 352030380
time @ 4MHz  = 352030380 / 4x10^6 = 88.0076 seconds
KWIPS        = 100*10*1 / 88.0076 = 11.3626
MWIPS        = 11.3626 / 1000 = 0.0113626


Z88DK October 15, 2026
classic/80cc/8085/math32
IEEE 32-bit float (math32_8085)
12106 bytes less page zero

cycle count  = 639193330
time @ 4MHz  = 639193330 / 4x10^6 = 159.7983 seconds
KWIPS        = 100*10*1 / 159.7983 = 6.2579
MWIPS        = 6.2579 / 1000 = 0.0062579
