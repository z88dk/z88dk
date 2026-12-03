;       Z88 Small C+ Run Time Library
;       Long functions
;       "8080" mode
;       Stefano - 29/4/2002
;
;       feilipu 10/2021
;       8080 optimisation

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_long_and


;result = primary & secondary
;enter with secondary in dehl, primary on stack
;exit with result in dehl

.l_long_and
    pop     bc              ;return
    ex      de,hl           ;de = secondary low
    ex      (sp),hl         ;hl = primary low

    ld      a,l
    and     a,e
    ld      l,a
    ld      a,h
    and     a,d
    ld      h,a

    pop     de              ;de = secondary high
    ex      (sp),hl         ;hl = primary high

    ld      a,l
    and     a,e
    ld      e,a
    ld      a,h
    and     a,d
    ld      d,a

    pop     hl              ;hl = result low
    push    bc
    ret
