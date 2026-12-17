#define COUNT 4
defs COUNT
ds 6
ds size+1, (fill-2)
defs 7, -1
DEFS 10, "hello"
DS 0, ""
ds 5, "a\n\"b"
defs 2 : module after_defs
label: ds 3, 255 \ section after_ds
