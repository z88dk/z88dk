# z88dk MC68882 IEEE Floating Point Package - `mc68882`

This is a 32-bit IEEE-754 floating point library for z88dk. A Motorola MC68881 or MC68882 floating point unit (FPU) does the arithmetic. The library supports the classic library and the sccz80 compiler, on the Z80 and the Z180.

*John Scherer, 2026*

---

## Quick start

1. Connect the FPU to the I/O bus. See **Hardware** below.
2. Build the program with `--math-mc68882`:

```bash
zcc +cpm -clib=z180 --math-mc68882 program.c -o program -create-app
```

`--math-mc68882` is the maths library. `-lm` is math32, and it is not linked as well.

3. If the FPU does not start at port `0x40`, add its base port:

```bash
-pragma-define:IO_MC68882_BASE_PORT=0x60
```

The program does not call a start function. The library makes the FPU ready before `main()`.

You do not need a real FPU to try the library. `z88dk-ticks` has an emulator. See **Emulator** below.

## What the library supports

| Item | State |
|---|---|
| Add, subtract, multiply, divide, compare | Yes |
| Conversion to and from `char`, `int` and `long` | Yes |
| All functions in `math.h` | Yes |
| `printf`, `scanf`, `atof` and `strtod` of floats | Yes |
| sccz80 with the classic library | Yes |
| `_Float16` and `float` | `l_f32_f16tof` and `l_f32_ftof16`. Normal finite values round-trip and match host `_Float16`. See **Half-float conversion** |
| sdcc | No |
| The new library | No |

sdcc and the new library are not supported.

`--math-mc68882` selects the correct library file for the `-clib` option:

| Library file | Use |
|---|---|
| `mc68882.lib` | Z80 |
| `mc68882_ixiy.lib` | Z80, with the IX and IY registers exchanged |
| `mc68882_z180.lib` | Z180 |

### Half-float conversion

`l_f32_f16tof` and `l_f32_ftof16` use the math16 conversion. In this conversion, these edge cases follow math16:

- A subnormal number becomes zero.
- A half quiet NaN (`0x7e00`) becomes +Inf.
- Float +Inf becomes `0x7c80`. Float -Inf becomes `0xfc80`.
- The maximum finite float (`0x7f7fffff`) becomes a NaN.
- A halfway overflow becomes the maximum finite half.
- A tie rounds away from the IEEE tie-to-even rule.
- An all-ones float NaN (`0x7fffffff`) becomes zero.

## Hardware

Connect the FPU as an 8-bit peripheral. The SIZE pin and the A0 pin select this mode. Section 10.1.3 of the *MC68881/MC68882 Floating-Point Coprocessor User's Manual* describes it.

The FPU uses 32 I/O ports. Each byte of each coprocessor interface register has its own port. The most significant byte is at the lower address.

| Offset | Register | Access | Use in this library |
|---|---|---|---|
| `0x00` | Response | read | The FPU gives its state and its requests here |
| `0x06` | Restore | read and write | The library resets the FPU here |
| `0x0A` | Command | write | The library starts an instruction here |
| `0x10` | Operand | read and write | Four bytes of data go in or out here |

`asm/mc68882.inc` has the port names, the command words and the response values.

[RCBUS-MANTISSA](https://github.com/jrsphoto/RCBUS-MANTISSA) is an open design of an RCBus card with an MC68882. The times in this document are from that card.

## Behaviour

### Results

- The FPU works with 64 bits of mantissa. It rounds to 24 bits when the library reads the result.
- `hypot`, `pow`, `atan2`, `asinh`, `acosh` and `poly` keep their working values in the FPU. They round to a float once, at the end.
- The library supports infinity, NaN and subnormal numbers. For example, `exp(-100)` is 3.78e-44 and not 0.
- `sin`, `cos` and `tan` are accurate up to about 1.3e11. For larger numbers, the value of pi in the FPU is too short and the error increases. At 7e19 the result has no correct digits.
- `printf` gives up to 9 significant digits. `scanf` gets the same float back from 9 digits.
- `%g` selects its format before it rounds the number. The float nearest to 0.0001 is a little less than 0.0001, so `%g` prints it as `1e-04`.

### Functions that do not use the FPU

The transfer of a number to the FPU takes time. For some operations the transfer takes longer than the work. The Z80 does these operations:

- comparison and negation
- most multiplications and divisions by a power of 2
- `fabs`, `fmin`, `fmax`, `frexp`, `trunc` and `fpclassify`

### Functions and macros

In this library `trunc`, `rint`, `log1p`, `expm1` and `remainder` are functions. In some other z88dk maths libraries they are macros.

### Interrupts

Do not use floating point in an interrupt handler if the main program also uses it. The two share one FPU, and the library does not save its registers.

An interrupt handler that does not use the FPU is safe. The FPU waits until the program continues.

## If the FPU does not answer

The library does not wait for the FPU without a limit. If the FPU does not answer, the library does these steps:

1. It stops the operation.
2. It adds 1 to a counter.
3. It resets the FPU, so that the next operation can work.
4. It returns a result with the bits `0x7FFFFFFF`. As a float this is a NaN. As a `long` it is 2147483647.

Only the current calculation is lost. To read the counter, call `mc68882_timeouts()`:

```C
#include <math.h>

unsigned int before = mc68882_timeouts();

y = calculate(x);
if (mc68882_timeouts() != before)
    y = calculate(x);       /* the FPU did not answer, do it again */
```

The counter is 0 when the program starts. It stops at 65535. On a good system it stays at 0. If it increases, examine the bus timing and the connections of the FPU.

If there is no FPU, each operation returns a NaN after a delay. `printf` also needs the FPU, so the digits that it prints are then wrong.

## How the library works

### Send a number and start an operation

`asm_mc68882_fload` does these steps:

1. It reads the Response register until the FPU is idle.
2. It writes the command word. The command contains the operation, for example "add a single precision number to FP0".
3. It reads the Response register until the FPU requests the data.
4. It writes the four bytes of the number.

The function returns immediately. The FPU does the calculation while the Z80 continues. The next access waits for the FPU if necessary.

### Get the result

`asm_mc68882_fstore` does these steps:

1. It reads the Response register until the FPU is idle.
2. It writes the command that moves FP0 out.
3. It reads the Response register until the FPU offers the data.
4. It reads the four bytes of the result.

### Rules for the protocol

These rules are important if you change `mc68882_load.asm`, `mc68882_store.asm` or `mc68882_waitidle.asm`:

- Read the two bytes of the Response register each time, the high byte first.
- The FPU makes each request only once. A program that reads a request and ignores it does not see it again.
- The "come again" bit alone does not show that the FPU is idle. Also examine the PF bit.
- To reset the FPU, write a null state frame to the Restore register. This is legal at all times. The MC68882 accepts an abort only while an instruction is open.

## Calling convention

The assembly functions use the sccz80 convention. The right operand is in DEHL. The left operand is on the stack, and the function removes it. The result is in DEHL.

```
    ; enter : stack = IEEE float left, ret
    ;         dehl  = IEEE float right
    ;
    ; exit  : dehl  = left + right
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

    EXTERN  asm_mc68882_fadd_callee
```

The functions do not use IX or IY. They use FP0, FP1 and FP2 in the FPU. They do not keep values in the FPU between calls, so your program can also use the FPU directly between two library calls.

## Add a function

If one FPU instruction does the work, the function has three lines. This is `sqrt`:

```
.asm_mc68882_sqrt
    ld c,__FPU_OP_FSQRT
    jp asm_mc68882_unary
```

If the function needs more than one instruction, keep the values in the FPU:

1. Send the operands with `asm_mc68882_fload`.
2. Run the commands that need no data with `asm_mc68882_commands`. It reads a list of command words that ends with 0.
3. Get the result with `asm_mc68882_fstore`.

`asm_mc68882_finish` does steps 2 and 3. `asm/mc68882_hypot.asm` is a good example.

Then add the new files to `mc68882.lst`.

## Directory structure

| Path | Contents |
|---|---|
| `asm` | The maths functions, one in each file, and `mc68882.inc` |
| `c/sccz80` | The interface between sccz80 and the functions in `asm` |
| `stdlib` | The functions that `strtod` and `dtoa` need |
| `mc68882.lst` | The list of source files |

These files are in other directories:

| Path | Contents |
|---|---|
| `include/math/math_mc68882.h` | The C declarations. `math.h` includes this file |
| `lib/crt/classic/crt_rules_mc68882.inc` | The default base port |
| `src/ticks/mc68882.c` | The emulator |

To build only this library, use this command in the root of z88dk. Then copy the library files from `libsrc` to `lib/clibs`.

```bash
make -C libsrc/math/float/mc68882
```

## Speed

These times are from a Z180 at 18.432 MHz with an MC68882 at 25 MHz. The `math32` program was built with `-clib=z180`, so it uses the Z180 multiply instruction. A C program calls each function.

| | MC68882 | math32 |
|---|---:|---:|
| add | 65.8 us | 25.4 us |
| multiply | 65.8 us | 54.6 us |
| divide | 70.6 us | 238.4 us |
| sqrt | 45.4 us | 624.0 us |
| sin | 53.0 us | 686.2 us |
| cos | 53.0 us | 807.6 us |
| tan | 56.8 us | 1749.2 us |
| asin | 60.6 us | 1789.8 us |
| atan | 53.8 us | 687.0 us |
| atan2 | 110.4 us | 1074.8 us |
| sinh | 64.4 us | 1570.8 us |
| tanh | 64.4 us | 1854.2 us |
| asinh | 169.4 us | 2462.4 us |
| exp | 56.8 us | 1261.4 us |
| exp10 | 56.8 us | 1112.2 us |
| log | 60.6 us | 1351.2 us |
| log10 | 60.6 us | 1641.6 us |
| pow | 129.8 us | 3081.0 us |
| hypot | 133.2 us | 731.6 us |
| fmod | 69.6 us | 519.8 us |
| floor | 16.4 us | 15.8 us |
| round | 79.8 us | 184.4 us |
| fmax | 42.2 us | 29.2 us |
| modf | 93.6 us | 109.0 us |
| poly, 7th degree | 377.8 us | 598.2 us |
| ftoa, 6 places | 383.2 us | 521.0 us |
| atof, 6 digits | 1062.2 us | 1087.4 us |

The transfer of the numbers takes most of the time. For this reason `math32` is faster for a single add. The FPU is faster for all operations that need more work. `poly` sends each coefficient only once, so it is faster than the same calculation in C.

## Emulator

`z88dk-ticks` has an emulator of the MC68882. This command starts the emulator at port `0x40`:

```bash
z88dk-ticks -mz180 -fpu 40 program.bin
```

Put the CPU option before the program name. `-fputrace` prints each access to the FPU.

The emulator reports an access that breaks the protocol of the FPU. It has these limits:

- It does not include the time that the FPU needs for a calculation. A real program takes longer than the emulator shows.
- It calculates with C `double`. The real FPU has more bits, so the last bit of a result can be different.
- If a program uses an FPU instruction that the emulator does not have, the result is a NaN and the emulator reports it.

## Tests

The maths tests in `test/suites/math` include this library on the Z80 and the Z180. They use the emulator:

```bash
make -C test/suites/math test_mc68882.bin test_mc68882_z180.bin test_mc68882_ixiy.com
```

The IX and IY row is a CP/M `.com` built with `+cpm -clib=ixiy`. `z88dk-ticks` treats a `.com` as CP/M.

## Licence

Copyright (c) 2026 John Scherer. The library has the MIT licence. See `LICENSE`.

These files come from other z88dk libraries and are not under the MIT licence:

| File | Source |
|---|---|
| `asm/mc68882_dtoa_base10.asm` | `am9511`, Phillip Stevens, Mozilla Public License 2.0 |
| `asm/mc68882_dtoa_digits.asm` | `am9511`, Phillip Stevens, Mozilla Public License 2.0 |
| `asm/mc68882_dtoa_sgnabs.asm` | `math32`, Phillip Stevens, Mozilla Public License 2.0 |
| `c/sccz80/dloadb.asm` | `am9511`, z88dk licence |
| `c/sccz80/l_f32_conv_float.asm` | `math16` `asm_f16_f32.asm`, Phillip Stevens, Mozilla Public License 2.0 |
| `include/math/math_mc68882.h` | `math_math32.h`, z88dk licence |
