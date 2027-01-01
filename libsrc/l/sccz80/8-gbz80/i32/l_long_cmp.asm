;       Z88 Small C+ Run Time Library 
;       Long support functions
;       "8080" mode
;       Stefano - 30/4/2002
;
;       feilipu 10/2021
;       gbz80 optimisation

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
; Compare the sign-biased MSB first; when it is equal the remaining
; bytes compare unsigned from byte 2 down to byte 0.

.l_long_cmp
    ld      bc,hl       ;park secondary low word (B=byte1, C=byte0)
    ld      hl,sp+7     ;points to primary msb
    ld      a,d         ;bias secondary msb into unsigned order
    xor     0x80
    ld      d,a
    ld      a,(hl)      ;bias primary msb into unsigned order
    xor     0x80
    cp      d           ;signed MSB comparison
    jr      nz,l_long_cmp_done
    dec     hl
    ld      a,(hl-)     ;byte 2, decrement to byte 1
    cp      e
    jr      nz,l_long_cmp_done
    ld      a,(hl-)     ;byte 1, decrement to byte 0
    cp      b
    jr      nz,l_long_cmp_done
    ld      a,(hl)      ;byte 0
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
