#macro X
	ld a, 1
	#exitm
	not reached
#endm
X

#macro Y
	ld a, 2
	X
	ld a, 3
#endm
Y

#macro Z
	ld a, 4
	rept 2
		ld a, 5
		#exitm
		not reached
	endr
#endm
Z

#rept 2
	ld a, 6
	#exitm
	not reached
#endr

#repti v, 1, 2
	ld a, 7+v
	#exitm
	not reached
#endr

#reptc v, 12
	ld a, 8+v
	#exitm
	not reached	
#endr
