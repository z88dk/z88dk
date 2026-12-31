;       Z88 Small C+ Run Time Library 
;       Long support functions
;       "8080" mode
;       Stefano - 30/4/2002
;
;       feilipu 10/2021
;       8085 optimisation

SECTION code_clib
SECTION code_l_sccz80

PUBLIC l_long_cmp

; Signed compare of primary dehl (stack) and secondary dehl (registers)
;
; Entry:    primary  = (under two return addresses on stack)
;           secondary= dehl
;
; Exit:     Z = numbers the same
;           NZ = numbers different
;           C/NC = sign of difference [set if secondary > primary]
;           hl = 1
;
; Code takes secondary from primary

.l_long_cmp
    ld      bc,de       ;get the upper 16 into bc
    ld      de,sp+7     ;primary sign byte. Borrow is not live yet.
    ld      a,(de)
    xor     b           ;bit 7 set when the signs differ
    jp      M,l_long_cmp_unalike
    ld      de,sp+4     ;points to i32 on stack

    ld      a,(de)
    sub     a,l
    ld      l,a

    inc     de

    ld      a,(de)
    sbc     a,h
    ld      h,a

    inc     de

    ld      a,(de)
    sbc     a,c
    ld      c,a

    inc     de

    ld      a,(de)
    sbc     a,b
;   ld      b,a

; ATP we have done the comparison and are left with bchl = result of
; primary - secondary, if we have a negative sign then secondary > primary
; Same signs only: unlike signs were split out above, because the
; difference can wrap.

    jp      M,l_long_cmp1

; Primary was larger, return NC
;   ld      a,b
    or      c
    or      h
    or      l
    scf
    ccf
    jp      l_long_cmp2

; Secondary was larger, return C
.l_long_cmp1
;   ld      a,b
    or      c
    or      h
    or      l
    scf

; We need to preserve flags in af
.l_long_cmp2
    pop     bc          ;get returns
    pop     de
    pop     hl          ;pop i32
    pop     hl
    push    de          ;save returns
    push    bc

    ld      hl,1        ;saves some mem in comparison functions
    ret

; Signs differ. DE still addresses the primary sign byte. xor left Z clear.
; rlca copies that sign into carry and leaves Z alone.
.l_long_cmp_unalike
    ld      a,(de)
    rlca
    jp      l_long_cmp2
