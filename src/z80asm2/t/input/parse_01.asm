; labels
.label1.label2
label3:label4:

; EQU
var1 equ 
var2: equ 5+6*7 x
var3 = 
var4 := 11+12*13 x

; module defines
module "module01"
module module01 x

; section layout
section 42
section code x

org
org $4082+

align 4,
align 1<<8, 0xff,

phase 0x8000 x
dephase x

; processor selection
setcpu ez80
.assume x adl=0
.assume adl x =1
.assume adl = x 1
.assume adl = 2
setcpu z80
.assume adl=1

; symbol declaration
extern func1, func2 x
xref   func1, func2 x
lib    func1, func2 x

public func1, func2 x
xdef   func1, func2 x
xlib   func1, func2 x

global func1, func2 x

extern 
xref   
lib    

public 
xdef   
xlib   

global 

; constant definitions
defc 1 var1 = 2+3*4
defc var1 2 = 2+3*4
defc var1 = 3 2+3*4

dc 1 var1 = 2+3*4
dc var1 2 = 2+3*4
dc var1 = 3 2+3*4

defgroup { sym_zero sym_ten = 10, sym_eleven }
defgroup { sym_zero, sym_ten = , sym_eleven }

defvars { 
    v1 ds.b 1 
}
defvars 0 { 
    v1 ds.b 
}
defvars 0 { 
    v1 ds.X 1
}

; data definition
defs 
defs 16,
defs 16, 0xff,
defs 10, "hello",

defb 0x12 0x34
db   0x12 x

defw 0x1234, 0x5678 x
dw   0x1234, 0x5678 x
word 0x1234, 0x5678

defw_be 0x1234, 0x5678 x
dw_be   0x1234, 0x5678 x
defdb   0x1234, 0x5678 x
ddb     0x1234, 0x5678 x
word_be 0x1234, 0x5678 x

defp 0x123456, 0x789abc x
dp   0x123456, 0x789abc x
ptr  0x123456, 0x789abc x

defq  0x12345678, 0x9abcdef0 x
dq    0x12345678, 0x9abcdef0 x
dword 0x12345678, 0x9abcdef0 x

defb 
db   

defw 
dw   
word 

defw_be 
dw_be   
defdb   
ddb     
word_be 

defp 
dp   
ptr  

defq  
dq    
dword 

; select CPU and FLOAT format
setcpu z80x
setfloat math49
float 1/0
float log(0)
float asin(2)

; OS interface
call_oz  func1,1
call_pkg func2,1
fpp      func3,1
invoke   func4,1

; Copper unit
cu.wait 0
cu.move 64, 128, 2
cu.stop 1
cu.nop  2, 3

