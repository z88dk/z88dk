CHANGES TO SOURCE CODE
======================

None.

The new c library supports a fast integer implementation and a
small integer implementation.  Both zsdcc and sccz80 can be
used in combination with the new c library.

The default library is built with the small math implementation.


VERIFY CORRECT RESULT
=====================

To verify correct result, we compiled for the zx spectrum target
all combinations above:

1. NEW LIBRARY WITH SMALL INTEGER MATH

new/sccz80/small
zcc +zx -vn -clib=new -O2 -DSTATIC -DTIMER -DPRINTF pi.c -o pi -create-app
zcc +zx -vn -clib=new -O2 -DSTATIC -DTIMER -DPRINTF pi_ldiv.c -o pi_ldiv -create-app

new/zsdcc/small
zcc +zx -vn -clib=sdcc_iy -SO3 --max-allocs-per-node200000 -DSTATIC -DTIMER -DPRINTF pi.c -o pi -create-app
zcc +zx -vn -clib=sdcc_iy -SO3 --max-allocs-per-node200000 -DSTATIC -DTIMER -DPRINTF pi_ldiv.c -o pi_ldiv -create-app

2. NEW LIBRARY WITH FAST INTEGER MATH

Configure the zx library by editing:
z88dk/libsrc/_DEVELOPMENT/newlib/target/zx/config_clib.m4

Change "define(`__CLIB_OPT_IMATH', 0)" to "define(`__CLIB_OPT_IMATH', 75)"
From z88dk/libsrc/_DEVELOPMENT run "Winmake zx" (windows) or "make TARGET=zx" (other).

new/sccz80/fast
zcc +zx -vn -clib=new -O2 -DSTATIC -DTIMER -DPRINTF pi.c -o pi -create-app
zcc +zx -vn -clib=new -O2 -DSTATIC -DTIMER -DPRINTF pi_ldiv.c -o pi_ldiv -create-app

new/zsdcc/fast
zcc +zx -vn -clib=sdcc_iy -SO3 --max-allocs-per-node200000 -DSTATIC -DTIMER -DPRINTF pi.c -o pi -create-app
zcc +zx -vn -clib=sdcc_iy -SO3 --max-allocs-per-node200000 -DSTATIC -DTIMER -DPRINTF pi_ldiv.c -o pi_ldiv -create-app

4. RESTORE NEW LIBRARY CONFIGURATION

Undo changes in 3 and rebuild the zx library.


(These compile settings were found to give the best result).

The output was run in a spectrum emulator and results were verified.

TIMING
======

To time, the program was compiled for the generic z80 target so that
a binary ORGed at address 0 was produced.

This simplifies the use of TICKS for timing.

1. NEW LIBRARY WITH SMALL INTEGER MATH

new/sccz80/small
zcc +z80 -vn -startup=0 -clib=new -O2 -DSTATIC -DTIMER pi.c -o pi -m -pragma-include:zpragma.inc -create-app
zcc +z80 -vn -startup=0 -clib=new -O2 -DSTATIC -DTIMER pi_ldiv.c -o pi_ldiv -m -pragma-include:zpragma.inc -create-app

new/zsdcc/small
zcc +z80 -vn -startup=0 -clib=sdcc_iy -SO3 --max-allocs-per-node200000 -DSTATIC -DTIMER pi.c -o pi -m -pragma-include:zpragma.inc -create-app
zcc +z80 -vn -startup=0 -clib=sdcc_iy -SO3 --max-allocs-per-node200000 -DSTATIC -DTIMER pi_ldiv.c -o pi_ldiv -m -pragma-include:zpragma.inc -create-app

2. NEW LIBRARY WITH FAST INTEGER MATH

Configure the z80 library by editing:
z88dk/libsrc/_DEVELOPMENT/newlib/target/z80/config_clib.m4

Change "define(`__CLIB_OPT_IMATH', 0)" to "define(`__CLIB_OPT_IMATH', 75)"
From z88dk/libsrc/_DEVELOPMENT run "Winmake z80" (windows) or "make TARGET=z80" (other).

new/sccz80/fast
zcc +z80 -vn -startup=0 -clib=new -O2 -DSTATIC -DTIMER pi.c -o pi -m -pragma-include:zpragma.inc -create-app
zcc +z80 -vn -startup=0 -clib=new -O2 -DSTATIC -DTIMER pi_ldiv.c -o pi_ldiv -m -pragma-include:zpragma.inc -create-app

new/zsdcc/fast
zcc +z80 -vn -startup=0 -clib=sdcc_iy -SO3 --max-allocs-per-node200000 -DSTATIC -DTIMER pi.c -o pi -m -pragma-include:zpragma.inc -create-app
zcc +z80 -vn -startup=0 -clib=sdcc_iy -SO3 --max-allocs-per-node200000 -DSTATIC -DTIMER pi_ldiv.c -o pi_ldiv -m -pragma-include:zpragma.inc -create-app

4. RESTORE NEW LIBRARY CONFIGURATION

Undo changes in 3 and rebuild the z80 library.


In each case, the map file was used to look up symbols "TIMER_START"
and "TIMER_STOP".  These address bounds were given to TICKS to measure
execution time.

A typical invocation of TICKS looked like this:

z88dk-ticks pi.bin -x pi.map -start TIMER_START -end TIMER_STOP -counter 9999999999
z88dk-ticks pi_ldiv.bin -x pi_ldiv.map -start TIMER_START -end TIMER_STOP -counter 9999999999

counter = High value to ensure completion

If the result is close to the counter value, the program may have
prematurely terminated so rerun with a higher counter if that is the case.

RESULT
======

Z88DK March 2, 2017
ZSDCC #9833

Z88DK April 4, 2020
ZSDCC #11556
PR #1436 demotion of small uint32*uint32 where multipliers are uint16*uint16


PI.C

new/sccz80/small (6438 bytes less page zero)

cycle count  = 5246791210 (March 2, 2017)
cycle count  = 4012440735 (April 4, 2020)
cycle count  = 4028061102 (April 4, 2022)
cycle count  = 1999383390 (December 10, 2026)
time @ 4MHz  = 1999383390 / 4*10^6 =  8 min 20 sec

new/zsdcc/small (6298 bytes less page zero)

cycle count  = 5278798872 (March 2, 2017, ZSDCC #9833)
cycle count  = 4067517071 (April 4, 2020,  ZSDCC #11556)
cycle count  = 4011979932 (April 4, 2022,  ZSDCC #13131)
cycle count  = 4010854332 (August 16, 2026, ZSDCC 4.6.0 #16639)
time @ 4MHz  = 4010854332 / 4*10^6 = 16 min 43 sec

new/sccz80/fast (9049 bytes less page zero)

cycle count  = 1708903088 (March 2, 2017)
cycle count  = 1696878309 (April 4, 2020)
cycle count  = 1766815709 (April 4, 2022)
time @ 4MHz  = 1766815709 / 4*10^6 =  7 min 22 sec

new/zsdcc/fast (9021 bytes less page zero)

cycle count  = 1739403552 (March 2, 2017, ZSDCC #9833)
cycle count  = 1756864232 (April 4, 2020, ZSDCC #11556)
cycle count  = 1736106244 (April 4, 2022,  ZSDCC #13131)
cycle count  = 1740634644 (August 16, 2026, ZSDCC 4.6.0 #16639)
time @ 4MHz  = 1740634644 / 4*10^6 =  7 min 15 sec


PI_LDIV.C

new/sccz80/small (6536 bytes less page zero)

cycle count  = 3810732458 (March 2, 2017)
cycle count  = 2576381983 (April 4, 2020)
cycle count  = 2578767150 (April 4, 2022)
cycle count  = 1578364994 (December 10, 2026)
time @ 4MHz  = 1578364994 / 4*10^6 =  6 min 35 sec

new/zsdcc/small (6395 bytes less page zero)

cycle count  = 3827247920 (March 2, 2017, ZSDCC #9833) 
cycle count  = 2609489119 (April 4, 2020, ZSDCC #11556)
cycle count  = 2551419380 (April 4, 2022,  ZSDCC #13131)
cycle count  = 2563247380 (August 16, 2026, ZSDCC 4.6.0 #16639)
time @ 4MHz  = 2563247380 / 4*10^6 = 10 min 41 sec

new/sccz80/fast (9137 bytes less page zero)

cycle count  = 1313857712 (March 2, 2017)
cycle count  = 1301832933 (April 4, 2020)
cycle count  = 1358535133 (April 4, 2022)
time @ 4MHz  = 1358535133 / 4*10^6 =  5 min 39 sec

new/zsdcc/fast (9109 bytes less page zero)

cycle count  = 1328865976 (March 2, 2017, ZSDCC #9833)
cycle count  = 1339849656 (April 4, 2020, ZSDCC #11556)
cycle count  = 1316559068 (April 4, 2022,  ZSDCC #13131)
cycle count  = 1312921068 (August 16, 2026, ZSDCC 4.6.0 #16639)
time @ 4MHz  = 1312921068 / 4*10^6 =  5 min 28 sec
