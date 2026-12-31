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
   ; A difference of unlike signs can wrap, so its sign bit is not the
   ; comparison. Same signs cannot wrap: one sign test, then the compare.

   exx
   pop de                      ; de' = return address 2
   pop hl                      ; hl' = return address 1
   pop bc                      ; bc' = lsw of primary
   exx

   pop bc                      ; msw of primary
   ld a,b
   sub d
   jr nz,l_long_cmp_decisive_msb ; first byte is enough to compare

   ; first byte is equal, compare remaining bytes one by one from top
   ld a,c
   cp e                        ; set flags by second byte compare
   ld a,h                      ; a = third byte of secondary in case msw are equal

   exx
   push hl                     ; return address 1
   push de                     ; return address 2
   ld hl,1                     ; escape route for `ret` prepared

   ret nz                      ; return early in case of second byte mismatch

   ; msw were same, compare lsw
   cp b                        ; third byte compare in reversed order (secondary - primary)
   ccf
   ret nz

   ld a,c
   exx
   cp l                        ; fourth byte compare = final flags
   exx                         ; needed to get hl = 1 cheaply
   ret

l_long_cmp_decisive_msb:
   exx
   push hl                     ; return address 1
   push de                     ; return address 2
   ld hl,1                     ; escape route for `ret` prepared

   rla                         ; cf=sign bit of delta, zf=0 from sub d, p/v is preserved
   ret po                      ; that's correct result when no overflow
   ccf
   ret                         ; in case of overflow the carry is just flipped
