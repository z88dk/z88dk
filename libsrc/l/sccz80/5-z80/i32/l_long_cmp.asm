;
;
;       Small C+ C Compiler
;
;       Long Support Functions
;
;       26/2/99 djm

;
;       I've realised that all the old long comparison functions were
;       (to be polite) fubarred, so I'm endeavouring to rewrite
;       the core so that we get some decent answers out - this is
;       helped no end by having a l_long_sub function which works
;       the right way round!
;
;       Anyway, on with the show; this is the generic compare routine
;       used for all signed long comparisons.

;       Entry: dehl=secondary
;              onstack (under two return addresses) = primary
;
;
;       Exit:     z=number is zero
;              (nz)=number is non-zero 
;                 c=number is negative
;                nc=number is positive
;
;                hl = 1

SECTION code_clib
SECTION code_l_sccz80

PUBLIC l_long_cmp

l_long_cmp:

   ; compares primary to secondary (as if primary - secondary, but doing partial delta)
   ;
   ; dehl  = secondary
   ; stack = primary, return address 1, return address 2
   ;
   ; The high bytes decide first. Equal high bytes mean equal signs, so the
   ; remaining bytes can be compared unsigned. Every path returns on the
   ; caller's register bank with hl = 1.

   exx
   pop de                      ; de' = return address 2
   pop hl                      ; hl' = return address 1
   pop bc                      ; bc' = lsw of primary
   exx

   pop bc                      ; msw of primary
   ld a,b
   sub d
   jr z,l_long_cmp_msw_equal   ; high bytes equal

   ; first byte differs. The sign bit of the partial delta is the comparison
   ; unless the 8-bit subtraction overflowed; the carry is then flipped.
   exx
   push hl                     ; return address 1
   push de                     ; return address 2
   exx
   ld hl,1
   rla                         ; cf=sign bit of delta, zf=0, p/v preserved
   ret po                      ; correct result when no overflow
   ccf
   ret

l_long_cmp_msw_equal:
   ; high byte equal, so b == d and the signs agree; d is free.
   ld a,c
   cp e                        ; second byte compare
   ld a,h                      ; a = third byte of secondary
   ld d,l                      ; save fourth byte of secondary
   jr nz,l_long_cmp_ret_main

   exx
   push hl                     ; return address 1
   push de                     ; return address 2
   cp b                        ; third byte compare in reversed order
   ccf
   ld a,c                      ; a = fourth byte of primary
   exx
   ld hl,1
   ret nz

   cp d                        ; fourth byte compare = final flags
   ret

l_long_cmp_ret_main:
   exx
   push hl
   push de
   exx
   ld hl,1
   ret
