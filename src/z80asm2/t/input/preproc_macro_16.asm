; nested macros
#macro M1 p, q
	#macro M2
		ld a, p
		ld b, q
	#endm
#endm
M1 1, 2
M2
#macro OUTER x
   #macro MIDDLE
       #macro INNER
           ld c, x
       #endm
   #endm
#endm
OUTER 3
MIDDLE
INNER
halt
#macro INCOMPLETE
   #macro NESTED
   #endm
