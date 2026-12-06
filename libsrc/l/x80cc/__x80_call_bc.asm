SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_call_bc

; Call the address in BC for x80cc: the pushed target is RET'd to, and the callee's own RET
; finds the caller's address underneath.
;
; enter : bc = address
; exit  : -
; uses  : -

__x80_call_bc:
   push bc
   ret
