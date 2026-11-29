; void tile_forget_colour(void)
;
; Call after anything else changes the console colour (cprintf, textcolor):
; the backend forgets what colour it last set (slot 12).

    SECTION code_clib
    PUBLIC  tile_forget_colour
    PUBLIC  _tile_forget_colour

    EXTERN  __tile_vec

tile_forget_colour:
_tile_forget_colour:
    jp      __tile_vec+12
