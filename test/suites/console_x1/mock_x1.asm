; What generic_console_cls needs of the rest of the X1 console, and a look at the ports

    SECTION code_user
    PUBLIC  _cls
    PUBLIC  _port_get
    PUBLIC  asm_get_palette
    PUBLIC  asm_set_palette
    PUBLIC  __x1_attr
    PUBLIC  _console_size
    PUBLIC  __console_w
    EXTERN  generic_console_cls

    defc    _cls = generic_console_cls

; uint8_t port_get(uint16_t port) __z88dk_fastcall
_port_get:
    ld      b,h
    ld      c,l
    in      l,(c)
    ld      h,0
    ret

asm_get_palette:
asm_set_palette:
    ret

    SECTION data_user
__x1_attr:
    defb    7
_console_size:
__console_w:
    defb    40,25
