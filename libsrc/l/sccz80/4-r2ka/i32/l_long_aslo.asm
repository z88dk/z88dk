;       Z88 Small C+ Run Time Library 
;       Long support functions
;
;       djm 25/2/99
;       Made work! - Seems a little messed up previously (still untested)
;
;       djm 7/5/99
;       This version is called when the optimizer has had a look at
;       the code
;
;       aralbrec 01/2007
;       switched to shifts from slower doubling using de/hl

SECTION code_clib
SECTION code_l_sccz80
PUBLIC l_long_aslo

; Shift primary left by secondary
;
; Primary is on the stack, and is 32 bits long therefore we need only
; concern ourselves with l (secondary) as our counter
;
; For optimized version we enter with the word in dehl and the shift
; counter in a

.l_long_aslo
   ; A count of 32 or more is out of range. Masking it first makes 32 a no-op.
   cp 32
   jr nc,wide
   and 31
   ret z
   
   ld b,a
   ld a,e         ; primary = dahl

.loop

   add hl,hl
   rla
   rl d
   djnz loop
   
   ld e,a
   ret

.wide
   ld hl,0
   ld de,0
   ret
