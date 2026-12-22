    MODULE  __scanf_handle_i
    SECTION code_clib
    PUBLIC  __scanf_handle_i

    EXTERN  __scanf_common_start
    EXTERN  __scanf_getchar
    EXTERN  __scanf_ungetchar
    EXTERN  scanf_exit
    EXTERN  __scanf_parse_number

    EXTERN  asm_isodigit

    EXTERN  __scanf_b_fmt_entry_from_i
    EXTERN  __scanf_d_fmt_entry_from_i
    EXTERN  __scanf_o_fmt_entry_from_i
    EXTERN  __scanf_x_fmt_leader_found
    EXTERN  __scanf_x_only_0_on_stream

__scanf_handle_i:
    call    __scanf_common_start
    jp      c,scanf_exit
    ; Determine the radix if we can
    cp      '0'
    jr      z,handle_i_fmt_octalorhex
    cp      '%'
    jp      z,__scanf_b_fmt_entry_from_i
    ; It must be decimal
    jp      __scanf_d_fmt_entry_from_i
handle_i_fmt_octalorhex:
    call    __scanf_getchar
    jp      c,__scanf_x_only_0_on_stream    ; "0" or "-0" at end of input
    cp      'x'
    jp      z,__scanf_x_fmt_leader_found
    cp      'X'
    jp      z,__scanf_x_fmt_leader_found
    call    asm_isodigit
    jp      nc,__scanf_o_fmt_entry_from_i
    ; The leading 0 is the whole number. Put the other character back.
    call    __scanf_ungetchar
    jp      __scanf_x_only_0_on_stream
