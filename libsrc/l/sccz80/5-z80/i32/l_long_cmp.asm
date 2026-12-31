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

   ; computes (primary - secondary)
   ;
   ; dehl  = secondary
   ; stack = primary, return address 1, return address 2
   ;
   ; A difference of unlike signs can wrap, so its sign bit is not the
   ; comparison. Same signs cannot wrap: one sign test, then the subtract.

   ld a,d                      ; secondary sign

   pop bc                      ; bc = return address 2

   exx

   pop bc                      ; bc = return address 1

   pop hl
   pop de                      ; dehl = primary

   xor d                       ; bit 7 set when the signs differ
   jp m,l_long_cmp_unalike

   push bc                     ; save return address 1
   ld a,l

   exx

   push bc                     ; save return address 2

   sub l
   ld l,a

   exx
   ld a,h
   exx

   sbc a,h
   ld h,a

   exx
   ld a,e
   exx

   sbc a,e
   ld e,a

   exx
   ld a,d
   exx

   sbc a,d
   ld d,a

   ; dehl = result, a = d
   add a,a
   jp C, negative

positive:

   ld a,d
   or e
   or h
   or l
   ld hl,1
   ret

negative:

   ; High byte 0x80: add a,a sets Z and C even when the low bytes are
   ; nonzero (INT_MIN - -1). inc clears Z and leaves C set. add a,a of
   ; a negative byte is even, so inc cannot set Z.
   inc a
   ld hl,1
   ret

l_long_cmp_unalike:

   ; Carry set when primary is negative, which means primary < secondary.
   ; add a,a of 0x00 or 0x80 sets Z; inc clears it and leaves carry alone.
   push bc                     ; return address 1
   ld a,d
   exx
   push bc                     ; return address 2
   add a,a
   jr nz,l_long_cmp_unalike_ret
   inc a
l_long_cmp_unalike_ret:
   ld hl,1
   ret
