;       Z88 Small C+ Run Time Library 
;       Long functions
;

SECTION code_clib
SECTION code_l_sccz80
PUBLIC    l_long_or

; "or" primary and secondary into dehl
; dehl = primary
; stack = secondary, ret
; Return address in BC'. The low result is parked in DE'. IX preserved.

.l_long_or

   pop bc'

   ex de',hl                   ; de' = primary.LSW
   pop hl                      ; hl = secondary.LSW
   ex de,hl                    ; de = secondary.LSW, hl = primary.MSW
   ex de',hl                   ; hl = primary.LSW, de' = primary.MSW
   or hl,de                    ; hl = LSW result

   ex de',hl                   ; hl = primary.MSW, de' = LSW result
   pop de                      ; de = secondary.MSW
   or hl,de                    ; hl = MSW result
   ex de,hl                    ; de = MSW result
   ex de',hl                   ; hl = LSW result

   push bc'
   ret

