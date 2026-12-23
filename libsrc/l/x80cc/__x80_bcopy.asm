SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_bcopy

; Byte copy loop that x80cc replaced with a call. Copies upwards, one byte after the other, so
; an overlapping destination behaves as the loop did.
;
; enter : hl = destination, de = source, bc = count (0 copies nothing)
; exit  : -
; uses  : af, bc, de, hl

__x80_bcopy:
   ld a,b
   or c
   ret z

IF __CPU_INTEL__ | __CPU_GBZ80__

loop:
   ld a,(de)
   ld (hl),a
   inc de
   inc hl
   dec bc
   ld a,b
   or c
   jp nz,loop
   ret

ELSE

   ex de,hl
   ldir
   ret

ENDIF
