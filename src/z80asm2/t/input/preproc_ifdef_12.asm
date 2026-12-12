defc W = 1
#define X 2
Y EQU 3
Z = 4

#ifdef W
	ld a, 1
#else
	not reached
#endif

#ifdef X
	ld a, 2
#else
	not reached
#endif

#ifdef Y
	ld a, 3
#else 
	not reached
#endif

#ifdef Z
	ld a, 4
#else 
	not reached
#endif

#ifdef not_defined_1
	not reached
#elseifdef not_defined_2
	not reached
#else
	ld a, 5
#endif

#ifdef not_defined_1
	not reached
#elifdef not_defined_2
	not reached
#else
	ld a, 6
#endif

#ifdef W
    #ifdef X
        #ifdef Y
            #ifdef Z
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
