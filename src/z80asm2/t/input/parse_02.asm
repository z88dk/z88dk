; labels
.label1
label2:

; EQU
var1 equ 2+3*4
var2: equ 5+6*7
var3 = 8+9*10
var4 := 11+12*13

; multiple statements on one line
var5 equ 1 : var6 equ 2 : var7 equ 3
var8 equ 1 \ var9 equ 2 \ var10 equ 3

; module defines
module module01

; section layout
section code

org   $4082

align 4
align 1<<8, 0xff

phase 0x8000
dephase

; processor selection
setcpu ez80
.assume adl=0
.assume adl=1
setcpu z80

; symbol declaration
extern func1, func2
xref   func1, func2
lib    func1, func2

public func1, func2
xdef   func1, func2
xlib   func1, func2

global func1, func2

; constant definitions
defc var11 = 2+3*4
dc   var12 = (2+3)*4
var13 equ 2+3*4
var14 =   2+3*4

defgroup {
    sym_zero
    sym_ten = 2*5, sym_eleven
    sym_twelve
}

defvars $4000 {
    v1 ds.b 1
    v2 ds.b 3
    v3 ds.w 1
       ds.w 1
}
defvars 0 {
    prev ds.w 1
    next ds.w 1
    data ds.w 1
}
defvars -1 {
    v4 ds.p 1
    v5 ds.q 1
}

; data definition
defs 16
defs 16, 0xff
ds   16
ds   16, 0xff
defs 10, "hello"
ds   10, "hello"

defb 0x12, 0x34, 0x56, "hello", 0x00
db   0x12, 0x34, 0x56, "hello", 0x00
defm 0x12, 0x34, 0x56, "hello", 0x00 
byte 0x12, 0x34, 0x56, "hello", 0x00

defw 0x1234, 0x5678
dw   0x1234, 0x5678
word 0x1234, 0x5678

defw_be 0x1234, 0x5678
dw_be   0x1234, 0x5678
defdb   0x1234, 0x5678
ddb     0x1234, 0x5678
word_be 0x1234, 0x5678

defp 0x123456, 0x789abc
dp   0x123456, 0x789abc
ptr  0x123456, 0x789abc

defq  0x12345678, 0x9abcdef0
dq    0x12345678, 0x9abcdef0
dword 0x12345678, 0x9abcdef0

; select CPU and FLOAT format
setcpu z80
setfloat math48
float 3.14, 2.71, sin(pi/2), cos(pi)

; OS interface
call_oz  func1
call_pkg func2
fpp      func3
invoke   func4

; Copper unit
cu.wait 0, 0
cu.move 64, 128
cu.stop
cu.nop

; DMA unit
dma.wr0 n,
        w, x, 
        y, z
dma.wr1 n, w
dma.wr2 n, 
        w, x
dma.wr3 n, 
        w, x
dma.wr4 n, 
        w, x
dma.wr5 n
dma.wr6 n, w
dma.cmd n, w

; MMU unit
mmu 4, 0x20
mmu 5, a

; paging control
lston
lstoff
