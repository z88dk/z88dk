/* sccz80 local statics are function-scoped, so this inner static is
   the implicit array, not a block-scope shadow. */
int f(int x)
{
    if (x) {
        static const char __func__[] = "inner";

        return __func__[0] == 'i';
    }
    return __func__[0] == 'f';
}
