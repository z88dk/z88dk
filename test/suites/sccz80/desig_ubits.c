/* Union bitfields share a unit. A second designator must not OR into it. */
union UB { unsigned a : 4; unsigned b : 4; };
union UB u = { .a = 1, .b = 2 };
