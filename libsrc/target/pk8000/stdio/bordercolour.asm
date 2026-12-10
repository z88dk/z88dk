; void bordercolor(int c) __z88dk_fastcall;
;
; Set the border colour (conio colour). On the PK-8000 this only has an
; effect in the 32 column mode, in the 40 column mode the border is the
; same colour as the paper

    SECTION code_clib
    PUBLIC  bordercolor
    PUBLIC  _bordercolor
    PUBLIC  bordercolour
    PUBLIC  _bordercolour

    EXTERN  __pk8000_set_border

bordercolor:
_bordercolor:
bordercolour:
_bordercolour:
    ld      a, l
    call    __pk8000_set_border
    ld      hl, 0
    ret
