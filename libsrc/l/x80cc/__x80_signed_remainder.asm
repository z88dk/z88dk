SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_signed_remainder

; The remainder of the signed division __x80_lsdiv has just made, of the same two numbers, with
; the dividend's sign as C gives it. One division gives both the quotient and the remainder.
;
; enter : -
; exit  : de:hl = remainder
; uses  : af, bc, de, hl

IF !__CPU_INTEL__ && !__CPU_GBZ80__

EXTERN __x80_rt_r

__x80_signed_remainder:
   ld hl,(__x80_rt_r+2)
   ex de,hl
   ld hl,(__x80_rt_r)
   ret

ELSE

EXTERN __x80_rt_a
EXTERN __x80_rt_b
EXTERN __x80_rt_q
EXTERN l_long_mult

; remainder = dividend - quotient * divisor
__x80_signed_remainder:
   ld hl,(__x80_rt_q+2)
   push hl
   ld hl,(__x80_rt_q)
   push hl
   ld hl,(__x80_rt_b+2)
   ex de,hl
   ld hl,(__x80_rt_b)
   call l_long_mult
   ld a,(__x80_rt_a)
   sub l
   ld l,a
   ld a,(__x80_rt_a+1)
   sbc a,h
   ld h,a
   ld a,(__x80_rt_a+2)
   sbc a,e
   ld e,a
   ld a,(__x80_rt_a+3)
   sbc a,d
   ld d,a
   ret

ENDIF
