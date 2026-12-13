#local ; outside #macro
#local X; outside #macro
#macro M1
	#local ; no variable
#endm
M1
#macro M2
	#local 12 ; no variable
#endm
M2
#macro M3
	#local label, ; missing variable
#endm
M3
#macro M4
	#local l1,l2 extra ; extra input
#endm
M4
#macro M5
   #local l1,l1 ; duplicate parameter
#endm
M5
#macro M6
   #local l1
   #local l1 ; duplicate parameter
#endm
M6
#macro M7
   #local name,,other
#endm
M7
#macro M8
   #local name,12
#endm
M8
#macro M9
   #local left,right
   ld a,left
   ld b,right
#endm
M9
halt
