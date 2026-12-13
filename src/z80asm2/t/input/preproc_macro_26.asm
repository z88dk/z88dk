; nested macros
M1 macro p, q
	M2 macro
		ld a, p
		ld b, q
	endm
endm
M1 1, 2
M2
OUTER macro x
   MIDDLE macro
       INNER macro
           ld c, x
       endm
   endm
endm
OUTER 3
MIDDLE
INNER
halt
INCOMPLETE macro
   NESTED macro
   endm
