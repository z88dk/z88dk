#define M1(a) #a
defb M1(hello world)
defb M1($0010 + (3*4))
#define M2(a,b) #a, #b
defb M2(hello,"a\"b")
#define VALUE 42
defb M1(VALUE)
defb M1()
defb M2(,hello)
defb M2(hello,)
