
    SECTION code_l_sccz80
    PUBLIC  l_80cc_i64_mult_u_x
    EXTERN  __i64_acc
    EXTERN  __i64_extra
    EXTERN  l_mulu_64_64x64
    EXTERN  l_store_64_dehldehl_mbc

; Entry: __i64_extra = LHS, acc = RHS (no stacked operand)
; Exit:  acc = LHS * RHS
l_80cc_i64_mult_u_x:
    push    ix
    ld      ix,__i64_extra
    call    l_mulu_64_64x64
    ;dehl'dehl = product, copy it into __i64_acc
    ld      bc,__i64_acc
    call    l_store_64_dehldehl_mbc
    pop     ix
    ret
