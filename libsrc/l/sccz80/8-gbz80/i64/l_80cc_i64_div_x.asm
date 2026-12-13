; Copyright (c) November 2026 Phillip Stevens (feilipu), MIT.
; 80cc entry, sccz80 crt0 library - gbz80 version
; 64-bit signed div: __i64_acc = __i64_extra /div __i64_acc
;
; enter : __i64_extra = dividend, __i64_acc = divisor (no stacked operand)
; exit  : __i64_acc = result; __i64_extra is destroyed

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_80cc_i64_div_x

EXTERN  __i64_acc
EXTERN  __i64_extra
EXTERN  l_i64_load
EXTERN  l_i64_udiv_8080
EXTERN  l_neg_64_mhl

l_80cc_i64_div_x:
    ld      a,(__i64_extra+7)
    ld      b,a
    ld      hl,__i64_acc+7
    xor     (hl)
    ld      c,a
    push    bc                      ;b = dividend sign, c = quotient sign
    ld      a,b
    rla
    jr      nc,l_80cc_i64_div_x_x
    ld      hl,__i64_extra
    call    l_neg_64_mhl
l_80cc_i64_div_x_x:
    ld      a,(__i64_acc+7)
    rla
    jr      nc,l_80cc_i64_div_x_d
    ld      hl,__i64_acc
    call    l_neg_64_mhl
l_80cc_i64_div_x_d:
    call    l_i64_udiv_8080
    pop     bc
    ld      hl,__i64_extra
    call    l_i64_load
    ld      a,c
    rla
    jr      nc,l_80cc_i64_div_x_done
    ld      hl,__i64_acc
    call    l_neg_64_mhl
l_80cc_i64_div_x_done:
    ret
