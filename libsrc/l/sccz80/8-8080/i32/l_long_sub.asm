;       Z88 Small C+ Run Time Library
;       Long functions
;       "8080" mode
;       Stefano - 29/4/2002
;
;       feilipu 10/2021
;       8080 optimisation

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_long_sub


;result = primary - secondary
;enter with secondary in dehl, primary on stack
;exit with result in dehl

.l_long_sub
    pop     bc              ;return
    ex      de,hl           ;de = secondary low
    ex      (sp),hl         ;hl = primary low

IF __CPU_VM1__
    sub     hl,de           ;hl = result low
ELSE
    ld      a,l
    sub     a,e
    ld      l,a
    ld      a,h
    sbc     a,d
    ld      h,a
ENDIF

    pop     de              ;de = secondary high
    ex      (sp),hl         ;hl = primary high

IF __CPU_VM1__
    sbc     hl,de           ;hl = result high
    pop     de              ;de = result low
    ex      de,hl
ELSE
    ld      a,l
    sbc     a,e
    ld      e,a
    ld      a,h
    sbc     a,d
    ld      d,a

    pop     hl              ;hl = result low
ENDIF
    push    bc
    ret
