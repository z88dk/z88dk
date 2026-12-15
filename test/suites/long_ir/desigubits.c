/* Union bitfields share a unit. A second designator must not OR into it:
   diagnosed, not crashed on. (sccz80 desig_ubits.c, same shape.) */
union UB { unsigned a : 4; unsigned b : 4; };
union UB u = { .a = 1, .b = 2 };
