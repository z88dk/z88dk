; recursive macro invocation
M1 macro
	M2
endm
M2 macro 
	M3
endm
M3 macro 
	M1
endm
M1
halt ; should come in the output
SELF macro
   SELF
endm
SELF
LEAF macro
   defb 42
endm
PARENT macro
   LEAF
   LEAF
endm
PARENT
LEAF
