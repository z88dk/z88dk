;       Z88 Small C+ Run Time Library 
;       Long support functions
;       "8080" mode
;       Stefano - 30/4/2002
;
;       feilipu 10/2021
;       8080 optimisation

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
    ld      bc,hl       ;park secondary low word (B=byte1, C=byte0)
    ld      hl,sp+7     ;points to primary msb
    ld      a,(hl)
    xor     d           ;bit 7 set when the signs differ
    jp      M,l_long_cmp_unalike
    ld      a,(hl)
    cp      d           ;same signs: unsigned MSB comparison
    jp      nz,l_long_cmp_done
    dec     hl
    ld      a,(hl)
    cp      e
    jp      nz,l_long_cmp_done
    dec     hl
    ld      a,(hl)
    cp      b
    jp      nz,l_long_cmp_done
    dec     hl
    ld      a,(hl)
    cp      c

.l_long_cmp_done
    pop     bc          ;get returns
    pop     de
    pop     hl          ;pop i32
    pop     hl
    push    de          ;save returns
    push    bc

    ld      hl,1        ;saves some mem in comparison functions
    ret

; Signs differ. HL still addresses the primary sign byte.
.l_long_cmp_unalike
    ld      a,(hl)
    rlca                ;carry = primary sign (secondary > primary if set)
    jp      l_long_cmp_done
