macro M1
	local L1, L2
L1: jr L1
L2: jr L2
L3: jr L3 ; not replaced
endm
M1
M1

rept 2
	local L1, L2
L1: jr L1
L2: jr L2
L3: jr L3 ; not replaced
endr

repti v, 1, 2
	local L1, L2
L1: jr L1+v
L2: jr L2+v
L3: jr L3+v ; not replaced
endr

reptc v, xy
	local L1, L2
L1: jr L1+v
L2: jr L2+v
L3: jr L3+v ; not replaced
endr
