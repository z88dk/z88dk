; sccz80 crt0 library - 8080 version
; Signed 64-bit compare of the stacked operand with __i64_acc
;
; enter : stack = return to the wrapper, return to the caller, operand (8 bytes)
;         __i64_acc = right side
; exit  : operand removed from the stack, both returns restored, hl = 1
;         carry set if operand < __i64_acc, z set if equal
;
; The sign of the difference is wrong when the subtraction overflows, so
; operands of unlike sign are decided by the sign of the operand alone.

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_i64_cmp

EXTERN  l_sub_64_mde_mhl
EXTERN  __i64_acc

l_i64_cmp:
    ld      hl,sp+11
    ld      c,(hl)                  ;sign byte of the operand
    ld      a,(__i64_acc+7)
    xor     c
    ld      b,a                     ;bit 7 set if the signs differ
    ld      hl,sp+4
    IF __CPU_GBZ80__
        ld      de,hl
    ELSE
        ex      de,hl
    ENDIF
    ld      hl,__i64_acc
    call    l_sub_64_mde_mhl        ;operand = operand - __i64_acc
    ld      hl,sp+11
    ld      a,b
    rla
    ld      a,(hl)
    jp      nc,l_i64_cmp_1
    ld      a,c                     ;unlike signs: less if the operand is negative
l_i64_cmp_1:
    rla
    jp      nc,l_i64_cmp_pos
    or      1                       ;not equal
    pop     bc
    pop     de
    ld      hl,sp+8
    ld      sp,hl
    push    de
    push    bc
    ld      hl,1
    scf
    ret
l_i64_cmp_pos:
    ld      b,7
    ld      a,(hl)
l_i64_cmp_2:
    dec     hl
    or      (hl)
    dec     b
    jp      nz,l_i64_cmp_2
    pop     bc
    pop     de
    ld      hl,sp+8
    ld      sp,hl
    push    de
    push    bc
    and     a                       ;equality in z, carry clear
    ld      hl,1
    ret
