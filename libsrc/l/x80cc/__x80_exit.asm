SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_exit
EXTERN asm_exit

; End of the program for x80cc (exit, _Exit, abort), mapped onto z88dk asm_exit.
;
; enter : hl = status
; exit  : does not return
; uses  : -

__x80_exit:
   jp asm_exit
