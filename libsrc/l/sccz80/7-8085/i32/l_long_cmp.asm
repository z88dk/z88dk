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
; Same signs compare bytes from the MSB down and exit on the first
; difference. Unlike signs are decided by the sign test.

.l_long_cmp
    ld      bc,de       ;park secondary high word (B=msb, C=byte2)
    ld      de,sp+7     ;points to primary msb
    ld      a,(de)
    xor     b           ;bit 7 set when the signs differ
    jp      M,l_long_cmp_unalike
    ld      a,(de)
    cp      b           ;same signs: unsigned MSB comparison
    jp      nz,l_long_cmp_done
    dec     de
    ld      a,(de)
    cp      c
    jp      nz,l_long_cmp_done
    dec     de
    ld      a,(de)
    cp      h
    jp      nz,l_long_cmp_done
    dec     de
    ld      a,(de)
    cp      l
    jp      l_long_cmp_done

; Signs differ. DE still addresses the primary sign byte.
.l_long_cmp_unalike
    ld      a,(de)
    rlca                ;carry = primary sign (secondary > primary if set)

.l_long_cmp_done
    pop     bc          ;get returns
    pop     de
    pop     hl          ;pop i32
    pop     hl
    push    de          ;save returns
    push    bc

    ld      hl,1        ;saves some mem in comparison functions
    ret
