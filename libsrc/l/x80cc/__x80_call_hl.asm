SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_call_hl
EXTERN l_jphl

; Call the address in HL for x80cc: CALL here and JP (HL), the callee's RET returning to the caller.
; Same as z88dk l_jphl.
;
; enter : hl = address
; exit  : -
; uses  : -

defc __x80_call_hl = l_jphl
