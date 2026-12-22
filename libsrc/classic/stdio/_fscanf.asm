    MODULE  fscanf
    SECTION    code_clib

    PUBLIC    _fscanf

    EXTERN    asm_scanf




; sdcc version
;void fscanf(FILE *fp, char *fmt,...)
;{
;        asm_scanf(fp, sccz80_delta, *ct,ct-1);
;}
_fscanf:
    ld      hl,2
    add     hl,sp        ;points to buf
IF !__CPU_INTEL__ && !__CPU_GBZ80__
    push    ix        ;save callers
ENDIF
    ld      c,(hl)        ;fp
    inc     hl
    ld      b,(hl)
    push    bc
    inc     hl        ;&fmt
    ld      bc,0        ;sdcc
    push    bc
    ld      c,(hl)        ;fmt
    inc     hl
    ld      b,(hl)
    inc     hl
    push    bc
    push    hl        ;&ap
    call    asm_scanf
    pop     bc
    pop     bc
    pop     bc
    pop     bc
IF !__CPU_INTEL__ && !__CPU_GBZ80__
    pop     ix
ENDIF
IF __CPU_GBZ80__
    ; sdcc's gbz80 int result is DE. asm_scanf counted in HL.
    ld      d,h
    ld      e,l
ENDIF
    ret


