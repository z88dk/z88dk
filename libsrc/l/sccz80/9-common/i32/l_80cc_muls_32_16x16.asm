;       80cc runtime support
;
;       Signed 16x16 -> 32 multiply.
;
;       enter: HL, DE = the two signed multiplicands
;       exit:  DEHL = HL * DE
;       uses:  af, bc, de, hl
;
;       Takes the absolute values, multiplies with l_mulu_32_16x16 (so the
;       hardware multiply where the CPU has one) and negates the product
;       when the signs differ. Replaces the l_long_mult chain for
;       `(long)a * (long)b` with a, b of 16 bits.

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_80cc_muls_32_16x16

EXTERN  l_neg_de, l_neg_hl, l_neg_dehl
EXTERN  l_mulu_32_16x16

.l_80cc_muls_32_16x16
    ld a,d
    xor h
    push af                 ; bit 7 = sign of the product
    ld a,d
    add a,a                 ; carry = sign (no S flag on the gbz80)
    call c,l_neg_de
    ld a,h
    add a,a
    call c,l_neg_hl
    call l_mulu_32_16x16
    pop af
    add a,a
    ret nc
    jp l_neg_dehl
