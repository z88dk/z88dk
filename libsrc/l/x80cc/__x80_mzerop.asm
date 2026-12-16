SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_mzerop_even
PUBLIC __x80_mzerop_odd

; Zeroing of a known size above 32 bytes for x80cc, two bytes a trip. The trips are counted as
; for __x80_mcpyp_even: C is the low byte (0 for 256) and B the high byte plus one where C is
; not 0. An odd count enters at the second byte of the first pair.
;
; enter : hl = destination, bc = trips
; exit  : -
; uses  : af, bc, hl

__x80_mzerop_odd:
   xor a
   jp mzerop_one
__x80_mzerop_even:
   xor a
mzerop_two:
   ld (hl),a
   inc hl
mzerop_one:
   ld (hl),a
   inc hl
   dec c
   jp nz,mzerop_two
   dec b
   jp nz,mzerop_two
   ret
