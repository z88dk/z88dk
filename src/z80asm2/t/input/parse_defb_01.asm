#define COUNT 4
defb 1,"hello",COUNT+2,"",(end-start),"a\n\"b"
db "first",2
defm 3,"middle",4
byte "last"
label: DB -1 : module after_bytes
defb 5 \ section next_section
