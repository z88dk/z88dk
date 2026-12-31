;
; 2026 John Scherer, from am9511/c/sccz80/cam32_sccz80_dloadb.asm
;

    SECTION code_fp_mc68882

    PUBLIC  dloadb

    ; enter : hl = last byte of a float
    ;
    ; exit  : dehl' = float
    ;         the other registers are swapped with exx

.dloadb
    ld d,(hl)
    dec hl
    ld e,(hl)
    dec hl
    ld b,(hl)
    dec hl
    ld l,(hl)
    ld h,b
    exx
    ret
