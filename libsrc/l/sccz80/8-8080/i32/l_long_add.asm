;       Z88 Small C+ Run Time Library
;       Long functions
;       "8080" mode
;       Stefano - 29/4/2002
;
;       feilipu 10/2021
;       8080 optimisation

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_long_add


;result = primary + secondary
;enter with secondary in dehl, primary on stack
;exit with result in dehl

.l_long_add
    pop     bc              ;return
    ex      de,hl           ;de = secondary low
    ex      (sp),hl         ;hl = primary low

    add     hl,de

    pop     de              ;de = secondary high
    ex      (sp),hl         ;hl = primary high

IF __CPU_VM1__
    adc     hl,de           ;hl = result high
    pop     de              ;de = result low
    ex      de,hl
ELSE
    ld      a,l
    adc     a,e
    ld      e,a
    ld      a,h
    adc     a,d
    ld      d,a

    pop     hl              ;hl = result low
ENDIF
    push    bc
    ret
