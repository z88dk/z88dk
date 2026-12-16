SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_call_mem
PUBLIC __x80_call_target

; Call the address held in __x80_call_target, for a call through a pointer whose arguments fill
; HL, DE and BC so that the address could go in no register. The address goes on the stack under
; HL and RET jumps to it with the caller's return address underneath.
;
; enter : hl = first argument, [__x80_call_target] = address
; exit  : whatever the callee leaves
; uses  : af, hl and whatever the callee uses

__x80_call_mem:
   push hl
   ld hl,(__x80_call_target)
   ex (sp),hl
   ret

SECTION bss_clib
SECTION bss_l_x80cc

__x80_call_target:   defw 0
