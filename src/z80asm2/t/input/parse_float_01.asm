#define VALUE 2
setfloat ieee32
label: FLOAT 1,VALUE+0.5,2+3*4,(2+3)*4,-2**2,2**-2
float pow(2,3),hypot(3,4),fma(2,3,4),sin(PI/2),log(E)
float 0 : module after_float
float -1.5 \ section after_separator