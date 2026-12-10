
    SECTION code_l_sccz80
    PUBLIC  l_i64_mult_u
    EXTERN  __i64_acc
    EXTERN  __i64_extra
    EXTERN  l_mulu_64_64x64
    EXTERN  l_store_64_dehldehl_mbc

; Entry: acc = RHS
;        sp+2 = LHS
; Exit:  acc = LHS * RHS
l_i64_mult_u:
    ld      hl,2
    add     hl,sp
    ld      de,__i64_extra
    ld      bc,8
    ldir
    push    ix
    ld      ix,__i64_extra
    call    l_mulu_64_64x64
    ;dehl'dehl = product, copy it into __i64_acc
    ld      bc,__i64_acc
    call    l_store_64_dehldehl_mbc
    pop     ix
    pop     de
    ld      hl,8
    add     hl,sp
    ld      sp,hl
    ex      de,hl
    jp      (hl)
