#define VALUE 7
defgroup

{
    sym_zero
    sym_ten = 2*5, sym_eleven,
#if 0
    skipped
#endif
    sym_twelve
    named = VALUE
} : module after_block
defgroup { first=1, second=(2+3), }
section after_groups
