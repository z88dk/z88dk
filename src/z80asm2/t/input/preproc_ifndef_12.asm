defc W = 1
define X 2
Y EQU 3
Z = 4

#ifndef W
	not reached
#else
	ld a, 1
#endif

#ifndef X
	not reached
#else
	ld a, 2
#endif

#ifndef Y
	not reached
#else 
	ld a, 3
#endif

#ifndef Z
	not reached
#else 
	ld a, 4
#endif

#ifndef not_defined_1
	ld a, 5
#elseifndef not_defined_2
	not reached
#else
	not reached
#endif

#ifndef X
	not reached
#elifndef not_defined_2
	ld a, 6
#else
	not reached
#endif

#ifndef NW
    #ifndef NX
        #ifndef NY
            #ifndef NZ
                ld a, 7
            #else
                not reached
            #endif
        #else
            not reached
        #endif
    #else
        not reached
    #endif
#else
    not reached
#endif
