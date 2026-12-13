; Copyright (c) November 2026 Phillip Stevens (feilipu), MIT.
; 80cc entry, sccz80 crt0 library - gbz80 version
; 64-bit unsigned div: __i64_acc = __i64_extra /div __i64_acc
;
; enter : __i64_extra = dividend, __i64_acc = divisor (no stacked operand)
; exit  : __i64_acc = result; __i64_extra is destroyed

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_80cc_i64_div_u_x

EXTERN  __i64_acc
EXTERN  __i64_extra
EXTERN  l_i64_load
EXTERN  l_i64_udiv_8080


l_80cc_i64_div_u_x:

    call    l_i64_udiv_8080
    ld      hl,__i64_extra
    call    l_i64_load
l_80cc_i64_div_u_x_done:
    ret
