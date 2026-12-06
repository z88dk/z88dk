SECTION code_clib
SECTION code_l_x80cc

PUBLIC ___fopen_zsock
EXTERN _fopen_zsock

; Entry point for x80cc, which calls fopen_zsock through the stack-based ___fopen_zsock that sys/proto.h declares
; (__ZPROTO1). A C function gets that name from the compiler; this one is written in assembler.
; One argument, so the stack order is the same for smallc and stdc.

defc ___fopen_zsock = _fopen_zsock
