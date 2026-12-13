
    SECTION code_l_sccz80
    PUBLIC  l_80cc_i64_div_u_x
    EXTERN  __i64_acc
    EXTERN  __i64_extra
    EXTERN  l_divu_64_64x64

; Entry: __i64_extra = LHS, acc = RHS (no stacked operand)
; Exit:  acc = LHS / RHS
l_80cc_i64_div_u_x:
    push    ix
    ld      ix,__i64_extra
    call    l_divu_64_64x64
    ld      hl,__i64_extra	;holds quotient
    ld      de,__i64_acc
    ld      bc,8
    ldir
    pop     ix
    ret
