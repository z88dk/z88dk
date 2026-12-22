#define expr 1

#if expr
	ld a, 1
#else
	not reached
#endif

#if !expr
	not reached
#else 
	ld a, 2
#endif

#if not_defined
	not reached
#elseif !not_defined
	ld a, 3
#else
	not reached
#endif

#if not_defined
	not reached
#elif !not_defined
	ld a, 4
#else
	not reached
#endif

#if 1
	#if 1
		#if 1
			ld a, 5
		#else
			not reached
		#endif
	#else
		not reached
	#endif
#else
	not reached
#endif

defc x1=0
#if x1
	not reached
#else
	ld a, 6
#endif

defc x2=1
#if x2
	ld a, 7
#else
	not reached
#endif

x3 equ 0
#if x1
	not reached
#else
	ld a, 8
#endif

x4 equ 1
#if x2
	ld a, 9
#else
	not reached
#endif
