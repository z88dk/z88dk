; void tile_forget_colour(void)
;
; Call after anything else changes the console colour (cprintf, textcolor):
; the backend forgets what colour it last set (slot 12).
; An alias of the backend's slot in the table of jps (no code of its own).
    PUBLIC  tile_forget_colour
    PUBLIC  _tile_forget_colour
    EXTERN  __tile_vec
    defc    tile_forget_colour = __tile_vec + 12
    defc    _tile_forget_colour = __tile_vec + 12
