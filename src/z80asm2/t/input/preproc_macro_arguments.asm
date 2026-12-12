macro M(a,b)
 defb a
 defb b
endm
macro N a,b
 defb a
 defb b
endm
macro Z
 defb 9
endm
.label1 M 1,2
.label2 M (1,2)
.label3 N (1,2)
.label4 M (1,(2,3))
.label5 M 1,(2,3)
.label6 M (1,(2,3),4)
.label7 Z ()
.label8 M ((1,2),3)
M (1,2
M 1,2)
M (1,2) extra
M (1)
