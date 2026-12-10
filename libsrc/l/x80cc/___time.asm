SECTION code_clib
SECTION code_l_x80cc

PUBLIC ___time
EXTERN _time

; Entry point for x80cc, which calls time through the stack-based ___time that sys/proto.h declares
; (__ZPROTO1). A C function gets that name from the compiler; this one is written in assembler.
; One argument, so the stack order is the same for smallc and stdc.

defc ___time = _time
