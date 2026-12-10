SECTION code_clib
SECTION code_l_x80cc

PUBLIC ___stat
EXTERN stat

; Entry point for x80cc, which calls stat through the stack-based ___stat that sys/proto.h declares
; (__ZPROTOn, parameters reversed). The target is the smallc entry, which takes its arguments
; left to right as that expects.

defc ___stat = stat
