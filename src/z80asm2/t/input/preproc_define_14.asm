#define M1(a,b) a ## b
defb M1(hello,world)
#define M2(a,b) ## a ## b
M2(hello,world)
